#pragma once

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    float latitude;
    float longitude;
    float altitude;
    float speed;
    float course;
    uint8_t satellites;
    uint8_t fix_quality;
    char timestamp[16];
    char date[16];
    bool valid;
} gps_data_t;

void hub_gps_init(void);
bool gps_get_data(gps_data_t *data);
bool gps_has_fix(void);
void gps_get_raw_nmea(char *buffer, size_t len);
void gps_set_update_rate(uint8_t hz);
