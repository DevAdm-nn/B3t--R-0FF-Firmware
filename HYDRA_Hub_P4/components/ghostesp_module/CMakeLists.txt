idf_component_register(
    SRCS 
        "core/ghostesp_core.c"
        "core/ghostesp_monitor.c"
        "wifi/ghostesp_wifi.c"
        "evilportal/ghostesp_evilportal.c"
        "blespam/ghostesp_ble.c"
    INCLUDE_DIRS "include"
    REQUIRES 
        esp_wifi
        esp_http_server
        nvs_flash
        # Security components from HYDRA
        hub_radar
        hydra_security
)
