// Run against an isolated base install. The script builds temporary army,
// deployed unit and member checkpoints using game input, never bundled data.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/cpu.h"
#include "core/wide.h"
#include "core/hdtext.h"
#include "game/wram.h"
#include "game/names.h"
#include "game/name_session.h"
#include "platform/platform.h"
#include "platform/savestate.h"
#include "res/lz.h"
#include "ui/ui.h"
void run_frame(void);
static void ticks(int frames) {
    int16_t buf[4096];
    while(frames--) {
        ui_begin_tick(0,1); g_joy[0]=0;
#ifdef HD48_ROSTER_SAMPLE
        // Keep every CPU, input and audio tick. Draw the last frame of
        // each interaction, where the tests read the card and video RAM.
        g_ppu_skip_render=frames!=0;
#endif
        run_frame(); ui_end_frame();
        while(apu_take_samples(buf,2048)) {}
    }
}
static void load(const char *file,int margin) {
    assert(state_load(file));
    ui_map_reset(); ui_pointer_cancel(); ui_begin_targets(NULL);
    wide_capture=1; ui_change_margin(margin);
    ticks(12);
}
static uint16_t native(int id) { return ram16(0xc7e + 2*id); }
static void set16(int off,unsigned v) {
    g_wram[off]=v; g_wram[off+1]=v>>8;
}
// Run each installed instruction (and its real store), not just the name
// helper. Bank 05 uses 8-bit A and 16-bit index registers for these LDYs.
static const unsigned sites[]={
    0x028a9f,0x099f8e, // indexed list of leaders
    0x02b944,0x02d1ca,0x09a22f, // member and header
    0x058907,0x058fb4,0x059194,0x0594d5,0x05c11d, // event variables
    0x098fcc,0x0990a0,0x0991af // sprite text
};
static void verify(int id,const char *name) {
    uint16_t base=native(id);
    for(unsigned i=0;i<sizeof sites/sizeof *sites;i++) {
        unsigned p=sites[i],op=fetch8_at(p);
        assert((op==0xbf || op==0xbc) && fetch8_at(p+1)==0x7e && fetch8_at(p+2)==0x0c);
        int out=i<2?0x12bf:i<5||i==9?0x12b7:i<10?0x12b3:0x10;
        set16(2,12);
        set16(out,0xaaaa);
        cpu=(Cpu){.pb=p>>16,.pc=p,.db=p>>16,.s=0x1ef0,.fm=op==0xbc,.x=2*id};
        interp_one();
        if(i<2)interp_one();
        interp_one();
        unsigned addr=ram16(out);
        assert(native(id)==base);
        if(!name) { assert(addr==base); continue; }
        assert(addr==NICK_BASE+NICK_STRIDE*id);
        for(size_t k=0;k<=strlen(name);k++) {
            assert(rd8(0x110000+addr+k)==(uint8_t)name[k]);
            assert(rd8(0x910000+addr+k)==(uint8_t)name[k]);
        }
    }
}
static void paths(const char *file) {
    load(file,0);
    assert(names_allowed(5) && names_allowed(6));
    char name[]="A 3-+?!Z";
    for(int k=NICK_MAX;k>0;k--) {
        name[k]=0;
        if(name[k-1]==' ')name[k-1]='B';
        assert(names_set(5,name));
        verify(5,name);
        verify(6,NULL);
    }
    puts("PASS all 13 indexed name displays, lengths 1 to 8, punctuation, internal space and mirrored bank.");
    assert(names_set(5,"ECHO") && names_set(6,"ECHO"));
    verify(5,"ECHO"); verify(6,"ECHO");
    assert(names_set(5,"ALPHA"));
    verify(5,"ALPHA"); verify(6,"ECHO");
    // A non-army slot may hold exactly the same original name word.
    set16(0xc7e + 2*107,native(5));
    g_wram[0x7ba+107]=g_wram[0x7ba+5];
    verify(107,NULL); verify(0,NULL);
    // The Lord's three direct loads are never redirected.
    unsigned fixed[]={0x058e5e,0x059ed4,0x05c123};
    for(int i=0;i<3;i++) {
        cpu=(Cpu){.pb=5,.pc=fixed[i],.db=5,.fm=1,.x=10};
        interp_one();assert(cpu.y==native(0));
    }
    // Identity copies and the duplicate check must receive native words.
    unsigned raw[]={0x059b26,0x06a59d,0x04dc8b};
    for(int i=0;i<3;i++) {
        unsigned p=raw[i];
        cpu=(Cpu){.pb=p>>16,.pc=p,.db=p>>16,.x=10,.a=i==2?native(5):0};
        interp_one();
        assert(cpu.a==native(5) && (i!=2 || cpu.fz));
    }
    assert(names_set(5,"")); verify(5,NULL);verify(6,"ECHO");
    puts("PASS duplicate nicknames, isolated reset, matching enemy pointer, Lord, roster copies and name checks.");
}
static uint8_t v[1<<19];
static uint8_t *font;
static void video(void) {
    StateIO io={v,0,sizeof v,1,0};ppu_state(&io);assert(!io.err);
}
static void expect(int id,int cell,const char *name,int changed) {
    NameCard c;
    assert(names_card(&c) && c.id==id && c.tile==cell && c.changed==changed);
    assert(!strcmp(c.name,name));
    assert(ram16(0x12b7)==(changed?NICK_BASE+id*NICK_STRIDE:native(id)));
    video();
    for(int i=0;i<(strlen(c.original)>8?9:8);i++) {
        int ch=i<(int)strlen(name)?name[i]:(i==8 && c.header?7:' ');
        int value=ram16(cell+2*i);
        assert((value&255)==ch);
        if(cell==0x2054) {
            int a=0x7326+2*i;
            assert(value==v[a]+256*v[a+1]);
        } else {
            int a=(cell==0x2016?0xa220:0xa480)+32*i;
            assert(ram16((cell==0x2016?0x3262:0x3288)+2*i)==value);
            assert(!memcmp(g_wram+0x8000+a,v+a,32));
            if(ch==7)assert(!memcmp(v+a,v+a+512,32));
            else assert(!memcmp(v+a,font+16*ch,16));
        }
    }
}
static void rename_to(int id,const char *value) {
    assert(rename_begin(id));
    if(!value)rename_cancel();
    else if(!value[0])rename_original();
    else {
        name_type(value);name_type("\n");
        for(int i=0;i<110 && !rename_done();i++)ticks(1);
    }
    assert(rename_done() && rename_return()==(value!=NULL));
    ticks(12);
}
static void card(const char *file,int margin,int cell) {
    load(file,margin);
    NameCard c;
    assert(names_card(&c) && c.tile==cell);
    int id=c.id;
    uint16_t orig=native(id);
    uint8_t sram[sizeof g_sram];memcpy(sram,g_sram,sizeof sram);
    expect(id,cell,c.original,0);
    rename_to(id,"SKY LARK");expect(id,cell,"SKY LARK",1);
    assert(state_save(getenv("ROUNDTRIP")));
    rename_to(id,"Q");expect(id,cell,"Q",1);
    rename_to(id,NULL);expect(id,cell,"Q",1);
    load(getenv("ROUNDTRIP"),margin);expect(id,cell,"SKY LARK",1);
    rename_to(id,"B7");expect(id,cell,"B7",1);
    if(c.header) { set16(0x12b3,ram16(0x12b7));g_wram[0x12b5]=17; }
    rename_to(id,"");expect(id,cell,c.original,0);
    if(c.header) assert(ram16(0x12b3)==orig);
    assert(!memcmp(sram,g_sram,sizeof sram) && native(id)==orig);
    // Model old state files whose nickname was changed again or cleared
    // after the first alias had already been drawn into the window.
    rename_to(id,"NIMBUS");
    assert(names_set(id,"ARC") && state_save(getenv("ROUNDTRIP")));
    load(getenv("ROUNDTRIP"),margin);expect(id,cell,"ARC",1);
    assert(names_set(id,"") && state_save(getenv("ROUNDTRIP")));
    load(getenv("ROUNDTRIP"),margin);expect(id,cell,c.original,0);
    printf("PASS title %04x margin %d, 8 to 1 letters, cancel, state reload, rename and restore in actual display memory.\n",cell,margin);
}
static void click(int x,int y,int count) {
    ui_mouse_move(x,y);ticks(10);ui_mouse_click(x,y,UI_CLICK_LEFT);ticks(count);
}
// Place each of the game's nine-letter originals on a disposable army
// record, then let the unmodified game build the complete window.
static void long_names(void) {
    int cases=0;
    for(int k=0;k<1650;k++) {
        const uint8_t *p=g_rom+0x88000+2*k;
        unsigned ptr=p[0]+256*p[1];
        if(p[2]+256*p[3]-ptr!=10)continue;
        for(int t=0;t<3;t++) {
            int id=t==2?6:5;
            int cell=t==0?0x2054:t==1?0x2016:0x2048;
            load(getenv(t==0?"UNITS":t==1?"DEPLOY":"FIELD"),t==1?71:0);
            set16(0xc7e + 2*id,ptr);
            if(!t)click(36,112,105);
            else if(t==1)click(112,95,64);
            else click(136,58,75);
            NameCard c;
            assert(names_card(&c) && c.id==id && strlen(c.original)==9);
            expect(id,cell,c.original,0);
            char eight[9];memcpy(eight,c.original,8);eight[8]=0;
            rename_to(id,eight);expect(id,cell,eight,1);
            rename_to(id,"J");expect(id,cell,"J",1);
            rename_to(id,"");expect(id,cell,c.original,0);
            assert(native(id)==ptr);
        }
        cases++;
    }
    assert(cases==11);
    puts("PASS all 11 nine-letter originals in three native windows, identical prefix, short rename, header border and full restore.");
}
static void movement(void) {
    for(int m=0;m<=71;m+=71) {
        load(getenv("DEPLOY"),m);
        click(112,95,57);
        rename_to(5,"MOONSHAD");expect(5,0x2016,"MOONSHAD",1);
        click(136,58,63);
        NameCard other;
        assert(names_card(&other) && other.id==6 && !other.changed);
        ui_mouse_click(126,64,UI_CLICK_RIGHT);ticks(51);
        expect(5,0x2016,"MOONSHAD",1);
        ui_mouse_click(116,58,UI_CLICK_RIGHT);ticks(230);
        // The installed movement-complete event resolves a leader into
        // variable zero, independently of the card's variable one.
        assert(ram16(0x12b3)==NICK_BASE+5*NICK_STRIDE && ram8(0x12b5)==17);
        for(int i=0;i<8;i++)assert(rd8(0x110000+ram16(0x12b3)+i)=="MOONSHAD"[i]);
    }
    puts("PASS opening another member, returning to leader and receiving the movement-complete message in both widths.");
}
// Optional independent, in-memory coverage on a populated campaign.
static void campaign(const char *path) {
    assert(state_load(path));
    int ok=0, locked=0;
    uint8_t records[2*ARMY_SIZE];
    memcpy(records,g_wram+0xc7e,sizeof records);
    for(int i=0;i<ARMY_SIZE;i++)if(ram8(0x7ba+i)) {
        if(!names_allowed(i)) {
            assert(!names_set(i,"TEST"));
            verify(i,NULL);locked++;
        } else {
            char tmp[16];snprintf(tmp,sizeof tmp,"UNIT%02d",i);
            assert(names_set(i,tmp));ok++;
        }
    }
    for(int i=1;i<ARMY_SIZE;i++)if(names_allowed(i)) {
        char tmp[16];snprintf(tmp,sizeof tmp,"UNIT%02d",i);
        verify(i,tmp);
    }
    assert(!memcmp(records,g_wram+0xc7e,sizeof records));
    printf("PASS all 13 display reads for %d renamed and %d protected characters in a temporary campaign copy.\n",ok,locked);
}
// Compare a committed edit against the same title drawn from scratch.
// The final 8 pixels include the ninth original letter or window edge.
static void store_label(const NameCard *c,uint32_t *dest) {
    for(int row=0;row<8;row++)memcpy(dest+72*row,g_framebuf+256*(c->y+row)+c->x,72*sizeof(uint32_t));
}
static void pixels(void) {
    ppu_hd_set_font(font,"ABCDEFGHIJKLMNOPQRSTUVWXYZ1234567890");
    int num=0;
    for(int t=0;t<3;t++)for(int k=0;k<3;k++)for(int hd=0;hd<=1;hd++){
        const char *in=getenv(t==0?"UNITS":t==1?"DEPLOY":"FIELD");
        int id=t==2?6:5,cell=t==0?0x2054:t==1?0x2016:0x2048;
        const char *name=k==0?"ASHE":k==1?"SUNDANCE":"Z";
        uint32_t labels[2][8*72],original[2][8*72];
        for(int direct=0;direct<2;direct++){
            g_hd_text=hd;
            load(in,hd?71:0);
            if(k==2)memcpy(g_wram+0xc7e +2*id,g_rom+0x88000+2*1368,2);
            if(direct)assert(names_set(id,name));
            if(!t)click(36,112,105); else if(t==1)click(112,95,62); else click(136,58,75);
            NameCard c;assert(names_card(&c) && c.id==id);
            if(!direct) {store_label(&c,original[0]);rename_to(id,name);} else ticks(12);
            expect(id,cell,name,1);
            store_label(&c,labels[direct]);
            if(!direct) {
                assert(memcmp(labels[0],original[0],sizeof labels[0]));
                rename_to(id,"");store_label(&c,original[1]);
                assert(!memcmp(original[0],original[1],sizeof original[0]));
            }
        }
        assert(!memcmp(labels[0],labels[1],sizeof labels[0]));
        printf("PASS window %04x, font capture %d, %s, 72 by 8 pixels match a fresh draw and original resets exactly.\n",cell,hd,name);
        num++;
    }
    assert(num==18);
}
int __wrap_headless_run(const Options *o) {
    if(getenv("HD37_CAMPAIGN")) {campaign(getenv("HD37_CAMPAIGN"));return 0;}
    size_t size; char err[100];
    font=lz_decompress(g_rom+0x90000,g_rom_size-0x90000,&size,NULL,err,sizeof err);
    assert(font && size>=4096);
    if(getenv("HD37_PIXELS")) {pixels();free(font);return 0;}
    paths(o->load_state);
    for(int m=0;m<=71;m+=71) {
        card(o->load_state,m,0x2054);
        card(getenv("FIELD"),m,0x2016);
        card(getenv("MEMBER"),m,0x2048);
    }
    movement();
    long_names();
    free(font);
    return 0;
}
