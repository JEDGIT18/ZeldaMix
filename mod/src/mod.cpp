// ZeldaMix: Wind Waker Link in Twilight Princess (Dusklight native mod).
//
// Entry point: config, hooks on daAlink_c, and the per-frame update that runs
// the first-launch asset conversion. The Wind Waker side lives in ww/
// (zeldaret/tww player code) and the HD asset converter in hd/.

#include "mod.hpp"

#include "gen/sheets.gen.hpp"

DEFINE_MOD();
IMPORT_SERVICE(LogService, svc_log);
IMPORT_SERVICE(ConfigService, svc_config);
IMPORT_SERVICE(HookService, svc_hook);
IMPORT_SERVICE(HostService, svc_host);
IMPORT_SERVICE(UiService, svc_ui);

namespace zm {

ConfigVarHandle g_cvar_game_dir = 0;

std::string config_string(ConfigVarHandle var) {
  size_t len = 0;
  if (svc_config->get_string(mod_ctx, var, nullptr, 0, &len) != MOD_OK ||
      len == 0) {
    return {};
  }
  // <string> comes from mod.hpp: no standard-header block (exception 1).
  // NOLINTNEXTLINE(build/include_what_you_use)
  std::string s(len, '\0');
  svc_config->get_string(mod_ctx, var, s.data(), s.size() + 1, &len);
  s.resize(len);
  return s;
}

}  // namespace zm

extern "C" {

// Called by Dusklight when the mod loads: registers the WWHD folder setting,
// installs the hooks and adds the panel. Any failure is returned in `error`.
MOD_EXPORT ModResult mod_initialize(ModError* error) {
  ConfigVarDesc desc = CONFIG_VAR_DESC_INIT;
  desc.name = "wwhdGameDir";
  desc.type = CONFIG_VAR_STRING;
  desc.default_string = "";
  if (svc_config->register_var(mod_ctx, &desc, &zm::g_cvar_game_dir) !=
      MOD_OK) {
    return mods::set_error(error, MOD_ERROR, "could not register wwhdGameDir");
  }

  if (ModResult r = zm::install_hooks(error); r != MOD_OK) {
    return r;
  }
  zm::panel_register();

  mods::log::info("ZeldaMix loaded: {} sheet stages, WWHD folder '{}'",
                  std::size(zm::sheets::kStagesAll),
                  zm::config_string(zm::g_cvar_game_dir));
  return MOD_OK;
}

// Called by Dusklight once per frame.
MOD_EXPORT ModResult mod_update(ModError* error) {
  zm::frame_update();
  return MOD_OK;
}

// Called by Dusklight before the mod is unloaded.
MOD_EXPORT ModResult mod_shutdown(ModError* error) {
  zm::shutdown();
  return MOD_OK;
}
}
