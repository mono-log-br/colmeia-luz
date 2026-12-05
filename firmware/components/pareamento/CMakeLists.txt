idf_component_register(
    SRCS "pareamento.c"
    INCLUDE_DIRS "include"
    REQUIRES luz
    PRIV_REQUIRES esp_http_client mbedtls esp_app_format esp_hw_support
)
