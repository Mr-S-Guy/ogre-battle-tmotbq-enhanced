// Reuse the existing Army route as an isolated exercise. Progress and
// audio checks for the main campaign are handled separately in hd39_full.
// First record a control with original names. Then run exactly those
// clicks with duplicate names, symbols, long names and mixed lengths.
#define __wrap_headless_run original_cards
#include "hd37_names.c"
#undef __wrap_headless_run
static unsigned checkpoints[]={
    570,1500,2260,2680,3130,3620,4240,4780,5240,5720,6440
};
enum { N=sizeof checkpoints/sizeof checkpoints[0] };
static uint8_t control[N][0x10000];
static char expected[100][9];
static int stock_count(void) {
    for (int i=0;i<100;i++)if(ram8(RAM_STOCK+i)==0xff)return i;
    abort();
}
static int diff(const uint8_t *a,const uint8_t *b,int addr,int width) {
    int n=0;
    for(int k=0;k<width;k++)n+=a[addr+k]!=b[addr+k];
    return n;
}
static void check_label(int i,int pass,int point) {
    uint8_t x;
    char *s=expected[i];
    int gone=ram8(0x7ba+i)==0;
    if(gone || !s[0]) assert(!names_try(i*NICK_STRIDE,&x));
    else for(size_t j=0;j<=strlen(s);j++) {
        if(!names_try(i*NICK_STRIDE+j,&x)||x!=(uint8_t)s[j]) {
            fprintf(stderr,"Lost character %d, step %d, path %d, class %d\n",i,point,pass,ram8(0x7ba+i));
            abort();
        }
    }
}
int __wrap_headless_run(const Options *o){
    assert(o->no_sram && o->no_mods && o->load_state && o->nclicks==113);
    const char glyphs[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ/-=!?&+%,.:";
    unsigned named=0,positions=0,aliases=0;
    setbuf(stdout,NULL);
    for(int pass=0;pass<=32;pass++) {
        assert(state_load(o->load_state));
        ui_map_reset();ui_pointer_cancel();ui_begin_targets(NULL);
        g_hd_text=pass%2;
        wide_capture=1;ui_change_margin(0);
        int original_stock=stock_count();
        memset(expected,0,sizeof expected);
        for(int id=1;pass && id<100;id++)if(names_allowed(id)) {
            int n=pass<=8?pass:1+(id+pass)%8;
            char *s=expected[id];
            for(int k=0;k<n;k++)s[k]=glyphs[(id*19+k*23+pass*13)%47];
            if(pass>8 && pass%5==0)strcpy(s,"SAME");
            if(pass>8 && pass%5==2 && n>=3)s[1]=' ';
            if(pass>8 && pass%5==3)strcpy(s,"WWWWWWWW");
            if(pass>8 && pass%5==4)strcpy(s,"Q O-?+%.");
            assert(names_set(id,s));
            uint8_t b;
            if(!names_try(id*NICK_STRIDE,&b)) {strcpy(s,"Q");assert(names_set(id,s));}
            named++;
        }
        unsigned point=0;
        for(int f=0;point<N;f++){
            for(int k=0;k<o->nclicks;k++)if(o->clicks[k].f==f) {
                ui_mouse_move(o->clicks[k].x,o->clicks[k].y);
                int b=o->clicks[k].r;
                if(b==3 || b==4)ui_mouse_wheel(b==3?1:-1);
                else if(b!=2)ui_mouse_click(o->clicks[k].x,o->clicks[k].y,b?UI_CLICK_RIGHT:UI_CLICK_LEFT);
            }
            g_ppu_skip_render=(f+1!=checkpoints[point] && f%80);
            ticks(1);
            if(f+1!=checkpoints[point])continue;
            if(!pass){
                memcpy(control[point],g_wram,sizeof control[point]);
                if(point==5)assert(stock_count()==original_stock+1);
                if(point==6)assert(stock_count()==original_stock);
                if(point==7)assert(diff(control[6],control[7],0xe83,33)>0);
                if(point==8)assert(diff(control[7],control[8],0x85a,100)==1);
                if(point==9)assert(diff(control[8],control[9],0x8fa,100)==2);
                if(point==10)assert(diff(control[9],control[10],0x7ba,100)==1);
            } else {
                // Army, members, formations, Stock, Goth, inventory, and
                // late stat arrays. Ignore temporary text and timing bytes.
                const uint8_t *a=control[point];
                if(diff(a,g_wram,0x7ba,0xf98-0x7ba) || diff(a,g_wram,0x1578,130) ||
                   diff(a,g_wram,0xf24c,0xf620-0xf24c)) {
                    fprintf(stderr,"Gameplay changed on alias path %d, event %d.\n",pass,point);
                    abort();
                }
                for(int i=0;i<100;i++) {
                    check_label(i,pass,point);
                    aliases+=!!expected[i][0] && ram8(0x7ba+i);
                }
                positions++;
            }
            point++;
        }
        if(getenv("TRACE"))fprintf(stderr,"Army path %d complete.\n",pass);
    }
    printf("PASS 32 renamed armies against original control. %u names, %u event comparisons and %u live nickname checks. Stock, re-add, formation, class change, leader swap and deletion.\n",named,positions,aliases);
    return 0;
}
