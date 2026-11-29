#include "device_activity.h"
#include "audio_test.h"
#include "live_voice.h"
#include <stdatomic.h>

static atomic_int owner; /* 0 idle, 2 audio, 3 shutdown */
bool device_audio_acquire(void) {
    audio_test_reap_finished();live_voice_reap_finished();
    int expected=0;return atomic_compare_exchange_strong(&owner,&expected,2);
}
void device_audio_release(void) {int expected=2;atomic_compare_exchange_strong(&owner,&expected,0);}
bool device_power_claim(void) {
    int expected=0;return atomic_compare_exchange_strong(&owner,&expected,3);
}
void device_power_release(void) {
    int expected=3;atomic_compare_exchange_strong(&owner,&expected,0);
}
