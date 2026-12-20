/* Native 480x272 renderer. Large textures use indexed color and are emitted
 * as strips fitting the GE's 512-texel coordinate range. */
#include "port.h"
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspge.h>
#include <pspctrl.h>
static uint32_t list[65536] __attribute__((aligned(64)));
static int clip_width=480,clip_x=0;
static unsigned char *draw_address;
static uint16_t glyph_tex[96][16*16] __attribute__((aligned(64)));
static const uint16_t *glyph_keys[96];
static int glyph_count;
typedef struct {float u,v;uint32_t color;float x,y,z;} Vertex;
typedef struct {uint32_t color;float x,y,z;} Flat;
#define VERTEX_TYPE (GU_TEXTURE_32BITF|GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_2D)
static void normal_blend(void) {
    sceGuBlendFunc(GU_ADD,GU_SRC_ALPHA,GU_ONE_MINUS_SRC_ALPHA,0,0);
}
int video_init(void) {
    sceGuInit();
    sceGuStart(GU_DIRECT,list);
    sceGuDrawBuffer(GU_PSM_8888,(void*)0,512);
    sceGuDispBuffer(WIDTH,HEIGHT,(void*)(512*272*4),512);
    sceGuOffset(2048-240,2048-136);
    sceGuViewport(2048,2048,WIDTH,HEIGHT);
    sceGuScissor(0,0,480,272);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDisable(GU_DEPTH_TEST);sceGuDisable(GU_CULL_FACE);
    sceGuDisable(GU_ALPHA_TEST);sceGuDisable(GU_LIGHTING);
    sceGuDisable(GU_STENCIL_TEST);
    sceGuShadeModel(GU_SMOOTH);
    sceGuEnable(GU_BLEND);normal_blend();
    sceGuTexFunc(GU_TFX_MODULATE,GU_TCC_RGBA);
    sceGuTexFilter(GU_LINEAR,GU_LINEAR);
    sceGuTexWrap(GU_CLAMP,GU_CLAMP);
    sceGuTexScale(1,1);sceGuTexOffset(0,0);
    sceGuClearColor(BLACK);sceGuClear(GU_COLOR_BUFFER_BIT);
    sceGuFinish();sceGuSync(0,0);
    sceDisplayWaitVblankStart();sceGuDisplay(GU_TRUE);
    draw_address=(unsigned char*)sceGeEdramGetAddr();
    return 1;
}
void video_finish(void){sceGuTerm();}
void video_begin(void) {
    sceGuStart(GU_DIRECT,list);
    sceGuScissor(0,0,480,272);
    sceGuClearColor(BLACK);sceGuClear(GU_COLOR_BUFFER_BIT);
    sceGuTexFlush();
}
void video_end(void) {
    sceGuFinish();sceGuSync(0,0);
    sceDisplayWaitVblankStart();
    draw_address=(unsigned char*)sceGeEdramGetAddr()+(uintptr_t)sceGuSwapBuffers();
}
void video_wait(void){sceDisplayWaitVblankStart();}
void video_flush_data(void *data,int n) {sceKernelDcacheWritebackRange(data,n);}
void video_clip(int x,int w) {
    clip_width=w;clip_x=x;
    sceGuScissor(x,0,w,272);
}
void video_rect(int x,int y,int w,int h,uint32_t color) {
    if(w<=0||h<=0)return;
    sceGuDisable(GU_TEXTURE_2D);
    Flat *p=sceGuGetMemory(2*sizeof(Flat));
    p[0]=(Flat){color,x,y,0};
    p[1]=(Flat){color,x+w,y+h,0};
    sceGuDrawArray(GU_SPRITES,GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_2D,2,NULL,p);
}
static int tex_size(int s){int i=1;while(i<s&&i<512)i<<=1;return i;}
static inline float bend(float x,int curve) {
    if(!curve)return 1;
    float pos=(x-240)*2/clip_width;
    return 1+0.12f*pos*pos;
}
void video_texture(int id,const uint8_t *base,int x,int y,int w,int h,int opacity,int add,int curve) {
    const ImageDef *im=image_table+id;
    int pitch=im->pitch,fmt=im->format;
    uint32_t color=RGBA(255,255,255,opacity);
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(fmt,0,0,GU_FALSE);
    if(fmt==GU_PSM_T8){
        sceGuClutMode(GU_PSM_8888,0,0xff,0);
        sceGuClutLoad(32,base);
        base+=1024;
    }
    if(add)sceGuBlendFunc(GU_ADD,GU_SRC_ALPHA,GU_FIX,0,0xffffff);
    int h2=tex_size(im->h);
    for(int u=0;u<im->w;u+=512){
        int len=mini(im->w-u,512);
        float start=x+((float)w*u)/im->w,finish=x+((float)w*(u+len))/im->w;
        if(finish<=clip_x||start>=clip_x+clip_width)continue;
        sceGuTexImage(0,tex_size(len),h2,pitch,base+u*(fmt==GU_PSM_T8?1:4));
        int step=curve?16:64;
        int n=(len+step-1)/step;
        Vertex *v=(Vertex*)sceGuGetMemory((n+1)*2*sizeof(Vertex));
        for(int j=0;j<=n;j++){
            int t=mini(j*step,len);
            float sx=x+(float)(u+t)*w/im->w;
            float sy=bend(sx,curve);
            float uv=t;
            v[j*2]=(Vertex){uv,0,color,sx,136+(y-136)*sy,0};
            v[j*2+1]=(Vertex){uv,im->h,color,sx,136+(y+h-136)*sy,0};
        }
        sceGuDrawArray(GU_TRIANGLE_STRIP,VERTEX_TYPE,2*(n+1),NULL,v);
    }
    if(add)normal_blend();
}
void video_glyph(int x,int y,int w,int h,const uint16_t *data,uint32_t color) {
    int k=0;
    for(;k<glyph_count;k++)if(glyph_keys[k]==data)break;
    if(k>=96)return;
    if(k==glyph_count) {
        glyph_keys[glyph_count++]=data;
        for(int j=0;j<14;j++)for(int i=0;i<16;i++)
            glyph_tex[k][j*16+i]=(data[j+1]&(1<<i))?0xffff:0x0fff;
        sceKernelDcacheWritebackRange(glyph_tex[k],512);
    }
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_4444,0,0,GU_FALSE);
    sceGuTexImage(0,16,16,16,glyph_tex[k]);
    Vertex *v=sceGuGetMemory(sizeof(Vertex)*2);
    v[0]=(Vertex){0,0,color,x,y,0};
    v[1]=(Vertex){data[0],14,color,x+w,y+h,0};
    sceGuDrawArray(GU_SPRITES,VERTEX_TYPE,2,NULL,v);
}
#ifdef TEST_BUILD
void dump_display(const char *filename) {
    void *fb=NULL;int stride,fmt;
    sceDisplayGetFrameBuf(&fb,&stride,&fmt,PSP_DISPLAY_SETBUF_IMMEDIATE);
    if(!fb||stride<480||fmt!=PSP_DISPLAY_PIXEL_FORMAT_8888)return;
    FILE *f=fopen(filename,"wb");
    if(!f)return;
    for(int j=0;j<272;j++)fwrite((uint32_t*)((uintptr_t)fb|0x40000000)+j*stride,4,480,f);
    fclose(f);
}
#endif
