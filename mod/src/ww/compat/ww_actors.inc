// Hosted WW actors (inside namespace ww, after their tww code in player_tu.cpp). WW Link's item
// actors - his boomerang - are tww classes TP has no process profile for (TP's own fpcNm_BOOMERANG
// is the Gale Boomerang), so like his body they live outside TP's process system: created here when
// his code calls fopAcM_fastCreate, run and drawn from the daAlink_c hooks after his body, found by
// fopAcM_SearchByID through IDs TP never hands out, and deleted here.

namespace {
struct HostedActor {
    fopAc_ac_c* actor = nullptr;
    void* mem = nullptr;
    s16 name = 0;
    bool deleting = false;
};
HostedActor g_hosted[4];
fpc_ProcID g_nextHostedId = 0xFFF00000;  // TP's process IDs count up from 0 and never get here

template <class T> fopAc_ac_c* zm_actor_new(HostedActor& slot, s16 name, u32 param, cXyz* pos) {
    void* mem = JKRHeap::alloc(sizeof(T), 32, mDoExt_getGameHeap());
    if (!mem) return nullptr;
    std::memset(mem, 0, sizeof(T));
    T* a = new (mem) T();
    fopAcM_OnCondition(a, fopAcCnd_INIT_e);  // constructed: the actor's create() skips fopAcM_ct
    base_process_class* proc = (base_process_class*)a;
    proc->id = g_nextHostedId++;
    proc->name = proc->profname = name;
    fopAcM_SetParam(a, param);
    fopAc_ac_c* player = daPy_getPlayerLinkActorClass();
    a->current.pos = *pos;
    a->current.roomNo = player->current.roomNo;
    a->home = a->old = a->current;
    a->shape_angle = player->shape_angle;
    a->scale.set(1.0f, 1.0f, 1.0f);
    if (a->create() != cPhs_COMPLEATE_e) {
        a->~T();
        JKRHeap::free(mem, mDoExt_getGameHeap());
        return nullptr;
    }
    slot = {a, mem, name, false};
    return a;
}

void zm_actor_free(HostedActor& h) {
    if (h.name == fpcNm_BOOMERANG_e) {
        daBoomerang_c* b = (daBoomerang_c*)h.actor;
        daBoomerang_Delete(b);
        if (b->heap) mDoExt_destroySolidHeap(b->heap);
        b->~daBoomerang_c();
    }
    JKRHeap::free(h.mem, mDoExt_getGameHeap());
    h = {};
}
}  // namespace

fopAc_ac_c* zm_actor_create(s16 name, u32 param, cXyz* pos) {
    for (HostedActor& h : g_hosted) {
        if (h.actor) continue;
        fopAc_ac_c* a = nullptr;
        if (name == fpcNm_BOOMERANG_e) a = zm_actor_new<daBoomerang_c>(h, name, param, pos);
        if (!a) return nullptr;  // not a WW item actor yet (its item's turn comes), or no memory
        // His colliders belong to TP's Link, as his body's: TP drops hits whose attacker it can't find
        if (name == fpcNm_BOOMERANG_e) ((daBoomerang_c*)a)->mStts.Init(0x3C, 0xFF, ::zm::ww_tp_actor(daPy_getPlayerLinkActorClass()));
        ::zm::dev("WW actor {} created (id {:#x})", int(name), u32(fopAcM_GetID(a)));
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
            h.deleting = true;  // freed after this frame's execute (it may be deleting itself)
            return true;
        }
    }
    return false;
}

// Once per frame after his body's execute.
void zm_actors_execute() {
    for (HostedActor& h : g_hosted) {
        if (!h.actor || h.deleting) continue;
        if (h.name == fpcNm_BOOMERANG_e) {
            daBoomerang_c* b = (daBoomerang_c*)h.actor;
            // What fopAc_Execute does before every TP actor's execute: his boomerang's collider runs from
            // its old position to its current one; a stale old position made it a line back to the throw.
            b->old = b->current;
            daBoomerang_Execute(b);
            static u32 s_lastMode = daBoomerang_c::Mode_Wait;
            const u32 mode = fopAcM_GetParam(b);
            const bool thrown = s_lastMode == daBoomerang_c::Mode_Wait && mode == daBoomerang_c::Mode_Throw;
            s_lastMode = mode;
            if (thrown) {  // dev: the throw
                daPy_lk_c* p = daPy_getPlayerLinkActorClass();
                ::zm::dev("boomerang thrown: from ({:.0f},{:.0f},{:.0f}) target ({:.0f},{:.0f},{:.0f}) locks {} | link yaw {:#x} body x {} y {}",
                    b->current.pos.x, b->current.pos.y, b->current.pos.z, b->mTargetPos.x, b->mTargetPos.y, b->mTargetPos.z,
                    int(b->mLockCnt), u16(p->shape_angle.y), int(p->mBodyAngle.x), int(p->mBodyAngle.y));
            }
        }
    }
    for (HostedActor& h : g_hosted) {
        if (h.actor && h.deleting) {
            ::zm::dev("WW actor {} deleted", int(h.name));
            zm_actor_free(h);
        }
    }
}

// In daAlink_c's draw, after his body.
void zm_actors_draw() {
    for (HostedActor& h : g_hosted) {
        if (!h.actor || h.deleting) continue;
        if (h.name == fpcNm_BOOMERANG_e) daBoomerang_Draw((daBoomerang_c*)h.actor);
    }
}

// His body is going away (scene change): so are his actors.
void zm_actors_destroy() {
    for (HostedActor& h : g_hosted) {
        if (h.actor) zm_actor_free(h);
    }
}
