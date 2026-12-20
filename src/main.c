#include <pspkernel.h>
#include <pspdebug.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <psppower.h>
#include <unistd.h>
#include "port.h"

PSP_MODULE_INFO("FNAF2PSP", PSP_MODULE_USER, 1, 0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER|PSP_THREAD_ATTR_VFPU);
PSP_MAIN_THREAD_STACK_SIZE_KB(128);
PSP_HEAP_SIZE_KB(-1024);

static volatile int quit_signal,suspended,resume_signal;
static int game_home_callback(int arg1,int arg2,void *user) {
    (void)arg1;(void)arg2;(void)user;
    quit_signal=1;return 0;
}
static int on_power(int unknown,int flags,void *user) {
    (void)unknown;(void)user;
    if(flags&(PSP_POWER_CB_SUSPENDING|PSP_POWER_CB_STANDBY))suspended=1;
    if(flags&PSP_POWER_CB_RESUME_COMPLETE){suspended=0;resume_signal=1;}
    return 0;
}
static int callback_thread(SceSize size,void *arg) {
    (void)size;(void)arg;
    int exit_cb=sceKernelCreateCallback("Home",game_home_callback,NULL);
    int power_cb=sceKernelCreateCallback("Sleep",on_power,NULL);
    sceKernelRegisterExitCallback(exit_cb);
    scePowerRegisterCallback(-1,power_cb);
    sceKernelSleepThreadCB();
    return 0;
}
static void callbacks(void) {
    int t=sceKernelCreateThread("Callbacks",callback_thread,0x11,0x1800,PSP_THREAD_ATTR_USER,NULL);
    if(t>=0)sceKernelStartThread(t,0,NULL);
}
#ifndef TEST_BUILD
static void fail(int code) {
    pspDebugScreenInit();
    pspDebugScreenPrintf("\n  Five Nights at Freddy's 2  /  PSP\n\n  Startup or read error %d\n\n",code);
    pspDebugScreenPrintf("  Check assets/images.pak, assets/hits.pak and audio/audio.pak.\n");
    pspDebugScreenPrintf("  Copy the whole FNAF2 folder to PSP/GAME.\n\n  Press X to exit.\n");
    while(!quit_signal) {
        SceCtrlData c;sceCtrlPeekBufferPositive(&c,1);
        if(c.Buttons&PSP_CTRL_CROSS)break;
        sceDisplayWaitVblankStart();
    }
}
static void run(void){
    uint64_t previous=sceKernelGetSystemTimeWide();
    int debt=16667;
    SceCtrlData c={0};
    while(!quit_signal&&!exiting&&!error_code) {
        if(suspended||resume_signal) {
            request_pause();save_if_needed();close_archive();
            while(suspended&&!quit_signal)sceKernelDelayThread(10000);
            resume_signal=0;previous=sceKernelGetSystemTimeWide();debt=16667;
        }
        uint64_t now=sceKernelGetSystemTimeWide();
        unsigned long long dt=now-previous;previous=now;
        if(dt>500000)dt=16667;
        debt+=dt;
        if(debt<16000){sceKernelDelayThread(500);continue;}
        sceCtrlPeekBufferPositive(&c,1);
        Pad p={(unsigned)c.Buttons,(int)c.Lx-128,(int)c.Ly-128};
        int old=scene_index;
        int n=0;
        do{
            game_tick(p);debt-=16667;++n;
            if(old!=scene_index){debt=0;previous=sceKernelGetSystemTimeWide();break;}
        }while(debt>=16667&&n<6&&!paused&&!error_code);
        if(paused||debt>250000)debt=0;
        render();
        scePowerTick(PSP_POWER_TICK_DISPLAY);
    }
}
#else
#include "probe_psp.inc"
#endif
int main(int argc,char **argv) {
    if(argc>0&&argv&&argv[0]){
        char base[512];snprintf(base,sizeof base,"%s",argv[0]);
        char *end=strrchr(base,'/');if(end){*end=0;chdir(base);}
    }
    callbacks();
    scePowerSetClockFrequency(333,333,166);
    sceCtrlSetSamplingCycle(0);sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
#ifdef TEST_BUILD
    trace=fopen("probe.log","w");
    if(trace){fprintf(trace,"boot\n");fflush(trace);}
#endif
    video_init();
    int result=game_init((unsigned)sceKernelGetSystemTimeWide()^(unsigned)time(NULL));
#ifdef TEST_BUILD
    if(trace){fprintf(trace,"init=%d\n",result);fflush(trace);}
#endif
    if(!result) {
        audio_start();run();audio_finish();
        result=error_code;
    }
    game_close();video_finish();
#ifdef TEST_BUILD
    if(trace){fprintf(trace,"done=%d\n",result);fclose(trace);}
#else
    if(result)fail(result);
#endif
    sceKernelExitGame();
    return 0;
}
