#include "font.inc"
static int viewport_left,viewport_width;
static int px(int x){return viewport_left+((x*viewport_width+524800)>>10)-512;}
static int py(int y){return (y*272+768*512+384)/768-512;}
static int textWidth(const char *s,int scale){
    int w=0;
    for(;*s;s++)if((unsigned char)*s>=32&&(unsigned char)*s<=126)w+=(glyphs[(int)*s-32][0]*scale+50)/100;
    return w;
}
static void label(int x,int y,int scale,uint32_t color,const char *s) {
    for(;*s;s++){
        if((unsigned char)*s<32||(unsigned char)*s>126)continue;
        const uint16_t *d=glyphs[(int)*s-32];
        int w=(d[0]*scale+50)/100;
        if(*s!=' ')video_glyph(x,y,w,(14*scale+50)/100,d,color);
        x+=w;
    }
}
static void center_label(int x,int y,int scale,uint32_t color,const char *s) {
    label(x-textWidth(s,scale)/2,y,scale,color,s);
}
static void frame_box(int x,int y,int w,int h,uint32_t color) {
    video_rect(x,y,w,1,color);video_rect(x,y+h-1,w,1,color);
    video_rect(x,y,1,h,color);video_rect(x+w-1,y,1,h,color);
}
static void blit(int im,int x,int y,int opacity,int add,int curve) {
    if(im<0||opacity<=0)return;
    const ImageDef *def=images+im;
    int x0=px(x),y0=py(y),x1=px(x+def->width),y1=py(y+def->height);
    if(x1<=viewport_left||x0>=viewport_left+viewport_width||y1<=0||y0>=272)return;
    const uint8_t *data=fetch(im);
    if(data)video_texture(im,data,x0,y0,maxi(1,x1-x0),maxi(1,y1-y0),opacity,add,curve);
}
static void display_counter(const Actor *a,int x,int y,int opacity) {
    const Definition *d=a->d;
    if(d->style==1&&d->nims>=10){
        if(y<0||y>818||x<0||x>1200)return;
        int n=abs(a->value);
        do{
            int id=pictures[d->ims+n%10];
            x-=images[id].width;
            blit(id,x,y-images[id].height,opacity,0,0);
            n/=10;
        }while(n>0);
    }else if(d->style==4&&d->nims) {
        int range=maxi(1,a->high-d->low);
        int k=clampi((a->value-d->low)*(d->nims-1)/range,0,d->nims-1);
        int id=pictures[d->ims+k];
        blit(id,x-images[id].hx,y-images[id].hy,opacity,0,0);
    }else if(d->style==3&&a->value>0){
        int w=(a->value-d->low)*d->w/maxi(1,a->high-d->low);
        video_rect(px(x),py(y),px(w)-px(0),py(d->h),0xff000000u|a->color);
    }
}
static void actor_draw(Actor *a) {
    const Definition *d=a->d;
    if(!a->visible||d->type>=32||a->alpha>=255 ||(a->blink&&((clock_time/a->blink)&1)))return;
    int opacity=255-a->alpha;
    if(d->fade>0)opacity=opacity*clampi(255-(ticks-a->birth)*4250/d->fade,0,255)/255;
    int x=a->x-scroll_of(a),y=a->y;
    if(d->type==7){display_counter(a,x,y,opacity);return;}
    if(d->type==3){
        if(x>=1024||x+d->w<=0||y>=768||y+d->h<=0)return;
        const char *txt=strings[a->text];
        int scale=d->id==283?115:100;
        int sx=px(x),sy=py(y);
        if(d->align&1)sx=px(x+d->w/2)-textWidth(txt,scale)/2;
        if(d->align&4)sy=py(y+d->h/2)-7;
        label(sx,sy,scale,RGBA(255,255,255,opacity),txt);
        return;
    }
    int im=d->type==1?pictures[d->ims]:picture(a);
    if(im<0)return;
    if(d->type==2){x-=images[im].hx;y-=images[im].hy;}
    if(scene_index==FR_GAME) {
        if(d->id==191){label(px(x),py(y)-3,83,WHITE,"Hold R to use flashlight");return;}
        if(d->id==169){center_label(px(x+77),py(y)-2,76,WHITE,"HOLD X");return;}
    }
    if((d->id==364||d->id==435) && im==646){
        center_label(px(x+129),py(y+72),95,WHITE,"D-PAD / STICK");return;
    }
    int curve=(scene_index==FR_GAME && a->layer<2 && !d->fixed) ||
              (scene_index==FR_DREAM && a->layer==0 && !d->fixed);
    blit(im,x,y,opacity,d->fx==9,curve);
}
static void overlay(void) {
    if(scene_index==FR_CUSTOM&&!pad.show){
        int f=pad.custom_focus;
        if(f==10)frame_box(px(132),py(653),px(756)-px(132),py(102),RGB(155,224,210));
        else {
            int id=285+f;
            Rect q=bounds(&obj[id]);
            frame_box(px(q.x)-2,py(q.y)-2,px(q.x+q.w)-px(q.x)+4,py(q.h)+4,RGB(165,255,214));
        }
    }
    if(scene_index==FR_GAME&&counter(48)>0){
        int c=counter(48);
        if(c<=12){
            Actor *a=&obj[camera_ids[c]];
            frame_box(px(a->x-33),py(a->y-23),px(a->x+33)-px(a->x-33),py(46),RGB(165,255,193));
        }
    }
    if(pad.show&&(scene_index==1||scene_index==3||scene_index==12)) {
        int x=px(pad.x>>8),y=py(pad.y>>8);
        video_rect(x-5,y-1,11,3,BLACK);video_rect(x-1,y-5,3,11,BLACK);
        video_rect(x-5,y,11,1,WHITE);video_rect(x,y-5,1,11,WHITE);
    }
    if(scene_index==1&&pad.forget_ticks>10){
        video_rect(78,187,324,49,BLACK);
        center_label(240,198,92,WHITE,"Hold L + Triangle to clear local progress");
        video_rect(100,220,clampi(pad.forget_ticks,0,235)*280/235,2,RGB(245,106,89));
    }
}
static void pause_draw(void) {
    uint32_t mint=RGB(158,240,217),muted=RGB(163,175,179);
    video_rect(0,0,480,272,RGBA(0,0,0,192));
    video_rect(72,10,336,252,RGB(12,16,19));
    video_rect(72,10,3,252,mint);
    label(92,23,115,WHITE,settings_open?"Controls":"Paused");
    label(319,25,85,muted,"FNAF 2  /  PSP");
    video_rect(92,47,295,1,RGB(56,67,70));
    if(settings_open){
        const char *names[]={"R","L","Triangle","Square / Circle","D-pad","X","Analog stick","Up / Down","Start / Select"};
        const char *terms[]={"Hold flashlight","Freddy mask","Camera monitor","Left / right vent lights","Look or change camera","Interact / wind CAM 11","Point at hidden objects","Mute call / center view","Pause / settings"};
        if(scene_index==FR_CUSTOM){
            names[0]="D-pad";terms[0]="Choose a character";
            names[1]="Square / X";terms[1]="Decrease / increase AI";
            terms[2]="Set all to 20";names[3]="Start";terms[3]="Begin night";
            names[4]="Left / Right";terms[4]="Change preset on last row";
            terms[5]="Click with cursor";
        }
        for(int i=0;i<9;i++){
            label(92,56+19*i,94,mint,names[i]);
            label(219,56+19*i,94,WHITE,terms[i]);
        }
        label(92,235,88,muted,"Circle   Back");
    }else {
        char sensitivity[12],zone[12],vol[12];
        snprintf(sensitivity,sizeof sensitivity,"%d / 9",prefs.sensitivity);
        snprintf(zone,sizeof zone,"%d",prefs.deadzone);
        snprintf(vol,sizeof vol,"%d%%",prefs.volume);
        const char *names[]={"Resume","Mask (L)","Display","Stick speed","Dead zone","Volume","Controls","Main menu","Exit game"};
        const char *options[]={"",prefs.hold?"Hold":"Toggle",prefs.wide?"Wide":"Original 4:3",sensitivity,zone,vol,"","",""};
        for(int i=0;i<9;i++){
            int y=55+19*i;
            if(i==pause_item)video_rect(87,y-2,304,18,RGB(33,62,60));
            label(95,y,98,i==pause_item?mint:WHITE,names[i]);
            label(383-textWidth(options[i],95),y,95,i==pause_item?mint:muted,options[i]);
        }
        label(93,235,85,muted,"X   Choose     Left / Right   Adjust     Circle   Back");
    }
}
static int draw_order[MAX_OBJECTS];
void render(void) {
    epoch++;
    viewport_width=prefs.wide?480:362;viewport_left=(480-viewport_width)/2;
    video_begin();
    video_clip(viewport_left,viewport_width);
    int end=0;
    for(int k=0;k<next_free;k++){
        if(!obj[k].on||!obj[k].visible)continue;
        int j=end++,key=obj[k].layer*1000000+obj[k].order;
        while(j>0){
            Actor *before=&obj[draw_order[j-1]];
            if(before->layer*1000000+before->order<=key)break;
            draw_order[j]=draw_order[j-1];j--;
        }
        draw_order[j]=k;
    }
    for(int j=0;j<end;j++)actor_draw(obj+draw_order[j]);
    overlay();
    video_clip(0,480);
    if(entering||leaving) {
        int t=clampi(fade_ticks*4250/(entering?entering:leaving),0,255);
        video_rect(0,0,480,272,RGBA(0,0,0,entering?255-t:t));
    }
    if(paused)pause_draw();
    if(save_warning)label(10,253,90,RGB(255,120,110),"Could not write progress. Check Memory Stick.");
    video_end();
}
