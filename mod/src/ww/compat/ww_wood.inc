// TP's Wooden Sword (dItemNo_WOOD_STICK_e) on WW Link: TP's own model (al_SWB,
// in TP Link's clothes archive - d_a_alink_wolf.inc loads it from mArcName)
// shaded like his HD gear (the Slingshot's way: ZmToonModelData). Included
// at the end of player_tu.cpp, after ww_body.inc. User picks 2026-11-03:
//  - LOGIC stays TP's sword: WW's sword moves run (sheets/equipment.json: WW
//    Hero's Sword code), TP's attack power.
//  - Drawn: TP's sword in his hand at the Hero's Sword grip, lined up on the
//    Hero's blade (the SWAroot joint WW's sword animations move, its tip
//    nsword_top) and sized so its tip is the Hero's tip: TP's Wooden Sword is
//    as long as TP's Ordon Sword (l_swordTopLocalN 100 for both), and WW Link's
//    Ordon Sword is the Hero's Sword. His reach is the model's tip (TP:
//    l_swordTopLocalN on the held model), his trail WW's sword trail along that
//    blade. His normal WW sword poses.
//  - Put away: on his back like TP with no sheath (d_a_alink.cpp setItemMatrix:
//    at the sheath joint; draw: no sheath for it; setSelectEquipItem: material
//    1, its cord, shown only there) - on WW Link's sheath line; the Hero's
//    Sword hilt (swgripa) and cl's sheath mesh (podA) hidden while it is
//    equipped.
//  - TP's wood rules (d_a_alink_cut.inc / _effect.inc / d_a_alink.cpp,
//    checkWoodSwordEquip): wood hit sound (dCcD_SE_WOOD), no sparks or chips
//    when it strikes walls (WW's wood-weapon wall sound, JA_SE_LK_W_WEP_HIT),
//    no charge glint (WW's charge sparks off; the Hurricane Spin charge still
//    runs), TP's charged sound Z2SE_WOLF_POWER_COME instead of WW's sword
//    charge hum, no metal draw / sheathe sound (WW's item take-out sound). WW's
//    green parry-chance flash stays (a gameplay cue), on the blade; no other
//    blade glow. TP's Wooden Sword icon stays on B (TP's HUD).
// Port rules (tools/ww_port_patch.py, "Wooden Sword"); draw:
// zm::WwWoodDrawList (hooks.cpp, and the Collection screen's preview,
// ww_linkswitch.inc). Lab: ZM_DEV_EQUIP=3 (Wooden Sword + Wooden Shield),
// ZM_DEV_WOODTRACE=1 (place / tip trace), ZM_DEV_WOODPARRY=1 (the flash
// whenever locked on, without waiting for an enemy's parry chance:
// ww_parry.inc), ZM_DEV_WOODBACK="tx,ty,tz,rxDeg,ryDeg,rzDeg" (its place on his
// back, cl_podA frame). Always traced: the draw / put-away sound, wall hits,
// sword hits with their TP hit-sound type, the parry flash, the charged sound.
// Included at file scope: the file opens namespace ww and namespace zm itself.

namespace ww {
namespace {
// tww nsword_top (Hero's Sword, on SWAroot)
constexpr Vec kBladeTop = {45.0f, -31.0f, 0.0f};
// TP l_swordTopLocalN (Ordon and Wooden Sword)
constexpr Vec kTpTop = {100.0f, 0.0f, 0.0f};
// |nsword_top| / 100: TP's Wooden Sword as long as the Hero's (his Ordon Sword)
constexpr f32 kSwordScale = 0.546f;
// on his back: TP's cord material shown; the grip where the Hero's Sword hilt
// sits (tww setItemModel: podA x transS(-11.25, 4.5, 0.45)), the blade down his
// sheath line (the sheath podms runs along podA +x)
f32 s_back[6] = {-11.25f, 4.5f, 0.45f, 0.0f, 0.0f, 0.0f};

// TP's Wooden Sword model on WW Link and where it was placed this frame.
struct Wood {
  // The resource heap the model was made in; a different heap means HD Link
  // was reloaded and the model is made again.
  JKRHeap* heap = nullptr;
  J3DModelData* data = nullptr;
  J3DModel* model = nullptr;
  // Set while loading and left set if the load failed (no retry on this heap).
  bool missing = false;
  bool placed = false;  // placed this frame (drawn instead of the Hero's Sword)
  bool in_hand = false;
  J3DModelData* pod_data = nullptr;  // cl whose sheath (podA) we hid
  // The sword's base matrix this frame (hand or back, scaled).
  Mtx mtx;
};
// The one Wooden Sword; zm::WwWoodDrawList reads it too.
Wood s_wood;

// Returns true when ZM_DEV_WOODTRACE is set (the place / tip trace).
bool WoodTrace() {
  static const bool kDevWoodTraceOn =
      std::getenv("ZM_DEV_WOODTRACE") != nullptr;
  return kDevWoodTraceOn;
}

// TP's Wooden Sword model data (TP Link's clothes archive: al_SWB.bmd, loaded
// with TP's 'BMWR' flags as TP does, which leave its materials room for the
// toon recipe's stages), shaded like his HD models; once into his resource heap
J3DModel* WoodModel(daPy_lk_c* b) {
  JKRHeap* heap = ::zm::WwResHeap();
  if (!heap) {
    return nullptr;
  }
  if (heap != s_wood.heap) {  // HD Link (re)loaded: his heap is new
    s_wood.heap = heap;
    s_wood.data = nullptr;
    s_wood.model = nullptr;
    s_wood.missing = false;
  }
  if (s_wood.model || s_wood.missing) {
    return s_wood.model;
  }
  s_wood.missing = true;
  // read fresh from the disc: TP Link's loaded clothes archive holds its files
  // already turned into TP's models (the loader works on them in place - a
  // second load of those bytes crashed), so the archive is mounted from the
  // disc for the one file (the same al_SWB in Kmdl / Bmdl / Mmdl / Zmdl)
  static const char kArc[] = "/res/Object/Kmdl.arc";
  JKRHeap* old = mDoExt_setCurrentHeap(heap);
  constexpr u32 kSize = 0x8000;  // al_SWB.bmd is 0x5C00
  u8* bmd = reinterpret_cast<u8*>(heap->alloc(kSize, 0x20));
  u32 got = 0;
  if (bmd != nullptr) {
    if (JKRArchive* arc = JKRArchive::mount(kArc, JKRArchive::MOUNT_DVD, heap,
                                            JKRArchive::MOUNT_DIRECTION_HEAD)) {
      // (by name anywhere in the archive, as TP's getRes)
      got = arc->readResource(bmd, kSize, static_cast<u32>(0), "al_SWB.bmd");
      arc->unmount();
    }
  }
  if (got != 0) {
    s_wood.data =
        static_cast<J3DModelData*>(::dRes_info_c::loaderBasicBmd('BMWR', bmd));
  }
  if (s_wood.data != nullptr) {
    const int n = ZmToonModelData(b, s_wood.data, heap, ZmGearBand(true));
    // his item models' diff flags, + 4: TP's ambient each frame
    s_wood.model = ::mDoExt_J3DModel__create(s_wood.data, 0x80000, 0x37221226);
    ::zm::Dev(
        "wood: TP's Wooden Sword (al_SWB from {}, {} bytes), {} of {} materials toon-shaded",
        kArc, got, n, static_cast<int>(s_wood.data->getMaterialNum()));
  } else {
    ::zm::Dev(
        "wood: al_SWB.bmd not read from {} ({} bytes) - the Hero's Sword stays",
        kArc, got);
  }
  mDoExt_setCurrentHeap(old);
  s_wood.missing = s_wood.model == nullptr;
  return s_wood.model;
}

// cl's sheath (podA): hidden every frame while the Wooden Sword is equipped
// (TP: no sheath for it) - also after his model data is reloaded or something
// else shows the mesh (sumo's ShowMaterial); shown again once when it is not
void WoodSheath(daPy_lk_c* b, bool hide) {
  J3DModelData* d = b->mpCLModel ? b->mpCLModel->getModelData() : nullptr;
  if (!d) {
    return;
  }
  if (!hide && s_wood.pod_data != d) {
    s_wood.pod_data = nullptr;
    return;
  }
  for (J3DMaterial* m = d->getJointNodePointer(CL_JNT_CL_PODA_e)->getMesh();
       m != nullptr; m = m->getNext()) {
    if (J3DShape* sh = m->getShape()) {
      if (hide) {
        sh->hide();
      } else {
        sh->show();
      }
    }
  }
  s_wood.pod_data = hide ? d : nullptr;
}
}  // namespace

bool zm_wood_sword() {
  return ::dComIfGs_getSelectEquipSword() == ::dItemNo_WOOD_STICK_e;
}

u8 zm_wood_se(u8 tp_se) {
  // TP setSwordAtParam / setCylAtParam: checkWoodSwordEquip() and a sword hit
  // sound -> dCcD_SE_WOOD
  daPy_lk_c* b = ::zm::g_body;
  if (zm_wood_sword() && b != nullptr &&
      b->mEquipItem == daPy_lk_c::daPyItem_SWORD_e &&
      (tp_se == ::dCcD_SE_SWORD_STAB || tp_se == ::dCcD_SE_SWORD ||
       tp_se == ::dCcD_SE_SWORD_RUN)) {
    return ::dCcD_SE_WOOD;
  }
  return tp_se;
}

// After his item models are placed (tww d_a_player_main.cpp, right after
// mSwordTopPos is set; the Collection screen's preview after its setItemModel):
// TP's sword in his hand or on his back, and his reach to its tip
void zm_wood_frame(daPy_lk_c* b) {
  const bool wood = zm_wood_sword();
  WoodSheath(b, wood);
  s_wood.placed = false;
  if (!wood || b->mpCLModel == nullptr) {
    return;
  }
  J3DModel* sword = WoodModel(b);
  if (!sword) {
    return;
  }
  static const bool kReadBack = [] {
    if (const char* v = std::getenv("ZM_DEV_WOODBACK")) {
      std::sscanf(v, "%f,%f,%f,%f,%f,%f", &s_back[0], &s_back[1], &s_back[2],
                  &s_back[3], &s_back[4], &s_back[5]);
    }
    return true;
  }();
  (void)kReadBack;
  s_wood.in_hand = b->mEquipItem == daPy_lk_c::daPyItem_SWORD_e &&
                   b->mpEquipItemModel != nullptr;
  if (s_wood.in_hand) {
    // on the Hero's blade line: SWAroot (moved by WW's sword animations), the
    // blade along nsword_top
    static const s16 kBladeAngle =
        static_cast<s16>(cM_atan2s(kBladeTop.y, kBladeTop.x));
    ::mDoMtx_stack_c::copy(
        b->mpEquipItemModel->getAnmMtx(SWA_JNT_SWAROOT_JNT_e));
    ::mDoMtx_stack_c::ZrotM(kBladeAngle);
    // lab, live: a line WOODHAND=tx,ty,tz,rxDeg,ryDeg,rzDeg,sx,syz in the
    // tuning file (ZM_DEV_LANTERN_FILE), re-read every 10 frames: along the
    // blade, across, ..., the scale of its length / thickness
    //
    // (user, 2026-11-24: his fist on the wrapped handle)
    static f32 s_hand[8] = {2.0f, 4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.6f};
    static int s_hand_tick = 0;
    static const char* s_hand_file = std::getenv("ZM_DEV_LANTERN_FILE");
    if (s_hand_file != nullptr && (s_hand_tick++ % 10) == 0) {
      if (FILE* f = std::fopen(s_hand_file, "r")) {
        char line[160];
        while (std::fgets(line, sizeof(line), f)) {
          if (!std::strncmp(line, "WOODHAND=", 9)) {
            std::sscanf(line + 9, "%f,%f,%f,%f,%f,%f,%f,%f", &s_hand[0],
                        &s_hand[1], &s_hand[2], &s_hand[3], &s_hand[4],
                        &s_hand[5], &s_hand[6], &s_hand[7]);
          }
        }
        std::fclose(f);
      }
    }
    ::mDoMtx_stack_c::transM(s_hand[0], s_hand[1], s_hand[2]);
    ::mDoMtx_stack_c::XYZrotM(static_cast<s16>(cM_deg2s(s_hand[3])),
                              static_cast<s16>(cM_deg2s(s_hand[4])),
                              static_cast<s16>(cM_deg2s(s_hand[5])));
    ::mDoMtx_stack_c::scaleM(s_hand[6], s_hand[7], s_hand[7]);
  } else {
    ::mDoMtx_stack_c::copy(b->mpCLModel->getAnmMtx(CL_JNT_CL_PODA_e));
    ::mDoMtx_stack_c::transM(s_back[0], s_back[1], s_back[2]);
    ::mDoMtx_stack_c::XYZrotM(static_cast<s16>(cM_deg2s(s_back[3])),
                              static_cast<s16>(cM_deg2s(s_back[4])),
                              static_cast<s16>(cM_deg2s(s_back[5])));
  }
  ::mDoMtx_stack_c::scaleM(kSwordScale, kSwordScale, kSwordScale);
  MTXCopy(::mDoMtx_stack_c::get(), s_wood.mtx);
  // TP's cord (material 1) only on his back (setSelectEquipItem / setSwordModel
  // / offSwordModel)
  if (s_wood.data->getMaterialNum() > 1) {
    J3DShape* cord = s_wood.data->getMaterialNodePointer(1)->getShape();
    if (s_wood.in_hand) {
      cord->hide();
    } else {
      cord->show();
    }
  }
  sword->setBaseTRMtx(s_wood.mtx);
  sword->calc();
  s_wood.placed = true;
  // TP: the held model's tip
  if (s_wood.in_hand) {
    ::mDoMtx_multVec(s_wood.mtx, &kTpTop, &b->mSwordTopPos);
  }
  if (WoodTrace()) {
    static int s_n = 0;
    if ((s_n++ % 30) == 0) {
      ::zm::Dev("wood: proc {} {} tip ({:.0f},{:.0f},{:.0f})",
                static_cast<int>(b->mCurProc),
                s_wood.in_hand ? "in hand" : "on back", b->mSwordTopPos.x,
                b->mSwordTopPos.y, b->mSwordTopPos.z);
    }
  }
  // his sword colliders' hits this frame, with their TP hit-sound type
  // (dCcD_SE_WOOD = 5)
  for (int i = 0; i < 3; ++i) {
    if (b->mAtCps[i].ChkAtHit()) {
      ::fopAc_ac_c* hit = b->mAtCps[i].GetAtHitAc();
      ::zm::Dev("wood: hit {} (profile {:#x}) se {} (TP dCcD_SE_WOOD = {})",
                reinterpret_cast<const void*>(hit),
                hit ? static_cast<int>(::fopAcM_GetName(hit)) : -1,
                static_cast<int>(b->mAtCps[i].GetAtSe()),
                static_cast<int>(::dCcD_SE_WOOD));
      break;
    }
  }
  if (b->mAtCyl.ChkAtHit()) {  // (spins)
    ::fopAc_ac_c* hit = b->mAtCyl.GetAtHitAc();
    ::zm::Dev(
        "wood: spin hit {} (profile {:#x}) proc {} se {} (TP dCcD_SE_WOOD = {})",
        reinterpret_cast<const void*>(hit),
        hit ? static_cast<int>(::fopAcM_GetName(hit)) : -1,
        static_cast<int>(b->mCurProc), static_cast<int>(b->mAtCyl.GetAtSe()),
        static_cast<int>(::dCcD_SE_WOOD));
  }
}

// setLightSaver with the Wooden Sword (user pick 2026-11-03): no blade glow or
// glint (TP: none for the Wooden Sword), but WW's green parry-chance flash
// stays - a gameplay cue - on the blade. tww: in the parry chance
// (checkChanceMode) with A = Parry, once per 30 frames (m355C): LIGHTSAVER01 in
// g_prm1 green and a rumble.
BOOL zm_wood_parry_flash(daPy_lk_c* b) {
  if (!zm_wood_sword() || b->mEquipItem != daPy_lk_c::daPyItem_SWORD_e) {
    return FALSE;
  }
  // Lab: ZM_DEV_WOODPARRY=1 - the flash whenever he is locked on, to see it
  // without waiting for a TP enemy's parry chance (tp_parry.cpp / ww_parry.inc)
  static const bool kDevWoodParryOn =
      std::getenv("ZM_DEV_WOODPARRY") != nullptr;
  const bool chance = kDevWoodParryOn
                          ? b->mpAttnActorLockOn != nullptr
                          : (b->checkChanceMode() &&
                             dComIfGp_getDoStatus() == dActStts_PARRY_e);
  if (s_wood.placed && s_wood.in_hand && !b->checkDemoSwordNoDraw(0) &&
      chance && b->m355C == 0) {
    static const GXColor kGreenPrm1 = {0x80, 0xFF, 0x64, 0xFF};
    JPABaseEmitter* e = dComIfGp_particle_setP1(
        dPa_name::ID_AK_JN_LIGHTSAVER01, &b->current.pos, nullptr, nullptr,
        0xFF, nullptr, -1, &kGreenPrm1, &kGreenPrm1, nullptr);
    dComIfGp_getVibration().StartShock(6, 1, cXyz(0.0f, 1.0f, 0.0f));
    if (e != nullptr) {
      // on the blade, along it (WW puts it on the blade joint, blade along x -
      // as TP's model)
      ::mDoMtx_stack_c::copy(s_wood.mtx);
      ::mDoMtx_stack_c::transM(50.0f, 0.0f, 0.0f);
      ::mDoMtx_stack_c::scaleM(1.0f / kSwordScale, 1.0f / kSwordScale,
                               1.0f / kSwordScale);
      e->setGlobalRTMatrix(::mDoMtx_stack_c::get());
      b->m355C = 0x1e;
    }
    ::zm::Dev(
        "wood: parry-chance flash on the blade (LIGHTSAVER01 green, emitter {})",
        reinterpret_cast<const void*>(e));
  }
  if (b->m355C > 0 && !b->checkChanceMode()) {
    --b->m355C;
  }
  return TRUE;
}

// Draw / put-away with the Wooden Sword: WW's item take-out sound, not the
// metal sword sounds (TP: Z2SE_AL_ITEM_TAKEOUT_FAST)
u32 zm_wood_draw_se(u32 se) {
  if (!zm_wood_sword()) {
    return se;
  }
  ::zm::Dev(
      "wood: {} sound {:#x} (WW JA_SE_LK_ITEM_TAKEOUT) instead of {:#x} (WW metal {})",
      se == static_cast<u32>(JA_SE_LK_SW_PULLOUT_S) ? "draw" : "put-away",
      static_cast<u32>(JA_SE_LK_ITEM_TAKEOUT), se,
      se == static_cast<u32>(JA_SE_LK_SW_PULLOUT_S) ? "JA_SE_LK_SW_PULLOUT_S"
                                                    : "JA_SE_LK_SW_PUTIN_S");
  return JA_SE_LK_ITEM_TAKEOUT;
}

// The sword striking a wall (tww changeCutReverseProc): WW's wood-weapon sound
// as for WW's Boko stick; the port rule skips the sparks / chips (TP: no wall
// effects for the Wooden Sword)
bool zm_wood_wall_hit(daPy_lk_c* b) {
  if (!zm_wood_sword() || b->mEquipItem != daPy_lk_c::daPyItem_SWORD_e) {
    return false;
  }
  ::zm::Dev(
      "wood: wall hit at ({:.0f},{:.0f},{:.0f}) - sound {:#x} (WW JA_SE_LK_W_WEP_HIT, wood weapon), no sparks / chips",
      b->mLinkLinChk.GetCrossP()->x, b->mLinkLinChk.GetCrossP()->y,
      b->mLinkLinChk.GetCrossP()->z, static_cast<u32>(JA_SE_LK_W_WEP_HIT));
  return true;
}

// The spin charge is full (tww procCutTurnMove: m34D0 reaches 0 - the Hurricane
// Spin's): with the Wooden Sword TP's own charged sound (d_a_alink_effect.inc:
// checkWolf() || checkWoodSwordEquip() -> Z2SE_WOLF_POWER_COME), WW's sword
// charge hum off (port rule)
void zm_wood_charged(daPy_lk_c* b) {
  if (!zm_wood_sword() || b->mEquipItem != daPy_lk_c::daPyItem_SWORD_e) {
    return;
  }
  if (::daAlink_c* a = ::daAlink_getAlinkActorClass()) {
    a->seStartOnlyReverb(::Z2SE_WOLF_POWER_COME);
  }
  ::zm::Dev(
      "wood: spin charged - TP sound Z2SE_WOLF_POWER_COME ({:#x}) instead of WW's sword charge hum",
      static_cast<u32>(::Z2SE_WOLF_POWER_COME));
}
}  // namespace ww

namespace zm {
// His draw list (hooks.cpp after WwBodyDrawList; the Collection screen's
// preview): with the Wooden Sword, TP's sword instead of the Hero's Sword - in
// his hand (blade swa; hilt swgripa dropped) or on his back (hilt swgripa); no
// Hero's glow, stab flash or sheath. Without TP's model (not loaded) the Hero's
// Sword stays.
void WwWoodDrawList(J3DModel** list, bool* update, bool* effect, int* n) {
  ww::daPy_lk_c* b = g_body;
  if (b == nullptr || !ww::zm_wood_sword() || !ww::s_wood.placed ||
      ww::s_wood.model == nullptr) {
    return;
  }
  J3DModel* sword = ww::s_wood.model;
  const bool in_hand = ww::s_wood.in_hand;
  int k = 0;
  bool added = false;
  for (int i = 0; i < *n; ++i) {
    J3DModel* m = list[i];
    bool upd = update[i], fx = effect[i];
    if (m == b->mpSwordModel1 || m == b->mpSwordTipStabModel ||
        m == b->mpPodmsModel) {
      continue;
    }
    if (in_hand && m == b->mpEquipItemModel &&
        b->mEquipItem == ww::daPy_lk_c::daPyItem_SWORD_e) {
      m = sword;
    } else if (m == b->mpEquippedSwordModel) {
      if (in_hand) {
        continue;  // (the Hero's hilt in his hand)
      }
      m = sword;
    }
    if (m == sword) {
      if (added) {
        continue;
      }
      added = true;
      upd = false;  // placed and calculated in his frame (zm_wood_frame)
      fx = false;
    }
    list[k] = m;
    update[k] = upd;
    effect[k] = fx;
    ++k;
  }
  *n = k;
}

// Lab: ZM_DEV_EQUIP=3 - TP's Wooden Sword and Wooden Shield, once per Link, TP
// Link's models too (his draw hook)
void WwWoodLab(daAlink_c* link) {
  static const bool kDevEquipOn = [] {
    const char* v = std::getenv("ZM_DEV_EQUIP");
    return v && *v == '3';
  }();
  static fpc_ProcID s_done = fpcM_ERROR_PROCESS_ID_e;
  static int s_frames = 0;
  if (!kDevEquipOn || link == nullptr || s_done == fopAcM_GetID(link)) {
    return;
  }
  if (++s_frames < 30) {
    return;
  }
  s_done = fopAcM_GetID(link);
  s_frames = 0;
  ::dComIfGs_onItemFirstBit(::dItemNo_WOOD_STICK_e);
  ::dComIfGs_onItemFirstBit(::dItemNo_WOOD_SHIELD_e);
  ::dComIfGs_setSelectEquipSword(::dItemNo_WOOD_STICK_e);
  ::dComIfGs_setSelectEquipShield(::dItemNo_WOOD_SHIELD_e);
  link->setSelectEquipItem(FALSE);
  Dev("lab: equipped TP Wooden Sword and Wooden Shield");
}
}  // namespace zm
