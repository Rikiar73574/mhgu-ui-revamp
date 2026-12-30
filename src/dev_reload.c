#include "filter.h"
#include "native_forge.h"
#include "town_status.h"

enum { BANK_BYTES = 256, ABI_VERSION = 1, MAGIC = 0x46425145 }; // EQBF
typedef bool (*Filter)(uint32_t, uint32_t);
extern const uint8_t dev_banks[2][BANK_BYTES] __attribute__((visibility("hidden")));
extern void forge_log_trace(const char *format, ...);
extern bool forge_fs_mountSaveData(void);
extern void forge_fs_unmountSaveData(void);
extern unsigned open_file(unsigned *, const char *, int)
    __asm__("_ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci");
extern unsigned file_size(int64_t *, unsigned)
    __asm__("_ZN2nn2fs11GetFileSizeEPxNS0_10FileHandleE");
extern unsigned read_file(unsigned, int64_t, void *, unsigned)
    __asm__("_ZN2nn2fs8ReadFileENS0_10FileHandleExPvj");
extern void close_file(unsigned)
    __asm__("_ZN2nn2fs9CloseFileENS0_10FileHandleE");
extern bool igTreeNode_Str(const char *);
extern void igTreePop(void);
extern bool igCheckbox(const char *, bool *);
extern void igTextUnformatted(const char *, const char *);
extern void *forge_singleton_getInstanceByName(const char *);
extern unsigned last_user(uint64_t *) __asm__("_ZN2nn7account17GetLastOpenedUserEPNS0_3UidE");
extern unsigned mount_user(const char *, const uint64_t *)
    __asm__("_ZN2nn2fs13MountSaveDataEPKcRKNS_7account3UidE");
extern void unmount_user(const char *) __asm__("_ZN2nn2fs7UnmountEPKc");
extern unsigned commit_user(const char *) __asm__("_ZN2nn2fs14CommitSaveDataEPKc");
extern unsigned create_file(const char *, int64_t) __asm__("_ZN2nn2fs10CreateFileEPKcx");
extern unsigned write_file(unsigned, int64_t, const void *, unsigned, const int *)
    __asm__("_ZN2nn2fs9WriteFileENS0_10FileHandleExPKvjRKNS0_11WriteOptionE");

/* The renderer only publishes choices. All file access runs on the update thread. */
enum { SETTINGS_READY = 1u<<24, SETTINGS_DIRTY = 1u<<25, SETTINGS_ERROR = 1u<<26 };
static _Atomic unsigned settings = DEFAULT_FEATURES;
static const char settings_path[] = "uirevamp:/ui_revamp.cfg";

unsigned ui_features(void) {
    return settings & ALL_FEATURES;
}

void forge_onImGuiRender(void) {
    if (!igTreeNode_Str("UI Revamp")) return;
    unsigned state = settings;
    static const struct { unsigned bit; const char *group, *label; } rows[] = {
        {WEAPON_TREE_UI, "Smithy and equipment", "Weapon tree"},
        {ARMOR_SET_UI, 0, "Armor sets"},
        {EQUIPMENT_FILTER, 0, "Equipment box filters and sorting"},
        {UPGRADE_FILTER, 0, "Upgrade filters and sorting"},
        {SALE_FILTER, 0, "Sell equipment filters and sorting"},
        {BATCH_SALE, 0, "Sell multiple pieces"},
        {FUSION_GRID, 0, "Armor Fusion grid"},
        {ITEM_TABS, "Items", "Item Box category tabs"},
        {ITEM_SORT, 0, "Item Box alphabetical sorting"},
        {ITEM_STOCK, 0, "Item set stock counts"},
        {COMBO_TABS, 0, "Combo List tabs"},
        {WEAKNESSES, "Quests", "Monster weaknesses"},
        {QUEST_UNLOCKS, 0, "Quest unlock hints"},
        {SEND_REWARDS, "Send all", "Quest rewards"},
        {SEND_CARGO, 0, "Trader inbox"},
        {SEND_SWAP, 0, "Meownster Hunters rewards"},
        {MELD_ALERT, "Town reminders", "Melding"},
        {TRADER_ALERT, 0, "Trader carts"},
        {HUNTERS_ALERT, 0, "Meownster Hunters"},
    };
    unsigned flags = state & ALL_FEATURES;
    igTextUnformatted("Reopen the affected screen to apply changes.", 0);
    for (unsigned i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        if (rows[i].group) igTextUnformatted(rows[i].group, 0);
        bool enabled = (flags & rows[i].bit) != 0;
        if (igCheckbox(rows[i].label, &enabled))
            flags ^= rows[i].bit;
    }
    if (flags != (state & ALL_FEATURES))
        settings = SETTINGS_READY | SETTINGS_DIRTY | flags;
    if (state & SETTINGS_ERROR)
        igTextUnformatted("Settings could not be saved. Changes apply for this session.", 0);
    igTreePop();
}

/* Use a separate mount so settings never commit the game's own save transaction. */
static bool settings_file(unsigned *flags, bool save) {
    unsigned file, code = open_file(&file, settings_path, save ? 6 : 1);
    if ((code & 0x3fffff) == 0x202) {
        if (!save) return true;
        if (create_file(settings_path, 0) || commit_user("uirevamp")) return false;
        code = open_file(&file, settings_path, 6);
    }
    if (code) return false;
    uint8_t bytes[] = {'U','I',2,*flags,*flags >> 8,*flags >> 16};
    if (save) {
        const int flush = 1;
        code = write_file(file, 0, bytes, sizeof bytes, &flush);
    } else {
        int64_t size;
        code = file_size(&size, file) || (size != 4 && size != sizeof bytes) ||
               read_file(file, 0, bytes, (unsigned)size) ||
               bytes[0] != 'U' || bytes[1] != 'I';
        if (!code && size == 4 && bytes[2] == 1 && bytes[3] <= 3)
            *flags = DEFAULT_FEATURES | bytes[3];
        else if (!code && size == sizeof bytes && bytes[2] == 2 && bytes[5] <= 7)
            *flags = bytes[3] | (bytes[4] << 8) | (bytes[5] << 16);
        else code = 1;
    }
    close_file(file);
    return !code && (!save || !commit_user("uirevamp"));
}

static void settings_update(void) {
    static unsigned retry;
    unsigned state = settings;
    if ((state & SETTINGS_READY) && !(state & SETTINGS_DIRTY)) return;
    if (retry) { --retry; return; }
    uint64_t uid[2] = {0};
    if (!forge_singleton_getInstanceByName("sSavedata") || last_user(uid) ||
        !(uid[0] | uid[1]) || mount_user("uirevamp", uid)) {
        retry = 59;
        return;
    }
    unsigned flags = state & ALL_FEATURES;
    bool ok = settings_file(&flags, state & SETTINGS_DIRTY);
    unmount_user("uirevamp");
    /* A click during IO belongs to the next update. */
    unsigned next = SETTINGS_READY | flags | (ok ? 0 : SETTINGS_ERROR);
    __c11_atomic_compare_exchange_strong(&settings, &state, next, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

extern void native_box_init(void);
extern void native_box_update(void);
extern void native_box_filter_reloaded(void);
extern void native_box_unload(void);

void forge_onUnloadCommit(void) {
    town_status_unload();
    native_box_unload();
}

int forge_onUnload(void) {
    forge_onUnloadCommit();
    return 0;
}

static Filter current = equipment_filter;
static uint32_t active_bank = 2;
static int panel_x = 560, panel_y = 56;
static int staged_x, staged_y;
int equipment_box_panel_x(void) { return panel_x; }
int equipment_box_panel_y(void) { return panel_y; }
static const char payload_path[] = "savedata:/equipment_box_filter.bin";

struct Header {
    uint32_t magic, abi, size, checksum;
};

bool equipment_box_matches(uint32_t enabled_types, uint32_t packed_type) {
    return current(enabled_types, packed_type);
}

void forge_onLoad(void *params) {
    uint16_t *version = params;
    version[0] = 1;
    version[1] = 5;
    version[2] = 0;
    const char name[] = "UI Revamp";
    char *label = (char *)params + 6;
    for (unsigned i = 0; i < sizeof name; ++i)
        label[i] = name[i];
}

void forge_onInit(void) {
    forge_log_trace("[equipment-box-dev] ready for Reload mods");
}

void forge_onUpdate(float dt) {
    (void)dt;
    static unsigned startup_frames;
    if (!startup_frames) town_status_init();
    /* Utility and Armor Fusion defer their smithy hooks. Install after those
     * startup hooks so our own hook remains removable during code reload. */
    if (startup_frames < 4 && ++startup_frames == 4) native_box_init();
    settings_update();
    native_box_update();
    town_status_tick();
}

static bool load_filter(unsigned file, unsigned bank) {
    struct Header header;
    int64_t bytes;
    if (file_size(&bytes, file) || bytes < (int64_t)sizeof header ||
        bytes > (int64_t)sizeof header + 8 + BANK_BYTES ||
        read_file(file, 0, &header, sizeof header) ||
        header.magic != MAGIC || (header.abi != ABI_VERSION && header.abi != 2) ||
        !header.size || header.size > BANK_BYTES || (header.size & 3))
        return false;

    unsigned offset = sizeof header;
    staged_x = 560; staged_y = 56;
    int32_t layout[2];
    if (header.abi == 2) {
        if (bytes < (int64_t)offset + sizeof layout ||
            read_file(file, offset, layout, sizeof layout) ||
            layout[0] < 400 || layout[0] > 570 || layout[1] < 20 || layout[1] > 100)
            return false;
        staged_x = layout[0]; staged_y = layout[1];
        offset += sizeof layout;
    }
    if (bytes != (int64_t)offset + header.size) return false;
    uint8_t *destination = (uint8_t *)(uintptr_t)dev_banks[bank];
    if (read_file(file, offset, destination, header.size))
        return false;

    uint32_t hash = 2166136261u;
    if (header.abi == 2)
        for (unsigned i = 0; i < sizeof layout; ++i)
            hash = (hash ^ ((uint8_t *)layout)[i]) * 16777619u;
    for (unsigned i = 0; i < header.size; ++i)
        hash = (hash ^ destination[i]) * 16777619u;
    return hash == header.checksum;
}

int forge_onReload(void) {
    if (!forge_fs_mountSaveData())
        return 1;
    unsigned bank = active_bank == 0 ? 1 : 0;
    unsigned file;
    bool loaded = false;
    if (!open_file(&file, payload_path, 1)) {
        loaded = load_filter(file, bank);
        close_file(file);
    }
    forge_fs_unmountSaveData();
    if (!loaded) {
        forge_log_trace("[equipment-box-dev] could not reload %s", payload_path);
        return 1;
    }
    current = (Filter)(uintptr_t)dev_banks[bank];
    active_bank = bank;
    panel_x = staged_x; panel_y = staged_y;
    native_box_filter_reloaded();
    return 0;
}
