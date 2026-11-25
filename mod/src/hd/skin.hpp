// Skeleton math for the converter: bone matrices from BFRES SRT, and each
// shape's vertices resolved to model space with their joint weights (what J3D's
// envelopes need).
#ifndef ZELDAMIX_HD_SKIN_H_
#define ZELDAMIX_HD_SKIN_H_

#include "hd/bfres.hpp"

#include <array>
#include <vector>

namespace hd {

using Mtx34 = std::array<float, 12>;  // row-major 3x4

Mtx34 mtx_identity();
Mtx34 mtx_mul(const Mtx34& a, const Mtx34& b);
Mtx34 mtx_inverse(const Mtx34& m);
Mtx34 mtx_srt_euler_xyz(const std::array<float, 3>& s,
                        const std::array<float, 3>& r,
                        const std::array<float, 3>& t);
std::array<float, 3> mtx_apply(const Mtx34& m, const std::array<float, 3>& p);
std::array<float, 3> mtx_apply_dir(const Mtx34& m,
                                   const std::array<float, 3>& d);

// World (model-space) matrix of every bone in bind pose.
std::vector<Mtx34> bone_world_matrices(const bfres::Skeleton& s);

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
  std::vector<std::array<int, 4>> joints;
  std::vector<std::array<float, 4>> weights;
  std::vector<uint32_t> triangles;  // LOD 0, as a triangle list
};

std::vector<SkinnedShape> skin_bind_pose(const bfres::Model& m);

}  // namespace hd

#endif  // ZELDAMIX_HD_SKIN_H_
