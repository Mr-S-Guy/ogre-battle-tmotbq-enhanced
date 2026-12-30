// March of the Black Queen (US). The guide is a read-only client of the
// installed tables. All addresses are LoROM file offsets unless noted.
#pragma once

static unsigned book_byte(unsigned off) {
    return g_rom && off<g_rom_size ? g_rom[off] : 0;
}
static int book_word(unsigned off) {
    return book_byte(off)+256*book_byte(off+1);
}
static int class_base(int id) {
    int base=id>101 ? (int)book_byte(0x1ead4+id-102) : id;
    return base>=1 && base<=101 ? base : 1;
}
static int class_fit(int id) { return book_byte(0x1f63b+class_base(id)); }
static int class_ali(int id) { return book_byte(0x1f412+class_base(id)); }

// 03:842F..8524. Each member receives a separate adjustment to each
// battle stat. The gap is between effective classes (not character ALI).
// Raw template indices belong only in the starting-stat tables.
static int book_can_lead(int id) {
    return id>=1 && id<=81 && book_byte(0x17f92+class_base(id));
}
static int book_step(int leader,int member,int gap) {
    int diff=leader-member-gap;
    int step=diff < -30 ? -3 : diff>=30 ? 4 : (diff+30)/10-2;
    return member+step<0 ? -member : step;
}
typedef struct {int lead,member,gap,str,agi,intel;} BookPair;
static BookPair book_pair(int id,int picked) {
    // Offer illustrative pairings until the player chooses a leader.
    // On a pinned leader card the member is a second character of
    // the same class. The leader never gets its own stat adjustment.
    int lead=picked,member=id;
    if(!book_can_lead(lead)) {
        if(book_can_lead(id))lead=id;
        else if(id>=37 && id<=39)lead=17;
        else if(id>=48 && id<=57)lead=16;
        else if((id>=44 && id<=47) || (id>=74 && id<=77))lead=14;
        else lead=2;
    }
    if(!picked && lead==member)
        member=(lead==13 || lead==14)?44:(lead==15 || lead==16)?48:
               (lead==17 || lead==18)?37:1;
    int gap=abs(class_fit(lead)-class_fit(member));
    return (BookPair){lead,member,gap,
        book_step(book_byte(0x1f0ef+lead),book_byte(0x1f0ef+member),gap),
        book_step(book_byte(0x1f1d1+lead),book_byte(0x1f1d1+member),gap),
        book_step(book_byte(0x1f2b3+lead),book_byte(0x1f2b3+member),gap)};
}

static char book_names[126][32], book_titles[126][32], book_attacks[256][32];
static void book_labels(void) {
    if (*book_names[1]) return;
    for (int i=1;i<=125;i++) snprintf(book_names[i],32,"Class %d",i);
    for (int pass=0;pass<2;pass++) {
        char path[1280],buf[512],word[31]; int id;
        snprintf(path,sizeof path,"%s/tables/%s.tsv",paths_pack(),pass?"names":"classes");
        FILE *f=fopen(path,"rb");
        if(!f) continue;
        while(fgets(buf,sizeof buf,f)) {
            if(sscanf(buf,"%d\t%30[^\t\r\n]",&id,word)!=2) continue;
            if (pass) {
                if (id>=1651 && id<=1694) snprintf(book_titles[id-1569],32,"%s",word);
            } else if (id>=1 && id<=125) snprintf(book_names[id],32,"%s",word);
        }
        fclose(f);
    }
    char path[1280],buf[256],word[31];int code;
    snprintf(path,sizeof path,"%s/tables/attack_names.tsv",paths_pack());
    FILE *attacks=fopen(path,"rb");
    if(attacks) {
        while(fgets(buf,sizeof buf,attacks))
            if(sscanf(buf,"%*d\t%d\t%30[^\t\r\n]",&code,word)==2 && (unsigned)code<256)
                snprintf(book_attacks[code],32,"%s",word);
        fclose(attacks);
    }
    // Expand ambiguous short labels and the dragon glyph for the index.
    static const struct {int id;const char *label;} long_names[]={
        {7,"SAMURAI MASTER"},{9,"NINJA MASTER"},{14,"BEAST MASTER"},
        {16,"DRAGON MASTER"},{18,"DOLL MASTER"},{31,"BEASTMAN / DAY"},
        {32,"VAMPYRE"},{33,"COFFIN"},{35,"PUMPKIN HEAD"},{38,"ROCK GOLEM"},
        {39,"IRON GOLEM"},{41,"ICE GIANT"},{43,"FIRE GIANT"},
        {49,"RED DRAGON I"},{50,"SILVER DRAGON"},{51,"BLACK DRAGON"},
        {52,"RED DRAGON II"},{53,"SALAMANDER"},{54,"GOLD DRAGON"},
        {55,"PLATINUM DRAGON"},{57,"ZOMBIE DRAGON"},{73,"SYLPH"},{75,"COCKATRICE"},
        {78,"LORD / IAINUKI"},{79,"LORD / PHANTOM"},{80,"LORD / ICECLOUD"},
        {81,"LORD / THUNDER"},{119,"DOLL MASTER"},{122,"NINJA MASTER"}
    };
    for (size_t i=0;i<SDL_arraysize(long_names);i++)
        snprintf(book_names[long_names[i].id],32,"%s",long_names[i].label);
}

#include "battle_pose.h"
#include "res/lzblock.h"

// Reassemble the standing battle objects in OAM priority order. Neither
// the current battle's VRAM nor its dynamic palette slots are modified.
static int book_pose(int id,uint8_t px[128][128]) {
    unsigned sheet=book_byte(0xe357+class_base(id));
    if(sheet==37 && (g_wram[0xf620]&1)) sheet=38;
    if(sheet>=SDL_arraysize(pose_layout) || !g_rom)return 0;
    size_t len=0;
    char err[128];
    // The final enemy occupies three roster entries. Its assembled
    // battle graphics come from the dedicated block at 1A:EEF7.
    LzRef source={.master=(int)sheet,.audio=-1};
    if(sheet>=40 && sheet<=42)source=(LzRef){.master=-1,.offset=0xd6ef7,.audio=-1};
    uint8_t *tiles=lzblock_load(g_rom,g_rom_size,source,NULL,&len,NULL,err,sizeof err);
    if(!tiles)return 0;
    for(int k=pose_layout[sheet].count-1;k>=0;k--) {
        int i=pose_layout[sheet].first+k;
        int size=pose_parts[i].size;
        for(int v=0;v<size;v++)for(int u=0;u<size;u++) {
            unsigned tile=pose_parts[i].tile+16*(v/8)+u/8;
            unsigned off=32*tile+2*(v%8);
            if(off+17>=len){free(tiles);return 0;}
            int index=0;
            for(int plane=0;plane<4;plane++)
                index|=((tiles[off+(plane/2)*16+plane%2]>>(7-u%8))&1)<<plane;
            if(index)px[pose_parts[i].y+v][pose_parts[i].x+u]=index;
        }
    }
    free(tiles);
    return 1;
}
static int book_color(int id,int index) {
    if(id>=78 && id<=79)id=78+(g_wram[0xf620]&1);
    int desc=book_word(0xe523+2*(id-1));
    return index==1?0x842:index==15?0x7fff:index>=12?
        book_word(0x25eed+(desc&31)*6+(index-12)*2):
        book_word(0x25dad+((desc>>(index<7?10:5))&31)*10+((index-2)%5)*2);
}
// This small class cache only stores the installed pose indices. Reapply
// the palette on each draw and discriminate the two Lord appearances.
typedef struct {
    const uint8_t *rom;
    int id,gender,left,top,w,h;
    uint8_t px[128][128];
} BookPortrait;
static const BookPortrait *book_portrait(int id) {
    static BookPortrait entries[12];
    static unsigned next;
    if(!g_rom || id<1 || id>125)return NULL;
    int gender=g_wram[0xf620]&1;
    for(size_t i=0;i<SDL_arraysize(entries);i++) {
        const BookPortrait *a=&entries[i];
        if(a->rom==g_rom && a->id==id && a->gender==gender)return a;
    }
    BookPortrait *a=&entries[next++%SDL_arraysize(entries)];
    memset(a,0,sizeof *a);
    if(!book_pose(id,a->px))return NULL;
    int left=128,right=-1,top=128,bottom=-1;
    for(int v=0;v<128;v++)for(int u=0;u<128;u++)if(a->px[v][u]){
        if(u<left)left=u;
        if(u>right)right=u;
        if(v<top)top=v;
        if(v>bottom)bottom=v;
    }
    if(right<0)return NULL;
    a->rom=g_rom;a->id=id;a->gender=gender;a->left=left;a->top=top;
    a->w=right-left+1;a->h=bottom-top+1;
    return a;
}
static int book_icon(GuideCanvas *c,int id,int x,int y,int box) {
    const BookPortrait *a=book_portrait(id);
    if(!a || box<1)return 0;
    int span=a->w>a->h?a->w:a->h,scale=box/span;
    // Preserve integer magnification for the large card. Only reduce
    // poses that exceed the slot, with nearest sampling on both axes.
    int w=scale?a->w*scale:(a->w*box+span/2)/span;
    int h=scale?a->h*scale:(a->h*box+span/2)/span;
    if(!w || !h)return 0;
    x+=(box-w)/2;y+=(box-h)/2;
    uint32_t pal[16];
    for(int i=1;i<16;i++){
        int color=book_color(id,i);
        unsigned rgb=((color&31)<<16)|(((color>>5)&31)<<8)|((color>>10)&31);
        pal[i]=0xff000000u|(rgb<<3)|((rgb>>2)&0x070707);
    }
    for(int v=0;v<h;v++){
        int row=a->top+(2*v+1)*a->h/(2*h);
        for(int u=0;u<w;u++){
            int k=a->px[row][a->left+(2*u+1)*a->w/(2*w)];
            if(k)gd_dot(c,x+u,y+v,pal[k]);
        }
    }
    return 1;
}
typedef struct {int from,to;const char *item;} BookItem;
// 06:97A2 through 06:981E check the source class before consuming an item.
static const BookItem book_items[]={
    {14,15,"Stone of Dragos"},{20,21,"Undead Staff"},{21,22,"Undead Ring"},
    {56,57,"Undead Ring"},{2,32,"Blood Kiss"},{5,32,"Blood Kiss"},
    {10,34,"Royal Crown"},{35,36,"Rotten Pumpkin"}
};
static int book_targets(int id,int *ids) {
    int base=class_base(id),n=0;
    int p=0x40000+book_word(0x4ad4c+2*(base-1));
    while(p>=0x4ae16 && p<0x4aed4 && n<8) {
        int v=book_byte(p++);
        if (!v || v>77) break;
        ids[n++]=v;
    }
    for (size_t i=0;i<SDL_arraysize(book_items) && n<8;i++)
        if (book_items[i].from==base) ids[n++]=book_items[i].to;
    if (id==32 && n<8) ids[n++]=33;
    if (id==33 && n<8) ids[n++]=32;
    return n;
}
static const char *book_item(int id) {
    for (size_t i=0;i<SDL_arraysize(book_items);i++)
        if (book_items[i].to==id) return book_items[i].item;
    return NULL;
}
static int book_parent(int id) {
    // A representative route into the selected class. Outgoing links
    // include every legal return path in the installed class-change table.
    if (id==1 || id==10 || id==27 || id==33 || id==58) return 0;
    for(int i=1;i<=77;i++) {
        int targets[8], n=book_targets(i,targets);
        for (int j=0;j<n;j++) if (targets[j]==id && i<id) return i;
    }
    return 0;
}
static const char *book_origin(int id,char buf[112]) {
    if (id>=102) {
        snprintf(buf,112,"Special unit. Uses %s rules.",book_names[class_base(id)]);
        return buf;
    }
    if (id>=82) return "Story class. No standard promotion into it.";
    if (id>=78) return "Starting class set by the opening answers.";
    switch (id) {
    case 1: return "Base class. A Knight can recruit Fighters.";
    case 10: return "Base class. Valkyries recruit Amazons.";
    case 29: return "Recruit with a Vampyre. Beastman by day.";
    case 30: return "Night form. Becomes a Beastman by day.";
    case 31: return "Day form of a Werewolf or Tigerman.";
    case 32: return "Use Blood Kiss on a Knight or Evil One.";
    case 33: return "Day form of a Vampyre. Changes at night.";
    case 35: return "Use Rotten Pumpkin to become Halloween.";
    case 37: return "Recruit with a Dollmage. No upgrades.";
    case 38: return "Recruit with Doll Master. Separate species.";
    case 39: return "No standard golem promotion path.";
    case 58: case 60: return "Recruit with a Sorcerer. No promotion.";
    case 59: case 61: return "Recruit with a Lich. Separate undead class.";
    }
    int parent=book_parent(id);
    if (!parent) {
        for(int leader=1;leader<=77;leader++) {
            int p=0x40000+book_word(0x4abc2+2*(leader-1));
            while(p>=0x4ac92 && p<0x4ad4c && book_byte(p)) {
                if((int)book_byte(p++)==id) {
                    snprintf(buf,112,"Can be recruited by %s.",book_names[leader]);return buf;
                }
            }
        }
        return "No standard promotion into this class.";
    }
    if (book_item(id)) snprintf(buf,112,"Use %s on %s.",book_item(id),book_names[parent]);
    else snprintf(buf,112,"Change from %s in Edit Units.",book_names[parent]);
    return buf;
}

// US game routines 00:83A7, 05:872F/8743/879F, 05:B311/A78A,
// 04:D61B, 06:9A63/A8F1 and the installed event scripts. These are
// authored explanations. Knight and Zeltenia use the US class and town
// tables. The three party members and their individual ALI are examples.
enum { BOOK_TEXT,BOOK_HEAD,BOOK_NOTE,BOOK_GAIN,BOOK_LOSS,BOOK_TABLE,BOOK_WARN,
       BOOK_MORE,BOOK_PLACES,BOOK_PARTY,BOOK_MATCH,BOOK_KILL_GAIN,BOOK_KILL_LOSS };
typedef struct { const char *text; int style; } BookLine;
// Three rows make one illustration. They share the regular scroll range,
// so a mouse wheel, a stick and a scrollbar drag all reveal the same guide.
#define BOOK_FIG(kind) {"",kind},{"",BOOK_MORE},{"",BOOK_MORE}
static const BookLine handbook[]={
    {"Reputation and alignment",BOOK_HEAD},
    {"Reputation measures public support for your army.",BOOK_TEXT},
    {"It starts at 50 and stays between 0 and 100.",BOOK_TEXT},
    {"Each character has an alignment (ALI) from 0 to 100.",BOOK_TEXT},
    {"It affects promotions and town liberation.",BOOK_TEXT},
    {"Liberating a town",BOOK_HEAD},
    BOOK_FIG(BOOK_PLACES),
    {"Choose a unit with high average ALI. Look for a",BOOK_TEXT},
    {"leader whose class compatibility is close to the",BOOK_TEXT},
    {"town's value. A smaller gap gives a better score.",BOOK_TEXT},
    {"On a battlefield, use Town preview to compare",BOOK_TEXT},
    {"your units before sending one to a town.",BOOK_TEXT},
    {"Losing a town or temple costs 5 reputation.",BOOK_LOSS},
    {"Finishing a stage quickly can earn up to 5.",BOOK_GAIN},
    {"Where to find the numbers",BOOK_HEAD},
    {"Unit alignment",BOOK_WARN},
    {"Open Edit Units, then View Status. Select each",BOOK_TEXT},
    {"member. On the right side of the stat block, read",BOOK_TEXT},
    {"Ali between Cha and Luk. Use this current value.",BOOK_TEXT},
    {"Leader compatibility",BOOK_WARN},
    {"Find the class under the leader's name. Look it up",BOOK_TEXT},
    {"in Esc / Classes. Read Compatibility below Base ALI,",BOOK_TEXT},
    {"to the right of the class picture.",BOOK_TEXT},
    {"Town morale and compatibility",BOOK_WARN},
    {"Select a town on the battlefield. Below population,",BOOK_TEXT},
    {"morale reads LOW, MID or HIGH. The heart below it",BOOK_TEXT},
    {"compares the town with your Lord. Find both exact",BOOK_TEXT},
    {"values in Esc / Reputation / Town preview.",BOOK_GAIN},
    {"Example of a Knight entering Zeltenia",BOOK_HEAD},
    {"1. Find the unit's average ALI",BOOK_WARN},
    {"Add each character's current ALI, including the",BOOK_TEXT},
    {"leader. Count each member once. Skip empty slots.",BOOK_TEXT},
    BOOK_FIG(BOOK_PARTY),
    {"81 + 90 + 74 = 245 total ALI",BOOK_GAIN},
    {"Divide by 3 members. Drop the remainder of 2.",BOOK_TEXT},
    {"245 / 3 = 81 average ALI",BOOK_GAIN},
    {"2. Find the compatibility gap",BOOK_WARN},
    {"Compare the leader's class with the town. For this",BOOK_TEXT},
    {"step, ignore the other members and everyone's ALI.",BOOK_TEXT},
    BOOK_FIG(BOOK_MATCH),
    {"Subtract the smaller number from the larger one.",BOOK_TEXT},
    {"70 - 55 = 15 points of difference",BOOK_GAIN},
    {"A perfect match costs nothing. A gap of 15 takes",BOOK_TEXT},
    {"15 points off the unit's score.",BOOK_TEXT},
    {"3. Subtract the gap and town morale",BOOK_WARN},
    {"Zeltenia has 45 morale. Start with average ALI.",BOOK_TEXT},
    {"81 average - 15 gap - 45 morale = 21",BOOK_GAIN},
    {"4. Convert the score to reputation",BOOK_WARN},
    {"Divide by 20. Drop the fraction, even for negative",BOOK_TEXT},
    {"numbers. A score from -19 to 19 causes no change.",BOOK_TEXT},
    {"21 / 20 = 1.05. Gain 1 reputation.",BOOK_GAIN},
    {"Keep the same class and town but change the ALI.",BOOK_TEXT},
    {"60 - 15 - 45 = 0. No change.",BOOK_NOTE},
    {"35 - 15 - 45 = -25. Lose 1 reputation.",BOOK_LOSS},
    {"Cards and story events apply separately.",BOOK_NOTE},
    {"How characters gain and lose ALI",BOOK_HEAD},
    {"For an ordinary kill, subtract the killer's level",BOOK_TEXT},
    {"from the enemy's level. A stronger enemy helps.",BOOK_TEXT},
    {"Next, subtract the enemy class's base ALI from",BOOK_TEXT},
    {"the killer's current ALI. Look up that gap below.",BOOK_TEXT},
    {"ALI gap|Change|ALI gap|Change",BOOK_TABLE},
    {"Below -20|-3|0 to 9|0",BOOK_TABLE},
    {"-20 to -11|-2|10 to 19|+1",BOOK_TABLE},
    {"-10 to -1|-1|20 to 29|+2",BOOK_TABLE},
    {"||30 or more|+3",BOOK_TABLE},
    {"Add the change to the level difference. Apply the",BOOK_TEXT},
    {"result to the killer's ALI, within 0 to 100.",BOOK_TEXT},
    {"Tarot kills skip this personal adjustment.",BOOK_TEXT},
    {"Two examples of finishing blows",BOOK_HEAD},
    {"Fighter defeats Mage",BOOK_WARN},
    BOOK_FIG(BOOK_KILL_GAIN),
    {"Level difference +2. An ALI gap of 35 adds 3.",BOOK_TEXT},
    {"The Fighter gains 5 ALI.",BOOK_GAIN},
    {"Fighter defeats Rock Golem",BOOK_WARN},
    BOOK_FIG(BOOK_KILL_LOSS),
    {"Level difference -4. An ALI gap of -15 costs 2.",BOOK_TEXT},
    {"The Fighter loses 6 ALI.",BOOK_LOSS},
    {"Cards and items",BOOK_HEAD},
    {"These effects apply when you draw a card at a town.",BOOK_TEXT},
    {"They are separate from the liberation score.",BOOK_TEXT},
    {"Lovers or Temperance gives 2 reputation.",BOOK_GAIN},
    {"Death costs 2 reputation. Devil costs 1.",BOOK_LOSS},
    {"Fortune raises or lowers reputation by 1, 2 or 3.",BOOK_TEXT},
    {"Priestess gives 1 ALI. Hierophant gives 2.",BOOK_GAIN},
    {"Tower costs 2 ALI.",BOOK_LOSS},
    {"Those ALI changes affect the liberating unit.",BOOK_TEXT},
    {"The ALI. item raises one character's ALI by 5 to 10.",BOOK_TEXT},
    {"Time and stage completion",BOOK_HEAD},
    {"Each new day past the limit costs 1 reputation.",BOOK_TEXT},
    {"On a cleared stage, every new day costs 1.",BOOK_TEXT},
    {"At victory the game checks each friendly town",BOOK_TEXT},
    {"and HQ. Subtract the compatibility gap with the",BOOK_TEXT},
    {"Lord from 100 for each location. Average the results,",BOOK_TEXT},
    {"round down, divide by 20 and round down again.",BOOK_TEXT},
    {"Add the day limit and subtract the days used.",BOOK_TEXT},
    {"The bonus caps at 5. The US game also awards 5",BOOK_TEXT},
    {"if the total is negative. Daily penalties still apply.",BOOK_TEXT},
    {"Why the preview can look surprising",BOOK_HEAD},
    {"The US game adds ALI in formation order. When the",BOOK_TEXT},
    {"running total reaches 256, the game can read a",BOOK_TEXT},
    {"different value for the next member. Town preview",BOOK_TEXT},
    {"shows the values the game actually counted.",BOOK_TEXT},
    {"For example, four members at 65 already total 260.",BOOK_TEXT},
    {"If the fifth lookup returns 0, the average is 52.",BOOK_TEXT},
    {"A score below -128 wraps up by 256 before division.",BOOK_TEXT},
    {"The town preview follows these game calculations.",BOOK_TEXT},
    {"Story choices",BOOK_HEAD},
    {"Events can change both reputation and the Lord's",BOOK_TEXT},
    {"ALI separately, even after a neutral liberation.",BOOK_TEXT},
    {"Spoiler warning",BOOK_WARN},
    {"The optional example reveals a recruitment choice.",BOOK_TEXT}
};
#undef BOOK_FIG
enum { BOOK_STEP=22, BOOK_VIEW=12, BOOK_END=(SDL_arraysize(handbook)-BOOK_VIEW)*BOOK_STEP };
