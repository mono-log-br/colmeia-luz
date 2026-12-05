/*
 * Os textos da tela da placa que dependem só de números: a qualidade do sinal do Wi-Fi e "há quanto tempo".
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    LUZ_SINAL_OTIMO = 0, /* -55 dBm ou mais */
    LUZ_SINAL_BOM,       /* -56 a -67 */
    LUZ_SINAL_REGULAR,   /* -68 a -75 */
    LUZ_SINAL_FRACO,     /* abaixo de -75: a luz pode atrasar ou cair */
} luz_sinal_wifi_t;

luz_sinal_wifi_t luz_painel_qualidade(int rssi_dbm);

/* "Sinal: bom (-62 dBm)". */
void luz_painel_sinal(int rssi_dbm, char *saida, size_t capacidade);

/* "agora" (menos de 2 s), "há 5 s", "há 3 min", "há 2 h"; tempo negativo vira "agora". */
void luz_painel_ha(int64_t decorrido_ms, char *saida, size_t capacidade);

#ifdef __cplusplus
}
#endif
