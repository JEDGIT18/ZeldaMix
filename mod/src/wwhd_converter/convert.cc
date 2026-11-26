// First-launch conversion: HD Link (Link.bfres, LkAnm.bfres, the toon ramp in
// Always.bfres) from the player's Wind Waker HD dump into J3D files in the
// mod's data folder. Rows: sheets/assets.json.

#include "wwhd_converter/convert.h"

#include "wwhd_converter/yaz0_sarc.h"
#include "wwhd_converter/bfres_reader.h"
#include "wwhd_converter/gamecube_j3d_reader.h"
#include "wwhd_converter/item_icons.h"
#include "wwhd_converter/j3d_writer.h"
#include "wwhd_converter/skinning.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>  // NOLINT(build/c++17): STYLE.md exception 7
#include <set>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace hd {
namespace {

namespace fs = std::filesystem;

// Bump when the converter's output changes, so existing caches are rebuilt.
// v92: miniboss music's waves (WSYS 0x46, mboss_0.aw); v91: bottle liquid /
// ice-arrow ice take TP's scene ambient (K3, set per frame); v90: toon
// materials and eyes add TP's scene ambient from C2 (set per frame; channel
// ambient black); v89 (v78-v88 tests): eye whites lit as his face skin
// (kEyeMask x the skin's toon tone: band x TP light x4, x1.2, eye normals from
// the face skin under them; was unlit: glowed in the dark); v77 (v76 was a
// reverted test): lit channels attenuate as TP Link's (GX_AF_SPOT, was none:
// too bright in dim / twilight light); v75: no Boko Stick (models/boko.bmd
// dropped: TP's Wooden Sword is TP's own al_SWB on WW Link, wooden_sword.inc);
// v74: WWHD's Boko Stick (Boko.bfres boko -> models/boko.bmd); v73: Hero's
// Charm off icon (CollectIconMask_01) + boss bar skull (LoopBossIcon_00 ->
// charm/*.bti); v72: telescope view textures (Telescope_00 -> tele/*.bti); v71:
// Grappling Hook rope texture (Always rope -> bti/rope.bti); v70: Hero's Charm
// ring icon = Collection screen mask (BtnCollectIconMask_00), not the Joy
// Pendant; v69: ice arrow ice bluer; v68: fire / ice aura flame alpha softened
// (zel_aFcolor00_soft); v67: ice arrow ice toon-lit (shade blue / lit pale +
// highlight streak), magic arrow auras both sides; v66: ice arrow ice
// (icerock*: unlit light blue / white, opaque); v65: magic arrow auras
// (glitter*: tex0 x C1 x C0, alpha tex0 x tex1 x konst2, added, outside only);
// v61: effect materials HD animates through tev_color1 fade by its alpha (Deku
// Leaf gust ball yuchw00); v58: Fire Arrow head tinted red / orange; v57: ring
// icons cropped to their content, bow + arrow = arrow layer only; v56: ring
// arrow icons without their tile, icons/*.txt item text (WWHD msbt); v55: WW
// item ring icons (permanent_2d BtnItemIcon_00 / Arrow_00 -> icons/*.bti,
// item_icons.cc); v54: WW magic jars (Always mpoda / mpodb -> always/); v53:
// WW demo animations (LkD00/LkD01 kLkdPrefixes: "21_cl_" Master Sword pull) ->
// lkd/; v52: optional sumo body (packs/sumo, appended to cl); v51: shell x2;
// v50: shell violet to white crests; v49: shell streaks crossed (two texture
// matrices); v48: shell scale 3; v47: aura flame x ring, shell x1; v46: magic
// armour shell / aura armor_glow (full additive); v45: magic armour shell +
// aura as additive glows; v44: FSKL billboard bones -> J3D billboard shapes
// (magic armour aura); v43: link_scene.jpc (his freeze smoke / sparkles, lava
// fire from the stage particle files); v42: glass streaks at 1/4; v41: glass
// colour in C2; v40: bottle glass + liquid (kGlass/kLiquid kinds, liquid konst2
// -> brk C2), fairy cutout; v39: Z-target arrow (Always.bfres yazirushi_01 +
// yj_* anims -> always/); v38: toon materials HD animates through tev_color1
// add C1 (bomb fuse flash); v37: hookshot chain texture (ProgramTexture
// chainS3TC); v36: WW music (JaiSeq.bdt, w_zelda wave system); v35: face btps,
// IA4 face masks, black brows, pupil on texmtx1
constexpr int kConverterVersion = 92;

// WW demo animations converted from LkD00 / LkD01 (name prefixes; bump
// kConverterVersion when adding one): "21_cl_" = the Master Sword pull (Demo21,
// Hyrule Castle basement), WW Link's pose at TP's Master Sword pedestal
// (ww_link/player_unit/cutscenes/master_sword_pedestal.inc)
constexpr const char* kLkdPrefixes[] = {"21_cl_"};

// The three BFRES files most of the conversion reads, from permanent_3d.pack.
struct Sources {
  bfres::File link;
  bfres::File lkanm;
  bfres::File always;
};

// Returns file `inner` of archive `szs` inside the SARC `pack`.
Bytes PackFile(const Bytes& pack, const std::string& szs,
               const std::string& inner) {
  return SarcGet(SarcGet(pack, szs), inner);
}

// Reads Link, LkAnm and Always from the dump. Throws FormatError, with a
// message for the player, when permanent_3d.pack is not where it should be.
Sources LoadSources(const std::string& game_dir) {
  const fs::path pack =
      fs::path(game_dir) / "content" / "Common" / "Pack" / "permanent_3d.pack";
  if (!fs::exists(pack)) {
    throw FormatError(
        "Wind Waker HD files not found: " + pack.string() +
        " is missing. Point the mod at the folder that holds code, content and meta.");
  }
  const Bytes p = ReadWholeFile(pack.string());
  return Sources{bfres::File(PackFile(p, "Link.szs", "Link.bfres")),
                 bfres::File(PackFile(p, "LkAnm.szs", "LkAnm.bfres")),
                 bfres::File(PackFile(p, "Always.szs", "Always.bfres"))};
}

// Decoded texture with its source format.
struct Decoded {
  uint32_t w = 0, h = 0, fmt = 0;
  Bytes linear;  // untiled elements
  Bytes rgba;    // decoded pixels
};

// Untiles and decodes texture `name` of `f`. Throws FormatError when it is
// missing or not BCn.
Decoded Decode(const bfres::File& f, const std::string& name) {
  auto t = f.texture(name);
  Decoded d;
  d.w = t.surface.width;
  d.h = t.surface.height;
  d.fmt = t.surface.format;
  d.linear = Gx2Untile(t.surface);
  d.rgba = BcnDecodeRgba8(d.linear, d.fmt, d.w, d.h);
  return d;
}

// Returns a decoded texture in a GX format: BC1 as CMPR (lossless), BC4 as I8,
// BC5 as IA8, anything else as RGBA8.
j3d::Texture ToGxAlbedo(const std::string& name, const Decoded& d) {
  j3d::Texture t;
  t.name = name;
  t.width = static_cast<uint16_t>(d.w);
  t.height = static_cast<uint16_t>(d.h);
  if (Gx2BaseFormat(d.fmt) == GX2_FMT_BC1) {
    t.format = j3d::GX_TF_CMPR;
    t.data = j3d::Bc1ToCmpr(d.linear, d.w, d.h);
    // BC1 can still carry 1-bit alpha
    for (size_t i = 3; i < d.rgba.size(); i += 4) {
      if (d.rgba[i] < 128) {
        t.alpha = true;
        break;
      }
    }
  } else if (Gx2BaseFormat(d.fmt) == GX2_FMT_BC4) {
    // One-channel effect masks (swoosh, glows, auras): GameCube I4/I8, where GX
    // samples alpha = intensity
    t.format = j3d::GX_TF_I8;
    t.data = j3d::EncodeI8(d.rgba, d.w, d.h, 0);
    t.alpha = true;
  } else if (Gx2BaseFormat(d.fmt) == GX2_FMT_BC5) {
    // Two-channel effect textures (stab flash): GameCube IA8, R = intensity, G
    // = alpha
    t.format = j3d::GX_TF_IA8;
    t.data = j3d::EncodeIa8(d.rgba, d.w, d.h, 0, 1);
    t.alpha = true;
  } else {
    t.format = j3d::GX_TF_RGBA8;
    t.data = j3d::EncodeRgba8(d.rgba, d.w, d.h);
    t.alpha = true;
  }
  return t;
}

// HD eye/brow masks (BC5): G = the whole shape, R = the eye white inside it, so
// G - R is the dark outline. -> IA4 with I = outline, A = coverage (G). The
// brow masks have no R: all outline. (IA4, an eighth of RGBA8: cl carries every
// eye/brow pattern the face animations switch between; the masks are flat
// shapes with soft edges, 16 levels are plenty.)
j3d::Texture ToGxMask(const std::string& name, const Decoded& d) {
  Bytes px(d.rgba.size());
  for (size_t i = 0; i + 3 < d.rgba.size(); i += 4) {
    const uint8_t r = d.rgba[i], g = d.rgba[i + 1];
    px[i] = static_cast<uint8_t>(g > r ? g - r : 0);
    px[i + 1] = g;
  }
  j3d::Texture t;
  t.name = name;
  t.width = static_cast<uint16_t>(d.w);
  t.height = static_cast<uint16_t>(d.h);
  t.format = j3d::GX_TF_IA4;
  t.alpha = true;
  t.wrap_s = t.wrap_t = 0;
  t.data = j3d::EncodeIa4(px, d.w, d.h, 0, 1);
  return t;
}

// The HD toon ramp (1024x32, BC4) -> 256x4 I8, sampled by the lit color (SRTG).
j3d::Texture ToGxRamp(const Decoded& d) {
  const uint32_t w = 256, h = 4;
  Bytes px(static_cast<size_t>(w) * h * 4);
  const uint32_t row = d.h / 2;
  for (uint32_t x = 0; x < w; ++x) {
    const uint32_t sx = std::min(d.w - 1, (x * d.w + d.w / (2 * w)) / w);
    const uint8_t v = d.rgba[(static_cast<size_t>(row) * d.w + sx) * 4];
    for (uint32_t y = 0; y < h; ++y) {
      uint8_t* p = &px[(static_cast<size_t>(y) * w + x) * 4];
      p[0] = p[1] = p[2] = v;
      p[3] = 255;
    }
  }
  j3d::Texture t;
  t.name = "toon";
  t.width = static_cast<uint16_t>(w);
  t.height = static_cast<uint16_t>(h);
  t.format = j3d::GX_TF_I8;
  t.wrap_s = t.wrap_t = 0;
  t.data = j3d::EncodeI8(px, w, h, 0);
  return t;
}

bool StartsWith(const std::string& s, const char* p) {
  return s.rfind(p, 0) == 0;
}

bool IsEffectModel(const std::string& name);

// Face materials sample their pattern textures as masks (eyes, brows) or as
// albedo (mouth): the key of a pattern texture in the model's texture table.
std::string FaceTexKey(const std::string& material,
                       const std::string& texture) {
  const bool mask = StartsWith(material, "eye") || StartsWith(material, "mayu");
  return (mask ? "mask:" : "") + texture;
}

// The textures a face (texture pattern) animation shows on each of its
// materials: base values and curve keys index the animation's texture list.
std::vector<std::pair<std::string, std::string>> FacePatternTextures(
    const bfres::TexPatternAnim& a) {
  std::vector<std::pair<std::string, std::string>> out;  // (material, texture)
  auto add = [&](const std::string& mat, int idx) {
    if (idx >= 0 && static_cast<size_t>(idx) < a.texture_names.size()) {
      out.push_back({mat, a.texture_names[static_cast<size_t>(idx)]});
    }
  };
  for (const auto& m : a.materials) {
    for (const auto& p : m.patterns) {
      add(m.material, p.base_index);
      if (p.curve_index >= 0 &&
          static_cast<size_t>(p.curve_index) < m.curves.size()) {
        const auto& c = m.curves[static_cast<size_t>(p.curve_index)];
        for (const auto& k : c.keys) {
          add(m.material, c.offset_int + static_cast<int>(k[0]));
        }
      }
    }
  }
  return out;
}

// The optional sumo body (user, 2026-10-17): BigSharkZ's "Vacation Link" (a
// GameCube Wind Waker skin, gamebanana.com/mods/250751, CC BY-NC-ND 4.0,
// CREDITS.md) - only its casual look's bare chest, arms and blue shorts: its
// cl.bdl body shapes ("ear" torso, "sleeve" arms, "ear(4)" legs) with its
// casual texture linktexbci4. Never bundled: the user's own download, unzipped
// anywhere under <mod data>/packs/sumo/ (its Link.arc), read here at conversion
// time.
struct SumoPack {
  gc::Model model;
  uint32_t tex_w = 0, tex_h = 0;
  Bytes tex_rgba;
};

// HD cl + the sumo pack's body (shown only in TP's sumo outfit, sumo.inc):
// materials and shapes appended after HD cl's own, so every index WW's code and
// animations use stays as it was. HD cl's "ear" holds his torso AND his ears:
// the ears also become a shape of their own (zm_sumo_ears), shown with the
// pack's body while HD's tunic parts are hidden.
template <class RampFn>
void AppendSumoBody(j3d::Model& out, const bfres::Model& m,
                    const SumoPack& sumo, std::vector<SkinnedShape>& shapes,
                    std::vector<int>& material_of, RampFn&& ramp_tex) {
  auto hd_joint = [&](const std::string& n) {
    for (size_t i = 0; i < m.skeleton.bones.size(); ++i) {
      if (m.skeleton.bones[i].name == n) {
        return static_cast<int>(i);
      }
    }
    return -1;
  };
  // material ids (BFRES-side) of the appended shapes
  uint32_t next = static_cast<uint32_t>(m.materials.size());
  auto add_material = [&](const std::string& nm, j3d::Material jm) {
    jm.name = nm;
    out.materials.push_back(jm);
    material_of.push_back(static_cast<int>(out.materials.size() - 1));
    return next++;
  };
  // his own ears: the triangles of HD "ear" carried by the head and below it
  // (head_jnt's subtree)
  int ear_bf = -1;
  for (size_t i = 0; i < m.materials.size(); ++i) {
    if (m.materials[i].name == "ear") {
      ear_bf = static_cast<int>(i);
    }
  }
  const int head = hd_joint("head_jnt");
  if (ear_bf >= 0 && head >= 0) {
    auto under_head = [&](int j) {
      for (int k = j, n = 0; k >= 0 && n < 64;
           k = m.skeleton.bones[static_cast<size_t>(k)].parent, ++n) {
        if (k == head) {
          return true;
        }
      }
      return false;
    };
    SkinnedShape ears;
    ears.name = "zm_sumo_ears";
    ears.bone = static_cast<uint32_t>(head);
    ears.skin_count = 4;
    const size_t count = shapes.size();
    for (size_t si = 0; si < count; ++si) {
      const SkinnedShape& s = shapes[si];
      if (static_cast<int>(s.material) != ear_bf) {
        continue;
      }
      auto head_weight = [&](uint32_t vi) {
        float w = 0.0f;
        for (int k = 0; k < 4; ++k) {
          if (s.joints[vi][k] >= 0 && under_head(s.joints[vi][k])) {
            w += s.weights[vi][k];
          }
        }
        return w;
      };
      std::map<uint32_t, uint32_t> remap;
      auto take = [&](uint32_t vi) {
        auto it = remap.find(vi);
        if (it != remap.end()) {
          return it->second;
        }
        const uint32_t n = static_cast<uint32_t>(ears.positions.size());
        ears.positions.push_back(s.positions[vi]);
        ears.normals.push_back(s.normals[vi]);
        ears.colors.push_back(s.colors[vi]);
        ears.uvs.push_back(s.uvs[vi]);
        ears.joints.push_back(s.joints[vi]);
        ears.weights.push_back(s.weights[vi]);
        remap[vi] = n;
        return n;
      };
      for (size_t t = 0; t + 2 < s.triangles.size(); t += 3) {
        const uint32_t a = s.triangles[t], b = s.triangles[t + 1],
                       c = s.triangles[t + 2];
        if (head_weight(a) > 0.5f && head_weight(b) > 0.5f &&
            head_weight(c) > 0.5f) {
          ears.triangles.insert(ears.triangles.end(),
                                {take(a), take(b), take(c)});
        }
      }
    }
    if (!ears.triangles.empty()) {
      ears.material = add_material(
          "zm_sumo_ears", out.materials[static_cast<size_t>(
                              material_of[static_cast<size_t>(ear_bf)])]);
      shapes.push_back(std::move(ears));
    }
  }
  // the pack's bare body: its casual texture, toon-shaded like the rest of him
  j3d::Texture skin;
  skin.name = "zm_sumo_skin";
  skin.width = static_cast<uint16_t>(sumo.tex_w);
  skin.height = static_cast<uint16_t>(sumo.tex_h);
  skin.format = j3d::GX_TF_RGBA8;
  skin.data = j3d::EncodeRgba8(sumo.tex_rgba, sumo.tex_w, sumo.tex_h);
  out.textures.push_back(skin);
  j3d::Material body;
  body.kind = j3d::MatKind::kToon;
  body.albedo = static_cast<int>(out.textures.size() - 1);
  body.ramp = ramp_tex();
  static const char* const kParts[][2] = {{"ear", "zm_sumo_body"},
                                          {"sleeve", "zm_sumo_arms"},
                                          {"ear(4)", "zm_sumo_legs"}};
  const gc::Model& g = sumo.model;
  for (const auto& part : kParts) {
    int gm = -1;
    for (size_t i = 0; i < g.material_names.size(); ++i) {
      if (g.material_names[i] == part[0]) {
        gm = static_cast<int>(i);
      }
    }
    if (gm < 0) {
      continue;
    }
    const uint32_t id = add_material(part[1], body);
    for (const SkinnedShape& s : g.shapes) {
      if (static_cast<int>(s.material) != gm) {
        continue;
      }
      SkinnedShape c = s;
      c.name = part[1];
      c.material = id;
      // the pack's joints -> HD cl's, by name (the same 42 joints)
      for (auto& js : c.joints) {
        for (int& j : js) {
          if (j >= 0) {
            j = static_cast<size_t>(j) < g.joint_names.size()
                    ? hd_joint(g.joint_names[static_cast<size_t>(j)])
                    : -1;
          }
        }
      }
      // influences on joints HD lacks drop out
      for (size_t vi = 0; vi < c.joints.size(); ++vi) {
        float sum = 0.0f;
        for (int k = 0; k < 4; ++k) {
          if (c.joints[vi][k] < 0) {
            c.weights[vi][k] = 0.0f;
          }
          sum += c.weights[vi][k];
        }
        for (int k = 0; k < 4; ++k) {
          c.weights[vi][k] =
              sum > 0.0f ? c.weights[vi][k] / sum : (k == 0 ? 1.0f : 0.0f);
        }
        if (sum <= 0.0f) {
          c.joints[vi] = {0, -1, -1, -1};
        }
      }
      const int bone =
          c.bone < g.joint_names.size() ? hd_joint(g.joint_names[c.bone]) : 0;
      c.bone = static_cast<uint32_t>(bone < 0 ? 0 : bone);
      shapes.push_back(std::move(c));
    }
  }
}

// Converts model `name` of `file` (Link.bfres when null) into a BMD: its
// joints, its materials by kind (j3d::MatKind) with their textures, the toon
// `ramp` where a material needs it, and for cl every face pattern texture.
// `tex_index_out`, when not null, receives the model's texture table (keys:
// texture name, "mask:" + name for masks). `sumo`, when not null, adds the
// sumo body to cl.
Bytes BuildModel(const Sources& src, const std::string& name,
                 const Decoded& ramp,
                 std::map<std::string, int>* tex_index_out = nullptr,
                 const bfres::File* file = nullptr,
                 const SumoPack* sumo = nullptr) {
  // Link.bfres unless another archive's model
  const bfres::File& from = file ? *file : src.link;
  const bfres::Model m = from.model(name);
  j3d::Model out;
  const auto world = BoneWorldMatrices(m.skeleton);
  for (const auto& b : m.skeleton.bones) {
    j3d::Joint j;
    j.name = b.name;
    j.parent = b.parent;
    j.scale = b.scale;
    j.rot = {b.rot[0], b.rot[1], b.rot[2]};
    j.trans = b.trans;
    // FSKL bone flag 0x00800000: segment scale compensate (J3D JNT1's per-joint
    // flag)
    j.scale_compensate = (b.flags & 0x00800000) != 0;
    // FSKL bone billboard mode (flags >> 16 & 7): 2-5 view vector / point
    // (world or screen) -> J3D billboard, 6-7 Y axis -> Y billboard (the magic
    // armour aura quad yaura00 faces the camera)
    const uint32_t bb = (b.flags >> 16) & 7;
    j.billboard = bb >= 6 ? 2 : bb >= 2 ? 1 : 0;
    out.joints.push_back(j);
  }
  for (const auto& w : world) {
    out.inv_bind.push_back(MtxInverse(w));
  }

  std::map<std::string, int> tex_index;
  auto tex = [&](const std::string& tex_name, bool mask) -> int {
    const std::string key = (mask ? "mask:" : "") + tex_name;
    auto it = tex_index.find(key);
    if (it != tex_index.end()) {
      return it->second;
    }
    if (tex_name.empty()) {
      // untextured HD material (e.g. ymgcs00, the sword glow): plain white
      Decoded w;
      w.w = w.h = 4;
      w.fmt = 0x1A;
      w.rgba.assign(4 * 4 * 4, 255);
      j3d::Texture t;
      t.name = "white";
      t.width = t.height = 4;
      t.format = j3d::GX_TF_RGBA8;
      t.data = j3d::EncodeRgba8(w.rgba, 4, 4);
      out.textures.push_back(t);
      tex_index[key] = static_cast<int>(out.textures.size() - 1);
      return static_cast<int>(out.textures.size() - 1);
    }
    const Decoded d = Decode(from, tex_name);
    out.textures.push_back(mask ? ToGxMask(tex_name, d)
                                : ToGxAlbedo(tex_name, d));
    const int i = static_cast<int>(out.textures.size() - 1);
    tex_index[key] = i;
    return i;
  };
  int ramp_index = -1;
  auto ramp_tex = [&] {
    if (ramp_index < 0) {
      out.textures.push_back(ToGxRamp(ramp));
      ramp_index = static_cast<int>(out.textures.size() - 1);
    }
    return ramp_index;
  };

  // materials HD colours through tev_color1 animations (the bomb's fuse flash:
  // Bom1): their toon material adds C1, where the brk lands (TP's lighting owns
  // C0/K0)
  std::set<std::string> animated_c1;
  for (const bfres::File* f : {&src.lkanm, &src.link}) {
    for (const auto& an : f->ShaderParamAnimNames()) {
      for (const auto& am : f->shader_param_anim(an).materials) {
        for (const auto& prm : am.params) {
          if (prm.name == "tev_color1") {
            animated_c1.insert(am.material);
          }
        }
      }
    }
  }
  std::vector<int> material_of;
  for (const auto& mat : m.materials) {
    j3d::Material jm;
    jm.name = mat.name;
    jm.add_c1 = animated_c1.count(mat.name) != 0;
    const std::string a0 =
        mat.textures.empty() ? std::string() : mat.textures[0];
    if (StartsWith(mat.name, "eye")) {
      jm.kind = j3d::MatKind::kEyeMask;
      jm.albedo = tex(a0, true);
      jm.pupil = mat.textures.size() > 1 ? tex(mat.textures[1], false)
                                         : tex("hitomi", false);
      // the eyes take his face skin's toon band (j3d describe)
      jm.ramp = ramp_tex();

      out.textures[static_cast<size_t>(jm.pupil)].wrap_s =
          out.textures[static_cast<size_t>(jm.pupil)].wrap_t = 0;
    } else if (StartsWith(mat.name, "mayu")) {
      jm.kind = j3d::MatKind::kBrowMask;
      jm.albedo = tex(a0, true);
    } else if (name == "yazirushi_01") {
      // Z-target arrow (WW's Always yazirushi_01): flat, unlit, the material
      // color (yj_* bpk) itself
      jm.kind = j3d::MatKind::kCursor;
      jm.albedo = tex("", false);
      auto it = mat.params.find("mat_color0");
      for (size_t i = 0;
           it != mat.params.end() && i < 4 && i < it->second.size(); ++i) {
        jm.mat0[i] = it->second[i];
      }
    } else if (name == "bottleemp" && mat.name == "Bottle_MAT") {
      // WW's bottle glass (HD: translucent, tev_color1 alpha 0.12, a streak
      // texture through texmtx0): white glass, the streaks as alpha (the
      // texture is opaque grey streaks)
      jm.kind = j3d::MatKind::kGlass;
      const Decoded dd = Decode(from, a0);
      Bytes px(dd.rgba.size());
      for (size_t i = 0; i + 3 < dd.rgba.size(); i += 4) {
        px[i] = 255;
        px[i + 1] = dd.rgba[i];
      }
      j3d::Texture t;
      t.name = a0 + "_glass";
      t.width = static_cast<uint16_t>(dd.w);
      t.height = static_cast<uint16_t>(dd.h);
      t.format = j3d::GX_TF_IA8;
      t.alpha = true;
      t.data = j3d::EncodeIa8(px, dd.w, dd.h, 0, 1);
      out.textures.push_back(t);
      jm.albedo = static_cast<int>(out.textures.size() - 1);
      jm.tev0 = {0.85f, 0.92f, 1.0f, 1.0f};  // a faint cool white
      auto it = mat.params.find("tev_color1");
      if (it != mat.params.end() && it->second.size() > 3) {
        jm.tev1[3] = it->second[3];
      }
      auto tm = mat.params.find("texmtx0");
      if (tm != mat.params.end() && tm->second.size() >= 6) {
        const auto& v = tm->second;
        jm.tex_mtx.push_back({v[1], v[2], v[3], v[4], v[5]});
      }
    } else if (mat.name == "BinLiquidMAT") {
      // a bottle's liquid: toon-shaded, its colour HD's konst2 (animated per
      // content: tbinliquid)
      jm.kind = j3d::MatKind::kLiquid;
      jm.albedo = tex(a0, false);
      jm.ramp = ramp_tex();
      auto param = [&](const char* n, std::array<float, 4>& outv) {
        auto it = mat.params.find(n);
        if (it == mat.params.end()) {
          return;
        }
        for (size_t i = 0; i < 4 && i < it->second.size(); ++i) {
          outv[i] = it->second[i];
        }
      };
      param("konst2", jm.tev2);
      param("tev_color1", jm.tev1);
    } else if (name == "binfairy" && mat.render_flags == 2) {
      // the bottled fairy's wings: alpha-tested (HD render state 2)
      jm.albedo = tex(a0, false);
      jm.ramp = ramp_tex();
      jm.kind = j3d::MatKind::kToonCutout;
    } else if (StartsWith(mat.name, "icerock")) {
      // the ice an ice arrow leaves (WW gicer00 crystals / gicer01 floe): WW
      // lights it as an actor (setLightTevColorType, toon); HD toon-shades it
      // with an ice ramp (toonICE, a two-band mask) and a highlight streak map
      // (highL). Here his toon (lit by TP's light as his body, his ramp's two
      // bands): shade ice blue (C1) to lit pale ice (C2), plus the highlight
      // streak
      jm.albedo = tex(a0, false);
      jm.ramp = ramp_tex();
      jm.kind = j3d::MatKind::kToon;
      jm.ice_rock = true;
      jm.tev1 = {0.30f, 0.50f, 0.78f, 1.0f};
      jm.tev2 = {0.60f, 0.80f, 0.95f, 1.0f};
    } else if (mat.render_flags != 1 && IsEffectModel(name)) {
      // Glows, stab flashes, auras, wind: unlit translucent GameCube-style
      // effect material
      jm.albedo = tex(a0, false);
      jm.kind = j3d::MatKind::kEffect;
      jm.glow = StartsWith(mat.name, "lightSaver");
      // (the magic arrows' auras garwfi00 / garwfi01 / garwg00)
      jm.glitter = StartsWith(mat.name, "glitter");
      if (jm.glitter && a0 == "zel_aFcolor00") {
        // the fire / ice aura's flame (rows: alpha 0 above, 255 below) - HD
        // warps that hard edge into tongues through an indirect map not rebuilt
        // here; unwarped it drew as a straight cut across the cone (critic r1):
        // its alpha blurred along the rows into a soft ramp
        const Decoded dd = Decode(from, a0);
        Bytes px = dd.rgba;
        const int w = static_cast<int>(dd.w), h = static_cast<int>(dd.h),
                  r = std::max(1, h / 5);
        for (int x = 0; x < w; ++x) {
          for (int y = 0; y < h; ++y) {
            int sum = 0, n = 0;
            for (int k = -r; k <= r; ++k) {
              const int yy = std::clamp(y + k, 0, h - 1);
              sum += dd.rgba[(static_cast<size_t>(yy) * w + x) * 4 + 3];
              ++n;
            }
            px[(static_cast<size_t>(y) * w + x) * 4 + 3] =
                static_cast<uint8_t>(sum / n);
          }
        }
        j3d::Texture t;
        t.name = a0 + "_soft";
        t.width = static_cast<uint16_t>(w);
        t.height = static_cast<uint16_t>(h);
        t.format = j3d::GX_TF_RGBA8;
        t.alpha = true;
        t.data = j3d::EncodeRgba8(px, static_cast<uint32_t>(w),
                                  static_cast<uint32_t>(h));
        out.textures.push_back(t);
        jm.albedo = static_cast<int>(out.textures.size() - 1);
      }
      // the magic armour (WWHD, recorded 2026-10-17 ITest62 + Y): a bright
      // violet shell (ymgcs00 bubble_soto_tx: blue-violet C2 to pink-violet C1
      // by its streak texture) and violet wisps (yaura00 auraMat: C1, faded in
      // by yaura00_r), both added onto the scene
      jm.armor_glow = StartsWith(mat.name, "bubble_soto") ? 1
                      : mat.name == "auraMat"             ? 2
                                                          : 0;
      auto param = [&](const char* n, std::array<float, 4>& outv) {
        auto it = mat.params.find(n);
        if (it == mat.params.end()) {
          return;
        }
        for (size_t i = 0; i < 4 && i < it->second.size(); ++i) {
          outv[i] = it->second[i];
        }
      };
      param("tev_color0", jm.tev0);
      param("tev_color1", jm.tev1);
      param("mat_color0", jm.mat0);
      param("tev_color2", jm.tev2);
      // (C2 = HD konst2: the aura's alpha, faded in by its brk)
      if (jm.glitter) {
        param("konst2", jm.tev2);
      }
      // texture matrices (HD param: mode, scaleU, scaleV, rotation, transU,
      // transV)
      for (int k = 0; k < 2; ++k) {
        auto it = mat.params.find("texmtx" + std::to_string(k));
        if (it == mat.params.end() || it->second.size() < 6) {
          break;
        }
        const auto& v = it->second;
        jm.tex_mtx.push_back({v[1], v[2], v[3], v[4], v[5]});
      }
      if (mat.textures.size() > 1 && jm.tex_mtx.size() > 1) {
        jm.albedo2 = tex(mat.textures[1], false);
      }
      // HD sampler wrap (GX2 clamp: 0 wrap, 1 mirror, 2+ clamp) -> GX (0 clamp,
      // 1 repeat, 2 mirror)
      auto gx_wrap = [](uint32_t c) -> uint8_t {
        return c == 0 ? 1 : c == 1 ? 2 : 0;
      };
      for (size_t k = 0; k < mat.sampler_regs.size() && k < 2; ++k) {
        const int ti = k == 0 ? jm.albedo : jm.albedo2;
        if (ti < 0) {
          continue;
        }
        out.textures[static_cast<size_t>(ti)].wrap_s =
            gx_wrap(mat.sampler_regs[k][0] & 7);
        out.textures[static_cast<size_t>(ti)].wrap_t =
            gx_wrap((mat.sampler_regs[k][0] >> 3) & 7);
      }
    } else {
      // Face and mouth too: Wind Waker cel-shades the face like the rest of him
      // (without the shadow band the pale face texture showed at full
      // brightness and read as glowing). HD's render state marks every body
      // material opaque: no alpha test.
      jm.albedo = tex(a0, false);
      jm.ramp = ramp_tex();
      jm.kind = j3d::MatKind::kToon;
    }
    out.materials.push_back(jm);
    material_of.push_back(static_cast<int>(out.materials.size() - 1));
  }
  if (name == "cl") {
    // Every eye/brow/mouth pattern WW's face animations (LkAnm texture patterns
    // -> btp) switch to: a btp names textures by index into this model's
    // texture table.
    for (const auto& an : src.lkanm.TexPatternAnimNames()) {
      for (const auto& [mat, tex_name] :
           FacePatternTextures(src.lkanm.tex_pattern_anim(an))) {
        const bool mask = StartsWith(mat, "eye") || StartsWith(mat, "mayu");
        try {
          tex(tex_name, mask);
        } catch (const std::exception&) {
        }
      }
    }
  }
  if (tex_index_out) {
    *tex_index_out = tex_index;
  }
  std::vector<SkinnedShape> shapes = SkinBindPose(m);
  if (name == "cl" && sumo) {
    AppendSumoBody(out, m, *sumo, shapes, material_of, ramp_tex);
  }
  j3d::AddSkinnedShapes(out, shapes, material_of, world);
  return j3d::WriteBmd(out);
}

// Link.arc models that are effects rather than equipment (sword glows, stab
// flashes, auras, wind, glitter): drawn with the unlit kEffect material.
bool IsEffectModel(const std::string& name) {
  return name.rfind("y", 0) == 0 || name.rfind("cutf", 0) == 0 ||
         name.rfind("garw", 0) == 0 || name == "binho" ||
         name == "suimen_munya";
}

// Material color animations (HD shader param anims, GameCube registers as
// params): tev_colorN -> brk (TEV color register N), mat_color0 -> bpk
// (material color).
void WriteColorAnims(const bfres::ShaderParamAnim& sa, const fs::path& dir,
                     const std::string& name) {
  j3d::ColorAnim brk, bpk;
  brk.frame_count = bpk.frame_count = std::max(1, sa.frame_count);
  brk.loop = bpk.loop = sa.loop;
  for (const auto& m : sa.materials) {
    for (const auto& prm : m.params) {
      j3d::ColorTrack t;
      t.material = m.material;
      bool tev = prm.name.rfind("tev_color", 0) == 0;
      if (tev) {
        t.color_id = prm.name.back() - '0';
      } else if (m.material == "BinLiquidMAT" && prm.name == "konst2") {
        // the liquid's colour: C2 (MatKind::kLiquid)
        tev = true, t.color_id = 2;
      } else if (StartsWith(m.material, "glitter") && prm.name == "konst2") {
        tev = true, t.color_id = 2;  // magic arrow aura fade: C2
      } else if (prm.name != "mat_color0") {
        continue;
      }
      for (int c = 0; c < 4; ++c) {
        float constant = 1.0f;
        for (const auto& k : prm.constants) {
          if (k.first == static_cast<uint32_t>(c * 4)) {
            constant = k.second;
          }
        }
        const bfres::Curve* curve = nullptr;
        for (const auto& cv : prm.curves) {
          if (cv.target_offset == static_cast<uint32_t>(c * 4)) {
            curve = &cv;
          }
        }
        for (int fr = 0; fr <= brk.frame_count; ++fr) {
          t.rgba[c].push_back(
              255.0f *
              (curve ? curve->Eval(static_cast<float>(fr)) : constant));
        }
      }
      (tev ? brk : bpk).tracks.push_back(std::move(t));
    }
  }
  if (!brk.tracks.empty()) {
    WriteWholeFile((dir / (name + ".brk")).string(), j3d::WriteBrk(brk));
  }
  if (!bpk.tracks.empty()) {
    WriteWholeFile((dir / (name + ".bpk")).string(), j3d::WriteBpk(bpk));
  }
}

// Samples an FSKA onto the model's joints, one key per frame.
j3d::Anim BuildAnim(const bfres::SkeletalAnim& a, const bfres::Skeleton& skel) {
  j3d::Anim out;
  out.frame_count = std::max(1, a.frame_count);
  out.loop = a.loop;
  std::map<std::string, const bfres::BoneAnim*> by_name;
  for (const auto& b : a.bones) {
    by_name[b.name] = &b;
  }
  for (const auto& bone : skel.bones) {
    j3d::JointTrack t;
    const bfres::BoneAnim* ba =
        by_name.count(bone.name) ? by_name[bone.name] : nullptr;
    for (int f = 0; f <= out.frame_count; ++f) {
      std::array<float, 3> s = bone.scale, tr = bone.trans;
      std::array<float, 4> r = bone.rot;
      if (ba) {
        if (ba->flags & (1 << 3)) {
          s = ba->base_scale;
        }
        if (ba->flags & (1 << 4)) {
          r = ba->base_rot;
        }
        if (ba->flags & (1 << 5)) {
          tr = ba->base_trans;
        }
        for (const auto& c : ba->curves) {
          const float v = c.Eval(static_cast<float>(f));
          switch (c.target_offset) {
            case 0x04: s[0] = v; break;
            case 0x08: s[1] = v; break;
            case 0x0C: s[2] = v; break;
            case 0x10: tr[0] = v; break;
            case 0x14: tr[1] = v; break;
            case 0x18: tr[2] = v; break;
            case 0x20: r[0] = v; break;
            case 0x24: r[1] = v; break;
            case 0x28: r[2] = v; break;
            case 0x2C: r[3] = v; break;
            default: break;
          }
        }
      }
      for (int k = 0; k < 3; ++k) {
        t.scale[k].push_back(s[k]);
        t.rot[k].push_back(r[k]);
        t.trans[k].push_back(tr[k]);
      }
    }
    // keep rotations continuous (no 2*pi jumps) so Hermite keys interpolate
    // correctly
    for (auto& ch : t.rot) {
      for (size_t i = 1; i < ch.size(); ++i) {
        while (ch[i] - ch[i - 1] > 3.14159265f) {
          ch[i] -= 6.2831853f;
        }
        while (ch[i] - ch[i - 1] < -3.14159265f) {
          ch[i] += 6.2831853f;
        }
      }
    }
    out.joints.push_back(std::move(t));
  }
  return out;
}

// An HD texture pattern animation (FTXP) -> J3D btp: per material slot, cl's
// texture index per frame (step curves sampled at each frame; a pattern without
// a curve is one constant value).
j3d::TexPatternAnim BuildBtp(const bfres::TexPatternAnim& ta,
                             const std::map<std::string, int>& cl_tex) {
  j3d::TexPatternAnim btp;
  btp.frame_count = std::max(1, ta.frame_count);
  btp.loop = ta.loop;
  for (const auto& m : ta.materials) {
    for (size_t k = 0; k < m.patterns.size(); ++k) {
      const auto& p = m.patterns[k];
      auto index_of = [&](int tex_idx) -> uint16_t {
        if (tex_idx < 0 ||
            static_cast<size_t>(tex_idx) >= ta.texture_names.size()) {
          return 0;
        }
        auto it = cl_tex.find(FaceTexKey(
            m.material, ta.texture_names[static_cast<size_t>(tex_idx)]));
        return it == cl_tex.end() ? 0 : static_cast<uint16_t>(it->second);
      };
      j3d::TexPatternTrack t;
      t.material = m.material;
      // HD albedo sampler "_aN" = GameCube texture slot N
      t.tex_map = (!p.sampler.empty() &&
                   std::isdigit(static_cast<uint8_t>(p.sampler.back())))
                      ? p.sampler.back() - '0'
                      : static_cast<int>(k);
      if (p.curve_index >= 0 &&
          static_cast<size_t>(p.curve_index) < m.curves.size()) {
        const auto& c = m.curves[static_cast<size_t>(p.curve_index)];
        for (int fr = 0; fr < btp.frame_count; ++fr) {
          t.texture.push_back(
              index_of(static_cast<int>(c.Eval(static_cast<float>(fr)))));
        }
      } else {
        t.texture.push_back(index_of(p.base_index));
      }
      btp.tracks.push_back(std::move(t));
    }
  }
  return btp;
}

// Wind Waker's particle files (JPA1, "JPAC1-00"): HD's Particle.bfres keeps
// tww's .jpc files as embedded files, unchanged except that every TEX1 block is
// cut down to its 0x20-byte header (name only; the size field still gives the
// GameCube size). The textures are the bfres's FTEX of the same name. Rebuilds
// each TEX1 with a GameCube texture (BTI) so WW's own JPA1 loader reads it as
// is. Wrap modes lived in the stripped BTI headers. Per axis: repeat where an
// emitter scrolls (or scroll-rotates) or tiles the texture along it, clamp
// otherwise. A static texture scale alone means clamp: the spin swirl's stripes
// scale 2x across the ribbon and must show one band, not two.
// A texture `f` lacks becomes an 8x8 transparent stand-in, its name appended
// to `missing` (one per line).
Bytes RebuildJpc(const Bytes& jpc, const bfres::File& f, std::string& missing) {
  const View v(jpc);
  if (jpc.size() < 0x20 || v.U32(0) != 0x4A504143 /* JPAC */ ||
      v.U32(4) != 0x312D3030 /* 1-00 */) {
    throw FormatError("not a JPAC1-00 particle file");
  }
  const uint16_t emitter_count = v.U16(8), texture_count = v.U16(0xA);
  std::vector<bool> repeat_s(texture_count, false),
      repeat_t(texture_count, false);
  size_t off = 0x20;
  for (uint16_t e = 0; e < emitter_count; ++e) {
    if (v.U32(off) != 0x4A454646 /* JEFF */) {
      throw FormatError("particle file: bad emitter block");
    }
    const uint32_t blocks = v.U32(off + 0xC);
    size_t b = off + 0x20;
    bool tiles_s = false, tiles_t = false;
    std::vector<uint16_t> tex_idx;
    for (uint32_t i = 0; i < blocks; ++i) {
      const uint32_t magic = v.U32(b), size = v.U32(b + 4);
      if (magic == 0x42535031 /* BSP1 */) {
        const size_t d = b + 0xC;  // JPABaseShapeData
        // texture scroll animation on
        const bool scroll = (v.U32(d) & 0x1000000) != 0;
        const bool rotates = scroll && v.F32(d + 0x50) != 0.0f;
        tiles_s =
            v.F32(d + 0x28) != 1.0f || rotates ||
            (scroll && (v.F32(d + 0x40) != 0.0f || v.F32(d + 0x48) != 0.0f));
        tiles_t =
            v.F32(d + 0x2C) != 1.0f || rotates ||
            (scroll && (v.F32(d + 0x44) != 0.0f || v.F32(d + 0x4C) != 0.0f));
      } else if (magic == 0x54444231 /* TDB1 */) {
        for (size_t p = b + 0xC; p + 2 <= b + size; p += 2) {
          tex_idx.push_back(v.U16(p));
        }
      }
      b += size;
    }
    for (uint16_t t : tex_idx) {
      if (t >= texture_count) {
        continue;
      }
      if (tiles_s) {
        repeat_s[t] = true;
      }
      if (tiles_t) {
        repeat_t[t] = true;
      }
    }
    off = b;
  }
  Writer w;
  w.bytes(jpc.data(), off);  // header and emitter blocks, unchanged
  for (uint16_t t = 0; t < texture_count; ++t) {
    const size_t stub = off + static_cast<size_t>(t) * 0x20;
    if (v.U32(stub) != 0x54455831 /* TEX1 */) {
      throw FormatError("particle file: bad texture block");
    }
    char name[0x15] = {};
    std::memcpy(name, jpc.data() + stub + 0xC, 0x14);
    j3d::Texture tex;
    try {
      tex = ToGxAlbedo(name, Decode(f, name));
    } catch (const std::exception&) {
      missing += std::string(name) + "\n";
      tex.name = name;  // 8x8 transparent stand-in
      tex.format = j3d::GX_TF_IA8;
      tex.width = tex.height = 8;
      tex.alpha = true;
      tex.data.assign(8 * 8 * 2, 0);
    }
    tex.wrap_s = repeat_s[t] ? 1 : 0;
    tex.wrap_t = repeat_t[t] ? 1 : 0;
    const Bytes bti = j3d::WriteBti(tex);
    Writer blk;
    blk.U32(0x54455831);
    blk.U32(0);  // size, patched below
    blk.U32(0);
    blk.bytes(jpc.data() + stub + 0xC, 0x14);
    blk.bytes(bti.data(), bti.size());
    blk.Align(0x20);
    const uint32_t size = static_cast<uint32_t>(blk.buf_.size());
    blk.buf_[4] = static_cast<uint8_t>(size >> 24);
    blk.buf_[5] = static_cast<uint8_t>(size >> 16);
    blk.buf_[6] = static_cast<uint8_t>(size >> 8);
    blk.buf_[7] = static_cast<uint8_t>(size);
    w.bytes(blk.buf_.data(), blk.buf_.size());
  }
  return std::move(w.buf_);
}

// The stage particles WW Link uses himself (ww_link/particle_unit.cc loads them
// as WW's scene particles): his freeze smoke and sparkles (FREEZSMOKE00 /
// FREEZKIRA00) and his lava fire (HIDARUMAFIRE) live only in some stages'
// Pscene*.jpc. Their emitter blocks (first file that has each) and the textures
// those use (TDB1 indices renumbered) in one JPAC1-00 file, still with HD's
// texture stubs: RebuildJpc fills them.
Bytes LinkSceneJpc(const bfres::File& f) {
  static const uint16_t kWant[] = {0x827E, 0x827F, 0x8078};
  std::vector<Bytes> blocks;     // emitter blocks, TDB1 renumbered
  std::vector<Bytes> tex_stubs;  // TEX1 stubs (0x20 each), by new index
  std::vector<std::string> tex_names;
  std::vector<bool> have(std::size(kWant), false);
  Bytes header;
  for (const std::string& name : f.EmbeddedNames()) {
    if (name.rfind("Pscene", 0) != 0) {
      continue;
    }
    const Bytes jpc = f.Embedded(name);
    const View v(jpc);
    if (jpc.size() < 0x20 || v.U32(0) != 0x4A504143 /* JPAC */ ||
        v.U32(4) != 0x312D3030 /* 1-00 */) {
      continue;
    }
    const uint16_t emitter_count = v.U16(8), texture_count = v.U16(0xA);
    std::vector<std::pair<size_t, size_t>> spans;
    size_t off = 0x20;
    for (uint16_t e = 0;
         e < emitter_count && v.U32(off) == 0x4A454646 /* JEFF */; ++e) {
      size_t b = off + 0x20;
      for (uint32_t i = 0, n = v.U32(off + 0xC); i < n; ++i) {
        b += v.U32(b + 4);
      }
      spans.push_back({off, b});
      off = b;
    }
    if (spans.size() != emitter_count) {
      continue;
    }
    const size_t tex_base = off;  // HD: each TEX1 cut to its 0x20-byte header
    for (const auto& [bo, be] : spans) {
      const uint16_t id = v.U16(bo + 0x18);
      size_t k = 0;
      while (k < std::size(kWant) && (have[k] || kWant[k] != id)) {
        ++k;
      }
      if (k == std::size(kWant)) {
        continue;
      }
      have[k] = true;
      if (header.empty()) {
        header.assign(jpc.begin(), jpc.begin() + 0x20);
      }
      Bytes blk(jpc.begin() + bo, jpc.begin() + be);
      const uint8_t tex_num = v.U8(bo + 0x16);
      size_t b = bo + 0x20;
      for (uint32_t i = 0, n = v.U32(bo + 0xC); i < n; ++i) {
        const uint32_t size = v.U32(b + 4);
        if (v.U32(b) == 0x54444231 /* TDB1 */) {
          for (uint32_t t = 0; t < tex_num && b + 0xC + 2 * t + 2 <= b + size;
               ++t) {
            const uint16_t src = v.U16(b + 0xC + 2 * t);
            if (src >= texture_count) {
              continue;
            }
            const size_t stub = tex_base + static_cast<size_t>(src) * 0x20;
            if (v.U32(stub) != 0x54455831 /* TEX1 */) {
              throw FormatError(name + ": bad texture block");
            }
            char tn[0x15] = {};
            std::memcpy(tn, jpc.data() + stub + 0xC, 0x14);
            size_t ni = 0;
            while (ni < tex_names.size() && tex_names[ni] != tn) {
              ++ni;
            }
            if (ni == tex_names.size()) {
              tex_names.push_back(tn);
              tex_stubs.emplace_back(jpc.begin() + stub,
                                     jpc.begin() + stub + 0x20);
            }
            const size_t at = (b - bo) + 0xC + 2 * t;
            blk[at] = static_cast<uint8_t>(ni >> 8);
            blk[at + 1] = static_cast<uint8_t>(ni);
          }
        }
        b += size;
      }
      blocks.push_back(std::move(blk));
    }
  }
  if (blocks.empty()) {
    throw FormatError("no Pscene file has WW Link's stage particles");
  }
  Writer w;
  w.bytes(header.data(), header.size());
  w.buf_[8] = static_cast<uint8_t>(blocks.size() >> 8);
  w.buf_[9] = static_cast<uint8_t>(blocks.size());
  w.buf_[0xA] = static_cast<uint8_t>(tex_stubs.size() >> 8);
  w.buf_[0xB] = static_cast<uint8_t>(tex_stubs.size());
  for (const Bytes& b : blocks) {
    w.bytes(b.data(), b.size());
  }
  for (const Bytes& t : tex_stubs) {
    w.bytes(t.data(), t.size());
  }
  return std::move(w.buf_);
}

// Wind Waker's own sound data (JAudio v1, kept as-is in WWHD's
// AudioRes/JAudioRes) for ww_link/audio/sound.cc, which runs WW's sound-effect
// sequence itself: the init file (sound table, instrument banks, wave tables),
// the sound-effect sequence (JaiSeq.bdt entry 5) and the wave archives Link's
// sounds use.
void CopyWwAudio(const std::string& jaudio_dir, const fs::path& out) {
  const Bytes aaf = ReadWholeFile(jaudio_dir + "/JaiInit.aaf");
  WriteWholeFile((out / "JaiInit.aaf").string(), aaf);
  const Bytes bdt = ReadWholeFile(jaudio_dir + "/Seqs/JaiSeq.bdt");
  const View bv(bdt);
  const uint32_t se_off = bv.U32(0x20 + 8 * 5), se_size = bv.U32(0x24 + 8 * 5);
  if (static_cast<size_t>(se_off) + se_size > bdt.size()) {
    throw FormatError("JaiSeq.bdt: bad sound-effect sequence entry");
  }
  WriteWholeFile((out / "se.bms").string(),
                 Bytes(bdt.begin() + se_off, bdt.begin() + se_off + se_size));
  // every sequence: WW's music (battle theme) too
  WriteWholeFile((out / "JaiSeq.bdt").string(), bdt);
  // wave systems by header ID (a wave ID's high half): resident music (0, the
  // item-get fanfares), field music (1, the battle theme), system SE, Link's
  // motion, his voice, footsteps, object SE, character voices, atmosphere
  const View v(aaf);
  size_t pos = 0;
  for (;;) {
    const uint32_t type = v.U32(pos);
    pos += 4;
    if (type == 0) {
      break;
    }
    if (type != 2 && type != 3) {
      pos += 12;
      continue;
    }
    for (; v.U32(pos) != 0; pos += 12) {
      const uint32_t off = v.U32(pos);
      if (type != 3 || v.U32(off) != 0x57535953 /* WSYS */) {
        continue;
      }
      switch (v.U32(off + 8)) {
        case 0x00:
        case 0x01:
        case 0x46:
        case 0x80:
        case 0x81:
        case 0x82:
        case 0x83:
        case 0x84:
        case 0x87:
        case 0x8C: break;
        default: continue;
      }
      const size_t winf = off + v.U32(off + 0x10);
      const std::string aw_name(
          reinterpret_cast<const char*>(aaf.data() + off + v.U32(winf + 8)));
      WriteWholeFile((out / aw_name).string(),
                     ReadWholeFile(jaudio_dir + "/Banks/" + aw_name));
    }
    pos += 4;
  }
}

// Optional tunics for TP's armours (user), each a recoloured Link.bfres
// linktexS3TC in a Wind Waker HD skin mod's permanent_3d.pack (CREDITS.md):
// packs/zora = rs9f's "Blue Tunic" (gamebanana.com/mods/523301), packs/magic =
// Fangal_Airbag's "Link with red clothes" (gamebanana.com/mods/248071), both CC
// BY-NC-ND 4.0. Never bundled: the user's own downloads, unzipped anywhere
// under <mod data>/packs/<armour>/. Converted like his other textures into
// bti/linktex_<armour>.bti (clothes.inc wears them).
constexpr const char* kTunics[] = {"zora", "magic"};

// Returns the first permanent_3d.pack found under packs/<armour>/ in `out`'s
// parent folder, or an empty path when there is none.
fs::path TunicPack(const fs::path& out, const char* armour) {
  std::error_code ec;
  const fs::path dir = out.parent_path() / "packs" / armour;
  if (!fs::is_directory(dir, ec)) {
    return {};
  }
  for (fs::recursive_directory_iterator it(dir, ec), end; it != end;
       it.increment(ec)) {
    if (it->path().filename() == "permanent_3d.pack") {
      return it->path();
    }
  }
  return {};
}

// The sumo body pack (SumoPack): a GameCube Link.arc anywhere under <mod
// data>/packs/sumo/.
fs::path SumoPackPath(const fs::path& out) {
  std::error_code ec;
  const fs::path dir = out.parent_path() / "packs" / "sumo";
  if (!fs::is_directory(dir, ec)) {
    return {};
  }
  for (fs::recursive_directory_iterator it(dir, ec), end; it != end;
       it.increment(ec)) {
    if (it->path().filename() == "Link.arc") {
      return it->path();
    }
  }
  return {};
}

// Fills `sp` from the sumo pack's cl model and its linktexbci4 texture. Returns
// false when there is no pack or it lacks either file; throws when the pack is
// broken.
bool LoadSumoPack(const fs::path& out, SumoPack& sp) {
  const fs::path arc = SumoPackPath(out);
  if (arc.empty()) {
    return false;
  }
  const Bytes* cl = nullptr;
  const Bytes* tex = nullptr;
  const auto files = gc::RarcFiles(ReadWholeFile(arc.string()));
  auto ends = [](const std::string& s, const char* e) {
    const size_t n = std::strlen(e);
    return s.size() >= n && s.compare(s.size() - n, n, e) == 0;
  };
  for (const auto& [path, data] : files) {
    if (ends(path, "/cl.bdl") || ends(path, "/cl.bmd")) {
      cl = &data;
    }
    if (ends(path, "/linktexbci4.bti")) {
      tex = &data;
    }
  }
  if (!cl || !tex) {
    return false;
  }
  sp.model = gc::ReadModel(*cl);
  gc::DecodeBti(*tex, sp.tex_w, sp.tex_h, sp.tex_rgba);
  return true;
}

// Returns the manifest lines that record which optional packs were there
// (tunics=, sumo=). CacheIsCurrent compares them, so adding or removing a
// pack converts again.
std::string TunicTag(const fs::path& out) {
  std::string t = "tunics=";
  for (const char* a : kTunics) {
    t += TunicPack(out, a).empty() ? "0" : "1";
  }
  return t + "\nsumo=" + (SumoPackPath(out).empty() ? "0" : "1") + "\n";
}

// Writes out/manifest.txt: the converter version, the source folder and the
// pack lines, which CacheIsCurrent checks.
void WriteManifest(const fs::path& out, const std::string& game_dir) {
  Writer w;
  const std::string text =
      "zeldamix-hd-cache\nversion=" + std::to_string(kConverterVersion) +
      "\nsource=" + game_dir + "\n" + TunicTag(out);
  w.Str(text.c_str());
  WriteWholeFile((out / "manifest.txt").string(), w.buf_);
}

}  // namespace

bool CacheIsCurrent(const std::string& out_dir) {
  try {
    const Bytes b =
        ReadWholeFile((fs::path(out_dir) / "manifest.txt").string());
    const std::string s(b.begin(), b.end());
    // converted again when a tunic pack is added or removed
    return s.find("version=" + std::to_string(kConverterVersion) + "\n") !=
               std::string::npos &&
           s.find(TunicTag(fs::path(out_dir))) != std::string::npos;
  } catch (const std::exception&) {
    return false;
  }
}

ConvertReport convert_all(const std::string& game_dir,
                          const std::string& out_dir,
                          const Progress& progress) {
  ConvertReport rep;
  try {
    const fs::path out(out_dir);
    progress("Reading Wind Waker HD files", 0.0f);
    const Sources src = LoadSources(game_dir);
    const Decoded ramp = Decode(src.always, "toon");

    // every model in Link.bfres (tww's Link.arc BDLs: body, hair, hands,
    // swords, shields, items)
    const auto models = src.link.ModelNames();
    std::string failed;
    std::map<std::string, int> cl_tex;  // cl's texture table, for the face btps
    // the optional sumo body (SumoPack), appended to cl when the user has the
    // pack
    SumoPack sumo;
    bool have_sumo = false;
    try {
      have_sumo = LoadSumoPack(out, sumo);
    } catch (const std::exception& e) {
      failed += std::string("packs/sumo: ") + e.what() + "\n";
    }
    for (size_t i = 0; i < models.size(); ++i) {
      progress("Converting model " + models[i],
               0.02f + 0.18f * static_cast<float>(i) /
                           static_cast<float>(models.size()));
      try {
        WriteWholeFile(
            (out / "models" / (models[i] + ".bmd")).string(),
            BuildModel(src, models[i], ramp,
                       models[i] == "cl" ? &cl_tex : nullptr, nullptr,
                       models[i] == "cl" && have_sumo ? &sumo : nullptr));
      } catch (const std::exception& e) {
        failed += models[i] + ": " + e.what() + "\n";
      }
    }
    if (!failed.empty()) {
      Writer fw;
      fw.Str(failed.c_str());
      WriteWholeFile((out / "models_failed.txt").string(), fw.buf_);
    }
    // Link.arc textures the player code reads directly (sword blur, lock-on
    // mark, casual clothes)
    for (const char* name : {"blur", "rock_mark", "linktexbci4"}) {
      try {
        WriteWholeFile((out / "bti" / (std::string(name) + ".bti")).string(),
                       j3d::WriteBti(ToGxAlbedo(name, Decode(src.link, name))));
      } catch (const std::exception&) {
      }
    }
    // his tunics for TP's armours: the packs' body textures, if the user has
    // them (TunicPack)
    for (const char* armour : kTunics) {
      const fs::path bti =
          out / "bti" / ("linktex_" + std::string(armour) + ".bti");
      std::error_code ec;
      fs::remove(bti, ec);
      const fs::path pack = TunicPack(out, armour);
      if (pack.empty()) {
        continue;
      }
      try {
        const bfres::File skin(
            PackFile(ReadWholeFile(pack.string()), "Link.szs", "Link.bfres"));
        WriteWholeFile(bti.string(),
                       j3d::WriteBti(ToGxAlbedo("linktexS3TC",
                                                Decode(skin, "linktexS3TC"))));
      } catch (const std::exception&) {
      }
    }
    // Wind Waker's Z-target arrow (tww d_attention.cpp: Always yazirushi_01
    // with the yj_in/out/scale/ loop/delete bck + bpk), drawn over TP's lock-on
    // target while WW Link plays (ww_link/camera/lock_on_arrow.cc)
    try {
      const bfres::Model arrow = src.always.model("yazirushi_01");
      WriteWholeFile(
          (out / "always" / "yazirushi_01.bmd").string(),
          BuildModel(src, "yazirushi_01", ramp, nullptr, &src.always));
      for (const char* an :
           {"yj_in", "yj_out", "yj_scale", "yj_loop", "yj_delete"}) {
        WriteWholeFile((out / "always" / (std::string(an) + ".bck")).string(),
                       j3d::WriteBck(BuildAnim(src.always.skeletal_anim(an),
                                               arrow.skeleton)));
        WriteColorAnims(src.always.shader_param_anim(an), out / "always", an);
      }
    } catch (const std::exception& e) {
      Writer ew;
      ew.Str(e.what());
      WriteWholeFile((out / "always" / "failed.txt").string(), ew.buf_);
    }
    // Wind Waker's magic jars (tww d_item_data: Always BDL mpoda small / mpodb
    // large), dropped for WW Link's magic (ww_link/ww_items/magic_meter.cc)
    for (const char* jar : {"mpoda", "mpodb"}) {
      try {
        WriteWholeFile((out / "always" / (std::string(jar) + ".bmd")).string(),
                       BuildModel(src, jar, ramp, nullptr, &src.always));
      } catch (const std::exception& e) {
        Writer ew;
        ew.Str(e.what());
        WriteWholeFile(
            (out / "always" / (std::string(jar) + "_failed.txt")).string(),
            ew.buf_);
      }
    }
    // Wind Waker HD's item icons for the WW item ring
    // (ww_link/ww_items/item_ring.cc): icons/*.bti
    try {
      ConvertItemIcons(game_dir, out.string());
      ConvertTelescopeHud(game_dir, out.string());
      ConvertCharmHud(game_dir, out.string());
    } catch (const std::exception& e) {
      Writer ew;
      ew.Str(e.what());
      WriteWholeFile((out / "icons" / "failed.txt").string(), ew.buf_);
    }
    // Textures HD moved out of the game code into ProgramTexture.szs (GameCube
    // kept them in the DOL): the hookshot's chain (tww d_a_hookshot.cpp
    // l_chainS3TCTEX)
    try {
      const fs::path pt = fs::path(game_dir) / "content" / "Common" /
                          "ProgramTexture" / "ProgramTexture.szs";
      const bfres::File prog(SarcGet(MaybeYaz0(ReadWholeFile(pt.string())),
                                     "ProgramTexture.bfres"));
      WriteWholeFile(
          (out / "bti" / "chain.bti").string(),
          j3d::WriteBti(ToGxAlbedo("chain", Decode(prog, "chainS3TC"))));
    } catch (const std::exception&) {
    }
    // the Grappling Hook's rope (tww d_a_himo2.cpp: Always BTI_ROPE, its 3D
    // lines)
    try {
      WriteWholeFile(
          (out / "bti" / "rope.bti").string(),
          j3d::WriteBti(ToGxAlbedo("rope", Decode(src.always, "rope"))));
    } catch (const std::exception&) {
    }
    // Link.arc's own animations (sword grip, shield, Deku Leaf...): on the
    // model whose skeleton fits
    for (const auto& an : src.link.SkeletalAnimNames()) {
      const auto a = src.link.skeletal_anim(an);
      for (const auto& mn : models) {
        const bfres::Model m = src.link.model(mn);
        bool fits = !a.bones.empty();
        for (const auto& b : a.bones) {
          bool found = false;
          for (const auto& mb : m.skeleton.bones) {
            found |= mb.name == b.name;
          }
          fits &= found;
        }
        if (fits) {
          WriteWholeFile((out / "link_anims" / (an + ".bck")).string(),
                         j3d::WriteBck(BuildAnim(a, m.skeleton)));
          break;
        }
      }
    }

    // LkAnm holds the body's animations and the ones for his equipment (sword
    // swings animate the blade's own bones): each is written against the
    // skeleton that has all its bones, cl first.
    const bfres::Model cl = src.link.model("cl");
    std::vector<bfres::Model> equip;
    for (const auto& mn : models) {
      if (mn != "cl") {
        equip.push_back(src.link.model(mn));
      }
    }
    auto fits = [](const bfres::SkeletalAnim& a, const bfres::Model& m) {
      if (a.bones.empty()) {
        return false;
      }
      for (const auto& b : a.bones) {
        bool found = false;
        for (const auto& mb : m.skeleton.bones) {
          found |= mb.name == b.name;
        }
        if (!found) {
          return false;
        }
      }
      return true;
    };
    const auto anims = src.lkanm.SkeletalAnimNames();
    for (size_t i = 0; i < anims.size(); ++i) {
      if (i % 16 == 0) {
        progress("Converting animations (" + std::to_string(i) + "/" +
                     std::to_string(anims.size()) + ")",
                 0.2f + 0.8f * static_cast<float>(i) /
                            static_cast<float>(anims.size()));
      }
      const auto a = src.lkanm.skeletal_anim(anims[i]);
      const bfres::Model* target = &cl;
      if (!fits(a, cl)) {
        for (const auto& m : equip) {
          if (fits(a, m)) {
            target = &m;
            break;
          }
        }
      }
      WriteWholeFile((out / "anims" / (anims[i] + ".bck")).string(),
                     j3d::WriteBck(BuildAnim(a, target->skeleton)));
    }
    // Wind Waker's Link demo animations (LkD00 / LkD01, WW dProcTool's demo
    // archive) whose names start with one of kLkdPrefixes -> lkd/<name>.bck
    // (ww_link/player_unit/cutscenes/ww_demo_anims.inc loads them by name)
    try {
      const fs::path pk = fs::path(game_dir) / "content" / "Common" / "Pack" /
                          "permanent_3d.pack";
      const Bytes pack_bytes = ReadWholeFile(pk.string());
      for (const char* lk : {"LkD00", "LkD01"}) {
        const bfres::File lkd(PackFile(pack_bytes, std::string(lk) + ".szs",
                                       std::string(lk) + ".bfres"));
        for (const auto& an : lkd.SkeletalAnimNames()) {
          bool want = false;
          for (const char* pre : kLkdPrefixes) {
            want = want || an.rfind(pre, 0) == 0;
          }
          if (!want) {
            continue;
          }
          const auto a = lkd.skeletal_anim(an);
          if (!fits(a, cl)) {
            continue;
          }
          WriteWholeFile((out / "lkd" / (an + ".bck")).string(),
                         j3d::WriteBck(BuildAnim(a, cl.skeleton)));
        }
      }
    } catch (const std::exception& e) {
      Writer ew;
      ew.Str(e.what());
      WriteWholeFile((out / "lkd" / "failed.txt").string(), ew.buf_);
    }
    // Material color animations (HD shader param anims, GameCube registers as
    // params): tev_colorN -> brk (TEV color register N), mat_color0 -> bpk
    // (material color).
    for (const bfres::File* f : {&src.lkanm, &src.link}) {
      for (const auto& name : f->ShaderParamAnimNames()) {
        WriteColorAnims(f->shader_param_anim(name), out / "mat_anims", name);
      }
    }
    // Texture SRT animations (HD group 5: texmtxN params) -> btk
    for (const bfres::File* f : {&src.lkanm, &src.link}) {
      for (const auto& name : f->ShaderParamAnimNames(5)) {
        const auto sa = f->shader_param_anim(name, 5);
        j3d::TexSrtAnim btk;
        btk.frame_count = std::max(1, sa.frame_count);
        btk.loop = sa.loop;
        for (const auto& m : sa.materials) {
          for (const auto& prm : m.params) {
            if (prm.name.rfind("texmtx", 0) != 0) {
              continue;
            }
            j3d::TexSrtTrack t;
            t.material = m.material;
            t.tex_mtx = prm.name.back() - '0';
            static const float kDefault[5] = {1, 1, 0, 0, 0};
            for (int c = 0; c < 5; ++c) {
              const uint32_t target = static_cast<uint32_t>((c + 1) * 4);
              float constant = kDefault[c];
              for (const auto& k : prm.constants) {
                if (k.first == target) {
                  constant = k.second;
                }
              }
              const bfres::Curve* curve = nullptr;
              for (const auto& cv : prm.curves) {
                if (cv.target_offset == target) {
                  curve = &cv;
                }
              }
              for (int fr = 0; fr <= btk.frame_count; ++fr) {
                t.srt[c].push_back(curve ? curve->Eval(static_cast<float>(fr))
                                         : constant);
              }
            }
            btk.tracks.push_back(std::move(t));
          }
        }
        if (!btk.tracks.empty()) {
          WriteWholeFile((out / "mat_anims" / (name + ".btk")).string(),
                         j3d::WriteBtk(btk));
        }
      }
    }
    // Face animations (HD group 6, FTXP: eyes, brows, mouth) -> btp, against
    // cl's texture table
    for (const auto& name : src.lkanm.TexPatternAnimNames()) {
      const j3d::TexPatternAnim btp =
          BuildBtp(src.lkanm.tex_pattern_anim(name), cl_tex);
      if (!btp.tracks.empty()) {
        WriteWholeFile((out / "mat_anims" / (name + ".btp")).string(),
                       j3d::WriteBtp(btp));
      }
    }
    // LkAnm's embedded files: sword swing paths (*.pos, the sword blur) and
    // sound timings (*.bas)
    for (const auto& name : src.lkanm.EmbeddedNames()) {
      WriteWholeFile((out / "lkanm_ext" / name).string(),
                     src.lkanm.Embedded(name));
    }
    // Wind Waker's sound data: ww_link/audio/sound.cc plays Link's sounds from
    // it
    progress("Copying Wind Waker sounds", 0.985f);
    try {
      const std::string jaudio = (fs::path(game_dir) / "content" / "Cafe" /
                                  "US" / "AudioRes" / "JAudioRes")
                                     .string();
      CopyWwAudio(jaudio, out / "sound");
    } catch (const std::exception& e) {
      Writer ew;
      ew.Str(e.what());
      WriteWholeFile((out / "sound" / "failed.txt").string(), ew.buf_);
    }
    // Wind Waker's common particles (charge sparks, spin swirl, hit sparks,
    // dust): common.jpc
    progress("Converting particles", 0.99f);
    try {
      const fs::path szs = fs::path(game_dir) / "content" / "Common" /
                           "Particle" / "Particle.szs";
      const bfres::File particles(
          SarcGet(MaybeYaz0(ReadWholeFile(szs.string())), "Particle.bfres"));
      std::string missing;
      WriteWholeFile(
          (out / "particle" / "common.jpc").string(),
          RebuildJpc(particles.Embedded("common.jpc"), particles, missing));
      WriteWholeFile((out / "particle" / "link_scene.jpc").string(),
                     RebuildJpc(LinkSceneJpc(particles), particles, missing));
      if (!missing.empty()) {
        Writer mw;
        mw.Str(("textures not found:\n" + missing).c_str());
        WriteWholeFile((out / "particle" / "missing.txt").string(), mw.buf_);
      }
    } catch (const std::exception& e) {
      Writer ew;
      ew.Str(e.what());
      WriteWholeFile((out / "particle" / "failed.txt").string(), ew.buf_);
    }
    WriteManifest(out, game_dir);
    progress("Done", 1.0f);
    rep.ok = true;
  } catch (const std::exception& e) {
    rep.ok = false;
    rep.error = e.what();
  }
  return rep;
}

// Row-level entry points named in sheets/assets.json (parser column).
Bytes conv_fmdl_to_bdl(const std::string& game_dir, const std::string& model) {
  const Sources src = LoadSources(game_dir);
  return BuildModel(src, model, Decode(src.always, "toon"));
}

Bytes conv_ftex_to_bti(const std::string& game_dir,
                       const std::string& texture) {
  const Sources src = LoadSources(game_dir);
  j3d::Model m;
  m.textures.push_back(ToGxAlbedo(texture, Decode(src.link, texture)));
  return m.textures[0].data;
}

Bytes conv_ftxp_to_btp(const std::string& game_dir, const std::string& anim) {
  const Sources src = LoadSources(game_dir);
  std::map<std::string, int> cl_tex;
  BuildModel(src, "cl", Decode(src.always, "toon"), &cl_tex);
  return j3d::WriteBtp(BuildBtp(src.lkanm.tex_pattern_anim(anim), cl_tex));
}

Bytes conv_fska_to_bck(const std::string& game_dir, const std::string& anim) {
  const Sources src = LoadSources(game_dir);
  return j3d::WriteBck(
      BuildAnim(src.lkanm.skeletal_anim(anim), src.link.model("cl").skeleton));
}

}  // namespace hd
