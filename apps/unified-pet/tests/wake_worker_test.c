#define _POSIX_C_SOURCE 200809L
#include "wake_phrase.h"
#include "wake_policy.h"
#include <assert.h>
#include <stdbool.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

#define pdTRUE 1
#define pdPASS 1
#define portMAX_DELAY 0
#define ESP_OK 0
#define NVS_READWRITE 0
#define MALLOC_CAP_SPIRAM 0
#define MALLOC_CAP_8BIT 0
typedef int nvs_handle_t;
typedef void *TaskHandle_t;
typedef pthread_mutex_t *SemaphoreHandle_t;
typedef int audio_session_t;
static pthread_mutex_t control=PTHREAD_MUTEX_INITIALIZER,notify_lock=PTHREAD_MUTEX_INITIALIZER,codec=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t signal_worker=PTHREAD_COND_INITIALIZER;
static unsigned signals;
static atomic_bool ownership,opened,fault;
static FILE *clip;
static uint8_t preference;
static unsigned char blob[6000];
static size_t blob_size;
static int64_t esp_timer_get_time(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (int64_t)t.tv_sec*1000000+t.tv_nsec/1000;}
static void pause_ms(void){struct timespec t={0,1000000};nanosleep(&t,NULL);}
#define heap_caps_calloc(n,s,flags) calloc(n,s)
#define xSemaphoreCreateMutex() (&control)
#define xSemaphoreTake(m,t) pthread_mutex_lock(m)
#define xSemaphoreGive(m) pthread_mutex_unlock(m)
static void (*routine)(void*);
static void *start(void *a){routine(a);return NULL;}
static int xTaskCreate(void (*fn)(void*),const char *name,int size,void *arg,int prio,TaskHandle_t *out){
    pthread_t th;routine=fn;*out=(void*)1;assert(!pthread_create(&th,NULL,start,arg));pthread_detach(th);return pdPASS;
}
static void xTaskNotifyGive(TaskHandle_t t){assert(t);pthread_mutex_lock(&notify_lock);signals++;pthread_cond_signal(&signal_worker);pthread_mutex_unlock(&notify_lock);}
static void ulTaskNotifyTake(int clear,int timeout){pthread_mutex_lock(&notify_lock);while(!signals)pthread_cond_wait(&signal_worker,&notify_lock);signals=0;pthread_mutex_unlock(&notify_lock);}
static bool tailnet_spike_audio_acquire(void){return !atomic_exchange(&ownership,true);}
static void tailnet_spike_audio_release(void){assert(atomic_exchange(&ownership,false));}
static int nvs_open(const char *name,int mode,int *s){*s=1;return ESP_OK;}
static int nvs_get_blob(int s,const char *key,void *out,size_t *n){return -1;}
static int nvs_set_blob(int s,const char *key,const void *data,size_t n){assert(n<=sizeof(blob));memcpy(blob,data,n);blob_size=n;return 0;}
static int nvs_commit(int s){return fault?-1:0;}
static int nvs_get_u8(int s,const char *key,uint8_t *out){*out=preference;return 0;}
static int nvs_set_u8(int s,const char *key,uint8_t on){preference=on;return 0;}
static int audio_wake_open(audio_session_t **a){assert(ownership);assert(!atomic_exchange(&opened,true));*a=(void*)1;return 0;}
static void audio_wake_close(audio_session_t *a){atomic_store(&opened,false);}
static int audio_stream_read(audio_session_t *a,void *pcm,unsigned bytes){
    pause_ms();pthread_mutex_lock(&codec);memset(pcm,0,bytes);
    if(clip&&fread(pcm,1,bytes,clip)<bytes){fclose(clip);clip=NULL;}
    pthread_mutex_unlock(&codec);return 0;
}
#include "worker.inc"
static void play(const char *path){pthread_mutex_lock(&codec);if(clip){int16_t sample;while(fread(&sample,sizeof(sample),1,clip)==1)assert(abs(sample)<180);fclose(clip);}
    clip=fopen(path,"rb");assert(clip);pthread_mutex_unlock(&codec);}
#define WAIT(cond) do {unsigned i=0;while(!(cond)&&i++<4000)pause_ms();assert(i<4000);}while(0)
int main(int argc,char **argv){
    assert(argc==5);
    wake_wait_t w={0};
    assert(!wake_wait_expired(&w,true,0));assert(!wake_wait_expired(&w,true,89999999));
    assert(wake_wait_expired(&w,true,90000000));assert(!wake_wait_expired(&w,true,92000000));
    assert(!wake_wait_expired(&w,false,93000000));assert(!wake_wait_expired(&w,true,94000000));
    wake_init();assert(!wake_enabled()&&!wake_trained());assert(!wake_enable(true));
    wake_teach();WAIT(opened);for(int i=0;i<20;i++)pause_ms();
    for(int i=1;i<=3;i++){
        play(argv[i]);
        if(i==1)WAIT(strstr(wake_message(),"2 of 3"));
        if(i==2)WAIT(strstr(wake_message(),"3 of 3"));
        if(i==3)WAIT(wake_trained()&&!opened);
    }
    assert(blob_size&&preference==0&&!wake_enabled());assert(wake_enable(true)&&preference==1);
    assert(!wake_tick(false,false));assert(!opened);assert(!wake_tick(true,false));WAIT(opened);
    for(int i=0;i<20;i++)pause_ms();
    play(argv[4]);WAIT(strstr(wake_message(),"heard"));
    assert(!ownership&&!opened&&wake_tick(true,false));
    assert(!wake_tick(false,false));
    assert(!wake_tick(true,false));WAIT(opened);
    wake_cancel();WAIT(!ownership);assert(!wake_tick(false,false));
    fault=true;assert(!wake_enable(true)&&!wake_enabled());fault=false;assert(wake_enable(false)&&preference==0);
    assert(!wake_tick(true,false)&&!opened);
    puts("PASS real worker: three local samples, explicit enable, exactly one wake, codec handoff, cancel, storage fault and delayed-work cutoff");
    return 0;
}
