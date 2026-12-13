/*
 * A lógica da tela da placa: a ordem das páginas, a qualidade do sinal do Wi-Fi, "há quanto tempo" e a quebra de linha.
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

/* As páginas da tela, trocadas pelo toque curto no BOOT: as do modo de configuração e as do dia a dia. */
typedef enum {
    LUZ_PAGINA_QR = 0,
    LUZ_PAGINA_CELULAR,
    LUZ_PAGINA_APARELHO_CFG,
    LUZ_PAGINA_TESTE_CFG,
    LUZ_PAGINA_PRINCIPAL,
    LUZ_PAGINA_REDE,
    LUZ_PAGINA_APARELHO,
    LUZ_PAGINA_DEMO,
    LUZ_PAGINA_TESTE,
} luz_pagina_t;

/* A primeira página: com o QR só se o Bluetooth ligou. */
luz_pagina_t luz_painel_primeira(bool configurando, bool bluetooth);

/* A página depois desta, em círculo. Sem mapa a demo não tem o que mostrar e é pulada. */
luz_pagina_t luz_painel_proxima(luz_pagina_t atual, bool bluetooth, bool tem_mapa);

/* As de consulta (rede e aparelho) voltam sozinhas para a principal; a demo e o teste ficam até o próximo toque. */
#define LUZ_PAGINA_VOLTA_MS 60000
bool luz_painel_volta_sozinha(luz_pagina_t pagina, int64_t aberta_ha_ms);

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
