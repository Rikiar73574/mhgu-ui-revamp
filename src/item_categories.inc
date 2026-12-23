/* Native item metadata, rather than translated names, defines the five tabs. */
static unsigned item_category_for(unsigned id,Addr data){
    if(!id||!data)return 4;
    unsigned kind=LD8(data+0xc),icon=LD8(data+0x18),usable=LD8(data+0x15);
    if(id==93||id==206||id==295||id==297||icon==9||icon==36||icon==44||icon==49||icon==52)return 4;
    if(id==1733||kind==1||kind==4||icon==30||icon==32)return 3;
    if((usable&&(icon==22||icon==29)&&id!=26)||
       (LD8(data+0x14)&&(icon==2||icon==3||icon==4||icon==8))||
       id==38||id==39||id==74||id==249||id==251||id==258||id==282||id==385)return 1;
    if((id>=1&&id<=8)||(id>=40&&id<=48)||(id>=56&&id<=68)||
       (id>=70&&id<=78)||(id>=83&&id<=84)||(id>=88&&id<=97)||
       (id>=259&&id<=269)||id==26||id==246||id==250||id==252||
       id==255||id==257||id==362||(id>=2633&&id<=2636)||usable)return 2;
    return 4;
}
