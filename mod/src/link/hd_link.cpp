// Standard headers first: the game headers redefine NULL, which MSVC's <chrono> does not survive.
#include <algorithm>
#include <cmath>
#include <cstdio>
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
#include "m_Do/m_Do_ext.h"
#include "m_Do/m_Do_mtx.h"

namespace zm {

HdLink g_hdLink;

namespace {

// Heap for HD Link's models and animations (the converted files stay resident: J3D points into them).
constexpr u32 kHeapSize = 24 * 1024 * 1024;

struct HeapScope {
    JKRHeap* prev;
    explicit HeapScope(JKRHeap* h) : prev(h->becomeCurrentHeap()) {}
    ~HeapScope() { prev->becomeCurrentHeap(); }
};

}  // namespace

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
    mCl = mDoExt_J3DModel__create(mClData, 0x80000, 0x11000084);
    if (!mCl) {
        error = "could not create the HD Link model";
        unload();
        return false;
    }
    mods::log::info("HD Link loaded: {} joints, {} materials, {} shapes", mClData->getJointNum(),
        mClData->getMaterialNum(), mClData->getShapeNum());
    return true;
}

void HdLink::unload() {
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
