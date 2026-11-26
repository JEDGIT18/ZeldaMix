// Reader for Wii U BFRES (FRES version 3.x): models (skeleton, vertices,
// shapes, materials), textures, skeletal animations and texture-pattern
// animations. Only what the converter needs.
#ifndef ZELDAMIX_WWHD_CONVERTER_BFRES_READER_H_
#define ZELDAMIX_WWHD_CONVERTER_BFRES_READER_H_

#include "wwhd_converter/big_endian_bytes.h"
#include "wwhd_converter/gx2_texture.h"

#include <array>
#include <string>
#include <map>
#include <vector>

namespace hd::bfres {

// One bone of an FSKL skeleton, in its bind pose.
struct Bone {
  std::string name;
  int index = 0;
  int parent = -1;  // bone index; -1 for a root
  // The bone's smooth / rigid matrix index (Skeleton::matrix_to_bone maps it
  // back); -1 when it has none.
  int smooth_mtx = -1;
  int rigid_mtx = -1;
  uint32_t flags = 0;  // FSKL bone flags (billboard mode, scale compensate)
  std::array<float, 3> scale{1, 1, 1};
  // Euler XYZ radians (w unused) or quaternion
  std::array<float, 4> rot{0, 0, 0, 1};
  std::array<float, 3> trans{0, 0, 0};
};

// An FSKL skeleton.
struct Skeleton {
  uint32_t flags = 0;
  bool euler_rotation = true;  // from flags: Euler XYZ, else quaternions
  std::vector<Bone> bones;     // sorted by Bone::index
  std::vector<uint16_t> matrix_to_bone;  // smooth matrices first, then rigid
  uint32_t smooth_count = 0, rigid_count = 0;
  // 3x4 row-major, per smooth matrix
  std::vector<std::array<float, 12>> inv_model_matrices;
};

// One vertex attribute of an FVTX, e.g. "_p0" (position) or "_n0" (normal).
struct Attribute {
  std::string name;
  uint32_t buffer = 0;  // index into VertexBuffer::buffers
  uint32_t offset = 0;  // byte offset inside one vertex
  uint32_t format = 0;  // GX2 attribute format (VertexBuffer::Read)
};

// An FVTX: the vertices one or more shapes draw.
struct VertexBuffer {
  uint32_t count = 0;  // vertices
  uint32_t skin_count = 0;
  std::vector<Attribute> attrs;
  struct Buf {
    uint32_t stride = 0;
    // Points into the File's bytes: valid only while that File lives.
    const uint8_t* data = nullptr;
    uint32_t size = 0;
  };
  std::vector<Buf> buffers;

  // Returns the attribute called `name`, or null when there is none.
  const Attribute* find(const std::string& name) const;
  // Reads attribute `a` of vertex `v` into up to 4 floats (missing components
  // keep defaults).
  void Read(const Attribute& a, uint32_t v, float out[4]) const;
};

// One level of detail of a shape: a primitive type and its vertex indices.
struct Mesh {
  uint32_t primitive = 0;  // GX2PrimitiveType (4 = triangles, 6 = strip)
  std::vector<uint32_t> indices;
  uint32_t first_vertex = 0;
};

// An FSHP: one mesh of a model with its material and skinning.
struct Shape {
  std::string name;
  uint32_t material = 0;       // index into Model::materials
  uint32_t bone = 0;           // the bone it is attached to
  uint32_t vertex_buffer = 0;  // index into Model::vertex_buffers
  // Bone influences per vertex: 0 = vertices in `bone`'s space, 1 = rigid
  // (each vertex in its one bone's space), more = smooth (model space).
  uint32_t skin_count = 0;
  std::vector<uint16_t> skin_bone_indices;
  std::vector<Mesh> lods;
};

// An FMAT: what the converter reads of a material.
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

// An FMDL. Its vertex buffers point into the File it came from.
struct Model {
  std::string name;
  Skeleton skeleton;
  std::vector<VertexBuffer> vertex_buffers;
  std::vector<Shape> shapes;
  std::vector<Material> materials;
};

// An FTEX. surface.image points into the File it came from.
struct Texture {
  std::string name;
  Gx2Surface surface;
};

// One animation curve (FSKA, FSHU or FTXP): the keys of one animated value.
struct Curve {
  // How frames and keys are stored in the file (ReadCurve), and the curve's
  // kind (see `frames`).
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
  // Returns the value at `frame`: between two keys the key's coefficients as a
  // cubic or linear polynomial, baked and step curves held from key to key;
  // then offset + scale * value (integer curves: offset_int + value).
  float Eval(float frame) const;
};

// One bone's track in an FSKA. Flag bits 3, 4 and 5 mark base_scale, base_rot
// and base_trans as read from the file.
struct BoneAnim {
  std::string name;
  uint32_t flags = 0;
  std::array<float, 3> base_scale{1, 1, 1};
  std::array<float, 4> base_rot{0, 0, 0, 1};
  std::array<float, 3> base_trans{0, 0, 0};
  std::vector<Curve> curves;
};

// An FSKA skeletal animation.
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
    std::vector<Curve> curves;  // target_offset 0/4/8/C = r/g/b/a
    // (target_offset, value)
    std::vector<std::pair<uint32_t, float>> constants;
  };
  struct MatAnim {
    std::string material;
    std::vector<Param> params;
  };
  std::vector<MatAnim> materials;
};

// An FTXP texture pattern animation: which texture each material sampler
// shows, frame by frame.
struct TexPatternAnim {
  std::string name;
  int frame_count = 0;
  bool loop = false;
  std::vector<std::string> texture_names;
  struct MatAnim {
    std::string material;
    struct Pattern {
      std::string sampler;
      int base_index = 0;    // index into texture_names
      int curve_index = -1;  // index into `curves`; -1 for none
    };
    std::vector<Pattern> patterns;
    std::vector<Curve> curves;
  };
  std::vector<MatAnim> materials;
};

// A BFRES file in memory (the File keeps the bytes). The getters look a name up
// in its index group and throw FormatError when it is missing or its data is
// malformed. Models and textures point into the File's bytes, so the File must
// outlive them. Moving a File is safe; a copy's view would still read the
// original's bytes.
class File {
 public:
  // Takes the file's bytes, Yaz0 already removed. Throws FormatError unless
  // they are a version 3 FRES file.
  explicit File(Bytes data);

  // Names in index groups 0 (models), 1 (textures), 2 (skeletal animations)
  // and 6 (texture pattern animations).
  std::vector<std::string> ModelNames() const;
  std::vector<std::string> TextureNames() const;
  std::vector<std::string> SkeletalAnimNames() const;
  std::vector<std::string> TexPatternAnimNames() const;

  Model model(const std::string& name) const;
  Texture texture(const std::string& name) const;
  SkeletalAnim skeletal_anim(const std::string& name) const;
  TexPatternAnim tex_pattern_anim(const std::string& name) const;
  // group 4: color/shader param anims; group 5: texture SRT anims (same FSHU
  // layout)
  std::vector<std::string> ShaderParamAnimNames(int group = 4) const;
  ShaderParamAnim shader_param_anim(const std::string& name,
                                    int group = 4) const;

  // Embedded files (index group 11): raw data kept from the GameCube archives,
  // e.g. LkAnm's sword swing paths "cuta.pos" and sound timings "*.bas".
  std::vector<std::string> EmbeddedNames() const;
  std::vector<uint8_t> Embedded(const std::string& name) const;

 private:
  struct DictEntry {
    std::string name;
    size_t data;
  };
  // Returns the entries of the dictionary at `off` (none when off is 0).
  std::vector<DictEntry> Dict(size_t off) const;
  size_t Group(int i) const;  // dictionary offset of index group i
  // Returns the data offset of `name` in index group `group`. Throws
  // FormatError when it is not there.
  size_t find(int group, const std::string& name) const;
  std::string NameAt(size_t off) const;  // self-relative name pointer at off

  // These read the FSKL, FVTX or animation curve at `off`.
  Skeleton ReadSkeleton(size_t off) const;
  VertexBuffer ReadVertexBuffer(size_t off) const;
  Curve ReadCurve(size_t off) const;

  // The file, and a view over it (built from bytes_, so declared after it).
  Bytes bytes_;
  View v_;
};

}  // namespace hd::bfres

#endif  // ZELDAMIX_WWHD_CONVERTER_BFRES_READER_H_
