idf_component_register(SRCS "app_time_sync.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_common
    PRIV_REQUIRES esp_wifi esp_netif esp_event esp_timer lwip log mbedtls)
