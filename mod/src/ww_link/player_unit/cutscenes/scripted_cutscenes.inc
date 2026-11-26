// TP's scripted (JStudio) cutscenes - user (2026-10-22): TP Link plays them
// himself, his own model, animations and items (tp_player_hooks.cc
// TpHandoffReason "scripted"). Lab tools for them (nothing runs without
// ZM_DEV_PLAYEVT / ZM_DEV_CSAUTOA / the live tuning file ZM_DEV_LANTERN_FILE):
//   ZM_DEV_PLAYEVT=name  orders TP's event 'name' (room / stage event list) a
//                        second after he runs
//   CSEVT=name,n         (tuning file) orders it again whenever n changes
//   ZM_DEV_CSAUTOA=n     a pressed A every n frames during events (messages go
//                        on by themselves) and a "cs: TP demo bck" trace of TP
//                        Link's demo animations (timings for recordings)
// Included in player_unit.cc inside namespace ww, after boss_demos.inc.
namespace {
// The event the lab orders (empty: none).
char s_ct_evt[48] = {};
// The order number of the CSEVT line (s_ct_evt_n) and the last one ordered
// (s_ct_evt_done); the event is ordered again when they differ.
int s_ct_evt_n = -1, s_ct_evt_done = -1;
}  // namespace

// Reads the CSEVT line of the tuning file on every 15th call into s_ct_evt and
// s_ct_evt_n.
void ZmCsRead() {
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
      std::snprintf(s_ct_evt, sizeof(s_ct_evt), "%s", nm);
      s_ct_evt_n = o;
    }
  }
  std::fclose(f);
}

// lab: ZM_DEV_CSAUTOA=frames - in TP's events a pressed A every that many
// frames (messages go on by themselves, no input to the window)
void ZmCsAutoa() {
  static const int kEvery = [] {
    const char* v = std::getenv("ZM_DEV_CSAUTOA");
    return v ? std::atoi(v) : 0;
  }();
  static int s_n = 0;
  // (both labs: TP Link's demo bck changes, for timing recordings)
  static int s_tp_idx = -1;
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (kEvery > 0 && a != nullptr && a->mProcID == ::daAlink_c::PROC_TOOL_DEMO) {
    const int idx = a->mUnderAnmHeap[0].getIdx();
    if (idx != s_tp_idx) {
      ::zm::Dev(
          "cs: TP demo bck {:#x} sword {} swordDraw {} blade {} shield {} hidden {}",
          idx, a->mEquipItem == 0x103 ? 1 : 0, a->checkSwordDraw() ? 1 : 0,
          a->checkNoResetFlg3(::daPy_py_c::FLG3_UNK_80000000) ? 0 : 1,
          a->checkShieldDraw() ? 1 : 0,
          a->checkNoResetFlg0(::daPy_py_c::FLG0_PLAYER_NO_DRAW) ? 1 : 0);
      s_tp_idx = idx;
    }
  } else {
    s_tp_idx = -1;
  }
  if (kEvery <= 0 || !::dComIfGp_event_runCheck() || (++s_n % kEvery) != 0) {
    return;
  }
  interface_of_controller_pad& pad = mDoCPd_c::getCpadInfo(PAD_1);
  pad.mPressedButtonFlags |= PAD_BUTTON_A;
  pad.mButtonFlags |= PAD_BUTTON_A;
}

// lab (WwLabSetup, Link controllable): ZM_DEV_PLAYEVT=name starts TP's event
// a second in; CSEVT replays
void ZmCsLab(::daAlink_c* alink) {
  ZmCsRead();
  static const char* s_env = std::getenv("ZM_DEV_PLAYEVT");
  static int s_wait = 0;
  static bool s_env_done = false;
  if (s_env != nullptr && !s_env_done && s_ct_evt[0] == 0) {
    std::snprintf(s_ct_evt, sizeof(s_ct_evt), "%s", s_env);
    s_ct_evt_n = 0;
    s_env_done = true;
  }
  if (s_ct_evt[0] == 0 || s_ct_evt_n == s_ct_evt_done || ++s_wait < 30 ||
      ::dComIfGp_event_runCheck()) {
    return;
  }
  const s16 idx =
      ::dComIfGp_getEventManager().getEventIdx(alink, s_ct_evt, 0xFF);
  const s32 r = ::fopAcM_orderOtherEvent(alink, s_ct_evt, 0xFFFF, 1, 0);
  ::zm::Dev("cs lab: order event {} (idx {}) -> {}", s_ct_evt,
            static_cast<int>(idx), static_cast<int>(r));
  s_ct_evt_done = s_ct_evt_n;
  s_wait = 0;
}
