// Lab only (ZM_DEV_DEMODUMP=<directory outside the repo>): copies, once,
// through the game's own DVD API: res/Object/*.arc (DemoXX_YY = cutscene
// archives with the JStudio .stb files; NPC/"Event" archives with
// event_list.dat) and res/Stage/<stage>/R*.arc + STG_00.arc (room.dzr LBNK =
// which DemoXX_YY a room+layer loads; room/stage event_list.dat), for the
// offline cutscene inventory (_cache/cutscenes/tools). Game data: never point
// it inside the repo.

#include "mod.h"

#include <dolphin/dvd.h>

#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <direct.h>
#include <string>
#include <vector>
#include "dev_tools/dev_tools.h"

namespace zm {
namespace {

// Copies one disc file to `out` and adds its length to `bytes`. Returns false
// if the disc file cannot be opened or read, or `out` cannot be created.
bool CopyDiscFile(const std::string& disc_path, const std::string& out,
                  size_t& bytes) {
  DVDFileInfo fi;
  if (!DVDOpen(disc_path.c_str(), &fi)) {
    return false;
  }
  const u32 len = fi.length;
  std::vector<char> buf(len);
  const u32 chunk = 0x100000;
  for (u32 off = 0; off < len; off += chunk) {
    const u32 n = (len - off < chunk) ? (len - off) : chunk;
    if (DVDReadPrio(&fi, buf.data() + off, static_cast<s32>(n),
                    static_cast<s32>(off), 2) < 0) {
      DVDClose(&fi);
      return false;
    }
  }
  DVDClose(&fi);
  FILE* f = std::fopen(out.c_str(), "wb");
  if (!f) {
    return false;
  }
  std::fwrite(buf.data(), 1, len, f);
  std::fclose(f);
  bytes += len;
  return true;
}

// Files of one disc directory whose names pass `want` (not recursive).
template <class F>
void CopyDir(const std::string& dir, const std::string& out, F want, int& files,
             size_t& bytes) {
  DVDDir d;
  if (!DVDOpenDir(dir.c_str(), &d)) {
    return;
  }
  DVDDirEntry e;
  std::vector<std::string> names;
  while (DVDReadDir(&d, &e)) {
    if (!e.isDir && e.name && want(e.name)) {
      names.emplace_back(e.name);
    }
  }
  DVDCloseDir(&d);
  if (!names.empty()) {
    _mkdir(out.c_str());
  }
  for (const std::string& n : names) {
    if (CopyDiscFile(dir + "/" + n, out + "/" + n, bytes)) {
      ++files;
    }
  }
}

}  // namespace

void DevDemoDump() {
  static bool done = false;
  if (done) {
    return;
  }
  done = true;
  const char* root = std::getenv("ZM_DEV_DEMODUMP");
  if (!root || !*root) {
    return;
  }
  const std::string out(root);
  _mkdir(out.c_str());
  _mkdir((out + "/Stage").c_str());
  int files = 0;
  size_t bytes = 0;
  CopyDir(
      "/res/Object", out + "/Object", [](const char*) { return true; }, files,
      bytes);
  DVDDir d;
  std::vector<std::string> stages;
  if (DVDOpenDir("/res/Stage", &d)) {
    DVDDirEntry e;
    while (DVDReadDir(&d, &e)) {
      if (e.isDir && e.name) {
        stages.emplace_back(e.name);
      }
    }
    DVDCloseDir(&d);
  }
  for (const std::string& s : stages) {
    CopyDir(
        "/res/Stage/" + s, out + "/Stage/" + s,
        [](const char* n) {
          return n[0] == 'R' || n[0] == 'r' || n[0] == 'S' || n[0] == 's';
        },
        files, bytes);
  }
  Dev("DEMODUMP: {} files, {} MB, {} stages -> {}", files, bytes >> 20,
      stages.size(), root);
}

}  // namespace zm
