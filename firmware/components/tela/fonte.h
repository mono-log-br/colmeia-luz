#pragma once

#include <stdint.h>

#define FONTE_LARGURA 8
#define FONTE_ALTURA 16

/* Os 16 bytes do glifo (uma linha por byte, bit 7 à esquerda); '?' para o que a fonte não tem. */
const uint8_t *fonte_glifo(uint32_t codigo);
