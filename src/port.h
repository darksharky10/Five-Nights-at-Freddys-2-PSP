#ifndef FN2_PORT_H
#define FN2_PORT_H
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <math.h>

#define WIDTH 480
#define HEIGHT 272
#define NITEMS(x) ((int)(sizeof(x)/sizeof(*(x))))
#define KEY_SELECT   0x0001u
#define KEY_START    0x0008u
#define KEY_UP       0x0010u
#define KEY_RIGHT    0x0020u
#define KEY_DOWN     0x0040u
#define KEY_LEFT     0x0080u
#define KEY_L        0x0100u
#define KEY_R        0x0200u
#define KEY_TRIANGLE 0x1000u
#define KEY_CIRCLE   0x2000u
#define KEY_CROSS    0x4000u
#define KEY_SQUARE   0x8000u
#define RGB(r,g,b) ((uint32_t)(r)|((uint32_t)(g)<<8)|((uint32_t)(b)<<16)|0xff000000u)
#define RGBA(r,g,b,a) ((uint32_t)(r)|((uint32_t)(g)<<8)|((uint32_t)(b)<<16)|((uint32_t)(a)<<24))
#define WHITE RGB(255,255,255)
#define BLACK RGB(0,0,0)
static inline int mini(int a,int b){return a<b?a:b;}
static inline int maxi(int a,int b){return a>b?a:b;}
static inline int clampi(int x,int a,int b){return mini(maxi(a,x),b);}

typedef struct {
    int offset,size,mask;
    short width,height,hx,hy,w,h,pitch;
    uint8_t format,pin;
} ImageDef;
typedef struct { uint32_t buttons; int x,y; } Pad;
typedef struct {
    int value[20];
    int hold,volume,wide,sensitivity,deadzone;
} Settings;
extern Settings prefs;
extern int master_gain, exiting, error_code, paused, scene_index, ticks, clock_time, view_x;
extern const ImageDef *image_table;
extern int image_count;

int read_progress(void);
int write_progress(void);
int audio_init(void);
void audio_deinit(void);
void audio_stop(void);
void audio_play(int id,int channel,int loop);
void audio_volume(int channel,int value);
int channel_volume(int channel);
void audio_render(int16_t *output,int frames);
void audio_start(void);
void audio_finish(void);

int video_init(void);
void video_finish(void);
void video_begin(void);
void video_end(void);
void video_rect(int x,int y,int w,int h,uint32_t color);
void video_texture(int id,const uint8_t *base,int x,int y,int w,int h,int opacity,int add,int curve);
void video_glyph(int x,int y,int w,int h,const uint16_t *data,uint32_t color);
void video_flush_data(void *data,int n);
void video_clip(int x,int w);
void video_wait(void);
int load_graphics(void);
void release_graphics(void);
void close_archive(void);
void prepare_graphics(int scene);
void render(void);

int game_init(unsigned int seed);
void game_close(void);
void game_tick(Pad input);
int counter(int oid);
int varval(int oid,int field);
int obj_x(int oid);
int obj_y(int oid);
int alive(int oid);
int current_picture(int oid);
void choose_scene(int index);
void request_pause(void);
void save_if_needed(void);

#endif
