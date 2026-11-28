#define _GNU_SOURCE
#include "attention.h"
#include "cJSON.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdio.h>

typedef struct {unsigned char ip[4];unsigned port;char fqdn[64];} setup_bridge_t;
static int revision;
static unsigned network_bridge_generation(void){return revision;}
static void setup_bridge_wipe(void *p,size_t n){memset(p,0,n);}
#define ESP_OK 0
#define HTTP_METHOD_POST 2
#define HTTP_METHOD_GET 1
#define esp_crt_bundle_attach ((void*)1)
#define strlcpy(dst,src,cap) snprintf((dst),(cap),"%s",(src))
static int network_attention_credentials(setup_bridge_t *cfg,char *token,size_t cap){
    *cfg=(setup_bridge_t){.ip={192,168,2,3},.port=9443,.fqdn="pet.test"};
    strlcpy(token,"fixture",cap);return ESP_OK;
}
typedef struct {const char *url,*common_name;void *crt_bundle_attach;int timeout_ms,disable_auto_redirect,max_authorization_retries,method,buffer_size;} esp_http_client_config_t;
typedef void *esp_http_client_handle_t;
static int expected_method,status=200,required_headers,claimed_length,short_read;
static const char *response;
static esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t *c){
    assert(!strcmp(c->url,"https://192.168.2.3:9443/pocket/attention"));
    assert(!strcmp(c->common_name,"pet.test")&&c->crt_bundle_attach&&c->disable_auto_redirect);
    assert(c->method==expected_method&&c->timeout_ms<=3000);required_headers=0;return (void*)1;
}
static int esp_http_client_set_header(void *c,const char *k,const char *v){
    if(!strcmp(k,"Host")){assert(!strcmp(v,"192.168.2.3:9443"));required_headers|=1;}
    else if(!strcmp(k,"Authorization")){assert(!strcmp(v,"Bearer fixture"));required_headers|=2;}
    else{assert(!strcmp(k,"X-Pocket-Dismiss")&&strlen(v)==64);required_headers|=4;}
    return 0;
}
static int esp_http_client_open(void *c,int n){assert(!n&&required_headers==(expected_method==HTTP_METHOD_GET?3:7));return 0;}
static int esp_http_client_fetch_headers(void *c){return claimed_length?claimed_length:(int)strlen(response);}
static int esp_http_client_get_status_code(void *c){return status;}
static int esp_http_client_read_response(void *c,char *body,int n){memcpy(body,response,n);return n-short_read;}
static int esp_http_client_cleanup(void *c){return 0;}
#include "attention-production.inc"
int main(void){
    pet_message_t msg={0};int observed=0;
    char id[65];memset(id,'a',64);id[64]=0;
    char json[512];snprintf(json,sizeof(json),"{\"session\":\"My chat\",\"message\":{\"kind\":\"question\",\"text\":\"Which one?\",\"receipt\":\"%s\"}}",id);
    response=json;expected_method=HTTP_METHOD_GET;assert(exchange("",&msg,&observed));assert(msg.question&&!strcmp(msg.receipt,id)&&!strcmp(msg.body,"Which one?"));
    expected_method=HTTP_METHOD_POST;response="{\"session\":\"My chat\",\"message\":null}";memset(&msg,0,sizeof(msg));
    assert(exchange(id,&msg,&observed)&&!msg.receipt[0]);expected_method=HTTP_METHOD_GET;
    short_read=1;assert(!exchange("",&msg,&observed));short_read=0;
    claimed_length=4097;assert(!exchange("",&msg,&observed));claimed_length=0;
    status=401;assert(!exchange("",&msg,&observed)&&observed==401);status=200;
    response="{\"session\":\"My chat\",\"message\":{\"kind\":\"start_mic\"}}";assert(!exchange("",&msg,&observed));
    response="{\"session\":\"My chat\"}";assert(!exchange("",&msg,&observed));
    assert(network_bridge_generation()==0);
    puts("PASS production inbox client: LAN Host, certificate hostname, bounded body, authenticated fetch/dismiss, stale and malformed responses");
}
