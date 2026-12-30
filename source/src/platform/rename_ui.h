// Card focus and routing for the native name grid. Only intercept actions on
// an editable name or while the entry screen owns input.
#pragma once
#include "game/names.h"
#include "game/name_session.h"

typedef struct {
    int focus, open, blocked, typing;
    uint16_t last;
    NameCard card;
    GuideImage footer,badge;
    char footer_name[16];
    int badge_key;
    int painted;
} RenameUI;

static void rename_drop(RenameUI *u) {
    gd_drop(&u->footer);
    gd_drop(&u->badge);
    u->painted=-1;
}
static void rename_scan(RenameUI *u) {
    int typing=name_screen();
    if (typing!=u->typing) {
        if (typing) SDL_StartTextInput();
        else { SDL_StopTextInput(); name_input_reset(); }
        u->typing=typing;
    }
    if (rename_active()) return; // retain the original card for the footer
    int old=u->card.id;
    if (!names_card(&u->card) || old!=u->card.id) u->focus=0;
}
static SDL_Rect name_rect(const NameCard *c) {
    return (SDL_Rect){ui_margin+c->x-3,c->y-2,6+8*(int)strlen(c->name),13};
}
static SDL_Rect badge_rect(const NameCard *c) {
    // Center the tab on the top bevel, above the name and away from
    // the portrait, unit number, class and HP bar.
    int x=c->header?c->x-6:c->x-1;
    int y=c->y-(c->header?17:22);
    return (SDL_Rect){ui_margin+x,y<0?0:y,76,15};
}
static int over_name(const NameCard *c,int x,int y) {
    SDL_Rect r=name_rect(c);
    SDL_Rect t=badge_rect(c);
    return (x>=r.x && x<r.x+r.w && y>=r.y && y<r.y+r.h) ||
           (x>=t.x && x<t.x+t.w && y>=t.y && y<t.y+t.h);
}
static int footer_hit(int x,int y) {
    x-=ui_margin;
    if (y<191 || y>=209) return 0;
    if (x>=42 && x<122) return 1;
    if (x>=134 && x<214) return 2;
    return 0;
}
static int rename_event(RenameUI *u,const SDL_Event *e,int mouse,int enabled) {
    if (mouse) u->focus=0;
    int modal=rename_active();
    if (e->type==SDL_KEYDOWN && modal) {
        SDL_Keycode k=e->key.keysym.sym;
        if (k==SDLK_F10) { rename_cancel(); return 1; }
        if (k==SDLK_F9) { if (!e->key.repeat) rename_original(); return 1; }
        if (k==SDLK_F5 || k==SDLK_F7) return 1;
    }
    if (u->typing || modal) {
        if (e->type==SDL_TEXTINPUT) {
            if (enabled) name_type(e->text.text);
            return 1;
        }
        if (e->type==SDL_KEYDOWN) {
            SDL_Keycode k=e->key.keysym.sym;
            if (k==SDLK_BACKSPACE || k==SDLK_RETURN || k==SDLK_KP_ENTER) {
                if (enabled && (k==SDLK_BACKSPACE || !e->key.repeat))
                    name_type(k==SDLK_BACKSPACE?"\b":"\n");
                return 1;
            }
            // Letters including P, X and Z are text. Never leak them to
            // pause, quicksave/load or the virtual joypad.
            if (k>=32 && k<=126 && (enabled || modal)) return 1;
        }
        if (modal && enabled && mouse && e->type==SDL_MOUSEBUTTONDOWN &&
            e->button.button==SDL_BUTTON_LEFT) {
            int hit=footer_hit(e->button.x,e->button.y);
            if (hit==1) rename_cancel();
            if (hit==2) rename_original();
            if (hit) return 1;
        }
        return 0;
    }
    if (!enabled || u->card.id<0) return 0;
    if ((mouse && e->type==SDL_MOUSEBUTTONDOWN && e->button.button==SDL_BUTTON_LEFT &&
         over_name(&u->card,e->button.x,e->button.y)) ||
        (e->type==SDL_KEYDOWN && !e->key.repeat && e->key.keysym.sym==SDLK_F9)) {
        u->open=1;
        return 1;
    }
    return 0;
}
static uint16_t rename_pad(RenameUI *u,uint16_t j,int enabled) {
    uint16_t fresh=j & ~u->last;
    u->last=j;
    // No held confirm/cancel may cross the boundary in either direction.
    if (u->blocked) { if (!j) u->blocked=0; return 0; }
    if (!enabled) { u->focus=0; return j; }
    if (u->typing) {
        // The west face button (Xbox X, PS Square, Switch Y) only erases.
        // Queue behind unfinished typing and never cancel on an empty name.
        if (fresh & 0x4000) name_type("\b");
        j &= ~0x4000;
    }
    if (rename_active()) {
        if (fresh & 0x2000) rename_cancel();
        if (fresh & 0x0040) rename_original();
        return j;
    }
    const NameCard *c=&u->card;
    if (c->id<0) return j;
    if (u->focus) {
        if (fresh & 0x80) u->open=1;
        else if (fresh & (0x8000|0x0f00|0x40)) {
            u->focus=0;
            u->blocked=1;
        }
        return 0;
    }
    // Up from the top member, or the top face button from any member.
    // On the compact page the header already has native focus. Leave
    // the rest of the header and the west face button for page changes.
    if ((fresh & 0x40) || (c->up && (fresh & 0x800))) {
        u->focus=1;
        return 0;
    }
    if (c->on_header && (fresh & 0x80)) { u->open=1; return 0; }
    if (c->on_header && (fresh & 0x4000)) { u->blocked=1; return 0x80; }
    return j;
}
static void rename_footer(RenameUI *u,SDL_Renderer *r,int hit,int type) {
    int key=hit+3*(type+1);
    int status=gd_size(&u->footer,r,384,88);
    if (!status) return;
    if (status==2 || u->painted!=key || strcmp(u->footer_name,u->card.name)) {
        static GuideCanvas panel;
        memset(&panel,0,sizeof panel);
        gd_prepare();
        gd_box(&panel,0,0,384,88,6,0xff060821u);
        gd_box(&panel,2,2,380,84,5,0xffffd46au);
        gd_box(&panel,4,4,376,80,4,0xff101d60u);
        char title[40];
        snprintf(title,sizeof title,"RENAME   %s",u->card.name);
        gd_text(&panel,192,23,title,17,308,1,0xfffff5a8u,1);
        gd_gem(&panel,23,22,5); gd_gem(&panel,360,22,5);
        gd_rule(&panel,192,39,163);
        GuidePad layout=guide_layout((SDL_GameControllerType)(type<0?0:type));
        char chord[32];
        snprintf(chord,sizeof chord,layout.pro?"%s + %s":"%s+%s",layout.lt,layout.back);
        const char *buttons[]={DK_LABEL(DK_CANCEL),DK_LABEL(DK_NAME)};
        const char *actions[]={"CANCEL","ORIGINAL"};
        for(int i=0;i<2;i++) {
            int l=21+184*i,on=hit==1+i;
            gd_box(&panel,l,47,158,30,3,on?0xffffed98u:0xff98add3u);
            gd_box(&panel,l+1,48,156,28,3,on?0xff325093u:0xff1d3069u);
            if(i==0 && type>=0) {
                gd_box(&panel,l+5,52,78,20,2,0xff0c1743u);
                gd_text(&panel,l+44,62,chord,gd_cap_size(chord,11,74),74,1,0xffffdf84u,0);
                gd_text(&panel,l+120,62,"CANCEL",13,67,1,0xffffffffu,1);
                continue;
            }
            if(i==1 && type>=0) gd_face(&panel,&layout,l+25,61,3,10,0);
            else {
                int cap=DESKTOP_MAC?54:43;
                gd_box(&panel,l+5,52,cap,20,2,0xff0c1743u);
                gd_text(&panel,l+5+cap/2,62,buttons[i],DESKTOP_MAC?10:11,cap-4,1,0xffffdf84u,0);
            }
            gd_text(&panel,l+101+(DESKTOP_MAC && type<0?6:0),62,actions[i],13,DESKTOP_MAC && type<0?91:98,1,0xffffffffu,1);
        }
        if (!gd_upload(&u->footer,&panel,384,88)) return;
        u->painted=key;
        snprintf(u->footer_name,sizeof u->footer_name,"%s",u->card.name);
    }
    gd_blit(&u->footer,r,ui_margin+32,169,384,88);
}
// Lock and pencil remain distinct even on a monochrome display.
static void name_icon(GuideCanvas *p,int x,int y,int locked) {
    const GuideColor edge=0xff080b21u,white=0xfffff8d8u;
    if (locked) {
        gd_box(p,x+3,y,12,13,3,edge);
        gd_box(p,x+4,y+1,10,11,3,0xffd4e3ffu);
        gd_box(p,x+6,y+3,6,9,2,0xff2b395eu);
        gd_box(p,x,y+7,18,13,2,edge);
        gd_box(p,x+1,y+8,16,11,1,0xff97b4d5u);
        gd_rect(p,x+2,y+8,14,2,0xffeaf6ffu);
        gd_disk(p,x+9,y+13,2,edge);
        gd_rect(p,x+8,y+13,3,4,edge);
    } else {
        for(int i=0;i<14;i++) gd_disk(p,x+3+i,y+15-i,4,edge);
        for(int i=0;i<14;i++) {
            GuideColor col=i<3?0xfff9dda0u:i<10?0xffffbf30u:i<12?0xffdde6f3u:0xffff8155u;
            gd_disk(p,x+3+i,y+15-i,3,col);
        }
        for(int i=0;i<10;i++) gd_dot(p,x+3+i,y+12-i,white);
        gd_rect(p,x,y+16,3,3,edge);
        gd_rect(p,x+9,y+17,11,2,0xffffc443u);
    }
}
static void name_badge(RenameUI *u,SDL_Renderer *r,const NameCard *card,int focus,int pad,int type) {
    int locked=card->id<0;
    int key=locked?0:1+focus+(pad?2+2*type:0);
    int status=gd_size(&u->badge,r,152,30);
    if (!status) return;
    if (status==2 || key!=u->badge_key) {
        static GuideCanvas b;
        b.count=0;
        memset(b.px,0,30*sizeof b.px[0]);
        gd_prepare();
        GuideColor rim=locked?0xffaec4dbu:0xffedab37u;
        GuideColor light=locked?0xffe2edffu:0xffffed98u;
        gd_box(&b,0,0,152,30,5,0xff090a20u);
        gd_box(&b,2,2,148,26,4,rim);
        gd_rect(&b,7,2,138,2,light);
        gd_box(&b,4,4,144,22,3,locked?0xff293858u:focus?0xff3451a0u:0xff111b50u);
        name_icon(&b,10,6,locked);
        int mac_key=DESKTOP_MAC && !locked && !pad;
        gd_text(&b,locked?88:mac_key?63:75,15,locked?gd_locked_name:"RENAME",locked?11:mac_key?12:13,locked?110:mac_key?66:76,1,light,1);
        if (!locked) {
            if (pad) {
                GuidePad layout=guide_layout((SDL_GameControllerType)type);
                gd_face(&b,&layout,131,14,focus?(pad_south_confirm(type)?0:1):3,10,0);
            } else {
                int cap=mac_key?46:26;
                gd_box(&b,144-cap,6,cap,18,2,0xff748bbbu);
                gd_box(&b,145-cap,7,cap-2,16,2,0xff192449u);
                gd_text(&b,144-cap/2,15,DK_LABEL(DK_NAME),mac_key?9:11,cap-4,1,0xffffffffu,0);
            }
        }
        if (!gd_upload(&u->badge,&b,152,30)) return;
        u->badge_key=key;
    }
    SDL_Rect dst=badge_rect(card);
    gd_blit(&u->badge,r,dst.x,dst.y,152,30);
}
static void rename_draw(RenameUI *u,SDL_Renderer *r,const MenuPointer *p,int type) {
    if (rename_active()) {
        rename_footer(u,r,p->pad?0:footer_hit(p->x,p->y),type);
        return;
    }
    NameCard c;
    if (!names_inspect(&c)) return;
    int focus=c.id>=0 && ((u->focus && c.id==u->card.id) || c.on_header ||
                          (!p->pad && over_name(&c,p->x,p->y)));
    name_badge(u,r,&c,focus,type>=0,type);
    if (c.id<0) return;
    SDL_Rect line=name_rect(&c);
    Uint8 red,green,blue,alpha;
    SDL_GetRenderDrawColor(r,&red,&green,&blue,&alpha);
    SDL_SetRenderDrawColor(r,255,focus?228:185,focus?118:55,255);
    if (focus) SDL_RenderDrawRect(r,&line);
    else SDL_RenderDrawLine(r,line.x+3,line.y+line.h-1,line.x+line.w-4,line.y+line.h-1);
    SDL_SetRenderDrawColor(r,red,green,blue,alpha);
}
