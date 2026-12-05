#include "luz_mapa.h"

#include <ctype.h>
#include <string.h>

#include "cJSON.h"

static void copiar_texto(char *destino, size_t capacidade, const cJSON *item)
{
    destino[0] = '\0';
    if (cJSON_IsString(item) && item->valuestring != NULL) {
        strncpy(destino, item->valuestring, capacidade - 1);
        destino[capacidade - 1] = '\0';
    }
}

static int numero_ou(const cJSON *item, int padrao)
{
    return cJSON_IsNumber(item) ? (int)item->valuedouble : padrao;
}

static bool iguais_sem_caixa(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        if (toupper((unsigned char)*a) != toupper((unsigned char)*b)) {
            return false;
        }
        a++;
        b++;
    }
    return *a == *b;
}

int luz_mapa_saida_do_lado(const luz_mapa_t *mapa, char lado)
{
    for (int i = 0; i < mapa->n_saidas; i++) {
        if (mapa->saidas[i].lado == lado) {
            return i;
        }
    }
    return -1;
}

int luz_mapa_nicho(const luz_mapa_t *mapa, const char *codigo)
{
    for (int i = 0; i < mapa->n_nichos; i++) {
        if (iguais_sem_caixa(mapa->nichos[i].codigo, codigo)) {
            return i;
        }
    }
    return -1;
}

/* [primeiro, último] dentro da saída; aceita invertido. */
static bool ler_trecho(const cJSON *par, uint16_t leds, luz_trecho_t *trecho)
{
    trecho->presente = false;
    if (!cJSON_IsArray(par) || cJSON_GetArraySize(par) != 2) {
        return false;
    }
    const cJSON *a = cJSON_GetArrayItem(par, 0);
    const cJSON *b = cJSON_GetArrayItem(par, 1);
    if (!cJSON_IsNumber(a) || !cJSON_IsNumber(b)) {
        return false;
    }
    double x = a->valuedouble, y = b->valuedouble;
    if (x < 0 || y < 0 || x >= leds || y >= leds) {
        return false;
    }
    trecho->primeiro = (uint16_t)(x < y ? x : y);
    trecho->ultimo = (uint16_t)(x < y ? y : x);
    trecho->presente = true;
    return true;
}

static int ler_mapa(const cJSON *raiz, luz_mapa_t *mapa)
{
    copiar_texto(mapa->modulo, sizeof(mapa->modulo), cJSON_GetObjectItemCaseSensitive(raiz, "dsModulo"));

    const cJSON *saidas = cJSON_GetObjectItemCaseSensitive(raiz, "saidas");
    if (!cJSON_IsArray(saidas)) {
        return LUZ_ERRO_CAMPO;
    }
    if (cJSON_GetArraySize(saidas) > LUZ_MAX_SAIDAS) {
        return LUZ_ERRO_TAMANHO;
    }
    const cJSON *s;
    cJSON_ArrayForEach(s, saidas) {
        const cJSON *lado = cJSON_GetObjectItemCaseSensitive(s, "lado");
        const cJSON *leds = cJSON_GetObjectItemCaseSensitive(s, "leds");
        if (!cJSON_IsString(lado) || lado->valuestring == NULL || strlen(lado->valuestring) != 1 ||
            !cJSON_IsNumber(leds) || leds->valuedouble < 0) {
            return LUZ_ERRO_CAMPO;
        }
        if (leds->valuedouble > LUZ_MAX_LEDS_SAIDA) {
            return LUZ_ERRO_TAMANHO;
        }
        luz_saida_t *saida = &mapa->saidas[mapa->n_saidas++];
        saida->lado = (char)toupper((unsigned char)lado->valuestring[0]);
        saida->leds = (uint16_t)leds->valuedouble;
    }

    const cJSON *nichos = cJSON_GetObjectItemCaseSensitive(raiz, "nichos");
    if (!cJSON_IsArray(nichos)) {
        return LUZ_ERRO_CAMPO;
    }
    if (cJSON_GetArraySize(nichos) > LUZ_MAX_NICHOS) {
        return LUZ_ERRO_TAMANHO;
    }
    const cJSON *n;
    cJSON_ArrayForEach(n, nichos) {
        const cJSON *codigo = cJSON_GetObjectItemCaseSensitive(n, "c");
        if (!cJSON_IsString(codigo) || codigo->valuestring == NULL || codigo->valuestring[0] == '\0' ||
            strlen(codigo->valuestring) >= LUZ_CODIGO_MAX) {
            return LUZ_ERRO_CAMPO;
        }
        luz_nicho_t *nicho = &mapa->nichos[mapa->n_nichos++];
        strcpy(nicho->codigo, codigo->valuestring);
        /* Os lados do nicho: as chaves "F" e "T" (qualquer letra que uma saída tenha). */
        const cJSON *lado;
        cJSON_ArrayForEach(lado, n) {
            if (lado->string == NULL || strlen(lado->string) != 1 || strcmp(lado->string, "c") == 0) {
                continue;
            }
            int i = luz_mapa_saida_do_lado(mapa, lado->string[0]);
            if (i < 0 || !cJSON_IsObject(lado)) {
                mapa->trechos_ignorados++;
                continue;
            }
            luz_nicho_lado_t *ln = &nicho->saida[i];
            uint16_t leds = mapa->saidas[i].leds;
            if (!ler_trecho(cJSON_GetObjectItemCaseSensitive(lado, "c"), leds, &ln->cima)) {
                mapa->trechos_ignorados++;
            }
            if (!ler_trecho(cJSON_GetObjectItemCaseSensitive(lado, "b"), leds, &ln->baixo)) {
                mapa->trechos_ignorados++;
            }
            ln->presente = ln->cima.presente || ln->baixo.presente;
        }
    }

    const cJSON *limites = cJSON_GetObjectItemCaseSensitive(raiz, "limites");
    mapa->limites.brilho = numero_ou(cJSON_GetObjectItemCaseSensitive(limites, "brilho"), -1);
    mapa->limites.corrente_ma = numero_ou(cJSON_GetObjectItemCaseSensitive(limites, "correnteMa"), -1);
    mapa->limites.ma_por_canal = numero_ou(cJSON_GetObjectItemCaseSensitive(limites, "maPorCanal"), -1);

    const cJSON *versao = cJSON_GetObjectItemCaseSensitive(raiz, "versao");
    if (cJSON_IsObject(versao)) {
        const cJSON *atual = cJSON_GetObjectItemCaseSensitive(versao, "atual");
        const cJSON *minima = cJSON_GetObjectItemCaseSensitive(versao, "minima");
        if (cJSON_IsNumber(atual) && cJSON_IsNumber(minima)) {
            mapa->versao.presente = true;
            mapa->versao.atual = (int)atual->valuedouble;
            mapa->versao.minima = (int)minima->valuedouble;
            copiar_texto(mapa->versao.url, sizeof(mapa->versao.url), cJSON_GetObjectItemCaseSensitive(versao, "url"));
            copiar_texto(mapa->versao.sha256, sizeof(mapa->versao.sha256),
                         cJSON_GetObjectItemCaseSensitive(versao, "sha256"));
        }
    }
    return LUZ_OK;
}

int luz_mapa_ler(const char *json, size_t tamanho, luz_mapa_t *mapa)
{
    memset(mapa, 0, sizeof(*mapa));
    cJSON *raiz = cJSON_ParseWithLength(json, tamanho);
    if (!cJSON_IsObject(raiz)) {
        cJSON_Delete(raiz);
        return LUZ_ERRO_JSON;
    }
    int r = ler_mapa(raiz, mapa);
    cJSON_Delete(raiz);
    if (r != LUZ_OK) {
        memset(mapa, 0, sizeof(*mapa));
    }
    return r;
}

static int hex(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    c = (char)toupper((unsigned char)c);
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

static bool ler_cor(const char *texto, uint8_t *r, uint8_t *g, uint8_t *b)
{
    if (texto == NULL) {
        return false;
    }
    if (texto[0] == '#') {
        texto++;
    }
    if (strlen(texto) != 6) {
        return false;
    }
    uint8_t v[3];
    for (int i = 0; i < 3; i++) {
        int a = hex(texto[2 * i]), z = hex(texto[2 * i + 1]);
        if (a < 0 || z < 0) {
            return false;
        }
        v[i] = (uint8_t)(a * 16 + z);
    }
    *r = v[0];
    *g = v[1];
    *b = v[2];
    return true;
}

static const char *texto_de(const cJSON *item, const char *nome)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(item, nome);
    return cJSON_IsString(v) ? v->valuestring : NULL;
}

static bool ler_aceso(const cJSON *item, const luz_mapa_t *mapa, luz_aceso_t *aceso)
{
    const char *n = texto_de(item, "n"), *l = texto_de(item, "l"), *t = texto_de(item, "t");
    const char *c = texto_de(item, "c"), *r = texto_de(item, "r");
    if (n == NULL || l == NULL || t == NULL || r == NULL || strlen(l) != 1 || strlen(t) != 1 || strlen(r) != 1) {
        return false;
    }
    int nicho = luz_mapa_nicho(mapa, n);
    int saida = luz_mapa_saida_do_lado(mapa, (char)toupper((unsigned char)l[0]));
    if (nicho < 0 || saida < 0 || !mapa->nichos[nicho].saida[saida].presente) {
        return false;
    }
    switch (toupper((unsigned char)t[0])) {
    case 'M':
        aceso->moldura = true;
        break;
    case 'B':
        aceso->moldura = false;
        break;
    default:
        return false;
    }
    switch (toupper((unsigned char)r[0])) {
    case 'F':
        aceso->ritmo = LUZ_RITMO_FIXO;
        break;
    case 'P':
        aceso->ritmo = LUZ_RITMO_RAPIDO;
        break;
    case 'L':
        aceso->ritmo = LUZ_RITMO_LENTO;
        break;
    default:
        return false;
    }
    if (!ler_cor(c, &aceso->r, &aceso->g, &aceso->b)) {
        return false;
    }
    aceso->nicho = (uint16_t)nicho;
    aceso->saida = (uint8_t)saida;
    return true;
}

int luz_quadro_ler(const char *json, size_t tamanho, const luz_mapa_t *mapa, luz_quadro_t *quadro)
{
    quadro->n_acesos = 0;
    quadro->ignorados = 0;
    quadro->seq = 0;
    cJSON *raiz = cJSON_ParseWithLength(json, tamanho);
    if (!cJSON_IsObject(raiz)) {
        cJSON_Delete(raiz);
        return LUZ_ERRO_JSON;
    }
    const cJSON *seq = cJSON_GetObjectItemCaseSensitive(raiz, "seq");
    const cJSON *acesos = cJSON_GetObjectItemCaseSensitive(raiz, "acesos");
    if (!cJSON_IsArray(acesos)) {
        cJSON_Delete(raiz);
        return LUZ_ERRO_CAMPO;
    }
    quadro->seq = cJSON_IsNumber(seq) ? (long)seq->valuedouble : 0;
    const cJSON *item;
    cJSON_ArrayForEach(item, acesos) {
        luz_aceso_t aceso;
        if (quadro->n_acesos >= LUZ_MAX_ACESOS || !ler_aceso(item, mapa, &aceso)) {
            quadro->ignorados++;
            continue;
        }
        quadro->acesos[quadro->n_acesos++] = aceso;
    }
    cJSON_Delete(raiz);
    return LUZ_OK;
}
