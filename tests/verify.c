/* Test-only driver. Never linked into the release EBOOT. */
#include "engine.c"
extern int write_shot(const char *);
static int errors,steps_done;
#define CHECK(q) do{if(!(q)) {printf("FAIL line %d: %s  scene=%d ticks=%d error=%d\n",__LINE__,#q,scene_index,ticks,error_code);errors++;}}while(0)
static void step(int n,unsigned p){
    for(int j=0;j<n&&!error_code&&!exiting;j++){game_tick((Pad){p,0,0});steps_done++;}
}
static void shot(const char *name){
    char file[128];snprintf(file,sizeof file,"%s.ppm",name);
    render();CHECK(write_shot(file));CHECK(!error_code);
}
static void click(unsigned key){step(1,key);step(1,0);}
static void start_night(int n){
    choose_scene(1);
    obj[16].value=n;
    choose_scene(3);
    step(4,0);
    CHECK(counter(123)==n);CHECK(counter(166)==12);
}
static void navigation(void) {
    const unsigned keys[4]={KEY_UP,KEY_RIGHT,KEY_DOWN,KEY_LEFT};
    int reach[13][13]={0},edges=0;
    for(int source=1;source<=12;source++){
        printf("CAM %02d",source);
        for(int d=0;d<4;d++){
            int next=next_camera(source,keys[d]);
            int a=camera_ids[source],b=camera_ids[next];
            int x=obj[b].x-obj[a].x,y=obj[b].y-obj[a].y;
            if(source!=next){
                CHECK((d==0&&y<0)||(d==1&&x>0)||(d==2&&y>0)||(d==3&&x<0));
                CHECK(x*x+y*y<=225*225);edges++;
            }
            reach[source][next]=1;
            obj[48].value=source;step(1,0);
            step(1,keys[d]);CHECK(counter(48)==next);
            step(24,keys[d]);CHECK(counter(48)==next);
            step(1,0);printf(" %02d",counter(48));
        }
        printf("\n");
    }
    for(int k=1;k<=12;k++)for(int i=1;i<=12;i++)for(int j=1;j<=12;j++)reach[i][j]|=reach[i][k]&&reach[k][j];
    for(int i=1;i<=12;i++)for(int j=1;j<=12;j++)CHECK(reach[i][j]);
    printf("Navigation 48 inputs, %d links, %d map edges. 144 reachability checks.\n",edges,48-edges);
}
static void controls_test(void) {
    start_night(2);
    step(45,0);shot("office");
    int charge=counter(107);
    step(3,KEY_R);CHECK(counter(83)==1);CHECK(counter(107)==charge-3);shot("beam");
    step(1,0);CHECK(!counter(83));
    for(int a=0;a<90;a++)game_tick((Pad){0,127,-127});
    CHECK(view_x==0);CHECK(pad.show>0);
    for(int k=0;k<200&&((pad.x>>8)>155||(pad.y>>8)<166);k++) {
        game_tick((Pad){0,(pad.x>>8)>155?-82:0,(pad.y>>8)<166?58:0});
    }
    CHECK(pointing(195));CHECK(view_x==0);shot("poster");
    click(KEY_CROSS);
    step(1,KEY_RIGHT);CHECK(view_x>0);step(19,KEY_RIGHT);CHECK(view_x==576);
    step(1,0);step(20,KEY_LEFT);CHECK(view_x==0);step(1,0);
    click(KEY_DOWN);CHECK(view_x==288);step(10,KEY_RIGHT);CHECK(view_x==576);
    printf("Pan test: 20 ticks each way, down center, no analog drift.\n");step(3,KEY_SQUARE);CHECK(varval(109,0)==1);shot("left");
    step(5,KEY_CIRCLE);CHECK(varval(110,0)==1);shot("right");step(2,0);
    click(KEY_DOWN);step(4,KEY_R);shot("hall");step(2,0);
    click(KEY_TRIANGLE);step(23,0);
    CHECK(counter(48)==9);shot("cam09");
    click(KEY_DOWN);CHECK(counter(48)==11);step(15,0);shot("cam11");
    step(4,KEY_R);CHECK(counter(83)==1);shot("camlight");step(2,0);
    obj[167].vars[0]=1000;
    pad.show=149;pad.x=30<<8;pad.y=60<<8;
    step(20,KEY_CROSS);CHECK(varval(167,0)==1100);shot("winding");
    step(3,0);CHECK(varval(167,0)==1100);
    step(2,KEY_LEFT);step(3,0);CHECK(counter(48)==10);
    int val=varval(167,0);step(5,KEY_CROSS);CHECK(varval(167,0)<=val);
    step(1,0);
    navigation();
    click(KEY_L);step(37,0);CHECK(!counter(48));CHECK(varval(104,0)==2);shot("mask");
    step(2,KEY_R);CHECK(counter(83)==0);
    click(KEY_L);step(24,0);CHECK(!varval(104,0));
    prefs.hold=1;step(25,KEY_L);CHECK(varval(104,0)==2);step(25,0);CHECK(!varval(104,0));prefs.hold=0;
    click(KEY_SELECT);int t=ticks;CHECK(paused);shot("pause");click(KEY_SELECT);shot("controls");step(8,0);CHECK(ticks==t);
    click(KEY_CIRCLE);click(KEY_CIRCLE);CHECK(!paused);
}
static void scenes_test(void) {
    for(int i=0;i<27;i++){
        choose_scene(i);step(3,0);
        char name[16];snprintf(name,sizeof name,"level%02d",i);
        if(entering)step(entering*60/1000+1,0);
        if(scene_index==i)shot(name);
        if(i==19||i==23||i==24||i==25){
            int id=i==19?322:i==23?380:i==24?408:430;
            if(i==25){step(315,0);CHECK(counter(441)==1);shot("ready25");}
            int x=obj[id].x,y=obj[id].y;
            step(30,KEY_RIGHT);
            printf("Minigame %d motion %d,%d to %d,%d\n",i,x,y,obj[id].x,obj[id].y);
            CHECK(x!=obj[id].x||y!=obj[id].y);
        }
        CHECK(!error_code);CHECK(!exiting);
    }
}
int main(void){
    if(game_init(935881)){printf("init failed\n");return 2;}
    memset(prefs.value,0,sizeof prefs.value);
    choose_scene(0);step(80,0);shot("warning");
    step(120,0);CHECK(scene_index==13);shot("dream");
    step(1470,KEY_LEFT);shot("dream2");step(710,0);CHECK(scene_index==1);shot("title");
    click(KEY_CROSS);step(170,0);CHECK(scene_index==8);shot("ad");
    click(KEY_CROSS);step(350,0);CHECK(scene_index==3);shot("first");
    int16_t block[1470];long peak=0;
    for(int k=0;k<64;k++){audio_render(block,735);for(int j=0;j<1470;j++)peak=maxi(peak,abs(block[j]));}
    printf("Mixer peak %ld\n",peak);CHECK(peak>50);
    controls_test();scenes_test();
    printf("pages=%d misses=%d errors=%d steps=%d\n",page_count,cache_misses,errors,steps_done);
    game_close();return errors?1:0;
}
