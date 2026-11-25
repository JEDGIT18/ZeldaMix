// The BFRES reader (see bfres.hpp).
//
// FRES v3 layout notes (Wii U): index groups at 0x20 (12 self-relative
// offsets), counts at 0x50. Groups: 0 models, 1 textures, 2 skeletal anims, 3
// shader param anims, 4 color anims, 5 tex SRT anims, 6 tex pattern anims, 7
// bone visibility, 8 material visibility, 9 shape anims, 10 scene anims, 11
// external files.

#include "hd/bfres.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace hd::bfres {
namespace {

// Converts an IEEE 754 half-precision value to float.
float half_to_float(uint16_t h) {
  const uint32_t s = (h >> 15) & 1, e = (h >> 10) & 31, m = h & 1023;
  float v;
  if (e == 0) {
    v = std::ldexp(static_cast<float>(m), -24);
  } else if (e == 31) {
    v = m ? NAN : INFINITY;
  } else {
    v = std::ldexp(static_cast<float>(m | 1024), static_cast<int>(e) - 25);
  }
  return s ? -v : v;
}

}  // namespace

File::File(Bytes data) : bytes_(std::move(data)), v_(bytes_) {
  if (!v_.magic(0, "FRES")) {
    throw FormatError("not a BFRES file");
  }
  if (v_.u8(4) != 3) {
    throw FormatError("unsupported BFRES major version " +
                      std::to_string(v_.u8(4)));
  }
}

std::string File::name_at(size_t off) const {
  size_t p = v_.rel(off);
  return p ? v_.cstr(p) : std::string();
}

std::vector<File::DictEntry> File::dict(size_t off) const {
  std::vector<DictEntry> out;
  if (!off) {
    return out;
  }
  const uint32_t count = v_.u32(off + 4);
  for (uint32_t i = 1; i <= count; ++i) {
    const size_t e = off + 8 + i * 16;
    out.push_back({name_at(e + 8), v_.rel(e + 12)});
  }
  return out;
}

size_t File::group(int i) const { return v_.rel(0x20 + i * 4); }

size_t File::find(int g, const std::string& name) const {
  for (const auto& e : dict(group(g))) {
    if (e.name == name) {
      return e.data;
    }
  }
  throw FormatError("'" + name + "' not found in BFRES group " +
                    std::to_string(g));
}

static std::vector<std::string> names_of(const std::vector<std::string>& in) {
  return in;
}

std::vector<std::string> File::model_names() const {
  std::vector<std::string> n;
  for (const auto& e : dict(group(0))) {
    n.push_back(e.name);
  }
  return names_of(n);
}
std::vector<std::string> File::texture_names() const {
  std::vector<std::string> n;
  for (const auto& e : dict(group(1))) {
    n.push_back(e.name);
  }
  return n;
}
std::vector<std::string> File::skeletal_anim_names() const {
  std::vector<std::string> n;
  for (const auto& e : dict(group(2))) {
    n.push_back(e.name);
  }
  return n;
}
std::vector<std::string> File::tex_pattern_anim_names() const {
  std::vector<std::string> n;
  for (const auto& e : dict(group(6))) {
    n.push_back(e.name);
  }
  return n;
}

std::vector<std::string> File::shader_param_anim_names(int g) const {
  std::vector<std::string> n;
  for (const auto& e : dict(group(g))) {
    n.push_back(e.name);
  }
  return n;
}

ShaderParamAnim File::shader_param_anim(const std::string& name, int g) const {
  const size_t o = find(g, name);
  if (!v_.magic(o, "FSHU")) {
    throw FormatError("bad FSHU");
  }
  ShaderParamAnim a;
  a.name = name;
  a.loop = (v_.u32(o + 0x0C) & 4) != 0;
  a.frame_count = v_.s32(o + 0x10);
  const uint32_t num_mat = v_.u16(o + 0x14);
  const size_t mats = v_.rel(o + 0x2C);
  for (uint32_t m = 0; m < num_mat; ++m) {
    const size_t ma = mats + m * 0x20;
    ShaderParamAnim::MatAnim mat;
    mat.material = name_at(ma + 0x10);
    const uint32_t num_param = v_.u16(ma);
    const size_t params = v_.rel(ma + 0x14);
    const size_t curves = v_.rel(ma + 0x18);
    const size_t consts = v_.rel(ma + 0x1C);
    for (uint32_t k = 0; k < num_param; ++k) {
      const size_t pi = params + k * 0x10;
      ShaderParamAnim::Param prm;
      prm.name = name_at(pi + 0x0C);
      const uint32_t begin_curve = v_.u16(pi), num_float = v_.u16(pi + 2),
                     num_int = v_.u16(pi + 4);
      const uint32_t begin_const = v_.u16(pi + 6), num_const = v_.u16(pi + 8);
      for (uint32_t c = 0; c < num_float + num_int; ++c) {
        prm.curves.push_back(read_curve(curves + (begin_curve + c) * 0x24));
      }
      for (uint32_t c = 0; c < num_const; ++c) {
        const size_t ce = consts + (begin_const + c) * 8;
        prm.constants.push_back({v_.u32(ce), v_.f32(ce + 4)});
      }
      mat.params.push_back(std::move(prm));
    }
    a.materials.push_back(std::move(mat));
  }
  return a;
}

std::vector<std::string> File::embedded_names() const {
  std::vector<std::string> n;
  for (const auto& e : dict(group(11))) {
    n.push_back(e.name);
  }
  return n;
}

std::vector<uint8_t> File::embedded(const std::string& name) const {
  const size_t o = find(11, name);
  const size_t data = v_.rel(o);
  const uint32_t size = v_.u32(o + 4);
  if (data + size > bytes_.size()) {
    throw FormatError("embedded file '" + name + "' out of range");
  }
  return std::vector<uint8_t>(bytes_.begin() + data,
                              bytes_.begin() + data + size);
}

Skeleton File::read_skeleton(size_t o) const {
  if (!v_.magic(o, "FSKL")) {
    throw FormatError("bad FSKL");
  }
  Skeleton s;
  s.flags = v_.u32(o + 4);
  // Rotation mode lives in bits 12-14: 0 = quaternion, 1 = Euler XYZ.
  s.euler_rotation = ((s.flags >> 12) & 7) == 1;
  const uint32_t num_bones = v_.u16(o + 8);
  s.smooth_count = v_.u16(o + 0x0A);
  s.rigid_count = v_.u16(o + 0x0C);
  for (const auto& e : dict(v_.rel(o + 0x10))) {
    const size_t b = e.data;
    Bone bone;
    bone.name = e.name;
    bone.index = v_.u16(b + 4);
    bone.parent = v_.s16(b + 6);
    bone.smooth_mtx = v_.s16(b + 8);
    bone.rigid_mtx = v_.s16(b + 0x0A);
    bone.flags = v_.u32(b + 0x10);
    for (int i = 0; i < 3; ++i) {
      bone.scale[i] = v_.f32(b + 0x14 + 4 * i);
    }
    for (int i = 0; i < 4; ++i) {
      bone.rot[i] = v_.f32(b + 0x20 + 4 * i);
    }
    for (int i = 0; i < 3; ++i) {
      bone.trans[i] = v_.f32(b + 0x30 + 4 * i);
    }
    s.bones.push_back(bone);
  }
  if (s.bones.size() != num_bones) {
    throw FormatError("FSKL bone count mismatch");
  }
  std::sort(s.bones.begin(), s.bones.end(),
            [](const Bone& a, const Bone& b) { return a.index < b.index; });
  const size_t m2b = v_.rel(o + 0x18);
  for (uint32_t i = 0; m2b && i < s.smooth_count + s.rigid_count; ++i) {
    s.matrix_to_bone.push_back(v_.u16(m2b + 2 * i));
  }
  const size_t inv = v_.rel(o + 0x1C);
  for (uint32_t i = 0; inv && i < s.smooth_count; ++i) {
    std::array<float, 12> m;
    for (int k = 0; k < 12; ++k) {
      m[k] = v_.f32(inv + (i * 12 + k) * 4);
    }
    s.inv_model_matrices.push_back(m);
  }
  return s;
}

VertexBuffer File::read_vertex_buffer(size_t o) const {
  if (!v_.magic(o, "FVTX")) {
    throw FormatError("bad FVTX");
  }
  VertexBuffer vb;
  const uint32_t num_buf = v_.u8(o + 5);
  vb.count = v_.u32(o + 8);
  vb.skin_count = v_.u8(o + 0x0C);
  for (const auto& e : dict(v_.rel(o + 0x14))) {
    Attribute a;
    a.name = e.name;
    a.buffer = v_.u8(e.data + 4);
    a.offset = v_.u16(e.data + 6);
    a.format = v_.u32(e.data + 8);
    vb.attrs.push_back(a);
  }
  const size_t bufs = v_.rel(o + 0x18);
  for (uint32_t i = 0; i < num_buf; ++i) {
    const size_t b = bufs + i * 0x18;
    VertexBuffer::Buf buf;
    buf.size = v_.u32(b + 4);
    buf.stride = v_.u16(b + 0x0C);
    const size_t d = v_.rel(b + 0x14);
    buf.data = v_.at(d, buf.size);
    vb.buffers.push_back(buf);
  }
  return vb;
}

const Attribute* VertexBuffer::find(const std::string& name) const {
  for (const auto& a : attrs) {
    if (a.name == name) {
      return &a;
    }
  }
  return nullptr;
}

void VertexBuffer::read(const Attribute& a, uint32_t vi, float out[4]) const {
  const Buf& b = buffers.at(a.buffer);
  const size_t off = static_cast<size_t>(vi) * b.stride + a.offset;
  if (off + 4 > b.size) {
    throw FormatError("vertex attribute read past buffer");
  }
  const uint8_t* p = b.data + off;
  auto f = [&](int i) { return bef32(p + 4 * i); };
  switch (a.format) {
    case 0x806: out[0] = f(0); break;
    case 0x80D:
      out[0] = f(0);
      out[1] = f(1);
      break;
    case 0x811:
      out[0] = f(0);
      out[1] = f(1);
      out[2] = f(2);
      break;
    case 0x813:
      for (int i = 0; i < 4; ++i) {
        out[i] = f(i);
      }
      break;
    case 0x808:
      out[0] = half_to_float(be16(p));
      out[1] = half_to_float(be16(p + 2));
      break;
    case 0x80F:
      for (int i = 0; i < 4; ++i) {
        out[i] = half_to_float(be16(p + 2 * i));
      }
      break;
    case 0x000: out[0] = p[0] / 255.0f; break;
    case 0x004:
      out[0] = p[0] / 255.0f;
      out[1] = p[1] / 255.0f;
      break;
    case 0x00A:
      for (int i = 0; i < 4; ++i) {
        out[i] = p[i] / 255.0f;
      }
      break;
    case 0x007:
      out[0] = be16(p) / 65535.0f;
      out[1] = be16(p + 2) / 65535.0f;
      break;
    case 0x200:
      out[0] = std::max(-1.0f, static_cast<int8_t>(p[0]) / 127.0f);
      break;
    case 0x204:
      for (int i = 0; i < 2; ++i) {
        out[i] = std::max(-1.0f, static_cast<int8_t>(p[i]) / 127.0f);
      }
      break;
    case 0x20A:
      for (int i = 0; i < 4; ++i) {
        out[i] = std::max(-1.0f, static_cast<int8_t>(p[i]) / 127.0f);
      }
      break;
    case 0x207:
      for (int i = 0; i < 2; ++i) {
        out[i] = std::max(-1.0f, bes16(p + 2 * i) / 32767.0f);
      }
      break;
    case 0x20B: {
      const uint32_t w = be32(p);
      auto s10 = [](uint32_t x) {
        int v = static_cast<int>(x & 0x3FF);
        if (v & 0x200) {
          v -= 0x400;
        }
        return std::max(-1.0f, v / 511.0f);
      };
      out[0] = s10(w);
      out[1] = s10(w >> 10);
      out[2] = s10(w >> 20);
      break;
    }
    case 0x100: out[0] = p[0]; break;
    case 0x104:
      out[0] = p[0];
      out[1] = p[1];
      break;
    case 0x10A:
      for (int i = 0; i < 4; ++i) {
        out[i] = p[i];
      }
      break;
    case 0x102: out[0] = be16(p); break;
    case 0x107:
      out[0] = be16(p);
      out[1] = be16(p + 2);
      break;
    case 0x105: out[0] = static_cast<float>(be32(p)); break;
    case 0x10C:
      for (int i = 0; i < 2; ++i) {
        out[i] = static_cast<float>(be32(p + 4 * i));
      }
      break;
    case 0x110:
      for (int i = 0; i < 3; ++i) {
        out[i] = static_cast<float>(be32(p + 4 * i));
      }
      break;
    case 0x112:
      for (int i = 0; i < 4; ++i) {
        out[i] = static_cast<float>(be32(p + 4 * i));
      }
      break;
    default:
      throw FormatError("unsupported vertex attribute format 0x" +
                        View::hex(a.format) + " (" + a.name + ")");
  }
}

Model File::model(const std::string& name) const {
  const size_t o = find(0, name);
  if (!v_.magic(o, "FMDL")) {
    throw FormatError("bad FMDL");
  }
  Model m;
  m.name = name;
  m.skeleton = read_skeleton(v_.rel(o + 0x0C));
  const size_t vbs = v_.rel(o + 0x10);
  const uint32_t num_vb = v_.u16(o + 0x20);
  for (uint32_t i = 0; i < num_vb; ++i) {
    m.vertex_buffers.push_back(read_vertex_buffer(vbs + i * 0x20));
  }

  for (const auto& e : dict(v_.rel(o + 0x14))) {
    const size_t s = e.data;
    if (!v_.magic(s, "FSHP")) {
      throw FormatError("bad FSHP");
    }
    Shape sh;
    sh.name = e.name;
    sh.material = v_.u16(s + 0x0E);
    sh.bone = v_.u16(s + 0x10);
    sh.vertex_buffer = v_.u16(s + 0x12);
    const uint32_t num_skin_bone = v_.u16(s + 0x14);
    sh.skin_count = v_.u8(s + 0x16);
    const uint32_t num_mesh = v_.u8(s + 0x17);
    const size_t meshes = v_.rel(s + 0x24);
    for (uint32_t li = 0; li < num_mesh; ++li) {
      const size_t me = meshes + li * 0x1C;
      Mesh mesh;
      mesh.primitive = v_.u32(me);
      const uint32_t idx_fmt = v_.u32(me + 4);
      const uint32_t count = v_.u32(me + 8);
      const size_t ib = v_.rel(me + 0x14);
      const size_t data = v_.rel(ib + 0x14);
      mesh.first_vertex = v_.u32(me + 0x18);
      for (uint32_t k = 0; k < count; ++k) {
        switch (idx_fmt) {
          // U16 big-endian
          case 4: mesh.indices.push_back(v_.u16(data + 2 * k)); break;
          // U32 big-endian
          case 9: mesh.indices.push_back(v_.u32(data + 4 * k)); break;
          case 0: {
            const uint8_t* q = v_.at(data + 2 * k, 2);
            mesh.indices.push_back(q[0] | q[1] << 8);
            break;
          }
          case 1: {
            const uint8_t* q = v_.at(data + 4 * k, 4);
            mesh.indices.push_back(q[0] | q[1] << 8 | q[2] << 16 |
                                   static_cast<uint32_t>(q[3]) << 24);
            break;
          }
          default:
            throw FormatError("unsupported index format " +
                              std::to_string(idx_fmt));
        }
      }
      sh.lods.push_back(std::move(mesh));
    }
    const size_t sbi = v_.rel(s + 0x28);
    for (uint32_t k = 0; sbi && k < num_skin_bone; ++k) {
      sh.skin_bone_indices.push_back(v_.u16(sbi + 2 * k));
    }
    m.shapes.push_back(std::move(sh));
  }

  for (const auto& e : dict(v_.rel(o + 0x18))) {
    const size_t mo = e.data;
    if (!v_.magic(mo, "FMAT")) {
      throw FormatError("bad FMAT");
    }
    Material mat;
    mat.name = e.name;
    const uint32_t num_sampler = v_.u8(mo + 0x10);
    const uint32_t num_tex = v_.u8(mo + 0x11);
    const size_t tex_refs = v_.rel(mo + 0x28);
    for (uint32_t k = 0; k < num_tex; ++k) {
      mat.textures.push_back(name_at(tex_refs + k * 8));
    }
    const size_t samplers = v_.rel(mo + 0x2C);
    for (uint32_t k = 0; k < num_sampler; ++k) {
      const size_t sp = samplers + k * 0x18;
      mat.sampler_regs.push_back({v_.u32(sp), v_.u32(sp + 4), v_.u32(sp + 8)});
      mat.samplers.push_back(name_at(sp + 0x10));
    }
    if (const size_t rs = v_.rel(mo + 0x20)) {
      mat.render_flags = v_.u32(rs) & 3;
    }
    if (const size_t prm = v_.rel(mo + 0x34), srcp = v_.rel(mo + 0x3C);
        prm && srcp) {
      const uint32_t num_param = v_.u16(mo + 0x12);
      for (uint32_t k = 0; k < num_param; ++k) {
        const size_t pe = prm + k * 0x14;
        const uint32_t type = v_.u8(pe), size = v_.u8(pe + 1),
                       off = v_.u16(pe + 2);
        if (type < 0x0C || size % 4) {
          continue;  // float params only
        }
        std::vector<float> vals;
        for (uint32_t i = 0; i < size / 4; ++i) {
          vals.push_back(v_.f32(srcp + off + 4 * i));
        }
        mat.params[name_at(pe + 0x10)] = std::move(vals);
      }
    }
    m.materials.push_back(std::move(mat));
  }
  return m;
}

Texture File::texture(const std::string& name) const {
  const size_t o = find(1, name);
  if (!v_.magic(o, "FTEX")) {
    throw FormatError("bad FTEX");
  }
  Texture t;
  t.name = name;
  Gx2Surface& s = t.surface;
  s.width = v_.u32(o + 0x08);
  s.height = v_.u32(o + 0x0C);
  s.format = v_.u32(o + 0x18);
  s.image_size = v_.u32(o + 0x24);
  s.tile_mode = v_.u32(o + 0x34);
  s.swizzle = v_.u32(o + 0x38);
  s.alignment = v_.u32(o + 0x3C);
  s.pitch = v_.u32(o + 0x40);
  s.image = v_.at(v_.rel(o + 0xB0), s.image_size);
  return t;
}

Curve File::read_curve(size_t o) const {
  Curve c;
  const uint16_t flags = v_.u16(o);
  const uint32_t num_key = v_.u16(o + 2);
  c.frame_type = flags & 3;
  c.key_type = (flags >> 2) & 3;
  c.curve_type = (flags >> 4) & 7;
  c.target_offset = v_.u32(o + 4);
  c.start_frame = v_.f32(o + 8);
  c.end_frame = v_.f32(o + 0x0C);
  c.scale = v_.f32(o + 0x10);
  c.offset = v_.f32(o + 0x14);
  c.offset_int = v_.s32(o + 0x14);
  const size_t frames = v_.rel(o + 0x1C);
  const size_t keys = v_.rel(o + 0x20);
  for (uint32_t i = 0; i < num_key; ++i) {
    switch (c.frame_type) {
      case 0: c.frames.push_back(v_.f32(frames + 4 * i)); break;
      case 1: c.frames.push_back(v_.s16(frames + 2 * i) / 32.0f); break;
      case 2: c.frames.push_back(static_cast<float>(v_.u8(frames + i))); break;
      default: throw FormatError("bad curve frame type");
    }
  }
  int per = 1;
  switch (c.curve_type) {
    case 0: per = 4; break;   // cubic
    case 1: per = 2; break;   // linear
    default: per = 1; break;  // baked / step
  }
  for (uint32_t i = 0; i < num_key; ++i) {
    std::array<float, 4> k{0, 0, 0, 0};
    for (int j = 0; j < per; ++j) {
      const uint32_t idx = i * per + j;
      switch (c.key_type) {
        case 0:
          k[j] = c.curve_type >= 4 ? static_cast<float>(v_.s32(keys + 4 * idx))
                                   : v_.f32(keys + 4 * idx);
          break;
        case 1: k[j] = static_cast<float>(v_.s16(keys + 2 * idx)); break;
        case 2:
          k[j] = static_cast<float>(static_cast<int8_t>(v_.u8(keys + idx)));
          break;
        default: throw FormatError("bad curve key type");
      }
    }
    c.keys.push_back(k);
  }
  return c;
}

float Curve::eval(float frame) const {
  if (curve_type >= 4) {
    // integer / bool curves (texture pattern indices): stepped, int offset, no
    // scale
    if (frames.empty()) {
      return static_cast<float>(offset_int);
    }
    size_t i = 0;
    while (i + 1 < frames.size() && frames[i + 1] <= frame) {
      ++i;
    }
    return static_cast<float>(offset_int) + keys[i][0];
  }
  if (frames.empty()) {
    return offset;
  }
  if (frame <= frames.front()) {
    return offset + scale * keys.front()[0];
  }
  size_t i = 0;
  while (i + 1 < frames.size() && frames[i + 1] <= frame) {
    ++i;
  }
  const auto& k = keys[i];
  if (i + 1 >= frames.size() || curve_type >= 2) {
    if (curve_type == 0 && i + 1 >= frames.size()) {
      return offset + scale * (k[0] + k[1] + k[2] + k[3]);
    }
    if (curve_type == 1 && i + 1 >= frames.size()) {
      return offset + scale * (k[0] + k[1]);
    }
    return offset + scale * k[0];
  }
  const float span = frames[i + 1] - frames[i];
  const float t = span > 0 ? (frame - frames[i]) / span : 0.0f;
  float val;
  if (curve_type == 0) {
    val = k[0] + t * (k[1] + t * (k[2] + t * k[3]));
  } else {
    val = k[0] + t * k[1];
  }
  return offset + scale * val;
}

SkeletalAnim File::skeletal_anim(const std::string& name) const {
  const size_t o = find(2, name);
  if (!v_.magic(o, "FSKA")) {
    throw FormatError("bad FSKA");
  }
  SkeletalAnim a;
  a.name = name;
  a.flags = v_.u32(o + 0x0C);
  a.loop = (a.flags & 4) != 0;
  a.euler_rotation = (a.flags & 0x1000) != 0;
  a.frame_count = v_.s32(o + 0x10);
  const uint32_t num_bone = v_.u16(o + 0x14);
  const size_t bones = v_.rel(o + 0x20);
  for (uint32_t i = 0; i < num_bone; ++i) {
    const size_t b = bones + i * 0x18;
    BoneAnim ba;
    ba.flags = v_.u32(b);
    ba.name = name_at(b + 4);
    const uint32_t num_curve = v_.u8(b + 0x0A);
    const size_t curves = v_.rel(b + 0x10);
    for (uint32_t k = 0; k < num_curve; ++k) {
      ba.curves.push_back(read_curve(curves + k * 0x24));
    }
    size_t base = v_.rel(b + 0x14);
    if (base) {
      if (ba.flags & (1 << 3)) {
        for (int k = 0; k < 3; ++k) {
          ba.base_scale[k] = v_.f32(base + 4 * k);
        }
        base += 12;
      }
      if (ba.flags & (1 << 4)) {
        for (int k = 0; k < 4; ++k) {
          ba.base_rot[k] = v_.f32(base + 4 * k);
        }
        base += 16;
      }
      if (ba.flags & (1 << 5)) {
        for (int k = 0; k < 3; ++k) {
          ba.base_trans[k] = v_.f32(base + 4 * k);
        }
      }
    }
    a.bones.push_back(std::move(ba));
  }
  return a;
}

// FTXP (v3.4): 0x0C flags (u16, 4 = loop), 0x10 frame count, 0x14 texture
// count, 0x16 material count, 0x2C material anims (0x1C each), 0x30 texture
// refs (name, FTEX pointer; 8 bytes each). Material anim: pattern count, curve
// count, first curve, first pattern, name, patterns (8 bytes: curve index s8,
// sub-bind index, name), curves, base values (u16 texture index per pattern).
TexPatternAnim File::tex_pattern_anim(const std::string& name) const {
  const size_t o = find(6, name);
  if (!v_.magic(o, "FTXP")) {
    throw FormatError("bad FTXP");
  }
  TexPatternAnim a;
  a.name = name;
  a.loop = (v_.u16(o + 0x0C) & 4) != 0;
  a.frame_count = v_.s32(o + 0x10);
  const uint32_t num_tex = v_.u16(o + 0x14), num_mat = v_.u16(o + 0x16);
  const size_t tex_refs = v_.rel(o + 0x30);
  for (uint32_t i = 0; tex_refs && i < num_tex; ++i) {
    a.texture_names.push_back(name_at(tex_refs + i * 8));
  }
  const size_t mats = v_.rel(o + 0x2C);
  for (uint32_t m = 0; mats && m < num_mat; ++m) {
    const size_t ma = mats + m * 0x1C;
    TexPatternAnim::MatAnim mat;
    const uint32_t num_pat = v_.u16(ma), num_curve = v_.u16(ma + 2);
    mat.material = name_at(ma + 0x0C);
    const size_t pats = v_.rel(ma + 0x10), curves = v_.rel(ma + 0x14),
                 base = v_.rel(ma + 0x18);
    for (uint32_t k = 0; pats && k < num_pat; ++k) {
      TexPatternAnim::MatAnim::Pattern p;
      p.curve_index = static_cast<int8_t>(v_.u8(pats + k * 8));
      p.sampler = name_at(pats + k * 8 + 4);
      p.base_index = base ? v_.u16(base + 2 * k) : 0;
      mat.patterns.push_back(p);
    }
    for (uint32_t k = 0; curves && k < num_curve; ++k) {
      mat.curves.push_back(read_curve(curves + k * 0x24));
    }
    a.materials.push_back(std::move(mat));
  }
  return a;
}

}  // namespace hd::bfres
