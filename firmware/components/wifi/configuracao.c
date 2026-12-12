/*
 * O modo de configuração: a rede própria mono-colmeia-xxxx (WPA2, senha sorteada na primeira vez e mostrada na tela)
 * e uma página só, em 192.168.4.1: a rede do galpão (da busca ou digitada), a senha, o código de pareamento e,
 * no avançado, o endereço da API. Ao enviar, conecta, pareia e mostra o erro na página, ou grava e reinicia.
 *
 * O trabalho roda numa tarefa à parte e a página se recarrega até terminar: ao conectar na rede do galpão o
 * ponto de acesso troca de canal e o celular pode cair por uns segundos.
 *
 * Portal cativo: para o celular abrir a página sozinho ao entrar na rede, o aparelho responde toda consulta de DNS
 * com o próprio endereço (o DHCP já o anuncia como servidor de DNS) e redireciona para a página qualquer endereço
 * que não seja dela. O teste de internet do celular cai nesse redirecionamento e ele mostra "fazer login na rede".
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "configuracao.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "luz_dns.h"
#include "luz_pareamento.h"
#include "lwip/sockets.h"
#include "pareamento.h"
#include "wifi.h"

static const char *TAG = "configuracao";

typedef enum { PARADO, TRABALHANDO, ERRO, PRONTO } fase_t;

static struct {
    SemaphoreHandle_t trava;
    fase_t fase;
    char mensagem[256];
    armazenamento_config_t atual;   /* o que estava gravado */
    armazenamento_config_t pedido;  /* o que veio da página */
    char codigo[32];
    wifi_configuracao_info_t info;
    wifi_ao_configuracao_t ao_mostrar;
} portal;

#define MAX_REDES 20
static wifi_ap_record_t redes[MAX_REDES];
static uint16_t n_redes;
static SemaphoreHandle_t trava_redes;
static TaskHandle_t tarefa_das_redes;
static volatile bool buscando_redes;

static void mostrar(const char *mensagem)
{
    portal.info.mensagem = mensagem;
    if (portal.ao_mostrar != NULL) {
        portal.ao_mostrar(&portal.info);
    }
}

static void definir_fase(fase_t fase, const char *mensagem)
{
    xSemaphoreTake(portal.trava, portMAX_DELAY);
    portal.fase = fase;
    snprintf(portal.mensagem, sizeof(portal.mensagem), "%s", mensagem != NULL ? mensagem : "");
    xSemaphoreGive(portal.trava);
}

static void buscar_redes(void)
{
    wifi_scan_config_t config = { 0 };
    uint16_t n = MAX_REDES;
    xSemaphoreTake(trava_redes, portMAX_DELAY);
    if (esp_wifi_scan_start(&config, true) == ESP_OK && esp_wifi_scan_get_ap_records(&n, redes) == ESP_OK) {
        n_redes = n;
    }
    xSemaphoreGive(trava_redes);
}

/* A busca leva segundos e a tarefa do Bluetooth não pode esperar: para ele, busca aqui, uma vez ao entrar no modo e
 * outra a cada pedido. */
static void tarefa_redes(void *arg)
{
    for (;;) {
        xSemaphoreTake(portal.trava, portMAX_DELAY);
        bool trabalhando = portal.fase == TRABALHANDO;
        xSemaphoreGive(portal.trava);
        if (!trabalhando) {
            buscar_redes();
        }
        buscando_redes = false;
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    }
}

int configuracao_redes(luz_cfg_rede_t *saida, int max, bool de_novo, bool *buscando)
{
    if (de_novo && tarefa_das_redes != NULL && !buscando_redes) {
        buscando_redes = true;
        xTaskNotifyGive(tarefa_das_redes);
    }
    *buscando = buscando_redes || xSemaphoreTake(trava_redes, 0) != pdTRUE;
    if (*buscando) {
        return 0;
    }
    int n = 0;
    for (; n < n_redes && n < max; n++) {
        snprintf(saida[n].ssid, sizeof(saida[n].ssid), "%.32s", (const char *)redes[n].ssid);
        saida[n].rssi = redes[n].rssi;
    }
    xSemaphoreGive(trava_redes);
    return n;
}

const armazenamento_config_t *configuracao_atual(void)
{
    return &portal.atual;
}

const char *configuracao_estado(char *mensagem, size_t capacidade)
{
    static const char *const nomes[] = { "parado", "trabalhando", "erro", "pronto" }; /* na ordem de fase_t */
    xSemaphoreTake(portal.trava, portMAX_DELAY);
    fase_t fase = portal.fase;
    snprintf(mensagem, capacidade, "%s", portal.mensagem);
    xSemaphoreGive(portal.trava);
    return nomes[fase];
}

static void enviar_escapado(httpd_req_t *req, const char *texto)
{
    char buf[200];
    luz_html_escapar(texto, buf, sizeof(buf));
    httpd_resp_sendstr_chunk(req, buf);
}

#define CABECALHO \
    "<!doctype html><html lang=\"pt-BR\"><head><meta charset=\"utf-8\">" \
    "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">%s<title>Luz da colmeia</title>" \
    "<style>body{font-family:system-ui,sans-serif;max-width:28rem;margin:1rem auto;padding:0 1rem;color:#222}" \
    "h1{font-size:1.3rem}label{display:block;margin-top:1rem;font-weight:600}" \
    "input,select{width:100%%;box-sizing:border-box;padding:.6rem;font-size:1rem;margin-top:.3rem}" \
    "button{margin-top:1.5rem;width:100%%;padding:.8rem;font-size:1.1rem;background:#1f5fbf;color:#fff;" \
    "border:0;border-radius:.3rem}.erro{background:#fde8e8;border-left:4px solid #c00;padding:.6rem}" \
    ".ok{background:#e6f4ea;border-left:4px solid #1b7f3b;padding:.6rem}small{color:#555}" \
    "details{margin-top:1rem}.servidor{background:#eef3fb;border-left:4px solid #1f5fbf;padding:.6rem}" \
    ".aviso{background:#fff4e0;border-left:4px solid #c77700;padding:.6rem}</style></head><body><h1>Luz da colmeia</h1>"

static void enviar_cabecalho(httpd_req_t *req, bool recarregar)
{
    char buf[1024];
    snprintf(buf, sizeof(buf), CABECALHO, recarregar ? "<meta http-equiv=\"refresh\" content=\"2\">" : "");
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_sendstr_chunk(req, buf);
}

static esp_err_t pagina_formulario(httpd_req_t *req, const char *erro)
{
    xSemaphoreTake(portal.trava, portMAX_DELAY);
    bool trabalhando = portal.fase == TRABALHANDO;
    xSemaphoreGive(portal.trava);
    if (!trabalhando) {
        buscar_redes();
    }
    enviar_cabecalho(req, false);
    if (erro != NULL && erro[0] != '\0') {
        httpd_resp_sendstr_chunk(req, "<p class=\"erro\">");
        enviar_escapado(req, erro);
        httpd_resp_sendstr_chunk(req, "</p>");
    }
    if (portal.atual.token[0] != '\0') {
        httpd_resp_sendstr_chunk(req, "<p class=\"ok\">Este aparelho já está pareado");
        if (portal.atual.modulo[0] != '\0') {
            httpd_resp_sendstr_chunk(req, " (");
            enviar_escapado(req, portal.atual.modulo);
            httpd_resp_sendstr_chunk(req, ")");
        }
        httpd_resp_sendstr_chunk(req, ". Deixe o código em branco para só trocar o Wi-Fi.</p>");
    }
    /* O servidor sempre à vista: a API fica gravada do último pareamento, e um aparelho que pareou com um servidor
     * de teste voltaria a ele sem ninguém perceber. Fora do padrão, avisa e abre o Avançado. */
    char servidor[LUZ_URL_MAX];
    luz_api_servidor(portal.atual.api, servidor, sizeof(servidor));
    bool padrao = luz_api_mesma(portal.atual.api, CONFIG_COLMEIA_API_PADRAO);
    httpd_resp_sendstr_chunk(req, padrao ? "<p class=\"servidor\">Vai parear com <b>"
                                         : "<p class=\"aviso\">Vai parear com <b>");
    enviar_escapado(req, servidor);
    if (padrao) {
        httpd_resp_sendstr_chunk(req, "</b>.</p>");
    } else {
        char padrao_servidor[LUZ_URL_MAX];
        luz_api_servidor(CONFIG_COLMEIA_API_PADRAO, padrao_servidor, sizeof(padrao_servidor));
        httpd_resp_sendstr_chunk(req, "</b>, que não é o servidor padrão (");
        enviar_escapado(req, padrao_servidor);
        httpd_resp_sendstr_chunk(req, "). Para usar o padrão, troque o endereço em Avançado.</p>");
    }
    httpd_resp_sendstr_chunk(req, "<form method=\"post\" action=\"/configurar\">"
                                  "<label for=\"ssid\">Wi-Fi do galpão</label><select id=\"ssid\" name=\"ssid\">");
    xSemaphoreTake(trava_redes, portMAX_DELAY);
    for (int i = 0; i < n_redes; i++) {
        const char *nome = (const char *)redes[i].ssid;
        bool repetida = nome[0] == '\0';
        for (int j = 0; j < i && !repetida; j++) {
            repetida = strcmp(nome, (const char *)redes[j].ssid) == 0;
        }
        if (repetida) {
            continue;
        }
        httpd_resp_sendstr_chunk(req, "<option value=\"");
        enviar_escapado(req, nome);
        httpd_resp_sendstr_chunk(req, strcmp(nome, portal.atual.ssid) == 0 ? "\" selected>" : "\">");
        enviar_escapado(req, nome);
        char sinal[24];
        snprintf(sinal, sizeof(sinal), " (%d dBm)</option>", redes[i].rssi);
        httpd_resp_sendstr_chunk(req, sinal);
    }
    xSemaphoreGive(trava_redes);
    httpd_resp_sendstr_chunk(req, "</select>"
                                  "<label for=\"outra\">Ou digite o nome da rede</label>"
                                  "<input id=\"outra\" name=\"outra\" maxlength=\"32\" autocomplete=\"off\">"
                                  "<label for=\"senha\">Senha do Wi-Fi</label>"
                                  "<input id=\"senha\" name=\"senha\" type=\"password\" maxlength=\"64\">"
                                  "<label for=\"codigo\">Código de pareamento</label>"
                                  "<input id=\"codigo\" name=\"codigo\" maxlength=\"20\" placeholder=\"ABCD-2345\" "
                                  "autocapitalize=\"characters\" autocomplete=\"off\">"
                                  "<small>Gerado no web, em Luzes da colmeia. Vale 15 minutos.</small>");
    httpd_resp_sendstr_chunk(req, padrao ? "<details><summary>Avançado</summary>"
                                         : "<details open><summary>Avançado</summary>");
    httpd_resp_sendstr_chunk(req, "<label for=\"api\">Endereço da API</label><input id=\"api\" name=\"api\" value=\"");
    enviar_escapado(req, portal.atual.api);
    httpd_resp_sendstr_chunk(req, "\"><small>Padrão: ");
    enviar_escapado(req, CONFIG_COLMEIA_API_PADRAO);
    httpd_resp_sendstr_chunk(req, "</small></details><button type=\"submit\">Conectar</button></form>"
                                  "<p><small>Versão ");
    enviar_escapado(req, pareamento_versao_texto());
    httpd_resp_sendstr_chunk(req, "</small></p></body></html>");
    return httpd_resp_sendstr_chunk(req, NULL);
}

static esp_err_t get_raiz(httpd_req_t *req)
{
    return pagina_formulario(req, NULL);
}

static void tarefa_trabalho(void *arg)
{
    armazenamento_config_t *pedido = &portal.pedido;
    char mensagem[256];

    mostrar("Conectando no Wi-Fi...");
    wifi_config_t config = { 0 };
    wifi_copiar_campo(config.sta.ssid, sizeof(config.sta.ssid), pedido->ssid);
    wifi_copiar_campo(config.sta.password, sizeof(config.sta.password), pedido->senha_wifi);
    config.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
    esp_wifi_disconnect();
    esp_wifi_set_config(WIFI_IF_STA, &config);
    esp_wifi_connect();
    if (!wifi_esperar_conexao_ms(20000)) {
        esp_wifi_disconnect();
        snprintf(mensagem, sizeof(mensagem), "Não conectou no Wi-Fi \"%s\". Confira o nome e a senha.",
                 pedido->ssid);
        definir_fase(ERRO, mensagem);
        mostrar(NULL);
        vTaskDelete(NULL);
        return;
    }

    if (portal.codigo[0] != '\0') {
        mostrar("Pareando...");
        luz_pareamento_resposta_t *resposta = calloc(1, sizeof(*resposta));
        esp_err_t err = resposta != NULL ? pareamento_executar(pedido->api, portal.codigo, resposta, mensagem,
                                                                sizeof(mensagem))
                                         : ESP_ERR_NO_MEM;
        if (err != ESP_OK) {
            esp_wifi_disconnect();
            definir_fase(ERRO, mensagem);
            mostrar(NULL);
            free(resposta);
            vTaskDelete(NULL);
            return;
        }
        snprintf(pedido->token, sizeof(pedido->token), "%s", resposta->token);
        snprintf(pedido->modulo, sizeof(pedido->modulo), "%s", resposta->modulo);
        free(resposta);
    } else {
        /* Sem código: mantém o pareamento que já havia (só troca o Wi-Fi ou a API). */
        snprintf(pedido->token, sizeof(pedido->token), "%s", portal.atual.token);
        snprintf(pedido->modulo, sizeof(pedido->modulo), "%s", portal.atual.modulo);
    }

    ESP_LOGI(TAG, "menor memória livre até aqui: %u bytes", (unsigned)esp_get_minimum_free_heap_size());
    if (armazenamento_gravar(pedido) != ESP_OK) {
        definir_fase(ERRO, "Não foi possível gravar a configuração.");
        mostrar(NULL);
        vTaskDelete(NULL);
        return;
    }
    snprintf(mensagem, sizeof(mensagem), "Pronto%s%s. O aparelho vai reiniciar e acender o sinal de conectando.",
             pedido->modulo[0] != '\0' ? ": " : "", pedido->modulo);
    definir_fase(PRONTO, mensagem);
    mostrar("Pronto. Reiniciando...");
    vTaskDelay(pdMS_TO_TICKS(5000)); /* dá tempo de a página mostrar */
    esp_restart();
}

const char *configuracao_pedir(const char *ssid, const char *senha, const char *api, const char *codigo)
{
    /* A página e o Bluetooth podem pedir juntos: quem chega primeiro reserva a vez. */
    xSemaphoreTake(portal.trava, portMAX_DELAY);
    bool ocupado = portal.fase == TRABALHANDO || portal.fase == PRONTO;
    if (!ocupado) {
        portal.fase = TRABALHANDO;
        portal.mensagem[0] = '\0';
    }
    xSemaphoreGive(portal.trava);
    if (ocupado) {
        return NULL;
    }
    armazenamento_config_t *p = &portal.pedido;
    *p = portal.atual;
    if (ssid[0] != '\0') {
        snprintf(p->ssid, sizeof(p->ssid), "%s", ssid);
        snprintf(p->senha_wifi, sizeof(p->senha_wifi), "%s", senha);
    }
    if (api[0] != '\0') {
        snprintf(p->api, sizeof(p->api), "%s", api);
        size_t t = strlen(p->api);
        while (t > 0 && p->api[t - 1] == '/') {
            p->api[--t] = '\0'; /* sem a barra do fim */
        }
    }
    snprintf(portal.codigo, sizeof(portal.codigo), "%s", codigo);

    const char *erro = NULL;
    if (p->ssid[0] == '\0') {
        erro = "Escolha ou digite a rede Wi-Fi.";
    } else if (portal.codigo[0] == '\0' && portal.atual.token[0] == '\0') {
        erro = "Digite o código de pareamento gerado no web.";
    } else if (strncmp(p->api, "https://", 8) != 0 && strncmp(p->api, "http://", 7) != 0) {
        erro = "O endereço da API começa com https://.";
    } else if (xTaskCreate(tarefa_trabalho, "configurar", 8192, NULL, 5, NULL) != pdPASS) {
        erro = "Sem memória. Tente de novo.";
    }
    if (erro != NULL) {
        definir_fase(PARADO, NULL);
    }
    return erro;
}

static esp_err_t post_configurar(httpd_req_t *req)
{
    char corpo[768];
    if (req->content_len >= sizeof(corpo)) {
        return pagina_formulario(req, "Dados grandes demais.");
    }
    int lidos = 0;
    while (lidos < (int)req->content_len) {
        int n = httpd_req_recv(req, corpo + lidos, req->content_len - lidos);
        if (n <= 0) {
            if (n == HTTPD_SOCK_ERR_TIMEOUT) {
                continue;
            }
            return ESP_FAIL;
        }
        lidos += n;
    }
    corpo[lidos] = '\0';

    char ssid[33] = "", senha[65] = "", api[LUZ_URL_MAX] = "", codigo[32] = "";
    luz_form_campo(corpo, "outra", ssid, sizeof(ssid));
    if (ssid[0] == '\0') {
        luz_form_campo(corpo, "ssid", ssid, sizeof(ssid));
    }
    luz_form_campo(corpo, "senha", senha, sizeof(senha));
    luz_form_campo(corpo, "api", api, sizeof(api));
    luz_form_campo(corpo, "codigo", codigo, sizeof(codigo));
    const char *erro = configuracao_pedir(ssid, senha, api, codigo);
    if (erro != NULL) {
        return pagina_formulario(req, erro);
    }
    httpd_resp_set_status(req, "303 See Other");
    httpd_resp_set_hdr(req, "Location", "/resultado");
    return httpd_resp_send(req, NULL, 0);
}

static esp_err_t get_resultado(httpd_req_t *req)
{
    xSemaphoreTake(portal.trava, portMAX_DELAY);
    fase_t fase = portal.fase;
    char mensagem[sizeof(portal.mensagem)];
    memcpy(mensagem, portal.mensagem, sizeof(mensagem));
    xSemaphoreGive(portal.trava);

    if (fase == ERRO) {
        definir_fase(PARADO, NULL);
        return pagina_formulario(req, mensagem);
    }
    if (fase == PARADO) {
        httpd_resp_set_status(req, "303 See Other");
        httpd_resp_set_hdr(req, "Location", "/");
        return httpd_resp_send(req, NULL, 0);
    }
    enviar_cabecalho(req, fase == TRABALHANDO);
    if (fase == TRABALHANDO) {
        httpd_resp_sendstr_chunk(req, "<p>Conectando e pareando... Esta página se atualiza sozinha. Se o celular "
                                      "sair da rede, volte para a rede do aparelho.</p>");
    } else {
        httpd_resp_sendstr_chunk(req, "<p class=\"ok\">");
        enviar_escapado(req, mensagem);
        httpd_resp_sendstr_chunk(req, "</p>");
    }
    httpd_resp_sendstr_chunk(req, "</body></html>");
    return httpd_resp_sendstr_chunk(req, NULL);
}

/* Qualquer endereço que não é da página (o teste de internet do celular, um site qualquer) vai para ela. */
static esp_err_t redirecionar_para_a_pagina(httpd_req_t *req, httpd_err_code_t erro)
{
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", "http://192.168.4.1/");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, NULL, 0);
}

/* O DNS do portal cativo: responde tudo com 192.168.4.1 (a resposta é montada por luz_dns_responder). */
static void tarefa_dns(void *arg)
{
    static const uint8_t ip[4] = { 192, 168, 4, 1 };
    static uint8_t consulta[512], resposta[512 + 16];
    int soquete = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in aqui = { .sin_family = AF_INET, .sin_port = htons(53), .sin_addr.s_addr = htonl(INADDR_ANY) };
    if (soquete < 0 || bind(soquete, (struct sockaddr *)&aqui, sizeof(aqui)) != 0) {
        ESP_LOGW(TAG, "DNS do portal não abriu: a página só abre digitando o endereço");
        vTaskDelete(NULL);
    }
    for (;;) {
        struct sockaddr_in quem;
        socklen_t tam = sizeof(quem);
        int n = recvfrom(soquete, consulta, sizeof(consulta), 0, (struct sockaddr *)&quem, &tam);
        if (n <= 0) {
            continue;
        }
        size_t r = luz_dns_responder(consulta, (size_t)n, ip, resposta, sizeof(resposta));
        if (r > 0) {
            sendto(soquete, resposta, r, 0, (struct sockaddr *)&quem, tam);
        }
    }
}

void wifi_modo_configuracao(const armazenamento_config_t *atual, wifi_ao_configuracao_t ao_mostrar)
{
    portal.trava = xSemaphoreCreateMutex();
    portal.atual = *atual;
    portal.ao_mostrar = ao_mostrar;
    portal.fase = PARADO;

    wifi_nome_configuracao(portal.info.rede, sizeof(portal.info.rede));
    if (armazenamento_senha_configuracao(portal.info.senha, sizeof(portal.info.senha)) != ESP_OK) {
        snprintf(portal.info.senha, sizeof(portal.info.senha), "colmeia-luz"); /* NVS com defeito */
    }
    ESP_LOGW(TAG, "modo de configuração: rede %s, senha %s, página http://192.168.4.1", portal.info.rede,
             portal.info.senha);

    trava_redes = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(wifi_preparar(true));
    wifi_reconectar_sozinho(false);
    wifi_config_t ap = { 0 };
    wifi_copiar_campo(ap.ap.ssid, sizeof(ap.ap.ssid), portal.info.rede);
    ap.ap.ssid_len = strlen(portal.info.rede);
    wifi_copiar_campo(ap.ap.password, sizeof(ap.ap.password), portal.info.senha);
    ap.ap.channel = 1;
    ap.ap.max_connection = 4;
    ap.ap.authmode = WIFI_AUTH_WPA2_PSK;
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap));
    ESP_ERROR_CHECK(esp_wifi_start());

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = 8192;
    httpd_handle_t servidor = NULL;
    ESP_ERROR_CHECK(httpd_start(&servidor, &config));
    const httpd_uri_t rotas[] = {
        { .uri = "/", .method = HTTP_GET, .handler = get_raiz },
        { .uri = "/configurar", .method = HTTP_POST, .handler = post_configurar },
        { .uri = "/resultado", .method = HTTP_GET, .handler = get_resultado },
    };
    for (size_t i = 0; i < sizeof(rotas) / sizeof(rotas[0]); i++) {
        httpd_register_uri_handler(servidor, &rotas[i]);
    }
    httpd_register_err_handler(servidor, HTTPD_404_NOT_FOUND, redirecionar_para_a_pagina);
    xTaskCreate(tarefa_dns, "dns", 3072, NULL, 4, NULL);
    buscando_redes = true;
    xTaskCreate(tarefa_redes, "redes", 3072, NULL, 3, &tarefa_das_redes);

    /* Sem Bluetooth a página continua valendo. */
    esp_err_t err = bluetooth_iniciar(portal.info.rede, portal.info.senha);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Bluetooth não ligou (%s): fica só a página", esp_err_to_name(err));
    }
    portal.info.bluetooth = err == ESP_OK;
    mostrar(NULL);

    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}
