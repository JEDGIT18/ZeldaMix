// TP's pressed damage as WW Link (agent MINI, 2026-11-23). The Deku Toad
// (d_a_e_dt.cpp:1186) lands on Link and calls daPy_py_c::onPressedDamage(pos,
// angle): TP Link's FLG2_PRESSED_DAMAGE, the place (field_0x3744, in front of
// the Toad's mouth) and facing (field_0x3104) - TP's damage itself comes
// through setPlayerDamage(4, 1). TP's checkDamageAction
// (d_a_alink_damage.inc:511) then puts him there flat on his back
// (commonLargeDamageUpInit(-4): ANM_DMG_FBW held, voice DAMAGE_COMIC, SE
// DAMAGE_LARGE) and procLargeDamageUp keeps him down while the flag stays on
// (1414); no hit counts meanwhile (it returns before the hits), and TP's
// invincibility time only counts once he is up (damageTimerCount). The Toad
// clears the flag when its press time is over (offPressedDamage, e_dt.cpp:1289)
// and he gets up; any TP proc change clears it too (d_a_alink.cpp:15297
// commonProcInit), and already lying in that proc he is not pressed again (its
// init refuses). WW Link never read the flag: he stood on, inside the Toad. WW
// has the same case (procLargeDamageUp_init(-4): ANM_DAMFBUP on his back, rate
// 0, normally 40 frames or the stick): LOOK = WW's, LOGIC = TP's - put at TP's
// place and facing, held down while TP's flag is on, up when it goes.
// Included in player_unit.cc inside namespace ww.

// Before his execute (body.inc)
void ZmPressedPre(daPy_lk_c* b) {
  static bool s_on = false;  // he lies under TP's press
  // the flag came while he lay from another blow (TP: no press; gone with that
  // proc)
  static bool s_other = false;
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr) {
    return;
  }
  const bool flag = a->checkNoResetFlg2(::daPy_py_c::FLG2_PRESSED_DAMAGE);
  const bool up = b->mCurProc == daPy_lk_c::daPyProc_LARGE_DAMAGE_UP_e;
  const bool down = up && b->mProcVar6.m3570 == -4;
  if (s_on) {
    if (flag && down) {
      // (TP: down while the flag is on - no stick escape)
      if (b->mProcVar0.m34D0 < 2) {
        b->mProcVar0.m34D0 = 2;
      }
      // (and back on his back if the stick started the get-up)
      b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e].setRate(0.0f);
      b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e].setFrame(7.0f);
      return;
    }
    // (up from the next frame, WW's get-up)
    if (down && b->mProcVar0.m34D0 > 1) {
      b->mProcVar0.m34D0 = 1;
    }
    // (another proc took him: TP's commonProcInit)
    if (flag) {
      a->offNoResetFlg2(::daPy_py_c::FLG2_PRESSED_DAMAGE);
    }
    s_on = false;
    ::zm::Dev("pressed: released (TP flag {}, proc {:#x}), WW gets up",
              static_cast<int>(flag), static_cast<int>(b->mCurProc));
    return;
  }
  if (!flag) {
    s_other = false;
    return;
  }
  if (s_other && !up) {
    a->offNoResetFlg2(::daPy_py_c::FLG2_PRESSED_DAMAGE);
    s_other = false;
    return;
  }
  if (up) {
    s_other = true;
    return;
  }
  if (!b->procLargeDamageUp_init(-4, 0, 0, 0)) {
    return;
  }
  // (TP: only the place; the wall check runs from where he stood)
  b->current.pos = a->field_0x3744;
  b->shape_angle.y = b->current.angle.y = a->field_0x3104;
  b->speedF = 0.0f;
  b->speed.y = 0.0f;
  // (TP: setPlayerDamage starts the invincibility; WW's time)
  b->mDamageWaitTimer = b->m_HIO->mDam.m.field_0x0;
  b->voiceStart(3);  // TP's DAMAGE_COMIC line (tp_link_voices.cc)
  b->seStartOnlyReverb(JA_SE_LK_DAMAGE_LARGE);
  s_on = true;
  ::zm::Dev(
      "pressed: TP press at ({:.0f}, {:.0f}, {:.0f}) angle {:#x} - WW down on his back",
      a->field_0x3744.x, a->field_0x3744.y, a->field_0x3744.z,
      static_cast<int>(static_cast<u16>(a->field_0x3104)));
}
