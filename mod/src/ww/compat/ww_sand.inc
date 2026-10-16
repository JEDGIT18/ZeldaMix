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
    if (std::fabs(before - s_sandSink) > 0.01f && s_sandSink < -15.0f) a->seStartOnlyReverbLevel(::Z2SE_AL_SINK_SAND_LEVEL);
    if (before < -15.0f && s_sandSink >= -15.0f) a->seStartOnlyReverb(::Z2SE_AL_SINK_SAND_OUT);
    // TP's speed limits in sand (setNormalSpeedF): kind 3 half speed once sunk past -15, kind 4 indoor
    f32 cap = -1.0f;
    if (kind == 3 && s_sandSink < -15.0f) cap = 0.5f * b->mMaxNormalSpeed;
    if (kind == 4 && s_sandSink < -15.0f) cap = a->mpHIO->mBasic.m.mIndoorSpeedFactor * b->mMaxNormalSpeed;
    if (cap >= 0.0f && b->mNormalSpeed > cap) b->mNormalSpeed = cap;
    a->mSinkShapeOffset = s_sandSink;  // TP's objects and camera read TP Link's
    // swallowed (TP checkRestartRoom: on kind 2 ground): TP's sand pitfall and room restart
    if (ground && kind == 2) {
        ::zm::dev("sand: swallowed (sunk {:.0f}) - TP's sand return", s_sandSink);
        s_sandSink = 0.0f;
        ::zm::ww_request_handoff("quicksand");
    }
    static int s_t = 0;
    if (kind >= 0 && (s_t++ % 30) == 0) ::zm::dev("sand: kind {} sunk {:.0f} target {:.0f} speed {:.1f}", kind, s_sandSink, target, b->mNormalSpeed);
}

// setWorldMatrix (via zm_magne_concat): his model down into the sand
void zm_sand_concat(daPy_lk_c* b) {
    (void)b;
    if (s_sandSink < 0.0f) mDoMtx_stack_c::transM(0.0f, s_sandSink, 0.0f);
}
