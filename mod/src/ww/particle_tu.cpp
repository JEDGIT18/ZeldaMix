// Wind Waker's particle runtime (zeldaret/tww JParticle, JPA1) and particle control (d_particle),
// vendored under mod/ww/tww and compiled into the mod inside namespace ww. TP's own JParticle is the
// later JPA2 and cannot read Wind Waker HD's .jpc files; WW Link's particles run on this copy.

#include "mod.hpp"  // before the game headers (fmt)
#include "ww/compat/pre.hpp"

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
#define dummy dummy_d_particle
#include "ww/tww/src/d_particle.cpp"
#undef dummy
#include "ww/compat/ww_particle_name_tables.inc"

// The one particle control WW Link's code talks to (dComIfGp_particle_* in ww_engine.hpp)
dPa_control_c* g_particleControl = NULL;
dPa_control_c* ww_particle_control() { return g_particleControl; }
}  // namespace ww
