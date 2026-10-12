#pragma once

#include "mods/service.hpp"
#include "mods/svc/config.h"
#include "mods/svc/hook.h"
#include "mods/svc/host.h"
#include "mods/svc/log.hpp"
#include "mods/svc/ui.h"

#include <string>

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

// state.cpp: per-frame work (asset conversion progress, mode switching) and teardown.
void frame_update();
void shutdown();
std::string hd_cache_dir();
bool hd_link_ready();

}  // namespace zm
