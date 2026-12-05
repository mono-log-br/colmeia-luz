#include "fluxo.h"

#include <stdlib.h>
#include <string.h>

#include "atualizacao.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "luz_atualizacao.h"
#include "luz_sse.h"
#include "pareamento.h"
#include "quadro.h"
#include "sdkconfig.h"
#include "wifi.h"

static const char *TAG = "fluxo";

/* Tempo limite de cada leitura. Acima dos 25 s do batimento: se uma versão do IDF devolver 0 no tempo limite
 * (em vez de -ESP_ERR_HTTP_EAGAIN), o fluxo ocioso não cai à toa. O apagar dos 70 s não depende disto: a tarefa
 * de desenho confere o cão de guarda sozinha a cada quadro. */
#define TEMPO_LEITURA_MS 30000
#define ESPERA_ATUALIZACAO_FALHOU_MS (30 * 60 * 1000)

typedef struct {
    luz_atz_regra_t regra;     /* da versão do último mapa */
    bool atualizar;            /* pedir atualização ao sair da leitura */
    luz_versao_publicada_t versao;
    int64_t atualizacao_falhou_ms; /* não tenta de novo logo depois de falhar */
    bool falhou;
} fluxo_estado_t;

static fluxo_estado_t estado;

static void decidir_atualizacao(bool tem_quadro, int acesos)
{
    if (estado.falhou && quadro_agora_ms() - estado.atualizacao_falhou_ms < ESPERA_ATUALIZACAO_FALHOU_MS) {
        return;
    }
    if (luz_atz_comecar(estado.regra, tem_quadro, acesos)) {
        estado.atualizar = true;
    }
}

static void ao_evento(void *ctx, const char *tipo, const char *dados, size_t tamanho)
{
    int64_t agora = quadro_agora_ms();
    luz_cx_evento(quadro_travar(), agora);
    quadro_destravar();

    if (strcmp(tipo, "mapa") == 0) {
        if (quadro_receber_mapa(dados, tamanho) != LUZ_OK) {
            return;
        }
        atualizacao_mapa_recebido();
        luz_versao_publicada_t v;
        quadro_versao_publicada(&v);
        estado.versao = v;
        estado.regra = luz_atz_regra(pareamento_versao_codigo(), &v);
        if (estado.regra == LUZ_ATZ_JA) {
            /* Abaixo da mínima: não acende nicho nenhum, atualiza já. */
            ESP_LOGW(TAG, "versão %d abaixo da mínima %d", pareamento_versao_codigo(), v.minima);
            luz_cx_atualizando(quadro_travar());
            quadro_destravar();
            decidir_atualizacao(false, 0);
        } else {
            /* Um mapa novo pode ter baixado a mínima: deixa de esperar a atualização. */
            luz_conexao_t *cx = quadro_travar();
            if (cx->estado == LUZ_CX_ATUALIZANDO) {
                cx->estado = LUZ_CX_CONECTADO;
            }
            quadro_destravar();
        }
    } else if (strcmp(tipo, "quadro") == 0) {
        int acesos = 0;
        if (quadro_receber_quadro(dados, tamanho, &acesos) == LUZ_OK && estado.regra == LUZ_ATZ_QUANDO_VAZIO) {
            decidir_atualizacao(true, acesos);
        }
    }
    /* "batimento" e qualquer outro: só a notícia, já contada. */
}

static void ao_retry(void *ctx, uint32_t ms)
{
    luz_cx_retry(quadro_travar(), ms);
    quadro_destravar();
}

/* Abre o pedido; devolve o status HTTP, ou -1 sem resposta. */
static int abrir(esp_http_client_handle_t cliente)
{
    esp_err_t err = esp_http_client_open(cliente, 0);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "sem conexão: %s", esp_err_to_name(err));
        return -1;
    }
    esp_http_client_fetch_headers(cliente);
    int status = esp_http_client_get_status_code(cliente);
    return status > 0 ? status : -1;
}

static void esperar(uint32_t ms)
{
    ESP_LOGI(TAG, "tenta de novo em %lu ms", (unsigned long)ms);
    vTaskDelay(pdMS_TO_TICKS(ms));
}

fluxo_resultado_t fluxo_executar(const char *api, const char *token)
{
    char url[LUZ_URL_MAX + 40];
    luz_url_juntar(api, "/api/AparelhoLuz/eventos", url, sizeof(url));
    char *dados = malloc(CONFIG_COLMEIA_SSE_BUFFER);
    if (dados == NULL) {
        ESP_LOGE(TAG, "sem memória para o fluxo");
        abort();
    }
    luz_sse_t sse;
    luz_sse_iniciar(&sse, dados, CONFIG_COLMEIA_SSE_BUFFER, ao_evento, ao_retry, NULL);
    memset(&estado, 0, sizeof(estado));

    for (;;) {
        wifi_esperar_conexao();
        luz_sse_reiniciar(&sse);
        estado.atualizar = false;
        estado.regra = LUZ_ATZ_NADA;

        esp_http_client_config_t config = {
            .url = url,
            .method = HTTP_METHOD_GET,
            .timeout_ms = TEMPO_LEITURA_MS,
            .crt_bundle_attach = esp_crt_bundle_attach,
            .keep_alive_enable = true,
            .buffer_size = 1024,
        };
        esp_http_client_handle_t cliente = esp_http_client_init(&config);
        if (cliente == NULL) {
            esperar(5000);
            continue;
        }
        esp_http_client_set_header(cliente, "Accept", "text/event-stream");
        esp_http_client_set_header(cliente, "Cache-Control", "no-cache");
        esp_http_client_set_header(cliente, "X-Aparelho-Token", token);
        esp_http_client_set_header(cliente, "X-Aparelho-Versao", pareamento_versao_texto());

        int status = abrir(cliente);
        uint32_t espera = 0;
        luz_cx_acao_t acao = luz_cx_resposta(quadro_travar(), status, quadro_agora_ms(), esp_random(), &espera);
        quadro_destravar();

        if (acao == LUZ_CX_APAGAR_TOKEN) {
            ESP_LOGW(TAG, "401: token recusado");
            esp_http_client_close(cliente);
            esp_http_client_cleanup(cliente);
            free(dados);
            return FLUXO_TOKEN_RECUSADO;
        }
        if (acao == LUZ_CX_ESPERAR) {
            ESP_LOGW(TAG, "fluxo respondeu %d", status);
            esp_http_client_close(cliente);
            esp_http_client_cleanup(cliente);
            esperar(espera);
            continue;
        }

        ESP_LOGI(TAG, "fluxo aberto");
        /*
         * Lê de 1 byte em 1 byte: o esp_http_client_read só volta quando enche o tamanho pedido (ou no tempo
         * limite), e um batimento de 30 bytes esperaria o tempo limite. Com 1 byte ele volta assim que chega um byte do
         * corpo (já sem o chunked). Com TLS o byte sai do registro já decifrado na memória do mbedtls; o custo
         * é uma chamada por byte (um mapa de 10 KB leva dezenas de ms).
         */
        unsigned desde_conferencia = 0;
        for (;;) {
            char c;
            int n = esp_http_client_read(cliente, &c, 1);
            if (n == 1) {
                luz_sse_alimentar(&sse, &c, 1);
                if (++desde_conferencia < 256 && !estado.atualizar) {
                    continue;
                }
            } else if (n != -ESP_ERR_HTTP_EAGAIN) {
                ESP_LOGW(TAG, "fluxo terminou (%d)", n); /* 0: a API fechou; negativo: erro */
                break;
            }
            desde_conferencia = 0;
            bool vencido = luz_cx_vencido(quadro_travar(), quadro_agora_ms());
            quadro_destravar();
            if (vencido) {
                ESP_LOGW(TAG, "70 s sem evento: derrubando a conexão");
                break;
            }
            if (estado.atualizar) {
                break;
            }
        }
        esp_http_client_close(cliente);
        esp_http_client_cleanup(cliente);

        /* Caiu. Saudável, a carência segura o último quadro enquanto reconecta (o fim planejado do fluxo da API);
         * senão, apaga tudo (luz velha é pior que apagada). A tarefa de desenho apaga sozinha quando a carência acaba,
         * e o mapa da conexão nova substitui o guardado. */
        luz_conexao_t *cx = quadro_travar();
        espera = luz_cx_queda(cx, quadro_agora_ms(), esp_random());
        bool carencia = luz_cx_em_carencia(cx, quadro_agora_ms());
        quadro_destravar();
        if (!carencia) {
            quadro_esquecer();
        }

        if (estado.atualizar) {
            luz_cx_atualizando(quadro_travar());
            quadro_destravar();
            if (atualizacao_executar(api, &estado.versao) == ESP_OK) {
                free(dados);
                return FLUXO_ATUALIZADO;
            }
            estado.falhou = true;
            estado.atualizacao_falhou_ms = quadro_agora_ms();
            luz_cx_iniciar(quadro_travar()); /* volta a conectar (e a acender, se a regra deixar) */
            quadro_destravar();
            espera = 1000;
        }
        esperar(espera);
    }
}
