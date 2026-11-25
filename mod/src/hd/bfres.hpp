// Reader for Wii U BFRES (FRES version 3.x): models (skeleton, vertices,
// shapes, materials), textures, skeletal animations and texture-pattern
// animations. Only what the converter needs.
#ifndef ZELDAMIX_HD_BFRES_H_
#define ZELDAMIX_HD_BFRES_H_

#include "hd/bytes.hpp"
#include "hd/gx2.hpp"

#include <array>
#include <string>
#include <map>
#include <vector>

namespace hd::bfres {

struct Bone {
  std::string name;
  int index = 0;
  int parent = -1;
  int smooth_mtx = -1;
  int rigid_mtx = -1;
  uint32_t flags = 0;
  std::array<float, 3> scale{1, 1, 1};
  // Euler XYZ radians (w unused) or quaternion
  std::array<float, 4> rot{0, 0, 0, 1};
  std::array<float, 3> trans{0, 0, 0};
};

struct Skeleton {
  uint32_t flags = 0;
  bool euler_rotation = true;
  std::vector<Bone> bones;
  std::vector<uint16_t> matrix_to_bone;  // smooth matrices first, then rigid
  uint32_t smooth_count = 0, rigid_count = 0;
  // 3x4 row-major, per smooth matrix
  std::vector<std::array<float, 12>> inv_model_matrices;
};

struct Attribute {
  std::string name;
  uint32_t buffer = 0;
  uint32_t offset = 0;
  uint32_t format = 0;
};

struct VertexBuffer {
  uint32_t count = 0;
  uint32_t skin_count = 0;
  std::vector<Attribute> attrs;
  struct Buf {
    uint32_t stride = 0;
    const uint8_t* data = nullptr;
    uint32_t size = 0;
  };
  std::vector<Buf> buffers;

  const Attribute* find(const std::string& name) const;
  // Reads attribute `a` of vertex `v` into up to 4 floats (missing components
  // keep defaults).
  void read(const Attribute& a, uint32_t v, float out[4]) const;
};

struct Mesh {
  uint32_t primitive = 0;  // GX2PrimitiveType (4 = triangles, 6 = strip)
  std::vector<uint32_t> indices;
  uint32_t first_vertex = 0;
};

struct Shape {
  std::string name;
  uint32_t material = 0;
  uint32_t bone = 0;
  uint32_t vertex_buffer = 0;
  uint32_t skin_count = 0;
  std::vector<uint16_t> skin_bone_indices;
  std::vector<Mesh> lods;
};

struct Material {
  std::string name;
  std::vector<std::string> textures;  // texture names, in sampler order
  std::vector<std::string> samplers;  // sampler names (e.g. "_a0")
  // GX2 sampler words (clamp modes)
  std::vector<std::array<uint32_t, 3>> sampler_regs;
  // static float shader params (tev_color0, mat_color0...)
  std::map<std::string, std::vector<float>> params;
  // render state mode (low 2 bits): 1 opaque, 2 alpha mask, 3 custom
  // (translucent effects)
  uint32_t render_flags = 1;
};

struct Model {
  std::string name;
  Skeleton skeleton;
  std::vector<VertexBuffer> vertex_buffers;
  std::vector<Shape> shapes;
  std::vector<Material> materials;
};

struct Texture {
  std::string name;
  Gx2Surface surface;
};

struct Curve {
  uint32_t frame_type = 0, key_type = 0, curve_type = 0;
  // into the bone's anim data block (0x04 sx .. 0x2C rw)
  uint32_t target_offset = 0;
  float start_frame = 0, end_frame = 0, scale = 1, offset = 0;
  // integer curves (curve_type >= 4): the offset field as an int
  int32_t offset_int = 0;
  // curve_type: 0 cubic, 1 linear, 2 baked float, 4 step int, 5 baked int, 6
  // step bool, 7 baked bool
  std::vector<float> frames;
  // coefficients per key (count depends on curve_type)
  std::vector<std::array<float, 4>> keys;
  float eval(float frame) const;
};

struct BoneAnim {
  std::string name;
  uint32_t flags = 0;
  std::array<float, 3> base_scale{1, 1, 1};
  std::array<float, 4> base_rot{0, 0, 0, 1};
  std::array<float, 3> base_trans{0, 0, 0};
  std::vector<Curve> curves;
};

struct SkeletalAnim {
  std::string name;
  uint32_t flags = 0;
  bool loop = false;
  bool euler_rotation = true;
  int frame_count = 0;
  std::vector<BoneAnim> bones;
};

// Shader parameter animation (FSHU): HD keeps GameCube-style material registers
// as shader params (mat_color0, tev_color0..2, konst0..3), animated per
// component.
struct ShaderParamAnim {
  std::string name;
  int frame_count = 0;
  bool loop = false;
  struct Param {
    std::string name;           // e.g. "tev_color1", "mat_color0"
    std::vector<Curve> curves;  // targetOffset 0/4/8/C = r/g/b/a
    std::vector<std::pair<uint32_t, float>> constants;  // (targetOffset, value)
  };
  struct MatAnim {
    std::string material;
    std::vector<Param> params;
  };
  std::vector<MatAnim> materials;
};

struct TexPatternAnim {
  std::string name;
  int frame_count = 0;
  bool loop = false;
  std::vector<std::string> texture_names;
  struct MatAnim {
    std::string material;
    struct Pattern {
      std::string sampler;
      int base_index = 0;
      int curve_index = -1;
    };
    std::vector<Pattern> patterns;
    std::vector<Curve> curves;
  };
  std::vector<MatAnim> materials;
};

class File {
 public:
  explicit File(Bytes data);

  std::vector<std::string> model_names() const;
  std::vector<std::string> texture_names() const;
  std::vector<std::string> skeletal_anim_names() const;
  std::vector<std::string> tex_pattern_anim_names() const;

  Model model(const std::string& name) const;
  Texture texture(const std::string& name) const;
  SkeletalAnim skeletal_anim(const std::string& name) const;
  TexPatternAnim tex_pattern_anim(const std::string& name) const;
  // group 4: color/shader param anims; group 5: texture SRT anims (same FSHU
  // layout)
  std::vector<std::string> shader_param_anim_names(int group = 4) const;
  ShaderParamAnim shader_param_anim(const std::string& name,
                                    int group = 4) const;

  // Embedded files (index group 11): raw data kept from the GameCube archives,
  // e.g. LkAnm's sword swing paths "cuta.pos" and sound timings "*.bas".
  std::vector<std::string> embedded_names() const;
  std::vector<uint8_t> embedded(const std::string& name) const;

 private:
  struct DictEntry {
    std::string name;
    size_t data;
  };
  std::vector<DictEntry> dict(size_t off) const;
  size_t group(int i) const;  // dictionary offset of index group i
  size_t find(int group, const std::string& name) const;
  std::string name_at(size_t off) const;  // self-relative name pointer at off

  Skeleton read_skeleton(size_t off) const;
  VertexBuffer read_vertex_buffer(size_t off) const;
  Curve read_curve(size_t off) const;

  Bytes m_bytes;
  View v;
};

}  // namespace hd::bfres

#endif  // ZELDAMIX_HD_BFRES_H_
