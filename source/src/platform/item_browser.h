// A read-only companion to Classes. Use its outline font, colors, list
// geometry, scroll thumb, and input-specific footer.
#pragma once
static void pm_item_money(char *dst,size_t cap,int v) {
    if(v>=1000)snprintf(dst,cap,"%d,%03d",v/1000,v%1000);
    else snprintf(dst,cap,"%d",v);
}
static void pm_item_note(GuideCanvas *c,int y,int h,const char *text,int max_lines) {
    char line[112];
    for(int i=0;i<max_lines && *text;i++,y+=h+6) {
        size_t n=0,stop=0;
        while(text[n] && n+1<sizeof line) {
            if(text[n]==' ')stop=n;
            line[n]=text[n];n++;
            line[n]=0;
            if(gd_measure(line,h)>274) {if(stop)n=stop;break;}
        }
        line[n]=0;
        pm_label(c,187,y,line,h,274,0,PM_PAPER);
        text+=n;
        while(*text==' ')text++;
    }
}
static void pm_item_gear(GuideCanvas *c,int id) {
    const char *const stats[]={"Strength","Intelligence","Physical","Fire","Cold","Lightning","Black","White"};
    const char *effect=item_equipment_text(id),*quest=item_card_text(id);
    for(int i=0;i<8;i++) {
        int x=i%2?329:187,y=i<2?148:194+((i-2)/2)*20;
        int n=item_stat(id,i);
        char val[16];
        if(n)snprintf(val,sizeof val,"%+d",n);else snprintf(val,sizeof val,"0");
        pm_label(c,x,y,stats[i],11,93,0,PM_PAPER);
        pm_label(c,x+110,y,val,12,36,1,n>0?0xfface9bd:n<0?0xffffb099:PM_FAINT);
    }
    gd_rule(c,324,162,138);
    pm_label(c,324,175,"Resistance changes",11,274,1,PM_GOLD);
    gd_rule(c,324,247,138);
    if(!effect)effect="Weapon element stays the same.";
    pm_item_note(c,262,10,effect,2);
    if(quest)pm_item_note(c,288,10,quest,3);
    else {
        int defense=0;
        for(int stat=2;stat<8;stat++)defense|=item_stat(id,stat)!=0;
        pm_item_note(c,288,10,defense?
            "Higher resistance reduces damage of that type. Lower resistance increases it.":
            "Changes apply while equipped. Each character can equip one item at a time.",3);
    }
}
static void pm_item_prices(GuideCanvas *c,int id) {
    int buy=item_buy_price(id),sell=item_sell_price(id);
    char a[20],b[20],s[96];
    pm_item_money(a,sizeof a,buy);
    pm_item_money(b,sizeof b,sell);
    const char *shop="Buy";
    if(buy>=0)snprintf(s,sizeof s,"%s %s  /  Sell %s Goth",shop,a,b);
    else snprintf(s,sizeof s,"Sell for %s Goth",b);
    gd_rule(c,324,334,138);
    pm_label(c,324,351,s,gd_measure(s,11)>274?10:11,274,1,PM_IVORY);
}
#include "item_locations.h"
static void pm_items(PauseMenu *m,GuideCanvas *c) {
    ItemList *l=&m->items;
    // Some development checks paint each page without first entering it.
    if(!l->count){item_labels();item_build(l);}
    int id=l->ids[l->selected];
    char buf[128];
    pm_header(m,c,"Items");
    snprintf(buf,sizeof buf,"Type / %s",item_groups[l->filter]);
    pm_button(m,c,PM_CATEGORY,16,33,141,25,buf,0,10);
    snprintf(buf,sizeof buf,"Sort / %s",item_orders[l->sort]);
    pm_button(m,c,PM_ORDER,274,33,127,25,buf,0,10);
    for(int k=0;k<ITEM_ROWS && l->top+k<l->count;k++) {
        int n=l->top+k,v=l->ids[n],y=82+30*k;
        int on=l->selected==n;
        if(on || m->hover==k || n==l->focus)pm_panel(c,14,y-14,143,28,on);
        if(!on && n==l->focus)
            for(int col=0;col<6;col++)gd_rect(c,19+col,y-5+col,1,11-2*col,PM_IVORY);
        if(on)gd_gem(c,21,y,3);
        const char *title=v==91?"Royal Crown (helm)":v==155?"Royal Crown (use)":item_titles[v];
        int compare=l->sort==ITEM_SORT_SELL || (l->sort>=ITEM_SORT_STAT && v<=100);
        int font=gd_measure(title,11)>128 || compare?10:11;
        pm_label(c,27,y-(compare?6:0),title,font,128,0,on?PM_IVORY:PM_PAPER);
        if(compare) {
            if(l->sort==ITEM_SORT_SELL) {
                char value[20];
                pm_item_money(value,sizeof value,item_sell_price(v));
                snprintf(buf,sizeof buf,"%s Goth",value);
            } else {
                int delta=item_stat(v,l->sort-ITEM_SORT_STAT);
                snprintf(buf,sizeof buf,delta?"%s %+d":"%s %d",item_orders[l->sort],delta);
            }
            pm_label(c,27,y+7,buf,9,126,0,on?PM_IVORY:PM_FAINT);
        }
        pm_zone(m,k,14,y-14,143,29);
    }
    pm_rail(m,c,0);
    snprintf(buf,sizeof buf,"%d - %d of %d",l->top+1,l->top+ITEM_ROWS,l->count);
    pm_label(c,87,358,buf,11,143,1,PM_FAINT);
    if(l->places)pm_locations(m,c,id);
    pm_item_footer(m,c);
    if(l->places)return;
    const char *kind=item_icon_kind(id);
    int x=kind?258:187;
    if(kind) {
        pm_panel(c,183,65,64,64,0);
        item_paint_icon(c,id,215,97,48);
    }
    pm_label(c,x,76,item_titles[id],15,465-x,0,PM_IVORY);
    const char *use=item_use_text(id),*story=item_card_text(id);
    const char *type=kind?kind:id<=100?"Equipment":use?(id<=156?"Class change":"Usable item"):story?"Story item":"Treasure";
    pm_label(c,x,98,type,11,465-x,0,PM_GOLD);
    snprintf(buf,sizeof buf,"Inventory / %s",item_codes[id]);
    pm_label(c,x,118,buf,10,465-x,0,PM_FAINT);
    if(id<=100)pm_item_gear(c,id);
    else {
        gd_rule(c,324,137,138);
        pm_label(c,187,157,use?"Use Item":story?"Story role":"Selling",12,274,0,PM_GOLD);
        pm_item_note(c,181,11,use?use:story?story:
            "You can sell this treasure for Goth. The original stage events have no trade or quest that requires it.",7);
        if(id>=151 && id<=156)
            pm_item_note(c,238,10,"Only the current class matters. There is no level, alignment or charisma requirement.",3);
        pm_label(c,187,309,use?
            (id==168 || (id>=170 && id<=182 && id!=172)?"Use from the battlefield item menu only.":"Use from the original item menu."):
            "Cannot be equipped or used directly.",10,274,0,PM_FAINT);
    }
    pm_item_prices(c,id);
}
