// WW Link's face animations on the HD model (included inside namespace ww,
// before tww's player). The converter turns HD's texture patterns into btps
// (eyes, brows, mouth) and the eye-direction texture SRT animations into btks;
// WW's own face code (setTextureAnime, playTextureAnime) picks them. Rules in
// tools/ww_port_patch.py route its GameCube-specific bits here.

// HD's cl orders its materials differently from GameCube's cl.bdl (seven "ear"
// materials first), so WW's material numbers for eyeL/eyeR and mouth become
// name checks.
inline bool ww_cl_mat_is(J3DModelData* data, u16 mat_id, const char* prefix) {
  const char* name = data->getMaterialName()->getName(mat_id);
  return name && std::strncmp(name, prefix, std::strlen(prefix)) == 0;
}

// WW's J3DModelData::setTexMtxAnimator(btk, anms, NULL): each animated eye
// material's texture matrix follows its J3DTexMtxAnm (TP's J3DMaterialAnm keeps
// a copy, so this runs every frame).
inline void ww_set_tex_mtx_animator(J3DModelData* data,
                                    J3DAnmTextureSRTKey* btk,
                                    J3DTexMtxAnm* anms) {
  if (!btk || !anms) {
    return;
  }
  for (u16 no = 0; no < btk->getUpdateMaterialNum(); ++no) {
    const u16 mat_id = btk->getUpdateMaterialID(no);
    const u8 tex_mtx_id = btk->getUpdateTexMtxID(no);
    if (mat_id == 0xFFFF || tex_mtx_id == 0xFF) {
      continue;
    }
    J3DMaterialAnm* anm =
        data->getMaterialNodePointer(mat_id)->getMaterialAnm();
    if (anm) {
      anm->setTexMtxAnm(tex_mtx_id, &anms[no]);
    }
  }
}

// The face part of WW's daPy_lk_c::draw (the mod draws his models itself): the
// current pattern on the eyes, brows and mouth, the eye scroll, and both
// animation frames. Before cl is drawn.
template <class Body>
void ww_face_frame(Body* b) {
  J3DAnmTexPattern* btp = b->mpAnmTexPatternData;
  J3DModelData* data = b->mpCLModelData;
  if (!btp || !data || !b->m_texNoAnms) {
    return;
  }
  for (u16 i = 0; i < btp->getUpdateMaterialNum(); ++i) {
    const u16 mat_id = btp->getUpdateMaterialID(i);
    if (mat_id == 0xFFFF) {
      continue;
    }
    const u8 tex_no = btp->getAnmTable()[i].mTexNo;
    if (J3DMaterialAnm* anm =
            data->getMaterialNodePointer(mat_id)->getMaterialAnm()) {
      anm->setTexNoAnm(tex_no, &b->m_texNoAnms[i]);
    }
    if (!ww_cl_mat_is(data, mat_id, "mouth")) {
      // eyes and brows: their first EFB-alpha variant (damA) too, as WW does
      if (J3DMaterialAnm* anm =
              data->getMaterialNodePointer(mat_id + 1)->getMaterialAnm()) {
        anm->setTexNoAnm(tex_no, &b->m_texNoAnms[i]);
      }
    }
  }
  ww_set_tex_mtx_animator(data, b->mpTexScrollResData, b->m_texMtxAnm);
  btp->setFrame(b->m3530);
  if (b->mpTexScrollResData) {
    b->mpTexScrollResData->setFrame(b->m3532);
  }
}
