#pragma once
#include <stdbool.h>
bool device_audio_acquire(void);
void device_audio_release(void);
bool device_power_claim(void);
void device_power_release(void);
