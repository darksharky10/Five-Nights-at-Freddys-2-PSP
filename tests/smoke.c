#include "engine.c"
void prepare_graphics(int f){(void)f;}
int load_graphics(void){return 1;}
void release_graphics(void){}
static void show(void) {
 printf("f%d t%d v%d | lvl%d night%d %dam cam%d Mon%d mask%d light%d power%d box%d attack%d scroll%d bg%d vis%d\n",
 scene_index,ticks,save_get(1),counter(16),counter(123),counter(166),counter(48),varval(96,0),varval(104,0),counter(83),counter(107),varval(167,0),counter(155),view_x,current_picture(80),obj[80].visible);
}
static void step(int n,unsigned p){
 for(int i=0;i<n&&!exiting&&!error_code;i++){game_tick((Pad){p,0,0});if(!ticks)show();}
}
int main(void) {
 if(game_init(1234))return 5;
 show();step(2700,0);show();
 step(1,KEY_CROSS);step(1,0);step(320,0);show();
 if(scene_index==8){step(10,KEY_CROSS);step(350,0);}
 show();
 if(scene_index!=3)choose_scene(3);
 step(10,0);show();step(3,KEY_R);show();step(1,0);show();
 step(1,KEY_TRIANGLE);step(25,0);show();
 step(1,KEY_RIGHT);step(1,0);show();step(5,KEY_R);show();
 step(1,KEY_L);step(36,0);show();step(1,KEY_L);step(28,0);show();
 for(int i=0;i<460&&scene_index==3&&!exiting&&!error_code;i++){
    step(60,0);
    if(!(i%30)||counter(155))show();
 }
 show();
 printf("end %d,error %d\n",exiting,error_code);
 game_close();return error_code;
}
