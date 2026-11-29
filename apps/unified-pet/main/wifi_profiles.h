#pragma once
#include "pet_store.h"
#include "network.h"

/* Entry zero is the boot/retry preference. An original entry references the
 * installed single-network record without migrating its password. */
typedef struct {
    char ssid[33], password[64];
    uint8_t original;
} wifi_profile_t;
typedef struct {
    uint8_t version, count;
    wifi_profile_t entries[NETWORK_WIFI_LIMIT];
} wifi_profiles_t;

static inline unsigned wifi_profile_index(const wifi_profiles_t *list,const char *ssid) {
    unsigned i=0;
    while(i<list->count && strcmp(list->entries[i].ssid,ssid))i++;
    return i;
}
static inline esp_err_t wifi_profiles_load(pet_store_t *store,wifi_profiles_t *out) {
    memset(out,0,sizeof(*out));
    size_t size=sizeof(*out);
    esp_err_t err=nvs_get_blob(store->own,"wifi_profiles",out,&size);
    if(err==ESP_ERR_NVS_NOT_FOUND) {
        out->version=1;
        wifi_profile_t *entry=&out->entries[0];
        size=sizeof(entry->ssid);
        err=pet_store_get_str(store,"ssid",entry->ssid,&size);
        if(err==ESP_ERR_NVS_NOT_FOUND)return ESP_OK;
        if(err==ESP_OK && entry->ssid[0]){entry->original=1;out->count=1;}
        return err;
    }
    if(err!=ESP_OK)return err;
    if(size!=sizeof(*out)||out->version!=1||out->count>NETWORK_WIFI_LIMIT)return ESP_ERR_INVALID_STATE;
    for(unsigned i=0;i<out->count;i++) {
        const wifi_profile_t *p=&out->entries[i];
        if(!p->ssid[0] || !memchr(p->ssid,0,sizeof(p->ssid)) || !memchr(p->password,0,sizeof(p->password)) ||
           p->original>1 || (p->original && p->password[0]) || wifi_profile_index(out,p->ssid)!=i)
            return ESP_ERR_INVALID_STATE;
    }
    return ESP_OK;
}
static inline esp_err_t wifi_profile_password(pet_store_t *store,const wifi_profile_t *entry,char out[64]) {
    if(!entry->original){memcpy(out,entry->password,64);return ESP_OK;}
    char original[33]={0};
    size_t size=sizeof(original);
    esp_err_t err=pet_store_get_str(store,"ssid",original,&size);
    if(err!=ESP_OK)return err;
    if(strcmp(original,entry->ssid))return ESP_ERR_NVS_NOT_FOUND;
    return pet_store_keep_wifi_password(store,entry->ssid,out,64);
}
/* Called after association and DHCP. Move the exact SSID to the front;
 * at capacity a new network replaces the least recently selected one. */
static inline void wifi_profiles_promote(wifi_profiles_t *list,const char *ssid,const char *password,bool keep) {
    unsigned i=wifi_profile_index(list,ssid);
    wifi_profile_t entry={0};
    if(i<list->count && keep)entry=list->entries[i];
    else {
        strcpy(entry.ssid,ssid);
        strcpy(entry.password,password);
    }
    if(i==list->count) {
        if(i==NETWORK_WIFI_LIMIT)i--;
        else list->count++;
    }
    memmove(list->entries+1,list->entries,i*sizeof(entry));
    list->entries[0]=entry;
    memset(&entry,0,sizeof(entry));
}
