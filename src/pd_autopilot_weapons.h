// Perfect Dark XBLA PC Recomp - the autopilot's playbooks: how each custom weapon is used
// (docs/plans/free-play.md, steps 5-7; the pilot is pd_autopilot.h).
//
// A weapon has a few MOVES, and the pilot picks one after another at random. A move is a list of
// STEPS, each a stretch of time with the trigger (and Aim) held or not, and perhaps a press of the
// function button when it begins. For example, the Charge Dart Rifle's charged shot:
//
//     {"charge", kFirst, kTarget, {{0.3f, 4.5f, kFire}, {0.6f, 1.0f}}}
//
//   with the 1st function, at somebody in sight: hold the trigger for 0.3 to 4.5 seconds (a
//   random time, so every level comes up), then let go for 0.6 to 1.
//
// A gun without a playbook gets kPlain. Every move is written to the flight recorder, so the
// report can tell which were used.
#pragma once

#include <cstdint>
#include <vector>

namespace pd::autopilot {

// What a step does.
enum : uint32_t {
  kFire = 1,      // the trigger is held
  kAim = 2,       // Aim is held
  kPress = 4,     // press the function button as the step begins
  kLookWall = 8,  // look somewhere else, at whatever is there (to stick something to it)
};
struct Step {
  float least, most;  // seconds
  uint32_t does = 0;
};

enum Function : int8_t { kAny = -1, kFirst = 0, kSecond = 1 };
enum Who : uint8_t {
  kTarget,  // only with somebody in sight
  kAnyone,  // with or without
  kOther,   // with somebody in sight, and then it turns to somebody else if it can
  kNear,    // only with somebody within a punch's reach
};
struct Move {
  const char* name;
  Function function;  // chosen before the move begins
  Who who;
  std::vector<Step> steps;
};

struct Playbook {
  int weapon;
  bool chases;  // runs straight at its target (fists)
  std::vector<Move> moves;
};

inline const Playbook kPlain = {0, false, {
    {"burst", kAny, kTarget, {{0.15f, 0.85f, kFire}, {0.12f, 0.3f}}},
    {"tap", kAny, kTarget, {{0.08f, 0.12f, kFire}, {0.1f, 0.25f}}},
    {"aimed", kAny, kTarget, {{0.3f, 0.6f, kAim}, {0.2f, 0.6f, kAim | kFire}, {0.1f, 0.3f}}}}};

inline const std::vector<Playbook> kPlaybooks = {
    // ---- A: aim and fire ----
    {0x52, false, {  // Shredder
        {"ricochet", kFirst, kTarget, {{0.1f, 0.2f, kFire}, {0.6f, 1.0f}}},
        {"scatter", kSecond, kTarget, {{0.1f, 0.2f, kFire}, {0.6f, 1.0f}}},
        {"blind ricochet", kFirst, kAnyone, {{0.1f, 0.2f, kFire}, {1.0f, 3.0f}}}}},
    {0x4F, false, {  // Stalker
        {"shots", kFirst, kTarget, {{0.1f, 0.2f, kFire}, {0.15f, 0.4f}}},
        {"sonar", kSecond, kAnyone, {{0.1f, 0.2f, kFire}, {2.0f, 5.0f}}}}},
    {0x42, false, {  // Longshot: it has to be aimed
        {"scoped", kFirst, kTarget, {{0.7f, 1.3f, kAim}, {0.1f, 0.2f, kAim | kFire}, {0.4f, 0.8f, kAim}}},
        {"thermal", kSecond, kTarget, {{0.7f, 1.3f, kAim}, {0.1f, 0.2f, kAim | kFire}, {0.4f, 0.8f, kAim}}},
        {"hip", kAny, kTarget, {{0.1f, 0.2f, kFire}, {0.8f, 1.2f}}}}},
    {0x47, false, {  // Gemini
        {"tie", kAny, kTarget, {{0.1f, 0.2f, kFire}, {0.6f, 1.2f}}},
        {"bind another", kAny, kOther, {{0.1f, 0.2f, kFire}, {0.6f, 1.2f}}},
        {"sever", kAny, kAnyone, {{0.3f, 0.6f, kPress}}}}},
    {0x4C, false, {  // Scorpion
        {"seekers", kFirst, kTarget, {{0.6f, 0.9f}, {0.1f, 0.2f, kFire}, {1.5f, 2.5f}}},
        {"guided", kSecond, kTarget, {{0.1f, 0.2f, kFire}, {2.0f, 3.5f}}}}},
    {0x51, false, {  // Detonator Crossbow: the function button detonates
        {"bolt and bang", kAny, kTarget, {{0.1f, 0.2f, kFire}, {0.8f, 1.6f}, {0.3f, 0.6f, kPress}}},
        {"three bolts", kAny, kAnyone, {{0.1f, 0.2f, kFire}, {1.2f, 1.6f}, {0.1f, 0.2f, kFire}, {1.2f, 1.6f},
                                        {0.1f, 0.2f, kFire}, {1.0f, 4.0f}, {0.3f, 0.6f, kPress}}}}},
    // ---- B: hold and release ----
    {0x44, false, {  // Chronos
        {"shot", kFirst, kTarget, {{0.1f, 0.2f, kFire}, {0.4f, 0.8f}}},
        {"charge", kSecond, kTarget, {{0.4f, 4.0f, kFire}, {0.6f, 1.0f}}}}},
    {0x48, false, {  // Charge Dart Rifle
        {"charge", kFirst, kTarget, {{0.3f, 4.5f, kFire}, {0.6f, 1.0f}}},
        {"charge ahead", kFirst, kAnyone, {{2.0f, 7.0f, kFire}, {0.6f, 1.0f}}},
        {"coil", kSecond, kTarget, {{1.0f, 5.0f, kFire}, {0.3f, 0.6f}}}}},
    {0x49, false, {  // Warden
        {"pulses", kFirst, kTarget, {{0.08f, 0.12f, kFire}, {0.15f, 0.3f}}},
        {"barrier", kSecond, kTarget, {{0.8f, 4.0f, kFire}, {0.4f, 0.8f}}},
        {"barrier until it breaks", kSecond, kAnyone, {{10.0f, 14.0f, kFire}, {0.4f, 0.8f}}}}},
    {0x4A, false, {  // PSG
        {"out and back", kFirst, kTarget, {{0.4f, 1.5f, kFire}, {0.4f, 2.0f}, {0.1f, 0.2f, kFire}, {1.0f, 2.0f}}},
        {"collapse", kSecond, kTarget, {{0.3f, 1.2f, kFire}, {2.5f, 4.0f}}},
        {"stop, then collapse", kFirst, kTarget, {{0.4f, 1.5f, kFire}, {0.3f, 1.0f}, {0.4f, 0.6f, kPress},
                                                  {0.1f, 0.2f, kFire}, {2.5f, 4.0f}}}}},
    // ---- C: placed or lasting ----
    {0x50, false, {  // Swap Mine: the function button teleports
        {"throw and swap", kAny, kAnyone, {{0.1f, 0.2f, kFire}, {1.5f, 4.0f}, {0.6f, 1.2f, kPress}}},
        {"throw", kAny, kAnyone, {{0.1f, 0.2f, kFire}, {1.5f, 5.0f}}}}},
    {0x46, false, {  // Drone: the function button changes its mode
        {"deploy", kAny, kAnyone, {{0.1f, 0.2f, kFire}, {3.0f, 6.0f}}},
        {"change mode", kAny, kAnyone, {{0.4f, 0.6f, kPress}, {0.1f, 0.2f, kFire}, {3.0f, 6.0f}}}}},
    {0x4B, false, {  // Arclight MKII
        {"three emitters", kFirst, kAnyone, {{0.5f, 0.8f, kLookWall}, {0.1f, 0.2f, kLookWall | kFire},
                                             {0.6f, 1.0f, kLookWall}, {0.1f, 0.2f, kLookWall | kFire},
                                             {0.6f, 1.0f, kLookWall}, {0.1f, 0.2f, kLookWall | kFire}, {1.0f, 3.0f}}},
        {"emitter at them", kFirst, kTarget, {{0.1f, 0.2f, kFire}, {0.8f, 1.5f}}},
        {"overload", kSecond, kAnyone, {{0.1f, 0.2f, kFire}, {1.5f, 3.0f}}}}},
    {0x4E, false, {  // Pulsar DD-4E
        {"timed", kFirst, kTarget, {{0.1f, 0.2f, kFire}, {0.8f, 1.4f}}},
        {"proximity", kSecond, kAnyone, {{0.1f, 0.2f, kFire}, {1.0f, 3.0f}}}}},
    {0x4D, false, {  // Hydra
        {"chain", kFirst, kTarget, {{0.1f, 0.2f, kFire}, {0.5f, 0.9f}}},
        {"charged chain", kFirst, kTarget, {{0.7f, 2.6f, kFire}, {0.6f, 1.2f}}},
        {"mark", kSecond, kTarget, {{0.1f, 2.6f, kFire}, {0.6f, 1.5f}}},
        {"mark another", kSecond, kOther, {{0.1f, 1.4f, kFire}, {0.6f, 1.0f}}},
        {"change while charging", kAny, kTarget, {{0.8f, 1.6f, kFire}, {0.2f, 0.4f, kPress | kFire}, {0.5f, 0.8f}}}}},
    {0x39, false, {  // the gas weapon
        {"mine at them", kFirst, kTarget, {{0.1f, 0.2f, kFire}, {1.5f, 3.0f}}},
        {"mine anywhere", kFirst, kAnyone, {{0.1f, 0.2f, kFire}, {1.5f, 5.0f}}},
        {"mine, then light it", kFirst, kTarget, {{0.1f, 0.2f, kFire}, {1.0f, 2.2f}, {0.7f, 1.0f, kPress}, {0.1f, 0.2f, kFire},
                                                  {0.3f, 0.5f}, {0.1f, 0.2f, kFire}, {0.6f, 1.0f}}},
        {"igniter", kSecond, kTarget, {{0.1f, 0.2f, kFire}, {0.2f, 0.4f}}}}},
    {0x3A, false, {  // Argos R1: its spiders attack whoever looks at them
        {"Watcher at them", kFirst, kTarget, {{0.1f, 0.2f, kFire}, {1.5f, 3.0f}}},
        {"Watcher anywhere", kFirst, kAnyone, {{0.1f, 0.2f, kFire}, {1.0f, 3.0f}}},
        {"Watcher on a wall", kFirst, kAnyone, {{0.5f, 0.8f, kLookWall}, {0.1f, 0.2f, kLookWall | kFire}, {1.0f, 3.0f}}},
        {"Hunter at them", kSecond, kTarget, {{0.1f, 0.2f, kFire}, {2.0f, 4.0f}}},
        {"Hunter anywhere", kSecond, kAnyone, {{0.1f, 0.2f, kFire}, {1.0f, 3.0f}}},
        {"fire, then change", kAny, kAnyone, {{0.1f, 0.2f, kFire}, {0.3f, 0.6f}, {0.5f, 0.8f, kPress}, {0.1f, 0.2f, kFire}, {1.0f, 2.0f}}}}},
    {0x3B, false, {  // CI Rogue: Snatch is held for a second on a gun, half a second on a device; the next pull launches
        {"turn", kFirst, kTarget, {{0.1f, 0.2f, kFire}, {0.7f, 1.5f}}},
        {"turn anything", kFirst, kAnyone, {{0.1f, 0.2f, kFire}, {0.7f, 2.0f}}},
        {"snatch and launch", kSecond, kTarget, {{1.3f, 1.9f, kFire}, {0.4f, 1.5f}, {0.1f, 0.2f, kFire}, {0.5f, 2.0f}}},
        {"snatch anything", kSecond, kAnyone, {{0.7f, 1.6f, kFire}, {0.4f, 1.0f}, {0.1f, 0.2f, kFire}, {0.5f, 1.5f}}},
        {"let go too soon", kSecond, kTarget, {{0.3f, 0.8f, kFire}, {0.2f, 0.5f}}},
        {"change while pulling", kSecond, kTarget, {{0.4f, 0.9f, kFire}, {0.2f, 0.4f, kPress | kFire}, {0.3f, 0.6f}}}}},
    // The Hunter ("Beetle" in the code). The trigger flies the beetle, and it hovers when let go; Aim calls it back. With the 2nd
    // function the view then goes into it (Senses::through): the same trigger shoots lasers, Aim or the function button ends it.
    {0x3E, false, {
        {"send at them", kFirst, kTarget, {{0.5f, 3.0f, kFire}, {1.0f, 4.0f}}},
        {"send anywhere", kFirst, kAnyone, {{0.5f, 3.0f, kFire}, {1.0f, 4.0f}}},
        {"steer round a corner", kFirst, kAnyone, {{0.4f, 1.0f, kFire}, {0.5f, 1.2f, kFire | kLookWall}, {0.4f, 1.2f, kFire | kLookWall}, {1.0f, 3.0f}}},
        {"call back", kAny, kAnyone, {{1.0f, 3.0f, kAim}, {0.2f, 0.5f}}},
        {"push and pull", kFirst, kAnyone, {{0.5f, 1.5f, kFire}, {0.3f, 0.8f, kAim}, {0.3f, 0.8f, kFire | kAim}, {0.3f, 0.8f, kFire}, {0.5f, 1.0f}}},
        {"tap", kFirst, kAnyone, {{0.06f, 0.12f, kFire}, {1.0f, 3.0f}}},
        {"eyes: go in and shoot", kSecond, kAnyone, {{0.5f, 1.5f, kFire}, {0.6f, 1.0f}, {0.5f, 3.0f, kFire}, {0.5f, 1.5f}, {0.5f, 3.0f, kFire}}},
        {"eyes: shoot at them", kSecond, kTarget, {{0.5f, 2.5f, kFire}, {0.3f, 1.0f}}},
        {"eyes: go in, then home", kSecond, kAnyone, {{0.5f, 1.5f, kFire}, {1.0f, 3.0f}, {0.3f, 1.5f, kAim}}},
        {"eyes: in and out", kSecond, kAnyone, {{0.5f, 1.2f, kFire}, {0.5f, 1.0f}, {0.2f, 0.5f, kPress}, {0.2f, 0.5f, kPress}, {0.5f, 1.0f, kPress}}}}},
    // What it can take from others, thrown rather than fired.
    {0x20, false, {{"throw", kFirst, kAnyone, {{0.1f, 0.2f, kFire}, {1.5f, 4.0f}}}}},  // Timed Mine
    {0x21, false, {{"throw", kFirst, kAnyone, {{0.1f, 0.2f, kFire}, {1.5f, 4.0f}}}}},  // Proximity Mine
    {0x22, false, {{"throw", kFirst, kAnyone, {{0.1f, 0.2f, kFire}, {1.5f, 4.0f}}}}},  // Remote Mine
    {0x0E, false, {  // Laptop Gun: the 2nd function puts it up as a sentry
        {"burst", kFirst, kTarget, {{0.3f, 1.0f, kFire}, {0.12f, 0.3f}}},
        {"sentry", kSecond, kAnyone, {{0.1f, 0.2f, kFire}, {2.0f, 5.0f}}}}},
    {0x43, false, {  // Phantom
        {"haunt", kFirst, kTarget, {{0.1f, 0.2f, kFire}, {1.5f, 3.0f}}},
        {"exorcise", kSecond, kTarget, {{0.1f, 0.2f, kFire}, {0.8f, 1.5f}}}}},
    {0x45, true, {  // the ghost's Wraith Hands: the function button is the Phase Step
        {"punch", kAny, kNear, {{0.1f, 0.2f, kFire}, {0.3f, 0.5f}}},
        {"phase step", kAny, kTarget, {{0.4f, 0.8f, kPress}}}}},
    // Fists and the knife have to get near.
    {1, true, {{"punch", kFirst, kNear, {{0.1f, 0.2f, kFire}, {0.3f, 0.5f}}}}},
    {26, true, {{"slash", kFirst, kNear, {{0.1f, 0.2f, kFire}, {0.3f, 0.5f}}}}},
};

inline const Playbook& PlaybookOf(int weapon) {
  for (const Playbook& p : kPlaybooks) {
    if (p.weapon == weapon) return p;
  }
  return kPlain;
}

}  // namespace pd::autopilot
