// Menu preview mixed only at the device output. It never occupies a game
// voice, touches the controller, or becomes part of a save state.
#pragma once
typedef struct {
    int16_t effect[2*12000];
    int cursor,length,pending;
    double fraction;
} MenuAudio;

static void menu_audio_init(MenuAudio *a) {
    // Effect 0B is a brief one-shot close to the median half-second RMS
    // of the audible US effects in request range 01..7F.
    a->cursor=a->length=apu_render_effect(0x0b,a->effect,12000);
    a->pending=0;
    a->fraction=0;
}

static void menu_mix_cue(MenuAudio *a,int effects,int16_t *out,int frames) {
    if(a->pending && a->cursor>=a->length){a->cursor=0;a->pending=0;}
    for(int i=0;i<frames && a->cursor<a->length;i++,a->cursor++) {
        int tail=a->length-a->cursor;
        int gain=effects*(tail<128?tail:128);
        for(int ch=0;ch<2;ch++) {
            int k=2*i+ch;
            int mix=out[k]+a->effect[2*a->cursor+ch]*gain/12800;
            out[k]=(int16_t)pm_bound(mix,-32768,32767);
        }
    }
}

static int menu_audio_block(MenuAudio *a,PauseMenu *m,int16_t *out) {
    a->fraction+=32000.0/60.0988;
    int frames=(int)a->fraction;
    a->fraction-=frames;
    if(guide_opening)apu_opening_audio(out,frames,m->values[0],m->values[1],ui_title_choices!=0);
    else apu_menu_audio(out,frames,m->values[0],m->values[1]);
    // Coalesce a drag or held key into one pending play. Never layer
    // multiple copies. Gain follows the slider even during the cue.
    if(m->preview_fx){a->pending=1;m->preview_fx=0;}
    if(!m->values[1]){a->pending=0;a->cursor=a->length;}
    menu_mix_cue(a,m->values[1],out,frames);
    return frames;
}
