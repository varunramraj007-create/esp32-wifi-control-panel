idf_component_register(
    SRCS "main.c" "settings.c" "led_control.c" "button.c" "wifi_manager.c"
         "mdns_service.c" "web_server.c" "ota_update.c" "system_util.c"
    INCLUDE_DIRS "."
    # The web pages are baked into the firmware as byte arrays
    EMBED_TXTFILES "www/index.html" "www/setup.html"
    PRIV_REQUIRES panel_core esp_wifi esp_netif esp_event nvs_flash esp_http_server
                  app_update esp_app_format esp_driver_ledc esp_driver_gpio esp_timer)
