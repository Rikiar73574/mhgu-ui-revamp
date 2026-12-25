#ifndef NATIVE_FORGE_H
#define NATIVE_FORGE_H
#include <stdint.h>
#include <stdbool.h>
#include "features.h"
bool native_forge_frame(uint32_t self, uint32_t (*original)(uint32_t), uint32_t *result);
uint32_t native_stats_overlay(void);
void native_forge_init(void);
void native_forge_unload(void);
void native_forge_tick(void);
bool native_forge_active(void);
bool native_weapon_tree_active(void);
const char *native_weapon_tree_action_hint(void);
const char *native_weapon_tree_filter_hint(void);
bool native_weapon_tree_can_fold(void);
bool native_forge_options_active(void);
const char *native_forge_hunter_label(void);
#endif
