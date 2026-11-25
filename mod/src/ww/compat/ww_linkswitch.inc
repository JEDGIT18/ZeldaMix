// Switch Link (user design 2026-10-23, memory zeldamix-link-switch): the player
// picks WW Link or TP Link in TP's Collection screen; the swap takes effect
// when the menu closes, only while Link stands on the ground.
//
// Saved per file: dSv_player_status_a_c::unk29 (0x1D), bit 0 = TP Link. TP's
// d_save.cpp zeroes it on a new game and nothing reads it (grep: only
// dSv_player_status_a_c::init), and memory_to_card / card_to_memory copy the
// whole dSv_save_c, so it is saved with the file (as WW's magic in 0x1A-0x1C).
// 0 = WW Link: old saves and new games start as WW Link.
//
// TP Link mode is vanilla TP: hooks.cpp's handoff reason "TP Link" runs TP's
// own execute and draw every frame (as ZM_DEV_TPLINK does at startup), and the
// WW body is released two frames after the swap (once no WW code ran for a
// frame: his hosted item actors' colliders were already processed), so nothing
// WW is left in the scene. WW state that outlives the swap lives in the save
// (magic, clothes, items). Back to WW Link: a fresh body is made at TP Link's
// place (as on a scene start), so no stale WW state.
//
// "Stands on the ground" is TP's own rule for its ground events
// (daAlink_c::execute: walkable ground, cBgW_CheckBGround, and not
// MODE_PLAYER_FLY - jump, climb, ropes, swim, riding - and not on magnets; the
// WW side uses the same test on his WW state, as the event condition mirror in
// ww_body.inc does), plus: no event, not the wolf, not carrying something.
//
// Handed over: position and angle (the body mirrors them on TP Link every
// frame; a fresh body starts from TP Link's), health (TP's save), the sword in
// hand (drawn stays drawn), the Iron Boots on, clothes (save). Any other item
// in hand is put away (both games' instant put-away: TP deleteEquipItem, WW
// body release).
//
// Lab:
//   ZM_DEV_LINKSWITCH=sec[,sec...]  asks for a swap at those game seconds
//     after Link first runs (dev trigger; the menu button does the same
//     request); pad script line "t=N switch" does the same
//   ZM_DEV_LINKMODE=tp|ww  sets the save field once at the first frame (lab
//     saves start as WW)
//   ZM_DEV_LINKGREY=1  never allowed (the greyed button's look)
//   tuning line LSMOVE=x,y,z,yawDeg  TP Link put there when the line changes
//     (TP mode tests)
//
// Included in player_tu.cpp at global scope, after ww_shadow.inc; it opens
// namespace zm itself.
namespace zm {

// hooks.cpp: WW Link's code ran Link this frame.
bool ww_link_active();
// hooks.cpp: WW Link is the one shown (playing, or drawn in TP's event), this
// frame or the last.
bool ww_link_shown();

namespace {
// the Collection screen's Switch Link was picked (swap at menu close)
bool g_lsPending = false;
// (the daAlink it was picked for: a file loaded since drops it)
fpc_ProcID g_lsPendingFor = fpcM_ERROR_PROCESS_ID_e;
fpc_ProcID g_lsLink = fpcM_ERROR_PROCESS_ID_e;  // the daAlink of the last frame
// last frame: the swap is allowed (the menu greys the button otherwise)
bool g_lsOk = false;
// dev: his place traced the frames after a Collection preview
int g_pvAfterTrace = 0;
const char* g_lsWhyNot = "";  // (dev: why not)
int g_lsReleaseIn = 0;  // TP Link mode: frames until the WW body is released
int g_lsSwaps = 0;      // (dev: swaps so far, for the trace)

// Returns the save file's Switch Link byte (unk29; bit 0 = TP Link).
u8& ls_save_byte() {
  return g_dComIfG_gameInfo.info.getPlayer().getPlayerStatusA().unk29;
}

// TP Link's own states that a swap would cut short (critic round 1): riding /
// getting on or off Epona or a boar (TP's horse procs and its ride keep: a swap
// during the get-off left Epona's rider set, unmountable), TP's grab (pots:
// mGrabItemAcKeep / grab procs) and goat / Goron catches. Read on TP Link in
// both modes (TP runs those for WW Link too). procs: TP's proc is TP Link's own
// (TP mode); while WW Link plays it is whatever TP's code left (a get-off proc
// stays after Epona), so then only the keeps and ride flags count.
bool ls_tp_busy(daAlink_c* a, const char** why, bool procs) {
  const int proc = procs ? int(a->mProcID) : -1;
  if (a->checkHorseRide() || a->checkBoarRide() ||
      a->mRideAcKeep.getActor() != nullptr ||
      (proc >= daAlink_c::PROC_HORSE_RIDE &&
       proc <= daAlink_c::PROC_BOAR_RUN)) {
    return *why = "riding", true;
  }
  // (TP mode: TP's own grab; WW mode: the mirror of his)
  if (a->mGrabItemAcKeep.getActor() != nullptr ||
      (procs && a->checkGrabAnime()) ||
      (proc >= daAlink_c::PROC_GRAB_READY &&
       proc <= daAlink_c::PROC_GRAB_STAND)) {
    return *why = "carrying", true;
  }
  if ((proc >= daAlink_c::PROC_GOAT_MOVE &&
       proc <= daAlink_c::PROC_GORON_MOVE) ||
      proc == daAlink_c::PROC_GOAT_STOP_READY) {
    return *why = "holding a goat / Goron", true;
  }
  return false;
}

// Returns whether WW Link stands on walkable ground with nothing that stops a
// swap (climbing, swimming, in the air, on a magnet, carrying); false sets
// `*why`.
bool ls_ww_on_ground(ww::daPy_lk_c* b, const char** why) {
  using L = ww::daPy_lk_c;
  if (b->checkModeFlg(L::ModeFlg_HANG | L::ModeFlg_CLIMB | L::ModeFlg_LADDER |
                      L::ModeFlg_ROPE)) {
    return *why = "climbing", false;
  }
  if (b->checkModeFlg(L::ModeFlg_SWIM)) {
    return *why = "swimming", false;
  }
  if (b->checkModeFlg(L::ModeFlg_MIDAIR) || !b->mAcch.ChkGroundHit()) {
    return *why = "in the air", false;
  }
  if (ww::zm_magne_on()) {
    return *why = "on a magnet", false;
  }
  if (b->mActorKeepGrab.getActor() != nullptr) {
    return *why = "carrying", false;
  }
  cM3dGPla tri;
  if (!dComIfG_Bgsp().GetTriPla(b->mAcch.m_gnd, &tri) ||
      !cBgW_CheckBGround(tri.mNormal.y)) {
    return *why = "steep ground", false;
  }
  return true;
}

// The same for TP Link in TP Link mode, plus: not the wolf, not busy
// (ls_tp_busy); false sets `*why`.
bool ls_tp_on_ground(daAlink_c* a, const char** why) {
  if (a->checkWolf()) {
    return *why = "wolf", false;
  }
  if (ls_tp_busy(a, why, true)) {
    return false;
  }
  if (a->checkModeFlg(daAlink_c::MODE_PLAYER_FLY)) {
    return *why = "in the air / climbing / swimming / riding", false;
  }
  if (a->checkMagneBootsOn()) {
    return *why = "on a magnet", false;
  }
  if (a->mEquipItem == 0x102) {
    return *why = "carrying", false;
  }
  if (!a->mLinkAcch.ChkGroundHit()) {
    return *why = "in the air", false;
  }
  cM3dGPla tri;
  if (!dComIfG_Bgsp().GetTriPla(a->mLinkAcch.m_gnd, &tri) ||
      !cBgW_CheckBGround(tri.mNormal.y)) {
    return *why = "steep ground", false;
  }
  return true;
}

// The WW body and his hosted item actors go (his boomerang / arrows in flight:
// TP's shells deleted too)
void ls_release_body() {
  for (ww::HostedActor& h : ww::g_hosted) {
    if (h.actor) {
      ww::zm_actor_free(h, true);
    }
  }
  ww_body_destroy();
  ::zm::dev("link switch: WW body released");
}

// TP Link quiet on the ground: nothing in hand, his wait (TP's commonProcInit
// cleans up his last proc)
void ls_tp_quiet(daAlink_c* a) {
  a->speedF = 0.0f;
  a->speed.set(0.0f, 0.0f, 0.0f);
  a->mNormalSpeed = 0.0f;
  a->deleteEquipItem(FALSE, FALSE);
  a->mCutType = daPy_py_c::CUT_TYPE_NONE;
  a->mComboCutCount = 0;
  a->offResetFlg0(daPy_py_c::RFLG0_CLIMB_END_HANG);
  a->procWaitInit();
}

// Swaps to TP Link: TP Link quiet where WW Link stood, his drawn sword and
// Iron Boots handed over, the save bit set; the WW body goes two frames later.
void ls_to_tp(daAlink_c* a) {
  ww::daPy_lk_c* b = g_body;
  const bool sword = b && b->mEquipItem == ww::daPy_lk_c::daPyItem_SWORD_e;
  const bool boots = b && b->checkEquipHeavyBoots();
  // (the body mirrored his pose on TP Link at the end of his last frame)
  // (mirrored: TP's own boots on below)
  a->offNoResetFlg0(daPy_py_c::FLG0_EQUIP_HVY_BOOTS);
  ls_tp_quiet(a);
  if (boots) {
    a->setHeavyBoots(1);
  }
  if (sword) {
    a->setSwordModel();
  }
  ls_save_byte() |= 1;
  g_lsReleaseIn = 2;
  ::zm::dev(
      "link switch: WW -> TP at ({:.0f}, {:.0f}, {:.0f}) yaw {:#x} life {} sword {} boots {} (swap {})",
      a->current.pos.x, a->current.pos.y, a->current.pos.z,
      u16(a->shape_angle.y), int(dComIfGs_getLife()), int(sword), int(boots),
      ++g_lsSwaps);
}

// TP Link's items in flight (critic round 1: TP's boomerang flew on after a
// swap to WW Link, its camera whipped and WW Link ended holding it): deleted,
// as WW's are the other way (TP's own actor delete stops their effects): the
// thrown Gale Boomerang (TP's keep) and arrows in flight (not stuck: still
// moving)
void ls_tp_items_gone(daAlink_c* a) {
  if (fopAc_ac_c* boom = a->getThrowBoomerangAcKeep()->getActor()) {
    fopAcM_delete(boom);
    a->getThrowBoomerangAcKeep()->clearData();
    ::zm::dev("link switch: TP's boomerang in flight deleted");
  }
  fopAcIt_Judge(
      [](void* ac, void*) -> void* {
        fopAc_ac_c* x = (fopAc_ac_c*)ac;
        if (fopAcM_GetName(x) == fpcNm_ARROW_e &&
            (x->speedF != 0.0f || x->speed.abs2() > 0.0f)) {
          fopAcM_delete(x);
          ::zm::dev("link switch: TP's arrow in flight deleted");
        }
        return nullptr;
      },
      nullptr);
  a->offNoResetFlg3(daPy_py_c::FLG3_COPY_ROD_THROW_AFTER);
  // (TP: boomerang flying; itemEquip clears it the same way)
  dComIfGp_clearPlayerStatus0(0, 0x400000);
}

// Swaps to WW Link: a body not yet released goes first, TP Link's items in
// flight go, TP Link quiet, the save bit cleared, and a fresh WW body at TP
// Link's place with TP Link's drawn sword and Iron Boots.
void ls_to_ww(daAlink_c* a) {
  // (not yet released: it hasn't run since the last swap)
  if (g_body) {
    ls_release_body();
  }
  const int proc_before = int(a->mProcID);
  ls_tp_items_gone(a);
  const bool sword = a->mEquipItem == 0x103;
  const bool boots = a->checkEquipHeavyBoots();
  // (TP's own boots off; WW's on below, mirrored back on TP Link)
  if (boots) {
    a->setHeavyBoots(0);
  }
  ls_tp_quiet(a);
  ::zm::dev("link switch: TP Link proc {:#x} -> {:#x} (quiet)", proc_before,
            int(a->mProcID));
  ls_save_byte() &= u8(~1);
  g_lsReleaseIn = 0;
  if (ww_body_create(a) && g_body) {
    if (boots) {
      g_body->onNoResetFlg0(ww::daPy_lk_c::daPyFlg0_EQUIP_HEAVY_BOOTS);
    }
    if (sword && g_body->checkSwordEquip()) {
      g_body->setSwordModel(TRUE);
    }
  }
  ::zm::dev(
      "link switch: TP -> WW at ({:.0f}, {:.0f}, {:.0f}) yaw {:#x} life {} sword {} boots {} body {} (swap {})",
      a->current.pos.x, a->current.pos.y, a->current.pos.z,
      u16(a->shape_angle.y), int(dComIfGs_getLife()), int(sword), int(boots),
      g_body ? "new" : "NONE", ++g_lsSwaps);
}
}  // namespace

// TP Link plays this save file (Switch Link)
bool link_tp_mode() { return (ls_save_byte() & 1) != 0; }

// Returns whether a swap may happen, as of the end of Link's last execute (the
// Collection screen greys its button otherwise).
bool link_switch_allowed() { return g_lsOk; }
// Returns whether Switch Link is picked (the swap waits for the menu to close).
bool link_switch_pending() { return g_lsPending; }
// Picks or unpicks Switch Link, for the Link of the last frame.
void link_switch_set_pending(bool on) {
  if (on != g_lsPending) {
    ::zm::dev("link switch: {} ({})",
              on ? "picked, swap at menu close" : "unpicked",
              link_tp_mode() ? "TP Link now" : "WW Link now");
  }
  g_lsPending = on;
  g_lsPendingFor = g_lsLink;
}

// dev (ZM_DEV_LINKSWITCH, pad script "switch"): as picking the button
void link_switch_dev_request() {
  ::zm::dev("lab: link switch asked ({})", g_lsOk ? "allowed" : g_lsWhyNot);
  if (g_lsOk) {
    link_switch_set_pending(true);
  }
}

// Defined below: the Collection screen's preview ends.
void link_preview_end();
// Top of Link's execute (hooks.cpp), before the handoff reason: the picked
// swap, once the menu is closed (TP's menus pause actors: Link's execute runs
// again only after it closes)
void link_switch_frame(daAlink_c* a) {
  // (the Collection screen's preview: the body as it stood, before he runs
  // again)
  link_preview_end();
  g_lsLink = fopAcM_GetID(a);
  static int s_frames = 0;
  ++s_frames;
  if (s_frames == 1) {
    if (const char* m = std::getenv("ZM_DEV_LINKMODE")) {
      if (std::strcmp(m, "tp") == 0) {
        ls_save_byte() |= 1;
      } else {
        ls_save_byte() &= u8(~1);
      }
      ::zm::dev("lab: link mode {}", link_tp_mode() ? "TP" : "WW");
    }
  }
  // dev: ZM_DEV_LINKSWITCH=sec,sec,... (game seconds) asks for a swap, as the
  // menu button does
  {
    static std::vector<int> s_at = [] {
      std::vector<int> v;
      if (const char* p = std::getenv("ZM_DEV_LINKSWITCH")) {
        while (*p) {
          v.push_back(int(std::atof(p) * 30.0f));
          while (*p && *p != ',') {
            ++p;
          }
          while (*p == ',') {
            ++p;
          }
        }
      }
      return v;
    }();
    for (int t : s_at) {
      if (t == s_frames) {
        link_switch_dev_request();
      }
    }
  }
  if (link_tp_mode() && g_lsReleaseIn > 0 && --g_lsReleaseIn == 0 && g_body) {
    ls_release_body();
  }
  if (!g_lsPending) {
    return;
  }
  g_lsPending = false;
  // (picked, then a save file was loaded / the scene changed: not this Link's)
  if (g_lsPendingFor != g_lsLink) {
    ::zm::dev("link switch: dropped (another Link since it was picked)");
    return;
  }
  if (!g_lsOk) {
    ::zm::dev("link switch: dropped ({})", g_lsWhyNot);
    return;
  }
  if (link_tp_mode()) {
    ls_to_ww(a);
  } else {
    ls_to_tp(a);
  }
}

// End of Link's execute (hooks.cpp): whether the swap may happen (what the menu
// shows, when it opens)
void link_switch_after(daAlink_c* a, const char* why) {
  // dev: where he is the frames after the menu
  if (g_pvAfterTrace > 0 && g_body != nullptr) {
    ::zm::dev(
        "preview: after the menu, frame {}: at ({:.0f}, {:.0f}, {:.0f}) speedF {:.1f} proc {}",
        4 - g_pvAfterTrace, g_body->current.pos.x, g_body->current.pos.y,
        g_body->current.pos.z, g_body->speedF, int(g_body->mCurProc));
    --g_pvAfterTrace;
  }
  const char* why_not = "";
  bool ok;
  if (::dComIfGp_event_runCheck()) {
    ok = false, why_not = "event";
  } else if (link_tp_mode()) {
    ok = why != nullptr && std::strcmp(why, "TP Link") == 0 &&
         ls_tp_on_ground(a, &why_not);
    if (!ok && !*why_not) {
      why_not = why ? why : "?";
    }
  } else {
    ok = ww_link_active() && g_body != nullptr &&
         !ls_tp_busy(a, &why_not, false) && ls_ww_on_ground(g_body, &why_not);
    if (!ok && !*why_not) {
      why_not = why ? why : "not run by WW";
    }
  }
  // lab: the button greyed (its look)
  static const bool s_grey = std::getenv("ZM_DEV_LINKGREY") != nullptr;
  if (s_grey) {
    ok = false, why_not = "lab: ZM_DEV_LINKGREY";
  }
  // lab: tuning line LSMOVE=x,y,z,yawDeg puts TP Link there (when the line
  // changes)
  if (link_tp_mode()) {
    static const char* s_tune = std::getenv("ZM_DEV_LANTERN_FILE");
    static int s_tick = 0;
    static std::string s_last;
    if (s_tune && (s_tick++ % 30) == 0) {
      if (FILE* f = std::fopen(s_tune, "r")) {
        char line[160];
        while (std::fgets(line, sizeof(line), f)) {
          cXyz p;
          f32 yaw = 0.0f;
          if (std::strncmp(line, "LSMOVE=", 7) == 0 && s_last != line &&
              std::sscanf(line + 7, "%f,%f,%f,%f", &p.x, &p.y, &p.z, &yaw) ==
                  4) {
            s_last = line;
            a->current.pos = a->old.pos = p;
            a->shape_angle.y = a->current.angle.y = s16(yaw * 182.044f);
            ::zm::dev(
                "lab: TP Link moved to ({:.0f}, {:.0f}, {:.0f}) yaw {:.0f}",
                p.x, p.y, p.z, yaw);
          }
        }
        std::fclose(f);
      }
    }
  }
  if (link_tp_mode()) {  // dev: TP Link's boots / item while TP Link plays
    static int s_last = -1;
    const int st =
        int(a->checkEquipHeavyBoots() != 0) << 16 | int(a->mEquipItem);
    if (st != s_last) {
      ::zm::dev("link switch: TP Link boots {} item {:#x} proc {:#x}", st >> 16,
                st & 0xFFFF, int(a->mProcID));
    }
    s_last = st;
  }
  if (ok != g_lsOk || (!ok && std::strcmp(why_not, g_lsWhyNot) != 0)) {
    static int s_n = 0;
    if (s_n++ < 400) {
      ::zm::dev("link switch: {}{}", ok ? "allowed" : "not allowed: ", why_not);
    }
  }
  g_lsOk = ok;
  g_lsWhyNot = why_not;
}

// ---- The Collection screen's preview of the active Link (user: WW Link = the
// WWHD model in his current clothes, with sword and shield, in WW's idle
// stance, framed like TP's preview; clothes picks live). TP Link: TP's own
// preview (daAlink_c::statusWindowExecute / Draw, d_a_alink_swindow.inc). WW
// Link: his live body posed in the menu's 3D space while the menu pauses the
// game - WW's idle (ANM_WAITS: under "waits", upper "wait", WW's
// mAnmDataTable[0]) on his own model, clothes, hands, sword and shield (WW's
// setItemModel / draw list), lit as TP lights its preview (settingTevStruct
// type 12). The body is copied whole before and put back when the menu closes
// (his anim slots, pose, place; the old-frame blend data too), so he goes on as
// he stood. TP's preview places Link's feet and turns him (pos, angle); WW Link
// is at kPvScale (true size) with his sword drawn (added for the preview when
// his hands are free, removed when it ends; another item in his hand is shown
// as it is).
//
// Lab tuning line PREVIEW=scale,dy,sword - scale, feet raised by dy, sword 1 =
// drawn in his hand (his hands free only) / 0 = WW's idle as he carries them
// (on his back unless drawn)
namespace {
// picks (2026-10-29): true size (user: not scaled up; was main's x1.45), his
// feet where TP's are, W1 = sword drawn and shield on his arm as TP's preview
// shows them
constexpr f32 kPvScale = 1.0f;
// The preview's state: the body as it was before, to put back when it ends,
// and the PREVIEW= tuning values.
struct Preview {
  bool active = false;
  std::vector<u8> body;  // the body before (whole)
  // its old-frame blend: the object, then its transforms and quaternions
  std::vector<u8> old_data;
  bool sword_added = false;  // (the preview drew his sword: removed at its end)
  // WW's idle, under and upper halves (loaded once, kept)
  J3DAnmTransform* under = nullptr;
  J3DAnmTransform* upper = nullptr;
  f32 frame = 0.0f;  // (the idle's frame)
  cXyz pos;          // (where he stood)
  // PREVIEW=scale,dy,sword (pv_read_tune)
  f32 scale = 1.0f, dy = 0.0f;
  int sword = 0;
};
// The one preview; active while TP's Collection screen shows WW Link.
Preview g_pv;

// Returns WW's animation anims/<name>.bck, loaded on the WW resource heap, or
// null.
J3DAnmTransform* pv_anim(const char* name) {
  if (u8* data = ::zm::ww_res_load(std::string("anims/") + name + ".bck")) {
    JKRHeap* old = ::zm::ww_res_heap()->becomeCurrentHeap();
    J3DAnmTransform* a = (J3DAnmTransform*)J3DAnmLoaderDataBase::load(data);
    old->becomeCurrentHeap();
    return a;
  }
  return nullptr;
}

// Reads the PREVIEW= tuning line into g_pv (without one: kPvScale, 0, sword
// drawn).
void pv_read_tune() {
  g_pv.scale = kPvScale, g_pv.dy = 0.0f, g_pv.sword = 1;
  const char* path = std::getenv("ZM_DEV_LANTERN_FILE");
  FILE* f = path ? std::fopen(path, "r") : nullptr;
  if (!f) {
    return;
  }
  char line[160];
  while (std::fgets(line, sizeof(line), f)) {
    if (std::strncmp(line, "PREVIEW=", 8) == 0) {
      std::sscanf(line + 8, "%f,%f,%d", &g_pv.scale, &g_pv.dy, &g_pv.sword);
    }
  }
  std::fclose(f);
}

// WW Link's joint count: the length of the old-frame blend's joint arrays.
constexpr size_t kPvJnts = ww::CL_NUM_JNTS_e;

// Copies the old-frame blend data `od` into g_pv.old_data: the object, then
// its joint transforms and quaternions.
template <class OD>
void pv_save_old(OD* od) {
  g_pv.old_data.resize(
      sizeof(OD) + kPvJnts * (sizeof(J3DTransformInfo) + sizeof(Quaternion)));
  u8* w = g_pv.old_data.data();
  std::memcpy(w, (const void*)od, sizeof(OD));
  std::memcpy(w + sizeof(OD), od->getOldFrameTransInfo(0),
              kPvJnts * sizeof(J3DTransformInfo));
  std::memcpy(w + sizeof(OD) + kPvJnts * sizeof(J3DTransformInfo),
              od->getOldFrameQuaternion(0), kPvJnts * sizeof(Quaternion));
}

// Puts back what pv_save_old copied: the joint arrays (through the pointers
// `od` holds now), then the object.
template <class OD>
void pv_load_old(OD* od) {
  const u8* r = g_pv.old_data.data();
  std::memcpy(od->getOldFrameTransInfo(0), r + sizeof(OD),
              kPvJnts * sizeof(J3DTransformInfo));
  std::memcpy(od->getOldFrameQuaternion(0),
              r + sizeof(OD) + kPvJnts * sizeof(J3DTransformInfo),
              kPvJnts * sizeof(Quaternion));
  std::memcpy((void*)od, r, sizeof(OD));
}
}  // namespace

// WW Link previewed in the Collection screen now (hooks.cpp: not drawn in the
// world meanwhile)
bool link_preview_active() { return g_pv.active; }

// The menu closed (TP's resetStatusWindow) or Link runs again: the body as it
// was
void link_preview_end() {
  if (!g_pv.active) {
    return;
  }
  g_pv.active = false;
  if (!g_body) {
    return;
  }
  // (the preview's sword: its model freed)
  if (g_pv.sword_added) {
    g_body->deleteEquipItem(FALSE);
  }
  pv_load_old(g_body->m_old_fdata);
  std::memcpy((void*)g_body, g_pv.body.data(), g_pv.body.size());
  // his model's joints back in the world too, as his last frame left them
  // (critic round 2: the preview's joints - in the menu's space - were read by
  // his next frame as he walked or ran, which moved him thousands of units):
  // the same calculation as his execute's end, from his restored state
  ww::daPy_lk_c* b = g_body;
  using L = ww::daPy_lk_c;
  b->setWorldMatrix();
  b->mpCLModelData->getJointNodePointer(ww::CL_JNT_LINK_ROOT_e)
      ->setMtxCalc(b->m_pbCalc[L::PART_UNDER_e]);
  b->mpCLModelData->getJointNodePointer(ww::CL_JNT_BODY_CHN_e)
      ->setMtxCalc(b->m_pbCalc[L::PART_UPPER_e]);
  b->mpCLModelData->getJointNodePointer(ww::CL_JNT_WAIST_CHN_e)
      ->setMtxCalc(b->m_pbCalc[L::PART_UNDER_e]);
  b->mpCLModel->calc();
  b->mpKatsuraModel->setBaseTRMtx(
      b->mpCLModel->getAnmMtx(ww::CL_JNT_HEAD_JNT_e));
  b->mpKatsuraModel->calc();
  b->mpYamuModel->setBaseTRMtx(b->mpCLModel->getAnmMtx(ww::CL_JNT_HEAD_JNT_e));
  b->mpYamuModel->calc();
  b->setItemModel();
  g_pvAfterTrace = 3;
  ::zm::dev(
      "preview: WW Link back as he stood at ({:.0f}, {:.0f}, {:.0f}) old ({:.0f}, {:.0f}) speedF {:.1f}",
      g_body->current.pos.x, g_body->current.pos.y, g_body->current.pos.z,
      g_body->old.pos.x, g_body->old.pos.z, g_body->speedF);
}

// TP's statusWindowExecute (each menu frame): true = WW Link posed for the
// preview
bool link_preview_execute(daAlink_c* a, const cXyz* pos, s16 angle) {
  ww::daPy_lk_c* b = g_body;
  if (link_tp_mode() || b == nullptr || !ww_link_shown()) {
    return false;
  }
  if (!g_pv.active) {
    if (!g_pv.under) {
      g_pv.under = pv_anim("waits");
    }
    if (!g_pv.upper) {
      g_pv.upper = pv_anim("wait");
    }
    if (!g_pv.under || !g_pv.upper) {
      return false;
    }
    pv_read_tune();
    g_pv.pos = b->current.pos;
    g_pv.body.resize(sizeof(ww::daPy_lk_c));
    std::memcpy(g_pv.body.data(), (const void*)b, sizeof(ww::daPy_lk_c));
    pv_save_old(b->m_old_fdata);
    g_pv.active = true;
    g_pv.frame = 0.0f;
    g_pv.sword_added = false;
    // on Epona / a boar (he is TP's puppet there): the riding rules go by his
    // proc - his seated lean, her tilt, his shield on his back (ww_horse.inc) -
    // and TP's preview shows Link standing, his shield on his arm
    if (b->mCurProc == ww::daPy_lk_c::daPyProc_ZM_PUPPET_e) {
      b->mCurProc = ww::daPy_lk_c::daPyProc_WAIT_e;
    }
    if (g_pv.sword && b->mEquipItem == ww::daPy_lk_c::daPyItem_NONE_e &&
        b->checkSwordEquip()) {
      b->setSwordModel(TRUE);
      g_pv.sword_added = true;
    }
    ::zm::dev(
        "preview: WW Link (scale {:.2f} dy {:.0f} sword {} item {:#x}) from ({:.0f}, {:.0f}, {:.0f}) speedF {:.1f} TP Link ({:.0f}, {:.0f})",
        g_pv.scale, g_pv.dy, g_pv.sword, int(b->mEquipItem), g_pv.pos.x,
        g_pv.pos.y, g_pv.pos.z, b->speedF, a->current.pos.x, a->current.pos.z);
  }
  // WW's idle: both halves on it, no blend partner, no old-frame blend
  using L = ww::daPy_lk_c;
  b->m_pbCalc[L::PART_UPPER_e]->setRatio(0, 1.0f);
  b->m_pbCalc[L::PART_UPPER_e]->setRatio(1, 0.0f);
  b->m_pbCalc[L::PART_UNDER_e]->setRatio(0, 1.0f);
  b->m_pbCalc[L::PART_UNDER_e]->setRatio(1, 0.0f);
  b->mAnmRatioUnder[L::UNDER_MOVE0_e].setAnmTransform(g_pv.under);
  b->mAnmRatioUnder[L::UNDER_MOVE1_e].setAnmTransform(nullptr);
  b->mAnmRatioUpper[L::UPPER_MOVE0_e].setAnmTransform(g_pv.upper);
  b->mAnmRatioUpper[L::UPPER_MOVE1_e].setAnmTransform(nullptr);
  b->mAnmRatioUpper[L::UPPER_MOVE2_e].setAnmTransform(nullptr);
  b->m_old_fdata->offOldFrameFlg();
  g_pv.frame += 1.0f;  // (WW's wait at rate 1, looping)
  if (g_pv.frame >= g_pv.under->getFrameMax()) {
    g_pv.frame = 0.0f;
  }
  g_pv.under->setFrame(g_pv.frame);
  g_pv.upper->setFrame(std::fmod(g_pv.frame, f32(g_pv.upper->getFrameMax())));
  // placed where TP places its Link, turned as TP turns him
  b->current.pos = *pos;
  b->current.pos.y += g_pv.dy;
  b->shape_angle.set(0, angle, 0);
  b->m35C4 = 0.0f;
  b->m3608 = 0.0f;
  b->m34EC = 0;
  b->mBodyAngle.set(0, 0, 0);
  b->scale.set(g_pv.scale, g_pv.scale, g_pv.scale);
  // his tunic for the clothes picked in this menu (ww_clothes.inc)
  ww::zm_armour_tunic(b);
  // as the end of WW's execute
  b->setWorldMatrix();
  b->mpCLModelData->getJointNodePointer(ww::CL_JNT_LINK_ROOT_e)
      ->setMtxCalc(b->m_pbCalc[L::PART_UNDER_e]);
  b->mpCLModelData->getJointNodePointer(ww::CL_JNT_BODY_CHN_e)
      ->setMtxCalc(b->m_pbCalc[L::PART_UPPER_e]);
  b->mpCLModelData->getJointNodePointer(ww::CL_JNT_WAIST_CHN_e)
      ->setMtxCalc(b->m_pbCalc[L::PART_UNDER_e]);
  // his eyes/brows lifted toward the menu's camera
  // (dMenu_Collect3D_c::calcViewMtx: eye at 0,0,-1000), not the world camera's,
  // so they read over his fringe here too
  static const float kMenuEye[3] = {0.0f, 0.0f, -1000.0f};
  g_faceLiftEye = kMenuEye;
  b->mpCLModel->calc();
  g_faceLiftEye = nullptr;
  b->mpKatsuraModel->setBaseTRMtx(
      b->mpCLModel->getAnmMtx(ww::CL_JNT_HEAD_JNT_e));
  b->mpKatsuraModel->calc();
  b->mpYamuModel->setBaseTRMtx(b->mpCLModel->getAnmMtx(ww::CL_JNT_HEAD_JNT_e));
  b->mpYamuModel->calc();
  b->setItemModel();
  // TP's Wooden Sword in his hand / on his back (ww_wood.inc)
  ww::zm_wood_frame(b);
  // TP's wooden shields: placed (ww_tpshield.inc)
  ww::zm_tpshield_frame(b, true);
  (void)a;
  return true;
}

// TP's Wooden Sword (ww_wood.inc)
void ww_wood_draw_list(J3DModel** list, bool* update, bool* effect, int* n);
// TP's wooden shields (ww_tpshield.inc)
void ww_tpshield_draw_list(J3DModel** list, bool* update, bool* effect, int* n);

// TP's statusWindowDraw: WW Link's models in the preview (as hooks.cpp draws
// him, TP's preview light)
bool link_preview_draw(daAlink_c* a) {
  if (!g_pv.active || !g_body) {
    return false;
  }
  J3DModel* extra[24];
  bool update[24], effect[24];
  int n = ww_body_draw_list(extra, update, effect, 24);
  // TP's Wooden Sword instead of the Hero's (ww_wood.inc)
  ww_wood_draw_list(extra, update, effect, &n);
  // TP's wooden shields instead of the Hero's (ww_tpshield.inc)
  ww_tpshield_draw_list(extra, update, effect, &n);
  g_hdLink.set_light_type(12);
  g_hdLink.draw_model(a, g_body->mpCLModel, false, true);
  for (int i = 0; i < n; ++i) {
    g_hdLink.draw_model(a, extra[i], update[i], !effect[i]);
  }
  g_hdLink.set_light_type(10);
  return true;
}

}  // namespace zm
