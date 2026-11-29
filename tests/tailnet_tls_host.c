#include "tailnet_tls.h"
#include "esp_timer.h"
#include "esp_crt_bundle.h"
#include "mbedtls/x509_crt.h"
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
static const char *ca_path;
static mbedtls_x509_crt ca;
esp_err_t esp_crt_bundle_attach(mbedtls_ssl_config *cfg) {
    int e=mbedtls_x509_crt_parse_file(&ca,ca_path);
    if(e)return ESP_FAIL;
    mbedtls_ssl_conf_ca_chain(cfg,&ca,NULL);return ESP_OK;
}
static bool cancel(void *arg) {
    int64_t *after=arg;return *after&&esp_timer_get_time()>=*after;
}
/* Exercise the same session after open returns, over many audio-sized blocks.
 * Each block makes a full round trip before the next one is sent. */
static int stream_roundtrip(int fd, const char *host, uint64_t until,
        int64_t *cancel_at, int blocks, tailnet_tls_result_t *status) {
    pet_tls_stream_t *stream = NULL;
    int result = pet_tls_stream_open(fd, host, until, cancel, cancel_at, status, &stream);
    if (result != ESP_OK) return stream ? ESP_ERR_INVALID_STATE : result;
    unsigned char block[960];
    for (int seq=0; seq<blocks; ++seq) {
        for (size_t i=0; i<sizeof(block); ++i) block[i]=(unsigned char)(seq+i);
        for (int receive=0; receive<=1; ++receive) {
            size_t pos=0;
            while (pos<sizeof(block)) {
                if ((uint64_t)esp_timer_get_time()/1000 >= until) {
                    result=ESP_ERR_TIMEOUT; goto done;
                }
                int rc=receive ? pet_tls_stream_read(stream,block+pos,sizeof(block)-pos)
                               : pet_tls_stream_write(stream,block+pos,sizeof(block)-pos);
                if (rc==MBEDTLS_ERR_SSL_WANT_READ || rc==MBEDTLS_ERR_SSL_WANT_WRITE) {
                    usleep(1000); continue;
                }
                if (rc<=0) {result=ESP_FAIL; goto done;}
                pos+=(size_t)rc;
            }
        }
        for (size_t i=0; i<sizeof(block); ++i)
            if (block[i]!=(unsigned char)(255-(unsigned char)(seq+i))) {
                result=ESP_ERR_INVALID_RESPONSE; goto done;
            }
        status->response_bytes+=sizeof(block);
    }
done:
    pet_tls_stream_close(stream);
    return result;
}
int main(int argc,char **argv) {
    if(argc!=6 && argc!=8)return 2;
    int fd=atoi(argv[1]);ca_path=argv[2];
    int flags=fcntl(fd,F_GETFL,0);if(flags<0||fcntl(fd,F_SETFL,flags|O_NONBLOCK)<0)return 3;
    mbedtls_x509_crt_init(&ca);
    int64_t end=esp_timer_get_time()+(int64_t)atoi(argv[4])*1000;
    int64_t cancel_at=atoi(argv[5])?esp_timer_get_time()+(int64_t)atoi(argv[5])*1000:0;
    tailnet_tls_result_t s;
    unsigned char request[256],original[256];
    memset(request,'Q',sizeof(request));memcpy(original,request,sizeof(request));
    int64_t started=esp_timer_get_time();
    int e;
    if(argc==8 && !strcmp(argv[6],"stream")) {
        e=stream_roundtrip(fd,argv[3],(uint64_t)end/1000,&cancel_at,atoi(argv[7]),&s);
    } else if(argc==8) {
        if(strcmp(argv[6],"exchange"))return 4;
        int length=atoi(argv[7]);
        e=pet_tls_exchange_http(fd,argv[3],8941,
            length<0?NULL:(const char *)request,length<0?1:(size_t)length,
            (uint64_t)end/1000,cancel,&cancel_at,NULL,&s);
    } else e=tailnet_tls_probe(fd,argv[3],8941,(uint64_t)end/1000,cancel,&cancel_at,NULL,&s);
    int64_t elapsed=esp_timer_get_time()-started;
    printf("{\"result\":%d,\"verified\":%d,\"http\":%d,\"status\":%d,\"tls_error\":%d,\"verify_flags\":%u,\"bytes\":%u,"
           "\"elapsed_us\":%lld,\"fd_open\":%d,\"request_unchanged\":%d}\n",
        e,s.verified,s.http_complete,s.http_status,s.tls_error,s.verify_flags,s.response_bytes,
        (long long)elapsed,fcntl(fd,F_GETFD)>=0,!memcmp(request,original,sizeof(request)));
    mbedtls_x509_crt_free(&ca);return 0;
}