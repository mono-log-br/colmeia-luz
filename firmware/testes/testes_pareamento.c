#include "luz_pareamento.h"
#include "teste.h"

TESTE(corpo_do_pareamento)
{
    char corpo[256];
    int n = luz_pareamento_corpo("ABCD-2345", "0.1.0", 100, "40:4C:CA:00:00:01", "ESP32-C6-LCD-1.47", corpo,
                                 sizeof(corpo));
    CONFERIR(n > 0);
    CONFERIR_TEXTO("{\"dsCodigo\":\"ABCD-2345\",\"dsVersao\":\"0.1.0\",\"nrVersao\":100,"
                   "\"dsMac\":\"40:4C:CA:00:00:01\",\"dsPlaca\":\"ESP32-C6-LCD-1.47\"}",
                   corpo);
    /* Código com aspas: escapado. */
    n = luz_pareamento_corpo("A\"B", "0.1.0", 100, "", "", corpo, sizeof(corpo));
    CONFERIR(strstr(corpo, "\"A\\\"B\"") != NULL);
    CONFERIR_INT(-1, luz_pareamento_corpo("ABCD-2345", "0.1.0", 100, "x", "y", corpo, 20));
}

TESTE(resposta_do_pareamento)
{
    luz_pareamento_resposta_t r;
    const char *ok = "{\"token\":\"tk-123\",\"dsCliente\":\"Loja Exemplo\",\"dsGalpao\":\"Galpão 9\","
                     "\"dsModulo\":\"Z9 / módulo 1\"}";
    CONFERIR(luz_pareamento_resposta(ok, strlen(ok), &r));
    CONFERIR_TEXTO("tk-123", r.token);
    CONFERIR_TEXTO("Z9 / módulo 1", r.modulo);
    CONFERIR_TEXTO("Galpão 9", r.galpao);
    CONFERIR(!luz_pareamento_resposta("{\"token\":\"\"}", 12, &r));
    CONFERIR(!luz_pareamento_resposta("lixo", 4, &r));
}

TESTE(mensagem_de_erro)
{
    char m[128];
    const char *problema = "{\"type\":\"x\",\"title\":\"Pedido inválido\",\"status\":400,"
                           "\"detail\":\"Código vencido.\"}";
    luz_pareamento_mensagem(400, problema, strlen(problema), m, sizeof(m));
    CONFERIR_TEXTO("Código vencido.", m);
    const char *so_titulo = "{\"title\":\"Pedido inválido\",\"status\":400}";
    luz_pareamento_mensagem(400, so_titulo, strlen(so_titulo), m, sizeof(m));
    CONFERIR_TEXTO("Pedido inválido", m);
    luz_pareamento_mensagem(429, "", 0, m, sizeof(m));
    CONFERIR(strstr(m, "Espere") != NULL);
    luz_pareamento_mensagem(500, "<html>", 6, m, sizeof(m));
    CONFERIR(strstr(m, "HTTP 500") != NULL);
    luz_pareamento_mensagem(-1, NULL, 0, m, sizeof(m));
    CONFERIR(strstr(m, "Wi-Fi") != NULL);
}

TESTE(campos_do_formulario)
{
    char v[64];
    const char *corpo = "ssid=Rede+do+Galp%C3%A3o&senha=a%26b%3Dc&codigo=abcd-2345&api=&x";
    CONFERIR(luz_form_campo(corpo, "ssid", v, sizeof(v)));
    CONFERIR_TEXTO("Rede do Galpão", v);
    CONFERIR(luz_form_campo(corpo, "senha", v, sizeof(v)));
    CONFERIR_TEXTO("a&b=c", v);
    CONFERIR(luz_form_campo(corpo, "codigo", v, sizeof(v)));
    CONFERIR_TEXTO("abcd-2345", v);
    CONFERIR(luz_form_campo(corpo, "api", v, sizeof(v)));
    CONFERIR_TEXTO("", v);
    CONFERIR(luz_form_campo(corpo, "x", v, sizeof(v)));
    CONFERIR(!luz_form_campo(corpo, "ssi", v, sizeof(v)));
    CONFERIR(!luz_form_campo(corpo, "nada", v, sizeof(v)));
    CONFERIR(!luz_form_campo(corpo, "ssid", v, 5)); /* não coube */
    CONFERIR(luz_form_campo("a=%zz%4", "a", v, sizeof(v)));
    CONFERIR_TEXTO("%zz%4", v); /* % inválido fica como veio */
}

TESTE(escapar_html)
{
    char s[64];
    luz_html_escapar("<Rede \"A\" & 'B'>", s, sizeof(s));
    CONFERIR_TEXTO("&lt;Rede &quot;A&quot; &amp; &#39;B&#39;&gt;", s);
    luz_html_escapar("a&b", s, 4);
    CONFERIR_TEXTO("a", s); /* não corta a entidade */
}

TESTE(servidor_da_api)
{
    char s[32];
    CONFERIR_INT(15, luz_api_servidor("https://app.mono.log.br/", s, sizeof(s)));
    CONFERIR_TEXTO("app.mono.log.br", s);
    luz_api_servidor("http://192.168.0.5:5000/api", s, sizeof(s));
    CONFERIR_TEXTO("192.168.0.5:5000", s);
    luz_api_servidor("app.mono.log.br", s, sizeof(s));
    CONFERIR_TEXTO("app.mono.log.br", s); /* sem esquema, vale como veio */
    luz_api_servidor("https://app.mono.log.br", s, 4);
    CONFERIR_TEXTO("app", s); /* corta no que cabe */
    CONFERIR(luz_api_mesma("https://app.mono.log.br", "HTTPS://App.Mono.Log.Br//"));
    CONFERIR(!luz_api_mesma("https://app.mono.log.br", "http://192.168.0.5:5000"));
    CONFERIR(!luz_api_mesma("https://app.mono.log.br", "http://app.mono.log.br"));
}

TESTE(utf8)
{
    const char *t = "Aç€😀\xff";
    CONFERIR_INT('A', luz_utf8_proximo(&t));
    CONFERIR_INT(0xE7, luz_utf8_proximo(&t));
    CONFERIR_INT(0x20AC, luz_utf8_proximo(&t));
    CONFERIR_INT(0x1F600, luz_utf8_proximo(&t));
    CONFERIR_INT('?', luz_utf8_proximo(&t));
    CONFERIR_INT(0, luz_utf8_proximo(&t));
}

void testes_pareamento(void)
{
    RODAR(corpo_do_pareamento);
    RODAR(resposta_do_pareamento);
    RODAR(mensagem_de_erro);
    RODAR(campos_do_formulario);
    RODAR(escapar_html);
    RODAR(servidor_da_api);
    RODAR(utf8);
}
