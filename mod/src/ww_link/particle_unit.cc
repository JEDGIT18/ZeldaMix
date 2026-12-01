// Wind Waker's particle runtime (zeldaret/tww JParticle, JPA1) and particle
// control (d_particle), vendored under mod/third_party/tww and compiled into
// the mod inside namespace ww. TP's own JParticle is the later JPA2 and cannot
// read Wind Waker HD's .jpc files; WW Link's particles run on this copy.

#include <cstdlib>
#include <cstring>
#include <vector>

#include "mod.h"  // before the game headers (fmt)
#include "ww_link/player_unit/engine/tp_engine_headers.h"
#include "JSystem/JKernel/JKRExpHeap.h"
#include "tp_player_hooks.h"
#include "ww_link/audio/sound.h"
#include "ww_link/tp_bridge.h"
#include "ww_link/resources.h"
#include "ww_link/particle_unit.h"
#include "ww_link/audio/battle_music.h"
#include "dev_tools/dev_tools.h"
#include "ww_link/ww_items/heros_charm.h"

// tww's version switches, as in player_unit.cc
#undef VERSION
#define VERSION_DEMO 0
#define VERSION_JPN 1
#define VERSION_USA 2
#define VERSION_PAL 3
#define VERSION VERSION_USA
#undef VERSION_SELECT
#define VERSION_SELECT(DEMO, JPN, USA, PAL) (USA)
#undef DEMO_SELECT
#define DEMO_SELECT(DEMO, RETAIL) (RETAIL)

namespace ww {
// WW's JParticle and d_particle headers, among the rest
#include "ww_link/player_unit/engine/ww_only_engine.inc"
#include "ww_link/player_unit/engine/ww_engine_calls.inc"

// Each tww file has its own file-local `dummy` (string-pool padding); one
// translation unit here.
#define dummy dummy_JPAMath
#include "third_party/tww/src/JParticle/JPAMath.cpp"
#undef dummy
#define dummy dummy_JPATexture
#include "third_party/tww/src/JParticle/JPATexture.cpp"
#undef dummy
#define dummy dummy_JPAKeyBlock
#include "third_party/tww/src/JParticle/JPAKeyBlock.cpp"
#undef dummy
#define dummy dummy_JPAFieldBlock
#include "third_party/tww/src/JParticle/JPAFieldBlock.cpp"
#undef dummy
#define dummy dummy_JPADynamicsBlock
#include "third_party/tww/src/JParticle/JPADynamicsBlock.cpp"
#undef dummy
#define dummy dummy_JPABaseShape
#include "third_party/tww/src/JParticle/JPABaseShape.cpp"
#undef dummy
#define dummy dummy_JPAExtraShape
#include "third_party/tww/src/JParticle/JPAExtraShape.cpp"
#undef dummy
#define dummy dummy_JPASweepShape
#include "third_party/tww/src/JParticle/JPASweepShape.cpp"
#undef dummy
#define dummy dummy_JPAExTexShape
#include "third_party/tww/src/JParticle/JPAExTexShape.cpp"
#undef dummy
#define dummy dummy_JPAResourceManager
#include "third_party/tww/src/JParticle/JPAResourceManager.cpp"
#undef dummy
#define dummy dummy_JPAEmitterLoader
#include "third_party/tww/src/JParticle/JPAEmitterLoader.cpp"
#undef dummy
#define dummy dummy_JPAField
#include "third_party/tww/src/JParticle/JPAField.cpp"
#undef dummy
#define dummy dummy_JPAParticle
#include "third_party/tww/src/JParticle/JPAParticle.cpp"
#undef dummy
#define dummy dummy_JPAEmitter
#include "third_party/tww/src/JParticle/JPAEmitter.cpp"
#undef dummy
#define dummy dummy_JPAEmitterManager
#include "third_party/tww/src/JParticle/JPAEmitterManager.cpp"
#undef dummy
#define dummy dummy_JPADrawSetupTev
#include "third_party/tww/src/JParticle/JPADrawSetupTev.cpp"
#undef dummy
#define dummy dummy_JPADrawVisitor
#include "third_party/tww/src/JParticle/JPADrawVisitor.cpp"
#undef dummy
#define dummy dummy_JPADraw
#include "third_party/tww/src/JParticle/JPADraw.cpp"
#undef dummy
// dPa_smokePcallBack::draw, which tww never decompiled
#include "ww_link/player_unit/engine/toon_smoke_draw.inc"
#define dummy dummy_d_particle
#include "third_party/tww/src/d_particle.cpp"
#undef dummy
#include "ww_link/player_unit/engine/ww_particle_name_tables.inc"

// ---- the one particle control WW Link's code talks to (dComIfGp_particle_* in
// ww_engine_calls.inc) ----
namespace {
// Made by zm::WwParticlesInit; null before.
dPa_control_c* g_particle_control = nullptr;
// The control's heap, made by its first WwParticleHeap() call.
JKRSolidHeap* g_particle_heap = nullptr;
// common.jpc: JPA keeps pointers into it, so it lives as long as the control
u8* g_jpc_data = nullptr;
// Loading failed: WwParticlesInit does not try again.
bool g_particle_failed = false;

// Draws WW's particle groups in TP's frame, where WW's mDoGph_Painter does:
// after the translucent list.
class ParticlePacket : public J3DPacket {
 public:
  void draw() override {
    if (!g_particle_control) {
      return;
    }
    view_class* view = ::dComIfGd_getView();
    if (!view) {
      return;
    }
    JPADrawInfo info(view->viewMtx, view->fovy, view->aspect);
    // GameCube defaults WW's JParticle assumes but never sets: TP's materials
    // leave TEV swap tables/modes behind, which turns intensity textures into
    // one channel (red)
    for (int i = 0; i < GX_MAX_TEVSWAP; ++i) {
      GXSetTevSwapModeTable(static_cast<GXTevSwapSel>(i), GX_CH_RED,
                            GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    }
    for (int i = 0; i < GX_MAX_TEVSTAGE; ++i) {
      GXSetTevSwapMode(static_cast<GXTevStageID>(i), GX_TEV_SWAP0,
                       GX_TEV_SWAP0);
    }
    g_particle_control->drawNormal(&info);
    g_particle_control->drawNormalP1(&info);
    g_particle_control->drawToon(&info);
    g_particle_control->drawToonP1(&info);
    GXSetClipMode(GX_CLIP_ENABLE);
    j3dSys.reinitGX();
  }
};
// Queued once a frame by zm::WwParticlesQueue.
ParticlePacket g_particle_packet;
}  // namespace

// Returns the particle control (dComIfGp_particle_* in ww_engine_calls.inc), or
// null before WwParticlesInit made it.
dPa_control_c* WwParticleControl() { return g_particle_control; }

// dev: each WW particle ID's first spawn (which moves use which effects, and
// whether they exist)
JPABaseEmitter* WwParticleTrace(u16 particle_id, JPABaseEmitter* emitter) {
  // dev ZM_DEV_NOPTCL=id,id..: those particles are not shown (which emitter
  // draws what)
  static const std::vector<u16> kHiddenIds = [] {
    std::vector<u16> v;
    if (const char* e = std::getenv("ZM_DEV_NOPTCL")) {
      for (const char* p = e; *p;) {
        v.push_back(
            static_cast<u16>(std::strtoul(p, const_cast<char**>(&p), 0)));
        while (*p == ',' || *p == ' ') {
          ++p;
        }
        if (v.size() > 32) {
          break;
        }
      }
    }
    return v;
  }();
  if (emitter && std::find(kHiddenIds.begin(), kHiddenIds.end(), particle_id) !=
                     kHiddenIds.end()) {
    emitter->becomeInvalidEmitter();
    return nullptr;
  }
  static std::vector<u16> s_seen;
  if (std::find(s_seen.begin(), s_seen.end(), particle_id) == s_seen.end()) {
    s_seen.push_back(particle_id);
    ::zm::Dev("WW particle {:#06x} first spawn: {}", particle_id,
              emitter ? "ok" : "no emitter");
  }
  return emitter;
}

// Returns the heap WW's particle control allocates from (its constructor in
// d_particle.cpp asks), made from TP's game heap on the first call.
JKRSolidHeap* WwParticleHeap() {
  // WW: 0x16E800 from the system heap; on PC (64-bit) the emitter and particle
  // pools are bigger
  if (!g_particle_heap) {
    g_particle_heap = ::mDoExt_createSolidHeapFromGame(0x400000, 0x20);
  }
  return g_particle_heap;
}
}  // namespace ww

namespace zm {
// The Skull Hammer smash's whirl (WW HM_SENPU00, setHammerQuake): drawn here it
// was a pink fan above him and a tall ring wall, which WWHD's clip doesn't show
// (hammer critic r2) - not drawn (dev ZM_DEV_HAMSENPU=1: as WW's code places
// it)
void HammerWhirl(void* emitter, MtxP mtx) {
  auto* e = static_cast<ww::JPABaseEmitter*>(emitter);
  static const bool kDevHamsenpuOn = std::getenv("ZM_DEV_HAMSENPU") != nullptr;
  if (!kDevHamsenpuOn) {
    e->becomeInvalidEmitter();
    return;
  }
  e->setGlobalRTMatrix(mtx);
}

// Loads Wind Waker's common particles (charge sparks, spin swirl, hit
// sparks...) once.
bool WwParticlesInit() {
  using ww::g_jpc_data;
  using ww::g_particle_control;
  using ww::g_particle_failed;
  using ww::g_particle_heap;
  if (g_particle_control) {
    return true;
  }
  if (g_particle_failed) {
    return false;
  }
  g_particle_failed = true;  // until it succeeds: one attempt
  // <string> comes from mod.h: adding it to the top block reorders the
  // object's string literals.
  // NOLINTNEXTLINE(build/include_what_you_use)
  const std::string path = HdCacheDir() + "/particle/common.jpc";
  std::FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) {
    mods::log::warn("WW particles: {} missing", path);
    return false;
  }
  std::fseek(f, 0, SEEK_END);
  const long size = std::ftell(f);  // NOLINT(runtime/int): std::ftell's type
  std::fseek(f, 0, SEEK_SET);
  JKRHeap* game = ::mDoExt_getGameHeap();
  g_jpc_data = static_cast<u8*>(game->alloc(static_cast<u32>(size), 0x20));
  if (!g_jpc_data || std::fread(g_jpc_data, 1, static_cast<size_t>(size), f) !=
                         static_cast<size_t>(size)) {
    std::fclose(f);
    mods::log::error("WW particles: could not load {} ({} bytes)", path, size);
    return false;
  }
  std::fclose(f);
  g_particle_control = new ww::dPa_control_c();
  if (!g_particle_control->getHeap()) {
    mods::log::error("WW particles: no heap");
    return false;
  }
  g_particle_control->createCommon(g_jpc_data);
  g_particle_failed = false;
  // his own stage particles (freeze smoke / sparkles, lava fire: converter's
  // link_scene.jpc) as WW's scene particles, resident (WW Link loads no stage
  // particle files here)
  if (std::FILE* sf = std::fopen(
          (HdCacheDir() + "/particle/link_scene.jpc").c_str(), "rb")) {
    std::fseek(sf, 0, SEEK_END);
    // NOLINTNEXTLINE(runtime/int): std::ftell's type
    const long ssize = std::ftell(sf);
    std::fseek(sf, 0, SEEK_SET);
    u8* sdata =
        ssize > 0 ? static_cast<u8*>(game->alloc(static_cast<u32>(ssize), 0x20))
                  : nullptr;
    if (sdata && std::fread(sdata, 1, static_cast<size_t>(ssize), sf) ==
                     static_cast<size_t>(ssize)) {
      g_particle_control->createRoomScene(sdata);
      ::zm::Dev("WW particles: link_scene.jpc {} bytes", ssize);
    } else if (sdata) {
      game->free(sdata);
    }
    // <cstdio> comes from mod.h: adding it to the top block reorders the
    // object's linker directives.
    // NOLINTNEXTLINE(build/include_what_you_use)
    std::fclose(sf);
  }
  mods::log::info(
      "WW particles: common.jpc loaded ({} KB), heap {} KB free", size >> 10,
      g_particle_heap ? g_particle_heap->getTotalFreeSize() >> 10 : 0);
  ::zm::Dev("WW particles ready: common.jpc {} KB", size >> 10);
  return true;
}

// Once per frame, after WW Link's code ran (WW: dComIfGp_particle_calc3D in the
// play scene).
void WwParticlesCalc() {
  if (!ww::g_particle_control) {
    return;
  }
  ww::g_particle_control->calc3D();
  // dev: live emitters / particles when the count changes
  static u32 s_last_emitters = 0;
  if (ww::JPAEmitterManager* m = ww::dPa_control_c::getEmitterManager()) {
    const u32 n = m->getEmitterNumber();
    if (n != s_last_emitters) {
      ::zm::Dev("WW particles: {} emitters, {} particles", n,
                m->getParticleNumber());
      s_last_emitters = n;
    }
  }
}

// Draw phase: queues WW's particles into TP's translucent list, sorted at
// sort_pos.
void WwParticlesQueue(cXyz sort_pos) {
  if (ww::g_particle_control) {
    ::dComIfGd_entryZSortXluList(&ww::g_particle_packet, sort_pos);
  }
}

// Before WW Link's body goes away: his emitters hold callbacks that live in the
// body.
void WwParticlesClear() {
  if (ww::g_particle_control && ww::dPa_control_c::getEmitterManager()) {
    ww::dPa_control_c::getEmitterManager()->forceDeleteAllEmitter();
  }
}
}  // namespace zm
