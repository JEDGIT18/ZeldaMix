// Per-frame mod state: the first-launch HD conversion (background thread) and loading HD Link
// once his files exist.

#include "mod.hpp"

#include "hd/convert.hpp"
#include "link/hd_link.hpp"

#include <atomic>
#include <filesystem>
#include <mutex>
#include <thread>

namespace zm {
namespace {

enum class Conv { Idle, Running, Done, Failed };

std::thread g_thread;
std::atomic<Conv> g_conv{Conv::Idle};
std::mutex g_msgMutex;
std::string g_msg;
std::string g_error;
std::string g_cacheDir;
std::string g_requestedGameDir;
bool g_loadTried = false;

void toast(const std::string& title, const std::string& body, const char* type = nullptr) {
    UiToastDesc t = UI_TOAST_DESC_INIT;
    t.type = type;
    t.title_rml = title.c_str();
    t.body_rml = body.c_str();
    t.duration_ms = 6000;
    svc_ui->push_toast(mod_ctx, &t);
}

std::string cache_dir() {
    if (g_cacheDir.empty()) {
        const char* data = nullptr;
        if (svc_host->data_dir(mod_ctx, &data) == MOD_OK && data) {
            g_cacheDir = (std::filesystem::path(data) / "wwhd_link").string();
        }
    }
    return g_cacheDir;
}

void start_conversion(const std::string& gameDir) {
    g_requestedGameDir = gameDir;
    g_conv = Conv::Running;
    toast("ZeldaMix", "Preparing Wind Waker Link from your Wind Waker HD files (first launch only)...");
    g_thread = std::thread([gameDir, out = cache_dir()] {
        const hd::ConvertReport rep = hd::convert_all(gameDir, out, [](const std::string& m, float) {
            std::lock_guard<std::mutex> l(g_msgMutex);
            g_msg = m;
        });
        {
            std::lock_guard<std::mutex> l(g_msgMutex);
            g_error = rep.error;
        }
        g_conv = rep.ok ? Conv::Done : Conv::Failed;
    });
}

}  // namespace

std::string hd_cache_dir() { return cache_dir(); }

void frame_update() {
    const std::string out = cache_dir();
    if (out.empty()) return;

    if (g_conv == Conv::Idle) {
        if (hd::cache_is_current(out)) {
            g_conv = Conv::Done;
        } else {
            const std::string gameDir = config_string(g_cvarGameDir);
            if (!gameDir.empty() && gameDir != g_requestedGameDir) {
                start_conversion(gameDir);
            }
        }
    }
    if ((g_conv == Conv::Done || g_conv == Conv::Failed) && g_thread.joinable()) {
        g_thread.join();
        if (g_conv == Conv::Done) {
            toast("ZeldaMix", "Wind Waker Link is ready.");
        } else {
            mods::log::error("HD conversion failed: {}", g_error);
            toast("ZeldaMix", "Could not read your Wind Waker HD files: " + g_error, "warning");
        }
    }
    if (g_conv == Conv::Failed) {
        // try again if the player changes the folder
        if (config_string(g_cvarGameDir) != g_requestedGameDir) g_conv = Conv::Idle;
    }
    if (g_conv == Conv::Done && !g_hdLink.loaded() && !g_loadTried) {
        g_loadTried = true;
        std::string err;
        if (!g_hdLink.load(out, err)) {
            mods::log::error("HD Link failed to load: {}", err);
            toast("ZeldaMix", "Wind Waker Link could not be loaded: " + err, "warning");
        }
    }
}

bool hd_link_ready() { return g_hdLink.loaded(); }

void ww_body_destroy();
void ww_res_unload();

void shutdown() {
    if (g_thread.joinable()) g_thread.join();
    ww_body_destroy();
    ww_res_unload();
    g_hdLink.unload();
}

}  // namespace zm
