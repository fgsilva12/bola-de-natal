// Display redondo GC9B72 360x360 por SPI
#pragma once
#include <stdint.h>

void telaIniciar();
void telaBrilho(int porcento);
void telaRotacao(int r);                         // 0 a 3 (x 90 graus)
uint16_t *telaFaixaLivre();                      // memoria para LADO x FAIXA pixels
void telaEnviar(int x, int y, int w, int h);     // envia a faixa livre e passa para a outra
void telaEsperar();
void telaPreta();

struct LinhaTexto { const char *texto; uint8_t tamanho; uint16_t cor; };
void telaTexto(const LinhaTexto *linhas, int n); // centralizado, so letras sem acento
