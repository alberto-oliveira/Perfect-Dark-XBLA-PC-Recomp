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
