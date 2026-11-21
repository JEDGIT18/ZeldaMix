// Lab tools for the boss fight tests (agent BOSSES; lab only, nothing here runs without ZM_DEV_BOSSFILE).
// ZM_DEV_BOSSFILE=<file>: a command file re-read whenever it changes (every 10 frames); its lines:
//   AIM=x,y,z               while he aims an item (boomerang, hookshot, bow, clawshot hang) it points there,
//   AIM=@prof,n[,dy]        or at TP actor profile `prof` (hex) - n-th one found (-1 = nearest), dy above its eye
//   AIM=#Name,n[,dy]        (or by its process name, e.g. #E_mb)
//   AIM=a;b;c               several targets (up to 4) in turn, each for AIMSTEP=frames (default 20), the last kept
//   AIM=off
//   POS=x,y,z[,yawDeg]      put him there (once per change of the line; TP Link too)
//   FACE=@prof,n            turn him to face that actor (once per change); FACE=x,y,z a point
//   FMCHAIN                 trace TP's chain ends near Link every 30 frames (Fyrus, chain switches)
//   LIST=prof               trace every actor of that profile (id, pos, eye, health) once per change
//   TRACE=prof[,frames]     trace that actor's pos / health every `frames` (default 15) frames
// The aim is what a player's stick would do (the action itself is his own: his item, TP's reactions); it only spares
// pad scripts the aiming by trial.
namespace zm_bosslab {
struct Cmd {
    struct Aim {
        bool act = false;
        cXyz pos;
        int prof = 0, n = -1;
        f32 dy = 0.0f;
        char name[16] = {};
    } aims[4];
    int nAims = 0, aimStep = 20;
    bool aimOn = false;
    char pos[96] = {}, face[64] = {}, list[32] = {}, trace[48] = {};
    int traceProf = 0, traceEvery = 15;
    bool fmChain = false;
};
Cmd g_cmd;
char g_lastPos[96] = {}, g_lastFace[64] = {}, g_lastList[32] = {};

struct Find {
    int prof, n, i;
    const char* name;
    const cXyz* from;
    f32 best;
    ::fopAc_ac_c* a;
};
::fopAc_ac_c* find_actor(int prof, int n, const cXyz& from, const char* name = nullptr) {
    Find f{prof, n, 0, name, &from, 1e30f, nullptr};
    ::fopAcIt_Judge([](void* ac, void* d) -> void* {
        Find* f = (Find*)d;
        ::fopAc_ac_c* a = (::fopAc_ac_c*)ac;
        if (a == nullptr || !fopAcM_IsActor(a)) return nullptr;
        if (f->name != nullptr) {
            const char* nm = ::fopAcM_getProcNameString(a);
            if (nm == nullptr || std::strcmp(nm, f->name) != 0) return nullptr;
        } else if (fopAcM_GetName(a) != f->prof) {
            return nullptr;
        }
        if (f->n < 0) {
            const f32 dd = (a->current.pos - *f->from).abs();
            if (dd < f->best) f->best = dd, f->a = a;
        } else if (f->i++ == f->n) {
            f->a = a;
        }
        return nullptr;
    }, &f);
    return f.a;
}

void read_file(const char* path) {
    FILE* f = std::fopen(path, "r");
    if (f == nullptr) return;
    Cmd c;
    char line[160];
    while (std::fgets(line, sizeof(line), f)) {
        line[std::strcspn(line, "\r\n")] = 0;
        if (std::strncmp(line, "AIM=", 4) == 0) {
            const char* v = line + 4;
            if (std::strcmp(v, "off") == 0) continue;
            char buf[160];
            std::snprintf(buf, sizeof(buf), "%s", v);
            for (char* t = std::strtok(buf, ";"); t != nullptr && c.nAims < 4; t = std::strtok(nullptr, ";")) {
                Cmd::Aim& a = c.aims[c.nAims];
                bool ok;
                if (t[0] == '@') ok = (a.act = std::sscanf(t + 1, "%x,%d,%f", &a.prof, &a.n, &a.dy) >= 1);
                else if (t[0] == '#') ok = (a.act = std::sscanf(t + 1, "%15[^,],%d,%f", a.name, &a.n, &a.dy) >= 1);
                else ok = std::sscanf(t, "%f,%f,%f", &a.pos.x, &a.pos.y, &a.pos.z) == 3;
                if (ok) c.nAims++;
            }
            c.aimOn = c.nAims > 0;
        } else if (std::strncmp(line, "AIMSTEP=", 8) == 0) {
            c.aimStep = std::max(1, std::atoi(line + 8));
        } else if (std::strncmp(line, "POS=", 4) == 0) {
            std::snprintf(c.pos, sizeof(c.pos), "%s", line + 4);
        } else if (std::strncmp(line, "FACE=", 5) == 0) {
            std::snprintf(c.face, sizeof(c.face), "%s", line + 5);
        } else if (std::strncmp(line, "LIST=", 5) == 0) {
            std::snprintf(c.list, sizeof(c.list), "%s", line + 5);
        } else if (std::strncmp(line, "FMCHAIN", 7) == 0) {
            c.fmChain = true;
        } else if (std::strncmp(line, "TRACE=", 6) == 0) {
            std::snprintf(c.trace, sizeof(c.trace), "%s", line + 6);
            std::sscanf(c.trace, "%x,%d", &c.traceProf, &c.traceEvery);
            if (c.traceEvery <= 0) c.traceEvery = 15;
        }
    }
    std::fclose(f);
    g_cmd = c;
}

void trace_actor(const char* what, ::fopAc_ac_c* a) {
    ::zm::dev("bosslab: {} {:#x} id {} at ({:.0f}, {:.0f}, {:.0f}) eye ({:.0f}, {:.0f}, {:.0f}) health {} room {}", what,
        int(fopAcM_GetName(a)), int(fopAcM_GetID(a)), a->current.pos.x, a->current.pos.y, a->current.pos.z, a->eyePos.x,
        a->eyePos.y, a->eyePos.z, int(a->health), int(fopAcM_GetRoomNo(a)));
}
}  // namespace zm_bosslab

// each TP boss / miniboss in the scene: its own fight counters (the Hero's Charm's table, ww/tp_charm_boss.cpp), traced
// on every change
void boss_progress_trace() {
    struct Seen {
        u32 id;
        char src[96];
        int st;
    };
    static Seen s_seen[8];
    ::fopAcIt_Judge([](void* ac, void*) -> void* {
        ::fopAc_ac_c* a = (::fopAc_ac_c*)ac;
        if (a == nullptr || !fopAcM_IsActor(a) || ::zm::charm_boss_rank(fopAcM_GetName(a)) < 0) return nullptr;
        ::zm::CharmBoss info;
        if (!::zm::charm_boss_info(a, &info)) return nullptr;
        const u32 id = fopAcM_GetID(a);
        const int st = (info.begun ? 1 : 0) | (info.beaten ? 2 : 0) | (info.arena ? 4 : 0);
        Seen* slot = nullptr;
        for (Seen& e : s_seen)
            if (e.id == id) slot = &e;
        if (slot == nullptr)
            for (Seen& e : s_seen)
                if (e.id == 0) {
                    slot = &e;
                    break;
                }
        if (slot == nullptr) slot = &s_seen[0];
        if (slot->id != id || slot->st != st || std::strcmp(slot->src, info.src) != 0) {
            ::zm::dev("boss: {:#x} id {} {} -> fill {:.2f} begun {} beaten {} arena {}", int(fopAcM_GetName(a)), id, info.src, info.fill,
                      int(info.begun), int(info.beaten), int(info.arena));
            slot->id = id;
            slot->st = st;
            std::snprintf(slot->src, sizeof(slot->src), "%s", info.src);
        }
        return nullptr;
    }, nullptr);
}

void ww_lab_boss(::daAlink_c* alink) {
    using namespace zm_bosslab;
    static const char* s_path = std::getenv("ZM_DEV_BOSSFILE");
    if (s_path == nullptr) return;
    boss_progress_trace();
    static int s_poll = 0;
    static long long s_mtime = -1;
    if ((s_poll++ % 10) == 0) {
        struct _stat64 st;
        const long long m = _stat64(s_path, &st) == 0 ? (long long)st.st_mtime * 1000 + (long long)st.st_size : -2;
        if (m != s_mtime) {
            s_mtime = m;
            read_file(s_path);
            ::zm::dev("bosslab: file read (aims {} step {} pos '{}' face '{}' list '{}' trace '{}')", g_cmd.nAims, g_cmd.aimStep, g_cmd.pos,
                      g_cmd.face, g_cmd.list, g_cmd.trace);
        }
    }
    daPy_lk_c* b = daPy_getPlayerLinkActorClass();
    if (b == nullptr) return;
    if (std::strcmp(g_cmd.pos, g_lastPos) != 0) {
        std::snprintf(g_lastPos, sizeof(g_lastPos), "%s", g_cmd.pos);
        cXyz p;
        f32 yaw = -1.0f;
        if (std::sscanf(g_cmd.pos, "%f,%f,%f,%f", &p.x, &p.y, &p.z, &yaw) >= 3) {
            b->current.pos = b->old.pos = p;
            alink->current.pos = alink->old.pos = p;
            if (yaw >= 0.0f) b->shape_angle.y = b->current.angle.y = alink->shape_angle.y = alink->current.angle.y = s16(yaw * 182.044f);
            ::zm::dev("bosslab: moved to ({:.0f}, {:.0f}, {:.0f}) yaw {:.0f}", p.x, p.y, p.z, yaw);
        }
    }
    if (std::strcmp(g_cmd.face, g_lastFace) != 0) {
        std::snprintf(g_lastFace, sizeof(g_lastFace), "%s", g_cmd.face);
        int prof = 0, n = -1;
        cXyz fp;
        if (g_cmd.face[0] != '@' && std::sscanf(g_cmd.face, "%f,%f,%f", &fp.x, &fp.y, &fp.z) == 3) {
            const s16 y = cM_atan2s(fp.x - b->current.pos.x, fp.z - b->current.pos.z);
            b->shape_angle.y = b->current.angle.y = alink->shape_angle.y = alink->current.angle.y = y;
            ::zm::dev("bosslab: faced ({:.0f}, {:.0f}, {:.0f}) from ({:.0f}, {:.0f}, {:.0f})", fp.x, fp.y, fp.z, b->current.pos.x, b->current.pos.y,
                      b->current.pos.z);
        } else if (g_cmd.face[0] == '@' && std::sscanf(g_cmd.face + 1, "%x,%d", &prof, &n) >= 1) {
            if (::fopAc_ac_c* a = find_actor(prof, n, b->current.pos)) {
                const s16 y = cM_atan2s(a->current.pos.x - b->current.pos.x, a->current.pos.z - b->current.pos.z);
                b->shape_angle.y = b->current.angle.y = alink->shape_angle.y = alink->current.angle.y = y;
                trace_actor("faced", a);
            }
        }
    }
    if (std::strcmp(g_cmd.list, g_lastList) != 0) {
        std::snprintf(g_lastList, sizeof(g_lastList), "%s", g_cmd.list);
        int prof = 0;
        if (std::sscanf(g_cmd.list, "%x", &prof) == 1) {
            for (int i = 0; i < 32; i++) {
                ::fopAc_ac_c* a = find_actor(prof, i, b->current.pos);
                if (a == nullptr) break;
                trace_actor("list", a);
            }
        }
    }
    static int s_tf = 0;
    static int s_fc = 0;
    if (g_cmd.fmChain && (s_fc++ % 30) == 0) {  // TP's chain ends near Link (Fyrus's legs, chain switches): setFmChainPos fills them
        ::zm::dev("bosslab: chain ends ({:.0f}, {:.0f}, {:.0f}) ({:.0f}, {:.0f}, {:.0f}) ({:.0f}, {:.0f}, {:.0f}) ({:.0f}, {:.0f}, {:.0f}) held {}",
                  alink->field_0x354c[0].x, alink->field_0x354c[0].y, alink->field_0x354c[0].z, alink->field_0x354c[1].x,
                  alink->field_0x354c[1].y, alink->field_0x354c[1].z, alink->field_0x354c[2].x, alink->field_0x354c[2].y,
                  alink->field_0x354c[2].z, alink->field_0x354c[3].x, alink->field_0x354c[3].y, alink->field_0x354c[3].z,
                  int(alink->field_0x2fa3));
    }
    if (g_cmd.traceProf != 0 && (++s_tf % g_cmd.traceEvery) == 0) {
        for (int i = 0; i < 8; i++) {
            ::fopAc_ac_c* a = find_actor(g_cmd.traceProf, i, b->current.pos);
            if (a == nullptr) break;
            trace_actor("trace", a);
        }
    }
    // the aim
    const int proc = b->mCurProc;
    const bool aiming = proc == daPy_lk_c::daPyProc_BOOMERANG_SUBJECT_e || proc == daPy_lk_c::daPyProc_HOOKSHOT_SUBJECT_e ||
                        proc == daPy_lk_c::daPyProc_BOW_SUBJECT_e || proc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e ||
                        proc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_WALL_e;
    static bool s_set = false;
    static int s_aimF = 0, s_lastIdx = -1;
    if (g_cmd.aimOn && aiming) {
        // (several targets: each for AIMSTEP frames from the aim's start, the last one kept)
        const int idx = std::min(s_set ? s_aimF++ / g_cmd.aimStep : 0, g_cmd.nAims - 1);
        if (!s_set) s_aimF = 1, s_lastIdx = -1;
        const Cmd::Aim& am = g_cmd.aims[idx];
        cXyz t = am.pos;
        if (am.act) {
            ::fopAc_ac_c* a = find_actor(am.prof, am.n, b->current.pos, am.name[0] ? am.name : nullptr);
            if (a == nullptr) return;
            t = a->eyePos;
            t.y += am.dy;
        }
        if (idx != s_lastIdx) {
            ::zm::dev("bosslab: aim {} at ({:.0f}, {:.0f}, {:.0f}) proc {:#x}", idx, t.x, t.y, t.z, proc);
            s_lastIdx = idx;
        }
        // (from about his eyes: standing 51.4 + 41.1 over his feet; hanging, his attention point is at his hands)
        const bool hang = proc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e || proc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_WALL_e;
        const cXyz d = t - b->current.pos;
        const f32 up = d.y - (hang ? -40.0f : 92.5f);
        b->shape_angle.y = b->current.angle.y = cM_atan2s(d.x, d.z);
        b->mBodyAngle.x = s16(-cM_atan2s(up, std::sqrt(d.x * d.x + d.z * d.z)));
        g_zmAimPitchSet = b->mBodyAngle.x;
        s_set = true;
    } else if (s_set) {
        g_zmAimPitchSet = 0x7FFF;
        s_set = false;
    }
}
