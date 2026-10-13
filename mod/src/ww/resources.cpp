// Wind Waker Link's resources in Twilight Princess: answers his code's requests for the "Link" and
// "LkAnm" archives (by tww's indices) from the files converted from the player's Wind Waker HD dump,
// and stands in for WW's "Always" archive (whose indices mean other things in TP).

#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "mod.hpp"  // before the game headers (fmt)
#include "ww/compat/pre.hpp"
#include "link/hd_link.hpp"

#include "JSystem/JKernel/JKRExpHeap.h"
#include "d/d_resorce.h"

namespace ww {
#include "ww/compat/ww_res_tables.gen.hpp"
}

namespace zm {
namespace {

// WW Link's models besides cl, his item/effect animations and textures (about 12 MB on disk for
// every model; he loads about half of them).
constexpr u32 kHeapSize = 20 * 1024 * 1024;
JKRExpHeap* g_heap = nullptr;
std::map<int, void*> g_link;  // Link.arc index -> loaded resource
std::vector<u8*> g_files;

struct HeapScope {
    JKRHeap* prev;
    explicit HeapScope(JKRHeap* h) : prev(h->becomeCurrentHeap()) {}
    ~HeapScope() { prev->becomeCurrentHeap(); }
};

JKRExpHeap* heap() {
    if (!g_heap && g_hdLink.heap()) {
        g_heap = JKRExpHeap::create(kHeapSize, g_hdLink.heap(), false);
        mods::log::info("WW Link resource heap: {} MB, HD Link heap {} KB free", kHeapSize >> 20,
            g_hdLink.heap()->getFreeSize() >> 10);
    }
    return g_heap;
}

// Reads a converted file into the registry heap (J3D keeps pointing into it).
u8* load(const std::string& rel, size_t* sizeOut = nullptr) {
    const std::string path = hd_cache_dir() + "/" + rel;
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return nullptr;
    std::fseek(f, 0, SEEK_END);
    const long n = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    u8* buf = static_cast<u8*>(heap()->alloc(u32(n), 32));
    if (buf && std::fread(buf, 1, size_t(n), f) != size_t(n)) buf = nullptr;
    std::fclose(f);
    if (buf) {
        g_files.push_back(buf);
        if (sizeOut) *sizeOut = size_t(n);
    }
    return buf;
}

const ww::ww_res_entry* find(const ww::ww_res_entry* table, size_t n, int idx) {
    for (size_t i = 0; i < n; i++) {
        if (table[i].idx == idx) return &table[i];
    }
    return nullptr;
}

// 8x8 white I8 BTI: stands in for WW "Always" textures (the lock-on sight ball).
ResTIMG* white_bti() {
    static u8 s_bti[0x20 + 64] = {};
    static bool s_init = false;
    if (!s_init) {
        s_bti[0] = 1;  // GX_TF_I8
        s_bti[3] = 8;  // width (BE u16 at 2)
        s_bti[5] = 8;  // height (BE u16 at 4)
        s_bti[0x14] = s_bti[0x15] = 1;  // linear filters
        s_bti[0x18] = 1;                // one image
        s_bti[0x1F] = 0x20;             // image offset
        std::memset(s_bti + 0x20, 0xFF, 64);
        s_init = true;
    }
    return reinterpret_cast<ResTIMG*>(s_bti);
}

// A material animation that updates no material, for the kinds the converter does not write yet
// (sword glow, item effects); his code still finds a valid animation to register and step.
template <class T>
T* empty_anim() {
    void* mem = heap()->alloc(sizeof(T), 32);
    return mem ? new (mem) T() : nullptr;
}

// Converted HD material color animation for a WW name and type ("brk"/"bpk"): HD names them
// "<name>_<type>" when a model has several kinds, else "<name>".
std::string mat_anim_path(const std::string& name, const std::string& type) {
    for (const std::string& n : {name + "_" + type, name}) {
        const std::string rel = "mat_anims/" + n + "." + type;
        if (std::FILE* f = std::fopen((hd_cache_dir() + "/" + rel).c_str(), "rb")) {
            std::fclose(f);
            return rel;
        }
    }
    return {};
}

}  // namespace

void* ww_res_get(const char* arc, int idx) {
    if (!std::strcmp(arc, "Always")) return white_bti();
    auto it = g_link.find(idx);
    if (it != g_link.end()) return it->second;
    const auto* e = find(ww::kWwRes_LINK, std::size(ww::kWwRes_LINK), idx);
    void* res = nullptr;
    if (e && !heap()) {
        mods::log::error("WW Link resources: no heap");
    } else if (e) {
        HeapScope scope(heap());
        const std::string type = e->type, name = e->name;
        if (name == "cl" && g_hdLink.model_data()) {
            res = g_hdLink.model_data();  // already set up for TP's renderer (see HdLink::load)
        } else if (type == "bdl" || type == "bmd") {
            if (u8* data = load("models/" + name + ".bmd")) res = dRes_info_c::loaderBasicBmd('BMDR', data);
        } else if (type == "bck") {
            if (u8* data = load("link_anims/" + name + ".bck")) res = J3DAnmLoaderDataBase::load(data);
        } else if (type == "bti") {
            res = load("bti/" + name + ".bti");
        } else if ((type == "brk" || type == "bpk" || type == "btk" || type == "btp") && !mat_anim_path(name, type).empty()) {
            if (u8* data = load(mat_anim_path(name, type))) res = J3DAnmLoaderDataBase::load(data);
        } else if (type == "brk") {
            res = empty_anim<J3DAnmTevRegKey>();  // no converted animation
        } else if (type == "btk") {
            res = empty_anim<J3DAnmTextureSRTKey>();
        } else if (type == "btp") {
            res = empty_anim<J3DAnmTexPattern>();
        } else if (type == "bpk") {
            res = empty_anim<J3DAnmColorKey>();
        }
        if (!res) mods::log::warn("WW Link resource {} '{}' ({}) not available", idx, name, type);
    } else {
        mods::log::warn("WW Link resource index {} unknown", idx);
    }
    g_link[idx] = res;
    return res;
}

JKRArchive* ww_anm_archive() {
    static char s_token;
    return reinterpret_cast<JKRArchive*>(&s_token);
}

// LkAnm reads by index into his animation buffers.
u32 ww_read_idx(void* buf, u32 bufSize, u32 idx) {
    const auto* e = find(ww::kWwRes_LKANM, std::size(ww::kWwRes_LKANM), int(idx));
    const bool isPos = e && std::strcmp(e->type, "pos") == 0;  // sword swing path (sword blur)
    const bool isMat = e && (std::strcmp(e->type, "brk") == 0 || std::strcmp(e->type, "bpk") == 0 ||
                             std::strcmp(e->type, "btk") == 0 || std::strcmp(e->type, "btp") == 0);
    const std::string matPath = isMat ? mat_anim_path(e->name, e->type) : std::string();
    if (!e || (!isPos && !(isMat && !matPath.empty()) && std::strcmp(e->type, "bck") != 0)) {
        dev("anim read idx {:#x}: {} not loaded", idx, e ? e->type : "unknown index");
        return 0;
    }
    const std::string path = isPos   ? hd_cache_dir() + "/lkanm_ext/" + e->name + ".pos"
                             : isMat ? hd_cache_dir() + "/" + matPath
                                     : hd_cache_dir() + "/anims/" + e->name + ".bck";
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) {
        mods::log::warn("WW Link animation '{}' missing", e->name);
        dev("anim read idx {:#x} '{}': MISSING", idx, e->name);
        return 0;
    }
    std::fseek(f, 0, SEEK_END);
    const long n = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    u32 got = 0;
    if (u32(n) <= bufSize) {
        got = u32(std::fread(buf, 1, size_t(n), f));
    } else {
        mods::log::error("WW Link animation '{}' is {} bytes, buffer {}", e->name, n, bufSize);
    }
    if (!isPos && !isMat && got >= 0x20) {
        // Wind Waker's own bcks carry the animation's sound timings (.bas, JAIAnimeSoundData) after the
        // blocks, at the header's SE offset (tww daPy_lk_c::setSeAnime); HD keeps them apart in LkAnm.
        auto* w = static_cast<u8*>(buf);
        auto put32 = [&](u32 at, u32 v) {
            w[at] = u8(v >> 24), w[at + 1] = u8(v >> 16), w[at + 2] = u8(v >> 8), w[at + 3] = u8(v);
        };
        put32(0x1C, 0xFFFFFFFF);
        if (std::FILE* bf = std::fopen((hd_cache_dir() + "/lkanm_ext/" + e->name + ".bas").c_str(), "rb")) {
            const u32 at = (got + 0x1F) & ~0x1Fu;
            u8 bas[0x200];
            const u32 n2 = u32(std::fread(bas, 1, sizeof(bas), bf));
            std::fclose(bf);
            if (n2 >= 8 && at + n2 <= bufSize) {
                std::memset(w + got, 0, at - got);
                std::memcpy(w + at, bas, n2);
                put32(0x1C, at);
                put32(0x08, at + n2);  // file size: setSeAnime copies size - offset bytes
                got = at + n2;
            } else {
                dev("anim '{}': sound timings don't fit ({} + {} > {})", e->name, at, n2, bufSize);
            }
        }
    }
    if (isPos && got) {
        // Raw GameCube data (Vec pairs, big-endian floats): the PC reads native little-endian.
        auto* w = static_cast<u8*>(buf);
        for (u32 i = 0; i + 4 <= got; i += 4) {
            std::swap(w[i], w[i + 3]);
            std::swap(w[i + 1], w[i + 2]);
        }
    }
    if ((std::strcmp(e->type, "btp") && std::strcmp(e->type, "btk")) || !got) {
        // (face btp/btk reads come with every expression change and glance: only failures)
        dev("anim read idx {:#x} '{}': {} bytes into {} -> {}", idx, e->name, n, bufSize, got ? "ok" : "TOO BIG");
    }
    std::fclose(f);
    return got;
}

void ww_res_unload() {
    g_link.clear();
    g_files.clear();
    if (g_heap) {
        g_heap->destroy();
        g_heap = nullptr;
    }
}

}  // namespace zm
