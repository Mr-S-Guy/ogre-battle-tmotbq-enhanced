// Direct interpreter checks against the installed US game. No copied code,
// saved game or test ROM. Only synthetic battle slots in this process.
// Use checks/hd40_kiss.sh from an interpreter build.
#include "core/snes.h"
#include "platform/platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void run_frame(void);
#define W g_wram
static unsigned normal, reversed, self, self_group, last, doubles, clears;
static int caster, cls, living, roll, code;
static int random_input, random_output;

static void check(int condition, int line) {
    if (condition) return;
    fprintf(stderr, "KISS check line %d failed at %02x:%04x class=%d slot=%d "
            "living=%02x roll=%d code=%02x RNG=%d/%d\n", line, cpu.pb,
            cpu.pc, cls, caster, living, roll, code, random_input, random_output);
    exit(1);
}
#define CHECK(test) check((test),__LINE__)

static int word(int addr) { return W[addr] | W[addr+1]<<8; }
static void put(int addr, int v) { W[addr]=v; W[addr+1]=v>>8; }

enum { RETURN_PC=0x4611 };
static void execute(int entry, int stop) {
    cpu=(Cpu){.pb=3,.db=3,.pc=entry,.s=0x1dfa,.fm=1,.fi=1};
    put(cpu.s+1, RETURN_PC-1);
    for (int i=0;i<6000;i++) {
        if (cpu.pb==3 && cpu.pc==stop) {
            if (stop==RETURN_PC) CHECK(cpu.s==0x1dfc);
            return;
        }
        // Observe the actual call at 03:8CB3 through the WRAM trampoline to
        // 00:8510. Do not substitute a host random number or bypass the call.
        if (cpu.pb==0 && cpu.pc==0x8510) random_input=cpu.a&255;
        if (cpu.pb==3 && cpu.pc==0x8cb6) random_output=cpu.a&255;
        interp_one();
    }
    CHECK(0);
}

static void setup(void) {
    memset(W,0,0x40);
    memset(W+0xf879,0,0x160);
    W[0xcb]=6; W[0xcc]=0; W[0xd8]=0;
    W[0xf93e]=25;
    W[0xf941]=10;
    put(0x11c6,0); put(0x11ca,roll); put(0x11cc,roll);
    for (int i=0;i<10;i++) {
        int unit=i<5?i:125+i-5;
        int id=i<5?i:100+i-5;
        W[0xe81+unit]=id;
        W[0x85a+id]=W[0x7ba+id]=1;
        W[0x8fa+id]=0;
        W[0xf977+i]=i;
        W[0xf98c+i]=unit;
        W[0xf982+i]=i>=5;
        W[0xf996+i]=1;
        W[0xf9aa+i]=i%5;
        put(0x99a+2*id,100);
    }
    W[0xf977+10]=255;
}

static void target_case(int charm) {
    setup();
    int side=caster/5;
    int friends=5*(side^charm);
    int id=W[0xe81+W[0xf98c+caster]];
    W[0x85a+id]=W[0x7ba+id]=cls;
    W[0xf9aa+caster]+=5;                    // back row
    W[0xf982+caster]|=charm?8:0;
    W[0xf92f]=caster;
    int list[5], n=0;
    for (int i=0;i<5;i++) {
        if (living&(1<<i)) list[n++]=friends+i;
        else W[0xf982+friends+i]|=128;      // defeated earlier this encounter
    }
    unsigned char before[10];
    memcpy(before,W+0xf982,10);

    // 03:88EE..8915 chooses the opposite side unless the caster has $08.
    // 03:8AB1 chooses the actual row attack. 03:8C94 reverses the side.
    // 03:8D46 includes the living caster in slot order under normal targeting.
    execute(0x889b,RETURN_PC);
    CHECK(W[0xf939]==caster && W[0xf938]==cls);
    random_input=random_output=-1;
    execute(0x8ab1,RETURN_PC);
    CHECK(W[0xf93a]==0xa1 && W[0xf9c9]==255);
    // 03:8CB2 decrements the count before drawing. With multiple living
    // candidates, even roll 255 cannot select the last one. With just one,
    // rand(0) is zero and that candidate is selected.
    CHECK(random_input==n-1 && random_output==roll*(n-1)/256);
    CHECK(word(0x11c6)==2);
    int chosen=W[0xf9c8];
    CHECK(chosen==list[random_output]);
    if (chosen==caster) { self++; if (n>1) self_group++; }
    if (n>1 && chosen==list[n-1]) last++;
    if (charm) reversed++; else normal++;

    // 03:B741..B751 skips the miss roll for KISS. This is the actual
    // hit-filtering pass with the preceding animation call omitted.
    execute(0xb72b,RETURN_PC);
    CHECK(W[0xf9c8]==chosen && W[0xf9c9]==255);
    // Both casts run the hit dispatch at 03:BD19. KISS at 03:BE1A ORs $04
    // into one slot. A second application has no additional effect.
    for (int repeat=0;repeat<2;repeat++) {
        execute(0xbd19,RETURN_PC);
        for (int i=0;i<10;i++)
            CHECK(W[0xf982+i]==(before[i]|(chosen==i?4:0)));
    }
    doubles++;
    // Spending the last remaining action keeps KISS on the defender.
    W[0xf939]=chosen;
    execute(0xc9bc,0xc9f3);
    CHECK(W[0xf982+chosen]==(before[chosen]|0x44));
    // Fight setup 03:81AF resets all ten battle flags. Nothing is added to
    // character stats and a Kiss never carries into the next encounter.
    execute(0x819f,0x81b6);
    for (int i=0;i<10;i++) CHECK(W[0xf982+i]==0);
    clears++;
}

static void target_sweep(void) {
    for (cls=71;cls<=72;cls++)               // Faerie and Pixie
        for (caster=0;caster<10;caster++)
            for (living=1;living<32;living++)
                for (roll=0;roll<256;roll++) {
                    if (living&(1<<(caster%5))) target_case(0);
                    if (roll==0 || roll==255) target_case(1);
                }
    CHECK(self_group>0 && last==0);
    printf("KISS normal targets %u, reversed targets %u, self %u "
           "(%u with other allies), last of multiple live slots %u.\n",
           normal,reversed,self,self_group,last);
    printf("Two casts without stacking %u, next encounter resets %u.\n",doubles,clears);
}

static void damage_setup(int flags) {
    setup();
    W[0xf939]=0; W[0xf938]=1; W[0xf934]=255;
    W[0xf9c8]=5; W[0xf9c9]=255;
    W[0xf93a]=code;
    W[0xf982]|=(flags&1)?4:0;
    W[0xf982+5]|=(flags&2)?4:0;
    W[0xf926]=W[0xf8b5]=W[0xf8b5+5]=50;
    put(0xf879,80); put(0xf879+10,50);
    put(0xf8a1,60); put(0xf8a1+10,70);
}

static void damage_sweep(void) {
    // Physical, elemental, magic, offensive holy, Quake, Petrify and weapon
    // specials use 03:C237 (base) and 03:C02D (defense). The raw increments
    // precede resistance, special scaling and minimum damage. No promise of
    // eight extra HP of final damage. Test both sides independently.
    // Exercise the whole generic $00..$9F dispatch range, including values
    // not assigned to any class, and all specials that reach that path.
    // Regular heals (03:BDBE), Death (03:BE9E) and half-HP Pumpkin (03:BE7F)
    // bypass that formula. Pure status handlers $A6..$A8 set status flags,
    // rather than computing damage.
    static const unsigned char direct[]={0xa0,0xa2,0xa4,0xa9};
    unsigned standard=0,bypass=0,status=0;
    cls=1; caster=0; living=31;
    for (roll=0;roll<=255;roll+=17) {
        for (code=0;code<=0xb0;code++) {
            if (code>=0xa0 && code<0xaa && code!=0xa3) continue;
            int base=0,defense=0;
            for (int flags=0;flags<4;flags++) {
                damage_setup(flags);
                execute(0xbd19,0xc0b7);     // before multiplying by resistance
                if (!flags) { base=word(0xf949); defense=word(4); }
                CHECK(word(0xf949)==base+((flags&1)?8:0));
                CHECK(word(4)==defense+((flags&2)?8:0));
                standard++;
            }
        }
        for (code=0xa6;code<=0xa8;code++) {
            for (int flags=0;flags<4;flags++) {
                damage_setup(flags);
                int before=W[0xf982+5];
                execute(0xbd19,RETURN_PC);
                CHECK(W[0xf982+5]==(before|(code==0xa7?8:16)));
                CHECK(word(0x99a+200)==100);
                status++;
            }
        }
        for (size_t i=0;i<sizeof direct;i++) {
            code=direct[i];
            int value=0;
            for (int flags=0;flags<4;flags++) {
                damage_setup(flags);
                execute(0xbd19,0xc265);     // before changing HP
                if (!flags) value=word(4);
                CHECK(word(4)==value);
                bypass++;
            }
        }
    }
    printf("Damage formula checks %u, direct HP checks %u, pure status checks %u.\n",
           standard,bypass,status);
}

int __wrap_headless_run(const Options *o) {
    CHECK(o->no_mods && o->no_sram);
    // Let the game initialize its own WRAM call trampoline. No save needed.
    for (int i=0;i<120;i++) run_frame();
    target_sweep();
    damage_sweep();
    return 0;
}
