#include "pet_tls.h"
#include "tailnet_http.h"
#include "esp_crt_bundle.h"
#include "esp_timer.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "mbedtls/ssl.h"
#include "mbedtls/net_sockets.h"
#include "mbedtls/platform_util.h"
#if !defined(MBEDTLS_HAVE_TIME_DATE) || !defined(MBEDTLS_SSL_SERVER_NAME_INDICATION)
#error "The native spike requires real certificate expiry and SNI support"
#endif
#include <errno.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
static int rng(void *ctx,unsigned char *out,size_t n) {(void)ctx;esp_fill_random(out,n);return 0;}
static int tx(void *ctx,const unsigned char *b,size_t n) {
    int r=send(*(int *)ctx,b,n,0);
    if(r>=0)return r;
    return errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR?MBEDTLS_ERR_SSL_WANT_WRITE:MBEDTLS_ERR_NET_SEND_FAILED;
}
static int rx(void *ctx,unsigned char *b,size_t n) {
    int r=recv(*(int *)ctx,b,n,0);
    if(r>=0)return r;
    return errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR?MBEDTLS_ERR_SSL_WANT_READ:MBEDTLS_ERR_NET_RECV_FAILED;
}
static bool stopped(uint64_t until,tailtiny_cancel_fn cancel,void *arg) {
    return (uint64_t)esp_timer_get_time()/1000>=until||(cancel&&cancel(arg));
}
static bool want(int r) {return r==MBEDTLS_ERR_SSL_WANT_READ||r==MBEDTLS_ERR_SSL_WANT_WRITE;}
struct pet_tls_stream {
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config config;
    int borrowed_fd;
};

void pet_tls_stream_close(pet_tls_stream_t *stream) {
    if (!stream) return;
    mbedtls_ssl_free(&stream->ssl);
    mbedtls_ssl_config_free(&stream->config);
    mbedtls_platform_zeroize(stream, sizeof(*stream));
    free(stream);
}

esp_err_t pet_tls_stream_open(int fd, const char *hostname, uint64_t deadline_ms,
    tailtiny_cancel_fn cancel, void *arg, tailnet_tls_result_t *status, pet_tls_stream_t **out) {
    if (!out) return ESP_ERR_INVALID_ARG;
    *out = NULL;
    if (!status) return ESP_ERR_INVALID_ARG;
    memset(status, 0, sizeof(*status));
    if (fd < 0 || !hostname || !*hostname || time(NULL) < 1760000000) return ESP_ERR_INVALID_ARG;
    pet_tls_stream_t *stream = calloc(1, sizeof(*stream));
    if (!stream) return ESP_ERR_NO_MEM;
    stream->borrowed_fd = fd;
    mbedtls_ssl_init(&stream->ssl);
    mbedtls_ssl_config_init(&stream->config);
    esp_err_t result = ESP_FAIL;
    int rc = mbedtls_ssl_config_defaults(&stream->config, MBEDTLS_SSL_IS_CLIENT,
        MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT);
    if (rc != 0) goto fail;
    mbedtls_ssl_conf_authmode(&stream->config, MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_rng(&stream->config, rng, NULL);
    if (esp_crt_bundle_attach(&stream->config) != ESP_OK) goto fail;
    rc = mbedtls_ssl_setup(&stream->ssl, &stream->config);
    if (rc != 0) goto fail;
    rc = mbedtls_ssl_set_hostname(&stream->ssl, hostname);
    if (rc != 0) goto fail;
    /* mbedTLS retains this pointer across calls, including after open returns. */
    mbedtls_ssl_set_bio(&stream->ssl, &stream->borrowed_fd, tx, rx, NULL);
    do {
        if (stopped(deadline_ms, cancel, arg)) { result = ESP_ERR_TIMEOUT; goto fail; }
        rc = mbedtls_ssl_handshake(&stream->ssl);
        if (want(rc)) vTaskDelay(pdMS_TO_TICKS(10));
    } while (want(rc));
    status->verify_flags = mbedtls_ssl_get_verify_result(&stream->ssl);
    if (rc != 0 || status->verify_flags) goto fail;
    if (stopped(deadline_ms, cancel, arg)) { result = ESP_ERR_TIMEOUT; goto fail; }
    status->verified = true;
    *out = stream;
    return ESP_OK;
fail:
    status->tls_error = rc < 0 && !want(rc) ? rc : 0;
    pet_tls_stream_close(stream);
    return result;
}

int pet_tls_stream_read(pet_tls_stream_t *stream, unsigned char *buffer, size_t length) {
    return mbedtls_ssl_read(&stream->ssl, buffer, length);
}

int pet_tls_stream_write(pet_tls_stream_t *stream, const unsigned char *buffer, size_t length) {
    return mbedtls_ssl_write(&stream->ssl, buffer, length);
}

esp_err_t pet_tls_exchange_http(int fd,const char *host,uint16_t port,
    const char *request,size_t request_bytes,uint64_t until,
    tailtiny_cancel_fn cancel,void *arg,void (*http_stage)(void *),tailnet_tls_result_t *out) {
    if(!out)return ESP_ERR_INVALID_ARG;
    memset(out,0,sizeof(*out));
    if(!port||!request||!request_bytes||request_bytes>255)return ESP_ERR_INVALID_ARG;
    pet_tls_stream_t *stream;
    esp_err_t result=pet_tls_stream_open(fd,host,until,cancel,arg,out,&stream);
    if(result!=ESP_OK)return result;
    char *response=malloc(4097);
    if(!response){pet_tls_stream_close(stream);return ESP_ERR_NO_MEM;}
    if(http_stage)http_stage(arg);
    result=ESP_FAIL;
    int rc=0;
    for(size_t sent=0;sent<request_bytes;) {
        if(stopped(until,cancel,arg)){result=ESP_ERR_TIMEOUT;goto cleanup;}
        rc=pet_tls_stream_write(stream,(const unsigned char *)request+sent,request_bytes-sent);
        if(rc>0)sent+=rc;
        else if(want(rc))vTaskDelay(pdMS_TO_TICKS(10));
        else goto cleanup;
    }
    size_t n=0;
    for(;;) {
        if(stopped(until,cancel,arg)){result=ESP_ERR_TIMEOUT;goto cleanup;}
        if(n==4096){result=ESP_ERR_INVALID_SIZE;goto cleanup;}
        rc=pet_tls_stream_read(stream,(unsigned char *)response+n,4096-n);
        if(want(rc)){vTaskDelay(pdMS_TO_TICKS(10));continue;}
        bool eof=rc==0||rc==MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY;
        if(rc<0&&!eof)goto cleanup;
        if(rc>0)n+=(size_t)rc;
        response[n]=0;out->response_bytes=n;
        tailnet_http_result_t h;
        if(!tailnet_http_parse(response,n,eof,&h)){result=ESP_ERR_INVALID_RESPONSE;goto cleanup;}
        out->http_status=h.status;
        if(h.complete){out->http_complete=true;result=ESP_OK;break;}
        if(eof){result=ESP_ERR_INVALID_RESPONSE;break;}
    }
cleanup:
    out->tls_error=rc<0&&!want(rc)?rc:0;
    mbedtls_platform_zeroize(response,4097);
    free(response);
    pet_tls_stream_close(stream);
    return result;
}
