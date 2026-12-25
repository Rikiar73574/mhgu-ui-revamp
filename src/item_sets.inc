/* Item Sets show physical box stock; pouch contents are deliberately excluded. */
static uint32_t (*item_sets_original_update)(Addr);
static Addr item_sets_overlay,item_sets_detail;
static uint32_t item_sets_vtable[25],item_sets_number_x[8];
static char item_sets_stock[8][16];
static Addr item_sets_primitive(Addr p,unsigned g,unsigned i){Addr b=item_bank(p,g);Addr table=item_valid(b)?LD32(b+0xd8):0;return item_valid(table)?LD32(table+i*4):0;}
static void item_sets_float(Addr p,unsigned o,float f){union{float f;uint32_t u;}v={f};ST32(p+o,v.u);ST32(p+0x54,LD32(p+0x54)|0x10000);}
static void item_sets_widget_update(Addr p){FN(0x76e4d8,void(*)(Addr))(p);}
/* The cloned widget borrows the box session's GUI resources. */
static bool item_sets_live(Addr p){
    return item_valid(p)&&LD32(p)==(Addr)(uintptr_t)item_sets_vtable&&item_valid(LD32(p+0x24));
}
static void item_sets_restore(void){
    if(item_valid(item_sets_detail)&&LD32(item_sets_detail)==0x1970b50)for(unsigned i=0;i<8;++i){Addr f=item_sets_primitive(item_sets_detail,17+i,3);if(!item_valid(f))continue;ST32(f+0x80,item_sets_number_x[i]);ST32(f+0x54,LD32(f+0x54)|0x10000);ST32(f+0xf0,LD32(f+0xf0)|0x10000);}
    item_sets_detail=0;
}
static void item_sets_hide(void){
    if(!item_sets_live(item_sets_overlay)){item_sets_overlay=item_sets_detail=0;return;}
    item_sets_restore();
    if(LD8(item_sets_overlay+0x18))FN(0x76dfac,void(*)(Addr))(item_sets_overlay);
}
static void item_sets_unload(void){
    item_sets_hide();
    Addr p=item_sets_overlay;
    item_sets_overlay=0;
    if(item_sets_live(p))FN(item_sets_vtable[1],void(*)(Addr))(p);
}
static void item_sets_font(Addr p,unsigned g,unsigned i,float x,float y){Addr f=item_sets_primitive(p,g,i);item_sets_float(f,0x80,x);item_sets_float(f,0x84,y);ST32(f+0xf0,LD32(f+0xf0)|0x10000);}
static uint32_t item_sets_update(Addr self){
    uint32_t result=item_sets_original_update(self);
    if(!(ui_features() & ITEM_STOCK)){item_sets_hide();return result;}
    Addr m=LD32(0x1a99458),owner=item_valid(m)?LD32(m+0x160):0,children=item_valid(owner)?LD32(owner+0x34):0;
    if(!item_valid(m)||!item_valid(owner)||LD32(owner+0x74)!=2||!item_valid(children)){item_sets_hide();return result;}
    Addr detail=self;
    if(!item_valid(detail)||LD32(children+4)!=detail||LD32(detail)!=0x1970b50||!LD8(detail+0x18)){item_sets_hide();return result;}
    if(!item_valid(LD32(detail+0x24)))return result;
    if(item_sets_overlay&&(!item_sets_live(item_sets_overlay)||LD32(item_sets_overlay+4)!=LD32(detail+4)))item_sets_unload();
    if(!item_sets_overlay){
        /* Clone the actual detail class and its resident GUI resource. */
        Addr dti=FN(LD32(LD32(detail)+0x14),Addr(*)(void))();
        Addr p=FN(LD32(LD32(dti)+8),Addr(*)(Addr))(dti);
        if(!item_valid(p))return result;
        FN(0x76e200,void(*)(Addr,Addr))(p,LD32(detail+4));
        if(!FN(0x85c2e4,unsigned(*)(Addr,Addr,Addr,unsigned))(LD32(0x1aa1cd8),p,0,0x22)){FN(LD32(LD32(p)+4),void(*)(Addr))(p);return result;}
        FN(LD32(LD32(p)+0x48),void(*)(Addr))(p);
        for(unsigned j=0;j<25;++j)item_sets_vtable[j]=LD32(LD32(p)+j*4);
        item_sets_vtable[0x4c/4]=(Addr)(uintptr_t)item_sets_widget_update;ST32(p,(Addr)(uintptr_t)item_sets_vtable);item_sets_overlay=p;
    }
    Addr p=item_sets_overlay,q=LD32(p+0x24);ST32(q+0x14c,LD32(LD32(detail+0x24)+0x14c)+0x1000);
    if(!LD8(p+0x18)){
        FN(0x76de60,void(*)(Addr))(p);
        for(Addr child=LD32(p+0xc);item_valid(child);child=LD32(child+0x10))
            if(LD8(child+0x18))FN(0x76dfac,void(*)(Addr))(child);
    }
    for(unsigned g=0;g<LD32(q+0x298);++g){Addr b=item_bank(p,g);FN(0x74533c,void(*)(Addr,unsigned,unsigned))(q,g,LD32(b)==0x198f4d8||(g>=17&&g<25));}
    Addr root=item_bank(p,0),source=item_bank(detail,0);item_sets_float(root,0x98,10);ST32(root+0x90,LD32(source+0x90));ST32(root+0x94,LD32(source+0x94));ST32(root+0x54,LD32(root+0x54)|0x10000);
    bool first=item_sets_detail!=detail;
    if(first){item_sets_restore();item_sets_detail=detail;}
    for(unsigned i=0;i<8;++i){
        unsigned g=17+i,id=LD16(detail+0x62+i*6),wanted=LD16(detail+0x64+i*6);
        Addr f=item_sets_primitive(detail,g,3);if(first)item_sets_number_x[i]=LD32(f+0x80);
        if(!id||id>=4096||!wanted){FN(0x74533c,void(*)(Addr,unsigned,unsigned))(q,g,0);continue;}
        item_sets_font(detail,g,3,258,8);
        unsigned stock=FN(0x399048,unsigned(*)(Addr,unsigned))(LD32(0x1a58438),id),n=0;char reverse[12];
        do{reverse[n++]=(char)('0'+stock%10);stock/=10;}while(stock&&n<sizeof(reverse));
        for(unsigned j=0;j<n;++j)item_sets_stock[i][j]=reverse[n-j-1];item_sets_stock[i][n]=0;
        FN(0x76e808,void(*)(Addr,unsigned,unsigned,const char*))(p,g,2,"/");item_sets_font(p,g,2,266,8);
        FN(0x76e808,void(*)(Addr,unsigned,unsigned,const char*))(p,g,3,item_sets_stock[i]);item_sets_font(p,g,3,368,8);
        FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,g,3,FN(0x760e90,unsigned(*)(unsigned,unsigned))(0,0));
        for(unsigned j=1;j<4;++j)FN(0x76e530,void(*)(Addr,unsigned,unsigned,unsigned))(p,g,j,1);
        Addr image=item_sets_primitive(p,g,1);float area[2]={20,20},uv[4]={96,64,128,96};
        FN(0xc4fa8c,void(*)(Addr,unsigned))(image,0);FN(0xc4fbf4,void(*)(Addr,const float*))(image,area);
        item_sets_float(image,0x80,282);item_sets_float(image,0x84,8);item_sets_float(image,0x90,0);item_sets_float(image,0x94,0);
        ST32(image+0x78,LD32(detail+4));FN(0xc4faf0,void(*)(Addr,unsigned))(image,4);FN(0x746f84,void(*)(Addr,unsigned,unsigned,const float*))(q,g,1,uv);
        FN(0x76e6fc,void(*)(Addr,unsigned,unsigned,unsigned))(p,g,1,FN(0x760e90,unsigned(*)(unsigned,unsigned))(0,3));
    }
    return result;
}

static uint32_t (*item_sets_original_controller)(Addr);
static uint32_t item_sets_controller(Addr self){
    uint32_t result=item_sets_original_controller(self);
    if(!native_items_active())item_tabs_hide();
    if(!item_sets_detail)return result;
    Addr children=LD32(self+0x34);
    if(!item_valid(children)||LD32(children+4)!=item_sets_detail||LD32(self+0x74)!=2||!LD8(item_sets_detail+0x18))item_sets_hide();
    return result;
}
static void (*item_sets_original_close)(Addr);
static void item_sets_close(Addr self){native_items_unload();item_sets_original_close(self);}
