// TP's quicksand for WW Link (user: he wasn't affected; Arbiter's Grounds). Included in player_tu.cpp
// after the player code, inside namespace ww.
//
// TP (d_a_alink.cpp setSandShapeOffset, checkRestartRoom, setNormalSpeedF): on ground whose material
// is sand (GetPolyAtt0 3) Link's model sinks (mSinkShapeOffset), how deep by the sand's kind
// (GetPolyAtt1): 1 = sinks while he stands (under 2 speed) to -120, walking keeps him at -15; 3 = sinks
// to -120 and halves his speed past -15; 4 = to -25, indoor speed; 2 = to -200; 0 = -15 while moving.
// Kinds 1 and 3 become 2 once he is sunk to the bottom or wears the Iron Boots, and on kind 2 ground
// he is swallowed: TP's sand pitfall (procCoLavaReturnInit(TRUE)) puts him back at the room's start.
// TP's speeds: sink mpHIO mSandSinkSpeed (10 until -15), rise mSandSurfaceSpeed.

namespace {
f32 s_sandSink = 0.0f;  // his model's offset into the sand (TP mSinkShapeOffset)
}  // namespace

f32 zm_sand_sink() { return s_sandSink; }
void zm_sand_trace(::daAlink_c* a);  // (dev, below)

// After his execute
void zm_sand_frame(daPy_lk_c* b) {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (a == NULL) return;
    const f32 deep = -120.0f, deeper = -200.0f;  // TP Link's field_0x3458 / 0x345c
    f32 target = 0.0f, rate = 10.0f;
    int kind = -1;
    const bool ground = b->mAcch.ChkGroundHit() && ::dComIfG_Bgsp().ChkPolySafe(b->mAcch.m_gnd);
    if (ground && ::dComIfG_Bgsp().GetPolyAtt0(b->mAcch.m_gnd) == 3 && !::dComIfGp_event_runCheck()) {
        kind = ::dComIfG_Bgsp().GetPolyAtt1(b->mAcch.m_gnd);
        if ((kind == 1 || kind == 3) && (b->checkEquipHeavyBoots() || s_sandSink < 1.0f + deep)) kind = 2;
        const f32 sinkSpeed = a->mpHIO->mBasic.m.mSandSinkSpeed, surfSpeed = a->mpHIO->mBasic.m.mSandSurfaceSpeed;
        const f32 speed = std::fabs(b->mNormalSpeed);
        if (kind == 4) {
            target = -25.0f;
            rate = s_sandSink > -15.0f ? 10.0f : sinkSpeed;
        } else if (kind == 2) {
            target = deeper;
            rate = 6.0f;
        } else if (kind == 3) {
            target = deep;
            rate = s_sandSink > -15.0f ? 10.0f : sinkSpeed;
        } else if (kind == 1) {
            if (speed < 2.0f) {
                target = deep;
                rate = s_sandSink > -15.0f ? 10.0f : sinkSpeed;
            } else {
                target = -15.0f;
                rate = surfSpeed;
            }
        } else if (!(speed < 2.0f) || !(s_sandSink < -15.0f)) {
            target = -15.0f;
            rate = s_sandSink < -15.0f ? surfSpeed : sinkSpeed;
        } else {
            rate = 0.0f;  // standing, already in: stays
            target = s_sandSink;
        }
    }
    const f32 before = s_sandSink;
    if (rate > 0.0f) cLib_chaseF(&s_sandSink, target, rate);
    if (s_sandSink < -15.0f || before < -15.0f) {
        // TP's mZ2Link.framework doesn't run while WW Link does (Z2LinkMgr.cpp:128, 236-244, 293-298;
        // d_a_alink.cpp:9195-9205): update position, reverb and sink depth so the sand loop follows him
        // and modulates pitch / volume by depth.
        a->current.pos = b->current.pos;
        const u32 mapInfo = ground ? ::dKy_pol_sound_get(&b->mAcch.m_gnd) : 0;
        zm_z2link_framework_once(a, mapInfo);
        if (s_sandSink < -15.0f) {
            const int depth = cLib_minMaxLimit<int>(int((128.0f * ((s_sandSink + 15.0f) / (deep + 15.0f))) - 1.0f), -1, 0x7F);
            a->mZ2Link.setSinkDepth(s8(depth));
        }
        if (std::fabs(before - s_sandSink) > 0.01f && s_sandSink < -15.0f) a->seStartOnlyReverbLevel(::Z2SE_AL_SINK_SAND_LEVEL);
        if (before < -15.0f && s_sandSink >= -15.0f) a->seStartOnlyReverb(::Z2SE_AL_SINK_SAND_OUT);
    }
    // TP's speed limits in sand (setNormalSpeedF): kind 3 half speed once sunk past -15, kind 4 indoor
    f32 cap = -1.0f;
    if (kind == 3 && s_sandSink < -15.0f) cap = 0.5f * b->mMaxNormalSpeed;
    if (kind == 4 && s_sandSink < -15.0f) cap = a->mpHIO->mBasic.m.mIndoorSpeedFactor * b->mMaxNormalSpeed;
    if (cap >= 0.0f && b->mNormalSpeed > cap) b->mNormalSpeed = cap;
    a->mSinkShapeOffset = s_sandSink;  // TP's objects and camera read TP Link's
    zm_sand_trace(a);  // (dev ZM_DEV_SANDTRACE)
    // swallowed (TP checkRestartRoom: on kind 2 ground): start TP's sand pitfall directly so TP's
    // compulsory event runs on the very next frame (avoids stray WW frames / position jump when
    // walking onto kind-2 sand via ww_request_handoff)
    if (ground && kind == 2) {
        ::zm::dev("sand: swallowed (sunk {:.0f}) - TP's sand return", s_sandSink);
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
        a->mSinkShapeOffset = s_sandSink;
        if (a->procCoLavaReturnInit(TRUE)) {
            // ww_body.inc copies g_body->mNormalSpeed onto alink after zm_sand_frame: zero WW Link's
            // speed too so procCoLavaReturn() doesn't inherit walking momentum and march down the pit
            b->mNormalSpeed = 0.0f;
            b->speedF = 0.0f;
            b->speed = cXyz::Zero;
        } else {
            s_sandSink = 0.0f;
            ::zm::ww_request_handoff("quicksand");
        }
    }
    static int s_t = 0;
    if (kind >= 0 && (s_t++ % 30) == 0) ::zm::dev("sand: kind {} sunk {:.0f} target {:.0f} speed {:.1f}", kind, s_sandSink, target, b->mNormalSpeed);
}

// setWorldMatrix (via zm_magne_concat): his model down into the sand
// TP's depths are for TP Link's height: TP's attention point (the camera's centre) is 150 over his model's base
// (setAttentionPos normalOffset) and stops sinking at -120 (field_0x3458), 30 over the sand; his head stays out
// until he is swallowed. WW Link is shorter (his attention 92.5 over his feet): sunk the full 120 he was buried,
// his attention 27 under the sand, and TP's camera, chasing it, went into the sand (black). His model sinks by
// TP's depth in proportion to his height (92.5 / 150); TP's rules and timing (s_sandSink, mSinkShapeOffset) stay TP's.
constexpr f32 kWwSandSinkScale = 92.5f / 150.0f;
void zm_sand_concat(daPy_lk_c* b) {
    (void)b;
    if (s_sandSink < 0.0f) mDoMtx_stack_c::transM(0.0f, s_sandSink * kWwSandSinkScale, 0.0f);
}

// dev (ZM_DEV_SANDTRACE=1, WW Link and lab TP Link alike): each 5th frame of TP's sand / lava return (PROC_LAVA_RETURN
// and its sand form) - where TP Link and the camera are
void zm_sand_trace(::daAlink_c* a) {
    static const bool s_on = std::getenv("ZM_DEV_SANDTRACE") != nullptr;
    static int s_n = 0;
    if (!s_on || a == NULL || (a->mProcID != ::daAlink_c::PROC_LAVA_RETURN && s_sandSink > -1.0f)) return;
    if (s_n++ % 5 != 0) return;
    camera_class* c = ::dComIfGp_getCamera(0);
    const cXyz ce = c ? c->view.lookat.center : cXyz::Zero, ey = c ? c->view.lookat.eye : cXyz::Zero;
    ::zm::dev("sand trace: proc {:#x} pos y {:.0f} sink {:.0f} attn y {:.0f} eyePos y {:.0f} subjEye y {:.0f} headTop y {:.0f} | cam centre y {:.0f} eye y {:.0f} dist {:.0f}",
              int(a->mProcID), a->current.pos.y, a->mSinkShapeOffset, a->attention_info.position.y, a->eyePos.y, a->getSubjectEyePos()->y,
              a->mHeadTopPos.y, ce.y, ey.y, (ce - ey).abs());
    if (c != nullptr) {
        ::dCamera_c& dc = ((::camera_process_class*)c)->mCamera;
        ::zm::dev("sand trace: camera type {} mode {} state {} mapType {} | eye ({:.0f},{:.0f},{:.0f}) centre ({:.0f},{:.0f},{:.0f}) | puppet anim root y {:.0f}",
                  int(dc.mCurType), int(dc.mCurMode), int(dc.mCurState), int(dc.mMapToolType), dc.mEye.x, dc.mEye.y, dc.mEye.z, dc.mCenter.x,
                  dc.mCenter.y, dc.mCenter.z, a->mpLinkModel ? a->mpLinkModel->getAnmMtx(0)[1][3] : 0.0f);
    }
}

// TP's sand pitfall (procCoLavaReturnInit(TRUE): PROC_LAVA_RETURN, field_0x3198 4) after he is swallowed: TP Link's
// drowning anim takes his model on down into the sand (its root ~120 lower over the event) before the fade and the
// room restart. WW Link was drawn standing on the sand there. He goes on down from his own swallowed depth by
// TP Link's root's drop (his model scale as above), struggling: WW's caught pose (dProcCaught param 0, ANM_MOGAKU1).
bool zm_puppet_sand(daPy_lk_c* b, int proc, int& curAnm) {
    static f32 s_root0 = 0.0f;
    static f32 s_sink0 = -120.0f;
    static bool s_on = false;
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (a == NULL || proc != ::daAlink_c::PROC_LAVA_RETURN || a->field_0x3198 != 4) {
        if (s_on) s_sandSink = 0.0f;
        s_on = false;
        return false;
    }
    // Measure root drop relative to TP Link's pos.y so any ground/slope delta on a->current.pos.y
    // (already mirrored onto b->current.pos.y by zm_puppet_frame) is never double-counted.
    const f32 relRoot = (a->mpLinkModel != NULL ? a->mpLinkModel->getAnmMtx(0)[1][3] : a->current.pos.y) - a->current.pos.y;
    if (!s_on) {
        s_on = true;
        s_root0 = relRoot;
        s_sink0 = s_sandSink < -15.0f ? s_sandSink : -15.0f;
        ::zm::dev("sand: swallowed - WW pose MOGAKU1, sinking from {:.0f} with TP Link's root", s_sink0);
    }
    s_sandSink = s_sink0 + std::min(0.0f, relRoot - s_root0);  // (zm_sand_concat draws it scaled)
    b->m34C2 = 1;
    if (curAnm != daPy_lk_c::ANM_MOGAKU1) {
        b->setSingleMoveAnime(daPy_lk_c::ANM_MOGAKU1, 1.0f, 0.0f, -1, 3.0f);  // (WW dProcCaught_init)
        curAnm = daPy_lk_c::ANM_MOGAKU1;
    }
    return true;
}
