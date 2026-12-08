// Debug code of the aim sensitivity mod (branch aim-sensitivity, settings
// pd_aim_sensitivity and pd_aim_zoom_match, src/pd_aim_sens.h). Not built; kept only so
// the code can be recovered.
//
// Removed in: the cleanup commit that added this file
// ("Aim sensitivity: move the TEMP_AIMSENS debug code to the debug bank").
//
// What for (TEMP_AIMSENS log line): what the mouse-look aim factor was made of, at most
// twice a second while the mouse moved, with pd_dev_hotkeys or pd_test_pipe on:
//   "[aimsens] aiming <bool> fovy <deg> aim <x> zoom <x> factor <x> step <deg/count>"
// It confirmed insightaimmode (player+296) and zoominfovy (player+6256: 60 / 6 / 2 / 1.2
// at the Longshot's zooms) as read on the guest input thread. No hooks or toml entries.
//
// It sat in PerfectDarkApp::OnMouseLookDelta (src/perfect_dark_app.h), right after
// `step` was computed from pd::aimsens::Compute. It needed
// `REXCVAR_DECLARE(bool, pd_test_pipe);` beside the other declarations at the top of
// perfect_dark_app.h (pd_test_pipe is defined in pd_native_gpu.cpp).
//
// The `mouse <dx> <dy>` test-pipe command and the aim-sens scenario, which log the same
// values per move, are kept (tools/test-scripts/).

#if 0
    // TEMP_AIMSENS: what the aim factor was made of, at most twice a second while the
    // mouse moves (dev hotkeys or the test pipe on).
    if (REXCVAR_GET(pd_dev_hotkeys) || REXCVAR_GET(pd_test_pipe)) {
      static auto last_log = std::chrono::steady_clock::time_point{};
      const auto now = std::chrono::steady_clock::now();
      if (now - last_log > std::chrono::milliseconds(500)) {
        last_log = now;
        REXLOG_INFO("[aimsens] aiming {} fovy {:.2f} aim {:.2f} zoom {:.4f} factor {:.4f} step {:.5f} deg/count",
                    aim.aiming, aim.fovy, aim.aim, aim.zoom, aim.factor, step);
      }
    }
#endif
