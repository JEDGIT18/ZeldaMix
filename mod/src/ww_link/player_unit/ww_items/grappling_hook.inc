// The Grappling Hook's TP side: its stand-in target, its steals, a lab and a
// trace. First the debug-menu stand-ins made for d_a_himo2.cpp end.
#undef mDoHIO_createChild  // (grappling_hook_pre.inc)
#undef mDoHIO_deleteChild

// His Grappling Hook in TP's world (after tww d_a_himo2.cpp in player_unit.cc,
// inside namespace ww). See grappling_hook_pre.inc for the user's picks.

namespace {
// The stand-in Kui WW's hook wraps (search_target's result, himo2's m217C): one
// actor-shaped block, never a TP process. WW reads its position, its parameters
// (0x00FF0000: no preset rope length - procRopeReady_init takes WW's ground
// rule for the hang height; type 0: an ordinary post) and its name (WW's Kui).
alignas(16) u8 g_zm_kui_mem[sizeof(fopAc_ac_c)];
// Returns the stand-in Kui, made on first use.
fopAc_ac_c* ZmKui() {
  static fopAc_ac_c* s_kui = [] {
    std::memset(g_zm_kui_mem, 0, sizeof(g_zm_kui_mem));
    fopAc_ac_c* a = reinterpret_cast<fopAc_ac_c*>(g_zm_kui_mem);
    base_process_class* p = static_cast<base_process_class*>(a);
    p->name = p->profname = fpcNm_KUI_e;
    p->id = static_cast<fpc_ProcID>(0x7E7E0000);
    fopAcM_SetParam(a, 0x00FF0000);
    a->scale.set(1.0f, 1.0f, 1.0f);
    return a;
  }();
  return s_kui;
}
}  // namespace

// The point on a TP Clawshot surface under his aim dot (camera eye through the
// dot, WW's 2200 sight), if it is overhead: facing down (a ceiling, a grate, a
// target plate under a beam) or well above him and not a floor. TP's own test
// for a Clawshot surface (TP Link's checkHookshotStickBG: HSStick polygon on a
// BG that allows it, or Dusklight's "super Clawshot" setting).
fopAc_ac_c* ZmGrappleTarget(himo2_class*, cXyz sight) {
  daPy_lk_c* link = daPy_getPlayerLinkActorClass();
  ::daAlink_c* tp = ::daAlink_getAlinkActorClass();
  if (link == nullptr || tp == nullptr) {
    return nullptr;
  }
  camera_process_class* cam = dComIfGp_getCamera(link->mCameraInfoIdx);
  cXyz eye = *fopCamM_GetEye_p(cam);
  cXyz dir = sight - eye;
  const f32 len = dir.abs();
  if (len < 1.0f) {
    return nullptr;
  }
  cXyz end = sight + dir * (30.0f / len);
  static ::dBgS_ObjLinChk s_lin;
  s_lin.Set(&eye, &end, tp);
  if (!::dComIfG_Bgsp().LineCross(&s_lin)) {
    return nullptr;
  }
  if (!tp->checkHookshotStickBG(s_lin)) {
    return nullptr;
  }
  cM3dGPla pla;
  if (!::dComIfG_Bgsp().GetTriPla(s_lin, &pla)) {
    return nullptr;
  }
  const cXyz p = s_lin.GetCross();
  const cXyz n = *pla.GetNP();
  const f32 above = p.y - link->current.pos.y;
  const f32 flat =
      std::sqrt((p.x - link->current.pos.x) * (p.x - link->current.pos.x) +
                (p.z - link->current.pos.z) * (p.z - link->current.pos.z));
  const bool overhead = n.y <= -0.5f || (above >= 300.0f && n.y < 0.5f);
  if (!overhead || above < 150.0f || flat < 100.0f ||
      (p - link->current.pos).abs() > 2200.0f) {
    return nullptr;
  }
  fopAc_ac_c* kui = ZmKui();
  kui->current.pos = p + n * 5.0f;  // (the rope wraps just off the surface)
  kui->old.pos = kui->home.pos = kui->eyePos = kui->current.pos;
  kui->current.angle.y =
      cM_atan2s(link->current.pos.x - p.x, link->current.pos.z - p.z);
  return kui;
}

namespace {
// WW steals from what TP has of WW's enemies (WW stealItemLeft per enemy:
// Bokoblin 3, Armos 3, Stalfos 3, Darknut 5; TP's Bulblin as WW's Bokoblin),
// each item from that enemy's TP drop table (the enemy id it hands
// fopAcM_createDisappear when it dies). Other TP enemies: nothing to steal (WW:
// stealItemLeft 0).
int ZmStealKind(fopAc_ac_c* e, u8* id) {
  const s16 name = fopAcM_GetName(e);
  // Bokoblin (d_a_e_oc.cpp: 4 for E_OC)
  if (name == ::fpcNm_E_OC_e) {
    *id = 4;
    return 3;
  }
  // Bulblin
  if (name == ::fpcNm_E_RD_e) {
    *id = ::fopAcM_SearchByName(::fpcNm_NPC_COACH_e) != nullptr ? 51 : 11;
    return 3;
  }
  if (name == ::fpcNm_E_AI_e) {
    *id = 0x1E;
    return 3;
  }  // Armos
  if (name == ::fpcNm_E_SF_e) {
    *id = 0x29;
    return 3;
  }  // Stalfos
  if (name == ::fpcNm_B_TN_e) {
    *id = 29;
    return 5;
  }  // Darknut
  return 0;
}
// An enemy his hook struck (by process ID) and the items it has left.
struct ZmStolen {
  fpc_ProcID id = fpcM_ERROR_PROCESS_ID_e;
  u8 left = 0;
};
// The enemies struck so far, a ring: the next entry overwrites the oldest.
ZmStolen g_zm_stolen[32];
int g_zm_stolen_next = 0;

// Takes one item from enemy `e`'s TP drop table, while it has any left to
// steal.
void ZmGrappleSteal(fopAc_ac_c* e) {
  u8 enemy_id = 0;
  const int count = ZmStealKind(e, &enemy_id);
  if (count == 0) {
    ::zm::Dev("grapple hit: {:#x} (nothing to steal)",
              static_cast<u32>(fopAcM_GetName(e)));
    return;
  }
  ZmStolen* s = nullptr;
  for (ZmStolen& x : g_zm_stolen) {
    if (x.id == fopAcM_GetID(e)) {
      s = &x;
    }
  }
  if (s == nullptr) {
    s = &g_zm_stolen[g_zm_stolen_next++ % 32];
    s->id = fopAcM_GetID(e);
    s->left = static_cast<u8>(count);
  }
  if (s->left == 0) {
    ::zm::Dev("grapple hit: {:#x} (stolen out)",
              static_cast<u32>(fopAcM_GetName(e)));
    return;
  }
  --s->left;
  const fpc_ProcID item = ::fopAcM_createItemFromEnemyID(
      enemy_id, &e->current.pos, -1, fopAcM_GetRoomNo(e), nullptr, nullptr,
      nullptr, nullptr);
  ::zm::Dev("grapple steal: {:#x} enemy id {} -> item proc {:#x}, {} left",
            static_cast<u32>(fopAcM_GetName(e)), static_cast<int>(enemy_id),
            static_cast<u32>(item), static_cast<int>(s->left));
}
}  // namespace

// Before each execute of his hook (hosted_item_actors.inc): last frame's hit
// (TP's collision ran since) - a TP enemy struck by the hook gives up an item
// if it has one left (WW cc_at_check: himo2 hit + stealItemLeft)
void ZmHimo2PreExecute(himo2_class* h) {
  if (!h->m2050.ChkAtHit()) {
    return;
  }
  fopAc_ac_c* hit = h->m2050.GetAtHitAc();
  if (hit != nullptr && ::fopAcM_GetGroup(hit) == ::fopAc_ENEMY_e) {
    ZmGrappleSteal(hit);
  }
}

// Lab (once per frame from ZmActorsExecute): ZM_DEV_GRAPPLE=dist,up[,aim] - a
// flat TP Clawshot target (Obj_HsTarget: its collision is Clawshot BG,
// underside facing down) dist ahead of him and up high, 3 s in; aim = 1: while
// he aims the hook (ROPE_SUBJECT) his aim points at its underside (as
// ZM_DEV_AIMAT does for the hookshot)
void ZmGrappleLab() {
  static const char* s_cfg = std::getenv("ZM_DEV_GRAPPLE");
  if (s_cfg == nullptr) {
    return;
  }
  static f32 s_dist = 600.0f, s_up = 500.0f;
  static int s_aim = 0, s_wait = 0;
  static bool s_done = false;
  static cXyz s_target;
  daPy_lk_c* b = daPy_getPlayerLinkActorClass();
  if (b == nullptr) {
    return;
  }
  if (!s_done) {
    if (++s_wait < 90) {
      return;
    }
    s_done = true;
    std::sscanf(s_cfg, "%f,%f,%d", &s_dist, &s_up, &s_aim);
    const s16 yaw = b->shape_angle.y;
    s_target.set(b->current.pos.x + s_dist * cM_ssin(yaw),
                 b->current.pos.y + s_up,
                 b->current.pos.z + s_dist * cM_scos(yaw));
    csXyz ang(0, static_cast<s16>(yaw + 0x8000), 0);
    const fpc_ProcID id =
        ::fopAcM_create(::fpcNm_Obj_HsTarget_e, 0xFFFFFFF0, &s_target,
                        fopAcM_GetRoomNo(b), &ang, nullptr, -1);
    ::zm::Dev("lab: grapple target (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
              static_cast<int>(id), s_target.x, s_target.y, s_target.z);
    // dist 0: probe for walls instead (16 rays at chest height: distance, TP
    // att0)
    if (s_dist <= 0.0f) {
      for (int i = 0; i < 16; ++i) {
        const s16 y = static_cast<s16>(i * 0x1000);
        cXyz a = b->current.pos + cXyz(0.0f, 80.0f, 0.0f);
        cXyz e = a + cXyz(3000.0f * cM_ssin(y), 0.0f, 3000.0f * cM_scos(y));
        static ::dBgS_ObjLinChk s_lin;
        s_lin.Set(&a, &e, ::daAlink_getAlinkActorClass());
        if (::dComIfG_Bgsp().LineCross(&s_lin)) {
          const cXyz c = s_lin.GetCross();
          ::zm::Dev(
              "lab: probe yaw {:#06x}: BG {:.0f} at ({:.0f}, {:.0f}, {:.0f}) TP att0 {}",
              static_cast<u16>(y), (c - a).abs(), c.x, c.y, c.z,
              ::dComIfG_Bgsp().GetPolyAtt0(s_lin));
        }
      }
    }
    return;
  }
  if (s_aim && b->mCurProc == daPy_lk_c::daPyProc_ROPE_SUBJECT_e &&
      fopAcM_GetParam(b->mActorKeepEquip.getActor()) == 0) {
    // steered by the camera's own sight line (camera eye -> centre: his dot),
    // half the error per frame
    camera_process_class* cam = dComIfGp_getCamera(b->mCameraInfoIdx);
    const cXyz eye = *fopCamM_GetEye_p(cam);
    // (the plate's underside)
    const cXyz want = s_target - cXyz(0.0f, 20.0f, 0.0f) - eye;
    const cXyz have = *fopCamM_GetCenter_p(cam) - eye;
    const s16 d_yaw =
        static_cast<s16>(cM_atan2s(want.x, want.z) - cM_atan2s(have.x, have.z));
    const s16 d_pitch = static_cast<s16>(cM_atan2s(want.y, want.absXZ()) -
                                         cM_atan2s(have.y, have.absXZ()));
    b->shape_angle.y = b->current.angle.y =
        static_cast<s16>(b->shape_angle.y + d_yaw / 2);
    // (WW: positive = looking down)
    b->mBodyAngle.x = static_cast<s16>(b->mBodyAngle.x - d_pitch / 2);
    g_zm_aim_pitch_set = b->mBodyAngle.x;
  } else if (s_aim) {
    g_zm_aim_pitch_set = 0x7FFF;
  }
}

// dev: each state change of his hook (himo2 m02DC: 0 home, 1 lasso spin, 2 free
// flight, 3 to a locked enemy, 4 wrapped round it, 5 / 9 winding back, 8 at
// full length, 10 / 11 wrapped round a point) - how far from his hand and why
void ZmHimo2Trace(himo2_class* h) {
  static s32 s_last = 0;
  if (h->m02DC == s_last) {
    return;
  }
  const cXyz d = h->actor.current.pos - h->m02EC[0];
  fopAc_ac_c* hit = h->m2050.ChkAtHit() ? h->m2050.GetAtHitAc() : nullptr;
  int att0 = -1;
  cBgS_PolyInfo poly;
  if (!ZmAcchOnePoly(h->m2574, &poly)) {
    att0 = ::dComIfG_Bgsp().GetPolyAtt0(poly);
  }
  ::zm::Dev(
      "grapple hook state {} -> {} at {:.0f} from his hand (target {:.0f} away) | at hit {:#x} | acch wall {} roof {} ground {} (TP att0 {})",
      static_cast<int>(s_last), static_cast<int>(h->m02DC), d.abs(),
      (h->m2524 - h->m02EC[0]).abs(),
      hit ? static_cast<u32>(fopAcM_GetName(hit)) : 0u,
      static_cast<int>(h->m2574.ChkWallHit()),
      static_cast<int>(h->m2574.ChkRoofHit()),
      static_cast<int>(h->m2574.ChkGroundHit()), att0);
  if (s_last == 0 && h->m02DC == 2) {  // the throw: how far the BG is along it
    cXyz a = h->m02EC[0], dir = h->m2524 - a;
    cXyz b = a + dir * (3000.0f / std::max(dir.abs(), 1.0f));
    static ::dBgS_ObjLinChk s_lin;
    s_lin.Set(&a, &b, ::daAlink_getAlinkActorClass());
    if (::dComIfG_Bgsp().LineCross(&s_lin)) {
      ::zm::Dev("grapple hook thrown: BG {:.0f} ahead (TP att0 {})",
                (s_lin.GetCross() - a).abs(),
                ::dComIfG_Bgsp().GetPolyAtt0(s_lin));
    } else {
      ::zm::Dev("grapple hook thrown: no BG within 3000");
    }
  }
  s_last = h->m02DC;
}
