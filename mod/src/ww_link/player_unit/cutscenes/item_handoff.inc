// TP's item show / hand-over and shop drink as WW Link (cutscene inventory C7
// DEFAULT_TALK_XY, C8 grA ROLL_ROCK_CRASH, D8 Agitha, D9 SSDRINK; user picks
// 2026-10-22: option A for both). TP keeps running them (TP procTradeItemOut /
// procBottleDrink); WW Link, the event puppet (event_puppet.inc), is drawn with
// WW's own poses for them:
//  - TP's ANM_TRADE_ITEM_PULL_OUT -> WW PRESENTATIONA (WW dProcPresent: a hand
//    into his pouch, the item held out on his palm) at TP's frame scaled to
//    WW's length; TP's ANM_TRADE_ITEM_WAIT -> WW PRESENTATIONAWAIT. TP's own
//    present item (fopAcM_createItemForPresentDemo, shown when TP shows it)
//    sits on his palm ("PRESENT=up,fwd,side" tuning line); TP's prm0 1 makes no
//    item: empty hand.
//  - TP's ANM_BOTTLE_DRINK_START / DRINK / DRINK_END -> WW BINDRINKPRE /
//    BINDRINKING / BINDRINKAFTER (his own bottle drink, bottles.inc) with the
//    WW HD bottle of TP's drink; TP's drink object (daObj_SSDrink_c follows TP
//    Link's hand) is not drawn while he holds his.
//  - X / Y with a TP trade item by one who takes it (TP orderTalk): TP's
//    DEFAULT_TALK_XY event.
// Included in player_unit.cc after bottles.inc, inside namespace ww.

// PRESENT=up,fwd,side: the shown item from his palm (tuning)
f32 g_zm_present_off[3] = {6.0f, 4.0f, 0.0f};

namespace {
bool s_ho_bottle = false;  // his WW bottle out for TP's drink
// The drink's burp is done (once per drink, when TP's drink end begins).
bool s_ho_burp = false;
// TP's drink object not drawn while he drinks
fpc_ProcID s_ho_hidden = fpcM_ERROR_PROCESS_ID_e;

// PRESENT=up,fwd,side line of the live tuning file (ZM_DEV_LANTERN_FILE),
// re-read every 30 frames
void ZmHandoffDevRead() {
  static const char* s_file = std::getenv("ZM_DEV_LANTERN_FILE");
  static int s_tick = 0;
  if (s_file == nullptr || (s_tick++ % 30) != 0) {
    return;
  }
  FILE* f = std::fopen(s_file, "r");
  if (f == nullptr) {
    return;
  }
  char line[160];
  while (std::fgets(line, sizeof(line), f)) {
    if (!std::strncmp(line, "PRESENT=", 8)) {
      std::sscanf(line + 8, "%f,%f,%f", &g_zm_present_off[0],
                  &g_zm_present_off[1], &g_zm_present_off[2]);
    }
  }
  std::fclose(f);
}

// TP Link's under animation now, if one of these (else -1)
int ZmHoTpAnime(::daAlink_c* a, std::initializer_list<int> anms) {
  const u16 idx = a->mUnderAnmHeap[0].getIdx();
  for (int anm : anms) {
    const ::daAlink_BckData* d =
        a->getMainBckData(static_cast<::daAlink_c::daAlink_ANM>(anm));
    if (d != nullptr && (d->m_underID & 0xFFF) == idx) {
      return anm;
    }
  }
  return -1;
}

// his pose: WW anim held at TP's frame scaled to its length (tp_len > 0), or
// played at `rate`
void ZmHoPose(daPy_lk_c* b, int& cur, int anm, f32 tp_frame, f32 tp_len,
              f32 rate, f32 morf) {
  J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
  if (anm != cur) {
    b->setSingleMoveAnime(static_cast<daPy_lk_c::daPy_ANM>(anm),
                          tp_len > 0.0f ? 0.0f : rate, 0.0f, -1, morf);
    cur = anm;
    ::zm::Dev("handoff: WW pose {:#x} ({} frames)", anm,
              static_cast<int>(fc.getEnd()));
  }
  if (tp_len > 0.0f) {
    const f32 end = static_cast<f32>(fc.getEnd());
    f32 f = tp_frame * end / tp_len;
    if (!(f >= 0.0f)) {
      f = 0.0f;
    }
    if (f > end - 1.0f) {
      f = end - 1.0f;
    }
    fc.setFrame(f);
    fc.setRate(0.0f);
  }
}

// Puts away his WW bottle if one is out for TP's drink.
void ZmHoBottleOff(daPy_lk_c* b) {
  if (!s_ho_bottle) {
    return;
  }
  s_ho_bottle = false;
  b->deleteEquipItem(FALSE);
  b->mpBottleContentsModel = nullptr;
  b->mpBottleCapModel = nullptr;
  ::zm::Dev("handoff: WW bottle put away");
}

// Draws TP's drink object again if it was hidden (s_ho_hidden).
void ZmHoShowDrinkObj() {
  if (s_ho_hidden == fpcM_ERROR_PROCESS_ID_e) {
    return;
  }
  if (fopAc_ac_c* o = ::fopAcM_SearchByID(s_ho_hidden)) {
    ::fopAcM_onDraw(o);
  }
  s_ho_hidden = fpcM_ERROR_PROCESS_ID_e;
}
}  // namespace

// The puppet (event_puppet.inc procZmPuppet) on TP's trade item / bottle drink
// procs: WW poses for TP's. False: neither (or TP Link still stepping back to
// the partner: his walk).
bool ZmPuppetHandoff(daPy_lk_c* b, int proc, int& cur) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr) {
    return false;
  }
  if (proc == ::daAlink_c::PROC_TRADE_ITEM_OUT) {
    // (TP setTalkStartBack: he steps back first)
    if (a->field_0x3198 != 0) {
      return false;
    }
    b->m34C2 = 0;
    const f32 tp_frame = a->mUnderFrameCtrl[0].getFrame();
    J3DAnmTransform* tp_anm = a->getNowAnmPackUnder(::daAlink_c::UNDER_0);
    const f32 tp_len =
        tp_anm != nullptr ? static_cast<f32>(tp_anm->getFrameMax()) : 1.0f;
    if (ZmHoTpAnime(a, {::daAlink_c::ANM_TRADE_ITEM_WAIT}) >= 0) {
      // (WW dProcPresent)
      ZmHoPose(b, cur, daPy_lk_c::ANM_PRESENTATIONAWAIT, 0.0f, 0.0f, 1.0f,
               3.0f);
    } else {
      ZmHoPose(b, cur, daPy_lk_c::ANM_PRESENTATIONA, tp_frame,
               tp_len > 1.0f ? tp_len : 1.0f, 1.0f, 4.0f);
    }
    return true;
  }
  if (proc == ::daAlink_c::PROC_BOTTLE_DRINK) {
    b->m34C2 = 0;
    // TP's drink (TP setBottleModel: its mEquipItem) in WW's bottle
    if (!s_ho_bottle) {
      ZmBottleSet(b, static_cast<u16>(a->mEquipItem));
      s_ho_bottle = true;
      s_ho_burp = false;
      ::zm::Dev("handoff: WW bottle for TP's drink {:#x}",
                static_cast<int>(a->mEquipItem));
    }
    const f32 tp_frame = a->mUnderFrameCtrl[0].getFrame();
    J3DAnmTransform* tp_anm = a->getNowAnmPackUnder(::daAlink_c::UNDER_0);
    const f32 tp_len = tp_anm != nullptr && tp_anm->getFrameMax() > 1
                           ? static_cast<f32>(tp_anm->getFrameMax())
                           : 1.0f;
    const int tp = ZmHoTpAnime(
        a, {::daAlink_c::ANM_BOTTLE_DRINK_START, ::daAlink_c::ANM_BOTTLE_DRINK,
            ::daAlink_c::ANM_BOTTLE_DRINK_END,
            ::daAlink_c::ANM_BOTTLE_DRINK_NASTY});
    // (TP: until the hearts are filled)
    if (tp == ::daAlink_c::ANM_BOTTLE_DRINK) {
      ZmHoPose(b, cur, daPy_lk_c::ANM_BINDRINKING, 0.0f, 0.0f,
               b->m_HIO->mItem.mBottle.m.field_0x64, 0.0f);
    } else if (tp == ::daAlink_c::ANM_BOTTLE_DRINK_END ||
               tp == ::daAlink_c::ANM_BOTTLE_DRINK_NASTY) {
      ZmHoPose(b, cur, daPy_lk_c::ANM_BINDRINKAFTER, tp_frame, tp_len, 1.0f,
               b->m_HIO->mItem.mBottle.m.field_0x6C);
      // WW's burp in the liquid's colour (bottles.inc procZmBottleDrink)
      if (!s_ho_burp) {
        s_ho_burp = true;
        static const GXColor kRed = {0xC8, 0x00, 0x00, 0xFF},
                             kGreen = {0x00, 0xFA, 0x00, 0xFF},
                             kBlue = {0x00, 0x32, 0x96, 0xFF};
        const GXColor* col = s_zm_bottle_tint.a != 0 ? &s_zm_bottle_tint
                             : b->mEquipItem == dItemNo_RED_POTION_e   ? &kRed
                             : b->mEquipItem == dItemNo_GREEN_POTION_e ? &kGreen
                                                                       : &kBlue;
        if (b->mEquipItem != dItemNo_SOUP_BOTTLE_e &&
            b->mEquipItem != dItemNo_HALF_SOUP_BOTTLE_e &&
            a->mEquipItem != ::dItemNo_MILK_BOTTLE_e &&
            a->mEquipItem != ::dItemNo_HALF_MILK_BOTTLE_e) {
          b->m33A8.makeEmitterColor(dPa_name::ID_IT_JN_LK_GEPPU00,
                                    b->mpCLModel->getAnmMtx(CL_JNT_CHIN_JNT_e),
                                    &b->current.pos, &b->shape_angle, col,
                                    nullptr);
        }
      }
    } else if (tp < 0 && cur == daPy_lk_c::ANM_BINDRINKAFTER) {
      // (TP's last frame after its drink end: he stays at the end of his)
    } else {
      ZmHoPose(b, cur, daPy_lk_c::ANM_BINDRINKPRE, tp_frame, tp_len, 1.0f,
               b->m_HIO->mItem.mBottle.m.field_0x60);
    }
    return true;
  }
  return false;
}

// After his puppet frame (event_puppet.inc ZmPuppetFrame): TP's present item on
// his palm, TP's drink object hidden while his bottle is out, his bottle put
// away when TP's drink ends
void ZmHandoffPuppetAfter(daPy_lk_c* b, ::daAlink_c* tp) {
  ZmHandoffDevRead();
  if (tp->mProcID == ::daAlink_c::PROC_TRADE_ITEM_OUT) {
    fopAc_ac_c* item = ::fopAcM_getItemEventPartner(tp);
    if (item != nullptr && fopAcM_GetName(item) == ::fpcNm_Demo_Item_e) {
      // (TP: daDitem set_pos puts it at TP Link's chest; arg flag 0x8 holds it
      // at mOffsetPos)
      ::daDitem_c* di = static_cast<::daDitem_c*>(item);
      MtxP hand = b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e);
      const s16 fy = b->shape_angle.y;
      const f32 fwd = g_zm_present_off[1], side = g_zm_present_off[2];
      cXyz at(hand[0][3] + fwd * cM_ssin(fy) + side * cM_scos(fy),
              hand[1][3] + g_zm_present_off[0],
              hand[2][3] + fwd * cM_scos(fy) - side * cM_ssin(fy));
      di->field_0x93d |= 0x8;
      di->setOffsetPos(at);
      di->current.pos = at;
      static fpc_ProcID s_logged = fpcM_ERROR_PROCESS_ID_e;
      if (s_logged != fopAcM_GetID(item)) {
        s_logged = fopAcM_GetID(item);
        ::zm::Dev(
            "handoff: TP present item {:#x} on his palm at ({:.0f},{:.0f},{:.0f})",
            static_cast<int>(di->m_itemNo), at.x, at.y, at.z);
      }
    }
  }
  if (tp->mProcID == ::daAlink_c::PROC_BOTTLE_DRINK) {
    fopAc_ac_c* obj = ::fopAcM_getTalkEventPartner(tp);
    if (obj != nullptr && fopAcM_GetName(obj) == ::fpcNm_OBJ_SSDRINK_e &&
        s_ho_hidden == fpcM_ERROR_PROCESS_ID_e) {
      ::fopAcM_offDraw(obj);  // (his WW bottle is the one drawn: user pick)
      s_ho_hidden = fopAcM_GetID(obj);
    }
    // (TP: the drink ends - cutEnd next)
    if (tp->mProcVar3.field_0x300e != 0) {
      ZmHoBottleOff(b);
      ZmHoShowDrinkObj();
    }
  } else {
    ZmHoBottleOff(b);
    ZmHoShowDrinkObj();
  }
}

// TP's orderTalk X / Y branch (d_a_alink.cpp: !checkWolf,
// checkRequestTalkActor(mAttList2 = getActionBtnXY, its actor), a trade item on
// X or Y pressed -> fopAcM_orderTalkItemBtnEvent(6 / 7)): TP's DEFAULT_TALK_XY
// with the one who takes it. Called from WW's orderTalk after his A talk.
bool ZmTradeTalk(daPy_lk_c* b) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr || a->checkWolf()) {
    return false;
  }
  ::dAttList_c* xy = ::dComIfGp_getAttention()->getActionBtnXY();
  if (xy == nullptr) {
    return false;
  }
  fopAc_ac_c* actor = xy->getActor();
  // (TP checkRequestTalkActor: one to speak to, or one to talk to that he has
  // locked on)
  if (actor == nullptr ||
      !(xy->mType == ::fopAc_attn_SPEAK_e ||
        (xy->mType == ::fopAc_attn_TALK_e && b->mpAttnActorLockOn == actor))) {
    return false;
  }
  // (TP: dEvt_type_SHOWITEM_X / _Y)
  static const u16 kItemTalkType[2] = {6, 7};
  for (int i = 0; i < 2; ++i) {
    if (::daPy_py_c::checkTradeItem(::dComIfGp_getSelectItem(i)) &&
        (i == 0 ? b->itemTriggerX() : b->itemTriggerY())) {
      ::fopAcM_orderTalkItemBtnEvent(kItemTalkType[i], a, actor, 0, 0);
      ::zm::Dev("handoff: trade item {:#x} on {} shown to {:#x}",
                static_cast<int>(::dComIfGp_getSelectItem(i)),
                i == 0 ? "X" : "Y", static_cast<int>(fopAcM_GetName(actor)));
      return true;
    }
  }
  return false;
}

// lab (from WwLabSetup, every frame): ZM_DEV_TRADE=hex - that TP trade item
// (TP's trade slot 21) on X; ZM_DEV_SSDRINK=type - TP's shop drink
// (daObj_SSDrink_c, type 0 red, 1 green, 2 blue, 3 half milk, 4 oil, 5 water:
// getTypeFromParam) set down 70 in front of him, no switch, no price, flow node
// 1: "Speak" by it and A starts TP's drink (its talk: changeDemoMode 0x2a ->
// procBottleDrink)
void ZmHandoffLab(::daAlink_c* alink) {
  static int s_frames = 0;
  if (++s_frames == 30) {
    if (const char* v = std::getenv("ZM_DEV_TRADE")) {
      const u8 item = static_cast<u8>(std::strtol(v, nullptr, 16));
      ::dComIfGs_setItem(SLOT_21, item);
      ::dComIfGs_setSelectItemIndex(SELECT_ITEM_X, SLOT_21);
      ::dComIfGp_setSelectItem(SELECT_ITEM_X);
      ::zm::Dev("lab: trade item {:#x} on X", static_cast<int>(item));
    }
  }
  if (s_frames == 70) {
    if (const char* v = std::getenv("ZM_DEV_SSDRINK")) {
      // (switch 0xFF: none; value 0)
      const u32 param = 0xFF0u | (static_cast<u32>(std::atoi(v)) & 0xF);
      const s16 yaw = alink->shape_angle.y;
      cXyz pos(alink->current.pos.x + 70.0f * cM_ssin(yaw),
               alink->current.pos.y + 20.0f,
               alink->current.pos.z + 70.0f * cM_scos(yaw));
      // (x: its flow node; facing him)
      csXyz ang(1, static_cast<s16>(yaw + 0x8000), 0);
      const fpc_ProcID id =
          ::fopAcM_create(::fpcNm_OBJ_SSDRINK_e, param, &pos,
                          fopAcM_GetRoomNo(alink), &ang, nullptr, -1);
      ::zm::Dev("lab: TP shop drink type {} at ({:.0f},{:.0f},{:.0f}) id {}",
                std::atoi(v), pos.x, pos.y, pos.z, static_cast<int>(id));
    }
  }
}
