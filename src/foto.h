// Leitura dos JPEG 360x360 com o decodificador que ja vem na ROM do ESP32-C3
#pragma once
#include <stdint.h>

bool fotoValida(const char *caminho);                  // JPEG que a ROM abre, em 360x360
bool fotoMeia(const char *caminho, uint16_t *destino); // 180x180 para as transicoes
bool fotoNaTela(const char *caminho);                  // resolucao cheia, direto no display
