/*
 * A regra de quando atualizar o firmware (PROTOCOLO.md, "versao" do mapa e "Atualização") e as contas puras da
 * atualização: juntar a url relativa ao endereço base e conferir o sha256.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "luz_mapa.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    LUZ_ATZ_NADA = 0,
    LUZ_ATZ_JA,             /* abaixo da mínima: antes de acender qualquer nicho */
    LUZ_ATZ_QUANDO_VAZIO,   /* abaixo da atual: quando o quadro estiver sem nada aceso */
} luz_atz_regra_t;

luz_atz_regra_t luz_atz_regra(int versao_propria, const luz_versao_publicada_t *publicada);

/* Com a regra, se é para começar agora. tem_quadro: já chegou um quadro nesta conexão; acesos: quantos valem. */
bool luz_atz_comecar(luz_atz_regra_t regra, bool tem_quadro, int acesos);

/* base "https://app.mono.log.br" (com ou sem '/' no fim, com ou sem caminho) + url ("/colmeia-luz.bin"); a url
 * absoluta (http:// ou https://) vale como veio. */
bool luz_url_juntar(const char *base, const char *url, char *saida, size_t capacidade);

/* Compara o sha256 calculado (32 bytes) com o texto hexadecimal do mapa (maiúsculas ou minúsculas). */
bool luz_sha256_confere(const uint8_t sha[32], const char *hex);

#ifdef __cplusplus
}
#endif
