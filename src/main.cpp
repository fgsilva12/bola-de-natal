// Bola de Natal: porta-retratos redondo com ESP32-C3 e display GC9B72.
// Ao ligar, mostra as fotos e abre um Wi-Fi proprio por alguns minutos para manutencao.
#include <Arduino.h>
#include <DNSServer.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <algorithm>
#include <vector>
#include "config.h"
#include "efeitos.h"
#include "foto.h"
#include "tela.h"

extern const char PAGINA[] asm("_binary_web_pagina_html_start");

struct {
  int tempo, duracao, brilho, rotacao;  // s, ms, %, x90 graus
  uint32_t efeitos;                     // um bit por efeito
  bool aleatoria;
  String nome, senha;
} cfg;

static Preferences prefs;
static WebServer web(80);
static DNSServer dns;
static std::vector<uint16_t> fotos;     // numeros dos arquivos, em ordem
static uint16_t *atualMeia, *proxMeia;  // fotos em meia resolucao
static int atual = -1;                  // numero da foto na tela, -1 = nenhuma
static uint32_t trocaEm = 0;

static bool wifiLigado = false, reiniciarWifi = false, encerrar = false;
static uint32_t ultimoUso = 0;          // ultimo sinal de vida da pagina
static bool paginaAberta = false;

static const char *TEMP = "/envio.tmp";
static String caminho(int n) { char s[16]; snprintf(s, sizeof s, "/f/%05d.jpg", n); return s; }

// ---------- configuracao ----------
static void lerConfig() {
  prefs.begin("bola");
  cfg.tempo = prefs.getInt("tempo", 10);
  cfg.duracao = prefs.getInt("duracao", 1200);
  cfg.brilho = prefs.getInt("brilho", 80);
  cfg.rotacao = prefs.getInt("rotacao", 0);
  cfg.efeitos = prefs.getUInt("efeitos", ((1 << FX_TOTAL) - 1) & ~(1 << FX_CORTE));
  cfg.aleatoria = prefs.getBool("aleatoria", false);
  cfg.nome = prefs.getString("nome", WIFI_NOME_PADRAO);
  cfg.senha = prefs.getString("senha", WIFI_SENHA_PADRAO);
}

static void listarFotos() {
  fotos.clear();
  LittleFS.mkdir("/f");
  File dir = LittleFS.open("/f");
  while (File f = dir.openNextFile()) {
    int n = atoi(f.name());
    if (n > 0) fotos.push_back(n);
  }
  std::sort(fotos.begin(), fotos.end());
}

// ---------- apresentacao ----------
static void avisoWifi() {
  bool vazia = fotos.empty();
  LinhaTexto l[] = {
    {vazia ? "SEM FOTOS" : "BOLA DE NATAL", 3, 0xFEC8},
    {"Conecte no Wi-Fi", 2, 0xFFFF},
    {cfg.nome.c_str(), uint8_t(cfg.nome.length() > 17 ? 1 : cfg.nome.length() > 13 ? 2 : 3), 0x9FF3},
    {"e abra no navegador", 2, 0xFFFF},
    {"192.168.4.1", 3, 0x9FF3},
  };
  telaTexto(l, 5);
  atual = -1;
}

static int sortearEfeito() {
  int total = __builtin_popcount(cfg.efeitos);
  if (!total) return FX_CORTE;
  int n = random(total);
  for (int i = 0; i < FX_TOTAL; i++)
    if (cfg.efeitos >> i & 1 && n-- == 0) return i;
  return FX_CORTE;
}

static bool mostrar(int n, int fx) {
  String arq = caminho(n);
  bool memoria = atualMeia && proxMeia;
  if (!fotoValida(arq.c_str())) return false;
  if (memoria && !fotoMeia(arq.c_str(), proxMeia)) return false;

  if (memoria && fx != FX_CORTE) {
    if (atual < 0) memset(atualMeia, 0, MEIO * MEIO * 2);
    efeitoPreparar(fx, esp_random());
    uint32_t inicio = millis();
    int quadros = 0;
    for (int t = 0; t < 256;) {
      t = min<uint32_t>(256, (millis() - inicio) * 256 / cfg.duracao);
      efeitoQuadro(t);
      for (int y = 0; y < LADO; y += FAIXA) {
        int xa, xb;
        faixaVisivel(y, &xa, &xb);
        efeitoFaixa(atualMeia, proxMeia, y, xa, xb, telaFaixaLivre());
        telaEnviar(xa, y, xb - xa, min(FAIXA, LADO - y));
      }
      quadros++;
    }
    Serial.printf("efeito %d: %d quadros em %lu ms\n", fx, quadros, millis() - inicio);
  }
  fotoNaTela(arq.c_str());
  std::swap(atualMeia, proxMeia);
  atual = n;
  trocaEm = millis();
  return true;
}

static int proxima() {
  if (fotos.empty()) return -1;
  if (cfg.aleatoria && fotos.size() > 1) {
    int n;
    do n = fotos[random(fotos.size())]; while (n == atual);
    return n;
  }
  auto i = std::upper_bound(fotos.begin(), fotos.end(), atual);
  return i == fotos.end() ? fotos.front() : *i;
}

static void avancar() {
  trocaEm = millis();
  int n = proxima();
  if (n < 0 || n == atual) return;
  if (!wifiLigado) setCpuFrequencyMhz(160);
  if (!mostrar(n, sortearEfeito())) {  // arquivo estragado: pula ate a proxima vez que ligar
    Serial.printf("foto %d nao abriu\n", n);
    fotos.erase(std::find(fotos.begin(), fotos.end(), n));
  }
  if (!wifiLigado) setCpuFrequencyMhz(80);  // economiza bateria com a foto parada
}

// ---------- pagina ----------
static void responder(int codigo, const char *msg) { web.send(codigo, "text/plain; charset=utf-8", msg); }

static void usar() {  // a pagina esta aberta: segura o Wi-Fi e pausa a apresentacao
  ultimoUso = millis();
  paginaAberta = true;
}

static String aspas(const String &s) {
  String r = "\"";
  for (char c : s) {
    if (c == '"' || c == '\\') r += '\\';
    if ((uint8_t)c >= 32) r += c;
  }
  return r + "\"";
}

static void apiEstado() {
  usar();
  String j = "{\"fotos\":[";
  for (size_t i = 0; i < fotos.size(); i++) { if (i) j += ','; j += fotos[i]; }
  j += "],\"usado\":" + String(LittleFS.usedBytes()) + ",\"total\":" + String(LittleFS.totalBytes());
  j += ",\"tempo\":" + String(cfg.tempo) + ",\"duracao\":" + String(cfg.duracao);
  j += ",\"brilho\":" + String(cfg.brilho) + ",\"rotacao\":" + String(cfg.rotacao);
  j += ",\"efeitos\":" + String(cfg.efeitos) + ",\"aleatoria\":" + (cfg.aleatoria ? "1" : "0");
  j += ",\"nome\":" + aspas(cfg.nome) + "}";
  web.send(200, "application/json", j);
}

static File envio;
static const char *erroEnvio;
static void receberFoto() {
  HTTPUpload &u = web.upload();
  if (u.status == UPLOAD_FILE_START) {
    usar();
    erroEnvio = nullptr;
    if (LittleFS.totalBytes() - LittleFS.usedBytes() < FOTO_MAX_BYTES) { erroEnvio = "Memória cheia"; return; }
    envio = LittleFS.open(TEMP, "w");
    if (!envio) erroEnvio = "Não consegui gravar";
  } else if (u.status == UPLOAD_FILE_WRITE && !erroEnvio) {
    if (u.totalSize + u.currentSize > FOTO_MAX_BYTES) erroEnvio = "Foto grande demais";
    else if (envio.write(u.buf, u.currentSize) != u.currentSize) erroEnvio = "Memória cheia";
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    erroEnvio = "Envio interrompido";
  }
  if (envio && (erroEnvio || u.status == UPLOAD_FILE_END)) envio.close();
}

static void apiFoto() {
  usar();
  if (!erroEnvio && !fotoValida(TEMP)) erroEnvio = "Arquivo não é uma foto 360x360 válida";
  int n = fotos.empty() ? 1 : fotos.back() + 1;
  if (!erroEnvio && !LittleFS.rename(TEMP, caminho(n))) erroEnvio = "Não consegui gravar";
  if (erroEnvio) {
    LittleFS.remove(TEMP);
    responder(400, erroEnvio);
    return;
  }
  fotos.push_back(n);
  responder(200, String(n).c_str());
  mostrar(n, FX_CORTE);
}

static bool fotoPedida(int &n) {
  n = web.arg("n").toInt();
  if (std::binary_search(fotos.begin(), fotos.end(), n)) return true;
  responder(404, "Foto não encontrada");
  return false;
}

static void apiApagar() {
  usar();
  int n;
  if (!fotoPedida(n)) return;
  LittleFS.remove(caminho(n));
  fotos.erase(std::find(fotos.begin(), fotos.end(), n));
  responder(200, "ok");
  if (n != atual) return;
  if (fotos.empty()) avisoWifi();
  else mostrar(proxima(), FX_CORTE);
}

static void apiConfig() {
  usar();
  auto num = [](const char *nome, int &valor, int minimo, int maximo) {
    if (!web.hasArg(nome)) return;
    valor = constrain(web.arg(nome).toInt(), minimo, maximo);
    if (prefs.getInt(nome, -1) != valor) prefs.putInt(nome, valor);
  };
  int rot = cfg.rotacao;
  num("tempo", cfg.tempo, 2, 3600);
  num("duracao", cfg.duracao, 300, 5000);
  num("brilho", cfg.brilho, 5, 100);
  num("rotacao", cfg.rotacao, 0, 3);
  if (web.hasArg("efeitos")) prefs.putUInt("efeitos", cfg.efeitos = web.arg("efeitos").toInt() & ((1 << FX_TOTAL) - 1));
  if (web.hasArg("aleatoria")) prefs.putBool("aleatoria", cfg.aleatoria = web.arg("aleatoria") == "1");
  responder(200, "ok");
  telaBrilho(cfg.brilho);
  if (rot != cfg.rotacao) {
    telaRotacao(cfg.rotacao);
    if (atual > 0) fotoNaTela(caminho(atual).c_str());
    else avisoWifi();
  }
}

static void apiWifi() {
  usar();
  String nome = web.arg("nome"), senha = web.arg("senha");
  nome.trim();
  if (nome.length() < 1 || nome.length() > 31) return responder(400, "O nome precisa ter de 1 a 31 letras");
  if (senha.length() && (senha.length() < 8 || senha.length() > 63)) return responder(400, "A senha precisa ter de 8 a 63 letras");
  prefs.putString("nome", cfg.nome = nome);
  if (senha.length()) prefs.putString("senha", cfg.senha = senha);
  responder(200, "ok");
  reiniciarWifi = true;
}

static void ligarWifi() {
  setCpuFrequencyMhz(160);
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(cfg.nome.c_str(), cfg.senha.c_str());
  WiFi.setTxPower(WIFI_POWER_8_5dBm);  // o C3 Super Mini costuma falhar em potencia maxima
  dns.start(53, "*", WiFi.softAPIP());
  web.begin();
  wifiLigado = true;
  paginaAberta = false;
  ultimoUso = millis();
  Serial.printf("Wi-Fi ligado, memoria livre %u\n", ESP.getFreeHeap());
}

static void desligarWifi() {
  web.stop();
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  wifiLigado = paginaAberta = false;
  setCpuFrequencyMhz(80);
  Serial.println("Wi-Fi desligado");
}

static void prepararPagina() {
  web.on("/", HTTP_GET, [] { web.sendHeader("Cache-Control", "no-store"); web.send_P(200, "text/html; charset=utf-8", PAGINA); });
  web.on("/api/estado", HTTP_GET, apiEstado);
  web.on("/api/foto", HTTP_POST, apiFoto, receberFoto);
  web.on("/api/foto", HTTP_GET, [] {
    int n;
    if (!fotoPedida(n)) return;
    File f = LittleFS.open(caminho(n), "r");
    web.sendHeader("Cache-Control", "no-store");
    web.streamFile(f, "image/jpeg");
  });
  web.on("/api/apagar", HTTP_POST, apiApagar);
  web.on("/api/mostrar", HTTP_POST, [] {
    usar();
    int n;
    if (!fotoPedida(n)) return;
    responder(200, "ok");
    mostrar(n, FX_FUSAO);
  });
  web.on("/api/testar", HTTP_POST, [] {
    usar();
    if (fotos.empty()) return responder(400, "Envie uma foto primeiro");
    responder(200, "ok");
    mostrar(proxima(), constrain(web.arg("efeito").toInt(), 0, FX_TOTAL - 1));
  });
  web.on("/api/config", HTTP_POST, apiConfig);
  web.on("/api/wifi", HTTP_POST, apiWifi);
  web.on("/api/aberta", HTTP_POST, [] { usar(); responder(200, "ok"); });
  web.on("/api/terminar", HTTP_POST, [] {
    usar();
    if (fotos.empty()) return responder(400, "Envie uma foto primeiro");
    responder(200, "ok");
    encerrar = true;
  });
  web.onNotFound([] {
    web.sendHeader("Location", "http://192.168.4.1/");
    web.send(302, "text/plain", "");
  });
}

// ---------- botao BOOT: toque abre o Wi-Fi, 5 s volta nome e senha de fabrica ----------
static void verBotao() {
  static uint32_t desde = 0;
  static bool feito = false;
  if (digitalRead(PIN_BOTAO) == HIGH) {
    if (desde && !feito && millis() - desde > 40 && !wifiLigado) { ligarWifi(); avisoWifi(); trocaEm = millis(); }
    desde = 0;
    feito = false;
    return;
  }
  if (!desde) desde = millis() | 1;
  if (!feito && millis() - desde > 5000) {
    feito = true;
    prefs.remove("nome");
    prefs.remove("senha");
    cfg.nome = WIFI_NOME_PADRAO;
    cfg.senha = WIFI_SENHA_PADRAO;
    reiniciarWifi = true;
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BOTAO, INPUT_PULLUP);
  // reserva primeiro, enquanto a memoria esta inteira
  atualMeia = (uint16_t *)malloc(MEIO * MEIO * 2);
  proxMeia = (uint16_t *)malloc(MEIO * MEIO * 2);
  lerConfig();
  telaIniciar();
  telaRotacao(cfg.rotacao);
  if (!LittleFS.begin(true)) Serial.println("memoria de fotos nao abriu");
  LittleFS.remove(TEMP);
  listarFotos();
  prepararPagina();
  avisoWifi();
  telaBrilho(cfg.brilho);
  ligarWifi();
  trocaEm = millis();
  Serial.printf("%u fotos, %u de %u bytes usados\n", fotos.size(), LittleFS.usedBytes(), LittleFS.totalBytes());
}

void loop() {
  verBotao();
  if (wifiLigado) {
    dns.processNextRequest();
    web.handleClient();
    uint32_t parado = millis() - ultimoUso;
    if (paginaAberta && parado > 45000) paginaAberta = false;  // pagina fechada: volta a apresentar
    if (encerrar || (!fotos.empty() && parado > WIFI_MINUTOS * 60000UL)) {
      delay(300);  // deixa a resposta chegar ao celular
      encerrar = false;
      desligarWifi();
    }
  }
  if (reiniciarWifi) {
    delay(300);
    reiniciarWifi = false;
    if (wifiLigado) desligarWifi();
    ligarWifi();
    avisoWifi();
    trocaEm = millis();
  }
  uint32_t espera = (atual < 0 ? AVISO_SEGUNDOS : cfg.tempo) * 1000UL;
  if (!paginaAberta && !fotos.empty() && millis() - trocaEm > espera) avancar();
  delay(wifiLigado ? 2 : 20);
}
