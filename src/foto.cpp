#include "foto.h"
#include <Arduino.h>
#include <LittleFS.h>
#include <esp32c3/rom/tjpgd.h>
#include "efeitos.h"
#include "tela.h"

struct Leitura { File arquivo; uint16_t *destino; };
static uint8_t trabalho[4096];

static UINT ler(JDEC *j, BYTE *buf, UINT n) {
  File &f = ((Leitura *)j->device)->arquivo;
  if (buf) return f.read(buf, n);
  return f.seek(n, SeekCur) ? n : 0;
}

static inline uint16_t cor565(const uint8_t *p) {
  return (p[0] & 0xF8) << 8 | (p[1] & 0xFC) << 3 | p[2] >> 3;
}

static UINT paraMemoria(JDEC *j, void *bloco, JRECT *r) {
  const uint8_t *p = (const uint8_t *)bloco;
  uint16_t *destino = ((Leitura *)j->device)->destino;
  for (int y = r->top; y <= r->bottom; y++)
    for (int x = r->left; x <= r->right; x++, p += 3)
      if (x < MEIO && y < MEIO) destino[y * MEIO + x] = cor565(p);
  return 1;
}

static UINT paraTela(JDEC *, void *bloco, JRECT *r) {
  const uint8_t *p = (const uint8_t *)bloco;
  uint16_t *faixa = telaFaixaLivre();
  for (int y = 0; y <= r->bottom - r->top; y++) {
    uint16_t *d = faixa + y * LADO + r->left;
    for (int x = r->left; x <= r->right; x++, p += 3) *d++ = __builtin_bswap16(cor565(p));
  }
  if (r->right == LADO - 1) telaEnviar(0, r->top, LADO, r->bottom - r->top + 1);
  return 1;
}

static bool abrir(const char *caminho, Leitura &l, JDEC &j) {
  l.arquivo = LittleFS.open(caminho, "r");
  return l.arquivo && jd_prepare(&j, ler, trabalho, sizeof trabalho, &l) == JDR_OK &&
         j.width == LADO && j.height == LADO;
}

bool fotoValida(const char *caminho) {
  Leitura l; JDEC j;
  return abrir(caminho, l, j);
}

bool fotoMeia(const char *caminho, uint16_t *destino) {
  Leitura l; JDEC j;
  l.destino = destino;
  return abrir(caminho, l, j) && jd_decomp(&j, paraMemoria, 1) == JDR_OK;
}

bool fotoNaTela(const char *caminho) {
  Leitura l; JDEC j;
  bool ok = abrir(caminho, l, j) && jd_decomp(&j, paraTela, 0) == JDR_OK;
  telaEsperar();
  return ok;
}
