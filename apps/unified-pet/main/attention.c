#include "attention.h"
#include "network.h"
#include "setup_tailscale.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_timer.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static SemaphoreHandle_t lock;
static TaskHandle_t task;
static atomic_bool allowed;
static bool capable;
static atomic_uint generation;
static pet_message_t shown;
static char dismiss[65];
static unsigned config_revision;
static void clear_if_changed(void){
    unsigned now=network_bridge_generation();
    if(now!=config_revision){memset(&shown,0,sizeof(shown));dismiss[0]=0;capable=false;config_revision=now;}
}
static bool receipt_ok(const char *s){return s&&strlen(s)==64&&strspn(s,"0123456789abcdef")==64;}
static bool decode(const char *data,size_t n,pet_message_t *out){
    cJSON *obj=setup_parse_json(data,n);
    if(!obj)return false;
    cJSON *session=cJSON_GetObjectItemCaseSensitive(obj,"session"),*msg=cJSON_GetObjectItemCaseSensitive(obj,"message");
    bool ok=cJSON_IsString(session)&&strlen(session->valuestring)<sizeof(out->session);
    if(ok&&!cJSON_IsNull(msg)){
        cJSON *id=cJSON_GetObjectItemCaseSensitive(msg,"receipt"),*text=cJSON_GetObjectItemCaseSensitive(msg,"text"),
            *kind=cJSON_GetObjectItemCaseSensitive(msg,"kind");
        ok=cJSON_IsString(id)&&receipt_ok(id->valuestring)&&cJSON_IsString(text)&&*text->valuestring&&
            strlen(text->valuestring)<sizeof(out->body)&&cJSON_IsString(kind)&&
            (!strcmp(kind->valuestring,"reply")||!strcmp(kind->valuestring,"question"));
        if(ok){strlcpy(out->receipt,id->valuestring,sizeof(out->receipt));strlcpy(out->body,text->valuestring,sizeof(out->body));
            strlcpy(out->session,session->valuestring,sizeof(out->session));out->question=!strcmp(kind->valuestring,"question");}
    }
    cJSON_Delete(obj);return ok;
}
static bool exchange(const char *ack,pet_message_t *result,int *status_out){
    *status_out=0;
    setup_bridge_t cfg;
    char bearer[64]="Bearer ";
    if(network_attention_credentials(&cfg,bearer+7,sizeof(bearer)-7)!=ESP_OK){
        setup_bridge_wipe(bearer,sizeof(bearer));return false;
    }
    char url[96],host[80];
    snprintf(url,sizeof(url),"https://%u.%u.%u.%u:%u/pocket/attention",cfg.ip[0],cfg.ip[1],cfg.ip[2],cfg.ip[3],cfg.port);
    snprintf(host,sizeof(host),"%u.%u.%u.%u:%u",cfg.ip[0],cfg.ip[1],cfg.ip[2],cfg.ip[3],cfg.port);
    esp_http_client_config_t opts={.url=url,.common_name=cfg.fqdn,.crt_bundle_attach=esp_crt_bundle_attach,
        .timeout_ms=2500,.disable_auto_redirect=true,.max_authorization_retries=-1,
        .method=ack[0]?HTTP_METHOD_POST:HTTP_METHOD_GET,.buffer_size=1024};
    esp_http_client_handle_t http=esp_http_client_init(&opts);
    bool ok=http&&esp_http_client_set_header(http,"Host",host)==ESP_OK&&
        esp_http_client_set_header(http,"Authorization",bearer)==ESP_OK&&
        (!ack[0]||esp_http_client_set_header(http,"X-Pocket-Dismiss",ack)==ESP_OK);
    setup_bridge_wipe(bearer,sizeof(bearer));
    char *body=NULL;
    if(ok)ok=esp_http_client_open(http,0)==ESP_OK;
    int64_t length=ok?esp_http_client_fetch_headers(http):-1;
    if(ok)*status_out=esp_http_client_get_status_code(http);
    ok=ok&&length>0&&length<=4096&&*status_out==200;
    if(ok){body=calloc(1,(size_t)length+1);ok=body&&esp_http_client_read_response(http,body,(int)length)==length&&decode(body,length,result);}
    if(http)esp_http_client_cleanup(http);
    if(body){setup_bridge_wipe(body,length);free(body);}return ok;
}
static void worker(void *arg){
    (void)arg;
    unsigned pause=0;
    for(;;){
        ulTaskNotifyTake(pdTRUE,pause?pdMS_TO_TICKS(pause):portMAX_DELAY);
        if(!atomic_load(&allowed)){pause=0;continue;}
        unsigned gen=atomic_load(&generation),revision=network_bridge_generation();
        char ack[65];
        xSemaphoreTake(lock,portMAX_DELAY);clear_if_changed();strlcpy(ack,dismiss,sizeof(ack));xSemaphoreGive(lock);
        pet_message_t *result=calloc(1,sizeof(*result));
        bool ok=false;int status=0;
        if(result&&network_activity_begin()){ok=exchange(ack,result,&status);network_activity_end();}
        xSemaphoreTake(lock,portMAX_DELAY);clear_if_changed();
        if(ok&&gen==atomic_load(&generation)&&revision==config_revision&&strcmp(ack,dismiss)==0){
            shown=*result;dismiss[0]=0;capable=true;
        }
        if(revision==config_revision&&(status==401||status==403||status==404||status==421)){
            capable=false;memset(&shown,0,sizeof(shown));dismiss[0]=0;
        }
        xSemaphoreGive(lock);free(result);
        pause=ok?20000:60000;
    }
}
void attention_init(void){
    lock=xSemaphoreCreateMutex();if(lock)xTaskCreate(worker,"pet_inbox",8192,NULL,2,&task);
}
void attention_allow(bool next){
    if(!task)return;
    if(atomic_exchange(&allowed,next)!=next){atomic_fetch_add(&generation,1);xTaskNotifyGive(task);}
}
bool attention_copy(pet_message_t *out){
    if(!task)return false;
    xSemaphoreTake(lock,portMAX_DELAY);clear_if_changed();bool yes=shown.receipt[0]!=0;
    if(out&&yes)*out=shown;
    xSemaphoreGive(lock);return yes;
}
bool attention_pending(void){return attention_copy(NULL);}
void attention_dismiss(const char *receipt){
    if(!task)return;
    xSemaphoreTake(lock,portMAX_DELAY);clear_if_changed();
    if(receipt_ok(receipt)&&!strcmp(shown.receipt,receipt)){strlcpy(dismiss,receipt,sizeof(dismiss));memset(&shown,0,sizeof(shown));}
    xSemaphoreGive(lock);xTaskNotifyGive(task);
}

bool attention_capable(void){
    if(!task)return false;
    xSemaphoreTake(lock,portMAX_DELAY);clear_if_changed();bool yes=capable;xSemaphoreGive(lock);return yes;
}
bool attention_same(const char *receipt){
    if(!task)return false;
    xSemaphoreTake(lock,portMAX_DELAY);clear_if_changed();
    bool same=shown.receipt[0]&&!strcmp(receipt,shown.receipt);
    xSemaphoreGive(lock);return same;
}
