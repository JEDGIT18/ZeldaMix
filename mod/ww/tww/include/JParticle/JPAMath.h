#ifndef WW_JPAMATH_H
#define WW_JPAMATH_H

// [zeldamix] engine header, pre-included from TP: "JSystem/JGeometry.h"
// [zeldamix] engine header, pre-included from TP: "dolphin/mtx/mtx.h"
// [zeldamix] engine header, pre-included from TP: "dolphin/types.h"

void JPAGetYZRotateMtx(s16, s16, Mtx);
void JPAGetXYZRotateMtx(s16, s16, s16, Mtx);
void JPAGetDirMtx(const JGeometry::TVec3<f32>&, Mtx);
void JPASetSVecfromMtx(const MtxP, JGeometry::TVec3<f32>&);
void JPASetRMtxTVecfromMtx(const MtxP, Mtx, JGeometry::TVec3<f32>&);
void JPASetRMtxSTVecfromMtx(const MtxP, Mtx, JGeometry::TVec3<f32>&, JGeometry::TVec3<f32>&);
f32 JPAGetKeyFrameValue(f32, u16, const BE(f32)*);
void JPAGetUnitVec(s16, s16, JGeometry::TVec3<f32>&);

#endif /* JPAMATH_H */
