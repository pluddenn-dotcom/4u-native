# Radial menu — development foundation

Isolated development branch, not yet a release feature. No new guest-code hooks or
texture pack required. Optional and disabled by default.

- Four eight-slot wheels. Assign by item ID, not inventory position.
- Physical L1 opens the HUD; right stick selects clockwise starting at north.
- Up/down cycles wheels; L1 release requests selection through the existing
  game-thread item-bar mechanism. No automatic item activation yet.
- A request expires after 30 game frames, is revalidated against local inventory
  and the game's own item-bar traversal, and is dropped in menus/invalid states.
- Original D-pad controls remain outside the wheel.
- Debug numbers are not final icons or labels. The shared vector theme is
  a starting point for the radial menu and future town menus.
- Config: [ModernTweaks] RadialMenu=on; [RadialMenu] Wheel1Slot1 through
  Wheel4Slot8 (numeric ID, -1 automatic, 0 empty), Size=22, X=76, Y=66.
- Source evidence: EUR 1.1.0 B15550..B15674 reads 46 records from
  hunter+0xe30, ID +0x236, signed count +0x238, stride 4. The existing
  mapped FN_ITEM_NEXT is used for selectable items; arbitrary pouch entries
  may not be selectable. Never write IDs or counts.

## Before integration

- Resolve original item names and sprites from game data, including localization.
- Implement and validate normal item-use command, with optional activation style.
- In-game shortcut assignment editor, HUD placement and scale editor.
- Review edge cases (focus loss, controller remaps, menus, use while moving,
  D-pad linger/selection state, no item or depleted items).
- Build and verify on the integration target before release.
- Town interface follows: shared assets and hide transitional bottom frames.
