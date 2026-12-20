#include "tela.h"
#include <Arduino.h>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>
#include "config.h"
#include "efeitos.h"
#include "fonte.h"

static spi_device_handle_t spi;
static spi_transaction_t envio;
static bool enviando = false;
static uint16_t *faixa[2];
static int livre = 0;

// Sequencia de inicializacao do GC9B72: projeto xboot (fb-gc9b72.c), via
// github.com/MaliosDark/Arduino_GC9B72, licenca MIT, (c) 2026 MaliosDark.
// Formato: comando, quantidade de dados, dados...
static const uint8_t INICIO[] = {
  0xFE, 0, 0xEF, 0,
  0x80, 1, 0x19, 0x82, 1, 0x09, 0x83, 1, 0x03, 0x88, 1, 0x00, 0x89, 1, 0x38,
  0x8A, 1, 0x40, 0x8B, 1, 0x0A, 0x8C, 1, 0x00, 0x81, 1, 0xFF, 0x84, 1, 0xFF,
  0x85, 1, 0xFF, 0x86, 1, 0xFF, 0x87, 1, 0xFF, 0x8E, 1, 0xFF, 0x8F, 1, 0xFF,
  0x98, 1, 0x3E, 0x99, 1, 0x3E, 0x7D, 1, 0x72,
  0x70, 10, 0x02, 0x03, 0x03, 0x06, 0x03, 0x03, 0x09, 0x07, 0x09, 0x03,
  0x90, 4, 0x06, 0x06, 0x01, 0x01,
  0x93, 3, 0x02, 0xFF, 0x00,
  0xCB, 1, 0x02,
  0xFB, 2, 0x00, 0x00,
  0xF6, 1, 0xC0,
  0x6C, 7, 0x00, 0x00, 0x22, 0x00, 0xCC, 0x04, 0x58,
  0xAA, 2, 0x0B, 0x00,
  0xEC, 1, 0x07, 0xF9, 1, 0x40,
  0xEB, 2, 0x01, 0x67,
  0x74, 6, 0x01, 0x60, 0x00, 0x00, 0x00, 0x00,
  0xB5, 3, 0x14, 0x14, 0x14,
  0x6E, 32, 0x0B, 0x0B, 0x09, 0x09, 0x13, 0x13, 0x11, 0x11,
            0x16, 0x15, 0x01, 0x04, 0x00, 0x0D, 0x1D, 0x00,
            0x00, 0x1D, 0x0D, 0x00, 0x04, 0x08, 0x15, 0x16,
            0x12, 0x12, 0x14, 0x14, 0x0A, 0x0A, 0x0C, 0x0C,
  0x60, 4, 0x38, 0x1C, 0x13, 0x56,
  0x61, 4, 0xF8, 0x0A, 0x13, 0x56,
  0x62, 4, 0xF8, 0x0B, 0x13, 0x56,
  0x63, 4, 0x38, 0x1C, 0x13, 0x56,
  0x64, 6, 0x38, 0x20, 0x72, 0xF8, 0x13, 0x56,
  0x65, 6, 0x78, 0x1A, 0x70, 0x0B, 0x56, 0x13,
  0x66, 6, 0x38, 0x24, 0x72, 0xFC, 0x13, 0x56,
  0x68, 7, 0xB3, 0x08, 0x0E, 0x08, 0x0E, 0x0A, 0x0A,
  0x69, 7, 0xB3, 0x08, 0x0E, 0x08, 0x0E, 0x0A, 0x0A,
  0x6A, 2, 0x00, 0x00,
  0x3A, 1, 0x05,  // RGB565
  0x36, 1, 0x00,
  0x7C, 2, 0xB6, 0x29,
  0xAC, 1, 0x40, 0xC3, 1, 0x1A, 0xC4, 1, 0x24, 0xC9, 1, 0x2F,
  0xF0, 6, 0x11, 0x17, 0x08, 0x06, 0x05, 0x38,
  0xF1, 6, 0x4D, 0x72, 0x72, 0x2D, 0x34, 0x8F,
  0xF2, 6, 0x11, 0x17, 0x08, 0x06, 0x05, 0x38,
  0xF3, 6, 0x4D, 0x72, 0x72, 0x2D, 0x34, 0x8F,
  0xB4, 1, 0x0A, 0x35, 1, 0x00,
  0xFE, 0, 0xEE, 0,
};

static void mandar(const uint8_t *dados, int n, int dc) {
  digitalWrite(PIN_DC, dc);
  for (int i = 0; i < n; i += 4) {
    spi_transaction_t t = {};
    int k = min(4, n - i);
    t.flags = SPI_TRANS_USE_TXDATA;
    t.length = k * 8;
    memcpy(t.tx_data, dados + i, k);
    spi_device_polling_transmit(spi, &t);
  }
}

static void comando(uint8_t c, const uint8_t *dados = nullptr, int n = 0) {
  telaEsperar();
  mandar(&c, 1, LOW);
  if (n) mandar(dados, n, HIGH);
}

void telaIniciar() {
  pinMode(PIN_BL, OUTPUT);
  digitalWrite(PIN_BL, LOW);  // apagado ate haver imagem
  pinMode(PIN_DC, OUTPUT);
  pinMode(PIN_RST, OUTPUT);

  for (auto &f : faixa) f = (uint16_t *)heap_caps_malloc(LADO * FAIXA * 2, MALLOC_CAP_DMA);

  spi_bus_config_t bus = {};
  bus.mosi_io_num = PIN_SDA;
  bus.miso_io_num = -1;
  bus.sclk_io_num = PIN_SCL;
  bus.quadwp_io_num = -1;
  bus.quadhd_io_num = -1;
  bus.max_transfer_sz = LADO * FAIXA * 2;
  ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
  spi_device_interface_config_t dev = {};
  dev.mode = 0;
  dev.clock_speed_hz = SPI_HZ;
  dev.spics_io_num = PIN_CS;
  dev.queue_size = 1;
  ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &dev, &spi));

  digitalWrite(PIN_RST, HIGH); delay(20);
  digitalWrite(PIN_RST, LOW);  delay(20);
  digitalWrite(PIN_RST, HIGH); delay(120);

  for (size_t i = 0; i < sizeof(INICIO); i += 2 + INICIO[i + 1])
    comando(INICIO[i], INICIO + i + 2, INICIO[i + 1]);
  if (TELA_INVERTIDA) comando(0x21);
  comando(0x11);
  delay(120);
  telaPreta();
  comando(0x29);
  delay(20);

  ledcAttach(PIN_BL, 5000, 8);
}

void telaBrilho(int p) { ledcWrite(PIN_BL, constrain(p, 0, 100) * 255 / 100); }

void telaRotacao(int r) {
  static const uint8_t M[4] = {0x00, 0x60, 0xC0, 0xA0};
  uint8_t m = M[r & 3] | (TELA_BGR ? 0x08 : 0);
  comando(0x36, &m, 1);
}

uint16_t *telaFaixaLivre() { return faixa[livre]; }

void telaEsperar() {
  if (!enviando) return;
  spi_transaction_t *fim;
  spi_device_get_trans_result(spi, &fim, portMAX_DELAY);
  enviando = false;
}

void telaEnviar(int x, int y, int w, int h) {
  int x1 = x + w - 1, y1 = y + h - 1;
  uint8_t cx[4] = {uint8_t(x >> 8), uint8_t(x), uint8_t(x1 >> 8), uint8_t(x1)};
  uint8_t cy[4] = {uint8_t(y >> 8), uint8_t(y), uint8_t(y1 >> 8), uint8_t(y1)};
  comando(0x2A, cx, 4);
  comando(0x2B, cy, 4);
  comando(0x2C);
  digitalWrite(PIN_DC, HIGH);
  envio = {};
  envio.length = w * h * 16;
  envio.tx_buffer = faixa[livre];
  ESP_ERROR_CHECK(spi_device_queue_trans(spi, &envio, portMAX_DELAY));
  enviando = true;
  livre ^= 1;
}

void telaPreta() { telaTexto(nullptr, 0); }

void telaTexto(const LinhaTexto *linhas, int n) {
  constexpr int ESPACO = 12;
  int altura = -ESPACO;
  for (int i = 0; i < n; i++) altura += linhas[i].tamanho * 8 + ESPACO;

  for (int y0 = 0; y0 < LADO; y0 += FAIXA) {
    int h = min(FAIXA, LADO - y0);
    uint16_t *p = telaFaixaLivre();
    memset(p, 0, LADO * FAIXA * 2);
    int topo = (LADO - altura) / 2;
    for (int i = 0; i < n; i++) {
      const LinhaTexto &l = linhas[i];
      int s = l.tamanho, letras = strlen(l.texto);
      int x0 = (LADO - letras * 6 * s + s) / 2;
      uint16_t cor = l.cor << 8 | l.cor >> 8;
      for (int y = max(y0, topo); y < min(y0 + h, topo + 7 * s); y++) {
        uint16_t *destino = p + (y - y0) * LADO;
        int bit = (y - topo) / s;
        for (int x = max(0, x0); x < min(LADO, x0 + letras * 6 * s); x++) {
          int col = (x - x0) / s;
          uint8_t c = l.texto[col / 6];
          if (col % 6 == 5) continue;
          if (c < 32 || c > 126) c = '?';
          if (FONTE[c - 32][col % 6] >> bit & 1) destino[x] = cor;
        }
      }
      topo += s * 8 + ESPACO;
    }
    telaEnviar(0, y0, LADO, h);
  }
  telaEsperar();
}
