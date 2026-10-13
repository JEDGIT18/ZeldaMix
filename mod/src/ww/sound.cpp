// Wind Waker Link's sounds, played natively through TP's audio engine (JAudio2) from Wind Waker HD's own
// waves (extracted into the HD cache by hd/convert.cpp). Each WW sound effect is a note on one of WW's
// instruments; TP's channels play WW's ADPCM directly from memory (JASChannel::mAramBaseAddress).
// Prototype: the sword swing.

#include "mod.hpp"  // before the game headers (fmt)

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

#include "JSystem/JAudio2/JASAiCtrl.h"
#include "JSystem/JAudio2/JASBank.h"
#include "JSystem/JAudio2/JASBasicInst.h"
#include "JSystem/JAudio2/JASChannel.h"
#include "JSystem/JAudio2/JASCmdStack.h"
#include "JSystem/JAudio2/JASOscillator.h"
#include "d/d_com_inf_game.h"

namespace zm {
namespace {

struct WwWave {
    JASWaveInfo info;
    std::vector<u8> data;
    bool loaded = false;
    bool failed = false;
};

// "ZMWV" (hd/convert.cpp extract_ww_wave): format, base key, rate, sample count, loop, then raw samples.
bool load_wave(WwWave& w, const char* name) {
    if (w.loaded) return true;
    if (w.failed) return false;
    w.failed = true;
    const std::string path = hd_cache_dir() + "/sound/" + name;
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) {
        mods::log::warn("WW sound: {} missing", path);
        return false;
    }
    u8 h[0x20];
    if (std::fread(h, 1, sizeof(h), f) != sizeof(h) || std::memcmp(h, "ZMWV", 4) != 0) {
        std::fclose(f);
        return false;
    }
    auto be32 = [&](int o) { return u32(h[o]) << 24 | u32(h[o + 1]) << 16 | u32(h[o + 2]) << 8 | u32(h[o + 3]); };
    w.info.mWaveFormat = h[4];
    w.info.mBaseKey = h[5];
    const u32 rateBits = be32(8);
    std::memcpy(&w.info.mSampleRate, &rateBits, 4);
    w.info.mSampleCount = int(be32(0xC));
    w.info.mLoopFlag = be32(0x10) ? 1 : 0;
    w.info.mLoopStartSample = be32(0x14);
    w.info.mLoopEndSample = int(be32(0x18));
    const u32 size = be32(0x1C);
    w.info.mOffsetStart = 0;
    w.info.mOffsetLength = int(size);
    w.info.mpLast = 0;
    w.info.mpPenult = 0;
    w.data.resize(size);
    const bool ok = std::fread(w.data.data(), 1, size, f) == size;
    std::fclose(f);
    if (!ok) return false;
    w.failed = false;
    w.loaded = true;
    ::zm::dev("WW sound {}: format {} key {} rate {:.0f} samples {}", name, int(w.info.mWaveFormat),
        int(w.info.mBaseKey), w.info.mSampleRate, w.info.mSampleCount);
    return true;
}

// WW waves as a TP wave bank of their own (bank ID 0xF0, outside TP's two): handles point straight at the
// ADPCM in memory (JASChannel::mAramBaseAddress), so TP's mixer plays Wind Waker's samples.
class WwWaveHandle : public JASWaveHandle {
public:
    const WwWave* wave = nullptr;
    const JASWaveInfo* getWaveInfo() const override { return wave ? &wave->info : nullptr; }
    intptr_t getWavePtr() const override { return 0; }
    void const* getAramBaseAddress() const override { return wave ? wave->data.data() : nullptr; }
};
constexpr int kMaxWaves = 64;
WwWaveHandle g_handles[kMaxWaves];

class WwWaveBank : public JASWaveBank {
public:
    WwWaveBank() : JASWaveBank(0xF0) {}
    JASWaveHandle* getWaveHandle(u32 i) const override {
        return i < kMaxWaves && g_handles[i].wave ? const_cast<WwWaveHandle*>(&g_handles[i]) : nullptr;
    }
    JASWaveArc* getWaveArc(u32) override { return nullptr; }
    u32 getArcCount() const override { return 0; }
};
WwWaveBank g_waveBank;

// The note being started (audio thread): the bank hands its volume and pan to TP's noteOn.
struct NoteParams {
    f32 volume = 1.0f;
    f32 pan = 0.5f;
};
NoteParams g_current;

// One "instrument" per WW wave (program = wave slot), with a plain envelope as JASBank::noteOnOsc's.
class WwBank : public JASBank {
public:
    WwBank() { assignWaveBank(&g_waveBank); }
    bool getInstParam(int program, int, int, JASInstParam* p) const override {
        static const JASOscillator::Point kRelease[2] = {{0x0001, 0x000A, 0x0000}, {0x000F, 0x0000, 0x0000}};
        static const JASOscillator::Data kEnv = {0, 1.0f, nullptr, kRelease, 1.0f, 0.0f};
        static JASOscillator::Data* kOscs[1] = {const_cast<JASOscillator::Data*>(&kEnv)};
        p->init();
        p->mVolume = g_current.volume;
        p->mPan = g_current.pan;
        p->mWaveId = u16(program);
        p->mChannelType = CHANNEL_WAVE;
        p->mOscillators = kOscs;
        p->mOscillatorCount = 1;
        return true;
    }
    u32 getType() const override { return 0x5A4D5757; }  // 'ZMWW'
};
WwBank g_bank;

// A note waiting for TP's audio thread (JASPortCmd runs it there, as TP's own sound commands do).
struct PendingNote : JASPortArgs {
    JASPortCmd cmd{{&cmd}, nullptr, nullptr};  // JSULink needs its own object
    int slot = 0;
    u8 key = 60;
    u8 velocity = 127;
    f32 volume = 1.0f;
    f32 pan = 0.5f;
    bool busy = false;
};
PendingNote g_notes[16];

void start_note(JASPortArgs* args) {
    PendingNote* n = static_cast<PendingNote*>(args);
    g_current.volume = n->volume;
    g_current.pan = n->pan;
    JASBank::noteOn(&g_bank, n->slot, n->key, n->velocity, 0x7F, nullptr, nullptr);  // TP builds the channel
    n->busy = false;
}

// Volume and pan from the camera: TP's view matrix puts the position in camera space.
void place(const Vec* pos, f32& volume, f32& pan) {
    volume = 1.0f;
    pan = 0.5f;
    view_class* view = ::dComIfGd_getView();
    if (!pos || !view) return;
    Vec p;
    MTXMultVec(view->viewMtx, pos, &p);
    const f32 dist = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
    volume = std::clamp(1.0f - (dist - 300.0f) / 3000.0f, 0.0f, 1.0f);
    pan = std::clamp(0.5f + 0.5f * p.x / std::max(dist, 1.0f), 0.0f, 1.0f);
}

}  // namespace

// One Wind Waker sound effect (WW sound ID): its note, from WW's sound-effect sequence
// (JaiSeq.bdt entry 5, decoded with _cache/ww_bms.py / ww_ibnk.py; sheets/sounds.json later).
void ww_sound_play(u32 wwSe, const Vec* pos) {
    {  // dev: every WW sound request, first time per ID
        static std::vector<u32> s_seen;
        if (std::find(s_seen.begin(), s_seen.end(), wwSe) == s_seen.end()) {
            s_seen.push_back(wwSe);
            ::zm::dev("WW sound request {:#x}", wwSe);
        }
    }
    static WwWave s_swing;
    static std::mt19937 s_rng(1);
    int slot = -1;
    u8 key = 60, velocity = 127;
    switch (wwSe) {
    case 0x2800:  // JA_SE_LK_SW_KAZEKIRI_S: bank 0x81 program 1 -> LinkMotion wave 0x54, key 47..49, velocity 120
        if (!load_wave(s_swing, "81_0054.zmwv")) return;
        slot = 0;
        g_handles[slot].wave = &s_swing;
        key = u8(47 + s_rng() % 3);
        velocity = 120;
        break;
    default:
        return;
    }
    for (PendingNote& n : g_notes) {
        if (n.busy) continue;
        n.busy = true;
        n.slot = slot;
        n.key = key;
        n.velocity = velocity;
        place(pos, n.volume, n.pan);
        if (!n.cmd.setPortCmd(start_note, &n) || !n.cmd.addPortCmdOnce()) {
            n.busy = false;
            return;
        }
        ::zm::dev("WW sound {:#x}: key {} vol {:.2f} pan {:.2f}", wwSe, int(key), n.volume, n.pan);
        return;
    }
}

}  // namespace zm
