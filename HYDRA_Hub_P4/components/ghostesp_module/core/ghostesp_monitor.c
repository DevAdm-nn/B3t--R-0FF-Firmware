#include "ghostesp_module.h"
#include "esp_wifi.h"
#include "esp_log.h"

#define TAG "GHOSTESP_MONITOR"

static void (*packet_callback)(uint8_t *data, uint16_t len) = NULL;

static void wifi_promiscuous_handler(void *buf, wifi_promiscuous_pkt_type_t type) {
    if (!packet_callback) return;

    wifi_promiscuous_pkt_t *pkt = (wifi_promiscuous_pkt_t *)buf;
    packet_callback(pkt->payload, pkt->rx_ctrl.sig_len);
}

bool ghostesp_start_packet_monitor(void (*packet_handler)(uint8_t *data, uint16_t len)) {
    ESP_LOGI(TAG, "Packet monitor starting...");
    packet_callback = packet_handler;

    esp_wifi_set_promiscuous(true);
    esp_wifi_set_promiscuous_rx_cb(wifi_promiscuous_handler);

    return true;
}

void ghostesp_stop_packet_monitor(void) {
    esp_wifi_set_promiscuous(false);
    packet_callback = NULL;
    ESP_LOGI(TAG, "Packet monitor stopped");
}
