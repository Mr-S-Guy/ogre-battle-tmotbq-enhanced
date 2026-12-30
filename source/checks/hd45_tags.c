// Temporary profile only. Verify the optional counter in every combination
// with the native write guard. Intentionally damage a copy of a manual save.
#define __wrap_headless_run other_floor_checks
#include "hd45_floor.c"
#undef __wrap_headless_run
int __wrap_headless_run(const Options *o) {
    char path[1536],file[1536];
    CHECK(o->no_mods && o->no_sram && getenv("STAGES"));
    paths_user_file(path,sizeof path,"ogre.state");
    snprintf(file,sizeof file,"%s/field_01.state",getenv("STAGES"));
    stage=1;
    for(int guard=0;guard<2;++guard)for(int misses=0;misses<=2;misses+=2) {
        legacy(file);
        int day=ram16(0x1655)+4;
        g_wram[0x1657]=day; g_wram[0x1658]=0;
        g_wram[0x157c]=3;
        map_penalty_restore(misses);
        g_slot_writing=guard;
        CHECK(history_save());
        FILE *f=fopen(path,"rb");
        CHECK(f && !fseek(f,0,SEEK_END));
        long n=ftell(f); CHECK(n>48 && !fseek(f,0,SEEK_SET));
        unsigned char *buf=malloc(n);
        CHECK(buf && fread(buf,1,n,f)==(size_t)n && !fclose(f));
        long end=n-20;
        CHECK(!memcmp(buf+end,"HD38SAVEHD30CRC1",16));
        CHECK((!memcmp(buf+end-8,"HD40COPY",8))==guard);
        long tag=end-guard*8-10;
        CHECK((!memcmp(buf+tag,"HD45ZERO",8))==(misses!=0));
        legacy(file);
        CHECK(!g_slot_writing && !map_penalty_skipped());
        CHECK(history_load(0) && g_slot_writing==guard);
        inspect((Expected){stage,0,day,3,4-misses});
        if(misses) {
            legacy(file);
            buf[tag+8]^=1;
            for(int cut=0;cut<=1;++cut) {
                size_t len=cut?tag+9:n;
                f=fopen("broken.state","wb");
                CHECK(f && fwrite(buf,1,len,f)==len && !fclose(f));
                memcpy(before,g_wram,sizeof before);
                CHECK(!state_load("broken.state") && !g_slot_writing && !map_penalty_skipped());
                CHECK(!memcmp(before,g_wram,sizeof before));
            }
        }
        free(buf);
    }
    puts("PASS 4 optional counter and native save guard combinations. Rejected 2 altered counts and 2 incomplete counts without changing live memory.");
    return 0;
}
