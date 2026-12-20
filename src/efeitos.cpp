#include "efeitos.h"

static int fx, t, e;              // efeito, andamento linear e andamento suavizado
static uint16_t la[LADO], lb[LADO];

struct Floco { int16_t x, y0, queda, r, balanco; };
constexpr int N_FLOCOS = 110;
static Floco flocos[N_FLOCOS];

static uint32_t sorteio;
static uint32_t sortear() {
  sorteio ^= sorteio << 13; sorteio ^= sorteio >> 17; sorteio ^= sorteio << 5;
  return sorteio;
}

static inline uint16_t media(uint16_t p, uint16_t q) {
  return (p & q) + (((p ^ q) & 0xF7DE) >> 1);
}
// n: 0 = so p, 32 = so q
static inline uint16_t misturar(uint32_t p, uint32_t q, uint32_t n) {
  p = (p | p << 16) & 0x07E0F81F;
  q = (q | q << 16) & 0x07E0F81F;
  uint32_t r = (p + ((q - p) * n >> 5)) & 0x07E0F81F;
  return r | r >> 16;
}
static int raiz(int n) {
  int r = 0;
  for (int b = 256; b; b >>= 1) if ((r + b) * (r + b) <= n) r += b;
  return r;
}

// Amplia uma linha de 180 para 360 pixels, interpolando
static void linha(const uint16_t *foto, int y, uint16_t *saida) {
  const uint16_t *p = foto + (y >> 1) * MEIO;
  const uint16_t *q = (y & 1) && (y >> 1) < MEIO - 1 ? p + MEIO : p;
  uint16_t c = media(p[0], q[0]);
  for (int i = 0; i < MEIO - 1; i++) {
    uint16_t prox = media(p[i + 1], q[i + 1]);
    *saida++ = c;
    *saida++ = media(c, prox);
    c = prox;
  }
  *saida++ = c;
  *saida = c;
}

void efeitoPreparar(int efeito, uint32_t semente) {
  fx = efeito;
  sorteio = semente | 1;
  for (auto &f : flocos) {
    f.x = sortear() % LADO;
    f.y0 = -10 - (int)(sortear() % 420);
    f.queda = 810 + sortear() % 250;               // todos saem por baixo antes do fim
    f.r = 2 + sortear() % 6;
    f.balanco = 6 + sortear() % 18;
  }
}

void efeitoQuadro(int andamento) {
  t = andamento < 0 ? 0 : andamento > 256 ? 256 : andamento;
  e = t * t * (768 - 2 * t) >> 16;
}

void faixaVisivel(int y0, int *xa, int *xb) {
  // a linha da faixa mais perto do centro e a mais larga
  int y1 = y0 + FAIXA - 1;
  int d = y1 < MEIO ? MEIO - 1 - y1 : y0 >= MEIO ? y0 - MEIO : 0;
  int w = (raiz(MEIO * MEIO - d * d) + 2) & ~1;
  if (w > MEIO) w = MEIO;
  *xa = MEIO - w;
  *xb = MEIO + w;
}

static void desenharFlocos(int y, uint16_t *l) {
  for (auto &f : flocos) {
    int dy = y - (f.y0 + (f.queda * t >> 8));
    if (dy < -f.r || dy > f.r) continue;
    int fase = (t * 3 + f.y0) & 127;               // vai e volta
    int cx = f.x + ((fase < 64 ? fase : 127 - fase) * f.balanco >> 6);
    int w = raiz(f.r * f.r - dy * dy);
    for (int x = cx - w; x <= cx + w; x++)
      if (x >= 0 && x < LADO) l[x] = 0xFFFF;
  }
}

// Devolve a linha pronta em la
static void montarLinha(const uint16_t *a, const uint16_t *b, int y) {
  switch (fx) {
    case FX_FUSAO:
    case FX_NEVE: {
      int n = fx == FX_FUSAO ? t >> 3 : t < 64 ? 0 : t > 192 ? 32 : (t - 64) >> 2;
      linha(a, y, la);
      linha(b, y, lb);
      for (int x = 0; x < LADO; x++) la[x] = misturar(la[x], lb[x], n);
      if (fx == FX_NEVE) desenharFlocos(y, la);
      break;
    }
    case FX_PISCAR: {                              // escurece A, depois acende B
      linha(t < 128 ? a : b, y, la);
      int n = (t < 128 ? 128 - t : t - 128) >> 2;
      for (int x = 0; x < LADO; x++) la[x] = misturar(0, la[x], n);
      break;
    }
    case FX_CIRCULO:
    case FX_CORTINA: {                             // B aparece do centro para fora
      int w = e * (MEIO + 2) >> 8;
      if (fx == FX_CIRCULO) {
        int d = y - MEIO, q = w * w - d * d;
        w = q > 0 ? raiz(q) : 0;
      }
      if (w > MEIO) w = MEIO;
      linha(a, y, la);
      linha(b, y, lb);
      for (int x = MEIO - w; x < MEIO + w; x++) la[x] = lb[x];
      break;
    }
    case FX_PERSIANA:
      linha(y % 36 < (e * 36 >> 8) ? b : a, y, la);
      break;
    case FX_DESLIZAR: {
      int d = e * LADO >> 8;
      linha(a, y, la);
      linha(b, y, lb);
      for (int x = 0; x < LADO - d; x++) la[x] = la[x + d];
      for (int x = LADO - d; x < LADO; x++) la[x] = lb[x - (LADO - d)];
      break;
    }
    case FX_ZOOM: {                                // A cresce ate 2x e some em B
      int passo = 65536 * 256 / (256 + e);
      static uint16_t orig[LADO];
      linha(a, MEIO + ((y - MEIO) * passo >> 16), orig);
      linha(b, y, lb);
      int n = e >> 3, sx = (MEIO << 16) - MEIO * passo;
      for (int x = 0; x < LADO; x++, sx += passo)
        la[x] = misturar(orig[sx >> 16], lb[x], n);
      break;
    }
    case FX_BRILHO: {                              // a foto se troca em pontinhos que cintilam
      linha(a, y, la);
      linha(b, y, lb);
      int limite = t * 288 >> 8;
      for (int c = 0; c < LADO / 4; c++) {
        uint32_t h = (c * 374761393u + (y >> 2) * 668265263u);
        h = (h ^ h >> 13) * 1274126177u;
        int d = limite - (int)(h >> 24);
        if (d <= 0) continue;
        uint16_t *p = la + c * 4, *q = lb + c * 4;
        if (d < 32) { uint16_t cor = h & 0x10000 ? 0xFFFF : 0xFEC8; p[0] = p[1] = p[2] = p[3] = cor; }
        else { p[0] = q[0]; p[1] = q[1]; p[2] = q[2]; p[3] = q[3]; }
      }
      break;
    }
    default:
      linha(b, y, la);
  }
}

void efeitoFaixa(const uint16_t *a, const uint16_t *b, int y0, int xa, int xb, uint16_t *saida) {
  for (int y = y0; y < y0 + FAIXA && y < LADO; y++) {
    montarLinha(a, b, y);
    for (int x = xa; x < xb; x++) *saida++ = la[x] << 8 | la[x] >> 8;
  }
}
