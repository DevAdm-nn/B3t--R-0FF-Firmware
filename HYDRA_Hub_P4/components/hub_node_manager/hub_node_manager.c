#include "hub_node_manager.h"
#include "hydra_protocol.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "NODE";
static node_info_t nodes[NODE_MAX_COUNT];

void hub_node_manager_init(void) {
    ESP_LOGI(TAG, "Node Manager initializing...");

    // Initialize 3 UART nodes
    for (int i = 0; i < NODE_MAX_COUNT; i++) {
        nodes[i].id = i + 1;
        snprintf(nodes[i].name, 16, "Node-%d", i + 1);
        nodes[i].online = false;
        nodes[i].last_heartbeat = 0;
        nodes[i].rssi = 0;
    }

    ESP_LOGI(TAG, "%d nodes configured", NODE_MAX_COUNT);
}

bool node_send_command(uint8_t node_id, uint8_t cmd, uint8_t *data, uint8_t len) {
    if (node_id < 1 || node_id > NODE_MAX_COUNT) return false;

    ESP_LOGI(TAG, "Sending cmd 0x%02X to Node-%d", cmd, node_id);

    // Send via HYDRA protocol
    hydra_send_command(node_id, cmd, data, len);

    nodes[node_id - 1].packets_sent++;
    return true;
}

bool node_get_info(uint8_t node_id, node_info_t *info) {
    if (node_id < 1 || node_id > NODE_MAX_COUNT) return false;

    memcpy(info, &nodes[node_id - 1], sizeof(node_info_t));
    return true;
}

int node_get_all_online(node_info_t *out_nodes, int max_count) {
    int count = 0;
    for (int i = 0; i < NODE_MAX_COUNT && count < max_count; i++) {
        if (nodes[i].online) {
            memcpy(&out_nodes[count], &nodes[i], sizeof(node_info_t));
            count++;
        }
    }
    return count;
}

void node_set_heartbeat_callback(void (*callback)(uint8_t node_id)) {
    // Set callback for heartbeat reception
}
