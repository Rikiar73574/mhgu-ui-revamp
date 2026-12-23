#ifndef UI_GEAR_H
#define UI_GEAR_H
#include <stdbool.h>
#include <stdint.h>
typedef struct {
    const char *name;
    int16_t power, attribute;
    uint16_t effects;
    uint8_t rarity, slots;
} Gear;
typedef struct { uint8_t slots, effect; } GearFilter;
bool gear_passes(const Gear *g, const GearFilter *f);
int gear_name_order(const char *a, const char *b);
Gear gear_read(uint32_t record, unsigned effect);
#endif
