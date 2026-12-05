#include <stdio.h>
#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "wifi.h"

static const char *TAG = "wifi";

#define CONECTADO BIT0

static EventGroupHandle_t eventos;
static esp_netif_t *estacao;
static volatile bool reconectar;

static void ao_evento(void *arg, esp_event_base_t base, int32_t id, void *dados)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (reconectar) {
            esp_wifi_connect();
        }
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(eventos, CONECTADO);
        wifi_event_sta_disconnected_t *d = dados;
        ESP_LOGW(TAG, "desconectado (motivo %d)", d->reason);
        if (reconectar) {
            esp_wifi_connect();
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *ip = dados;
        ESP_LOGI(TAG, "conectado: " IPSTR, IP2STR(&ip->ip_info.ip));
        xEventGroupSetBits(eventos, CONECTADO);
    }
}

void wifi_nome_configuracao(char *nome, size_t capacidade)
{
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(nome, capacidade, "mono-colmeia-%02x%02x", mac[4], mac[5]);
}

esp_err_t wifi_preparar(bool com_ponto_de_acesso)
{
    eventos = xEventGroupCreate();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_t *sta = esp_netif_create_default_wifi_sta();
    estacao = sta;
    if (com_ponto_de_acesso) {
        esp_netif_create_default_wifi_ap();
    }
    char nome[24];
    wifi_nome_configuracao(nome, sizeof(nome));
    esp_netif_set_hostname(sta, nome);

    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&config));
    /* O Wi-Fi do galpão é guardado pelo armazenamento, não pelo IDF. */
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, ao_evento, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, ao_evento, NULL, NULL));
    return ESP_OK;
}

void wifi_copiar_campo(uint8_t *campo, size_t capacidade, const char *texto)
{
    /* O SSID de 32 e a senha de 64 caracteres ocupam o campo inteiro, sem '\0': não dá para usar snprintf. */
    size_t n = strnlen(texto, capacidade);
    memset(campo, 0, capacidade);
    memcpy(campo, texto, n);
}

void wifi_reconectar_sozinho(bool sim)
{
    reconectar = sim;
}

esp_err_t wifi_conectar(const char *ssid, const char *senha)
{
    ESP_ERROR_CHECK(wifi_preparar(false));
    wifi_config_t config = { 0 };
    wifi_copiar_campo(config.sta.ssid, sizeof(config.sta.ssid), ssid);
    wifi_copiar_campo(config.sta.password, sizeof(config.sta.password), senha);
    config.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
    reconectar = true;
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &config));
    ESP_ERROR_CHECK(esp_wifi_start());
    /* Sem economia de energia: a luz tem de chegar em menos de 300 ms. */
    esp_wifi_set_ps(WIFI_PS_NONE);
    ESP_LOGI(TAG, "conectando em \"%s\"", ssid);
    return ESP_OK;
}

bool wifi_situacao(int *rssi_dbm, char *ip, size_t capacidade)
{
    if (eventos == NULL || (xEventGroupGetBits(eventos) & CONECTADO) == 0) {
        return false;
    }
    wifi_ap_record_t ap;
    esp_netif_ip_info_t info;
    if (esp_wifi_sta_get_ap_info(&ap) != ESP_OK || esp_netif_get_ip_info(estacao, &info) != ESP_OK) {
        return false;
    }
    *rssi_dbm = ap.rssi;
    snprintf(ip, capacidade, IPSTR, IP2STR(&info.ip));
    return true;
}

void wifi_esperar_conexao(void)
{
    xEventGroupWaitBits(eventos, CONECTADO, pdFALSE, pdTRUE, portMAX_DELAY);
}

bool wifi_esperar_conexao_ms(int ms)
{
    EventBits_t bits = xEventGroupWaitBits(eventos, CONECTADO, pdFALSE, pdTRUE, pdMS_TO_TICKS(ms));
    return (bits & CONECTADO) != 0;
}
