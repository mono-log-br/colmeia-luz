#include "atualizacao.h"

#include <stdlib.h>
#include <string.h>

#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_timer.h"
#include "luz_atualizacao.h"
#include "mbedtls/sha256.h"
#include "sdkconfig.h"

static const char *TAG = "atualizacao";

static esp_timer_handle_t prazo;
static bool pendente;

static void prazo_vencido(void *arg)
{
    ESP_LOGE(TAG, "a imagem nova não recebeu um mapa no prazo: voltando à anterior");
    esp_ota_mark_app_invalid_rollback_and_reboot();
}

void atualizacao_iniciar(void)
{
    const esp_partition_t *rodando = esp_ota_get_running_partition();
    esp_ota_img_states_t estado;
    if (esp_ota_get_state_partition(rodando, &estado) != ESP_OK || estado != ESP_OTA_IMG_PENDING_VERIFY) {
        return;
    }
    pendente = true;
    esp_timer_create_args_t args = { .callback = prazo_vencido, .name = "volta_ota" };
    if (esp_timer_create(&args, &prazo) == ESP_OK) {
        esp_timer_start_once(prazo, (uint64_t)CONFIG_COLMEIA_ROLLBACK_MS * 1000);
        ESP_LOGW(TAG, "imagem nova em %s: vale se receber um mapa em %d s", rodando->label,
                 CONFIG_COLMEIA_ROLLBACK_MS / 1000);
    }
}

void atualizacao_mapa_recebido(void)
{
    if (!pendente) {
        return;
    }
    pendente = false;
    if (prazo != NULL) {
        esp_timer_stop(prazo);
    }
    esp_ota_mark_app_valid_cancel_rollback();
    ESP_LOGI(TAG, "imagem nova confirmada");
}

/* sha256 dos primeiros "tamanho" bytes gravados na partição. */
static esp_err_t sha256_da_particao(const esp_partition_t *particao, size_t tamanho, uint8_t sha[32])
{
    const size_t bloco = 4096;
    uint8_t *buf = malloc(bloco);
    if (buf == NULL) {
        return ESP_ERR_NO_MEM;
    }
    mbedtls_sha256_context ctx;
    mbedtls_sha256_init(&ctx);
    mbedtls_sha256_starts(&ctx, 0);
    esp_err_t err = ESP_OK;
    for (size_t pos = 0; pos < tamanho && err == ESP_OK; pos += bloco) {
        size_t n = tamanho - pos < bloco ? tamanho - pos : bloco;
        err = esp_partition_read(particao, pos, buf, n);
        if (err == ESP_OK) {
            mbedtls_sha256_update(&ctx, buf, n);
        }
    }
    mbedtls_sha256_finish(&ctx, sha);
    mbedtls_sha256_free(&ctx);
    free(buf);
    return err;
}

esp_err_t atualizacao_executar(const char *api, const luz_versao_publicada_t *versao)
{
    char url[LUZ_URL_MAX * 2];
    if (!luz_url_juntar(api, versao->url, url, sizeof(url))) {
        return ESP_ERR_INVALID_ARG;
    }
    ESP_LOGW(TAG, "atualizando para %d: %s", versao->atual, url);

    /* O link é público: sem token. */
    esp_http_client_config_t http = {
        .url = url,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 20000,
        .keep_alive_enable = true,
        .buffer_size = 2048,
    };
    esp_https_ota_config_t config = { .http_config = &http };
    esp_https_ota_handle_t ota = NULL;
    esp_err_t err = esp_https_ota_begin(&config, &ota);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_https_ota_begin: %s", esp_err_to_name(err));
        return err;
    }
    while ((err = esp_https_ota_perform(ota)) == ESP_ERR_HTTPS_OTA_IN_PROGRESS) {
    }
    if (err != ESP_OK || !esp_https_ota_is_complete_data_received(ota)) {
        ESP_LOGE(TAG, "download incompleto: %s", esp_err_to_name(err));
        esp_https_ota_abort(ota);
        return err != ESP_OK ? err : ESP_FAIL;
    }

    /* Confere o sha256 antes de trocar a partição. A imagem do IDF tem tamanho múltiplo de 16 bytes, então com
     * flash encryption não sobra nada no buffer do esp_ota_write antes do finish. */
    int tamanho = esp_https_ota_get_image_len_read(ota);
    const esp_partition_t *destino = esp_ota_get_next_update_partition(NULL);
    uint8_t sha[32];
    if (tamanho <= 0 || destino == NULL || sha256_da_particao(destino, (size_t)tamanho, sha) != ESP_OK ||
        !luz_sha256_confere(sha, versao->sha256)) {
        ESP_LOGE(TAG, "sha256 não confere com o do mapa (%d bytes): descartando", tamanho);
        esp_https_ota_abort(ota);
        return ESP_ERR_INVALID_CRC;
    }

    /* O finish confere a imagem (e a assinatura, com secure boot / signed apps) e troca a partição de boot. */
    err = esp_https_ota_finish(ota);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "imagem recusada: %s", esp_err_to_name(err));
        return err;
    }
    ESP_LOGW(TAG, "atualização gravada (%d bytes): reiniciando", tamanho);
    return ESP_OK;
}
