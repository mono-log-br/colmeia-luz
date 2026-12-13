#include "teste.h"

int teste_falhas = 0;
int teste_conferencias = 0;

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    testes_versao();
    testes_sse();
    testes_mapa();
    testes_desenho();
    testes_conexao();
    testes_atualizacao();
    testes_pareamento();
    testes_painel();
    testes_dns();
    testes_demo();
    testes_configurar();
    printf("\n%d conferências, %d falhas\n", teste_conferencias, teste_falhas);
    return teste_falhas == 0 ? 0 : 1;
}
