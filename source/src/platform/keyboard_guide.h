// The controller diagram and the desktop guide share the active menu and
// its actions. Convert physical inputs, then handle direct mouse paths and
// the naming editor where keyboard letters are text, not joypad buttons.
#pragma once
typedef struct { const char *action,*key,*mouse; int dim; } KeyRow;
typedef struct { KeyRow rows[10]; int n; } KeyRows;

static void gk_add(KeyRows *r,const char *action,const char *key,const char *mouse) {
    if (r->n<(int)(sizeof r->rows/sizeof *r->rows))
        r->rows[r->n++]=(KeyRow){action,key,mouse,0};
}
static void gk_controls(KeyRows *r,int context,const GuideActions *actions) {
    GuidePage page=context&GUIDE_PAGE_MASK;
    if (page==GUIDE_NEW_NAME || page==GUIDE_RENAME) {
        int empty=!!(context&GUIDE_EMPTY);
        gk_add(r,"MOVE FAIRY","ARROWS","POINT");
        gk_add(r,"ENTER LETTER","TYPE","LEFT");
        gk_add(r,"INSERT SPACE","TAP SPACE","SPACE KEY");
        gk_add(r,"ERASE",DK_ERASE,page==GUIDE_RENAME && empty?NULL:"RIGHT");
        r->rows[r->n-1].dim=empty;
        gk_add(r,"FINISH",DK_START,"END");
        r->rows[r->n-1].dim=empty;
        if(page==GUIDE_RENAME) {
            gk_add(r,"CANCEL",DK_LABEL(DK_CANCEL),empty && !DESKTOP_MAC?"CANCEL / RMB":"CANCEL");
            gk_add(r,"ORIGINAL",DK_LABEL(DK_NAME),"ORIGINAL");
        }
        return;
    }
    if (page==GUIDE_FOCUS) {
        gk_add(r,"RENAME",DK_FOCUS,"NAME");
        gk_add(r,"BACK","Z / R / ARROWS","MOVE");
        return;
    }
    if (page==GUIDE_TITLE_BOTH || page==GUIDE_TITLE_NEW) {
        if(page==GUIDE_TITLE_BOTH) {
            gk_add(r,"CHANGE","LEFT / RIGHT","POINT");
            gk_add(r,"CHANGE",DK_SELECT,NULL);
        }
        gk_add(r,"CONFIRM",DK_CONFIRM,"LEFT");

        return;
    }
    if(page==GUIDE_SPLASH) gk_add(r,"SKIP",NULL,"CLICK");
    for(int i=0;i<actions->count;i++) {
        const GuideRow *a=actions->row+i;
        const char *cmd=a->label,*k=NULL,*m=NULL;
        switch(a->button) {
        case SDL_CONTROLLER_BUTTON_A:
            k="X"; m="LEFT";
            if(page==GUIDE_OPEN_BAR) m="RIGHT";
            if(page==GUIDE_SKIP) m="CLICK";
            if(page==GUIDE_HEADER) m=!strcmp(cmd,"RENAME")?"NAME":"HEADER";
            if(page==GUIDE_AMOUNT) m="CLICK DIGIT";
            break;
        case SDL_CONTROLLER_BUTTON_B: k="Z"; m=page==GUIDE_MUSIC?"LEFT":"RIGHT"; break;
        case SDL_CONTROLLER_BUTTON_X: k="F"; m="HEADER EDGE"; break;
        case SDL_CONTROLLER_BUTTON_Y:
            if (!strcmp(cmd,"FOCUS NAME")) {
                gk_add(r,"RENAME",DK_LABEL(DK_NAME),"NAME");
                k="R";
            } else { k="R"; m="RIGHT"; }
            break;
        case SDL_CONTROLLER_BUTTON_START: k=DK_START; break;
        case SDL_CONTROLLER_BUTTON_BACK:
            k=DK_SELECT;
            if (page==GUIDE_DECK || page==GUIDE_PLAN || (context&GUIDE_HELP)) m="MIDDLE";
            break;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: k="Q"; break;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
            k="E"; if(context&GUIDE_OVERVIEW)m="LEFT"; break;
        case SDL_CONTROLLER_BUTTON_LEFTSTICK:
            k="ARROWS"; m="POINT";
            if (context&GUIDE_OVERVIEW) { k="WASD / ARROWS"; m=NULL; }
            if (page==GUIDE_DETAIL) { k="LEFT / RIGHT"; m=NULL; }
            if (page==GUIDE_NAME_OK) k="LEFT / RIGHT";
            break;
        case GD_PAN:
            gk_add(r,"PAN CAMERA","WASD","MAP EDGE");
            cmd="ALT PAN"; k="F + ARROWS"; break;
        case GD_STICK_PAN: continue; // Map-specific keyboard rows follow below.
        case GD_LR:
            k="LEFT / RIGHT"; m="POINT";
            if(page==GUIDE_OPTION || page==GUIDE_MAP_OPTION) m="CLICK VALUE";
            if(!strcmp(cmd,"PAGE")) m=NULL;
            break;
        case GD_UD: k="UP / DOWN"; m=page==GUIDE_MUSIC?"WHEEL":"POINT"; break;
        case GD_UP: k="UP"; m="WHEEL DOWN"; break;
        case GD_DOWN: k="DOWN"; m="WHEEL UP"; break;
        default: continue; // Speed lives in the desktop shortcuts column.
        }
        gk_add(r,cmd,k,m);
        r->rows[r->n-1].dim=a->dim;
    }
    if (!(context&GUIDE_OVERVIEW) && (page==GUIDE_TARGET || page==GUIDE_AIM_UNIT)) gk_add(r,"PAN CAMERA","WASD","MAP EDGE");
    if (page==GUIDE_WORLD && !(context&GUIDE_UNFOLDED)) gk_add(r,"PAN MAP","A / D","MAP EDGE");
    if ((context&GUIDE_FIXED) || page==GUIDE_ENEMY) {
        gk_add(r,gd_locked_name,NULL,NULL);
        r->rows[r->n-1].dim=1;
    }
    if(page==GUIDE_PICKER) gk_add(r,"SCROLL",NULL,"WHEEL");
}

static void gk_shortcuts(KeyRows *r,int context) {
    GuidePage page=context&GUIDE_PAGE_MASK;
    int rename=page==GUIDE_RENAME,typing=rename || page==GUIDE_NEW_NAME;
    int paused=context&GUIDE_PAUSED;
    if (!rename && (!typing || paused)) gk_add(r,paused?"RESUME":"FULL PAUSE","P",NULL);
    if (!typing) gk_add(r,"SPEED","1-4",NULL);
    gk_add(r,"PAUSE MENU","ESC",NULL);
    if (!rename) {
        gk_add(r,"SAVE STATE",typing && !DESKTOP_MAC?"F5":DK_LABEL(DK_SAVE),NULL);
        gk_add(r,"LOAD STATE",typing && !DESKTOP_MAC?"F7":DK_LABEL(DK_LOAD),NULL);
    }
    gk_add(r,"MOUSE LOCK",DK_LABEL(DK_LOCK),NULL);
    gk_add(r,"WIDESCREEN",DK_LABEL(DK_WIDE),NULL);
    gk_add(r,"FULLSCREEN",DK_LABEL(DK_FULL),NULL);
    gk_add(r,"SCREENSHOT",DK_LABEL(DK_SHOT),NULL);

}

static void gk_mouse_icon(GuideCanvas *c,int x,int y,int left,int wheel) {
    int l=x-6;
    gd_box(c,l,y-8,13,17,4,GD_METAL);
    gd_box(c,l+1,y-7,11,15,3,GD_RGB(0x192355));
    gd_rect(c,l+1,y,11,1,GD_METAL);
    gd_rect(c,l+6,y-6,1,6,GD_METAL);
    if(wheel) gd_rect(c,l+5,y-6,3,5,GD_GOLD);
    else gd_box(c,l+(left?2:7),y-6,4,6,1,GD_GOLD);
}

// A lit half of a mouse accompanies the written button name. Keyboard-only
// actions get a dash in the mouse column rather than a guessed equivalent.
static void gk_mouse(GuideCanvas *c,int x,int y,const char *text,GuideColor color) {
    if (!text) { gd_rect(c,x-4,y,9,1,GD_METAL); return; }
    if(DESKTOP_MAC) {
        if(!strcmp(text,"RIGHT"))text="CTRL+CLICK";
        else if(!strcmp(text,"LEFT"))text="CLICK";
        else if(!strcmp(text,"WHEEL"))text="SCROLL";
        else if(!strcmp(text,"WHEEL DOWN"))text="SCROLL DOWN";
        else if(!strcmp(text,"WHEEL UP"))text="SCROLL UP";
    }
    int left=!strcmp(text,"LEFT"),right=!strcmp(text,"RIGHT");
    int wheel=!strcmp(text,"MIDDLE") || !strncmp(text,"WHEEL",5);
    int icon=left || right || wheel;
    if(icon) gk_mouse_icon(c,x-39,y,left,wheel);
    int width=icon?76:94;
    // Both wheel directions share a size, even though "down" is longer.
    int cap=gd_cap_size(!strncmp(text,"WHEEL ",6)?"WHEEL DOWN":text,10,width);
    gd_text(c,x+(icon?8:0),y,text,cap,width,1,color,1);
}
static void gd_keyboard_layout(GuideCanvas *c,int context) {
    GuidePad keyboard={.title=DESKTOP_MAC?"MAC KEYBOARD":"KEYBOARD + MOUSE",.lt="SPACE"};
    GuideActions actions=gd_actions(SDL_CONTROLLER_TYPE_XBOXONE,context);
    KeyRows r={0},s={0};
    gk_controls(&r,context,&actions);
    gk_shortcuts(&s,context);
    gd_prepare();
    gd_frame(c,&keyboard,actions.heading);
    gd_rect(c,DESKTOP_MAC?303:310,47,1,GD_H-65,GD_RGB(0x101640));
    gd_rect(c,DESKTOP_MAC?304:311,47,1,GD_H-65,GD_RGB(0x5963a5));
    gd_text(c,17,52,"ACTION",10,98,0,GD_LIGHT,1);
    gd_text(c,161,52,"KEYBOARD",10,88,1,GD_LIGHT,1);
    gd_text(c,255,52,DESKTOP_MAC?"POINTER":"MOUSE",10,88,1,GD_LIGHT,1);
    gd_text(c,395,52,"SHORTCUTS",10,140,1,GD_LIGHT,1);
    int pitch=r.n>7?17:r.n==7?20:r.n>=6?23:26;
    if(!r.n) {
        int p=context&GUIDE_PAGE_MASK;
        const char *idle=p==GUIDE_COMBAT?"AUTO COMBAT":p==GUIDE_CAMERA?"MOVING CAMERA":"NO MENU INPUT";
        gd_text(c,159,127,idle,12,244,1,GD_METAL,1);
    }
    for (int i=0;i<r.n;i++) {
        int cy=133+(2*i-r.n+1)*pitch/2;
        const KeyRow *a=r.rows+i;
        int dim=a->dim || (context&GUIDE_PAUSED);
        GuideColor color=dim?GD_METAL:GD_PAPER;
        if(i%2==0) gd_box(c,16,cy-pitch/2+1,288,pitch-2,3,GD_RGB(0x17205c));
        gd_text(c,17,cy,a->action,10,96,0,color,1);
        if(a->key) {
            int w=gd_measure(a->key,9)+11;
            gd_key(c,161,cy,a->key,w<27?27:w>92?92:w,pitch>19?16:14,0);
        } else gd_rect(c,157,cy,9,1,GD_METAL);
        gk_mouse(c,255,cy,a->mouse,color);
    }
    pitch=s.n>=9?16:s.n==8?18:s.n==7?20:24;
    for(int i=0;i<s.n;i++) {
        int cy=133+(2*i-s.n+1)*pitch/2;
        const KeyRow *a=s.rows+i;
        int w=gd_measure(a->key,9)+10;
        int max_key=DESKTOP_MAC?76:63;
        gd_key(c,DESKTOP_MAC?345:348,cy,a->key,w<34?34:w>max_key?max_key:w,15,1);
        gd_text(c,DESKTOP_MAC?387:384,cy,a->action,10,DESKTOP_MAC?87:89,0,GD_PAPER,1);
    }
}
