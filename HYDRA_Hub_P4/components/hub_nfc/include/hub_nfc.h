#pragma once

#include <stdint.h>
#include <stdbool.h>

#define NFC_UID_MAX_LEN 10
#define NFC_MASTER_UID {0xDE, 0xAD, 0xBE, 0xEF, 0xCA, 0xFE, 0x00}

typedef enum {
    NFC_ACCESS_NONE = 0,
    NFC_ACCESS_USER = 1,
    NFC_ACCESS_ADMIN = 2,
    NFC_ACCESS_EMERGENCY = 3,
} nfc_access_level_t;

typedef struct {
    uint8_t uid[NFC_UID_MAX_LEN];
    uint8_t uid_len;
    nfc_access_level_t access;
} nfc_tag_t;

void nfc_init(void);
void nfc_set_event_handler(void (*handler)(int event, void *data));

// Tag operations
bool nfc_read_tag(nfc_tag_t *tag);
bool nfc_verify_admin_tag(void);
bool nfc_verify_emergency_tag(uint8_t *uid);
bool nfc_is_tag_present(void);

// Failsafe
void nfc_failsafe_arm(void);
void nfc_failsafe_abort(uint8_t *uid, uint8_t uid_len);
void nfc_trigger_emergency_override(uint8_t *master_uid, uint8_t len);

// Feedback
void nfc_beep(uint8_t count);
void nfc_led(bool on);

// Stored tags
bool nfc_add_authorized_tag(uint8_t *uid, uint8_t len, nfc_access_level_t level);
bool nfc_remove_authorized_tag(uint8_t *uid, uint8_t len);
