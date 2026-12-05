idf_component_register(
    SRCS "tela.c" "fonte.c" "led_placa.c"
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "."
    REQUIRES luz
    PRIV_REQUIRES esp_lcd esp_driver_spi esp_driver_gpio esp_driver_ledc esp_rom esp_hw_support
)
