#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "network.h"
#include "wifi_name.h"

/* LVGL and network boundaries for the production touch callbacks. */
typedef struct {bool hidden,disabled; char label[128];} lv_obj_t;
typedef lv_obj_t lv_event_t;
#define LV_OBJ_FLAG_HIDDEN 1
#define LV_STATE_DISABLED 2
static lv_obj_t panel,note,rows[NETWORK_WIFI_LIMIT];
static lv_obj_t *wifi_panel=&panel,*wifi_note=&note,*wifi_rows[NETWORK_WIFI_LIMIT];
static bool panel_requested;
static network_wifi_list_t displayed_wifi,fixture;
static char picker_error[64],selected[33];
static bool busy;
static void lv_obj_add_flag(lv_obj_t *o,int f){o->hidden=true;}
static void lv_obj_remove_flag(lv_obj_t *o,int f){o->hidden=false;}
static bool lv_obj_has_flag(lv_obj_t *o,int f){return o->hidden;}
static void lv_obj_add_state(lv_obj_t *o,int f){o->disabled=true;}
static void lv_obj_remove_state(lv_obj_t *o,int f){o->disabled=false;}
static lv_obj_t *lv_obj_get_child(lv_obj_t *o,int index){return o;}
static lv_obj_t *lv_event_get_target(lv_event_t *e){return e;}
static void update_label(lv_obj_t *o,const char *text){snprintf(o->label,sizeof(o->label),"%s",text);}
#define lv_label_set_text update_label
void network_wifi_list(network_wifi_list_t *out){*out=fixture;}
esp_err_t network_select_wifi(const char *name){
    snprintf(selected,sizeof(selected),"%s",name);
    return busy?ESP_ERR_INVALID_STATE:ESP_OK;
}
#include "picker.inc"

int main(void) {
    for(unsigned i=0;i<NETWORK_WIFI_LIMIT;i++)wifi_rows[i]=&rows[i];
    panel_requested=true;
    network_status_t status={0};
    wifi_opened(NULL);refresh_wifi_picker(&status,"Disconnected");
    assert(!panel_requested && !panel.hidden && rows[0].hidden && strstr(note.label,"USB setup"));
    fixture=(network_wifi_list_t){.count=2,.names={"Home","Caf\303\251"}};
    status.connected=true;
    refresh_wifi_picker(&status,"Wi-Fi: Home");
    assert(!rows[1].hidden && rows[2].hidden && !strcmp(rows[1].label,"Caf?"));
    wifi_selected(&rows[1]);assert(!strcmp(selected,"Caf\303\251"));
    status.joining=true;
    refresh_wifi_picker(&status,"");assert(rows[0].disabled && rows[1].disabled);
    status.joining=false;status.switch_result=WIFI_SWITCH_UNAVAILABLE;
    refresh_wifi_picker(&status,"Wi-Fi: Home");
    assert(!rows[0].disabled && strstr(note.label,"unavailable") && strstr(note.label,"Home"));
    busy=true;wifi_selected(&rows[0]);refresh_wifi_picker(&status,"");
    assert(!strcmp(selected,"Home") && strstr(note.label,"busy"));
    wifi_closed(NULL);assert(panel.hidden);
    puts("PASS production saved Wi-Fi screen callbacks: empty list, exact tap identity, busy feedback, failed switch, current network, return");
}
