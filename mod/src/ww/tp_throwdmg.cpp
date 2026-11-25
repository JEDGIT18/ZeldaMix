// TP's throw damage (daPy_py_c::setThrowDamage): rolling Gorons on Death
// Mountain's trail, bosses, the cow, the wrestlers, ~20 TP actors knock Link
// away with it. daAlink_c::setThrowDamage stores the angle, speeds and damage
// and sets end-reset flags (ERFLG0_UNK_40 / UNK_80, + UNK_40000000 = fall,
// ERFLG1_UNK_80 = spat out) that TP Link's checkDamageAction turns into
// procCoLargeDamageInit(-3) next frame. TP Link's code doesn't run while WW
// Link plays (and his execute's end, which clears those flags, doesn't either):
// WW Link takes the knock-back with WW's large damage (ww_throwdmg.inc);
// otherwise (TP running Link: events, wolf, horse) TP's own code does.

#include "mod.hpp"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"

DEFINE_HOOK_SYMBOL("daAlink_c::setThrowDamage",
                   bool(daAlink_c*, s16, f32, f32, int, int, int),
                   AlinkSetThrowDamage);

namespace ww {
// ww_throwdmg.inc
// Queues TP's throw for WW Link's large damage.
void zm_throw_damage_request(s16 angle, f32 h, f32 v, int damage, int any_time,
                             int kind);
}  // namespace ww

namespace zm {
bool ww_link_active();  // hooks.cpp

namespace {
// Replaces daAlink_c::setThrowDamage: TP's own runs first; while WW Link plays,
// the end-reset flags it set are cleared again and the throw goes to him.
void on_set_throw_damage(ModContext*, void* args, void* retval, void*) {
  daAlink_c* self = mods::arg<daAlink_c*>(args, 0);
  const s16 angle = mods::arg<s16>(args, 1);
  const f32 h = mods::arg<f32>(args, 2);
  const f32 v = mods::arg<f32>(args, 3);
  const int damage = mods::arg<int>(args, 4);
  const int any_time = mods::arg<int>(args, 5);
  const int kind = mods::arg<int>(args, 6);
  // (stores them, ends sumo)
  bool r =
      AlinkSetThrowDamage::g_orig(self, angle, h, v, damage, any_time, kind);
  ::zm::dev(
      "setThrowDamage(angle {:#x}, H {:.1f}, V {:.1f}, damage {}, anyTime {}, kind {}) -> {} Link at ({:.0f}, {:.0f}, {:.0f})",
      static_cast<u16>(angle), h, v, damage, any_time, kind,
      ww_link_active() ? "WW" : "TP", self->current.pos.x, self->current.pos.y,
      self->current.pos.z);
  if (ww_link_active()) {
    // stale flags would throw TP Link at the next hand-over (TP clears them at
    // the end of its execute)
    self->mEndResetFlg0 &=
        ~static_cast<u32>(daPy_py_c::ERFLG0_UNK_40 | daPy_py_c::ERFLG0_UNK_80 |
                          daPy_py_c::ERFLG0_UNK_40000000);
    self->mEndResetFlg1 &= ~static_cast<u32>(daPy_py_c::ERFLG1_UNK_80);
    ww::zm_throw_damage_request(angle, h, v, damage, any_time, kind);
  }
  if (retval) {
    *static_cast<bool*>(retval) = r;
  }
}
}  // namespace

ModResult install_throw_damage_hooks(ModError* error) {
  if (mods::hook::replace<AlinkSetThrowDamage>(on_set_throw_damage) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daAlink_c::setThrowDamage");
  }
  return MOD_OK;
}
}  // namespace zm
