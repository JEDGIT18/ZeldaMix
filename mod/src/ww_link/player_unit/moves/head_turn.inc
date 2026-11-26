// His head turn toward the one he talks to (user 2026-10-22: like TP Link turns
// his head to Midna and every NPC, eyes following). TP Link keeps running the
// event and his own look (daAlink_c::setNeckAngle: getNeckAimPos - the talk
// partner's eyes, Midna's for her and her tags, whoever speaks in a group talk
// - within checkAttentionPosAngle; FLG1_UNK_4 when his head takes it; the point
// kept in mMidnaAtnPos, or his own eyePos for Midna). WW Link's own look
// (setNeckAngle: head joint turn m3564 + eye scroll, mode flag 0x80) aims at
// the same point, with TP's sideways limit (ZmNeckMaxH). Item gets keep
// their own look.
// Included last in player_tu.cc's namespace ww; ww_midnacall.inc is included
// at its end.

namespace {
// he looks at TP's look target (mode flag 0x80 ours)
bool s_zm_head_talk = false;
}  // namespace

// Before his frame in TP's event (ZmPuppetFrame: g_zm_puppet_look is what
// setNeckAngle aims at)
void ZmHeadturnTalk(daPy_lk_c* b, ::daAlink_c* tp, int proc) {
  cXyz at;
  bool on = false;
  fopAc_ac_c* partner = ::fopAcM_getTalkEventPartner(tp);
  if (partner != nullptr && proc != ::daAlink_c::PROC_GET_ITEM &&
      !ZmShadeGiftOn() && tp->checkNoResetFlg1(::daPy_py_c::FLG1_UNK_4)) {
    on = true;
    fopAc_ac_c* midna = static_cast<fopAc_ac_c*>(::daPy_py_c::getMidnaActor());
    const cXyz& a = tp->mMidnaAtnPos;
    if (!tp->checkMidnaAtnPos()) {
      at = partner->eyePos;  // (TP keeps no point for a few: their eyes)
    } else if (a.x == tp->eyePos.x && a.y == tp->eyePos.y &&
               a.z == tp->eyePos.z && midna != nullptr) {
      at = midna->eyePos;  // Midna
    } else {
      at = a;
    }
  }
  if (on) {
    g_zm_puppet_look = at;
    g_zm_puppet_look_on = true;
    b->onModeFlg(daPy_lk_c::ModeFlg_00000080);
  } else if (s_zm_head_talk) {
    g_zm_puppet_look_on = false;
    b->offModeFlg(daPy_lk_c::ModeFlg_00000080);
  }
  s_zm_head_talk = on;
}

// Lab (WwLabSetup, every frame): TP's Midna call (daAlink_c Z:
// fopAcM_orderTalkEvent(Link, Midna)) on order - ZM_DEV_MIDNACALL=s seconds
// after he runs, or a changed MIDNACALL=n line of the live tuning file
// (ZM_DEV_LANTERN_FILE). Midna must be with him (riding). A changed
// TALKTO=profile,n[,angle] line puts him 120 in front of the nearest actor of
// that profile (turned by angle degrees around it) and orders a talk.
void ZmHeadturnLab(::daAlink_c* alink, daPy_lk_c* body) {
  static const char* s_env = std::getenv("ZM_DEV_MIDNACALL");
  static const char* s_file = std::getenv("ZM_DEV_LANTERN_FILE");
  static int s_frames = 0, s_line = 0;
  static bool s_env_done = false;
  bool order = false;
  // TALKTO=profile,n[,angle]: a talk with the nearest of that profile
  static int s_talk_line = 0, s_talk_angle = 0;
  int talk_to = 0;
  ++s_frames;
  if (s_env != nullptr && !s_env_done &&
      s_frames >= static_cast<int>(std::atof(s_env) * 30.0f)) {
    s_env_done = true;
    order = true;
  }
  if (s_file != nullptr && (s_frames % 30) == 0) {
    if (FILE* f = std::fopen(s_file, "r")) {
      char line[160];
      while (std::fgets(line, sizeof(line), f)) {
        if (!std::strncmp(line, "MIDNACALL=", 10)) {
          const int n = std::atoi(line + 10);
          if (n != s_line) {
            order = s_line != 0 || n != 0;
          }
          s_line = n;
        } else if (!std::strncmp(line, "TALKTO=", 7)) {
          int prof = 0, n = 0, angle = 0;
          if (std::sscanf(line + 7, "%i,%i,%i", &prof, &n, &angle) >= 2 &&
              n != s_talk_line) {
            s_talk_angle = angle;
            if (s_talk_line != 0 || n != 0) {
              talk_to = prof;
            }
            s_talk_line = n;
          }
        }
      }
      std::fclose(f);
    }
  }
  // TALKTO: put in front of the nearest one of that profile (120 out along its
  // facing, turned by the line's angle: 90 = at its left side), then the talk a
  // few frames later
  static fpc_ProcID s_talk_id = fpcM_ERROR_PROCESS_ID_e;
  static int s_talk_wait = 0;
  static int s_pend_talk = 0;  // (kept until no event runs)
  if (talk_to != 0) {
    s_pend_talk = talk_to;
  }
  talk_to = ::dComIfGp_event_runCheck() ? 0 : s_pend_talk;
  if (talk_to != 0) {
    s_pend_talk = 0;
    struct Find {
      s16 name;
      cXyz from;
      fopAc_ac_c* best;
      f32 d;
    } find{static_cast<s16>(talk_to), alink->current.pos, nullptr, 0.0f};
    ::fopAcIt_Judge(
        [](void* ac, void* data) -> void* {
          Find* f = reinterpret_cast<Find*>(data);
          fopAc_ac_c* a = reinterpret_cast<fopAc_ac_c*>(ac);
          const f32 d = a->current.pos.abs2(f->from);
          if (fopAcM_GetName(a) == f->name &&
              (f->best == nullptr || d < f->d)) {
            f->best = a, f->d = d;
          }
          return nullptr;
        },
        &find);
    if (find.best != nullptr) {
      const s16 ang = static_cast<s16>(
          find.best->shape_angle.y + static_cast<s16>(s_talk_angle * 182.044f));
      cXyz p(find.best->current.pos.x + 120.0f * cM_ssin(ang),
             find.best->current.pos.y + 20.0f,
             find.best->current.pos.z + 120.0f * cM_scos(ang));
      alink->current.pos = alink->old.pos = p;
      // (TP Link lab)
      alink->shape_angle.y = alink->current.angle.y =
          static_cast<s16>(ang + 0x8000);
      if (body != nullptr) {
        body->current.pos = body->old.pos = p;
        body->mAcch.m_gnd.ClearPi();
        body->mAcch.ClrGroundHit();
        body->mAcch.m_ground_h = -G_CM3D_F_INF;
        body->shape_angle.y = body->current.angle.y =
            static_cast<s16>(ang + 0x8000);
      }
      s_talk_id = fopAcM_GetID(find.best);
      s_talk_wait = 20;
    }
    ::zm::Dev("headturn lab: put by {:#x} ({}), angle {}", talk_to,
              find.best != nullptr ? 1 : 0, s_talk_angle);
  }
  if (s_talk_id != fpcM_ERROR_PROCESS_ID_e && --s_talk_wait <= 0 &&
      !::dComIfGp_event_runCheck()) {
    fopAc_ac_c* npc = ::fopAcM_SearchByID(s_talk_id);
    const s32 r =
        npc != nullptr ? ::fopAcM_orderTalkEvent(alink, npc, 0, 0) : -1;
    ::zm::Dev("headturn lab: talk to it -> {}", static_cast<int>(r));
    s_talk_id = fpcM_ERROR_PROCESS_ID_e;
  }
  if (!order || ::dComIfGp_event_runCheck()) {
    return;
  }
  fopAc_ac_c* midna = static_cast<fopAc_ac_c*>(::daPy_py_c::getMidnaActor());
  const s32 r =
      midna != nullptr ? ::fopAcM_orderTalkEvent(alink, midna, 0, 0) : -1;
  ::zm::Dev("headturn lab: Midna call -> {} (Midna {})", static_cast<int>(r),
            midna != nullptr ? 1 : 0);
}

// setNeckAngle (port rule): his sideways look limit - TP's (mBasic
// mHeadMaxTurnHorizontal) while he looks at his talk partner, WW's otherwise
s16 ZmNeckMaxH(daPy_lk_c* b, s16 ww) {
  return (s_zm_head_talk && b->mCurProc == daPy_lk_c::daPyProc_ZM_PUPPET_e)
             ? static_cast<s16>(::daAlinkHIO_basic_c0::m.mHeadMaxTurnHorizontal)
             : ww;
}

// TP's Z: Midna call as WW Link
#include "ww_link/player_unit/tp_world/midna_call.inc"
