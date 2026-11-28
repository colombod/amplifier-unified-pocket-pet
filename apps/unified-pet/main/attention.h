#pragma once
#include <stdbool.h>
typedef struct { char receipt[65], session[161], body[1601]; bool question; } pet_message_t;
void attention_init(void);
void attention_allow(bool allowed);
bool attention_pending(void);
bool attention_copy(pet_message_t *out);
void attention_dismiss(const char *receipt);

bool attention_capable(void);
bool attention_same(const char *receipt);
