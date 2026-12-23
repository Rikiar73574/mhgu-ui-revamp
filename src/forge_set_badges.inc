/* Native, read-only ownership indicators for the five pieces of each set. */
static Addr set_badge_rows[9];
static uint8_t set_badge_owned[5][4096];
static uint16_t set_badge_equipped[5];
static void set_badges_hide(void){for(unsigned i=0;i<9;++i)hide(set_badge_rows[i]);}
static void set_badges_unload(void){for(unsigned i=0;i<9;++i)destroy(&set_badge_rows[i]);}
static void set_badges_inventory(void){
    for(unsigned s=0;s<5;++s){set_badge_equipped[s]=0;for(unsigned i=0;i<4096;++i)set_badge_owned[s][i]=0;}
    Addr equipment=LD32(0x1a56fe8),manager=LD32(0x1a85b58);if(!valid(equipment)||!valid(manager))return;
    for(unsigned i=0;i<2000;++i){Addr record=equipment+0x1c+i*44;unsigned slot=LD16(record+4)&31,id=LD16(record+6);
        if(slot<1||slot>5||!id||id>=4096)continue;
        set_badge_owned[slot-1][id]=1;
        if(LD16(manager+0x84+slot*2)==i)set_badge_equipped[slot-1]=id;
    }
}
static bool set_piece_owned(unsigned slot,unsigned id){
    return id<4096&&set_badge_owned[slot][id];
}
static void set_badges_sprite(Addr p,unsigned g,unsigned index,float x,float y,float size,const float *uv,unsigned colour){
    Addr image=primitive(p,g,index);FN(0xc4faf0,void(*)(Addr,unsigned))(image,4);
    FN(0x746f84,void(*)(Addr,unsigned,unsigned,const float*))(LD32(p+0x24),g,index,uv);
    full_set_image(image,x,y,size);FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,g,index,colour);
}
/* Inventory is stable until the forge rebuilds its catalog after crafting. */
static bool piece_has_materials(unsigned family,unsigned slot){
    unsigned bit=1u<<slot;
    if(!(forge_checked[family]&bit)){
        Addr recipe=piece_recipe(family,slot);
        if(!valid(recipe))return false;
        forge_checked[family]|=bit;
        for(unsigned c=0;c<4;++c){
            unsigned item=resource_value(recipe,0x20,c),need=resource_value(recipe,0x24,c);
            if(item&&need&&FN(0x74fe8c,unsigned(*)(unsigned))(item)<need)return false;
        }
        forge_craftable[family]|=bit;
    }
    return (forge_craftable[family]&bit)!=0;
}
static void set_piece_icon(Addr p,unsigned g,unsigned family,unsigned slot,Addr record,bool detail){
    static const float box_uv[]={96,64,128,96};
    unsigned id=forge_families[family].pieces[slot];
    bool owned=set_piece_owned(slot,id),equipped=set_badge_equipped[slot]==id;
    for(unsigned j=1;j<=5;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,g,j,j==1||(j==3&&owned)||(j==5&&equipped));
    FN(0xc4faf0,void(*)(Addr,unsigned))(primitive(p,g,1),4);
    FN(0x76ea38,void(*)(Addr,unsigned,unsigned,Addr,unsigned,unsigned))(p,g,1,record,1,1);
    float inset=detail?0:3;
    full_set_image(primitive(p,g,1),inset,inset,detail?22:18);
    if(!piece_has_materials(family,slot))FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,g,1,0xff555555);
    if(owned)set_badges_sprite(p,g,3,14,14,detail?11:9,box_uv,0xff3232a0);
    text(p,g,5,equipped?"E":"");font_at(p,g,5,16,0,10,12,16);FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,g,5,0xff00ffff);
}
static void set_badges_draw(unsigned first,unsigned count){
    static const unsigned menu_groups[]={3,4,5,6,9,10,11,13,31};

    for(unsigned row=0;row<9;++row){
        if(row>=count){hide(set_badge_rows[row]);continue;}
        unsigned family=forge_visible[first+row];
        if(!set_badge_rows[row]){Addr p=create(0x1a9a610);if(!valid(p))continue;full_set_take_control(p);set_badge_rows[row]=p;}
        Addr p=set_badge_rows[row],q=LD32(p+0x24);if(!LD8(p+0x18))show(p);
        for(unsigned g=0;g<40;++g)FN(0x74533c,void(*)(Addr,unsigned,unsigned))(q,g,g==1||g==5||g==11||(g>=19&&g<=23));
        position(bank(p,1),966,112);position(bank(p,11),0,44+row*36);position(bank(p,5),0,44+row*36);
        for(unsigned j=1;j<=27;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,5,j,j>=17&&j<=26&&forge_families[family].pieces[(j-17)/2]);
        for(unsigned j=0;j<=10;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,11,j,0);
        font_at(forge_menu,menu_groups[row],1,0,6,18,136,28);
        for(unsigned slot=0;slot<5;++slot){
            unsigned g=19+slot,id=forge_families[family].pieces[slot];
            if(!id){FN(0x74533c,void(*)(Addr,unsigned,unsigned))(q,g,0);continue;}
            position(bank(p,g),142+slot*27,3);
            uint32_t temporary[11];Addr record=(Addr)(uintptr_t)temporary;FN(0x2daba4,void(*)(Addr))(record);
            ST16(record+4,slot+1);ST16(record+6,id);
            set_piece_icon(p,g,family,slot,record,false);
            for(unsigned edge=0;edge<2;++edge){unsigned j=17+slot*2+edge;Addr frame=primitive(p,5,j);
                full_scalar(frame,0x80,142+slot*27+edge);full_scalar(frame,0x84,3+edge);full_scalar(frame,0xb4,24-edge*2);full_scalar(frame,0xb8,24-edge*2);
                FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,5,j,edge?0xcc000000:0xff606060);
            }
            FN(0x2dad24,void(*)(Addr))(record);
        }
    }
}
