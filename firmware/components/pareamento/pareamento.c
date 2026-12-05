#include "pareamento.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "luz_atualizacao.h"
#include "luz_versao.h"
#include "sdkconfig.h"

static const char *TAG = "pareamento";

#define RESPOSTA_MAX 2048

const char *pareamento_versao_texto(void)
{
    return esp_app_get_description()->version;
}

int pareamento_versao_codigo(void)
{
    return luz_versao_codigo(pareamento_versao_texto());
}

esp_err_t pareamento_executar(const char *api, const char *codigo, luz_pareamento_resposta_t *resposta,
                              char *mensagem, size_t capacidade)
{
    char url[LUZ_URL_MAX + 40];
    if (!luz_url_juntar(api, "/api/AparelhoLuz/pareamento", url, sizeof(url))) {
        snprintf(mensagem, capacidade, "Endereço da API grande demais.");
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    char texto_mac[18];
    snprintf(texto_mac, sizeof(texto_mac), "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4],
             mac[5]);

    char corpo[384];
    int tam = luz_pareamento_corpo(codigo, pareamento_versao_texto(), pareamento_versao_codigo(), texto_mac,
                                   CONFIG_COLMEIA_PLACA, corpo, sizeof(corpo));
    if (tam < 0) {
        snprintf(mensagem, capacidade, "Código grande demais.");
        return ESP_ERR_INVALID_ARG;
    }

    esp_http_client_config_t config = {
        .url = url,
        .method = HTTP_METHOD_POST,
        .timeout_ms = 15000,
        .crt_bundle_attach = esp_crt_bundle_attach,
    };
    esp_http_client_handle_t cliente = esp_http_client_init(&config);
    if (cliente == NULL) {
        snprintf(mensagem, capacidade, "Endereço da API inválido.");
        return ESP_FAIL;
    }
    esp_http_client_set_header(cliente, "Content-Type", "application/json");
    esp_http_client_set_header(cliente, "Accept", "application/json");

    char *texto = calloc(1, RESPOSTA_MAX);
    int status = -1;
    int lidos = 0;
    esp_err_t err = texto != NULL ? esp_http_client_open(cliente, tam) : ESP_ERR_NO_MEM;
    if (err == ESP_OK && esp_http_client_write(cliente, corpo, tam) == tam) {
        esp_http_client_fetch_headers(cliente);
        status = esp_http_client_get_status_code(cliente);
        lidos = esp_http_client_read_response(cliente, texto, RESPOSTA_MAX - 1);
        if (lidos < 0) {
            lidos = 0;
        }
        texto[lidos] = '\0';
    } else {
        ESP_LOGW(TAG, "sem conexão com %s: %s", url, esp_err_to_name(err));
    }
    esp_http_client_close(cliente);
    esp_http_client_cleanup(cliente);

    esp_err_t resultado = ESP_FAIL;
    if (status == 200 && luz_pareamento_resposta(texto, (size_t)lidos, resposta)) {
        ESP_LOGI(TAG, "pareado: %s", resposta->modulo);
        resultado = ESP_OK;
    } else if (status == 200) {
        snprintf(mensagem, capacidade, "A API respondeu sem token.");
    } else {
        luz_pareamento_mensagem(status, texto, (size_t)lidos, mensagem, capacidade);
        ESP_LOGW(TAG, "pareamento recusado (%d): %s", status, mensagem);
    }
    free(texto);
    return resultado;
}
