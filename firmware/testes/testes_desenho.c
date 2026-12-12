#include "dados.h"
#include "luz_desenho.h"
#include "teste.h"

static luz_mapa_t mapa;
static luz_quadro_t quadro;
static uint8_t px0[33 * 3], px1[33 * 3];
static luz_buffer_t saidas[2] = { { px0, 33, 0 }, { px1, 33, 0 } };
static const luz_limites_t sem_teto = { 255, 1000000, 20 };

static void preparar(const char *json_quadro)
{
    luz_mapa_ler(MAPA_TESTE, strlen(MAPA_TESTE), &mapa);
    CONFERIR_INT(LUZ_OK, luz_quadro_ler(json_quadro, strlen(json_quadro), &mapa, &quadro));
}

/* Confere que acendem exatamente os LEDs de [ini, fim] (e os de ini2..fim2), com a cor, e mais nenhum. */
static int conferir_acesos(const uint8_t *px, int leds, const int (*faixas)[2], int n_faixas, uint32_t cor)
{
    int erros = 0;
    for (int i = 0; i < leds; i++) {
        bool dentro = false;
        for (int f = 0; f < n_faixas; f++) {
            dentro |= i >= faixas[f][0] && i <= faixas[f][1];
        }
        uint32_t v = ((uint32_t)px[3 * i] << 16) | ((uint32_t)px[3 * i + 1] << 8) | px[3 * i + 2];
        if (v != (dentro ? cor : 0)) {
            erros++;
            fprintf(stderr, "    LED %d: %06X\n", i, v);
        }
    }
    return erros;
}

TESTE(moldura_acende_cima_e_baixo_exatos)
{
    preparar("{\"seq\":1,\"acesos\":[{\"n\":\"A1\",\"l\":\"F\",\"t\":\"M\",\"c\":\"FFFFFF\",\"r\":\"F\"}]}");
    luz_desenhar(&mapa, &quadro, LUZ_SINAL_APAGADO, 0, &sem_teto, saidas, 2);
    const int faixas[][2] = { { 3, 6 }, { 18, 21 } };
    CONFERIR_INT(0, conferir_acesos(px0, 33, faixas, 2, 0xFFFFFF));
    CONFERIR_INT(0, conferir_acesos(px1, 33, NULL, 0, 0));
}

TESTE(baixo_acende_so_o_de_baixo)
{
    preparar("{\"seq\":1,\"acesos\":[{\"n\":\"B2\",\"l\":\"T\",\"t\":\"B\",\"c\":\"00C853\",\"r\":\"F\"}]}");
    luz_desenhar(&mapa, &quadro, LUZ_SINAL_APAGADO, 0, &sem_teto, saidas, 2);
    const int faixas[][2] = { { 25, 28 } };
    CONFERIR_INT(0, conferir_acesos(px0, 33, NULL, 0, 0));
    CONFERIR_INT(0, conferir_acesos(px1, 33, faixas, 1, 0x00C853));
}

TESTE(fita_do_meio_vale_o_maior_canal)
{
    /* O baixo de A1 e o cima de B1 são os mesmos LEDs (18..21). */
    preparar("{\"seq\":1,\"acesos\":[{\"n\":\"A1\",\"l\":\"F\",\"t\":\"B\",\"c\":\"D50000\",\"r\":\"F\"},"
             "{\"n\":\"B1\",\"l\":\"F\",\"t\":\"M\",\"c\":\"0000FF\",\"r\":\"F\"}]}");
    luz_desenhar(&mapa, &quadro, LUZ_SINAL_APAGADO, 0, &sem_teto, saidas, 2);
    CONFERIR_INT(0xD5, px0[3 * 18]);
    CONFERIR_INT(0xFF, px0[3 * 18 + 2]);
    CONFERIR_INT(0x00, px0[3 * 25]);
    CONFERIR_INT(0xFF, px0[3 * 25 + 2]);
}

TESTE(ritmos_em_varios_instantes)
{
    preparar("{\"seq\":1,\"acesos\":[{\"n\":\"A1\",\"l\":\"F\",\"t\":\"B\",\"c\":\"FFFFFF\",\"r\":\"F\"},"
             "{\"n\":\"A2\",\"l\":\"F\",\"t\":\"B\",\"c\":\"FFFFFF\",\"r\":\"P\"},"
             "{\"n\":\"B2\",\"l\":\"F\",\"t\":\"B\",\"c\":\"FFFFFF\",\"r\":\"L\"}]}");
    struct {
        int64_t t;
        bool fixo, rapido, lento;
    } casos[] = {
        { 0, true, true, true },       { 249, true, true, true },     { 250, true, false, true },
        { 499, true, false, true },    { 500, true, true, true },     { 999, true, false, true },
        { 1000, true, true, false },   { 1250, true, false, false },  { 1999, true, false, false },
        { 2000, true, true, true },    { 123456750, true, false, true }, { -250, true, false, false },
    };
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++) {
        luz_desenhar(&mapa, &quadro, LUZ_SINAL_APAGADO, casos[i].t, &sem_teto, saidas, 2);
        CONFERIR_INT(casos[i].fixo ? 0xFF : 0, px0[3 * 20]);   /* A1 baixo 18..21 */
        CONFERIR_INT(casos[i].rapido ? 0xFF : 0, px0[3 * 15]); /* A2 baixo 14..17 */
        CONFERIR_INT(casos[i].lento ? 0xFF : 0, px0[3 * 30]);  /* B2 baixo 29..32 */
    }
    CONFERIR(luz_ritmo_aceso(LUZ_RITMO_RAPIDO, 0) == luz_ritmo_aceso(LUZ_RITMO_RAPIDO, 500 * 7));
}

TESTE(teto_de_brilho_mantem_o_tom)
{
    preparar("{\"seq\":1,\"acesos\":[{\"n\":\"A1\",\"l\":\"F\",\"t\":\"B\",\"c\":\"FF8C00\",\"r\":\"F\"},"
             "{\"n\":\"A2\",\"l\":\"F\",\"t\":\"B\",\"c\":\"102040\",\"r\":\"F\"}]}");
    luz_limites_t lim = { 160, 1000000, 20 };
    luz_desenhar(&mapa, &quadro, LUZ_SINAL_APAGADO, 0, &lim, saidas, 2);
    CONFERIR_INT(160, px0[3 * 18]);
    CONFERIR_INT(0x8C * 160 / 255, px0[3 * 18 + 1]);
    CONFERIR_INT(0, px0[3 * 18 + 2]);
    CONFERIR_INT(0x10, px0[3 * 14]); /* abaixo do teto: não muda */
    CONFERIR_INT(0x40, px0[3 * 14 + 2]);
}

TESTE(teto_de_corrente_escurece_tudo_na_mesma_proporcao)
{
    /* Tudo de A1 em moldura branca: 8 LEDs x 3 canais x 20 mA = 480 mA; teto 240 mA: metade. */
    preparar("{\"seq\":1,\"acesos\":[{\"n\":\"A1\",\"l\":\"F\",\"t\":\"M\",\"c\":\"FFFFFF\",\"r\":\"F\"},"
             "{\"n\":\"B2\",\"l\":\"T\",\"t\":\"B\",\"c\":\"FF0000\",\"r\":\"F\"}]}");
    luz_limites_t lim = { 255, 1000000, 20 };
    uint32_t antes = luz_desenhar(&mapa, &quadro, LUZ_SINAL_APAGADO, 0, &lim, saidas, 2);
    CONFERIR_INT(480 + 80, antes);
    lim.corrente_ma = 280;
    uint32_t depois = luz_desenhar(&mapa, &quadro, LUZ_SINAL_APAGADO, 0, &lim, saidas, 2);
    CONFERIR(depois <= 280);
    CONFERIR(depois >= 270);
    CONFERIR_INT(127, px0[3 * 3]);
    CONFERIR_INT(127, px0[3 * 3 + 1]);
    CONFERIR_INT(127, px1[3 * 25]); /* as duas saídas, na mesma proporção */
    CONFERIR_INT(0, px1[3 * 25 + 1]);
}

TESTE(limites_efetivos_usam_o_menor)
{
    luz_limites_t m = { 160, 8000, 20 }, f = { 200, 6000, 12 };
    luz_limites_t r = luz_limites_efetivos(&m, &f);
    CONFERIR_INT(160, r.brilho);
    CONFERIR_INT(6000, r.corrente_ma);
    CONFERIR_INT(20, r.ma_por_canal);
    luz_limites_t sem = { -1, -1, -1 };
    r = luz_limites_efetivos(&sem, &f);
    CONFERIR_INT(200, r.brilho);
    CONFERIR_INT(6000, r.corrente_ma);
    CONFERIR_INT(12, r.ma_por_canal);
    r = luz_limites_efetivos(NULL, &f);
    CONFERIR_INT(200, r.brilho);
}

TESTE(sinais_nos_tres_primeiros_leds)
{
    luz_mapa_ler(MAPA_TESTE, strlen(MAPA_TESTE), &mapa);
    /* Conectando: âmbar 1 s aceso, 1 s apagado, só nos LEDs 0..2 da saída 0. */
    luz_desenhar(NULL, NULL, LUZ_SINAL_CONECTANDO, 500, &sem_teto, saidas, 2);
    const int sinal[][2] = { { 0, 2 } };
    CONFERIR_INT(0, conferir_acesos(px0, 33, sinal, 1, 0xFF8C00));
    CONFERIR_INT(0, conferir_acesos(px1, 33, NULL, 0, 0));
    luz_desenhar(NULL, NULL, LUZ_SINAL_CONECTANDO, 1500, &sem_teto, saidas, 2);
    CONFERIR_INT(0, conferir_acesos(px0, 33, NULL, 0, 0));
    /* Atualizando: ciano fixo. */
    luz_desenhar(NULL, NULL, LUZ_SINAL_ATUALIZANDO, 1500, &sem_teto, saidas, 2);
    CONFERIR_INT(0, conferir_acesos(px0, 33, sinal, 1, 0x00FFFF));
    /* Configuração: azul que varia com o tempo. */
    uint8_t a[3], b[3];
    luz_sinal_cor(LUZ_SINAL_CONFIGURACAO, 0, a);
    luz_sinal_cor(LUZ_SINAL_CONFIGURACAO, 1500, b);
    CONFERIR(a[2] < b[2]);
    CONFERIR_INT(0, a[0] + a[1] + b[0] + b[1]);
    CONFERIR_INT(255, b[2]);
    /* Conectado: apagado. */
    luz_desenhar(&mapa, NULL, LUZ_SINAL_APAGADO, 500, &sem_teto, saidas, 2);
    CONFERIR_INT(0, conferir_acesos(px0, 33, NULL, 0, 0));
}

TESTE(sinal_nao_aparece_com_nicho_aceso)
{
    preparar("{\"seq\":1,\"acesos\":[{\"n\":\"A1\",\"l\":\"F\",\"t\":\"M\",\"c\":\"FFFFFF\",\"r\":\"F\"}]}");
    luz_desenhar(&mapa, &quadro, LUZ_SINAL_CONECTANDO, 0, &sem_teto, saidas, 2);
    CONFERIR_INT(0, px0[0]);
}

TESTE(sinal_tambem_tem_teto)
{
    luz_limites_t lim = { 100, 1000000, 20 };
    luz_desenhar(NULL, NULL, LUZ_SINAL_ATUALIZANDO, 0, &lim, saidas, 2);
    CONFERIR_INT(100, px0[1]);
    CONFERIR_INT(100, px0[2]);
}

TESTE(nicho_desconhecido_nao_acende_nada)
{
    preparar("{\"seq\":1,\"acesos\":[{\"n\":\"Z1\",\"l\":\"F\",\"t\":\"M\",\"c\":\"FFFFFF\",\"r\":\"F\"}]}");
    uint32_t ma = luz_desenhar(&mapa, &quadro, LUZ_SINAL_APAGADO, 0, &sem_teto, saidas, 2);
    CONFERIR_INT(0, ma);
    CONFERIR_INT(0, conferir_acesos(px0, 33, NULL, 0, 0));
}

TESTE(fita_cima_e_a_primeira_fita_da_saida_0)
{
    luz_mapa_ler(MAPA_TESTE, strlen(MAPA_TESTE), &mapa);
    CONFERIR_INT(11, luz_fita_cima(&mapa)); /* folga 0..2 + A1 e A2 até 10; 14..21 é fita do meio */
    luz_mapa_ler(MAPA_SO_FRENTE, strlen(MAPA_SO_FRENTE), &mapa);
    CONFERIR_INT(7, luz_fita_cima(&mapa));
    CONFERIR_INT(0, luz_fita_cima(NULL));
}

TESTE(mare_vai_e_volta_sem_se_atravessar)
{
    /* No começo, em fila na esquerda: 0, 2, 4, 6. */
    for (int i = 0; i < LUZ_MARE_BOLINHAS; i++) {
        CONFERIR_INT(i * 2000, luz_mare_posicao(i, 0, 36));
    }
    /* Na metade do ciclo, em fila na direita: 29, 31, 33, 35. */
    for (int i = 0; i < LUZ_MARE_BOLINHAS; i++) {
        CONFERIR_INT((29 + 2 * i) * 1000, luz_mare_posicao(i, LUZ_MARE_CICLO_MS / 2, 36));
    }
    /* A da direita sai primeiro: em 2% do ciclo só ela andou. */
    int64_t t = LUZ_MARE_CICLO_MS * 2 / 100;
    CONFERIR_INT(0, luz_mare_posicao(0, t, 36));
    CONFERIR_INT(4000, luz_mare_posicao(2, t, 36));
    CONFERIR(luz_mare_posicao(3, t, 36) > 6000);
    /* Nunca se atravessam, e o ciclo se repete. */
    int erros = 0;
    for (int64_t ms = 0; ms < LUZ_MARE_CICLO_MS; ms += 5) {
        for (int i = 0; i + 1 < LUZ_MARE_BOLINHAS; i++) {
            erros += luz_mare_posicao(i, ms, 36) >= luz_mare_posicao(i + 1, ms, 36);
        }
        erros += luz_mare_posicao(1, ms, 36) != luz_mare_posicao(1, ms + LUZ_MARE_CICLO_MS, 36);
    }
    CONFERIR_INT(0, erros);
}

TESTE(conectando_corre_na_fita_de_cima)
{
    uint8_t px[36 * 3], vazio[3 * 3];
    luz_buffer_t buf[2] = { { px, 36, 36 }, { vazio, 3, 0 } };
    luz_desenhar(NULL, NULL, LUZ_SINAL_CONECTANDO, 0, &sem_teto, buf, 2);
    const int bolinhas[][2] = { { 0, 0 }, { 2, 2 }, { 4, 4 }, { 6, 6 } };
    CONFERIR_INT(0, conferir_acesos(px, 36, bolinhas, 4, 0xFF8C00));
    /* Entre dois LEDs, a cor se divide entre eles. */
    luz_desenhar(NULL, NULL, LUZ_SINAL_CONECTANDO, LUZ_MARE_CICLO_MS / 4, &sem_teto, buf, 2);
    int acesos = 0;
    for (int i = 0; i < 36; i++) {
        acesos += px[3 * i] > 0;
        CONFERIR_INT(0, px[3 * i + 2]);
    }
    CONFERIR(acesos >= 4 && acesos <= 8);
    /* Fita de cima maior que a saída: fica na saída. Pequena demais: volta aos 3 LEDs. */
    buf[0].fita_cima = 500;
    luz_desenhar(NULL, NULL, LUZ_SINAL_CONECTANDO, 0, &sem_teto, buf, 2);
    CONFERIR_INT(0, conferir_acesos(px, 36, bolinhas, 4, 0xFF8C00));
    buf[0].fita_cima = 11;
    luz_desenhar(NULL, NULL, LUZ_SINAL_CONECTANDO, 500, &sem_teto, buf, 2);
    const int sinal[][2] = { { 0, 2 } };
    CONFERIR_INT(0, conferir_acesos(px, 36, sinal, 1, 0xFF8C00));
    /* Conectou: a fita de cima inteira pisca verde (rápido); sem fita de cima, os 3 LEDs. */
    buf[0].fita_cima = 36;
    luz_desenhar(NULL, NULL, LUZ_SINAL_CONECTOU, 0, &sem_teto, buf, 2);
    const int fita[][2] = { { 0, 35 } };
    CONFERIR_INT(0, conferir_acesos(px, 36, fita, 1, 0x00FF00));
    luz_desenhar(NULL, NULL, LUZ_SINAL_CONECTOU, 300, &sem_teto, buf, 2);
    CONFERIR_INT(0, conferir_acesos(px, 36, NULL, 0, 0));
    buf[0].fita_cima = 11;
    luz_desenhar(NULL, NULL, LUZ_SINAL_CONECTOU, 0, &sem_teto, buf, 2);
    CONFERIR_INT(0, conferir_acesos(px, 36, sinal, 1, 0x00FF00));
    /* Os outros sinais continuam nos 3 primeiros LEDs. */
    buf[0].fita_cima = 36;
    luz_desenhar(NULL, NULL, LUZ_SINAL_ATUALIZANDO, 0, &sem_teto, buf, 2);
    CONFERIR_INT(0, conferir_acesos(px, 36, sinal, 1, 0x00FFFF));
}

TESTE(teste_das_fitas_acende_tudo_nas_tres_cores)
{
    const int todos[][2] = { { 0, 32 } };
    const struct { int64_t ms; uint32_t cor; } casos[] = {
        { 0, 0xFF0000 },
        { LUZ_TESTE_COR_MS - 1, 0xFF0000 },
        { LUZ_TESTE_COR_MS, 0x00FF00 },
        { 2 * LUZ_TESTE_COR_MS, 0x0000FF },
        { 3 * LUZ_TESTE_COR_MS, 0xFF0000 },
    };
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++) {
        /* 66 LEDs com um canal cheio de 20 mA */
        CONFERIR_INT(66 * 20, luz_teste_desenhar(casos[i].ms, &sem_teto, saidas, 2));
        CONFERIR_INT(0, conferir_acesos(px0, 33, todos, 1, casos[i].cor));
        CONFERIR_INT(0, conferir_acesos(px1, 33, todos, 1, casos[i].cor));
    }
    /* Os tetos valem igual: o de brilho e, acima dele, o de corrente. */
    const luz_limites_t brilho = { 60, 1000000, 20 }, corrente = { 60, 100, 20 };
    luz_teste_desenhar(0, &brilho, saidas, 2);
    CONFERIR_INT(0, conferir_acesos(px0, 33, todos, 1, 60u << 16));
    CONFERIR(luz_teste_desenhar(0, &corrente, saidas, 2) <= 100);
    CONFERIR_INT(19, px0[0]); /* 100 mA / (66 * 20 mA) * 255 */
    CONFERIR_INT(19, px1[3 * 32]);
}

void testes_desenho(void)
{
    RODAR(moldura_acende_cima_e_baixo_exatos);
    RODAR(baixo_acende_so_o_de_baixo);
    RODAR(fita_do_meio_vale_o_maior_canal);
    RODAR(ritmos_em_varios_instantes);
    RODAR(teto_de_brilho_mantem_o_tom);
    RODAR(teto_de_corrente_escurece_tudo_na_mesma_proporcao);
    RODAR(limites_efetivos_usam_o_menor);
    RODAR(sinais_nos_tres_primeiros_leds);
    RODAR(sinal_nao_aparece_com_nicho_aceso);
    RODAR(sinal_tambem_tem_teto);
    RODAR(nicho_desconhecido_nao_acende_nada);
    RODAR(fita_cima_e_a_primeira_fita_da_saida_0);
    RODAR(mare_vai_e_volta_sem_se_atravessar);
    RODAR(conectando_corre_na_fita_de_cima);
    RODAR(teste_das_fitas_acende_tudo_nas_tres_cores);
}
