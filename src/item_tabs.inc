/* Only the view is packed. Transactions always retain native physical slots. */
#include "item_categories.inc"
static unsigned item_category,item_match_count,item_view_slot,item_capacity;
static uint16_t item_matches[2300];
static uint8_t item_categories[4096];
static Addr item_tabs[5];
static uint32_t item_view_cursor[12];
static uint32_t (*item_original_move)(Addr,unsigned);
static void (*item_original_grid)(Addr,unsigned);
static void (*item_original_info)(Addr,Addr,unsigned);
static uint32_t (*item_original_page)(Addr),(*item_original_pages)(Addr);
static void item_tabs_caption(Addr grid){FN(0x76e808,void(*)(Addr,unsigned,unsigned,const char*))(grid,4,1,"Item Box");}
static bool item_tabs_context(void){Addr m=LD32(0x1a99458);return (item_features & ITEM_TABS)&&item_owner&&item_valid(m)&&LD32(m+0x160)==item_owner&&LD32(item_owner+0x40)==3&&LD32(item_owner+0x74)==1;}
static unsigned item_slot(Addr c){return LD8(c+0x14)+LD8(c+0x15)*10+LD16(c+0x18)*100;}
static void item_select(Addr c,unsigned n){ST8(c+0x14,n%10);ST8(c+0x15,n/10%10);ST16(c+0x18,n/100);}
static unsigned item_visible(unsigned physical){for(unsigned i=0;i<item_match_count;++i)if(item_matches[i]==physical)return i;return item_view_slot<item_match_count?item_view_slot:0;}
static unsigned item_box_capacity(void){
    Addr save=LD32(0x1a97f78);if(!item_valid(save))return 0;
    unsigned f=LD32(save+0x958),e=LD32(save+0x3614)&7;
    return 1000+200*(((f>>21)&1)+((f>>22)&1))+300*((e&1)+((e>>1)&1)+((e>>2)&1));
}
static void item_tabs_hide(void){for(unsigned i=0;i<5;++i)if(item_tabs[i])FN(0x76dfac,void(*)(Addr))(item_tabs[i]);}
static void item_tabs_unload(void){
    item_tabs_hide();for(unsigned i=0;i<5;++i){Addr p=item_tabs[i];if(item_valid(p))FN(LD32(LD32(p)+4),void(*)(Addr))(p);item_tabs[i]=0;}
    item_category=item_match_count=item_view_slot=0;
}
static void item_build_matches(void){
    Addr box=LD32(0x1a58438);item_capacity=item_box_capacity();if(item_capacity>2300)item_capacity=2300;
    unsigned physical=item_slot(item_owner+0x174);item_match_count=0;
    for(unsigned i=0;i<item_capacity;++i){unsigned id=LD16(box+0x1a+i*4);if(!id||id>=4096||!LD16(box+0x1c+i*4))continue;
        if(!item_categories[id]){Addr data=FN(0x394228,Addr(*)(Addr,unsigned))(LD32(0x1a583a8),id);item_categories[id]=item_category_for(id,data);}
        if(item_categories[id]==item_category)item_matches[item_match_count++]=i;
    }
    if(item_category){item_view_slot=item_visible(physical);if(item_match_count)item_select(item_owner+0x174,item_matches[item_view_slot]);else for(unsigned i=0;i<item_capacity;++i)if(!LD16(box+0x1a+i*4)){item_select(item_owner+0x174,i);break;}}
}
static void item_virtual_cursor(Addr target,Addr source){
    for(unsigned i=0;i<12;++i)ST32(target+i*4,LD32(source+i*4));
    item_select(target,item_view_slot);ST16(target+0x1a,item_match_count?(item_match_count+99)/100:1);ST16(target+0x1c,item_match_count);
}
static uint32_t item_tab_move(Addr c,unsigned input){
    if(!item_category||!item_tabs_context()||c!=item_owner+0x174||LD32(item_owner+0x44))return item_original_move(c,input);
    if(!item_match_count){item_view_slot=0;return 0;}
    Addr v=(Addr)(uintptr_t)item_view_cursor;item_virtual_cursor(v,c);uint32_t result=item_original_move(v,input);
    unsigned selected=item_slot(v);if(item_match_count&&selected>=item_match_count)selected=item_match_count-1;item_view_slot=selected;
    ST32(c+8,LD32(v+8));if(item_match_count)item_select(c,item_matches[item_view_slot]);return result;
}
static uint32_t item_tab_page(Addr c){if(item_category&&item_tabs_context()&&!LD32(item_owner+0x44)&&c==item_owner+0x174)return item_view_slot/100;return item_original_page(c);}
static uint32_t item_tab_pages(Addr c){if(item_category&&item_tabs_context()&&!LD32(item_owner+0x44)&&c==item_owner+0x174)return item_match_count?(item_match_count+99)/100:1;return item_original_pages(c);}
static void item_tab_position(Addr,float,float);
static void item_tab_grid(Addr grid,unsigned mode){
    Addr cursor=LD32(grid+0x58);
    if(!item_tabs_context()||cursor!=item_owner+0x174||mode){item_original_grid(grid,mode);return;}
    if(!item_category){item_original_grid(grid,mode);item_tabs_caption(grid);return;}
    /* Pager getters provide virtual pages; all native item lookups keep the real cursor. */
    item_original_grid(grid,mode);
    item_tab_position(item_bank(grid,7),item_view_slot%10*36,item_view_slot/10%10*36);
    Addr box=LD32(0x1a58438);unsigned first=item_view_slot/100*100;
    for(unsigned i=0;i<100;++i){unsigned at=first+i;bool present=at<item_match_count;FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(grid,12,i+2,present);
        if(!present)continue;
        unsigned physical=item_matches[at],id=LD16(box+0x1a+physical*4);Addr data=FN(0x394228,Addr(*)(Addr,unsigned))(LD32(0x1a583a8),id);
        FN(0x76e62c,void(*)(Addr,unsigned,unsigned,Addr,unsigned,unsigned))(grid,12,i+2,data,0,LD8(box+0x59f2+physical)!=0);
    }
    if(!item_match_count){FN(0x76e528,void(*)(Addr,unsigned,unsigned))(grid,7,0);FN(0x76e528,void(*)(Addr,unsigned,unsigned))(grid,6,0);}
    item_tabs_caption(grid);
}
static void item_tab_info(Addr grid,Addr data,unsigned index){
    if(item_category&&!item_match_count&&item_tabs_context()&&!LD32(item_owner+0x44)&&LD32(grid+0x58)==item_owner+0x174){data=0;index=0xffff;}
    item_original_info(grid,data,index);
}
static void item_tab_position(Addr p,float x,float y){union{float f;uint32_t u;}a={x},b={y};ST32(p+0x90,a.u);ST32(p+0x94,b.u);ST32(p+0x54,LD32(p+0x54)|0x10000);}
static void item_tabs_draw(void){
    Addr grid=FN(0x85cb3c,Addr(*)(Addr,unsigned))(item_owner,2),gui=LD32(grid+0x24),root=item_bank(grid,0);
    float x=*(volatile float*)(uintptr_t)(root+0x90),y=*(volatile float*)(uintptr_t)(root+0x94);
    static const unsigned ids[]={1,9,83,101,318};
    static const float artwork_y[]={0,0,-1,-1,-2};
    for(unsigned i=0;i<5;++i){
        bool fresh=!item_tabs[i];
        if(fresh){Addr p=FN(0x85c1e0,Addr(*)(Addr,Addr,Addr,unsigned))(LD32(0x1aa1cd8),0x1a9c780,0,0x22);if(!item_valid(p))continue;item_tabs[i]=p;ST32(p+0xb4,2);}
        Addr p=item_tabs[i],q=LD32(p+0x24);ST32(q+0x14c,LD32(gui+0x14c)+0x1000);ST32(q+0x280,LD32(gui+0x280));
        if(!LD8(p+0x18))FN(0x76de60,void(*)(Addr))(p);
        for(unsigned g=1;g<LD32(q+0x298);++g)FN(0x74533c,void(*)(Addr,unsigned,unsigned))(q,g,g==1||g==2||g==9);
        FN(0x76dfac,void(*)(Addr))(LD32(p+0x98));FN(0x76dfac,void(*)(Addr))(LD32(p+0x9c));FN(0x76dfac,void(*)(Addr))(LD32(p+0xb0));
        bool active=i==item_category;
        item_tab_position(item_bank(p,0),x+18+i*72,y-(active?48:40));
        Addr background=item_bank(p,1);ST32(background+0xa0,0x40400000);ST32(background+0xa4,active?0x3fe66666:0x3fb33333);ST32(background+0x54,LD32(background+0x54)|0x10000);
        item_tab_position(item_bank(p,2),0,0);item_tab_position(item_bank(p,9),0,0);
        FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,9,2,1);FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,9,3,0);FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,9,4,0);
        Addr data=FN(0x394228,Addr(*)(Addr,unsigned))(LD32(0x1a583a8),ids[i]);FN(0x76e62c,void(*)(Addr,unsigned,unsigned,Addr,unsigned,unsigned))(p,9,2,data,0,1);
        Addr row=item_bank(p,9),image=LD32(LD32(row+0xd8)+8);float size=active?32:24,area[2]={size,size};FN(0xc4fa8c,void(*)(Addr,unsigned))(image,0);FN(0xc4fbf4,void(*)(Addr,const float*))(image,area);
        float height=active?43.2f:33.6f;
        union{float f;uint32_t u;}px={32.5f-size*.5f},py={height*.5f-size*.5f-2.5f+artwork_y[i]};
        ST32(image+0x80,px.u);ST32(image+0x84,py.u);ST32(image+0xf0,LD32(image+0xf0)|0x10000);

    }
    /* Use the existing native header and controller glyph formatter. */
    item_tabs_caption(grid);
}
