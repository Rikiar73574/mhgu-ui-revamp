#include "filter.h"
#include "gear.h"
#include "native_forge.h"
#include "native_items.h"
#include "native_quest.h"

/* MHGU 1.4 guest addresses. The stock box still owns every equipment slot. */
enum {
    MAIN = 0x200000, FACILITY = 0x1a99458, EQUIPMENT = 0x1a56fe8, INPUT = 0x1a8c670,
    BOX_VTABLE = 0x197dc28, PANEL_VTABLE = 0x1971188, PROMPT_VTABLE = 0x1977c60,
    COMPARISON_VTABLE = 0x196e344, LIST_VTABLE = 0x1971344,
    SMITH_UPDATE = 0x8f1ae8, SMITH_VTABLE = 0x197d988,
    SELL_UPDATE = 0x8eae68, SHOP_VTABLE = 0x197d838,
    BOX_UPDATE = 0x9201cc, GRID_MOVE = 0x7530b8, RECORD = 0x34394c, PROMPTS = 0x8439ec,
    UP = 0x10, RIGHT = 0x20, DOWN = 0x40, LEFT = 0x80,
    CONFIRM = 0x2000, CANCEL = 0x4000, CELLS_PER_PAGE = 100, MAX_PAGES = 20,
    ARMOR = 0x3e, WEAPONS = 0x3fef80, TALISMANS = 1u << 6,
};

typedef uint32_t Addr;
typedef struct {
    void *target, *detour, *original, *context, *context_cell;
    bool has_context;
} ForgeHook;
_Static_assert(sizeof(ForgeHook) == 24, "Forge AArch32 hook ABI");
extern ForgeHook forge_hook_create(void *target, void *detour, void **original);
extern void *forge_mem_getMainTextAddr(void);
extern bool forge_input_isPressed(unsigned button);
extern bool forge_input_isKeyPressed(unsigned key);
extern void forge_log_trace(const char *format, ...);

#define FN(address, type) ((type)(uintptr_t)(address))
#define LD8(address) (*(const volatile uint8_t *)(uintptr_t)(address))
#define LD16(address) (*(const volatile uint16_t *)(uintptr_t)(address))
#define LD32(address) (*(const volatile uint32_t *)(uintptr_t)(address))
#define ST8(address, value) (*(volatile uint8_t *)(uintptr_t)(address) = (value))
#define ST16(address, value) (*(volatile uint16_t *)(uintptr_t)(address) = (value))
#define ST32(address, value) (*(volatile uint32_t *)(uintptr_t)(address) = (value))

typedef uint32_t (*BoxUpdate)(Addr);
typedef uint32_t (*GridMove)(Addr, uint32_t);
typedef Addr (*Record)(Addr, unsigned, unsigned, unsigned);
typedef void (*Prompts)(Addr, unsigned, unsigned, unsigned);
typedef void (*WordCall)(Addr, unsigned);
typedef void (*NodeVisible)(Addr, unsigned, unsigned, unsigned);
typedef void (*SetText)(Addr, unsigned, unsigned, const char *);
typedef void (*GroupVisible)(Addr, unsigned, unsigned);
typedef unsigned (*GetGroupVisible)(Addr, unsigned);

typedef uint32_t (*RewardUpdate)(Addr, unsigned);
static RewardUpdate original_rewards;
static Addr reward_owner, reward_menu;
static unsigned reward_next, reward_epoch, reward_seen;
static bool sending_rewards;
static BoxUpdate original_swap;
static Addr swap_owner, swap_menu;
static unsigned swap_next, swap_seen;
static bool sending_swap;
static BoxUpdate original_cargo;
static Addr cargo_owner, cargo_menu;
static unsigned cargo_next, cargo_seen;
static bool sending_cargo;

static BoxUpdate original_box_update, original_smith_update, original_sell_update, original_fusion_update;
static Addr fusion_owner;
static bool fusion, fusion_resync;
static GridMove original_grid_move;
static Record original_record;
static Prompts original_prompts;
typedef unsigned (*Sale)(Addr, unsigned, unsigned);
static Sale original_sale, original_price;
static uint8_t selected_bits[250];
static unsigned selected_count, selected_total, selection_digest;
static bool batch_preparing, batch_pending, batch_committing;
static char sell_label[64], selected_label[32];
static bool ready;
static Addr combo_owner, combo_tabs[4];
static unsigned combo_category, combo_styled=UINT32_MAX, combo_seen;
static BoxUpdate original_combo_update, original_combo_destroy;
static void (*original_combo_fill)(Addr, Addr);

static bool selected(unsigned index) { return index < 2000 && (selected_bits[index / 8] & (1u << (index % 8))); }
static void reset_selection(void) {
    for (unsigned i = 0; i < sizeof selected_bits; ++i) selected_bits[i] = 0;
    selected_count = selected_total = 0;
    batch_preparing = batch_pending = batch_committing = false;
}

static Addr owner, panel;
static unsigned mask, row;
static bool filtered_view;
static unsigned view_features = DEFAULT_FEATURES;
static bool drawing, focused, upgrade, selling, owned_panel;
static unsigned category, class_index, picker, choice, sort_mode;
static bool descending;
static GearFilter subfilter;
static struct { int16_t key; uint8_t type, passes; Addr name; } facts[2000];
static char labels[6][64];
static unsigned matches_count;
static uint16_t matches[2500];
static BoxUpdate original_grid_draw;
static Addr (*original_linear_record)(Addr, unsigned, unsigned);
static BoxUpdate original_page_count, original_page;
static uint32_t (*original_equipped)(Addr, unsigned);
static uint32_t panel_cursor[9], popup_cursor[9];
static uint32_t saved_popup_cursor, saved_popup_rows, popup_root_x, popup_root_y;
static uint32_t saved_cursor, saved_mode, saved_rows, saved_visible_rows;
static uint32_t saved_enabled[2];
static uint8_t saved_last_enabled;
static Addr secondary, panel_root;
static uint32_t panel_root_x, panel_root_y;
static unsigned secondary_groups_present, secondary_groups_visible;
static bool secondary_was_visible;
static Addr prompt_owner;
static Addr prompt_groups[3];
static uint32_t prompt_positions[3];

static const char *const main_rows[] = {"All", "Weapons", "Armor", "Talismans"};
static const char *const armor_rows[] = {"All Armor", "Head", "Chest", "Arms", "Waist", "Legs"};
static const char *const weapon_rows[] = {
    "Great Sword", "Sword & Shield", "Hammer", "Lance", "Heavy Bowgun", "Light Bowgun",
    "Long Sword", "Switch Axe", "Gunlance", "Bow", "Dual Blades", "Hunting Horn",
    "Insect Glaive", "Charge Blade",
};
static const uint8_t weapon_tags[] = {7, 8, 9, 10, 11, 13, 14, 15, 16, 17, 18, 19, 20, 21};
static const uint8_t row_groups[] = {3, 4, 5, 6, 9, 10, 11, 13, 31};
/* LeftMenu's secondary frame, cursor, and six stock submenu rows. */
static const uint8_t secondary_groups[] = {15, 16, 18, 19, 20, 21, 29, 30};

static bool merchant_view(void) { return upgrade || selling; }

static void position_panel(void) {
    union { float value; uint32_t bits; } x, y;
    x.value = (float)((merchant_view() ? 80 : equipment_box_panel_x()) - (picker && !merchant_view() ? 222 : 0));
    y.value = (float)equipment_box_panel_y();
    ST32(panel_root + 0x90, x.bits);
    ST32(panel_root + 0x94, y.bits);
    ST32(panel_root + 0x54, LD32(panel_root + 0x54) | 0x10000);
}

static Addr bank(Addr object, unsigned group);

static bool guest_object(Addr p) { return p >= 0x08000000 && p < 0xa7fb0000 && !(p & 3); }

static Addr view_instance(unsigned kind) {
    if (kind == 3) return fusion_owner;
    Addr manager = LD32(FACILITY);
    if (!guest_object(manager)) return 0;
    Addr box = LD32(manager + (kind ? 0x15c : 0x160));
    return guest_object(box) && LD32(box) == (kind == 2 ? SHOP_VTABLE : kind ? SMITH_VTABLE : BOX_VTABLE) ? box : 0;
}

static Addr box_instance(void) { return view_instance(fusion ? 3 : selling ? 2 : upgrade); }

static unsigned cursor_offset(void) { return fusion ? 0x1b4 : selling ? 0xec : upgrade ? 0x20a8 : 0x174; }
static Addr box_cursor(Addr box) { return box + cursor_offset(); }
static bool box_idle(Addr box) { return fusion ? LD8(box + 5) <= 1 : selling ? LD8(box + 5) == 0 : upgrade ? LD8(box + 5) == 1 : LD32(box + 0x88) == 0; }
static Addr active_box(void) {
    Addr box = box_instance();
    if (!box || (fusion ? LD8(box + 4) != 2 || LD32(box + 0x6c) != 0 : selling ? LD8(box + 4) != 6 : upgrade ? LD8(box + 4) != 7 :
        LD32(box + 0x40) != 3 || LD32(box + 0x74) != 5)) return 0;
    Addr cursor = box_cursor(box);
    return LD8(cursor + 0x16) == 10 && LD8(cursor + 0x17) == 10 ? box : 0;
}

static unsigned page_count(Addr box) {
    unsigned pages = LD16(box_cursor(box) + 0x1a);
    return pages <= MAX_PAGES ? pages : 0;
}

static unsigned slot(Addr box) {
    Addr cursor = box_cursor(box);
    return LD16(cursor + 0x18) * CELLS_PER_PAGE + LD8(cursor + 0x15) * 10 + LD8(cursor + 0x14);
}

static void select_slot(Addr box, unsigned index) {
    Addr cursor = box_cursor(box);
    ST16(cursor + 0x18, index / CELLS_PER_PAGE);
    ST8(cursor + 0x15, index % CELLS_PER_PAGE / 10);
    ST8(cursor + 0x14, index % 10);
}

/* A native Sort or another equipment edit invalidates physical selections.
 * No save data is written until the stock sale confirmation reaches sell_batch. */
static unsigned equipment_digest(void) {
    unsigned hash = 2166136261u;
    Addr equipment = LD32(EQUIPMENT);
    for (unsigned i = 0; i < page_count(owner) * 100; ++i) {
        Addr record = original_record(equipment, 0, i / 100, i % 100);
        if (!record) continue;
        for (unsigned j = 0; j < 44; ++j) hash = (hash ^ LD8(record + j)) * 16777619u;
    }
    return hash;
}

static bool may_sell(unsigned index) {
    Addr equipment = LD32(EQUIPMENT);
    Addr record = original_record(equipment, 0, index / 100, index % 100);
    return record && (LD16(record + 4) & 31) && LD16(record + 6) &&
        FN(0x344250, unsigned (*)(Addr, unsigned, unsigned))(equipment, 0, index);
}

static char *number(char *to, unsigned value) {
    char digits[10]; unsigned count = 0;
    do { digits[count++] = '0' + value % 10; value /= 10; } while (value);
    while (count) *to++ = digits[--count];
    return to;
}

static void selection_label(void) {
    char *to = number(selected_label, selected_count);
    const char *suffix = " Selected";
    while (*suffix) *to++ = *suffix++;
    *to = 0;
    const char *prefix = "Sell / "; to = sell_label;
    while (*prefix) *to++ = *prefix++;
    to = number(to, selected_total); *to++ = 'z'; *to = 0;
}

static void toggle_selected(unsigned index) {
    if (index >= 2000) return;
    unsigned digest = equipment_digest();
    if (selected_count && digest != selection_digest) reset_selection();
    if (!may_sell(index)) return;
    unsigned value = original_price(LD32(EQUIPMENT), 0, index);
    bool removing = selected(index);
    selected_bits[index / 8] ^= 1u << (index % 8);
    selected_count = removing ? selected_count - 1 : selected_count + 1;
    selected_total = removing ? selected_total - value : selected_total + value;
    selection_digest = digest;
    selection_label();
}

static bool validate_selection(void) {
    if (!selected_count || selection_digest != equipment_digest()) return false;
    for (unsigned i = 0; i < 2000; ++i) if (selected(i) && !may_sell(i)) return false;
    return true;
}

static unsigned sale_price(Addr equipment, unsigned domain, unsigned index) {
    if (batch_preparing && !domain && equipment == LD32(EQUIPMENT)) return selected_total;
    return original_price(equipment, domain, index);
}

static unsigned sell_batch(Addr equipment, unsigned domain, unsigned index) {
    if (!batch_pending || !batch_committing || !selling || !owner || active_box() != owner ||
        domain || equipment != LD32(EQUIPMENT)) return original_sale(equipment, domain, index);
    unsigned total = 0;
    if (validate_selection())
        for (unsigned i = 2000; i-- > 0;) if (selected(i)) total += original_sale(equipment, 0, i);
    reset_selection();
    return total; /* The stock caller credits zenny once and refreshes the shop. */
}

static bool slot_matches(Addr equipment, unsigned index) {
    Addr record = original_record(equipment, 0, index / CELLS_PER_PAGE, index % CELLS_PER_PAGE);
    return record && equipment_box_matches(mask, LD16(record + 4));
}

static bool seek(Addr box, unsigned first, bool backwards) {
    unsigned capacity = page_count(box) * CELLS_PER_PAGE;
    Addr equipment = LD32(EQUIPMENT);
    if (!capacity || !guest_object(equipment)) return false;
    unsigned index = first < capacity ? first : 0;
    for (unsigned i = 0; i < capacity; ++i) {
        if (slot_matches(equipment, index)) {
            select_slot(box, index);
            return true;
        }
        if (backwards) index = index ? index - 1 : capacity - 1;
        else if (++index == capacity) index = 0;
    }
    return false;
}

static bool ordered_before(unsigned a, unsigned b) {
    int order = (int)facts[a].key - facts[b].key;
    if (sort_mode == 2)
        order = gear_name_order((const char *)(uintptr_t)facts[a].name, (const char *)(uintptr_t)facts[b].name);
    return order && (descending ? order > 0 : order < 0);
}

static void rebuild_matches(Addr box) {
    matches_count = 0;
    Addr equipment = LD32(EQUIPMENT);
    if (!guest_object(equipment)) return;
    unsigned capacity = page_count(box) * CELLS_PER_PAGE;
    for (unsigned i = 0; i < capacity; ++i) {
        facts[i].type = 0;
        Addr record = original_record(equipment, 0, i / 100, i % 100);
        if (!record || !equipment_box_matches(mask, LD16(record + 4))) continue;
        unsigned type = LD16(record + 4) & 31;
        Gear gear = gear_read(record, subfilter.effect);
        facts[i].type = type;
        facts[i].name = (Addr)(uintptr_t)gear.name;
        facts[i].passes = gear_passes(&gear, &subfilter);
        facts[i].key = sort_mode == 1 ? gear.power : sort_mode == 3 ? gear.rarity :
            sort_mode == 4 ? gear.slots : sort_mode == 5 ? gear.attribute : (int)i;
    }
    /* Passing items first, then grey items. Each category starts a fresh row. */
    for (int pass = 1; pass >= 0; --pass) {
        for (unsigned group = 0; group < 24; ++group) {
            unsigned type = group < 15 ? group + 7 : group < 21 ? group - 14 : group + 1;
            unsigned start = 0;
            bool started = false;
            for (unsigned i = 0; i < capacity; ++i) {
                if (facts[i].type != type || facts[i].passes != pass) continue;
                if (!started) {
                    while (matches_count % 10) matches[matches_count++] = UINT16_MAX;
                    start = matches_count;
                    started = true;
                }
                unsigned at = matches_count++;
                while (at > start && ordered_before(i, matches[at - 1])) {
                    matches[at] = matches[at - 1]; --at;
                }
                matches[at] = i;
            }
        }
    }
}

static unsigned visible_slot(unsigned physical) {
    for (unsigned i = 0; i < matches_count; ++i)
        if (matches[i] == physical) return i;
    return 0;
}

static uint32_t draw_grid(Addr grid) {
    if (active_box() != owner || LD32(grid + 0x58) != box_cursor(owner))
        return original_grid_draw(grid);
    unsigned physical = slot(owner), pages = page_count(owner);
    unsigned first = filtered_view ? visible_slot(physical) / 100 * 100 : physical / 100 * 100;
    if (filtered_view) {
        select_slot(owner, visible_slot(physical));
        ST16(box_cursor(owner) + 0x1a, matches_count ? (matches_count + 99) / 100 : 1);
    }
    /* Fusion's native availability array and fixed base marker use physical
     * slots too. Remap only while painting; eligibility and transactions keep
     * the original array and selected equipment index outside this call. */
    uint8_t saved_available[100], displayed_available[100];
    Addr available = 0, selected_base = 0;
    unsigned physical_base = UINT16_MAX;
    if (fusion && filtered_view) {
        available = LD32(EQUIPMENT) + 0x399fc;
        for (unsigned cell = 0; cell < 100; ++cell) {
            unsigned visible = first + cell;
            saved_available[cell] = LD8(available + visible);
            unsigned index = visible < matches_count ? matches[visible] : UINT16_MAX;
            displayed_available[cell] = index == UINT16_MAX ? 0 : LD8(available + index);
        }
        for (unsigned cell = 0; cell < 100; ++cell)
            ST8(available + first + cell, displayed_available[cell]);
        selected_base = LD32(grid + 0x64);
        if (guest_object(selected_base)) {
            physical_base = LD16(selected_base);
            unsigned visible_base = UINT16_MAX;
            for (unsigned i = 0; i < matches_count; ++i)
                if (matches[i] == physical_base && physical_base != UINT16_MAX) { visible_base = i; break; }
            ST16(selected_base, visible_base);
        } else selected_base = 0;
    }
    drawing = filtered_view;
    uint32_t result = original_grid_draw(grid);
    drawing = false;
    if (available)
        for (unsigned cell = 0; cell < 100; ++cell)
            ST8(available + first + cell, saved_available[cell]);
    if (selected_base) ST16(selected_base, physical_base);
    for (unsigned cell = 0; cell < 100; ++cell) {
        unsigned index = first + cell;
        if (filtered_view) {
            if (index >= matches_count) break;
            index = matches[index];
        }
        if (index == UINT16_MAX) continue;
        unsigned color = selling && selected(index) ? 0xff40dfff :
            filtered_view && !facts[index].passes ? 0xff777777 : 0xffffffff;
        if (color == 0xffffffff) continue;
        FN(0x76e6fc, NodeVisible)(grid, 12, cell + 2, color);
        FN(0x76e6fc, NodeVisible)(grid, 13, cell + 2, color);
    }
    if (filtered_view) {
        select_slot(owner, physical);
        ST16(box_cursor(owner) + 0x1a, pages);
    }
    return result;
}

static Addr linear_record(Addr equipment, unsigned domain, unsigned index) {
    if (drawing && !domain && equipment == LD32(EQUIPMENT)) {
        if (index >= matches_count || matches[index] == UINT16_MAX) return 0;
        index = matches[index];
    }
    return original_linear_record(equipment, domain, index);
}

/* The native page caption reads the cursor outside the grid draw call. */
static uint32_t display_pages(Addr cursor) {
    if (filtered_view && cursor == box_cursor(owner) &&
        (Addr)(uintptr_t)__builtin_return_address(0) == 0x800f44)
        return matches_count ? (matches_count + 99) / 100 : 1;
    return original_page_count(cursor);
}

static uint32_t display_page(Addr cursor) {
    if (filtered_view && cursor == box_cursor(owner) &&
        (Addr)(uintptr_t)__builtin_return_address(0) == 0x800f30)
        return visible_slot(slot(owner)) / 100;
    return original_page(cursor);
}

static uint32_t equipped_marker(Addr equipment, unsigned index) {
    if (drawing) {
        if (index >= matches_count || matches[index] == UINT16_MAX) return 0;
        index = matches[index];
    }
    return original_equipped(equipment, index);
}

static void refresh_grid(Addr box) {
    Addr grid = FN(0x85cb3c, Addr (*)(Addr, unsigned))(box, fusion ? 7 : merchant_view() ? 8 : 2);
    if (guest_object(grid) && LD32(grid + 0x58) == box_cursor(box))
        /* +0x54 is the native footer mode (2 shows sale value), not a dirty
         * flag. Refresh through the stock widget dispatcher without changing it. */
        FN(0x7b68e4, void (*)(Addr))(grid);
}

static Addr grid_record(Addr equipment, unsigned domain, unsigned page, unsigned cell) {
    if (drawing && !domain && equipment == LD32(EQUIPMENT)) {
        unsigned index = page * 100 + cell;
        if (index >= matches_count || matches[index] == UINT16_MAX) return 0;
        index = matches[index];
        return original_record(equipment, domain, index / 100, index % 100);
    }
    Addr caller = (Addr)(uintptr_t)__builtin_return_address(0);
    Addr record = original_record(equipment, domain, page, cell);
    if (ready && filtered_view && owner && !domain && record && caller == 0x7b9298 &&
        equipment == LD32(EQUIPMENT) && active_box() == owner && box_idle(owner) &&
        !equipment_box_matches(mask, LD16(record + 4))) return 0;
    return record;
}

static uint32_t grid_move(Addr cursor, uint32_t keys) {
    Addr box = owner;
    if (fusion && fusion_resync && box && cursor == box_cursor(box) && active_box() == box) {
        fusion_resync = false;
        return 1;
    }
    if (ready && filtered_view && box && cursor == box_cursor(box) && active_box() == box) {
        if (!matches_count) return 0;
        unsigned pages = page_count(box);
        unsigned previous = visible_slot(slot(box));
        select_slot(box, previous);
        ST16(box_cursor(box) + 0x1a, (matches_count + 99) / 100);
        uint32_t result = original_grid_move(cursor, keys);
        unsigned index = slot(box);
        bool backwards = (keys & (UP | LEFT)) != 0;
        if (index >= matches_count) index = backwards ? matches_count - 1 : 0;
        while (matches[index] == UINT16_MAX)
            index = backwards ? (index ? index - 1 : matches_count - 1) : (index + 1) % matches_count;
        ST16(box_cursor(box) + 0x1a, pages);
        select_slot(box, matches[index]);
        return result;
    }
    return original_grid_move(cursor, keys);
}

static const char *const effects[] = {"Any", "Fire", "Water", "Thunder", "Ice", "Dragon",
    "Poison", "Paralysis", "Sleep", "Blast", "None"};
static const char *const slot_numbers[] = {"0", "1", "2", "3"};
static const char *const orders[] = {"Lowest first", "Highest first"};

static unsigned field_count(void) { return upgrade ? (category ? 4 : 3) : category == 1 || category == 2 ? 6 : 4; }
static unsigned field_at(unsigned index) {
    static const unsigned common[] = {0, 2, 4, 5};
    if (upgrade) { static const unsigned upgrade_fields[] = {0, 1, 4, 5}, all_fields[] = {0, 4, 5}; return category ? upgrade_fields[index] : all_fields[index]; }
    return field_count() == 6 ? index : common[index];
}

static unsigned option_count(unsigned field) {
    if (field == 0) return upgrade ? 3 : 4;
    if (field == 1) return category == 1 ? 15 : category == 2 ? 6 : 1;
    if (field == 2) return 4;
    if (field == 3) return category == 2 ? 6 : category == 3 ? 1 : 11;
    return field == 4 ? (category == 1 || category == 2 ? 6 : 5) : 2;
}

static unsigned setting_value(unsigned field) {
    if (field == 0) return category;
    if (field == 1) return class_index;
    if (field == 2) return subfilter.slots;
    if (field == 3) return subfilter.effect;
    return field == 4 ? sort_mode : descending;
}

static const char *option_name(unsigned field, unsigned value) {
    if (field == 0) return main_rows[value];
    if (field == 1) return category == 1 ? (value ? weapon_rows[value - 1] : "All Weapons") :
        category == 2 ? armor_rows[value] : "All";
    if (field == 2) return slot_numbers[value];
    if (field == 3) return effects[value];
    if (field == 5) return sort_mode == 2 ? (value ? "Z to A" : "A to Z") : orders[value];
    const char *sorts[] = {"Box order", category == 2 ? "Defense" : "Attack", "Alphabetical", "Rarity", "Slots",
        category == 2 ? "Resistance" : "Element/Status"};
    return sorts[value];
}

static void label(unsigned index, const char *prefix, const char *value) {
    char *to = labels[index];
    unsigned n = 0;
    while (*prefix && n < 56) to[n++] = *prefix++;
    while (*value && n < 56) to[n++] = *value++;
    const char *arrow = "  ▼";
    while (*arrow) to[n++] = *arrow++;
    to[n] = 0;
}

static void draw_popup(void) {
    if (!picker || !secondary) return;
    unsigned total = option_count(picker - 1), first = choice / 6 * 6;
    unsigned count = total - first;
    if (count > 6) count = 6;
    Addr cursor = (Addr)(uintptr_t)popup_cursor;
    FN(0x74edec, void (*)(Addr, unsigned, unsigned, unsigned))(cursor, count, 1, 0);
    ST8(cursor + 0xd, choice - first);
    ST32(secondary + 0x54, cursor);
    FN(0x76de60, void (*)(Addr))(secondary);
    FN(0x74533c, GroupVisible)(LD32(panel + 0x24), 16, 1);
    FN(0x7c5500, WordCall)(secondary, count);
    Addr root = bank(panel, 15);
    union { float value; uint32_t bits; } x, y;
    x.value = (float)(merchant_view() ? 270 : equipment_box_panel_x() + 78);
    y.value = (float)equipment_box_panel_y() + 42 + row * 36;
    ST32(root + 0x90, x.bits); ST32(root + 0x94, y.bits);
    ST32(root + 0x54, LD32(root + 0x54) | 0x10000);
    Addr groups = LD32(secondary + 0x70);
    for (unsigned i = 0; i < count; ++i) {
        unsigned group = LD32(groups + i * 4);
        uint32_t color = FN(0x750354, uint32_t (*)(unsigned, unsigned, unsigned, unsigned))(1, first + i == choice, 0, 0);
        FN(0x76e808, SetText)(secondary, group, 1, option_name(picker - 1, first + i));
        FN(0x76e6fc, NodeVisible)(secondary, group, 1, color);
    }
}

static void hide_popup(void) {
    if (!secondary) return;
    FN(0x76dfac, void (*)(Addr))(secondary);
    ST32(secondary + 0x54, saved_popup_cursor);
    FN(0x7c5500, WordCall)(secondary, saved_popup_rows);
    Addr root = bank(panel, 15);
    ST32(root + 0x90, popup_root_x); ST32(root + 0x94, popup_root_y);
    ST32(root + 0x54, LD32(root + 0x54) | 0x10000);
}

static void draw_panel(void) {
    Addr cursor = (Addr)(uintptr_t)panel_cursor;
    unsigned count = field_count();
    FN(0x74edec, void (*)(Addr, unsigned, unsigned, unsigned))(cursor, count, 1, 0);
    ST8(cursor + 0xd, row);
    FN(0x74ecc0, WordCall)(cursor, focused ? 0 : 2);
    ST32(panel + 0x5c, 9);
    FN(0x7c5500, WordCall)(panel, count);
    FN(0x76e530, NodeVisible)(panel, 12, 3, 1);
    FN(0x76e530, NodeVisible)(panel, 14, 3, 1);
    const char *title = "Filter";
    if (picker && option_count(picker - 1) > 6) {
        const char *pages2[] = {"Filter  《 1 / 2 》", "Filter  《 2 / 2 》"};
        const char *pages3[] = {"Filter  《 1 / 3 》", "Filter  《 2 / 3 》", "Filter  《 3 / 3 》"};
        title = option_count(picker - 1) > 12 ? pages3[choice / 6] : pages2[choice / 6];
    }
    FN(0x76e808, SetText)(panel, 14, 3, title);
    const char *prefixes[] = {"Category: ", "Type: ", "Min Slots: ",
        category == 2 ? "Resistance: " : "Element/Status: ", "Sort: ", "Order: "};
    for (unsigned i = 0; i < count; ++i) {
        unsigned field = field_at(i);
        label(i, prefixes[field], option_name(field, setting_value(field)));
        uint32_t color = FN(0x750354, uint32_t (*)(unsigned, unsigned, unsigned, unsigned))(1, focused && i == row, 0, 0);
        FN(0x76e808, SetText)(panel, row_groups[i], 1, labels[i]);
        FN(0x76e530, NodeVisible)(panel, row_groups[i], 1, 1);
        FN(0x76e6fc, NodeVisible)(panel, row_groups[i], 1, color);
    }
    position_panel();
    draw_popup();
}

static void save_panel_neighbors(Addr box) {
    (void)box;
    secondary = LD32(panel + 0xb4);
    if (!guest_object(secondary) || LD32(secondary) != LIST_VTABLE) secondary = 0;
    secondary_was_visible = secondary && LD8(secondary + 0x18);
    if (secondary) {
        saved_popup_cursor = LD32(secondary + 0x54);
        saved_popup_rows = LD32(secondary + 0x64);
        Addr root = bank(panel, 15);
        popup_root_x = LD32(root + 0x90); popup_root_y = LD32(root + 0x94);
        FN(0x74ed74, void (*)(Addr))((Addr)(uintptr_t)popup_cursor);
    }
    secondary_groups_present = secondary_groups_visible = 0;
    Addr gui = LD32(panel + 0x24);
    for (unsigned i = 0; i < sizeof secondary_groups; ++i) {
        unsigned group = secondary_groups[i];
        if (!guest_object(bank(panel, group))) continue;
        secondary_groups_present |= 1u << i;
        if (FN(0x7453fc, GetGroupVisible)(gui, group)) secondary_groups_visible |= 1u << i;
    }
}

static void set_secondary_groups(unsigned visible) {
    Addr gui = LD32(panel + 0x24);
    for (unsigned i = 0; i < sizeof secondary_groups; ++i) {
        unsigned group = secondary_groups[i];
        if ((secondary_groups_present & (1u << i)) && guest_object(bank(panel, group)))
            FN(0x74533c, GroupVisible)(gui, group, (visible >> i) & 1);
    }
}

static void restore_panel_neighbors(void) {
    if (secondary_was_visible && LD32(panel + 0xb4) == secondary && LD32(secondary) == LIST_VTABLE)
        FN(0x76de60, void (*)(Addr))(secondary);
    set_secondary_groups(secondary_groups_visible);
}

static bool open_panel(Addr box) {
    Addr child;
    owned_panel = merchant_view();
    if (owned_panel) {
        /* Register a fresh stock LeftMenu with the native GUI manager. Smithy
         * owns different child widgets; none of those are borrowed or replaced. */
        child = FN(0x85c1e0, Addr (*)(Addr, Addr, Addr, unsigned))(
            LD32(0x1aa1cd8), 0x1a9bfc8, 0, 0x20);
    } else child = FN(0x85cb3c, Addr (*)(Addr, unsigned))(box, 0);
    if (!guest_object(child)) { owned_panel = false; return false; }
    if (LD32(child) != PANEL_VTABLE || LD8(child + 0x18) ||
        LD32(child + 0x74) != 9 || !guest_object(LD32(child + 0x70))) {
        if (owned_panel) FN(LD32(LD32(child) + 4), void (*)(Addr))(child);
        owned_panel = false;
        return false;
    }
    panel = child;
    panel_root = bank(panel, 0);
    if (!guest_object(panel_root)) {
        if (owned_panel) FN(LD32(LD32(panel) + 4), void (*)(Addr))(panel);
        panel = 0; owned_panel = false;
        return false;
    }
    panel_root_x = LD32(panel_root + 0x90);
    panel_root_y = LD32(panel_root + 0x94);
    saved_cursor = LD32(panel + 0x54);
    saved_mode = LD32(panel + 0x98);
    saved_rows = LD32(panel + 0x5c);
    saved_visible_rows = LD32(panel + 0x64);
    saved_enabled[0] = LD32(panel + 0xa4);
    saved_enabled[1] = LD32(panel + 0xa8);
    saved_last_enabled = LD8(panel + 0xac);
    FN(0x74ed74, void (*)(Addr))((Addr)(uintptr_t)panel_cursor);
    ST32(panel + 0x54, (Addr)(uintptr_t)panel_cursor);
    ST32(panel + 0x98, 7); /* Keep the native cursor update, skip the stock labels. */
    FN(0x7c4120, WordCall)(panel, 1);
    picker = row = choice = 0;
    save_panel_neighbors(box);
    FN(0x76de60, void (*)(Addr))(panel);
    /* Showing the parent also shows its secondary list. Keep only the filter rows. */
    if (secondary) FN(0x76dfac, void (*)(Addr))(secondary);
    set_secondary_groups(0);
    /* Native coordinates are 1280 wide. Keep a 20-unit gap before the box
     * at x=870 while leaving both equipment details on the far left. */
    position_panel();
    draw_panel();
    return true;
}

static void close_panel(void) {
    if (!panel) return;
    if ((owned_panel || (box_instance() == owner &&
        FN(0x85cb3c, Addr (*)(Addr, unsigned))(owner, 0) == panel)) &&
        LD32(panel) == PANEL_VTABLE && LD32(panel + 0x54) == (Addr)(uintptr_t)panel_cursor) {
        hide_popup();
        FN(0x76dfac, void (*)(Addr))(panel);
        if (bank(panel, 0) == panel_root) {
            ST32(panel_root + 0x90, panel_root_x);
            ST32(panel_root + 0x94, panel_root_y);
            ST32(panel_root + 0x54, LD32(panel_root + 0x54) | 0x10000);
        }
        FN(0x7c5500, WordCall)(panel, 0);
        ST32(panel + 0x54, saved_cursor);
        ST32(panel + 0x98, saved_mode);
        ST32(panel + 0x5c, saved_rows);
        ST32(panel + 0xa4, saved_enabled[0]);
        ST32(panel + 0xa8, saved_enabled[1]);
        ST8(panel + 0xac, saved_last_enabled);
        FN(0x7c5500, WordCall)(panel, saved_visible_rows);
        restore_panel_neighbors();
    }
    if (owned_panel) FN(LD32(LD32(panel) + 4), void (*)(Addr))(panel);
    panel = 0;
    owned_panel = false;
}

static void sync_selection(void) {
    if (fusion) { fusion_resync = true; return; }
    if (!merchant_view()) return;
    unsigned index = slot(owner);
    Addr record = original_record(LD32(EQUIPMENT), 0, index / 100, index % 100);
    if (selling) {
        FN(0x8ec9a4, void (*)(Addr, Addr, unsigned))(owner, record, 0);
        FN(0x8ecd14, void (*)(Addr))(owner);
        return;
    }
    ST16(owner + 0x5c, record ? LD16(record + 4) & 31 : 8);
    FN(0x8ff02c, void (*)(Addr, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned))(
        owner, index / 100, index % 100, 0, 0, 0, 0, 0);
    FN(0x9026b8, void (*)(Addr))(owner);
    FN(0x902784, void (*)(Addr))(owner);
}

static void apply_settings(void) {
    mask = category == 1 ? (class_index ? 1u << weapon_tags[class_index - 1] : WEAPONS) :
        category == 2 ? (class_index ? 1u << class_index : ARMOR) : category == 3 ? TALISMANS : upgrade ? WEAPONS | ARMOR : 0x1fffffe;
    filtered_view = true;
    unsigned physical = slot(owner);
    rebuild_matches(owner);
    if (!slot_matches(LD32(EQUIPMENT), physical)) seek(owner, 0, false);
    refresh_grid(owner);
    sync_selection();
    FN(0x85ea84, void (*)(void))();
}

static void focus_grid(void) {
    focused = false;
    picker = choice = 0;
    draw_panel();
}

static void clear_filters(void) {
    close_panel();
    category = class_index = picker = choice = sort_mode = row = 0;
    subfilter = (GearFilter){0};
    descending = focused = false;
    mask = 0;
    filtered_view = false;
    refresh_grid(owner);
    sync_selection();
    FN(0x85ea84, void (*)(void))();
}

static void choose_setting(unsigned field, unsigned value) {
    if (field == 0) { category = value; class_index = 0; subfilter = (GearFilter){0}; if (sort_mode >= option_count(4)) sort_mode = 0; }
    else if (field == 1) class_index = value;
    else if (field == 2) subfilter.slots = value;
    else if (field == 3) subfilter.effect = value;
    else if (field == 4) { sort_mode = value; descending = value != 0 && value != 2; }
    else descending = value;
    apply_settings();
}

static void update_panel(uint32_t pressed, uint32_t repeated) {
    if (picker) {
        if (pressed & (CANCEL | LEFT)) {
            hide_popup(); picker = 0;
        } else if (pressed & CONFIRM) {
            unsigned field = picker - 1, value = choice;
            hide_popup(); picker = 0;
            choose_setting(field, value);
        } else if (repeated & UP) choice = choice ? choice - 1 : option_count(picker - 1) - 1;
        else if (repeated & DOWN) choice = (choice + 1) % option_count(picker - 1);
        else return;
    } else if (pressed & (CANCEL | RIGHT)) { focus_grid(); return; }
    else if (pressed & CONFIRM) {
        if (!secondary) return;
        picker = field_at(row) + 1;
        choice = setting_value(field_at(row));
    } else if (repeated & UP) row = row ? row - 1 : field_count() - 1;
    else if (repeated & DOWN) row = (row + 1) % field_count();
    else return;
    draw_panel();
}

static Addr bank(Addr object, unsigned group) {
    Addr gui = LD32(object + 0x24);
    if (!guest_object(gui) || LD32(gui + 0x298) <= group) return 0;
    Addr banks = LD32(gui + 0xf8);
    return guest_object(banks) ? LD32(banks + group * 4) : 0;
}

static void move_prompt(Addr group, uint32_t y) {
    ST32(group + 0x94, y);
    ST32(group + 0x54, LD32(group + 0x54) | 0x10000);
}

static void sale_prompts(Addr object, unsigned mode, unsigned flags) {
    unsigned old[8]; Addr custom = object + 0x228;
    for (unsigned i = 0; i < 8; ++i) old[i] = LD32(custom + i * 4);
    selection_label();
    /* buttonName IDs differ from pad bits: 0 is the west face action (Xbox X),
     * 3 is native Confirm (Xbox B). Extras render in reverse insertion order. */
    const unsigned icons[] = {132, 3, 0};
    const char *texts[] = {mask ? "Filter (on)" : "Filter",
        selected_count ? sell_label : "Confirm/Sell", selected_count ? selected_label : "Select"};
    for (unsigned hint = batch_pending ? 1 : 0; hint < (batch_pending ? 2u : 3u); ++hint) {
        if (!(view_features & (hint ? BATCH_SALE : SALE_FILTER))) continue;
        for (unsigned i = 0; i < 4; ++i) {
            Addr entry = custom + i * 8;
            if (LD32(entry) != UINT32_MAX) continue;
            ST32(entry, icons[hint]); ST32(entry + 4, (Addr)(uintptr_t)texts[hint]); break;
        }
    }
    original_prompts(object, mode, flags, 1);
    for (unsigned i = 0; i < 8; ++i) ST32(custom + i * 4, old[i]);
}

static void control_hints(Addr object, const char *const hints[4]) {
    for (unsigned i=0;i<4;++i) {
        FN(0x74533c,GroupVisible)(LD32(object+0x24),i,hints[i]!=0);
        FN(0x76e530,NodeVisible)(object,i,1,0);
        if(hints[i]) FN(0x76e808,SetText)(object,i,2,hints[i]);
    }
}

static void refresh_prompts(Addr object, unsigned mode, unsigned flags, unsigned force) {
    if (!ready || !guest_object(object) || LD32(object) != PROMPT_VTABLE) {
        original_prompts(object, mode, flags, force); return;
    }
    Addr groups[] = {bank(object, 0), bank(object, 1), bank(object, 2)};
    bool have_groups = guest_object(groups[0]) && guest_object(groups[1]) && guest_object(groups[2]);
    if (prompt_owner == object && have_groups && groups[0] == prompt_groups[0] &&
        groups[1] == prompt_groups[1] && groups[2] == prompt_groups[2])
        for (unsigned i = 0; i < 3; ++i) move_prompt(groups[i], prompt_positions[i]);
    prompt_owner = 0;
    if (native_items_active() && native_items_picker_active()) {
        original_prompts(object,mode,flags,1);
        const char *hints[]={"<ICON KEY_UD> Choose order","<ICON PAD_A> Apply","<ICON PAD_B> Cancel","<ICON ANALOG_RS> Close"};
        control_hints(object,hints); return;
    }
    if (native_items_active()) {
        original_prompts(object,mode,flags,1);
        const char *hints[]={native_items_sort_label(),native_items_features() & ITEM_SORT ? "<ICON ANALOG_RS> Sort options" : 0,native_items_features() & ITEM_TABS ? "<ICON PAD_ZL> / <ICON PAD_ZR> Tabs" : 0,"<ICON PAD_SELECT> Help"};
        control_hints(object,hints); return;
    }
    if (native_weapon_tree_active()) {
        original_prompts(object,mode,flags,1);
        const char *hints[]={native_weapon_tree_filter_hint(),native_weapon_tree_action_hint(),"<ICON PAD_B> Back",native_weapon_tree_can_fold()?"<ICON PAD_X> Expand / Fold":0};
        control_hints(object,hints); return;
    }
    if (native_forge_active()) {
        original_prompts(object,mode,flags,1);
        const char *hints[]={native_forge_hunter_label(),"<ICON PAD_A> Select / Craft","<ICON PAD_B> Back","<ICON ANALOG_RS> Filter / Sort"};
        if(native_forge_options_active()) {
            hints[0]="<ICON KEY_UD> Choose";
            hints[1]="<ICON PAD_A> Confirm";
            hints[3]="<ICON ANALOG_RS> Clear / Close";
        }
        control_hints(object,hints);
        return;
    }
    if (combo_owner && LD8(combo_owner+0x80)==0) {
        original_prompts(object,mode,flags,1);
        const char *hints[]={"<ICON PAD_X> Combinable / Order","<ICON PAD_A> Combine","<ICON PAD_B> Back","<ICON PAD_L> / <ICON PAD_R> Tabs"};
        control_hints(object,hints);
        return;
    }
    if (owner && active_box()==owner && box_idle(owner) && panel && focused) {
        original_prompts(object,mode,flags,1);
        const char *hints[]={"<ICON KEY_UD> Choose",picker?"<ICON PAD_A> Apply":"<ICON PAD_A> Open",picker?"<ICON PAD_B> Cancel":"<ICON PAD_B> Equipment box","<ICON ANALOG_RS> Clear filters"};
        control_hints(object,hints); return;
    }
    if (selling && owner && active_box() == owner && batch_pending && LD8(owner + 5) == 9) {
        sale_prompts(object, mode, flags); return;
    }
    if (owner && active_box() == owner && box_idle(owner) &&
        ((upgrade && (mode == 0x51 || mode == 0x52 || mode == 0x53 || mode == 0xc7 || mode == 0xcb || mode == 0xcc)) ||
         (selling && (mode == 0x53 || mode == 0x19 || mode == 0x1a || mode == 0x20)))) {
        if (selling) { sale_prompts(object, mode, flags); return; }
        Addr custom = object + 0x228;
        if (LD32(custom) == UINT32_MAX) original_prompts(object, mode, flags, 1);
        for (unsigned i = 0; i < 4; ++i) {
            Addr entry = custom + i * 8;
            if (LD32(entry) != UINT32_MAX) continue;
            Addr old_text = LD32(entry + 4);
            ST32(entry, 132);
            ST32(entry + 4, (Addr)(uintptr_t)(mask ? "Filter (on)" : "Filter"));
            original_prompts(object, mode, flags, 1);
            ST32(entry, UINT32_MAX); ST32(entry + 4, old_text);
            return;
        }
        original_prompts(object, mode, flags, force); return;
    }
    if (!have_groups || !owner || active_box() != owner || !box_idle(owner) ||
        (mode != 0x1c && mode != 0x1d) || (flags & 4)) {
        original_prompts(object, mode, flags, force); return;
    }
    Addr custom = object + 0x228;
    if (LD32(custom) == UINT32_MAX) original_prompts(object, mode, flags, 1);
    unsigned help = LD32(custom);
    if ((help != 14 && help != 15) || LD32(custom + 8) != UINT32_MAX ||
        LD32(custom + 16) != UINT32_MAX || LD32(custom + 24) != UINT32_MAX) {
        original_prompts(object, mode, flags, force); return;
    }
    Addr old_text = LD32(custom + 12);
    ST32(custom + 8, 132);
    ST32(custom + 12, (Addr)(uintptr_t)(mask ? "Filter (on)" : "Filter"));
    original_prompts(object, mode, flags, 1);
    ST32(custom + 8, UINT32_MAX);
    ST32(custom + 12, old_text);
    for (unsigned i = 0; i < 3; ++i) {
        prompt_groups[i] = groups[i];
        prompt_positions[i] = LD32(groups[i] + 0x94);
    }
    /* Native groups 0-3 now hold Sort, Skills, Filter, Help. */
    move_prompt(groups[0], prompt_positions[1]);
    move_prompt(groups[1], prompt_positions[2]);
    move_prompt(groups[2], prompt_positions[0]);
    prompt_owner = object;
}

static uint32_t update_view(Addr box, unsigned kind) {
    BoxUpdate original_update = kind == 3 ? original_fusion_update : kind == 2 ? original_sell_update : kind ? original_smith_update : original_box_update;
    if (!ready || view_instance(kind) != box ||
        (kind == 3 ? LD8(box + 4) != 2 || LD32(box + 0x6c) != 0 : kind == 2 ? LD8(box + 4) != 6 : kind ? LD8(box + 4) != 7 : LD32(box + 0x40) != 3 || LD32(box + 0x74) != 5))
        return original_update(box);
    if (owner && (owner != box || (fusion ? 3u : selling ? 2u : upgrade) != kind)) { reset_selection(); close_panel(); owner = 0; mask = 0; filtered_view = false; }
    /* Keep an in-progress selection and its native confirmation together. */
    if (!owner) {
        const unsigned required[] = {EQUIPMENT_FILTER, UPGRADE_FILTER, SALE_FILTER | BATCH_SALE, FUSION_GRID};
        view_features = ui_features();
        if (!(view_features & required[kind])) return original_update(box);
    }
    fusion = kind == 3;
    upgrade = kind == 1;
    selling = kind == 2;
    if (active_box() != box) return original_update(box);
    bool entered = owner != box;
    if (entered) {
        owner = box; panel = 0; mask = fusion ? ARMOR : 0; filtered_view = focused = false;
        category = class_index = picker = choice = sort_mode = row = 0;
        subfilter = (GearFilter){0}; descending = false;
    }
    bool idle = box_idle(box);
    if (filtered_view != (idle && mask != 0)) {
        filtered_view = idle && mask != 0;
        if (filtered_view) { rebuild_matches(box); if (!seek(box, slot(box), false) && fusion) select_slot(box, UINT16_MAX); sync_selection(); }
        refresh_grid(box);
    }
    if (!idle) {
        close_panel();
        /* The native Yes handler clears substate 9 before calling the sale
         * routine. Scope the batch to this confirmation update, not that byte. */
        batch_committing = selling && batch_pending && LD8(box + 5) == 9;
        uint32_t result = original_update(box);
        batch_committing = false;
        if (selling && batch_pending && box_idle(box)) { batch_pending = false; FN(0x85ea84, void (*)(void))(); }
        return result;
    }
    if (fusion) {
        uint32_t state = LD32(box + 4), input = LD32(INPUT);
        uint32_t pressed = guest_object(input) ? LD32(input + 0x6bfc) : 0;
        if (!matches_count && (pressed & CONFIRM)) return 1;
        uint32_t result = original_update(box);
        if (active_box() == box && box_idle(box) &&
            (entered || state != LD32(box + 4) || (pressed & (CONFIRM | 0x1000)))) {
            /* Keep native physical indices for details, eligibility and fusion.
             * Only presentation and directional movement use the packed grid. */
            unsigned previous = slot(box);
            rebuild_matches(box);
            if (!seek(box, previous, false)) select_slot(box, UINT16_MAX);
            if (slot(box) != previous) sync_selection();
            refresh_grid(box);
        }
        return result;
    }
    Addr input = LD32(INPUT);
    if (!guest_object(input)) return original_update(box);
    uint32_t pressed = LD32(input + 0x6bfc);
    bool toggle = (!selling || (view_features & SALE_FILTER)) && (forge_input_isPressed(5) || forge_input_isKeyPressed(62)); /* R3 / F5 */
    if (toggle) {
        if (mask) clear_filters();
        else if (open_panel(box)) { focused = true; apply_settings(); draw_panel(); }
        return 1;
    }
    if (mask && !panel && open_panel(box)) { focused = false; draw_panel(); }
    if (panel && !focused && (pressed & LEFT) && visible_slot(slot(box)) % 10 == 0) {
        focused = true; draw_panel(); FN(0x85ea84,void (*)(void))(); return 1;
    }
    if (panel && focused) {
        update_panel(pressed, pressed | LD32(input + 0x6c34));
        if(pressed) FN(0x85ea84,void (*)(void))();
        return 1;
    }
    if (selling && (view_features & BATCH_SALE) && (forge_input_isPressed(3) || forge_input_isKeyPressed(27))) { /* Xbox X / keyboard X */
        toggle_selected(slot(box)); refresh_grid(box); FN(0x85ea84, void (*)(void))(); return 1;
    }
    if (selling && (pressed & 0x1000)) reset_selection(); /* Native Sort moves real records. */
    if (selling && selected_count && (pressed & CONFIRM)) {
        if (!validate_selection()) { reset_selection(); FN(0x85ea84, void (*)(void))(); return 1; }
        for (unsigned i = 0; i < 2000; ++i) if (selected(i)) { select_slot(box, i); break; }
        sync_selection(); batch_preparing = batch_pending = true;
        uint32_t result = original_update(box);
        batch_preparing = false;
        if (LD8(box + 5) != 9) batch_pending = false;
        return result;
    }
    if (mask && (pressed & CONFIRM)) {
        Addr equipment = LD32(EQUIPMENT);
        unsigned index = slot(box);
        if (!guest_object(equipment) || index >= page_count(box) * CELLS_PER_PAGE ||
            !slot_matches(equipment, index)) return 1;
    }
    uint32_t result = original_update(box);
    if (active_box() == box && box_idle(box)) {
        if (mask && (pressed & 0x1000)) {
            rebuild_matches(box); seek(box, slot(box), false); refresh_grid(box);
        }
        if (entered) FN(0x85ea84, void (*)(void))();
    }
    return result;
}

static bool weapon_fusion(Addr box) {
    /* Armor Fusion's separate weapon feature shares this native controller. */
    Addr label = LD32(box + 0x114);
    if (!guest_object(label)) return false;
    const char *weapon_label = "Fuse Weapons";
    for (unsigned i = 0; weapon_label[i]; ++i)
        if (LD8(label + i) != (unsigned char)weapon_label[i]) return false;
    return LD8(label + 12) == 0;
}

static uint32_t update_fusion(Addr box) {
    fusion_owner = box;
    if (LD8(box + 4) != 2 || LD32(box + 0x6c) != 0 || weapon_fusion(box)) {
        if (fusion && owner == box) { owner = 0; mask = 0; filtered_view = false; fusion = fusion_resync = false; }
        return original_fusion_update(box);
    }
    return update_view(box, 3);
}

static uint32_t update_box(Addr box) { return update_view(box, false); }
static uint32_t update_smith(Addr box) { uint32_t result; if(native_forge_frame(box,original_smith_update,&result)) return result; return update_view(box, 1); }
static uint32_t update_sell(Addr box) { return update_view(box, 2); }

static uint32_t update_rewards(Addr screen, unsigned mode) {
    if (reward_owner != screen && !(ui_features() & SEND_REWARDS)) return original_rewards(screen, mode);
    static const uint8_t offsets[] = {0x5c, 0x64, 0x6c, 0x74, 0x5c, 0x5c};
    if (mode > 5) return original_rewards(screen, mode);
    if (reward_owner != screen) {
        reward_owner = screen; sending_rewards = false;
        Addr children = LD32(screen + 0x34);
        reward_menu = guest_object(children) && LD32(screen + 0x30) ? LD32(children) : 0;
        forge_log_trace("[rewards] screen=%x menu=%x", screen, reward_menu);
    }
    reward_seen = reward_epoch;
    /* The native three-row selector keeps its static captions in banks 6..8. */
    if (guest_object(reward_menu) && LD32(reward_menu) == 0x1975b7c && LD32(reward_menu + 0x4c) == 1)
        FN(0x76e808, SetText)(reward_menu, 7, 1, "Send all to the Item Box");
    Addr input = LD32(INPUT);
    if (!guest_object(input)) return original_rewards(screen, mode);
    uint32_t pressed = LD32(input + 0x6bfc);
    bool start = LD32(screen + 0x44) == 2 &&
        LD8(screen + 0xad) + LD16(screen + 0xb0) * LD8(screen + 0xae) == 1 && (pressed & CONFIRM);
    if (!sending_rewards || LD32(screen + 0x44) != 4 || (pressed & CANCEL)) {
        sending_rewards = false;
        uint32_t result = original_rewards(screen, mode);
        if (start && LD32(screen + 0x44) == 4) { sending_rewards = true; reward_next = 0; }
        return result;
    }
    Addr list = LD32(screen + offsets[mode]);
    unsigned count = LD32(screen + offsets[mode] + 4);
    unsigned cols = LD8(screen + 0xda), rows = LD8(screen + 0xdb);
    if (!guest_object(list) || count > 1024 || !cols || !rows) {
        sending_rewards = false; return original_rewards(screen, mode);
    }
    while (reward_next < count && !LD16(list + reward_next * 4)) ++reward_next;
    if (reward_next >= count) { sending_rewards = false; return original_rewards(screen, mode); }
    Addr entry = list + reward_next * 4;
    uint32_t before = LD32(entry);
    ST8(screen + 0xd8, reward_next % cols);
    ST8(screen + 0xd9, reward_next / cols % rows);
    ST16(screen + 0xdc, reward_next / (cols * rows));
    /* One stock transfer per frame. Disable hold-repeat while injecting this
     * press; full/partial stacks and special rewards keep the native rules. */
    uint32_t held = LD32(input + 0x6bf4), dirs = LD32(input + 0x6c34);
    ST32(input + 0x6bfc, CONFIRM); ST32(input + 0x6bf4, 0); ST32(input + 0x6c34, 0);
    uint32_t result = original_rewards(screen, mode);
    ST32(input + 0x6bfc, pressed); ST32(input + 0x6bf4, held); ST32(input + 0x6c34, dirs);
    if (!LD16(entry) || LD32(entry) == before) ++reward_next;
    if (LD32(screen + 0x44) != 4) sending_rewards = false;
    return result;
}

/* The Meownster/housekeeper Swap dialog uses its own event controller,
 * rather than uUIResult's quest-reward channel. Drive its native send path. */
static uint32_t update_swap(Addr screen) {
    if (swap_owner != screen && !(ui_features() & SEND_SWAP)) return original_swap(screen);
    if(swap_owner!=screen) { swap_owner=screen; sending_swap=false; }
    swap_seen=reward_epoch; swap_menu=LD32(screen+8);
    bool supported=guest_object(swap_menu) && LD32(swap_menu)==0x1975b7c && LD32(swap_menu+0x4c)==7;
    if(!supported) { sending_swap=false; return original_swap(screen); }
    FN(0x76e808, SetText)(swap_menu,7,1,"Send all to the Item Box");
    Addr input=LD32(INPUT);
    if(!guest_object(input)) return original_swap(screen);
    uint32_t pressed=LD32(input+0x6bfc);
    unsigned state=LD32(screen+0x10);
    bool start=state==1 && LD8(screen+0x2d)+LD8(screen+0x2e)*LD16(screen+0x30)==1 && (pressed&CONFIRM);
    if(!sending_swap || state!=4 || (pressed&CANCEL)) {
        sending_swap=false;
        uint32_t result=original_swap(screen);
        if(start && LD32(screen+0x10)==4) { sending_swap=true; swap_next=0; }
        return result;
    }
    Addr vector=LD32(screen+0x14);
    if(!guest_object(vector)) { sending_swap=false; return original_swap(screen); }
    Addr list=LD32(vector); unsigned count=LD32(vector+4);
    unsigned cols=LD8(screen+0x5a),rows=LD8(screen+0x5b);
    if(!guest_object(list) || count>1024 || !cols || !rows) { sending_swap=false; return original_swap(screen); }
    while(swap_next<count && !LD16(list+swap_next*4)) ++swap_next;
    unsigned action=CONFIRM;
    uint32_t before=0; Addr entry=0;
    if(swap_next==count) { sending_swap=false; action=CANCEL; }
    else {
        entry=list+swap_next*4; before=LD32(entry);
        ST8(screen+0x58,swap_next%cols); ST8(screen+0x59,swap_next/cols%rows);
        ST16(screen+0x5c,swap_next/(cols*rows));
    }
    uint32_t held=LD32(input+0x6bf4),dirs=LD32(input+0x6c34);
    ST32(input+0x6bfc,action); ST32(input+0x6bf4,0); ST32(input+0x6c34,0);
    uint32_t result=original_swap(screen);
    ST32(input+0x6bfc,pressed); ST32(input+0x6bf4,held); ST32(input+0x6c34,dirs);
    if(entry && (!LD16(entry) || LD32(entry)==before)) ++swap_next;
    if(LD32(screen+0x10)!=4) sending_swap=false;
    return result;
}

/* Trade Center's shared Claim Items controller. Its native send path checks
 * Item Box capacity and removes a cargo stack only after a successful deposit. */
static uint32_t update_cargo(Addr screen) {
    if (cargo_owner != screen && !(ui_features() & SEND_CARGO)) return original_cargo(screen);
    if (cargo_owner!=screen) { cargo_owner=screen; sending_cargo=false; }
    cargo_seen=reward_epoch;
    cargo_menu=FN(0x85cb3c, Addr (*)(Addr,unsigned))(screen,8);
    unsigned state=LD8(screen+7);
    uint32_t pressed=LD32(screen+0x80);
    bool start=state==0 && LD8(screen+0x185)+LD8(screen+0x186)*LD16(screen+0x188)==1 && (pressed&CONFIRM);
    uint32_t result;
    if (!sending_cargo || state!=2 || (pressed&CANCEL)) {
        sending_cargo=false;
        result=original_cargo(screen);
        if(start && LD8(screen+7)==2) { sending_cargo=true; cargo_next=0; }
    } else {
        Addr village=LD32(0x1a583a8);
        if (!guest_object(village)) { sending_cargo=false; return original_cargo(screen); }
        while(cargo_next<90) {
            Addr entry=village+0xea4+(cargo_next/30)*0x88+0x10+(cargo_next%30)*4;
            if(LD16(entry) && LD16(entry+2)) break;
            ++cargo_next;
        }
        uint32_t inputs[]={LD32(screen+0x80),LD32(screen+0x84),LD32(screen+0x88)};
        unsigned action=CONFIRM;
        if(cargo_next==90) { sending_cargo=false; action=CANCEL; }
        else {
            ST8(screen+0x2ac,cargo_next%10); ST8(screen+0x2ad,cargo_next/10);
            ++cargo_next;
        }
        ST32(screen+0x80,action); ST32(screen+0x84,0); ST32(screen+0x88,0);
        result=original_cargo(screen);
        ST32(screen+0x80,inputs[0]); ST32(screen+0x84,inputs[1]); ST32(screen+0x88,inputs[2]);
        if(LD8(screen+7)!=2) sending_cargo=false;
    }
    if(guest_object(cargo_menu) && LD32(cargo_menu)==0x1977610)
        FN(0x76e808, SetText)(cargo_menu,6,1,"Send all to Item Box");
    return result;
}

static Addr combo_flags(Addr self) {
    return FN(LD32(LD32(self) + 0x30), Addr (*)(Addr))(self);
}

static unsigned combo_group(Addr item) {
    unsigned icon = LD8(item + 0x18), id = LD16(item + 8);
    if (icon == 30 || icon == 32 || icon == 33 || icon == 35 || icon == 37) return 3;
    if (icon == 22 || (id >= 27 && id <= 31)) return 1;
    return 2;
}

static __attribute__((minsize)) void fill_combo(Addr self, Addr cursor) {
    if (self != combo_owner || !combo_category) { original_combo_fill(self, cursor); return; }
    Addr manager = LD32(0x1a583a8), flags = combo_flags(self);
    unsigned total = FN(0x394c80, unsigned (*)(Addr))(manager);
    if (total > 255) { original_combo_fill(self, cursor); return; }
    Addr order = FN(0x394d6c, Addr (*)(Addr, unsigned, unsigned))(manager, LD32(self + 0x1a8), 1);
    uint8_t saved[256], map[256];
    unsigned count = 0, old_flags = LD8(flags);
    for (unsigned i = 0; i < 256; ++i) { saved[i] = LD8(self + 0xa8 + i); map[i] = 255; }
    for (unsigned i = 0; i < total; ++i) {
        unsigned id = old_flags & 1 ? saved[i] : order ? LD8(order + i) : i;
        if (id >= total) continue;
        Addr recipe = FN(0x3938bc, Addr (*)(Addr, unsigned))(manager, id);
        if (!recipe) continue;
        Addr item = FN(0x394228, Addr (*)(Addr, unsigned))(manager, LD16(recipe + 0x10));
        if (!item || (combo_category && combo_group(item) != combo_category)) continue;
        map[count++] = id;
    }
    for (unsigned offset = 0x14; offset <= 0x38; offset += 0x24) {
        Addr c = self + offset;
        if (LD16(c + 0x14) != count) {
            FN(0x74ee34, void (*)(Addr, unsigned, unsigned))(c, count, 3);
            ST8(c + 0xd, 0);
        }
    }
    for (unsigned i = 0; i < 256; ++i) ST8(self + 0xa8 + i, map[i]);
    ST8(flags, old_flags | 1);
    original_combo_fill(self, cursor);
    ST8(flags, old_flags);
    for (unsigned i = 0; i < 256; ++i) ST8(self + 0xa8 + i, saved[i]);
}

static void tab_position(Addr node, float x, float y) {
    union { float f; uint32_t u; } px={.f=x},py={.f=y};
    ST32(node+0x90,px.u); ST32(node+0x94,py.u);
    ST32(node+0x54,LD32(node+0x54)|0x10000);
}

static void style_combo_tab(Addr tab, bool active) {
    Addr root=bank(tab,0), background=bank(tab,1), row=bank(tab,9);
    /* Raise the active tab and enlarge its icon, keeping the native frame. */
    ST32(root+0x94,active ? 0x41000000 : 0x41800000);
    ST32(root+0x54,LD32(root+0x54)|0x10000);
    ST32(background+0xa4,active ? 0x3fe66666 : 0x3fb33333);
    ST32(background+0x54,LD32(background+0x54)|0x10000);
    tab_position(row,active ? -44.0f : -22.5f,active ? 1.0f : 0.5f);
    ST32(row+0xa0,active ? 0x3f800000 : 0x3f400000);
    ST32(row+0xa4,active ? 0x3f800000 : 0x3f400000);
    ST32(row+0x54,LD32(row+0x54)|0x10000);
}

static __attribute__((minsize)) void draw_combo_tabs(void) {
    static const unsigned ids[]={1,9,83,99};
    static const float starts[]={0,98,196,294};
    for (unsigned i=0;i<4;++i) {
        bool created=!combo_tabs[i];
        if (created) {
            Addr tab=FN(0x85c1e0,Addr (*)(Addr,Addr,Addr,unsigned))(
                LD32(0x1aa1cd8),0x1a9c780,0,0x22);
            if (!guest_object(tab)) continue;
            combo_tabs[i]=tab;
            ST32(tab+0xb4,2);
        }
        Addr tab=combo_tabs[i], gui=LD32(tab+0x24);
        Addr original_gui=LD32(LD32(combo_owner+0x10)+0x24);
        ST32(gui+0x14c,LD32(original_gui+0x14c));
        ST32(gui+0x280,LD32(original_gui+0x280));
        bool reshown=!LD8(tab+0x18);
        if (reshown) FN(0x76de60,void (*)(Addr))(tab);
        /* Decorative tabs must not activate their unused description controllers. */
        if (created || reshown) {
            FN(0x76dfac,void (*)(Addr))(LD32(tab+0x98));
            FN(0x76dfac,void (*)(Addr))(LD32(tab+0x9c));
            FN(0x76dfac,void (*)(Addr))(LD32(tab+0xb0));
        }
        if (created || reshown)
            for (unsigned g=1;g<LD32(gui+0x298);++g)
                FN(0x74533c,GroupVisible)(gui,g,g==1 || g==2 || g==9);
        if (!created) {
            if (combo_styled!=combo_category)
                style_combo_tab(tab,i==combo_category);
            continue;
        }
        tab_position(bank(tab,0),870+starts[i],16);
        Addr background=bank(tab,1);
        ST32(background+0xa0,0x40866666); ST32(background+0xa4,0x3fe66666);
        ST32(background+0x54,LD32(background+0x54)|0x10000);
        tab_position(bank(tab,2),0,0);
        Addr row=bank(tab,9);
        tab_position(row,-16.5f,4.5f);
        ST32(row+0xa0,0x3f400000); ST32(row+0xa4,0x3f400000);
        ST32(row+0x54,LD32(row+0x54)|0x10000);
        FN(0x76e530,NodeVisible)(tab,9,4,0);
        FN(0x76e530,NodeVisible)(tab,9,2,1);
        FN(0x76e530,NodeVisible)(tab,9,3,0);
        /* Primitive1 is the parent Null: keep it visible for its icon/text children. */
        style_combo_tab(tab,i==combo_category);
        Addr item=FN(0x394228,Addr (*)(Addr,unsigned))(LD32(0x1a583a8),ids[i]);
        FN(0x76e62c,void (*)(Addr,unsigned,unsigned,Addr,unsigned,unsigned))(tab,9,2,item,0,1);
    }
    combo_styled=combo_category;
    FN(0x74533c,GroupVisible)(LD32(LD32(combo_owner+0x10)+0x24),8,0);
}

static __attribute__((minsize)) void refresh_combo(void) {
    Addr self=combo_owner;
    if (!self) return;
    unsigned count=FN(0x394c80,unsigned (*)(Addr))(LD32(0x1a583a8));
    for (unsigned offset=0x14;offset<=0x38;offset+=0x24) {
        FN(0x74ee34,void (*)(Addr,unsigned,unsigned))(self+offset,count,3);
        ST8(self+offset+0xd,0);
    }
    FN(0x38c854,void (*)(Addr))(self);
    fill_combo(self,self+0x14);
    FN(0x38cdec,void (*)(Addr))(self);
    FN(0x38ced0,void (*)(Addr,Addr))(self,self+0x14);
    bool any=LD16(self+0x28)!=0;
    FN(0x74ecc0,WordCall)(self+0x14,any ? 0 : 2);
    /* Leave the native reorder cursor inactive while browsing the new tab. */
    FN(0x74ecc0,WordCall)(self+0x38,2);
    FN(any ? 0x76de60 : 0x76dfac,void (*)(Addr))(LD32(self+0xc));
    FN(0x7d0014,void (*)(Addr))(LD32(self+0x10));
    FN(0x76e808,SetText)(LD32(self+0x10),5,3,any ? "Combo List" : "No matching recipes");
    FN(0x85ea84,void (*)(void))();
}

static __attribute__((minsize)) void release_combo(void) {
    if (!combo_owner) return;
    for (unsigned i=0;i<4;++i) {
        if (guest_object(combo_tabs[i]) && LD32(combo_tabs[i])==0x1971ae8)
            FN(LD32(LD32(combo_tabs[i])+4),void (*)(Addr))(combo_tabs[i]);
        combo_tabs[i]=0;
    }
    Addr list=LD32(combo_owner+0x10), left=LD32(combo_owner+0xc);
    bool gui_valid=guest_object(list) && guest_object(LD32(list+0x24));
    bool left_valid=guest_object(left) && guest_object(LD32(left+0x24));
    bool left_visible=left_valid && LD8(left+0x18);
    bool restore=combo_category!=0;
    combo_category=0;
    if (restore && gui_valid && left_valid) refresh_combo();
    if (!left_visible && left_valid) FN(0x76dfac,void (*)(Addr))(left);
    if (gui_valid) FN(0x74533c,GroupVisible)(LD32(list+0x24),8,1);
    combo_styled=UINT32_MAX;
    combo_owner=0;
}

static uint32_t destroy_combo(Addr self) {
    if (self==combo_owner) release_combo();
    return original_combo_destroy(self);
}

static __attribute__((minsize)) uint32_t update_combo(Addr self) {
    if (combo_owner != self && !(ui_features() & COMBO_TABS)) return original_combo_update(self);
    /* The existing controller enters mode 1 during crafting; retain its tab. */
    if (LD32(LD32(self+4)+0x30)!=0 && combo_owner!=self) {
        return original_combo_update(self);
    }
    Addr list=LD32(self+0x10);
    if (!guest_object(list) || !guest_object(LD32(list+0x24))) {
        if (combo_owner==self) release_combo();
        return original_combo_update(self);
    }
    combo_seen=reward_epoch;
    if (combo_owner!=self) { release_combo(); combo_owner=self; FN(0x85ea84,void (*)(void))(); }
    if (LD8(self+0x80)!=0) {
        for (unsigned i=0;i<4;++i) if (combo_tabs[i]) FN(0x76dfac,void (*)(Addr))(combo_tabs[i]);
        return original_combo_update(self);
    }
    draw_combo_tabs();
    bool previous=forge_input_isPressed(6), next=forge_input_isPressed(7);
    if (previous || next) {
        combo_category=(combo_category+(previous ? 3 : 1))%4;
        refresh_combo(); draw_combo_tabs(); return 0;
    }
    uint32_t result=original_combo_update(self);
    if (combo_category && LD8(self+0x80)==0 && !LD16(self+0x28))
        FN(0x76dfac,void (*)(Addr))(LD32(self+0xc));
    return result;
}

void native_box_update(void) {
    native_forge_tick();
    native_quest_update();
    if (combo_owner && reward_epoch-combo_seen>2) release_combo();
    if(reward_epoch-swap_seen>2) { swap_owner=swap_menu=0; sending_swap=false; }
    if (reward_epoch-cargo_seen>2) { cargo_owner=cargo_menu=0; sending_cargo=false; }
    if (++reward_epoch - reward_seen > 2) { reward_owner = reward_menu = 0; sending_rewards = false; }
    if (!owner || active_box() == owner) return;
    reset_selection();
    close_panel();
    owner = 0;
    mask = 0;
    filtered_view = false;
}

void native_box_filter_reloaded(void) {
    if (panel && active_box() == owner && bank(panel, 0) == panel_root)
        position_panel();
    if (!mask || !owner || active_box() != owner || !box_idle(owner)) return;
    rebuild_matches(owner);
    seek(owner, slot(owner), false);
    refresh_grid(owner);
}

void native_box_init(void) {
    if ((Addr)(uintptr_t)forge_mem_getMainTextAddr() != MAIN) return;
    Addr prompt_detour = LD32(PROMPTS + 4);
    bool known_prompt = LD32(PROMPTS) == 0xe92d4ff0 ||
        (LD32(PROMPTS) == 0xe51ff004 && !(prompt_detour & 3) &&
         ((prompt_detour >= 0x03200000 && prompt_detour < 0x0b000000) ||
          (prompt_detour >= 0xf0100000 && prompt_detour < 0xf8100000)));
    bool known_smith = LD32(SMITH_UPDATE) == 0xe92d41f0 || LD32(SMITH_UPDATE) == 0xe51ff004;
    bool known_rewards = LD32(0x588ee8) == 0xe92d4ff0 || LD32(0x588ee8) == 0xe51ff004;
    if (LD32(0x3b607c)!=0xe92d41f0 || LD32(0x9a3480)!=0xe92d4ff0 || !known_prompt || !known_smith || !known_rewards || LD32(SELL_UPDATE) != 0xe92d41f0 ||
        LD32(0x343390) != 0xe92d4ff0 || LD32(0x3437e0) != 0xe92d41f0 ||
        LD32(BOX_UPDATE) != 0xe92d4ff0 || LD32(GRID_MOVE) != 0xe3a02000 ||
        LD32(RECORD) != 0xe3a0c064 ||
        LD32(0x343894) != 0xe92d4bf0 || LD32(0x344590) != 0xe92d4070 ||
        LD32(0x7b91e0) != 0xe92d4ff0 || LD32(0x757e00) != 0xe1d001b8 ||
        LD32(0x757e08) != 0xe1d001ba || LD32(0x7c5500) != 0xe92d4830 ||
        LD32(0x76e808) != 0xe5900024 || LD32(0x85cb3c) != 0xe5900034 ||
        LD32(0x74533c) != 0xe5903298 || LD32(0x7453fc) != 0xe5902298 ||
        LD32(0x85cba0) != 0xe92d4010 || LD32(0x85cbc4) != 0xe92d4010 ||
        LD32(0x76de60) != 0xe92d4070 || LD32(0x76dfac) != 0xe92d4070) {
        forge_log_trace("[equipment-box] native hooks skipped for this game build or mod combination");
        return;
    }
    if (LD32(0x38d018) == 0xe92d47f0 && LD32(0x38cb50) == 0xe92d4ff0 && LD32(0x38c4f0) == 0xe92d4830) {
        (void)forge_hook_create((void *)0x38d018, (void *)update_combo, (void **)&original_combo_update);
        (void)forge_hook_create((void *)0x38cb50, (void *)fill_combo, (void **)&original_combo_fill);
        (void)forge_hook_create((void *)0x38c4f0, (void *)destroy_combo, (void **)&original_combo_destroy);
    }
    native_forge_init();
    native_items_init();
    native_quest_init();
    forge_log_trace("[ui-native] Combo List tabs %s", original_combo_update && original_combo_fill && original_combo_destroy ? "ready" : "inactive");
    (void)forge_hook_create((void *)0x3b607c,(void *)update_swap,(void **)&original_swap);
    (void)forge_hook_create((void *)0x9a3480,(void *)update_cargo,(void **)&original_cargo);
    (void)forge_hook_create((void *)0x588ee8, (void *)update_rewards, (void **)&original_rewards);
    (void)forge_hook_create((void *)0x343390, (void *)sell_batch, (void **)&original_sale);
    (void)forge_hook_create((void *)0x3437e0, (void *)sale_price, (void **)&original_price);
    (void)forge_hook_create((void *)SELL_UPDATE, (void *)update_sell, (void **)&original_sell_update);
    (void)forge_hook_create((void *)SMITH_UPDATE, (void *)update_smith, (void **)&original_smith_update);
    (void)forge_hook_create((void *)0x860314, (void *)update_fusion, (void **)&original_fusion_update);
    (void)forge_hook_create((void *)BOX_UPDATE, (void *)update_box, (void **)&original_box_update);
    (void)forge_hook_create((void *)GRID_MOVE, (void *)grid_move, (void **)&original_grid_move);
    (void)forge_hook_create((void *)RECORD, (void *)grid_record, (void **)&original_record);
    (void)forge_hook_create((void *)PROMPTS, (void *)refresh_prompts, (void **)&original_prompts);
    (void)forge_hook_create((void *)0x7b91e0, (void *)draw_grid, (void **)&original_grid_draw);
    (void)forge_hook_create((void *)0x344590, (void *)equipped_marker, (void **)&original_equipped);
    (void)forge_hook_create((void *)0x343894, (void *)linear_record, (void **)&original_linear_record);
    (void)forge_hook_create((void *)0x757e08, (void *)display_pages, (void **)&original_page_count);
    (void)forge_hook_create((void *)0x757e00, (void *)display_page, (void **)&original_page);
    ready = original_fusion_update && original_swap && original_cargo && original_rewards && original_sale && original_price && original_sell_update && original_smith_update && original_box_update && original_grid_move && original_record && original_prompts &&
        original_grid_draw && original_equipped && original_linear_record && original_page_count && original_page;
    forge_log_trace("[equipment-box] native filters %s", ready ? "ready" : "inactive (hook unavailable)");
}

void native_box_unload(void) {
    native_forge_unload();
    native_items_unload();
    native_quest_unload();
    release_combo();
    if(reward_epoch-swap_seen<=2 && guest_object(swap_menu) && LD32(swap_menu)==0x1975b7c &&
       LD32(swap_menu+0x4c)==7 && guest_object(LD32(swap_menu+0x24)))
        FN(0x76e808,SetText)(swap_menu,7,1,"Send to the Item Box");
    swap_owner=swap_menu=0; sending_swap=false;
    Addr facility=LD32(FACILITY);
    if(reward_epoch-cargo_seen<=2 && guest_object(facility) && LD32(facility+0x15c)==cargo_owner &&
       guest_object(cargo_menu) && LD32(cargo_menu)==0x1977610)
        FN(0x76e808, SetText)(cargo_menu,6,1,"Send to Item Box");
    cargo_owner=cargo_menu=0; sending_cargo=false;
    if (reward_epoch - reward_seen <= 2 && guest_object(reward_menu) &&
        LD32(reward_menu) == 0x1975b7c && LD32(reward_menu + 0x4c) == 1)
        FN(0x76e808, SetText)(reward_menu, 7, 1, "Send to the Item Box");
    reward_owner = reward_menu = 0; sending_rewards = false;
    bool cancel_batch = selling && batch_pending && owner && active_box() == owner && LD8(owner + 5) == 9;
    reset_selection();
    if (cancel_batch) {
        ST8(owner + 5, 0); ST8(owner + 0x39, 0);
        FN(0x74ecc0, WordCall)(box_cursor(owner), 0);
        FN(0x74ecc0, WordCall)(owner + 0x80, 0);
        sync_selection();
        FN(0x85e794, void (*)(unsigned, unsigned))(0x53, 1);
    }
    close_panel();
    filtered_view = false;
    if (owner && active_box() == owner) refresh_grid(owner);
    owner = fusion_owner = 0; fusion = fusion_resync = false;
    /* Refresh after dropping ownership restores the ordinary prompt positions. */
    FN(0x85ea84, void (*)(void))();
}
