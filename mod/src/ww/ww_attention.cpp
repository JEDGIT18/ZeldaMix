// Wind Waker's Z-target arrow over TP's lock-on target while WW Link plays.
// TP's attention logic (dAttention_c::Run: which actor, lock state, the edge
// flags) stays as it is; only the cursor's look changes. TP draws its own
// cursor models (Always 0x25/0x26: orange/white, bck/bpk/brk/btk + a K0 alpha
// fade); Wind Waker draws one arrow, Always "yazirushi_01", with the yj_in /
// yj_out / yj_scale / yj_loop / yj_delete bck + bpk (tww src/d/d_attention.cpp
// dAttDraw_c, runDrawProc): orange while a target is selectable, squashes and
// turns red on lock (scale), then bobs red (loop). The model and animations
// come from the player's Wind Waker HD dump (Always.bfres, converted to always/
// by hd/convert.cpp).

#include <cstdlib>
#include <string>

#include "mod.hpp"  // before the game headers: they break fmt otherwise

#include "mods/svc/hook.hpp"

#include "JSystem/J3DGraphAnimator/J3DModel.h"
#include "JSystem/J3DGraphLoader/J3DAnmLoader.h"
#include "JSystem/JKernel/JKRHeap.h"
#include "d/d_attention.h"
#include "d/d_com_inf_game.h"
#include "d/d_resorce.h"
#include "f_op/f_op_actor_mng.h"
#include "m_Do/m_Do_ext.h"
#include "m_Do/m_Do_mtx.h"

DEFINE_HOOK(&dAttention_c::Run, AttentionRun);
DEFINE_HOOK(&dAttention_c::Draw, AttentionDraw);

namespace zm {
bool ww_link_active();                    // hooks.cpp
u8* ww_res_load(const std::string& rel);  // ww/resources.cpp
// ww/resources.cpp: the WW resources' heap (null until HD Link is loaded)
JKRHeap* ww_res_heap();

namespace {

// tww dRes_INDEX_ALWAYS_BCK/BPK_YJ_*: the arrow's animations
enum YjAnm { YJ_IN, YJ_OUT, YJ_SCALE, YJ_LOOP, YJ_DELETE, YJ_NUM };
constexpr const char* kYjName[YJ_NUM] = {"yj_in", "yj_out", "yj_scale",
                                         "yj_loop", "yj_delete"};

// One arrow (tww dAttDraw_c): draw[0] = the target, draw[1] = the previous
// target fading out on a switch.
struct Arrow {
  J3DModel* model = nullptr;
  mDoExt_bckAnm bck;
  mDoExt_bpkAnm bpk;
  bool bck_made = false;
  // tww mpAnmClr != NULL: draw[1] draws only while its animation runs
  bool colored = false;
};

// The WW arrow: its model data, animations, two arrows and draw state.
struct Cursor {
  bool tried = false, ready = false;
  J3DModelData* data = nullptr;
  J3DAnmTransform* bck[YJ_NUM] = {};
  J3DAnmColor* bpk[YJ_NUM] = {};
  Arrow arrow[2];
  // tww dAttention_c's own draw bookkeeping (field_0x028, mDrawLockonTargetID,
  // mDrawAttnPos): kept apart from TP's, whose fade-out lasts one frame (TP's
  // yj_out would be cut short)
  int fade = -1;  // -1 off, 0 on a target, 1 fading out
  fpc_ProcID draw_id = fpcM_ERROR_PROCESS_ID_e;
  cXyz draw_pos{0, 0, 0};
  fpc_ProcID last_drawn = fpcM_ERROR_PROCESS_ID_e;
} g_cur;

// Makes `h` the current heap (for J3D's allocations) until the scope ends.
struct HeapScope {
  JKRHeap* prev;
  explicit HeapScope(JKRHeap* h) : prev(h->becomeCurrentHeap()) {}
  ~HeapScope() { prev->becomeCurrentHeap(); }
};

// Lab ZM_DEV_ARROWSCALE: the arrow's scale (default 1).
f32 dev_scale() {
  static const f32 s = [] {
    const char* v = std::getenv("ZM_DEV_ARROWSCALE");
    return v && *v ? static_cast<f32>(std::atof(v)) : 1.0f;
  }();
  return s;
}

// No height offset: Wind Waker HD draws the arrow exactly as GameCube does, its
// model origin (the tip) on attention_info.position (HD dAttDraw_c::draw
// 024EC1C8: transS(pos), no Y offset or scale); the yj_* animations lift and
// squash it from there (tip ~1..49 over the point while locked). TP's lock
// cursor uses the same rule (mAttnCursorOffsetY 0, its tip bobs ~0..42 over the
// point; measured 2026-10-15), so TP's attention positions put the WW arrow
// where TP puts its own: the tip meets the tallest part of the head (TP
// Bokoblin crest) as WWHD's meets its Bokoblin's horn tips.
// ZM_DEV_ARROWLIFT=<units> raises it for side-by-side tuning.
f32 dev_lift() {
  static const f32 y = [] {
    const char* v = std::getenv("ZM_DEV_ARROWLIFT");
    return v && *v ? static_cast<f32>(std::atof(v)) : 0.0f;
  }();
  return y;
}

// Loads the WW arrow and its yj_* animations into the WW resources' heap, the
// first time that heap exists; returns whether they are ready (a failed load
// is not tried again).
bool load() {
  if (g_cur.tried) {
    return g_cur.ready;
  }
  JKRHeap* heap = ww_res_heap();
  if (!heap) {
    return false;  // HD Link not loaded yet: try again later
  }
  g_cur.tried = true;
  u8* bmd = ww_res_load("always/yazirushi_01.bmd");
  if (!bmd) {
    dev("Z-target arrow: always/yazirushi_01.bmd missing (reconvert)");
    return false;
  }
  HeapScope scope(heap);
  g_cur.data = dRes_info_c::loaderBasicBmd('BMDR', bmd);
  if (!g_cur.data) {
    return false;
  }
  for (int i = 0; i < YJ_NUM; ++i) {
    u8* b = ww_res_load(std::string("always/") + kYjName[i] + ".bck");
    u8* p = ww_res_load(std::string("always/") + kYjName[i] + ".bpk");
    g_cur.bck[i] =
        b ? static_cast<J3DAnmTransform*>(J3DAnmLoaderDataBase::load(b))
          : nullptr;
    g_cur.bpk[i] =
        p ? static_cast<J3DAnmColor*>(J3DAnmLoaderDataBase::load(p)) : nullptr;
    if (!g_cur.bck[i] || !g_cur.bpk[i]) {
      dev("Z-target arrow: {} missing", kYjName[i]);
      return false;
    }
  }
  for (Arrow& a : g_cur.arrow) {
    // TP's cursor flags (d_attention.cpp: 0x11000285, material color among them
    // for the bpk)
    a.model = mDoExt_J3DModel__create(g_cur.data, 0x80000, 0x11000285);
    if (!a.model) {
      return false;
    }
  }
  g_cur.ready = true;
  dev("Z-target arrow: WW yazirushi_01 loaded ({} materials, {} joints)",
      g_cur.data->getMaterialNum(), g_cur.data->getJointNum());
  return true;
}

// tww dAttDraw_c::setAnm
void set_anm(int slot, int anm, int mode) {
  Arrow& a = g_cur.arrow[slot];
  HeapScope scope(ww_res_heap());
  a.bck.init(g_cur.bck[anm], TRUE, mode, 1.0f, 0, -1, a.bck_made);
  a.bck_made = true;
  a.bpk.init(g_cur.data, g_cur.bpk[anm], TRUE, mode, 1.0f, 0, -1);
  a.colored = true;
  a.model->forgetMtx();
}

// mDoExt_McaMorf::play: true once a one-shot animation has ended
bool play(int slot) {
  Arrow& a = g_cur.arrow[slot];
  if (!a.bck_made) {
    return false;
  }
  a.bck.play();
  a.bpk.play();
  return a.bck.isStop();
}

// tww dAttention_c::runDrawProc, on TP's attention flags (TP sets them as WW
// did: 8 lock set, 0x10 lock released, 1 new target, 2 switch) and lock state
// (TP mAttnStatus = WW mLockOnState)
void run_draw_proc(dAttention_c* att) {
  if (att->chkFlag(8)) {
    set_anm(0, YJ_SCALE, J3DFrameCtrl::EMode_NONE);
  } else if (att->chkFlag(0x10)) {
    set_anm(0, YJ_DELETE, J3DFrameCtrl::EMode_NONE);
    if (g_cur.fade >= 0) {
      g_cur.fade = 1;
    }
  } else if (att->chkFlag(1)) {
    set_anm(0, YJ_IN, J3DFrameCtrl::EMode_NONE);
  } else if (att->chkFlag(2)) {
    set_anm(0, YJ_IN, J3DFrameCtrl::EMode_NONE);
    set_anm(1, YJ_OUT, J3DFrameCtrl::EMode_NONE);
  } else if (att->mLockonCount <= 0 && g_cur.fade == 0) {
    set_anm(0, YJ_OUT, J3DFrameCtrl::EMode_NONE);
    g_cur.fade = 1;
  }
  if (att->mAttnStatus == dAttention_c::EState_LOCK) {
    if (play(0)) {
      set_anm(0, YJ_LOOP, J3DFrameCtrl::EMode_LOOP);
    }
  } else if (play(0)) {
    g_cur.fade = -1;
  }
  if (play(1)) {
    g_cur.arrow[1].colored = false;
  }
}

// tww dAttDraw_c::draw: billboard at the attention position, in front of the
// scene
void draw_arrow(int slot, const cXyz& pos, Mtx inv_view) {
  Arrow& a = g_cur.arrow[slot];
  if (!a.bck_made) {
    return;
  }
  mDoMtx_stack_c::transS(pos.x, pos.y + dev_lift(), pos.z);
  mDoMtx_stack_c::concat(inv_view);
  a.model->setBaseTRMtx(mDoMtx_stack_c::get());
  const f32 s = dev_scale();
  cXyz scale(s, s, s);
  a.model->setBaseScale(scale);
  a.bck.entry(g_cur.data);
  a.bpk.entry(g_cur.data);
  dComIfGd_setList3Dlast();
  mDoExt_modelUpdateDL(a.model);
  dComIfGd_setList();
}

// tww dAttention_c::Draw. TP's own bookkeeping its Draw would have done is kept
// (target id/pos, field_0x328, the cursor alpha states), so TP's attention runs
// on exactly as with its own cursor.
void ww_draw(dAttention_c* att) {
  fopAc_ac_c* target = att->LockonTarget(0);
  if (target) {
    att->mTargetActorID = fopAcM_GetID(target);
    att->mDrawAttnPos = target->attention_info.position;
    att->field_0x328 = 0;
  }
  for (dAttDraw_c& d : att->draw) {
    // TP's one-frame alpha in/out: done
    if (d.field_0x173 == 2) {
      d.field_0x173 = 3;
    }
  }
  if (dComIfGp_event_runCheck()) {
    return;
  }
  Mtx inv_view;
  cMtx_inverse(dComIfGd_getViewRotMtx(), inv_view);
  if (target) {
    const fpc_ProcID id = fopAcM_GetID(target);
    // no slide between targets
    if (id != g_cur.last_drawn) {
      g_cur.arrow[0].model->forgetMtx();
    }
    g_cur.last_drawn = id;
    draw_arrow(0, target->attention_info.position, inv_view);
    if (att->mLockonCount >= 2 && g_cur.arrow[1].colored) {
      int idx = att->mLockOnOffset == 0 ? att->mLockonCount - 1
                                        : att->mLockOnOffset - 1;
      if (fopAc_ac_c* prev = att->mLockOnList[idx].getActor()) {
        draw_arrow(1, prev->attention_info.position, inv_view);
      }
    }
    g_cur.draw_id = id;
    g_cur.draw_pos = target->attention_info.position;
    g_cur.fade = 0;
  } else if (g_cur.fade > 0) {
    if (fopAc_ac_c* a = fopAcM_SearchByID(g_cur.draw_id)) {
      g_cur.draw_pos = a->attention_info.position;
    }
    draw_arrow(0, g_cur.draw_pos, inv_view);
  }
}

// Hook of dAttention_c::Run: TP's Run, then WW's draw proc while WW Link is
// active.
void on_attention_run(ModContext*, void* args, void* retval, void*) {
  dAttention_c* att = mods::arg<dAttention_c*>(args, 0);
  // Run returns before its runDrawProc
  const bool blocked = att->mAttnBlockTimer != 0;
  const int result = AttentionRun::g_orig(att);
  if (!blocked && ww_link_active() && load()) {
    run_draw_proc(att);
  }
  if (retval) {
    *static_cast<int*>(retval) = result;
  }
}

// Hook of dAttention_c::Draw: the WW arrow instead of TP's cursor while WW Link
// is active and the arrow is loaded.
void on_attention_draw(ModContext*, void* args, void*, void*) {
  dAttention_c* att = mods::arg<dAttention_c*>(args, 0);
  if (!ww_link_active() || !load()) {
    AttentionDraw::g_orig(att);
    return;
  }
  if (att->mAttParam.CheckFlag(dAttParam_c::EFlag_ARROW_OFF)) {
    att->draw[0].field_0x173 = 3;
    att->draw[1].field_0x173 = 3;
    return;
  }
  ww_draw(att);
}

}  // namespace

// Hooks dAttention_c::Run and Draw (called once by install_hooks, hooks.cpp).
ModResult install_attention_hooks(ModError* error) {
  if (mods::hook::replace<AttentionRun>(on_attention_run) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook dAttention_c::Run");
  }
  if (mods::hook::replace<AttentionDraw>(on_attention_draw) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook dAttention_c::Draw");
  }
  return MOD_OK;
}

}  // namespace zm
