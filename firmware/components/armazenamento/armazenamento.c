#include "armazenamento.h"

#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "esp_random.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

static const char *TAG = "armazenamento";
static const char *ESPACO = "colmeia";

esp_err_t armazenamento_iniciar(void)
{
    /* A NVS não é cifrada (sem eFuse; ver a seção Produção do README). */
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS cheia ou de outra versão: apagando");
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    return err;
}

static void ler_texto(nvs_handle_t nvs, const char *chave, char *saida, size_t capacidade)
{
    size_t tam = capacidade;
    if (nvs_get_str(nvs, chave, saida, &tam) != ESP_OK) {
        saida[0] = '\0';
    }
}

esp_err_t armazenamento_ler(armazenamento_config_t *config)
{
    memset(config, 0, sizeof(*config));
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(ESPACO, NVS_READONLY, &nvs);
    if (err == ESP_OK) {
        ler_texto(nvs, "ssid", config->ssid, sizeof(config->ssid));
        ler_texto(nvs, "senha", config->senha_wifi, sizeof(config->senha_wifi));
        ler_texto(nvs, "api", config->api, sizeof(config->api));
        ler_texto(nvs, "token", config->token, sizeof(config->token));
        ler_texto(nvs, "modulo", config->modulo, sizeof(config->modulo));
        nvs_close(nvs);
    } else if (err != ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGE(TAG, "nvs_open: %s", esp_err_to_name(err));
    }
    if (config->api[0] == '\0') {
        snprintf(config->api, sizeof(config->api), "%s", CONFIG_COLMEIA_API_PADRAO);
    }
    return ESP_OK;
}

esp_err_t armazenamento_gravar(const armazenamento_config_t *config)
{
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(ESPACO, NVS_READWRITE, &nvs);
    if (err != ESP_OK) {
        return err;
    }
    if ((err = nvs_set_str(nvs, "ssid", config->ssid)) == ESP_OK &&
        (err = nvs_set_str(nvs, "senha", config->senha_wifi)) == ESP_OK &&
        (err = nvs_set_str(nvs, "api", config->api)) == ESP_OK &&
        (err = nvs_set_str(nvs, "token", config->token)) == ESP_OK &&
        (err = nvs_set_str(nvs, "modulo", config->modulo)) == ESP_OK) {
        err = nvs_commit(nvs);
    }
    nvs_close(nvs);
    return err;
}

esp_err_t armazenamento_apagar_token(void)
{
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(ESPACO, NVS_READWRITE, &nvs);
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_erase_key(nvs, "token");
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        err = ESP_OK;
    }
    if (err == ESP_OK) {
        err = nvs_commit(nvs);
    }
    nvs_close(nvs);
    return err;
}

uint16_t armazenamento_fita_cima(void)
{
    nvs_handle_t nvs;
    uint16_t leds = 0;
    if (nvs_open(ESPACO, NVS_READONLY, &nvs) == ESP_OK) {
        if (nvs_get_u16(nvs, "fita_cima", &leds) != ESP_OK) {
            leds = 0;
        }
        nvs_close(nvs);
    }
    return leds;
}

esp_err_t armazenamento_gravar_fita_cima(uint16_t leds)
{
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(ESPACO, NVS_READWRITE, &nvs);
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_set_u16(nvs, "fita_cima", leds);
    if (err == ESP_OK) {
        err = nvs_commit(nvs);
    }
    nvs_close(nvs);
    return err;
}

esp_err_t armazenamento_senha_configuracao(char *senha, size_t capacidade)
{
    /* Só letras minúsculas, fáceis de digitar no celular, sem as que se confundem na tela (l, o, i). 8 é o mínimo
     * do WPA2. */
    static const char letras[] = "abcdefghjkmnpqrstuvwxyz";
    const size_t tamanho = 8;
    if (capacidade < tamanho + 1) {
        return ESP_ERR_INVALID_SIZE;
    }
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(ESPACO, NVS_READWRITE, &nvs);
    if (err != ESP_OK) {
        return err;
    }
    size_t tam = capacidade;
    if (nvs_get_str(nvs, "ap_senha", senha, &tam) == ESP_OK && strlen(senha) == tamanho) { /* a de 12 é trocada */
        nvs_close(nvs);
        return ESP_OK;
    }
    for (size_t i = 0; i < tamanho; i++) {
        senha[i] = letras[esp_random() % (sizeof(letras) - 1)];
    }
    senha[tamanho] = '\0';
    err = nvs_set_str(nvs, "ap_senha", senha);
    if (err == ESP_OK) {
        err = nvs_commit(nvs);
    }
    nvs_close(nvs);
    return err;
}
