/* This file is linked only to the isolated self-test package. */
static FILE *trace;
void dump_display(const char *);
static void step_psp(int frames,unsigned key) {
    for(int k=0;k<frames&&!error_code;k++)game_tick((Pad){key,0,0});
}
static void capture(const char *file) {
    render();render();
    dump_display(file);
    if(trace){
        fprintf(trace,"%s f=%d t=%d cam=%d light=%d mask=%d power=%d box=%d err=%d\n",
            file,scene_index,ticks,counter(48),counter(83),varval(104,0),counter(107),varval(167,0),error_code);
        fflush(trace);
    }
}
static void run(void) {
    prefs.wide=1;step_psp(15,0);capture("warning.rgba");
    choose_scene(1);step_psp(38,0);capture("title.rgba");
    choose_scene(3);step_psp(40,0);capture("office.rgba");
    step_psp(10,KEY_RIGHT|KEY_R);capture("torch.rgba");
    step_psp(4,0);step_psp(1,KEY_TRIANGLE);step_psp(7,0);capture("flip.rgba");
    step_psp(24,0);capture("cam09.rgba");step_psp(1,KEY_DOWN);step_psp(21,0);capture("cam11.rgba");
    step_psp(15,KEY_CROSS);capture("wind.rgba");
    step_psp(2,0);step_psp(1,KEY_L);step_psp(45,0);capture("mask.rgba");
    step_psp(1,KEY_L);step_psp(30,0);step_psp(1,KEY_SELECT);capture("pause.rgba");step_psp(1,0);step_psp(1,KEY_CIRCLE);
    choose_scene(12);step_psp(10,0);capture("custom.rgba");
    choose_scene(13);step_psp(1390,KEY_LEFT);capture("dream.rgba");
    choose_scene(19);step_psp(40,KEY_RIGHT);capture("save.rgba");
    choose_scene(23);step_psp(43,KEY_RIGHT);capture("cake.rgba");
    choose_scene(24);step_psp(44,KEY_LEFT);capture("gifts.rgba");
    choose_scene(25);step_psp(322,KEY_RIGHT);capture("party.rgba");
    choose_scene(3);
    int before=sceKernelGetSystemTimeLow();
    for(int k=0;k<120;k++){
        step_psp(1,k%40<20?(KEY_R|KEY_RIGHT):KEY_LEFT);
        render();
    }
    if(trace)fprintf(trace,"120 frames elapsed_us=%u\n",sceKernelGetSystemTimeLow()-before);
}
