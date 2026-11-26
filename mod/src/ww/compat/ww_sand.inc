// TP's quicksand for WW Link (user: he wasn't affected; Arbiter's Grounds).
// Included in player_tu.cpp after the player code, inside namespace ww.
//
// TP (d_a_alink.cpp setSandShapeOffset, checkRestartRoom, setNormalSpeedF): on
// ground whose material is sand (GetPolyAtt0 3) Link's model sinks
// (mSinkShapeOffset), how deep by the sand's kind (GetPolyAtt1): 1 = sinks
// while he stands (under 2 speed) to -120, walking keeps him at -15; 3 = sinks
// to -120 and halves his speed past -15; 4 = to -25, indoor speed; 2 = to -200;
// 0 = -15 while moving. Kinds 1 and 3 become 2 once he is sunk to the bottom or
// wears the Iron Boots, and on kind 2 ground he is swallowed: TP's sand pitfall
// (procCoLavaReturnInit(TRUE)) puts him back at the room's start. TP's speeds:
// sink mpHIO mSandSinkSpeed (10 until -15), rise mSandSurfaceSpeed.

namespace {
// his model's offset into the sand (TP mSinkShapeOffset)
f32 s_sand_sink = 0.0f;
f32 s_sand_fwd = 0.0f;   // ... and forward (ZmPuppetSand)
f32 s_sand_lean = 0.0f;  // ... and leaned (0..1)
f32 s_sand_tilt = 0.0f;  // ... and tilted onto the sand's slope (0..1)
// The sand's slope where he was swallowed (its plane's normal).
cXyz s_sand_normal(0.0f, 1.0f, 0.0f);
constexpr f32 kSandLeanBack = 23.0f, kSandLeanSide = 15.0f;  // degrees
bool s_sand_drown = false;  // drowning in it (ZmPuppetSand)
const bool kDevSandTraceOn = std::getenv("ZM_DEV_SANDTRACE") != nullptr;  // dev
}  // namespace

// TP's sand return is over (restart, or his death after it): drawn on the
// ground again
void ZmSandDrownEnd(daPy_lk_c* b) {
  if (!s_sand_drown) {
    return;
  }
  s_sand_drown = false;
  s_sand_sink = s_sand_fwd = s_sand_tilt = s_sand_lean = 0.0f;
  ::zm::g_face_lift_off = false;
  b->offModeFlg(daPy_lk_c::ModeFlg_00008000);
}

f32 ZmSandSink() { return s_sand_sink; }
void ZmSandTrace(::daAlink_c* a);  // (dev, below)

// After his execute
void ZmSandFrame(daPy_lk_c* b) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr) {
    return;
  }
  // TP Link's field_0x3458 / 0x345c
  const f32 deep = -120.0f, deeper = -200.0f;
  f32 target = 0.0f, rate = 10.0f;
  int kind = -1;
  const bool ground =
      b->mAcch.ChkGroundHit() && ::dComIfG_Bgsp().ChkPolySafe(b->mAcch.m_gnd);
  if (ground && ::dComIfG_Bgsp().GetPolyAtt0(b->mAcch.m_gnd) == 3 &&
      !::dComIfGp_event_runCheck()) {
    kind = ::dComIfG_Bgsp().GetPolyAtt1(b->mAcch.m_gnd);
    if ((kind == 1 || kind == 3) &&
        (b->checkEquipHeavyBoots() || s_sand_sink < 1.0f + deep)) {
      kind = 2;
    }
    const f32 sink_speed = a->mpHIO->mBasic.m.mSandSinkSpeed,
              surf_speed = a->mpHIO->mBasic.m.mSandSurfaceSpeed;
    const f32 speed = std::fabs(b->mNormalSpeed);
    if (kind == 4) {
      target = -25.0f;
      rate = s_sand_sink > -15.0f ? 10.0f : sink_speed;
    } else if (kind == 2) {
      target = deeper;
      rate = 6.0f;
    } else if (kind == 3) {
      target = deep;
      rate = s_sand_sink > -15.0f ? 10.0f : sink_speed;
    } else if (kind == 1) {
      if (speed < 2.0f) {
        target = deep;
        rate = s_sand_sink > -15.0f ? 10.0f : sink_speed;
      } else {
        target = -15.0f;
        rate = surf_speed;
      }
    } else if (!(speed < 2.0f) || !(s_sand_sink < -15.0f)) {
      target = -15.0f;
      rate = s_sand_sink < -15.0f ? surf_speed : sink_speed;
    } else {
      rate = 0.0f;  // standing, already in: stays
      target = s_sand_sink;
    }
  }
  const f32 before = s_sand_sink;
  if (rate > 0.0f) {
    cLib_chaseF(&s_sand_sink, target, rate);
  }
  if (s_sand_sink < -15.0f || before < -15.0f) {
    // TP's mZ2Link.framework doesn't run while WW Link does (Z2LinkMgr.cpp:128,
    // 236-244, 293-298; d_a_alink.cpp:9195-9205): update position, reverb and
    // sink depth so the sand loop follows him and modulates pitch / volume by
    // depth.
    a->current.pos = b->current.pos;
    const u32 map_info = ground ? ::dKy_pol_sound_get(&b->mAcch.m_gnd) : 0;
    ZmZ2LinkFrameworkOnce(a, map_info);
    if (s_sand_sink < -15.0f) {
      const int depth = cLib_minMaxLimit<int>(
          static_cast<int>((128.0f * ((s_sand_sink + 15.0f) / (deep + 15.0f))) -
                           1.0f),
          -1, 0x7F);
      a->mZ2Link.setSinkDepth(static_cast<s8>(depth));
    }
    if (std::fabs(before - s_sand_sink) > 0.01f && s_sand_sink < -15.0f) {
      a->seStartOnlyReverbLevel(::Z2SE_AL_SINK_SAND_LEVEL);
    }
    if (before < -15.0f && s_sand_sink >= -15.0f) {
      a->seStartOnlyReverb(::Z2SE_AL_SINK_SAND_OUT);
    }
  }
  // TP's speed limits in sand (setNormalSpeedF): kind 3 half speed once sunk
  // past -15, kind 4 indoor
  f32 cap = -1.0f;
  if (kind == 3 && s_sand_sink < -15.0f) {
    cap = 0.5f * b->mMaxNormalSpeed;
  }
  if (kind == 4 && s_sand_sink < -15.0f) {
    cap = a->mpHIO->mBasic.m.mIndoorSpeedFactor * b->mMaxNormalSpeed;
  }
  if (cap >= 0.0f && b->mNormalSpeed > cap) {
    b->mNormalSpeed = cap;
  }
  a->mSinkShapeOffset = s_sand_sink;  // TP's objects and camera read TP Link's
  ZmSandTrace(a);                     // (dev ZM_DEV_SANDTRACE)
  // swallowed (TP checkRestartRoom: on kind 2 ground): start TP's sand pitfall
  // directly so TP's compulsory event runs on the very next frame (avoids stray
  // WW frames / position jump when walking onto kind-2 sand via
  // WwRequestHandoff)
  if (ground && kind == 2) {
    ::zm::Dev("sand: swallowed (sunk {:.0f}) - TP's sand return", s_sand_sink);
    a->current.pos = a->old.pos = a->field_0x3834 = b->current.pos;
    a->shape_angle.y = a->current.angle.y = b->shape_angle.y;
    a->speed = cXyz::Zero;
    a->speedF = 0.0f;
    a->mNormalSpeed = 0.0f;
    a->field_0x3594 = cXyz::Zero;
    a->field_0x35c4 = cXyz::Zero;
    a->field_0x342c = a->field_0x3430 = 0.0f;
    a->mLinkAcch.m_gnd.SetPolyInfo(b->mAcch.m_gnd);
    a->mLinkAcch.SetGroundHit();
    a->mLinkAcch.m_ground_h = b->mAcch.GetGroundH();
    a->mSinkShapeOffset = s_sand_sink;
    if (a->procCoLavaReturnInit(TRUE)) {
      // ww_body.inc copies g_body->mNormalSpeed onto alink after ZmSandFrame:
      // zero WW Link's speed too so procCoLavaReturn() doesn't inherit walking
      // momentum and march down the pit
      b->mNormalSpeed = 0.0f;
      b->speedF = 0.0f;
      b->speed = cXyz::Zero;
    } else {
      s_sand_sink = 0.0f;
      ::zm::WwRequestHandoff("quicksand");
    }
  }
  static int s_t = 0;
  if (kind >= 0 && (s_t++ % 30) == 0) {
    ::zm::Dev("sand: kind {} sunk {:.0f} target {:.0f} speed {:.1f}", kind,
              s_sand_sink, target, b->mNormalSpeed);
  }
}

// setWorldMatrix (via zm_magne_concat): his model down into the sand
// TP's depths are for TP Link's height: TP's attention point (the camera's
// centre) is 150 over his model's base (setAttentionPos normalOffset) and stops
// sinking at -120 (field_0x3458), 30 over the sand; his head stays out until he
// is swallowed. WW Link is shorter (his attention 92.5 over his feet): sunk the
// full 120 he was buried, his attention 27 under the sand, and TP's camera,
// chasing it, went into the sand (black). His model sinks by TP's depth in
// proportion to his height (92.5 / 150); TP's rules and timing (s_sand_sink,
// mSinkShapeOffset) stay TP's.
constexpr f32 kWwSandSinkScale = 92.5f / 150.0f;
void ZmSandConcat(daPy_lk_c* b) {
  if (::daAlink_c* a = ::daAlink_getAlinkActorClass();
      s_sand_drown &&
      (a == nullptr || a->mProcID != ::daAlink_c::PROC_LAVA_RETURN)) {
    ZmSandDrownEnd(b);
  }
  if (s_sand_tilt > 0.0f) {  // (swallowed on a slope: he drowns in its plane)
    Quaternion q;
    const f32 h = 0.5f *
                  std::acos(
                      cLib_minMaxLimit<f32>(s_sand_normal.y, 0.3f, 1.0f)) *
                  s_sand_tilt,
              l = std::sqrt(s_sand_normal.x * s_sand_normal.x +
                            s_sand_normal.z * s_sand_normal.z);
    if (l > 0.01f) {
      q.x = s_sand_normal.z / l * std::sin(h);
      q.y = 0.0f;
      q.z = -s_sand_normal.x / l * std::sin(h);
      q.w = std::cos(h);
      mDoMtx_stack_c::quatM(&q);
    }
  }
  if (s_sand_sink != 0.0f) {
    mDoMtx_stack_c::transM(s_sand_fwd * cM_ssin(b->shape_angle.y),
                           s_sand_sink * kWwSandSinkScale,
                           s_sand_fwd * cM_scos(b->shape_angle.y));
  }
  if (s_sand_lean > 0.0f) {
    mDoMtx_stack_c::YrotM(b->shape_angle.y);
    mDoMtx_stack_c::XrotM(cM_deg2s(-kSandLeanBack * s_sand_lean));
    mDoMtx_stack_c::ZrotM(cM_deg2s(-kSandLeanSide * s_sand_lean));
    mDoMtx_stack_c::YrotM(static_cast<s16>(-b->shape_angle.y));
  }
}

// His legs while he drowns in it (zm_fp_arm_pose, his joint callback): SWIMDIE
// draws his knees up in front of him and he leans back - where the sand falls
// away in front (the pit's rim) knees or feet came out of it: gone as he leans
// back (they are under the sand by then everywhere else).
void ZmSandLegs(int joint_no, J3DTransformInfo* info) {
  if (!(s_sand_lean > 0.0f)) {
    return;
  }
  if ((joint_no < CL_JNT_LLEGA_JNT_e || joint_no > CL_JNT_LTOE_JNT_e) &&
      (joint_no < CL_JNT_RLEGA_JNT_e || joint_no > CL_JNT_RTOE_JNT_e)) {
    return;
  }
  const f32 k = 1.0f - 0.97f * std::min(1.0f, s_sand_lean * 2.5f);
  info->mScale.x *= k;
  info->mScale.y *= k;
  info->mScale.z *= k;
}

// dev (ZM_DEV_SANDTRACE=1, WW Link and lab TP Link alike): each 5th frame of
// TP's sand / lava return (PROC_LAVA_RETURN and its sand form) - where TP Link
// and the camera are
void ZmSandTrace(::daAlink_c* a) {
  static int s_n = 0;
  if (!kDevSandTraceOn || a == nullptr ||
      (a->mProcID != ::daAlink_c::PROC_LAVA_RETURN && s_sand_sink > -1.0f)) {
    return;
  }
  if (a->mProcID == ::daAlink_c::PROC_LAVA_RETURN &&
      a->mpLinkModel != nullptr) {
    // each frame, over the sand (TP Link's pos): TP Link's head top, hands
    // (TP's joints 9 / 14), root
    const f32 y0 = a->current.pos.y, sn = cM_ssin(a->shape_angle.y),
              cs = cM_scos(a->shape_angle.y);
    auto fwd = [&](const cXyz& p) {
      return (p.x - a->current.pos.x) * sn + (p.z - a->current.pos.z) * cs;
    };
    cXyz l, r;
    mDoMtx_multVecZero(a->mpLinkModel->getAnmMtx(9), &l);
    mDoMtx_multVecZero(a->mpLinkModel->getAnmMtx(14), &r);
    ::zm::Dev(
        "sand heights: TP frame {:.1f} head {:.0f} L {:.0f} R {:.0f} root {:.0f} | forward head {:.0f} L {:.0f} R {:.0f}",
        a->mUnderFrameCtrl[0].getFrame(), a->mHeadTopPos.y - y0, l.y - y0,
        r.y - y0, a->mpLinkModel->getAnmMtx(0)[1][3] - y0, fwd(a->mHeadTopPos),
        fwd(l), fwd(r));
  }
  if (s_n++ % 5 != 0) {
    return;
  }
  camera_class* c = ::dComIfGp_getCamera(0);
  const cXyz ce = c ? c->view.lookat.center : cXyz::Zero,
             ey = c ? c->view.lookat.eye : cXyz::Zero;
  ::zm::Dev(
      "sand trace: proc {:#x} pos y {:.0f} sink {:.0f} attn y {:.0f} eyePos y {:.0f} subjEye y {:.0f} headTop y {:.0f} | cam centre y {:.0f} eye y {:.0f} dist {:.0f}",
      static_cast<int>(a->mProcID), a->current.pos.y, a->mSinkShapeOffset,
      a->attention_info.position.y, a->eyePos.y, a->getSubjectEyePos()->y,
      a->mHeadTopPos.y, ce.y, ey.y, (ce - ey).abs());
  if (c != nullptr) {
    ::dCamera_c& dc = (static_cast<::camera_process_class*>(c))->mCamera;
    ::zm::Dev(
        "sand trace: camera type {} mode {} state {} mapType {} | eye ({:.0f},{:.0f},{:.0f}) centre ({:.0f},{:.0f},{:.0f}) | puppet anim root y {:.0f}",
        static_cast<int>(dc.mCurType), static_cast<int>(dc.mCurMode),
        static_cast<int>(dc.mCurState), static_cast<int>(dc.mMapToolType),
        dc.mEye.x, dc.mEye.y, dc.mEye.z, dc.mCenter.x, dc.mCenter.y,
        dc.mCenter.z,
        a->mpLinkModel ? a->mpLinkModel->getAnmMtx(0)[1][3] : 0.0f);
  }
}

// TP's sand pitfall (procCoLavaReturnInit(TRUE): PROC_LAVA_RETURN, field_0x3198
// 4) after he is swallowed: TP Link drowns in the sand (ANM_SWIM_DROWN, 110
// frames, then the restart): head out to frame ~28, his arms thrashing, then
// one hand reaching up until ~80, then nothing (TP's joints over his pos,
// ZM_DEV_SANDTRACE: head top 39 at 12, 10 at 24, -6 at 30; right hand 24 at 24,
// -5 at 36; left hand 0 at 39, 31 at 48, 12 at 63, 0 at 71, -20 at 81). WW
// Link's own drowning is the same scene: ANM_SWIMDIE (dProcDead in water), its
// origin on the surface - measured over it on his HD rig (joints, every 3rd
// frame): head out and both arms windmilling (hands to 46) to frame ~27, head
// back, then a hand each in turn. His arms are short for his head: at frames
// 24-28 a raised hand stands furthest over it. So: SWIMDIE at its own pace to
// 27, on past 33 (the other hand), back to 27 for the last reaching hand; his
// model leaned further back and over (the line from head to hand upright, 25 of
// arm over his head instead of 18) and sunk so that head, hands and last hand
// go under at TP's times. Drawing only: TP Link's pos, the event, its length,
// life and camera are TP's.
namespace {
// One key of his drowning, by TP's frame (kSandDrown, interpolated).
struct ZmSandKey {
  f32 tp;      // TP's drowning frame
  f32 ww;      // SWIMDIE frame
  f32 offset;  // his model over (under) TP Link's pos
  // ... and forward: he leans far back as he drowns (head 48 behind), TP Link's
  // head and last hand stay within 30 of his pos - on the pit's slope that put
  // WW Link's raised hand under the sand behind him
  f32 fwd;
  // ... and leaned further back and over (kSandLean*): the line from his head
  // to the raised hand upright
  f32 lean;
};
// The keys, in TP's frame order.
constexpr ZmSandKey kSandDrown[] = {
    {0.0f, 0.0f, 0.0f, 0.0f, 0.0f},      {12.0f, 12.0f, -1.0f, 10.0f, 0.0f},
    {20.0f, 20.0f, -2.0f, 28.0f, 0.4f},  {24.0f, 23.0f, -4.0f, 36.0f, 0.65f},
    {28.0f, 26.0f, -8.0f, 42.0f, 0.9f},  {31.0f, 27.0f, -16.0f, 44.0f, 1.0f},
    {35.0f, 33.0f, -11.0f, 44.0f, 1.0f}, {38.0f, 34.5f, -11.0f, 44.0f, 1.0f},
    {44.0f, 27.0f, -16.0f, 44.0f, 1.0f}, {60.0f, 26.0f, -16.0f, 44.0f, 1.0f},
    {71.0f, 25.5f, -20.0f, 44.0f, 1.0f}, {82.0f, 25.5f, -37.0f, 44.0f, 1.0f},
    {91.0f, 25.5f, -57.0f, 44.0f, 1.0f}, {110.0f, 25.5f, -90.0f, 44.0f, 1.0f},
};
constexpr f32 kSandMorf = 3.0f;  // frames from his standing pose into SWIMDIE
}  // namespace

// The event puppet (ww_puppet.inc) while TP's sand pitfall drowns TP Link
// (PROC_LAVA_RETURN, field_0x3198 4): WW's drowning at TP's pace. Returns
// false otherwise, and ends a drowning that was.
bool ZmPuppetSand(daPy_lk_c* b, int proc, int& cur_anm) {
  static f32 s_off0 = 0.0f;  // his model's offset as he was swallowed
  // SWIMDIE's first frame up to where his head was then, let go over 12 frames
  static f32 s_lift = 0.0f;
  static int s_n = 0;
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr || proc != ::daAlink_c::PROC_LAVA_RETURN ||
      a->field_0x3198 != 4) {
    ZmSandDrownEnd(b);
    return false;
  }
  if (!s_sand_drown) {
    s_sand_drown = true;
    s_n = 0;
    s_off0 = s_sand_sink * kWwSandSinkScale;
    s_sand_normal.set(0.0f, 1.0f, 0.0f);
    cM3dGPla pla;
    if (::dComIfG_Bgsp().ChkPolySafe(a->mLinkAcch.m_gnd) &&
        ::dComIfG_Bgsp().GetTriPla(a->mLinkAcch.m_gnd, &pla)) {
      s_sand_normal = pla.mNormal;
    }
    // (his head joint over TP Link's pos as last drawn; SWIMDIE's is 2 under
    // its origin at frame 0)
    const f32 head = b->mpCLModel != nullptr
                         ? b->mpCLModel->getAnmMtx(CL_JNT_HEAD_JNT_e)[1][3] -
                               a->current.pos.y
                         : 0.0f;
    s_lift = cLib_minMaxLimit<f32>(head + 2.0f, 0.0f, 90.0f);
    ::zm::Dev(
        "sand: swallowed (sunk {:.0f}, his head {:.0f} over the sand) - WW drowning SWIMDIE at TP's pace",
        s_sand_sink, head);
  }
  const f32 f = a->mUnderFrameCtrl[0].getFrame();
  const ZmSandKey* k = kSandDrown;
  const ZmSandKey* const end = kSandDrown + std::size(kSandDrown) - 1;
  while (k + 1 < end && f >= k[1].tp) {
    ++k;
  }
  const f32 t =
      cLib_minMaxLimit<f32>((f - k[0].tp) / (k[1].tp - k[0].tp), 0.0f, 1.0f);
  // (his face under the sand: eyes and brows not lifted toward the camera
  // through it)
  ::zm::g_face_lift_off = f >= 26.0f;
  s_sand_tilt = std::min(1.0f, f / 12.0f);
  s_sand_fwd = k[0].fwd + (k[1].fwd - k[0].fwd) * t;
  s_sand_lean = k[0].lean + (k[1].lean - k[0].lean) * t;
  const f32 ww = k[0].ww + (k[1].ww - k[0].ww) * t;
  f32 offset = k[0].offset + (k[1].offset - k[0].offset) * t +
               s_lift * std::max(0.0f, 1.0f - f / 12.0f);
  if (s_n < static_cast<int>(kSandMorf)) {  // with the pose's blend
    ++s_n;
    offset = s_off0 + (offset - s_off0) * (static_cast<f32>(s_n) / kSandMorf);
  }
  s_sand_sink = offset / kWwSandSinkScale;  // (ZmSandConcat draws it scaled)
  b->m34C2 = 1;
  // (no foot-to-ground correction of his model: footBgCheck moved it up to 8)
  b->onModeFlg(daPy_lk_c::ModeFlg_00008000);
  if (cur_anm != daPy_lk_c::ANM_SWIMDIE) {
    b->setSingleMoveAnime(daPy_lk_c::ANM_SWIMDIE, 0.0f, 0.0f, -1, kSandMorf);
    cur_anm = daPy_lk_c::ANM_SWIMDIE;
  }
  J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
  fc.setRate(0.0f);
  fc.setFrame(ww);
  if (J3DAnmTransform* tr =
          b->mAnmRatioUnder[daPy_lk_c::UNDER_MOVE0_e].getAnmTransform()) {
    tr->setFrame(ww);
  }
  b->m3530 = b->m3532 = static_cast<u16>(ww);  // (its face)
  if (kDevSandTraceOn && b->mpCLModel != nullptr) {
    const f32 sn = cM_ssin(b->shape_angle.y), cs = cM_scos(b->shape_angle.y);
    auto y = [&](int j, f32 along) {
      MtxP m = b->mpCLModel->getAnmMtx(j);
      return m[1][3] + along * m[1][0] - a->current.pos.y;
    };
    auto fwd = [&](int j, f32 along) {
      MtxP m = b->mpCLModel->getAnmMtx(j);
      return (m[0][3] + along * m[0][0] - a->current.pos.x) * sn +
             (m[2][3] + along * m[2][0] - a->current.pos.z) * cs;
    };
    auto gnd = [&](int j, f32 along) {
      MtxP m = b->mpCLModel->getAnmMtx(j);
      cXyz p(m[0][3] + along * m[0][0], a->current.pos.y + 100.0f,
             m[2][3] + along * m[2][0]);
      return fopAcM_gc_c::gndCheck(&p)
                 ? fopAcM_gc_c::getGroundY() - a->current.pos.y
                 : -999.0f;
    };
    ::zm::Dev(
        "sand WW: TP frame {:.1f} SWIMDIE {:.1f} offset {:.0f} | last pose head {:.0f} L tip {:.0f} R tip {:.0f} | forward head {:.0f} L {:.0f} R {:.0f} | sand under head {:.0f} L {:.0f} R {:.0f}",
        f, ww, offset, y(CL_JNT_HEAD_JNT_e, 22.0f) + 24.0f,
        y(CL_JNT_CL_LHANDA_e, 14.0f), y(CL_JNT_CL_RHANDA_e, 14.0f),
        fwd(CL_JNT_HEAD_JNT_e, 22.0f), fwd(CL_JNT_CL_LHANDA_e, 14.0f),
        fwd(CL_JNT_CL_RHANDA_e, 14.0f), gnd(CL_JNT_HEAD_JNT_e, 22.0f),
        gnd(CL_JNT_CL_LHANDA_e, 14.0f), gnd(CL_JNT_CL_RHANDA_e, 14.0f));
  }
  return true;
}
