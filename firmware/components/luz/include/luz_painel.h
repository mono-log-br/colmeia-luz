/*
 * Os textos da tela da placa que dependem só de números: a qualidade do sinal do Wi-Fi e "há quanto tempo".
 */
#pragma once

#include <stdbool.h>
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

/* "-62 dBm (bom)": cabe nas 18 letras da tela ao lado do símbolo. */
void luz_painel_sinal(int rssi_dbm, char *saida, size_t capacidade);

/* "agora" (menos de 2 s), "há 5 s", "há 3 min", "há 2 h"; tempo negativo vira "agora". */
void luz_painel_ha(int64_t decorrido_ms, char *saida, size_t capacidade);

/* Quebra de linha da tela: quantos bytes do texto (UTF-8) cabem numa linha de no máximo max_letras letras. Quebra
 * no último espaço que cabe (ou no meio da palavra, se ela sozinha não cabe); *resto aponta para o que fica para a
 * próxima linha, já sem os espaços do começo, ou para o '\0' do fim. */
size_t luz_painel_quebrar(const char *texto, int max_letras, const char **resto);

#ifdef __cplusplus
}
#endif
