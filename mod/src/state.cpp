// Per-frame mod state: the first-launch HD conversion (background thread) and
// loading HD Link once his files exist.

#include "mod.hpp"

#include "hd/convert.hpp"
#include "link/hd_link.hpp"

#include <atomic>
#include <filesystem>  // NOLINT(build/c++17): STYLE.md exception 7
#include <mutex>
#include <string>
#include <thread>

namespace zm {
namespace {

// State of the HD conversion. kIdle: not started (or to be retried after a
// failure, once the folder changes).
enum class Conv { kIdle, kRunning, kDone, kFailed };

// The conversion thread; joined by frame_update when it ends, or by shutdown.
std::thread g_thread;
// The conversion's state. The conversion thread writes kDone or kFailed when it
// ends; the game thread writes the other changes (start_conversion,
// frame_update) and reads it each frame.
std::atomic<Conv> g_conv{Conv::kIdle};
// Guards g_msg and g_error, which the conversion thread writes.
std::mutex g_msg_mutex;
// The conversion's latest progress message.
std::string g_msg;  // NOLINT(runtime/string): STYLE.md exception 4
// Why the conversion failed (empty if it did not).
std::string g_error;  // NOLINT(runtime/string): STYLE.md exception 4
// The HD cache folder, set by cache_dir() on first use.
std::string g_cache_dir;  // NOLINT(runtime/string): STYLE.md exception 4
// The WWHD folder the last conversion was started from.
std::string
    g_requested_game_dir;  // NOLINT(runtime/string): STYLE.md exception 4
// HD Link's load was tried (it is not retried after a failure).
bool g_load_tried = false;

// Shows a Dusklight toast for 6 s. `type` is the toast's type (null: plain).
void toast(const std::string& title, const std::string& body,
           const char* type = nullptr) {
  UiToastDesc t = UI_TOAST_DESC_INIT;
  t.type = type;
  t.title_rml = title.c_str();
  t.body_rml = body.c_str();
  t.duration_ms = 6000;
  svc_ui->push_toast(mod_ctx, &t);
}

// Returns <mod data dir>/wwhd_link, or empty while the host gives no data
// folder.
std::string cache_dir() {
  if (g_cache_dir.empty()) {
    const char* data = nullptr;
    if (svc_host->data_dir(mod_ctx, &data) == MOD_OK && data) {
      g_cache_dir = (std::filesystem::path(data) / "wwhd_link").string();
    }
  }
  return g_cache_dir;
}

// Starts the conversion of the WWHD files in `game_dir` into the cache on
// g_thread; it sets g_conv to kDone or kFailed when it ends.
void start_conversion(const std::string& game_dir) {
  g_requested_game_dir = game_dir;
  g_conv = Conv::kRunning;
  toast(
      "ZeldaMix",
      "Preparing Wind Waker Link from your Wind Waker HD files (first launch only)...");
  g_thread = std::thread([game_dir, out = cache_dir()] {
    const hd::ConvertReport rep =
        hd::convert_all(game_dir, out, [](const std::string& m, float) {
          std::lock_guard<std::mutex> l(g_msg_mutex);
          g_msg = m;
        });
    {
      std::lock_guard<std::mutex> l(g_msg_mutex);
      g_error = rep.error;
    }
    g_conv = rep.ok ? Conv::kDone : Conv::kFailed;
  });
}

}  // namespace

std::string hd_cache_dir() { return cache_dir(); }

void frame_update() {
  const std::string out = cache_dir();
  if (out.empty()) {
    return;
  }

  if (g_conv == Conv::kIdle) {
    if (hd::cache_is_current(out)) {
      g_conv = Conv::kDone;
    } else {
      const std::string game_dir = config_string(g_cvar_game_dir);
      if (!game_dir.empty() && game_dir != g_requested_game_dir) {
        start_conversion(game_dir);
      }
    }
  }
  if ((g_conv == Conv::kDone || g_conv == Conv::kFailed) &&
      g_thread.joinable()) {
    g_thread.join();
    if (g_conv == Conv::kDone) {
      toast("ZeldaMix", "Wind Waker Link is ready.");
    } else {
      mods::log::error("HD conversion failed: {}", g_error);
      toast("ZeldaMix", "Could not read your Wind Waker HD files: " + g_error,
            "warning");
    }
  }
  if (g_conv == Conv::kFailed) {
    // try again if the player changes the folder
    if (config_string(g_cvar_game_dir) != g_requested_game_dir) {
      g_conv = Conv::kIdle;
    }
  }
  if (g_conv == Conv::kDone && !g_hd_link.loaded() && !g_load_tried) {
    g_load_tried = true;
    std::string err;
    if (!g_hd_link.load(out, err)) {
      mods::log::error("HD Link failed to load: {}", err);
      toast("ZeldaMix", "Wind Waker Link could not be loaded: " + err,
            "warning");
    }
  }
}

bool hd_link_ready() { return g_hd_link.loaded(); }

// Frees WW Link's body (ww_body.inc).
void ww_body_destroy();
// Frees WW Link's resources (ww/resources.cpp).
void ww_res_unload();

void shutdown() {
  if (g_thread.joinable()) {
    g_thread.join();
  }
  ww_body_destroy();
  ww_res_unload();
  g_hd_link.unload();
}

}  // namespace zm
