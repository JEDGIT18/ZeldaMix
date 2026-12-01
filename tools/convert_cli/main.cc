// zm_convert: dev harness for the HD asset converter in mod/src/wwhd_converter.
//
//   zm_convert textures <file.bfres> <outdir>        decode every texture to
//                                                    PNG
//   zm_convert model <file.bfres> <model> <out.obj>  dump a model in bind pose
//                                                    as OBJ
//   zm_convert anims <file.bfres>                    list skeletal animations
//   zm_convert anim <file.bfres> <name>              one animation's bones
//                                                    (base SRT, curve values
//                                                    at frame 0)
//   zm_convert params <file.bfres> <model>           a model's materials:
//                                                    textures, render mode,
//                                                    shader params
//   zm_convert skel <file.bfres> <model>             a model's bones (index,
//                                                    parent, matrices, bind
//                                                    TRS)
//   zm_convert convert <wwhd-game-dir> <outdir>      run the full first-launch
//                                                    conversion
//   zm_convert bflim <file.bflim> <out.png> [pitch]   decode a Wii U layout
//                                                     texture
//   zm_convert icons <wwhd-game-dir> <outdir>        only the WW item ring
//                                                    icons (outdir/icons/*.bti)
//   zm_convert matanims <file.bfres> [filter]        material (shader param /
//                                                    texture SRT) anims,
//                                                    sampled

#include "wwhd_converter/bflim_texture.h"
#include "wwhd_converter/yaz0_sarc.h"
#include "wwhd_converter/bfres_reader.h"
#include "wwhd_converter/convert.h"
#include "wwhd_converter/gx2_texture.h"
#include "wwhd_converter/item_icons.h"
#include "wwhd_converter/skinning.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>  // NOLINT(build/c++17): STYLE.md exception 7
#include <string>

// png.cc: writes an RGBA8 image as a PNG file; false when it cannot be opened.
bool WritePngRgba(const std::string& path, const uint8_t* rgba, uint32_t w,
                  uint32_t h);

namespace {

// Each cmd_ function runs one command of the list above and returns the exit
// code.
//
// Decodes every BCn texture of a BFRES to <outdir>/<name>.png and prints its
// size and GX2 layout; other formats are listed as skipped.
int CmdTextures(const std::string& path, const std::string& outdir) {
  hd::bfres::File f(hd::ReadWholeFile(path));
  std::filesystem::create_directories(outdir);
  for (const auto& name : f.TextureNames()) {
    try {
      auto t = f.texture(name);
      const auto& s = t.surface;
      if (!hd::Gx2IsBcn(s.format)) {
        std::printf("%-24s skip (format 0x%X)\n", name.c_str(), s.format);
        continue;
      }
      auto lin = hd::Gx2Untile(s);
      auto rgba = hd::BcnDecodeRgba8(lin, s.format, s.width, s.height);
      WritePngRgba(outdir + "/" + name + ".png", rgba.data(), s.width,
                   s.height);
      std::printf("%-24s %4ux%-4u fmt=%03X tile=%u swz=%X pitch=%u\n",
                  name.c_str(), s.width, s.height, s.format, s.tile_mode,
                  s.swizzle, s.pitch);
    } catch (const std::exception& e) {
      std::printf("%-24s ERROR %s\n", name.c_str(), e.what());
    }
  }
  return 0;
}

// Writes a model in bind pose to an OBJ file (positions and faces) and prints
// its shapes, their vertex attributes and the materials' textures. Returns 1
// when the OBJ file cannot be opened.
int CmdModel(const std::string& path, const std::string& model,
             const std::string& out) {
  hd::bfres::File f(hd::ReadWholeFile(path));
  auto m = f.model(model);
  auto posed = hd::SkinBindPose(m);
  std::FILE* o = std::fopen(out.c_str(), "w");
  if (!o) {
    return 1;
  }
  size_t base = 1;
  for (const auto& sh : posed) {
    std::fprintf(o, "o %s\n", sh.name.c_str());
    for (const auto& p : sh.positions) {
      std::fprintf(o, "v %f %f %f\n", p[0], p[1], p[2]);
    }
    for (size_t i = 0; i + 2 < sh.triangles.size(); i += 3) {
      std::fprintf(o, "f %zu %zu %zu\n", base + sh.triangles[i],
                   base + sh.triangles[i + 1], base + sh.triangles[i + 2]);
    }
    base += sh.positions.size();
    std::printf("%-28s mat=%-12s verts=%zu tris=%zu skin=%u\n", sh.name.c_str(),
                m.materials[sh.material].name.c_str(), sh.positions.size(),
                sh.triangles.size() / 3, sh.skin_count);
  }
  std::fclose(o);
  // vertex attributes (_p0 position, _n0 normal, _u0 uv, _c0 colour, ...)
  for (const auto& vsh : m.shapes) {
    std::printf("attrs %-20s", vsh.name.c_str());
    for (const auto& at : m.vertex_buffers[vsh.vertex_buffer].attrs) {
      std::printf(" %s", at.name.c_str());
    }
    std::printf("\n");
  }
  for (const auto& mat : m.materials) {
    std::printf("material %-12s", mat.name.c_str());
    for (size_t i = 0; i < mat.textures.size(); ++i) {
      std::printf(" %s=%s",
                  i < mat.samplers.size() ? mat.samplers[i].c_str() : "?",
                  mat.textures[i].c_str());
    }
    std::printf("\n");
  }
  return 0;
}

// Prints every skeletal animation: frames, loop, rotation mode, bones, curves.
int CmdAnims(const std::string& path) {
  hd::bfres::File f(hd::ReadWholeFile(path));
  for (const auto& n : f.SkeletalAnimNames()) {
    auto a = f.skeletal_anim(n);
    size_t curves = 0;
    for (const auto& b : a.bones) {
      curves += b.curves.size();
    }
    std::printf("%-20s frames=%4d loop=%d euler=%d bones=%zu curves=%zu\n",
                n.c_str(), a.frame_count, a.loop, a.euler_rotation,
                a.bones.size(), curves);
  }
  return 0;
}

// Prints one skeletal animation: per bone its flags, base SRT, and each curve's
// target offset and value at frame 0.
int CmdAnim(const std::string& path, const std::string& name) {
  hd::bfres::File f(hd::ReadWholeFile(path));
  auto a = f.skeletal_anim(name);
  std::printf("%s frames=%d loop=%d euler=%d flags=%08X\n", name.c_str(),
              a.frame_count, a.loop, a.euler_rotation, a.flags);
  for (const auto& b : a.bones) {
    std::printf(
        "  %-14s flags=%08X baseS=(%.2f %.2f %.2f) baseR=(%.3f %.3f %.3f) baseT=(%.2f %.2f %.2f) curves=%zu",
        b.name.c_str(), b.flags, b.base_scale[0], b.base_scale[1],
        b.base_scale[2], b.base_rot[0], b.base_rot[1], b.base_rot[2],
        b.base_trans[0], b.base_trans[1], b.base_trans[2], b.curves.size());
    for (const auto& c : b.curves) {
      std::printf(" [%02X@0:%.2f]", c.target_offset, c.Eval(0));
    }
    std::printf("\n");
  }
  return 0;
}

// Prints a model's materials: render mode, textures and float shader params.
int CmdParams(const std::string& path, const std::string& model) {
  hd::bfres::File f(hd::ReadWholeFile(path));
  const auto m = f.model(model);
  for (const auto& mat : m.materials) {
    std::printf("%s  render %u\n", mat.name.c_str(), mat.render_flags);
    for (size_t i = 0; i < mat.textures.size(); ++i) {
      std::printf("  tex %s %s\n",
                  i < mat.samplers.size() ? mat.samplers[i].c_str() : "?",
                  mat.textures[i].c_str());
    }
    for (const auto& [name, v] : mat.params) {
      std::printf("  %-14s", name.c_str());
      for (float x : v) {
        std::printf(" %.3f", x);
      }
      std::printf("\n");
    }
  }
  return 0;
}

// Prints a model's skeleton (per bone: index, parent, matrices, bind SRT,
// flags) and its shapes' bone, skinning and material.
int CmdSkel(const std::string& path, const std::string& model) {
  hd::bfres::File f(hd::ReadWholeFile(path));
  const auto m = f.model(model);
  const auto& sk = m.skeleton;
  std::printf("bones %zu smooth %u rigid %u euler %d\n", sk.bones.size(),
              sk.smooth_count, sk.rigid_count,
              static_cast<int>(sk.euler_rotation));
  for (const auto& b : sk.bones) {
    std::printf(
        "%2d %-16s parent %2d smooth %2d rigid %2d T(%.2f %.2f %.2f) R(%.3f %.3f %.3f %.3f) S(%.2f %.2f %.2f) flags %08X\n",
        b.index, b.name.c_str(), b.parent, b.smooth_mtx, b.rigid_mtx,
        b.trans[0], b.trans[1], b.trans[2], b.rot[0], b.rot[1], b.rot[2],
        b.rot[3], b.scale[0], b.scale[1], b.scale[2],
        static_cast<unsigned>(b.flags));
  }
  for (const auto& sh : m.shapes) {
    std::printf("shape %-12s bone %u skin %u material %u\n", sh.name.c_str(),
                static_cast<unsigned>(sh.bone),
                static_cast<unsigned>(sh.skin_count),
                static_cast<unsigned>(sh.material));
  }
  return 0;
}

// Prints the shader param and texture SRT animations (groups 4 and 5) whose
// names contain `filter`: constants, and each curve sampled every frame (every
// 5th frame when the animation is longer than 20).
int CmdMatanims(const std::string& path, const std::string& filter) {
  hd::bfres::File f(hd::ReadWholeFile(path));
  for (int group : {4, 5}) {
    for (const auto& n : f.ShaderParamAnimNames(group)) {
      if (n.find(filter) == std::string::npos) {
        continue;
      }
      const auto a = f.shader_param_anim(n, group);
      std::printf("%s group=%d frames=%d loop=%d\n", n.c_str(), group,
                  a.frame_count, a.loop);
      for (const auto& m : a.materials) {
        for (const auto& p : m.params) {
          std::printf("  %-12s %-12s", m.material.c_str(), p.name.c_str());
          for (const auto& [off, v] : p.constants) {
            std::printf(" const@%02X=%.3f", off, v);
          }
          for (const auto& c : p.curves) {
            std::printf(" curve@%02X:", c.target_offset);
            for (float fr = 0; fr <= static_cast<float>(a.frame_count);
                 fr += (a.frame_count <= 20 ? 1 : 5)) {
              std::printf(" %.2f", c.Eval(fr));
            }
          }
          std::printf("\n");
        }
      }
    }
  }
  return 0;
}

// Runs hd::convert_all, printing its progress; returns 1 when it fails.
int CmdConvert(const std::string& game, const std::string& outdir) {
  hd::ConvertReport rep =
      hd::convert_all(game, outdir, [](const std::string& msg, float p) {
        std::printf("[%3d%%] %s\n", static_cast<int>(p * 100), msg.c_str());
      });
  std::printf("%s\n", rep.ok ? "conversion ok"
                             : ("conversion FAILED: " + rep.error).c_str());
  return rep.ok ? 0 : 1;
}

}  // namespace

// Decodes a BFLIM to a PNG and prints its size; `pitch`, when not 0, replaces
// the pitch derived from the image size.
int CmdBflim(const std::string& path, const std::string& out, uint32_t pitch) {
  const auto img = hd::BflimDecode(hd::ReadWholeFile(path), pitch);
  WritePngRgba(out, img.rgba.data(), img.width, img.height);
  std::printf("%ux%u\n", img.width, img.height);
  return 0;
}

int main(int argc, char** argv) {
  try {
    std::string c = argc > 1 ? argv[1] : "";
    if (c == "textures" && argc == 4) {
      return CmdTextures(argv[2], argv[3]);
    }
    if (c == "model" && argc == 5) {
      return CmdModel(argv[2], argv[3], argv[4]);
    }
    if (c == "anims" && argc == 3) {
      return CmdAnims(argv[2]);
    }
    if (c == "params" && argc == 4) {
      return CmdParams(argv[2], argv[3]);
    }
    if (c == "skel" && argc == 4) {
      return CmdSkel(argv[2], argv[3]);
    }
    if (c == "anim" && argc == 4) {
      return CmdAnim(argv[2], argv[3]);
    }
    if (c == "convert" && argc == 4) {
      return CmdConvert(argv[2], argv[3]);
    }
    if (c == "bflim" && (argc == 4 || argc == 5)) {
      return CmdBflim(
          argv[2], argv[3],
          argc == 5 ? static_cast<uint32_t>(std::atoi(argv[4])) : 0);
    }
    if (c == "icons" && argc == 4) {
      return hd::ConvertItemIcons(argv[2], argv[3]), 0;
    }
    if (c == "matanims" && (argc == 3 || argc == 4)) {
      return CmdMatanims(argv[2], argc == 4 ? argv[3] : "");
    }
    std::fprintf(stderr, "usage: see the comment at the top of main.cpp\n");
    return 2;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "error: %s\n", e.what());
    return 1;
  }
}
