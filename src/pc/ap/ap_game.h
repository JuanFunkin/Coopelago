#ifndef AP_GAME_H
#define AP_GAME_H

#include <stdbool.h>
#include <stdint.h>

// The part of the Archipelago client that talks to the game.

void ap_game_update(void);
void ap_game_dirty(void);
void ap_game_session_end(void);
// popup for things the player must notice
void ap_game_warn(const char* text);
void ap_game_message(const char* text);
void ap_game_add_life(void);
bool ap_game_kill_mario(void);
uint32_t ap_game_save_flags(uint32_t flags, bool key1, bool key2, bool wing, bool metal, bool vanish);
int ap_game_key_location(int levelNum);
bool ap_game_is_final_level(int levelNum);

// provided by ap.c
void ap_game_romhack_progress(int stars);
void ap_game_mips_costs(int* first, int* second);
int ap_game_area_destination(int entrance);

#endif
