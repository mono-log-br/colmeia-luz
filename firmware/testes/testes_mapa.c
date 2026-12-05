#include "dados.h"
#include "luz_mapa.h"
#include "teste.h"

static luz_mapa_t mapa;
static luz_quadro_t quadro;

static int ler_quadro(const char *json)
{
    return luz_quadro_ler(json, strlen(json), &mapa, &quadro);
}

TESTE(mapa_lido)
{
    CONFERIR_INT(LUZ_OK, luz_mapa_ler(MAPA_TESTE, strlen(MAPA_TESTE), &mapa));
    CONFERIR_TEXTO("Z9 / módulo 1", mapa.modulo);
    CONFERIR_INT(2, mapa.n_saidas);
    CONFERIR_INT('F', mapa.saidas[0].lado);
    CONFERIR_INT('T', mapa.saidas[1].lado);
    CONFERIR_INT(33, mapa.saidas[1].leds);
    CONFERIR_INT(4, mapa.n_nichos);
    int a1 = luz_mapa_nicho(&mapa, "A1");
    CONFERIR_INT(0, a1);
    CONFERIR_INT(0, luz_mapa_nicho(&mapa, "a1"));
    CONFERIR_INT(-1, luz_mapa_nicho(&mapa, "C1"));
    /* O trecho invertido no mapa ([21,18]) vira [18,21]. */
    CONFERIR_INT(18, mapa.nichos[a1].saida[0].baixo.primeiro);
    CONFERIR_INT(21, mapa.nichos[a1].saida[0].baixo.ultimo);
    CONFERIR_INT(7, mapa.nichos[a1].saida[1].cima.primeiro);
    CONFERIR_INT(255, mapa.limites.brilho);
    CONFERIR_INT(100000, mapa.limites.corrente_ma);
    CONFERIR(mapa.versao.presente);
    CONFERIR_INT(102, mapa.versao.atual);
    CONFERIR_INT(100, mapa.versao.minima);
    CONFERIR_TEXTO("/colmeia-luz.bin", mapa.versao.url);
    CONFERIR_INT(0, mapa.trechos_ignorados);
}

TESTE(mapa_so_frente_e_versao_nula)
{
    CONFERIR_INT(LUZ_OK, luz_mapa_ler(MAPA_SO_FRENTE, strlen(MAPA_SO_FRENTE), &mapa));
    CONFERIR_INT(1, mapa.n_saidas);
    CONFERIR_INT(-1, luz_mapa_saida_do_lado(&mapa, 'T'));
    CONFERIR(!mapa.versao.presente);
    CONFERIR_INT(160, mapa.limites.brilho);
}

TESTE(mapa_invalido)
{
    CONFERIR_INT(LUZ_ERRO_JSON, luz_mapa_ler("nada", 4, &mapa));
    CONFERIR_INT(LUZ_ERRO_JSON, luz_mapa_ler("[1]", 3, &mapa));
    const char *sem_nichos = "{\"saidas\":[{\"lado\":\"F\",\"leds\":10}]}";
    CONFERIR_INT(LUZ_ERRO_CAMPO, luz_mapa_ler(sem_nichos, strlen(sem_nichos), &mapa));
    const char *tres_saidas = "{\"saidas\":[{\"lado\":\"F\",\"leds\":1},{\"lado\":\"T\",\"leds\":1},"
                              "{\"lado\":\"X\",\"leds\":1}],\"nichos\":[]}";
    CONFERIR_INT(LUZ_ERRO_TAMANHO, luz_mapa_ler(tres_saidas, strlen(tres_saidas), &mapa));
    CONFERIR_INT(0, mapa.n_saidas); /* nada pela metade */
}

TESTE(mapa_trecho_fora_da_saida_e_ignorado)
{
    const char *json = "{\"saidas\":[{\"lado\":\"F\",\"leds\":10}],\"nichos\":["
                       "{\"c\":\"A1\",\"F\":{\"c\":[0,4],\"b\":[8,12]},\"T\":{\"c\":[0,1],\"b\":[2,3]}}]}";
    CONFERIR_INT(LUZ_OK, luz_mapa_ler(json, strlen(json), &mapa));
    CONFERIR(mapa.nichos[0].saida[0].cima.presente);
    CONFERIR(!mapa.nichos[0].saida[0].baixo.presente);
    CONFERIR_INT(2, mapa.trechos_ignorados); /* o b fora e o lado T que não há */
    CONFERIR_INT(-1, mapa.limites.brilho);
}

TESTE(quadro_lido_e_desconhecidos_ignorados)
{
    luz_mapa_ler(MAPA_SO_FRENTE, strlen(MAPA_SO_FRENTE), &mapa);
    CONFERIR_INT(LUZ_OK, ler_quadro("{\"seq\":41,\"acesos\":["
                                    "{\"n\":\"A1\",\"l\":\"F\",\"t\":\"M\",\"c\":\"FF8C00\",\"r\":\"P\"},"
                                    "{\"n\":\"Q7\",\"l\":\"F\",\"t\":\"M\",\"c\":\"FFFFFF\",\"r\":\"F\"},"
                                    "{\"n\":\"A1\",\"l\":\"T\",\"t\":\"B\",\"c\":\"00C853\",\"r\":\"P\"},"
                                    "{\"n\":\"A1\",\"l\":\"F\",\"t\":\"X\",\"c\":\"FFFFFF\",\"r\":\"F\"},"
                                    "{\"n\":\"A1\",\"l\":\"F\",\"t\":\"B\",\"c\":\"zz0000\",\"r\":\"F\"},"
                                    "{\"n\":\"A1\",\"l\":\"F\",\"t\":\"B\",\"c\":\"D50000\",\"r\":\"Q\"}]}"));
    CONFERIR_INT(41, quadro.seq);
    CONFERIR_INT(1, quadro.n_acesos);
    CONFERIR_INT(5, quadro.ignorados);
    CONFERIR(quadro.acesos[0].moldura);
    CONFERIR_INT(0xFF, quadro.acesos[0].r);
    CONFERIR_INT(0x8C, quadro.acesos[0].g);
    CONFERIR_INT(0x00, quadro.acesos[0].b);
    CONFERIR_INT(LUZ_RITMO_RAPIDO, quadro.acesos[0].ritmo);
}

TESTE(quadro_substitui_o_anterior)
{
    luz_mapa_ler(MAPA_TESTE, strlen(MAPA_TESTE), &mapa);
    ler_quadro("{\"seq\":1,\"acesos\":[{\"n\":\"A1\",\"l\":\"F\",\"t\":\"M\",\"c\":\"FFFFFF\",\"r\":\"F\"},"
               "{\"n\":\"B2\",\"l\":\"T\",\"t\":\"B\",\"c\":\"00C853\",\"r\":\"P\"}]}");
    CONFERIR_INT(2, quadro.n_acesos);
    CONFERIR_INT(1, quadro.acesos[1].saida);
    ler_quadro("{\"seq\":2,\"acesos\":[{\"n\":\"A2\",\"l\":\"F\",\"t\":\"B\",\"c\":\"102040\",\"r\":\"F\"}]}");
    CONFERIR_INT(2, quadro.seq);
    CONFERIR_INT(1, quadro.n_acesos);
    CONFERIR_INT(1, quadro.acesos[0].nicho);
    ler_quadro("{\"seq\":3,\"acesos\":[]}");
    CONFERIR_INT(0, quadro.n_acesos);
    CONFERIR_INT(LUZ_ERRO_CAMPO, ler_quadro("{\"seq\":4}"));
    CONFERIR_INT(0, quadro.n_acesos); /* quadro inválido não deixa nada aceso */
}

void testes_mapa(void)
{
    RODAR(mapa_lido);
    RODAR(mapa_so_frente_e_versao_nula);
    RODAR(mapa_invalido);
    RODAR(mapa_trecho_fora_da_saida_e_ignorado);
    RODAR(quadro_lido_e_desconhecidos_ignorados);
    RODAR(quadro_substitui_o_anterior);
}
