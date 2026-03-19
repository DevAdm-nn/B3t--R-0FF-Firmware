#pragma once

#include <stdint.h>
#include <stdbool.h>

#define NODE_MAX_COUNT 3

typedef struct {
    uint8_t id;
    char name[16];
    bool online;
    uint32_t last_heartbeat;
    uint8_t rssi;
    uint32_t packets_sent;
    uint32_t packets_received;
} node_info_t;

void hub_node_manager_init(void);
bool node_send_command(uint8_t node_id, uint8_t cmd, uint8_t *data, uint8_t len);
bool node_get_info(uint8_t node_id, node_info_t *info);
int node_get_all_online(node_info_t *nodes, int max_count);
void node_set_heartbeat_callback(void (*callback)(uint8_t node_id));
