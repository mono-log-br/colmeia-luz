/*
 * A configuração por Bluetooth LE, para o coletor: o protocomm do IDF com a segurança 1 (X25519 e AES-CTR, com a senha
 * da rede de configuração como prova de posse) e um ponto nosso, "mono", em JSON (luz_configurar.h, PROTOCOLO.md).
 * Só existe no modo de configuração: pronto o pareamento, o aparelho reinicia sem ele.
 */
#include <stdlib.h>
#include <string.h>

#include "configuracao.h"
#include "esp_log.h"
#include "esp_system.h"
#include "pareamento.h"
#include "protocomm.h"
#include "protocomm_ble.h"
#include "protocomm_security1.h"
#include "sdkconfig.h"

static const char *TAG = "bluetooth";

/* 6d6f6e6f-ffff-4c75-8a7a-636f6c6d6569, do fim para o começo. Cada ponto troca os bytes 12 e 13 pelo número dele:
 * o "mono" é o 6d6fff53-ffff-4c75-8a7a-636f6c6d6569. */
static const uint8_t servico[16] = { 0x69, 0x65, 0x6d, 0x6c, 0x6f, 0x63, 0x7a, 0x8a,
                                     0x75, 0x4c, 0xff, 0xff, 0x6f, 0x6e, 0x6f, 0x6d };
static protocomm_security1_params_t prova;
static char prova_texto[16];

#define MAX_REDES 20

/* Roda na tarefa do Bluetooth: nada aqui pode demorar. */
static esp_err_t ao_pedido(uint32_t sessao, const uint8_t *entrada, ssize_t tamanho, uint8_t **saida,
                           ssize_t *tamanho_saida, void *dados)
{
    luz_cfg_pedido_t *pedido = malloc(sizeof(*pedido));
    char *resposta = malloc(LUZ_CFG_RESPOSTA_MAX);
    if (pedido == NULL || resposta == NULL) {
        free(pedido);
        free(resposta);
        return ESP_ERR_NO_MEM;
    }
    char mensagem[256];
    int n;
    luz_cfg_ler((const char *)entrada, tamanho > 0 ? (size_t)tamanho : 0, pedido);
    switch (pedido->op) {
    case LUZ_CFG_INFO: {
        const armazenamento_config_t *c = configuracao_atual();
        n = luz_cfg_info(pareamento_versao_texto(), CONFIG_COLMEIA_PLACA, c->token[0] != '\0' ? c->modulo : "",
                         c->ssid, c->api, resposta, LUZ_CFG_RESPOSTA_MAX);
        break;
    }
    case LUZ_CFG_REDES: {
        luz_cfg_rede_t *redes = calloc(MAX_REDES, sizeof(*redes));
        bool buscando = false;
        int quantas = redes != NULL ? configuracao_redes(redes, MAX_REDES, pedido->de_novo, &buscando) : 0;
        n = luz_cfg_redes(redes, quantas, buscando, resposta, LUZ_CFG_RESPOSTA_MAX);
        free(redes);
        break;
    }
    case LUZ_CFG_CONFIGURAR: {
        ESP_LOGI(TAG, "pedido de configuração%s", pedido->ssid[0] != '\0' ? "" : " com o Wi-Fi gravado");
        const char *erro = configuracao_pedir(pedido->ssid, pedido->senha, pedido->api, pedido->codigo);
        n = luz_cfg_estado(erro != NULL ? "erro" : "trabalhando", erro != NULL ? erro : "", resposta,
                           LUZ_CFG_RESPOSTA_MAX);
        break;
    }
    case LUZ_CFG_ESTADO: {
        const char *estado = configuracao_estado(mensagem, sizeof(mensagem));
        n = luz_cfg_estado(estado, mensagem, resposta, LUZ_CFG_RESPOSTA_MAX);
        break;
    }
    default:
        n = luz_cfg_estado("erro", "Pedido desconhecido.", resposta, LUZ_CFG_RESPOSTA_MAX);
        break;
    }
    free(pedido);
    if (n < 0) {
        free(resposta);
        return ESP_FAIL;
    }
    *saida = (uint8_t *)resposta; /* o protocomm libera */
    *tamanho_saida = n;
    return ESP_OK;
}

esp_err_t bluetooth_iniciar(const char *nome, const char *senha)
{
    static protocomm_ble_name_uuid_t pontos[] = {
        { "prov-session", 0xFF51 },
        { "proto-ver", 0xFF52 },
        { "mono", 0xFF53 },
    };
    unsigned antes = (unsigned)esp_get_free_heap_size();
    protocomm_t *pc = protocomm_new();
    if (pc == NULL) {
        return ESP_ERR_NO_MEM;
    }
    strlcpy(prova_texto, senha, sizeof(prova_texto));
    prova.data = (const uint8_t *)prova_texto;
    prova.len = (uint16_t)strlen(prova_texto);

    protocomm_ble_config_t config = {
        .nu_lookup = pontos,
        .nu_lookup_count = sizeof(pontos) / sizeof(pontos[0]),
    };
    strlcpy(config.device_name, nome, sizeof(config.device_name));
    memcpy(config.service_uuid, servico, sizeof(servico));
    esp_err_t err = protocomm_ble_start(pc, &config);
    if (err != ESP_OK) {
        protocomm_delete(pc);
        return err;
    }
    /* O formato do "prov" é o que a biblioteca do Android da Espressif espera. */
    static const char versao[] = "{\"prov\":{\"ver\":\"v1.1\",\"sec_ver\":1,\"cap\":[]},\"mono\":{\"ver\":1}}";
    if ((err = protocomm_set_version(pc, "proto-ver", versao)) != ESP_OK ||
        (err = protocomm_set_security(pc, "prov-session", &protocomm_security1, &prova)) != ESP_OK ||
        (err = protocomm_add_endpoint(pc, "mono", ao_pedido, NULL)) != ESP_OK) {
        protocomm_ble_stop(pc);
        protocomm_delete(pc);
        return err;
    }
    unsigned agora = (unsigned)esp_get_free_heap_size();
    ESP_LOGI(TAG, "Bluetooth ligado como %s: usa %u bytes, sobram %u", nome, antes - agora, agora);
    return ESP_OK;
}
