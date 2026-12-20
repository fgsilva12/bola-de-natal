// Tudo o que muda de uma montagem para outra fica aqui.
#pragma once

// Ligacao do display GC9B72 no ESP32-C3 Super Mini
#define PIN_SCL 6    // SCL (clock SPI)
#define PIN_SDA 7    // SDA (dados SPI)
#define PIN_CS  10   // CS
#define PIN_DC  5    // DC
#define PIN_RST 4    // RST
#define PIN_BL  3    // BL (luz de fundo)
#define PIN_BOTAO 9  // botao BOOT da propria placa

// Se a imagem sair com chuvisco, baixe para 20000000.
#define SPI_HZ 40000000

// Se as cores sairem em negativo, troque para 1.
#define TELA_INVERTIDA 0
// Se vermelho e azul sairem trocados, troque para 1.
#define TELA_BGR 0

// Valores de fabrica. Depois disso, mudam pela pagina.
#define WIFI_NOME_PADRAO  "Bola de Natal"
#define WIFI_SENHA_PADRAO "boladenatal"

#define WIFI_MINUTOS 3    // sem ninguem na pagina por este tempo, o Wi-Fi desliga
#define AVISO_SEGUNDOS 6  // quanto tempo o aviso do Wi-Fi aparece ao ligar
#define FOTO_MAX_BYTES 80000
