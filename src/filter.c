#include "filter.h"

__attribute__((section(".text.equipment_filter"), visibility("hidden")))
bool equipment_filter(uint32_t enabled_types, uint32_t packed_type) {
    unsigned type = packed_type & 31;
    return type != 0 && type != 12 && type <= 24 && (enabled_types & (1u << type));
}
