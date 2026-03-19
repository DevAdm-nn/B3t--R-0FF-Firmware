#pragma once

#include <stdint.h>
#include <stdbool.h>

#define RADAR_MAX_TARGETS 3

typedef enum {
    RADAR_THREAT_NONE = 0,
    RADAR_THREAT_APPROACH = 1,
    RADAR_THREAT_CLOSE = 2,
    RADAR_THREAT_TAMPER = 3,
    RADAR_THREAT_CONTACT = 4,
} radar_threat_level_t;

typedef struct {
    float x;
    float y;
    float distance;
    float velocity;
    float angle;
    uint8_t confidence;
} radar_target_t;

typedef enum {
    SECURITY_EVENT_RADAR_TAMPER,
    SECURITY_EVENT_NFC_DISARM,
    SECURITY_EVENT_WIPE_TRIGGERED,
    SECURITY_EVENT_WIPE_ABORTED,
    SECURITY_EVENT_EMERGENCY_OVERRIDE,
} security_event_t;

typedef void (*security_event_handler_t)(security_event_t event, void *data);

void radar_init(void);
void radar_set_event_handler(security_event_handler_t handler);

// Configuration
void radar_set_tamper_sensitivity(uint8_t level); // 1-10
void radar_set_auto_wipe(bool enabled);
bool radar_get_auto_wipe(void);

// Data
int radar_get_targets(radar_target_t *targets, int max_count);
radar_threat_level_t radar_get_threat_level(void);
void radar_get_cartesian_data(float *x_coords, float *y_coords, uint8_t *count, int max_targets);

// Commands
void radar_enable_reporting(bool enable);
void radar_set_detection_range(float min_m, float max_m);
