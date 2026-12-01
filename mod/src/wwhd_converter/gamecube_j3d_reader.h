// GameCube J3D readers for optional third-party skin packs made for Wind Waker
// on GameCube (tww's Link.arc): RARC archives, BDL/BMD geometry resolved to the
// converter's SkinnedShape (model space, joint weights) and BTI textures
// decoded to RGBA. No game dependencies (shared with tools/convert_cli).
#ifndef ZELDAMIX_WWHD_CONVERTER_GAMECUBE_J3D_READER_H_
#define ZELDAMIX_WWHD_CONVERTER_GAMECUBE_J3D_READER_H_

#include "wwhd_converter/big_endian_bytes.h"
#include "wwhd_converter/skinning.h"

#include <string>
#include <utility>
#include <vector>

namespace hd::gc {

// Every file of a RARC archive (Yaz0 or plain) as (path, bytes); paths like
// "archive/bdl/cl.bdl". Throws FormatError when it is not a RARC archive.
std::vector<std::pair<std::string, Bytes>> RarcFiles(const Bytes& archive);

// What ReadModel takes from a GameCube J3D model.
struct Model {
  std::vector<std::string> joint_names;
  std::vector<Mtx34> bind_world;            // per joint, bind pose (JNT1)
  std::vector<std::string> material_names;  // MAT3 names
  // one per SHP1 shape; material = index into material_names
  std::vector<SkinnedShape> shapes;
};

// Geometry of a GameCube J3D model (bdl / bmd). Triangles in the converter's
// (BFRES) winding. Throws FormatError when it is not a J3D2 model or lacks a
// section it needs.
Model ReadModel(const Bytes& j3d);

// A BTI texture (I4, I8, IA4, IA8, RGB565, RGB5A3, RGBA8, C4, C8, CMPR) ->
// RGBA8, row-major.
// C14X2 too. Overwrites w, h and rgba; throws FormatError for a format it does
// not decode.
void DecodeBti(const Bytes& bti, uint32_t& w, uint32_t& h, Bytes& rgba);

}  // namespace hd::gc

#endif  // ZELDAMIX_WWHD_CONVERTER_GAMECUBE_J3D_READER_H_
