// Read the actual extension after the native PPU has completed a row.
// Recheck each spell with the ordinary full tile renderer and color math.
// A local fireball fixture also exercises opposing travel in synthetic
// translated columns without changing the game's code or writing a save.
#include <assert.h>
#include "video/ppu.c"
#include "game/names.h"
#include "platform/platform.h"
#include "platform/savestate.h"
void run_frame(void);
void __real_ppu_render_line(int line);

enum { ICE, FIRE, BOLT, TORNADO, WORLD, EDITOR, SCENES };
static int scene, steps[SCENES], active[SCENES];
static unsigned pixels[SCENES], blends[SCENES], crossings, camera, shifts;
static uint32_t actual[224][256], flat[224][256], prior[224][256];
static int translated;
static uint32_t center[224][256];
static uint16_t as15(uint32_t p) {
    return ((p>>19)&31)|((p>>6)&992)|((p<<7)&31744);
}

static void reference(int line) {
    int y=line-1;
    DeskSpellRow *row=&desk_spell[y];
    assert(row->count>=0 && row->count<=128 && row->start>=0 && row->start+row->count<=256);
    if(scene==BOLT || scene==TORNADO)assert(!row->count);
    if(!row->count)return;
    render_bg(1,4,line,256);
    for(int x=row->start;x<row->start+row->count;++x) {
        int sx=x<128?256+x:x-256;
        assert(!win[1][sx<0?0:255]);
        assert(sx+(int16_t)bghofs[1]>=0 && sx+(int16_t)bghofs[1]<256);
        if(scene==ICE && sx<0 && wh[3]<255)assert(sx+wh[3]>=160);
        assert(row->ink[x-row->start]==(lopq[1][x]?lcol[1][x]:0));
        pixels[scene]++;
    }
}

static void verify_composite(void) {
    memcpy(actual,wide_pixels,sizeof actual);
    DeskSpellRow saved[224];
    memcpy(saved,desk_spell,sizeof saved);
    memset(desk_spell,0,sizeof desk_spell);
    desk_finish();
    memcpy(flat,wide_pixels,sizeof flat);
    memcpy(desk_spell,saved,sizeof saved);
    unsigned changes=0;
    for(int y=0;y<224;y++)for(int x=0;x<256;x++){
        DeskSpellRow *row=&desk_spell[y];
        int k=x-row->start;
        if(k<0 || k>=row->count || !row->ink[k]) {
            assert(actual[y][x]==flat[y][x]);
            continue;
        }
        // Compose a single additive BG2 pixel over the re-rendered desk,
        // using the same generic compositor that handles the center.
        lcol[0][x]=as15(flat[y][x]);lcol[1][x]=row->ink[k];
        lopq[0][x]=lopq[1][x]=1;
        lpri[0][x]=lpri[1][x]=0;
        win[1][x]=0;
        assert(actual[y][x]==compose_pixel(pr_mode1h,10,x,3));
        if(actual[y][x]!=flat[y][x]) changes++;
    }
    memcpy(wide_pixels,actual,sizeof actual);
    if(changes)active[scene]++;
    blends[scene]+=changes;
    steps[scene]++;
}

void __wrap_ppu_render_line(int line) {
    __real_ppu_render_line(line);
    if (g_ppu_skip_render || line<1 || line>224 || desk_rows!=line) return;
    assert(scene< WORLD && combat_layout());
    reference(line);
    if(scene==FIRE && tm==6 && bgsc[1]==0x49 && (int16_t)bghofs[1]==23) {
        // Replay this row with the projectile crossing the right boundary.
        DeskSpellRow original=desk_spell[line-1];
        uint16_t saved=bghofs[1];
        bghofs[1]=(uint16_t)-235;
        desk_spell_line(line);reference(line);
        for(int k=0;k<desk_spell[line-1].count;k++)translated+=desk_spell[line-1].ink[k]!=0;
        bghofs[1]=saved;desk_spell[line-1]=original;
    }
    if(line==224)verify_composite();
}

static void play(const char *path,int n) {
    assert(state_load(path));
    names_start(NULL);ui_map_reset();ui_pointer_cancel();ui_begin_targets(NULL);
    wide_capture=1;ui_change_margin(71);
    int16_t pcm[4096];
    int scroll=0;
    for(int i=1;i<=n;i++) {
        g_joy[0]=scene==EDITOR?0x100:0;
        g_ppu_skip_render=0;
        ui_begin_tick(0,1);
        if(scene==WORLD) ui_mouse_move(i%45<22?4:244,128);
        run_frame();ui_end_frame();
        while(apu_take_samples(pcm,2048)){}
        if(scene==WORLD || scene==EDITOR) {
            assert(scene==WORLD?ui_world_active:ui_editor_active);
            int next=scene==EDITOR?bghofs[0]:(int16_t)ram16(0x80);
            if(i>1) {
                int d=next-scroll;
                if(scene==WORLD && d) camera++;
                if(scene==EDITOR && d) shifts++;
                // The outermost wood grain / wall never moves with
                // camera offsets or the editor's rotating panel buffer.
                for(int y=0;y<224;y++){
                    assert(!memcmp(&prior[y][82],&wide_pixels[y][82],92*sizeof(uint32_t)));
                }
                if(scene==EDITOR && d>0 && d<=8) {
                    // At panel height, crossing the center seam must
                    // preserve contiguous sections of the same panel.
                    for(int y=36;y<76;y++)for(int x=0;x<d;x++){
                        if(scroll+x<12 || scroll+x>=76)continue;
                        assert(wide_pixels[y][256-d+x]==center[y][x]);
                        crossings++;
                    }
                }
            }
            scroll=next;
            steps[scene]++;
            memcpy(prior,wide_pixels,sizeof prior);
            memcpy(center,g_framebuf,sizeof center);
        }
    }
}

int __wrap_headless_run(const Options *o) {
    setbuf(stdout,NULL);
    const int counts[]={375,60,75,24,104,106};
    char *files[]={getenv("ICE"),getenv("FIRE"),getenv("BOLT"),getenv("TORNADO"),getenv("WORLD"),getenv("EDITOR")};
    assert(o->no_sram && o->no_mods);
    for(scene=0;scene<SCENES;scene++) {
        assert(files[scene]);
        play(files[scene],counts[scene]);
        assert(steps[scene]==counts[scene]);
        if(scene<WORLD)printf("PASS %d frames of %s, %u reference samples, %u matching added color pixels on %d frames.\n",
            steps[scene],(const char*[]){"IceCloud","Fireball","Bolt","Tornado"}[scene],pixels[scene],blends[scene],active[scene]);
    }
    assert(active[ICE] && active[FIRE] && translated && !active[BOLT] && !active[TORNADO]);
    assert(camera && shifts && crossings);
    printf("PASS %d world and %d editor frames with stationary outer scenery, %u panel pixels across the original seam.\n",steps[WORLD],steps[EDITOR],crossings);
    printf("PASS %d translated right edge samples with nonzero color, %u world scroll changes and %u animated editor steps.\n",translated,camera,shifts);
    return 0;
}
