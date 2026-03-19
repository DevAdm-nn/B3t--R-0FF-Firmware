idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS "."
                    REQUIRES 
                        driver
                        esp_wifi
                        esp_http_server
                        nvs_flash
                        spi_flash
                        fatfs
                        sdmmc
                        esp_timer
                        json
                        mbedtls
                        hydra_protocol
                        hydra_security
                        hub_node_manager
                        hub_webserver
                        hub_gps
                        hub_ui
                        hub_sd_hotswap
                        hub_ai_personality
                        hub_rf433
                        hub_radar
                        hub_nfc
                        ghostesp_module)
