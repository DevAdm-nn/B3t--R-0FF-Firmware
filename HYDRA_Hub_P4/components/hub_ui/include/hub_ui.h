#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "hub_radar.h"

void hub_ui_init(void);
void hub_ui_update_radar(radar_target_t *targets, int count, bool armed);
void hub_ui_update_gps(float lat, float lon, bool fix);
void hub_ui_update_firmware_status(const char *status);
void hub_ui_update_ghostesp_status(const char *status);
void hub_ui_show_message(const char *msg);

// Tab navigation
void hub_ui_next_tab(void);
void hub_ui_prev_tab(void);
void hub_ui_select_tab(uint8_t tab);

// GhostESP tab
void hub_ui_ghostesp_update_mode(const char *mode, bool active);
void hub_ui_ghostesp_update_stats(int packets, const char *security_status);
