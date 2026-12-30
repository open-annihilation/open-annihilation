// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Lobby keys, option children, dialogs, match pictures and the book line.

#include "oa/kingdoms/ui/frontend.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>
#include <string>
#include <vector>

namespace {

using namespace oa::kingdoms::ui::frontend;
using oa::kingdoms::KingdomsMatchSettings;
using oa::kingdoms::KingdomsPlayerInfo;
using oa::kingdoms::KingdomsSingleEdit;
using oa::kingdoms::KingdomsWindow;
using oa::kingdoms::oa_ref32;

// The owner store the lobby's blocks live in. A block is made by the store
// or placed by a test over bytes it owns, at a reference it chooses. Every
// allocation's size and every release is kept.

struct Block {
    oa_ref32 reference = 0;
    uint8_t* bytes = nullptr;
    bool owned = false;
};

std::vector<Block> g_blocks;
std::vector<std::size_t> g_sizes;
std::vector<oa_ref32> g_released;
std::string g_log;
int g_frees = 0;
std::size_t g_fail_size = 0;
bool g_fail_all = false;
oa_ref32 g_next_reference = 0x100000;
uint8_t g_missing[0x400]{};

bool fail_size(std::size_t size) {
    return g_fail_all || (g_fail_size != 0 && size == g_fail_size);
}

Block* find_block(oa_ref32 reference) {
    for (Block& block : g_blocks) {
        if (block.reference == reference)
            return &block;
    }
    return nullptr;
}

void forget(oa_ref32 reference) {
    for (std::size_t index = 0; index < g_blocks.size(); ++index) {
        if (g_blocks[index].reference != reference)
            continue;
        if (g_blocks[index].owned)
            std::free(g_blocks[index].bytes);
        g_blocks.erase(g_blocks.begin() + static_cast<std::ptrdiff_t>(index));
        return;
    }
}

oa_ref32 store_allocate(void*, uint32_t bytes) {
    if (fail_size(bytes))
        return 0;
    g_sizes.push_back(bytes);
    auto* storage = static_cast<uint8_t*>(std::malloc(bytes == 0 ? 1 : bytes));
    std::memset(storage, 'Q', bytes);
    const oa_ref32 reference = g_next_reference;
    g_next_reference += 0x10000;
    g_blocks.push_back(Block{reference, storage, true});
    return reference;
}

void store_release(void*, oa_ref32 reference) {
    g_released.push_back(reference);
    if (reference == 0)
        return;
    OA_CHECK(find_block(reference) != nullptr);
    g_frees += 1;
    forget(reference);
}

uint8_t* store_bytes(void*, oa_ref32 reference) {
    Block* block = find_block(reference);
    OA_CHECK(block != nullptr);
    if (block == nullptr)
        return g_missing;
    return block->bytes;
}

messages::OptionStore lobby_store() {
    messages::OptionStore store{};
    store.allocate = store_allocate;
    store.release = store_release;
    store.bytes = store_bytes;
    return store;
}

// Puts a test's object in the store at the given reference.
void place(oa_ref32 reference, void* object) {
    forget(reference);
    g_blocks.push_back(Block{reference, static_cast<uint8_t*>(object), false});
}

// Puts a string's block in the store: the share count, then the characters.
// The character word is the returned reference.
oa_ref32 place_text(oa_ref32 characters, const char* text, uint8_t shares) {
    const std::size_t length = std::strlen(text);
    // Room past the terminator, so a line can grow in place.
    auto* block = static_cast<uint8_t*>(std::calloc(length + 66, 1));
    block[0] = shares;
    std::memcpy(block + 1, text, length + 1);
    forget(characters - 1);
    g_blocks.push_back(Block{characters - 1, block, true});
    return characters;
}

uint8_t* block_bytes(oa_ref32 reference) {
    Block* block = find_block(reference);
    return block == nullptr ? nullptr : block->bytes;
}

bool released(oa_ref32 reference) {
    for (oa_ref32 one : g_released) {
        if (one == reference)
            return true;
    }
    return false;
}

void clear_store() {
    while (!g_blocks.empty())
        forget(g_blocks.back().reference);
    g_sizes.clear();
    g_released.clear();
}

void note(const char* name) {
    g_log += name;
    g_log += ' ';
}

bool saw(std::size_t bytes) {
    for (std::size_t size : g_sizes) {
        if (size == bytes)
            return true;
    }
    return false;
}

int count_size(std::size_t bytes) {
    int count = 0;
    for (std::size_t size : g_sizes) {
        if (size == bytes)
            count += 1;
    }
    return count;
}

bool same_shown(const char* text, const char* expected) {
    return text != nullptr && expected != nullptr && std::strcmp(text, expected) == 0;
}

void check_keys() {
    clear_store();
    g_log.clear();
    FrontendSession session{};
    objects::GatheringScreen desk{};
    FrontendMissionSetup setup{};
    MissionKeyHooks hooks{};
    hooks.store = lobby_store();
    const char* shown = nullptr;
    hooks.show_notice =
        [](
            void* context, oa_ref32, const char* text, int32_t mode, int32_t a, int32_t b, int32_t c
        ) {
            *static_cast<const char**>(context) = text;
            OA_CHECK(mode == 1 && a == 0 && b == 0 && c == 0);
        };
    hooks.context = &shown;
    desk.house_flag = 0;
    ui_read_frontend_mission_keys(
        session, nullptr, setup, "area", "host", "game", "map", 1001, 0, "", hooks
    );
    OA_CHECK(shown == nullptr);
    ui_read_frontend_mission_keys(
        session, &desk, setup, "area", "host", "game", "map", 1001, 0, "", hooks
    );
    OA_CHECK(same_shown(
        shown,
        "You can not join this game. It already contains too many crusaders "
        "of your allegiance."
    ));
    OA_CHECK(saw(135));
    OA_CHECK(desk.join_mark == 0);
    ui_read_frontend_mission_keys(
        session, &desk, setup, "area", "host", "game", "map", 3, 0, "", hooks
    );
    OA_CHECK(same_shown(
        shown,
        "INTERNAL:  failed to create the game info structure or add it to "
        "the gaem dictionary"
    ));
    desk.house_flag = 1;
    ui_read_frontend_mission_keys(
        session, &desk, setup, "area", "host", "game", "map", 7, 0, "", hooks
    );
    OA_CHECK(same_shown(
        shown,
        "You can not join this battle. Terror vs. Terror and Honor vs. Honor "
        "battles are not allowed."
    ));
    desk.house_flag = 0;
    ui_read_frontend_mission_keys(
        session, &desk, setup, "area", "host", "game", "map", 9, 0, "", hooks
    );
    OA_CHECK(same_shown(shown, "INTERNAL:  Unknown failure"));
    ui_read_frontend_mission_keys(
        session, &desk, setup, "area", "host", "game", "map", 1, 0, "", hooks
    );
    OA_CHECK(same_shown(shown, "User already in game"));
    ui_read_frontend_mission_keys(
        session, &desk, setup, "area", "host", "game", "map", 2, 0, "", hooks
    );
    OA_CHECK(same_shown(shown, "INTERNAL:  bad area id or user in incorrect area"));
    ui_read_frontend_mission_keys(
        session, &desk, setup, "area", "host", "game", "map", 4, 0, "", hooks
    );
    OA_CHECK(same_shown(
        shown,
        "INTERNAL:  some options specified by the user did not match the requested "
        "game type"
    ));
    ui_read_frontend_mission_keys(
        session, &desk, setup, "area", "host", "game", "map", 5, 0, "", hooks
    );
    OA_CHECK(same_shown(shown, "Wrong password for game"));
    ui_read_frontend_mission_keys(
        session, &desk, setup, "area", "host", "game", "map", 6, 0, "", hooks
    );
    OA_CHECK(same_shown(shown, "Game is full"));
    ui_read_frontend_mission_keys(
        session, &desk, setup, "area", "host", "game", "map", 7, 0, "", hooks
    );
    OA_CHECK(same_shown(
        shown,
        "INTERNAL:  the player is not the correct type to start/join the requested "
        "type of game in that battle area"
    ));
    ui_read_frontend_mission_keys(
        session, &desk, setup, "area", "host", "game", "map", 1002, 0, "", hooks
    );
    OA_CHECK(same_shown(shown, "INTERNAL:  Unknown failure"));
    OA_CHECK(setup.cheats == 0);
    OA_CHECK(setup.race_ve == 0);

    struct Bag {
        int32_t fifth = 0;
        int32_t kingdom = 1;
        int32_t team = 1;
        int32_t game_type = 0;
        int32_t creator = 0;
        uint8_t creator_found = 0;
        int disconnects = 0;
        const char* races = "";
    } bag;

    hooks.context = &bag;
    hooks.read_number = [](void* context, oa_ref32 from, const char* key, int32_t* value) {
        auto* bag = static_cast<Bag*>(context);
        OA_CHECK(from == 0x77);
        if (std::strcmp(key, "5th_race") == 0)
            *value = bag->fifth;
        if (std::strcmp(key, "kingdom") == 0)
            *value = bag->kingdom;
        if (std::strcmp(key, "team") == 0)
            *value = bag->team;
        if (std::strcmp(key, "game_type") == 0)
            *value = bag->game_type;
        if (std::strcmp(key, "creator") == 0) {
            *value = bag->creator;
            return bag->creator_found;
        }
        return static_cast<uint8_t>(1);
    };
    hooks.read_wide = [](void*, oa_ref32, const char*, int32_t*) {
        return static_cast<uint8_t>(1);
    };
    hooks.read_text = [](void* context, oa_ref32, const char* key, const char** text) {
        if (std::strcmp(key, "map_races_allowed") == 0) {
            *text = static_cast<Bag*>(context)->races;
            return static_cast<uint8_t>(1);
        }
        return static_cast<uint8_t>(0);
    };
    hooks.expansion_ready = [](void*) { return static_cast<uint8_t>(1); };
    hooks.bind_list = [](void*, int32_t, uint32_t) {};
    hooks.bind_leave = [](void*, uint32_t) {};
    std::memcpy(session.player, "Ada", sizeof "Ada");
    session.list_open = 4;
    session.list_id = 9;
    session.token = 3;
    desk.house_flag = 1;
    bag.races = "HA";
    FrontendMissionSetup filled{};
    ui_read_frontend_mission_keys(
        session, &desk, filled, "Town", "Host", "Game", "Map", 0, 0x77, "blank", hooks
    );
    OA_CHECK(filled.from_service == 1);
    OA_CHECK(filled.creator == 0);
    OA_CHECK(filled.cheats == 1);
    OA_CHECK(filled.ready == 1);
    OA_CHECK(filled.marked == 1);
    OA_CHECK(filled.player_limit == 2);
    OA_CHECK(filled.max_units == 200);
    OA_CHECK(filled.line_of_sight == 2);
    OA_CHECK(filled.location == 1);
    OA_CHECK(filled.watching == 1);
    OA_CHECK(filled.game_kind == 1);
    OA_CHECK(filled.race_ar == 0);
    OA_CHECK(filled.race_ta == 1);
    OA_CHECK(filled.kingdom == 1);
    OA_CHECK(std::strcmp(filled.source_name, "Boneyards") == 0);
    OA_CHECK(filled.source_name[10] == '\0');
    OA_CHECK(std::strcmp(filled.host_text, "Host") == 0);
    OA_CHECK(std::strcmp(filled.player_name, "Ada") == 0);
    OA_CHECK(std::strcmp(filled.mission_name, "blank") == 0);
    OA_CHECK(std::strcmp(filled.game_name, "Game") == 0);
    OA_CHECK(session.joined == 1);
    OA_CHECK(session.title_stop == 0);
    OA_CHECK(desk.ready == 1);
    OA_CHECK(std::strcmp(session.title, "Town") == 0);

    bag.creator_found = 1;
    bag.creator = 5;
    FrontendMissionSetup made{};
    ui_read_frontend_mission_keys(
        session, &desk, made, "Town", "Host", "Game", "Map", 0, 0x77, "blank", hooks
    );
    OA_CHECK(made.creator == 1);
    bag.creator_found = 0;
    bag.creator = 0;

    hooks.disconnect = [](void* context) { static_cast<Bag*>(context)->disconnects += 1; };
    hooks.notify_session = [](void*, uint32_t, const char*) {};
    hooks.lookup_line = [](void*, const char*) { return "need"; };
    hooks.show_notice = [](void*, oa_ref32, const char*, int32_t, int32_t, int32_t, int32_t) {};
    bag.fifth = 5;
    bag.disconnects = 0;
    FrontendMissionSetup fifth_kept{};
    ui_read_frontend_mission_keys(
        session, &desk, fifth_kept, "Town", "Host", "Game", "Map", 0, 0x77, "blank", hooks
    );
    OA_CHECK(bag.disconnects == 0);
    OA_CHECK(fifth_kept.from_service == 1);

    bag.fifth = 0;
    bag.disconnects = 0;
    hooks.expansion_ready = [](void*) { return static_cast<uint8_t>(0); };
    FrontendMissionSetup fifth_clear{};
    ui_read_frontend_mission_keys(
        session, &desk, fifth_clear, "Town", "Host", "Game", "Map", 0, 0x77, "blank", hooks
    );
    OA_CHECK(bag.disconnects == 0);
    hooks.expansion_ready = [](void*) { return static_cast<uint8_t>(1); };

    bag.races = "HZ";
    FrontendMissionSetup zhar{};
    ui_read_frontend_mission_keys(
        session, &desk, zhar, "Town", "Host", "Game", "Map", 0, 0x77, "blank", hooks
    );
    OA_CHECK(zhar.race_zh == 0);

    bag.kingdom = 6;
    bag.races = "";
    FrontendMissionSetup sixth{};
    ui_read_frontend_mission_keys(
        session, &desk, sixth, "Town", "Host", "Game", "Map", 0, 0x77, "blank", hooks
    );
    OA_CHECK(sixth.kingdom == 6);

    bag.kingdom = 1;
    FrontendMissionSetup skipped{};
    ui_read_frontend_mission_keys(
        session, &desk, skipped, "Town", "Host", "Game", "Map", 0, 0x77, "blank", hooks
    );
    OA_CHECK(skipped.kingdom == 0);
    OA_CHECK(skipped.race_cr == 1);

    desk.house_flag = 0;
    bag.fifth = 0;
    FrontendMissionSetup creon{};
    ui_read_frontend_mission_keys(
        session, &desk, creon, "Town", "Host", "Game", "Map", 0, 0x77, "blank", hooks
    );
    OA_CHECK(creon.race_cr == 1);
    OA_CHECK(creon.race_ar == 0);
    OA_CHECK(creon.game_kind == 0);
    OA_CHECK(creon.watching == 2);

    char long_host[80];
    std::memset(long_host, 'Z', sizeof long_host);
    long_host[79] = '\0';
    FrontendMissionSetup trimmed{};
    ui_read_frontend_mission_keys(
        session, &desk, trimmed, "Town", long_host, "Game", "Map", 0, 0x77, "blank", hooks
    );
    OA_CHECK(std::strlen(trimmed.host_text) == 63);
    OA_CHECK(trimmed.host_text[63] == '\0');

    bag.game_type = 6;
    FrontendMissionSetup six{};
    ui_read_frontend_mission_keys(
        session, &desk, six, "Town", "Host", "Game", "Map", 0, 0x77, "blank", hooks
    );
    OA_CHECK(six.game_kind == 1);
    bag.game_type = 7;
    FrontendMissionSetup seven{};
    ui_read_frontend_mission_keys(
        session, &desk, seven, "Town", "Host", "Game", "Map", 0, 0x77, "blank", hooks
    );
    OA_CHECK(seven.game_kind == 2);

    char area[37];
    std::memset(area, 'X', sizeof area);
    std::memcpy(area, "Town", 5);
    area[36] = '\0';
    char map[64];
    std::memset(map, 'M', sizeof map);
    map[50] = '\0';
    FrontendMissionSetup wide_names{};
    ui_read_frontend_mission_keys(
        session, &desk, wide_names, area, "Host", "Game", map, 0, 0x77, "blank", hooks
    );
    OA_CHECK(session.title[4] == '\0');
    OA_CHECK(session.title[5] == '\0');
    OA_CHECK(session.title[8] == '\0');
    OA_CHECK(std::strlen(wide_names.map_text) == 31);
    OA_CHECK(wide_names.map_text[31] == '\0');

    session.list_open = 0;
    hooks.open_menu_file = [](void*, oa_ref32 menu, const char* file, int32_t mode) {
        OA_CHECK(block_bytes(menu) != nullptr);
        OA_CHECK(std::strcmp(file, "MainMenu1.gui") == 0);
        OA_CHECK(mode == 1);
        note("menu");
    };
    hooks.choose_skirmish = [](void*, oa_ref32 menu) { OA_CHECK(block_bytes(menu) != nullptr); };
    g_sizes.clear();
    g_log.clear();
    FrontendMissionSetup closed{};
    ui_read_frontend_mission_keys(
        session, &desk, closed, "Town", "Host", "Game", "Map", 0, 0x77, "blank", hooks
    );
    OA_CHECK(desk.window.close == 1);
    OA_CHECK(g_log == "menu ");
    OA_CHECK(saw(153));
}

constexpr oa_ref32 k_hit = 0x10;
constexpr oa_ref32 k_edit = 0x20;
constexpr oa_ref32 k_text = 0x201;

void check_password() {
    clear_store();
    g_log.clear();
    KingdomsWindow hit{};
    KingdomsSingleEdit edit{};
    place(k_hit, &hit);
    place(k_edit, &edit);
    edit.text.characters = place_text(k_text, "secret-secret-secret", 2);
    edit.text.length = 20;
    PasswordDialog dialog{};
    dialog.stored_code = 7;
    dialog.edit = k_edit;
    messages::ControlClick event{};
    event.source = k_hit;

    struct Rig {
        const char* coded = nullptr;
        int joins = 0;
        int shows = 0;
    } rig;

    PasswordHooks hooks{};
    hooks.context = &rig;
    hooks.store = lobby_store();
    hooks.named = [](void*, const KingdomsWindow&, const char* name) {
        note(name);
        return static_cast<uint8_t>(std::strcmp(name, "Cancel") == 0 ? 1 : 0);
    };
    enter_game_password_handle_password(dialog, event, hooks);
    OA_CHECK(dialog.window.close == 1);
    OA_CHECK(g_log == "Cancel ");

    dialog.window.close = 0;
    g_log.clear();
    hooks.named = [](void*, const KingdomsWindow&, const char* name) {
        return static_cast<uint8_t>(std::strcmp(name, "Ok") == 0 ? 1 : 0);
    };
    hooks.password_code = [](void* context, const char* text) {
        static_cast<Rig*>(context)->coded = text;
        OA_CHECK(std::strcmp(text, "secret-secret-s") == 0);
        return 8u;
    };
    hooks.lookup_line = [](void*, const char* key) { return key; };
    hooks.show_line = [](void* context,
                         oa_ref32 box,
                         KingdomsMesgBox& record,
                         const char* text,
                         int32_t mode,
                         int32_t flag) {
        static_cast<Rig*>(context)->shows += 1;
        OA_CHECK(reinterpret_cast<uint8_t*>(&record) == block_bytes(box));
        OA_CHECK(std::strcmp(text, "PASSWORD_DOES_NOT_MATCH") == 0);
        OA_CHECK(mode == 1 && flag == 0);
    };
    enter_game_password_handle_password(dialog, event, hooks);
    OA_CHECK(dialog.window.close == 0);
    OA_CHECK(rig.coded != nullptr);
    OA_CHECK(rig.shows == 1);
    OA_CHECK(saw(171));
    OA_CHECK(block_bytes(k_text - 1) != nullptr && block_bytes(k_text - 1)[0] == 2);

    hooks.password_code = [](void*, const char*) { return 0x10007u; };
    hooks.find_dialog = [](void*, const char* name, const char* kind) -> KingdomsWindow* {
        OA_CHECK(std::strcmp(name, "SelectGame") == 0);
        OA_CHECK(std::strcmp(kind, "Dialog") == 0);
        static KingdomsWindow select{};
        return &select;
    };
    hooks.join_game = [](void* context, KingdomsWindow*) {
        static_cast<Rig*>(context)->joins += 1;
    };
    enter_game_password_handle_password(dialog, event, hooks);
    OA_CHECK(dialog.window.close == 1);
    OA_CHECK(rig.joins == 1);
    clear_store();
}

// The publisher's name is written as bytes.
constexpr char k_highlight_path[] =
    "Software\\"
    "\x43\x61\x76\x65\x64\x6f\x67\x20\x45\x6e\x74\x65\x72\x74\x61\x69\x6e\x6d\x65\x6e\x74"
    "\\Kingdoms\\Boneyards";

// The publisher's web address is written as bytes, in one literal.
// clang-format off
constexpr char k_directplay_text[] =
    "We recommend you update DirectPlay to version 6.1a to minimize in-game disconnections.  It "
    "is available at "
    "\x68\x74\x74\x70\x3a\x2f\x2f\x77\x77\x77\x2e\x63\x61\x76\x65\x64\x6f\x67\x2e\x63\x6f\x6d\x2f\x64\x70\x6c\x61\x79"
    " .";
// clang-format on

void check_play_dialog() {
    clear_store();
    g_log.clear();
    SelectGame screen{};
    PlayDialogHooks hooks{};
    hooks.store = lobby_store();
    hooks.open_file = [](void*, const char* file, int32_t a, int32_t b, int32_t c) {
        OA_CHECK(std::strcmp(file, "SelectGame.gui") == 0);
        OA_CHECK(a == 0 && b == 1 && c == 1);
    };
    hooks.prepare = [](void*, int32_t kind) { OA_CHECK(kind == 3); };

    struct PlayBag {
        int notices = 0;
        int marks[2]{};
        int mark_count = 0;
    } play;

    KingdomsWindow info_box{};
    place(0x30, &info_box);
    hooks.context = &play;
    hooks.find_widget = [](void*, const char* name, const char*) -> oa_ref32 {
        note(name);
        if (std::strcmp(name, "GameInfoTemplate") == 0)
            return 0x30;
        return 0;
    };
    hooks.read_template = [](void*, SelectGame*, KingdomsWindow*) {};
    hooks.lay_out = [](void*, KingdomsWindow*) {};
    hooks.mark_list = [](void* context, SelectGame*, int32_t flag) {
        auto* play = static_cast<PlayBag*>(context);
        OA_CHECK(play->mark_count < 2);
        if (play->mark_count < 2)
            play->marks[play->mark_count] = flag;
        play->mark_count += 1;
    };
    hooks.tint_back = [](void*, int32_t red, int32_t green, int32_t blue, int32_t alpha) {
        OA_CHECK(red == 190 && green == 175 && blue == 90 && alpha == 100);
    };
    hooks.tint_front = hooks.tint_back;
    hooks.apply_name = [](void*, SelectGame*, const char* text) { note(text); };
    hooks.refresh_games = [](void*, SelectGame*) { note("refresh"); };
    hooks.directplay_current = [](void*) { return static_cast<uint8_t>(0); };
    hooks.read_highlight = [](void*, const char* name, char* buffer, int32_t bytes) {
        OA_CHECK(std::strcmp(name, "BYHighlightBY") == 0);
        OA_CHECK(bytes == 8);
        OA_CHECK(std::strcmp(buffer, "0") == 0);
    };
    hooks.write_highlight = [](void*, const char* path, const char*, const char* text) {
        OA_CHECK(std::strcmp(path, k_highlight_path) == 0);
        OA_CHECK(std::strcmp(text, "1") == 0);
        note("wrote");
    };
    hooks.show_promo = [](void*,
                          oa_ref32 promo,
                          const char* text,
                          int32_t x,
                          int32_t y,
                          int32_t z,
                          int32_t mode,
                          int32_t flag) {
        OA_CHECK(block_bytes(promo) != nullptr);
        OA_CHECK(
            std::strcmp(
                text,
                "Free internet play on the boneyards. Think you're pretty good? "
                "Prove it."
            ) == 0
        );
        OA_CHECK(x == 454 && y == 57 && z == 175 && mode == 1 && flag == 0);
    };
    OA_CHECK(ui_fill_boneyards_play_dialog(screen, 0, 0, "Game", "blank", 0, hooks) == &screen);
    OA_CHECK(screen.extra == 0);
    OA_CHECK(info_box.close == 1);
    OA_CHECK(g_log == "Name GameList GameInfoTemplate blank refresh wrote ");
    OA_CHECK(saw(336));
    OA_CHECK(!saw(135));
    OA_CHECK(play.mark_count == 1);
    OA_CHECK(play.marks[0] == 1);
    play.mark_count = 0;

    g_sizes.clear();
    g_log.clear();
    hooks.arm_host = [](void*) {};
    hooks.bind_host = [](void*) {};
    hooks.publish_game = [](void*, const char*) {};
    hooks.open_host_form = [](void*, oa_ref32 form) { OA_CHECK(block_bytes(form) != nullptr); };
    hooks.directplay_current = [](void*) { return static_cast<uint8_t>(1); };
    hooks.show_notice =
        [](
            void* context, oa_ref32, const char* text, int32_t mode, int32_t a, int32_t b, int32_t c
        ) {
            static_cast<PlayBag*>(context)->notices += 1;
            OA_CHECK(std::strcmp(text, k_directplay_text) == 0);
            OA_CHECK(mode == 1 && a == 0 && b == 0 && c == 0);
        };
    ui_fill_boneyards_play_dialog(screen, 1, 1, "Game", "blank", 0, hooks);
    OA_CHECK(play.notices == 1);
    OA_CHECK(saw(135));
    OA_CHECK(saw(177));
    OA_CHECK(play.mark_count == 2);
    OA_CHECK(play.marks[0] == 1);
    OA_CHECK(play.marks[1] == 0);
    clear_store();
}

void check_host_and_maps() {
    clear_store();
    g_log.clear();

    struct HostRig {
        KingdomsWindow hit{};
        KingdomsWindow select{};
        KingdomsSingleEdit player{};
        KingdomsSingleEdit game{};
        KingdomsSingleEdit third{};
        KingdomsWindow side{};
    } rig;

    place(k_hit, &rig.hit);
    place(0x41, &rig.player);
    place(0x42, &rig.game);
    place(0x43, &rig.third);
    place(0x44, &rig.side);
    HostForm form{};
    messages::ControlClick event{};
    event.source = k_hit;
    HostFormHooks hooks{};
    hooks.context = &rig;
    hooks.store = lobby_store();
    hooks.named = [](void*, const KingdomsWindow&, const char* name) {
        return static_cast<uint8_t>(std::strcmp(name, "Ok") == 0 ? 1 : 0);
    };
    hooks.find_widget = [](void*, const char* name, const char*) -> KingdomsWindow* {
        note(name);
        return nullptr;
    };
    hooks.focus_widget = [](void*, KingdomsWindow*) {};
    hooks.lookup_line = [](void*, const char* key) { return key; };
    hooks.show_line =
        [](void*, oa_ref32, KingdomsMesgBox&, const char* text, int32_t mode, int32_t flag) {
            OA_CHECK(std::strcmp(text, "YOU_MUST_ENTER_A_NAME") == 0);
            OA_CHECK(mode == 1 && flag == 0);
        };
    host_game_handle_host_form(form, event, hooks);
    OA_CHECK(form.window.close == 0);
    OA_CHECK(g_log == "PlayerName ");

    g_log.clear();
    form.player_name = 0x41;
    rig.player.text.characters = place_text(0x301, "Ada", 1);
    hooks.show_line =
        [](void*, oa_ref32, KingdomsMesgBox&, const char* text, int32_t mode, int32_t flag) {
            OA_CHECK(std::strcmp(text, "YOU_MUST_ENTER_A_GAME_NAME") == 0);
            OA_CHECK(mode == 1 && flag == 0);
        };
    host_game_handle_host_form(form, event, hooks);
    OA_CHECK(g_log == "GameName ");

    form.game_name = 0x42;
    rig.game.text.characters = place_text(0x401, "Match", 1);
    form.third_line = 0x43;
    rig.third.text.characters = place_text(0x501, "third", 1);
    form.side = 0x44;
    rig.side.state_index = 4;
    hooks.expansion_ready = [](void*) { return static_cast<uint8_t>(1); };
    hooks.register_player = [](void*,
                               const char* player_name,
                               const char* game_name,
                               const char* third_name,
                               int32_t crusade) {
        OA_CHECK(player_name != nullptr && std::strcmp(player_name, "Ada") == 0);
        OA_CHECK(game_name != nullptr && std::strcmp(game_name, "Match") == 0);
        OA_CHECK(third_name != nullptr && std::strcmp(third_name, "third") == 0);
        OA_CHECK(crusade == 1);
    };
    hooks.open_room = [](void*, oa_ref32 room, int32_t mode, int32_t flag) {
        OA_CHECK(block_bytes(room) != nullptr);
        OA_CHECK(mode == 1 && flag == 0);
    };
    hooks.close_select = [](void*, int32_t flag) { OA_CHECK(flag == 0); };
    hooks.find_dialog = [](void* context, const char*, const char*) -> KingdomsWindow* {
        return &static_cast<HostRig*>(context)->select;
    };
    hooks.leave_lobby = [](void*) { note("left"); };
    g_sizes.clear();
    g_log.clear();
    host_game_handle_host_form(form, event, hooks);
    OA_CHECK(form.window.close == 1);
    OA_CHECK(rig.select.close == 1);
    OA_CHECK(saw(436));
    OA_CHECK(g_log == "left ");

    hooks.expansion_ready = [](void*) { return static_cast<uint8_t>(0); };
    hooks.register_player = [](void*, const char*, const char*, const char*, int32_t crusade) {
        OA_CHECK(crusade == 0);
    };
    rig.select.close = 0;
    g_log.clear();
    host_game_handle_host_form(form, event, hooks);
    OA_CHECK(rig.select.close == 1);

    profiles::MapChooser menu{};
    menu.selected = 1;
    menu.original = 2;
    event.kind = 2;
    MapChoiceHooks maps{};
    maps.store = lobby_store();
    maps.named = [](void*, const KingdomsWindow&, const char* name) {
        return static_cast<uint8_t>(std::strcmp(name, "MapList") == 0 ? 1 : 0);
    };
    int taken = 0;
    maps.context = &taken;
    maps.refresh_maps = [](void*, profiles::MapChooser*) {};
    maps.take_map = [](void* context, oa_ref32) { *static_cast<int*>(context) += 1; };
    maps.confirm_map = [](void*) {};
    choose_map_menu_handle_map_choice(menu, event, maps);
    OA_CHECK(menu.dialog.close == 1);
    OA_CHECK(taken == 1);
    event.kind = 1;
    menu.dialog.close = 0;
    choose_map_menu_handle_map_choice(menu, event, maps);
    OA_CHECK(menu.dialog.close == 0);

    menu.view_only = 1;
    maps.named = [](void*, const KingdomsWindow&, const char* name) {
        return static_cast<uint8_t>(std::strcmp(name, "OK") == 0 ? 1 : 0);
    };
    choose_map_menu_handle_map_choice(menu, event, maps);
    OA_CHECK(taken == 1);
    OA_CHECK(menu.dialog.close == 1);

    profiles::MapChooser unlocked{};
    OA_CHECK(unlocked.view_only == 0);
    unlocked.selected = 3;
    int picks = 0;
    MapChoiceHooks open_maps{};
    open_maps.context = &picks;
    open_maps.store = lobby_store();
    open_maps.named = [](void*, const KingdomsWindow&, const char* name) {
        return static_cast<uint8_t>(std::strcmp(name, "OK") == 0 ? 1 : 0);
    };
    open_maps.take_map = [](void* context, oa_ref32) { *static_cast<int*>(context) += 1; };
    open_maps.confirm_map = [](void*) {};
    choose_map_menu_handle_map_choice(unlocked, event, open_maps);
    OA_CHECK(picks == 1);
    OA_CHECK(unlocked.dialog.close == 1);
    clear_store();
}

void check_options() {
    clear_store();

    struct OptionRig {
        KingdomsWindow widgets[12]{};
        int paints = 0;
    } rig;

    MatchOptionRow row{};
    for (int index = 0; index < 12; ++index) {
        row.picture[index] = static_cast<oa_ref32>(index + 1);
        place(row.picture[index], &rig.widgets[index]);
    }
    rig.widgets[0].state_index = 1;
    KingdomsMatchSettings settings{};
    KingdomsPlayerInfo info{};
    MatchOptionHooks hooks{};
    hooks.context = &rig;
    hooks.store = lobby_store();
    hooks.set_state = [](void* context, KingdomsWindow& widget, int32_t state) {
        widget.state_index = state;
        static_cast<OptionRig*>(context)->paints += 1;
    };
    hooks.cheat_picture = [](void*, const KingdomsMatchSettings*, const int32_t* mark) {
        OA_CHECK(mark != nullptr && *mark == 1);
        return static_cast<uint8_t>(0);
    };
    hooks.set_range = [](void*, KingdomsWindow&, int32_t range) { OA_CHECK(range == 480); };
    hooks.set_position = [](void*, KingdomsWindow&, int32_t position) {
        OA_CHECK(position == 180);
    };
    hooks.set_caption = [](void*, KingdomsWindow&, const char* text, int32_t flag) {
        OA_CHECK(text != nullptr && std::strcmp(text, "200") == 0);
        OA_CHECK(flag == 0);
    };
    settings.unit_modulus = 200;
    int32_t mark = 1;
    ui_apply_match_option_widgets(row, 0, 0, settings, info, &mark, 0, hooks);
    OA_CHECK(rig.paints == 0);

    row.live = 1;
    settings.monarch_death = 0;
    settings.option_high = 0;
    ui_apply_match_option_widgets(row, 0, 0, settings, info, &mark, 0, hooks);
    OA_CHECK(rig.widgets[0].state_index == 0);
    OA_CHECK(rig.widgets[1].state_index == 0);
    OA_CHECK(rig.widgets[2].state_index == 0);
    OA_CHECK(rig.widgets[3].state_index == 0);
    OA_CHECK(rig.widgets[4].state_index == 3);
    OA_CHECK(rig.widgets[7].state_index == 4);
    OA_CHECK(rig.widgets[10].state_index == 2);

    settings.disable_map_script = 1;
    settings.option_high = 1;
    settings.unit_modulus = 900;
    info.flags_hi = static_cast<uint8_t>(OA_KINGDOMS_INFO_HI_HOST);
    hooks.set_range = [](void*, KingdomsWindow&, int32_t range) { OA_CHECK(range == 780); };
    hooks.set_position = [](void*, KingdomsWindow&, int32_t position) {
        OA_CHECK(position == 780);
    };
    hooks.set_caption = [](void*, KingdomsWindow&, const char* text, int32_t) {
        OA_CHECK(text != nullptr && std::strcmp(text, "900") == 0);
    };
    hooks.cheat_picture = [](void*, const KingdomsMatchSettings*, const int32_t*) {
        return static_cast<uint8_t>(1);
    };
    ui_apply_match_option_widgets(row, 0, 0, settings, info, &mark, 0, hooks);
    OA_CHECK(rig.widgets[4].state_index == 4);
    OA_CHECK(rig.widgets[6].state_index == 4);
    OA_CHECK(rig.widgets[7].state_index == 3);
    OA_CHECK(rig.widgets[8].state_index == 4);
    OA_CHECK(rig.widgets[10].state_index == 2);
    clear_store();
}

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/frontend/tests/cases/lobby_test.txt"
};

// Places one book with three mission nodes: the sentinel and two pages.
struct Shelf {
    LobbyBookNode book{};
    LobbyMissionNode pages[3]{};
    profiles::PageCursor account{};

    void place_all() {
        place(0x60, &book);
        place(0x70, &pages[0]);
        place(0x71, &pages[1]);
        place(0x72, &pages[2]);
        account.current = 0x60;
        book.node.book.sentinel = 0x70;
    }
};

void check_book() {
    clear_store();
    g_log.clear();
    messages::ControlClick event{};
    event.source = 13;
    KeyHooks keys{};
    keys.store = lobby_store();
    keys.enter_or_escape = [](void*, KingdomsWindow&, const messages::ControlClick* key) {
        OA_CHECK(key != nullptr && key->source == 13);
        return static_cast<uint8_t>(7);
    };

    BookScreen screen{};
    CheatLine line{};
    Shelf shelf;
    shelf.place_all();
    shelf.book.node.book.count = 40;
    keys.enter_or_escape = [](void*, KingdomsWindow&, const messages::ControlClick*) {
        return static_cast<uint8_t>(0);
    };

    struct KeyBag {
        CheatLine* line = nullptr;
        int longs = 0;
        int exits = 0;
    } key_bag;

    key_bag.line = &line;
    keys.context = &key_bag;
    keys.on_exit = [](void* context) {
        auto* bag = static_cast<KeyBag*>(context);
        bag->exits += 1;
        if (bag->exits == 1) {
            const uint8_t* block = block_bytes(bag->line->text.characters - 1);
            OA_CHECK(block != nullptr);
            if (block != nullptr) {
                OA_CHECK(block[0] == 0);
                OA_CHECK(block[7] == '\0');
                OA_CHECK(std::memcmp(block + 1, "xxxxxx", 6) == 0);
            }
        }
        note("exit");
    };
    event.source = static_cast<uint32_t>('i');
    OA_CHECK(bod_main_on_key(screen, event, line, shelf.account, keys) == 1);
    const uint8_t* text = block_bytes(line.text.characters - 1);
    OA_CHECK(
        text != nullptr && std::strcmp(reinterpret_cast<const char*>(text + 1), "xxxxxxi") == 0
    );
    OA_CHECK(shelf.book.mission_total == 0);
    OA_CHECK(g_log == "exit ");
    OA_CHECK(count_size(8) == 1);

    CheatLine typed{};
    typed.primed = 1;
    typed.text.characters = place_text(0x801, "wasab", 0);
    typed.text.length = 5;
    typed.text.capacity = 6;
    g_sizes.clear();
    bod_main_on_key(screen, event, typed, shelf.account, keys);
    OA_CHECK(g_sizes.empty());
    text = block_bytes(0x800);
    OA_CHECK(
        text != nullptr && std::strcmp(reinterpret_cast<const char*>(text + 1), "wasabi") == 0
    );
    OA_CHECK(shelf.book.mission_total == 40);

    CheatLine blocked{};
    blocked.text.characters = place_text(0x901, "wasab", 0);
    blocked.text.length = 5;
    blocked.text.capacity = 0;
    blocked.primed = 1;
    g_fail_size = 8;
    bod_main_on_key(screen, event, blocked, shelf.account, keys);
    g_fail_size = 0;
    OA_CHECK(blocked.text.length == 5);
    OA_CHECK(blocked.text.characters == 0x901);

    CheatLine starved{};
    g_fail_all = true;
    bod_main_on_key(screen, event, starved, shelf.account, keys);
    g_fail_all = false;
    OA_CHECK(starved.text.characters == 0);
    OA_CHECK(starved.text.capacity == 0);

    std::string wide(4100, 'a');
    CheatLine long_line{};
    long_line.primed = 1;
    long_line.text.characters = place_text(0xa01, wide.c_str(), 0);
    long_line.text.capacity = 4100;
    long_line.text.length = 4095;
    keys.text_too_long = [](void* context) { static_cast<KeyBag*>(context)->longs += 1; };
    bod_main_on_key(screen, event, long_line, shelf.account, keys);
    OA_CHECK(key_bag.longs == 0);
    OA_CHECK(long_line.text.length == 4096);
    text = block_bytes(0xa00);
    OA_CHECK(text != nullptr && text[1 + 4095] == 'i');
    long_line.text.length = 4096;
    bod_main_on_key(screen, event, long_line, shelf.account, keys);
    OA_CHECK(key_bag.longs == 0);
    OA_CHECK(long_line.text.length == 4096);
    long_line.text.length = 0xfffffffdU;
    bod_main_on_key(screen, event, long_line, shelf.account, keys);
    OA_CHECK(key_bag.longs == 0);
    long_line.text.length = 0xfffffffeU;
    bod_main_on_key(screen, event, long_line, shelf.account, keys);
    OA_CHECK(key_bag.longs == 1);

    shelf.pages[0].node.links.next = 0x71;
    shelf.pages[1].node.links.next = 0x72;
    shelf.pages[1].mission_index = 1;
    shelf.pages[2].mission_index = 4;
    shelf.book.node.book.current = 0x71;
    shelf.book.mission_total = 3;

    struct Pages {
        KingdomsWindow previous{};
        KingdomsWindow next{};
    } buttons;

    PageHooks pages_hooks{};
    pages_hooks.context = &buttons;
    pages_hooks.store = lobby_store();
    pages_hooks.find_widget =
        [](void* context, BookScreen*, const char* name, const char*) -> KingdomsWindow* {
        auto* buttons = static_cast<Pages*>(context);
        if (name != nullptr && std::strcmp(name, "PreviousPage") == 0)
            return &buttons->previous;
        return &buttons->next;
    };
    pages_hooks.set_state = [](void*, KingdomsWindow& widget, int32_t state) {
        widget.state_index = state;
        return state;
    };
    screen.pending = 0;
    OA_CHECK(bod_main_refresh_page(screen, shelf.account, "Ada", 1, "", pages_hooks) == 2);
    buttons.previous.state_index = 1;
    buttons.next.state_index = 1;
    shelf.book.node.book.current = 0x70;
    bod_main_refresh_page(screen, shelf.account, "Ada", 1, "", pages_hooks);
    OA_CHECK(buttons.previous.state_index == 1);
    OA_CHECK(buttons.next.state_index == 0);

    shelf.book.node.book.current = 0x71;
    buttons.previous.state_index = 0;
    buttons.next.state_index = 0;
    bod_main_refresh_page(screen, shelf.account, "Ada", 1, "", pages_hooks);
    OA_CHECK(buttons.previous.state_index == 0);
    OA_CHECK(buttons.next.state_index == 2);

    shelf.pages[1].mission_index = 3;
    buttons.previous.state_index = 0;
    buttons.next.state_index = 1;
    bod_main_refresh_page(screen, shelf.account, "Ada", 1, "", pages_hooks);
    OA_CHECK(buttons.next.state_index == 0);

    buttons.next.state_index = 0;
    buttons.previous.state_index = 0;
    bod_main_refresh_page(screen, shelf.account, "Ada", 1, "", pages_hooks);
    OA_CHECK(buttons.next.state_index == 0);

    screen.pending = 1;
    screen.mode = 1;
    pages_hooks.several_books = [](void*) { return static_cast<uint8_t>(0); };
    pages_hooks.apply_page = [](void*, const char* name, const char* looked) {
        OA_CHECK(name != nullptr && std::strcmp(name, "Ada") == 0);
        OA_CHECK(looked == nullptr);
        note("applied");
    };
    g_log.clear();
    bod_main_refresh_page(screen, shelf.account, "Ada", 1, "blank", pages_hooks);
    OA_CHECK(screen.pending == 0);
    OA_CHECK(g_log == "applied ");

    screen.pending = 1;
    screen.mode = 1;
    shelf.book.node.book.name.characters = place_text(0xb01, "Book", 1);
    pages_hooks.several_books = [](void*) { return static_cast<uint8_t>(1); };
    pages_hooks.lookup_line = [](void*, const char* key) {
        OA_CHECK(key != nullptr && std::strcmp(key, "Book") == 0);
        return "Looked";
    };
    pages_hooks.apply_page = [](void*, const char*, const char* looked) {
        OA_CHECK(looked != nullptr && std::strcmp(looked, "Looked") == 0);
        note("looked");
    };
    g_log.clear();
    bod_main_refresh_page(screen, shelf.account, "Ada", 1, "blank", pages_hooks);
    OA_CHECK(g_log == "looked ");

    screen.pending = 1;
    screen.mode = 0;
    pages_hooks.open_section = [](void*, int32_t mode, const char* section) {
        OA_CHECK(mode == 1);
        OA_CHECK(section != nullptr && std::strcmp(section, "GameOptions") == 0);
        note("section");
    };
    pages_hooks.read_favorite = [](void*, const char*, char*, int32_t, const char*) {};
    pages_hooks.open_player_campaign = [](void*, oa_ref32 chooser, const char*, const char*) {
        OA_CHECK(block_bytes(chooser) != nullptr);
        note("campaign");
    };
    pages_hooks.close_section = [](void*) { note("closed"); };
    g_sizes.clear();
    g_log.clear();
    bod_main_refresh_page(screen, shelf.account, "Ada", 1, "blank", pages_hooks);
    OA_CHECK(saw(449));
    OA_CHECK(g_log == "section campaign closed ");
    clear_store();
}

void quiet_play(PlayDialogHooks& hooks) {
    hooks.store = lobby_store();
    hooks.open_file = [](void*, const char*, int32_t, int32_t, int32_t) {};
    hooks.prepare = [](void*, int32_t) {};
    hooks.find_widget = [](void*, const char*, const char*) -> oa_ref32 { return 0; };
    hooks.read_template = [](void*, SelectGame*, KingdomsWindow*) {};
    hooks.lay_out = [](void*, KingdomsWindow*) {};
    hooks.mark_list = [](void*, SelectGame*, int32_t) {};
    hooks.tint_back = [](void*, int32_t, int32_t, int32_t, int32_t) {};
    hooks.tint_front = hooks.tint_back;
    hooks.apply_name = [](void*, SelectGame*, const char*) {};
    hooks.refresh_games = [](void*, SelectGame*) {};
    hooks.directplay_current = [](void*) { return static_cast<uint8_t>(0); };
    hooks.read_highlight = [](void*, const char*, char* buffer, int32_t) {
        buffer[0] = '2';
        buffer[1] = '\0';
    };
}

enum UiReadFrontendMissionKeysBuffer : int8_t {
    ui_read_frontend_mission_keys_desk,
    ui_read_frontend_mission_keys_message
};

struct UiReadFrontendMissionKeysCase {
    const char* name{};
    uint32_t mission{};
    uint32_t name2{};
    uint32_t name3{};
    uint32_t name4{};
    int32_t code{};
    uint32_t extra{};
    uint8_t desk_kind{};
    uint8_t desk_cleared{};
    /// Index into ui_read_frontend_mission_keys_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ui_read_frontend_mission_keys_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum UiReadFrontendMissionKeysCalled : uint8_t {
    ui_read_frontend_mission_keys_calls_allocate,
    ui_read_frontend_mission_keys_calls_show
};

inline const auto& ui_read_frontend_mission_keys_cases =
    reference_file.cases<UiReadFrontendMissionKeysCase, 5>("ui_read_frontend_mission_keys");
inline const auto& ui_read_frontend_mission_keys_changes =
    reference_file.changes<4>("ui_read_frontend_mission_keys");
inline const auto& ui_read_frontend_mission_keys_calls =
    reference_file.calls<UiReadFrontendMissionKeysCalled, 6, 8>("ui_read_frontend_mission_keys");

enum PasswordReviewBuffer : int8_t {
    password_review_dialog,
    password_review_event,
    password_review_control,
    password_review_message
};

struct PasswordReviewCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref click{};
    oa::test::Ref dialog_edit{};
    uint16_t dialog_code{};
    oa::test::Ref event_widget{};
    /// Index into password_review_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into password_review_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PasswordReviewCalled : uint8_t {
    password_review_calls_named,
    password_review_calls_hash,
    password_review_calls_allocate,
    password_review_calls_lookup_line,
    password_review_calls_show_line,
    password_review_calls_find_dialog
};

using PasswordReviewCall = oa::test::Call<PasswordReviewCalled, 3>;

inline const auto& password_review_cases =
    reference_file.cases<PasswordReviewCase, 6>("password_review");
inline const auto& password_review_changes = reference_file.changes<3>("password_review");
inline const auto& password_review_calls =
    reference_file.calls<PasswordReviewCalled, 3, 27>("password_review");

enum UiFillBoneyardsPlayDialogBuffer : int8_t {
    ui_fill_boneyards_play_dialog_dialog,
    ui_fill_boneyards_play_dialog_edit,
    ui_fill_boneyards_play_dialog_list,
    ui_fill_boneyards_play_dialog_group,
    ui_fill_boneyards_play_dialog_panel,
    ui_fill_boneyards_play_dialog_message
};

struct UiFillBoneyardsPlayDialogCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t mode{};
    uint32_t alt{};
    uint8_t warn{};
    oa::test::Ref result{};
    bool mode_written{};
    uint32_t mode_after{};
    bool alt_written{};
    uint32_t alt_after{};
    bool warn_written{};
    uint8_t warn_after{};
    /// Index into ui_fill_boneyards_play_dialog_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ui_fill_boneyards_play_dialog_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum UiFillBoneyardsPlayDialogCalled : uint8_t {
    ui_fill_boneyards_play_dialog_calls_bind,
    ui_fill_boneyards_play_dialog_calls_init_list,
    ui_fill_boneyards_play_dialog_calls_init_group,
    ui_fill_boneyards_play_dialog_calls_tag,
    ui_fill_boneyards_play_dialog_calls_find_control,
    ui_fill_boneyards_play_dialog_calls_place,
    ui_fill_boneyards_play_dialog_calls_list_ready,
    ui_fill_boneyards_play_dialog_calls_set_flag,
    ui_fill_boneyards_play_dialog_calls_size_a,
    ui_fill_boneyards_play_dialog_calls_size_b,
    ui_fill_boneyards_play_dialog_calls_use_table,
    ui_fill_boneyards_play_dialog_calls_arm,
    ui_fill_boneyards_play_dialog_calls_read_pref,
    ui_fill_boneyards_play_dialog_calls_apply_pref,
    ui_fill_boneyards_play_dialog_calls_allocate,
    ui_fill_boneyards_play_dialog_calls_build_panel,
    ui_fill_boneyards_play_dialog_calls_plain,
    ui_fill_boneyards_play_dialog_calls_needs_update,
    ui_fill_boneyards_play_dialog_calls_show,
    ui_fill_boneyards_play_dialog_calls_copy_key,
    ui_fill_boneyards_play_dialog_calls_registry_probe
};

inline const auto& ui_fill_boneyards_play_dialog_cases =
    reference_file.cases<UiFillBoneyardsPlayDialogCase, 4>("ui_fill_boneyards_play_dialog");
inline const auto& ui_fill_boneyards_play_dialog_changes =
    reference_file.changes<68>("ui_fill_boneyards_play_dialog");
inline const auto& ui_fill_boneyards_play_dialog_calls =
    reference_file.calls<UiFillBoneyardsPlayDialogCalled, 6, 79>("ui_fill_boneyards_play_dialog");

enum HostGameHandleHostFormBuffer : int8_t {
    host_game_handle_host_form_dialog,
    host_game_handle_host_form_event,
    host_game_handle_host_form_widget,
    host_game_handle_host_form_player,
    host_game_handle_host_form_game,
    host_game_handle_host_form_message,
    host_game_handle_host_form_found,
    host_game_handle_host_form_text
};

struct HostGameHandleHostFormCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref click{};
    oa::test::Ref dialog_edit_player{};
    oa::test::Ref dialog_edit_game{};
    oa::test::Ref event_widget{};
    uint8_t text_share{};
    /// Index into host_game_handle_host_form_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into host_game_handle_host_form_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HostGameHandleHostFormCalled : uint8_t {
    host_game_handle_host_form_calls_named,
    host_game_handle_host_form_calls_copy_text,
    host_game_handle_host_form_calls_find_control,
    host_game_handle_host_form_calls_focus,
    host_game_handle_host_form_calls_allocate,
    host_game_handle_host_form_calls_lookup_line,
    host_game_handle_host_form_calls_show_line,
    host_game_handle_host_form_calls_open_battle,
    host_game_handle_host_form_calls_after_open,
    host_game_handle_host_form_calls_find_dialog,
    host_game_handle_host_form_calls_leave,
    host_game_handle_host_form_calls_release
};

using HostGameHandleHostFormCall = oa::test::Call<HostGameHandleHostFormCalled, 4>;

inline const auto& host_game_handle_host_form_cases =
    reference_file.cases<HostGameHandleHostFormCase, 4>("host_game_handle_host_form");
inline const auto& host_game_handle_host_form_changes =
    reference_file.changes<3>("host_game_handle_host_form");
inline const auto& host_game_handle_host_form_calls =
    reference_file.calls<HostGameHandleHostFormCalled, 4, 18>("host_game_handle_host_form");

enum UiOpenBattleMenuBuffer : int8_t {
    ui_open_battle_menu_dialog,
    ui_open_battle_menu_edit_a,
    ui_open_battle_menu_edit_b,
    ui_open_battle_menu_edit_c,
    ui_open_battle_menu_side,
    ui_open_battle_menu_battle,
    ui_open_battle_menu_text
};

struct UiOpenBattleMenuCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref dialog_edit_a{};
    oa::test::Ref dialog_edit_b{};
    oa::test::Ref dialog_edit_c{};
    oa::test::Ref dialog_side{};
    uint32_t side_kind{};
    uint8_t text_share{};
    /// Index into ui_open_battle_menu_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ui_open_battle_menu_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum UiOpenBattleMenuCalled : uint8_t {
    ui_open_battle_menu_calls_crusade,
    ui_open_battle_menu_calls_copy_text,
    ui_open_battle_menu_calls_publish,
    ui_open_battle_menu_calls_allocate,
    ui_open_battle_menu_calls_construct,
    ui_open_battle_menu_calls_release
};

inline const auto& ui_open_battle_menu_cases =
    reference_file.cases<UiOpenBattleMenuCase, 3>("ui_open_battle_menu");
inline const auto& ui_open_battle_menu_changes = reference_file.changes<4>("ui_open_battle_menu");
inline const auto& ui_open_battle_menu_calls =
    reference_file.calls<UiOpenBattleMenuCalled, 4, 20>("ui_open_battle_menu");

enum ChooseMapMenuHandleMapChoiceBuffer : int8_t {
    choose_map_menu_handle_map_choice_menu,
    choose_map_menu_handle_map_choice_event,
    choose_map_menu_handle_map_choice_widget,
    choose_map_menu_handle_map_choice_label_ok,
    choose_map_menu_handle_map_choice_label_cancel,
    choose_map_menu_handle_map_choice_world
};

struct ChooseMapMenuHandleMapChoiceCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref click{};
    oa::test::Ref menu_name_ok{};
    oa::test::Ref menu_name_cancel{};
    uint8_t menu_locked{};
    uint32_t event_code{};
    oa::test::Ref event_widget{};
    oa::test::Ref world_ref{};
    /// Index into choose_map_menu_handle_map_choice_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into choose_map_menu_handle_map_choice_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ChooseMapMenuHandleMapChoiceCalled : uint8_t {
    choose_map_menu_handle_map_choice_calls_named,
    choose_map_menu_handle_map_choice_calls_choose,
    choose_map_menu_handle_map_choice_calls_refresh,
    choose_map_menu_handle_map_choice_calls_map_click
};

using ChooseMapMenuHandleMapChoiceCall = oa::test::Call<ChooseMapMenuHandleMapChoiceCalled, 2>;

inline const auto& choose_map_menu_handle_map_choice_cases =
    reference_file.cases<ChooseMapMenuHandleMapChoiceCase, 6>("choose_map_menu_handle_map_choice");
inline const auto& choose_map_menu_handle_map_choice_changes =
    reference_file.changes<4>("choose_map_menu_handle_map_choice");
inline const auto& choose_map_menu_handle_map_choice_calls =
    reference_file.calls<ChooseMapMenuHandleMapChoiceCalled, 2, 20>(
        "choose_map_menu_handle_map_choice"
    );

enum UiApplyMatchOptionWidgetsBuffer : int8_t {
    ui_apply_match_option_widgets_menu,
    ui_apply_match_option_widgets_pic0,
    ui_apply_match_option_widgets_pic1,
    ui_apply_match_option_widgets_pic2,
    ui_apply_match_option_widgets_pic3,
    ui_apply_match_option_widgets_pic4,
    ui_apply_match_option_widgets_pic5,
    ui_apply_match_option_widgets_pic6,
    ui_apply_match_option_widgets_pic7,
    ui_apply_match_option_widgets_pic8,
    ui_apply_match_option_widgets_pic9,
    ui_apply_match_option_widgets_pic10,
    ui_apply_match_option_widgets_world,
    ui_apply_match_option_widgets_player,
    ui_apply_match_option_widgets_holder,
    ui_apply_match_option_widgets_settings
};

struct UiApplyMatchOptionWidgetsCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t unused{};
    uint8_t force{};
    oa::test::Ref menu_p0{};
    oa::test::Ref menu_p1{};
    oa::test::Ref menu_p2{};
    oa::test::Ref menu_p3{};
    oa::test::Ref menu_p4{};
    oa::test::Ref menu_p5{};
    oa::test::Ref menu_p6{};
    oa::test::Ref menu_p7{};
    oa::test::Ref menu_p8{};
    oa::test::Ref menu_p9{};
    oa::test::Ref menu_p10{};
    oa::test::Ref menu_p11{};
    uint8_t menu_live{};
    uint8_t menu_held{};
    uint32_t pic0_state{};
    oa::test::Ref world_player{};
    uint8_t world_index{};
    uint8_t player_flag{};
    oa::test::Ref holder_options{};
    uint32_t settings_bound{};
    uint32_t settings_slider{};
    uint8_t settings_b14{};
    uint8_t settings_b15{};
    uint8_t settings_b16{};
    uint8_t settings_disable{};
    uint8_t settings_b1a{};
    uint8_t settings_b1b{};
    uint8_t settings_b1c{};
    uint32_t gate{};
    oa::test::Ref world_ref{};
    oa::test::Ref holder_ref{};
    bool gate_written{};
    uint32_t gate_after{};
    /// Index into ui_apply_match_option_widgets_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum UiApplyMatchOptionWidgetsCalled : uint8_t {
    ui_apply_match_option_widgets_calls_set_state,
    ui_apply_match_option_widgets_calls_script_flag,
    ui_apply_match_option_widgets_calls_slider_max,
    ui_apply_match_option_widgets_calls_slider_value
};

inline const auto& ui_apply_match_option_widgets_cases =
    reference_file.cases<UiApplyMatchOptionWidgetsCase, 4>("ui_apply_match_option_widgets");
inline const auto& ui_apply_match_option_widgets_calls =
    reference_file.calls<UiApplyMatchOptionWidgetsCalled, 2, 31>("ui_apply_match_option_widgets");

enum BodMainRefreshPageBuffer : int8_t {
    bod_main_refresh_page_screen,
    bod_main_refresh_page_prev,
    bod_main_refresh_page_next,
    bod_main_refresh_page_book,
    bod_main_refresh_page_head,
    bod_main_refresh_page_first,
    bod_main_refresh_page_other,
    bod_main_refresh_page_made
};

struct BodMainRefreshPageCase {
    const char* name{};
    oa::test::Ref self{};
    uint8_t screen_pending{};
    uint32_t screen_mode{};
    uint32_t prev_state{};
    uint32_t next_state{};
    oa::test::Ref book_chars{};
    oa::test::Ref book_head{};
    oa::test::Ref book_current{};
    int32_t book_total{};
    oa::test::Ref head_nxt{};
    oa::test::Ref first_nxt{};
    int32_t first_mission{};
    oa::test::Ref other_nxt{};
    int32_t other_mission{};
    uint32_t gate{};
    bool gate_written{};
    uint32_t gate_after{};
    /// Index into bod_main_refresh_page_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bod_main_refresh_page_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BodMainRefreshPageCalled : uint8_t {
    bod_main_refresh_page_calls_book_of,
    bod_main_refresh_page_calls_profile_ok,
    bod_main_refresh_page_calls_find_control,
    bod_main_refresh_page_calls_set_state,
    bod_main_refresh_page_calls_allocate,
    bod_main_refresh_page_calls_lookup_line,
    bod_main_refresh_page_calls_show_profile,
    bod_main_refresh_page_calls_open_saved,
    bod_main_refresh_page_calls_begin_fill,
    bod_main_refresh_page_calls_fill_line,
    bod_main_refresh_page_calls_open_filled,
    bod_main_refresh_page_calls_end_fill,
    bod_main_refresh_page_calls_clear_local,
    bod_main_refresh_page_calls_copy_text
};

inline const auto& bod_main_refresh_page_cases =
    reference_file.cases<BodMainRefreshPageCase, 9>("bod_main_refresh_page");
inline const auto& bod_main_refresh_page_changes =
    reference_file.changes<4>("bod_main_refresh_page");
inline const auto& bod_main_refresh_page_calls =
    reference_file.calls<BodMainRefreshPageCalled, 5, 94>("bod_main_refresh_page");

enum BodMainOnKeyBuffer : int8_t {
    bod_main_on_key_keybuf,
    bod_main_on_key_line,
    bod_main_on_key_book,
    bod_main_on_key_world
};

struct BodMainOnKeyCase {
    const char* name{};
    oa::test::Ref key{};
    uint8_t keybuf_code{};
    uint8_t ready{};
    oa::test::Ref chars{};
    uint32_t length{};
    oa::test::Ref world_ref{};
    uint8_t result{};
    bool ready_written{};
    uint8_t ready_after{};
    bool length_written{};
    uint32_t length_after{};
    /// Index into bod_main_on_key_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bod_main_on_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BodMainOnKeyCalled : uint8_t {
    bod_main_on_key_calls_enter_escape,
    bod_main_on_key_calls_seed_line,
    bod_main_on_key_calls_grow,
    bod_main_on_key_calls_clear_local,
    bod_main_on_key_calls_copy_text,
    bod_main_on_key_calls_release,
    bod_main_on_key_calls_count_missions,
    bod_main_on_key_calls_book_of
};

inline const auto& bod_main_on_key_cases =
    reference_file.cases<BodMainOnKeyCase, 3>("bod_main_on_key");
inline const auto& bod_main_on_key_changes = reference_file.changes<3>("bod_main_on_key");
inline const auto& bod_main_on_key_calls =
    reference_file.calls<BodMainOnKeyCalled, 4, 13>("bod_main_on_key");

enum PasswordShareBuffer : int8_t {
    password_share_dialog,
    password_share_event,
    password_share_control,
    password_share_message,
    password_share_edit,
    password_share_chars,
    password_share_copy
};

struct PasswordShareCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref click{};
    oa::test::Ref dialog_edit{};
    uint16_t dialog_code{};
    oa::test::Ref event_widget{};
    uint8_t edit_lead{};
    oa::test::Ref edit_chars{};
    uint32_t edit_length{};
    uint32_t edit_capacity{};
    uint32_t copy_slot{};
    bool copy_slot_written{};
    uint32_t copy_slot_after{};
    /// Index into password_share_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into password_share_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PasswordShareCalled : uint8_t {
    password_share_calls_named,
    password_share_calls_hash,
    password_share_calls_allocate,
    password_share_calls_lookup_line,
    password_share_calls_show_line,
    password_share_calls_find_dialog,
    password_share_calls_release,
    password_share_calls_copy_limited
};

using PasswordShareCall = oa::test::Call<PasswordShareCalled, 3>;

inline const auto& password_share_cases =
    reference_file.cases<PasswordShareCase, 6>("password_share");
inline const auto& password_share_changes = reference_file.changes<11>("password_share");
inline const auto& password_share_calls =
    reference_file.calls<PasswordShareCalled, 3, 34>("password_share");

enum MissionKeysJoinBuffer : int8_t {
    mission_keys_join_desk,
    mission_keys_join_session,
    mission_keys_join_area_text,
    mission_keys_join_host_text,
    mission_keys_join_game_text,
    mission_keys_join_map_text,
    mission_keys_join_mtext
};

struct MissionKeysJoinCase {
    const char* name{};
    oa::test::Ref area{};
    oa::test::Ref host{};
    oa::test::Ref game{};
    oa::test::Ref map{};
    int32_t code{};
    uint32_t bag{};
    uint8_t desk_kind{};
    uint8_t desk_mark{};
    uint8_t session_joined{};
    uint8_t session_stop{};
    int32_t session_list_open{};
    uint32_t session_list_id{};
    oa::test::Ref desk_ref{};
    oa::test::Ref session_ref{};
    uint32_t copy_slot{};
    uint32_t whole_copy_slot{};
    int32_t kingdom{};
    uint8_t game_kind{};
    uint8_t race_ar{};
    uint8_t race_ta{};
    uint8_t race_ve{};
    uint8_t race_zh{};
    uint8_t race_cr{};
    int32_t from_service{};
    int32_t creator{};
    int32_t ready{};
    int32_t player_limit{};
    int32_t lock_options{};
    int32_t max_units{};
    int32_t on_death{};
    int32_t line_of_sight{};
    int32_t cheats{};
    int32_t location{};
    int32_t watching{};
    int32_t tournament{};
    int32_t team{};
    int32_t marked{};
    int32_t map_revealed{};
    bool copy_slot_written{};
    uint32_t copy_slot_after{};
    bool whole_copy_slot_written{};
    uint32_t whole_copy_slot_after{};
    bool kingdom_written{};
    int32_t kingdom_after{};
    bool game_kind_written{};
    uint8_t game_kind_after{};
    bool race_ar_written{};
    uint8_t race_ar_after{};
    bool race_ta_written{};
    uint8_t race_ta_after{};
    bool race_ve_written{};
    uint8_t race_ve_after{};
    bool race_zh_written{};
    uint8_t race_zh_after{};
    bool race_cr_written{};
    uint8_t race_cr_after{};
    bool from_service_written{};
    int32_t from_service_after{};
    bool creator_written{};
    int32_t creator_after{};
    bool ready_written{};
    int32_t ready_after{};
    bool player_limit_written{};
    int32_t player_limit_after{};
    bool lock_options_written{};
    int32_t lock_options_after{};
    bool max_units_written{};
    int32_t max_units_after{};
    bool on_death_written{};
    int32_t on_death_after{};
    bool line_of_sight_written{};
    int32_t line_of_sight_after{};
    bool cheats_written{};
    int32_t cheats_after{};
    bool location_written{};
    int32_t location_after{};
    bool watching_written{};
    int32_t watching_after{};
    bool tournament_written{};
    int32_t tournament_after{};
    bool team_written{};
    int32_t team_after{};
    bool marked_written{};
    int32_t marked_after{};
    bool map_revealed_written{};
    int32_t map_revealed_after{};
    /// Index into mission_keys_join_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mission_keys_join_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MissionKeysJoinCalled : uint8_t {
    mission_keys_join_calls_read_number,
    mission_keys_join_calls_read_wide,
    mission_keys_join_calls_read_text,
    mission_keys_join_calls_copy_limited,
    mission_keys_join_calls_copy_whole,
    mission_keys_join_calls_bind_list,
    mission_keys_join_calls_bind_leave,
    mission_keys_join_calls_allocate,
    mission_keys_join_calls_release
};

inline const auto& mission_keys_join_cases =
    reference_file.cases<MissionKeysJoinCase, 5>("mission_keys_join");
inline const auto& mission_keys_join_changes = reference_file.changes<161>("mission_keys_join");
inline const auto& mission_keys_join_calls =
    reference_file.calls<MissionKeysJoinCalled, 3, 102>("mission_keys_join");

// Drives the recorded cases from their fields and call rows.

const char* recorded_failure_text(int32_t code, uint8_t kind) {
    if (code == 1001)
        return "You can not join this game. It already contains too many crusaders "
               "of your allegiance.";
    if (code == 1)
        return "User already in game";
    if (code == 7 && kind == 0)
        return "INTERNAL:  the player is not the correct type to start/join the "
               "requested type of game in that battle area";
    if (code == 7)
        return "You can not join this battle. Terror vs. Terror and Honor vs. Honor "
               "battles are not allowed.";
    return "INTERNAL:  Unknown failure";
}

void check_recorded_mission_keys() {
    for (const auto& item : ui_read_frontend_mission_keys_cases) {
        clear_store();
        FrontendSession session{};
        FrontendMissionSetup setup{};
        MissionKeyHooks hooks{};
        hooks.store = lobby_store();
        const char* shown = nullptr;
        hooks.context = &shown;
        hooks.show_notice = [](void* context,
                               oa_ref32 notice,
                               const char* text,
                               int32_t mode,
                               int32_t a,
                               int32_t b,
                               int32_t c) {
            OA_CHECK(block_bytes(notice) != nullptr);
            *static_cast<const char**>(context) = text;
            OA_CHECK(mode == 1 && a == 0 && b == 0 && c == 0);
        };
        if (item.call_count == 0) {
            ui_read_frontend_mission_keys(
                session, nullptr, setup, "", "", "", "", item.code, 0, "", hooks
            );
            OA_CHECK(shown == nullptr);
            OA_CHECK(item.change_count == 0);
            OA_CHECK(g_sizes.empty());
            continue;
        }
        objects::GatheringScreen desk{};
        desk.house_flag = item.desk_kind;
        desk.join_mark = item.desk_cleared;
        ui_read_frontend_mission_keys(
            session, &desk, setup, "", "", "", "", item.code, 0, "", hooks
        );
        const auto calls = std::span(ui_read_frontend_mission_keys_calls)
                               .subspan(item.first_call, item.call_count);
        OA_CHECK(calls.size() == 2);
        OA_CHECK(calls[0].called == ui_read_frontend_mission_keys_calls_allocate);
        OA_CHECK(g_sizes.size() == 1);
        OA_CHECK(saw(static_cast<std::size_t>(calls[0].arguments[0].offset)));
        OA_CHECK(calls[1].called == ui_read_frontend_mission_keys_calls_show);
        OA_CHECK(calls[1].arguments[2].offset == 1);
        OA_CHECK(same_shown(shown, recorded_failure_text(item.code, item.desk_kind)));
        OA_CHECK(item.change_count == 1);
        OA_CHECK(desk.join_mark == ui_read_frontend_mission_keys_changes[item.first_change].value);
    }
}

// The session buffer of the join cases starts filled with this byte.
constexpr uint8_t k_join_fill = 0xee;

void check_recorded_join() {
    for (const auto& item : mission_keys_join_cases) {
        clear_store();
        const auto calls =
            std::span(mission_keys_join_calls).subspan(item.first_call, item.call_count);
        const auto changes =
            std::span(mission_keys_join_changes).subspan(item.first_change, item.change_count);

        struct Bag {
            int texts = 0;
            const char* text = nullptr;
            uint8_t found = 0;
            int binds = 0;
            int leaves = 0;
            int32_t bound_list = 0;
            uint32_t bound_token = 0;
            uint32_t left_list = 0;
        } bag;

        // The recorded case answers each text read alike: the mission
        // string, which the house case also reads as the allowed races.
        bool whole = false;
        for (const auto& call : calls) {
            if (call.called == mission_keys_join_calls_read_text && call.result.offset != 0)
                bag.found = 1;
            if (call.called == mission_keys_join_calls_copy_whole)
                whole = true;
        }
        bag.text = whole ? (item.desk_kind != 0 ? "TAZ" : "Quest") : "";
        uint8_t session_bytes[sizeof(FrontendSession)];
        std::memset(session_bytes, k_join_fill, sizeof session_bytes);
        FrontendSession session{};
        std::memcpy(&session, session_bytes, sizeof session);
        session.joined = item.session_joined;
        session.title_stop = item.session_stop;
        session.list_open = item.session_list_open;
        session.list_id = item.session_list_id;
        objects::GatheringScreen desk{};
        desk.house_flag = item.desk_kind;
        desk.join_mark = item.desk_mark;
        FrontendMissionSetup setup{};
        setup.kingdom = item.kingdom;
        setup.game_kind = item.game_kind;
        setup.race_ar = item.race_ar;
        setup.race_ta = item.race_ta;
        setup.race_ve = item.race_ve;
        setup.race_zh = item.race_zh;
        setup.race_cr = item.race_cr;
        setup.from_service = item.from_service;
        setup.creator = item.creator;
        setup.ready = item.ready;
        setup.player_limit = item.player_limit;
        setup.lock_options = item.lock_options;
        setup.max_units = item.max_units;
        setup.on_death = item.on_death;
        setup.line_of_sight = item.line_of_sight;
        setup.cheats = item.cheats;
        setup.location = item.location;
        setup.watching = item.watching;
        setup.tournament = item.tournament;
        setup.team = item.team;
        setup.marked = item.marked;
        setup.map_revealed = item.map_revealed;
        MissionKeyHooks hooks{};
        hooks.context = &bag;
        hooks.store = lobby_store();
        hooks.read_number = [](void*, oa_ref32 from, const char*, int32_t*) {
            OA_CHECK(from == 119);
            return static_cast<uint8_t>(0);
        };
        hooks.read_wide = hooks.read_number;
        hooks.read_text = [](void* context, oa_ref32 from, const char*, const char** text) {
            auto* bag = static_cast<Bag*>(context);
            OA_CHECK(from == 119);
            bag->texts += 1;
            if (bag->found != 0)
                *text = bag->text;
            return bag->found;
        };
        hooks.bind_list = [](void* context, int32_t list, uint32_t token) {
            auto* bag = static_cast<Bag*>(context);
            bag->binds += 1;
            bag->bound_list = list;
            bag->bound_token = token;
        };
        hooks.bind_leave = [](void* context, uint32_t list) {
            auto* bag = static_cast<Bag*>(context);
            bag->leaves += 1;
            bag->left_list = list;
        };
        hooks.show_notice = [](void*, oa_ref32, const char*, int32_t, int32_t, int32_t, int32_t) {
            OA_CHECK(false);
        };
        uint32_t notice_size = 0;
        for (const auto& call : calls) {
            if (call.called == mission_keys_join_calls_allocate && call.result.buffer < 0)
                notice_size = static_cast<uint32_t>(call.arguments[0].offset);
        }
        g_fail_size = notice_size;
        // An area of more than 36 characters.
        ui_read_frontend_mission_keys(
            session,
            &desk,
            setup,
            "Area-0123456789abcdefghijklmnopqrstuvwxyz",
            "",
            "",
            "",
            item.code,
            item.bag,
            "blank",
            hooks
        );
        g_fail_size = 0;
        if (item.code != 0) {
            // A failure whose notice cannot be made changes only the mark.
            OA_CHECK(notice_size != 0 && g_sizes.empty());
            OA_CHECK(bag.texts == 0 && bag.binds == 0);
            OA_CHECK(item.change_count == 1);
            OA_CHECK(changes[0].buffer == mission_keys_join_desk && changes[0].offset == 0x1d5);
            OA_CHECK(desk.join_mark == changes[0].value);
            OA_CHECK(session.joined == item.session_joined);
            continue;
        }
        int texts = 0;
        for (const auto& call : calls) {
            if (call.called == mission_keys_join_calls_read_text)
                texts += 1;
            if (call.called == mission_keys_join_calls_bind_list) {
                OA_CHECK(bag.bound_list == static_cast<int32_t>(call.arguments[0].offset));
                OA_CHECK(bag.bound_token == static_cast<uint32_t>(call.arguments[1].offset));
            }
            if (call.called == mission_keys_join_calls_bind_leave)
                OA_CHECK(bag.left_list == static_cast<uint32_t>(call.arguments[0].offset));
        }
        OA_CHECK(bag.texts == texts);
        OA_CHECK(bag.binds == 1 && bag.leaves == 1);
        // The mission name is the blank text unless the mission string has
        // characters.
        OA_CHECK(std::strcmp(setup.mission_name, whole ? bag.text : "blank") == 0);
        uint8_t after[sizeof(FrontendSession)];
        std::memcpy(after, &session, sizeof after);
        uint8_t expected[sizeof(FrontendSession)];
        std::memcpy(expected, session_bytes, sizeof expected);
        expected[offsetof(FrontendSession, joined)] = item.session_joined;
        expected[offsetof(FrontendSession, title_stop)] = item.session_stop;
        std::memcpy(expected + offsetof(FrontendSession, list_open), &session.list_open, 8);
        uint8_t desk_expected_ready = 0;
        uint8_t desk_expected_mark = item.desk_mark;
        for (const auto& change : changes) {
            if (change.buffer == mission_keys_join_session && change.offset < sizeof expected)
                expected[change.offset] = change.value;
            if (change.buffer == mission_keys_join_desk && change.offset == 0x1a5)
                desk_expected_ready = change.value;
            if (change.buffer == mission_keys_join_desk && change.offset == 0x1d5)
                desk_expected_mark = change.value;
        }
        OA_CHECK(std::memcmp(after, expected, sizeof after) == 0);
        OA_CHECK(desk.ready == desk_expected_ready);
        OA_CHECK(desk.join_mark == desk_expected_mark);
        OA_CHECK(desk.window.close == 0);
        OA_CHECK(!item.kingdom_written || setup.kingdom == item.kingdom_after);
        OA_CHECK(!item.game_kind_written || setup.game_kind == item.game_kind_after);
        OA_CHECK(!item.race_ar_written || setup.race_ar == item.race_ar_after);
        OA_CHECK(!item.race_ta_written || setup.race_ta == item.race_ta_after);
        OA_CHECK(!item.race_ve_written || setup.race_ve == item.race_ve_after);
        OA_CHECK(!item.race_zh_written || setup.race_zh == item.race_zh_after);
        OA_CHECK(!item.race_cr_written || setup.race_cr == item.race_cr_after);
        OA_CHECK(!item.from_service_written || setup.from_service == item.from_service_after);
        OA_CHECK(!item.creator_written || setup.creator == item.creator_after);
        OA_CHECK(!item.ready_written || setup.ready == item.ready_after);
        OA_CHECK(!item.player_limit_written || setup.player_limit == item.player_limit_after);
        OA_CHECK(!item.lock_options_written || setup.lock_options == item.lock_options_after);
        OA_CHECK(!item.max_units_written || setup.max_units == item.max_units_after);
        OA_CHECK(!item.on_death_written || setup.on_death == item.on_death_after);
        OA_CHECK(!item.line_of_sight_written || setup.line_of_sight == item.line_of_sight_after);
        OA_CHECK(!item.cheats_written || setup.cheats == item.cheats_after);
        OA_CHECK(!item.location_written || setup.location == item.location_after);
        OA_CHECK(!item.watching_written || setup.watching == item.watching_after);
        OA_CHECK(!item.tournament_written || setup.tournament == item.tournament_after);
        OA_CHECK(!item.team_written || setup.team == item.team_after);
        OA_CHECK(!item.marked_written || setup.marked == item.marked_after);
        OA_CHECK(!item.map_revealed_written || setup.map_revealed == item.map_revealed_after);
        OA_CHECK(item.race_ta_written && item.team_written);
    }
}

void check_recorded_password() {
    for (const auto& item : password_review_cases) {
        clear_store();
        const auto calls =
            std::span(password_review_calls).subspan(item.first_call, item.call_count);

        struct Walk {
            const PasswordReviewCall* row = nullptr;
            uint32_t index = 0;
            uint32_t end = 0;
            uint32_t hash = 0;
            int shows = 0;
        } walk{calls.data(), 0, static_cast<uint32_t>(calls.size()), 0, 0};

        bool hashed = false;
        int alloc_size = 0;
        for (const auto& call : calls) {
            if (call.called == password_review_calls_hash) {
                walk.hash = static_cast<uint32_t>(call.result.offset);
                hashed = true;
            }
            if (call.called == password_review_calls_allocate)
                alloc_size = static_cast<int>(call.arguments[0].offset);
        }
        KingdomsWindow hit{};
        place(k_hit, &hit);
        PasswordDialog dialog{};
        dialog.stored_code = item.dialog_code;
        dialog.edit = 0;
        OA_CHECK(item.dialog_edit.buffer < 0);
        messages::ControlClick event{};
        event.source = k_hit;
        PasswordHooks hooks{};
        hooks.context = &walk;
        hooks.store = lobby_store();
        hooks.named = [](void* context, const KingdomsWindow&, const char*) {
            auto* walk = static_cast<Walk*>(context);
            while (walk->index < walk->end &&
                   walk->row[walk->index].called != password_review_calls_named)
                walk->index += 1;
            OA_CHECK(walk->index < walk->end);
            if (walk->index >= walk->end)
                return static_cast<uint8_t>(0);
            const auto value = static_cast<uint8_t>(walk->row[walk->index].result.offset);
            walk->index += 1;
            return value;
        };
        hooks.password_code = [](void* context, const char* text) {
            OA_CHECK(text != nullptr && text[0] == '\0');
            return static_cast<Walk*>(context)->hash;
        };
        hooks.lookup_line = [](void*, const char* key) { return key; };
        hooks.show_line =
            [](void* context, oa_ref32, KingdomsMesgBox&, const char*, int32_t mode, int32_t flag) {
                static_cast<Walk*>(context)->shows += 1;
                OA_CHECK(mode == 1 && flag == 0);
            };
        hooks.find_dialog = [](void*, const char*, const char*) -> KingdomsWindow* {
            return nullptr;
        };
        enter_game_password_handle_password(dialog, event, hooks);
        uint8_t expect_close = 0;
        for (const auto& change :
             std::span(password_review_changes).subspan(item.first_change, item.change_count)) {
            if (change.buffer == password_review_dialog && change.offset == 23)
                expect_close = change.value;
        }
        OA_CHECK(dialog.window.close == expect_close);
        OA_CHECK(walk.shows == (alloc_size == 0 ? 0 : 1));
        OA_CHECK(g_sizes.size() == (alloc_size == 0 ? 0u : 1u));
        if (alloc_size != 0)
            OA_CHECK(saw(static_cast<std::size_t>(alloc_size)));
        OA_CHECK(hashed || expect_close == 1);
    }
}

void check_recorded_password_share() {
    for (const auto& item : password_share_cases) {
        clear_store();
        const auto calls =
            std::span(password_share_calls).subspan(item.first_call, item.call_count);
        const auto changes =
            std::span(password_share_changes).subspan(item.first_change, item.change_count);

        struct Walk {
            const PasswordShareCall* row = nullptr;
            uint32_t index = 0;
            uint32_t end = 0;
            uint32_t hash = 0;
            const char* typed = nullptr;
            // The text sits in the routine's own frame: keep its characters.
            std::string typed_copy{};
        } walk{calls.data(), 0, static_cast<uint32_t>(calls.size()), 0, nullptr, {}};

        uint32_t copy_size = 0;
        uint32_t box_size = 0;
        bool copy_released = false;
        for (const auto& call : calls) {
            if (call.called == password_share_calls_hash)
                walk.hash = static_cast<uint32_t>(call.result.offset);
            if (call.called == password_share_calls_allocate && call.result.buffer >= 0)
                copy_size = static_cast<uint32_t>(call.arguments[0].offset);
            if (call.called == password_share_calls_allocate && call.result.buffer < 0)
                box_size = static_cast<uint32_t>(call.arguments[0].offset);
            if (call.called == password_share_calls_release)
                copy_released = call.arguments[0].buffer == password_share_copy;
        }
        // The share count is the case's name: the byte before the text.
        uint8_t share = 0;
        if (std::strncmp(item.name, "share ", 6) == 0)
            share = static_cast<uint8_t>(std::strtoul(item.name + 6, nullptr, 0));
        KingdomsWindow hit{};
        KingdomsSingleEdit edit{};
        place(k_hit, &hit);
        place(k_edit, &edit);
        edit.text.lead = item.edit_lead;
        edit.text.characters = place_text(k_text, "abc", share);
        edit.text.length = item.edit_length;
        edit.text.capacity = item.edit_capacity;
        PasswordDialog dialog{};
        dialog.stored_code = item.dialog_code;
        dialog.edit = k_edit;
        messages::ControlClick event{};
        event.source = k_hit;
        PasswordHooks hooks{};
        hooks.context = &walk;
        hooks.store = lobby_store();
        hooks.named = [](void* context, const KingdomsWindow&, const char*) {
            auto* walk = static_cast<Walk*>(context);
            while (walk->index < walk->end &&
                   walk->row[walk->index].called != password_share_calls_named)
                walk->index += 1;
            OA_CHECK(walk->index < walk->end);
            if (walk->index >= walk->end)
                return static_cast<uint8_t>(0);
            const auto value = static_cast<uint8_t>(walk->row[walk->index].result.offset);
            walk->index += 1;
            return value;
        };
        hooks.password_code = [](void* context, const char* text) {
            auto* walk = static_cast<Walk*>(context);
            walk->typed = text;
            OA_CHECK(text != nullptr);
            if (text != nullptr)
                walk->typed_copy = text;
            return walk->hash;
        };
        hooks.find_dialog = [](void*, const char*, const char*) -> KingdomsWindow* {
            return nullptr;
        };
        hooks.show_line = [](void*, oa_ref32, KingdomsMesgBox&, const char*, int32_t, int32_t) {
            OA_CHECK(false);
        };
        g_fail_size = box_size;
        enter_game_password_handle_password(dialog, event, hooks);
        g_fail_size = 0;
        uint8_t expect_close = 0;
        for (const auto& change : changes) {
            if (change.buffer == password_share_dialog && change.offset == 23)
                expect_close = change.value;
        }
        OA_CHECK(dialog.window.close == expect_close);
        // The edit's block keeps its count and is never released.
        OA_CHECK(!released(k_text - 1));
        OA_CHECK(block_bytes(k_text - 1) != nullptr && block_bytes(k_text - 1)[0] == share);
        OA_CHECK(g_sizes.size() == (copy_size == 0 ? 0u : 1u));
        if (copy_size != 0) {
            OA_CHECK(g_sizes[0] == copy_size);
            OA_CHECK(copy_released && g_released.size() == 1);
        } else {
            OA_CHECK(g_released.empty());
        }
        OA_CHECK(walk.typed != nullptr);
        if (walk.typed != nullptr)
            OA_CHECK(walk.typed_copy == (item.edit_length == 0 ? "" : "abc"));
    }
}

void check_recorded_host() {
    for (const auto& item : host_game_handle_host_form_cases) {
        clear_store();
        const auto calls =
            std::span(host_game_handle_host_form_calls).subspan(item.first_call, item.call_count);

        struct Bag {
            const HostGameHandleHostFormCall* row = nullptr;
            uint32_t index = 0;
            uint32_t end = 0;
            int shows = 0;
            int rooms = 0;
            int leaves = 0;
            KingdomsWindow* found = nullptr;
            KingdomsWindow found_window{};
        } bag{};

        bag.row = calls.data();
        bag.end = static_cast<uint32_t>(calls.size());
        bool opens = false;
        for (const auto& call : calls) {
            if (call.called == host_game_handle_host_form_calls_open_battle)
                opens = true;
            if (call.called == host_game_handle_host_form_calls_find_dialog &&
                call.result.buffer >= 0)
                bag.found = &bag.found_window;
        }
        KingdomsWindow hit{};
        KingdomsSingleEdit player{};
        KingdomsSingleEdit game{};
        place(k_hit, &hit);
        place(0x41, &player);
        place(0x42, &game);
        if (item.text_share != 0) {
            player.text.characters = place_text(0x301, "Zed", item.text_share);
            game.text.characters = place_text(0x401, "Zed", item.text_share);
        }
        HostForm form{};
        form.player_name = item.dialog_edit_player.buffer < 0 ? 0 : 0x41;
        form.game_name = item.dialog_edit_game.buffer < 0 ? 0 : 0x42;
        messages::ControlClick event{};
        event.source = k_hit;
        HostFormHooks hooks{};
        hooks.context = &bag;
        hooks.store = lobby_store();
        hooks.named = [](void* context, const KingdomsWindow&, const char*) {
            auto* bag = static_cast<Bag*>(context);
            while (bag->index < bag->end &&
                   bag->row[bag->index].called != host_game_handle_host_form_calls_named)
                bag->index += 1;
            OA_CHECK(bag->index < bag->end);
            if (bag->index >= bag->end)
                return static_cast<uint8_t>(0);
            const auto value = static_cast<uint8_t>(bag->row[bag->index].result.offset);
            bag->index += 1;
            return value;
        };
        hooks.find_widget = [](void*, const char*, const char*) -> KingdomsWindow* {
            static KingdomsWindow widget{};
            return &widget;
        };
        hooks.focus_widget = [](void*, KingdomsWindow*) {};
        hooks.lookup_line = [](void*, const char* key) { return key; };
        hooks.show_line =
            [](void* context, oa_ref32, KingdomsMesgBox&, const char*, int32_t, int32_t) {
                static_cast<Bag*>(context)->shows += 1;
            };
        hooks.expansion_ready = [](void*) { return static_cast<uint8_t>(0); };
        hooks.register_player = [](void*, const char*, const char*, const char*, int32_t) {};
        hooks.open_room = [](void* context, oa_ref32, int32_t mode, int32_t flag) {
            OA_CHECK(mode == 1 && flag == 0);
            static_cast<Bag*>(context)->rooms += 1;
        };
        hooks.close_select = [](void*, int32_t) {};
        hooks.find_dialog = [](void* context, const char*, const char*) {
            return static_cast<Bag*>(context)->found;
        };
        hooks.leave_lobby = [](void* context) { static_cast<Bag*>(context)->leaves += 1; };
        host_game_handle_host_form(form, event, hooks);
        uint8_t expect_close = opens ? 1 : 0;
        for (const auto& change : std::span(host_game_handle_host_form_changes)
                                      .subspan(item.first_change, item.change_count)) {
            if (change.buffer == host_game_handle_host_form_dialog && change.offset == 23)
                expect_close = change.value;
        }
        OA_CHECK(form.window.close == expect_close);
        OA_CHECK(bag.rooms == (opens ? 1 : 0));
        OA_CHECK(bag.leaves == (opens ? 1 : 0));
        int recorded_shows = 0;
        for (const auto& call : calls) {
            if (call.called == host_game_handle_host_form_calls_show_line)
                recorded_shows += 1;
            if (call.called == host_game_handle_host_form_calls_allocate)
                OA_CHECK(saw(static_cast<std::size_t>(call.arguments[0].offset)));
        }
        OA_CHECK(bag.shows == recorded_shows);
        if (bag.found != nullptr)
            OA_CHECK(bag.found->close == 1);
    }
    for (const auto& item : ui_open_battle_menu_cases) {
        clear_store();
        const auto calls =
            std::span(ui_open_battle_menu_calls).subspan(item.first_call, item.call_count);
        int ready = 0;
        int expect_crusade = 0;
        bool alloc_fails = false;
        int alloc_size = 0;
        for (const auto& call : calls) {
            if (call.called == ui_open_battle_menu_calls_crusade)
                ready = static_cast<int>(call.result.offset);
            if (call.called == ui_open_battle_menu_calls_publish && call.argument_count >= 4)
                expect_crusade = static_cast<int>(call.arguments[3].offset);
            if (call.called == ui_open_battle_menu_calls_allocate) {
                alloc_size = static_cast<int>(call.arguments[0].offset);
                alloc_fails = call.result.buffer < 0;
            }
        }

        struct Bag {
            int ready = 0;
            int crusade = -1;
            int rooms = 0;
        } bag{};

        bag.ready = ready;
        KingdomsWindow side{};
        side.state_index = static_cast<int32_t>(item.side_kind);
        KingdomsSingleEdit lines[3]{};
        place(0x44, &side);
        for (int index = 0; index < 3; ++index) {
            place(static_cast<oa_ref32>(0x41 + index), &lines[index]);
            lines[index].text.characters =
                place_text(static_cast<oa_ref32>(0x301 + 0x100 * index), "Zed", 1);
        }
        HostForm form{};
        form.player_name = 0x41;
        form.game_name = 0x42;
        form.third_line = 0x43;
        form.side = item.dialog_side.buffer < 0 ? 0 : 0x44;
        HostFormHooks hooks{};
        hooks.context = &bag;
        hooks.store = lobby_store();
        hooks.expansion_ready = [](void* context) {
            return static_cast<uint8_t>(static_cast<Bag*>(context)->ready);
        };
        hooks.register_player =
            [](void* context, const char*, const char*, const char*, int32_t crusade) {
                static_cast<Bag*>(context)->crusade = crusade;
            };
        hooks.open_room = [](void* context, oa_ref32, int32_t, int32_t) {
            static_cast<Bag*>(context)->rooms += 1;
        };
        g_fail_size = alloc_fails ? static_cast<std::size_t>(alloc_size) : 0;
        ui_open_battle_menu(form, hooks);
        g_fail_size = 0;
        uint8_t expect_close = 0;
        for (const auto& change :
             std::span(ui_open_battle_menu_changes).subspan(item.first_change, item.change_count)) {
            if (change.buffer == ui_open_battle_menu_dialog && change.offset == 23)
                expect_close = change.value;
        }
        OA_CHECK(form.window.close == expect_close);
        OA_CHECK(bag.crusade == expect_crusade);
        OA_CHECK(bag.rooms == (alloc_fails ? 0 : 1));
        if (!alloc_fails)
            OA_CHECK(saw(static_cast<std::size_t>(alloc_size)));
    }
}

void check_recorded_fill() {
    for (const auto& item : ui_fill_boneyards_play_dialog_cases) {
        clear_store();
        const auto calls = std::span(ui_fill_boneyards_play_dialog_calls)
                               .subspan(item.first_call, item.call_count);
        int expect_notices = 0;
        int expect_panels = 0;
        int expect_arms = 0;
        int direct = 0;
        for (const auto& call : calls) {
            if (call.called == ui_fill_boneyards_play_dialog_calls_show)
                expect_notices += 1;
            if (call.called == ui_fill_boneyards_play_dialog_calls_allocate &&
                call.arguments[0].offset == 177)
                expect_panels += 1;
            if (call.called == ui_fill_boneyards_play_dialog_calls_arm)
                expect_arms += 1;
            if (call.called == ui_fill_boneyards_play_dialog_calls_needs_update &&
                call.result.offset != 0)
                direct = 1;
        }

        struct Bag {
            int notices = 0;
            int panels = 0;
            int arms = 0;
            int answer = 0;
        } bag;

        bag.answer = direct;
        KingdomsWindow box{};
        place(0x30, &box);
        SelectGame screen{};
        PlayDialogHooks hooks{};
        quiet_play(hooks);
        hooks.context = &bag;
        hooks.find_widget = [](void*, const char*, const char*) -> oa_ref32 { return 0x30; };
        hooks.directplay_current = [](void* context) {
            return static_cast<uint8_t>(static_cast<Bag*>(context)->answer);
        };
        hooks.show_notice =
            [](void* context, oa_ref32, const char*, int32_t, int32_t, int32_t, int32_t) {
                static_cast<Bag*>(context)->notices += 1;
            };
        hooks.arm_host = [](void* context) { static_cast<Bag*>(context)->arms += 1; };
        hooks.bind_host = [](void*) {};
        hooks.publish_game = [](void*, const char*) {};
        hooks.open_host_form = [](void* context, oa_ref32) {
            static_cast<Bag*>(context)->panels += 1;
        };
        hooks.write_highlight = [](void*, const char*, const char*, const char*) {};
        hooks.show_promo =
            [](void*, oa_ref32, const char*, int32_t, int32_t, int32_t, int32_t, int32_t) {};
        ui_fill_boneyards_play_dialog(
            screen,
            static_cast<int32_t>(item.mode),
            static_cast<int32_t>(item.alt),
            "Game",
            "",
            item.warn,
            hooks
        );
        OA_CHECK(bag.notices == expect_notices);
        OA_CHECK(bag.panels == expect_panels);
        OA_CHECK(bag.arms == expect_arms);
        // The template box closes; the dialog's other changed words are the
        // ones its own builders set.
        uint8_t expect_box = 0;
        for (const auto& change : std::span(ui_fill_boneyards_play_dialog_changes)
                                      .subspan(item.first_change, item.change_count)) {
            if (change.buffer == ui_fill_boneyards_play_dialog_group && change.offset == 23)
                expect_box = change.value;
        }
        OA_CHECK(box.close == expect_box);
        if (expect_notices != 0)
            OA_CHECK(saw(135));
        if (expect_panels != 0)
            OA_CHECK(saw(177));
    }
}

void check_recorded_map_choice() {
    for (const auto& item : choose_map_menu_handle_map_choice_cases) {
        clear_store();
        const auto calls = std::span(choose_map_menu_handle_map_choice_calls)
                               .subspan(item.first_call, item.call_count);

        struct Bag {
            const ChooseMapMenuHandleMapChoiceCall* row = nullptr;
            uint32_t index = 0;
            uint32_t end = 0;
            std::vector<oa_ref32> taken;
            int confirms = 0;
            int refreshes = 0;
        } bag{calls.data(), 0, static_cast<uint32_t>(calls.size()), {}, 0, 0};

        KingdomsWindow hit{};
        place(k_hit, &hit);
        profiles::MapChooser menu{};
        menu.view_only = item.menu_locked;
        menu.selected = 1;
        menu.original = 2;
        messages::ControlClick event{};
        event.kind = item.event_code;
        event.source = k_hit;
        MapChoiceHooks hooks{};
        hooks.context = &bag;
        hooks.store = lobby_store();
        hooks.named = [](void* context, const KingdomsWindow&, const char*) {
            auto* bag = static_cast<Bag*>(context);
            while (bag->index < bag->end &&
                   bag->row[bag->index].called != choose_map_menu_handle_map_choice_calls_named)
                bag->index += 1;
            OA_CHECK(bag->index < bag->end);
            if (bag->index >= bag->end)
                return static_cast<uint8_t>(0);
            const auto value = static_cast<uint8_t>(bag->row[bag->index].result.offset);
            bag->index += 1;
            return value;
        };
        hooks.take_map = [](void* context, oa_ref32 name) {
            static_cast<Bag*>(context)->taken.push_back(name);
        };
        hooks.confirm_map = [](void* context) { static_cast<Bag*>(context)->confirms += 1; };
        hooks.refresh_maps = [](void* context, profiles::MapChooser* menu) {
            OA_CHECK(menu != nullptr);
            static_cast<Bag*>(context)->refreshes += 1;
        };
        choose_map_menu_handle_map_choice(menu, event, hooks);
        uint32_t take_at = 0;
        int expect_confirms = 0;
        int expect_refreshes = 0;
        for (const auto& call : calls) {
            if (call.called == choose_map_menu_handle_map_choice_calls_choose) {
                OA_CHECK(take_at < bag.taken.size());
                const oa_ref32 expect =
                    call.arguments[1].buffer == choose_map_menu_handle_map_choice_label_cancel ? 2
                                                                                               : 1;
                if (take_at < bag.taken.size())
                    OA_CHECK(bag.taken[take_at] == expect);
                take_at += 1;
            }
            if (call.called == choose_map_menu_handle_map_choice_calls_refresh)
                expect_confirms += 1;
            if (call.called == choose_map_menu_handle_map_choice_calls_map_click)
                expect_refreshes += 1;
        }
        OA_CHECK(take_at == bag.taken.size());
        OA_CHECK(bag.confirms == expect_confirms);
        OA_CHECK(bag.refreshes == expect_refreshes);
        uint8_t expect_close = 0;
        for (const auto& change : std::span(choose_map_menu_handle_map_choice_changes)
                                      .subspan(item.first_change, item.change_count)) {
            if (change.offset == 23)
                expect_close = change.value;
        }
        OA_CHECK(menu.dialog.close == expect_close);
    }
}

void check_recorded_options() {
    for (const auto& item : ui_apply_match_option_widgets_cases) {
        clear_store();
        const auto calls = std::span(ui_apply_match_option_widgets_calls)
                               .subspan(item.first_call, item.call_count);
        uint8_t cheat = 0;
        for (const auto& call : calls) {
            if (call.called == ui_apply_match_option_widgets_calls_script_flag)
                cheat = static_cast<uint8_t>(call.result.offset);
        }

        struct Paint {
            oa_ref32 ref = 0;
            int32_t state = 0;
        };

        struct Bag {
            KingdomsWindow picture[12]{};
            std::vector<Paint> paints;
            std::vector<int32_t> ranges;
            std::vector<int32_t> positions;
            uint8_t cheat = 0;
        } bag;

        bag.cheat = cheat;
        bag.picture[0].state_index = static_cast<int32_t>(item.pic0_state);
        const oa::test::Ref refs[] = {
            item.menu_p0,
            item.menu_p1,
            item.menu_p2,
            item.menu_p3,
            item.menu_p4,
            item.menu_p5,
            item.menu_p6,
            item.menu_p7,
            item.menu_p8,
            item.menu_p9,
            item.menu_p10,
            item.menu_p11
        };
        MatchOptionRow row{};
        row.live = item.menu_live;
        row.held = item.menu_held;
        for (int index = 0; index < 12; ++index) {
            row.picture[index] = refs[index].buffer < 0 ? 0 : static_cast<oa_ref32>(index + 1);
            place(static_cast<oa_ref32>(index + 1), &bag.picture[index]);
        }
        KingdomsMatchSettings settings{};
        settings.unit_modulus = static_cast<int32_t>(item.settings_slider);
        settings.random_start_locations = item.settings_b14;
        settings.los_on = item.settings_b15;
        settings.mapping_on = item.settings_b16;
        settings.disable_map_script = item.settings_disable;
        settings.option_low = item.settings_b1a;
        settings.option_high = item.settings_b1b;
        settings.crusades_balance = item.settings_b1c;
        if (item.pic0_state != 0) {
            for (const auto& call : calls) {
                if (call.called == ui_apply_match_option_widgets_calls_set_state &&
                    call.arguments[0].buffer == ui_apply_match_option_widgets_pic0) {
                    settings.monarch_death = call.arguments[1].offset == 3 ? 1 : 0;
                    break;
                }
            }
        }
        KingdomsPlayerInfo info{};
        info.flags_hi = item.player_flag;
        MatchOptionHooks hooks{};
        hooks.context = &bag;
        hooks.store = lobby_store();
        hooks.set_state = [](void* context, KingdomsWindow& widget, int32_t state) {
            auto* bag = static_cast<Bag*>(context);
            for (int index = 0; index < 12; ++index) {
                if (&widget == &bag->picture[index])
                    bag->paints.push_back(Paint{static_cast<oa_ref32>(index + 1), state});
            }
        };
        hooks.cheat_picture = [](void* context, const KingdomsMatchSettings*, const int32_t*) {
            return static_cast<Bag*>(context)->cheat;
        };
        hooks.set_range = [](void* context, KingdomsWindow&, int32_t range) {
            static_cast<Bag*>(context)->ranges.push_back(range);
        };
        hooks.set_position = [](void* context, KingdomsWindow&, int32_t position) {
            static_cast<Bag*>(context)->positions.push_back(position);
        };
        hooks.set_caption = [](void*, KingdomsWindow&, const char*, int32_t) {};
        ui_apply_match_option_widgets(
            row,
            static_cast<int32_t>(item.unused),
            item.force,
            settings,
            info,
            nullptr,
            static_cast<int32_t>(item.gate),
            hooks
        );
        uint32_t paint_at = 0;
        uint32_t range_at = 0;
        uint32_t position_at = 0;
        for (const auto& call : calls) {
            if (call.called == ui_apply_match_option_widgets_calls_set_state) {
                OA_CHECK(paint_at < bag.paints.size());
                if (paint_at < bag.paints.size()) {
                    OA_CHECK(
                        bag.paints[paint_at].ref == static_cast<oa_ref32>(call.arguments[0].buffer)
                    );
                    OA_CHECK(
                        bag.paints[paint_at].state == static_cast<int32_t>(call.arguments[1].offset)
                    );
                }
                paint_at += 1;
            }
            if (call.called == ui_apply_match_option_widgets_calls_slider_max) {
                OA_CHECK(range_at < bag.ranges.size());
                if (range_at < bag.ranges.size())
                    OA_CHECK(
                        bag.ranges[range_at] == static_cast<int32_t>(call.arguments[1].offset)
                    );
                range_at += 1;
            }
            if (call.called == ui_apply_match_option_widgets_calls_slider_value) {
                OA_CHECK(position_at < bag.positions.size());
                if (position_at < bag.positions.size())
                    OA_CHECK(
                        bag.positions[position_at] == static_cast<int32_t>(call.arguments[1].offset)
                    );
                position_at += 1;
            }
        }
        OA_CHECK(paint_at == bag.paints.size());
        OA_CHECK(range_at == bag.ranges.size());
        OA_CHECK(position_at == bag.positions.size());
    }
}

void check_recorded_pages() {
    for (const auto& item : bod_main_refresh_page_cases) {
        clear_store();
        const auto calls =
            std::span(bod_main_refresh_page_calls).subspan(item.first_call, item.call_count);
        int several = 0;
        int expect_books = 0;
        int expect_apply = 0;
        int expect_lookup = 0;
        int expect_player = 0;
        int expect_section = 0;
        int expect_favorite = 0;
        int expect_campaign = 0;
        int expect_close = 0;
        int alloc_size = 0;
        int32_t expect_return = 0;
        for (const auto& call : calls) {
            if (call.called == bod_main_refresh_page_calls_profile_ok) {
                several = static_cast<int>(call.result.offset);
                expect_books += 1;
            }
            if (call.called == bod_main_refresh_page_calls_show_profile)
                expect_apply += 1;
            if (call.called == bod_main_refresh_page_calls_lookup_line)
                expect_lookup += 1;
            if (call.called == bod_main_refresh_page_calls_open_saved)
                expect_player += 1;
            if (call.called == bod_main_refresh_page_calls_begin_fill)
                expect_section += 1;
            if (call.called == bod_main_refresh_page_calls_fill_line)
                expect_favorite += 1;
            if (call.called == bod_main_refresh_page_calls_open_filled)
                expect_campaign += 1;
            if (call.called == bod_main_refresh_page_calls_end_fill)
                expect_close += 1;
            if (call.called == bod_main_refresh_page_calls_allocate)
                alloc_size = static_cast<int>(call.arguments[0].offset);
            if (call.called == bod_main_refresh_page_calls_set_state &&
                call.arguments[0].buffer == bod_main_refresh_page_next)
                expect_return = static_cast<int32_t>(call.arguments[1].offset);
        }
        // The head, first and other nodes are references 0x70, 0x71 and 0x72.
        auto node_of = [](int8_t buffer) -> oa_ref32 {
            if (buffer == bod_main_refresh_page_head)
                return 0x70;
            if (buffer == bod_main_refresh_page_first)
                return 0x71;
            if (buffer == bod_main_refresh_page_other)
                return 0x72;
            return 0;
        };
        Shelf shelf;
        shelf.place_all();
        if (item.book_head.buffer >= 0) {
            shelf.book.node.book.sentinel = node_of(static_cast<int8_t>(item.book_head.buffer));
            shelf.book.node.book.current = node_of(static_cast<int8_t>(item.book_current.buffer));
            shelf.book.mission_total = item.book_total;
            shelf.pages[0].node.links.next = node_of(static_cast<int8_t>(item.head_nxt.buffer));
            shelf.pages[1].node.links.next = node_of(static_cast<int8_t>(item.first_nxt.buffer));
            shelf.pages[1].mission_index = item.first_mission;
            shelf.pages[2].node.links.next = node_of(static_cast<int8_t>(item.other_nxt.buffer));
            shelf.pages[2].mission_index = item.other_mission;
        }
        if (item.book_chars.buffer >= 0)
            shelf.book.node.book.name.characters = place_text(0xb01, "Book", 1);

        struct Bag {
            KingdomsWindow previous{};
            KingdomsWindow next{};
            int several = 0;
            int books = 0;
            int applies = 0;
            int lookups = 0;
            int players = 0;
            int sections = 0;
            int favorites = 0;
            int campaigns = 0;
            int closes = 0;
        } bag;

        bag.several = several;
        bag.previous.state_index = static_cast<int32_t>(item.prev_state);
        bag.next.state_index = static_cast<int32_t>(item.next_state);
        PageHooks hooks{};
        hooks.context = &bag;
        hooks.store = lobby_store();
        hooks.several_books = [](void* context) {
            auto* bag = static_cast<Bag*>(context);
            bag->books += 1;
            return static_cast<uint8_t>(bag->several);
        };
        hooks.apply_page = [](void* context, const char*, const char*) {
            static_cast<Bag*>(context)->applies += 1;
        };
        hooks.lookup_line = [](void* context, const char*) {
            static_cast<Bag*>(context)->lookups += 1;
            return "";
        };
        hooks.open_player = [](void* context, oa_ref32) {
            static_cast<Bag*>(context)->players += 1;
        };
        hooks.open_section = [](void* context, int32_t, const char*) {
            static_cast<Bag*>(context)->sections += 1;
        };
        hooks.read_favorite = [](void* context, const char*, char*, int32_t, const char*) {
            static_cast<Bag*>(context)->favorites += 1;
        };
        hooks.open_player_campaign = [](void* context, oa_ref32, const char*, const char*) {
            static_cast<Bag*>(context)->campaigns += 1;
        };
        hooks.close_section = [](void* context) { static_cast<Bag*>(context)->closes += 1; };
        hooks.find_widget = [](void* context, BookScreen*, const char* name, const char*) {
            auto* bag = static_cast<Bag*>(context);
            if (name != nullptr && std::strcmp(name, "PreviousPage") == 0)
                return &bag->previous;
            if (name != nullptr && std::strcmp(name, "NextPage") == 0)
                return &bag->next;
            return static_cast<KingdomsWindow*>(nullptr);
        };
        hooks.set_state = [](void*, KingdomsWindow& widget, int32_t state) {
            widget.state_index = state;
            return state;
        };
        BookScreen screen{};
        screen.pending = item.screen_pending;
        screen.mode = static_cast<int32_t>(item.screen_mode);
        const int32_t result = bod_main_refresh_page(
            screen, shelf.account, "Ada", static_cast<int32_t>(item.gate), "", hooks
        );
        OA_CHECK(result == expect_return);
        OA_CHECK(bag.books == expect_books);
        OA_CHECK(bag.applies == expect_apply);
        OA_CHECK(bag.lookups == expect_lookup);
        OA_CHECK(bag.players == expect_player);
        OA_CHECK(bag.sections == expect_section);
        OA_CHECK(bag.favorites == expect_favorite);
        OA_CHECK(bag.campaigns == expect_campaign);
        OA_CHECK(bag.closes == expect_close);
        uint8_t expect_pending = item.screen_pending;
        for (const auto& change : std::span(bod_main_refresh_page_changes)
                                      .subspan(item.first_change, item.change_count)) {
            if (change.buffer == bod_main_refresh_page_screen && change.offset == 153)
                expect_pending = change.value;
        }
        OA_CHECK(screen.pending == expect_pending);
        if (alloc_size != 0)
            OA_CHECK(saw(static_cast<std::size_t>(alloc_size)));
        for (const auto& call : calls) {
            if (call.called != bod_main_refresh_page_calls_set_state)
                continue;
            const KingdomsWindow& widget =
                call.arguments[0].buffer == bod_main_refresh_page_prev ? bag.previous : bag.next;
            OA_CHECK(widget.state_index == static_cast<int32_t>(call.arguments[1].offset));
        }
    }
}

void check_recorded_book_key() {
    for (const auto& item : bod_main_on_key_cases) {
        clear_store();
        const auto calls =
            std::span(bod_main_on_key_calls).subspan(item.first_call, item.call_count);
        int enter = 0;
        bool saw_enter = false;
        int missions = 0;
        bool cheat = false;
        for (const auto& call : calls) {
            if (call.called == bod_main_on_key_calls_enter_escape && !saw_enter) {
                enter = static_cast<int>(call.result.offset);
                saw_enter = true;
            }
            if (call.called == bod_main_on_key_calls_count_missions) {
                cheat = true;
                missions = static_cast<int>(call.result.offset);
            }
        }
        std::string typed = cheat ? "wasab" : std::string(item.length, 'a');

        struct Bag {
            int enter = 0;
        } bag{enter};

        CheatLine line{};
        line.primed = item.ready;
        line.text.length = item.length;
        line.text.capacity = 31;
        if (item.chars.buffer >= 0)
            line.text.characters = place_text(0x801, typed.c_str(), 0);
        BookScreen screen{};
        Shelf shelf;
        shelf.place_all();
        shelf.book.node.book.count = static_cast<uint32_t>(missions);
        messages::ControlClick event{};
        event.source = item.keybuf_code;
        KeyHooks hooks{};
        hooks.context = &bag;
        hooks.store = lobby_store();
        hooks.enter_or_escape =
            [](void* context, KingdomsWindow&, const messages::ControlClick* key) {
                OA_CHECK(key != nullptr);
                return static_cast<uint8_t>(static_cast<Bag*>(context)->enter);
            };
        hooks.on_exit = [](void*) {};
        hooks.text_too_long = [](void*) {};
        const uint8_t result = bod_main_on_key(screen, event, line, shelf.account, hooks);
        OA_CHECK(result == item.result);
        if (item.length_written)
            OA_CHECK(line.text.length == item.length_after);
        OA_CHECK(shelf.book.mission_total == (cheat ? missions : 0));
        for (const auto& change :
             std::span(bod_main_on_key_changes).subspan(item.first_change, item.change_count)) {
            if (change.buffer == bod_main_on_key_line) {
                const uint8_t* block = block_bytes(0x800);
                OA_CHECK(block != nullptr);
                if (block != nullptr)
                    OA_CHECK(block[1 + change.offset] == change.value);
            }
            if (change.buffer == bod_main_on_key_book)
                OA_CHECK(static_cast<uint8_t>(shelf.book.mission_total) == change.value);
        }
    }
}

void check_edges() {
    clear_store();

    struct KeyBag {
        int bound = 0;
        int menus = 0;
    } keys;

    MissionKeyHooks mission{};
    mission.context = &keys;
    mission.store = lobby_store();
    mission.read_number = [](void*, oa_ref32, const char*, int32_t*) {
        return static_cast<uint8_t>(0);
    };
    mission.read_wide = mission.read_number;
    mission.read_text = [](void*, oa_ref32, const char*, const char**) {
        return static_cast<uint8_t>(0);
    };
    mission.bind_list = [](void* context, int32_t, uint32_t) {
        static_cast<KeyBag*>(context)->bound = 1;
    };
    mission.bind_leave = [](void*, uint32_t) {};
    mission.open_menu_file = [](void* context, oa_ref32, const char* file, int32_t mode) {
        OA_CHECK(file != nullptr && std::strcmp(file, "MainMenu1.gui") == 0);
        OA_CHECK(mode == 1);
        static_cast<KeyBag*>(context)->menus += 1;
    };
    mission.choose_skirmish = [](void*, oa_ref32) {};
    FrontendSession session{};
    objects::GatheringScreen desk{};
    FrontendMissionSetup setup{};
    ui_read_frontend_mission_keys(
        session, &desk, setup, "area", "host", "game", "map", 0, 0, "", mission
    );
    OA_CHECK(desk.window.close == 1);
    OA_CHECK(keys.bound == 0);
    OA_CHECK(keys.menus == 1);
    OA_CHECK(setup.map_revealed == 3);

    struct Favorite {
        int bytes = 0;
    } favorite;

    PageHooks pages{};
    pages.context = &favorite;
    pages.store = lobby_store();
    pages.several_books = [](void*) { return static_cast<uint8_t>(1); };
    pages.open_section = [](void*, int32_t, const char*) {};
    pages.read_favorite = [](void* context, const char*, char*, int32_t bytes, const char*) {
        static_cast<Favorite*>(context)->bytes = bytes;
    };
    pages.open_player_campaign = [](void*, oa_ref32, const char*, const char*) {};
    pages.close_section = [](void*) {};
    BookScreen book{};
    book.pending = 1;
    profiles::PageCursor account{};
    bod_main_refresh_page(book, account, "", 0, "", pages);
    OA_CHECK(favorite.bytes == 0x100);

    struct Highlight {
        int writes = 0;
    } highlight;

    PlayDialogHooks play{};
    quiet_play(play);
    play.context = &highlight;
    play.read_highlight = [](void*, const char*, char* buffer, int32_t bytes) {
        OA_CHECK(buffer != nullptr && bytes > 1);
        if (buffer != nullptr && bytes > 1)
            std::memcpy(buffer, " 09", sizeof " 09");
    };
    play.write_highlight = [](void* context, const char*, const char*, const char*) {
        static_cast<Highlight*>(context)->writes += 1;
    };
    SelectGame select{};
    ui_fill_boneyards_play_dialog(select, 0, 0, "Game", "blank", 0, play);
    OA_CHECK(highlight.writes == 0);

    CheatLine line{};
    line.primed = 1;
    line.text.capacity = 5;
    KeyHooks typed{};
    typed.store = lobby_store();
    typed.enter_or_escape = [](void*, KingdomsWindow&, const messages::ControlClick*) {
        return static_cast<uint8_t>(0);
    };
    messages::ControlClick key{};
    key.source = 'x';
    g_fail_size = 3;
    bod_main_on_key(book, key, line, account, typed);
    g_fail_size = 0;
    OA_CHECK(line.text.length == 0);
    clear_store();
}

void check_program_cases() {
    check_recorded_mission_keys();
    check_recorded_join();
    check_recorded_password();
    check_recorded_password_share();
    check_recorded_host();
    check_recorded_fill();
    check_recorded_map_choice();
    check_recorded_options();
    check_recorded_pages();
    check_recorded_book_key();
}
} // namespace

int main() {
    check_keys();
    check_password();
    check_play_dialog();
    check_host_and_maps();
    check_options();
    check_book();
    check_edges();
    check_program_cases();
    clear_store();
    std::printf("lobby checks passed\n");
    return oa::test::check_exit_status();
}
