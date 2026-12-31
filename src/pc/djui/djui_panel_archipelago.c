#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <SDL2/SDL.h>

#include "djui.h"
#include "djui_panel.h"
#include "djui_panel_menu.h"
#include "djui_panel_host_mods.h"
#include "djui_panel_join_lobbies.h"
#include "djui_panel_archipelago.h"
#include "game/save_file.h"
#include "pc/configfile.h"
#include "pc/network/network.h"
#include "pc/mods/mods.h"
#include "pc/fs/fs.h"
#include "pc/ap/ap.h"
#include "pc/ap/ap_chat.h"

extern void djui_panel_do_host(bool reconnecting, bool playSound);

enum ApIntent { INTENT_NONE, INTENT_SOLO, INTENT_COOP, INTENT_JOIN };

static enum ApIntent sIntent = INTENT_NONE;
static struct DjuiText* sStatus = NULL;
static struct DjuiBase* sCaller = NULL;

static struct DjuiText* add_label(struct DjuiBase* body, const char* message, f32 height) {
    struct DjuiText* text = djui_text_create(body, message);
    djui_base_set_size_type(&text->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&text->base, 1.0f, height);
    djui_base_set_color(&text->base, 220, 220, 220, 255);
    djui_text_set_alignment(text, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);
    djui_text_set_drop_shadow(text, 64, 64, 64, 100);
    return text;
}

static struct DjuiInputbox* add_field(struct DjuiBase* body, const char* label, const char* value,
                                      void (*onChange)(struct DjuiBase*)) {
    struct DjuiRect* rect = djui_rect_container_create(body, 32);
    struct DjuiText* text = djui_text_create(&rect->base, label);
    djui_base_set_size_type(&text->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_color(&text->base, 220, 220, 220, 255);
    djui_base_set_size(&text->base, 0.4f, 64);
    djui_base_set_alignment(&text->base, DJUI_HALIGN_LEFT, DJUI_VALIGN_TOP);
    djui_text_set_drop_shadow(text, 64, 64, 64, 100);

    struct DjuiInputbox* input = djui_inputbox_create(&rect->base, MAX_CONFIG_STRING - 1);
    djui_base_set_size_type(&input->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&input->base, 0.58f, 32);
    djui_base_set_alignment(&input->base, DJUI_HALIGN_RIGHT, DJUI_VALIGN_TOP);
    djui_inputbox_set_text(input, (char*) value);
    djui_interactable_hook_value_change(&input->base, onChange);
    return input;
}

// each field stores what is typed straight into its config string
static void store_field(struct DjuiBase* base, char* config) {
    snprintf(config, MAX_CONFIG_STRING, "%s", ((struct DjuiInputbox*) base)->buffer);
}
static void on_server_change(struct DjuiBase* base) { store_field(base, configApServer); }
static void on_slot_change(struct DjuiBase* base) { store_field(base, configApSlot); }
static void on_password_change(struct DjuiBase* base) { store_field(base, configApPassword); }
static void on_lobby_password_change(struct DjuiBase* base) { store_field(base, configApLobbyPassword); }

static void add_connection_fields(struct DjuiBase* body) {
    add_field(body, "Servidor", configApServer, on_server_change);
    add_field(body, "Slot (nombre)", configApSlot, on_slot_change);
    struct DjuiInputbox* password = add_field(body, "Contrasena", configApPassword, on_password_change);
    password->passwordChar[0] = '#';
}

static void on_status_render(struct DjuiBase* base, UNUSED bool* skip) {
    djui_text_set_text((struct DjuiText*) base, ap_status_text());
}

static void add_status(struct DjuiBase* body) {
    sStatus = add_label(body, ap_status_text(), 32);
    sStatus->base.on_render_pre = on_status_render;
}

static void start(struct DjuiBase* caller, enum ApIntent intent) {
    sIntent = intent;
    sCaller = caller;
    configfile_save(configfile_name());
    ap_connect(configApServer, configApSlot, configApPassword);
}

static void on_solo(struct DjuiBase* caller) { start(caller, INTENT_SOLO); }
static void on_coop(struct DjuiBase* caller) { start(caller, INTENT_COOP); }
static void on_join(struct DjuiBase* caller) { start(caller, INTENT_JOIN); }

static void on_panel_destroy(UNUSED struct DjuiBase* base) {
    sStatus = NULL;
    sCaller = NULL;
    // leaving the panel cancels a pending connection
    if (sIntent != INTENT_NONE) {
        sIntent = INTENT_NONE;
        ap_disconnect();
    }
}

// turn on the romhack the multiworld asks for, and keep the bundled ones off otherwise
static bool select_romhack_mods(const char* romhack) {
    const char* wanted = NULL;
    if (romhack && !strcmp(romhack, "star_road")) { wanted = "star-road"; }
    if (romhack && !strcmp(romhack, "sm74")) { wanted = "sm74"; }

    bool found = false;
    for (int i = 0; i < gLocalMods.entryCount; i++) {
        struct Mod* mod = gLocalMods.entries[i];
        bool bundled = !strcmp(mod->relativePath, "star-road") || !strcmp(mod->relativePath, "sm74");
        if (wanted && !strcmp(mod->relativePath, wanted)) {
            mod->enabled = true;
            found = true;
        } else if (bundled && !(romhack && !strcmp(romhack, "custom"))) {
            mod->enabled = false;
        }
    }
    return wanted == NULL || found;
}

// hosts the game without touching the player's own host settings
static void host_session(bool coop, bool rehost) {
    unsigned int players = configAmountOfPlayers;
    unsigned int system = configNetworkSystem;
    if (coop) {
        configNetworkSystem = NS_COOPNET;
        if (configAmountOfPlayers < 2) { configAmountOfPlayers = MAX_PLAYERS; }
    } else {
        configNetworkSystem = NS_SOCKET;
        configAmountOfPlayers = 1; // nobody else fits
    }

    if (!rehost) { network_reset_reconnect_and_rehost(); }
    djui_panel_do_host(rehost, true);

    configAmountOfPlayers = players;
    configNetworkSystem = system;
}

void djui_panel_archipelago_rehost(void) {
    host_session(!ap_is_solo(), true);
}

static void start_game(bool coop) {
    if (!select_romhack_mods(ap_romhack())) {
        djui_popup_create("No encuentro el mod del romhack en la carpeta mods.", 2);
        ap_disconnect();
        return;
    }

    // this multiworld has its own save file
    extern u8* gOverrideEeprom;
    gOverrideEeprom = NULL;
    save_file_load_all(TRUE);

    ap_set_solo(!coop);
    host_session(coop, false);
}

void djui_panel_archipelago_update(void) {
    if (sIntent == INTENT_NONE) { return; }
    enum ApStatus status = ap_status();
    if (status == AP_REFUSED || status == AP_FAILED || status == AP_OFF) {
        sIntent = INTENT_NONE;
        return;
    }
    if (status != AP_READY) { return; }

    enum ApIntent intent = sIntent;
    sIntent = INTENT_NONE;
    if (intent == INTENT_JOIN) {
#ifdef COOPNET
        if (sCaller) { djui_panel_join_lobbies_create(sCaller, configApLobbyPassword); }
#endif
    } else {
        start_game(intent == INTENT_COOP);
    }
}

// ---- YAML creator --------------------------------------------------------

static unsigned int sYamlRomhack = 0;
static unsigned int sYamlAreaRando = 0;
static unsigned int sYamlGoal = 0;
static unsigned int sYamlCoinStars = 1;
static unsigned int sYamlStars = 120;
static unsigned int sYamlRomhackStars = 120;
static unsigned int sYamlRomhackCoins = 50;
static unsigned int sYamlFinish = 58;
static bool sYamlCoinsanity = false;
static bool sYamlMoves = true;
static bool sYamlStrictMoves = true;
static bool sYamlBuddies = false;
static bool sYamlDeathLink = false;
static bool sYamlProgressiveKeys = true;

// writes a YAML double quoted string
static void yaml_string(FILE* file, const char* text) {
    fputc('"', file);
    for (const char* c = text; *c; c++) {
        if (*c == '"' || *c == '\\') { fputc('\\', file); }
        fputc(*c, file);
    }
    fputc('"', file);
}

static void on_export(UNUSED struct DjuiBase* caller) {
    static const char* romhacks[] = { "vanilla", "star_road", "sm74", "custom" };
    static const char* areas[] = { "off", "courses_only", "courses_and_secrets_separate", "courses_and_secrets" };
    static const char* goals[] = { "last_bowser_stage", "all_bowser_stages" };
    static const char* coinStars[] = { "'off'", "'on'", "vanilla" };

    if (configApSlot[0] == '\0') {
        djui_popup_create("Pon primero tu nombre de slot.", 1);
        return;
    }

    char fileName[64] = "";
    int n = 0;
    for (const char* c = configApSlot; *c && n < 48; c++) {
        bool ok = (*c >= '0' && *c <= '9') || (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || *c == '-' || *c == '_';
        fileName[n++] = ok ? *c : '_';
    }

    char folder[SYS_MAX_PATH] = "";
    snprintf(folder, SYS_MAX_PATH, "%s", fs_get_write_path("yaml"));
    if (!fs_sys_dir_exists(folder)) { fs_sys_mkdir(folder); }

    char relative[128] = "";
    snprintf(relative, sizeof(relative), "yaml/%s.yaml", fileName);
    char path[SYS_MAX_PATH] = "";
    snprintf(path, SYS_MAX_PATH, "%s", fs_get_write_path(relative));

    FILE* file = fopen(path, "wb");
    if (!file) {
        djui_popup_create("No se pudo guardar el YAML.", 1);
        return;
    }
    fprintf(file, "name: ");
    yaml_string(file, configApSlot);
    fprintf(file, "\ndescription: Creado en SM64 Coopelago\ngame: SM64 Coopelago\n\nSM64 Coopelago:\n");
    fprintf(file, "  progression_balancing: 50\n  accessibility: full\n");
    fprintf(file, "  romhack: %s\n", romhacks[sYamlRomhack]);
    fprintf(file, "  romhack_stars: %u\n", sYamlRomhackStars);
    fprintf(file, "  romhack_coins: %u\n", sYamlRomhackCoins);
    fprintf(file, "  coinsanity: %s\n", sYamlCoinsanity ? "'true'" : "'false'");
    fprintf(file, "  area_rando: '%s'\n", areas[sYamlAreaRando]);
    fprintf(file, "  enable_move_rando: %s\n", sYamlMoves ? "'true'" : "'false'");
    fprintf(file, "  strict_move_requirements: %s\n", sYamlStrictMoves ? "'true'" : "'false'");
    fprintf(file, "  buddy_checks: %s\n", sYamlBuddies ? "'true'" : "'false'");
    fprintf(file, "  progressive_keys: %s\n", sYamlProgressiveKeys ? "'true'" : "'false'");
    fprintf(file, "  enable_coin_stars: %s\n", coinStars[sYamlCoinStars]);
    fprintf(file, "  amount_of_stars: %u\n", sYamlStars);
    fprintf(file, "  stars_to_finish: %u\n", sYamlFinish);
    fprintf(file, "  completion_type: %s\n", goals[sYamlGoal]);
    fprintf(file, "  death_link: %s\n", sYamlDeathLink ? "'true'" : "'false'");
    fclose(file);
    configfile_save(configfile_name());

    char message[SYS_MAX_PATH + 64] = "";
    snprintf(message, sizeof(message), "YAML guardado en:\n%s", path);
    djui_popup_create(message, 4);
}

static void on_open_folder(UNUSED struct DjuiBase* caller) {
    char folder[SYS_MAX_PATH] = "";
    snprintf(folder, SYS_MAX_PATH, "%s", fs_get_write_path("yaml"));
    if (!fs_sys_dir_exists(folder)) { fs_sys_mkdir(folder); }
    char url[SYS_MAX_PATH + 16] = "";
    snprintf(url, sizeof(url), "file:///%s", folder[0] == '/' ? folder + 1 : folder);
    SDL_OpenURL(url);
}

static void add_back(struct DjuiBase* body) {
    djui_button_create(body, "Volver", DJUI_BUTTON_STYLE_BACK, djui_panel_menu_back);
}

static void on_yaml_more(struct DjuiBase* caller) {
    struct DjuiThreePanel* panel = djui_panel_menu_create("\\#40b0ff\\MAS OPCIONES", false);
    struct DjuiBase* body = djui_three_panel_get_body(panel);
    {
        char* coinStars[] = { "Quitadas", "Mezcladas", "Vanilla" };
        char* goals[] = { "Bowser final", "Los 3 Bowsers" };
        djui_selectionbox_create(body, "Estrellas 100 monedas", coinStars, 3, &sYamlCoinStars, NULL);
        djui_selectionbox_create(body, "Meta", goals, 2, &sYamlGoal, NULL);
        djui_slider_create(body, "Estrellas totales", &sYamlStars, 35, 120, NULL);
        djui_slider_create(body, "% para escaleras", &sYamlFinish, 0, 90, NULL);
        djui_checkbox_create(body, "Logica estricta de movimientos", &sYamlStrictMoves, NULL);
        djui_checkbox_create(body, "Llaves progresivas", &sYamlProgressiveKeys, NULL);
        djui_checkbox_create(body, "Bob-ombas rosas son checks", &sYamlBuddies, NULL);
        djui_slider_create(body, "Romhack: checks de estrella", &sYamlRomhackStars, 30, 200, NULL);
        djui_slider_create(body, "Romhack: monedas por curso", &sYamlRomhackCoins, 10, 150, NULL);
        add_back(body);
    }
    djui_panel_add(caller, panel, NULL);
}

static void on_yaml(struct DjuiBase* caller) {
    struct DjuiThreePanel* panel = djui_panel_menu_create("\\#40b0ff\\CREAR YAML", false);
    struct DjuiBase* body = djui_three_panel_get_body(panel);
    {
        char* romhacks[] = { "Vanilla", "Star Road", "SM74", "Otro (mod)" };
        char* areas[] = { "No", "Solo cuadros", "Cuadros y secretos", "Todo mezclado" };
        add_field(body, "Slot (nombre)", configApSlot, on_slot_change);
        djui_selectionbox_create(body, "Juego", romhacks, 4, &sYamlRomhack, NULL);
        djui_selectionbox_create(body, "Niveles al azar", areas, 4, &sYamlAreaRando, NULL);
        djui_checkbox_create(body, "Coinsanity (cada moneda es check)", &sYamlCoinsanity, NULL);
        djui_checkbox_create(body, "Movimientos al azar", &sYamlMoves, NULL);
        djui_checkbox_create(body, "DeathLink", &sYamlDeathLink, NULL);
        djui_button_create(body, "Mas opciones", DJUI_BUTTON_STYLE_NORMAL, on_yaml_more);
        djui_button_create(body, "Exportar YAML", DJUI_BUTTON_STYLE_NORMAL, on_export);
        djui_button_create(body, "Abrir carpeta", DJUI_BUTTON_STYLE_NORMAL, on_open_folder);
        add_back(body);
    }
    djui_panel_add(caller, panel, NULL);
}

// ---- mods allowed in game -------------------------------------------------

bool djui_panel_archipelago_mod_allowed(struct Mod* mod) {
    if (!ap_active()) { return true; }
    if (!mod) { return false; }
    if (mod->category && !strcmp(mod->category, "cs")) { return true; }
    char name[MOD_NAME_SIZE] = "";
    djui_text_get_uncolored_string(name, MOD_NAME_SIZE, mod->name);
    return strstr(name, "[CS]") || strstr(name, "Character Select");
}

// ---- Archipelago chat ----------------------------------------------------

#define CHAT_ROWS 10
#define CHAT_CHARS_PER_ROW 40

static struct DjuiInputbox* sChatInput = NULL;
static unsigned int sChatShown = 0;
static int sChatScroll = 0; // lines above the newest one

static void chat_refresh(struct DjuiText* text) {
    static char view[CHAT_ROWS * AP_CHAT_LINE_LENGTH * 2];
    int last = ap_chat_count() - 1 - sChatScroll;
    int first = last;
    int rows = 0;
    while (first >= 0) {
        int needed = 1 + (int) strlen(ap_chat_line(first)) / CHAT_CHARS_PER_ROW;
        if (rows + needed > CHAT_ROWS && first != last) { break; }
        rows += needed;
        first--;
    }
    view[0] = '\0';
    size_t length = 0;
    for (int i = first + 1; i <= last && length < sizeof(view); i++) {
        length += snprintf(view + length, sizeof(view) - length, "%s%s", length ? "\n" : "", ap_chat_line(i));
    }
    djui_text_set_text(text, view);
}

static void on_chat_render(struct DjuiBase* base, UNUSED bool* skip) {
    unsigned int version = ap_chat_version() * 1024 + sChatScroll;
    if (version == sChatShown) { return; }
    sChatShown = version;
    chat_refresh((struct DjuiText*) base);
}

static void chat_send(const char* message) {
    if (!ap_say(message)) { djui_popup_create("Sin conexion con Archipelago.", 1); }
    sChatScroll = 0;
}

static void on_chat_send(UNUSED struct DjuiBase* caller) {
    if (!sChatInput || !sChatInput->buffer[0]) { return; }
    chat_send(sChatInput->buffer);
    djui_inputbox_set_text(sChatInput, "");
    djui_inputbox_select_all(sChatInput);
}

static bool on_chat_key_down(struct DjuiBase* base, int scancode) {
    if (scancode == SCANCODE_ENTER) {
        on_chat_send(base);
        return true;
    }
    return djui_inputbox_on_key_down(base, scancode);
}

// sends `command` with whatever is typed as its argument
static void chat_command(const char* command) {
    char message[MAX_CHAT_MSG_LENGTH] = "";
    snprintf(message, sizeof(message), "%s", command);
    if (sChatInput && sChatInput->buffer[0]) {
        const char* typed = sChatInput->buffer;
        if (!strncmp(typed, command, strlen(command))) { typed += strlen(command); }
        while (*typed == ' ') { typed++; }
        if (*typed) { snprintf(message, sizeof(message), "%s %s", command, typed); }
        djui_inputbox_set_text(sChatInput, "");
        djui_inputbox_select_all(sChatInput);
    }
    chat_send(message);
}

static void on_chat_hint(UNUSED struct DjuiBase* caller) { chat_command("!hint"); }
static void on_chat_missing(UNUSED struct DjuiBase* caller) { chat_command("!missing"); }
static void on_chat_remaining(UNUSED struct DjuiBase* caller) { chat_send("!remaining"); }
static void on_chat_help(UNUSED struct DjuiBase* caller) { chat_send("!help"); }

static void on_chat_older(UNUSED struct DjuiBase* caller) {
    sChatScroll += CHAT_ROWS / 2;
    if (sChatScroll > ap_chat_count() - 1) { sChatScroll = ap_chat_count() - 1; }
    if (sChatScroll < 0) { sChatScroll = 0; }
}

static void on_chat_newer(UNUSED struct DjuiBase* caller) {
    sChatScroll -= CHAT_ROWS / 2;
    if (sChatScroll < 0) { sChatScroll = 0; }
}

static void on_chat_destroy(UNUSED struct DjuiBase* base) {
    sChatInput = NULL;
}

static void add_button_pair(struct DjuiBase* body,
                            const char* left, void (*onLeft)(struct DjuiBase*),
                            const char* right, void (*onRight)(struct DjuiBase*)) {
    struct DjuiRect* rect = djui_rect_container_create(body, 64);
    djui_button_left_create(&rect->base, left, DJUI_BUTTON_STYLE_NORMAL, onLeft);
    djui_button_right_create(&rect->base, right, DJUI_BUTTON_STYLE_NORMAL, onRight);
}

void djui_panel_archipelago_chat_create(struct DjuiBase* caller) {
    struct DjuiThreePanel* panel = djui_panel_menu_create("\\#ffef40\\CHAT ARCHIPELAGO", false);
    struct DjuiBase* body = djui_three_panel_get_body(panel);
    struct DjuiInputbox* input = NULL;
    {
        struct DjuiText* log = add_label(body, "", CHAT_ROWS * 32);
        djui_text_set_alignment(log, DJUI_HALIGN_LEFT, DJUI_VALIGN_BOTTOM);
        log->base.on_render_pre = on_chat_render;
        sChatScroll = 0;
        sChatShown = 0;
        chat_refresh(log);

        input = djui_inputbox_create(body, MAX_CHAT_MSG_LENGTH);
        djui_base_set_size_type(&input->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
        djui_base_set_size(&input->base, 1.0f, 32);
        djui_interactable_hook_key(&input->base, on_chat_key_down, djui_inputbox_on_key_up);
        sChatInput = input;

        add_button_pair(body, "Enviar", on_chat_send, "Pista (!hint)", on_chat_hint);
        add_button_pair(body, "Faltan", on_chat_missing, "Resumen", on_chat_remaining);
        add_button_pair(body, "Anteriores", on_chat_older, "Recientes", on_chat_newer);
        add_button_pair(body, "Ayuda", on_chat_help, "Volver", djui_panel_menu_back);
    }
    struct DjuiPanel* p = djui_panel_add(caller, panel, &input->base);
    if (p) { p->on_panel_destroy = on_chat_destroy; }
}

// ---- panels --------------------------------------------------------------

void djui_panel_archipelago_create(struct DjuiBase* caller) {
    ap_disconnect();
    struct DjuiThreePanel* panel = djui_panel_menu_create("\\#ffef40\\ARCHIPELAGO", false);
    struct DjuiBase* body = djui_three_panel_get_body(panel);
    {
        add_connection_fields(body);
        add_status(body);
        djui_button_create(body, "Jugar solo", DJUI_BUTTON_STYLE_NORMAL, on_solo);
#ifdef COOPNET
        djui_button_create(body, "Crear sala coop (CoopNet)", DJUI_BUTTON_STYLE_NORMAL, on_coop);
        add_field(body, "Clave de sala", configApLobbyPassword, on_lobby_password_change);
#endif
        djui_button_create(body, "Mods", DJUI_BUTTON_STYLE_NORMAL, djui_panel_host_mods_create);
        djui_button_create(body, "Crear YAML", DJUI_BUTTON_STYLE_NORMAL, on_yaml);
        add_back(body);
    }
    struct DjuiPanel* p = djui_panel_add(caller, panel, NULL);
    if (p) { p->on_panel_destroy = on_panel_destroy; }
}

void djui_panel_archipelago_join_create(struct DjuiBase* caller) {
#ifdef COOPNET
    ap_disconnect();
    struct DjuiThreePanel* panel = djui_panel_menu_create("\\#ffef40\\ARCHIPELAGO", false);
    struct DjuiBase* body = djui_three_panel_get_body(panel);
    {
        add_label(body, "Usa el mismo slot que el anfitrion", 32);
        add_connection_fields(body);
        add_field(body, "Clave de sala", configApLobbyPassword, on_lobby_password_change);
        add_status(body);
        djui_button_create(body, "Ver salas Archipelago", DJUI_BUTTON_STYLE_NORMAL, on_join);
        add_back(body);
    }
    struct DjuiPanel* p = djui_panel_add(caller, panel, NULL);
    if (p) { p->on_panel_destroy = on_panel_destroy; }
#else
    (void) caller;
#endif
}
