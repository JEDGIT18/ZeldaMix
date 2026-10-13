// Wind Waker's particle runtime (zeldaret/tww JParticle, JPA1, vendored under mod/ww/tww) compiled
// into the mod inside namespace ww. TP's own JParticle is the later JPA2 and cannot read Wind Waker
// HD's .jpc files; WW Link's particles run on this copy instead.

#include "mod.hpp"  // before the game headers (fmt)
#include "ww/compat/pre.hpp"

#include "JSystem/JMath/JMATrigonometric.h"
#include "JSystem/JMath/JMath.h"
#include "JSystem/JMath/random.h"
#include "JSystem/JSupport/JSUList.h"
#include "JSystem/JUtility/JUTTexture.h"
#include "JSystem/JUtility/TColor.h"
#include "ww/compat/ww_jgeometry.hpp"

// Each tww file has its own file-local `dummy` (string-pool padding); one translation unit here.

namespace ww {
#include "ww/compat/ww_jpa.hpp"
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
}  // namespace ww
