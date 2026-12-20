#include "port.h"

typedef struct { int8_t type,code; uint8_t negative,cmp; uint16_t id; int a,b,c,d; } Operation;
typedef struct { uint16_t first; uint8_t nc,na; } Rule;
typedef struct { uint8_t number,dir,lo,hi,repeats,back; uint16_t first,count; } Anim;
typedef struct {
    uint16_t id; uint8_t type,global,visible,fixed,alpha,fx,obstacle;
    uint16_t fade,anim,nanim,ims,nims,route,nroute;
    int initial,low,high,style,w,h,text,font,align;
} Definition;
typedef struct { uint16_t def; int16_t x,y,layer,template_only; } Spawn;
typedef struct { int start,num,first,rules,w,h,fadein,fadeout; } Level;
typedef struct { int type,loop,reset,reverse,first,count; } Route;
typedef struct { int dx,dy,speed,length,wait,dir; } Segment;

#define MAX_ID 464
#define MAX_OBJECTS 608
#define MAX_RULES 800
#define EXPR_BASE 0x70000000
#define FR_GAME 3
#define FR_TITLE 1
#define FR_CUSTOM 12
#define FR_DREAM 13
typedef struct Actor {
    const Definition *d;
    const Anim *anim;
    int id,layer,order,next,x,y,on,visible,alpha;
    int vars[26];
    int value,high,blink,color,text;
    int frame,phase,dir,loops,finished,animend,custom_speed;
    int route,segment,reverse,dist,base_x,base_y,dx,dy,moving,move_speed,wait;
    int birth,selected;
} Actor;
typedef struct { uint32_t tag; int v[26]; int value; } Carry;
typedef struct { int x,y,w,h,im; } Rect;
static Actor obj[MAX_OBJECTS];
static Carry carry[MAX_ID];
static int next_free,order_id;
static uint32_t selections[MAX_ID],generation;
static int previous[MAX_RULES],once_done[MAX_RULES];
static unsigned char *masks;
static const Level *level;
static uint32_t rng;
static int calendar_day,calendar_month,requested=-1,ready,fade_ticks,entering,leaving,clock_before;
static int dirty,save_warning,save_countdown,settings_open,pause_item;
static int draw_random(int limit);
static int save_get(int index);
static void make_request(int number);
static void start_scene(int frame);
static void execute_rules(int at_start);
static void set_anim(Actor *a,int number);
static void move_select(Actor *a,int index);

int exiting,error_code,paused,scene_index=-1,ticks,clock_time,view_x;
Settings prefs;
#include "story.inc"
#include "images.inc"
const ImageDef *image_table = images;
int image_count=IMAGE_COUNT;

static int draw_random(int limit) {
    rng^=rng<<13; rng^=rng>>17; rng^=rng<<5;
    return limit>0?(int)(((uint64_t)rng*(unsigned)limit)>>32):0;
}
static inline int eval(int v) { return v>=EXPR_BASE ? eval_expr(v) : v; }
static int save_get(int index) {return (unsigned)index<20 ? prefs.value[index]:0;}
static void save_set(int index,int value) {
    if(index>0&&index<20&&prefs.value[index]!=value) {
        prefs.value[index]=value; dirty=1;
    }
}
void save_if_needed(void) {
    if(dirty) {
        if(write_progress()){dirty=0;save_warning=0;}
        else save_warning=1;
    }
}
static inline int compare(int a,int cmp,int b) {
    switch(cmp) {
    case 0:return a==b; case 1:return a!=b; case 2:return a<=b;
    case 3:return a<b; case 4:return a>=b; case 5:return a>b;
    default:return 0;
    }
}
#define FOR_ID(k,idnum) for(int k=(idnum); k>=0; k=obj[k].next)
static inline int eligible(int k) {
    const Actor *a=&obj[k];
    return a->on && (selections[a->id]!=generation || a->selected);
}
static Actor *first_object(int id) {
    if((unsigned)id>=MAX_ID)return NULL;
    FOR_ID(k,id) if(eligible(k))return &obj[k];
    return NULL;
}
static Actor *ref_object(int id) {
    Actor *a=first_object(id);
    return a?a:&obj[(unsigned)id<MAX_ID?id:0];
}
int alive(int id) {
    int n=0; FOR_ID(k,id) n+=obj[k].on;
    return n;
}
int varval(int id,int index) {return ref_object(id)->vars[index];}
int counter(int id) {return obj[id].value;}
int obj_x(int id){return ref_object(id)->x;}
int obj_y(int id){return ref_object(id)->y;}
static int picture(const Actor *a) {
    return a&&a->anim?pictures[a->anim->first+a->frame]:-1;
}
int current_picture(int id) {return picture(ref_object(id));}
static void set_anim(Actor *a,int number) {
    if(!a->d || !a->d->nanim)return;
    const Anim *start=animations+a->d->anim,*chosen=NULL;
    if(a->anim && a->anim->number==number && (a->anim->dir==a->dir || a->d->nanim==1))return;
    for(int k=0;k<a->d->nanim;k++) {
        const Anim *p=start+k;
        if(p->number!=number)continue;
        if(!chosen || p->dir==a->dir)chosen=p;
        if(p->dir==a->dir)break;
    }
    if(!chosen)chosen=start;
    if(a->anim==chosen)return;
    int keep=a->anim&&a->anim->number==chosen->number;
    a->anim=chosen;
    if(!keep||a->frame>=chosen->count){a->frame=0;a->phase=0;}
    a->loops=a->finished=a->animend=0;
}
static void animate(Actor *a) {
    const Anim *anim=a->anim;
    a->animend=0;
    if(!anim||a->finished||anim->count<2)return;
    int speed=a->custom_speed?a->custom_speed:anim->hi;
    a->phase+=speed;
    while(a->phase>=100) {
        a->phase-=100;
        if(++a->frame<anim->count)continue;
        a->loops++;
        if(anim->repeats && a->loops>=anim->repeats){
            a->frame=anim->count-1;
            a->animend=a->finished=1;break;
        }
        a->frame=mini(anim->back,anim->count-1);
    }
}
static void move_select(Actor *a,int index) {
    if(!a->d || index>=a->d->nroute)return;
    a->route=a->d->route+index;
    const Route *r=routes+a->route;
    a->dist=a->segment=a->reverse=a->wait=0;
    a->base_x=a->x; a->base_y=a->y;
    a->moving=(r->type==5 && r->count) || r->type==4;
    if(r->type==4){a->dx=draw_random(11)-5;a->dy=9;}
}
static void move_actor(Actor *a) {
    if(!a->moving)return;
    const Route *r=routes+a->route;
    if(r->type==4) {
        a->x+=a->dx/2; a->y+=maxi(1,a->move_speed/4); return;
    }
    if(a->wait>0){--a->wait;return;}
    const Segment *s=segments+r->first+a->segment;
    /* Clickteam path speeds in hundredths of a pixel per 50 Hz movement tick.
       Use fixed-point sub-pixel travel and rescale to the 60 Hz simulation. */
    a->dist+=maxi(1,s->speed)*5;
    for(int guard=0;guard<64;guard++) {
        int length=maxi(1,s->length)*48, sign=a->reverse?-1:1;
        if(a->dist<length) {
            a->x=a->base_x+sign*a->dist*s->dx/length;
            a->y=a->base_y+sign*a->dist*s->dy/length;
            break;
        }
        a->dist-=length;
        a->base_x+=sign*s->dx; a->base_y+=sign*s->dy;
        a->x=a->base_x; a->y=a->base_y;
        a->segment+=sign;
        if(a->segment<0||a->segment>=r->count) {
            if(r->reverse&&!a->reverse){a->reverse=1;a->segment=r->count-1;}
            else if(!r->loop){a->moving=0;break;}
            else {
                if(r->reset&&!a->reverse) {
                    for(int j=0;j<r->count;j++){
                        a->base_x-=segments[r->first+j].dx;
                        a->base_y-=segments[r->first+j].dy;
                    }
                }
                a->segment=a->reverse=0;
            }
        }
        if(s->wait) {a->wait=s->wait*60/1000;break;}
        s=segments+r->first+a->segment;
    }
}
static void put(Actor *a,int x,int y) {
    a->base_x+=x-a->x; a->base_y+=y-a->y;
    a->x=x;a->y=y;
}
static Actor *spawn(const Definition *d,int x,int y,int layer,int active) {
    int id=d->id,k=id;
    if(!active&&obj[k].d)return NULL;
    int previous_slot=-1;
    while(obj[k].on) {
        if(obj[k].next==-1){
            if(next_free>=MAX_OBJECTS){error_code=12;return NULL;}
            obj[k].next=next_free++;
        }
        previous_slot=k;
        k=obj[k].next;
    }
    Actor *a=&obj[k];
    int next=a->next;
    memset(a,0,sizeof(*a)); a->next=next; a->id=id;
    a->d=d;a->x=x;a->y=y;a->layer=layer;a->order=++order_id;a->on=active;
    a->visible=d->visible; a->alpha=d->alpha; a->text=d->text;
    a->birth=ticks; a->high=d->high; a->value=d->initial;
    if(d->global&&carry[id].tag) {
        memcpy(a->vars,carry[id].v,sizeof(a->vars));
        a->value=carry[id].value;
    }
    if(d->nanim)set_anim(a,0);
    if(d->nroute)move_select(a,0);
    (void)previous_slot;
    return a;
}
static Rect bounds(const Actor *a) {
    int im=a->d->type==1?pictures[a->d->ims]:picture(a);
    Rect r={a->x,a->y,0,0,im};
    if(im>=0){
        const ImageDef *p=images+im;
        if(a->d->type!=1) {r.x-=p->hx;r.y-=p->hy;}
        r.w=p->width;r.h=p->height;
    } else {r.w=a->d->w;r.h=a->d->h;}
    return r;
}
static inline int contains(Rect r,int x,int y) {
    if((unsigned)(x-r.x)>=(unsigned)r.w||(unsigned)(y-r.y)>=(unsigned)r.h)return 0;
    int mask=r.im>=0?images[r.im].mask:-1;
    if(mask<0)return 1;
    return (masks[mask+(y-r.y)*((r.w+7)>>3)+((x-r.x)>>3)]>>((x-r.x)&7))&1;
}
static int overlaps(const Actor *a,const Actor *b) {
    if(a->layer!=b->layer)return 0;
    Rect r=bounds(a),q=bounds(b);
    int x0=maxi(r.x,q.x),x1=mini(r.x+r.w,q.x+q.w);
    int y0=maxi(r.y,q.y),y1=mini(r.y+r.h,q.y+q.h);
    if(x1<=x0||y1<=y0)return 0;
    if((r.im<0||images[r.im].mask<0)&&(q.im<0||images[q.im].mask<0))return 1;
    for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++)
        if(contains(r,x,y)&&contains(q,x,y))return 1;
    return 0;
}
static int obstacle(Actor *a) {
    for(int k=0;k<next_free;k++){
        Actor *other=&obj[k];
        if(other->on&&other->d->type==1&&other->d->obstacle==1&&overlaps(a,other))return 1;
    }
    return 0;
}
static int scroll_of(const Actor *a) {
    if(a->d->fixed||(scene_index==FR_GAME&&a->layer>=4))return 0;
    return view_x;
}
#include "controls.inc"
/* Per-rule object selection. Conditions on clones narrow the set used by
   later conditions and actions in that same row (e.g. feeding one child). */
static int filter_overlap(int left,int right,int invert) {
    if(obj[left].next<0&&obj[right].next<0){
        int ok=obj[left].on&&obj[right].on&&overlaps(&obj[left],&obj[right]);
        return invert?!ok:ok;
    }
    int any=0,matched[128],nb=0;
    FOR_ID(k,left){
        int seen=0,valid=eligible(k);
        if(valid) FOR_ID(j,right) {
            if(eligible(j)&&overlaps(&obj[k],&obj[j])) {
                seen=1;
                if(!invert&&nb<NITEMS(matched))matched[nb++]=j;
            }
        }
        obj[k].selected=valid && (seen!=invert);
        any+=obj[k].selected;
    }
    selections[left]=generation;
    if(!invert){
        selections[right]=generation;
        FOR_ID(j,right)obj[j].selected=0;
        for(int i=0;i<nb;i++)obj[matched[i]].selected=1;
    }
    return !!any;
}
static int filter_object(const Operation *op) {
    int id=op->id,code=op->code,ok=0;
    if(code==-32)return compare(alive(id),op->cmp,eval(op->a));
    if(code==-4)return filter_overlap(id,op->a,op->negative);
    if(code==-34) {
        int n=0,pick=-1;
        FOR_ID(k,id)if(eligible(k))n++;
        if(!n)return 0;
        int choice=draw_random(n);
        FOR_ID(k,id)if(eligible(k)&&choice--==0){pick=k;break;}
        FOR_ID(k,id)obj[k].selected=k==pick;
        selections[id]=generation;
        return 1;
    }
    FOR_ID(k,id) {
        Actor *a=obj+k;
        int match=0;
        if(!eligible(k)){a->selected=0;continue;}
        switch(code) {
        case -2:match=a->animend&&a->anim&&a->anim->number==op->a;break;
        case -7:match=!a->moving;break;
        case -17:match=compare(a->x,op->cmp,eval(op->a));break;
        case -22:match=a->y>level->h+8||a->x< -80||a->x>level->w+80;break;
        case -23:match=obstacle(a);break;
        case -27:match=compare(a->vars[op->a],op->cmp,eval(op->b));break;
        case -29:match=a->visible;break;
        default:error_code=15;break;
        }
        a->selected=match!=op->negative;
        ok|=a->selected;
    }
    selections[id]=generation;
    return ok;
}
static int test_condition(const Operation *op) {
    int valid=0;
    switch(op->type) {
    case -6:
        switch(op->code){
        case -8:valid=pad.mouse;break;
        case -7:valid=pad.click&&pointing(op->b);break;
        case -5:valid=pad.click;break;
        case -4:valid=pointing(op->a);break;
        case -2:valid=pad.down[op->a];break;
        case -1:valid=pad.hit[op->a];break;
        }
        break;
    case -4:
        if(op->code==-8) {
            valid=(clock_time/op->a!=clock_before/op->a);
            if(scene_index==FR_CUSTOM && op->a==100 && pad.aim>=0 && pad.click)valid=1;
        } else valid=clock_time>=op->a&&clock_before<op->a;
        break;
    case -3:valid=1;break;
    case -1:
        if(op->code==-3) {
            int v=eval(op->a);valid=compare(v,op->cmp,eval(op->b));
        } else valid=1;
        break;
    case 2:return filter_object(op);
    case 7:valid=compare(counter(op->id),op->cmp,eval(op->a));break;
    default:error_code=16;break;
    }
    return !!valid!=op->negative;
}
static void counter_set(Actor *a,int v) {a->value=clampi(v,a->d->low,a->high);}
static void sprite_action(Actor *a,const Operation *op) {
    int value=eval(op->a);
    switch(op->code) {
    case 1:{
        Actor *ref=value<0?NULL:(value==a->id?a:first_object(value));
        if(value<0||ref) {
            /* The three pan zones on each edge each move 10 source pixels.
               Holding one horizontal direction traverses the office in 20 ticks. */
            int dx=op->b;
            if(scene_index==FR_GAME&&a->id==94&&ref==a)dx*=2;
            int x=dx+(ref?ref->x:0);
            if(scene_index==FR_GAME&&a->id==94)x=clampi(x,500,1100);
            put(a,x,op->c+(ref?ref->y:0));
        }
        break;
    }
    case 3:put(a,a->x,value);break;
    case 6:a->move_speed=value;break;
    case 13:move_select(a,value);break;
    case 17:set_anim(a,value);break;
    case 19:a->custom_speed=value;break;
    case 23:
        if(value>0) {
            a->dir=__builtin_ctz((unsigned)value);
            set_anim(a,a->anim?a->anim->number:0);
        }
        break;
    case 24:a->on=0;break;
    case 26:a->visible=0;break;
    case 27:a->visible=1;break;
    case 28:a->blink=value;a->visible=1;break;
    case 31:a->vars[value]=eval(op->b);break;
    case 32:a->vars[value]+=eval(op->b);break;
    case 33:a->vars[value]-=eval(op->b);break;
    case 58:a->order=++order_id;break;
    case 65:a->alpha=clampi(value,0,255);break;
    case 80:counter_set(a,value);break;
    case 81:counter_set(a,a->value+value);break;
    case 82:counter_set(a,a->value-value);break;
    case 84:a->high=value;counter_set(a,a->value);break;
    case 85:a->color=value;break;
    case 88:a->text=value;break;
    default:error_code=17;break;
    }
}
static void perform(const Operation *op) {
    int id=op->id;
    switch(op->type){
    case -5:{
        int ref=op->a;
        Actor *where=ref>=0?first_object(ref):NULL;
        if(ref>=0&&!where)break;
        const Definition *d=obj[op->d].d;
        if(!d){error_code=18;break;}
        Actor *created=spawn(d,(where?where->x:0)+op->b,(where?where->y:0)+op->c,where?where->layer:id,1);
        if(created){
            selections[op->d]=generation;
            FOR_ID(k,op->d)obj[k].selected=(&obj[k]==created);
        }
        break;
    }
    case -3:
        switch(op->code){
        case 0:make_request(scene_index+1);break;
        case 2:make_request(op->a);break;
        case 4:exiting=1;break;
        case 7:view_x=clampi((op->a<0?0:obj_x(op->a))+op->b-512,0,level->w-1024);break;
        case 8:view_x=clampi(eval(op->a)-512,0,level->w-1024);break;
        }
        break;
    case -2:
        switch(op->code){
        case 1:audio_stop();break;
        case 11:audio_play(op->a,eval(op->b),0);break;
        case 12:audio_play(op->a,eval(op->b),1);break;
        case 17:audio_volume(eval(op->a),eval(op->b));break;
        case 20:master_gain=clampi(eval(op->a),0,100);break;
        }
        break;
    case 33:
        /* All file and group actions use the same local game save. */
        if(op->code==87)save_set(eval(op->a),eval(op->b));
        break;
    case 2:case 3:case 7:
        FOR_ID(k,id)if(eligible(k))sprite_action(&obj[k],op);
        break;
    default:error_code=19;
    }
}
#ifdef TEST_BUILD
unsigned int visits[NITEMS(rules)];
unsigned int fired[NITEMS(rules)];
#endif
static void execute_rules(int at_start) {
    for(int j=0;j<level->rules;j++){
        const Rule *row=&rules[level->first+j];
        const Operation *first=&operations[row->first];
        int start=(first->type==-3&&first->code==-1);
        if(start!=at_start||once_done[j])continue;
        if(++generation==0){memset(selections,0,sizeof(selections));generation=1;}
        int ok=1,edge=0,once=0;
#ifdef TEST_BUILD
        visits[level->first+j]++;
#endif
        for(int k=0;k<row->nc;k++) {
            const Operation *op=first+k;
            if(op->type==-1&&op->code==-7){edge=1;continue;}
            if(op->type==-1&&op->code==-6){once=1;continue;}
            if(!test_condition(op)){ok=0;break;}
        }
        int fire=ok&&(!edge||!previous[j]);
        previous[j]=ok;
        if(!fire)continue;
#ifdef TEST_BUILD
        fired[level->first+j]++;
#endif
        once_done[j]=once;
        for(int k=0;k<row->na;k++)perform(first+row->nc+k);
    }
    generation++;
}
static void make_request(int index) {
    if(requested<0 && index>=0 && index<NITEMS(levels))requested=index;
}
static void start_scene(int frame) {
    if(scene_index>=0) {
        for(int j=0;j<MAX_ID;j++){
            Actor *a=&obj[j];
            if(!a->d||!a->d->global)continue;
            carry[j].tag=1;
            memcpy(carry[j].v,a->vars,sizeof(a->vars));carry[j].value=a->value;
        }
    }
    memset(obj,0,sizeof(obj));
    for(int j=0;j<MAX_OBJECTS;j++)obj[j].next=-1;
    next_free=MAX_ID;order_id=0;
    memset(previous,0,sizeof(previous));memset(once_done,0,sizeof(once_done));
    memset(selections,0,sizeof(selections));generation=1;
    ticks=clock_time=view_x=clock_before=0;
    scene_index=frame;level=levels+frame;requested=-1;
    entering=level->fadein;leaving=fade_ticks=0;
    reset_controls();
    for(int j=0;j<level->num;j++){
        const Spawn *s=spawns+level->start+j;
        spawn(&defs[s->def],s->x,s->y,s->layer,!s->template_only);
    }
    if(ready)prepare_graphics(frame);
    execute_rules(1);execute_rules(0);
    save_if_needed();
}
void choose_scene(int index) {
    if(index>=0&&index<NITEMS(levels))start_scene(index);
}
void request_pause(void) {
    if(!paused){paused=1;pause_item=0;settings_open=0;}
}
static void handle_pause(unsigned p) {
    if(p&KEY_SELECT){settings_open=!settings_open;return;}
    if(p&(KEY_START|KEY_CIRCLE)) {
        if(settings_open){settings_open=0;return;}
        paused=0;save_if_needed();return;
    }
    if(settings_open){if(p&KEY_CROSS)settings_open=0;return;}
    if(p&KEY_UP)pause_item=(pause_item+8)%9;
    if(p&KEY_DOWN)pause_item=(pause_item+1)%9;
    int change=(p&KEY_LEFT)?-1:(p&(KEY_RIGHT|KEY_CROSS))?1:0;
    if(!change)return;
    switch(pause_item){
    case 0:if(p&KEY_CROSS)paused=0;break;
    case 1:prefs.hold^=1;dirty=1;break;
    case 2:prefs.wide^=1;dirty=1;break;
    case 3:prefs.sensitivity=clampi(prefs.sensitivity+change,1,9);dirty=1;break;
    case 4:prefs.deadzone=clampi(prefs.deadzone+change*4,8,64);dirty=1;break;
    case 5:prefs.volume=clampi(prefs.volume+change*10,0,100);dirty=1;break;
    case 6:settings_open=1;break;
    case 7:if(p&KEY_CROSS){paused=0;start_scene(FR_TITLE);}break;
    case 8:if(p&KEY_CROSS)exiting=1;break;
    }
    if(!paused)save_if_needed();
}
void game_tick(Pad input) {
    unsigned p=input.buttons&~last_buttons;
    last_buttons=input.buttons;
    if(exiting||error_code)return;
    if(paused){handle_pause(p);return;}
    if((p&KEY_SELECT) || ((p&KEY_START)&&scene_index!=FR_TITLE&&scene_index!=FR_CUSTOM&&scene_index!=0&&scene_index!=8)) {
        request_pause();return;
    }
    if(leaving) {
        if(++fade_ticks*1000>=leaving*60)start_scene(requested);
        return;
    }
    if(entering){
        if(++fade_ticks*1000<entering*60)return;
        entering=0;fade_ticks=0;
    }
    ticks++;clock_before=clock_time;clock_time=ticks*1000/60;
    for(int k=0;k<next_free;k++){
        Actor *a=&obj[k];if(!a->on||a->d->type!=2)continue;
        move_actor(a);animate(a);
    }
    controls(input,p);
    execute_rules(0);
    if(requested>=0) {
        if(level->fadeout){leaving=level->fadeout;fade_ticks=0;}
        else start_scene(requested);
    }
    if(dirty&&++save_countdown>=30){save_countdown=0;save_if_needed();}
}
int game_init(unsigned int seed) {
    rng=seed?seed:13;
    time_t when=time(NULL);
    struct tm *tm=localtime(&when);
    calendar_day=tm?tm->tm_mday:1;calendar_month=tm?tm->tm_mon+1:1;
    memset(&prefs,0,sizeof(prefs));
    prefs.sensitivity=5;prefs.deadzone=24;prefs.volume=90;prefs.wide=1;
    read_progress();
    masks=(unsigned char*)malloc(MASK_BYTES);
    FILE *f=fopen("assets/hits.pak","rb");
    int ok=f&&masks&&fread(masks,1,MASK_BYTES,f)==MASK_BYTES;
    if(f)fclose(f);
    if(!ok)return 1;
    if(!audio_init())return 2;
    if(!load_graphics())return 3;
    ready=1;
    start_scene(0);return error_code;
}
void game_close(void) {
    save_if_needed();
    free(masks);masks=NULL;release_graphics();audio_deinit();ready=0;
}

#include "cache.inc"
#include "draw.inc"
