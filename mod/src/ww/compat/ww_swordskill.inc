// TP's Ending Blow (hidden skill 1, "Finish") as WW Link. Included in
// player_tu.cpp after the player code, inside namespace ww.
//
// The story needs it: Ganondorf's last fall (d_a_b_gnd.cpp b_gnd_g_down: after
// the third down, with the Master Sword, he lies with the down flag up and only
// TP Link's cut type CUT_TYPE_DOWN ends the fight) and the Hero's Shade's first
// lesson (d_a_npc_kn_teach01.inc teach01_swordFinishWait: he waits for the
// blow's hit flag; the lesson sets F_0339 after it).
//
// TP (d_a_alink_cut.inc):
// - checkDownAttackState: TP Link's locked-on target (setAtnList: the lock-on
//   list's first actor while LockonTruth) is an enemy with fopEn_enemy_c's down
//   flag, the skill is learned (F_0339) or the Shade's lesson runs
//   (FLG3_TRANING_CUT_DOWN), and its down point is within 800.
// - With the sword out and locked on (decideCommonDoStatus), A shows "Finish"
//   (BUTTON_STATUS_FINISH, emphasised) whatever way the stick points; A then
//   starts procCutDownInit (checkDoCutAction).
// - procCutDownInit: combo reset; Ganondorf: no jump - stands, CUT_TYPE_DOWN,
//   and his fight's end takes over (his event puts TP Link in procGanonFinish).
//   Else a jump at the down point: facing it, landing 95 short of it, speed.y
//   40 (mCutDown.mRecoverSpeedH), the forward speed that lands there (capped at
//   800 away), CUT_TYPE_DOWN, player status1 0x400000.
// - procCutDown: lands when on ground falling; procCutDownLandInit: a hit when
//   the enemy is still down, the sword's tip within 100 (XZ) of its down point
//   and the enemy within 100 up / down: onCutDownHitFlg (the enemy dies / the
//   event goes on), hit mark 3, Z2SE_HIT_SWORD_STAB; held 15 frames
//   (mSuccessStopTime), then a back flip (procBackJumpInit). A miss: 6 frames
//   (mFailStopTime), then the sword pulled out of the ground
//   (ANM_CUT_FINISHING_BLOW_MISS to its cancel frame 70).
//
// WW Link has no Ending Blow: TP's rules above with WW's jump attack for the
// look (stand-ins for the user to approve): leap = ANM_JATTACK played over TP's
// air time, stab = ANM_JATTACKLAND, back flip = WW's procBackJump, miss = the
// landing pose held for TP's miss time; WW's jump-attack voice and swish, WW's
// big hit mark. No sword collider (TP's blow has none: the enemy reads the hit
// flag).

namespace {
// TP field_0x280c: the enemy jumped at
fpc_ProcID s_cd_target = fpcM_ERROR_PROCESS_ID_e;
// 0 air, 1 landed (stab), 2 miss, 3 Ganondorf (stands while his end runs)
int s_cd_phase = 0;
bool s_cd_hit = false;  // TP mProcVar3.field_0x300e
int s_cd_stop = 0;      // TP mProcVar0.field_0x3008
int s_cd_miss = 0;      // frames left of the miss

// TP mCutDown.mMissAnm.mCancelFrame (frames at rate 1)
constexpr int kCutDownMissFrames = 70;

// The enemy he jumped at, or nullptr once it is gone.
::fopEn_enemy_c* ZmCutDownTargetActor() {
  ::fopAc_ac_c* t = ::fopAcM_SearchByID(s_cd_target);
  return t != nullptr ? static_cast<::fopEn_enemy_c*>(t) : nullptr;
}
}  // namespace

// TP daAlink_c::checkDownAttackState for WW Link (human, sword out, locked on).
// The enemy, else NULL.
::fopEn_enemy_c* ZmCutDownEnemy(daPy_lk_c* b) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr) {
    return nullptr;
  }
  // lab: the Shade's lesson flag (no save flag)
  static const bool kDevCutDownOn = std::getenv("ZM_DEV_CUTDOWN") != nullptr;
  if (kDevCutDownOn) {
    a->onNoResetFlg3(::daPy_py_c::FLG3_TRANING_CUT_DOWN);
  }
  if (b->mEquipItem != daPy_lk_c::daPyItem_SWORD_e ||
      !b->checkAttentionLock()) {
    return nullptr;
  }
  ::dAttention_c* att = ::dComIfGp_getAttention();
  if (att == nullptr || !att->LockonTruth()) {
    return nullptr;
  }
  ::fopAc_ac_c* t = att->LockonTarget(0);
  if (t == nullptr || ::fopAcM_GetGroup(t) != ::fopAc_ENEMY_e) {
    return nullptr;
  }
  ::fopEn_enemy_c* e = static_cast<::fopEn_enemy_c*>(t);
  if (!e->checkDownFlg()) {
    return nullptr;
  }
  if (!::dComIfGs_isEventBit(::dSv_event_flag_c::F_0339) &&
      !a->checkNoResetFlg3(::daPy_py_c::FLG3_TRANING_CUT_DOWN)) {
    return nullptr;
  }
  if (e->getDownPos().abs2(b->current.pos) >= 800.0f * 800.0f) {
    return nullptr;
  }
  return e;
}

// setDoStatusBasic (port rule): TP's "Finish" on A (decideCommonDoStatus,
// emphasised). True: shown.
bool zm_cut_down_do_status(daPy_lk_c* b) {
  static bool s_shown = false;  // dev trace
  if (b->checkPlayerGuard() || ZmCutDownEnemy(b) == nullptr) {
    s_shown = false;
    return false;
  }
  if (!s_shown) {
    ::zm::Dev("cut down: Finish on A");
  }
  s_shown = true;
  ::dComIfGp_setDoStatus(::BUTTON_STATUS_FINISH, ::BUTTON_STATUS_FLAG_EMPHASIS);
  return true;
}

// checkNextActionFromButton (port rule), on A: TP checkDoCutAction ->
// procCutDownInit. True: started.
bool zm_cut_down_trigger(daPy_lk_c* b) {
  if (::dComIfGp_getDoStatus() != ::BUTTON_STATUS_FINISH) {
    return false;
  }
  ::fopEn_enemy_c* e = ZmCutDownEnemy(b);
  if (e == nullptr) {
    return false;
  }
  return b->procZmCutDown_init(e);
}

// The swing count TP Link reports (daPy_py_c::getCutCount: mComboCutCount, 4 =
// the combo's finisher): TP's actors read it (the Shade's lesson: a 4th hit
// knocks him down; Ganondorf: 3 hits and a finisher floor him; Darknut). WW's
// own count (mCutCount: 1-3, 4 = cutea / cuteb) while a sword swing runs.
u8 ZmTpCutCount(daPy_lk_c* b, u8 tp_cut_type) {
  if (tp_cut_type == ::daPy_py_c::CUT_TYPE_NONE ||
      tp_cut_type == ::daPy_py_c::CUT_TYPE_DOWN) {
    return 0;
  }
  const int n = b->getCutCount();
  return static_cast<u8>(n > 4 ? 4 : n);
}

// Starts the Ending Blow on `enemy` (nullptr: a jump to 100 ahead of him):
// TP's leap with WW's jump attack look; at Ganondorf he only stands, for his
// end event.
BOOL daPy_lk_c::procZmCutDown_init(::fopAc_ac_c* enemy) {
  ::fopEn_enemy_c* e = static_cast<::fopEn_enemy_c*>(enemy);
  commonProcInit(daPyProc_ZM_CUT_DOWN_e);
  m34C4 = 0;  // TP resetCombo(TRUE)
  mCutCount = 0;
  s_cd_target = e != nullptr ? ::fopAcM_GetID(e) : fpcM_ERROR_PROCESS_ID_e;
  s_cd_hit = false;
  s_cd_stop = 0;
  s_cd_miss = 0;
  if (e != nullptr && ::fopAcM_GetName(e) == ::fpcNm_B_GND_e) {
    // TP: Ganondorf - no jump; his fight's end (CUT_TYPE_DOWN seen) starts his
    // event
    s_cd_phase = 3;
    mNormalSpeed = 0.0f;
    speed.y = 0.0f;
    offModeFlg(ModeFlg_MIDAIR);
    voiceStart(1);
    ::zm::Dev("cut down: Ganondorf - his end event");
  } else {
    s_cd_phase = 0;
    cXyz p;
    if (e != nullptr) {
      p = e->getDownPos();
    } else {
      p.set(current.pos.x + cM_ssin(shape_angle.y) * 100.0f, current.pos.y,
            current.pos.z + cM_scos(shape_angle.y) * 100.0f);
    }
    p.y += 50.0f;
    if (::fopAcM_gc_c::gndCheck(&p)) {
      p.y = ::fopAcM_gc_c::getGroundY();
    } else {
      p.y -= 50.0f;
    }
    shape_angle.y = cLib_targetAngleY(&current.pos, &p);
    current.angle.y = shape_angle.y;
    p.x -= cM_ssin(shape_angle.y) * 95.0f;
    p.z -= cM_scos(shape_angle.y) * 95.0f;
    f32 dist = current.pos.absXZ(p);
    if (dist > 800.0f) {
      dist = 800.0f;
    }
    // (TP's name; the jump's speed up: 40)
    speed.y = ::daAlinkHIO_cutDown_c0::m.mRecoverSpeedH;
    // TP Link's gravity in the air
    gravity = ::daAlinkHIO_autoJump_c0::m.mGravity;
    // TP checkHeavyStateOn(TRUE, TRUE)
    if (checkHeavyStateOn()) {
      speed.y *= 1.5f;
    }
    // TP: the forward speed that reaches the landing point (its own ballistic
    // formula)
    const f32 v = speed.y + gravity;
    const f32 ig = 1.0f / gravity;
    f32 drop = p.y - (current.pos.y - ig * (v * v) * 0.5f);
    if (drop > 0.0f) {
      drop = 0.0f;
    }
    const f32 t = std::sqrt(drop * 2.0f * ig) - v * ig;  // frames in the air
    mNormalSpeed = t > 0.0f ? dist / t : 0.0f;
    // look: WW's jump attack leap, played over TP's air time
    setSingleMoveAnime(ANM_JATTACK, m_HIO->mCut.mCutJump.m.field_0x8,
                       m_HIO->mCut.mCutJump.m.field_0xC,
                       m_HIO->mCut.mCutJump.m.field_0x0,
                       m_HIO->mCut.mCutJump.m.field_0x10);
    J3DFrameCtrl& fc = mFrameCtrlUnder[UNDER_MOVE0_e];
    const f32 len = static_cast<f32>(fc.getEnd()) - fc.getFrame();
    if (t > 1.0f && len > 0.0f) {
      fc.setRate(len / t);
    }
    voiceStart(1);  // WW's jump-attack voice (TP: Z2SE_AL_V_TODOME_JUMP)
    ::zm::Dev(
        "cut down: jump at enemy {} dist {:.0f} air {:.1f} frames speed {:.1f}",
        static_cast<int>(s_cd_target), dist, t, mNormalSpeed);
  }
  dComIfGp_setPlayerStatus0(0, daPyStts0_SWORD_SWING_e);
  ::dComIfGp_setPlayerStatus1(0, 0x400000);  // TP procCutDownInit
  return TRUE;
}

// Each frame of the Ending Blow: in the air until he lands, then the stab (TP's
// hit test), held for TP's stop time, then the back flip after a hit or the
// miss's hold.
BOOL daPy_lk_c::procZmCutDown() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  J3DFrameCtrl& fc = mFrameCtrlUnder[UNDER_MOVE0_e];
  switch (s_cd_phase) {
    case 3:  // Ganondorf: TP's proc waits here for his event
      mNormalSpeed = 0.0f;
      return TRUE;
    case 0:  // in the air (TP procCutDown)
      if (mAcch.ChkGroundHit() && speed.y <= 0.0f) {
        // TP procCutDownLandInit
        offModeFlg(ModeFlg_MIDAIR);
        onModeFlg(ModeFlg_00000001);
        mNormalSpeed = 0.0f;
        setSingleMoveAnime(ANM_JATTACKLAND, m_HIO->mCut.mCutJump.m.field_0x38,
                           m_HIO->mCut.mCutJump.m.field_0x3C,
                           m_HIO->mCut.mCutJump.m.field_0x2,
                           m_HIO->mCut.mCutJump.m.field_0x40);
        seStartSwordCut(JA_SE_LK_SW_KAZEKIRI_S);
        setFootEffectPosType(3);
        onResetFlg0(daPyRFlg0_RIGHT_FOOT_ON_GROUND);
        onResetFlg0(daPyRFlg0_LEFT_FOOT_ON_GROUND);
        ::fopEn_enemy_c* e = ZmCutDownTargetActor();
        // TP's sword tip test: where TP Link's stab ends - 95 ahead of where he
        // lands (procCutDownInit lands him 95 short of the down point; WW's
        // chop doesn't reach down there)
        cXyz tip(current.pos.x + cM_ssin(shape_angle.y) * 95.0f, current.pos.y,
                 current.pos.z + cM_scos(shape_angle.y) * 95.0f);
        s_cd_hit = e != nullptr && e->checkDownFlg() &&
                   tip.abs2XZ(e->getDownPos()) < 100.0f * 100.0f &&
                   std::fabs(e->current.pos.y - current.pos.y) < 100.0f;
        if (s_cd_hit) {
          e->onCutDownHitFlg();
          cXyz hp = e->getDownPos();
          const csXyz ang(0x4000, shape_angle.y, 0);
          ::ww::dComIfGp_particle_set(dPa_name::ID_AK_JN_CRITICALHITFLASH, &hp);
          cXyz sc(2.0f, 2.0f, 2.0f);
          // WW's big hit mark (TP: mark 3)
          ::ww::dComIfGp_particle_set(dPa_name::ID_AK_JN_OK, &hp, &ang, &sc);
          if (a != nullptr) {
            a->mZ2Link.startCollisionSE(::Z2SE_HIT_SWORD_STAB, 0x20);
          }
          ::dComIfGp_getVibration().StartShock(4, 31, cXyz(0.0f, 1.0f, 0.0f));
          s_cd_stop = ::daAlinkHIO_cutDown_c0::m.mSuccessStopTime;
        } else {
          if (a != nullptr) {
            a->mZ2Link.startCollisionSE(::Z2SE_HIT_SWORD_STAB, a->mPolySound);
          }
          s_cd_stop = ::daAlinkHIO_cutDown_c0::m.mFailStopTime;
        }
        ::zm::Dev(
            "cut down: landed {} tip ({:.0f},{:.0f}) down ({:.0f},{:.0f})",
            s_cd_hit ? "HIT" : "miss", tip.x, tip.z,
            e != nullptr ? e->getDownPos().x : 0.0f,
            e != nullptr ? e->getDownPos().z : 0.0f);
        s_cd_phase = 1;
        ::dComIfGp_setPlayerStatus1(0, 0x400000);
      }
      return TRUE;
    case 1:  // the stab (TP procCutDownLand)
      mNormalSpeed = 0.0f;
      if (fc.getRate() < 0.01f) {
        if (s_cd_stop > 0) {
          --s_cd_stop;
        } else if (s_cd_hit) {
          ::zm::Dev("cut down: back flip");
          return procBackJump_init();  // TP procBackJumpInit(1)
        } else {
          s_cd_phase =
              2;  // TP: ANM_CUT_FINISHING_BLOW_MISS (pulls the sword out)
          s_cd_miss = kCutDownMissFrames;
        }
      }
      return TRUE;
    case 2:  // the miss: TP's time stuck, WW's landing pose held
    default:
      mNormalSpeed = 0.0f;
      if (--s_cd_miss <= 0) {
        ::zm::Dev("cut down: missed, recovered");
        checkNextMode(0);
      }
      return TRUE;
  }
}

// TP's events as WW Link (procZmPuppet): Ganondorf's end (procGanonFinish: TP's
// sword thrust into him, held) - WW's jump attack landing, held at its end.
// False: not that.
bool ZmPuppetCutDown(daPy_lk_c* b, int tp_proc, int& puppet_anm) {
  if (tp_proc != ::daAlink_c::PROC_GANON_FINISH) {
    return false;
  }
  b->m34C2 = 0;
  if (puppet_anm != daPy_lk_c::ANM_JATTACKLAND) {
    b->setSingleMoveAnime(daPy_lk_c::ANM_JATTACKLAND,
                          b->m_HIO->mCut.mCutJump.m.field_0x38,
                          b->m_HIO->mCut.mCutJump.m.field_0x3C,
                          b->m_HIO->mCut.mCutJump.m.field_0x2, 3.0f);
    puppet_anm = daPy_lk_c::ANM_JATTACKLAND;
    ::zm::Dev("event: WW Link's Ending Blow on Ganondorf");
  }
  return true;
}

// TP's spin attack reach (d_a_alink_cut.inc procCutTurnInit / initCutTurnAt,
// d_a_alink.cpp setSwordAtCollision): TP Link's spin hits with a sphere around
// a point 50 above his feet, radius 130 at the start growing toward
// mAttackRadius (260; Light Sword 400) by mAttackRadiusAccel (20; 35) a frame
// while the swing hits. WW's spin hits with a cylinder from his feet, 75 high:
// TP's actors with raised colliders - the sword training's scarecrow (body from
// 80 up, d_a_npc_kakashi.cpp) - were never touched. The spin now also carries
// TP's sphere (WW's cylinder lies inside it), same attack values.
namespace {
// TP's sphere carried by his spin; set up once (s_spin_made).
::dCcD_Sph s_spin_sph;
bool s_spin_made = false;
// the sphere hits this swing (TP field_0x2fd0 / RFLG0_UNK_2)
bool s_spin_on = false;
// The sphere's hit was already seen last frame (a hit's mark is drawn once).
bool s_spin_was_hit = false;
f32 s_spin_r = 130.0f;  // TP field_0x347c
}  // namespace

// The non-hitting branch of his sword collision (port rule): the swing is over
void zm_spin_sphere_off() {
  s_spin_on = false;
  s_spin_was_hit = false;
  if (s_spin_made) {
    s_spin_sph.ResetAtHit();
    s_spin_sph.OffAtSetBit();
  }
}

// The WW mark of one of his hits (o = his collider, mark = the WW mark it has;
// WwHitMarks, his spin's TP sphere below): drawn, the mark it became returned
int ZmHitMark(::dCcD_GObjInf* o, int mark, const csXyz* angle) {
  cXyz* pos = o->GetAtHitPosP();
  // TP draws no hit mark on targets that ask for none (dCcS::ProcAtTgHitmark,
  // d_cc_s.cpp:477-491): the no-hit-mark TG bit (TP's hawk grass...), and a
  // sword-type hit on a TG of spl 1
  ::dCcD_GObjInf* tg = static_cast<::dCcD_GObjInf*>(o->GetAtHitGObj());
  if (tg != nullptr &&
      (tg->ChkTgNoHitMark() ||
       ((o->GetAtType() &
         (::AT_TYPE_WOLF_ATTACK | ::AT_TYPE_WOLF_CUT_TURN | ::AT_TYPE_10000000 |
          ::AT_TYPE_MIDNA_LOCK | ::AT_TYPE_HOOKSHOT | ::AT_TYPE_SHIELD_ATTACK |
          ::AT_TYPE_NORMAL_SWORD)) &&
        tg->GetTgSpl() == ::dCcG_Tg_Spl_UNK_1))) {
    mark = dCcG_AtHitMark_None_e;
  } else if (tg != nullptr && (o->ChkAtShieldHit() || tg->GetTgHitMark() == 5 ||
                               tg->GetTgHitMark() == 8)) {
    // blocked: a shield, or a TG that answers with the clang (TP 500-526: its
    // mark 5 / 8 = mark 2, e.g. Ganondorf's sword guard) - WW's own mark for a
    // blocked blow (tww dCcS::ProcAtTgHitmark's shield branch)
    mark = o->ChkAtShieldHit() && tg->GetTgHitMark() == 0
               ? static_cast<int>(dCcG_AtHitMark_None_e)
               : static_cast<int>(dPa_name::ID_AK_JN_NG);
    if (mark != dCcG_AtHitMark_None_e) {
      ::dKy_SordFlush_set(*pos, 0);
    }
  }
  if (mark == dCcG_AtHitMark_Big_e) {
    ::ww::dComIfGp_particle_set(dPa_name::ID_AK_JN_CRITICALHITFLASH, pos);
    cXyz scale(2.0f, 2.0f, 2.0f);
    ::ww::dComIfGp_particle_set(dPa_name::ID_AK_JN_OK, pos, angle, &scale);
  } else if (mark == dCcG_AtHitMark_Unk1_e) {
    ::ww::dComIfGp_particle_set(dPa_name::ID_AK_JN_OK, pos, angle);
  } else if (mark != dCcG_AtHitMark_None_e) {
    ::ww::dComIfGp_particle_set(static_cast<u16>(mark), pos, angle);
  }
  return mark;
}

// After WW sets his spin cylinder (port rule): TP's sphere with it
void zm_spin_sphere(daPy_lk_c* b) {
  if (b->mCurProc != daPy_lk_c::daPyProc_CUT_TURN_e &&
      b->mCurProc != daPy_lk_c::daPyProc_CUT_ROLL_e) {
    return;
  }
  if (!b->mAtCyl.ChkAtSet()) {
    return;
  }
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr) {
    return;
  }
  if (!s_spin_made) {
    static const ::dCcD_SrcSph kSrc = {
        {
            {0,
             {{AT_TYPE_NORMAL_SWORD, 3,
               cCcD_AtSPrm_Set_e | cCcD_AtSPrm_VsEnemy_e | ZM_TP_AT_VS_OTHER},
              {0, 0},
              0}},
            {::dCcD_SE_SWORD, 3, 1, 0, {0}},
            {::dCcD_SE_NONE, 0, 0, 0, {0}},
            {0},
        },
        {{{0.0f, 0.0f, 0.0f}, 130.0f}},
    };
    s_spin_sph.Set(kSrc);
    s_spin_sph.SetStts(&b->mStts);  // (owned by daAlink: TP finds the attacker)
    s_spin_made = true;
  }
  // his spin's own attack values (type, power, material, class, sound; WW's hit
  // marks: ww_spin_hit_mark) (type: TP's own, daAlink_c::initCutTurnAt - the
  // cylinder's is set after his execute, one frame late here: WwSwordAtType)
  s_spin_sph.SetAtType(a->getSwordAtType());
  s_spin_sph.SetAtAtp(b->mAtCyl.GetAtAtp());
  s_spin_sph.SetAtMtrl(b->mAtCyl.GetAtMtrl());
  s_spin_sph.SetAtSpl(static_cast<dCcG_At_Spl>(b->mAtCyl.GetAtSpl()));
  s_spin_sph.SetAtSe(b->mAtCyl.GetAtSe());
  s_spin_sph.OnAtNoHitMark();
  // TP: the Light Sword
  const bool light = a->checkNoResetFlg3(::daPy_py_c::FLG3_UNK_100000);
  // the Hurricane Spin hits as TP's Great Spin (user pick): its reach too
  // (procCutTurnInit: mLargeAttackRadius / Accel)
  const bool large = b->mCurProc == daPy_lk_c::daPyProc_CUT_ROLL_e;
  const f32 max_r = large   ? ::daAlinkHIO_cutTurn_c0::m.mLargeAttackRadius
                    : light ? ::daAlinkHIO_cutTurn_c0::m.mLightAttackRadius
                            : ::daAlinkHIO_cutTurn_c0::m.mAttackRadius;
  const f32 accel = large   ? ::daAlinkHIO_cutTurn_c0::m.mLargeAttackAccel
                    : light ? ::daAlinkHIO_cutTurn_c0::m.mLightAttackRadiusAccel
                            : ::daAlinkHIO_cutTurn_c0::m.mAttackRadiusAccel;
  cXyz c = b->current.pos;
  c.y += 50.0f;
  if (!s_spin_on) {
    s_spin_on = true;
    s_spin_r = 130.0f;  // TP initCutTurnAt(130)
    s_spin_sph.ResetAtHit();
    s_spin_sph.OnAtSetBit();
    s_spin_sph.StartCAt(c);
    ::zm::Dev("spin: TP sphere on, type {:#x} (proc {})",
              static_cast<u32>(s_spin_sph.GetAtType()),
              static_cast<int>(b->mCurProc));
  } else {
    // the last frame's hit: WW's big hit mark (TP's own mark is off, as for his
    // other colliders)
    const bool hit =
        s_spin_sph.ChkAtHit() && s_spin_sph.GetAtHitAc() != nullptr;
    if (hit && !s_spin_was_hit && !b->mAtCyl.ChkAtHit()) {
      cXyz* p = s_spin_sph.GetAtHitPosP();
      const int mark = ZmHitMark(&s_spin_sph, dCcG_AtHitMark_Big_e, nullptr);
      ::zm::Dev(
          "spin: TP sphere hit at ({:.0f},{:.0f},{:.0f}) r {:.0f} type {:#x} mark {:#x} shield {}",
          p->x, p->y, p->z, s_spin_r, static_cast<u32>(s_spin_sph.GetAtType()),
          mark, static_cast<int>(s_spin_sph.ChkAtShieldHit() != 0));
    }
    s_spin_was_hit = hit;
    cLib_chaseF(&s_spin_r, max_r, accel);
    s_spin_sph.MoveCAt(c);
  }
  s_spin_sph.SetR(s_spin_r);
  cXyz zero(0.0f, 0.0f, 0.0f);
  s_spin_sph.SetAtVec(zero);
  ::dComIfG_Ccsp()->Set(&s_spin_sph);
  ::dComIfG_Ccsp()->SetMass(&s_spin_sph, 1);
}
