#include "luz_configurar.h"
#include "teste.h"

static luz_cfg_pedido_t p;
static char s[LUZ_CFG_RESPOSTA_MAX];

static bool ler(const char *json)
{
    return luz_cfg_ler(json, strlen(json), &p);
}

TESTE(le_os_pedidos)
{
    CONFERIR(ler("{\"op\":\"info\"}"));
    CONFERIR_INT(LUZ_CFG_INFO, p.op);
    CONFERIR(ler("{\"op\":\"estado\"}"));
    CONFERIR_INT(LUZ_CFG_ESTADO, p.op);
    CONFERIR(ler("{\"op\":\"redes\"}"));
    CONFERIR(!p.de_novo);
    CONFERIR(ler("{\"op\":\"redes\",\"deNovo\":true}"));
    CONFERIR_INT(LUZ_CFG_REDES, p.op);
    CONFERIR(p.de_novo);
    CONFERIR(ler("{\"op\":\"configurar\",\"ssid\":\"Galpão\",\"senha\":\"a\\\"b\",\"api\":\"https://x.y\","
                 "\"codigo\":\"ABCD-2345\"}"));
    CONFERIR_INT(LUZ_CFG_CONFIGURAR, p.op);
    CONFERIR_TEXTO("Galpão", p.ssid);
    CONFERIR_TEXTO("a\"b", p.senha);
    CONFERIR_TEXTO("https://x.y", p.api);
    CONFERIR_TEXTO("ABCD-2345", p.codigo);
}

TESTE(sem_ssid_fica_o_wifi_gravado)
{
    CONFERIR(ler("{\"op\":\"configurar\",\"codigo\":\"ABCD-2345\"}"));
    CONFERIR_TEXTO("", p.ssid);
    CONFERIR_TEXTO("", p.api);
    CONFERIR(ler("{\"op\":\"configurar\",\"ssid\":null,\"codigo\":\"ABCD-2345\"}"));
    CONFERIR_TEXTO("", p.ssid);
}

TESTE(recusa_o_que_nao_serve)
{
    CONFERIR(!ler(""));
    CONFERIR(!ler("[]"));
    CONFERIR(!ler("{}"));
    CONFERIR(!ler("{\"op\":\"apagar\"}"));
    CONFERIR(!ler("{\"op\":1}"));
    CONFERIR(!ler("{\"op\":\"configurar\",\"ssid\":5}"));
    /* Um SSID tem no máximo 32 bytes: cortar conectaria em outra rede. */
    CONFERIR(ler("{\"op\":\"configurar\",\"ssid\":\"12345678901234567890123456789012\"}"));
    CONFERIR(!ler("{\"op\":\"configurar\",\"ssid\":\"123456789012345678901234567890123\"}"));
    CONFERIR_INT(LUZ_CFG_INVALIDO, p.op);
}

TESTE(respostas)
{
    CONFERIR(luz_cfg_info("0.1.0", "X", "C1 / módulo 1", "Rede", "https://x.y", s, sizeof(s)) > 0);
    CONFERIR_TEXTO("{\"versao\":\"0.1.0\",\"placa\":\"X\",\"modulo\":\"C1 / módulo 1\",\"ssid\":\"Rede\","
                   "\"api\":\"https://x.y\"}", s);
    CONFERIR(luz_cfg_estado("erro", "Código \"errado\"", s, sizeof(s)) > 0);
    CONFERIR_TEXTO("{\"estado\":\"erro\",\"mensagem\":\"Código \\\"errado\\\"\"}", s);
    CONFERIR_INT(-1, luz_cfg_estado("erro", "mensagem", s, 10));
}

TESTE(redes_sem_repetir_e_ate_onde_couber)
{
    const luz_cfg_rede_t redes[] = { { "A", -40 }, { "", -45 }, { "B", -50 }, { "A", -60 } };
    CONFERIR(luz_cfg_redes(redes, 4, false, s, sizeof(s)) > 0);
    CONFERIR_TEXTO("{\"buscando\":false,\"redes\":[{\"ssid\":\"A\",\"rssi\":-40},{\"ssid\":\"B\",\"rssi\":-50}]}", s);
    CONFERIR(luz_cfg_redes(NULL, 0, true, s, sizeof(s)) > 0);
    CONFERIR_TEXTO("{\"buscando\":true,\"redes\":[]}", s);

    luz_cfg_rede_t muitas[20];
    for (int i = 0; i < 20; i++) {
        snprintf(muitas[i].ssid, sizeof(muitas[i].ssid), "Uma rede de nome comprido %c", 'a' + i);
        muitas[i].rssi = -40 - i;
    }
    int n = luz_cfg_redes(muitas, 20, false, s, sizeof(s));
    CONFERIR(n > 300 && n < (int)sizeof(s));
    CONFERIR(strstr(s, "comprido a") != NULL);
    CONFERIR(strstr(s, "comprido t") == NULL);
    CONFERIR_TEXTO("}]}", s + n - 3); /* cortou numa rede inteira: segue JSON */
}

TESTE(qr_da_tela)
{
    CONFERIR_INT(17, luz_cfg_qr("mono-colmeia-e3b4", "swuhaurt", s, sizeof(s)));
    CONFERIR_TEXTO("LUZ:E3B4:SWUHAURT", s);
    CONFERIR_INT(-1, luz_cfg_qr("mono-colmeia-e3b4", "swuhaurt", s, 17));
}

void testes_configurar(void)
{
    RODAR(le_os_pedidos);
    RODAR(sem_ssid_fica_o_wifi_gravado);
    RODAR(recusa_o_que_nao_serve);
    RODAR(respostas);
    RODAR(redes_sem_repetir_e_ate_onde_couber);
    RODAR(qr_da_tela);
}
