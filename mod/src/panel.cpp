// The mod's panel in Dusklight's Mods menu: where the player points at their
// Wind Waker HD folder.

#include "mod.hpp"

namespace zm {
namespace {

// Builds the panel's contents (Dusklight's build callback): one folder picker
// bound to the wwhdGameDir setting.
ModResult build_panel(ModContext* ctx, UiElementHandle pane, void*, ModError*) {
  svc_ui->pane_add_section(ctx, pane, "Wind Waker HD");
  UiControlDesc dir = UI_CONTROL_DESC_INIT;
  dir.kind = UI_CONTROL_FILE_PICKER;
  dir.label = "Wind Waker HD folder (code, content, meta)";
  dir.binding = UI_BINDING_CONFIG_VAR;
  dir.config_var = g_cvar_game_dir;
  dir.directory_mode = true;
  dir.tooltip =
      "Your own Wind Waker HD dump (Wii U, USA or Europe, version 0). Link's model and animations are read from it.";
  svc_ui->pane_add_control(ctx, pane, &dir, nullptr);
  return MOD_OK;
}

}  // namespace

void panel_register() {
  UiModsPanelDesc desc = UI_MODS_PANEL_DESC_INIT;
  desc.build = build_panel;
  svc_ui->register_mods_panel(mod_ctx, &desc);
}

}  // namespace zm
