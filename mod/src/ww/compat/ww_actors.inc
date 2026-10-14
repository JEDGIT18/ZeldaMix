// Hosted WW actors (inside namespace ww, after their tww code in player_tu.cpp). WW Link's item
// actors - his boomerang, his arrows - are tww classes TP has no process profile for, so they live outside TP's
// process system: created here when his code calls fopAcM_fastCreate, found by fopAcM_SearchByID and
// deleted here.
// Each one runs inside a TP process of the matching TP item (its "shell"): his boomerang inside TP's
// Gale Boomerang (ww/tp_boomerang.cpp), each arrow inside TP's arrow (ww/tp_arrow.cpp), created
// through TP as TP Link creates his. The WW actor takes the shell's process id, its colliders belong
// to the shell (TP's collision and TP's actors see TP's item), and the shell's execute and draw run it
// while WW Link is active.

namespace {
struct HostedActor {
    fopAc_ac_c* actor = nullptr;
    void* mem = nullptr;
    s16 name = 0;
    bool deleting = false;
    fopAc_ac_c* shell = nullptr;  // the TP process it runs in
    u32 traced = 0;                // dev: last traced state
    u32 deleteFrame = 0;           // frame its deletion was seen (freed on a later frame)
};
HostedActor g_hosted[12];  // his boomerang, the arrow on his bow, arrows in flight and stuck (5 at most)
// TP processes whose WW actor is gone: kept from running TP's own item code until TP deletes them
fpc_ProcID g_deadShells[8] = {fpcM_ERROR_PROCESS_ID_e, fpcM_ERROR_PROCESS_ID_e, fpcM_ERROR_PROCESS_ID_e,
    fpcM_ERROR_PROCESS_ID_e, fpcM_ERROR_PROCESS_ID_e, fpcM_ERROR_PROCESS_ID_e, fpcM_ERROR_PROCESS_ID_e,
    fpcM_ERROR_PROCESS_ID_e};
int g_deadShellNext = 0;
u32 g_frame = 1;  // counts zm_actors_execute calls (once per frame)

// A deleted actor is freed on a later frame, as TP's own deletes are (fopAcM_delete only queues it):
// colliders it registered this frame (dComIfG_Ccsp()->Set) are processed later in the frame (cCcS::
// Move in dScnPly_Draw), and freeing it before that crashed TP's collision (a stuck arrow picked up:
// its pickup sphere set, then the arrow deleted, 2026-10-14).
bool zm_ready_to_free(HostedActor& h) {
    if (h.deleteFrame == 0) h.deleteFrame = g_frame;
    return g_frame > h.deleteFrame;
}

// tww names the boomerang's create() and the arrow's _create()
inline cPhs_State zm_create(daBoomerang_c* a) { return a->create(); }
inline cPhs_State zm_create(daArrow_c* a) { return a->_create(); }
inline cPhs_State zm_create(daHookshot_c* a) { return a->create(); }

template <class T> fopAc_ac_c* zm_actor_new(HostedActor& slot, s16 name, u32 param, cXyz* pos, fopAc_ac_c* shell) {
    void* mem = JKRHeap::alloc(sizeof(T), 32, mDoExt_getGameHeap());
    if (!mem) return nullptr;
    std::memset(mem, 0, sizeof(T));
    T* a = new (mem) T();
    fopAcM_OnCondition(a, fopAcCnd_INIT_e);  // constructed: the actor's create() skips fopAcM_ct
    base_process_class* proc = (base_process_class*)a;
    // WW Link keeps this ID; TP's actors find the shell by it. Without a TP process (his hookshot:
    // TP's Clawshot is part of TP Link), an ID TP's process IDs never reach
    proc->id = shell ? fopAcM_GetID(shell) : fpc_ProcID(0x7E000000 + int(&slot - g_hosted));
    proc->name = proc->profname = name;
    fopAcM_SetParam(a, param);
    fopAc_ac_c* player = daPy_getPlayerLinkActorClass();
    a->current.pos = *pos;
    a->current.roomNo = player->current.roomNo;
    a->home = a->old = a->current;
    a->shape_angle = player->shape_angle;
    a->scale.set(1.0f, 1.0f, 1.0f);
    if (zm_create(a) != cPhs_COMPLEATE_e) {
        a->~T();
        JKRHeap::free(mem, mDoExt_getGameHeap());
        return nullptr;
    }
    slot = {a, mem, name, false, shell, 0};
    return a;
}

HostedActor* zm_slot_of_shell(fopAc_ac_c* shell) {
    for (HostedActor& h : g_hosted) {
        if (h.actor && h.shell == shell) return &h;
    }
    return nullptr;
}

bool zm_dead_shell(fopAc_ac_c* shell) {
    for (fpc_ProcID id : g_deadShells) {
        if (id != fpcM_ERROR_PROCESS_ID_e && id == fopAcM_GetID(shell)) return true;
    }
    return false;
}

// tpAlive: TP's scene is still there (not a scene change), so the shell is deleted now as well.
void zm_actor_free(HostedActor& h, bool tpAlive) {
    if (h.name == fpcNm_BOOMERANG_e) {
        daBoomerang_c* b = (daBoomerang_c*)h.actor;
        daBoomerang_Delete(b);
        if (b->heap) mDoExt_destroySolidHeap(b->heap);
        b->~daBoomerang_c();
    } else if (h.name == fpcNm_ARROW_e) {
        daArrow_c* a = (daArrow_c*)h.actor;
        daArrowDelete(a);
        if (a->heap) mDoExt_destroySolidHeap(a->heap);
        a->~daArrow_c();
    } else if (h.name == fpcNm_HOOKSHOT_e) {
        daHookshot_c* a = (daHookshot_c*)h.actor;
        daHookshot_Delete(a);
        a->~daHookshot_c();
    }
    JKRHeap::free(h.mem, mDoExt_getGameHeap());
    if (h.shell) {
        g_deadShells[g_deadShellNext++ % 8] = fopAcM_GetID(h.shell);
        if (tpAlive) {
            if (h.name == fpcNm_BOOMERANG_e) ::zm::tp_boomerang_delete(h.shell);
            else ::zm::tp_arrow_delete(h.shell);
        }
    }
    ::zm::dev("WW actor {} deleted", int(h.name));
    h = {};
}

// What TP reads of the shell follows the WW actor: where it is, where it flies, its state.
void zm_shell_follow(HostedActor& h) {
    fopAc_ac_c* a = h.actor;
    fopAc_ac_c* s = h.shell;
    s->old = a->old;
    s->current = a->current;
    s->shape_angle = a->shape_angle;
    s->speed = a->speed;
    s->speedF = a->speedF;
    if (h.name == fpcNm_BOOMERANG_e) {
        daBoomerang_c* b = (daBoomerang_c*)a;
        if (::zm::tp_boomerang_sync(s, fopAcM_GetParam(b), b->mIsReturning)) {
            ::zm::dev("boomerang: TP asked it to go");
            h.deleting = true;
        }
    } else if (h.name == fpcNm_ARROW_e) {
        // TP's actors read an arrow's parameter (1 flying, 2 stuck: the same in both games) and speed
        fopAcM_SetParam(s, fopAcM_GetParam(a));
        s->attention_info.position = s->eyePos = a->current.pos;
        // and which actor it is stuck in (daArrow_c::getHitAcID): TP's targets find the arrows stuck in
        // them that way (d_a_obj_boumato.cpp deleteStuckArrow)
        daArrow_c* wa = (daArrow_c*)a;
        static_cast<::daArrow_c*>(s)->mHitAcID =
            wa->mCurrProcFunc == &daArrow_c::procStop_Actor ? u32(wa->mHitActorProcID) : u32(-1);
    }
}

void zm_arrow_trace(HostedActor& h) {  // dev: shots and where they end
    daArrow_c* a = (daArrow_c*)h.actor;
    const u32 mode = fopAcM_GetParam(a);
    if (mode == h.traced) return;
    if (mode == 1) {
        ::zm::dev("arrow shot: from ({:.0f},{:.0f},{:.0f}) speed ({:.0f},{:.0f},{:.0f})", a->current.pos.x,
            a->current.pos.y, a->current.pos.z, a->speed.x, a->speed.y, a->speed.z);
    } else if (mode == 2) {
        fopAc_ac_c* hit = a->mCurrProcFunc == &daArrow_c::procStop_Actor ? ::fopAcM_SearchByID(a->mHitActorProcID) : nullptr;
        ::zm::dev("arrow stuck in {} at ({:.0f},{:.0f},{:.0f}) ground attribute {}", hit ? int(fopAcM_GetName(hit)) : -1,
            a->current.pos.x, a->current.pos.y, a->current.pos.z, hit ? -1 : dComIfG_Bgsp()->GetAttributeCode(a->mLinChk));
    } else if (mode == 3) {
        ::zm::dev("arrow bounced off ground attribute {}", dComIfG_Bgsp()->GetAttributeCode(a->mLinChk));
    } else if (mode == 4) {
        ::zm::dev("arrow in water");
    }
    h.traced = mode;
}

void zm_boomerang_trace(daBoomerang_c* b) {  // dev: the throw
    static u32 s_lastMode = daBoomerang_c::Mode_Wait;
    const u32 mode = fopAcM_GetParam(b);
    const bool thrown = s_lastMode == daBoomerang_c::Mode_Wait && mode == daBoomerang_c::Mode_Throw;
    s_lastMode = mode;
    if (thrown) {
        daPy_lk_c* p = daPy_getPlayerLinkActorClass();
        ::zm::dev("boomerang thrown: from ({:.0f},{:.0f},{:.0f}) target ({:.0f},{:.0f},{:.0f}) locks {} | link yaw {:#x} body x {} y {}",
            b->current.pos.x, b->current.pos.y, b->current.pos.z, b->mTargetPos.x, b->mTargetPos.y, b->mTargetPos.z,
            int(b->mLockCnt), u16(p->shape_angle.y), int(p->mBodyAngle.x), int(p->mBodyAngle.y));
    }
}
}  // namespace

fopAc_ac_c* zm_actor_create(s16 name, u32 param, cXyz* pos) {
    if (name == fpcNm_HOOKSHOT_e) {
        // TP's Clawshot is TP Link's own code (d_a_alink_hook.inc), not a process: his hookshot runs
        // without a TP process (zm_actors_execute/draw), its colliders owned by TP Link as the
        // Clawshot's are (TP's actors take its hits as the Clawshot's: AT type, hook statuses)
        for (HostedActor& h : g_hosted) {
            if (h.actor) continue;
            fopAc_ac_c* a = zm_actor_new<daHookshot_c>(h, name, param, pos, nullptr);
            if (!a) return nullptr;
            ((daHookshot_c*)a)->mStts.Init(10, 0xFF, daAlink_getAlinkActorClass());
            ::zm::dev("WW actor {} created (no TP process, id {:#x})", int(name), u32(fopAcM_GetID(a)));
            return a;
        }
        return nullptr;
    }
    if (name != fpcNm_BOOMERANG_e && name != fpcNm_ARROW_e) return nullptr;  // not a WW item actor yet
    for (HostedActor& h : g_hosted) {
        if (h.actor) continue;
        // TP's item process first, as TP Link creates it (daAlink_c::setItemActor, makeArrow)
        fopAc_ac_c* player = daPy_getPlayerLinkActorClass();
        const bool boom = name == fpcNm_BOOMERANG_e;
        fopAc_ac_c* shell = boom ? ::zm::tp_boomerang_create(pos, player->current.roomNo)
                                 : ::zm::tp_arrow_create(pos, player->current.roomNo);
        if (!shell) return nullptr;
        fopAc_ac_c* a = boom ? zm_actor_new<daBoomerang_c>(h, name, param, pos, shell)
                             : zm_actor_new<daArrow_c>(h, name, param, pos, shell);
        if (!a) {
            if (boom) ::zm::tp_boomerang_delete(shell);
            else ::zm::tp_arrow_delete(shell);
            return nullptr;
        }
        // His item's colliders belong to TP's item: TP's collision treats its hits as the Gale
        // Boomerang's / an arrow's (cc_at_check), not as TP Link's sword (hit stop)
        if (boom) {
            ((daBoomerang_c*)a)->mStts.Init(0x3C, 0xFF, shell);
        } else {
            daArrow_c* arrow = (daArrow_c*)a;
            arrow->mStts.Init(10, 0xFF, shell);
            // TP's arrow hit sound and hit mark (TP d_a_arrow.cpp l_atCpsSrc): WW's are WW numbers
            arrow->mAtCps.SetAtSe(::dCcD_SE_23);
            arrow->mAtCps.SetAtHitMark(1);
        }
        zm_shell_follow(h);
        ::zm::dev("WW actor {} created in TP process {:#x}", int(name), u32(fopAcM_GetID(a)));
        return a;
    }
    return nullptr;
}

fopAc_ac_c* zm_actor_find(fpc_ProcID id) {
    for (HostedActor& h : g_hosted) {
        if (h.actor && !h.deleting && fopAcM_GetID(h.actor) == id) return h.actor;
    }
    return nullptr;
}

bool zm_actor_delete(fopAc_ac_c* actor) {
    for (HostedActor& h : g_hosted) {
        if (h.actor && h.actor == actor) {
            h.deleting = true;  // freed after its execute (it may be deleting itself)
            return true;
        }
    }
    return false;
}

// A hit by one of his items' TP processes: the share of TP's damage it does (sheets/items.json
// hit_damage_scale); negative = not one of his.
f32 zm_shell_damage_scale(fopAc_ac_c* shell) {
    HostedActor* h = zm_slot_of_shell(shell);
    if (!h) return -1.0f;
    if (h->name == fpcNm_BOOMERANG_e) return f32(::ww::zm::sheets::kItems_boomerang.hit_damage_scale);
    if (h->name == fpcNm_ARROW_e) return f32(::ww::zm::sheets::kItems_bow.hit_damage_scale);
    return 1.0f;
}

fopAc_ac_c* zm_actor_of_owner(fopAc_ac_c* owner) {
    if (HostedActor* h = zm_slot_of_shell(owner)) return h->actor;
    return owner;
}

// His hookshot's colliders belong to TP Link (zm_actor_create): its hit callbacks get TP Link
fopAc_ac_c* zm_hookshot_of_owner(fopAc_ac_c*) {
    for (HostedActor& h : g_hosted) {
        if (h.actor && !h.deleting && h.name == fpcNm_HOOKSHOT_e) return h.actor;
    }
    return nullptr;
}

// TP's gale wind (the shell's wind cylinder, ww/tp_boomerang.cpp) touched an actor: TP's boomerang
// drops it from its lock list then (d_a_boomerang.cpp moveLineCallback, on m_windAtCyl), so his
// boomerang does the same with WW's list. A Keese caught by the gale rides the boomerang a little ahead
// of it (d_a_e_ba.cpp e_ba_wind: boomerang position + offset); WW's own test (within one frame's
// travel of the target, or its capsule hitting it) never passed, and a boomerang locked on a caught
// Keese chased it out of the world (2026-10-14).
void zm_boomerang_wind_touch(fopAc_ac_c* shell, fopAc_ac_c* touched) {
    HostedActor* h = zm_slot_of_shell(shell);
    if (!h || h->name != fpcNm_BOOMERANG_e || !touched) return;
    daBoomerang_c* b = (daBoomerang_c*)h->actor;
    for (int i = 0; i < BOOMERANG_LOCK_MAX; i++) {
        if ((void*)b->mLockActors[i] == (void*)touched) {
            b->mLockActors[i] = NULL;
            b->mLockActorIDs[i] = fpcM_ERROR_PROCESS_ID_e;
        }
    }
}

// TP's execute of a shell. False: not one of his (TP's own item actor: TP's code runs it).
bool zm_shell_execute(fopAc_ac_c* shell) {
    HostedActor* h = zm_slot_of_shell(shell);
    if (!h) return zm_dead_shell(shell);
    if (h->deleting) {
        if (zm_ready_to_free(*h)) zm_actor_free(*h, true);
        return true;
    }
    if (!::zm::ww_link_active()) return true;  // TP runs Link (handoff): his item waits for him
    if (h->name == fpcNm_BOOMERANG_e) {
        daBoomerang_c* b = (daBoomerang_c*)h->actor;
        // What fopAc_Execute does before every TP actor's execute: his boomerang's collider runs from
        // its old position to its current one; a stale old position made it a line back to the throw.
        b->old = b->current;
        if (b->mCps.ChkAtHit()) {  // dev: last frame's hit (lock line while aiming, the boomerang in flight)
            static fopAc_ac_c* s_last = nullptr;
            fopAc_ac_c* hit = b->mCps.GetAtHitAc();
            if (hit != s_last) {
                ::zm::dev("boomerang {} hit: proc name {} | locks {}", fopAcM_GetParam(b) == daBoomerang_c::Mode_Wait ? "lock line" : "flight",
                    hit ? int(fopAcM_GetName(hit)) : -1, int(b->mLockCnt));
            }
            s_last = hit;
        }
        daBoomerang_Execute(b);
        zm_boomerang_trace(b);
    } else if (h->name == fpcNm_ARROW_e) {
        daArrow_c* a = (daArrow_c*)h->actor;
        a->old = a->current;  // as fopAc_Execute does (his capsule runs old -> current)
        daArrowExecute(a);
        if (!h->deleting) zm_arrow_trace(*h);
    }
    if (!h->deleting) {
        zm_shell_follow(*h);
        if (h->name == fpcNm_BOOMERANG_e && !h->deleting) ::zm::tp_boomerang_gale(shell);  // TP's gale while it flies
    }
    if (h->deleting) zm_ready_to_free(*h);  // freed on a later frame
    return true;
}

bool zm_shell_draw(fopAc_ac_c* shell) {
    HostedActor* h = zm_slot_of_shell(shell);
    if (!h) return zm_dead_shell(shell);
    if (h->deleting || !::zm::ww_link_active()) return true;
    if (h->name == fpcNm_BOOMERANG_e) {
        daBoomerang_Draw((daBoomerang_c*)h->actor);
        ::zm::tp_boomerang_gale_draw(shell);  // TP's whirlwind around it
    } else if (h->name == fpcNm_ARROW_e) {
        daArrowDraw(h->actor);
    }
    return true;
}

// Once per frame after his body's execute: actors his code deleted (the boomerang put away, the
// arrow on his bow when he lowers it).
void zm_actors_execute() {
    g_frame++;
    for (HostedActor& h : g_hosted) {
        if (h.actor && h.deleting && zm_ready_to_free(h)) zm_actor_free(h, true);
    }
    for (HostedActor& h : g_hosted) {  // his actors without a TP process (the hookshot) run here
        if (!h.actor || h.shell || h.deleting) continue;
        if (h.name == fpcNm_HOOKSHOT_e) {
            h.actor->old = h.actor->current;  // as fopAc_Execute
            daHookshot_Execute((daHookshot_c*)h.actor);
        }
    }
}

// and are drawn with him
void zm_actors_draw() {
    for (HostedActor& h : g_hosted) {
        if (!h.actor || h.shell || h.deleting) continue;
        if (h.name == fpcNm_HOOKSHOT_e) daHookshot_Draw((daHookshot_c*)h.actor);
    }
}

// His body is going away (scene change): so are his actors; TP's scene took the shells with it.
void zm_actors_destroy() {
    for (HostedActor& h : g_hosted) {
        if (h.actor) zm_actor_free(h, false);
    }
}
