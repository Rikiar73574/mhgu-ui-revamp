/* Independent native widgets: the original per-piece dialogs are never resized. */
static Addr full_set_stats,full_set_materials[5],piece_list_icons;
static unsigned piece_list_family;
static Addr full_set_compare[2];
static char full_set_current_values[6][24];
static void full_set_comparison_columns(Addr stats);
static Addr full_set_skill_columns[5];
static int16_t full_set_piece_points[5][206],full_set_skill_totals[206];
static uint8_t full_set_skill_trees[206];
static unsigned full_set_skill_count;
static char full_set_skill_labels[6][5][24];
static void full_set_skills_collect(void);
static void full_set_skills_draw(Addr stats);
static uint32_t full_set_vtable[25];
static float full_set_frame_scale[5];
static void full_set_widget_update(Addr p){FN(0x76e4d8,void(*)(Addr))(p);}
static void full_set_take_control(Addr p){
    if(!full_set_vtable[0]){for(unsigned i=0;i<25;++i)full_set_vtable[i]=LD32(LD32(p)+i*4);full_set_vtable[0x4c/4]=(Addr)(uintptr_t)full_set_widget_update;}
    ST32(p,(Addr)(uintptr_t)full_set_vtable);
}
static void full_scalar(Addr p,unsigned offset,float value){union{float f;uint32_t u;}v={value};ST32(p+offset,v.u);}

static unsigned full_set_family,full_set_material_count;
static bool full_set_painted,full_set_owned;
static unsigned full_set_painted_page;
static int full_set_defense[2],full_set_current_defense,full_set_resist[5],full_set_current_resist[5];
static uint8_t full_set_levels[5],full_set_slots[5];
static uint16_t full_set_items[20],full_set_needed[20];
static char full_set_quantities[20][32];
static uint32_t full_set_records[5][11];
static char full_set_name[96],full_set_values[6][96],full_set_level_label[96];
static Addr primitive(Addr widget,unsigned group,unsigned index) {Addr b=bank(widget,group);return valid(b)&&valid(LD32(b+0xd8))?LD32(LD32(b+0xd8)+index*4):0;}
static void full_set_image(Addr image,float x,float y,float size){
    if(!valid(image)||LD32(image)!=0x198fcc8)return;
    float area[2]={size,size};FN(0xc4fa8c,void(*)(Addr,unsigned))(image,0);FN(0xc4fbf4,void(*)(Addr,const float*))(image,area);
    full_scalar(image,0x80,x);full_scalar(image,0x84,y);full_scalar(image,0x90,0);full_scalar(image,0x94,0);
}
static void font_at(Addr widget,unsigned group,unsigned index,float x,float y,unsigned size,float width,float height) {
    Addr f=primitive(widget,group,index);if(!valid(f)||LD32(f)!=0x198fdc8)return;
    uint32_t font[2]={size,size};float area[2]={width,height};
    FN(0xc534e4,void(*)(Addr,const uint32_t*))(f,font);FN(0xc53528,void(*)(Addr,const float*))(f,area);
    full_scalar(f,0x80,x);full_scalar(f,0x84,y);ST32(f+0xf0,LD32(f+0xf0)|0x10000);
}
static unsigned signed_number(char *s,unsigned n,int v) {if(v<0){n=append(s,n,"-");v=-v;}return number(s,n,(unsigned)v);}
static unsigned resource_value(Addr resource,unsigned offset,unsigned arg) {return FN(LD32(LD32(resource)+offset),unsigned(*)(Addr,unsigned))(resource,arg);}
static Addr piece_recipe(unsigned family,unsigned slot){
    if(!(forge_available[family]&(1u<<slot)))return 0;
    const uint8_t *raw=forge_recipes[family][slot];
    return FN(0x8f9658,Addr(*)(Addr,unsigned,unsigned))(forge_owner,slot+1,raw[0]|raw[1]<<8);
}
static void full_set_hide(void) {set_badges_hide();full_set_painted=false;full_set_family=0;hide(piece_list_icons);for(unsigned i=0;i<2;++i)hide(full_set_compare[i]);for(unsigned i=0;i<5;++i)hide(full_set_skill_columns[i]);hide(full_set_stats);for(unsigned i=0;i<5;++i)hide(full_set_materials[i]);}
static void full_set_unload(void) {
    set_badges_unload();
    for(unsigned i=0;i<5;++i)destroy(&full_set_skill_columns[i]);
    for(unsigned i=0;i<2;++i)destroy(&full_set_compare[i]);
    destroy(&piece_list_icons);piece_list_family=0;
    destroy(&full_set_stats);for(unsigned i=0;i<5;++i)destroy(&full_set_materials[i]);
    for(unsigned i=0;i<5;++i)if(full_set_records[i][0]){FN(0x2dad24,void(*)(Addr))((Addr)(uintptr_t)full_set_records[i]);full_set_records[i][0]=0;}
    full_set_family=0;
}
static void full_set_collect(void) {
    full_set_defense[0]=full_set_defense[1]=0;full_set_current_defense=0;full_set_material_count=0;full_set_owned=true;
    for(unsigned e=0;e<5;++e)full_set_resist[e]=full_set_current_resist[e]=0;
    Addr manager=LD32(0x1a85b58),equipment=LD32(0x1a56fe8);
    for(unsigned slot=0;slot<5;++slot){
        Addr record=(Addr)(uintptr_t)full_set_records[slot];
        if(LD32(record))FN(0x2dad24,void(*)(Addr))(record);
        FN(0x2daba4,void(*)(Addr))(record);full_set_levels[slot]=full_set_slots[slot]=0;
        unsigned id=forge_families[forge_family].pieces[slot];
        if(id){
            ST16(record+4,slot+1);ST16(record+6,id);
            Addr resource=FN(0x33f03c,Addr(*)(Addr,Addr))(LD32(0x1a56b18),record);
            if(valid(resource)){
                unsigned max=resource_value(resource,0x94,0);if(!max||max>32)max=1;full_set_levels[slot]=max;
                full_set_slots[slot]=FN(0x2db5c4,unsigned(*)(Addr))(record);
                full_set_defense[0]+=FN(0x2dbe74,int(*)(Addr))(record);
                for(unsigned e=0;e<5;++e)full_set_resist[e]+=FN(0x2dbf78,int(*)(Addr,unsigned))(record,e);
                ST16(record+4,(slot+1)|((max-1)<<5));full_set_defense[1]+=FN(0x2dbe74,int(*)(Addr))(record);ST16(record+4,slot+1);
            }
            if(!set_piece_owned(slot,id)){
                full_set_owned=false;
                Addr recipe=piece_recipe(forge_family,slot);
                if(valid(recipe))for(unsigned c=0;c<4;++c){
                    unsigned item=resource_value(recipe,0x20,c),quantity=resource_value(recipe,0x24,c);if(!item||!quantity)continue;
                    unsigned i=0;while(i<full_set_material_count&&full_set_items[i]!=item)++i;
                    if(i==full_set_material_count){if(i==20)continue;full_set_items[i]=item;full_set_needed[i]=0;++full_set_material_count;}
                    full_set_needed[i]+=quantity;
                }
            }
        }
        if(valid(manager)&&valid(equipment)){
            unsigned index=LD16(manager+0x84+(slot+1)*2);
            if(index<2000){Addr worn=equipment+0x1c+index*44;if((LD16(worn+4)&31)==slot+1){
                full_set_current_defense+=FN(0x2dbe74,int(*)(Addr))(worn);
                for(unsigned e=0;e<5;++e)full_set_current_resist[e]+=FN(0x2dbf78,int(*)(Addr,unsigned))(worn,e);
            }}
        }
    }
    full_set_skills_collect();
    full_set_family=forge_family;
    forge_log_trace("[full-set] %s: defense %d -> %d / %d, materials %u, levels %u/%u/%u/%u/%u",forge_families[forge_family].name,full_set_current_defense,full_set_defense[0],full_set_defense[1],full_set_material_count,full_set_levels[0],full_set_levels[1],full_set_levels[2],full_set_levels[3],full_set_levels[4]);
}
static void full_set_comparison(unsigned at,int current,int target) {
    signed_number(full_set_current_values[at],0,current);signed_number(full_set_values[at],0,target);
}
static void full_set_draw(void) {
    hide(piece_list_icons);
    if(full_set_family!=forge_family){full_set_collect();full_set_painted=false;}
    if(!full_set_stats){full_set_stats=create(0x1a9a610);if(!valid(full_set_stats)){full_set_stats=0;return;}full_set_take_control(full_set_stats);}
    Addr stats=full_set_stats;if(!LD8(stats+0x18))show(stats);hide(child(5));hide(child(10));
    FN(0x77e6f0,void(*)(Addr))(child(5));
    Addr anchor=bank(child(5),1);position(bank(stats,1),*(volatile float *)(uintptr_t)(anchor+0x90),*(volatile float *)(uintptr_t)(anchor+0x94));
    if(full_set_painted&&full_set_painted_page==full_set_page)return;
    full_set_painted=true;full_set_painted_page=full_set_page;
    /* Initialize the stock armor header, defense and resistance groups. */
    Addr representative=0;for(unsigned s=0;s<5&&!representative;++s)if(forge_families[forge_family].pieces[s])representative=(Addr)(uintptr_t)full_set_records[s];
    if(!representative)return;
    FN(0x77fdf0,void(*)(Addr,Addr,Addr))(stats,representative,0);
    /* Restore only the dividers that belong above the native pager. */
    for(unsigned j=1;j<=27;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(stats,5,j,j!=19&&j!=20&&j!=21&&j!=27);
    Addr gui=LD32(stats+0x24);
    for(unsigned g=2;g<40;++g)FN(0x74533c,void(*)(Addr,unsigned,unsigned))(gui,g,g==3||g==5||g==11||g==17||g==18||(g>=19&&g<=23));
    unsigned n=append(full_set_name,0,forge_families[forge_family].name);append(full_set_name,n," (Full Set)");text(stats,17,3,full_set_name);font_at(stats,17,3,40,0,20,320,26);
    for(unsigned i=1;i<=7;++i)if(i!=3&&i!=4)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(stats,17,i,i==5||i==6);
    Addr body=(Addr)(uintptr_t)full_set_records[1];
    if(!full_set_levels[1])body=representative;
    FN(0x76ea38,void(*)(Addr,unsigned,unsigned,Addr,unsigned,unsigned))(stats,17,2,body,1,1);
    FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(stats,17,2,1);
    full_set_image(primitive(stats,17,2),4,4,24);
    /* Keep the native inset black/gray armor-icon frame. */
    for(unsigned i=5;i<=6;++i){Addr frame=primitive(stats,17,i);float inset=i==5?2:0;
        full_scalar(frame,0x80,inset);full_scalar(frame,0x84,inset);full_scalar(frame,0xb4,i==5?28:32);full_scalar(frame,0xb8,i==5?28:32);
    }
    for(unsigned j=17;j<=27;++j){
        Addr divider=primitive(stats,5,j);if(LD32(divider)!=0x198fc48)continue;
        full_scalar(divider,0x80,j==17?64:j<22?-6:188);
        full_scalar(divider,0x84,j==17?54:j<22?82+(j-18)*28:26+(j-22)*28);
        full_scalar(divider,0xb4,j==17?112:j<22?182:178);full_scalar(divider,0xb8,2);
    }
    /* The slot breakdown is one block: retain only its outer native dividers. */
    for(unsigned j=17;j<=21;++j){
        Addr divider=primitive(stats,5,j);if(LD32(divider)!=0x198fc48)continue;
        FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(stats,5,j,j==17||j==18);
        full_scalar(divider,0x80,-6);full_scalar(divider,0xb4,182);
    }
    unsigned low=32,high=0;for(unsigned i=0;i<5;++i)if(full_set_levels[i]){if(full_set_levels[i]<low)low=full_set_levels[i];if(full_set_levels[i]>high)high=full_set_levels[i];}
    if(!full_set_page)append(full_set_level_label,0,"Lv 1");else {n=append(full_set_level_label,0,"Lv Max (");n=number(full_set_level_label,n,low);if(low!=high){n=append(full_set_level_label,n," - ");n=number(full_set_level_label,n,high);}append(full_set_level_label,n,")");}
    text(stats,17,4,full_set_level_label);font_at(stats,17,4,4,34,18,170,24);
    int target=full_set_defense[full_set_page==1];full_set_comparison(0,full_set_current_defense,target);text(stats,5,2,full_set_values[0]);font_at(stats,5,1,-2,58,18,90,25);font_at(stats,5,2,174,60,16,42,24);
    FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(stats,5,2,FN(0x760e90,unsigned(*)(Addr,unsigned))(0,target>full_set_current_defense?6:target<full_set_current_defense?3:0));
    text(stats,5,3,"Slots");font_at(stats,5,3,-2,88,16,80,24);
    for(unsigned i=4;i<=6;++i)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(stats,5,i,0);
    for(unsigned e=0;e<5;++e){full_set_comparison(e+1,full_set_current_resist[e],full_set_resist[e]);text(stats,5,8+e*2,full_set_values[e+1]);font_at(stats,5,7+e*2,204,32+e*28,16,102,24);font_at(stats,5,8+e*2,360,32+e*28,16,32,24);
        FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(stats,5,8+e*2,FN(0x760e90,unsigned(*)(Addr,unsigned))(0,full_set_resist[e]>full_set_current_resist[e]?6:full_set_resist[e]<full_set_current_resist[e]?3:0));}
    position(bank(stats,11),74,94);for(unsigned j=0;j<=10;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(stats,11,j,0);
    position(bank(stats,18),188,185);FN(0x77e938,void(*)(Addr,Addr))(stats,forge_owner+0x1f88);ST32(LD32(stats+0xa4)+0x64,1);show(LD32(stats+0xa4));
    for(unsigned s=0;s<5;++s){unsigned g=19+s;if(!full_set_levels[s]){FN(0x74533c,void(*)(Addr,unsigned,unsigned))(gui,g,0);continue;}position(bank(stats,g),0,s*13);
        Addr record=(Addr)(uintptr_t)full_set_records[s];
        FN(0xc4faf0,void(*)(Addr,unsigned))(primitive(stats,g,1),LD32(primitive(stats,17,2)+0x100));
        for(unsigned j=2;j<=4;++j)FN(0xc4faf0,void(*)(Addr,unsigned))(primitive(stats,g,j),LD32(primitive(stats,5,4)+0x100));
        FN(0x76ea38,void(*)(Addr,unsigned,unsigned,Addr,unsigned,unsigned))(stats,g,1,record,1,1);
        for(unsigned j=1;j<=4;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(stats,g,j,1);
        FN(0x750570,void(*)(Addr,Addr,unsigned,unsigned,unsigned,unsigned))(stats,record,g,2,3,4);
        for(unsigned i=1;i<=4;++i)full_set_image(primitive(stats,g,i),i==1?0:18+(i-2)*14,0,i==1?12:10);
        text(stats,g,5,"");
    }
    FN(0x74edec,void(*)(Addr,unsigned,unsigned,unsigned))(forge_owner+0x1f88,4,1,0);ST8(forge_owner+0x1f95,full_set_page);hide(child(6));
    for(unsigned i=0;i<5;++i)hide(full_set_skill_columns[i]);
    if(full_set_page>=2){for(unsigned i=0;i<2;++i)hide(full_set_compare[i]);full_set_skills_draw(stats);}else full_set_comparison_columns(stats);
    /* The armor detail layout supplies native frames, item sprites and text. */
    unsigned count=full_set_material_count,widgets=(count+4)/5;if(!widgets)widgets=1;
    float line=count>10?17.0f:count>5?23.0f:28.0f;unsigned size=count>10?14:count>5?16:18;
    for(unsigned w=0;w<5;++w){if(w>=widgets){hide(full_set_materials[w]);continue;}
        if(!full_set_materials[w]){full_set_materials[w]=create(0x1a9a610);if(valid(full_set_materials[w])){full_set_take_control(full_set_materials[w]);full_set_frame_scale[w]=*(volatile float *)(uintptr_t)(bank(full_set_materials[w],0)+0xa4);}}Addr p=full_set_materials[w];if(!valid(p))continue;if(!LD8(p+0x18))show(p);
        FN(0x77fdf0,void(*)(Addr,Addr,Addr))(p,representative,0);
        Addr q=LD32(p+0x24);for(unsigned g=2;g<40;++g)FN(0x74533c,void(*)(Addr,unsigned,unsigned))(q,g,g==5||g==11||g==17||(g>=19&&g<=23));
        Addr anchor=bank(child(10),0);position(bank(p,1),*(volatile float *)(uintptr_t)(anchor+0x90),*(volatile float *)(uintptr_t)(anchor+0x94));
        text(p,17,3,full_set_owned?"Full Set Owned":"Req. Mats. (Full Set)");font_at(p,17,3,4,0,16,222,25);
        text(p,17,4,count?"Owned/Needed":"");font_at(p,17,4,238,0,16,138,25);
        for(unsigned j=3;j<=4;++j)FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,17,j,FN(0x760e90,unsigned(*)(Addr,unsigned))(0,5));
        for(unsigned j=1;j<=7;++j)if(j!=3&&j!=4)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,17,j,0);
        FN(0x74533c,void(*)(Addr,unsigned,unsigned))(q,0,!w);
        if(w){FN(0x74533c,void(*)(Addr,unsigned,unsigned))(q,17,0);}
        float height=40+count*line+12;scalar(bank(p,0),0xa4,full_set_frame_scale[w]*(height>206?height/206:1));
        for(unsigned j=0;j<=27;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,5,j,0);
        /* Reuse the native gray rectangles, sized to span each material row. */
        for(unsigned j=0;j<6;++j){
            unsigned index=17+j;Addr divider=primitive(p,5,index);
            if(LD32(divider)!=0x198fc48)continue;
            bool visible=j?w*5+j-1<count:!w;
            FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,5,index,visible);
            full_scalar(divider,0x80,-4);full_scalar(divider,0x84,j?32+(w*5+j)*line:22);
            full_scalar(divider,0xb4,368);full_scalar(divider,0xb8,2);
        }
        position(bank(p,11),8,40);for(unsigned j=0;j<=10;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,11,j,0);
        for(unsigned row=0;row<5;++row){unsigned i=w*5+row,g=19+row,num=(const unsigned[]){2,8,10,12,14}[row];
            if(i>=count){FN(0x74533c,void(*)(Addr,unsigned,unsigned))(q,g,0);continue;}
            float row_y=i*line,text_y=line-size-2;
            position(bank(p,g),0,row_y);Addr item=FN(0x394228,Addr(*)(Addr,unsigned))(LD32(0x1a583a8),full_set_items[i]);if(!valid(item))continue;
            Addr name=FN(0xd84114,Addr(*)(Addr,unsigned))(LD32(0x1a583ac),LD32(item+8)*2);
            unsigned owned=FN(0x74fe8c,unsigned(*)(unsigned))(full_set_items[i]),colour=FN(0x760e90,unsigned(*)(Addr,unsigned))(0,owned<full_set_needed[i]?3:0);
            FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,g,1,1);FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,g,5,1);
            FN(0x76ea08,void(*)(Addr,unsigned,unsigned,Addr))(p,g,5,name);font_at(p,g,5,26,text_y,size,236,24);FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,g,5,colour);
            for(unsigned j=2;j<=4;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,g,j,0);
            FN(0xc4faf0,void(*)(Addr,unsigned))(primitive(p,g,1),LD32(primitive(p,17,2)+0x100));
            FN(0x76e6a8,void(*)(Addr,unsigned,unsigned,unsigned,unsigned))(p,g,1,0,LD8(item+0x18));FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,g,1,FN(0x760d3c,unsigned(*)(Addr,unsigned,unsigned))(0,LD8(item+0x19),1));
            full_set_image(primitive(p,g,1),0,1,16);
            char *label=full_set_quantities[i];unsigned k=number(label,0,owned);k=append(label,k," / ");number(label,k,full_set_needed[i]);
            FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,5,num,1);text(p,5,num,label);font_at(p,5,num,360,34+row_y+text_y,size,120,24);FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,5,num,colour);
        }
    }
}

/* Native armor sprites alongside the actual forge recipe names. */
static void piece_list_draw(void) {
    if(!piece_list_icons){piece_list_icons=create(0x1a9a610);if(!valid(piece_list_icons)){piece_list_icons=0;return;}full_set_take_control(piece_list_icons);}
    Addr p=piece_list_icons;if(!LD8(p+0x18))show(p);
    if(piece_list_family==forge_family){
        static const unsigned groups[]={3,4,5,6,9};
        for(unsigned i=0;i<piece_count();++i){text(forge_menu,groups[i],1,forge_labels[i]);font_at(forge_menu,groups[i],1,30,6,22,336,28);}
        return;
    }
    piece_list_family=forge_family;
    set_badges_inventory();
    Addr q=LD32(p+0x24);
    for(unsigned g=0;g<40;++g)FN(0x74533c,void(*)(Addr,unsigned,unsigned))(q,g,g==1||g==11||(g>=19&&g<=23));
    position(bank(p,1),972,156);position(bank(p,11),0,0);
    for(unsigned j=0;j<=10;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,11,j,0);
    for(unsigned i=0;i<5;++i){
        unsigned g=19+i;if(i>=piece_count()){FN(0x74533c,void(*)(Addr,unsigned,unsigned))(q,g,0);continue;}
        unsigned slot=slot_at(i);uint32_t temporary[11];Addr record=(Addr)(uintptr_t)temporary;
        FN(0x2daba4,void(*)(Addr))(record);ST16(record+4,slot+1);ST16(record+6,forge_families[forge_family].pieces[slot]);
        Gear gear=gear_read(record,0);append(forge_labels[i],0,gear.name?gear.name:(const char*[]){"Head","Chest","Arms","Waist","Legs"}[slot]);
        position(bank(p,g),0,i*36+7);
        set_piece_icon(p,g,forge_family,slot,record,true);
        FN(0x2dad24,void(*)(Addr))(record);
    }
    piece_list_draw();
}

static void piece_list_reset(void) {
    piece_list_family=0;
    static const unsigned groups[]={3,4,5,6,9};
    for(unsigned i=0;i<5;++i)font_at(forge_menu,groups[i],1,0,6,22,366,28);
}


/* Read the same native armor skills and activation tables as EquipDetail. */
static Addr full_set_tree(unsigned tree){
    Addr manager=LD32(0x1a96c20);return valid(manager)?FN(0x6cf018,Addr(*)(Addr,unsigned))(LD32(manager+0x13c),tree):0;
}
static void full_set_skills_collect(void){
    bool present[206]={0};full_set_skill_count=0;
    for(unsigned t=0;t<206;++t){full_set_skill_totals[t]=0;for(unsigned s=0;s<5;++s)full_set_piece_points[s][t]=0;}
    for(unsigned s=0;s<5;++s)if(full_set_levels[s]){
        Addr record=(Addr)(uintptr_t)full_set_records[s];
        Addr resource=FN(0x33f03c,Addr(*)(Addr,Addr))(LD32(0x1a56b18),record);if(!valid(resource))continue;
        for(unsigned k=0;k<5;++k){
            unsigned tree=resource_value(resource,0x148,k);if(!tree||tree>=206)continue;
            int points=(int)resource_value(resource,0x14c,k);present[tree]=true;full_set_piece_points[s][tree]+=tree==203?1:points;
        }
    }
    unsigned torso=0;for(unsigned s=0;s<5;++s)if(s!=1&&full_set_piece_points[s][203])++torso;
    for(unsigned t=1;t<206;++t){
        int total=0;for(unsigned s=0;s<5;++s)total+=full_set_piece_points[s][t]*(s==1?torso+1:1);
        full_set_skill_totals[t]=(int8_t)total;
    }
    if(full_set_skill_totals[204]>=10)for(unsigned t=1;t<206;++t)if(present[t])full_set_skill_totals[t]=(int8_t)(full_set_skill_totals[t]+2);
    for(unsigned t=1;t<206;++t)if(present[t])full_set_skill_trees[full_set_skill_count++]=t;
}
static void full_set_skill_amount(Addr p,unsigned font,unsigned column,unsigned row,int points,float x,float y){
    char *label=full_set_skill_labels[column][row];unsigned n=0;if(points>0)n=append(label,n,"+");signed_number(label,n,points);
    text(p,5,font,label);font_at(p,5,font,x,y,16,40,22);
    FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,5,font,1);
    FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,5,font,FN(0x760e90,unsigned(*)(Addr,unsigned))(0,points<0?3:0));
}
static void full_set_skills_draw(Addr stats){
    Addr gui=LD32(stats+0x24);
    for(unsigned j=0;j<=27;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(stats,5,j,0);
    position(bank(stats,11),4,75);
    for(unsigned j=0;j<=10;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(stats,11,j,0);
    for(unsigned row=0;row<5;++row){unsigned g=19+row;FN(0x74533c,void(*)(Addr,unsigned,unsigned))(gui,g,0);for(unsigned j=1;j<=4;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(stats,g,j,0);}
    text(stats,17,4,full_set_page==2?"Skill points (Lv Max)":"Active skills (Lv Max)");font_at(stats,17,4,4,34,16,360,24);
    if(full_set_page==2){
        text(stats,5,1,"Total");font_at(stats,5,1,334,42,14,44,22);FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(stats,5,1,1);
        for(unsigned s=0;s<5;++s){
            if(!full_set_skill_columns[s]){full_set_skill_columns[s]=create(0x1a9a610);if(valid(full_set_skill_columns[s]))full_set_take_control(full_set_skill_columns[s]);}
            Addr p=full_set_skill_columns[s];if(!valid(p))continue;if(!LD8(p+0x18))show(p);
            Addr q=LD32(p+0x24);for(unsigned g=0;g<40;++g)FN(0x74533c,void(*)(Addr,unsigned,unsigned))(q,g,g==1||g==5||g==17);
            Addr anchor=bank(stats,1);position(bank(p,1),*(volatile float*)(uintptr_t)(anchor+0x90),*(volatile float*)(uintptr_t)(anchor+0x94));
            for(unsigned j=0;j<=27;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,5,j,0);
            for(unsigned j=0;j<=7;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,17,j,0);
            if(full_set_levels[s]){FN(0x76ea38,void(*)(Addr,unsigned,unsigned,Addr,unsigned,unsigned))(p,17,2,(Addr)(uintptr_t)full_set_records[s],1,1);FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,17,2,1);full_set_image(primitive(p,17,2),170+s*33,40,16);}
            if(full_set_levels[s])for(unsigned row=0;row<full_set_skill_count&&row<5;++row)full_set_skill_amount(p,(const unsigned[]){2,8,10,12,14}[row],s,row,full_set_piece_points[s][full_set_skill_trees[row]],186+s*33,69+row*21);
        }
    }
    unsigned shown=0;
    for(unsigned row=0;row<full_set_skill_count&&shown<5;++row){
        unsigned tree=full_set_skill_trees[row],activation=0;int points=full_set_skill_totals[tree];Addr entry=full_set_tree(tree);if(!valid(entry))continue;
        if(full_set_page==3){
            static const int thresholds[]={-20,-15,-10,10,15,20,25};int strongest=0;
            for(unsigned k=0;k<7;++k){int threshold=thresholds[k];unsigned id=LD16(entry+10+k*2);if(id&&((threshold>0&&points>=threshold&&threshold>strongest)||(threshold<0&&points<=threshold&&threshold<strongest))){activation=id;strongest=threshold;}}
            if(!activation)continue;
        }
        unsigned g=19+shown,num=(const unsigned[]){2,8,10,12,14}[shown];FN(0x74533c,void(*)(Addr,unsigned,unsigned))(gui,g,1);position(bank(stats,g),0,shown*21);
        Addr name=FN(0xd84114,Addr(*)(Addr,unsigned))(LD32(full_set_page==2?0x1a96c28:0x1a96c24),(full_set_page==2?tree:activation)*2);
        FN(0x76ea08,void(*)(Addr,unsigned,unsigned,Addr))(stats,g,5,name);font_at(stats,g,5,0,0,16,full_set_page==2?155:320,22);FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(stats,g,5,1);
        FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(stats,g,5,FN(0x760e90,unsigned(*)(Addr,unsigned))(0,points<0?3:0));
        full_set_skill_amount(stats,num,5,shown,points,354,69+shown*21);++shown;
    }
    if(shown)for(unsigned j=0;j<=shown;++j){
        Addr divider=primitive(stats,5,17+j);if(LD32(divider)!=0x198fc48)continue;
        full_scalar(divider,0x80,-4);full_scalar(divider,0x84,j?63+j*21:56);full_scalar(divider,0xb4,368);full_scalar(divider,0xb8,2);
        FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(stats,5,17+j,1);
    }
    if(!shown){text(stats,5,1,full_set_page==2?"No skill points":"No active skills");font_at(stats,5,1,4,64,16,360,24);FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(stats,5,1,1);}
}


/* Keep all three comparison columns in the native numeric fields. */
static void full_set_comparison_columns(Addr stats){
    for(unsigned column=0;column<2;++column){
        if(!full_set_compare[column]){full_set_compare[column]=create(0x1a9a610);if(!valid(full_set_compare[column])){full_set_compare[column]=0;continue;}full_set_take_control(full_set_compare[column]);}
        Addr p=full_set_compare[column];if(!LD8(p+0x18))show(p);
        Addr q=LD32(p+0x24);for(unsigned g=0;g<40;++g)FN(0x74533c,void(*)(Addr,unsigned,unsigned))(q,g,g==1||g==5);
        Addr anchor=bank(stats,1);position(bank(p,1),*(volatile float*)(uintptr_t)(anchor+0x90),*(volatile float*)(uintptr_t)(anchor+0x94));
        for(unsigned j=0;j<=27;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,5,j,0);
        for(unsigned row=0;row<6;++row){
            unsigned font=row?8+(row-1)*2:2;
            int current=row?full_set_current_resist[row-1]:full_set_current_defense,target=row?full_set_resist[row-1]:full_set_defense[full_set_page==1];
            unsigned color=FN(0x760e90,unsigned(*)(Addr,unsigned))(0,target>current?6:target<current?3:0);
            text(p,5,font,column?"\xe2\x86\x92":full_set_current_values[row]);
            font_at(p,5,font,row?(column?336:314):(column?138:120),row?32+(row-1)*28:60,16,column?20:36,24);
            FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,5,font,1);
            FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,5,font,color);
        }
    }
}
