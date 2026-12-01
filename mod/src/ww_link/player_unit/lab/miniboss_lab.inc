// Lab tools for the miniboss fight tests (agent MINI; lab only: nothing here
// runs without ZM_DEV_MINIFILE). Called at the top of Link's frame
// (tp_player_hooks.cc), for WW Link and for TP's own Link (ZM_DEV_TPLINK)
// alike. Included at the end of player_unit.cc, at file scope (the file opens
// namespace zm itself). ZM_DEV_MINIFILE=<file>: a command file re-read whenever
// it changes (every 3 frames); its lines:
//   POS=x,y,z[,yawDeg]        put him there (once per change of the line; TP
//                             Link too)
//   FACE=@prof,n | x,y,z      turn him to face that actor (n-th of profile
//                             prof, hex; -1 = nearest) / point, once
//   STEER=x,y,z[,near[,roll]] | STEER=@prof,n[,near[,roll]] |
//                             STEER=mkpillar[,near[,roll]] walk him there with
//                             the main stick (camera-relative, as a player's);
//                             `roll` > 0: A once (his roll while running) when
//                             that close, then the steering is over; mkpillar =
//                             the pillar Ook stands on (e_mk hasira), dttongue
//                             = the Deku Toad's tongue; `roll` < 0: attack -
//                             within `near` he faces it and B is pressed every
//                             12 frames (roll -N: every N frames), never over
//                             (until the line changes)
//   STEER=away@prof,n,dist    keep `dist` away from that actor (walks off while
//                             closer, sideways round walls)
//   STEER=behind@prof,n,dist,near,every   round to its back (`dist` behind it;
//                                         by its side while he is in front) and
//                                         slash
//                             its attention point from there (as the attack
//                             above)
//   HP=@prof,n,value          set that actor's health (lab: skip a phase's
//                             health)
//   ROLLEVERY=N               while STEER walks him (and he is not near yet): A
//                             every N frames (rolls all the way)
//   DTDODGE                   the Deku Toad's jumps: stand while it is up, run
//                             off when it picks its spot (below)
//   MAXLIFE=n                 hearts, refilled at 4 or fewer (lab: the King's
//                             axe takes 3 hearts, a lab save has 3)
//   LIST=prof                 trace every actor of that profile once per change
//   TRACE=prof[,frames]       trace that actor's pos / health every `frames`
//                             (default 15)
// And always (with the file set): each TP miniboss / boss in the scene - its
// own fight counters as the Hero's Charm's table reads them
// (ww_link/ww_items/heros_charm_boss_bar.cc) - traced on each change ("mini:
// ..."), and his roll-crash flags.
namespace zm {
namespace minilab {
// The command file's lines: the text after each key, the numbers read.
struct Cmd {
  char pos[96] = {}, face[64] = {}, list[32] = {}, hp[48] = {}, steer[64] = {};
  // DTDODGE: the Deku Toad's jump - keep running round, sidestep its landing (a
  // player's dodge)
  bool dt_dodge = false;
  int trace_prof = 0, trace_every = 15, roll_every = 0, max_life = 0;
};
// The command file as last read.
Cmd g_cmd;

// Returns the `n`-th actor of profile `prof` (`n` < 0: the one nearest to
// `from`), or null. For Phantom Zant only he counts.
::fopAc_ac_c* FindActor(int prof, int n, const cXyz& from) {
  struct F {
    int prof, n, i;
    const cXyz* from;
    f32 best;
    ::fopAc_ac_c* a;
  } f{prof, n, 0, &from, 1.0e30f, nullptr};
  ::fopAcIt_Judge(
      [](void* ac, void* d) -> void* {
        F* f = reinterpret_cast<F*>(d);
        ::fopAc_ac_c* a = reinterpret_cast<::fopAc_ac_c*>(ac);
        if (a == nullptr || !fopAcM_IsActor(a) ||
            fopAcM_GetName(a) != f->prof) {
          return nullptr;
        }
        // (Phantom Zant himself, not his portals, points and shots)
        if (f->prof == ::fpcNm_E_PZ_e) {
          CharmBoss info;
          if (!CharmBossInfo(a, &info)) {
            return nullptr;
          }
        }
        if (f->n < 0) {
          const f32 dd = (a->current.pos - *f->from).abs();
          if (dd < f->best) {
            f->best = dd, f->a = a;
          }
        } else if (f->i++ == f->n) {
          f->a = a;
        }
        return nullptr;
      },
      &f);
  return f.a;
}

// Traces actor `a` (not null) under the label `what`.
void TraceActor(const char* what, ::fopAc_ac_c* a) {
  ::zm::Dev(
      "minilab: {} {:#x} id {} at ({:.0f}, {:.0f}, {:.0f}) angle {:#x} health {} room {}",
      what, static_cast<int>(fopAcM_GetName(a)),
      static_cast<int>(fopAcM_GetID(a)), a->current.pos.x, a->current.pos.y,
      a->current.pos.z, static_cast<int>(static_cast<u16>(a->shape_angle.y)),
      static_cast<int>(a->health), static_cast<int>(fopAcM_GetRoomNo(a)));
}

// Reads the command file into g_cmd; a line not in the file gets Cmd's
// default. g_cmd stays as it was if the file cannot be opened.
void ReadLabFile(const char* path) {
  FILE* f = std::fopen(path, "r");
  if (f == nullptr) {
    return;
  }
  Cmd c;
  char line[160];
  while (std::fgets(line, sizeof(line), f)) {
    line[std::strcspn(line, "\r\n")] = 0;
    if (std::strncmp(line, "POS=", 4) == 0) {
      std::snprintf(c.pos, sizeof(c.pos), "%s", line + 4);
    } else if (std::strncmp(line, "FACE=", 5) == 0) {
      std::snprintf(c.face, sizeof(c.face), "%s", line + 5);
    } else if (std::strncmp(line, "LIST=", 5) == 0) {
      std::snprintf(c.list, sizeof(c.list), "%s", line + 5);
    } else if (std::strncmp(line, "HP=", 3) == 0) {
      std::snprintf(c.hp, sizeof(c.hp), "%s", line + 3);
    } else if (std::strncmp(line, "STEER=", 6) == 0) {
      std::snprintf(c.steer, sizeof(c.steer), "%s", line + 6);
    } else if (std::strncmp(line, "MAXLIFE=", 8) == 0) {
      c.max_life = std::atoi(line + 8);
    } else if (std::strncmp(line, "ROLLEVERY=", 10) == 0) {
      c.roll_every = std::atoi(line + 10);
    } else if (std::strncmp(line, "DTDODGE", 7) == 0) {
      c.dt_dodge = true;
    } else if (std::strncmp(line, "TRACE=", 6) == 0) {
      std::sscanf(line + 6, "%x,%d", &c.trace_prof, &c.trace_every);
      if (c.trace_every <= 0) {
        c.trace_every = 15;
      }
    }
  }
  std::fclose(f);
  g_cmd = c;
}

// each TP boss / miniboss in the scene: its own fight counters
// (ww_link/ww_items/heros_charm_boss_bar.cc), traced on every change
void ProgressTrace() {
  struct Seen {
    u32 id;
    char src[96];
  };
  static Seen s_seen[8];
  ::fopAcIt_Judge(
      [](void* ac, void*) -> void* {
        ::fopAc_ac_c* a = reinterpret_cast<::fopAc_ac_c*>(ac);
        if (a == nullptr || !fopAcM_IsActor(a) ||
            CharmBossRank(fopAcM_GetName(a)) < 0) {
          return nullptr;
        }
        CharmBoss info;
        if (!CharmBossInfo(a, &info)) {
          return nullptr;
        }
        const u32 id = fopAcM_GetID(a);
        Seen* slot = nullptr;
        for (Seen& e : s_seen) {
          if (e.id == id) {
            slot = &e;
          }
        }
        for (Seen& e : s_seen) {
          if (slot == nullptr && e.id == 0) {
            slot = &e;
          }
        }
        if (slot == nullptr) {
          slot = &s_seen[0];
        }
        if (slot->id != id || std::strcmp(slot->src, info.src) != 0) {
          ::zm::Dev(
              "mini: {:#x} id {} {} fill {:.2f} begun {} beaten {} at ({:.0f}, {:.0f}, {:.0f})",
              static_cast<int>(fopAcM_GetName(a)), id, info.src, info.fill,
              static_cast<int>(info.begun), static_cast<int>(info.beaten),
              a->current.pos.x, a->current.pos.y, a->current.pos.z);
          slot->id = id;
          std::snprintf(slot->src, sizeof(slot->src), "%s", info.src);
        }
        return nullptr;
      },
      nullptr);
}

// the Darknut's action pair (its answers to Link's moves,
// d_a_b_tn.cpp:3180-3300), on change
void TnTrace(const cXyz& me) {
  static int s_last = -1;
  ::fopAc_ac_c* a = FindActor(::fpcNm_B_TN_e, -1, me);
  if (a == nullptr) {
    return;
  }
  daB_TN_c* b = static_cast<daB_TN_c*>(a);
  const int key = b->mActionMode1 << 8 | b->mActionMode2;
  if (key == s_last) {
    return;
  }
  s_last = key;
  ::daAlink_c* al = ::daAlink_getAlinkActorClass();
  ::zm::Dev(
      "tn: act {} sub {} (Link at {:.0f}, his proc {:#x}, cut type {}, cut count {}, roll {}, jump {}, charge {}, guard {})",
      b->mActionMode1, b->mActionMode2, (a->current.pos - me).abs(),
      static_cast<int>(al->mProcID), static_cast<int>(al->getCutType()),
      static_cast<int>(al->getCutCount()),
      static_cast<int>(al->checkFrontRoll()),
      static_cast<int>(al->checkCutJumpMode()),
      static_cast<int>(al->checkCutCharge()),
      static_cast<int>(al->checkPlayerGuard()));
}
}  // namespace minilab

// At the top of Link's frame: the traces, then the command file's lines on him
// (WW Link, or TP's own Link `alink` when TP plays). Does nothing without
// ZM_DEV_MINIFILE.
void WwMiniLab(::daAlink_c* alink) {
  using minilab::FindActor;
  using minilab::g_cmd;
  using minilab::ProgressTrace;
  using minilab::ReadLabFile;
  using minilab::TnTrace;
  using minilab::TraceActor;
  static const char* s_path = std::getenv("ZM_DEV_MINIFILE");
  if (s_path == nullptr || alink == nullptr) {
    return;
  }
  ProgressTrace();
  TnTrace(alink->current.pos);
  static int s_poll = 0;
  static int64_t s_mtime = -1;
  // (every 3 frames: the driver scripts react through it)
  if ((s_poll++ % 3) == 0) {
    struct _stat64 st;
    const int64_t m = _stat64(s_path, &st) == 0
                          ? static_cast<int64_t>(st.st_mtime) * 1000 +
                                static_cast<int64_t>(st.st_size)
                          : -2;
    if (m != s_mtime) {
      s_mtime = m;
      ReadLabFile(s_path);
      ::zm::Dev(
          "minilab: file read (pos '{}' face '{}' steer '{}' list '{}' hp '{}' trace {:#x})",
          g_cmd.pos, g_cmd.face, g_cmd.steer, g_cmd.list, g_cmd.hp,
          g_cmd.trace_prof);
    }
  }
  // (null or stale while TP's own Link plays: only his daAlink then)
  ww::daPy_lk_c* b = g_body;
  static const bool kDevTpLinkOn = std::getenv("ZM_DEV_TPLINK") != nullptr;
  // (his wolf is TP's)
  const bool ww = !kDevTpLinkOn && b != nullptr && !alink->checkWolf();
  ::fopAc_ac_c* me = ww && b != nullptr ? static_cast<::fopAc_ac_c*>(b)
                                        : static_cast<::fopAc_ac_c*>(alink);
  auto set_yaw = [&](s16 y) {
    alink->shape_angle.y = alink->current.angle.y = y;
    if (ww && b != nullptr) {
      b->shape_angle.y = b->current.angle.y = y;
    }
  };
  static char s_pos[96] = {}, s_face[64] = {}, s_list[32] = {}, s_hp[48] = {},
              s_steer_done[64] = {};
  if (std::strcmp(g_cmd.pos, s_pos) != 0) {
    std::snprintf(s_pos, sizeof(s_pos), "%s", g_cmd.pos);
    cXyz p;
    f32 yaw = -1.0f;
    if (std::sscanf(g_cmd.pos, "%f,%f,%f,%f", &p.x, &p.y, &p.z, &yaw) >= 3) {
      alink->current.pos = alink->old.pos = p;
      if (ww && b != nullptr) {
        b->current.pos = b->old.pos = p;
      }
      if (yaw >= 0.0f) {
        set_yaw(static_cast<s16>(yaw * 182.044f));
      }
      ::zm::Dev("minilab: moved to ({:.0f}, {:.0f}, {:.0f}) yaw {:.0f}", p.x,
                p.y, p.z, yaw);
    }
  }
  if (std::strcmp(g_cmd.face, s_face) != 0) {
    std::snprintf(s_face, sizeof(s_face), "%s", g_cmd.face);
    int prof = 0, n = -1;
    cXyz fp;
    bool ok = false;
    if (g_cmd.face[0] == '@' &&
        std::sscanf(g_cmd.face + 1, "%x,%d", &prof, &n) >= 1) {
      if (::fopAc_ac_c* a = FindActor(prof, n, me->current.pos)) {
        fp = a->current.pos, ok = true;
      }
    } else {
      ok = std::sscanf(g_cmd.face, "%f,%f,%f", &fp.x, &fp.y, &fp.z) == 3;
    }
    if (ok) {
      set_yaw(cM_atan2s(fp.x - me->current.pos.x, fp.z - me->current.pos.z));
      ::zm::Dev("minilab: faced ({:.0f}, {:.0f}, {:.0f})", fp.x, fp.y, fp.z);
    }
  }
  if (std::strcmp(g_cmd.list, s_list) != 0) {
    std::snprintf(s_list, sizeof(s_list), "%s", g_cmd.list);
    int prof = 0;
    if (std::sscanf(g_cmd.list, "%x", &prof) == 1) {
      for (int i = 0; i < 32; ++i) {
        ::fopAc_ac_c* a = FindActor(prof, i, me->current.pos);
        if (a == nullptr) {
          break;
        }
        TraceActor("list", a);
      }
    }
  }
  if (std::strcmp(g_cmd.hp, s_hp) != 0) {
    std::snprintf(s_hp, sizeof(s_hp), "%s", g_cmd.hp);
    int prof = 0, n = -1, v = 0;
    if (g_cmd.hp[0] == '@' &&
        std::sscanf(g_cmd.hp + 1, "%x,%d,%d", &prof, &n, &v) == 3) {
      if (::fopAc_ac_c* a = FindActor(prof, n, me->current.pos)) {
        a->health = static_cast<s16>(v);
        TraceActor("health set", a);
      }
    }
  }
  static int s_max_life = 0;  // (stays: the driver scripts rewrite the file)
  if (g_cmd.max_life > 0) {
    s_max_life = g_cmd.max_life;
  }
  if (s_max_life > 0 &&
      (::dComIfGs_getMaxLife() != s_max_life * 5 ||
       (::dComIfGs_getLife() > 0 && ::dComIfGs_getLife() <= 16))) {
    ::zm::Dev("minilab: {} hearts (life {} -> {})", s_max_life,
              static_cast<int>(::dComIfGs_getLife()), s_max_life * 4);
    ::dComIfGs_setMaxLife(static_cast<u8>(s_max_life * 5));
    ::dComIfGs_setLife(static_cast<u16>(s_max_life * 4));
  }
  static int s_tf = 0;
  if (g_cmd.trace_prof != 0 && (++s_tf % g_cmd.trace_every) == 0) {
    for (int i = 0; i < 8; ++i) {
      ::fopAc_ac_c* a = FindActor(g_cmd.trace_prof, i, me->current.pos);
      if (a == nullptr) {
        break;
      }
      TraceActor("trace", a);
    }
  }
  // DTDODGE: while the Deku Toad is up in its jump (e_dt.cpp:1041 executeJump
  // modes 1-3) he stands; the frame it picks its landing spot (mode 4: his
  // place + 20 frames of his run - none, he stands) he runs off (away from the
  // middle, sideways near the wall) for 45 frames: it falls ~40 frames at 55 a
  // frame
  if (g_cmd.dt_dodge) {
    static int s_dodge = 0;  // frames of the sidestep left
    static s16 s_dodge_yaw = 0;
    camera_class* cam = ::dComIfGp_getCamera(::dComIfGp_getPlayerCameraID(0));
    ::fopAc_ac_c* t = FindActor(::fpcNm_E_DT_e, -1, me->current.pos);
    if (t != nullptr && cam != nullptr &&
        static_cast<::daE_DT_c*>(t)->mAction == 4) {
      const int mode = static_cast<::daE_DT_c*>(t)->mMode;
      // (from the middle to him)
      const s16 out = cM_atan2s(me->current.pos.x, me->current.pos.z);
      s16 yaw;
      if (mode == 4 && s_dodge == 0) {
        s_dodge = 45;
        const f32 r = std::sqrt(me->current.pos.x * me->current.pos.x +
                                me->current.pos.z * me->current.pos.z);
        // away from the middle (it lands facing home, its body reaching toward
        // the middle: e_dt.cpp:1135), sideways when the wall is close
        s_dodge_yaw = r > 1400.0f ? static_cast<s16>(out + 0x4000) : out;
        ::zm::Dev(
            "minilab: toad landing spot picked at ({:.0f}, {:.0f}) - run off (yaw {:#x}) from ({:.0f}, {:.0f})",
            t->current.pos.x, t->current.pos.z,
            static_cast<int>(static_cast<u16>(s_dodge_yaw)), me->current.pos.x,
            me->current.pos.z);
      }
      // (dev: its body spheres - what presses him - against his place)
      if (mode >= 5) {
        ::daE_DT_c* dt = static_cast<::daE_DT_c*>(t);
        const cXyz& c0 = *dt->mBodyCcSph[0].GetCP();
        const cXyz& c1 = *dt->mBodyCcSph[1].GetCP();
        ::zm::Dev(
            "minilab: toad mode {} y {:.0f} sph0 ({:.0f}, {:.0f}, {:.0f}) r {:.0f} sph1 ({:.0f}, {:.0f}, {:.0f}) r {:.0f} | him ({:.0f}, {:.0f}, {:.0f})",
            mode, t->current.pos.y, c0.x, c0.y, c0.z, dt->mBodyCcSph[0].GetR(),
            c1.x, c1.y, c1.z, dt->mBodyCcSph[1].GetR(), me->current.pos.x,
            me->current.pos.y, me->current.pos.z);
      }
      interface_of_controller_pad& pad0 = ::mDoCPd_c::getCpadInfo(PAD_1);
      if (s_dodge > 0) {
        --s_dodge;
        yaw = s_dodge_yaw;
      } else {  // (up there: he stands, so it picks his own spot - no lead)
        pad0.mMainStickPosX = pad0.mMainStickPosY = pad0.mMainStickValue = 0.0f;
        return;
      }
      interface_of_controller_pad& pad = ::mDoCPd_c::getCpadInfo(PAD_1);
      const s16 a =
          static_cast<s16>(0x8000 + (yaw - ::dCam_getControledAngleY(cam)));
      pad.mMainStickPosX = cM_ssin(a);
      pad.mMainStickPosY = -cM_scos(a);
      pad.mMainStickValue = 1.0f;
      pad.mMainStickAngle =
          static_cast<s16>(cM_atan2s(pad.mMainStickPosX, -pad.mMainStickPosY));
      return;
    }
    s_dodge = 0;
  }
  // the steering: the main stick a player would push, from TP's camera, toward
  // the target; A once at `roll`
  if (g_cmd.steer[0] != 0 && std::strcmp(s_steer_done, g_cmd.steer) != 0) {
    cXyz t;
    f32 near_d = 40.0f, roll = 0.0f;
    bool ok = false;
    int prof = 0, n = -1;
    if (std::strncmp(g_cmd.steer, "mkpillar", 8) == 0) {
      std::sscanf(g_cmd.steer + 8, ",%f,%f", &near_d, &roll);
      if (::fopAc_ac_c* a = FindActor(::fpcNm_E_MK_e, -1, me->current.pos)) {
        ::fopAc_ac_c* p = reinterpret_cast<::e_mk_class*>(a)->hasira;
        if (p != nullptr) {
          t = p->current.pos, ok = true;
        }
      }
    } else if (std::strncmp(g_cmd.steer, "dttongue", 8) == 0) {
      // the Deku Toad's tongue (its weak point while down)
      std::sscanf(g_cmd.steer + 8, ",%f,%f", &near_d, &roll);
      if (::fopAc_ac_c* a = FindActor(::fpcNm_E_DT_e, -1, me->current.pos)) {
        // (down: its eye point is the tongue tip, e_dt.cpp:2272 mEyePosMode 1)
        t = a->eyePos, ok = true;
        // its body between him and the tongue (he came down behind it): round
        // it, 750 out on his side
        const cXyz& c = a->current.pos;
        const f32 bx = c.x - me->current.pos.x, bz = c.z - me->current.pos.z,
                  bd = std::sqrt(bx * bx + bz * bz);
        const f32 tx = t.x - me->current.pos.x, tz = t.z - me->current.pos.z,
                  td = std::sqrt(tx * tx + tz * tz);
        if (bd < 900.0f && td > bd && bd > 1.0f && td > 1.0f &&
            (bx * tx + bz * tz) / (bd * td) > 0.5f) {
          f32 px = -bz / bd, pz = bx / bd;  // (perpendicular to him -> body)
          if (px * -bx + pz * -bz < 0.0f && (tx * px + tz * pz) < 0.0f) {
            px = -px, pz = -pz;
          }
          t.set(c.x + px * 750.0f, t.y, c.z + pz * 750.0f);
        }
      }
    } else if (std::strncmp(g_cmd.steer, "away@", 5) == 0) {
      f32 keep = 600.0f;
      std::sscanf(g_cmd.steer + 5, "%x,%d,%f", &prof, &n, &keep);
      if (::fopAc_ac_c* a = FindActor(prof, n, me->current.pos)) {
        const f32 ax = me->current.pos.x - a->current.pos.x,
                  az = me->current.pos.z - a->current.pos.z;
        const f32 ad = std::sqrt(ax * ax + az * az);
        if (ad < keep && ad > 1.0f) {
          t.set(me->current.pos.x + ax / ad * 400.0f, me->current.pos.y,
                me->current.pos.z + az / ad * 400.0f),
              ok = true;
          near_d = 0.0f, roll = 0.0f;
        }
      }
    } else if (std::strncmp(g_cmd.steer, "behind@", 7) == 0) {
      f32 back = 150.0f, every = 5.0f;
      std::sscanf(g_cmd.steer + 7, "%x,%d,%f,%f,%f", &prof, &n, &back, &near_d,
                  &every);
      if (::fopAc_ac_c* a = FindActor(prof, n, me->current.pos)) {
        const s16 ya = a->shape_angle.y;
        const s16 at =
            static_cast<s16>(cM_atan2s(me->current.pos.x - a->current.pos.x,
                                       me->current.pos.z - a->current.pos.z) -
                             ya);
        if (std::abs(static_cast<int>(at)) > 0x5800) {  // (behind it: at it)
          t = a->eyePos, ok = true, roll = -every;
        } else {  // round it, on his side, `back` + 130 out
          const s16 to = static_cast<s16>(
              ya +
              (at >= 0 ? 1 : -1) *
                  std::min(std::abs(static_cast<int>(at)) + 0x2800, 0x7fff));
          t.set(a->current.pos.x + cM_ssin(to) * (back + 130.0f),
                a->current.pos.y,
                a->current.pos.z + cM_scos(to) * (back + 130.0f));
          ok = true, near_d = 0.0f, roll = 0.0f;
        }
      }
    } else if (g_cmd.steer[0] == '@') {
      // (attack: its attention point)
      if (std::sscanf(g_cmd.steer + 1, "%x,%d,%f,%f", &prof, &n, &near_d,
                      &roll) >= 1) {
        if (::fopAc_ac_c* a = FindActor(prof, n, me->current.pos)) {
          t = roll < 0.0f ? a->eyePos : a->current.pos, ok = true;
        }
      }
    } else {
      ok = std::sscanf(g_cmd.steer, "%f,%f,%f,%f,%f", &t.x, &t.y, &t.z, &near_d,
                       &roll) >= 3;
    }
    camera_class* cam = ::dComIfGp_getCamera(::dComIfGp_getPlayerCameraID(0));
    if (ok && cam != nullptr) {
      const f32 dx = t.x - me->current.pos.x, dz = t.z - me->current.pos.z,
                d = std::sqrt(dx * dx + dz * dz);
      interface_of_controller_pad& pad = ::mDoCPd_c::getCpadInfo(PAD_1);
      // (a combo goes on where he stands though the target flinches out of
      // `near`)
      static int s_stick = 0;
      // attack: face it, stick at rest, B every 12 frames (a player's slashes)
      if (roll < 0.0f &&
          (d <= near_d || (s_stick > 0 && d <= near_d + 160.0f))) {
        static int s_bf = 0;
        s_stick = d <= near_d ? 30 : s_stick - 1;
        const bool cutting = ww && b != nullptr &&
                             b->mCurProc >= ww::daPy_lk_c::daPyProc_CUT_A_e &&
                             b->mCurProc <= ww::daPy_lk_c::daPyProc_CUT_EB_e;
        // (WW turns his combo himself)
        if (!cutting) {
          set_yaw(cM_atan2s(dx, dz));
        }
        pad.mMainStickPosX = pad.mMainStickPosY = pad.mMainStickValue = 0.0f;
        // (roll -N: B every N frames - fast enough to chain WW's combo)
        const int every = roll <= -2.0f ? static_cast<int>(-roll) : 12;
        if ((s_bf++ % every) == 0) {
          pad.mButtonFlags |= PAD_BUTTON_B;
          pad.mPressedButtonFlags |= PAD_BUTTON_B;
          ::zm::Dev("minilab: attack B at {:.0f}", d);
        }
        return;
      }
      if (roll > 0.0f && d <= roll) {
        pad.mButtonFlags |= PAD_BUTTON_A;
        pad.mPressedButtonFlags |= PAD_BUTTON_A;
        std::snprintf(s_steer_done, sizeof(s_steer_done), "%s", g_cmd.steer);
        ::zm::Dev(
            "minilab: steer A (roll) at {:.0f} from ({:.0f}, {:.0f}, {:.0f}) speed {:.1f}",
            d, t.x, t.y, t.z, me->speedF);
      } else if (roll <= 0.0f && d <= near_d) {
        std::snprintf(s_steer_done, sizeof(s_steer_done), "%s", g_cmd.steer);
        ::zm::Dev("minilab: steer arrived ({:.0f}, {:.0f}, {:.0f}) at {:.0f}",
                  t.x, t.y, t.z, d);
      }
      if (std::strcmp(s_steer_done, g_cmd.steer) != 0 || roll > 0.0f) {
        // blocked (a pillar between): no progress for 15 frames -> 79 deg to
        // the side for 35 frames, as a player goes round
        static f32 s_best_d = 1.0e30f;
        static int s_stuck = 0, s_round = 0, s_tries = 0;
        static char s_line[64] = {};
        // (a new target: start afresh)
        if (std::strcmp(s_line, g_cmd.steer) != 0) {
          std::snprintf(s_line, sizeof(s_line), "%s", g_cmd.steer);
          s_best_d = 1.0e30f, s_stuck = s_round = s_tries = 0;
        }
        // (only a walk that gets nowhere)
        if (b != nullptr && ww &&
            b->mCurProc != ww::daPy_lk_c::daPyProc_MOVE_e) {
          s_stuck = 0;
        }
        if (d < s_best_d - 5.0f) {
          s_best_d = d, s_stuck = 0;
        } else if (++s_stuck > 15 && s_round == 0) {
          s_round = 35, s_stuck = 0, s_best_d = d, ++s_tries;
        }
        s16 side = 0;
        if (s_round > 0) {
          // (twice one way, then twice the other)
          side = (s_tries & 2) ? -0x3800 : 0x3800;
          if (--s_round == 0) {
            s_best_d = 1.0e30f;
          }
        }
        const s16 a =
            static_cast<s16>(0x8000 + (cM_atan2s(dx, dz) + side -
                                       ::dCam_getControledAngleY(cam)));
        const f32 m = (roll != 0.0f || d > 250.0f) ? 1.0f : 0.45f;
        pad.mMainStickPosX = m * cM_ssin(a);
        pad.mMainStickPosY = -m * cM_scos(a);
        pad.mMainStickValue = m;
        pad.mMainStickAngle = static_cast<s16>(
            cM_atan2s(pad.mMainStickPosX, -pad.mMainStickPosY));
        static int s_re = 0;
        if (g_cmd.roll_every > 0 && (++s_re % g_cmd.roll_every) == 0) {
          pad.mButtonFlags |= PAD_BUTTON_A;
          pad.mPressedButtonFlags |= PAD_BUTTON_A;
        }
        static int s_st = 0;
        if ((s_st++ % 30) == 0) {
          ::zm::Dev(
              "minilab: steering to ({:.0f}, {:.0f}, {:.0f}) at {:.0f} from ({:.0f}, {:.0f}) side {:#x}",
              t.x, t.y, t.z, d, me->current.pos.x, me->current.pos.z,
              static_cast<int>(static_cast<u16>(side)));
        }
      }
    }
  }
}
}  // namespace zm
