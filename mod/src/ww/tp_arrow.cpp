// WW Link's arrows as TP's real arrow processes (sheets/items.json "bow"), as his boomerang runs in
// TP's Gale Boomerang (tp_boomerang.cpp): each arrow he nocks is created through TP (daArrow_c, the
// normal arrow), so TP's enemies, targets and switches see TP's arrow (by name, parameter 1 flying /
// 2 stuck, speed); while WW Link is active its execute and draw run WW's arrow
// (ww/compat/ww_actors.inc), whose colliders this process owns.

#include "mod.hpp"  // before the game headers: they break fmt otherwise
#include "ww/compat/pre.hpp"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_arrow.h"
#include "d/d_bg_s_lin_chk.h"
#include "d/d_com_inf_game.h"

// The process methods (static, called through TP's method table)
DEFINE_HOOK_SYMBOL("src/d/actor/d_a_arrow.cpp#daArrow_execute", int(daArrow_c*), ArrowExecute);
DEFINE_HOOK_SYMBOL("src/d/actor/d_a_arrow.cpp#daArrow_draw", int(daArrow_c*), ArrowDraw);

namespace ww {
bool zm_shell_execute(fopAc_ac_c* shell);  // ww_actors.inc: false = not one of his
bool zm_shell_draw(fopAc_ac_c* shell);
J3DModel* zm_horse_shot_hide(fopAc_ac_c* tp, cXyz* keepScale);  // ww_horse.inc: TP Link's own on Epona, drawn as his WW one
bool zm_horse_fp_shot();   // ww_horse.inc: TP's arrow let go in his first-person bow view on Epona
int zm_horse_arrow_aim();  // ww_horse.inc: (dev) HORSEARROWAIM
J3DModel* zm_horse_arrow_of(fopAc_ac_c* tp);  // ww_horse.inc: his WW arrow model drawn for this TP arrow
void zm_horse_arrow_after(fopAc_ac_c* tp);  // ww_actors.inc: a magic arrow combo on Epona runs WW's arrow with TP's
}  // namespace ww

namespace zm {
extern cXyz g_fpEye, g_fpDir;  // ww_body.inc: his first-person bow view's eye and direction

fopAc_ac_c* tp_arrow_create(const cXyz* pos, int roomNo) {
    return fopAcM_fastCreate(fpcNm_ARROW_e, 0, pos, roomNo, nullptr, nullptr, -1, nullptr, nullptr);  // normal arrow
}

void tp_arrow_delete(fopAc_ac_c* shell) { fopAcM_delete(shell); }

namespace {
// TP's arrow let go on Epona in his first-person bow view (WW's on-foot bow camera, ww_body.inc ww_bow_camera): TP
// shoots it from TP Link's bow (checkBowCameraArrowPosP: TP's camera sits on that line), parallel to his view but
// from TP Link's higher place - it flew above the view's centre (user). As WW's arrow on foot, it is aimed at
// the view's point instead: the first ground / wall along the view within its reach (else the reach's end),
// TP's speed and Epona's push (arrowShooting) kept.
struct HsShot {
    fpc_ProcID id = fpcM_ERROR_PROCESS_ID_e;
    cXyz eye, dir, aim;
    bool done = false;
};
HsShot s_hsShots[8];
int s_hsShotNext = 0;
void horse_fp_arrow(daArrow_c* a) {
    const bool flying = fopAcM_GetParam(a) == 1 || fopAcM_GetParam(a) == 2;  // (TP: 1 shot, 2 shot from its aim view)
    if (flying && ww::zm_horse_fp_shot()) {
        for (HsShot& h : s_hsShots)
            if (h.id == fopAcM_GetID(a)) return;
        HsShot& h = s_hsShots[s_hsShotNext++ % 8];
        h = HsShot{};
        h.id = fopAcM_GetID(a);
        h.eye = g_fpEye;
        h.dir = g_fpDir;
        cXyz end = g_fpEye + g_fpDir * a->getFlyMax();
        dBgS_LinChk lin;
        lin.Set(&h.eye, &end, a);
        if (dComIfG_Bgsp().LineCross(&lin)) end = *lin.GetCrossP();
        h.aim = end;
        const f32 v = a->field_0x99c;
        const f32 c = cM_scos(a->current.angle.x);
        const cXyz oldDir(c * cM_ssin(a->current.angle.y), cM_ssin(a->current.angle.x), c * cM_scos(a->current.angle.y));
        const cXyz push = a->speed - oldDir * v;  // (Epona's run: TP adds her speed)
        // (it leaves from his nocked WW arrow, where the view shows it - its model's place in his hand last drawn:
        // the nock end; WW's arrow on foot starts there too)
        if (J3DModel* m = ww::zm_horse_arrow_of(a); m != nullptr && ww::zm_horse_arrow_aim() == 1) {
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
            // (drawn on its release frame one length (WW's 65) out along its way: just past his held arrow's head,
            // leaving the bow - from the nock itself it filled the view from the eye, 30 away)
            if (a->mStartPos == a->current.pos) {
                a->current.pos += d * 65.0f;
                a->old.pos = a->current.pos;
            }
            a->speed = d * v + push;
            a->current.angle.y = d.atan2sX_Z();
            a->current.angle.x = d.atan2sY_XZ();
            a->shape_angle.y = a->current.angle.y;
            a->shape_angle.x = s16(-a->current.angle.x);
        }
        const cXyz off = a->current.pos - h.eye;
        ::zm::dev("horse arrow: shot from ({:.0f},{:.0f},{:.0f}) {:.1f} off the view line ({:.1f} above), view point {:.0f} away, aimed {}",
                  a->current.pos.x, a->current.pos.y, a->current.pos.z, (off - h.dir * off.inprod(h.dir)).abs(), (off - h.dir * off.inprod(h.dir)).y,
                  (end - h.eye).abs(), ww::zm_horse_arrow_aim());
        return;
    }
    for (HsShot& h : s_hsShots) {
        if (h.id != fopAcM_GetID(a) || h.done || flying) continue;
        h.done = true;
        const cXyz off = a->current.pos - h.eye;
        const cXyz perp = off - h.dir * off.inprod(h.dir);
        ::zm::dev("horse arrow: landed {:.1f} off the view line ({:.1f} above it), {:.0f} from the view point", perp.abs(), perp.y, (a->current.pos - h.aim).abs());
    }
}

void on_arrow_execute(ModContext*, void* args, void* retval, void*) {
    daArrow_c* a = mods::arg<daArrow_c*>(args, 0);
    int result = 1;
    if (!ww::zm_shell_execute(a)) {
        result = ArrowExecute::g_orig(a);
        horse_fp_arrow(a);
        ww::zm_horse_arrow_after(a);
    }
    if (retval) *static_cast<int*>(retval) = result;
}

void on_arrow_draw(ModContext*, void* args, void* retval, void*) {
    daArrow_c* a = mods::arg<daArrow_c*>(args, 0);
    int result = 1;
    if (!ww::zm_shell_draw(a)) {
        cXyz keep;
        J3DModel* hidden = ww::zm_horse_shot_hide(a, &keep);
        result = ArrowDraw::g_orig(a);
        if (hidden) hidden->setBaseScale(keep);
    }
    if (retval) *static_cast<int*>(retval) = result;
}
}  // namespace

ModResult install_arrow_hooks(ModError* error) {
    if (mods::hook::replace<ArrowExecute>(on_arrow_execute) != MOD_OK) {
        return mods::set_error(error, MOD_ERROR, "could not hook daArrow_execute");
    }
    if (mods::hook::replace<ArrowDraw>(on_arrow_draw) != MOD_OK) {
        return mods::set_error(error, MOD_ERROR, "could not hook daArrow_draw");
    }
    return MOD_OK;
}

}  // namespace zm
