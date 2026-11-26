// Hosted WW actors (inside namespace ww, after their tww code in
// player_unit.cc). WW Link's item actors - his boomerang, his arrows - are tww
// classes TP has no process profile for, so they live outside TP's process
// system: created here when his code calls fopAcM_fastCreate, found by
// fopAcM_SearchByID and deleted here. Each one runs inside a TP process of the
// matching TP item (its "shell"): his boomerang inside TP's Gale Boomerang
// (ww_link/ww_items/boomerang.cc), each arrow inside TP's arrow
// (ww_link/ww_items/arrows.cc), created through TP as TP Link creates his. The
// WW actor takes the shell's process id, its colliders belong to the shell
// (TP's collision and TP's actors see TP's item), and the shell's execute and
// draw run it while WW Link is active.

namespace {
// One hosted WW actor: the tww object, its memory on TP's game heap and the TP
// process it runs in. A slot with a null `actor` is free.
struct HostedActor {
  fopAc_ac_c* actor = nullptr;
  // The allocation (for the Grappling Hook the himo2_class, `actor` inside).
  void* mem = nullptr;
  s16 name = 0;  // Its WW process name (fpcNm_BOOMERANG_e ...).
  // To go (his code or TP deleted it): freed on a later frame
  // (ZmReadyToFree).
  bool deleting = false;
  fopAc_ac_c* shell = nullptr;  // the TP process it runs in
  u32 traced = 0;               // dev: last traced state
  u32 delete_frame = 0;  // frame its deletion was seen (freed on a later frame)
  // a bomb arrow (TP's Bomb Arrow item: bow + bombs): the button, in flight,
  // frames to the explosion
  bool bomb_arrow = false;
  int bomb_btn = 0;
  bool bomb_flying = false;
  int bomb_timer = 0;
  // a magic arrow on Epona (ZmHorseArrowAfter): TP's horse bow holds and
  // shoots its TP arrow, WW's runs with it
  bool horse = false;
  bool horse_flying = false;
};
// his boomerang, the arrow on his bow, arrows in flight and stuck (5 at most),
// magic arrow effects
HostedActor g_hosted[20];
// TP processes whose WW actor is gone: kept from running TP's own item code
// until TP deletes them
fpc_ProcID g_dead_shells[8] = {
    fpcM_ERROR_PROCESS_ID_e, fpcM_ERROR_PROCESS_ID_e, fpcM_ERROR_PROCESS_ID_e,
    fpcM_ERROR_PROCESS_ID_e, fpcM_ERROR_PROCESS_ID_e, fpcM_ERROR_PROCESS_ID_e,
    fpcM_ERROR_PROCESS_ID_e, fpcM_ERROR_PROCESS_ID_e};
// The next entry of g_dead_shells to write (a ring: the oldest is overwritten).
int g_dead_shell_next = 0;
u32 g_frame = 1;  // counts ZmActorsExecute calls (once per frame)

// A deleted actor is freed on a later frame, as TP's own deletes are
// (fopAcM_delete only queues it): colliders it registered this frame
// (dComIfG_Ccsp()->Set) are processed later in the frame (cCcS:: Move in
// dScnPly_Draw), and freeing it before that crashed TP's collision (a stuck
// arrow picked up: its pickup sphere set, then the arrow deleted, 2026-10-14).
bool ZmReadyToFree(HostedActor& h) {
  if (h.delete_frame == 0) {
    h.delete_frame = g_frame;
  }
  return g_frame > h.delete_frame;
}

// tww names the boomerang's create() and the arrow's _create()
inline cPhs_State ZmCreate(daBoomerang_c* a) { return a->create(); }
inline cPhs_State ZmCreate(daArrow_c* a) { return a->_create(); }
inline cPhs_State ZmCreate(daHookshot_c* a) { return a->create(); }
inline cPhs_State ZmCreate(daArrow_Iceeff_c* a) { return a->_create(); }
inline cPhs_State ZmCreate(daArrow_Lighteff_c* a) { return a->_create(); }

// Creates a WW actor of type T into `slot`, on TP's game heap, at `pos` in the
// player's room and facing his way (or `angle`, when given). `shell` is the TP
// process it runs in (the actor takes its ID) or null; `parent` becomes its
// parentActorID. Returns null when the allocation or the actor's create fails.
template <class T>
fopAc_ac_c* ZmActorNew(HostedActor& slot, s16 name, u32 param, cXyz* pos,
                       fopAc_ac_c* shell,
                       fpc_ProcID parent = fpcM_ERROR_PROCESS_ID_e,
                       const csXyz* angle = nullptr) {
  void* mem = JKRHeap::alloc(sizeof(T), 32, mDoExt_getGameHeap());
  if (!mem) {
    return nullptr;
  }
  std::memset(mem, 0, sizeof(T));
  T* a = new (mem) T();
  // constructed: the actor's create() skips fopAcM_ct
  fopAcM_OnCondition(a, fopAcCnd_INIT_e);
  base_process_class* proc = static_cast<base_process_class*>(a);
  // WW Link keeps this ID; TP's actors find the shell by it. Without a TP
  // process (his hookshot: TP's Clawshot is part of TP Link), an ID TP's
  // process IDs never reach
  proc->id = shell ? fopAcM_GetID(shell)
                   : static_cast<fpc_ProcID>(
                         0x7E000000 + static_cast<int>(&slot - g_hosted));
  proc->name = proc->profname = name;
  fopAcM_SetParam(a, param);
  fopAc_ac_c* player = daPy_getPlayerLinkActorClass();
  a->current.pos = *pos;
  a->current.roomNo = player->current.roomNo;
  a->home = a->old = a->current;
  a->shape_angle = player->shape_angle;
  // (fopAcM_createChild's)
  if (angle != nullptr) {
    a->current.angle = a->shape_angle = *angle;
  }
  a->home = a->old = a->current;
  a->parentActorID = parent;  // (WW's effect actors read their arrow at create)
  a->scale.set(1.0f, 1.0f, 1.0f);
  if (ZmCreate(a) != cPhs_COMPLEATE_e) {
    a->~T();
    JKRHeap::free(mem, mDoExt_getGameHeap());
    return nullptr;
  }
  slot = {a, mem, name, false, shell, 0};
  return a;
}

// Returns the slot whose WW actor runs in TP process `shell`, or null.
HostedActor* ZmSlotOfShell(fopAc_ac_c* shell) {
  for (HostedActor& h : g_hosted) {
    if (h.actor && h.shell == shell) {
      return &h;
    }
  }
  return nullptr;
}

// Returns whether `shell` is a TP process whose WW actor is gone
// (g_dead_shells).
bool ZmDeadShell(fopAc_ac_c* shell) {
  for (fpc_ProcID id : g_dead_shells) {
    if (id != fpcM_ERROR_PROCESS_ID_e && id == fopAcM_GetID(shell)) {
      return true;
    }
  }
  return false;
}

// Deletes the WW actor in `h`, frees its memory and empties the slot; its
// shell, if any, joins g_dead_shells.
// tp_alive: TP's scene is still there (not a scene change), so the shell is
// deleted now as well.
void ZmActorFree(HostedActor& h, bool tp_alive) {
  if (h.name == fpcNm_BOOMERANG_e) {
    daBoomerang_c* b = static_cast<daBoomerang_c*>(h.actor);
    daBoomerang_Delete(b);
    if (b->heap) {
      mDoExt_destroySolidHeap(b->heap);
    }
    b->~daBoomerang_c();
  } else if (h.name == fpcNm_ARROW_e) {
    daArrow_c* a = static_cast<daArrow_c*>(h.actor);
    daArrowDelete(a);
    if (a->heap) {
      mDoExt_destroySolidHeap(a->heap);
    }
    a->~daArrow_c();
  } else if (h.name == fpcNm_HOOKSHOT_e) {
    daHookshot_c* a = static_cast<daHookshot_c*>(h.actor);
    daHookshot_Delete(a);
    a->~daHookshot_c();
  } else if (h.name == fpcNm_ARROW_ICEEFF_e) {
    daArrow_Iceeff_c* a = static_cast<daArrow_Iceeff_c*>(h.actor);
    daArrow_Iceeff_Delete(a);
    if (a->heap) {
      mDoExt_destroySolidHeap(a->heap);
    }
    a->~daArrow_Iceeff_c();
  } else if (h.name == fpcNm_ARROW_LIGHTEFF_e) {
    daArrow_Lighteff_c* a = static_cast<daArrow_Lighteff_c*>(h.actor);
    daArrow_Lighteff_Delete(a);
    if (a->heap) {
      mDoExt_destroySolidHeap(a->heap);
    }
    a->~daArrow_Lighteff_c();
  } else if (h.name == fpcNm_HIMO2_e) {
    himo2_class* a = reinterpret_cast<himo2_class*>(h.mem);
    daHimo2_Delete(a);
    if (a->actor.heap) {
      mDoExt_destroySolidHeap(a->actor.heap);
    }
    a->~himo2_class();
  }
  JKRHeap::free(h.mem, mDoExt_getGameHeap());
  if (h.shell) {
    g_dead_shells[g_dead_shell_next++ % 8] = fopAcM_GetID(h.shell);
    if (tp_alive) {
      if (h.name == fpcNm_BOOMERANG_e) {
        ::zm::TpBoomerangDelete(h.shell);
      } else {
        ::zm::TpArrowDelete(h.shell);
      }
    }
  }
  ::zm::Dev("WW actor {} deleted", static_cast<int>(h.name));
  h = {};
}

// What TP reads of the shell follows the WW actor: where it is, where it flies,
// its state.
void ZmShellFollow(HostedActor& h) {
  fopAc_ac_c* a = h.actor;
  fopAc_ac_c* s = h.shell;
  s->old = a->old;
  s->current = a->current;
  s->shape_angle = a->shape_angle;
  s->speed = a->speed;
  s->speedF = a->speedF;
  if (h.name == fpcNm_BOOMERANG_e) {
    daBoomerang_c* b = static_cast<daBoomerang_c*>(a);
    if (::zm::TpBoomerangSync(s, fopAcM_GetParam(b), b->mIsReturning)) {
      ::zm::Dev("boomerang: TP asked it to go");
      h.deleting = true;
    }
  } else if (h.name == fpcNm_ARROW_e) {
    // TP's actors read an arrow's parameter (1 flying, 2 stuck: the same in
    // both games) and speed
    fopAcM_SetParam(s, fopAcM_GetParam(a));
    s->attention_info.position = s->eyePos = a->current.pos;
    // and which actor it is stuck in (daArrow_c::getHitAcID): TP's targets find
    // the arrows stuck in them that way (d_a_obj_boumato.cpp deleteStuckArrow)
    daArrow_c* wa = static_cast<daArrow_c*>(a);
    static_cast<::daArrow_c*>(s)->mHitAcID =
        wa->mCurrProcFunc == &daArrow_c::procStop_Actor
            ? static_cast<u32>(wa->mHitActorProcID)
            : static_cast<u32>(-1);
  }
}

void ZmArrowTrace(HostedActor& h) {  // dev: shots and where they end
  daArrow_c* a = static_cast<daArrow_c*>(h.actor);
  const u32 mode = fopAcM_GetParam(a);
  if (mode == h.traced) {
    return;
  }
  if (mode == 1) {
    ::zm::Dev(
        "arrow shot: from ({:.0f},{:.0f},{:.0f}) speed ({:.0f},{:.0f},{:.0f})",
        a->current.pos.x, a->current.pos.y, a->current.pos.z, a->speed.x,
        a->speed.y, a->speed.z);
  } else if (mode == 2) {
    fopAc_ac_c* hit = a->mCurrProcFunc == &daArrow_c::procStop_Actor
                          ? ::fopAcM_SearchByID(a->mHitActorProcID)
                          : nullptr;
    ::zm::Dev("arrow stuck in {} at ({:.0f},{:.0f},{:.0f}) ground attribute {}",
              hit ? static_cast<int>(fopAcM_GetName(hit)) : -1,
              a->current.pos.x, a->current.pos.y, a->current.pos.z,
              hit ? -1 : dComIfG_Bgsp()->GetAttributeCode(a->mLinChk));
  } else if (mode == 3) {
    ::zm::Dev("arrow bounced off ground attribute {}",
              dComIfG_Bgsp()->GetAttributeCode(a->mLinChk));
  } else if (mode == 4) {
    ::zm::Dev("arrow in water");
  }
  h.traced = mode;
}

void ZmBoomerangTrace(daBoomerang_c* b) {  // dev: the throw
  static u32 s_last_mode = daBoomerang_c::Mode_Wait;
  const u32 mode = fopAcM_GetParam(b);
  const bool thrown = s_last_mode == daBoomerang_c::Mode_Wait &&
                      mode == daBoomerang_c::Mode_Throw;
  s_last_mode = mode;
  if (thrown) {
    daPy_lk_c* p = daPy_getPlayerLinkActorClass();
    ::zm::Dev(
        "boomerang thrown: from ({:.0f},{:.0f},{:.0f}) target ({:.0f},{:.0f},{:.0f}) locks {} | link yaw {:#x} body x {} y {} | hit sound type {} (TP sound {:#x})",
        b->current.pos.x, b->current.pos.y, b->current.pos.z, b->mTargetPos.x,
        b->mTargetPos.y, b->mTargetPos.z, static_cast<int>(b->mLockCnt),
        static_cast<u16>(p->shape_angle.y), static_cast<int>(p->mBodyAngle.x),
        static_cast<int>(p->mBodyAngle.y), static_cast<int>(b->mCps.GetAtSe()),
        static_cast<u32>(::dCcD_GObjInf::getHitSeID(b->mCps.GetAtSe(), 0)));
  }
}
}  // namespace

// TP's bomb arrows (d_a_arrow.cpp, user: TP's rules without the charge, WW's
// arrow and bomb): a bomb is used as the arrow leaves the bow (TP:
// dComIfGp_addSelectItemNum on the Bomb Arrow's button); it explodes where the
// arrow stops - in the BG or an actor, or where it went out of play - or in the
// air after TP's flight time (daAlink_c::getBombArrowFlyExplodeTime); the
// explosion is TP's (setBombArrowExplode: createNormalBombExplode) with WW's
// look and sound (bombs.cc).
void ZmBombArrowExplode(HostedActor& h, const cXyz& pos) {
  h.bomb_arrow = false;
  ZmBombForget(h.actor);
  ::zm::TpBombExplodeWw(pos);
  ::zm::Dev("bomb arrow: explodes at ({:.0f}, {:.0f}, {:.0f})", pos.x, pos.y,
            pos.z);
}

// Runs a bomb arrow's bomb after the arrow's execute: on the bow its fuse
// burns (lowered: no bomb used); once shot, one bomb is used, and it explodes
// when the arrow stops or goes, or when TP's flight time runs out.
void ZmBombArrowStep(HostedActor& h) {
  daArrow_c* a = static_cast<daArrow_c*>(h.actor);
  const bool flying = a->mCurrProcFunc == &daArrow_c::procMove;
  if (flying && !h.bomb_flying) {  // off the bow: TP uses the bomb now
    h.bomb_flying = true;
    h.bomb_timer = ::daAlink_getAlinkActorClass()->getBombArrowFlyExplodeTime();
    ::dComIfGp_addSelectItemNum(h.bomb_btn, -1);
    ::zm::Dev("bomb arrow: shot (explodes in {} frames)", h.bomb_timer);
  }
  if (!h.bomb_flying) {
    if (h.deleting) {  // lowered on the bow: no shot, no bomb used
      h.bomb_arrow = false;
      ZmBombForget(a);
    } else {
      ZmBombFuse(a);
    }
    return;
  }
  if (h.deleting || !flying || --h.bomb_timer <= 0) {
    ZmBombArrowExplode(h, a->current.pos);
    // TP: the arrow goes with its bomb
    if (!h.deleting) {
      ::ww::fopAcM_delete(a);
    }
    return;
  }
  ZmBombFuse(a);
}

// WW's bomb on the arrow's tip, its fuse forward along the arrow, small (user:
// way smaller), its fuse effects to match (dev: ZM_DEV_BOMBARROW=tip,scale to
// tune by eye; the arrow model runs from its nock at the origin along +z)
void ZmBombArrowDraw(HostedActor& h) {
  daArrow_c* a = static_cast<daArrow_c*>(h.actor);
  if (a->mpModel == nullptr) {
    return;
  }
  static f32 s_tip = 60.0f, s_scale = 0.1875f;  // user: 25% bigger than 0.15
  static const bool kRead = [] {
    if (const char* v = std::getenv("ZM_DEV_BOMBARROW")) {
      std::sscanf(v, "%f,%f", &s_tip, &s_scale);
    }
    return true;
  }();
  (void)kRead;
  ZmBombFxScale(h.actor, s_scale);
  mDoMtx_stack_c::copy(a->mpModel->getBaseTRMtx());
  mDoMtx_stack_c::transM(0.0f, 0.0f, s_tip);
  mDoMtx_stack_c::XrotM(0x4000);  // the bomb's up (its fuse) along the arrow
  mDoMtx_stack_c::scaleM(s_scale, s_scale, s_scale);
  Mtx m;
  MTXCopy(mDoMtx_stack_c::get(), m);
  ZmBombDraw(h.actor, m, h.bomb_flying ? h.bomb_timer : 0x7FFF);
}

fopAc_ac_c* ZmActorCreate(s16 name, u32 param, cXyz* pos) {
  if (name == fpcNm_HOOKSHOT_e) {
    // TP's Clawshot is TP Link's own code (d_a_alink_hook.inc), not a process:
    // his hookshot runs without a TP process (ZmActorsExecute/draw), its
    // colliders owned by TP Link as the Clawshot's are (TP's actors take its
    // hits as the Clawshot's: AT type, hook statuses)
    for (HostedActor& h : g_hosted) {
      if (h.actor) {
        continue;
      }
      fopAc_ac_c* a = ZmActorNew<daHookshot_c>(h, name, param, pos, nullptr);
      if (!a) {
        return nullptr;
      }
      (static_cast<daHookshot_c*>(a))
          ->mStts.Init(10, 0xFF, daAlink_getAlinkActorClass());
      ::zm::Dev("WW actor {} created (no TP process, id {:#x})",
                static_cast<int>(name), static_cast<u32>(fopAcM_GetID(a)));
      return a;
    }
    return nullptr;
  }
  if (name == fpcNm_HIMO2_e) {
    // his Grappling Hook (WW-only): no TP process, run and drawn with him
    // (ZmActorsExecute/draw); its collider belongs to TP Link as the
    // hookshot's does, and hits as TP's Clawshot (user pick: AT_TYPE_HOOKSHOT,
    // power 0, TP's Clawshot hit sound / mark)
    for (HostedActor& h : g_hosted) {
      if (h.actor) {
        continue;
      }
      void* mem = JKRHeap::alloc(sizeof(himo2_class), 32, mDoExt_getGameHeap());
      if (!mem) {
        return nullptr;
      }
      std::memset(mem, 0, sizeof(himo2_class));
      himo2_class* r = new (mem) himo2_class();
      fopAc_ac_c* a = &r->actor;
      fopAcM_OnCondition(a, fopAcCnd_INIT_e);
      base_process_class* proc = static_cast<base_process_class*>(a);
      proc->id =
          static_cast<fpc_ProcID>(0x7E000000 + static_cast<int>(&h - g_hosted));
      proc->name = proc->profname = name;
      fopAcM_SetParam(a, param);
      fopAc_ac_c* player = daPy_getPlayerLinkActorClass();
      a->current.pos = *pos;
      a->current.roomNo = player->current.roomNo;
      a->shape_angle = player->shape_angle;
      a->home = a->old = a->current;
      a->scale.set(1.0f, 1.0f, 1.0f);
      if (daHimo2_Create(a) != cPhs_COMPLEATE_e) {
        r->~himo2_class();
        JKRHeap::free(mem, mDoExt_getGameHeap());
        return nullptr;
      }
      h = {a, mem, name, false, nullptr, 0};
      r->m2014.Init(0xFF, 0xFF, daAlink_getAlinkActorClass());
      r->m2050.SetAtType(::AT_TYPE_HOOKSHOT);
      r->m2050.SetAtAtp(0);
      r->m2050.SetAtSe(::dCcD_SE_HOOKSHOT_STICK);
      ::zm::Dev("WW actor {} created (Grappling Hook, no TP process, id {:#x})",
                static_cast<int>(name), static_cast<u32>(fopAcM_GetID(a)));
      return a;
    }
    return nullptr;
  }
  // not a WW item actor yet
  if (name != fpcNm_BOOMERANG_e && name != fpcNm_ARROW_e) {
    return nullptr;
  }
  for (HostedActor& h : g_hosted) {
    if (h.actor) {
      continue;
    }
    // TP's item process first, as TP Link creates it (daAlink_c::setItemActor,
    // makeArrow)
    fopAc_ac_c* player = daPy_getPlayerLinkActorClass();
    const bool boom = name == fpcNm_BOOMERANG_e;
    fopAc_ac_c* shell =
        boom ? ::zm::TpBoomerangCreate(pos, player->current.roomNo)
             : ::zm::TpArrowCreate(pos, player->current.roomNo);
    if (!shell) {
      return nullptr;
    }
    fopAc_ac_c* a = boom ? ZmActorNew<daBoomerang_c>(h, name, param, pos, shell)
                         : ZmActorNew<daArrow_c>(h, name, param, pos, shell);
    if (!a) {
      if (boom) {
        ::zm::TpBoomerangDelete(shell);
      } else {
        ::zm::TpArrowDelete(shell);
      }
      return nullptr;
    }
    // His item's colliders belong to TP's item: TP's collision treats its hits
    // as the Gale Boomerang's / an arrow's (cc_at_check), not as TP Link's
    // sword (hit stop)
    if (boom) {
      (static_cast<daBoomerang_c*>(a))->mStts.Init(0x3C, 0xFF, shell);
    } else {
      daArrow_c* arrow = static_cast<daArrow_c*>(a);
      arrow->mStts.Init(10, 0xFF, shell);
      // TP's arrow hit sound and hit mark (TP d_a_arrow.cpp l_atCpsSrc): WW's
      // are WW numbers
      arrow->mAtCps.SetAtSe(::dCcD_SE_23);
      arrow->mAtCps.SetAtHitMark(1);
      // TP's Bomb Arrow on the bow's button with bombs left: a bomb on its tip
      // (user: WW's bomb)
      const int btn = daPy_getPlayerLinkActorClass()->mReadyItemBtn;
      if (::dComIfGp_getSelectItem(btn) == ::dItemNo_BOMB_ARROW_e &&
          ::dComIfGp_getSelectItemNum(btn) > 0) {
        h.bomb_arrow = true;
        h.bomb_btn = btn;
        h.bomb_flying = false;
        ZmBombRegister(a);
      } else {
        h.bomb_arrow = false;
      }
    }
    ZmShellFollow(h);
    ::zm::Dev("WW actor {} created in TP process {:#x}", static_cast<int>(name),
              static_cast<u32>(fopAcM_GetID(a)));
    return a;
  }
  return nullptr;
}

fopAc_ac_c* ZmActorFind(fpc_ProcID id) {
  for (HostedActor& h : g_hosted) {
    if (h.actor && !h.deleting && fopAcM_GetID(h.actor) == id) {
      return h.actor;
    }
  }
  return nullptr;
}

bool ZmActorDeadId(fpc_ProcID id) {
  if (id == fpcM_ERROR_PROCESS_ID_e) {
    return false;
  }
  for (HostedActor& h : g_hosted) {
    if (h.actor && h.deleting && fopAcM_GetID(h.actor) == id) {
      return true;
    }
  }
  for (fpc_ProcID d : g_dead_shells) {
    if (d == id) {
      return true;
    }
  }
  return false;
}

bool ZmActorDelete(fopAc_ac_c* actor) {
  for (HostedActor& h : g_hosted) {
    if (h.actor && h.actor == actor) {
      h.deleting = true;  // freed after its execute (it may be deleting itself)
      return true;
    }
  }
  return false;
}

// A hit by one of his items' TP processes: the share of TP's damage it does
// (sheets/items.json hit_damage_scale); negative = not one of his.
f32 ZmShellDamageScale(fopAc_ac_c* shell) {
  HostedActor* h = ZmSlotOfShell(shell);
  if (!h) {
    return -1.0f;
  }
  if (h->name == fpcNm_BOOMERANG_e) {
    return static_cast<f32>(
        ::ww::zm::sheets::kItems_boomerang.hit_damage_scale);
  }
  if (h->name == fpcNm_ARROW_e) {
    return static_cast<f32>(::ww::zm::sheets::kItems_bow.hit_damage_scale);
  }
  return 1.0f;
}

fopAc_ac_c* ZmActorOfOwner(fopAc_ac_c* owner) {
  if (HostedActor* h = ZmSlotOfShell(owner)) {
    return h->actor;
  }
  return owner;
}

// His hookshot's colliders belong to TP Link (ZmActorCreate): its hit
// callbacks get TP Link
fopAc_ac_c* ZmHookshotOfOwner(fopAc_ac_c*) {
  for (HostedActor& h : g_hosted) {
    if (h.actor && !h.deleting && h.name == fpcNm_HOOKSHOT_e) {
      return h.actor;
    }
  }
  return nullptr;
}

// TP's gale wind (the shell's wind cylinder, ww_link/ww_items/boomerang.cc)
// touched an actor: TP's boomerang drops it from its lock list then
// (d_a_boomerang.cpp moveLineCallback, on m_windAtCyl), so his boomerang does
// the same with WW's list. A Keese caught by the gale rides the boomerang a
// little ahead of it (d_a_e_ba.cpp e_ba_wind: boomerang position + offset);
// WW's own test (within one frame's travel of the target, or its capsule
// hitting it) never passed, and a boomerang locked on a caught Keese chased it
// out of the world (2026-10-14). TP also flies on for 10 frames toward where
// that actor was when it was the one it was heading for (moveLineCallback:
// field_0x957 = 10, m_moveTargetPos = its eyePos): it passes over a bomb the
// gale caught before turning to the next target. Without it his boomerang
// turned away ~150 early and the bomb rode off to the side (user: WW's
// boomerang missed its lock).
namespace {
// The gale's wind reaches an enemy a few frames before the boomerang does, and
// TP's enemies ignore hits for 10 frames after one (d_a_e_oc.cpp damage_check:
// field_0x6cc): the wind's harmless stun (TP's Gale Boomerang does no damage)
// took his boomerang's damage away (user: it did none). The wind's hit on one
// of his locked targets carries his boomerang's damage instead, once per throw
// (boomerang.cc).
fpc_ProcID s_boom_wind_locked[BOOMERANG_LOCK_MAX] = {
    fpcM_ERROR_PROCESS_ID_e, fpcM_ERROR_PROCESS_ID_e, fpcM_ERROR_PROCESS_ID_e,
    fpcM_ERROR_PROCESS_ID_e, fpcM_ERROR_PROCESS_ID_e};
// TP's hold at a target (field_0x957, m_moveTargetPos): frames left, 0 when
// none, and the point it flies to meanwhile.
int s_boom_hold_frames = 0;
cXyz s_boom_hold_pos;
// a reached target's hold: the full 10 frames (TP), not ended on arrival
bool s_boom_hold_stay = false;
}  // namespace

// Called when the gale of his boomerang's shell touches `touched` (may be
// null: then nothing happens); see the note above.
void ZmBoomerangWindTouch(fopAc_ac_c* shell, fopAc_ac_c* touched) {
  HostedActor* h = ZmSlotOfShell(shell);
  if (!h || h->name != fpcNm_BOOMERANG_e || !touched) {
    return;
  }
  daBoomerang_c* b = static_cast<daBoomerang_c*>(h->actor);
  // the lock it is heading for (WW setAimPos: the first live one from
  // mCurLockIdx)
  int current = -1;
  for (int i = b->mCurLockIdx; i < b->mLockCnt; ++i) {
    if (b->mLockActors[i] != nullptr) {
      current = i;
      break;
    }
  }
  for (int i = 0; i < BOOMERANG_LOCK_MAX; ++i) {
    if (reinterpret_cast<void*>(b->mLockActors[i]) ==
        reinterpret_cast<void*>(touched)) {
      // its wind hit does his boomerang's damage
      s_boom_wind_locked[i] = fopAcM_GetID(touched);
      b->mLockActors[i] = nullptr;
      b->mLockActorIDs[i] = fpcM_ERROR_PROCESS_ID_e;
      if (i == current && !b->mIsReturning) {
        // the full 10 frames, as TP (field_0x957 counts down; it circles the
        // spot at speed 40): ended on arrival, its capsule never swept the
        // enemy and the boomerang did no damage
        s_boom_hold_frames = 10;
        s_boom_hold_pos = touched->eyePos;
        s_boom_hold_stay = true;
        ::zm::Dev(
            "boomerang: gale caught its target (proc name {}), on through ({:.0f}, {:.0f}, {:.0f})",
            static_cast<int>(fopAcM_GetName(touched)), s_boom_hold_pos.x,
            s_boom_hold_pos.y, s_boom_hold_pos.z);
      }
    }
  }
}

// TP's R lock (user: with WW's automatic actor locks): while aiming, R locks
// the spot the aim dot is on when it is on the ground or a wall (TP
// d_a_boomerang.cpp: checkBoomerangLockTrigger + checkItemSightBgHit ->
// m_lockActorsPositions, field_0x718); WW's list has actors only, so a spot
// lock is an empty slot with its position kept here.
namespace {
bool s_boom_spot[BOOMERANG_LOCK_MAX] = {};
cXyz s_boom_spot_pos[BOOMERANG_LOCK_MAX];
}  // namespace

void ZmBoomerangRLock(daBoomerang_c* b, const cXyz& sight, BOOL sight_bg) {
  if (b->mLockCnt == 0) {
    // WW cleared its locks (resetLockActor)
    for (bool& s : s_boom_spot) {
      s = false;
    }
  }
  if (!sight_bg || b->mLockCnt >= BOOMERANG_LOCK_MAX) {
    return;
  }
  // TP's R prompt while the dot is on something R can lock
  // (daAlink_c::setBoomerangSight:
  // setItemActionButtonStatus(BUTTON_STATUS_LOCK) = setRStatusEmphasys)
  ::dComIfGp_setRStatus(::BUTTON_STATUS_LOCK, ::BUTTON_STATUS_FLAG_EMPHASIS);
  if (!mDoCPd_c::getTrigR(0)) {
    return;
  }
  static const u32 kSeFlg[BOOMERANG_LOCK_MAX] = {
      JA_SE_BOOM_LOCK_ON_1, JA_SE_BOOM_LOCK_ON_2, JA_SE_BOOM_LOCK_ON_3,
      JA_SE_BOOM_LOCK_ON_4, JA_SE_BOOM_LOCK_ON_5,
  };
  const int i = b->mLockCnt;
  b->mLockActorIDs[i] = fpcM_ERROR_PROCESS_ID_e;
  b->mLockActors[i] = nullptr;
  s_boom_spot[i] = true;
  s_boom_spot_pos[i] = sight;
  b->mSightPacket.initFrame(i);
  mDoAud_seStart(kSeFlg[i]);
  ++b->mLockCnt;
  ::zm::Dev("boomerang: R lock {} on the spot ({:.0f}, {:.0f}, {:.0f})", i,
            sight.x, sight.y, sight.z);
}

// TP's checkBgHit: the BG met within 50 of the spot lock it is heading for, and
// more locks after it: on to the next (the last one: it bounces back as from
// any wall)
bool ZmBoomerangSpotBg(daBoomerang_c* b, const cXyz& cross) {
  if (b->mIsReturning) {
    return false;
  }
  const int i = b->mCurLockIdx;
  if (i < 0 || i >= b->mLockCnt - 1 || !s_boom_spot[i] ||
      s_boom_spot_pos[i].abs2(cross) >= 2500.0f) {
    return false;
  }
  s_boom_spot[i] = false;
  ++b->mCurLockIdx;
  b->mJustHit = true;
  return true;
}

bool ZmBoomerangMarkRed(int i) {
  return i >= 0 && i < BOOMERANG_LOCK_MAX && s_boom_spot[i];
}

cXyz* ZmBoomerangSpot(daBoomerang_c* b, int i) {
  return (i >= 0 && i < BOOMERANG_LOCK_MAX && i < b->mLockCnt && s_boom_spot[i])
             ? &s_boom_spot_pos[i]
             : nullptr;
}

bool ZmBoomerangHoldAim(daBoomerang_c* b, cXyz* target) {
  if (s_boom_hold_frames > 0 && !b->mIsReturning) {
    // there: on to the next lock (WW's own order)
    if (!s_boom_hold_stay && b->current.pos.abs(s_boom_hold_pos) < b->speedF) {
      s_boom_hold_frames = 0;
    } else {
      *target = s_boom_hold_pos;
      return true;
    }
  }
  if (b->mIsReturning) {
    return false;
  }
  // the next lock in WW's order: an actor (WW's own code aims at it) or one of
  // TP's spot locks
  for (int i = b->mCurLockIdx; i < b->mLockCnt; ++i) {
    if (b->mLockActors[i] != nullptr) {
      return false;
    }
    if (s_boom_spot[i]) {
      b->mCurLockIdx = i;
      *target = s_boom_spot_pos[i];
      return true;
    }
  }
  return false;
}

bool ZmBoomerangHolding(daBoomerang_c* b) {
  return s_boom_hold_frames > 0 && !b->mIsReturning;
}

// TP's damage check of a wind hit on one of his locked targets (once): his
// boomerang's attack power
bool ZmBoomerangWindDamage(fopAc_ac_c* shell, fopAc_ac_c* enemy, u8* atp) {
  HostedActor* h = ZmSlotOfShell(shell);
  if (!h || h->name != fpcNm_BOOMERANG_e || !enemy) {
    return false;
  }
  for (fpc_ProcID& id : s_boom_wind_locked) {
    if (id == fopAcM_GetID(enemy)) {
      id = fpcM_ERROR_PROCESS_ID_e;
      *atp = (static_cast<daBoomerang_c*>(h->actor))->mCps.GetAtAtp();
      return true;
    }
  }
  return false;
}

// His boomerang's TP process while it is out (for TP-side hit checks)
fopAc_ac_c* ZmBoomerangShell() {
  for (HostedActor& h : g_hosted) {
    if (h.actor && !h.deleting && h.name == fpcNm_BOOMERANG_e) {
      return h.shell;
    }
  }
  return nullptr;
}

// A target reached: while the gale carries something, TP's 10-frame hold there
// (procMove: field_0x957 = 10, m_moveTargetPos = m_aimPos, speed 40); WW's
// boomerang turned away at once, and a carried bomb orbiting it (up to 150 off)
// seldom touched the enemy (user: the bomb carry didn't always work)
void ZmBoomerangReached(daBoomerang_c* b, const cXyz& pos) {
  HostedActor* h = nullptr;
  for (HostedActor& x : g_hosted) {
    if (x.actor == b) {
      h = &x;
    }
  }
  // a spot reached: done
  if (b->mCurLockIdx > 0 && b->mCurLockIdx <= BOOMERANG_LOCK_MAX) {
    s_boom_spot[b->mCurLockIdx - 1] = false;
  }
  if (h == nullptr || h->shell == nullptr ||
      !::zm::TpBoomerangCarrying(h->shell)) {
    return;
  }
  s_boom_hold_frames = 10;
  s_boom_hold_pos = pos;
  s_boom_hold_stay = true;
  ::zm::Dev(
      "boomerang: carrying, holds 10 frames at its target ({:.0f}, {:.0f}, {:.0f})",
      pos.x, pos.y, pos.z);
}

// TP's execute of a shell. False: not one of his (TP's own item actor: TP's
// code runs it).
bool ZmShellExecute(fopAc_ac_c* shell) {
  HostedActor* h = ZmSlotOfShell(shell);
  if (!h) {
    return ZmDeadShell(shell);
  }
  if (h->deleting) {
    if (ZmReadyToFree(*h)) {
      ZmActorFree(*h, true);
    }
    return true;
  }
  // nocked on Epona: TP's arrow runs (ZmHorseArrowAfter)
  if (h->horse && !h->horse_flying) {
    return false;
  }
  // TP runs Link (handoff): his item waits for him
  if (!::zm::WwLinkActive() && !h->horse) {
    return true;
  }
  if (h->name == fpcNm_BOOMERANG_e) {
    daBoomerang_c* b = static_cast<daBoomerang_c*>(h->actor);
    // TP: field_0x957 counts down per frame
    if (s_boom_hold_frames > 0) {
      --s_boom_hold_frames;
    }
    // TP's speed while it holds (procMove: 40), its own otherwise; each throw
    // starts uncarried
    {
      static bool s_was_hold = false;
      static f32 s_speed = 60.0f;
      static u32 s_last_mode = daBoomerang_c::Mode_Wait;
      const u32 mode = fopAcM_GetParam(b);
      if (s_last_mode == daBoomerang_c::Mode_Wait &&
          mode != daBoomerang_c::Mode_Wait) {
        ::zm::TpBoomerangCarryReset(h->shell);
        s_boom_hold_frames = 0;
        for (fpc_ProcID& id : s_boom_wind_locked) {
          id = fpcM_ERROR_PROCESS_ID_e;
        }
      }
      s_last_mode = mode;
      const bool hold = s_boom_hold_frames > 0 && !b->mIsReturning;
      if (hold && !s_was_hold) {
        s_speed = b->speedF;
      }
      if (hold) {
        b->speedF = 40.0f;
      } else if (s_was_hold) {
        b->speedF = s_speed;
      }
      s_was_hold = hold;
    }
    // What fopAc_Execute does before every TP actor's execute: his boomerang's
    // collider runs from its old position to its current one; a stale old
    // position made it a line back to the throw.
    b->old = b->current;
    // dev: last frame's hit (lock line while aiming, the boomerang in flight)
    if (b->mCps.ChkAtHit()) {
      static fopAc_ac_c* s_last = nullptr;
      fopAc_ac_c* hit = b->mCps.GetAtHitAc();
      if (hit != s_last) {
        ::zm::Dev("boomerang {} hit: proc name {} | locks {}",
                  fopAcM_GetParam(b) == daBoomerang_c::Mode_Wait ? "lock line"
                                                                 : "flight",
                  hit ? static_cast<int>(fopAcM_GetName(hit)) : -1,
                  static_cast<int>(b->mLockCnt));
      }
      s_last = hit;
    }
    daBoomerang_Execute(b);
    ZmBoomerangTrace(b);
  } else if (h->name == fpcNm_ARROW_e) {
    daArrow_c* a = static_cast<daArrow_c*>(h->actor);
    // as fopAc_Execute does (his capsule runs old -> current)
    a->old = a->current;
    daArrowExecute(a);
    if (!h->deleting) {
      ZmArrowTrace(*h);
    }
    if (h->bomb_arrow) {
      ZmBombArrowStep(*h);
    }
  }
  if (!h->deleting) {
    ZmShellFollow(*h);
    // TP's gale while it flies
    if (h->name == fpcNm_BOOMERANG_e && !h->deleting) {
      ::zm::TpBoomerangGale(shell);
    }
  }
  if (h->deleting) {
    ZmReadyToFree(*h);  // freed on a later frame
  }
  return true;
}

// TP's draw of a shell: draws its WW actor. False: not one of his (TP's code
// draws it); true also when nothing is drawn (actor gone, TP runs Link).
bool ZmShellDraw(fopAc_ac_c* shell) {
  HostedActor* h = ZmSlotOfShell(shell);
  if (!h) {
    return ZmDeadShell(shell);
  }
  if (h->deleting || (!::zm::WwLinkActive() && !h->horse)) {
    return true;
  }
  if (h->name == fpcNm_BOOMERANG_e) {
    daBoomerang_Draw(static_cast<daBoomerang_c*>(h->actor));
    ::zm::TpBoomerangGaleDraw(shell);  // TP's whirlwind around it
  } else if (h->name == fpcNm_ARROW_e) {
    // nocked on Epona: in his hand as drawn now (TP's arrow ran before his
    // pose)
    if (h->horse && !h->horse_flying) {
      daArrow_c* wa = static_cast<daArrow_c*>(h->actor);
      wa->setKeepMatrix();
      cMtx_copy(wa->mpModel->getBaseTRMtx(), wa->field_0x6b4);
    }
    daArrowDraw(h->actor);
    if (h->bomb_arrow) {
      ZmBombArrowDraw(*h);
    }
  }
  return true;
}

// Once per frame after his body's execute: actors his code deleted (the
// boomerang put away, the arrow on his bow when he lowers it).
void ZmActorsExecute() {
  ++g_frame;
  ZmGrappleLab();  // (dev: ZM_DEV_GRAPPLE, grappling_hook.inc)
  for (HostedActor& h : g_hosted) {
    if (h.actor && h.deleting && ZmReadyToFree(h)) {
      ZmActorFree(h, true);
    }
  }
  // his actors without a TP process (the hookshot) run here
  for (HostedActor& h : g_hosted) {
    if (!h.actor || h.shell || h.deleting) {
      continue;
    }
    if (h.name == fpcNm_HOOKSHOT_e) {
      h.actor->old = h.actor->current;  // as fopAc_Execute
      daHookshot_Execute(static_cast<daHookshot_c*>(h.actor));
    } else if (h.name == fpcNm_ARROW_ICEEFF_e) {
      daArrow_Iceeff_Execute(h.actor);
    } else if (h.name == fpcNm_ARROW_LIGHTEFF_e) {
      daArrow_Lighteff_Execute(h.actor);
    } else if (h.name == fpcNm_HIMO2_e) {
      h.actor->old = h.actor->current;  // as fopAc_Execute
      ZmHimo2PreExecute(reinterpret_cast<himo2_class*>(h.mem));
      daHimo2_Execute(reinterpret_cast<himo2_class*>(h.mem));
      ZmHimo2Trace(reinterpret_cast<himo2_class*>(h.mem));  // (dev)
    }
  }
}

// and are drawn with him
void ZmActorsDraw() {
  for (HostedActor& h : g_hosted) {
    if (!h.actor || h.shell || h.deleting) {
      continue;
    }
    if (h.name == fpcNm_HOOKSHOT_e) {
      daHookshot_Draw(static_cast<daHookshot_c*>(h.actor));
    } else if (h.name == fpcNm_ARROW_ICEEFF_e) {
      daArrow_Iceeff_Draw(h.actor);
    } else if (h.name == fpcNm_ARROW_LIGHTEFF_e) {
      daArrow_Lighteff_Draw(h.actor);
    } else if (h.name == fpcNm_HIMO2_e) {
      daHimo2_Draw(reinterpret_cast<himo2_class*>(h.mem));
    }
  }
}

// WW's magic arrow effects (tww d_a_arrow.cpp fopAcM_createChild:
// ARROW_LIGHTEFF = the element's aura on a nocked / flying arrow, ARROW_ICEEFF
// = the ice where an ice arrow lands): no TP process, run and drawn with him
fpc_ProcID fopAcM_createChild(s16 name, fpc_ProcID parent, u32 param, cXyz* pos,
                              int, csXyz* angle) {
  if (name != fpcNm_ARROW_ICEEFF_e && name != fpcNm_ARROW_LIGHTEFF_e) {
    return fpcM_ERROR_PROCESS_ID_e;
  }
  for (HostedActor& h : g_hosted) {
    if (h.actor) {
      continue;
    }
    fopAc_ac_c* a = name == fpcNm_ARROW_ICEEFF_e
                        ? ZmActorNew<daArrow_Iceeff_c>(h, name, param, pos,
                                                       nullptr, parent, angle)
                        : ZmActorNew<daArrow_Lighteff_c>(
                              h, name, param, pos, nullptr, parent, angle);
    if (!a) {
      return fpcM_ERROR_PROCESS_ID_e;
    }
    ::zm::Dev("WW actor {} created (no TP process, id {:#x}, parent {:#x})",
              static_cast<int>(name), static_cast<u32>(fopAcM_GetID(a)),
              static_cast<u32>(parent));
    return fopAcM_GetID(a);
  }
  return fpcM_ERROR_PROCESS_ID_e;
}

// Magic arrows on Epona. TP's horse bow is TP's bow (d_a_alink_horse.inc
// procHorseBowSubject / Move run the same checkNextActionBow, makeArrow and
// setBowReadyAnime as on foot; checkNewItemChange bars no arrow item on her),
// so TP's own bow combo, the Bomb Arrow, fires bomb arrows from her: his ring
// combo fires WW's magic arrows the same way. TP makes, holds and lets go its
// arrow (arrows.cc runs TP's arrow while it is nocked); WW's arrow of the
// combo's type is made with it (ZmActorNew, that TP arrow its shell): in his
// hand with its aura while nocked, and from TP's shot on WW's flight from TP's
// place, way and speed (Epona's run in it), WW's magic cost (arrowUseMp) and
// hits. Too little magic for it at the nock: TP's plain arrow, as on foot.
bool ZmHorseShotMode();  // epona.inc
namespace {
// Returns the WW arrow type (1 fire, 2 ice, 3 light) of his ring combo for TP
// arrow `tp` held on Epona's bow, or 0 for a plain arrow (not the horse bow,
// not the held arrow, or too little magic).
int ZmHorseComboType(fopAc_ac_c* tp) {
  ::daAlink_c* link = ::daAlink_getAlinkActorClass();
  if (link == nullptr || !ZmHorseShotMode() ||
      link->mItemAcKeep.getActor() != tp) {
    return 0;
  }
  const int a = ::zm::WwRingArrow(link->mSelectItemId);
  const int type = a == ::zm::kRingFireArrow    ? 1
                   : a == ::zm::kRingIceArrow   ? 2
                   : a == ::zm::kRingLightArrow ? 3
                                                : 0;
  static const u8 kCost[4] = {0, 1, 1, 2};  // (daArrow_c::checkRestMp)
  return type != 0 && dComIfGs_getMagic() >= kCost[type] ? type : 0;
}

// his WW arrow only (its TP arrow is TP's to keep or delete)
void ZmHorseArrowDrop(HostedActor& h) {
  daArrow_c* a = static_cast<daArrow_c*>(h.actor);
  daArrowDelete(a);
  if (a->heap) {
    mDoExt_destroySolidHeap(a->heap);
  }
  a->~daArrow_c();
  JKRHeap::free(h.mem, mDoExt_getGameHeap());
  // (TP's arrow, going: not run as one of his)
  g_dead_shells[g_dead_shell_next++ % 8] = fopAcM_GetID(h.shell);
  ::zm::Dev("horse magic arrow: TP put its arrow away, his WW one goes");
  h = {};
}
}  // namespace

// After TP's execute of each TP arrow (arrows.cc)
void ZmHorseArrowAfter(fopAc_ac_c* tp) {
  HostedActor* h = ZmSlotOfShell(tp);
  if (h == nullptr) {
    if (fopAcM_GetParam(tp) != 0 || ZmDeadShell(tp)) {
      return;
    }
    const int type = ZmHorseComboType(tp);
    if (type == 0) {
      return;
    }
    for (HostedActor& slot : g_hosted) {
      if (slot.actor) {
        continue;
      }
      g_zm_arrow_type_override = type;
      fopAc_ac_c* a =
          ZmActorNew<daArrow_c>(slot, fpcNm_ARROW_e, 0, &tp->current.pos, tp);
      g_zm_arrow_type_override = -1;
      if (a == nullptr) {
        return;
      }
      daArrow_c* arrow = static_cast<daArrow_c*>(a);
      arrow->mStts.Init(10, 0xFF, tp);
      // (TP's arrow hit sound and mark, as ZmActorCreate)
      arrow->mAtCps.SetAtSe(::dCcD_SE_23);
      arrow->mAtCps.SetAtHitMark(1);
      slot.horse = true;
      ::zm::Dev("horse magic arrow: WW type {} made with TP arrow {:#x}",
                static_cast<int>(arrow->mArrowType),
                static_cast<u32>(fopAcM_GetID(tp)));
      return;
    }
    return;
  }
  if (!h->horse || h->horse_flying || h->deleting) {
    return;
  }
  daArrow_c* a = static_cast<daArrow_c*>(h->actor);
  a->old = a->current;
  if (fopAcM_GetParam(tp) == 0) {
    // nocked: in his left hand (setKeepMatrix), its aura made (setLightEffect)
    daArrowExecute(a);
    return;
  }
  // TP let it go this frame (TP's arrow: param 1, or 2 from the aim view)
  a->arrowUseMp();
  a->checkRestMp();
  a->mCurrProcFunc = &daArrow_c::procMove;
  a->current.pos = a->old.pos = tp->current.pos;
  a->current.angle = tp->current.angle;
  a->shape_angle = tp->shape_angle;
  fopAcM_SetParam(a, 1);
  a->arrowShooting();
  a->speed = tp->speed;
  h->horse_flying = true;
  ZmShellFollow(*h);
  ::zm::Dev(
      "horse magic arrow: shot type {} from ({:.0f}, {:.0f}, {:.0f}) speed {:.0f}",
      static_cast<int>(a->mArrowType), a->current.pos.x, a->current.pos.y,
      a->current.pos.z, a->speed.abs());
}

// Every frame (tp_player_hooks.cc, after Link): a nocked one TP put away (bow
// lowered, got off) goes; his magic arrows' effects (aura, ice) run on her too
// (TP runs Link: his body's frame, which runs them, doesn't)
void ZmHorseArrowsFrame(bool puppet) {
  bool effects = false;
  for (HostedActor& h : g_hosted) {
    if (!h.actor) {
      continue;
    }
    if (h.name == fpcNm_ARROW_ICEEFF_e || h.name == fpcNm_ARROW_LIGHTEFF_e) {
      effects = true;
    }
    if (!h.horse || h.horse_flying || h.deleting) {
      continue;
    }
    ::daAlink_c* link = ::daAlink_getAlinkActorClass();
    const bool kept =
        link != nullptr && link->mItemAcKeep.getActor() == h.shell;
    if (::fopAcM_SearchByID(fopAcM_GetID(h.shell)) == nullptr ||
        (!kept && fopAcM_GetParam(h.shell) == 0)) {
      ZmHorseArrowDrop(h);
    }
  }
  if (puppet && effects) {
    ZmActorsExecute();
  }
}

// The Hero's Shade's events (ww_link/cutscenes/heros_shade_lessons.cc): his
// arrows and their magic effects go now - his items wait while TP runs his
// events (ZmShellExecute), so a light arrow that had just struck froze in the
// air with its glow through the whole event. Effects first, then the arrows
// (their TP shells go with them).
int ZmDropArrowsNow() {
  int n = 0;
  for (HostedActor& h : g_hosted) {
    if (h.actor &&
        (h.name == fpcNm_ARROW_ICEEFF_e || h.name == fpcNm_ARROW_LIGHTEFF_e)) {
      ZmActorFree(h, false);
      ++n;
    }
  }
  for (HostedActor& h : g_hosted) {
    if (h.actor && h.name == fpcNm_ARROW_e && h.shell && !h.horse) {
      ZmActorFree(h, true);
      ++n;
    }
  }
  return n;
}

// His body is going away (scene change): so are his actors; TP's scene took the
// shells with it.
void ZmActorsDestroy() {
  for (HostedActor& h : g_hosted) {
    if (h.actor) {
      ZmActorFree(h, false);
    }
  }
}
