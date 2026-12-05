#pragma once

#include <stdint.h>

#define FONTE_LARGURA 12
#define FONTE_ALTURA 24
#define FONTE_GRANDE_LARGURA 16
#define FONTE_GRANDE_ALTURA 32

/* Os 48 bytes do glifo 12x24 (uma linha por 2 bytes, o mais alto primeiro, bit 15 à esquerda; os 4 de baixo
 * sobram); '?' para o que a fonte não tem. */
const uint8_t *fonte_glifo(uint32_t codigo);

/* Os 64 bytes do glifo 16x32 (uma linha por 2 bytes, o mais alto primeiro, bit 15 à esquerda). */
const uint8_t *fonte_glifo_grande(uint32_t codigo);
