#include "wake_phrase.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

enum { FFT=256, MIN_FRAMES=12, END_SILENCE=10 };
static float window[240],twiddle_re[128],twiddle_im[128];
static unsigned char reverse_bits[256];
void wake_dsp_init(void) {
    for(unsigned i=0;i<240;i++)window[i]=0.54f-0.46f*cosf(6.2831853f*i/239);
    for(unsigned i=0;i<128;i++){
        twiddle_re[i]=cosf(-6.2831853f*i/FFT);twiddle_im[i]=sinf(-6.2831853f*i/FFT);
    }
    for(unsigned i=0;i<256;i++){
        unsigned k=i,v=0;
        for(int bit=0;bit<8;bit++){v=v*2+(k&1);k>>=1;}
        reverse_bits[i]=v;
    }
}
static void spectrum(const int16_t *pcm,int8_t out[WAKE_BANDS]) {
    float re[FFT]={0},im[FFT]={0},last=0;
    for(unsigned i=0;i<240;i++){
        float x=0.5f*(pcm[2*i]+pcm[2*i+1]);
        re[reverse_bits[i]]=(x-0.95f*last)*window[i];last=x;
    }
    for(unsigned size=2;size<=FFT;size*=2){
        for(unsigned j=0;j<size/2;j++){
            unsigned k=j*FFT/size;
            for(unsigned i=j;i<FFT;i+=size){
                unsigned b=i+size/2;
                float u=re[b]*twiddle_re[k]-im[b]*twiddle_im[k];
                float v=re[b]*twiddle_im[k]+im[b]*twiddle_re[k];
                re[b]=re[i]-u;im[b]=im[i]-v;re[i]+=u;im[i]+=v;
            }
        }
    }
    static const unsigned edges[WAKE_BANDS+1]={2,4,6,8,10,13,16,20,25,31,38,47,58,71,87,106,128};
    float logs[WAKE_BANDS],peak=0,mean=0,norm=0;
    for(unsigned j=0;j<WAKE_BANDS;j++){
        float power=0;
        for(unsigned k=edges[j];k<edges[j+1];k++)power+=re[k]*re[k]+im[k]*im[k];
        logs[j]=power/(edges[j+1]-edges[j]);peak=fmaxf(peak,logs[j]);
    }
    /* A frame-relative noise floor keeps quiet bins from becoming a signature
     * of the room or of digitally generated silence in the training example. */
    for(unsigned j=0;j<WAKE_BANDS;j++){
        logs[j]=logf(fmaxf(1.0f,fmaxf(logs[j],peak*0.002f)));mean+=logs[j]/WAKE_BANDS;
    }
    for(unsigned j=0;j<WAKE_BANDS;j++){logs[j]-=mean;norm+=logs[j]*logs[j];}
    float scale=100.0f/sqrtf(norm+1);
    for(unsigned j=0;j<WAKE_BANDS;j++)out[j]=(int8_t)lrintf(logs[j]*scale);
}
bool wake_feed(wake_capture_t *cap,const int16_t *pcm) {
    float energy=0;
    for(unsigned i=0;i<WAKE_PCM;i++)energy+=(float)pcm[i]*pcm[i];
    float level=sqrtf(energy/WAKE_PCM);
    /* Estimate a noise floor even when steady ambient sound initially looks
     * voiced. A minimum over two seconds is insensitive to individual words. */
    if(!cap->window_frames||level<cap->minimum)cap->minimum=level;
    if(++cap->window_frames==100){cap->noise=cap->minimum;cap->window_frames=0;}
    bool speech=level>fmaxf(120,3.0f*cap->noise);
    if(!cap->voiced&&!speech)cap->noise=0.96f*cap->noise+0.04f*level;
    if(cap->discard){
        cap->discard=speech?END_SILENCE:cap->discard-1;return false;
    }
    if(!cap->voiced){
        cap->phrase.length=0;
        if(!speech)return false;
    }
    if(speech){cap->voiced++;cap->quiet=0;}else cap->quiet++;
    if(cap->quiet==END_SILENCE){
        cap->phrase.length-=END_SILENCE-1;
        bool valid=cap->voiced>=MIN_FRAMES;
        cap->voiced=cap->quiet=0;return valid;
    }
    if(cap->phrase.length>=WAKE_FRAMES){
        cap->discard=END_SILENCE;cap->voiced=cap->quiet=0;return false;
    }
    int8_t *frame=cap->phrase.band[cap->phrase.length++];
    if(speech)spectrum(pcm,frame);else memset(frame,0,WAKE_BANDS);
    return false;
}
/* Dynamic time warping with a bounded duration ratio, constrained alignment
 * and an insertion/deletion cost. Identical filterbank vectors cost zero. */
unsigned wake_distance(const wake_example_t *a,const wake_example_t *b) {
    unsigned n=a->length,m=b->length;
    if(n<MIN_FRAMES||m<MIN_FRAMES||n>WAKE_FRAMES||m>WAKE_FRAMES||n*3<m*2||m*3<n*2)return UINT_MAX;
    int prev[WAKE_FRAMES+1],next[WAKE_FRAMES+1];
    const int infinity=INT_MAX/4;
    for(unsigned j=0;j<=m;j++)prev[j]=infinity;
    prev[0]=0;
    for(unsigned i=1;i<=n;i++){
        next[0]=infinity;
        for(unsigned j=1;j<=m;j++){
            if(abs((int)(i*m)-(int)(j*n))>(int)(n*8)){next[j]=infinity;continue;}
            int cost=0;
            for(unsigned k=0;k<WAKE_BANDS;k++){
                int d=a->band[i-1][k]-b->band[j-1][k];cost+=d*d;
            }
            int best=prev[j-1],skip=(prev[j]<next[j-1]?prev[j]:next[j-1])+600;
            next[j]=cost+(best<skip?best:skip);
        }
        memcpy(prev,next,(m+1)*sizeof(next[0]));
    }
    return (unsigned)(2*prev[m])/(n+m);
}
bool wake_matches(const wake_example_t *a,const wake_example_t *b) {
    return wake_distance(a,b)<2500;
}
bool wake_recognized(const wake_example_t templates[WAKE_EXAMPLES],const wake_example_t *utterance) {
    unsigned matches=0;
    for(unsigned i=0;i<WAKE_EXAMPLES;i++)if(wake_matches(&templates[i],utterance)&&++matches==2)return true;
    return false;
}
