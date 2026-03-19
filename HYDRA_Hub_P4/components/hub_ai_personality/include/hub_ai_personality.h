#pragma once

#include <stdint.h>

typedef enum {
    KNOWLEDGE_GENERAL = 0,
    KNOWLEDGE_TECHNICAL = 1,
    KNOWLEDGE_SECURITY = 2,
} knowledge_type_t;

void ai_personality_init(void);
void ai_learn_from_interaction(const char *input, const char *response, knowledge_type_t type);
void ai_personality_process_input(const char *input, char *response, size_t resp_len);
const char *ai_get_emotional_state(void);
void ai_set_emotional_state(const char *state);
