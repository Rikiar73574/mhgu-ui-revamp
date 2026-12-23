#include "gear.h"

bool gear_passes(const Gear *g, const GearFilter *f) {
    return g->slots >= f->slots &&
        (!f->effect || (f->effect == 10 ? !g->effects : (g->effects & (1u << f->effect))));
}

int gear_name_order(const char *a, const char *b) {
    if (!a) a = "";
    if (!b) b = "";
    for (;;) {
        unsigned x = (unsigned char)*a++, y = (unsigned char)*b++;
        if (x >= 'A' && x <= 'Z') x += 'a' - 'A';
        if (y >= 'A' && y <= 'Z') y += 'a' - 'A';
        if (x != y || !x) return (int)x - (int)y;
    }
}

#ifndef GEAR_POLICY_TEST
#define U16(a) (*(const volatile uint16_t *)(uintptr_t)(a))
#define U32(a) (*(const volatile uint32_t *)(uintptr_t)(a))
#define CALL(a,t) ((t)(uintptr_t)(a))
static bool pointer(uint32_t a) { return a >= 0x08000000 && a < 0xa7fb0000 && !(a & 3); }
static uint32_t property(uint32_t object, unsigned offset, unsigned arg) {
    uint32_t vtable = U32(object);
    if (vtable < 0x200000 || vtable >= 0x1a50000 || (vtable & 3)) return 0;
    uint32_t fn = U32(vtable + offset);
    if (fn < 0x200000 || fn >= 0x15f2000 || (fn & 3)) return 0;
    return CALL(fn, uint32_t (*)(uint32_t, unsigned))(object, arg);
}

/* The same read-only resource accessors used by the native equipment dialogs. */
Gear gear_read(uint32_t record, unsigned effect) {
    Gear g = {0};
    unsigned type = U16(record + 4) & 31, level = (U16(record + 4) >> 5) & 31;
    uint32_t root = U32(0x1a56b18);
    if (!pointer(root)) return g;
    uint32_t resource = CALL(0x33f03c, uint32_t (*)(uint32_t, uint32_t))(root, record);
    if (!pointer(resource)) return g;
    g.name = (const char *)(uintptr_t)property(resource, 0xbc, level);
    g.rarity = property(resource, 0x1c, 0);
    g.slots = CALL(0x2db5c4, unsigned (*)(uint32_t))(record);
    if (type <= 5) {
        g.power = CALL(0x2dbe74, int (*)(uint32_t))(record);
        if (effect >= 1 && effect <= 5) {
            g.attribute = CALL(0x2dbf78, int (*)(uint32_t, unsigned))(record, effect - 1);
            if (g.attribute > 0) g.effects = 1u << effect;
        } else g.attribute = g.power;
    } else if (type >= 7 && type <= 21 && type != 12) {
        g.power = CALL(0x2db7e0, int (*)(uint32_t))(record);
        for (unsigned i = 0; i < (type == 18 ? 2u : 1u); ++i) {
            unsigned e = CALL(0x2db984, unsigned (*)(uint32_t, unsigned))(record, i);
            int amount = CALL(0x2dba5c, int (*)(uint32_t, unsigned))(record, i);
            if (e >= 1 && e <= 9 && amount > 0) {
                g.effects |= 1u << e;
                if ((!effect || effect == e) && amount > g.attribute) g.attribute = amount;
            }
        }
    }
    return g;
}
#endif
