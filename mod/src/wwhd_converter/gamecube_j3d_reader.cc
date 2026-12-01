// GameCube RARC, J3D model and BTI readers: see gamecube_j3d_reader.h.
#include "wwhd_converter/gamecube_j3d_reader.h"

#include "wwhd_converter/yaz0_sarc.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace hd::gc {

// ---------------- RARC ----------------

std::vector<std::pair<std::string, Bytes>> RarcFiles(const Bytes& archive) {
  const Bytes data = MaybeYaz0(archive);
  const View v(data);
  if (!v.Magic(0, "RARC")) {
    throw FormatError("not a RARC archive");
  }
  const size_t info = 0x20;
  const size_t node_off = info + v.U32(info + 4);
  const size_t ent_off = info + v.U32(info + 0xC);
  const size_t str_off = info + v.U32(info + 0x14);
  const size_t data_base = 0x20 + static_cast<size_t>(v.U32(0x0C));
  std::vector<std::pair<std::string, Bytes>> out;
  std::vector<int> stack;  // nodes being walked (a guard against loops)
  auto walk = [&](auto&& self, uint32_t node,
                  const std::string& prefix) -> void {
    if (stack.size() > 32 || std::find(stack.begin(), stack.end(),
                                       static_cast<int>(node)) != stack.end()) {
      return;
    }
    stack.push_back(static_cast<int>(node));
    const size_t n = node_off + static_cast<size_t>(node) * 0x10;
    const uint16_t count = v.U16(n + 0xA);
    const uint32_t first = v.U32(n + 0xC);
    for (uint32_t i = first; i < first + count; ++i) {
      const size_t e = ent_off + static_cast<size_t>(i) * 0x14;
      const uint8_t flags = v.U8(e + 4);
      const std::string name = v.Cstr(str_off + v.U16(e + 6));
      const uint32_t off = v.U32(e + 8), size = v.U32(e + 0xC);
      if (flags & 0x02) {
        if (name == "." || name == "..") {
          continue;
        }
        self(self, off, prefix + name + "/");
      } else {
        const uint8_t* p = v.at(data_base + off, size);
        out.emplace_back(prefix + name, Bytes(p, p + size));
      }
    }
    stack.pop_back();
  };
  walk(walk, 0, v.Cstr(str_off + v.U32(node_off + 4)) + "/");
  return out;
}

// ---------------- J3D geometry ----------------

namespace {

// Returns the strings of the J3D name table at `off`.
std::vector<std::string> NameTable(const View& v, size_t off) {
  std::vector<std::string> out;
  const uint16_t n = v.U16(off);
  for (uint16_t i = 0; i < n; ++i) {
    out.push_back(
        v.Cstr(off + v.U16(off + 4 + static_cast<size_t>(i) * 4 + 2)));
  }
  return out;
}

// Returns `a` scaled to length 1; a near-zero vector is returned as it is.
std::array<float, 3> Normalize3(std::array<float, 3> a) {
  const float l = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
  if (l > 1.0e-8f) {
    for (float& x : a) {
      x /= l;
    }
  }
  return a;
}

}  // namespace

Model ReadModel(const Bytes& j3d) {
  const View v(j3d);
  if (!v.Magic(0, "J3D2")) {
    throw FormatError("not a J3D model");
  }
  std::map<std::string, size_t> chunk;
  for (size_t o = 0x20; o + 8 <= v.size();) {
    const std::string tag(reinterpret_cast<const char*>(v.at(o, 4)), 4);
    const uint32_t size = v.U32(o + 4);
    chunk[tag] = o;
    if (size == 0) {
      break;
    }
    o += size;
  }
  for (const char* need :
       {"INF1", "VTX1", "EVP1", "DRW1", "JNT1", "SHP1", "MAT3"}) {
    if (!chunk.count(need)) {
      throw FormatError(std::string("J3D model without ") + need);
    }
  }
  Model m;

  // joints: JNT1 SRT + INF1 hierarchy
  const size_t jo = chunk["JNT1"];
  const uint16_t nj = v.U16(jo + 8);
  const size_t jdata = jo + v.U32(jo + 0xC);
  const size_t jremap = jo + v.U32(jo + 0x10);
  m.joint_names = NameTable(v, jo + v.U32(jo + 0x14));
  std::vector<int> parent(nj, -1);
  const size_t io = chunk["INF1"];
  std::vector<std::pair<uint16_t, uint16_t>> hier;
  for (size_t h = io + v.U32(io + 0x14);; h += 4) {
    const uint16_t t = v.U16(h), val = v.U16(h + 2);
    if (t == 0) {
      break;
    }
    hier.emplace_back(t, val);
  }
  {
    std::vector<int> st{-1};
    int last = -1;
    for (const auto& [t, val] : hier) {
      if (t == 1) {
        st.push_back(last);
      } else if (t == 2) {
        st.pop_back();
      } else if (t == 0x10 && val < nj) {
        parent[val] = st.empty() ? -1 : st.back();
        last = val;
      }
      if (st.empty()) {
        st.push_back(-1);
      }
    }
  }
  std::vector<Mtx34> local(nj);
  for (uint16_t i = 0; i < nj; ++i) {
    const size_t j =
        jdata +
        static_cast<size_t>(v.U16(jremap + 2 * static_cast<size_t>(i))) * 0x40;
    const std::array<float, 3> s{v.F32(j + 4), v.F32(j + 8), v.F32(j + 0xC)};
    const float k = 3.14159265358979f / 32768.0f;
    const std::array<float, 3> r{v.S16(j + 0x10) * k, v.S16(j + 0x12) * k,
                                 v.S16(j + 0x14) * k};
    const std::array<float, 3> t{v.F32(j + 0x18), v.F32(j + 0x1C),
                                 v.F32(j + 0x20)};
    local[i] = MtxSrtEulerXyz(s, r, t);
  }
  m.bind_world.assign(nj, MtxIdentity());
  std::vector<int> done(nj, 0);
  auto world_of = [&](auto&& self, int i, int depth) -> Mtx34 {
    if (done[static_cast<size_t>(i)] || depth > 64) {
      return m.bind_world[static_cast<size_t>(i)];
    }
    const int p = parent[static_cast<size_t>(i)];
    m.bind_world[static_cast<size_t>(i)] =
        p >= 0 ? MtxMul(self(self, p, depth + 1), local[static_cast<size_t>(i)])
               : local[static_cast<size_t>(i)];
    done[static_cast<size_t>(i)] = 1;
    return m.bind_world[static_cast<size_t>(i)];
  };
  for (int i = 0; i < nj; ++i) {
    world_of(world_of, i, 0);
  }

  // draw matrices: DRW1 (rigid joint / envelope) + EVP1 envelopes
  const size_t dr = chunk["DRW1"];
  const uint16_t ndr = v.U16(dr + 8);
  const size_t dr_w = dr + v.U32(dr + 0xC), dr_i = dr + v.U32(dr + 0x10);
  const size_t ev = chunk["EVP1"];
  const uint16_t nev = v.U16(ev + 8);
  const size_t ev_cnt = ev + v.U32(ev + 0xC), ev_idx = ev + v.U32(ev + 0x10),
               ev_w = ev + v.U32(ev + 0x14);
  std::vector<std::vector<std::pair<int, float>>> envs(nev);
  for (uint16_t i = 0, k = 0; i < nev; ++i) {
    const uint8_t c = v.U8(ev_cnt + i);
    for (uint8_t q = 0; q < c; ++q, ++k) {
      envs[i].push_back({v.U16(ev_idx + 2 * static_cast<size_t>(k)),
                         v.F32(ev_w + 4 * static_cast<size_t>(k))});
    }
  }
  auto draw_joints = [&](uint16_t d) -> std::vector<std::pair<int, float>> {
    if (d >= ndr) {
      throw FormatError("J3D draw matrix out of range");
    }
    const uint16_t idx = v.U16(dr_i + 2 * static_cast<size_t>(d));
    if (v.U8(dr_w + d)) {
      if (idx >= nev) {
        throw FormatError("J3D envelope out of range");
      }
      return envs[idx];
    }
    return {{static_cast<int>(idx), 1.0f}};
  };

  // vertex arrays: VTX1
  const size_t vo = chunk["VTX1"];
  const size_t fmt_off = vo + v.U32(vo + 8);
  uint32_t arr[13];
  for (int i = 0; i < 13; ++i) {
    arr[i] = v.U32(vo + 0xC + 4 * static_cast<size_t>(i));
  }
  struct Fmt {
    uint32_t cnt = 0, type = 0;
    uint8_t frac = 0;
    bool on = false;
  };
  std::map<uint32_t, Fmt> fmts;
  for (size_t f = fmt_off;; f += 16) {
    const uint32_t attr = v.U32(f);
    if (attr == 0xFF) {
      break;
    }
    fmts[attr] = Fmt{v.U32(f + 4), v.U32(f + 8), v.U8(f + 12), true};
  }
  auto slot_of = [](uint32_t attr) -> int {
    if (attr == 9) {
      return 0;
    }
    if (attr == 0xA) {
      return 1;
    }
    if (attr == 0xB) {
      return 3;
    }
    if (attr == 0xC) {
      return 4;
    }
    if (attr >= 0xD && attr <= 0x14) {
      return 5 + static_cast<int>(attr - 0xD);
    }
    return -1;
  };
  auto read_vec = [&](uint32_t attr, uint32_t index, int comps, float* out) {
    const Fmt& f = fmts[attr];
    const int s = slot_of(attr);
    if (s < 0 || arr[s] == 0) {
      throw FormatError("J3D vertex array missing");
    }
    const size_t base = vo + arr[s];
    const size_t sz = f.type == 4 ? 4 : (f.type >= 2 ? 2 : 1);
    float scale = 1.0f / static_cast<float>(1u << f.frac);
    if (attr == 0xA) {
      scale =
          f.type == 1 ? 1.0f / 64.0f : (f.type == 3 ? 1.0f / 16384.0f : scale);
    }
    for (int c = 0; c < comps; ++c) {
      const size_t o =
          base + (static_cast<size_t>(index) * static_cast<size_t>(comps) +
                  static_cast<size_t>(c)) *
                     sz;
      switch (f.type) {
        case 0: out[c] = static_cast<float>(v.U8(o)) * scale; break;
        case 1:
          out[c] = static_cast<float>(static_cast<int8_t>(v.U8(o))) * scale;
          break;
        case 2: out[c] = static_cast<float>(v.U16(o)) * scale; break;
        case 3: out[c] = static_cast<float>(v.S16(o)) * scale; break;
        default: out[c] = v.F32(o); break;
      }
    }
  };
  auto read_color = [&](uint32_t attr, uint32_t index, float* out) {
    const Fmt& f = fmts[attr];
    const size_t base = vo + arr[slot_of(attr)];
    out[0] = out[1] = out[2] = out[3] = 1.0f;
    if (f.type == 5) {
      for (int c = 0; c < 4; ++c) {
        out[c] = v.U8(base + static_cast<size_t>(index) * 4 +
                      static_cast<size_t>(c)) /
                 255.0f;
      }
    } else if (f.type == 2) {
      for (int c = 0; c < 3; ++c) {
        out[c] = v.U8(base + static_cast<size_t>(index) * 3 +
                      static_cast<size_t>(c)) /
                 255.0f;
      }
    }
  };

  // materials: MAT3 names; which material each shape draws with: INF1 (0x11
  // material, 0x12 shape)
  const size_t mo = chunk["MAT3"];
  m.material_names = NameTable(v, mo + v.U32(mo + 0x14));
  std::map<uint16_t, int> shape_mat;
  {
    int cur = -1;
    for (const auto& [t, val] : hier) {
      if (t == 0x11) {
        cur = val;
      } else if (t == 0x12) {
        shape_mat[val] = cur;
      }
    }
  }

  // shapes: SHP1 packets (matrix groups + display lists)
  const size_t so = chunk["SHP1"];
  const uint16_t ns = v.U16(so + 8);
  const size_t shp_init = so + v.U32(so + 0xC),
               shp_desc = so + v.U32(so + 0x18),
               shp_mtx_t = so + v.U32(so + 0x1C),
               shp_dl = so + v.U32(so + 0x20),
               shp_mtx_i = so + v.U32(so + 0x24),
               shp_draw_i = so + v.U32(so + 0x28);
  for (uint16_t s = 0; s < ns; ++s) {
    const size_t e = shp_init + static_cast<size_t>(s) * 0x28;
    const uint16_t groups = v.U16(e + 2), desc_off = v.U16(e + 4),
                   mtx_idx = v.U16(e + 6), draw_idx = v.U16(e + 8);
    std::vector<std::pair<uint32_t, uint32_t>> desc;
    for (size_t q = shp_desc + desc_off;; q += 8) {
      const uint32_t a = v.U32(q), t = v.U32(q + 4);
      if (a == 0xFF) {
        break;
      }
      desc.emplace_back(a, t);
    }
    SkinnedShape out;
    out.name = "gc_shape" + std::to_string(s);
    out.material = static_cast<uint32_t>(
        std::max(0, shape_mat.count(s) ? shape_mat[s] : 0));
    uint16_t cur[10] = {};
    for (uint16_t g = 0; g < groups; ++g) {
      const size_t mi = shp_mtx_i + (static_cast<size_t>(mtx_idx) + g) * 8;
      const uint16_t use = v.U16(mi), mcount = v.U16(mi + 2);
      const uint32_t first = v.U32(mi + 4);
      if (mcount == 0) {
        cur[0] = use;
      }
      for (uint16_t c = 0; c < mcount && c < 10; ++c) {
        const uint16_t d =
            v.U16(shp_mtx_t + 2 * (static_cast<size_t>(first) + c));
        if (d != 0xFFFF) {
          cur[c] = d;
        }
      }
      const size_t di = shp_draw_i + (static_cast<size_t>(draw_idx) + g) * 8;
      const uint32_t size = v.U32(di), off = v.U32(di + 4);
      size_t p = shp_dl + off;
      const size_t end = p + size;
      while (p < end) {
        const uint8_t op = v.U8(p);
        if (op == 0) {
          ++p;
          continue;
        }
        const uint8_t prim = op & 0xF8;
        if (prim != 0x90 && prim != 0x98 && prim != 0xA0) {
          break;
        }
        const uint16_t n = v.U16(p + 1);
        p += 3;
        std::vector<uint32_t> ids;
        for (uint16_t k = 0; k < n; ++k) {
          std::map<uint32_t, uint32_t> vals;
          for (const auto& [a, t] : desc) {
            if (t == 1 || t == 2) {
              vals[a] = v.U8(p);
              p += 1;
            } else if (t == 3) {
              vals[a] = v.U16(p);
              p += 2;
            }
          }
          const uint16_t drw =
              vals.count(0) ? cur[std::min<uint32_t>(vals[0] / 3, 9)] : cur[0];
          auto js = draw_joints(drw);
          std::sort(js.begin(), js.end(),
                    [](auto& x, auto& y) { return x.second > y.second; });
          float pos[3] = {}, nrm[3] = {0, 1, 0}, uv[2] = {},
                col[4] = {1, 1, 1, 1};
          if (!vals.count(9)) {
            throw FormatError("J3D vertex without position");
          }
          read_vec(9, vals[9], fmts[9].cnt == 1 ? 3 : 2, pos);
          if (vals.count(0xA) && fmts[0xA].on) {
            read_vec(0xA, vals[0xA], 3, nrm);
          }
          if (vals.count(0xD) && fmts[0xD].on) {
            read_vec(0xD, vals[0xD], fmts[0xD].cnt == 1 ? 2 : 1, uv);
          }
          if (vals.count(0xB) && fmts[0xB].on) {
            read_color(0xB, vals[0xB], col);
          }
          std::array<float, 3> vtx_pos{pos[0], pos[1], pos[2]},
              vtx_nrm{nrm[0], nrm[1], nrm[2]};
          std::array<int, 4> vtx_joints{-1, -1, -1, -1};
          std::array<float, 4> vtx_weights{0, 0, 0, 0};
          if (js.size() == 1) {  // rigid: the joint's space -> model space
            const Mtx34& w = m.bind_world.at(static_cast<size_t>(js[0].first));
            vtx_pos = MtxApply(w, vtx_pos);
            vtx_nrm = MtxApplyDir(w, vtx_nrm);
            vtx_joints[0] = js[0].first;
            vtx_weights[0] = 1.0f;
          } else {  // weighted: model space already; up to 4 influences
            float sum = 0;
            for (size_t q = 0; q < js.size() && q < 4; ++q) {
              vtx_joints[q] = js[q].first;
              vtx_weights[q] = js[q].second;
              sum += vtx_weights[q];
            }
            for (float& x : vtx_weights) {
              x = sum > 0 ? x / sum : x;
            }
          }
          out.positions.push_back(vtx_pos);
          out.normals.push_back(Normalize3(vtx_nrm));
          out.colors.push_back({col[0], col[1], col[2], col[3]});
          out.uvs.push_back({uv[0], uv[1]});
          out.joints.push_back(vtx_joints);
          out.weights.push_back(vtx_weights);
          ids.push_back(static_cast<uint32_t>(out.positions.size() - 1));
        }
        // GX winding -> the converter's (BFRES) winding: the BMD writer turns
        // it back
        auto tri = [&](uint32_t a, uint32_t b, uint32_t c) {
          if (a == b || b == c || a == c) {
            return;
          }
          out.triangles.insert(out.triangles.end(), {a, c, b});
        };
        if (prim == 0x90) {
          for (size_t k = 0; k + 2 < ids.size(); k += 3) {
            tri(ids[k], ids[k + 1], ids[k + 2]);
          }
        } else if (prim == 0x98) {
          for (size_t k = 0; k + 2 < ids.size(); ++k) {
            if (k & 1) {
              tri(ids[k + 1], ids[k], ids[k + 2]);
            } else {
              tri(ids[k], ids[k + 1], ids[k + 2]);
            }
          }
        } else {
          for (size_t k = 1; k + 1 < ids.size(); ++k) {
            tri(ids[0], ids[k], ids[k + 1]);
          }
        }
      }
    }
    if (!out.joints.empty()) {
      out.bone = static_cast<uint32_t>(std::max(0, out.joints[0][0]));
    }
    out.skin_count = 4;
    m.shapes.push_back(std::move(out));
  }
  return m;
}

// ---------------- BTI ----------------

namespace {

// These expand a GX colour (RGB565, RGB5A3) into RGBA8 at `o`.
void Rgb565(uint16_t c, uint8_t* o) {
  o[0] = static_cast<uint8_t>(((c >> 11) & 31) * 255 / 31);
  o[1] = static_cast<uint8_t>(((c >> 5) & 63) * 255 / 63);
  o[2] = static_cast<uint8_t>((c & 31) * 255 / 31);
  o[3] = 255;
}

void Rgb5A3(uint16_t c, uint8_t* o) {
  if (c & 0x8000) {
    o[0] = static_cast<uint8_t>(((c >> 10) & 31) * 255 / 31);
    o[1] = static_cast<uint8_t>(((c >> 5) & 31) * 255 / 31);
    o[2] = static_cast<uint8_t>((c & 31) * 255 / 31);
    o[3] = 255;
  } else {
    o[0] = static_cast<uint8_t>(((c >> 8) & 15) * 17);
    o[1] = static_cast<uint8_t>(((c >> 4) & 15) * 17);
    o[2] = static_cast<uint8_t>((c & 15) * 17);
    o[3] = static_cast<uint8_t>(((c >> 12) & 7) * 255 / 7);
  }
}

// Expands palette entry `c` into RGBA8 at `o`. `fmt` is the BTI palette
// format: 0 IA8, 1 RGB565, anything else RGB5A3.
void PaletteColor(uint8_t fmt, uint16_t c, uint8_t* o) {
  if (fmt == 0) {  // IA8: alpha, intensity
    o[0] = o[1] = o[2] = static_cast<uint8_t>(c & 0xFF);
    o[3] = static_cast<uint8_t>(c >> 8);
  } else if (fmt == 1) {
    Rgb565(c, o);
  } else {
    Rgb5A3(c, o);
  }
}

}  // namespace

void DecodeBti(const Bytes& bti, uint32_t& w, uint32_t& h, Bytes& rgba) {
  const View v(bti);
  const uint8_t fmt = v.U8(0);
  w = v.U16(2);
  h = v.U16(4);
  const uint8_t pal_fmt = v.U8(9);
  const uint16_t pal_count = v.U16(0xA);
  const size_t pal_off = v.U32(0xC);
  const size_t img = v.U32(0x1C);
  rgba.assign(static_cast<size_t>(w) * h * 4, 0);
  auto pal = [&](uint32_t i, uint8_t* o) {
    if (i >= pal_count) {
      i = 0;
    }
    PaletteColor(pal_fmt, v.U16(pal_off + 2 * static_cast<size_t>(i)), o);
  };
  int bw = 8, bh = 4;
  switch (fmt) {
    // I4, C4, CMPR
    case 0:
    case 8:
    case 0xE:
      bw = 8;
      bh = 8;
      break;
    // I8, IA4, C8
    case 1:
    case 2:
    case 9:
      bw = 8;
      bh = 4;
      break;
    // IA8, RGB565, RGB5A3, RGBA8, C14X2
    default:
      bw = 4;
      bh = 4;
      break;
  }
  size_t p = img;
  for (uint32_t by = 0; by < h; by += static_cast<uint32_t>(bh)) {
    for (uint32_t bx = 0; bx < w; bx += static_cast<uint32_t>(bw)) {
      if (fmt == 6) {  // RGBA8: AR plane then GB plane
        uint8_t px[16][4];
        for (int i = 0; i < 16; ++i) {
          px[i][3] = v.U8(p + 2 * static_cast<size_t>(i));
          px[i][0] = v.U8(p + 2 * static_cast<size_t>(i) + 1);
          px[i][1] = v.U8(p + 32 + 2 * static_cast<size_t>(i));
          px[i][2] = v.U8(p + 32 + 2 * static_cast<size_t>(i) + 1);
        }
        p += 64;
        for (int i = 0; i < 16; ++i) {
          const uint32_t x = bx + static_cast<uint32_t>(i % 4),
                         y = by + static_cast<uint32_t>(i / 4);
          if (x < w && y < h) {
            std::memcpy(&rgba[(static_cast<size_t>(y) * w + x) * 4], px[i], 4);
          }
        }
        continue;
      }
      if (fmt == 0xE) {  // CMPR: four DXT1 sub-blocks
        for (int sb = 0; sb < 4; ++sb) {
          const uint16_t c0 = v.U16(p), c1 = v.U16(p + 2);
          const uint32_t bits = v.U32(p + 4);
          p += 8;
          uint8_t c[4][4];
          Rgb565(c0, c[0]);
          Rgb565(c1, c[1]);
          for (int k = 0; k < 3; ++k) {
            if (c0 > c1) {
              c[2][k] = static_cast<uint8_t>((2 * c[0][k] + c[1][k]) / 3);
              c[3][k] = static_cast<uint8_t>((c[0][k] + 2 * c[1][k]) / 3);
            } else {
              c[2][k] = static_cast<uint8_t>((c[0][k] + c[1][k]) / 2);
              c[3][k] = 0;
            }
          }
          c[2][3] = 255;
          c[3][3] = c0 > c1 ? 255 : 0;
          for (int i = 0; i < 16; ++i) {
            const uint32_t x = bx + static_cast<uint32_t>((sb & 1) * 4 + i % 4),
                           y = by +
                               static_cast<uint32_t>((sb >> 1) * 4 + i / 4);
            const int sel = static_cast<int>((bits >> (30 - 2 * i)) & 3);
            if (x < w && y < h) {
              std::memcpy(&rgba[(static_cast<size_t>(y) * w + x) * 4], c[sel],
                          4);
            }
          }
        }
        continue;
      }
      for (int ty = 0; ty < bh; ++ty) {
        for (int tx = 0; tx < bw; ++tx) {
          uint8_t o[4] = {0, 0, 0, 255};
          const int i = ty * bw + tx;
          switch (fmt) {
            case 0: {  // I4
              const uint8_t b = v.U8(p + static_cast<size_t>(i / 2));
              o[0] = o[1] = o[2] = o[3] =
                  static_cast<uint8_t>(((i & 1) ? (b & 15) : (b >> 4)) * 17);
              break;
            }
            // I8
            case 1:
              o[0] = o[1] = o[2] = o[3] = v.U8(p + static_cast<size_t>(i));
              break;
            case 2: {  // IA4
              const uint8_t b = v.U8(p + static_cast<size_t>(i));
              o[0] = o[1] = o[2] = static_cast<uint8_t>((b & 15) * 17);
              o[3] = static_cast<uint8_t>((b >> 4) * 17);
              break;
            }
            // IA8
            case 3:
              o[3] = v.U8(p + 2 * static_cast<size_t>(i));
              o[0] = o[1] = o[2] = v.U8(p + 2 * static_cast<size_t>(i) + 1);
              break;
            case 4: Rgb565(v.U16(p + 2 * static_cast<size_t>(i)), o); break;
            case 5: Rgb5A3(v.U16(p + 2 * static_cast<size_t>(i)), o); break;
            case 8: {  // C4
              const uint8_t b = v.U8(p + static_cast<size_t>(i / 2));
              pal((i & 1) ? (b & 15) : (b >> 4), o);
              break;
            }
            // C8
            case 9: pal(v.U8(p + static_cast<size_t>(i)), o); break;
            // C14X2
            case 10:
              pal(v.U16(p + 2 * static_cast<size_t>(i)) & 0x3FFF, o);
              break;
            default:
              throw FormatError("unsupported GameCube texture format " +
                                std::to_string(fmt));
          }
          const uint32_t x = bx + static_cast<uint32_t>(tx),
                         y = by + static_cast<uint32_t>(ty);
          if (x < w && y < h) {
            std::memcpy(&rgba[(static_cast<size_t>(y) * w + x) * 4], o, 4);
          }
        }
      }
      // 4-bit units
      const size_t bpp4 = (fmt == 0 || fmt == 8)               ? 1
                          : (fmt == 1 || fmt == 2 || fmt == 9) ? 2
                                                               : 4;
      p += static_cast<size_t>(bw) * static_cast<size_t>(bh) * bpp4 / 2;
    }
  }
}

}  // namespace hd::gc
