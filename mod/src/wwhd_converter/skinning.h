// Skeleton math for the converter: bone matrices from BFRES SRT, and each
// shape's vertices resolved to model space with their joint weights (what J3D's
// envelopes need).
#ifndef ZELDAMIX_WWHD_CONVERTER_SKINNING_H_
#define ZELDAMIX_WWHD_CONVERTER_SKINNING_H_

#include "wwhd_converter/bfres_reader.h"

#include <array>
#include <string>
#include <vector>

namespace hd {

using Mtx34 = std::array<float, 12>;  // row-major 3x4

Mtx34 MtxIdentity();
// Returns a * b (b applied first).
Mtx34 MtxMul(const Mtx34& a, const Mtx34& b);
// Returns the inverse of an affine matrix; all zeros when it is singular.
Mtx34 MtxInverse(const Mtx34& m);
// Returns scale `s`, then rotation `r` (radians: X, then Y, then Z), then
// translation `t`.
Mtx34 MtxSrtEulerXyz(const std::array<float, 3>& s,
                     const std::array<float, 3>& r,
                     const std::array<float, 3>& t);
// These transform a point (with translation) and a direction (without).
std::array<float, 3> MtxApply(const Mtx34& m, const std::array<float, 3>& p);
std::array<float, 3> MtxApplyDir(const Mtx34& m, const std::array<float, 3>& d);

// World (model-space) matrix of every bone in bind pose.
// A bone's parent must come before it in s.bones.
std::vector<Mtx34> BoneWorldMatrices(const bfres::Skeleton& s);

// One shape with every vertex in model space and its joint weights: the
// neutral form between the readers (BFRES, GameCube J3D) and the BMD writer.
struct SkinnedShape {
  std::string name;
  uint32_t material = 0;
  uint32_t skin_count = 0;
  uint32_t bone = 0;  // joint the shape hangs under in the hierarchy
  std::vector<std::array<float, 3>> positions;  // model space, bind pose
  std::vector<std::array<float, 3>> normals;    // model space
  std::vector<std::array<float, 4>> colors;
  std::vector<std::array<float, 2>> uvs;
  // Up to 4 influences per vertex: bone index and weight (weights sum to 1).
  // An unused slot has bone -1.
  std::vector<std::array<int, 4>> joints;
  std::vector<std::array<float, 4>> weights;
  std::vector<uint32_t> triangles;  // LOD 0, as a triangle list
};

// Returns every shape of `m` in bind pose, model space, with LOD 0 as a
// triangle list. Throws FormatError for a shape without positions or with a
// primitive other than triangles or a strip.
std::vector<SkinnedShape> SkinBindPose(const bfres::Model& m);

}  // namespace hd

#endif  // ZELDAMIX_WWHD_CONVERTER_SKINNING_H_
