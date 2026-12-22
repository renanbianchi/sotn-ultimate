// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: inventory capacity, the Saturn's new items, equipment ids.
// Part of game_mod.h (included in place there, which include/game.h includes at
// file scope): not included on its own Inventory capacity. NUM_HAND_ITEMS /
// NUM_BODY_ITEMS stay the retail counts because stage data encodes body items
// as NUM_HAND_ITEMS + id (pickups, drops, shops); the arrays below can hold
// more. Saturn port: the Saturn's 7 new hand items and 3 new body items (the
// Saturn's 2 plus Glaring Cloth, which there replaces Crystal cloak). The
// arrays grow in place like on the Saturn; to keep PlayerStatus at 0x334
// bytes (D_80097C98 follows it), the US-unused stats of the two JP-only
// familiars are dropped. Every field from saveName on moves by 0x14:
// mods/sotn-ultimate/tools/patch_status_asm.py fixes the asm-only users.
#define HAND_ITEMS_CAP 176
#define BODY_ITEMS_CAP 93
#define FAMILIARS_STORED FAM_STATS_YOUSEI
// New body items, appended after the retail ones so retail IDs never move.
// Every body slot up to BODY_ITEMS_CAP has a g_AccessoryDefs record.
#define ITEM_GLARING_CLOTH (NUM_BODY_ITEMS + 0)
#define ITEM_RAINBOW_MANTLE (NUM_BODY_ITEMS + 1)
#define ITEM_SONG_LYRICS_CARD (NUM_BODY_ITEMS + 2)
// New hand items take ids 169..175, like on the Saturn, which inserted them
// in front of the 48 nameless special-attack records (retail 169..216). Those
// move up by MOD_SPECIAL_SHIFT (see MOD_SPECIAL) and the Saturn's 4 new
// special records follow at 224..227: g_EquipDefs has MOD_NUM_EQUIP_DEFS
// records (mods/sotn-ultimate/tools/gen_saturn_items.py writes
// equipment_mod.h).
#define ITEM_SMELLY_RICE (NUM_HAND_ITEMS + 0)
#define ITEM_DELICIOUS_MEAL (NUM_HAND_ITEMS + 1)
#define ITEM_SIGNED_PENCIL_BOARD (NUM_HAND_ITEMS + 2)
#define ITEM_ALUCARD_SPEAR (NUM_HAND_ITEMS + 3)
#define ITEM_WOODLAND_SHIELD (NUM_HAND_ITEMS + 4)
#define ITEM_ASTRAL_DAGGER (NUM_HAND_ITEMS + 5)
#define ITEM_DOUBLE_BLADE_AXE (NUM_HAND_ITEMS + 6)
#define MOD_SPECIAL_SHIFT (HAND_ITEMS_CAP - NUM_HAND_ITEMS)
#define MOD_SPECIAL(retailId) ((retailId) + MOD_SPECIAL_SHIFT)
#define MOD_NUM_EQUIP_DEFS 228
// Pickups and drops use combined ids: hand id, or NUM_HAND_ITEMS + body id.
// New hand items can't use 169.. there (those are body items), so they get
// combined ids from MOD_DROP_HAND_BASE on (ITEMDROP = 0x80 + combined).
#define MOD_DROP_HAND_BASE (NUM_HAND_ITEMS + BODY_ITEMS_CAP)
// The Saturn's new weapons (weaponId 60-63) are in BIN/WEAPON2.BIN
// (src/dra/cd.c, mods/sotn-ultimate/tools/build_saturn_weapons.sh)
#define MOD_FIRST_WEAPON2 60
// Meal ticket pickups carry an equip id in 7 bits; the new foods use these
// codes instead (src/weapon/w_021.c), equip ids 126/127 are never food
#define MOD_MEAL_TICKET_NEW 126
