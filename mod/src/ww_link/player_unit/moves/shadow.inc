// WW Link's shadow: TP's real-time shadow (dDlst_shadowControl_c) cast by his
// WW HD models. TP's daAlink_c::draw is replaced while WW Link is shown
// (tp_player_hooks.cc), so TP's shadowDraw never runs, and WW's own draw()
// (drawShadow) isn't run either. This follows TP's daAlink_c::shadowDraw
// (d_a_alink.cpp): when there is a shadow (also in first person, as TP), the
// water fade, Epona, Midna drawn as his shadow, TP's lantern / Ball and Chain /
// spinner; with WW's models (cl + every non-effect model he draws, his held
// actor) and WW's numbers (tww drawShadow: centre = cl root joint, size
// m_HIO->mBasic field_0x10 = 700 (TP Link 800), ground = hang ground while
// hanging). TP's lighting decides the rest (light direction, density,
// darkness): link->tevStr, which HdLink::DrawModel has just set
// (settingTevStruct). Called from tp_player_hooks.cc after his models.
// list/effect/n = the models drawn with him (WwBodyDrawList); cl_drawn = cl was
// drawn this frame (else its view matrices are brought up to date here).
// Included in player_unit.cc at global scope, after body.inc; it opens
// namespace zm itself.
namespace zm {
// Casts his shadow for this frame, or none where TP Link casts none.
void WwBodyDrawShadow(daAlink_c* link, J3DModel** list, const bool* effect,
                      int n, bool cl_drawn) {
  ww::daPy_lk_c* b = g_body;
  if (!b || !b->mpCLModel) {
    return;
  }
  // TP: none on the canoe, in an event camera that hides the player, or when
  // TP's event turns it off
  if (link->checkCanoeRide() ||
      dComIfGp_checkCameraAttentionStatus(link->field_0x317c, 0x10000) ||
      link->checkNoResetFlg2(::daPy_py_c::FLG2_PLAYER_SHADOW_NO_DRAW)) {
    return;
  }
  // TP: Midna drawn as his shadow replaces it
  daMidna_c* midna = ::daPy_py_c::getMidnaActor();
  if (midna != nullptr &&
      ((midna->checkShadowModelDraw() &&
        (link->field_0x2ff4 >= 0x3FF0 || !link->checkMidnaRide())) ||
       midna->checkShadowModelDrawDemoForce())) {
    return;
  }
  if (link->checkBoarRide()) {
    return;
  }
  // first person: cl isn't drawn, so its draw matrices are last drawn frame's
  // (TP keeps the shadow there)
  if (!cl_drawn) {
    b->mpCLModel->viewCalc();
  }

  static u32 s_id = 0;
  u32 id = 0;
  if (link->checkHorseRide()) {
    // TP: on Epona, Link's models join her shadow
    if (fopAc_ac_c* horse = dComIfGp_getHorseActor()) {
      id = static_cast<daHorse_c*>(horse)->getShadowID();
    }
    if (id != 0) {
      dComIfGd_addRealShadow(id, b->mpCLModel);
    }
    static u32 s_horse_last = ~0u;  // dev: trace changes
    if ((id != 0) != (s_horse_last != 0) || s_horse_last == ~0u) {
      s_horse_last = id;
      ::zm::Dev("shadow: on Epona, {}",
                id != 0 ? "in her shadow" : "she has none");
    }
  } else {
    MtxP root = b->mpCLModel->getAnmMtx(ww::CL_JNT_LINK_ROOT_e);
    cXyz center(root[0][3], root[1][3], root[2][3]);
    const f32 ground_y = b->checkModeFlg(ww::daPy_lk_c::ModeFlg_HANG)
                             ? b->mHangGroundH
                             : b->mAcch.GetGroundH();
    // TP: over water the shadow fades with the depth (setReal: 1 - 0.003 *
    // height above the ground) (TP: mWaterY > ground; his water check's hit,
    // not WW's flag 0x80, which TP water leaves off)
    const s8 in_water =
        (b->mAcch.ChkWaterHit() && b->mWaterY > ground_y) ? 1 : 0;
    const f32 size = b->m_HIO->mBasic.m.field_0x10;
    s_id = ::dComIfGd_setShadow(s_id, in_water, b->mpCLModel, &center, size,
                                0.0f, b->current.pos.y, ground_y,
                                b->mAcch.m_gnd, &link->tevStr, 0, 1.0f,
                                dDlst_shadowControl_c::getSimpleTex());
    id = s_id;
    static int s_last = -1;  // dev: trace changes (shadow set, over water)
    const int st = (id != 0 ? 1 : 0) | (in_water << 1);
    if (st != s_last) {
      s_last = st;
      ::zm::Dev("shadow: {} water {} (water y {:.0f} ground {:.0f})",
                id != 0 ? "set" : "none", static_cast<int>(in_water),
                b->mWaterY, ground_y);
    }
  }
  if (id == 0) {
    return;
  }
  // dDlst_shadowReal_c::add has no bound check (38 models; Epona's own come
  // first)
  int room = 24;
  auto add = [&](J3DModel* m) {
    if (m != nullptr && room > 0 && dComIfGd_addRealShadow(id, m)) {
      --room;
    }
  };
  for (int i = 0; i < n; ++i) {
    if (!effect[i]) {
      add(list[i]);  // glows, stab flash, aura: no shadow
    }
  }
  // tww drawShadow: the actor he holds, else his equip actor
  const fpc_ProcID grab = b->mActorKeepGrab.getID(),
                   equip = b->mActorKeepEquip.getID();
  fopAc_ac_c* held =
      grab != fpcM_ERROR_PROCESS_ID_e    ? ww::fopAcM_SearchByID(grab)
      : equip != fpcM_ERROR_PROCESS_ID_e ? ww::fopAcM_SearchByID(equip)
                                         : nullptr;
  if (held != nullptr) {
    add(held->model);
  }
  // TP's own items with him, by TP's rules
  // lantern
  if (link->checkNoResetFlg2(::daPy_py_c::FLG2_UNK_1)) {
    add(link->mpKanteraModel);
  }
  // Ball and Chain
  if (ww::ZmIronballOut() && link->mHeldItemModel != nullptr) {
    if (link->mItemVar0.field_0x3018 == 0 ||
        link->mItemVar0.field_0x3018 == 8) {
      add(link->mHeldItemModel);
    } else if (fopAcM_gc_c::gndCheck(&link->mIronBallBgChkPos)) {
      link->field_0x32d4 = ::dComIfGd_setShadow(
          link->field_0x32d4, 0, link->mHeldItemModel,
          &link->mIronBallCenterPos, 150.0f, 32.0f, link->mIronBallBgChkPos.y,
          fopAcM_gc_c::getGroundY(), *fopAcM_gc_c::getGroundCheck(),
          &link->tevStr, 0, 1.0f, dDlst_shadowControl_c::getSimpleTex());
    }
  }
  if (link->checkSpinnerRide()) {
    if (fopAc_ac_c* s = ::fopAcM_SearchByID(link->mRideAcKeep.getID())) {
      add(s->model);
    }
  }
}
}  // namespace zm
