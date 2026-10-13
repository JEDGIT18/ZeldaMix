// Wind-Waker-only engine pieces the player code references, declared inside namespace ww (this file
// is included after `namespace ww {` opens). Every entry says what it maps to in TP, or that the
// thing doesn't exist in Twilight Princess (the Great Sea, the ship, the Wind Waker baton...), in
// which case it reports "absent" and the player code takes its ordinary path.
#pragma once

#include "ww/compat/ww_particle_name.hpp"
#include "ww/compat/ww_enums.gen.hpp"

#define ARRAY_SSIZE(o) ((int)(sizeof(o) / sizeof(o[0])))
#define MSG_NO_FOR_ITEM(item_no) ((item_no) + 101)
#define REG4_F(i) (0.0f)

// ---- controller (WW macros over g_mDoCPd_cpadInfo; TP: mDoCPd_c) ----
#define CPad_CHECK_HOLD_A(p) (mDoCPd_c::getHoldA(p))
#define CPad_CHECK_HOLD_B(p) (mDoCPd_c::getHoldB(p))
#define CPad_CHECK_HOLD_X(p) (mDoCPd_c::getHoldX(p))
#define CPad_CHECK_HOLD_Y(p) (mDoCPd_c::getHoldY(p))
#define CPad_CHECK_HOLD_Z(p) (mDoCPd_c::getHoldZ(p))
#define CPad_CHECK_HOLD_L(p) (mDoCPd_c::getHoldL(p))
#define CPad_CHECK_TRIG_A(p) (mDoCPd_c::getTrigA(p))
#define CPad_CHECK_TRIG_B(p) (mDoCPd_c::getTrigB(p))
#define CPad_CHECK_TRIG_X(p) (mDoCPd_c::getTrigX(p))
#define CPad_CHECK_TRIG_Y(p) (mDoCPd_c::getTrigY(p))
#define CPad_CHECK_TRIG_Z(p) (mDoCPd_c::getTrigZ(p))
#define CPad_CHECK_TRIG_L(p) (mDoCPd_c::getTrigL(p))
}  // namespace ww
namespace zm {
bool dev_key_stick(float* x, float* y);  // lab only, devstick.cpp
}  // namespace zm
namespace ww {
inline s16 zm_stick_angle(u32 p) {
    float x, y;
    if (::zm::dev_key_stick(&x, &y)) return s16((0x8000 / 3.1415926f) * atan2f(x, -y));  // as JUTGamePad
    return mDoCPd_c::getStickAngle(p);
}
inline f32 zm_stick_value(u32 p) {
    float x, y;
    if (::zm::dev_key_stick(&x, &y)) return 1.0f;
    return mDoCPd_c::getStickValue(p);
}
#define CPad_GET_STICK_ANGLE(p) (zm_stick_angle(p))
#define CPad_GET_STICK_VALUE(p) (zm_stick_value(p))
inline bool mDoCPd_R_LOCK_BUTTON(u32 p) { return mDoCPd_c::getHoldLockR(p); }
inline bool mDoCPd_R_LOCK_TRIGGER(u32 p) { return mDoCPd_c::getTrigLockR(p); }

// ---- Wind-Waker-only actors: absent in TP (generated stand-ins) ----
#include "ww/compat/ww_absent.gen.hpp"

inline daShip_c* dComIfGp_getShipActor() { return nullptr; }       // no ship in TP
inline fopAc_ac_c* dComIfGp_getCb1Player() { return nullptr; }    // Medli/Makar partner: none
inline BOOL daSea_ChkArea(f32, f32) { return FALSE; }              // no Great Sea
inline f32 daSea_calcWave(f32, f32) { return 0.0f; }
inline u32 dKy_get_seacolor(void*, void*) { return 0; }

// ---- items (WW item classes) ----
inline BOOL isEsa(u8) { return FALSE; }        // bait bag contents: none in TP
inline BOOL isEmono(u8) { return FALSE; }      // spoils bag contents: none in TP
inline BOOL isDaizaItem(u8) { return FALSE; }  // pedestal items: none in TP

// ---- particles: Wind Waker's own JParticle (JPA1) and particle control (d_particle.h), vendored;
// built in particle_tu.cpp. WW Link's effects are WW's own particles from the HD dump (common.jpc). ----
#include "ww/compat/ww_jpa.hpp"
#include "ww/tww/include/d_particle.h"

// ---- mirror shield light (WW d_bg_s_lin_chk.h / d_drawlist.h) ----
class dBgS_MirLightLinChk : public dBgS_LinChk {
public:
    dBgS_MirLightLinChk() { OnAll(); }
};

class dDlst_mirrorPacket : public J3DPacket {
public:
    void init(ResTIMG*) {}
    void update(Mtx, u8, f32 = 0.0f) {}
    virtual void draw() {}
};

// ---- animation-driven sounds (WW JAIZelAnime): TP drives Link's sounds through Z2; mapped by the
// sounds sheet. Inert for now. ----
class JAIZelAnime {
public:
    void initActorAnimSound(void*, f32, u8) {}
    void setAnimSound(Vec*, f32, f32, u32, s8) {}
    void setPlayPosition(f32) {}
    void stop() {}
};
