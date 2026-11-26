// TP's Deku Baba catch drawn on WW Link (tp_player_hooks.cc hand-off
// "dkcaught"; main D59 pose LINK_MOGAKI, D65 lift). TP's Baba closes its mouth
// on TP Link's middle: his chest, arms and head stick out above the jaws. WW
// Link is half as tall, so the same mouth swallowed his whole upper body. While
// caught he is drawn LIFTED so the mouth holds him at the waist: a draw-only
// offset (m3608, added to his model's base matrix in setWorldMatrix - his
// position and the Baba's stay TP's), the mouth's height taken from the
// catcher's head (its eyePos, set from the head joint every frame, so it
// follows the Baba's sway), eased in over the first frames of the catch and out
// over TP's roll-out. Lab tuning line DKLIFT=waist[,ease]
// (ZM_DEV_LANTERN_FILE). Included in player_unit.cc inside namespace ww.
namespace {
// The lift drawn now (his m3608), eased toward its target every frame.
f32 s_dk_lift = 0.0f;
// the mouth this far over his feet: chest, arms and head out above the jaws
// (tuned by eye, DKLIFT)
f32 s_dk_waist = 40.0f;
f32 s_dk_ease = 0.2f;  // share of the way per frame
}  // namespace

void ZmPuppetDkcaughtPlace(daPy_lk_c* b, ::daAlink_c* tp) {
  // (lab tuning)
  if (const char* f = std::getenv("ZM_DEV_LANTERN_FILE"); f != nullptr) {
    static int s_tick = 0;
    if ((s_tick++ % 30) == 0) {
      if (FILE* fp = std::fopen(f, "r")) {
        char line[96];
        while (std::fgets(line, sizeof(line), fp)) {
          std::sscanf(line, "DKLIFT=%f,%f", &s_dk_waist, &s_dk_ease);
        }
        std::fclose(fp);
      }
    }
  }
  f32 target = 0.0f;
  if (tp->mProcID == ::daAlink_c::PROC_DK_CAUGHT) {
    if (const fopAc_ac_c* dk = fopAcM_SearchByID(tp->field_0x28f8)) {
      // the mouth (its head) over his feet, less his waist: how far up he must
      // be drawn (never down)
      target = std::max(0.0f, (dk->eyePos.y - tp->current.pos.y) - s_dk_waist);
    }
  }
  // (not his: other puppets' m3608 - a swim bob - untouched)
  if (target == 0.0f && s_dk_lift == 0.0f) {
    return;
  }
  const f32 before = s_dk_lift;
  s_dk_lift += (target - s_dk_lift) * s_dk_ease;
  if (std::abs(s_dk_lift) < 0.05f) {
    s_dk_lift = 0.0f;
  }
  b->m3608 = s_dk_lift;
  static f32 s_last_target = -1.0f;
  // dev: the lift's target / its end
  if (std::abs(target - s_last_target) > 2.0f ||
      (before != 0.0f && s_dk_lift == 0.0f)) {
    ::zm::Dev(
        "dkcaught: drawn {:.0f} up, target {:.0f} (mouth {:.0f} over his feet, TP proc {:#x})",
        s_dk_lift, target, target > 0.0f ? target + s_dk_waist : 0.0f,
        static_cast<int>(tp->mProcID));
    s_last_target = target;
  }
}
