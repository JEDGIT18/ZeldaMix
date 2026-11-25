// WW Link's arrows as TP's real arrow processes (sheets/items.json "bow"), as
// his boomerang runs in TP's Gale Boomerang (tp_boomerang.cpp): each arrow he
// nocks is created through TP (daArrow_c, the normal arrow), so TP's enemies,
// targets and switches see TP's arrow (by name, parameter 1 flying / 2 stuck,
// speed); while WW Link is active its execute and draw run WW's arrow
// (ww/compat/ww_actors.inc), whose colliders this process owns.

#include "mod.hpp"  // before the game headers: they break fmt otherwise
#include "ww/compat/pre.hpp"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"
#include "d/actor/d_a_arrow.h"
#include "d/d_bg_s_lin_chk.h"
#include "d/d_com_inf_game.h"

// The process methods (static, called through TP's method table)
DEFINE_HOOK_SYMBOL("src/d/actor/d_a_arrow.cpp#daArrow_execute", int(daArrow_c*),
                   ArrowExecute);
DEFINE_HOOK_SYMBOL("src/d/actor/d_a_arrow.cpp#daArrow_draw", int(daArrow_c*),
                   ArrowDraw);
// (TP's bow on Epona: the ring's bow combos)
DEFINE_HOOK(&daAlink_c::checkNewItemChange, AlinkNewItemChange);

namespace ww {
// ww_actors.inc: false = not one of his
bool zm_shell_execute(fopAc_ac_c* shell);
bool zm_shell_draw(fopAc_ac_c* shell);
// ww_horse.inc: TP Link's own on Epona, drawn as his WW one
J3DModel* zm_horse_shot_hide(fopAc_ac_c* tp, cXyz* keep_scale);
// ww_horse.inc: TP's arrow let go in his first-person bow view on Epona
bool zm_horse_fp_shot();
int zm_horse_arrow_aim();  // ww_horse.inc: (dev) HORSEARROWAIM
// ww_horse.inc: his WW arrow model drawn for this TP arrow
J3DModel* zm_horse_arrow_of(fopAc_ac_c* tp);
// ww_actors.inc: a magic arrow combo on Epona runs WW's arrow with TP's
void zm_horse_arrow_after(fopAc_ac_c* tp);
}  // namespace ww

namespace zm {
// ww_body.inc: his first-person bow view's eye and direction
extern cXyz g_fpEye, g_fpDir;

fopAc_ac_c* tp_arrow_create(const cXyz* pos, int room_no) {
  // normal arrow
  return fopAcM_fastCreate(fpcNm_ARROW_e, 0, pos, room_no, nullptr, nullptr, -1,
                           nullptr, nullptr);
}

void tp_arrow_delete(fopAc_ac_c* shell) { fopAcM_delete(shell); }

namespace {
// TP's arrow let go on Epona in his first-person bow view (WW's on-foot bow
// camera, ww_body.inc ww_bow_camera): TP shoots it from TP Link's bow
// (checkBowCameraArrowPosP: TP's camera sits on that line), parallel to his
// view but from TP Link's higher place - it flew above the view's centre
// (user). As WW's arrow on foot, it is aimed at the view's point instead: the
// first ground / wall along the view within its reach (else the reach's end),
// TP's speed and Epona's push (arrowShooting) kept.
struct HsShot {
  fpc_ProcID id = fpcM_ERROR_PROCESS_ID_e;
  cXyz eye, dir, aim;
  bool done = false;
};
// The arrows shot from that view, by process id, in a ring of 8: each is
// aimed once (HORSEARROWAIM=1), and where it lands is traced.
HsShot s_hsShots[8];
int s_hsShotNext = 0;  // the slot the next one takes
// After TP's arrow execute: a new arrow from that view recorded (and aimed),
// a recorded one that stopped flying traced.
void horse_fp_arrow(daArrow_c* a) {
  // (TP: 1 shot, 2 shot from its aim view)
  const bool flying = fopAcM_GetParam(a) == 1 || fopAcM_GetParam(a) == 2;
  if (flying && ww::zm_horse_fp_shot()) {
    for (HsShot& h : s_hsShots) {
      if (h.id == fopAcM_GetID(a)) {
        return;
      }
    }
    HsShot& h = s_hsShots[s_hsShotNext++ % 8];
    h = HsShot{};
    h.id = fopAcM_GetID(a);
    h.eye = g_fpEye;
    h.dir = g_fpDir;
    cXyz end = g_fpEye + g_fpDir * a->getFlyMax();
    dBgS_LinChk lin;
    lin.Set(&h.eye, &end, a);
    if (dComIfG_Bgsp().LineCross(&lin)) {
      end = *lin.GetCrossP();
    }
    h.aim = end;
    const f32 v = a->field_0x99c;
    const f32 c = cM_scos(a->current.angle.x);
    const cXyz old_dir(c * cM_ssin(a->current.angle.y),
                       cM_ssin(a->current.angle.x),
                       c * cM_scos(a->current.angle.y));
    // (Epona's run: TP adds her speed)
    const cXyz push = a->speed - old_dir * v;
    // (it leaves from his nocked WW arrow, where the view shows it - its
    // model's place in his hand last drawn: the nock end; WW's arrow on foot
    // starts there too)
    if (J3DModel* m = ww::zm_horse_arrow_of(a);
        m != nullptr && ww::zm_horse_arrow_aim() == 1) {
      MtxP k = m->getBaseTRMtx();
      const cXyz nock(k[0][3], k[1][3], k[2][3]);
      if ((nock - a->current.pos).abs() < 150.0f) {
        a->current.pos = a->old.pos = nock;
        a->mStartPos = nock;
      }
    }
    cXyz d = end - a->current.pos;
    if (ww::zm_horse_arrow_aim() == 1 && d.abs() > 1.0f) {
      d.normalizeZP();
      // (drawn on its release frame one length (WW's 65) out along its way:
      // just past his held arrow's head, leaving the bow - from the nock itself
      // it filled the view from the eye, 30 away)
      if (a->mStartPos == a->current.pos) {
        a->current.pos += d * 65.0f;
        a->old.pos = a->current.pos;
      }
      a->speed = d * v + push;
      a->current.angle.y = d.atan2sX_Z();
      a->current.angle.x = d.atan2sY_XZ();
      a->shape_angle.y = a->current.angle.y;
      a->shape_angle.x = static_cast<s16>(-a->current.angle.x);
    }
    const cXyz off = a->current.pos - h.eye;
    ::zm::dev(
        "horse arrow: shot from ({:.0f},{:.0f},{:.0f}) {:.1f} off the view line ({:.1f} above), view point {:.0f} away, aimed {}",
        a->current.pos.x, a->current.pos.y, a->current.pos.z,
        (off - h.dir * off.inprod(h.dir)).abs(),
        (off - h.dir * off.inprod(h.dir)).y, (end - h.eye).abs(),
        ww::zm_horse_arrow_aim());
    return;
  }
  for (HsShot& h : s_hsShots) {
    if (h.id != fopAcM_GetID(a) || h.done || flying) {
      continue;
    }
    h.done = true;
    const cXyz off = a->current.pos - h.eye;
    const cXyz perp = off - h.dir * off.inprod(h.dir);
    ::zm::dev(
        "horse arrow: landed {:.1f} off the view line ({:.1f} above it), {:.0f} from the view point",
        perp.abs(), perp.y, (a->current.pos - h.aim).abs());
  }
}

// Replaces daArrow_execute: an arrow process that is one of his runs WW's
// arrow (ww_actors.inc); any other runs TP's, then the Epona bow fixes
// (horse_fp_arrow, zm_horse_arrow_after).
void on_arrow_execute(ModContext*, void* args, void* retval, void*) {
  daArrow_c* a = mods::arg<daArrow_c*>(args, 0);
  int result = 1;
  if (!ww::zm_shell_execute(a)) {
    result = ArrowExecute::g_orig(a);
    horse_fp_arrow(a);
    ww::zm_horse_arrow_after(a);
  }
  if (retval) {
    *static_cast<int*>(retval) = result;
  }
}

// TP's item change on the other button (checkItemChangeFromButton ->
// checkNewItemChange): a button whose item is not the one in hand changes to it
// - ITEM_PROC_COMMON_CHANGE_ITEM: mSelectItemId = that button, itemEquip
// (take-out), RFLG0_UNK_80 aims again; so on Epona (TP's code runs his bow
// there) his bow <-> Bomb Arrows switch. TP reads the ring's bow + WW magic
// arrow as its plain bow (zm_ww_ring.hpp), so fire <-> ice or plain <-> fire
// were "the same item" to TP (NONE). With the ring's numbers (ww_ring_select)
// they are other items: TP's own check is asked again as for another item (its
// bow in hand set aside for the call), so all its other conditions still apply.
void on_new_item_change(ModContext*, void* args, void* retval, void*) {
  daAlink_c* a = mods::arg<daAlink_c*>(args, 0);
  const u8 btn = mods::arg<u8>(args, 1);
  int r = AlinkNewItemChange::g_orig(a, btn);
  if (r == 0 && btn < 2 && a->mSelectItemId < 2 && btn != a->mSelectItemId &&
      a->mEquipItem == dItemNo_BOW_e &&
      dComIfGp_getSelectItem(btn) == dItemNo_BOW_e &&
      ww_ring_select(btn) != ww_ring_select(a->mSelectItemId)) {
    const u16 keep = a->mEquipItem;
    a->mEquipItem = dItemNo_NONE_e;
    r = AlinkNewItemChange::g_orig(a, btn);
    a->mEquipItem = keep;
    // (TP asks every frame for both buttons; it acts on a press)
    if (a->mItemTrigger & (1 << btn)) {
      ::zm::dev("bow (TP's code): {} pressed, item {:#x} -> {:#x}: change {}",
                btn == 0 ? "X" : "Y",
                static_cast<int>(ww_ring_select(a->mSelectItemId)),
                static_cast<int>(ww_ring_select(btn)), r);
    }
  }
  if (retval) {
    *static_cast<int*>(retval) = r;
  }
}

// Replaces daArrow_draw: his arrows are drawn by WW's arrow. Any other runs
// TP's draw; on Epona, where his WW arrow model is drawn for it
// (zm_horse_shot_hide), TP's model is scaled to 0 for it, then put back.
void on_arrow_draw(ModContext*, void* args, void* retval, void*) {
  daArrow_c* a = mods::arg<daArrow_c*>(args, 0);
  int result = 1;
  if (!ww::zm_shell_draw(a)) {
    cXyz keep;
    J3DModel* hidden = ww::zm_horse_shot_hide(a, &keep);
    result = ArrowDraw::g_orig(a);
    if (hidden) {
      hidden->setBaseScale(keep);
    }
  }
  if (retval) {
    *static_cast<int*>(retval) = result;
  }
}
}  // namespace

ModResult install_arrow_hooks(ModError* error) {
  if (mods::hook::replace<ArrowExecute>(on_arrow_execute) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR, "could not hook daArrow_execute");
  }
  if (mods::hook::replace<ArrowDraw>(on_arrow_draw) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR, "could not hook daArrow_draw");
  }
  if (mods::hook::replace<AlinkNewItemChange>(on_new_item_change) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daAlink_c::checkNewItemChange");
  }
  return MOD_OK;
}

}  // namespace zm
