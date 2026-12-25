#include "features.h"
#include "town_status.h"

static unsigned half(const uint8_t *p) { return p[0] | (unsigned)p[1] << 8; }

/* Native sItem/work records. Verified against 0x3961d0/0x396474
 * (melding) and 0x39542c/0x395490/0x3955b8 (trader).
 * These are read-only views: no save records or progress are changed. */
void town_status_read(TownStatus *s, const uint8_t *village, uint32_t unlocks, unsigned hunters_state) {
    *s = (TownStatus){0};
    s->hunters_state = hunters_state;
    s->meld_capacity = unlocks & 0x8000 ? 10 : unlocks & 0x4000 ? 5 : 3;
    for (unsigned i = 0; i < s->meld_capacity; ++i) {
        const uint8_t *job = village + 0x103c + i * 0x1f4;
        if ((int8_t)job[0] < 0) continue;
        if (job[1]) ++s->meld_running;
        else ++s->meld_ready;
    }
    for (unsigned i = 0; i < 3; ++i) {
        const uint8_t *farm = village + 0xea4 + i * 0x88;
        if (!farm[0]) continue; /* Native locked cart. */
        ++s->farm_capacity;
        if (farm[0] & 2) {
            if (half(farm + 4)) ++s->farms_running;
            else if (farm[2] != 0x54) ++s->farms_finished;
        }
        unsigned used = 0;
        for (unsigned j = 0; j < 30; ++j)
            if (half(farm + 0x10 + j * 4) && half(farm + 0x12 + j * 4)) ++used;
        s->cargo_used += used;
        s->cargo_full += used == 30;
    }
}
static char *text(char *p, const char *s) { while (*s) *p++ = *s++; return p; }
static char *number(char *p, unsigned value) {
    if (value >= 10) p = number(p, value / 10);
    *p++ = '0' + value % 10; return p;
}
void town_status_labels(const TownStatus *s, char labels[3][64]) {
    for (unsigned i=0;i<3;++i) labels[i][0]=0;
    char *p;
    if (s->meld_ready) {
        p = text(labels[0], "<ICON Check> Melding        ");
        p = number(p, s->meld_ready); *text(p, " ready")=0;
    }
    if (s->cargo_full || s->farms_finished) {
        p = text(labels[1], "<ICON OT_LOOT> Trader carts ");
        p = number(p, s->cargo_full ? s->cargo_full : s->farms_finished);
        *text(p, s->cargo_full ? " full" : " done")=0;
    }
    if (s->hunters_state==2)
        *text(labels[2], "<ICON OT_MARK> Meownsters Collect")=0;
}

#ifndef TOWN_STATUS_TEST
#include <stdbool.h>
typedef uint32_t Addr;
typedef struct { void *target, *detour, *original, *context, *context_cell; bool has_context; } ForgeHook;
extern ForgeHook forge_hook_create(void *, void *, void **);
#define LD8(a) (*(volatile uint8_t *)(uintptr_t)(a))
#define LD32(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define ST32(a,v) (*(volatile uint32_t *)(uintptr_t)(a)=(v))
#define FN(a,t) ((t)(uintptr_t)(a))
typedef void (*One)(Addr);
typedef Addr (*Child)(Addr,unsigned);
typedef void (*Group)(Addr,unsigned,unsigned);
static uint32_t (*original_hud)(Addr);
static Addr status_panel;
static unsigned epoch, seen, poll, alert_count;
static Addr (*original_gui_destroy)(Addr), (*original_gui_delete)(Addr);
extern void forge_log_trace(const char *, ...);
static void release_for_gui(Addr gui) {
    if (status_panel && LD32(status_panel+0x24)==gui) {
        /* cGUI is scene-owned and can disappear before our next update.
         * Remove our UIO while the graph and its owner list still exist. */
        town_status_unload(); poll=0; alert_count=0;
        forge_log_trace("[town-status] scene reminder released");
    }
}
static Addr destroy_gui(Addr gui) { release_for_gui(gui); return original_gui_destroy(gui); }
static Addr delete_gui(Addr gui) { release_for_gui(gui); return original_gui_delete(gui); }
static char status_labels[3][64];
static char status_message[192];
static bool valid(Addr p) { return p >= 0x08000000 && p < 0xa7fb0000 && !(p & 3); }
static Addr root(Addr p) {
    Addr gui=LD32(p+0x24);
    return valid(gui) && LD32(gui+0x298) ? LD32(LD32(gui+0xf8)) : 0;
}
static bool create_panel(void) {
    Addr gui=LD32(0x1aa1cd8);
    if (!valid(gui)) return false;
    /* Match Chat Log / Help using a separate native UnderKeyAssign GUI. */
    status_panel=FN(0x85c1e0,Addr (*)(Addr,Addr,Addr,unsigned))(gui,0x1aa0a00,0,0x22);
    if (!valid(status_panel)) { status_panel=0; return false; }
    if (LD32(status_panel)!=0x1977c60 || !valid(root(status_panel))) {
        FN(LD32(LD32(status_panel)+4),One)(status_panel); status_panel=0; return false;
    }
    Addr common=LD32(LD32(0x1a99458)+0x148);
    Addr guide=valid(common) ? FN(0x85cb3c,Child)(common,5) : 0;
    if (valid(guide) && LD32(guide)==0x1977c60) {
        Addr template_gui=LD32(guide+0x24), own_gui=LD32(status_panel+0x24);
        /* Reuse the native HUD render pass and viewport flags, while all
         * layout nodes and labels belong to our independent GUI instance. */
        if (valid(template_gui) && valid(own_gui)) {
            ST32(own_gui+0x14c,LD32(template_gui+0x14c));
            ST32(own_gui+0x280,LD32(template_gui+0x280));
        }
    }
    return true;
}
static uint32_t update_hud(Addr hud) {
    uint32_t result=original_hud(hud);
    seen=epoch;
    Addr facility=LD32(0x1a99458), village=LD32(0x1a583a8), save=LD32(0x1a97f78), ui=LD32(0x1a991a0);
    /* The native lobby HUD owns scene lifetime. Its facility flags suppress
     * reminders during shops, dialogue, start menus and transitions. */
    bool show=valid(facility) && valid(village) && valid(save) && valid(ui) && !LD8(ui+0x19) && !LD8(ui+0x1a) && !LD8(facility+0x198) &&
        !LD8(facility+0x199) && !FN(0x85d9e8,unsigned (*)(void))();
    unsigned reminders=ui_features() & (MELD_ALERT | TRADER_ALERT | HUNTERS_ALERT);
    if (!reminders || !show) { if (status_panel) FN(0x76dfac,One)(status_panel); return result; }
    if (!status_panel && !create_panel()) return result;
    if (!(poll++ % 30)) {
        TownStatus status;
        Addr hunters=LD32(0x1a5a270);
        /* Native sMonNyan::state, 0 idle / 1 dispatched / 2 returned.
         * 0x3c9338 sets returned after processing quest completion;
         * 0x93b2c4 resets idle after collecting the expedition results. */
        unsigned hunter_state=valid(hunters) ? LD8(hunters+0xc0) : 255;
        town_status_read(&status,(const uint8_t *)(uintptr_t)village,LD32(save+0x95c),hunter_state);
        town_status_labels(&status,status_labels);
        alert_count=0;
        char *end=status_message;
        for (unsigned i=0;i<3;++i) {
            if (!(reminders & (MELD_ALERT << i)) || !status_labels[i][0]) continue;
            if(alert_count++) *end++='\n';
            end=text(end,status_labels[i]);
        }
        *end=0;
        if (!alert_count) { FN(0x76dfac,One)(status_panel); return result; }
        float box_height=alert_count*28.0f+12.0f;
        for (unsigned i=0;i<4;++i) {
            ST32(status_panel+0x228+i*8,i==0 ? 0 : UINT32_MAX);
            ST32(status_panel+0x22c+i*8,i==0 ? (Addr)(uintptr_t)status_message : 0);
        }
        FN(0x8439ec,void (*)(Addr,unsigned,unsigned,unsigned))(status_panel,1,0,1);
        Addr banks=LD32(LD32(status_panel+0x24)+0xf8);
        Addr r=LD32(banks+4*4);
        union { float f; uint32_t u; } x={.f=1006},y={.f=600-box_height/2};
        ST32(r+0x90,x.u); ST32(r+0x94,y.u); ST32(r+0x54,LD32(r+0x54)|0x10000);
        Addr row_node=LD32(banks+3*4), parts=LD32(row_node+0xd8);
        if(valid(parts) && LD32(row_node+0xd4)>=5) {
            Addr background=LD32(parts+4), font=LD32(parts+8), fill=LD32(parts+16);
            const float size[]={164,box_height}, fill_size[]={156,box_height-8};
            FN(0xc4e214,void (*)(Addr,const float *))(background,size);
            FN(0xc4e214,void (*)(Addr,const float *))(fill,fill_size);
            FN(0xc4e124,void (*)(Addr,unsigned))(fill,200);
            /* An unused native row supplies only the frame. Scale that row,
             * keeping the text and translucent fill in an unscaled row. */
            Addr frame=LD32(banks+2*4);
            union {float f; uint32_t u;} scale={.f=box_height/28.0f}, offset={.f=102};
            ST32(frame+0x94,offset.u); ST32(frame+0xa4,scale.u);
            ST32(frame+0x54,LD32(frame+0x54)|0x10000);
            Addr panel_gui=LD32(status_panel+0x24);
            FN(0x74533c,Group)(panel_gui,2,1);
            for(unsigned i=1;i<=4;++i)
                FN(0x76e530,void (*)(Addr,unsigned,unsigned,unsigned))(status_panel,2,i,i==3);
            FN(0x76e530,void (*)(Addr,unsigned,unsigned,unsigned))(status_panel,3,3,0);
            union {float f; uint32_t u;} height={.f=box_height};
            ST32(font+0xcc,height.u);
            FN(0x76e808,void (*)(Addr,unsigned,unsigned,const char *))(status_panel,3,2,status_message);
        }
    }
    FN(alert_count ? 0x76de60 : 0x76dfac,One)(status_panel);
    return result;
}
void town_status_init(void) {
    if (LD32(0x937120)!=0xe92d4830 || LD32(0x744a64)!=0xe92d4010 || LD32(0x744ae0)!=0xe92d4010) return;
    (void)forge_hook_create((void *)0x744a64,(void *)destroy_gui,(void **)&original_gui_destroy);
    (void)forge_hook_create((void *)0x744ae0,(void *)delete_gui,(void **)&original_gui_delete);
    (void)forge_hook_create((void *)0x937120,(void *)update_hud,(void **)&original_hud);
}
void town_status_tick(void) {
    if (++epoch-seen>2 && status_panel) FN(0x76dfac,One)(status_panel);
}
void town_status_unload(void) {
    Addr panel=status_panel; status_panel=0;
    if (panel) FN(LD32(LD32(panel)+4),One)(panel);
}
#endif
