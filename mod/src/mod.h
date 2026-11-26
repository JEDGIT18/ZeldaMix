// What every part of the mod shares: Dusklight's services, the WWHD folder
// setting, the entry points of the top-level files and the dev.log trace.
#ifndef ZELDAMIX_MOD_H_
#define ZELDAMIX_MOD_H_

#include "mods/service.hpp"
#include "mods/svc/config.h"
#include "mods/svc/hook.h"
#include "mods/svc/host.h"
#include "mods/svc/log.hpp"
#include "mods/svc/ui.h"

#include <string>
#include <utility>

#include <fmt/format.h>

// Dusklight's services, imported in mod.cc (IMPORT_SERVICE) and valid from
// mod_initialize on.
extern const LogService* svc_log;
extern const ConfigService* svc_config;
extern const HookService* svc_hook;
extern const HostService* svc_host;
extern const UiService* svc_ui;

namespace zm {

// The config setting "wwhdGameDir": the player's Wind Waker HD folder, set in
// the mod's panel. Registered by mod_initialize.
extern ConfigVarHandle g_cvar_game_dir;
// Returns the string value of a config setting; empty if unset or unreadable.
std::string ConfigString(ConfigVarHandle var);

// tp_player_hooks.cc
// Installs every hook of the mod. On failure returns the error, with `error`
// filled in, and the mod does not load.
ModResult InstallHooks(ModError* error);

// mods_menu_panel.cc
// Adds the mod's panel (the WWHD folder picker) to Dusklight's Mods menu.
void PanelRegister();

// mod_state.cc: per-frame work (asset conversion progress, mode switching) and
// teardown.
// Runs once per frame (mod_update): starts the HD conversion when the folder is
// set and the cache is not current, reports its end, then loads HD Link.
void FrameUpdate();
// Waits for a running conversion, then frees WW Link's body, his resources and
// HD Link (mod_shutdown).
void Shutdown();
// Returns the converted HD cache folder (<mod data dir>/wwhd_link); empty if
// the host gives no data folder.
std::string HdCacheDir();
// Returns whether HD Link's model is loaded. Until then TP's own code runs
// Link.
bool HdLinkReady();

// dev_tools/dev_log.cc: developer trace written straight to <mod data
// dir>/dev.log, one flushed line each, so it can be read while the game runs
// (the game's own log is buffered and lags by minutes). Writes one line to
// dev.log, stamped with the seconds since the mod loaded. Safe from any thread;
// does nothing if the file cannot be opened.
void DevWrite(const std::string& line);
// Formats like fmt::format and writes the result with DevWrite.
template <class... A>
void Dev(fmt::format_string<A...> f, A&&... a) {
  DevWrite(fmt::format(f, std::forward<A>(a)...));
}

}  // namespace zm

#endif  // ZELDAMIX_MOD_H_
