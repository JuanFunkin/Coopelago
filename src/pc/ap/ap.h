#ifndef AP_H
#define AP_H

#include <stdbool.h>
#include <stdint.h>

// Archipelago support for SM64 Coopelago.

#define AP_GAME_NAME "SM64 Coopelago"
#define AP_BASE_ID 6464000

// item offsets from AP_BASE_ID
#define AP_ITEM_STAR 0
#define AP_ITEM_BASEMENT_KEY 178
#define AP_ITEM_SECOND_FLOOR_KEY 179
#define AP_ITEM_PROGRESSIVE_KEY 180
#define AP_ITEM_WING_CAP 181
#define AP_ITEM_METAL_CAP 182
#define AP_ITEM_VANISH_CAP 183
#define AP_ITEM_1UP 184
#define AP_ITEM_DOUBLE_JUMP 185
#define AP_ITEM_TRIPLE_JUMP 186
#define AP_ITEM_LONG_JUMP 187
#define AP_ITEM_BACKFLIP 188
#define AP_ITEM_SIDE_FLIP 189
#define AP_ITEM_WALL_KICK 190
#define AP_ITEM_DIVE 191
#define AP_ITEM_GROUND_POUND 192
#define AP_ITEM_KICK 193
#define AP_ITEM_CLIMB 194
#define AP_ITEM_LEDGE_GRAB 195
#define AP_ITEM_SWIM 196
#define AP_ITEM_CARRY 197
#define AP_ITEM_CANNON 200 // + course - 1

enum ApStatus {
    AP_OFF,
    AP_CONNECTING,
    AP_READY,     // logged in
    AP_REFUSED,
    AP_LOST,      // was ready, reconnecting
    AP_FAILED,
};

void ap_connect(const char* server, const char* slot, const char* password);
void ap_disconnect(void);
void ap_update(void);

// sends a chat message or "!" command to the multiworld; false when not connected
bool ap_say(const char* text);
void ap_set_solo(bool solo);
bool ap_is_solo(void);
// true when playing alone: the game chat is also the Archipelago chat
bool ap_solo_chat(void);

enum ApStatus ap_status(void);
const char* ap_status_text(void);
// true from the first successful login until ap_disconnect()
bool ap_active(void);
// NULL when playing vanilla Super Mario 64
const char* ap_romhack(void);
// true when the vanilla logic (items replacing stars, keys, caps) applies
bool ap_vanilla(void);
const char* ap_save_filename(void);

bool ap_has_move(int item);
int ap_star_count(void);
uint32_t ap_filter_save_flags(uint32_t flags);
bool ap_cannon_unlocked(int courseNum);
int ap_door_cost(int vanillaStars);
bool ap_location_checked(int offset);

void ap_on_star(int courseNum, int starIndex, int levelNum);
void ap_on_coins(int courseNum, int numCoins);
void ap_on_cap_switch(int capType);
void ap_on_cannon_buddy(int courseNum);
void ap_on_grand_star(void);
void ap_on_death(void);
void ap_remap_warp(int curLevel, int16_t* destLevel, int16_t* destArea, int16_t* destNode);

#endif
