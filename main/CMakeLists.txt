idf_component_register(SRCS "Code_ESP32_IDF.c"
                       REQUIRES driver esp_timer freertos log esp_wifi esp_netif nvs_flash esp_http_server esp_http_client mbedtls
                       INCLUDE_DIRS "")
