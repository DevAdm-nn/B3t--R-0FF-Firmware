#include "ghostesp_module.h"
#include "esp_wifi.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include <string.h>
#include <stdio.h>

static const char *TAG = "GHOSTESP";

static ghostesp_mode_t current_mode = GHOSTESP_MODE_IDLE;
static ghostesp_security_policy_t current_security = GHOSTESP_SECURITY_NORMAL;
static ghostesp_security_callback_t security_cb = NULL;
static TaskHandle_t ghostesp_task = NULL;
static SemaphoreHandle_t security_semaphore = NULL;
static volatile bool security_interrupt = false;
static volatile bool paused_for_security = false;
static int packets_sent = 0;

// External security functions from HYDRA
extern int radar_get_threat_level_external(void);
extern void security_trigger_wipe_external(void);

// Security monitoring task - runs parallel to GhostESP
typedef enum {
    RADAR_THREAT_NONE = 0,
    RADAR_THREAT_APPROACH = 1,
    RADAR_THREAT_CLOSE = 2,
    RADAR_THREAT_TAMPER = 3,
    RADAR_THREAT_CONTACT = 4,
} radar_threat_external_t;

static void ghostesp_security_monitor_task(void *pvParameters) {
    ESP_LOGI(TAG, "Security monitor started - watching GhostESP operations");

    while (1) {
        if (current_mode != GHOSTESP_MODE_IDLE && current_security != GHOSTESP_SECURITY_DISABLED) {
            int threat = radar_get_threat_level_external();

            if (threat >= RADAR_THREAT_TAMPER && current_security == GHOSTESP_SECURITY_NORMAL) {
                ESP_LOGE(TAG, "SECURITY ALERT: Threat level %d detected during GhostESP!", threat);
                security_interrupt = true;

                // Pause GhostESP operations immediately
                paused_for_security = true;

                // Call security callback
                if (security_cb) {
                    security_cb(threat, true);
                }

                // Trigger emergency stop
                ghostesp_emergency_stop();

                // If armed, trigger wipe
                security_trigger_wipe_external();
            } else if (threat >= RADAR_THREAT_CLOSE && current_security != GHOSTESP_SECURITY_DISABLED) {
                ESP_LOGW(TAG, "Security warning: Level %d", threat);
                if (security_cb) {
                    security_cb(threat, false);
                }
            }
        }

        vTaskDelay(pdMS_TO_TICKS(100)); // 10Hz security check
    }
}

void ghostesp_module_init(void) {
    ESP_LOGI(TAG, "GhostESP Module v3.0 - HYDRA Integration");
    ESP_LOGI(TAG, "Security perimeter: ACTIVE");

    security_semaphore = xSemaphoreCreateBinary();
    xSemaphoreGive(security_semaphore);

    // Initialize WiFi in station+AP mode
    esp_wifi_set_mode(WIFI_MODE_APSTA);

    // Start security monitor task
    xTaskCreate(ghostesp_security_monitor_task, "ghostesp_sec", 4096, NULL, 10, NULL);

    ESP_LOGI(TAG, "Module ready - All GhostESP tools available with security monitoring");
}

bool ghostesp_is_initialized(void) {
    return security_semaphore != NULL;
}

bool ghostesp_start_mode(ghostesp_mode_t mode, ghostesp_security_policy_t security) {
    if (current_mode != GHOSTESP_MODE_IDLE) {
        ESP_LOGW(TAG, "Already running mode %d, stopping first", current_mode);
        ghostesp_stop_mode();
    }

    current_security = security;
    current_mode = mode;
    packets_sent = 0;

    ESP_LOGI(TAG, "Starting %s (Security: %s)", 
             ghostesp_get_mode_name(mode),
             security == GHOSTESP_SECURITY_NORMAL ? "NORMAL" :
             security == GHOSTESP_SECURITY_REDUCED ? "REDUCED" : "DISABLED");

    switch (mode) {
        case GHOSTESP_MODE_DEAUTH:
            // Task started by deauth_target
            break;
        case GHOSTESP_MODE_BEACON_SPAM:
            // Task started by beacon_spam
            break;
        case GHOSTESP_MODE_WIFI_SCAN:
            esp_wifi_scan_start(NULL, false);
            break;
        case GHOSTESP_MODE_BLE_SPAM:
            // BLE operations
            break;
        default:
            break;
    }

    return true;
}

void ghostesp_stop_mode(void) {
    if (current_mode == GHOSTESP_MODE_IDLE) return;

    ESP_LOGI(TAG, "Stopping %s", ghostesp_get_mode_name(current_mode));

    // Stop WiFi operations
    esp_wifi_scan_stop();
    esp_wifi_deauth_sta(0);

    // Stop BLE
    ghostesp_ble_stop();

    // Stop packet monitor
    ghostesp_stop_packet_monitor();

    if (ghostesp_task) {
        vTaskDelete(ghostesp_task);
        ghostesp_task = NULL;
    }

    current_mode = GHOSTESP_MODE_IDLE;
    paused_for_security = false;
    security_interrupt = false;
}

ghostesp_mode_t ghostesp_get_current_mode(void) {
    return current_mode;
}

bool ghostesp_is_active(void) {
    return current_mode != GHOSTESP_MODE_IDLE;
}

void ghostesp_register_security_callback(ghostesp_security_callback_t callback) {
    security_cb = callback;
}

void ghostesp_pause_for_security(void) {
    if (security_semaphore) {
        xSemaphoreTake(security_semaphore, portMAX_DELAY);
        paused_for_security = true;
        ESP_LOGW(TAG, "GhostESP PAUSED for security operation");
    }
}

void ghostesp_resume_after_security(void) {
    if (security_semaphore) {
        paused_for_security = false;
        xSemaphoreGive(security_semaphore);
        ESP_LOGI(TAG, "GhostESP RESUMED");
    }
}

bool ghostesp_security_interrupt_pending(void) {
    return security_interrupt;
}

void ghostesp_emergency_stop(void) {
    ESP_LOGE(TAG, "EMERGENCY STOP - NFC/Security triggered");
    ghostesp_stop_mode();

    // Additional cleanup
    esp_wifi_set_mode(WIFI_MODE_NULL);

    ESP_LOGI(TAG, "GhostESP terminated, control returned to HYDRA");
}

const char *ghostesp_get_mode_name(ghostesp_mode_t mode) {
    switch (mode) {
        case GHOSTESP_MODE_IDLE: return "IDLE";
        case GHOSTESP_MODE_DEAUTH: return "DEAUTH";
        case GHOSTESP_MODE_BEACON_SPAM: return "BEACON_SPAM";
        case GHOSTESP_MODE_PROBE_FLOOD: return "PROBE_FLOOD";
        case GHOSTESP_MODE_EVIL_PORTAL: return "EVIL_PORTAL";
        case GHOSTESP_MODE_WIFI_SCAN: return "WIFI_SCAN";
        case GHOSTESP_MODE_BLE_SPAM: return "BLE_SPAM";
        case GHOSTESP_MODE_PACKET_MONITOR: return "PACKET_MONITOR";
        default: return "UNKNOWN";
    }
}

int ghostesp_get_packets_sent(void) {
    return packets_sent;
}

void ghostesp_get_stats(char *buffer, size_t len) {
    snprintf(buffer, len,
        "Mode: %s\n"
        "Security: %s\n"
        "Packets: %d\n"
        "Status: %s",
        ghostesp_get_mode_name(current_mode),
        current_security == GHOSTESP_SECURITY_NORMAL ? "NORMAL" : "REDUCED",
        packets_sent,
        paused_for_security ? "PAUSED" : (ghostesp_is_active() ? "ACTIVE" : "IDLE")
    );
}
