#include "usb_setup.h"
#include "network.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/usb_serial_jtag.h"
#include <string.h>
#if defined(PET_PRIVATE_MIC_DIAG)
#include "bridge_voice.h"
#include "live_voice.h"
#include "esp_wifi.h"
#include <stdio.h>
#include <stdlib.h>
#endif
static void setup_usb_write(const char *bytes,size_t size) {
    usb_serial_jtag_write_bytes(bytes,size,pdMS_TO_TICKS(500));
}
static void console(void *arg) {
    (void)arg;static char line[1680];size_t n=0;bool discard=false;
    TickType_t last=0;
    for(;;) {
        char c;
        if(usb_serial_jtag_read_bytes(&c,1,pdMS_TO_TICKS(100))!=1) {
            if(n&&xTaskGetTickCount()-last>=pdMS_TO_TICKS(5000)) {memset(line,0,n);n=0;discard=true;}
            continue;
        }
        last=xTaskGetTickCount();
        if(c=='\r'||c=='\n') {
            line[n]=0;
            if(!discard) {
                if(!strncmp(line,"PS1 ",4))network_usb_setup(line+4,setup_usb_write);
#if defined(PET_PRIVATE_MIC_DIAG)
                else if(!strcmp(line,"voice on")){
                    live_voice_start();
                    static const char ack[]="pet-bench-v1 voice on\n";
                    usb_serial_jtag_write_bytes(ack,sizeof(ack)-1,pdMS_TO_TICKS(100));
                }
                else if(!strcmp(line,"voice core 0")||!strcmp(line,"voice core 1")||!strcmp(line,"voice core any")){
                    live_voice_bench_core(line[11]=='a'?-1:line[11]-'0');
                    static const char ack[]="pet-bench-v1 voice core\n";
                    usb_serial_jtag_write_bytes(ack,sizeof(ack)-1,pdMS_TO_TICKS(100));
                }
                else if(!strcmp(line,"voice prio 4")||!strcmp(line,"voice prio 5")||!strcmp(line,"voice prio 6")){
                    live_voice_bench_priority(line[11]-'0');
                    static const char ack[]="pet-bench-v1 voice prio\n";
                    usb_serial_jtag_write_bytes(ack,sizeof(ack)-1,pdMS_TO_TICKS(100));
                }
                else if(!strcmp(line,"voice off")){
                    live_voice_stop();
                    static const char ack[]="pet-bench-v1 voice off\n";
                    usb_serial_jtag_write_bytes(ack,sizeof(ack)-1,pdMS_TO_TICKS(100));
                }
                else if(!strcmp(line,"voice jitter 320")||!strcmp(line,"voice jitter 480")||
                        !strcmp(line,"voice jitter 640")||!strcmp(line,"voice jitter 800")||
                        !strcmp(line,"voice jitter 960")||!strcmp(line,"voice jitter 1280")){
                    unsigned ms=0;
                    if(sscanf(line+13,"%u",&ms)==1&&bridge_voice_bench_jitter(ms)){
                        char ack[64];int len=snprintf(ack,sizeof(ack),"pet-bench-v1 voice jitter %u\n",ms);
                        usb_serial_jtag_write_bytes(ack,len,pdMS_TO_TICKS(100));
                    }
                }
                else if(!strncmp(line,"voice audio ",12)&&strlen(line)==15&&line[12]>='5'&&line[12]<='7'&&
                        line[13]==' '&&(line[14]=='a'||line[14]=='0'||line[14]=='1')){
                    /* voice audio <5|6|7> <a|0|1>: priority and core (a = unpinned) */
                    bridge_voice_bench_audio(line[12]-'0',line[14]=='a'?-1:line[14]-'0');
                    static const char ack[]="pet-bench-v1 voice audio\n";
                    usb_serial_jtag_write_bytes(ack,sizeof(ack)-1,pdMS_TO_TICKS(100));
                }
                else if(!strcmp(line,"voice scan")&&network_activity_begin()){
                    /* Bench only: access points of the joined network, strongest first.
                     * pet-bench-v1 ap <index> <16-bit tag of the address> <channel> <rssi as positive> <1 if joined>
                     * pet-bench-v1 scan <listed> <result code>. No names or addresses. */
                    wifi_ap_record_t cur;bool joined=esp_wifi_sta_get_ap_info(&cur)==ESP_OK;
                    wifi_scan_config_t sc={.ssid=joined?cur.ssid:NULL};
                    uint16_t count=12;wifi_ap_record_t *found=calloc(count,sizeof(*found));
                    esp_err_t e=found?esp_wifi_scan_start(&sc,true):ESP_ERR_NO_MEM;
                    if(e==ESP_OK)e=esp_wifi_scan_get_ap_records(&count,found);
                    if(e!=ESP_OK)count=0;
                    char text[64];
                    for(unsigned i=0;i<count;i++){
                        unsigned tag=2166136261u;
                        for(unsigned k=0;k<6;k++)tag=(tag^found[i].bssid[k])*16777619u;
                        int len=snprintf(text,sizeof(text),"pet-bench-v1 ap %u %u %u %u %u\n",i,(tag^(tag>>16))&0xffffu,
                            (unsigned)found[i].primary,(unsigned)(-found[i].rssi),
                            (unsigned)(joined&&!memcmp(found[i].bssid,cur.bssid,6)));
                        usb_serial_jtag_write_bytes(text,len,pdMS_TO_TICKS(200));
                    }
                    int len=snprintf(text,sizeof(text),"pet-bench-v1 scan %u %u\n",(unsigned)count,(unsigned)e);
                    usb_serial_jtag_write_bytes(text,len,pdMS_TO_TICKS(200));
                    free(found);
                    network_activity_end();
                }
                else if(!strcmp(line,"voice last 0")||!strcmp(line,"voice last 1")||!strcmp(line,"voice last 2"))
                    bridge_voice_bench_last((unsigned)(line[11]-'0'));
                else if((!strcmp(line,"voice bw 20")||!strcmp(line,"voice bw 40"))&&network_activity_begin()){
                    unsigned bw=line[9]=='2'?20:40;
                    esp_err_t e=esp_wifi_set_bandwidth(WIFI_IF_STA,bw==20?WIFI_BW_HT20:WIFI_BW_HT40);
                    network_activity_end();
                    char ack[64];int len=snprintf(ack,sizeof(ack),"pet-bench-v1 voice bw %u %u\n",bw,(unsigned)e);
                    usb_serial_jtag_write_bytes(ack,len,pdMS_TO_TICKS(100));
                }
                else if(!strcmp(line,"voice drop")&&network_activity_begin()){
                    /* Bench only: leave the access point, as a lost link does, so the
                     * ordinary recovery in network.c has to notice and rejoin.
                     * pet-bench-v1 voice drop <result code>. */
                    esp_err_t e=esp_wifi_disconnect();
                    network_activity_end();
                    char ack[64];int len=snprintf(ack,sizeof(ack),"pet-bench-v1 voice drop %u\n",(unsigned)e);
                    usb_serial_jtag_write_bytes(ack,len,pdMS_TO_TICKS(100));
                }
#endif
            }
            memset(line,0,n);n=0;discard=false;
        } else if((unsigned char)c<32||(unsigned char)c>126||n>=sizeof(line)-1||(n>=31&&memcmp(line,"PS1 ",4)))discard=true;
        else if(!discard)line[n++]=c;
    }
}
esp_err_t usb_setup_init(void) {
    /* USB Serial/JTAG, NOT UART0. Leave stdout's existing nonblocking VFS
     * mode alone; direct driver reads have finite waits and never echo input. */
    if(!usb_serial_jtag_is_driver_installed()) {
        usb_serial_jtag_driver_config_t cfg={.rx_buffer_size=256,.tx_buffer_size=2048};
        esp_err_t e=usb_serial_jtag_driver_install(&cfg);if(e!=ESP_OK)return e;
    }
    if(xTaskCreate(console,"pet_setup_usb",6144,NULL,2,NULL)!=pdPASS)return ESP_ERR_NO_MEM;
    return ESP_OK;
}