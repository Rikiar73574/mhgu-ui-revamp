#ifndef TOWN_STATUS_H
#define TOWN_STATUS_H
#include <stdint.h>
typedef struct {
    unsigned meld_ready, meld_running, meld_capacity;
    unsigned hunters_state;
    unsigned farms_running, farms_finished, farm_capacity, cargo_used, cargo_full;
} TownStatus;
void town_status_read(TownStatus *out, const uint8_t *village, uint32_t unlocks, unsigned hunters_state);
void town_status_labels(const TownStatus *status, char labels[3][64]);
void town_status_init(void);
void town_status_tick(void);
void town_status_unload(void);
#endif
