# Radial menu — native development build

Optional PC feature; no guest-code patch or distributed game assets. Four wheels
with eight shortcuts each; L1 opens, right stick points, up/down switches wheel,
release L1 while pointing confirms. D-pad behavior outside the wheel remains.
Default on-use behavior can be switched to select-only in Radial menu setup.
Assignments and HUD size/position are persisted in the app INI, not save data.
The controller-accessible settings editor assigns items from the current pouch.

Original names are read from the player's localized itemName LMD, and sprites
from cmn_icon_GSM_NOMIP, reusing the weapon tree's RomFS decoder. Read-only
metadata: item record +4 shape, +5 colour, 24px cells at y=208, ten per row;
the palette is the game's initialized ABGR table. Unsupported metadata falls
back to item IDs rather than inventing artwork. No textures are bundled.

Pouch evidence: EUR 1.1.0 B15550..B15674, hunter+0xe30, ID +0x236, signed
count +0x238, stride 4, 46 records. Item-use requests are dispatched after
the existing hunter input-copy hook, with local-player, menu, quest, freshness,
pouch, game action-list, item and timer gates. Uses the game's touch-shortcut
command and does not write item quantities. Select-only uses FN_ITEM_NEXT.
The native input-copy timing still needs validation. Direct use with a drawn
weapon other than Sword and Shield is refused, not queued. Automatic sheathing,
R3 activation, original typography and original panel textures are future work.

Technical references:
- Existing 4UNative weapon_names.cpp, weapon_tree_panel.cpp, hooks.cpp.
- popzol/4u-heavenfall-mod-beta (GPL-3.0), core/equipment/tables/item_data.py,
  core/equipment/new_gear/new_items.py, core/interface/radial_menu/radial_wheel.c,
  core/game/executable/blocks.py. Used its documented game facts (icon shape
  and colour offsets, tint table, touch-item command and eligibility gates).
  The native implementation and UI are separate. EUR text addresses translated
  by 4UNative's eur_v110 map (+0x50 in the relevant range).
- Development branch only; no runtime validation yet. Compile CI first, then
  batch-test with original controls, current Modern Controls IPS and HD packs.
