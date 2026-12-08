# Simulant inventory fix

Branch `simulant-inventory-fix` (from `dev`). Fixes the host crash seen five times in the
2026-12-07/08 friends session (friends release 0.9.1-mods.3).

## The crash

All five crashes were on the host, all the same: an access violation at
`Perfect Dark.exe+0x22F2B1` writing guest address `0x00000006`, guest lr `0x820CB1F0`, in the
simulant tick (props tick > bot_tick > ... > botinv_give_prop).

`botinv_give_prop` (`sub_820CB188`, N64 `botinv.c`) gives a simulant the weapon it walked over:

```c
result = botinv_give_single_weapon(chr, weaponnum);        // sub_820CB078
if (result) {
    struct invitem *item = botinv_get_item(chr, weaponnum); // sub_820CAF28
    item->type_weap.pickuppad = obj->pad;                   // 0x820CB1F4: sth r11,6(r3)
}
```

`botinv_give_single_weapon` returns true even when `botinv_get_free_slot` finds no free
slot (it adds nothing then), so `botinv_get_item` returns NULL and the store writes to
NULL + 6. A simulant has 10 slots (`botinv_init(chr, 10)`, `sub_820CC868` called at
`0x820CA5B4`). The original game has at most 6 weapon slots per match, so the inventory
never fills; with our 16 slots and the respawn shuffle, a simulant that lives long enough
holds 10 different weapons and its 11th pickup crashes the host.

## The fix (the NULL guard only; the inventory stays at 10 slots, the user's choice)

A midasm hook before `0x820CB1F0` (`lhz r11,6(r31)`), with r3 = the item: when it is NULL
it jumps to `0x820CB1F8` (`mr r3,r28`, the function's own `return result`), so the store
is skipped and no register is changed. The simulant just doesn't keep that weapon, the
same as a full inventory already does for ammo crates. Host only by nature (only the host
runs the simulants' brains). A `[sims] inventory full` log line notes each time.

## Test (scripted, read from the logs)

TEMP_INVFULL debug code (removed into `tools/debug-bank/` in the cleanup):
- `pd_temp_bot_maxitems` (0 = the game's 10): a hook at `0x820CA5B4` (before
  `bl botinv_init`, r4 = the size) gives each simulant that many slots. With 1, a
  simulant's 2nd different weapon fills the inventory at once.
- `pd_temp_inv_guard_off`: turns the guard off, to show the crash comes back.

Scenario `invfull` (2 copies + 4 simulants, the host's saved weapon setup): the match
runs for a few minutes with no one playing, logging the simulants (`bots`) every 20 s.
- Run A, `-ExtraArgs pd_temp_bot_maxitems=1,pd_temp_inv_guard_off`: the host crashes with
  the same `[crash]` lines as the session (the diagnosis is right).
- Run B, `-ExtraArgs pd_temp_bot_maxitems=1`: `[sims] inventory full` lines, no crash,
  the scenario's `[test] done` at the end.

The user's hands-on check: a normal match with simulants, long enough for them to collect
many weapons (`invfull-handson`: 2 copies + 4 simulants, play by hand).

## Steps

1. Guard + TEMP_INVFULL + the `invfull` scenarios; runs A and B; commit. DONE (8a93ef9):
   run A crashed the host as in the session, run B ran 4 minutes with 34 guarded pickups.
2. The user's hands-on test. DONE: a 33-minute match with 4 simulants, no crash.
3. Cleanup: TEMP_INVFULL and the `invfull` scenario into the debug bank
   (`tools/debug-bank/simulant-inventory-fix.cpp`); PR to `dev`.
