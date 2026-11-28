#pragma once
#include <stdbool.h>
#include "esp_err.h"
typedef struct { bool busy; int volume; char message[112]; } audio_test_status_t;
esp_err_t audio_hardware_quiet(void);
/* Explicit-Talk preparation and irreversible per-turn amplifier inhibit.
 * Inhibit and the final PA-enable write share a GPIO-only critical section. */
void audio_stream_prepare(void);
void audio_stream_inhibit(void);
void audio_tests_init(void);
void audio_test_request(bool microphone);
/* Reclaim only a finished, suspended worker before releasing shared admission. */
void audio_test_reap_finished(void);
void audio_test_snapshot(audio_test_status_t *out);

void audio_test_set_volume(int percent);
void audio_test_save_volume(void);

/* One codec owner at a time. These are device-only, 24 kHz PCM16 mono streams.
 * Opening captures audio, so callers must first receive an explicit Talk action. */
typedef struct audio_session audio_session_t;
esp_err_t audio_stream_open(audio_session_t **out);
esp_err_t audio_stream_read(audio_session_t *session, void *pcm, unsigned bytes);
esp_err_t audio_stream_write(audio_session_t *session, void *pcm, unsigned bytes);
void audio_stream_close(audio_session_t *session);

esp_err_t audio_wake_open(audio_session_t **out);
void audio_wake_close(audio_session_t *session);
