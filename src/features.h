#ifndef UI_REVAMP_FEATURES_H
#define UI_REVAMP_FEATURES_H

/* Stable bit positions in ui_revamp.cfg. Append new features at the end. */
enum {
    WEAPON_TREE_UI = 1u << 0, ARMOR_SET_UI = 1u << 1,
    EQUIPMENT_FILTER = 1u << 2, UPGRADE_FILTER = 1u << 3,
    SALE_FILTER = 1u << 4, BATCH_SALE = 1u << 5, FUSION_GRID = 1u << 6,
    ITEM_TABS = 1u << 7, ITEM_SORT = 1u << 8, ITEM_STOCK = 1u << 9,
    COMBO_TABS = 1u << 10, WEAKNESSES = 1u << 11, QUEST_UNLOCKS = 1u << 12,
    SEND_REWARDS = 1u << 13, SEND_CARGO = 1u << 14, SEND_SWAP = 1u << 15,
    MELD_ALERT = 1u << 16, TRADER_ALERT = 1u << 17, HUNTERS_ALERT = 1u << 18,
    ALL_FEATURES = (1u << 19) - 1,
    DEFAULT_FEATURES = ALL_FEATURES & ~(WEAPON_TREE_UI | ARMOR_SET_UI)
};

unsigned ui_features(void);
#endif
