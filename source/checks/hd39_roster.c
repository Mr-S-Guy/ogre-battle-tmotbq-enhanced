// HD39. These checks build temporary armies, never touch a player save,
// and use the installed US game for the name table, widgets and grid.
// The class/name matrix deliberately includes cross-pool combinations
// and tests binding at the 13 real display reads after class changes.
#define __wrap_headless_run older_name_tests
#include "hd37_names.c"
#undef __wrap_headless_run
#include "core/hooks.h"
#include "platform/paths.h"

static unsigned ptr_at(int row) {
    assert(row>=0 && row<1694);
    const uint8_t *r=g_rom+0x88000+2*row;
    return r[0]+256u*r[1];
}
static void install(int id,int cls,unsigned ptr) {
    g_wram[0x7ba+id]=cls;
    set16(0xc7e + 2*id,ptr);
}
static char aliases[100][9];
static unsigned alias_seed;
static unsigned collision;
static void attach_nickname(int id,int n) {
    // Every character in the native keyboard. Shuffle duplicate names
    // in between the random edits. Vary the lengths and embed spaces.
    static const char letters[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ/-=!?&+%,.: ";
    char *s=aliases[id];
    if(id%19<2) {strcpy(s,"ECHO");collision++;}
    else {
        unsigned r=++alias_seed*2654435761u;
        for(int j=0;j<n;j++) {
            r=r*1664525+1013904223;
            s[j]=letters[(r>>8)%((j && j+1<n)?48:47)];
        }
        s[n]=0;
    }
    // If the random spelling is also the original, this would be a reset.
    const unsigned char *old=g_rom+0x88000+(native(id)&0x7fff);
    if(!memcmp(s,old,strlen(s)) && (old[strlen(s)]<32 || old[strlen(s)]>126))s[0]=s[0]=='X'?'Z':'X';
    assert(names_allowed(id) && names_set(id,s));
}
static void visible(int id,const char *s) {
    uint8_t k;
    if(!s){ assert(!names_try(id*NICK_STRIDE,&k));return; }
    for(size_t i=0;i<=strlen(s);i++)
        assert(names_try(id*NICK_STRIDE+i,&k) && k==s[i]);
}
static void allocation(int id) {
    cpu.x=2*id;
    HookFn hk=hook_find(HOOK_KEY(3,0xeea2,0,0));
    assert(hk && !hk());
}
static void matrix(const Options *o) {
    assert(state_load(o->load_state));
    unsigned changed=0,rounds=0;
    for(int pass=0;pass<77;pass++) {
        for(int first=0;first<1650;first+=99) {
            int count=1650-first>99?99:1650-first;
            names_new_game();
            for(int id=1;id<=count;id++) {
                int row=first+id-1,cls=1+(row+pass)%77;
                install(id,cls,ptr_at(row));
                attach_nickname(id,1+(row+pass)%8);
                // Invalid edits must preserve the earlier name.
                assert(!names_set(id,"123456789") && !names_set(id,NULL));
                assert(!names_set(id,"A@B") && !names_set(id," ") && !names_set(id,"Z "));
                verify(id,aliases[id]);
                changed++;
            }
            // Move members to different squads and Stock positions.
            for(int id=1;id<=count;id++) {
                g_wram[0xe81+count-id]=id;
                g_wram[RAM_STOCK+id-1]=id;
                g_wram[0x7ba+id]=1+ram8(0x7ba+id)%77;
            }
            names_frame();
            for(int id=1;id<=count;id++) visible(id,aliases[id]);
            assert(state_save(getenv("ROUNDTRIP")));
            names_new_game();
            for(int id=1;id<=count;id++) visible(id,NULL);
            assert(state_load(getenv("ROUNDTRIP")));
            rounds++;
            for(int id=1;id<=count;id++) {
                assert(native(id)==ptr_at(first+id-1));
                verify(id,aliases[id]);
                if(id%3==0) allocation(id); // even if the next recruit rerolls the same name
                else if(id%3==1) {
                    g_wram[0x7ba+id]=0;names_frame();g_wram[0x7ba+id]=1;
                } else {
                    install(id,101,ptr_at(1669));names_frame();
                    install(id,2,ptr_at(first+id-1));
                }
                visible(id,NULL);
            }
        }
    }
    printf("PASS %u ordinary class and name pairs (77 x 1650), %u aliases deliberately shared, %u temporary state restores, %u native display reads. Removal, story replacement and same-frame reuse.\n",changed,collision,rounds,changed*26);
    int locked=0;
    for(int row=1650;row<1694;row++)for(int cls=1;cls<=125;cls++){
        int id=1+(row+cls)%99;
        install(id,cls,ptr_at(row));
        assert(!names_set(id,"X") && !names_allowed(id) && !rename_begin(id));
        verify(id,NULL);
        locked++;
    }
    for(int i=0;i<1650;i++){
        install(0,1,ptr_at(i));assert(!names_allowed(0));
        install(1,1,ptr_at(i)+1);assert(!names_allowed(1));
        for(int cls=78;cls<=125;cls++){
            install(1,cls,ptr_at(i));assert(!names_set(1,"NO"));
        }
    }
    printf("PASS %d fixed-identity combinations across all classes, 79200 fixed-class combinations with ordinary pointers. Lord slot and mid-string pointers blocked.\n",locked);
}
static void cards(void) {
    // Use the existing deployed formation, open real character cards.
    // Make all five names the same before editing one. Every other member
    // must keep its own nickname through cancel, reset and reload.
    int count=0;
    for(int t=0;t<3;t++){
        int id=t==2?6:5;
        int tile=t==2?0x2048:t==1?0x2016:0x2054;
        load(getenv(t==2?"FIELD":t==1?"DEPLOY":"UNITS"),t==0?0:71);
        for(int slot=5;slot<10;slot++) assert(names_set(slot,"TWINS"));
        if(t==0)click(36,112,105);
        else if(t==1)click(112,95,64);
        else click(136,58,75);
        expect(id,tile,"TWINS",1);
        NameCard c; assert(names_card(&c));
        const char *chars="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ/-=!?&+%,.: ";
        for(int k=0;k<48;k++) {
            char v[]="T 00O-Q1"; v[1]=chars[k];
            if(k%8==0) {
                assert(rename_begin(id));
                name_type("  aX\b");
                ticks(22);
                rename_cancel();assert(!rename_return());
                ticks(12);
                expect(id,tile,c.name,1);
            }
            rename_to(id,v);
            expect(id,tile,v,1);
            for(int i=5;i<10;i++)visible(i,i==id?v:"TWINS");
            if(k%8==7) {
                assert(state_save(getenv("ROUNDTRIP")));
                rename_to(id,"");
                expect(id,tile,c.original,0);
                load(getenv("ROUNDTRIP"),k%16==7?71:0);
                expect(id,tile,v,1);
            }
            assert(names_card(&c));count++;
        }
        rename_to(id,"  a b  ");
        expect(id,tile,"A B",1);
    }
    printf("PASS %d actual name-grid commits in three windows, 48 characters, 18 cancellations, 18 restores and reloads, trimmed names and untouched teammates.\n",count);
}
// Visit every Stock position through the native View Status widgets.
// Give one Stock page 22 members at a time. Keep their natural classes
// and stats, replacing just their original-name indices on the test copy.
static void all_stock(void) {
    alias_seed=0;
    unsigned hits=0, failures=0;
    for(int first=0;first<1694;first+=22)for(int custom=0;custom<2;custom++) {
        if(custom && first>=1650)continue;
        int margin=((first/22+custom)%2)*71;
        load(getenv("UNITS"),margin);
        names_new_game();
        for(int j=1;j<100;j++)if(j<5 || j>26) install(j,0,0);
        for(int i=0;i<22;i++) {
            int id=i+5;
            g_wram[RAM_STOCK+i]=id;
            set16(0xc7e +2*id,ptr_at(first+i));
            if(custom) attach_nickname(id,1+(first+i)%8);
        }
        g_wram[RAM_STOCK+22]=0xff;g_wram[RAM_PANEL_ITEM+1]=0xf0;
        click(36,112,120);
        assert(ram16(RAM_WIDGET_END)==22);
        for(int iter=0;iter<22;iter++) {
            int i=iter*7%22,id=5+i;
            int x=ram8(RAM_WIDGET_X+i),y=ram8(RAM_WIDGET_Y+i);
            ui_mouse_move(x+6,y+8);ticks(26);
            NameCard c;
            int inspect=names_inspect(&c);
            int desired=first<1650?id:-1;
            if(!inspect || c.id!=desired || c.changed!=custom || ram16(RAM_WIDGET_FOCUS)!=i) {
                fprintf(stderr,"FAIL stock, index %d, custom %d, inspect %d, id %d expected %d, changed %d, focus %d expected %d.\n",first+i,custom,inspect,c.id,desired,c.changed,ram16(RAM_WIDGET_FOCUS),i);
                assert(++failures<15);
            } else if(desired>=0) {
                expect(id,0x2054,custom?aliases[id]:c.original,custom);
            } else assert(!rename_begin(id));
            hits++;
        }
    }
    assert(!failures && hits==3344);
    printf("PASS %u Stock card visits in 152 full 22-member groups. 1650 original names, 1650 edits and 44 locked identities.\n",hits);
}
int __wrap_headless_run(const Options *o) {
    setbuf(stdout,NULL);
    size_t size; char err[100];
    font=lz_decompress(g_rom+0x90000,g_rom_size-0x90000,&size,NULL,err,sizeof err);
    assert(font && size>=4096);
    if(!getenv("PART")||strstr(getenv("PART"),"matrix")) matrix(o);
    if(!getenv("PART")||strstr(getenv("PART"),"cards")) cards();
    if(!getenv("PART")||strstr(getenv("PART"),"stock")) all_stock();
    free(font);
    return 0;
}
