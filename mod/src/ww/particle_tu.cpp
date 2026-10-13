// Wind Waker's particle runtime (zeldaret/tww JParticle, JPA1) and particle control (d_particle),
// vendored under mod/ww/tww and compiled into the mod inside namespace ww. TP's own JParticle is the
// later JPA2 and cannot read Wind Waker HD's .jpc files; WW Link's particles run on this copy.

#include <vector>

#include "mod.hpp"  // before the game headers (fmt)
#include "ww/compat/pre.hpp"
#include "JSystem/JKernel/JKRExpHeap.h"

// tww's version switches, as in player_tu.cpp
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
#include "ww/compat/ww_only.hpp"  // WW's JParticle and d_particle headers, among the rest
#include "ww/compat/ww_engine.hpp"

// Each tww file has its own file-local `dummy` (string-pool padding); one translation unit here.
#define dummy dummy_JPAMath
#include "ww/tww/src/JParticle/JPAMath.cpp"
#undef dummy
#define dummy dummy_JPATexture
#include "ww/tww/src/JParticle/JPATexture.cpp"
#undef dummy
#define dummy dummy_JPAKeyBlock
#include "ww/tww/src/JParticle/JPAKeyBlock.cpp"
#undef dummy
#define dummy dummy_JPAFieldBlock
#include "ww/tww/src/JParticle/JPAFieldBlock.cpp"
#undef dummy
#define dummy dummy_JPADynamicsBlock
#include "ww/tww/src/JParticle/JPADynamicsBlock.cpp"
#undef dummy
#define dummy dummy_JPABaseShape
#include "ww/tww/src/JParticle/JPABaseShape.cpp"
#undef dummy
#define dummy dummy_JPAExtraShape
#include "ww/tww/src/JParticle/JPAExtraShape.cpp"
#undef dummy
#define dummy dummy_JPASweepShape
#include "ww/tww/src/JParticle/JPASweepShape.cpp"
#undef dummy
#define dummy dummy_JPAExTexShape
#include "ww/tww/src/JParticle/JPAExTexShape.cpp"
#undef dummy
#define dummy dummy_JPAResourceManager
#include "ww/tww/src/JParticle/JPAResourceManager.cpp"
#undef dummy
#define dummy dummy_JPAEmitterLoader
#include "ww/tww/src/JParticle/JPAEmitterLoader.cpp"
#undef dummy
#define dummy dummy_JPAField
#include "ww/tww/src/JParticle/JPAField.cpp"
#undef dummy
#define dummy dummy_JPAParticle
#include "ww/tww/src/JParticle/JPAParticle.cpp"
#undef dummy
#define dummy dummy_JPAEmitter
#include "ww/tww/src/JParticle/JPAEmitter.cpp"
#undef dummy
#define dummy dummy_JPAEmitterManager
#include "ww/tww/src/JParticle/JPAEmitterManager.cpp"
#undef dummy
#define dummy dummy_JPADrawSetupTev
#include "ww/tww/src/JParticle/JPADrawSetupTev.cpp"
#undef dummy
#define dummy dummy_JPADrawVisitor
#include "ww/tww/src/JParticle/JPADrawVisitor.cpp"
#undef dummy
#define dummy dummy_JPADraw
#include "ww/tww/src/JParticle/JPADraw.cpp"
#undef dummy
#include "ww/compat/ww_smoke_draw.inc"  // dPa_smokePcallBack::draw, which tww never decompiled
#define dummy dummy_d_particle
#include "ww/tww/src/d_particle.cpp"
#undef dummy
#include "ww/compat/ww_particle_name_tables.inc"

// ---- the one particle control WW Link's code talks to (dComIfGp_particle_* in ww_engine.hpp) ----
namespace {
dPa_control_c* g_particleControl = NULL;
JKRSolidHeap* g_particleHeap = NULL;
u8* g_jpcData = NULL;  // common.jpc: JPA keeps pointers into it, so it lives as long as the control
bool g_particleFailed = false;

// Draws WW's particle groups in TP's frame, where WW's mDoGph_Painter does: after the translucent list.
class ParticlePacket : public J3DPacket {
public:
    void draw() override {
        if (!g_particleControl) return;
        view_class* view = ::dComIfGd_getView();
        if (!view) return;
        JPADrawInfo info(view->viewMtx, view->fovy, view->aspect);
        // dev: is the packet drawn, and with what
        static int s_draws = 0;
        if (JPAEmitterManager* m = dPa_control_c::getEmitterManager(); m && m->getParticleNumber() > 0 && s_draws++ % 10 == 0) {
            ::zm::dev("WW particles draw: {} particles, fovy {:.1f} aspect {:.2f} view t ({:.0f},{:.0f},{:.0f})",
                m->getParticleNumber(), view->fovy, view->aspect, view->viewMtx[0][3], view->viewMtx[1][3], view->viewMtx[2][3]);
            for (int g = 0; g < 16; g++) {
                for (JSULink<JPABaseEmitter>* l = m->mEmtrGroup[g].getFirst(); l; l = l->getNext()) {
                    JPABaseEmitter* e = l->getObject();
                    JGeometry::TVec3<f32> p;
                    e->getGlobalTranslation(p);
                    GXColor gp, ge;
                    e->getBasePrmColor(gp);
                    e->getBaseEnvColor(ge);
                    ::zm::dev("  group {} emitter at ({:.0f},{:.0f},{:.0f}) particles {} alpha {} draw {} gprm {},{},{} genv {},{},{}", g, p.x, p.y, p.z,
                        e->getParticleList()->getNumLinks(), int(e->getGlobalAlpha()), int(e->isDraw()),
                        gp.r, gp.g, gp.b, ge.r, ge.g, ge.b);
                    if (JSULink<JPABaseParticle>* pl = e->getParticleList()->getFirst()) {
                        JPABaseParticle* pt = pl->getObject();
                        JPADrawParams* dp = pt->getDrawParamPPtr();
                        JGeometry::TVec3<f32> gp;
                        pt->getGlobalPosition(gp);
                        ::zm::dev("    ptcl at ({:.0f},{:.0f},{:.0f}) scale {:.2f}x{:.2f} alphaOut {:.2f} prm {},{},{},{} env {},{},{},{} tex {}",
                            gp.x, gp.y, gp.z, dp->mScaleX, dp->mScaleY, dp->mAlphaOut, dp->mPrmColor.r, dp->mPrmColor.g,
                            dp->mPrmColor.b, dp->mPrmColor.a, dp->mEnvColor.r, dp->mEnvColor.g, dp->mEnvColor.b,
                            dp->mEnvColor.a, dp->mTexIdx);
                    }
                }
            }
        }
        // GameCube defaults WW's JParticle assumes but never sets: TP's materials leave TEV swap
        // tables/modes behind, which turns intensity textures into one channel (red)
        for (int i = 0; i < GX_MAX_TEVSWAP; i++) {
            GXSetTevSwapModeTable(GXTevSwapSel(i), GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
        }
        for (int i = 0; i < GX_MAX_TEVSTAGE; i++) {
            GXSetTevSwapMode(GXTevStageID(i), GX_TEV_SWAP0, GX_TEV_SWAP0);
        }
        g_particleControl->drawNormal(&info);
        g_particleControl->drawNormalP1(&info);
        g_particleControl->drawToon(&info);
        g_particleControl->drawToonP1(&info);
        GXSetClipMode(GX_CLIP_ENABLE);
        j3dSys.reinitGX();
    }
};
ParticlePacket g_particlePacket;
}  // namespace

dPa_control_c* ww_particle_control() { return g_particleControl; }

// dev: each WW particle ID's first spawn (which moves use which effects, and whether they exist)
JPABaseEmitter* ww_particle_trace(u16 particleID, JPABaseEmitter* emitter) {
    static std::vector<u16> s_seen;
    if (std::find(s_seen.begin(), s_seen.end(), particleID) == s_seen.end()) {
        s_seen.push_back(particleID);
        ::zm::dev("WW particle {:#06x} first spawn: {}", particleID, emitter ? "ok" : "no emitter");
    }
    return emitter;
}

JKRSolidHeap* ww_particle_heap() {
    // WW: 0x16E800 from the system heap; on PC (64-bit) the emitter and particle pools are bigger
    if (!g_particleHeap) g_particleHeap = ::mDoExt_createSolidHeapFromGame(0x400000, 0x20);
    return g_particleHeap;
}
}  // namespace ww

namespace zm {
// Loads Wind Waker's common particles (charge sparks, spin swirl, hit sparks...) once.
bool ww_particles_init() {
    using namespace ww;
    if (g_particleControl) return true;
    if (g_particleFailed) return false;
    g_particleFailed = true;  // until it succeeds: one attempt
    const std::string path = hd_cache_dir() + "/particle/common.jpc";
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) {
        mods::log::warn("WW particles: {} missing", path);
        return false;
    }
    std::fseek(f, 0, SEEK_END);
    const long size = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    JKRHeap* game = ::mDoExt_getGameHeap();
    g_jpcData = static_cast<u8*>(game->alloc(u32(size), 0x20));
    if (!g_jpcData || std::fread(g_jpcData, 1, size_t(size), f) != size_t(size)) {
        std::fclose(f);
        mods::log::error("WW particles: could not load {} ({} bytes)", path, size);
        return false;
    }
    std::fclose(f);
    g_particleControl = new ww::dPa_control_c();
    if (!g_particleControl->getHeap()) {
        mods::log::error("WW particles: no heap");
        return false;
    }
    g_particleControl->createCommon(g_jpcData);
    g_particleFailed = false;
    mods::log::info("WW particles: common.jpc loaded ({} KB), heap {} KB free", size >> 10,
        g_particleHeap ? g_particleHeap->getTotalFreeSize() >> 10 : 0);
    ::zm::dev("WW particles ready: common.jpc {} KB", size >> 10);
    return true;
}

// Once per frame, after WW Link's code ran (WW: dComIfGp_particle_calc3D in the play scene).
void ww_particles_calc() {
    if (!ww::g_particleControl) return;
    ww::g_particleControl->calc3D();
    // dev: live emitters / particles when the count changes
    static u32 s_lastEmitters = 0;
    if (ww::JPAEmitterManager* m = ww::dPa_control_c::getEmitterManager()) {
        const u32 n = m->getEmitterNumber();
        if (n != s_lastEmitters) {
            ::zm::dev("WW particles: {} emitters, {} particles", n, m->getParticleNumber());
            s_lastEmitters = n;
        }
    }
}

// Draw phase: queues WW's particles into TP's translucent list, sorted at sortPos.
void ww_particles_queue(cXyz sortPos) {
    if (ww::g_particleControl) ::dComIfGd_entryZSortXluList(&ww::g_particlePacket, sortPos);
}

// Before WW Link's body goes away: his emitters hold callbacks that live in the body.
void ww_particles_clear() {
    if (ww::g_particleControl && ww::dPa_control_c::getEmitterManager()) {
        ww::dPa_control_c::getEmitterManager()->forceDeleteAllEmitter();
    }
}
}  // namespace zm
