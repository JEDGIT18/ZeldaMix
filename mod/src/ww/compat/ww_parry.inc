// WW's parry against TP's enemies (main's picks 2026-11-21). Included in
// player_tu.cpp after the player code. At global scope: it opens namespaces zm
// and ww itself.
//
// WW's own code does the parry: d_a_player_battle.inc setSpecialBattle shows
// the chance (dActStts_PARRY_e) while he is locked on to an enemy whose window
// is open, not guarding, sword in hand, within its reach; changeSpecialBattle
// takes A into the jump over (procBtJump -> BtJumpCut) or the roll around
// (procBtRoll -> BtRollCut); setLightSaver flashes the blade green
// (LIGHTSAVER01) with a rumble. The windows come from TP's enemies
// (tp_parry.cpp; WW's hop, procBtVerticalJump, isn't offered: TP's tail spins
// carry the enemy through him, so they get the jump). The moves follow the
// enemy (main 2026-11-21, after critic r2: aiming once at a predicted spot
// missed the lizards' sword rolls 0 of 15 - the attack carries them on into the
// knife / axe lunge - and the Darknut's rolls 0 of 4): zm_parry_track, called
// by port rules at the top of procBtRoll / procBtJump / procBtRollCut /
// procBtJumpCut, re-aims WW's own move every frame at where the enemy is NOW -
// the roll's circle through him and the point behind it, the jump's speed to
// come down over it at the top of the jump -, and zm_parry_cut_aim (end of the
// cut inits) turns him to face it; during the cut's swing he keeps it in reach.
//
// Here (port rules call these):
// - zm_parry_prompt: the chance as TP shows it on A - the parry label
//   (sheets/buttons.json "parry"), emphasised like TP's Finish -, and WW's
//   chance sound JA_SE_SP_ATTACK_ON when it comes up (WW's HUD plays it:
//   d_meter.cpp dMeter_actionChange; WW's HUD doesn't run here).
// - zm_parry_start: trace. ZmParryGuard: the enemy being parried can't hurt
//   him (nor count the hit); any other hit by an attacking enemy ends that
//   attack's chance (TpParrySpend).
// The parry cuts report TP's own skill cut types to TP's enemies
// (sheets/cut_types.json: BtJumpCut = CUT_TYPE_HEAD_JUMP (Helm Splitter) - TP's
// finisher for Bokoblin / Bulblin / Stalfos (ZmParryCutType) -, BtRollCut =
// CUT_TYPE_TWIRL (Back Slice)) and hit with WW's finisher class, which TP
// Link's power turns into TP's 3 (30 damage: Back Slice / Helm Splitter's own).
//
// Lab: ZM_DEV_PARRYTRACE=1 (prompt on / off, the move, its tracking each frame,
// "parry result" = did the cut touch the parried enemy, its health),
// ZM_DEV_PARRYAUTO=N (A pressed N frames after the chance can be taken -
// scripted proof only; ZM_DEV_PARRYAUTOROW=text: only attacks whose name has
// it), ZM_DEV_PARRYTUNE="jump_short,roll_reach" (the jump comes down this far
// short of the enemy's centre, default 0 = WW's; the roll cut keeps him within
// this of it, default the window's body_r + 10), ZM_DEV_PARRYCAMTRACE (below),
// ZM_DEV_PARRYFOE / ZM_DEV_PARRYFOEFULL / ZM_DEV_PARRYLABELS (tp_parry.cpp).

namespace ww {
void ZmParryCamTrace(daPy_lk_c* b, u8 start);  // (below)
namespace {
u32 s_parry_shown_at = 0xFFFFFFF0u;  // g_Counter frame of the last chance shown
// Dev: the parry trace is on (ZM_DEV_PARRYTRACE).
bool s_parry_trace = std::getenv("ZM_DEV_PARRYTRACE") != nullptr;
// the TP cut type this jump parry reports (0: the sheet's)
u8 s_parry_jump_cut = 0;
// the enemy this parry dodges
fpc_ProcID s_parry_target = fpcM_ERROR_PROCESS_ID_e;
// Link -> it at the A press: "behind it" is further along this (a spinning
// enemy's facing means nothing, and TP's enemies turn to face him as he goes
// round)
s16 s_parry_dir = 0;
// the window's body_r at the A press: how far behind it the roll ends
f32 s_parry_body_r = 125.0f;
// The parried attack's name and the enemy's health at the A press (for the
// trace's result).
const char* s_parry_what = "";
int s_parry_health0 = 0;
// the cut's sword touched the parried enemy (any of its colliders: body,
// shield, armour)
bool s_parry_contact = false;
int s_parry_track_n = 0;  // frames of the move (trace)
// The lab's ZM_DEV_PARRYTUNE values (see the file comment), read once into
// kTune.
struct ParryTune {
  f32 jump_short = 0.0f;
  f32 roll_reach = -1.0f;  // (< 0: body_r + 10)
};
const ParryTune kTune = [] {
  ParryTune t;
  if (const char* v = std::getenv("ZM_DEV_PARRYTUNE")) {
    std::sscanf(v, "%f,%f", &t.jump_short, &t.roll_reach);
  }
  return t;
}();

// The parry move's own frames: from A (BtJump / BtRoll / BtVerticalJump)
// through its cut, until he lands
bool ZmParryMove(const daPy_lk_c* b) {
  const int p = static_cast<int>(b->mCurProc);
  return p == daPy_lk_c::daPyProc_BT_JUMP_e ||
         p == daPy_lk_c::daPyProc_BT_JUMP_CUT_e ||
         p == daPy_lk_c::daPyProc_BT_ROLL_e ||
         p == daPy_lk_c::daPyProc_BT_ROLL_CUT_e ||
         p == daPy_lk_c::daPyProc_BT_VERTICAL_JUMP_e ||
         p == daPy_lk_c::daPyProc_BT_VERTICAL_JUMP_CUT_e;
}
}  // namespace

// The chance shows this frame or the last (tp_parry.cpp: TP's "Chance" label
// reads "Parry" then)
bool ZmParryChanceShown() {
  return static_cast<u32>(g_Counter.mCounter0) - s_parry_shown_at <= 1;
}

void zm_parry_prompt(daPy_lk_c* b, const fopAc_ac_c* enemy) {
  const ::zm::ParryWindow& w = ::zm::TpParryWindow(enemy);
  const u32 now = static_cast<u32>(g_Counter.mCounter0);
  const bool fresh = now - s_parry_shown_at > 1;
  s_parry_shown_at = now;
  // TP's A label for it, emphasised (as TP Link's Finish / Helm Splitter)
  ::dComIfGp_setDoStatus(ZmTpButtonStatus(dActStts_PARRY_e),
                         ::BUTTON_STATUS_FLAG_EMPHASIS);
  if (fresh) {
    mDoAud_seStart(JA_SE_SP_ATTACK_ON);  // WW's chance sound (d_meter.cpp:2234)
    if (s_parry_trace) {
      ::zm::Dev(
          "parry: chance ON vs {} ({}) type {} frame {:.1f} [{:.0f},{:.0f}) dist {:.0f} reach {:.0f} | A label {:#x}, SE {:#x}",
          w.what, static_cast<int>(::fopAcM_GetID(enemy)),
          static_cast<int>(w.type), w.now, w.start, w.end,
          ::fopAcM_searchActorDistanceXZ(b, enemy), w.max_dis,
          static_cast<int>(ZmTpButtonStatus(dActStts_PARRY_e)),
          static_cast<u32>(JA_SE_SP_ATTACK_ON));
    }
  }
  // Lab: press A for the script, N frames after the chance can be taken (start
  // <= now)
  static const int kAuto = [] {
    const char* v = std::getenv("ZM_DEV_PARRYAUTO");
    return v ? std::atoi(v) : -1;
  }();
  // (only attacks whose name has this)
  static const char* s_auto_row = std::getenv("ZM_DEV_PARRYAUTOROW");
  if (kAuto >= 0 && w.now >= w.start + static_cast<f32>(kAuto) &&
      (s_auto_row == nullptr || std::strstr(w.what, s_auto_row) != nullptr)) {
    b->mItemTrigger |= daPy_lk_c::BTN_A;
    if (s_parry_trace) {
      ::zm::Dev("parry: lab A pressed at frame {:.1f}", w.now);
    }
  }
}

cXyz ZmParryBody(const ::fopAc_ac_c* e);  // (below)
namespace {
// Returns the distance from `a` to `b` across the ground (x and z); below.
f32 ZmXz(const cXyz& a, const cXyz& b);
}  // namespace
void zm_parry_start(daPy_lk_c* b, const fopAc_ac_c* enemy) {
  const ::zm::ParryWindow& w = ::zm::TpParryWindow(enemy);
  s_parry_jump_cut = w.type == 1 ? w.jump_cut : 0;
  s_parry_target = ::fopAcM_GetID(enemy);
  s_parry_dir = cLib_targetAngleY(&b->current.pos, &enemy->current.pos);
  s_parry_body_r = w.body_r > 0.0f ? w.body_r : 125.0f;
  s_parry_what = w.what;
  s_parry_health0 = enemy->health;
  s_parry_contact = false;
  s_parry_track_n = 0;
  // Ganondorf's duel: its ring hurts whoever touches it (WW's damage wall), and
  // WW rolls round on his stick's side (right by default) whatever stands
  // there: the other side, when only that one is free
  if (w.type == 2 && ::zm::TpParryGndDuel(enemy)) {
    const cXyz enemy_pos = ZmParryBody(enemy);
    const f32 l = ZmXz(b->current.pos, enemy_pos) + s_parry_body_r;
    const auto blocked = [&](bool left) {
      const s16 y = static_cast<s16>(s_parry_dir + (left ? 0x4000 : -0x4000));
      cXyz from(b->current.pos.x + 0.5f * l * cM_ssin(s_parry_dir),
                b->current.pos.y + 60.0f,
                b->current.pos.z + 0.5f * l * cM_scos(s_parry_dir));
      cXyz to(from.x + (0.5f * l + 60.0f) * cM_ssin(y), from.y,
              from.z + (0.5f * l + 60.0f) * cM_scos(y));
      b->mLinkLinChk.Set(&from, &to, nullptr);
      return dComIfG_Bgsp()->LineCross(&b->mLinkLinChk) != FALSE;
    };
    const bool left = b->mDirection == daPy_lk_c::DIR_LEFT;
    if (blocked(left) && !blocked(!left)) {
      b->mDirection = left ? daPy_lk_c::DIR_RIGHT : daPy_lk_c::DIR_LEFT;
      ::zm::Dev("parry: a wall on his {} side, rolls round the other",
                left ? "left" : "right");
    }
  }
  ZmParryCamTrace(b, w.type);
  ::zm::Dev(
      "parry: A -> {} vs {} ({}) frame {:.1f} [{:.0f},{:.0f}) height {:.0f} bodyR {:.0f} from proc {}",
      w.type == 1   ? "jump over (BtJump)"
      : w.type == 2 ? "roll around (BtRoll)"
      : w.type == 3 ? "hop (BtVerticalJump)"
                    : "?",
      w.what, static_cast<int>(::fopAcM_GetID(enemy)), w.now, w.start, w.end,
      w.height, w.body_r, static_cast<int>(b->mCurProc));
}

namespace {
// Returns the enemy this parry dodges; null when none or gone.
const ::fopAc_ac_c* ZmParryEnemy() {
  return s_parry_target != fpcM_ERROR_PROCESS_ID_e
             ? ::fopAcM_SearchByID(s_parry_target)
             : nullptr;
}
f32 ZmXz(const cXyz& a, const cXyz& b) {
  return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z));
}
// Returns how close the roll cut keeps him to the enemy (ZM_DEV_PARRYTUNE,
// else the window's body_r + 10).
f32 ZmRollReach() {
  return kTune.roll_reach >= 0.0f ? kTune.roll_reach : s_parry_body_r + 10.0f;
}
// over it (ZM_DEV_PARRYTUNE: short of its centre)
cXyz ZmJumpAim(const cXyz& enemy_pos) {
  cXyz aim = enemy_pos;
  aim.x -= kTune.jump_short * cM_ssin(s_parry_dir);
  aim.z -= kTune.jump_short * cM_scos(s_parry_dir);
  return aim;
}

// BtRoll: WW turns him m34D6 += (the drop of m34D4) about a centre m35A0 away,
// each frame until the roll animation ends (then the cut). Here, before WW's
// step, the circle is laid through where he is and the point behind the enemy
// NOW (body_r past it, along Link -> it at the A press), so that the turn still
// to come - WW's own steps of m34D4, counted over the frames its animation has
// left - ends there.
void ZmParryTrackRoll(daPy_lk_c* b, const cXyz& enemy_pos) {
  J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
  const auto& hio = b->m_HIO->mBattle.mBRoll.m;
  // procBtRoll turns, then starts the cut once the animation has stopped (rate
  // 0): this call, the ones while the animation runs, and the one that sees it
  // stopped
  static const int kExtra = [] {
    const char* v = std::getenv("ZM_DEV_PARRYROLLN");
    return v ? std::atoi(v) : 1;
  }();
  const int n = fc.getRate() < 0.01f
                    ? 1
                    : static_cast<int>(std::ceil(
                          (static_cast<f32>(fc.getEnd()) - fc.getFrame()) /
                          fc.getRate())) +
                          kExtra;
  s16 v = b->mProcVar2.m34D4;
  for (int i = 0; i < n; ++i) {
    cLib_addCalcAngleS(&v, 0, hio.field_0x4, hio.field_0x0, hio.field_0x2);
  }
  // the turn still to come (signed as WW's)
  const int phi = static_cast<int>(b->mProcVar2.m34D4) - static_cast<int>(v);
  const cXyz link_pos = b->current.pos;
  const f32 reach = s_parry_body_r;
  const cXyz target(enemy_pos.x + reach * cM_ssin(s_parry_dir), link_pos.y,
                    enemy_pos.z + reach * cM_scos(s_parry_dir));
  const f32 dx = target.x - link_pos.x, dz = target.z - link_pos.z,
            dist = std::sqrt(dx * dx + dz * dz);
  ++s_parry_track_n;
  if (s_parry_trace) {
    ::zm::Dev(
        "parry track: roll {} anim {:.1f}/{} turn left {:.0f} deg in {} -> behind it {:.0f} away, it is {:.0f} away",
        s_parry_track_n, fc.getFrame(), static_cast<int>(fc.getEnd()),
        static_cast<f32>(phi) * (180.0f / 32768.0f), n, dist,
        ZmXz(link_pos, enemy_pos));
  }
  // (its last step: the cut keeps him in reach)
  if (std::abs(phi) < 0x80 || dist < 1.0f) {
    return;
  }
  const f32 half =
      static_cast<f32>(std::abs(phi)) * (3.14159265f / 32768.0f) * 0.5f;
  const f32 r = dist / (2.0f * std::sin(half));
  const f32 h = r * std::cos(half);
  const f32 mx = 0.5f * (link_pos.x + target.x),
            mz = 0.5f * (link_pos.z + target.z), nx = -dz / dist,
            nz = dx / dist;
  for (int sgn = 1; sgn >= -1; sgn -= 2) {
    const f32 cx = mx + static_cast<f32>(sgn) * h * nx,
              cz = mz + static_cast<f32>(sgn) * h * nz;
    const s16 a0 = cM_atan2s(link_pos.x - cx, link_pos.z - cz);
    const s16 d =
        static_cast<s16>(cM_atan2s(target.x - cx, target.z - cz) - a0);
    if ((d > 0) == (phi > 0) || sgn == -1) {
      b->m35A0 = r;
      b->mProcVar3.m34D6 = a0;
      break;
    }
  }
}

// BtJump: WW gives him the speed to be over the enemy at the top of the jump
// (where the cut starts: speed.y under -gravity), from where it was at the A
// press. Here, each frame, the rest of the way to where it is now.
void ZmParryTrackJump(daPy_lk_c* b, const cXyz& enemy_pos) {
  // (still on the ground: WW's take-off frame)
  if (b->mProcVar6.m3570 != 1) {
    return;
  }
  const f32 g = -b->gravity;
  if (g <= 0.0f || b->speed.y < g) {
    return;  // the cut starts this frame
  }
  const int k = static_cast<int>((b->speed.y - g) / g) + 1;  // moves before it
  const cXyz link_pos = b->current.pos;
  const cXyz aim = ZmJumpAim(enemy_pos);
  const f32 d = ZmXz(link_pos, aim);
  if (d > 5.0f) {
    b->current.angle.y = b->shape_angle.y = cLib_targetAngleY(&link_pos, &aim);
  }
  const f32 old = b->mNormalSpeed;
  b->mNormalSpeed = d / static_cast<f32>(k);
  ++s_parry_track_n;
  if (s_parry_trace) {
    ::zm::Dev(
        "parry track: jump {} it is {:.0f} away, top in {} frames: speed {:.1f} -> {:.1f}",
        s_parry_track_n, d, k, old, b->mNormalSpeed);
  }
}
}  // namespace

// Where it is: the middle of its feet and its head (TP's eyePos) - a lunging
// lizard's body is well ahead of its feet
cXyz ZmParryBody(const ::fopAc_ac_c* e) {
  cXyz c;
  if (::zm::TpParryBody(e, &c)) {
    return c;
  }
  return cXyz(0.5f * (e->current.pos.x + e->eyePos.x), e->current.pos.y,
              0.5f * (e->current.pos.z + e->eyePos.z));
}

// Top of WW's parry procs (port rules): the move follows the enemy being
// parried
void zm_parry_track(daPy_lk_c* b) {
  const ::fopAc_ac_c* e = ZmParryEnemy();
  if (e == nullptr) {
    return;
  }
  const cXyz enemy_pos = ZmParryBody(e);
  const cXyz link_pos = b->current.pos;
  switch (static_cast<int>(b->mCurProc)) {
    case daPy_lk_c::daPyProc_BT_ROLL_e: ZmParryTrackRoll(b, enemy_pos); break;
    case daPy_lk_c::daPyProc_BT_JUMP_e: ZmParryTrackJump(b, enemy_pos); break;
    case daPy_lk_c::daPyProc_BT_ROLL_CUT_e: {
      // WW turns him toward m370C through the cut (it was the roll's centre)
      b->m370C = enemy_pos;
      // its swing (WW's first cut animation): in reach of it
      const f32 d = ZmXz(link_pos, enemy_pos), want = ZmRollReach();
      if (b->mProcVar2.m34D4 == 0 && d > want) {
        // (faster than a lunge carries it away: 25 a frame)
        const f32 step = std::min(d - want, 45.0f) / d;
        b->current.pos.x += (enemy_pos.x - link_pos.x) * step;
        b->current.pos.z += (enemy_pos.z - link_pos.z) * step;
      }
      if (s_parry_trace) {
        ::zm::Dev("parry track: roll cut {:.0f} from it -> {:.0f} | {}", d,
                  ZmXz(b->current.pos, enemy_pos), ::zm::TpParryState(e));
      }
      break;
    }
    case daPy_lk_c::daPyProc_BT_JUMP_CUT_e: {
      // its swing (the hang, until the cut's last hit frame): over it, as it
      // moves
      if (b->mProcVar6.m3570 != 0) {
        break;
      }
      J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
      const cXyz aim = ZmJumpAim(enemy_pos);
      const f32 d = ZmXz(link_pos, aim);
      if (fc.getFrame() < b->m_HIO->mBattle.mBJump.m.field_0x48 && d > 10.0f) {
        b->current.angle.y = cLib_targetAngleY(&link_pos, &aim);
        if (d > 40.0f) {
          b->shape_angle.y = b->current.angle.y;
        }
        b->mNormalSpeed = std::min(d, 30.0f);
      } else {
        b->mNormalSpeed = 0.0f;
      }
      if (s_parry_trace) {
        ::zm::Dev(
            "parry track: jump cut anim {:.1f} it is {:.0f} away, speed {:.1f}, {:.0f} over its feet | {}",
            fc.getFrame(), d, b->mNormalSpeed, link_pos.y - e->current.pos.y,
            ::zm::TpParryState(e));
      }
      break;
    }
    default: break;
  }
}

// In procBtRoll after its facing (port rule): he faces the enemy as he goes
// round it (WW faces the roll's centre, where the enemy stood; the centre of a
// circle laid to follow it is elsewhere - he ended facing away and the cut
// swung him round at once)
void zm_parry_roll_face(daPy_lk_c* b) {
  // (not on its last frame: the cut's init picks its left / right animation
  // from his facing against his travel - WW's own facing keeps that pick the
  // roll's direction; with this one it flipped and the Dynalfos roll cuts
  // missed 0/12)
  if (b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e].getRate() < 0.01f) {
    return;
  }
  if (const ::fopAc_ac_c* e = ZmParryEnemy()) {
    const cXyz enemy_pos = ZmParryBody(e);
    b->shape_angle.y = cLib_targetAngleY(&b->current.pos, &enemy_pos);
  }
}

// WW offers the chance during his own cuts only in its Ganondorf's tower
// (d_a_player_battle.inc setSpecialBattle(TRUE), called by every cut proc):
// TP's Ganondorf duel (port rule)
bool zm_parry_ganon(const daPy_lk_c* b) {
  return b->mpAttnActorLockOn != nullptr &&
         ::zm::TpParryGndDuel(b->mpAttnActorLockOn);
}

// End of WW's cut inits (port rules): he faces the enemy where it is now
void zm_parry_cut_aim(daPy_lk_c* b) {
  const ::fopAc_ac_c* e = ZmParryEnemy();
  if (e == nullptr) {
    return;
  }
  const cXyz enemy_pos = ZmParryBody(e);
  const s16 to = cLib_targetAngleY(&b->current.pos, &enemy_pos);
  const f32 d = ZmXz(b->current.pos, enemy_pos);
  const f32 off = static_cast<f32>(static_cast<s16>(to - b->shape_angle.y)) *
                  (180.0f / 32768.0f);
  if (b->mCurProc == daPy_lk_c::daPyProc_BT_ROLL_CUT_e) {
    b->m370C = enemy_pos;
    b->shape_angle.y = to;
    // (WW: sideways, the way he rolled)
    b->current.angle.y = static_cast<s16>(to + b->mProcVar6.m3570 * 0x4000);
  } else if (d > 30.0f) {
    b->shape_angle.y = b->current.angle.y = to;
  }
  if (s_parry_trace) {
    ::zm::Dev(
        "parry cut: {} starts {:.0f} from {} (roll reach {:.0f}), facing off by {:.0f} deg -> faces it, {:.0f} over its feet | {}",
        b->mCurProc == daPy_lk_c::daPyProc_BT_ROLL_CUT_e ? "roll cut"
                                                         : "jump cut",
        d, s_parry_what, ZmRollReach(), off,
        b->current.pos.y - e->current.pos.y, ::zm::TpParryState(e));
  }
}

// After the sheet's cut type (ww_body.inc): a jump parry on a Bokoblin /
// Bulblin reports TP's finisher, not the Helm Splitter (main's pick: TP kills
// them outright on HEAD_JUMP, which TP only allows after a shield-attack stun)
void ZmParryCutType(::daAlink_c* alink, daPy_lk_c* b) {
  if (b->mCurProc == daPy_lk_c::daPyProc_BT_JUMP_CUT_e &&
      s_parry_jump_cut != 0) {
    alink->mCutType = s_parry_jump_cut;
  }
}

// Before his execute (ww_body.inc): the enemy being parried can't hurt him from
// the A press until he lands (main's pick 2026-11-21: in WW the move carries
// him clear of the swing; TP's hit volumes are bigger and stay on longer). Only
// that enemy, only the parry move's frames; other enemies still hit. Traced.
// Lab ZM_DEV_PARRYCAMTRACE=1: every frame from the A press until 1.5 s after he
// lands - his head top and feet on the screen as it was drawn (the view's own
// projection: x, y -1..1 at the window's edges), the margin of the nearer one
// to the edge (1 = centre, 0 = edge, < 0 off), the view's yaw and its change;
// then a summary of the move. =2: the same for every frame he is locked on (the
// lock-on strafe check). Read before his execute: the last drawn view with his
// position of that frame.
namespace {
// The camera trace of one parry move: its frames, the landing's frame, the
// worst margin and the peak yaw change and their frames, the move.
struct CamTrace {
  bool on = false;
  int frame = 0, land = -1;
  f32 worst = 2.0f;
  int worst_at = 0;
  f32 peak = 0.0f;
  int peak_at = 0;
  f32 last_yaw = 0.0f;
  bool has_yaw = false;
  const char* what = "";
  u8 move = 0;
};
// The trace now (`on`: a move is traced).
CamTrace s_ct;
// Projects `p` with view `v`: `x` and `y` get its place on the screen (-1..1
// at its edges). Returns false when `p` is behind the eye.
bool ZmNdc(const ::view_class* v, const cXyz& p, f32* x, f32* y) {
  const auto& m = v->projViewMtx;
  const f32 cx = m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z + m[0][3];
  const f32 cy = m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z + m[1][3];
  const f32 w = m[3][0] * p.x + m[3][1] * p.y + m[3][2] * p.z + m[3][3];
  if (w <= 0.001f) {
    return false;
  }
  *x = cx / w;
  *y = cy / w;
  return true;
}
// Logs the summary of the traced move and ends its trace.
void ZmParryCamSummary() {
  ::zm::Dev(
      "parrycam: SUMMARY {} vs {}: {} frames ({} to the landing), worst margin {:.2f} at frame {}, peak yaw change "
      "{:.1f} deg/frame ({:.0f} deg/s) at frame {} -> {}",
      s_ct.move == 1   ? "jump"
      : s_ct.move == 2 ? "roll"
                       : "?",
      s_ct.what, s_ct.frame, s_ct.land, s_ct.worst, s_ct.worst_at, s_ct.peak,
      s_ct.peak * 30.0f, s_ct.peak_at,
      s_ct.worst > 0.05f && s_ct.peak <= 4.0f ? "PASS" : "FAIL");
  s_ct.on = false;
}
}  // namespace

// The camera trace (see ZmParryGuard): `start`, the move's type at the A
// press, starts one; 0, before each execute, logs the frame.
void ZmParryCamTrace(daPy_lk_c* b, u8 start) {
  static const int kMode = [] {
    const char* v = std::getenv("ZM_DEV_PARRYCAMTRACE");
    return v ? std::atoi(v) : 0;
  }();
  if (kMode == 0) {
    return;
  }
  if (start != 0) {  // the A press (zm_parry_start: the move's type)
    if (s_ct.on) {
      ZmParryCamSummary();
    }
    const f32 last_yaw = s_ct.last_yaw;
    const bool has_yaw = s_ct.has_yaw;
    s_ct = CamTrace{};
    s_ct.on = true;
    s_ct.what = s_parry_what;
    s_ct.move = start;
    s_ct.last_yaw = last_yaw;
    s_ct.has_yaw = has_yaw;
    return;
  }
  ::dAttention_c* attn = ::dComIfGp_getAttention();
  const bool locked = attn != nullptr && attn->Lockon();
  if (!s_ct.on && !(kMode == 2 && locked)) {
    s_ct.has_yaw = false;
    return;
  }
  const ::view_class* v = ::dComIfGd_getView();
  if (v == nullptr) {
    return;
  }
  f32 hx = 9, hy = 9, fx = 9, fy = 9;
  const bool h_ok = ZmNdc(v, b->mHeadTopPos, &hx, &hy),
             f_ok = ZmNdc(v, b->current.pos, &fx, &fy);
  const f32 mh = h_ok ? 1.0f - std::max(std::fabs(hx), std::fabs(hy)) : -1.0f;
  const f32 mf = f_ok ? 1.0f - std::max(std::fabs(fx), std::fabs(fy)) : -1.0f;
  const f32 margin = std::min(mh, mf);
  const f32 yaw =
      static_cast<f32>(cM_atan2s(v->lookat.eye.x - v->lookat.center.x,
                                 v->lookat.eye.z - v->lookat.center.z)) *
      (180.0f / 32768.0f);
  f32 dyaw = 0.0f;
  if (s_ct.has_yaw) {
    dyaw = yaw - s_ct.last_yaw;
    if (dyaw > 180.0f) {
      dyaw -= 360.0f;
    }
    if (dyaw < -180.0f) {
      dyaw += 360.0f;
    }
  }
  s_ct.last_yaw = yaw;
  s_ct.has_yaw = true;
  const bool moving = ZmParryMove(b);
  if (s_ct.on) {
    if (!moving && s_ct.land < 0) {
      s_ct.land = s_ct.frame;
    }
    if (margin < s_ct.worst) {
      s_ct.worst = margin;
      s_ct.worst_at = s_ct.frame;
    }
    if (s_ct.frame > 0 && std::fabs(dyaw) > s_ct.peak) {
      s_ct.peak = std::fabs(dyaw);
      s_ct.peak_at = s_ct.frame;
    }
  }
  // his facing as drawn (the last frame): shape angle, the centre and chest
  // joints' x / z axes (degrees), the enemy's way
  f32 jc0 = 0, jc2 = 0, jk0 = 0, jk2 = 0, to_e = 0;
  if (b->mpCLModel != nullptr) {
    MtxP mc = b->mpCLModel->getAnmMtx(1), mk = b->mpCLModel->getAnmMtx(4);
    const f32 k = 180.0f / 32768.0f;
    jc0 = static_cast<f32>(cM_atan2s(mc[0][0], mc[2][0])) * k;
    jc2 = static_cast<f32>(cM_atan2s(mc[0][2], mc[2][2])) * k;
    jk0 = static_cast<f32>(cM_atan2s(mk[0][0], mk[2][0])) * k;
    jk2 = static_cast<f32>(cM_atan2s(mk[0][2], mk[2][2])) * k;
  }
  if (const ::fopAc_ac_c* e = ZmParryEnemy()) {
    const cXyz enemy_pos = ZmParryBody(e);
    to_e = static_cast<f32>(cLib_targetAngleY(&b->current.pos, &enemy_pos)) *
           (180.0f / 32768.0f);
  }
  ::zm::Dev(
      "parrycam: {} {} proc {:#x} head ({:.2f},{:.2f}) feet ({:.2f},{:.2f}) margin {:.2f} yaw {:.1f} d {:.1f} cam {} lock {} | "
      "face {:.1f} ctrj {:.1f},{:.1f} chestj {:.1f},{:.1f} toE {:.1f} anim {:.1f}",
      s_ct.on ? (moving ? "move" : "after") : "lock", s_ct.on ? s_ct.frame : 0,
      static_cast<int>(b->mCurProc), hx, hy, fx, fy, margin, yaw, dyaw,
      ::zm::WwLockonParryMode(), static_cast<int>(locked),
      static_cast<f32>(b->shape_angle.y) * (180.0f / 32768.0f), jc0, jc2, jk0,
      jk2, to_e, b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e].getFrame());
  if (s_ct.on) {
    ++s_ct.frame;
    // 1.5 s after the landing
    if (s_ct.land >= 0 && s_ct.frame - s_ct.land > 45) {
      ZmParryCamSummary();
    }
  }
}

void ZmParryGuard(daPy_lk_c* b) {
  ZmParryCamTrace(b, 0);
  // did the cut touch it (TP's hits of the last frame, read before his execute)
  static int s_result_in = -1;
  static fpc_ProcID s_result_id = fpcM_ERROR_PROCESS_ID_e;
  if (s_parry_target != fpcM_ERROR_PROCESS_ID_e) {
    for (int i = 0; i < 3; ++i) {
      const ::fopAc_ac_c* hit =
          b->mAtCps[i].ChkAtHit() ? b->mAtCps[i].GetAtHitAc() : nullptr;
      if (hit != nullptr && ::fopAcM_GetID(hit) == s_parry_target &&
          !s_parry_contact) {
        s_parry_contact = true;
        if (s_parry_trace) {
          ::zm::Dev("parry: cut touched {} ({}) in proc {:#x}", s_parry_what,
                    static_cast<int>(s_parry_target),
                    static_cast<int>(b->mCurProc));
        }
      }
    }
  }
  if (s_parry_target != fpcM_ERROR_PROCESS_ID_e && !ZmParryMove(b)) {
    s_result_in = 10;  // (its health drops in its own execute, after the hit)
    s_result_id = s_parry_target;
    s_parry_target = fpcM_ERROR_PROCESS_ID_e;
  }
  if (s_result_in >= 0 && s_result_in-- == 0 && s_parry_trace) {
    const ::fopAc_ac_c* e = ::fopAcM_SearchByID(s_result_id);
    ::zm::Dev("parry result: vs {} ({}): contact {}, health {} -> {}",
              s_parry_what, static_cast<int>(s_result_id),
              s_parry_contact ? "YES" : "no", s_parry_health0,
              e != nullptr ? static_cast<int>(e->health) : -1);
  }
  // (all through the move, his body's hit or not: Aeralfos threw him on a
  // blade's hit that his body never saw)
  if (s_parry_target != fpcM_ERROR_PROCESS_ID_e) {
    ::zm::TpParryClearHits(::fopAcM_SearchByID(s_parry_target));
  }
  if (!b->mCyl.ChkTgHit()) {
    return;
  }
  const ::fopAc_ac_c* a = b->mCyl.GetTgHitAc();
  if (a == nullptr) {
    return;
  }
  if (s_parry_target != fpcM_ERROR_PROCESS_ID_e &&
      ::fopAcM_GetID(a) == s_parry_target) {
    ::dCcD_GObjInf* at = b->mCyl.GetTgHitGObj();
    ::zm::Dev(
        "parry: hit by the parried enemy ({}) ignored in proc {:#x} (atp {}), its attack collider told no hit",
        static_cast<int>(s_parry_target), static_cast<int>(b->mCurProc),
        static_cast<int>(at != nullptr ? at->GetAtAtp() : -1));
    // nor a hit on its side (the Dynalfos' spin starts its follow-up off a hit:
    // d_a_e_mf.cpp:1473-1475); TP's actors read their attack collider's hit in
    // their next execute, after Link's
    if (at != nullptr) {
      at->ClrAtHit();
    }
    b->mCyl.ClrTgHit();
    return;
  }
  // its attack landed (on him or his shield): no chance for the rest of that
  // attack (tp_parry.cpp)
  ::zm::TpParrySpend(a);
}

// Lab, once a frame (WwLabSetup): tp_parry.cpp's spawn / label dump / window
// trace; the prompt going away and the parry procs as they change
void ZmParryLab(const ::fopAc_ac_c* link, daPy_lk_c* b) {
  ::zm::TpParryLab(link);
  if (!s_parry_trace || b == nullptr) {
    return;
  }
  static bool s_on = false;
  const bool on = static_cast<u32>(g_Counter.mCounter0) - s_parry_shown_at <= 1;
  if (s_on && !on) {
    ::zm::Dev("parry: chance off");
  }
  s_on = on;
  static int s_proc = -1;
  const int p = static_cast<int>(b->mCurProc);
  if (p != s_proc &&
      ((p >= daPy_lk_c::daPyProc_BT_JUMP_e &&
        p <= daPy_lk_c::daPyProc_BT_VERTICAL_JUMP_LAND_e) ||
       (s_proc >= daPy_lk_c::daPyProc_BT_JUMP_e &&
        s_proc <= daPy_lk_c::daPyProc_BT_VERTICAL_JUMP_LAND_e))) {
    ::zm::Dev(
        "parry: proc {:#x} -> {:#x} pos ({:.0f},{:.0f},{:.0f}) at atp {} type {:#x} hit {}",
        s_proc, p, b->current.pos.x, b->current.pos.y, b->current.pos.z,
        static_cast<int>(b->mAtCps[0].GetAtAtp()),
        static_cast<u32>(b->mAtCps[0].GetAtType()),
        static_cast<int>(b->mAtCps[0].ChkAtHit() != 0));
  }
  s_proc = p;
}

// Lab ZM_DEV_GNDDUEL=1 (stage D_MN09B): straight to Ganondorf's sword duel the
// way TP restarts it after a death in it - the dungeon switch his duel intro
// sets (d_a_b_gnd.cpp:3276), then TP's own room restart (startRestartRoom,
// d_a_alink.cpp:13583): he starts on foot (d_a_b_gnd.cpp:4961, 3914-3940). Runs
// whoever is Link (hooks.cpp, every frame). ZM_DEV_RESTART=frames,count,mode:
// TP's room restart (any stage) that many frames after Link's start, `count`
// times; start mode 2 = on Epona again, 0 = on foot, -1 = the stage entered
// again (scene change crash check, 2026-11-24).
void ZmRestartLab(::daAlink_c* a) {
  static const char* s_v = std::getenv("ZM_DEV_RESTART");
  static int s_frames = 0, s_count = 1, s_mode = 0, s_n = -1;
  if (s_v == nullptr || a == nullptr) {
    return;
  }
  if (s_n < 0) {
    std::sscanf(s_v, "%d,%d,%d", &s_frames, &s_count, &s_mode);
    s_n = 0;
  }
  if (s_count <= 0 || s_n++ < s_frames) {
    return;
  }
  s_n = 0;
  --s_count;
  // (the stage entered again as it was: same start point and layer)
  if (s_mode < 0) {
    ::dComIfGp_setNextStage(::dComIfGp_getStartStageName(),
                            ::dComIfGp_getStartStagePoint(),
                            ::dComIfGp_roomControl_getStayNo(),
                            static_cast<s8>(::dComIfG_play_c::getLayerNo(0)));
  } else {
    ::dStage_restartRoom(::daPy_py_c::setParamData(
                             ::dComIfGs_getRestartRoomNo(), s_mode, 0xC9, 0),
                         0, 0);
  }
  ::zm::Dev("restart lab: TP's room restart, start mode {} ({} left)", s_mode,
            s_count);
}

// The ZM_DEV_GNDDUEL lab (see above ZmRestartLab), after the restart lab.
void ZmDuelLab(::daAlink_c* a) {
  ZmRestartLab(a);
  static const bool kDevGndDuelOn = std::getenv("ZM_DEV_GNDDUEL") != nullptr;
  static int s_wait = 0;
  if (!kDevGndDuelOn || a == nullptr || s_wait < 0 ||
      std::strcmp(::dComIfGp_getStartStageName(), "D_MN09B") != 0) {
    return;
  }
  // (frames before it; 1: 30)
  static const int kWaitFrames =
      std::max(30, std::atoi(std::getenv("ZM_DEV_GNDDUEL")));
  if (s_wait++ < kWaitFrames) {
    return;
  }
  s_wait = -1;
  if (::dComIfGs_isSaveDunSwitch(1)) {
    return;
  }
  ::dComIfGs_onSaveDunSwitch(1);
  ::dStage_restartRoom(
      ::daPy_py_c::setParamData(::dComIfGs_getRestartRoomNo(), 0, 0xC9, 0), 0,
      0);
  ::zm::Dev("gndduel: dungeon switch 1 on, TP's room restart");
}
}  // namespace ww
