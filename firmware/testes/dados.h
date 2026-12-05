/* Um mapa inventado para os testes: 2 linhas (A, B) x 2 colunas, 3 fitas por lado de 11 LEDs (3 de folga na
 * ponta + 4 por nicho), em ziguezague. A fita do meio (11..21) é o baixo da linha A e o cima da linha B.
 *
 *   fita 0  (0..10, esq->dir):  folga 0..2 | A1 cima 3..6 | A2 cima 7..10
 *   fita 1 (11..21, dir->esq):  folga 11..13 | A2 baixo = B2 cima 14..17 | A1 baixo = B1 cima 18..21
 *   fita 2 (22..32, esq->dir):  folga 22..24 | B1 baixo 25..28 | B2 baixo 29..32
 *
 * Atrás, o espelho (coluna 1 de quem lê é a da direita de quem embala). */
#pragma once

#define MAPA_TESTE                                                                                     \
    "{\"dsModulo\":\"Z9 / módulo 1\","                                                                 \
    "\"saidas\":[{\"lado\":\"F\",\"leds\":33},{\"lado\":\"T\",\"leds\":33}],"                          \
    "\"nichos\":["                                                                                     \
    "{\"c\":\"A1\",\"F\":{\"c\":[3,6],\"b\":[21,18]},\"T\":{\"c\":[7,10],\"b\":[14,17]}},"             \
    "{\"c\":\"A2\",\"F\":{\"c\":[7,10],\"b\":[14,17]},\"T\":{\"c\":[3,6],\"b\":[18,21]}},"             \
    "{\"c\":\"B1\",\"F\":{\"c\":[18,21],\"b\":[25,28]},\"T\":{\"c\":[14,17],\"b\":[29,32]}},"          \
    "{\"c\":\"B2\",\"F\":{\"c\":[14,17],\"b\":[29,32]},\"T\":{\"c\":[18,21],\"b\":[25,28]}}"           \
    "],"                                                                                               \
    "\"limites\":{\"brilho\":255,\"correnteMa\":100000,\"maPorCanal\":20},"                            \
    "\"versao\":{\"atual\":102,\"minima\":100,\"url\":\"/colmeia-luz.bin\","                           \
    "\"sha256\":\"00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\"}}"

/* Só a frente: a colmeia encostada na parede. */
#define MAPA_SO_FRENTE                                                                                 \
    "{\"dsModulo\":\"Z9 / módulo 2\",\"saidas\":[{\"lado\":\"F\",\"leds\":33}],"                       \
    "\"nichos\":[{\"c\":\"A1\",\"F\":{\"c\":[3,6],\"b\":[18,21]}}],"                                   \
    "\"limites\":{\"brilho\":160,\"correnteMa\":8000,\"maPorCanal\":20},\"versao\":null}"
