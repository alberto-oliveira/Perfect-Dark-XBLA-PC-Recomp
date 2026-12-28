#pragma once
// Character customization: photo faces as "Perfect Heads" (step 8b).
//
// The N64 let players put a Game Boy Camera photo on a head: a "Perfect Head". The
// camera was cut before release, but the XBLA game still has the slots and still
// reads them: a head number past the game's 74 heads (mp_get_num_heads2, a constant)
// means "Perfect Head slot n - 74", whose model is g_PheadModeldefs[n - 74]
// (0x82641908, 18 slots, cleared by sub_821D0AE8, read by mp_get_phead_modeldef
// sub_821D0B10). Nothing fills the slots any more; this does.
//
// A face is a copy of a donor head (one of the game's heads) whose face texture is a
// photo. tools/faces/face_files.py makes face i's files in the override folder (so
// pd_file_override must be on):
//   file 0x2A0 + 2i  the donor's N64 head file, linked to the mesh below
//   file 0x2A1 + 2i  the donor's XBLA mesh, drawing texture slot 0xD20 + i on its face
//   tex 0xD20 + i    the photo
// and faces.toml (same folder) lists them in order: face i = head 74 + i.
//
//   [[face]]
//   name = "Alberto"
//   donor = 63        # the donor head (an index into g_HeadsAndBodies)
//   female = true     # optional: a woman's voice (default: a man's)
//
// The voice: in a match the pain grunts are a man's or a woman's by the "male" bit of
// the head the chr keeps (chr +6, sub_82116290). A face's chr keeps a head of the
// face's own sex (VoiceHead): its donor when the donor's bit agrees, else a stand-in
// (some donors are flagged female, e.g. head 56).
//
// Every PC in a match needs the same faces (the friends release ships them): only the
// head number travels. A PC without face i's files shows its donor head instead, and a
// head number past the faces listed shows the default donor (never an empty slot).
//
// Hooks (perfect_dark_hooks.cpp, toml "Perfect Heads"):
//   mp_get_phead_modeldef entry     fill the slot when first asked (FillSlot)
//   player spawn 0x820F6B5C         the player's head number = the donor's
//   player spawn 0x820F6F34         the chr's head = the voice head
//   player init 0x821021BC          the same (it set the chr's head to the face's slot)
//   simulant spawn 0x820CA080/170   simulants get the Perfect Head path too
//   head count sub_821CD950         the head carousel offers the faces
//   head carousel 0x821D6E7C/F24    preview and "allowed" for a face
//   menu model 0x821C2EC8/2F50      the menu's 3D character draws the face
//   sub_821D6CC0                    a face goes with any body

#include <cstdio>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

#include <toml++/toml.hpp>

#include "pd_file_override.h"

namespace pd::perfect_heads {

constexpr uint32_t kGameHeads = 74;  // mp_get_num_heads2 (sub_821CD970)
constexpr int kSlots = 18;           // g_PheadModeldefs
constexpr uint32_t kSlotTable = 0x82641908;
constexpr uint32_t kHeadsAndBodies = 0x825F53B0;  // 20 bytes each: +2 u16 N64 file
constexpr uint32_t kFirstFile = 0x2A0;
constexpr uint8_t kDefaultDonor = 63;  // the generic male head, file 0x7C5
// A generic woman's head (from the game's random female list at 0x825DD118, not
// Joanna's: her heads have her own grunts): the voice head of a female face whose donor
// is flagged male.
constexpr uint8_t kFemaleVoiceHead = 32;

// g_Vars (0x82648BF8): +1192 the current player's statistics, +1336 nonzero in a multiplayer match.
// Their +112 is the player config index (not the player's own +112, which is 0 for everybody: with it, whoever
// wore a face heard its voice from all the others) (configs 216 bytes, +15 the MP head).
constexpr uint32_t kVars = 0x82648BF8;
constexpr uint32_t kCurrentStats = kVars + 1192;
constexpr uint32_t kMpRunning = kVars + 1336;
constexpr uint32_t kPlayerConfigIndex = 112;
constexpr uint32_t kPlayerConfigs = 0x82641950;
constexpr uint32_t kPlayerConfigSize = 216;
constexpr uint32_t kConfigHead = 15;

struct Face {
  std::string name;
  uint8_t donor = kDefaultDonor;
  bool female = false;
};

inline std::mutex g_mutex;
inline std::vector<Face> g_faces;
inline std::filesystem::path g_folder;  // the override folder faces.toml is read from

// Reads faces.toml from the override folder (at startup, with the override files).
inline void Load(const std::filesystem::path& folder, bool enabled) {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_faces.clear();
  g_folder = folder;
  if (!enabled) return;
  const auto path = folder / L"faces.toml";
  std::error_code ec;
  if (!std::filesystem::exists(path, ec)) return;
  try {
    const toml::table file = toml::parse_file(path.string());
    if (const toml::array* faces = file["face"].as_array()) {
      for (const toml::node& n : *faces) {
        const toml::table* t = n.as_table();
        if (!t || int(g_faces.size()) >= kSlots) continue;
        Face f;
        f.name = (*t)["name"].value_or<std::string>("Face " + std::to_string(g_faces.size() + 1));
        f.donor = uint8_t((*t)["donor"].value_or<int64_t>(kDefaultDonor));
        f.female = (*t)["female"].value_or(false);
        g_faces.push_back(f);
      }
    }
  } catch (const toml::parse_error& err) {
    REXLOG_WARN("[faces] {} could not be read: {}", path.string(), err.description());
    g_faces.clear();
    return;
  }
  REXLOG_INFO("[faces] {} faces in {}", g_faces.size(), path.string());
}

inline int Count() {
  std::lock_guard<std::mutex> lock(g_mutex);
  return int(g_faces.size());
}
inline Face FaceOf(int slot) {
  std::lock_guard<std::mutex> lock(g_mutex);
  return slot >= 0 && slot < int(g_faces.size()) ? g_faces[size_t(slot)] : Face{"", kDefaultDonor};
}

// The heads a face can be made from: the keys of tools/faces/donors.json (indices into
// g_HeadsAndBodies). The other heads (masks, aliens, ...) have no landmarks there, so
// make_face.py cannot use them. Keep in step with donors.json when a donor is added.
inline bool IsDonor(uint32_t head) {
  static constexpr uint8_t kDonors[] = {
      6,  7,  8,  9,  11, 14, 17, 18, 19, 20, 22, 23, 24, 26, 27, 28, 30, 31, 32, 33,
      34, 35, 36, 37, 38, 39, 40, 42, 44, 45, 46, 53, 54, 55, 56, 59, 61, 62, 63, 64,
      65, 66, 67, 68, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85};
  for (uint8_t d : kDonors) {
    if (d == head) return true;
  }
  return false;
}

// The donor picked for the next face (P on any head in a Character dialog, app
// FacePickOnGameThread): face_pick.txt in the override folder, read by
// tools/faces/make_face.py keep. `donor` is the g_HeadsAndBodies index of the head on
// show (a photo face gives its own donor); `slot` is the face slot that was on show, or
// -1 for one of the game's heads. Written over on every pick (the last one counts).
// Returns false if it could not be written.
inline bool WritePick(uint32_t donor, int slot, const std::string& shown) {
  std::filesystem::path path;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    path = g_folder / L"face_pick.txt";
  }
  std::string name = shown;
  for (char& c : name) {
    if (c == '"' || c == '\\') c = '\'';  // a TOML string without escapes
  }
  FILE* file = _wfopen(path.c_str(), L"wb");
  if (!file) return false;
  std::fprintf(file,
               "# The donor head picked in the game (P in a Character dialog): tools/faces/make_face.py keep\n"
               "donor = %u\nslot = %d\nname = \"%s\"\n",
               unsigned(donor), slot, name.c_str());
  std::fclose(file);
  return true;
}

// A head number (a config's +15) that is a face: its slot, else -1.
inline int SlotOfHead(uint32_t head) {
  return head >= kGameHeads && head < kGameHeads + uint32_t(kSlots) ? int(head - kGameHeads) : -1;
}

// The N64 head file face `slot` is drawn from: its own copy when the override folder
// has it, else its donor's.
inline uint32_t FileOf(const uint8_t* base, int slot) {
  const uint32_t own = kFirstFile + 2 * uint32_t(slot);
  if (slot < Count() && pd::fileoverride::FindFile(pd::fileoverride::Get(), own)) return own;
  const uint8_t donor = FaceOf(slot).donor;
  const uint8_t* e = base + kHeadsAndBodies + uint32_t(donor) * 20 + 2;
  return uint32_t(e[0]) << 8 | e[1];
}

inline uint32_t LoadU32(const uint8_t* base, uint32_t a) {
  return uint32_t(base[a]) << 24 | uint32_t(base[a + 1]) << 16 | uint32_t(base[a + 2]) << 8 | base[a + 3];
}

// A g_HeadsAndBodies entry's "male" bit (bit 15 of its first u16), as the game's voice
// code tests it.
inline bool IsMaleHead(const uint8_t* base, uint32_t head) {
  return (base[kHeadsAndBodies + head * 20] & 0x80) != 0;
}

// The head a face's chr keeps (chr +6) so that it sounds like the face: its donor when
// the donor is of the face's sex, else a stand-in of that sex.
inline uint8_t VoiceHead(const uint8_t* base, int slot) {
  const Face f = FaceOf(slot);
  if (IsMaleHead(base, f.donor) != f.female) return f.donor;
  return f.female ? kFemaleVoiceHead : kDefaultDonor;
}

// The face slot the current player wears in a multiplayer match, else -1. (A slot past
// the faces listed is the default donor's, and FaceOf/VoiceHead answer for it.)
inline int CurrentPlayerFace(const uint8_t* base) {
  if (LoadU32(base, kMpRunning) == 0) return -1;
  const uint32_t stats = LoadU32(base, kCurrentStats);
  if (stats == 0) return -1;
  const uint32_t config = LoadU32(base, stats + kPlayerConfigIndex);
  if (config >= 8) return -1;
  return SlotOfHead(base[kPlayerConfigs + config * kPlayerConfigSize + kConfigHead]);
}

inline void StoreU32(uint8_t* base, uint32_t a, uint32_t v) {
  base[a] = uint8_t(v >> 24);
  base[a + 1] = uint8_t(v >> 16);
  base[a + 2] = uint8_t(v >> 8);
  base[a + 3] = uint8_t(v);
}

}  // namespace pd::perfect_heads
