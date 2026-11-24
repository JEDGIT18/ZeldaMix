// TP's death (PROC_DEAD: procCoDeadInit / procCoDead, d_a_alink_demo.inc:2950) as WW Link (R21).
// Included in player_tu.cpp inside namespace ww, before ww_puppet.inc.
//
// LOGIC = TP: TP Link runs procCoDead (game over screen, event camera 9, music, fairy revive, restart).
// LOOK = WW: WW Link (the event puppet) plays WW's own death animations (tww dProcDead_init):
//   - ground / Iron Boots drowning (TP ANM_DIE) -> WW ANM_DIELONG (m34C2=1, XZ aligned to TP root joint
//                                                  so WW Link stays centered in camera 9 + dust at f129)
//   - water / swimming (TP ANM_SWIM_DIE)        -> WW ANM_SWIMDIE (also held across swim-death entry
//                                                  PROC_FALL / PROC_SWIM_WAIT ticks so no idle flash)
//   - horse / boar (TP ANM_HORSE_DIE)           -> WW ANM_LIEFORWARD (blended forward slump over Epona's
//                                                  mane with horse seat/facing + WW dead face 0x63)
//   - FLG2_FORCE_GAMEOVER                       -> TP plays ANM_WAIT; return false so WW falls through.
// Voices: TP procCoDeadInit calls voiceStart(Z2SE_AL_V_DIE / _SHORT, or UNDER_WATER in water), which
// ww/tp_voices.cpp maps to WW voices 22 / 23 whenever g_tpExecDrawsWw is true (no double voice).

namespace {
bool s_deadDropFx = false;
bool s_deadFaceOn = false;
f32 s_deadSwimY = 0.0f;
bool s_deadSwimYOk = false;
f32 s_deadPrevY = 0.0f;
bool s_deadPrevYOk = false;

bool zm_dead_swim_entry(::daAlink_c* tp, int tpProc) {
    if (tp == NULL) return false;
    if (::dComIfGs_getLife() != 0 && !zm_out_of_air()) return false;
    if (tpProc != ::daAlink_c::PROC_FALL && tpProc != ::daAlink_c::PROC_SWIM_WAIT &&
        tpProc != ::daAlink_c::PROC_SWIM_UP && tpProc != ::daAlink_c::PROC_SWIM_MOVE) {
        return false;
    }
    return tp->checkModeFlg(0x40000) != 0 ||
           (tp->checkNoResetFlg0(::daPy_py_c::FLG0_UNK_80) && !tp->checkNoResetFlg0(::daPy_py_c::FLG0_WATER_IN_MOVE));
}

void zm_dead_clear_face(daPy_lk_c* b) {
    if (!s_deadFaceOn) return;
    s_deadFaceOn = false;
    if (b != NULL) b->resetPriTextureAnime();
}
}  // namespace

// ww_body_follow (ww_body.inc): record Link's last frame Y before copy_pose overwrites g_body->current.pos
void zm_dead_note_y(f32 y) {
    s_deadPrevY = y;
    s_deadPrevYOk = true;
}

// zm_puppet_frame: align ground / Iron Boots death XZ to TP Link's body (root joint 0) so WW Link lies
// centered in TP's gameOverEvCamera (camera 9, sp1f4 +130 forward) where TP's ANM_DIE collapses; and keep
// swim-death entry (1-tick PROC_FALL before PROC_SWIM_WAIT -> PROC_DEAD) at Link's last WW frame height.
void zm_puppet_dead_place(::daAlink_c* tp, cXyz* pos) {
    if (tp == NULL || pos == NULL) return;
    if (tp->checkModeFlg(0x40000) != 0) {
        s_deadSwimY = pos->y;
        s_deadSwimYOk = true;
    } else if (zm_dead_swim_entry(tp, tp->mProcID)) {
        if (tp->mProcID == ::daAlink_c::PROC_FALL) {
            if (s_deadSwimYOk) {
                pos->y = s_deadSwimY;
            } else if (s_deadPrevYOk) {
                pos->y = s_deadPrevY;
            }
        }
        return;
    } else if (tp->mProcID != ::daAlink_c::PROC_DEAD) {
        s_deadSwimYOk = false;
        return;
    }
    if (tp->mProcID != ::daAlink_c::PROC_DEAD || tp->checkNoResetFlg2(::daPy_py_c::FLG2_FORCE_GAMEOVER)) return;
    if (tp->checkModeFlg(0x400) != 0 || tp->checkModeFlg(0x40000) != 0) return;
    if (tp->mpLinkModel == NULL) return;
    MtxP root = tp->mpLinkModel->getAnmMtx(0);
    pos->x = root[0][3];
    pos->z = root[2][3];
}

// The puppet (ww_puppet.inc procZmPuppet) on TP's PROC_DEAD: runs before zm_puppet_horse so horseback
// death also plays WW's forward slump on Epona. False: not dying (or forced gameover idle).
bool zm_puppet_dead(daPy_lk_c* b, int tpProc, int& puppetAnm) {
    ::daAlink_c* tp = ::daAlink_getAlinkActorClass();
    // Swim-death handoff passes through 1 tick of PROC_FALL (0x18) + ~3 ticks of PROC_SWIM_WAIT (0x7a)
    // before PROC_DEAD (0x150): hold WW's ANM_SWIMDIE frame 0 instead of falling through to ANM_WAITS.
    if (zm_dead_swim_entry(tp, tpProc)) {
        zm_dead_clear_face(b);
        b->m34C2 = 0;
        if (puppetAnm != daPy_lk_c::ANM_SWIMDIE) {
            b->setSingleMoveAnime(daPy_lk_c::ANM_SWIMDIE, 0.0f, 0.0f, -1, 3.0f);
            puppetAnm = daPy_lk_c::ANM_SWIMDIE;
            s_deadDropFx = false;
            ::zm::dev("dead: TP swim-death entry proc {:#x} -> WW {:#x} (hold)", tpProc, int(daPy_lk_c::ANM_SWIMDIE));
        }
        J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
        fc.setRate(0.0f);
        fc.setFrame(0.0f);
        if (J3DAnmTransform* tr = b->mAnmRatioUnder[daPy_lk_c::UNDER_MOVE0_e].getAnmTransform()) tr->setFrame(0.0f);
        b->m3530 = b->m3532 = 0;
        return true;
    }
    if (tpProc != ::daAlink_c::PROC_DEAD) {
        s_deadDropFx = false;
        zm_dead_clear_face(b);
        return false;
    }
    if (tp == NULL || tp->checkNoResetFlg2(::daPy_py_c::FLG2_FORCE_GAMEOVER)) {
        s_deadDropFx = false;
        zm_dead_clear_face(b);
        return false;
    }
    const bool horse = tp->checkModeFlg(0x400) != 0;
    const bool swim = !horse && tp->checkModeFlg(0x40000) != 0;
    if (horse) {
        // Horseback death (TP ANM_HORSE_DIE): face Epona's mane (zm_puppet_horse_place) and slump forward
        // over her neck (WW ANM_LIEFORWARD, same slumped pose as PROC_HORSE_COMEBACK) with WW's dead face.
        b->m34C2 = 1;
        if (puppetAnm != daPy_lk_c::ANM_LIEFORWARD) {
            b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, -1.0f);
            b->setSingleMoveAnime(daPy_lk_c::ANM_LIEFORWARD, 0.0f, 0.0f, -1, 18.0f);
            b->setPriTextureAnime(0x0063, 0);
            s_deadFaceOn = true;
            puppetAnm = daPy_lk_c::ANM_LIEFORWARD;
            s_deadDropFx = false;
            ::zm::dev("dead: TP PROC_DEAD -> WW {:#x} (horse forward slump)", int(daPy_lk_c::ANM_LIEFORWARD));
        }
        J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
        fc.setRate(0.0f);
        fc.setFrame(0.0f);
        if (J3DAnmTransform* tr = b->mAnmRatioUnder[daPy_lk_c::UNDER_MOVE0_e].getAnmTransform()) tr->setFrame(0.0f);
        b->m3530 = b->m3532 = 0;
        return true;
    }
    zm_dead_clear_face(b);
    const int anm = swim ? int(daPy_lk_c::ANM_SWIMDIE) : int(daPy_lk_c::ANM_DIELONG);
    b->m34C2 = swim ? 0 : 1;  // ground/boots: root stays on TP's body XZ (zm_puppet_dead_place)
    J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
    if (puppetAnm != anm) {
        b->setSingleMoveAnime(daPy_lk_c::daPy_ANM(anm), 0.0f, 0.0f, -1, 4.0f);
        puppetAnm = anm;
        s_deadDropFx = false;
        ::zm::dev("dead: TP PROC_DEAD -> WW {:#x} ({})", anm, swim ? "swim" : "ground");
    }
    const f32 end = f32(fc.getEnd());
    J3DAnmTransform* tpPack = tp->getNowAnmPackUnder(::daAlink_c::UNDER_0);
    const f32 tpLen = tpPack != NULL ? f32(tpPack->getFrameMax()) : 1.0f;
    f32 t = tpLen > 1.0f ? tp->mUnderFrameCtrl[0].getFrame() / tpLen : 1.0f;
    if (!(t >= 0.0f)) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    f32 f = t * end;
    if (f > end - 1.0f) f = end - 1.0f;
    if (!(f >= 0.0f)) f = 0.0f;
    fc.setRate(0.0f);
    fc.setFrame(f);
    if (J3DAnmTransform* tr = b->mAnmRatioUnder[daPy_lk_c::UNDER_MOVE0_e].getAnmTransform()) tr->setFrame(f);
    b->m3530 = b->m3532 = u16(f);
    // WW dProcDead: dust when Link hits the ground at frame 129 of ANM_DIELONG
    if (anm == daPy_lk_c::ANM_DIELONG) {
        if (!s_deadDropFx && f >= 129.0f) {
            s_deadDropFx = true;
            b->setFootEffectPosType(6);
        } else if (s_deadDropFx) {
            b->resetFootEffect();
        }
    }
    return true;
}

// After his puppet frame (ww_puppet.inc zm_puppet_frame, after zm_cs_face_puppet_after):
// playTextureAnime()'s pri-face branch (field_0x2 != 0xFFFF) resets m3530/m3532 to UPPER_MOVE2_e (0)
// on Epona's horseback death (ANM_LIEFORWARD + dead face 0x0063); pin it to closed eyes + dead mouth.
void zm_dead_puppet_after(daPy_lk_c* b) {
    if (!s_deadFaceOn || b == NULL) return;
    b->setPriTextureAnime(0x0063, 0);
    const u16 btpMax = b->mpAnmTexPatternData != NULL ? u16(b->mpAnmTexPatternData->getFrameMax()) : 0;
    const u16 btkMax = b->mpTexScrollResData != NULL ? u16(b->mpTexScrollResData->getFrameMax()) : 0;
    b->m3530 = btpMax > 1 ? std::min<u16>(132, u16(btpMax - 1)) : 0;
    b->m3532 = btkMax > 1 ? std::min<u16>(132, u16(btkMax - 1)) : 0;
}
