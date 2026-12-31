#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "cJSON.h"
#include "ap.h"
#include "ap_ws.h"
#include "ap_chat.h"
#include "ap_game.h"

#define AP_MAX_LOCATION 24000
#define AP_MAX_ITEM 256
#define AP_COURSES 24

static struct ApWs* sWs = NULL;
static enum ApStatus sStatus = AP_OFF;
static char sStatusText[256] = "";
static char sHost[256] = "";
static int sPort = 38281;
static char sSlotName[128] = "";
static char sPassword[128] = "";
static int sSecureFirst = -1; // -1: try wss then ws; 0: ws only; 1: wss only
static int sSecure = 1;
static time_t sRetryAt = 0;
static bool sHelloSent = false;

static bool sActive = false;
static bool sSolo = false;
static char sSaveName[128] = "sm64_save_file.bin";
static int sSlot = 0;
static char sSeed[64] = "";
static cJSON* sPlayers = NULL;
static cJSON* sSlotInfo = NULL;
static cJSON* sDataPackage = NULL;

static int sItems[AP_MAX_ITEM];
static int sItemIndex = 0;
static int sLivesIndex = -1;
static unsigned char sChecked[AP_MAX_LOCATION];
static bool sGoal = false;
static bool sDeathFromLink = false;
static bool sPendingDeath = false;

// slot data
static unsigned int sMoveRandoVec = 0;
static char sRomhack[32] = "vanilla";
static int sRomhackStars = 0;
static int sCoinCounts[AP_COURSES];
static int sCompletionType = 0;
static bool sDeathLink = false;
static int sCostFirstBowser = 8, sCostBasement = 30, sCostSecondFloor = 50, sCostMips1 = 15, sCostMips2 = 50, sCostFinish = 70;
static int sAreaRando[512];

static void set_status(enum ApStatus status, const char* text) {
    sStatus = status;
    snprintf(sStatusText, sizeof(sStatusText), "%s", text);
    printf("Archipelago: %s\n", sStatusText);
}

enum ApStatus ap_status(void) { return sStatus; }
const char* ap_status_text(void) { return sStatusText; }
bool ap_active(void) { return sActive; }
const char* ap_romhack(void) { return (sActive && strcmp(sRomhack, "vanilla") != 0) ? sRomhack : NULL; }
bool ap_vanilla(void) { return sActive && strcmp(sRomhack, "vanilla") == 0; }
const char* ap_save_filename(void) { return sSaveName; }

static void send_json(cJSON* packet) {
    cJSON* list = cJSON_CreateArray();
    cJSON_AddItemToArray(list, packet);
    char* text = cJSON_PrintUnformatted(list);
    if (text) { ap_ws_send(sWs, text); free(text); }
    cJSON_Delete(list);
}

static cJSON* packet(const char* cmd) {
    cJSON* p = cJSON_CreateObject();
    cJSON_AddStringToObject(p, "cmd", cmd);
    return p;
}

bool ap_say(const char* text) {
    if (sStatus != AP_READY || !text || !text[0]) { return false; }
    cJSON* p = packet("Say");
    cJSON_AddStringToObject(p, "text", text);
    send_json(p);
    return true;
}

void ap_set_solo(bool solo) { sSolo = solo; }
bool ap_is_solo(void) { return sSolo; }

static void send_checks(const int* offsets, int count) {
    if (count <= 0 || sStatus != AP_READY) { return; }
    cJSON* p = packet("LocationChecks");
    cJSON* array = cJSON_AddArrayToObject(p, "locations");
    for (int i = 0; i < count; i++) {
        cJSON_AddItemToArray(array, cJSON_CreateNumber(AP_BASE_ID + offsets[i]));
    }
    send_json(p);
}

static void check(int offset) {
    if (!sActive || offset < 0 || offset >= AP_MAX_LOCATION || sChecked[offset]) { return; }
    sChecked[offset] = 1;
    send_checks(&offset, 1);
}

bool ap_location_checked(int offset) {
    return offset >= 0 && offset < AP_MAX_LOCATION && sChecked[offset];
}

static void send_goal(void) {
    if (!sGoal || sStatus != AP_READY) { return; }
    cJSON* p = packet("StatusUpdate");
    cJSON_AddNumberToObject(p, "status", 30);
    send_json(p);
}

static void reset_session(void) {
    memset(sItems, 0, sizeof(sItems));
    memset(sChecked, 0, sizeof(sChecked));
    sItemIndex = 0;
    sLivesIndex = -1;
    sGoal = false;
    sPendingDeath = false;
    sDeathFromLink = false;
}

static void open_socket(void) {
    ap_ws_close(sWs);
    sHelloSent = false;
    sWs = ap_ws_open(sHost, sPort, sSecure);
}

void ap_disconnect(void) {
    ap_ws_close(sWs);
    sWs = NULL;
    bool wasActive = sActive;
    sActive = false;
    sSolo = false;
    sStatus = AP_OFF;
    sStatusText[0] = '\0';
    snprintf(sSaveName, sizeof(sSaveName), "sm64_save_file.bin");
    reset_session();
    if (wasActive) { ap_game_session_end(); }
}

void ap_connect(const char* server, const char* slot, const char* password) {
    ap_disconnect();
    ap_chat_clear();

    sSecureFirst = -1;
    const char* address = server;
    if (strncmp(address, "wss://", 6) == 0) { sSecureFirst = 1; address += 6; }
    else if (strncmp(address, "ws://", 5) == 0) { sSecureFirst = 0; address += 5; }
    else if (strncmp(address, "archipelago://", 14) == 0) { address += 14; }

    snprintf(sHost, sizeof(sHost), "%s", address);
    char* slash = strchr(sHost, '/');
    if (slash) { *slash = '\0'; }
    sPort = 38281;
    char* colon = strrchr(sHost, ':');
    if (colon) { *colon = '\0'; sPort = atoi(colon + 1); }

    snprintf(sSlotName, sizeof(sSlotName), "%s", slot);
    snprintf(sPassword, sizeof(sPassword), "%s", password);

    if (sHost[0] == '\0' || sSlotName[0] == '\0' || sPort <= 0 || sPort > 65535) {
        set_status(AP_FAILED, "Falta el servidor o el nombre del slot");
        return;
    }

    sSecure = sSecureFirst != 0;
    set_status(AP_CONNECTING, "Conectando...");
    open_socket();
}

static void send_hello(void) {
    char uuid[160];
    snprintf(uuid, sizeof(uuid), "coopelago-%s", sSlotName);
    cJSON* p = packet("Connect");
    cJSON_AddStringToObject(p, "game", AP_GAME_NAME);
    cJSON_AddStringToObject(p, "name", sSlotName);
    cJSON_AddStringToObject(p, "password", sPassword);
    cJSON_AddStringToObject(p, "uuid", uuid);
    cJSON_AddNumberToObject(p, "items_handling", 7);
    cJSON_AddBoolToObject(p, "slot_data", 1);
    cJSON* version = cJSON_AddObjectToObject(p, "version");
    cJSON_AddNumberToObject(version, "major", 0);
    cJSON_AddNumberToObject(version, "minor", 6);
    cJSON_AddNumberToObject(version, "build", 0);
    cJSON_AddStringToObject(version, "class", "Version");
    cJSON_AddArrayToObject(p, "tags");
    send_json(p);
}

static int json_int(const cJSON* object, const char* key, int fallback) {
    const cJSON* item = cJSON_GetObjectItemCaseSensitive(object, key);
    if (cJSON_IsNumber(item)) { return item->valueint; }
    if (cJSON_IsBool(item)) { return cJSON_IsTrue(item); }
    return fallback;
}

static void read_slot_data(const cJSON* data) {
    sMoveRandoVec = json_int(data, "MoveRandoVec", 0);
    sRomhackStars = json_int(data, "RomhackStars", 0);
    sCompletionType = json_int(data, "CompletionType", 0);
    sDeathLink = json_int(data, "DeathLink", 0) != 0;
    sCostFirstBowser = json_int(data, "FirstBowserDoorCost", 8);
    sCostBasement = json_int(data, "BasementDoorCost", 30);
    sCostSecondFloor = json_int(data, "SecondFloorDoorCost", 50);
    sCostMips1 = json_int(data, "MIPS1Cost", 15);
    sCostMips2 = json_int(data, "MIPS2Cost", 50);
    sCostFinish = json_int(data, "StarsToFinish", 70);

    const cJSON* romhack = cJSON_GetObjectItemCaseSensitive(data, "Romhack");
    snprintf(sRomhack, sizeof(sRomhack), "%s", cJSON_IsString(romhack) ? romhack->valuestring : "vanilla");

    memset(sCoinCounts, 0, sizeof(sCoinCounts));
    const cJSON* counts = cJSON_GetObjectItemCaseSensitive(data, "CoinCounts");
    for (int i = 0; i < AP_COURSES && i < cJSON_GetArraySize(counts); i++) {
        int count = cJSON_GetArrayItem(counts, i)->valueint;
        sCoinCounts[i] = count < 0 ? 0 : (count > 199 ? 199 : count);
    }

    memset(sAreaRando, 0, sizeof(sAreaRando));
    const cJSON* areas = cJSON_GetObjectItemCaseSensitive(data, "AreaRando");
    const cJSON* entry;
    cJSON_ArrayForEach(entry, areas) {
        int from = atoi(entry->string);
        if (from > 0 && from < 512 && entry->valueint > 0 && entry->valueint < 512) { sAreaRando[from] = entry->valueint; }
    }
}

static void add_checked(const cJSON* array) {
    const cJSON* id;
    cJSON_ArrayForEach(id, array) {
        int offset = (int) (id->valuedouble - AP_BASE_ID);
        if (offset >= 0 && offset < AP_MAX_LOCATION) { sChecked[offset] = 1; }
    }
}

static void resend_checks(const cJSON* missing) {
    // anything the game already has that the server does not
    int offsets[1024];
    int count = 0;
    const cJSON* id;
    cJSON_ArrayForEach(id, missing) {
        int offset = (int) (id->valuedouble - AP_BASE_ID);
        if (offset >= 0 && offset < AP_MAX_LOCATION && sChecked[offset] && count < 1024) { offsets[count++] = offset; }
    }
    send_checks(offsets, count);
}

static void on_connected(const cJSON* p) {
    bool first = !sActive;
    sSlot = json_int(p, "slot", 0);
    read_slot_data(cJSON_GetObjectItemCaseSensitive(p, "slot_data"));

    cJSON_Delete(sPlayers);
    cJSON_Delete(sSlotInfo);
    sPlayers = cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(p, "players"), 1);
    sSlotInfo = cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(p, "slot_info"), 1);

    add_checked(cJSON_GetObjectItemCaseSensitive(p, "checked_locations"));
    sActive = true;
    set_status(AP_READY, "Conectado");

    if (first) {
        snprintf(sSaveName, sizeof(sSaveName), "coopelago_%s_%d.bin", sSeed[0] ? sSeed : "seed", sSlot);
    }

    resend_checks(cJSON_GetObjectItemCaseSensitive(p, "missing_locations"));
    send_goal();

    if (sDeathLink) {
        cJSON* update = packet("ConnectUpdate");
        cJSON* tags = cJSON_AddArrayToObject(update, "tags");
        cJSON_AddItemToArray(tags, cJSON_CreateString("DeathLink"));
        send_json(update);
    }

    // names for the items and locations of every game in this multiworld
    cJSON* data = packet("GetDataPackage");
    cJSON* games = cJSON_AddArrayToObject(data, "games");
    const cJSON* info;
    cJSON_ArrayForEach(info, sSlotInfo) {
        const cJSON* game = cJSON_GetObjectItemCaseSensitive(info, "game");
        if (cJSON_IsString(game)) { cJSON_AddItemToArray(games, cJSON_CreateString(game->valuestring)); }
    }
    send_json(data);
    ap_game_dirty();
}

static void on_received_items(const cJSON* p) {
    int index = json_int(p, "index", 0);
    const cJSON* items = cJSON_GetObjectItemCaseSensitive(p, "items");
    if (index == 0) {
        memset(sItems, 0, sizeof(sItems));
        sItemIndex = 0;
    } else if (index != sItemIndex) {
        send_json(packet("Sync"));
        return;
    }

    // the first list after connecting is old news: no extra lives for it
    bool history = sLivesIndex < 0;
    const cJSON* item;
    cJSON_ArrayForEach(item, items) {
        const cJSON* id = cJSON_GetObjectItemCaseSensitive(item, "item");
        if (!cJSON_IsNumber(id)) { continue; }
        int offset = (int) (id->valuedouble - AP_BASE_ID);
        if (offset >= 0 && offset < AP_MAX_ITEM) {
            sItems[offset]++;
            if (offset == AP_ITEM_1UP && !history && sItemIndex >= sLivesIndex) { ap_game_add_life(); }
        }
        sItemIndex++;
    }
    if (sItemIndex > sLivesIndex) { sLivesIndex = sItemIndex; }
    ap_game_dirty();
}

static const char* player_name(int slot) {
    const cJSON* player;
    cJSON_ArrayForEach(player, sPlayers) {
        if (json_int(player, "slot", -1) == slot) {
            const cJSON* alias = cJSON_GetObjectItemCaseSensitive(player, "alias");
            if (cJSON_IsString(alias)) { return alias->valuestring; }
        }
    }
    return "?";
}

// name of an item or location id of the game played by `slot`
static const char* data_name(int slot, const char* table, double id) {
    char key[16];
    snprintf(key, sizeof(key), "%d", slot);
    const cJSON* info = cJSON_GetObjectItemCaseSensitive(sSlotInfo, key);
    const cJSON* game = cJSON_GetObjectItemCaseSensitive(info, "game");
    if (!cJSON_IsString(game)) { return NULL; }
    const cJSON* games = cJSON_GetObjectItemCaseSensitive(sDataPackage, "games");
    const cJSON* data = cJSON_GetObjectItemCaseSensitive(games, game->valuestring);
    const cJSON* names = cJSON_GetObjectItemCaseSensitive(data, table);
    const cJSON* entry;
    cJSON_ArrayForEach(entry, names) {
        if (entry->valuedouble == id) { return entry->string; }
    }
    return NULL;
}

static void append(char* out, size_t size, const char* text) {
    size_t length = strlen(out);
    if (length + 1 < size) { snprintf(out + length, size - length, "%s", text); }
}

static void on_print(const cJSON* p) {
    const cJSON* type = cJSON_GetObjectItemCaseSensitive(p, "type");
    bool itemMessage = cJSON_IsString(type) && (!strcmp(type->valuestring, "ItemSend") || !strcmp(type->valuestring, "ItemCheat"));
    bool hint = cJSON_IsString(type) && !strcmp(type->valuestring, "Hint");
    if (itemMessage || hint) {
        // only what concerns us, a coinsanity multiworld is very chatty
        const cJSON* item = cJSON_GetObjectItemCaseSensitive(p, "item");
        if (json_int(p, "receiving", -1) != sSlot && json_int(item, "player", -1) != sSlot) { return; }
    }

    static char line[8192]; // "!help" and "!missing" answers are long
    line[0] = '\0';
    const cJSON* part;
    cJSON_ArrayForEach(part, cJSON_GetObjectItemCaseSensitive(p, "data")) {
        const cJSON* text = cJSON_GetObjectItemCaseSensitive(part, "text");
        const cJSON* kind = cJSON_GetObjectItemCaseSensitive(part, "type");
        if (!cJSON_IsString(text)) { continue; }
        const char* shown = text->valuestring;
        if (cJSON_IsString(kind)) {
            const char* name = NULL;
            if (!strcmp(kind->valuestring, "player_id")) {
                name = player_name(atoi(shown));
            } else if (!strcmp(kind->valuestring, "item_id")) {
                name = data_name(json_int(part, "player", sSlot), "item_name_to_id", atof(shown));
            } else if (!strcmp(kind->valuestring, "location_id")) {
                name = data_name(json_int(part, "player", sSlot), "location_name_to_id", atof(shown));
            }
            if (name) { shown = name; }
        }
        append(line, sizeof(line), shown);
    }
    if (line[0]) { ap_game_message(line); }
}

static void on_packet(const cJSON* p) {
    const cJSON* cmd = cJSON_GetObjectItemCaseSensitive(p, "cmd");
    if (!cJSON_IsString(cmd)) { return; }
    const char* name = cmd->valuestring;

    if (!strcmp(name, "RoomInfo")) {
        const cJSON* seed = cJSON_GetObjectItemCaseSensitive(p, "seed_name");
        if (cJSON_IsString(seed)) {
            char clean[64] = "";
            int n = 0;
            for (const char* c = seed->valuestring; *c && n < 40; c++) {
                if ((*c >= '0' && *c <= '9') || (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z')) { clean[n++] = *c; }
            }
            if (sActive && strcmp(clean, sSeed) != 0) {
                // the room now hosts a different multiworld
                ap_ws_close(sWs);
                sWs = NULL;
                set_status(AP_REFUSED, "La sala ahora tiene otra partida");
                return;
            }
            snprintf(sSeed, sizeof(sSeed), "%s", clean);
        }
        send_hello();
    } else if (!strcmp(name, "Connected")) {
        on_connected(p);
    } else if (!strcmp(name, "ConnectionRefused")) {
        const cJSON* errors = cJSON_GetObjectItemCaseSensitive(p, "errors");
        const cJSON* first = cJSON_GetArrayItem(errors, 0);
        char text[200];
        snprintf(text, sizeof(text), "Rechazado: %s", cJSON_IsString(first) ? first->valuestring : "?");
        ap_ws_close(sWs);
        sWs = NULL;
        set_status(AP_REFUSED, text);
    } else if (!strcmp(name, "ReceivedItems")) {
        on_received_items(p);
    } else if (!strcmp(name, "RoomUpdate")) {
        add_checked(cJSON_GetObjectItemCaseSensitive(p, "checked_locations"));
        const cJSON* players = cJSON_GetObjectItemCaseSensitive(p, "players");
        if (players) { cJSON_Delete(sPlayers); sPlayers = cJSON_Duplicate(players, 1); }
        ap_game_dirty();
    } else if (!strcmp(name, "PrintJSON")) {
        on_print(p);
    } else if (!strcmp(name, "DataPackage")) {
        cJSON_Delete(sDataPackage);
        sDataPackage = cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(p, "data"), 1);
    } else if (!strcmp(name, "Bounced")) {
        const cJSON* data = cJSON_GetObjectItemCaseSensitive(p, "data");
        const cJSON* source = cJSON_GetObjectItemCaseSensitive(data, "source");
        const cJSON* tags = cJSON_GetObjectItemCaseSensitive(p, "tags");
        const cJSON* tag;
        cJSON_ArrayForEach(tag, tags) {
            if (sDeathLink && cJSON_IsString(tag) && !strcmp(tag->valuestring, "DeathLink")
                && cJSON_IsString(source) && strcmp(source->valuestring, sSlotName) != 0) {
                sPendingDeath = true;
            }
        }
    }
}

void ap_update(void) {
    if (sStatus == AP_OFF || sStatus == AP_REFUSED || sStatus == AP_FAILED) { return; }

    if (!sWs) {
        if (sStatus == AP_LOST && time(NULL) >= sRetryAt) { open_socket(); }
    } else {
        char* text;
        while (sWs && (text = ap_ws_poll(sWs))) {
            cJSON* list = cJSON_Parse(text);
            const cJSON* p;
            cJSON_ArrayForEach(p, list) {
                on_packet(p);
                if (!sWs) { break; }
            }
            cJSON_Delete(list);
            free(text);
        }

        if (sWs && ap_ws_state(sWs) == AP_WS_CLOSED) {
            bool opened = sStatus == AP_READY;
            ap_ws_close(sWs);
            sWs = NULL;
            if (opened || sStatus == AP_LOST) {
                if (opened) {
                    ap_game_message("Se perdio la conexion con Archipelago, reintentando...");
                    ap_game_warn("Se perdio la conexion con Archipelago");
                }
                set_status(AP_LOST, "Reconectando...");
                sRetryAt = time(NULL) + 5;
            } else if (sSecureFirst == -1 && sSecure) {
                sSecure = 0;
                open_socket();
            } else {
                set_status(AP_FAILED, "No se pudo conectar al servidor");
            }
        }
    }

    if (sPendingDeath && ap_game_kill_mario()) {
        sPendingDeath = false;
        sDeathFromLink = true;
    }

    if (sActive) { ap_game_update(); }
}

bool ap_has_move(int item) {
    if (!sActive || item <= AP_ITEM_DOUBLE_JUMP || item > AP_ITEM_CARRY) { return true; }
    if (!(sMoveRandoVec & (1u << (item - AP_ITEM_DOUBLE_JUMP)))) { return true; }
    return sItems[item] > 0;
}

int ap_star_count(void) { return sItems[AP_ITEM_STAR]; }

uint32_t ap_filter_save_flags(uint32_t flags) {
    if (!ap_vanilla()) { return flags; }
    int progressive = sItems[AP_ITEM_PROGRESSIVE_KEY];
    return ap_game_save_flags(flags,
                              sItems[AP_ITEM_BASEMENT_KEY] > 0 || progressive >= 1,
                              sItems[AP_ITEM_SECOND_FLOOR_KEY] > 0 || progressive >= 2,
                              sItems[AP_ITEM_WING_CAP] > 0,
                              sItems[AP_ITEM_METAL_CAP] > 0,
                              sItems[AP_ITEM_VANISH_CAP] > 0);
}

bool ap_cannon_unlocked(int courseNum) {
    int offset = AP_ITEM_CANNON + courseNum - 1;
    return offset >= AP_ITEM_CANNON && offset < AP_MAX_ITEM && sItems[offset] > 0;
}

int ap_door_cost(int vanillaStars) {
    if (!ap_vanilla()) { return vanillaStars; }
    switch (vanillaStars) {
        case 8: return sCostFirstBowser;
        case 30: return sCostBasement;
        case 50: return sCostSecondFloor;
        case 70: return sCostFinish;
        default: return vanillaStars;
    }
}

void ap_game_mips_costs(int* first, int* second) {
    *first = sCostMips1;
    *second = sCostMips2;
}

void ap_game_romhack_progress(int stars) {
    if (!ap_romhack()) { return; }
    int offsets[200];
    int count = 0;
    for (int n = 1; n <= stars && n <= sRomhackStars && n <= 200; n++) {
        if (!sChecked[10000 + n]) {
            sChecked[10000 + n] = 1;
            offsets[count++] = 10000 + n;
        }
    }
    send_checks(offsets, count);
}

void ap_on_star(int courseNum, int starIndex, int levelNum) {
    if (!ap_vanilla() || starIndex < 0 || starIndex > 6) { return; }
    int keyOffset = ap_game_key_location(levelNum);
    if (keyOffset >= 0) { check(keyOffset); return; }
    if (ap_game_is_final_level(levelNum)) { return; }
    if (courseNum <= 0) {
        check(168 + starIndex); // toads and MIPS
    } else if (courseNum <= AP_COURSES) {
        check((courseNum - 1) * 7 + starIndex);
    }
}

void ap_on_coins(int courseNum, int numCoins) {
    if (!sActive || courseNum < 1 || courseNum > AP_COURSES) { return; }
    int total = sCoinCounts[courseNum - 1];
    if (numCoins > total) { numCoins = total; }
    int first = (ap_romhack() ? 20000 : 1000) + courseNum * 200;
    int offsets[256];
    int count = 0;
    for (int n = 1; n <= numCoins && count < 256; n++) {
        int offset = first + n;
        if (!sChecked[offset]) {
            sChecked[offset] = 1;
            offsets[count++] = offset;
        }
    }
    send_checks(offsets, count);
}

void ap_on_cap_switch(int capType) {
    if (ap_vanilla() && capType >= 0 && capType < 3) { check(181 + capType); }
}

void ap_on_cannon_buddy(int courseNum) {
    if (ap_vanilla() && courseNum >= 1 && courseNum <= 15) { check(200 + courseNum - 1); }
}

void ap_on_grand_star(void) {
    if (!sActive) { return; }
    // "all Bowser stages" also needs the two keys to have been found
    if (ap_vanilla() && sCompletionType == 1 && !(sChecked[178] && sChecked[179])) {
        ap_game_message("Te faltan las llaves de Bowser 1 y 2 para completar tu meta");
        return;
    }
    sGoal = true;
    send_goal();
}

void ap_on_death(void) {
    if (!sActive || !sDeathLink) { return; }
    if (sDeathFromLink) { sDeathFromLink = false; return; }
    if (sStatus != AP_READY) { return; }
    cJSON* p = packet("Bounce");
    cJSON* tags = cJSON_AddArrayToObject(p, "tags");
    cJSON_AddItemToArray(tags, cJSON_CreateString("DeathLink"));
    cJSON* data = cJSON_AddObjectToObject(p, "data");
    cJSON_AddNumberToObject(data, "time", (double) time(NULL));
    cJSON_AddStringToObject(data, "source", sSlotName);
    send_json(p);
}

int ap_game_area_destination(int entrance) {
    return (entrance > 0 && entrance < 512) ? sAreaRando[entrance] : 0;
}
