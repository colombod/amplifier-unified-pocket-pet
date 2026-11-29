#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"
#include "tailtiny.h"
typedef struct {
    bool verified, http_complete;
    int tls_error,http_status;
    uint32_t verify_flags;
    unsigned response_bytes;
} tailnet_tls_result_t;
/* A verified TLS session over a caller-owned, connected, nonblocking socket.
 * Serialize all operations. The TCP owner keeps fd open until stream_close.
 * Read/write perform one mbedTLS operation and return its byte count or error.
 * On WANT_READ/WANT_WRITE retry with the same buffer and length, bounded by
 * the operation deadline. A fatal TLS error ends the stream. */
typedef struct pet_tls_stream pet_tls_stream_t;
esp_err_t pet_tls_stream_open(int fd, const char *hostname, uint64_t deadline_ms,
    tailtiny_cancel_fn cancel, void *arg, tailnet_tls_result_t *status, pet_tls_stream_t **stream);
int pet_tls_stream_read(pet_tls_stream_t *stream, unsigned char *buffer, size_t length);
int pet_tls_stream_write(pet_tls_stream_t *stream, const unsigned char *buffer, size_t length);
void pet_tls_stream_close(pet_tls_stream_t *stream);

/* Caller supplies a nonblocking fd and keeps request bytes immutable until return.
 * Borrowed fd and request remain owned by the caller until return. Request is
 * 1..255 bytes; no logging or credential selection. Verified chain/host/clock,
 * bounded response, cancellation/deadline and nonblocking cleanup are mandatory. */
esp_err_t pet_tls_exchange_http(int borrowed_fd,const char *host,uint16_t port,
    const char *request,size_t request_bytes,uint64_t deadline_ms,
    tailtiny_cancel_fn cancel,void *arg,void (*http_stage)(void *),tailnet_tls_result_t *out);