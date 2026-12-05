#include "luz_painel.h"
#include "teste.h"

TESTE(qualidade_do_sinal)
{
    CONFERIR_INT(LUZ_SINAL_OTIMO, luz_painel_qualidade(-40));
    CONFERIR_INT(LUZ_SINAL_OTIMO, luz_painel_qualidade(-55));
    CONFERIR_INT(LUZ_SINAL_BOM, luz_painel_qualidade(-56));
    CONFERIR_INT(LUZ_SINAL_BOM, luz_painel_qualidade(-67));
    CONFERIR_INT(LUZ_SINAL_REGULAR, luz_painel_qualidade(-68));
    CONFERIR_INT(LUZ_SINAL_REGULAR, luz_painel_qualidade(-75));
    CONFERIR_INT(LUZ_SINAL_FRACO, luz_painel_qualidade(-76));
    CONFERIR_INT(LUZ_SINAL_FRACO, luz_painel_qualidade(-100));
}

TESTE(texto_do_sinal)
{
    char t[40];
    luz_painel_sinal(-62, t, sizeof(t));
    CONFERIR_TEXTO("-62 dBm (bom)", t);
    luz_painel_sinal(-50, t, sizeof(t));
    CONFERIR_TEXTO("-50 dBm (ótimo)", t);
    luz_painel_sinal(-80, t, sizeof(t));
    CONFERIR_TEXTO("-80 dBm (fraco)", t);
    luz_painel_sinal(-100, t, sizeof(t));
    CONFERIR_TEXTO("-100 dBm (fraco)", t);
    CONFERIR(strlen(t) <= 18); /* o pior caso cabe na linha da tela */
    luz_painel_sinal(-62, t, 5); /* corta sem passar do tamanho */
    CONFERIR_TEXTO("-62 ", t);
}

TESTE(ha_quanto_tempo)
{
    char t[16];
    luz_painel_ha(-5, t, sizeof(t));
    CONFERIR_TEXTO("agora", t);
    luz_painel_ha(1999, t, sizeof(t));
    CONFERIR_TEXTO("agora", t);
    luz_painel_ha(2000, t, sizeof(t));
    CONFERIR_TEXTO("há 2 s", t);
    luz_painel_ha(59999, t, sizeof(t));
    CONFERIR_TEXTO("há 59 s", t);
    luz_painel_ha(60000, t, sizeof(t));
    CONFERIR_TEXTO("há 1 min", t);
    luz_painel_ha(3599999, t, sizeof(t));
    CONFERIR_TEXTO("há 59 min", t);
    luz_painel_ha(7200000, t, sizeof(t));
    CONFERIR_TEXTO("há 2 h", t);
}

/* Quebra e devolve a linha (até \n) e o resto, para conferir os dois. */
static const char *quebrar(const char *texto, int max, char *linha)
{
    const char *resto;
    size_t n = luz_painel_quebrar(texto, max, &resto);
    memcpy(linha, texto, n);
    linha[n] = 0;
    return resto;
}

TESTE(quebra_de_linha)
{
    char l[64];
    const char *r;
    r = quebrar("Senha: abcdefgh", 18, l); /* cabe inteiro */
    CONFERIR_TEXTO("Senha: abcdefgh", l);
    CONFERIR_TEXTO("", r);
    r = quebrar("Conecte no Wi-Fi: mono-colmeia-a1b2", 28, l); /* quebra no espaço */
    CONFERIR_TEXTO("Conecte no Wi-Fi:", l);
    CONFERIR_TEXTO("mono-colmeia-a1b2", r);
    r = quebrar("Conecte no Wi-Fi: mono", 17, l); /* a palavra termina bem na borda */
    CONFERIR_TEXTO("Conecte no Wi-Fi:", l);
    CONFERIR_TEXTO("mono", r);
    r = quebrar("mono-colmeia-a1b2", 10, l); /* palavra maior que a linha: corta no meio */
    CONFERIR_TEXTO("mono-colme", l);
    CONFERIR_TEXTO("ia-a1b2", r);
    r = quebrar("Não desligue agora", 12, l); /* conta letras, não bytes */
    CONFERIR_TEXTO("Não desligue", l);
    CONFERIR_TEXTO("agora", r);
    r = quebrar("", 10, l);
    CONFERIR_TEXTO("", l);
    CONFERIR_TEXTO("", r);
    r = quebrar("abc", 0, l); /* nunca fica parado */
    CONFERIR_TEXTO("a", l);
    CONFERIR_TEXTO("bc", r);
}

void testes_painel(void)
{
    RODAR(quebra_de_linha);
    RODAR(qualidade_do_sinal);
    RODAR(texto_do_sinal);
    RODAR(ha_quanto_tempo);
}
