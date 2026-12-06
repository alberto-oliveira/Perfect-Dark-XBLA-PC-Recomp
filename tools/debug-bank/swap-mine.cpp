// Debug code of the Swap Mine (branch swap-gun, src/pd_swap.h, src/main.cpp). Not built; kept
// only so the code can be recovered.
//
// Removed in: the cleanup commit that added this file
// ("Swap Mine: move the TEMP_SWAP debug code to the debug bank").
//
// What for (all lines start "[swap] TEMP" in the log):
// - the stage's doors (setup type 1) with their props' positions and rooms, 3 s into the
//   match (the door list was gathered where the MP setup is read): scripts threw mines at
//   them (stage 67: door 40DE7820 at (-368, -657, 524));
// - where the Swap Mine pickups lie, 3 s into the match (swap-pickup walked onto one);
// - this PC's player's mine count; a collectable Swap Mine sitting in a freed mine's object
//   slot (the phantom marker: a dropped Swap Mine reusing the slot); a mine owned by this
//   PC's player but not made by its throw (the local-throw guard);
// - the hand's clip/reserve/state whenever they change (the first-person model research:
//   right clip hand+544, left hand clip, reserve player+6096+4*type for 0x1F and 0x0C,
//   hand state hand+1540), and the detonator hand's mine moving to the right hand;
// - a simulant taking the Swap Mine in hand;
// - where each mine came to rest 1.5 s after the throw (up axis, room, what it is stuck in),
//   and for a mine that went away, where it was last and the nearest player (why a
//   simulant's mine vanished on clients);
// - a pickup taken (how many mines it gave);
// - the safeguard's search (the spot, how far it moved, how many candidates tried) and the
//   check when a mine sticks (where the room is).
// Test cvars:
// - pd_swap_test_selfkill: kill this PC's player once (player_die_by_shooter sub_820FD1F0,
//   itself as the shooter, forced): the swap credit tests;
// - pd_swap_test_botfreeze: every simulant's clock stopped (PdSlowBotClock), a still target;
// - pd_swap_test_badspot: teleports skip the landing check and land against the mine's
//   surface (the 2 s guard's test);
// - pd_swap_test_blocked: every landing check finds no room (BLOCKED / blow up on stick);
// - pd_swap_test_giveup: the give-up key counts as held (perfect_dark_app.h TickGiveUpKey).
// No hooks or toml entries were debug-only (the local-throw hook 0x8217EEB8 and the ammo
// name hook 0x8220C830 stay).
//
// The scenarios that used these (swap-r1, swap-r3, swap-skin from the tag-gun version;
// swap-mines, swap-tele, swap-bots, swap-watch, swap-pickup, swap-ammo, swap-drop, swap-air,
// swap-stuck, swap-low) are in tools/debug-bank/swap-mine-scenarios/.
//
// Below: the cleanup's diff of src/ ('-' lines were removed, '+' lines replaced them).

#if 0
diff --git a/src/main.cpp b/src/main.cpp
index 17671f3..9172bbe 100644
--- a/src/main.cpp
+++ b/src/main.cpp
@@ -874,19 +874,6 @@ void PdSetupCreateProps(PPCContext& ctx, uint8_t* base) {
     }
   }
 
-  // TEMP_SWAP: the stage's doors (setup type 1), logged with their props 3 s into the match
-  // (PdSwapFrame), for scripts that throw mines at doors.
-  pd::swap::g_temp_doors.clear();
-  {
-    uint32_t obj = weapons::LoadU32(base, weapons::kSetupList);
-    for (int guard = 0; obj && guard < 5000 && base[obj + 3] != weapons::kSetupTypeEnd; ++guard) {
-      if (base[obj + 3] == 1) pd::swap::g_temp_doors.push_back(obj);
-      const uint32_t words = object_words(obj);
-      if (words == 0) break;
-      obj += words * 4;
-    }
-  }
-
   const weapons::MatchConfig& match = weapons::g_match;
   REXLOG_INFO("[weapons] stage {} ({}): slots {}, respawn shuffle {} (seed {}), {} weapon pickups, {} ammo "
               "crates, selection {}",
@@ -3132,8 +3119,6 @@ void PdSlowBotsTick(PPCContext& ctx, uint8_t* base) {
 // and 0x821FB27C, r31 = the simulant's prop; after it 0x821FB0C8 / 0x821FB280): a
 // slowed or hasted simulant's whole tick (its AI, timers, movement and shots) runs on
 // a scaled clock, as the local player's move and gun ticks do (pd_slow.h ScaleClock).
-REXCVAR_DEFINE_BOOL(pd_swap_test_botfreeze, false, "PerfectDark",
-                    "TEMP_SWAP test: every simulant stands still (its clock stopped), a target for scripts");
 void PdSlowBotClock(uint8_t* base, uint32_t prop) {
   namespace slow = pd::slow;
   slow::g_bot_clock_scaled = -1;
@@ -3141,11 +3126,6 @@ void PdSlowBotClock(uint8_t* base, uint32_t prop) {
   const int n = pd::chr::BotNumber(base, chr);
   if (n < 0 || n >= 8 || pd::chr::IsDown(base, chr)) return;  // not while dead (the respawn)
   slow::BotState& b = slow::g_bots[n];
-  if (REXCVAR_GET(pd_swap_test_botfreeze)) {  // TEMP_SWAP: a simulant standing still
-    slow::ScaleClock(base, 0.0f, &b.clock);
-    slow::g_bot_clock_scaled = n;
-    return;
-  }
   if (b.chr != chr || (b.st.left60 <= 0.0f && b.haste60 <= 0.0f)) return;
   slow::ScaleClock(base, slow::ClockFactorOn(b.st, b.haste60, slow::g_rules.move), &b.clock);
   slow::g_bot_clock_scaled = n;
@@ -3419,23 +3399,6 @@ void PdSwapFrame(uint8_t* base) {
   }
   const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
   const float dt60 = pl::LoadF32(base, swap::kClockFreal);
-  if (frame == 180) {  // TEMP_SWAP: the doors
-    for (const uint32_t d : swap::g_temp_doors) {
-      const uint32_t prop = pl::LoadU32(base, d + swap::kObjProp);
-      if (!prop) continue;
-      const pl::Vec at = pl::LoadVec(base, prop + pl::kPropPos);
-      REXLOG_INFO("[swap] TEMP door {:08X} at {:.0f} {:.0f} {:.0f} room {}", d, at.x, at.y, at.z,
-                  pl::LoadS16(base, prop + swap::kPropRooms));
-    }
-  }
-  if (frame == 180) {  // TEMP_SWAP: where the Swap Mine pickups lie (scripts walk onto one)
-    for (const auto& p : pd::weapons::g_pickups) {
-      const uint32_t prop = pl::LoadU32(base, p.obj + swap::kObjProp);
-      if (!prop || base[p.obj + swap::kObjWeaponNum] != swap::kWeapon) continue;
-      const pl::Vec at = pl::LoadVec(base, prop + pl::kPropPos);
-      REXLOG_INFO("[swap] TEMP pickup at {:.0f} {:.0f} {:.0f}", at.x, at.y, at.z);
-    }
-  }
   // The left hand is the detonator, but the game loads a mine into it too (the remote mine's
   // doesn't; the check that keeps it out wasn't found). That mine is never thrown: with 1 mine
   // left the right hand stayed empty and only the detonator showed. Emptying the left hand
@@ -3450,93 +3413,21 @@ void PdSwapFrame(uint8_t* base) {
     if (in_left > 0 && pl::LoadU32(base, right_clip) == 0 && pl::LoadU32(base, reserve) == 0) {
       pl::StoreU32(base, right_clip, uint32_t(in_left));
       pl::StoreU32(base, left_clip, 0);
-      REXLOG_INFO("[swap] TEMP the detonator hand's mine moved to the right hand");  // TEMP_SWAP
-    }
-  }
-  {  // TEMP_SWAP: this PC's player's mine count, and a dropped Swap Mine in a freed mine's slot
-    static int last_count = -1;
-    const int count = swap::CountMines(base, 0);
-    if (count != last_count) {
-      last_count = count;
-      REXLOG_INFO("[swap] TEMP my mines: {}", count);
-    }
-    static uint32_t last_dropped = 0;
-    for (const swap::Mine& m : swap::g_mines) {
-      if (m.obj && m.obj != last_dropped && pl::LoadU32(base, m.obj + swap::kObjProp) == m.prop &&
-          base[m.obj + swap::kObjWeaponNum] == swap::kWeapon &&
-          (pl::LoadU32(base, m.obj + swap::kObjFlags) & swap::kObjFlagUncollectable) == 0) {
-        last_dropped = m.obj;
-        REXLOG_INFO("[swap] TEMP a collectable Swap Mine sits in mine {:08X}'s slot (owner {}): not a mine", m.obj,
-                    PdSwapName(base, m.owner));
-      }
-    }
-  }
-  {  // TEMP_SWAP: the hand's ammo whenever it changes (the first-person model research)
-    namespace cw = pd::custom;
-    const uint8_t weapon = base[me + swap::kPlayerWeapon];
-    const int32_t right = int32_t(pl::LoadU32(base, me + cw::kPlayerHands + 544));
-    const int32_t left = int32_t(pl::LoadU32(base, me + cw::kHandLeft + 544));
-    const int32_t own = int32_t(pl::LoadU32(base, me + 6096 + swap::kAmmoType * 4));
-    const int32_t remote = int32_t(pl::LoadU32(base, me + 6096 + 0x0C * 4));
-    const int32_t state = int32_t(pl::LoadU32(base, me + cw::kPlayerHands + 1540));
-    const int32_t left_state = int32_t(pl::LoadU32(base, me + cw::kHandLeft + 1540));
-    static std::string last;
-    char text[160];
-    std::snprintf(text, sizeof(text), "weapon %02X clip right %d left %d reserve 1F %d 0C %d hand state %d left %d", weapon,
-                  right, left, own, remote, state, left_state);
-    if (last != text && (weapon == swap::kWeapon || weapon == 34)) {
-      last = text;
-      REXLOG_INFO("[swap] TEMP ammo {}", text);
     }
   }
   for (int n = 0; n < 8; ++n) {
     if (swap::Holds(base, n)) swap::g_held_frame[n] = frame + 1;
-    if (swap::BotHolds(base, 8 + n)) {
-      // TEMP_SWAP: when a simulant takes the Swap Mine in hand
-      if (swap::g_bot_held_frame[n] + 1 < frame) REXLOG_INFO("[swap] TEMP {} holds the Swap Mine", PdSwapName(base, 8 + n));
-      swap::g_bot_held_frame[n] = frame + 1;
-    }
+    if (swap::BotHolds(base, 8 + n)) swap::g_bot_held_frame[n] = frame + 1;
   }
   // Mines that are gone (exploded, deleted by an explosion message, or lost with the player
   // they were stuck to) leave the list.
   for (size_t i = 0; i < swap::g_mines.size();) {
     swap::Mine& m = swap::g_mines[i];
     if (swap::MineLive(base, m)) {
-      // TEMP_SWAP: where each PC's copy came to rest (probe), 1.5 s after the throw.
-      if (frame < m.frame + 60) {  // TEMP_SWAP: where a new mine flies (for the gone log)
-        swap::g_temp_last[m.obj] = pl::LoadVec(base, m.prop + pl::kPropPos);
-      }
-      if (frame == m.frame + 90) {
-        const pl::Vec at = pl::LoadVec(base, m.prop + pl::kPropPos);
-        const pl::Vec up = pl::LoadVec(base, m.obj + swap::kObjRealRot + 12);
-        REXLOG_INFO("[swap] TEMP mine {:08X} (id {:08X}) of {} rests at ({:.0f}, {:.0f}, {:.0f}) up ({:.2f}, {:.2f}, {:.2f}) "
-                    "room {} in {}",
-                    m.obj, uint32_t(swap::MineSyncId(base, m)), PdSwapName(base, m.owner), at.x, at.y, at.z, up.x, up.y, up.z,
-                    pl::LoadS16(base, m.prop + swap::kPropRooms), pd::crossbow::DescribeParent(base, m.prop));
-      }
       ++i;
       continue;
     }
-    // TEMP_SWAP: why it counts as gone
-    if (swap::g_temp_last.count(m.obj)) {
-      const pl::Vec at = swap::g_temp_last[m.obj];
-      float nearest = 1e9f;
-      int who = -1;
-      for (int n = 0; n < 16; ++n) {
-        const uint32_t prop = PdSwapPropOf(base, n);
-        if (!prop) continue;
-        const pl::Vec p = pl::LoadVec(base, prop + pl::kPropPos);
-        const float d = std::sqrt((p.x - at.x) * (p.x - at.x) + (p.y - at.y) * (p.y - at.y) + (p.z - at.z) * (p.z - at.z));
-        if (d < nearest) nearest = d, who = n;
-      }
-      REXLOG_INFO("[swap] TEMP gone mine was at ({:.0f}, {:.0f}, {:.0f}) after {} frames; nearest {} at {:.0f}", at.x, at.y,
-                  at.z, frame - m.frame, who >= 0 ? PdSwapName(base, who) : "-", nearest);
-      swap::g_temp_last.erase(m.obj);
-    }
-    REXLOG_INFO("[swap] mine {:08X} of {} is gone (obj+20 {:08X} prop {:08X}, prop+4 {:08X}, weapon {}, id {:08X}, hidden {:08X})",
-                m.obj, PdSwapName(base, m.owner), pl::LoadU32(base, m.obj + swap::kObjProp), m.prop,
-                pl::LoadU32(base, m.prop + swap::kPropObj), base[m.obj + swap::kObjWeaponNum],
-                pl::LoadU32(base, m.prop + swap::kPropSyncId), pl::LoadU32(base, m.obj + swap::kObjHidden));
+    REXLOG_INFO("[swap] mine {:08X} of {} is gone", m.obj, PdSwapName(base, m.owner));
     swap::g_mines.erase(swap::g_mines.begin() + long(i));
   }
   // The swap credit's window runs down.
@@ -3599,10 +3490,7 @@ void PdSwapMineMade(uint8_t* base, uint32_t obj) {
   // (g_local_throw_frame = that frame + 1).
   const uint32_t local_throw = swap::g_local_throw_frame;
   swap::g_local_throw_frame = 0;
-  if (m.owner == 0 && (local_throw == 0 || m.frame >= local_throw)) {
-    REXLOG_INFO("[swap] TEMP mine {:08X} owned by this PC's player but not from its throw: ignored", obj);  // TEMP_SWAP
-    return;
-  }
+  if (m.owner == 0 && (local_throw == 0 || m.frame >= local_throw)) return;
   m.uses_left = swap::g_rules.mine_uses;
   m.thrown_y = pl::LoadVec(base, prop + pl::kPropPos).y;
   // A thrown weapon object can be picked up by walking over it (obj_test_for_pickup): test
@@ -3626,7 +3514,6 @@ void PdSwapMineMade(uint8_t* base, uint32_t obj) {
 uint32_t PdSwapPickupAmount(const uint8_t* base, uint32_t obj, uint32_t rounds) {
   namespace swap = pd::swap;
   if (!obj || base[obj + swap::kObjWeaponNum] != swap::kWeapon) return rounds;
-  REXLOG_INFO("[swap] TEMP pickup taken: {} mines", swap::g_rules.pickup_mines);  // TEMP_SWAP
   return uint32_t(swap::g_rules.pickup_mines);
 }
 
@@ -3891,9 +3778,7 @@ bool PdSwapSpaceClear(PPCContext& ctx, uint8_t* base, pd::player::Vec feet, floa
 bool PdSwapFindSpot(PPCContext& ctx, uint8_t* base, pd::player::Vec want, pd::player::Vec anchor, float reach,
                     pd::player::Vec* out) {
   namespace swap = pd::swap;
-  int tried = 0;
   const auto fits = [&](pd::player::Vec f) {
-    ++tried;
     return PdSwapSpaceClear(ctx, base, f, reach) &&
            PdSwapLineClear(ctx, base, anchor, {f.x, f.y + swap::kChestHeight, f.z}, kSwapCdWalls);
   };
@@ -3907,16 +3792,12 @@ bool PdSwapFindSpot(PPCContext& ctx, uint8_t* base, pd::player::Vec want, pd::pl
         const float a = float(k) * 0.78539816f;
         const pd::player::Vec f{want.x + std::cos(a) * r, want.y + dy, want.z + std::sin(a) * r};
         if (fits(f)) {
-          REXLOG_INFO("[swap] TEMP spot ({:.0f}, {:.0f}, {:.0f}) blocked: moved {:.0f} out, {:+.0f} up ({} tried)", want.x,
-                      want.y, want.z, r, dy, tried);  // TEMP_SWAP
           *out = f;
           return true;
         }
       }
     }
   }
-  REXLOG_INFO("[swap] TEMP spot ({:.0f}, {:.0f}, {:.0f}) blocked, no room near it ({} tried)", want.x, want.y, want.z,
-              tried);  // TEMP_SWAP
   return false;
 }
 
@@ -4034,12 +3915,6 @@ void PdSwapTrimMines(PPCContext& ctx, uint8_t* base, int owner) {
 //   - teleports: the charge, the landing spot, the partner, the marked hit, the move;
 //   - the explosions where the teleported players were;
 //   - this PC's player (or on the host a simulant) swapped by someone: disarm, blur, move.
-REXCVAR_DEFINE_BOOL(pd_swap_test_selfkill, false, "PerfectDark",
-                    "TEMP_SWAP test: kill this PC's player once (player_die_by_shooter, itself as the shooter)");
-REXCVAR_DEFINE_BOOL(pd_swap_test_badspot, false, "PerfectDark",
-                    "TEMP_SWAP test: teleports skip the landing check and land against the mine's surface (the guard's test)");
-REXCVAR_DEFINE_BOOL(pd_swap_test_blocked, false, "PerfectDark", "TEMP_SWAP test: every teleport finds no room (BLOCKED)");
-REXCVAR_DEFINE_BOOL(pd_swap_test_giveup, false, "PerfectDark", "TEMP_SWAP test: the give-up key is held");
 REXCVAR_DEFINE_STRING(pd_giveup_key, "K", "PerfectDark",
                       "Held for 1.5 s in a match, this key kills your own player (a way out of a spot you are "
                       "stuck in): one letter or digit; empty turns it off");
@@ -4076,15 +3951,6 @@ void PdSwapGiveUpTick(PPCContext& ctx, uint8_t* base, float dt60, bool alive) {
 void PdSwapPlayerTick(PPCContext& ctx, uint8_t* base) {
   namespace swap = pd::swap;
   namespace pl = pd::player;
-  if (REXCVAR_GET(pd_swap_test_selfkill)) {  // TEMP_SWAP: a death with no one else to blame (as a fall)
-    REXCVAR_SET(pd_swap_test_selfkill, false);
-    PPCContext call = ctx;
-    call.r1.u64 = ctx.r1.u32 - 0x600;
-    call.r3.u64 = GuestU32(base, pl::kGVars + 1196);  // g_Vars.currentplayernum: itself
-    call.r4.u64 = 1;                                  // force
-    REXLOG_INFO("[swap] TEMP self-kill (shooter {})", call.r3.u32);
-    sub_820FD1F0(call, base);  // player_die_by_shooter
-  }
   const uint32_t me = pl::Player(base, 0);
   if (!me || GuestU32(base, kGVarsMpRunning) == 0) return;
   const float dt60 = pl::LoadF32(base, swap::kClockFreal);
@@ -4126,9 +3992,7 @@ void PdSwapPlayerTick(PPCContext& ctx, uint8_t* base) {
       t.to_room = landing.room;
       t.to_air = swap::g_rules.airborne && !landing.on_player;
       t.anchor = landing.anchor;
-      if (REXCVAR_GET(pd_swap_test_badspot)) {  // TEMP_SWAP: overlapping the surface, for the guard
-        t.to = {landing.anchor.x, landing.anchor.y - swap::kChestHeight, landing.anchor.z};
-      } else if (REXCVAR_GET(pd_swap_test_blocked) || !room_there) {  // TEMP_SWAP (the cvar)
+      if (!room_there) {
         // No room near it: the mine blows up (as one mine too many), so the next teleport
         // goes to the next mine.
         REXLOG_INFO("[swap] teleport of {}: BLOCKED, no room near the mine: it blows up", PdSwapName(base, t.who));
@@ -4428,11 +4292,7 @@ void PdSwapStuckTick(PPCContext& ctx, uint8_t* base) {
     m.checked = true;
     swap::Landing landing;
     pl::Vec to;
-    if (!REXCVAR_GET(pd_swap_test_blocked) && PdSwapLandingFor(ctx, base, m, &landing, &to)) {  // TEMP_SWAP (the cvar)
-      REXLOG_INFO("[swap] TEMP mine {:08X} stuck at ({:.0f}, {:.0f}, {:.0f}): room at ({:.0f}, {:.0f}, {:.0f})", m.obj,
-                  at.x, at.y, at.z, to.x, to.y, to.z);  // TEMP_SWAP
-      continue;
-    }
+    if (PdSwapLandingFor(ctx, base, m, &landing, &to)) continue;
     REXLOG_INFO("[swap] mine {:08X} of {} stuck where no player fits: it blows up", m.obj, PdSwapName(base, m.owner));
     if (m.owner == 0) swap::g_hud_blocked_left60 = 90.0f;
     swap::g_blocked_mines.push_back(m.obj);
diff --git a/src/pd_swap.h b/src/pd_swap.h
index ecab3ec..3a3fca0 100644
--- a/src/pd_swap.h
+++ b/src/pd_swap.h
@@ -58,7 +58,6 @@
 #include <cstring>
 #include <mutex>
 #include <string>
-#include <map>
 #include <vector>
 
 #include "pd_chr.h"
@@ -321,7 +320,6 @@ struct Mine {
 };
 constexpr int kStuckStillFrames = 6;  // not moving for this long: it has stuck to something
 inline std::vector<Mine> g_mines;
-inline std::map<uint32_t, pl::Vec> g_temp_last;  // TEMP_SWAP: a new mine's last place
 
 inline Mine* FindMine(uint32_t obj) {
   for (Mine& m : g_mines) {
@@ -531,7 +529,6 @@ inline Guard g_guard;
 // "BLOCKED" on the HUD (seconds left): the teleport found no clear spot near the mine.
 inline std::vector<uint32_t> g_shot_mines;  // mines this PC's player shot, to blow up (main.cpp)
 inline std::vector<uint32_t> g_blocked_mines;  // mines with no room near them, to blow up (main.cpp)
-inline std::vector<uint32_t> g_temp_doors;  // TEMP_SWAP: the stage's door setup objects (main.cpp)
 inline std::atomic<float> g_hud_blocked{0.0f};
 inline float g_hud_blocked_left60 = 0.0f;  // game thread
 
diff --git a/src/perfect_dark_app.h b/src/perfect_dark_app.h
index bd26746..30257c7 100644
--- a/src/perfect_dark_app.h
+++ b/src/perfect_dark_app.h
@@ -94,7 +94,6 @@ REXCVAR_DECLARE(double, pd_shine);
 REXCVAR_DECLARE(bool, pd_view_bob);
 REXCVAR_DECLARE(bool, pd_light_capture);
 REXCVAR_DECLARE(std::string, pd_giveup_key);
-REXCVAR_DECLARE(bool, pd_swap_test_giveup);  // TEMP_SWAP
 REXCVAR_DECLARE(bool, pd_mp_weapon_shuffle);
 REXCVAR_DECLARE(bool, pd_solo_stages);
 REXCVAR_DECLARE(bool, pd_solo_mark_keys);
@@ -6715,8 +6714,7 @@ class PerfectDarkApp : public rex::ReXApp {
   // The give-up key (pd_swap.h): held down while the window has focus.
   static void TickGiveUpKey(bool focused) {
     const int vk = pd::swap::GiveUpVk(REXCVAR_GET(pd_giveup_key));
-    pd::swap::g_giveup_down = (focused && vk != 0 && (GetAsyncKeyState(vk) & 0x8000) != 0) ||
-                              REXCVAR_GET(pd_swap_test_giveup);  // TEMP_SWAP: the key held, for a script
+    pd::swap::g_giveup_down = focused && vk != 0 && (GetAsyncKeyState(vk) & 0x8000) != 0;
   }
 
   static void DrawSwap() {
#endif
