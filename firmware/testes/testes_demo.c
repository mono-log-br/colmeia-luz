#include "dados.h"
#include "luz_demo.h"
#include "teste.h"

static luz_mapa_t mapa;
static luz_quadro_t quadro;

/* Uma grade só com a frente, de "linhas" x "colunas" nichos, a partir de "primeira" linha e coluna (para o módulo
 * que não começa em A1). Os trechos não importam para a demo. */
static void grade(int linhas, int colunas, char primeira, int coluna_inicial)
{
    memset(&mapa, 0, sizeof(mapa));
    mapa.n_saidas = 1;
    mapa.saidas[0].lado = 'F';
    mapa.saidas[0].leds = 144;
    for (int l = 0; l < linhas; l++) {
        for (int c = 0; c < colunas; c++) {
            luz_nicho_t *n = &mapa.nichos[mapa.n_nichos++];
            snprintf(n->codigo, sizeof(n->codigo), "%c%u", primeira + l, (unsigned)(coluna_inicial + c) % 100u);
            n->saida[0].presente = true;
        }
    }
}

static const char *aceso(int i)
{
    return mapa.nichos[quadro.acesos[i].nicho].codigo;
}

static unsigned cor(int i)
{
    const luz_aceso_t *a = &quadro.acesos[i];
    return ((unsigned)a->r << 16) | ((unsigned)a->g << 8) | a->b;
}

TESTE(codigo_vira_linha_e_coluna)
{
    int l = -1, c = -1;
    CONFERIR(luz_demo_posicao_do_codigo("A1", &l, &c));
    CONFERIR_INT(0, l);
    CONFERIR_INT(0, c);
    CONFERIR(luz_demo_posicao_do_codigo("B12", &l, &c));
    CONFERIR_INT(1, l);
    CONFERIR_INT(11, c);
    CONFERIR(luz_demo_posicao_do_codigo("aa3", &l, &c));
    CONFERIR_INT(26, l);
    CONFERIR_INT(2, c);
    CONFERIR(!luz_demo_posicao_do_codigo("1A", &l, &c));
    CONFERIR(!luz_demo_posicao_do_codigo("A", &l, &c));
    CONFERIR(!luz_demo_posicao_do_codigo("A0", &l, &c));
    CONFERIR(!luz_demo_posicao_do_codigo("A1x", &l, &c));
    CONFERIR(!luz_demo_posicao_do_codigo(NULL, &l, &c));
}

TESTE(quica_entre_as_pontas)
{
    /* 4 colunas, começando na 1: 1 2 3 2 1 0 1 ... */
    const int x[] = { 1, 2, 3, 2, 1, 0, 1, 2 };
    for (int n = 0; n < 8; n++) {
        CONFERIR_INT(x[n], luz_demo_quique(n, 1, 4));
    }
    /* 3 linhas, começando na 0: 0 1 2 1 0 1 2 */
    const int y[] = { 0, 1, 2, 1, 0, 1, 2 };
    for (int n = 0; n < 7; n++) {
        CONFERIR_INT(y[n], luz_demo_quique(n, 0, 3));
    }
    CONFERIR_INT(0, luz_demo_quique(5, 0, 1));
    /* Batidas: x bate no 3 (passo 2) e no 0 (passo 5); y no 2 (passo 2) e no 0 (passo 4). */
    CONFERIR_INT(0, luz_demo_batidas(1, 1, 4));
    CONFERIR_INT(1, luz_demo_batidas(2, 1, 4));
    CONFERIR_INT(1, luz_demo_batidas(4, 1, 4));
    CONFERIR_INT(2, luz_demo_batidas(5, 1, 4));
    CONFERIR_INT(1, luz_demo_batidas(3, 0, 3));
    CONFERIR_INT(2, luz_demo_batidas(4, 0, 3));
    CONFERIR_INT(0, luz_demo_batidas(9, 0, 1));
}

TESTE(demo_anda_troca_de_cor_e_festeja_o_canto)
{
    grade(3, 4, 'A', 1);
    CONFERIR_INT(1, luz_demo_quadro(&mapa, 0, &quadro));
    CONFERIR_TEXTO("A2", aceso(0));
    CONFERIR_INT(0xFF0000, cor(0));
    CONFERIR(quadro.acesos[0].moldura);
    CONFERIR_INT(LUZ_RITMO_FIXO, quadro.acesos[0].ritmo);

    CONFERIR_INT(1, luz_demo_quadro(&mapa, LUZ_DEMO_PASSO_MS + 10, &quadro));
    CONFERIR_TEXTO("B3", aceso(0));
    CONFERIR_INT(0xFF0000, cor(0));

    /* Passo 2: chega em C4, o canto de baixo à direita, batendo nas duas bordas: acende tudo, duas cores adiante. */
    CONFERIR_INT(12, luz_demo_quadro(&mapa, 2 * LUZ_DEMO_PASSO_MS, &quadro));
    CONFERIR_INT(0x00FF00, cor(0));
    CONFERIR_INT(0x00FF00, cor(11));

    CONFERIR_INT(1, luz_demo_quadro(&mapa, 3 * LUZ_DEMO_PASSO_MS, &quadro));
    CONFERIR_TEXTO("B3", aceso(0));
    CONFERIR_INT(0x00FF00, cor(0));

    /* Passo 4: bate em cima (A2): a cor seguinte. */
    CONFERIR_INT(1, luz_demo_quadro(&mapa, 4 * LUZ_DEMO_PASSO_MS, &quadro));
    CONFERIR_TEXTO("A2", aceso(0));
    CONFERIR_INT(0x00FFFF, cor(0));
}

TESTE(demo_usa_a_grade_do_modulo_e_os_dois_lados)
{
    /* Módulo que começa em C7: a demo começa em C8. */
    grade(3, 4, 'C', 7);
    CONFERIR_INT(1, luz_demo_quadro(&mapa, 0, &quadro));
    CONFERIR_TEXTO("C8", aceso(0));

    /* Frente e trás: o mesmo nicho nos dois lados. */
    luz_mapa_ler(MAPA_TESTE, strlen(MAPA_TESTE), &mapa);
    CONFERIR_INT(2, luz_demo_quadro(&mapa, 0, &quadro));
    CONFERIR_TEXTO("A1", aceso(0));
    CONFERIR_TEXTO("A1", aceso(1));
    CONFERIR_INT(0, quadro.acesos[0].saida);
    CONFERIR_INT(1, quadro.acesos[1].saida);

    CONFERIR_INT(0, luz_demo_quadro(NULL, 0, &quadro));
}

void testes_demo(void)
{
    RODAR(codigo_vira_linha_e_coluna);
    RODAR(quica_entre_as_pontas);
    RODAR(demo_anda_troca_de_cor_e_festeja_o_canto);
    RODAR(demo_usa_a_grade_do_modulo_e_os_dois_lados);
}
