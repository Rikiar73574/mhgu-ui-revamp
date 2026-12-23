#include "filter.h"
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
extern void native_box_init(void);
extern void native_box_update(void);
extern void native_box_filter_reloaded(void);
extern void native_box_unload(void);

int forge_onUnload(void) { town_status_unload(); native_box_unload(); return 0; }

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
