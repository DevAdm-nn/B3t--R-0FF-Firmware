#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

// HYDRA Protocol - AES-256-GCM encrypted node communication

#define HYDRA_MAX_PAYLOAD_SIZE 1024
#define HYDRA_HEADER_MAGIC 0x4859  // "HY"

typedef enum {
    HYDRA_CMD_STATUS = 0x01,
    HYDRA_CMD_CONTROL = 0x02,
    HYDRA_CMD_DATA = 0x03,
    HYDRA_CMD_AUTH = 0x04,
    HYDRA_CMD_WIPE = 0xFF,
} hydra_command_t;

typedef struct {
    uint16_t magic;
    uint16_t version;
    uint32_t sequence;
    uint8_t command;
    uint16_t payload_len;
    uint8_t iv[12];
    uint8_t tag[16];
} __attribute__((packed)) hydra_header_t;

typedef struct {
    uint8_t node_id[8];
    uint8_t session_key[32];
    uint32_t last_seen;
    bool authenticated;
} hydra_node_t;

esp_err_t hydra_protocol_init(void);
esp_err_t hydra_encrypt_packet(uint8_t *payload, size_t len, uint8_t *output, size_t *out_len);
esp_err_t hydra_decrypt_packet(uint8_t *data, size_t len, uint8_t *output, size_t *out_len);
esp_err_t hydra_node_authenticate(const uint8_t *node_id, const uint8_t *challenge);
void hydra_send_command(uint8_t node_id, hydra_command_t cmd, const uint8_t *data, size_t len);
