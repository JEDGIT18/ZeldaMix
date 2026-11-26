// TP's bottles for WW Link (user, 2026-10-15): TP's bottle contents and rules
// (what each does, what is left after), WW's bottle animations (drink, open,
// swing, get) and WW HD's bottle look - every TP liquid in WW's liquid model
// with its own colour, TP's fairy as WW's, TP's bee larva / worm models in WW's
// bottle. Lantern oil (and Yellow Chu Jelly) refills the lantern at once (user:
// no animation). Included in player_tu.cpp after the player code, inside
// namespace ww.
//
// WW's own bottle code (d_a_player_bottle.inc) stays excluded: it is WW's items
// and rules. These procs follow it for the animation and the bottle's handling,
// with TP's item numbers: the TP content is kept here (s_zm_bottle_tp); he
// holds the WW bottle item that looks like it (mEquipItem, which WW's item
// matrix and draw go by: setItemMatrix checkBottleItem).

namespace {
u16 s_zm_bottle_tp = 0;   // the TP content in his hand (TP item number)
int s_zm_bottle_btn = 0;  // its button (TP: mSelectItemId)
// TP's after-drink amount (soups, purple / black chu: may hurt)
int s_zm_bottle_heal = 0;
// The opened bottle's content is out (procZmBottleOpen).
bool s_zm_bottle_done = false;
// TP's event camera "Type" (1 drink, 2 open, 3 fairy, 0 get)
int s_zm_bottle_cam = 0;
GXColor s_zm_bottle_tint = {0, 0, 0, 0};  // a = 0: WW's own liquid colour
// the liquid colour animation last entered on WW's liquid model data (shared by
// every bottle): it stays attached after its bottle and its memory goes with
// the item heap, so a tinted liquid after a potion read freed keys and drew
// black (user) - taken off before tinting
J3DAnmTevRegKey* s_zm_liquid_brk = nullptr;
J3DModelData* s_zm_liquid_data = nullptr;  // (the model data it is entered on)
// TP's bee larva / worm in the bottle (user): TP Link's own models
// (d_a_alink_bottle.inc setBottleModel: O_GD_HK, O_GD_WORM + its wriggle), made
// in TP Link's item heap, drawn by TP's draw (ww_bottle_draw)
J3DModel* s_zm_insect = nullptr;
// The worm's wriggle is set up on TP Link's mHookTipBck.
bool s_zm_insect_anim = false;
// TP's worm let out (made as the bottle opens)
fpc_ProcID s_zm_worm_id = fpcM_ERROR_PROCESS_ID_e;

// One TP bottle content and how WW's bottle shows it.
struct ZmBottleLook {
  u16 tp;
  u16 ww;        // WW bottle item that looks like it
  GXColor tint;  // a != 0: WW's liquid in this colour (TP-only liquids)
};
// TP's contents (d_a_alink_bottle.inc setBottleModel's colour frames) as WW's
// bottle items
constexpr ZmBottleLook kZmBottleLooks[] = {
    {::dItemNo_EMPTY_BOTTLE_e, dItemNo_EMPTY_BOTTLE_e, {0, 0, 0, 0}},
    {::dItemNo_RED_BOTTLE_e, dItemNo_RED_POTION_e, {0, 0, 0, 0}},
    {::dItemNo_RED_BOTTLE_2_e, dItemNo_RED_POTION_e, {0, 0, 0, 0}},
    {::dItemNo_CHUCHU_RED_e, dItemNo_RED_POTION_e, {0, 0, 0, 0}},
    {::dItemNo_GREEN_BOTTLE_e, dItemNo_GREEN_POTION_e, {0, 0, 0, 0}},
    {::dItemNo_CHUCHU_GREEN_e, dItemNo_GREEN_POTION_e, {0, 0, 0, 0}},
    {::dItemNo_BLUE_BOTTLE_e, dItemNo_BLUE_POTION_e, {0, 0, 0, 0}},
    {::dItemNo_CHUCHU_BLUE_e, dItemNo_BLUE_POTION_e, {0, 0, 0, 0}},
    {::dItemNo_WATER_BOTTLE_e, dItemNo_WATER_BOTTLE_e, {0, 0, 0, 0}},
    {::dItemNo_FAIRY_e, dItemNo_FAIRY_BOTTLE_e, {0, 0, 0, 0}},
    {::dItemNo_LV1_SOUP_e, dItemNo_SOUP_BOTTLE_e, {0, 0, 0, 0}},
    {::dItemNo_LV2_SOUP_e, dItemNo_SOUP_BOTTLE_e, {0, 0, 0, 0}},
    {::dItemNo_LV3_SOUP_e, dItemNo_SOUP_BOTTLE_e, {0, 0, 0, 0}},
    {::dItemNo_MILK_BOTTLE_e, dItemNo_WATER_BOTTLE_e, {235, 235, 225, 255}},
    {::dItemNo_HALF_MILK_BOTTLE_e,
     dItemNo_HALF_SOUP_BOTTLE_e,
     {235, 235, 225, 255}},
    {::dItemNo_OIL_BOTTLE_e, dItemNo_WATER_BOTTLE_e, {230, 160, 20, 255}},
    {::dItemNo_OIL_BOTTLE_2_e, dItemNo_WATER_BOTTLE_e, {230, 160, 20, 255}},
    {::dItemNo_CHUCHU_YELLOW_e, dItemNo_WATER_BOTTLE_e, {240, 210, 30, 255}},
    {::dItemNo_HOT_SPRING_e, dItemNo_WATER_BOTTLE_e, {150, 210, 230, 255}},
    {::dItemNo_CHUCHU_PURPLE_e, dItemNo_WATER_BOTTLE_e, {140, 40, 170, 255}},
    {::dItemNo_CHUCHU_RARE_e, dItemNo_WATER_BOTTLE_e, {250, 230, 120, 255}},
    {::dItemNo_CHUCHU_BLACK_e, dItemNo_WATER_BOTTLE_e, {30, 25, 35, 255}},
    {::dItemNo_UGLY_SOUP_e, dItemNo_WATER_BOTTLE_e, {90, 80, 50, 255}},
    {::dItemNo_FAIRY_DROP_e, dItemNo_WATER_BOTTLE_e, {200, 230, 255, 255}},
    {::dItemNo_BEE_CHILD_e, dItemNo_EMPTY_BOTTLE_e, {0, 0, 0, 0}},
    {::dItemNo_WORM_e, dItemNo_EMPTY_BOTTLE_e, {0, 0, 0, 0}},
};

// Returns the look of TP content `tp`; one not in the table looks like the
// empty bottle.
const ZmBottleLook* ZmBottleLookFor(u16 tp) {
  for (const ZmBottleLook& l : kZmBottleLooks) {
    if (l.tp == tp) {
      return &l;
    }
  }
  return &kZmBottleLooks[0];
}
}  // namespace

// Returns whether TP item `tp` is a bottle: empty, or a content TP drinks,
// pours as oil or opens.
bool ZmBottleTpItem(u16 tp) {
  return tp == ::dItemNo_EMPTY_BOTTLE_e ||
         ::daPy_py_c::checkDrinkBottleItem(tp) ||
         ::daPy_py_c::checkOilBottleItem(tp) ||
         ::daPy_py_c::checkOpenBottleItem(tp);
}

// WW's setBottleModel (d_a_player_bottle.inc) for a TP content: WW's bottle,
// its liquid / fairy, its cap while full; a TP-only liquid is WW's liquid in
// its own colour (WW's colour animation off)
void ZmBottleSet(daPy_lk_c* b, u16 tp) {
  const ZmBottleLook* look = ZmBottleLookFor(tp);
  s_zm_bottle_tp = tp;
  s_zm_bottle_tint = look->tint;
  const u16 ww = look->ww;
  b->mEquipItem = ww;
  b->mpBottleContentsModel = nullptr;
  b->mpBottleCapModel = nullptr;
  JKRHeap* old_heap = b->setItemHeap();
  J3DModelData* data = b->initModel(
      &b->mpEquipItemModel, dRes_INDEX_LINK_BDL_BOTTLEEMP_e, 0x37221222);
  u8* buffer = new u8[0x400];
  JKRReadIdxResource(buffer, 0x400, dRes_INDEX_LKANM_BTK_TBOTTLE_e,
                     dComIfGp_getAnmArchive());
  b->mpEquipItemBtk = ::ww::ww_anm_load_or_empty<J3DAnmTextureSRTKey>(buffer);
  b->mpEquipItemBtk->setFrame(0.0f);
  b->mpEquipItemBtk->searchUpdateMaterialID(data);
  data->entryTexMtxAnimator(b->mpEquipItemBtk);
  if (ww == dItemNo_RED_POTION_e || ww == dItemNo_GREEN_POTION_e ||
      ww == dItemNo_BLUE_POTION_e || ww == dItemNo_HALF_SOUP_BOTTLE_e ||
      ww == dItemNo_SOUP_BOTTLE_e || ww == dItemNo_WATER_BOTTLE_e) {
    const u16 bdl = ww == dItemNo_HALF_SOUP_BOTTLE_e
                        ? dRes_INDEX_LINK_BDL_BINLIQUIDH_e
                        : dRes_INDEX_LINK_BDL_BINLIQUID_e;
    data = b->initModel(&b->mpBottleContentsModel, bdl, 0x13000022);
    buffer = new u8[0x400];
    JKRReadIdxResource(buffer, 0x400, dRes_INDEX_LKANM_BRK_TBINLIQUID_e,
                       dComIfGp_getAnmArchive());
    b->mpEquipItemBrk = ::ww::ww_anm_load_or_empty<J3DAnmTevRegKey>(buffer);
    f32 frame = 3.0f;
    if (ww == dItemNo_RED_POTION_e) {
      frame = 0.0f;
    } else if (ww == dItemNo_GREEN_POTION_e) {
      frame = 1.0f;
    } else if (ww == dItemNo_BLUE_POTION_e) {
      frame = 2.0f;
    } else if (ww == dItemNo_SOUP_BOTTLE_e ||
               ww == dItemNo_HALF_SOUP_BOTTLE_e) {
      frame = 4.0f;
    }
    b->mpEquipItemBrk->setFrame(frame);
    b->mpEquipItemBrk->searchUpdateMaterialID(data);
    if (s_zm_liquid_brk != nullptr && s_zm_liquid_data != nullptr) {
      s_zm_liquid_data->removeTevRegAnimator(s_zm_liquid_brk);
    }
    s_zm_liquid_brk = nullptr;
    if (look->tint.a == 0) {
      data->entryTevRegAnimator(b->mpEquipItemBrk);
      s_zm_liquid_brk = b->mpEquipItemBrk;
      s_zm_liquid_data = data;
    } else {
      // its own colour: the liquid's colour register C2 (converter:
      // MatKind::kLiquid), no add
      for (u16 i = 0; i < data->getMaterialNum(); ++i) {
        J3DTevBlock* tev = data->getMaterialNodePointer(i)->getTevBlock();
        if (tev == nullptr) {
          continue;
        }
        J3DGXColorS10 c, none;
        c.r = look->tint.r, c.g = look->tint.g, c.b = look->tint.b, c.a = 255;
        none.r = none.g = none.b = 0, none.a = 255;
        tev->setTevColor(2, &c);
        tev->setTevColor(1, &none);
      }
    }
  } else if (ww == dItemNo_FAIRY_BOTTLE_e) {
    b->initModel(&b->mpBottleContentsModel, dRes_INDEX_LINK_BDL_BINFAIRY_e,
                 0x13000022);
  }
  s_zm_insect = nullptr;
  s_zm_insect_anim = false;
  if (tp == ::dItemNo_BEE_CHILD_e || tp == ::dItemNo_WORM_e) {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    JKRHeap* prev = a->setItemHeap();
    if (tp == ::dItemNo_WORM_e) {
      J3DAnmTransform* bck = reinterpret_cast<J3DAnmTransform*>(
          a->loadAram(::dRes_ID_ALANM_BCK_O_GD_WORM_e, 0xC00));
      s_zm_insect = a->initModel(
          a->loadAramBmd(::dRes_ID_ALANM_BMD_O_GD_WORM_e, 0x2400), 0);
      if (s_zm_insect != nullptr &&
          a->mHookTipBck.init(bck, FALSE, J3DFrameCtrl::EMode_LOOP, 1.0f, 0, -1,
                              false)) {
        a->mHookTipBck.entry(s_zm_insect->getModelData(), 0.0f);
        s_zm_insect_anim = true;
      }
    } else {
      s_zm_insect = a->initModel(
          a->loadAramBmd(::dRes_ID_ALANM_BMD_O_GD_HK_e, 0x1000), 0);
    }
    mDoExt_setCurrentHeap(prev);
    ::zm::Dev("bottle: TP {} model {}",
              tp == ::dItemNo_WORM_e ? "worm" : "bee larva",
              s_zm_insect != nullptr ? "made" : "MISSING");
  }
  if (ww != dItemNo_EMPTY_BOTTLE_e || tp == ::dItemNo_BEE_CHILD_e ||
      tp == ::dItemNo_WORM_e) {
    if (b->mCurProc != daPy_lk_c::daPyProc_ZM_BOTTLE_DRINK_e) {
      b->initModel(&b->mpBottleCapModel, dRes_INDEX_LINK_BDL_BOTTLECAP_e,
                   0x13000022);
      b->m355E = 1;
    }
  }
  mDoExt_setCurrentHeap(old_heap);
}

// TP's larva / worm drawn in his bottle (from TP Link's draw hook, as TP:
// modelDraw): at the bottle's origin (his hand: WW places the bottle's contents
// there), its size for WW's smaller bottle turned to hang down into it (tuning
// file INSECT=x,y,z,scale,rotZ to place by eye)
void ZmBottleInsectDraw(daPy_lk_c* b) {
  if (s_zm_insect == nullptr || b->mpEquipItemModel == nullptr ||
      !b->checkBottleItem(b->mEquipItem)) {
    return;
  }
  if (s_zm_bottle_tp != ::dItemNo_BEE_CHILD_e &&
      s_zm_bottle_tp != ::dItemNo_WORM_e) {
    return;
  }
  ZmLanternDevRead();  // the live tuning file (INSECT)
  const f32* s_off =
      s_zm_bottle_tp == ::dItemNo_WORM_e ? g_zm_insect_off : kZmLarvaOff;
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (s_zm_insect_anim) {
    a->simpleAnmPlay(a->mHookTipBck.getBckAnm());
  }
  mDoMtx_stack_c::copy(b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e));
  mDoMtx_stack_c::transM(s_off[0], s_off[1], s_off[2]);
  mDoMtx_stack_c::ZrotM(static_cast<s16>(static_cast<s32>(s_off[4])));
  mDoMtx_stack_c::XrotM(static_cast<s16>(static_cast<s32>(s_off[5])));
  mDoMtx_stack_c::YrotM(static_cast<s16>(static_cast<s32>(s_off[6])));
  mDoMtx_stack_c::scaleM(s_off[3], s_off[3], s_off[3]);
  s_zm_insect->setBaseTRMtx(mDoMtx_stack_c::get());
  s_zm_insect->calc();
  a->modelDraw(s_zm_insect, b->checkPlayerNoDraw() ? 1 : 0);
}

// The bottle after use: TP's rules (milk leaves half; the rest empties)
void ZmBottleUsed(daPy_lk_c* b) {
  if (s_zm_bottle_tp == ::dItemNo_MILK_BOTTLE_e) {
    ::dComIfGs_setEquipBottleItemIn(s_zm_bottle_btn,
                                    ::dItemNo_HALF_MILK_BOTTLE_e);
    ZmBottleSet(b, ::dItemNo_HALF_MILK_BOTTLE_e);
  } else {
    ::dComIfGs_setEquipBottleItemEmpty(s_zm_bottle_btn);
    b->mpBottleContentsModel = nullptr;
    s_zm_insect = nullptr;  // the larva drunk (user: it stayed in the bottle)
  }
}

// checkNewItemChange (port rule): a TP bottle on the pressed button. -1 = not a
// bottle. TP (d_a_alink.cpp checkNewItemChange): on the ground; drink / open /
// lantern oil (with the lantern on a button) / empty bottle swing.
int zm_bottle_button(daPy_lk_c* b, u8 btn) {
  const u16 tp = ::dComIfGp_getSelectItem(btn);
  if (!ZmBottleTpItem(tp)) {
    return -1;
  }
  if (!b->mAcch.ChkGroundHit() || b->checkPlayerFly()) {
    return FALSE;
  }
  s_zm_bottle_btn = btn;
  if (::daPy_py_c::checkOilBottleItem(tp)) {
    // TP: poured into the lantern (only with the lantern on X or Y); user: at
    // once, TP's sound
    if (::dComIfGp_getSelectItem(btn ^ 1) != ::dItemNo_KANTERA_e) {
      return FALSE;
    }
    ::dComIfGp_setItemOilCount(::dComIfGs_getMaxOil());
    ::dComIfGs_setEquipBottleItemEmpty(btn);
    ::mDoAud_seStart(::Z2SE_AL_SCOOP_OIL, nullptr, 0, 0);
    ::zm::Dev("bottle: oil poured into the lantern (oil {} of {})",
              static_cast<int>(::dComIfGs_getOil()),
              static_cast<int>(::dComIfGs_getMaxOil()));
    return FALSE;
  }
  if (::daPy_py_c::checkDrinkBottleItem(tp)) {
    return b->procZmBottleDrink_init(btn);
  }
  if (::daPy_py_c::checkOpenBottleItem(tp)) {
    return b->procZmBottleOpen_init(btn);
  }
  return b->procZmBottleSwing_init(btn);  // the empty bottle
}

namespace {
// Starts TP's bottle event camera (0x12) with its "Type" (s_zm_bottle_cam).
void ZmBottleEventCamera(int type) {
  s_zm_bottle_cam = type;
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  // TP's form
  ::dCam_getBody()->StartEventCamera(0x12, fopAcM_GetID(a), "Type", 1,
                                     &s_zm_bottle_cam, nullptr);
}

// Ends his bottle event: TP's event camera, the event and his demo mode.
void ZmBottleEventEnd(daPy_lk_c* b) {
  ::dCam_getBody()->EndEventCamera(
      fopAcM_GetID(::daAlink_getAlinkActorClass()));
  dComIfGp_event_reset();
  b->endDemoMode();
}

// TP's drink (commonBottleDrink): what it heals as the bottle tips, and after
// it (the soups and purple / black chu: random, may hurt)
void ZmBottleDrinkEffect(u16 tp, int btn) {
  s_zm_bottle_heal = 0;
  if (tp == ::dItemNo_UGLY_SOUP_e || tp == ::dItemNo_CHUCHU_BLACK_e ||
      tp == ::dItemNo_CHUCHU_PURPLE_e) {
    const int life = ::dComIfGs_getLife(), max = ::dComIfGs_getMaxLifeGauge();
    if (tp == ::dItemNo_UGLY_SOUP_e) {
      if (life <= 2) {
        s_zm_bottle_heal = max;
      } else if (life <= 4) {
        s_zm_bottle_heal = max / 2 - life;
      } else if (life == max || cM_rnd() < 0.5f) {
        s_zm_bottle_heal = -4;
      } else {
        s_zm_bottle_heal = 4;
      }
    } else if (tp == ::dItemNo_CHUCHU_PURPLE_e) {
      const f32 r = cM_rndF(6.0f);
      if (r < 1.0f) {
        s_zm_bottle_heal = max;
      } else if (r < 2.0f) {
        s_zm_bottle_heal = -(life - 1) == 0 ? -1 : -(life - 1);
      } else if (r < 4.0f) {
        s_zm_bottle_heal = -4;
      } else {
        s_zm_bottle_heal = 4;
      }
    } else {
      s_zm_bottle_heal = -4;
    }
    return;
  }
  int heal = 0;
  if (tp == ::dItemNo_LV1_SOUP_e) {
    heal = 8;
  } else if (tp == ::dItemNo_LV2_SOUP_e) {
    heal = 16;
  } else if (tp == ::dItemNo_LV3_SOUP_e) {
    heal = 32;
  } else if (tp == ::dItemNo_BEE_CHILD_e) {
    heal = ::dComIfGp_getSelectItemNum(btn);
  } else if (tp == ::dItemNo_RED_BOTTLE_e || tp == ::dItemNo_CHUCHU_RED_e ||
             tp == ::dItemNo_RED_BOTTLE_2_e) {
    heal = 32;
  } else if (tp == ::dItemNo_MILK_BOTTLE_e ||
             tp == ::dItemNo_HALF_MILK_BOTTLE_e) {
    heal = 12;
  } else {
    // blue / green / hot spring / rare chu / Great Fairy's Tears
    heal = ::dComIfGs_getMaxLifeGauge();
  }
  ::dComIfGp_setItemLifeCount(static_cast<f32>(heal), 0);
}
}  // namespace

// Starts his drink of the TP content on button `btn` in his own event: WW's
// drink pose, the content in WW's bottle, TP's event camera. FALSE: the event
// could not start.
BOOL daPy_lk_c::procZmBottleDrink_init(int btn) {
  if (!dComIfGp_event_compulsory(this)) {
    return FALSE;
  }
  mDemo.setSpecialDemoType();
  commonProcInit(daPyProc_ZM_BOTTLE_DRINK_e);
  current.angle.y = shape_angle.y;
  mNormalSpeed = 0.0f;
  setSingleMoveAnime(ANM_BINDRINKPRE, 1.0f, m_HIO->mItem.mBottle.m.field_0x5C,
                     m_HIO->mItem.mBottle.m.field_0xC,
                     m_HIO->mItem.mBottle.m.field_0x60);
  keepItemData();
  ZmBottleSet(this, ::dComIfGp_getSelectItem(btn));
  dComIfGp_setPlayerStatus1(0, daPyStts1_UNK2000_e);
  ZmBottleEventCamera(1);
  s_zm_bottle_done = false;
  ::zm::Dev("bottle: drink TP item {:#x} (button {})",
            static_cast<int>(s_zm_bottle_tp), btn);
  return TRUE;
}

// His drink, each frame: WW's drink poses, TP's healing as the bottle tips and
// TP's after-drink amount, then the event's end.
BOOL daPy_lk_c::procZmBottleDrink() {
  static const GXColor kRed = {0xC8, 0x00, 0x00, 0xFF};
  static const GXColor kGreen = {0x00, 0xFA, 0x00, 0xFF};
  static const GXColor kBlue = {0x00, 0x32, 0x96, 0xFF};
  J3DFrameCtrl& frame_ctrl = mFrameCtrlUnder[UNDER_MOVE0_e];
  const u16 anm = m_anm_heap_under[UNDER_MOVE0_e].mIdx;
  if (anm == dRes_INDEX_LKANM_BCK_BINDRINKPRE_e) {
    if (frame_ctrl.getRate() < 0.01f) {
      setSingleMoveAnime(ANM_BINDRINKING, m_HIO->mItem.mBottle.m.field_0x64,
                         0.0f, -1, 0.0f);
      ZmBottleDrinkEffect(s_zm_bottle_tp, s_zm_bottle_btn);
    } else if (frame_ctrl.checkPass(65.0f)) {
      voiceStart(39);
    }
  } else if (anm == dRes_INDEX_LKANM_BCK_BINDRINKING_e) {
    if (::dComIfGp_getItemNowLife() == ::dComIfGs_getLife()) {
      setSingleMoveAnime(
          ANM_BINDRINKAFTER, 1.0f, m_HIO->mItem.mBottle.m.field_0x68,
          m_HIO->mItem.mBottle.m.field_0xE, m_HIO->mItem.mBottle.m.field_0x6C);
      // WW's burp in the liquid's colour (not after milk or soup)
      const GXColor* col = s_zm_bottle_tint.a != 0 ? &s_zm_bottle_tint
                           : mEquipItem == dItemNo_RED_POTION_e   ? &kRed
                           : mEquipItem == dItemNo_GREEN_POTION_e ? &kGreen
                                                                  : &kBlue;
      if (mEquipItem != dItemNo_SOUP_BOTTLE_e &&
          mEquipItem != dItemNo_HALF_SOUP_BOTTLE_e &&
          s_zm_bottle_tp != ::dItemNo_MILK_BOTTLE_e &&
          s_zm_bottle_tp != ::dItemNo_HALF_MILK_BOTTLE_e &&
          s_zm_bottle_tp != ::dItemNo_BEE_CHILD_e) {
        m33A8.makeEmitterColor(dPa_name::ID_IT_JN_LK_GEPPU00,
                               mpCLModel->getAnmMtx(CL_JNT_CHIN_JNT_e),
                               &current.pos, &shape_angle, col, nullptr);
      }
      if (s_zm_bottle_tp == ::dItemNo_CHUCHU_RARE_e ||
          s_zm_bottle_tp == ::dItemNo_FAIRY_DROP_e) {
        // TP: their sword power
        ::daAlink_getAlinkActorClass()->mSwordUpTimer = 510;
      }
      ZmBottleUsed(this);
    } else if (frame_ctrl.checkPass(10.0f)) {
      voiceStart(39);
    }
  } else if (frame_ctrl.getRate() < 0.01f) {
    ZmBottleEventEnd(this);
  } else {
    if (frame_ctrl.checkPass(8.0f)) {
      voiceStart(40);
    }
    // TP's after-drink amount (frame 21 heals; 17 hurts, never below one
    // heart's quarter)
    if (s_zm_bottle_heal > 0 && frame_ctrl.checkPass(12.0f)) {
      ::dComIfGp_setItemLifeCount(static_cast<f32>(s_zm_bottle_heal), 0);
      s_zm_bottle_heal = 0;
    } else if (s_zm_bottle_heal < 0 && frame_ctrl.checkPass(12.0f)) {
      ::mDoAud_seStart(::Z2SE_AL_DAMAGE_SMALL, nullptr, 0, 0);
      const int life = ::dComIfGs_getLife();
      ::dComIfGp_setItemLifeCount(life <= -s_zm_bottle_heal
                                      ? static_cast<f32>(-(life - 1))
                                      : static_cast<f32>(s_zm_bottle_heal),
                                  0);
      s_zm_bottle_heal = 0;
    }
  }
  return TRUE;
}

// TP's open (procBottleOpen): the fairy flies out (TP's fairy: it heals him),
// the worm crawls out, water is poured out; the bottle empties
BOOL daPy_lk_c::procZmBottleOpen_init(int btn) {
  if (!dComIfGp_event_compulsory(this)) {
    return FALSE;
  }
  mDemo.setSpecialDemoType();
  commonProcInit(daPyProc_ZM_BOTTLE_OPEN_e);
  current.angle.y = shape_angle.y;
  mNormalSpeed = 0.0f;
  setSingleMoveAnime(ANM_BINOPENPRE, 1.0f, m_HIO->mItem.mBottle.m.field_0x3C,
                     m_HIO->mItem.mBottle.m.field_0x6,
                     m_HIO->mItem.mBottle.m.field_0x40);
  keepItemData();
  ZmBottleSet(this, ::dComIfGp_getSelectItem(btn));
  dComIfGp_setPlayerStatus1(0, daPyStts1_UNK4000_e);
  ZmBottleEventCamera(s_zm_bottle_tp == ::dItemNo_FAIRY_e ? 3 : 2);
  s_zm_bottle_done = false;
  // TP (procBottleOpenInit): the worm is made as the bottle opens (NPC_WORM
  // type 2, kept until let go), moved to the bottle's mouth and released as it
  // is tipped out (procBottleOpen frame 25)
  s_zm_worm_id = fpcM_ERROR_PROCESS_ID_e;
  if (s_zm_bottle_tp == ::dItemNo_WORM_e) {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    s_zm_worm_id = ::fopAcM_create(::fpcNm_NPC_WORM_e, 2, &current.pos,
                                   fopAcM_GetRoomNo(a), nullptr, nullptr, -1);
  }
  ::zm::Dev("bottle: open TP item {:#x} (button {})",
            static_cast<int>(s_zm_bottle_tp), btn);
  return TRUE;
}

// The open, each frame: the cap off, then the content out (TP's rules above),
// then the event's end.
BOOL daPy_lk_c::procZmBottleOpen() {
  J3DFrameCtrl& frame_ctrl = mFrameCtrlUnder[UNDER_MOVE0_e];
  const bool fairy = s_zm_bottle_tp == ::dItemNo_FAIRY_e;
  if (m_anm_heap_under[UNDER_MOVE0_e].mIdx ==
      dRes_INDEX_LKANM_BCK_BINOPENPRE_e) {
    if (frame_ctrl.getRate() < 0.01f) {
      if (fairy) {
        setSingleMoveAnime(ANM_BINOPENB, 1.0f,
                           m_HIO->mItem.mBottle.m.field_0x50,
                           m_HIO->mItem.mBottle.m.field_0xA,
                           m_HIO->mItem.mBottle.m.field_0x54);
      } else {
        setSingleMoveAnime(ANM_BINOPENA, 1.0f,
                           m_HIO->mItem.mBottle.m.field_0x44,
                           m_HIO->mItem.mBottle.m.field_0x8,
                           m_HIO->mItem.mBottle.m.field_0x48);
      }
    } else if (frame_ctrl.checkPass(32.0f)) {
      m355E = 0;  // the cap off
      mRightHandIdx = HANDS_JNT_CL_RHANDC_e;
    }
    return TRUE;
  }
  if (frame_ctrl.getRate() < 0.01f) {
    m32E4.end();
    ZmBottleEventEnd(this);
    return TRUE;
  }
  if (!s_zm_bottle_done) {
    // TP's poured water hits what is under it (procBottleOpen + setCollision:
    // mAtCyl from the bottle's mouth down to the ground, water material; TP: in
    // its pour's frames 16-31)
    if (s_zm_bottle_tp == ::dItemNo_WATER_BOTTLE_e &&
        frame_ctrl.getFrame() >= 9.0f && frame_ctrl.getFrame() <= 30.0f) {
      ::daAlink_c* a = ::daAlink_getAlinkActorClass();
      static const Vec kMouth = {14.0f, 0.0f, 0.0f};
      cXyz top;
      cMtx_multVec(mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e), &kMouth, &top);
      ::dBgS_ObjGndChk gc;
      cXyz at(top.x, top.y + 10.0f, top.z);
      gc.SetPos(&at);
      const f32 gy = ::dComIfG_Bgsp().GroundCross(&gc);
      const f32 bottom = gy > -1.0e9f ? gy : current.pos.y;
      if (top.y > bottom) {
        a->mAtCyl.SetAtType(::AT_TYPE_LANTERN_SWING);
        a->mAtCyl.SetAtSpl(::dCcG_At_Spl_UNK_0);
        a->mAtCyl.SetAtHitMark(0);
        a->mAtCyl.SetAtSe(::dCcD_SE_NONE);
        a->mAtCyl.SetAtAtp(0);
        a->mAtCyl.SetAtMtrl(::dCcD_MTRL_UNK_6);
        a->mAtCyl.OffAtNoHitMark();
        a->mAtCyl.SetR(30.0f);
        a->mAtCyl.SetH(top.y - bottom);
        cXyz c(top.x, bottom, top.z);
        a->mAtCyl.SetC(c);
        a->mAtCyl.OnAtSetBit();
        ::dComIfG_Ccsp()->Set(&a->mAtCyl);
      }
    }
    if (s_zm_bottle_tp == ::dItemNo_WATER_BOTTLE_e &&
        frame_ctrl.checkPass(9.0f)) {
      seStartOnlyReverb(JA_SE_LK_SPRINKLE_WATER);
      m32E4.makeEmitterColor(dPa_name::ID_AK_JN_SPILLWATER00,
                             mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e),
                             &current.pos, &zm_actor_k0(), &zm_actor_k0());
    }
    const f32 at = fairy ? m_HIO->mItem.mBottle.m.field_0x58
                         : m_HIO->mItem.mBottle.m.field_0x4C;
    if (frame_ctrl.getFrame() >= at) {
      s_zm_bottle_done = true;
      mpBottleContentsModel = nullptr;
      s_zm_insect = nullptr;  // the worm out (TP: mpHookTipModel = NULL)
      ::dComIfGs_setEquipBottleItemEmpty(s_zm_bottle_btn);
      ::daAlink_c* a = ::daAlink_getAlinkActorClass();
      cXyz pos = mLeftHandPos;
      if (fairy) {
        a->makeFairy(&pos, 0);  // TP's fairy (Obj_Yousei): it heals him
        onModeFlg(ModeFlg_08000000);
      } else if (s_zm_bottle_tp == ::dItemNo_WORM_e) {
        // out of the bottle's mouth and let go (TP: OnStatus 0x800,
        // Insect_Release)
        if (::dInsect_c* worm =
                static_cast<::dInsect_c*>(::fopAcM_SearchByID(s_zm_worm_id))) {
          static const Vec kMouth = {14.0f, 0.0f, 0.0f};
          cMtx_multVec(mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e), &kMouth,
                       &worm->current.pos);
          worm->old.pos = worm->current.pos;
          ::fopAcM_OnStatus(worm, 0x800);
          worm->Insect_Release();
        } else {
          ::zm::Dev("bottle: TP worm {} not made",
                    static_cast<int>(s_zm_worm_id));
        }
      }
      ::zm::Dev("bottle: {} out", fairy ? "fairy"
                                  : s_zm_bottle_tp == ::dItemNo_WORM_e
                                      ? "worm"
                                      : "water");
    }
  } else if (frame_ctrl.getFrame() > 40.0f) {
    m32E4.end();
  }
  return TRUE;
}

// TP's empty-bottle swing (procBottleSwingInit / procBottleSwing): at TP's
// catch target (anything that asked TP's attention to be caught: fairies, bees,
// chu jelly...) or water below; low ones get WW's upward swing. In the swing's
// first frames it asks TP for a catch event; the event gives the item (TP's
// attention: the target's, water by default) and TP's get follows
// (procBottleGet).
namespace {
// TP's catch target as the swing began (null: none - water, if any).
fopAc_ac_c* s_zm_catch_target = nullptr;
bool s_zm_caught = false;  // (TP's catch event gave the content)
u32 s_zm_get_msg = 0;      // (TP's get message procZmBottleGet waits for)
// the lantern dipped into oil (TP procBottleSwingInit with the lantern)
bool s_zm_scoop_lantern = false;
// ... into a yellow chu (TP: param_1, its get message)
bool s_zm_scoop_chu = false;
}  // namespace

// TP's lantern swing at oil (procKandelaarSwingInit): an oil pot, the shop's
// oil, a yellow chu - the lantern is dipped in (TP: the bottle swing with the
// lantern, its scoop; WW: the low bottle swing) and filled. Called from the
// lantern's button with the lantern in his hand; FALSE = not at oil.
BOOL ZmLanternScoop(daPy_lk_c* b) {
  fopAc_ac_c* t = ::dComIfGp_att_getCatghTarget();
  if (t == nullptr) {
    return FALSE;
  }
  const s16 name = fopAcM_GetName(t);
  const bool chu = name == ::fpcNm_E_SM2_e &&
                   (reinterpret_cast<::e_sm2_class*>(t))->checkYellow();
  if (!(name == ::fpcNm_OBJ_OILTUBO_e || chu ||
        (name == ::fpcNm_TAG_SSDRINK_e &&
         (static_cast<::daTag_SSDrink_c*>(t))->checkShopOil()))) {
    return FALSE;
  }
  s_zm_scoop_lantern = true;
  s_zm_scoop_chu = chu;
  return b->procZmBottleSwing_init(-1);
}

// Starts the swing: `btn` is the empty bottle's button, or -1 for the lantern
// dipped into oil (ZmLanternScoop).
BOOL daPy_lk_c::procZmBottleSwing_init(int btn) {
  commonProcInit(daPyProc_ZM_BOTTLE_SWING_e);
  current.angle.y = shape_angle.y;
  mNormalSpeed = 0.0f;
  s_zm_catch_target = ::dComIfGp_att_getCatghTarget();
  // the lantern into oil (ZmLanternScoop): it stays in his hand, its light
  // out
  if (btn < 0) {
    ::daAlink_getAlinkActorClass()->onNoResetFlg2(
        ::daPy_py_c::FLG2_KANDELAAR_LIGHT_OFF);
    if (s_zm_catch_target != nullptr &&
        fopAcM_GetName(s_zm_catch_target) == ::fpcNm_OBJ_OILTUBO_e) {
      // TP: facing the pot, 70 in front of it
      shape_angle.y = current.angle.y =
          cLib_targetAngleY(&current.pos, &s_zm_catch_target->current.pos);
      current.pos.x =
          s_zm_catch_target->current.pos.x - cM_ssin(shape_angle.y) * 70.0f;
      current.pos.z =
          s_zm_catch_target->current.pos.z - cM_scos(shape_angle.y) * 70.0f;
    }
  } else {
    s_zm_scoop_lantern = false;
    deleteEquipItem(FALSE);
    ZmBottleSet(this, ::dItemNo_EMPTY_BOTTLE_e);
    s_zm_bottle_btn = btn;
  }
  bool low;
  if (s_zm_scoop_lantern) {
    low = true;
  } else if (s_zm_catch_target != nullptr) {
    low = s_zm_catch_target->current.pos.y <=
          mpCLModel->getAnmMtx(CL_JNT_LINK_ROOT_e)[1][3];
  } else {
    low = mWaterY > current.pos.y + 10.0f;
  }
  if (low) {
    setSingleMoveAnime(ANM_BINSWINGU, m_HIO->mItem.mBottle.m.field_0x20,
                       m_HIO->mItem.mBottle.m.field_0x24,
                       m_HIO->mItem.mBottle.m.field_0x2,
                       m_HIO->mItem.mBottle.m.field_0x2C);
    m35A0 = m_HIO->mItem.mBottle.m.field_0x28;
  } else {
    setSingleMoveAnime(ANM_BINSWINGS, m_HIO->mItem.mBottle.m.field_0x10,
                       m_HIO->mItem.mBottle.m.field_0x14,
                       m_HIO->mItem.mBottle.m.field_0x0,
                       m_HIO->mItem.mBottle.m.field_0x1C);
    m35A0 = m_HIO->mItem.mBottle.m.field_0x18;
  }
  voiceStart(7);
  s_zm_caught = false;
  ::zm::Dev("bottle: swing ({}, target {})", low ? "low" : "side",
            s_zm_catch_target != nullptr
                ? static_cast<int>(fopAcM_GetName(s_zm_catch_target))
                : -1);
  return TRUE;
}

// TP procBottleSwing: no water from lava (water material 6) or material 11
// (field_0x2fbc = the water polygon's att0)
static bool ZmBottleWaterOk(daPy_lk_c* b) {
  if (!::dComIfG_Bgsp().ChkPolySafe(b->mAcch.m_wtr)) {
    return true;
  }
  const int att0 = ::dComIfG_Bgsp().GetPolyAtt0(b->mAcch.m_wtr);
  return att0 != 11 && att0 != 6;
}

// The swing, each frame: TP's catch event asked in its first frames, the
// caught content into the bottle; at its end TP's get, or back to his moves.
BOOL daPy_lk_c::procZmBottleSwing() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  J3DFrameCtrl& frame_ctrl = mFrameCtrlUnder[UNDER_MOVE0_e];
  const f32 frame = frame_ctrl.getFrame();
  if (!s_zm_caught) {
    if (a->eventInfo.checkCommandCatch()) {
      ::dComIfGp_setPlayerStatus1(0, 0x4000000);
      if (::dComIfGp_att_getCatghTarget() != nullptr) {
        ::fopAcM_OnStatus(::dComIfGp_att_getCatghTarget(), 0x800);
      }
      if (frame > 4.0f) {  // TP: past its catch frame, the content is in
        s_zm_caught = true;
        u16 item = ::dComIfGp_event_getPreItemNo();
        // the lantern into an oil pot / the shop's oil / a yellow chu
        if (s_zm_scoop_lantern) {
          s_zm_caught = true;
          mDemo.setSpecialDemoType();
          ::zm::Dev("bottle: lantern scooped oil");
          return TRUE;
        }
        // TP: water from a hot spring (its water is Obj_Onsen's) is hot spring
        // water
        if (item == ::dItemNo_WATER_BOTTLE_e &&
            ::dComIfG_Bgsp().ChkPolySafe(mAcch.m_wtr) &&
            ::dComIfG_Bgsp().GetActorPointer(mAcch.m_wtr) != nullptr &&
            fopAcM_GetName(::dComIfG_Bgsp().GetActorPointer(mAcch.m_wtr)) ==
                ::fpcNm_Obj_Onsen_e) {
          item = ::dItemNo_HOT_SPRING_e;
        }
        ::dComIfGs_setEquipBottleItemIn(s_zm_bottle_btn, static_cast<u8>(item));
        if (item == ::dItemNo_BEE_CHILD_e) {
          ::dComIfGp_setSelectItemNum(s_zm_bottle_btn,
                                      ::dComIfGs_getBottleMax());
        } else if (item == ::dItemNo_WATER_BOTTLE_e) {
          ::mDoAud_seStart(::Z2SE_LK_SCOOP_WATER, nullptr, 0, 0);
        } else if (::daPy_py_c::checkOilBottleItem(item)) {
          ::mDoAud_seStart(::Z2SE_AL_SCOOP_OIL, nullptr, 0, 0);
        } else if (item == ::dItemNo_LV1_SOUP_e ||
                   item == ::dItemNo_LV2_SOUP_e ||
                   item == ::dItemNo_LV3_SOUP_e) {
          ::mDoAud_seStart(::Z2SE_AL_SCOOP_SOUP, nullptr, 0, 0);
        }
        ZmBottleSet(this, item);
        mDemo.setSpecialDemoType();
        ::zm::Dev("bottle: caught TP item {:#x}", static_cast<int>(item));
      }
    } else if (frame >= 1.0f && frame <= 4.0f) {
      if (s_zm_scoop_lantern) {
        if (s_zm_catch_target != nullptr) {
          ::fopAcM_orderCatchEvent(a, s_zm_catch_target, 0, 0);
        }
      } else if (::dComIfGp_getSelectItem(s_zm_bottle_btn) ==
                     ::dItemNo_EMPTY_BOTTLE_e &&
                 (::dComIfGp_att_getCatghTarget() != nullptr ||
                  (mWaterY > current.pos.y + 10.0f && ZmBottleWaterOk(this)))) {
        ::fopAcM_orderCatchEvent(a, ::dComIfGp_att_getCatghTarget(), 0, 0);
      }
    }
  }
  if (frame_ctrl.getRate() < 0.01f) {
    if (s_zm_caught) {
      return procZmBottleGet_init();
    }
    if (s_zm_scoop_lantern) {
      ::daAlink_getAlinkActorClass()->offNoResetFlg2(
          ::daPy_py_c::FLG2_KANDELAAR_LIGHT_OFF);
      s_zm_scoop_lantern = false;
    } else {
      deleteEquipItem(FALSE);
    }
    return checkNextMode(0);
  }
  if (!s_zm_caught && frame > m35A0) {
    checkNextMode(1);
  }
  return TRUE;
}

// TP's get (procBottleGetInit / procBottleGet): WW's bottle-get pose, TP's
// item-get message and tune
BOOL daPy_lk_c::procZmBottleGet_init() {
  commonProcInit(daPyProc_ZM_BOTTLE_GET_e);
  setSingleMoveAnime(ANM_BINGET, m_HIO->mItem.mBottle.m.field_0x30,
                     m_HIO->mItem.mBottle.m.field_0x34,
                     m_HIO->mItem.mBottle.m.field_0x4,
                     m_HIO->mItem.mBottle.m.field_0x38);
  ::dComIfGp_setPlayerStatus1(0, 0x4001000);
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  a->mMsgClassID = fpcM_ERROR_PROCESS_ID_e;
  int msg_item = s_zm_bottle_tp;
  // TP procBottleGetInit with the lantern: filled, its own message and tune
  if (s_zm_scoop_lantern) {
    ::dComIfGp_setItemOilCount(::dComIfGs_getMaxOil());
    msg_item = s_zm_scoop_chu ? ::dItemNo_CHUCHU_YELLOW2_e : ::dItemNo_OIL2_e;
    a->setGetSubBgm(msg_item);
  }
  s_zm_get_msg = msg_item + 0x65;  // TP: the item's get message (field_0x32cc)
  ZmBottleEventCamera(s_zm_scoop_lantern ? 12 : 0);
  return TRUE;
}

// The get, each frame: the cap on and TP's tune (not for the lantern); it ends
// once the pose has ended and TP's get message is closed.
BOOL daPy_lk_c::procZmBottleGet() {
  J3DFrameCtrl& frame_ctrl = mFrameCtrlUnder[UNDER_MOVE0_e];
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (frame_ctrl.getRate() < 0.01f && a->checkEndMessage(s_zm_get_msg)) {
    if (s_zm_scoop_lantern) {
      a->offNoResetFlg2(::daPy_py_c::FLG2_KANDELAAR_LIGHT_OFF);
      s_zm_scoop_lantern = false;
    } else {
      deleteEquipItem(FALSE);
    }
    ZmBottleEventEnd(this);
    return checkNextMode(0);
  }
  if (s_zm_scoop_lantern) {
    return TRUE;
  }
  if (frame_ctrl.getFrame() >= 9.0f) {
    m355E = 1;  // the cap on
  }
  if (frame_ctrl.checkPass(39.0f)) {
    a->setGetSubBgm(s_zm_bottle_tp);
  }
  return TRUE;
}

// TP's checkEmptyBottleSwing (daAlink_c: PROC_BOTTLE_SWING with the empty
// bottle in his hand), asked by TP's actors: Puppet Zelda's ball
// (d_a_e_hzelda.cpp:1036, sent back by it), Coro (d_a_npc_kkri.cpp:1020)
bool ZmEmptyBottleSwing(const daPy_lk_c* b) {
  return b->mCurProc == daPy_lk_c::daPyProc_ZM_BOTTLE_SWING_e &&
         !s_zm_scoop_lantern && !s_zm_caught;
}

// His own events (bottle use): his, not TP Link's to run (hooks.cpp handoff)
bool ZmOwnEvent(daPy_lk_c* b) {
  return b->mCurProc == daPy_lk_c::daPyProc_ZM_BOTTLE_DRINK_e ||
         b->mCurProc == daPy_lk_c::daPyProc_ZM_BOTTLE_OPEN_e ||
         b->mCurProc == daPy_lk_c::daPyProc_ZM_BOTTLE_SWING_e ||
         b->mCurProc == daPy_lk_c::daPyProc_ZM_BOTTLE_GET_e;
}
