// The Wind Waker body next to TP's player. Included at the end of
// player_unit.cc (outside namespace ww, after tww's code), so it sees
// ww::daPy_lk_c.
//
// TP's daAlink_c stays the registered player: every TP actor, the camera and
// the event system keep talking to it. While WW Link is active,
// daAlink_c::execute is replaced by the body's execute (tww's own update:
// input, procs, movement, collision against TP's world, animation), and the
// result is copied onto daAlink_c each frame. TP-only situations hand Link back
// to daAlink_c's own code.
// It opens namespaces ww and zm itself.

namespace ww {

// First-person bow arms, posed for the camera as Wind Waker HD does (user:
// break the model, stretch the arms): the string arm a long strip from the
// bottom-left corner to the hand, the bow arm running off the bottom-right
// corner. Per joint, an extra rotation (degrees, X/Y/Z, after the animation's)
// and a factor on its offset from its parent (stretches the bone before it).
// Only while his bow view is first person.
// ZM_DEV_FPARM="joint:rx,ry,rz,len;..." overrides the table (dev sweeps).
struct FpArmJoint {
  int joint;
  f32 rx, ry, rz, len;
};
// Returns the table: ZM_DEV_FPARM's joints, read on the first call (empty
// without it).
inline const std::vector<FpArmJoint>& FpArmTable() {
  static std::vector<FpArmJoint> s_table = [] {
    std::vector<FpArmJoint> t;
    if (const char* v = std::getenv("ZM_DEV_FPARM")) {
      for (const char* p = v; *p;) {
        FpArmJoint j = {0, 0.0f, 0.0f, 0.0f, 1.0f};
        if (std::sscanf(p, "%d:%f,%f,%f,%f", &j.joint, &j.rx, &j.ry, &j.rz,
                        &j.len) >= 2) {
          t.push_back(j);
        }
        const char* e = std::strchr(p, ';');
        if (!e) {
          break;
        }
        p = e + 1;
      }
    }
    return t;
  }();
  return s_table;
}

// The Double Clawshot's right-hand shots: WW's pose with his arms swapped and
// mirrored (WW has no right-hand hookshot animation; user: alternate hands,
// mirrored pose). cl's arms are mirror images in their parents' frames,
// mirrored across the local z axis (rest poses: shoulder and upper arm Euler
// (x, y, z) <-> (-x, -y, z), forearm the same, the hands a fixed roll apart): a
// joint's local rotation goes to its partner as q -> (-qx, -qy, qz, qw) times
// the rest correction conj(S(rest)) * partner rest, its translation with z
// negated. The callback runs in joint order (left arm 5-8, then right 9-12):
// the right arm takes the left's pose of this frame, the left the right's of
// the last frame.
namespace {
constexpr int kArmL[4] = {CL_JNT_LSHOULDER_JNT_e, CL_JNT_LARMA_JNT_e,
                          CL_JNT_LARMB_JNT_e, CL_JNT_CL_LHANDA_e};
constexpr int kArmR[4] = {CL_JNT_RSHOULDER_JNT_e, CL_JNT_RARMA_JNT_e,
                          CL_JNT_RARMB_JNT_e, CL_JNT_CL_RHANDA_e};
// Each arm joint's own WW pose as the callback last saw it (rotation,
// transform; g_arm_have: seen yet), kept for its mirror partner.
Quaternion g_arm_q[CL_NUM_JNTS_e];
J3DTransformInfo g_arm_t[CL_NUM_JNTS_e];
bool g_arm_have[CL_NUM_JNTS_e] = {};

// the reflected axis of the arms' parent frames (dev: ZM_DEV_ARMMIR=x|y|z)
int g_arm_mir_axis = 2;
// Returns rotation `q` mirrored by the reflection of axis g_arm_mir_axis.
Quaternion QuatMirror(const Quaternion& q) {
  switch (g_arm_mir_axis) {
    case 0: return Quaternion{q.x, -q.y, -q.z, q.w};
    case 1: return Quaternion{-q.x, q.y, -q.z, q.w};
    default: return Quaternion{-q.x, -q.y, q.z, q.w};
  }
}
Quaternion QuatConj(const Quaternion& q) {
  return Quaternion{-q.x, -q.y, -q.z, q.w};
}
// Returns joint `jnt`'s rest rotation in cl's model data.
Quaternion RestQuat(daPy_lk_c* b, int jnt) {
  const J3DTransformInfo& t =
      b->mpCLModelData->getJointNodePointer(jnt)->getTransformInfo();
  Quaternion q;
  JMAEulerToQuat(t.mRotation.x, t.mRotation.y, t.mRotation.z, &q);
  return q;
}
// the partner's local pose mirrored onto this joint
void ArmMirrorFrom(daPy_lk_c* b, int jnt, int partner, J3DTransformInfo* info,
                   Quaternion* quat) {
  if (!g_arm_have[partner]) {
    return;
  }
  const Quaternion corr = [&] {
    Quaternion c, a = QuatConj(QuatMirror(RestQuat(b, partner))),
                  r = RestQuat(b, jnt);
    mDoMtx_QuatConcat(&a, &r, &c);
    return c;
  }();
  Quaternion m = QuatMirror(g_arm_q[partner]);
  mDoMtx_QuatConcat(&m, &corr, quat);
  info->mScale = g_arm_t[partner].mScale;
  info->mTranslate = g_arm_t[partner].mTranslate;
  if (g_arm_mir_axis == 0) {
    info->mTranslate.x = -info->mTranslate.x;
  } else if (g_arm_mir_axis == 1) {
    info->mTranslate.y = -info->mTranslate.y;
  } else {
    info->mTranslate.z = -info->mTranslate.z;
  }
}
}  // namespace

// At the end of WW's joint callback, per joint of cl (its local pose `info`,
// `quat`, changed in place): his legs in TP's sand, the Double Clawshot's and
// the Ball and Chain's mirrored arms and torso, and the first-person bow table.
void ZmFpArmPose(daPy_lk_c* b, int joint_no, J3DTransformInfo* info,
                 Quaternion* quat) {
  // drowning in TP's sand: his legs stay under it (quicksand.inc)
  ZmSandLegs(joint_no, info);
  static const bool kAxisRead = [] {
    if (const char* v = std::getenv("ZM_DEV_ARMMIR")) {
      g_arm_mir_axis = v[0] == 'x' ? 0 : v[0] == 'y' ? 1 : 2;
    }
    return true;
  }();
  (void)kAxisRead;
  // his torso too: WW's hookshot aim turns his chest to bring the left shoulder
  // forward; with only the arms swapped that twist pointed the right arm out
  // sideways (user). The torso joints are their own mirror partners (frames
  // lateral along z; rests symmetric). BODY_CHN carries his aim (mBodyAngle,
  // added in WW's callback before this) and stays. Dev: ZM_DEV_TORSOMIR=list of
  // joint numbers.
  static std::vector<int> s_torso = [] {
    // head too: it kept the left-handed counter-turn
    std::vector<int> t = {CL_JNT_STOMACH_JNT_e, CL_JNT_CHEST_JNT_e,
                          CL_JNT_NECK_JNT_e, CL_JNT_HEAD_JNT_e};
    if (const char* v = std::getenv("ZM_DEV_TORSOMIR")) {
      t.clear();
      for (const char* p = v; *p;) {
        t.push_back(std::atoi(p));
        const char* e = std::strchr(p, ',');
        if (!e) {
          break;
        }
        p = e + 1;
      }
    }
    return t;
  }();
  if ((g_zm_hook_right && ZmHookDouble(b)) || ZmIronballMirror(b)) {
    for (int t : s_torso) {
      if (t != joint_no) {
        continue;
      }
      if (joint_no == CL_JNT_HEAD_JNT_e) {
        // WW turned his head toward what he looks at (jointBeforeCB: head gets
        // m3564 as Euler (y, z, x): Euler(x, y, 0) then Euler(0, 0, z) after
        // the animation): only the animation is mirrored, his look kept
        // (mirrored, it looked the other way: user, head broken)
        const s16 lx = b->m3564.y, ly = b->m3564.z, lz = b->m3564.x;
        Quaternion lxy, lzq, look, look_inv, anim, tmp;
        JMAEulerToQuat(lx, ly, 0, &lxy);
        JMAEulerToQuat(0, 0, lz, &lzq);
        mDoMtx_QuatConcat(&lxy, &lzq, &look);
        look_inv = QuatConj(look);
        mDoMtx_QuatConcat(quat, &look_inv, &anim);
        tmp = QuatMirror(anim);
        mDoMtx_QuatConcat(&tmp, &look, quat);
      } else {
        *quat = QuatMirror(*quat);
      }
      info->mTranslate.z = -info->mTranslate.z;
    }
  }
  for (int i = 0; i < 4; ++i) {
    const bool left = joint_no == kArmL[i], right = joint_no == kArmR[i];
    if (!left && !right) {
      continue;
    }
    g_arm_q[joint_no] = *quat;  // WW's own pose, kept for the partner
    g_arm_t[joint_no] = *info;
    g_arm_have[joint_no] = true;
    if ((g_zm_hook_right && ZmHookDouble(b)) || ZmIronballMirror(b)) {
      ArmMirrorFrom(b, joint_no, left ? kArmR[i] : kArmL[i], info, quat);
    }
    break;
  }
  if (!b->checkPlayerNoDraw() || !b->checkBowItem(b->mEquipItem)) {
    return;
  }
  for (const FpArmJoint& j : FpArmTable()) {
    if (j.joint != joint_no) {
      continue;
    }
    if (j.rx != 0.0f || j.ry != 0.0f || j.rz != 0.0f) {
      Quaternion add, cur = *quat;
      JMAEulerToQuat(static_cast<s16>(j.rx * 182.044f),
                     static_cast<s16>(j.ry * 182.044f),
                     static_cast<s16>(j.rz * 182.044f), &add);
      mDoMtx_QuatConcat(&cur, &add, quat);
    }
    info->mTranslate.x *= j.len;
    info->mTranslate.y *= j.len;
    info->mTranslate.z *= j.len;
  }
}

// tww's makeBgWait (create phase 3), reduced to what a body joining a running
// TP scene needs: settle on TP's ground, choose the starting proc, bind the
// animation calculators to the joints and pose once. WW's start modes,
// restart-room saves and ship starts belong to WW's scenes and stay out.
inline bool WwBodyStart(daPy_lk_c* b) {
  b->mAcch.CrrPos(*dComIfG_Bgsp());
  if (b->mAcch.GetGroundH() == -G_CM3D_F_INF) {
    return false;
  }
  b->setWaterY();
  b->setRoomInfo();
  if (b->changeSwimProc()) {
    b->procSwimWait_init(0);
    b->m34C2 = 0;
  } else if (b->current.pos.y - b->mAcch.GetGroundH() > 30.1f) {
    b->procFall_init(1, 0.0f);
  } else {
    b->procWait_init();
  }
  b->m_old_fdata->initOldFrameMorf(0.0f, 0, CL_NUM_JNTS_e);
  b->setWorldMatrix();
  b->mpCLModelData->getJointNodePointer(CL_JNT_LINK_ROOT_e)
      ->setMtxCalc(b->m_pbCalc[daPy_lk_c::PART_UNDER_e]);
  b->mpCLModelData->getJointNodePointer(CL_JNT_BODY_CHN_e)
      ->setMtxCalc(b->m_pbCalc[daPy_lk_c::PART_UPPER_e]);
  b->mpCLModelData->getJointNodePointer(CL_JNT_WAIST_CHN_e)
      ->setMtxCalc(b->m_pbCalc[daPy_lk_c::PART_UNDER_e]);
  b->checkOriginalHatAnimation();
  b->animeUpdate();
  b->mpCLModel->calc();
  b->mpKatsuraModel->setBaseTRMtx(b->mpCLModel->getAnmMtx(CL_JNT_HEAD_JNT_e));
  b->mpKatsuraModel->calc();
  b->mpYamuModel->setBaseTRMtx(b->mpCLModel->getAnmMtx(CL_JNT_HEAD_JNT_e));
  b->mpYamuModel->calc();
  b->setItemModel();
  b->mCyl.SetC(b->current.pos);
  b->setAttentionPos();
  b->m3580 = dComIfG_Bgsp()->GetGroundCode(b->mAcch.m_gnd);
  b->m357C = b->m3580;
  return true;
}

}  // namespace ww

// his sword moves as TP cut types (sheets/cut_types.json)
#include "generated/sheet_cut_types.gen.h"

namespace zm {

namespace {

// The WW body (null: none yet, or released).
ww::daPy_lk_c* g_body = nullptr;
void* g_body_mem = nullptr;  // (its memory, in HD Link's heap)
// Making the body failed; set back by WwBodyDestroy.
bool g_body_failed = false;
// the daAlink_c the body belongs to
fpc_ProcID g_owner = fpcM_ERROR_PROCESS_ID_e;

// While he aims an item, TP's item-aim camera is centred on his eye moved per
// sheets/items.json (aim_cam_*), framing him as Wind Waker HD does (boomerang
// over the shoulder; the bow has its own camera, WwBowCamera); otherwise it
// is his eye.
cXyz WwAimCameraEye(ww::daPy_lk_c* b) {
  // (rows generated inside namespace ww)
  if (b->mCurProc == ww::daPy_lk_c::daPyProc_ROPE_SUBJECT_e ||
      b->mCurProc == ww::daPy_lk_c::daPyProc_ROPE_THROW_CATCH_e) {
    // Grappling Hook aim (TP camera mode 7, over his shoulder): pitched up,
    // that camera swings down behind him into what stands beside him (the ranch
    // weeds filled the view, hook critic r1); TP Link's own Clawshot aims from
    // his eye, above them - the pivot rises with the aim pitch (WW: negative
    // body angle x = looking up) to keep it there
    static f32 s_rise = 120.0f;
    // dev
    if (const char* v = std::getenv("ZM_DEV_ROPECAMRISE")) {
      s_rise = static_cast<f32>(std::atof(v));
    }
    // (held from the throw while the hook is out: his body pitch eases back to
    // level then)
    static f32 s_up = 0.0f;
    fopAc_ac_c* hook = b->mActorKeepEquip.getActor();
    if (hook == nullptr || fopAcM_GetParam(hook) == 0) {
      s_up = std::clamp(
          -static_cast<f32>(b->mBodyAngle.x) / static_cast<f32>(0x3000), 0.0f,
          1.0f);
    }
    // (at least 50 at level aim: TP's weeds beside him reached into the view
    // there too - hook critic r2)
    static f32 s_min = 50.0f;
    // dev
    if (const char* v = std::getenv("ZM_DEV_ROPECAMMIN")) {
      s_min = static_cast<f32>(std::atof(v));
    }
    return cXyz(b->eyePos.x, b->eyePos.y + s_min + s_up * (s_rise - s_min),
                b->eyePos.z);
  }
  if (b->mCurProc != ww::daPy_lk_c::daPyProc_BOOMERANG_SUBJECT_e &&
      b->mCurProc != ww::daPy_lk_c::daPyProc_ZM_CROD_SUBJECT_e) {
    return b->eyePos;
  }
  const auto& row = ::ww::zm::sheets::kItems_boomerang;
  f32 side = static_cast<f32>(row.aim_cam_side),
      up = static_cast<f32>(row.aim_cam_up),
      forward = static_cast<f32>(row.aim_cam_forward);
  // dev: framing sweeps
  if (const char* v = std::getenv("ZM_DEV_AIMCAM")) {
    std::sscanf(v, "%f,%f,%f", &side, &up, &forward);
  }
  const s16 yaw = b->shape_angle.y;
  const f32 s = cM_ssin(yaw), c = cM_scos(yaw);
  // local +x is his left (facing +z)
  return cXyz(b->eyePos.x + side * c + forward * s, b->eyePos.y + up,
              b->eyePos.z - side * s + forward * c);
}

// Copies `src`'s position (current and old), facing and speeds onto `dst`.
void CopyPose(fopAc_ac_c* dst, const fopAc_ac_c* src) {
  dst->current = src->current;
  dst->old = src->old;
  dst->shape_angle = src->shape_angle;
  dst->speed = src->speed;
  dst->speedF = src->speedF;
}

// TP Link's footstep dust (daAlink_c::setEffect, d_a_alink_effect.inc): on the
// frame a foot lands, TP hands that foot's position to its ground-coloured dust
// effect for one frame. WW's own code marks the same moments
// (daPyRFlg0_LEFT/RIGHT_FOOT_ON_GROUND, from each animation's foot-on frames)
// for its setFootEffect, whose particles don't exist in TP; WW Link gets TP's
// dust at those moments instead.
dPaPoT_c g_foot_fx;
bool g_foot_fx_ready = false;  // (g_foot_fx set up for this body's collision)

// Gives TP's dust to each of his feet that landed this frame.
void FootDust(daAlink_c* alink) {
  ww::daPy_lk_c* b = g_body;
  if (!g_foot_fx_ready) {
    std::memset(static_cast<void*>(&g_foot_fx), 0, sizeof(g_foot_fx));
    g_foot_fx.init(&b->mAcch, daAlinkHIO_basic_c0::m.mWaterSurfaceEffectHeight,
                   125.0f);
    g_foot_fx_ready = true;
  }
  static const ww::daPy_lk_c::daPy_RFLG0 kFlag[2] = {
      ww::daPy_lk_c::daPyRFlg0_LEFT_FOOT_ON_GROUND,
      ww::daPy_lk_c::daPyRFlg0_RIGHT_FOOT_ON_GROUND};
  static const int kFoot[2] = {ww::CL_JNT_LFOOT_JNT_e, ww::CL_JNT_RFOOT_JNT_e};
  static const int kToe[2] = {ww::CL_JNT_LTOE_JNT_e, ww::CL_JNT_RTOE_JNT_e};
  const f32 ground = b->mAcch.GetGroundH();
  cXyz pos[2];
  const cXyz* landed[2] = {nullptr, nullptr};
  for (int i = 0; i < 2; ++i) {
    if (!b->mAcch.ChkGroundHit() || !b->checkResetFlg0(kFlag[i])) {
      continue;
    }
    MtxP foot = b->mpCLModel->getAnmMtx(kFoot[i]);
    MtxP toe = b->mpCLModel->getAnmMtx(kToe[i]);
    pos[i].set(0.5f * (foot[0][3] + toe[0][3]), ground,
               0.5f * (foot[2][3] + toe[2][3]));
    landed[i] = &pos[i];
  }
  g_foot_fx.setEffectTwo(&alink->tevStr, &b->current.pos, 0, 0, nullptr,
                         landed[0], landed[1], &b->current.angle, nullptr,
                         fopAcM_GetRoomNo(alink), 0.0f, std::abs(b->speedF));
}

// A J3DFrameCtrl with a huge rate never leaves its loop-wrap (frame - length ==
// frame), which froze the game once. Catch it after WW's update, trace what
// produced it, and reset it.
void GuardAnimRates() {
  ww::daPy_lk_c* b = g_body;
  J3DFrameCtrl* ctrls[] = {&b->mFrameCtrlUnder[0], &b->mFrameCtrlUnder[1],
                           &b->mFrameCtrlUpper[0], &b->mFrameCtrlUpper[1],
                           &b->mFrameCtrlUpper[2]};
  for (int i = 0; i < static_cast<int>(std::size(ctrls)); ++i) {
    J3DFrameCtrl* c = ctrls[i];
    const f32 rate = c->getRate(), frame = c->getFrame();
    if (std::isfinite(rate) && std::abs(rate) < 100.0f &&
        std::isfinite(frame) && std::abs(frame) < 100000.0f) {
      continue;
    }
    ::zm::Dev(
        "BAD ANIM RATE ctrl {} rate {} frame {} end {} | proc {} dir {} m34C3 {} normalSpeed {} maxNormal {} stick {} speedF {}",
        i, rate, frame, c->getEnd(), static_cast<int>(b->mCurProc),
        static_cast<int>(b->mDirection), static_cast<int>(b->m34C3),
        b->mNormalSpeed, b->mMaxNormalSpeed, b->mStickDistance, b->speedF);
    c->setRate(1.0f);
    c->setFrame(0.0f);
  }
}

}  // namespace

// His bow aim on TP's camera (ww_link/camera/item_cameras.cc): Wind Waker's
// subject camera with its bow style (tww d_camera.cpp subjectCamera,
// d_cam_type.cpp mode 10 = style SX01, d_cam_style.cpp SX01: p0 20, p1 0, p5
// -2, p10 40, p25 50): centre = his attention point + (p1, p5, p0) = (0, -2,
// 20) in his aim's frame (subjectCamera: xyzRotateX(camRel, angX) then
// xyzRotateY, so the offset turns with his pitch too), eye = 40 behind the
// centre along the aim, field of view 50; eased in from TP's view over 10
// frames (subjectCamera's start: centre += (target - centre) / framesLeft).
//
// WwBowCamera ran this frame (ww_link/camera/item_cameras.cc: its near plane)
bool g_bow_camera_active = false;
cXyz g_fp_eye, g_fp_dir(0.0f, 0.0f, 1.0f);  // its eye and view direction

// Returns true while his bow (or hookshot) aim view is on, with its eye,
// centre and field of view in `*eye`, `*center`, `*fovy` (eased in from TP's
// `tp_*`); false writes none of them.
bool WwBowCamera(const cXyz& tp_eye, const cXyz& tp_center, f32 tp_fovy,
                 cXyz* eye, cXyz* center, f32* fovy) {
  static int s_frame = 0;
  g_bow_camera_active = false;
  static cXyz s_eye, s_center;
  static f32 s_fovy;
  ww::daPy_lk_c* b = g_body;
  // WW's subject camera mode 10 (style SX01) serves the bow and the hookshot
  // (tww d_camera.cpp: BOW_AIM or HOOKSHOT_AIM status, not L-locked)
  const bool hook =
      b &&
      (b->mCurProc == ww::daPy_lk_c::daPyProc_HOOKSHOT_SUBJECT_e ||
       ((b->mCurProc == ww::daPy_lk_c::daPyProc_ZM_HOOKSHOT_WALL_e ||
         b->mCurProc == ww::daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e) &&
        // aiming from his hang
        ww::dComIfGp_checkPlayerStatus0(0, ww::daPyStts0_HOOKSHOT_AIM_e)) ||
       // (aiming it while swimming: hookshot_swimming.inc)
       ww::ZmSwimhookSubject(b) ||
       // (TP's Clawshot aim on Epona: epona.inc)
       ww::ZmHorseHookSubject(b));
  // (and TP's bow aim on Epona, TP Link aiming: epona.inc - the same view on
  // foot or on her)
  const bool horse = b && ww::ZmHorseBowSubject(b);
  if (!b || (!WwLinkActive() && !horse) ||
      (b->mCurProc != ww::daPy_lk_c::daPyProc_BOW_SUBJECT_e && !hook &&
       !horse)) {
    s_frame = 0;
    return false;
  }
  if (horse && ww::ZmHorseAimView() == 0) {
    // TP's own aim camera moved from TP Link's eyes to his (TP's framing and
    // field of view; TP Link's eyes sit far above his), his arms placed for it
    daAlink_c* link = static_cast<daAlink_c*>(WwTpActor(b));
    const cXyz shift = link != nullptr ? b->eyePos - link->eyePos : cXyz::Zero;
    *eye = tp_eye + shift;
    *center = tp_center + shift;
    *fovy = tp_fovy;
    g_bow_camera_active = true;
    g_fp_eye = *eye;
    g_fp_dir = *center - *eye;
    if (g_fp_dir.abs() > 0.001f) {
      g_fp_dir.normalizeZP();
    }
    s_frame = 0;
    return true;
  }
  // his aim, as his arrow flies (WW body angle X positive = down)
  const s16 yaw = static_cast<s16>(b->shape_angle.y + b->getBodyAngleY());
  const s16 pitch = b->getBodyAngleX();
  const cXyz dir(cM_ssin(yaw) * cM_scos(pitch), -cM_ssin(pitch),
                 cM_scos(yaw) * cM_scos(pitch));
  const cXyz& att = b->attention_info.position;
  // Wind Waker HD draws his hands and bow in first person (GameCube draws
  // nothing of him there) and frames them differently: its offset on top of
  // GameCube's camera, moving eye and centre together (items.json bow
  // aim_cam_*: side = to his left, up, forward = along the aim)
  const auto& row =
      hook ? ::ww::zm::sheets::kItems_hookshot : ::ww::zm::sheets::kItems_bow;
  f32 side = static_cast<f32>(row.aim_cam_side),
      up = static_cast<f32>(row.aim_cam_up),
      forward = static_cast<f32>(row.aim_cam_forward);
  // dev: framing sweeps
  if (const char* v = std::getenv("ZM_DEV_AIMCAM")) {
    std::sscanf(v, "%f,%f,%f", &side, &up, &forward);
  }
  // the aim's frame, as GameCube's rotation of the offset gives it: left from
  // his yaw alone (facing +z, left is +x), up = forward x left (straight up at
  // pitch 0, tilting with the aim). World up and an unnormalised left made the
  // offset slide along the aim looking up or down: the camera went into his
  // arms (user, 2026-10-14).
  const cXyz left(cM_scos(yaw), 0.0f, -cM_ssin(yaw));
  const cXyz upv(dir.y * left.z - dir.z * left.y,
                 dir.z * left.x - dir.x * left.z,
                 dir.x * left.y - dir.y * left.x);
  // Pivot: the joint his aim turns his upper body about (tww
  // d_a_player_main.cpp joint callback: CL_JNT_BODY_CHN gets mBodyAngle), so
  // his hands and bow keep their place in view at any pitch as in HD.
  // GameCube's camera turns about his attention point instead, a fixed point
  // above his feet (92.5 above his cylinder centre), which is fine with nothing
  // of him drawn. The offset from the pivot to that point is taken level (yaw
  // only) and then turned with the aim, so at pitch 0 this is GameCube's
  // framing exactly.
  MtxP chn = b->mpCLModel->getAnmMtx(ww::CL_JNT_BODY_CHN_e);
  const cXyz pivot(chn[0][3], chn[1][3], chn[2][3]);
  const cXyz fwd0(cM_ssin(yaw), 0.0f, cM_scos(yaw));
  const cXyz d = att - pivot;
  // Hanging from his hookshot his attention point stays 92.5 over his position,
  // which the hang poses put at his hands (above his head on a ceiling): the
  // view went far above his arm and hookshot (user: no second clawshot in view
  // aiming from the hang). There his pivot is taken at its standing height
  // under the attention point (measured on the ground, ZM_DEV_HANGDU to tune).
  static f32 s_hang_du = 51.4f;
  static const bool kReadDu = [] {
    if (const char* v = std::getenv("ZM_DEV_HANGDU")) {
      s_hang_du = static_cast<f32>(std::atof(v));
    }
    return true;
  }();
  (void)kReadDu;
  const bool hang = b->mCurProc != ww::daPy_lk_c::daPyProc_HOOKSHOT_SUBJECT_e &&
                    hook && !ww::ZmHorseHookSubject(b);

  f32 dl = d.x * left.x + d.z * left.z, du = hang ? s_hang_du : d.y,
      df = d.x * fwd0.x + d.z * fwd0.z;
  // seated on Epona: his standing drawn-bow pose's offsets (measured on foot),
  // the same framing
  if (horse) {
    dl = 2.0f;
    du = 55.0f;
    df = 4.0f;
  }
  // HD's offset on SX01's (p5 -2, p0 20)
  const f32 sx = dl + side, u = du + up - 2.0f, f = df + forward + 20.0f;
  const cXyz center_t(pivot.x + left.x * sx + upv.x * u + dir.x * f,
                      pivot.y + left.y * sx + upv.y * u + dir.y * f,
                      pivot.z + left.z * sx + upv.z * u + dir.z * f);
  const cXyz eye_t(center_t.x - dir.x * 40.0f, center_t.y - dir.y * 40.0f,
                   center_t.z - dir.z * 40.0f);
  if (s_frame == 0) {
    ::zm::Dev(
        "bow camera: attention ({:.0f},{:.0f},{:.0f}) eye ({:.0f},{:.0f},{:.0f}) feet ({:.0f},{:.0f},{:.0f}) tp eye ({:.0f},{:.0f},{:.0f}) fovy {:.0f} pivot under attention {:.1f}{}",
        att.x, att.y, att.z, b->eyePos.x, b->eyePos.y, b->eyePos.z,
        b->current.pos.x, b->current.pos.y, b->current.pos.z, tp_eye.x,
        tp_eye.y, tp_eye.z, tp_fovy, d.y, hang ? " (hang)" : "");  // dev
    s_eye = tp_eye;
    s_center = tp_center;
    s_fovy = tp_fovy;
    // (on Epona TP cuts to its aim view at once: no ease in from behind his
    // head)
    if (horse) {
      s_eye = eye_t;
      s_center = center_t;
      s_fovy = 50.0f;
      s_frame = 10;
    }
  }
  if (s_frame < 10) {
    const f32 t = 1.0f / static_cast<f32>(10 - s_frame);
    s_eye += (eye_t - s_eye) * t;
    s_center += (center_t - s_center) * t;
    s_fovy += (50.0f - s_fovy) * t;
    ++s_frame;
  } else {
    s_eye = eye_t;
    s_center = center_t;
    s_fovy = 50.0f;
  }
  // dev: where his bow and hand are against the camera
  if (s_frame == 10 && b->mpEquipItemModel) {
    MtxP bm = b->mpEquipItemModel->getBaseTRMtx();
    MtxP lh = b->getLeftHandMatrix();
    ::zm::Dev(
        "bow camera: eye ({:.0f},{:.0f},{:.0f}) bow ({:.0f},{:.0f},{:.0f}) left hand ({:.0f},{:.0f},{:.0f}) dir ({:.2f},{:.2f},{:.2f})",
        s_eye.x, s_eye.y, s_eye.z, bm[0][3], bm[1][3], bm[2][3], lh[0][3],
        lh[1][3], lh[2][3], dir.x, dir.y, dir.z);
    ++s_frame;
  }
  *eye = s_eye;
  *center = s_center;
  *fovy = s_fovy;
  g_bow_camera_active = true;
  // for his first-person arm pose (FpArm*), next frame's calc
  g_fp_eye = s_eye;
  g_fp_dir = s_center - s_eye;
  if (g_fp_dir.abs() > 0.001f) {
    g_fp_dir.normalizeZP();
  }
  return true;
}

bool WwBowCameraActive() { return g_bow_camera_active; }
// heros_shade_demos.inc
bool WwShadeGiftCamera(cXyz* eye, cXyz* center, f32* fovy) {
  return ww::ZmShadeGiftCamera(eye, center, fovy);
}

// First-person bow, drawn: his arms placed for the camera as Wind Waker HD
// shows them (user: break the model, stretch the arms). Each arm goes from the
// shoulder to an elbow held low at the edge of the view (string arm: bottom
// left; bow arm: bottom right), then a stretched forearm to the hand, which
// keeps WW's place and turn (the arrow and the bow ride them). WW's pose has
// the string elbow up behind his head, so that forearm never showed, and the
// bow arm's shoulder showed as a flap. Done in the joint callbacks of cl's arm
// joints (J3DJoint::recursiveCalc calls them right after a joint's world
// matrix, before its children): a joint is turned to point its bone at the
// target and stretched along it. Blends in over 5 frames of the draw.
// ZM_DEV_FPELBOW / ZM_DEV_FPELBOWR = "forward,left,down" from his first-person
// eye (dev sweeps).
namespace {
struct FpArm {
  int upper, fore, hand;  // cl joints: upper arm, forearm, hand
  cXyz elbow;             // elbow target (forward, left, down) from the eye
  // the upper arm's and forearm's matrices before and after the change
  Mtx orig_upper, mod_upper, orig_fore, mod_fore;
  J3DJointCallBack prev[3];  // (the joints' callbacks before ours, still run)
};
// [0] the string arm (left), [1] the bow arm (right).
FpArm g_fp_arms[2] = {
    {ww::CL_JNT_LARMA_JNT_e,
     ww::CL_JNT_LARMB_JNT_e,
     ww::CL_JNT_CL_LHANDA_e,
     cXyz(20.0f, 30.0f, 26.0f),
     {},
     {},
     {},
     {},
     {}},
    {ww::CL_JNT_RARMA_JNT_e,
     ww::CL_JNT_RARMB_JNT_e,
     ww::CL_JNT_CL_RHANDA_e,
     cXyz(22.0f, -18.0f, 18.0f),
     {},
     {},
     {},
     {},
     {}},
};
// 0 .. 1: how far the arms are placed (blends in by 0.2 a calc).
f32 g_fp_blend = 0.0f;
bool g_fp_on = false;  // (g_fp_blend > 0)
// first person, bow not drawn: his string arm is not shown (HD)
bool g_fp_hide_string = false;
bool g_fp_hook = false;  // hookshot aim: his hookshot arm placed instead
// its elbow from his hand: back along the aim, left, down (HD: the arm runs in
// from the bottom left)
cXyz g_fp_hook_elbow(22.0f, 14.0f, 10.0f);
cXyz g_fp_hook_hand;  // his hookshot hand last frame (WW's place)
// how far from WW's elbow toward the in-line one: none - WW's own pose under
// the HD-framed camera (aim_cam) already comes in from the bottom left like
// HD's (user: bent/straightened arms looked wrong). Dev: ZM_DEV_FPHOOKBEND
f32 g_fp_hook_bend = 0.0f;
// degrees the bow hand turns about the view axis: HD's bow leans further left
// (overlay sweep)
f32 g_fp_bow_roll = -12.0f;

// Reads the ZM_DEV_FPELBOW / FPELBOWR / FPBOWROLL / FPELBOWH / FPHOOKBEND dev
// overrides, on the first call only.
void FpLoadDev() {
  static bool s_done = false;
  if (s_done) {
    return;
  }
  s_done = true;
  const char* vars[2] = {"ZM_DEV_FPELBOW", "ZM_DEV_FPELBOWR"};
  for (int i = 0; i < 2; ++i) {
    if (const char* v = std::getenv(vars[i])) {
      std::sscanf(v, "%f,%f,%f", &g_fp_arms[i].elbow.x, &g_fp_arms[i].elbow.y,
                  &g_fp_arms[i].elbow.z);
    }
  }
  if (const char* v = std::getenv("ZM_DEV_FPBOWROLL")) {
    g_fp_bow_roll = static_cast<f32>(std::atof(v));
  }
  if (const char* v = std::getenv("ZM_DEV_FPELBOWH")) {
    std::sscanf(v, "%f,%f,%f", &g_fp_hook_elbow.x, &g_fp_hook_elbow.y,
                &g_fp_hook_elbow.z);
  }
  if (const char* v = std::getenv("ZM_DEV_FPHOOKBEND")) {
    g_fp_hook_bend = static_cast<f32>(std::atof(v));
  }
}

// (forward, left, down) from his first-person eye
cXyz FpCamPoint(const cXyz& off) {
  const cXyz& d = g_fp_dir;
  cXyz left(d.z, 0.0f, -d.x);
  if (left.abs() < 0.001f) {
    left.set(1.0f, 0.0f, 0.0f);
  }
  left.normalizeZP();
  const cXyz up(d.y * left.z - d.z * left.y, d.z * left.x - d.x * left.z,
                d.x * left.y - d.y * left.x);
  return g_fp_eye + d * off.x + left * off.y - up * off.z;
}

cXyz MtxPos(const Mtx m) { return cXyz(m[0][3], m[1][3], m[2][3]); }
// Returns `v` turned by `m`'s rotation (no translation).
cXyz MtxDir(const Mtx m, const Vec& v) {
  return cXyz(m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z,
              m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z,
              m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z);
}

// out = the joint `orig` turned so its bone (child offset t) points at `to`,
// stretched to reach it
void FpBoneTo(const Mtx orig, const Vec& t, const cXyz& to, Mtx out) {
  MTXCopy(orig, out);
  const cXyz pos = MtxPos(orig);
  cXyz a = MtxDir(orig, t);
  const f32 la = a.abs();
  cXyz b = to - pos;
  const f32 lb = b.abs();
  if (la < 0.001f || lb < 0.001f) {
    return;
  }
  a = a * (1.0f / la);
  b = b * (1.0f / lb);
  // rotation taking a to b (Rodrigues, from the cross product)
  const cXyz v(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z,
               a.x * b.y - a.y * b.x);
  const f32 c = a.x * b.x + a.y * b.y + a.z * b.z;
  if (c < -0.999f) {
    return;
  }
  const f32 k = 1.0f / (1.0f + c);
  Mtx r = {{1.0f - k * (v.y * v.y + v.z * v.z), -v.z + k * v.x * v.y,
            v.y + k * v.x * v.z, 0.0f},
           {v.z + k * v.x * v.y, 1.0f - k * (v.x * v.x + v.z * v.z),
            -v.x + k * v.y * v.z, 0.0f},
           {-v.y + k * v.x * v.z, v.x + k * v.y * v.z,
            1.0f - k * (v.x * v.x + v.y * v.y), 0.0f}};
  // stretch along the new bone: I + (s - 1) b b^T
  const f32 s = lb / la - 1.0f;
  Mtx st = {{1.0f + s * b.x * b.x, s * b.x * b.y, s * b.x * b.z, 0.0f},
            {s * b.y * b.x, 1.0f + s * b.y * b.y, s * b.y * b.z, 0.0f},
            {s * b.z * b.x, s * b.z * b.y, 1.0f + s * b.z * b.z, 0.0f}};
  Mtx rot;
  MTXCopy(orig, rot);
  rot[0][3] = rot[1][3] = rot[2][3] = 0.0f;
  MTXConcat(r, rot, out);
  MTXConcat(st, out, out);
  out[0][3] = pos.x;
  out[1][3] = pos.y;
  out[2][3] = pos.z;
}

// Makes `m` the world matrix of joint `jnt`, the one being calculated: for its
// children (J3DSys::mCurrentMtx) and in the model.
void FpSet(int jnt, const Mtx m) {
  MTXCopy(m, J3DSys::mCurrentMtx);
  j3dSys.getModel()->setAnmMtx(jnt, const_cast<MtxP>(m));
}

// the joint's own world matrix under the original parent: orig parent *
// (modified parent^-1 * current)
void FpUnmodified(const Mtx orig_parent, const Mtx mod_parent, Mtx out) {
  Mtx inv, local;
  MTXInverse(mod_parent, inv);
  MTXConcat(inv, J3DSys::mCurrentMtx, local);
  MTXConcat(orig_parent, local, out);
}

// Returns joint `jnt`'s rest offset from its parent in the model being
// calculated.
const Vec& FpOffset(int jnt) {
  return j3dSys.getModel()
      ->getModelData()
      ->getJointNodePointer(jnt)
      ->getTransformInfo()
      .mTranslate;
}

void FpUpper(FpArm& a) {  // shoulder -> elbow
  MTXCopy(J3DSys::mCurrentMtx, a.orig_upper);
  const Vec& t = FpOffset(a.fore);
  const cXyz natural = MtxPos(a.orig_upper) + MtxDir(a.orig_upper, t);
  cXyz target;
  if (g_fp_hook) {
    // straight wrist (user): forearm along the hookshot, i.e. back along the
    // aim from his hand, a little below it (HD's arm runs from the bottom
    // straight into the hookshot)
    const cXyz down = g_fp_eye - FpCamPoint(cXyz(0.0f, 0.0f, -1.0f));
    const cXyz left = FpCamPoint(cXyz(0.0f, 1.0f, 0.0f)) - g_fp_eye;
    // the right arm: its elbow to the right
    const f32 side = ww::g_zm_hook_right ? -1.0f : 1.0f;
    const cXyz aligned = g_fp_hook_hand - g_fp_dir * g_fp_hook_elbow.x +
                         left * (g_fp_hook_elbow.y * side) +
                         down * g_fp_hook_elbow.z;
    // only part of the way from WW's own elbow: a natural bend, not a straight
    // pole (user)
    target = natural + (aligned - natural) * g_fp_hook_bend;
  } else {
    target = FpCamPoint(a.elbow);
  }
  FpBoneTo(a.orig_upper, t, natural + (target - natural) * g_fp_blend,
           a.mod_upper);
  FpSet(a.upper, a.mod_upper);
}

void FpFore(FpArm& a) {  // elbow -> hand (where WW put it)
  FpUnmodified(a.orig_upper, a.mod_upper, a.orig_fore);
  const Vec& t = FpOffset(a.hand);
  const cXyz hand = MtxPos(a.orig_fore) + MtxDir(a.orig_fore, t);
  if (g_fp_hook) {
    g_fp_hook_hand = hand;
  }
  // WW's forearm turn, from the moved elbow (where the stretched upper arm
  // ends)
  Mtx start;
  MTXCopy(a.orig_fore, start);
  start[0][3] = J3DSys::mCurrentMtx[0][3];
  start[1][3] = J3DSys::mCurrentMtx[1][3];
  start[2][3] = J3DSys::mCurrentMtx[2][3];
  FpBoneTo(start, t, hand, a.mod_fore);
  FpSet(a.fore, a.mod_fore);
}

void FpHand(FpArm& a, bool bow_hand) {  // the hand as WW posed it
  Mtx orig;
  FpUnmodified(a.orig_fore, a.mod_fore, orig);
  // turned about the view axis through the hand
  if (bow_hand && g_fp_bow_roll != 0.0f) {
    Mtx r, m;
    MTXRotAxisRad(r, &g_fp_dir, g_fp_bow_roll * g_fp_blend * 0.0174533f);
    const cXyz p = MtxPos(orig);
    MTXCopy(orig, m);
    m[0][3] = m[1][3] = m[2][3] = 0.0f;
    MTXConcat(r, m, orig);
    orig[0][3] = p.x;
    orig[1][3] = p.y;
    orig[2][3] = p.z;
  }
  FpSet(a.hand, orig);
}

// The joint callback of g_fp_arms[arm]'s joint `part` (0 upper arm, 1 forearm,
// 2 hand): runs the callback it replaced, then, at timing 0, places the joint.
// The first one each calc also decides the mode and the blend.
template <int arm, int part>
int FpCb(J3DJoint* node, int timing) {
  FpArm& a = g_fp_arms[arm];
  if (a.prev[part]) {
    a.prev[part](node, timing);
  }
  if (timing != 0) {
    return 1;
  }
  // first of his arm joints each calc: switch on/off, blend
  if (arm == 0 && part == 0) {
    ww::daPy_lk_c* b = g_body;
    const bool fp = b && g_bow_camera_active && b->checkPlayerNoDraw() &&
                    b->checkBowItem(b->mEquipItem);
    // hookshot aim: his hookshot arm (left: setDrawHandModel holds it in
    // LHANDC) comes up from the bottom of the view as in HD (user), WW's pose
    // brings it in from the left edge
    g_fp_hook = b && g_bow_camera_active && b->checkPlayerNoDraw() &&
                b->mEquipItem == ww::dItemNo_HOOKSHOT_e;
    // drawn = drawing (reload) or holding (wait); undrawn aiming is the shoot
    // animation held at its end (tww d_a_player_bow.inc setBowReadyAnime), so
    // the shoot animation counts as undrawn
    const bool want = (fp && b->checkBowReadyAnime()) || g_fp_hook;
    g_fp_blend = want ? std::min(g_fp_blend + 0.2f, 1.0f) : 0.0f;
    g_fp_on = g_fp_blend > 0.0f;
    // Undrawn (aim taken, after a shot, nocking the next arrow) HD shows no
    // string arm; WW swings it past the camera (a big hand at the top left,
    // user)
    g_fp_hide_string = fp && !want;
    static int s_last = -1;  // dev: arm mode changes
    const int mode = g_fp_hide_string ? 2 : (g_fp_on ? 1 : 0);
    if (mode != s_last) {
      ::zm::Dev("fp arms: mode {} (0 off, 1 placed, 2 string arm hidden)",
                mode);
    }
    s_last = mode;
  }
  // the whole string arm folded into the shoulder
  if (arm == 0 && part == 0 && g_fp_hide_string) {
    Mtx m;
    MTXCopy(J3DSys::mCurrentMtx, m);
    for (int r = 0; r < 3; ++r) {
      for (int c = 0; c < 3; ++c) {
        m[r][c] *= 0.001f;
      }
    }
    FpSet(a.upper, m);
    return 1;
  }
  if (!g_fp_on) {
    return 1;
  }
  // hookshot: only his hookshot arm (the Double Clawshot's firing one)
  if (g_fp_hook && arm != (ww::g_zm_hook_right ? 1 : 0)) {
    return 1;
  }
  if (part == 0) {
    FpUpper(a);
  } else if (part == 1) {
    FpFore(a);
  } else {
    FpHand(a, arm == 1 && !g_fp_hook);
  }
  return 1;
}
}  // namespace

// Puts FpCb on cl's arm joints of a new body `b` (a joint's own callback is
// kept and run first) and starts the blend from 0.
void FpArmInstall(ww::daPy_lk_c* b) {
  FpLoadDev();
  // (the horse arm callbacks of the last body: epona_story.inc)
  ww::ZmHstoryArmRemove(b);
  static const J3DJointCallBack kCb[2][3] = {
      {FpCb<0, 0>, FpCb<0, 1>, FpCb<0, 2>},
      {FpCb<1, 0>, FpCb<1, 1>, FpCb<1, 2>}};
  for (int arm = 0; arm < 2; ++arm) {
    FpArm& a = g_fp_arms[arm];
    const int jnt[3] = {a.upper, a.fore, a.hand};
    for (int i = 0; i < 3; ++i) {
      J3DJoint* j = b->mpCLModelData->getJointNodePointer(jnt[i]);
      if (j->getCallBack() != kCb[arm][i]) {
        a.prev[i] = j->getCallBack();
      }
      j->setCallBack(kCb[arm][i]);
    }
  }
  g_fp_blend = 0.0f;
}

void WwHookshotToTp(daAlink_c* alink, ww::daPy_lk_c* b);  // below
void WwSwitchHangCheck(ww::daPy_lk_c* b);                 // below
// Returns the WW body, or null.
ww::daPy_lk_c* WwBody() { return g_body; }

void WwBodyDestroy();  // below

// TP's sword type: with the Master / Light Sword TP Link's sword hits carry
// AT_TYPE_MASTER_SWORD too (daAlink_c:: getSwordAtType, d_a_alink_cut.inc:71).
// Zant takes no other sword hit as one (d_a_b_zant.cpp:366: he warps away);
// Beast Ganon asks for it too (d_a_b_mgn.cpp:1126). After his execute (his cuts
// set the type), before TP's collision reads it. TP's spin sphere takes it
// itself (ZmSpinSphere)
void WwSwordAtType(ww::daPy_lk_c* b) {
  const u32 type = ::daPy_py_c::checkMasterSwordEquip()
                       ? (::AT_TYPE_NORMAL_SWORD | ::AT_TYPE_MASTER_SWORD)
                       : ::AT_TYPE_NORMAL_SWORD;
  dCcD_GObjInf* objs[] = {&b->mAtCps[0], &b->mAtCps[1], &b->mAtCps[2],
                          &b->mAtCyl};
  for (dCcD_GObjInf* o : objs) {
    if (o->ChkAtType(::AT_TYPE_NORMAL_SWORD)) {
      o->SetAtType(type);
    }
  }
  static u32 s_type = 0;  // (trace: each change)
  if (type != s_type) {
    s_type = type;
    ::zm::Dev("sword hit type {:#x} (TP equip {:#x})", type,
              static_cast<int>(::dComIfGs_getSelectEquipSword()));
  }
}

// Wind Waker's hit marks for his attacks (tww dCcS::ProcAtTgHitmark). His
// colliders carry WW hit-mark values (WW particle IDs: 0xD normal, 0xF big);
// TP's collision system reads them as TP hit-mark types, so TP's own mark is
// switched off for them and WW's particles play here, once per new hit.
void WwHitMarks(ww::daPy_lk_c* b) {
  dCcD_GObjInf* objs[] = {&b->mAtCps[0], &b->mAtCps[1], &b->mAtCps[2],
                          &b->mAtCyl};
  static bool s_was_hit[4] = {};
  bool spawned = false;
  for (int i = 0; i < 4; ++i) {
    dCcD_GObjInf* o = objs[i];
    o->OnAtNoHitMark();
    const bool hit = o->ChkAtHit() && o->GetAtHitAc() != nullptr;
    if (hit && !s_was_hit[i] && !spawned) {
      spawned = true;
      // his combo is faster than TP Link's (sheets/enemy_hit_windows.json)
      WwEnemyHitByWw(o->GetAtHitAc());
      // the battle theme's answer to the hit (tww cc_at_check's hit sound ID)
      {
        int hit_id = 0;
        const int cut = static_cast<int>(b->mCutType);
        if (b->getCutCount() == 3) {
          hit_id = 1;
        } else if (b->getCutCount() == 4) {
          hit_id = 4;
        } else if (cut == ww::daPy_py_c::CUT_TYPE_JUMPCUT_SWORD) {
          hit_id = 2;
        } else if (cut == ww::daPy_py_c::CUT_TYPE_BT_JUMPCUT ||
                   cut == ww::daPy_py_c::CUT_TYPE_BT_ROLLCUT ||
                   cut == ww::daPy_py_c::CUT_TYPE_BT_VERTICALJUMPCUT) {
          hit_id = 3;
        }
        WwBattleMusicHit(hit_id);
      }
      cXyz* pos = o->GetAtHitPosP();
      cXyz vec(*o->GetAtVecP());
      if (cM3d_IsZero(VECMag(&vec))) {
        vec = o->GetAtHitAc()->current.pos - b->current.pos;
        if (cM3d_IsZero(VECMag(&vec))) {
          vec.set(0.0f, -1.0f, 0.0f);
        }
      }
      VECNormalize(&vec, &vec);
      csXyz angle;
      cM3d_CalcVecZAngle(vec, &angle);
      // (ending_blow.inc)
      const int mark = ww::ZmHitMark(o, o->GetAtHitMark(), &angle);
      ::zm::Dev(
          "WW hit mark {:#x} at ({:.0f},{:.0f},{:.0f}) atp {} proc {} cut {} normal sword {}",
          mark, pos->x, pos->y, pos->z, static_cast<int>(o->GetAtAtp()),
          static_cast<int>(b->mCurProc), static_cast<int>(b->mCutType),
          static_cast<int>(b->checkNormalSwordEquip()));
    }
    s_was_hit[i] = hit;
  }
  // His shield: WW's dCcS::ProcAtTgHitmark spawns his body collider's TG hit
  // mark (WW particle ID_AK_JN_NG) with a sword flash on a guarded hit; TP's
  // has no such mark, so it gets none.
  b->mCyl.SetTgHitMark(static_cast<CcG_Tg_HitMark>(0));
  static bool s_was_shield_hit = false;
  const bool shield_hit = b->mCyl.ChkTgHit() && b->mCyl.ChkTgShieldHit();
  if (shield_hit && !s_was_shield_hit) {
    cXyz* pos = b->mCyl.GetTgHitPosP();
    const ::fopAc_ac_c* at = b->mCyl.GetTgHitAc();
    cXyz vec = at ? b->current.pos - at->current.pos : cXyz(0.0f, -1.0f, 0.0f);
    if (cM3d_IsZero(VECMag(&vec))) {
      vec.set(0.0f, -1.0f, 0.0f);
    }
    VECNormalize(&vec, &vec);
    csXyz angle;
    cM3d_CalcVecZAngle(vec, &angle);
    ww::dComIfGp_particle_set(ww::dPa_name::ID_AK_JN_NG, pos, &angle);
    ::dKy_SordFlush_set(*pos, 0);
    ::zm::Dev(
        "WW guard mark at ({:.0f},{:.0f},{:.0f}) hit sound TP {} -> WW {}",
        pos->x, pos->y, pos->z, static_cast<int>(b->mCyl.GetTgHitObjSe()),
        static_cast<int>(::zm::WwHitSeFromTp(b->mCyl.GetTgHitObjSe())));
  }
  s_was_shield_hit = shield_hit;
}

// Lab only (scripts set ZM_DEV_*): the lab boots into a stage on an empty save.
// Runs once per daAlink, whether WW Link's or TP's own code runs him
// (ZM_DEV_TPLINK=1 compares with TP Link).
//
// lab enemy (ZM_DEV_BOKOBLIN), traced
fpc_ProcID g_lab_enemy = fpcM_ERROR_PROCESS_ID_e;
// the gale gallery's Keese (ZM_DEV_GALE), traced
fpc_ProcID g_gale_keese = fpcM_ERROR_PROCESS_ID_e;
// more of them (ZM_DEV_BOKOBLIN_N), not traced
fpc_ProcID g_lab_extra[4] = {fpcM_ERROR_PROCESS_ID_e, fpcM_ERROR_PROCESS_ID_e,
                             fpcM_ERROR_PROCESS_ID_e, fpcM_ERROR_PROCESS_ID_e};

void WwLabEnemy(const fopAc_ac_c* link, fpc_ProcID owner);  // below

// The lab's setup and traces ("Lab only" above); tp_player_hooks.cc calls it on
// the frames Link is controllable, before his execute.
void WwLabSetup(daAlink_c* alink) {
  // lab: TP's trade item on X, TP's shop drink (item_handoff.inc)
  ww::ZmHandoffLab(alink);
  // lab: TP's scripted cutscenes on order (scripted_cutscenes.inc)
  ww::ZmCsLab(alink);
  ww::ZmCsbossLab(alink);  // lab: ZM_DEV_BOSSCLEAR (boss_demos.inc)
  // lab: TP's Midna call on order (head_turn.inc)
  ww::ZmHeadturnLab(alink, g_body);
  static fpc_ProcID s_done = fpcM_ERROR_PROCESS_ID_e;
  // ZM_DEV_TPLINK=1 (TP's own code runs Link, for reference): the lab enemies
  // spawn in front of TP Link
  static const bool kDevTpLinkOn = [] {
    const char* v = std::getenv("ZM_DEV_TPLINK");
    return v && *v == '1';
  }();
  if (kDevTpLinkOn) {
    WwLabEnemy(alink, fopAcM_GetID(alink));
  }
  if (g_lab_enemy != fpcM_ERROR_PROCESS_ID_e) {
    // dev: the lab enemy's health and position (damage, knockback), on every
    // change
    static s16 s_health = -1;
    static cXyz s_pos;
    static bool s_gone = false;
    if (::fopAc_ac_c* e = ::fopAcM_SearchByID(g_lab_enemy)) {
      // ZM_DEV_BOKOBLIN=2: a practice Bokoblin that never dies (health topped
      // up every frame); =3: the same, and it never looks for Link or attacks
      // (item tests); =4: passive, normal health (it can die)
      static const char kMode = [] {
        const char* d = std::getenv("ZM_DEV_BOKOBLIN");
        return d ? *d : '0';
      }();
      if ((kMode == '2' || kMode == '3') && e->health > 0 &&
          e->health < 20000) {
        e->health = 30000;
      }
      if (kMode == '3' || kMode == '4') {
        WwDevEnemyPassive(g_lab_enemy);
      }
      const cXyz d = e->current.pos - s_pos;
      if (e->health != s_health || d.abs() > 15.0f) {
        ::zm::Dev(
            "lab enemy: health {} at ({:.0f},{:.0f},{:.0f}) moved {:.0f} speedF {:.1f} | link {} health {}",
            static_cast<int>(e->health), e->current.pos.x, e->current.pos.y,
            e->current.pos.z, d.abs(), e->speedF,
            (g_body && !std::getenv("ZM_DEV_TPLINK")) ? "WW" : "TP",
            static_cast<int>(::dComIfGs_getLife()));
        s_health = e->health;
        s_pos = e->current.pos;
      }
    } else if (!s_gone) {
      s_gone = true;
      ::zm::Dev("lab enemy: gone (defeated or deleted)");
    }
    static const char kModeX = [] {
      const char* d = std::getenv("ZM_DEV_BOKOBLIN");
      return d ? *d : '0';
    }();
    for (fpc_ProcID id : g_lab_extra) {
      ::fopAc_ac_c* e =
          id != fpcM_ERROR_PROCESS_ID_e ? ::fopAcM_SearchByID(id) : nullptr;
      if (!e) {
        continue;
      }
      if ((kModeX == '2' || kModeX == '3') && e->health > 0 &&
          e->health < 20000) {
        e->health = 30000;
      }
      if (kModeX == '3' || kModeX == '4') {
        WwDevEnemyPassive(id);
      }
    }
  }
  // ZM_DEV_HELMASAUR (any value): the scene's Helmasaurs stay put and never
  // charge (passive, user: no hits during tests); the helmet nearest to him is
  // traced (hookshot pull, catch, throw)
  static const bool kDevHelmasaurOn =
      std::getenv("ZM_DEV_HELMASAUR") != nullptr;
  if (kDevHelmasaurOn) {
    WwDevHelmasaursPassive();
    static int s_helm_scan = 0;
    static fpc_ProcID s_helm = fpcM_ERROR_PROCESS_ID_e;
    if (++s_helm_scan % 30 == 0) {
      s_helm = WwDevNearestHelmet(alink);
    }
    if (s_helm != fpcM_ERROR_PROCESS_ID_e) {
      WwDevHelmet(s_helm, alink);
    }
  }
  {  // dev: the lab propeller's switch (gale puzzles)
    static int s_sw = -1;
    const int on = ::dComIfGs_isSwitch(0x7E, fopAcM_GetRoomNo(alink)) ? 1 : 0;
    if (s_sw >= 0 && on != s_sw) {
      ::zm::Dev("lab: switch 0x7E {}", on ? "on" : "off");
    }
    s_sw = on;
  }
  {  // dev: rupee count changes (boomerang fetching)
    static int s_rupee = -1;
    const int r = ::dComIfGs_getRupee();
    if (s_rupee >= 0 && r != s_rupee) {
      ::zm::Dev("lab: rupees {} -> {}", s_rupee, r);
    }
    s_rupee = r;
  }
  {  // dev: life changes (damage checks)
    static int s_life = -1;
    const int l = ::dComIfGs_getLife();
    if (s_life >= 0 && l != s_life) {
      ::zm::Dev("lab: life {} -> {}", s_life, l);
    }
    s_life = l;
  }
  WwLabSwhit0(alink);       // ZM_DEV_SWHIT (switch_hit.inc)
  ww::WwLabSwchain(alink);  // ZM_DEV_SWCHAIN (switch_chain.inc)
  // ZM_DEV_SWLIGHT / ZM_DEV_SWICE (switch_light.inc)
  ww::WwLabSwlight(alink, g_body);
  ww::WwLabMonkey(alink);      // ZM_DEV_MONKEYCHAIN (switch_monkey_chain.inc)
  ww::WwLabSwturn(alink);      // ZM_DEV_NOFOE (switch_turn.inc)
  ww::WwLabFreezefire(alink);  // ZM_DEV_FIREJET (freeze_and_burn.inc)
  ww::WwLabPushblock(alink);   // ZM_DEV_PUSHBLOCK (switch_push_blocks.inc)
  ww::WwLabCannon(alink);      // ZM_DEV_CANNON (cannons.inc)
  ww::ZmHookActorLab(alink);   // ZM_DEV_PEAHAT (hookshot_on_actors.inc)
  ww::ZmHookActorAimLab(g_body);  // ZM_DEV_AIMACT (hookshot_on_actors.inc)
  ww::WwLabBoss(alink);           // ZM_DEV_BOSSFILE (boss_lab.inc)
  ww::WwLabWhistle(alink);        // ZM_DEV_WHISTLE (call_grass.inc)
  // ZM_DEV_PARRYFOE / PARRYTRACE / PARRYLABELS (parry.inc)
  ww::ZmParryLab(alink, g_body);
  // dev: green, blue, red, casual every 4 s
  if (static const bool kClothesCycle =
          std::getenv("ZM_DEV_CLOTHESCYCLE") != nullptr;
      kClothesCycle) {
    static int s_f = 0;
    static const u8 kCycle[] = {static_cast<u8>(::dItemNo_WEAR_KOKIRI_e),
                                static_cast<u8>(::dItemNo_WEAR_ZORA_e),
                                static_cast<u8>(::dItemNo_ARMOR_e),
                                static_cast<u8>(::dItemNo_WEAR_CASUAL_e)};
    if (++s_f % 120 == 0) {
      ::dComIfGs_setSelectEquipClothes(kCycle[(s_f / 120) % 4]);
      ::zm::Dev("lab: clothes {:#x}", kCycle[(s_f / 120) % 4]);
    }
  }
  ww::ZmArmourTunic(g_body);  // his tunic for TP's armours (clothes.inc)
  // upright once out of the Zora swim (zora_armor_swim.inc)
  ww::ZmZoraTiltGuard(g_body);
  // TP's Magic Armor rupee drain (magic_armor.inc)
  ww::ZmMagicArmorFrame(g_body);
  // ZM_DEV_NODEATH=1: Link's health stays full (practice against lab enemies
  // without dying)
  static const bool kDevNoDeathOn = [] {
    const char* d = std::getenv("ZM_DEV_NODEATH");
    return d && *d == '1';
  }();
  if (kDevNoDeathOn && ::dComIfGs_getLife() < 12) {
    ::dComIfGs_setLife(12);
  }
  if (s_done == fopAcM_GetID(alink)) {
    return;
  }
  s_done = fopAcM_GetID(alink);
  // ZM_DEV_LIFE=N: start with N quarter hearts (1: the next hit kills, for
  // death and handoff checks)
  if (const char* dev = std::getenv("ZM_DEV_LIFE"); dev && std::atoi(dev) > 0) {
    ::dComIfGs_setLife(static_cast<u16>(std::atoi(dev)));
    ::zm::Dev("lab: life set to {}", std::atoi(dev));
  }
  // A sword and shield (sheets/equipment.json maps them for WW Link). 1 = Ordon
  // Sword and Shield (WW Hero's Sword/Shield), 2 = Light Sword and Hylian
  // Shield (WW full-power Master Sword / Mirror Shield, as in the player's HD
  // save).
  if (const char* dev = std::getenv("ZM_DEV_EQUIP"); dev && *dev == '1') {
    ::dComIfGs_setSelectEquipSword(::dItemNo_SWORD_e);
    ::dComIfGs_setSelectEquipShield(::dItemNo_SHIELD_e);
    ::zm::Dev("lab: equipped TP sword and shield");
  } else if (dev && *dev == '2') {
    ::dComIfGs_setSelectEquipSword(::dItemNo_LIGHT_SWORD_e);
    ::dComIfGs_setSelectEquipShield(::dItemNo_HYLIA_SHIELD_e);
    ::zm::Dev("lab: equipped TP Light Sword and Hylian Shield");
  }
  // TP's clothes as its collection menu changes them (d_menu_collect
  // changeClothe): the save and TP Link's model (setClothesChange;
  // tp_player_hooks.cc runs his loadModelDVD) - WW Link follows the save
  auto wear = [&](u8 item) {
    ::dMeter2Info_setCloth(item, false);
    alink->setClothesChange(0);
  };
  // ZM_DEV_CLOTHES=zora|magic|kokiri|casual: TP's clothes (clothes.inc);
  // anything else is ignored ("sumo" put him in the Hero's Clothes while TP
  // still had its sumo outfit on, and TP crashed on the missing model)
  const char* c = std::getenv("ZM_DEV_CLOTHES");
  if (c != nullptr &&
      (!std::strcmp(c, "zora") || !std::strcmp(c, "magic") ||
       !std::strcmp(c, "kokiri") || !std::strcmp(c, "casual"))) {
    wear(std::strcmp(c, "zora") == 0    ? static_cast<u8>(::dItemNo_WEAR_ZORA_e)
         : std::strcmp(c, "magic") == 0 ? static_cast<u8>(::dItemNo_ARMOR_e)
         : std::strcmp(c, "casual") == 0
             ? static_cast<u8>(::dItemNo_WEAR_CASUAL_e)
             : static_cast<u8>(::dItemNo_WEAR_KOKIRI_e));
    ::zm::Dev("lab: TP clothes {}", c);
  }
  // ZM_DEV_COLLECTION=1: everything TP's Collection screen shows
  // (d_menu_collect.cpp) owned - swords, shields, clothes (item first bits), 20
  // hearts, the full Fused Shadow, giant wallet and quiver, a golden bug, a
  // hidden skill, a scent, a Poe soul, a fish in the journal - one of each
  // counted thing only: whole sets unlock Dusklight achievements (all seven
  // skills did: 'Master of Secrets'). The Hero's Clothes on unless
  // ZM_DEV_CLOTHES says otherwise (TP hides the clothes row in the Ordon
  // clothes)
  if (std::getenv("ZM_DEV_COLLECTION")) {
    for (u8 it : {static_cast<u8>(::dItemNo_SWORD_e),
                  static_cast<u8>(::dItemNo_MASTER_SWORD_e),
                  static_cast<u8>(::dItemNo_LIGHT_SWORD_e),
                  static_cast<u8>(::dItemNo_SHIELD_e),
                  static_cast<u8>(::dItemNo_HYLIA_SHIELD_e),
                  static_cast<u8>(::dItemNo_WEAR_KOKIRI_e),
                  static_cast<u8>(::dItemNo_WEAR_ZORA_e),
                  static_cast<u8>(::dItemNo_ARMOR_e)}) {
      ::dComIfGs_onItemFirstBit(it);
    }
    ::dComIfGs_setMaxLife(100);
    ::dComIfGs_setLife(80);
    for (u8 c = 0; c < 4; ++c) {
      ::dComIfGs_onCollectCrystal(c);
    }
    ::dComIfGs_setWalletSize(GIANT_WALLET);
    ::dComIfGs_setArrowMax(GIANT_QUIVER_MAX);
    ::dComIfGs_onItemFirstBit(::dItemNo_M_BEETLE_e);
    ::dComIfGs_onEventBit(::dSv_event_flag_c::saveBitLabels[338]);
    ::dComIfGs_setCollectSmell(::dItemNo_SMELL_POH_e);
    ::dComIfGs_setPohSpiritNum(1);
    if (!std::getenv("ZM_DEV_CLOTHES")) {
      wear(::dItemNo_WEAR_KOKIRI_e);
    }
    ::dComIfGs_addFishNum(0);
    ::zm::Dev("lab: collection screen filled");
  }
  // dev: start with this many rupees (Magic Armor tests)
  if (const char* r = std::getenv("ZM_DEV_RUPEECOUNT")) {
    ::dComIfGs_setRupee(static_cast<u16>(std::atoi(r)));
    ::zm::Dev("lab: rupees {}", std::atoi(r));
  }
  // ZM_DEV_ITEM=boomerang|hookshot|bow, a comma list of them, or "all": those
  // TP items owned; the first goes on X, the second on Y, the rest wait on TP's
  // item wheel (TP has no Z item)
  const char* dev_items = std::getenv("ZM_DEV_ITEM");
  int dev_item_button = 0;
  auto dev_item = [&](const char* name) {
    if (dev_items == nullptr) {
      return false;
    }
    if (std::strcmp(dev_items, "all") == 0) {
      return true;
    }
    const size_t n = std::strlen(name);
    for (const char* p = dev_items; (p = std::strstr(p, name)) != nullptr;
         p += n) {
      if ((p == dev_items || p[-1] == ',') && (p[n] == 0 || p[n] == ',')) {
        return true;
      }
    }
    return false;
  };
  // a WW item put on X / Y with ZM_DEV_WWITEMS_X / _Y keeps that button,
  // whichever of the two ran first (the WW one runs at meter frame 60
  // (item_ring.cc LabItemsXy), this once Link is controllable, after the
  // stage's opening event)
  auto ww_on_button = [&]() {
    return dev_item_button < 2 &&
           std::getenv(dev_item_button == 0 ? "ZM_DEV_WWITEMS_X"
                                            : "ZM_DEV_WWITEMS_Y") != nullptr;
  };
  auto dev_item_select = [&](int slot, const char* what) {
    if (dev_item_button < 2 && !ww_on_button()) {
      const int btn = dev_item_button == 0 ? SELECT_ITEM_X : SELECT_ITEM_Y;
      ::dComIfGs_setSelectItemIndex(btn, slot);
      ::dComIfGp_setSelectItem(btn);
    }
    ::zm::Dev("lab: {} {}{}", what,
              dev_item_button == 0   ? "on X"
              : dev_item_button == 1 ? "on Y"
                                     : "on the item wheel",
              ww_on_button() ? " (kept for the WW item there)" : "");
    ++dev_item_button;
  };
  if (dev_item("boomerang")) {
    ::dComIfGs_setItem(SLOT_0, ::dItemNo_BOOMERANG_e);
    dev_item_select(SLOT_0, "Gale Boomerang");
  }
  // ZM_DEV_KEYS=N: N small keys for the current dungeon (locked doors in
  // dungeon labs)
  if (const char* kv = std::getenv("ZM_DEV_KEYS"); kv && std::atoi(kv) > 0) {
    ::dComIfGs_setKeyNum(static_cast<u8>(std::atoi(kv)));
    ::zm::Dev("lab: {} small keys", std::atoi(kv));
  }
  // hookshot: TP's Clawshot (its inventory slot 9, d_save.cpp)
  if (dev_item("hookshot")) {
    ::dComIfGs_setItem(SLOT_9, ::dItemNo_HOOKSHOT_e);
    dev_item_select(SLOT_9, "Clawshot");
  }
  // bottles: TP's four bottles (slots 11-14) - ZM_DEV_BOTTLES = up to four TP
  // item numbers (hex, comma-separated; default red potion, milk, lantern oil,
  // fairy), the first two on the next free buttons
  if (dev_item("bottles")) {
    u8 items[4] = {::dItemNo_RED_BOTTLE_e, ::dItemNo_MILK_BOTTLE_e,
                   ::dItemNo_OIL_BOTTLE_e, ::dItemNo_FAIRY_e};
    if (const char* v = std::getenv("ZM_DEV_BOTTLES")) {
      unsigned a[4] = {0, 0, 0, 0};
      const int n = std::sscanf(v, "%x,%x,%x,%x", &a[0], &a[1], &a[2], &a[3]);
      for (int i = 0; i < n; ++i) {
        items[i] = static_cast<u8>(a[i]);
      }
    }
    for (int i = 0; i < 4; ++i) {
      ::dComIfGs_setItem(SLOT_11 + i, items[i]);
    }
    dev_item_select(SLOT_11, "bottle");
    // with the lantern: it takes Y (oil pours)
    if (!dev_item("lantern")) {
      dev_item_select(SLOT_12, "second bottle");
    }
  }
  // lantern: TP's Lantern (its slot 1, d_save.cpp) with a full tank (TP's
  // 21600)
  if (dev_item("lantern")) {
    ::dComIfGs_setItem(SLOT_1, ::dItemNo_KANTERA_e);
    ::dComIfGs_setMaxOil(21600);
    // with bottles: part-used, to see oil poured in
    ::dComIfGs_setOil(dev_item("bottles") ? 6000 : 21600);
    dev_item_select(SLOT_1, "Lantern");
  }
  // ironboots: TP's Iron Boots (its slot 3, d_item.cpp)
  if (dev_item("ironboots")) {
    ::dComIfGs_setItem(SLOT_3, ::dItemNo_HVY_BOOTS_e);
    dev_item_select(SLOT_3, "Iron Boots");
  }
  // doublehookshot: TP's Double Clawshot (its slot 10, d_save.cpp)
  if (dev_item("doublehookshot")) {
    ::dComIfGs_setItem(SLOT_10, ::dItemNo_W_HOOKSHOT_e);
    dev_item_select(SLOT_10, "Double Clawshot");
  }
  // bow: TP's Hero's Bow with a full quiver (30 arrows)
  if (dev_item("bow")) {
    ::dComIfGs_setItem(SLOT_4, ::dItemNo_BOW_e);
    ::dComIfGs_setArrowMax(30);
    ::dComIfGs_setArrowNum(30);
    dev_item_select(SLOT_4, "Hero's Bow (30 arrows)");
  }
  // slingshot: TP's Slingshot (its slot 23, d_item.cpp) with a full bag of
  // seeds (TP's 50)
  if (dev_item("slingshot")) {
    ::dComIfGs_setItem(SLOT_23, ::dItemNo_PACHINKO_e);
    ::dComIfGs_setPachinkoNum(::dComIfGs_getPachinkoMax());
    dev_item_select(SLOT_23, "Slingshot");
  }
  // copyrod: TP's Dominion Rod (its slot 8, d_item.cpp), its power on (F_0302,
  // checkCopyRodTopUse)
  if (dev_item("copyrod")) {
    ::dComIfGs_setItem(SLOT_8, ::dItemNo_COPY_ROD_e);
    ::dComIfGs_onEventBit(::dSv_event_flag_c::F_0302);
    dev_item_select(SLOT_8, "Dominion Rod");
  }
  // ironball: TP's Ball and Chain (its slot 6, d_item.cpp)
  if (dev_item("ironball")) {
    ::dComIfGs_setItem(SLOT_6, ::dItemNo_IRONBALL_e);
    dev_item_select(SLOT_6, "Ball and Chain");
  }
  // spinner: TP's Spinner (its slot 2, d_item.cpp)
  if (dev_item("spinner")) {
    ::dComIfGs_setItem(SLOT_2, ::dItemNo_SPINNER_e);
    dev_item_select(SLOT_2, "Spinner");
  }
  // hawkeye: TP's Hawkeye (its slot 5, d_item.cpp item_func_HAWK_EYE) - the
  // telescope's TP reference
  if (dev_item("hawkeye")) {
    ::dComIfGs_setItem(SLOT_5, ::dItemNo_HAWK_EYE_e);
    dev_item_select(SLOT_5, "Hawkeye");
  }
  // fishingrod: TP's Fishing Rod (its slot 20, d_item.cpp)
  if (dev_item("fishingrod")) {
    ::dComIfGs_setItem(SLOT_20, ::dItemNo_FISHING_ROD_1_e);
    dev_item_select(SLOT_20, "Fishing Rod");
  }
  // bombarrows: TP's Bomb Arrows - the bow combined with a bag of 30 bombs on
  // one button (TP's mix item: select index = the bow, mix index = the bomb
  // bag; dComIfGp_setSelectItem works out the combo)
  if (dev_item("bombarrows")) {
    ::dComIfGs_setItem(SLOT_4, ::dItemNo_BOW_e);
    ::dComIfGs_setArrowMax(30);
    ::dComIfGs_setArrowNum(30);
    // its bombs: the Bombs bag below when that is loaded too (it fills slot 15
    // with them); else its own (a second bag of bombs took the Bomblings' slot
    // with ZM_DEV_ITEM=all, user)
    if (!dev_item("bombs")) {
      ::dComIfGs_setEmptyBombBag(::dItemNo_NORMAL_BOMB_e, 30);
    }
    if (dev_item_button < 2 && !ww_on_button()) {
      const int btn = dev_item_button == 0 ? SELECT_ITEM_X : SELECT_ITEM_Y;
      ::dComIfGs_setSelectItemIndex(btn, SLOT_4);
      ::dComIfGs_setMixItemIndex(btn, SLOT_15);
      ::dComIfGp_setSelectItem(btn);
    }
    ::zm::Dev("lab: Bomb Arrows (bow + 30 bombs) {}",
              dev_item_button == 0   ? "on X"
              : dev_item_button == 1 ? "on Y"
                                     : "unassigned");
    ++dev_item_button;
  }
  // bombs / waterbombs / bomblings: a TP bomb bag of each (bags fill slots
  // 15-17 in order)
  {
    int bag = 0;
    const struct {
      const char* name;
      u8 item;
      u8 num;
      const char* what;
    } kBags[] = {
        {"bombs", ::dItemNo_NORMAL_BOMB_e, 30, "Bombs (30)"},
        {"waterbombs", ::dItemNo_WATER_BOMB_e, 15, "Water Bombs (15)"},
        {"bomblings", ::dItemNo_POKE_BOMB_e, 10, "Bomblings (10)"},
    };
    for (const auto& b : kBags) {
      if (!dev_item(b.name)) {
        continue;
      }
      ::dComIfGs_setEmptyBombBag(b.item, b.num);
      dev_item_select(SLOT_15 + bag++, b.what);
    }
  }
  // ZM_DEV_WALLTULA=x,y,z,yawDeg: TP's Walltula (E_WS; the one on Link's ladder
  // in Ordon must be shot down with the slingshot) - param low byte 1: clings
  // to the nearest wall within 200 along its facing or the three turns of it
  // (checkInitialWall), no switch, normal size
  if (const char* v = std::getenv("ZM_DEV_WALLTULA")) {
    f32 x = 0, y = 0, z = 0, yaw = 0;
    if (std::sscanf(v, "%f,%f,%f,%f", &x, &y, &z, &yaw) >= 3) {
      cXyz pos(x, y, z);
      csXyz ang(0, static_cast<s16>(yaw * 65536.0f / 360.0f), 0);
      const fpc_ProcID id =
          ::fopAcM_create(fpcNm_E_WS_e, 0x0000FF01, &pos,
                          fopAcM_GetRoomNo(alink), &ang, nullptr, -1);
      ::zm::Dev(
          "lab: Walltula spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
          static_cast<int>(id), x, y, z);
    }
  }
  // ZM_DEV_CHESTS=1: a small chest (red rupee) left and a large one (piece of
  // heart) right, 250 in front of Link, facing him (TP tbox: shape << 20, chest
  // no << 6 (61-63: unused), function 0 = standing; item in angle z >> 8; angle
  // x 0x0F = no switch)
  if (const char* v = std::getenv("ZM_DEV_CHESTS"); v && *v == '1') {
    const s16 yaw = alink->shape_angle.y;
    // 0 small, 1 large, 2 the big ornate (boss) chest, further back in the
    // middle
    for (int k = 0; k < 3; ++k) {
      const f32 side = k == 0 ? 120.0f : (k == 1 ? -120.0f : 0.0f);
      const f32 ahead = k == 2 ? 480.0f : 250.0f;
      cXyz pos(
          alink->current.pos.x + ahead * cM_ssin(yaw) + side * cM_scos(yaw),
          alink->current.pos.y,
          alink->current.pos.z + ahead * cM_scos(yaw) - side * cM_ssin(yaw));
      {  // on the ground there (TP's chests don't fall; the ranch slopes)
        dBgS_ObjGndChk gc;
        cXyz from(pos.x, pos.y + 300.0f, pos.z);
        gc.SetPos(&from);
        const f32 gy = ::dComIfG_Bgsp().GroundCross(&gc);
        if (gy > -G_CM3D_F_INF) {
          pos.y = gy;
        }
      }
      const u8 item = k == 0
                          ? static_cast<u8>(::dItemNo_RED_RUPEE_e)
                          : (k == 1 ? static_cast<u8>(::dItemNo_KAKERA_HEART_e)
                                    : static_cast<u8>(::dItemNo_UTAWA_HEART_e));
      csXyz ang(0x000F, static_cast<s16>(yaw + 0x8000),
                static_cast<s16>(item << 8));
      // (chest nos 61-63: 6 bits)
      const u32 param = 0xFF000000u | (static_cast<u32>(k) << 20) |
                        (static_cast<u32>(61 + k) << 6);
      const fpc_ProcID id =
          ::fopAcM_create(fpcNm_TBOX_e, param, &pos, fopAcM_GetRoomNo(alink),
                          &ang, nullptr, -1);
      ::zm::Dev("lab: {} chest spawned (proc id {}, param {:#x})",
                k == 0 ? "small" : (k == 1 ? "large" : "big"),
                static_cast<int>(id), param);
    }
  }
  // ZM_DEV_CSTATUE=type: a TP Dominion Rod statue (CSTATUE; type 1 small, 0
  // normal; no switch) 300 in front of Link, for the rod's control and swing
  if (const char* v = std::getenv("ZM_DEV_CSTATUE")) {
    // (the big one is 1.6x)
    const f32 dist = std::atoi(v) == 0 ? 500.0f : 300.0f;
    cXyz pos(alink->current.pos.x + dist * cM_ssin(alink->shape_angle.y),
             alink->current.pos.y,
             alink->current.pos.z + dist * cM_scos(alink->shape_angle.y));
    csXyz ang(0, static_cast<s16>(alink->shape_angle.y + 0x8000), 0);
    // switches 0xFF: no awaken demo
    const u32 param = 0x000FF0FFu | (static_cast<u32>(std::atoi(v) & 0xF) << 8);
    const fpc_ProcID id =
        ::fopAcM_create(fpcNm_CSTATUE_e, param, &pos, fopAcM_GetRoomNo(alink),
                        &ang, nullptr, -1);
    ::zm::Dev(
        "lab: Dominion Rod statue spawned (proc id {}, param {:#x}) at ({:.0f}, {:.0f}, {:.0f})",
        static_cast<int>(id), param, pos.x, pos.y, pos.z);
  }
  // ZM_DEV_DUMMY=1: TP's training scarecrow (Npc_Kakashi type 2, never deletes
  // itself) in front of Link, a Z-target for practising sword combos.
  if (const char* dev = std::getenv("ZM_DEV_DUMMY"); dev && *dev == '1') {
    cXyz pos(alink->current.pos.x + 250.0f * cM_ssin(alink->shape_angle.y),
             alink->current.pos.y,
             alink->current.pos.z + 250.0f * cM_scos(alink->shape_angle.y));
    csXyz ang(0, static_cast<s16>(alink->shape_angle.y + 0x8000), 0);
    const fpc_ProcID id =
        ::fopAcM_create(fpcNm_NPC_KAKASHI_e, 0xFFFFFF02, &pos,
                        fopAcM_GetRoomNo(alink), &ang, nullptr, -1);
    ::zm::Dev(
        "lab: training dummy spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
        static_cast<int>(id), pos.x, pos.y, pos.z);
  }
}

// ZM_DEV_BOKOBLIN=1: a TP Bokoblin (E_OC, 40 health; params: type 0, small
// search range, no defeat switch) 400 units in front of Link, for damage and
// knockback checks against a real enemy. Spawned once his body runs, in front
// of where it faces (TP Link's facing at the end of the scene's start event can
// differ). ZM_DEV_BOKOBLIN_N=2..5: that many in an arc in front of him (multi
// lock-on); the middle one is the traced one.
void WwLabEnemy(const fopAc_ac_c* link, fpc_ProcID owner) {
  static fpc_ProcID s_done = fpcM_ERROR_PROCESS_ID_e;
  if (s_done == owner) {
    return;
  }
  // spawn in front of the ZM_DEV_POS spot (moved at frame 30, TP Link 60)
  if (std::getenv("ZM_DEV_POS")) {
    static fpc_ProcID s_wait_owner = fpcM_ERROR_PROCESS_ID_e;
    static int s_wait = 0;
    if (s_wait_owner != owner) {
      s_wait_owner = owner;
      s_wait = 0;
    }
    if (++s_wait < 70) {
      return;
    }
  }
  s_done = owner;
  if (const char* dev = std::getenv("ZM_DEV_BOKOBLIN");
      dev && (*dev == '1' || *dev == '2' || *dev == '3' || *dev == '4')) {
    const char* nv = std::getenv("ZM_DEV_BOKOBLIN_N");
    const int n = std::clamp(nv ? std::atoi(nv) : 1, 1, 5);
    int extra = 0;
    for (int i = 0; i < n; ++i) {
      // 22.5 degrees apart
      const s16 yaw =
          static_cast<s16>(link->shape_angle.y + (i - n / 2) * 0x1000);
      cXyz pos(link->current.pos.x + 400.0f * cM_ssin(yaw), link->current.pos.y,
               link->current.pos.z + 400.0f * cM_scos(yaw));
      csXyz ang(0, static_cast<s16>(yaw + 0x8000), 0);
      const fpc_ProcID id =
          ::fopAcM_create(fpcNm_E_OC_e, 0xFFFF00FF, &pos,
                          fopAcM_GetRoomNo(link), &ang, nullptr, -1);
      if (i == n / 2) {
        g_lab_enemy = id;
      } else {
        g_lab_extra[extra++] = id;
      }
      ::zm::Dev(
          "lab: Bokoblin spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f}) yaw {:#x}",
          static_cast<int>(id), pos.x, pos.y, pos.z, static_cast<u16>(yaw));
    }
  }
  // ZM_DEV_RUPEES=N (1..5): green rupees in an arc 600 units in front of him
  // (boomerang fetching: TP's items ride TP's thrown boomerang back to Link)
  if (const char* rv = std::getenv("ZM_DEV_RUPEES"); rv && std::atoi(rv) > 0) {
    const int n = std::clamp(std::atoi(rv), 1, 5);
    for (int i = 0; i < n; ++i) {
      const s16 yaw =
          static_cast<s16>(link->shape_angle.y + (i - n / 2) * 0x1000);
      cXyz pos(link->current.pos.x + 600.0f * cM_ssin(yaw),
               link->current.pos.y + 20.0f,
               link->current.pos.z + 600.0f * cM_scos(yaw));
      ::fopAcM_createItem(&pos, ::dItemNo_GREEN_RUPEE_e, -1,
                          fopAcM_GetRoomNo(link), nullptr, nullptr, 0);
    }
    ::zm::Dev("lab: {} rupees spawned", n);
  }
  // ZM_DEV_PROPELLER=1: TP's Forest Temple propeller switch (Obj_Swpropeller:
  // switch bit 0x7E, type 0 = turned by the boomerang, model K_prop00) 500
  // units in front of him, at chest height (gale puzzles)
  if (const char* pv = std::getenv("ZM_DEV_PROPELLER"); pv && *pv == '1') {
    cXyz pos(link->current.pos.x + 500.0f * cM_ssin(link->shape_angle.y),
             link->current.pos.y + 120.0f,
             link->current.pos.z + 500.0f * cM_scos(link->shape_angle.y));
    csXyz ang(0, static_cast<s16>(link->shape_angle.y + 0x8000), 0);
    const fpc_ProcID id =
        ::fopAcM_create(fpcNm_Obj_Swpropeller_e, 0xFF00007E, &pos,
                        fopAcM_GetRoomNo(link), &ang, nullptr, -1);
    ::zm::Dev("lab: propeller switch spawned (proc id {})",
              static_cast<int>(id));
  }
  // ZM_DEV_HELMASAUR=1: TP's Helmasaur (E_MM, Lakebed Temple; param 0xFFFF as
  // room 1's) 400 units in front of him; passive, as all Helmasaurs with the
  // switch on; its helmet (E_MM_MT) comes off on a hookshot hit.
  if (const char* hv = std::getenv("ZM_DEV_HELMASAUR"); hv && *hv == '1') {
    cXyz pos(link->current.pos.x + 400.0f * cM_ssin(link->shape_angle.y),
             link->current.pos.y,
             link->current.pos.z + 400.0f * cM_scos(link->shape_angle.y));
    csXyz ang(0, static_cast<s16>(link->shape_angle.y + 0x8000), 0);
    const fpc_ProcID id =
        ::fopAcM_create(fpcNm_E_MM_e, 0x0000FFFF, &pos, fopAcM_GetRoomNo(link),
                        &ang, nullptr, -1);
    ::zm::Dev("lab: Helmasaur spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
              static_cast<int>(id), pos.x, pos.y, pos.z);
  }
  // ZM_DEV_GALE=1: a gallery of TP's Gale Boomerang reactors in an arc 600
  // units in front of him, one of each kind (spawn values from TP's own
  // placements where the Forest Temple has one: the ZM_DEV_ACTORS room scan):
  // things it carries back (small pot, Deku Nut, small key, heart piece, golden
  // beetle), enemies it catches or stuns (Keese, Deku Baba), a lit torch its
  // wind blows out (Forest Temple fire wood, switch 0x7D) and, in the middle,
  // the propeller switch (as ZM_DEV_PROPELLER). The heart piece uses save bit
  // 0x7F (0xFF reads as already taken).
  if (const char* gv = std::getenv("ZM_DEV_GALE"); gv && *gv == '1') {
    struct GaleObj {
      const char* what;
      s16 proc;
      u32 param;
      f32 up;       // above his feet
      s16 angle_z;  // Obj_Carry reads its type from home.angle.z (type << 1)
    };
    const int room = fopAcM_GetRoomNo(link);
    static const GaleObj kObjs[] = {
        {"small pot", fpcNm_Obj_Carry_e, 0x00000000, 0.0f, 0 << 1},
        {"Deku Nut", fpcNm_Obj_Carry_e, 0x00000000, 0.0f, 6 << 1},
        {"Keese", fpcNm_E_BA_e, 0xFFFFF401, 250.0f,
         0},  // Forest Temple room 4's
        {"Deku Baba", fpcNm_E_DB_e, 0xD4F1FFFF, 0.0f, 0},  // room 10's
        {"propeller switch", fpcNm_Obj_Swpropeller_e, 0xFF00007E, 120.0f, 0},
        {"small key", fpcNm_Obj_SmallKey_e, 0xFFFFFF00, 20.0f, 0},
        {"heart piece", fpcNm_Obj_LifeContainer_e,
         0x00007F00 | ::dItemNo_KAKERA_HEART_e, 20.0f, 0},
        // Obj_fw (fireWood2; its profile is named Lv1Cdl00): room 10's, lit
        // while switch 0x7D is off
        {"lit torch", fpcNm_Obj_Lv1Cdl00_e, 0xFFFFFF7D, 0.0f, 0},
        {"golden beetle", fpcNm_Obj_Kuw_e, 0x00000000, 20.0f, 0},
    };
    const int n = static_cast<int>(std::size(kObjs));
    for (int i = 0; i < n; ++i) {
      // ~17 degrees apart
      const s16 yaw =
          static_cast<s16>(link->shape_angle.y + (i - n / 2) * 0x0C00);
      cXyz pos(link->current.pos.x + 600.0f * cM_ssin(yaw),
               link->current.pos.y + kObjs[i].up,
               link->current.pos.z + 600.0f * cM_scos(yaw));
      csXyz ang(0, static_cast<s16>(yaw + 0x8000), kObjs[i].angle_z);
      const fpc_ProcID id = ::fopAcM_create(kObjs[i].proc, kObjs[i].param, &pos,
                                            room, &ang, nullptr, -1);
      if (kObjs[i].proc == fpcNm_E_BA_e) {
        g_gale_keese = id;
      }
      ::zm::Dev(
          "lab: gale gallery {} spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
          kObjs[i].what, static_cast<int>(id), pos.x, pos.y, pos.z);
    }
  }
  // ZM_DEV_BOMBGALLERY=1: TP objects bombs act on, in an arc 500 units in front
  // of him (with ZM_DEV_ITEM=bombs[,bomblings]; add ZM_DEV_BOKOBLIN=3 for a
  // passive Bokoblin): a large and a small stone (d_a_obj_stone: type in bits
  // 0-3, broken by AT_TYPE_BOMB), a breakable barrel, a sign and a Bomb Flower
  // (grows a TP flower bomb he can lift and throw).
  if (const char* bv = std::getenv("ZM_DEV_BOMBGALLERY"); bv && *bv == '1') {
    struct BombObj {
      const char* what;
      s16 proc;
      u32 param;
    };
    static const BombObj kObjs[] = {
        {"large stone", fpcNm_Obj_Stone_e, 0xFFFFFF01},
        {"small stone", fpcNm_Obj_Stone_e, 0xFFFFFF00},
        {"barrel", fpcNm_Obj_HBarrel_e, 0xFFFFFFFF},
        {"sign", fpcNm_OBJ_KANBAN2_e, 0xF003FFFF},
        {"bomb flower", fpcNm_Obj_Bombf_e, 0x00000000},
    };
    const int room = fopAcM_GetRoomNo(link);
    const int n = static_cast<int>(std::size(kObjs));
    for (int i = 0; i < n; ++i) {
      // ~20 degrees apart
      const s16 yaw =
          static_cast<s16>(link->shape_angle.y + (i - n / 2) * 0x0E00);
      const f32 dist = kObjs[i].proc == fpcNm_Obj_Bombf_e ? 250.0f : 500.0f;
      cXyz pos(link->current.pos.x + dist * cM_ssin(yaw), link->current.pos.y,
               link->current.pos.z + dist * cM_scos(yaw));
      csXyz ang(0, static_cast<s16>(yaw + 0x8000), 0);
      const fpc_ProcID id = ::fopAcM_create(kObjs[i].proc, kObjs[i].param, &pos,
                                            room, &ang, nullptr, -1);
      ::zm::Dev(
          "lab: bomb gallery {} spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
          kObjs[i].what, static_cast<int>(id), pos.x, pos.y, pos.z);
    }
  }
  // ZM_DEV_FAIRY=1: a wandering TP fairy (Obj_Yousei, parameter past 0-4: it
  // asks to be caught) 150 ahead of him, for the empty bottle
  if (const char* fv = std::getenv("ZM_DEV_FAIRY"); fv && *fv == '1') {
    cXyz pos(link->current.pos.x + 150.0f * cM_ssin(link->shape_angle.y),
             link->current.pos.y + 40.0f,
             link->current.pos.z + 150.0f * cM_scos(link->shape_angle.y));
    const fpc_ProcID id =
        ::fopAcM_create(fpcNm_Obj_Yousei_e, 0xFF, &pos, fopAcM_GetRoomNo(link),
                        nullptr, nullptr, -1);
    ::zm::Dev("lab: fairy spawned (proc id {})", static_cast<int>(id));
  }
  // ZM_DEV_OILPOT=1: TP's oil pot (Coro's, Obj_Oiltubo: it asks to be caught as
  // lantern oil) 200 ahead
  if (const char* ov = std::getenv("ZM_DEV_OILPOT"); ov && *ov == '1') {
    cXyz pos(link->current.pos.x + 200.0f * cM_ssin(link->shape_angle.y),
             link->current.pos.y,
             link->current.pos.z + 200.0f * cM_scos(link->shape_angle.y));
    csXyz ang(0, static_cast<s16>(link->shape_angle.y + 0x8000), 0);
    const fpc_ProcID id =
        ::fopAcM_create(fpcNm_OBJ_OILTUBO_e, 0, &pos, fopAcM_GetRoomNo(link),
                        &ang, nullptr, -1);
    ::zm::Dev("lab: oil pot spawned (proc id {})", static_cast<int>(id));
  }
  // ZM_DEV_TORCH=1: two unlit TP torches 300 ahead, left and right, for the
  // lantern (Obj_fw, switch type 0: lit by a lantern swing's fire, which sets
  // its switch 0x7E / 0x7F)
  if (const char* tv = std::getenv("ZM_DEV_TORCH"); tv && *tv == '1') {
    const int room = fopAcM_GetRoomNo(link);
    for (int i = 0; i < 2; ++i) {
      const s16 yaw =
          static_cast<s16>(link->shape_angle.y + (i == 0 ? 0x1000 : -0x1000));
      cXyz pos(link->current.pos.x + 300.0f * cM_ssin(yaw), link->current.pos.y,
               link->current.pos.z + 300.0f * cM_scos(yaw));
      csXyz ang(0, static_cast<s16>(yaw + 0x8000), 0);
      const fpc_ProcID id = ::fopAcM_create(
          fpcNm_Obj_Lv1Cdl00_e, 0xFFFF007E + i, &pos, room, &ang, nullptr, -1);
      ::zm::Dev("lab: torch spawned (proc id {}) switch {:#x} on {}",
                static_cast<int>(id), 0x7E + i,
                static_cast<int>(::dComIfGs_isSwitch(0x7E + i, room)));
    }
  }
  // ZM_DEV_TORCH=2: TP's lantern fire spot (Tag_KtOnFire, no switch: unlit) 70
  // ahead - the lantern's swing lights it, poured water (bottle) puts it out
  // (d_a_obj_ktOnFire.cpp:128-142)
  if (const char* tv = std::getenv("ZM_DEV_TORCH"); tv && *tv == '2') {
    const s16 yaw = link->shape_angle.y;
    cXyz pos(link->current.pos.x + 70.0f * cM_ssin(yaw), link->current.pos.y,
             link->current.pos.z + 70.0f * cM_scos(yaw));
    csXyz ang(0, static_cast<s16>(yaw + 0x8000), 0);
    const fpc_ProcID id =
        ::fopAcM_create(fpcNm_Tag_KtOnFire_e, 0xFFFF00FF, &pos,
                        fopAcM_GetRoomNo(link), &ang, nullptr, -1);
    ::zm::Dev(
        "lab: lantern fire spot (Tag_KtOnFire) spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
        static_cast<int>(id), pos.x, pos.y, pos.z);
  }
  // ZM_DEV_SHOPOIL=type: TP's shop drink tag (Tag_SSDrink, the oil / potion a
  // shop lets him scoop once paid; type 4 = lantern oil, checkShopOil) 90 ahead
  // at his hand height, facing him, its "paid" switch 0x7C set (session only):
  // in front of it the lantern / an empty bottle catches it (TP
  // dComIfGp_att_CatchRequest, d_a_tag_ss_drink.cpp:186)
  if (const char* sv = std::getenv("ZM_DEV_SHOPOIL")) {
    const int room = fopAcM_GetRoomNo(link);
    ::dComIfGs_onSwitch(0x7C, room);
    const s16 yaw = link->shape_angle.y;
    cXyz pos(link->current.pos.x + 90.0f * cM_ssin(yaw),
             link->current.pos.y + 60.0f,
             link->current.pos.z + 90.0f * cM_scos(yaw));
    // (x: no talk flow)
    csXyz ang(static_cast<s16>(-1), static_cast<s16>(yaw + 0x8000), 0);
    const fpc_ProcID id = ::fopAcM_create(
        fpcNm_TAG_SSDRINK_e, 0x7C0u | (static_cast<u32>(std::atoi(sv)) & 0xF),
        &pos, room, &ang, nullptr, -1);
    ::zm::Dev(
        "lab: shop drink tag type {} (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
        std::atoi(sv), static_cast<int>(id), pos.x, pos.y, pos.z);
  }
  // ZM_DEV_GRASS=n[,table]: an n x n patch of TP's cuttable grass (daGrass
  // m_grass newData, the stage's own grass system - needs a stage with grass)
  // 100 ahead, 45 apart, its drops from TP item table `table` (default 0)
  if (const char* gv = std::getenv("ZM_DEV_GRASS");
      gv && ::daGrass_c::getGrass() != nullptr) {
    int n = 3, table = 0;
    std::sscanf(gv, "%d,%d", &n, &table);
    const int room = fopAcM_GetRoomNo(link);
    const s16 yaw = link->shape_angle.y;
    const f32 fs = cM_ssin(yaw), fc = cM_scos(yaw);
    int made = 0;
    for (int i = 0; i < n; ++i) {
      for (int j = 0; j < n; ++j) {
        const f32 fwd = 100.0f + 45.0f * i, side = 45.0f * (j - (n - 1) * 0.5f);
        cXyz pos(link->current.pos.x + fwd * fs + side * fc,
                 link->current.pos.y,
                 link->current.pos.z + fwd * fc - side * fs);
        ::dBgS_ObjGndChk gc;
        cXyz top(pos.x, pos.y + 100.0f, pos.z);
        gc.SetPos(&top);
        const f32 gy = ::dComIfG_Bgsp().GroundCross(&gc);
        if (gy > -1.0e9f) {
          pos.y = gy;
        }
        if (::daGrass_c::getGrass()->newData(pos, room, static_cast<u8>(table),
                                             0xFF, 0, 0) != nullptr) {
          ++made;
        }
      }
    }
    ::zm::Dev("lab: {} TP grass bunches ahead (table {})", made, table);
  }
  // ZM_DEV_CLAWSHOT=1: TP's clawshot targets in front of him (with
  // ZM_DEV_ITEM=hookshot): two hookshot targets (Obj_HsTarget, the Lakebed/City
  // wall targets: their collision is hookshot-stick BG), one low 500 ahead, one
  // high 900 ahead, and a green rupee 400 ahead to pull back.
  // ZM_DEV_CLAWSHOT=2: no enemies (user: passive tests) and a third target 150
  // ahead, 480 up, to hang from its underside (a ceiling hang) and shoot the
  // others from there (Double Clawshot). ZM_DEV_CLAWSHOT=3: wall to ceiling (no
  // enemies): a target stood upright facing him 500 ahead (a wall hang), a flat
  // one up to its right (a ceiling hang from the wall) and another further up
  // ahead to its left (ceiling to ceiling); the Obj_HsTarget
  // plate lies flat unless tilted (its shape angle, d_a_obj_hsTarget.cpp).
  // ZM_DEV_HSWALLX = the upright tilt (dev).
  if (const char* cv = std::getenv("ZM_DEV_CLAWSHOT");
      cv && (*cv == '1' || *cv == '2' || *cv == '3')) {
    const bool passive = *cv != '1';
    const bool wall_ceil = *cv == '3';
    const int room = fopAcM_GetRoomNo(link);
    struct Target {
      f32 dist, up;
      s16 yaw_off, tilt;
    };
    static s16 s_wall_tilt = 0x4000;
    if (const char* v = std::getenv("ZM_DEV_HSWALLX")) {
      s_wall_tilt = static_cast<s16>(std::strtol(v, nullptr, 0));
    }
    const Target kTargets[] = {{500.0f, 150.0f, -0x1000, 0},
                               {900.0f, 450.0f, 0x1000, 0},
                               {150.0f, 480.0f, 0, 0}};
    const Target kWallCeil[] = {{500.0f, 200.0f, 0, s_wall_tilt},
                                {420.0f, 650.0f, 0x0C00, 0},
                                {750.0f, 650.0f, -0x0A00, 0}};
    const int n = wall_ceil ? 3 : (passive ? 3 : 2);
    for (int i = 0; i < n; ++i) {
      const Target& t = wall_ceil ? kWallCeil[i] : kTargets[i];
      const s16 yaw = static_cast<s16>(link->shape_angle.y + t.yaw_off);
      cXyz pos(link->current.pos.x + t.dist * cM_ssin(yaw),
               link->current.pos.y + t.up,
               link->current.pos.z + t.dist * cM_scos(yaw));
      csXyz ang(t.tilt, static_cast<s16>(yaw + 0x8000), 0);
      const fpc_ProcID id = ::fopAcM_create(fpcNm_Obj_HsTarget_e, 0xFFFFFFF0,
                                            &pos, room, &ang, nullptr, -1);
      ::zm::Dev(
          "lab: clawshot target spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
          static_cast<int>(id), pos.x, pos.y, pos.z);
    }
    cXyz rp(link->current.pos.x + 400.0f * cM_ssin(link->shape_angle.y),
            link->current.pos.y + 20.0f,
            link->current.pos.z + 400.0f * cM_scos(link->shape_angle.y));
    ::fopAcM_createItem(&rp, ::dItemNo_GREEN_RUPEE_e, -1, room, nullptr,
                        nullptr, 0);
    // and enemies TP's Clawshot reacts to: a Keese (pulled to him) and a Deku
    // Baba, to his right (spawn values from the Forest Temple, as the gale
    // gallery); add ZM_DEV_BOKOBLIN=3 for a Bokoblin
    struct Foe {
      const char* what;
      s16 proc;
      u32 param;
      f32 up;
      s16 yaw_off;
    };
    static const Foe kFoes[] = {
        {"Keese", fpcNm_E_BA_e, 0xFFFFF401, 250.0f, -0x2000},
        {"Deku Baba", fpcNm_E_DB_e, 0xD4F1FFFF, 0.0f, -0x3000}};
    for (const Foe& f : kFoes) {
      if (passive) {
        break;
      }
      const s16 yaw = static_cast<s16>(link->shape_angle.y + f.yaw_off);
      cXyz pos(link->current.pos.x + 600.0f * cM_ssin(yaw),
               link->current.pos.y + f.up,
               link->current.pos.z + 600.0f * cM_scos(yaw));
      csXyz ang(0, static_cast<s16>(yaw + 0x8000), 0);
      const fpc_ProcID id =
          ::fopAcM_create(f.proc, f.param, &pos, room, &ang, nullptr, -1);
      ::zm::Dev("lab: clawshot {} spawned (proc id {})", f.what,
                static_cast<int>(id));
    }
  }
  // ZM_DEV_ARCHERY=1: TP's arrow targets in an arc 800 units in front of him
  // (with ZM_DEV_ITEM=bow): the practice target (Obj_BouMato: arrows stick, it
  // finds them through TP's arrow getHitAcID), a sign (cut apart), the training
  // scarecrow, and a barrel and a small pot, which TP's arrows don't break
  // (barrel: bombs/iron ball only, d_a_obj_hakai_brl.cpp; pot: arrows excluded,
  // d_a_obj_carry.cpp). Enemies: add ZM_DEV_BOKOBLIN=3.
  if (const char* av = std::getenv("ZM_DEV_ARCHERY"); av && *av == '1') {
    struct ArcheryObj {
      const char* what;
      s16 proc;
      u32 param;
    };
    static const ArcheryObj kObjs[] = {
        {"sign", fpcNm_OBJ_KANBAN2_e, 0xF003FFFF},  // all parts, mode 0
        {"small pot", fpcNm_Obj_Carry_e, 0x00000000},
        // middle: at the ranch's arc end it fell through
        {"training scarecrow", fpcNm_NPC_KAKASHI_e, 0xFFFFFF02},
        {"barrel", fpcNm_Obj_HBarrel_e, 0xFFFFFFFF},  // no item
        {"practice target", fpcNm_OBJ_BOUMATO_e, 0xFFFFFFFF},
    };
    const int room = fopAcM_GetRoomNo(link);
    const int n = static_cast<int>(std::size(kObjs));
    for (int i = 0; i < n; ++i) {
      // ~20 degrees apart
      const s16 yaw =
          static_cast<s16>(link->shape_angle.y + (i - n / 2) * 0x0E00);
      cXyz pos(link->current.pos.x + 800.0f * cM_ssin(yaw), link->current.pos.y,
               link->current.pos.z + 800.0f * cM_scos(yaw));
      csXyz ang(0, static_cast<s16>(yaw + 0x8000), 0);
      const fpc_ProcID id = ::fopAcM_create(kObjs[i].proc, kObjs[i].param, &pos,
                                            room, &ang, nullptr, -1);
      ::zm::Dev(
          "lab: archery {} spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
          kObjs[i].what, static_cast<int>(id), pos.x, pos.y, pos.z);
    }
  }
}

// Makes the WW body for `alink` if there is none yet (a new daAlink_c gets a
// new body). Returns true at once when g_body is already set, without looking
// at g_body_failed; false when making it failed or cannot start this frame.
bool WwBodyCreate(daAlink_c* alink) {
  // his sounds load in the background (first use stalled a frame)
  WwSoundPreload();
  // and his animation files (a file open on the game thread can stall)
  WwAnimPreload();
  // A new daAlink_c (scene or room change) gets a new body, as WW creates Link
  // per scene.
  if (g_owner != fopAcM_GetID(alink)) {
    WwBodyDestroy();
    g_owner = fopAcM_GetID(alink);
    // (a roll's PROC_FRONT_ROLL from the last scene: roll_rules.inc)
    ww::ZmTpRollRestore(alink);
  }
  if (g_body) {
    return true;
  }
  if (g_body_failed) {
    return false;
  }
  const size_t size = sizeof(ww::daPy_lk_c);
  // In HD Link's heap: TP's system heap has only a few KB to spare (menus need
  // them).
  if (!g_hd_link.heap()) {
    return false;
  }
  g_body_mem = g_hd_link.heap()->alloc(static_cast<u32>(size), 32);
  if (!g_body_mem) {
    g_body_failed = true;
    return false;
  }
  std::memset(g_body_mem, 0, size);
  ww::daPy_lk_c* b = new (g_body_mem) ww::daPy_lk_c();
  // the body starts where TP Link stands, in his room
  b->home = alink->home;
  CopyPose(b, alink);
  b->scale.set(1.0f, 1.0f, 1.0f);
  b->tevStr = alink->tevStr;
  g_body = b;
  WwBridgeSet(alink, b);
  mods::log::info("WW Link body: {} bytes, initializing", size);
  const auto t0 = std::chrono::steady_clock::now();
  b->playerInit();
  // His colliders belong to TP's Link: TP reports hits by process ID
  // (dCcD_GObjInf::ChkTgHit drops a hit whose attacker it can't find), and the
  // WW body isn't a TP process. Enemies then see the player.
  b->mStts.Init(120, 0xFF, alink);
  FpArmInstall(b);  // first-person bow arm pose (WwBowCamera's neighbour)
  if (!b->mpCLModel) {
    mods::log::error("WW Link body: model did not load");
    g_body_failed = true;
    return false;
  }
  b->attention_info.flags = ~0;
  if (!ww::WwBodyStart(b)) {
    mods::log::error("WW Link body: no ground under Link");
    g_body_failed = true;
    return false;
  }
  const double ms = std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - t0)
                        .count();
  mods::log::info("WW Link body ready at ({:.1f}, {:.1f}, {:.1f})",
                  b->current.pos.x, b->current.pos.y, b->current.pos.z);
  ::zm::Dev("WW Link body ready in {:.0f} ms at ({:.1f}, {:.1f}, {:.1f})", ms,
            b->current.pos.x, b->current.pos.y, b->current.pos.z);
  return true;
}

// Runs one frame of WW Link and puts the result on daAlink_c. Returns false
// when Link must be handed to TP's own code this frame.
bool WwBodyExecute(daAlink_c* alink) {
  if (!g_body) {
    return false;
  }
  WwBridgeSet(alink, g_body);
  // What fopAc_Execute does for every TP actor before its execute: the
  // collision correction and the wall/line checks trace from old to current, so
  // a stale old position lets him through walls.
  //
  // ZM_DEV_POS=x,y,z[,yawDeg]: put him there once his body runs (dungeon labs:
  // past doors he can't open yet - WW Link doesn't start TP's door/talk/chest
  // events), after TP's room start has placed him (ZM_DEV_POSDELAY=frames:
  // later than 30, e.g. for a recording to be running first)
  {
    auto zm_dev_pos_delay = [](int def) {
      static const char* d = std::getenv("ZM_DEV_POSDELAY");
      return d ? std::atoi(d) : def;
    };
    static fpc_ProcID s_moved = fpcM_ERROR_PROCESS_ID_e;
    static fpc_ProcID s_counted = fpcM_ERROR_PROCESS_ID_e;
    static int s_frames = 0;
    static int s_trace_frames = 0;
    if (s_counted != g_owner) {
      s_counted = g_owner;
      s_frames = 0;
    }
    ++s_frames;
    if (s_trace_frames > 0) {  // dev: where he is the frames after
      --s_trace_frames;
      ::zm::Dev(
          "lab: after move: body ({:.0f}, {:.0f}, {:.0f}) old ({:.0f}, {:.0f}) tp link ({:.0f}, {:.0f})",
          g_body->current.pos.x, g_body->current.pos.y, g_body->current.pos.z,
          g_body->old.pos.x, g_body->old.pos.z, alink->current.pos.x,
          alink->current.pos.z);
    }
    // once a launch (a respawn after lava/void kept dropping him back)
    if (const char* pv = std::getenv("ZM_DEV_POS");
        pv && s_moved == fpcM_ERROR_PROCESS_ID_e &&
        s_frames > zm_dev_pos_delay(30)) {
      s_moved = g_owner;
      cXyz p;
      f32 yaw = -1.0f;
      if (std::sscanf(pv, "%f,%f,%f,%f", &p.x, &p.y, &p.z, &yaw) >= 3) {
        g_body->current.pos = g_body->old.pos = p;
        alink->current.pos = alink->old.pos = p;
        // (WW's execute restored his position from its own copy: port rule "no
        // debug keep pos restore"); the floor he stood on is forgotten (its
        // moving-BG correction)
        g_body->mAcch.m_gnd.ClearPi();
        g_body->mAcch.ClrGroundHit();
        g_body->mAcch.m_ground_h = -G_CM3D_F_INF;
        if (yaw >= 0.0f) {
          g_body->shape_angle.y = g_body->current.angle.y =
              static_cast<s16>(yaw * 182.044f);
        }
        ::zm::Dev("lab: moved to ({:.0f}, {:.0f}, {:.0f})", p.x, p.y, p.z);
        s_trace_frames = 6;
      }
    }
    // dev: ZM_DEV_POS2=x,y,z,yawDeg@when[;x,y,z,yawDeg@when...] - more moves,
    // whatever he holds (a carried load follows his hands): long carry walks
    // (Uli's cradle) without the walk; TP Link: lift.cc. when = a frame of
    // his body, "carry" (he has carried something for 2 s) or "+N" (N of his
    // frames after the move before)
    static int s_carry_frames = 0;
    static int s_pos2_step = 0, s_pos2_last = 0;
    s_carry_frames = g_body->checkGrabAnime() ? s_carry_frames + 1 : 0;
    if (const char* pv = std::getenv("ZM_DEV_POS2"); pv != nullptr) {
      const char* e = pv;
      for (int k = 0; k < s_pos2_step && e != nullptr; ++k) {
        e = std::strchr(e, ';') ? std::strchr(e, ';') + 1 : nullptr;
      }
      const char* at = e ? std::strchr(e, '@') : nullptr;
      bool now = false;
      if (at != nullptr) {
        if (std::strncmp(at + 1, "carry", 5) == 0) {
          now = s_carry_frames == 60;
        } else if (at[1] == '+') {
          now = s_frames == s_pos2_last + std::atoi(at + 2);
        } else {
          now = s_frames == std::atoi(at + 1);
        }
      }
      cXyz p;
      f32 yaw = -1.0f;
      if (now && std::sscanf(e, "%f,%f,%f,%f", &p.x, &p.y, &p.z, &yaw) >= 3) {
        g_body->current.pos = g_body->old.pos = p;
        alink->current.pos = alink->old.pos = p;
        g_body->mAcch.m_gnd.ClearPi();
        g_body->mAcch.ClrGroundHit();
        g_body->mAcch.m_ground_h = -G_CM3D_F_INF;
        if (yaw >= 0.0f) {
          g_body->shape_angle.y = g_body->current.angle.y =
              static_cast<s16>(yaw * 182.044f);
        }
        ::zm::Dev("lab: moved (POS2 #{}) to ({:.0f}, {:.0f}, {:.0f})",
                  s_pos2_step + 1, p.x, p.y, p.z);
        ++s_pos2_step;
        s_pos2_last = s_frames;
      }
    }
    // dev: ZM_DEV_NEAR=profile[,dist] - once, he is put in front of the nearest
    // actor of that profile (along its facing, default 120 away), facing it:
    // doors, chests, NPCs, signs for interaction tests
    static fpc_ProcID s_near = fpcM_ERROR_PROCESS_ID_e;
    if (const char* nv = std::getenv("ZM_DEV_NEAR");
        nv && s_near == fpcM_ERROR_PROCESS_ID_e && s_frames > 40) {
      s_near = g_owner;
      // ZM_DEV_NEAR=profile[,dist[,skip]]: skip = how many nearer ones of that
      // profile to pass over
      struct Find {
        s16 name;
        cXyz from;
        fopAc_ac_c* list[16];
        f32 d[16];
        int n;
      } find{static_cast<s16>(std::strtol(nv, nullptr, 0)),
             g_body->current.pos,
             {},
             {},
             0};
      f32 dist = 120.0f;
      int skip = 0;
      if (const char* c = std::strchr(nv, ',')) {
        dist = static_cast<f32>(std::atof(c + 1));
        if (const char* c2 = std::strchr(c + 1, ',')) {
          skip = std::atoi(c2 + 1);
        }
      }
      ::fopAcIt_Judge(
          [](void* ac, void* data) -> void* {
            Find* f = reinterpret_cast<Find*>(data);
            fopAc_ac_c* a = reinterpret_cast<fopAc_ac_c*>(ac);
            if (fopAcM_GetName(a) == f->name && f->n < 16) {
              f->list[f->n] = a;
              f->d[f->n++] = a->current.pos.abs2(f->from);
            }
            return nullptr;
          },
          &find);
      for (int i = 0; i < find.n; ++i) {  // nearest first
        for (int j = i + 1; j < find.n; ++j) {
          if (find.d[j] < find.d[i]) {
            std::swap(find.d[i], find.d[j]);
            std::swap(find.list[i], find.list[j]);
          }
        }
      }
      struct {
        fopAc_ac_c* best;
      } pick{skip < find.n ? find.list[skip] : nullptr};
      struct {
        s16 name;
        fopAc_ac_c* best;
      } find2{find.name, pick.best};
      auto& find_out = find2;
      if (find_out.best != nullptr) {
        const s16 ang = find_out.best->shape_angle.y;
        cXyz p(find_out.best->current.pos.x + dist * cM_ssin(ang),
               find_out.best->current.pos.y + 20.0f,
               find_out.best->current.pos.z + dist * cM_scos(ang));
        g_body->current.pos = g_body->old.pos = p;
        alink->current.pos = alink->old.pos = p;
        g_body->mAcch.m_gnd.ClearPi();
        g_body->mAcch.ClrGroundHit();
        g_body->mAcch.m_ground_h = -G_CM3D_F_INF;
        g_body->shape_angle.y = g_body->current.angle.y =
            static_cast<s16>(ang + 0x8000);
        ::zm::Dev(
            "lab: put in front of profile {:#x} at ({:.0f}, {:.0f}, {:.0f}) facing {:#x}",
            static_cast<int>(find.name), find_out.best->current.pos.x,
            find_out.best->current.pos.y, find_out.best->current.pos.z,
            static_cast<u16>(ang));
      } else {
        ::zm::Dev("lab: no actor of profile {:#x}",
                  static_cast<int>(find.name));
      }
    }
  }
  g_body->old = g_body->current;
  // once: WW's particle control, with common.jpc from the HD dump
  WwParticlesInit();
  // last frame's hits (TP's collision runs after the actors)
  WwHitMarks(g_body);
  if (g_body->mCyl.ChkTgHit()) {
    // dev: what hits his body, and whether his shield took it (shield stage)
    const ::fopAc_ac_c* a = g_body->mCyl.GetTgHitAc();
    ::zm::Dev(
        "WW Link body hit by {} proc {} guard {} shield {} front {} | shield hit {} atp {} life {}",
        a ? static_cast<int>(fopAcM_GetProfName(a)) : -1,
        static_cast<int>(g_body->mCurProc),
        static_cast<int>(g_body->checkPlayerGuard()),
        static_cast<int>(g_body->mCyl.ChkTgShield()),
        static_cast<int>(g_body->mCyl.ChkTgShieldFrontRange()),
        static_cast<int>(g_body->mCyl.ChkTgShieldHit()),
        static_cast<int>(g_body->mCyl.GetTgHitObj()
                             ? g_body->mCyl.GetTgHitObj()->GetAtAtp()
                             : -1),
        static_cast<int>(::dComIfGs_getLife()));
  }
  const auto t_exec = std::chrono::steady_clock::now();  // dev: slow frames
  // caught by TP's force grab (hookshot catch): over his head
  ww::ZmGrabExecute(g_body);
  // dev: ZM_DEV_STALLDUMP dumps long stalls (dev_tools/stall_watchdog.cc)
  DevStallBegin();
  ww::ZmBoardPre(g_body);   // back from TP's ice leaf (snowboard.inc)
  ww::ZmTpRollPre(g_body);  // a TP actor made his roll crash (roll_rules.inc)
  // TP's event over: no longer its stand-in (switch_monkey_chain.inc)
  ww::ZmPuppetLeave(g_body);
  // clear any cutscene / sumo pri face (cutscene_faces.inc)
  ww::ZmCsFaceOff(g_body);
  ww::ZmRollJumpPre(g_body);     // TP's Goron launch (cannons.inc)
  ww::ZmThrowDamagePre(g_body);  // TP's throw damage (throw_damage.inc)
  // TP's pressed damage (the Deku Toad lands on him: pressed_damage.inc)
  ww::ZmPressedPre(g_body);
  ww::ZmBootsWaterPre(g_body);  // TP's Iron Boots under water: its gravity
  ww::ZmMagnePull(g_body);      // TP's electromagnets: pulled up, not hit
  // the enemy being parried can't hit him (parry.inc)
  ww::ZmParryGuard(g_body);
  // fire on his wooden shield catches it (TP, wooden_shields.inc)
  ww::ZmTpshieldPre(g_body);
  ww::ZmPushpullKeep(g_body);  // TP's turning switches keep his push going
  // TP took his sword (Talo, day 3): not in his hand (sword_taken_away.inc)
  ww::ZmSwordTaken(g_body);
  // TP's crawl holes: no wall collision at a hole's mouth (crawl_holes.inc)
  ww::ZmCrawlHoleCollision(g_body);
  ww::ZmCuccoGlidePre(g_body);  // TP's cucco glide ends with the jump
  g_body->execute();
  WwSwordAtType(g_body);  // TP's Master Sword hit type
  DevStallEnd();
  // hanging from a TP hang switch: held at the bar
  ww::ZmSwitchHangHold(g_body);
  ww::ZmHookSideUpdate(g_body);  // the Double Clawshot's firing hand
  // an item taken off X / Y in TP's item wheel goes (TP)
  ww::ZmItemUnsetCheck(g_body);
  // TP's Lantern: placed, its flame, oil and light
  ww::ZmLanternFrame(g_body);
  ww::ZmRodFrame(g_body);     // TP's Fishing Rod: TP's rod flags, his hold pose
  ww::ZmSpinnerHold(g_body);  // TP's Spinner: on it
  ww::ZmBoardFrame(g_body);   // TP's roll crash flag (the ice leaf's tree...)
  // TP Link's proc says "front roll" while he rolls (roll_rules.inc)
  ww::ZmTpRollFrame(g_body);
  ww::ZmSandFrame(g_body);      // TP's quicksand
  ww::ZmIronballFrame(g_body);  // TP's Ball and Chain
  ww::ZmCrodFrame(g_body);      // TP's Dominion Rod
  // TP's moving BG his hookshot is stuck in (cannons.inc)
  ww::ZmHookBgCarryFrame(g_body, false);
  // TP's actors his hookshot holds / he hangs on (hookshot_on_actors.inc)
  ww::ZmHookActorFrame(g_body, false);
  // TP's chain switches: off the chain once he leaves the hold
  ww::ZmSwchainFrame(g_body);
  // TP's Iron Boots under water: sink, float, air
  ww::ZmBootsWaterFrame(g_body);
  // TP's freezing: frozen look (freeze_and_burn.inc)
  ww::ZmFreezeFrame(g_body);
  // Snowpeak's freezing water: TP's freeze return
  ww::ZmFreezeWaterCheck(g_body);
  // TP's call grass / hawk / cradle (call_grass.inc)
  ww::ZmWhistleTrace(g_body);
  // dev: ZM_DEV_TAKT=1 puts WW's baton (Wind Waker) in his hand while he stands
  // (pose comparisons)
  if (static const bool kDevTaktOn = std::getenv("ZM_DEV_TAKT") != nullptr;
      kDevTaktOn && g_body->mCurProc == ww::daPy_lk_c::daPyProc_WAIT_e &&
      g_body->mEquipItem != ww::dItemNo_WIND_WAKER_e) {
    // (WW setTactModel, whose d_a_player_tact.inc is stubbed out here)
    g_body->deleteEquipItem(FALSE);
    g_body->mEquipItem = ww::dItemNo_WIND_WAKER_e;
    JKRHeap* old_heap = g_body->setItemHeap();
    g_body->initModel(&g_body->mpEquipItemModel, ww::dRes_INDEX_LINK_BDL_TAKT_e,
                      0x37221222);
    mDoExt_setCurrentHeap(old_heap);
    J3DModelData* td = g_body->mpEquipItemModel
                           ? g_body->mpEquipItemModel->getModelData()
                           : nullptr;
    if (td && g_body->mpEquipItemBrk && std::getenv("ZM_DEV_TAKTNOBRK")) {
      td->removeTevRegAnimator(g_body->mpEquipItemBrk);
    }
    ::zm::Dev("dev: baton in hand (model {} mats {} joints {} brk {})",
              reinterpret_cast<const void*>(g_body->mpEquipItemModel),
              td ? static_cast<int>(td->getMaterialNum()) : -1,
              td ? static_cast<int>(td->getJointNum()) : -1,
              reinterpret_cast<const void*>(g_body->mpEquipItemBrk));
  }
  // dev: ZM_DEV_ANIMFULL=hex,hex,... (WW daPy_ANM ids, full body) - each held 3
  // s while he stands, frozen at frame ZM_DEV_ANIMFRAME (default 6), logged as
  // "dev full anim: id" (pose comparisons)
  if (static const char* s_full = std::getenv("ZM_DEV_ANIMFULL");
      s_full && (g_body->mCurProc == ww::daPy_lk_c::daPyProc_WAIT_e ||
                 g_body->mCurProc == ww::daPy_lk_c::daPyProc_ZM_DEV_POSE_e)) {
    static std::vector<int> s_ids = [] {
      std::vector<int> v;
      for (const char* p = s_full; *p;) {
        v.push_back(
            static_cast<int>(std::strtol(p, const_cast<char**>(&p), 16)));
        while (*p == ',') {
          ++p;
        }
      }
      return v;
    }();
    static size_t s_i = 0;
    static int s_left = 0, s_cur = -1;
    static u16 s_idx = 0xFFFF;
    if (!s_ids.empty() && --s_left <= 0) {
      s_cur = s_ids[s_i++ % s_ids.size()];
      s_left = 90;
      s_idx = 0xFFFF;
      ::zm::Dev("dev full anim: {:#x}", s_cur);
    }
    if (s_cur >= 0 && s_idx == 0xFFFF) {
      g_body->procZmDevPose_init(s_cur);
      s_idx = 0;
    }
  }
  // dev: ZM_DEV_ANIM=name,name,... (LkAnm bck names, lowercase) plays each on
  // his upper body in turn while he stands still, twice through or 3 s, logged
  // as "dev anim: name" (pose comparisons)
  if (static const char* s_anims = std::getenv("ZM_DEV_ANIM");
      s_anims && g_body->mCurProc == ww::daPy_lk_c::daPyProc_WAIT_e) {
    static std::vector<std::string> s_list = [] {
      std::vector<std::string> v;
      std::string cur;
      for (const char* p = s_anims;; ++p) {
        if (*p == ',' || *p == 0) {
          if (!cur.empty()) {
            v.push_back(cur);
          }
          cur.clear();
          if (*p == 0) {
            break;
          }
        } else {
          cur += *p;
        }
      }
      return v;
    }();
    static size_t s_i = 0;
    static int s_left = 0;
    if (!s_list.empty() && --s_left <= 0) {
      const std::string& name = s_list[s_i++ % s_list.size()];
      const int idx = ::zm::WwResLkanmBck(name.c_str());
      if (idx >= 0) {
        g_body->setActAnimeUpper(static_cast<u16>(idx),
                                 ww::daPy_lk_c::UPPER_MOVE2_e, 1.0f, 0.0f, -1,
                                 3.0f);
        const f32 len =
            g_body->mFrameCtrlUpper[ww::daPy_lk_c::UPPER_MOVE2_e].getEnd();
        s_left = std::max(90, static_cast<int>(len * 2.0f));
        ::zm::Dev("dev anim: {} ({} frames)", name, static_cast<int>(len));
      } else {
        s_left = 1;
        ::zm::Dev("dev anim: {} not found", name);
      }
    }
  }
  // standing on a TP collision object: tell it TP Link rides it, every frame
  // (TP's ground check calls it whenever it lifts TP Link back onto the floor -
  // every frame, gravity pulls him in; WW Link rests on the floor, so it never
  // did: TP's Iron Boots switches stayed up, user)
  if (g_body->mAcch.ChkGroundHit() &&
      ::dComIfG_Bgsp().ChkPolySafe(g_body->mAcch.m_gnd)) {
    ::dComIfG_Bgsp().RideCallBack(g_body->mAcch.m_gnd, alink);
  }
  // dev: ZM_DEV_HOLDBOTTLE = a TP bottle item (hex) held in his hand while he
  // stands (its look up close)
  static const int kHoldBottle = [] {
    const char* v = std::getenv("ZM_DEV_HOLDBOTTLE");
    return v ? static_cast<int>(std::strtol(v, nullptr, 16)) : 0;
  }();
  if (kHoldBottle && g_body->mEquipItem == ww::daPy_lk_c::daPyItem_NONE_e &&
      g_body->mCurProc == ww::daPy_lk_c::daPyProc_WAIT_e) {
    ww::ZmBottleSet(g_body, static_cast<u16>(kHoldBottle));
  }
  {  // dev: his water state (swimming)
    static int s_wtr = -1;
    const int wtr = static_cast<int>(g_body->mAcch.ChkWaterHit()) |
                    (static_cast<int>(g_body->mAcch.ChkWaterIn()) << 1) |
                    (static_cast<int>(g_body->checkNoResetFlg0(
                         ww::daPy_lk_c::daPyFlg0_UNK80))
                     << 2);
    static int s_tick = 0;
    if (wtr != s_wtr || (wtr != 0 && (s_tick++ % 30) == 0)) {
      s_wtr = wtr;
      ::zm::Dev(
          "water: hit {} in {} flag80 {} water y {:.0f} pos y {:.0f} ground {:.0f} ground code {} proc {} no-control {}",
          wtr & 1, (wtr >> 1) & 1, (wtr >> 2) & 1, g_body->mWaterY,
          g_body->current.pos.y, g_body->mAcch.GetGroundH(),
          static_cast<int>(g_body->m3580), static_cast<int>(g_body->mCurProc),
          static_cast<int>(g_body->checkNoControll()));
    }
  }
  // dev: floor heights around a point (x,z,yTop)
  if (const char* pv = std::getenv("ZM_DEV_PROBE"); pv) {
    static bool s_probed = false;
    f32 px, pz, top;
    if (!s_probed && std::sscanf(pv, "%f,%f,%f", &px, &pz, &top) == 3) {
      s_probed = true;
      for (int r = 100; r <= 700; r += 100) {
        for (int k = 0; k < 16; ++k) {
          const s16 ang = static_cast<s16>(k * 0x1000);
          cXyz at(px + r * cM_ssin(ang), top, pz + r * cM_scos(ang));
          dBgS_ObjGndChk gc;
          gc.SetPos(&at);
          const f32 gy = ::dComIfG_Bgsp().GroundCross(&gc);
          if (gy > top - 900.0f) {
            ::zm::Dev("probe: ({:.0f}, {:.0f}) floor {:.0f}", at.x, at.z, gy);
          }
        }
      }
    }
  }
  WwLabEnemy(g_body, g_owner);  // lab only (ZM_DEV_BOKOBLIN)
  const double exec_ms = std::chrono::duration<double, std::milli>(
                             std::chrono::steady_clock::now() - t_exec)
                             .count();
  if (exec_ms > 15.0) {
    ::zm::Dev("SLOW: WW execute {:.1f} ms proc {}", exec_ms,
              static_cast<int>(g_body->mCurProc));
  }
  // his item actors (boomerang), after him as TP runs actors
  ww::ZmActorsExecute();
  // let down from a ceiling: the hookshot's chain up to the hook
  ww::ZmRoofChainHold(g_body);
  if (static const bool kDevSmokeSpawnOn =
          std::getenv("ZM_DEV_SMOKE_SPAWN") != nullptr;
      kDevSmokeSpawnOn) {
    // dev: the spin's toon smoke every 15 frames, 80 units to his side (smoke
    // draw debugging)
    static int s_tick = 0;
    if (s_tick++ % 15 == 0) {
      static cXyz s_pos;
      s_pos = g_body->current.pos;
      s_pos.x +=
          80.0f * cM_ssin(static_cast<s16>(g_body->shape_angle.y + 0x4000));
      s_pos.z +=
          80.0f * cM_scos(static_cast<s16>(g_body->shape_angle.y + 0x4000));
      dComIfGp_particle_setToonP1(
          0x201F /* ID_AK_JT_ROUNDATTACKSMOKE */, &s_pos, nullptr, nullptr,
          0xFF, &g_body->mSmokeEcallBack, -1, nullptr, nullptr, nullptr);
    }
  }
  WwParticlesCalc();
  WwEnemyHitWindowsFrame();
  if (g_lab_enemy != fpcM_ERROR_PROCESS_ID_e) {
    // dev: during swings, the sword colliders vs the lab enemy's action and
    // hurtboxes (missed hits)
    bool tg = false;
    const int act = WwDevEnemyState(g_lab_enemy, &tg);
    const int at = (g_body->mAtCps[0].ChkAtSet() ? 1 : 0) |
                   (g_body->mAtCps[1].ChkAtSet() ? 2 : 0) |
                   (g_body->mAtCps[2].ChkAtSet() ? 4 : 0) |
                   (g_body->mAtCyl.ChkAtSet() ? 8 : 0);
    static int s_state = -1;
    const int state = static_cast<int>(g_body->mCurProc) << 16 | at << 8 |
                      (act & 0x7F) << 1 | (tg ? 1 : 0);
    if (state != s_state && (at || s_state >> 8 & 0xFF)) {
      const cXyz* tip = &g_body->mSwordTopPos;
      const ::fopAc_ac_c* e = ::fopAcM_SearchByID(g_lab_enemy);
      ::zm::Dev(
          "swing: proc {} at {:#x} | enemy action {} hurtbox {} dist {:.0f}",
          static_cast<int>(g_body->mCurProc), at, act, tg ? "on" : "OFF",
          e ? (e->current.pos - *tip).abs() : -1.0f);
    }
    s_state = state;
  }
  if (g_gale_keese != fpcM_ERROR_PROCESS_ID_e) {
    // dev: the gallery Keese against the thrown boomerang (TP e_ba_wind rides
    // it: pos = boomerang + offset)
    static cXyz s_last;
    static int s_tick = 0;
    if (const ::fopAc_ac_c* k = ::fopAcM_SearchByID(g_gale_keese)) {
      const ::fopAc_ac_c* boom = ::fopAcM_SearchByName(fpcNm_BOOMERANG_e);
      // e_ba_class mAction
      const s16 action =
          *reinterpret_cast<const s16*>(reinterpret_cast<const u8*>(k) + 0x672);
      // mMode
      const s16 mode =
          *reinterpret_cast<const s16*>(reinterpret_cast<const u8*>(k) + 0x674);
      if ((k->current.pos - s_last).abs() > 60.0f || ++s_tick % 15 == 0) {
        ::zm::Dev(
            "keese: action {} mode {} pos ({:.0f}, {:.0f}, {:.0f}) speed ({:.0f}, {:.0f}, {:.0f}) | boomerang {} param {} pos ({:.0f}, {:.0f}, {:.0f})",
            static_cast<int>(action), static_cast<int>(mode), k->current.pos.x,
            k->current.pos.y, k->current.pos.z, k->speed.x, k->speed.y,
            k->speed.z, boom ? static_cast<int>(fopAcM_GetID(boom)) : -1,
            boom ? static_cast<int>(fopAcM_GetParam(boom)) : -1,
            boom ? boom->current.pos.x : 0.0f,
            boom ? boom->current.pos.y : 0.0f,
            boom ? boom->current.pos.z : 0.0f);
      }
      s_last = k->current.pos;
    }
  }
  // dev: ledges he walks into (climb-up checks)
  if (g_body->mAcch.ChkWallHit()) {
    static int s_last_wall = -1;
    const int wc = ::dComIfG_Bgsp().GetWallCode(g_body->mLinkLinChk);
    const int key = static_cast<int>(g_body->mFrontWallType) << 8 | (wc & 0xFF);
    if (key != s_last_wall) {
      // the ledge's top: ground 60 ahead, from 400 above
      dBgS_ObjGndChk gc;
      cXyz top(g_body->current.pos.x + 60.0f * cM_ssin(g_body->shape_angle.y),
               g_body->current.pos.y + 400.0f,
               g_body->current.pos.z + 60.0f * cM_scos(g_body->shape_angle.y));
      gc.SetPos(&top);
      const f32 gy = ::dComIfG_Bgsp().GroundCross(&gc);
      ::zm::Dev(
          "wall: type {} code {} ledge top {:.0f} above him proc {} item {}",
          static_cast<int>(g_body->mFrontWallType), wc,
          gy - g_body->current.pos.y, static_cast<int>(g_body->mCurProc),
          static_cast<int>(g_body->mEquipItem));
      s_last_wall = key;
    }
  }
  if (g_body->mEquipItem == ww::dItemNo_HOOKSHOT_e &&
      ww::dComIfGp_checkPlayerStatus0(0, ww::daPyStts0_HOOKSHOT_AIM_e)) {
    // dev: what his hookshot sight's line hits (lock = it would stick there)
    static int s_last_key = -1;
    ::dBgS& bg = ::dComIfG_Bgsp();
    const fopAc_ac_c* hit_ac = bg.GetActorPointer(g_body->mRopeLinChk);
    const int hs = bg.ChkPolyHSStick(g_body->mRopeLinChk) ? 1 : 0;
    dBgW_Base* bgw = bg.GetBgWBasePointer(g_body->mRopeLinChk);
    const int pp = (bgw && bgw->ChkPushPullOk()) ? 1 : 0;
    const int lock = g_body->mSightPacket.getLockFlg() ? 1 : 0;
    const int key =
        (hit_ac
             ? static_cast<int>(fopAcM_GetName(const_cast<fopAc_ac_c*>(hit_ac)))
             : 0xFFFF)
            << 4 |
        hs << 2 | pp << 1 | lock;
    if (key != s_last_key) {
      ::zm::Dev("hook sight: hit actor {} hsStick {} pushPull {} lock {}",
                hit_ac ? static_cast<int>(
                             fopAcM_GetName(const_cast<fopAc_ac_c*>(hit_ac)))
                       : -1,
                hs, pp, lock);
      s_last_key = key;
    }
  }
  static int s_last_proc = -1;
  if (static_cast<int>(g_body->mCurProc) != s_last_proc) {
    // dev: which moves he goes through (slopes / ledges)
    // (pos + facing in degrees: a ZM_DEV_POS lab spot is read off where he
    // stops)
    ::zm::Dev(
        "WW Link proc {} -> {} at y {:.1f} wall type {} speedF {:.1f} pos {:.0f},{:.0f},{:.0f},{:.0f}",
        s_last_proc, static_cast<int>(g_body->mCurProc), g_body->current.pos.y,
        static_cast<int>(g_body->mFrontWallType), g_body->speedF,
        g_body->current.pos.x, g_body->current.pos.y, g_body->current.pos.z,
        static_cast<f32>(static_cast<u16>(g_body->shape_angle.y)) / 182.044f);
    s_last_proc = static_cast<int>(g_body->mCurProc);
  }
  static int s_last_cut = 0;
  if (static_cast<int>(g_body->m34C4) != s_last_cut) {
    // dev: sword combo count (WW adds 2 when hit 2 or 3 connects) and which AT
    // collider hit
    ::zm::Dev("WW Link cut count {} -> {} proc {} at hit {}{}{}", s_last_cut,
              static_cast<int>(g_body->m34C4),
              static_cast<int>(g_body->mCurProc),
              static_cast<int>(g_body->mAtCps[0].ChkAtHit() != 0),
              static_cast<int>(g_body->mAtCps[1].ChkAtHit() != 0),
              static_cast<int>(g_body->mAtCps[2].ChkAtHit() != 0));
    s_last_cut = static_cast<int>(g_body->m34C4);
  }
  GuardAnimRates();
  WwSwitchHangCheck(g_body);  // TP's jump-grab hang switches
  CopyPose(alink, g_body);
  // on a magnet TP keeps his local facing apart (field_0x3118) and gives TP's
  // code - its camera (magneCamera, MagneRoof / MagneWall styles) - his facing
  // as seen in the world (end of its execute: getMagneBootsLocalAngleY),
  // flipped on a ceiling (user: the camera went wrong when he flipped)
  if (ww::ZmMagneOn()) {
    alink->field_0x3118 = g_body->shape_angle.y;
    alink->shape_angle.y =
        alink->getMagneBootsLocalAngleY(g_body->shape_angle.y, 0);
  }
  // on TP's monkey bars: TP's Link where TP keeps it
  ww::ZmMonkeyBarsTpPos(alink, g_body);
  // TP's actors read TP Link's Clawshot state
  WwHookshotToTp(alink, g_body);
  // TP's actors read the swing from TP Link's cut type (daPy_py_c::getCutType:
  // signs split along it, enemies pick their hit reaction); only TP's own sword
  // code sets it (sheets/cut_types.json)
  alink->mCutType = ::daPy_py_c::CUT_TYPE_NONE;
  for (const auto* row : ::zm::sheets::kCut_typesAll) {
    if (static_cast<int>(g_body->mCurProc) == row->ww_proc_enum) {
      alink->mCutType = static_cast<u8>(row->tp_cut_type_enum);
      break;
    }
  }
  // a parry's TP cut type per enemy (parry.inc)
  ww::ZmParryCutType(alink, g_body);
  // TP's swing count (ending_blow.inc)
  alink->mComboCutCount = ww::ZmTpCutCount(g_body, alink->mCutType);
  FootDust(alink);
  alink->attention_info.position = g_body->attention_info.position;
  if (ww::ZmMagneOn()) {
    // his attention point (the camera's centre) along his up on the surface (TP
    // setAttentionPos: concatMagneBootMtx), not 92.5 world-up - inside the
    // ceiling
    const cXyz rel = g_body->attention_info.position - g_body->current.pos;
    alink->attention_info.position =
        g_body->current.pos + alink->mMagneBootsTopVec * rel.y;
  }
  // sunk in TP's sand (quicksand.inc): TP's camera centres on this point and
  // keeps chasing it down once the sand swallows him; TP Link's never goes
  // lower than 30 over his feet (setAttentionPos: base + 150, the base sunk at
  // most 120). His (92.5 over his model's base) went ~12 lower, the swallow
  // camera's centre then crossed the sand surface and its eye was pulled down
  // into the sand (black). TP's floor for it.
  if (ww::ZmSandSink() < -15.0f) {
    alink->attention_info.position.y = std::max(
        alink->attention_info.position.y, g_body->current.pos.y + 30.0f);
  }
  alink->eyePos = g_body->eyePos;
  // TP's events start only when both sides allow them
  // (dEvt_control_c::commonCheck): TP Link's own condition, which TP's execute
  // sets each frame (d_a_alink.cpp: on walkable ground and not flying - doors,
  // chests' item get, talk; swimming - talk), from his WW state (doors, chests,
  // NPCs, signs) (TP: not in MODE_PLAYER_FLY - climbing, hanging, ladders and
  // ropes are "flying" to TP; a talk started as he topped out of a climb ran
  // before Jaggle stood up and never went on)
  if (!g_body->checkModeFlg(ww::daPy_lk_c::ModeFlg_MIDAIR) &&
      g_body->mAcch.ChkGroundHit() &&
      !g_body->checkModeFlg(
          ww::daPy_lk_c::ModeFlg_SWIM | ww::daPy_lk_c::ModeFlg_HANG |
          ww::daPy_lk_c::ModeFlg_CLIMB | ww::daPy_lk_c::ModeFlg_LADDER |
          ww::daPy_lk_c::ModeFlg_ROPE)) {
    cM3dGPla tri;
    if (dComIfG_Bgsp().GetTriPla(g_body->mAcch.m_gnd, &tri) &&
        cBgW_CheckBGround(tri.mNormal.y)) {
      alink->eventInfo.onCondition(dEvtCnd_40_e | dEvtCnd_10_e |
                                   dEvtCnd_CANGETITEM_e | dEvtCnd_CANDOOR_e |
                                   dEvtCnd_CANTALK_e);
    }
  } else if (g_body->checkModeFlg(ww::daPy_lk_c::ModeFlg_SWIM)) {
    alink->eventInfo.onCondition(dEvtCnd_CANTALK_e);
  }
  ww::ZmMidnaTick(alink);  // TP's Midna call delay (midna_call.inc)
  // TP's climb top-out (d_a_alink_hang.inc: checkClimbGround ->
  // RFLG0_CLIMB_END_HANG + procHangClimbInit, in MODE_CLIMB): actors read it on
  // TP Link that frame (Jaggle on Ordon's hill stands up for his NEED_YOUR_HELP
  // talk - without it he stayed crouched and the event never went on). His WW
  // wall climb topping out into his hang climb is the same moment; a reset
  // flag, so ours to clear the next frame.
  {
    static int s_prev_proc = -1;
    static bool s_climb_end = false;
    if (s_climb_end) {
      alink->offResetFlg0(daPy_py_c::RFLG0_CLIMB_END_HANG);
      alink->offModeFlg(daAlink_c::MODE_CLIMB);
      s_climb_end = false;
    }
    const int proc = static_cast<int>(g_body->mCurProc);
    if (proc == ww::daPy_lk_c::daPyProc_HANG_CLIMB_e &&
        (s_prev_proc == ww::daPy_lk_c::daPyProc_CLIMB_MOVE_UP_DOWN_e ||
         s_prev_proc == ww::daPy_lk_c::daPyProc_CLIMB_UP_START_e)) {
      alink->onResetFlg0(daPy_py_c::RFLG0_CLIMB_END_HANG);
      alink->onModeFlg(daAlink_c::MODE_CLIMB);
      s_climb_end = true;
      ::zm::Dev(
          "climb top-out: TP climb end hang mirrored at ({:.0f}, {:.0f}, {:.0f})",
          g_body->current.pos.x, g_body->current.pos.y, g_body->current.pos.z);
    }
    s_prev_proc = proc;
  }
  // Room / scene exits (user: he couldn't go from room to room): TP's exit
  // areas (daScex_c) only tell TP Link (onSceneChangeArea: mExitID), and exit
  // floors carry an exit id; TP's execute then runs checkSceneChange with its
  // ground and clears the area exit. His ground and speed go to TP Link for
  // TP's own checkSceneChange (its exit walk then plays through the event
  // handoff).
  {
    const bool gnd = g_body->mAcch.ChkGroundHit();
    alink->mLinkAcch.m_gnd.SetPolyInfo(g_body->mAcch.m_gnd);
    if (gnd) {
      alink->mLinkAcch.SetGroundHit();
    } else {
      alink->mLinkAcch.ClrGroundHit();
    }
    alink->mGroundCode =
        gnd ? dComIfG_Bgsp().GetGroundCode(g_body->mAcch.m_gnd) : -1;
    alink->mNormalSpeed = g_body->mNormalSpeed;
    if (!alink->checkRestartRoom() && !alink->checkDeadHP()) {
      const int exit_id =
          gnd ? dComIfG_Bgsp().GetExitId(g_body->mAcch.m_gnd) : 0x3F;
      // (jump / fall exits, mExitID | 0x8000, go while TP Link's mode is
      // midair: TP mode 2)
      const bool air = g_body->checkModeFlg(ww::daPy_lk_c::ModeFlg_MIDAIR) &&
                       !alink->checkModeFlg(2);
      if (air) {
        alink->onModeFlg(2);
      }
      if ((exit_id != 0x3F || alink->mExitID != 0x3F) &&
          alink->checkSceneChange(exit_id)) {
        ::zm::Dev("scene change: exit {:#x} (area {:#x}) from room {}", exit_id,
                  static_cast<int>(alink->mExitID),
                  static_cast<int>(fopAcM_GetRoomNo(alink)));
      }
      if (air) {
        alink->offModeFlg(2);
      }
    }
    alink->mExitID = 0x3F;
    alink->mpScnChg = nullptr;
  }
  // TP's body-part positions (daAlink_c::setBodyPartPos, in TP's execute, which
  // doesn't run for him): its camera aims around the subject eye and frames his
  // head; stale, they stayed where TP Link was.
  *alink->getSubjectEyePos() = WwAimCameraEye(g_body);
  alink->field_0x34e0 = g_body->eyePos;  // head center
  alink->mHeadTopPos = g_body->mHeadTopPos;
  // his Iron Boots as TP's (user): TP's heavy switches, Goron sumo, pushers and
  // wind read TP Link's boots flag (daPy_py_c::checkEquipHeavyBoots /
  // getHeavyStateAndBoots)
  if (g_body->checkEquipHeavyBoots()) {
    alink->onNoResetFlg0(::daPy_py_c::FLG0_EQUIP_HVY_BOOTS);
  } else {
    alink->offNoResetFlg0(::daPy_py_c::FLG0_EQUIP_HVY_BOOTS);
  }
  alink->mLeftHandPos = g_body->mLeftHandPos;
  alink->mRightHandPos = g_body->mRightHandPos;
  // TP's item-aim camera follows Link's aim angles
  // (daAlink_c::getCameraAngleX/Y)
  alink->field_0x310a = g_body->mBodyAngle.x;
  alink->field_0x310c = g_body->shape_angle.y;
  // (his telescope view: TP's Hawkeye pitch, telescope.cc)
  TelescopeCamX(&alink->field_0x310a);
  // (critic r2) whatever ended his telescope view (B / A / X, a hit, an
  // event...): he holds nothing after it (no "Put away")
  {
    static int s_last_proc = -1;
    if (s_last_proc == ww::daPy_lk_c::daPyProc_SCOPE_e &&
        g_body->mCurProc != ww::daPy_lk_c::daPyProc_SCOPE_e &&
        g_body->mEquipItem == ww::dItemNo_TELESCOPE_e) {
      g_body->deleteEquipItem(FALSE);
      ::zm::Dev("telescope: put away after the view (proc {})",
                static_cast<int>(g_body->mCurProc));
    }
    s_last_proc = g_body->mCurProc;
  }
  ww::ZmBoardHandoff(alink);  // his hop onto TP's ice leaf (snowboard.inc)
  ww::ZmHorseHandoff(alink);  // TP's mount start kept (epona.inc)
  const char* why = nullptr;
  if (WwTakeHandoffRequest(&why)) {
    mods::log::info("WW Link hands over to TP: {}", why ? why : "");
    ::zm::Dev(
        "WW Link hands over to TP: {} (proc {} ground code {} water y {:.0f} pos y {:.0f})",
        why ? why : "", static_cast<int>(g_body->mCurProc),
        static_cast<int>(g_body->m3580), g_body->mWaterY,
        g_body->current.pos.y);
    return false;
  }
  return true;
}

// TP's event ran Link this frame (tp_player_hooks.cc): WW Link is drawn in TP
// Link's place, following him with his own animations (event_puppet.inc).
// False: no body yet.
bool WwBodyPuppet(daAlink_c* alink) {
  // (lab ZM_DEV_TPLINK=1, TP's own Link for references: TP Link drawn in events
  // too)
  static const bool kDevTpLinkOn = [] {
    const char* v = std::getenv("ZM_DEV_TPLINK");
    return v && *v == '1';
  }();
  if (kDevTpLinkOn) {
    return false;
  }
  // (a new scene's arrival event comes before he runs there: the old scene's
  // body - its collision gone with that scene - is replaced first, as
  // WwBodyCreate does once he runs)
  if (!WwBodyCreate(alink)) {
    return false;
  }
  static cXyz s_last = alink->current.pos;
  const f32 moved = std::sqrt(SQUARE(alink->current.pos.x - s_last.x) +
                              SQUARE(alink->current.pos.z - s_last.z));
  s_last = alink->current.pos;
  static int s_dead_entry_proc = -1;
  if (ww::ZmDeadSwimEntry(alink)) {
    if (static_cast<int>(alink->mProcID) != s_dead_entry_proc) {
      s_dead_entry_proc = static_cast<int>(alink->mProcID);
      ::zm::Dev(
          "dead: hold WW swim pose across TP entry proc {:#x} (y {:.1f} < water {:.1f})",
          s_dead_entry_proc, alink->current.pos.y, alink->mWaterY);
    }
    return true;
  }
  s_dead_entry_proc = -1;
  ww::ZmCannonEventTrace(alink);  // dev (cannons.inc)
  ww::ZmHookBgCarryFrame(g_body, true);
  ww::ZmHookActorFrame(g_body, true);
  // thrown out of TP's Goron catch: his own knock-back (goron_catch.inc)
  ww::ZmGoroncatchAfter(alink);
  // (a warp is no walk)
  ww::ZmPuppetFrame(g_body, alink, moved > 100.0f ? 0.0f : moved);
  ww::ZmWhistleTrace(g_body);  // (call_grass.inc)
  if (ww::ZmWhistlePuppetOn()) {
    // TP's whistle / hawk cameras (event camera 12, the hawk aim) frame TP
    // Link's head, eyes and attention point, set by TP's execute for TP Link's
    // height: his (shorter) instead, as he plays
    alink->attention_info.position = g_body->attention_info.position;
    alink->eyePos = g_body->eyePos;
    alink->field_0x34e0 = g_body->eyePos;
    alink->mHeadTopPos = g_body->mHeadTopPos;
    *alink->getSubjectEyePos() = WwAimCameraEye(g_body);
  }
  ww::WwFaceFrame(g_body);
  return true;
}

// TP's code ran Link this frame: the body follows so WW Link resumes from
// there.
void WwBodyFollow(daAlink_c* alink) {
  if (!g_body) {
    return;
  }
  if (ww::ZmDeadSwimEntry(alink)) {
    return;
  }
  // what he held is let go (TP's grab doesn't know it)
  ww::ZmGrabRelease(g_body);
  CopyPose(g_body, alink);
}

// TP's daAlink_c::setForceGrab while he is active
// (ww_link/moves/forced_grab.cc): he catches it (grab_and_lift.inc)
bool WwForceGrab(fopAc_ac_c* actor, int ignore_event, int from_hookshot) {
  return g_body != nullptr &&
         ww::ZmForceGrab(g_body, actor, ignore_event, from_hookshot);
}

// His boomerang's hit spark (its capsule's WW hit mark: dCcG_AtHitMark_Unk1 ->
// ID_AK_JN_OK) for a hit the gale's wind delivered
// (ww_link/ww_items/boomerang.cc: the capsule's own hit comes during the
// enemy's immunity after the wind's, so it shows none): at the enemy's eye,
// facing away from the boomerang
void WwBoomerangHitMark(fopAc_ac_c* enemy, const cXyz& from) {
  if (!enemy) {
    return;
  }
  cXyz pos = enemy->eyePos;
  cXyz vec = pos - from;
  if (cM3d_IsZero(VECMag(&vec))) {
    vec.set(0.0f, -1.0f, 0.0f);
  }
  VECNormalize(&vec, &vec);
  csXyz angle;
  cM3d_CalcVecZAngle(vec, &angle);
  ww::dComIfGp_particle_set(ww::dPa_name::ID_AK_JN_OK, &pos, &angle);
}

// His state for Wind Waker's lock-on camera (lock_on_camera.cc): not while
// he aims an item (WW's subject cameras: boomerang/hookshot aim, first-person
// bow) or an event runs
struct WwLockonPlayer {
  cXyz attn_pos;
  s16 yaw = 0;
  bool on_ground = true;
  bool wall_hide = false;
  bool charging = false;
  bool parry = false;  // (same layout as lock_on_camera.cc's)
  cXyz head, feet;
};
bool WwReadLockonPlayer(WwLockonPlayer* out) {
  ww::daPy_lk_c* b = g_body;
  if (!b || !WwLinkActive() || ::dComIfGp_event_runCheck() ||
      WwBowCameraActive()) {
    return false;
  }
  if (ww::dComIfGp_checkPlayerStatus0(
          0, ww::daPyStts0_BOOMERANG_AIM_e | ww::daPyStts0_HOOKSHOT_AIM_e)) {
    return false;
  }
  // on the Grappling Hook's rope (swing, hang, climb: status0 UNK800000) WW's
  // camera keeps its rope modes (0xC / 0x12), which tww d_camera.cpp nextMode
  // picks before any lock-on: L doesn't turn it into the lock-on camera (with L
  // held from the aim into the swing, the lock-on view chased him 600+ away and
  // circled round). (TP's attention ignores L under that status too:
  // dAttention_c::checkButton mask 0x36a02311.)
  //
  // dev: the old behaviour, for A/B
  static const bool kDevRopeLockCamOn =
      std::getenv("ZM_DEV_ROPELOCKCAM") != nullptr;
  if (!kDevRopeLockCamOn &&
      ww::dComIfGp_checkPlayerStatus0(0, ww::daPyStts0_UNK800000_e)) {
    return false;
  }
  if (b->checkPlayerNoDraw()) {
    return false;  // first person
  }
  out->attn_pos = b->attention_info.position;
  out->yaw = b->shape_angle.y;
  out->on_ground = b->mAcch.ChkGroundHit();
  out->wall_hide = ww::dComIfGp_checkPlayerStatus0(
                       0, ww::daPyStts0_UNK1_e | ww::daPyStts0_UNK20_e |
                              ww::daPyStts0_UNK40_e) != 0;
  out->charging =
      ww::dComIfGp_checkPlayerStatus1(0, ww::daPyStts1_UNK20000_e) != 0;
  // (parry.inc)
  out->parry = ww::dComIfGp_checkPlayerStatus0(
                   0, ww::daPyStts0_UNK400_e | ww::daPyStts0_UNK4_e |
                          ww::daPyStts0_UNK2_e) != 0;
  out->head = b->mHeadTopPos;
  out->feet = b->current.pos;
  return true;
}

// His bombs' WW look on TP's bomb actor (ww_link/ww_items/bombs.cc hooks ->
// bombs.inc)
bool WwBombIsHis(fopAc_ac_c* bomb) { return ww::ZmBombIsHis(bomb); }
bool WwBombIsHisPtr(const void* p) { return ww::ZmBombIsHisPtr(p); }
void WwBombDraw(fopAc_ac_c* bomb, MtxP tp_base_mtx, int frames_left) {
  ww::ZmBombDraw(bomb, tp_base_mtx, frames_left);
}
void WwBombFuse(fopAc_ac_c* bomb) { ww::ZmBombFuse(bomb); }
void WwBombExplode(fopAc_ac_c* bomb) { ww::ZmBombExplode(bomb); }
void WwBombForget(fopAc_ac_c* bomb) { ww::ZmBombForget(bomb); }

// Returns his cl model, or null with no body.
J3DModel* WwBodyModel() { return g_body ? g_body->mpCLModel : nullptr; }

// His item actors' HD models (converted from Wind Waker HD) need HD Link's toon
// lighting, as his body.
void WwDrawHdItem(J3DModel* model) {
  daAlink_c* link = static_cast<daAlink_c*>(WwTpActor(g_body));
  if (!link) {
    return;
  }
  // then drawn as his body's models are (entry only, as WW's entryDL)
  model->calc();
  g_hd_link.DrawModel(link, model, false);
}
// (his magic arrows' WW effect models: their brk / btk set)
void WwDrawHdEffect(J3DModel* model) {
  daAlink_c* link = static_cast<daAlink_c*>(WwTpActor(g_body));
  if (!link) {
    return;
  }
  model->calc();
  g_hd_link.DrawModel(link, model, false, false);
}
// A point within dist of the camera's eye (his first-person view: an effect
// there would fill it)
bool WwNearEye(const cXyz& p, f32 dist) {
  view_class* v = ::dComIfGd_getView();
  return v != nullptr && (v->lookat.eye - p).abs2() < dist * dist;
}
// One ice arrow crystal shard (gicer00, +-11 at scale 6.3-10.8): toon lit as WW
// lights it, not while the camera is in or within 260 of it (a hit in front of
// his first-person view filled the view with shards: arrows critic r1 / r2)
void WwDrawIceShard(J3DModel* model) {
  if (view_class* v = ::dComIfGd_getView()) {
    MtxP m = model->getBaseTRMtx();
    const cXyz c(m[0][3], m[1][3], m[2][3]);
    // (a margin: shards right before the eye fill the view)
    const f32 r = 13.0f * model->getBaseScale()->x + 260.0f;
    if ((v->lookat.eye - c).abs2() < r * r) {
      return;
    }
  }
  WwDrawHdItem(model);
}
// A magic arrow's aura (garwfi00 fire / garwfi01 ice / garwg00 light, type
// 1-3): a cone round the arrow, its tip at the model's origin, r ~42, 74-85
// back along -Z; outer shells (shapes 1, 3) and inner ones (0, 2). Drawn from
// both sides, not at all while the camera is inside it (his first-person bow
// view sits in it: WW's brk then fades its inside shells to ~0.1 and culls the
// outside ones from within, lighteff brk_play). Fire / ice: the outer flame
// shells only - their inner ones are HD's indirect-warped flame (zel_aFcolor00
// through zel_indwp_ia8_01, not rebuilt here), which unwarped ended in a
// straight bright cut across his face (arrows critic r1). Dev
// ZM_DEV_AURAHIDE=mask: shapes off.
void WwDrawArrowAura(J3DModel* model, int type) {
  if (view_class* v = ::dComIfGd_getView()) {
    Mtx inv;
    if (PSMTXInverse(model->getBaseTRMtx(), inv)) {
      cXyz e;
      PSMTXMultVec(inv, &v->lookat.eye, &e);
      const cXyz& sc = *model->getBaseScale();
      if (sc.x > 0.0f && sc.y > 0.0f && sc.z > 0.0f) {
        e.x /= sc.x;
        e.y /= sc.y;
        e.z /= sc.z;
        // (with a margin: his first-person eye behind the arrow)
        if (e.z > -170.0f && e.z < 20.0f &&
            e.x * e.x + e.y * e.y < 75.0f * 75.0f) {
          return;
        }
      }
    }
  }
  static const char* s_dev = std::getenv("ZM_DEV_AURAHIDE");
  const int hide = s_dev != nullptr           ? std::atoi(s_dev)
                   : (type == 1 || type == 2) ? 0x5
                                              : 0;
  J3DModelData* md = model->getModelData();
  for (u16 i = 0; i < md->getShapeNum(); ++i) {
    if (hide & (1 << i)) {
      md->getShapeNodePointer(i)->hide();
    } else {
      md->getShapeNodePointer(i)->show();
    }
  }
  WwDrawHdEffect(model);
}

// WW doesn't draw him in first person (checkPlayerNoDraw: the camera reached
// his eyes). (also through his telescope view: TP's Hawkeye cuts him out from
// its first frame until its camera has left his head)
bool WwBodyHidden() {
  return g_body && (g_body->checkPlayerNoDraw() || TelescopeHidesLink());
}
// his Skull Hammer smash is winding up (lab: ww_link/ww_items/skull_hammer.cc)
bool WwBodyHammerReady() {
  return g_body &&
         g_body->mCurProc == ww::daPy_lk_c::daPyProc_HAMMER_FRONT_SWING_READY_e;
}

// TP's item joints while he holds TP's rod (ww_link/tp_items/fishing_rod.cc)
bool WwRodItemMtx(bool right, Mtx out) {
  return g_body && ww::ZmRodItemMtx(g_body, right, out);
}
// TP's hawk on his left hand while he stands in for TP's hawk procs
// (ww_link/tp_items/fishing_rod.cc, call_grass.inc)
bool WwHawkHandMtx(Mtx out) {
  return g_body && ww::ZmWhistleHawkMtx(g_body, out);
}

cXyz WwHookMouth(ww::daPy_lk_c* b, int hand_jnt);  // below

// His own events (bottle use, bottles.inc): his to run, not handed to TP Link
// (tp_player_hooks.cc)
//
// (his bottles, a throw getting up, his hookshot fly into the Sky Cannon:
// cannons.inc; his Clawshot hang: hookshot_on_actors.inc; his shock:
// electric_damage.inc)
bool WwBodyOwnEvent() {
  return g_body &&
         (ww::ZmOwnEvent(g_body) || ww::ZmThrowOwnEvent(g_body) ||
          ww::ZmCannonHookFly(g_body) || ww::ZmHookHangOwnEvent(g_body) ||
          ww::ZmElecOwnEvent(g_body));
}
bool WwBodyOutOfAir() { return g_body && ww::ZmOutOfAir(); }
// TP's shock (electric_damage.inc): his death waits for its end; it is let go
// however it was cut short
bool WwBodyShockHoldsDeath() { return g_body && ww::ZmElecHoldsDeath(g_body); }
void WwBodyShockWatch(daAlink_c* link, bool ww_ran) {
  ww::ZmElecWatch(link, g_body, ww_ran);
}

// TP's Lantern (lantern.inc keeps its TP state on TP Link): drawn as TP
// Link's draw does (modelDraw: TP's lighting from his tevStr, which his body's
// draw just set; mirror entry), first person too (TP: no-draw flag =
// material/diff only)
void WwLanternDraw(daAlink_c* link) {
  // TP's reed (call_grass.inc)
  if (g_body && ww::ZmWhistleReedShown()) {
    link->modelDraw(link->mHeldItemModel, 0);
  }
  // TP's Ball and Chain (ball_and_chain.inc): its ball and chain as TP Link's
  // draw does
  if (g_body && ww::ZmIronballOut() && link->mHeldItemModel != nullptr) {
    link->modelDraw(link->mHeldItemModel, 0);
    if (link->mpHookChain != nullptr) {
      dComIfGd_getOpaListDark()->entryImm(link->mpHookChain, 0);
    }
  }
  // TP's larva / worm in his bottle (TP's draw too)
  if (g_body) {
    ww::ZmBottleInsectDraw(g_body);
  }
  if (link->mpKanteraModel == nullptr ||
      !link->checkNoResetFlg2(::daPy_py_c::FLG2_UNK_1)) {
    return;
  }
  const int no_draw = (g_body && g_body->checkPlayerNoDraw()) ? 1 : 0;
  link->modelDraw(link->mpKanteraModel, no_draw);
  link->preKandelaarDraw();
  link->modelDraw(link->mpKanteraGlowModel, no_draw);
}

// WW draw()'s translucent extras after the models: the sword swing blur
// (swoosh arc).
// Also his item actors, the held claw's chain, his aiming dot and his
// particles.
void WwBodyDrawEffects() {
  ww::ZmActorsDraw();  // his hookshot (no TP process draws it)
  ww::daPy_lk_c* b = g_body;
  if (!b) {
    return;
  }
  // the Double Clawshot's held claw: its chain from the holding hand's barrel
  cXyz hook;
  if (b->mpCLModel && ww::ZmHangHeldHook(b, &hook)) {
    ww::ZmHeldChainEntry(
        WwHookMouth(b, ww::g_zm_hook_right ? ww::CL_JNT_CL_LHANDA_e
                                           : ww::CL_JNT_CL_RHANDA_e),
        hook);
  }
  // dev: render-state checks
  static const bool kDevNoSightOn = std::getenv("ZM_DEV_NOSIGHT") != nullptr;
  // his aiming dot (WW's draw())
  if (b->mSightPacket.getDrawFlg() && !kDevNoSightOn) {
    b->mSightPacket.setSight();
  }
  if (b->mSwBlur.field_0x014 > 0) {
    ::dComIfGd_entryZSortXluList(&b->mSwBlur, b->mSwBlur.field_0x304[0]);
  }
  WwParticlesQueue(b->current.pos);
}

// TP's actors ask TP Link about his Clawshot (d_a_alink_hook.inc):
// getHookshotTopPos (the tip, which a pulled actor follows),
// checkHookshotReturnMode / ShootReturnMode (from mItemMode). Only TP's own
// Clawshot code sets those, so they're mirrored from his hookshot each frame (a
// Chu's core hooked by it let go at once: d_a_e_sm.cpp E_SM_C_Hook, user). WW
// hookshot mode -> TP mItemMode: wait -> none/ready, shot -> shoot (3), return
// -> return (6), pull (Link pulled to the target) -> fly (4).
void WwHookshotToTp(daAlink_c* alink, ww::daPy_lk_c* b) {
  auto* hs = b->mEquipItem == ww::dItemNo_HOOKSHOT_e
                 ? static_cast<ww::daHookshot_c*>(b->mActorKeepEquip.getActor())
                 : nullptr;
  if (!hs) {
    if (alink->mEquipItem == ::dItemNo_HOOKSHOT_e) {
      alink->mEquipItem = ::dItemNo_NONE_e;
      alink->mItemMode = 0;
    }
    return;
  }
  // a TP item still out (its actor) goes first
  ww::ZmTpItemClear(alink, ::dItemNo_HOOKSHOT_e);
  alink->mEquipItem = ::dItemNo_HOOKSHOT_e;
  // Mode_Wait, Mode_Shot, Mode_Return, Mode_Pull
  static const s16 kMode[4] = {1, 3, 6, 4};
  const u32 m = fopAcM_GetParam(hs);
  alink->mItemMode = m < 4 ? kMode[m] : 0;
  // (TP: flying to a hang actor)
  if (m == 3 && ww::ZmHookActorFlying()) {
    alink->mItemMode = 5;
  }
  alink->mHookshotTopPos = hs->current.pos;
}

// TP's jump-grab hang switches (Obj_SwHang types 0-2): grabbed when his hands
// come near the bar in mid-air (TP: his body's collision touching it,
// d_a_alink.cpp -> procRoofSwitchHangInit; WW's collision groups differ),
// within TP Link's reach (hookshot_hang.inc ZmSwitchHangNear); and the bars
// take his hookshot while he plays (ZmSwitchHangHookable).
void WwSwitchHangCheck(ww::daPy_lk_c* b) {
  ::fopAcM_Search(ww::ZmSwitchHangHookable, nullptr);
  // just let go of one: not until he lands
  if (ww::ZmSwitchHangLetGo(b->mAcch.ChkGroundHit())) {
    return;
  }
  if (!b->checkModeFlg(ww::daPy_lk_c::ModeFlg_MIDAIR) ||
      b->mCurProc == ww::daPy_lk_c::daPyProc_ZM_SWITCH_HANG_e ||
      b->mCurProc == ww::daPy_lk_c::daPyProc_HOOKSHOT_FLY_e ||
      b->mCurProc == ww::daPy_lk_c::daPyProc_ZM_HOOKSHOT_WALL_e ||
      b->mCurProc == ww::daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e) {
    return;
  }
  if (fopAc_ac_c* sw =
          ww::ZmSwitchHangNear(b->current.pos, b->old.pos, 70.0f)) {
    b->procZmSwitchHang_init(sw);
  }
}

// The Double Clawshot's held claw (hanging): its tip matrix at the hook, along
// the chain from `from` as tww turns a stuck hookshot's (ZmRoofChainHold:
// shape angles along the chain, YrotM -0x4000)
void WwHeldTipMtx(const cXyz& from, const cXyz& hook, Mtx out) {
  const cXyz d = hook - from;
  mDoMtx_stack_c::transS(hook);
  mDoMtx_stack_c::ZXYrotM(cM_atan2s(-d.y, d.absXZ()), cM_atan2s(d.x, d.z), 0);
  mDoMtx_stack_c::YrotM(-0x4000);
  MTXCopy(mDoMtx_stack_c::get(), out);
}

// a hookshot's barrel mouth in a hand (WW's hookshot_root: 22 along the hand's
// x)
cXyz WwHookMouth(ww::daPy_lk_c* b, int hand_jnt) {
  static const Vec kRoot = {22.0f, 0.0f, 0.0f};
  cXyz rp;
  cMtx_multVec(b->mpCLModel->getAnmMtx(hand_jnt), &kRoot, &rp);
  return rp;
}

// WW's draw places the hookshot's tip joint at the hookshot actor (tww
// d_a_player_main.cpp draw: setAnmMtx(HOOKSHOT_JNT_HSHOTTIP_e, getMtxTop()));
// his draw lists skipped it, so the tip stayed in its bind pose, turned back
// into the barrel (spikes facing the camera in first person, user)
void WwHookshotTip(ww::daPy_lk_c* b) {
  if (b->mEquipItem != ww::dItemNo_HOOKSHOT_e || !b->mpEquipItemModel) {
    return;
  }
  cXyz hook;
  // the left one holds the hang
  if (ww::g_zm_hook_right && ww::ZmHangHeldHook(b, &hook)) {
    static Mtx s_held;
    WwHeldTipMtx(WwHookMouth(b, ww::CL_JNT_CL_LHANDA_e), hook, s_held);
    b->mpEquipItemModel->setAnmMtx(ww::HOOKSHOT_JNT_HSHOTTIP_e, s_held);
    return;
  }
  // the Double Clawshot fires from the right: the left one's tip stays home
  if (ww::g_zm_hook_right) {
    static Mtx s_tip;
    MtxP lh = b->mpCLModel->getAnmMtx(ww::CL_JNT_CL_LHANDA_e);
    static const Vec kRoot = {22.0f, 0.0f, 0.0f};
    cXyz rp;
    cMtx_multVec(lh, &kRoot, &rp);
    MTXCopy(lh, s_tip);
    s_tip[0][3] = rp.x;
    s_tip[1][3] = rp.y;
    s_tip[2][3] = rp.z;
    b->mpEquipItemModel->setAnmMtx(ww::HOOKSHOT_JNT_HSHOTTIP_e, s_tip);
    return;
  }
  if (auto* hs =
          static_cast<ww::daHookshot_c*>(b->mActorKeepEquip.getActor())) {
    b->mpEquipItemModel->setAnmMtx(ww::HOOKSHOT_JNT_HSHOTTIP_e,
                                   hs->getMtxTop());
  }
}

// TP's Double Clawshot (user: two WW hookshots): WW's hookshot stays in his
// left hand (WW holds it there: mHookshotRootPos from cl_LhandA), a second WW
// hookshot model rides his right hand. The right hand joint mirrors the left,
// so the model is turned onto it (ZM_DEV_HOOK2ROT=x,y,z s16 to tune; dev) and
// its claw tip placed at the barrel's mouth as WW places the first one's
// (hookshot_root 22 along the hand's x).
J3DModel* g_hook2 = nullptr;
JKRSolidHeap* g_hook2_heap = nullptr;  // (the heap g_hook2 is made in)

// Returns whether the hookshot in his hand is TP's Double Clawshot (its item
// on the button he readied it from).
bool WwDoubleHookshot(ww::daPy_lk_c* b) {
  return b->mEquipItem == ww::dItemNo_HOOKSHOT_e && b->mReadyItemBtn <= 1 &&
         ::dComIfGp_getSelectItem(b->mReadyItemBtn) == ::dItemNo_W_HOOKSHOT_e;
}

// Returns the second hookshot model placed on his right hand for this frame
// (made on first use), or null: no Double Clawshot in his hand, or the model
// could not be made.
J3DModel* WwHook2Model(ww::daPy_lk_c* b) {
  if (!WwDoubleHookshot(b)) {
    return nullptr;
  }
  if (!g_hook2) {
    // its own copy of the model data: a mirror image (scaled -1 on one axis,
    // below) turns its triangles' winding round, so its materials cull the
    // front faces instead (user: mirrored)
    static J3DModelData* s_data = [] {
      u8* bmd = ::zm::WwResLoad("models/hookshot.bmd");
      if (!bmd) {
        return static_cast<J3DModelData*>(nullptr);
      }
      JKRHeap* old = mDoExt_setCurrentHeap(::zm::WwResHeap());
      J3DModelData* d =
          static_cast<J3DModelData*>(dRes_info_c::loaderBasicBmd('BMDR', bmd));
      mDoExt_setCurrentHeap(old);
      if (d) {
        for (u16 i = 0; i < d->getMaterialNum(); ++i) {
          J3DMaterial* m = d->getMaterialNodePointer(i);
          J3DColorBlock* cb = m->getColorBlock();
          if (cb && cb->getCullMode() == GX_CULL_BACK) {
            cb->setCullMode(GX_CULL_FRONT);
          } else if (cb && cb->getCullMode() == GX_CULL_FRONT) {
            cb->setCullMode(GX_CULL_BACK);
          }
          // the cull mode is baked into the material's display list at load
          // (J3DMaterial:: makeDisplayList_private: J3DGDSetGenMode): rebuilt
          if (m->getSharedDisplayListObj() != nullptr) {
            m->makeSharedDisplayList();
          }
        }
      }
      return d;
    }();
    J3DModelData* data = s_data;
    if (!data) {
      return nullptr;
    }
    g_hook2_heap = mDoExt_createSolidHeapFromGameToCurrent(0x4000, 0x20);
    if (!g_hook2_heap) {
      return nullptr;
    }
    g_hook2 = mDoExt_J3DModel__create(data, 0x80000, 0x37221222);
    mDoExt_restoreCurrentHeap();
    mDoExt_adjustSolidHeap(g_hook2_heap);
    if (!g_hook2) {
      return nullptr;
    }
  }
  static s16 s_rot[3] = {static_cast<s16>(0x8000), 0, 0};
  static const bool kRead = [] {
    if (const char* v = std::getenv("ZM_DEV_HOOK2ROT")) {
      int x = 0, y = 0, z = 0;
      if (std::sscanf(v, "%i,%i,%i", &x, &y, &z) == 3) {
        s_rot[0] = static_cast<s16>(x), s_rot[1] = static_cast<s16>(y),
        s_rot[2] = static_cast<s16>(z);
      }
    }
    return true;
  }();
  (void)kRead;
  MtxP rh = b->mpCLModel->getAnmMtx(ww::CL_JNT_CL_RHANDA_e);
  mDoMtx_stack_c::copy(rh);
  mDoMtx_stack_c::XYZrotM(s_rot[0], s_rot[1], s_rot[2]);
  // a mirror image of the left one (user): one axis scaled by -1
  // (ZM_DEV_HOOK2MIR=x|y|z; dev)
  static int s_mir = 2;
  static const bool kReadMir = [] {
    if (const char* v = std::getenv("ZM_DEV_HOOK2MIR")) {
      s_mir = v[0] == 'x' ? 0 : v[0] == 'y' ? 1 : v[0] == 'z' ? 2 : -1;
    }
    return true;
  }();
  (void)kReadMir;
  if (s_mir >= 0) {
    mDoMtx_stack_c::scaleM(s_mir == 0 ? -1.0f : 1.0f, s_mir == 1 ? -1.0f : 1.0f,
                           s_mir == 2 ? -1.0f : 1.0f);
  }
  g_hook2->setBaseTRMtx(mDoMtx_stack_c::get());
  Mtx base;
  MTXCopy(mDoMtx_stack_c::get(), base);
  g_hook2->calc();
  // the claw tip: at the barrel's mouth, turned as the barrel - or, firing from
  // the right, where the hookshot is (its matrix as the left one's, turned and
  // mirrored as this model's base)
  static const Vec kRoot = {22.0f, 0.0f, 0.0f};
  Mtx tip;
  auto* hs = static_cast<ww::daHookshot_c*>(b->mActorKeepEquip.getActor());
  cXyz hook;
  Mtx held;
  // the right one holds the hang
  const bool holds = !ww::g_zm_hook_right && ww::ZmHangHeldHook(b, &hook);
  if (holds) {
    WwHeldTipMtx(WwHookMouth(b, ww::CL_JNT_CL_RHANDA_e), hook, held);
  }
  if ((ww::g_zm_hook_right && hs) || holds) {
    mDoMtx_stack_c::copy(holds ? held : hs->getMtxTop());
    mDoMtx_stack_c::XYZrotM(s_rot[0], s_rot[1], s_rot[2]);
    if (s_mir >= 0) {
      mDoMtx_stack_c::scaleM(s_mir == 0 ? -1.0f : 1.0f,
                             s_mir == 1 ? -1.0f : 1.0f,
                             s_mir == 2 ? -1.0f : 1.0f);
    }
    MTXCopy(mDoMtx_stack_c::get(), tip);
  } else {
    MTXCopy(base, tip);
    cXyz rp;
    cMtx_multVec(rh, &kRoot, &rp);
    tip[0][3] = rp.x;
    tip[1][3] = rp.y;
    tip[2][3] = rp.z;
  }
  g_hook2->setAnmMtx(ww::HOOKSHOT_JNT_HSHOTTIP_e, tip);
  return g_hook2;
}

// The Hero's Charm's mask (ww_link/ww_items/heros_charm.cc): WW draws 'yamu'
// (placed on his head joint in his execute) after his face and hair and before
// the depth-tested pass of his eyes and brows (tww draw(): checkMaskDraw). Its
// eye rings are open (no lens in the HD mesh), so his eyes show through them as
// in WW. Dev ZM_DEV_MASKFACE = 1 hides his eyes, 2 eyes and brows.
void ZmCharmFace(ww::daPy_lk_c* b, bool masked) {
  static J3DModelData* s_data = nullptr;
  static J3DShape* s_hidden[16];
  static int s_n = 0;
  static const int kMode = [] {
    const char* v = std::getenv("ZM_DEV_MASKFACE");
    return v ? std::atoi(v) : 0;
  }();
  J3DModelData* d = b->mpCLModelData;
  if (d != s_data) {  // (a new body: its shapes are new)
    s_data = d;
    s_n = 0;
  }
  if (!masked || kMode == 0) {
    for (int i = 0; i < s_n; ++i) {
      s_hidden[i]->show();
    }
    s_n = 0;
    return;
  }
  for (int jnt : {static_cast<int>(ww::CL_JNT_CL_EYE_e),
                  static_cast<int>(ww::CL_JNT_CL_MAYU_e)}) {
    if (jnt == ww::CL_JNT_CL_MAYU_e && kMode < 2) {
      continue;
    }
    for (J3DMaterial* m =
             d->getJointNodePointer(static_cast<u16>(jnt))->getMesh();
         m != nullptr && s_n < 16; m = m->getNext()) {
      J3DShape* sh = m->getShape();
      // (hidden: by hd_link.cc, or by us)
      if (sh == nullptr || sh->checkFlag(J3DShpFlag_Visible)) {
        continue;
      }
      sh->hide();
      s_hidden[s_n++] = sh;
    }
  }
}

// The models WW's daPy_lk_c::draw draws besides cl, with its conditions (the
// eye/brow handling is HdLink's). Call before drawing cl: setDrawHandModel
// hides cl's open hands while the hands model shows the grip WW's code chose.
// Fills `out` (with `update`, `effect` per model) up to `max`; returns the
// count.
int WwBodyDrawList(J3DModel** out, bool* update, bool* effect, int max) {
  ww::daPy_lk_c* b = g_body;
  if (!b) {
    return 0;
  }
  int n = 0;
  // update: WW's updateDLSetLight (recalculate), else entryDLSetLight (draw the
  // matrices WW set, e.g. the hands model's, which setDrawHandModel copies from
  // cl's hand joints)
  // effect: unlit WW effect models (glows, stab flash): TP's lighting setup
  // must not touch them
  auto add = [&](J3DModel* m, bool upd = false, bool fx = false) {
    if (m && n < max) {
      update[n] = upd;
      effect[n] = fx;
      out[n++] = m;
    }
  };
  b->setDrawHandModel();
  ww::WwFaceFrame(b);  // eyes, brows, mouth (WW draw()'s face part)
  add(b->mpHandsModel);
  // his hair, no hat (casual clothes: TP's Ordon clothes, clothes.inc)
  if (b->checkNoResetFlg1(ww::daPy_lk_c::daPyFlg1_CASUAL_CLOTHES) &&
      !b->checkCaughtShapeHide()) {
    add(b->mpKatsuraModel);
  }
  // the Hero's Charm worn (ww_link/ww_items/heros_charm.cc)
  const bool masked = HerosCharmMaskShown() && b->mpYamuModel != nullptr;
  ZmCharmFace(b, masked);
  // (WW: his eyes and brows show through its open eye rings)
  if (masked) {
    add(b->mpYamuModel);
  }
  // TP's Dominion Rod as WW's baton (dominion_rod.inc)
  add(ww::ZmCrodModel(b));
  WwHookshotTip(b);
  // TP's sumo outfit: no sword or shield, as TP draws it (sumo.inc)
  const bool sumo = ww::ZmSumoOutfit();
  if (b->checkMasterSwordEquip() && !b->checkDemoShieldNoDraw() && !sumo) {
    add(b->mpPodmsModel, true);
  }
  if (b->checkSwordEquip() && !b->checkDemoSwordNoDraw(1) && !sumo) {
    add(b->mpEquippedSwordModel);
  }
  if (b->checkShieldEquip() && !b->checkDemoShieldNoDraw() && !sumo) {
    add(b->mpEquippedShieldModel);
  }
  // dev: ZM_DEV_HBOOTSCULL = 0 none, 1 front, 2 back (the boots' material cull,
  // to check their winding)
  static const int kBootsCull = [] {
    const char* v = std::getenv("ZM_DEV_HBOOTSCULL");
    return v ? std::atoi(v) : -1;
  }();
  if (kBootsCull >= 0 && b->mpHbootsModels[0]) {
    static bool s_done = false;
    if (!s_done) {
      s_done = true;
      J3DModelData* d = b->mpHbootsModels[0]->getModelData();
      for (u16 i = 0; i < d->getMaterialNum(); ++i) {
        J3DMaterial* m = d->getMaterialNodePointer(i);
        if (m->getColorBlock()) {
          m->getColorBlock()->setCullMode(
              static_cast<u8>(kBootsCull == 0   ? GX_CULL_NONE
                              : kBootsCull == 1 ? GX_CULL_FRONT
                                                : GX_CULL_BACK));
        }
        if (m->getSharedDisplayListObj() != nullptr) {
          m->makeSharedDisplayList();
        }
      }
    }
  }
  // dev: ZM_DEV_HBOOTSMAP = "a,b,c": the right leg's cl joints for the boots'
  // pieces A, B, C (WW setBootsModel: RLEGB, RTOE, RFOOT = 0x26,0x28,0x27; left
  // = right - 5), to check their rig
  static int s_boots_map[3] = {-1, -1, -1};
  static const bool kReadMap = [] {
    if (const char* v = std::getenv("ZM_DEV_HBOOTSMAP")) {
      std::sscanf(v, "%i,%i,%i", &s_boots_map[0], &s_boots_map[1],
                  &s_boots_map[2]);
    }
    return true;
  }();
  (void)kReadMap;
  if (s_boots_map[0] >= 0 && b->checkEquipHeavyBoots()) {
    for (int k = 0; k < 3; ++k) {
      b->mpHbootsModels[0]->setAnmMtx(1 + k,
                                      b->mpCLModel->getAnmMtx(s_boots_map[k]));
      b->mpHbootsModels[1]->setAnmMtx(
          1 + k, b->mpCLModel->getAnmMtx(s_boots_map[k] - 5));
    }
  }
  // WW's Iron Boots (WW draw: entryDLSetLight both, placed by setBootsModel)
  if (b->checkEquipHeavyBoots()) {
    add(b->mpHbootsModels[0]);
    add(b->mpHbootsModels[1]);
  }
  if (b->mpEquipItemModel && !b->checkDemoSwordNoDraw(0) &&
      (!b->checkBowItem(b->mEquipItem) || !b->checkPlayerGuard())) {
    add(b->mpEquipItemModel);
    // the Double Clawshot's second hookshot
    if (J3DModel* h2 = WwHook2Model(b)) {
      add(h2);
    }
    // a bottle's liquid / fairy and cap (WW draw)
    if (b->checkBottleItem(b->mEquipItem)) {
      if (b->mpBottleContentsModel) {
        add(b->mpBottleContentsModel, true);
      }
      if (b->mpBottleCapModel && b->m355E != 0) {
        add(b->mpBottleCapModel, true);
      }
    }
    if (b->mpSwordModel1 &&
        (b->checkChanceMode() || b->checkFinalMasterSwordEquip())) {
      add(b->mpSwordModel1, true, true);
    }
  }
  if (b->mCurProc == ww::daPy_lk_c::daPyProc_CUT_F_e ||
      b->mCurProc == ww::daPy_lk_c::daPyProc_BT_VERTICAL_JUMP_CUT_e) {
    add(b->mpSwordTipStabModel, true, true);
  }
  // his magic armour aura and shell (WW draw(): yaura00 on six joints, ymgcs00)
  // - TP's Magic Armor glows with them (magic_armor.inc ZmMagicArmorGlow,
  // setAuraEffect)
  if (b->mYaura00rBrk.getBrkAnm() != nullptr) {
    const f32 frame = b->mYaura00rBrk.getBrkAnm()->getFrame();
    if (frame > 0.0f) {
      ww::daPy_aura_c* aura = &b->mMagicArmorAuraEntries[0];
      b->mYaura00rBrk.entry(aura->getModel()->getModelData(), frame);
      if (b->mpYaura00Btk) {
        b->mpYaura00Btk->setFrame(aura->getFrame());
      }
      for (int i = 0; i < ARRAY_SSIZE(b->mMagicArmorAuraEntries); ++i, ++aura) {
        add(aura->getModel(), true, true);
      }
    }
  }
  if (b->mYmgcs00Brk.getBrkAnm() != nullptr && b->mpYmgcs00Model) {
    const f32 frame = b->mYmgcs00Brk.getBrkAnm()->getFrame();
    if (frame > 0.0f) {
      b->mYmgcs00Brk.entry(b->mpYmgcs00Model->getModelData(), frame);
      add(b->mpYmgcs00Model, false, true);
    }
  }
  // the Deku Leaf's gust (WW draw(): yuchw00 while it travels, ybafo00 where it
  // hits a wall; tww d_a_player_main.cpp, their frames set in his execute)
  if (b->mpYuchw00Model && b->fanWindEffectDraw()) {
    add(b->mpYuchw00Model, true, true);
  }
  if (b->mpYbafo00Model && b->fanWindCrashEffectDraw()) {
    add(b->mpYbafo00Model, true, true);
  }
  return n;
}

// In first person with the bow, Wind Waker HD shows his arms (sleeves, hands)
// and the bow: his body is drawn with only its sleeve mesh (HD cl material
// "sleeve"; the hands are their own model). User: break the model for a 1:1
// first-person view. nullptr = not in that view.
const char* WwBodyFirstPersonMaterial() {
  ww::daPy_lk_c* b = g_body;
  if (!b || !b->checkPlayerNoDraw() ||
      !(b->checkBowItem(b->mEquipItem) ||
        b->mEquipItem == ww::dItemNo_HOOKSHOT_e)) {
    return nullptr;
  }
  // (on Epona, the bow view just over: epona.inc)
  if (ww::ZmHorseFpHoldAfter()) {
    return nullptr;
  }
  // dev: which of cl's materials show
  if (const char* dev = std::getenv("ZM_DEV_FPMATS")) {
    return dev;
  }
  // only his sleeves: his arms are placed for the camera (FpArmInstall), so
  // they reach the edges of the view; his tunic ('ear' in HD cl's shifted
  // names) showed as a flap there
  return "sleeve";
}

// In first person WW draws nothing of him (checkPlayerNoDraw). Wind Waker HD
// keeps his hands and his bow in view while he aims it (recorded 2026-10-14,
// _ref/wwhd_bow): those two models only (his whole body from behind the head
// showed the back of his eyes and hat).
// As WwBodyDrawList, for that view: his hands and his bow or hookshot;
// returns 0 when he holds neither.
int WwBodyDrawListFirstPerson(J3DModel** out, bool* update, bool* effect,
                              int max) {
  ww::daPy_lk_c* b = g_body;
  // his first-person items as Wind Waker HD shows them: the bow, and the
  // hookshot in his hand
  if (!b || max < 2 || !b->mpEquipItemModel ||
      !(b->checkBowItem(b->mEquipItem) ||
        b->mEquipItem == ww::dItemNo_HOOKSHOT_e)) {
    return 0;
  }
  // (on Epona, the bow view just over: epona.inc)
  if (ww::ZmHorseFpHoldAfter()) {
    return 0;
  }
  b->setDrawHandModel();
  WwHookshotTip(b);
  update[0] = update[1] = false;
  effect[0] = effect[1] = false;
  out[0] = b->mpHandsModel;
  out[1] = b->mpEquipItemModel;
  // the Double Clawshot firing from the right: that hookshot in view instead
  // (its hand is placed for the camera: FpCb)
  if (ww::g_zm_hook_right) {
    if (J3DModel* h2 = WwHook2Model(b)) {
      out[1] = h2;
    }
  }
  return 2;
}

// The body is not a TP process: its scene state (collision, events, resources)
// went away with the old scene, so only its memory is released here (tww's
// playerDelete would touch that state).
void WwBodyDestroy() {
  ww::ZmActorsDestroy();  // his item actors go with him
  if (g_body) {
    WwParticlesClear();  // his emitters hold callbacks inside the body
    if (g_body->heap) {
      mDoExt_destroySolidHeap(g_body->heap);
    }
    g_body = nullptr;
  }
  if (g_body_mem) {
    if (g_hd_link.heap()) {
      g_hd_link.heap()->free(g_body_mem);
    }
    g_body_mem = nullptr;
  }
  g_body_failed = false;
  g_foot_fx_ready = false;  // its collision pointer was the old body's
  ww::ZmCsFaceReset();
  ww::ZmDeadReset();
  ww::ZmGoroncatchReset();
  g_owner = fpcM_ERROR_PROCESS_ID_e;
  WwBridgeSet(nullptr, nullptr);
}

}  // namespace zm

// HD Link's toon light for TP models shaded like him (slingshot.inc
// ZmToonModelData)
J3DLightObj* ww::ZmToonLight() {
  return const_cast<J3DLightObj*>(::zm::g_hd_link.toon_light());
}
