#include "features.h"
#include "native_items.h"
#include "gear.h"
#include <stdint.h>
typedef uint32_t Addr;
#define FN(a,t) ((t)(uintptr_t)(a))
#define LD8(a) (*(volatile uint8_t *)(uintptr_t)(a))
#define LD16(a) (*(volatile uint16_t *)(uintptr_t)(a))
#define LD32(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define ST8(a,v) (LD8(a)=(v))
#define ST16(a,v) (LD16(a)=(v))
#define ST32(a,v) (LD32(a)=(v))
typedef struct {void *target,*detour,*original,*context,*context_cell;bool has_context;} Hook;
extern Hook forge_hook_create(void *,void *,void **);
extern bool forge_input_isPressed(unsigned);
static uint32_t (*item_original_update)(Addr);
static void (*item_original_sort)(Addr);
static Addr item_owner,item_menu;
static unsigned item_features = DEFAULT_FEATURES;
unsigned native_items_features(void) {return item_features;}
static unsigned item_sort_mode,item_choice;
static bool item_picker,item_session;
static uint32_t item_cursor[9],item_records[2300],item_merge[2300];
static Addr item_names[4096];
static const char *const item_sort_rows[]={"Default order","Alphabetical: A to Z","Alphabetical: Z to A"};
static bool item_valid(Addr p) {return p>=0x8000000 && p<0xa7fb0000 && !(p&3);}
static Addr item_bank(Addr p,unsigned g) {Addr q=LD32(p+0x24);return item_valid(q)&&g<LD32(q+0x298)?LD32(LD32(q+0xf8)+g*4):0;}
bool native_items_active(void) {
    Addr m=LD32(0x1a99458);
    return (item_features & (ITEM_TABS | ITEM_SORT))&&item_owner&&item_valid(m)&&LD32(m+0x160)==item_owner&&LD32(item_owner+0x40)==3&&LD32(item_owner+0x74)==1&&LD32(item_owner+0x44)==0;
}
bool native_items_picker_active(void) {return item_picker;}
const char *native_items_sort_label(void) {return item_sort_mode==1?"<ICON PAD_X> Sort: A to Z":item_sort_mode==2?"<ICON PAD_X> Sort: Z to A":"<ICON PAD_X> Sort";}
static Addr item_name(unsigned id) {
    if(!item_names[id]) {
        Addr data=FN(0x394228,Addr(*)(Addr,unsigned))(LD32(0x1a583a8),id);
        if(data)item_names[id]=FN(0xd84114,Addr(*)(Addr,unsigned))(LD32(0x1a583ac),LD32(data+8)*2);
    }
    return item_names[id];
}
static int item_order(uint32_t a,uint32_t b) {
    unsigned x=a&65535,y=b&65535;if(!x||!y)return x? -1:y?1:0;
    int order=gear_name_order((const char*)(uintptr_t)item_name(x),(const char*)(uintptr_t)item_name(y));
    if(order)return item_sort_mode==2?-order:order;
    if(x!=y)return (int)x-(int)y;
    return (int)(b>>16)-(int)(a>>16);
}
static void item_sort(Addr box) {
    item_original_sort(box);
    if(!(item_features & ITEM_SORT) || !item_sort_mode || box!=LD32(0x1a58438) || LD32(box)!=0x193f5b4)return;
    Addr save=LD32(0x1a97f78);if(!item_valid(save))return;
    unsigned flags=LD32(save+0x958),exp=LD32(save+0x3614)&7;
    unsigned n=1000+200*(((flags>>21)&1)+((flags>>22)&1))+300*((exp&1)+((exp>>1)&1)+((exp>>2)&1));
    if(n>2300)return;
    for(unsigned i=0;i<n;++i){Addr p=box+0x240a+i*4;unsigned id=LD16(p),q=LD16(p+2);if(id>=4096||q>99)return;item_records[i]=id|(q<<16);}
    for(unsigned i=0;i<4096;++i)item_names[i]=0;
    for(unsigned width=1;width<n;width*=2) {
        for(unsigned start=0;start<n;start+=width*2){unsigned middle=start+width,end=start+width*2;if(middle>n)middle=n;if(end>n)end=n;unsigned a=start,b=middle;
            for(unsigned k=start;k<end;++k)item_merge[k]=a<middle&&(b==end||item_order(item_records[a],item_records[b])<=0)?item_records[a++]:item_records[b++];
        }
        for(unsigned i=0;i<n;++i)item_records[i]=item_merge[i];
    }
    /* Only reorder the stock sort buffer. The game's own animation and commit
     * retain ownership of real stacks, quantities, capacity and transfer cursors. */
    for(unsigned i=0;i<n;++i){ST16(box+0x240a+i*4,item_records[i]&65535);ST16(box+0x240c+i*4,item_records[i]>>16);}
}
static void item_sets_unload(void);
static void item_tabs_unload(void);
void native_items_unload(void) {
    item_sets_unload();
    item_tabs_unload();
    if(item_valid(item_menu)&&item_valid(LD32(item_menu+0x24)))FN(LD32(LD32(item_menu)+4),void(*)(Addr))(item_menu);
    item_menu=item_owner=0;item_picker=item_session=false;item_features=ui_features();
}
static void item_draw(void) {
    if(!item_menu){item_menu=FN(0x85c1e0,Addr(*)(Addr,Addr,Addr,unsigned))(LD32(0x1aa1cd8),0x1a9bfc8,0,0x22);if(!item_valid(item_menu)){item_menu=0;return;}
        FN(0x74ed74,void(*)(Addr))((Addr)(uintptr_t)item_cursor);ST32(item_menu+0x54,(Addr)(uintptr_t)item_cursor);ST32(item_menu+0x98,7);FN(0x7c4120,void(*)(Addr,unsigned))(item_menu,1);
        FN(0x76de60,void(*)(Addr))(item_menu);Addr sub=LD32(item_menu+0xb4);if(item_valid(sub))FN(0x76dfac,void(*)(Addr))(sub);
        Addr q=LD32(item_menu+0x24);for(unsigned g=15;g<LD32(q+0x298);++g)FN(0x74533c,void(*)(Addr,unsigned,unsigned))(q,g,0);
        Addr root=item_bank(item_menu,0);ST32(root+0x90,0x44070000);ST32(root+0x94,0x42600000);ST32(root+0x54,LD32(root+0x54)|0x10000);
    }
    FN(0x74edec,void(*)(Addr,unsigned,unsigned,unsigned))((Addr)(uintptr_t)item_cursor,3,1,0);ST8((Addr)(uintptr_t)item_cursor+0xd,item_choice);
    ST32(item_menu+0x5c,9);FN(0x7c5500,void(*)(Addr,unsigned))(item_menu,3);
    FN(0x76e808,void(*)(Addr,unsigned,unsigned,const char*))(item_menu,14,3,"Sort items");
    for(unsigned i=0;i<3;++i){FN(0x76e808,void(*)(Addr,unsigned,unsigned,const char*))(item_menu,3+i,1,item_sort_rows[i]);unsigned color=FN(0x750354,unsigned(*)(unsigned,unsigned,unsigned,unsigned))(1,i==item_choice,0,0);FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(item_menu,3+i,1,color);}
}
static void close_picker(Addr self) {
    if(item_valid(item_menu))FN(LD32(LD32(item_menu)+4),void(*)(Addr))(item_menu);item_menu=0;item_picker=false;item_owner=self;
    FN(0x85ea84,void(*)(void))();
}
#include "item_tabs.inc"
static uint32_t item_update(Addr self) {
    if(item_owner&&item_owner!=self)native_items_unload();
    item_owner=self;
    if(LD32(self+0x40)!=3 || LD32(self+0x74)!=1 || !item_session){
        item_session=LD32(self+0x40)==3 && LD32(self+0x74)==1;
        item_features=ui_features();
        if(!(item_features & ITEM_SORT))item_sort_mode=0;
        if(!(item_features & ITEM_TABS))item_category=0;
    }
    if(!native_items_active()){item_tabs_hide();if(item_menu)close_picker(self);return item_original_update(self);}
    if(item_features & ITEM_TABS)item_build_matches();
    Addr input=LD32(0x1a8c670);if(!item_valid(input))return item_original_update(self);
    unsigned p=LD32(input+0x6bfc);
    if((item_features & ITEM_TABS)&&!item_picker&&(forge_input_isPressed(8)||forge_input_isPressed(9))){item_category=(item_category+(forge_input_isPressed(8)?4:1))%5;item_view_slot=0;item_build_matches();if(item_category&&item_match_count)item_select(self+0x174,item_matches[0]);unsigned held=LD32(input+0x6c34);ST32(input+0x6bfc,0);ST32(input+0x6c34,0);uint32_t result=item_original_update(self);ST32(input+0x6bfc,p);ST32(input+0x6c34,held);item_tabs_draw();return result;}
    if((item_features & ITEM_SORT)&&forge_input_isPressed(5)){item_tabs_hide();if(item_picker){close_picker(self);return 1;}item_choice=item_sort_mode;item_picker=true;item_draw();FN(0x85ea84,void(*)(void))();return 1;}
    if(item_picker){
        if(p&0x4000){close_picker(self);return 1;}
        if(p&0x10)item_choice=(item_choice+2)%3;if(p&0x40)item_choice=(item_choice+1)%3;
        if(p&0x2000){item_sort_mode=item_choice;close_picker(self);unsigned saved=LD32(input+0x6bfc);ST32(input+0x6bfc,0x1000);uint32_t result=item_original_update(self);ST32(input+0x6bfc,saved);return result;}
        item_draw();return 1;
    }
    unsigned saved=LD32(input+0x6bfc);if(item_category&&!item_match_count)ST32(input+0x6bfc,saved&~0x2000u);
    uint32_t result=item_original_update(self);ST32(input+0x6bfc,saved);
    if((item_features & ITEM_TABS)&&native_items_active())item_tabs_draw();else item_tabs_hide();return result;
}
#include "item_sets.inc"
void native_items_init(void) {
    if(LD32(0x91693c)!=0xe92d4ff0 || LD32(0x399ae4)!=0xe92d4ff0)return;
    if(LD32(0x7bb5ac)==0xe92d4010)(void)forge_hook_create((void*)0x7bb5ac,(void*)item_sets_update,(void**)&item_sets_original_update);
    if(LD32(0x913db8)==0xe92d4070)(void)forge_hook_create((void*)0x913db8,(void*)item_sets_controller,(void**)&item_sets_original_controller);
    (void)forge_hook_create((void*)0x913cc4,(void*)item_sets_close,(void**)&item_sets_original_close);
    (void)forge_hook_create((void*)0x7530b8,(void*)item_tab_move,(void**)&item_original_move);
    (void)forge_hook_create((void*)0x7b87fc,(void*)item_tab_info,(void**)&item_original_info);
    (void)forge_hook_create((void*)0x7b8014,(void*)item_tab_grid,(void**)&item_original_grid);
    (void)forge_hook_create((void*)0x757e00,(void*)item_tab_page,(void**)&item_original_page);
    (void)forge_hook_create((void*)0x757e08,(void*)item_tab_pages,(void**)&item_original_pages);
    (void)forge_hook_create((void*)0x91693c,(void*)item_update,(void**)&item_original_update);
    (void)forge_hook_create((void*)0x399ae4,(void*)item_sort,(void**)&item_original_sort);
}
