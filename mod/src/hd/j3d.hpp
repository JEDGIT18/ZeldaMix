// Writers for the J3D formats Twilight Princess loads: BMD models (with TEX1 textures) and BCK
// joint animations. Input is a neutral description built by convert.cpp.
#pragma once

#include "hd/bytes.hpp"
#include "hd/skin.hpp"

#include <array>
#include <string>
#include <vector>

namespace hd::j3d {

// ---- textures (GX formats) ----
enum TexFormat : uint8_t { GX_TF_I8 = 1, GX_TF_IA4 = 2, GX_TF_IA8 = 3, GX_TF_RGB5A3 = 5, GX_TF_RGBA8 = 6, GX_TF_CMPR = 0xE };

struct Texture {
    std::string name;
    TexFormat format = GX_TF_RGBA8;
    uint16_t width = 0, height = 0;
    uint8_t wrapS = 1, wrapT = 1;  // 0 clamp, 1 repeat, 2 mirror
    bool alpha = false;
    Bytes data;  // already in GX tiled layout
};

Bytes encode_rgba8(const Bytes& rgba, uint32_t w, uint32_t h);
Bytes encode_i8(const Bytes& rgba, uint32_t w, uint32_t h, int channel);
Bytes encode_ia8(const Bytes& rgba, uint32_t w, uint32_t h, int intensityChannel, int alphaChannel);
Bytes encode_ia4(const Bytes& rgba, uint32_t w, uint32_t h, int intensityChannel, int alphaChannel);
// Lossless BC1 -> CMPR repack (blocks in row-major BC order).
Bytes bc1_to_cmpr(const Bytes& bc1Blocks, uint32_t w, uint32_t h);

// ---- materials ----
enum class MatKind {
    // albedo * TP lighting * toon ramp band, + C0, + K0 (HD render state: opaque)
    Toon,
    // albedo * flat tone (material color set per frame), + C0, + K0: WW faces are lit flat
    Face,
    ToonCutout,  // Toon with alpha test on the albedo alpha
    EyeMask,     // HD eye: mask texture (R white, G outline) over a pupil texture
    BrowMask,    // HD brow: mask texture, dark color where set
    // unlit translucent effect (sword glow, stab flash, auras): lerp(C1, C0, tex), alpha tex*mat, additive
    Effect,
    // unlit flat color = material color (bpk-animated), alpha blended, drawn over the scene (Z-target arrow)
    Cursor,
    // Toon, its colour C2 (HD konst2, brk-animated per bottle content) plus C1 (HD tev_color1 add)
    Liquid,
    // unlit see-through glass: colour C2, alpha lerp(C1 alpha, 1, tex alpha) (the bottle)
    Glass,
};

struct Material {
    std::string name;
    MatKind kind = MatKind::Toon;
    int albedo = -1;  // texture index in the model
    int ramp = -1;    // toon ramp texture
    int pupil = -1;   // EyeMask only
    bool cullBack = true;
    // Effect: C0, C1, material color
    std::array<float, 4> tev0{1, 1, 1, 1}, tev1{1, 1, 1, 1}, mat0{1, 1, 1, 1};
    std::array<float, 4> tev2{1, 1, 1, 1};  // Liquid: C2 (its colour)
    int albedo2 = -1;  // Effect: second texture (sampled through tex matrix 1)
    // Effect: additive glow shell, color = C1 * tex * 2 (sword light: lightSaver)
    bool glow = false;
    // Effect: magic armour, added at full strength: 1 shell lerp(C2, C1, tex) x2, 2 aura C1 * tex x2
    uint8_t armorGlow = 0;
    // Effect: ice arrow ice (gicer00 / gicer01 icerock*): opaque, light blue to white by tex, unlit
    bool iceRock = false;
    // Effect: magic arrow aura (garw*: glitter*): tex0 through texmtx0, alpha tex * C2 alpha (HD konst2, its fade), added
    bool glitter = false;
    // Toon: + C1 (HD animates tev_color1 there: the bomb's fuse flash), C1 starts black
    bool addC1 = false;
    // Effect: per texture matrix scaleU, scaleV, rotation (rad), transU, transV (Maya convention)
    std::vector<std::array<float, 5>> texMtx;
};

// ---- geometry ----
struct Joint {
    std::string name;
    int parent = -1;
    std::array<float, 3> scale{1, 1, 1};
    std::array<float, 3> rot{0, 0, 0};  // Euler XYZ radians
    std::array<float, 3> trans{0, 0, 0};
    // don't inherit the parent's scale (Maya segment scale compensate)
    bool scaleCompensate = false;
    // J3D shape matrix type for shapes on it: 1 billboard, 2 Y-axis billboard
    uint8_t billboard = 0;
};

struct Vertex {
    std::array<float, 3> pos;  // already in the space its draw matrix expects
    std::array<float, 3> nrm;
    std::array<uint8_t, 4> clr;
    std::array<float, 2> uv;
    uint16_t draw;  // DRW1 index
};

struct Shape {
    std::string name;
    int material = 0;
    int joint = 0;  // hierarchy parent (tww reaches meshes through their joints)
    std::vector<Vertex> verts;
    std::vector<uint32_t> tris;
};

struct Model {
    std::vector<Joint> joints;
    std::vector<Mtx34> invBind;  // per joint (inverse of bind-pose world matrix)
    struct Draw {
        bool weighted;
        uint16_t index;  // joint (unweighted) or envelope (weighted)
    };
    std::vector<Draw> draws;
    std::vector<std::vector<std::pair<uint16_t, float>>> envelopes;
    std::vector<Shape> shapes;
    std::vector<Material> materials;
    std::vector<Texture> textures;
};

// Builds draws/envelopes and converts vertices to the spaces J3D expects from skinned shapes.
// materialOf maps a BFRES material index to an index into model.materials.
void add_skinned_shapes(Model& model, const std::vector<SkinnedShape>& shapes, const std::vector<int>& materialOf,
    const std::vector<Mtx34>& bindWorld);

Bytes write_bmd(const Model& m);

// Standalone BTI (ResTIMG header + image data), as TP's resource code hands to J3D/GX.
Bytes write_bti(const Texture& t);

// ---- animations ----
struct JointTrack {
    // Keys per frame (frameCount + 1 values), for S/R/T x/y/z. Rotation in radians.
    std::array<std::vector<float>, 3> scale, rot, trans;
};

struct Anim {
    int frameCount = 0;
    bool loop = false;
    std::vector<JointTrack> joints;  // one per model joint, in joint order
};

// Material color animations (J3D brk: TEV color registers; bpk: material color), one value per
// frame per component in 0..255 units.
struct ColorTrack {
    std::string material;
    int colorId = 0;                            // brk: TEV color register (tev_colorN -> N)
    std::array<std::vector<float>, 4> rgba;     // per frame (frameCount + 1 samples)
};
struct ColorAnim {
    int frameCount = 0;
    bool loop = false;
    std::vector<ColorTrack> tracks;
};
// Texture SRT animations (J3D btk): per animated texture matrix, per frame.
struct TexSrtTrack {
    std::string material;
    int texMtx = 0;                              // material texture matrix slot
    // scaleU, scaleV, rotation (rad), transU, transV
    std::array<std::vector<float>, 5> srt;
};
struct TexSrtAnim {
    int frameCount = 0;
    bool loop = false;
    std::vector<TexSrtTrack> tracks;
};
// Texture pattern animations (J3D btp): per material texture slot, the model's TEX1 texture index
// per frame (one value = constant).
struct TexPatternTrack {
    std::string material;
    int texMap = 0;                  // material texture slot (texNo index)
    std::vector<uint16_t> texture;   // TEX1 index per frame
};
struct TexPatternAnim {
    int frameCount = 0;
    bool loop = false;
    std::vector<TexPatternTrack> tracks;
};
Bytes write_btp(const TexPatternAnim& a);
Bytes write_btk(const TexSrtAnim& a);
Bytes write_brk(const ColorAnim& a);
Bytes write_bpk(const ColorAnim& a);

Bytes write_bck(const Anim& a);

}  // namespace hd::j3d
