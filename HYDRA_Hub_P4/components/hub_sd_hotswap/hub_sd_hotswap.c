#include "hub_sd_hotswap.h"
#include "driver/sdmmc_host.h"
#include "driver/sdspi_host.h"
#include "esp_vfs_fat.h"
#include "esp_log.h"
#include <string.h>
#include <dirent.h>

static const char *TAG = "SD_HOTSWAP";
static const char *mount_point = "/sdcard";
static sdmmc_card_t *card = NULL;
static bool mounted = false;
static sd_card_event_handler_t event_handler = NULL;

#define SD_PIN_CS   10
#define SD_PIN_MOSI 11
#define SD_PIN_MISO 13
#define SD_PIN_CLK  12
#define SD_PIN_CD   14  // Card detect

static void sd_monitor_task(void *pvParameters) {
    bool last_present = false;

    gpio_config_t cd_conf = {
        .pin_bit_mask = (1ULL << SD_PIN_CD),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .intr_type = GPIO_INTR_ANYEDGE,
    };
    gpio_config(&cd_conf);

    while (1) {
        bool present = !gpio_get_level(SD_PIN_CD); // Active low

        if (present != last_present) {
            if (present) {
                ESP_LOGI(TAG, "Card inserted");
                vTaskDelay(pdMS_TO_TICKS(200)); // Debounce

                if (sd_mount() == ESP_OK) {
                    if (event_handler) event_handler(SD_CARD_INSERTED, NULL);

                    // Check for firmware files
                    DIR *dir = opendir("/sdcard/firmware");
                    if (dir) {
                        struct dirent *entry;
                        while ((entry = readdir(dir)) != NULL) {
                            if (strstr(entry->d_name, ".bin")) {
                                if (event_handler) {
                                    event_handler(SD_CARD_FIRMWARE_DETECTED, entry->d_name);
                                }
                            }
                        }
                        closedir(dir);
                    }
                }
            } else {
                ESP_LOGI(TAG, "Card removed");
                sd_unmount();
                if (event_handler) event_handler(SD_CARD_REMOVED, NULL);
            }
            last_present = present;
        }

        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

esp_err_t sd_hotswap_init(sd_card_event_handler_t handler) {
    event_handler = handler;

    ESP_LOGI(TAG, "SD Hotswap initializing...");
    ESP_LOGI(TAG, "Pins: CS=%d MOSI=%d MISO=%d CLK=%d CD=%d", 
             SD_PIN_CS, SD_PIN_MOSI, SD_PIN_MISO, SD_PIN_CLK, SD_PIN_CD);

    // Create firmware directory if not exists
    sd_mount();

    xTaskCreate(sd_monitor_task, "sd_monitor", 4096, NULL, 5, NULL);

    return ESP_OK;
}

esp_err_t sd_mount(void) {
    if (mounted) return ESP_OK;

    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = SPI3_HOST;
    host.max_freq_khz = 20000; // 20MHz

    sdspi_device_config_t slot_config = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot_config.gpio_cs = SD_PIN_CS;
    slot_config.host_id = SPI3_HOST;

    esp_vfs_fat_sdmmc_mount_config_t mount_config = {
        .format_if_mount_failed = false,
        .max_files = 5,
        .allocation_unit_size = 16 * 1024,
    };

    esp_err_t ret = esp_vfs_fat_sdspi_mount(mount_point, &host, &slot_config, 
                                            &mount_config, &card);

    if (ret == ESP_OK) {
        mounted = true;
        sdmmc_card_print_info(stdout, card);

        // Ensure firmware directory exists
        struct stat st;
        char fw_path[64];
        snprintf(fw_path, sizeof(fw_path), "%s/firmware", mount_point);
        if (stat(fw_path, &st) != 0) {
            mkdir(fw_path, 0755);
        }
    }

    return ret;
}

esp_err_t sd_unmount(void) {
    if (!mounted) return ESP_OK;

    esp_err_t ret = esp_vfs_fat_sdcard_unmount(mount_point, card);
    mounted = false;
    card = NULL;

    return ret;
}

bool sd_is_mounted(void) {
    return mounted;
}

esp_err_t sd_list_firmwares(char ***files, uint8_t *count) {
    if (!mounted) return ESP_FAIL;

    *count = 0;
    *files = malloc(32 * sizeof(char *));

    DIR *dir = opendir("/sdcard/firmware");
    if (!dir) return ESP_FAIL;

    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (strstr(entry->d_name, ".bin")) {
            (*files)[*count] = strdup(entry->d_name);
            (*count)++;
            if (*count >= 32) break;
        }
    }
    closedir(dir);

    return ESP_OK;
}

esp_err_t sd_load_firmware(const char *filename) {
    // Triggered by web API or UI
    ESP_LOGI(TAG, "Loading firmware: %s", filename);
    return ESP_OK;
}

esp_err_t sd_save_firmware(const char *filename, uint8_t *data, size_t len) {
    if (!mounted) return ESP_FAIL;

    char path[128];
    snprintf(path, sizeof(path), "%s/firmware/%s", mount_point, filename);

    FILE *f = fopen(path, "wb");
    if (!f) return ESP_FAIL;

    size_t written = fwrite(data, 1, len, f);
    fclose(f);

    ESP_LOGI(TAG, "Saved %d bytes to %s", written, path);
    return (written == len) ? ESP_OK : ESP_FAIL;
}

const char *sd_get_mount_point(void) {
    return mount_point;
}
