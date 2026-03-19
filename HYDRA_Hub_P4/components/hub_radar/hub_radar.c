#include "hub_radar.h"
#include "driver/uart.h"
#include "esp_log.h"
#include <string.h>
#include <math.h>

static const char *TAG = "RADAR";

#define RADAR_UART UART_NUM_2
#define RADAR_BUF_SIZE 2048

static radar_target_t current_targets[RADAR_MAX_TARGETS];
static uint8_t target_count = 0;
static bool auto_wipe_enabled = false;
static uint8_t sensitivity = 7;
static security_event_handler_t sec_handler = NULL;

// HLK-LD2450 packet format
static const uint8_t radar_header[] = {0xAA, 0xFF, 0x03, 0x00};

void radar_init(void) {
    ESP_LOGI(TAG, "HLK-LD2450 24GHz Radar initialized");
    ESP_LOGI(TAG, "Auto-wipe: %s", auto_wipe_enabled ? "ENABLED" : "DISABLED");

    // Start UART reception
    uint8_t *data = malloc(RADAR_BUF_SIZE);

    while (1) {
        int len = uart_read_bytes(RADAR_UART, data, RADAR_BUF_SIZE, pdMS_TO_TICKS(100));
        if (len > 0) {
            // Parse HLK-LD2450 data frame
            // Format: Header(4) + Target1(8) + Target2(8) + Target3(8) + Tail(2)
            for (int i = 0; i < len - 4; i++) {
                if (data[i] == 0xAA && data[i+1] == 0xFF && data[i+2] == 0x03 && data[i+3] == 0x00) {
                    // Parse targets
                    target_count = 0;
                    for (int t = 0; t < RADAR_MAX_TARGETS && (i + 4 + (t+1)*8) < len; t++) {
                        int offset = i + 4 + t*8;

                        int16_t x_raw = data[offset] | (data[offset+1] << 8);
                        int16_t y_raw = data[offset+2] | (data[offset+3] << 8);
                        int16_t speed_raw = data[offset+4] | (data[offset+5] << 8);
                        uint16_t dist_raw = data[offset+6] | (data[offset+7] << 8);

                        if (dist_raw > 0 && dist_raw < 800) { // Valid target < 8m
                            current_targets[target_count].x = x_raw / 10.0f; // cm to m
                            current_targets[target_count].y = y_raw / 10.0f;
                            current_targets[target_count].distance = sqrtf(
                                current_targets[target_count].x * current_targets[target_count].x +
                                current_targets[target_count].y * current_targets[target_count].y
                            );
                            current_targets[target_count].velocity = speed_raw / 10.0f;
                            current_targets[target_count].angle = atan2f(
                                current_targets[target_count].y,
                                current_targets[target_count].x
                            ) * 180.0f / M_PI;
                            current_targets[target_count].confidence = dist_raw > 0 ? 100 : 0;

                            target_count++;
                        }
                    }
                    break;
                }
            }

            // Check threat level if auto-wipe enabled
            if (auto_wipe_enabled && target_count > 0) {
                radar_threat_level_t threat = radar_get_threat_level();
                if (threat >= RADAR_THREAT_TAMPER && sec_handler) {
                    sec_handler(SECURITY_EVENT_RADAR_TAMPER, NULL);
                }
            }
        }
    }

    free(data);
}

void radar_set_event_handler(security_event_handler_t handler) {
    sec_handler = handler;
}

void radar_set_tamper_sensitivity(uint8_t level) {
    if (level > 10) level = 10;
    if (level < 1) level = 1;
    sensitivity = level;
    ESP_LOGI(TAG, "Sensitivity set to %d", sensitivity);
}

void radar_set_auto_wipe(bool enabled) {
    auto_wipe_enabled = enabled;
    ESP_LOGI(TAG, "Auto-wipe %s", enabled ? "ENABLED" : "DISABLED");
}

bool radar_get_auto_wipe(void) {
    return auto_wipe_enabled;
}

int radar_get_targets(radar_target_t *targets, int max_count) {
    int count = (max_count < target_count) ? max_count : target_count;
    memcpy(targets, current_targets, sizeof(radar_target_t) * count);
    return count;
}

radar_threat_level_t radar_get_threat_level(void) {
    if (target_count == 0) return RADAR_THREAT_NONE;

    float min_dist = 999.0f;
    for (int i = 0; i < target_count; i++) {
        if (current_targets[i].distance < min_dist) {
            min_dist = current_targets[i].distance;
        }
    }

    // Adjust thresholds based on sensitivity
    float threshold_contact = 0.3f + (11 - sensitivity) * 0.05f;
    float threshold_tamper = 1.5f + (11 - sensitivity) * 0.1f;
    float threshold_close = 3.0f + (11 - sensitivity) * 0.2f;
    float threshold_approach = 6.0f + (11 - sensitivity) * 0.3f;

    if (min_dist < threshold_contact) return RADAR_THREAT_CONTACT;
    if (min_dist < threshold_tamper) return RADAR_THREAT_TAMPER;
    if (min_dist < threshold_close) return RADAR_THREAT_CLOSE;
    if (min_dist < threshold_approach) return RADAR_THREAT_APPROACH;

    return RADAR_THREAT_NONE;
}

void radar_get_cartesian_data(float *x_coords, float *y_coords, uint8_t *count, int max_targets) {
    int cnt = (max_targets < target_count) ? max_targets : target_count;
    for (int i = 0; i < cnt; i++) {
        x_coords[i] = current_targets[i].x;
        y_coords[i] = current_targets[i].y;
    }
    *count = cnt;
}

void radar_enable_reporting(bool enable) {
    ESP_LOGI(TAG, "Reporting %s", enable ? "enabled" : "disabled");
}

void radar_set_detection_range(float min_m, float max_m) {
    ESP_LOGI(TAG, "Detection range: %.1f - %.1f m", min_m, max_m);
}
