# UI Revamp

**[Download the latest release (UI-Revamp.zip)](https://github.com/Rikiar73574/mhgu-ui-revamp/releases/latest/download/UI-Revamp.zip)**

A native interface mod for MHGURecomp. Compare weapon branches, plan armor sets and check monster weaknesses before leaving town.

![Weapon tree with a live preview, upgrade materials and aligned weapon stats](screenshots/tree.png)

## Install

Already installed? Close the game and run [MHGU Mod Updater](https://github.com/Rikiar73574/mhgu-mod-updater/releases/latest) v0.1.8 or newer. It migrates the old plugin and preserves your load order and settings.

For a new or manual installation, follow these steps.

1. Close MHGURecomp. Use MHGU 1.4 data and a compatible build with Forge installed.
2. Move any previous `UI-Native-Rework` folder outside `mods` first. Extract **UI-Revamp.zip** into `mods`. Check that you have one copy at `mods/ui-revamp/romfs/nativeNX/plugins/ui_revamp.nro`.
3. Enable **UI Revamp** and restart the game. Press **Insert → Plugin UI → UI Revamp** to configure the 19 individual settings.

**Weapon tree** and **Armor sets** start off. The remaining features start on. Earlier smithy preferences carry over. Changes save automatically per player. Reopen the affected screen to apply them.

To see the tree, enable **Weapon tree**, then open **Smithy → Forge Weapons** and select a weapon class.

## Feature gallery

Open any screenshot at its original 2560 × 1440 resolution. Controls below use Nintendo button names. Follow the on-screen prompts for keyboard mappings.

### Weapon trees

Hold Up or Down to scroll one row at a time. X folds or expands the selected branch. Y switches between unlocked weapons and the complete tree. Press R3 to filter by raw damage, element, status or rarity and sort by attack, elemental damage or affinity. Press R3 again inside the filter menu to reset. Missing materials leave an unlocked weapon visible with a grey icon. A hammer marks a direct recipe. The box and E badges identify owned and equipped weapons.

| Preview | Preview |
| --- | --- |
| **Complete tree**<br>![Complete tree](screenshots/all.png) | **Owned weapon and upgrade branch**<br>![Owned weapon and upgrade branch](screenshots/gale-stinger.png) |
| **Weapon details under the preview**<br>![Weapon details under the preview](screenshots/stats.png) | **Weapon description**<br>![Weapon description](screenshots/description.png) |

### Forging and upgrades

Use L and R to cycle through materials and weapon details. Confirm an available step to forge from scratch or upgrade a compatible weapon you own. Point-based recipes open the game's material picker.

| Preview | Preview |
| --- | --- |
| **Direct forging**<br>![Direct forging](screenshots/forge.png) | **Upgrade an owned weapon**<br>![Upgrade an owned weapon](screenshots/upgrade.png) |
| **Choose materials by point value**<br>![Choose materials by point value](screenshots/picker.png) | **Filter the Upgrade Equipment grid**<br>![Filter the Upgrade Equipment grid](screenshots/upgrade-filter.png) |

### Armor sets

Browse LR, HR and GR sets. Compare defense, resistances and decoration slots against your current equipment. The total recipe skips owned pieces. Open a set to preview one piece on your current outfit. Grey icons indicate missing materials and blank positions indicate absent pieces.

| Preview | Preview |
| --- | --- |
| **Full set and material totals**<br>![Full set and material totals](screenshots/sets.png) | **Maximum defense comparison**<br>![Maximum defense comparison](screenshots/max-defense.png) |
| **Skill points**<br>![Skill points](screenshots/points.png) | **Active skills**<br>![Active skills](screenshots/active.png) |
| **Partial sets and crafting availability**<br>![Partial sets and crafting availability](screenshots/badges.png) | **Hunter type and sorting**<br>![Hunter type and sorting](screenshots/armor-sort.png) |
| **Owned pieces excluded from totals**<br>![Owned pieces excluded from totals](screenshots/owned.png) | **Ownership badge inside a set**<br>![Ownership badge inside a set](screenshots/owned-piece.png) |
| **Single chest piece preview**<br>![Single chest piece preview](screenshots/piece.png) | **Armor-only grid with the optional Armor Fusion mod**<br>![Armor-only grid with the optional Armor Fusion mod](screenshots/fusion.png) |

### Equipment and sales

Open Manage Equipment → Select Equip. Press R3 or F5 to filter and sort. At the armory, use Y to mark multiple pieces and review the total before selling. The armor-only fusion grid requires the separate Armor Fusion mod.

| Preview | Preview |
| --- | --- |
| **Weapons and slot filter**<br>![Weapons and slot filter](screenshots/weapons.png) | **Armor and resistance filter**<br>![Armor and resistance filter](screenshots/armor.png) |
| **Talisman sorting**<br>![Talisman sorting](screenshots/talisman.png) | **Multiple selection and total price**<br>![Multiple selection and total price](screenshots/batch-sale.png) |
| **Sale confirmation**<br>![Sale confirmation](screenshots/confirm.png) |  |

### Items and combinations

In Take Items, use ZL and ZR to switch between All, Recovery, Hunting Tools, Ammo and Materials. R3 opens sorting options. Current Sets compares the requested amount with Item Box stock. The Combo List has its own L and R category tabs.

| Preview | Preview |
| --- | --- |
| **Recovery**<br>![Recovery](screenshots/recovery.png) | **Hunting tools**<br>![Hunting tools](screenshots/hunting.png) |
| **Ammo**<br>![Ammo](screenshots/ammo.png) | **Materials**<br>![Materials](screenshots/materials.png) |
| **Alphabetical sorting**<br>![Alphabetical sorting](screenshots/sort.png) | **Requested quantities and stock**<br>![Requested quantities and stock](screenshots/itemsets.png) |
| **Combo List categories**<br>![Combo List categories](screenshots/combo.png) |  |

### Quest planning

Read the elemental icons from left to right for the primary and secondary weaknesses where available. These are general ratings and can vary by body part or state. The summary page lists potential unlocks. Additional requirements may apply.

| Preview | Preview |
| --- | --- |
| **Monster weaknesses**<br>![Monster weaknesses](screenshots/weaknesses.png) | **Quest and Hunter Art unlock hints**<br>![Quest and Hunter Art unlock hints](screenshots/unlocks.png) |

### Rewards and reminders

Choose Send all to move stacks into the Item Box. Cancel interrupts the transfer and blocked items remain available. Town alerts appear when melding, trading or expedition rewards need attention.

| Preview | Preview |
| --- | --- |
| **Quest rewards**<br>![Quest rewards](screenshots/rewards.png) | **Trader inbox**<br>![Trader inbox](screenshots/inbox.png) |
| **Meownster Hunters rewards**<br>![Meownster Hunters rewards](screenshots/swap.png) | **Village and hub reminders**<br>![Village and hub reminders](screenshots/alerts.png) |

## Build

Run `make -j4 package` with GNU Make, Clang with ARM support, LLD and Python 3. The plugin is written to `build/ui_revamp.nro` and the installable archive to `dist/UI-Revamp.zip`. Generated data tables are included.

## Credits

[Project license](LICENSE) · [MHGenDatabase](LICENSE.MHGenDatabase) · [forge-rs](link/LICENSE.forge-rs)

Screenshots were captured in MHGURecomp with a private copy of a save. Test conditions were used to show simultaneous reminders and expedition rewards. The fusion screenshot uses the separate [Armor Fusion mod](https://github.com/Rikiar73574/mhgu-armor-fusion). Game artwork belongs to its respective owners.
