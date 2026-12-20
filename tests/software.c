/* Software reference backend for reproducible logic/screenshot tests. */
#include "port.h"
static int clipL=0,clipR=480;
uint32_t surface[WIDTH*HEIGHT];
static void blend(int x,int y,uint32_t color,int opacity,int add) {
    unsigned a=((color>>24)*opacity+127)/255;
    if(!a)return;
    uint32_t *p=&surface[y*480+x];
    if(a==255&&!add){*p=color;return;}
    uint32_t o=*p,r=0xff000000;
    for(int k=0;k<24;k+=8){
        unsigned int newcol=((color>>k)&255)*a+((o>>k)&255)*(add?255:255-a);
        r|=mini(255,(newcol+127)/255)<<k;
    }
    *p=r;
}
void video_begin(void){memset(surface,0,sizeof(surface));}
void video_end(void){}
void video_clip(int x,int w){clipL=x;clipR=x+w;}
void video_flush_data(void *data,int n){(void)data;(void)n;}
void video_rect(int x,int y,int w,int h,uint32_t color) {
    for(int j=maxi(0,y);j<mini(272,y+h);j++)for(int i=maxi(x,clipL);i<mini(x+w,clipR);i++)blend(i,j,color,255,0);
}
void video_glyph(int x,int y,int w,int h,const uint16_t *d,uint32_t color) {
    for(int j=maxi(0,y);j<mini(272,y+h);j++)for(int i=maxi(x,clipL);i<mini(x+w,clipR);i++){
        int dx=(2*(i-x)+1)*d[0]/(2*w),dy=(2*(j-y)+1)*14/(2*h);
        if(d[dy+1]&(1<<dx))blend(i,j,color,255,0);
    }
}
void video_texture(int id,const uint8_t *base,int x,int y,int w,int h,int opacity,int add,int curve) {
    const ImageDef *im=image_table+id;
    const uint32_t *rgba=(const uint32_t*)base;
    const uint8_t *bytes=base+1024;
    for(int i=maxi(clipL,x);i<mini(clipR,x+w);i++){
        int dx=(2*(i-x)+1)*im->w/(2*w);
        float k=(2.0f*i-480)/(clipR-clipL);
        float ratio=curve?1.0f+0.12f*k*k:1.0f;
        int y0=136+(int)((y-136)*ratio),y1=136+(int)((y+h-136)*ratio);
        for(int j=maxi(y0,0);j<mini(y1,272);j++){
            int dy=(2*(j-y0)+1)*im->h/(2*(y1-y0)),off=im->pitch*dy+dx;
            uint32_t c=rgba[im->format==5?bytes[off]:off];
            blend(i,j,c,opacity,add);
        }
    }
}
int write_shot(const char *path) {
    FILE *f=fopen(path,"wb");if(!f)return 0;
    fprintf(f,"P6\n480 272\n255\n");
    for(int i=0;i<480*272;i++)fwrite(surface+i,1,3,f);
    fclose(f);
    return 1;
}
