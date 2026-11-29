#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef struct { int64_t began; bool waiting,closed; } wake_wait_t;
/* Only a confirmed silent inbox can take over a delayed reply. A legacy
 * gateway retains its established in-session late-audio behavior. */
static inline bool wake_wait_expired(wake_wait_t *wait,bool eligible,int64_t now){
    if(!eligible){*wait=(wake_wait_t){0};return false;}
    if(!wait->waiting){wait->waiting=true;wait->began=now;}
    if(wait->closed||now-wait->began<INT64_C(90000000))return false;
    wait->closed=true;return true;
}
