#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "sdmmc_cmd.h"

typedef enum {
    SD_CARD_INSERTED,
    SD_CARD_REMOVED,
    SD_CARD_FIRMWARE_DETECTED,
    SD_CARD_ERROR,
} sd_card_event_t;

typedef void (*sd_card_event_handler_t)(sd_card_event_t event, const char *file);

esp_err_t sd_hotswap_init(sd_card_event_handler_t handler);
esp_err_t sd_mount(void);
esp_err_t sd_unmount(void);
bool sd_is_mounted(void);
esp_err_t sd_list_firmwares(char ***files, uint8_t *count);
esp_err_t sd_load_firmware(const char *filename);
esp_err_t sd_save_firmware(const char *filename, uint8_t *data, size_t len);
const char *sd_get_mount_point(void);
