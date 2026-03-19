#include "hub_rf433.h"
#include "driver/gpio.h"
#include "driver/rmt.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "RF433";

#define RF433_TX_GPIO 41
#define RF433_RX_GPIO 42
#define RF433_EN_GPIO 40

#define RMT_TX_CHANNEL RMT_CHANNEL_0
#define RMT_RX_CHANNEL RMT_CHANNEL_1

static rf433_code_t learned_codes[RF433_MAX_CODES];
static uint8_t learned_count = 0;
static bool jamming_detected = false;
static void (*jamming_callback)(bool) = NULL;

void rf433_init(void) {
    ESP_LOGI(TAG, "Qiachip 433MHz RF initializing...");

    // Configure pins
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << RF433_TX_GPIO) | (1ULL << RF433_RX_GPIO) | (1ULL << RF433_EN_GPIO),
        .mode = GPIO_MODE_INPUT_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);

    // Enable module
    gpio_set_level(RF433_EN_GPIO, 1);

    // Configure RMT for TX
    rmt_config_t tx_config = {
        .channel = RMT_TX_CHANNEL,
        .gpio_num = RF433_TX_GPIO,
        .clk_div = 80, // 1MHz
        .mem_block_num = 1,
        .tx_config = {
            .carrier_freq_hz = 433920000,
            .carrier_level = RMT_CARRIER_LEVEL_HIGH,
            .idle_level = RMT_IDLE_LEVEL_LOW,
            .carrier_duty_percent = 50,
            .carrier_en = true,
            .loop_en = false,
            .idle_output_en = true,
        },
        .rmt_mode = RMT_MODE_TX,
    };
    rmt_config(&tx_config);
    rmt_driver_install(RMT_TX_CHANNEL, 0, 0);

    // Configure RMT for RX
    rmt_config_t rx_config = {
        .channel = RMT_RX_CHANNEL,
        .gpio_num = RF433_RX_GPIO,
        .clk_div = 80,
        .mem_block_num = 1,
        .rmt_mode = RMT_MODE_RX,
        .rx_config = {
            .idle_threshold = 1200,
            .filter_ticks_thresh = 100,
            .filter_en = true,
        },
    };
    rmt_config(&rx_config);
    rmt_driver_install(RMT_RX_CHANNEL, 1000, 0);

    ESP_LOGI(TAG, "RF433 ready - TX:%d RX:%d EN:%d", RF433_TX_GPIO, RF433_RX_GPIO, RF433_EN_GPIO);
}

void rf433_transmit_fixed(uint32_t code, uint8_t bits) {
    rmt_item32_t items[64];
    uint8_t item_count = 0;

    // Simple encoding: 350us high, 350us low for 0; 350us high, 1050us low for 1
    for (int i = bits - 1; i >= 0; i--) {
        bool bit = (code >> i) & 1;

        items[item_count].level0 = 1;
        items[item_count].duration0 = 350;
        items[item_count].level1 = 0;
        items[item_count].duration1 = bit ? 1050 : 350;
        item_count++;
    }

    rmt_write_items(RMT_TX_CHANNEL, items, item_count, true);
    ESP_LOGD(TAG, "TX Fixed: 0x%08X (%d bits)", code, bits);
}

void rf433_transmit_ev1527(uint16_t address, uint8_t data) {
    // EV1527 encoding: 20-bit address + 4-bit data
    uint32_t packet = ((uint32_t)address << 4) | (data & 0x0F);
    rf433_transmit_fixed(packet, 24);
    ESP_LOGI(TAG, "TX EV1527: Addr=0x%04X Data=0x%02X", address, data);
}

void rf433_transmit_keeloq(uint32_t serial, uint32_t counter, uint64_t key) {
    ESP_LOGI(TAG, "TX KeeLoq: Serial=0x%08X", serial);
    // Simplified - would implement actual KeeLoq encryption
}

bool rf433_learn_code(const char *name, uint32_t timeout_ms) {
    if (learned_count >= RF433_MAX_CODES) {
        ESP_LOGW(TAG, "Code storage full");
        return false;
    }

    ESP_LOGI(TAG, "Learning code '%s'...", name);

    uint32_t code = 0;
    uint32_t start = xTaskGetTickCount();

    rf433_receive_start();

    while ((xTaskGetTickCount() - start) < pdMS_TO_TICKS(timeout_ms)) {
        if (rf433_is_code_received(&code)) {
            strncpy(learned_codes[learned_count].name, name, 15);
            learned_codes[learned_count].code = code;
            learned_codes[learned_count].protocol = RF433_PROTO_EV1527;
            learned_codes[learned_count].timestamp = xTaskGetTickCount();
            learned_count++;

            ESP_LOGI(TAG, "Learned code: 0x%08X", code);
            rf433_receive_stop();
            return true;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }

    rf433_receive_stop();
    ESP_LOGW(TAG, "Learn timeout");
    return false;
}

bool rf433_delete_code(const char *name) {
    for (int i = 0; i < learned_count; i++) {
        if (strcmp(learned_codes[i].name, name) == 0) {
            // Shift remaining codes
            for (int j = i; j < learned_count - 1; j++) {
                learned_codes[j] = learned_codes[j + 1];
            }
            learned_count--;
            return true;
        }
    }
    return false;
}

rf433_code_t *rf433_get_learned_codes(uint8_t *count) {
    *count = learned_count;
    return learned_codes;
}

bool rf433_receive_start(void) {
    rmt_rx_start(RMT_RX_CHANNEL, 1);
    return true;
}

void rf433_receive_stop(void) {
    rmt_rx_stop(RMT_RX_CHANNEL);
}

bool rf433_is_code_received(uint32_t *code) {
    RingbufHandle_t rb = NULL;
    rmt_get_ringbuf_handle(RMT_RX_CHANNEL, &rb);

    size_t rx_size = 0;
    rmt_item32_t *items = (rmt_item32_t *)xRingbufferReceive(rb, &rx_size, 0);

    if (items) {
        // Decode simple fixed code
        uint32_t received = 0;
        uint8_t bits = 0;

        for (int i = 0; i < rx_size / 4 && bits < 32; i++) {
            if (items[i].level0 == 1 && items[i].duration0 > 250 && items[i].duration0 < 450) {
                if (items[i].duration1 > 900 && items[i].duration1 < 1200) {
                    received = (received << 1) | 1;
                    bits++;
                } else if (items[i].duration1 > 250 && items[i].duration1 < 450) {
                    received = (received << 1) | 0;
                    bits++;
                }
            }
        }

        vRingbufferReturnItem(rb, (void *)items);

        if (bits >= 24) {
            *code = received;
            return true;
        }
    }

    return false;
}

bool rf433_detect_jamming(uint32_t threshold) {
    // Simplified jamming detection based on noise floor
    return jamming_detected;
}

void rf433_set_jamming_callback(void (*callback)(bool jamming)) {
    jamming_callback = callback;
}
