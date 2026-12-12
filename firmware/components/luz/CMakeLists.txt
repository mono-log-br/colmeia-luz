# A lógica pura da luz: sem nada do IDF além do cJSON (componente "json"), para compilar também no host
# (firmware/testes).
idf_component_register(
    SRCS "luz_versao.c" "luz_sse.c" "luz_mapa.c" "luz_desenho.c" "luz_conexao.c" "luz_atualizacao.c"
         "luz_pareamento.c" "luz_painel.c" "luz_dns.c" "luz_demo.c" "luz_configurar.c"
    INCLUDE_DIRS "include"
    REQUIRES json
)
