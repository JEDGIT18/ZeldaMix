// HdLink (hd_link.hpp): HD Link's model loaded, posed and drawn with TP's
// lights, his face overlay lift, the lantern light, and the J3DMatPacket::draw
// hook that gives TP its lights back after his materials. Dev light traces.
//
// Standard headers first: the game headers redefine NULL, which MSVC's <chrono>
// does not survive.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>  // NOLINT(build/c++17): STYLE.md exception 7

#include <string>
#include <utility>
#include <vector>
#include "link/hd_link.hpp"

#include "mod.hpp"

#include "mods/svc/hook.hpp"

#include "JSystem/J3DGraphAnimator/J3DModel.h"
#include "JSystem/J3DGraphBase/J3DPacket.h"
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
#include "SSystem/SComponent/c_counter.h"

// After each material of his draws (J3DMatPacket::draw), TP's global lights are
// put back (below).
DEFINE_HOOK_SYMBOL("J3DMatPacket::draw", void(J3DMatPacket*), MatPacketDraw);

namespace zm {

HdLink g_hd_link;

namespace {
// What lantern_light_set gave last: on, TP's flame point, and the point his
// materials take the lantern light from.
struct {
  bool on = false;
  cXyz flame, at;
} g_lantern_light;
}  // namespace

void lantern_light_set(bool on, const float* flame, const float* at) {
  g_lantern_light.on = on;
  if (flame) {
    g_lantern_light.flame.set(flame[0], flame[1], flame[2]);
  }
  if (at) {
    g_lantern_light.at.set(at[0], at[1], at[2]);
  }
}

namespace {

// Heap for HD Link's models and animations (the converted files stay resident:
// J3D points into them), taken from TP's game heap (about 88 MB on PC, shared
// with every actor). cl takes about 4 MB; the rest holds WW Link's other models
// and resources (child heap in ww/resources.cpp).
constexpr u32 kHeapSize = 28 * 1024 * 1024;

// cl joint indices (tww's CL_JNT_CL_EYE_e / CL_JNT_CL_MAYU_e) and how far the
// eyes/brows move toward the camera (units = cm; the fringe sits about 2-4
// units in front of the eyes).
constexpr int kJntClEye = 0x13;
constexpr int kJntClMayu = 0x15;
constexpr f32 kFaceOverlayLift = 7.0f;

// Makes a heap the current JKR heap for its scope, then puts the previous one
// back.
struct HeapScope {
  JKRHeap* prev;
  explicit HeapScope(JKRHeap* h) : prev(h->becomeCurrentHeap()) {}
  ~HeapScope() { prev->becomeCurrentHeap(); }
};

}  // namespace

// cl's eye and brow joint callback (defined below).
static int face_overlay_lift_cb(J3DJoint* joint, int timing);

HdLink::HdLink()
    : bck_(std::make_unique<mDoExt_bckAnm>()),
      toon_light_(std::make_unique<J3DLightObj>()),
      own_lights_(std::make_unique<J3DLightObj[]>(6)) {}
HdLink::~HdLink() = default;
J3DLightObj* HdLink::own_light(int k) const { return &own_lights_[k]; }

uint8_t* HdLink::load_file(const std::string& path, size_t& size) {
  std::FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) {
    return nullptr;
  }
  std::fseek(f, 0, SEEK_END);
  size = static_cast<size_t>(std::ftell(f));
  std::fseek(f, 0, SEEK_SET);
  auto* buf = static_cast<uint8_t*>(heap_->alloc(static_cast<u32>(size), 32));
  if (buf && std::fread(buf, 1, size, f) != size) {
    heap_->free(buf);
    buf = nullptr;
  }
  std::fclose(f);
  if (buf) {
    files_.push_back({buf, size});
  }
  return buf;
}

bool HdLink::load(const std::string& dir, std::string& error) {
  unload();
  dir_ = dir;
  heap_ = JKRExpHeap::create(kHeapSize, mDoExt_getGameHeap(), false);
  if (!heap_) {
    error = "not enough memory for HD Link";
    return false;
  }
  HeapScope scope(heap_);
  size_t size = 0;
  uint8_t* bmd = load_file(dir + "/models/cl.bmd", size);
  if (!bmd) {
    error = "missing " + dir + "/models/cl.bmd";
    unload();
    return false;
  }
  // Same path as TP's own 'BMDR' models: load, material anims, light mask,
  // shared display lists.
  cl_data_ = dRes_info_c::loaderBasicBmd('BMDR', bmd);
  if (!cl_data_) {
    error = "TP's J3D loader rejected cl.bmd";
    unload();
    return false;
  }
  // differed DL flags: TP's usual 0x11000084 (TEV regs, fog, ambient, lights) +
  // MatColor (flat face tone)
  cl_ = mDoExt_J3DModel__create(cl_data_, 0x80000, 0x11000085);
  if (!cl_) {
    error = "could not create the HD Link model";
    unload();
    return false;
  }
  cl_data_->getJointNodePointer(kJntClEye)->setCallBack(face_overlay_lift_cb);
  cl_data_->getJointNodePointer(kJntClMayu)->setCallBack(face_overlay_lift_cb);
  // Wind Waker's extra eye/brow variants (eye*damA/B, mayu*damA/B) serve its
  // EFB-alpha trick; with the joint lift only the base variant draws.
  for (u16 i = 0; i < cl_data_->getMaterialNum(); ++i) {
    const char* name = cl_data_->getMaterialName()->getName(i);
    J3DMaterial* m = cl_data_->getMaterialNodePointer(i);
    // Keep the base eye/brow (the variant that carries the pupil texture),
    // depth-tested and lifted toward the camera; damA/damB only serve Wind
    // Waker's EFB-alpha trick.
    const bool eye_or_brow =
        !std::strncmp(name, "eye", 3) || !std::strncmp(name, "mayu", 4);
    if (eye_or_brow && std::strstr(name, "dam") && m->getShape()) {
      m->getShape()->hide();
    }
  }
  mods::log::info("HD Link loaded: {} joints, {} materials, {} shapes",
                  cl_data_->getJointNum(), cl_data_->getMaterialNum(),
                  cl_data_->getShapeNum());
  return true;
}

void HdLink::unload() {
  anims_.clear();
  cur_anim_.clear();
  cl_ = nullptr;
  cl_data_ = nullptr;
  files_.clear();
  if (heap_) {
    heap_->destroy();
    heap_ = nullptr;
  }
}

J3DAnmTransform* HdLink::anim(const std::string& name) {
  auto it = anims_.find(name);
  if (it != anims_.end()) {
    return it->second;
  }
  if (!heap_) {
    return nullptr;
  }
  HeapScope scope(heap_);
  size_t size = 0;
  uint8_t* bck = load_file(dir_ + "/anims/" + name + ".bck", size);
  J3DAnmTransform* a =
      bck ? static_cast<J3DAnmTransform*>(J3DAnmLoaderDataBase::load(bck))
          : nullptr;
  if (!a) {
    mods::log::warn("HD Link: animation '{}' did not load", name);
  }
  anims_[name] = a;
  return a;
}

bool HdLink::play(const std::string& name, float rate, bool loop, float morf) {
  (void)morf;
  if (!cl_) {
    return false;
  }
  if (name == cur_anim_) {
    bck_->setPlaySpeed(rate);
    return true;
  }
  J3DAnmTransform* a = anim(name);
  if (!a) {
    return false;
  }
  HeapScope scope(heap_);
  if (!bck_->init(a, TRUE,
                  loop ? J3DFrameCtrl::EMode_LOOP : J3DFrameCtrl::EMode_NONE,
                  rate, 0, -1, cur_anim_.empty() ? false : true)) {
    return false;
  }
  cur_anim_ = name;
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
  if (!cl_) {
    return;
  }
  mDoMtx_stack_c::transS(link->current.pos.x, link->current.pos.y,
                         link->current.pos.z);
  mDoMtx_stack_c::YrotM(link->shape_angle.y);
  cl_->setBaseTRMtx(mDoMtx_stack_c::get());
  if (!cur_anim_.empty()) {
    bck_->play();
    bck_->entry(cl_data_);
  }
  cl_->calc();
}

// Eyes and brows (rigid on cl_eye / cl_mayu) move a few units toward the camera
// so they read over the hair fringe, as Wind Waker draws them, while the world
// still occludes them normally. Runs as a J3D joint callback, so it applies
// whenever J3D recomputes the joint matrices (WW's calc in execute).
const float* g_face_lift_eye = nullptr;
bool g_face_lift_off = false;  // (ww_sand.inc: his face under TP's sand)
static int face_overlay_lift_cb(J3DJoint* joint, int timing) {
  if (timing != 0 || g_face_lift_off) {
    return 1;
  }
  camera_class* cam = static_cast<camera_class*>(dComIfGp_getCamera(0));
  if (!cam && !g_face_lift_eye) {
    return 1;
  }
  MtxP m = j3dSys.getModel()->getAnmMtx(joint->getJntNo());
  const cXyz eye =
      g_face_lift_eye
          ? cXyz(g_face_lift_eye[0], g_face_lift_eye[1], g_face_lift_eye[2])
          : cam->view.lookat.eye;
  cXyz d(eye.x - m[0][3], eye.y - m[1][3], eye.z - m[2][3]);
  const f32 len = d.abs();
  if (len < 1.0f) {
    return 1;
  }
  d *= kFaceOverlayLift / len;
  m[0][3] += d.x;
  m[1][3] += d.y;
  m[2][3] += d.z;
  return 1;
}

void HdLink::draw(daAlink_c* link) { draw_model(link, cl_); }

// dev (ZM_DEV_MATDUMP=1): each model's materials once - colour channels, TEV
// stages (raw GX fields), K selects, material / ambient colours - TP Link's
// beside his (how TP Link's lighting reaches the screen)
void dev_mat_dump(J3DModelData* data, const char* who) {
  static const bool kDevMatDumpOn = std::getenv("ZM_DEV_MATDUMP") != nullptr;
  // (each model once per who: before / after a change)
  static std::vector<std::pair<J3DModelData*, char>> s_done;
  const std::pair<J3DModelData*, char> key(data, who[0]);
  if (!kDevMatDumpOn || data == nullptr ||
      std::find(s_done.begin(), s_done.end(), key) != s_done.end()) {
    return;
  }
  s_done.push_back(key);
  for (u16 i = 0; i < data->getMaterialNum() && i < 40; ++i) {
    J3DMaterial* m = data->getMaterialNodePointer(i);
    const char* name =
        data->getMaterialName() ? data->getMaterialName()->getName(i) : "?";
    J3DColorBlock* cb = m->getColorBlock();
    J3DTevBlock* tb = m->getTevBlock();
    std::string chans;
    for (u32 c = 0;
         cb && c < 4 && c < static_cast<u32>(cb->getColorChanNum()) * 2; ++c) {
      J3DColorChan* ch = cb->getColorChan(c);
      if (ch) {
        chans += fmt::format(
            " ch{}[en {} mat {} amb {} mask {:#x} diff {} attn {}]", c,
            ch->getEnable(), ch->getMatSrc(), ch->getAmbSrc(),
            ch->getLightMask(), ch->getDiffuseFn(), ch->getAttnFn());
      }
    }
    J3DGXColor* mc = cb ? cb->getMatColor(0) : nullptr;
    J3DGXColor* ac = cb ? cb->getAmbColor(0) : nullptr;
    ::zm::dev(
        "matdump {} {} '{}': chans {}{} mat {} {} {} amb {} {} {}", who, i,
        name ? name : "?", cb ? static_cast<int>(cb->getColorChanNum()) : -1,
        chans, mc ? static_cast<int>(mc->r) : -1,
        mc ? static_cast<int>(mc->g) : -1, mc ? static_cast<int>(mc->b) : -1,
        ac ? static_cast<int>(ac->r) : -1, ac ? static_cast<int>(ac->g) : -1,
        ac ? static_cast<int>(ac->b) : -1);
    std::string regs;
    for (u32 k = 0; tb && k < 4; ++k) {
      J3DGXColorS10* c = tb->getTevColor(k);
      J3DGXColor* kc = tb->getTevKColor(k);
      if (c) {
        regs += fmt::format(" C{}({},{},{},{})", k, static_cast<int>(c->r),
                            static_cast<int>(c->g), static_cast<int>(c->b),
                            static_cast<int>(c->a));
      }
      if (kc) {
        regs += fmt::format(" K{}({},{},{},{})", k, static_cast<int>(kc->r),
                            static_cast<int>(kc->g), static_cast<int>(kc->b),
                            static_cast<int>(kc->a));
      }
    }
    ::zm::dev("matdump {} {}   regs{}", who, i, regs);
    std::string tex;
    J3DTexGenBlock* tg = m->getTexGenBlock();
    for (u32 c = 0; tg && c < tg->getTexGenNum() && tg->getTexCoord(c); ++c) {
      tex += fmt::format(" coord{}[type {} src {} mtx {}]", c,
                         static_cast<int>(tg->getTexCoord(c)->getTexGenType()),
                         static_cast<int>(tg->getTexCoord(c)->getTexGenSrc()),
                         static_cast<int>(tg->getTexCoord(c)->getTexGenMtx()));
    }
    J3DTexture* t = data->getTexture();
    const u32 slots = tb == nullptr             ? 0
                      : tb->getType() == 'TVB2' ? 2
                      : tb->getType() == 'TVB4' ? 4
                      : tb->getType() == 'TV16' ? 8
                                                : 1;
    for (u32 k = 0; t && k < slots; ++k) {
      const u16 no = tb->getTexNo(k);
      if (no == 0xFFFF || no >= t->getNum()) {
        continue;
      }
      const ResTIMG* r = t->getResTIMG(no);
      const char* n =
          data->getTextureName() ? data->getTextureName()->getName(no) : "?";
      tex +=
          fmt::format(" map{}[#{} {} {}x{} fmt {}]", k, static_cast<int>(no),
                      n ? n : "?", static_cast<int>(r->width),
                      static_cast<int>(r->height), static_cast<int>(r->format));
      if (r->format == 0 || r->format == 1) {  // I4 / I8: its mean level
        const u8* px = t->getImgDataPtr(no);
        const u32 cnt =
            static_cast<u32>(r->width) * static_cast<u32>(r->height);
        u64 sum = 0;
        for (u32 q = 0; q < cnt; ++q) {
          sum += r->format == 1
                     ? px[q]
                     : (q & 1 ? px[q / 2] & 15 : px[q / 2] >> 4) * 17;
        }
        if (cnt) {
          tex += fmt::format("(mean {})", static_cast<int>(sum / cnt));
        }
      }
    }
    ::zm::dev("matdump {} {}   tex{}", who, i, tex);
    for (u32 s = 0; tb && s < tb->getTevStageNum(); ++s) {
      J3DTevStage* st = tb->getTevStage(s);
      J3DTevOrder* o = tb->getTevOrder(s);
      const u8* r = reinterpret_cast<const u8*>(st);
      ::zm::dev(
          "matdump {} {}   stage {}: colorAB {:#04x} CD {:#04x} op {:#04x} | alphaAB {:#04x} op {:#04x} | ksel {:#04x} | order tex {} map {} chan {}",
          who, i, s, r[2], r[3], r[1], r[6], r[5],
          static_cast<int>(tb->getTevKColorSel(s)),
          o ? static_cast<int>(o->mTexCoord) : -1,
          o ? static_cast<int>(o->mTexMap) : -1,
          o ? static_cast<int>(o->mColorChan) : -1);
    }
  }
}

// dev (ZM_DEV_LIGHTTRACE=1): every 30 draws of his body, TP's lights on him
// (tevStr): each light's colour and its distance / attenuation at his eyes, the
// ambient, the lantern's flame point
void dev_light_trace(daAlink_c* link, const cXyz& eye_w) {
  static const bool kDevLightTraceOn =
      std::getenv("ZM_DEV_LIGHTTRACE") != nullptr;
  static int s_n = 0;
  if (!kDevLightTraceOn || link == nullptr || (s_n++ % 30) != 0) {
    return;
  }
  MtxP view = j3dSys.getViewMtx();
  if (view == nullptr) {
    return;
  }
  cXyz eye_v;
  cMtx_multVec(view, &eye_w, &eye_v);
  dKy_tevstr_c& t = link->tevStr;
  std::string s;
  auto one = [&](const char* nm, J3DLightObj& o) {
    J3DLightInfo* l = o.getLightInfo();
    if (l->mColor.r == 0 && l->mColor.g == 0 && l->mColor.b == 0) {
      return;
    }
    cXyz d(l->mLightPosition.x - eye_v.x, l->mLightPosition.y - eye_v.y,
           l->mLightPosition.z - eye_v.z);
    const f32 dist = d.abs();
    const f32 da = l->mDistAtten.x + l->mDistAtten.y * dist +
                   l->mDistAtten.z * dist * dist;
    s += fmt::format(
        " {}[{},{},{} d {:.0f} k {:.2g},{:.2g},{:.2g} cos {:.2g},{:.2g},{:.2g} attn {:.2f}]",
        nm, l->mColor.r, l->mColor.g, l->mColor.b, dist, l->mDistAtten.x,
        l->mDistAtten.y, l->mDistAtten.z, l->mCosAtten.x, l->mCosAtten.y,
        l->mCosAtten.z, da > 0.0f ? 1.0f / da : -1.0f);
  };
  one("L0", t.mLightObj);
  for (int i = 0; i < 6; ++i) {
    char nm[4] = {'L', static_cast<char>('2' + i), 0, 0};
    one(nm, t.mLights[i]);
  }
  {
    J3DLightInfo* l0 = t.mLightObj.getLightInfo();
    cXyz d(l0->mLightPosition.x - eye_v.x, l0->mLightPosition.y - eye_v.y,
           l0->mLightPosition.z - eye_v.z);
    const f32 n = d.abs();
    if (n > 0.0f) {
      d *= 1.0f / n;
    }
    if (camera_class* cam = static_cast<camera_class*>(dComIfGp_getCamera(0))) {
      cXyz c = cam->view.lookat.eye - link->current.pos;
      c.y = 0.0f;
      const f32 cn = c.abs();
      if (cn > 0.0f) {
        c *= 1.0f / cn;
      }
      cXyz a = g_lantern_light.at - link->current.pos;
      a.y = 0.0f;
      s += fmt::format(" | yaw {:#x} cam.fw {:.2f} light.cam {:.1f}",
                       static_cast<u16>(link->shape_angle.y),
                       c.x * cM_ssin(link->shape_angle.y) +
                           c.z * cM_scos(link->shape_angle.y),
                       a.x * c.x + a.z * c.z);
    }
    s += fmt::format(
        " | L0dir(view) {:.2f},{:.2f},{:.2f} col {},{},{} p32c {:.0f},{:.0f},{:.0f} posW {:.0f},{:.0f},{:.0f} shadow {:.2f}",
        d.x, d.y, d.z, l0->mColor.r, l0->mColor.g, l0->mColor.b,
        t.field_0x32c.x, t.field_0x32c.y, t.field_0x32c.z, t.mLightPosWorld.x,
        t.mLightPosWorld.y, t.mLightPosWorld.z, t.field_0x344);
  }
  ::zm::dev(
      "lighttrace type {} amb {},{},{} kcol {},{},{} C0 {},{},{} lit {} flame {:.0f},{:.0f},{:.0f} eye {:.0f},{:.0f},{:.0f}:{}",
      static_cast<int>(t.Type), t.AmbCol.r, t.AmbCol.g, t.AmbCol.b,
      t.TevKColor.r, t.TevKColor.g, t.TevKColor.b, t.TevColor.r, t.TevColor.g,
      t.TevColor.b, link->checkNoResetFlg2(daPy_py_c::FLG2_UNK_1) ? 1 : 0,
      link->mKandelaarFlamePos.x, link->mKandelaarFlamePos.y,
      link->mKandelaarFlamePos.z, eye_w.x, eye_w.y, eye_w.z, s);
}

// lab (ZM_DEV_HOUR=h): the time of day set to h o'clock once, as Link is first
// drawn (lighting checks: noon, dusk, night in the same spot); TP Link's lab
// too
void dev_lab_hour() {
  static const char* s_hour = std::getenv("ZM_DEV_HOUR");
  static bool s_done = false;
  if (s_hour == nullptr || s_done) {
    return;
  }
  s_done = true;
  dComIfGs_setTime(static_cast<f32>(std::atof(s_hour)) * 15.0f);
  ::zm::dev("lab: time of day {} h ({:.0f})", s_hour, dComIfGs_getTime());
}

// The toon band's light (GX light 1): it took light 0's direction, and light 0
// is black in dark rooms, caves and lava rooms (the light on him there is one
// of 2..7). Where light 0 doesn't light him, it comes from the strongest
// of 2..7 after their attenuation; the direction eased over a few frames (world
// space) so the band doesn't jump when another light becomes the strongest.
static f32 s_toon_key_min = [] {
  // dev: 0 = always the strongest light
  const char* v = std::getenv("ZM_DEV_TOONKEYMIN");
  // (light 0's luminance at him, 0..1: about 5 / 255)
  return v ? static_cast<f32>(std::atof(v)) : 0.02f;
}();
void HdLink::aim_toon_light(daAlink_c* link) {
  MtxP view = j3dSys.getViewMtx();
  if (view == nullptr) {
    return;
  }
  cXyz pw = link->current.pos, p;
  pw.y += 40.0f;  // his chest
  cMtx_multVec(view, &pw, &p);
  auto strength = [&](const J3DLightInfo& l) {
    const f32 lum =
        (0.299f * l.mColor.r + 0.587f * l.mColor.g + 0.114f * l.mColor.b) /
        255.0f;
    if (lum <= 0.0f) {
      return 0.0f;
    }
    cXyz d(l.mLightPosition.x - p.x, l.mLightPosition.y - p.y,
           l.mLightPosition.z - p.z);
    const f32 dist = d.abs();
    if (dist < 0.001f) {
      return lum;
    }
    d *= 1.0f / dist;
    const f32 c =
        std::max(0.0f, d.x * l.mLightDirection.x + d.y * l.mLightDirection.y +
                           d.z * l.mLightDirection.z);
    const f32 ca = l.mCosAtten.x + l.mCosAtten.y * c + l.mCosAtten.z * c * c;
    const f32 da =
        l.mDistAtten.x + l.mDistAtten.y * dist + l.mDistAtten.z * dist * dist;
    return da > 0.0f ? lum * std::max(0.0f, ca) / da : 0.0f;
  };
  // light 0 while it lights him at all (daylight: TP's own toon-ish key light,
  // as before); where it is black (dark rooms, caves, night) the strongest
  // of 2..7
  const J3DLightInfo* best = link->tevStr.mLightObj.getLightInfo();
  f32 best_s = strength(*best);
  if (best_s < s_toon_key_min) {
    for (int k = 0; k < 6; ++k) {
      const f32 sk = strength(*own_lights_[k].getLightInfo());
      if (sk > best_s) {
        best_s = sk, best = own_lights_[k].getLightInfo();
      }
    }
  }
  // its direction from him, view -> world (the view rotation's transpose)
  cXyz dv(best->mLightPosition.x - p.x, best->mLightPosition.y - p.y,
          best->mLightPosition.z - p.z);
  if (dv.abs() < 0.001f) {
    return;
  }
  dv.normalize();
  cXyz dw(view[0][0] * dv.x + view[1][0] * dv.y + view[2][0] * dv.z,
          view[0][1] * dv.x + view[1][1] * dv.y + view[2][1] * dv.z,
          view[0][2] * dv.x + view[1][2] * dv.y + view[2][2] * dv.z);
  const u32 frame = static_cast<u32>(g_Counter.mCounter0);
  cXyz cur(toon_dir_[0], toon_dir_[1], toon_dir_[2]);
  if (!toon_aimed_) {
    cur = dw;
  } else if (frame != toon_frame_) {
    cur = cur * 0.8f + dw * 0.2f;  // eased (about 10 frames)
    if (cur.abs() < 0.001f) {
      cur = dw;
    }
    cur.normalize();
  }
  toon_dir_[0] = cur.x, toon_dir_[1] = cur.y, toon_dir_[2] = cur.z;
  toon_frame_ = frame;
  toon_aimed_ = true;
}

void HdLink::draw_model(daAlink_c* link, J3DModel* model, bool update, bool lit,
                        const char* only_material) {
  if (!model) {
    return;
  }
  J3DModelData* data = model->getModelData();
  dev_mat_dump(data, "WW");
  if (link && link->mpLinkModel) {
    dev_mat_dump(link->mpLinkModel->getModelData(), "TP");
  }
  if (lit) {
    dev_lab_hour();
    g_env_light.settingTevStruct(light_type_, &link->current.pos,
                                 &link->tevStr);
    // TP's lantern light (env light slot 0, dKy_WolfEyeLight_set) lights him
    // from where TP Link carries it (g_lantern_light); the world keeps it at
    // the flame
    BOSS_LIGHT& lantern = g_env_light.field_0x0c18[0];
    const cXyz lantern_was = lantern.mPos;
    const bool move_lantern = g_lantern_light.on && lantern.field_0x26 == 1 &&
                              lantern.mPos.abs(g_lantern_light.flame) < 0.5f;
    if (move_lantern) {
      lantern.mPos = g_lantern_light.at;
    }
    g_env_light.setLightTevColorType_MAJI(data, &link->tevStr);
    if (move_lantern) {
      lantern.mPos = lantern_was;
    }
    // TP's actor lights 2..7 (room lights, the lantern) for him: WW made his
    // models with WW's diff flags (0x37221222: light objects 0 and 1 only; TP
    // Link's models load all 8, 0x11000084), so GX lights 2..7 were whatever
    // TP's background had loaded (dKy_GlobalLight_set: TP's BG light set, not
    // TP Link's; lights set for him never reached him). His materials take a
    // copy of TP's lights as set for him now; each of his material packets
    // loads them before it draws (on_mat_packet_draw).
    for (int k = 0; k < 6; ++k) {
      *own_lights_[k].getLightInfo() = *link->tevStr.mLights[k].getLightInfo();
    }
    // TP's scene ambient for him (setLightTevColorType_MAJI_sub: tevStr.AmbCol,
    // per light type), as TP Link gets it each frame: his models' diff flags
    // (0x37221222) don't reload the ambient register, so the converter bakes
    // his channel ambient to black and his toon materials add it in their TEV
    // from C2 (marked by C2 alpha 0x7A)
    J3DGXColor* tp_amb =
        data->getMaterialNodePointer(0)->getColorBlock()->getAmbColor(0);
    const J3DGXColorS10 amb = {
        GXColorS10{static_cast<s16>(tp_amb ? tp_amb->r : 50),
                   static_cast<s16>(tp_amb ? tp_amb->g : 50),
                   static_cast<s16>(tp_amb ? tp_amb->b : 50), 0x7A}};
    for (u16 i = 0; i < data->getMaterialNum(); ++i) {
      J3DMaterial* m = data->getMaterialNodePointer(i);
      for (int k = 0; k < 6; ++k) {
        m->setLight(k + 2, &own_lights_[k]);
      }
      J3DTevBlock* tb = m->getTevBlock();
      J3DGXColorS10* c2 = tb ? tb->getTevColor(2) : nullptr;
      if (c2 != nullptr && c2->a == 0x7A) {
        tb->setTevColor(2, amb);
      }
      J3DGXColor* k3 = tb ? tb->getTevKColor(3) : nullptr;
      // bottle liquid, ice-arrow ice: TP's ambient in K3
      if (k3 != nullptr && k3->a == 0x7A) {
        J3DGXColor a;
        a.r = static_cast<u8>(amb.r), a.g = static_cast<u8>(amb.g),
        a.b = static_cast<u8>(amb.b), a.a = 0x7A;
        tb->setTevKColor(3, &a);
      }
    }
    aim_toon_light(link);
    // his body (WW's own instance of cl)
    if (data == cl_data_ && only_material == nullptr) {
      MtxP e = model->getAnmMtx(kJntClEye);
      dev_light_trace(link, cXyz(e[0][3], e[1][3], e[2][3]));
    }
  }

  // Light 1: a unit-strength light from the strongest of TP's lights on him
  // (aim_toon_light), for the toon ramp lookup (channel 1).
  J3DLightInfo& toon = *toon_light_->getLightInfo();
  toon = *link->tevStr.mLightObj.getLightInfo();
  toon.mColor = GXColor{255, 255, 255, 255};
  toon.mCosAtten = {1.0f, 0.0f, 0.0f};
  toon.mDistAtten = {1.0f, 0.0f, 0.0f};
  if (toon_aimed_) {
    MtxP view = j3dSys.getViewMtx();
    cXyz pw = link->current.pos, pv, dv;
    pw.y += 40.0f;
    cMtx_multVec(view, &pw, &pv);
    const f32* w = toon_dir_;
    dv.set(view[0][0] * w[0] + view[0][1] * w[1] + view[0][2] * w[2],
           view[1][0] * w[0] + view[1][1] * w[1] + view[1][2] * w[2],
           view[2][0] * w[0] + view[2][1] * w[1] + view[2][2] * w[2]);
    toon.mLightPosition = pv + dv * 10000.0f;
  }
  // GX light 1 is TP's background "active light" (a BG part's lamp, black when
  // there is none), loaded once for the scene (dKy_GlobalLight_set) and never
  // per material: what his materials load there stays for everything TP draws
  // after them, so on_mat_packet_draw puts TP's back.
  for (u16 i = 0; i < data->getMaterialNum(); ++i) {
    J3DMaterial* m = data->getMaterialNodePointer(i);
    m->setLight(1, toon_light_.get());
  }
  if (update) {
    mDoExt_modelUpdateDL(model);
  } else {
    // WW set some joint matrices directly (setDrawHandModel); bring the view
    // matrices up to them
    model->viewCalc();
    if (only_material) {
      // only that material's shapes: J3D reads the hide flag at entry
      // (J3DJoint::entryIn), so the others are hidden for this entry and WW's
      // own visibility is put back right after
      std::vector<u8> was_hidden(data->getMaterialNum());
      for (u16 i = 0; i < data->getMaterialNum(); ++i) {
        J3DShape* sh = data->getMaterialNodePointer(i)->getShape();
        was_hidden[i] = sh->checkFlag(J3DShpFlag_Visible) ? 1 : 0;
        // only_material: one name or a comma-separated list
        const char* name = data->getMaterialName()->getName(i);
        bool keep = false;
        if (name) {
          const size_t n = std::strlen(name);
          for (const char* p = only_material; *p;) {
            const char* e = std::strchr(p, ',');
            const size_t len = e ? static_cast<size_t>(e - p) : std::strlen(p);
            if (len == n && std::strncmp(p, name, n) == 0) {
              keep = true;
            }
            p += len + (e ? 1 : 0);
          }
        }
        if (!keep) {
          sh->hide();
        }
      }
      mDoExt_modelEntryDL(model);
      for (u16 i = 0; i < data->getMaterialNum(); ++i) {
        J3DShape* sh = data->getMaterialNodePointer(i)->getShape();
        if (was_hidden[i]) {
          sh->hide();
        } else {
          sh->show();
        }
      }
    } else {
      mDoExt_modelEntryDL(model);
    }
  }
}

namespace {
// His materials load the toon light into GX light 1 (draw_model); TP lights its
// background and actors with that slot holding the scene's own light 1
// (dKy_GlobalLight_set: a BG part's lamp, black without one). Left as his white
// light, it washed out what TP drew after him (TP actors went pale, the ranch
// house's doorway glowed white; normal under TP Link). After each of his
// materials, TP's lights are loaded back, as TP itself does around its own
// special draws (dMdl_c::draw: dKy_setLight_again).
void on_mat_packet_draw(ModContext*, void* args, void*, void*) {
  J3DMatPacket* pkt = mods::arg<J3DMatPacket*>(args, 0);
  J3DMaterial* m = pkt->getMaterial();
  // his materials: TP's lights 2..7 as set for him (his packets' display lists
  // load lights 0 and 1 only)
  if (m && m->getColorBlock() &&
      m->getColorBlock()->getLight(2) == g_hd_link.own_light(0)) {
    for (int k = 0; k < 6; ++k) {
      const J3DLightInfo& l = *g_hd_link.own_light(k)->getLightInfo();
      GXLightObj o;
      GXInitLightPos(&o, l.mLightPosition.x, l.mLightPosition.y,
                     l.mLightPosition.z);
      // GXInitLightDir negates (Aurora GXLighting.cpp); TP's direction is
      // already in J3D's convention (J3DLightObj::load -> J3DGDSetLightDir, as
      // TP Link's materials load it): pass it negated
      GXInitLightDir(&o, -l.mLightDirection.x, -l.mLightDirection.y,
                     -l.mLightDirection.z);
      GXInitLightColor(&o, l.mColor);
      GXInitLightAttn(&o, l.mCosAtten.x, l.mCosAtten.y, l.mCosAtten.z,
                      l.mDistAtten.x, l.mDistAtten.y, l.mDistAtten.z);
      GXLoadLightObjImm(&o, static_cast<GXLightID>(1 << (k + 2)));
    }
  }
  MatPacketDraw::g_orig(pkt);
  if (m && m->getColorBlock() &&
      m->getColorBlock()->getLight(1) == g_hd_link.toon_light()) {
    ::dKy_setLight_again();
  }
}
}  // namespace

ModResult install_hd_link_hooks(ModError* error) {
  if (mods::hook::replace<MatPacketDraw>(on_mat_packet_draw) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook J3DMatPacket::draw");
  }
  return MOD_OK;
}

}  // namespace zm
