// Developer trace file (see zm::Dev in mod.hpp). Truncated when the first line
// is written; every line is stamped with the seconds since the mod loaded and
// flushed, so `tail -f` shows it live.

#include <chrono>
#include <cstdio>
#include <filesystem>  // NOLINT(build/c++17): STYLE.md exception 7
#include <mutex>
#include <string>

#include "mod.hpp"

namespace zm {
namespace {

// dev.log, opened on the first line written; null until then or if it failed.
std::FILE* g_file = nullptr;
// The open was tried (a failed open is not retried).
bool g_tried = false;
// Serialises DevWrite across threads.
std::mutex g_mutex;
// When the mod loaded: each line's time stamp counts from it.
const auto kStartTime = std::chrono::steady_clock::now();

// Returns dev.log, opening (and truncating) it on the first call; null if the
// host gives no data folder or the file cannot be opened.
std::FILE* LogFile() {
  if (g_file || g_tried) {
    return g_file;
  }
  g_tried = true;
  const char* data = nullptr;
  if (svc_host->data_dir(mod_ctx, &data) != MOD_OK || !data) {
    return nullptr;
  }
  const std::filesystem::path path = std::filesystem::path(data) / "dev.log";
  g_file = std::fopen(path.string().c_str(), "w");
  if (g_file) {
    mods::log::info("dev trace: {}", path.string());
  }
  return g_file;
}

}  // namespace

void DevWrite(const std::string& line) {
  std::lock_guard lock(g_mutex);
  std::FILE* f = LogFile();
  if (!f) {
    return;
  }
  const double t = std::chrono::duration<double>(
                       std::chrono::steady_clock::now() - kStartTime)
                       .count();
  std::fprintf(f, "%9.3f %s\n", t, line.c_str());
  std::fflush(f);
}

}  // namespace zm
