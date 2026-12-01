// Wind Waker's animation blend tables (tww m_Do_ext.cpp) on top of TP's J3D.
// TP's versions lack the per-joint before/after callbacks and user area WW Link
// uses to blend his upper and lower body and turn his head, and compute joints
// via calc() rather than calc(jointNo). Included in player_unit.cc inside ww.

// TP's m_Do_ext.cpp keeps this file-static; same body (tww has the same
// function).
inline void mDoExt_setJ3DData(Mtx mtx, const J3DTransformInfo* info, u16 jnt) {
  const bool unit = cM3d_IsZero(info->mScale.x - 1.0f) &&
                    cM3d_IsZero(info->mScale.y - 1.0f) &&
                    cM3d_IsZero(info->mScale.z - 1.0f);
  j3dSys.getModel()->setScaleFlag(jnt, unit ? 1 : 0);
  mtx[0][3] = info->mTranslate.x;
  mtx[1][3] = info->mTranslate.y;
  mtx[2][3] = info->mTranslate.z;
  if (!unit) {
    for (int r = 0; r < 3; ++r) {
      mtx[r][0] *= info->mScale.x;
      mtx[r][1] *= info->mScale.y;
      mtx[r][2] *= info->mScale.z;
    }
  }
  if (j3dSys.getModel()
          ->getModelData()
          ->getJointNodePointer(jnt)
          ->getScaleCompensate() == 1) {
    for (int c = 0; c < 3; ++c) {
      mtx[0][c] *= 1.0f / J3DSys::mParentS.x;
      mtx[1][c] *= 1.0f / J3DSys::mParentS.y;
      mtx[2][c] *= 1.0f / J3DSys::mParentS.z;
    }
  }
  mDoMtx_concat(J3DSys::mCurrentMtx, mtx, J3DSys::mCurrentMtx);
  j3dSys.getModel()->setAnmMtx(jnt, J3DSys::mCurrentMtx);
  J3DSys::mParentS.x = info->mScale.x;
  J3DSys::mParentS.y = info->mScale.y;
  J3DSys::mParentS.z = info->mScale.z;
}

// TP's blend table with the per-animation accessors under tww's names.
struct mDoExt_MtxCalcAnmBlendTbl : public ::mDoExt_MtxCalcAnmBlendTbl {
  mDoExt_MtxCalcAnmBlendTbl(int num, mDoExt_AnmRatioPack* anm_ratio)
      : ::mDoExt_MtxCalcAnmBlendTbl(num, anm_ratio) {}
  void setRatio(int i, f32 ratio) { mAnmRatio[i].setRatio(ratio); }
  J3DAnmTransform* getAnmTransform(int i) {
    return mAnmRatio[i].getAnmTransform();
  }
};

// tww's blend table with the blend from the old frame (mOldFrame) and the
// callbacks his code runs on each joint before and after its matrix is set;
// they get `mUserArea`, the joint number, its transform and its rotation.
struct mDoExt_MtxCalcAnmBlendTblOld : public mDoExt_MtxCalcAnmBlendTbl {
  typedef int (*CalcCallback)(uintptr_t, u16, J3DTransformInfo*, Quaternion*);

  mDoExt_MtxCalcAnmBlendTblOld(mDoExt_MtxCalcOldFrame* old_frame, int num,
                               mDoExt_AnmRatioPack* anm_ratio)
      : mDoExt_MtxCalcAnmBlendTbl(num, anm_ratio),
        mUserArea(0),
        mOldFrame(old_frame),
        mBeforeCallback(nullptr),
        mAfterCallback(nullptr) {}

  void setUserArea(uintptr_t area) { mUserArea = area; }
  void setBeforeCalc(CalcCallback cb) { mBeforeCallback = cb; }
  void setAfterCalc(CalcCallback cb) { mAfterCallback = cb; }

  // tww mDoExt_MtxCalcAnmBlendTblOld::calc(u16), with TP's joint lookup.
  void calc() override {
    const u16 jnt_no = getJoint()->getJntNo();
    j3dSys.setCurrentMtxCalc(this);
    J3DTransformInfo info1;
    Quaternion quat1, quat2, quat3;
    mAnmRatio->getAnmTransform()->getTransform(jnt_no, &info1);
    JMAEulerToQuat(info1.mRotation.x, info1.mRotation.y, info1.mRotation.z,
                   &quat1);
    quat3 = quat1;
    for (int i = 1; i < mNum; ++i) {
      J3DAnmTransform* transform = mAnmRatio[i].getAnmTransform();
      if (!transform) {
        continue;
      }
      J3DTransformInfo info2;
      transform->getTransform(jnt_no, &info2);
      const f32 ratio = mAnmRatio[i].getRatio();
      const f32 inv = 1.0f - ratio;
      JMAEulerToQuat(info2.mRotation.x, info2.mRotation.y, info2.mRotation.z,
                     &quat2);
      JMAQuatLerp(&quat1, &quat2, ratio, &quat3);
      quat1 = quat3;
      info1.mTranslate.x =
          info1.mTranslate.x * inv + info2.mTranslate.x * ratio;
      info1.mTranslate.y =
          info1.mTranslate.y * inv + info2.mTranslate.y * ratio;
      info1.mTranslate.z =
          info1.mTranslate.z * inv + info2.mTranslate.z * ratio;
      info1.mScale.x = info1.mScale.x * inv + info2.mScale.x * ratio;
      info1.mScale.y = info1.mScale.y * inv + info2.mScale.y * ratio;
      info1.mScale.z = info1.mScale.z * inv + info2.mScale.z * ratio;
    }
    J3DModel* model = j3dSys.getModel();
    J3DTransformInfo* old_trans_info = mOldFrame->getOldFrameTransInfo(jnt_no);
    Quaternion* old_quat = mOldFrame->getOldFrameQuaternion(jnt_no);
    if (mOldFrame->getOldFrameFlg()) {
      if (mOldFrame->getOldFrameRate() > 0.0f &&
          mOldFrame->getOldFrameStartJoint() <= jnt_no &&
          mOldFrame->getOldFrameEndJoint() > jnt_no) {
        const f32 old = mOldFrame->getOldFrameRate();
        const f32 cur = 1.0f - old;
        JMAQuatLerp(old_quat, &quat1, cur, &quat3);
        info1.mTranslate.x =
            info1.mTranslate.x * cur + old_trans_info->mTranslate.x * old;
        info1.mTranslate.y =
            info1.mTranslate.y * cur + old_trans_info->mTranslate.y * old;
        info1.mTranslate.z =
            info1.mTranslate.z * cur + old_trans_info->mTranslate.z * old;
        info1.mScale.x = info1.mScale.x * cur + old_trans_info->mScale.x * old;
        info1.mScale.y = info1.mScale.y * cur + old_trans_info->mScale.y * old;
        info1.mScale.z = info1.mScale.z * cur + old_trans_info->mScale.z * old;
      }
    } else if (jnt_no == model->getModelData()->getJointNum() - 1) {
      mOldFrame->onOldFrameFlg();
    }
    Mtx mtx;
    if (mBeforeCallback) {
      mBeforeCallback(mUserArea, jnt_no, &info1, &quat3);
    }
    mDoMtx_quat(mtx, &quat3);
    mDoExt_setJ3DData(mtx, &info1, jnt_no);
    if (mAfterCallback) {
      mAfterCallback(mUserArea, jnt_no, &info1, &quat3);
    }
    *old_quat = quat3;
    *old_trans_info = info1;
    if (jnt_no == model->getModelData()->getJointNum() - 1) {
      mOldFrame->decOldFrameMorfCounter();
    }
  }

  uintptr_t mUserArea;
  mDoExt_MtxCalcOldFrame* mOldFrame;
  CalcCallback mBeforeCallback;
  CalcCallback mAfterCallback;
};
