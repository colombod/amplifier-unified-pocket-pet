#include "wake_listener.h"
#include "wake_phrase.h"
#include "audio_test.h"
#include "tailnet_spike.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "nvs.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include <stdatomic.h>
#include <string.h>
#include <stdlib.h>

enum { OFF, ARMED, TEACH };
typedef struct { uint32_t version; wake_example_t examples[WAKE_EXAMPLES]; } template_set_t;
static template_set_t *model;
static nvs_handle_t store;
static SemaphoreHandle_t gate;
static TaskHandle_t task;
static atomic_bool enabled,trained,owns_codec;
static unsigned generation,trigger;
static int desired;
static bool initialized;
static bool teaching;
static int64_t retry_at;
static const char *message="Wake phrase off";
#define LOCK() xSemaphoreTake(gate,portMAX_DELAY)
#define UNLOCK() xSemaphoreGive(gate)
static void mode(int next){
    if(desired==next)return;
    desired=next;generation++;trigger=0;xTaskNotifyGive(task);
}
static bool current(unsigned gen){LOCK();bool same=generation==gen;UNLOCK();return same;}
static void fail(unsigned gen,const char *reason){
    LOCK();
    if(generation==gen){message=reason;teaching=false;retry_at=esp_timer_get_time()+5000000;mode(OFF);}
    UNLOCK();
}
static void worker(void *unused){
    (void)unused;
    wake_dsp_init();
    for(;;){
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        LOCK();int job=desired;unsigned gen=generation;
        if(job)atomic_store(&owns_codec,true);
        UNLOCK();
        if(!job)continue;
        if(!tailnet_spike_audio_acquire()){
            atomic_store(&owns_codec,false);fail(gen,"Audio busy. Try again.");continue;
        }
        audio_session_t *audio=NULL;
        template_set_t *learning=job==TEACH?heap_caps_calloc(1,sizeof(*learning),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT):NULL;
        wake_capture_t *cap=calloc(1,sizeof(*cap));
        bool ok=cap&&(job!=TEACH||learning)&&current(gen)&&audio_wake_open(&audio)==ESP_OK;
        unsigned count=0,settle=10;
        int64_t deadline=esp_timer_get_time()+15000000;
        bool match=false,completed=false;
        while(ok&&current(gen)){
            int16_t pcm[WAKE_PCM];
            if(audio_stream_read(audio,pcm,sizeof(pcm))!=ESP_OK){ok=false;break;}
            if(settle){settle--;continue;}
            if(job==TEACH&&esp_timer_get_time()>deadline){fail(gen,"Timed out. Tap Teach to try again.");break;}
            if(!wake_feed(cap,pcm))continue;
            if(job==ARMED){if(wake_recognized(model->examples,&cap->phrase)){match=true;break;}continue;}
            bool consistent=true;
            for(unsigned i=0;i<count;i++)consistent=consistent&&wake_matches(&learning->examples[i],&cap->phrase);
            if(consistent)learning->examples[count++]=cap->phrase;
            LOCK();
            if(generation==gen)message=!consistent?"Try the same phrase again":count==1?"Repeat your phrase (2 of 3)":"Repeat your phrase (3 of 3)";
            UNLOCK();
            if(count==WAKE_EXAMPLES){completed=true;break;}
            if(consistent)deadline=esp_timer_get_time()+15000000;
        }
        audio_wake_close(audio);tailnet_spike_audio_release();
        LOCK();
        atomic_store(&owns_codec,false);
        if(generation==gen){
            if(match){trigger=gen;message="Wake phrase heard";}
            else if(completed){
                learning->version=1;
                if(nvs_set_blob(store,"phrase",learning,sizeof(*learning))==ESP_OK&&nvs_commit(store)==ESP_OK){
                    *model=*learning;atomic_store(&trained,true);message="Phrase saved. Enable it to listen.";
                }else message="Could not save phrase. Try again.";
                teaching=false;mode(OFF);
            }else if(!ok){message="Local microphone unavailable";teaching=false;retry_at=esp_timer_get_time()+5000000;mode(OFF);}
        }
        UNLOCK();
        if(learning){memset(learning,0,sizeof(*learning));free(learning);}
        free(cap);
    }
}
void wake_init(void){
    gate=xSemaphoreCreateMutex();
    model=heap_caps_calloc(1,sizeof(*model),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!gate||!model||nvs_open("pet_wake",NVS_READWRITE,&store)!=ESP_OK)return;
    size_t size=sizeof(*model);uint8_t on=0;
    bool valid=nvs_get_blob(store,"phrase",model,&size)==ESP_OK&&size==sizeof(*model)&&model->version==1;
    for(unsigned i=0;i<WAKE_EXAMPLES&&valid;i++)
        valid=model->examples[i].length>=12&&model->examples[i].length<=WAKE_FRAMES;
    atomic_store(&trained,valid);
    atomic_store(&enabled,valid&&nvs_get_u8(store,"enabled",&on)==ESP_OK&&on==1);
    initialized=true;
    if(atomic_load(&enabled)&&xTaskCreate(worker,"local_phrase",8192,NULL,3,&task)!=pdPASS)atomic_store(&enabled,false);
}
bool wake_enabled(void){return atomic_load(&enabled);}
bool wake_trained(void){return atomic_load(&trained);}
bool wake_releasing(void){return atomic_load(&owns_codec);}
const char *wake_message(void){
    if(!initialized)return "Local wake unavailable";
    LOCK();const char *result=message;UNLOCK();return result;
}
void wake_cancel(void){if(initialized){LOCK();teaching=false;mode(OFF);UNLOCK();}}
/* gate serializes phone/USB settings with the display's enrollment gesture. */
static bool ensure_task(void){
    if(task)return true;
    if(xTaskCreate(worker,"local_phrase",8192,NULL,3,&task)==pdPASS)return true;
    message="Local wake unavailable";return false;
}
static bool set_enabled(bool on){
    teaching=false;mode(OFF);
    if(on&&!atomic_load(&trained)){message="Teach a phrase first";return false;}
    if(on&&!ensure_task())return false;
    bool saved=nvs_set_u8(store,"enabled",on?1:0)==ESP_OK&&nvs_commit(store)==ESP_OK;
    atomic_store(&enabled,on&&saved);
    message=!saved?"Wake off. Could not save preference.":on?"Listening locally for your phrase":"Wake phrase off";
    return saved;
}
bool wake_enable(bool on){
    if(!initialized)return false;
    LOCK();bool saved=set_enabled(on);UNLOCK();return saved;
}
void wake_teach(void){
    if(!initialized)return;
    LOCK();
    if(set_enabled(false)&&ensure_task()){
        teaching=true;message="Say your phrase (1 of 3)";mode(TEACH);
    }
    UNLOCK();
}
bool wake_tick(bool ready,bool teaching_screen){
    if(!initialized)return false;
    LOCK();
    if(!task){UNLOCK();return false;}
    if(teaching&&!teaching_screen)teaching=false;
    bool heard=ready&&desired==ARMED&&trigger&&trigger==generation&&atomic_load(&enabled);
    if(heard)mode(OFF);
    else mode(teaching?TEACH:(ready&&atomic_load(&enabled)&&esp_timer_get_time()>=retry_at)?ARMED:OFF);
    UNLOCK();return heard;
}
