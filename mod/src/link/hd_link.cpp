// Standard headers first: the game headers redefine NULL, which MSVC's <chrono> does not survive.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>

#include "link/hd_link.hpp"

#include "mod.hpp"

#include "JSystem/J3DGraphAnimator/J3DModel.h"
#include "JSystem/J3DGraphLoader/J3DAnmLoader.h"
#include "JSystem/J3DGraphLoader/J3DModelLoader.h"
#include "JSystem/JKernel/JKRExpHeap.h"
#include "d/actor/d_a_alink.h"
#include "d/d_com_inf_game.h"
#include "d/d_kankyo.h"
#include "d/d_resorce.h"
#include "d/d_camera.h"
#include "m_Do/m_Do_ext.h"
#include "m_Do/m_Do_mtx.h"

namespace zm {

HdLink g_hdLink;

namespace {

// Heap for HD Link's models and animations (the converted files stay resident: J3D points into them).
constexpr u32 kHeapSize = 24 * 1024 * 1024;

// Face brightness relative to TP's lighting (WW faces read a little brighter than the body).
constexpr float kFaceToneScale = 1.15f;

// cl joint indices (tww's CL_JNT_CL_EYE_e / CL_JNT_CL_MAYU_e) and how far the eyes/brows move
// toward the camera (units = cm; the fringe sits about 2-4 units in front of the eyes).
constexpr int kJntClEye = 0x13;
constexpr int kJntClMayu = 0x15;
constexpr f32 kFaceOverlayLift = 7.0f;

struct HeapScope {
    JKRHeap* prev;
    explicit HeapScope(JKRHeap* h) : prev(h->becomeCurrentHeap()) {}
    ~HeapScope() { prev->becomeCurrentHeap(); }
};

}  // namespace

static int face_overlay_lift_cb(J3DJoint* joint, int timing);

HdLink::HdLink() : mBck(std::make_unique<mDoExt_bckAnm>()), mToonLight(std::make_unique<J3DLightObj>()) {}
HdLink::~HdLink() = default;

uint8_t* HdLink::load_file(const std::string& path, size_t& size) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return nullptr;
    std::fseek(f, 0, SEEK_END);
    size = size_t(std::ftell(f));
    std::fseek(f, 0, SEEK_SET);
    auto* buf = static_cast<uint8_t*>(mHeap->alloc(u32(size), 32));
    if (buf && std::fread(buf, 1, size, f) != size) {
        mHeap->free(buf);
        buf = nullptr;
    }
    std::fclose(f);
    if (buf) mFiles.push_back({buf, size});
    return buf;
}

bool HdLink::load(const std::string& dir, std::string& error) {
    unload();
    mDir = dir;
    mHeap = JKRExpHeap::create(kHeapSize, mDoExt_getGameHeap(), false);
    if (!mHeap) {
        error = "not enough memory for HD Link";
        return false;
    }
    HeapScope scope(mHeap);
    size_t size = 0;
    uint8_t* bmd = load_file(dir + "/models/cl.bmd", size);
    if (!bmd) {
        error = "missing " + dir + "/models/cl.bmd";
        unload();
        return false;
    }
    // Same path as TP's own 'BMDR' models: load, material anims, light mask, shared display lists.
    mClData = dRes_info_c::loaderBasicBmd('BMDR', bmd);
    if (!mClData) {
        error = "TP's J3D loader rejected cl.bmd";
        unload();
        return false;
    }
    // differed DL flags: TP's usual 0x11000084 (TEV regs, fog, ambient, lights) + MatColor (flat face tone)
    mCl = mDoExt_J3DModel__create(mClData, 0x80000, 0x11000085);
    if (!mCl) {
        error = "could not create the HD Link model";
        unload();
        return false;
    }
    mClData->getJointNodePointer(kJntClEye)->setCallBack(face_overlay_lift_cb);
    mClData->getJointNodePointer(kJntClMayu)->setCallBack(face_overlay_lift_cb);
    // Wind Waker's extra eye/brow variants (eye*damA/B, mayu*damA/B) serve its EFB-alpha trick;
    // with the joint lift only the base variant draws.
    for (u16 i = 0; i < mClData->getMaterialNum(); i++) {
        const char* name = mClData->getMaterialName()->getName(i);
        J3DMaterial* m = mClData->getMaterialNodePointer(i);
        // Keep damB (Wind Waker's complete "ZOffNone" eye/brow, here depth-tested and lifted toward
        // the camera); the base and damA variants only work with the EFB-alpha trick.
        const bool eyeOrBrow = !std::strncmp(name, "eye", 3) || !std::strncmp(name, "mayu", 4);
        if (eyeOrBrow && !std::strstr(name, "damB") && m->getShape()) m->getShape()->hide();
        if (!std::strcmp(name, "face") || !std::strcmp(name, "mouth")) mFaceMats.push_back(m);
    }
    mods::log::info("HD Link loaded: {} joints, {} materials, {} shapes", mClData->getJointNum(),
        mClData->getMaterialNum(), mClData->getShapeNum());
    return true;
}

void HdLink::unload() {
    mFaceMats.clear();
    mAnims.clear();
    mCurAnim.clear();
    mCl = nullptr;
    mClData = nullptr;
    mFiles.clear();
    if (mHeap) {
        mHeap->destroy();
        mHeap = nullptr;
    }
}

J3DAnmTransform* HdLink::anim(const std::string& name) {
    auto it = mAnims.find(name);
    if (it != mAnims.end()) return it->second;
    if (!mHeap) return nullptr;
    HeapScope scope(mHeap);
    size_t size = 0;
    uint8_t* bck = load_file(mDir + "/anims/" + name + ".bck", size);
    J3DAnmTransform* a = bck ? (J3DAnmTransform*)J3DAnmLoaderDataBase::load(bck) : nullptr;
    if (!a) mods::log::warn("HD Link: animation '{}' did not load", name);
    mAnims[name] = a;
    return a;
}

bool HdLink::play(const std::string& name, float rate, bool loop, float morf) {
    (void)morf;
    if (!mCl) return false;
    if (name == mCurAnim) {
        mBck->setPlaySpeed(rate);
        return true;
    }
    J3DAnmTransform* a = anim(name);
    if (!a) return false;
    HeapScope scope(mHeap);
    if (!mBck->init(a, TRUE, loop ? J3DFrameCtrl::EMode_LOOP : J3DFrameCtrl::EMode_NONE, rate, 0, -1, mCurAnim.empty() ? false : true)) {
        return false;
    }
    mCurAnim = name;
    return true;
}

void HdLink::choose_anim_from(daAlink_c* link) {
    const float speed = std::fabs(link->speedF);
    if (link->speed.y < -8.0f && !link->mLinkAcch.ChkGroundHit()) {
        play("fall", 1.0f, true, 5.0f);
    } else if (speed < 1.0f) {
        play("waits", 1.0f, true, 5.0f);
    } else if (speed < 9.0f) {
        play("walk", std::max(0.5f, speed / 5.0f), true, 5.0f);
    } else {
        play("dash", std::max(0.8f, speed / 17.0f), true, 5.0f);
    }
}

void HdLink::calc(daAlink_c* link) {
    if (!mCl) return;
    mDoMtx_stack_c::transS(link->current.pos.x, link->current.pos.y, link->current.pos.z);
    mDoMtx_stack_c::YrotM(link->shape_angle.y);
    mCl->setBaseTRMtx(mDoMtx_stack_c::get());
    if (!mCurAnim.empty()) {
        mBck->play();
        mBck->entry(mClData);
    }
    mCl->calc();
    static int s_tick = 0;
    if (s_tick++ % 150 == 0) {
        // dev: where the feet land relative to Link's position (ground)
        auto y = [&](int j) { return mCl->getAnmMtx(j)[1][3] - link->current.pos.y; };
        mods::log::info("HD Link pose: root {:.1f} Lfoot {:.1f} Ltoe {:.1f} Rfoot {:.1f} Rtoe {:.1f} anim {}", y(0), y(34),
            y(35), y(39), y(40), mCurAnim);
    }
}

// Eyes and brows (rigid on cl_eye / cl_mayu) move a few units toward the camera so they read over
// the hair fringe, as Wind Waker draws them, while the world still occludes them normally. Runs as a
// J3D joint callback, so it applies whenever J3D recomputes the joint matrices (calc runs again in
// mDoExt_modelUpdateDL).
static int face_overlay_lift_cb(J3DJoint* joint, int timing) {
    if (timing != 0) return 1;
    camera_class* cam = (camera_class*)dComIfGp_getCamera(0);
    if (!cam) return 1;
    MtxP m = j3dSys.getModel()->getAnmMtx(joint->getJntNo());
    const cXyz eye = cam->view.lookat.eye;
    cXyz d(eye.x - m[0][3], eye.y - m[1][3], eye.z - m[2][3]);
    const f32 len = d.abs();
    if (len < 1.0f) return 1;
    d *= kFaceOverlayLift / len;
    m[0][3] += d.x;
    m[1][3] += d.y;
    m[2][3] += d.z;
    static int s_dbg = 0;
    if (s_dbg++ % 300 == 0) {
        mods::log::info("eye lift joint {} at ({:.1f},{:.1f},{:.1f}) by ({:.1f},{:.1f},{:.1f})", int(joint->getJntNo()),
            m[0][3], m[1][3], m[2][3], d.x, d.y, d.z);
    }
    return 1;
}

void HdLink::draw(daAlink_c* link) {
    if (!mCl) return;
    g_env_light.settingTevStruct(10, &link->current.pos, &link->tevStr);
    g_env_light.setLightTevColorType_MAJI(mClData, &link->tevStr);

    // Light 1: the room's main light at unit strength, for the toon ramp lookup (channel 1).
    J3DLightInfo& toon = *mToonLight->getLightInfo();
    toon = *link->tevStr.mLightObj.getLightInfo();
    toon.mColor = GXColor{255, 255, 255, 255};
    toon.mCosAtten = {1.0f, 0.0f, 0.0f};
    toon.mDistAtten = {1.0f, 0.0f, 0.0f};
    for (u16 i = 0; i < mClData->getMaterialNum(); i++) {
        J3DMaterial* m = mClData->getMaterialNodePointer(i);
        m->setLight(1, mToonLight.get());
    }
    // Flat face tone: TP's ambient plus its main light at TP's 4x lighting scale.
    {
        const GXColor lc = link->tevStr.mLightObj.getLightInfo()->mColor;
        const GXColorS10 amb = link->tevStr.AmbCol;
        auto ch = [](int a, int l) { return u8(std::clamp(int((a + l) * 4.0f * kFaceToneScale), 0, 255)); };
        const J3DGXColor tone(GXColor{ch(amb.r, lc.r), ch(amb.g, lc.g), ch(amb.b, lc.b), 255});
        for (J3DMaterial* m : mFaceMats) m->getColorBlock()->setMatColor(0, &tone);
    }
    static int s_logTick = 0;
    if (s_logTick++ % 300 == 0) {
        const GXColor lc = link->tevStr.mLightObj.getLightInfo()->mColor;
        const GXColorS10 amb = link->tevStr.AmbCol;
        mods::log::info("HD Link light: amb ({},{},{}) light0 ({},{},{}) type {}", amb.r, amb.g, amb.b, lc.r, lc.g, lc.b,
            link->tevStr.Type);
    }
    mDoExt_modelUpdateDL(mCl);
}

}  // namespace zm
