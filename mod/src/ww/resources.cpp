// Wind Waker Link's resources in Twilight Princess: answers his code's requests
// for the "Link" and "LkAnm" archives (by tww's indices) from the files
// converted from the player's Wind Waker HD dump, and stands in for WW's
// "Always" archive (whose indices mean other things in TP).

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>  // NOLINT(build/c++17): STYLE.md exception 7
#include <map>
#include <thread>
#include <unordered_map>
#include <string>
#include <utility>
#include <vector>

#include "mod.hpp"  // before the game headers (fmt)
#include "ww/compat/pre.hpp"
#include "link/hd_link.hpp"

#include "JSystem/JKernel/JKRExpHeap.h"
#include "d/d_resorce.h"
#include "ww/resources.hpp"

namespace ww {
#include "ww/compat/ww_res_tables.gen.hpp"
}  // namespace ww

namespace zm {
namespace {

// WW Link's models besides cl, his item/effect animations and textures (about
// 12 MB on disk for every model; he loads about half of them).
constexpr u32 kHeapSize = 20 * 1024 * 1024;
// His resource heap, a child of HD Link's heap; made by heap() on first use.
JKRExpHeap* g_heap = nullptr;
std::map<int, void*> g_link;         // Link.arc index -> loaded resource
std::map<std::string, void*> g_bti;  // textures by name (ww_res_bti)
// The files read into his heap (load).
std::vector<u8*> g_files;

// Makes a heap the current JKR heap for its scope, then puts the previous one
// back.
struct HeapScope {
  JKRHeap* prev;
  explicit HeapScope(JKRHeap* h) : prev(h->becomeCurrentHeap()) {}
  ~HeapScope() { prev->becomeCurrentHeap(); }
};

// Returns his resource heap, made on first use; null while HD Link has no heap.
JKRExpHeap* heap() {
  if (!g_heap && g_hd_link.heap()) {
    g_heap = JKRExpHeap::create(kHeapSize, g_hd_link.heap(), false);
    mods::log::info("WW Link resource heap: {} MB, HD Link heap {} KB free",
                    kHeapSize >> 20, g_hd_link.heap()->getFreeSize() >> 10);
  }
  return g_heap;
}

// below: from memory once loaded
bool anim_file(const std::string& path, std::vector<u8>& out);

// Reads a converted file into the registry heap (J3D keeps pointing into it).
// rel: the path under the HD cache; *size_out (may be null) gets its size.
// Returns null if it is missing or does not fit.
u8* load(const std::string& rel, size_t* size_out = nullptr) {
  std::vector<u8> file;
  if (!anim_file(hd_cache_dir() + "/" + rel, file)) {
    return nullptr;
  }
  const size_t n = file.size();
  u8* buf = static_cast<u8*>(heap()->alloc(static_cast<u32>(n), 32));
  if (!buf) {
    return nullptr;
  }
  std::memcpy(buf, file.data(), n);
  g_files.push_back(buf);
  if (size_out) {
    *size_out = n;
  }
  return buf;
}

// Returns the row of a generated resource table with tww index `idx`; null if
// there is none.
const ww::ww_res_entry* find(const ww::ww_res_entry* table, size_t n, int idx) {
  for (size_t i = 0; i < n; ++i) {
    if (table[i].idx == idx) {
      return &table[i];
    }
  }
  return nullptr;
}

// 8x8 white I8 BTI: stands in for WW "Always" textures (the lock-on sight
// ball).
ResTIMG* white_bti() {
  static u8 s_bti[0x20 + 64] = {};
  static bool s_init = false;
  if (!s_init) {
    s_bti[0] = 1;                   // GX_TF_I8
    s_bti[3] = 8;                   // width (BE u16 at 2)
    s_bti[5] = 8;                   // height (BE u16 at 4)
    s_bti[0x14] = s_bti[0x15] = 1;  // linear filters
    s_bti[0x18] = 1;                // one image
    s_bti[0x1F] = 0x20;             // image offset
    std::memset(s_bti + 0x20, 0xFF, 64);
    s_init = true;
  }
  return reinterpret_cast<ResTIMG*>(s_bti);
}

// A material animation that updates no material, for the kinds the converter
// does not write yet (sword glow, item effects); his code still finds a valid
// animation to register and step.
template <class T>
T* empty_anim() {
  void* mem = heap()->alloc(sizeof(T), 32);
  return mem ? new (mem) T() : nullptr;
}

// His files (animations, sound timings, swing paths, material anims, item
// models and textures: about 16 MB) are read into memory on a background thread
// when his body is created. WW streamed them from disc on every animation
// change and item; a file open on the game thread can block for seconds on this
// PC (2.2 s inside NtCreateFile loading the bow model, stall dump 2026-10-14),
// so reads come from memory once it is loaded, from disk before.
std::atomic<int> g_anim_state{0};  // 0 not started, 1 loading, 2 loaded
// Fills g_anim_files (ww_anim_preload); joined by ww_res_unload.
std::thread g_anim_thread;
// full path -> contents
std::unordered_map<std::string, std::vector<u8>> g_anim_files;

// The background read: every file under root's preloaded folders into
// g_anim_files. Files that cannot be read are skipped.
void load_anim_files(std::string root) {
  namespace fs = std::filesystem;
  const fs::path base = fs::u8path(root);
  size_t bytes = 0;
  const auto t0 = std::chrono::steady_clock::now();
  for (const char* dir : {"anims", "lkanm_ext", "mat_anims", "models", "bti",
                          "link_anims", "always", "lkd"}) {
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(base / dir, ec);
         !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
      if (!it->is_regular_file(ec)) {
        continue;
      }
      std::vector<u8> data(static_cast<size_t>(it->file_size(ec)));
      if (ec) {
        continue;
      }
      std::FILE* f = std::fopen(it->path().string().c_str(), "rb");
      if (!f) {
        continue;
      }
      data.resize(std::fread(data.data(), 1, data.size(), f));
      std::fclose(f);
      bytes += data.size();
      g_anim_files[root + "/" +
                   fs::relative(it->path(), base, ec).generic_string()] =
          std::move(data);
    }
  }
  const double ms = std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - t0)
                        .count();
  dev("WW anims in memory: {} files, {} KB in {:.0f} ms", g_anim_files.size(),
      bytes / 1024, ms);
}

// One of his animation files: from memory once loaded, else from disk (timed:
// dev trace).
bool anim_file(const std::string& path, std::vector<u8>& out) {
  if (g_anim_state.load() == 2) {
    const auto it = g_anim_files.find(path);
    if (it != g_anim_files.end()) {
      out = it->second;
      return true;
    }
    // not preloaded (a folder outside the preload list, e.g. tele/: the
    // telescope view): read it now
  }
  const auto t0 = std::chrono::steady_clock::now();
  std::FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) {
    return false;
  }
  std::fseek(f, 0, SEEK_END);
  out.resize(static_cast<size_t>(std::ftell(f)));
  std::fseek(f, 0, SEEK_SET);
  out.resize(std::fread(out.data(), 1, out.size(), f));
  std::fclose(f);
  const double ms = std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - t0)
                        .count();
  if (ms > 20.0) {
    dev("SLOW: anim file read {:.0f} ms ({})", ms, path);
  }
  return true;
}

// Whether one of his files exists: in memory once loaded, else on disk.
bool anim_file_exists(const std::string& path) {
  if (g_anim_state.load() == 2) {
    return g_anim_files.count(path) != 0;
  }
  if (std::FILE* f = std::fopen(path.c_str(), "rb")) {
    std::fclose(f);
    return true;
  }
  return false;
}

// Converted HD material color animation for a WW name and type ("brk"/"bpk"):
// HD names them "<name>_<type>" when a model has several kinds, else "<name>".
// Returns its path under the HD cache, or empty if neither file exists.
std::string mat_anim_path(const std::string& name, const std::string& type) {
  for (const std::string& n : {name + "_" + type, name}) {
    const std::string rel = "mat_anims/" + n + "." + type;
    if (anim_file_exists(hd_cache_dir() + "/" + rel)) {
      return rel;
    }
  }
  return {};
}

}  // namespace

// His "Link" and "Always" archive reads by tww index. "Always" gives his rope
// texture or a white stand-in; a "Link" entry loads once from the converted
// files (a null result, remembered, if it is not available).
void* ww_res_get(const char* arc, int idx) {
  // BTI_ROPE: the Grappling Hook's rope (converter v71)
  if (!std::strcmp(arc, "Always") && idx == 0x7E) {
    static void* s_rope = nullptr;
    if (!s_rope && heap()) {
      HeapScope scope(heap());
      s_rope = load("bti/rope.bti");
    }
    if (s_rope) {
      return s_rope;
    }
  }
  if (!std::strcmp(arc, "Always")) {
    return white_bti();
  }
  auto it = g_link.find(idx);
  if (it != g_link.end()) {
    return it->second;
  }
  const auto* e = find(ww::kWwRes_LINK, std::size(ww::kWwRes_LINK), idx);
  void* res = nullptr;
  if (e && !heap()) {
    mods::log::error("WW Link resources: no heap");
  } else if (e) {
    HeapScope scope(heap());
    const std::string type = e->type, name = e->name;
    if (name == "cl" && g_hd_link.model_data()) {
      // already set up for TP's renderer (see HdLink::load)
      res = g_hd_link.model_data();
    } else if (type == "bdl" || type == "bmd") {
      if (u8* data = load("models/" + name + ".bmd")) {
        res = dRes_info_c::loaderBasicBmd('BMDR', data);
      }
    } else if (type == "bck") {
      if (u8* data = load("link_anims/" + name + ".bck")) {
        res = J3DAnmLoaderDataBase::load(data);
      }
    } else if (type == "bti") {
      res = load("bti/" + name + ".bti");
    } else if ((type == "brk" || type == "bpk" || type == "btk" ||
                type == "btp") &&
               !mat_anim_path(name, type).empty()) {
      if (u8* data = load(mat_anim_path(name, type))) {
        res = J3DAnmLoaderDataBase::load(data);
      }
    } else if (type == "brk") {
      res = empty_anim<J3DAnmTevRegKey>();  // no converted animation
    } else if (type == "btk") {
      res = empty_anim<J3DAnmTextureSRTKey>();
    } else if (type == "btp") {
      res = empty_anim<J3DAnmTexPattern>();
    } else if (type == "bpk") {
      res = empty_anim<J3DAnmColorKey>();
    }
    if (!res) {
      mods::log::warn("WW Link resource {} '{}' ({}) not available", idx, name,
                      type);
    }
  } else {
    mods::log::warn("WW Link resource index {} unknown", idx);
  }
  g_link[idx] = res;
  return res;
}

// A token that stands for WW's LkAnm archive (never read as an archive): his
// JKRReadIdxResource calls with it go to ww_read_idx.
JKRArchive* ww_anm_archive() {
  static char s_token;
  return reinterpret_cast<JKRArchive*>(&s_token);
}

// LkAnm reads by index into his animation buffers.
u32 ww_read_idx(void* buf, u32 buf_size, u32 idx) {
  const auto* e = find(ww::kWwRes_LKANM, std::size(ww::kWwRes_LKANM),
                       static_cast<int>(idx));
  // sword swing path (sword blur)
  const bool is_pos = e && std::strcmp(e->type, "pos") == 0;
  const bool is_mat =
      e &&
      (std::strcmp(e->type, "brk") == 0 || std::strcmp(e->type, "bpk") == 0 ||
       std::strcmp(e->type, "btk") == 0 || std::strcmp(e->type, "btp") == 0);
  const std::string mat_path =
      is_mat ? mat_anim_path(e->name, e->type) : std::string();
  if (!e || (!is_pos && !(is_mat && !mat_path.empty()) &&
             std::strcmp(e->type, "bck") != 0)) {
    dev("anim read idx {:#x}: {} not loaded", idx,
        e ? e->type : "unknown index");
    return 0;
  }
  const std::string path =
      is_pos   ? hd_cache_dir() + "/lkanm_ext/" + e->name + ".pos"
      : is_mat ? hd_cache_dir() + "/" + mat_path
               : hd_cache_dir() + "/anims/" + e->name + ".bck";
  std::vector<u8> file;
  if (!anim_file(path, file)) {
    mods::log::warn("WW Link animation '{}' missing", e->name);
    dev("anim read idx {:#x} '{}': MISSING", idx, e->name);
    return 0;
  }
  const size_t n = file.size();
  u32 got = 0;
  if (n <= buf_size) {
    std::memcpy(buf, file.data(), n);
    got = static_cast<u32>(n);
  } else {
    mods::log::error("WW Link animation '{}' is {} bytes, buffer {}", e->name,
                     n, buf_size);
  }
  if (!is_pos && !is_mat && got >= 0x20) {
    // Wind Waker's own bcks carry the animation's sound timings (.bas,
    // JAIAnimeSoundData) after the blocks, at the header's SE offset (tww
    // daPy_lk_c::setSeAnime); HD keeps them apart in LkAnm.
    auto* w = static_cast<u8*>(buf);
    auto put32 = [&](u32 at, u32 v) {
      w[at] = static_cast<u8>(v >> 24), w[at + 1] = static_cast<u8>(v >> 16),
      w[at + 2] = static_cast<u8>(v >> 8), w[at + 3] = static_cast<u8>(v);
    };
    put32(0x1C, 0xFFFFFFFF);
    if (std::vector<u8> bas;
        anim_file(hd_cache_dir() + "/lkanm_ext/" + e->name + ".bas", bas)) {
      const u32 at = (got + 0x1F) & ~0x1Fu;
      const u32 n2 = static_cast<u32>(std::min<size_t>(bas.size(), 0x200));
      if (n2 >= 8 && at + n2 <= buf_size) {
        std::memset(w + got, 0, at - got);
        std::memcpy(w + at, bas.data(), n2);
        put32(0x1C, at);
        // file size: setSeAnime copies size - offset bytes
        put32(0x08, at + n2);
        got = at + n2;
      } else {
        dev("anim '{}': sound timings don't fit ({} + {} > {})", e->name, at,
            n2, buf_size);
      }
    }
  }
  if (is_pos && got) {
    // Raw GameCube data (Vec pairs, big-endian floats): the PC reads native
    // little-endian.
    auto* w = static_cast<u8*>(buf);
    for (u32 i = 0; i + 4 <= got; i += 4) {
      std::swap(w[i], w[i + 3]);
      std::swap(w[i + 1], w[i + 2]);
    }
  }
  if ((std::strcmp(e->type, "btp") && std::strcmp(e->type, "btk")) || !got) {
    // (face btp/btk reads come with every expression change and glance: only
    // failures)
    dev("anim read idx {:#x} '{}': {} bytes into {} -> {}", idx, e->name, n,
        buf_size, got ? "ok" : "TOO BIG");
  }
  return got;
}

// With his body: his animation files load into memory in the background (called
// every frame; once).
void ww_anim_preload() {
  int expected = 0;
  if (g_anim_state.compare_exchange_strong(expected, 1)) {
    g_anim_thread = std::thread([root = hd_cache_dir()] {
      load_anim_files(root);
      g_anim_state.store(2);
    });
  }
}

// Textures his code reads from the game binary on GameCube (the hookshot
// chain): HD keeps them in ProgramTexture.szs; the converter writes them to
// bti/
void* ww_res_bti(const char* name) {
  auto it = g_bti.find(name);
  if (it != g_bti.end()) {
    return it->second;
  }
  void* res = nullptr;
  if (heap()) {
    HeapScope scope(heap());
    res = load(std::string("bti/") + name + ".bti");
  }
  if (!res) {
    mods::log::warn("WW Link texture '{}' not available", name);
  }
  g_bti[name] = res;
  return res;
}

// A converted file (path under the HD cache, e.g. "always/yj_in.bck") read into
// his resource heap, and that heap (for J3D objects built on it): the Z-target
// arrow (ww/ww_attention.cpp)
u8* ww_res_load(const std::string& rel) {
  if (!heap()) {
    return nullptr;
  }
  HeapScope scope(heap());
  return load(rel);
}
JKRHeap* ww_res_heap() { return heap(); }
// dev: an LkAnm bck's index by its converted name (ZM_DEV_ANIM pose
// comparisons); -1 = none
int ww_res_lkanm_bck(const char* name) {
  for (const auto& e : ww::kWwRes_LKANM) {
    if (!std::strcmp(e.type, "bck") && !std::strcmp(e.name, name)) {
      return e.idx;
    }
  }
  return -1;
}

void ww_res_unload() {
  if (g_anim_thread.joinable()) {
    g_anim_thread.join();
  }
  g_link.clear();
  g_bti.clear();
  g_files.clear();
  if (g_heap) {
    g_heap->destroy();
    g_heap = nullptr;
  }
}

}  // namespace zm
