#include "hub_nfc.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "NFC";

#define PN532_I2C_ADDR 0x24
#define I2C_MASTER_NUM I2C_NUM_0

#define PN532_COMMAND_GETFIRMWAREVERSION 0x02
#define PN532_COMMAND_SAMCONFIGURATION   0x14
#define PN532_COMMAND_INLISTPASSIVETARGET 0x4A

static void (*event_handler)(int event, void *data) = NULL;
static bool armed = false;

static const uint8_t master_uid[] = NFC_MASTER_UID;
static uint8_t authorized_tags[10][8]; // Store up to 10 tags
static uint8_t authorized_count = 0;

static esp_err_t pn532_write_command(uint8_t *cmd, uint8_t len) {
    uint8_t buffer[len + 2];
    buffer[0] = 0x00; // I2C write preamble
    memcpy(buffer + 1, cmd, len);

    i2c_cmd_handle_t i2c_cmd = i2c_cmd_link_create();
    i2c_master_start(i2c_cmd);
    i2c_master_write_byte(i2c_cmd, (PN532_I2C_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write(i2c_cmd, buffer, len + 1, true);
    i2c_master_stop(i2c_cmd);
    esp_err_t ret = i2c_master_cmd_begin(I2C_MASTER_NUM, i2c_cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(i2c_cmd);

    return ret;
}

static esp_err_t pn532_read_response(uint8_t *buf, uint8_t len) {
    i2c_cmd_handle_t i2c_cmd = i2c_cmd_link_create();
    i2c_master_start(i2c_cmd);
    i2c_master_write_byte(i2c_cmd, (PN532_I2C_ADDR << 1) | I2C_MASTER_READ, true);
    i2c_master_read(i2c_cmd, buf, len, I2C_MASTER_LAST_NACK);
    i2c_master_stop(i2c_cmd);
    esp_err_t ret = i2c_master_cmd_begin(I2C_MASTER_NUM, i2c_cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(i2c_cmd);

    return ret;
}

static void pn532_sam_config(void) {
    uint8_t cmd[] = {
        0x00, // Preamble
        0x00, // Start code
        0xFF,
        0x05, // Length
        0xFB, // LCS
        PN532_COMMAND_SAMCONFIGURATION,
        0x01, // Normal mode
        0x14, // Timeout
        0x01, // Use IRQ
        0x00  // Checksum
    };
    pn532_write_command(cmd, sizeof(cmd));
    vTaskDelay(pdMS_TO_TICKS(100));
}

void nfc_init(void) {
    ESP_LOGI(TAG, "PN532 NFC/RFID initializing...");

    vTaskDelay(pdMS_TO_TICKS(100));
    pn532_sam_config();

    ESP_LOGI(TAG, "NFC ready - Master UID: DE:AD:BE:EF:CA:FE:00");
}

void nfc_set_event_handler(void (*handler)(int event, void *data)) {
    event_handler = handler;
}

bool nfc_read_tag(nfc_tag_t *tag) {
    // Simplified - would read actual tag from PN532
    // Send InListPassiveTarget command
    uint8_t cmd[] = {
        0x00, 0x00, 0xFF, 0x04, 0xFC,
        PN532_COMMAND_INLISTPASSIVETARGET,
        0x01, // Max 1 target
        0x00, // 106 kbps Type A
        0x00
    };

    if (pn532_write_command(cmd, sizeof(cmd)) != ESP_OK) {
        return false;
    }

    vTaskDelay(pdMS_TO_TICKS(50));

    uint8_t resp[32];
    if (pn532_read_response(resp, 20) == ESP_OK && resp[5] == 0x01) {
        // Tag detected
        tag->uid_len = resp[12];
        if (tag->uid_len > NFC_UID_MAX_LEN) tag->uid_len = NFC_UID_MAX_LEN;
        memcpy(tag->uid, &resp[13], tag->uid_len);

        // Check if emergency master
        if (tag->uid_len == 7 && memcmp(tag->uid, master_uid, 7) == 0) {
            tag->access = NFC_ACCESS_EMERGENCY;
        } else {
            tag->access = NFC_ACCESS_ADMIN;
        }

        return true;
    }

    return false;
}

bool nfc_verify_admin_tag(void) {
    nfc_tag_t tag;
    if (nfc_read_tag(&tag)) {
        return (tag.access == NFC_ACCESS_ADMIN || tag.access == NFC_ACCESS_EMERGENCY);
    }
    return false;
}

bool nfc_verify_emergency_tag(uint8_t *uid) {
    return (memcmp(uid, master_uid, 7) == 0);
}

bool nfc_is_tag_present(void) {
    nfc_tag_t tag;
    return nfc_read_tag(&tag);
}

void nfc_failsafe_arm(void) {
    armed = true;
    ESP_LOGI(TAG, "Failsafe ARMED");
}

void nfc_failsafe_abort(uint8_t *uid, uint8_t uid_len) {
    ESP_LOGI(TAG, "Wipe aborted via NFC");
    if (event_handler) event_handler(2, NULL); // WIPE_ABORTED
}

void nfc_trigger_emergency_override(uint8_t *master_uid, uint8_t len) {
    if (len == 7 && memcmp(master_uid, master_uid, 7) == 0) {
        ESP_LOGI(TAG, "EMERGENCY OVERRIDE TRIGGERED");
        if (event_handler) event_handler(4, NULL); // EMERGENCY_OVERRIDE
    }
}

void nfc_beep(uint8_t count) {
    ESP_LOGI(TAG, "Beep x%d", count);
}

void nfc_led(bool on) {
    ESP_LOGI(TAG, "LED %s", on ? "ON" : "OFF");
}

bool nfc_add_authorized_tag(uint8_t *uid, uint8_t len, nfc_access_level_t level) {
    if (authorized_count >= 10) return false;
    memcpy(authorized_tags[authorized_count], uid, len);
    authorized_count++;
    return true;
}

bool nfc_remove_authorized_tag(uint8_t *uid, uint8_t len) {
    return true;
}
