/* Deterministic off-device validation. Never include these state setters in a release build. */
#define main run_smoke_suite
#include "verify.c"
#undef main
static void reset_test(void) {
    exiting=error_code=paused=0;
    memset(carry,0,sizeof carry);
    scene_index=-1;last_buttons=0;dirty=0;
    memset(&prefs,0,sizeof prefs);prefs.volume=80;prefs.sensitivity=5;prefs.deadzone=24;prefs.wide=1;
}
static void night(int n,int maxAI) {
    reset_test();
    choose_scene(12);obj[16].value=n;
    for(int k=181;k<=190;k++)obj[k].value=maxAI;
    choose_scene(3);step(2,0);
    CHECK(counter(123)==n);CHECK(counter(166)==12);
}
static void hour_transition(int n) {
    night(n,20);
    const int power[]={0,7000,6000,5000,4000,3000,3000,3000};
    CHECK(counter(107)==power[n]);CHECK(counter(48)==0);
    if(n==7) {
        CHECK(counter(181)==20&&counter(190)==20);CHECK(counter(178)==10);
        for(int j=124;j<=132;j++)CHECK(counter(j)>=15);
    }
    obj[166].value=5;obj[165].vars[0]=69;ticks=4199;clock_time=ticks*1000/60;
    step(1,0);CHECK(scene_index==5);
    int end=0;
    while(end++<800&&scene_index==5)step(1,0);
    const int targets[]={0,2,13,13,13,9,10,11};
    printf("6 AM %d -> %d [%d updates] save %d,%d,%d\n",n,scene_index,end,save_get(1),save_get(2),save_get(3));
    CHECK(scene_index==targets[n]);
    if(n==5)CHECK(save_get(2)==1);
    if(n==6)CHECK(save_get(3)==1);
    CHECK(error_code==0);
}
static void death_routes(void) {
    int attackers[]={1,2,3,4,5,6,7,8,9,12};
    for(int i=0;i<10;i++) {
        night(6,0);
        obj[155].value=attackers[i];step(2,0);
        CHECK(obj[156].visible);CHECK(obj[156].anim->number==12+i);
        char f[20];snprintf(f,sizeof f,"attack%d",i);shot(f);
        step(52,0);CHECK(scene_index==4);
        step(301,0);CHECK(scene_index==6||scene_index==21);
    }
    printf("All ten attack branches checked\n");
}
static void chances(void) {
    reset_test();
    calendar_month=10;calendar_day=31;
    night(3,0);CHECK(obj[219].visible&&obj[220].visible);
    calendar_day=1;calendar_month=12;
    night(3,0);CHECK(!obj[219].visible&&!obj[220].visible);
    choose_scene(0);obj[3].value=1;obj[4].value=1;step(185,0);CHECK(scene_index==16);
    step(604,0);CHECK(scene_index==1);
    choose_scene(6);obj[4].value=1;click(KEY_CROSS);CHECK(scene_index==17);
    choose_scene(2);obj[4].value=1;step(220,0);CHECK(scene_index==18);
    for(int i=1;i<=5;i++){
        choose_scene(21);obj[373].value=i-1;step(120,0);
        int target[]={0,19,23,24,19,25};CHECK(scene_index==target[i]);
    }
    printf("Calendar, three rare screens and five minigame rolls checked\n");
}
static void customs(void){
    reset_test();choose_scene(1);
    step(1,KEY_SQUARE|KEY_CIRCLE|KEY_DOWN);step(2,0);
    CHECK(varval(21,0)==1&&varval(23,0)==1);
    for(int j=0;j<5&&counter(15)!=3;j++){printf("Title selection %d, var %d, night %d\n",counter(15),varval(19,0),counter(16));click(KEY_UP);}CHECK(counter(15)==3);
    click(KEY_CROSS);step(24,0);CHECK(scene_index==12);
    for(int n=1;n<=10;n++){
        printf("%d %s AI",counter(284),strings[obj[283].text]);
        for(int k=181;k<=190;k++)printf(" %d",counter(k));
        printf("\n");
        CHECK(counter(284)==n);click(KEY_RIGHT);
    }
    CHECK(counter(284)==1);
    click(KEY_TRIANGLE);
    for(int k=181;k<=190;k++)CHECK(counter(k)==20);
    click(KEY_START);step(215,0);CHECK(scene_index==3&&counter(123)==7);
    CHECK(counter(185)==20);CHECK(counter(190)==20);
}
static void minutes(void){
    for(int n=1;n<=7;n++){
        rng=2681+n;night(n,20);
        int frames=0,last=0;
        while(scene_index==3&&frames<25500&&!error_code&&!exiting){
            if(counter(155)!=0)last=counter(155);
            step(1,0);frames++;
        }
        printf("Passive night %d %.2fs first loss id=%d scene=%d\n",n,frames/60.,last,scene_index);
        CHECK(!error_code&&!exiting);CHECK(scene_index==4||scene_index==5);
    }
}
static void battery(void) {
    night(2,0);obj[107].value=15;
    step(20,KEY_R);CHECK(counter(107)==0);CHECK(counter(83)==0);
    step(1,0);step(3,KEY_R);CHECK(!counter(83));
    night(2,0);obj[167].vars[0]=500;
    step(60,0);CHECK(varval(167,0)==460);
    step(1,KEY_TRIANGLE);step(30,0);click(KEY_DOWN);CHECK(counter(48)==11);
    int v=varval(167,0);step(120,KEY_CROSS);CHECK(varval(167,0)==v+600);
    step(60,0);CHECK(varval(167,0)<v+600);
    CHECK(obj[177].visible);
    click(KEY_TRIANGLE);step(28,0);click(KEY_UP);CHECK(!obj[177].visible&&channel_volume(21)==0);
    night(4,0);put(&obj[117],obj[138].x,obj[138].y);
    step(5,KEY_R);CHECK(counter(83)==0);
    printf("Battery, BB, music box, phone mute checked\n");
}
static void progress_test(void){
    reset_test();
    prefs.value[1]=4;prefs.value[2]=1;prefs.value[19]=1;CHECK(write_progress());
    prefs.value[1]=5;CHECK(write_progress());
    memset(&prefs,0,sizeof prefs);CHECK(read_progress());CHECK(save_get(1)==5&&save_get(19)==1);
    /* Under TEST_BUILD, writes are redirected to the isolated QA directory. */
    FILE *f0=fopen("data/slot0.sav","rb"),*f1=fopen("data/slot1.sav","rb");
    if(!f0||!f1){CHECK(0);return;}
    uint32_t seq0[3],seq1[3];
    CHECK(fread(seq0,4,3,f0)==3);CHECK(fread(seq1,4,3,f1)==3);fclose(f0);fclose(f1);
    FILE *bad=fopen(seq0[2]>seq1[2]?"data/slot0.sav":"data/slot1.sav","wb");
    if(bad){fputs("partial",bad);fclose(bad);}
    CHECK(read_progress());CHECK(save_get(1)==4&&save_get(2)==1);
    printf("Two-slot recovery checked\n");
}
int main(void){
    if(game_init(935881)){printf("init failed\n");return 2;}
    for(int n=1;n<=7;n++)hour_transition(n);
    death_routes();chances();customs();battery();minutes();progress_test();
    int hits=0,seen=0;
    for(int k=0;k<NITEMS(rules);k++){hits+=fired[k]>0;seen+=visits[k]>0;}
    printf("Visited %d rows, fired %d of %d in deterministic tests. ticks=%d errors=%d\n",seen,hits,NITEMS(rules),steps_done,errors);
    game_close();return errors?1:0;
}
