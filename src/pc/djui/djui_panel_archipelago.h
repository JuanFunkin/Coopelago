#pragma once
#include "djui.h"
#include "pc/mods/mod.h"

void djui_panel_archipelago_create(struct DjuiBase* caller);
void djui_panel_archipelago_join_create(struct DjuiBase* caller);
// called once per frame: starts the game or opens the lobby list once the server accepts us
void djui_panel_archipelago_update(void);
// Archipelago chat of a coop game, opened from the pause menu
void djui_panel_archipelago_chat_create(struct DjuiBase* caller);
// while in an Archipelago game only Character Select mods are offered
bool djui_panel_archipelago_mod_allowed(struct Mod* mod);
// hosts again keeping the solo / coop choice of this Archipelago session
void djui_panel_archipelago_rehost(void);
