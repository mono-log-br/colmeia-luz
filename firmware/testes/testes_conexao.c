#include "luz_conexao.h"
#include "teste.h"

TESTE(espera_exponencial_ate_30s)
{
    luz_conexao_t cx;
    luz_cx_iniciar(&cx);
    uint32_t esperadas[] = { 1000, 2000, 4000, 8000, 16000, 30000, 30000, 30000 };
    for (size_t i = 0; i < sizeof(esperadas) / sizeof(esperadas[0]); i++) {
        CONFERIR_INT(esperadas[i], luz_cx_espera(&cx, 0));
    }
}

TESTE(sorteio_ate_20_por_cento)
{
    luz_conexao_t cx;
    luz_cx_iniciar(&cx);
    CONFERIR_INT(1200, luz_cx_espera(&cx, 200));
    luz_cx_iniciar(&cx);
    CONFERIR_INT(1100, luz_cx_espera(&cx, 100));
    for (uint32_t s = 0; s < 5000; s += 7) {
        luz_cx_iniciar(&cx);
        cx.tentativas = 9;
        uint32_t e = luz_cx_espera(&cx, s * 2654435761u);
        CONFERIR(e >= 30000 && e <= 36000);
    }
}

TESTE(retry_do_fluxo_e_a_base)
{
    luz_conexao_t cx;
    luz_cx_iniciar(&cx);
    luz_cx_retry(&cx, 5000);
    CONFERIR_INT(5000, luz_cx_espera(&cx, 0));
    CONFERIR_INT(10000, luz_cx_espera(&cx, 0));
    CONFERIR_INT(20000, luz_cx_espera(&cx, 0));
    CONFERIR_INT(30000, luz_cx_espera(&cx, 0));
    luz_cx_retry(&cx, 45000); /* retry maior que 30 s: respeitado */
    CONFERIR_INT(45000, luz_cx_espera(&cx, 0));
}

TESTE(respostas_401_404_e_outras)
{
    luz_conexao_t cx;
    uint32_t espera;
    luz_cx_iniciar(&cx);
    CONFERIR_INT(LUZ_CX_APAGAR_TOKEN, luz_cx_resposta(&cx, 401, 0, 0, &espera));
    CONFERIR_INT(LUZ_CX_CONFIGURACAO, cx.estado);
    CONFERIR_INT(LUZ_SINAL_CONFIGURACAO, luz_cx_sinal(&cx, 0));

    luz_cx_iniciar(&cx);
    CONFERIR_INT(LUZ_CX_ESPERAR, luz_cx_resposta(&cx, 404, 0, 0, &espera));
    CONFERIR_INT(60000, espera);
    CONFERIR_INT(LUZ_CX_ESPERAR, luz_cx_resposta(&cx, 503, 0, 0, &espera));
    CONFERIR_INT(1000, espera);
    CONFERIR_INT(LUZ_CX_ESPERAR, luz_cx_resposta(&cx, -1, 0, 0, &espera)); /* sem resposta */
    CONFERIR_INT(2000, espera);
    CONFERIR_INT(LUZ_SINAL_CONECTANDO, luz_cx_sinal(&cx, 0));
}

TESTE(conecta_e_so_acende_depois_do_mapa)
{
    luz_conexao_t cx;
    uint32_t espera;
    luz_cx_iniciar(&cx);
    CONFERIR(!luz_cx_pode_acender(&cx, 0));
    CONFERIR_INT(LUZ_CX_SEGUIR, luz_cx_resposta(&cx, 200, 1000, 0, &espera));
    CONFERIR(!luz_cx_pode_acender(&cx, 0));
    CONFERIR_INT(LUZ_SINAL_CONECTANDO, luz_cx_sinal(&cx, 0));
    luz_cx_evento(&cx, 1100); /* um batimento antes do mapa: conectado, mas sem mapa */
    CONFERIR_INT(LUZ_CX_CONECTADO, cx.estado);
    CONFERIR(!luz_cx_pode_acender(&cx, 0));
    luz_cx_evento(&cx, 1200);
    luz_cx_mapa(&cx, 1200);
    CONFERIR(luz_cx_pode_acender(&cx, 0));
    /* Conectou: a fita de cima pisca verde por 1 s, e depois apaga. */
    CONFERIR_INT(LUZ_SINAL_CONECTOU, luz_cx_sinal(&cx, 1200));
    CONFERIR_INT(LUZ_SINAL_CONECTOU, luz_cx_sinal(&cx, 2199));
    CONFERIR_INT(LUZ_SINAL_APAGADO, luz_cx_sinal(&cx, 2200));
}

TESTE(setenta_segundos_sem_evento_apaga)
{
    luz_conexao_t cx;
    uint32_t espera;
    luz_cx_iniciar(&cx);
    luz_cx_resposta(&cx, 200, 0, 0, &espera);
    luz_cx_evento(&cx, 10);
    luz_cx_mapa(&cx, 10);
    CONFERIR(!luz_cx_vencido(&cx, 10 + 69999));
    luz_cx_evento(&cx, 25000); /* batimento: conta como notícia */
    CONFERIR(!luz_cx_vencido(&cx, 70010));
    CONFERIR(!luz_cx_vencido(&cx, 25000 + 69999));
    CONFERIR(luz_cx_vencido(&cx, 25000 + 70000));
    /* Quem chama derruba a conexão: nada acende, o sinal é o de sem conexão, e tenta de novo. */
    /* Sem carência: os 70 s já passaram. */
    espera = luz_cx_queda(&cx, 95000, 0);
    CONFERIR_INT(1000, espera);
    CONFERIR_INT(LUZ_CX_SEM_NOTICIA, cx.estado);
    CONFERIR(!luz_cx_em_carencia(&cx, 95000));
    CONFERIR(!luz_cx_pode_acender(&cx, 95000));
    CONFERIR_INT(LUZ_SINAL_CONECTANDO, luz_cx_sinal(&cx, 95000));
    CONFERIR(!luz_cx_vencido(&cx, 500000)); /* fechado: o cão de guarda não conta */
}

TESTE(sem_evento_desde_a_resposta_tambem_vence)
{
    luz_conexao_t cx;
    uint32_t espera;
    luz_cx_iniciar(&cx);
    luz_cx_resposta(&cx, 200, 5000, 0, &espera);
    CONFERIR(!luz_cx_vencido(&cx, 74999));
    CONFERIR(luz_cx_vencido(&cx, 75000));
}

TESTE(evento_zera_as_tentativas)
{
    luz_conexao_t cx;
    uint32_t espera;
    luz_cx_iniciar(&cx);
    luz_cx_queda(&cx, 0, 0);
    luz_cx_queda(&cx, 0, 0);
    CONFERIR_INT(4000, luz_cx_queda(&cx, 0, 0));
    luz_cx_resposta(&cx, 200, 0, 0, &espera);
    luz_cx_evento(&cx, 1);
    CONFERIR_INT(1000, luz_cx_queda(&cx, 0, 0)); /* o fim normal do fluxo volta em 1 s */
}

TESTE(atualizando_mantem_o_sinal)
{
    luz_conexao_t cx;
    luz_cx_iniciar(&cx);
    luz_cx_atualizando(&cx);
    luz_cx_evento(&cx, 1);
    CONFERIR_INT(LUZ_SINAL_ATUALIZANDO, luz_cx_sinal(&cx, 0));
    CONFERIR(!luz_cx_pode_acender(&cx, 0));
    CONFERIR_TEXTO("atualizando", luz_cx_nome(cx.estado));
}

/* O fim planejado do fluxo (a API o encerra a cada poucos minutos): o último quadro fica até 10 s enquanto
 * reconecta, sem o sinal âmbar, e o mapa da conexão nova acaba com a carência. */
TESTE(carencia_segura_o_quadro_na_reconexao)
{
    luz_conexao_t cx;
    uint32_t espera;
    luz_cx_iniciar(&cx);
    luz_cx_resposta(&cx, 200, 0, 0, &espera);
    luz_cx_evento(&cx, 100);
    luz_cx_mapa(&cx, 100);
    luz_cx_evento(&cx, 20000);

    luz_cx_queda(&cx, 30000, 0);
    CONFERIR(luz_cx_em_carencia(&cx, 30000));
    CONFERIR(luz_cx_pode_acender(&cx, 39999));
    CONFERIR_INT(LUZ_SINAL_APAGADO, luz_cx_sinal(&cx, 39999));
    CONFERIR(!luz_cx_pode_acender(&cx, 40000));
    CONFERIR_INT(LUZ_SINAL_CONECTANDO, luz_cx_sinal(&cx, 40000));

    /* Reconectou dentro da carência: segue acendendo o guardado até o mapa novo. */
    luz_cx_resposta(&cx, 200, 31000, 0, &espera);
    CONFERIR(luz_cx_pode_acender(&cx, 31000));
    luz_cx_evento(&cx, 31010);
    luz_cx_mapa(&cx, 31010);
    CONFERIR(!luz_cx_em_carencia(&cx, 31010));
    CONFERIR(luz_cx_pode_acender(&cx, 31010));
    CONFERIR_INT(LUZ_SINAL_APAGADO, luz_cx_sinal(&cx, 31010)); /* reconexão na carência: não pisca */
}

/* A carência nunca passa dos 70 s desde o último evento, e não abre sem mapa nem depois do 401. */
TESTE(carencia_tem_limites)
{
    luz_conexao_t cx;
    uint32_t espera;
    luz_cx_iniciar(&cx);
    luz_cx_resposta(&cx, 200, 0, 0, &espera);
    luz_cx_evento(&cx, 0);
    luz_cx_mapa(&cx, 0);
    luz_cx_queda(&cx, 65000, 0);
    CONFERIR(luz_cx_pode_acender(&cx, 69999));
    CONFERIR(!luz_cx_pode_acender(&cx, 70000));

    /* Queda seguida de outra falha dentro da carência: o prazo não se renova. */
    luz_cx_resposta(&cx, 503, 66000, 0, &espera);
    luz_cx_queda(&cx, 66000, 0);
    CONFERIR(!luz_cx_pode_acender(&cx, 70000));

    luz_cx_iniciar(&cx);
    luz_cx_resposta(&cx, 200, 0, 0, &espera);
    luz_cx_evento(&cx, 10); /* conectado, mas sem mapa */
    luz_cx_queda(&cx, 1000, 0);
    CONFERIR(!luz_cx_em_carencia(&cx, 1000));

    luz_cx_iniciar(&cx);
    luz_cx_resposta(&cx, 200, 0, 0, &espera);
    luz_cx_evento(&cx, 10);
    luz_cx_mapa(&cx, 10);
    luz_cx_queda(&cx, 1000, 0);
    CONFERIR_INT(LUZ_CX_APAGAR_TOKEN, luz_cx_resposta(&cx, 401, 1500, 0, &espera));
    CONFERIR(!luz_cx_pode_acender(&cx, 1500));
}

void testes_conexao(void)
{
    RODAR(carencia_segura_o_quadro_na_reconexao);
    RODAR(carencia_tem_limites);
    RODAR(espera_exponencial_ate_30s);
    RODAR(sorteio_ate_20_por_cento);
    RODAR(retry_do_fluxo_e_a_base);
    RODAR(respostas_401_404_e_outras);
    RODAR(conecta_e_so_acende_depois_do_mapa);
    RODAR(setenta_segundos_sem_evento_apaga);
    RODAR(sem_evento_desde_a_resposta_tambem_vence);
    RODAR(evento_zera_as_tentativas);
    RODAR(atualizando_mantem_o_sinal);
}
