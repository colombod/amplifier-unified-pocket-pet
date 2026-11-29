#pragma once
#include <string.h>
#include "cJSON.h"
static inline cJSON *setup_parse_json(const char *body,size_t length) {
    /* cJSON strings cannot represent embedded NUL; never silently save a prefix. */
    if(memchr(body,0,length))return NULL;
    for(size_t i=0;i<length;i++)if(body[i]=='\\') {
        if(i+5<length && !memcmp(body+i+1,"u0000",5))return NULL;
        i++; /* Skip an escaped backslash rather than treating it as a new escape. */
    }
    cJSON *json=cJSON_ParseWithLengthOpts(body,length+1,NULL,true);
    if(!cJSON_IsObject(json)){cJSON_Delete(json);return NULL;}
    return json;
}
