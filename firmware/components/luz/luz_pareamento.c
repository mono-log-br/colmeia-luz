#include "luz_pareamento.h"

#include <stdio.h>
#include <string.h>

#include "cJSON.h"

int luz_pareamento_corpo(const char *codigo, const char *versao, int versao_codigo, const char *mac,
                         const char *placa, char *saida, size_t capacidade)
{
    cJSON *raiz = cJSON_CreateObject();
    if (raiz == NULL) {
        return -1;
    }
    cJSON_AddStringToObject(raiz, "dsCodigo", codigo != NULL ? codigo : "");
    cJSON_AddStringToObject(raiz, "dsVersao", versao != NULL ? versao : "");
    cJSON_AddNumberToObject(raiz, "nrVersao", versao_codigo);
    cJSON_AddStringToObject(raiz, "dsMac", mac != NULL ? mac : "");
    cJSON_AddStringToObject(raiz, "dsPlaca", placa != NULL ? placa : "");
    bool ok = cJSON_PrintPreallocated(raiz, saida, (int)capacidade, false);
    cJSON_Delete(raiz);
    return ok ? (int)strlen(saida) : -1;
}

static void copiar(char *destino, size_t capacidade, const cJSON *item)
{
    destino[0] = '\0';
    if (cJSON_IsString(item) && item->valuestring != NULL) {
        snprintf(destino, capacidade, "%s", item->valuestring);
    }
}

bool luz_pareamento_resposta(const char *json, size_t tamanho, luz_pareamento_resposta_t *resposta)
{
    memset(resposta, 0, sizeof(*resposta));
    cJSON *raiz = cJSON_ParseWithLength(json, tamanho);
    if (!cJSON_IsObject(raiz)) {
        cJSON_Delete(raiz);
        return false;
    }
    const cJSON *token = cJSON_GetObjectItemCaseSensitive(raiz, "token");
    bool ok = cJSON_IsString(token) && token->valuestring != NULL && token->valuestring[0] != '\0' &&
              strlen(token->valuestring) < sizeof(resposta->token);
    if (ok) {
        copiar(resposta->token, sizeof(resposta->token), token);
        copiar(resposta->cliente, sizeof(resposta->cliente), cJSON_GetObjectItemCaseSensitive(raiz, "dsCliente"));
        copiar(resposta->galpao, sizeof(resposta->galpao), cJSON_GetObjectItemCaseSensitive(raiz, "dsGalpao"));
        copiar(resposta->modulo, sizeof(resposta->modulo), cJSON_GetObjectItemCaseSensitive(raiz, "dsModulo"));
    }
    cJSON_Delete(raiz);
    return ok;
}

void luz_pareamento_mensagem(int status, const char *json, size_t tamanho, char *saida, size_t capacidade)
{
    saida[0] = '\0';
    if (json != NULL && tamanho > 0) {
        cJSON *raiz = cJSON_ParseWithLength(json, tamanho);
        if (cJSON_IsObject(raiz)) {
            copiar(saida, capacidade, cJSON_GetObjectItemCaseSensitive(raiz, "detail"));
            if (saida[0] == '\0') {
                copiar(saida, capacidade, cJSON_GetObjectItemCaseSensitive(raiz, "title"));
            }
        }
        cJSON_Delete(raiz);
    }
    if (saida[0] != '\0') {
        return;
    }
    const char *texto;
    if (status == 400) {
        texto = "Código errado ou vencido. Gere outro no web e tente de novo.";
    } else if (status == 429) {
        texto = "Tentativas demais. Espere alguns minutos e tente de novo.";
    } else if (status <= 0) {
        texto = "Não foi possível falar com a API. Confira o Wi-Fi e o endereço.";
    } else {
        texto = "A API respondeu com erro. Tente de novo em instantes.";
    }
    if (status > 0 && status != 400 && status != 429) {
        snprintf(saida, capacidade, "%s (HTTP %d)", texto, status);
    } else {
        snprintf(saida, capacidade, "%s", texto);
    }
}

static int valor_hex(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

bool luz_form_campo(const char *corpo, const char *nome, char *saida, size_t capacidade)
{
    if (corpo == NULL || nome == NULL || saida == NULL || capacidade == 0) {
        return false;
    }
    size_t tam_nome = strlen(nome);
    const char *p = corpo;
    while (*p != '\0') {
        const char *fim = strchr(p, '&');
        if (fim == NULL) {
            fim = p + strlen(p);
        }
        if ((size_t)(fim - p) > tam_nome && strncmp(p, nome, tam_nome) == 0 && p[tam_nome] == '=') {
            size_t n = 0;
            for (const char *q = p + tam_nome + 1; q < fim; q++) {
                char c = *q;
                if (c == '+') {
                    c = ' ';
                } else if (c == '%' && q + 2 < fim && valor_hex(q[1]) >= 0 && valor_hex(q[2]) >= 0) {
                    c = (char)(valor_hex(q[1]) * 16 + valor_hex(q[2]));
                    q += 2;
                }
                if (n + 1 >= capacidade) {
                    saida[n] = '\0';
                    return false; /* não coube */
                }
                saida[n++] = c;
            }
            saida[n] = '\0';
            return true;
        }
        if (strncmp(p, nome, tam_nome) == 0 && (p + tam_nome == fim)) {
            saida[0] = '\0'; /* "nome" sem '=' */
            return true;
        }
        p = (*fim == '&') ? fim + 1 : fim;
    }
    saida[0] = '\0';
    return false;
}

size_t luz_html_escapar(const char *texto, char *saida, size_t capacidade)
{
    size_t n = 0;
    if (capacidade == 0) {
        return 0;
    }
    for (const char *p = texto; p != NULL && *p != '\0'; p++) {
        const char *troca = NULL;
        switch (*p) {
        case '&':
            troca = "&amp;";
            break;
        case '<':
            troca = "&lt;";
            break;
        case '>':
            troca = "&gt;";
            break;
        case '"':
            troca = "&quot;";
            break;
        case '\'':
            troca = "&#39;";
            break;
        default:
            break;
        }
        size_t tam = troca != NULL ? strlen(troca) : 1;
        if (n + tam >= capacidade) {
            break;
        }
        if (troca != NULL) {
            memcpy(saida + n, troca, tam);
        } else {
            saida[n] = *p;
        }
        n += tam;
    }
    saida[n] = '\0';
    return n;
}

uint32_t luz_utf8_proximo(const char **texto)
{
    const unsigned char *p = (const unsigned char *)*texto;
    if (*p == 0) {
        return 0;
    }
    uint32_t c;
    int extra;
    if (*p < 0x80) {
        *texto += 1;
        return *p;
    } else if ((*p & 0xE0) == 0xC0) {
        c = *p & 0x1F;
        extra = 1;
    } else if ((*p & 0xF0) == 0xE0) {
        c = *p & 0x0F;
        extra = 2;
    } else if ((*p & 0xF8) == 0xF0) {
        c = *p & 0x07;
        extra = 3;
    } else {
        *texto += 1;
        return '?';
    }
    for (int i = 1; i <= extra; i++) {
        if ((p[i] & 0xC0) != 0x80) {
            *texto += i;
            return '?';
        }
        c = (c << 6) | (p[i] & 0x3F);
    }
    *texto += extra + 1;
    return c;
}

size_t luz_api_servidor(const char *api, char *saida, size_t capacidade)
{
    if (capacidade == 0) {
        return 0;
    }
    const char *p = strstr(api, "://");
    p = p != NULL ? p + 3 : api;
    size_t n = 0;
    while (p[n] != '\0' && p[n] != '/' && n + 1 < capacidade) {
        saida[n] = p[n];
        n++;
    }
    saida[n] = '\0';
    return n;
}

static size_t sem_barras_do_fim(const char *texto)
{
    size_t n = strlen(texto);
    while (n > 0 && texto[n - 1] == '/') {
        n--;
    }
    return n;
}

bool luz_api_mesma(const char *a, const char *b)
{
    size_t na = sem_barras_do_fim(a);
    if (na != sem_barras_do_fim(b)) {
        return false;
    }
    for (size_t i = 0; i < na; i++) {
        char ca = a[i] >= 'A' && a[i] <= 'Z' ? (char)(a[i] + 32) : a[i];
        char cb = b[i] >= 'A' && b[i] <= 'Z' ? (char)(b[i] + 32) : b[i];
        if (ca != cb) {
            return false;
        }
    }
    return true;
}
