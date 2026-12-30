// HD22. A character's original name pointer is unique within the army
// (04:DC77). Match it in addition to checking the live roster record.
// Never replace the canonical pointer in WRAM, including during a save.
#include "names.h"
#include "wram.h"
#include "res/crc32.h"
#include "res/classext.h"
#include "res/stageext.h"
#include <stdio.h>
#include <stdlib.h>
#include "name_session.h"
#include <string.h>
#include <errno.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

enum { RAW=0x07ba, PTR=0x0c7e, LORD=0x07a4,
       NUM_SLOTS=3, SLOT_LEN=0xaaa, NAME_BANK=0x88000, ORDINARY_ROWS=1650 };
_Static_assert(NICK_BASE >= CLASSEXT_TEXT_BASE + CLASSEXT_MAX*(CLASSEXT_NAME_MAX+1),"class storage overlaps");
_Static_assert(NICK_BASE + ARMY_SIZE*NICK_STRIDE <= STAGEEXT_TEXT_BASE,"stage storage overlaps");
typedef struct { uint16_t original; char text[NICK_MAX+1]; } Nick;
typedef struct { Nick entry[ARMY_SIZE]; } ArmyNames;
typedef struct { uint32_t stamp; ArmyNames army; } Slot;
static ArmyNames current;
static Slot saved[NUM_SLOTS];
static int active, locked, dirty;
static uint32_t revision;

static uint8_t bank11(unsigned address) {
    unsigned off=NAME_BANK+(address&0x7fff);
    return address>=0x8000 && address<=0xffff && g_rom && off<g_rom_size ? g_rom[off] : 0;
}
static uint16_t table(unsigned address) {
    return bank11(address) | ((unsigned)bank11(address+1)<<8);
}
static uint16_t original(int id) { return ram16(PTR+2*id); }
static uint16_t label_tag(int id) { return NICK_BASE+NICK_STRIDE*id; }
static int named(int id) {
    return current.entry[id].original && current.entry[id].original==original(id) && names_allowed(id);
}
// 03:EE55 selects one of three 550-name pools for an ordinary
// recruit. The Lord uses WRAM and story identities use rows 1651-1694.
// Check the original pointer even after a change to an ordinary class.
int names_allowed(int id) {
    if (id<=0 || id>=ARMY_SIZE) return 0;
    unsigned raw=ram8(RAW+id);
    // Fixed identities include bosses and the four Lord classes. Even a
    // class change cannot turn a fixed name into a random-pool name.
    if (!raw || raw>=78 || bank11(0xbecc+raw)>=3) return 0;
    unsigned ptr=original(id);
    if (ptr<0x8000 || ptr<table(0x8000) || ptr>=table(0x8000+2*ORDINARY_ROWS)) return 0;
    // Only accept pointers to actual entries, never into the middle of one.
    int l=0,r=ORDINARY_ROWS;
    while(l<r) {
        int mid=(l+r)/2;
        unsigned p=table(0x8000+2*mid);
        if (p==ptr) return 1;
        if (p<ptr) l=mid+1; else r=mid;
    }
    return 0;
}
int names_char(int c) {
    return (c>='A' && c<='Z') || (c>='0' && c<='9') || c==' ' || (c>0 && c<128 && strchr("/-=!?&+%,.:",c)!=NULL);
}
static int valid(const char *s) {
    int n=0;
    if (!s || !*s || *s==' ') return 0;
    while (s[n]) {
        if (n==NICK_MAX || !names_char((unsigned char)s[n])) return 0;
        n++;
    }
    return s[n-1]!=' ';
}
static void text(char dst[16], unsigned ptr) {
    int i=0;
    for (;i<15;i++) {
        unsigned c=ptr==LORD?ram8(LORD+i):bank11(ptr+i);
        if (c<32 || c>126) break;
        dst[i]=(char)c;
    }
    dst[i]=0;
}
static void forget(int id) {
    Nick *a=&current.entry[id];
    if(!a->original)return;
    memset(a,0,sizeof *a);
    --active;
}
// At 03:EEA2, after the duplicate-name check succeeds, X is twice
// the character slot. This is a new identity even if a slot was reused
// within a frame and the game happened to roll the same original name.
// Rearranging squads and promoting an existing member do not assign names.
int names_assign_hook(void) {
    if(active && !rename_active() && !(cpu.x&1) && cpu.x<2*ARMY_SIZE)
        forget(cpu.x/2);
    return 0; // let the native store run
}
int names_set(int id,const char *s) {
    if (!names_allowed(id) || !s || (*s && !valid(s))) return 0;
    Nick *a=&current.entry[id];
    char old[16];
    text(old,original(id));
    forget(id);
    if (*s && strcmp(s,old)) {
        a->original=original(id);
        memcpy(a->text,s,strlen(s)+1);
        ++active;
    }
    return 1;
}
// The game leaves the last rendered name at string variable 1. Resolve
// it to a player's record, never to the location of a unit on the map.
#include "ui/ui.h"
#include "res/lz.h"
extern const char *ui_owner;
// Eleven names in the original recruit table are nine letters long.
// The name grid and saved nicknames still use the native eight slots.
enum { EDIT_CELLS=0x2054, INFO_CELLS=0x2048, HEADER_CELLS=0x2016, MAX_DISPLAY=9 };
static size_t display_width(const NameCard *c) {
    return strlen(c->original)>NICK_MAX?MAX_DISPLAY:NICK_MAX;
}
static uint8_t name_cell(const NameCard *c,const char *name,size_t n,size_t i) {
    if(i<n) return (uint8_t)name[i];
    return c->header && i==NICK_MAX ? 7 : ' ';
}
static int spells(const NameCard *c,const char *name) {
    size_t n=strlen(name), len=display_width(c);
    if(n>len) return 0;
    for(size_t i=0;i<len;i++)
        if(ram8(c->tile+2*i)!=name_cell(c,name,n,i)) return 0;
    return 1;
}
static int header_row(void) {
    // At nine letters the text engine wraps to column zero of row two.
    return ram8(0x1242)==1 || (ram8(0x1242)==2 && !ram8(0x1241) &&
        ram16(HEADER_CELLS+2*NICK_MAX)>=0x2441 && ram16(HEADER_CELLS+2*NICK_MAX)<=0x245a);
}
int names_inspect(NameCard *c) {
    *c=(NameCard){.id=-1};
    if (rename_active() || ram8(0x12b9)!=17) return 0;
    unsigned w=ram8(0x1238),h=ram8(0x1239);
    int widgets=!strcmp(ui_owner,"widget menu");
    if (w==18 && h==26 && ui_editor_active && widgets) {
        // $420 counts occupied positions, up to 5 in a squad and 22
        // on a Stock page. The former roster cell
        // ($1236) moves with the squad, but this status panel stays put.
        int n=ram16(RAM_WIDGET_END),i=ram16(RAM_WIDGET_FOCUS);
        if(n<1 || n>STOCK_PAGE_SIZE || ram8(0x420)!=n || i>=n || ram8(RAM_WIDGET_KIND+i)!=0xff)
            return 0;
        c->x=152; c->y=31; c->tile=EDIT_CELLS;
        c->up=1;
        for(int k=0;k<n;k++)
            if (ram8(RAM_WIDGET_Y+k)<ram8(RAM_WIDGET_Y+i)) c->up=0;
    } else if (w==16 && h==16 && !strcmp(ui_owner,"unit info window: next unit / close")) {
        c->x=96; c->y=24; c->tile=INFO_CELLS; c->up=1;
    } else if (w==10 && h==4 && widgets && !ram8(RAM_UNIT_WINDOW_ENEMY) &&
               ram8(0x420)==0x13 && header_row() && ram16(0x2014)==0x2406) {
        int n=ram16(RAM_WIDGET_END);
        if(n<1 || n>WIDGET_SLOTS || ram8(RAM_WIDGET_KIND+n-1)!=0x80) return 0;
        c->x=ram8(RAM_WIDGET_X+n-1)+8; c->y=ram8(RAM_WIDGET_Y+n-1)-2;
        c->tile=HEADER_CELLS; c->header=1;
        c->on_header=ram16(RAM_WIDGET_FOCUS)==n-1;
    } else return 0;
    if(c->x<8 || c->x>176 || c->y<6 || c->y>204) return 0;
    uint16_t ptr=ram16(0x12b7);
    for(int i=0;i<ARMY_SIZE;i++) {
        if (!ram8(RAW+i)) continue;
        unsigned tag=label_tag(i);
        if (ptr!=original(i) && ptr!=tag) continue;
        text(c->original,original(i));
        // A stale text variable must not let us change the previous
        // character during a redraw. A custom pointer already encodes
        // its slot, including when the player restores the old name.
        if (ptr!=tag && !spells(c,c->original)) return 0;
        if (c->header && ram8(0x1242)==2 && !spells(c,c->original)) return 0;
        if (names_allowed(i) && !names_read_only() &&
            (ui_editor_active || !ram8(RAM_UNIT_WINDOW_ENEMY))) c->id=i;
        const Nick *a=&current.entry[i];
        c->changed=named(i);
        strcpy(c->name,c->changed?a->text:c->original);
        return 1;
    }
    // Unknown/non-army identities never acquire an editable target.
    return 1;
}
int names_card(NameCard *c) {
    return names_inspect(c) && c->id>=0;
}

// The editor has a BG tilemap. Map windows have a second text buffer
// and already rasterized sprite tiles. Both survive while another menu
// is on top. Change only the cells belonging to the verified card.
// Canonical roster words and save data are never used as display caches.
static uint8_t glyphs[4096];
static int have_font(void) {
    static int loaded;
    if (!loaded) {
        char err[80]; size_t length;
        if (!g_rom || g_rom_size<=0x90000) return 0;
        uint8_t *font=lz_decompress(g_rom+0x90000,g_rom_size-0x90000,&length,NULL,err,sizeof err);
        if (!font || length<sizeof glyphs) { free(font); return 0; }
        memcpy(glyphs,font,sizeof glyphs);
        free(font); loaded=1;
    }
    return 1;
}
static int replace_cells(const NameCard *c,const char *next) {
    const int editor=c->tile==EDIT_CELLS, header=c->tile==HEADER_CELLS;
    if(!editor && !header && c->tile!=INFO_CELLS) return 0;
    uint8_t *cells=g_wram+c->tile, line[2*MAX_DISPLAY];
    if(!spells(c,c->name) && !spells(c,c->original)) return 0;
    size_t n=strlen(next), len=display_width(c);
    if(n>len) return 0;
    for(size_t i=0;i<len;i++) {
        line[2*i]=name_cell(c,next,n,i);
        line[2*i+1]=i<n?(editor?0:0x24):(header?0x24:0x20);
    }
    if(editor) {
        if(!ppu_replace_cached(0x7326,cells,line,2*len)) return 0;
    } else {
        uint8_t *mirror=g_wram+(header?0x3262:0x3288);
        unsigned vaddr=header?0xa220:0xa480;
        uint8_t *tiles=g_wram+0x8000+vaddr, sprites[32*MAX_DISPLAY];
        if(memcmp(cells,mirror,2*len) || !have_font()) return 0;
        // Sprite tiles are 4bpp. The text uses only the low planes.
        // A ninth letter in a compact header occupies its right edge.
        // The same edge one row below supplies all four border planes.
        const uint8_t *edge=tiles+32*(16+NICK_MAX);
        memcpy(sprites,tiles,32*len);
        for(size_t i=0;i<len;i++) {
            int border=header && i==NICK_MAX;
            uint8_t *dst=sprites+32*i;
            if(border && cells[2*i]==7) {
                if(memcmp(dst,edge,32)) return 0;
                memset(dst+16,0,16);
            } else if(memcmp(dst,glyphs+16*cells[2*i],16)) return 0;
            if(border && line[2*i]==7) {
                if(ram16(0x203a)!=0x2407) return 0;
                memcpy(dst,edge,32);
            } else memcpy(dst,glyphs+16*line[2*i],16);
        }
        if(!ppu_replace_cached(vaddr,tiles,sprites,32*len)) return 0;
        memcpy(tiles,sprites,32*len);
        memcpy(mirror,line,2*len);
        if(header && len>NICK_MAX) {
            // Restore the text cursor to where the native header ends.
            ram8_set(0x1241,n>NICK_MAX?0:n+1);
            ram8_set(0x1242,n>NICK_MAX?2:1);
        }
    }
    memcpy(cells,line,2*len);
    return 1;
}
void names_refresh_card(const NameCard *c) {
    int id=c->id;
    if(!names_allowed(id) || ram8(0x12b9)!=17) return;
    unsigned ptr=ram16(0x12b7);
    if(ptr!=original(id) && ptr!=label_tag(id)) return;
    char base[16];
    text(base,original(id));
    if(strcmp(c->original,base)) return;
    int custom=named(id);
    const char *name=custom?current.entry[id].text:base;
    if(!replace_cells(c,name)) return;
    // A later pass may reuse the string variable without loading the
    // roster again. In particular a restored name must retire its tag.
    unsigned addr=custom?label_tag(id):original(id);
    ram8_set(0x12b7,addr);
    ram8_set(0x12b8,addr>>8);
    // A movement message can leave a second reference to the leader.
    // Only retire our own tag, never another character's native word.
    if(!custom && ram8(0x12b5)==17 && ram16(0x12b3)==label_tag(id)) {
        ram8_set(0x12b3,addr);
        ram8_set(0x12b4,addr>>8);
    }
}

// HD36 could save a second edit with a tagged string variable, but
// the *first* nickname still in the tiles. Remember that concrete row
// only on load. Never infer an old spelling from a live redraw or by
// searching for a matching string elsewhere on the screen.
static NameCard previous;
static void remember_loaded_row(void) {
    unsigned tag=ram16(0x12b7);
    if(ram8(0x12b9)!=17 || tag<NICK_BASE || (tag-NICK_BASE)%NICK_STRIDE) return;
    int id=(tag-NICK_BASE)/NICK_STRIDE;
    if(!names_allowed(id)) return;
    int width=ram8(0x1238),height=ram8(0x1239);
    NameCard c={.id=id};
    if(width==18 && height==26)c.tile=EDIT_CELLS;
    else if(width==16 && height==16)c.tile=INFO_CELLS;
    else if(width==10 && height==4){c.tile=HEADER_CELLS;c.header=1;}
    else return;
    text(c.original,original(id));
    for(int i=0;i<NICK_MAX;i++) c.name[i]=ram8(c.tile+2*i);
    int end=NICK_MAX;
    while(end && c.name[end-1]==' ')c.name[--end]=0;
    if(valid(c.name) && spells(&c,c.name))previous=c;
}

// Older states may contain pre-rename tiles. Repair these on the first
// visible frame. Use a transient paint for that already rendered frame
// or when a nonstandard layout cannot be safely modified.
static void refresh_card(void) {
    NameCard c;
    if (!names_card(&c)) return;
    size_t n=strlen(c.name);
    if(n>MAX_DISPLAY || spells(&c,c.name)) {
        previous.id=0;
        return;
    }
    if(previous.id==c.id && previous.tile==c.tile &&
       ram16(0x12b7)==label_tag(c.id) && !strcmp(c.original,previous.original) &&
       spells(&previous,previous.name)) names_refresh_card(&previous);
    else if(spells(&c,c.original)) names_refresh_card(&c);
    previous.id=0;
    if(!have_font()) return;
    int base=256*c.y+c.x;
    uint32_t bg=g_framebuf[base-1];
    int width=c.header && n<=NICK_MAX?NICK_MAX:(int)display_width(&c);
    for(int i=0;i<width;i++) {
        uint8_t ch=i<(int)n ? (uint8_t)c.name[i] : ' ';
        for(int y=0;y<8;y++) {
            const uint8_t *p=glyphs+ch*16+2*y;
            for(int x=0;x<8;x++) g_framebuf[base+256*y+8*i+x]=
                (p[1] & (0x80>>x)) ? 0xffffffffu : bg;
        }
    }
}
void names_new_game(void) {
    previous.id=0;
    if (active) memset(&current,0,sizeof current);
    active=0;
}
// Squad changes only move the member index. When a character is actually
// erased, clear the record before that slot can be allocated to a recruit.
void names_frame(void) {
    if (rename_active()) return;
    if(active) for(int id=1;id<ARMY_SIZE;id++) {
        Nick *a=&current.entry[id];
        if(a->original && (a->original!=original(id) || !names_allowed(id)))
            forget(id);
    }
    if(previous.id && (ram8(0x12b9)!=17 || ram16(0x12b7)!=label_tag(previous.id))) previous.id=0;
    if(ram8(0x12b9)==17)refresh_card();
}
// Only the game's presentation reads of the name word are redirected.
// Creation, copies, event identity checks, and name deduplication keep
// using the native value. The text engine reads the result via bank 11.
uint16_t names_label(unsigned bank,unsigned pc,unsigned x,uint16_t value) {
    if (!active || (x&1) || x>=ARMY_SIZE*2) return value;
    // Both leader lists and the two card layouts use string variables,
    // as do five event sites (including movement completion). Three
    // unit-picker paths build sprites from a direct string pointer.
    // 05:9B26 and 06:A59D copy identity and must remain native.
    switch (((bank&127)<<16) | (pc&0xffff)) {
        case 0x028a9f: case 0x02b944: case 0x02d1ca:
        case 0x058907: case 0x058fb4: case 0x059194: case 0x0594d5: case 0x05c11d:
        case 0x098fcc: case 0x0990a0: case 0x0991af: case 0x099f8e: case 0x09a22f:
            break;
        default: return value;
    }
    int id=x/2;
    if (value!=current.entry[id].original || !named(id)) return value;
    return label_tag(id);
}
int names_try(unsigned off,uint8_t *value) {
    unsigned id=off/NICK_STRIDE, k=off%NICK_STRIDE;
    if (!active || id>=ARMY_SIZE || !named(id)) return 0;
    *value=k<NICK_MAX ? (uint8_t)current.entry[id].text[k] : 0;
    return 1;
}

// The game copies character data into three identical slots at 00:8146.
// At 00:81D2 the payload is complete but length, timestamp and checksum
// are still pending. Bind the external names to that exact payload.
static int any(const ArmyNames *a) {
    for(int i=1;i<ARMY_SIZE;i++) if(a->entry[i].original) return 1;
    return 0;
}
static uint32_t stamp(int slot,int len) {
    if(len<5 || len>SLOT_LEN-2) return 0;
    return crc32_buf(g_sram+2+slot*SLOT_LEN+4,len-4);
}
static int matches(int slot) {
    const uint8_t *p=g_sram+2+slot*SLOT_LEN;
    return saved[slot].stamp && saved[slot].stamp==stamp(slot,p[0]+256*p[1]);
}
static void changed(void) { ++revision; dirty=1; }
void names_save_slot(int slot) {
    if ((unsigned)slot>=NUM_SLOTS || (!active && !any(&saved[slot].army))) return;
    int len=ram16(cpu.d)-2-slot*SLOT_LEN;
    Slot next={0};
    if (active) {
        next.stamp=stamp(slot,len);
        if (!next.stamp) return;
        next.army=current;
    }
    if (memcmp(&saved[slot],&next,sizeof next)) { saved[slot]=next; changed(); }
}
static void restore(const ArmyNames *a) {
    names_new_game();
    for(int i=1;i<ARMY_SIZE;i++) {
        const Nick *n=&a->entry[i];
        if (n->original && n->original==original(i) && !n->text[NICK_MAX] && valid(n->text))
            names_set(i,n->text);
    }
}
void names_load_slot(int slot) {
    names_new_game();
    if ((unsigned)slot<NUM_SLOTS && matches(slot)) restore(&saved[slot].army);
}
uint32_t names_revision(void) { return revision; }
int names_read_only(void) { return locked; }

// A quicksave contains SRAM. Carry the corresponding saved names as well
// as the live ones. No extension is written for an unmodified run.
static const char tag[8]={'O','G','R','N','A','M','E','1'};
size_t names_state_bytes(const uint8_t *data,size_t n) {
    size_t bytes=sizeof tag+sizeof current+sizeof saved;
    return n>=bytes && !memcmp(data,tag,sizeof tag) ? bytes : 0;
}
void names_state(StateIO *s,int complete) {
    if (s->save) {
        if (!active && !any(&saved[0].army) && !any(&saved[1].army) && !any(&saved[2].army)) return;
        sio(s,(void*)tag,sizeof tag);
        SIO(s,current); SIO(s,saved);
        return;
    }
    names_new_game();
    if (names_state_bytes(s->buf+s->pos,s->cap-s->pos)) {
        s->pos+=sizeof tag;
        ArmyNames live={0};
        SIO(s,live);
        restore(&live);
        if (memcmp(saved,s->buf+s->pos,sizeof saved)) changed();
        SIO(s,saved);
    } else if (complete && (any(&saved[0].army) || any(&saved[1].army) || any(&saved[2].army))) {
        // New manual states explicitly distinguish an empty set of names
        // from a legacy state made without any nickname support. Only the
        // former can roll back edits on an otherwise unchanged SRAM slot.
        memset(saved,0,sizeof saved);
        changed();
    }
    // Restoring the original name can leave a tagged card even when
    // there are no remaining nicknames and thus no state extension.
    remember_loaded_row();
}
// The sidecar travels with ogre.srm. Unknown or damaged files are left
// untouched. Closing without saving never commits pending character edits.
void names_start(const char *base) {
    names_new_game();
    locked=dirty=revision=0;
    memset(saved,0,sizeof saved);
    if (!base) return;
    char path[1240];
    snprintf(path,sizeof path,"%s.names",base);
    FILE *f=fopen(path,"rb");
    if (!f) { locked=errno!=ENOENT; return; }
    char hdr[8]; uint32_t crc;
    if (fread(hdr,1,sizeof hdr,f)!=sizeof hdr || memcmp(hdr,tag,sizeof tag) ||
        fread(saved,1,sizeof saved,f)!=sizeof saved || fread(&crc,1,sizeof crc,f)!=sizeof crc ||
        crc!=crc32_buf(saved,sizeof saved) || fgetc(f)!=EOF || ferror(f)) {
        locked=1;
        memset(saved,0,sizeof saved);
        fprintf(stderr,"Name file unreadable, preserving %s\n",path);
    }
    fclose(f);
}
// Use the same sidecar bytes for direct writes and coordinated saves.
size_t names_pending(uint8_t out[NAMES_FILE_MAX]) {
    _Static_assert(sizeof tag+sizeof saved+sizeof(uint32_t)<=NAMES_FILE_MAX,"nickname file buffer");
    if (!dirty || locked) return 0;
    uint32_t crc=crc32_buf(saved,sizeof saved);
    memcpy(out,tag,sizeof tag);
    memcpy(out+sizeof tag,saved,sizeof saved);
    memcpy(out+sizeof tag+sizeof saved,&crc,sizeof crc);
    return sizeof tag+sizeof saved+sizeof crc;
}
void names_committed(void) { dirty=0; }
int names_flush(const char *base) {
    uint8_t data[NAMES_FILE_MAX];
    size_t n=names_pending(data);
    if (!n) return 1;
    char path[1240],tmp[1260];
    snprintf(path,sizeof path,"%s.names",base);
    snprintf(tmp,sizeof tmp,"%s.new",path);
    FILE *f=fopen(tmp,"wb");
    int ok=f && fwrite(data,1,n,f)==n;
    if (f && fclose(f)) ok=0;
#ifdef _WIN32
    if (ok) ok=MoveFileExA(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
#else
    if (ok) ok=rename(tmp,path)==0;
#endif
    if (!ok) { fprintf(stderr,"Could not write names to %s\n",path); return 0; }
    dirty=0;
    return 1;
}
