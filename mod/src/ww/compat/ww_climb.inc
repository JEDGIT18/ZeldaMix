// Ledges above WW's reach (user 2026-10-17). WW Link climbs ledges up to 170
// (mWallCatch: hop < 75, climb < 110, jump-climb < 130, jump-and-hang < 170);
// TP Link climbs up to 250 (daAlinkHIO_wallHang: small jump 100, climb 150,
// jump climb 200, jump hang 250) and TP's levels are built for it. User: keep
// WW's climbs up to 170; 170-250 a hop and climb: WW's jump-and-hang (type 9,
// procVerticalJump -> procHangStart) with a real hop for the height above 170,
// so he catches the ledge where WW's animations expect it (procHangStart puts
// him at the ledge top; VJMP / VJMPCHA cover 170 of rise).
// Included in player_tu.cpp inside namespace ww, after tww's player code.

namespace {
f32 s_vj_base_y = 0.0f;  // where the hop started
f32 s_vj_extra = 0.0f;   // the rise above WW's reach (0: WW's own jump)
}  // namespace

// setFrontWallType's reach: TP's 250 on foot; WW's own in the air and swimming
// (TP has its own limits there)
f32 zm_ledge_max(daPy_lk_c* b) {
  if (b->checkModeFlg(daPy_lk_c::ModeFlg_MIDAIR | daPy_lk_c::ModeFlg_SWIM)) {
    return b->m_HIO->mWallCatch.m.field_0x18;
  }
  return 250.0f;
}

// setFrontWallType's small-jump (step) limit. Empty-handed: WW's hop (< 75;
// above that WW climbs). Carrying a load: TP's rule (d_a_alink.cpp
// setFrontWallType ~8914 + checkFrontWallTypeAction ~11114): with a grab anime
// TP Link only takes a step, any front step below mWallHang small_jump_height
// (100) -> PROC_STEP_MOVE, and only where there is room on top: a line at the
// edge + l_autoUpHeight (30.01) from 10 in front to 36.5 past the edge must be
// clear (unless the step's ground code is 6). WW's own carry limit was its 75,
// so the Snowpeak cannon's 76 loading step stopped him and TP's "Insert" (55-95
// above the cannon) never came.
f32 zm_step_max(daPy_lk_c* b) {
  if (!b->checkGrabAnime()) {
    return b->m_HIO->mWallCatch.m.field_0xC;
  }
  // (setFrontWallType asks twice for the same edge: worked out once per edge
  // and frame)
  static cXyz s_edge(0.0f, 0.0f, 0.0f);
  static s16 s_wall = 0;
  static f32 s_max = 0.0f;
  if (b->m3724 == s_edge && b->m352C == s_wall) {
    return s_max;
  }
  s_edge = b->m3724;
  s_wall = b->m352C;
  // (TP's checks are Link's own: polygons he passes ignored)
  ::daAlink_c* tp = ::daAlink_getAlinkActorClass();
  // the wall's normal (toward him)
  const f32 nx = cM_ssin(b->m352C), nz = cM_scos(b->m352C);
  // TP's ground code at the edge: its ground check 1.5 in from it, from the
  // hang height down (d_a_alink.cpp:8857)
  ::dBgS_LinkGndChk gc;
  cXyz g(b->m3724.x - 1.5f * nx, b->current.pos.y + 250.01f,
         b->m3724.z - 1.5f * nz);
  gc.SetPos(&g);
  ::dComIfG_Bgsp().GroundCross(&gc);
  s_max = ::daAlinkHIO_wallHang_c0::m.small_jump_height;
  if (::dComIfG_Bgsp().GetGroundCode(gc) != 6) {
    cXyz st(b->m3724.x + 10.0f * nx, b->m3724.y + 30.01f,
            b->m3724.z + 10.0f * nz);
    cXyz en(b->m3724.x - 36.5f * nx, st.y, b->m3724.z - 36.5f * nz);
    ::dBgS_LinkLinChk lc;
    lc.Set(&st, &en, tp);
    // no room on top: TP takes no step
    if (::dComIfG_Bgsp().LineCross(&lc)) {
      s_max = 0.0f;
    }
  }
  return s_max;
}

// End of procVerticalJump_init (port rule): keeps where the hop starts and how
// far the ledge is above WW's jump-and-hang reach (0 when within it).
void zm_vjump_init(daPy_lk_c* b) {
  s_vj_base_y = b->current.pos.y;
  s_vj_extra = std::max(0.0f, (b->m3724.y - b->current.pos.y) -
                                  b->m_HIO->mWallCatch.m.field_0x18);
  if (s_vj_extra > 0.0f) {
    ::zm::Dev("climb: ledge {:.0f} up, hop {:.0f}",
              b->m3724.y - b->current.pos.y, s_vj_extra);
  }
}

// No auto fall (changeAutoJumpProc falls once the ground is 30 below him):
// during that hop, and while he pushes / pulls with the floor only a little
// lower (a pushed Kakariko grave moves 50 and he follows 51, one unit over the
// hole it leaves: he dropped in and let go; TP Link keeps pushing)
bool zm_no_auto_fall(daPy_lk_c* b) {
  if (s_vj_extra > 0.0f && b->mCurProc == daPy_lk_c::daPyProc_VERTICAL_JUMP_e) {
    return true;
  }
  return b->checkModeFlg(daPy_lk_c::ModeFlg_PUSHPULL) &&
         b->mAcch.GetGroundH() - b->current.pos.y > -60.0f;
}

// over the jump animation, eased like a hop (fast off the ground, slowing at
// the top)
void zm_vjump_rise(daPy_lk_c* b) {
  if (s_vj_extra <= 0.0f) {
    return;
  }
  J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
  const f32 len = static_cast<f32>(fc.getEnd() - fc.getStart());
  f32 t = len > 0.0f ? (fc.getFrame() - static_cast<f32>(fc.getStart())) / len
                     : 1.0f;
  if (fc.getRate() < 0.01f) {
    t = 1.0f;
  }
  t = std::clamp(t, 0.0f, 1.0f);
  b->current.pos.y =
      s_vj_base_y + s_vj_extra * (1.0f - (1.0f - t) * (1.0f - t));
  b->speed.y = 0.0f;
}
