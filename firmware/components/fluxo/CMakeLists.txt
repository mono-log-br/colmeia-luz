idf_component_register(
    SRCS "fluxo.c"
    INCLUDE_DIRS "include"
    REQUIRES luz
    PRIV_REQUIRES quadro atualizacao pareamento wifi esp_http_client mbedtls esp_hw_support freertos
)
