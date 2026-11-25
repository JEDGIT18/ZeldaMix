// Matrix math and bind-pose skinning: see skin.hpp.
#include "hd/skin.hpp"

#include <cmath>
#include <utility>
#include <vector>

namespace hd {

Mtx34 mtx_identity() { return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}; }

Mtx34 mtx_mul(const Mtx34& a, const Mtx34& b) {
  Mtx34 r{};
  for (int i = 0; i < 3; ++i) {
    for (int j = 0; j < 4; ++j) {
      float v = a[i * 4 + 0] * b[0 * 4 + j] + a[i * 4 + 1] * b[1 * 4 + j] +
                a[i * 4 + 2] * b[2 * 4 + j];
      if (j == 3) {
        v += a[i * 4 + 3];
      }
      r[i * 4 + j] = v;
    }
  }
  return r;
}

Mtx34 mtx_inverse(const Mtx34& m) {
  // General 3x3 inverse plus translation.
  const float a = m[0], b = m[1], c = m[2], d = m[4], e = m[5], f = m[6],
              g = m[8], h = m[9], i = m[10];
  const float co_a = e * i - f * h, co_b = -(d * i - f * g),
              co_c = d * h - e * g;
  const float det = a * co_a + b * co_b + c * co_c;
  const float inv = det != 0 ? 1.0f / det : 0.0f;
  Mtx34 r{};
  r[0] = co_a * inv;
  r[1] = -(b * i - c * h) * inv;
  r[2] = (b * f - c * e) * inv;
  r[4] = co_b * inv;
  r[5] = (a * i - c * g) * inv;
  r[6] = -(a * f - c * d) * inv;
  r[8] = co_c * inv;
  r[9] = -(a * h - b * g) * inv;
  r[10] = (a * e - b * d) * inv;
  for (int row = 0; row < 3; ++row) {
    r[row * 4 + 3] = -(r[row * 4 + 0] * m[3] + r[row * 4 + 1] * m[7] +
                       r[row * 4 + 2] * m[11]);
  }
  return r;
}

Mtx34 mtx_srt_euler_xyz(const std::array<float, 3>& s,
                        const std::array<float, 3>& r,
                        const std::array<float, 3>& t) {
  const float cx = std::cos(r[0]), sx = std::sin(r[0]);
  const float cy = std::cos(r[1]), sy = std::sin(r[1]);
  const float cz = std::cos(r[2]), sz = std::sin(r[2]);
  // R = Rz * Ry * Rx (X applied first), the order J3D and BFRES use.
  const float m00 = cy * cz, m01 = sx * sy * cz - cx * sz,
              m02 = cx * sy * cz + sx * sz;
  const float m10 = cy * sz, m11 = sx * sy * sz + cx * cz,
              m12 = cx * sy * sz - sx * cz;
  const float m20 = -sy, m21 = sx * cy, m22 = cx * cy;
  return {m00 * s[0], m01 * s[1], m02 * s[2], t[0],
          m10 * s[0], m11 * s[1], m12 * s[2], t[1],
          m20 * s[0], m21 * s[1], m22 * s[2], t[2]};
}

std::array<float, 3> mtx_apply(const Mtx34& m, const std::array<float, 3>& p) {
  return {m[0] * p[0] + m[1] * p[1] + m[2] * p[2] + m[3],
          m[4] * p[0] + m[5] * p[1] + m[6] * p[2] + m[7],
          m[8] * p[0] + m[9] * p[1] + m[10] * p[2] + m[11]};
}

std::array<float, 3> mtx_apply_dir(const Mtx34& m,
                                   const std::array<float, 3>& d) {
  return {m[0] * d[0] + m[1] * d[1] + m[2] * d[2],
          m[4] * d[0] + m[5] * d[1] + m[6] * d[2],
          m[8] * d[0] + m[9] * d[1] + m[10] * d[2]};
}

std::vector<Mtx34> bone_world_matrices(const bfres::Skeleton& s) {
  std::vector<Mtx34> w(s.bones.size(), mtx_identity());
  for (size_t i = 0; i < s.bones.size(); ++i) {
    const auto& b = s.bones[i];
    const Mtx34 local =
        mtx_srt_euler_xyz(b.scale, {b.rot[0], b.rot[1], b.rot[2]}, b.trans);
    w[i] = b.parent >= 0 ? mtx_mul(w[static_cast<size_t>(b.parent)], local)
                         : local;
  }
  return w;
}

// Returns `v` scaled to length 1; a near-zero vector is returned as it is.
static std::array<float, 3> normalize(std::array<float, 3> v) {
  const float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
  if (l > 1.0e-8f) {
    for (float& x : v) {
      x /= l;
    }
  }
  return v;
}

std::vector<SkinnedShape> skin_bind_pose(const bfres::Model& m) {
  const auto world = bone_world_matrices(m.skeleton);
  const auto& m2b = m.skeleton.matrix_to_bone;
  std::vector<SkinnedShape> out;
  for (const auto& sh : m.shapes) {
    const auto& vb = m.vertex_buffers.at(sh.vertex_buffer);
    SkinnedShape s;
    s.name = sh.name;
    s.material = sh.material;
    s.skin_count = sh.skin_count;
    s.bone = sh.bone;
    const auto* p0 = vb.find("_p0");
    const auto* n0 = vb.find("_n0");
    const auto* c0 = vb.find("_c0");
    const auto* u0 = vb.find("_u0");
    const auto* i0 = vb.find("_i0");
    const auto* w0 = vb.find("_w0");
    if (!p0) {
      throw FormatError("shape " + sh.name + " has no positions");
    }
    for (uint32_t vi = 0; vi < vb.count; ++vi) {
      float p[4] = {0, 0, 0, 1}, n[4] = {0, 1, 0, 0}, c[4] = {1, 1, 1, 1},
            u[4] = {0, 0, 0, 0};
      float idx[4] = {0, 0, 0, 0}, wt[4] = {1, 0, 0, 0};
      vb.read(*p0, vi, p);
      if (n0) {
        vb.read(*n0, vi, n);
      }
      if (c0) {
        vb.read(*c0, vi, c);
      }
      if (u0) {
        vb.read(*u0, vi, u);
      }
      if (i0) {
        vb.read(*i0, vi, idx);
      }
      if (w0) {
        vb.read(*w0, vi, wt);
      }

      std::array<int, 4> joints{-1, -1, -1, -1};
      std::array<float, 4> weights{0, 0, 0, 0};
      std::array<float, 3> pos{p[0], p[1], p[2]}, nrm{n[0], n[1], n[2]};
      if (sh.skin_count == 0) {
        // Vertices are in the space of the shape's bone.
        joints[0] = static_cast<int>(sh.bone);
        weights[0] = 1;
        pos = mtx_apply(world.at(sh.bone), pos);
        nrm = normalize(mtx_apply_dir(world.at(sh.bone), nrm));
      } else if (sh.skin_count == 1) {
        // Rigid skinning: the index picks a matrix; vertices are in that bone's
        // space.
        const int bone = m2b.at(static_cast<size_t>(idx[0]));
        joints[0] = bone;
        weights[0] = 1;
        pos = mtx_apply(world.at(static_cast<size_t>(bone)), pos);
        nrm =
            normalize(mtx_apply_dir(world.at(static_cast<size_t>(bone)), nrm));
      } else {
        // Smooth skinning: vertices are already in model space.
        float sum = 0;
        for (uint32_t k = 0; k < sh.skin_count && k < 4; ++k) {
          joints[k] = m2b.at(static_cast<size_t>(idx[k]));
          weights[k] = wt[k];
          sum += wt[k];
        }
        if (sum > 0) {
          for (auto& x : weights) {
            x /= sum;
          }
        }
      }
      s.positions.push_back(pos);
      s.normals.push_back(normalize(nrm));
      s.colors.push_back({c[0], c[1], c[2], c[3]});
      s.uvs.push_back({u[0], u[1]});
      s.joints.push_back(joints);
      s.weights.push_back(weights);
    }
    if (!sh.lods.empty()) {
      const auto& mesh = sh.lods[0];
      if (mesh.primitive == 4) {
        for (uint32_t i : mesh.indices) {
          s.triangles.push_back(i + mesh.first_vertex);
        }
      } else if (mesh.primitive == 6) {
        for (size_t i = 2; i < mesh.indices.size(); ++i) {
          uint32_t a = mesh.indices[i - 2], b = mesh.indices[i - 1],
                   c = mesh.indices[i];
          if (a == b || b == c || a == c) {
            continue;
          }
          if (i & 1) {
            std::swap(a, b);
          }
          s.triangles.insert(s.triangles.end(), {a, b, c});
        }
      } else {
        throw FormatError("unsupported primitive type " +
                          std::to_string(mesh.primitive));
      }
    }
    out.push_back(std::move(s));
  }
  return out;
}

}  // namespace hd
