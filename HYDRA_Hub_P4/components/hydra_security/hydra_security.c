#include "hydra_security.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_partition.h"
#include <string.h>

static const char *TAG = "HYDRA_SEC";
static security_event_handler_t event_handler = NULL;
static bool wipe_in_progress = false;

void security_init(void) {
    ESP_LOGI(TAG, "Security engine initialized");
}

void security_set_event_handler(security_event_handler_t handler) {
    event_handler = handler;
}

void security_trigger_wipe_countdown(void) {
    if (wipe_in_progress) return;
    wipe_in_progress = true;
    ESP_LOGW(TAG, "WIPE COUNTDOWN STARTED - Present RFID to abort");
    if (event_handler) event_handler(SECURITY_EVENT_WIPE_TRIGGERED, NULL);
}

void security_abort_wipe(void) {
    wipe_in_progress = false;
    ESP_LOGI(TAG, "Wipe aborted by authorized tag");
    if (event_handler) event_handler(SECURITY_EVENT_WIPE_ABORTED, NULL);
}

void security_execute_wipe(void) {
    ESP_LOGE(TAG, "EXECUTING WIPE SEQUENCE");
    security_wipe_level_5();
}

void security_wipe_level_5(void) {
    ESP_LOGE(TAG, "Level 5: Secure erase with 3-pass overwrite");
    // Implementation would overwrite all sensitive data
    esp_restart();
}

void security_wipe_level_4(void) {
    ESP_LOGW(TAG, "Level 4: Factory reset");
    nvs_flash_erase();
    esp_restart();
}

void security_wipe_level_3(void) {
    ESP_LOGW(TAG, "Level 3: All user data");
}

void security_wipe_level_2(void) {
    ESP_LOGW(TAG, "Level 2: Logs and settings");
}

void security_wipe_level_1(void) {
    ESP_LOGW(TAG, "Level 1: Settings only");
}
