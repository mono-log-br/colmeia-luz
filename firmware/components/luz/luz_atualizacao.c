#include "luz_atualizacao.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

luz_atz_regra_t luz_atz_regra(int versao_propria, const luz_versao_publicada_t *publicada)
{
    if (publicada == NULL || !publicada->presente || publicada->url[0] == '\0') {
        return LUZ_ATZ_NADA;
    }
    if (versao_propria < publicada->minima) {
        return LUZ_ATZ_JA;
    }
    if (versao_propria < publicada->atual) {
        return LUZ_ATZ_QUANDO_VAZIO;
    }
    return LUZ_ATZ_NADA;
}

bool luz_atz_comecar(luz_atz_regra_t regra, bool tem_quadro, int acesos)
{
    switch (regra) {
    case LUZ_ATZ_JA:
        return true;
    case LUZ_ATZ_QUANDO_VAZIO:
        return tem_quadro && acesos == 0;
    default:
        return false;
    }
}

static bool comeca_com(const char *texto, const char *prefixo)
{
    return strncmp(texto, prefixo, strlen(prefixo)) == 0;
}

bool luz_url_juntar(const char *base, const char *url, char *saida, size_t capacidade)
{
    if (base == NULL || url == NULL || saida == NULL || capacidade == 0) {
        return false;
    }
    int n;
    if (comeca_com(url, "http://") || comeca_com(url, "https://")) {
        n = snprintf(saida, capacidade, "%s", url);
    } else {
        /* Relativa ao endereço base, com o caminho dele (o stage pode estar num caminho). */
        size_t tam = strlen(base);
        while (tam > 0 && base[tam - 1] == '/') {
            tam--;
        }
        n = snprintf(saida, capacidade, "%.*s%s%s", (int)tam, base, url[0] == '/' ? "" : "/", url);
    }
    return n > 0 && (size_t)n < capacidade;
}

bool luz_sha256_confere(const uint8_t sha[32], const char *hex)
{
    static const char digitos[] = "0123456789abcdef";
    if (hex == NULL || strlen(hex) != 64) {
        return false;
    }
    for (int i = 0; i < 32; i++) {
        if (tolower((unsigned char)hex[2 * i]) != digitos[sha[i] >> 4] ||
            tolower((unsigned char)hex[2 * i + 1]) != digitos[sha[i] & 0x0F]) {
            return false;
        }
    }
    return true;
}
