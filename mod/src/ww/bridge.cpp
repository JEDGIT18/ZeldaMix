// The bridge between Wind Waker Link's code (namespace ww) and Twilight Princess: identity (the WW
// body acts through daAlink_c), WW-only story flags, particle and sound routing, and handoff requests.

#include <bitset>

#include "mod.hpp"  // before the game headers: they break fmt otherwise
#include "ww/compat/pre.hpp"

namespace zm {

namespace {
daAlink_c* g_alink = nullptr;         // TP's player while WW Link is active
const void* g_wwBody = nullptr;       // the ww::daPy_lk_c instance
std::bitset<0x10000> g_wwEventBits;   // WW story flags (never TP's save)
bool g_handoffRequested = false;
const char* g_handoffWhy = "";
}  // namespace

void ww_bridge_set(daAlink_c* alink, const void* wwBody) {
    g_alink = alink;
    g_wwBody = wwBody;
}

fopAc_ac_c* ww_tp_actor(const void* actor) {
    if (actor != nullptr && actor == g_wwBody && g_alink != nullptr) return g_alink;
    return (fopAc_ac_c*)actor;
}

fopAc_ac_c* ww_player(int idx) {
    fopAc_ac_c* p = ::dComIfGp_getPlayer(idx);
    if (p != nullptr && p == g_alink && g_wwBody != nullptr) return (fopAc_ac_c*)g_wwBody;
    return p;
}

bool ww_event_bit(u16 flag) { return g_wwEventBits.test(flag); }
void ww_set_event_bit(u16 flag, bool on) { g_wwEventBits.set(flag, on); }

void ww_request_handoff(const char* why) {
    g_handoffRequested = true;
    g_handoffWhy = why;
}

bool ww_take_handoff_request(const char** why) {
    const bool r = g_handoffRequested;
    if (why) *why = g_handoffWhy;
    g_handoffRequested = false;
    return r;
}

int ww_msg_status(const void*) { return 0; }

// Effects table (sheets/effects.json): WW particle IDs -> TP effects. Empty so far: nothing plays.
JPABaseEmitter* ww_particle(u16, const cXyz*, const csXyz*, const cXyz*) { return nullptr; }

// Sounds table (sheets/sounds.json): WW JA_SE_* -> TP Z2 sounds. Empty so far: silent.
void ww_sound(u32, const Vec*, u32, s8) {}
void ww_voice(u32, const Vec*) {}

}  // namespace zm
