#pragma once

#include <stdint.h>
#include <stdbool.h>

#define RF433_MAX_CODES 32

typedef enum {
    RF433_PROTO_FIXED,
    RF433_PROTO_EV1527,
    RF433_PROTO_KEELOQ,
} rf433_protocol_t;

typedef struct {
    char name[16];
    uint32_t code;
    rf433_protocol_t protocol;
    uint32_t timestamp;
} rf433_code_t;

void rf433_init(void);

// Transmission
void rf433_transmit_fixed(uint32_t code, uint8_t bits);
void rf433_transmit_ev1527(uint16_t address, uint8_t data);
void rf433_transmit_keeloq(uint32_t serial, uint32_t counter, uint64_t key);

// Learning
bool rf433_learn_code(const char *name, uint32_t timeout_ms);
bool rf433_delete_code(const char *name);
rf433_code_t *rf433_get_learned_codes(uint8_t *count);

// Reception
bool rf433_receive_start(void);
void rf433_receive_stop(void);
bool rf433_is_code_received(uint32_t *code);

// Jamming detection
bool rf433_detect_jamming(uint32_t threshold);
void rf433_set_jamming_callback(void (*callback)(bool jamming));
