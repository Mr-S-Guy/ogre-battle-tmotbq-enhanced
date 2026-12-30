// Save the same campaign into each slot and suspend at every copying and
// checksum boundary. Confirm the disk image and the result after resume.
#define __wrap_headless_run hd40_previous
#include "hd38_campaign.c"
#undef __wrap_headless_run
#include "platform/paths.h"
static void disk(const uint8_t *expected) {
    char name[1250];paths_user_file(name,sizeof name,"ogre.srm");
    FILE *f=fopen(name,"rb");assert(f);
    uint8_t got[sizeof g_sram];
    assert(fread(got,1,sizeof got,f)==sizeof got && fgetc(f)==EOF && !ferror(f));
    assert(!memcmp(got,expected,sizeof got));assert(!fclose(f));
}
int __wrap_headless_run(const Options *o){
    setbuf(stdout,NULL);assert(!o->no_sram && o->no_mods && getenv("CHECKPOINTS") && getenv("HD40_TEMP") && !strcmp(paths_user(),getenv("HD40_TEMP")));
    int holds=0,saves=0,returns=0;
    for(int map=0;map<=28;map++)if(map!=24)for(int slot=0;slot<3;slot++){
        char path[2048];snprintf(path,sizeof path,"%s/save_%02d.state",getenv("CHECKPOINTS"),map);
        restore(path);assert(!g_slot_writing);
        for(int i=0;i<25;i++)tick(0,0);
        slot_race(GUIDE_SAVE,slot);
        uint8_t old[sizeof g_sram],newer[sizeof g_sram];
        memcpy(old,g_sram,sizeof old);assert(sram_save());disk(old);
        int stopped=0;
        for(int i=0;i<700;i++){
            tick(0,i%25==0);
            if(g_slot_writing){
                assert(!sram_save());disk(old);holds++;
                snprintf(path,sizeof path,"mid%d.state",stopped++);assert(state_save(path));
                assert(history_save());
            }else if(stopped) break;
        }
        if(!stopped || g_slot_writing)fprintf(stderr,"map %d slot %d stopped=%d writing=%d page=%d\n",map,slot,stopped,g_slot_writing,page);assert(stopped && !g_slot_writing && sram_save());saves++;
        memcpy(newer,g_sram,sizeof newer);disk(newer);
        unsigned char *p=g_sram+2+slot*0xaaa;
        int n=p[0]+256*p[1];assert(n>4 && n<=0xaaa-2);
        unsigned sum=0;for(int j=2;j<n;j++)sum+=p[j];
        assert((sum&65535)==p[n]+256*p[n+1]);
        for(int j=0;j<stopped;j++){
            snprintf(path,sizeof path,"mid%d.state",j);
            if(stopped-1-j<5)assert(history_load(stopped-1-j));
            else restore(path);
            assert(g_slot_writing && !sram_save());disk(newer);
            for(int k=0;k<20 && g_slot_writing;k++)tick(0,0);
            assert(!g_slot_writing && !memcmp(newer,g_sram,sizeof newer));returns++;
        }
        printf("Stage %d slot %d, %d guarded intervals\n",map,slot+1,stopped);
    }
    printf("PASS %d native saves with verified checksums, %d avoided partial images and %d identical resumes\n",saves,holds,returns);
    return 0;
}
