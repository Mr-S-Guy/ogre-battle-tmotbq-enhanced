// Private optional visual cache. Match by the validated full save CRC,
// not slot number, so rotations, backup copies and interrupted writes
// cannot pair another scene's margins with the saved center. A missing,
// stale or torn entry simply gives a centered still until play resumes.
#pragma once
#include "wide.h"
typedef struct { char tag[8]; uint32_t id,seq,len,crc; } ViewRecord;
static uint32_t saved_view_id,loaded_view_id;
static int loaded_view_valid;
static uint8_t view_payload[WIDE_PREVIEW_LIMIT];
static long view_offset(int i) {return (long)i*(sizeof(ViewRecord)+WIDE_PREVIEW_LIMIT);}
static uint32_t view_sum(const ViewRecord *r) {
    return crc32_update(crc32_buf(r,sizeof *r-sizeof r->crc),view_payload,r->len);
}
static int view_record(FILE *f,int i,ViewRecord *r) {
    return !fseek(f,view_offset(i),SEEK_SET) && fread(r,sizeof *r,1,f)==1 &&
        !memcmp(r->tag,"HD48VIEW",8) && r->len<=WIDE_PREVIEW_LIMIT && r->len>0;
}
static void remember_view(void) {
    if (!wide_capture) return;
    char path[1300];
    paths_user_file(path,sizeof path,"hd-view.cache");
    if(!hd49_optional_ok(path))return;
    FILE *f=fopen(path,"r+b");
    if (!f && errno==ENOENT) f=fopen(path,"w+bx");
    if (!f) return;
    int dst=0;
    ViewRecord r,entry={{'H','D','4','8','V','I','E','W'},saved_view_id,1,0,0};
    for(int i=0;i<STATE_SLOTS;i++) {
        if (view_record(f,i,&r) && r.seq>=entry.seq) {
            dst=(i+1)%STATE_SLOTS;
            entry.seq=r.seq+1;
        }
    }
    entry.len=wide_pack_view(view_payload);
    if(!entry.len){fclose(f);return;}
    entry.crc=view_sum(&entry);
    if (!fseek(f,view_offset(dst),SEEK_SET) && fwrite(&entry,sizeof entry,1,f)==1)
        (void)fwrite(view_payload,1,entry.len,f);
    fclose(f);
}
int history_restore_view(void) {
    if (loaded_view_valid) {
        char path[1300];
        paths_user_file(path,sizeof path,"hd-view.cache");
        FILE *f=hd49_optional_ok(path)?fopen(path,"rb"):NULL;
        if (f) {
            ViewRecord r;
            for(int i=0;i<STATE_SLOTS;i++)
                if (view_record(f,i,&r) && r.id==loaded_view_id &&
                    fread(view_payload,1,r.len,f)==r.len && r.crc==view_sum(&r)) {
                    fclose(f);
                    return wide_restore_view(view_payload,(int)r.len);
                }
            fclose(f);
        }
    }
    return wide_restore_view(NULL,0);
}
