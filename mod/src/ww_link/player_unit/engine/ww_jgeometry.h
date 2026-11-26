// tww's 3x3 rotation types (JSystem/JGeometry.h, JSystem/TPosition3.h, CC0) that TP's JGeometry
// doesn't have, added to TP's JGeometry at global scope for Wind Waker's particle draw code.
#ifndef ZELDAMIX_WW_LINK_PLAYER_UNIT_ENGINE_WW_JGEOMETRY_H_
#define ZELDAMIX_WW_LINK_PLAYER_UNIT_ENGINE_WW_JGEOMETRY_H_

#include "JSystem/JGeometry.h"
#include "JSystem/TPosition3.h"

namespace JGeometry {

// Row-major storage: at()/ref() are transposed, so setting a direction writes three contiguous floats.
template <typename T>
struct SMatrix33R {
    T mMtx[3][3];
};

template <>
struct SMatrix33R<f32> {
    SMatrix33R() {}
    f32 at(u32 i, u32 j) const { return mMtx[j][i]; }
    f32& ref(u32 i, u32 j) { return mMtx[j][i]; }
    f32 mMtx[3][3];
};

template <typename T>
struct TMatrix33 : public T {
    TMatrix33() {}
    void mult(const TVec3<f32>& src, TVec3<f32>& dst) const {
        dst.set(this->at(0, 0) * src.x + this->at(0, 1) * src.y + this->at(0, 2) * src.z,
                this->at(1, 0) * src.x + this->at(1, 1) * src.y + this->at(1, 2) * src.z,
                this->at(2, 0) * src.x + this->at(2, 1) * src.y + this->at(2, 2) * src.z);
    }
    void mult(TVec3<f32>& v) const {
        const TVec3<f32> src = v;
        mult(src, v);
    }
};

// TP's TRotation3 is empty for these; tww's setXYZDir
template <typename T>
struct TRotation3<TMatrix33<T> > : public TMatrix33<T> {
    void setXYZDir(const TVec3<f32>& x, const TVec3<f32>& y, const TVec3<f32>& z) {
        this->ref(0, 0) = x.x;
        this->ref(1, 0) = x.y;
        this->ref(2, 0) = x.z;
        this->ref(0, 1) = y.x;
        this->ref(1, 1) = y.y;
        this->ref(2, 1) = y.z;
        this->ref(0, 2) = z.x;
        this->ref(1, 2) = z.y;
        this->ref(2, 2) = z.z;
    }
};

}  // namespace JGeometry

#endif  // ZELDAMIX_WW_LINK_PLAYER_UNIT_ENGINE_WW_JGEOMETRY_H_
