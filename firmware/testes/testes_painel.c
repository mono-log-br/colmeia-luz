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
    CONFERIR_TEXTO("Sinal: bom (-62 dBm)", t);
    luz_painel_sinal(-50, t, sizeof(t));
    CONFERIR_TEXTO("Sinal: ótimo (-50 dBm)", t);
    luz_painel_sinal(-80, t, sizeof(t));
    CONFERIR_TEXTO("Sinal: fraco (-80 dBm)", t);
    luz_painel_sinal(-62, t, 8); /* corta sem passar do tamanho */
    CONFERIR_TEXTO("Sinal: ", t);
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

void testes_painel(void)
{
    RODAR(qualidade_do_sinal);
    RODAR(texto_do_sinal);
    RODAR(ha_quanto_tempo);
}
