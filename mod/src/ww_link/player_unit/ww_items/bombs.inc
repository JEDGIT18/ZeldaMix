// His bombs (inside namespace ww, after tww's player and grab code). User
// choice (2026-10-15): TP's own bomb actor (daNbomb_c) runs the bomb - TP's
// fuse, physics, Water Bombs, Bomblings, riding the Gale Boomerang / Clawshot,
// the explosion's damage and reach - so TP's walls, boulders and enemies react
// natively; WW gives Link's handling (pull it out over his head, carry, throw,
// put down: tww's grab procs) and the look (WW HD bomb, WW explosion, WW
// sounds). tww's bomb item (d_a_player_main.cpp setItemModel:
// dItemNo_BOMB_BAG_e) created WW's bomb actor and put it in his hands; port
// rules create TP's player bomb there instead, as TP Link does (d_a_alink.cpp:
// createNormalBombPlayer / createWaterBombPlayer at his hands, then his grab).

void ZmBombRegister(fopAc_ac_c* bomb);  // below: his WW look

// The bombs of the item on that button (TP keeps a count per selected item: its
// bomb bag)
int ZmBombNum(int btn) { return ::dComIfGp_getSelectItemNum(btn); }
// Uses one bomb of the item on that button.
void ZmBombUse(int btn) { ::dComIfGp_addSelectItemNum(btn, -1); }
// His bombs alive: TP Link's counts (TP's bomb takes itself off them when it
// goes: decrementBombCnt / decrementInsectBombCnt) - at most 3 bombs at once as
// both games have it, 2 bomblings as TP
bool ZmBombsFull(int btn) {
  const daAlink_c* tp = ::daAlink_getAlinkActorClass();
  if (::dComIfGp_getSelectItem(btn) == ::dItemNo_POKE_BOMB_e) {
    return tp->field_0x2fcf >= 2;
  }
  return tp->mActiveBombNum >= 3;
}

// A bomb's blast on him (WW changeDamageProc: AT_TYPE_BOMB = 1, port rule):
// TP's amount (d_a_alink_damage.inc:696 - 2 quarter hearts, 1 in the Palace of
// Twilight: FLG3_UNK_40000000, which TP's create sets on TP Link there). WW
// Link took half of TP Link's from the same Water Bomb (Lanayru Spring,
// 2026-11-22).
f32 ZmTpBombDamage() {
  const daAlink_c* tp = ::daAlink_getAlinkActorClass();
  return tp != nullptr && tp->checkNoResetFlg3(::daPy_py_c::FLG3_UNK_40000000)
             ? 1.0f
             : 2.0f;
}

namespace {
int s_zm_bomb_put_btn = -1;  // a bombling to set down (from the next execute)
}  // namespace

// Makes TP's player bomb of the item on button `btn` between his hands, with
// his WW look unless it is a Water Bomb, and counts it on TP Link. Returns
// null when TP made none, and for a bombling, which his next execute sets
// down instead (ZmBombPutStart).
fopAc_ac_c* ZmTpBombCreate(daPy_lk_c* link, int btn) {
  MtxP l = link->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e);
  MtxP r = link->mpCLModel->getAnmMtx(CL_JNT_CL_RHANDA_e);
  // TP: his hands
  cXyz pos(0.5f * (l[0][3] + r[0][3]), 0.5f * (l[1][3] + r[1][3]),
           0.5f * (l[2][3] + r[2][3]));
  const u8 tp_item = ::dComIfGp_getSelectItem(btn);
  if (tp_item == ::dItemNo_POKE_BOMB_e) {
    // a bombling: TP's own, set down on the ground (below: procZmBombPut). It
    // can't be held: TP's bombling looks for the floor within 100 below it as
    // it is made (daNbomb_c::create) and blows up without one - made at his
    // raised hands it went off at once.
    s_zm_bomb_put_btn = btn;
    return nullptr;
  }
  fopAc_ac_c* bomb = tp_item == ::dItemNo_WATER_BOMB_e
                         ? ::dBomb_c::createWaterBombPlayer(&pos)
                         : ::dBomb_c::createNormalBombPlayer(&pos);
  if (bomb != nullptr) {
    ++::daAlink_getAlinkActorClass()->mActiveBombNum;  // TP: mActiveBombNum++
    // his WW look (below) on normal bombs; Water Bombs stay TP's own (user:
    // Wind Waker has none)
    if (tp_item != ::dItemNo_WATER_BOMB_e) {
      ZmBombRegister(bomb);
    }
  }
  ::zm::Dev("bomb: TP {} bomb (item {:#x}) for button {} -> {}",
            tp_item == ::dItemNo_WATER_BOMB_e ? "water" : "normal",
            static_cast<int>(tp_item), btn,
            bomb != nullptr ? static_cast<int>(fopAcM_GetID(bomb)) : -1);
  return bomb;
}

// ---- his bombs' WW look (TP's bomb draws and spawns its effects through
// hooks: ww_link/ww_items/bombs.cc) ---- Each bomb he pulls out gets a WW HD
// bomb model (Link archive bomb.bdl, converted from Wind Waker HD) in its own
// solid heap, drawn where TP's bomb is (TP's bomb rolls its model matrix: kept)
// with WW's fuse colour (the player's bomb brk, at WW's frame: the last frames
// before the explosion), WW's fuse sparks and smoke (tww setFuseEffect) at its
// fuse, and WW's explosion (tww eff_explode_normal).
namespace {
// One TP bomb drawn with his WW look: its model and its fuse effects. A free
// entry has the id fpcM_ERROR_PROCESS_ID_e.
struct ZmBomb {
  fpc_ProcID id = fpcM_ERROR_PROCESS_ID_e;
  // TP's bomb (compared, never read through: ww_link/ww_items/bombs.cc sound
  // hook)
  const void* actor = nullptr;
  JKRSolidHeap* heap = nullptr;
  J3DModel* model = nullptr;
  JPABaseEmitter* sparks = nullptr;
  JPABaseEmitter* smoke = nullptr;
  cXyz fuse_pos;
  f32 fx_scale = 1.0f;  // fuse effects' size (a bomb arrow's small bomb)
};
// The bombs with his WW look (ZmBombRegister takes a free entry).
ZmBomb s_zm_bombs[4];

// Returns the entry of TP bomb process `id`, or null.
ZmBomb* ZmBombOf(fpc_ProcID id) {
  for (ZmBomb& b : s_zm_bombs) {
    if (b.id == id && id != fpcM_ERROR_PROCESS_ID_e) {
      return &b;
    }
  }
  return nullptr;
}

// Ends the fuse's sparks and smoke.
void ZmBombStopFuse(ZmBomb& b) {
  if (b.sparks) {
    b.sparks->becomeInvalidEmitter();
  }
  if (b.smoke) {
    b.smoke->becomeInvalidEmitter();
  }
  b.sparks = b.smoke = nullptr;
}
}  // namespace

// Gives TP bomb `bomb` his WW look: a WW HD bomb model, in a solid heap of its
// own, with WW's fuse colour. With no free entry or no model it keeps TP's.
void ZmBombRegister(fopAc_ac_c* bomb) {
  ZmBomb* slot = nullptr;
  for (ZmBomb& b : s_zm_bombs) {
    if (b.id == fpcM_ERROR_PROCESS_ID_e) {
      slot = &b;
      break;
    }
  }
  if (slot == nullptr) {
    return;  // more than TP's 3 live bombs: TP's look
  }
  J3DModelData* data = reinterpret_cast<J3DModelData*>(
      dComIfG_getObjectRes(l_arcName, dRes_INDEX_LINK_BDL_BOMB_e));
  if (data == nullptr) {
    return;
  }
  // WW's fuse colour on this model data (tww entryBrk: the player's bomb brk on
  // its bomb model)
  if (J3DAnmTevRegKey* brk = daPy_getPlayerLinkActorClass()->getBombBrk()) {
    brk->searchUpdateMaterialID(data);
    data->entryTevRegAnimator(brk);
  }
  JKRSolidHeap* heap = mDoExt_createSolidHeapFromGameToCurrent(0x4000, 0x20);
  if (heap == nullptr) {
    return;
  }
  J3DModel* model = mDoExt_J3DModel__create(data, 0x80000, 0x37221222);
  mDoExt_restoreCurrentHeap();
  mDoExt_adjustSolidHeap(heap);
  if (model == nullptr) {
    mDoExt_destroySolidHeap(heap);
    return;
  }
  slot->id = fopAcM_GetID(bomb);
  slot->actor = bomb;
  slot->heap = heap;
  slot->model = model;
  slot->sparks = slot->smoke = nullptr;
  slot->fuse_pos = bomb->current.pos;
}

// Sets the size of `bomb`'s fuse effects (a bomb arrow's small bomb). Not one
// of his: nothing.
void ZmBombFxScale(fopAc_ac_c* bomb, f32 s) {
  if (ZmBomb* b = ZmBombOf(fopAcM_GetID(bomb))) {
    b->fx_scale = s;
  }
}

// Returns whether TP bomb `bomb` is drawn with his WW look.
bool ZmBombIsHis(fopAc_ac_c* bomb) {
  return ZmBombOf(fopAcM_GetID(bomb)) != nullptr;
}
// by address only: whether a pointer is one of his live bombs (safe on any
// pointer)
bool ZmBombIsHisPtr(const void* p) {
  for (const ZmBomb& b : s_zm_bombs) {
    if (b.actor == p && p != nullptr && b.id != fpcM_ERROR_PROCESS_ID_e) {
      return true;
    }
  }
  return false;
}

// His bomb's model in TP's bomb's place, WW's fuse colour: tww draw_norm (brk
// frame = end - rest + 2; TP's fuse counts the same way, frames left)
void ZmBombDraw(fopAc_ac_c* bomb, MtxP tp_base_mtx, int frames_left) {
  ZmBomb* b = ZmBombOf(fopAcM_GetID(bomb));
  if (b == nullptr || b->model == nullptr) {
    return;
  }
  static const f32 kDrop = [] {
    // dev: model origin vs TP's bomb centre
    const char* v = std::getenv("ZM_DEV_BOMB_DROP");
    return v ? static_cast<f32>(std::atof(v)) : 0.0f;
  }();
  mDoMtx_stack_c::copy(tp_base_mtx);
  mDoMtx_stack_c::transM(0.0f, -kDrop, 0.0f);
  b->model->setBaseTRMtx(mDoMtx_stack_c::get());
  J3DAnmTevRegKey* brk = daPy_getPlayerLinkActorClass()->getBombBrk();
  if (brk != nullptr) {
    const s16 end = brk->getFrameMax();
    f32 frame = static_cast<f32>(end - frames_left + 2);
    if (frame < 0.0f) {
      frame = 0.0f;
    } else if (frame >= end) {
      frame = end - 0.001f;
    }
    brk->setFrame(frame);
  }
  // the brk into this model's materials (WW: mDoExt_modelUpdateDL)
  b->model->calcMaterial();
  ::zm::WwDrawHdItem(b->model);
  // the fuse's tip (tww execute: fuse_offset (0, 60, 5) through the bomb's
  // matrix)
  static const cXyz kFuseOffset(0.0f, 60.0f, 5.0f);
  mDoMtx_stack_c::multVec(&kFuseOffset, &b->fuse_pos);
}

// TP's fuse effect -> WW's (tww setFuseEffect: sparks + toon smoke at the
// fuse), kept at the fuse
void ZmBombFuse(fopAc_ac_c* bomb) {
  ZmBomb* b = ZmBombOf(fopAcM_GetID(bomb));
  if (b == nullptr) {
    return;
  }
  if (b->sparks == nullptr) {
    b->sparks =
        dComIfGp_particle_setP1(dPa_name::ID_IT_JN_BM_HIBANA, &b->fuse_pos);
  }
  if (b->smoke == nullptr) {
    b->smoke = dComIfGp_particle_setToonP1(
        dPa_name::ID_IT_JT_BM_SMOKE, &b->fuse_pos, nullptr, nullptr, 0xDC);
  }
  if (b->fx_scale != 1.0f) {
    const JGeometry::TVec3<f32> s(b->fx_scale, b->fx_scale, b->fx_scale);
    if (b->sparks) {
      b->sparks->setGlobalScale(s);
    }
    if (b->smoke) {
      b->smoke->setGlobalScale(s);
    }
  }
  if (b->sparks) {
    b->sparks->setGlobalTranslation(b->fuse_pos.x, b->fuse_pos.y,
                                    b->fuse_pos.z);
  }
  if (b->smoke) {
    b->smoke->setGlobalTranslation(b->fuse_pos.x, b->fuse_pos.y, b->fuse_pos.z);
  }
}

// TP's explosion effects -> WW's (tww eff_explode_normal, facing the camera as
// eff_explode)
void ZmBombExplode(fopAc_ac_c* bomb) {
  // his bombs (their fuse out) and his bomb arrows' explosion bombs (TP's
  // createNormalBombExplode, never registered: ww_link/ww_items/bombs.cc
  // TpBombExplodeWw)
  if (ZmBomb* b = ZmBombOf(fopAcM_GetID(bomb))) {
    ZmBombStopFuse(*b);
  }
  camera_process_class* cam = dComIfGp_getCamera(0);
  csXyz rot(0, 0, 0);
  if (cam != nullptr) {
    rot.x = -fopCamM_GetAngleX(cam);
    rot.y = fopCamM_GetAngleY(cam) + 0x8000;
  }
  const cXyz pos = bomb->current.pos;
  dComIfGp_particle_setP1(dPa_name::ID_IT_JN_BMEX_SENKO, &pos, &rot);
  dComIfGp_particle_setBombSmoke(dPa_name::ID_IT_JT_BMEX_SMOKE01, &pos);
  dComIfGp_particle_setBombSmoke(dPa_name::ID_IT_JT_BMEX_SMOKE02, &pos);
  dComIfGp_particle_setToonP1(dPa_name::ID_IT_JT_BMEX_HAHEN, &pos);
  ::zm::Dev("bomb: WW explosion at ({:.0f}, {:.0f}, {:.0f})", pos.x, pos.y,
            pos.z);
}

// TP's bomb goes: its model and heap too
void ZmBombForget(fopAc_ac_c* bomb) {
  ZmBomb* b = ZmBombOf(fopAcM_GetID(bomb));
  if (b == nullptr) {
    return;
  }
  ZmBombStopFuse(*b);
  if (b->heap) {
    mDoExt_destroySolidHeap(b->heap);
  }
  *b = ZmBomb();
}

// Setting a bombling down (user: WW's put-down animation). TP Link crouches
// (procPickPut, pick-up animation) and makes the bombling at his feet on frame
// 9; he plays WW's put-down (tww procGrabPut: GRABUP backwards with its HIO
// speeds) and makes it on the ground under his hands when they get there (where
// WW's put-down lets go of what it holds: the animation stopped, or cancelled
// below field_0x70), then TP's bombling scuttles off on its own.
namespace {
int s_zm_bomb_put_use = -1;  // the button of the bombling being set down
}  // namespace

// Starts setting down the bombling ZmTpBombCreate asked for, if any.
// start of his execute (grab_and_lift.inc ZmGrabExecute)
void ZmBombPutStart(daPy_lk_c* link) {
  if (s_zm_bomb_put_btn < 0) {
    return;
  }
  const int btn = s_zm_bomb_put_btn;
  s_zm_bomb_put_btn = -1;
  link->procZmBombPut_init(btn);
}

// Starts setting the bombling of button `btn` down: WW's put-down (ANM_GRABUP
// with the grab HIO values), standing still.
BOOL daPy_lk_c::procZmBombPut_init(int btn) {
  commonProcInit(daPyProc_ZM_BOMB_PUT_e);
  setSingleMoveAnime(ANM_GRABUP, m_HIO->mGrab.m.field_0x68,
                     m_HIO->mGrab.m.field_0x6C, m_HIO->mGrab.m.field_0xC,
                     m_HIO->mGrab.m.field_0x74);
  mNormalSpeed = 0.0f;
  speedF = 0.0f;
  current.angle.y = shape_angle.y;
  s_zm_bomb_put_use = btn;
  return TRUE;
}

// Once his hands are down (the animation done, or below field_0x70): makes
// TP's bombling there and uses one bomb; then on to his next action.
BOOL daPy_lk_c::procZmBombPut() {
  const bool done = mFrameCtrlUnder[UNDER_MOVE0_e].getRate() > -0.01f;
  const bool cancel = !done && mFrameCtrlUnder[UNDER_MOVE0_e].getFrame() <
                                   m_HIO->mGrab.m.field_0x70;
  if (!done && !cancel) {
    return TRUE;
  }
  if (s_zm_bomb_put_use >= 0) {
    // on the ground under his hands (TP: at his feet)
    MtxP l = mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e);
    MtxP r = mpCLModel->getAnmMtx(CL_JNT_CL_RHANDA_e);
    cXyz pos(0.5f * (l[0][3] + r[0][3]), current.pos.y,
             0.5f * (l[2][3] + r[2][3]));
    fopAc_ac_c* insect = ::dBomb_c::createInsectBombPlayer(&pos);
    if (insect != nullptr) {
      // TP: field_0x2fcf++ (live bomblings)
      ++::daAlink_getAlinkActorClass()->field_0x2fcf;
      ZmBombUse(s_zm_bomb_put_use);
    }
    ::zm::Dev("bomb: TP bombling set down for button {} -> {}",
              s_zm_bomb_put_use,
              insect != nullptr ? static_cast<int>(fopAcM_GetID(insect)) : -1);
    s_zm_bomb_put_use = -1;
  }
  if (done) {
    return checkNextMode(0);
  }
  // low enough: free to act again (WW: cancel below field_0x70)
  checkNextMode(1);
  return TRUE;
}
