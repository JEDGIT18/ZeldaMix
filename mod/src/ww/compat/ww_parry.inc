// WW's parry against TP's enemies (main's picks 2026-11-21). Included in player_tu.cpp after the player code.
//
// WW's own code does the parry: d_a_player_battle.inc setSpecialBattle shows the chance (dActStts_PARRY_e) while
// he is locked on to an enemy whose window is open, not guarding, sword in hand, within its reach;
// changeSpecialBattle takes A into the jump over (procBtJump -> BtJumpCut) or the roll around (procBtRoll ->
// BtRollCut); setLightSaver flashes the blade green (LIGHTSAVER01) with a rumble. The windows come from TP's enemies
// (tp_parry.cpp; WW's hop, procBtVerticalJump, isn't offered: TP's tail spins carry the enemy through him, so they get
// the jump). The moves aim where TP's attack carries the enemy (port rules: tp_parry_enemy_pos / _face / _aim_angle).
// While he parries, WW's lock-on camera takes WW's parry style LA01 (ww_lockon_camera.cpp, status0 UNK2).
//
// Here (port rules call these):
// - zm_parry_prompt: the chance as TP shows it on A - the parry label (sheets/buttons.json "parry"), emphasised
//   like TP's Finish -, and WW's chance sound JA_SE_SP_ATTACK_ON when it comes up (WW's HUD plays it:
//   d_meter.cpp dMeter_actionChange; WW's HUD doesn't run here).
// - zm_parry_start: trace. zm_parry_guard: the enemy being parried can't hurt him (nor count the hit); any other
//   hit by an attacking enemy ends that attack's chance (tp_parry_spend).
// The parry cuts report TP's own skill cut types to TP's enemies (sheets/cut_types.json: BtJumpCut =
// CUT_TYPE_HEAD_JUMP (Helm Splitter) - TP's finisher for Bokoblin / Bulblin / Stalfos (zm_parry_cut_type) -,
// BtRollCut = CUT_TYPE_TWIRL (Back Slice)) and hit with WW's finisher class, which TP Link's power turns into TP's 3
// (30 damage: Back Slice / Helm Splitter's own).
//
// Lab: ZM_DEV_PARRYTRACE=1 (prompt on / off, the move), ZM_DEV_PARRYAUTO=N (A pressed N frames after the
// chance can be taken - scripted proof only), ZM_DEV_PARRYFOE / ZM_DEV_PARRYLABELS (tp_parry.cpp).

namespace ww {
namespace {
u32 s_parryShownAt = 0xFFFFFFF0u;  // g_Counter frame of the last chance shown
bool s_parryTrace = std::getenv("ZM_DEV_PARRYTRACE") != nullptr;
u8 s_parryJumpCut = 0;  // the TP cut type this jump parry reports (0: the sheet's)
fpc_ProcID s_parryTarget = fpcM_ERROR_PROCESS_ID_e;  // the enemy this parry dodges

// The parry move's own frames: from A (BtJump / BtRoll / BtVerticalJump) through its cut, until he lands
bool zm_parry_move(const daPy_lk_c* b) {
    const int p = int(b->mCurProc);
    return p == daPy_lk_c::daPyProc_BT_JUMP_e || p == daPy_lk_c::daPyProc_BT_JUMP_CUT_e || p == daPy_lk_c::daPyProc_BT_ROLL_e ||
           p == daPy_lk_c::daPyProc_BT_ROLL_CUT_e || p == daPy_lk_c::daPyProc_BT_VERTICAL_JUMP_e ||
           p == daPy_lk_c::daPyProc_BT_VERTICAL_JUMP_CUT_e;
}
}  // namespace

// The chance shows this frame or the last (tp_parry.cpp: TP's "Chance" label reads "Parry" then)
bool zm_parry_chance_shown() { return u32(g_Counter.mCounter0) - s_parryShownAt <= 1; }

void zm_parry_prompt(daPy_lk_c* b, const fopAc_ac_c* enemy) {
    const ::zm::ParryWindow& w = ::zm::tp_parry_window(enemy);
    const u32 now = u32(g_Counter.mCounter0);
    const bool fresh = now - s_parryShownAt > 1;
    s_parryShownAt = now;
    // TP's A label for it, emphasised (as TP Link's Finish / Helm Splitter)
    ::dComIfGp_setDoStatus(zm_tp_button_status(dActStts_PARRY_e), ::BUTTON_STATUS_FLAG_EMPHASIS);
    if (fresh) {
        mDoAud_seStart(JA_SE_SP_ATTACK_ON);  // WW's chance sound (d_meter.cpp:2234)
        if (s_parryTrace) {
            ::zm::dev("parry: chance ON vs {} ({}) type {} frame {:.1f} [{:.0f},{:.0f}) dist {:.0f} reach {:.0f} | A label {:#x}, SE {:#x}",
                      w.what, int(::fopAcM_GetID(enemy)), int(w.type), w.now, w.start, w.end,
                      ::fopAcM_searchActorDistanceXZ(b, enemy), w.maxDis, int(zm_tp_button_status(dActStts_PARRY_e)),
                      u32(JA_SE_SP_ATTACK_ON));
        }
    }
    // Lab: press A for the script, N frames after the chance can be taken (start <= now)
    static const int s_auto = [] { const char* v = std::getenv("ZM_DEV_PARRYAUTO"); return v ? std::atoi(v) : -1; }();
    if (s_auto >= 0 && w.now >= w.start + f32(s_auto)) {
        b->mItemTrigger |= daPy_lk_c::BTN_A;
        if (s_parryTrace) ::zm::dev("parry: lab A pressed at frame {:.1f}", w.now);
    }
}

void zm_parry_start(daPy_lk_c* b, const fopAc_ac_c* enemy) {
    const ::zm::ParryWindow& w = ::zm::tp_parry_window(enemy);
    s_parryJumpCut = w.type == 1 ? w.jumpCut : 0;
    s_parryTarget = ::fopAcM_GetID(enemy);
    ::zm::dev("parry: A -> {} vs {} ({}) frame {:.1f} [{:.0f},{:.0f}) height {:.0f} bodyR {:.0f} from proc {}",
              w.type == 1 ? "jump over (BtJump)" : w.type == 2 ? "roll around (BtRoll)" : w.type == 3 ? "hop (BtVerticalJump)" : "?",
              w.what, int(::fopAcM_GetID(enemy)), w.now, w.start, w.end, w.height, w.bodyR, int(b->mCurProc));
}

// After the sheet's cut type (ww_body.inc): a jump parry on a Bokoblin / Bulblin reports TP's finisher, not the
// Helm Splitter (main's pick: TP kills them outright on HEAD_JUMP, which TP only allows after a shield-attack stun)
void zm_parry_cut_type(::daAlink_c* alink, daPy_lk_c* b) {
    if (b->mCurProc == daPy_lk_c::daPyProc_BT_JUMP_CUT_e && s_parryJumpCut != 0) alink->mCutType = s_parryJumpCut;
}

// Before his execute (ww_body.inc): the enemy being parried can't hurt him from the A press until he lands (main's
// pick 2026-11-21: in WW the move carries him clear of the swing; TP's hit volumes are bigger and stay on longer).
// Only that enemy, only the parry move's frames; other enemies still hit. Traced.
void zm_parry_guard(daPy_lk_c* b) {
    if (s_parryTarget != fpcM_ERROR_PROCESS_ID_e && !zm_parry_move(b)) s_parryTarget = fpcM_ERROR_PROCESS_ID_e;
    if (!b->mCyl.ChkTgHit()) return;
    const ::fopAc_ac_c* a = b->mCyl.GetTgHitAc();
    if (a == nullptr) return;
    if (s_parryTarget != fpcM_ERROR_PROCESS_ID_e && ::fopAcM_GetID(a) == s_parryTarget) {
        ::dCcD_GObjInf* at = b->mCyl.GetTgHitGObj();
        ::zm::dev("parry: hit by the parried enemy ({}) ignored in proc {:#x} (atp {}), its attack collider told no hit",
                  int(s_parryTarget), int(b->mCurProc), int(at != nullptr ? at->GetAtAtp() : -1));
        // nor a hit on its side (the Dynalfos' spin starts its follow-up off a hit: d_a_e_mf.cpp:1473-1475); TP's
        // actors read their attack collider's hit in their next execute, after Link's
        if (at != nullptr) at->ClrAtHit();
        b->mCyl.ClrTgHit();
        return;
    }
    // its attack landed (on him or his shield): no chance for the rest of that attack (tp_parry.cpp)
    ::zm::tp_parry_spend(a);
}

// Lab, once a frame (ww_lab_setup): tp_parry.cpp's spawn / label dump / window trace; the prompt going away and
// the parry procs as they change
void zm_parry_lab(const ::fopAc_ac_c* link, daPy_lk_c* b) {
    ::zm::tp_parry_lab(link);
    if (!s_parryTrace || b == nullptr) return;
    static bool s_on = false;
    const bool on = u32(g_Counter.mCounter0) - s_parryShownAt <= 1;
    if (s_on && !on) ::zm::dev("parry: chance off");
    s_on = on;
    static int s_proc = -1;
    const int p = int(b->mCurProc);
    if (p != s_proc && ((p >= daPy_lk_c::daPyProc_BT_JUMP_e && p <= daPy_lk_c::daPyProc_BT_VERTICAL_JUMP_LAND_e) ||
                        (s_proc >= daPy_lk_c::daPyProc_BT_JUMP_e && s_proc <= daPy_lk_c::daPyProc_BT_VERTICAL_JUMP_LAND_e))) {
        ::zm::dev("parry: proc {:#x} -> {:#x} pos ({:.0f},{:.0f},{:.0f}) at atp {} type {:#x} hit {}", s_proc, p, b->current.pos.x,
                  b->current.pos.y, b->current.pos.z, int(b->mAtCps[0].GetAtAtp()), u32(b->mAtCps[0].GetAtType()),
                  int(b->mAtCps[0].ChkAtHit() != 0));
    }
    s_proc = p;
}
}  // namespace ww
