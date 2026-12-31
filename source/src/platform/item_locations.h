// HD50d. The US stage scripts and object bearings are reference notes.
// The installed game supplies town and stage names and current shop stock.
// This code is called only after the player chooses to see spoilers.
#pragma once
#include "item_events.h"
#include "item_random.h"
#include "item_buried.h"

enum { PLACE_BODY, PLACE_HEADING, PLACE_MAP, PLACE_HERE, PLACE_STORE, PLACE_LOCAL };
typedef struct {int kind; char text[96],town[24];} PlaceLine;
typedef struct {int count,overflow; PlaceLine lines[192];} PlaceBook;

// Bank 09 stores a pointer to a pointer for each city. The map font
// uses tile 8C for the apostrophe. Keep the spelling shown by the game.
static void item_place_name(char *out,size_t size,unsigned at,int city) {
    size_t n=0;
    while(n+1<size) {
        int ch=book_byte(at+(unsigned)n);
        if(city && ch==0x8c)ch=39;
        if(ch<32 || ch>126)break;
        if(city && n && out[n-1]!=' ' && out[n-1]!=39 && ch>='A' && ch<='Z')ch+='a'-'A';
        out[n++]=(char)ch;
    }
    out[n]=0;
}
static void item_map_name(int stage,char out[48]) {
    if((unsigned)stage>=30) {snprintf(out,48,"Special event");return;}
    unsigned ptr=book_word(0x8eb7a+stage*2);
    item_place_name(out,48,0x88000+(ptr&0x7fff),0);
    size_t len=strlen(out);
    if(len>=4 && !memcmp(out,"The ",4))memmove(out,out+4,len-3);
    if(!*out)snprintf(out,48,"Map %d",stage+1);
}
static int item_in_stock(int id,int shop) {
    if(id<1 || id>ITEM_COUNT || (unsigned)shop>=30)return 0;
    for(int k=0;k<5;k++)if((int)book_byte(0x3caca+5*shop+k)==id)return 1;
    return 0;
}
static PlaceLine *item_line(PlaceBook *b,int kind,const char *text) {
    if(b->count>=(int)SDL_arraysize(b->lines)){b->overflow=1;return NULL;}
    PlaceLine *line=&b->lines[b->count++];
    line->kind=kind;line->town[0]=0;
    snprintf(line->text,sizeof line->text,"%s",text);
    return line;
}
static void item_lines(PlaceBook *b,int kind,const char *s) {
    char line[96];
    while(s && *s) {
        size_t n=0,last=0;
        while(s[n] && n+1<sizeof line) {
            if(s[n]==' ')last=n;
            line[n]=s[n];n++;line[n]=0;
            if(gd_measure(line,10)>265){n=last?last:n-1;break;}
        }
        if(!n)break;
        line[n]=0;
        if(!item_line(b,kind,line))return;
        s+=n;
        while(*s==' ')s++;
    }
}
// On a live field, put that map first without ever changing the game
// or reading campaign flags to predict whether the player got a reward.
static int item_stage_order(int k,int here) {
    if((unsigned)here>=30)return k;
    return !k?here:k<=here?k-1:k;
}
static int item_shops(PlaceBook *b,int id,int here) {
    int stores=0;
    for(int k=0;k<30;k++) {
        int stage=item_stage_order(k,here);
        unsigned p=0x28000+(book_word(0x2d227+2*stage)&0x7fff);
        for(int j=0;j<20 && book_word(p)!=0xfffe;j++,p+=9) {
            int index=book_byte(p+6);
            // Stock is indexed by town field 6, not by the stage number.
            // In particular Dragon's Haven reuses the Organa stock.
            if(index>=29 || !item_in_stock(id,index))continue;
            char town[24],map[48];
            unsigned ref=0x48000+(book_word(p)&0x7fff);
            item_place_name(town,sizeof town,0x48000+(book_word(ref)&0x7fff),1);
            item_map_name(stage,map);
            if(!stores)item_line(b,PLACE_HEADING,"Shops  /  Map and town");
            if(gd_measure(map,10)<=160 && gd_measure(town,10)<=100) {
                PlaceLine *r=item_line(b,stage==here?PLACE_LOCAL:PLACE_STORE,map);
                if(r)snprintf(r->town,sizeof r->town,"%s",town);
            } else {
                item_lines(b,stage==here?PLACE_HERE:PLACE_MAP,map);
                item_lines(b,PLACE_BODY,town);
            }
            stores++;
        }
    }
    if(item_in_stock(id,29)) {
        item_line(b,PLACE_HEADING,"Trade Ticket shop");
        item_lines(b,PLACE_BODY,"Use a Trade Ticket on the battlefield. Leave one inventory slot open.");
        stores++;
    }
    return stores;
}
static int item_reward_sources(PlaceBook *b,int id,int here) {
    int count=0;
    for(int pass=0;pass<2;pass++)for(size_t i=0;i<SDL_arraysize(item_events);i++) {
        int stage=item_events[i].stage;
        if(item_events[i].id!=id || (stage!=here)!=pass)continue;
        char map[48],text[112];
        item_map_name(stage,map);
        if(!count)item_line(b,PLACE_HEADING,"Event rewards");
        if(*item_events[i].place)snprintf(text,sizeof text,"%s / %s",map,item_events[i].place);
        else snprintf(text,sizeof text,"%s",map);
        item_lines(b,stage==here?PLACE_HERE:PLACE_MAP,text);
        item_lines(b,PLACE_BODY,item_events[i].hint);
        count++;
    }
    return count;
}
static void item_search_regions(PlaceBook *b,int here) {
    item_line(b,PLACE_HEADING,"Search areas");
    item_lines(b,PLACE_BODY,"Divide the whole map into thirds each way. NW means top left. x2 means two sites in that area. Some temples are hidden.");
    for(int k=0;k<30;k++) {
        int stage=item_stage_order(k,here);
        char map[48],text[112];item_map_name(stage,map);
        if(stage==here)snprintf(text,sizeof text,"%s  /  Here",map);
        else snprintf(text,sizeof text,"%s",map);
        item_lines(b,stage==here?PLACE_HERE:PLACE_MAP,text);
        if(item_buried[stage]) {
            snprintf(text,sizeof text,"Buried     %s",item_buried[stage]);
            item_lines(b,PLACE_BODY,text);
        }
        for(size_t v=0;v<SDL_arraysize(item_visits);v++)if(item_visits[v].stage==stage) {
            snprintf(text,sizeof text,"Temple    %s",item_visits[v].place);
            item_lines(b,PLACE_BODY,text);
        }
    }
}
static void item_sources(PlaceBook *b,int id,int here) {
    b->count=b->overflow=0;
    int shops=item_shops(b,id,here);
    int gifts=item_reward_sources(b,id,here);
    const char *random=item_random_note(id),*story=item_story_text(id);
    if(random) {
        item_line(b,PLACE_HEADING,id<=100?"Random finds":"Random battle drop");
        item_lines(b,PLACE_BODY,random);
    }
    if(!shops) {
        if(!gifts && !random) {
            item_line(b,PLACE_HEADING,"No verified source");
            item_lines(b,PLACE_BODY,"This item has a catalog entry. No way to obtain it was found in the original US game.");
        }
        item_line(b,PLACE_BODY,"No shop sells this item.");
    }
    if(story && strcmp(story,item_card_text(id))) {
        item_line(b,PLACE_HEADING,"Related events");
        item_lines(b,PLACE_BODY,story);
    }
    if(id==179) {
        item_line(b,PLACE_HEADING,"Where to use it");
        item_lines(b,PLACE_BODY,"Breaks walls in the Slums of Zenobia, City of Malano, Continent of Antalia and Fort Allamoot.");
    }
    if(id==175) {
        item_line(b,PLACE_HEADING,"Trade Ticket stock");
        for(int i=0;i<5;i++) {
            unsigned sold=book_byte(0x3caca+29*5+i);
            if(sold && sold<=ITEM_COUNT)item_lines(b,PLACE_BODY,item_titles[sold]);
        }
    }
    if(random && id<=100)item_search_regions(b,here);
}
static PlaceBook *pm_location_book(PauseMenu *m,int id) {
    // The menu is already redrawn on selection and mode changes. Reuse
    // the wrapped text for wheel motion and scrollbar drags.
    static PlaceBook b;
    static int prior_id,prior_map;
    static const uint8_t *prior_rom;
    int here=m->days.active?ram8(0x15fc):-1;
    if(here>=30)here=-1;
    if(prior_id!=id || prior_map!=here || prior_rom!=g_rom) {
        item_sources(&b,id,here);
        prior_id=id;prior_map=here;prior_rom=g_rom;
    }
    return &b;
}
static int pm_location_limit(PauseMenu *m) {
    const ItemList *l=&m->items;
    if(!l->places || !l->count)return 0;
    int count=pm_location_book(m,l->ids[l->selected])->count;
    return count>PLACES_ROWS?count-PLACES_ROWS:0;
}
static void pm_locations(PauseMenu *m,GuideCanvas *c,int id) {
    ItemList *l=&m->items;
    const PlaceBook *b=pm_location_book(m,id);
    l->place_max=b->count>PLACES_ROWS?b->count-PLACES_ROWS:0;
    l->place_top=pm_bound(l->place_top,0,l->place_max);
    const char *kind=item_icon_kind(id);
    int x=kind?225:184;
    if(kind) {
        pm_panel(c,181,62,36,36,0);
        item_paint_icon(c,id,199,80,24);
    }
    pm_label(c,x,79,item_titles[id],14,465-x,0,PM_IVORY);
    gd_rule(c,324,101,140);
    for(int j=0;j<PLACES_ROWS && l->place_top+j<b->count;j++) {
        const PlaceLine *r=b->lines+l->place_top+j;
        int shop=r->kind==PLACE_STORE || r->kind==PLACE_LOCAL;
        int y=114+j*16;
        Uint32 col=r->kind==PLACE_HEADING?PM_GOLD:r->kind==PLACE_MAP?PM_IVORY:
                   r->kind==PLACE_HERE || r->kind==PLACE_LOCAL?0xfface9bd:PM_PAPER;
        pm_label(c,184,y,r->text,10,shop?160:265,0,col);
        if(shop)pm_label(c,350,y,r->town,10,100,0,r->kind==PLACE_LOCAL?col:PM_FAINT);
    }
    if(l->place_max) {
        gd_rule(c,324,325,140);
        int y=PLACES_RAIL_Y+l->place_top*PLACES_TRAVEL/l->place_max;
        gd_rect(c,459,PLACES_RAIL_Y,4,PLACES_TRAVEL+34,0xff0a1035);
        gd_rect(c,461,PLACES_RAIL_Y,1,PLACES_TRAVEL+34,0xff53649d);
        gd_box(c,457,y,9,34,3,PM_GOLD);
        gd_rect(c,459,y+3,5,28,0xffbc7837);
        gd_gem(c,461,y+17,4);
        pm_zone(m,PM_PLACES_RAIL,452,PLACES_RAIL_Y-2,18,PLACES_TRAVEL+38);
        char pos[48];
        snprintf(pos,sizeof pos,"%d - %d of %d",l->place_top+1,l->place_top+PLACES_ROWS,b->count);
        pm_button(m,c,PM_PLACES_PREV,182,347,67,26,"Up",0,10);
        pm_label(c,324,347,pos,10,135,1,PM_FAINT);
        pm_button(m,c,PM_PLACES_NEXT,399,347,67,26,"Down",0,10);
    } else {
        pm_item_prices(c,id);
    }
}
static void pm_item_footer(PauseMenu *m,GuideCanvas *c) {
    int shown=m->items.places,short_card=shown && !m->items.place_max,hot=m->hover==PM_PLACES;
    int center=361,y=391;
    gd_rule(c,244,372,222);
    pm_panel(c,256,y-15,210,31,hot);
    pm_zone(m,PM_PLACES,256,y-15,210,31);
    const char *cue=shown?"Hide locations":"Locations (Spoiler)";
    int icons=m->type<0?44:20;
    int first=center-(icons+6+gd_measure(cue,10))/2;
    char line[80];
    if(m->type<0) {
        gk_mouse_icon(c,first+7,y,1,0);
        gd_key(c,first+31,y,"L",23,17,0);
        snprintf(line,sizeof line,"%s selects    R sorts",pm_keys(m->type).confirm);
        pm_label(c,134,385,line,10,226,1,PM_PAPER);
        pm_label(c,134,400,short_card?"Left / right changes type":shown?"Left / right type    Q / E scroll":"Left / right type    Q / E page",10,226,1,PM_FAINT);
    } else {
        GuidePad pad=guide_layout(m->type);
        gd_face(c,&pad,first+10,y,pad_south_confirm(m->type)?SDL_CONTROLLER_BUTTON_A:SDL_CONTROLLER_BUTTON_B,9,0);
        snprintf(line,sizeof line,"Up / down selects    %s sorts",pm_keys(m->type).detail);
        pm_label(c,134,385,line,10,226,1,PM_PAPER);
        snprintf(line,sizeof line,"Left / right type    %s / %s %s",pad.lb,pad.rb,shown?"scroll":"page");
        pm_label(c,134,400,short_card?"Left / right changes type":line,10,226,1,PM_FAINT);
    }
    pm_label(c,first+icons+6,y,cue,10,148,0,hot?PM_IVORY:PM_GOLD);
}
