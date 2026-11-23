// TP's death (PROC_DEAD: procCoDeadInit / procCoDead, d_a_alink_demo.inc:2950) as WW Link (R21).
// Included in player_tu.cpp inside namespace ww, before ww_puppet.inc.
//
// LOGIC = TP: TP Link runs procCoDead (game over screen, event camera 9, music, fairy revive, restart).
// LOOK = WW: WW Link (the event puppet) plays WW's own death animations (tww dProcDead_init):
//   - ground (TP ANM_DIE)            -> WW ANM_DIELONG (collapse + dust at frame 129)
//   - water / drowning (ANM_SWIM_DIE)-> WW ANM_SWIMDIE
//   - horse / boar (ANM_HORSE_DIE)   -> WW ANM_SHIPDIE (seated slump; zm_puppet_horse_place keeps seat)
//   - FLG2_FORCE_GAMEOVER            -> TP plays ANM_WAIT; return false so WW falls through to ANM_WAITS.
// Voices: TP procCoDeadInit calls voiceStart(Z2SE_AL_V_DIE / _SHORT), which ww/tp_voices.cpp maps to
// WW voices 22 / 23 whenever g_tpExecDrawsWw is true (no double voice).

namespace {
bool s_deadDropFx = false;
}  // namespace

// The puppet (ww_puppet.inc procZmPuppet) on TP's PROC_DEAD: runs before zm_puppet_horse so horseback
// death also plays WW's seated death pose. False: not dying (or forced gameover idle).
bool zm_puppet_dead(daPy_lk_c* b, int tpProc, int& puppetAnm) {
    if (tpProc != ::daAlink_c::PROC_DEAD) {
        s_deadDropFx = false;
        return false;
    }
    ::daAlink_c* tp = ::daAlink_getAlinkActorClass();
    if (tp == NULL || tp->checkNoResetFlg2(::daPy_py_c::FLG2_FORCE_GAMEOVER)) {
        s_deadDropFx = false;
        return false;
    }
    const bool horse = tp->checkModeFlg(0x400) != 0;
    const bool swim = !horse && tp->checkModeFlg(0x40000) != 0;
    const int anm = horse ? int(daPy_lk_c::ANM_SHIPDIE)
                  : swim  ? int(daPy_lk_c::ANM_SWIMDIE)
                          : int(daPy_lk_c::ANM_DIELONG);
    b->m34C2 = 0;
    J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
    if (puppetAnm != anm) {
        b->setSingleMoveAnime(daPy_lk_c::daPy_ANM(anm), 0.0f, 0.0f, -1, 4.0f);
        puppetAnm = anm;
        s_deadDropFx = false;
        ::zm::dev("dead: TP PROC_DEAD -> WW {:#x} ({})", anm, horse ? "horse/ship" : swim ? "swim" : "ground");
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
