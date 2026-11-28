#pragma once
#include <stdbool.h>
#include <stdint.h>

/* 20 ms frames of 24 kHz mono PCM. Templates contain quantized filterbank
 * envelopes only. The ESP and offline acoustic test compile the same engine. */
enum { WAKE_PCM = 480, WAKE_BANDS = 16, WAKE_FRAMES = 100, WAKE_EXAMPLES = 3 };
typedef struct { uint8_t length; int8_t band[WAKE_FRAMES][WAKE_BANDS]; } wake_example_t;
typedef struct {
    wake_example_t phrase;
    float noise, minimum;
    unsigned window_frames;
    unsigned quiet, voiced, discard;
} wake_capture_t;
void wake_dsp_init(void);
/* A true result leaves a complete isolated utterance in phrase until the next feed. */
bool wake_feed(wake_capture_t *cap,const int16_t *pcm);
unsigned wake_distance(const wake_example_t *a,const wake_example_t *b);
bool wake_matches(const wake_example_t *a,const wake_example_t *b);
bool wake_recognized(const wake_example_t templates[WAKE_EXAMPLES],const wake_example_t *utterance);
