#include <stdio.h>

#include "types.h"
#include "sm64.h"
#include "level_table.h"
#include "course_table.h"
#include "game/save_file.h"
#include "game/level_update.h"
#include "game/area.h"
#include "game/hardcoded.h"
#include "game/print.h"
#include "pc/network/network.h"
#include "pc/djui/djui.h"
#include "pc/djui/djui_chat_message.h"
#include "pc/djui/djui_popup.h"
#include "ap_chat.h"
#include "pc/djui/djui_panel_main.h"

#include "ap.h"
#include "ap_game.h"

static bool sDirty = false;
static bool sLoaded = false;
static u32 sPrevMips1 = 15, sPrevMips2 = 50;
static int sExitEntrance = 0; // entrance slot used to get into the current course

static bool in_game(void) {
    return gNetworkType != NT_NONE && !gDjuiInMainMenu;
}

void ap_game_dirty(void) { sDirty = true; }

bool ap_solo_chat(void) {
    return ap_active() && ap_is_solo() && network_player_connected_count() <= 1;
}

static void show_in_game_chat(const char* line) {
    djui_chat_message_create(line);
}

void ap_game_message(const char* text) {
    if (!text) { return; }
    printf("Archipelago: %s\n", text);
    // playing together, Archipelago has its own chat in the pause menu
    ap_chat_add(text, in_game() && ap_solo_chat() ? show_in_game_chat : NULL);
}

void ap_game_warn(const char* text) {
    if (in_game() && !ap_solo_chat()) { djui_popup_create(text, 2); }
}

void ap_game_add_life(void) {
    if (in_game() && gMarioStates[0].numLives < 100) { gMarioStates[0].numLives++; }
}

bool ap_game_kill_mario(void) {
    if (!in_game() || !gMarioStates[0].marioObj || gMarioStates[0].action & ACT_GROUP_CUTSCENE) { return false; }
    gMarioStates[0].health = 0xFF;
    gMarioStates[0].hurtCounter = 1;
    return true;
}

uint32_t ap_game_save_flags(uint32_t flags, bool key1, bool key2, bool wing, bool metal, bool vanish) {
    flags &= ~(SAVE_FLAG_HAVE_KEY_1 | SAVE_FLAG_HAVE_KEY_2 | SAVE_FLAG_HAVE_WING_CAP |
               SAVE_FLAG_HAVE_METAL_CAP | SAVE_FLAG_HAVE_VANISH_CAP);
    if (key1) { flags |= SAVE_FLAG_HAVE_KEY_1; }
    if (key2) { flags |= SAVE_FLAG_HAVE_KEY_2; }
    if (wing) { flags |= SAVE_FLAG_HAVE_WING_CAP; }
    if (metal) { flags |= SAVE_FLAG_HAVE_METAL_CAP; }
    if (vanish) { flags |= SAVE_FLAG_HAVE_VANISH_CAP; }
    return flags;
}

int ap_game_key_location(int levelNum) {
    if (levelNum == LEVEL_BOWSER_1) { return 178; }
    if (levelNum == LEVEL_BOWSER_2) { return 179; }
    return -1;
}

bool ap_game_is_final_level(int levelNum) { return levelNum == LEVEL_BOWSER_3; }

void ap_game_session_end(void) {
    gBehaviorValues.MipsStar1Requirement = sPrevMips1;
    gBehaviorValues.MipsStar2Requirement = sPrevMips2;
    sExitEntrance = 0;
    sLoaded = false;
    sDirty = false;
    // back to the normal save file
    save_file_load_all(TRUE);
}

// Make the save file agree with what the server says, and tell the server about anything only the save has.
static void sync_save(void) {
    s32 file = gCurrSaveFileNum - 1;

    if (ap_romhack()) {
        // romhacks: "Romhack Star N" is checked once N stars have been collected
        s32 stars = 0;
        for (s32 course = -1; course < COURSE_COUNT; course++) {
            stars += save_file_get_course_star_count(file, course);
        }
        ap_game_romhack_progress(stars);
        return;
    }

    for (s32 course = 1; course <= COURSE_MAX; course++) {
        u32 flags = 0;
        for (s32 star = 0; star < 7; star++) {
            if (save_file_get_star_flags(file, course - 1) & (1 << star)) { ap_on_star(course, star, LEVEL_NONE); }
            if (ap_location_checked((course - 1) * 7 + star)) { flags |= 1 << star; }
        }
        if (flags & ~save_file_get_star_flags(file, course - 1)) { save_file_set_star_flags(file, course - 1, flags); }
    }

    u32 castle = 0;
    for (s32 star = 0; star < 5; star++) {
        if (save_file_get_star_flags(file, -1) & (1 << star)) { ap_on_star(0, star, LEVEL_NONE); }
        if (ap_location_checked(168 + star)) { castle |= 1 << star; }
    }
    if (castle & ~save_file_get_star_flags(file, -1)) { save_file_set_star_flags(file, -1, castle); }

    s32 numStars = save_file_get_total_star_count(file, COURSE_MIN - 1, COURSE_MAX - 1);
    for (s32 i = 0; i < MAX_PLAYERS; i++) { gMarioStates[i].numStars = numStars; }
}

void ap_game_update(void) {
    if (!in_game()) {
        sLoaded = false;
        return;
    }
    if (!sLoaded) {
        sLoaded = true;
        sDirty = true;
        sPrevMips1 = gBehaviorValues.MipsStar1Requirement;
        sPrevMips2 = gBehaviorValues.MipsStar2Requirement;
        if (ap_vanilla()) {
            int first, second;
            ap_game_mips_costs(&first, &second);
            gBehaviorValues.MipsStar1Requirement = first;
            gBehaviorValues.MipsStar2Requirement = second;
        }
    }
    if (sDirty) {
        sDirty = false;
        sync_save();
    }
}

// ---- entrance randomizer -------------------------------------------------

struct Entrance {
    int id; // level * 10 + area, as used by the apworld
    s16 level;
    s16 area;
    // where the castle puts Mario after leaving through this entrance
    s16 successLevel, successArea, successNode;
    s16 failLevel, failArea, failNode;
};

#define IN LEVEL_CASTLE
#define OUT LEVEL_CASTLE_GROUNDS
#define YARD LEVEL_CASTLE_COURTYARD

static const struct Entrance sEntrances[] = {
    {  91, LEVEL_BOB,   1, IN, 1, 0x32, IN, 1, 0x64 },
    { 241, LEVEL_WF,    1, IN, 1, 0x34, IN, 1, 0x66 },
    { 121, LEVEL_JRB,   1, IN, 1, 0x35, IN, 1, 0x67 },
    {  51, LEVEL_CCM,   1, IN, 1, 0x33, IN, 1, 0x65 },
    {  41, LEVEL_BBH,   1, YARD, 1, 0x0A, YARD, 1, 0x0B },
    {  71, LEVEL_HMC,   1, IN, 3, 0x34, IN, 3, 0x66 },
    { 221, LEVEL_LLL,   1, IN, 3, 0x32, IN, 3, 0x64 },
    {  81, LEVEL_SSL,   1, IN, 3, 0x33, IN, 3, 0x65 },
    { 231, LEVEL_DDD,   1, IN, 3, 0x35, IN, 3, 0x67 },
    { 101, LEVEL_SL,    1, IN, 2, 0x36, IN, 2, 0x68 },
    { 111, LEVEL_WDW,   1, IN, 2, 0x32, IN, 2, 0x64 },
    { 361, LEVEL_TTM,   1, IN, 2, 0x34, IN, 2, 0x66 },
    { 132, LEVEL_THI,   2, IN, 2, 0x33, IN, 2, 0x65 },
    { 131, LEVEL_THI,   1, IN, 2, 0x37, IN, 2, 0x69 },
    { 141, LEVEL_TTC,   1, IN, 2, 0x35, IN, 2, 0x67 },
    { 151, LEVEL_RR,    1, IN, 2, 0x3A, IN, 2, 0x6C },
    { 271, LEVEL_PSS,   1, IN, 1, 0x26, IN, 1, 0x23 },
    { 201, LEVEL_SA,    1, IN, 1, 0x27, IN, 1, 0x28 },
    { 171, LEVEL_BITDW, 1, IN, 1, 0x24, IN, 1, 0x25 },
    { 291, LEVEL_TOTWC, 1, IN, 1, 0x26, IN, 1, 0x23 },
    { 281, LEVEL_COTMC, 1, IN, 3, 0x34, IN, 3, 0x66 },
    { 181, LEVEL_VCUTM, 1, OUT, 1, 0x08, OUT, 1, 0x06 },
    { 191, LEVEL_BITFS, 1, IN, 3, 0x36, IN, 3, 0x68 },
    { 311, LEVEL_WMOTR, 1, IN, 2, 0x38, IN, 2, 0x6D },
};

#define ENTRANCE_COUNT ((int) (sizeof(sEntrances) / sizeof(sEntrances[0])))

static bool is_castle(int level) {
    return level == LEVEL_CASTLE || level == LEVEL_CASTLE_GROUNDS || level == LEVEL_CASTLE_COURTYARD;
}

static const struct Entrance* find_entrance(int id) {
    for (int i = 0; i < ENTRANCE_COUNT; i++) {
        if (sEntrances[i].id == id) { return &sEntrances[i]; }
    }
    return NULL;
}

void ap_remap_warp(int curLevel, int16_t* destLevel, int16_t* destArea, int16_t* destNode) {
    if (!ap_vanilla()) { return; }

    // going in: from the castle (or the Metal Cap waterfall in HMC) into a course
    if ((is_castle(curLevel) || (curLevel == LEVEL_HMC && *destLevel == LEVEL_COTMC))
        && !is_castle(*destLevel) && *destNode == 0x0A) {
        const struct Entrance* used = find_entrance(*destLevel * 10 + *destArea);
        if (!used) { return; }
        sExitEntrance = used->id;
        const struct Entrance* to = find_entrance(ap_game_area_destination(used->id));
        if (to) {
            *destLevel = to->level;
            *destArea = to->area;
        }
        return;
    }

    // coming out: go back to the door we came in through
    if (!is_castle(curLevel) && is_castle(*destLevel)) {
        const struct Entrance* from = find_entrance(sExitEntrance);
        if (!from) { return; }
        for (int i = 0; i < ENTRANCE_COUNT; i++) {
            const struct Entrance* e = &sEntrances[i];
            bool success = *destLevel == e->successLevel && *destArea == e->successArea && *destNode == e->successNode;
            bool fail = *destLevel == e->failLevel && *destArea == e->failArea && *destNode == e->failNode;
            if (success) {
                *destLevel = from->successLevel; *destArea = from->successArea; *destNode = from->successNode;
                return;
            }
            if (fail) {
                *destLevel = from->failLevel; *destArea = from->failArea; *destNode = from->failNode;
                return;
            }
        }
    }
}
