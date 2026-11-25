// A caught Goron drawn over WW Link's hands (ww/compat/ww_goroncatch.inc
// zm_gc_hold): TP places it at TP Link's hands - the trail Goron in
// daObj_GrA_c::calcCatchPos (drawn moved in its setMtx), Dangoro in its execute
// (glab) - and there it stays for everything else (its collision, TP's throw
// camera, the magnet arena's tilt); only its model is drawn where WW Link holds
// it, back on TP's place by the release, so TP's throw is TP's.

#include "mod.hpp"  // before the game headers: they break fmt otherwise
#include "ww/compat/pre.hpp"

#include "mods/svc/hook.hpp"

#include <cmath>
#include <cstdlib>

#include "d/actor/d_a_obj_gra2.h"
#include "d/actor/d_a_e_gob.h"
#include "d/actor/d_a_cow.h"
#include "d/d_com_inf_game.h"
#include "f_op/f_op_camera_mng.h"

DEFINE_HOOK_SYMBOL("daObj_GrA_c::setMtx", void(daObj_GrA_c*, int), GraSetMtx);
DEFINE_HOOK_SYMBOL("daObj_GrA_c::Draw", int(daObj_GrA_c*), GraDraw);
DEFINE_HOOK_SYMBOL("daObj_GrA_c::graThrowDemo", void(daObj_GrA_c*),
                   GraThrowDemo);
DEFINE_HOOK_SYMBOL("src/d/actor/d_a_e_gob.cpp#daE_GOB_Execute",
                   int(e_gob_class*), GobExecute);
DEFINE_HOOK_SYMBOL("src/d/actor/d_a_e_gob.cpp#daE_GOB_Draw", int(e_gob_class*),
                   GobDraw);
DEFINE_HOOK_SYMBOL("src/d/actor/d_a_cow.cpp#daCow_Execute", int(void*),
                   CowExecute);
DEFINE_HOOK_SYMBOL("daCow_c::Draw", int(daCow_c*), CowDrawFn);

namespace ww {
// ww_goroncatch.inc
// Where WW Link holds a caught Goron, goat or cow. zm_gc_hold: where it is
// drawn, from `tp_pos` (weight 0) to over his hands (1); false while not held
// or before his hands are known. zm_gc_hold_w: that weight. zm_gc_hold_turn:
// how far a held animal has turned with him in TP's throw. zm_gc_hold_spot:
// over his hands, whatever the weight. The rest: dev trace and lab switches.
bool zm_gc_hold(fopAc_ac_c* t, const cXyz& tp_pos, cXyz* out);
f32 zm_gc_hold_w(fopAc_ac_c* t);
s16 zm_gc_hold_turn(fopAc_ac_c* t);
void zm_gc_trace_drawn(fopAc_ac_c* t, const cXyz& root, f32 w);
bool zm_gc_hold_spot(fopAc_ac_c* t, cXyz* out);
bool zm_gc_goat_draw_on();
int zm_gc_goat_fly_in();
}  // namespace ww

namespace zm {
namespace {

// Moves every joint matrix of `m` by `d` (after its joints are calculated).
void shift_model(J3DModel* m, const cXyz& d) {
  for (u16 i = 0; i < m->getModelData()->getJointNum(); ++i) {
    MtxP j = m->getAnmMtx(i);
    j[0][3] += d.x;
    j[1][3] += d.y;
    j[2][3] += d.z;
  }
}

// The trail Goron stays where TP holds it - its position, collision, TP's throw
// camera (moved over his head, its collision pushed his body: he hopped round
// it, user); only its model is drawn over his hands: its base matrix moved in
// its own setMtx, before its joints are calculated from it (shifting the
// calculated joints at Draw did nothing - the frame interpolation draws from
// the execute's pose). Placed here, every frame it sets its matrix (TP's
// calcCatchPos hook missed the throw's frames).
void on_gra_set_mtx(ModContext*, void* args, void*, void*) {
  daObj_GrA_c* g = mods::arg<daObj_GrA_c*>(args, 0);
  cXyz held;
  if (g->mpModelMorf == nullptr || !ww::zm_gc_hold(g, g->current.pos, &held)) {
    GraSetMtx::g_orig(g, mods::arg<int>(args, 1));
    if (g->mpModelMorf != nullptr) {
      MtxP j = g->mpModelMorf->getModel()->getAnmMtx(0);
      ww::zm_gc_trace_drawn(g, cXyz(j[0][3], j[1][3], j[2][3]), 0.0f);
    }
    return;
  }
  // (setMtx builds the model's base from its position and calculates the joints
  // at its end: run it from the held place, then put its position - and its
  // stone collision's matrix - back on TP's)
  const cXyz tp = g->current.pos;
  const cXyz d = held - tp;
  g->current.pos = held;
  GraSetMtx::g_orig(g, mods::arg<int>(args, 1));
  g->current.pos = tp;
  if (g->field_0x109c != 0) {  // (setMtx wrote its collision matrix this time)
    g->mBgMtx[0][3] -= d.x;
    g->mBgMtx[1][3] -= d.y;
    g->mBgMtx[2][3] -= d.z;
  }
  {
    MtxP j = g->mpModelMorf->getModel()->getAnmMtx(0);
    ww::zm_gc_trace_drawn(g, cXyz(j[0][3], j[1][3], j[2][3]),
                          ww::zm_gc_hold_w(g));
  }
  // dev
  static const bool s_trace = std::getenv("ZM_DEV_CATCHTRACE") != nullptr;
  if (s_trace) {
    ::zm::dev(
        "catch trace: held Goron TP ({:.0f}, {:.0f}, {:.0f}) -> drawn ({:.0f}, {:.0f}, {:.0f})",
        tp.x, tp.y, tp.z, held.x, held.y, held.z);
  }
}

// TP's throw camera (graThrowDemo: eye 150 up, 200 behind Link, on the Goron's
// place in front of him) looked up into the Goron held over his head and hid
// him: while it is held there, the same view from higher up and further back,
// on the held Goron and him (user: show it over his head, arms up)
void on_gra_throw_demo(ModContext*, void* args, void*, void*) {
  daObj_GrA_c* g = mods::arg<daObj_GrA_c*>(args, 0);
  GraThrowDemo::g_orig(g);
  cXyz held;
  if (g->getDemoMode() == 0 || !ww::zm_gc_hold(g, g->current.pos, &held)) {
    return;
  }
  camera_process_class* cam = dComIfGp_getCamera(dComIfGp_getPlayerCameraID(0));
  if (cam == nullptr) {
    return;
  }
  cXyz center = (g->mDemoCamCenter + held) * 0.5f;
  cXyz back = g->mDemoCamEye - g->mDemoCamCenter;
  back.y = 0.0f;
  const f32 len = back.abs();
  if (len > 1.0f) {
    back *= 260.0f / len;
  }
  cXyz eye = g->mDemoCamEye + back;
  eye.y += 60.0f;
  cam->mCamera.Set(center, eye, g->mDemoCamFovy, 0);
}

// A goat / cow held over his head (TP's daCow catch and throw): its execute -
// position, collision, attention, its pose - stays TP's; only where its body
// (joint 1) is drawn moves. Lifted onto his hands, held there level and turning
// with him up to TP's release, then joined onto TP's own flight over its first
// frames: forward from over his head to where TP flies it (user: easing it back
// to TP's hold before the release cocked it back behind him, "jarring")
struct CowDraw {
  unsigned id = 0;
  bool cap = false;  // its body against its base, taken as the lift starts
  Mtx body_on_base;
  Mtx last_held;  // its body as last drawn held
  bool held = false;
  // fopAcStts_CULL_e cleared while cow_draw_body shifts baseTRMtx
  bool had_cull = false;
  int post = -1;  // TP flight frames since the release (-1: none)
};
CowDraw s_cow;  // the one animal held (or flying out of his hands)

void rot_only(CMtxP m, Mtx out) {  // (its rotation, columns unit length)
  for (int c = 0; c < 3; ++c) {
    const f32 l =
        std::sqrt(m[0][c] * m[0][c] + m[1][c] * m[1][c] + m[2][c] * m[2][c]);
    for (int r = 0; r < 3; ++r) {
      out[r][c] = l > 0.0001f ? m[r][c] / l : m[r][c];
    }
  }
  out[0][3] = m[0][3];
  out[1][3] = m[1][3];
  out[2][3] = m[2][3];
}
// rotation slerp, position lerp
void mtx_blend(CMtxP a, CMtxP b, f32 k, Mtx out) {
  Mtx ra, rb;
  rot_only(a, ra);
  rot_only(b, rb);
  Quaternion qa, qb, q;
  C_QUATMtx(&qa, ra);
  C_QUATMtx(&qb, rb);
  C_QUATSlerp(&qa, &qb, &q, k);
  C_MTXQuat(out, &q);
  for (int r = 0; r < 3; ++r) {
    out[r][3] = a[r][3] + (b[r][3] - a[r][3]) * k;
  }
}
// its joints calculated again so its body is drawn at draw_mtx (its joint 0
// left to the animation: TP's flight placement of it is in draw_mtx)
void cow_draw_body(daCow_c* c, CMtxP draw_mtx) {
  const u8 ji = c->mJointIndex;
  const cXyz jp = c->mJointPos;
  const cXyz pos = c->current.pos;
  c->mJointIndex = 0;
  J3DModel* m = c->mpMorf->getModel();
  Mtx id, joint_mtx, joint_inv, base;
  MTXIdentity(id);
  m->setBaseTRMtx(id);
  c->mpMorf->modelCalc();
  MTXCopy(m->getAnmMtx(1), joint_mtx);
  MTXInverse(joint_mtx, joint_inv);
  MTXConcat(draw_mtx, joint_inv, base);
  m->setBaseTRMtx(base);
  c->mpMorf->modelCalc();
  c->mJointIndex = ji;
  c->mJointPos = jp;
  c->current.pos = pos;
}

// After daCow_Execute: where its body is drawn, as above (held: blended from
// TP's pose up onto his hands; just released: blended back onto TP's flight
// over zm_gc_goat_fly_in frames). Returns TP's result.
int on_cow_execute_impl(daCow_c* c) {
  const int r = CowExecute::g_orig(c);
  // dev: where TP's throw puts it
  static const bool s_trace = std::getenv("ZM_DEV_CATCHTRACE") != nullptr;
  if (s_trace && c->mpMorf != nullptr && c->mCrazy == daCow_c::Crazy_Throw &&
      c->mExecute <= 3) {
    static u8 s_lastExec = 0xFF;
    static int s_n = 0;
    fopAc_ac_c* pl = daPy_getPlayerActorClass();
    if (pl != nullptr && c->current.pos.absXZ(pl->current.pos) < 800.0f &&
        (c->mExecute != s_lastExec || (s_n++ % 3) == 0)) {
      MtxP j = c->mpMorf->getModel()->getAnmMtx(0);
      const cXyz jp(j[0][3], j[1][3], j[2][3]);
      ::zm::dev(
          "catch trace: thrown goat exec {} frame {:.0f} pos rel yaw {:#x} dist {:.0f} root rel yaw {:#x} dist {:.0f} (Link shape {:#x})",
          static_cast<int>(c->mExecute), c->mpMorf->getFrame(),
          static_cast<u16>(static_cast<s16>(
              cLib_targetAngleY(&pl->current.pos, &c->current.pos) -
              pl->shape_angle.y)),
          c->current.pos.absXZ(pl->current.pos),
          static_cast<u16>(static_cast<s16>(
              cLib_targetAngleY(&pl->current.pos, &jp) - pl->shape_angle.y)),
          jp.absXZ(pl->current.pos), static_cast<u16>(pl->shape_angle.y));
    }
    // TP's release: its move from where it was caught, in its own frame
    if (c->mExecute == 1 && s_lastExec == 0) {
      cXyz d = c->current.pos - c->mTarget;
      mDoMtx_stack_c::YrotS(static_cast<s16>(-c->shape_angle.y));
      mDoMtx_stack_c::multVecSR(&d, &d);
      ::zm::dev(
          "catch trace: thrown goat released, moved ({:.0f}, {:.0f}, {:.0f}) in its frame, action {} (shape {:#x})",
          d.x, d.y, d.z, static_cast<int>(c->mAction),
          static_cast<u16>(c->shape_angle.y));
    }
    s_lastExec = c->mExecute;
  }
  if (c->mpMorf == nullptr) {
    return r;
  }
  J3DModel* m = c->mpMorf->getModel();
  const unsigned id = static_cast<unsigned>(fopAcM_GetID(c));
  cXyz held;
  const bool holding = ww::zm_gc_hold(c, c->current.pos, &held);
  // dev: the old way (its base over his hands, eased back to TP's before the
  // release)
  if (!ww::zm_gc_goat_draw_on()) {
    if (holding) {
      const f32 w = ww::zm_gc_hold_w(c);
      csXyz ang = c->mSavedAngle;
      ang.x = static_cast<s16>(static_cast<f32>(ang.x) * (1.0f - w));
      ang.y = static_cast<s16>(
          ang.y +
          static_cast<int>(static_cast<f32>(ww::zm_gc_hold_turn(c)) * w));
      const cXyz joint_pos = c->mJointPos;
      const cXyz pos = c->current.pos;
      mDoMtx_stack_c::transS(held);
      mDoMtx_stack_c::ZXYrotM(c->mGroundTransform);
      mDoMtx_stack_c::ZXYrotM(ang);
      m->setBaseTRMtx(mDoMtx_stack_c::get());
      c->mpMorf->modelCalc();
      c->mJointPos = joint_pos;
      c->current.pos = pos;
    }
    MtxP j = m->getAnmMtx(1);
    ww::zm_gc_trace_drawn(c, cXyz(j[0][3], j[1][3], j[2][3]),
                          holding ? ww::zm_gc_hold_w(c) : 0.0f);
    return r;
  }
  // (held: how far up; after the release: how far still from TP's flight)
  f32 k = 0.0f;
  Mtx draw_mtx;
  if (holding) {
    // (the lift starts: its body against TP's base for it)
    if (!s_cow.cap || s_cow.id != id) {
      s_cow.id = id;
      s_cow.cap = true;
      Mtx base, inv;
      mDoMtx_stack_c::transS(c->current.pos);
      mDoMtx_stack_c::ZXYrotM(c->mGroundTransform);
      mDoMtx_stack_c::ZXYrotM(c->mSavedAngle);
      MTXCopy(mDoMtx_stack_c::get(), base);
      MTXInverse(base, inv);
      MTXConcat(inv, m->getAnmMtx(1), s_cow.body_on_base);
    }
    ww::zm_gc_hold_spot(c, &held);
    csXyz ang = c->mSavedAngle;  // (level, turning with him)
    ang.x = 0;
    ang.y = static_cast<s16>(ang.y + ww::zm_gc_hold_turn(c));
    mDoMtx_stack_c::transS(held);
    mDoMtx_stack_c::ZXYrotM(c->mGroundTransform);
    mDoMtx_stack_c::ZXYrotM(ang);
    Mtx hold;
    MTXConcat(mDoMtx_stack_c::get(), s_cow.body_on_base, hold);
    k = ww::zm_gc_hold_w(c);
    mtx_blend(m->getAnmMtx(1), hold, k, draw_mtx);
    MTXCopy(draw_mtx, s_cow.last_held);
    s_cow.held = true;
    s_cow.post = -1;
  } else if (s_cow.held && s_cow.id == id &&
             c->mCrazy == daCow_c::Crazy_Throw &&
             c->mExecute != daCow_c::Execute_0 &&
             s_cow.post + 1 < ww::zm_gc_goat_fly_in()) {
    // (TP flies it: from where he held it onto TP's flight, smoothly)
    ++s_cow.post;
    f32 t = static_cast<f32>(s_cow.post + 1) /
            static_cast<f32>(ww::zm_gc_goat_fly_in());
    t = t * t * (3.0f - 2.0f * t);
    k = 1.0f - t;
    mtx_blend(m->getAnmMtx(1), s_cow.last_held, k, draw_mtx);
  } else {
    if (s_cow.id == id) {
      if (s_cow.had_cull) {
        fopAcM_OnStatus(c, fopAcStts_CULL_e);
        s_cow.had_cull = false;
      }
      s_cow.held = false;
      s_cow.cap = false;
      s_cow.post = -1;
    }
    MtxP j = m->getAnmMtx(1);
    ww::zm_gc_trace_drawn(c, cXyz(j[0][3], j[1][3], j[2][3]), 0.0f);
    return r;
  }
  // cow_draw_body sets baseTRMtx = draw_mtx * joint_inv, which shifts the
  // actor's cullMtx away from its visible body during Animation_FallR/L's root
  // motion; disable frustum culling while overridden so TP's goat-throw camera
  // cut never culls the held/blending cow (TP does the same in
  // executeCrazyWait).
  if (fopAcM_CheckStatus(c, fopAcStts_CULL_e)) {
    fopAcM_OffStatus(c, fopAcStts_CULL_e);
    s_cow.had_cull = true;
  }
  cow_draw_body(c, draw_mtx);
  MtxP j = m->getAnmMtx(1);
  ww::zm_gc_trace_drawn(c, cXyz(j[0][3], j[1][3], j[2][3]), k);
  return r;
}
// Replaces daCow_Execute (on_cow_execute_impl).
void on_cow_execute(ModContext*, void* args, void* retval, void*) {
  const int r =
      on_cow_execute_impl(static_cast<daCow_c*>(mods::arg<void*>(args, 0)));
  if (retval) {
    *static_cast<int*>(retval) = r;
  }
}

// Dangoro: only drawn over his hands - its execute's model matrices moved after
// it; its position stays TP's (Goron Mines' tilting magnet arena tilts by where
// Dangoro is: moved over WW Link's head, near the edge, it tipped TP Link off
// before the release - user: "Dangoro isn't falling in lava")
int on_gob_execute(ModContext*, void* args, void* retval, void*) {
  e_gob_class* e = mods::arg<e_gob_class*>(args, 0);
  const int r = GobExecute::g_orig(e);
  cXyz held;
  if (ww::zm_gc_hold(e, e->current.pos, &held) && e->mpModelMorf != nullptr) {
    const cXyz d = held - e->current.pos;
    shift_model(e->mpModelMorf->getModel(), d);
  }
  if (retval) {
    *static_cast<int*>(retval) = r;
  }
  return r;
}
// Replaces daE_GOB_Execute (on_gob_execute).
void on_gob_execute_hook(ModContext* c, void* args, void* retval, void* u) {
  on_gob_execute(c, args, retval, u);
}

// Held Goron / Dangoro / cow shadow (R15): TP's Draw calls dComIfGd_setShadow
// at current.pos (TP's in-front hold spot); shift only current.pos X/Z to the
// overhead held spot during Draw (keeping TP's ground-level Y so shadow
// height/density in dDlst_shadowControl_c::setReal stays full-strength) and
// restore current.pos immediately afterward.
void on_gra_draw(ModContext*, void* args, void* retval, void*) {
  daObj_GrA_c* g = mods::arg<daObj_GrA_c*>(args, 0);
  cXyz held;
  const bool moved = ww::zm_gc_hold(g, g->current.pos, &held);
  const cXyz tp = g->current.pos;
  if (moved) {
    g->current.pos.x = held.x;
    g->current.pos.z = held.z;
  }
  const int r = GraDraw::g_orig(g);
  if (moved) {
    g->current.pos = tp;
  }
  if (retval) {
    *static_cast<int*>(retval) = r;
  }
}

// The same for Dangoro's draw (daE_GOB_Draw).
void on_gob_draw(ModContext*, void* args, void* retval, void*) {
  e_gob_class* e = mods::arg<e_gob_class*>(args, 0);
  cXyz held;
  const bool moved = ww::zm_gc_hold(e, e->current.pos, &held);
  const cXyz tp = e->current.pos;
  if (moved) {
    e->current.pos.x = held.x;
    e->current.pos.z = held.z;
  }
  const int r = GobDraw::g_orig(e);
  if (moved) {
    e->current.pos = tp;
  }
  if (retval) {
    *static_cast<int*>(retval) = r;
  }
}

// The same for a goat's / cow's draw (daCow_c::Draw).
void on_cow_draw(ModContext*, void* args, void* retval, void*) {
  daCow_c* c = mods::arg<daCow_c*>(args, 0);
  cXyz held;
  const bool moved = ww::zm_gc_hold(c, c->current.pos, &held);
  const cXyz tp = c->current.pos;
  if (moved) {
    c->current.pos.x = held.x;
    c->current.pos.z = held.z;
  }
  const int r = CowDrawFn::g_orig(c);
  if (moved) {
    c->current.pos = tp;
  }
  if (retval) {
    *static_cast<int*>(retval) = r;
  }
}
}  // namespace

// Installs the hooks above; a hook that fails only logs a warning.
ModResult install_goroncatch_hooks(ModError* error) {
  (void)error;
  // (optional: without them the Goron stays where TP Link holds it)
  if (mods::hook::replace<GobExecute>(on_gob_execute_hook) != MOD_OK) {
    mods::log::warn("goron catch: no daE_GOB_Execute hook");
  }
  if (mods::hook::replace<GobDraw>(on_gob_draw) != MOD_OK) {
    mods::log::warn("goron catch: no daE_GOB_Draw hook");
  }
  if (mods::hook::replace<CowExecute>(on_cow_execute) != MOD_OK) {
    mods::log::warn("goron catch: no daCow_Execute hook");
  }
  if (mods::hook::replace<CowDrawFn>(on_cow_draw) != MOD_OK) {
    mods::log::warn("goron catch: no daCow_c::Draw hook");
  }
  if (mods::hook::replace<GraSetMtx>(on_gra_set_mtx) != MOD_OK) {
    mods::log::warn("goron catch: no daObj_GrA_c::setMtx hook");
  }
  if (mods::hook::replace<GraDraw>(on_gra_draw) != MOD_OK) {
    mods::log::warn("goron catch: no daObj_GrA_c::Draw hook");
  }
  if (mods::hook::replace<GraThrowDemo>(on_gra_throw_demo) != MOD_OK) {
    mods::log::warn("goron catch: no daObj_GrA_c::graThrowDemo hook");
  }
  return MOD_OK;
}
}  // namespace zm
