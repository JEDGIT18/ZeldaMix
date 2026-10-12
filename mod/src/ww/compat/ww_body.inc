// The Wind Waker body next to TP's player. Included at the end of player_tu.cpp (outside namespace
// ww, after tww's code), so it sees ww::daPy_lk_c.
//
// TP's daAlink_c stays the registered player: every TP actor, the camera and the event system keep
// talking to it. While WW Link is active, daAlink_c::execute is replaced by the body's execute (tww's
// own update: input, procs, movement, collision against TP's world, animation), and the result is
// copied onto daAlink_c each frame. TP-only situations hand Link back to daAlink_c's own code.

namespace ww {

// tww's makeBgWait (create phase 3), reduced to what a body joining a running TP scene needs: settle
// on TP's ground, choose the starting proc, bind the animation calculators to the joints and pose
// once. WW's start modes, restart-room saves and ship starts belong to WW's scenes and stay out.
inline bool ww_body_start(daPy_lk_c* b) {
    b->mAcch.CrrPos(*dComIfG_Bgsp());
    if (b->mAcch.GetGroundH() == -G_CM3D_F_INF) return false;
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
    b->mpCLModelData->getJointNodePointer(CL_JNT_LINK_ROOT_e)->setMtxCalc(b->m_pbCalc[daPy_lk_c::PART_UNDER_e]);
    b->mpCLModelData->getJointNodePointer(CL_JNT_BODY_CHN_e)->setMtxCalc(b->m_pbCalc[daPy_lk_c::PART_UPPER_e]);
    b->mpCLModelData->getJointNodePointer(CL_JNT_WAIST_CHN_e)->setMtxCalc(b->m_pbCalc[daPy_lk_c::PART_UNDER_e]);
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

namespace zm {

void ww_bridge_set(daAlink_c* alink, const void* wwBody);
bool ww_take_handoff_request(const char** why);

namespace {

ww::daPy_lk_c* g_body = nullptr;
void* g_bodyMem = nullptr;
bool g_bodyFailed = false;
fpc_ProcID g_owner = fpcM_ERROR_PROCESS_ID_e;  // the daAlink_c the body belongs to

void copy_pose(fopAc_ac_c* dst, const fopAc_ac_c* src) {
    dst->current = src->current;
    dst->old = src->old;
    dst->shape_angle = src->shape_angle;
    dst->speed = src->speed;
    dst->speedF = src->speedF;
}

}  // namespace

ww::daPy_lk_c* ww_body() { return g_body; }

void ww_body_destroy();

bool ww_body_create(daAlink_c* alink) {
    // A new daAlink_c (scene or room change) gets a new body, as WW creates Link per scene.
    if (g_owner != fopAcM_GetID(alink)) {
        ww_body_destroy();
        g_owner = fopAcM_GetID(alink);
    }
    if (g_body) return true;
    if (g_bodyFailed) return false;
    const size_t size = sizeof(ww::daPy_lk_c);
    // In HD Link's heap: TP's system heap has only a few KB to spare (menus need them).
    if (!g_hdLink.heap()) return false;
    g_bodyMem = g_hdLink.heap()->alloc(u32(size), 32);
    if (!g_bodyMem) {
        g_bodyFailed = true;
        return false;
    }
    std::memset(g_bodyMem, 0, size);
    ww::daPy_lk_c* b = new (g_bodyMem) ww::daPy_lk_c();
    // the body starts where TP Link stands, in his room
    b->home = alink->home;
    copy_pose(b, alink);
    b->scale.set(1.0f, 1.0f, 1.0f);
    b->tevStr = alink->tevStr;
    g_body = b;
    ww_bridge_set(alink, b);
    mods::log::info("WW Link body: {} bytes, initializing", size);
    const auto t0 = std::chrono::steady_clock::now();
    b->playerInit();
    if (!b->mpCLModel) {
        mods::log::error("WW Link body: model did not load");
        g_bodyFailed = true;
        return false;
    }
    b->attention_info.flags = ~0;
    if (!ww::ww_body_start(b)) {
        mods::log::error("WW Link body: no ground under Link");
        g_bodyFailed = true;
        return false;
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    mods::log::info("WW Link body ready at ({:.1f}, {:.1f}, {:.1f})", b->current.pos.x, b->current.pos.y, b->current.pos.z);
    ::zm::dev("WW Link body ready in {:.0f} ms at ({:.1f}, {:.1f}, {:.1f})", ms, b->current.pos.x, b->current.pos.y, b->current.pos.z);
    return true;
}

// Runs one frame of WW Link and puts the result on daAlink_c. Returns false when Link must be handed
// to TP's own code this frame.
bool ww_body_execute(daAlink_c* alink) {
    if (!g_body) return false;
    ww_bridge_set(alink, g_body);
    // What fopAc_Execute does for every TP actor before its execute: the collision correction and
    // the wall/line checks trace from old to current, so a stale old position lets him through walls.
    g_body->old = g_body->current;
    const cXyz before = g_body->current.pos;
    g_body->execute();
    static int s_lastProc = -1;
    if (int(g_body->mCurProc) != s_lastProc) {
        // dev: which moves he goes through (slopes / ledges)
        ::zm::dev("WW Link proc {} -> {} at y {:.1f} wall type {} speedF {:.1f}", s_lastProc,
            int(g_body->mCurProc), g_body->current.pos.y, int(g_body->mFrontWallType), g_body->speedF);
        s_lastProc = int(g_body->mCurProc);
    }
    static int s_tick = 0;
    if (g_body->speedF > 0.5f && s_tick++ % 10 == 0) {
        // dev: compare with Wind Waker (run speed, stride rate)
        const cXyz d = g_body->current.pos - before;
        f32 ny = 1.0f;
        int gcode = -1, scode = -1;
        if (g_body->mAcch.ChkGroundHit() && ww::dComIfG_Bgsp()->ChkPolySafe(g_body->mAcch.m_gnd)) {
            if (cM3dGPla* pla = ww::dComIfG_Bgsp()->GetTriPla(g_body->mAcch.m_gnd)) ny = pla->GetNP()->y;
            gcode = ww::dComIfG_Bgsp()->GetGroundCode(g_body->mAcch.m_gnd);
            scode = ww::dComIfG_Bgsp()->GetSpecialCode(g_body->mAcch.m_gnd);
        }
        ::zm::dev("WW Link move: proc {} speedF {:.2f} step {:.2f} anim rate {:.2f} frame {:.1f} "
            "ground {} slope {:.0f} deg code {} special {} y {:.1f} groundH {:.1f} speedY {:.2f} gravity {:.2f}",
            int(g_body->mCurProc), g_body->speedF, std::sqrt(d.x * d.x + d.z * d.z),
            g_body->mFrameCtrlUnder[ww::daPy_lk_c::UNDER_MOVE0_e].getRate(),
            g_body->mFrameCtrlUnder[ww::daPy_lk_c::UNDER_MOVE0_e].getFrame(),
            g_body->mAcch.ChkGroundHit() ? "hit" : "air", std::acos(std::min(1.0f, ny)) * 57.2958f, gcode, scode, g_body->current.pos.y,
            g_body->mAcch.GetGroundH(), g_body->speed.y, g_body->gravity);
    }
    copy_pose(alink, g_body);
    alink->attention_info.position = g_body->attention_info.position;
    alink->eyePos = g_body->eyePos;
    const char* why = nullptr;
    if (ww_take_handoff_request(&why)) {
        mods::log::info("WW Link hands over to TP: {}", why ? why : "");
        return false;
    }
    return true;
}

// TP's code ran Link this frame: the body follows so WW Link resumes from there.
void ww_body_follow(daAlink_c* alink) {
    if (!g_body) return;
    copy_pose(g_body, alink);
}

J3DModel* ww_body_model() { return g_body ? g_body->mpCLModel : nullptr; }

// The body is not a TP process: its scene state (collision, events, resources) went away with
// the old scene, so only its memory is released here (tww's playerDelete would touch that state).
void ww_body_destroy() {
    if (g_body) {
        if (g_body->heap) mDoExt_destroySolidHeap(g_body->heap);
        g_body = nullptr;
    }
    if (g_bodyMem) {
        if (g_hdLink.heap()) g_hdLink.heap()->free(g_bodyMem);
        g_bodyMem = nullptr;
    }
    g_bodyFailed = false;
    g_owner = fpcM_ERROR_PROCESS_ID_e;
    ww_bridge_set(nullptr, nullptr);
}

}  // namespace zm
