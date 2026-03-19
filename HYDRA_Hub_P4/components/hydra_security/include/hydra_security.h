#pragma once

#include <stdint.h>
#include <stdbool.h>

typedef enum {
    SECURITY_EVENT_RADAR_TAMPER,
    SECURITY_EVENT_NFC_DISARM,
    SECURITY_EVENT_WIPE_TRIGGERED,
    SECURITY_EVENT_WIPE_ABORTED,
    SECURITY_EVENT_EMERGENCY_OVERRIDE,
} security_event_t;

typedef void (*security_event_handler_t)(security_event_t event, void *data);

void security_init(void);
void security_set_event_handler(security_event_handler_t handler);
void security_trigger_wipe_countdown(void);
void security_abort_wipe(void);
void security_execute_wipe(void);
bool security_is_armed(void);
void security_set_armed(bool armed);

// Wipe levels
void security_wipe_level_1(void); // Settings
void security_wipe_level_2(void); // Logs + Settings
void security_wipe_level_3(void); // All data, keep firmware
void security_wipe_level_4(void); // Factory reset
void security_wipe_level_5(void); // Secure erase (3-pass overwrite)
