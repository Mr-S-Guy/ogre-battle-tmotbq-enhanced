// Pages that do not use the native name editor's own prompts.
// The left column is always for controls with the guide trigger released.
#pragma once
static const char *gd_editor_command(int k) {
    switch(k) {
    case 15: return "VIEW STATUS";
    case 6: return "ADD CHARACTER";
    case 31: return "REMOVE CHARACTER";
    case 7: return "FORMATION";
    case 8: return "ERASE CHARACTER";
    case 32: return "CHANGE CLASS";
    case 10: return "CHANGE LEADER";
    case 4: return "ITEMS";
    default: return "EDIT UNITS";
    }
}
static const char *gd_item_action(int k) {
    switch(k) {
    case 33: return "USE ITEM";
    case 34: return "EQUIP ITEM";
    case 14: return "SHOP / BUY";
    case 35: return "SHOP / SELL";
    case 36: return "DISPOSE ITEM";
    case 16: return "ORDER";
    case 37: return "CLEAN UP";
    default: return "ITEMS";
    }
}
static void gd_context_rows(GuideActions *a,int key,int accept,int back) {
    const int move=SDL_CONTROLLER_BUTTON_LEFTSTICK, top=SDL_CONTROLLER_BUTTON_Y;
    const int start=SDL_CONTROLLER_BUTTON_START, select=SDL_CONTROLLER_BUTTON_BACK;
    const int arg=guide_arg(key), help=!!(key&GUIDE_HELP);
    const GuidePage page=key&GUIDE_PAGE_MASK;
    const char *shop=arg==14 || arg==35?gd_item_action(arg):NULL;
    const char *ok=NULL, *cancel=NULL, *details=NULL;
    if ((key&GUIDE_OVERVIEW) && (page==GUIDE_PLAY || page==GUIDE_TARGET)) {
        a->heading="MAP OVERVIEW";
        gd_add(a,move,"PAN CAMERA");
        gd_add(a,GD_STICK_PAN,"PAN CAMERA");
        gd_add(a,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,"ZOOM IN");
        gd_add(a,SDL_CONTROLLER_BUTTON_LEFTSHOULDER,"UNIT LIST");
        if (page==GUIDE_PLAY) {
            gd_add(a,top,"MAP MENU");
            gd_add(a,start,key&GUIDE_CLOCK?"RESUME TIME":"MAP PAUSE");
        }
        return;
    }
    switch (page) {
    case GUIDE_PLAY:
        a->heading="BATTLEFIELD";
        gd_add(a,move,"MOVE SWORD"); gd_add(a,accept,"SELECT");
        gd_add(a,top,"MAP MENU"); gd_add(a,GD_PAN,"PAN");
        gd_add(a,SDL_CONTROLLER_BUTTON_LEFTSHOULDER,"UNIT LIST");
        gd_add(a,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,"ZOOM");
        gd_add(a,start,key&GUIDE_CLOCK?"RESUME TIME":"MAP PAUSE");
        return;
    case GUIDE_TITLE_NEW: case GUIDE_TITLE_BOTH:
        a->heading="MAIN MENU";
        if (page==GUIDE_TITLE_BOTH) gd_add(a,GD_LR,"CHANGE");
        gd_add(a,accept,"CONFIRM"); gd_add(a,start,"CONFIRM");
        gd_add(a,select,page==GUIDE_TITLE_BOTH?"CHANGE":"INACTIVE");
        a->row[a->count-1].dim=page==GUIDE_TITLE_NEW;
        break;
    case GUIDE_INTRO: case GUIDE_SKIP: case GUIDE_SPLASH:
        a->heading="OPENING";
        if (page==GUIDE_SKIP) ok="SKIP";
        break;
    case GUIDE_WORLD:
        a->heading="WORLD MAP"; gd_add(a,move,"MOVE HAND"); gd_add(a,accept,"ENTER STAGE");
        gd_add(a,top,"OPEN MENU");
        if (!(key&GUIDE_UNFOLDED)) gd_add(a,GD_STICK_PAN,"PAN L / R");
        break;
    case GUIDE_WORLD_MENU:
        a->heading="WORLD MENU"; gd_add(a,GD_LR,"COMMAND"); ok="CHOOSE"; cancel="BACK";
        break;
    case GUIDE_SAVE_MENU:
        a->heading="SAVE MENU"; gd_add(a,GD_LR,"CHOOSE ICON"); ok="CHOOSE"; cancel="BACK";
        break;
    case GUIDE_SAVE: case GUIDE_LOAD:
        a->heading=page==GUIDE_LOAD?"LOAD GAME":"SAVE GAME";
        gd_add(a,GD_UD,"CHOOSE SLOT"); ok=page==GUIDE_LOAD?"LOAD":"SAVE"; cancel="BACK";
        break;
    case GUIDE_OPTION: case GUIDE_MAP_OPTION:
        a->heading=page==GUIDE_MAP_OPTION?"MAP OPTIONS":"OPTIONS"; gd_add(a,GD_UD,"CHOOSE ROW"); gd_add(a,GD_LR,"CHANGE");
        if (page==GUIDE_MAP_OPTION) details="ROW HELP";
        cancel="BACK";
        break;
    case GUIDE_SEX: case GUIDE_QUESTION: case GUIDE_FAN:
        a->heading=page==GUIDE_FAN?"TAROT DRAW":page==GUIDE_QUESTION?"QUESTIONS":"NEW GAME";
        gd_add(a,page==GUIDE_QUESTION?GD_UD:GD_LR,page==GUIDE_FAN?"PICK CARD":"CHOOSE");
        ok=page==GUIDE_FAN?"DRAW CARD":"CONFIRM";
        break;
    case GUIDE_EDITOR: case GUIDE_ITEM_MENU: case GUIDE_MAP_MENU:
        a->heading=page==GUIDE_EDITOR?"EDIT UNITS":page==GUIDE_ITEM_MENU?"ITEMS":"MAP MENU";
        gd_add(a,GD_LR,"COMMAND"); ok="CHOOSE"; cancel="CLOSE"; details="MENU HELP";
        break;
    case GUIDE_PICKER:
        a->heading=gd_editor_command(arg);
        gd_add(a,move,"SELECT UNIT"); ok="CHOOSE UNIT"; cancel="BACK";
        break;
    case GUIDE_ERASE: case GUIDE_LEADER: case GUIDE_REMOVE: case GUIDE_ROSTER:
        a->heading=page==GUIDE_ERASE?"ERASE MEMBER":page==GUIDE_LEADER?"SET LEADER":page==GUIDE_REMOVE?"REMOVE MEMBER":"MEMBERS";
        gd_add(a,move,"MEMBER");
        gd_add(a,accept,page==GUIDE_ERASE?"REVIEW ERASE":page==GUIDE_LEADER?"SET LEADER":page==GUIDE_REMOVE?"REVIEW":"CHOOSE");
        if (!(key&(GUIDE_FIXED|GUIDE_ALT))) gd_add(a,top,"FOCUS NAME");
        cancel="BACK";
        break;
    case GUIDE_ADD: case GUIDE_FORMATION: case GUIDE_PLACE: case GUIDE_CLASS:
        a->heading=page==GUIDE_ADD?"ADD MEMBER":page==GUIDE_CLASS?"CHANGE CLASS":"FORMATION";
        gd_add(a,move,page==GUIDE_PLACE?"POSITION":"MEMBER");
        ok=page==GUIDE_PLACE?"PLACE":page==GUIDE_CLASS?"CLASS LIST":"CHOOSE"; cancel="BACK";
        break;
    case GUIDE_CLASSES:
        a->heading="CLASS LIST"; gd_add(a,move,"CLASS"); ok="CHOOSE"; cancel="BACK";
        break;
    case GUIDE_REVIEW: case GUIDE_YESNO:
        a->heading=page==GUIDE_REVIEW?gd_editor_command(arg):shop?shop:"CONFIRM";
        gd_add(a,GD_LR,"YES / NO"); ok="CONFIRM"; cancel="BACK";
        break;
    case GUIDE_UNIT_TOWN:
        a->heading="LOCATION"; gd_add(a,GD_LR,"CHOOSE"); ok="OPEN"; cancel="BACK";
        break;
    case GUIDE_SUBCOMMAND:
        a->heading=shop?shop:arg==1?"MOVE UNIT":"SQUAD CARD";
        gd_add(a,move,"NAVIGATE");
        ok=arg==1?"VIEW FLAG":arg==14?"BUY ITEM":arg==35?"SELL ITEM":
           arg==0?"MOVE":arg==2?"TACTICS":arg==5?"EDIT":"CHOOSE";
        cancel="BACK"; details="MENU HELP";
        break;
    case GUIDE_TARGET: case GUIDE_AIM_UNIT:
        a->heading=page==GUIDE_TARGET?"DESTINATION":"MAP TARGET";
        gd_add(a,move,page==GUIDE_TARGET?"MOVE FLAG":"MOVE CURSOR");
        gd_add(a,accept,page==GUIDE_TARGET?"SET TARGET":"SELECT"); gd_add(a,back,"BACK");
        if (page==GUIDE_TARGET) {
            gd_add(a,SDL_CONTROLLER_BUTTON_LEFTSHOULDER,"UNIT LIST");
            gd_add(a,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,"ZOOM");
        }
        gd_add(a,GD_STICK_PAN,"PAN CAMERA");
        break;
    case GUIDE_CAMERA: case GUIDE_VIEW:
        a->heading="VIEW FLAG";
        if (page==GUIDE_VIEW) ok=cancel="RETURN";
        break;
    case GUIDE_DEPLOYED: case GUIDE_DEPLOY:
        a->heading=page==GUIDE_DEPLOYED?"DEPLOYED":"DEPLOY";
        gd_add(a,GD_UD,"UNIT"); ok=page==GUIDE_DEPLOYED?"LOCATE UNIT":"CHOOSE UNIT"; cancel="BACK";
        break;
    case GUIDE_COMBAT: case GUIDE_OPEN_BAR:
        a->heading="COMBAT";
        if (page==GUIDE_OPEN_BAR) ok="COMMANDS";
        break;
    case GUIDE_BAR: {
        a->heading="COMBAT MENU"; gd_add(a,GD_LR,"COMMAND"); ok="CHOOSE"; cancel="CLOSE";
        break;
    }
    case GUIDE_DECK: case GUIDE_PLAN: case GUIDE_MAP_CARDS: case GUIDE_TACTICS: {
        int card=page==GUIDE_DECK || page==GUIDE_MAP_CARDS;
        a->heading=card?"TAROT":"TACTICS"; gd_add(a,GD_UD,card?"CARD":"PLAN");
        ok=page==GUIDE_DECK?"PREVIEW":card?"CHOOSE":"SET PLAN"; cancel="BACK";
        if (page==GUIDE_DECK || page==GUIDE_PLAN) details="COMMANDS";
        else if (help) details="DETAILS";
        break;
    }
    case GUIDE_TAROT:
        a->heading="TAROT CARD"; ok="USE CARD"; cancel="CARD LIST";
        break;
    case GUIDE_SHOP: case GUIDE_ITEMS:
        a->heading=gd_item_action(page==GUIDE_SHOP?14:arg);
        gd_add(a,GD_UD,"ITEM"); if (key&GUIDE_PAGED) gd_add(a,GD_LR,"PAGE");
        ok="CHOOSE"; cancel="BACK"; if (help) details="ITEM INFO";
        break;
    case GUIDE_AMOUNT:
        a->heading=gd_item_action(arg);
        gd_add(a,GD_LR,"DIGIT"); gd_add(a,GD_DOWN,"INCREASE"); gd_add(a,GD_UP,"DECREASE");
        ok="ACCEPT"; cancel="BACK";
        break;
    case GUIDE_LIST:
        a->heading="SELECTION"; gd_add(a,key&GUIDE_HORIZONTAL?GD_LR:GD_UD,"OPTION");
        if (key&GUIDE_PAGED) gd_add(a,GD_LR,"PAGE");
        if (help) details="DETAILS";
        ok="CONFIRM"; cancel="BACK";
        break;
    case GUIDE_CHOOSE:
        a->heading="MENU"; gd_add(a,move,"NAVIGATE"); ok="CHOOSE"; cancel="BACK";
        break;
    case GUIDE_NEXT: case GUIDE_CLOSE: case GUIDE_MESSAGE: case GUIDE_TERRAIN:
        a->heading=page==GUIDE_TERRAIN?"TERRAIN":shop?shop:"MESSAGE";
        ok=page==GUIDE_CLOSE?"CLOSE":page==GUIDE_NEXT?"NEXT":"CONTINUE";
        cancel=page==GUIDE_NEXT || page==GUIDE_CLOSE?ok:"BACK";
        break;
    case GUIDE_MUSIC:
        a->heading="MUSIC MODE"; gd_add(a,GD_UD,"TRACK"); gd_add(a,back,"PLAY"); gd_add(a,accept,"STOP");
        break;
    case GUIDE_RESULTS:
        a->heading="RESULTS"; gd_add(a,accept,"TITLE SCREEN");
        break;
    default:
        a->heading=(key&GUIDE_ENDING)?"ENDING":"GAME";
        break;
    }
    if (ok) gd_add(a,accept,ok);
    if (cancel) gd_add(a,back,cancel);
    if (details) gd_add(a,select,details);
}
