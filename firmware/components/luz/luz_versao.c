#include "luz_versao.h"

#include <stdio.h>

static const char *ler_numero(const char *p, int *valor, int maximo)
{
    if (*p < '0' || *p > '9') {
        return NULL;
    }
    int v = 0;
    while (*p >= '0' && *p <= '9') {
        v = v * 10 + (*p - '0');
        if (v > maximo) {
            return NULL;
        }
        p++;
    }
    *valor = v;
    return p;
}

int luz_versao_codigo(const char *texto)
{
    if (texto == NULL) {
        return -1;
    }
    const char *p = texto;
    if (*p == 'v') {
        p++;
    }
    int maior, menor, correcao;
    if ((p = ler_numero(p, &maior, 20000)) == NULL || *p++ != '.') {
        return -1;
    }
    if ((p = ler_numero(p, &menor, 99)) == NULL || *p++ != '.') {
        return -1;
    }
    if ((p = ler_numero(p, &correcao, 99)) == NULL) {
        return -1;
    }
    if (*p != '\0' && *p != '-' && *p != '+') {
        return -1;
    }
    return maior * 10000 + menor * 100 + correcao;
}

bool luz_versao_texto(int codigo, char *saida, size_t capacidade)
{
    if (codigo < 0 || saida == NULL) {
        return false;
    }
    int n = snprintf(saida, capacidade, "%d.%d.%d", codigo / 10000, (codigo / 100) % 100, codigo % 100);
    return n > 0 && (size_t)n < capacidade;
}
