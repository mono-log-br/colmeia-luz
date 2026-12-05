#include "luz_versao.h"
#include "teste.h"

TESTE(codigo_da_versao)
{
    CONFERIR_INT(100, luz_versao_codigo("0.1.0"));
    CONFERIR_INT(10203, luz_versao_codigo("1.2.3"));
    CONFERIR_INT(9999, luz_versao_codigo("0.99.99"));
    CONFERIR_INT(100, luz_versao_codigo("v0.1.0"));
    CONFERIR_INT(101, luz_versao_codigo("0.1.1-dev"));
    CONFERIR_INT(-1, luz_versao_codigo("0.100.0"));
    CONFERIR_INT(-1, luz_versao_codigo("0.1"));
    CONFERIR_INT(-1, luz_versao_codigo("0.1.0x"));
    CONFERIR_INT(-1, luz_versao_codigo(""));
    CONFERIR_INT(-1, luz_versao_codigo(NULL));
}

TESTE(texto_da_versao)
{
    char t[16];
    CONFERIR(luz_versao_texto(100, t, sizeof(t)));
    CONFERIR_TEXTO("0.1.0", t);
    CONFERIR(luz_versao_texto(10203, t, sizeof(t)));
    CONFERIR_TEXTO("1.2.3", t);
    CONFERIR(!luz_versao_texto(-1, t, sizeof(t)));
    CONFERIR(!luz_versao_texto(10203, t, 4));
}

void testes_versao(void)
{
    RODAR(codigo_da_versao);
    RODAR(texto_da_versao);
}
