// TP's death (PROC_DEAD: procCoDeadInit / procCoDead, d_a_alink_demo.inc:2950)
// as WW Link (R21). Included in player_tu.cpp inside namespace ww, before
// ww_puppet.inc.
//
// LOGIC = TP: TP Link runs procCoDead (game over screen, event camera 9, music,
// fairy revive, restart). LOOK = WW: WW Link (the event puppet) plays WW's own
// death animations (tww dProcDead_init):
//   - ground / Iron Boots drowning (TP ANM_DIE) -> WW ANM_DIELONG (m34C2=1, XZ
//     aligned to TP root joint so WW Link stays centered in camera 9 + dust at
//     f129)
//   - water / swimming (TP ANM_SWIM_DIE) -> WW ANM_SWIMDIE (during underwater
//     entry ticks PROC_FALL / PROC_SWIM_WAIT before PROC_DEAD, WW Link keeps
//     his last WW swim pose/position untouched)
//   - horse / boar (TP ANM_HORSE_DIE) -> WW ANM_LIEFORWARD (blended forward
//     slump over Epona's mane with horse seat/facing + WW dead face 0x63)
//   - FLG2_FORCE_GAMEOVER -> TP plays ANM_WAIT; return false so WW falls
//     through.
// Voices: TP procCoDeadInit calls voiceStart(Z2SE_AL_V_DIE / _SHORT, or
// UNDER_WATER in water), which ww/tp_voices.cpp maps to WW voices 22 / 23
// whenever g_tp_exec_draws_ww is true (no double voice).

namespace {
// ANM_DIELONG's dust (frame 129) was started in this death.
bool s_dead_drop_fx = false;
// WW's dead face (0x0063) is set for the horseback death, on s_dead_face_body.
bool s_dead_face_on = false;
daPy_lk_c* s_dead_face_body = nullptr;

// Ends the horseback dead face if it is on. The face animation is reset only
// when `b` (may be null) is the body it was set on.
void zm_dead_clear_face(daPy_lk_c* b) {
  if (!s_dead_face_on) {
    return;
  }
  const bool same_body = b != nullptr && b == s_dead_face_body;
  s_dead_face_on = false;
  s_dead_face_body = nullptr;
  if (same_body) {
    b->resetPriTextureAnime();
  }
}
}  // namespace

// Forgets the death state, including the body pointer, without touching the
// body; called by ww_body_destroy.
void zm_dead_reset() {
  s_dead_drop_fx = false;
  s_dead_face_on = false;
  s_dead_face_body = nullptr;
}

// True during TP's 1-3 swim-death entry ticks (PROC_FALL / PROC_SWIM_WAIT /
// PROC_SWIM_UP / PROC_SWIM_MOVE) before PROC_DEAD (0x150), strictly when TP
// Link is underwater (pos.y < mWaterY) and not heavy-booted. Deaths in the air
// over water (pos.y >= mWaterY) return false and follow the normal fall/ground
// path.
bool zm_dead_swim_entry(::daAlink_c* tp) {
  if (tp == nullptr || tp->checkWolf()) {
    return false;
  }
  if (!tp->checkDeadHP() ||
      tp->checkNoResetFlg2(::daPy_py_c::FLG2_FORCE_GAMEOVER)) {
    return false;
  }
  const int tp_proc = tp->mProcID;
  if (tp_proc != ::daAlink_c::PROC_FALL &&
      tp_proc != ::daAlink_c::PROC_SWIM_WAIT &&
      tp_proc != ::daAlink_c::PROC_SWIM_UP &&
      tp_proc != ::daAlink_c::PROC_SWIM_MOVE) {
    return false;
  }
  if (!tp->checkNoResetFlg0(::daPy_py_c::FLG0_UNK_80) ||
      !(tp->current.pos.y < tp->mWaterY)) {
    return false;
  }
  return !tp->checkNoResetFlg0(::daPy_py_c::FLG0_WATER_IN_MOVE) &&
         !tp->checkBootsOrArmorHeavy();
}

// zm_puppet_frame: align ground / Iron Boots death XZ to TP Link's body (root
// joint 0) so WW Link lies centered in TP's gameOverEvCamera (camera 9, sp1f4
// +130 forward) where TP's ANM_DIE collapses.
void zm_puppet_dead_place(::daAlink_c* tp, cXyz* pos) {
  if (tp == nullptr || pos == nullptr) {
    return;
  }
  if (tp->mProcID != ::daAlink_c::PROC_DEAD ||
      tp->checkNoResetFlg2(::daPy_py_c::FLG2_FORCE_GAMEOVER)) {
    return;
  }
  if (tp->checkModeFlg(0x400) != 0 || tp->checkModeFlg(0x40000) != 0) {
    return;
  }
  if (tp->mpLinkModel == nullptr) {
    return;
  }
  MtxP root = tp->mpLinkModel->getAnmMtx(0);
  pos->x = root[0][3];
  pos->z = root[2][3];
}

// The puppet (ww_puppet.inc procZmPuppet) on TP's PROC_DEAD: runs before
// zm_puppet_horse so horseback death also plays WW's forward slump on Epona.
// False: not dying (or forced gameover idle).
bool zm_puppet_dead(daPy_lk_c* b, int tp_proc, int& puppet_anm) {
  ::daAlink_c* tp = ::daAlink_getAlinkActorClass();
  if (tp_proc != ::daAlink_c::PROC_DEAD) {
    s_dead_drop_fx = false;
    zm_dead_clear_face(b);
    return false;
  }
  if (tp == nullptr || tp->checkNoResetFlg2(::daPy_py_c::FLG2_FORCE_GAMEOVER)) {
    s_dead_drop_fx = false;
    zm_dead_clear_face(b);
    return false;
  }
  const bool horse = tp->checkModeFlg(0x400) != 0;
  const bool swim = !horse && tp->checkModeFlg(0x40000) != 0;
  if (horse) {
    // Horseback death (TP ANM_HORSE_DIE): face Epona's mane
    // (zm_puppet_horse_place) and slump forward over her neck (WW
    // ANM_LIEFORWARD, same slumped pose as PROC_HORSE_COMEBACK) with WW's dead
    // face.
    b->m34C2 = 1;
    if (puppet_anm != daPy_lk_c::ANM_LIEFORWARD) {
      b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, -1.0f);
      b->setSingleMoveAnime(daPy_lk_c::ANM_LIEFORWARD, 0.0f, 0.0f, -1, 18.0f);
      b->setPriTextureAnime(0x0063, 0);
      s_dead_face_on = true;
      s_dead_face_body = b;
      puppet_anm = daPy_lk_c::ANM_LIEFORWARD;
      s_dead_drop_fx = false;
      ::zm::dev("dead: TP PROC_DEAD -> WW {:#x} (horse forward slump)",
                int(daPy_lk_c::ANM_LIEFORWARD));
    }
    J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
    fc.setRate(0.0f);
    fc.setFrame(0.0f);
    if (J3DAnmTransform* tr =
            b->mAnmRatioUnder[daPy_lk_c::UNDER_MOVE0_e].getAnmTransform()) {
      tr->setFrame(0.0f);
    }
    b->m3530 = b->m3532 = 0;
    return true;
  }
  zm_dead_clear_face(b);
  const int anm =
      swim ? int(daPy_lk_c::ANM_SWIMDIE) : int(daPy_lk_c::ANM_DIELONG);
  // ground/boots: root stays on TP's body XZ (zm_puppet_dead_place)
  b->m34C2 = swim ? 0 : 1;
  J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
  if (puppet_anm != anm) {
    b->setSingleMoveAnime(daPy_lk_c::daPy_ANM(anm), 0.0f, 0.0f, -1, 4.0f);
    puppet_anm = anm;
    s_dead_drop_fx = false;
    ::zm::dev("dead: TP PROC_DEAD -> WW {:#x} ({})", anm,
              swim ? "swim" : "ground");
  }
  const f32 end = f32(fc.getEnd());
  J3DAnmTransform* tp_pack = tp->getNowAnmPackUnder(::daAlink_c::UNDER_0);
  const f32 tp_len = tp_pack != nullptr ? f32(tp_pack->getFrameMax()) : 1.0f;
  f32 t = tp_len > 1.0f ? tp->mUnderFrameCtrl[0].getFrame() / tp_len : 1.0f;
  if (!(t >= 0.0f)) {
    t = 0.0f;
  }
  if (t > 1.0f) {
    t = 1.0f;
  }
  f32 f = t * end;
  if (f > end - 1.0f) {
    f = end - 1.0f;
  }
  if (!(f >= 0.0f)) {
    f = 0.0f;
  }
  fc.setRate(0.0f);
  fc.setFrame(f);
  if (J3DAnmTransform* tr =
          b->mAnmRatioUnder[daPy_lk_c::UNDER_MOVE0_e].getAnmTransform()) {
    tr->setFrame(f);
  }
  b->m3530 = b->m3532 = u16(f);
  // WW dProcDead: dust when Link hits the ground at frame 129 of ANM_DIELONG
  if (anm == daPy_lk_c::ANM_DIELONG) {
    if (!s_dead_drop_fx && f >= 129.0f) {
      s_dead_drop_fx = true;
      b->setFootEffectPosType(6);
    } else if (s_dead_drop_fx) {
      b->resetFootEffect();
    }
  }
  return true;
}

// After his puppet frame (ww_puppet.inc zm_puppet_frame, after
// zm_cs_face_puppet_after): playTextureAnime()'s pri-face branch (field_0x2 !=
// 0xFFFF) resets m3530/m3532 to UPPER_MOVE2_e (0) on Epona's horseback death
// (ANM_LIEFORWARD + dead face 0x0063); pin it to closed eyes + dead mouth.
void zm_dead_puppet_after(daPy_lk_c* b) {
  if (!s_dead_face_on || b == nullptr || b != s_dead_face_body) {
    return;
  }
  b->setPriTextureAnime(0x0063, 0);
  const u16 btp_max = b->mpAnmTexPatternData != nullptr
                          ? u16(b->mpAnmTexPatternData->getFrameMax())
                          : 0;
  const u16 btk_max = b->mpTexScrollResData != nullptr
                          ? u16(b->mpTexScrollResData->getFrameMax())
                          : 0;
  b->m3530 = btp_max > 1 ? std::min<u16>(132, u16(btp_max - 1)) : 0;
  b->m3532 = btk_max > 1 ? std::min<u16>(132, u16(btk_max - 1)) : 0;
}
