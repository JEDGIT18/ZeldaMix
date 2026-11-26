// Knock-back speed from a TP hit (FIXES 2026-11-22). WW turns the hit's vector
// (TgRVec = the attacker's AtVec, its collider's move this frame) into speed
// with no limit: damage |vec| * 0.05 + 12, guard / crouch slips likewise. TP
// enemies that park their attack collider far away while idle and MoveCAt it
// back when they bite (Deku Baba E_DB: hide offset (-30000, 10000, -20000),
// d_a_e_db.cpp:1969 / :1995) hand over that whole jump as the AtVec: |vec xz|
// ~36000 -> WW knock speed 1815, and procDamage's ease-out held him ~50 s. TP
// Link gets the same vector; TP's own rule (d_a_alink_damage.inc procDamageInit
// ~908) caps the knock speed at daAlinkHIO_move mMaxSpeed (23), and TP's guard
// slip uses fixed speeds. Same cap here, after each WW "speed from the hit's
// vector" (port rule "knock speed TP cap"); the direction stays the vector's,
// as TP's. Guard slips (critic r1, main D59): not that cap - TP's own
// guard-slip rule (d_a_alink_guard.inc:298-316 / procGuardSlip): a speed by TP
// attack class, whatever the hit vector says: normal 14, large 20, huge 26 (40
// in Dangoro's room D_MN04B without heavy boots, and in D_MN07B); the
// electromagnet (E_MM_MT argument 1) 40, 18 with heavy boots; slowed by 1.25 a
// frame (2.5 with heavy boots, not for the magnet). WW's two slip procs
// (procGuardSlip_init, procCrouchDefenseSlip_init, both branches) keep their WW
// poses; speed and slow-down are TP's (cLib_addCalc with scale 1 and both steps
// = TP's cLib_chaseF step).
// Included in player_tu.cpp inside namespace ww, after the player code.
void zm_guard_slip_tp(daPy_lk_c* b) {
  ::daAlink_c* tp = ::daAlink_getAlinkActorClass();
  dCcD_GObjInf* hit = b->mCyl.GetTgHitGObj();
  if (tp == nullptr) {
    return;
  }
  // (TP's own class number: TP's collider)
  const int spl = hit != nullptr ? static_cast<int>(hit->GetAtSpl()) : 0;
  const fopAc_ac_c* by = b->mCyl.GetTgHitAc();
  // (TP: its hold anime counts, d_a_alink.cpp:12768)
  const bool heavy = tp->checkBootsOrArmorHeavy() != 0 || zm_ironball_out();
  const auto& g = ::daAlinkHIO_guard_c0::m;
  bool magnet = false;
  f32 speed;
  if (by != nullptr &&
      fopAcM_GetName(const_cast<fopAc_ac_c*>(by)) == ::fpcNm_E_MM_MT_e &&
      by->argument == 1) {
    speed = heavy ? g.mMagneHvyGuardSpeed : g.mMagneGuardSpeed;
    magnet = true;
  } else if (tp->checkHugeAttack(spl)) {
    speed = ((!heavy && tp->checkMiddleBossGoronRoom()) ||
             tp->checkStageName("D_MN07B"))
                ? 40.0f
                : g.mGuardSpeedHuge;
  } else if (tp->checkLargeAttack(spl)) {
    speed = g.mGuardSpeedLarge;
  } else {
    speed = g.mGuardSpeedNormal;
  }
  const f32 step = (heavy && !magnet) ? 2.5f : 1.25f;
  b->mNormalSpeed = speed;
  b->m35A0 = 1.0f;  // (cLib_addCalc scale 1: the whole way...)
  b->m35A4 = step;  // (...but at most TP's step a frame...)
  b->m35A8 = step;  // (...and at least it: TP's linear cLib_chaseF)
  ::zm::Dev(
      "guard slip: TP class speed {:.1f} (spl {}, {}), slow-down {:.2f} a frame",
      speed, spl, magnet ? "magnet" : (heavy ? "heavy" : "normal"), step);
}

void zm_knock_cap(daPy_lk_c* b) {
  const f32 cap = ::daAlinkHIO_move_c0::m.mMaxSpeed;
  if (b->mNormalSpeed > cap) {
    ::zm::Dev("knock: speed {:.1f} capped at TP's {:.0f} (proc {})",
              b->mNormalSpeed, cap, static_cast<int>(b->mCurProc));
    b->mNormalSpeed = cap;
  }
}
