/* Native weapon tree; crafting is delegated to the stock smith state machine. */
#include "weapon_tree_data.inc"
enum { TREE_ROWS=14, TREE_STEP=31, TREE_X=448, TREE_Y=96, TREE_WIDTH=796 };
static bool weapon_tree_filtered=true;
static bool effect_picker;
enum { FILTER_MAIN, FILTER_STATUS, FILTER_RARITY, FILTER_ORDER };
enum { ORDER_TREE, ORDER_RAW, ORDER_ELEMENT, ORDER_AFFINITY };
enum { TREE_RAW=10 };
static unsigned filter_page,effect_choice,tree_effect,tree_rarity,tree_order;
static const char *const rarity_names[]={"All","Rare 1","Rare 2","Rare 3","Rare 4","Rare 5","Rare 6","Rare 7","Rare 8","Rare 9","Rare 10","Rare X"};
static const char *const effect_names[]={"All","Fire","Water","Thunder","Dragon","Ice","Poison","Paralysis","Sleep","Blast","Raw"};
static const uint8_t status_order[]={0,TREE_RAW,1,2,3,4,5,6,7,8,9};
static const char *const order_names[]={"Tree","Raw","Elemental Dmg","Affinity"};
static const char *const filter_titles[]={"Filter / Sort","Status","Rarity","Ordered By"};
static const unsigned filter_counts[]={4,sizeof(status_order),sizeof(rarity_names)/sizeof(*rarity_names),sizeof(order_names)/sizeof(*order_names)};
static uint16_t tree_effects[10877];
static int16_t tree_keys[10877];
static bool order_valid;
static Addr weapon_tree_badges[(TREE_ROWS+4)/5];
static Addr weapon_tree_owner,weapon_tree_canvas,weapon_tree_cards[20],weapon_tree_lines[TREE_ROWS],weapon_tree_actions;
static unsigned weapon_tree_selected,weapon_tree_start,weapon_tree_end,weapon_tree_row,weapon_tree_last,weapon_tree_action;
static bool weapon_tree_popup,weapon_tree_dirty;
static uint8_t weapon_tree_ready[10877];
static Addr weapon_tree_upgrades[10877];
static unsigned weapon_tree_preview_id,weapon_tree_preview_node;
static uint32_t weapon_tree_card_vtable[25];
static uint32_t weapon_tree_menu_vtable[25],weapon_tree_tree_cursor[9];
static uint32_t weapon_tree_native_positions[3][2],weapon_tree_native_vtables[3],weapon_tree_panel_vtables[3][25];
/* Page zero is materials. The remaining pages use the native zero-based cursor. */
static unsigned weapon_tree_panel_page;
static Addr weapon_tree_material_footer;
static float weapon_tree_frame_heights[2];
static uint32_t weapon_tree_panel_cursor[9];
static unsigned weapon_tree_transaction,weapon_tree_source,weapon_tree_class;
static bool weapon_tree_transaction_started,weapon_tree_upgrade_confirm,weapon_tree_panels_borrowed,weapon_tree_source_picker;
static unsigned weapon_tree_source_count,weapon_tree_source_choice;
static uint16_t weapon_tree_sources[2000];
static char weapon_tree_source_labels[9][96];
static int16_t weapon_tree_recipes[10877];
static uint8_t weapon_tree_owned[10877],weapon_tree_equipped[10877];
static uint8_t weapon_tree_native_recipes[1280][6];
static uint32_t weapon_tree_cursor[9];
static char weapon_tree_title[192],weapon_tree_labels[20][96],weapon_tree_values[TREE_ROWS][3][12];
static Addr weapon_tree_child(unsigned i){return FN(0x85cb3c,Addr(*)(Addr,unsigned))(weapon_tree_owner,i);}
bool native_weapon_tree_active(void){Addr m=LD32(0x1a99458);return !weapon_tree_transaction&&weapon_tree_owner&&valid(m)&&LD32(m+0x15c)==weapon_tree_owner&&LD32(weapon_tree_owner)==0x197d988&&LD8(weapon_tree_owner+4)==3&&LD8(weapon_tree_owner+0x4c)==0;}
static void weapon_tree_visible(Addr p,unsigned g,bool on){FN(0x74533c,void(*)(Addr,unsigned,unsigned))(LD32(p+0x24),g,on);}
Addr native_stats_overlay(void){Addr p=create(0x1a9a610);if(valid(p)){full_set_take_control(p);uint32_t temporary[11];Addr record=(Addr)(uintptr_t)temporary;FN(0x2daba4,void(*)(Addr))(record);ST16(record+4,1);ST16(record+6,1);FN(0x77fdf0,void(*)(Addr,Addr,Addr))(p,record,0);FN(0x2dad24,void(*)(Addr))(record);show(p);for(unsigned g=2;g<40;++g)weapon_tree_visible(p,g,false);for(unsigned j=1;j<=27;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,5,j,0);}return p;}
static Addr tree_camera;
static uint32_t tree_camera_base[3];
static void tree_camera_restore(void){
    if(valid(tree_camera)&&valid(weapon_tree_owner)&&valid(LD32(weapon_tree_owner+0x3210))&&
       LD32(LD32(weapon_tree_owner+0x3210)+4)==tree_camera&&LD32(tree_camera)==0x1930d90){
        ST32(tree_camera+0x3c,tree_camera_base[0]);
        ST32(tree_camera+0x44,tree_camera_base[1]);
        ST32(tree_camera+0x64,tree_camera_base[2]);
    }
    tree_camera=0;
}
static void tree_camera_fit(Addr camera){
    if(!valid(camera)||LD32(camera)!=0x1930d90)return;
    tree_camera=camera;
    tree_camera_base[0]=LD32(camera+0x3c);
    tree_camera_base[1]=LD32(camera+0x44);
    tree_camera_base[2]=LD32(camera+0x64);
    volatile float *v=(volatile float *)(uintptr_t)camera;
    float shift=(v[0x48/4]-v[0x68/4])*.245f;
    v[0x3c/4]*=1.6f;
    v[0x44/4]-=shift;v[0x64/4]-=shift;
}
/* The parchment is rotated 90 degrees. Keep the two hint labels upright
 * and restore the original transforms before returning to native dialogs. */
static const struct { unsigned group,index,offset; float value; } tree_layout[]={
    {6,0,0xa0,.56f},{6,0,0xa4,.56f},{7,0,0x90,213},{7,0,0xa4,1.98f},
    {7,2,0x80,0},{7,5,0x80,175},{7,2,0x84,50},{7,5,0x84,50},
    {7,2,0xb0,1.25f},{7,5,0xb0,1.25f},{7,2,0xb4,.72f},{7,5,0xb4,.72f},
    {7,4,0x80,-88},{7,7,0x80,-16},{7,4,0x84,220},{7,7,0x84,220},
    {7,8,0x80,-58},{7,11,0x80,219},
    {7,8,0x84,206},{7,11,0x84,206},{7,8,0xb0,1.25f},{7,11,0xb0,1.25f},
    {7,8,0xb4,.72f},{7,11,0xb4,.72f},{7,12,0x80,0}
};
static Addr tree_layout_owner;
static uint32_t tree_layout_saved[sizeof(tree_layout)/sizeof(tree_layout[0])];
static void tree_preview_layout(Addr hints,bool apply){
    if(!valid(hints)||LD32(hints)!=0x196ed38)return;
    for(unsigned i=0;i<sizeof(tree_layout)/sizeof(tree_layout[0]);++i){
        unsigned g=tree_layout[i].group,j=tree_layout[i].index,o=tree_layout[i].offset;
        Addr part=j?primitive(hints,g,j):bank(hints,g);
        if(!valid(part))continue;
        if(apply){
            if(tree_layout_owner!=hints)tree_layout_saved[i]=LD32(part+o);
            scalar(part,o,tree_layout[i].value);
        }else{
            ST32(part+o,tree_layout_saved[i]);ST32(part+0x54,LD32(part+0x54)|0x10000);
        }
    }
    tree_layout_owner=apply?hints:0;
}
static void tree_preview_restore(void){
    tree_camera_restore();
    if(tree_layout_owner&&valid(weapon_tree_owner)&&LD32(weapon_tree_owner)==0x197d988&&weapon_tree_child(24)==tree_layout_owner)
        tree_preview_layout(tree_layout_owner,false);
    tree_layout_owner=0;
}
/* Only the footer counts materials. Keep the smith's actual page index
 * unchanged so it always looks up the correct weapon-specific content. */
static void weapon_tree_footer(Addr stats,bool combined){
    if(!valid(stats))return;
    Addr pager=LD32(stats+0xa4),cursor=(Addr)(uintptr_t)weapon_tree_panel_cursor;
    if(!valid(pager))return;
    if(combined){
        Addr native=weapon_tree_owner+0x1f88;
        FN(0x74ed74,void(*)(Addr))(cursor);
        FN(0x74edec,void(*)(Addr,unsigned,unsigned,unsigned))(cursor,LD8(native+0xe)+1,1,0);
        ST8(cursor+0xd,weapon_tree_panel_page);
        ST32(pager+0x7c,cursor);
    }else if(LD32(pager+0x7c)==cursor)ST32(pager+0x7c,LD32(stats+0x4c));
}
/* Both recipes end at the same baseline. Reserve 32 units below their
 * last row for the stock pager strip, without scaling the row contents. */
static void weapon_tree_material_frames(bool borrow){
    for(unsigned i=0;i<2;++i){
        Addr frame=bank(weapon_tree_child(10+i),i?14:3);
        if(!valid(frame))continue;
        if(borrow)weapon_tree_frame_heights[i]=*(volatile float *)(uintptr_t)(frame+0xa4);
        scalar(frame,0xa4,weapon_tree_frame_heights[i]+(borrow?1.6f:0));
    }
}
static void weapon_tree_material_pager(void){
    if(!weapon_tree_material_footer)weapon_tree_material_footer=native_stats_overlay();
    Addr p=weapon_tree_material_footer;
    if(!valid(p))return;
    show(p);
    position(bank(p,1),36,328);
    weapon_tree_visible(p,0,false);
    weapon_tree_visible(p,3,true);
    position(bank(p,3),2,186);
    weapon_tree_visible(p,18,true);
    position(bank(p,18),188,198);
    FN(0x77e938,void(*)(Addr,Addr))(p,(Addr)(uintptr_t)weapon_tree_panel_cursor);
    Addr pager=LD32(p+0xa4);
    if(valid(pager)){ST32(pager+0x64,1);show(pager);}
}
static void weapon_tree_close(void){
    destroy(&weapon_tree_material_footer);
    tree_preview_restore();
    bool restore_ui=native_weapon_tree_active();
    for(unsigned i=0;i<(TREE_ROWS+4)/5;++i)destroy(&weapon_tree_badges[i]);weapon_tree_preview_id=0;weapon_tree_preview_node=65535;destroy(&weapon_tree_canvas);destroy(&weapon_tree_actions);
    for(unsigned i=0;i<20;++i)destroy(&weapon_tree_cards[i]);for(unsigned i=0;i<TREE_ROWS;++i)destroy(&weapon_tree_lines[i]);
    if(weapon_tree_panels_borrowed&&valid(weapon_tree_owner)){
        weapon_tree_material_frames(false);
        weapon_tree_footer(weapon_tree_child(5),false);
        const unsigned panels[]={5,10,11};for(unsigned i=0;i<3;++i){Addr p=weapon_tree_child(panels[i]);if(weapon_tree_native_vtables[i])ST32(p,weapon_tree_native_vtables[i]);Addr anchor=bank(p,(const unsigned[]){1,0,10}[i]);ST32(anchor+0x90,weapon_tree_native_positions[i][0]);ST32(anchor+0x94,weapon_tree_native_positions[i][1]);ST32(anchor+0x54,LD32(anchor+0x54)|0x10000);}
    }
    if(restore_ui){unsigned restore[]={2,5,7,10,24};for(unsigned i=0;i<5;++i)show(weapon_tree_child(restore[i]));Addr gui=LD32(weapon_tree_child(2)+0x24);ST32(gui+0x148,LD32(gui+0x148)|1u);ST8(weapon_tree_owner+0x3c,1);}
    weapon_tree_panels_borrowed=false;weapon_tree_transaction=0;
    weapon_tree_owner=0;effect_picker=false;filter_page=FILTER_MAIN;tree_order=tree_rarity=tree_effect=0;weapon_tree_popup=false;weapon_tree_source_picker=false;
}
static void weapon_tree_panels(bool borrow){
    weapon_tree_material_frames(borrow);
    if(!borrow){hide(weapon_tree_material_footer);weapon_tree_footer(weapon_tree_child(5),false);tree_preview_restore();}
    const unsigned panels[]={5,10,11};
    for(unsigned i=0;i<3;++i){Addr p=weapon_tree_child(panels[i]),anchor=bank(p,(const unsigned[]){1,0,10}[i]);
        if(borrow){weapon_tree_native_positions[i][0]=LD32(anchor+0x90);weapon_tree_native_positions[i][1]=LD32(anchor+0x94);weapon_tree_native_vtables[i]=LD32(p);for(unsigned v=0;v<25;++v)weapon_tree_panel_vtables[i][v]=LD32(LD32(p)+v*4);weapon_tree_panel_vtables[i][0x4c/4]=(Addr)(uintptr_t)full_set_widget_update;ST32(p,(Addr)(uintptr_t)weapon_tree_panel_vtables[i]);}
        else{ST32(p,weapon_tree_native_vtables[i]);ST32(anchor+0x90,weapon_tree_native_positions[i][0]);ST32(anchor+0x94,weapon_tree_native_positions[i][1]);ST32(anchor+0x54,LD32(anchor+0x54)|0x10000);}
    }weapon_tree_panels_borrowed=borrow;
}
static void weapon_tree_hide(void){
    hide(weapon_tree_canvas);hide(weapon_tree_actions);for(unsigned i=0;i<20;++i)hide(weapon_tree_cards[i]);for(unsigned i=0;i<TREE_ROWS;++i)hide(weapon_tree_lines[i]);for(unsigned i=0;i<(TREE_ROWS+4)/5;++i)hide(weapon_tree_badges[i]);
}
static void weapon_tree_tick(void){if(weapon_tree_owner&&forge_epoch-weapon_tree_last>2)weapon_tree_close();}
static void weapon_tree_record(Addr record,const WeaponTreeNode *n){FN(0x2daba4,void(*)(Addr))(record);ST16(record+4,n->type|((n->native==65535?0:n->level-1)<<5));ST16(record+6,n->native==65535?1:n->native);}
/* Folding only changes the visible order. Crafting always uses the real node. */
static unsigned weapon_tree_index,weapon_tree_total;
static uint16_t weapon_tree_visible_nodes[sizeof(weapon_tree_nodes)/sizeof(weapon_tree_nodes[0])];
static bool weapon_tree_open[sizeof(weapon_tree_nodes)/sizeof(weapon_tree_nodes[0])];
static char weapon_tree_origins[TREE_ROWS][96];
static char weapon_tree_affinity[TREE_ROWS][16];
static unsigned weapon_tree_node_at(unsigned index){return weapon_tree_visible_nodes[index];}
/* A known recipe remains visible when its ingredients have been spent.
 * A directly unlocked weapon can also start a line below a hidden parent. */
static bool weapon_tree_unlocked[10877];
static bool weapon_tree_included(unsigned i){
    return i!=65535&&(!weapon_tree_filtered||weapon_tree_unlocked[i])
        &&(!tree_rarity||weapon_tree_nodes[i].rarity==tree_rarity)
        &&(!tree_effect||(tree_effects[i]&(1u<<tree_effect)));
}
static bool weapon_tree_branch(unsigned i){
    if(tree_order)return false;
    const WeaponTreeNode *n=&weapon_tree_nodes[i];
    if(weapon_tree_included(n->parent)&&n->row==weapon_tree_nodes[n->parent].row)return false;
    for(unsigned j=i+1;j<weapon_tree_end&&weapon_tree_nodes[j].depth>n->depth;++j)
        if(weapon_tree_nodes[j].parent==i&&weapon_tree_included(j))return true;
    return false;
}
/* Sibling branches can appear in a different order than their catalog IDs. */
static int weapon_tree_page_row(unsigned node){
    for(unsigned r=0;r<TREE_ROWS&&weapon_tree_row+r<weapon_tree_total;++r)
        if(weapon_tree_node_at(weapon_tree_row+r)==node)return (int)r;
    return -1;
}
static float weapon_tree_indent(unsigned i){
    if(tree_order)return 0;
    unsigned depth=0;
    while(weapon_tree_page_row(weapon_tree_nodes[i].parent)>=0){
        ++depth;
        i=weapon_tree_nodes[i].parent;
    }
    return depth*10.0f+(weapon_tree_nodes[i].row?10.0f:0.0f);
}
const char *native_weapon_tree_action_hint(void){
    if(effect_picker)return "<ICON PAD_A> Select";
    if(weapon_tree_popup)return "<ICON PAD_A> Confirm";
    if(!weapon_tree_total)return 0;
    return weapon_tree_ready[weapon_tree_selected]?"<ICON PAD_A> Actions":0;
}
bool native_weapon_tree_can_fold(void){return !tree_order&&!weapon_tree_popup&&weapon_tree_total;}
const char *native_weapon_tree_filter_hint(void){
    if(effect_picker)return "<ICON ANALOG_RS> Reset";
    if(weapon_tree_popup)return 0;
    return (tree_effect||tree_rarity||tree_order)?"<ICON ANALOG_RS> Filter (on)":"<ICON ANALOG_RS> Filter";
}
/* Keep the main upgrade line first. Visit its forks in source-level order,
 * preserving catalog order for ties and keeping each nested branch together. */
static void weapon_tree_append_line(unsigned start,unsigned end){
    unsigned next=start;
    do{
        if(weapon_tree_included(next)){
            unsigned parent=weapon_tree_nodes[next].parent;
            while(weapon_tree_included(parent)){
                if(weapon_tree_branch(parent)&&!weapon_tree_open[parent])break;
                parent=weapon_tree_nodes[parent].parent;
            }
            if(!weapon_tree_included(parent)){
                if(next==weapon_tree_selected)weapon_tree_index=weapon_tree_total;
                weapon_tree_visible_nodes[weapon_tree_total++]=next;
            }
        }
        ++next;
    }while(next<end&&weapon_tree_nodes[next].row==weapon_tree_nodes[start].row);
    for(unsigned parent=start;parent<next;++parent){
        for(unsigned child=next;child<end;){
            unsigned limit=child+1;
            while(limit<end&&weapon_tree_nodes[limit].depth>weapon_tree_nodes[child].depth)++limit;
            if(weapon_tree_nodes[child].parent==parent)weapon_tree_append_line(child,limit);
            child=limit;
        }
    }
}
static int weapon_tree_affinity_value(Addr record,Addr hunter);
/* Sort every matching level, independent of collapsed branches. Keep the
 * native node IDs for previews, recipes and upgrade sources. */
static void weapon_tree_sort(void){
    Addr manager=LD32(0x1a85b58);
    Addr hunter=valid(manager)?FN(0x477454,Addr(*)(Addr))(manager):0;
    weapon_tree_total=0;
    for(unsigned i=weapon_tree_start;i<weapon_tree_end;++i){
        if(!weapon_tree_included(i))continue;
        int key=-32768;
        if(weapon_tree_nodes[i].native!=65535){
            uint32_t tmp[11];Addr record=(Addr)(uintptr_t)tmp;
            weapon_tree_record(record,&weapon_tree_nodes[i]);
            if(tree_order==ORDER_RAW)key=FN(0x2db7e0,unsigned(*)(Addr))(record);
            else if(tree_order==ORDER_AFFINITY)key=weapon_tree_affinity_value(record,hunter);
            else{
                key=0;
                for(unsigned slot=0;slot<2;++slot){
                    unsigned kind=FN(0x2db984,unsigned(*)(Addr,unsigned))(record,slot);
                    if(!kind||kind>9||(tree_effect&&kind!=tree_effect))continue;
                    int value=FN(0x2dba5c,unsigned(*)(Addr,unsigned))(record,slot);
                    if(value>key)key=value;
                }
            }
            FN(0x2dad24,void(*)(Addr))(record);
        }
        tree_keys[i]=key;
        unsigned at=weapon_tree_total++;
        while(at&&tree_keys[weapon_tree_visible_nodes[at-1]]<key){
            weapon_tree_visible_nodes[at]=weapon_tree_visible_nodes[at-1];
            --at;
        }
        weapon_tree_visible_nodes[at]=i;
    }
    order_valid=true;
}
static void weapon_tree_range(void){
    if(tree_order){
        if(!order_valid)weapon_tree_sort();
        weapon_tree_index=0;
        for(unsigned j=0;j<weapon_tree_total;++j)
            if(weapon_tree_node_at(j)==weapon_tree_selected){weapon_tree_index=j;break;}
    }else{
        weapon_tree_total=weapon_tree_index=0;
        for(unsigned root=weapon_tree_start;root<weapon_tree_end;){
            unsigned end=root+1;
            while(end<weapon_tree_end&&weapon_tree_nodes[end].root==root)++end;
            weapon_tree_append_line(root,end);
            root=end;
        }
        order_valid=true;
    }
    weapon_tree_selected=weapon_tree_total?weapon_tree_node_at(weapon_tree_index):weapon_tree_start;
    unsigned last=weapon_tree_total>TREE_ROWS?weapon_tree_total-TREE_ROWS:0;
    if(weapon_tree_row>last)weapon_tree_row=last;
    if(weapon_tree_index<weapon_tree_row)weapon_tree_row=weapon_tree_index;
    else if(weapon_tree_index>=weapon_tree_row+TREE_ROWS)weapon_tree_row=weapon_tree_index+1-TREE_ROWS;
    weapon_tree_dirty=true;
}
/* Material availability is separate from ownership. Fixed recipe ingredients are
 * reserved before counting any optional material-point contribution. */
static unsigned weapon_tree_stock(unsigned id){return FN(0x74fe8c,unsigned(*)(unsigned))(id);}
static unsigned weapon_tree_points(Addr recipe,bool upgrade){
    unsigned group=resource_value(recipe,upgrade?0x28:0x2c,0),points=0;if(!group||group>337)return 0;Addr data=LD32(0x1a583a8),list=LD32(data+0x414+group*8);unsigned count=LD32(data+0x418+group*8);if(count>2991||!valid(list))return 0;
    for(unsigned m=0;m<count;++m){unsigned id=LD16(list+m*2),stock=weapon_tree_stock(id);for(unsigned j=0;j<4;++j)if(resource_value(recipe,0x20,j)==id){unsigned used=resource_value(recipe,0x24,j);stock=stock>used?stock-used:0;}
        Addr item=FN(0x394228,Addr(*)(Addr,unsigned))(data,id);if(valid(item))points+=stock*LD16(item+0x24);
    }return points;
}
static bool weapon_tree_materials(Addr recipe,bool upgrade){
    if(!valid(recipe))return false;for(unsigned m=0;m<4;++m){unsigned item=resource_value(recipe,0x20,m),qty=resource_value(recipe,0x24,m);if(qty&&(!item||weapon_tree_stock(item)<qty))return false;}
    unsigned required=resource_value(recipe,upgrade?0x2c:0x30,0);
    return !required||weapon_tree_points(recipe,upgrade)>=required;
}
static void weapon_tree_catalog(void){
    unsigned type=LD16(weapon_tree_owner+0x5c),total=LD16(weapon_tree_owner+0x62);if(total>1280)total=1280;
    for(unsigned i=0;i<weapon_tree_count;++i){weapon_tree_unlocked[i]=false;weapon_tree_recipes[i]=-1;weapon_tree_upgrades[i]=0;weapon_tree_owned[i]=weapon_tree_equipped[i]=weapon_tree_ready[i]=0;}
    for(unsigned r=0;r<total;++r){
        const uint8_t *raw=(const uint8_t*)(uintptr_t)(weapon_tree_owner+0xcc+r*6);for(unsigned j=0;j<6;++j)weapon_tree_native_recipes[r][j]=raw[j];
        Addr recipe=FN(0x8f9658,Addr(*)(Addr,unsigned,unsigned))(weapon_tree_owner,type,raw[0]|raw[1]<<8);if(!valid(recipe))continue;
        /* Byte 2 selects the recipe variant. The final halfword is the zero-based forge level. */
        unsigned id=resource_value(recipe,0x18,raw[2]),level=1+(raw[4]|raw[5]<<8);
        for(unsigned n=0;n<weapon_tree_count;++n)if(weapon_tree_nodes[n].type==type&&weapon_tree_nodes[n].native==id&&weapon_tree_nodes[n].level==level){weapon_tree_recipes[n]=r;weapon_tree_ready[n]=weapon_tree_materials(recipe,false)?1:0;}
    }
    Addr save=LD32(0x1a97f78);
    for(unsigned r=0;r<4096;++r){Addr recipe=FN(0x90153c,Addr(*)(Addr,unsigned,unsigned))(weapon_tree_owner,type,r);if(!valid(recipe))break;unsigned id=resource_value(recipe,0x18,0),level=resource_value(recipe,0x1c,0);if(!id||!level)continue;
        /* The native upgrade list records discovery per weapon type and recipe. */
        bool seen=r<1024&&valid(save)&&FN(0x724b98,unsigned(*)(Addr,unsigned,unsigned))(save,type,r);
        for(unsigned n=0;n<weapon_tree_count;++n)if(weapon_tree_nodes[n].type==type&&weapon_tree_nodes[n].native==id&&weapon_tree_nodes[n].level==level&&weapon_tree_nodes[n].parent!=65535){
            if(seen)weapon_tree_unlocked[n]=true;
            bool ready=weapon_tree_materials(recipe,true);
            if(!(weapon_tree_ready[n]&2)||ready)weapon_tree_upgrades[n]=recipe;
            if(ready)weapon_tree_ready[n]|=2;
        }
    }
    Addr equipment=LD32(0x1a56fe8),manager=LD32(0x1a85b58);unsigned worn=valid(manager)?LD16(manager+0x84):65535;
    if(valid(equipment))for(unsigned r=0;r<2000;++r){Addr record=equipment+0x1c+r*44;unsigned flags=LD16(record+4),id=LD16(record+6);if((flags&31)!=type||!id)continue;
        for(unsigned n=0;n<weapon_tree_count;++n)if(weapon_tree_nodes[n].type==type&&weapon_tree_nodes[n].native==id&&weapon_tree_nodes[n].level==((flags>>5)&31)+1){if(weapon_tree_owned[n]<255)++weapon_tree_owned[n];if(worn==r)weapon_tree_equipped[n]=1;}
    }
    weapon_tree_start=0;
    while(weapon_tree_start<weapon_tree_count&&weapon_tree_nodes[weapon_tree_start].type!=type)++weapon_tree_start;
    weapon_tree_end=weapon_tree_start;
    while(weapon_tree_end<weapon_tree_count&&weapon_tree_nodes[weapon_tree_end].type==type)++weapon_tree_end;
    /* An upgrade consumes the exact previous model and level. */
    for(unsigned i=weapon_tree_start;i<weapon_tree_end;++i){
        unsigned parent=weapon_tree_nodes[i].parent;
        bool source=parent!=65535&&weapon_tree_owned[parent];
        if(!source)weapon_tree_ready[i]&=1;
        if(weapon_tree_recipes[i]>=0||weapon_tree_owned[i]||(source&&weapon_tree_upgrades[i]))
            weapon_tree_unlocked[i]=true;
    }
    order_valid=false;
    /* Read both native attributes once per catalog, including folded upgrades. */
    for(unsigned i=weapon_tree_start;i<weapon_tree_end;++i){
        tree_effects[i]=0;
        if(weapon_tree_nodes[i].native==65535)continue;
        uint32_t tmp[11];Addr record=(Addr)(uintptr_t)tmp;
        weapon_tree_record(record,&weapon_tree_nodes[i]);
        for(unsigned slot=0;slot<2;++slot){
            unsigned kind=FN(0x2db984,unsigned(*)(Addr,unsigned))(record,slot);
            if(kind&&kind<=9&&FN(0x2dba5c,unsigned(*)(Addr,unsigned))(record,slot))
                tree_effects[i]|=1u<<kind;
        }
        if(!tree_effects[i])tree_effects[i]=1u<<TREE_RAW;
        FN(0x2dad24,void(*)(Addr))(record);
    }
    weapon_tree_selected=weapon_tree_start;weapon_tree_range();
}
static void weapon_tree_node_font(Addr p,unsigned index,const char *label,float x,float y,unsigned size,float width,float height){unsigned length=0;for(const char *c=label;*c;++c)if((*c&0xc0)!=0x80)++length;while(size>12&&length*size*0.6f>width)--size;text(p,9,index,label);font_at(p,9,index,x,y,size,width,height);}
static void weapon_tree_rect(unsigned index,float x,float y,float width,float height,unsigned colour){
    if(index>=70)return;unsigned w=index/10,g=17+index%10;
    if(!weapon_tree_lines[w])weapon_tree_lines[w]=native_stats_overlay();Addr p=weapon_tree_lines[w];if(!valid(p))return;show(p);
    weapon_tree_visible(p,1,true);weapon_tree_visible(p,0,false);weapon_tree_visible(p,5,true);position(bank(p,1),0,0);position(bank(p,5),0,0);
    FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,5,g,1);
    Addr r=primitive(p,5,g);full_scalar(r,0x80,x);full_scalar(r,0x84,y);full_scalar(r,0xb4,width);full_scalar(r,0xb8,height);FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,5,g,colour);
}
static void weapon_tree_chevron(Addr p,float x,float y,bool open){
    static const float right[]={13,117,0,141},down[]={16,0,68,26};
    weapon_tree_visible(p,5,true);position(bank(p,5),0,0);
    FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,5,4,1);
    FN(0x746f84,void(*)(Addr,unsigned,unsigned,const float*))(LD32(p+0x24),5,4,open?down:right);
    Addr image=primitive(p,5,4);
    float area[]={open?14:8,open?8:14};
    full_set_image(image,x-area[0]/2,y+16-area[1]/2,14);
    FN(0xc4fbf4,void(*)(Addr,const float*))(image,area);
    FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,5,4,0xffffffff);
}
/* Each connector widget also owns an unused native weapon gauge. Scale the
 * entire group so the hilt, frame and all seven colours share one transform. */
static void weapon_tree_gauge(unsigned card,Addr record,const WeaponTreeNode *n,float y){

    if(!weapon_tree_lines[card])weapon_tree_lines[card]=native_stats_overlay();
    Addr p=weapon_tree_lines[card];if(!valid(p))return;
    show(p);weapon_tree_visible(p,0,false);weapon_tree_visible(p,1,true);
    position(bank(p,1),0,0);
    ST32(LD32(p+0x24)+0x14c,LD32(LD32(weapon_tree_canvas+0x24)+0x14c)+0x3000);
    if(n->native!=65535){
        /* The stock forge labels affinity with text. Pair it with the native window glint. */
        static const float spark[]={136,4,169,37};
        weapon_tree_visible(p,5,true);position(bank(p,5),0,0);
        FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,5,5,1);
        FN(0xc4faf0,void(*)(Addr,unsigned))(primitive(p,5,5),8);
        FN(0x746f84,void(*)(Addr,unsigned,unsigned,const float*))(LD32(p+0x24),5,5,spark);
        full_set_image(primitive(p,5,5),TREE_X+532,y+6,20);
        FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,5,5,0xffffffff);
    }
    unsigned i=n-weapon_tree_nodes;
    if(weapon_tree_branch(i))
        weapon_tree_chevron(p,TREE_X+5+weapon_tree_indent(i),y,weapon_tree_open[i]);
    if(weapon_tree_ready[i]&1){
        static const float hammer[]={56,324,84,352};
        FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,5,6,1);
        set_badges_sprite(p,5,6,TREE_X+weapon_tree_indent(i)+10,y+1,12,hammer,0xff40dfff);
    }
    if(n->type==11||n->type==13||n->type==17||n->native==65535)return;
    weapon_tree_visible(p,2,true);
    FN(0x7859f4,void(*)(Addr,Addr))(p,record);
    for(unsigned j=1;j<=52;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,2,j,j>=11&&j<=19);
    position(bank(p,2),TREE_X+601-110*.6f,y+16-98*.64f);
    scalar(bank(p,2),0xa0,.6f);scalar(bank(p,2),0xa4,.64f);
}
/* Populate the game's own weapon and recipe dialogs. The temporary row is
 * restored immediately; no physical equipment or inventory is changed. */
static void weapon_tree_paint_stats(void){
    hide(weapon_tree_material_footer);
    const WeaponTreeNode *n=&weapon_tree_nodes[weapon_tree_selected];if(n->native==65535){hide(weapon_tree_child(5));hide(weapon_tree_child(10));hide(weapon_tree_child(11));return;}
    Addr self=weapon_tree_owner,row=self+0x28d4;uint8_t saved[48];for(unsigned j=0;j<48;++j){saved[j]=LD8(row+j);ST8(row+j,0);}unsigned cursor=LD8(self+0x1f71);ST8(self+0x1f71,0);ST16(row+2,n->native);ST8(row+9,n->level-1);
    int r=weapon_tree_recipes[weapon_tree_selected];Addr recipe=0;bool upgrade=false;
    if(r>=0){const uint8_t *raw=weapon_tree_native_recipes[r];recipe=FN(0x8f9658,Addr(*)(Addr,unsigned,unsigned))(self,n->type,raw[0]|raw[1]<<8);}
    if(valid(weapon_tree_upgrades[weapon_tree_selected])&&(weapon_tree_ready[weapon_tree_selected]==2||!valid(recipe))){upgrade=true;recipe=weapon_tree_upgrades[weapon_tree_selected];}
    if(valid(recipe)){
        for(unsigned j=0;j<4;++j){ST16(row+20+j*4,resource_value(recipe,0x20,j));ST8(row+22+j*4,resource_value(recipe,0x24,j));}
        unsigned group=resource_value(recipe,upgrade?0x28:0x2c,0);ST16(row+6,group);ST8(row+10,resource_value(recipe,upgrade?0x2c:0x30,0));
        Addr data=group?FN(0x394fbc,Addr(*)(Addr,unsigned))(LD32(0x1a583a8),group):0;if(valid(data))ST8(row+8,LD8(data+10));
    }
    ST8(self+0x39,0);ST8(self+0x3a,0);ST8(self+0x1f95,weapon_tree_panel_page?weapon_tree_panel_page-1:0);
    FN(0x8f9b18,void(*)(Addr,unsigned))(self,0);FN(0x8fa3d8,void(*)(Addr))(self);
    for(unsigned j=0;j<48;++j)ST8(row+j,saved[j]);ST8(self+0x1f71,cursor);
    const unsigned panels[]={5,10,11};for(unsigned i=0;i<3;++i)FN(LD32(weapon_tree_native_vtables[i]+0x4c),void(*)(Addr))(weapon_tree_child(panels[i]));
    Addr stats=weapon_tree_child(5);
    Addr materials=weapon_tree_child(10),types=weapon_tree_child(11);
    if(weapon_tree_panel_page)weapon_tree_panel_page=LD8(self+0x1f95)+1;
    weapon_tree_footer(stats,true);
    if(weapon_tree_panel_page){
        hide(materials);hide(types);
        if(!LD8(stats+0x18))show(stats);
        position(bank(stats,1),36,328);
    }else{
        weapon_tree_material_pager();
        hide(stats);
        position(bank(materials,0),36,328);position(bank(types,10),36,294);
        if(!valid(recipe)){hide(materials);hide(types);}
    }
}
/* Mirror the smith's 0x8f9fec preview on a temporary loadout. Recalculate
 * each candidate independently so weapon-specific skills and caps apply. */
static int weapon_tree_affinity_value(Addr record,Addr hunter){
    int value=(int16_t)FN(0x2db88c,int(*)(Addr))(record);
    if(!valid(hunter))return value;
    uint32_t temporary[0x560/4];
    Addr preview=(Addr)(uintptr_t)temporary;
    FN(0x46e354,void(*)(Addr))(preview);
    FN(0x46e43c,void(*)(Addr))(preview);
    FN(0x46e600,void(*)(Addr,Addr))(preview,hunter);
    FN(0x46fd98,void(*)(Addr,unsigned))(preview,0);
    FN(0x46e964,void(*)(Addr,Addr,unsigned,unsigned))(preview,record,65535,0);
    FN(0x46e580,void(*)(Addr,unsigned))(preview,1);
    FN(0x46fc24,void(*)(Addr))(preview);
    /* Native affinity renderer (0x785fd0) uses stat 16 when modified. */
    if((uint16_t)FN(0x2e1bb0,unsigned(*)(Addr,unsigned))(preview+4,16)){
        value=FN(0x2e173c,int(*)(Addr,unsigned))(preview+4,16);
        if(value>100)value=100;
    }
    FN(0x46e50c,void(*)(Addr))(preview);
    return value;
}
static void weapon_tree_paint(void){
    const WeaponTreeNode *selected=&weapon_tree_nodes[weapon_tree_selected];
    if(!weapon_tree_canvas){weapon_tree_canvas=create(0x1a9bfc8);if(!valid(weapon_tree_canvas))return;Addr p=weapon_tree_canvas;if(!weapon_tree_menu_vtable[0]){for(unsigned v=0;v<25;++v)weapon_tree_menu_vtable[v]=LD32(LD32(p)+v*4);weapon_tree_menu_vtable[0x4c/4]=(Addr)(uintptr_t)full_set_widget_update;}ST32(p,(Addr)(uintptr_t)weapon_tree_menu_vtable);FN(0x74ed74,void(*)(Addr))((Addr)(uintptr_t)weapon_tree_tree_cursor);ST32(p+0x54,(Addr)(uintptr_t)weapon_tree_tree_cursor);ST32(p+0x98,7);FN(0x7c4120,void(*)(Addr,unsigned))(p,1);show(p);hide(LD32(p+0xb4));}
    Addr canvas=weapon_tree_canvas;show(canvas);position(bank(canvas,0),TREE_X-12,TREE_Y-44);ST32(canvas+0x5c,9);FN(0x7c5500,void(*)(Addr,unsigned))(canvas,9);scalar(bank(canvas,1),0xa0,(TREE_WIDTH+4)/20.0f);scalar(bank(canvas,1),0xa4,(TREE_ROWS*TREE_STEP+54)/20.0f);full_scalar(primitive(canvas,14,1),0xb4,TREE_WIDTH);full_scalar(primitive(canvas,14,2),0xb4,TREE_WIDTH);
    Addr gui=LD32(canvas+0x24);for(unsigned g=3;g<LD32(gui+0x298);++g)weapon_tree_visible(canvas,g,g==14);
    unsigned k=append(weapon_tree_title,0,weapon_tree_class_names[selected->type]);
    if(tree_effect){k=append(weapon_tree_title,k," / ");k=append(weapon_tree_title,k,effect_names[tree_effect]);}
    if(tree_rarity){
        k=append(weapon_tree_title,k," / R");
        k=tree_rarity==11?append(weapon_tree_title,k,"X"):number(weapon_tree_title,k,tree_rarity);
    }
    if(tree_order){
        k=append(weapon_tree_title,k," / By ");
        k=append(weapon_tree_title,k,tree_order==ORDER_ELEMENT?"Elem":order_names[tree_order]);
    }
    k=append(weapon_tree_title,k,weapon_tree_filtered?" (Unlocked)":" (All)");
    if(weapon_tree_total>TREE_ROWS){
        k=append(weapon_tree_title,k,"  <ICON PAD_ZL> ");
        k=number(weapon_tree_title,k,weapon_tree_index/TREE_ROWS+1);
        k=append(weapon_tree_title,k,"/");
        k=number(weapon_tree_title,k,(weapon_tree_total+TREE_ROWS-1)/TREE_ROWS);
        k=append(weapon_tree_title,k," <ICON PAD_ZR>");
    }
    append(weapon_tree_title+k,0,weapon_tree_filtered?"  <ICON PAD_Y> Show all":"  <ICON PAD_Y> Unlocked");
    text(canvas,14,3,weapon_tree_title);
    for(unsigned w=0;w<TREE_ROWS;++w)if(weapon_tree_lines[w]){weapon_tree_visible(weapon_tree_lines[w],2,false);for(unsigned j=4;j<=6;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(weapon_tree_lines[w],5,j,0);for(unsigned j=17;j<=26;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(weapon_tree_lines[w],5,j,0);}
    for(unsigned w=0;w<(TREE_ROWS+4)/5;++w){if(!weapon_tree_badges[w])weapon_tree_badges[w]=native_stats_overlay();Addr badges=weapon_tree_badges[w];if(valid(badges)){show(badges);Addr gui=LD32(badges+0x24);ST32(gui+0x14c,LD32(LD32(canvas+0x24)+0x14c)+0x4000);weapon_tree_visible(badges,0,false);weapon_tree_visible(badges,11,true);position(bank(badges,1),TREE_X,TREE_Y+w*5*TREE_STEP);position(bank(badges,11),0,0);for(unsigned j=0;j<=10;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(badges,11,j,0);for(unsigned g=19;g<=23;++g)weapon_tree_visible(badges,g,false);}}
    Addr manager=LD32(0x1a85b58);
    Addr hunter=valid(manager)?FN(0x477454,Addr(*)(Addr))(manager):0;
    unsigned card=0,line=0;
    for(unsigned at=weapon_tree_row;at<weapon_tree_total&&at<weapon_tree_row+TREE_ROWS;++at){
        unsigned i=weapon_tree_node_at(at);const WeaponTreeNode *n=&weapon_tree_nodes[i];
        float x=TREE_X,y=TREE_Y+card*TREE_STEP,indent=weapon_tree_indent(i);
        if(card)weapon_tree_rect(line++,TREE_X-10,y-1,TREE_WIDTH,2,0xb0404040);
        int parent_row=tree_order?-1:weapon_tree_page_row(n->parent);
        bool off_page=parent_row<0&&(tree_order?n->parent!=65535:weapon_tree_included(n->parent));
        if(parent_row>=0){
            float px=x+weapon_tree_indent(n->parent)+4;
            float py=TREE_Y+parent_row*TREE_STEP+(weapon_tree_branch(n->parent)?23:15);
            float end=x+indent+(weapon_tree_branch(i)?-3:18);
            if(!weapon_tree_branch(n->parent))weapon_tree_rect(line++,px,py,14,2,0xff909090);
            weapon_tree_rect(line++,px,py,2,y+17-py,0xff909090);
            if(end>px)weapon_tree_rect(line++,px,y+15,end-px,2,0xff909090);
        }
        if(!weapon_tree_cards[card]){weapon_tree_cards[card]=create(0x1a9c780);if(!valid(weapon_tree_cards[card]))continue;if(!weapon_tree_card_vtable[0]){for(unsigned v=0;v<25;++v)weapon_tree_card_vtable[v]=LD32(LD32(weapon_tree_cards[card])+v*4);weapon_tree_card_vtable[0x4c/4]=(Addr)(uintptr_t)full_set_widget_update;}ST32(weapon_tree_cards[card],(Addr)(uintptr_t)weapon_tree_card_vtable);ST32(weapon_tree_cards[card]+0xb4,2);}
        Addr p=weapon_tree_cards[card],gui=LD32(p+0x24);if(!LD8(p+0x18))show(p);ST32(gui+0x14c,LD32(LD32(canvas+0x24)+0x14c)+0x2000);
        for(unsigned g=1;g<LD32(gui+0x298);++g)weapon_tree_visible(p,g,g==1||g==2||g==9);
        hide(LD32(p+0x98));hide(LD32(p+0x9c));hide(LD32(p+0xb0));position(bank(p,0),x,y);position(bank(p,1),-10,1);scalar(bank(p,1),0xa0,TREE_WIDTH/20.0f);scalar(bank(p,1),0xa4,(TREE_STEP-2)/20.0f);position(bank(p,2),0,0);position(bank(p,9),0,0);
        for(unsigned j=3;j<=10;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,1,j,0);
        for(unsigned j=1;j<=4;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,9,j,1);FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,1,2,i==weapon_tree_selected?0xdf00abd4:0x00101018);
        uint32_t temporary[11];Addr record=(Addr)(uintptr_t)temporary;weapon_tree_record(record,n);FN(0x76ea38,void(*)(Addr,unsigned,unsigned,Addr,unsigned,unsigned))(p,9,2,record,1,1);full_set_image(primitive(p,9,2),indent+16,6,20);if(!weapon_tree_ready[i])FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,9,2,0xff555555);
        unsigned label_end=append(weapon_tree_labels[card],0,n->name);label_end=append(weapon_tree_labels[card],label_end," Lv ");number(weapon_tree_labels[card],label_end,n->level);weapon_tree_node_font(p,3,weapon_tree_labels[card],indent+42,16,17,(off_page?237:382)-indent,24);
        /* Signed native affinity, independent of the selected weapon's details page. */
        if(n->native!=65535){
            int affinity=weapon_tree_affinity_value(record,hunter);
            char *label=weapon_tree_affinity[card];
            unsigned len=signed_number(label,0,affinity);
            append(label,len,"%");
            weapon_tree_visible(p,13,true);position(bank(p,13),0,0);
            for(unsigned j=1;j<=4;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,13,j,j==1||j==3);
            text(p,13,3,label);font_at(p,13,3,555,16,15,65,22);
            FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,13,3,affinity>0?0xff40ff40:affinity<0?0xff5050ff:0xffffffff);
        }
        /* Only the name follows the branch. Reuse the stock list's spare text pairs
         * for attack and the two element/status columns, including dual blades. */
        FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,9,3,0xffffffff);
        text(p,9,4,"");
        if(off_page){
            const WeaponTreeNode *parent=&weapon_tree_nodes[n->parent];
            char *origin=weapon_tree_origins[card];
            unsigned len=append(origin,0,"From ");
            len=append(origin,len,parent->name);
            len=append(origin,len," Lv ");
            len=number(origin,len,parent->level);
            weapon_tree_visible(p,14,true);position(bank(p,14),285,0);
            for(unsigned j=1;j<=4;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,14,j,j==1||j==3);
            float width=n->type==18?106:137;
            scalar(bank(p,14),0xa0,width<len*6.5f?width/(len*6.5f):1);
            text(p,14,3,origin);font_at(p,14,3,0,16,13,300,20);
        }
        weapon_tree_gauge(card,record,n,y);
        static const float sword_uv[]={192,160,224,192};
        float stat_offset=n->type==18?264:294;
        set_badges_sprite(p,10,2,134+stat_offset,7,17,sword_uv,0xffffffff);
        FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,9,4,0xffffffff);
        for(unsigned col=0;col<3;++col){
            unsigned g=10+col,kind=col?FN(0x2db984,unsigned(*)(Addr,unsigned))(record,col-1):0;
            unsigned value=col?FN(0x2dba5c,unsigned(*)(Addr,unsigned))(record,col-1):FN(0x2db7e0,unsigned(*)(Addr))(record);
            if(col&&(!kind||kind>9||!value))continue;
            float x=stat_offset+(col?197+(col-1)*37:152);
            weapon_tree_visible(p,g,true);position(bank(p,g),0,0);
            for(unsigned j=1;j<=4;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,g,j,j==1||j==4||(j==3&&col)||(j==2&&!col));
            if(col){
                /* Same message table and glyph IDs as the native weapon details. */
                const char *glyph=FN(0x75bc4c,const char *(*)(Addr,unsigned,unsigned))(LD32(0x1a99220),9,LD32(0x18301b4+kind*4));
                text(p,g,3,glyph);font_at(p,g,3,x-17,15,16,18,22);
                FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,g,3,0xffffffff);
            }
            number(weapon_tree_values[card][col],0,value);
            text(p,g,4,weapon_tree_values[card][col]);font_at(p,g,4,x,16,14,col?20:30,22);
            FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,g,4,0xffffffff);
        }
        /* Native material-row sprites provide independent owned and equipped badges. */
        Addr badges=weapon_tree_badges[card/5];if(valid(badges)){unsigned g=19+card%5;weapon_tree_visible(badges,g,true);position(bank(badges,g),indent+16,(card%5)*TREE_STEP);for(unsigned j=1;j<=5;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(badges,g,j,j==1||j==2||j==4||(j==3&&weapon_tree_owned[i])||(j==5&&weapon_tree_equipped[i]));
            for(unsigned j=0;j<3;++j)FN(0xc4faf0,void(*)(Addr,unsigned))(primitive(badges,g,(const unsigned[]){1,2,4}[j]),LD32(primitive(badges,5,4)+0x100));
            FN(0x750570,void(*)(Addr,Addr,unsigned,unsigned,unsigned,unsigned))(badges,record,g,1,2,4);for(unsigned j=0;j<3;++j)full_set_image(primitive(badges,g,(const unsigned[]){1,2,4}[j]),718-indent+j*14,10,12);
            static const float box_uv[]={96,64,128,96};if(weapon_tree_owned[i])set_badges_sprite(badges,g,3,12,18,10,box_uv,0xff3232a0);
            text(badges,g,5,weapon_tree_equipped[i]?"E":"");font_at(badges,g,5,17,0,11,12,16);FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(badges,g,5,0xff00ffff);}

        FN(0x2dad24,void(*)(Addr))(record);++card;
    }
    for(unsigned i=card;i<20;++i)hide(weapon_tree_cards[i]);
    if(weapon_tree_total)weapon_tree_paint_stats();
    else{
        hide(weapon_tree_material_footer);
        unsigned len=append(weapon_tree_title,0,weapon_tree_filtered?"No unlocked weapons":"No weapons");
        if(tree_effect){len=append(weapon_tree_title,len,"  /  ");len=append(weapon_tree_title,len,effect_names[tree_effect]);}
        if(tree_rarity){len=append(weapon_tree_title,len,"  /  ");len=append(weapon_tree_title,len,rarity_names[tree_rarity]);}
        if(weapon_tree_filtered)append(weapon_tree_title,len,"    <ICON PAD_Y> Show all");
        text(canvas,14,3,weapon_tree_title);
        hide(weapon_tree_child(5));hide(weapon_tree_child(10));hide(weapon_tree_child(11));
    }
    weapon_tree_dirty=false;
}
/* The stock update rewrites the preview ID from its hidden first row. Override
 * that request before the renderer runs, rather than a frame afterwards. */
static void weapon_tree_preview_prepare(Addr preview){
    const WeaponTreeNode *n=&weapon_tree_nodes[weapon_tree_selected];if(n->native==65535)return;unsigned model=n->type*65536u+n->native;
    bool changed=weapon_tree_preview_id!=model;if(!valid(LD32(preview+4)))FN(0x6abd14,void(*)(Addr))(preview);
    ST32(preview+0x48,n->type);ST32(preview+0x4c,n->native);ST32(preview+0x50,0);ST32(preview+0x54,0);ST32(preview+0x70,65535);ST8(preview+0x35,0);ST8(preview+0x37,0);
    if(changed||weapon_tree_preview_node!=weapon_tree_selected||LD32(preview+0x3c)!=2){if(changed)ST32(preview+0x2c,0);ST32(preview+0x3c,1);weapon_tree_preview_id=model;weapon_tree_preview_node=weapon_tree_selected;}
}
static void weapon_tree_hints(Addr hints){if(valid(hints)){
    tree_preview_layout(hints,true);
    FN(0x78e7d8,void(*)(Addr,unsigned,const char*))(hints,1,"<ICON ANALOG_RS_L>/<ICON ANALOG_RS_R> Rotate");FN(0x78e854,void(*)(Addr,unsigned,const char*))(hints,1,"<ICON ANALOG_RS_U>/<ICON ANALOG_RS_D> Zoom");FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(hints,7,9,0);text(hints,7,10,"<ICON ANALOG_RS_L>/<ICON ANALOG_RS_R> Rotate");text(hints,7,12,"<ICON ANALOG_RS_U>/<ICON ANALOG_RS_D> Zoom");weapon_tree_visible(hints,17,false);weapon_tree_visible(hints,18,false);}}
static unsigned weapon_tree_parent_sources(void){
    weapon_tree_source_count=0;
    const WeaponTreeNode *n=&weapon_tree_nodes[weapon_tree_selected];if(n->parent==65535)return 2000;const WeaponTreeNode *p=&weapon_tree_nodes[n->parent];Addr equipment=LD32(0x1a56fe8);if(!valid(equipment))return 2000;
    for(unsigned i=0;i<2000;++i){Addr record=equipment+0x1c+i*44;unsigned flags=LD16(record+4);if((flags&31)==p->type&&LD16(record+6)==p->native&&((flags>>5)&31)+1==p->level)weapon_tree_sources[weapon_tree_source_count++]=i;}return weapon_tree_source_count?weapon_tree_sources[0]:2000;
}
static void weapon_tree_resume(void){
    Addr self=weapon_tree_owner;unsigned selected=weapon_tree_selected;weapon_tree_transaction=0;weapon_tree_upgrade_confirm=false;weapon_tree_preview_id=0;weapon_tree_preview_node=65535;
    ST8(self+4,3);ST8(self+5,0);ST8(self+6,0);ST8(self+0x4c,0);ST8(self+0x4d,weapon_tree_class);
    FN(0x8f2c90,void(*)(Addr))(self);ST8(self+5,0);
    /* We skip the native list transition at 0x8f4334. Release its cursor
     * freeze so the next material picker redraws the highlight and footer. */
    ST8(self+0x2d5c,LD8(self+0x2d5c)&~8u);
    FN(0x8f9a04,unsigned(*)(Addr))(self);FN(0x8f53e4,void(*)(Addr,unsigned,unsigned))(self,0,1);FN(0x8f8648,void(*)(Addr))(self);FN(0x8fc2c8,void(*)(Addr))(self);
    weapon_tree_catalog();weapon_tree_selected=selected;weapon_tree_range();weapon_tree_panels(true);FN(0x85ea84,void(*)(void))();
}
static bool weapon_tree_begin(unsigned action,uint32_t(*original)(Addr),uint32_t *result){
    Addr self=weapon_tree_owner;const WeaponTreeNode *n=&weapon_tree_nodes[weapon_tree_selected];int recipe=weapon_tree_recipes[weapon_tree_selected];unsigned source=weapon_tree_parent_sources();
    if(action==1&&weapon_tree_source_picker&&weapon_tree_source_choice<weapon_tree_source_count)source=weapon_tree_sources[weapon_tree_source_choice];
    if(action>1||!(weapon_tree_ready[weapon_tree_selected]&(1u<<action))||(action==0&&recipe<0)||(action==1&&source==2000)){weapon_tree_source_picker=false;return false;}
    weapon_tree_source_picker=false;weapon_tree_class=LD8(self+0x4d);weapon_tree_source=source;weapon_tree_transaction=action+1;weapon_tree_transaction_started=false;weapon_tree_upgrade_confirm=false;
    destroy(&weapon_tree_actions);weapon_tree_popup=false;weapon_tree_hide();weapon_tree_panels(false);
    if(!action){
        for(unsigned j=0;j<6;++j)ST8(self+0xcc+j,weapon_tree_native_recipes[recipe][j]);ST8(self+0xcf,255);ST16(self+0x62,1);ST16(self+0x68,0);ST16(self+0x6a,0);ST8(self+0x3c,1);ST16(self+0x5c,n->type);
        FN(0x8f9a04,unsigned(*)(Addr))(self);FN(0x8f53e4,void(*)(Addr,unsigned,unsigned))(self,0,1);FN(0x8f8648,void(*)(Addr))(self);FN(0x8fc2c8,void(*)(Addr))(self);
    }else{
        ST8(self+4,7);ST8(self+5,0);ST8(self+6,0);FN(0x8f2b30,void(*)(Addr))(self);
        ST8(self+0x20bc,source%10);ST8(self+0x20bd,source%100/10);ST16(self+0x20c0,source/100);
        FN(0x8ff02c,void(*)(Addr,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned))(self,source/100,source%100,1,0,0,0,0);FN(0x9026b8,void(*)(Addr))(self);FN(0x902784,void(*)(Addr))(self);
    }
    *result=original(self);
    if(action){
        bool found=false;for(unsigned i=0,count=LD16(self+0x64);i<count&&i<8;++i){Addr row=self+0x28d4+i*48;if(!LD16(row)&&LD16(row+2)==n->native&&LD8(row+9)+1==n->level){ST8(self+0x1f71,i);found=true;break;}}
        if(LD8(self+5)!=25||!found){weapon_tree_resume();return true;}
        FN(0x8f9b18,void(*)(Addr,unsigned))(self,0);FN(0x8fa3d8,void(*)(Addr))(self);FN(0x8fc2c8,void(*)(Addr))(self);FN(0x8f8e48,void(*)(Addr))(self);weapon_tree_upgrade_confirm=true;
    }
    return true;
}
static bool weapon_tree_transaction_frame(Addr self,uint32_t(*original)(Addr),uint32_t *result){
    weapon_tree_last=forge_epoch;
    if(weapon_tree_upgrade_confirm){
        weapon_tree_upgrade_confirm=false;Addr input=LD32(0x1a8c670);unsigned offsets[]={0x6bfc,0x6c34,0x6bf4},saved[3];for(unsigned i=0;i<3;++i){saved[i]=LD32(input+offsets[i]);ST32(input+offsets[i],0x2000);}*result=original(self);for(unsigned i=0;i<3;++i)ST32(input+offsets[i],saved[i]);
    }else *result=original(self);
    unsigned sub=LD8(self+5),detail=LD8(self+6);if(weapon_tree_transaction==1){if(sub)weapon_tree_transaction_started=true;if(!sub)weapon_tree_resume();}
    else{if(detail)weapon_tree_transaction_started=true;if(sub==1||(sub==25&&!detail&&weapon_tree_transaction_started))weapon_tree_resume();}
    return true;
}
static void weapon_tree_effect_draw(Addr p){
    unsigned count=filter_counts[filter_page],rows=count>9?9:count;
    unsigned first=effect_choice>8?effect_choice-8:0;
    position(bank(p,0),TREE_X+240,110);
    FN(0x74edec,void(*)(Addr,unsigned,unsigned,unsigned))((Addr)(uintptr_t)weapon_tree_cursor,rows,1,0);
    ST8((Addr)(uintptr_t)weapon_tree_cursor+0xd,effect_choice-first);
    FN(0x7c5500,void(*)(Addr,unsigned))(p,rows);
    static char title[48];
    unsigned k=append(title,0,filter_titles[filter_page]);
    if(count>9){
        k=append(title,k,"    ");k=number(title,k,effect_choice+1);
        k=append(title,k," / ");number(title,k,count);
    }
    text(p,14,3,title);
    for(unsigned row=0;row<rows;++row){
        unsigned index=first+row,g=(const unsigned[]){3,4,5,6,9,10,11,13,31}[row];
        char *label=weapon_tree_source_labels[row];
        unsigned len=0;
        if(filter_page==FILTER_MAIN){
            if(index==3)append(label,0,"Done");
            else{
                const char *value=(const char *[]){effect_names[tree_effect],rarity_names[tree_rarity],order_names[tree_order]}[index];
                len=append(label,0,filter_titles[index+1]);
                len=append(label,len,": ");len=append(label,len,index==2&&tree_order==ORDER_ELEMENT?"Element":value);
                append(label,len,"  ▼");
            }
        }else if(filter_page==FILTER_RARITY)append(label,0,rarity_names[index]);
        else if(filter_page==FILTER_ORDER)append(label,0,order_names[index]);
        else{
            unsigned kind=status_order[index];
            if(kind&&kind<TREE_RAW){
                const char *glyph=FN(0x75bc4c,const char *(*)(Addr,unsigned,unsigned))(LD32(0x1a99220),9,LD32(0x18301b4+kind*4));
                len=append(label,0,glyph);len=append(label,len,"  ");
            }
            append(label,len,effect_names[kind]);
        }
        text(p,g,1,label);
        FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,g,1,index==effect_choice?0xff40dfff:0xffffffff);
    }
}
static void weapon_tree_popup_draw(void){
    if(!weapon_tree_actions){weapon_tree_actions=create(0x1a9bfc8);if(!valid(weapon_tree_actions))return;FN(0x74ed74,void(*)(Addr))((Addr)(uintptr_t)weapon_tree_cursor);ST32(weapon_tree_actions+0x54,(Addr)(uintptr_t)weapon_tree_cursor);ST32(weapon_tree_actions+0x98,7);FN(0x7c4120,void(*)(Addr,unsigned))(weapon_tree_actions,1);show(weapon_tree_actions);hide(LD32(weapon_tree_actions+0xb4));}
    Addr p=weapon_tree_actions;position(bank(p,0),weapon_tree_source_picker?896:TREE_X-12,weapon_tree_source_picker?110:224);FN(0x74edec,void(*)(Addr,unsigned,unsigned,unsigned))((Addr)(uintptr_t)weapon_tree_cursor,3,1,0);ST8((Addr)(uintptr_t)weapon_tree_cursor+0xd,weapon_tree_action);ST32(p+0x5c,9);FN(0x7c5500,void(*)(Addr,unsigned))(p,3);text(p,14,3,"Forge / Upgrade");
    if(effect_picker){weapon_tree_effect_draw(p);return;}
    if(weapon_tree_source_picker){
        unsigned start=weapon_tree_source_choice/9*9,count=weapon_tree_source_count-start;if(count>9)count=9;
        FN(0x74edec,void(*)(Addr,unsigned,unsigned,unsigned))((Addr)(uintptr_t)weapon_tree_cursor,count,1,0);ST8((Addr)(uintptr_t)weapon_tree_cursor+0xd,weapon_tree_source_choice-start);FN(0x7c5500,void(*)(Addr,unsigned))(p,count);text(p,14,3,"Choose owned weapon");
        Addr manager=LD32(0x1a85b58);unsigned worn=valid(manager)?LD16(manager+0x84):65535;
        for(unsigned i=0;i<count;++i){unsigned source=weapon_tree_sources[start+i],k=append(weapon_tree_source_labels[i],0,"Box #");k=number(weapon_tree_source_labels[i],k,source+1);if(source==worn)append(weapon_tree_source_labels[i],k,"  Equipped");unsigned group=(const unsigned[]){3,4,5,6,9,10,11,13,31}[i];text(p,group,1,weapon_tree_source_labels[i]);FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,group,1,start+i==weapon_tree_source_choice?0xff40dfff:0xffffffff);}return;
    }
    const WeaponTreeNode *n=&weapon_tree_nodes[weapon_tree_selected];bool ready[]={(weapon_tree_ready[weapon_tree_selected]&1)!=0,n->parent!=65535&&weapon_tree_owned[n->parent]&&(weapon_tree_ready[weapon_tree_selected]&2),true};
    for(unsigned i=0;i<3;++i){text(p,3+i,1,ready[i]?(const char*[]){"Forge from scratch","Upgrade owned weapon","Close"}[i]:(const char*[]){"<COL 808080FF>Forge from scratch</COL>","<COL 808080FF>Upgrade owned weapon</COL>","Close"}[i]);FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,3+i,1,ready[i]?(i==weapon_tree_action?0xff40dfff:0xffffffff):0xff777777);}
}
static bool weapon_tree_frame(Addr self,uint32_t(*original)(Addr),uint32_t *result){
    if(weapon_tree_owner==self&&weapon_tree_transaction)return weapon_tree_transaction_frame(self,original,result);
    if(LD8(self+4)!=3||LD8(self+0x4c)!=0){if(weapon_tree_owner==self)weapon_tree_close();return false;}
    if(LD8(self+5))return false;
    if(!weapon_tree_owner && !(smith_flags & WEAPON_TREE_UI))return false;
    if(!weapon_tree_owner){weapon_tree_filtered=true;weapon_tree_owner=self;for(unsigned i=0;i<weapon_tree_count;++i)weapon_tree_open[i]=false;weapon_tree_panel_page=0;weapon_tree_panels(true);weapon_tree_catalog();ST8(self+0x3b,0);FN(0x85ea84,void(*)(void))();}
    if(weapon_tree_owner!=self)return false;weapon_tree_last=forge_epoch;
    Addr input=LD32(0x1a8c670);if(!valid(input))return false;unsigned pressed=LD32(input+0x6bfc);
    /* Use native repeat only for vertical tree navigation, before filtering preview-stick input. */
    if(!weapon_tree_popup)pressed|=LD32(input+0x6c34)&0x50u;
    unsigned p=menu_pressed(pressed);
    bool was_popup=weapon_tree_popup,was_ready=weapon_tree_ready[weapon_tree_selected]!=0;
    bool filter=forge_input_isPressed(5)||forge_input_isKeyPressed(62);
    if(effect_picker){
        unsigned count=filter_counts[filter_page];
        if(p&0x10)effect_choice=(effect_choice+count-1)%count;
        if(p&0x40)effect_choice=(effect_choice+1)%count;
        if(filter||(filter_page==FILTER_MAIN&&((p&0x4000)||((p&0x2000)&&effect_choice==3)))){
            if(filter)tree_rarity=tree_effect=tree_order=0;
            destroy(&weapon_tree_actions);effect_picker=weapon_tree_popup=false;
            if(filter||!order_valid){weapon_tree_selected=65535;weapon_tree_row=0;}
            weapon_tree_range();
        }else if(filter_page==FILTER_MAIN&&(p&0x2000)){
            filter_page=effect_choice+1;
            if(filter_page==FILTER_STATUS){
                for(unsigned i=0;i<sizeof(status_order);++i)if(status_order[i]==tree_effect)effect_choice=i;
            }else effect_choice=filter_page==FILTER_RARITY?tree_rarity:tree_order;
        }else if(p&0x6000){
            if(p&0x2000){
                if(filter_page==FILTER_STATUS)tree_effect=status_order[effect_choice];
                else if(filter_page==FILTER_RARITY)tree_rarity=effect_choice;
                else tree_order=effect_choice;
                order_valid=false;
            }
            effect_choice=filter_page-1;filter_page=FILTER_MAIN;
        }
    }else if(filter&&!weapon_tree_popup){
        weapon_tree_hide();effect_choice=0;filter_page=FILTER_MAIN;
        effect_picker=true;weapon_tree_popup=true;
    }else if(p&0x4000){if(weapon_tree_popup){if(weapon_tree_source_picker)weapon_tree_source_picker=false;else{destroy(&weapon_tree_actions);weapon_tree_popup=false;weapon_tree_dirty=true;}}else{weapon_tree_close();*result=original(self);return true;}}
    else if(weapon_tree_popup){
        if(weapon_tree_source_picker){
            if(p&0x10)weapon_tree_source_choice=(weapon_tree_source_choice+weapon_tree_source_count-1)%weapon_tree_source_count;if(p&0x40)weapon_tree_source_choice=(weapon_tree_source_choice+1)%weapon_tree_source_count;
            if((p&0x2000)&&weapon_tree_begin(1,original,result))return true;
        }else{
            if(p&0x50){
                do{weapon_tree_action=(weapon_tree_action+((p&0x10)?2:1))%3;}
                while(weapon_tree_action<2&&!(weapon_tree_ready[weapon_tree_selected]&(1u<<weapon_tree_action)));
            }
            if(p&0x2000){
                if(weapon_tree_action==1&&weapon_tree_parent_sources()!=2000&&weapon_tree_source_count>1){weapon_tree_source_picker=true;weapon_tree_source_choice=0;}
                else if(weapon_tree_action<2&&weapon_tree_begin(weapon_tree_action,original,result))return true;
                else if(weapon_tree_action==2){destroy(&weapon_tree_actions);weapon_tree_popup=false;weapon_tree_dirty=true;}
            }
        }
    }
    else if(weapon_tree_total&&weapon_tree_nodes[weapon_tree_selected].native!=65535&&(p&0x300)){
        unsigned count=1+LD8(self+0x1f96);
        weapon_tree_panel_page=(weapon_tree_panel_page+((p&0x200)?1:count-1))%count;
        weapon_tree_paint_stats();
    }
    else if(p&0x8000){
        weapon_tree_filtered=!weapon_tree_filtered;order_valid=false;
        if(!weapon_tree_filtered)for(unsigned a=weapon_tree_selected;a!=65535;a=weapon_tree_nodes[a].parent)weapon_tree_open[a]=true;
        weapon_tree_range();
        FN(0x85ea84,void(*)(void))();
    }
    else if(!weapon_tree_total){ /* Only Back and Show all are available. */ }
    else if(p&0x2000){
        if(weapon_tree_ready[weapon_tree_selected]){
            weapon_tree_hide();
            weapon_tree_popup=true;weapon_tree_action=(weapon_tree_ready[weapon_tree_selected]&1)?0:1;
        }
    }
    else{unsigned old=weapon_tree_selected;const WeaponTreeNode *n=&weapon_tree_nodes[old];
        if(!tree_order&&(p&0x1000)){
            unsigned branch=old;
            while(!weapon_tree_branch(branch)&&weapon_tree_included(weapon_tree_nodes[branch].parent))
                branch=weapon_tree_nodes[branch].parent;
            if(weapon_tree_branch(branch)){
                weapon_tree_selected=branch;
                weapon_tree_open[branch]=!weapon_tree_open[branch];
            }
            weapon_tree_range();
        }else if(forge_input_isPressed(8)||forge_input_isPressed(9)){
            unsigned pages=(weapon_tree_total+TREE_ROWS-1)/TREE_ROWS;
            unsigned page=(weapon_tree_index/TREE_ROWS+(forge_input_isPressed(9)?1:pages-1))%pages;
            weapon_tree_row=page*TREE_ROWS;
            unsigned next=weapon_tree_row+weapon_tree_index%TREE_ROWS;
            weapon_tree_selected=weapon_tree_node_at(next<weapon_tree_total?next:weapon_tree_total-1);
        }else if(!tree_order&&(p&0x80)&&weapon_tree_included(n->parent))weapon_tree_selected=n->parent;
        else if(!tree_order&&(p&0x20)){
            if(weapon_tree_branch(old)&&!weapon_tree_open[old]){weapon_tree_open[old]=true;weapon_tree_range();}
            else for(unsigned j=weapon_tree_index+1;j<weapon_tree_total;++j){
                unsigned child=weapon_tree_node_at(j);
                if(weapon_tree_nodes[child].parent==old){weapon_tree_selected=child;break;}
            }
        }else if((p&0x10)&&weapon_tree_index)weapon_tree_selected=weapon_tree_node_at(weapon_tree_index-1);
        else if((p&0x40)&&weapon_tree_index+1<weapon_tree_total)weapon_tree_selected=weapon_tree_node_at(weapon_tree_index+1);
        if(old!=weapon_tree_selected&&!(p&0x1000))weapon_tree_range();
    }
    if(was_popup!=weapon_tree_popup||was_ready!=(weapon_tree_ready[weapon_tree_selected]!=0))
        FN(0x85ea84,void(*)(void))();
    if(weapon_tree_dirty&&!weapon_tree_popup)weapon_tree_paint();
    unsigned offsets[]={0x6bfc,0x6c34,0x6bf4},saved[3];for(unsigned i=0;i<3;++i){saved[i]=LD32(input+offsets[i]);ST32(input+offsets[i],0);}*result=original(self);for(unsigned i=0;i<3;++i)ST32(input+offsets[i],saved[i]);
    unsigned hidden[]={2,6,7};for(unsigned i=0;i<3;++i)hide(weapon_tree_child(hidden[i]));Addr gui=LD32(weapon_tree_child(2)+0x24);ST32(gui+0x148,LD32(gui+0x148)&~1u);
    if(!weapon_tree_total){if(effect_picker)weapon_tree_popup_draw();hide(weapon_tree_child(24));ST8(self+0x3b,0);return true;}
    if(!LD8(weapon_tree_child(24)+0x18))show(weapon_tree_child(24));ST8(self+0x3b,1);
    Addr model=LD32(self+0x3210);const WeaponTreeNode *selected=&weapon_tree_nodes[weapon_tree_selected];if(valid(model)&&selected->native!=65535){ST32(model+0x48,selected->type);ST32(model+0x4c,selected->native);}
    weapon_tree_hints(weapon_tree_child(24));if(weapon_tree_popup)weapon_tree_popup_draw();return true;
}
