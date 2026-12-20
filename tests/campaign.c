/* Input-only long play. The agent can inspect variables when choosing buttons.
   No jumps in time, no artificial scene exits, no writes into the active night. */
#define main standalone_tests
#include "verify.c"
#undef main
static int near(int id,int marker){return obj[id].on&&obj[marker].on&&overlaps(&obj[id],&obj[marker]);}
static int first_attack;
static int simulate(int n,int maxai,int seed,int strategy){
    rng=(unsigned)seed;
    memset(carry,0,sizeof carry);
    scene_index=-1;exiting=paused=last_buttons=0;
    choose_scene(12);obj[16].value=n;
    for(int k=181;k<=190;k++)obj[k].value=maxai;
    choose_scene(3);
    int f=0,monitor=0,mask=0,bare=0,flash=0,cam=0,windtime=0;
    int maskage=0,lastwind=0,under=0;
    first_attack=0;
    while(scene_index==3&&f<25400&&!error_code&&!exiting){
        unsigned key=0;
        monitor=varval(96,0); mask=varval(104,0);cam=counter(48);
        int vent=near(117,137)||near(119,137)||near(114,137)||near(115,137);
        int danger=counter(140)||near(111,137)||near(112,137)||near(113,137)||near(116,137);
        int hall=near(120,135);
        int need=varval(167,0)<(n<3?1300:1650);
        if(counter(155)&&!first_attack)first_attack=counter(155);
        if(n==7&&seed==466 && f%60==0)printf(" t%03d h%d fox=%d/%d/%d v%d m%d mo%d c%d ve%d da%d box%d heat%d\n",f/60,hall,varval(120,1),varval(120,3),varval(120,9),counter(143),mask,monitor,cam,vent,danger,varval(167,0),counter(140));
        if(monitor==2){
            maskage=0;bare=0;
            if(danger||vent||alive(179))under++;
            else under=0;
            if((under>5 && (under>strategy||varval(167,0)>1820))||windtime>200||varval(167,0)>1990)
                key=(under||vent||danger||alive(179))?KEY_L:KEY_TRIANGLE;
            else if(cam==9)key=KEY_DOWN;
            else if(cam==7||cam==10)key=(last_buttons&KEY_RIGHT)?0:KEY_RIGHT;
            else if(cam==11){key=KEY_CROSS;windtime++;lastwind=f;}
        }else if(mask==2){
            maskage++;bare=0;
            if(!danger&&!vent&&maskage>2)key=KEY_L;
        }else if(!monitor&&!mask) {
            bare++;maskage=0;windtime=0;
            if(danger||vent||alive(179))key=KEY_L;
            else if((need&&bare>7&&f%300>=4&&f%300<236)||(varval(167,0)<900)||(f-lastwind>1100&&bare>40))key=KEY_TRIANGLE;
            else if((hall||varval(180,1)!=1)&&(f%60==59||f%60==5||f%60==35||bare==2))key=KEY_R;
            else if(bare==1)key=KEY_DOWN;
            if(key==KEY_R)flash++;
        }
        if(key==KEY_L&&last_buttons==KEY_L)key=0;
        game_tick((Pad){key,0,0});f++;
    }
    printf("Night %d AI %d seed %d: %s (%d ticks, attack %d, %d torch ticks)\n",n,maxai,seed,scene_index==5?"6AM":"loss",f,first_attack,flash);
    return scene_index==5;
}
int main(void){
    if(game_init(935881))return 2;
    int wins=0;
    for(int n=1;n<=7;n++){
        int ok=0;
        for(int k=0;k<12&&!ok;k++)ok=simulate(n,n==7?20:0,459+n+k*7,65+(k%5)*20);
        wins+=ok;
    }
    printf("Complete nights: %d / 7, error=%d\n",wins,error_code);
    game_close();return errors?1:0;
}
