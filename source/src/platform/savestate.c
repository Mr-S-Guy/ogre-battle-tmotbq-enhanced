// SRAM persistence and save states.
#include "savestate.h"
#include <stdbool.h>
#include <errno.h>
#include <sys/stat.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "paths.h"
#include "res/modsave.h"
#include "res/fsutil.h"
#include "res/crc32.h"
#include "snes.h"
#include "game/orders.h"
#include "game/map_penalty.h"
#include "game/roster.h"
#include "game/names.h"
#include "game/name_session.h"
#include "view_cache.h"

static char sram_path[1200];
static int sram_disabled;
static int mods_locked;          // the sidecar has a version this build does not know: leave the file alone
static int mods_file;            // the sidecar exists (so an emptied one is still written)

static int history_recover(void);
static int finish_pending(void);
static int blocked_sram;
static uint32_t change_stamp(uint32_t h,const uint8_t *data,size_t n);
#include <fcntl.h>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#else
#include <unistd.h>
#endif

// A staging filename may survive a crash. Refuse links, nonfiles and
// unreadable paths instead of ever opening a preexisting name for writing.
// 0 absent, 1 private file, -1 unsupported.
static int save_file_status(const char *path) {
    struct stat st;
#ifdef _WIN32
    DWORD a=GetFileAttributesA(path);
    if (a==INVALID_FILE_ATTRIBUTES) {
        DWORD err=GetLastError();
        return err==ERROR_FILE_NOT_FOUND || err==ERROR_PATH_NOT_FOUND ? 0 : -1;
    }
    if (a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) return -1;
    if (stat(path,&st)) return -1;
#else
    if (lstat(path,&st)) return errno==ENOENT ? 0 : -1;
#endif
    return S_ISREG(st.st_mode) && st.st_nlink==1 ? 1 : -1;
}
static FILE *create_save_file(const char *path) {
#ifdef _WIN32
    int fd=_open(path,_O_CREAT|_O_EXCL|_O_WRONLY|_O_BINARY,_S_IREAD|_S_IWRITE);
    if (fd<0) return NULL;
    FILE *f=_fdopen(fd,"wb");
    if (!f) _close(fd);
#else
    int fd=open(path,O_CREAT|O_EXCL|O_WRONLY,0600);
    if (fd<0) return NULL;
    FILE *f=fdopen(fd,"wb");
    if (!f) close(fd);
#endif
    if (!f) remove(path);
    return f;
}
#include "campaign_backup.h"
void sram_init(int disabled) {
    if (!history_recover()) fprintf(stderr,"Could not recover interrupted save history. Files preserved.\n");
    blocked_sram=mods_locked=mods_file=backup_failed=0;
    sram_disabled = disabled;
    if (disabled) { names_start(NULL); return; }
    snprintf(sram_path, sizeof sram_path, "%s/ogre.srm", paths_user());
    if (!finish_pending()) {
        blocked_sram=1;
        fprintf(stderr,"Could not recover save companions. Preserving files for %s.\n",sram_path);
    }
    FILE *s = fopen(sram_path, "rb");
    int existing=s!=NULL;
    if (s) {
        unsigned char image[sizeof g_sram];
        if (fread(image,1,sizeof image,s)==sizeof image && fgetc(s)==EOF && !ferror(s))
            memcpy(g_sram,image,sizeof image);
        else blocked_sram=1;
        fclose(s);
    } else if (errno!=ENOENT) blocked_sram=1;
    if (blocked_sram) fprintf(stderr,"Unreadable or wrong-sized save. Preserving %s.\n",sram_path);
    names_start(sram_path);
    // the sidecar of the mods (OGRE-129): <user>/ogre.srm.mods, read when it exists
    modsave_reset();
    char path[1210];
    snprintf(path, sizeof path, "%s.mods", sram_path);
    s = fopen(path, "rb");
    if (s) {
        static char text[16384];
        size_t n = fread(text, 1, sizeof text - 1, s);
        int valid=fgetc(s)==EOF && !ferror(s) && !memchr(text,0,n);
        fclose(s);
        text[n] = 0;
        mods_file = 1;
        if (!valid || !modsave_parse(text)) { mods_locked = 1; fprintf(stderr, "warning: %s is not a sidecar this build reads; it is left alone\n", path); }
    }
    // Cover upgrades from older versions before the first write.
    if (!blocked_sram && existing) backup_campaign();
}
// Never truncate the player's committed copy. A short write, failed close
// or failed replacement leaves it intact. A leftover .new is never loaded.
static int commit_file(const char *path,const void *data,size_t size) {
    char temp[1280];
    int n=snprintf(temp,sizeof temp,"%s.new",path);
    if (n<0 || (size_t)n>=sizeof temp || save_file_status(path)<0) return 0;
    int stale=save_file_status(temp);
    if (stale<0 || (stale && remove(temp))) return 0;
    FILE *f=create_save_file(temp);
    if (!f) return 0;
    int ok=fwrite(data,1,size,f)==size && !ferror(f);
    if (fclose(f)) ok=0;
    if (ok && !fs_replace_file(temp,path)) return 1;
    remove(temp);
    return 0;
}
// If extensions change with the native file, stage their bytes first.
// Publishing the native file is the commit point. On restart, finish only
// a matching, intact transaction. Never infer filenames from disk data.
typedef struct {
    uint32_t magic, image_crc, names_len, mods_len, old_name, old_mod;
    uint8_t names[NAMES_FILE_MAX];
    char mods[16384];
    uint32_t crc;
} PendingSave;
enum { PENDING_V1=0x48443430 };
// A valid nickname record ends with its own CRC. CRC over the entire
// record has a fixed residue, so use the SRAM change detector here.
static uint32_t change_stamp(uint32_t h,const uint8_t *data,size_t n) {
    for (size_t i=0;i<n;i++) h=(h^data[i])*16777619u;
    return h;
}
static int file_stamp(const char *path,uint32_t *stamp) {
    FILE *f=fopen(path,"rb");
    if (!f) { *stamp=0; return errno==ENOENT; }
    uint8_t buf[4096];
    size_t n;
    uint32_t crc=2166136261u;
    while ((n=fread(buf,1,sizeof buf,f))>0) crc=change_stamp(crc,buf,n);
    *stamp=crc;
    int ok=!ferror(f);
    fclose(f);
    return ok;
}
static int publish(const char *suffix,const void *data,size_t n,uint32_t original) {
    if (!n) return 1;
    char path[1240];uint32_t current;
    snprintf(path,sizeof path,"%s%s",sram_path,suffix);
    if (!file_stamp(path,&current)) return 0;
    if (current==change_stamp(2166136261u,data,n)) return 1; // already committed
    return current==original && commit_file(path,data,n);
}
static int finish_pending(void) {
    char path[1240];
    snprintf(path,sizeof path,"%s.pending",sram_path);
    FILE *f=fopen(path,"rb");
    if (!f) return errno==ENOENT;
    PendingSave p;
    int ok=fread(&p,1,sizeof p,f)==sizeof p && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    if (!ok || p.magic!=PENDING_V1 || p.names_len>sizeof p.names ||
        p.mods_len>=sizeof p.mods || p.crc!=crc32_buf(&p,offsetof(PendingSave,crc))) return 0;
    f=fopen(sram_path,"rb");
    if (!f) return errno==ENOENT && !remove(path);
    uint8_t image[sizeof g_sram];
    ok=fread(image,1,sizeof image,f)==sizeof image && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    if (!ok) return 0;
    if (crc32_buf(image,sizeof image)==p.image_crc) {
        if (!publish(".names",p.names,p.names_len,p.old_name) ||
            !publish(".mods",p.mods,p.mods_len,p.old_mod)) return 0;
    }
    return remove(path)==0;
}
int sram_save(void) {
    if (sram_disabled) return 1;
    if (g_slot_writing || blocked_sram) return 0;
    paths_user_file(sram_path,sizeof sram_path,"ogre.srm");
    if (!finish_pending()) return 0;
    PendingSave p={0};
    p.names_len=names_pending(p.names);
    bool any=mods_file;
    for (int i=0;i<MODSAVE_SLOTS;i++) any=any || modsave_slot_used(i);
    if (any && !mods_locked) {
        p.mods_len=modsave_format(p.mods,sizeof p.mods);
        if (!p.mods_len) return 0;
    }
    if (!p.names_len && !p.mods_len) {
        if (!commit_file(sram_path,g_sram,sizeof g_sram)) return 0;
        backup_campaign();
        return 1;
    }
    char path[1240];
    snprintf(path,sizeof path,"%s.names",sram_path);
    if (p.names_len && !file_stamp(path,&p.old_name)) return 0;
    snprintf(path,sizeof path,"%s.mods",sram_path);
    if (p.mods_len && !file_stamp(path,&p.old_mod)) return 0;
    p.magic=PENDING_V1;
    p.image_crc=crc32_buf(g_sram,sizeof g_sram);
    p.crc=crc32_buf(&p,offsetof(PendingSave,crc));
    snprintf(path,sizeof path,"%s.pending",sram_path);
    if (!commit_file(path,&p,sizeof p) ||
        !commit_file(sram_path,g_sram,sizeof g_sram) || !finish_pending()) return 0;
    if (p.names_len) names_committed();
    if (p.mods_len) mods_file=1;
    backup_campaign();
    return 1;
}
uint32_t sram_sum(void) {
    uint32_t h=change_stamp(2166136261u,g_sram,sizeof g_sram);
    return (h ^ modsave_hash() ^ names_revision()) * 16777619u;   // the sidecar counts: a save with no change in the slot bytes still writes it
}

#define STATE_MAX (1 << 20)
int hw_dump(const char *path, int apu) {
    StateIO s = {malloc(STATE_MAX), 0, STATE_MAX, 1, 0};
    if (apu) apu_state(&s);
    else ppu_state(&s);
    FILE *f = s.err ? NULL : fopen(path, "wb");
    if (f) { fwrite(s.buf, 1, s.pos, f); fclose(f); }
    free(s.buf);
    return f != NULL;
}

// HD8 readers stop after the APU block. An optional tagged trailer lets
// HD9 remember the tutorial hint without touching the SRAM or town data.
static const char hint_tag[] = "HD9MOVE";

// A trailing checksum protects new manual states. The original readers
// stop at the end of their own tags and ignore this optional extension.
static const char integrity[8]={'H','D','3','0','C','R','C','1'};
// Pre-HD38 readers already ignore extra fields before the checksum.
// A complete snapshot with no name block explicitly means no nicknames.
// Only a state made inside the native save routine needs this extension.
// On resume the normal 81FB hook clears the guard at checksum commit.
static const char writing_tag[8]="HD40COPY";
// Only states where a daily check hit an already empty meter need
// this optional extension. Keep it within the existing manual CRC.
static const char zero_tag[8]="HD45ZERO";
static const char complete_tag[8]={'H','D','3','8','S','A','V','E'};
static int state_write(const char *path,int manual) {
    StateIO s = {malloc(STATE_MAX), 8, STATE_MAX, 1, 0};
    if (!s.buf) return 0;
    memcpy(s.buf, "OGRS0001", 8);
    snes_state(&s); ppu_state(&s); dma_state(&s); apu_state(&s);
    if (move_hint_seen && !s.err) {
        char tag[sizeof hint_tag];
        memcpy(tag, hint_tag, sizeof tag);
        sio(&s, tag, sizeof tag);
    }
    if (!s.err) roster_pick_state(&s);
    if (!s.err) names_state(&s,0);
    uint16_t skipped=map_penalty_skipped();
    if (skipped && !s.err) {
        sio(&s,(void *)zero_tag,sizeof zero_tag);
        SIO(&s,skipped);
    }
    if (g_slot_writing && !s.err) sio(&s,(void *)writing_tag,sizeof writing_tag);
    if (manual && !s.err) sio(&s,(void *)complete_tag,sizeof complete_tag);
    if (manual && !s.err) {
        uint32_t crc=crc32_buf(s.buf,s.pos);
        saved_view_id=crc;
        sio(&s,(void*)integrity,sizeof integrity);
        SIO(&s,crc);
    }
    int ok=0;
    if (!s.err && !manual) ok=commit_file(path,s.buf,s.pos);
    if (!s.err && manual) {
        FILE *f=create_save_file(path);
        if (f) {
            ok=fwrite(s.buf,1,s.pos,f)==s.pos && !ferror(f);
            if (fclose(f)) ok=0;
            if (!ok) remove(path);
        }
    }
    free(s.buf);
    return ok;
}

int state_save(const char *path) { return state_write(path,0); }

// The original state format has no length field. Determine the exact size
// of the fixed portion without reading ANY file bytes into the running game.
static size_t state_floor(void) {
    static size_t floor;
    if (!floor) {
        StateIO s={malloc(STATE_MAX),8,STATE_MAX,1,0};
        if (!s.buf) return STATE_MAX+1;
        snes_state(&s); ppu_state(&s); dma_state(&s); apu_state(&s);
        if (!s.err) floor=s.pos;
        free(s.buf);
    }
    return floor?floor:STATE_MAX+1;
}
// Check the whole file before allowing it to change any active machine
// state. The absence of a recognizable CRC is not sufficient evidence
// that a file is an old one. Every legacy extension must be complete.
static int state_read(const char *path,StateIO *s,int *complete) {
    FILE *f=fopen(path,"rb");
    if (!f) return 0;
    *s=(StateIO){malloc(STATE_MAX),8,0,0,0};
    if (!s->buf) { fclose(f); return 0; }
    s->cap=fread(s->buf,1,STATE_MAX,f);
    size_t pos=state_floor(),trailer=sizeof integrity+sizeof(uint32_t);
    int ok=!ferror(f) && s->cap>=pos && s->cap<STATE_MAX && !memcmp(s->buf,"OGRS0001",8);
    fclose(f);
    *complete=0;
    if (!ok) goto invalid;
    if (s->cap-pos>=sizeof hint_tag && !memcmp(s->buf+pos,hint_tag,sizeof hint_tag))
        pos+=sizeof hint_tag;
    pos+=roster_pick_bytes(s->buf+pos,s->cap-pos);
    pos+=names_state_bytes(s->buf+pos,s->cap-pos);
    if (s->cap-pos>=sizeof zero_tag && !memcmp(s->buf+pos,zero_tag,sizeof zero_tag)) {
        pos+=sizeof zero_tag;
        if(s->cap-pos<sizeof(uint16_t))goto invalid;
        pos+=sizeof(uint16_t);
    }
    if (s->cap-pos>=sizeof writing_tag && !memcmp(s->buf+pos,writing_tag,sizeof writing_tag))
        pos+=sizeof writing_tag;
    if (pos==s->cap) return 1; // exact legacy layout, no integrity trailer
    if (s->cap-pos>=sizeof complete_tag && !memcmp(s->buf+pos,complete_tag,sizeof complete_tag)) {
        pos+=sizeof complete_tag;
        *complete=1;
    }
    if (s->cap-pos!=trailer || memcmp(s->buf+pos,integrity,sizeof integrity)) goto invalid;
    uint32_t expected;
    memcpy(&expected,s->buf+pos+sizeof integrity,sizeof expected);
    if (crc32_buf(s->buf,pos)!=expected) goto invalid;
    s->cap=pos-(*complete?sizeof complete_tag:0);
    return 1;
invalid:
    free(s->buf);
    return 0;
}
int state_load(const char *path) {
    StateIO s;
    int complete;
    if(!state_read(path,&s,&complete)) return 0;
    loaded_view_valid=complete;
    if (complete) memcpy(&loaded_view_id,s.buf+s.cap+sizeof complete_tag+sizeof integrity,sizeof loaded_view_id);
    snes_state(&s); ppu_state(&s); dma_state(&s); apu_state(&s);
    if (!s.err) {
        order_flag_clear();
        move_hint_seen = s.pos + sizeof hint_tag <= s.cap &&
                         !memcmp(s.buf + s.pos, hint_tag, sizeof hint_tag);
        if (move_hint_seen) s.pos += sizeof hint_tag;
        roster_pick_state(&s);
        if (!s.err) names_state(&s,complete);
        uint16_t skipped=0;
        if (!s.err && s.pos+sizeof zero_tag<=s.cap && !memcmp(s.buf+s.pos,zero_tag,sizeof zero_tag)) {
            s.pos+=sizeof zero_tag;
            SIO(&s,skipped);
        }
        if (!s.err) map_penalty_restore(skipped);
        if (!s.err) g_slot_writing=s.pos+sizeof writing_tag<=s.cap &&
                                   !memcmp(s.buf+s.pos,writing_tag,sizeof writing_tag);
        // Loading from one naming screen to another leaves text input
        // enabled. Discard only unconsumed input from the previous state.
        if (!s.err && !rename_active()) name_input_reset();
    }
    free(s.buf);
    return !s.err;
}

// The newest slot keeps its historical name. Keep five separate files,
// moving only closed files to vacant destinations (including on Windows).
// Complete and close the new save before rotating anything. A failed move
// rolls back earlier moves. Never delete an old slot to make a rename work.
static void slot_name(char *out,size_t size,int slot) {
    if (!slot) snprintf(out,size,"%s/ogre.state",paths_user());
    else snprintf(out,size,"%s/ogre.state.%d",paths_user(),slot);
}
// A rotation that stops before its commit has a .tmp, and may also
// have a .retired. All committed copies remain in relative order, even
// with sparse histories. Close gaps toward the front, never overwriting a
// surviving file. A second interruption during this pass is recoverable.
static int history_recover(void) {
    char path[STATE_SLOTS+1][1250],next[1250];
    snprintf(next,sizeof next,"%s/ogre.state.tmp",paths_user());
    snprintf(path[STATE_SLOTS],sizeof path[0],"%s/ogre.state.retired",paths_user());
    int pending=save_file_status(next);
    int retired=save_file_status(path[STATE_SLOTS]);
    if (pending<0 || retired<0) return 0;
    if (!pending && !retired) return 1;
    int dst=0;
    for (int i=0;i<=STATE_SLOTS;i++) {
        if (i<STATE_SLOTS) slot_name(path[i],sizeof path[i],i);
        int present=save_file_status(path[i]);
        if (present<0) return 0;
        if (!present) continue;
        if (dst==STATE_SLOTS) {
            // Newest already committed. Only its final cleanup was missed.
            if (pending || remove(path[i])) return 0;
        } else {
            if (i!=dst && rename(path[i],path[dst])) return 0;
            dst++;
        }
    }
    return !pending || !remove(next);
}
int history_read(int slot,char *stamp,size_t size) {
    if (slot<0 || slot>=STATE_SLOTS) return 0;
    char path[1250]; struct stat st;
    slot_name(path,sizeof path,slot);
    if (stat(path,&st)) return 0;
    time_t time=st.st_mtime;
    struct tm *t=localtime(&time);
    if (!t || !strftime(stamp,size,"%Y-%m-%d   %H:%M:%S",t))
        snprintf(stamp,size,"Saved game");
    StateIO s;
    int complete;
    if (!S_ISREG(st.st_mode) || !state_read(path,&s,&complete)) return -1;
    free(s.buf);
    return 1;
}
int history_load(int slot) {
    if (slot<0 || slot>=STATE_SLOTS) return 0;
    char path[1250];
    slot_name(path,sizeof path,slot);
    return state_load(path);
}
int history_save(void) {
    if (!history_recover()) return 0;
    char path[STATE_SLOTS+1][1250],next[1250];
    int source[STATE_SLOTS],from[STATE_SLOTS],to[STATE_SLOTS],count=0,moved=0;
    paths_user_file(next,sizeof next,"ogre.state.tmp");
    if (save_file_status(next)!=0) return 0;
    for (int i=0;i<STATE_SLOTS;i++) {
        slot_name(path[i],sizeof path[i],i);
        int present=save_file_status(path[i]);
        if (present<0) return 0;
        if (!present) continue;
        source[count++]=i;
    }
    paths_user_file(path[STATE_SLOTS],sizeof path[0],"ogre.state.retired");
    if (save_file_status(path[STATE_SLOTS])!=0) return 0;
    if (!state_write(next,1)) return 0;
    // A player may have archived one or more middle slots. Pack the
    // surviving saves in order, first moving files toward the oldest end
    // in reverse order, then closing any remaining gaps from the front.
    for (int pass=0;pass<2;pass++) for (int k=0;k<count;k++) {
        int i=pass?k:count-1-k;
        int src=source[i],dst=i+1;
        if (src==dst || (src>dst)!=pass) continue;
        if (rename(path[src],path[dst])) goto fail;
        from[moved]=src;
        to[moved++]=dst;
    }
    if (rename(next,path[0])) goto fail;
    if (count==STATE_SLOTS) remove(path[STATE_SLOTS]);
    remember_view();
    return 1;
fail:
    while(moved) {
        --moved;
        if(rename(path[to[moved]],path[from[moved]])) return 0;  // keep recovery marker
    }
    remove(next);
    return 0;
}
