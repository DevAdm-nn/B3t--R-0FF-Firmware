#include "ghostesp_module.h"
#include "esp_log.h"

#define TAG "GHOSTESP_BLE"

bool ghostesp_ble_spam_airpods(void) {
    ESP_LOGI(TAG, "BLE Spam: AirPods mode");
    // Would use NimBLE to send AirPods pop-up packets
    return true;
}

bool ghostesp_ble_spam_samsung(void) {
    ESP_LOGI(TAG, "BLE Spam: Samsung Buds mode");
    return true;
}

bool ghostesp_ble_spam_windows(void) {
    ESP_LOGI(TAG, "BLE Spam: Windows Swift Pair mode");
    return true;
}

void ghostesp_ble_stop(void) {
    ESP_LOGI(TAG, "BLE stopped");
}
