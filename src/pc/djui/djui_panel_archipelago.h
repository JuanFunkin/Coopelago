#pragma once
#include "djui.h"

void djui_panel_archipelago_create(struct DjuiBase* caller);
void djui_panel_archipelago_join_create(struct DjuiBase* caller);
// called once per frame: starts the game or opens the lobby list once the server accepts us
void djui_panel_archipelago_update(void);
