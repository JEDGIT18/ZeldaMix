// TP's story cannons as WW Link (Fyer's cannon house at Lake Hylia, the Sky Cannon). TP runs them as
// events (d_a_obj_tobyhouse.cpp, d_a_obj_scannon.cpp): TP Link is placed in or hidden inside the cannon
// (onPlayerNoDraw), the cannon fires and the event changes the scene. WW Link is TP's event puppet
// (ww_puppet.inc) there.

// Lab: ZM_DEV_CANNON=desert|rakka - Fyer's cannon fires (TP: his message flow sets one-zone switch 6 to
// the desert, 5 to the lake's top, after he is paid; daObjTobyHouse_c::actionWait then orders the event)
// ZM_DEV_STORY=lakebed|skywarp|skycannon - the story so far for these rides (the lab boots an empty save:
// Lake Hylia in twilight, no Fyer): Faron / Eldin / Lanayru twilights cleared, Lakebed Temple cleared
// (0x0904: Lake Hylia layer 2), + Sky Cannon warped to the lake (0x3120: layer 1), + repaired (0x3B08:
// layer 3); then the stage is entered again so its layer and actors follow (d_com_inf_game.cpp
// getLayerNo_common_common)
void ww_lab_story() {
    static const char* s_story = std::getenv("ZM_DEV_STORY");
    static bool s_done = false;
    if (!s_story || s_done) return;
    s_done = true;
    for (int lv = 0; lv < 3; lv++) ::dComIfGs_onDarkClearLV(lv);
    ::dComIfGs_onEventBit(0x0904);  // Lakebed Temple cleared
    if (std::strcmp(s_story, "skywarp") == 0 || std::strcmp(s_story, "skycannon") == 0) {
        ::dComIfGs_onEventBit(0x3120);  // Sky Cannon warped to Lake Hylia
        ::dComIfGs_onEventBit(::dSv_event_flag_c::saveBitLabels[0x136]);  // Auru's note handed to Fyer (his type 3 at the cannon)
        ::dComIfGs_onEventBit(::dSv_event_flag_c::saveBitLabels[0x190]);  // warped the Sky Cannon (Fyer's flag)
    }
    if (std::strcmp(s_story, "skycannon") == 0) ::dComIfGs_onEventBit(0x3B08);  // Sky Cannon repaired
    const char* stage = ::dComIfGp_getStartStageName();
    ::dComIfGp_setNextStage(stage, ::dComIfGs_getStartPoint(), ::dComIfGp_roomControl_getStayNo(), -1);
    ::zm::dev("lab story: {} - flags set, {} entered again", s_story, stage);
}

void ww_lab_cannon(::daAlink_c* alink) {
    ww_lab_story();
    // ZM_DEV_AIMAT=x,y,z: while he aims his hookshot it points there (Sky Cannon target tests)
    if (static const char* s_aim = std::getenv("ZM_DEV_AIMAT"); s_aim) {
        cXyz t;
        daPy_lk_c* b = daPy_getPlayerLinkActorClass();
        if (b && std::sscanf(s_aim, "%f,%f,%f", &t.x, &t.y, &t.z) == 3 && b->mCurProc == daPy_lk_c::daPyProc_HOOKSHOT_SUBJECT_e) {
            const cXyz d = t - b->current.pos;
            const f32 up = d.y - 51.4f - 41.1f;  // (from about his eyes)
            b->shape_angle.y = b->current.angle.y = cM_atan2s(d.x, d.z);
            b->mBodyAngle.x = s16(-cM_atan2s(up, std::sqrt(d.x * d.x + d.z * d.z)));
        }
    }
    static const char* s_on = std::getenv("ZM_DEV_CANNON");
    if (!s_on) return;
    static const fpc_ProcID s_first = fopAcM_GetID(alink);
    if (std::getenv("ZM_DEV_STORY") && fopAcM_GetID(alink) == s_first) return;  // (after the stage is entered again)
    static int s_wait = 0;
    static bool s_done = false;
    // ZM_DEV_CANNON=fyer3|fyer4: put in front of Fyer of that type (3: at the warped cannon, talk = the
    // repair; 4: at the repaired one), 10 s in (after the arrival events)
    if (s_done || ++s_wait < (s_on[0] == 'f' ? 300 : 60)) return;
    s_done = true;
    if (s_on[0] == 'f') {
        struct F { int type; fopAc_ac_c* a; } f{std::atoi(s_on + 4), nullptr};
        ::fopAcIt_Judge([](void* ac, void* d) -> void* {
            F* f = (F*)d;
            fopAc_ac_c* a = (fopAc_ac_c*)ac;
            if (fopAcM_GetName(a) == ::fpcNm_NPC_TOBY_e && int(fopAcM_GetParam(a) & 0xFF) == f->type) f->a = a;
            return nullptr;
        }, &f);
        daPy_lk_c* b = daPy_getPlayerLinkActorClass();
        if (f.a != nullptr && b != nullptr) {
            const s16 ang = f.a->shape_angle.y;
            cXyz p(f.a->current.pos.x + 140.0f * cM_ssin(ang), f.a->current.pos.y + 20.0f, f.a->current.pos.z + 140.0f * cM_scos(ang));
            b->current.pos = b->old.pos = p;
            alink->current.pos = alink->old.pos = p;
            b->shape_angle.y = b->current.angle.y = s16(ang + 0x8000);
            ::zm::dev("lab cannon: in front of Fyer type {} at ({:.0f}, {:.0f}, {:.0f})", f.type, f.a->current.pos.x, f.a->current.pos.y, f.a->current.pos.z);
        } else {
            ::zm::dev("lab cannon: no Fyer of type {}", f.type);
        }
        return;
    }
    if (std::strcmp(s_on, "desert") == 0 || std::strcmp(s_on, "rakka") == 0) {
        const int sw = s_on[0] == 'd' ? 6 : 5;
        ::dComIfGs_onOneZoneSwitch(sw, -1);
        ::zm::dev("lab cannon: one-zone switch {} on (Fyer's cannon to the {})", sw, s_on);
    }
}

// TP's Clawshot stuck in a moving BG actor's surface marks that actor hook-carried (d_a_alink_hook.inc:
// fopAcM_setHookCarryNow on dComIfG_Bgsp().GetActorPointer when ChkMoveBG_NoDABg) and lets go when the
// Clawshot does (cancelHookshotCarry: out of the hookshot fly / hookshot poses). The Sky Cannon
// (daSCannon_c::exeModeWait, d_a_obj_scannon_ten.cpp) fires on it: hook-carried while status1 0x10 (the
// fly, which WW's procHookshotFly_init sets too). Port rule "hook bg carry" (d_a_hookshot.cpp).
namespace {
fpc_ProcID s_hookBgCarry = fpcM_ERROR_PROCESS_ID_e;
}

void zm_hook_bg_carry(const cBgS_PolyInfo& poly) {
    if (!::dComIfG_Bgsp().ChkMoveBG_NoDABg(poly)) return;
    fopAc_ac_c* a = ::dComIfG_Bgsp().GetActorPointer(poly);
    if (a == NULL) return;
    ::fopAcM_OnStatus(a, ::fopAcStts_HOOK_CARRY_NOW_e);
    s_hookBgCarry = fopAcM_GetID(a);
    ::zm::dev("hookshot: stuck in moving BG of profile {:#x} (hook carried)", int(fopAcM_GetName(a)));
}

// Each frame (his own and TP's events): TP lets go once its Clawshot is no longer pulling or holding
// him; in a TP event TP Link isn't flying any more (the Sky Cannon's LINK_IN waits for it to let go)
void zm_hook_bg_carry_frame(daPy_lk_c* b, bool puppet) {
    if (s_hookBgCarry == fpcM_ERROR_PROCESS_ID_e) return;
    bool keep = false;
    if (!puppet && b != nullptr) {
        daHookshot_c* hs = (daHookshot_c*)b->mActorKeepEquip.getActor();
        keep = b->mCurProc == daPy_lk_c::daPyProc_HOOKSHOT_FLY_e || b->mCurProc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_WALL_e ||
               b->mCurProc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e || (hs != nullptr && hs->checkPull());
    }
    if (keep) return;
    if (fopAc_ac_c* a = ::fopAcM_SearchByID(s_hookBgCarry)) ::fopAcM_OffStatus(a, ::fopAcStts_HOOK_CARRY_NOW_e);
    ::zm::dev("hookshot: lets go of the moving BG ({})", puppet ? "TP event" : "hookshot done");
    s_hookBgCarry = fpcM_ERROR_PROCESS_ID_e;
}

// Each frame of a TP event he stands in for (dev trace): the event's name and whether TP hides Link
void zm_cannon_event_trace(::daAlink_c* tp) {
    static std::string s_last;
    static int s_hidden = -1;
    const char* name = ::dComIfGp_getEventManager().getRunEventName();
    const int hidden = tp->checkNoResetFlg0(::daPy_py_c::FLG0_PLAYER_NO_DRAW) ? 1 : 0;
    if ((name && s_last != name) || hidden != s_hidden) {
        ::zm::dev("event run: {} | TP Link hidden {} proc {:#x} pos ({:.0f}, {:.0f}, {:.0f})", name ? name : "?", hidden, int(tp->mProcID),
            tp->current.pos.x, tp->current.pos.y, tp->current.pos.z);
        s_last = name ? name : "";
        s_hidden = hidden;
    }
}

