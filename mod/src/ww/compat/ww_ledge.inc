// Ledge catch walking / sliding off an edge (changeAutoJumpProc ->
// procHangFallStart / procClimbDownStart). TP's slopes steeper than 50 degrees
// slide him (bridge.cpp ww_tp_slide_ground). Some end in a lip over a vertical
// drop (Death Mountain trail, where a Goron launch lands him): WW Link slid
// off, caught the ledge, climbed back up onto the slope and slid again,
// forever. TP Link slides off and falls to the path below (checkAutoJumpAction
// sees the lip's own slant under him, 73 down, short of its 200 hang height,
// and falls). User 2026-10-18: no ledge catch from a slide - he slides off and
// falls like TP Link does here (WW's own slide / fall / landing animations).
// Walking or stepping off an edge still catches as before.
// Included in player_tu.cpp inside namespace ww.

BOOL zm_tp_hang_catch(daPy_lk_c* b, f32 drop) {
  switch (b->mCurProc) {
    case daPy_lk_c::daPyProc_SLIDE_FRONT_e:
    case daPy_lk_c::daPyProc_SLIDE_BACK_e:
    case daPy_lk_c::daPyProc_SLIDE_FRONT_LAND_e:
    case daPy_lk_c::daPyProc_SLIDE_BACK_LAND_e:
      ::zm::Dev(
          "ledge: slid off an edge (proc {:#x}, drop {:.0f}): falls, no catch (TP)",
          static_cast<int>(b->mCurProc), drop);
      return FALSE;
    default: return TRUE;
  }
}
