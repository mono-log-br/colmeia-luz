#include "luz_demo.h"

#include <ctype.h>
#include <string.h>

/* As cores na ordem do arco-íris: cada batida passa para a seguinte. */
static const uint8_t cores[LUZ_DEMO_CORES][3] = {
    { 0xFF, 0x00, 0x00 }, { 0xFF, 0xFF, 0x00 }, { 0x00, 0xFF, 0x00 },
    { 0x00, 0xFF, 0xFF }, { 0x00, 0x00, 0xFF }, { 0xFF, 0x00, 0xFF },
};

bool luz_demo_posicao_do_codigo(const char *codigo, int *linha, int *coluna)
{
    if (codigo == NULL || !isalpha((unsigned char)codigo[0])) {
        return false;
    }
    int l = 0;
    const char *p = codigo;
    for (; isalpha((unsigned char)*p); p++) {
        l = l * 26 + (toupper((unsigned char)*p) - 'A' + 1);
        if (l > 100000) {
            return false;
        }
    }
    if (!isdigit((unsigned char)*p)) {
        return false;
    }
    int c = 0;
    for (; isdigit((unsigned char)*p); p++) {
        c = c * 10 + (*p - '0');
        if (c > 100000) {
            return false;
        }
    }
    if (*p != '\0' || c < 1) {
        return false;
    }
    *linha = l - 1;
    *coluna = c - 1;
    return true;
}

int luz_demo_quique(int64_t passo, int inicio, int tamanho)
{
    if (tamanho <= 1 || passo < 0) {
        return 0;
    }
    int64_t volta = 2 * (int64_t)(tamanho - 1);
    int64_t p = (passo + inicio) % volta;
    return (int)(p < tamanho ? p : volta - p);
}

int luz_demo_batidas(int64_t passo, int inicio, int tamanho)
{
    if (tamanho <= 1 || passo < 0) {
        return 0;
    }
    /* Bate nas pontas a cada tamanho-1 passos: conta os múltiplos em (inicio, inicio + passo]. */
    return (int)((passo + inicio) / (tamanho - 1) - inicio / (tamanho - 1));
}

static void acender_nicho(const luz_mapa_t *mapa, int nicho, const uint8_t cor[3], luz_quadro_t *quadro)
{
    for (int s = 0; s < mapa->n_saidas && s < LUZ_MAX_SAIDAS; s++) {
        if (!mapa->nichos[nicho].saida[s].presente || quadro->n_acesos >= LUZ_MAX_ACESOS) {
            continue;
        }
        luz_aceso_t *a = &quadro->acesos[quadro->n_acesos++];
        a->nicho = (uint16_t)nicho;
        a->saida = (uint8_t)s;
        a->moldura = true;
        a->r = cor[0];
        a->g = cor[1];
        a->b = cor[2];
        a->ritmo = LUZ_RITMO_FIXO;
    }
}

int luz_demo_quadro(const luz_mapa_t *mapa, int64_t decorrido_ms, luz_quadro_t *quadro)
{
    quadro->n_acesos = 0;
    quadro->ignorados = 0;
    quadro->seq = 0;
    if (mapa == NULL || decorrido_ms < 0) {
        return 0;
    }

    /* A grade: do menor ao maior código (um módulo pode não começar em A1). */
    int lin_min = 0, lin_max = -1, col_min = 0, col_max = -1;
    for (int i = 0; i < mapa->n_nichos; i++) {
        int l, c;
        if (!luz_demo_posicao_do_codigo(mapa->nichos[i].codigo, &l, &c)) {
            continue;
        }
        if (lin_max < 0) {
            lin_min = lin_max = l;
            col_min = col_max = c;
            continue;
        }
        lin_min = l < lin_min ? l : lin_min;
        lin_max = l > lin_max ? l : lin_max;
        col_min = c < col_min ? c : col_min;
        col_max = c > col_max ? c : col_max;
    }
    if (lin_max < 0) {
        return 0;
    }
    int linhas = lin_max - lin_min + 1, colunas = col_max - col_min + 1;

    /* Começa na linha de cima, uma coluna para dentro (no canto, a festa seria logo no primeiro passo). */
    int64_t passo = decorrido_ms / LUZ_DEMO_PASSO_MS;
    int inicio_coluna = colunas > 2 ? 1 : 0;
    int x = luz_demo_quique(passo, inicio_coluna, colunas);
    int y = luz_demo_quique(passo, 0, linhas);
    int batidas = luz_demo_batidas(passo, inicio_coluna, colunas) + luz_demo_batidas(passo, 0, linhas);
    const uint8_t *cor = cores[batidas % LUZ_DEMO_CORES];
    bool canto = passo > 0 && colunas > 1 && linhas > 1 && (x == 0 || x == colunas - 1) &&
                 (y == 0 || y == linhas - 1);

    for (int i = 0; i < mapa->n_nichos; i++) {
        int l, c;
        if (!luz_demo_posicao_do_codigo(mapa->nichos[i].codigo, &l, &c)) {
            continue;
        }
        if (canto || (l - lin_min == y && c - col_min == x)) {
            acender_nicho(mapa, i, cor, quadro);
        }
    }
    return quadro->n_acesos;
}
