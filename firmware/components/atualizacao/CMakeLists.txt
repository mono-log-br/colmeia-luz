idf_component_register(
    SRCS "atualizacao.c"
    INCLUDE_DIRS "include"
    REQUIRES luz
    PRIV_REQUIRES esp_https_ota app_update esp_http_client esp_partition mbedtls esp_timer
)
