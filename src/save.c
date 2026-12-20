/* Two independent local progress records. A short write never replaces
   the most recent good record. No PC save paths or registry access. */
#include "port.h"
#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif
typedef struct {
    uint32_t magic,version,seq;
    Settings settings;
    uint32_t check;
} Record;
static const char *names[]={"data/slot0.sav","data/slot1.sav"};
static uint32_t sequence;
static uint32_t record_check(const Record *r){
    const unsigned char *p=(const unsigned char *)r;
    uint32_t c=2166136261u;
    for(unsigned int i=0;i<sizeof(*r)-4;i++)c=(c^p[i])*16777619u;
    return c;
}
static int read_slot(int slot,Record *r) {
    FILE *f=fopen(names[slot],"rb");
    if(!f)return 0;
    int ok=fread(r,1,sizeof(*r),f)==sizeof(*r);
    fclose(f);
    return ok&&r->magic==0x32504e46u&&r->version==1&&r->check==record_check(r);
}
int read_progress(void){
    sequence=0;
    for(int k=0;k<2;k++){
        Record r;
        if(read_slot(k,&r)&&r.seq>sequence){prefs=r.settings;sequence=r.seq;}
    }
    prefs.wide=!!prefs.wide;prefs.hold=!!prefs.hold;
    prefs.sensitivity=clampi(prefs.sensitivity,1,9);
    prefs.volume=clampi(prefs.volume,0,100);
    prefs.deadzone=clampi(prefs.deadzone,8,64);
    return sequence>0;
}
int write_progress(void){
#ifdef _WIN32
    _mkdir("data");
#else
    mkdir("data",0777);
#endif
    Record r={0},verify;
    r.magic=0x32504e46u;r.version=1;r.seq=sequence+1;
    r.settings=prefs;r.check=record_check(&r);
    int slot=r.seq&1;
    FILE *fp=fopen(names[slot],"wb");
    if(!fp)return 0;
    int ok=fwrite(&r,1,sizeof(r),fp)==sizeof(r);
    if(fclose(fp))ok=0;
    if(ok&&read_slot(slot,&verify)&&memcmp(&r,&verify,sizeof(r))==0){sequence=r.seq;return 1;}
    return 0;
}
