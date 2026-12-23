#ifndef EQUIPMENT_BOX_FILTER_H
#define EQUIPMENT_BOX_FILTER_H

#include <stdbool.h>
#include <stdint.h>

// Each enabled bit corresponds to a native equipment record type.
bool equipment_filter(uint32_t enabled_types, uint32_t packed_type);
bool equipment_box_matches(uint32_t enabled_types, uint32_t packed_type);
int equipment_box_panel_x(void);
int equipment_box_panel_y(void);

#endif
