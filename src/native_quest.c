#include "native_quest.h"
#include "native_forge.h"
#include <stdbool.h>
#include <stdint.h>
typedef uint32_t Addr;
#define FN(a,t) ((t)(uintptr_t)(a))
#define LD8(a) (*(volatile uint8_t *)(uintptr_t)(a))
#define LD32(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define ST32(a,v) (LD32(a)=(v))
typedef struct {void *target,*detour,*original,*context,*context_cell;bool has_context;} Hook;
extern Hook forge_hook_create(void *,void *,void **);
extern bool forge_input_isPressed(unsigned);
#include "quest_unlocks.inc"
#include "quest_weakness.inc"
typedef void (*Page)(Addr,Addr,Addr,Addr);
static Page original_first, original_second, original_summary;
static void (*original_destroy)(Addr);
static bool quest_board;
static Addr board_layout_owner;
static struct {Addr group;uint32_t scale;} board_layout_groups[3];
static Addr quest_owner,quest_panel;
static const QuestUnlockEntry *quest_entry;
static unsigned quest_page;
static bool summary_active;
static bool valid(Addr p) {return p>=0x8000000 && p<0xa7fb0000 && !(p&3);}
static Addr bank(Addr p,unsigned group) {
    Addr gui=LD32(p+0x24);
    if(!valid(gui)||group>=LD32(gui+0x298))return 0;
    Addr array=LD32(gui+0xf8);
    return valid(array)?LD32(array+group*4):0;
}
static void scalar(Addr p,unsigned offset,float value) {
    union {float f;uint32_t u;} bits={.f=value};ST32(p+offset,bits.u);
}
static void position(Addr p,float x,float y) {
    scalar(p,0x90,x);scalar(p,0x94,y);ST32(p+0x54,LD32(p+0x54)|0x10000);
}
static const QuestUnlockEntry *lookup(uint32_t id) {
    unsigned lo=0,hi=sizeof(quest_unlock_entries)/sizeof(*quest_unlock_entries);
    while(lo<hi){unsigned mid=lo+(hi-lo)/2;uint32_t q=quest_unlock_entries[mid].quest;if(q<id)lo=mid+1;else hi=mid;}
    return lo<sizeof(quest_unlock_entries)/sizeof(*quest_unlock_entries)&&quest_unlock_entries[lo].quest==id?&quest_unlock_entries[lo]:0;
}
static void restore_board_layout(void) {
    if(!board_layout_owner)return;
    for(unsigned i=0;i<3;++i){
        Addr group=board_layout_groups[i].group;
        ST32(group+0xa0,board_layout_groups[i].scale);
        ST32(group+0x54,LD32(group+0x54)|0x10000);
    }
    board_layout_owner=0;
}
static Addr badge_panel,badge_owner;
static void hide_badges(void){
    if(valid(badge_panel)&&LD8(badge_panel+0x18))FN(0x76dfac,void(*)(Addr))(badge_panel);
    /* Keep the owner until teardown even if the last page had no targets. */
}
static void release_badges(void){
    Addr p=badge_panel;badge_panel=badge_owner=0;
    if(valid(p)&&valid(LD32(p+0x24)))FN(LD32(LD32(p)+4),void(*)(Addr))(p);
}
void native_quest_unload(void) {
    release_badges();
    restore_board_layout();
    Addr panel=quest_panel;quest_panel=quest_owner=0;summary_active=false;quest_entry=0;quest_page=0;quest_board=false;
    /* The GUI manager owns registration; the stock virtual deleting destructor
     * unregisters the widget and frees its complete animation/message tree. */
    if(valid(panel)&&valid(LD32(panel+0x24)))FN(LD32(LD32(panel)+4),void(*)(Addr))(panel);
}
static void hide(void) {
    hide_badges();
    restore_board_layout();
    summary_active=false;
    if(quest_panel)FN(0x76dfac,void(*)(Addr))(quest_panel);
}
static void fit_message(Addr message,float font_x,float font_y,float width,float height) {
    uint32_t font[2]={(uint32_t)font_x,(uint32_t)font_y};
    float size[2]={width,height};
    FN(0xc534e4,void(*)(Addr,const uint32_t*))(message,font);
    FN(0xc53528,void(*)(Addr,const float*))(message,size);
    FN(0xc53348,void(*)(Addr,unsigned))(message,1);
    ST32(message+0xf0,LD32(message+0xf0)|0x10000);
}
/* The first page uses animation 43 for up to five centered targets. Keep
 * badges in a separate widget so no quest strings or icon UVs are replaced. */
static float coord(Addr p,unsigned offset){return *(volatile float *)(uintptr_t)(p+offset);}
static void align_badges(void){
    Addr row=bank(badge_owner,43);
    if(!valid(row)||!LD8(badge_owner+0x18)){hide_badges();return;}
    position(bank(badge_panel,1),coord(row,0x40),coord(row,0x44));
}
static void draw_badges(Addr self,Addr data){
    /* StartMenuMsg element glyphs, in the database column order. */
    static const unsigned glyph_ids[]={0,267,268,270,269,271};
    static char pairs[5][96];
    if(!valid(data)||!valid(self)||!valid(LD32(self+0x24))||LD32(LD32(self+0x24)+0x298)!=65)return;
    Addr row=bank(self,43),messages=LD32(0x1a99220);
    if(!valid(row)||!valid(messages)||!valid(LD32(row+0xd8)))return;
    Addr origin=LD32(LD32(row+0xd8)+4);
    if(!valid(origin))return;
    unsigned ids[5],count=0;
    for(unsigned i=0;i<5;++i){
        /* Stock resolver folds Hyper icon IDs onto the normal atlas. */
        unsigned id=FN(0x5a3178,unsigned(*)(Addr,unsigned))(0,LD8(data+0xe0+i));
        ids[i]=id<142?id:0;
        if(weakness[ids[i]][0])++count;
    }
    if(!count)return;
    if(badge_owner&&badge_owner!=self)release_badges();
    if(!badge_panel)badge_panel=native_stats_overlay();
    Addr p=badge_panel;
    if(!valid(p))return;
    Addr gui=LD32(p+0x24),owner_gui=LD32(self+0x24),group=bank(p,5);
    if(!valid(group)||!valid(LD32(group+0xd8))||!valid(bank(p,1))){release_badges();return;}
    badge_owner=self;
    ST32(gui+0x14c,LD32(owner_gui+0x14c)+0x4000);
    ST32(gui+0x280,LD32(owner_gui+0x280));
    FN(0x76de60,void(*)(Addr))(p);
    FN(0x74533c,void(*)(Addr,unsigned,unsigned))(gui,0,0);
    FN(0x74533c,void(*)(Addr,unsigned,unsigned))(gui,5,1);
    position(group,coord(origin,0x80),0);
    align_badges();
    for(unsigned i=0;i<5;++i){
        const uint8_t *elements=weakness[ids[i]];
        unsigned j=7+i*2,len=0;
        FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,5,j,elements[0]!=0);
        if(!elements[0])continue;
        Addr msg=LD32(LD32(group+0xd8)+4*j);
        if(!valid(msg)||LD32(msg)!=0x198fdc8)continue;
        for(unsigned k=0;k<2;++k){
            const char *glyph=FN(0x75bc4c,const char*(*)(Addr,unsigned,unsigned))(messages,9,glyph_ids[elements[k]]);
            if(glyph)while(*glyph&&len+1<sizeof(pairs[i]))pairs[i][len++]=*glyph++;
        }
        pairs[i][len]=0;
        FN(0x76e808,void(*)(Addr,unsigned,unsigned,const char*))(p,5,j,pairs[i]);
        FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,5,j,0xffffffff);
        fit_message(msg,20,20,50,24);
        scalar(msg,0x80,90*i+41);scalar(msg,0x84,60);
    }
}
static bool create_panel(void) {
    if(quest_panel)return true;
    Addr dti=LD32(0x1a3ff6c);
    if(dti!=0x1a9e990)return false;
    Addr panel=FN(0x85c1e0,Addr(*)(Addr,Addr,Addr,unsigned))(LD32(0x1aa1cd8),dti,0,0x22);
    if(!valid(panel))return false;
    quest_panel=panel;
    Addr gui=LD32(panel+0x24),summary=bank(panel,4);
    if(!valid(gui)||!valid(summary)||LD32(gui+0x298)!=65){native_quest_unload();return false;}
    Addr objects=LD32(summary+0xd8);
    if(!valid(objects)||!valid(LD32(objects+4))||!valid(LD32(objects+16))){native_quest_unload();return false;}
    /* Keep the native summary animation (58), parchment, blue title ribbon,
     * line spacing and text colours. This second widget has its own ownership;
     * the quest counter's original Summary is never resized or replaced. */
    FN(0x76de60,void(*)(Addr))(panel);
    for(unsigned i=0;i<65;++i)FN(0x74533c,void(*)(Addr,unsigned,unsigned))(gui,i,0);
    const unsigned ancestors[]={59,36,37,41,4};
    for(unsigned i=0;i<5;++i)FN(0x74533c,void(*)(Addr,unsigned,unsigned))(gui,ancestors[i],1);
    position(bank(panel,36),0,0);position(bank(panel,37),0,0);position(bank(panel,41),0,0);
    position(summary,quest_board?335:430,quest_board?100:116);
    scalar(summary,0xa0,quest_board?220.0f/360.0f:0.5f);
    ST32(summary+0x54,LD32(summary+0x54)|0x10000);
    /* Compensate glyph width for the narrow parchment. Font height remains
     * stock, so rows are readable instead of being horizontally squeezed. */
    fit_message(LD32(objects+4),quest_board?33:40,20,332,198);
    Addr heading=LD32(objects+8);
    if(valid(heading)){scalar(heading,0xb0,quest_board?360.0f/220.0f:2.0f);ST32(heading+0x54,LD32(heading+0x54)|0x10000);}
    fit_message(LD32(objects+16),22,22,103,38);
    FN(0x76e808,void(*)(Addr,unsigned,unsigned,const char*))(panel,4,4,"Unlocks");
    return true;
}
static void draw(void) {
    if(!create_panel())return;
    Addr gui=LD32(quest_panel+0x24),owner_gui=LD32(quest_owner+0x24);
    if(valid(gui)&&valid(owner_gui)){
        ST32(gui+0x14c,LD32(owner_gui+0x14c));
        ST32(gui+0x280,LD32(owner_gui+0x280));
    }
    if(!LD8(quest_panel+0x18)){
        FN(0x76de60,void(*)(Addr))(quest_panel);
        for(unsigned i=0;i<65;++i)FN(0x74533c,void(*)(Addr,unsigned,unsigned))(gui,i,i==59||i==36||i==37||i==41||i==4);
    }
    const char *body=quest_entry?quest_unlock_pages[quest_entry->first+quest_page]:"No known quest or\r\nHunter Art leads.";
    FN(0x76e808,void(*)(Addr,unsigned,unsigned,const char*))(quest_panel,4,1,body);
    FN(0x76e808,void(*)(Addr,unsigned,unsigned,const char*))(quest_panel,4,4,"Unlocks");
}
static void show_quest(Addr self,uint32_t id,bool board) {
    if(quest_owner&&(quest_owner!=self||quest_board!=board))native_quest_unload();
    const QuestUnlockEntry *entry=lookup(id);
    if(quest_owner!=self||quest_entry!=entry)quest_page=0;
    quest_owner=self;summary_active=true;quest_entry=entry;quest_board=board;
    draw();
}
static void summary(Addr self,Addr arg,Addr data,Addr other) {
    hide_badges();
    original_summary(self,arg,data,other);
    if(!(ui_features() & QUEST_UNLOCKS)){hide();return;}
    show_quest(self,valid(data)?LD32(data+8):0,false);
}
/* JOIN's parchment calls Counter's Requirements renderer with page index
 * two instead of one. Narrow only its three divider animations; all native
 * cGUIAnimMessage wrappers retain their original text, fonts and ownership.
 * Restore the borrowed scales before another page or owner teardown. */
static void narrow_board_requirements(Addr self) {
    if(board_layout_owner==self)return;
    restore_board_layout();
    const unsigned groups[]={26,29,33};
    Addr gui=LD32(self+0x24);
    if(!valid(gui)||LD32(gui+0x298)!=65)return;
    for(unsigned i=0;i<3;++i)if(!valid(bank(self,groups[i])))return;
    board_layout_owner=self;
    for(unsigned i=0;i<3;++i){
        Addr group=bank(self,groups[i]);
        board_layout_groups[i].group=group;board_layout_groups[i].scale=LD32(group+0xa0);
        scalar(group,0xa0,0.5f);ST32(group+0x54,LD32(group+0x54)|0x10000);
    }
}
static void first(Addr self,Addr arg,Addr data,Addr other) {hide();original_first(self,arg,data,other);if(ui_features() & WEAKNESSES)draw_badges(self,data);}
static void second(Addr self,Addr arg,Addr data,Addr other) {
    hide_badges();
    original_second(self,arg,data,other);
    if((ui_features() & QUEST_UNLOCKS)&&arg==2&&valid(data)){
        show_quest(self,LD32(data+8),true);
        narrow_board_requirements(self);
    }else hide();
}
static void destroy(Addr self) {
    if(self==badge_owner)release_badges();
    if(self==quest_owner)native_quest_unload();
    else if(self==board_layout_owner)restore_board_layout();
    original_destroy(self);
}
void native_quest_update(void) {
    if(badge_owner&&valid(badge_panel)&&LD8(badge_panel+0x18))align_badges();
    if(!summary_active||!quest_owner||!quest_panel)return;
    if(!valid(quest_owner)||!LD8(quest_owner+0x18)){hide();return;}
    if(quest_entry&&quest_entry->count>1&&forge_input_isPressed(9)){
        if(++quest_page>=quest_entry->count)quest_page=0;draw();
    }
}
void native_quest_init(void) {
    /* MHGU English 1.4 native code: preserve every argument and let the stock
     * renderer finish before our independently managed widget draws. */
    if(LD32(0x813170)!=0xe92d4ff0 || LD32(0x813954)!=0xe92d48f0 ||
       LD32(0x813c48)!=0xe92d4070 || LD32(0x76da30)!=0xe92d4010 ||
       LD32(0xc534e4)!=0xe92d4830 || LD32(0xc5350c)!=0xe59010f0)return;
    (void)forge_hook_create((void*)0x813170,(void*)first,(void**)&original_first);
    (void)forge_hook_create((void*)0x813954,(void*)second,(void**)&original_second);
    (void)forge_hook_create((void*)0x813c48,(void*)summary,(void**)&original_summary);
    (void)forge_hook_create((void*)0x76da30,(void*)destroy,(void**)&original_destroy);
}
