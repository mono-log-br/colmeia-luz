idf_component_register(
    SRCS "main.c" "painel.c"
    INCLUDE_DIRS "."
    REQUIRES luz armazenamento fita tela quadro wifi pareamento fluxo atualizacao
             esp_driver_gpio esp_system freertos bt
)
