// TP's call grass (Obj_Yobikusa: hawk grass "Obj_Tbi", horse grass "Obj_Uma") as WW Link (story:
// Ordon's hawk fetches the cradle from the monkey). Included in player_tu.cpp inside namespace ww,
// before ww_puppet.inc.
//
// TP (d_a_obj_yobikusa.cpp, d_a_alink_whistle.inc, d_a_npc_tk.cpp):
//  - the grass offers carrying (attention CARRY, distance 42); TP Link's setDoStatus shows "Pick"
//    (BUTTON_STATUS_PICK) for an Obj_Yobikusa he isn't carrying; A -> procGrassWhistleGetInit: TP puts
//    his item away first (procPreActionUnequip), swings down (ANM_BOTTLE_SWING_DOWN), picks a reed at
//    frame 9 (setGrassWhistleModel: J_Tobi / J_Umak model, the grass setCarryNow -> its leaf regrows);
//  - procGrassWhistleWait: a compulsory event (event camera 12), the reed to his mouth
//    (GRASS_WHISTLE_START), "Blow" on A / "Back" on B; A plays it (GRASS_WHISTLE_PLAY, the reed's tune)
//    and 100 (hawk) / 140 (horse) frames later: hawk grass -> the hawk (NPC_TK) is told to come along the
//    grass's path (setEvent, setHawkPath); horse grass -> Epona is called (callHorse ->
//    procCoHorseCallWait: he turns to her) or a message if she can't come;
//  - the hawk's own event (TAKAYOSE) lands it on his arm: TP Link's demo HAWK_CATCH (procHawkCatch) ->
//    procHawkSubject: the item aim camera (checkHawkWait), the hawk on his left item joint
//    (getLeftItemMatrix), "Set free" on A: the hawk flies off along his facing + body angles and takes
//    the nearest cucco / carryable chicken-type thing ahead (the cradle) back to him; B lets it go.
// Here TP's own code runs Link through all of it (hooks.cpp handoff "whistle", the whistle's own event
// is "event"), and WW Link is drawn in TP Link's place (ww_puppet.inc) with WW poses for TP's (placeholders
// until the user picks: g_zmWhPose below). What starts it is his: TP's "Pick" by the grass and A.

namespace {
// WW poses for TP's whistle / hawk animations (WW daPy_ANM ids; "WHISTLEPOSE" tuning line overrides):
// [0] picking the reed (TP ANM_BOTTLE_SWING_DOWN), [1] the reed at his mouth and blowing (TP
// GRASS_WHISTLE_START / PLAY), [2] the hawk landing on his arm (TP ANM_HAWK_CATCH), [3] holding it up
// while aiming (TP ANM_HAWK_WAIT)
int g_zmWhPose[4] = {daPy_lk_c::ANM_PICKUP, daPy_lk_c::ANM_BINDRINKPRE, daPy_lk_c::ANM_BOOMCATCH, daPy_lk_c::ANM_BOOMCATCH};
// (WW: PICKUP bends down to the ground; BINDRINKPRE - before a drink from a bottle - raises his left hand
// to his mouth with puffed cheeks at frames 57-62; BOOMCATCH catches with the left hand held out)
// frames of those WW animations: [0] -, [1] the frame his hand reaches his mouth (held while it plays),
// [2] -, [3] the frame held while aiming ("WHISTLEFRAME" tuning line; past the end = its last frame),
// [4] where [1]'s raise starts (TP's reed-to-mouth runs from [4] to [1])
f32 g_zmWhFrame[5] = {0.0f, 62.0f, 0.0f, 999.0f, 57.0f};
// the reed in his left hand: x, y, z from the hand joint, then x / y / z turn ("REED" tuning line)
f32 g_zmReedOff[6] = {6.0f, 0.0f, 4.0f, 0.0f, 0.0f, 0.0f};
// the reed at his lips (TP: across the mouth, held at one end by the left hand, broad side out): his mouth is
// MOUTH x, y, z from his chin joint; the reed lies from the mouth toward his left hand, then REEDLIPS x, y, z
// along it and x / y / z turn (tuning lines; while TP raises it, it goes from the hand to the lips)
f32 g_zmMouthOff[3] = {12.0f, -3.0f, 0.0f};  // (chin joint: +x up to the lips)
f32 g_zmReedLips[6] = {0.0f, 0.0f, 10.0f, 0.0f, 90.0f, 0.0f};  // (its tip at his lips, the leaf out to his hand, broad side out)
// where the hawk perches: x, y, z from his left hand joint ("HAWKHAND" tuning line)
f32 g_zmHawkHand[3] = {0.0f, 0.0f, 0.0f};
bool s_whFaceOn = false;   // his face is the whistle's (WW pri texture anime, zm_whistle_face)
bool s_whPuppet = false;  // the puppet stands in for TP's whistle / hawk procs this frame
bool g_zmWhUpper = true;   // the hawk held in his boomerang's ready upper body (WHISTLEUPPER tuning line)
bool s_whUpper = false;    // that upper body is on

void zm_whistle_upper_off(daPy_lk_c* b) {
    if (!s_whUpper) return;
    s_whUpper = false;
    b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, -1.0f);
}

bool zm_whistle_tp_proc(int p) {
    return p == ::daAlink_c::PROC_GRASS_WHISTLE_GET || p == ::daAlink_c::PROC_GRASS_WHISTLE_WAIT ||
           p == ::daAlink_c::PROC_HAWK_CATCH || p == ::daAlink_c::PROC_HAWK_SUBJECT || p == ::daAlink_c::PROC_HORSE_CALL_WAIT;
}

// dev tuning: WHISTLEPOSE=a,b,c,d (hex WW anim ids), WHISTLEFRAME=a,b,c,d,e, REED=x,y,z,rx,ry,rz, WHISTLEUPPER=0/1,
// HAWKHAND=x,y,z lines of the live tuning file (ZM_DEV_LANTERN_FILE), re-read every 30 frames
void zm_whistle_dev_read() {
    static const char* s_file = std::getenv("ZM_DEV_LANTERN_FILE");
    static int s_tick = 0;
    if (s_file == nullptr || (s_tick++ % 30) != 0) return;
    FILE* f = std::fopen(s_file, "r");
    if (f == nullptr) return;
    char line[160];
    while (std::fgets(line, sizeof(line), f)) {
        char* eq = std::strchr(line, '=');
        if (eq == nullptr) continue;
        *eq = 0;
        const char* v = eq + 1;
        if (!std::strcmp(line, "WHISTLEPOSE")) {
            std::sscanf(v, "%x,%x,%x,%x", (unsigned*)&g_zmWhPose[0], (unsigned*)&g_zmWhPose[1], (unsigned*)&g_zmWhPose[2], (unsigned*)&g_zmWhPose[3]);
        } else if (!std::strcmp(line, "WHISTLEFRAME")) {
            std::sscanf(v, "%f,%f,%f,%f,%f", &g_zmWhFrame[0], &g_zmWhFrame[1], &g_zmWhFrame[2], &g_zmWhFrame[3], &g_zmWhFrame[4]);
        } else if (!std::strcmp(line, "MOUTH")) {
            std::sscanf(v, "%f,%f,%f", &g_zmMouthOff[0], &g_zmMouthOff[1], &g_zmMouthOff[2]);
        } else if (!std::strcmp(line, "REEDLIPS")) {
            f32* m = g_zmReedLips;
            std::sscanf(v, "%f,%f,%f,%f,%f,%f", &m[0], &m[1], &m[2], &m[3], &m[4], &m[5]);
        } else if (!std::strcmp(line, "REED")) {
            f32* m = g_zmReedOff;
            std::sscanf(v, "%f,%f,%f,%f,%f,%f", &m[0], &m[1], &m[2], &m[3], &m[4], &m[5]);
        } else if (!std::strcmp(line, "WHISTLEUPPER")) {
            g_zmWhUpper = std::atoi(v) != 0;
        } else if (!std::strcmp(line, "HAWKHAND")) {
            std::sscanf(v, "%f,%f,%f", &g_zmHawkHand[0], &g_zmHawkHand[1], &g_zmHawkHand[2]);
        }
    }
    std::fclose(f);
}

// his pose for TP's: anim id, at a frame (rate 0) or played at its own pace (frame < 0)
void zm_whistle_pose(daPy_lk_c* b, int& cur, int anm, f32 frame) {
    J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
    if (anm != cur) {
        b->setSingleMoveAnime(daPy_lk_c::daPy_ANM(anm), frame < 0.0f ? 1.0f : 0.0f, frame < 0.0f ? 0.0f : frame, -1, 4.0f);
        cur = anm;
        ::zm::dev("whistle: WW pose {:#x} ({} frames)", anm, int(fc.getEnd()));
    }
    if (frame >= 0.0f) {
        // (anims with an upper-body part run it on its own frame control: both held at the frame)
        J3DFrameCtrl* ctrls[2] = {&fc, &b->mFrameCtrlUpper[daPy_lk_c::UPPER_MOVE0_e]};
        for (J3DFrameCtrl* c : ctrls) {
            const f32 end = f32(c->getEnd());
            c->setFrame(frame > end - 1.0f ? end - 1.0f : frame);
            c->setRate(0.0f);
        }
    }
}

// TP's frame through its animation (0..1) on an under / upper frame control
f32 zm_tp_progress(::daAlink_c* a, bool upper) {
    J3DAnmTransform* anm = upper ? a->getNowAnmPackUpper(::daAlink_c::UPPER_2) : a->getNowAnmPackUnder(::daAlink_c::UNDER_0);
    const f32 len = anm != NULL ? f32(anm->getFrameMax()) : 1.0f;
    const f32 f = upper ? a->mUpperFrameCtrl[2].getFrame() : a->mUnderFrameCtrl[0].getFrame();
    const f32 t = len > 1.0f ? f / len : 1.0f;
    return t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
}

// His WW face for TP's (user pick 2026-10-23, option A). TP: the reed pick plays BOTTLE_SWING_DOWN's face (eyes
// down at the grass, FBINSWINGU) -> WW's own face for his pick pose, tpickup (0x60: round "o" mouth, eyes down),
// frame for frame with the pose; the reed to his lips (setFacePriAnime(GRASS_WHISTLE_START)): eyes open while it
// comes up, shut as it reaches his lips, shut through "Blow" and the tune -> WW tbindrinkpre2 (0x85: the mouth
// opens to the round "o" at 46, lids close 51-53) over TP's raise, then tbindrinking2 (0x86: "o", lids shut);
// after the tune TP's setFaceBasicTexture(FTANM_0) -> his own face again. Out: WW tex anime table index
// (mTexAnmIndexTable) and its frame. False: no whistle face.
bool zm_whistle_face_pick(daPy_lk_c* b, ::daAlink_c* a, int& idx, int& frame) {
    if (a->mProcID == ::daAlink_c::PROC_GRASS_WHISTLE_GET) {
        if (b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e].getEnd() < 2) return false;
        idx = 0x60;
        frame = int(b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e].getFrame());  // (the pose follows TP's swing)
        return true;
    }
    if (a->mProcID != ::daAlink_c::PROC_GRASS_WHISTLE_WAIT) return false;
    const int timer = a->mProcVar0.field_0x3008;
    if (a->mProcVar5.field_0x3012 != 0 || timer < 0) return false;
    f32 t = timer != 0 ? 1.0f : zm_tp_progress(a, a->mProcVar2.field_0x300c != 3) / 0.95f;  // (TP holds its raise a frame short of the end)
    if (t > 1.0f) t = 1.0f;
    idx = t < 1.0f ? 0x85 : 0x86;
    frame = t < 1.0f ? 36 + int(t * 17.0f) : 0;
    return true;
}

void zm_whistle_face_off(daPy_lk_c* b) {
    if (!s_whFaceOn) return;
    s_whFaceOn = false;
    b->resetPriTextureAnime();
    ::zm::dev("whistle face: off");
}

// after his frame: the face picked for TP's phase over the one his pose set (playTextureAnime ran)
void zm_whistle_face(daPy_lk_c* b, ::daAlink_c* a) {
    static int s_idx = -1;
    int idx = -1, fr = 0;
    if (!s_whPuppet || a == NULL || !zm_whistle_face_pick(b, a, idx, fr)) {
        zm_whistle_face_off(b);
        s_idx = -1;
        return;
    }
    b->setPriTextureAnime(u16(idx), fr);
    b->m3530 = u16(fr);
    b->m3532 = u16(idx == 0x86 ? 0 : fr);
    s_whFaceOn = true;
    if (idx != s_idx) ::zm::dev("whistle face: WW tex {:#x} (TP proc {:#x} timer {})", idx, int(a->mProcID), int(a->mProcVar0.field_0x3008));
    s_idx = idx;
}
}  // namespace

// checkNextActionFromButton (port rule), after setDoStatus: TP's "Pick" by a call grass (TP setDoStatus:
// attention CARRY on an Obj_Yobikusa not carried, on foot, no Iron Boots on a magnet), A picks a reed:
// TP's procGrassWhistleGetInit on TP Link from his position, TP's code runs Link from here (hooks.cpp
// "whistle"). True: he picked one.
bool zm_whistle_check(daPy_lk_c* b) {
    if (b->mpAttnEntryA == NULL || b->mpAttnActorA == NULL || b->mpAttnActorLockOn != NULL) return false;
    if (b->mpAttnEntryA->mType != ::fopAc_attn_CARRY_e || fopAcM_GetName(b->mpAttnActorA) != ::fpcNm_Obj_Yobikusa_e) return false;
    if (::fopAcM_checkCarryNow(b->mpAttnActorA) || !b->mAcch.ChkGroundHit() || b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM)) return false;
    ::dComIfGp_setDoStatus(::BUTTON_STATUS_PICK, 0);
    if (!b->doTrigger()) return false;
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (a == NULL) return false;
    // TP puts the item in his hand away first (procPreActionUnequip): his WW item, and a TP one TP Link
    // holds for him (rod, Ball and Chain, Dominion Rod) the TP way
    if (b->mEquipItem != daPy_lk_c::daPyItem_NONE_e) b->deleteEquipItem(FALSE);
    zm_tp_item_clear(a, ::dItemNo_NONE_e);
    a->current.pos = a->old.pos = b->current.pos;
    a->shape_angle = b->shape_angle;
    a->shape_angle.x = a->shape_angle.z = 0;
    a->current.angle = a->shape_angle;
    a->speedF = 0.0f;
    a->speed = cXyz::Zero;
    a->field_0x27f4 = b->mpAttnActorA;
    a->procGrassWhistleGetInit();
    b->mNormalSpeed = 0.0f;
    b->speedF = 0.0f;
    ::zm::dev("whistle: picks a reed of call grass type {} (path {:#x}) at ({:.0f}, {:.0f}, {:.0f}), TP proc {:#x}",
              ((::daObjYobikusa_c*)b->mpAttnActorA)->getType(), int(((::daObjYobikusa_c*)b->mpAttnActorA)->getPathID()),
              b->mpAttnActorA->current.pos.x, b->mpAttnActorA->current.pos.y, b->mpAttnActorA->current.pos.z, int(a->mProcID));
    return true;
}

// The puppet (ww_puppet.inc procZmPuppet) on TP's whistle / hawk procs: WW poses for TP's. False: not
// one of them (TP's horse-call wait turns him to Epona: his plain wait / walk).
bool zm_puppet_whistle(daPy_lk_c* b, int proc, int& cur) {
    s_whPuppet = false;
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (s_whUpper && proc != ::daAlink_c::PROC_HAWK_SUBJECT) zm_whistle_upper_off(b);
    if (a == NULL || !zm_whistle_tp_proc(proc) || proc == ::daAlink_c::PROC_HORSE_CALL_WAIT) return false;
    zm_whistle_dev_read();
    s_whPuppet = true;
    b->m34C2 = 0;
    J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
    if (proc == ::daAlink_c::PROC_GRASS_WHISTLE_GET) {
        // TP's swing down, frame for frame through WW's (the reed is picked at TP's frame 9)
        zm_whistle_pose(b, cur, g_zmWhPose[0], 0.0f);
        zm_whistle_pose(b, cur, g_zmWhPose[0], zm_tp_progress(a, false) * f32(fc.getEnd()));
    } else if (proc == ::daAlink_c::PROC_GRASS_WHISTLE_WAIT) {
        // the reed to his mouth with TP's GRASS_WHISTLE_START (upper body; the horse flute's under), held
        // there while it waits for A and while it plays
        const bool flute = a->mProcVar2.field_0x300c == 3;
        const f32 t = a->mProcVar0.field_0x3008 != 0 ? 1.0f : zm_tp_progress(a, !flute);
        zm_whistle_pose(b, cur, g_zmWhPose[1], 0.0f);
        const f32 hold = g_zmWhFrame[1] < f32(fc.getEnd()) - 1.0f ? g_zmWhFrame[1] : f32(fc.getEnd()) - 1.0f;
        const f32 from = g_zmWhFrame[4] < hold ? g_zmWhFrame[4] : hold;
        zm_whistle_pose(b, cur, g_zmWhPose[1], from + t * (hold - from));
    } else if (proc == ::daAlink_c::PROC_HAWK_CATCH) {
        zm_whistle_pose(b, cur, g_zmWhPose[2], 0.0f);
        zm_whistle_pose(b, cur, g_zmWhPose[2], zm_tp_progress(a, false) * f32(fc.getEnd()));
    } else {  // PROC_HAWK_SUBJECT: holding the hawk up, aimed as TP Link (his body angles)
        zm_whistle_pose(b, cur, g_zmWhPose[3], g_zmWhFrame[3]);
        // the hawk up by his head, ready to send: his boomerang's ready upper body (WW procBoomerangSubject
        // BOOMWAIT; TP ANM_HAWK_WAIT holds it on the raised forearm) - "WHISTLEUPPER=0" for the full-body pose
        if (g_zmWhUpper && !s_whUpper) {
            b->setActAnimeUpper(dRes_INDEX_LKANM_BCK_BOOMWAIT_e, daPy_lk_c::UPPER_MOVE2_e, 0.0f, 0.0f, -1, -1.0f);
            b->m_pbCalc[daPy_lk_c::PART_UPPER_e]->setRatio(2, 1.0f);
            s_whUpper = true;
        }
        b->mBodyAngle.x = a->mBodyAngle.x;  // (TP: setBodyAngleToCamera; the hawk flies along them)
        b->mBodyAngle.y = a->mBodyAngle.y;
    }
    return true;
}

// TP's button prompts (Blow / Back, Set free) that TP's execute set this frame: his WW frame in the puppet
// writes his own (none) over them - kept from before his frame (ww_puppet.inc)
namespace {
u8 s_whStatus[0x4A];  // dComIfG_item_info_class mRStatus .. mNunZSetFlag
bool s_whStatusSaved = false;
}
void zm_whistle_puppet_before(::daAlink_c* tp) {
    s_whStatusSaved = tp != NULL && zm_whistle_tp_proc(tp->mProcID);
    if (s_whStatusSaved) std::memcpy(s_whStatus, &::g_dComIfG_gameInfo.play.mItemInfo.mRStatus, sizeof(s_whStatus));
}

// After his puppet frame (ww_puppet.inc): TP's reed / horse call pendant (TP Link's held item model,
// set on TP's whistle procs) placed in his left hand; drawn by ww_lantern_draw.
void zm_whistle_puppet_after(daPy_lk_c* b) {
    if (s_whStatusSaved) std::memcpy(&::g_dComIfG_gameInfo.play.mItemInfo.mRStatus, s_whStatus, sizeof(s_whStatus));
    s_whStatusSaved = false;
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    zm_whistle_face(b, a);  // (his face for TP's)
    if (!s_whPuppet || a == NULL || a->mHeldItemModel == NULL) return;
    if (a->mEquipItem != 0x104 && a->mEquipItem != ::dItemNo_HORSE_FLUTE_e) return;
    // in his hand (TP's pick)
    mDoMtx_stack_c::copy(b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e));
    mDoMtx_stack_c::transM(g_zmReedOff[0], g_zmReedOff[1], g_zmReedOff[2]);
    mDoMtx_stack_c::XYZrotM(cM_deg2s(g_zmReedOff[3]), cM_deg2s(g_zmReedOff[4]), cM_deg2s(g_zmReedOff[5]));
    // at his lips (TP's GRASS_WHISTLE_START brings it there; held there through "Blow" and the tune)
    if (a->mProcID == ::daAlink_c::PROC_GRASS_WHISTLE_WAIT) {
        const f32 t = a->mProcVar0.field_0x3008 != 0 ? 1.0f : zm_tp_progress(a, a->mProcVar2.field_0x300c != 3);
        f32 s = (t - 0.5f) / 0.45f;  // (the second half of TP's raise)
        s = s < 0.0f ? 0.0f : (s > 1.0f ? 1.0f : s);
        cXyz hand, mouth;
        mDoMtx_multVecZero(b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e), &hand);
        mDoMtx_stack_c::copy(b->mpCLModel->getAnmMtx(CL_JNT_CHIN_JNT_e));
        const cXyz mouthOff(g_zmMouthOff[0], g_zmMouthOff[1], g_zmMouthOff[2]);
        mDoMtx_stack_c::multVec(&mouthOff, &mouth);
        cXyz d = hand - mouth;
        if (s > 0.0f && d.abs() > 1.0f) {
            const cXyz at = hand + (mouth - hand) * s;
            mDoMtx_stack_c::transS(at.x, at.y, at.z);
            mDoMtx_stack_c::YrotM(cM_atan2s(d.x, d.z));  // (local z along mouth -> hand)
            mDoMtx_stack_c::XrotM(cM_atan2s(-d.y, d.absXZ()));
            mDoMtx_stack_c::transM(g_zmReedLips[0], g_zmReedLips[1], g_zmReedLips[2]);
            mDoMtx_stack_c::XYZrotM(cM_deg2s(g_zmReedLips[3]), cM_deg2s(g_zmReedLips[4]), cM_deg2s(g_zmReedLips[5]));
        }
    }
    a->mHeldItemModel->setBaseTRMtx(mDoMtx_stack_c::get());
    a->mHeldItemModel->calc();
}

// the puppet stands in for TP's whistle / hawk procs (ww_body.inc: his head for TP's cameras)
bool zm_whistle_puppet_on() { return s_whPuppet; }

// ww_lantern_draw (ww_body.inc): the reed while the puppet holds it
bool zm_whistle_reed_shown() {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    return s_whPuppet && a != NULL && a->mHeldItemModel != NULL && (a->mEquipItem == 0x104 || a->mEquipItem == ::dItemNo_HORSE_FLUTE_e) &&
           (a->mProcID == ::daAlink_c::PROC_GRASS_WHISTLE_GET || a->mProcID == ::daAlink_c::PROC_GRASS_WHISTLE_WAIT);
}

// TP's hawk perches on TP Link's left item joint (daNPC_TK_c::setMasterShoulder: getLeftItemMatrix):
// his left hand while he stands in for TP's hawk procs (ww/tp_fishing.cpp hook). False: not now.
bool zm_whistle_hawk_mtx(daPy_lk_c* b, Mtx out) {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (!s_whPuppet || a == NULL || b == NULL || (a->mProcID != ::daAlink_c::PROC_HAWK_CATCH && a->mProcID != ::daAlink_c::PROC_HAWK_SUBJECT)) {
        return false;
    }
    mDoMtx_stack_c::copy(b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e));
    mDoMtx_stack_c::transM(g_zmHawkHand[0], g_zmHawkHand[1], g_zmHawkHand[2]);
    cMtx_copy(mDoMtx_stack_c::get(), out);
    return true;
}

// Each of his frames: his hawk-holding upper body off once he is back to his own procs; dev (ZM_DEV_WHISTLE)
// trace of what TP's whistle / hawk / cradle do (proc, the hawk's action, the cradle's carry)
void zm_whistle_trace(daPy_lk_c* b) {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (a == NULL) return;
    if (s_whUpper && b != NULL && b->mCurProc != daPy_lk_c::daPyProc_ZM_PUPPET_e) zm_whistle_upper_off(b);  // (back to his own)
    if (s_whFaceOn && b != NULL && b->mCurProc != daPy_lk_c::daPyProc_ZM_PUPPET_e) zm_whistle_face_off(b);
    static const bool s_dev = std::getenv("ZM_DEV_WHISTLE") != nullptr;  // (the trace: lab only)
    if (!s_dev) return;
    static int s_proc = -1, s_hawk = -1, s_timer = 0x7fff;
    const int p = a->mProcID;
    const int timer = zm_whistle_tp_proc(p) ? a->mProcVar0.field_0x3008 : 0;
    ::daNPC_TK_c* hawk = (::daNPC_TK_c*)::fopAcM_SearchByName(s16(::fpcNm_NPC_TK_e));
    const int hm = hawk != NULL ? hawk->mActionType : -1;
    if ((zm_whistle_tp_proc(p) && p != s_proc) || hm != s_hawk || (timer != s_timer && (timer == 0 || timer == 1 || timer == -1))) {
        ::zm::dev("whistle trace: TP proc {:#x} timer {} | hawk action {} at ({:.0f}, {:.0f}, {:.0f}) carry {:#x} | event {}", p, timer, hm,
                  hawk ? hawk->current.pos.x : 0.0f, hawk ? hawk->current.pos.y : 0.0f, hawk ? hawk->current.pos.z : 0.0f,
                  hawk && hawk->field_0x634 ? int(fopAcM_GetName(hawk->field_0x634)) : -1, ::dComIfGp_event_runCheck() ? 1 : 0);
    }
    s_proc = p;
    s_hawk = hm;
    s_timer = timer;
}

// Lab: ZM_DEV_WHISTLE=1 logs the scene's call grass, hawks and cradles 2 s in (lab spots); =hawk / =horse
// also puts a call grass of that type (TP argument 0 / 1, no path, no placing) 150 in front of him
void ww_lab_whistle(::daAlink_c* alink) {
    static const char* s_on = std::getenv("ZM_DEV_WHISTLE");
    if (!s_on) return;
    static int s_wait = 0;
    if (++s_wait != 60) return;
    ::fopAcIt_Executor([](void* p, void*) -> int {
        ::fopAc_ac_c* ac = (::fopAc_ac_c*)p;
        const s16 nm = fopAcM_GetName(ac);
        if (nm == ::fpcNm_Obj_Yobikusa_e || nm == ::fpcNm_NPC_TK_e || nm == ::fpcNm_OBJ_KAGO_e) {
            ::zm::dev("lab whistle: {} (profile {:#x}) arg {} param {:#010x} room {} at ({:.0f}, {:.0f}, {:.0f}) angle {:#x}",
                      nm == ::fpcNm_Obj_Yobikusa_e ? "call grass" : (nm == ::fpcNm_NPC_TK_e ? "hawk" : "cradle/basket"), int(nm),
                      int(ac->argument), ::fopAcM_GetParam(ac), int(fopAcM_GetRoomNo(ac)), ac->current.pos.x, ac->current.pos.y,
                      ac->current.pos.z, u16(ac->shape_angle.y));
        }
        return 0;
    }, nullptr);
    if (std::strcmp(s_on, "hawk") == 0 || std::strcmp(s_on, "horse") == 0) {
        const s16 yaw = alink->shape_angle.y;
        cXyz pos(alink->current.pos.x + 150.0f * cM_ssin(yaw), alink->current.pos.y, alink->current.pos.z + 150.0f * cM_scos(yaw));
        csXyz ang(0, s16(yaw + 0x8000), 0);
        const fpc_ProcID id = ::fopAcM_create(::fpcNm_Obj_Yobikusa_e, 0x000000FF, &pos, fopAcM_GetRoomNo(alink), &ang, nullptr,
                                              s_on[1] == 'a' ? 0 : 1);
        ::zm::dev("lab whistle: {} grass created (id {}) at ({:.0f}, {:.0f}, {:.0f})", s_on, int(id), pos.x, pos.y, pos.z);
    }
}

}  // namespace ww
namespace zm {
// hooks.cpp: TP's own code runs Link through the call grass and the hawk (not all of it is an event)
bool ww_whistle_tp_runs(daAlink_c* link) {
    static const bool s_tpLab = [] { const char* v = std::getenv("ZM_DEV_TPLINK"); return v && *v == '1'; }();  // (references)
    return link != nullptr && !s_tpLab && ww::zm_whistle_tp_proc(link->mProcID);
}
}  // namespace zm
namespace ww {
