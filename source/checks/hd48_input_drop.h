// Six interrupted controls cases. Focus may leave and return entirely in
// a single event poll. Also exercise a controller unplug with Esc on top.
static void drop_guide(void) {
    int round=steps/13;
    int k=steps%13;
    if(round==rounds){
        assert(!saved && !restored && !joy && !panx && !pany);
        assert(connects==disconnects && connects==rounds*4/6);
        printf("PASS drop profile=%d cycles=%d disconnects=%d\n",atoi(getenv("PROFILE")),rounds,disconnects);
        finish();return;
    }
    const int variant=round%6;
    int manual=variant==3;
    int esc=variant==2 || variant==3;
    int pause_after=!esc || manual;
    int immediate=variant>=4;
    switch(k) {
    case 0: key(SDLK_1+round%4);motion(180,1);break;
    case 1:
        before=frames;
        if(manual)key(SDLK_p);
        if(variant==4)key(SDLK_SPACE);
        else LT(1);
        break;
    case 2:
        assert(frames==before);
        if(esc){key(SDLK_ESCAPE);key(SDLK_RETURN);}
        break;
    case 3:
        assert(frames==before);
        if(immediate){setfocus(0);key(SDLK_F5);key(SDLK_F7);setfocus(1);}
        else detach();
        break;
    case 4:
        assert(frames==before);
        if(immediate){LT(0);keyup(SDLK_SPACE);}
        else connect_next();
        if(esc)key(SDLK_ESCAPE);
        break;
    case 5:assert(frames==before);break;
    case 6:
        assert(frames==before);
        if(esc)key(SDLK_ESCAPE);
        break;
    case 7:
        if(!pause_after)assert(frames==before+round%4+1);
        else {
           assert(frames==before);
           if(variant&1)LT(1);
        }
        break;
    case 8:
        if(pause_after){
            assert(frames==before);
            if(variant&1)BUTTON(A,1);
        }
        break;
    case 9:
        if(pause_after){
            assert(frames==before);
            if(variant&1)LT(0);
            else key(SDLK_p);
        }
        before=frames;
        break;
    case 10:
        assert(frames==before+round%4+1 && !joy);
        BUTTON(A,0);
        break;
    case 11: case 12:assert(!joy && !panx && !pany);break;
    }
}
