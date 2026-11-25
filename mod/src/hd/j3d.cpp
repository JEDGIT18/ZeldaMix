// J3D writer. Section layouts follow the J3D binary formats as read by
// JSystem's J3DModelLoader (J3D2bmd3) and J3DAnmLoader (J3D1bck1) in the TP and
// TWW decompilations.

#include <cstdlib>
#include "hd/j3d.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace hd::j3d {
namespace {

constexpr float kPi = 3.14159265358979f;

// Returns J3D's hash of a name-table string.
uint16_t name_hash(const std::string& s) {
  uint16_t h = 0;
  for (unsigned char c : s) {
    h = static_cast<uint16_t>(h * 3 + c);
  }
  return h;
}

// Writes a J3D name table: count, (hash, offset) per name, then the strings.
void write_names(Writer& w, const std::vector<std::string>& names) {
  const size_t start = w.pos();
  w.u16(static_cast<uint16_t>(names.size()));
  w.u16(0xFFFF);
  const size_t entries = w.pos();
  for (const auto& n : names) {
    w.u16(name_hash(n));
    w.u16(0);
  }
  for (size_t i = 0; i < names.size(); ++i) {
    w.put16(entries + i * 4 + 2, static_cast<uint16_t>(w.pos() - start));
    w.str(names[i].c_str());
    w.u8(0);
  }
}

// Returns `rad` in J3D's s16 angle units (0x8000 = pi), wrapped into range.
int16_t angle_s16(float rad) {
  float v = rad * 32768.0f / kPi;
  while (v > 32767.0f) {
    v -= 65536.0f;
  }
  while (v < -32768.0f) {
    v += 65536.0f;
  }
  return static_cast<int16_t>(std::lround(v));
}

// A J3D section being written: the constructor writes its magic and a size
// slot; end() pads it and fills the size in. rel() is an offset from the
// section start, as the section's own offsets are stored.
struct Section {
  Writer& w;
  size_t start;
  Section(Writer& writer, const char* magic) : w(writer), start(writer.pos()) {
    w.str(magic);
    w.u32(0);
  }
  size_t rel() const { return w.pos() - start; }
  void end(size_t align = 32) {
    w.align_j3d(align);
    w.put32(start + 4, static_cast<uint32_t>(w.pos() - start));
  }
};

}  // namespace

// ---------------- textures ----------------

Bytes encode_rgba8(const Bytes& rgba, uint32_t w, uint32_t h) {
  Bytes out;
  for (uint32_t ty = 0; ty < h; ty += 4) {
    for (uint32_t tx = 0; tx < w; tx += 4) {
      uint8_t ar[32], gb[32];
      for (int i = 0; i < 16; ++i) {
        const uint32_t x = tx + (i & 3), y = ty + (i >> 2);
        uint8_t px[4] = {0, 0, 0, 0};
        if (x < w && y < h) {
          std::memcpy(px, &rgba[(static_cast<size_t>(y) * w + x) * 4], 4);
        }
        ar[i * 2] = px[3];
        ar[i * 2 + 1] = px[0];
        gb[i * 2] = px[1];
        gb[i * 2 + 1] = px[2];
      }
      out.insert(out.end(), ar, ar + 32);
      out.insert(out.end(), gb, gb + 32);
    }
  }
  return out;
}

Bytes encode_i8(const Bytes& rgba, uint32_t w, uint32_t h, int channel) {
  Bytes out;
  for (uint32_t ty = 0; ty < h; ty += 4) {
    for (uint32_t tx = 0; tx < w; tx += 8) {
      for (int i = 0; i < 32; ++i) {
        const uint32_t x = tx + (i & 7), y = ty + (i >> 3);
        out.push_back(x < w && y < h
                          ? rgba[(static_cast<size_t>(y) * w + x) * 4 + channel]
                          : 0);
      }
    }
  }
  return out;
}

// IA4: 8x4 blocks, one byte per texel, alpha in the high nibble (rounded to 4
// bits).
Bytes encode_ia4(const Bytes& rgba, uint32_t w, uint32_t h,
                 int intensity_channel, int alpha_channel) {
  Bytes out;
  auto q4 = [](uint8_t v) {
    return static_cast<uint8_t>((v * 15 + 127) / 255);
  };
  for (uint32_t ty = 0; ty < h; ty += 4) {
    for (uint32_t tx = 0; tx < w; tx += 8) {
      for (int i = 0; i < 32; ++i) {
        const uint32_t x = tx + (i & 7), y = ty + (i >> 3);
        const uint8_t* p = (x < w && y < h)
                               ? &rgba[(static_cast<size_t>(y) * w + x) * 4]
                               : nullptr;
        out.push_back(p ? static_cast<uint8_t>(q4(p[alpha_channel]) << 4 |
                                               q4(p[intensity_channel]))
                        : 0);
      }
    }
  }
  return out;
}

Bytes encode_ia8(const Bytes& rgba, uint32_t w, uint32_t h,
                 int intensity_channel, int alpha_channel) {
  Bytes out;
  for (uint32_t ty = 0; ty < h; ty += 4) {
    for (uint32_t tx = 0; tx < w; tx += 4) {
      for (int i = 0; i < 16; ++i) {
        const uint32_t x = tx + (i & 3), y = ty + (i >> 2);
        const uint8_t* p = (x < w && y < h)
                               ? &rgba[(static_cast<size_t>(y) * w + x) * 4]
                               : nullptr;
        out.push_back(p ? p[alpha_channel] : 0);
        out.push_back(p ? p[intensity_channel] : 0);
      }
    }
  }
  return out;
}

Bytes bc1_to_cmpr(const Bytes& bc1, uint32_t w, uint32_t h) {
  const uint32_t bw = (w + 3) / 4, bh = (h + 3) / 4;
  Bytes out;
  auto block = [&](uint32_t bx, uint32_t by) {
    uint8_t b[8] = {0, 0, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF};
    if (bx < bw && by < bh) {
      std::memcpy(b, &bc1[(static_cast<size_t>(by) * bw + bx) * 8], 8);
    }
    // colors: little-endian -> big-endian
    out.push_back(b[1]);
    out.push_back(b[0]);
    out.push_back(b[3]);
    out.push_back(b[2]);
    // indices: BC1 has pixel x at bits 2x of each row byte, GX at bits 6-2x
    for (int r = 0; r < 4; ++r) {
      const uint8_t v = b[4 + r];
      out.push_back(static_cast<uint8_t>((v & 3) << 6 | ((v >> 2) & 3) << 4 |
                                         ((v >> 4) & 3) << 2 | ((v >> 6) & 3)));
    }
  };
  for (uint32_t ty = 0; ty < bh; ty += 2) {
    for (uint32_t tx = 0; tx < bw; tx += 2) {
      block(tx, ty);
      block(tx + 1, ty);
      block(tx, ty + 1);
      block(tx + 1, ty + 1);
    }
  }
  return out;
}

// ---------------- geometry building ----------------

void add_skinned_shapes(Model& model, const std::vector<SkinnedShape>& shapes,
                        const std::vector<int>& material_of,
                        const std::vector<Mtx34>& bind_world) {
  std::map<uint16_t, uint16_t> joint_draw;
  std::map<std::vector<std::pair<uint16_t, float>>, uint16_t> env_draw;
  auto draw_for_joint = [&](uint16_t j) {
    auto it = joint_draw.find(j);
    if (it != joint_draw.end()) {
      return it->second;
    }
    const uint16_t d = static_cast<uint16_t>(model.draws.size());
    model.draws.push_back({false, j});
    joint_draw[j] = d;
    return d;
  };
  auto draw_for_env = [&](std::vector<std::pair<uint16_t, float>> env) {
    std::sort(env.begin(), env.end());
    for (auto& e : env) {
      e.second = std::round(e.second * 10000.0f) / 10000.0f;
    }
    auto it = env_draw.find(env);
    if (it != env_draw.end()) {
      return it->second;
    }
    const uint16_t e = static_cast<uint16_t>(model.envelopes.size());
    model.envelopes.push_back(env);
    const uint16_t d = static_cast<uint16_t>(model.draws.size());
    model.draws.push_back({true, e});
    env_draw[env] = d;
    return d;
  };

  // The eyes (kEyeMask) are lit as his face skin (describe): HD's eye normals
  // don't follow the face (Wind Waker draws the eyes unlit; they lit the eyes
  // twice as much as the skin around them), so each eye vertex takes the normal
  // of the nearest face-skin vertex under it
  std::vector<std::array<float, 3>> face_pos, face_nrm;
  for (const auto& s : shapes) {
    const Material& m = model.materials.at(material_of.at(s.material));
    if (m.name == "face") {  // (his face skin: a kToon material)
      face_pos.insert(face_pos.end(), s.positions.begin(), s.positions.end());
      face_nrm.insert(face_nrm.end(), s.normals.begin(), s.normals.end());
    }
  }
  auto face_normal_at = [&](const std::array<float, 3>& p,
                            const std::array<float, 3>& own) {
    float best = 1.0e30f;
    std::array<float, 3> n = own;
    for (size_t i = 0; i < face_pos.size(); ++i) {
      const float dx = face_pos[i][0] - p[0], dy = face_pos[i][1] - p[1],
                  dz = face_pos[i][2] - p[2];
      const float d = dx * dx + dy * dy + dz * dz;
      if (d < best) {
        best = d, n = face_nrm[i];
      }
    }
    return n;
  };
  for (const auto& s : shapes) {
    Shape out;
    out.name = s.name;
    out.material = material_of.at(s.material);
    const bool eye = model.materials.at(out.material).kind == MatKind::kEyeMask;
    out.joint = static_cast<int>(s.bone);
    for (size_t i = 0; i < s.positions.size(); ++i) {
      std::vector<std::pair<uint16_t, float>> env;
      for (int k = 0; k < 4; ++k) {
        if (s.joints[i][k] >= 0 && s.weights[i][k] > 0.0001f) {
          env.push_back(
              {static_cast<uint16_t>(s.joints[i][k]), s.weights[i][k]});
        }
      }
      Vertex v;
      const std::array<float, 3> nrm =
          eye ? face_normal_at(s.positions[i], s.normals[i]) : s.normals[i];
      v.nrm = nrm;
      v.uv = s.uvs[i];
      for (int c = 0; c < 4; ++c) {
        v.clr[c] = static_cast<uint8_t>(
            std::clamp(s.colors[i][c], 0.0f, 1.0f) * 255.0f + 0.5f);
      }
      if (env.size() == 1) {
        // Rigid: J3D loads the joint's matrix, so the vertex goes back into
        // joint space.
        const uint16_t j = env[0].first;
        const Mtx34 inv = mtx_inverse(bind_world.at(j));
        v.pos = mtx_apply(inv, s.positions[i]);
        v.nrm = mtx_apply_dir(inv, nrm);
        v.draw = draw_for_joint(j);
      } else {
        // Weighted: envelope matrices are sum(w * jointWorld * inv_bind),
        // vertices stay in model space.
        float sum = 0;
        for (auto& e : env) {
          sum += e.second;
        }
        for (auto& e : env) {
          e.second /= sum;
        }
        v.pos = s.positions[i];
        v.draw = draw_for_env(env);
      }
      out.verts.push_back(v);
    }
    out.tris = s.triangles;
    model.shapes.push_back(std::move(out));
  }

  // J3D requires DRW1 as [rigid joints...][envelope 0..n-1 in EVP1 order]: the
  // loader maps envelope i to draw index (rigid count + i). Reorder and remap
  // the vertices.
  std::vector<uint16_t> remap(model.draws.size());
  std::vector<Model::Draw> ordered;
  for (size_t d = 0; d < model.draws.size(); ++d) {
    if (!model.draws[d].weighted) {
      remap[d] = static_cast<uint16_t>(ordered.size());
      ordered.push_back(model.draws[d]);
    }
  }
  const size_t rigid_count = ordered.size();
  for (uint16_t e = 0; e < model.envelopes.size(); ++e) {
    ordered.push_back({true, e});
  }
  for (size_t d = 0; d < model.draws.size(); ++d) {
    if (model.draws[d].weighted) {
      remap[d] = static_cast<uint16_t>(rigid_count + model.draws[d].index);
    }
  }
  model.draws = std::move(ordered);
  for (auto& sh : model.shapes) {
    for (auto& v : sh.verts) {
      v.draw = remap[v.draw];
    }
  }
}

// ---------------- BMD ----------------

namespace {

// Writes INF1: the counts and the scene graph of joints, materials and shapes.
void write_inf1(Writer& w, const Model& m, uint32_t packet_count,
                uint32_t vertex_count) {
  Section s(w, "INF1");
  w.u16(0);  // matrix calc: basic
  w.u16(0xFFFF);
  w.u32(packet_count);
  w.u32(vertex_count);
  w.u32(0x18);
  // hierarchy: shapes hang under their joint (Shape::joint), joints nest by
  // parent
  auto node = [&](uint16_t type, uint16_t idx) {
    w.u16(type);
    w.u16(idx);
  };
  std::vector<std::vector<int>> children(m.joints.size());
  for (size_t j = 1; j < m.joints.size(); ++j) {
    children[static_cast<size_t>(m.joints[j].parent)].push_back(
        static_cast<int>(j));
  }
  std::function<void(int)> joint = [&](int j) {
    node(0x10, static_cast<uint16_t>(j));
    bool open = false;
    auto ensure_open = [&] {
      if (!open) {
        node(0x01, 0);
        open = true;
      }
    };
    {
      for (size_t si = 0; si < m.shapes.size(); ++si) {
        if (m.shapes[si].joint != j) {
          continue;
        }
        ensure_open();
        node(0x11, static_cast<uint16_t>(m.shapes[si].material));
        node(0x01, 0);
        node(0x12, static_cast<uint16_t>(si));
        node(0x02, 0);
      }
    }
    for (int c : children[static_cast<size_t>(j)]) {
      ensure_open();
      joint(c);
    }
    if (open) {
      node(0x02, 0);
    }
  };
  joint(0);
  node(0x00, 0);
  s.end();
}

// The model's vertex attribute arrays (each value stored once) and every
// shape's per-vertex indices into them (position, normal, colour, UV).
struct VtxArrays {
  std::vector<std::array<float, 3>> pos, nrm;
  std::vector<std::array<uint8_t, 4>> clr;
  std::vector<std::array<float, 2>> uv;
  // per shape, per vertex: indices into the arrays
  std::vector<std::vector<std::array<uint16_t, 4>>> idx;
};

// Returns the index of `v` in `arr`, appending it when new (`map` remembers
// what is there). Throws FormatError when the array would pass 16-bit indices.
template <class T>
uint16_t intern(std::vector<T>& arr, std::map<T, uint16_t>& map, const T& v) {
  auto it = map.find(v);
  if (it != map.end()) {
    return it->second;
  }
  if (arr.size() >= 0xFFFF) {
    throw FormatError("too many vertex attributes for 16-bit indices");
  }
  const uint16_t i = static_cast<uint16_t>(arr.size());
  arr.push_back(v);
  map[v] = i;
  return i;
}

// Collects the vertex attributes of every shape of `m` into shared arrays.
VtxArrays build_arrays(const Model& m) {
  VtxArrays a;
  std::map<std::array<float, 3>, uint16_t> pm, nm;
  std::map<std::array<uint8_t, 4>, uint16_t> cm;
  std::map<std::array<float, 2>, uint16_t> um;
  for (const auto& s : m.shapes) {
    std::vector<std::array<uint16_t, 4>> idx;
    for (const auto& v : s.verts) {
      std::array<float, 2> uv{v.uv[0], v.uv[1]};
      idx.push_back({intern(a.pos, pm, v.pos), intern(a.nrm, nm, v.nrm),
                     intern(a.clr, cm, v.clr), intern(a.uv, um, uv)});
    }
    a.idx.push_back(std::move(idx));
  }
  return a;
}

// Writes VTX1: the vertex formats and the position, normal, colour and UV
// arrays.
void write_vtx1(Writer& w, const VtxArrays& a) {
  Section s(w, "VTX1");
  const size_t fmt_off_pos = w.pos();
  w.u32(0);
  const size_t data_offs = w.pos();
  for (int i = 0; i < 13; ++i) {
    w.u32(0);
  }
  w.align(32);
  w.put32(fmt_off_pos, static_cast<uint32_t>(s.rel()));
  auto fmt = [&](uint32_t attr, uint32_t cnt, uint32_t type) {
    w.u32(attr);
    w.u32(cnt);
    w.u32(type);
    w.u8(0);
    w.u8(0xFF);
    w.u8(0xFF);
    w.u8(0xFF);
  };
  fmt(9, 1, 4);   // POS xyz f32
  fmt(10, 0, 4);  // NRM xyz f32
  fmt(11, 1, 5);  // CLR0 rgba8
  fmt(13, 1, 4);  // TEX0 st f32
  fmt(0xFF, 1, 0);
  w.align(32);
  w.put32(data_offs + 0 * 4, static_cast<uint32_t>(s.rel()));
  for (const auto& p : a.pos) {
    for (float f : p) {
      w.f32(f);
    }
  }
  w.align(32);
  w.put32(data_offs + 1 * 4, static_cast<uint32_t>(s.rel()));
  for (const auto& n : a.nrm) {
    for (float f : n) {
      w.f32(f);
    }
  }
  w.align(32);
  w.put32(data_offs + 3 * 4, static_cast<uint32_t>(s.rel()));
  for (const auto& c : a.clr) {
    w.bytes(c.data(), 4);
  }
  w.align(32);
  w.put32(data_offs + 5 * 4, static_cast<uint32_t>(s.rel()));
  for (const auto& u : a.uv) {
    for (float f : u) {
      w.f32(f);
    }
  }
  s.end();
}

// Writes EVP1: each envelope's joints and weights, then every joint's inverse
// bind matrix.
void write_evp1(Writer& w, const Model& m) {
  Section s(w, "EVP1");
  w.u16(static_cast<uint16_t>(m.envelopes.size()));
  w.u16(0xFFFF);
  const size_t offs = w.pos();
  for (int i = 0; i < 4; ++i) {
    w.u32(0);
  }
  if (!m.envelopes.empty()) {
    w.put32(offs + 0, static_cast<uint32_t>(s.rel()));
    for (const auto& e : m.envelopes) {
      w.u8(static_cast<uint8_t>(e.size()));
    }
    w.align(4);
    w.put32(offs + 4, static_cast<uint32_t>(s.rel()));
    for (const auto& e : m.envelopes) {
      for (const auto& p : e) {
        w.u16(p.first);
      }
    }
    w.align(4);
    w.put32(offs + 8, static_cast<uint32_t>(s.rel()));
    for (const auto& e : m.envelopes) {
      for (const auto& p : e) {
        w.f32(p.second);
      }
    }
    w.align(4);
    w.put32(offs + 12, static_cast<uint32_t>(s.rel()));
    for (const auto& inv : m.inv_bind) {
      for (float f : inv) {
        w.f32(f);
      }
    }
  }
  s.end();
}

// Writes DRW1: per draw matrix, weighted or not and its joint or envelope.
void write_drw1(Writer& w, const Model& m) {
  Section s(w, "DRW1");
  // The loader takes (count - envelope count) as the real entry count, so one
  // extra entry per envelope follows the real ones (as in Nintendo's files).
  std::vector<Model::Draw> all = m.draws;
  for (uint16_t e = 0; e < m.envelopes.size(); ++e) {
    all.push_back({true, e});
  }
  w.u16(static_cast<uint16_t>(all.size()));
  w.u16(0xFFFF);
  const size_t offs = w.pos();
  w.u32(0);
  w.u32(0);
  w.put32(offs, static_cast<uint32_t>(s.rel()));
  for (const auto& d : all) {
    w.u8(d.weighted ? 1 : 0);
  }
  w.align(2);
  w.put32(offs + 4, static_cast<uint32_t>(s.rel()));
  for (const auto& d : all) {
    w.u16(d.index);
  }
  s.end();
}

// Writes JNT1: each joint's flags, SRT and bounds (`joint_bounds`: min xyz,
// max xyz), then the remap table and the names.
void write_jnt1(Writer& w, const Model& m,
                const std::vector<std::array<float, 6>>& joint_bounds) {
  Section s(w, "JNT1");
  w.u16(static_cast<uint16_t>(m.joints.size()));
  w.u16(0xFFFF);
  const size_t offs = w.pos();
  for (int i = 0; i < 3; ++i) {
    w.u32(0);
  }
  w.align(4);
  w.put32(offs, static_cast<uint32_t>(s.rel()));
  for (size_t j = 0; j < m.joints.size(); ++j) {
    const auto& jt = m.joints[j];
    w.u16(0);                           // kind: normal
    w.u8(jt.scale_compensate ? 1 : 0);  // scale compensation
    w.u8(0xFF);
    for (float f : jt.scale) {
      w.f32(f);
    }
    for (float r : jt.rot) {
      w.s16(angle_s16(r));
    }
    w.u16(0xFFFF);
    for (float f : jt.trans) {
      w.f32(f);
    }
    const auto& b = joint_bounds[j];
    const float rx = std::max(std::fabs(b[0]), std::fabs(b[3]));
    const float ry = std::max(std::fabs(b[1]), std::fabs(b[4]));
    const float rz = std::max(std::fabs(b[2]), std::fabs(b[5]));
    w.f32(std::sqrt(rx * rx + ry * ry + rz * rz));
    for (int k = 0; k < 6; ++k) {
      w.f32(b[k]);
    }
  }
  w.put32(offs + 4, static_cast<uint32_t>(s.rel()));
  for (size_t j = 0; j < m.joints.size(); ++j) {
    w.u16(static_cast<uint16_t>(j));
  }
  w.align(4);
  w.put32(offs + 8, static_cast<uint32_t>(s.rel()));
  std::vector<std::string> names;
  for (const auto& j : m.joints) {
    names.push_back(j.name);
  }
  write_names(w, names);
  s.end();
}

struct Packet {
  std::vector<uint16_t> matrices;  // DRW1 indices loaded into slots 0..n-1
  std::vector<uint32_t> tris;      // vertex indices within the shape
};

// Splits a shape's triangles into packets of at most 10 distinct draw matrices.
std::vector<Packet> make_packets(const Shape& s) {
  std::vector<Packet> out;
  Packet cur;
  for (size_t t = 0; t + 2 < s.tris.size(); t += 3) {
    std::vector<uint16_t> need;
    for (int k = 0; k < 3; ++k) {
      const uint16_t d = s.verts[s.tris[t + k]].draw;
      if (std::find(cur.matrices.begin(), cur.matrices.end(), d) ==
              cur.matrices.end() &&
          std::find(need.begin(), need.end(), d) == need.end()) {
        need.push_back(d);
      }
    }
    if (cur.matrices.size() + need.size() > 10) {
      out.push_back(std::move(cur));
      cur = Packet{};
      need.clear();
      for (int k = 0; k < 3; ++k) {
        const uint16_t d = s.verts[s.tris[t + k]].draw;
        if (std::find(need.begin(), need.end(), d) == need.end()) {
          need.push_back(d);
        }
      }
    }
    cur.matrices.insert(cur.matrices.end(), need.begin(), need.end());
    // GX treats clockwise triangles as front-facing, the reverse of the Wii U
    // data: swap the winding or back-face culling removes the outside of the
    // model.
    cur.tris.insert(cur.tris.end(), {s.tris[t], s.tris[t + 2], s.tris[t + 1]});
  }
  if (!cur.tris.empty()) {
    out.push_back(std::move(cur));
  }
  return out;
}

// Writes SHP1: per shape its packets (draw matrices and a triangle display
// list) and bounds; sets packet_count_out to the number of packets. A shape
// whose vertices all use one draw matrix is written without per-vertex matrix
// indices.
void write_shp1(Writer& w, const Model& m, const VtxArrays& a,
                uint32_t& packet_count_out) {
  Section s(w, "SHP1");
  w.u16(static_cast<uint16_t>(m.shapes.size()));
  w.u16(0xFFFF);
  const size_t offs = w.pos();
  for (int i = 0; i < 8; ++i) {
    w.u32(0);
  }
  w.align(32);

  std::vector<std::vector<Packet>> packets;
  std::vector<bool> multi;
  for (const auto& sh : m.shapes) {
    packets.push_back(make_packets(sh));
    bool single = true;
    for (const auto& v : sh.verts) {
      single &= v.draw == sh.verts.front().draw;
    }
    multi.push_back(!single);
  }

  // shape init data
  w.put32(offs + 0, static_cast<uint32_t>(s.rel()));
  uint16_t mtx_init = 0, draw_init = 0;
  for (size_t i = 0; i < m.shapes.size(); ++i) {
    const auto& sh = m.shapes[i];
    std::array<float, 3> lo{1.0e9f, 1.0e9f, 1.0e9f},
        hi{-1.0e9f, -1.0e9f, -1.0e9f};
    for (const auto& v : sh.verts) {
      for (int k = 0; k < 3; ++k) {
        lo[k] = std::min(lo[k], v.pos[k]);
        hi[k] = std::max(hi[k], v.pos[k]);
      }
    }
    float r = 0;
    for (int k = 0; k < 3; ++k) {
      r = std::max(r, std::max(std::fabs(lo[k]), std::fabs(hi[k])));
    }
    const int bb_joint = sh.joint;
    w.u8(multi[i]
             ? 3
             : (bb_joint >= 0 && static_cast<size_t>(bb_joint) < m.joints.size()
                    ? m.joints[static_cast<size_t>(bb_joint)].billboard
                    : 0));
    w.u8(0xFF);
    w.u16(static_cast<uint16_t>(packets[i].size()));
    w.u16(0);  // vtx desc offset, patched once the lists are written
    w.u16(mtx_init);
    w.u16(draw_init);
    w.u16(0xFFFF);
    w.f32(r * 1.7320508f);
    for (float f : lo) {
      w.f32(f);
    }
    for (float f : hi) {
      w.f32(f);
    }
    mtx_init = static_cast<uint16_t>(mtx_init + packets[i].size());
    draw_init = static_cast<uint16_t>(draw_init + packets[i].size());
  }
  w.align(4);
  w.put32(offs + 4, static_cast<uint32_t>(s.rel()));
  for (size_t i = 0; i < m.shapes.size(); ++i) {
    w.u16(static_cast<uint16_t>(i));
  }
  w.align(4);
  // no name table (offs + 8 stays 0)

  // vertex descriptors: list 0 (offset 0) with PNMTXIDX, list 1 (offset 0x20)
  // without
  w.align(32);
  w.put32(offs + 12, static_cast<uint32_t>(s.rel()));
  const size_t desc_start = w.pos();
  auto desc = [&](uint32_t attr, uint32_t type) {
    w.u32(attr);
    w.u32(type);
  };
  desc(0, 1);   // PNMTXIDX direct
  desc(9, 3);   // POS index16
  desc(10, 3);  // NRM
  desc(11, 3);  // CLR0
  desc(13, 3);  // TEX0
  desc(0xFF, 0);
  // same list without PNMTXIDX
  const uint16_t list1 = static_cast<uint16_t>(w.pos() - desc_start);
  desc(9, 3);
  desc(10, 3);
  desc(11, 3);
  desc(13, 3);
  desc(0xFF, 0);
  const size_t init_start = s.start + be32(&w.buf_[offs + 0]);
  for (size_t i = 0; i < m.shapes.size(); ++i) {
    w.put16(init_start + i * 0x28 + 4, multi[i] ? 0 : list1);
  }
  w.align(32);

  // matrix table + matrix init data
  std::vector<uint16_t> mtx_table;
  std::vector<std::array<uint32_t, 3>> mtx_init_data;  // use, count, first
  for (size_t i = 0; i < m.shapes.size(); ++i) {
    for (const auto& p : packets[i]) {
      const uint32_t first = static_cast<uint32_t>(mtx_table.size());
      for (uint16_t d : p.matrices) {
        mtx_table.push_back(d);
      }
      const uint16_t use = multi[i] ? 0xFFFF : m.shapes[i].verts.front().draw;
      mtx_init_data.push_back(
          {use, static_cast<uint32_t>(p.matrices.size()), first});
    }
  }
  w.put32(offs + 16, static_cast<uint32_t>(s.rel()));
  for (uint16_t d : mtx_table) {
    w.u16(d);
  }
  w.align(32);

  // display lists
  w.put32(offs + 20, static_cast<uint32_t>(s.rel()));
  const size_t dl_start = w.pos();
  std::vector<std::array<uint32_t, 2>> draw_init_data;
  uint32_t packet_count = 0;
  for (size_t i = 0; i < m.shapes.size(); ++i) {
    const auto& sh = m.shapes[i];
    for (const auto& p : packets[i]) {
      const size_t start = w.pos();
      w.u8(0x90);  // GX_DRAW_TRIANGLES, VAT 0
      w.u16(static_cast<uint16_t>(p.tris.size()));
      for (uint32_t vi : p.tris) {
        const auto& v = sh.verts[vi];
        if (multi[i]) {
          const auto slot =
              std::find(p.matrices.begin(), p.matrices.end(), v.draw) -
              p.matrices.begin();
          w.u8(static_cast<uint8_t>(slot * 3));
        }
        const auto& ix = a.idx[i][vi];
        for (int k = 0; k < 4; ++k) {
          w.u16(ix[k]);
        }
      }
      w.align(32);
      draw_init_data.push_back({static_cast<uint32_t>(w.pos() - start),
                                static_cast<uint32_t>(start - dl_start)});
      ++packet_count;
    }
  }
  w.put32(offs + 24, static_cast<uint32_t>(s.rel()));
  for (const auto& mi : mtx_init_data) {
    w.u16(static_cast<uint16_t>(mi[0]));
    w.u16(static_cast<uint16_t>(mi[1]));
    w.u32(mi[2]);
  }
  w.put32(offs + 28, static_cast<uint32_t>(s.rel()));
  for (const auto& di : draw_init_data) {
    w.u32(di[0]);
    w.u32(di[1]);
  }
  packet_count_out = packet_count;
  s.end();
}

// ---- MAT3 ----

// MAT3 table entries, fields in file order. operator< lets pool() share equal
// entries between materials.
struct ColorChan {
  uint8_t enable, mat_src, lit_mask, diffuse_fn, attn_fn, amb_src;
  bool operator<(const ColorChan& o) const {
    return std::tie(enable, mat_src, lit_mask, diffuse_fn, attn_fn, amb_src) <
           std::tie(o.enable, o.mat_src, o.lit_mask, o.diffuse_fn, o.attn_fn,
                    o.amb_src);
  }
};
struct TexGen {
  uint8_t type, src, mtx;
  bool operator<(const TexGen& o) const {
    return std::tie(type, src, mtx) < std::tie(o.type, o.src, o.mtx);
  }
};
struct TevOrder {
  uint8_t coord, map, chan;
  bool operator<(const TevOrder& o) const {
    return std::tie(coord, map, chan) < std::tie(o.coord, o.map, o.chan);
  }
};
struct TevStage {
  std::array<uint8_t, 9> c;  // a b c d op bias scale clamp reg
  std::array<uint8_t, 9> al;
  bool operator<(const TevStage& o) const {
    return std::tie(c, al) < std::tie(o.c, o.al);
  }
};

// GX enums used below
enum : uint8_t {
  CC_CPREV = 0,
  CC_C0 = 2,
  CC_C1 = 4,
  CC_C2 = 6,
  CC_TEXC = 8,
  CC_TEXA = 9,
  CC_RASC = 10,
  CC_ONE = 12,
  CC_HALF = 13,
  CC_KONST = 14,
  CC_ZERO = 15,
  CA_APREV = 0,
  CA_A0 = 1,
  CA_TEXA = 4,
  CA_RASA = 5,
  CA_KONST = 6,
  CA_ZERO = 7,
};

// One material's whole GX setup, built by describe(); write_mat3 pools the
// parts into MAT3's shared tables.
struct MatDesc {
  uint8_t mode;  // 1 opaque, 4 translucent
  uint8_t cull;  // GX_CULL_*
  uint8_t chan_num;
  // 4 entries (c0, a0, c1, a1) when chan_num 2, else 2
  std::vector<ColorChan> chans;
  std::vector<TexGen> texgens;
  std::vector<int> tex_no;  // texture per tex map
  std::vector<TevOrder> orders;
  std::vector<TevStage> stages;
  // per stage: kcolor sel, kalpha sel
  std::vector<std::array<uint8_t, 2>> ksel;
  std::array<int16_t, 4> c0{0, 0, 0, 0}, c1{255, 255, 255, 255}, c2{0, 0, 0, 0};
  std::array<uint8_t, 4> k0{0, 0, 0, 0}, k1{255, 255, 255, 255},
      k2{0, 0, 0, 255}, k3{255, 255, 255, 255};
  // always pass
  std::array<uint8_t, 8> alpha_comp{7, 0, 0, 7, 0, 0xFF, 0xFF, 0xFF};
  std::array<uint8_t, 4> blend{0, 4, 5, 3};
  std::array<uint8_t, 4> zmode{1, 3, 1, 0xFF};
  uint8_t z_comp_loc = 1;
  // scaleU, scaleV, rot, transU, transV, maya (pupil scroll, effects)
  std::vector<std::array<float, 6>> tex_mtxs;
  std::array<uint8_t, 4> mat_color{255, 255, 255, 255};
  // channel 0 ambient (frozen: his diff flags don't reload it)
  std::array<uint8_t, 4> amb0{50, 50, 50, 255};
};

// cscale: GX_CS_SCALE_1 = 0, SCALE_2 = 1, SCALE_4 = 2, DIVIDE_2 = 3
TevStage stage(std::array<uint8_t, 4> c, std::array<uint8_t, 4> a,
               uint8_t creg = 0, uint8_t areg = 0, uint8_t cscale = 0) {
  TevStage s;
  s.c = {c[0], c[1], c[2], c[3], 0, 0, cscale, 1, creg};
  s.al = {a[0], a[1], a[2], a[3], 0, 0, 0, 1, areg};
  return s;
}

// The eye whites' gain over his skin's tone (K3 / 255 x2 = 1.2): their ratio to
// his face skin as in Ordon's daylight before (white 255 / cheek 175), measured
// at gain 1: Ordon 1.16, Faron cave 1.24. Higher keeps daylight's whites purer
// (1.5: pure white there) but lets them glow more in the dark (cave 1.86 x the
// cheek).
constexpr uint8_t kEyeGainK3 = 153;

// a stage with all colour fields: op 0 add / 1 sub, bias 0 / 1 +0.5 / 2 -0.5,
// scale 0 x1 / 1 x2 / 2 x4, clamp
TevStage stagex(std::array<uint8_t, 4> c, uint8_t op, uint8_t bias,
                uint8_t scale, uint8_t clamp, uint8_t reg,
                std::array<uint8_t, 4> a = {CA_ZERO, CA_ZERO, CA_ZERO,
                                            CA_APREV}) {
  TevStage s;
  s.c = {c[0], c[1], c[2], c[3], op, bias, scale, clamp, reg};
  s.al = {a[0], a[1], a[2], a[3], 0, 0, 0, 1, 0};
  return s;
}

// Returns the GX setup for `mat`, chosen by its kind and flags.
MatDesc describe(const Material& mat) {
  MatDesc d;
  d.mode = 1;
  d.cull = mat.cull_back ? 2 : 0;
  // Channel 0 lit by TP's light 0 (ambient from the material's amb color, which
  // TP's dKy code sets per frame); alpha unlit.
  d.chan_num = 1;
  d.chans = {{1, 0, 0x01, 2, 2, 0}, {0, 0, 0, 0, 2, 0}};
  d.z_comp_loc = 1;
  switch (mat.kind) {
    case MatKind::kToon:
    case MatKind::kToonCutout:
      // Channel 0: TP's own lighting (ambient + its lights), the overall tone,
      // as on TP Link. Its attenuation is TP Link's (GX_AF_SPOT: each light's
      // angle and distance falloff; his materials' channel 0, ZM_DEV_MATDUMP):
      // without it TP's dimmed and far point lights (twilight, dungeons) lit
      // him at full strength
      // - a flat, too-bright blob where TP Link stays dim.
      // Channel 1: only light 1, a unit-strength copy of the room's main light
      // the mod loads each frame; it feeds SRTG, which looks up the toon ramp
      // (Wind Waker's two-tone banding).
      d.chan_num = 2;
      d.chans = {{1, 0, 0xFD, 2, 1, 0},
                 {0, 0, 0, 0, 2, 0},
                 {1, 0, 0x02, 2, 2, 0},
                 {0, 0, 0, 0, 2, 0}};
      // coord0 = UV, coord1 = SRTG(COLOR1)
      d.texgens = {{1, 4, 60}, {10, 20, 60}};
      d.tex_no = {mat.albedo, mat.ramp};
      d.orders = {{1, 1, 4},
                  {0xFF, 0xFF, 4},
                  {0, 0, 0xFF},
                  {0, 0, 0xFF},
                  {0xFF, 0xFF, 0xFF}};
      d.stages = {
          // band = lerp(K1 shadow level, 1, ramp)
          stage({CC_KONST, CC_ONE, CC_TEXC, CC_ZERO},
                {CA_ZERO, CA_ZERO, CA_ZERO, CA_ZERO}),
          // C2 = TP's lit colour + TP's scene ambient: his diff flags
          // (0x37221222) don't reload the channel's
          // ambient, so it is black here and hd_link.cpp puts TP's ambient for
          // him in C2 each frame (marked by
          // C2 alpha 0x7A)
          stage({CC_C2, CC_ZERO, CC_ZERO, CC_RASC},
                {CA_ZERO, CA_ZERO, CA_ZERO, CA_ZERO}, 3, 0, 0),
          // tone = band * (lit + ambient) * 4 (TP's lighting is quarter-scale;
          // TP Link's own
          // material scales by 4 the same way)
          stage({CC_ZERO, CC_CPREV, CC_C2, CC_ZERO},
                {CA_ZERO, CA_ZERO, CA_ZERO, CA_ZERO}, 0, 0, 2),
          // albedo * tone + C0 (TP's TevColor: flashes and fades)
          stage({CC_ZERO, CC_TEXC, CC_CPREV, CC_C0},
                {CA_ZERO, CA_ZERO, CA_ZERO, CA_TEXA}),
          // + K0 (TP's TevKColor: damage glow)
          stage({CC_KONST, CC_ZERO, CC_ZERO, CC_CPREV},
                {CA_ZERO, CA_ZERO, CA_ZERO, CA_APREV}),
      };
      d.ksel = {
          {0x0D, 0x00}, {0x00, 0x00}, {0x00, 0x00}, {0x00, 0x00}, {0x0C, 0x1C}};
      // shadow band level (tuned in game, sheets/character.json)
      d.k1 = {140, 140, 150, 255};
      d.amb0 = {0, 0, 0, 255};
      // TP's ambient for him goes here each frame (hd_link.cpp)
      d.c2 = {0, 0, 0, 0x7A};
      // + C1: where HD's tev_color1 animation lands (the bomb's red fuse flash)
      if (mat.add_c1) {
        d.orders.push_back({0xFF, 0xFF, 0xFF});
        d.stages.push_back(stage({CC_C1, CC_ZERO, CC_ZERO, CC_CPREV},
                                 {CA_ZERO, CA_ZERO, CA_ZERO, CA_APREV}));
        d.ksel.push_back({0x00, 0x00});
        d.c1 = {0, 0, 0, 255};
      }
      if (mat.kind == MatKind::kToonCutout) {
        // GEQUAL 128 AND ALWAYS
        d.alpha_comp = {6, 128, 0, 7, 0, 0xFF, 0xFF, 0xFF};
        d.z_comp_loc = 0;
      }
      if (mat.ice_rock) {
        // ice arrow ice: band = lerp(C1 shade ice, C2 lit ice, ramp) x TP's
        // light x 4, + the highlight streak (texture 0 = HD highL) at 0.6;
        // opaque. TP's lighting writes C0 / K0 only.
        // (+ TP's scene ambient for him from K3 in C0, as the bottle liquid)
        d.stages = {
            stagex({CC_KONST, CC_ZERO, CC_ZERO, CC_RASC}, 0, 0, 0, 1, 1),
            stage({CC_C1, CC_C2, CC_TEXC, CC_ZERO},
                  {CA_ZERO, CA_ZERO, CA_ZERO, CA_KONST}),
            stage({CC_ZERO, CC_CPREV, CC_C0, CC_ZERO},
                  {CA_ZERO, CA_ZERO, CA_ZERO, CA_APREV}, 0, 0, 2),
            stage({CC_ZERO, CC_TEXC, CC_KONST, CC_CPREV},
                  {CA_ZERO, CA_ZERO, CA_ZERO, CA_APREV}),
        };
        d.ksel = {
            {0x0F, 0x00}, {0x00, 0x00}, {0x00, 0x00}, {0x03 /* 5/8 */, 0x00}};
        d.orders = {{0xFF, 0xFF, 4},
                    {1, 1, 0xFF},
                    {0xFF, 0xFF, 0xFF},
                    {0, 0, 0xFF},
                    {0xFF, 0xFF, 0xFF}};
        d.k3 = {0, 0, 0, 0x7A};
        auto c8i = [](float x) {
          return static_cast<int16_t>(
              std::lround(std::clamp(x, 0.0f, 4.0f) * 255.0f));
        };
        d.c1 = {c8i(mat.tev1[0]), c8i(mat.tev1[1]), c8i(mat.tev1[2]), 255};
        d.c2 = {c8i(mat.tev2[0]), c8i(mat.tev2[1]), c8i(mat.tev2[2]), 255};
        d.amb0 = {0, 0, 0, 255};
        d.blend = {0, 1, 0, 3};
        d.zmode = {1, 3, 1, 0xFF};
        d.cull = 2;
      }
      break;
    case MatKind::kFace:
      // Face and mouth: lit by TP's lights exactly like the body (so skin
      // matches the ears and hands), but without the toon shadow band; Wind
      // Waker keeps faces free of shadow bands.
      d.chans = {{1, 0, 0xFD, 2, 1, 0}, {0, 0, 0, 0, 2, 0}};
      d.texgens = {{1, 4, 60}};
      d.tex_no = {mat.albedo};
      d.orders = {{0, 0, 4}, {0, 0, 0xFF}, {0xFF, 0xFF, 0xFF}};
      d.stages = {
          // albedo * TP light * 4 (TP's quarter-scale lighting) + C0
          stage({CC_ZERO, CC_TEXC, CC_RASC, CC_C0},
                {CA_ZERO, CA_ZERO, CA_ZERO, CA_TEXA}, 0, 0, 2),
          stage({CC_KONST, CC_ZERO, CC_ZERO, CC_CPREV},
                {CA_ZERO, CA_ZERO, CA_ZERO, CA_APREV}),
      };
      d.ksel = {{0x00, 0x00}, {0x0C, 0x1C}};
      break;
    case MatKind::kEyeMask:
      // map 0 = mask (I: outline, A: eye shape), map 1 = pupil (alpha), pupil
      // through tex matrix 1 as in HD (the eye-direction btks animate texmtx1;
      // slot 0 stays an unused identity)
      d.texgens = {{1, 4, 60}, {1, 4, 33}};
      d.tex_mtxs = {{1, 1, 0, 0, 0, 0}, {1, 1, 0, 0, 0, 0}};
      d.tex_no = {mat.albedo, mat.pupil};
      d.orders = {{1, 1, 0xFF}, {0, 0, 0xFF}, {0, 0, 0xFF}, {0xFF, 0xFF, 0xFF}};
      d.stages = {
          // white blended with pupil: lerp(white, pupil, pupil.a)
          stage({CC_ONE, CC_TEXC, CC_TEXA, CC_ZERO},
                {CA_ZERO, CA_ZERO, CA_ZERO, CA_ZERO}),
          // outline (mask G) darkens: prev * (1 - G); alpha = R
          stage({CC_CPREV, CC_ZERO, CC_TEXC, CC_ZERO},
                {CA_ZERO, CA_ZERO, CA_ZERO, CA_TEXA}),
          // alpha = max(R, G) approximated by R + G (mask alpha holds G via
          // swap in encoding)
          stage({CC_ZERO, CC_ZERO, CC_ZERO, CC_CPREV},
                {CA_ZERO, CA_ZERO, CA_ZERO, CA_APREV}),
      };
      d.ksel = {{0x00, 0x00}, {0x00, 0x00}, {0x00, 0x00}};
      // lit as his face skin (a kToon material) - unlit, the whites glowed in
      // the dark against his shaded face: the skin's own tone (toon band
      // lerp(K1, 1, ramp) x TP's lit colour x4, TP Link's attenuation, the face
      // skin's normals: add_skinned_shapes) on white, x kEyeGainK3 (K3 x2): eye
      // / skin as in Ordon's daylight everywhere
      d.chan_num = 2;
      d.chans = {{1, 0, 0xFD, 2, 1, 0},
                 {0, 0, 0, 0, 2, 0},
                 {1, 0, 0x02, 2, 2, 0},
                 {0, 0, 0, 0, 2, 0}};
      if (mat.ramp >= 0) {
        // coord2 = SRTG(COLOR1): the toon ramp, as the skin's
        d.texgens.push_back({10, 20, 60});
        d.tex_no.push_back(mat.ramp);
        d.orders = {
            {1, 1, 0xFF},       {0, 0, 0xFF},
            {0, 0, 0xFF},       {2, 2, 0xFF},  // C1 = band = lerp(K1, 1, ramp)
            {0xFF, 0xFF, 4},     // C2 = lit + TP's ambient (as the skin: kToon)
            {0xFF, 0xFF, 0xFF},  // C1 = band x C2 x4
            {0xFF, 0xFF, 0xFF},  // eye x C1
            {0xFF, 0xFF, 0xFF}};  // x K3 x2
        d.stages.push_back(stage({CC_KONST, CC_ONE, CC_TEXC, CC_ZERO},
                                 {CA_ZERO, CA_ZERO, CA_ZERO, CA_APREV}, 2, 0,
                                 0));
        d.stages.push_back(stage({CC_C2, CC_ZERO, CC_ZERO, CC_RASC},
                                 {CA_ZERO, CA_ZERO, CA_ZERO, CA_APREV}, 3, 0,
                                 0));
        d.stages.push_back(stage({CC_ZERO, CC_C1, CC_C2, CC_ZERO},
                                 {CA_ZERO, CA_ZERO, CA_ZERO, CA_APREV}, 2, 0,
                                 2));
        d.stages.push_back(stage({CC_ZERO, CC_CPREV, CC_C1, CC_ZERO},
                                 {CA_ZERO, CA_ZERO, CA_ZERO, CA_APREV}, 0, 0,
                                 0));
        d.stages.push_back(stage({CC_ZERO, CC_CPREV, CC_KONST, CC_ZERO},
                                 {CA_ZERO, CA_ZERO, CA_ZERO, CA_APREV}, 0, 0,
                                 1));
        d.ksel = {{0x00, 0x00}, {0x00, 0x00}, {0x00, 0x00}, {0x0D, 0x00},
                  {0x00, 0x00}, {0x00, 0x00}, {0x00, 0x00}, {0x0F, 0x00}};
        d.k1 = {140, 140, 150, 255};  // the Toon shadow band
        d.k3 = {kEyeGainK3, kEyeGainK3, kEyeGainK3, 255};
        d.amb0 = {0, 0, 0, 255};
        d.c2 = {0, 0, 0, 0x7A};  // TP's ambient for him (hd_link.cpp)
      }
      d.alpha_comp = {6, 64, 0, 7, 0, 0xFF, 0xFF, 0xFF};
      d.z_comp_loc = 0;
      d.cull = 0;
      // Depth-tested, no depth write. Wind Waker shows the eyes over the hair
      // with an EFB-alpha trick TP's RGB8 framebuffer can't do; the mod moves
      // the eye joint toward the camera instead.
      d.zmode = {1, 3, 1, 0xFF};
      break;
    case MatKind::kEffect: {
      // GameCube-style effect: unlit (channel = material color), color lerp(C1,
      // C0, tex), alpha tex * material alpha, added onto the scene; the brk/bpk
      // animate C1 and the alpha.
      auto c8 = [](float x) {
        return static_cast<int16_t>(
            std::lround(std::clamp(x, 0.0f, 4.0f) * 255.0f));
      };
      d.mode = 4;
      d.chans = {{0, 0, 0, 0, 2, 0}, {0, 0, 0, 0, 2, 0}};
      if (mat.armor_glow != 0) {
        // magic armour: one texture through texture matrix 0, added onto the
        // scene at full strength
        if (mat.albedo2 >= 0 && mat.tex_mtx.size() > 1) {
          // aura: its flame (texture 0) inside its soft ring (texture 1);
          // shell: its streaks through texture matrices 0 and 1 crossed (WWHD's
          // crackle); C1 (faded in by the brk), x4
          d.texgens = {{1, 4, 30}, {1, 4, 33}};
          d.tex_no = {mat.albedo, mat.albedo2};
          d.orders = {{0, 0, 4}, {1, 1, 0xFF}, {0xFF, 0xFF, 0xFF}};
          // shell: violet to white crests (konst 1)
          d.stages = {
              stage({mat.armor_glow == 1 ? CC_C1 : CC_ZERO,
                     mat.armor_glow == 1 ? CC_KONST : CC_C1, CC_TEXC, CC_ZERO},
                    {CA_ZERO, CA_ZERO, CA_ZERO, CA_TEXA}),
              // shell x2, aura x4
              stage({CC_ZERO, CC_CPREV, CC_TEXC, CC_ZERO},
                    {CA_ZERO, CA_ZERO, CA_ZERO, CA_APREV}, 0, 0,
                    static_cast<uint8_t>(mat.armor_glow == 1 ? 1 : 2))};
          d.ksel = {{0x00, 0x00}, {0x00, 0x00}};
        } else {
          // shell: blue-violet C2 to pink-violet C1 by its streak texture
          d.texgens = {{1, 4,
                        mat.tex_mtx.empty() ? static_cast<uint8_t>(60)
                                            : static_cast<uint8_t>(30)}};
          d.tex_no = {mat.albedo};
          d.orders = {{0, 0, 4}, {0xFF, 0xFF, 0xFF}};
          d.stages = {stage(
              {mat.armor_glow == 1 ? CC_C2 : CC_ZERO, CC_C1, CC_TEXC, CC_ZERO},
              {CA_ZERO, CA_ZERO, CA_ZERO, CA_TEXA}, 0, 0, 3)};
          d.ksel = {{0x00, 0x00}};
        }
      } else if (mat.glitter) {
        // magic arrow aura (WW garwfi00 / garwfi01 / garwg00; HD warps it
        // through an indirect map, not rebuilt): colour texture 0 x C1 x C0
        // (the ice / light tint), alpha texture 0 x texture 1 (each through its
        // scrolling matrix) x C2 alpha (HD konst2, which its brk fades in as
        // the arrow is drawn), added onto the scene
        const bool two = mat.albedo2 >= 0;
        if (two) {
          d.texgens = {{1, 4, 30}, {1, 4, 33}};
          d.tex_no = {mat.albedo, mat.albedo2};
          d.orders = {{0, 0, 4}, {1, 1, 0xFF}, {0xFF, 0xFF, 0xFF}};
          d.stages = {stage({CC_ZERO, CC_TEXC, CC_C1, CC_ZERO},
                            {CA_ZERO, CA_TEXA, 3 /* A2 */, CA_ZERO}),
                      stage({CC_ZERO, CC_CPREV, CC_C0, CC_ZERO},
                            {CA_ZERO, CA_APREV, CA_TEXA, CA_ZERO})};
          d.ksel = {{0x00, 0x00}, {0x00, 0x00}};
        } else {
          d.texgens = {{1, 4, 30}};
          d.tex_no = {mat.albedo};
          d.orders = {{0, 0, 4}, {0, 0, 0xFF}, {0xFF, 0xFF, 0xFF}};
          d.stages = {stage({CC_ZERO, CC_TEXC, CC_C1, CC_ZERO},
                            {CA_ZERO, CA_TEXA, 3 /* A2 */, CA_ZERO}),
                      stage({CC_ZERO, CC_CPREV, CC_C0, CC_ZERO},
                            {CA_ZERO, CA_ZERO, CA_ZERO, CA_APREV})};
          d.ksel = {{0x00, 0x00}, {0x00, 0x00}};
        }
      } else if (mat.albedo2 >= 0) {
        // two scrolled copies of the texture multiplied: the moving band (stab
        // flash streak)
        //
        // UV through texture matrices 0 and 1
        d.texgens = {{1, 4, 30}, {1, 4, 33}};
        d.tex_no = {mat.albedo, mat.albedo2};
        d.orders = {{0, 0, 4}, {1, 1, 0xFF}, {0xFF, 0xFF, 0xFF}};
        d.stages = {stage({CC_C1, CC_C0, CC_TEXC, CC_ZERO},
                          {CA_ZERO, CA_TEXA, CA_RASA, CA_ZERO}),
                    stage({CC_ZERO, CC_ZERO, CC_ZERO, CC_CPREV},
                          {CA_ZERO, CA_APREV, CA_TEXA, CA_ZERO})};
        d.ksel = {{0x00, 0x00}, {0x00, 0x00}};
        if (mat.add_c1) {
          // HD fades it through tev_color1's alpha (the Deku Leaf gust ball
          // yuchw00: static 0, its brk 0.25 -> 0 over 30 frames = WWHD's pale,
          // see-through puff; stab flashes keep alpha 1): x C1 alpha
          d.stages.push_back(stage({CC_ZERO, CC_ZERO, CC_ZERO, CC_CPREV},
                                   {CA_ZERO, CA_APREV, 2 /* A1 */, CA_ZERO}));
          d.ksel.push_back({0x00, 0x00});
          d.orders = {
              {0, 0, 4}, {1, 1, 0xFF}, {1, 1, 0xFF}, {0xFF, 0xFF, 0xFF}};
        }
      } else {
        d.texgens = {{1, 4,
                      mat.tex_mtx.empty() ? static_cast<uint8_t>(60)
                                          : static_cast<uint8_t>(30)}};
        d.tex_no = {mat.albedo};
        d.orders = {{0, 0, 4}, {0xFF, 0xFF, 0xFF}};
        if (mat.glow) {
          // Sword light shells: HD keeps a constant C0 (orange) and animates C1
          // per state with small tints (soup orange, parry green, normal
          // white-blue); the visible glow is C1 * tex, x2, added onto the
          // scene. Matched against Wind Waker HD's full-power Master Sword by
          // eye.
          d.stages = {stage({CC_ZERO, CC_C1, CC_TEXC, CC_ZERO},
                            {CA_ZERO, CA_ZERO, CA_ZERO, CA_TEXA}, 0, 0, 1)};
        } else if (mat.ice_rock) {
          // (konst alpha 1)
          d.stages = {stage({CC_C1, CC_C0, CC_TEXC, CC_ZERO},
                            {CA_ZERO, CA_ZERO, CA_ZERO, CA_KONST})};
        } else {
          d.stages = {stage({CC_C1, CC_C0, CC_TEXC, CC_ZERO},
                            {CA_ZERO, CA_TEXA, CA_RASA, CA_ZERO})};
        }
        d.ksel = {{0x00, 0x00}};
      }
      // HD: Maya SRT
      for (const auto& m : mat.tex_mtx) {
        d.tex_mtxs.push_back({m[0], m[1], m[2], m[3], m[4], 1});
      }
      d.c0 = {c8(mat.tev0[0]), c8(mat.tev0[1]), c8(mat.tev0[2]),
              c8(mat.tev0[3])};
      d.c1 = {c8(mat.tev1[0]), c8(mat.tev1[1]), c8(mat.tev1[2]),
              c8(mat.tev1[3])};
      for (int i = 0; i < 4; ++i) {
        d.mat_color[i] = static_cast<uint8_t>(
            std::lround(std::clamp(mat.mat0[i], 0.0f, 1.0f) * 255.0f));
      }
      // BLEND, SRCALPHA, INVSRCALPHA (HD effects read as white over the scene)
      d.blend = {1, 4, 5, 3};
      // glow shells add light: SRCALPHA, ONE
      if (mat.glow) {
        d.blend = {1, 4, 1, 3};
      }
      if (mat.glitter) {
        d.blend = {1, 4, 1, 3};
        // (the arrow aura adds light: SRCALPHA, ONE)
        d.c2 = {c8(mat.tev2[0]), c8(mat.tev2[1]), c8(mat.tev2[2]),
                c8(mat.tev2[3])};
      }
      if (mat.armor_glow != 0) {
        d.blend = {1, 1, 1, 3};  // ONE, ONE
        d.c2 = {c8(mat.tev2[0]), c8(mat.tev2[1]), c8(mat.tev2[2]),
                c8(mat.tev2[3])};
      }
      d.zmode = {1, 3, 0, 0xFF};  // LEQUAL, no write
      d.z_comp_loc = 1;
      // (the arrow aura: both sides; hidden while the camera is inside it -
      // ww_draw_arrow_aura)
      d.cull = 0;
      if (mat.ice_rock) {
        d.blend = {0, 1, 0, 3};  // opaque ice
        d.zmode = {1, 3, 1, 0xFF};
        d.cull = 2;
      }
      break;
    }
    case MatKind::kLiquid: {
      // A bottle's liquid (HD BinLiquidMAT): shaded like the body (toon band
      // from TP's light), the colour C2 = HD's konst2 (its brk picks the
      // potion), + C1 = HD's tev_color1 (water's blue add)
      auto c8 = [](float x) {
        return static_cast<int16_t>(
            std::lround(std::clamp(x, 0.0f, 4.0f) * 255.0f));
      };
      d.chan_num = 2;
      d.chans = {{1, 0, 0xFD, 2, 1, 0},
                 {0, 0, 0, 0, 2, 0},
                 {1, 0, 0x02, 2, 2, 0},
                 {0, 0, 0, 0, 2, 0}};
      d.texgens = {{1, 4, 60}, {10, 20, 60}};
      d.tex_no = {mat.albedo, mat.ramp};
      // C0 = TP's lit colour + TP's scene ambient for him (K3, set each frame
      // by hd_link.cpp, marked by K3 alpha 0x7A: his diff flags don't reload
      // the channel's own ambient)
      d.orders = {{0xFF, 0xFF, 4},
                  {1, 1, 0xFF},
                  {0xFF, 0xFF, 0xFF},
                  {0, 0, 0xFF},
                  {0xFF, 0xFF, 0xFF}};
      d.stages = {
          stagex({CC_KONST, CC_ZERO, CC_ZERO, CC_RASC}, 0, 0, 0, 1, 1),
          stage({CC_KONST, CC_ONE, CC_TEXC, CC_ZERO},
                {CA_ZERO, CA_ZERO, CA_ZERO, CA_ZERO}),
          stage({CC_ZERO, CC_CPREV, CC_C0, CC_ZERO},
                {CA_ZERO, CA_ZERO, CA_ZERO, CA_ZERO}, 0, 0, 2),
          stage({CC_ZERO, CC_TEXC, CC_CPREV, CC_ZERO},
                {CA_ZERO, CA_ZERO, CA_ZERO, CA_TEXA}),
          stage({CC_ZERO, CC_CPREV, CC_C2, CC_C1},
                {CA_ZERO, CA_ZERO, CA_ZERO, CA_APREV}),
      };
      d.ksel = {
          {0x0F, 0x00}, {0x0D, 0x00}, {0x00, 0x00}, {0x00, 0x00}, {0x00, 0x00}};
      d.k3 = {0, 0, 0, 0x7A};
      d.amb0 = {0, 0, 0, 255};
      d.k1 = {140, 140, 150, 255};
      d.c1 = {c8(mat.tev1[0]), c8(mat.tev1[1]), c8(mat.tev1[2]), 255};
      d.c2 = {c8(mat.tev2[0]), c8(mat.tev2[1]), c8(mat.tev2[2]), 255};
      break;
    }
    case MatKind::kGlass: {
      // The bottle (HD Bottle_MAT, translucent): colour C0, mostly see-through
      // (HD's tev_color1 alpha) with its highlight streaks (texture alpha,
      // through HD's texture matrix) opaque
      auto c8 = [](float x) {
        return static_cast<int16_t>(
            std::lround(std::clamp(x, 0.0f, 4.0f) * 255.0f));
      };
      d.mode = 4;
      d.chans = {{0, 0, 0, 0, 2, 0}, {0, 0, 0, 0, 2, 0}};
      d.texgens = {{1, 4,
                    mat.tex_mtx.empty() ? static_cast<uint8_t>(60)
                                        : static_cast<uint8_t>(30)}};
      d.tex_no = {mat.albedo};
      d.orders = {{0, 0, 4}, {0xFF, 0xFF, 0xFF}};
      // alpha = lerp(A1, 1 (konst alpha select 1.0), tex alpha)
      // colour in C2: TP's lighting (setLightTevColorType_MAJI) overwrites C0
      // on lit models (drew it black)
      d.stages = {stage({CC_ZERO, CC_ZERO, CC_ZERO, CC_C2},
                        {2 /* A1 */, CA_KONST, CA_TEXA, CA_ZERO})};
      // konst alpha 1/4: the streaks only lightly (HD maps them by the view
      // normal - an environment map
      // - so they stay thin; through UVs they covered the bottle and it read as
      //   milk-white)
      d.ksel = {{0x00, 0x06}};
      for (const auto& m : mat.tex_mtx) {
        d.tex_mtxs.push_back({m[0], m[1], m[2], m[3], m[4], 1});
      }
      d.c2 = {c8(mat.tev0[0]), c8(mat.tev0[1]), c8(mat.tev0[2]), 255};
      d.c1 = {0, 0, 0, c8(mat.tev1[3])};
      d.blend = {1, 4, 5, 3};     // BLEND, SRCALPHA, INVSRCALPHA
      d.zmode = {1, 3, 0, 0xFF};  // LEQUAL, no write
      d.cull = 2;                 // its back faces would double the glass
      break;
    }
    case MatKind::kCursor:
      // WW's Z-target arrow (yazirushi_01): channel = material color register
      // (its bpk animates it: orange in, red locked, fades out), no lighting,
      // alpha blended, always on top (no depth test)
      d.mode = 4;
      d.chans = {{0, 0, 0, 0, 2, 0}, {0, 0, 0, 0, 2, 0}};
      d.texgens = {{1, 4, 60}};
      d.tex_no = {mat.albedo};
      d.orders = {{0, 0, 4}, {0xFF, 0xFF, 0xFF}};
      d.stages = {stage({CC_ZERO, CC_ZERO, CC_ZERO, CC_RASC},
                        {CA_ZERO, CA_ZERO, CA_ZERO, CA_RASA})};
      d.ksel = {{0x00, 0x00}};
      for (int i = 0; i < 4; ++i) {
        d.mat_color[i] = static_cast<uint8_t>(
            std::lround(std::clamp(mat.mat0[i], 0.0f, 1.0f) * 255.0f));
      }
      d.blend = {1, 4, 5, 3};     // BLEND, SRCALPHA, INVSRCALPHA
      d.zmode = {0, 3, 0, 0xFF};  // no depth test, no write
      d.cull = 0;
      break;
    case MatKind::kBrowMask:
      d.texgens = {{1, 4, 60}};
      d.tex_no = {mat.albedo};
      d.orders = {{0, 0, 0xFF}, {0xFF, 0xFF, 0xFF}};
      d.stages = {
          // brow color (K1) where the mask is set
          stage({CC_ZERO, CC_ZERO, CC_ZERO, CC_KONST},
                {CA_ZERO, CA_ZERO, CA_ZERO, CA_TEXA}),
          stage({CC_ZERO, CC_ZERO, CC_ZERO, CC_CPREV},
                {CA_ZERO, CA_ZERO, CA_ZERO, CA_APREV}),
      };
      d.ksel = {{0x0D, 0x00}, {0x00, 0x00}};
      // Brow color: black. HD's brow masks carry only G (the shape) and no R
      // (no inner "white"), so its eye/brow shader draws the whole brow in the
      // eye-outline color.
      d.k1 = {0x00, 0x00, 0x00, 0xFF};
      d.alpha_comp = {6, 64, 0, 7, 0, 0xFF, 0xFF, 0xFF};
      d.z_comp_loc = 0;
      d.cull = 0;
      d.zmode = {1, 3, 1, 0xFF};  // see kEyeMask
      break;
  }
  return d;
}

// These return the index of an entry equal to `x` in table `v`, appending `x`
// when there is none (pool compares with operator<, pool_arr with ==).
template <class T>
uint16_t pool(std::vector<T>& v, const T& x) {
  for (size_t i = 0; i < v.size(); ++i) {
    if (!(v[i] < x) && !(x < v[i])) {
      return static_cast<uint16_t>(i);
    }
  }
  v.push_back(x);
  return static_cast<uint16_t>(v.size() - 1);
}

template <class T, size_t n>
uint16_t pool_arr(std::vector<std::array<T, n>>& v, const std::array<T, n>& x) {
  for (size_t i = 0; i < v.size(); ++i) {
    if (v[i] == x) {
      return static_cast<uint16_t>(i);
    }
  }
  v.push_back(x);
  return static_cast<uint16_t>(v.size() - 1);
}

// Writes MAT3: every material's init entry (indices into shared tables), the
// material index table and names, then the tables.
void write_mat3(Writer& w, const Model& m) {
  Section s(w, "MAT3");
  w.u16(static_cast<uint16_t>(m.materials.size()));
  w.u16(0xFFFF);
  const size_t offs = w.pos();
  for (int i = 0; i < 30; ++i) {
    w.u32(0);
  }

  std::vector<MatDesc> descs;
  for (const auto& mat : m.materials) {
    descs.push_back(describe(mat));
  }

  // pools
  std::vector<std::array<uint8_t, 4>> cull_p, mat_col_p, amb_col_p, k_col_p,
      swap_mode_p, swap_tbl_p, blend_p, z_mode_p;
  std::vector<std::array<uint8_t, 1>> chan_num_p, tex_gen_num_p, stage_num_p,
      z_comp_p, dither_p;
  std::vector<ColorChan> chan_p;
  std::vector<TexGen> tex_gen_p;
  std::vector<std::array<uint16_t, 1>> tex_no_p;
  std::vector<TevOrder> order_p;
  std::vector<std::array<int16_t, 4>> tev_col_p;
  std::vector<TevStage> stage_p;
  std::vector<std::array<uint8_t, 8>> alpha_p;
  std::vector<std::array<uint8_t, 16>> nbt_p;
  std::vector<std::array<float, 6>> tex_mtx_p;

  struct Init {
    uint8_t mode, cull, chan_num, tex_gen_num, stage_num, z_comp, z_mode,
        dither;
    uint16_t mat_col[2], chan[4], amb[2], tex_gen[8], tex_mtx[10], tex_no[8],
        k_col[4];
    uint8_t ksel[16], kasel[16];
    uint16_t order[16], tev_col[4], stage[16], swap[16], swap_tbl[4], alpha,
        blend, nbt;
  };
  std::vector<Init> inits;
  for (const auto& d : descs) {
    Init in{};
    in.mode = d.mode;
    in.cull = static_cast<uint8_t>(
        pool_arr(cull_p, std::array<uint8_t, 4>{0, 0, 0, d.cull}));
    in.chan_num = static_cast<uint8_t>(
        pool_arr(chan_num_p, std::array<uint8_t, 1>{d.chan_num}));
    in.tex_gen_num = static_cast<uint8_t>(pool_arr(
        tex_gen_num_p,
        std::array<uint8_t, 1>{static_cast<uint8_t>(d.texgens.size())}));
    in.stage_num = static_cast<uint8_t>(pool_arr(
        stage_num_p,
        std::array<uint8_t, 1>{static_cast<uint8_t>(d.stages.size())}));
    in.z_comp = static_cast<uint8_t>(
        pool_arr(z_comp_p, std::array<uint8_t, 1>{d.z_comp_loc}));
    in.z_mode = static_cast<uint8_t>(pool_arr(z_mode_p, d.zmode));
    in.dither =
        static_cast<uint8_t>(pool_arr(dither_p, std::array<uint8_t, 1>{1}));
    in.mat_col[0] = pool_arr(mat_col_p, d.mat_color);
    in.mat_col[1] =
        pool_arr(mat_col_p, std::array<uint8_t, 4>{255, 255, 255, 255});
    for (int i = 0; i < 4; ++i) {
      in.chan[i] = 0xFFFF;
    }
    for (size_t i = 0; i < d.chans.size(); ++i) {
      in.chan[i] = pool(chan_p, d.chans[i]);
    }
    in.amb[0] = pool_arr(amb_col_p, d.amb0);
    in.amb[1] = pool_arr(amb_col_p, std::array<uint8_t, 4>{0, 0, 0, 0});
    for (int i = 0; i < 8; ++i) {
      in.tex_gen[i] = 0xFFFF;
    }
    for (size_t i = 0; i < d.texgens.size(); ++i) {
      in.tex_gen[i] = pool(tex_gen_p, d.texgens[i]);
    }
    for (int i = 0; i < 10; ++i) {
      in.tex_mtx[i] = 0xFFFF;
    }
    for (size_t i = 0; i < d.tex_mtxs.size() && i < 10; ++i) {
      in.tex_mtx[i] = pool_arr(tex_mtx_p, d.tex_mtxs[i]);
    }
    for (int i = 0; i < 8; ++i) {
      in.tex_no[i] = 0xFFFF;
    }
    for (size_t i = 0; i < d.tex_no.size(); ++i) {
      if (d.tex_no[i] >= 0) {
        in.tex_no[i] = pool_arr(
            tex_no_p,
            std::array<uint16_t, 1>{static_cast<uint16_t>(d.tex_no[i])});
      }
    }
    in.k_col[0] = pool_arr(k_col_p, d.k0);
    in.k_col[1] = pool_arr(k_col_p, d.k1);
    in.k_col[2] = pool_arr(k_col_p, d.k2);
    in.k_col[3] = pool_arr(k_col_p, d.k3);
    for (int i = 0; i < 16; ++i) {
      in.ksel[i] = i < static_cast<int>(d.ksel.size()) ? d.ksel[i][0] : 0x0C;
      in.kasel[i] = i < static_cast<int>(d.ksel.size()) ? d.ksel[i][1] : 0x1C;
      in.order[i] = in.stage[i] = in.swap[i] = 0xFFFF;
    }
    for (size_t i = 0; i < d.stages.size(); ++i) {
      in.order[i] = pool(order_p, d.orders[i]);
      in.stage[i] = pool(stage_p, d.stages[i]);
      in.swap[i] =
          pool_arr(swap_mode_p, std::array<uint8_t, 4>{0, 0, 0xFF, 0xFF});
    }
    in.tev_col[0] = pool_arr(tev_col_p, d.c0);
    in.tev_col[1] = pool_arr(tev_col_p, d.c1);
    in.tev_col[2] = pool_arr(tev_col_p, d.c2);
    in.tev_col[3] = pool_arr(tev_col_p, std::array<int16_t, 4>{0, 0, 0, 0});
    for (int i = 0; i < 4; ++i) {
      in.swap_tbl[i] = pool_arr(swap_tbl_p, std::array<uint8_t, 4>{0, 1, 2, 3});
    }
    in.alpha = pool_arr(alpha_p, d.alpha_comp);
    in.blend = pool_arr(blend_p, d.blend);
    in.nbt = pool_arr(
        nbt_p, std::array<uint8_t, 16>{0, 0xFF, 0xFF, 0xFF, 0x3F, 0x80, 0, 0,
                                       0x3F, 0x80, 0, 0, 0x3F, 0x80, 0, 0});
    inits.push_back(in);
  }

  auto mark = [&](int i) {
    w.align(4);
    w.put32(offs + i * 4, static_cast<uint32_t>(s.rel()));
  };

  mark(0);
  for (const auto& in : inits) {
    w.u8(in.mode);
    w.u8(in.cull);
    w.u8(in.chan_num);
    w.u8(in.tex_gen_num);
    w.u8(in.stage_num);
    w.u8(in.z_comp);
    w.u8(in.z_mode);
    w.u8(in.dither);
    for (auto v : in.mat_col) {
      w.u16(v);
    }
    for (auto v : in.chan) {
      w.u16(v);
    }
    for (auto v : in.amb) {
      w.u16(v);
    }
    for (int i = 0; i < 8; ++i) {
      w.u16(0xFFFF);  // light infos
    }
    for (auto v : in.tex_gen) {
      w.u16(v);
    }
    for (int i = 0; i < 8; ++i) {
      w.u16(0xFFFF);  // post tex gens
    }
    for (auto v : in.tex_mtx) {
      w.u16(v);
    }
    for (int i = 0; i < 20; ++i) {
      w.u16(0xFFFF);  // post tex mtx
    }
    for (auto v : in.tex_no) {
      w.u16(v);
    }
    for (auto v : in.k_col) {
      w.u16(v);
    }
    w.bytes(in.ksel, 16);
    w.bytes(in.kasel, 16);
    for (auto v : in.order) {
      w.u16(v);
    }
    for (auto v : in.tev_col) {
      w.u16(v);
    }
    for (auto v : in.stage) {
      w.u16(v);
    }
    for (auto v : in.swap) {
      w.u16(v);
    }
    for (auto v : in.swap_tbl) {
      w.u16(v);
    }
    for (int i = 0; i < 12; ++i) {
      w.u16(0xFFFF);
    }
    w.u16(0xFFFF);  // fog
    w.u16(in.alpha);
    w.u16(in.blend);
    w.u16(in.nbt);
  }
  mark(1);
  for (size_t i = 0; i < inits.size(); ++i) {
    w.u16(static_cast<uint16_t>(i));
  }
  mark(2);
  std::vector<std::string> names;
  for (const auto& mat : m.materials) {
    names.push_back(mat.name);
  }
  write_names(w, names);
  // 3: indirect init data: none (offset 0 = no indirect texturing)
  mark(4);
  for (auto& c : cull_p) {
    w.u32(c[3]);
  }
  mark(5);
  for (auto& c : mat_col_p) {
    w.bytes(c.data(), 4);
  }
  mark(6);
  for (auto& c : chan_num_p) {
    w.u8(c[0]);
  }
  mark(7);
  for (auto& c : chan_p) {
    w.u8(c.enable);
    w.u8(c.mat_src);
    w.u8(c.lit_mask);
    w.u8(c.diffuse_fn);
    w.u8(c.attn_fn);
    w.u8(c.amb_src);
    w.u16(0xFFFF);
  }
  mark(8);
  for (auto& c : amb_col_p) {
    w.bytes(c.data(), 4);
  }
  // 9: light info: none
  mark(10);
  for (auto& c : tex_gen_num_p) {
    w.u8(c[0]);
  }
  mark(11);
  for (auto& t : tex_gen_p) {
    w.u8(t.type);
    w.u8(t.src);
    w.u8(t.mtx);
    w.u8(0xFF);
  }
  // 12: post tex gens: none
  if (!tex_mtx_p.empty()) {
    mark(13);
    for (const auto& m : tex_mtx_p) {
      // J3DTexMtxInfo: type, info, pad, center, scale, rotation, pad,
      // translate, effect matrix
      //
      // info 0x80: Maya texture SRT
      w.u8(1);
      w.u8(m[5] != 0 ? 0x80 : 0);
      w.u16(0xFFFF);
      w.f32(0.5f);
      w.f32(0.5f);
      w.f32(0.5f);
      w.f32(m[0]);
      w.f32(m[1]);
      w.s16(angle_s16(m[2]));
      w.u16(0xFFFF);
      w.f32(m[3]);
      w.f32(m[4]);
      for (int k = 0; k < 16; ++k) {
        w.f32((k % 5) == 0 ? 1.0f : 0.0f);
      }
    }
  }
  mark(15);
  for (auto& t : tex_no_p) {
    w.u16(t[0]);
  }
  mark(16);
  for (auto& o : order_p) {
    w.u8(o.coord);
    w.u8(o.map);
    w.u8(o.chan);
    w.u8(0xFF);
  }
  mark(17);
  for (auto& c : tev_col_p) {
    for (auto v : c) {
      w.s16(v);
    }
  }
  mark(18);
  for (auto& c : k_col_p) {
    w.bytes(c.data(), 4);
  }
  mark(19);
  for (auto& c : stage_num_p) {
    w.u8(c[0]);
  }
  mark(20);
  for (auto& st : stage_p) {
    w.u8(0xFF);
    w.bytes(st.c.data(), 9);
    w.bytes(st.al.data(), 9);
    w.u8(0xFF);
  }
  mark(21);
  for (auto& c : swap_mode_p) {
    w.bytes(c.data(), 4);
  }
  mark(22);
  for (auto& c : swap_tbl_p) {
    w.bytes(c.data(), 4);
  }
  // 23: fog: none
  mark(24);
  for (auto& c : alpha_p) {
    w.bytes(c.data(), 8);
  }
  mark(25);
  for (auto& c : blend_p) {
    w.bytes(c.data(), 4);
  }
  mark(26);
  for (auto& c : z_mode_p) {
    w.bytes(c.data(), 4);
  }
  mark(27);
  for (auto& c : z_comp_p) {
    w.u8(c[0]);
  }
  mark(28);
  for (auto& c : dither_p) {
    w.u8(c[0]);
  }
  mark(29);
  for (auto& c : nbt_p) {
    w.bytes(c.data(), 16);
  }
  s.end();
}

// Writes TEX1: a BTI header per texture, the names, then the image data.
void write_tex1(Writer& w, const Model& m) {
  Section s(w, "TEX1");
  w.u16(static_cast<uint16_t>(m.textures.size()));
  w.u16(0xFFFF);
  const size_t offs = w.pos();
  w.u32(0);
  w.u32(0);
  w.align(32);
  w.put32(offs, static_cast<uint32_t>(s.rel()));
  const size_t hdr_start = w.pos();
  for (size_t i = 0; i < m.textures.size(); ++i) {
    w.zeros(0x20);
  }
  w.put32(offs + 4, static_cast<uint32_t>(s.rel()));
  std::vector<std::string> names;
  for (const auto& t : m.textures) {
    names.push_back(t.name);
  }
  write_names(w, names);
  for (size_t i = 0; i < m.textures.size(); ++i) {
    w.align(32);
    const auto& t = m.textures[i];
    const size_t h = hdr_start + i * 0x20;
    const size_t data_off = w.pos() - h;
    w.bytes(t.data.data(), t.data.size());
    Writer hw;
    hw.u8(t.format);
    hw.u8(t.alpha ? 1 : 0);
    hw.u16(t.width);
    hw.u16(t.height);
    hw.u8(t.wrap_s);
    hw.u8(t.wrap_t);
    hw.u8(0);
    hw.u8(0);  // palette format
    hw.u16(0);
    hw.u32(0);
    hw.u8(0);  // mipmaps off
    hw.u8(0);
    hw.u8(0);
    hw.u8(0);
    hw.u8(1);  // min filter linear
    hw.u8(1);  // mag filter linear
    hw.u8(0);
    hw.u8(0);
    hw.u8(1);  // image count
    hw.u8(0);
    hw.u16(0);
    hw.u32(static_cast<uint32_t>(data_off));
    std::memcpy(&w.buf_[h], hw.buf_.data(), 0x20);
  }
  s.end();
}

}  // namespace

Bytes write_bmd(const Model& m) {
  if (m.joints.empty()) {
    throw FormatError("model has no joints");
  }
  Writer w;
  w.str("J3D2bmd3");
  w.u32(0);
  w.u32(8);
  w.str("SVR3");
  for (int i = 0; i < 12; ++i) {
    w.u8(0xFF);
  }

  VtxArrays arrays = build_arrays(m);

  // joint bounds: all zero (nothing fills them in)
  std::vector<std::array<float, 6>> bounds(m.joints.size(), {0, 0, 0, 0, 0, 0});

  // SHP1 decides the packet count INF1 records, so build it first into a
  // scratch writer.
  Writer shp;
  uint32_t packet_count = 0;
  write_shp1(shp, m, arrays, packet_count);

  write_inf1(w, m, packet_count, static_cast<uint32_t>(arrays.pos.size()));
  write_vtx1(w, arrays);
  write_evp1(w, m);
  write_drw1(w, m);
  write_jnt1(w, m, bounds);
  w.bytes(shp.buf_.data(), shp.buf_.size());
  write_mat3(w, m);
  write_tex1(w, m);
  w.put32(8, static_cast<uint32_t>(w.buf_.size()));
  return std::move(w.buf_);
}

Bytes write_bti(const Texture& t) {
  Writer w;
  w.u8(t.format);
  w.u8(t.alpha ? 1 : 0);
  w.u16(t.width);
  w.u16(t.height);
  w.u8(t.wrap_s);
  w.u8(t.wrap_t);
  w.u8(0);
  w.u8(0);
  w.u16(0);
  w.u32(0);
  w.u8(0);
  w.u8(0);
  w.u8(0);
  w.u8(0);
  w.u8(1);
  w.u8(1);
  w.u8(0);
  w.u8(0);
  w.u8(1);
  w.u8(0);
  w.u16(0);
  w.u32(0x20);  // image right after the header
  w.bytes(t.data.data(), t.data.size());
  return std::move(w.buf_);
}

// ---------------- BCK ----------------

Bytes write_bck(const Anim& a) {
  // rotation scale: pick the smallest shift that keeps every key in s16 range
  float max_rot = 0;
  for (const auto& j : a.joints) {
    for (const auto& t : j.rot) {
      for (float r : t) {
        max_rot = std::max(max_rot, std::fabs(r));
      }
    }
  }
  uint8_t shift = 0;
  while (max_rot * 32768.0f / kPi / static_cast<float>(1 << shift) > 32000.0f &&
         shift < 15) {
    ++shift;
  }
  const float rot_scale = 32768.0f / kPi / static_cast<float>(1 << shift);

  std::vector<float> scales, trans;
  std::vector<int16_t> rots;
  struct Ref {
    uint16_t count, index, tangent;
  };
  // Keyframe reduction: keep only the frames needed so J3D's Hermite
  // interpolation (tangents = slope per frame, from the dense curve) reproduces
  // the per-frame samples within `tol`.
  auto reduce = [](const std::vector<float>& v, float tol) {
    const size_t n = v.size();
    std::vector<float> slope(n);
    for (size_t i = 0; i < n; ++i) {
      const float prev = v[i > 0 ? i - 1 : i], next = v[i + 1 < n ? i + 1 : i];
      slope[i] = (i > 0 && i + 1 < n) ? (next - prev) * 0.5f : (next - prev);
    }
    std::vector<char> keep(n, 0);
    keep[0] = keep[n - 1] = 1;
    auto herm = [&](size_t a, size_t b, size_t t) {
      const float dt = static_cast<float>(b - a), x = static_cast<float>(t - a),
                  u = x / dt, c = u - 1.0f;
      const float d = (3.0f - 2.0f * u) * u * u;
      return (1.0f - d) * v[a] + d * v[b] + c * c * x * slope[a] +
             c * x * u * slope[b];
    };
    bool changed = true;
    while (changed) {
      changed = false;
      size_t a = 0;
      for (size_t b = 1; b < n; ++b) {
        if (!keep[b]) {
          continue;
        }
        float worst = 0;
        size_t at = 0;
        for (size_t t = a + 1; t < b; ++t) {
          const float e = std::fabs(herm(a, b, t) - v[t]);
          if (e > worst) {
            worst = e;
            at = t;
          }
        }
        if (worst > tol) {
          keep[at] = 1;
          changed = true;
        }
        a = b;
      }
    }
    std::vector<std::array<float, 3>> out;  // frame, value, tangent
    for (size_t i = 0; i < n; ++i) {
      if (keep[i]) {
        out.push_back({static_cast<float>(i), v[i], slope[i]});
      }
    }
    return out;
  };
  auto add_f = [&](std::vector<float>& tbl, const std::vector<float>& keys,
                   float tol) -> Ref {
    bool flat = true;
    for (float k : keys) {
      flat &= std::fabs(k - keys.front()) < 1.0e-5f;
    }
    if (flat || keys.size() == 1) {
      for (size_t i = 0; i < tbl.size(); ++i) {
        if (tbl[i] == keys.front()) {
          return {1, static_cast<uint16_t>(i), 0};
        }
      }
      tbl.push_back(keys.front());
      return {1, static_cast<uint16_t>(tbl.size() - 1), 0};
    }
    const auto kept = reduce(keys, tol);
    const uint16_t idx = static_cast<uint16_t>(tbl.size());
    for (const auto& k : kept) {
      tbl.push_back(k[0]);
      tbl.push_back(k[1]);
      tbl.push_back(k[2]);
    }
    if (tbl.size() > 0xFFFF) {
      throw FormatError("BCK table too large");
    }
    return {static_cast<uint16_t>(kept.size()), idx, 0};
  };
  auto add_r = [&](const std::vector<float>& keys_rad) -> Ref {
    std::vector<float> keys;
    for (float r : keys_rad) {
      keys.push_back(r * rot_scale);
    }
    bool flat = true;
    for (float k : keys) {
      flat &= std::fabs(k - keys.front()) < 0.5f;
    }
    if (flat || keys.size() == 1) {
      const int16_t v = static_cast<int16_t>(std::lround(keys.front()));
      for (size_t i = 0; i < rots.size(); ++i) {
        if (rots[i] == v) {
          return {1, static_cast<uint16_t>(i), 0};
        }
      }
      rots.push_back(v);
      return {1, static_cast<uint16_t>(rots.size() - 1), 0};
    }
    // 0.1 degree, in the table's units
    const auto kept = reduce(keys, 0.0017453f * rot_scale);
    const uint16_t idx = static_cast<uint16_t>(rots.size());
    for (const auto& k : kept) {
      rots.push_back(static_cast<int16_t>(k[0]));
      rots.push_back(static_cast<int16_t>(
          std::lround(std::clamp(k[1], -32768.0f, 32767.0f))));
      rots.push_back(static_cast<int16_t>(
          std::lround(std::clamp(k[2], -32768.0f, 32767.0f))));
    }
    if (rots.size() > 0xFFFF) {
      throw FormatError("BCK rotation table too large");
    }
    return {static_cast<uint16_t>(kept.size()), idx, 0};
  };

  std::vector<std::array<Ref, 9>> refs;
  for (const auto& j : a.joints) {
    std::array<Ref, 9> r;
    for (int ax = 0; ax < 3; ++ax) {
      r[ax * 3 + 0] = add_f(scales, j.scale[ax], 0.001f);
      r[ax * 3 + 1] = add_r(j.rot[ax]);
      r[ax * 3 + 2] = add_f(trans, j.trans[ax], 0.05f);
    }
    refs.push_back(r);
  }

  Writer w;
  w.str("J3D1bck1");
  w.u32(0);
  w.u32(1);
  w.str("SVR1");
  for (int i = 0; i < 12; ++i) {
    w.u8(0xFF);
  }
  Section s(w, "ANK1");
  w.u8(a.loop ? 2 : 0);
  w.u8(shift);
  w.u16(static_cast<uint16_t>(a.frame_count));
  w.u16(static_cast<uint16_t>(a.joints.size()));
  w.u16(static_cast<uint16_t>(scales.size()));
  w.u16(static_cast<uint16_t>(rots.size()));
  w.u16(static_cast<uint16_t>(trans.size()));
  const size_t offs = w.pos();
  for (int i = 0; i < 4; ++i) {
    w.u32(0);
  }
  w.align_j3d(32);
  w.put32(offs + 0, static_cast<uint32_t>(s.rel()));
  for (const auto& r : refs) {
    for (const auto& k : r) {
      w.u16(k.count);
      w.u16(k.index);
      w.u16(k.tangent);
    }
  }
  w.align_j3d(32);
  w.put32(offs + 4, static_cast<uint32_t>(s.rel()));
  for (float f : scales) {
    w.f32(f);
  }
  w.align_j3d(32);
  w.put32(offs + 8, static_cast<uint32_t>(s.rel()));
  for (int16_t v : rots) {
    w.s16(v);
  }
  w.align_j3d(32);
  w.put32(offs + 12, static_cast<uint32_t>(s.rel()));
  for (float f : trans) {
    w.f32(f);
  }
  s.end();
  w.put32(8, static_cast<uint32_t>(w.buf_.size()));
  return std::move(w.buf_);
}

namespace {

// A J3D animation track: key count, first index in its value table, tangent
// mode (always 0 here).
struct KeyRef {
  uint16_t count, index, tangent;
};

// One component's keys into an s16 table: a constant is one shared value, else
// (frame, value, tangent) per frame (these animations are a few frames long).
KeyRef color_keys(std::vector<int16_t>& tbl, const std::vector<float>& v) {
  auto q = [](float x) {
    return static_cast<int16_t>(std::lround(std::clamp(x, -1024.0f, 1023.0f)));
  };
  bool flat = true;
  for (float x : v) {
    flat &= std::fabs(x - v.front()) < 0.5f;
  }
  if (flat || v.size() == 1) {
    const int16_t c = q(v.front());
    for (size_t i = 0; i < tbl.size(); ++i) {
      if (tbl[i] == c) {
        return {1, static_cast<uint16_t>(i), 0};
      }
    }
    tbl.push_back(c);
    return {1, static_cast<uint16_t>(tbl.size() - 1), 0};
  }
  const uint16_t idx = static_cast<uint16_t>(tbl.size());
  const size_t n = v.size();
  for (size_t f = 0; f < n; ++f) {
    const float prev = v[f > 0 ? f - 1 : f], next = v[f + 1 < n ? f + 1 : f];
    const float slope =
        (f > 0 && f + 1 < n) ? (next - prev) * 0.5f : (next - prev);
    tbl.push_back(static_cast<int16_t>(f));
    tbl.push_back(q(v[f]));
    tbl.push_back(q(slope));
  }
  return {static_cast<uint16_t>(n), idx, 0};
}

// Writes a J3D animation file header with `magic`; the caller fills the file
// size in at offset 8 when done.
void write_header(Writer& w, const char* magic) {
  w.str(magic);
  w.u32(0);
  w.u32(1);
  w.str("SVR1");
  for (int i = 0; i < 12; ++i) {
    w.u8(0xFF);
  }
}

}  // namespace

Bytes write_brk(const ColorAnim& a) {
  std::array<std::vector<int16_t>, 4> vals;
  std::vector<std::array<KeyRef, 4>> refs;
  for (const auto& t : a.tracks) {
    std::array<KeyRef, 4> r;
    for (int c = 0; c < 4; ++c) {
      r[c] = color_keys(vals[c], t.rgba[c]);
    }
    refs.push_back(r);
  }
  Writer w;
  write_header(w, "J3D1brk1");
  Section s(w, "TRK1");
  w.u8(a.loop ? 2 : 0);
  w.u8(0);
  w.s16(static_cast<int16_t>(a.frame_count));
  w.u16(static_cast<uint16_t>(a.tracks.size()));  // C registers
  w.u16(0);                                       // K registers
  for (int c = 0; c < 4; ++c) {
    w.u16(static_cast<uint16_t>(vals[c].size()));
  }
  for (int c = 0; c < 4; ++c) {
    w.u16(0);
  }
  const size_t offs = w.pos();
  // tables, ids, names, CR CG CB CA, KR KG KB KA
  for (int i = 0; i < 14; ++i) {
    w.u32(0);
  }
  w.align_j3d(4);
  w.put32(offs + 0x00, static_cast<uint32_t>(s.rel()));
  for (size_t i = 0; i < refs.size(); ++i) {
    for (const auto& k : refs[i]) {
      w.u16(k.count);
      w.u16(k.index);
      w.u16(k.tangent);
    }
    w.u8(static_cast<uint8_t>(a.tracks[i].color_id));
    w.u8(0xFF);
    w.u8(0xFF);
    w.u8(0xFF);
  }
  w.align_j3d(4);
  w.put32(offs + 0x08, static_cast<uint32_t>(s.rel()));
  for (size_t i = 0; i < a.tracks.size(); ++i) {
    w.u16(static_cast<uint16_t>(i));
  }
  w.align_j3d(4);
  w.put32(offs + 0x10, static_cast<uint32_t>(s.rel()));
  std::vector<std::string> names;
  for (const auto& t : a.tracks) {
    names.push_back(t.material);
  }
  write_names(w, names);
  for (int c = 0; c < 4; ++c) {
    w.align_j3d(4);
    w.put32(offs + 0x18 + 4 * c, static_cast<uint32_t>(s.rel()));
    for (int16_t v : vals[c]) {
      w.s16(v);
    }
  }
  w.align_j3d(32);
  s.end();
  w.put32(8, static_cast<uint32_t>(w.buf_.size()));
  return std::move(w.buf_);
}

Bytes write_bpk(const ColorAnim& a) {
  std::array<std::vector<int16_t>, 4> vals;
  std::vector<std::array<KeyRef, 4>> refs;
  for (const auto& t : a.tracks) {
    std::array<KeyRef, 4> r;
    for (int c = 0; c < 4; ++c) {
      r[c] = color_keys(vals[c], t.rgba[c]);
    }
    refs.push_back(r);
  }
  Writer w;
  write_header(w, "J3D1bpk1");
  Section s(w, "PAK1");
  w.u8(a.loop ? 2 : 0);
  w.u8(0);
  w.u8(0);
  w.u8(0);
  w.s16(static_cast<int16_t>(a.frame_count));
  w.u16(static_cast<uint16_t>(a.tracks.size()));
  for (int c = 0; c < 4; ++c) {
    w.u16(static_cast<uint16_t>(vals[c].size()));
  }
  const size_t offs = w.pos();
  for (int i = 0; i < 7; ++i) {
    w.u32(0);  // table, ids, names, R G B A
  }
  w.align_j3d(4);
  w.put32(offs + 0x00, static_cast<uint32_t>(s.rel()));
  for (const auto& r : refs) {
    for (const auto& k : r) {
      w.u16(k.count);
      w.u16(k.index);
      w.u16(k.tangent);
    }
  }
  w.align_j3d(4);
  w.put32(offs + 0x04, static_cast<uint32_t>(s.rel()));
  for (size_t i = 0; i < a.tracks.size(); ++i) {
    w.u16(static_cast<uint16_t>(i));
  }
  w.align_j3d(4);
  w.put32(offs + 0x08, static_cast<uint32_t>(s.rel()));
  std::vector<std::string> names;
  for (const auto& t : a.tracks) {
    names.push_back(t.material);
  }
  write_names(w, names);
  for (int c = 0; c < 4; ++c) {
    w.align_j3d(4);
    w.put32(offs + 0x0C + 4 * c, static_cast<uint32_t>(s.rel()));
    for (int16_t v : vals[c]) {
      w.s16(v);
    }
  }
  w.align_j3d(32);
  s.end();
  w.put32(8, static_cast<uint32_t>(w.buf_.size()));
  return std::move(w.buf_);
}

// J3D1btp1 / TPT1 (J3DAnmTexPatternFullData): table of (frame count, value
// offset, texture slot) per material, u16 TEX1 indices, material IDs (filled in
// by searchUpdateMaterialID), material names.
Bytes write_btp(const TexPatternAnim& a) {
  std::vector<uint16_t> values;
  std::vector<uint16_t> offsets;
  for (const auto& t : a.tracks) {
    offsets.push_back(static_cast<uint16_t>(values.size()));
    values.insert(values.end(), t.texture.begin(), t.texture.end());
  }
  Writer w;
  write_header(w, "J3D1btp1");
  Section s(w, "TPT1");
  w.u8(a.loop ? 2 : 0);
  w.u8(0xFF);
  w.s16(static_cast<int16_t>(a.frame_count));
  w.u16(static_cast<uint16_t>(a.tracks.size()));
  w.u16(static_cast<uint16_t>(values.size()));
  const size_t offs = w.pos();  // 0x10
  for (int i = 0; i < 4; ++i) {
    w.u32(0);  // table, values, material IDs, names
  }
  w.align_j3d(4);
  w.put32(offs + 0x00, static_cast<uint32_t>(s.rel()));
  for (size_t i = 0; i < a.tracks.size(); ++i) {
    w.u16(static_cast<uint16_t>(a.tracks[i].texture.size()));
    w.u16(offsets[i]);
    w.u8(static_cast<uint8_t>(a.tracks[i].tex_map));
    w.u8(0xFF);
    w.u16(0xFFFF);
  }
  w.align_j3d(4);
  w.put32(offs + 0x04, static_cast<uint32_t>(s.rel()));
  for (uint16_t v : values) {
    w.u16(v);
  }
  w.align_j3d(4);
  w.put32(offs + 0x08, static_cast<uint32_t>(s.rel()));
  for (size_t i = 0; i < a.tracks.size(); ++i) {
    w.u16(static_cast<uint16_t>(i));
  }
  w.align_j3d(4);
  w.put32(offs + 0x0C, static_cast<uint32_t>(s.rel()));
  std::vector<std::string> names;
  for (const auto& t : a.tracks) {
    names.push_back(t.material);
  }
  write_names(w, names);
  w.align_j3d(32);
  s.end();
  w.put32(8, static_cast<uint32_t>(w.buf_.size()));
  return std::move(w.buf_);
}

Bytes write_btk(const TexSrtAnim& a) {
  float max_rot = 0;
  for (const auto& t : a.tracks) {
    for (float r : t.srt[2]) {
      max_rot = std::max(max_rot, std::fabs(r));
    }
  }
  uint8_t shift = 0;
  while (max_rot * 32768.0f / kPi / static_cast<float>(1 << shift) > 32000.0f &&
         shift < 15) {
    ++shift;
  }
  const float rot_scale = 32768.0f / kPi / static_cast<float>(1 << shift);

  std::vector<float> scales, trans;
  std::vector<int16_t> rots;
  auto slope_at = [](const std::vector<float>& v, size_t f) {
    const size_t n = v.size();
    const float prev = v[f > 0 ? f - 1 : f], next = v[f + 1 < n ? f + 1 : f];
    return (f > 0 && f + 1 < n) ? (next - prev) * 0.5f : (next - prev);
  };
  auto add_f = [&](std::vector<float>& tbl,
                   const std::vector<float>& v) -> KeyRef {
    bool flat = true;
    for (float x : v) {
      flat &= std::fabs(x - v.front()) < 1.0e-5f;
    }
    if (flat || v.size() == 1) {
      for (size_t i = 0; i < tbl.size(); ++i) {
        if (tbl[i] == v.front()) {
          return {1, static_cast<uint16_t>(i), 0};
        }
      }
      tbl.push_back(v.front());
      return {1, static_cast<uint16_t>(tbl.size() - 1), 0};
    }
    const uint16_t idx = static_cast<uint16_t>(tbl.size());
    for (size_t f = 0; f < v.size(); ++f) {
      tbl.push_back(static_cast<float>(f));
      tbl.push_back(v[f]);
      tbl.push_back(slope_at(v, f));
    }
    return {static_cast<uint16_t>(v.size()), idx, 0};
  };
  auto add_r = [&](const std::vector<float>& v_rad) -> KeyRef {
    std::vector<float> v;
    for (float r : v_rad) {
      v.push_back(r * rot_scale);
    }
    auto q = [](float x) {
      return static_cast<int16_t>(
          std::lround(std::clamp(x, -32768.0f, 32767.0f)));
    };
    bool flat = true;
    for (float x : v) {
      flat &= std::fabs(x - v.front()) < 0.5f;
    }
    if (flat || v.size() == 1) {
      const int16_t c = q(v.front());
      for (size_t i = 0; i < rots.size(); ++i) {
        if (rots[i] == c) {
          return {1, static_cast<uint16_t>(i), 0};
        }
      }
      rots.push_back(c);
      return {1, static_cast<uint16_t>(rots.size() - 1), 0};
    }
    const uint16_t idx = static_cast<uint16_t>(rots.size());
    for (size_t f = 0; f < v.size(); ++f) {
      rots.push_back(static_cast<int16_t>(f));
      rots.push_back(q(v[f]));
      rots.push_back(q(slope_at(v, f)));
    }
    return {static_cast<uint16_t>(v.size()), idx, 0};
  };
  const std::vector<float> one{1.0f}, zero{0.0f};
  // per track: U (s r t), V (s r t), W (s r t)
  std::vector<std::array<KeyRef, 9>> refs;
  for (const auto& t : a.tracks) {
    refs.push_back({add_f(scales, t.srt[0]), add_r(zero),
                    add_f(trans, t.srt[3]), add_f(scales, t.srt[1]),
                    add_r(zero), add_f(trans, t.srt[4]), add_f(scales, one),
                    add_r(t.srt[2]), add_f(trans, zero)});
  }

  Writer w;
  write_header(w, "J3D1btk1");
  Section s(w, "TTK1");
  w.u8(a.loop ? 2 : 0);
  w.u8(shift);
  w.s16(static_cast<int16_t>(a.frame_count));
  w.u16(static_cast<uint16_t>(a.tracks.size() * 3));
  w.u16(static_cast<uint16_t>(scales.size()));
  w.u16(static_cast<uint16_t>(rots.size()));
  w.u16(static_cast<uint16_t>(trans.size()));
  const size_t offs = w.pos();  // 0x14
  // table, matIDs, names, texMtxIDs, centers, S, R, T
  for (int i = 0; i < 8; ++i) {
    w.u32(0);
  }
  for (int i = 0; i < 4; ++i) {
    w.u16(0);  // 0x34..0x3A
  }
  // 0x3C..0x58: post-texgen tables (none)
  for (int i = 0; i < 8; ++i) {
    w.u32(0);
  }
  w.u32(0);  // 0x5C: calc type (basic)
  w.align_j3d(4);
  w.put32(offs + 0x00, static_cast<uint32_t>(s.rel()));
  for (const auto& r : refs) {
    for (const auto& k : r) {
      w.u16(k.count);
      w.u16(k.index);
      w.u16(k.tangent);
    }
  }
  w.align_j3d(4);
  w.put32(offs + 0x04, static_cast<uint32_t>(s.rel()));
  for (size_t i = 0; i < a.tracks.size(); ++i) {
    w.u16(static_cast<uint16_t>(i));
  }
  w.align_j3d(4);
  w.put32(offs + 0x08, static_cast<uint32_t>(s.rel()));
  std::vector<std::string> names;
  for (const auto& t : a.tracks) {
    names.push_back(t.material);
  }
  write_names(w, names);
  w.align_j3d(4);
  w.put32(offs + 0x0C, static_cast<uint32_t>(s.rel()));
  for (const auto& t : a.tracks) {
    w.u8(static_cast<uint8_t>(t.tex_mtx));
  }
  w.align_j3d(4);
  w.put32(offs + 0x10, static_cast<uint32_t>(s.rel()));
  for (size_t i = 0; i < a.tracks.size(); ++i) {
    w.f32(0.5f);
    w.f32(0.5f);
    w.f32(0.5f);
  }
  w.align_j3d(4);
  w.put32(offs + 0x14, static_cast<uint32_t>(s.rel()));
  for (float f : scales) {
    w.f32(f);
  }
  w.align_j3d(4);
  w.put32(offs + 0x18, static_cast<uint32_t>(s.rel()));
  for (int16_t v : rots) {
    w.s16(v);
  }
  w.align_j3d(4);
  w.put32(offs + 0x1C, static_cast<uint32_t>(s.rel()));
  for (float f : trans) {
    w.f32(f);
  }
  w.align_j3d(32);
  s.end();
  w.put32(8, static_cast<uint32_t>(w.buf_.size()));
  return std::move(w.buf_);
}

}  // namespace hd::j3d
