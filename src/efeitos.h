// Transicoes entre duas fotos. Nao depende do Arduino nem do display.
// As fotos A (atual) e B (proxima) chegam em meia resolucao, 180x180 RGB565.
#pragma once
#include <stdint.h>

constexpr int LADO = 360;   // tela
constexpr int MEIO = 180;   // foto em meia resolucao
constexpr int FAIXA = 16;   // linhas enviadas de cada vez

// A ordem e a mesma da lista EFEITOS em web/pagina.html
enum Efeito : uint8_t {
  FX_CORTE, FX_FUSAO, FX_PISCAR, FX_CIRCULO, FX_CORTINA,
  FX_PERSIANA, FX_DESLIZAR, FX_ZOOM, FX_NEVE, FX_BRILHO, FX_TOTAL
};

extern "C" {
void efeitoPreparar(int fx, uint32_t semente);
void efeitoQuadro(int t);  // andamento: 0 (so A) a 256 (so B)
// Trecho da faixa que aparece na tela redonda, em pixels pares
void faixaVisivel(int y0, int *xa, int *xb);
// Monta FAIXA linhas a partir de y0, colunas xa..xb-1, ja na ordem de bytes do display
void efeitoFaixa(const uint16_t *a, const uint16_t *b, int y0, int xa, int xb, uint16_t *saida);
}
