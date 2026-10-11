// Hooks on TP's player (daAlink_c). See sheets/hooks.json.

#include "mod.hpp"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"

DEFINE_HOOK(&daAlink_c::execute, AlinkExecute);
DEFINE_HOOK(&daAlink_c::draw, AlinkDraw);

namespace zm {
namespace {

int g_executeFrames = 0;

HookAction on_alink_execute_pre(ModContext*, void* args, void*, void*) {
    if (g_executeFrames++ == 0) {
        daAlink_c* link = mods::arg<daAlink_c*>(args, 0);
        mods::log::info("daAlink_c::execute reached: Link at ({:.1f}, {:.1f}, {:.1f})",
            link->current.pos.x, link->current.pos.y, link->current.pos.z);
    }
    return HOOK_CONTINUE;
}

}  // namespace

ModResult install_hooks(ModError* error) {
    if (mods::hook::add_pre<AlinkExecute>(on_alink_execute_pre) != MOD_OK) {
        return mods::set_error(error, MOD_ERROR, "could not hook daAlink_c::execute");
    }
    return MOD_OK;
}

}  // namespace zm
