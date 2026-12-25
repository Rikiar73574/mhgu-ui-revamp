BUILD := build
PYTHON ?= python3
ARM_FLAGS := --target=armv7a-none-eabi -marm -march=armv7-a -std=c11 -O2 \
             -ffreestanding -fno-builtin -fno-stack-protector -fno-unwind-tables \
             -fno-asynchronous-unwind-tables -Wall -Wextra -Werror

.PHONY: all package
all: $(BUILD)/ui_revamp.nro

$(BUILD):
	mkdir -p $@

$(BUILD)/filter.o: src/filter.c src/filter.h | $(BUILD)
	clang $(ARM_FLAGS) -fPIC -c $< -o $@

$(BUILD)/filter.elf: $(BUILD)/filter.o link/filter.ld
	ld.lld --no-undefined -T link/filter.ld -o $@ $<

$(BUILD)/filter.bin: $(BUILD)/filter.elf
	llvm-objcopy -O binary --only-section=.payload $< $@

$(addprefix $(BUILD)/,dev_reload.o native_box.o native_forge.o native_items.o native_quest.o town_status.o): src/features.h
$(BUILD)/dev_reload.o: src/town_status.h src/native_forge.h

$(BUILD)/native_box.o: src/native_box.c src/filter.h src/gear.h src/native_forge.h src/native_items.h src/native_quest.h | $(BUILD)
	clang $(ARM_FLAGS) -Os -fPIC -c $< -o $@

$(BUILD)/town_status.o: src/town_status.c src/town_status.h | $(BUILD)
	clang $(ARM_FLAGS) -Oz -fPIC -c $< -o $@

$(BUILD)/%.o: src/%.c src/filter.h | $(BUILD)
	clang $(ARM_FLAGS) -fPIC -c $< -o $@

$(BUILD)/start.o: link/start.S | $(BUILD)
	clang --target=armv7a-none-eabi -marm -c $< -o $@

$(BUILD)/banks.o: link/banks.S | $(BUILD)
	clang --target=armv7a-none-eabi -marm -c $< -o $@

$(BUILD)/ui_revamp.elf: $(addprefix $(BUILD)/,start.o dev_reload.o native_box.o native_forge.o native_items.o native_quest.o town_status.o gear.o filter.o banks.o) link/plugin.ld link/exports.map
	ld.lld -shared -T link/plugin.ld --version-script=link/exports.map --hash-style=sysv -o $@ $(filter %.o,$^)

$(BUILD)/ui_revamp.nro: $(BUILD)/ui_revamp.elf tools/elf_to_nro.py
	$(PYTHON) tools/elf_to_nro.py $< $@

$(BUILD)/native_forge.o: src/forge_data.inc src/native_forge.h src/forge_summary.inc src/forge_set_badges.inc src/weapon_tree.inc src/weapon_tree_data.inc

$(BUILD)/native_quest.o: src/quest_unlocks.inc src/quest_weakness.inc src/native_quest.h src/native_forge.h

$(BUILD)/native_items.o: src/item_sets.inc src/item_tabs.inc src/item_categories.inc

MOD := $(BUILD)/UI-Native-Rework
package: all
	mkdir -p $(MOD)/romfs/nativeNX/plugins dist
	cp manifest.json LICENSE LICENSE.MHGenDatabase $(MOD)/
	cp link/LICENSE.forge-rs $(MOD)/
	cp $(BUILD)/ui_revamp.nro $(MOD)/romfs/nativeNX/plugins/ui_native_rework.nro
	$(PYTHON) -m zipfile -c dist/UI-Revamp.zip $(MOD)
	$(PYTHON) tools/package_updater.py
