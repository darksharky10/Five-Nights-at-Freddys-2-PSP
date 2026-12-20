/* Map PSP input to the original event targets. R has exactly one binding. */
typedef struct {
    unsigned held,pressed,repeated;
    int x,y,show,aim,click,mouse,prev_cam,hold_dir,dir_age;
    int mask_request,monitor_request,custom_focus,forget_ticks;
    uint8_t down[128],hit[128];
} Controls;
static Controls pad;
static unsigned last_buttons;
static int camera_ids[]={0,49,51,52,53,54,58,61,62,65,66,67,69};
static int pointing(int id) {
    if(pad.aim==id)return 1;
    if(scene_index==FR_GAME) {
        /* The two bottom-edge PC hover strips are reserved for the triggers
           and triangle. Scrolling and dragging a physical cursor must never
           accidentally remove the mask. */
        if(id==102||id==103||id==108)return 0;
        if(id==99)return 1;
        if(id==195 && pad.show && !counter(48) && !varval(104,0)) {
            int dx=(pad.x>>8)+view_x-obj[195].x;
            int dy=(pad.y>>8)-obj[195].y;
            return dx*dx+dy*dy<=14*14;
        }
        if(id==88||id==92||id==93||id==89||id==90||id==91) {
            if(pad.held&(KEY_SQUARE|KEY_CIRCLE))return 0;
            if(!(pad.held&(KEY_LEFT|KEY_RIGHT)))return 0;
            if(pad.held&(KEY_LEFT|KEY_RIGHT))
                return (pad.held&KEY_LEFT)?(id==88||id==92||id==93):(id==89||id==90||id==91);
        }
    }
    if(scene_index==FR_DREAM && (id==304||id==305)&& (pad.held&(KEY_LEFT|KEY_RIGHT)))
        return id==304?!!(pad.held&KEY_LEFT):!!(pad.held&KEY_RIGHT);
    if(!pad.show||pad.aim>=0)return 0;
    Actor *a=first_object(id);
    return a&&contains(bounds(a),(pad.x>>8)+scroll_of(a),pad.y>>8);
}
static void reset_controls(void) {
    memset(&pad,0,sizeof(pad));
    pad.x=512<<8;pad.y=384<<8;pad.aim=-1;pad.custom_focus=10;
}
static void set_key(int vk,int hold,int press){
    pad.down[vk]=(hold!=0);pad.hit[vk]=(press!=0);
}
static int axis(int x) {
    int t=abs(x),dz=prefs.deadzone;
    if(t<=dz)return 0;
    t=(t-dz)*120/(128-dz);
    int f=95+(t*t*(prefs.sensitivity+1))/12;
    return x<0?-f:f;
}
static int next_camera(int cam,unsigned keys) {
    /* Map neighbours follow the in-game floor plan, including the two vents.
       Columns: up, right, down, left. */
    static const char navigation[12][4]={
        {3,2,5,1},{4,12,6,1},{8,4,1,3},{7,10,2,3},
        {1,6,5,5},{2,6,6,5},{9,10,4,8},{8,7,3,8},
        {9,9,11,7},{9,11,12,4},{9,11,12,10},{11,12,12,10}
    };
    int d=(keys&KEY_UP)?0:(keys&KEY_RIGHT)?1:(keys&KEY_DOWN)?2:3;
    return navigation[clampi(cam,1,12)-1][d];
}
static void controls(Pad input,unsigned rising){
    unsigned b=input.buttons,p=rising;
    unsigned dir=b&(KEY_UP|KEY_DOWN|KEY_LEFT|KEY_RIGHT);
    memset(pad.down,0,sizeof(pad.down));memset(pad.hit,0,sizeof(pad.hit));
    pad.held=b;pad.pressed=p;pad.aim=-1;
    if(dir!=(unsigned)pad.hold_dir){pad.hold_dir=dir;pad.dir_age=0;}
    else if(dir)pad.dir_age++;
    pad.repeated=p|((pad.dir_age>=19&&(pad.dir_age-19)%8==0)?dir:0);
    int dx=axis(input.x),dy=axis(input.y);
    if(scene_index==FR_GAME&&(counter(48)||varval(96,0)||varval(104,0)||dir)) {dx=dy=0;pad.show=0;}
    if(dx||dy) {
        pad.x=clampi(pad.x+dx,0,1023<<8);pad.y=clampi(pad.y+dy,0,767<<8);
        pad.show=150;
    } else if(pad.show)pad.show--;
    pad.click=!!(p&KEY_CROSS);pad.mouse=!!(b&KEY_CROSS);
    set_key(17,b&KEY_R,p&KEY_R);
    int pair=(b&(KEY_SQUARE|KEY_CIRCLE))==(KEY_SQUARE|KEY_CIRCLE);
    set_key(67,pair,pair); set_key(68,pair,pair);
    if(scene_index==FR_TITLE){
        if(pair){
            set_key(49,b&KEY_UP,p&KEY_UP);set_key(50,b&KEY_DOWN,p&KEY_DOWN);
        } else {
            set_key(38,b&KEY_UP,pad.repeated&KEY_UP);set_key(40,b&KEY_DOWN,pad.repeated&KEY_DOWN);
            if(dir)pad.show=0;
        }
        if(!pad.show||p&KEY_START){
            set_key(13,b&(KEY_CROSS|KEY_START),p&(KEY_CROSS|KEY_START));pad.click=0;
        }
        if((b&(KEY_L|KEY_TRIANGLE))==(KEY_L|KEY_TRIANGLE))pad.forget_ticks++;
        else pad.forget_ticks=0;
        set_key(46,pad.forget_ticks>=180,0);
    } else if(scene_index==FR_GAME) {
        int cam=counter(48),mask=varval(104,0),monitor=varval(96,0);
        if(cam!=pad.prev_cam){pad.show=0;pad.prev_cam=cam;}
        if(p&KEY_L)pad.mask_request=29;
        if(p&KEY_TRIANGLE)pad.monitor_request=19;
        if(pad.mask_request>0)pad.mask_request--;
        if(pad.monitor_request>0)pad.monitor_request--;
        if(prefs.hold) {
            if(!(b&KEY_L)&&mask==2)pad.mask_request=2;
            if(!(b&KEY_L)&&mask==0)pad.mask_request=0;
            if((b&KEY_L)&&mask==2)pad.mask_request=0;
        }
        if(pad.mask_request && (mask==2||monitor==2)) {
            pad.aim=108;
            if(mask==2)pad.mask_request=0;
            pad.monitor_request=0;
        } else if(pad.mask_request&&!mask&&!monitor&&!cam) {
            pad.aim=103;pad.mask_request=0;pad.monitor_request=0;
        } else if(pad.monitor_request && (monitor==2||mask==2)) {
            pad.aim=108;
            if(monitor==2)pad.monitor_request=0;
        } else if(pad.monitor_request&&!mask&&!monitor&&!cam) {
            pad.aim=102;pad.monitor_request=0;
        }
        if(pad.aim>=0){pad.show=0;pad.mouse=pad.click=0;}
        else if(cam>=1&&cam<=12) {
            int nav=p&(KEY_UP|KEY_DOWN|KEY_LEFT|KEY_RIGHT);
            if(nav&&!(nav&(nav-1))){
                int dst=next_camera(cam,nav);
                pad.show=0;
                if(dst!=cam){pad.aim=camera_ids[dst];pad.click=1;}
            } else if(cam==11 && (b&KEY_CROSS)) {
                pad.aim=167;pad.mouse=1;pad.click=0;
            }
        } else if(!mask&&!monitor) {

            if(pair){
                set_key(107,b&KEY_CROSS,p&KEY_CROSS);
            } else if(b&(KEY_SQUARE|KEY_CIRCLE)){
                int left=!!(b&KEY_SQUARE);
                pad.aim=left?109:110;pad.mouse=1;
                pad.click=!!(p&(KEY_SQUARE|KEY_CIRCLE));pad.show=0;
                put(&obj[94],left?500:1100,obj[94].y);
            } else if((p&KEY_UP)&&obj[177].visible){
                pad.aim=177;pad.click=1;
            } else if(dir&(KEY_LEFT|KEY_RIGHT))pad.show=0;
            if(p&KEY_DOWN){put(&obj[94],800,obj[94].y);pad.show=0;}
        }
        if(!(b&KEY_SQUARE))obj[109].vars[0]=0;
        if(!(b&KEY_CIRCLE))obj[110].vars[0]=0;
    } else if(scene_index==FR_CUSTOM) {
        static const int plus[]={246,247,248,249,270,271,272,273,277,278,281};
        static const int minus[]={250,251,252,253,266,267,268,269,275,276,282};
        int f=pad.custom_focus;
        if(dir)pad.show=0;
        if(pad.repeated&KEY_UP)f=f==10?7:(f<5?10:f-5);
        if(pad.repeated&KEY_DOWN)f=f==10?2:(f>=5?10:f+5);
        if(f!=10){
            if(pad.repeated&KEY_LEFT)f=(f/5)*5+(f+4)%5;
            if(pad.repeated&KEY_RIGHT)f=(f/5)*5+(f+1)%5;
        }
        pad.custom_focus=f;
        if(p&KEY_START){pad.aim=244;pad.click=1;}
        else if(p&KEY_TRIANGLE){pad.aim=279;pad.click=1;pad.show=0;}
        else if(f==10 && (pad.repeated&(KEY_LEFT|KEY_RIGHT))) {
            pad.aim=(dir&KEY_RIGHT)?281:282;pad.click=1;
        } else if(!pad.show && (b&(KEY_CROSS|KEY_SQUARE))) {
            pad.aim=(b&KEY_CROSS)?plus[f]:minus[f];pad.mouse=1;
            pad.click=!!(p&(KEY_CROSS|KEY_SQUARE));
        }
    } else if(scene_index==19||scene_index==23||scene_index==24||scene_index==25) {
        set_key(87,(b&KEY_UP)||input.y<-48,0);set_key(83,(b&KEY_DOWN)||input.y>48,0);
        set_key(65,(b&KEY_LEFT)||input.x<-48,0);set_key(68,(b&KEY_RIGHT)||input.x>48,0);
        pad.show=0;
    } else {
        set_key(13,b&(KEY_START|KEY_CROSS),p&(KEY_START|KEY_CROSS));
        if(scene_index==FR_DREAM)pad.show=(dx||dy)?5:0;
        if(scene_index==8)set_key(27,b&KEY_CIRCLE,p&KEY_CIRCLE);
    }
}
