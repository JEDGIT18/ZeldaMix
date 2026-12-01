// Wind Waker Link's sounds, played natively through TP's audio engine (JAudio2)
// from Wind Waker HD's own sound data (copied into the HD cache by
// wwhd_converter/convert.cc CopyWwAudio): WW's sound table and instrument banks
// (JaiInit.aaf), its sound-effect sequence (se.bms) and wave archives (*.aw).
//
// Each WW sound effect is a small program in the sound-effect sequence. This
// file runs those programs itself, the way JAudio v1's track interpreter does
// (tww JASSeqParser / JASTrack semantics): registers, ports, child tracks,
// waits, timed and held notes, volume/pitch/pan parameters. Notes resolve
// through WW's instrument banks to WW's waves, and TP's own JASBank::noteOn
// builds the channel that plays them (JASChannel::mAramBaseAddress plays ADPCM
// straight from memory). The interpreter runs on TP's audio thread as a port
// command; the game thread only adds and stops sounds.

#include "mod.h"  // before the game headers (fmt)

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#include "JSystem/JAudio2/JASAiCtrl.h"
#include "JSystem/JAudio2/JASBank.h"
#include "JSystem/JAudio2/JASBasicInst.h"
#include "JSystem/JAudio2/JASChannel.h"
#include "JSystem/JAudio2/JASCmdStack.h"
#include "JSystem/JAudio2/JASOscillator.h"
#include "d/d_com_inf_game.h"
#include "generated/sheets.gen.h"
#include "ww_link/audio/sound.h"

namespace zm {
namespace {

using Clock = std::chrono::steady_clock;

// Big-endian reads of WW's data (u32, u16, 24 bits, f32).
u32 Rd32(const u8* p) {
  return static_cast<u32>(p[0]) << 24 | static_cast<u32>(p[1]) << 16 |
         static_cast<u32>(p[2]) << 8 | p[3];
}
u16 Rd16(const u8* p) { return static_cast<u16>(p[0] << 8 | p[1]); }
u32 Rd24(const u8* p) {
  return static_cast<u32>(p[0]) << 16 | static_cast<u32>(p[1]) << 8 | p[2];
}
f32 Rdf(const u8* p) {
  const u32 b = Rd32(p);
  f32 f;
  std::memcpy(&f, &b, 4);
  return f;
}

// JAudio v1's random generator (tww JASystem::Player::getRandomS32), so
// variations follow WW's.
u32 WwRand() {
  static u32 s0 = 0x1000, s1 = 0x5555;
  const u32 r = s1 * static_cast<u32>(-0x6789ABCE) + 1 +
                static_cast<u32>(static_cast<s32>(s0 * 0x13579BDEu) >> 4);
  s0 = s1;
  s1 = r;
  return r;
}
// A WwRand value in [0, 1).
f32 WwRand01() {
  return static_cast<f32>(WwRand() >> 8) / static_cast<f32>(1 << 24);
}

// ---- WW sound data ----

// One WW wave: TP's wave info for it and its samples (in SoundData::aw).
struct Wave {
  JASWaveInfo info;
  const u8* samples = nullptr;
};

// WW's sound data as LoadDataNow reads it from the HD cache.
struct SoundData {
  bool tried = false, ok = false;
  std::vector<u8> aaf, seq;           // JaiInit.aaf, se.bms
  std::vector<u8> bdt;                // every WW sequence (JaiSeq.bdt): music
  std::map<u32, std::vector<u8>> aw;  // wave archive bytes by wave-system ID
  u32 table = 0;                      // sound table (aaf chunk 1)
  // instrument bank offset by virtual bank ID
  std::unordered_map<u32, u32> ibnk;
  // wave ID (system << 16 | wave) -> wave slot
  std::unordered_map<u32, u16> slot_of;
  std::vector<Wave> waves;  // by wave slot
  u32 dispatch[16] = {};  // per category: `call table T [port 4]` table offset
  // by IBNK osc offset
  std::unordered_map<u32, std::unique_ptr<JASOscillator::Data>> oscs;
};
// Filled by the loader thread, used once g_load_state is 2 (BankOsc adds to
// `oscs` later, on the audio thread).
SoundData g_data;

// Returns a file's bytes; empty if it is missing or cannot be read.
std::vector<u8> ReadAll(const std::string& path) {
  std::vector<u8> b;
  std::FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) {
    return b;
  }
  std::fseek(f, 0, SEEK_END);
  const long n = std::ftell(f);  // NOLINT(runtime/int): std::ftell's type
  std::fseek(f, 0, SEEK_SET);
  b.resize(static_cast<size_t>(n > 0 ? n : 0));
  if (!b.empty() && std::fread(b.data(), 1, b.size(), f) != b.size()) {
    b.clear();
  }
  std::fclose(f);
  return b;
}

// The sound-effect sequence's root opens one voice track per category (4 each);
// every category's voice code dispatches a sound with `call table T [r]` on the
// sound's offset (port 4).
void FindDispatch(SoundData& d) {
  const auto& s = d.seq;
  std::vector<u32> roots;
  for (size_t p = 0; p + 5 <= std::min<size_t>(s.size(), 0x20); ++p) {
    if (s[p] == 0xC1 && s[p + 1] < 16) {
      roots.push_back(Rd24(&s[p + 2]));
      p += 4;
    }
  }
  for (size_t r = 0; r < roots.size() && r < 2; ++r) {
    size_t p = roots[r];
    if (p + 5 > s.size() || s[p] != 0xC4) {
      continue;
    }
    p += 5;  // call (register setup)
    for (int i = 0; i < 16 && p + 5 <= s.size() && s[p] == 0xC1; ++i, p += 5) {
      if (i % 4 != 0) {
        continue;
      }
      const u32 code = Rd24(&s[p + 2]);
      for (size_t q = code; q + 6 <= std::min<size_t>(s.size(), code + 0x200);
           ++q) {
        if (s[q] == 0xC4 && s[q + 1] == 0xC0) {
          d.dispatch[r * 4 + i / 4] = Rd24(&s[q + 3]);
          break;
        }
      }
    }
  }
}

// Reads and indexes WW's sound data, once: banks, wave archives and their
// waves, the dispatch tables. Returns whether it is usable.
bool LoadDataNow() {
  SoundData& d = g_data;
  if (d.tried) {
    return d.ok;
  }
  d.tried = true;
  const std::string dir = HdCacheDir() + "/sound/";
  d.aaf = ReadAll(dir + "JaiInit.aaf");
  d.seq = ReadAll(dir + "se.bms");
  d.bdt = ReadAll(dir + "JaiSeq.bdt");
  if (d.aaf.size() < 0x100 || d.seq.size() < 0x100) {
    mods::log::warn("WW sounds: {}JaiInit.aaf / se.bms missing (reconvert)",
                    dir);
    return false;
  }
  const u8* a = d.aaf.data();
  size_t pos = 0;
  for (;;) {
    const u32 type = Rd32(a + pos);
    pos += 4;
    if (type == 0) {
      break;
    }
    if (type != 2 && type != 3) {
      if (type == 1) {
        d.table = Rd32(a + pos);
      }
      pos += 12;
      continue;
    }
    for (; Rd32(a + pos) != 0; pos += 12) {
      const u32 off = Rd32(a + pos);
      const u32 id = Rd32(a + off + 8);
      if (type == 2) {
        d.ibnk[id] = off;
        continue;
      }
      // wave system: one archive (Wind Waker), its waves and their IDs (control
      // table "C-DF")
      const u32 winf = off + Rd32(a + off + 0x10),
                wbct = off + Rd32(a + off + 0x14);
      const u32 arc = off + Rd32(a + winf + 8);
      const std::string aw_name(reinterpret_cast<const char*>(a + arc));
      std::vector<u8> aw = ReadAll(dir + aw_name);
      if (aw.empty()) {
        continue;  // not one of Link's (convert.cc copies those)
      }
      auto& stored = d.aw[id] = std::move(aw);
      const u32 ctrl = off + Rd32(a + off + Rd32(a + wbct + 0xC) + 0xC);
      const u32 count = Rd32(a + arc + 0x70);
      for (u32 w = 0; w < count; ++w) {
        const u8* wv = a + off + Rd32(a + arc + 0x74 + 4 * w);
        const u32 start = Rd32(wv + 8), length = Rd32(wv + 0xC);
        if (static_cast<size_t>(start) + length > stored.size()) {
          continue;
        }
        Wave wave;
        wave.info.mWaveFormat = wv[1];
        wave.info.mBaseKey = wv[2];
        wave.info.mSampleRate = Rdf(wv + 4);
        wave.info.mOffsetStart = 0;
        wave.info.mOffsetLength = static_cast<int>(length);
        wave.info.mLoopFlag = Rd32(wv + 0x10) ? 0xFF : 0;
        wave.info.mLoopStartSample = Rd32(wv + 0x14);
        wave.info.mLoopEndSample = static_cast<int>(Rd32(wv + 0x18));
        wave.info.mSampleCount = static_cast<int>(Rd32(wv + 0x1C));
        wave.info.mpLast = static_cast<s16>(Rd16(wv + 0x20));
        wave.info.mpPenult = static_cast<s16>(Rd16(wv + 0x22));
        wave.samples = stored.data() + start;
        const u16 wave_id = Rd16(a + off + Rd32(a + ctrl + 8 + 4 * w) + 2);
        d.slot_of[id << 16 | wave_id] = static_cast<u16>(d.waves.size());
        d.waves.push_back(wave);
      }
    }
    pos += 4;
  }
  FindDispatch(d);
  d.ok = d.table != 0 && !d.waves.empty() && d.dispatch[2] != 0;
  ::zm::Dev(
      "WW sounds: {} waves in {} archives, {} banks, dispatch cat1 {:#x} cat2 {:#x} cat3 {:#x} -> {}",
      d.waves.size(), d.aw.size(), d.ibnk.size(), d.dispatch[1], d.dispatch[2],
      d.dispatch[3], d.ok ? "ok" : "FAILED");
  return d.ok;
}

// The sound data (Link's wave archives, ~100 ms of reading and parsing) loads
// on a background thread, started when his body is created: loaded on the first
// sound instead, it stalled that frame (his first sword draw). It touches no
// game state. A sound asked for before it is done is skipped.
std::atomic<int> g_load_state{0};  // 0 not started, 1 loading, 2 done

// Starts the loader thread, the first time only.
void StartLoading() {
  int expected = 0;
  if (g_load_state.compare_exchange_strong(expected, 1)) {
    std::thread([] {
      LoadDataNow();
      g_load_state.store(2);
    }).detach();
  }
}

// Returns whether the sound data is loaded and usable; until then starts the
// loading (if not started) and returns false.
bool LoadData() {
  if (g_load_state.load() == 2) {
    return g_data.ok;
  }
  StartLoading();
  return false;
}

// ---- TP side: WW's waves as a wave bank, WW's resolved instruments as a bank
// ----

// One WW wave as TP's wave handle: TP's channel plays its samples from memory.
class WwWaveHandle : public JASWaveHandle {
 public:
  const Wave* wave_ = nullptr;
  const JASWaveInfo* getWaveInfo() const override {
    return wave_ ? &wave_->info : nullptr;
  }
  intptr_t getWavePtr() const override { return 0; }
  void const* getAramBaseAddress() const override {
    return wave_ ? wave_->samples : nullptr;
  }
};
// One per WW wave, by wave slot (made by EnsureRunning).
std::vector<WwWaveHandle> g_handles;

// TP's wave bank over g_handles (wave id = wave slot).
class WwWaveBank : public JASWaveBank {
 public:
  WwWaveBank() : JASWaveBank(0xF0) {}
  JASWaveHandle* getWaveHandle(u32 i) const override {
    return i < g_handles.size() ? const_cast<WwWaveHandle*>(&g_handles[i])
                                : nullptr;
  }
  JASWaveArc* getWaveArc(u32) override { return nullptr; }
  u32 getArcCount() const override { return 0; }
};
WwWaveBank g_wave_bank;

// The note being started (audio thread): its instrument, resolved by
// ResolveInst.
struct NoteParams {
  u16 slot = 0;
  f32 volume = 1.0f, pitch = 1.0f, pan = 0.5f;
  JASOscillator::Data* osc[2] = {};
  u8 osc_count = 0;
  u16 direct_release = 0;
  // a drum kit's note: at its wave's own pitch, whatever its key
  bool drum = false;
};
// Set by NoteOn just before JASBank::noteOn, which reads it through g_bank.
NoteParams g_current;

// TP's bank whose every instrument is g_current.
class WwBank : public JASBank {
 public:
  WwBank() { assignWaveBank(&g_wave_bank); }
  bool getInstParam(int, int, int, JASInstParam* p) const override {
    p->init();
    p->mVolume = g_current.volume;
    p->mPitch = g_current.pitch;
    p->mPan = g_current.pan;
    p->mWaveId = g_current.slot;
    p->mChannelType = CHANNEL_WAVE;
    p->mOscillators = const_cast<JASOscillator::Data**>(g_current.osc);
    p->mOscillatorCount = g_current.osc_count;
    p->mDirectRelease = g_current.direct_release;
    p->mDontSetKey = g_current.drum ? 1 : 0;
    return true;
  }
  u32 getType() const override { return 0x5A4D5757; }  // 'ZMWW'
};
WwBank g_bank;

// The track's plain release envelope when an instrument has none
// (JASBank::noteOnOsc's).
JASOscillator::Data* DefaultEnv() {
  static const JASOscillator::Point kRelease[2] = {{0x0001, 0x000A, 0x0000},
                                                   {0x000F, 0x0000, 0x0000}};
  static JASOscillator::Data s_env = {0, 1.0f, nullptr, kRelease, 1.0f, 0.0f};
  return &s_env;
}

// An IBNK oscillator (tww BNKParser::TOsc): its tables are big-endian points,
// as TP's are.
JASOscillator::Data* BankOsc(u32 bank_off, u32 osc_rel) {
  const u32 key = bank_off + osc_rel;
  auto& slot = g_data.oscs[key];
  if (!slot) {
    const u8* o = g_data.aaf.data() + key;
    slot = std::make_unique<JASOscillator::Data>();
    slot->mTarget = o[0];
    slot->mRate = Rdf(o + 4);
    const u32 t = Rd32(o + 8), r = Rd32(o + 0xC);
    slot->mTable = t ? reinterpret_cast<const JASOscillator::Point*>(
                           g_data.aaf.data() + bank_off + t)
                     : nullptr;
    slot->rel_table = r ? reinterpret_cast<const JASOscillator::Point*>(
                              g_data.aaf.data() + bank_off + r)
                        : nullptr;
    slot->mScale = Rdf(o + 0x10);
    slot->mVertex = Rdf(o + 0x14);
  }
  return slot.get();
}

// tww TInstRand / TInstSense getY
f32 EffectY(const u8* e, bool sense, int key, int vel) {
  if (!sense) {
    return (WwRand01() * 2.0f - 0.9999999f) * Rdf(e + 8) + Rdf(e + 4);
  }
  const int trig = e[1], center = e[2];
  const f32 lo = Rdf(e + 4), hi = Rdf(e + 8);
  const int v = trig == 1 ? vel : trig == 2 ? key : 0;
  if (center == 0x7F || center == 0) {
    return lo + static_cast<f32>(v) * (hi - lo) / 127.0f;
  }
  if (v < center) {
    return lo + (1.0f - lo) * (static_cast<f32>(v) / static_cast<f32>(center));
  }
  return (hi - 1.0f) *
             (static_cast<f32>(v - center) / static_cast<f32>(0x7F - center)) +
         1.0f;
}

// A wave of a velocity region (tww TVmap): its slot, volume and pitch into np.
// vm = the region, at a (the aaf).
bool UseVmap(const u8* vm, NoteParams& np, u32 vbank, int prog, int key) {
  const auto s = g_data.slot_of.find(Rd32(vm + 4));
  if (s == g_data.slot_of.end()) {
    ::zm::Dev("WW sound: wave {:#x} not loaded (bank {:#x} prog {} key {})",
              Rd32(vm + 4), vbank, prog, key);
    return false;
  }
  np.slot = s->second;
  np.volume *= Rdf(vm + 8);
  np.pitch *= Rdf(vm + 0xC);
  return true;
}

// Drum kits (tww BNKParser: programs 0xE4-0xEF, the bank header's perc offsets
// at 0x3B4; TDrumSet::getParam): per key a wave at its own pitch, with PER2 its
// pan and release.
bool ResolveDrum(u32 vbank, int prog, int key, int vel, NoteParams& np,
                 u32 bank) {
  const u8* a = g_data.aaf.data();
  const u32 perc_rel = Rd32(a + bank + 0x3B4 + 4 * (prog - 0xE4));
  if (!perc_rel || key < 0 || key >= 0x80) {
    return false;
  }
  const u8* perc = a + bank + perc_rel;
  const u32 map_rel = Rd32(perc + 0x88 + 4 * key);
  if (!map_rel) {
    return false;
  }
  const u8* pm = a + bank + map_rel;
  np.volume = Rdf(pm);
  np.pitch = Rdf(pm + 4);
  np.pan = 0.5f;
  np.osc_count = 0;
  np.drum = true;
  np.direct_release = 1000;
  if (Rd32(perc) == 0x50455232) {  // 'PER2'
    np.pan = static_cast<f32>(static_cast<s8>(perc[0x288 + key])) / 127.0f;
    np.direct_release =
        static_cast<u16>((perc[0x308 + 2 * key] << 8) | perc[0x309 + 2 * key]);
  }
  for (int j = 0; j < 2; ++j) {
    const u32 e = Rd32(pm + 8 + 4 * j);
    if (!e) {
      continue;
    }
    const u8* ep = a + bank + e;
    const f32 y = EffectY(ep, false, key, vel);
    switch (ep[0]) {
      case 0: np.volume *= y; break;
      case 1: np.pitch *= y; break;
      case 2: np.pan += y - 0.5f; break;
      default: break;
    }
  }
  const u32 vcount = Rd32(pm + 0x10);
  for (u32 v = 0; v < vcount; ++v) {
    const u8* vm = a + bank + Rd32(pm + 0x14 + 4 * v);
    if (vel > vm[0]) {
      continue;
    }
    if (!UseVmap(vm, np, vbank, prog, key)) {
      return false;
    }
    np.osc[np.osc_count++] = DefaultEnv();
    return true;
  }
  return false;
}

// Virtual bank + program + key + velocity -> wave and instrument parameters
// (tww TBasicInst::getParam).
bool ResolveInst(u32 vbank, int prog, int key, int vel, NoteParams& np) {
  const auto b = g_data.ibnk.find(vbank);
  if (b != g_data.ibnk.end() && prog >= 0xE4 && prog < 0xF0) {
    return ResolveDrum(vbank, prog, key, vel, np, b->second);
  }
  if (b == g_data.ibnk.end() || prog >= 0x80) {
    return false;
  }
  const u8* a = g_data.aaf.data();
  const u32 bank = b->second;
  const u32 inst_rel = Rd32(a + bank + 0x24 + 4 * prog);
  if (!inst_rel) {
    return false;
  }
  const u8* inst = a + bank + inst_rel;
  np.volume = Rdf(inst + 8);
  np.pitch = Rdf(inst + 0xC);
  np.pan = 0.5f;
  np.osc_count = 0;
  for (int j = 0; j < 2; ++j) {
    if (const u32 o = Rd32(inst + 0x10 + 4 * j)) {
      np.osc[np.osc_count++] = BankOsc(bank, o);
    }
  }
  for (int j = 0; j < 4; ++j) {
    const u32 e = Rd32(inst + 0x18 + 4 * j);
    if (!e) {
      continue;
    }
    const u8* ep = a + bank + e;
    const f32 y = EffectY(ep, j >= 2, key, vel);
    switch (ep[0]) {
      case 0: np.volume *= y; break;
      case 1: np.pitch *= y; break;
      case 2: np.pan += y - 0.5f; break;
      default: break;
    }
  }
  const u32 regions = Rd32(inst + 0x28);
  for (u32 i = 0; i < regions; ++i) {
    const u8* km = a + bank + Rd32(inst + 0x2C + 4 * i);
    if (key > km[0]) {
      continue;
    }
    const u32 vcount = Rd32(km + 4);
    for (u32 v = 0; v < vcount; ++v) {
      const u8* vm = a + bank + Rd32(km + 8 + 4 * v);
      if (vel > vm[0]) {
        continue;
      }
      if (!UseVmap(vm, np, vbank, prog, key)) {
        return false;
      }
      if (np.osc_count == 0) {
        np.osc[np.osc_count++] = DefaultEnv();
      }
      return true;
    }
    return false;
  }
  return false;
}

// ---- the interpreter ----

struct Track;
struct Sound;

// A note of a track: TP's channel playing it (null once the channel stopped)
// and the track that owns it (null: free).
struct Note {
  JASChannel* ch = nullptr;
  Track* owner = nullptr;
  int slot = 0;
  s32 release_in = -1;  // ticks until release, -1 none
};
// Every sound's notes; a note with no channel and no owner is free.
Note g_notes[192];

// TP's channel callback: the note's channel is gone once it stops.
void NoteCallback(u32 type, JASChannel*, JASDsp::TChannel*, void* data) {
  if (type == JASChannel::CB_STOP) {
    static_cast<Note*>(data)->ch = nullptr;
  }
}

// A track's volume, pitch or pan: moves to a target over `time` ticks.
struct Param {
  f32 cur = 0.0f, step = 0.0f;
  s32 left = 0;
  void Set(f32 target, int time) {
    if (time <= 0) {
      cur = target;
      left = 0;
    } else {
      step = (target - cur) / static_cast<f32>(time);
      left = time;
    }
  }
  void Tick() {
    if (left > 0) {
      cur += step;
      --left;
    }
  }
};

// One sequence track (JAudio v1's track): program counter, call stack, loops,
// registers, ports, wait, parameters, child tracks and notes.
struct Track {
  Sound* sound = nullptr;
  Track* parent = nullptr;
  Track* children[16] = {};
  // the root track's child number (the game's layer fades: Sound::layerVol)
  int root_child = -1;
  bool alive = true;
  u32 pc = 0;
  u32 stack[8] = {};
  int sp = 0;
  struct {
    u32 start;
    u16 count;
  } loops[8] = {};
  int lp = 0;
  u16 regs[64] = {};
  u16 ports[16] = {};
  u16 flag = 0;  // what conditions test (register writes and some commands)
  s32 wait = 0;  // ticks; -1 until wait_note ends
  Note* wait_note = nullptr;
  s8 transpose = 0;
  Param vol, pitch, pan;
  u8 volume_mode = 0;
  u8 osc_route[2] = {0xF, 0xF};
  bool has_adsr = false;
  s16 adsr[12] = {};
  u16 direct_release = 0;
  Note* notes[8] = {};
};

// One playing WW sound effect or music: its tracks (the first is the root) and
// its volume, pitch and pan layers.
struct Sound {
  u32 handle = 0, id = 0;
  const Vec* pos_ptr = nullptr;  // where it plays (null: no position)
  // level: sustained (stops once not refreshed); stop: stopping
  bool level = false, stop = false, voice = false;
  Clock::time_point refreshed;
  f32 info_vol = 1.0f, info_pitch = 1.0f;
  f32 place_vol = 1.0f, place_pan = 0.5f;
  f32 anim_vol = 1.0f, anim_pitch = 1.0f, anim_pan = 0.5f;
  u16 prio = 0x7F;
  std::vector<std::unique_ptr<Track>> tracks;
  // its sequence and clock (the SE sequence runs at tempo 120 x timebase 48;
  // music sets its own)
  const u8* seq = nullptr;
  size_t seq_size = 0;
  f32 tempo = 120.0f, timebase = 48.0f, tick_acc = 0.0f;
  // music: TP's music volume and a fade (per second toward fade_target; stops
  // at 0 when fading out)
  bool music = false, stop_after_fade = false;
  f32 fade = 1.0f, fade_target = 1.0f, fade_rate = 0.0f;
  // the game's own volume of each of the root's child tracks (tww
  // JAISound::setTrackVolume), and its fade
  struct Layer {
    f32 cur = 1.0f, target = 1.0f, rate = 0.0f;
  } layers[16];
};
// TP's (Dusklight's) music volume, set by the game thread
f32 g_music_volume = 1.0f;

// the game thread adds/stops sounds; TP's audio thread runs them
std::recursive_mutex g_mutex;
std::vector<std::unique_ptr<Sound>> g_sounds;
u32 g_next_handle = 1;

// Adds a track to sound `s`, starting at `pc`; it inherits bank / program,
// bend range and volume mode from `parent` (null: the root).
Track* NewTrack(Sound* s, Track* parent, u32 pc) {
  s->tracks.push_back(std::make_unique<Track>());
  Track* t = s->tracks.back().get();
  t->sound = s;
  t->parent = parent;
  t->pc = pc;
  t->vol.cur = 1.0f;
  t->pan.cur = 0.5f;
  t->regs[7] = 12;  // pitch bend range (JASRegisterParam field_0xe)
  if (parent) {
    t->regs[6] = parent->regs[6];  // bank/program (TRegisterParam::inherit)
    t->regs[7] = parent->regs[7];
    t->volume_mode = parent->volume_mode;
  }
  return t;
}

// Returns whether `n` is a note of `t` whose channel still plays.
bool NoteLive(const Track* t, const Note* n) {
  return n && n->owner == t && n->ch;
}

// Releases the note in `t`'s note slot `slot` (release time `rel`) and frees
// the slot.
void ReleaseNote(Track* t, int slot, u16 rel) {
  Note* n = t->notes[slot];
  if (NoteLive(t, n)) {
    n->ch->release(rel);
  }
  if (n && n->owner == t) {
    n->owner = nullptr;
  }
  t->notes[slot] = nullptr;
}

// Stops `t` (may be null) and its child tracks, releasing their notes.
void CloseTrack(Track* t) {
  if (!t) {
    return;
  }
  t->alive = false;
  for (int i = 0; i < 8; ++i) {
    ReleaseNote(t, i, 0);
  }
  for (Track*& c : t->children) {
    CloseTrack(c);
    c = nullptr;
  }
}

// Reads register `r`: 0x40 and up are the ports; 0x20-0x30 are views (bank,
// program, registers 0 / 1 paired, child tracks running, free note slots, the
// loop count).
u16 ReadReg(Track* t, u8 r) {
  if (r >= 0x40) {
    return t->ports[(r - 0x40) & 0xF];
  }
  switch (r) {
    case 0x20: return t->regs[6] >> 8;
    case 0x21: return t->regs[6] & 0xFF;
    case 0x22:
      return static_cast<u16>((t->regs[0] & 0xFF) << 8 | (t->regs[1] & 0xFF));
    case 0x2C: {
      u16 m = 0;
      for (int i = 15; i >= 0; --i) {
        m = static_cast<u16>(m << 1 |
                             (t->children[i] && t->children[i]->alive ? 1 : 0));
      }
      return m;
    }
    case 0x2D: {
      u16 m = 0;
      for (int i = 7; i >= 0; --i) {
        m = static_cast<u16>(m << 1 | (NoteLive(t, t->notes[i]) ? 0 : 1));
      }
      return m;
    }
    case 0x30: return t->lp > 0 ? t->loops[t->lp - 1].count : 0;
    default: return r < 64 ? t->regs[r] : 0;
  }
}
// ReadReg, with 0x23 = registers 4 and 5 as one 32-bit value.
u32 ReadReg32(Track* t, u8 r) {
  if (r == 0x23) {
    return static_cast<u32>(t->regs[4]) << 16 | t->regs[5];
  }
  return ReadReg(t, r);
}

// Writes register `r` and sets the flag: registers 0-2 hold a byte (the flag
// sign-extends it), 0x22 writes 0 and 1, 0x20 / 0x21 are read only here.
void WriteReg(Track* t, u8 r, u16 v) {
  u16 f = v;
  switch (r) {
    case 0:
    case 1:
    case 2:
      v &= 0xFF;
      f = static_cast<u16>(static_cast<s16>(static_cast<s8>(v)));
      break;
    case 0x20:
    case 0x21: return;
    case 0x22:
      t->regs[0] = v >> 8;
      r = 1;
      v &= 0xFF;
      f = v;
      break;
    default: break;
  }
  if (r < 64) {
    t->regs[r] = v;
  }
  t->flag = f;
}

// Returns whether condition `c` (its low 4 bits) holds for the track's flag.
bool Cond(Track* t, u8 c) {
  const u16 v = t->flag;
  switch (c & 0xF) {
    case 0: return true;
    case 1: return v == 0;
    case 2: return v != 0;
    case 3: return v == 1;
    case 4: return v >= 0x8000;
    case 5: return v < 0x8000;
    default: return false;
  }
}

// Per command 0xC0..0xFF: its argument count, and 2 bits per argument for its
// size (0 u8, 1 u16, 2 24 bits, 3 a register); see Args().
constexpr u8 kArgs[64][2] = {
    {0, 0},    {2, 8},   {2, 8},    {1, 2}, {0, 0},    {0, 0}, {1, 0}, {1, 2},
    {0, 0},    {1, 1},   {0, 0},    {2, 0}, {2, 0xC},  {1, 0}, {1, 0}, {1, 3},
    {0, 0},    {2, 0xC}, {2, 0xC},  {0, 0}, {1, 0},    {1, 0}, {1, 0}, {2, 8},
    {5, 0x55}, {1, 0},   {1, 0},    {1, 0}, {1, 1},    {2, 4}, {1, 0}, {2, 8},
    {1, 0},    {0, 0},   {0, 0},    {0, 0}, {2, 4},    {1, 0}, {1, 1}, {1, 1},
    {0, 0},    {0, 0},   {1, 2},    {5, 0}, {4, 0x55}, {1, 2}, {1, 2}, {3, 0},
    {1, 0},    {1, 0},   {3, 0x28}, {1, 0}, {1, 0},    {0, 0}, {0, 0}, {0, 0},
    {0, 0},    {0, 0},   {1, 1},    {0, 0}, {0, 0},    {1, 1}, {1, 1}, {0, 0}};
// simpleadsr's mask is 0x155 in tww (five u16 args); u8 storage above keeps the
// low byte, see Args().

// Reads a sequence at its track's pc; `bad` once a read runs off its end.
struct Reader {
  Track* t;
  const u8* s;
  size_t size;
  bool bad = false;
  u8 ReadU8() {
    if (t->pc >= size) {
      bad = true;
      return 0xFF;
    }
    return s[t->pc++];
  }
  u16 ReadU16() {
    const u16 hi = ReadU8();
    return static_cast<u16>(hi << 8 | ReadU8());
  }
  u32 ReadU24() {
    const u32 hi = ReadU16();
    return hi << 8 | ReadU8();
  }
};

// Moves the track's volume, pitch and pan one tick.
void TickParams(Track* t) {
  t->vol.Tick();
  t->pitch.Tick();
  t->pan.Tick();
}

// A track's volume, pitch and pan with its parents' (volume: also the game's
// layer volume of the root's child it descends from).
f32 TrackVolume(const Track* t) {
  f32 v = 1.0f;
  for (; t; t = t->parent) {
    v *= t->volume_mode == 0 ? t->vol.cur * t->vol.cur : t->vol.cur;
    if (t->root_child >= 0) {
      v *= t->sound->layers[t->root_child].cur;
    }
  }
  return v;
}
f32 TrackPitch(const Track* t) {
  f32 p = 1.0f;
  for (; t; t = t->parent) {
    p *= std::exp2(t->pitch.cur * static_cast<f32>(t->regs[7]) / 12.0f);
  }
  return p;
}
f32 TrackPan(const Track* t) {
  f32 p = 0.0f;
  for (; t; t = t->parent) {
    p += t->pan.cur - 0.5f;
  }
  return p;
}

// Sets a channel's volume, pitch and pan from its sound's levels and its
// track's.
void ApplyParams(Sound* s, Track* t, JASChannel* ch) {
  ch->mParams.mVolume = s->info_vol * s->place_vol * s->anim_vol *
                        TrackVolume(t) *
                        (s->music ? s->fade * g_music_volume : 1.0f);
  ch->mParams.mPitch = s->info_pitch * s->anim_pitch * TrackPitch(t);
  ch->mParams.mPan =
      std::clamp(s->place_pan + (s->anim_pan - 0.5f) + TrackPan(t), 0.0f, 1.0f);
}

// cmdNoteOn's note start (tww TTrack::noteOn): the instrument resolved here, TP
// builds the channel.
Note* NoteOn(Track* t, int slot, u8 key, u8 vel) {
  ReleaseNote(t, slot, 0);
  const u32 vbank = t->regs[6] >> 8;
  const int prog = t->regs[6] & 0xFF;
  NoteParams np;
  if (prog < 0xF0 && !ResolveInst(vbank, prog, key, vel, np)) {
    ::zm::Dev(
        "WW sound {:#x}: no instrument for bank {:#x} prog {} key {} vel {}",
        t->sound->id, vbank, prog, key, vel);
    return nullptr;
  }
  if (!np.drum || t->direct_release != 0) {
    np.direct_release = t->direct_release;
  }
  static JASOscillator::Data s_adsr[256];
  static JASOscillator::Point s_adsr_pts[256][4];
  static int s_adsr_next = 0;
  if (prog < 0xF0 && t->osc_route[0] != 0xF && t->has_adsr) {
    // the track's simple ADSR replaces the instrument's envelope (tww
    // TTrack::overwriteOsc); ring storage outlives the channel's attack (TP
    // keeps pointers to the data and its table)
    const int i = s_adsr_next++ & 255;
    for (int p = 0; p < 4; ++p) {
      s_adsr_pts[i][p] = {t->adsr[p * 3], t->adsr[p * 3 + 1],
                          t->adsr[p * 3 + 2]};
    }
    s_adsr[i] = *np.osc[0];
    s_adsr[i].mTable = s_adsr_pts[i];
    np.osc[0] = &s_adsr[i];
  }
  Note* n = nullptr;
  for (Note& c : g_notes) {
    if (!c.ch && !c.owner) {
      n = &c;
      break;
    }
  }
  if (!n) {
    return nullptr;
  }
  g_current = np;
  n->owner = t;
  n->slot = slot;
  n->release_in = -1;
  JASChannel* ch = JASBank::noteOn(&g_bank, prog >= 0xF0 ? prog : 0, key, vel,
                                   t->sound->prio, NoteCallback, n);
  if (!ch) {
    n->owner = nullptr;
    return nullptr;
  }
  n->ch = ch;
  ApplyParams(t->sound, t, ch);
  t->notes[slot] = n;
  return n;
}

// Reads command `op`'s arguments into `out` (kArgs; `extra` turns arguments
// into register reads).
void Args(Reader& r, u8 op, u32 extra, u32* out) {
  const u8 count = kArgs[op - 0xC0][0];
  u32 mask = (op == 0xD8 ? 0x155u : kArgs[op - 0xC0][1]) | extra;
  for (int i = 0; i < count; ++i, mask >>= 2) {
    switch (mask & 3) {
      case 0: out[i] = r.ReadU8(); break;
      case 1: out[i] = r.ReadU16(); break;
      case 2: out[i] = r.ReadU24(); break;
      default: out[i] = ReadReg32(r.t, r.ReadU8()); break;
    }
  }
}

// One command (0xC0..0xFF, tww TSeqParser::Cmd_Process); true = the track stops
// for this tick.
bool Command(Reader& r, u8 op, u32 extra) {
  Track* t = r.t;
  if (op == 0xC4 || op == 0xC8) {  // call / jmp
    const u8 fl = r.ReadU8();
    u32 dest;
    if (fl & 0x80) {
      const u8 c = r.ReadU8();
      dest = ReadReg32(t, c);
      if (fl & 0x40) {
        const u32 offs = (fl & 0x20) ? ReadReg(t, r.ReadU8()) : r.ReadU24();
        const u32 at = offs + (dest & 0xFFFF) * 3;
        dest = at + 3 <= r.size ? Rd24(&r.s[at]) : 0xFFFFFF;
      }
    } else {
      dest = r.ReadU24();
    }
    if (Cond(t, fl)) {
      if (op == 0xC4) {
        if (t->sp >= 8) {
          return t->alive = false, true;
        }
        t->stack[t->sp++] = t->pc;
      }
      t->pc = dest;
    }
    return false;
  }
  if (op == 0xC6) {  // ret
    if (Cond(t, r.ReadU8())) {
      if (t->sp == 0) {
        return t->alive = false, true;
      }
      t->pc = t->stack[--t->sp];
    }
    return false;
  }
  u32 a[8] = {};
  Args(r, op, extra, a);
  switch (op) {
    case 0xC1: {  // opentrack
      const int i = a[0] & 0xF;
      CloseTrack(t->children[i]);
      t->children[i] = NewTrack(t->sound, t, a[1]);
      if (!t->parent) {
        t->children[i]->root_child = i;
      }
      break;
    }
    case 0xC2:  // opentrackbros
      if (t->parent) {
        const int i = a[0] & 0xF;
        CloseTrack(t->parent->children[i]);
        t->parent->children[i] = NewTrack(t->sound, t->parent, a[1]);
        if (!t->parent->parent) {
          t->parent->children[i]->root_child = i;
        }
      }
      break;
    case 0xC9:  // loop start
      if (t->lp < 8) {
        t->loops[t->lp++] = {t->pc, static_cast<u16>(a[0])};
      }
      break;
    case 0xCA:  // loop end
      if (t->lp > 0) {
        auto& l = t->loops[t->lp - 1];
        if (l.count == 0 || --l.count != 0) {
          t->pc = l.start;
        } else {
          --t->lp;
        }
      }
      break;
    // readport
    case 0xCB: WriteReg(t, static_cast<u8>(a[1]), t->ports[a[0] & 0xF]); break;
    // writeport
    case 0xCC: t->ports[a[0] & 0xF] = static_cast<u16>(a[1]); break;
    // check port import/export
    case 0xCD:
    case 0xCE: t->flag = 0; break;
    // wait
    case 0xCF:
    case 0xEA: t->wait = static_cast<s32>(a[0]); return a[0] != 0;
    case 0xD1:
      if (t->parent) {
        t->parent->ports[a[0] & 0xF] = static_cast<u16>(a[1]);
      }
      break;
    case 0xD2:
      if (Track* c = t->children[(a[0] >> 4) & 0xF]) {
        c->ports[a[0] & 0xF] = static_cast<u16>(a[1]);
      }
      break;
    // simpleadsr: attack, decay, (time), sustain, release (tww sAdsTable)
    case 0xD8:
      t->has_adsr = true;
      {
        static const s16 kAds[12] = {0, 0, 0x7FFF, 0,   0, 0x7FFF,
                                     0, 0, 0,      0xE, 0, 0};
        std::memcpy(t->adsr, kAds, sizeof(kAds));
      }
      t->adsr[1] = static_cast<s16>(a[0]);
      t->adsr[4] = static_cast<s16>(a[1]);
      t->adsr[7] = static_cast<s16>(a[2]);
      t->adsr[8] = static_cast<s16>(a[3]);
      t->direct_release = static_cast<u16>(a[4]);
      break;
    case 0xD9: t->transpose = static_cast<s8>(a[0]); break;
    case 0xDA:  // closetrack
      CloseTrack(t->children[a[0] & 0xF]);
      t->children[a[0] & 0xF] = nullptr;
      break;
    case 0xE7: t->flag = 0xFFFF; break;  // synccpu (no CPU callback)
    case 0xF0:
      t->osc_route[(a[0] >> 4) & 1] = static_cast<u8>(a[0] & 0xF);
      break;
    case 0xF3: t->volume_mode = static_cast<u8>(a[0]); break;
    case 0xFA: t->flag = 0; break;  // checkwave
    case 0xFB:  // printf: skip the string and its register list
      while (r.ReadU8() != 0 && !r.bad) {
      }
      break;
    // tempo and timebase: the sequence clock
    case 0xFD: t->sound->tempo = static_cast<f32>(a[0]); break;
    case 0xFE: t->sound->timebase = static_cast<f32>(a[0]); break;
    // finish
    case 0xFF: t->alive = false; return true;
    // mixer/filter/vibrato/tempo/interrupt settings: no effect here
    default: break;
  }
  return false;
}

// A register operation (0xA0..0xAF, `p` its low nibble) on a destination
// register: load, add, subtract, multiply, compare, shift, logic, negate,
// random.
void RegOp(Reader& r, u8 p) {
  Track* t = r.t;
  int i1, i2;
  if (p == 11) {
    i1 = 0, i2 = 11;
  } else if (p == 10) {
    const u8 c = r.ReadU8();
    i1 = c & 0xC, i2 = 10;
  } else if (p == 9) {
    const u8 c = r.ReadU8();
    i1 = c & 0xC, i2 = c & 0xF0;
    if (i1 == 8) {
      i1 = 16;
    }
  } else {
    i1 = p & 0xC, i2 = p & 3;
  }
  const u8 dst = r.ReadU8();
  if (i2 == 10) {
    r.ReadU8();  // table register (loadTbl): unused by the sound effects
  }
  s16 s0 = 0;
  switch (i1) {
    case 0: s0 = static_cast<s16>(ReadReg(t, r.ReadU8())); break;
    case 4: s0 = static_cast<s16>(r.ReadU8()); break;
    case 12: s0 = static_cast<s16>(r.ReadU16()); break;
    case 8: {
      const u8 x = r.ReadU8();
      s0 = static_cast<s16>((x & 0x80) ? x << 8 : (x << 8 | x << 1));
      break;
    }
    default: s0 = -1; break;
  }
  const s16 s1 = static_cast<s16>(ReadReg(t, dst));
  switch (i2) {
    case 0: break;
    case 1:
      if (i1 == 4) {
        s0 = static_cast<s16>(static_cast<s8>(s0));
      }
      s0 = static_cast<s16>(s0 + s1);
      break;
    case 2: {
      const u32 m =
          static_cast<u32>(static_cast<s32>(s1) * static_cast<s32>(s0));
      WriteReg(t, 4, static_cast<u16>(m >> 16));
      WriteReg(t, 5, static_cast<u16>(m));
      return;
    }
    case 3: t->flag = static_cast<u16>(s1 - s0); return;
    case 11: s0 = static_cast<s16>(s1 - s0); break;
    case 0x10:
    case 0x20:
      if (i1 == 4) {
        s0 = static_cast<s16>(static_cast<s8>(s0));
      }
      s0 = static_cast<s16>(
          s0 < 0 ? (i2 == 0x10 ? static_cast<u16>(s1) >> -s0 : s1 >> -s0)
                 : (i2 == 0x10 ? static_cast<u16>(s1) << s0 : s1 << s0));
      break;
    case 0x30: s0 = static_cast<s16>(s0 & s1); break;
    case 0x40: s0 = static_cast<s16>(s0 | s1); break;
    case 0x50: s0 = static_cast<s16>(s0 ^ s1); break;
    case 0x60: s0 = static_cast<s16>(-s1); break;
    case 0x90:
      s0 = static_cast<s16>(
          static_cast<u16>(s0) ? WwRand() % static_cast<u16>(s0) : 0);
      break;
    default: break;
  }
  if (dst == 0x21) {
    t->regs[6] =
        static_cast<u16>((t->regs[6] & 0xFF00) | (static_cast<u16>(s0) & 0xFF));
    t->flag = static_cast<u16>(s0);
  } else if (dst == 0x20) {
    t->regs[6] =
        static_cast<u16>((t->regs[6] & 0xFF) | (static_cast<u16>(s0) << 8));
    t->flag = static_cast<u16>(s0);
  } else {
    WriteReg(t, dst, static_cast<u16>(s0));
  }
}

// Runs a track until it waits (tww TSeqParser::parseSeq).
void RunTrack(Track* t) {
  Reader r{t, t->sound->seq, t->sound->seq_size};
  for (int guard = 0; guard < 4096 && t->alive && !r.bad; ++guard) {
    const u8 op = r.ReadU8();
    if (op < 0x80) {  // note on (tww cmdNoteOn)
      const u8 fl = r.ReadU8();
      u8 key = (fl & 0x80) ? static_cast<u8>(ReadReg(t, op)) : op;
      key = static_cast<u8>(key + t->transpose);
      u8 vel = r.ReadU8();
      if (vel & 0x80) {
        vel = static_cast<u8>(ReadReg(t, vel & 0x7F));
      }
      int nid = fl & 7;
      if (nid == 0) {
        u8 gate = r.ReadU8();
        if (gate & 0x80) {
          gate = static_cast<u8>(ReadReg(t, gate & 0x7F));
        }
        const int n = (fl >> 3) & 3;
        u32 len = 0;
        for (int i = 0; i < n; ++i) {
          len = len << 8 | r.ReadU8();
        }
        if (n == 1 && (len & 0x80)) {
          len = ReadReg(t, static_cast<u8>(len & 0x7F));
        }
        Note* note = NoteOn(t, 0, key, vel);
        if (len == 0) {  // plays to the wave's end; the track waits for it
          t->wait = -1;
          t->wait_note = note;
          return;
        }
        if (note) {
          note->release_in = static_cast<s32>(len * gate / 100);
        }
        t->wait = static_cast<s32>(len);
        return;
      }
      if ((fl >> 3) & 3) {
        nid = ReadReg(t, static_cast<u8>(nid - 1)) & 7;
      }
      if ((fl >> 5) & 1) {
        r.ReadU8();  // skip samples (register)
      }
      NoteOn(t, nid, key, vel);
      continue;
    }
    if ((op & 0xF0) == 0x80 && !(op & 7)) {  // wait
      t->wait = op == 0x80 ? r.ReadU8() : r.ReadU16();
      if (t->wait) {
        return;
      }
      continue;
    }
    if ((op & 0xF0) == 0x80 || op == 0xF9) {  // note off
      u8 o = op;
      if (op == 0xF9) {
        const u8 x = r.ReadU8();
        o = static_cast<u8>(0x80 + (ReadReg(t, x & 7) & 7) +
                            ((x & 0x80) ? 8 : 0));
      }
      u32 rel = 0;
      if (o & 8) {
        rel = r.ReadU8();
        if (rel > 100) {
          rel = (rel - 98) * 20;
        }
      }
      ReleaseNote(t, o & 7, static_cast<u16>(rel));
      continue;
    }
    switch (op & 0xF0) {
      case 0x90: {  // setparam (tww cmdSetParam)
        const u8 p = op & 0xF;
        const u8 target = r.ReadU8();
        s16 data = 0;
        switch (p & 0xC) {
          case 0: data = static_cast<s16>(ReadReg(t, r.ReadU8())); break;
          case 4: data = static_cast<s16>(r.ReadU8()); break;
          case 8: {
            const u8 x = r.ReadU8();
            data = static_cast<s16>((x & 0x80) ? x << 8 : (x << 8 | x << 1));
            break;
          }
          default: data = static_cast<s16>(r.ReadU16()); break;
        }
        int time = 0;
        switch (p & 3) {
          case 1: time = ReadReg(t, r.ReadU8()); break;
          case 2: time = r.ReadU8(); break;
          case 3: time = r.ReadU16(); break;
          default: break;
        }
        const f32 v = static_cast<f32>(data) / static_cast<f32>(0x7FFF);
        if (target == 0) {
          t->vol.Set(v, time);
        }
        if (target == 1) {
          t->pitch.Set(v, time);
        }
        if (target == 3) {
          t->pan.Set(v, time);
        }
        continue;
      }
      case 0xA0: RegOp(r, op & 0xF); continue;
      case 0xB0: {  // command with register arguments (tww RegCmd_Process)
        const int use_reg = (op >> 3) & 1, n = op & 7;
        u8 cmd = r.ReadU8();
        if (use_reg) {
          cmd = static_cast<u8>(ReadReg(t, cmd));
        }
        u32 extra = 0;
        if (!use_reg || n) {
          u8 c = r.ReadU8();
          u32 bits = 3;
          for (int i = 0; i < n + 1;
               ++i, c = static_cast<u8>(c << 1), bits <<= 2) {
            if (c & 0x80) {
              extra |= bits;
            }
          }
        }
        if (cmd >= 0xC0 && Command(r, cmd, extra)) {
          return;
        }
        continue;
      }
      default:
        if (Command(r, op, 0)) {
          return;
        }
        continue;
    }
  }
  if (r.bad || t->alive) {
    if (r.bad) {
      ::zm::Dev("WW sound {:#x}: track ran off the sequence", t->sound->id);
    }
    t->alive = false;
  }
}

// One tick of `t` (may be null) and its children: parameters, its wait, and
// run once the wait is over.
void TickTrack(Track* t) {
  if (!t) {
    return;
  }
  if (t->alive) {
    TickParams(t);
    if (t->wait == -1) {
      if (!t->wait_note || !NoteLive(t, t->wait_note)) {
        t->wait = 0;
        t->wait_note = nullptr;
      }
    } else if (t->wait > 0) {
      --t->wait;
    }
    if (t->wait == 0) {
      RunTrack(t);
    }
  }
  for (Track* c : t->children) {
    TickTrack(c);
  }
}

// Returns whether `t` or a child track still runs or has a note playing.
bool TrackBusy(const Track* t) {
  if (t->alive) {
    return true;
  }
  for (Note* n : t->notes) {
    if (NoteLive(t, n)) {
      return true;
    }
  }
  for (const Track* c : t->children) {
    if (c && TrackBusy(c)) {
      return true;
    }
  }
  return false;
}

// Stops all of a sound's tracks and releases their notes.
void StopSound(Sound* s) {
  for (auto& t : s->tracks) {
    t->alive = false;
    for (int i = 0; i < 8; ++i) {
      ReleaseNote(t.get(), i, 0);
    }
  }
}

// TP's audio thread (port command, every DSP update): each sound advances by
// its own sequence clock (tempo x timebase / 60 ticks a second: the SE sequence
// 96, the battle theme 300).
Clock::time_point g_last;  // the last update (zero: none yet)

void AudioUpdate(JASPortArgs*) {
  std::lock_guard lock(g_mutex);
  const Clock::time_point now = Clock::now();
  if (g_last.time_since_epoch().count() == 0) {
    g_last = now;
  }
  const f32 dt =
      std::min(std::chrono::duration<f32>(now - g_last).count(), 0.1f);
  g_last = now;
  for (auto& sp : g_sounds) {
    Sound* s = sp.get();
    if (s->level && !s->stop &&
        now - s->refreshed > std::chrono::milliseconds(150)) {
      s->stop = true;
    }
    if (s->fade != s->fade_target) {
      const f32 step = s->fade_rate * dt;
      s->fade = s->fade < s->fade_target
                    ? std::min(s->fade + step, s->fade_target)
                    : std::max(s->fade - step, s->fade_target);
    }
    for (Sound::Layer& l : s->layers) {
      if (l.cur != l.target) {
        l.cur = l.cur < l.target ? std::min(l.cur + l.rate * dt, l.target)
                                 : std::max(l.cur - l.rate * dt, l.target);
      }
    }
    if (s->stop_after_fade && s->fade <= 0.0f) {
      s->stop = true;
    }
    if (s->stop) {
      StopSound(s);
      continue;
    }
    s->tick_acc += dt * s->tempo * s->timebase / 60.0f;
    for (int ticks = std::min(static_cast<int>(s->tick_acc), 32); ticks > 0;
         --ticks) {
      TickTrack(s->tracks.front().get());
      for (Note& n : g_notes) {
        if (n.ch && n.owner && n.owner->sound == s && n.release_in >= 0 &&
            --n.release_in < 0) {
          n.ch->release(0);
        }
      }
    }
    s->tick_acc -= static_cast<f32>(static_cast<int>(s->tick_acc));
  }
  for (Note& n : g_notes) {
    if (n.ch && n.owner) {
      ApplyParams(n.owner->sound, n.owner, n.ch);
    }
    if (!n.ch && n.owner && !n.owner->alive) {
      n.owner = nullptr;
    }
  }
  std::erase_if(g_sounds, [](const std::unique_ptr<Sound>& s) {
    if (TrackBusy(s->tracks.front().get())) {
      return false;
    }
    for (Note& n : g_notes) {
      if (n.owner && n.owner->sound == s.get()) {
        if (n.ch) {
          return false;
        }
        n.owner = nullptr;
      }
    }
    return true;
  });
}

// A port command for TP's audio thread.
struct UpdateCmd : JASPortArgs {
  JASPortCmd cmd{{&cmd}, nullptr, nullptr};
};
// g_update runs AudioUpdate on every DSP update; g_install, run once on the
// audio thread, adds it there.
UpdateCmd g_update, g_install;
bool g_installed = false;  // EnsureRunning ran

// Runs once on the audio thread: g_update joins TP's standing command list.
void InstallOnAudioThread(JASPortArgs*) {
  JASPortCmd::sCommandListStay.append(&g_update.cmd);
}

// The first time: makes the wave handles and starts AudioUpdate on TP's audio
// thread. Called with g_mutex held, once the data is loaded.
void EnsureRunning() {
  if (g_installed) {
    return;
  }
  g_installed = true;
  g_handles.resize(g_data.waves.size());
  for (size_t i = 0; i < g_data.waves.size(); ++i) {
    g_handles[i].wave_ = &g_data.waves[i];
  }
  g_update.cmd.setPortCmd(AudioUpdate, &g_update);
  g_install.cmd.setPortCmd(InstallOnAudioThread, &g_install);
  g_install.cmd.addPortCmdOnce();
}

// Volume and pan from the camera: TP's view matrix puts the position in camera
// space.
void Place(const Vec* pos, f32& volume, f32& pan) {
  volume = 1.0f;
  pan = 0.5f;
  view_class* view = ::dComIfGd_getView();
  if (!pos || !view) {
    return;
  }
  Vec p;
  MTXMultVec(view->viewMtx, pos, &p);
  const f32 dist = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
  volume = std::clamp(1.0f - (dist - 300.0f) / 3000.0f, 0.0f, 1.0f);
  pan = std::clamp(0.5f + 0.5f * p.x / std::max(dist, 1.0f), 0.0f, 1.0f);
}

// Returns the sound with handle `h`, or null. Called with g_mutex held.
Sound* FindHandle(u32 h) {
  for (auto& s : g_sounds) {
    if (s->handle == h) {
      return s.get();
    }
  }
  return nullptr;
}

// WW's audio state the sound layer reads (tww JAIZelBasic field_0x41..0x46)
struct LinkAudioState {
  s32 sword = 0, sword_state = 0, shield = 0, shield_state = 0, boots = 0;
} g_link;

}  // namespace

// Starts loading the sound data in the background (when his body is created,
// body.inc).
void WwSoundPreload() { StartLoading(); }

// ---- game thread API (ww_engine_calls.inc / anim_sounds.inc) ----

// Starts WW sound `id` (JAI startSoundActor + the SE manager's port setup);
// returns its handle, 0 if none. Sustained sounds (no 0xC00 bits) must be
// requested every frame: a repeat refreshes the one playing at the same
// position, and it stops once requests stop.
u32 WwSeStart(u32 id, const Vec* pos, u32 mapinfo, s8 reverb) {
  if (!LoadData()) {
    return 0;
  }
  const SoundData& d = g_data;
  const u32 cat = (id >> 12) & 0xFF, idx = id & 0x3FF;
  if (cat >= 16 || !d.dispatch[cat]) {
    return 0;
  }
  const u8* tbl = d.aaf.data() + d.table;
  if (idx >= Rd16(tbl + 6 + cat * 4)) {
    return 0;
  }
  const u8* info = tbl + 0x50 + 16 * (Rd16(tbl + 8 + cat * 4) + idx);
  // sound table format bit 0: explicit offsets
  const u32 offset = (tbl[0] & 1) ? Rd16(info + 6) : idx;
  const u32 at = d.dispatch[cat] + offset * 3;
  if (at + 3 > d.seq.size()) {
    return 0;
  }
  std::lock_guard lock(g_mutex);
  EnsureRunning();
  const bool level = (id & 0xC00) == 0;
  if (level) {
    for (auto& s : g_sounds) {
      if (s->id == id && s->pos_ptr == pos && s->level && !s->stop) {
        s->refreshed = Clock::now();
        Place(pos, s->place_vol, s->place_pan);
        return s->handle;
      }
    }
  }
  // four voices per category (the SE sequence's voice tracks): the oldest gives
  // way
  {
    int n = 0;
    Sound* oldest = nullptr;
    for (auto& s : g_sounds) {
      if (!s->stop && !s->music && ((s->id >> 12) & 0xFF) == cat) {
        ++n;
        if (!oldest) {
          oldest = s.get();
        }
      }
    }
    if (n >= 4 && oldest) {
      oldest->stop = true;
    }
  }
  auto s = std::make_unique<Sound>();
  s->handle = g_next_handle++;
  if (!s->handle) {
    s->handle = g_next_handle++;
  }
  s->id = id;
  s->pos_ptr = pos;
  s->level = level;
  s->refreshed = Clock::now();
  s->info_vol = static_cast<f32>(info[0xC]) / 127.0f;
  s->info_pitch = Rdf(info + 8);
  s->prio = static_cast<u16>(0x4000 | std::min<u32>(info[4], 0x7F));
  Place(pos, s->place_vol, s->place_pan);
  s->seq = d.seq.data();
  s->seq_size = d.seq.size();
  Track* root = NewTrack(s.get(), nullptr, Rd24(&d.seq[at]));
  root->ports[4] = static_cast<u16>(offset);
  root->ports[6] = static_cast<u16>(mapinfo);
  root->ports[9] = static_cast<u16>(static_cast<s16>(reverb));
  const u32 h = s->handle;
  g_sounds.push_back(std::move(s));
  return h;
}

// Wind Waker music: sequence `index` of JaiSeq.bdt from its root, fading in
// over fade_seconds.
u32 WwMusicStart(int index, f32 fade_seconds) {
  if (!LoadData()) {
    return 0;
  }
  const SoundData& d = g_data;
  if (d.bdt.size() < 0x28 + 8 * static_cast<size_t>(index)) {
    return 0;
  }
  const u32 off = Rd32(&d.bdt[0x20 + 8 * index]),
            size = Rd32(&d.bdt[0x24 + 8 * index]);
  if (static_cast<size_t>(off) + size > d.bdt.size() || size == 0) {
    return 0;
  }
  std::lock_guard lock(g_mutex);
  EnsureRunning();
  auto s = std::make_unique<Sound>();
  s->handle = g_next_handle++;
  s->id = 0x80000000u | static_cast<u32>(index);
  s->music = true;
  s->prio = 0x407F;
  s->seq = d.bdt.data() + off;
  s->seq_size = size;
  s->fade = fade_seconds > 0.0f ? 0.0f : 1.0f;
  s->fade_target = 1.0f;
  s->fade_rate = fade_seconds > 0.0f ? 1.0f / fade_seconds : 0.0f;
  NewTrack(s.get(), nullptr, 0);
  const u32 h = s->handle;
  g_sounds.push_back(std::move(s));
  ::zm::Dev("WW music {} started ({} bytes)", index, size);
  return h;
}

// WW music by its JA_BGM id (0x80000000 | n): the sound table's music category
// (16), entry n, names its JaiSeq.bdt sequence (SoundInfo offsetNo) - e.g.
// JA_BGM_BATTLE_NORM (n 4) -> sequence 17
u32 WwBgmStart(u32 ja_id) {
  if (!LoadData()) {
    return 0;
  }
  const SoundData& d = g_data;
  const u8* tbl = d.aaf.data() + d.table;
  const u32 n = ja_id & 0x3FF;
  if (n >= Rd16(tbl + 6 + 16 * 4)) {
    return 0;
  }
  const u8* info = tbl + 0x50 + 16 * (Rd16(tbl + 8 + 16 * 4) + n);
  const u32 seq = Rd16(info + 6);
  if (seq == 0xFFFF) {
    return 0;
  }
  return WwMusicStart(static_cast<int>(seq), 0.0f);
}

// a sound still playing
bool WwSoundAlive(u32 handle) {
  std::lock_guard lock(g_mutex);
  Sound* s = FindHandle(handle);
  return s != nullptr && !s->stop;
}

// Fades a music out over fade_seconds (0: at once), then stops it.
void WwMusicStop(u32 handle, f32 fade_seconds) {
  std::lock_guard lock(g_mutex);
  if (Sound* s = FindHandle(handle)) {
    s->fade_target = 0.0f;
    s->fade_rate = fade_seconds > 0.0f ? s->fade / fade_seconds : 1000.0f;
    s->stop_after_fade = true;
  }
}

// Sets TP's music volume, applied to every WW music.
void WwMusicVolume(f32 volume) { g_music_volume = volume; }

// A music's fade level set directly (0..1), e.g. to follow another music's
// crossfade
void WwMusicLevel(u32 handle, f32 level) {
  std::lock_guard lock(g_mutex);
  if (Sound* s = FindHandle(handle); s && !s->stop_after_fade) {
    s->fade = s->fade_target = std::clamp(level, 0.0f, 1.0f);
    s->fade_rate = 0.0f;
  }
}

// The game's volume of one of a music's layers (a child track of its root),
// faded there (tww setTrackVolume).
void WwMusicLayer(u32 handle, int child, f32 volume, f32 fade_seconds) {
  std::lock_guard lock(g_mutex);
  if (Sound* s = FindHandle(handle)) {
    Sound::Layer& l = s->layers[child & 0xF];
    l.target = volume;
    if (fade_seconds > 0.0f) {
      l.rate = std::abs(volume - l.cur) / fade_seconds;
    } else {
      l.cur = volume;
    }
  }
}

// A port of a sound's root track, as the game writes it (JAudio's
// writePortApp).
void WwSoundWritePort(u32 handle, int port, u16 value) {
  std::lock_guard lock(g_mutex);
  if (Sound* s = FindHandle(handle); s && !s->tracks.empty()) {
    s->tracks.front()->ports[port & 0xF] = value;
  }
}

// A port of one of the root track's children (its own port), 0 if absent.
u16 WwSoundReadChildPort(u32 handle, int child, int port) {
  std::lock_guard lock(g_mutex);
  Sound* s = FindHandle(handle);
  if (!s || s->tracks.empty()) {
    return 0;
  }
  const Track* c = s->tracks.front()->children[child & 0xF];
  return c ? c->ports[port & 0xF] : 0;
}

// Stops one sound (its notes are released on the audio thread).
void WwSeStop(u32 handle) {
  std::lock_guard lock(g_mutex);
  if (Sound* s = FindHandle(handle)) {
    s->stop = true;
  }
}

// Stops every sound of WW sound id `id` (mDoAud_seStop).
void WwSeStopId(u32 id) {
  std::lock_guard lock(g_mutex);
  for (auto& s : g_sounds) {
    if (s->id == id) {
      s->stop = true;
    }
  }
}

// Stops every sound started at position `pos` (mDoAud_seDeleteObject).
void WwSeStopPos(const Vec* pos) {
  std::lock_guard lock(g_mutex);
  for (auto& s : g_sounds) {
    if (s->pos_ptr == pos) {
      s->stop = true;
    }
  }
}

// Returns whether a sound is still playing (not stopping).
bool WwSeAlive(u32 handle) {
  std::lock_guard lock(g_mutex);
  const Sound* s = FindHandle(handle);
  return s && !s->stop;
}

// Returns a sound's WW sound id, 0 once it is gone.
u32 WwSeId(u32 handle) {
  std::lock_guard lock(g_mutex);
  const Sound* s = FindHandle(handle);
  return s ? s->id : 0;
}

// The animation layer's volume (0..1), pitch and pan (0..1) on a playing sound;
// < 0 keeps a value.
void WwSeSet(u32 handle, f32 volume, f32 pitch, f32 pan) {
  std::lock_guard lock(g_mutex);
  if (Sound* s = FindHandle(handle)) {
    if (volume >= 0.0f) {
      s->anim_vol = volume;
    }
    if (pitch >= 0.0f) {
      s->anim_pitch = pitch;
    }
    if (pan >= 0.0f) {
      s->anim_pan = pan;
    }
  }
}

// mDoAud_seStart
void WwSound(u32 ww_se, const Vec* pos, u32 param, s8 reverb) {
  // dev: voice SEs not from voiceStart
  static const bool kDevVoiceTraceOn =
      std::getenv("ZM_DEV_VOICETRACE") != nullptr;
  if (kDevVoiceTraceOn && (ww_se & 0xFF00) == 0x1800) {
    ::zm::Dev("voices: WW voice SE {:#x} started as a plain SE", ww_se);
  }
  WwSeStart(ww_se, pos, param, reverb);
}

// mDoAud_linkVoiceStart: voice type -> one of WW's JA_SE_LK_V_* variants
// (sheets/ww_voices.json); one voice at a time, a new line cuts the last.
namespace {
u32 g_voice = 0;  // the last voice's handle (0: none)
}  // namespace
// Returns the last voice's handle (it may have ended).
u32 WwVoiceHandle() { return g_voice; }

void WwVoice(u32 voice, const Vec* pos, s8 reverb) {
  for (const auto* row : sheets::kWw_voicesAll) {
    if (static_cast<u32>(row->voice) != voice) {
      continue;
    }
    u32 ids[8];
    int n = 0;
    for (const char* p = row->se_ids; *p && n < 8;) {
      char* end = nullptr;
      // NOLINTNEXTLINE(runtime/int): std::strtoul's type
      const unsigned long v = std::strtoul(p, &end, 16);
      if (end == p) {
        break;
      }
      ids[n++] = static_cast<u32>(v);
      p = end;
    }
    if (n == 0) {
      break;
    }
    if (g_voice) {
      WwSeStop(g_voice);
    }
    const u32 se = ids[WwRand() % static_cast<u32>(n)];
    g_voice = WwSeStart(se, pos, 0, reverb);
    // dev (ww_link/audio/tp_link_voices.cc proofs)
    static const bool kDevVoiceTraceOn =
        std::getenv("ZM_DEV_VOICETRACE") != nullptr;
    if (kDevVoiceTraceOn) {
      ::zm::Dev("voices: WW voice {} plays {:#x}", voice, se);
    }
    return;
  }
  static std::vector<u32> s_unmapped;
  if (std::find(s_unmapped.begin(), s_unmapped.end(), voice) ==
      s_unmapped.end()) {
    s_unmapped.push_back(voice);
    ::zm::Dev("WW voice {} has no sound (sheets/ww_voices.json)", voice);
  }
}

// mDoAud_setLinkSwordType / ShieldType / BootsType: his gear, for g_link.
void WwAudioLinkSword(s32 type, s32 state) {
  g_link.sword = type, g_link.sword_state = state;
}
void WwAudioLinkShield(s32 type, s32 state) {
  g_link.shield = type, g_link.shield_state = state;
}
void WwAudioLinkBoots(s32 type) { g_link.boots = type; }
// tww JAIZelBasic field_0x45: sword and shield both on his back (footsteps
// rattle)
bool WwAudioGearOnBack() {
  return g_link.sword != 0 && g_link.sword_state == 2 && g_link.shield != 0 &&
         g_link.shield_state == 2;
}
// Returns whether his boots type (mDoAud_setLinkBootsType) is 1.
bool WwAudioHeavyBoots() { return g_link.boots == 1; }

}  // namespace zm
