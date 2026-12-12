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

luz_pagina_t luz_painel_primeira(bool configurando, bool bluetooth)
{
    if (!configurando) {
        return LUZ_PAGINA_PRINCIPAL;
    }
    return bluetooth ? LUZ_PAGINA_QR : LUZ_PAGINA_CELULAR;
}

luz_pagina_t luz_painel_proxima(luz_pagina_t atual, bool bluetooth, bool tem_mapa)
{
    if (atual == LUZ_PAGINA_TESTE_CFG || atual == LUZ_PAGINA_TESTE) {
        return luz_painel_primeira(atual == LUZ_PAGINA_TESTE_CFG, bluetooth);
    }
    luz_pagina_t proxima = (luz_pagina_t)(atual + 1);
    return proxima == LUZ_PAGINA_DEMO && !tem_mapa ? LUZ_PAGINA_TESTE : proxima;
}

bool luz_painel_volta_sozinha(luz_pagina_t pagina, int64_t aberta_ha_ms)
{
    return (pagina == LUZ_PAGINA_REDE || pagina == LUZ_PAGINA_APARELHO) && aberta_ha_ms >= LUZ_PAGINA_VOLTA_MS;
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
