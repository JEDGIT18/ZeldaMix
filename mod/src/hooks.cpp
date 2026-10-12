// Hooks on TP's player (daAlink_c). See sheets/hooks.json.

#include "mod.hpp"

#include "link/hd_link.hpp"
#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"

DEFINE_HOOK(&daAlink_c::execute, AlinkExecute);
DEFINE_HOOK(&daAlink_c::draw, AlinkDraw);

namespace zm {
void dump_tp_link_materials(daAlink_c* link);
namespace {

int g_executeFrames = 0;

// True while WW Link stands in for TP Link (human form only; wolf form stays TP's).
bool ww_active(daAlink_c* link) { return hd_link_ready() && !link->checkWolf(); }

void on_alink_execute_post(ModContext*, void* args, void*, void*) {
    daAlink_c* link = mods::arg<daAlink_c*>(args, 0);
    if (g_executeFrames++ == 0) {
        mods::log::info("daAlink_c::execute reached: Link at ({:.1f}, {:.1f}, {:.1f})", link->current.pos.x,
            link->current.pos.y, link->current.pos.z);
    }
    dump_tp_link_materials(link);
    if (ww_active(link)) {
        g_hdLink.choose_anim_from(link);
        g_hdLink.calc(link);
    }
}

void on_alink_draw_replace(ModContext*, void* args, void* retval, void*) {
    daAlink_c* link = mods::arg<daAlink_c*>(args, 0);
    int result = 1;
    if (ww_active(link)) {
        g_hdLink.draw(link);
    } else {
        result = AlinkDraw::g_orig(link);
    }
    if (retval) *static_cast<int*>(retval) = result;
}

}  // namespace

ModResult install_hooks(ModError* error) {
    if (mods::hook::add_post<AlinkExecute>(on_alink_execute_post) != MOD_OK) {
        return mods::set_error(error, MOD_ERROR, "could not hook daAlink_c::execute");
    }
    if (mods::hook::replace<AlinkDraw>(on_alink_draw_replace) != MOD_OK) {
        return mods::set_error(error, MOD_ERROR, "could not hook daAlink_c::draw");
    }
    return MOD_OK;
}

}  // namespace zm
