/* Atlas pages are never evicted while the GPU might still reference them. */
#define PAGE_SIZE 4096
#define MAX_PAGES 2688
typedef struct {int first,pages,used,pinned;} Cache;
static Cache cache[IMAGE_COUNT];
static short owner[MAX_PAGES];
static unsigned char *arena,*raw_arena;
static FILE *archive;
static int page_count,epoch,preload,cache_misses;
void close_archive(void) {
    if(archive){fclose(archive);archive=NULL;}
}
static int open_archive(void) {
    if(archive)return 1;
    archive=fopen("assets/images.pak","rb");
    if(!archive)return 0;
    char tag[8];
    if(fread(tag,1,8,archive)!=8||memcmp(tag,"FN2G\1",5)||fseek(archive,0,SEEK_END)||ftell(archive)!=GRAPHICS_BYTES) {
        close_archive();return 0;
    }
    return 1;
}
static void clear_cache(void) {
    memset(owner,0xff,sizeof owner);
    memset(cache,0,sizeof cache);
    epoch=1;
}
int load_graphics(void) {
    clear_cache();
    /* Leave room for the audio thread and libc even on 32 MB hardware. */
    for(page_count=MAX_PAGES;page_count>=1664;page_count-=128){
        raw_arena=malloc(page_count*PAGE_SIZE+64);
        if(raw_arena)break;
    }
    if(!raw_arena)return 0;
    arena=(unsigned char*)(((uintptr_t)raw_arena+63)&~(uintptr_t)63);
    return open_archive();
}
void release_graphics(void) {
    close_archive();free(raw_arena);raw_arena=arena=NULL;
}
static void evict(int id) {
    Cache *c=cache+id;
    for(int k=0;k<c->pages;k++)owner[c->first+k]=-1;
    c->pages=0;
}
static int find_pages(int n) {
    int free_pages=0;
    for(int i=0;i<page_count;i++){
        if(owner[i]<0)free_pages++;
        else free_pages=0;
        if(free_pages==n)return i-n+1;
    }
    return -1;
}
static const unsigned char *fetch(int id) {
    if((unsigned)id>=IMAGE_COUNT||!images[id].size)return NULL;
    Cache *c=cache+id;
    if(!c->pages){
        int pages=(images[id].size+PAGE_SIZE-1)/PAGE_SIZE;
        int first=find_pages(pages);
        while(first<0) {
            int victim=-1,best=epoch;
            for(int j=0;j<IMAGE_COUNT;j++){
                if(cache[j].pages&&!cache[j].pinned&&cache[j].used<best){
                    victim=j;best=cache[j].used;
                }
            }
            if(victim<0){
                if(!preload)error_code=9;
                return NULL;
            }
            evict(victim);first=find_pages(pages);
        }
        unsigned char *dst=arena+first*PAGE_SIZE;
        const ImageDef *im=images+id;
        int loaded=0;
        for(int attempt=0;attempt<2&&!loaded;attempt++) {
            if(open_archive()&&!fseek(archive,im->offset,SEEK_SET)&&
               fread(dst,1,im->size,archive)==(size_t)im->size)loaded=1;
            else close_archive();
        }
        if(!loaded){error_code=10;return NULL;}
        video_flush_data(dst,im->size);
        cache_misses++;
        c->first=first;c->pages=pages;
        for(int j=0;j<pages;j++)owner[first+j]=id;
    }
    c->used=epoch;
    return arena+c->first*PAGE_SIZE;
}
static int primary_image(int id,int anim) {
    const Definition *d=obj[id].d;
    if(d)for(int j=0;j<d->nanim;j++) {
        const Anim *a=animations+d->anim+j;
        if(a->number==anim)return pictures[a->first];
    }
    return -1;
}
void prepare_graphics(int scene) {
    clear_cache();
    preload=1;
    if(scene==FR_GAME) {
        for(int i=0;i<IMAGE_COUNT;i++)if(images[i].pin){
            if(fetch(i))cache[i].pinned=1;
        }
        for(int i=35;i<=38;i++) {
            int image=primary_image(80,i);
            if(fetch(image)&&page_count>=2048)cache[image].pinned=1;
        }
        for(int i=0;i<6;i++)fetch(pictures[obj[8].anim->first+i]);
        fetch(primary_image(80,46));fetch(primary_image(80,12));
    } else if(scene==FR_TITLE){
        for(int i=0;i<4;i++)fetch(primary_image(10,i==0?0:11+i));
        for(int i=0;i<obj[8].anim->count;i++)fetch(pictures[obj[8].anim->first+i]);
    }
    preload=0;epoch++;
}
