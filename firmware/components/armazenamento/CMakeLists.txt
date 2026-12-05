idf_component_register(
    SRCS "armazenamento.c"
    INCLUDE_DIRS "include"
    REQUIRES luz nvs_flash
    PRIV_REQUIRES esp_hw_support
)
