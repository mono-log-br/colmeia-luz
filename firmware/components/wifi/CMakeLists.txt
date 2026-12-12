idf_component_register(
    SRCS "wifi.c" "configuracao.c" "bluetooth.c"
    INCLUDE_DIRS "include"
    REQUIRES armazenamento
    PRIV_REQUIRES luz pareamento esp_wifi esp_netif esp_event esp_http_server esp_hw_support freertos lwip protocomm bt
)
