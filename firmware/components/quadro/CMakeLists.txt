idf_component_register(
    SRCS "quadro.c"
    INCLUDE_DIRS "include"
    REQUIRES luz
    PRIV_REQUIRES armazenamento fita tela esp_timer freertos
)
