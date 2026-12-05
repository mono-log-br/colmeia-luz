idf_component_register(
    SRCS "fita.c" "codificador.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_driver_rmt
)
