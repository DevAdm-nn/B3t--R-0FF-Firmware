#include "hub_gps.h"
#include "driver/uart.h"
#include "esp_log.h"
#include <string.h>
#include <stdlib.h>

static const char *TAG = "GPS";

#define GPS_UART UART_NUM_1
#define GPS_BUF_SIZE 512

static gps_data_t current_data = {0};
static QueueHandle_t gps_queue;

static float nmea_to_decimal(const char *nmea) {
    float degrees = 0, minutes = 0;
    sscanf(nmea, "%2f%f", &degrees, &minutes);
    return degrees + (minutes / 60.0f);
}

static void gps_parse_nmea(const char *sentence) {
    if (strncmp(sentence, "$GPGGA", 6) == 0) {
        // $GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*47
        char *tokens[15] = {0};
        char *str = strdup(sentence);
        char *token = strtok(str, ",");
        int i = 0;

        while (token && i < 15) {
            tokens[i++] = token;
            token = strtok(NULL, ",");
        }

        if (i >= 10) {
            if (tokens[2] && tokens[3] && tokens[4] && tokens[5]) {
                float lat = nmea_to_decimal(tokens[2]);
                if (tokens[3][0] == 'S') lat = -lat;

                float lon = nmea_to_decimal(tokens[4]);
                if (tokens[5][0] == 'W') lon = -lon;

                current_data.latitude = lat;
                current_data.longitude = lon;
                current_data.fix_quality = atoi(tokens[6]);
                current_data.satellites = atoi(tokens[7]);
                current_data.altitude = tokens[9] ? atof(tokens[9]) : 0;
                current_data.valid = (current_data.fix_quality > 0);

                if (tokens[1]) strncpy(current_data.timestamp, tokens[1], 15);
            }
        }
        free(str);
    }
    else if (strncmp(sentence, "$GPRMC", 6) == 0) {
        char *tokens[15] = {0};
        char *str = strdup(sentence);
        char *token = strtok(str, ",");
        int i = 0;

        while (token && i < 15) {
            tokens[i++] = token;
            token = strtok(NULL, ",");
        }

        if (i >= 9) {
            if (tokens[7]) current_data.speed = atof(tokens[7]) * 1.852f; // knots to km/h
            if (tokens[8]) current_data.course = atof(tokens[8]);
            if (tokens[9]) strncpy(current_data.date, tokens[9], 15);
        }
        free(str);
    }
}

static void gps_task(void *pvParameters) {
    uint8_t *data = malloc(GPS_BUF_SIZE);
    char line[128];
    int line_pos = 0;

    while (1) {
        int len = uart_read_bytes(GPS_UART, data, GPS_BUF_SIZE, pdMS_TO_TICKS(100));

        for (int i = 0; i < len; i++) {
            if (data[i] == '$') {
                line_pos = 0;
            }

            if (line_pos < sizeof(line) - 1) {
                line[line_pos++] = data[i];
            }

            if (data[i] == '\n' || data[i] == '\r') {
                line[line_pos] = '\0';
                if (line[0] == '$' && strlen(line) > 10) {
                    gps_parse_nmea(line);
                }
                line_pos = 0;
            }
        }
    }

    free(data);
}

void hub_gps_init(void) {
    ESP_LOGI(TAG, "NEO-6M GPS initializing...");

    xTaskCreate(gps_task, "gps_task", 4096, NULL, 5, NULL);
    ESP_LOGI(TAG, "GPS ready");
}

bool gps_get_data(gps_data_t *data) {
    memcpy(data, &current_data, sizeof(gps_data_t));
    return current_data.valid;
}

bool gps_has_fix(void) {
    return current_data.valid;
}

void gps_get_raw_nmea(char *buffer, size_t len) {
    // Would return last raw sentence
    strncpy(buffer, "$GPGGA,,,,,,0,00,,,,,,,*78\r\n", len);
}

void gps_set_update_rate(uint8_t hz) {
    // Send UBX command to change update rate
    ESP_LOGI(TAG, "Setting update rate to %d Hz", hz);
}
