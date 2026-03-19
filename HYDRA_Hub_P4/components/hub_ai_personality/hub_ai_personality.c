#include "hub_ai_personality.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "AI";
static char emotional_state[32] = "neutral";

void ai_personality_init(void) {
    ESP_LOGI(TAG, "AI Personality initialized");
    ESP_LOGI(TAG, "State: %s", emotional_state);
}

void ai_learn_from_interaction(const char *input, const char *response, knowledge_type_t type) {
    ESP_LOGD(TAG, "Learning: %s -> %s (type:%d)", input, response, type);
}

void ai_personality_process_input(const char *input, char *response, size_t resp_len) {
    // Simple response generation
    if (strstr(input, "radar")) {
        snprintf(response, resp_len, "Radar is monitoring. Present RFID tag to ARM security.");
    } else if (strstr(input, "firmware")) {
        snprintf(response, resp_len, "Insert SD card with .bin file to load firmware.");
    } else if (strstr(input, "security")) {
        snprintf(response, resp_len, "Security is currently %s.", 
                 strcmp(emotional_state, "armed") == 0 ? "ARMED" : "DISARMED");
    } else {
        snprintf(response, resp_len, "Understood. HYDRA Hub is operational.");
    }
}

const char *ai_get_emotional_state(void) {
    return emotional_state;
}

void ai_set_emotional_state(const char *state) {
    strncpy(emotional_state, state, 31);
}
