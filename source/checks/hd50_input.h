// Regression tests compiled into a temporary copy of the frontend.
// The driver supplies isolated SDL virtual controllers and save folders.
// Intercept the final quit and load flags so the next case can run.
static SDL_Window *w;
static SDL_Joystick *pad;
static int profile;
SDL_Renderer *__real_SDL_CreateRenderer(SDL_Window*,int,Uint32);
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window *win,int i,Uint32 f) {
    w=win;SDL_SetWindowSize(w,640,360);
    const char *labels[]={"Xbox One Controller","DualSense Wireless Controller","Nintendo Switch Pro Controller"};
    int vendors[]={0x045e,0x054c,0x057e},products[]={0x02ea,0x0ce6,0x2009};
    int types[]={SDL_CONTROLLER_TYPE_XBOXONE,SDL_CONTROLLER_TYPE_PS5,SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO};
    profile=atoi(getenv("CONTROLLER"));
    SDL_VirtualJoystickDesc v={.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION,
        .type=SDL_JOYSTICK_TYPE_GAMECONTROLLER,.naxes=SDL_CONTROLLER_AXIS_MAX,
        .nbuttons=SDL_CONTROLLER_BUTTON_MAX,.vendor_id=vendors[profile],.product_id=products[profile],.name=labels[profile]};
    int id=SDL_JoystickAttachVirtualEx(&v);
    assert(id>=0 && (int)SDL_GameControllerTypeForIndex(id)==types[profile]);
    pad=SDL_JoystickOpen(id);assert(pad);
    return __real_SDL_CreateRenderer(w,i,SDL_RENDERER_SOFTWARE);
}
SDL_Window *__wrap_SDL_GetKeyboardFocus(void){return w;}
SDL_Window *__wrap_SDL_GetMouseFocus(void){return w;}
static void press(SDL_Keycode code) {
 SDL_Event e={.type=SDL_KEYDOWN}; e.key.keysym.sym=code;
 e.key.keysym.scancode=SDL_GetScancodeFromKey(code);
 assert(SDL_PushEvent(&e)==1); e.type=SDL_KEYUP;assert(SDL_PushEvent(&e)==1);
}
static void presspad(int code, int on){
    assert(SDL_JoystickSetVirtualButton(pad,code,on)==0);
    SDL_JoystickUpdate();
}
static void touchpad(int code){
    presspad(code,1);presspad(code,0);
    assert(SDL_HasEvent(SDL_CONTROLLERBUTTONDOWN));assert(SDL_HasEvent(SDL_CONTROLLERBUTTONUP));
}
static int writes;
int __real_history_save(void);
int __wrap_history_save(void){writes++;return __real_history_save();}
static void focus(int gained){
 SDL_Event e={.type=SDL_WINDOWEVENT};e.window.event=gained?SDL_WINDOWEVENT_FOCUS_GAINED:SDL_WINDOWEVENT_FOCUS_LOST;e.window.windowID=SDL_GetWindowID(w);assert(SDL_PushEvent(&e)==1);
}
static void trigger(int on){
 assert(!SDL_JoystickSetVirtualAxis(pad,SDL_CONTROLLER_AXIS_TRIGGERLEFT,on?32767:-32768));SDL_JoystickUpdate();
}
static void guard_test(PauseMenu *m){
 static int step,n,pressed,fails;
 const int confirm=profile==2?SDL_CONTROLLER_BUTTON_B:SDL_CONTROLLER_BUTTON_A;
 const int cancel=profile==2?SDL_CONTROLLER_BUTTON_A:SDL_CONTROLLER_BUTTON_B;
 const int down=SDL_CONTROLLER_BUTTON_DPAD_DOWN;
 const char *names[]={"tap+down","down+tap","held-down+tap","held-confirm+down-tap","cancel+tap","modifier+tap","modifier+tap-release-first","tap-then-blur","blur-tap-return","blur-hold-return","blur-held-release","change-page","tap-then-keydown","keydown-then-tap","held-both","tap+shoulder","tap+modifier-overlap","key-move-and-held","tap+day","tap+start+down","simple-tap-control","tap+keyboard-enter","tap+keyboard-enter-before","double-press-controller","day-inactive+tap","confirm-held-page-change","modifier-held-first","modifier-held-concurrent","tap-cancel-held","key-enter+confirm-held","confirm-held-tap-lost","modifier-pressed-last","dual-enter"};
 int total=SDL_arraysize(names);
 if(step++==0){setbuf(stdout,NULL);assert(history_save());press(SDLK_ESCAPE);return;}
 if(n>=3*total)return;
 int k=n%total,kind=n/total;
 int page=kind?PM_SAVE:PM_QUIT;
 int row=kind==2?1:0;
 const char *which=kind==2?"load":kind?"save":"quit";
 if(pressed==0){
    m->open=1;m->home=0;m->days.show=0;m->days.active=k!=24;writes=0;m->notice[0]=0;
    pm_page(m,page);m->row=row;
    switch(k){
      case 0: touchpad(confirm);touchpad(down);break;
      case 1: touchpad(down);touchpad(confirm);break;
      case 2: presspad(down,1);touchpad(confirm);break;
      case 3: presspad(confirm,1);touchpad(down);break;
      case 4: touchpad(cancel);touchpad(confirm);break;
      case 5: trigger(1);touchpad(confirm);trigger(0);break;
      case 6: trigger(1);presspad(confirm,1);trigger(0);presspad(confirm,0);break;
      case 7: touchpad(confirm);focus(0);focus(1);break;
      case 8: focus(0);touchpad(confirm);focus(1);break;
      case 9: focus(0);presspad(confirm,1);focus(1);break;
      case 10: focus(0);presspad(confirm,1);focus(1);presspad(confirm,0);break;
      case 11: pm_page(m,PM_HOME);m->row=page-1;touchpad(confirm);press(SDLK_RETURN);break;
      case 12: m->row=kind?1-row:1;touchpad(confirm);press(row?SDLK_DOWN:SDLK_UP);break;
      case 13: m->row=kind?1-row:1;press(row?SDLK_DOWN:SDLK_UP);touchpad(confirm);break;
      case 14: presspad(confirm,1);presspad(down,1);break;
      case 15: touchpad(confirm);touchpad(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);break;
      case 16: presspad(confirm,1);trigger(1);presspad(confirm,0);trigger(0);break;
      case 17: m->row=kind?1-row:1;press(row?SDLK_DOWN:SDLK_UP);presspad(confirm,1);break;
      case 18: touchpad(confirm);touchpad(SDL_CONTROLLER_BUTTON_X);break;
      case 19: touchpad(confirm);touchpad(SDL_CONTROLLER_BUTTON_START);touchpad(down);break;
      case 20: touchpad(confirm);break;
      case 21: touchpad(confirm);press(SDLK_RETURN);break;
      case 22: press(SDLK_RETURN);touchpad(confirm);break;
      case 23: touchpad(confirm);touchpad(confirm);break;
      case 24: touchpad(confirm);touchpad(SDL_CONTROLLER_BUTTON_X);break;
      case 25: pm_page(m,PM_HOME);m->row=page-1;presspad(confirm,1);press(SDLK_RETURN);break;
      case 26: trigger(1);presspad(confirm,1);break;
      case 27: presspad(confirm,1);trigger(1);break;
      case 28: touchpad(confirm);presspad(cancel,1);break;
      case 29: press(SDLK_RETURN);presspad(confirm,1);break;
      case 30: presspad(confirm,1);focus(0);focus(1);break;
      case 31: touchpad(confirm);trigger(1);break; case 32: press(SDLK_RETURN);press(SDLK_KP_ENTER);break;
    }
 }else if(pressed==1){
   int saved=writes;
   int valid=(k>=20 && k<=23)||k==29||k==32;int bad=(!valid && (caughtquit||caughtload||saved))||(valid && !(kind==0?caughtquit:kind==1?saved==1:caughtload));
   printf("%s %d %s %s quit=%d load=%d save=%d page=%d row=%d\n",bad?"FAIL":"PASS",profile,which,names[k],caughtquit,caughtload,saved,m->page,m->row);
   fails+=bad;
   presspad(cancel,0);presspad(confirm,0);presspad(down,0);trigger(0);m->open=1;pm_page(m,PM_HOME);
 }else if(pressed==2){
   n++;if(n==3*total){printf("DONE %d %d of %d discrepancies\n",profile,fails,n);assert(!fails && n==99);SDL_JoystickClose(pad);SDL_Event close={.type=SDL_QUIT};SDL_PushEvent(&close);}
 }
 pressed=(pressed+1)%3;
}

static void compare_presses(PauseMenu *m) {
 static int step,idx,pressed,baseline[24][8],failed,caught;
 int confirm=profile==2?SDL_CONTROLLER_BUTTON_B:SDL_CONTROLLER_BUTTON_A;
 int cancel=profile==2?SDL_CONTROLLER_BUTTON_A:SDL_CONTROLLER_BUTTON_B;
 typedef struct {int page,btn;const char *msg;} Case;
 const Case cases[]={
    {PM_HOME,confirm,"home-confirm"},{PM_HOME,SDL_CONTROLLER_BUTTON_DPAD_DOWN,"home-down"},
    {PM_SOUNDS,cancel,"sounds-back"},{PM_SOUNDS,SDL_CONTROLLER_BUTTON_DPAD_LEFT,"sounds-left"},
    {PM_CONTROLS,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,"controls-shoulder"},{PM_SAVE,SDL_CONTROLLER_BUTTON_DPAD_DOWN,"save-down"},
    {PM_REP,confirm,"rep-preview"},{PM_REP,SDL_CONTROLLER_BUTTON_DPAD_DOWN,"rep-down"},
    {PM_CLASSES,SDL_CONTROLLER_BUTTON_Y,"class-details"},{PM_CLASSES,SDL_CONTROLLER_BUTTON_DPAD_DOWN,"class-next"},
    {PM_CLASSES,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,"class-page"},{PM_SPEED,SDL_CONTROLLER_BUTTON_DPAD_RIGHT,"speed-right"},
    {PM_SPEED,SDL_CONTROLLER_BUTTON_DPAD_DOWN,"speed-next"},{PM_QUIT,cancel,"quit-back"},{PM_QUIT,confirm,"quit-no"},
    {PM_ITEMS,confirm,"items-locations"},{PM_ITEMS,SDL_CONTROLLER_BUTTON_DPAD_RIGHT,"items-category"},
    {PM_ITEMS,SDL_CONTROLLER_BUTTON_Y,"items-sort"},{PM_ITEMS,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,"items-next"},
    {PM_ITEMS,cancel,"items-back"},{PM_ITEMS,SDL_CONTROLLER_BUTTON_X,"day-tracker"}
 };
 if(step++==0){press(SDLK_ESCAPE);return;}
 if(idx>=SDL_arraysize(cases))return;
 assert(m->open&&!m->quit);const Case *c=cases+idx;
 if(pressed & 1){
    int result[8]={m->page,m->row,m->pos,m->values[0],m->values[2],m->book_index*100+m->detail,m->scroll,
      m->items.places+2*m->items.filter+16*m->items.sort+128*m->items.selected+4096*m->days.show};
    if(pressed==1){memcpy(baseline[idx],result,sizeof result);presspad(c->btn,0);}
    if(pressed==3){
       int missing=memcmp(baseline[idx],result,sizeof result)!=0;
       printf("Profile %d button %s %s\n",profile,c->msg,missing?"missed":"matched");
       failed+=missing;caught+=!missing;
    }
 }else if(pressed==0||pressed==2){
    m->values[0]=80;m->values[2]=1;m->home=0;m->days.show=0;
    pm_page(m,c->page);
    if(pressed==0)presspad(c->btn,1);else touchpad(c->btn);
 }
 if(++pressed>=5){
   pressed=0;idx++;
   if(idx==SDL_arraysize(cases)){
     printf("RESULT profile %d staged menu comparison missed=%d matched=%d\n",profile,failed,caught);
     assert(failed==0 && caught==21);SDL_JoystickClose(pad);SDL_Event close={.type=SDL_QUIT};SDL_PushEvent(&close);
   }
 }
}

static int reads;
int __real_history_load(int slot);
int __wrap_history_load(int slot){reads++; return __real_history_load(slot);}
static void shortcut_test(PauseMenu *m){
 static int step;
 const int save=SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,load=SDL_CONTROLLER_BUTTON_LEFTSHOULDER;
 // W writes, R reads and - indicates no action, one poll per case.
 const char expected[]="WWWW--WRRRRRRW----W-";
 if(step>20)return; // The renderer may present once more during shutdown.
 if(step) {
    int op=expected[step-1];
    assert(writes==(op=='W') && reads==(op=='R'));
 }
 writes=reads=0;
 switch(step++){
 case 0:press(SDLK_F5);break;
 case 1:trigger(1);touchpad(save);trigger(0);break;
 case 2:press(SDLK_F5);trigger(1);touchpad(save);trigger(0);break;
 case 3:press(SDLK_F5);press(SDLK_F5);break;
 case 4:trigger(1);touchpad(save);touchpad(load);trigger(0);break;
 case 5:trigger(1);touchpad(load);touchpad(save);trigger(0);break;
 case 6:press(SDLK_F5);press(SDLK_F7);break;
 case 7:press(SDLK_F7);press(SDLK_F5);break;
 case 8:trigger(1);touchpad(load);trigger(0);break;
 case 9:press(SDLK_F7);break;
 case 10:press(SDLK_F7);press(SDLK_F7);break;
 case 11:press(SDLK_F7);trigger(1);touchpad(load);trigger(0);break;
 case 12:press(SDLK_F7);trigger(1);touchpad(save);trigger(0);break;
 case 13:press(SDLK_F5);trigger(1);touchpad(load);trigger(0);break;
 case 14:trigger(1);presspad(save,1);presspad(load,1);break;
 case 15:presspad(save,0);presspad(load,0);trigger(0);break;
 case 16:focus(0);trigger(1);touchpad(save);trigger(0);focus(1);break;
 case 17:focus(0);press(SDLK_F7);focus(1);break;
 case 18:trigger(1);presspad(save,1);break;
 case 19:presspad(save,0);trigger(0);break;
 case 20:{puts("PASS 20 gameplay shortcut checks");SDL_JoystickClose(pad);SDL_Event close={.type=SDL_QUIT};SDL_PushEvent(&close);break;}
 }
}

static void wheel(int amount) {
 SDL_Event e={.type=SDL_MOUSEWHEEL};
 e.wheel.y=amount;e.wheel.preciseY=amount;
 assert(SDL_PushEvent(&e)==1);
}
static void check_ui(PauseMenu *m,GamePad *pads,MenuPointer *cursor) {
 static int step,fail;
 static uint32_t paused;
 ItemList *l=&m->items;
 int button=pad_south_confirm(pads[0].type)?SDL_CONTROLLER_BUTTON_A:SDL_CONTROLLER_BUTTON_B;
 #define TEST(cond,task) do{fprintf(stdout,"%s %s [tick %d, item %d, top %d, location %d/%d, shown %d]\n",(cond)?"PASS":"FAIL",task,step-1,l->selected,l->top,l->place_top,l->place_max,l->places);if(!(cond))fail++;fflush(stdout);}while(0)
 if(step>=2 && step<=12) {fprintf(stderr,"tick %d page %d pnt %d,%d\n",step,m->page,cursor->x,cursor->y);assert(m->open && paused==g_frame_count);}
 switch(step++) {
 case 0: {
   SDL_Event e={.type=SDL_MOUSEMOTION};
   int x=ui_margin+160,y=110;e.motion.x=x;e.motion.y=y;
   e.motion.xrel=1;assert(SDL_PushEvent(&e)==1);
press(SDLK_ESCAPE);break;
 }
 case 1: {
   assert(m->open && m->page==PM_HOME);paused=g_frame_count;
   assert(pads[0].device);
   for(int i=0;i<6;i++)press(SDLK_DOWN); // Speed now precedes the Field Guide.
   press(SDLK_RETURN);press(SDLK_r);for(int k=0;k<7;k++)press(SDLK_DOWN);
   press(SDLK_RETURN);press(SDLK_l);press(SDLK_e);break;
 }
 case 2:{
    assert(m->page==PM_ITEMS && l->selected==7 && l->ids[7]==8 && l->places && l->place_max);
    TEST(l->place_top==6,"scroll immediately after L");
    SDL_Point p=pm_local_point(m,cursor->x,cursor->y);
    fprintf(stderr,"pointer %d,%d local %d,%d\n",cursor->x,cursor->y,p.x,p.y);
    assert(p.x>=175 && p.x<m->pw && p.y>56 && p.y<m->ph);
    press(SDLK_HOME);wheel(-3);break;
 }
 case 3: TEST(!l->top && l->place_top==3,"stationary mouse over locations after keyboard entry");
    press(SDLK_DOWN);press(SDLK_RETURN);press(SDLK_END);break;
 case 4: TEST(l->selected==8 && l->place_top==l->place_max,"jump to end immediately after changing card");
    press(SDLK_HOME);break;
 case 5: touchpad(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);break;
 case 6: TEST(l->place_top==6,"brief shoulder tap");touchpad(button);break;
 case 7: TEST(!l->places,"brief confirm tap");if(l->places)press(SDLK_l);break;
 case 8: assert(!l->places); touchpad(SDL_CONTROLLER_BUTTON_DPAD_DOWN);break;
 case 9: TEST(l->selected==9,"brief dpad down tap"); touchpad(SDL_CONTROLLER_BUTTON_Y);break;
 case 10: TEST(l->sort==2,"brief sort tap");press(SDLK_l);break;
 case 11: assert(l->places);touchpad(button==SDL_CONTROLLER_BUTTON_A?SDL_CONTROLLER_BUTTON_B:SDL_CONTROLLER_BUTTON_A);break;
 case 12: TEST(!l->places && m->page==PM_ITEMS,"brief cancel tap");if(l->places)press(SDLK_l);
    press(SDLK_ESCAPE);press(SDLK_ESCAPE);break;
 case 13:assert(!m->open && !m->quit);break;
 case 16:assert(!m->open && !m->quit && g_frame_count>paused);
   assert(!fail);SDL_JoystickClose(pad);printf("Device profile %s. Failed checks %d.\n",getenv("CONTROLLER"),fail);
   SDL_Event close={.type=SDL_QUIT};SDL_PushEvent(&close);break;
 }
}

#undef TEST

// Point at the rendered text, not the hit rectangle being tested.
static void home_mouse(PauseMenu *m, int row, int click) {
    static const char *const labels[]={"Sounds","Controls","Save State","Reputation",
                                       "Classes","Items","Speed","Quit","Resume"};
    static GuideCanvas canvas;
    assert(m->open && m->page==PM_HOME && row>=0 && row<SDL_arraysize(labels));
    PauseMenu copy=*m;
    pm_paint(&copy,&canvas);
    SDL_Rect dst=pm_layout(m);
    for(int n=0;n<canvas.count;n++) {
        const GuideLine *line=canvas.lines+n;
        if(strcmp(line->s,labels[row]))continue;
        int x=dst.x+line->x*dst.w/(m->pw+4),y=dst.y+line->y*dst.h/(m->ph+4);
        SDL_Event e={0};
        if(click) {
            e.type=SDL_MOUSEBUTTONDOWN;
            e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y;
            assert(SDL_PushEvent(&e)==1);
            e.type=SDL_MOUSEBUTTONUP;
        } else {
            e.type=SDL_MOUSEMOTION;
            e.motion.x=x;e.motion.y=y;e.motion.xrel=1;
        }
        assert(SDL_PushEvent(&e)==1);
        return;
    }
    assert(!"Missing pause menu label");
}

// One action batch per frame. Check the result after the next presentation.
static void check_home(PauseMenu *m) {
    enum { KEY, PAD, WHEEL, QUARTER, HOVER, CLICK, RIGHT_CLICK, STICK_X, STICK_Y,
           TAP_BOTH, HOLD_BOTH, RELEASE_BOTH, KEY_THEN_CONFIRM, CONFIRM_THEN_KEY,
           WHEEL_THEN_CONFIRM, CONFIRM_THEN_WHEEL, CLOSED=-1 };
    typedef struct { int input,arg,page,row; } Step;
    static Step steps[256];
    static int count,at,done,margin;
    static uint32_t paused;
    const int confirm=profile==2?SDL_CONTROLLER_BUTTON_B:SDL_CONTROLLER_BUTTON_A;
    const int cancel=profile==2?SDL_CONTROLLER_BUTTON_A:SDL_CONTROLLER_BUTTON_B;
    const int left=SDL_CONTROLLER_BUTTON_DPAD_LEFT,right=SDL_CONTROLLER_BUTTON_DPAD_RIGHT;
    const int down=SDL_CONTROLLER_BUTTON_DPAD_DOWN,up=SDL_CONTROLLER_BUTTON_DPAD_UP;
    if(done)return;
    if(!count) {
        // The existing action IDs must still open the same pages.
        enum { SOUND=PM_SOUNDS-1, CONTROL=PM_CONTROLS-1, SAVE=PM_SAVE-1,
               SPEED=PM_SPEED-1, REP=PM_REP-1, CLASS=PM_CLASSES-1,
               ITEM=PM_ITEMS-1, RESUME=PM_QUIT, QUIT=PM_QUIT-1 };
        const int order[]={SOUND,CONTROL,SAVE,SPEED,REP,CLASS,ITEM,RESUME,QUIT};
        #define ADD(k,a,p,r) do { assert(count<SDL_arraysize(steps)); steps[count++]=(Step){k,a,p,r}; } while(0)
        #define HOME(k,a,r) ADD(k,a,PM_HOME,r)
        HOME(KEY,SDLK_ESCAPE,SOUND);
        HOME(KEY,SDLK_RIGHT,REP); HOME(KEY,SDLK_LEFT,SOUND);
        HOME(KEY,SDLK_END,QUIT); HOME(KEY,SDLK_HOME,SOUND);
        for(int mode=0;mode<3;mode++) {
            int input=mode==0?KEY:mode==1?PAD:WHEEL;
            int next=mode==0?SDLK_DOWN:mode==1?down:-1;
            int prev=mode==0?SDLK_UP:mode==1?up:1;
            // Walk the entire ring both ways, including the footer.
            for(int i=1;i<=9;i++)HOME(input,next,order[i%9]);
            for(int i=8;i>=0;i--)HOME(input,prev,order[i]);
            for(int i=0;i<9;i++) {
                int row=order[i];
                if(mode==2)HOME(HOVER,row,row);
                if(row!=RESUME) {
                    ADD(mode==0?KEY:mode==1?PAD:CLICK,
                        mode==0?SDLK_RETURN:mode==1?confirm:row,row+1,row==QUIT?1:-1);
                    HOME(mode==0?KEY:mode==1?PAD:RIGHT_CLICK,
                         mode==0?SDLK_ESCAPE:mode==1?cancel:0,row);
                }
                HOME(input,next,order[(i+1)%9]);
            }
        }
        // Remember each column, including changes made by a different device.
        HOME(HOVER,CONTROL,CONTROL); HOME(HOVER,CLASS,CLASS);
        HOME(KEY,SDLK_LEFT,CONTROL); HOME(KEY,SDLK_RIGHT,CLASS);
        HOME(KEY,SDLK_a,CONTROL); HOME(KEY,SDLK_s,SAVE); HOME(KEY,SDLK_d,CLASS);
        HOME(PAD,down,ITEM); HOME(PAD,left,SAVE); HOME(PAD,right,ITEM);
        HOME(KEY,SDLK_q,SAVE); HOME(KEY,SDLK_e,ITEM);
        HOME(KEY,SDLK_PAGEUP,SAVE); HOME(KEY,SDLK_PAGEDOWN,ITEM);
        HOME(PAD,SDL_CONTROLLER_BUTTON_LEFTSHOULDER,SAVE);
        HOME(PAD,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,ITEM);
        HOME(STICK_X,-24000,SAVE); HOME(STICK_X,0,SAVE);
        HOME(STICK_Y,24000,SPEED); HOME(STICK_Y,0,SPEED);
        HOME(STICK_Y,24000,REP); HOME(STICK_Y,0,REP);
        HOME(STICK_X,-24000,SPEED); HOME(STICK_X,0,SPEED);
        HOME(STICK_X,24000,REP); HOME(STICK_X,0,REP);
        HOME(STICK_Y,-24000,SPEED); HOME(STICK_Y,0,SPEED);
        // A direction and confirm must navigate without activating a page.
        HOME(TAP_BOTH,down,REP); HOME(HOLD_BOTH,left,SPEED);
        HOME(RELEASE_BOTH,left,SPEED);
        HOME(HOVER,RESUME,RESUME); HOME(TAP_BOTH,right,QUIT);
        HOME(PAD,left,RESUME); HOME(KEY,SDLK_RIGHT,QUIT); HOME(KEY,SDLK_LEFT,RESUME);
        HOME(WHEEL,4,SPEED); HOME(QUARTER,3,SPEED); HOME(QUARTER,1,REP);
        HOME(WHEEL,4,SOUND); HOME(WHEEL,-6,ITEM);
        // A stationary pointer cannot undo scrolling. Clicking it is deliberate.
        HOME(HOVER,SPEED,SPEED); HOME(WHEEL,-1,REP); HOME(HOVER,SPEED,REP);
        ADD(CLICK,SPEED,PM_SPEED,-1); HOME(RIGHT_CLICK,0,SPEED);
        HOME(QUARTER,3,SPEED); HOME(KEY,SDLK_DOWN,REP); HOME(QUARTER,1,REP);
        HOME(PAD,down,CLASS); HOME(PAD,down,ITEM);
        // Inputs from two devices in a single poll must never activate Resume.
        HOME(KEY_THEN_CONFIRM,SDLK_DOWN,RESUME); HOME(CONFIRM_THEN_KEY,SDLK_UP,ITEM);
        HOME(CONFIRM_THEN_WHEEL,-1,RESUME); HOME(WHEEL_THEN_CONFIRM,1,ITEM);
        // Check every rendered label after an actual display switch.
        HOME(KEY,SDLK_F8,ITEM);
        for(int i=0;i<9;i++) {
            int row=order[i];
            HOME(HOVER,row,row);
            if(row!=RESUME) {
                ADD(CLICK,row,row+1,row==QUIT?1:-1);
                HOME(RIGHT_CLICK,0,row);
            }
        }
        HOME(KEY,SDLK_F8,QUIT);
        ADD(CLICK,RESUME,CLOSED,-1);
        HOME(PAD,SDL_CONTROLLER_BUTTON_BACK,SOUND);
        HOME(PAD,up,QUIT); HOME(PAD,left,RESUME);
        ADD(PAD,confirm,CLOSED,-1);
        HOME(KEY,SDLK_ESCAPE,SOUND); HOME(KEY,SDLK_w,QUIT); HOME(KEY,SDLK_a,RESUME);
        ADD(KEY,SDLK_RETURN,CLOSED,-1);
        #undef HOME
        #undef ADD
    }
    if(at) {
        const Step *s=&steps[at-1];
        int actual=m->open?m->page:CLOSED;
        if(actual!=s->page || (s->row>=0 && s->row!=m->row)) {
            fprintf(stderr,"Profile %d step %d input %d/%d expected page %d row %d, got page %d row %d\n",
                profile,at,s->input,s->arg,s->page,s->row,actual,m->row);
            abort();
        }
        assert(!writes && !reads && !caughtload && !caughtquit);
        if(at==1 || (at>1 && steps[at-2].page==CLOSED))paused=g_frame_count;
        if(m->open)assert(g_frame_count==paused);
        if(s->input==KEY && s->arg==SDLK_F8)assert(ui_margin!=margin);
    }
    if(at==count) {
        done=1;
        printf("PASS %d split menu steps on profile %d\n",count,profile);
        SDL_JoystickClose(pad);
        SDL_Event close={.type=SDL_QUIT};assert(SDL_PushEvent(&close)==1);
        return;
    }
    const Step *s=&steps[at++];
    int arg=s->arg;
    margin=ui_margin;
    switch(s->input) {
    case KEY:press(arg);break;
    case PAD:touchpad(arg);break;
    case WHEEL:wheel(arg);break;
    case QUARTER:{
        SDL_Event e={.type=SDL_MOUSEWHEEL};e.wheel.preciseY=-0.25f;
        for(int i=0;i<arg;i++)assert(SDL_PushEvent(&e)==1);
        break;
    }
    case CLICK:case HOVER:home_mouse(m,arg,s->input==CLICK);break;
    case RIGHT_CLICK:{
        SDL_Event e={.type=SDL_MOUSEBUTTONDOWN};e.button.button=SDL_BUTTON_RIGHT;
        assert(SDL_PushEvent(&e)==1);e.type=SDL_MOUSEBUTTONUP;assert(SDL_PushEvent(&e)==1);
        break;
    }
    case STICK_X:case STICK_Y:
        assert(!SDL_JoystickSetVirtualAxis(pad,s->input==STICK_X?SDL_CONTROLLER_AXIS_LEFTX:SDL_CONTROLLER_AXIS_LEFTY,arg));
        SDL_JoystickUpdate();break;
    case TAP_BOTH:touchpad(arg);touchpad(confirm);break;
    case HOLD_BOTH:case RELEASE_BOTH:presspad(confirm,s->input==HOLD_BOTH);presspad(arg,s->input==HOLD_BOTH);break;
    case KEY_THEN_CONFIRM:press(arg);touchpad(confirm);break;
    case CONFIRM_THEN_KEY:touchpad(confirm);press(arg);break;
    case WHEEL_THEN_CONFIRM:wheel(arg);touchpad(confirm);break;
    case CONFIRM_THEN_WHEEL:touchpad(confirm);wheel(arg);break;
    default:abort();
    }
}

static void check_input_batch(PauseMenu *m,GamePad *pads,MenuPointer *cursor) {
    switch(atoi(getenv("PROBE"))) {
    case 0: compare_presses(m);break;
    case 1: guard_test(m);break;
    case 2: shortcut_test(m);break;
    case 3: check_ui(m,pads,cursor);break;
    case 4: check_home(m);break;
    default: abort();
    }
}
