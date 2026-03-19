idf_component_register(SRCS "hub_webserver.c"
                    INCLUDE_DIRS "include"
                    REQUIRES esp_http_server json spiffs)
