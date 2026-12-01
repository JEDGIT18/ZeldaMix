// TP's wooden shields on WW Link (decision D10, 2026-11-21: TP's own shield
// model toon-lit, TP's burn rule). Included at the end of player_unit.cc, after
// body.inc.
// Included at file scope: the file opens namespace ww and namespace zm itself.
//
// TP (d_a_player.cpp / d_a_alink_swindow.inc): two wooden shields - the Ordon
// Shield (dItemNo_WOOD_SHIELD_e 0x2A, "carving": archive CWShd, model al_shb)
// and the shop Wooden Shield (dItemNo_SHIELD_e 0x2B: SWShd, al_shc), two
// models; checkWoodShieldEquip is true for both. The Hylian Shield (HyShd
// al_sha) is not wood and stays as today: WW Link carries his Mirror Shield for
// it (sheets/equipment.json), untouched here.
//
// LOOK: TP's model, toon-shaded like his other TP gear (slingshot.inc
// ZmToonModelData), drawn where WW puts his Hero's Shield (sha) in every
// state - hand, back, guard (its shield animation atngsha moves sha's root
// joint: the TP model follows that joint), rolls, Epona, swimming, the
// Collection screen's preview - lined up on the Hero's face and sized like it
// (as his Wooden Sword is sized like the Hero's Sword).
//
// LOGIC (TP, d_a_alink_damage.inc / d_a_alink.cpp / d_a_alink_guard.inc /
// d_a_alink_effect.inc):
// - Catches fire when a fire blow (dCcD_MTRL_FIRE) hits it in his hand (TG
//   shield hit, not in the guard slip, not while the Magic Armor takes the
//   damage): timer field_0x2fcb = 120, Z2SE_AL_BURN_START. Also when a fire
//   arrow sticks in it (d_a_e_arrow -> setArrowShieldActor: TP's own code sets
//   the timer on TP Link).
// - Burns while it is in his hand above water: -1 a frame; flames
//   ZI_J_LK_SH_BURN_A/B on the shield, the Z2SE_AL_BURNING loop, the shield
//   darkened (TevColor down to -32). Put on his back or in water: it goes out.
// - At 0: the shield is gone - dMeter2Info_setShield(NONE, true) (equip none,
//   its item bit off), arrows stuck in it fall (stickArrowIncrement(1)),
//   burn-out puff ZI_J_LK_SH_BURN_C/D, "Your shield burned up..." (message
//   2047, 90 frames), Z2SE_AL_WOOD_SHIELD_BURN; in a LV2 save-table stage
//   (Goron Mines) without the Hylian Shield owned: switch 0x6F on.
// - Guard sound with a wooden shield: TP's setGuardSe - the blow's hit sound
//   against wood (startCollisionSE(hit, 0x29), no rebound; bombs
//   Z2SE_HIT_METAL_WEAPON) instead of WW's metal clang.
// TP Link's own fields carry the state (field_0x2fcb, field_0x3260 flames,
// stuck arrows): his shield matrix is set to WW Link's TP shield each frame, so
// TP's arrows that stick in it (setArrowShieldPos -> getShieldMtx) sit on it.
// Not on TP's event frames (the puppet: TP's own execute runs his burn rule
// then).
//
// Port rules (tools/ww_port_patch.py "TP wooden shields"): ZmTpshieldFrame
// after his item models, ZmTpshieldGuard in his guard clang. body.inc:
// ZmTpshieldPre before his execute. Draw: zm::WwTpshieldDrawList
// (tp_player_hooks.cc, the preview in link_switch.inc), burning tint
// zm::WwTpshieldTint (tp_player_hooks.cc). Lab:
// ZM_DEV_SHIELD=ordon|wooden|hylian|none (equip that shield once; WW and TP
// Link labs), ZM_DEV_SHIELDTUNE=<file> (live placement lines, re-read every 30
// frames: HAND / BACK tx ty tz rxDeg ryDeg rzDeg, SCALE s, SWAP
// ordon|wooden|hylian|none, BOTH 1 = the Hero's Shield drawn too, BURN n = set
// the burn timer to n once), ZM_DEV_SHIELDTRACE=1 (placement every second).
// Always traced: model loads, burn start / out / put out, guard sounds, stuck
// arrows let go.

namespace ww {
namespace {
// Where a TP wooden shield's model is read from, and its name for the trace.
struct TpShieldKind {
  const char* arc;
  const char* bmd;
  const char* name;
};
// By TpshieldKind(): 0 the Ordon Shield, 1 the Wooden Shield.
constexpr TpShieldKind kTpShields[2] = {
    {"/res/Object/CWShd.arc", "al_shb.bmd", "Ordon Shield"},
    {"/res/Object/SWShd.arc", "al_shc.bmd", "Wooden Shield"},
};

// Placement on the Hero's Shield root joint (sharoot): there his face is
// centred at (3.8, -7.7, 5.2) (where sha's four face pieces sha1-4 sit), up +y,
// out +z; TP's model: hand at its origin, up +y (the point at -y), out +z, face
// centre
// (-15, 0, 18) (TP's arrow centre, d_a_alink_guard.inc getArrowShieldOffset).
// Same axes, so the TP face centre goes on the Hero's: t = (3.8, -7.7, 5.2) -
// scale * (-15, 0, 18). Scale 0.8: as big as the Hero's Shield on him (TP's
// round shield ~60 across, the Hero's ~45 tall / ~31 wide; checked over it in
// the lab with ZM_DEV_SHIELDTUNE BOTH 1).
struct TpShieldTune {
  // tx ty tz rxDeg ryDeg rzDeg in his hand / on his back (HAND / BACK lines)
  f32 hand[6] = {15.8f, -7.7f, -9.2f, 0.0f, 0.0f, 0.0f};
  f32 back[6] = {15.8f, -7.7f, -9.2f, 0.0f, 0.0f, 0.0f};
  f32 scale = 0.8f;
  bool both = false;  // BOTH 1: the Hero's Shield drawn too
  int burn = -1;      // BURN n of the last read, -1 for none
};
// The placement in use: the defaults above, or ZM_DEV_SHIELDTUNE's lines.
TpShieldTune s_shd_tune;

// TP's wooden shield models on WW Link (by kind) and this frame's placement.
struct TpShield {
  // The resource heap the models were made in; a different heap means HD Link
  // was reloaded and everything here starts over.
  JKRHeap* heap = nullptr;
  J3DModelData* data[2] = {};
  J3DModel* model[2] = {};
  // Set while loading and left set if the load failed (no retry on this heap).
  bool missing[2] = {};
  int cur = -1;  // the TP shield placed this frame (0 Ordon, 1 Wooden), -1 none
  // ... in his hand (TP: its collision on; burning goes on)
  bool in_hand = false;
  Mtx mtx;                // its base matrix this frame (scaled)
  bool pre_fire = false;  // ZmTpshieldPre started the fire this frame (trace)
  // TP's STICK_ARROW_RESET set by us last frame (TP clears it in its execute)
  bool arrow_reset = false;
};
// The one set; zm::WwTpshieldDrawList and zm::WwTpshieldTint read it too.
TpShield s_shd;

// Returns the TP wooden shield equipped: 0 Ordon, 1 Wooden, -1 another or none.
int TpshieldKind() {
  const u8 s = ::dComIfGs_getSelectEquipShield();
  return s == ::dItemNo_WOOD_SHIELD_e ? 0 : s == ::dItemNo_SHIELD_e ? 1 : -1;
}

// Reads ZM_DEV_SHIELDTUNE's HAND, BACK, SCALE, BOTH and BURN lines every 30
// frames (no BACK line: BACK = HAND). A BURN n > 0 that differs from the last
// read sets TP Link's burn timer to n.
void TpshieldTuneRead() {
  static const char* s_path = std::getenv("ZM_DEV_SHIELDTUNE");
  static int s_n = 0;
  if (s_path == nullptr || (s_n++ % 30) != 0) {
    return;
  }
  FILE* f = std::fopen(s_path, "r");
  if (f == nullptr) {
    return;
  }
  char line[160];
  bool back_set = false;
  TpShieldTune t = s_shd_tune;
  t.burn = -1;
  while (std::fgets(line, sizeof(line), f)) {
    f32 v[6];
    if (std::sscanf(line, "HAND %f %f %f %f %f %f", &v[0], &v[1], &v[2], &v[3],
                    &v[4], &v[5]) == 6) {
      std::memcpy(t.hand, v, sizeof(v));
    } else if (std::sscanf(line, "BACK %f %f %f %f %f %f", &v[0], &v[1], &v[2],
                           &v[3], &v[4], &v[5]) == 6) {
      std::memcpy(t.back, v, sizeof(v));
      back_set = true;
    } else if (std::sscanf(line, "SCALE %f", &v[0]) == 1) {
      t.scale = v[0];
    } else if (int i = 0; std::sscanf(line, "BOTH %d", &i) == 1) {
      t.both = i != 0;
    } else if (std::sscanf(line, "BURN %d", &i) == 1) {
      t.burn = i;
    }
  }
  std::fclose(f);
  if (!back_set) {
    std::memcpy(t.back, t.hand, sizeof(t.hand));
  }
  static int s_last_burn = -1;
  const bool changed =
      std::memcmp(t.hand, s_shd_tune.hand, sizeof(t.hand)) != 0 ||
      std::memcmp(t.back, s_shd_tune.back, sizeof(t.back)) != 0 ||
      t.scale != s_shd_tune.scale || t.both != s_shd_tune.both;
  const int burn = t.burn;
  s_shd_tune = t;
  if (changed) {
    ::zm::Dev(
        "shield tune: hand {:.2f} {:.2f} {:.2f} {:.0f} {:.0f} {:.0f} back {:.2f} {:.2f} {:.2f} {:.0f} {:.0f} {:.0f} scale {:.3f} both {}",
        t.hand[0], t.hand[1], t.hand[2], t.hand[3], t.hand[4], t.hand[5],
        t.back[0], t.back[1], t.back[2], t.back[3], t.back[4], t.back[5],
        t.scale, static_cast<int>(t.both));
  }
  if (burn != s_last_burn) {
    s_last_burn = burn;
    if (burn > 0) {
      if (::daAlink_c* a = ::daAlink_getAlinkActorClass()) {
        a->field_0x2fcb = static_cast<u8>(burn);
        // (not TP's own code: the trace below must not say so)
        s_shd.pre_fire = true;
        ::zm::Dev("shield tune: burn timer set to {}", burn);
      }
    }
  }
}

// dev (ZM_DEV_SHIELDTRACE): a model's materials - colour channel 0, colours,
// TEV stages (raw)
void TpshieldDump(J3DModelData* d, const char* what) {
  for (u16 i = 0; i < d->getMaterialNum(); ++i) {
    J3DMaterial* m = d->getMaterialNodePointer(i);
    J3DColorBlock* cb = m->getColorBlock();
    J3DTevBlock* tev = m->getTevBlock();
    J3DColorChan* c0 = cb->getColorChan(0);
    const J3DGXColor* mc = cb->getMatColor(0);
    const J3DGXColor* ac = cb->getAmbColor(0);
    ::zm::Dev(
        "shield mat {} {}: chans {} c0 en {} mat {} amb {} lights {:#x} | mat {} {} {} amb {} {} {} | stages {} tex {} {}",
        what, i, static_cast<int>(cb->getColorChanNum()),
        c0 ? static_cast<int>(c0->getEnable()) : -1,
        c0 ? static_cast<int>(c0->getMatSrc()) : -1,
        c0 ? static_cast<int>(c0->getAmbSrc()) : -1,
        c0 ? static_cast<int>(c0->getLightMask()) : -1,
        mc ? static_cast<int>(mc->r) : -1, mc ? static_cast<int>(mc->g) : -1,
        mc ? static_cast<int>(mc->b) : -1, ac ? static_cast<int>(ac->r) : -1,
        ac ? static_cast<int>(ac->g) : -1, ac ? static_cast<int>(ac->b) : -1,
        static_cast<int>(tev->getTevStageNum()),
        static_cast<int>(tev->getTexNo(0)), static_cast<int>(tev->getTexNo(1)));
    for (u32 st = 0; st < tev->getTevStageNum(); ++st) {
      const u8* r = reinterpret_cast<const u8*>(tev->getTevStage(st));
      const J3DTevOrder* o = tev->getTevOrder(st);
      ::zm::Dev(
          "shield mat {} {} stage {}: {:02x} {:02x} {:02x} {:02x} {:02x} {:02x} {:02x} {:02x} order {} {} {} ksel {} {}",
          what, i, st, r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7],
          o ? static_cast<int>(o->mTexCoord) : -1,
          o ? static_cast<int>(o->getTexMap()) : -1,
          o ? static_cast<int>(o->mColorChan) : -1,
          static_cast<int>(tev->getTevKColorSel(st)),
          static_cast<int>(tev->getTevKAlphaSel(st)));
    }
    for (u32 r = 0; r < 4; ++r) {
      const J3DGXColorS10* c = tev->getTevColor(r);
      const J3DGXColor* kc = tev->getTevKColor(r);
      ::zm::Dev(
          "shield mat {} {} C{} {} {} {} {} K{} {} {} {} {}", what, i, r,
          c ? static_cast<int>(c->r) : -1, c ? static_cast<int>(c->g) : -1,
          c ? static_cast<int>(c->b) : -1, c ? static_cast<int>(c->a) : -1, r,
          kc ? static_cast<int>(kc->r) : -1, kc ? static_cast<int>(kc->g) : -1,
          kc ? static_cast<int>(kc->b) : -1, kc ? static_cast<int>(kc->a) : -1);
    }
  }
}

// TP's shield model data (read fresh from its archive on the disc, as the
// Wooden Sword's: TP Link's loaded copy is TP's own and already turned into his
// models), shaded as his other TP wooden gear (ZmGearBand: TP's own lit stage
// with the toon band x TP's lit colour in the lit colour's place - TP's x4
// tone, dark textures made for it, TP's TevColor x4); once into his resource
// heap. (D71 / D79: the first build's HD tone with a gain of 2.0 was 1.02-1.27
// of TP Link's shield on main's lighting, this one 0.90-1.04.)
J3DModel* TpshieldModel(daPy_lk_c* b, int k) {
  JKRHeap* heap = ::zm::WwResHeap();
  if (!heap) {
    return nullptr;
  }
  if (heap != s_shd.heap) {  // HD Link (re)loaded: his heap is new
    s_shd = TpShield{};
    s_shd.heap = heap;
  }
  if (s_shd.model[k] || s_shd.missing[k]) {
    return s_shd.model[k];
  }
  s_shd.missing[k] = true;
  const TpShieldKind& kind = kTpShields[k];
  JKRHeap* old = mDoExt_setCurrentHeap(heap);
  constexpr u32 kSize = 0x6000;  // al_shb.bmd 0x3AC0, al_shc.bmd 0x4200
  u8* bmd = reinterpret_cast<u8*>(heap->alloc(kSize, 0x20));
  u32 got = 0;
  if (bmd != nullptr) {
    if (JKRArchive* arc =
            JKRArchive::mount(kind.arc, JKRArchive::MOUNT_DVD, heap,
                              JKRArchive::MOUNT_DIRECTION_HEAD)) {
      got = arc->readResource(bmd, kSize, static_cast<u32>(0), kind.bmd);
      arc->unmount();
    }
  }
  if (got != 0) {
    s_shd.data[k] =
        static_cast<J3DModelData*>(::dRes_info_c::loaderBasicBmd('BMWR', bmd));
  }
  if (s_shd.data[k] != nullptr) {
    if (std::getenv("ZM_DEV_SHIELDTRACE")) {
      TpshieldDump(s_shd.data[k], "TP's");
    }
    // (ZM_DEV_GEARBAND=1,1: TP's own tone)
    const int n = ZmToonModelData(b, s_shd.data[k], heap, ZmGearBand(true));
    if (std::getenv("ZM_DEV_SHIELDTRACE")) {
      TpshieldDump(s_shd.data[k], "toon");
    }
    // his item models' diff flags, + 4: TP's ambient each frame
    s_shd.model[k] =
        ::mDoExt_J3DModel__create(s_shd.data[k], 0x80000, 0x37221226);
    ::zm::Dev(
        "shield: TP's {} ({} from {}, {} bytes), {} of {} materials toon-shaded",
        kind.name, kind.bmd, kind.arc, got, n,
        static_cast<int>(s_shd.data[k]->getMaterialNum()));
  } else {
    ::zm::Dev(
        "shield: {} not read from {} ({} bytes) - the Hero's Shield stays",
        kind.bmd, kind.arc, got);
  }
  mDoExt_setCurrentHeap(old);
  s_shd.missing[k] = s_shd.model[k] == nullptr;
  return s_shd.model[k];
}

// TP's stickArrowIncrement(`all`) on TP Link: 1 lets go of every arrow stuck
// in the shield, 0 counts their timers down and lets go of those at 0. When TP
// sets STICK_ARROW_RESET, ZmTpshieldFrame clears it next frame.
void TpshieldStickArrows(::daAlink_c* a, int all) {
  int before = 0;
  for (int i = 0; i < 16; ++i) {
    before += a->mShieldArrowIDs[i] != fpcM_ERROR_PROCESS_ID_e ? 1 : 0;
  }
  a->stickArrowIncrement(all);
  if (a->checkResetFlg0(::daPy_py_c::RFLG0_STICK_ARROW_RESET)) {
    s_shd.arrow_reset = true;
    int after = 0;
    for (int i = 0; i < 16; ++i) {
      after += a->mShieldArrowIDs[i] != fpcM_ERROR_PROCESS_ID_e ? 1 : 0;
    }
    ::zm::Dev("shield: {} arrows stuck in it let go ({})", before - after,
              all ? "all: shield gone / not wood" : "on his back");
  }
}

// TP setWoodShieldBurnEffect / setWoodShieldBurnOutEffect on WW Link's TP
// shield (sized with it)
void TpshieldFlames(::daAlink_c* a) {
  static const u16 kName[2] = {::ID_ZI_J_LK_SH_BURN_A, ::ID_ZI_J_LK_SH_BURN_B};
  const JGeometry::TVec3<f32> sc(s_shd_tune.scale, s_shd_tune.scale,
                                 s_shd_tune.scale);
  for (int i = 0; i < 2; ++i) {
    if (::JPABaseEmitter* e = a->setEmitter(&a->field_0x3260[i], kName[i],
                                            &a->current.pos, nullptr)) {
      e->setGlobalRTMatrix(s_shd.mtx);
      e->setGlobalScale(sc);
    }
  }
  a->seStartOnlyReverbLevel(::Z2SE_AL_BURNING);
}

// The burn timer reached 0: TP's burn-out (see LOGIC above) on WW Link's TP
// shield.
void TpshieldBurnOut(::daAlink_c* a, daPy_lk_c* b) {
  static const u16 kName[2] = {::ID_ZI_J_LK_SH_BURN_C, ::ID_ZI_J_LK_SH_BURN_D};
  const u8 was = ::dComIfGs_getSelectEquipShield();
  ::dMeter2Info_setShield(::dItemNo_NONE_e, true);
  TpshieldStickArrows(a, 1);
  const JGeometry::TVec3<f32> sc(s_shd_tune.scale, s_shd_tune.scale,
                                 s_shd_tune.scale);
  for (int i = 0; i < 2; ++i) {
    if (::JPABaseEmitter* e =
            ::dComIfGp_particle_setColor(kName[i], &a->current.pos, &a->tevStr,
                                         nullptr, nullptr, 0.0f, -1)) {
      e->setGlobalRTMatrix(s_shd.mtx);
      e->setGlobalScale(sc);
    }
  }
  a->field_0x2fcb = 1;
  a->clearWoodShieldBurnEffect();
  // "Your shield burned up..."
  ::dMeter2Info_setFloatingMessage(2047, 90, false);
  bool sw = false;
  if (::dStage_stagInfo_GetSaveTbl(::dComIfGp_getStage()->getStagInfo()) ==
          ::dStage_SaveTbl_LV2 &&
      !::dComIfGs_isItemFirstBit(::dItemNo_HYLIA_SHIELD_e)) {
    ::fopAcM_onSwitch(a, 0x6F);
    sw = true;
  }
  a->seStartOnlyReverb(::Z2SE_AL_WOOD_SHIELD_BURN);
  ::zm::Dev(
      "shield: burned up (TP) - {:#x} -> equip {:#x}, item bit {:#x} {}, message 2047, Z2SE_AL_WOOD_SHIELD_BURN{} | proc {} at ({:.0f},{:.0f},{:.0f})",
      static_cast<int>(was),
      static_cast<int>(::dComIfGs_getSelectEquipShield()),
      static_cast<int>(was),
      ::dComIfGs_isItemFirstBit(was) ? "still on" : "off",
      sw ? ", switch 0x6F on (LV2)" : "", static_cast<int>(b->mCurProc),
      b->current.pos.x, b->current.pos.y, b->current.pos.z);
}

// Puts a burning shield's fire out (TP clearWoodShieldBurnEffect); `why` goes
// to the trace.
void TpshieldPutOut(::daAlink_c* a, const char* why) {
  if (a->field_0x2fcb == 0) {
    return;
  }
  ::zm::Dev("shield: fire out ({}) at timer {}", why,
            static_cast<int>(a->field_0x2fcb));
  a->clearWoodShieldBurnEffect();
}

// Lab: that shield (ordon|wooden|hylian|none) equipped as the Collection screen
// does (dMeter2Info_setShield + setShieldChange). Not in an event: TP Link's
// shield model is gone for some frames (loadShieldModelDVD) and TP's own
// execute, which runs then, reads it (in the game it only changes in the paused
// menu). false = try again later
bool TpshieldLabEquip(::daAlink_c* link, const char* name) {
  u8 item = ::dItemNo_NONE_e;
  if (std::strcmp(name, "ordon") == 0) {
    item = ::dItemNo_WOOD_SHIELD_e;
  }
  if (std::strcmp(name, "wooden") == 0) {
    item = ::dItemNo_SHIELD_e;
  }
  if (std::strcmp(name, "hylian") == 0) {
    item = ::dItemNo_HYLIA_SHIELD_e;
  }
  if (::dComIfGp_event_runCheck()) {
    return false;
  }
  if (item != ::dItemNo_NONE_e) {
    ::dComIfGs_onItemFirstBit(item);
  }
  ::dMeter2Info_setShield(item, false);
  link->setShieldChange();
  ::zm::Dev("lab: shield {} ({:#x}) equipped as the Collection screen does",
            name, static_cast<int>(item));
  return true;
}

// Lab: ZM_DEV_SHIELD=ordon|wooden|hylian|none - that shield equipped (and
// owned) once per Link, 40 frames in (after ZM_DEV_EQUIP's at 30); TP Link
// reloads his shield model (setShieldChange)
void TpshieldLab(::daAlink_c* link) {
  static const char* s_v = std::getenv("ZM_DEV_SHIELD");
  static fpc_ProcID s_done = fpcM_ERROR_PROCESS_ID_e;
  static int s_frames = 0;
  if (s_v == nullptr || link == nullptr || s_done == fopAcM_GetID(link)) {
    return;
  }
  if (++s_frames < 40 || !TpshieldLabEquip(link, s_v)) {
    return;
  }
  s_done = fopAcM_GetID(link);
  s_frames = 0;
}

// dev tune line SWAP ordon|wooden|hylian|none (both Links): equipped as the
// Collection screen does, when the name changes
void TpshieldLabSwap(::daAlink_c* link) {
  static const char* s_path = std::getenv("ZM_DEV_SHIELDTUNE");
  static int s_n = 0;
  static char s_last[16] = "";
  static fpc_ProcID s_owner = fpcM_ERROR_PROCESS_ID_e;
  if (s_path == nullptr || link == nullptr) {
    return;
  }
  if (s_owner != fopAcM_GetID(link)) {
    s_owner = fopAcM_GetID(link), s_n = 1;
  }
  if ((s_n++ % 30) != 0 || s_n < 90) {
    return;  // (not while a new Link loads)
  }
  FILE* f = std::fopen(s_path, "r");
  if (f == nullptr) {
    return;
  }
  char line[160], name[16] = "";
  while (std::fgets(line, sizeof(line), f)) {
    std::sscanf(line, "SWAP %15[a-z]", name);
  }
  std::fclose(f);
  if (name[0] != 0 && std::strcmp(name, s_last) != 0 &&
      TpshieldLabEquip(link, name)) {
    // NOLINTNEXTLINE(runtime/printf): name (%15[a-z]) fits s_last[16]
    std::strcpy(s_last, name);
  }
}

// (TP reloads its shield model only in the Collection screen's preview,
// statusWindowExecute: the lab does it, all in one go - TP Link's own execute
// reads the model every frame)
void TpshieldLabLoad(::daAlink_c* link) {
  static const bool kDevShieldOn =
      std::getenv("ZM_DEV_SHIELD") != nullptr ||
      std::getenv("ZM_DEV_SHIELDTUNE") != nullptr ||
      std::getenv("ZM_DEV_SHIELDSWAP") != nullptr;
  if (!kDevShieldOn || link == nullptr ||
      link->getShieldChangeWaitTimer() == 0) {
    return;
  }
  int n = 0;
  while (n < 2000 && !link->loadShieldModelDVD()) {
    ++n;
    // (the archive loads on its own thread)
    const auto t0 = std::chrono::steady_clock::now();
    while (std::chrono::steady_clock::now() - t0 <
           std::chrono::milliseconds(1)) {
    }
  }
  ::zm::Dev("lab: TP Link's shield model reloaded ({} tries, timer {})", n,
            static_cast<int>(link->getShieldChangeWaitTimer()));
}

// Lab: ZM_DEV_SHIELDFIRE=secs[,dist] - one of TP's fire columns
// (Obj_FirePillar, Goron Mines' jets: fire material) dist (default 170) in
// front of Link that long after he starts, or (secs < 0) once L / R has been
// held -secs seconds; ZM_DEV_SHIELDSWAP=secs:shield[,secs:shield...] - the
// shield changed then as the Collection screen changes it
// (dMeter2Info_setShield + setShieldChange; shield = ordon|wooden|hylian|none)
void TpshieldLabTimed(::daAlink_c* link) {
  static const char* s_fire = std::getenv("ZM_DEV_SHIELDFIRE");
  static const char* s_swap = std::getenv("ZM_DEV_SHIELDSWAP");
  if ((s_fire == nullptr && s_swap == nullptr &&
       std::getenv("ZM_DEV_SHIELDARROW") == nullptr) ||
      link == nullptr) {
    return;
  }
  static fpc_ProcID s_owner = fpcM_ERROR_PROCESS_ID_e;
  static int s_frames = 0;
  if (s_owner != fopAcM_GetID(link)) {
    s_owner = fopAcM_GetID(link);
    s_frames = 0;
  }
  ++s_frames;
  if (s_fire != nullptr) {
    f32 secs = 0.0f, dist = 170.0f;
    std::sscanf(s_fire, "%f,%f", &secs, &dist);
    // (secs < 0: once L or R has been held for -secs seconds - a guard already
    // up when it comes)
    static int s_held = 0;
    static bool s_spawned = false;
    s_held = (::mDoCPd_c::getHoldL(PAD_1) || ::mDoCPd_c::getHoldR(PAD_1))
                 ? s_held + 1
                 : 0;
    const bool now = secs >= 0.0f ? s_frames == static_cast<int>(secs * 30.0f)
                                  : (!s_spawned &&
                                     s_held == static_cast<int>(-secs * 30.0f));
    if (now) {
      s_spawned = true;
      // (WW Link: his own facing and place)
      const bool ww = ::zm::g_body != nullptr && ::zm::WwLinkActive();
      const s16 yaw = ww ? ::zm::g_body->shape_angle.y : link->shape_angle.y;
      const cXyz at = ww ? ::zm::g_body->current.pos : link->current.pos;
      cXyz pos(at.x + dist * cM_ssin(yaw), at.y - 20.0f,
               at.z + dist * cM_scos(yaw));
      csXyz ang(0, 0, 0);
      cXyz scale(1.0f, 2.0f, 1.0f);
      const fpc_ProcID id =
          ::fopAcM_create(fpcNm_Obj_FirePillar_e, 0xFFFFFFFFu, &pos,
                          ::fopAcM_GetRoomNo(link), &ang, &scale, -1);
      ::zm::Dev(
          "lab: shield fire column (proc id {}) at ({:.0f}, {:.0f}, {:.0f}), {:.0f} in front",
          static_cast<int>(id), pos.x, pos.y, pos.z, dist);
    }
  }
  // ZM_DEV_SHIELDARROW=secs: once L / R has been held that long, one of TP's
  // enemy fire arrows (E_ARROW, param 1 = ARROW_TYPE_FIRE, as a Bulblin archer
  // shoots: d_a_e_rd.cpp) 450 in front of Link, at his chest, flying at him
  static const char* s_arrow = std::getenv("ZM_DEV_SHIELDARROW");
  if (s_arrow != nullptr) {
    static int s_held = 0;
    static bool s_done = false;
    s_held = (::mDoCPd_c::getHoldL(PAD_1) || ::mDoCPd_c::getHoldR(PAD_1))
                 ? s_held + 1
                 : 0;
    if (!s_done &&
        s_held ==
            static_cast<int>(static_cast<f32>(std::atof(s_arrow)) * 30.0f)) {
      s_done = true;
      const bool ww = ::zm::g_body != nullptr && ::zm::WwLinkActive();
      const s16 yaw = ww ? ::zm::g_body->shape_angle.y : link->shape_angle.y;
      const cXyz at = ww ? ::zm::g_body->current.pos : link->current.pos;
      cXyz pos(at.x + 450.0f * cM_ssin(yaw), at.y + 35.0f,
               at.z + 450.0f * cM_scos(yaw));
      csXyz ang(0, static_cast<s16>(yaw + 0x8000), 0);
      const fpc_ProcID id =
          ::fopAcM_create(fpcNm_E_ARROW_e, 1u, &pos, ::fopAcM_GetRoomNo(link),
                          &ang, nullptr, -1);
      ::zm::Dev(
          "lab: TP fire arrow (E_ARROW type fire, proc id {}) shot at Link from ({:.0f}, {:.0f}, {:.0f})",
          static_cast<int>(id), pos.x, pos.y, pos.z);
    }
  }
  if (s_swap != nullptr) {
    for (const char* p = s_swap; p != nullptr && *p;) {
      f32 secs = 0.0f;
      char name[16] = {};
      if (std::sscanf(p, "%f:%15[a-z]", &secs, name) == 2 &&
          s_frames == static_cast<int>(secs * 30.0f)) {
        TpshieldLabEquip(link, name);
      }
      p = std::strchr(p, ',');
      if (p != nullptr) {
        ++p;
      }
    }
  }
}
}  // namespace

bool ZmTpshieldWood() { return TpshieldKind() >= 0; }

// Before his execute (body.inc): last frame's blows (TP's collision runs
// after the actors). TP's damage check: a fire blow on his shield, in his hand,
// catches the wooden shield
void ZmTpshieldPre(daPy_lk_c* b) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr || b->mCurProc == daPy_lk_c::daPyProc_ZM_PUPPET_e) {
    return;
  }
  // TP: the guard is held only with a shield (setShieldGuard ->
  // checkGuardAccept -> checkShieldGet, every frame): when it burns up (or
  // goes) mid-guard TP Link drops the guard at once and blocks nothing. WW's
  // crouch guard would stay until R is let go, still blocking: it ends, into
  // what R does without a shield (WW's crouch; its recoil plays out)
  if (!b->checkShieldEquip() &&
      b->mCurProc == daPy_lk_c::daPyProc_CROUCH_DEFENSE_e) {
    b->procCrouch_init();
    ::zm::Dev(
        "shield: none in his crouch guard (burned up / taken off) - guard dropped as TP, R crouch (proc {})",
        static_cast<int>(b->mCurProc));
  }
  if (!b->mCyl.ChkTgHit() || !b->mCyl.ChkTgShieldHit() || b->checkGuardSlip()) {
    return;
  }
  ::dCcD_GObjInf* g = b->mCyl.GetTgHitGObj();
  const int mtrl = g != nullptr ? static_cast<int>(g->GetAtMtrl())
                                : static_cast<int>(::dCcD_MTRL_NONE);
  const fopAc_ac_c* at = b->mCyl.GetTgHitAc();
  ::zm::Dev(
      "shield: blow on his shield from profile {:#x} material {} (fire {}) | wood {} timer {} in hand {} magic armor {}",
      at ? static_cast<int>(fopAcM_GetName(const_cast<fopAc_ac_c*>(at))) : -1,
      mtrl, static_cast<int>(::dCcD_MTRL_FIRE),
      static_cast<int>(ZmTpshieldWood()), static_cast<int>(a->field_0x2fcb),
      static_cast<int>(s_shd.in_hand),
      static_cast<int>(a->checkMagicArmorNoDamage()));
  if (mtrl == ::dCcD_MTRL_FIRE && ZmTpshieldWood() && a->field_0x2fcb == 0 &&
      s_shd.in_hand && !a->checkMagicArmorNoDamage()) {
    a->field_0x2fcb = 120;
    s_shd.pre_fire = true;
    a->seStartOnlyReverb(::Z2SE_AL_BURN_START);
    ::zm::Dev(
        "shield: caught fire (TP) - timer 120, Z2SE_AL_BURN_START | proc {} at ({:.0f},{:.0f},{:.0f})",
        static_cast<int>(b->mCurProc), b->current.pos.x, b->current.pos.y,
        b->current.pos.z);
  }
}

// After his item models (port rule after ZmWoodFrame; the preview after its
// setItemModel): TP's shield where WW put his Hero's Shield; then TP's burn
// rule as TP's execute runs it (not for the preview, not on TP's event frames)
void ZmTpshieldFrame(daPy_lk_c* b, bool preview) {
  TpshieldTuneRead();
  const int k = TpshieldKind();
  s_shd.cur = -1;
  if (k >= 0 && b->checkShieldEquip() && b->mpEquippedShieldModel != nullptr &&
      b->mpCLModel != nullptr) {
    if (J3DModel* m = TpshieldModel(b, k)) {
      const MtxP base = b->mpEquippedShieldModel->getBaseTRMtx();
      const MtxP hand = b->mpCLModel->getAnmMtx(CL_JNT_CL_RHANDA_e);
      s_shd.in_hand = std::memcmp(base, hand, sizeof(Mtx)) == 0;
      const f32* t = s_shd.in_hand ? s_shd_tune.hand : s_shd_tune.back;
      ::mDoMtx_stack_c::copy(
          b->mpEquippedShieldModel->getAnmMtx(SHA_JNT_SHAROOT_JNT_e));
      ::mDoMtx_stack_c::transM(t[0], t[1], t[2]);
      ::mDoMtx_stack_c::XYZrotM(static_cast<s16>(cM_deg2s(t[3])),
                                static_cast<s16>(cM_deg2s(t[4])),
                                static_cast<s16>(cM_deg2s(t[5])));
      ::mDoMtx_stack_c::scaleM(s_shd_tune.scale, s_shd_tune.scale,
                               s_shd_tune.scale);
      MTXCopy(::mDoMtx_stack_c::get(), s_shd.mtx);
      m->setBaseTRMtx(s_shd.mtx);
      m->calc();
      s_shd.cur = k;
      static const bool kDevShieldTraceOn =
          std::getenv("ZM_DEV_SHIELDTRACE") != nullptr;
      static int s_n = 0;
      if (kDevShieldTraceOn && (s_n++ % 30) == 0) {
        ::zm::Dev("shield: {} {} proc {} at ({:.0f},{:.0f},{:.0f}){}",
                  kTpShields[k].name, s_shd.in_hand ? "in hand" : "on back",
                  static_cast<int>(b->mCurProc), s_shd.mtx[0][3],
                  s_shd.mtx[1][3], s_shd.mtx[2][3],
                  preview ? " (preview)" : "");
      }
    }
  }
  if (preview) {
    return;
  }
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  // TP's own execute runs his burn rule
  if (a == nullptr || b->mCurProc == daPy_lk_c::daPyProc_ZM_PUPPET_e) {
    return;
  }
  if (s_shd.arrow_reset) {
    a->offResetFlg0(::daPy_py_c::RFLG0_STICK_ARROW_RESET);
    s_shd.arrow_reset = false;
  }
  const bool wood = s_shd.cur >= 0;
  // TP Link's shield = his TP shield: TP's arrows stuck in it and its flames
  // follow it
  if (wood && a->mShieldModel != nullptr) {
    a->mShieldModel->setBaseTRMtx(s_shd.mtx);
  }
  // trace: arrows stuck in it (TP setArrowShieldActor) and a timer TP's own
  // code started (a fire arrow)
  {
    static u8 s_last_timer = 0;
    static int s_last_arrows = 0;
    int arrows = 0;
    for (int i = 0; i < 16; ++i) {
      arrows += a->mShieldArrowIDs[i] != fpcM_ERROR_PROCESS_ID_e ? 1 : 0;
    }
    if (arrows != s_last_arrows) {
      ::zm::Dev("shield: {} arrows stuck in it (TP's list)", arrows);
    }
    if (s_last_timer == 0 && a->field_0x2fcb != 0 && !s_shd.pre_fire) {
      ::zm::Dev(
          "shield: caught fire through TP's own code (timer {}, {} arrows stuck in it: setArrowShieldActor, a fire arrow)",
          static_cast<int>(a->field_0x2fcb), arrows);
    }
    s_last_arrows = arrows;
    s_last_timer = a->field_0x2fcb;
    s_shd.pre_fire = false;
  }
  // TP's execute: the burn countdown (wood, in his hand, above water)
  if (a->field_0x2fcb != 0) {
    if (wood && s_shd.in_hand && b->mWaterY < s_shd.mtx[1][3]) {
      --a->field_0x2fcb;
      if (a->field_0x2fcb == 0) {
        TpshieldBurnOut(a, b);
      }
    } else {
      TpshieldPutOut(a, !wood            ? "not a wooden shield"
                        : !s_shd.in_hand ? "on his back"
                                         : "in water");
    }
  }
  // TP: a shield that is not wood lets go of arrows stuck in it
  if (::daPy_py_c::checkShieldGet() && !::daPy_py_c::checkWoodShieldEquip()) {
    TpshieldStickArrows(a, 1);
  }
  // TP setItemMatrix: in his hand stuck arrows stay; on his back they fall
  // after 10 frames
  if (wood) {
    if (s_shd.in_hand) {
      std::memset(a->field_0x2f7c, 0, sizeof(a->field_0x2f7c));
    } else {
      TpshieldStickArrows(a, 0);
    }
  }
  // TP setEffect: the flames on it
  if (a->field_0x2fcb != 0 && wood) {
    TpshieldFlames(a);
  }
}

// His guard clang (port rule in tww's damage check): with a wooden shield TP's
// setGuardSe - the blow's hit sound against wood, no rebound (bombs: metal) -
// instead of WW's metal-shield clang
bool ZmTpshieldGuard(daPy_lk_c* b) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  // TP setGuardSe: wood (0x29, no rebound) only for
  // checkWoodShieldEquipNotIronBall and not while the Magic Armor takes the
  // blow; otherwise TP's metal guard (0x28, rebound) - WW's own metal clang
  // stays
  //
  // (his Skull Hammer blocks: WW's clang)
  if (a == nullptr || b->mEquipItem == dItemNo_SKULL_HAMMER_e) {
    return false;
  }
  if (!a->checkWoodShieldEquipNotIronBall() || a->checkMagicArmorNoDamage()) {
    if (ZmTpshieldWood()) {
      ::zm::Dev(
          "shield: guard sound metal (TP: ball and chain {}, magic armor {}), WW's clang",
          static_cast<int>(a->checkIronBallEquip()),
          static_cast<int>(a->checkMagicArmorNoDamage()));
    }
    return false;
  }
  ::dCcD_GObjInf* g = b->mCyl.GetTgHitGObj();
  const u32 se = (g != nullptr && g->GetAtType() == ::AT_TYPE_BOMB)
                     ? static_cast<u32>(::Z2SE_HIT_METAL_WEAPON)
                     : b->mCyl.GetTgHitObjHitSeID(FALSE);
  a->mZ2Link.startCollisionSE(se, 0x29);
  ::zm::Dev(
      "shield: guard sound TP wood (hit se {:#x}, TP hit type {}, material 0x29) instead of WW's clang",
      se, static_cast<int>(b->mCyl.GetTgHitObjSe()));
  return true;
}
}  // namespace ww

namespace zm {
// Lab: every frame of either Link, the shield lab tools above (ZM_DEV_SHIELD,
// the timed ZM_DEV_SHIELDFIRE / SHIELDARROW / SHIELDSWAP, the SWAP tune line,
// TP Link's shield model reload).
void WwTpshieldLab(daAlink_c* link) {
  ww::TpshieldLab(link);
  ww::TpshieldLabTimed(link);
  ww::TpshieldLabSwap(link);
  ww::TpshieldLabLoad(link);
}  // tp_player_hooks.cc, beside WwWoodLab (WW and TP Link labs)

// His draw list (tp_player_hooks.cc after WwWoodDrawList; the Collection
// screen's preview): TP's shield instead of the Hero's. Without TP's model (not
// read) the Hero's Shield stays.
void WwTpshieldDrawList(J3DModel** list, bool* update, bool* effect, int* n) {
  ww::daPy_lk_c* b = g_body;
  if (b == nullptr || ww::s_shd.cur < 0 ||
      ww::s_shd.cur != ww::TpshieldKind()) {
    return;
  }
  J3DModel* tp = ww::s_shd.model[ww::s_shd.cur];
  if (tp == nullptr) {
    return;
  }
  for (int i = 0; i < *n; ++i) {
    if (list[i] != b->mpEquippedShieldModel) {
      continue;
    }
    // dev: the Hero's Shield too (placement checks)
    if (ww::s_shd_tune.both && *n < 24) {
      list[*n] = list[i];
      update[*n] = update[i];
      effect[*n] = effect[i];
      ++(*n);
    }
    list[i] = tp;
    // placed and calculated in his frame (ZmTpshieldFrame)
    update[i] = false;
    effect[i] = false;
    break;
  }
}

// Around each of his models' draw (tp_player_hooks.cc): TP darkens a burning
// wooden shield (its draw: TevColor down to -32 over the 120 frames, x4 in TP's
// material: -128 / 255) and every other TevColor scaled to the same x4. true =
// changed (call again with on = false after its draw)
bool WwTpshieldTint(daAlink_c* link, J3DModel* m, bool on) {
  static GXColorS10 s_keep;
  if (!on) {
    link->tevStr.TevColor = s_keep;
    return false;
  }
  if (ww::s_shd.cur < 0 || m != ww::s_shd.model[ww::s_shd.cur]) {
    return false;
  }
  s_keep = link->tevStr.TevColor;
  // The shield ends in TP's own lit stage, (texture x lit + TevColor) x4. The
  // burn's value is TP's (d_a_alink.cpp:19749, which replaces TevColor). Any
  // other TevColor on Link (ice, the transformation's colour) is set for his HD
  // materials, which add it x1, already scaled to TP's x4 look: a quarter of it
  // shows on the shield as on his body
  s16 r = static_cast<s16>(s_keep.r / 4), g = static_cast<s16>(s_keep.g / 4),
      b = static_cast<s16>(s_keep.b / 4);
  if (link->field_0x2fcb != 0 &&
      link->mProcID != daAlink_c::PROC_METAMORPHOSE) {
    r = g = b = static_cast<s16>(
        -((120 - static_cast<int>(link->field_0x2fcb)) * 32) / 120);
  }
  link->tevStr.TevColor.r = r;
  link->tevStr.TevColor.g = g;
  link->tevStr.TevColor.b = b;
  return true;
}
}  // namespace zm
