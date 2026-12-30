// Native shop checks. Build a Dragon's Haven checkpoint by mouse using
// tools/army_route.py, then vary only the starting funds and inventory.
// Keep every stack. Buying the same item appends another stack here.
#define __wrap_headless_run older_route
#include "hd38_campaign.c"
#undef __wrap_headless_run
typedef struct { int frame,x,y,button,key; } Event;
static unsigned purchases,limited,full,poor,large,max_stack,restored;
static int batch;
static unsigned balance(void) { return ram16(0x1578)+65536*ram8(0x157a); }
static void perform(int n,int held,int cash,int buy,int pad) {
    unsigned initial=completed();
    for(int i=0;i<63;i++) {
        g_wram[0x157e +2*i]=i<n?i+1:0;
        g_wram[0x157f +2*i]=i<n?1:0;
    }
    if(held) {
        g_wram[0x157e +2*(n-1)]=166;g_wram[0x157f+2*(n-1)]=held;
    }
    for(int j=0;j<3;j++)g_wram[0x1578+j]=cash>>(8*j);
    uint8_t want[126];memcpy(want,g_wram+0x157e,sizeof want);
    int slots=n==63,insufficient=cash<700;
    int max_amount=cash/700>99?99:cash/700;
    int expected=(slots||insufficient)?0:buy<max_amount?buy:max_amount;
    if(expected) {want[2*n]=166;want[2*n+1]=expected;}
    // Commands and digit controls use the same pacing as the existing
    // shop tests. Stop at the warning if no purchase can be offered.
    const int R=0x100,D=0x400,extra=30*(buy-1);
    const Event events[]={{30,128,112,2},{50,128,112,0,CONFIRM},{130,118,121,2},{150,118,121,0,CONFIRM},
        {250,119,118,2,R},{350,135,118,2,R},{430,135,118,2},{450,135,118,0,CONFIRM},
        {660,128,56,2,D},{680,128,56,2},{700,128,56,0,CONFIRM},
        {830+extra,66,176,2},{850+extra,66,176,0,CONFIRM},{980+extra,64,190,2},{1000+extra,64,190,0,CONFIRM},
        {1180+extra,128,100,2},{1200+extra,128,100,0,CONFIRM}};
    int max_qty=-1,final_qty=-1;
    int message=0;
    int last=slots?700:insufficient?850:1350+extra;
    for(int i=0;i<=last;i++){
        int joy=0;
        for(int j=0;j<sizeof events/sizeof *events;j++){
            const Event *e=&events[j];
            if(pad && (e->frame==i || e->frame==i+1))joy|=e->key;
            if(!pad && e->frame==i)click(e->x,e->y,e->button);
        }
        for(int j=0;j<buy-1;j++){
            int t=800+30*j;
            if(pad && (i==t-1||i==t))joy|=D;
            if(!pad && i==t){ui_mouse_move(128,100);ui_mouse_wheel(1);}
        }
        tick(joy,!(i%90));
        if(page==GUIDE_MESSAGE && i>500)message=1;
        if(page==GUIDE_AMOUNT) {
            if(max_qty<0)max_qty=ram8(RAM_NUMBER_MAX);
            if(i==840+extra)final_qty=ram8(RAM_NUMBER_VALUE);
        }
    }
    int valid=expected ? (max_qty==max_amount && final_qty==expected) : message;
    if(!valid || balance()!=cash-700*expected || memcmp(want,g_wram+0x157e,sizeof want) ||
            ram8(0x15fc)!=29 || completed()!=initial || cpu.stp) {
        fprintf(stderr,"FAIL shop row %d pad %d held %d funds %d buy %d allowed %d shown %d expected %d balance %u message %d page %d\n",
                n,pad,held,cash,buy,max_qty,final_qty,expected,balance(),message,page);
        abort();
    }
    // The final slot ends immediately before the stage ID. Compare all
    // 126 bytes after an actual manual-state roundtrip, including duplicates.
    assert(history_save());
    memset(g_wram+0x157e,0,sizeof want);g_wram[0x1578]^=1;
    assert(history_load(0));
    assert(!memcmp(want,g_wram+0x157e,sizeof want) && balance()==cash-700*expected);
    assert(ram8(0x15fc)==29 && completed()==initial);
    restored++;
    purchases+=expected>0;full+=slots;poor+=!slots && insufficient;
    limited+=expected>0 && expected<buy;
    max_stack+=expected==99;
    large+=n==62 && expected>0;
}
static void compare(const char *src,int n,int held,int cash,int buy) {
    unsigned char control[132];
    for(int pad=0;pad<=1;pad++) {
        restore(src);
        perform(n,held,cash,buy,pad);
        if(!pad)memcpy(control,g_wram+0x1578,sizeof control);
        else assert(!memcmp(control,g_wram+0x1578,sizeof control));
    }
    if(getenv("FUZZ_TRACE"))fprintf(stderr,"pair %d slot count %d held %d cash %d buy %d\n",++batch,n,held,cash,buy);
}
int __wrap_headless_run(const Options *o) {
    assert(o->no_sram && o->no_mods);
    setbuf(stdout,NULL);
    static const int cash[]={0,1,699,700,701,1399,1400,2099,2100,65535,65536,69299,69300,69301,300000,9999999};
    for(int k=0;k<sizeof cash/sizeof *cash;k++)
        compare(o->load_state,62,99,cash[k],k>=11?100:3);
    for(int slots=0;slots<=63;slots++)
        compare(o->load_state,slots,slots?(int[]){0,1,98,99}[slots%4]:0,300000,1+slots%4);
    compare(o->load_state,63,0,300000,1);
    compare(o->load_state,63,1,300000,3);
    compare(o->load_state,62,0,300000,99);
    assert(purchases+poor+full==restored && full && poor && max_stack && limited && large);
    printf("PASS %u native purchases and refusals with %u temporary restores. Starting slots 0..63 and funds 0..9999999. %u purchases, %u full, %u insufficient funds, %u limited quantities, %u stacks of 99, %u uses of slot 63.\n",
        purchases+poor+full,restored,purchases,full,poor,limited,max_stack,large);
    return 0;
}
