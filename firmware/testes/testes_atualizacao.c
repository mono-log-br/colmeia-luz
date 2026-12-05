#include "luz_atualizacao.h"
#include "teste.h"

static luz_versao_publicada_t publicada(int atual, int minima)
{
    luz_versao_publicada_t v = { .presente = true, .atual = atual, .minima = minima };
    strcpy(v.url, "/colmeia-luz.bin");
    return v;
}

TESTE(regra_de_quando_atualizar)
{
    luz_versao_publicada_t v = publicada(103, 102);
    CONFERIR_INT(LUZ_ATZ_JA, luz_atz_regra(100, &v));
    CONFERIR_INT(LUZ_ATZ_QUANDO_VAZIO, luz_atz_regra(102, &v));
    CONFERIR_INT(LUZ_ATZ_NADA, luz_atz_regra(103, &v));
    CONFERIR_INT(LUZ_ATZ_NADA, luz_atz_regra(104, &v)); /* mais nova que a publicada: fica */
    v.presente = false;
    CONFERIR_INT(LUZ_ATZ_NADA, luz_atz_regra(100, &v));
    CONFERIR_INT(LUZ_ATZ_NADA, luz_atz_regra(100, NULL));
    v = publicada(103, 102);
    v.url[0] = '\0';
    CONFERIR_INT(LUZ_ATZ_NADA, luz_atz_regra(100, &v));
}

TESTE(comecar_so_com_o_quadro_vazio)
{
    CONFERIR(luz_atz_comecar(LUZ_ATZ_JA, false, 0));
    CONFERIR(luz_atz_comecar(LUZ_ATZ_JA, true, 2));
    CONFERIR(!luz_atz_comecar(LUZ_ATZ_QUANDO_VAZIO, false, 0)); /* ainda sem quadro: não sabe se está vazio */
    CONFERIR(!luz_atz_comecar(LUZ_ATZ_QUANDO_VAZIO, true, 2));
    CONFERIR(luz_atz_comecar(LUZ_ATZ_QUANDO_VAZIO, true, 0));
    CONFERIR(!luz_atz_comecar(LUZ_ATZ_NADA, true, 0));
}

TESTE(juntar_url)
{
    char u[128];
    CONFERIR(luz_url_juntar("https://app.exemplo.test", "/colmeia-luz.bin", u, sizeof(u)));
    CONFERIR_TEXTO("https://app.exemplo.test/colmeia-luz.bin", u);
    CONFERIR(luz_url_juntar("https://app.exemplo.test/", "/colmeia-luz.bin", u, sizeof(u)));
    CONFERIR_TEXTO("https://app.exemplo.test/colmeia-luz.bin", u);
    CONFERIR(luz_url_juntar("http://192.168.0.10:5000/base", "/x.bin", u, sizeof(u)));
    CONFERIR_TEXTO("http://192.168.0.10:5000/base/x.bin", u);
    CONFERIR(luz_url_juntar("http://192.168.0.10:5000/base/", "x.bin", u, sizeof(u)));
    CONFERIR_TEXTO("http://192.168.0.10:5000/base/x.bin", u);
    CONFERIR(luz_url_juntar("https://a.test", "https://cdn.test/f.bin", u, sizeof(u)));
    CONFERIR_TEXTO("https://cdn.test/f.bin", u);
    CONFERIR(!luz_url_juntar("https://app.exemplo.test", "/colmeia-luz.bin", u, 10));
}

TESTE(confere_sha256)
{
    uint8_t sha[32];
    for (int i = 0; i < 32; i++) {
        sha[i] = (uint8_t)(i * 17);
    }
    const char *certo = "00112233445566778899aabbccddeeff102132435465768798a9bacbdcedfe0f";
    CONFERIR(luz_sha256_confere(sha, certo));
    CONFERIR(luz_sha256_confere(sha, "00112233445566778899AABBCCDDEEFF102132435465768798A9BACBDCEDFE0F"));
    CONFERIR(!luz_sha256_confere(sha, "10112233445566778899aabbccddeeff102132435465768798a9bacbdcedfe0f"));
    CONFERIR(!luz_sha256_confere(sha, "0011"));
    CONFERIR(!luz_sha256_confere(sha, NULL));
}

void testes_atualizacao(void)
{
    RODAR(regra_de_quando_atualizar);
    RODAR(comecar_so_com_o_quadro_vazio);
    RODAR(juntar_url);
    RODAR(confere_sha256);
}
