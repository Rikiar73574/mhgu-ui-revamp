#ifndef NATIVE_ITEMS_H
#define NATIVE_ITEMS_H
#include <stdbool.h>
void native_items_init(void);
void native_items_unload(void);
unsigned native_items_features(void);
bool native_items_active(void);
bool native_items_picker_active(void);
const char *native_items_sort_label(void);
#endif
