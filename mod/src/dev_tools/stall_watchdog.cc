// Lab only (ZM_DEV_STALLDUMP=<directory>): a watchdog for long stalls inside WW
// Link's execute. When one call runs past 400 ms, a minidump of the game (every
// thread's stack) is written to that directory as stall_N.dmp and a line goes
// to dev.log; open it with cdb -z to see where it hangs. Windows only; kept out
// of game headers.
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")

namespace zm {
void DevWrite(const std::string& line);  // dev_tools/dev_log.cc

namespace {
// steady-clock ms when the watched call began, 0 = not in one
std::atomic<int64_t> g_since{0};
// Dumps written so far (at most 3 per session).
std::atomic<int> g_dumps{0};
// ZM_DEV_STALLDUMP's directory; null or empty = the watchdog is off.
const char* g_dir = nullptr;

// Returns the steady clock in milliseconds.
int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

// The watchdog thread's loop (never returns): every 50 ms, a minidump if the
// watched call has run 400 ms or more; one per call, at most 3 in all.
void Watch() {
  int64_t dumped_for = 0;
  for (;;) {
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    const int64_t since = g_since.load();
    if (since == 0 || since == dumped_for || NowMs() - since < 400 ||
        g_dumps.load() >= 3) {
      continue;
    }
    dumped_for = since;
    const int n = g_dumps.fetch_add(1);
    const std::string path =
        std::string(g_dir) + "/stall_" + std::to_string(n) + ".dmp";
    HANDLE f = CreateFileA(path.c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
      continue;
    }
    const BOOL ok = MiniDumpWriteDump(
        GetCurrentProcess(), GetCurrentProcessId(), f,
        static_cast<MINIDUMP_TYPE>(MiniDumpWithThreadInfo |
                                   MiniDumpWithIndirectlyReferencedMemory),
        nullptr, nullptr, nullptr);
    CloseHandle(f);
    DevWrite("SLOW: stall dump " + path + (ok ? " written" : " FAILED"));
  }
}
}  // namespace

// Around the call to watch (WW Link's execute).
void DevStallBegin() {
  static const bool kDevStallDumpOn = [] {
    g_dir = std::getenv("ZM_DEV_STALLDUMP");
    if (g_dir && *g_dir) {
      std::thread(Watch).detach();
    }
    return g_dir && *g_dir;
  }();
  if (kDevStallDumpOn) {
    g_since.store(NowMs());
  }
}

void DevStallEnd() { g_since.store(0); }

}  // namespace zm
