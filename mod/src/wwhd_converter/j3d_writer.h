// Writers for the J3D formats Twilight Princess loads: BMD models (with TEX1
// textures) and BCK joint animations. Input is a neutral description built by
// convert.cc.
#ifndef ZELDAMIX_WWHD_CONVERTER_J3D_WRITER_H_
#define ZELDAMIX_WWHD_CONVERTER_J3D_WRITER_H_

#include "wwhd_converter/big_endian_bytes.h"
#include "wwhd_converter/skinning.h"

#include <array>
#include <string>
#include <vector>

namespace hd::j3d {

// ---- textures (GX formats) ----
// The GX texture formats the writers emit (GX_TF_* values).
enum TexFormat : uint8_t {
  GX_TF_I8 = 1,
  GX_TF_IA4 = 2,
  GX_TF_IA8 = 3,
  GX_TF_RGB5A3 = 5,
  GX_TF_RGBA8 = 6,
  GX_TF_CMPR = 0xE
};

// A texture for a model's TEX1 or a standalone BTI.
struct Texture {
  std::string name;
  TexFormat format = GX_TF_RGBA8;
  uint16_t width = 0, height = 0;
  uint8_t wrap_s = 1, wrap_t = 1;  // 0 clamp, 1 repeat, 2 mirror
  bool alpha = false;
  Bytes data;  // already in GX tiled layout
};

// These encode a row-major RGBA8 image (w x h x 4 bytes) in GX's tiled layout:
// RGBA8; I8 from byte `channel` of each pixel; IA8 / IA4 from the given
// intensity and alpha bytes. Tiles past the image's edge are padded with 0.
Bytes EncodeRgba8(const Bytes& rgba, uint32_t w, uint32_t h);
Bytes EncodeI8(const Bytes& rgba, uint32_t w, uint32_t h, int channel);
Bytes EncodeIa8(const Bytes& rgba, uint32_t w, uint32_t h,
                int intensity_channel, int alpha_channel);
Bytes EncodeIa4(const Bytes& rgba, uint32_t w, uint32_t h,
                int intensity_channel, int alpha_channel);
// Lossless BC1 -> CMPR repack (blocks in row-major BC order).
Bytes Bc1ToCmpr(const Bytes& bc1_blocks, uint32_t w, uint32_t h);

// ---- materials ----
// Which GX setup (lighting channels, TEV stages, blending) the BMD writer
// gives a material.
enum class MatKind {
  // albedo * TP lighting * toon ramp band, + C0, + K0 (HD render state: opaque)
  kToon,
  // albedo * flat tone (material color set per frame), + C0, + K0: WW faces are
  // lit flat
  kFace,
  kToonCutout,  // kToon with alpha test on the albedo alpha
  kEyeMask,   // HD eye: mask texture (R white, G outline) over a pupil texture
  kBrowMask,  // HD brow: mask texture, dark color where set
  // unlit translucent effect (sword glow, stab flash, auras): lerp(C1, C0,
  // tex), alpha tex*mat, additive
  kEffect,
  // unlit flat color = material color (bpk-animated), alpha blended, drawn over
  // the scene (Z-target arrow)
  kCursor,
  // kToon, its colour C2 (HD konst2, brk-animated per bottle content) plus C1
  // (HD tev_color1 add)
  kLiquid,
  // unlit see-through glass: colour C2, alpha lerp(C1 alpha, 1, tex alpha) (the
  // bottle)
  kGlass,
};

// A material as the BMD writer takes it. Texture fields index Model::textures;
// -1 means none.
struct Material {
  std::string name;
  MatKind kind = MatKind::kToon;
  int albedo = -1;  // texture index in the model
  int ramp = -1;    // toon ramp texture
  int pupil = -1;   // kEyeMask only
  bool cull_back = true;
  // kEffect: C0, C1, material color
  std::array<float, 4> tev0{1, 1, 1, 1}, tev1{1, 1, 1, 1}, mat0{1, 1, 1, 1};
  std::array<float, 4> tev2{1, 1, 1, 1};  // kLiquid: C2 (its colour)
  int albedo2 = -1;  // kEffect: second texture (sampled through tex matrix 1)
  // kEffect: additive glow shell, color = C1 * tex * 2 (sword light:
  // lightSaver)
  bool glow = false;
  // kEffect: magic armour, added at full strength: 1 shell lerp(C2, C1, tex)
  // x2, 2 aura C1 * tex x2
  uint8_t armor_glow = 0;
  // kEffect: ice arrow ice (gicer00 / gicer01 icerock*): opaque, light blue to
  // white by tex, unlit
  bool ice_rock = false;
  // kEffect: magic arrow aura (garw*: glitter*): tex0 through texmtx0, alpha
  // tex
  // * C2 alpha (HD konst2, its fade), added
  bool glitter = false;
  // kToon: + C1 (HD animates tev_color1 there: the bomb's fuse flash), C1
  // starts black
  bool add_c1 = false;
  // kEffect: per texture matrix scaleU, scaleV, rotation (rad), transU, transV
  // (Maya convention)
  std::vector<std::array<float, 5>> tex_mtx;
};

// ---- geometry ----
// A joint in bind pose, relative to its parent. Joint 0 must be the root;
// every other joint needs a parent.
struct Joint {
  std::string name;
  int parent = -1;  // joint index; -1 for the root
  std::array<float, 3> scale{1, 1, 1};
  std::array<float, 3> rot{0, 0, 0};  // Euler XYZ radians
  std::array<float, 3> trans{0, 0, 0};
  // don't inherit the parent's scale (Maya segment scale compensate)
  bool scale_compensate = false;
  // J3D shape matrix type for shapes on it: 1 billboard, 2 Y-axis billboard
  uint8_t billboard = 0;
};

// One vertex of a Shape.
struct Vertex {
  std::array<float, 3> pos;  // already in the space its draw matrix expects
  std::array<float, 3> nrm;
  std::array<uint8_t, 4> clr;
  std::array<float, 2> uv;
  uint16_t draw;  // DRW1 index
};

// A mesh: its vertices and triangles.
struct Shape {
  std::string name;
  int material = 0;  // index into Model::materials
  int joint = 0;  // hierarchy parent (tww reaches meshes through their joints)
  std::vector<Vertex> verts;
  std::vector<uint32_t> tris;  // indices into verts, three per triangle
};

// Everything WriteBmd writes. AddSkinnedShapes fills draws, envelopes and
// shapes.
struct Model {
  std::vector<Joint> joints;
  std::vector<Mtx34> inv_bind;  // per joint (inverse of bind-pose world matrix)
  // A DRW1 entry: one joint's matrix, or a weighted envelope.
  struct Draw {
    bool weighted;
    uint16_t index;  // joint (unweighted) or envelope (weighted)
  };
  std::vector<Draw> draws;
  // Per envelope: (joint, weight) pairs.
  std::vector<std::vector<std::pair<uint16_t, float>>> envelopes;
  std::vector<Shape> shapes;
  std::vector<Material> materials;
  std::vector<Texture> textures;
};

// Builds draws/envelopes and converts vertices to the spaces J3D expects from
// skinned shapes. material_of maps a BFRES material index to an index into
// model.materials.
void AddSkinnedShapes(Model& model, const std::vector<SkinnedShape>& shapes,
                      const std::vector<int>& material_of,
                      const std::vector<Mtx34>& bind_world);

// Returns `m` as a J3D2bmd3 file (INF1, VTX1, EVP1, DRW1, JNT1, SHP1, MAT3,
// TEX1). Throws FormatError when it has no joints or more distinct vertex
// attribute values than 16-bit indices reach.
Bytes WriteBmd(const Model& m);

// Standalone BTI (ResTIMG header + image data), as TP's resource code hands to
// J3D/GX.
Bytes WriteBti(const Texture& t);

// ---- animations ----
// One joint's animation, sampled every frame.
struct JointTrack {
  // Keys per frame (frame_count + 1 values), for S/R/T x/y/z. Rotation in
  // radians.
  std::array<std::vector<float>, 3> scale, rot, trans;
};

// A skeletal animation for WriteBck.
struct Anim {
  int frame_count = 0;
  bool loop = false;
  std::vector<JointTrack> joints;  // one per model joint, in joint order
};

// Material color animations (J3D brk: TEV color registers; bpk: material
// color), one value per frame per component in 0..255 units.
struct ColorTrack {
  std::string material;
  int color_id = 0;  // brk: TEV color register (tev_colorN -> N)
  // per frame (frame_count + 1 samples)
  std::array<std::vector<float>, 4> rgba;
};
struct ColorAnim {
  int frame_count = 0;
  bool loop = false;
  std::vector<ColorTrack> tracks;
};
// Texture SRT animations (J3D btk): per animated texture matrix, per frame.
struct TexSrtTrack {
  std::string material;
  int tex_mtx = 0;  // material texture matrix slot
  // scaleU, scaleV, rotation (rad), transU, transV
  std::array<std::vector<float>, 5> srt;
};
struct TexSrtAnim {
  int frame_count = 0;
  bool loop = false;
  std::vector<TexSrtTrack> tracks;
};
// Texture pattern animations (J3D btp): per material texture slot, the model's
// TEX1 texture index per frame (one value = constant).
struct TexPatternTrack {
  std::string material;
  int tex_map = 0;                // material texture slot (texNo index)
  std::vector<uint16_t> texture;  // TEX1 index per frame
};
struct TexPatternAnim {
  int frame_count = 0;
  bool loop = false;
  std::vector<TexPatternTrack> tracks;
};
// These return the animation as a J3D file: btp, btk, brk (TEV color
// registers) or bpk (material color).
Bytes WriteBtp(const TexPatternAnim& a);
Bytes WriteBtk(const TexSrtAnim& a);
Bytes WriteBrk(const ColorAnim& a);
Bytes WriteBpk(const ColorAnim& a);

// Returns `a` as a J3D1bck1 file, its keys thinned out where J3D's Hermite
// interpolation still reproduces every frame closely. Throws FormatError when a
// key table outgrows 16-bit indices.
Bytes WriteBck(const Anim& a);

}  // namespace hd::j3d

#endif  // ZELDAMIX_WWHD_CONVERTER_J3D_WRITER_H_
