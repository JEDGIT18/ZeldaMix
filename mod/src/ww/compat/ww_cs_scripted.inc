// TP's scripted (JStudio) cutscenes - user (2026-10-22): TP Link plays them
// himself, his own model, animations and items (hooks.cpp tp_handoff_reason
// "scripted"). Lab tools for them (nothing runs without ZM_DEV_PLAYEVT /
// ZM_DEV_CSAUTOA / the live tuning file ZM_DEV_LANTERN_FILE):
//   ZM_DEV_PLAYEVT=name  orders TP's event 'name' (room / stage event list) a
//                        second after he runs
//   CSEVT=name,n         (tuning file) orders it again whenever n changes
//   ZM_DEV_CSAUTOA=n     a pressed A every n frames during events (messages go
//                        on by themselves) and a "cs: TP demo bck" trace of TP
//                        Link's demo animations (timings for recordings)
// Included in player_tu.cpp inside namespace ww, after ww_cs_boss.inc.
namespace {
// The event the lab orders (empty: none).
char s_ctEvt[48] = {};
// The order number of the CSEVT line (s_ctEvtN) and the last one ordered
// (s_ctEvtDone); the event is ordered again when they differ.
int s_ctEvtN = -1, s_ctEvtDone = -1;
}  // namespace

// Reads the CSEVT line of the tuning file on every 15th call into s_ctEvt and
// s_ctEvtN.
void zm_cs_read() {
  static const char* s_file = std::getenv("ZM_DEV_LANTERN_FILE");
  static int s_tick = 0;
  if (s_file == nullptr || (s_tick++ % 15) != 0) {
    return;
  }
  FILE* f = std::fopen(s_file, "r");
  if (f == nullptr) {
    return;
  }
  char line[400];
  while (std::fgets(line, sizeof(line), f)) {
    int o = 0;
    char nm[48];
    if (std::sscanf(line, "CSEVT=%47[^,],%i", nm, &o) == 2) {
      std::snprintf(s_ctEvt, sizeof(s_ctEvt), "%s", nm);
      s_ctEvtN = o;
    }
  }
  std::fclose(f);
}

// lab: ZM_DEV_CSAUTOA=frames - in TP's events a pressed A every that many
// frames (messages go on by themselves, no input to the window)
void zm_cs_autoa() {
  static const int s_every = [] {
    const char* v = std::getenv("ZM_DEV_CSAUTOA");
    return v ? std::atoi(v) : 0;
  }();
  static int s_n = 0;
  // (both labs: TP Link's demo bck changes, for timing recordings)
  static int s_tpIdx = -1;
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (s_every > 0 && a != nullptr &&
      a->mProcID == ::daAlink_c::PROC_TOOL_DEMO) {
    const int idx = a->mUnderAnmHeap[0].getIdx();
    if (idx != s_tpIdx) {
      ::zm::dev(
          "cs: TP demo bck {:#x} sword {} swordDraw {} blade {} shield {} hidden {}",
          idx, a->mEquipItem == 0x103 ? 1 : 0, a->checkSwordDraw() ? 1 : 0,
          a->checkNoResetFlg3(::daPy_py_c::FLG3_UNK_80000000) ? 0 : 1,
          a->checkShieldDraw() ? 1 : 0,
          a->checkNoResetFlg0(::daPy_py_c::FLG0_PLAYER_NO_DRAW) ? 1 : 0);
      s_tpIdx = idx;
    }
  } else {
    s_tpIdx = -1;
  }
  if (s_every <= 0 || !::dComIfGp_event_runCheck() || (++s_n % s_every) != 0) {
    return;
  }
  interface_of_controller_pad& pad = mDoCPd_c::getCpadInfo(PAD_1);
  pad.mPressedButtonFlags |= PAD_BUTTON_A;
  pad.mButtonFlags |= PAD_BUTTON_A;
}

// lab (ww_lab_setup, Link controllable): ZM_DEV_PLAYEVT=name starts TP's event
// a second in; CSEVT replays
void zm_cs_lab(::daAlink_c* alink) {
  zm_cs_read();
  static const char* s_env = std::getenv("ZM_DEV_PLAYEVT");
  static int s_wait = 0;
  static bool s_envDone = false;
  if (s_env != nullptr && !s_envDone && s_ctEvt[0] == 0) {
    std::snprintf(s_ctEvt, sizeof(s_ctEvt), "%s", s_env);
    s_ctEvtN = 0;
    s_envDone = true;
  }
  if (s_ctEvt[0] == 0 || s_ctEvtN == s_ctEvtDone || ++s_wait < 30 ||
      ::dComIfGp_event_runCheck()) {
    return;
  }
  const s16 idx =
      ::dComIfGp_getEventManager().getEventIdx(alink, s_ctEvt, 0xFF);
  const s32 r = ::fopAcM_orderOtherEvent(alink, s_ctEvt, 0xFFFF, 1, 0);
  ::zm::dev("cs lab: order event {} (idx {}) -> {}", s_ctEvt, int(idx), int(r));
  s_ctEvtDone = s_ctEvtN;
  s_wait = 0;
}
