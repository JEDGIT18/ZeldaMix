#ifndef ZELDAMIX_MOD_H_
#define ZELDAMIX_MOD_H_

#include "mods/service.hpp"
#include "mods/svc/config.h"
#include "mods/svc/hook.h"
#include "mods/svc/host.h"
#include "mods/svc/log.hpp"
#include "mods/svc/ui.h"

#include <string>

#include <fmt/format.h>

extern const LogService* svc_log;
extern const ConfigService* svc_config;
extern const HookService* svc_hook;
extern const HostService* svc_host;
extern const UiService* svc_ui;

namespace zm {

extern ConfigVarHandle g_cvarGameDir;
std::string config_string(ConfigVarHandle var);

// hooks.cpp
ModResult install_hooks(ModError* error);

// panel.cpp
void panel_register();

// state.cpp: per-frame work (asset conversion progress, mode switching) and
// teardown.
void frame_update();
void shutdown();
std::string hd_cache_dir();
bool hd_link_ready();

// devlog.cpp: developer trace written straight to <mod data dir>/dev.log, one
// flushed line each, so it can be read while the game runs (the game's own log
// is buffered and lags by minutes).
void dev_write(const std::string& line);
template <class... A>
void dev(fmt::format_string<A...> f, A&&... a) {
  dev_write(fmt::format(f, std::forward<A>(a)...));
}

}  // namespace zm

#endif  // ZELDAMIX_MOD_H_
