#include "native_forge.h"
#include "gear.h"
#include "forge_data.inc"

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
extern void forge_input_getStickR(float *,float *);
extern bool forge_input_isKeyPressed(unsigned);
extern void forge_log_trace(const char *,...);
static void weapon_tree_close(void);
static void weapon_tree_tick(void);
static bool weapon_tree_frame(Addr,uint32_t(*)(Addr),uint32_t*);
static Addr smith_screen;
static unsigned smith_kind, smith_flags, smith_seen;
static Addr forge_owner, forge_menu, forge_tabs[3], forge_bypass, forge_options;
static unsigned forge_rank, forge_selection, forge_piece, forge_family, forge_count, forge_last_seen, forge_epoch;
static bool forge_applying;
static bool forge_empty;
static unsigned forge_sort,forge_descending,forge_option,forge_choice;
static bool forge_picker;
static uint32_t forge_option_cursor[9];
static uint16_t forge_defense[1287];
static uint8_t forge_rarity[1287];
static char forge_option_labels[3][96];
static bool forge_pieces, forge_crafting, forge_initialized, forge_dirty, forge_leaving;
static uint16_t forge_visible[1242];
static uint8_t forge_recipes[1287][5][6], forge_available[1287];
static uint32_t forge_cursor[9];
static char forge_title[96], forge_labels[9][96];
static Addr forge_preview_hints;
static uint8_t forge_preview_zoom_hint,forge_preview_rotate_hint;
static Addr forge_camera;
static void set_badges_hide(void);
static void set_badges_unload(void);
static void set_badges_draw(unsigned,unsigned);
static void set_badges_inventory(void);
static bool set_piece_owned(unsigned slot,unsigned id);
static void set_piece_icon(Addr,unsigned,unsigned,unsigned,Addr,bool);
static uint8_t forge_checked[1287],forge_craftable[1287];
static void full_set_hide(void);
static void full_set_unload(void);
static void full_set_draw(void);
static void piece_list_draw(void);
static void piece_list_reset(void);
static unsigned full_set_page;
static uint32_t forge_zoom_text_x,forge_hints_depth;
static uint32_t (*original_preview_update)(Addr);
static void (*original_preview_hints_update)(Addr);
static void (*original_appearance)(Addr,Addr,unsigned,unsigned);
static bool valid(Addr p) {return p>=0x8000000 && p<0xa7fb0000 && !(p&3);}
static Addr bank(Addr p,unsigned g) {Addr q=LD32(p+0x24);return valid(q)&&g<LD32(q+0x298)?LD32(LD32(q+0xf8)+g*4):0;}
static void position(Addr p,float x,float y) {union{float f;uint32_t u;}a={x},b={y};ST32(p+0x90,a.u);ST32(p+0x94,b.u);ST32(p+0x54,LD32(p+0x54)|0x10000);}
static void text(Addr p,unsigned g,unsigned n,const char *s) {FN(0x76e808,void(*)(Addr,unsigned,unsigned,const char*))(p,g,n,s);}
static unsigned append(char *s,unsigned n,const char *v) {while(*v&&n<90)s[n++]=*v++;s[n]=0;return n;}
static unsigned number(char *s,unsigned n,unsigned v) {char b[10];unsigned k=0;do{b[k++]='0'+v%10;v/=10;}while(v);while(k)s[n++]=b[--k];s[n]=0;return n;}
static void hide(Addr p) {if(valid(p)&&valid(LD32(p+0x24)))FN(0x76dfac,void(*)(Addr))(p);}
static void show(Addr p) {FN(0x76de60,void(*)(Addr))(p);}
static void destroy(Addr *p) {if(valid(*p)&&valid(LD32(*p+0x24)))FN(LD32(LD32(*p)+4),void(*)(Addr))(*p);*p=0;}
static Addr child(unsigned i) {return FN(0x85cb3c,Addr(*)(Addr,unsigned))(forge_owner,i);}
static unsigned slot_at(unsigned index);
static void appearance(Addr target,Addr record,unsigned a,unsigned b) {
    bool nested=forge_applying; forge_applying=true;
    original_appearance(target,record,a,b);
    forge_applying=nested;
    if(nested)return;
    if (!forge_owner || (target!=forge_owner+0x20f0 && target!=LD32(forge_owner+0x3210)+0x124 && target!=LD32(0x1a85b58)+0x30dc) || !forge_family || forge_leaving) return;
    forge_applying=true; uint32_t temporary[11];
    Addr manager=LD32(0x1a85b58),equipment=LD32(0x1a56fe8);
    unsigned selected=forge_pieces?slot_at(forge_piece):5;
    for(unsigned s=0;s<5;++s) {
        unsigned id=forge_families[forge_family].pieces[s];
        if(forge_pieces&&s!=selected){
            id=0;
            if(valid(manager)&&valid(equipment)){
                unsigned index=LD16(manager+0x84+(s+1)*2);
                if(index<2000){Addr worn=equipment+0x1c+index*44;
                    if((LD16(worn+4)&31)==s+1){original_appearance(target,worn,0xffff,b);continue;}
                }
            }
        }
        FN(0x2daba4,void(*)(Addr))((Addr)(uintptr_t)temporary);
        ST16((Addr)(uintptr_t)temporary+4,s+1);ST16((Addr)(uintptr_t)temporary+6,id);
        original_appearance(target,(Addr)(uintptr_t)temporary,0xffff,b);
        FN(0x2dad24,void(*)(Addr))((Addr)(uintptr_t)temporary);
    }
    forge_applying=false;
}
static unsigned current_hunter(void) {
    Addr manager=LD32(0x1a85b58),game=LD32(0x1a8ca48);
    if(!valid(manager)||!valid(game))return 1;
    unsigned local=LD32(game+0x30);if(local>=4)return 1;
    Addr actor=LD32(manager+0x1c+local*4);if(!valid(actor))return 1;
    Addr data=LD32(actor+0x13c4);if(!valid(data))return 1;
    unsigned weapon=LD32(data+0x14c);
    return weapon==4||weapon==6||weapon==10?2:1;
}
static void catalog(void) {
    unsigned hunter=LD32(forge_owner+0x90);ST32(forge_owner+0x90,0);
    for(unsigned f=0;f<1287;++f)forge_available[f]=forge_checked[f]=forge_craftable[f]=0;
    for(unsigned s=0;s<5;++s) {
        ST16(forge_owner+0x5c,s+1);FN(0x8f9438,void(*)(Addr))(forge_owner);
        unsigned total=LD16(forge_owner+0x62);if(total>1280)total=1280;
        for(unsigned i=0;i<total;++i) {
            Addr r=forge_owner+0xcc+i*6;
            Addr c=FN(0x8f9658,Addr(*)(Addr,unsigned,unsigned))(forge_owner,s+1,LD16(r));if(!valid(c))continue;
            unsigned id=FN(LD32(LD32(c)+0x18),unsigned(*)(Addr,unsigned))(c,LD8(r+2));
            unsigned f=id<1287?forge_family_map[s][id]:0;if(!f)continue;
            forge_available[f]|=1u<<s;for(unsigned j=0;j<6;++j)forge_recipes[f][s][j]=LD8(r+j);
        }
    }
    ST32(forge_owner+0x90,hunter);
}
static int family_order(unsigned a,unsigned b) {
    int order=forge_sort==1?(int)forge_defense[a]-forge_defense[b]:forge_sort==2?(int)forge_rarity[a]-forge_rarity[b]:gear_name_order(forge_families[a].name,forge_families[b].name);
    if(order)return forge_descending?-order:order;
    return gear_name_order(forge_families[a].name,forge_families[b].name);
}
static void facts(void) {
    uint32_t temporary[11];
    for(unsigned f=1;f<1287;++f)if(forge_available[f]) {
        forge_defense[f]=forge_rarity[f]=0;
        for(unsigned slot=0;slot<5;++slot)if(forge_families[f].pieces[slot]) {
            FN(0x2daba4,void(*)(Addr))((Addr)(uintptr_t)temporary);
            ST16((Addr)(uintptr_t)temporary+4,slot+1);ST16((Addr)(uintptr_t)temporary+6,forge_families[f].pieces[slot]);
            Gear g=gear_read((Addr)(uintptr_t)temporary,0);forge_defense[f]+=g.power;
            if(g.rarity>forge_rarity[f])forge_rarity[f]=g.rarity;
            FN(0x2dad24,void(*)(Addr))((Addr)(uintptr_t)temporary);
        }
    }
}
static void rebuild(void) {
    forge_count=0;
    for(unsigned f=1;f<1287;++f)if(forge_available[f]&&forge_families[f].rank==forge_rank&&(!LD32(forge_owner+0x90)||forge_families[f].hunter==2||forge_families[f].hunter+1==LD32(forge_owner+0x90))) {
        unsigned at=forge_count++;
        while(at&&family_order(forge_visible[at-1],f)>0){forge_visible[at]=forge_visible[at-1];--at;}
        forge_visible[at]=f;
    }
    forge_selection=0;forge_family=forge_count?forge_visible[0]:0;forge_dirty=true;
}
static unsigned slot_at(unsigned index) {for(unsigned s=0;s<5;++s)if(forge_available[forge_family]&(1u<<s)){if(!index--)return s;}return 0;}
static unsigned piece_count(void) {unsigned n=0;for(unsigned s=0;s<5;++s)n+=(forge_available[forge_family]>>s)&1;return n;}
static void select_native(void) {
    if(!forge_family){
        if(!forge_empty){Addr preview=LD32(forge_owner+0x3210);if(valid(preview))FN(0x6af894,void(*)(Addr))(preview);ST8(forge_owner+0x3b,0);hide(child(5));hide(child(10));forge_empty=true;}
        forge_dirty=false;return;
    }
    if(forge_empty){show(child(5));show(child(10));forge_empty=false;}
    unsigned s=slot_at(forge_pieces?forge_piece:0);ST16(forge_owner+0x5c,s+1);
    for(unsigned j=0;j<6;++j)ST8(forge_owner+0xcc+j,forge_recipes[forge_family][s][j]);
    ST16(forge_owner+0x62,1);ST16(forge_owner+0x68,0);ST16(forge_owner+0x6a,0);ST8(forge_owner+0x3c,1);
    FN(0x8f9a04,unsigned(*)(Addr))(forge_owner);
    FN(0x8f53e4,void(*)(Addr,unsigned,unsigned))(forge_owner,0,1);
    FN(0x8f8648,void(*)(Addr))(forge_owner);FN(0x8fc2c8,void(*)(Addr))(forge_owner);
    /* The live model caches the full-set appearance even when the native
     * selected recipe stays unchanged on entering the piece list. */
    Addr manager=LD32(0x1a85b58);
    if(valid(manager)){
        uint32_t temporary[11];Addr record=(Addr)(uintptr_t)temporary;
        FN(0x2daba4,void(*)(Addr))(record);ST16(record+4,s+1);ST16(record+6,forge_families[forge_family].pieces[s]);
        appearance(manager+0x30dc,record,0xffff,1);FN(0x2dad24,void(*)(Addr))(record);
    }
    FN(0x85ea84,void(*)(void))();
    forge_dirty=false;
}
static Addr create(Addr descriptor) {return FN(0x85c1e0,Addr(*)(Addr,Addr,Addr,unsigned))(LD32(0x1aa1cd8),descriptor,0,0x22);}
static void scalar(Addr p,unsigned offset,float value) {union{float f;uint32_t u;}v={value};ST32(p+offset,v.u);ST32(p+0x54,LD32(p+0x54)|0x10000);}
static void tab_ui(unsigned i) {
    bool fresh=!forge_tabs[i];if(fresh)forge_tabs[i]=create(0x1a9c780);Addr p=forge_tabs[i];if(!valid(p))return;
    Addr q=LD32(p+0x24);if(!valid(q))return;
    if(fresh){ST32(p+0xb4,2);show(p);for(unsigned g=1;g<LD32(q+0x298);++g)FN(0x74533c,void(*)(Addr,unsigned,unsigned))(q,g,g==1||g==2||g==9);
        FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,9,2,0);FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,9,4,i!=1);
        text(p,9,3,(const char*[]) {"LR","HR","GR"}[i]);
        Addr font=LD32(LD32(bank(p,9)+0xd8)+12);uint32_t size[2]={18,18};float area[2]={84,24};
        FN(0xc534e4,void(*)(Addr,const uint32_t*))(font,size);FN(0xc53528,void(*)(Addr,const float*))(font,area);
        /* Compensate each short label's glyph width within the same tab. */
        union{float f;uint32_t u;}label_x={(const float[]){44.0f,42.0f,40.5f}[i]};
        ST32(font+0x80,label_x.u);ST32(font+0xf0,LD32(font+0xf0)|0x10000);position(bank(p,2),0,0);
        if(i!=1){
            /* Keep trigger hints out of the centered rank label's text box. */
            text(p,9,4,i==0?"<ICON PAD_ZL>":"<ICON PAD_ZR>");
            Addr trigger=LD32(LD32(bank(p,9)+0xd8)+16);uint32_t glyph_size[2]={16,16};float glyph_area[2]={24,24};
            FN(0xc534e4,void(*)(Addr,const uint32_t*))(trigger,glyph_size);
            FN(0xc53528,void(*)(Addr,const float*))(trigger,glyph_area);
            union{float f;uint32_t u;}x={i==0?8.0f:74.0f};ST32(trigger+0x80,x.u);
            ST32(trigger+0xf0,LD32(trigger+0xf0)|0x10000);
        }
    }
    position(bank(p,0),966+i*98,66);
    scalar(bank(p,1),0xa0,4.2f);scalar(bank(p,1),0xa4,1.8f);
    position(bank(p,9),-6,-1);
    /* The MixList row has an inherited translation; the label is positioned in
     * its own native message box instead of scaling glyphs with the frame. */
    FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,9,3,LD32(0x1a993e4+(forge_rank==i?4:0)*4));
}
static void close_options(void) {
    bool open=forge_options!=0;destroy(&forge_options);forge_picker=false;
    Addr manager=LD32(0x1a99458);
    if(open&&!forge_leaving&&valid(forge_owner)&&valid(manager)&&LD32(manager+0x15c)==forge_owner&&LD8(forge_owner+4)==3&&forge_family&&!forge_empty){show(child(5));show(child(10));}
}
static unsigned option_value(unsigned field) {return field==0?LD32(forge_owner+0x90):field==1?forge_sort:forge_descending;}
static unsigned option_count(unsigned field) {return field==2?2:3;}
static const char *option_label(unsigned field,unsigned value) {
    if(field==0)return (const char*[]){"All","Blademaster","Gunner"}[value];
    if(field==1)return (const char*[]){"Alphabetical","Set defense","Rarity"}[value];
    return forge_sort?(value?"Highest first":"Lowest first"):(value?"Z to A":"A to Z");
}
const char *native_forge_hunter_label(void) {return (const char*[]){"<ICON PAD_X> Hunter: All","<ICON PAD_X> Hunter: Blademaster","<ICON PAD_X> Hunter: Gunner"}[LD32(forge_owner+0x90)%3];}
static void draw_options(void) {
    if(!forge_options){forge_options=create(0x1a9bfc8);if(!valid(forge_options)){forge_options=0;return;}
        FN(0x74ed74,void(*)(Addr))((Addr)(uintptr_t)forge_option_cursor);ST32(forge_options+0x54,(Addr)(uintptr_t)forge_option_cursor);ST32(forge_options+0x98,7);FN(0x7c4120,void(*)(Addr,unsigned))(forge_options,1);show(forge_options);
        Addr sub=LD32(forge_options+0xb4);if(valid(sub))hide(sub);
        Addr q=LD32(forge_options+0x24);for(unsigned g=15;g<LD32(q+0x298);++g)FN(0x74533c,void(*)(Addr,unsigned,unsigned))(q,g,0);
    }
    hide(child(5));hide(child(10));full_set_hide();
    position(bank(forge_options,0),660,112);
    unsigned n=forge_picker?option_count(forge_option):3,selected=forge_picker?forge_choice:forge_option;
    FN(0x74edec,void(*)(Addr,unsigned,unsigned,unsigned))((Addr)(uintptr_t)forge_option_cursor,n,1,0);ST8((Addr)(uintptr_t)forge_option_cursor+0xd,selected);
    ST32(forge_options+0x5c,9);FN(0x7c5500,void(*)(Addr,unsigned))(forge_options,n);
    text(forge_options,14,3,forge_picker?(const char*[]){"Hunter type","Sort sets","Order"}[forge_option]:"Filter / Sort");
    for(unsigned i=0;i<n;++i){const char *label;
        if(forge_picker)label=option_label(forge_option,i);
        else{unsigned k=append(forge_option_labels[i],0,(const char*[]){"Hunter: ","Sort: ","Order: "}[i]);k=append(forge_option_labels[i],k,option_label(i,option_value(i)));append(forge_option_labels[i],k," \xe2\x96\xbc");label=forge_option_labels[i];}
        text(forge_options,3+i,1,label);FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(forge_options,3+i,1,FN(0x750354,unsigned(*)(unsigned,unsigned,unsigned,unsigned))(1,i==selected,0,0));
    }
}
static void apply_option(unsigned field,unsigned value) {
    if(field==0){ST32(forge_owner+0x90,value);catalog();facts();}
    else if(field==1){forge_sort=value;forge_descending=value!=0;}
    else forge_descending=value;
    forge_pieces=false;rebuild();
}
static unsigned menu_pressed(unsigned pressed) {
    float x=0,y=0;forge_input_getStickR(&x,&y);
    Addr input=LD32(0x1a8c670);
    bool native_right=valid(input)&&(LD32(input+0x6bf4)&0xf0000000u);
    if(native_right||x>0.25f||x< -0.25f||y>0.25f||y< -0.25f){
        /* FestaPad merges right-stick directions into menu arrows. Keep those
         * axes exclusive to the preview, retaining actual D-pad/key presses.
         * Include the current native bits: Forge axes can be a frame behind. */
        pressed&=~0xf0u;
        if(forge_input_isPressed(12)||forge_input_isKeyPressed(80))pressed|=0x80;
        if(forge_input_isPressed(13)||forge_input_isKeyPressed(82))pressed|=0x10;
        if(forge_input_isPressed(14)||forge_input_isKeyPressed(79))pressed|=0x20;
        if(forge_input_isPressed(15)||forge_input_isKeyPressed(81))pressed|=0x40;
    }
    return pressed;
}
static void weapon_tree_preview_prepare(Addr preview);
static void tree_camera_restore(void);
static void tree_camera_fit(Addr camera);
static uint32_t preview_update(Addr preview) {
    bool tree=native_weapon_tree_active();Addr owner=tree?LD32(LD32(0x1a99458)+0x15c):forge_owner;
    if((!native_forge_active()&&!tree)||preview!=LD32(owner+0x3210))return original_preview_update(preview);
    if(tree){tree_camera_restore();weapon_tree_preview_prepare(preview);}
    float x=0,y=0;
    if(!forge_options)forge_input_getStickR(&x,&y);
    /* The preview's native requests are independent of the menu pad word:
     * bits 2/3 zoom with stock limits; bits 4/5 turn the model. */
    unsigned request=(y>0.25f?4u:y< -0.25f?8u:0u)|(x< -0.25f?16u:x>0.25f?32u:0u);
    ST32(preview+0x58,request);
    uint32_t result=original_preview_update(preview);
    if(tree)tree_camera_fit(LD32(preview+4));
    Addr manager=LD32(0x1a4d750),camera=valid(manager)?LD32(manager+0xde8):0;
    if(!tree&&valid(camera)&&LD32(camera)==0x1930d90&&camera!=forge_camera) {
        FN(0x21a1b0,void(*)(Addr,unsigned))(manager,0);
        forge_camera=camera;
    }
    return result;
}
static void weapon_tree_hints(Addr preview);
static void preview_hints_update(Addr preview) {
    original_preview_hints_update(preview);
    if(native_weapon_tree_active()){Addr owner=LD32(LD32(0x1a99458)+0x15c);if(preview==FN(0x85cb3c,Addr(*)(Addr,unsigned))(owner,24))weapon_tree_hints(preview);}
    if(native_forge_active()&&preview==forge_preview_hints){
        FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(preview,7,9,0);
        FN(0x74533c,void(*)(Addr,unsigned,unsigned))(LD32(preview+0x24),17,0);
        FN(0x74533c,void(*)(Addr,unsigned,unsigned))(LD32(preview+0x24),18,0);
    }
}
static void draw_preview_hints(void) {
    Addr preview=child(24);
    if(!valid(preview)||LD32(preview)!=0x196ed38)return;
    if(forge_preview_hints!=preview){forge_preview_hints=preview;forge_preview_zoom_hint=LD8(preview+0x71);forge_preview_rotate_hint=LD8(preview+0x70);forge_zoom_text_x=LD32(LD32(LD32(bank(preview,7)+0xd8)+12*4)+0x80);forge_hints_depth=LD32(bank(preview,7)+0x98);}
    FN(0x78e7d8,void(*)(Addr,unsigned,const char*))(preview,!forge_options,"<ICON ANALOG_RS_L>/<ICON ANALOG_RS_R> Rotate");
    FN(0x78e854,void(*)(Addr,unsigned,const char*))(preview,!forge_options,"<ICON ANALOG_RS_U>/<ICON ANALOG_RS_D> Zoom");
    /* The preview parchment can be reinserted after these children on reopen.
     * Keep its native hint row in front rather than relying on insertion order. */
    scalar(bank(preview,7),0x98,-5.0f);
    Addr zoom_text=LD32(LD32(bank(preview,7)+0xd8)+12*4);
    ST32(zoom_text+0x80,0x42400000);ST32(zoom_text+0xf0,LD32(zoom_text+0xf0)|0x10000);
    FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(preview,7,9,0);
    FN(0x74533c,void(*)(Addr,unsigned,unsigned))(LD32(preview+0x24),17,0);
    FN(0x74533c,void(*)(Addr,unsigned,unsigned))(LD32(preview+0x24),18,0);
}
static void draw(void) {
    if(!forge_menu){forge_menu=create(0x1a9bfc8);if(!valid(forge_menu)){forge_menu=0;return;}
        FN(0x74ed74,void(*)(Addr))((Addr)(uintptr_t)forge_cursor);ST32(forge_menu+0x54,(Addr)(uintptr_t)forge_cursor);ST32(forge_menu+0x98,7);FN(0x7c4120,void(*)(Addr,unsigned))(forge_menu,1);show(forge_menu);
        Addr sub=LD32(forge_menu+0xb4);if(valid(sub))hide(sub);
        Addr gui=LD32(forge_menu+0x24);for(unsigned g=15;g<LD32(gui+0x298);++g)FN(0x74533c,void(*)(Addr,unsigned,unsigned))(gui,g,0);
    }
    hide(child(2)); Addr stock_gui=LD32(child(2)+0x24); ST32(stock_gui+0x148,LD32(stock_gui+0x148)&~1u); /* Keep stats/materials and the native renderer. */
    position(bank(forge_menu,0),966,112);
    static const unsigned groups[]={3,4,5,6,9,10,11,13,31};
    unsigned selected=forge_pieces?forge_piece:forge_selection,total=forge_pieces?piece_count():forge_count,first=selected/9*9,n=total-first;if(n>9)n=9;
    if(!total)n=1;
    FN(0x74edec,void(*)(Addr,unsigned,unsigned,unsigned))((Addr)(uintptr_t)forge_cursor,n,1,0);ST8((Addr)(uintptr_t)forge_cursor+0xd,total?selected-first:0);
    ST32(forge_menu+0x5c,9);FN(0x7c5500,void(*)(Addr,unsigned))(forge_menu,n);
    unsigned t=append(forge_title,0,forge_pieces?forge_families[forge_family].name:"Armor sets");t=append(forge_title,t,total>9?"  <ICON KEY_L> ":"  ");t=number(forge_title,t,total?selected/9+1:0);t=append(forge_title,t," / ");t=number(forge_title,t,(total+8)/9);if(total>9)append(forge_title,t," <ICON KEY_R>");text(forge_menu,14,3,forge_title);
    if(!forge_pieces)piece_list_reset();
    for(unsigned i=0;i<n;++i){char *label=forge_labels[i];unsigned f=forge_pieces?forge_family:total?forge_visible[first+i]:0;
        if(!total)append(label,0,"No matching unlocked sets");
        else if(!forge_pieces) {unsigned k=append(label,0,forge_families[f].name);if(!LD32(forge_owner+0x90))append(label,k,(const char*[]){" (BM)"," (GN)",""}[forge_families[f].hunter]);}
        text(forge_menu,groups[i],1,label);unsigned color=FN(0x750354,unsigned(*)(unsigned,unsigned,unsigned,unsigned))(1,total&&i==selected-first,0,0);FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(forge_menu,groups[i],1,color);
    }
    for(unsigned i=0;i<3;++i)tab_ui(i);
    draw_preview_hints();
    if(!forge_pieces&&!forge_options&&forge_family){set_badges_inventory();full_set_draw();}else {full_set_hide();if(forge_pieces&&!forge_options){show(child(5));show(child(10));piece_list_draw();}}
    if(!forge_pieces&&!forge_options&&total)set_badges_draw(first,n);else set_badges_hide();
}
void native_forge_unload(void) {
    smith_screen=0;
    weapon_tree_close();
    if(valid(forge_preview_hints)&&LD32(forge_preview_hints)==0x196ed38){
        Addr hint_root=bank(forge_preview_hints,7);ST32(hint_root+0x98,forge_hints_depth);ST32(hint_root+0x54,LD32(hint_root+0x54)|0x10000);
        Addr zoom_text=LD32(LD32(hint_root+0xd8)+12*4);
        ST32(zoom_text+0x80,forge_zoom_text_x);ST32(zoom_text+0xf0,LD32(zoom_text+0xf0)|0x10000);
        FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(forge_preview_hints,7,9,1);
        Addr messages=LD32(0x1a99220);
        const char *rotate=FN(0x75bc4c,const char*(*)(Addr,unsigned,unsigned))(messages,0x12,0x43);
        const char *zoom=FN(0x75bc4c,const char*(*)(Addr,unsigned,unsigned))(messages,0x12,0x53);
        FN(0x78e7d8,void(*)(Addr,unsigned,const char*))(forge_preview_hints,forge_preview_rotate_hint,rotate);
        FN(0x78e854,void(*)(Addr,unsigned,const char*))(forge_preview_hints,forge_preview_zoom_hint,zoom);
    }
    full_set_unload();full_set_page=0;
    forge_preview_hints=forge_camera=0;
    forge_leaving=true;close_options();destroy(&forge_menu);for(unsigned i=0;i<3;++i)destroy(&forge_tabs[i]);
    if(forge_owner&&valid(forge_owner)&&valid(LD32(0x1a99458))&&LD32(LD32(0x1a99458)+0x15c)==forge_owner&&LD8(forge_owner+4)==3){
        forge_family=0;FN(0x8f9438,void(*)(Addr))(forge_owner);FN(0x8f53e4,void(*)(Addr,unsigned,unsigned))(forge_owner,0,1);show(child(2));if(LD16(forge_owner+0x62)){show(child(5));show(child(10));} Addr stock_gui=LD32(child(2)+0x24); ST32(stock_gui+0x148,LD32(stock_gui+0x148)|1u);
    }
    forge_owner=0;forge_initialized=forge_pieces=forge_crafting=false;forge_leaving=false;
}
bool native_forge_options_active(void) {return forge_options!=0;}
bool native_forge_active(void) { return forge_owner && LD8(forge_owner+4)==3 && !LD8(forge_owner+5) && !forge_crafting; }
void native_forge_tick(void) {++forge_epoch;weapon_tree_tick();if(forge_owner&&forge_epoch-forge_last_seen>2)native_forge_unload();}
bool native_forge_frame(Addr self,uint32_t(*original)(Addr),uint32_t *result) {
    /* Keep both stock and custom screens stable through confirmation dialogs.
     * Weapon transactions can leave state 3 while the tree still owns input. */
    unsigned kind = LD8(self+0x4c), screen = LD8(self+4);
    if (smith_screen != self || smith_kind != kind || forge_epoch-smith_seen > 2) {
        smith_screen = self;
        smith_kind = kind;
        smith_flags = ui_features();
    }
    smith_seen = forge_epoch;
    if (screen != 2 && screen != 3) smith_screen = 0;
    if(weapon_tree_frame(self,original,result))return true;
    if(!original_appearance || (!forge_owner && !(smith_flags & ARMOR_SET_UI)))return false;
    unsigned state=LD8(self+4);
    if(forge_bypass==self){if(state==2)return false;forge_bypass=0;}
    if((state==2||state==3)&&LD8(self+0x4c)==1) {
        if(forge_owner&&forge_owner!=self)native_forge_unload();
        if(!forge_owner){forge_owner=self;forge_rank=forge_selection=forge_piece=0;forge_pieces=forge_crafting=false;forge_initialized=false;forge_empty=false;forge_sort=forge_descending=forge_option=0;forge_picker=false;
            if(state==2){ST8(self+0x4d,0);ST8(self+4,3);FN(0x8f2c90,void(*)(Addr))(self);}
        }
    }else if(forge_owner==self){native_forge_unload();return false;}else return false;
    forge_last_seen=forge_epoch;
    if(LD8(self+5)!=0){full_set_hide();hide(forge_options);hide(forge_menu);for(unsigned i=0;i<3;++i)hide(forge_tabs[i]);*result=original(self);return true;}
    if(!forge_initialized){ST32(self+0x90,current_hunter());catalog();facts();rebuild();forge_initialized=true;}
    if(forge_crafting){forge_crafting=false;catalog();facts();piece_list_reset();forge_dirty=true;}
    Addr input=LD32(0x1a8c670);if(!valid(input))return false;
    unsigned pressed=menu_pressed(LD32(input+0x6bfc));
    bool options_were_open=forge_options!=0;
    if(forge_input_isPressed(5)) {
        if(forge_options){close_options();forge_sort=forge_descending=0;apply_option(0,current_hunter());}
        else{forge_option=0;forge_picker=false;draw_options();}
    }else if(forge_options) {
        if(pressed&0x4000){if(forge_picker)forge_picker=false;else close_options();}
        else if(pressed&0x2000){if(forge_picker){apply_option(forge_option,forge_choice);forge_picker=false;}else{forge_picker=true;forge_choice=option_value(forge_option);}}
        else{unsigned *at=forge_picker?&forge_choice:&forge_option,n=forge_picker?option_count(forge_option):3;if(pressed&0x10)*at=(*at+n-1)%n;if(pressed&0x40)*at=(*at+1)%n;}
    }else if(pressed&0x1000){apply_option(0,(LD32(self+0x90)+1)%3);}
    else if(pressed&0x4000){if(forge_pieces){forge_pieces=false;forge_dirty=true;}else{native_forge_unload();*result=original(self);if(LD8(self+4)==2)*result=original(self);if(LD8(self+4)==2)forge_bypass=self;return true;}}
    else if(forge_input_isPressed(8)||forge_input_isPressed(9)) {forge_rank=(forge_rank+(forge_input_isPressed(8)?2:1))%3;forge_pieces=false;rebuild();}
    else if(pressed&0x2000){if(forge_family){if(!forge_pieces){forge_pieces=true;forge_piece=0;forge_dirty=true;}else{if(forge_dirty)select_native();full_set_hide();hide(forge_menu);for(unsigned i=0;i<3;++i)hide(forge_tabs[i]); show(child(2)); Addr stock_gui=LD32(child(2)+0x24); ST32(stock_gui+0x148,LD32(stock_gui+0x148)|1u); forge_crafting=true;*result=original(self);return true;}}}
    else {
        unsigned total=forge_pieces?piece_count():forge_count,*at=forge_pieces?&forge_piece:&forge_selection,old=*at;
        if(total){if(pressed&0x10)*at=(*at+total-1)%total;if(pressed&0x40)*at=(*at+1)%total;if(pressed&0x80)*at=*at>=9?*at-9:0;if(pressed&0x20)*at=*at+9<total?*at+9:total-1;}
        if(old!=*at){if(!forge_pieces)forge_family=forge_visible[forge_selection];forge_dirty=true;}
    }
    if(forge_dirty)select_native();
    unsigned offsets[]={0x6bfc,0x6c34,0x6bf4},saved[3];
    for(unsigned i=0;i<3;++i){saved[i]=LD32(input+offsets[i]);ST32(input+offsets[i],forge_options?0:saved[i]&0x300u);}
    if(!forge_pieces&&!forge_options){if(pressed&0x100u)full_set_page=(full_set_page+3)%4;if(pressed&0x200u)full_set_page=(full_set_page+1)%4;for(unsigned i=0;i<3;++i)ST32(input+offsets[i],0);}
    *result=original(self);for(unsigned i=0;i<3;++i)ST32(input+offsets[i],saved[i]);
    if(forge_menu&&!LD8(forge_menu+0x18))show(forge_menu);for(unsigned i=0;i<3;++i)if(forge_tabs[i]&&!LD8(forge_tabs[i]+0x18))show(forge_tabs[i]);
    draw();if(forge_options)draw_options();
    if(options_were_open!=(forge_options!=0))FN(0x85ea84,void(*)(void))();
    return true;
}
void native_forge_init(void) {
    unsigned word=LD32(0x46e964);if(word!=0xe92d4bf0&&word!=0xe51ff004)return;
    if(LD32(0x78e684)!=0xe92d4830&&LD32(0x78e684)!=0xe51ff004)return;
    if(LD32(0x6ad0e8)!=0xe92d48f0&&LD32(0x6ad0e8)!=0xe51ff004)return;
    (void)forge_hook_create((void*)0x78e684,(void*)preview_hints_update,(void**)&original_preview_hints_update);
    (void)forge_hook_create((void*)0x6ad0e8,(void*)preview_update,(void**)&original_preview_update);
    (void)forge_hook_create((void*)0x46e964,(void*)appearance,(void**)&original_appearance);
}

#include "forge_summary.inc"

#include "forge_set_badges.inc"

#include "weapon_tree.inc"
