// TP's crawl holes, crawled through with WW's own crawl (user 2026-12-01:
// "ww already has crawl movement use that"; R crouches, the stick crawls).
//
// An invisible wall closes each hole's mouth in TP's collision: a square the
// size of the opening with wall code 6. TP Link's front wall check reads the
// code for his "Enter" prompt, and his crawl takes the wall for none
// (d_a_alink_crawl.inc getCrawlMoveVec / changeCrawlAutoMoveProc: code 6). WW's
// crawl is the same code from before that rule: its line checks stopped at the
// mouth (port rules "crawl through TP's hole mouths"), and so did his body's
// wall collision, which is switched off here while he crawls through one.
// Included in player_unit.cc after the player code, inside namespace ww.

namespace {
// His wall collision is off for a hole's mouth (and only then put back on:
// WW's demo procs switch it off for themselves).
bool s_crawl_wall_off = false;
}  // namespace

namespace {
// Frames left of an "Enter" (A at a hole's mouth): his crawl goes on by
// itself, as with R held and the stick ahead, until he is inside.
int s_crawl_enter = 0;
}  // namespace

// WW's crawl procs (port rules): A's "Enter" still carries him into the hole.
bool ZmCrawlEntering() { return s_crawl_enter > 0; }

// Called each frame before his update (body.inc WwBodyExecute): no wall
// collision while he crawls with a hole's mouth right ahead of or behind him.
// WW's crawl keeps him off real walls by its own line checks (crawlBgCheck).
void ZmCrawlHoleCollision(daPy_lk_c* b) {
  bool at_mouth = false;
  if (b->checkModeFlg(daPy_lk_c::ModeFlg_CRAWL)) {
    const f32 s = cM_ssin(b->shape_angle.y), c = cM_scos(b->shape_angle.y);
    ::dBgS& bg = ::dComIfG_Bgsp();
    const cXyz mid(b->current.pos.x, b->current.pos.y + 30.0f,
                   b->current.pos.z);
    // (his body lies about 60 ahead of and behind his position)
    for (const f32 reach : {100.0f, -100.0f}) {
      ::dBgS_LinChk lin;
      cXyz from = mid;
      cXyz to(mid.x + s * reach, mid.y, mid.z + c * reach);
      lin.Set(&from, &to, nullptr);
      if (bg.LineCross(&lin) && bg.GetWallCode(lin) == 6) {
        at_mouth = true;
      }
    }
  }
  // dev (ZM_DEV_CRAWLTRACE): where he is and what stops him, twice a second
  static const bool kDevCrawlTraceOn =
      std::getenv("ZM_DEV_CRAWLTRACE") != nullptr;
  if (kDevCrawlTraceOn && b->checkModeFlg(daPy_lk_c::ModeFlg_CRAWL)) {
    static int s_t = 0;
    if ((s_t++ % 15) == 0) {
      ::zm::Dev(
          "crawl: proc {} pos ({:.0f}, {:.0f}, {:.0f}) yaw {:.0f} speed {:.2f} frame {:.1f} rate {:.2f} sides {} wall {} roof {} ground {} mouth {}",
          static_cast<int>(b->mCurProc), b->current.pos.x, b->current.pos.y,
          b->current.pos.z,
          static_cast<f32>(static_cast<u16>(b->shape_angle.y)) *
              (360.0f / 65536.0f),
          b->mNormalSpeed,
          b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e].getFrame(),
          b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e].getRate(),
          static_cast<int>(b->mProcVar6.m3570), b->mAcch.ChkWallHit() ? 1 : 0,
          b->mAcch.ChkRoofHit() ? 1 : 0, b->mAcch.ChkGroundHit() ? 1 : 0,
          at_mouth ? 1 : 0);
    }
  }
  // A's "Enter": over once he is inside (too low to stand: WW's crawl
  // then goes on without R), out of the crawl, or after its time
  if (s_crawl_enter > 0) {
    --s_crawl_enter;
    if (!b->checkModeFlg(daPy_lk_c::ModeFlg_CRAWL) ||
        (b->checkModeFlg(daPy_lk_c::ModeFlg_04000000) && !at_mouth)) {
      s_crawl_enter = 0;
    }
  }
  if (at_mouth) {
    if (!s_crawl_wall_off) {
      ::zm::Dev("crawl: at a TP hole's mouth, wall collision off");
    }
    // (its walls and its old-to-new position line check, which stops at the
    // mouth's plane)
    b->mAcch.SetWallNone();
    b->mAcch.OnLineCheckNone();
    s_crawl_wall_off = true;
  } else if (s_crawl_wall_off) {
    b->mAcch.ClrWallNone();
    b->mAcch.OffLineCheckNone();
    s_crawl_wall_off = false;
    ::zm::Dev("crawl: past the mouth, wall collision on");
  }
}
// checkNextActionFromButton (port rule), after setDoStatus: TP's "Enter" at a
// crawl hole's mouth (TP setDoStatus: front wall code 6), A crawls in. TP's
// procCrawlStartInit puts him 35 in front of the mouth, facing in; the crawl
// itself is WW's (his crouch on R and the stick go in as well). True: he
// started.
bool ZmCrawlHoleCheck(daPy_lk_c* b) {
  if (!b->mAcch.ChkGroundHit() ||
      b->checkModeFlg(daPy_lk_c::ModeFlg_MIDAIR | daPy_lk_c::ModeFlg_SWIM |
                      daPy_lk_c::ModeFlg_CRAWL) ||
      b->mActorKeepGrab.getActor() != nullptr || b->checkCrawlWaterIn()) {
    return false;
  }
  const f32 s = cM_ssin(b->shape_angle.y), c = cM_scos(b->shape_angle.y);
  const f32 reach = 25.0f + b->mAcchCir[0].GetWallR();
  ::dBgS& bg = ::dComIfG_Bgsp();
  ::dBgS_LinChk lin;
  cXyz from(b->current.pos.x, b->current.pos.y + 30.0f, b->current.pos.z);
  cXyz to(from.x + s * reach, from.y, from.z + c * reach);
  lin.Set(&from, &to, nullptr);
  if (!bg.LineCross(&lin) || bg.GetWallCode(lin) != 6) {
    return false;
  }
  cM3dGPla pla;
  bg.GetTriPla(lin, &pla);
  const s16 out = cM_atan2s(pla.mNormal.x, pla.mNormal.z);
  // (facing the mouth, within TP's 67 degrees)
  if (cLib_distanceAngleS(b->shape_angle.y, static_cast<s16>(out + 0x8000)) >
      0x3000) {
    return false;
  }
  ::dComIfGp_setDoStatus(::BUTTON_STATUS_ENTER, 0);
  if (!b->doTrigger()) {
    return false;
  }
  // the mouth's middle: the wall is a square of two triangles, so the middle
  // of the hit triangle's longest side
  cXyz mid = lin.GetCross();
  if (dBgW_Base* base = bg.GetBgWBasePointer(lin)) {
    cXyz p[3];
    base->GetTriPnt(lin, &p[0], &p[1], &p[2]);
    f32 longest = 0.0f;
    for (int i = 0; i < 3; ++i) {
      const cXyz d = p[i] - p[(i + 1) % 3];
      if (d.abs2() > longest) {
        longest = d.abs2();
        mid = (p[i] + p[(i + 1) % 3]) * 0.5f;
      }
    }
  }
  b->deleteEquipItem(FALSE);
  b->shape_angle.y = b->current.angle.y = static_cast<s16>(out + 0x8000);
  b->current.pos.x = mid.x + 35.0f * cM_ssin(out);
  b->current.pos.z = mid.z + 35.0f * cM_scos(out);
  s_crawl_enter = 120;
  b->procCrawlStart_init();
  ::zm::Dev("crawl: Enter at a TP hole ({:.0f}, {:.0f}, {:.0f})", mid.x, mid.y,
            mid.z);
  return true;
}
