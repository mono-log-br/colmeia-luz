#include "luz_painel.h"

#include <stdio.h>

#include "luz_pareamento.h"

luz_sinal_wifi_t luz_painel_qualidade(int rssi_dbm)
{
    if (rssi_dbm >= -55) {
        return LUZ_SINAL_OTIMO;
    }
    if (rssi_dbm >= -67) {
        return LUZ_SINAL_BOM;
    }
    if (rssi_dbm >= -75) {
        return LUZ_SINAL_REGULAR;
    }
    return LUZ_SINAL_FRACO;
}

void luz_painel_sinal(int rssi_dbm, char *saida, size_t capacidade)
{
    static const char *const nomes[] = { "ótimo", "bom", "regular", "fraco" };
    snprintf(saida, capacidade, "%d dBm (%s)", rssi_dbm, nomes[luz_painel_qualidade(rssi_dbm)]);
}

void luz_painel_ha(int64_t decorrido_ms, char *saida, size_t capacidade)
{
    int64_t s = decorrido_ms / 1000;
    if (s < 2) {
        snprintf(saida, capacidade, "agora");
    } else if (s < 60) {
        snprintf(saida, capacidade, "há %d s", (int)s);
    } else if (s < 3600) {
        snprintf(saida, capacidade, "há %d min", (int)(s / 60));
    } else {
        snprintf(saida, capacidade, "há %d h", (int)(s / 3600));
    }
}

static const char *pular_espacos(const char *p)
{
    while (*p == ' ') {
        p++;
    }
    return p;
}

size_t luz_painel_quebrar(const char *texto, int max_letras, const char **resto)
{
    if (max_letras < 1) {
        max_letras = 1;
    }
    const char *p = texto, *espaco = NULL;
    for (int letras = 0; letras < max_letras; letras++) {
        const char *antes = p;
        uint32_t c = luz_utf8_proximo(&p);
        if (c == 0) {
            *resto = antes;
            return (size_t)(antes - texto);
        }
        if (c == ' ') {
            espaco = antes;
        }
    }
    /* Encheu a linha: o que vem depois é espaço ou fim, a palavra termina aqui. */
    if (*p == ' ' || *p == '\0') {
        *resto = pular_espacos(p);
        return (size_t)(p - texto);
    }
    if (espaco != NULL && espaco > texto) {
        *resto = pular_espacos(espaco);
        return (size_t)(espaco - texto);
    }
    *resto = p; /* a palavra sozinha não cabe: corta no meio */
    return (size_t)(p - texto);
}
