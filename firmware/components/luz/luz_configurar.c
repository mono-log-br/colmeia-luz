#include "luz_configurar.h"

#include <stdio.h>
#include <string.h>

#include "cJSON.h"

/* O campo, se houver: false só quando existe e não serve (não é texto, ou não cabe). */
static bool campo(const cJSON *raiz, const char *nome, char *saida, size_t capacidade)
{
    const cJSON *c = cJSON_GetObjectItemCaseSensitive(raiz, nome);
    saida[0] = '\0';
    if (c == NULL || cJSON_IsNull(c)) {
        return true;
    }
    if (!cJSON_IsString(c) || strlen(c->valuestring) >= capacidade) {
        return false;
    }
    strcpy(saida, c->valuestring);
    return true;
}

bool luz_cfg_ler(const char *json, size_t tamanho, luz_cfg_pedido_t *pedido)
{
    memset(pedido, 0, sizeof(*pedido));
    cJSON *raiz = cJSON_ParseWithLength(json, tamanho);
    if (raiz == NULL) {
        return false;
    }
    char op[16];
    bool ok = cJSON_IsObject(raiz) && campo(raiz, "op", op, sizeof(op));
    if (ok) {
        if (strcmp(op, "info") == 0) {
            pedido->op = LUZ_CFG_INFO;
        } else if (strcmp(op, "redes") == 0) {
            pedido->op = LUZ_CFG_REDES;
            pedido->de_novo = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(raiz, "deNovo"));
        } else if (strcmp(op, "estado") == 0) {
            pedido->op = LUZ_CFG_ESTADO;
        } else if (strcmp(op, "configurar") == 0) {
            pedido->op = LUZ_CFG_CONFIGURAR;
            ok = campo(raiz, "ssid", pedido->ssid, sizeof(pedido->ssid)) &&
                 campo(raiz, "senha", pedido->senha, sizeof(pedido->senha)) &&
                 campo(raiz, "api", pedido->api, sizeof(pedido->api)) &&
                 campo(raiz, "codigo", pedido->codigo, sizeof(pedido->codigo));
        } else {
            ok = false;
        }
    }
    if (!ok) {
        memset(pedido, 0, sizeof(*pedido));
    }
    cJSON_Delete(raiz);
    return ok;
}

static int escrever(cJSON *raiz, char *saida, size_t capacidade)
{
    bool ok = raiz != NULL && cJSON_PrintPreallocated(raiz, saida, (int)capacidade, false);
    cJSON_Delete(raiz);
    return ok ? (int)strlen(saida) : -1;
}

int luz_cfg_info(const char *versao, const char *placa, const char *modulo, const char *ssid, const char *api,
                 char *saida, size_t capacidade)
{
    cJSON *raiz = cJSON_CreateObject();
    cJSON_AddStringToObject(raiz, "versao", versao);
    cJSON_AddStringToObject(raiz, "placa", placa);
    cJSON_AddStringToObject(raiz, "modulo", modulo);
    cJSON_AddStringToObject(raiz, "ssid", ssid);
    cJSON_AddStringToObject(raiz, "api", api);
    return escrever(raiz, saida, capacidade);
}

int luz_cfg_estado(const char *estado, const char *mensagem, char *saida, size_t capacidade)
{
    cJSON *raiz = cJSON_CreateObject();
    cJSON_AddStringToObject(raiz, "estado", estado);
    cJSON_AddStringToObject(raiz, "mensagem", mensagem);
    return escrever(raiz, saida, capacidade);
}

int luz_cfg_redes(const luz_cfg_rede_t *redes, int n, bool buscando, char *saida, size_t capacidade)
{
    cJSON *raiz = cJSON_CreateObject();
    cJSON_AddBoolToObject(raiz, "buscando", buscando);
    cJSON *lista = cJSON_AddArrayToObject(raiz, "redes");
    for (int i = 0; i < n; i++) {
        bool repetida = redes[i].ssid[0] == '\0';
        for (int j = 0; j < i && !repetida; j++) {
            repetida = strcmp(redes[i].ssid, redes[j].ssid) == 0;
        }
        if (repetida) {
            continue;
        }
        cJSON *rede = cJSON_CreateObject();
        cJSON_AddStringToObject(rede, "ssid", redes[i].ssid);
        cJSON_AddNumberToObject(rede, "rssi", redes[i].rssi);
        cJSON_AddItemToArray(lista, rede);
        if (!cJSON_PrintPreallocated(raiz, saida, (int)capacidade, false)) {
            cJSON_DeleteItemFromArray(lista, cJSON_GetArraySize(lista) - 1);
            break;
        }
    }
    return escrever(raiz, saida, capacidade);
}

int luz_cfg_qr(const char *rede, const char *senha, char *saida, size_t capacidade)
{
    const char *traco = strrchr(rede, '-');
    int n = snprintf(saida, capacidade, "LUZ:%s:%s", traco != NULL ? traco + 1 : rede, senha);
    if (n < 0 || (size_t)n >= capacidade) {
        return -1;
    }
    for (char *p = saida; *p != '\0'; p++) {
        if (*p >= 'a' && *p <= 'z') {
            *p = (char)(*p - 32);
        }
    }
    return n;
}
