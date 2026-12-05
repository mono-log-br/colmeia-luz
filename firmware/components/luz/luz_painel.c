#include "luz_painel.h"

#include <stdio.h>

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
    snprintf(saida, capacidade, "Sinal: %s (%d dBm)", nomes[luz_painel_qualidade(rssi_dbm)], rssi_dbm);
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
