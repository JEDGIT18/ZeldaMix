// Horseback story parts as WW Link (EPONA2, 2026-11-21; main's picks from the survey _cache/orch/EPONA2/SURVEY.md).
// Included by ww_horse.inc (namespace ww) before zm_puppet_horse. TP's horse procs keep running Link; these are the
// WW moves drawn for the TP moments the riding puppet had no pose for.
//
// TP's DASHHBSUP upper animation (d_a_alink_horse.inc setHorseSwordUpAnime) is two things:
//   - the Whoop: A on Epona in the goat herding (procHorseWait: checkCowGame -> BUTTON_STATUS_WHOOP, RFLG0_COW_GAME_LEASH)
//     -> WW YOBU (his calling-out) on his upper body (pick Q1 A),
//   - his sword raised at a full gallop with the sword out (setHorseSwordUp) -> WW's sword raise (GLAD's raised arm).
// Each is spread over TP's frames of DASHHBSUP (WW frames from..to: HORSEWHOOP / HORSERAISE tuning lines).
//
// dev tuning (ZM_DEV_LANTERN_FILE):
//   HORSEWHOOP=bck,from,to   his Whoop (LKANM bck, WW frames over TP's; to < 0: the anim's end)
//   HORSERAISE=bck,from,to   his sword raised at a gallop

void zm_hstory_tp_lab(::daAlink_c* a);  // ww/tp_horse_story.cpp (lab helpers on TP's actors)

int g_zmHsWhoop[3] = {0x149, 0, -1};  // (YOBU)
int g_zmHsRaise[3] = {0x8F, 0, -1};   // (GLAD)
int g_zmHsBack[4] = {daPy_lk_c::ANM_LIEFORWARD, 20, 0, 10};  // HORSEBACK=anm,sitF,frame,blend: WW anim held at frame until TP frame sitF
int g_zmHsDam[5] = {0x65, 0x62, 0x6E, 0x6F, 0x61};  // HORSEDAM=f,b,l,r,d: his flinch for TP's small hit on her (DAMF/B/L/R, DAM)
bool s_hsUpperFree = false;          // a WW upper-body move of his own on her: his arms not dropped to the reins
int s_hsStoryKey = 0;

int g_zmHsGo[2] = {0, 0};   // HORSEGO=n,x,y,z,deg: (lab) Epona with him on her put there, once per new n
cXyz g_zmHsGoPos;
f32 g_zmHsGoDeg = 0.0f;

bool zm_hstory_tune(const char* line) {
    if (std::sscanf(line, "HORSEGO=%d,%f,%f,%f,%f", &g_zmHsGo[0], &g_zmHsGoPos.x, &g_zmHsGoPos.y, &g_zmHsGoPos.z, &g_zmHsGoDeg) >= 5) return true;
    if (std::sscanf(line, "HORSEWHOOP=%x,%d,%d", (unsigned*)&g_zmHsWhoop[0], &g_zmHsWhoop[1], &g_zmHsWhoop[2]) >= 1) return true;
    if (std::sscanf(line, "HORSEBACK=%x,%d,%d,%d", (unsigned*)&g_zmHsBack[0], &g_zmHsBack[1], &g_zmHsBack[2], &g_zmHsBack[3]) >= 1) return true;
    if (std::sscanf(line, "HORSEDAM=%x,%x,%x,%x,%x", (unsigned*)&g_zmHsDam[0], (unsigned*)&g_zmHsDam[1], (unsigned*)&g_zmHsDam[2],
                    (unsigned*)&g_zmHsDam[3], (unsigned*)&g_zmHsDam[4]) >= 1) return true;
    if (std::sscanf(line, "HORSERAISE=%x,%d,%d", (unsigned*)&g_zmHsRaise[0], &g_zmHsRaise[1], &g_zmHsRaise[2]) >= 1) return true;
    return false;
}

// every frame (zm_horse_lab): lab HORSEGO - her (and TP Link riding her: setSyncHorsePos) moved, a lab shortcut
// to a story spot (the ranch gate, a bridge's end)
void zm_hstory_lab(::daAlink_c* a) {
    if (g_zmHsGo[0] != g_zmHsGo[1]) {
        g_zmHsGo[1] = g_zmHsGo[0];
        if (::daHorse_c* h = ::dComIfGp_getHorseActor(); h != nullptr) {
            h->setHorsePosAndAngle(&g_zmHsGoPos, s16(g_zmHsGoDeg * 182.044f));
            h->speedF = 0.0f;
            ::zm::dev("lab HORSEGO: Epona put at ({:.0f}, {:.0f}, {:.0f}) facing {:.0f} deg", g_zmHsGoPos.x, g_zmHsGoPos.y, g_zmHsGoPos.z,
                      g_zmHsGoDeg);
        }
    }
}

// his upper body from a WW animation, held at the frame frac 0..1 of the way from..to (to < 0: its last frame)
void zm_hstory_upper_frac(daPy_lk_c* b, int bck, f32 frac, int from, int to, int key) {
    zm_horse_upper(b, bck, f32(from), 0.0f, key);
    J3DFrameCtrl& c = b->mFrameCtrlUpper[daPy_lk_c::UPPER_MOVE2_e];
    const f32 end = f32(c.getEnd()) - 1.0f;
    const f32 t = to < 0 ? end : std::min(f32(to), end);
    c.setFrame(std::min(end, f32(from) + std::clamp(frac, 0.0f, 1.0f) * (t - f32(from))));
    c.setRate(0.0f);
}

// TP's frame fraction of one of TP Link's upper animations (UPPER_2)
f32 zm_hstory_tp_upper_frac(::daAlink_c* a) {
    daPy_frameCtrl_c& fc = a->mUpperFrameCtrl[2];
    const f32 len = f32(fc.getEnd() - fc.getStart());
    return len > 0.0f ? (fc.getFrame() - f32(fc.getStart())) / len : 1.0f;
}

// zm_puppet_horse, before the riding pose: whole-body poses of his own for TP moments on her. True: set here.
//   TP's PROC_HORSE_COMEBACK (back on her after a void restart, e.g. fallen off a joust bridge: ANM_HORSE_DIE_RECOVER,
//   ~80 frames): TP Link lies slumped forward along her neck, sits up ~frame 27, draws his sword at the end -> WW's
//   LIEFORWARD held (pick Q2 A) until HORSEBACK's frame, then the riding pose blended in over its frames.
bool zm_hstory_pose(daPy_lk_c* b, ::daAlink_c* a, int tpProc, int& puppetAnm) {
    if (tpProc == ::daAlink_c::PROC_HORSE_COMEBACK) {
        const f32 f = a->mUnderFrameCtrl[0].getFrame();
        if (f < f32(g_zmHsBack[1])) {
            zm_horse_pose(b, puppetAnm, g_zmHsBack[0], f32(g_zmHsBack[2]));
            zm_horse_upper(b, 0);
            s_hsUpperFree = true;
            return true;
        }
    }
    return false;
}
f32 zm_hstory_pose_morf(int tpProc) { return tpProc == ::daAlink_c::PROC_HORSE_COMEBACK ? f32(g_zmHsBack[3]) : 4.0f; }

// zm_puppet_horse's upper-body choice, after TP's sword procs: true = his upper body is set here
bool zm_hstory_upper(daPy_lk_c* b, ::daAlink_c* a, int tpProc) {
    static bool s_on = false;
    if (a->checkHorseSwordUpAnime()) {
        const int* m = ::daAlink_c::checkCowGame() ? g_zmHsWhoop : g_zmHsRaise;
        if (!s_on) {
            s_hsStoryKey++;
            ::zm::dev("horse: TP DASHHBSUP ({}) -> WW upper {:#x}", ::daAlink_c::checkCowGame() ? "Whoop" : "sword up", m[0]);
        }
        s_on = true;
        zm_hstory_upper_frac(b, m[0], zm_hstory_tp_upper_frac(a), m[1], m[2], 1000 + s_hsStoryKey);
        s_hsUpperFree = true;
        return true;
    }
    s_on = false;
    // TP's small hit on her (PROC_HORSE_DAMAGE: at_spl 8 hits, and every hit while Zelda rides with him): TP's upper-body
    // flinch DAMH F / B / L / R / D(no direction) by where the blow came from -> WW's DAMF / DAMB / DAML / DAMR / DAM
    // on his upper body over TP's frames (pick Q3 A)
    static int s_damKey = 0, s_damProc = -1;
    if (tpProc == ::daAlink_c::PROC_HORSE_DAMAGE) {
        const u16 tpAnm = a->mUpperAnmHeap[2].getIdx();
        const u16 kTp[5] = {dRes_ID_ALANM_BCK_DAMHFS_e, dRes_ID_ALANM_BCK_DAMHBS_e, dRes_ID_ALANM_BCK_DAMHLS_e, dRes_ID_ALANM_BCK_DAMHRS_e,
                            dRes_ID_ALANM_BCK_DAMHDS_e};
        int i = 0;
        while (i < 5 && kTp[i] != tpAnm) i++;
        if (i < 5) {
            if (s_damProc != tpProc) {
                s_damKey++;
                ::zm::dev("horse: TP small hit on her (upper {:#x}) -> WW upper {:#x}", tpAnm, g_zmHsDam[i]);
            }
            s_damProc = tpProc;
            zm_hstory_upper_frac(b, g_zmHsDam[i], zm_hstory_tp_upper_frac(a), 0, -1, 2000 + s_damKey);
            s_hsUpperFree = true;
            return true;
        }
    }
    s_damProc = tpProc;
    return false;
}

// WW's void-out fall (checkFallCode, port rule "tp void drop"): TP's drop before a void restart (daAlink_c::checkRestartRoom):
// 1000 in a King Bulblin joust (checkBoarSingleBattle: knocked off the bridge he is back on her at once), 3000 in Snowpeak
// (F_SP114), else 2000 (= WW's own 100 * fall HIO 20). The joust fall took him 3.2 s to restart, TP Link 1.0 s.
f32 zm_tp_void_drop() {
    if (::daAlink_c::checkStageName("F_SP114")) return 3000.0f;
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (a != NULL && a->checkBoarSingleBattle()) return 1000.0f;
    return 2000.0f;
}
