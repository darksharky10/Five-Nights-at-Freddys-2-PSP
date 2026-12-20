/* Independent numbered channels, with blockwise IMA playback.
 * The encoded bank stays resident so a Memory Stick seek cannot starve the mixer.
 * Only one thread owns the decoder state. Main publishes single-word commands. */
#include "port.h"
typedef struct {int offset,count,rate,channels;} SoundDef;
#include "sound.inc"
typedef struct {
    const SoundDef *def;
    int index,frac,loop;
    int value[2],step[2],last[2];
    unsigned command;
} Decoder;
static const int16_t scale[89]={
 7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,
 88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,
 598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,
 3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,
 12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767
};
static const int adjust[8]={-1,-1,-1,-1,2,4,6,8};
static unsigned char *bank;
static Decoder streams[33];
static volatile unsigned commands[33];
static volatile int volumes[33];
static unsigned serial;
int master_gain=100;
int audio_init(void) {
    bank=malloc(AUDIO_BYTES);
    FILE *f=fopen("audio/audio.pak","rb");
    int ok=bank&&f&&fread(bank,1,AUDIO_BYTES,f)==AUDIO_BYTES && memcmp(bank,"FN2S\1",5)==0;
    if(f)fclose(f);
    for(int i=1;i<=32;i++)volumes[i]=100;
    return ok;
}
void audio_deinit(void){free(bank);bank=NULL;}
void audio_play(int id,int ch,int loop) {
    if((unsigned)id<SOUND_COUNT&&ch>0&&ch<=32)
        commands[ch]=(++serial<<9)|(loop?256:0)|(id+1);
}
void audio_stop(void){
    for(int i=1;i<=32;i++){commands[i]=0;volumes[i]=100;}
}
void audio_volume(int ch,int v){if(ch>0&&ch<=32)volumes[ch]=clampi(v,0,100);}
int channel_volume(int ch){return ch>0&&ch<=32?volumes[ch]:0;}

static inline void advance(Decoder *s) {
    const SoundDef *d=s->def;
    if(s->index==d->count){
        if(!s->loop){s->def=NULL;return;}
        s->index=0;s->step[0]=s->step[1]=0;s->value[0]=s->value[1]=0;
    }
    const unsigned char *p=bank+d->offset+(s->index>>1);
    int shift=(s->index&1)?0:4;
    for(int c=0;c<d->channels;c++){
        int n=(p[c*((d->count+1)>>1)]>>shift)&15,step=scale[s->step[c]];
        int delta=(step>>3)+((n&1)?step>>2:0)+((n&2)?step>>1:0)+((n&4)?step:0);
        s->step[c]=clampi(s->step[c]+adjust[n&7],0,88);
        s->last[c]=s->value[c];
        s->value[c]=clampi(s->value[c]+((n&8)?-delta:delta),-32768,32767);
    }
    s->index++;
}
#define FRAG 512
static int mix[FRAG*2];
void audio_render(int16_t *out,int frames) {
    if(paused||!bank){memset(out,0,frames*4);return;}
    while(frames>0){
        int n=mini(FRAG,frames);
        memset(mix,0,n*2*sizeof(*mix));
        for(int ch=1;ch<=32;ch++){
            Decoder *s=streams+ch;
            unsigned cmd=commands[ch];
            if(s->command!=cmd) {
                memset(s,0,sizeof(*s));
                s->command=cmd;
                if(!cmd)continue;
                s->def=&sounds[(cmd&255)-1];s->loop=cmd&256;
                advance(s);
            }
            if(!s->def)continue;
            int volume=(volumes[ch]*master_gain*prefs.volume*256)/1000000;
            int right=s->def->channels-1,rate=s->def->rate;
            for(int i=0;i<n;i++){
                if(volume){
                    int t=(s->frac*256)/44100;
                    int l=s->last[0]*(256-t)+s->value[0]*t;
                    int r=right?s->last[1]*(256-t)+s->value[1]*t:l;
                    mix[i*2]+=(l>>8)*volume;mix[i*2+1]+=(r>>8)*volume;
                }
                s->frac+=rate;
                if(s->frac>=44100) {
                    s->frac-=44100;advance(s);
                    if(!s->def)break;
                }
            }
        }
        for(int i=0;i<n*2;i++)out[i]=(int16_t)clampi(mix[i]>>8,-32768,32767);
        frames-=n;out+=n*2;
    }
}
#if defined(__PSP__)
#include <pspkernel.h>
#include <pspaudio.h>
static int audio_tid=-1,audio_ch=-1;
static volatile int end_mix;
static int16_t buffers[2][FRAG*2] __attribute__((aligned(64)));
static int mix_loop(SceSize size,void *arg) {
    (void)size;(void)arg;
    int b=0;
    while(!end_mix){
        audio_render(buffers[b],FRAG);
        sceAudioOutputPannedBlocking(audio_ch,PSP_AUDIO_VOLUME_MAX,PSP_AUDIO_VOLUME_MAX,buffers[b]);
        b^=1;
    }
    return 0;
}
void audio_start(void) {
    audio_ch=sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL,FRAG,PSP_AUDIO_FORMAT_STEREO);
    if(audio_ch<0){error_code=20;return;}
    audio_tid=sceKernelCreateThread("Mixer",mix_loop,0x10,0x4000,PSP_THREAD_ATTR_USER,NULL);
    if(audio_tid<0||sceKernelStartThread(audio_tid,0,NULL)<0)error_code=21;
}
void audio_finish(void) {
    end_mix=1;
    if(audio_tid>=0){sceKernelWaitThreadEnd(audio_tid,NULL);sceKernelDeleteThread(audio_tid);}
    if(audio_ch>=0)sceAudioChRelease(audio_ch);
}
#else
void audio_start(void){}
void audio_finish(void){}
#endif
