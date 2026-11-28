/* Compile with ../main/wake_phrase.c. Input files: raw 24 kHz mono PCM16 LE.
 * First three files teach the phrase. Then +file expects detection, -file rejection. */
#include "wake_phrase.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static wake_example_t templates[WAKE_EXAMPLES];
static int exercise(const char *file,int training) {
    FILE *in=fopen(file,"rb");assert(in);
    wake_capture_t capture={0};int16_t pcm[WAKE_PCM];int count=0,hits=0;
    for(;;){
        size_t n=fread(pcm,sizeof(*pcm),WAKE_PCM,in);
        memset(pcm+n,0,(WAKE_PCM-n)*sizeof(*pcm));
        if(wake_feed(&capture,pcm)){
            count++;
            if(training>=0)templates[training]=capture.phrase;
            else {for(int j=0;j<3;j++)printf(" %u",wake_distance(&templates[j],&capture.phrase));hits+=wake_recognized(templates,&capture.phrase);}
        }
        if(n<WAKE_PCM)break;
    }
    memset(pcm,0,sizeof(pcm));
    for(int i=0;i<12;i++)if(wake_feed(&capture,pcm)){
        count++;
        if(training>=0)templates[training]=capture.phrase;
        else {for(int j=0;j<3;j++)printf(" %u",wake_distance(&templates[j],&capture.phrase));hits+=wake_recognized(templates,&capture.phrase);}
    }
    fclose(in);
    if(training>=0){assert(count==1);for(int j=0;j<training;j++)assert(wake_matches(&templates[j],&templates[training]));}
    return hits;
}
int main(int argc,char **argv) {
    assert(argc>5);wake_dsp_init();int failures=0;
    for(int i=1;i<=3;i++)exercise(argv[i],i-1);
    for(int i=4;i<argc;i++){
        int matches=exercise(argv[i]+1,-1);int ok=matches==(argv[i][0]=='+'?1:0);
        printf("%s %s, detections %d\n",ok?"PASS":"FAIL",argv[i],matches);failures+=!ok;
    }
    return failures?1:0;
}
