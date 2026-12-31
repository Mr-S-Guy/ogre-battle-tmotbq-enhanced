// HD50d. Read-only reference for the US SNES item table. No inventory access.
#pragma once
#include "res/dialogue.h"
#include "item_art.h"
#include "item_equipment.h"
#include "item_effects.h"

enum { ITEM_COUNT=200, ITEM_ROWS=9, ITEM_SORT_SELL=2, ITEM_SORT_STAT=3 };
typedef struct {
    int ids[ITEM_COUNT], count, selected, focus, top, filter, sort;
    // Location hints are an explicit opt-in for this visit to Items.
    int places,place_top,place_max,over_card;
    float place_wheel;
} ItemList;
static const char *const item_groups[]={"All items","Equipment","Weapons","Accessories","Armor","Usable","Treasures"};
static const char *const item_orders[]={"Name","Game ID","Sell price","STR","INT","Physical","Fire","Cold","Lightning","Black","White"};
static char item_titles[ITEM_COUNT+1][48],item_codes[ITEM_COUNT+1][18];

// Short inventory labels are strings at pointers in bank 07. Ignore the
// trailing glyph. Actual symbol selection uses a different table.
static void item_labels(void) {
    static const uint8_t *loaded;
    if(loaded==g_rom && item_titles[1][0])return;
    for(int id=1;id<=ITEM_COUNT;id++) {
        unsigned p=0x38000+(book_word(0x3bd44+2*id)&0x7fff);
        int n=0;
        for(;n<16;n++) {
            unsigned ch=book_byte(p+n);
            if(ch<32 || ch>126)break;
            item_codes[id][n]=(char)ch;
        }
        while(n && item_codes[id][n-1]==' ')n--;
        item_codes[id][n]=0;
        if(!n)snprintf(item_codes[id],sizeof item_codes[id],"Item %d",id);
        snprintf(item_titles[id],sizeof item_titles[id],"%s",item_codes[id]);
    }
    loaded=g_rom;
    // Take only the name from help block 148. Its descriptions sometimes
    // disagree with battle calculations, even about the sign of a modifier.
    char *tsv=NULL,err[96];
    size_t len=0;
    if(!g_rom || dialogue_decode(g_rom,g_rom_size,148,&tsv,&len,err,sizeof err)!=0)return;
    for(char *row=tsv,*end;row && *row;row=end) {
        end=strchr(row,'\n');
        if(end)*end++=0;
        char *s;
        long id=strtol(row,&s,10);
        if(id<1 || id>ITEM_COUNT || s[0]!='\t' || s[1]!='"')continue;
        s+=2;
        int n=0;
        while(s[n]>=32 && s[n]<127 && s[n]!='"' && s[n]!='{' && n<47)n++;
        if(n)snprintf(item_titles[id],sizeof item_titles[id],"%.*s",n,s);
    }
    free(tsv);
}

static int item_stat(int id,int stat) {
    // Eight signed columns at 07:C7A3..CAC9, each preceded by a zero slot.
    if(id<1 || id>100 || stat<0 || stat>=8)return 0;
    int v=book_byte(0x3c7a2+101*stat+id);
    return v>=128?v-256:v;
}
static int item_group(int id) {
    return id<=50?2:id<=70?3:id<=100?4:item_usable(id)?5:6;
}
static int item_before(int a,int b,int sort) {
    if(sort==1)return a<b;
    if(sort>=ITEM_SORT_STAT && (a<=100)!=(b<=100))return a<=100;
    if(sort>=ITEM_SORT_SELL) {
        int diff=sort==ITEM_SORT_SELL?item_sell_price(a)-item_sell_price(b):
            item_stat(a,sort-ITEM_SORT_STAT)-item_stat(b,sort-ITEM_SORT_STAT);
        if(diff)return diff>0;
    }
    int cmp=SDL_strcasecmp(item_titles[a],item_titles[b]);
    return cmp?cmp<0:a<b;
}
static void item_build(ItemList *l) {
    if(l->filter>=5 && l->sort>=ITEM_SORT_STAT)l->sort=0;
    l->count=l->top=l->selected=0;
    l->focus=-1;
    for(int id=1;id<=ITEM_COUNT;id++) {
        if(l->filter && !(l->filter==1 && id<=100) && l->filter!=item_group(id))continue;
        int j=l->count++;
        while(j>0 && item_before(id,l->ids[j-1],l->sort)) {
            l->ids[j]=l->ids[j-1];
            j--;
        }
        l->ids[j]=id;
    }
}

// Stage-specific interactions. Offers depend on story flags and choices.
// Names and requirements are keyed to the original US event programs.
static const char *item_story_text(int id) {
    switch(id) {
    case 4:case 20:case 23:case 37:
        return "Collect Zepyulos, Euros, Notos and Boleas to claim the FireSeal. You keep all four.";
    case 7:return "Opens Chaos Gates. Adds 1 to ending score. Recruiting Galf costs it, 15 rep and 25 Lord ALI.";
    case 101:return "In Diaspola, trade the Golden Beehive before victory. Return after victory and trade the cake for Pearl. Refusing costs 2 reputation.";
    case 103:case 141:case 144:
        return "Show the Gem of Doun to get the Olden Orb (Old Orb). Show both to obtain the Gem of Truth and gain 5 reputation. Trade all three items for the Tablet of Yaru.";
    case 109:return "Accept the pirate's job at Fort Allamoot below 56 reputation. This costs 3 reputation. Trading the map for The Saga costs another 3.";
    case 110:return "The reward for trading Mulmy's Map. Accepting the job and delivering the map cost 3 reputation each.";
    case 111:return "Choose 10,000 Goth, an Undead Staff or a Stone of Dragos. Refusing all three offers costs 5 reputation.";
    case 114:return "Invite Canopus to join. Accepting gives 3 reputation. Declining costs 5. Either choice spends the wing.";
    case 116:return "Also called Quicksilver. Trade it for the Gem of Doun and gain 5 reputation.";
    case 118:return "Trade the fur for the Amatsu Statue, then trade the statue for Mulmy's Map.";
    case 119:return "Palma Nova offers up to 5,000 Goth. Zolmstein pays up to 50,000 at a cost of 3 reputation. In Mogand, take 50,000 with no penalty or 100,000 and lose 2 reputation.";
    case 121:return "Called Statue of Sodoh in Allamoot. Trade for the Golden Goblet and lose 3 reputation. Below 46 reputation, a buyer offers up to 200,000 Goth. It can also be confiscated.";
    case 122:return "Trade the goblet for Zebra Fur. The fur can then be exchanged for the Amatsu Statue.";
    case 124:return "Trade the statue for Mulmy's Map. The map can then be exchanged for The Saga.";
    case 126:return "Trade the bough for a Glass Pumpkin. With reputation below 41, you may also recruit Deneb at a cost of 5 reputation.";
    case 127:return "Trade the censer for a Sentoul Demon. The demon can be traded for Goth or a class-change item.";
    case 129:return "After clearing Fort Allamoot, a buyer in Heskalansa offers 10,000 Goth. Refuse twice for an offer of 200,000 Goth.";
    case 133:return "Also called the Fire Crest. Collect Zepyulos, Euros, Notos and Boleas, then claim it after clearing Shiguld. You keep the weapons.";
    case 134:return "Below 65 reputation, you need this key to recruit Tristan. Recruiting him takes the key if you have it and gives 5 reputation.";
    case 137:return "At Somyul in Diaspola, meet the trader with 45+ reputation and 55+ Lord ALI. Trade before victory for a Sentoul Demon and 3 reputation. This opens the Pearl trade.";
    case 139:return "Trade the tome for a Full Moon Stone, which adds a Tigerman to a unit.";
    case 140:return "Sell for up to 80,000 Goth before clearing Shiguld, or trade it for an Undead Ring afterward. Refusing the ring costs 3 reputation.";
    case 142:return "Enables the search for the twelve Zodiac stones. Eleven check for the tablet directly. For Pearl, trade a Ginger Cake. You keep the tablet.";
    case 143:return "Trade the book for an Undead Ring. The ring can turn a Sorcerer into a Lich or a Tiamat into a Zombie Dragon.";
    case 184:return "Needed to recruit Slust, Fenril and Fogel. Each checks for at least 70 Lord ALI and 60 reputation. Also used to obtain the Bell of Light and a Royal Crown.";
    case 185:return "Wake Saradin at the correct statue. A replica leaves the bell intact. Recruiting him gives 5 reputation. Refusing costs 5. Either choice spends the bell.";
    case 186:case 187:
        return "Adds 1 to the ending score while held. Several endings require the Grail, Mystic Armband and Brunhild together.";
    case 200:return "Does not count as any of the twelve Zodiac stones. It gives no point toward the ending score.";
    default:
        if(id>=188 && id<=199)return "One of twelve Zodiac stones. Adds 1 to the ending score while held. You can give up the full set for 99 Royal Crowns that turn Amazons into Princesses.";
        return NULL;
    }
}

// The normal card explains effects. Source names, exchanges and locations
// from the original story notes belong to the separate spoiler view.
static const char *item_card_text(int id) {
    switch(id) {
    case 4: case 20: case 23: case 37:return "One of four weapons in a set. You can complete the set while they are equipped.";
    case 101:return "A gift you can exchange for a Zodiac stone.";
    case 103: case 141: case 144:return "One of three treasures needed to begin the search for the Zodiac stones.";
    case 109:return "Part of a treasure hunt. Taking the job and handing over the map each cost 3 reputation.";
    case 110:return "A keepsake from a treasure hunt. It gives no point toward the ending score.";
    case 111:return "Exchange it for Goth or a class-change item. Turning down all three offers costs 5 reputation.";
    case 116:return "Also called Quicksilver. Trading it earns a quest item and 5 reputation.";
    case 118: case 122: case 124:return "Part of a series of trades. Selling it ends that chain unless you find another copy.";
    case 119:return "Several buyers make offers. Holding out for a higher price can cost reputation.";
    case 121:return "Also called the Statue of Sodoh. You can trade it for another treasure or sell it. It can also be confiscated.";
    case 126:return "A gift used in a trade. If your reputation is below 41, you may also recruit Deneb at a cost of 5 reputation.";
    case 127:return "Trade it for an item you can exchange for Goth or a class change.";
    case 129:return "A buyer makes three offers. You can receive up to 200,000 Goth.";
    case 133:return "Also called the Fire Crest. It gives no point toward the ending score.";
    case 137:return "A trade earns 3 reputation and unlocks a later event.";
    case 139:return "Trade it for an item that adds a Tigerman to a unit.";
    case 140:return "You can sell it to a buyer for up to 80,000 Goth or exchange it for a class-change item.";
    case 142:return "Helps you collect the twelve Zodiac stones. You keep the tablet.";
    case 143:return "Trade it for a class-change item for a Sorcerer or Tiamat.";
    case 184:return "Needed to recruit Slust, Fenril and Fogel. Each checks for at least 70 Lord ALI and 60 reputation.";
    default:
        if(id>=188 && id<=199)return "One of twelve Zodiac stones. Adds 1 to the ending score while held. Trading away the set gives up those points.";
        return item_story_text(id);
    }
}
