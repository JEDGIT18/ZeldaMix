// The bridge between Wind Waker Link's code (namespace ww) and Twilight Princess: identity (the WW
// body acts through daAlink_c), WW-only story flags, particle and sound routing, and handoff requests.

#include <bitset>

#include "mod.hpp"  // before the game headers: they break fmt otherwise
#include "ww/compat/pre.hpp"

#include "d/actor/d_a_alink.h"
#include "d/actor/d_a_e_oc.h"  // dev: lab Bokoblin state

namespace zm {

namespace {
daAlink_c* g_alink = nullptr;         // TP's player while WW Link is active
const void* g_wwBody = nullptr;       // the ww::daPy_lk_c instance
std::bitset<0x10000> g_wwEventBits;   // WW story flags (never TP's save)
bool g_handoffRequested = false;
const char* g_handoffWhy = "";
}  // namespace

void ww_bridge_set(daAlink_c* alink, const void* wwBody) {
    g_alink = alink;
    g_wwBody = wwBody;
}

// TP Link's sword hit material: daAlink_c::checkLightSwordMtrl turns the Light Sword's hits to light
// in the Palace of Twilight and near Shadow Insects; WW Link's hits follow the same rule.
// dev: the lab Bokoblin's action and whether its hurtboxes are on (-1 when it isn't one)
int ww_dev_enemy_state(fpc_ProcID id, bool* tgOn) {
    fopAc_ac_c* a = fopAcM_SearchByID(id);
    if (!a || fopAcM_GetName(a) != fpcNm_E_OC_e) return -1;
    daE_OC_c* e = static_cast<daE_OC_c*>(a);
    *tgOn = e->mSphs_cc[0].ChkTgSet() || e->mSphs_cc[1].ChkTgSet();
    return e->getActionMode();
}

u8 ww_tp_sword_mtrl() {
    if (!g_alink) return dCcD_MTRL_NONE;
    g_alink->checkLightSwordMtrl();
    return g_alink->checkNoResetFlg3(daPy_py_c::FLG3_UNK_100000) ? dCcD_MTRL_LIGHT : dCcD_MTRL_NONE;
}

fopAc_ac_c* ww_tp_actor(const void* actor) {
    if (actor != nullptr && actor == g_wwBody && g_alink != nullptr) return g_alink;
    return (fopAc_ac_c*)actor;
}

fopAc_ac_c* ww_player(int idx) {
    fopAc_ac_c* p = ::dComIfGp_getPlayer(idx);
    if (p != nullptr && p == g_alink && g_wwBody != nullptr) return (fopAc_ac_c*)g_wwBody;
    return p;
}

// TP's maps rely on TP Link's slide rule (daAlink_c::getSlidePolygon): ground marked slide (special
// code 1), or steeper than TP's slide angle (50 degrees) unless marked no-slide (code 2); never on
// ground code 8. Wind Waker only slides on code 1, so WW Link climbed TP's steep banks.
bool ww_tp_slide_ground(f32 normalY, int groundCode, int specialCode) {
    if (groundCode == 8) return false;
    if (specialCode == 1) return true;
    static const f32 s_slideCos = cM_scos(cM_deg2s(daAlinkHIO_slide_c0::m.mSlideAngle));
    return specialCode != 2 && normalY < s_slideCos;
}

bool ww_event_bit(u16 flag) { return g_wwEventBits.test(flag); }
void ww_set_event_bit(u16 flag, bool on) { g_wwEventBits.set(flag, on); }

void ww_request_handoff(const char* why) {
    g_handoffRequested = true;
    g_handoffWhy = why;
}

bool ww_take_handoff_request(const char** why) {
    const bool r = g_handoffRequested;
    if (why) *why = g_handoffWhy;
    g_handoffRequested = false;
    return r;
}

int ww_msg_status(const void*) { return 0; }


}  // namespace zm
