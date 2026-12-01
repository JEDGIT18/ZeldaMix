// Lab tools for the boss fight tests (agent BOSSES; lab only, nothing here runs
// without ZM_DEV_BOSSFILE). ZM_DEV_BOSSFILE=<file>: a command file re-read
// whenever it changes (every 10 frames); its lines:
//   AIM=x,y,z               while he aims an item (boomerang, hookshot, bow,
//                           clawshot hang) it points there,
//   AIM=@prof,n[,dy]        or at TP actor profile `prof` (hex) - n-th one
//                           found (-1 = nearest), dy above its eye
//   AIM=#Name,n[,dy]        (or by its process name, e.g. #E_mb)
//   AIM=a;b;c               several targets (up to 4) in turn, each for
//                           AIMSTEP=frames (default 20), the last kept
//   AIMLEAD=v               aim ahead of a moving actor by its own speed, for a
//                           shot flying v a frame (what a player leads by)
//   HOOKFIRE=range[,miny]   (with AIM=@prof) X held to aim, let go once the
//                           target is within range (and over miny): the moment
//                           a player lets go - the aim, the shot and what it
//                           hits are his own
//   HOOKSTAT                (with HOOKFIRE) only while the target takes the
//                           Clawshot (TP status 0x200000), and L held to lock
//                           it: HOOKSTAT=lock
//   DRBACK                  (Argorok phase 2, with AIM / HOOKFIRE lines) the
//                           aim's target a player would take: from the floor
//                           the nearest Peahat, from a Peahat the neighbour
//                           further round to his back, his back once it is open
//   AIM=off
//   POS=x,y,z[,yawDeg]      put him there (once per change of the line; TP Link
//                           too)
//   FACE=@prof,n            turn him to face that actor (once per change);
//                           FACE=x,y,z a point
//   STEER=x,y,z[,near] | STEER=@prof,n[,near[,front]] (front -1: its body,
//                           front <= -2: away from it to that distance) |
//                           STEER=chain,n[,near[,grabFrames]]: walk him there
//                           with the main stick (once per line; chain +
//                           grabFrames: keep following, R pressed when TP's
//                           chain prompt shows, held that long)
//   BOOTS=1|0               Iron Boots on / off (his boots button pressed until
//                           they are)
//   HP=@prof,n,value        set that actor's health (lab: skip a phase's
//                           health)
//   DSJUMP=dist             on a wall rail, A once Stallord's head is within
//                           dist and not behind him
//   DSHEADHP=n              Stallord's head (phase 2) health set once - lab,
//                           skip earlier sword rounds
//   FIGHT=prof,dist[,period[,actmask[,item]]] walk him to that actor (stick)
//   and, within dist, B every `period` frames - only
//                           while its action is in the hex mask (Zant / Beast
//                           Ganon; 0 = always); item 1: X there instead, 2:
//                           rolls (A) at it
//   FIGHTMODE=n             (with FIGHT at Zant) only while his mode is n
//   OBHANG                  TP's boss hang on Morpheel's fish at once (as his
//                           Clawshot's flight ends there), for its state
//   SPAWN=prof,param,dx,dy,dz   a TP actor of that profile (hex) made at his
//                               position + the offset, in his facing (once per
//                               line)
//   MOVEACT=prof,n,ax,ay,az,period that actor swings +-a round where it was
//   first seen, a sine of `period` frames (a moving target)
//   LIFE=n                  his life in quarter hearts, set once per line (0:
//                           his death)
//   HZITEM                  (with HZCUT) X instead of B (an empty bottle there)
//   HZCUT=dist              Puppet Zelda's light ball: B (a sword cut) once it
//                           is within dist of him and coming at him
//   DSHIT                   a spine break's effect (TP's damage action) without
//                           the hit - lab, to phase 2
//   DSSPINE=n               Stallord's spine already broken n times (lab: skip
//                           earlier spine hits)
//   MORPHP2                 Morpheel's core beaten (health 0 + TP's own end
//                           flag): straight to its fish phase
//   BALL                    the Ball and Chain kept out (its button pressed
//                           when put away)
//   BOWFIRE=range           (with AIM=@216) the bow's button held, let go once
//                           Beast Ganon charges (act 2 mode 3) within range:
//                           the moment a player lets go
//   HITS                    trace each new hit of his blade / spin colliders
//                           (target, type, power, its health)
//   SWORD=hex               TP's equipped sword set (28 Ordon, 29 Master, 3f
//                           Wooden, 49 Light: dItemNo)
//   FMCHAIN                 trace TP's chain ends near Link every 30 frames
//                           (Fyrus, chain switches)
//   LIST=prof               trace every actor of that profile (id, pos, eye,
//                           health) once per change
//   (TP Link's lab, ZM_DEV_TPLINK: POS, SPAWN, MOVEACT, HP, TRACE and the boss
//                           counters work for him too)
//   TRACE=prof[,frames]     trace that actor's pos / health every `frames`
//                           (default 15) frames
// The aim is what a player's stick would do (the action itself is his own: his
// item, TP's reactions); it only spares pad scripts the aiming by trial.
//
// Included in player_unit.cc inside namespace ww, after cannons.inc.
namespace zm_bosslab {
// The command file's settings (its lines: the top of this file); ReadLabFile
// fills a new one each time the file changes.
struct Cmd {
  // One AIM target: a point, or the n-th actor (-1: the nearest) of profile
  // `prof` or process name `name` (`act` set), aimed dy above its eye.
  struct Aim {
    bool act = false;
    cXyz pos;
    int prof = 0, n = -1;
    f32 dy = 0.0f;
    char name[16] = {};
  } aims[4];
  int n_aims = 0, aim_step = 20;
  f32 aim_lead = 0.0f, hook_fire = 0.0f, hook_min_y = -1.0e9f;
  bool aim_on = false;
  bool hook_stat = false, hook_lock = false, dr_back = false;
  char pos[96] = {}, face[64] = {}, list[32] = {}, trace[48] = {};
  int trace_prof = 0, trace_every = 15;
  bool fm_chain = false;
  // HP=@prof,n,value: set that actor's health (lab: skip a phase's health,
  // never its action)
  char hp[48] = {};
  // MORPHP2: Morpheel's core beaten (its health 0 + TP's own end flag,
  // b_ob.cpp:1006)
  bool morph_p2 = false;
  // DSSPINE=n: Stallord's spine already broken n times (lab: skip earlier
  // spine hits)
  int ds_spine = -1;
  // DSHIT: a spine break's effect without the hit (lab: to phase 2 when the
  // third break is proven)
  bool ds_hit = false;
  // DSHEADHP=n: Stallord's head (phase 2) health set once (lab: skip earlier
  // sword rounds)
  int ds_head_hp = -1;
  int hz_cut = 0;        // HZCUT=dist
  bool hits = false;     // HITS
  bool hz_item = false;  // HZITEM
  f32 bow_fire = 0.0f;   // BOWFIRE=range
  char spawn[64] = {}, life[16] = {}, move_act[64] = {};
  bool ob_hang = false;
  int fight_prof = 0, fight_period = 10;  // FIGHT
  f32 fight_dist = 0.0f;
  u32 fight_mask = 0, fight_item = 0;
  int fight_mode = -1;  // FIGHTMODE=n (Zant): only while his mode is n
  // DSJUMP=dist: on a rail, A (the spinner's jump) once Stallord's head is
  // within dist of him and ahead / inward
  int ds_jump = 0;
  // YOMODEL=n: Blizzeta already hit n times (mModelNo; lab: skip earlier ball
  // hits)
  int yo_model = -1;
  // IBHIT=s: a lab hit (WW's large damage) the first time the Ball and Chain is
  // in state s
  int ib_hit = -1;
  // GMHITS=n: Armogohma already hit n times by a statue (mHitCount; lab skip)
  int gm_hits = -1;
  // YOLAST=n: Blizzeta's last phase already hit n times (mLastPhaseDamage; lab
  // skip)
  int yo_last = -1;
  // BOOTS=1|0: Iron Boots wanted on / off (his item button pressed until they
  // are)
  int boots = -1;
  // BALL: the Ball and Chain kept out (his item button pressed whenever it is
  // put away)
  bool ball = false;
  // STEER: walk him (the pad's main stick, as a player would) to a point /
  // actor / TP chain end, stop within `near`
  int steer = 0;  // 0 off, 1 point, 2 actor, 3 chain end
  cXyz steer_pos;
  int steer_prof = 0, steer_n = -1;
  f32 steer_near = 40.0f;
  // chain: keep following; once TP's chain prompt shows, R pressed and held
  // this many frames
  int steer_grab = 0;
  // actor: come round to its eye's side first (eye + (eye - body) * this), then
  // to the eye
  f32 steer_front = 0.0f;
  char steer_line[64] = {};
};
// The settings in use.
Cmd g_cmd;
// The POS / FACE / LIST lines last applied (each acts once per change).
char g_last_pos[96] = {}, g_last_face[64] = {}, g_last_list[32] = {};

// FindActor's search state, for its fopAcIt_Judge callback.
struct Find {
  int prof, n, i;
  const char* name;
  const cXyz* from;
  f32 best;
  ::fopAc_ac_c* a;
};
// Returns the n-th actor of profile `prof` (of process name `name` when that is
// not null), or the one nearest to `from` when n < 0; nullptr if there is none.
::fopAc_ac_c* FindActor(int prof, int n, const cXyz& from,
                        const char* name = nullptr) {
  Find f{prof, n, 0, name, &from, 1.0e30f, nullptr};
  ::fopAcIt_Judge(
      [](void* ac, void* d) -> void* {
        Find* f = reinterpret_cast<Find*>(d);
        ::fopAc_ac_c* a = reinterpret_cast<::fopAc_ac_c*>(ac);
        if (a == nullptr || !fopAcM_IsActor(a)) {
          return nullptr;
        }
        if (f->name != nullptr) {
          const char* nm = ::fopAcM_getProcNameString(a);
          if (nm == nullptr || std::strcmp(nm, f->name) != 0) {
            return nullptr;
          }
        } else if (fopAcM_GetName(a) != f->prof) {
          return nullptr;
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

// Reads the command file `path` into g_cmd (nothing changes when it cannot be
// opened). GNDSCAN, SWITCH and SWORD lines act at once.
void ReadLabFile(const char* path) {
  FILE* f = std::fopen(path, "r");
  if (f == nullptr) {
    return;
  }
  Cmd c;
  char line[160];
  while (std::fgets(line, sizeof(line), f)) {
    line[std::strcspn(line, "\r\n")] = 0;
    if (std::strncmp(line, "AIM=", 4) == 0) {
      const char* v = line + 4;
      if (std::strcmp(v, "off") == 0) {
        continue;
      }
      char buf[160];
      std::snprintf(buf, sizeof(buf), "%s", v);
      for (char* t = std::strtok(buf, ";"); t != nullptr && c.n_aims < 4;
           t = std::strtok(nullptr, ";")) {
        Cmd::Aim& a = c.aims[c.n_aims];
        bool ok;
        if (t[0] == '@') {
          ok = (a.act =
                    std::sscanf(t + 1, "%x,%d,%f", &a.prof, &a.n, &a.dy) >= 1);
        } else if (t[0] == '#') {
          ok = (a.act = std::sscanf(t + 1, "%15[^,],%d,%f", a.name, &a.n,
                                    &a.dy) >= 1);
        } else {
          ok = std::sscanf(t, "%f,%f,%f", &a.pos.x, &a.pos.y, &a.pos.z) == 3;
        }
        if (ok) {
          ++c.n_aims;
        }
      }
      c.aim_on = c.n_aims > 0;
    } else if (std::strncmp(line, "AIMLEAD=", 8) == 0) {
      c.aim_lead = static_cast<f32>(std::atof(line + 8));
    } else if (std::strncmp(line, "HOOKFIRE=", 9) == 0) {
      std::sscanf(line + 9, "%f,%f", &c.hook_fire, &c.hook_min_y);
    } else if (std::strncmp(line, "DRBACK", 6) == 0) {
      c.dr_back = true;
    } else if (std::strncmp(line, "HOOKSTAT", 8) == 0) {
      c.hook_stat = true;
      c.hook_lock = std::strstr(line, "lock") != nullptr;
    } else if (std::strncmp(line, "AIMSTEP=", 8) == 0) {
      c.aim_step = std::max(1, std::atoi(line + 8));
    } else if (std::strncmp(line, "POS=", 4) == 0) {
      std::snprintf(c.pos, sizeof(c.pos), "%s", line + 4);
    } else if (std::strncmp(line, "FACE=", 5) == 0) {
      std::snprintf(c.face, sizeof(c.face), "%s", line + 5);
    } else if (std::strncmp(line, "LIST=", 5) == 0) {
      std::snprintf(c.list, sizeof(c.list), "%s", line + 5);
    } else if (std::strncmp(line, "GNDSCAN=", 8) == 0) {
      // GNDSCAN=x0,z0,x1,z1,n,ytop: the floor height at n points on that line,
      // looked down from ytop (finds ledges)
      f32 x0 = 0, z0 = 0, x1 = 0, z1 = 0, top = 0;
      int n = 0;
      if (std::sscanf(line + 8, "%f,%f,%f,%f,%d,%f", &x0, &z0, &x1, &z1, &n,
                      &top) == 6 &&
          n > 1) {
        f32 last = -G_CM3D_F_INF;
        for (int i = 0; i < n && i < 400; ++i) {
          const f32 t = static_cast<f32>(i) / static_cast<f32>(n - 1);
          dBgS_ObjGndChk gc;
          cXyz from(x0 + (x1 - x0) * t, top, z0 + (z1 - z0) * t);
          gc.SetPos(&from);
          const f32 gy = ::dComIfG_Bgsp().GroundCross(&gc);
          ::zm::Dev("bosslab: gnd ({:.0f}, {:.0f}) {:.0f}{}", from.x, from.z,
                    gy,
                    (i > 0 && std::fabs(gy - last) > 100.0f) ? " STEP" : "");
          last = gy;
        }
      }
    } else if (std::strncmp(line, "STEER=", 6) == 0) {
      const char* v = line + 6;
      std::snprintf(c.steer_line, sizeof(c.steer_line), "%s", v);
      if (std::strncmp(v, "chain,", 6) == 0) {
        c.steer = std::sscanf(v + 6, "%d,%f,%d", &c.steer_n, &c.steer_near,
                              &c.steer_grab) >= 1
                      ? 3
                      : 0;
      } else if (v[0] == '@') {
        c.steer = std::sscanf(v + 1, "%x,%d,%f,%f", &c.steer_prof, &c.steer_n,
                              &c.steer_near, &c.steer_front) >= 1
                      ? 2
                      : 0;
      } else {
        c.steer = std::sscanf(v, "%f,%f,%f,%f", &c.steer_pos.x, &c.steer_pos.y,
                              &c.steer_pos.z, &c.steer_near) >= 3
                      ? 1
                      : 0;
      }
    } else if (std::strncmp(line, "BALL", 4) == 0) {
      c.ball = true;
    } else if (std::strncmp(line, "BOOTS=", 6) == 0) {
      c.boots = std::atoi(line + 6);
    } else if (std::strncmp(line, "HP=", 3) == 0) {
      std::snprintf(c.hp, sizeof(c.hp), "%s", line + 3);
    } else if (std::strncmp(line, "YOLAST=", 7) == 0) {
      c.yo_last = std::atoi(line + 7);
    } else if (std::strncmp(line, "IBHIT=", 6) == 0) {
      c.ib_hit = std::atoi(line + 6);
    } else if (std::strncmp(line, "GMHITS=", 7) == 0) {
      c.gm_hits = std::atoi(line + 7);
    } else if (std::strncmp(line, "YOMODEL=", 8) == 0) {
      c.yo_model = std::atoi(line + 8);
    } else if (std::strncmp(line, "OBHANG", 6) == 0) {
      c.ob_hang = true;
    } else if (std::strncmp(line, "SPAWN=", 6) == 0) {
      std::snprintf(c.spawn, sizeof(c.spawn), "%s", line + 6);
    } else if (std::strncmp(line, "SWITCH=", 7) == 0) {
      // SWITCH=hex: TP's room switch on
      const int sw = static_cast<int>(std::strtol(line + 7, nullptr, 16));
      if (!::dComIfGs_isSwitch(sw, ::dComIfGp_roomControl_getStayNo())) {
        ::dComIfGs_onSwitch(sw, ::dComIfGp_roomControl_getStayNo());
        ::zm::Dev("bosslab: switch {:#x} on", sw);
      }
    } else if (std::strncmp(line, "MOVEACT=", 8) == 0) {
      std::snprintf(c.move_act, sizeof(c.move_act), "%s", line + 8);
    } else if (std::strncmp(line, "LIFE=", 5) == 0) {
      std::snprintf(c.life, sizeof(c.life), "%s", line + 5);
    } else if (std::strncmp(line, "FIGHT=", 6) == 0) {
      std::sscanf(line + 6, "%x,%f,%d,%x,%x", &c.fight_prof, &c.fight_dist,
                  &c.fight_period, &c.fight_mask, &c.fight_item);
    } else if (std::strncmp(line, "FIGHTMODE=", 10) == 0) {
      c.fight_mode = std::atoi(line + 10);
    } else if (std::strncmp(line, "HZITEM", 6) == 0) {
      c.hz_item = true;
    } else if (std::strncmp(line, "HZCUT=", 6) == 0) {
      c.hz_cut = std::atoi(line + 6);
    } else if (std::strncmp(line, "DSJUMP=", 7) == 0) {
      c.ds_jump = std::atoi(line + 7);
    } else if (std::strncmp(line, "DSHEADHP=", 9) == 0) {
      c.ds_head_hp = std::atoi(line + 9);
    } else if (std::strncmp(line, "DSHIT", 5) == 0) {
      c.ds_hit = true;
    } else if (std::strncmp(line, "DSSPINE=", 8) == 0) {
      c.ds_spine = std::atoi(line + 8);
    } else if (std::strncmp(line, "MORPHP2", 7) == 0) {
      c.morph_p2 = true;
    } else if (std::strncmp(line, "BOWFIRE=", 8) == 0) {
      c.bow_fire = static_cast<f32>(std::atof(line + 8));
    } else if (std::strncmp(line, "HITS", 4) == 0) {
      c.hits = true;
    } else if (std::strncmp(line, "SWORD=", 6) == 0) {
      // SWORD=hex: TP's equipped sword (dItemNo), as its menu sets it
      const int it = static_cast<int>(std::strtol(line + 6, nullptr, 16));
      if (::dComIfGs_getSelectEquipSword() != it) {
        ::dComIfGs_setSelectEquipSword(static_cast<u8>(it));
        ::zm::Dev("bosslab: TP sword {:#x} equipped", it);
      }
    } else if (std::strncmp(line, "FMCHAIN", 7) == 0) {
      c.fm_chain = true;
    } else if (std::strncmp(line, "TRACE=", 6) == 0) {
      std::snprintf(c.trace, sizeof(c.trace), "%s", line + 6);
      std::sscanf(c.trace, "%x,%d", &c.trace_prof, &c.trace_every);
      if (c.trace_every <= 0) {
        c.trace_every = 15;
      }
    }
  }
  std::fclose(f);
  g_cmd = c;
}

// Traces actor `a` (place, eye, health, room) under the label `what`.
void TraceActor(const char* what, ::fopAc_ac_c* a) {
  ::zm::Dev(
      "bosslab: {} {:#x} id {} at ({:.0f}, {:.0f}, {:.0f}) eye ({:.0f}, {:.0f}, {:.0f}) health {} room {}",
      what, static_cast<int>(fopAcM_GetName(a)),
      static_cast<int>(fopAcM_GetID(a)), a->current.pos.x, a->current.pos.y,
      a->current.pos.z, a->eyePos.x, a->eyePos.y, a->eyePos.z,
      static_cast<int>(a->health), static_cast<int>(fopAcM_GetRoomNo(a)));
}
}  // namespace zm_bosslab

// each TP boss / miniboss in the scene: its own fight counters (the Hero's
// Charm's table, ww_link/ww_items/heros_charm_boss_bar.cc), traced on every
// change
void BossProgressTrace() {
  struct Seen {
    u32 id;
    char src[96];
    int st;
  };
  static Seen s_seen[8];
  ::fopAcIt_Judge(
      [](void* ac, void*) -> void* {
        ::fopAc_ac_c* a = reinterpret_cast<::fopAc_ac_c*>(ac);
        if (a == nullptr || !fopAcM_IsActor(a) ||
            ::zm::CharmBossRank(fopAcM_GetName(a)) < 0) {
          return nullptr;
        }
        ::zm::CharmBoss info;
        if (!::zm::CharmBossInfo(a, &info)) {
          return nullptr;
        }
        // (Argorok's armour pieces, fire)
        if (std::strstr(info.src, "arg0 20") != nullptr ||
            std::strstr(info.src, "arg0 10") != nullptr) {
          return nullptr;
        }
        const u32 id = fopAcM_GetID(a);
        const int st =
            (info.begun ? 1 : 0) | (info.beaten ? 2 : 0) | (info.arena ? 4 : 0);
        Seen* slot = nullptr;
        for (Seen& e : s_seen) {
          if (e.id == id) {
            slot = &e;
          }
        }
        if (slot == nullptr) {
          for (Seen& e : s_seen) {
            if (e.id == 0) {
              slot = &e;
              break;
            }
          }
        }
        if (slot == nullptr) {
          slot = &s_seen[0];
        }
        if (slot->id != id || slot->st != st ||
            std::strcmp(slot->src, info.src) != 0) {
          ::zm::Dev(
              "boss: {:#x} id {} {} -> fill {:.2f} begun {} beaten {} arena {}",
              static_cast<int>(fopAcM_GetName(a)), id, info.src, info.fill,
              static_cast<int>(info.begun), static_cast<int>(info.beaten),
              static_cast<int>(info.arena));
          slot->id = id;
          slot->st = st;
          std::snprintf(slot->src, sizeof(slot->src), "%s", info.src);
        }
        return nullptr;
      },
      nullptr);
}

// ZM_DEV_DUNSW=n: dungeon save switch n on, then the stage entered again (lab
// only; e.g. Ganondorf, D_MN09B: switch 1 = his horseback phase is over, he
// starts on foot - b_gnd.cpp:4954; the horseback phase belongs to agent EPONA2)
// ZM_DEV_ZONESW=n: the same with zone switch n of his room (e.g. Stallord,
// D_MN10A: zone switch 0 = his opening demo already seen, the short version TP
// plays after a retry - b_ds.cpp:5637)
void BossLabDunsw() {
  static const char* s_sw = std::getenv("ZM_DEV_DUNSW");
  static const char* s_zone = std::getenv("ZM_DEV_ZONESW");
  static bool s_done = false;
  if ((s_sw == nullptr && s_zone == nullptr) || s_done) {
    return;
  }
  s_done = true;
  if (s_zone != nullptr) {
    const int zsw = std::atoi(s_zone);
    const int room = ::dComIfGp_roomControl_getStayNo();
    if (::dComIfGs_isZoneSwitch(zsw, room)) {
      ::zm::Dev("bosslab: zone switch {} of room {} already on", zsw, room);
      return;
    }
    ::dComIfGs_onZoneSwitch(zsw, room);
    for (const char* c = std::strchr(s_zone, ','); c != nullptr;
         c = std::strchr(c + 1, ',')) {
      ::dComIfGs_onZoneSwitch(std::atoi(c + 1), room);
    }
    // (only set: Argorok's arena loses it on a new entry but keeps it in TP's
    // void out)
    if (std::getenv("ZM_DEV_ZONESTAY")) {
      ::zm::Dev("bosslab: zone switch {} of room {} on", zsw, room);
      return;
    }
    ::dComIfGp_setNextStage(::dComIfGp_getStartStageName(),
                            ::dComIfGs_getStartPoint(), room, -1);
    ::zm::Dev("bosslab: zone switch {} on, {} entered again", zsw,
              ::dComIfGp_getStartStageName());
    return;
  }
  const int sw = std::atoi(s_sw);
  if (::dComIfGs_isSaveDunSwitch(sw)) {
    return;
  }
  ::dComIfGs_onSaveDunSwitch(sw);
  const char* stage = ::dComIfGp_getStartStageName();
  ::dComIfGp_setNextStage(stage, ::dComIfGs_getStartPoint(),
                          ::dComIfGp_roomControl_getStayNo(), -1);
  ::zm::Dev("bosslab: dungeon switch {} on, {} entered again", sw, stage);
}

// dev: TP's boss hang (TP's code runs Link: WwLabBoss isn't called) - the
// boss's fight counters and how it sees him
void ZmBossLabHangTrace(::daAlink_c* link) {
  using zm_bosslab::FindActor;
  static const bool kDevBossFileOn = std::getenv("ZM_DEV_BOSSFILE") != nullptr;
  if (!kDevBossFileOn) {
    return;
  }
  BossProgressTrace();
  static int s_n = 0;
  static u32 s_last = 0;
  const u32 now = static_cast<u32>(::g_Counter.mTimer);
  if (now - s_last > 3) {
    s_n = 0;  // (a new hang)
  }
  s_last = now;
  if (s_n < 14) {
    ::zm::Dev(
        "bosslab: hang frame {} Link ({:.0f}, {:.0f}, {:.0f}) old y {:.0f} ground {} at {:.0f} roof {} at {:.0f} wall {} water {:.0f} in {} move {} up {} proc {:#x}",
        s_n, link->current.pos.x, link->current.pos.y, link->current.pos.z,
        link->old.pos.y, static_cast<int>(link->mLinkAcch.ChkGroundHit()),
        link->mLinkAcch.GetGroundH(),
        static_cast<int>(link->mLinkAcch.ChkRoofHit()),
        link->mLinkAcch.GetRoofHeight(),
        static_cast<int>(link->mLinkAcch.ChkWallHit()), link->mWaterY,
        static_cast<int>(link->checkNoResetFlg0(
                             static_cast<::daPy_py_c::daPy_FLG0>(0x80)) != 0),
        static_cast<int>(
            link->checkNoResetFlg0(::daPy_py_c::FLG0_WATER_IN_MOVE) != 0),
        static_cast<int>(link->checkNoResetFlg0(::daPy_py_c::FLG0_SWIM_UP) !=
                         0),
        static_cast<int>(link->mProcID));
  }
  if ((s_n++ % 30) != 0) {
    return;
  }
  if (::fopAc_ac_c* a = FindActor(::fpcNm_B_OB_e, -1, link->current.pos)) {
    ::b_ob_class* o = reinterpret_cast<::b_ob_class*>(a);
    ::zm::Dev(
        "bosslab: hang on Morpheel - act {} mode {} hang timer {} hits {} finishes {} eye dist {:.0f} 4756 {} at ({:.0f}, {:.0f}, {:.0f}) Link ({:.0f}, {:.0f}, {:.0f}) event {}",
        static_cast<int>(o->mAction), static_cast<int>(o->mMode),
        static_cast<int>(o->mHangTimer), static_cast<int>(o->mHangHitCount),
        static_cast<int>(o->mHangFinishCount),
        (a->eyePos - link->current.pos).abs(),
        static_cast<int>(o->field_0x4756), a->current.pos.x, a->current.pos.y,
        a->current.pos.z, link->current.pos.x, link->current.pos.y,
        link->current.pos.z, static_cast<int>(::dComIfGp_event_runCheck()));
  }
}

// DRBACK: what a player would shoot at in Argorok's second phase
::fopAc_ac_c* BossLabDrback(daPy_lk_c* b, bool* boss) {
  using zm_bosslab::FindActor;
  *boss = false;
  ::daB_DR_c* dr = nullptr;
  for (int i = 0; i < 60; ++i) {
    ::fopAc_ac_c* a = FindActor(::fpcNm_B_DR_e, i, b->current.pos);
    if (a == nullptr) {
      break;
    }
    if (static_cast<::daB_DR_c*>(a)->arg0 <= 1) {
      dr = static_cast<::daB_DR_c*>(a);
    }
  }
  if (dr == nullptr) {
    return nullptr;
  }
  const bool hang = b->mCurProc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e;
  auto rel = [&](const cXyz& p) {
    return static_cast<int>(static_cast<s16>(
        cM_atan2s(p.x - dr->current.pos.x, p.z - dr->current.pos.z) -
        dr->shape_angle.y));
  };
  const int mine = rel(b->current.pos);
  const bool open = fopAcM_CheckStatus(dr, 0x200000) && dr->mWeekCc.ChkTgSet();
  if (hang && std::abs(mine) > 0x5000 && open &&
      (dr->eyePos - b->current.pos).abs() < 2950.0f) {
    *boss = true;
    return dr;
  }
  ::fopAc_ac_c* cur =
      hang ? FindActor(::fpcNm_E_PH_e, -1, b->current.pos) : nullptr;
  ::fopAc_ac_c* best = nullptr;
  f32 best_v = hang ? static_cast<f32>(std::abs(mine)) + 0x300 : 1.0e9f;
  for (int i = 0; i < 24; ++i) {
    ::fopAc_ac_c* a = FindActor(::fpcNm_E_PH_e, i, b->current.pos);
    if (a == nullptr) {
      break;
    }
    if (a == cur || a->current.pos.y < 3000.0f) {
      continue;
    }
    const f32 d = (a->eyePos - b->current.pos).abs();
    if (d > 2900.0f) {
      continue;
    }
    if (!hang) {
      if (d < best_v) {
        best_v = d, best = a;
      }
    } else if ((dr->mActionMode == 6 ||
                (dr->mActionMode == 5 && dr->mMoveMode >= 3)) &&
               static_cast<f32>(std::abs(rel(a->current.pos))) > best_v) {
      best_v = static_cast<f32>(std::abs(rel(a->current.pos)));
      best = a;
    }
  }
  static u32 s_last = 0;
  const u32 id = best != nullptr ? static_cast<u32>(fopAcM_GetID(best)) : 0;
  if (id != s_last) {
    s_last = id;
    ::zm::Dev("bosslab: drback next {} rel {:#x} (his {:#x}) act {} mode {}",
              id, best != nullptr ? rel(best->current.pos) : 0, mine,
              dr->mActionMode, dr->mMoveMode);
  }
  return best;
}

// On every 10th call: reads the command file at `s_path` again when its time or
// size changed.
void BossLabPoll(const char* s_path) {
  using zm_bosslab::g_cmd;
  using zm_bosslab::ReadLabFile;
  static int s_poll = 0;
  static int64_t s_mtime = -1;
  if ((s_poll++ % 10) == 0) {
    struct _stat64 st;
    const int64_t m = _stat64(s_path, &st) == 0
                          ? static_cast<int64_t>(st.st_mtime) * 1000 +
                                static_cast<int64_t>(st.st_size)
                          : -2;
    if (m != s_mtime) {
      s_mtime = m;
      ReadLabFile(s_path);
      ::zm::Dev(
          "bosslab: file read (aims {} step {} pos '{}' face '{}' list '{}' trace '{}')",
          g_cmd.n_aims, g_cmd.aim_step, g_cmd.pos, g_cmd.face, g_cmd.list,
          g_cmd.trace);
    }
  }
}

// SPAWN / HP / MOVEACT / the actor trace: the same for WW Link and TP Link's
// lab (`from`, yaw: the Link shown)
void BossLabActors(::daAlink_c* alink, const cXyz& from, s16 yaw) {
  using zm_bosslab::FindActor;
  using zm_bosslab::g_cmd;
  using zm_bosslab::TraceActor;
  static char s_spawn_last[64] = {}, s_last_hp[48] = {};
  if (g_cmd.spawn[0] != 0 && std::strcmp(g_cmd.spawn, s_spawn_last) != 0) {
    std::snprintf(s_spawn_last, sizeof(s_spawn_last), "%s", g_cmd.spawn);
    unsigned prof = 0, prm = 0;
    cXyz o;
    if (std::sscanf(g_cmd.spawn, "%x,%x,%f,%f,%f", &prof, &prm, &o.x, &o.y,
                    &o.z) >= 5) {
      cXyz p(from.x + o.x * cM_scos(yaw) + o.z * cM_ssin(yaw), from.y + o.y,
             from.z - o.x * cM_ssin(yaw) + o.z * cM_scos(yaw));
      csXyz ang(0, static_cast<s16>(yaw + 0x8000), 0);
      const auto id =
          ::fopAcM_create(static_cast<s16>(prof), prm, &p,
                          fopAcM_GetRoomNo(alink), &ang, nullptr, -1);
      ::zm::Dev(
          "bosslab: spawned {:#x} param {:#x} id {} at ({:.0f}, {:.0f}, {:.0f})",
          prof, prm, static_cast<int>(id), p.x, p.y, p.z);
    }
  }
  if (std::strcmp(s_last_hp, g_cmd.hp) != 0) {
    std::snprintf(s_last_hp, sizeof(s_last_hp), "%s", g_cmd.hp);
    int prof = 0, n = -1, v = 0;
    if (g_cmd.hp[0] == '@' &&
        std::sscanf(g_cmd.hp + 1, "%x,%d,%d", &prof, &n, &v) == 3) {
      if (::fopAc_ac_c* a = FindActor(prof, n, from)) {
        a->health = static_cast<s16>(v);
        TraceActor("health set", a);
      }
    }
  }
  static u32 s_mv_id = 0;
  static cXyz s_mv_base;
  static int s_mv_f = 0;
  int mp = 0, mn = -1;
  cXyz amp;
  f32 period = 60.0f;
  if (g_cmd.move_act[0] != 0 &&
      std::sscanf(g_cmd.move_act, "%x,%d,%f,%f,%f,%f", &mp, &mn, &amp.x, &amp.y,
                  &amp.z, &period) == 6) {
    if (::fopAc_ac_c* a = FindActor(mp, mn, from)) {
      if (s_mv_id != static_cast<u32>(fopAcM_GetID(a))) {
        s_mv_id = static_cast<u32>(fopAcM_GetID(a)), s_mv_base = a->current.pos,
        s_mv_f = 0;
      }
      const f32 k = cM_ssin(static_cast<s16>(
          static_cast<int>(65536.0f * static_cast<f32>(s_mv_f++) / period)));
      a->current.pos = s_mv_base + amp * k;
      if ((s_mv_f % 10) == 0) {
        ::zm::Dev("bosslab: moved actor at ({:.0f}, {:.0f}, {:.0f})",
                  a->current.pos.x, a->current.pos.y, a->current.pos.z);
      }
    }
  } else {
    s_mv_id = 0;
  }
  static int s_tf = 0;
  if (g_cmd.trace_prof != 0 && (++s_tf % g_cmd.trace_every) == 0) {
    for (int i = 0; i < 8; ++i) {
      ::fopAc_ac_c* a = FindActor(g_cmd.trace_prof, i, from);
      if (a == nullptr) {
        break;
      }
      TraceActor("trace", a);
    }
  }
}

// FIGHT, for WW Link and TP Link's lab
void BossLabFight(const cXyz& from, int proc) {
  using zm_bosslab::FindActor;
  using zm_bosslab::g_cmd;
  // FIGHT: what a player does to an enemy on the ground - up to it with the
  // stick, then the sword (his own cuts, its own hits)
  if (g_cmd.fight_prof != 0) {
    ::fopAc_ac_c* a = FindActor(g_cmd.fight_prof, -1, from);
    camera_class* cam = ::dComIfGp_getCamera(::dComIfGp_getPlayerCameraID(0));
    int act = -1;
    if (a != nullptr && fopAcM_GetName(a) == ::fpcNm_B_ZANT_e) {
      const ::daB_ZANT_c* z = static_cast<const ::daB_ZANT_c*>(a);
      act = z->mAction;
      static int s_z_st = -1;
      if ((z->mAction << 8 | z->mMode) != s_z_st) {
        s_z_st = z->mAction << 8 | z->mMode;
        ::zm::Dev(
            "bosslab: zant act {} mode {} hp {} at ({:.0f}, {:.0f}, {:.0f}) scale {:.1f} he ({:.0f}, {:.0f}, {:.0f}) proc {:#x}",
            z->mAction, z->mMode, static_cast<int>(z->health), z->current.pos.x,
            z->current.pos.y, z->current.pos.z, z->mModelScaleXZ, from.x,
            from.y, from.z, proc);
      }
      if (g_cmd.fight_mode >= 0 && z->mMode != g_cmd.fight_mode) {
        act = -1;
      }
    }
    if (a != nullptr && fopAcM_GetName(a) == ::fpcNm_B_MGN_e) {
      act = static_cast<::daB_MGN_c*>(a)->mActionMode;
    }
    if (a != nullptr && cam != nullptr &&
        (g_cmd.fight_mask == 0 ||
         (act >= 0 && act < 32 && (g_cmd.fight_mask >> act & 1) != 0))) {
      // (Beast Ganon: his belly)
      const cXyz& tp =
          fopAcM_GetName(a) == ::fpcNm_B_MGN_e
              ? static_cast<::daB_MGN_c*>(a)->field_0x20f4[0].GetC()
              : a->current.pos;
      const f32 dx = tp.x - from.x, dz = tp.z - from.z,
                d = std::sqrt(dx * dx + dz * dz);
      static int s_fw = 0;
      bool run_up = true;
      if (s_fw > 0) {
        --s_fw;
      }
      // (item 2: rolls into it - the stick kept, A within dist)
      if (d > g_cmd.fight_dist || g_cmd.fight_item == 2) {
        // (rolls: backs off from its foot first, the run-up a player takes for
        // TP's crash speed)
        static bool s_back = false;
        static cXyz s_last;
        const f32 sp = std::sqrt((from.x - s_last.x) * (from.x - s_last.x) +
                                 (from.z - s_last.z) * (from.z - s_last.z));
        s_last = from;
        if (g_cmd.fight_item == 2) {
          if (d < 200.0f && sp < 6.0f) {
            s_back = true;
          }
          if (d > 330.0f) {
            s_back = false;
          }
          run_up = !s_back && sp > 12.0f;
        }
        // (something in the way: round it, 0x3800 to the side for 24 frames)
        static int s_stuck = 0, s_side = 0, s_side_dir = 1;
        if (g_cmd.fight_item != 2 || (d > 330.0f && !s_back)) {
          s_stuck = sp < 3.0f ? s_stuck + 1 : 0;
          if (s_side > 0) {
            --s_side;
          }
          if (s_stuck > 12 && s_side == 0) {
            s_stuck = 0, s_side = 24, s_side_dir = -s_side_dir;
          }
        }
        const s16 ang = static_cast<s16>(
            0x8000 + (cM_atan2s(dx, dz) - ::dCam_getControledAngleY(cam)) +
            (g_cmd.fight_item == 2 && s_back ? 0x8000 : 0) +
            (s_side > 0 ? s_side_dir * 0x3800 : 0));
        ::zm::g_lab_stick_x = cM_ssin(ang);
        ::zm::g_lab_stick_y = -cM_scos(ang);
        ::zm::g_lab_stick_frames = 2;
      }
      if (d <= g_cmd.fight_dist && s_fw == 0 && run_up) {
        s_fw = std::max(2, g_cmd.fight_period);
        ::zm::g_lab_press |= g_cmd.fight_item == 2   ? PAD_BUTTON_A
                             : g_cmd.fight_item != 0 ? PAD_BUTTON_X
                                                     : PAD_BUTTON_B;
        static int s_fn = 0;
        if ((s_fn++ % 4) == 0) {
          ::zm::Dev("bosslab: fight cut at {:.0f} (act {}, hp {}, proc {:#x})",
                    d, act, static_cast<int>(a->health), proc);
        }
      }
    }
  }
}

// TP Link's lab (ZM_DEV_TPLINK): the part of the file that doesn't need WW Link
void WwLabBossTp(::daAlink_c* alink) {
  using zm_bosslab::g_cmd;
  using zm_bosslab::g_last_pos;
  BossLabDunsw();
  static const char* s_path = std::getenv("ZM_DEV_BOSSFILE");
  if (s_path == nullptr) {
    return;
  }
  BossProgressTrace();
  BossLabPoll(s_path);
  if (std::strcmp(g_cmd.pos, g_last_pos) != 0) {
    std::snprintf(g_last_pos, sizeof(g_last_pos), "%s", g_cmd.pos);
    cXyz p;
    f32 yaw = -1.0f;
    if (std::sscanf(g_cmd.pos, "%f,%f,%f,%f", &p.x, &p.y, &p.z, &yaw) >= 3) {
      alink->current.pos = alink->old.pos = p;
      if (yaw >= 0.0f) {
        alink->shape_angle.y = alink->current.angle.y =
            static_cast<s16>(yaw * 182.044f);
      }
      ::zm::Dev("bosslab: moved to ({:.0f}, {:.0f}, {:.0f}) yaw {:.0f}", p.x,
                p.y, p.z, yaw);
    }
  }
  BossLabActors(alink, alink->current.pos, alink->shape_angle.y);
  BossLabFight(alink->current.pos, static_cast<int>(alink->mProcID));
  static int s_tip = 0;  // (his Clawshot out: the tip)
  if (alink->mItemMode >= 2 &&
      ::daPy_py_c::checkHookshotItem(alink->mEquipItem) && (s_tip++ % 3) == 0) {
    ::zm::Dev(
        "bosslab: TP hook tip ({:.0f}, {:.0f}, {:.0f}) mode {} proc {:#x}",
        alink->mHookshotTopPos.x, alink->mHookshotTopPos.y,
        alink->mHookshotTopPos.z, static_cast<int>(alink->mItemMode),
        static_cast<int>(alink->mProcID));
  }
}

// Lab, once a frame from WwLabSetup while WW Link runs: the command file
// (ZM_DEV_BOSSFILE) applied to him, `alink` and the scene; also ZM_DEV_DUNSW /
// ZM_DEV_ZONESW.
void WwLabBoss(::daAlink_c* alink) {
  using zm_bosslab::Cmd;
  using zm_bosslab::FindActor;
  using zm_bosslab::g_cmd;
  using zm_bosslab::g_last_face;
  using zm_bosslab::g_last_list;
  using zm_bosslab::g_last_pos;
  using zm_bosslab::TraceActor;
  BossLabDunsw();
  static const char* s_path = std::getenv("ZM_DEV_BOSSFILE");
  if (s_path == nullptr) {
    return;
  }
  BossProgressTrace();
  // Armogohma's action / mode as they change (her eye is open only while she
  // fires her beam, b_gm.cpp:544-552)
  if (::fopAc_ac_c* gm = FindActor(::fpcNm_B_GM_e, -1, alink->current.pos)) {
    static int s_gm_st = -1;
    const ::b_gm_class* g = static_cast<const ::b_gm_class*>(gm);
    const int st =
        (static_cast<int>(g->mAction) << 8) | static_cast<int>(g->mMode & 0xFF);
    if (st != s_gm_st) {
      const cXyz* c = const_cast<::b_gm_class*>(g)->mCoreSph.GetCP();
      ::zm::Dev(
          "bosslab: armogohma action {} mode {} at ({:.0f}, {:.0f}, {:.0f}) eye collider ({:.0f}, {:.0f}, {:.0f}) r {:.0f}",
          static_cast<int>(g->mAction), static_cast<int>(g->mMode),
          gm->current.pos.x, gm->current.pos.y, gm->current.pos.z,
          c ? c->x : 0.0f, c ? c->y : 0.0f, c ? c->z : 0.0f,
          const_cast<::b_gm_class*>(g)->mCoreSph.GetR());
      s_gm_st = st;
    }
  }
  BossLabPoll(s_path);
  daPy_lk_c* b = daPy_getPlayerLinkActorClass();
  if (b == nullptr) {
    return;
  }
  if (std::strcmp(g_cmd.pos, g_last_pos) != 0) {
    std::snprintf(g_last_pos, sizeof(g_last_pos), "%s", g_cmd.pos);
    cXyz p;
    f32 yaw = -1.0f;
    if (std::sscanf(g_cmd.pos, "%f,%f,%f,%f", &p.x, &p.y, &p.z, &yaw) >= 3) {
      b->current.pos = b->old.pos = p;
      alink->current.pos = alink->old.pos = p;
      if (yaw >= 0.0f) {
        b->shape_angle.y = b->current.angle.y = alink->shape_angle.y =
            alink->current.angle.y = static_cast<s16>(yaw * 182.044f);
      }
      ::zm::Dev("bosslab: moved to ({:.0f}, {:.0f}, {:.0f}) yaw {:.0f}", p.x,
                p.y, p.z, yaw);
    }
  }
  if (std::strcmp(g_cmd.face, g_last_face) != 0) {
    std::snprintf(g_last_face, sizeof(g_last_face), "%s", g_cmd.face);
    int prof = 0, n = -1;
    cXyz fp;
    if (g_cmd.face[0] != '@' &&
        std::sscanf(g_cmd.face, "%f,%f,%f", &fp.x, &fp.y, &fp.z) == 3) {
      const s16 y = cM_atan2s(fp.x - b->current.pos.x, fp.z - b->current.pos.z);
      b->shape_angle.y = b->current.angle.y = alink->shape_angle.y =
          alink->current.angle.y = y;
      ::zm::Dev(
          "bosslab: faced ({:.0f}, {:.0f}, {:.0f}) from ({:.0f}, {:.0f}, {:.0f})",
          fp.x, fp.y, fp.z, b->current.pos.x, b->current.pos.y,
          b->current.pos.z);
    } else if (g_cmd.face[0] == '@' &&
               std::sscanf(g_cmd.face + 1, "%x,%d", &prof, &n) >= 1) {
      if (::fopAc_ac_c* a = FindActor(prof, n, b->current.pos)) {
        const s16 y = cM_atan2s(a->current.pos.x - b->current.pos.x,
                                a->current.pos.z - b->current.pos.z);
        b->shape_angle.y = b->current.angle.y = alink->shape_angle.y =
            alink->current.angle.y = y;
        TraceActor("faced", a);
      }
    }
  }
  if (std::strcmp(g_cmd.list, g_last_list) != 0) {
    std::snprintf(g_last_list, sizeof(g_last_list), "%s", g_cmd.list);
    int prof = 0;
    if (std::sscanf(g_cmd.list, "%x", &prof) == 1) {
      for (int i = 0; i < 32; ++i) {
        ::fopAc_ac_c* a = FindActor(prof, i, b->current.pos);
        if (a == nullptr) {
          break;
        }
        TraceActor("list", a);
      }
    }
  }
  BossLabActors(alink, b->current.pos, b->shape_angle.y);
  static int s_ds_done = -1;
  if (g_cmd.ds_spine >= 0 && g_cmd.ds_spine != s_ds_done) {
    if (::fopAc_ac_c* a = FindActor(::fpcNm_B_DS_e, -1, b->current.pos)) {
      ::daB_DS_c* ds = static_cast<::daB_DS_c*>(a);
      if (ds->arg0 == 0) {
        s_ds_done = g_cmd.ds_spine;
        ds->mBackboneLevel = static_cast<u8>(g_cmd.ds_spine);
        ::zm::Dev("bosslab: Stallord spine level set to {}", g_cmd.ds_spine);
      }
    }
  }
  // (b_ds.cpp:1000-1027: what his spinner hit on the spine does - the damage
  // action; at level 2 it ends phase 1)
  static bool s_ds_hit_done = false;
  if (g_cmd.ds_hit && !s_ds_hit_done) {
    if (::fopAc_ac_c* a = FindActor(::fpcNm_B_DS_e, -1, b->current.pos)) {
      ::daB_DS_c* ds = static_cast<::daB_DS_c*>(a);
      if (ds->arg0 == 0 && ds->mAction != ::daB_DS_c::ACT_OPENING_DEMO) {
        s_ds_hit_done = true;
        ds->mModeTimer = 0;
        ds->mDamageTimer = 50;
        ds->setActionMode(::daB_DS_c::ACT_DAMAGE, 0);
        ::zm::Dev("bosslab: Stallord spine break (lab) at level {}",
                  static_cast<int>(ds->mBackboneLevel));
      }
    }
  }
  static int s_ds_head_hp_done = -1;
  if (g_cmd.ds_head_hp >= 0 && g_cmd.ds_head_hp != s_ds_head_hp_done) {
    for (int i = 0; i < 6; ++i) {
      ::fopAc_ac_c* h = FindActor(::fpcNm_B_DS_e, i, b->current.pos);
      if (h == nullptr) {
        break;
      }
      if (static_cast<::daB_DS_c*>(h)->arg0 != 2) {
        continue;
      }
      h->health = static_cast<s16>(g_cmd.ds_head_hp);
      s_ds_head_hp_done = g_cmd.ds_head_hp;
      ::zm::Dev("bosslab: Stallord's head health set to {}", g_cmd.ds_head_hp);
      break;
    }
  }
  // Puppet Zelda (E_HZELDA): her health / action / ball on each change; HZCUT =
  // the moment a player cuts at her ball (TP counts any cut's first 5 frames
  // with the Master Sword: mPlAtSph, d_a_e_hzelda.cpp:1025-1060)
  if (::fopAc_ac_c* a = FindActor(::fpcNm_E_HZELDA_e, -1, b->current.pos)) {
    ::e_hzelda_class* z = reinterpret_cast<::e_hzelda_class*>(a);
    static char s_hz_line[96] = {};
    char now[96];
    std::snprintf(now, sizeof(now), "act %d mode %d hp %d ball %d demo %d",
                  static_cast<int>(z->mAction), static_cast<int>(z->mMode),
                  static_cast<int>(a->health), static_cast<int>(z->field_0x6e4),
                  static_cast<int>(z->mDemoMode));
    if (std::strcmp(now, s_hz_line) != 0) {
      std::snprintf(s_hz_line, sizeof(s_hz_line), "%s", now);
      ::zm::Dev("boss: 0x1cb Puppet Zelda {} (his proc {:#x})", now,
                static_cast<int>(b->mCurProc));
    }
    static int s_hz_wait = 0;
    if (s_hz_wait > 0) {
      --s_hz_wait;
    }
    if (g_cmd.hz_cut > 0 && z->field_0x6e4 == 2 && s_hz_wait == 0) {
      const cXyz d =
          cXyz(z->mBallPos) - (b->current.pos + cXyz(0.0f, 110.0f, 0.0f));
      if (d.abs() < static_cast<f32>(g_cmd.hz_cut)) {
        ::zm::g_lab_press |= g_cmd.hz_item ? PAD_BUTTON_X : PAD_BUTTON_B;
        s_hz_wait = g_cmd.hz_item ? 40 : 12;
        ::zm::Dev("bosslab: cut (B) at her ball {:.0f} away", d.abs());
      }
    }
  }
  // DSJUMP: the moment a player presses A on a wall rail - his head near and
  // not behind him (TP: the rail jump turns 0x3000 inward off the rail,
  // d_a_spinner.cpp:422-433). Pressed through the pad read, as the spinner
  // reads A itself.
  if (g_cmd.ds_jump > 0 && ZmSpinnerRiding(b)) {
    ::daSpinner_c* sp = ZmSpinnerActor();
    static int s_jump_wait = 0;
    if (s_jump_wait > 0) {
      --s_jump_wait;
    }
    if (sp != nullptr && sp->checkPathMoveNow() != nullptr &&
        !sp->getJumpFlg() && s_jump_wait == 0) {
      for (int i = 0; i < 4; ++i) {
        ::fopAc_ac_c* h = FindActor(::fpcNm_B_DS_e, i, b->current.pos);
        if (h == nullptr) {
          break;
        }
        if (static_cast<::daB_DS_c*>(h)->arg0 != 2) {
          continue;
        }
        const cXyz d = h->eyePos - sp->current.pos;
        const f32 dist = d.abs();
        const s16 rel =
            static_cast<s16>(cM_atan2s(d.x, d.z) - sp->current.angle.y);
        if (dist < static_cast<f32>(g_cmd.ds_jump) &&
            std::abs(static_cast<int>(rel)) < 0x5000) {
          ::zm::g_lab_press |= PAD_BUTTON_A;
          s_jump_wait = 30;
          ::zm::Dev(
              "bosslab: rail jump (A) - head {:.0f} away, {:.0f} deg off his heading, {:.0f} up",
              dist, rel * 360.0f / 65536.0f, d.y);
        }
        break;
      }
    }
  }
  static int s_yo_done = -1;
  if (g_cmd.yo_model >= 0 && g_cmd.yo_model != s_yo_done) {
    if (::fopAc_ac_c* a = FindActor(::fpcNm_B_YO_e, -1, b->current.pos)) {
      s_yo_done = g_cmd.yo_model;
      static_cast<::daB_YO_c*>(a)->mModelNo = static_cast<u8>(g_cmd.yo_model);
      ::zm::Dev("bosslab: Blizzeta hit count (mModelNo) set to {}",
                g_cmd.yo_model);
    }
  }
  // a lab hit in a given Ball and Chain state (the review's case: knocked out
  // of the throw in each state)
  static char s_ib_hit_line[8] = {};
  if (g_cmd.ib_hit >= 0 && ZmIronballOut()) {
    char key[8];
    std::snprintf(key, sizeof(key), "%d", g_cmd.ib_hit);
    if (std::strcmp(key, s_ib_hit_line) != 0 &&
        alink->mItemVar0.field_0x3018 == g_cmd.ib_hit) {
      std::snprintf(s_ib_hit_line, sizeof(s_ib_hit_line), "%s", key);
      ::zm::Dev(
          "bosslab: lab hit in ball state {} (WW proc {:#x}, TP proc {:#x})",
          g_cmd.ib_hit, static_cast<int>(b->mCurProc),
          static_cast<int>(alink->mProcID));
      b->procLargeDamage_init(-10, 1, 0, 0);
    }
  } else if (g_cmd.ib_hit < 0) {
    s_ib_hit_line[0] = 0;
  }
  static int s_gm_hits_done = -1;
  if (g_cmd.gm_hits >= 0 && g_cmd.gm_hits != s_gm_hits_done) {
    if (::fopAc_ac_c* a = FindActor(::fpcNm_B_GM_e, -1, b->current.pos)) {
      s_gm_hits_done = g_cmd.gm_hits;
      static_cast<::b_gm_class*>(a)->mHitCount = static_cast<s8>(g_cmd.gm_hits);
      ::zm::Dev("bosslab: Armogohma statue hits set to {}", g_cmd.gm_hits);
    }
  }
  static int s_yo_last_done = -1;
  if (g_cmd.yo_last >= 0 && g_cmd.yo_last != s_yo_last_done) {
    if (::fopAc_ac_c* a = FindActor(::fpcNm_B_YO_e, -1, b->current.pos)) {
      s_yo_last_done = g_cmd.yo_last;
      static_cast<::daB_YO_c*>(a)->mLastPhaseDamage =
          static_cast<u8>(g_cmd.yo_last);
      ::zm::Dev("bosslab: Blizzeta last-phase hits set to {}", g_cmd.yo_last);
    }
  }
  if (static const bool kDevTpLinkOn = std::getenv("ZM_DEV_TPLINK") != nullptr;
      g_cmd.hits && !kDevTpLinkOn) {
    // Ganondorf's sword guard (mDefSph, d_a_b_gnd.cpp:4304)
    if (::fopAc_ac_c* ga = FindActor(::fpcNm_B_GND_e, -1, b->current.pos)) {
      ::b_gnd_class* g = static_cast<::b_gnd_class*>(ga);
      static bool s_def = false;
      const bool def = g->mDefSph.ChkTgHit();
      if (def && !s_def) {
        ::zm::Dev(
            "bosslab: Ganondorf's guard hit (act {} mode {}, guards {}, his proc {})",
            static_cast<int>(g->mActionMode), static_cast<int>(g->mMoveMode),
            static_cast<int>(g->field_0xc7a), static_cast<int>(b->mCurProc));
      }
      s_def = def;
      static int s_act = -1;
      if (static_cast<int>(g->mActionMode) != s_act) {
        s_act = static_cast<int>(g->mActionMode);
        ::zm::Dev("bosslab: ganondorf act {} hp {}", s_act,
                  static_cast<int>(ga->health));
      }
    }
    static bool s_was[4] = {};
    dCcD_GObjInf* objs[] = {&b->mAtCps[0], &b->mAtCps[1], &b->mAtCps[2],
                            &b->mAtCyl};
    for (int i = 0; i < 4; ++i) {
      const bool hit = objs[i]->ChkAtHit() && objs[i]->GetAtHitAc() != nullptr;
      if (hit && !s_was[i]) {
        ::fopAc_ac_c* t = objs[i]->GetAtHitAc();
        ::zm::Dev(
            "bosslab: hit {} (proc {:#x}) with collider {} type {:#x} atp {} spl {} mtrl {} se {} cut {} -> health {}",
            ::fopAcM_getProcNameString(t) ? ::fopAcM_getProcNameString(t) : "?",
            static_cast<int>(fopAcM_GetName(t)), i,
            static_cast<u32>(objs[i]->GetAtType()),
            static_cast<int>(objs[i]->GetAtAtp()),
            static_cast<int>(objs[i]->GetAtSpl()),
            static_cast<int>(objs[i]->GetAtMtrl()),
            static_cast<int>(objs[i]->GetAtSe()), static_cast<int>(b->mCurProc),
            static_cast<int>(t->health));
      }
      s_was[i] = hit;
    }
  }
  // Argorok's action / mode as they change, his wind's and tail's state
  // (b_dr.cpp)
  if (::fopAc_ac_c* a = FindActor(::fpcNm_B_DR_e, -1, b->current.pos)) {
    for (int i = 0;
         i < 60 && a != nullptr && static_cast<::daB_DR_c*>(a)->arg0 >= 10 &&
         static_cast<::daB_DR_c*>(a)->arg0 < 100;
         ++i) {
      a = FindActor(::fpcNm_B_DR_e, i, b->current.pos);
    }
    if (a == nullptr) {
      return;
    }
    const ::daB_DR_c* dr = static_cast<const ::daB_DR_c*>(a);
    static int s_dr_st = -1;
    const int st = (dr->mActionMode << 16) | (dr->mMoveMode << 2) |
                   (fopAcM_CheckStatus(a, 0x200000) ? 1 : 0) |
                   (dr->mBreakPartsNo << 28);
    if (st != s_dr_st) {
      s_dr_st = st;
      ::zm::Dev(
          "bosslab: argorok act {} mode {} hookable {} parts {} hp {} at ({:.0f}, {:.0f}, {:.0f}) eye ({:.0f}, {:.0f}, {:.0f}) he ({:.0f}, {:.0f}, {:.0f})",
          dr->mActionMode, dr->mMoveMode,
          static_cast<int>(fopAcM_CheckStatus(a, 0x200000) != 0),
          static_cast<int>(dr->mBreakPartsNo), static_cast<int>(a->health),
          a->current.pos.x, a->current.pos.y, a->current.pos.z, a->eyePos.x,
          a->eyePos.y, a->eyePos.z, b->current.pos.x, b->current.pos.y,
          b->current.pos.z);
    }
  }
  static bool s_p2 = false;
  if (g_cmd.morph_p2 && !s_p2) {
    if (::fopAc_ac_c* a = FindActor(::fpcNm_B_OB_e, -1, b->current.pos)) {
      s_p2 = true;
      a->health = 0;
      static_cast<::b_ob_class*>(a)->field_0x4744 = 1;
      TraceActor("Morpheel core beaten (lab)", a);
    }
  }
  static int s_fc = 0;
  // TP's chain ends near Link (Fyrus's legs, chain switches): setFmChainPos
  // fills them
  if (g_cmd.fm_chain && (s_fc++ % 30) == 0) {
    ::zm::Dev(
        "bosslab: chain ends ({:.0f}, {:.0f}, {:.0f}) ({:.0f}, {:.0f}, {:.0f}) ({:.0f}, {:.0f}, {:.0f}) ({:.0f}, {:.0f}, {:.0f}) held {}",
        alink->field_0x354c[0].x, alink->field_0x354c[0].y,
        alink->field_0x354c[0].z, alink->field_0x354c[1].x,
        alink->field_0x354c[1].y, alink->field_0x354c[1].z,
        alink->field_0x354c[2].x, alink->field_0x354c[2].y,
        alink->field_0x354c[2].z, alink->field_0x354c[3].x,
        alink->field_0x354c[3].y, alink->field_0x354c[3].z,
        static_cast<int>(alink->field_0x2fa3));
  }
  // Iron Boots on / off: his boots button pressed (every 20 frames while
  // standing) until they are as asked
  static int s_boots_f = 0;
  if (g_cmd.boots >= 0 && (b->checkEquipHeavyBoots() ? 1 : 0) != g_cmd.boots &&
      (++s_boots_f % 20) == 0 &&
      (b->mCurProc == daPy_lk_c::daPyProc_WAIT_e ||
       b->mCurProc == daPy_lk_c::daPyProc_MOVE_e ||
       b->mCurProc == daPy_lk_c::daPyProc_SWIM_WAIT_e ||
       b->mCurProc == daPy_lk_c::daPyProc_SWIM_MOVE_e ||
       (b->mCurProc == daPy_lk_c::daPyProc_FALL_e && ZmBootsWater(b)) ||
       b->mCurProc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e)) {
    const u32 btn =
        ::dComIfGp_getSelectItem(0) == ::dItemNo_HVY_BOOTS_e   ? PAD_BUTTON_X
        : ::dComIfGp_getSelectItem(1) == ::dItemNo_HVY_BOOTS_e ? PAD_BUTTON_Y
                                                               : 0;
    if (btn == 0) {
      ::zm::Dev("bosslab: no boots on X / Y (X {:#x} Y {:#x})",
                static_cast<int>(::dComIfGp_getSelectItem(0)),
                static_cast<int>(::dComIfGp_getSelectItem(1)));
    }
    if (btn != 0) {
      interface_of_controller_pad& pad = ::mDoCPd_c::getCpadInfo(PAD_1);
      pad.mButtonFlags |= btn;
      pad.mPressedButtonFlags |= btn;
      ::zm::Dev("bosslab: boots button for boots {}", g_cmd.boots);
    }
  }
  static int s_ball_f = 0;
  if (g_cmd.ball && !ZmIronballOut() && (++s_ball_f % 20) == 0 &&
      (b->mCurProc == daPy_lk_c::daPyProc_WAIT_e ||
       b->mCurProc == daPy_lk_c::daPyProc_MOVE_e)) {
    const u32 btn =
        ::dComIfGp_getSelectItem(0) == ::dItemNo_IRONBALL_e   ? PAD_BUTTON_X
        : ::dComIfGp_getSelectItem(1) == ::dItemNo_IRONBALL_e ? PAD_BUTTON_Y
                                                              : 0;
    if (btn != 0) {
      interface_of_controller_pad& pad = ::mDoCPd_c::getCpadInfo(PAD_1);
      pad.mButtonFlags |= btn;
      pad.mPressedButtonFlags |= btn;
      ::zm::Dev("bosslab: ball button (the ball was put away)");
    }
  }
  // the steering (lab: the stick a player would push, from TP's camera, toward
  // the target)
  static char s_steer_done[64] = {};
  // R held for the chain grab: frames left (-1 none yet)
  static int s_grab_left = -1;
  static char s_grab_line[64] = {};
  if (std::strcmp(s_grab_line, g_cmd.steer_line) != 0) {
    std::snprintf(s_grab_line, sizeof(s_grab_line), "%s", g_cmd.steer_line);
    s_grab_left = -1;
  }
  // TP's chain grab: R when the prompt shows, then held
  if (g_cmd.steer == 3 && g_cmd.steer_grab > 0) {
    interface_of_controller_pad& pad = ::mDoCPd_c::getCpadInfo(PAD_1);
    if (s_grab_left < 0 && b->mCurProc != daPy_lk_c::daPyProc_ZM_CHAIN_e &&
        ZmSwchainNear(b, alink) != 0) {
      s_grab_left = g_cmd.steer_grab;
      pad.mPressedButtonFlags |= PAD_TRIGGER_R;
      pad.mTrigLockR = true;
      ::zm::Dev("bosslab: chain prompt - R pressed");
    }
    static bool s_was_held = false;
    if (s_grab_left > 0 && s_was_held &&
        b->mCurProc != daPy_lk_c::daPyProc_ZM_CHAIN_e) {
      // (the chain is out of his hands: R let go, as a player would)
      s_grab_left = 0;
      ::zm::Dev("bosslab: chain hold over - R let go");
    }
    s_was_held =
        s_grab_left > 0 && b->mCurProc == daPy_lk_c::daPyProc_ZM_CHAIN_e;
    if (s_grab_left > 0) {
      --s_grab_left;
      pad.mButtonFlags |= PAD_TRIGGER_R;
      pad.mHoldLockR = true;
      pad.mTriggerRight = 1.0f;
      pad.mMainStickPosX = pad.mMainStickPosY = pad.mMainStickValue = 0.0f;
      if (s_grab_left == 0) {
        ::zm::Dev("bosslab: chain R let go");
      }
      return;
    }
    if (s_grab_left == 0) {
      return;
    }
  }
  if (g_cmd.steer != 0 && std::strcmp(s_steer_done, g_cmd.steer_line) != 0) {
    cXyz t = g_cmd.steer_pos;
    bool ok = true;
    static bool s_front_done = false;
    static char s_front_line[64] = {};
    if (std::strcmp(s_front_line, g_cmd.steer_line) != 0) {
      std::snprintf(s_front_line, sizeof(s_front_line), "%s", g_cmd.steer_line);
      s_front_done = false;
    }
    bool via_front = false;
    if (g_cmd.steer == 2) {
      ::fopAc_ac_c* a =
          FindActor(g_cmd.steer_prof, g_cmd.steer_n, b->current.pos);
      ok = a != nullptr;
      // (eye: its attention point, a boss's weak spot)
      if (ok) {
        t = g_cmd.steer_front < 0.0f ? a->current.pos : a->eyePos;
      }
      // front <= -2: away from it, to that distance on the line from it to him
      if (ok && g_cmd.steer_front <= -2.0f) {
        const cXyz& c = a->current.pos;
        cXyz dir(b->current.pos.x - c.x, 0.0f, b->current.pos.z - c.z);
        // right under it: away from the room's middle
        if (dir.abs() < 100.0f) {
          dir.set(b->current.pos.x, 0.0f, b->current.pos.z);
        }
        if (dir.abs() < 100.0f) {
          dir.set(1.0f, 0.0f, 0.0f);
        }
        const f32 l = std::max(1.0f, dir.abs());
        t.set(c.x + dir.x / l * -g_cmd.steer_front, b->current.pos.y,
              c.z + dir.z / l * -g_cmd.steer_front);
        // not into the room's wall (a round arena round the origin,
        // ZM_DEV_FLEER, default 1000): round it instead
        static const f32 kFleeDist = [] {
          const char* v = std::getenv("ZM_DEV_FLEER");
          return v ? static_cast<f32>(std::atof(v)) : 1000.0f;
        }();
        if (std::sqrt(t.x * t.x + t.z * t.z) > kFleeDist) {
          const f32 px = b->current.pos.x, pz = b->current.pos.z;
          const f32 pl = std::max(1.0f, std::sqrt(px * px + pz * pz));
          f32 tx = -pz / pl, tz = px / pl;  // tangent at him
          if (tx * dir.x + tz * dir.z < 0.0f) {
            tx = -tx;
            tz = -tz;
          }
          t.x = px + tx * -g_cmd.steer_front * 0.8f;
          t.z = pz + tz * -g_cmd.steer_front * 0.8f;
          const f32 tl = std::sqrt(t.x * t.x + t.z * t.z);
          if (tl > kFleeDist * 0.85f) {
            t.x *= kFleeDist * 0.85f / tl;
            t.z *= kFleeDist * 0.85f / tl;
          }
        }
      }
      // round its body to the eye's side first
      if (ok && g_cmd.steer_front > 0.0f && !s_front_done) {
        cXyz dir(t.x - a->current.pos.x, 0.0f, t.z - a->current.pos.z);
        const f32 l = dir.abs();
        if (l > 1.0f) {
          t.x += dir.x / l * g_cmd.steer_front;
          t.z += dir.z / l * g_cmd.steer_front;
          via_front = true;
          // round the body, not through it: while he is more than 50 deg round
          // from that side, aim 50 deg further round on a circle as wide as the
          // side point's distance from the body
          const cXyz& c = a->current.pos;
          const s16 ang_p =
              cM_atan2s(b->current.pos.x - c.x, b->current.pos.z - c.z);
          const s16 ang_t = cM_atan2s(t.x - c.x, t.z - c.z);
          const s16 diff = static_cast<s16>(ang_t - ang_p);
          if (std::abs(static_cast<int>(diff)) > 0x2400) {
            const f32 r =
                std::max(500.0f, std::sqrt((t.x - c.x) * (t.x - c.x) +
                                           (t.z - c.z) * (t.z - c.z)));
            const s16 w =
                static_cast<s16>(ang_p + (diff > 0 ? 0x2400 : -0x2400));
            t.x = c.x + r * cM_ssin(w);
            t.z = c.z + r * cM_scos(w);
          }
        }
      }
    } else if (g_cmd.steer == 3) {
      ok = g_cmd.steer_n >= 0 && g_cmd.steer_n < 4;
      if (ok) {
        t = alink->field_0x354c[g_cmd.steer_n];
      }
    }
    camera_class* cam = ::dComIfGp_getCamera(::dComIfGp_getPlayerCameraID(0));
    if (ok && cam != nullptr) {
      const f32 dx = t.x - b->current.pos.x, dz = t.z - b->current.pos.z,
                d = std::sqrt(dx * dx + dz * dz);
      interface_of_controller_pad& pad = ::mDoCPd_c::getCpadInfo(PAD_1);
      if (via_front && d <= 80.0f) {
        s_front_done = true;
        ::zm::Dev("bosslab: steer round the body done at ({:.0f}, {:.0f})", t.x,
                  t.z);
      } else if (d <= g_cmd.steer_near) {
        if (g_cmd.steer_grab <= 0) {
          std::snprintf(s_steer_done, sizeof(s_steer_done), "%s",
                        g_cmd.steer_line);
        }
        pad.mMainStickPosX = pad.mMainStickPosY = pad.mMainStickValue = 0.0f;
        static int s_arr = 0;
        if (g_cmd.steer_grab <= 0 || (s_arr++ % 30) == 0) {
          ::zm::Dev("bosslab: steer arrived ({:.0f}, {:.0f}, {:.0f}) at {:.0f}",
                    t.x, t.y, t.z, d);
        }
      } else {
        const s16 a = static_cast<s16>(
            0x8000 + (cM_atan2s(dx, dz) - ::dCam_getControledAngleY(cam)));
        const f32 m = d > 250.0f ? 1.0f : 0.45f;
        pad.mMainStickPosX = m * cM_ssin(a);
        pad.mMainStickPosY = -m * cM_scos(a);
        pad.mMainStickValue = m;
        pad.mMainStickAngle = static_cast<s16>(
            cM_atan2s(pad.mMainStickPosX, -pad.mMainStickPosY));
        // (and from the next pad read on: TP's actors read the pad too)
        ::zm::g_lab_stick_x = pad.mMainStickPosX;
        ::zm::g_lab_stick_y = pad.mMainStickPosY;
        ::zm::g_lab_stick_frames = 2;
        static int s_st = 0;
        if ((s_st++ % 30) == 0) {
          ::zm::Dev(
              "bosslab: steering to ({:.0f}, {:.0f}, {:.0f}) at {:.0f} proc {} demo {}",
              t.x, t.y, t.z, d, static_cast<int>(b->mCurProc),
              static_cast<int>(alink->mDemo.getDemoMode()));
        }
      }
    }
  }
  static bool s_ob_hang_done = false;
  if (!g_cmd.ob_hang) {
    s_ob_hang_done = false;
  }
  if (g_cmd.ob_hang && !s_ob_hang_done) {
    if (::fopAc_ac_c* a = FindActor(::fpcNm_B_OB_e, -1, b->current.pos)) {
      s_ob_hang_done = true;
      ZmHookActorBossHang(b, static_cast<fopAc_ac_c*>(a));
      return;
    }
  }
  static char s_life_last[16] = {};
  if (g_cmd.life[0] != 0 && std::strcmp(g_cmd.life, s_life_last) != 0) {
    std::snprintf(s_life_last, sizeof(s_life_last), "%s", g_cmd.life);
    ::dComIfGs_setLife(static_cast<u16>(std::atoi(g_cmd.life)));
    ::zm::Dev("bosslab: life set to {}", std::atoi(g_cmd.life));
  }
  BossLabFight(b->current.pos, static_cast<int>(b->mCurProc));
  // dev: the WW hookshot's fire conditions while aiming
  // (checkNextActionHookshotReady)
  if (b->mCurProc == daPy_lk_c::daPyProc_HOOKSHOT_SUBJECT_e ||
      b->mCurProc == daPy_lk_c::daPyProc_HOOKSHOT_MOVE_e) {
    static int s_hd = 0;
    daHookshot_c* hs =
        static_cast<daHookshot_c*>(b->mActorKeepEquip.getActor());
    if (hs != nullptr && !hs->checkWait() && (s_hd % 3) == 0) {
      ::zm::Dev(
          "bosslab hook tip ({:.0f}, {:.0f}, {:.0f}) shot {} return {} pull {}",
          hs->current.pos.x, hs->current.pos.y, hs->current.pos.z,
          static_cast<int>(hs->checkShot() != 0),
          static_cast<int>(hs->checkReturn() != 0),
          static_cast<int>(hs->checkPull() != 0));
    }
    if ((s_hd++ % 6) == 0) {
      ::zm::Dev(
          "bosslab hook: button {} equip {:#x} ready {:#x} 355C {} 355E {} readyAnime {} wait {} shot {}",
          static_cast<int>(b->itemButton() != 0),
          static_cast<int>(b->mEquipItem), static_cast<int>(b->getReadyItem()),
          static_cast<int>(b->m355C), static_cast<int>(b->m355E),
          static_cast<int>(b->checkHookshotReadyAnime() != 0),
          hs ? static_cast<int>(hs->checkWait() != 0) : -1,
          hs ? static_cast<int>(hs->checkShot() != 0) : -1);
    }
  }
  if (g_cmd.hook_fire > 0.0f && g_cmd.aim_on && g_cmd.aims[0].act) {
    const Cmd::Aim& am = g_cmd.aims[0];
    bool dr_boss = false;
    ::fopAc_ac_c* a = g_cmd.dr_back ? BossLabDrback(b, &dr_boss)
                                    : FindActor(am.prof, am.n, b->current.pos,
                                                am.name[0] ? am.name : nullptr);
    static int s_hold = 0, s_rest = 0;
    const bool aim_proc =
        b->mCurProc == daPy_lk_c::daPyProc_HOOKSHOT_SUBJECT_e ||
        b->mCurProc == daPy_lk_c::daPyProc_HOOKSHOT_MOVE_e ||
        b->mCurProc == daPy_lk_c::daPyProc_ZM_SWIM_HOOK_e ||
        b->mCurProc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e;
    daHookshot_c* hs =
        aim_proc ? static_cast<daHookshot_c*>(b->mActorKeepEquip.getActor())
                 : nullptr;
    if (s_rest > 0) {
      --s_rest;
    }
    if (a == nullptr) {
      s_hold = 0;
    }
    if (a != nullptr && s_rest == 0) {
      const f32 d = (a->eyePos - b->current.pos).abs();
      const bool stat = !g_cmd.hook_stat || fopAcM_CheckStatus(a, 0x200000);
      const bool in =
          d < g_cmd.hook_fire && a->eyePos.y > g_cmd.hook_min_y && stat;
      if (g_cmd.hook_lock && (stat || aim_proc)) {
        ::zm::g_lab_hold |= PAD_TRIGGER_L;
      }
      const bool ready = hs != nullptr && hs->checkWait() && s_hold > 12;
      if (hs != nullptr && !hs->checkWait()) {
        s_hold = 0;  // (shot: nothing held)
      } else if (ready && in) {
        ::zm::Dev(
            "bosslab: hookshot let go - target {:.0f} away at ({:.0f}, {:.0f}, {:.0f})",
            d, a->eyePos.x, a->eyePos.y, a->eyePos.z);
        s_hold = 0;
        s_rest = 20;
      } else if (aim_proc || (d < g_cmd.hook_fire + 600.0f && stat)) {
        ++s_hold;
        ::zm::g_lab_hold |= dComIfGp_getSelectItem(0) == dItemNo_HOOKSHOT_e
                                ? PAD_BUTTON_X
                                : PAD_BUTTON_Y;
      }
    }
  }
  if (g_cmd.bow_fire > 0.0f) {
    ::fopAc_ac_c* a = FindActor(::fpcNm_B_MGN_e, -1, b->current.pos);
    static int s_bow_hold = 0, s_bow_rest = 0;
    if (s_bow_rest > 0) {
      --s_bow_rest;
    }
    if (a != nullptr && s_bow_rest == 0) {
      const ::daB_MGN_c* m = static_cast<const ::daB_MGN_c*>(a);
      const f32 d = (a->current.pos - b->current.pos).abs();
      if (b->mCurProc == daPy_lk_c::daPyProc_BOW_SUBJECT_e &&
          ++s_bow_hold > 24 && m->mActionMode == 2 && m->mMoveMode == 3 &&
          d < g_cmd.bow_fire) {
        ::zm::Dev(
            "bosslab: bow let go - Beast Ganon {:.0f} away, jewel ({:.0f}, {:.0f}, {:.0f})",
            d, a->eyePos.x, a->eyePos.y, a->eyePos.z);
        s_bow_hold = 0;
        s_bow_rest = 45;
      } else {
        if (b->mCurProc != daPy_lk_c::daPyProc_BOW_SUBJECT_e) {
          s_bow_hold = 0;
        }
        ::zm::g_lab_hold |= dComIfGp_getSelectItem(0) == dItemNo_BOW_e
                                ? PAD_BUTTON_X
                                : PAD_BUTTON_Y;
      }
    } else if (a == nullptr) {
      s_bow_hold = 0;
    }
  }
  // the aim
  const int proc = b->mCurProc;
  const bool aiming = proc == daPy_lk_c::daPyProc_BOOMERANG_SUBJECT_e ||
                      proc == daPy_lk_c::daPyProc_HOOKSHOT_SUBJECT_e ||
                      (proc == daPy_lk_c::daPyProc_HOOKSHOT_MOVE_e &&
                       b->mpAttnActorLockOn == nullptr) ||
                      proc == daPy_lk_c::daPyProc_BOW_SUBJECT_e ||
                      proc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e ||
                      (proc == daPy_lk_c::daPyProc_ZM_SWIM_HOOK_e &&
                       b->mpAttnActorLockOn == nullptr) ||
                      proc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_WALL_e ||
                      proc == daPy_lk_c::daPyProc_ZM_CROD_SUBJECT_e;
  static bool s_set = false;
  static int s_aim_f = 0, s_last_idx = -1;
  if (g_cmd.aim_on && aiming) {
    // (several targets: each for AIMSTEP frames from the aim's start, the last
    // one kept)
    const int idx =
        std::min(s_set ? s_aim_f++ / g_cmd.aim_step : 0, g_cmd.n_aims - 1);
    if (!s_set) {
      s_aim_f = 1, s_last_idx = -1;
    }
    const Cmd::Aim& am = g_cmd.aims[idx];
    cXyz t = am.pos;
    if (am.act) {
      bool dr_boss = false;
      ::fopAc_ac_c* a = g_cmd.dr_back
                            ? BossLabDrback(b, &dr_boss)
                            : FindActor(am.prof, am.n, b->current.pos,
                                        am.name[0] ? am.name : nullptr);
      if (a == nullptr) {
        if (g_cmd.dr_back && s_set) {
          g_zm_aim_pitch_set = 0x7FFF, s_set = false;
        }
        return;
      }
      t = a->eyePos;
      // Armogohma: her eye's collider itself (mCoreSph, joint 0x15; her
      // attention point is elsewhere)
      if (fopAcM_GetName(a) == ::fpcNm_B_GM_e) {
        const cXyz* c = static_cast<::b_gm_class*>(a)->mCoreSph.GetCP();
        // (closed / hit: TP moves it 20000 up)
        if (c != nullptr && c->y < 10000.0f) {
          t = *c;
        }
      }
      if (g_cmd.aim_lead > 0.0f) {
        static u32 s_lead_id = 0, s_lead_f = 0;
        static cXyz s_lead_last, s_lead_vel;
        const u32 now = static_cast<u32>(::g_Counter.mTimer);
        const bool same = s_lead_id == static_cast<u32>(fopAcM_GetID(a));
        if (same && now - s_lead_f == 1) {
          s_lead_vel = (t - s_lead_last) * 0.5f + s_lead_vel * 0.5f;
        } else if (!same || now - s_lead_f > 1) {
          s_lead_vel.set(0.0f, 0.0f, 0.0f);
        }
        s_lead_id = static_cast<u32>(fopAcM_GetID(a));
        s_lead_f = now;
        s_lead_last = t;
        t += s_lead_vel * ((t - b->current.pos).abs() / g_cmd.aim_lead);
      }
      t.y += am.dy;
    }
    if (idx != s_last_idx) {
      ::zm::Dev("bosslab: aim {} at ({:.0f}, {:.0f}, {:.0f}) proc {:#x}", idx,
                t.x, t.y, t.z, proc);
      s_last_idx = idx;
    }
    // (from about his eyes: standing 51.4 + 41.1 over his feet; hanging, his
    // attention point is at his hands)
    const bool hang = proc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e ||
                      proc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_WALL_e;
    const cXyz d = t - b->current.pos;
    const f32 up = d.y - (hang                                         ? -40.0f
                          : proc == daPy_lk_c::daPyProc_ZM_SWIM_HOOK_e ? 20.0f
                                                                       : 92.5f);
    b->shape_angle.y = b->current.angle.y = cM_atan2s(d.x, d.z);
    b->mBodyAngle.x =
        static_cast<s16>(-cM_atan2s(up, std::sqrt(d.x * d.x + d.z * d.z)));
    g_zm_aim_pitch_set = b->mBodyAngle.x;
    s_set = true;
  } else if (s_set) {
    g_zm_aim_pitch_set = 0x7FFF;
    s_set = false;
  }
}
