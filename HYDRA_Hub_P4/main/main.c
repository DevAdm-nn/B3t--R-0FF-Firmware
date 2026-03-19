#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "esp_system.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_http_server.h"
#include "driver/gpio.h"
#include "driver/uart.h"
#include "driver/spi_master.h"
#include "driver/i2c.h"
#include "sdmmc_cmd.h"
#include "esp_vfs_fat.h"
#include "cJSON.h"

// HYDRA Components
#include "hydra_protocol.h"
#include "hydra_security.h"
#include "hub_node_manager.h"
#include "hub_webserver.h"
#include "hub_gps.h"
#include "hub_ui.h"
#include "hub_sd_hotswap.h"
#include "hub_ai_personality.h"
#include "hub_rf433.h"
#include "hub_radar.h"
#include "hub_nfc.h"

// GhostESP Module - Integrated security
#include "ghostesp_module.h"

#define TAG "HYDRA_MAIN"

// ============ SYSTEM STATE ============

typedef enum {
    SYSTEM_MODE_HUB,
    SYSTEM_MODE_GHOSTESP,
} system_mode_t;

static system_mode_t current_system_mode = SYSTEM_MODE_HUB;
static bool security_armed = false;

// External security access for GhostESP
int radar_get_threat_level_external(void) {
    return (int)radar_get_threat_level();
}

void security_trigger_wipe_external(void) {
    if (security_armed) {
        security_trigger_wipe_countdown();
    }
}

// ============ GHOSTESP SECURITY CALLBACK ============

static void ghostesp_security_event(int threat_level, bool auto_wipe_triggered) {
    ESP_LOGE(TAG, "GhostESP Security Alert! Level: %d, Wipe: %s", 
             threat_level, auto_wipe_triggered ? "YES" : "NO");

    // Update UI
    hub_ui_show_message("SECURITY ALERT - GhostESP PAUSED");

    // Log to AI
    ai_personality_process_input(
        "Security breach during GhostESP operation",
        NULL, 0
    );
}

// ============ API HANDLERS ============

static esp_err_t api_ghostesp_start_handler(httpd_req_t *req) {
    char buf[256];
    int ret = httpd_req_recv(req, buf, sizeof(buf) - 1);
    if (ret <= 0) return ESP_FAIL;
    buf[ret] = '\0';

    cJSON *root = cJSON_Parse(buf);
    cJSON *mode_json = cJSON_GetObjectItem(root, "mode");
    cJSON *security_json = cJSON_GetObjectItem(root, "security");

    ghostesp_mode_t mode = GHOSTESP_MODE_IDLE;
    ghostesp_security_policy_t sec = GHOSTESP_SECURITY_NORMAL;

    if (mode_json && cJSON_IsString(mode_json)) {
        if (strcmp(mode_json->valuestring, "deauth") == 0) mode = GHOSTESP_MODE_DEAUTH;
        else if (strcmp(mode_json->valuestring, "beacon") == 0) mode = GHOSTESP_MODE_BEACON_SPAM;
        else if (strcmp(mode_json->valuestring, "scan") == 0) mode = GHOSTESP_MODE_WIFI_SCAN;
        else if (strcmp(mode_json->valuestring, "evilportal") == 0) mode = GHOSTESP_MODE_EVIL_PORTAL;
        else if (strcmp(mode_json->valuestring, "blespam") == 0) mode = GHOSTESP_MODE_BLE_SPAM;
    }

    if (security_json && cJSON_IsString(security_json)) {
        if (strcmp(security_json->valuestring, "reduced") == 0) sec = GHOSTESP_SECURITY_REDUCED;
        else if (strcmp(security_json->valuestring, "disabled") == 0) sec = GHOSTESP_SECURITY_DISABLED;
    }

    bool success = ghostesp_start_mode(mode, sec);
    current_system_mode = SYSTEM_MODE_GHOSTESP;

    cJSON *response = cJSON_CreateObject();
    cJSON_AddBoolToObject(response, "success", success);
    cJSON_AddStringToObject(response, "mode", ghostesp_get_mode_name(mode));
    cJSON_AddStringToObject(response, "security", 
        sec == GHOSTESP_SECURITY_NORMAL ? "normal" :
        sec == GHOSTESP_SECURITY_REDUCED ? "reduced" : "disabled");
    cJSON_AddBoolToObject(response, "radar_active", true);

    char *json_str = cJSON_Print(response);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, json_str, strlen(json_str));

    free(json_str);
    cJSON_Delete(response);
    cJSON_Delete(root);
    return ESP_OK;
}

static esp_err_t api_ghostesp_stop_handler(httpd_req_t *req) {
    ghostesp_stop_mode();
    current_system_mode = SYSTEM_MODE_HUB;

    cJSON *response = cJSON_CreateObject();
    cJSON_AddBoolToObject(response, "success", true);
    cJSON_AddStringToObject(response, "status", "stopped");
    cJSON_AddStringToObject(response, "mode", "hub");

    char *json_str = cJSON_Print(response);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, json_str, strlen(json_str));

    free(json_str);
    cJSON_Delete(response);
    return ESP_OK;
}

static esp_err_t api_ghostesp_status_handler(httpd_req_t *req) {
    char stats[512];
    ghostesp_get_stats(stats, sizeof(stats));

    cJSON *response = cJSON_CreateObject();
    cJSON_AddBoolToObject(response, "active", ghostesp_is_active());
    cJSON_AddStringToObject(response, "mode", ghostesp_get_mode_name(ghostesp_get_current_mode()));
    cJSON_AddNumberToObject(response, "packets_sent", ghostesp_get_packets_sent());
    cJSON_AddBoolToObject(response, "security_paused", ghostesp_security_interrupt_pending());
    cJSON_AddBoolToObject(response, "radar_monitoring", true);
    cJSON_AddStringToObject(response, "stats", stats);

    char *json_str = cJSON_Print(response);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, json_str, strlen(json_str));

    free(json_str);
    cJSON_Delete(response);
    return ESP_OK;
}

static esp_err_t api_ghostesp_deauth_handler(httpd_req_t *req) {
    char buf[256];
    int ret = httpd_req_recv(req, buf, sizeof(buf) - 1);
    if (ret <= 0) return ESP_FAIL;
    buf[ret] = '\0';

    cJSON *root = cJSON_Parse(buf);
    cJSON *bssid = cJSON_GetObjectItem(root, "bssid");
    cJSON *channel = cJSON_GetObjectItem(root, "channel");
    cJSON *packets = cJSON_GetObjectItem(root, "packets");

    if (bssid && channel && packets) {
        ghostesp_start_mode(GHOSTESP_MODE_DEAUTH, GHOSTESP_SECURITY_NORMAL);
        ghostesp_deauth_target(bssid->valuestring, channel->valueint, packets->valueint);
    }

    cJSON_Delete(root);
    httpd_resp_send(req, "{\"status\":\"deauth_started\"}", -1);
    return ESP_OK;
}

static esp_err_t api_ghostesp_scan_handler(httpd_req_t *req) {
    cJSON *response = cJSON_CreateArray();

    // Start scan
    ghostesp_start_mode(GHOSTESP_MODE_WIFI_SCAN, GHOSTESP_SECURITY_NORMAL);

    // Note: Actual scan results would be cached and retrieved separately
    // This is a simplified response
    cJSON *ap = cJSON_CreateObject();
    cJSON_AddStringToObject(ap, "ssid", "Example_AP");
    cJSON_AddNumberToObject(ap, "rssi", -65);
    cJSON_AddStringToObject(ap, "bssid", "AA:BB:CC:DD:EE:FF");
    cJSON_AddItemToArray(response, ap);

    char *json_str = cJSON_Print(response);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, json_str, strlen(json_str));

    free(json_str);
    cJSON_Delete(response);
    return ESP_OK;
}

static esp_err_t api_radar_data_handler(httpd_req_t *req) {
    cJSON *root = cJSON_CreateObject();
    cJSON *targets = cJSON_CreateArray();

    radar_target_t target_data[3];
    int count = radar_get_targets(target_data, 3);

    for (int i = 0; i < count; i++) {
        cJSON *t = cJSON_CreateObject();
        cJSON_AddNumberToObject(t, "x", target_data[i].x);
        cJSON_AddNumberToObject(t, "y", target_data[i].y);
        cJSON_AddNumberToObject(t, "distance", target_data[i].distance);
        cJSON_AddNumberToObject(t, "speed", target_data[i].velocity);
        cJSON_AddItemToArray(targets, t);
    }

    cJSON_AddItemToObject(root, "targets", targets);
    cJSON_AddNumberToObject(root, "threat_level", radar_get_threat_level());
    cJSON_AddBoolToObject(root, "armed", security_armed);
    cJSON_AddBoolToObject(root, "ghostesp_active", ghostesp_is_active());

    char *json_str = cJSON_Print(root);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, json_str, strlen(json_str));

    free(json_str);
    cJSON_Delete(root);
    return ESP_OK;
}

static esp_err_t api_security_toggle_handler(httpd_req_t *req) {
    if (nfc_verify_admin_tag()) {
        security_armed = !security_armed;
        radar_set_auto_wipe(security_armed);
        nfc_beep(security_armed ? 1 : 3);

        // If GhostESP running, update it
        if (ghostesp_is_active() && !security_armed) {
            ESP_LOGI(TAG, "Security DISARMED - GhostESP can continue");
        }
    }

    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "armed", security_armed);
    cJSON_AddBoolToObject(root, "ghostesp_running", ghostesp_is_active());
    char *json_str = cJSON_Print(root);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, json_str, strlen(json_str));
    free(json_str);
    cJSON_Delete(root);
    return ESP_OK;
}

// ============ MAIN ============

void app_main(void) {
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "HYDRA Hub P4 + GhostESP Module v3.0");
    ESP_LOGI(TAG, "Security Perimeter: ACTIVE");
    ESP_LOGI(TAG, "========================================");

    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Initialize peripherals
    peripherals_init();
    wifi_init();

    // Initialize all HYDRA modules
    ESP_LOGI(TAG, "Initializing HYDRA modules...");
    sd_hotswap_init(NULL);
    ai_personality_init();
    hub_ui_init();
    hub_node_manager_init();
    hub_gps_init();

    // Initialize Security Perimeter
    rf433_init();
    radar_init();
    nfc_init();

    // Initialize GhostESP Module (with security integration)
    ESP_LOGI(TAG, "Initializing GhostESP Module...");
    ghostesp_module_init();
    ghostesp_register_security_callback(ghostesp_security_event);

    // Security disarmed by default
    security_armed = false;
    radar_set_auto_wipe(false);

    // Start Web Server with GhostESP endpoints
    ESP_LOGI(TAG, "Starting Web Server...");
    hub_webserver_init();

    // Standard APIs
    hub_webserver_register_endpoint("/api/radar/data", HTTP_GET, api_radar_data_handler);
    hub_webserver_register_endpoint("/api/security/toggle", HTTP_POST, api_security_toggle_handler);

    // GhostESP APIs
    hub_webserver_register_endpoint("/api/ghostesp/start", HTTP_POST, api_ghostesp_start_handler);
    hub_webserver_register_endpoint("/api/ghostesp/stop", HTTP_POST, api_ghostesp_stop_handler);
    hub_webserver_register_endpoint("/api/ghostesp/status", HTTP_GET, api_ghostesp_status_handler);
    hub_webserver_register_endpoint("/api/ghostesp/deauth", HTTP_POST, api_ghostesp_deauth_handler);
    hub_webserver_register_endpoint("/api/ghostesp/scan", HTTP_GET, api_ghostesp_scan_handler);

    // Create security monitoring task
    xTaskCreate(security_check_task, "sec_check", 4096, NULL, 10, NULL);

    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "SYSTEM READY");
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "Mode: HYDRA Hub + GhostESP Module");
    ESP_LOGI(TAG, "Security: DISARMED (Present RFID to ARM)");
    ESP_LOGI(TAG, "Web UI: http://192.168.x.x");
    ESP_LOGI(TAG, "GhostESP: Ready (Idle)");
    ESP_LOGI(TAG, "Radar: Active - Monitoring");
    ESP_LOGI(TAG, "========================================");

    // Main loop
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));

        // Update UI with radar data
        radar_target_t targets[3];
        int count = radar_get_targets(targets, 3);
        hub_ui_update_radar(targets, count, security_armed);

        // If GhostESP active, update stats
        if (ghostesp_is_active()) {
            char stats[256];
            ghostesp_get_stats(stats, sizeof(stats));
            hub_ui_update_ghostesp_status(stats);
        }
    }
}

// Peripheral init (same as before)
static void peripherals_init(void) {
    gpio_install_isr_service(0);

    i2c_config_t i2c_conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = 5,
        .scl_io_num = 6,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = 100000,
    };
    i2c_param_config(I2C_NUM_0, &i2c_conf);
    i2c_driver_install(I2C_NUM_0, I2C_MODE_MASTER, 0, 0, 0);

    uart_config_t uart_conf = {
        .baud_rate = 9600,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
    };
    uart_param_config(UART_NUM_1, &uart_conf);
    uart_set_pin(UART_NUM_1, 17, 18, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    uart_driver_install(UART_NUM_1, 1024, 0, 0, NULL, 0);

    uart_config_t radar_uart = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
    };
    uart_param_config(UART_NUM_2, &radar_uart);
    uart_set_pin(UART_NUM_2, 41, 42, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    uart_driver_install(UART_NUM_2, 2048, 0, 0, NULL, 0);
}

static void wifi_init(void) {
    esp_netif_init();
    esp_event_loop_create_default();
    esp_netif_create_default_wifi_sta();
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);
    esp_wifi_set_mode(WIFI_MODE_APSTA);

    // Station config
    wifi_config_t sta_config = {
        .sta = {
            .ssid = "HYDRA_Setup",
            .password = "hydrasetup",
        },
    };
    esp_wifi_set_config(WIFI_IF_STA, &sta_config);
    esp_wifi_start();
    esp_wifi_connect();
}

static void security_check_task(void *pvParameters) {
    while (1) {
        // Monitor NFC for arm/disarm
        if (nfc_is_tag_present()) {
            nfc_tag_t tag;
            if (nfc_read_tag(&tag)) {
                if (tag.access >= NFC_ACCESS_ADMIN) {
                    security_armed = !security_armed;
                    radar_set_auto_wipe(security_armed);
                    nfc_beep(security_armed ? 1 : 3);
                    ESP_LOGI(TAG, "Security %s via NFC", security_armed ? "ARMED" : "DISARMED");

                    // If armed during GhostESP, GhostESP security monitor handles it
                }
            }
        }

        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
