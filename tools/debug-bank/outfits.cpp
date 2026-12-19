// Debug code of the custom outfits (branch character-refinements, main clone;
// docs/plans/outfits.md). Not built; kept only so the code can be recovered.
//
// Removed in: the commit that added this file ("Outfits: own names, own first-person
// hands, modelled collar and tie"), before it was ever committed.
//
// TEMP_TEXT_DUMP: in PerfectDarkApp::TickCustomWeaponNames (src/perfect_dark_app.h),
// after the outfits' names are set. It logged the multiplayer menu bank's strings
// 0x5100-0x516F and the first body names 0x5610-0x5617, to choose the text ids the
// outfits' names borrow (pd::outfits::kNameTexts: strings of the N64 Game Boy Camera
// dialogs that XBLA never shows; generic ones like "OK"/"Cancel" avoided) and to see
// that body names end in a line break. No hooks or toml entries.

    // TEMP_TEXT_DUMP: the multiplayer menu bank's strings around the borrowed ids, and
    // the first body names (how they end), to choose the outfits' text ids.
    for (uint32_t tid : {0x5100u, 0x5610u}) {
      for (uint32_t t = tid; t < tid + (tid == 0x5100u ? 0x70u : 0x8u); ++t) {
        const uint32_t a = GuestTextAddress(mem, t);
        std::string text;
        for (uint32_t p = a; p && text.size() < 60; ++p) {
          const char c = char(ReadGuestU8(mem, p));
          if (!c) break;
          text += c == '\n' ? '|' : c;
        }
        REXLOG_INFO("[TEMP_TEXT_DUMP] 0x{:04X} \"{}\"", t, text);
      }
    }

// TEMP_OUTFITS: the test-pipe verb `texstate <hex> ...`, in the test command dispatch of
// src/perfect_dark_app.h (beside "peek"/"peekp"). It logged each texture's state in the
// texture manager and its texel pointer, which found why the Judge's first-person sleeves
// were invisible: slot 0xD42 is a resident texture (state 1, loaded once at start-up), so
// outfit_files.py now skips resident slots. Used by the outfit-check scenario
// (texstate D40 D41 D45 D46 D47 1524 150F, before and after the first-person shots).
// Addresses: the texture records pointer pd::fileoverride::kTextureRecords (52 bytes per
// texture: u16 +48 flags, u16 +50 state), texel pointers at u32 (0x82655BE0 + 2868)[n].
// No hooks or toml entries. Removed in the cleanup commit of the faces + outfits PR.

      } else if (c.verb == "texstate") {  // TEMP_OUTFITS: texstate <hex> ...: each texture's
        // state in the texture manager (u16 +50: 0 not loaded, 1 resident, 2 requested,
        // 3 loaded, 4-6 marked at a stage change) and its texel pointer (+2868[n])
        const uint32_t records = ReadGuestU32(mem, pd::fileoverride::kTextureRecords);
        const uint32_t texels = ReadGuestU32(mem, 0x82655BE0 + 2868);
        for (size_t i = 0; i < c.args.size(); ++i) {
          const uint32_t n = uint32_t(std::strtoul(c.args[i].c_str(), nullptr, 16));
          const uint32_t flags_state = ReadGuestU32(mem, records + n * 52 + 48);  // u16 +48, u16 +50
          REXLOG_INFO("[test] texstate 0x{:04X}: state {} texels 0x{:08X}", n, flags_state & 0xFFFF,
                      ReadGuestU32(mem, texels + n * 4));
        }
