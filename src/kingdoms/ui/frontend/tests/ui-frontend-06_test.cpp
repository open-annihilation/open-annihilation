// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Lobby keys, option children, dialogs, match pictures and the book line.

#include "oa/kingdoms/ui/frontend.hpp"
#include "oa/test/check.hpp"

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
using oa::kingdoms::KingdomsListBox;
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

void check_children() {
    clear_store();
    g_log.clear();
    SevenChildHooks hooks{};
    hooks.store = lobby_store();
    hooks.method_table = [](void*, int32_t slot) {
        note(std::to_string(slot).c_str());
        return static_cast<uint32_t>(0x5000 + slot);
    };
    hooks.signal = [](void*, oa_ref32 child, int32_t flag, int32_t zero) {
        note(flag == 1 ? "on" : "off");
        OA_CHECK(zero == 0);
        OA_CHECK(child != 0);
        OA_CHECK(block_bytes(child) != nullptr);
    };
    SevenChildren parent{};
    OA_CHECK(ui_create_seven_children(parent, hooks) == &parent);
    const std::size_t sizes[] = {14, 12, 37, 28, 9, 10, 33};
    OA_CHECK(g_sizes.size() == 7);
    for (std::size_t index = 0; index < 7 && index < g_sizes.size(); ++index)
        OA_CHECK(g_sizes[index] == sizes[index]);
    OA_CHECK(g_log == "0 1 2 3 4 5 6 on on on on on on on ");
    for (int index = 0; index < 7; ++index) {
        OA_CHECK(parent.child[index] != 0);
        const uint8_t* bytes = block_bytes(parent.child[index]);
        OA_CHECK(bytes != nullptr);
        if (bytes != nullptr) {
            uint32_t table = 0;
            std::memcpy(&table, bytes, sizeof table);
            OA_CHECK(table == static_cast<uint32_t>(0x5000 + index));
        }
    }
    g_log.clear();
    const SevenChildren kept = parent;
    const int frees_before = g_frees;
    ui_free_seven_children(parent, hooks);
    OA_CHECK(g_log == "off off off off off off off ");
    OA_CHECK(g_frees - frees_before == 7);
    for (oa_ref32 child : kept.child)
        OA_CHECK(released(child));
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
    ScreenHooks screens{};
    screens.store = lobby_store();

    struct OpenBag {
        KingdomsWindow* dialog = nullptr;
        int follows = 0;
    } open_bag;

    KingdomsWindow select_dialog{};
    open_bag.dialog = &select_dialog;
    screens.context = &open_bag;
    screens.find_dialog = [](void* context, const char*, const char*) -> KingdomsWindow* {
        auto* bag = static_cast<OpenBag*>(context);
        bag->dialog->close = 0;
        return bag->dialog;
    };
    screens.open_follow = [](void* context, oa_ref32 follow, int32_t flag) {
        OA_CHECK(block_bytes(follow) != nullptr);
        OA_CHECK(flag == 0);
        static_cast<OpenBag*>(context)->follows += 1;
    };
    ui_open_select_game(3, screens);
    OA_CHECK(open_bag.follows == 0);
    ui_open_select_game(4, screens);
    OA_CHECK(open_bag.follows == 1);
    OA_CHECK(select_dialog.close == 1);
    OA_CHECK(saw(401));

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

// Reference cases, generated: set qkjhwnjxjq, 2 cases. Do not edit by hand.
enum MainMenuOnKeyBuffer : int8_t { main_menu_on_key_menu, main_menu_on_key_key };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MainMenuOnKeyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MainMenuOnKeyCase {
    const char* name{};
    MainMenuOnKeyRef screen{};
    MainMenuOnKeyRef event{};
    uint32_t key_code{};
    uint8_t result{};
    /// Index into main_menu_on_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MainMenuOnKeyCase main_menu_on_key_cases[] = {
    {"answered", {main_menu_on_key_menu, 0}, {main_menu_on_key_key, 0}, 13u, 7u, 0, 1},
    {"quiet", {main_menu_on_key_menu, 0}, {main_menu_on_key_key, 0}, 65u, 0u, 1, 1},
};

enum MainMenuOnKeyCalled : uint8_t { main_menu_on_key_calls_enter_escape };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MainMenuOnKeyCall {
    MainMenuOnKeyCalled called{};
    uint8_t argument_count{};
    MainMenuOnKeyRef arguments[2]{};
    MainMenuOnKeyRef result{};
};

inline constexpr MainMenuOnKeyCall main_menu_on_key_calls[] = {
    {main_menu_on_key_calls_enter_escape,
     2,
     {{main_menu_on_key_menu, 0}, {main_menu_on_key_key, 0}},
     {-1, 7}},
    {main_menu_on_key_calls_enter_escape,
     2,
     {{main_menu_on_key_menu, 0}, {main_menu_on_key_key, 0}},
     {-1, 0}},
};
// End of reference cases qkjhwnjxjq.

void check_recorded_menu_key() {
    for (const MainMenuOnKeyCase& item : main_menu_on_key_cases) {
        OA_CHECK(item.call_count == 1);
        const MainMenuOnKeyCall& call = main_menu_on_key_calls[item.first_call];
        OA_CHECK(call.called == main_menu_on_key_calls_enter_escape);
        OA_CHECK(call.argument_count == 2);
        OA_CHECK(call.arguments[0].buffer == main_menu_on_key_menu);
        OA_CHECK(call.arguments[1].buffer == main_menu_on_key_key);
        OA_CHECK(call.result.buffer == -1);

        struct Answer {
            int seen = 0;
            uint32_t code = 0;
            uint8_t value = 0;
            const KingdomsWindow* screen = nullptr;
        } answer{0, item.key_code, static_cast<uint8_t>(call.result.offset), nullptr};

        MenuScreen menu{};
        answer.screen = &menu.window;
        messages::ControlClick event{};
        event.source = item.key_code;
        KeyHooks hooks{};
        hooks.context = &answer;
        hooks.store = lobby_store();
        hooks.enter_or_escape =
            [](void* context, KingdomsWindow& screen, const messages::ControlClick* key) {
                auto* answer = static_cast<Answer*>(context);
                answer->seen += 1;
                OA_CHECK(&screen == answer->screen);
                OA_CHECK(key != nullptr && key->source == answer->code);
                return answer->value;
            };
        OA_CHECK(main_menu_on_key(menu, event, hooks) == item.result);
        OA_CHECK(answer.seen == 1);
    }
}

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
    MenuScreen menu{};
    messages::ControlClick event{};
    event.source = 13;
    KeyHooks keys{};
    keys.store = lobby_store();
    keys.enter_or_escape = [](void*, KingdomsWindow&, const messages::ControlClick* key) {
        OA_CHECK(key != nullptr && key->source == 13);
        return static_cast<uint8_t>(7);
    };
    OA_CHECK(main_menu_on_key(menu, event, keys) == 7);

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

void check_releases() {
    clear_store();
    SelectGame select{};
    select.extra = 1;
    int extras = 0;
    ScreenHooks hooks{};
    hooks.context = &extras;
    hooks.store = lobby_store();
    hooks.release_extra = [](void* context, oa_ref32) { *static_cast<int*>(context) += 1; };
    hooks.close_dialog = [](void*, KingdomsWindow&) {};
    select_game_destroy(select, hooks);
    OA_CHECK(extras == 1);

    PlayerScreen player{};
    hooks.find_label = [](void*, const char* label, const char* kind) -> KingdomsWindow* {
        OA_CHECK(kind == nullptr);
        OA_CHECK(label != nullptr && std::memcmp(label, "BOD", 4) == 0);
        static KingdomsWindow found{};
        return &found;
    };
    hooks.focus_widget = [](void*, KingdomsWindow*) { note("focus"); };
    hooks.close_dialog = [](void*, KingdomsWindow&) { note("close"); };
    g_log.clear();
    select_player_and_campaign_destroy(player, hooks);
    OA_CHECK(g_log == "focus close ");
    PlayerScreen one{};
    g_log.clear();
    select_player_destroy(one, hooks);
    OA_CHECK(g_log == "focus close ");

    profiles::MapChooser map_menu{};
    map_menu.selected = store_allocate(nullptr, 4);
    map_menu.original = store_allocate(nullptr, 4);
    const oa_ref32 selected = map_menu.selected;
    const oa_ref32 original = map_menu.original;
    g_released.clear();
    choose_map_menu_destroy(map_menu, hooks);
    OA_CHECK(map_menu.selected == 0);
    OA_CHECK(map_menu.original == 0);
    const std::vector<oa_ref32> releases = {selected, original, 0, 0};
    OA_CHECK(g_released == releases);

    BookScreen book{};
    book.title.characters = place_text(0x601, "title", 0);
    book.subtitle.characters = place_text(0x701, "sub", 1);
    hooks.release_panel = [](void*, KingdomsWindow&) {};
    const int text_frees = g_frees;
    bod_main_destroy(book, hooks);
    OA_CHECK(book.title.characters == 0);
    OA_CHECK(book.subtitle.characters == 0);
    OA_CHECK(book.title.capacity == 0);
    OA_CHECK(book.subtitle.capacity == 0);
    OA_CHECK(g_frees - text_frees == 1);
    OA_CHECK(released(0x600));
    OA_CHECK(block_bytes(0x700) != nullptr && block_bytes(0x700)[0] == 0);

    struct BattleBag {
        const char* section = nullptr;
        int shares = 2;
    } battle_bag;

    BattleMenuScreen menu{};
    menu.mode = 0;
    menu.list_live = 1;
    menu.pictures.begin = store_allocate(nullptr, 4);
    menu.pictures.end = menu.pictures.begin + 4;
    const oa_ref32 item = 7;
    std::memcpy(block_bytes(menu.pictures.begin), &item, sizeof item);
    FrontendSession session{};
    session.list_open = 2;
    uint8_t mark = 9;
    BattleDestroyHooks battle{};
    battle.context = &battle_bag;
    battle.store = lobby_store();
    battle.bind_list = [](void*, int32_t, uint32_t) { note("bound"); };
    battle.write_options = [](void* context, int32_t flag, const char* name) {
        OA_CHECK(flag == 0);
        OA_CHECK(name != nullptr);
        static_cast<BattleBag*>(context)->section = name;
    };
    battle.release_menu = [](void*) {};
    battle.release_panel = [](void*, BattleMenuScreen*) {};
    battle.release_item = [](void* context, oa_ref32 one) {
        OA_CHECK(one == 7);
        static_cast<BattleBag*>(context)->shares -= 1;
    };
    g_log.clear();
    battle_menu_destroy(menu, session, mark, battle);
    OA_CHECK(mark == 0);
    OA_CHECK(battle_bag.shares == 1);
    OA_CHECK(menu.pictures.begin == 0);
    OA_CHECK(
        battle_bag.section != nullptr &&
        std::strcmp(battle_bag.section, "Skirmish GameOptions") == 0
    );
    OA_CHECK(g_log == "bound ");

    BattleMenuScreen quiet_menu{};
    quiet_menu.list_live = 0;
    quiet_menu.mode = 2;
    uint8_t quiet_mark = 1;
    g_log.clear();
    battle_menu_destroy(quiet_menu, session, quiet_mark, battle);
    OA_CHECK(g_log == "");

    struct EditRig {
        KingdomsSingleEdit line{};
        KingdomsWindow button{};
        KingdomsListBox list{};
    } edit_rig;

    PlayerScreen edit{};
    PlayerEditHooks edits{};
    edits.context = &edit_rig;
    edits.store = lobby_store();
    edits.find_widget =
        [](void* context, PlayerScreen*, const char* name, const char*) -> KingdomsWindow* {
        auto* rig = static_cast<EditRig*>(context);
        if (name != nullptr && std::strcmp(name, "PlayerEditName") == 0)
            return &rig->line.window;
        if (name != nullptr && std::strcmp(name, "OK") == 0)
            return &rig->button;
        return &rig->list.window;
    };
    edits.as_kind = [](void*, KingdomsWindow* widget, const char*) { return widget; };
    edits.set_state = [](void*, KingdomsWindow& widget, int32_t state) {
        widget.state_index = state;
    };
    edit_rig.button.state_index = 4;
    edit_rig.list.item_count = 0;
    select_player_and_campaign_edit_player(edit, edits);
    OA_CHECK(edit_rig.button.state_index == 0);
    edit_rig.line.text.characters = place_text(0xc01, "A", 1);
    edit_rig.button.state_index = 0;
    select_player_and_campaign_edit_player(edit, edits);
    OA_CHECK(edit_rig.button.state_index == 2);

    struct EditProbe {
        KingdomsWindow* edit = nullptr;
        KingdomsWindow* button = nullptr;
        KingdomsWindow* list = nullptr;
    } probe;

    KingdomsWindow probe_button{};
    KingdomsListBox probe_list{};
    probe_button.state_index = 4;
    probe_list.item_count = 0;
    probe.button = &probe_button;
    probe.list = &probe_list.window;
    edits.context = &probe;
    edits.find_widget =
        [](void* context, PlayerScreen*, const char* name, const char*) -> KingdomsWindow* {
        auto* probe = static_cast<EditProbe*>(context);
        if (name != nullptr && std::strcmp(name, "PlayerEditName") == 0)
            return probe->edit;
        if (name != nullptr && std::strcmp(name, "OK") == 0)
            return probe->button;
        return probe->list;
    };
    select_player_and_campaign_edit_player(edit, edits);
    OA_CHECK(probe_button.state_index == 4);

    KingdomsSingleEdit probe_edit{};
    probe.edit = &probe_edit.window;
    probe_button.state_index = 4;
    select_player_and_campaign_edit_player(edit, edits);
    OA_CHECK(probe_button.state_index == 0);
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

void check_leave() {
    clear_store();
    g_log.clear();
    FrontendSession session{};
    session.mode = 2;
    session.joined = 1;
    std::memcpy(session.title, "Hello", sizeof "Hello");
    BattleLeaveHooks hooks{};
    quiet_play(hooks.play);
    hooks.lock_screen = [](void*) {};
    hooks.hide_layer = [](void*) {};
    hooks.unlock_screen = [](void*) {};
    hooks.find_dialog = [](void*, const char* name, const char* kind) -> KingdomsWindow* {
        OA_CHECK(name != nullptr && std::strcmp(name, "BattleMenu") == 0);
        OA_CHECK(kind != nullptr && std::strcmp(kind, "Panel") == 0);
        static KingdomsWindow panel{};
        return &panel;
    };
    hooks.release_widget = [](void*, KingdomsWindow*) {};
    hooks.destroy_widget = [](void*, KingdomsWindow*, int32_t flag) { OA_CHECK(flag == 1); };
    hooks.disconnect = [](void*) { note("drop"); };
    hooks.notify_session = [](void*, uint32_t, const char* title) {
        OA_CHECK(std::strcmp(title, "Hello") == 0);
    };
    int modes = 0;
    hooks.context = &modes;
    hooks.open_mode = [](void* context, oa_ref32 screen, uint8_t flag, int32_t mode) {
        OA_CHECK(block_bytes(screen) != nullptr);
        OA_CHECK(flag == 0 && mode == 1);
        *static_cast<int*>(context) += 1;
    };
    ui_destroy_battle_menu(session, 9, hooks);
    OA_CHECK(session.joined == 0);
    OA_CHECK(g_log == "drop ");
    OA_CHECK(modes == 1);
    OA_CHECK(saw(537));

    g_sizes.clear();
    session.mode = 0;
    hooks.blank = "";
    int opened = 0;
    hooks.play.context = &opened;
    hooks.play.open_file = [](void* context, const char*, int32_t, int32_t, int32_t) {
        *static_cast<int*>(context) += 1;
    };
    ui_destroy_battle_menu(session, 9, hooks);
    OA_CHECK(opened == 1);
    OA_CHECK(saw(333));
    OA_CHECK(!saw(537));
    clear_store();
}

// Reference cases, generated: set gtghpqxqty, 5 cases. Do not edit by hand.
enum UiReadFrontendMissionKeysBuffer : int8_t {
    ui_read_frontend_mission_keys_desk,
    ui_read_frontend_mission_keys_message
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UiReadFrontendMissionKeysRef {
    int8_t buffer{};
    int64_t offset{};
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

inline constexpr UiReadFrontendMissionKeysCase ui_read_frontend_mission_keys_cases[] = {
    {"no desk", 0u, 0u, 0u, 0u, 7, 0u, 0u, 0u, 0, 0, 0, 0},
    {"failure 7 kind 0", 0u, 0u, 0u, 0u, 7, 0u, 0u, 255u, 0, 1, 0, 2},
    {"failure 7 kind 1", 0u, 0u, 0u, 0u, 7, 0u, 1u, 255u, 1, 1, 2, 2},
    {"failure 1", 0u, 0u, 0u, 0u, 1, 0u, 0u, 255u, 2, 1, 4, 2},
    {"failure 1001", 0u, 0u, 0u, 0u, 1001, 0u, 0u, 255u, 3, 1, 6, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UiReadFrontendMissionKeysChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr UiReadFrontendMissionKeysChange ui_read_frontend_mission_keys_changes[] = {
    {ui_read_frontend_mission_keys_desk, 469, 0x00},
    {ui_read_frontend_mission_keys_desk, 469, 0x00},
    {ui_read_frontend_mission_keys_desk, 469, 0x00},
    {ui_read_frontend_mission_keys_desk, 469, 0x00},
};

enum UiReadFrontendMissionKeysCalled : uint8_t {
    ui_read_frontend_mission_keys_calls_allocate,
    ui_read_frontend_mission_keys_calls_show
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UiReadFrontendMissionKeysCall {
    UiReadFrontendMissionKeysCalled called{};
    uint8_t argument_count{};
    UiReadFrontendMissionKeysRef arguments[6]{};
    UiReadFrontendMissionKeysRef result{};
};

inline constexpr UiReadFrontendMissionKeysCall ui_read_frontend_mission_keys_calls[] = {
    {ui_read_frontend_mission_keys_calls_allocate,
     1,
     {{-1, 135}},
     {ui_read_frontend_mission_keys_message, 0}},
    {ui_read_frontend_mission_keys_calls_show,
     6,
     {{ui_read_frontend_mission_keys_message, 0}, {-3, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {ui_read_frontend_mission_keys_calls_allocate,
     1,
     {{-1, 135}},
     {ui_read_frontend_mission_keys_message, 0}},
    {ui_read_frontend_mission_keys_calls_show,
     6,
     {{ui_read_frontend_mission_keys_message, 0}, {-3, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {ui_read_frontend_mission_keys_calls_allocate,
     1,
     {{-1, 135}},
     {ui_read_frontend_mission_keys_message, 0}},
    {ui_read_frontend_mission_keys_calls_show,
     6,
     {{ui_read_frontend_mission_keys_message, 0}, {-3, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {ui_read_frontend_mission_keys_calls_allocate,
     1,
     {{-1, 135}},
     {ui_read_frontend_mission_keys_message, 0}},
    {ui_read_frontend_mission_keys_calls_show,
     6,
     {{ui_read_frontend_mission_keys_message, 0}, {-3, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases gtghpqxqty.

// Reference cases, generated: set jrkpgywwgg, 1 case. Do not edit by hand.
enum UiSignalSevenChildrenBuffer : int8_t {
    ui_signal_seven_children_group,
    ui_signal_seven_children_methods,
    ui_signal_seven_children_k0,
    ui_signal_seven_children_k1,
    ui_signal_seven_children_k2,
    ui_signal_seven_children_k3,
    ui_signal_seven_children_k4,
    ui_signal_seven_children_k5,
    ui_signal_seven_children_k6
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UiSignalSevenChildrenRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UiSignalSevenChildrenCase {
    const char* name{};
    UiSignalSevenChildrenRef self{};
    UiSignalSevenChildrenRef group_c0{};
    UiSignalSevenChildrenRef group_c1{};
    UiSignalSevenChildrenRef group_c2{};
    UiSignalSevenChildrenRef group_c3{};
    UiSignalSevenChildrenRef group_c4{};
    UiSignalSevenChildrenRef group_c5{};
    UiSignalSevenChildrenRef group_c6{};
    uint32_t methods_slot1{};
    UiSignalSevenChildrenRef k0_vt{};
    UiSignalSevenChildrenRef k1_vt{};
    UiSignalSevenChildrenRef k2_vt{};
    UiSignalSevenChildrenRef k3_vt{};
    UiSignalSevenChildrenRef k4_vt{};
    UiSignalSevenChildrenRef k5_vt{};
    UiSignalSevenChildrenRef k6_vt{};
    /// Index into ui_signal_seven_children_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr UiSignalSevenChildrenCase ui_signal_seven_children_cases[] = {
    {"signal",
     {ui_signal_seven_children_group, 0},
     {ui_signal_seven_children_k0, 0},
     {ui_signal_seven_children_k1, 0},
     {ui_signal_seven_children_k2, 0},
     {ui_signal_seven_children_k3, 0},
     {ui_signal_seven_children_k4, 0},
     {ui_signal_seven_children_k5, 0},
     {ui_signal_seven_children_k6, 0},
     10935056u,
     {ui_signal_seven_children_methods, 0},
     {ui_signal_seven_children_methods, 0},
     {ui_signal_seven_children_methods, 0},
     {ui_signal_seven_children_methods, 0},
     {ui_signal_seven_children_methods, 0},
     {ui_signal_seven_children_methods, 0},
     {ui_signal_seven_children_methods, 0},
     0,
     7},
};

enum UiSignalSevenChildrenCalled : uint8_t { ui_signal_seven_children_calls_slot };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UiSignalSevenChildrenCall {
    UiSignalSevenChildrenCalled called{};
    uint8_t argument_count{};
    UiSignalSevenChildrenRef arguments[3]{};
    UiSignalSevenChildrenRef result{};
};

inline constexpr UiSignalSevenChildrenCall ui_signal_seven_children_calls[] = {
    {ui_signal_seven_children_calls_slot,
     3,
     {{ui_signal_seven_children_k0, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {ui_signal_seven_children_calls_slot,
     3,
     {{ui_signal_seven_children_k1, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {ui_signal_seven_children_calls_slot,
     3,
     {{ui_signal_seven_children_k2, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {ui_signal_seven_children_calls_slot,
     3,
     {{ui_signal_seven_children_k3, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {ui_signal_seven_children_calls_slot,
     3,
     {{ui_signal_seven_children_k4, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {ui_signal_seven_children_calls_slot,
     3,
     {{ui_signal_seven_children_k5, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {ui_signal_seven_children_calls_slot,
     3,
     {{ui_signal_seven_children_k6, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases jrkpgywwgg.

// Reference cases, generated: set tqtxyjkxrs, 1 case. Do not edit by hand.
enum UiClearSevenChildrenBuffer : int8_t {
    ui_clear_seven_children_group,
    ui_clear_seven_children_methods,
    ui_clear_seven_children_k0,
    ui_clear_seven_children_k1,
    ui_clear_seven_children_k2,
    ui_clear_seven_children_k3,
    ui_clear_seven_children_k4,
    ui_clear_seven_children_k5,
    ui_clear_seven_children_k6
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UiClearSevenChildrenRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UiClearSevenChildrenCase {
    const char* name{};
    UiClearSevenChildrenRef self{};
    UiClearSevenChildrenRef group_c0{};
    UiClearSevenChildrenRef group_c1{};
    UiClearSevenChildrenRef group_c2{};
    UiClearSevenChildrenRef group_c3{};
    UiClearSevenChildrenRef group_c4{};
    UiClearSevenChildrenRef group_c5{};
    UiClearSevenChildrenRef group_c6{};
    uint32_t methods_slot1{};
    UiClearSevenChildrenRef k0_vt{};
    UiClearSevenChildrenRef k1_vt{};
    UiClearSevenChildrenRef k2_vt{};
    UiClearSevenChildrenRef k3_vt{};
    UiClearSevenChildrenRef k4_vt{};
    UiClearSevenChildrenRef k5_vt{};
    UiClearSevenChildrenRef k6_vt{};
    /// Index into ui_clear_seven_children_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr UiClearSevenChildrenCase ui_clear_seven_children_cases[] = {
    {"signal",
     {ui_clear_seven_children_group, 0},
     {ui_clear_seven_children_k0, 0},
     {ui_clear_seven_children_k1, 0},
     {ui_clear_seven_children_k2, 0},
     {ui_clear_seven_children_k3, 0},
     {ui_clear_seven_children_k4, 0},
     {ui_clear_seven_children_k5, 0},
     {ui_clear_seven_children_k6, 0},
     10935056u,
     {ui_clear_seven_children_methods, 0},
     {ui_clear_seven_children_methods, 0},
     {ui_clear_seven_children_methods, 0},
     {ui_clear_seven_children_methods, 0},
     {ui_clear_seven_children_methods, 0},
     {ui_clear_seven_children_methods, 0},
     {ui_clear_seven_children_methods, 0},
     0,
     7},
};

enum UiClearSevenChildrenCalled : uint8_t { ui_clear_seven_children_calls_slot };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UiClearSevenChildrenCall {
    UiClearSevenChildrenCalled called{};
    uint8_t argument_count{};
    UiClearSevenChildrenRef arguments[3]{};
    UiClearSevenChildrenRef result{};
};

inline constexpr UiClearSevenChildrenCall ui_clear_seven_children_calls[] = {
    {ui_clear_seven_children_calls_slot,
     3,
     {{ui_clear_seven_children_k0, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {ui_clear_seven_children_calls_slot,
     3,
     {{ui_clear_seven_children_k1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {ui_clear_seven_children_calls_slot,
     3,
     {{ui_clear_seven_children_k2, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {ui_clear_seven_children_calls_slot,
     3,
     {{ui_clear_seven_children_k3, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {ui_clear_seven_children_calls_slot,
     3,
     {{ui_clear_seven_children_k4, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {ui_clear_seven_children_calls_slot,
     3,
     {{ui_clear_seven_children_k5, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {ui_clear_seven_children_calls_slot,
     3,
     {{ui_clear_seven_children_k6, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases tqtxyjkxrs.

// Reference cases, generated: set sygzhvssqy, 2 cases. Do not edit by hand.
enum UiCreateSevenChildrenBuffer : int8_t {
    ui_create_seven_children_parent,
    ui_create_seven_children_k0,
    ui_create_seven_children_k1,
    ui_create_seven_children_k2,
    ui_create_seven_children_k3,
    ui_create_seven_children_k4,
    ui_create_seven_children_k5,
    ui_create_seven_children_k6
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UiCreateSevenChildrenRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UiCreateSevenChildrenCase {
    const char* name{};
    UiCreateSevenChildrenRef self{};
    UiCreateSevenChildrenRef result{};
    /// Index into ui_create_seven_children_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ui_create_seven_children_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr UiCreateSevenChildrenCase ui_create_seven_children_cases[] = {
    {"seven children",
     {ui_create_seven_children_parent, 0},
     {ui_create_seven_children_parent, 0},
     0,
     35,
     0,
     8},
    {"seventh missing",
     {ui_create_seven_children_parent, 0},
     {ui_create_seven_children_parent, 0},
     35,
     30,
     8,
     8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UiCreateSevenChildrenChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr UiCreateSevenChildrenChange ui_create_seven_children_changes[] = {
    {ui_create_seven_children_parent, 1, 0x11},  {ui_create_seven_children_parent, 3, 0x38},
    {ui_create_seven_children_parent, 5, 0x12},  {ui_create_seven_children_parent, 7, 0x38},
    {ui_create_seven_children_parent, 9, 0x13},  {ui_create_seven_children_parent, 11, 0x38},
    {ui_create_seven_children_parent, 13, 0x14}, {ui_create_seven_children_parent, 15, 0x38},
    {ui_create_seven_children_parent, 17, 0x15}, {ui_create_seven_children_parent, 19, 0x38},
    {ui_create_seven_children_parent, 21, 0x16}, {ui_create_seven_children_parent, 23, 0x38},
    {ui_create_seven_children_parent, 25, 0x17}, {ui_create_seven_children_parent, 27, 0x38},
    {ui_create_seven_children_k0, 0, 0x10},      {ui_create_seven_children_k0, 1, 0xc1},
    {ui_create_seven_children_k0, 2, 0x97},      {ui_create_seven_children_k1, 0, 0x10},
    {ui_create_seven_children_k1, 1, 0x2f},      {ui_create_seven_children_k1, 2, 0xb9},
    {ui_create_seven_children_k2, 0, 0x10},      {ui_create_seven_children_k2, 1, 0x4f},
    {ui_create_seven_children_k2, 2, 0xce},      {ui_create_seven_children_k3, 0, 0x10},
    {ui_create_seven_children_k3, 1, 0xc6},      {ui_create_seven_children_k3, 2, 0x83},
    {ui_create_seven_children_k4, 0, 0x10},      {ui_create_seven_children_k4, 1, 0xc9},
    {ui_create_seven_children_k4, 2, 0x96},      {ui_create_seven_children_k5, 0, 0x10},
    {ui_create_seven_children_k5, 1, 0x8b},      {ui_create_seven_children_k5, 2, 0xd2},
    {ui_create_seven_children_k6, 0, 0x10},      {ui_create_seven_children_k6, 1, 0x63},
    {ui_create_seven_children_k6, 2, 0xd8},      {ui_create_seven_children_parent, 1, 0x11},
    {ui_create_seven_children_parent, 3, 0x38},  {ui_create_seven_children_parent, 5, 0x12},
    {ui_create_seven_children_parent, 7, 0x38},  {ui_create_seven_children_parent, 9, 0x13},
    {ui_create_seven_children_parent, 11, 0x38}, {ui_create_seven_children_parent, 13, 0x14},
    {ui_create_seven_children_parent, 15, 0x38}, {ui_create_seven_children_parent, 17, 0x15},
    {ui_create_seven_children_parent, 19, 0x38}, {ui_create_seven_children_parent, 21, 0x16},
    {ui_create_seven_children_parent, 23, 0x38}, {ui_create_seven_children_k0, 0, 0x10},
    {ui_create_seven_children_k0, 1, 0xc1},      {ui_create_seven_children_k0, 2, 0x97},
    {ui_create_seven_children_k1, 0, 0x10},      {ui_create_seven_children_k1, 1, 0x2f},
    {ui_create_seven_children_k1, 2, 0xb9},      {ui_create_seven_children_k2, 0, 0x10},
    {ui_create_seven_children_k2, 1, 0x4f},      {ui_create_seven_children_k2, 2, 0xce},
    {ui_create_seven_children_k3, 0, 0x10},      {ui_create_seven_children_k3, 1, 0xc6},
    {ui_create_seven_children_k3, 2, 0x83},      {ui_create_seven_children_k4, 0, 0x10},
    {ui_create_seven_children_k4, 1, 0xc9},      {ui_create_seven_children_k4, 2, 0x96},
    {ui_create_seven_children_k5, 0, 0x10},      {ui_create_seven_children_k5, 1, 0x8b},
    {ui_create_seven_children_k5, 2, 0xd2},
};

enum UiCreateSevenChildrenCalled : uint8_t {
    ui_create_seven_children_calls_allocate,
    ui_create_seven_children_calls_signal
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UiCreateSevenChildrenCall {
    UiCreateSevenChildrenCalled called{};
    uint8_t argument_count{};
    UiCreateSevenChildrenRef arguments[1]{};
    UiCreateSevenChildrenRef result{};
};

inline constexpr UiCreateSevenChildrenCall ui_create_seven_children_calls[] = {
    {ui_create_seven_children_calls_allocate, 1, {{-1, 14}}, {ui_create_seven_children_k0, 0}},
    {ui_create_seven_children_calls_allocate, 1, {{-1, 12}}, {ui_create_seven_children_k1, 0}},
    {ui_create_seven_children_calls_allocate, 1, {{-1, 37}}, {ui_create_seven_children_k2, 0}},
    {ui_create_seven_children_calls_allocate, 1, {{-1, 28}}, {ui_create_seven_children_k3, 0}},
    {ui_create_seven_children_calls_allocate, 1, {{-1, 9}}, {ui_create_seven_children_k4, 0}},
    {ui_create_seven_children_calls_allocate, 1, {{-1, 10}}, {ui_create_seven_children_k5, 0}},
    {ui_create_seven_children_calls_allocate, 1, {{-1, 33}}, {ui_create_seven_children_k6, 0}},
    {ui_create_seven_children_calls_signal, 1, {{ui_create_seven_children_parent, 0}}, {-1, 0}},
    {ui_create_seven_children_calls_allocate, 1, {{-1, 14}}, {ui_create_seven_children_k0, 0}},
    {ui_create_seven_children_calls_allocate, 1, {{-1, 12}}, {ui_create_seven_children_k1, 0}},
    {ui_create_seven_children_calls_allocate, 1, {{-1, 37}}, {ui_create_seven_children_k2, 0}},
    {ui_create_seven_children_calls_allocate, 1, {{-1, 28}}, {ui_create_seven_children_k3, 0}},
    {ui_create_seven_children_calls_allocate, 1, {{-1, 9}}, {ui_create_seven_children_k4, 0}},
    {ui_create_seven_children_calls_allocate, 1, {{-1, 10}}, {ui_create_seven_children_k5, 0}},
    {ui_create_seven_children_calls_allocate, 1, {{-1, 33}}, {-1, 0}},
    {ui_create_seven_children_calls_signal, 1, {{ui_create_seven_children_parent, 0}}, {-1, 0}},
};
// End of reference cases sygzhvssqy.

// Reference cases, generated: set svrvrtvzzv, 2 cases. Do not edit by hand.
enum UiFreeSevenChildrenBuffer : int8_t {
    ui_free_seven_children_parent,
    ui_free_seven_children_k0,
    ui_free_seven_children_k1,
    ui_free_seven_children_k2,
    ui_free_seven_children_k3,
    ui_free_seven_children_k4,
    ui_free_seven_children_k5,
    ui_free_seven_children_k6
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UiFreeSevenChildrenRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UiFreeSevenChildrenCase {
    const char* name{};
    UiFreeSevenChildrenRef self{};
    UiFreeSevenChildrenRef parent_c0{};
    UiFreeSevenChildrenRef parent_c1{};
    UiFreeSevenChildrenRef parent_c2{};
    UiFreeSevenChildrenRef parent_c3{};
    UiFreeSevenChildrenRef parent_c4{};
    UiFreeSevenChildrenRef parent_c5{};
    UiFreeSevenChildrenRef parent_c6{};
    /// Index into ui_free_seven_children_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr UiFreeSevenChildrenCase ui_free_seven_children_cases[] = {
    {"seven children",
     {ui_free_seven_children_parent, 0},
     {ui_free_seven_children_k0, 0},
     {ui_free_seven_children_k1, 0},
     {ui_free_seven_children_k2, 0},
     {ui_free_seven_children_k3, 0},
     {ui_free_seven_children_k4, 0},
     {ui_free_seven_children_k5, 0},
     {ui_free_seven_children_k6, 0},
     0,
     8},
    {"seven null",
     {ui_free_seven_children_parent, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     8,
     8},
};

enum UiFreeSevenChildrenCalled : uint8_t {
    ui_free_seven_children_calls_clear,
    ui_free_seven_children_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UiFreeSevenChildrenCall {
    UiFreeSevenChildrenCalled called{};
    uint8_t argument_count{};
    UiFreeSevenChildrenRef arguments[1]{};
    UiFreeSevenChildrenRef result{};
};

inline constexpr UiFreeSevenChildrenCall ui_free_seven_children_calls[] = {
    {ui_free_seven_children_calls_clear, 1, {{ui_free_seven_children_parent, 0}}, {-1, 0}},
    {ui_free_seven_children_calls_release, 1, {{ui_free_seven_children_k0, 0}}, {-1, 0}},
    {ui_free_seven_children_calls_release, 1, {{ui_free_seven_children_k1, 0}}, {-1, 0}},
    {ui_free_seven_children_calls_release, 1, {{ui_free_seven_children_k2, 0}}, {-1, 0}},
    {ui_free_seven_children_calls_release, 1, {{ui_free_seven_children_k3, 0}}, {-1, 0}},
    {ui_free_seven_children_calls_release, 1, {{ui_free_seven_children_k4, 0}}, {-1, 0}},
    {ui_free_seven_children_calls_release, 1, {{ui_free_seven_children_k5, 0}}, {-1, 0}},
    {ui_free_seven_children_calls_release, 1, {{ui_free_seven_children_k6, 0}}, {-1, 0}},
    {ui_free_seven_children_calls_clear, 1, {{ui_free_seven_children_parent, 0}}, {-1, 0}},
    {ui_free_seven_children_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {ui_free_seven_children_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {ui_free_seven_children_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {ui_free_seven_children_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {ui_free_seven_children_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {ui_free_seven_children_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {ui_free_seven_children_calls_release, 1, {{-1, 0}}, {-1, 0}},
};
// End of reference cases svrvrtvzzv.

// Reference cases, generated: set whrwkqhrgk, 6 cases. Do not edit by hand.
enum PasswordReviewBuffer : int8_t {
    password_review_dialog,
    password_review_event,
    password_review_control,
    password_review_message
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PasswordReviewRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PasswordReviewCase {
    const char* name{};
    PasswordReviewRef self{};
    PasswordReviewRef click{};
    PasswordReviewRef dialog_edit{};
    uint16_t dialog_code{};
    PasswordReviewRef event_widget{};
    /// Index into password_review_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into password_review_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PasswordReviewCase password_review_cases[] = {
    {"low code matches",
     {password_review_dialog, 0},
     {password_review_event, 0},
     {-1, 0},
     7u,
     {password_review_control, 0},
     0,
     1,
     0,
     4},
    {"high code 0x8007",
     {password_review_dialog, 0},
     {password_review_event, 0},
     {-1, 0},
     32775u,
     {password_review_control, 0},
     1,
     0,
     4,
     6},
    {"high code 0xffff",
     {password_review_dialog, 0},
     {password_review_event, 0},
     {-1, 0},
     65535u,
     {password_review_control, 0},
     1,
     0,
     10,
     6},
    {"upper word ignored",
     {password_review_dialog, 0},
     {password_review_event, 0},
     {-1, 0},
     7u,
     {password_review_control, 0},
     1,
     1,
     16,
     4},
    {"cancel",
     {password_review_dialog, 0},
     {password_review_event, 0},
     {-1, 0},
     7u,
     {password_review_control, 0},
     2,
     1,
     20,
     1},
    {"mismatch",
     {password_review_dialog, 0},
     {password_review_event, 0},
     {-1, 0},
     7u,
     {password_review_control, 0},
     3,
     0,
     21,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PasswordReviewChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PasswordReviewChange password_review_changes[] = {
    {password_review_dialog, 23, 0x01},
    {password_review_dialog, 23, 0x01},
    {password_review_dialog, 23, 0x01},
};

enum PasswordReviewCalled : uint8_t {
    password_review_calls_named,
    password_review_calls_hash,
    password_review_calls_allocate,
    password_review_calls_lookup_line,
    password_review_calls_show_line,
    password_review_calls_find_dialog
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PasswordReviewCall {
    PasswordReviewCalled called{};
    uint8_t argument_count{};
    PasswordReviewRef arguments[3]{};
    PasswordReviewRef result{};
};

inline constexpr PasswordReviewCall password_review_calls[] = {
    {password_review_calls_named, 2, {{password_review_control, 0}, {-3, 0}}, {-1, 0}},
    {password_review_calls_named, 2, {{password_review_control, 0}, {-3, 0}}, {-1, 1}},
    {password_review_calls_hash, 1, {{-2, 0}}, {-1, 7}},
    {password_review_calls_find_dialog, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {password_review_calls_named, 2, {{password_review_control, 0}, {-3, 0}}, {-1, 0}},
    {password_review_calls_named, 2, {{password_review_control, 0}, {-3, 0}}, {-1, 1}},
    {password_review_calls_hash, 1, {{-2, 0}}, {-1, 32775}},
    {password_review_calls_allocate, 1, {{-1, 171}}, {password_review_message, 0}},
    {password_review_calls_lookup_line, 3, {{-3, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {password_review_calls_show_line, 2, {{password_review_message, 0}, {-1, 0}}, {-1, 0}},
    {password_review_calls_named, 2, {{password_review_control, 0}, {-3, 0}}, {-1, 0}},
    {password_review_calls_named, 2, {{password_review_control, 0}, {-3, 0}}, {-1, 1}},
    {password_review_calls_hash, 1, {{-2, 0}}, {-1, 65535}},
    {password_review_calls_allocate, 1, {{-1, 171}}, {password_review_message, 0}},
    {password_review_calls_lookup_line, 3, {{-3, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {password_review_calls_show_line, 2, {{password_review_message, 0}, {-1, 0}}, {-1, 0}},
    {password_review_calls_named, 2, {{password_review_control, 0}, {-3, 0}}, {-1, 0}},
    {password_review_calls_named, 2, {{password_review_control, 0}, {-3, 0}}, {-1, 1}},
    {password_review_calls_hash, 1, {{-2, 0}}, {-1, 65543}},
    {password_review_calls_find_dialog, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {password_review_calls_named, 2, {{password_review_control, 0}, {-3, 0}}, {-1, 1}},
    {password_review_calls_named, 2, {{password_review_control, 0}, {-3, 0}}, {-1, 0}},
    {password_review_calls_named, 2, {{password_review_control, 0}, {-3, 0}}, {-1, 1}},
    {password_review_calls_hash, 1, {{-2, 0}}, {-1, 1}},
    {password_review_calls_allocate, 1, {{-1, 171}}, {password_review_message, 0}},
    {password_review_calls_lookup_line, 3, {{-3, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {password_review_calls_show_line, 2, {{password_review_message, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases whrwkqhrgk.

// Reference cases, generated: set pmxrtzryqn, 4 cases. Do not edit by hand.
enum UiFillBoneyardsPlayDialogBuffer : int8_t {
    ui_fill_boneyards_play_dialog_dialog,
    ui_fill_boneyards_play_dialog_edit,
    ui_fill_boneyards_play_dialog_list,
    ui_fill_boneyards_play_dialog_group,
    ui_fill_boneyards_play_dialog_panel,
    ui_fill_boneyards_play_dialog_message
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UiFillBoneyardsPlayDialogRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UiFillBoneyardsPlayDialogCase {
    const char* name{};
    UiFillBoneyardsPlayDialogRef self{};
    uint32_t mode{};
    uint32_t alt{};
    uint8_t warn{};
    UiFillBoneyardsPlayDialogRef result{};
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

inline constexpr UiFillBoneyardsPlayDialogCase ui_fill_boneyards_play_dialog_cases[] = {
    {"other mode quiet",
     {ui_fill_boneyards_play_dialog_dialog, 0},
     0u,
     0u,
     0u,
     {ui_fill_boneyards_play_dialog_dialog, 0},
     false,
     0,
     false,
     0,
     false,
     0,
     0,
     17,
     0,
     17},
    {"mode 1 builds panel and warns",
     {ui_fill_boneyards_play_dialog_dialog, 0},
     1u,
     1u,
     0u,
     {ui_fill_boneyards_play_dialog_dialog, 0},
     false,
     0,
     false,
     0,
     false,
     0,
     17,
     17,
     17,
     24},
    {"mode 1 alt clear warn forced",
     {ui_fill_boneyards_play_dialog_dialog, 0},
     1u,
     0u,
     1u,
     {ui_fill_boneyards_play_dialog_dialog, 0},
     false,
     0,
     false,
     0,
     false,
     0,
     34,
     17,
     41,
     19},
    {"other mode update recommended",
     {ui_fill_boneyards_play_dialog_dialog, 0},
     2u,
     0u,
     0u,
     {ui_fill_boneyards_play_dialog_dialog, 0},
     false,
     0,
     false,
     0,
     false,
     0,
     51,
     17,
     60,
     19},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UiFillBoneyardsPlayDialogChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr UiFillBoneyardsPlayDialogChange ui_fill_boneyards_play_dialog_changes[] = {
    {ui_fill_boneyards_play_dialog_dialog, 0, 0x10},
    {ui_fill_boneyards_play_dialog_dialog, 1, 0x4c},
    {ui_fill_boneyards_play_dialog_dialog, 2, 0x98},
    {ui_fill_boneyards_play_dialog_dialog, 162, 0x13},
    {ui_fill_boneyards_play_dialog_dialog, 164, 0x38},
    {ui_fill_boneyards_play_dialog_dialog, 166, 0x12},
    {ui_fill_boneyards_play_dialog_dialog, 168, 0x38},
    {ui_fill_boneyards_play_dialog_dialog, 169, 0x10},
    {ui_fill_boneyards_play_dialog_dialog, 170, 0x1a},
    {ui_fill_boneyards_play_dialog_dialog, 171, 0xf8},
    {ui_fill_boneyards_play_dialog_dialog, 177, 0x10},
    {ui_fill_boneyards_play_dialog_dialog, 178, 0xfb},
    {ui_fill_boneyards_play_dialog_dialog, 179, 0x8c},
    {ui_fill_boneyards_play_dialog_dialog, 261, 0x10},
    {ui_fill_boneyards_play_dialog_dialog, 262, 0xcc},
    {ui_fill_boneyards_play_dialog_dialog, 263, 0xba},
    {ui_fill_boneyards_play_dialog_group, 23, 0x01},
    {ui_fill_boneyards_play_dialog_dialog, 0, 0x10},
    {ui_fill_boneyards_play_dialog_dialog, 1, 0x4c},
    {ui_fill_boneyards_play_dialog_dialog, 2, 0x98},
    {ui_fill_boneyards_play_dialog_dialog, 162, 0x13},
    {ui_fill_boneyards_play_dialog_dialog, 164, 0x38},
    {ui_fill_boneyards_play_dialog_dialog, 166, 0x12},
    {ui_fill_boneyards_play_dialog_dialog, 168, 0x38},
    {ui_fill_boneyards_play_dialog_dialog, 169, 0x10},
    {ui_fill_boneyards_play_dialog_dialog, 170, 0x1a},
    {ui_fill_boneyards_play_dialog_dialog, 171, 0xf8},
    {ui_fill_boneyards_play_dialog_dialog, 177, 0x10},
    {ui_fill_boneyards_play_dialog_dialog, 178, 0xfb},
    {ui_fill_boneyards_play_dialog_dialog, 179, 0x8c},
    {ui_fill_boneyards_play_dialog_dialog, 261, 0x10},
    {ui_fill_boneyards_play_dialog_dialog, 262, 0xcc},
    {ui_fill_boneyards_play_dialog_dialog, 263, 0xba},
    {ui_fill_boneyards_play_dialog_group, 23, 0x01},
    {ui_fill_boneyards_play_dialog_dialog, 0, 0x10},
    {ui_fill_boneyards_play_dialog_dialog, 1, 0x4c},
    {ui_fill_boneyards_play_dialog_dialog, 2, 0x98},
    {ui_fill_boneyards_play_dialog_dialog, 162, 0x13},
    {ui_fill_boneyards_play_dialog_dialog, 164, 0x38},
    {ui_fill_boneyards_play_dialog_dialog, 166, 0x12},
    {ui_fill_boneyards_play_dialog_dialog, 168, 0x38},
    {ui_fill_boneyards_play_dialog_dialog, 169, 0x10},
    {ui_fill_boneyards_play_dialog_dialog, 170, 0x1a},
    {ui_fill_boneyards_play_dialog_dialog, 171, 0xf8},
    {ui_fill_boneyards_play_dialog_dialog, 177, 0x10},
    {ui_fill_boneyards_play_dialog_dialog, 178, 0xfb},
    {ui_fill_boneyards_play_dialog_dialog, 179, 0x8c},
    {ui_fill_boneyards_play_dialog_dialog, 261, 0x10},
    {ui_fill_boneyards_play_dialog_dialog, 262, 0xcc},
    {ui_fill_boneyards_play_dialog_dialog, 263, 0xba},
    {ui_fill_boneyards_play_dialog_group, 23, 0x01},
    {ui_fill_boneyards_play_dialog_dialog, 0, 0x10},
    {ui_fill_boneyards_play_dialog_dialog, 1, 0x4c},
    {ui_fill_boneyards_play_dialog_dialog, 2, 0x98},
    {ui_fill_boneyards_play_dialog_dialog, 162, 0x13},
    {ui_fill_boneyards_play_dialog_dialog, 164, 0x38},
    {ui_fill_boneyards_play_dialog_dialog, 166, 0x12},
    {ui_fill_boneyards_play_dialog_dialog, 168, 0x38},
    {ui_fill_boneyards_play_dialog_dialog, 169, 0x10},
    {ui_fill_boneyards_play_dialog_dialog, 170, 0x1a},
    {ui_fill_boneyards_play_dialog_dialog, 171, 0xf8},
    {ui_fill_boneyards_play_dialog_dialog, 177, 0x10},
    {ui_fill_boneyards_play_dialog_dialog, 178, 0xfb},
    {ui_fill_boneyards_play_dialog_dialog, 179, 0x8c},
    {ui_fill_boneyards_play_dialog_dialog, 261, 0x10},
    {ui_fill_boneyards_play_dialog_dialog, 262, 0xcc},
    {ui_fill_boneyards_play_dialog_dialog, 263, 0xba},
    {ui_fill_boneyards_play_dialog_group, 23, 0x01},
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

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UiFillBoneyardsPlayDialogCall {
    UiFillBoneyardsPlayDialogCalled called{};
    uint8_t argument_count{};
    UiFillBoneyardsPlayDialogRef arguments[6]{};
    UiFillBoneyardsPlayDialogRef result{};
};

inline constexpr UiFillBoneyardsPlayDialogCall ui_fill_boneyards_play_dialog_calls[] = {
    {ui_fill_boneyards_play_dialog_calls_bind,
     5,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_init_list,
     3,
     {{ui_fill_boneyards_play_dialog_dialog, 169},
      {ui_fill_boneyards_play_dialog_dialog, 181},
      {-1, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_init_group,
     2,
     {{ui_fill_boneyards_play_dialog_dialog, 181}, {-1, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_tag, 2, {{-1, 92}, {-1, 3}}, {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_find_control,
     3,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-3, 0}, {-3, 0}},
     {ui_fill_boneyards_play_dialog_edit, 0}},
    {ui_fill_boneyards_play_dialog_calls_find_control,
     3,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-3, 0}, {-3, 0}},
     {ui_fill_boneyards_play_dialog_list, 0}},
    {ui_fill_boneyards_play_dialog_calls_find_control,
     3,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-3, 0}, {-3, 0}},
     {ui_fill_boneyards_play_dialog_group, 0}},
    {ui_fill_boneyards_play_dialog_calls_place,
     2,
     {{ui_fill_boneyards_play_dialog_dialog, 177}, {ui_fill_boneyards_play_dialog_group, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_list_ready,
     1,
     {{ui_fill_boneyards_play_dialog_list, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_set_flag,
     2,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-1, 1}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_size_a,
     5,
     {{ui_fill_boneyards_play_dialog_list, 0}, {-1, 190}, {-1, 175}, {-1, 90}, {-1, 100}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_size_b,
     5,
     {{ui_fill_boneyards_play_dialog_list, 0}, {-1, 190}, {-1, 175}, {-1, 90}, {-1, 100}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_use_table,
     2,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-3, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_plain,
     1,
     {{ui_fill_boneyards_play_dialog_dialog, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_needs_update, 0, {}, {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_copy_key,
     4,
     {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 8}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_registry_probe, 1, {{-2, 0}}, {-1, 1}},
    {ui_fill_boneyards_play_dialog_calls_bind,
     5,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_init_list,
     3,
     {{ui_fill_boneyards_play_dialog_dialog, 169},
      {ui_fill_boneyards_play_dialog_dialog, 181},
      {-1, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_init_group,
     2,
     {{ui_fill_boneyards_play_dialog_dialog, 181}, {-1, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_tag, 2, {{-1, 92}, {-1, 3}}, {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_find_control,
     3,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-3, 0}, {-3, 0}},
     {ui_fill_boneyards_play_dialog_edit, 0}},
    {ui_fill_boneyards_play_dialog_calls_find_control,
     3,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-3, 0}, {-3, 0}},
     {ui_fill_boneyards_play_dialog_list, 0}},
    {ui_fill_boneyards_play_dialog_calls_find_control,
     3,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-3, 0}, {-3, 0}},
     {ui_fill_boneyards_play_dialog_group, 0}},
    {ui_fill_boneyards_play_dialog_calls_place,
     2,
     {{ui_fill_boneyards_play_dialog_dialog, 177}, {ui_fill_boneyards_play_dialog_group, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_list_ready,
     1,
     {{ui_fill_boneyards_play_dialog_list, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_set_flag,
     2,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-1, 1}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_size_a,
     5,
     {{ui_fill_boneyards_play_dialog_list, 0}, {-1, 190}, {-1, 175}, {-1, 90}, {-1, 100}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_size_b,
     5,
     {{ui_fill_boneyards_play_dialog_list, 0}, {-1, 190}, {-1, 175}, {-1, 90}, {-1, 100}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_use_table,
     2,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-3, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_set_flag,
     2,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-1, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_arm,
     1,
     {{ui_fill_boneyards_play_dialog_dialog, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_read_pref, 0, {}, {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_apply_pref, 1, {{-3, 0}}, {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_allocate,
     1,
     {{-1, 177}},
     {ui_fill_boneyards_play_dialog_panel, 0}},
    {ui_fill_boneyards_play_dialog_calls_build_panel,
     1,
     {{ui_fill_boneyards_play_dialog_panel, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_needs_update, 0, {}, {-1, 1}},
    {ui_fill_boneyards_play_dialog_calls_allocate,
     1,
     {{-1, 135}},
     {ui_fill_boneyards_play_dialog_message, 0}},
    {ui_fill_boneyards_play_dialog_calls_show,
     6,
     {{ui_fill_boneyards_play_dialog_message, 0}, {-3, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_copy_key,
     4,
     {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 8}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_registry_probe, 1, {{-2, 0}}, {-1, 1}},
    {ui_fill_boneyards_play_dialog_calls_bind,
     5,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_init_list,
     3,
     {{ui_fill_boneyards_play_dialog_dialog, 169},
      {ui_fill_boneyards_play_dialog_dialog, 181},
      {-1, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_init_group,
     2,
     {{ui_fill_boneyards_play_dialog_dialog, 181}, {-1, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_tag, 2, {{-1, 92}, {-1, 3}}, {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_find_control,
     3,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-3, 0}, {-3, 0}},
     {ui_fill_boneyards_play_dialog_edit, 0}},
    {ui_fill_boneyards_play_dialog_calls_find_control,
     3,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-3, 0}, {-3, 0}},
     {ui_fill_boneyards_play_dialog_list, 0}},
    {ui_fill_boneyards_play_dialog_calls_find_control,
     3,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-3, 0}, {-3, 0}},
     {ui_fill_boneyards_play_dialog_group, 0}},
    {ui_fill_boneyards_play_dialog_calls_place,
     2,
     {{ui_fill_boneyards_play_dialog_dialog, 177}, {ui_fill_boneyards_play_dialog_group, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_list_ready,
     1,
     {{ui_fill_boneyards_play_dialog_list, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_set_flag,
     2,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-1, 1}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_size_a,
     5,
     {{ui_fill_boneyards_play_dialog_list, 0}, {-1, 190}, {-1, 175}, {-1, 90}, {-1, 100}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_size_b,
     5,
     {{ui_fill_boneyards_play_dialog_list, 0}, {-1, 190}, {-1, 175}, {-1, 90}, {-1, 100}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_use_table,
     2,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-3, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_set_flag,
     2,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-1, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_plain,
     1,
     {{ui_fill_boneyards_play_dialog_dialog, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_allocate,
     1,
     {{-1, 135}},
     {ui_fill_boneyards_play_dialog_message, 0}},
    {ui_fill_boneyards_play_dialog_calls_show,
     6,
     {{ui_fill_boneyards_play_dialog_message, 0}, {-3, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_copy_key,
     4,
     {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 8}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_registry_probe, 1, {{-2, 0}}, {-1, 1}},
    {ui_fill_boneyards_play_dialog_calls_bind,
     5,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_init_list,
     3,
     {{ui_fill_boneyards_play_dialog_dialog, 169},
      {ui_fill_boneyards_play_dialog_dialog, 181},
      {-1, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_init_group,
     2,
     {{ui_fill_boneyards_play_dialog_dialog, 181}, {-1, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_tag, 2, {{-1, 92}, {-1, 3}}, {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_find_control,
     3,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-3, 0}, {-3, 0}},
     {ui_fill_boneyards_play_dialog_edit, 0}},
    {ui_fill_boneyards_play_dialog_calls_find_control,
     3,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-3, 0}, {-3, 0}},
     {ui_fill_boneyards_play_dialog_list, 0}},
    {ui_fill_boneyards_play_dialog_calls_find_control,
     3,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-3, 0}, {-3, 0}},
     {ui_fill_boneyards_play_dialog_group, 0}},
    {ui_fill_boneyards_play_dialog_calls_place,
     2,
     {{ui_fill_boneyards_play_dialog_dialog, 177}, {ui_fill_boneyards_play_dialog_group, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_list_ready,
     1,
     {{ui_fill_boneyards_play_dialog_list, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_set_flag,
     2,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-1, 1}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_size_a,
     5,
     {{ui_fill_boneyards_play_dialog_list, 0}, {-1, 190}, {-1, 175}, {-1, 90}, {-1, 100}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_size_b,
     5,
     {{ui_fill_boneyards_play_dialog_list, 0}, {-1, 190}, {-1, 175}, {-1, 90}, {-1, 100}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_use_table,
     2,
     {{ui_fill_boneyards_play_dialog_dialog, 0}, {-3, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_plain,
     1,
     {{ui_fill_boneyards_play_dialog_dialog, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_needs_update, 0, {}, {-1, 1}},
    {ui_fill_boneyards_play_dialog_calls_allocate,
     1,
     {{-1, 135}},
     {ui_fill_boneyards_play_dialog_message, 0}},
    {ui_fill_boneyards_play_dialog_calls_show,
     6,
     {{ui_fill_boneyards_play_dialog_message, 0}, {-3, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_copy_key,
     4,
     {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 8}},
     {-1, 0}},
    {ui_fill_boneyards_play_dialog_calls_registry_probe, 1, {{-2, 0}}, {-1, 1}},
};
// End of reference cases pmxrtzryqn.

// Reference cases, generated: set svwvjkwszh, 2 cases. Do not edit by hand.
enum SelectGameDestroyBuffer : int8_t {
    select_game_destroy_dialog,
    select_game_destroy_block,
    select_game_destroy_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectGameDestroyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectGameDestroyCase {
    const char* name{};
    SelectGameDestroyRef self{};
    SelectGameDestroyRef dialog_extra{};
    SelectGameDestroyRef dialog_vt{};
    uint32_t methods_adj{};
    /// Index into select_game_destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into select_game_destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SelectGameDestroyCase select_game_destroy_cases[] = {
    {"no extra",
     {select_game_destroy_dialog, 0},
     {-1, 0},
     {select_game_destroy_methods, 0},
     0u,
     0,
     10,
     0,
     3},
    {"extra block",
     {select_game_destroy_dialog, 0},
     {select_game_destroy_block, 0},
     {select_game_destroy_methods, 0},
     0u,
     10,
     10,
     3,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SelectGameDestroyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SelectGameDestroyChange select_game_destroy_changes[] = {
    {select_game_destroy_dialog, 0, 0x10},   {select_game_destroy_dialog, 1, 0x4c},
    {select_game_destroy_dialog, 2, 0x98},   {select_game_destroy_dialog, 169, 0x10},
    {select_game_destroy_dialog, 170, 0xcc}, {select_game_destroy_dialog, 171, 0xba},
    {select_game_destroy_dialog, 172, 0x00}, {select_game_destroy_dialog, 261, 0x10},
    {select_game_destroy_dialog, 262, 0xa6}, {select_game_destroy_dialog, 263, 0xe0},
    {select_game_destroy_dialog, 0, 0x10},   {select_game_destroy_dialog, 1, 0x4c},
    {select_game_destroy_dialog, 2, 0x98},   {select_game_destroy_dialog, 169, 0x10},
    {select_game_destroy_dialog, 170, 0xcc}, {select_game_destroy_dialog, 171, 0xba},
    {select_game_destroy_dialog, 172, 0x00}, {select_game_destroy_dialog, 261, 0x10},
    {select_game_destroy_dialog, 262, 0xa6}, {select_game_destroy_dialog, 263, 0xe0},
};

enum SelectGameDestroyCalled : uint8_t {
    select_game_destroy_calls_drop_extra,
    select_game_destroy_calls_release_base,
    select_game_destroy_calls_release_sub,
    select_game_destroy_calls_release_dialog
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectGameDestroyCall {
    SelectGameDestroyCalled called{};
    uint8_t argument_count{};
    SelectGameDestroyRef arguments[1]{};
    SelectGameDestroyRef result{};
};

inline constexpr SelectGameDestroyCall select_game_destroy_calls[] = {
    {select_game_destroy_calls_release_base, 1, {{select_game_destroy_dialog, 261}}, {-1, 0}},
    {select_game_destroy_calls_release_sub, 1, {{select_game_destroy_dialog, 261}}, {-1, 0}},
    {select_game_destroy_calls_release_dialog, 1, {{select_game_destroy_dialog, 0}}, {-1, 0}},
    {select_game_destroy_calls_drop_extra, 1, {{select_game_destroy_block, 0}}, {-1, 0}},
    {select_game_destroy_calls_release_base, 1, {{select_game_destroy_dialog, 261}}, {-1, 0}},
    {select_game_destroy_calls_release_sub, 1, {{select_game_destroy_dialog, 261}}, {-1, 0}},
    {select_game_destroy_calls_release_dialog, 1, {{select_game_destroy_dialog, 0}}, {-1, 0}},
};
// End of reference cases svwvjkwszh.

// Reference cases, generated: set mqzthrzxpg, 3 cases. Do not edit by hand.
enum UiOpenSelectGameBuffer : int8_t { ui_open_select_game_found, ui_open_select_game_opened };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UiOpenSelectGameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UiOpenSelectGameCase {
    const char* name{};
    int32_t reason{};
    /// Index into ui_open_select_game_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ui_open_select_game_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr UiOpenSelectGameCase ui_open_select_game_cases[] = {
    {"other reason", 0, 0, 0, 0, 1},
    {"reason 4 opens", 4, 0, 1, 1, 3},
    {"reason 4 nothing", 4, 1, 0, 4, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UiOpenSelectGameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr UiOpenSelectGameChange ui_open_select_game_changes[] = {
    {ui_open_select_game_found, 23, 0x01},
};

enum UiOpenSelectGameCalled : uint8_t {
    ui_open_select_game_calls_find_dialog,
    ui_open_select_game_calls_allocate,
    ui_open_select_game_calls_construct
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UiOpenSelectGameCall {
    UiOpenSelectGameCalled called{};
    uint8_t argument_count{};
    UiOpenSelectGameRef arguments[2]{};
    UiOpenSelectGameRef result{};
};

inline constexpr UiOpenSelectGameCall ui_open_select_game_calls[] = {
    {ui_open_select_game_calls_find_dialog, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {ui_open_select_game_calls_find_dialog, 2, {{-3, 0}, {-3, 0}}, {ui_open_select_game_found, 0}},
    {ui_open_select_game_calls_allocate, 1, {{-1, 401}}, {ui_open_select_game_opened, 0}},
    {ui_open_select_game_calls_construct, 2, {{ui_open_select_game_opened, 0}, {-1, 0}}, {-1, 0}},
    {ui_open_select_game_calls_find_dialog, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {ui_open_select_game_calls_allocate, 1, {{-1, 401}}, {-1, 0}},
};
// End of reference cases mqzthrzxpg.

// Reference cases, generated: set ynypjzxzjh, 4 cases. Do not edit by hand.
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

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HostGameHandleHostFormRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HostGameHandleHostFormCase {
    const char* name{};
    HostGameHandleHostFormRef self{};
    HostGameHandleHostFormRef click{};
    HostGameHandleHostFormRef dialog_edit_player{};
    HostGameHandleHostFormRef dialog_edit_game{};
    HostGameHandleHostFormRef event_widget{};
    uint8_t text_share{};
    /// Index into host_game_handle_host_form_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into host_game_handle_host_form_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HostGameHandleHostFormCase host_game_handle_host_form_cases[] = {
    {"cancel",
     {host_game_handle_host_form_dialog, 0},
     {host_game_handle_host_form_event, 0},
     {host_game_handle_host_form_player, 0},
     {host_game_handle_host_form_game, 0},
     {host_game_handle_host_form_widget, 0},
     0u,
     0,
     1,
     0,
     2},
    {"neither button",
     {host_game_handle_host_form_dialog, 0},
     {host_game_handle_host_form_event, 0},
     {host_game_handle_host_form_player, 0},
     {host_game_handle_host_form_game, 0},
     {host_game_handle_host_form_widget, 0},
     0u,
     1,
     0,
     2,
     2},
    {"empty player",
     {host_game_handle_host_form_dialog, 0},
     {host_game_handle_host_form_event, 0},
     {host_game_handle_host_form_player, 0},
     {host_game_handle_host_form_game, 0},
     {host_game_handle_host_form_widget, 0},
     0u,
     1,
     0,
     4,
     7},
    {"both names filled",
     {host_game_handle_host_form_dialog, 0},
     {host_game_handle_host_form_event, 0},
     {host_game_handle_host_form_player, 0},
     {host_game_handle_host_form_game, 0},
     {host_game_handle_host_form_widget, 0},
     4u,
     1,
     2,
     11,
     7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HostGameHandleHostFormChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HostGameHandleHostFormChange host_game_handle_host_form_changes[] = {
    {host_game_handle_host_form_dialog, 23, 0x01},
    {host_game_handle_host_form_found, 23, 0x01},
    {host_game_handle_host_form_text, 0, 0x02},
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

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HostGameHandleHostFormCall {
    HostGameHandleHostFormCalled called{};
    uint8_t argument_count{};
    HostGameHandleHostFormRef arguments[4]{};
    HostGameHandleHostFormRef result{};
};

inline constexpr HostGameHandleHostFormCall host_game_handle_host_form_calls[] = {
    {host_game_handle_host_form_calls_named,
     2,
     {{host_game_handle_host_form_widget, 0}, {-3, 0}},
     {-1, 0}},
    {host_game_handle_host_form_calls_named,
     2,
     {{host_game_handle_host_form_widget, 0}, {-3, 0}},
     {-1, 1}},
    {host_game_handle_host_form_calls_named,
     2,
     {{host_game_handle_host_form_widget, 0}, {-3, 0}},
     {-1, 0}},
    {host_game_handle_host_form_calls_named,
     2,
     {{host_game_handle_host_form_widget, 0}, {-3, 0}},
     {-1, 0}},
    {host_game_handle_host_form_calls_named,
     2,
     {{host_game_handle_host_form_widget, 0}, {-3, 0}},
     {-1, 1}},
    {host_game_handle_host_form_calls_copy_text,
     4,
     {{-2, 0}, {host_game_handle_host_form_player, 121}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {host_game_handle_host_form_calls_find_control,
     3,
     {{host_game_handle_host_form_dialog, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
    {host_game_handle_host_form_calls_focus, 1, {{-1, 0}}, {-1, 0}},
    {host_game_handle_host_form_calls_allocate,
     1,
     {{-1, 171}},
     {host_game_handle_host_form_message, 0}},
    {host_game_handle_host_form_calls_lookup_line, 1, {{-3, 0}}, {-1, 0}},
    {host_game_handle_host_form_calls_show_line,
     4,
     {{host_game_handle_host_form_message, 0}, {-1, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {host_game_handle_host_form_calls_named,
     2,
     {{host_game_handle_host_form_widget, 0}, {-3, 0}},
     {-1, 1}},
    {host_game_handle_host_form_calls_copy_text,
     4,
     {{-2, 0}, {host_game_handle_host_form_player, 121}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {host_game_handle_host_form_calls_copy_text,
     4,
     {{-2, 0}, {host_game_handle_host_form_game, 121}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {host_game_handle_host_form_calls_open_battle,
     1,
     {{host_game_handle_host_form_dialog, 0}},
     {-1, 0}},
    {host_game_handle_host_form_calls_after_open,
     2,
     {{host_game_handle_host_form_dialog, 0}, {-1, 0}},
     {-1, 0}},
    {host_game_handle_host_form_calls_find_dialog,
     2,
     {{-3, 0}, {-3, 0}},
     {host_game_handle_host_form_found, 0}},
    {host_game_handle_host_form_calls_leave, 0, {}, {-1, 0}},
};
// End of reference cases ynypjzxzjh.

// Reference cases, generated: set tpyzztxnxx, 3 cases. Do not edit by hand.
enum UiOpenBattleMenuBuffer : int8_t {
    ui_open_battle_menu_dialog,
    ui_open_battle_menu_edit_a,
    ui_open_battle_menu_edit_b,
    ui_open_battle_menu_edit_c,
    ui_open_battle_menu_side,
    ui_open_battle_menu_battle,
    ui_open_battle_menu_text
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UiOpenBattleMenuRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UiOpenBattleMenuCase {
    const char* name{};
    UiOpenBattleMenuRef self{};
    UiOpenBattleMenuRef dialog_edit_a{};
    UiOpenBattleMenuRef dialog_edit_b{};
    UiOpenBattleMenuRef dialog_edit_c{};
    UiOpenBattleMenuRef dialog_side{};
    uint32_t side_kind{};
    uint8_t text_share{};
    /// Index into ui_open_battle_menu_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ui_open_battle_menu_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr UiOpenBattleMenuCase ui_open_battle_menu_cases[] = {
    {"empty not crusade",
     {ui_open_battle_menu_dialog, 0},
     {ui_open_battle_menu_edit_a, 0},
     {ui_open_battle_menu_edit_b, 0},
     {ui_open_battle_menu_edit_c, 0},
     {-1, 0},
     0u,
     0u,
     0,
     1,
     0,
     7},
    {"filled crusade",
     {ui_open_battle_menu_dialog, 0},
     {ui_open_battle_menu_edit_a, 0},
     {ui_open_battle_menu_edit_b, 0},
     {ui_open_battle_menu_edit_c, 0},
     {ui_open_battle_menu_side, 0},
     4u,
     5u,
     1,
     2,
     7,
     7},
    {"crusade off kind and no allocation",
     {ui_open_battle_menu_dialog, 0},
     {ui_open_battle_menu_edit_a, 0},
     {ui_open_battle_menu_edit_b, 0},
     {ui_open_battle_menu_edit_c, 0},
     {ui_open_battle_menu_side, 0},
     1u,
     0u,
     3,
     1,
     14,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UiOpenBattleMenuChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr UiOpenBattleMenuChange ui_open_battle_menu_changes[] = {
    {ui_open_battle_menu_dialog, 23, 0x01},
    {ui_open_battle_menu_dialog, 23, 0x01},
    {ui_open_battle_menu_text, 0, 0x02},
    {ui_open_battle_menu_dialog, 23, 0x01},
};

enum UiOpenBattleMenuCalled : uint8_t {
    ui_open_battle_menu_calls_crusade,
    ui_open_battle_menu_calls_copy_text,
    ui_open_battle_menu_calls_publish,
    ui_open_battle_menu_calls_allocate,
    ui_open_battle_menu_calls_construct,
    ui_open_battle_menu_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UiOpenBattleMenuCall {
    UiOpenBattleMenuCalled called{};
    uint8_t argument_count{};
    UiOpenBattleMenuRef arguments[4]{};
    UiOpenBattleMenuRef result{};
};

inline constexpr UiOpenBattleMenuCall ui_open_battle_menu_calls[] = {
    {ui_open_battle_menu_calls_crusade, 0, {}, {-1, 0}},
    {ui_open_battle_menu_calls_copy_text,
     4,
     {{-2, 0}, {ui_open_battle_menu_edit_a, 121}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {ui_open_battle_menu_calls_copy_text,
     4,
     {{-2, 0}, {ui_open_battle_menu_edit_b, 121}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {ui_open_battle_menu_calls_copy_text,
     4,
     {{-2, 0}, {ui_open_battle_menu_edit_c, 121}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {ui_open_battle_menu_calls_publish, 4, {{-3, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {ui_open_battle_menu_calls_allocate, 1, {{-1, 436}}, {ui_open_battle_menu_battle, 0}},
    {ui_open_battle_menu_calls_construct,
     3,
     {{ui_open_battle_menu_battle, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {ui_open_battle_menu_calls_crusade, 0, {}, {-1, 1}},
    {ui_open_battle_menu_calls_copy_text,
     4,
     {{-2, 0}, {ui_open_battle_menu_edit_a, 121}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {ui_open_battle_menu_calls_copy_text,
     4,
     {{-2, 0}, {ui_open_battle_menu_edit_b, 121}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {ui_open_battle_menu_calls_copy_text,
     4,
     {{-2, 0}, {ui_open_battle_menu_edit_c, 121}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {ui_open_battle_menu_calls_publish,
     4,
     {{ui_open_battle_menu_text, 1},
      {ui_open_battle_menu_text, 1},
      {ui_open_battle_menu_text, 1},
      {-1, 1}},
     {-1, 0}},
    {ui_open_battle_menu_calls_allocate, 1, {{-1, 436}}, {ui_open_battle_menu_battle, 0}},
    {ui_open_battle_menu_calls_construct,
     3,
     {{ui_open_battle_menu_battle, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {ui_open_battle_menu_calls_crusade, 0, {}, {-1, 1}},
    {ui_open_battle_menu_calls_copy_text,
     4,
     {{-2, 0}, {ui_open_battle_menu_edit_a, 121}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {ui_open_battle_menu_calls_copy_text,
     4,
     {{-2, 0}, {ui_open_battle_menu_edit_b, 121}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {ui_open_battle_menu_calls_copy_text,
     4,
     {{-2, 0}, {ui_open_battle_menu_edit_c, 121}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {ui_open_battle_menu_calls_publish, 4, {{-3, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {ui_open_battle_menu_calls_allocate, 1, {{-1, 436}}, {-1, 0}},
};
// End of reference cases tpyzztxnxx.

// Reference cases, generated: set kzykjhnqpn, 3 cases. Do not edit by hand.
enum UiDestroyBattleMenuBuffer : int8_t {
    ui_destroy_battle_menu_session,
    ui_destroy_battle_menu_panel,
    ui_destroy_battle_menu_methods,
    ui_destroy_battle_menu_play,
    ui_destroy_battle_menu_battle
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UiDestroyBattleMenuRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UiDestroyBattleMenuCase {
    const char* name{};
    uint32_t unused{};
    uint32_t session_mode{};
    uint8_t session_mark{};
    uint8_t session_seat{};
    uint32_t session_extra{};
    UiDestroyBattleMenuRef panel_vt{};
    uint32_t methods_slot0{};
    /// Index into ui_destroy_battle_menu_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ui_destroy_battle_menu_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr UiDestroyBattleMenuCase ui_destroy_battle_menu_cases[] = {
    {"mode not 2 opens play", 0u, 0u, 1u, 0u, 1u, {-1, 0}, 0u, 0, 0, 0, 7},
    {"mode 2 with panel",
     0u,
     2u,
     1u,
     3u,
     1u,
     {ui_destroy_battle_menu_methods, 0},
     13293840u,
     0,
     1,
     7,
     11},
    {"mode 2 allocation fails", 0u, 2u, 1u, 0u, 1u, {-1, 0}, 0u, 1, 1, 18, 8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UiDestroyBattleMenuChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr UiDestroyBattleMenuChange ui_destroy_battle_menu_changes[] = {
    {ui_destroy_battle_menu_session, 61, 0x00},
    {ui_destroy_battle_menu_session, 61, 0x00},
};

enum UiDestroyBattleMenuCalled : uint8_t {
    ui_destroy_battle_menu_calls_begin,
    ui_destroy_battle_menu_calls_hide,
    ui_destroy_battle_menu_calls_show,
    ui_destroy_battle_menu_calls_find_dialog,
    ui_destroy_battle_menu_calls_prepare,
    ui_destroy_battle_menu_calls_slot0,
    ui_destroy_battle_menu_calls_note,
    ui_destroy_battle_menu_calls_apply,
    ui_destroy_battle_menu_calls_allocate,
    ui_destroy_battle_menu_calls_build_battle,
    ui_destroy_battle_menu_calls_open_play
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UiDestroyBattleMenuCall {
    UiDestroyBattleMenuCalled called{};
    uint8_t argument_count{};
    UiDestroyBattleMenuRef arguments[3]{};
    UiDestroyBattleMenuRef result{};
};

inline constexpr UiDestroyBattleMenuCall ui_destroy_battle_menu_calls[] = {
    {ui_destroy_battle_menu_calls_begin, 0, {}, {-1, 0}},
    {ui_destroy_battle_menu_calls_hide, 1, {{-1, 0}}, {-1, 0}},
    {ui_destroy_battle_menu_calls_find_dialog, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {ui_destroy_battle_menu_calls_allocate, 1, {{-1, 333}}, {ui_destroy_battle_menu_play, 0}},
    {ui_destroy_battle_menu_calls_open_play, 1, {{ui_destroy_battle_menu_play, 0}}, {-1, 0}},
    {ui_destroy_battle_menu_calls_begin, 0, {}, {-1, 0}},
    {ui_destroy_battle_menu_calls_show, 1, {{-1, 0}}, {-1, 0}},
    {ui_destroy_battle_menu_calls_begin, 0, {}, {-1, 0}},
    {ui_destroy_battle_menu_calls_hide, 1, {{-1, 0}}, {-1, 0}},
    {ui_destroy_battle_menu_calls_find_dialog,
     2,
     {{-3, 0}, {-3, 0}},
     {ui_destroy_battle_menu_panel, 0}},
    {ui_destroy_battle_menu_calls_prepare, 1, {{ui_destroy_battle_menu_panel, 0}}, {-1, 0}},
    {ui_destroy_battle_menu_calls_slot0, 2, {{ui_destroy_battle_menu_panel, 0}, {-1, 1}}, {-1, 0}},
    {ui_destroy_battle_menu_calls_note, 1, {{ui_destroy_battle_menu_session, 0}}, {-1, 0}},
    {ui_destroy_battle_menu_calls_apply, 2, {{-1, 1}, {-2, 0}}, {-1, 0}},
    {ui_destroy_battle_menu_calls_allocate, 1, {{-1, 537}}, {ui_destroy_battle_menu_battle, 0}},
    {ui_destroy_battle_menu_calls_build_battle,
     3,
     {{ui_destroy_battle_menu_battle, 0}, {ui_destroy_battle_menu_session, 3}, {-1, 1}},
     {-1, 0}},
    {ui_destroy_battle_menu_calls_begin, 0, {}, {-1, 0}},
    {ui_destroy_battle_menu_calls_show, 1, {{-1, 0}}, {-1, 0}},
    {ui_destroy_battle_menu_calls_begin, 0, {}, {-1, 0}},
    {ui_destroy_battle_menu_calls_hide, 1, {{-1, 0}}, {-1, 0}},
    {ui_destroy_battle_menu_calls_find_dialog, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {ui_destroy_battle_menu_calls_note, 1, {{ui_destroy_battle_menu_session, 0}}, {-1, 0}},
    {ui_destroy_battle_menu_calls_apply, 2, {{-1, 1}, {-2, 0}}, {-1, 0}},
    {ui_destroy_battle_menu_calls_allocate, 1, {{-1, 537}}, {-1, 0}},
    {ui_destroy_battle_menu_calls_begin, 0, {}, {-1, 0}},
    {ui_destroy_battle_menu_calls_show, 1, {{-1, 0}}, {-1, 0}},
};
// End of reference cases kzykjhnqpn.

// Reference cases, generated: set pymwvrkjnk, 3 cases. Do not edit by hand.
enum BattleMenuDestroyBuffer : int8_t {
    battle_menu_destroy_menu,
    battle_menu_destroy_owned,
    battle_menu_destroy_vec_a,
    battle_menu_destroy_vec_b,
    battle_menu_destroy_text_a,
    battle_menu_destroy_text_b,
    battle_menu_destroy_session,
    battle_menu_destroy_holder,
    battle_menu_destroy_options,
    battle_menu_destroy_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BattleMenuDestroyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BattleMenuDestroyCase {
    const char* name{};
    BattleMenuDestroyRef self{};
    uint32_t menu_mode{};
    uint8_t menu_report{};
    uint8_t menu_reported{};
    BattleMenuDestroyRef menu_owned{};
    BattleMenuDestroyRef menu_begin_a{};
    BattleMenuDestroyRef menu_end_a{};
    BattleMenuDestroyRef menu_begin_b{};
    BattleMenuDestroyRef menu_end_b{};
    BattleMenuDestroyRef menu_chars_a{};
    BattleMenuDestroyRef menu_chars_b{};
    uint8_t text_a_share{};
    uint8_t text_b_share{};
    uint32_t session_link{};
    uint32_t session_aux{};
    BattleMenuDestroyRef holder_options{};
    BattleMenuDestroyRef options_vt{};
    uint32_t methods_slot1{};
    bool cleared_written{};
    uint32_t cleared_after{};
    /// Index into battle_menu_destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into battle_menu_destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BattleMenuDestroyCase battle_menu_destroy_cases[] = {
    {"mode 2 quiet",
     {battle_menu_destroy_menu, 0},
     2u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     true,
     0u,
     0,
     6,
     0,
     6},
    {"mode 0 reports and signals",
     {battle_menu_destroy_menu, 0},
     0u,
     1u,
     0u,
     {battle_menu_destroy_owned, 0},
     {battle_menu_destroy_vec_a, 0},
     {battle_menu_destroy_vec_a, 4},
     {battle_menu_destroy_vec_b, 0},
     {battle_menu_destroy_vec_b, 4},
     {battle_menu_destroy_text_a, 1},
     {battle_menu_destroy_text_b, 1},
     2u,
     3u,
     1u,
     2u,
     {battle_menu_destroy_options, 0},
     {battle_menu_destroy_methods, 0},
     11492368u,
     true,
     0u,
     6,
     24,
     6,
     12},
    {"mode 1 frees strings",
     {battle_menu_destroy_menu, 0},
     1u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {battle_menu_destroy_text_a, 1},
     {battle_menu_destroy_text_b, 1},
     0u,
     0u,
     0u,
     0u,
     {battle_menu_destroy_options, 0},
     {battle_menu_destroy_methods, 0},
     11492368u,
     true,
     0u,
     30,
     12,
     18,
     9},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BattleMenuDestroyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BattleMenuDestroyChange battle_menu_destroy_changes[] = {
    {battle_menu_destroy_menu, 0, 0x10},   {battle_menu_destroy_menu, 1, 0xa0},
    {battle_menu_destroy_menu, 2, 0xb9},   {battle_menu_destroy_menu, 376, 0x10},
    {battle_menu_destroy_menu, 377, 0xa6}, {battle_menu_destroy_menu, 378, 0xe0},
    {battle_menu_destroy_menu, 0, 0x10},   {battle_menu_destroy_menu, 1, 0xa0},
    {battle_menu_destroy_menu, 2, 0xb9},   {battle_menu_destroy_menu, 125, 0x00},
    {battle_menu_destroy_menu, 126, 0x00}, {battle_menu_destroy_menu, 128, 0x00},
    {battle_menu_destroy_menu, 141, 0x00}, {battle_menu_destroy_menu, 142, 0x00},
    {battle_menu_destroy_menu, 144, 0x00}, {battle_menu_destroy_menu, 162, 0x00},
    {battle_menu_destroy_menu, 164, 0x00}, {battle_menu_destroy_menu, 165, 0x00},
    {battle_menu_destroy_menu, 166, 0x00}, {battle_menu_destroy_menu, 168, 0x00},
    {battle_menu_destroy_menu, 178, 0x00}, {battle_menu_destroy_menu, 180, 0x00},
    {battle_menu_destroy_menu, 181, 0x00}, {battle_menu_destroy_menu, 182, 0x00},
    {battle_menu_destroy_menu, 184, 0x00}, {battle_menu_destroy_menu, 376, 0x10},
    {battle_menu_destroy_menu, 377, 0xa6}, {battle_menu_destroy_menu, 378, 0xe0},
    {battle_menu_destroy_text_a, 0, 0x01}, {battle_menu_destroy_text_b, 0, 0x02},
    {battle_menu_destroy_menu, 0, 0x10},   {battle_menu_destroy_menu, 1, 0xa0},
    {battle_menu_destroy_menu, 2, 0xb9},   {battle_menu_destroy_menu, 125, 0x00},
    {battle_menu_destroy_menu, 126, 0x00}, {battle_menu_destroy_menu, 128, 0x00},
    {battle_menu_destroy_menu, 141, 0x00}, {battle_menu_destroy_menu, 142, 0x00},
    {battle_menu_destroy_menu, 144, 0x00}, {battle_menu_destroy_menu, 376, 0x10},
    {battle_menu_destroy_menu, 377, 0xa6}, {battle_menu_destroy_menu, 378, 0xe0},
};

enum BattleMenuDestroyCalled : uint8_t {
    battle_menu_destroy_calls_report_link,
    battle_menu_destroy_calls_slot1,
    battle_menu_destroy_calls_free_owned,
    battle_menu_destroy_calls_release,
    battle_menu_destroy_calls_release_base,
    battle_menu_destroy_calls_release_sub,
    battle_menu_destroy_calls_release_tail,
    battle_menu_destroy_calls_element,
    battle_menu_destroy_calls_finish
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BattleMenuDestroyCall {
    BattleMenuDestroyCalled called{};
    uint8_t argument_count{};
    BattleMenuDestroyRef arguments[3]{};
    BattleMenuDestroyRef result{};
};

inline constexpr BattleMenuDestroyCall battle_menu_destroy_calls[] = {
    {battle_menu_destroy_calls_release_base, 1, {{battle_menu_destroy_menu, 376}}, {-1, 0}},
    {battle_menu_destroy_calls_release_sub, 1, {{battle_menu_destroy_menu, 376}}, {-1, 0}},
    {battle_menu_destroy_calls_release_tail, 1, {{battle_menu_destroy_menu, 247}}, {-1, 0}},
    {battle_menu_destroy_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {battle_menu_destroy_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {battle_menu_destroy_calls_finish, 1, {{battle_menu_destroy_menu, 0}}, {-1, 0}},
    {battle_menu_destroy_calls_report_link, 3, {{-1, 1}, {-1, 2}, {-3, 0}}, {-1, 0}},
    {battle_menu_destroy_calls_slot1,
     3,
     {{battle_menu_destroy_options, 0}, {-1, 0}, {-3, 0}},
     {-1, 0}},
    {battle_menu_destroy_calls_free_owned, 1, {{battle_menu_destroy_owned, 0}}, {-1, 0}},
    {battle_menu_destroy_calls_release, 1, {{battle_menu_destroy_owned, 0}}, {-1, 0}},
    {battle_menu_destroy_calls_release_base, 1, {{battle_menu_destroy_menu, 376}}, {-1, 0}},
    {battle_menu_destroy_calls_release_sub, 1, {{battle_menu_destroy_menu, 376}}, {-1, 0}},
    {battle_menu_destroy_calls_release_tail, 1, {{battle_menu_destroy_menu, 247}}, {-1, 0}},
    {battle_menu_destroy_calls_element, 2, {{battle_menu_destroy_vec_a, 0}, {-1, 0}}, {-1, 0}},
    {battle_menu_destroy_calls_release, 1, {{battle_menu_destroy_vec_a, 0}}, {-1, 0}},
    {battle_menu_destroy_calls_element, 2, {{battle_menu_destroy_vec_b, 0}, {-1, 0}}, {-1, 0}},
    {battle_menu_destroy_calls_release, 1, {{battle_menu_destroy_vec_b, 0}}, {-1, 0}},
    {battle_menu_destroy_calls_finish, 1, {{battle_menu_destroy_menu, 0}}, {-1, 0}},
    {battle_menu_destroy_calls_slot1,
     3,
     {{battle_menu_destroy_options, 0}, {-1, 0}, {-3, 0}},
     {-1, 0}},
    {battle_menu_destroy_calls_release_base, 1, {{battle_menu_destroy_menu, 376}}, {-1, 0}},
    {battle_menu_destroy_calls_release_sub, 1, {{battle_menu_destroy_menu, 376}}, {-1, 0}},
    {battle_menu_destroy_calls_release_tail, 1, {{battle_menu_destroy_menu, 247}}, {-1, 0}},
    {battle_menu_destroy_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {battle_menu_destroy_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {battle_menu_destroy_calls_release, 1, {{battle_menu_destroy_text_a, 0}}, {-1, 0}},
    {battle_menu_destroy_calls_release, 1, {{battle_menu_destroy_text_b, 0}}, {-1, 0}},
    {battle_menu_destroy_calls_finish, 1, {{battle_menu_destroy_menu, 0}}, {-1, 0}},
};
// End of reference cases pymwvrkjnk.

// Reference cases, generated: set ggtvznhzmk, 2 cases. Do not edit by hand.
enum ChooseMapMenuDestroyBuffer : int8_t {
    choose_map_menu_destroy_menu,
    choose_map_menu_destroy_label_a,
    choose_map_menu_destroy_label_b,
    choose_map_menu_destroy_vec_a,
    choose_map_menu_destroy_vec_b
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChooseMapMenuDestroyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ChooseMapMenuDestroyCase {
    const char* name{};
    ChooseMapMenuDestroyRef self{};
    ChooseMapMenuDestroyRef menu_name_a{};
    ChooseMapMenuDestroyRef menu_name_b{};
    ChooseMapMenuDestroyRef menu_begin_a{};
    ChooseMapMenuDestroyRef menu_end_a{};
    ChooseMapMenuDestroyRef menu_cap_a{};
    ChooseMapMenuDestroyRef menu_begin_b{};
    ChooseMapMenuDestroyRef menu_end_b{};
    ChooseMapMenuDestroyRef menu_cap_b{};
    /// Index into choose_map_menu_destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into choose_map_menu_destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ChooseMapMenuDestroyCase choose_map_menu_destroy_cases[] = {
    {"empty",
     {choose_map_menu_destroy_menu, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     6,
     0,
     7},
    {"one each",
     {choose_map_menu_destroy_menu, 0},
     {choose_map_menu_destroy_label_a, 0},
     {choose_map_menu_destroy_label_b, 0},
     {choose_map_menu_destroy_vec_a, 0},
     {choose_map_menu_destroy_vec_a, 4},
     {-1, 939529224},
     {choose_map_menu_destroy_vec_b, 0},
     {choose_map_menu_destroy_vec_b, 4},
     {-1, 939529480},
     6,
     22,
     7,
     9},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ChooseMapMenuDestroyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ChooseMapMenuDestroyChange choose_map_menu_destroy_changes[] = {
    {choose_map_menu_destroy_menu, 0, 0x10},   {choose_map_menu_destroy_menu, 1, 0x9b},
    {choose_map_menu_destroy_menu, 2, 0xfb},   {choose_map_menu_destroy_menu, 253, 0x10},
    {choose_map_menu_destroy_menu, 254, 0xa6}, {choose_map_menu_destroy_menu, 255, 0xe0},
    {choose_map_menu_destroy_menu, 0, 0x10},   {choose_map_menu_destroy_menu, 1, 0x9b},
    {choose_map_menu_destroy_menu, 2, 0xfb},   {choose_map_menu_destroy_menu, 253, 0x10},
    {choose_map_menu_destroy_menu, 254, 0xa6}, {choose_map_menu_destroy_menu, 255, 0xe0},
    {choose_map_menu_destroy_menu, 319, 0x00}, {choose_map_menu_destroy_menu, 321, 0x00},
    {choose_map_menu_destroy_menu, 322, 0x00}, {choose_map_menu_destroy_menu, 323, 0x00},
    {choose_map_menu_destroy_menu, 325, 0x00}, {choose_map_menu_destroy_menu, 326, 0x00},
    {choose_map_menu_destroy_menu, 327, 0x00}, {choose_map_menu_destroy_menu, 329, 0x00},
    {choose_map_menu_destroy_menu, 335, 0x00}, {choose_map_menu_destroy_menu, 337, 0x00},
    {choose_map_menu_destroy_menu, 338, 0x00}, {choose_map_menu_destroy_menu, 339, 0x00},
    {choose_map_menu_destroy_menu, 341, 0x00}, {choose_map_menu_destroy_menu, 342, 0x00},
    {choose_map_menu_destroy_menu, 343, 0x00}, {choose_map_menu_destroy_menu, 345, 0x00},
};

enum ChooseMapMenuDestroyCalled : uint8_t {
    choose_map_menu_destroy_calls_release,
    choose_map_menu_destroy_calls_element,
    choose_map_menu_destroy_calls_release_base,
    choose_map_menu_destroy_calls_release_sub,
    choose_map_menu_destroy_calls_release_dialog
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ChooseMapMenuDestroyCall {
    ChooseMapMenuDestroyCalled called{};
    uint8_t argument_count{};
    ChooseMapMenuDestroyRef arguments[1]{};
    ChooseMapMenuDestroyRef result{};
};

inline constexpr ChooseMapMenuDestroyCall choose_map_menu_destroy_calls[] = {
    {choose_map_menu_destroy_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {choose_map_menu_destroy_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {choose_map_menu_destroy_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {choose_map_menu_destroy_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {choose_map_menu_destroy_calls_release_base, 1, {{choose_map_menu_destroy_menu, 253}}, {-1, 0}},
    {choose_map_menu_destroy_calls_release_sub, 1, {{choose_map_menu_destroy_menu, 253}}, {-1, 0}},
    {choose_map_menu_destroy_calls_release_dialog, 1, {{choose_map_menu_destroy_menu, 0}}, {-1, 0}},
    {choose_map_menu_destroy_calls_release, 1, {{choose_map_menu_destroy_label_a, 0}}, {-1, 0}},
    {choose_map_menu_destroy_calls_release, 1, {{choose_map_menu_destroy_label_b, 0}}, {-1, 0}},
    {choose_map_menu_destroy_calls_element, 1, {{choose_map_menu_destroy_vec_a, 0}}, {-1, 0}},
    {choose_map_menu_destroy_calls_release, 1, {{choose_map_menu_destroy_vec_a, 0}}, {-1, 0}},
    {choose_map_menu_destroy_calls_element, 1, {{choose_map_menu_destroy_vec_b, 0}}, {-1, 0}},
    {choose_map_menu_destroy_calls_release, 1, {{choose_map_menu_destroy_vec_b, 0}}, {-1, 0}},
    {choose_map_menu_destroy_calls_release_base, 1, {{choose_map_menu_destroy_menu, 253}}, {-1, 0}},
    {choose_map_menu_destroy_calls_release_sub, 1, {{choose_map_menu_destroy_menu, 253}}, {-1, 0}},
    {choose_map_menu_destroy_calls_release_dialog, 1, {{choose_map_menu_destroy_menu, 0}}, {-1, 0}},
};
// End of reference cases ggtvznhzmk.

// Reference cases, generated: set xnzhytjzwn, 6 cases. Do not edit by hand.
enum ChooseMapMenuHandleMapChoiceBuffer : int8_t {
    choose_map_menu_handle_map_choice_menu,
    choose_map_menu_handle_map_choice_event,
    choose_map_menu_handle_map_choice_widget,
    choose_map_menu_handle_map_choice_label_ok,
    choose_map_menu_handle_map_choice_label_cancel,
    choose_map_menu_handle_map_choice_world
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChooseMapMenuHandleMapChoiceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ChooseMapMenuHandleMapChoiceCase {
    const char* name{};
    ChooseMapMenuHandleMapChoiceRef self{};
    ChooseMapMenuHandleMapChoiceRef click{};
    ChooseMapMenuHandleMapChoiceRef menu_name_ok{};
    ChooseMapMenuHandleMapChoiceRef menu_name_cancel{};
    uint8_t menu_locked{};
    uint32_t event_code{};
    ChooseMapMenuHandleMapChoiceRef event_widget{};
    ChooseMapMenuHandleMapChoiceRef world_ref{};
    /// Index into choose_map_menu_handle_map_choice_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into choose_map_menu_handle_map_choice_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ChooseMapMenuHandleMapChoiceCase choose_map_menu_handle_map_choice_cases[] = {
    {"neither",
     {choose_map_menu_handle_map_choice_menu, 0},
     {choose_map_menu_handle_map_choice_event, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     {choose_map_menu_handle_map_choice_widget, 0},
     {-1, 0},
     0,
     0,
     0,
     3},
    {"cancel",
     {choose_map_menu_handle_map_choice_menu, 0},
     {choose_map_menu_handle_map_choice_event, 0},
     {-1, 0},
     {choose_map_menu_handle_map_choice_label_cancel, 0},
     0u,
     0u,
     {choose_map_menu_handle_map_choice_widget, 0},
     {choose_map_menu_handle_map_choice_world, 0},
     0,
     1,
     3,
     3},
    {"ok locked",
     {choose_map_menu_handle_map_choice_menu, 0},
     {choose_map_menu_handle_map_choice_event, 0},
     {choose_map_menu_handle_map_choice_label_ok, 0},
     {-1, 0},
     1u,
     0u,
     {choose_map_menu_handle_map_choice_widget, 0},
     {-1, 0},
     1,
     1,
     6,
     1},
    {"ok open",
     {choose_map_menu_handle_map_choice_menu, 0},
     {choose_map_menu_handle_map_choice_event, 0},
     {choose_map_menu_handle_map_choice_label_ok, 0},
     {-1, 0},
     0u,
     0u,
     {choose_map_menu_handle_map_choice_widget, 0},
     {choose_map_menu_handle_map_choice_world, 0},
     2,
     1,
     7,
     3},
    {"map single",
     {choose_map_menu_handle_map_choice_menu, 0},
     {choose_map_menu_handle_map_choice_event, 0},
     {choose_map_menu_handle_map_choice_label_ok, 0},
     {-1, 0},
     0u,
     1u,
     {choose_map_menu_handle_map_choice_widget, 0},
     {-1, 0},
     3,
     0,
     10,
     4},
    {"map double",
     {choose_map_menu_handle_map_choice_menu, 0},
     {choose_map_menu_handle_map_choice_event, 0},
     {choose_map_menu_handle_map_choice_label_ok, 0},
     {-1, 0},
     0u,
     2u,
     {choose_map_menu_handle_map_choice_widget, 0},
     {choose_map_menu_handle_map_choice_world, 0},
     3,
     1,
     14,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ChooseMapMenuHandleMapChoiceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ChooseMapMenuHandleMapChoiceChange choose_map_menu_handle_map_choice_changes[] = {
    {choose_map_menu_handle_map_choice_menu, 23, 0x01},
    {choose_map_menu_handle_map_choice_menu, 23, 0x01},
    {choose_map_menu_handle_map_choice_menu, 23, 0x01},
    {choose_map_menu_handle_map_choice_menu, 23, 0x01},
};

enum ChooseMapMenuHandleMapChoiceCalled : uint8_t {
    choose_map_menu_handle_map_choice_calls_named,
    choose_map_menu_handle_map_choice_calls_choose,
    choose_map_menu_handle_map_choice_calls_refresh,
    choose_map_menu_handle_map_choice_calls_map_click
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ChooseMapMenuHandleMapChoiceCall {
    ChooseMapMenuHandleMapChoiceCalled called{};
    uint8_t argument_count{};
    ChooseMapMenuHandleMapChoiceRef arguments[2]{};
    ChooseMapMenuHandleMapChoiceRef result{};
};

inline constexpr ChooseMapMenuHandleMapChoiceCall choose_map_menu_handle_map_choice_calls[] = {
    {choose_map_menu_handle_map_choice_calls_named,
     2,
     {{choose_map_menu_handle_map_choice_widget, 0}, {-3, 0}},
     {-1, 0}},
    {choose_map_menu_handle_map_choice_calls_named,
     2,
     {{choose_map_menu_handle_map_choice_widget, 0}, {-3, 0}},
     {-1, 0}},
    {choose_map_menu_handle_map_choice_calls_named,
     2,
     {{choose_map_menu_handle_map_choice_widget, 0}, {-3, 0}},
     {-1, 0}},
    {choose_map_menu_handle_map_choice_calls_named,
     2,
     {{choose_map_menu_handle_map_choice_widget, 0}, {-3, 0}},
     {-1, 0}},
    {choose_map_menu_handle_map_choice_calls_named,
     2,
     {{choose_map_menu_handle_map_choice_widget, 0}, {-3, 0}},
     {-1, 1}},
    {choose_map_menu_handle_map_choice_calls_choose,
     2,
     {{-1, 0}, {choose_map_menu_handle_map_choice_label_cancel, 0}},
     {-1, 0}},
    {choose_map_menu_handle_map_choice_calls_named,
     2,
     {{choose_map_menu_handle_map_choice_widget, 0}, {-3, 0}},
     {-1, 1}},
    {choose_map_menu_handle_map_choice_calls_named,
     2,
     {{choose_map_menu_handle_map_choice_widget, 0}, {-3, 0}},
     {-1, 1}},
    {choose_map_menu_handle_map_choice_calls_choose,
     2,
     {{-1, 0}, {choose_map_menu_handle_map_choice_label_ok, 0}},
     {-1, 0}},
    {choose_map_menu_handle_map_choice_calls_refresh,
     1,
     {{choose_map_menu_handle_map_choice_menu, 0}},
     {-1, 0}},
    {choose_map_menu_handle_map_choice_calls_named,
     2,
     {{choose_map_menu_handle_map_choice_widget, 0}, {-3, 0}},
     {-1, 0}},
    {choose_map_menu_handle_map_choice_calls_named,
     2,
     {{choose_map_menu_handle_map_choice_widget, 0}, {-3, 0}},
     {-1, 0}},
    {choose_map_menu_handle_map_choice_calls_named,
     2,
     {{choose_map_menu_handle_map_choice_widget, 0}, {-3, 0}},
     {-1, 1}},
    {choose_map_menu_handle_map_choice_calls_map_click,
     1,
     {{choose_map_menu_handle_map_choice_menu, 0}},
     {-1, 0}},
    {choose_map_menu_handle_map_choice_calls_named,
     2,
     {{choose_map_menu_handle_map_choice_widget, 0}, {-3, 0}},
     {-1, 0}},
    {choose_map_menu_handle_map_choice_calls_named,
     2,
     {{choose_map_menu_handle_map_choice_widget, 0}, {-3, 0}},
     {-1, 0}},
    {choose_map_menu_handle_map_choice_calls_named,
     2,
     {{choose_map_menu_handle_map_choice_widget, 0}, {-3, 0}},
     {-1, 1}},
    {choose_map_menu_handle_map_choice_calls_map_click,
     1,
     {{choose_map_menu_handle_map_choice_menu, 0}},
     {-1, 0}},
    {choose_map_menu_handle_map_choice_calls_choose,
     2,
     {{-1, 0}, {choose_map_menu_handle_map_choice_label_ok, 0}},
     {-1, 0}},
    {choose_map_menu_handle_map_choice_calls_refresh,
     1,
     {{choose_map_menu_handle_map_choice_menu, 0}},
     {-1, 0}},
};
// End of reference cases xnzhytjzwn.

// Reference cases, generated: set zzyxkntpkj, 4 cases. Do not edit by hand.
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

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UiApplyMatchOptionWidgetsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UiApplyMatchOptionWidgetsCase {
    const char* name{};
    UiApplyMatchOptionWidgetsRef self{};
    uint32_t unused{};
    uint8_t force{};
    UiApplyMatchOptionWidgetsRef menu_p0{};
    UiApplyMatchOptionWidgetsRef menu_p1{};
    UiApplyMatchOptionWidgetsRef menu_p2{};
    UiApplyMatchOptionWidgetsRef menu_p3{};
    UiApplyMatchOptionWidgetsRef menu_p4{};
    UiApplyMatchOptionWidgetsRef menu_p5{};
    UiApplyMatchOptionWidgetsRef menu_p6{};
    UiApplyMatchOptionWidgetsRef menu_p7{};
    UiApplyMatchOptionWidgetsRef menu_p8{};
    UiApplyMatchOptionWidgetsRef menu_p9{};
    UiApplyMatchOptionWidgetsRef menu_p10{};
    UiApplyMatchOptionWidgetsRef menu_p11{};
    uint8_t menu_live{};
    uint8_t menu_held{};
    uint32_t pic0_state{};
    UiApplyMatchOptionWidgetsRef world_player{};
    uint8_t world_index{};
    uint8_t player_flag{};
    UiApplyMatchOptionWidgetsRef holder_options{};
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
    UiApplyMatchOptionWidgetsRef world_ref{};
    UiApplyMatchOptionWidgetsRef holder_ref{};
    bool gate_written{};
    uint32_t gate_after{};
    /// Index into ui_apply_match_option_widgets_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr UiApplyMatchOptionWidgetsCase ui_apply_match_option_widgets_cases[] = {
    {"idle",  {ui_apply_match_option_widgets_menu, 0},
     0u,      0u,
     {-1, 0}, {-1, 0},
     {-1, 0}, {-1, 0},
     {-1, 0}, {-1, 0},
     {-1, 0}, {-1, 0},
     {-1, 0}, {-1, 0},
     {-1, 0}, {-1, 0},
     0u,      0u,
     0u,      {-1, 0},
     0u,      0u,
     {-1, 0}, 0u,
     0u,      0u,
     0u,      0u,
     0u,      0u,
     0u,      0u,
     0u,      {-1, 0},
     {-1, 0}, false,
     0,       0,
     0},
    {"pictures absent",
     {ui_apply_match_option_widgets_menu, 0},
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     1u,
     0u,
     0u,
     {-1, 0},
     0u,
     0u,
     {-1, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {ui_apply_match_option_widgets_world, 0},
     {-1, 0},
     false,
     0,
     0,
     0},
    {"disable off slider",
     {ui_apply_match_option_widgets_menu, 0},
     0u,
     1u,
     {ui_apply_match_option_widgets_pic0, 0},
     {ui_apply_match_option_widgets_pic1, 0},
     {ui_apply_match_option_widgets_pic2, 0},
     {ui_apply_match_option_widgets_pic3, 0},
     {ui_apply_match_option_widgets_pic4, 0},
     {ui_apply_match_option_widgets_pic5, 0},
     {ui_apply_match_option_widgets_pic6, 0},
     {ui_apply_match_option_widgets_pic7, 0},
     {ui_apply_match_option_widgets_pic8, 0},
     {ui_apply_match_option_widgets_pic9, 0},
     {ui_apply_match_option_widgets_pic10, 0},
     {-1, 0},
     1u,
     0u,
     1u,
     {ui_apply_match_option_widgets_player, 0},
     0u,
     2u,
     {ui_apply_match_option_widgets_settings, 0},
     1u,
     100u,
     0u,
     1u,
     0u,
     0u,
     1u,
     0u,
     1u,
     0u,
     {ui_apply_match_option_widgets_world, 0},
     {ui_apply_match_option_widgets_holder, 0},
     false,
     0,
     0,
     18},
    {"disable on picture quiet",
     {ui_apply_match_option_widgets_menu, 0},
     0u,
     0u,
     {ui_apply_match_option_widgets_pic0, 0},
     {ui_apply_match_option_widgets_pic1, 0},
     {ui_apply_match_option_widgets_pic2, 0},
     {ui_apply_match_option_widgets_pic3, 0},
     {ui_apply_match_option_widgets_pic4, 0},
     {ui_apply_match_option_widgets_pic5, 0},
     {ui_apply_match_option_widgets_pic6, 0},
     {ui_apply_match_option_widgets_pic7, 0},
     {ui_apply_match_option_widgets_pic8, 0},
     {ui_apply_match_option_widgets_pic9, 0},
     {ui_apply_match_option_widgets_pic10, 0},
     {-1, 0},
     1u,
     1u,
     0u,
     {ui_apply_match_option_widgets_player, 0},
     0u,
     0u,
     {ui_apply_match_option_widgets_settings, 0},
     0u,
     40u,
     1u,
     0u,
     1u,
     1u,
     0u,
     1u,
     0u,
     0u,
     {ui_apply_match_option_widgets_world, 0},
     {ui_apply_match_option_widgets_holder, 0},
     false,
     0,
     18,
     13},
};

enum UiApplyMatchOptionWidgetsCalled : uint8_t {
    ui_apply_match_option_widgets_calls_set_state,
    ui_apply_match_option_widgets_calls_script_flag,
    ui_apply_match_option_widgets_calls_slider_max,
    ui_apply_match_option_widgets_calls_slider_value
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UiApplyMatchOptionWidgetsCall {
    UiApplyMatchOptionWidgetsCalled called{};
    uint8_t argument_count{};
    UiApplyMatchOptionWidgetsRef arguments[2]{};
    UiApplyMatchOptionWidgetsRef result{};
};

inline constexpr UiApplyMatchOptionWidgetsCall ui_apply_match_option_widgets_calls[] = {
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic0, 0}, {-1, 3}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic1, 0}, {-1, 3}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic2, 0}, {-1, 4}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic3, 0}, {-1, 4}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_script_flag,
     1,
     {{ui_apply_match_option_widgets_settings, 0}},
     {-1, 1}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic4, 0}, {-1, 4}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic5, 0}, {-1, 4}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic6, 0}, {-1, 4}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic7, 0}, {-1, 4}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic0, 0}, {-1, 0}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic1, 0}, {-1, 0}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic2, 0}, {-1, 0}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic3, 0}, {-1, 0}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic10, 0}, {-1, 2}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic8, 0}, {-1, 3}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic9, 0}, {-1, 4}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_slider_max,
     2,
     {{ui_apply_match_option_widgets_pic10, 0}, {-1, 480}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_slider_value,
     2,
     {{ui_apply_match_option_widgets_pic10, 0}, {-1, 80}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic1, 0}, {-1, 4}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic2, 0}, {-1, 3}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic3, 0}, {-1, 3}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_script_flag,
     1,
     {{ui_apply_match_option_widgets_settings, 0}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic4, 0}, {-1, 3}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic5, 0}, {-1, 3}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic6, 0}, {-1, 3}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic7, 0}, {-1, 3}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic10, 0}, {-1, 2}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic8, 0}, {-1, 4}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_set_state,
     2,
     {{ui_apply_match_option_widgets_pic9, 0}, {-1, 3}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_slider_max,
     2,
     {{ui_apply_match_option_widgets_pic10, 0}, {-1, 780}},
     {-1, 0}},
    {ui_apply_match_option_widgets_calls_slider_value,
     2,
     {{ui_apply_match_option_widgets_pic10, 0}, {-1, 20}},
     {-1, 0}},
};
// End of reference cases zzyxkntpkj.

// Reference cases, generated: set kkqpvwxwtp, 6 cases. Do not edit by hand.
enum SelectPlayerAndCampaignEditPlayerBuffer : int8_t {
    select_player_and_campaign_edit_player_dialog,
    select_player_and_campaign_edit_player_edit,
    select_player_and_campaign_edit_player_button,
    select_player_and_campaign_edit_player_list,
    select_player_and_campaign_edit_player_text
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectPlayerAndCampaignEditPlayerRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectPlayerAndCampaignEditPlayerCase {
    const char* name{};
    SelectPlayerAndCampaignEditPlayerRef self{};
    uint32_t button_state{};
    uint32_t list_count{};
    uint8_t text_share{};
    /// Index into select_player_and_campaign_edit_player_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into select_player_and_campaign_edit_player_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SelectPlayerAndCampaignEditPlayerCase
    select_player_and_campaign_edit_player_cases[] = {
        {"edit missing",
         {select_player_and_campaign_edit_player_dialog, 0},
         0u,
         0u,
         0u,
         0,
         0,
         0,
         6},
        {"empty name empty list",
         {select_player_and_campaign_edit_player_dialog, 0},
         1u,
         0u,
         0u,
         0,
         0,
         6,
         8},
        {"empty name list filled state off",
         {select_player_and_campaign_edit_player_dialog, 0},
         0u,
         2u,
         0u,
         0,
         0,
         14,
         8},
        {"empty name list filled state on",
         {select_player_and_campaign_edit_player_dialog, 0},
         4u,
         2u,
         0u,
         0,
         0,
         22,
         7},
        {"filled name state off",
         {select_player_and_campaign_edit_player_dialog, 0},
         0u,
         0u,
         2u,
         0,
         1,
         29,
         8},
        {"filled name state on",
         {select_player_and_campaign_edit_player_dialog, 0},
         4u,
         0u,
         2u,
         1,
         1,
         37,
         7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SelectPlayerAndCampaignEditPlayerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SelectPlayerAndCampaignEditPlayerChange
    select_player_and_campaign_edit_player_changes[] = {
        {select_player_and_campaign_edit_player_text, 0, 0x01},
        {select_player_and_campaign_edit_player_text, 0, 0x01},
};

enum SelectPlayerAndCampaignEditPlayerCalled : uint8_t {
    select_player_and_campaign_edit_player_calls_find_control,
    select_player_and_campaign_edit_player_calls_cast,
    select_player_and_campaign_edit_player_calls_copy_text,
    select_player_and_campaign_edit_player_calls_set_state,
    select_player_and_campaign_edit_player_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectPlayerAndCampaignEditPlayerCall {
    SelectPlayerAndCampaignEditPlayerCalled called{};
    uint8_t argument_count{};
    SelectPlayerAndCampaignEditPlayerRef arguments[5]{};
    SelectPlayerAndCampaignEditPlayerRef result{};
};

inline constexpr SelectPlayerAndCampaignEditPlayerCall
    select_player_and_campaign_edit_player_calls[] = {
        {select_player_and_campaign_edit_player_calls_find_control,
         3,
         {{select_player_and_campaign_edit_player_dialog, 0}, {-3, 0}, {-1, 0}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_cast,
         5,
         {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_find_control,
         3,
         {{select_player_and_campaign_edit_player_dialog, 0}, {-3, 0}, {-1, 0}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_cast,
         5,
         {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
         {select_player_and_campaign_edit_player_button, 0}},
        {select_player_and_campaign_edit_player_calls_find_control,
         3,
         {{select_player_and_campaign_edit_player_dialog, 0}, {-3, 0}, {-1, 0}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_cast,
         5,
         {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
         {select_player_and_campaign_edit_player_list, 0}},
        {select_player_and_campaign_edit_player_calls_find_control,
         3,
         {{select_player_and_campaign_edit_player_dialog, 0}, {-3, 0}, {-1, 0}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_cast,
         5,
         {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
         {select_player_and_campaign_edit_player_edit, 0}},
        {select_player_and_campaign_edit_player_calls_find_control,
         3,
         {{select_player_and_campaign_edit_player_dialog, 0}, {-3, 0}, {-1, 0}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_cast,
         5,
         {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
         {select_player_and_campaign_edit_player_button, 0}},
        {select_player_and_campaign_edit_player_calls_find_control,
         3,
         {{select_player_and_campaign_edit_player_dialog, 0}, {-3, 0}, {-1, 0}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_cast,
         5,
         {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
         {select_player_and_campaign_edit_player_list, 0}},
        {select_player_and_campaign_edit_player_calls_copy_text,
         4,
         {{-2, 0}, {select_player_and_campaign_edit_player_edit, 121}, {-1, 0}, {-1, 4294967295}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_set_state,
         2,
         {{select_player_and_campaign_edit_player_button, 0}, {-1, 0}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_find_control,
         3,
         {{select_player_and_campaign_edit_player_dialog, 0}, {-3, 0}, {-1, 0}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_cast,
         5,
         {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
         {select_player_and_campaign_edit_player_edit, 0}},
        {select_player_and_campaign_edit_player_calls_find_control,
         3,
         {{select_player_and_campaign_edit_player_dialog, 0}, {-3, 0}, {-1, 0}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_cast,
         5,
         {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
         {select_player_and_campaign_edit_player_button, 0}},
        {select_player_and_campaign_edit_player_calls_find_control,
         3,
         {{select_player_and_campaign_edit_player_dialog, 0}, {-3, 0}, {-1, 0}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_cast,
         5,
         {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
         {select_player_and_campaign_edit_player_list, 0}},
        {select_player_and_campaign_edit_player_calls_copy_text,
         4,
         {{-2, 0}, {select_player_and_campaign_edit_player_edit, 121}, {-1, 0}, {-1, 4294967295}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_set_state,
         2,
         {{select_player_and_campaign_edit_player_button, 0}, {-1, 2}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_find_control,
         3,
         {{select_player_and_campaign_edit_player_dialog, 0}, {-3, 0}, {-1, 0}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_cast,
         5,
         {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
         {select_player_and_campaign_edit_player_edit, 0}},
        {select_player_and_campaign_edit_player_calls_find_control,
         3,
         {{select_player_and_campaign_edit_player_dialog, 0}, {-3, 0}, {-1, 0}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_cast,
         5,
         {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
         {select_player_and_campaign_edit_player_button, 0}},
        {select_player_and_campaign_edit_player_calls_find_control,
         3,
         {{select_player_and_campaign_edit_player_dialog, 0}, {-3, 0}, {-1, 0}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_cast,
         5,
         {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
         {select_player_and_campaign_edit_player_list, 0}},
        {select_player_and_campaign_edit_player_calls_copy_text,
         4,
         {{-2, 0}, {select_player_and_campaign_edit_player_edit, 121}, {-1, 0}, {-1, 4294967295}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_find_control,
         3,
         {{select_player_and_campaign_edit_player_dialog, 0}, {-3, 0}, {-1, 0}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_cast,
         5,
         {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
         {select_player_and_campaign_edit_player_edit, 0}},
        {select_player_and_campaign_edit_player_calls_find_control,
         3,
         {{select_player_and_campaign_edit_player_dialog, 0}, {-3, 0}, {-1, 0}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_cast,
         5,
         {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
         {select_player_and_campaign_edit_player_button, 0}},
        {select_player_and_campaign_edit_player_calls_find_control,
         3,
         {{select_player_and_campaign_edit_player_dialog, 0}, {-3, 0}, {-1, 0}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_cast,
         5,
         {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
         {select_player_and_campaign_edit_player_list, 0}},
        {select_player_and_campaign_edit_player_calls_copy_text,
         4,
         {{-2, 0}, {select_player_and_campaign_edit_player_edit, 121}, {-1, 0}, {-1, 4294967295}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_set_state,
         2,
         {{select_player_and_campaign_edit_player_button, 0}, {-1, 2}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_find_control,
         3,
         {{select_player_and_campaign_edit_player_dialog, 0}, {-3, 0}, {-1, 0}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_cast,
         5,
         {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
         {select_player_and_campaign_edit_player_edit, 0}},
        {select_player_and_campaign_edit_player_calls_find_control,
         3,
         {{select_player_and_campaign_edit_player_dialog, 0}, {-3, 0}, {-1, 0}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_cast,
         5,
         {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
         {select_player_and_campaign_edit_player_button, 0}},
        {select_player_and_campaign_edit_player_calls_find_control,
         3,
         {{select_player_and_campaign_edit_player_dialog, 0}, {-3, 0}, {-1, 0}},
         {-1, 0}},
        {select_player_and_campaign_edit_player_calls_cast,
         5,
         {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
         {select_player_and_campaign_edit_player_list, 0}},
        {select_player_and_campaign_edit_player_calls_copy_text,
         4,
         {{-2, 0}, {select_player_and_campaign_edit_player_edit, 121}, {-1, 0}, {-1, 4294967295}},
         {-1, 0}},
};
// End of reference cases kkqpvwxwtp.

// Reference cases, generated: set nvxsxpyspw, 2 cases. Do not edit by hand.
enum SelectPlayerDestroyBuffer : int8_t {
    select_player_destroy_dialog,
    select_player_destroy_methods,
    select_player_destroy_panel
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectPlayerDestroyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectPlayerDestroyCase {
    const char* name{};
    SelectPlayerDestroyRef self{};
    SelectPlayerDestroyRef dialog_vt{};
    uint32_t methods_adj{};
    /// Index into select_player_destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into select_player_destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SelectPlayerDestroyCase select_player_destroy_cases[] = {
    {"no panel",
     {select_player_destroy_dialog, 0},
     {select_player_destroy_methods, 0},
     0u,
     0,
     10,
     0,
     4},
    {"panel focused",
     {select_player_destroy_dialog, 0},
     {select_player_destroy_methods, 0},
     0u,
     10,
     10,
     4,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SelectPlayerDestroyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SelectPlayerDestroyChange select_player_destroy_changes[] = {
    {select_player_destroy_dialog, 0, 0x10},   {select_player_destroy_dialog, 1, 0x28},
    {select_player_destroy_dialog, 2, 0xbe},   {select_player_destroy_dialog, 161, 0x10},
    {select_player_destroy_dialog, 162, 0xcc}, {select_player_destroy_dialog, 163, 0xba},
    {select_player_destroy_dialog, 164, 0x00}, {select_player_destroy_dialog, 253, 0x10},
    {select_player_destroy_dialog, 254, 0xa6}, {select_player_destroy_dialog, 255, 0xe0},
    {select_player_destroy_dialog, 0, 0x10},   {select_player_destroy_dialog, 1, 0x28},
    {select_player_destroy_dialog, 2, 0xbe},   {select_player_destroy_dialog, 161, 0x10},
    {select_player_destroy_dialog, 162, 0xcc}, {select_player_destroy_dialog, 163, 0xba},
    {select_player_destroy_dialog, 164, 0x00}, {select_player_destroy_dialog, 253, 0x10},
    {select_player_destroy_dialog, 254, 0xa6}, {select_player_destroy_dialog, 255, 0xe0},
};

enum SelectPlayerDestroyCalled : uint8_t {
    select_player_destroy_calls_find_dialog,
    select_player_destroy_calls_focus,
    select_player_destroy_calls_release_base,
    select_player_destroy_calls_release_sub,
    select_player_destroy_calls_release_dialog
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectPlayerDestroyCall {
    SelectPlayerDestroyCalled called{};
    uint8_t argument_count{};
    SelectPlayerDestroyRef arguments[2]{};
    SelectPlayerDestroyRef result{};
};

inline constexpr SelectPlayerDestroyCall select_player_destroy_calls[] = {
    {select_player_destroy_calls_find_dialog, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {select_player_destroy_calls_release_base, 1, {{select_player_destroy_dialog, 253}}, {-1, 0}},
    {select_player_destroy_calls_release_sub, 1, {{select_player_destroy_dialog, 253}}, {-1, 0}},
    {select_player_destroy_calls_release_dialog, 1, {{select_player_destroy_dialog, 0}}, {-1, 0}},
    {select_player_destroy_calls_find_dialog,
     2,
     {{-3, 0}, {-1, 0}},
     {select_player_destroy_panel, 0}},
    {select_player_destroy_calls_focus, 1, {{select_player_destroy_panel, 0}}, {-1, 0}},
    {select_player_destroy_calls_release_base, 1, {{select_player_destroy_dialog, 253}}, {-1, 0}},
    {select_player_destroy_calls_release_sub, 1, {{select_player_destroy_dialog, 253}}, {-1, 0}},
    {select_player_destroy_calls_release_dialog, 1, {{select_player_destroy_dialog, 0}}, {-1, 0}},
};
// End of reference cases nvxsxpyspw.

// Reference cases, generated: set wgwsmzvggw, 2 cases. Do not edit by hand.
enum SelectPlayerAndCampaignDestroyBuffer : int8_t {
    select_player_and_campaign_destroy_dialog,
    select_player_and_campaign_destroy_methods,
    select_player_and_campaign_destroy_panel
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectPlayerAndCampaignDestroyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectPlayerAndCampaignDestroyCase {
    const char* name{};
    SelectPlayerAndCampaignDestroyRef self{};
    SelectPlayerAndCampaignDestroyRef dialog_vt_hi{};
    SelectPlayerAndCampaignDestroyRef dialog_vt_lo{};
    uint32_t methods_adj{};
    /// Index into select_player_and_campaign_destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into select_player_and_campaign_destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SelectPlayerAndCampaignDestroyCase select_player_and_campaign_destroy_cases[] = {
    {"no panel",
     {select_player_and_campaign_destroy_dialog, 0},
     {select_player_and_campaign_destroy_methods, 0},
     {select_player_and_campaign_destroy_methods, 0},
     0u,
     0,
     17,
     0,
     6},
    {"panel focused",
     {select_player_and_campaign_destroy_dialog, 0},
     {select_player_and_campaign_destroy_methods, 0},
     {select_player_and_campaign_destroy_methods, 0},
     0u,
     17,
     17,
     6,
     7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SelectPlayerAndCampaignDestroyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SelectPlayerAndCampaignDestroyChange select_player_and_campaign_destroy_changes[] =
    {
        {select_player_and_campaign_destroy_dialog, 0, 0x10},
        {select_player_and_campaign_destroy_dialog, 1, 0xbb},
        {select_player_and_campaign_destroy_dialog, 2, 0xd8},
        {select_player_and_campaign_destroy_dialog, 161, 0x10},
        {select_player_and_campaign_destroy_dialog, 162, 0xcc},
        {select_player_and_campaign_destroy_dialog, 163, 0xba},
        {select_player_and_campaign_destroy_dialog, 164, 0x00},
        {select_player_and_campaign_destroy_dialog, 253, 0x10},
        {select_player_and_campaign_destroy_dialog, 254, 0xa6},
        {select_player_and_campaign_destroy_dialog, 255, 0xe0},
        {select_player_and_campaign_destroy_dialog, 305, 0x10},
        {select_player_and_campaign_destroy_dialog, 306, 0xcc},
        {select_player_and_campaign_destroy_dialog, 307, 0xba},
        {select_player_and_campaign_destroy_dialog, 308, 0x00},
        {select_player_and_campaign_destroy_dialog, 397, 0x10},
        {select_player_and_campaign_destroy_dialog, 398, 0xa6},
        {select_player_and_campaign_destroy_dialog, 399, 0xe0},
        {select_player_and_campaign_destroy_dialog, 0, 0x10},
        {select_player_and_campaign_destroy_dialog, 1, 0xbb},
        {select_player_and_campaign_destroy_dialog, 2, 0xd8},
        {select_player_and_campaign_destroy_dialog, 161, 0x10},
        {select_player_and_campaign_destroy_dialog, 162, 0xcc},
        {select_player_and_campaign_destroy_dialog, 163, 0xba},
        {select_player_and_campaign_destroy_dialog, 164, 0x00},
        {select_player_and_campaign_destroy_dialog, 253, 0x10},
        {select_player_and_campaign_destroy_dialog, 254, 0xa6},
        {select_player_and_campaign_destroy_dialog, 255, 0xe0},
        {select_player_and_campaign_destroy_dialog, 305, 0x10},
        {select_player_and_campaign_destroy_dialog, 306, 0xcc},
        {select_player_and_campaign_destroy_dialog, 307, 0xba},
        {select_player_and_campaign_destroy_dialog, 308, 0x00},
        {select_player_and_campaign_destroy_dialog, 397, 0x10},
        {select_player_and_campaign_destroy_dialog, 398, 0xa6},
        {select_player_and_campaign_destroy_dialog, 399, 0xe0},
};

enum SelectPlayerAndCampaignDestroyCalled : uint8_t {
    select_player_and_campaign_destroy_calls_find_dialog,
    select_player_and_campaign_destroy_calls_focus,
    select_player_and_campaign_destroy_calls_release_base,
    select_player_and_campaign_destroy_calls_release_sub,
    select_player_and_campaign_destroy_calls_release_dialog
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectPlayerAndCampaignDestroyCall {
    SelectPlayerAndCampaignDestroyCalled called{};
    uint8_t argument_count{};
    SelectPlayerAndCampaignDestroyRef arguments[2]{};
    SelectPlayerAndCampaignDestroyRef result{};
};

inline constexpr SelectPlayerAndCampaignDestroyCall select_player_and_campaign_destroy_calls[] = {
    {select_player_and_campaign_destroy_calls_find_dialog, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {select_player_and_campaign_destroy_calls_release_base,
     1,
     {{select_player_and_campaign_destroy_dialog, 397}},
     {-1, 0}},
    {select_player_and_campaign_destroy_calls_release_sub,
     1,
     {{select_player_and_campaign_destroy_dialog, 397}},
     {-1, 0}},
    {select_player_and_campaign_destroy_calls_release_base,
     1,
     {{select_player_and_campaign_destroy_dialog, 253}},
     {-1, 0}},
    {select_player_and_campaign_destroy_calls_release_sub,
     1,
     {{select_player_and_campaign_destroy_dialog, 253}},
     {-1, 0}},
    {select_player_and_campaign_destroy_calls_release_dialog,
     1,
     {{select_player_and_campaign_destroy_dialog, 0}},
     {-1, 0}},
    {select_player_and_campaign_destroy_calls_find_dialog,
     2,
     {{-3, 0}, {-1, 0}},
     {select_player_and_campaign_destroy_panel, 0}},
    {select_player_and_campaign_destroy_calls_focus,
     1,
     {{select_player_and_campaign_destroy_panel, 0}},
     {-1, 0}},
    {select_player_and_campaign_destroy_calls_release_base,
     1,
     {{select_player_and_campaign_destroy_dialog, 397}},
     {-1, 0}},
    {select_player_and_campaign_destroy_calls_release_sub,
     1,
     {{select_player_and_campaign_destroy_dialog, 397}},
     {-1, 0}},
    {select_player_and_campaign_destroy_calls_release_base,
     1,
     {{select_player_and_campaign_destroy_dialog, 253}},
     {-1, 0}},
    {select_player_and_campaign_destroy_calls_release_sub,
     1,
     {{select_player_and_campaign_destroy_dialog, 253}},
     {-1, 0}},
    {select_player_and_campaign_destroy_calls_release_dialog,
     1,
     {{select_player_and_campaign_destroy_dialog, 0}},
     {-1, 0}},
};
// End of reference cases wgwsmzvggw.

// Reference cases, generated: set zynxmjqpmq, 3 cases. Do not edit by hand.
enum BodMainDestroyBuffer : int8_t {
    bod_main_destroy_screen,
    bod_main_destroy_text_a,
    bod_main_destroy_text_b
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BodMainDestroyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BodMainDestroyCase {
    const char* name{};
    BodMainDestroyRef self{};
    BodMainDestroyRef screen_chars_a{};
    uint32_t screen_len_a{};
    uint32_t screen_cap_a{};
    BodMainDestroyRef screen_chars_b{};
    uint32_t screen_len_b{};
    uint32_t screen_cap_b{};
    uint8_t text_a_share{};
    uint8_t text_b_share{};
    /// Index into bod_main_destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bod_main_destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BodMainDestroyCase bod_main_destroy_cases[] = {
    {"both empty",
     {bod_main_destroy_screen, 0},
     {-1, 0},
     3u,
     3u,
     {-1, 0},
     4u,
     4u,
     0u,
     0u,
     0,
     7,
     0,
     1},
    {"share zero frees",
     {bod_main_destroy_screen, 0},
     {bod_main_destroy_text_a, 1},
     1u,
     1u,
     {bod_main_destroy_text_b, 1},
     1u,
     1u,
     0u,
     0u,
     7,
     13,
     1,
     3},
    {"share decrements",
     {bod_main_destroy_screen, 0},
     {bod_main_destroy_text_a, 1},
     1u,
     1u,
     {bod_main_destroy_text_b, 1},
     1u,
     1u,
     2u,
     3u,
     20,
     15,
     4,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BodMainDestroyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BodMainDestroyChange bod_main_destroy_changes[] = {
    {bod_main_destroy_screen, 0, 0x10},   {bod_main_destroy_screen, 1, 0x99},
    {bod_main_destroy_screen, 2, 0xa8},   {bod_main_destroy_screen, 129, 0x00},
    {bod_main_destroy_screen, 133, 0x00}, {bod_main_destroy_screen, 145, 0x00},
    {bod_main_destroy_screen, 149, 0x00}, {bod_main_destroy_screen, 0, 0x10},
    {bod_main_destroy_screen, 1, 0x99},   {bod_main_destroy_screen, 2, 0xa8},
    {bod_main_destroy_screen, 125, 0x00}, {bod_main_destroy_screen, 126, 0x00},
    {bod_main_destroy_screen, 128, 0x00}, {bod_main_destroy_screen, 129, 0x00},
    {bod_main_destroy_screen, 133, 0x00}, {bod_main_destroy_screen, 141, 0x00},
    {bod_main_destroy_screen, 142, 0x00}, {bod_main_destroy_screen, 144, 0x00},
    {bod_main_destroy_screen, 145, 0x00}, {bod_main_destroy_screen, 149, 0x00},
    {bod_main_destroy_screen, 0, 0x10},   {bod_main_destroy_screen, 1, 0x99},
    {bod_main_destroy_screen, 2, 0xa8},   {bod_main_destroy_screen, 125, 0x00},
    {bod_main_destroy_screen, 126, 0x00}, {bod_main_destroy_screen, 128, 0x00},
    {bod_main_destroy_screen, 129, 0x00}, {bod_main_destroy_screen, 133, 0x00},
    {bod_main_destroy_screen, 141, 0x00}, {bod_main_destroy_screen, 142, 0x00},
    {bod_main_destroy_screen, 144, 0x00}, {bod_main_destroy_screen, 145, 0x00},
    {bod_main_destroy_screen, 149, 0x00}, {bod_main_destroy_text_a, 0, 0x01},
    {bod_main_destroy_text_b, 0, 0x02},
};

enum BodMainDestroyCalled : uint8_t {
    bod_main_destroy_calls_release,
    bod_main_destroy_calls_finish
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BodMainDestroyCall {
    BodMainDestroyCalled called{};
    uint8_t argument_count{};
    BodMainDestroyRef arguments[1]{};
    BodMainDestroyRef result{};
};

inline constexpr BodMainDestroyCall bod_main_destroy_calls[] = {
    {bod_main_destroy_calls_finish, 1, {{bod_main_destroy_screen, 0}}, {-1, 0}},
    {bod_main_destroy_calls_release, 1, {{bod_main_destroy_text_a, 0}}, {-1, 0}},
    {bod_main_destroy_calls_release, 1, {{bod_main_destroy_text_b, 0}}, {-1, 0}},
    {bod_main_destroy_calls_finish, 1, {{bod_main_destroy_screen, 0}}, {-1, 0}},
    {bod_main_destroy_calls_finish, 1, {{bod_main_destroy_screen, 0}}, {-1, 0}},
};
// End of reference cases zynxmjqpmq.

// Reference cases, generated: set nqqjjhsynm, 9 cases. Do not edit by hand.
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

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BodMainRefreshPageRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BodMainRefreshPageCase {
    const char* name{};
    BodMainRefreshPageRef self{};
    uint8_t screen_pending{};
    uint32_t screen_mode{};
    uint32_t prev_state{};
    uint32_t next_state{};
    BodMainRefreshPageRef book_chars{};
    BodMainRefreshPageRef book_head{};
    BodMainRefreshPageRef book_current{};
    int32_t book_total{};
    BodMainRefreshPageRef head_nxt{};
    BodMainRefreshPageRef first_nxt{};
    int32_t first_mission{};
    BodMainRefreshPageRef other_nxt{};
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

inline constexpr BodMainRefreshPageCase bod_main_refresh_page_cases[] = {
    {"idle no book",
     {bod_main_refresh_page_screen, 0},
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     {-1, 0},
     {-1, 0},
     0,
     {-1, 0},
     0,
     0u,
     false,
     0,
     0,
     0,
     0,
     0},
    {"previous and next off become on",
     {bod_main_refresh_page_screen, 0},
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     {bod_main_refresh_page_head, 0},
     {bod_main_refresh_page_other, 0},
     5,
     {bod_main_refresh_page_first, 0},
     {bod_main_refresh_page_other, 0},
     0,
     {bod_main_refresh_page_first, 0},
     1,
     1u,
     false,
     0,
     0,
     0,
     0,
     10},
    {"previous and next on become off",
     {bod_main_refresh_page_screen, 0},
     0u,
     0u,
     1u,
     1u,
     {-1, 0},
     {bod_main_refresh_page_head, 0},
     {bod_main_refresh_page_first, 0},
     5,
     {bod_main_refresh_page_first, 0},
     {bod_main_refresh_page_other, 0},
     8,
     {bod_main_refresh_page_first, 0},
     0,
     1u,
     false,
     0,
     0,
     0,
     10,
     10},
    {"states on and already right",
     {bod_main_refresh_page_screen, 0},
     0u,
     0u,
     1u,
     1u,
     {-1, 0},
     {bod_main_refresh_page_head, 0},
     {bod_main_refresh_page_other, 0},
     9,
     {bod_main_refresh_page_first, 0},
     {bod_main_refresh_page_other, 0},
     0,
     {bod_main_refresh_page_first, 0},
     1,
     1u,
     false,
     0,
     0,
     0,
     20,
     8},
    {"states off and already right",
     {bod_main_refresh_page_screen, 0},
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     {bod_main_refresh_page_head, 0},
     {bod_main_refresh_page_first, 0},
     4,
     {bod_main_refresh_page_first, 0},
     {bod_main_refresh_page_other, 0},
     9,
     {bod_main_refresh_page_first, 0},
     0,
     1u,
     false,
     0,
     0,
     0,
     28,
     8},
    {"pending cleared opens saved",
     {bod_main_refresh_page_screen, 0},
     1u,
     0u,
     0u,
     0u,
     {-1, 0},
     {bod_main_refresh_page_head, 0},
     {bod_main_refresh_page_first, 0},
     5,
     {bod_main_refresh_page_first, 0},
     {bod_main_refresh_page_other, 0},
     0,
     {bod_main_refresh_page_first, 0},
     0,
     1u,
     false,
     0,
     0,
     1,
     36,
     12},
    {"pending profile skipped to pages",
     {bod_main_refresh_page_screen, 0},
     1u,
     1u,
     0u,
     0u,
     {-1, 0},
     {bod_main_refresh_page_head, 0},
     {bod_main_refresh_page_first, 0},
     5,
     {bod_main_refresh_page_first, 0},
     {bod_main_refresh_page_other, 0},
     0,
     {bod_main_refresh_page_first, 0},
     0,
     1u,
     false,
     0,
     1,
     1,
     48,
     14},
    {"pending profile shows line",
     {bod_main_refresh_page_screen, 0},
     1u,
     1u,
     0u,
     0u,
     {-1, 0},
     {bod_main_refresh_page_head, 0},
     {bod_main_refresh_page_first, 0},
     5,
     {bod_main_refresh_page_first, 0},
     {bod_main_refresh_page_other, 0},
     0,
     {bod_main_refresh_page_first, 0},
     0,
     1u,
     false,
     0,
     2,
     1,
     62,
     16},
    {"pending opens filled screen",
     {bod_main_refresh_page_screen, 0},
     1u,
     0u,
     0u,
     0u,
     {-1, 0},
     {bod_main_refresh_page_head, 0},
     {bod_main_refresh_page_first, 0},
     5,
     {bod_main_refresh_page_first, 0},
     {bod_main_refresh_page_other, 0},
     0,
     {bod_main_refresh_page_first, 0},
     0,
     1u,
     false,
     0,
     3,
     1,
     78,
     16},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BodMainRefreshPageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BodMainRefreshPageChange bod_main_refresh_page_changes[] = {
    {bod_main_refresh_page_screen, 153, 0x00},
    {bod_main_refresh_page_screen, 153, 0x00},
    {bod_main_refresh_page_screen, 153, 0x00},
    {bod_main_refresh_page_screen, 153, 0x00},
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

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BodMainRefreshPageCall {
    BodMainRefreshPageCalled called{};
    uint8_t argument_count{};
    BodMainRefreshPageRef arguments[5]{};
    BodMainRefreshPageRef result{};
};

inline constexpr BodMainRefreshPageCall bod_main_refresh_page_calls[] = {
    {bod_main_refresh_page_calls_find_control,
     3,
     {{bod_main_refresh_page_screen, 0}, {-3, 0}, {-1, 0}},
     {bod_main_refresh_page_prev, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_set_state, 2, {{bod_main_refresh_page_prev, 0}, {-1, 2}}, {-1, 0}},
    {bod_main_refresh_page_calls_find_control,
     3,
     {{bod_main_refresh_page_screen, 0}, {-3, 0}, {-1, 0}},
     {bod_main_refresh_page_next, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_set_state, 2, {{bod_main_refresh_page_next, 0}, {-1, 2}}, {-1, 0}},
    {bod_main_refresh_page_calls_find_control,
     3,
     {{bod_main_refresh_page_screen, 0}, {-3, 0}, {-1, 0}},
     {bod_main_refresh_page_prev, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_set_state, 2, {{bod_main_refresh_page_prev, 0}, {-1, 0}}, {-1, 0}},
    {bod_main_refresh_page_calls_find_control,
     3,
     {{bod_main_refresh_page_screen, 0}, {-3, 0}, {-1, 0}},
     {bod_main_refresh_page_next, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_set_state, 2, {{bod_main_refresh_page_next, 0}, {-1, 0}}, {-1, 0}},
    {bod_main_refresh_page_calls_find_control,
     3,
     {{bod_main_refresh_page_screen, 0}, {-3, 0}, {-1, 0}},
     {bod_main_refresh_page_prev, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_find_control,
     3,
     {{bod_main_refresh_page_screen, 0}, {-3, 0}, {-1, 0}},
     {bod_main_refresh_page_next, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_find_control,
     3,
     {{bod_main_refresh_page_screen, 0}, {-3, 0}, {-1, 0}},
     {bod_main_refresh_page_prev, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_find_control,
     3,
     {{bod_main_refresh_page_screen, 0}, {-3, 0}, {-1, 0}},
     {bod_main_refresh_page_next, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_profile_ok, 1, {{-3, 0}}, {-1, 0}},
    {bod_main_refresh_page_calls_allocate, 1, {{-1, 305}}, {bod_main_refresh_page_made, 0}},
    {bod_main_refresh_page_calls_open_saved, 1, {{bod_main_refresh_page_made, 0}}, {-1, 0}},
    {bod_main_refresh_page_calls_find_control,
     3,
     {{bod_main_refresh_page_screen, 0}, {-3, 0}, {-1, 0}},
     {bod_main_refresh_page_prev, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_find_control,
     3,
     {{bod_main_refresh_page_screen, 0}, {-3, 0}, {-1, 0}},
     {bod_main_refresh_page_next, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_set_state, 2, {{bod_main_refresh_page_next, 0}, {-1, 2}}, {-1, 0}},
    {bod_main_refresh_page_calls_clear_local, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {bod_main_refresh_page_calls_copy_text,
     4,
     {{-2, 0}, {-3, 0}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {bod_main_refresh_page_calls_profile_ok, 1, {{-3, 0}}, {-1, 0}},
    {bod_main_refresh_page_calls_show_profile,
     3,
     {{bod_main_refresh_page_screen, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
    {bod_main_refresh_page_calls_clear_local, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {bod_main_refresh_page_calls_find_control,
     3,
     {{bod_main_refresh_page_screen, 0}, {-3, 0}, {-1, 0}},
     {bod_main_refresh_page_prev, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_find_control,
     3,
     {{bod_main_refresh_page_screen, 0}, {-3, 0}, {-1, 0}},
     {bod_main_refresh_page_next, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_set_state, 2, {{bod_main_refresh_page_next, 0}, {-1, 2}}, {-1, 0}},
    {bod_main_refresh_page_calls_clear_local, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {bod_main_refresh_page_calls_copy_text,
     4,
     {{-2, 0}, {-3, 0}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {bod_main_refresh_page_calls_profile_ok, 1, {{-3, 0}}, {-1, 1}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_lookup_line, 1, {{-3, 0}}, {-1, 0}},
    {bod_main_refresh_page_calls_show_profile,
     3,
     {{bod_main_refresh_page_screen, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
    {bod_main_refresh_page_calls_clear_local, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {bod_main_refresh_page_calls_find_control,
     3,
     {{bod_main_refresh_page_screen, 0}, {-3, 0}, {-1, 0}},
     {bod_main_refresh_page_prev, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_find_control,
     3,
     {{bod_main_refresh_page_screen, 0}, {-3, 0}, {-1, 0}},
     {bod_main_refresh_page_next, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_set_state, 2, {{bod_main_refresh_page_next, 0}, {-1, 2}}, {-1, 0}},
    {bod_main_refresh_page_calls_profile_ok, 1, {{-3, 0}}, {-1, 1}},
    {bod_main_refresh_page_calls_begin_fill, 3, {{-2, 0}, {-1, 1}, {-3, 0}}, {-1, 0}},
    {bod_main_refresh_page_calls_fill_line,
     5,
     {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 256}, {-3, 0}},
     {-1, 0}},
    {bod_main_refresh_page_calls_fill_line,
     5,
     {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 256}, {-3, 0}},
     {-1, 0}},
    {bod_main_refresh_page_calls_allocate, 1, {{-1, 449}}, {bod_main_refresh_page_made, 0}},
    {bod_main_refresh_page_calls_open_filled,
     3,
     {{bod_main_refresh_page_made, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {bod_main_refresh_page_calls_end_fill, 1, {{-2, 0}}, {-1, 0}},
    {bod_main_refresh_page_calls_find_control,
     3,
     {{bod_main_refresh_page_screen, 0}, {-3, 0}, {-1, 0}},
     {bod_main_refresh_page_prev, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_find_control,
     3,
     {{bod_main_refresh_page_screen, 0}, {-3, 0}, {-1, 0}},
     {bod_main_refresh_page_next, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_book_of, 1, {{-3, 0}}, {bod_main_refresh_page_book, 0}},
    {bod_main_refresh_page_calls_set_state, 2, {{bod_main_refresh_page_next, 0}, {-1, 2}}, {-1, 0}},
};
// End of reference cases nqqjjhsynm.

// Reference cases, generated: set knmjvqrqpm, 3 cases. Do not edit by hand.
enum BodMainOnKeyBuffer : int8_t {
    bod_main_on_key_keybuf,
    bod_main_on_key_line,
    bod_main_on_key_book,
    bod_main_on_key_world
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BodMainOnKeyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BodMainOnKeyCase {
    const char* name{};
    BodMainOnKeyRef key{};
    uint8_t keybuf_code{};
    uint8_t ready{};
    BodMainOnKeyRef chars{};
    uint32_t length{};
    BodMainOnKeyRef world_ref{};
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

inline constexpr BodMainOnKeyCase bod_main_on_key_cases[] = {
    {"answered",
     {bod_main_on_key_keybuf, 0},
     13u,
     1u,
     {-1, 0},
     0u,
     {-1, 0},
     1u,
     false,
     0,
     false,
     0,
     0,
     0,
     0,
     1},
    {"ordinary key",
     {bod_main_on_key_keybuf, 0},
     120u,
     1u,
     {bod_main_on_key_line, 0},
     2u,
     {-1, 0},
     1u,
     false,
     0,
     true,
     3u,
     0,
     1,
     1,
     5},
    {"wasabi",
     {bod_main_on_key_keybuf, 0},
     105u,
     1u,
     {bod_main_on_key_line, 0},
     5u,
     {bod_main_on_key_world, 0},
     1u,
     false,
     0,
     true,
     6u,
     1,
     2,
     6,
     7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BodMainOnKeyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BodMainOnKeyChange bod_main_on_key_changes[] = {
    {bod_main_on_key_line, 2, 0x78},
    {bod_main_on_key_line, 5, 0x69},
    {bod_main_on_key_book, 32, 0x03},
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

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BodMainOnKeyCall {
    BodMainOnKeyCalled called{};
    uint8_t argument_count{};
    BodMainOnKeyRef arguments[4]{};
    BodMainOnKeyRef result{};
};

inline constexpr BodMainOnKeyCall bod_main_on_key_calls[] = {
    {bod_main_on_key_calls_enter_escape,
     2,
     {{-1, 3435921411}, {bod_main_on_key_keybuf, 0}},
     {-1, 1}},
    {bod_main_on_key_calls_enter_escape,
     2,
     {{-1, 3435921411}, {bod_main_on_key_keybuf, 0}},
     {-1, 0}},
    {bod_main_on_key_calls_grow, 3, {{-3, 0}, {-1, 3}, {-1, 0}}, {-1, 1}},
    {bod_main_on_key_calls_clear_local, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {bod_main_on_key_calls_copy_text, 4, {{-2, 0}, {-3, 0}, {-1, 1}, {-1, 4294967295}}, {-1, 0}},
    {bod_main_on_key_calls_copy_text, 4, {{-3, 0}, {-2, 0}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {bod_main_on_key_calls_enter_escape,
     2,
     {{-1, 3435921411}, {bod_main_on_key_keybuf, 0}},
     {-1, 0}},
    {bod_main_on_key_calls_grow, 3, {{-3, 0}, {-1, 6}, {-1, 0}}, {-1, 1}},
    {bod_main_on_key_calls_clear_local, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {bod_main_on_key_calls_copy_text, 4, {{-2, 0}, {-3, 0}, {-1, 1}, {-1, 4294967295}}, {-1, 0}},
    {bod_main_on_key_calls_copy_text, 4, {{-3, 0}, {-2, 0}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {bod_main_on_key_calls_count_missions, 1, {{-1, 0}}, {-1, 3}},
    {bod_main_on_key_calls_book_of, 1, {{-3, 0}}, {bod_main_on_key_book, 0}},
};
// End of reference cases knmjvqrqpm.

// Reference cases, generated: set prpqsgvphr, 6 cases. Do not edit by hand.
enum PasswordShareBuffer : int8_t {
    password_share_dialog,
    password_share_event,
    password_share_control,
    password_share_message,
    password_share_edit,
    password_share_chars,
    password_share_copy
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PasswordShareRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PasswordShareCase {
    const char* name{};
    PasswordShareRef self{};
    PasswordShareRef click{};
    PasswordShareRef dialog_edit{};
    uint16_t dialog_code{};
    PasswordShareRef event_widget{};
    uint8_t edit_lead{};
    PasswordShareRef edit_chars{};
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

inline constexpr PasswordShareCase password_share_cases[] = {
    {"share 1",
     {password_share_dialog, 0},
     {password_share_event, 0},
     {password_share_edit, 0},
     7u,
     {password_share_control, 0},
     0u,
     {password_share_chars, 1},
     3u,
     3u,
     8900624u,
     false,
     0,
     0,
     1,
     0,
     5},
    {"share 0xfd",
     {password_share_dialog, 0},
     {password_share_event, 0},
     {password_share_edit, 0},
     7u,
     {password_share_control, 0},
     0u,
     {password_share_chars, 1},
     3u,
     3u,
     8900624u,
     false,
     0,
     1,
     1,
     5,
     5},
    {"share 0xfe",
     {password_share_dialog, 0},
     {password_share_event, 0},
     {password_share_edit, 0},
     7u,
     {password_share_control, 0},
     0u,
     {password_share_chars, 1},
     3u,
     3u,
     8900624u,
     false,
     0,
     2,
     4,
     10,
     7},
    {"share 0xff",
     {password_share_dialog, 0},
     {password_share_event, 0},
     {password_share_edit, 0},
     7u,
     {password_share_control, 0},
     0u,
     {password_share_chars, 1},
     3u,
     3u,
     8900624u,
     false,
     0,
     6,
     4,
     17,
     7},
    {"empty line",
     {password_share_dialog, 0},
     {password_share_event, 0},
     {password_share_edit, 0},
     7u,
     {password_share_control, 0},
     0u,
     {password_share_chars, 1},
     0u,
     3u,
     8900624u,
     false,
     0,
     10,
     1,
     24,
     5},
    {"box missing",
     {password_share_dialog, 0},
     {password_share_event, 0},
     {password_share_edit, 0},
     7u,
     {password_share_control, 0},
     0u,
     {password_share_chars, 1},
     3u,
     3u,
     8900624u,
     false,
     0,
     11,
     0,
     29,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PasswordShareChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PasswordShareChange password_share_changes[] = {
    {password_share_dialog, 23, 0x01},
    {password_share_dialog, 23, 0x01},
    {password_share_dialog, 23, 0x01},
    {password_share_copy, 1, 0x61},
    {password_share_copy, 2, 0x62},
    {password_share_copy, 3, 0x63},
    {password_share_dialog, 23, 0x01},
    {password_share_copy, 1, 0x61},
    {password_share_copy, 2, 0x62},
    {password_share_copy, 3, 0x63},
    {password_share_dialog, 23, 0x01},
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

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PasswordShareCall {
    PasswordShareCalled called{};
    uint8_t argument_count{};
    PasswordShareRef arguments[3]{};
    PasswordShareRef result{};
};

inline constexpr PasswordShareCall password_share_calls[] = {
    {password_share_calls_named, 2, {{password_share_control, 0}, {-3, 0}}, {-1, 0}},
    {password_share_calls_named, 2, {{password_share_control, 0}, {-3, 0}}, {-1, 1}},
    {password_share_calls_copy_limited, 3, {{-2, 0}, {password_share_chars, 1}, {-1, 16}}, {-1, 0}},
    {password_share_calls_hash, 1, {{-2, 0}}, {-1, 7}},
    {password_share_calls_find_dialog, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {password_share_calls_named, 2, {{password_share_control, 0}, {-3, 0}}, {-1, 0}},
    {password_share_calls_named, 2, {{password_share_control, 0}, {-3, 0}}, {-1, 1}},
    {password_share_calls_copy_limited, 3, {{-2, 0}, {password_share_chars, 1}, {-1, 16}}, {-1, 0}},
    {password_share_calls_hash, 1, {{-2, 0}}, {-1, 7}},
    {password_share_calls_find_dialog, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {password_share_calls_named, 2, {{password_share_control, 0}, {-3, 0}}, {-1, 0}},
    {password_share_calls_named, 2, {{password_share_control, 0}, {-3, 0}}, {-1, 1}},
    {password_share_calls_allocate, 1, {{-1, 33}}, {password_share_copy, 0}},
    {password_share_calls_copy_limited, 3, {{-2, 0}, {password_share_copy, 1}, {-1, 16}}, {-1, 0}},
    {password_share_calls_release, 1, {{password_share_copy, 0}}, {-1, 0}},
    {password_share_calls_hash, 1, {{-2, 0}}, {-1, 7}},
    {password_share_calls_find_dialog, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {password_share_calls_named, 2, {{password_share_control, 0}, {-3, 0}}, {-1, 0}},
    {password_share_calls_named, 2, {{password_share_control, 0}, {-3, 0}}, {-1, 1}},
    {password_share_calls_allocate, 1, {{-1, 33}}, {password_share_copy, 0}},
    {password_share_calls_copy_limited, 3, {{-2, 0}, {password_share_copy, 1}, {-1, 16}}, {-1, 0}},
    {password_share_calls_release, 1, {{password_share_copy, 0}}, {-1, 0}},
    {password_share_calls_hash, 1, {{-2, 0}}, {-1, 7}},
    {password_share_calls_find_dialog, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {password_share_calls_named, 2, {{password_share_control, 0}, {-3, 0}}, {-1, 0}},
    {password_share_calls_named, 2, {{password_share_control, 0}, {-3, 0}}, {-1, 1}},
    {password_share_calls_copy_limited, 3, {{-2, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {password_share_calls_hash, 1, {{-2, 0}}, {-1, 7}},
    {password_share_calls_find_dialog, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {password_share_calls_named, 2, {{password_share_control, 0}, {-3, 0}}, {-1, 0}},
    {password_share_calls_named, 2, {{password_share_control, 0}, {-3, 0}}, {-1, 1}},
    {password_share_calls_copy_limited, 3, {{-2, 0}, {password_share_chars, 1}, {-1, 16}}, {-1, 0}},
    {password_share_calls_hash, 1, {{-2, 0}}, {-1, 8}},
    {password_share_calls_allocate, 1, {{-1, 171}}, {-1, 0}},
};
// End of reference cases prpqsgvphr.

// Reference cases, generated: set kgxhzxyvkr, 5 cases. Do not edit by hand.
enum MissionKeysJoinBuffer : int8_t {
    mission_keys_join_desk,
    mission_keys_join_session,
    mission_keys_join_area_text,
    mission_keys_join_host_text,
    mission_keys_join_game_text,
    mission_keys_join_map_text,
    mission_keys_join_mtext
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MissionKeysJoinRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MissionKeysJoinCase {
    const char* name{};
    MissionKeysJoinRef area{};
    MissionKeysJoinRef host{};
    MissionKeysJoinRef game{};
    MissionKeysJoinRef map{};
    int32_t code{};
    uint32_t bag{};
    uint8_t desk_kind{};
    uint8_t desk_mark{};
    uint8_t session_joined{};
    uint8_t session_stop{};
    int32_t session_list_open{};
    uint32_t session_list_id{};
    MissionKeysJoinRef desk_ref{};
    MissionKeysJoinRef session_ref{};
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

inline constexpr MissionKeysJoinCase mission_keys_join_cases[] = {
    {"found empty",
     {mission_keys_join_area_text, 0},
     {mission_keys_join_host_text, 0},
     {mission_keys_join_game_text, 0},
     {mission_keys_join_map_text, 0},
     0,
     119u,
     0u,
     255u,
     0u,
     238u,
     4,
     9u,
     {mission_keys_join_desk, 0},
     {mission_keys_join_session, 0},
     8900624u,
     15416336u,
     286331153,
     238u,
     238u,
     238u,
     238u,
     238u,
     238u,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     false,
     0,
     false,
     0,
     true,
     1,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     true,
     1u,
     true,
     1,
     true,
     0,
     true,
     1,
     true,
     2,
     true,
     0,
     true,
     200,
     true,
     2,
     true,
     2,
     true,
     1,
     true,
     1,
     true,
     2,
     true,
     0,
     true,
     5,
     true,
     1,
     true,
     3,
     0,
     40,
     0,
     25},
    {"missing",
     {mission_keys_join_area_text, 0},
     {mission_keys_join_host_text, 0},
     {mission_keys_join_game_text, 0},
     {mission_keys_join_map_text, 0},
     0,
     119u,
     0u,
     255u,
     0u,
     238u,
     4,
     9u,
     {mission_keys_join_desk, 0},
     {mission_keys_join_session, 0},
     8900624u,
     15416336u,
     286331153,
     238u,
     238u,
     238u,
     238u,
     238u,
     238u,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     false,
     0,
     false,
     0,
     true,
     1,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     true,
     1u,
     true,
     1,
     true,
     0,
     true,
     1,
     true,
     2,
     true,
     0,
     true,
     200,
     true,
     2,
     true,
     2,
     true,
     1,
     true,
     1,
     true,
     2,
     true,
     0,
     true,
     5,
     true,
     1,
     true,
     3,
     40,
     40,
     25,
     24},
    {"mission text",
     {mission_keys_join_area_text, 0},
     {mission_keys_join_host_text, 0},
     {mission_keys_join_game_text, 0},
     {mission_keys_join_map_text, 0},
     0,
     119u,
     0u,
     255u,
     0u,
     238u,
     4,
     9u,
     {mission_keys_join_desk, 0},
     {mission_keys_join_session, 0},
     8900624u,
     15416336u,
     286331153,
     238u,
     238u,
     238u,
     238u,
     238u,
     238u,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     false,
     0,
     false,
     0,
     true,
     1,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     true,
     1u,
     true,
     1,
     true,
     0,
     true,
     1,
     true,
     2,
     true,
     0,
     true,
     200,
     true,
     2,
     true,
     2,
     true,
     1,
     true,
     1,
     true,
     2,
     true,
     0,
     true,
     5,
     true,
     1,
     true,
     3,
     80,
     40,
     49,
     25},
    {"house races",
     {mission_keys_join_area_text, 0},
     {mission_keys_join_host_text, 0},
     {mission_keys_join_game_text, 0},
     {mission_keys_join_map_text, 0},
     0,
     119u,
     1u,
     255u,
     0u,
     238u,
     4,
     9u,
     {mission_keys_join_desk, 0},
     {mission_keys_join_session, 0},
     8900624u,
     15416336u,
     286331153,
     238u,
     238u,
     238u,
     238u,
     238u,
     238u,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     false,
     0,
     false,
     0,
     true,
     1,
     true,
     1u,
     true,
     0u,
     true,
     1u,
     true,
     1u,
     true,
     1u,
     true,
     1u,
     true,
     1,
     true,
     0,
     true,
     1,
     true,
     2,
     true,
     0,
     true,
     200,
     true,
     2,
     true,
     2,
     true,
     1,
     true,
     1,
     true,
     1,
     true,
     0,
     true,
     5,
     true,
     1,
     true,
     3,
     120,
     40,
     74,
     27},
    {"notice missing",
     {mission_keys_join_area_text, 0},
     {mission_keys_join_host_text, 0},
     {mission_keys_join_game_text, 0},
     {mission_keys_join_map_text, 0},
     5,
     119u,
     0u,
     255u,
     0u,
     238u,
     4,
     9u,
     {mission_keys_join_desk, 0},
     {mission_keys_join_session, 0},
     8900624u,
     15416336u,
     286331153,
     238u,
     238u,
     238u,
     238u,
     238u,
     238u,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     572662306,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     160,
     1,
     101,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MissionKeysJoinChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MissionKeysJoinChange mission_keys_join_changes[] = {
    {mission_keys_join_desk, 421, 0x01},    {mission_keys_join_desk, 469, 0x00},
    {mission_keys_join_session, 61, 0x01},  {mission_keys_join_session, 67, 0x41},
    {mission_keys_join_session, 68, 0x72},  {mission_keys_join_session, 69, 0x65},
    {mission_keys_join_session, 70, 0x61},  {mission_keys_join_session, 71, 0x2d},
    {mission_keys_join_session, 72, 0x30},  {mission_keys_join_session, 73, 0x31},
    {mission_keys_join_session, 74, 0x32},  {mission_keys_join_session, 75, 0x33},
    {mission_keys_join_session, 76, 0x34},  {mission_keys_join_session, 77, 0x35},
    {mission_keys_join_session, 78, 0x36},  {mission_keys_join_session, 79, 0x37},
    {mission_keys_join_session, 80, 0x38},  {mission_keys_join_session, 81, 0x39},
    {mission_keys_join_session, 82, 0x61},  {mission_keys_join_session, 83, 0x62},
    {mission_keys_join_session, 84, 0x63},  {mission_keys_join_session, 85, 0x64},
    {mission_keys_join_session, 86, 0x65},  {mission_keys_join_session, 87, 0x66},
    {mission_keys_join_session, 88, 0x67},  {mission_keys_join_session, 89, 0x68},
    {mission_keys_join_session, 90, 0x69},  {mission_keys_join_session, 91, 0x6a},
    {mission_keys_join_session, 92, 0x6b},  {mission_keys_join_session, 93, 0x6c},
    {mission_keys_join_session, 94, 0x6d},  {mission_keys_join_session, 95, 0x6e},
    {mission_keys_join_session, 96, 0x6f},  {mission_keys_join_session, 97, 0x70},
    {mission_keys_join_session, 98, 0x71},  {mission_keys_join_session, 99, 0x72},
    {mission_keys_join_session, 100, 0x73}, {mission_keys_join_session, 101, 0x74},
    {mission_keys_join_session, 102, 0x75}, {mission_keys_join_session, 103, 0x00},
    {mission_keys_join_desk, 421, 0x01},    {mission_keys_join_desk, 469, 0x00},
    {mission_keys_join_session, 61, 0x01},  {mission_keys_join_session, 67, 0x41},
    {mission_keys_join_session, 68, 0x72},  {mission_keys_join_session, 69, 0x65},
    {mission_keys_join_session, 70, 0x61},  {mission_keys_join_session, 71, 0x2d},
    {mission_keys_join_session, 72, 0x30},  {mission_keys_join_session, 73, 0x31},
    {mission_keys_join_session, 74, 0x32},  {mission_keys_join_session, 75, 0x33},
    {mission_keys_join_session, 76, 0x34},  {mission_keys_join_session, 77, 0x35},
    {mission_keys_join_session, 78, 0x36},  {mission_keys_join_session, 79, 0x37},
    {mission_keys_join_session, 80, 0x38},  {mission_keys_join_session, 81, 0x39},
    {mission_keys_join_session, 82, 0x61},  {mission_keys_join_session, 83, 0x62},
    {mission_keys_join_session, 84, 0x63},  {mission_keys_join_session, 85, 0x64},
    {mission_keys_join_session, 86, 0x65},  {mission_keys_join_session, 87, 0x66},
    {mission_keys_join_session, 88, 0x67},  {mission_keys_join_session, 89, 0x68},
    {mission_keys_join_session, 90, 0x69},  {mission_keys_join_session, 91, 0x6a},
    {mission_keys_join_session, 92, 0x6b},  {mission_keys_join_session, 93, 0x6c},
    {mission_keys_join_session, 94, 0x6d},  {mission_keys_join_session, 95, 0x6e},
    {mission_keys_join_session, 96, 0x6f},  {mission_keys_join_session, 97, 0x70},
    {mission_keys_join_session, 98, 0x71},  {mission_keys_join_session, 99, 0x72},
    {mission_keys_join_session, 100, 0x73}, {mission_keys_join_session, 101, 0x74},
    {mission_keys_join_session, 102, 0x75}, {mission_keys_join_session, 103, 0x00},
    {mission_keys_join_desk, 421, 0x01},    {mission_keys_join_desk, 469, 0x00},
    {mission_keys_join_session, 61, 0x01},  {mission_keys_join_session, 67, 0x41},
    {mission_keys_join_session, 68, 0x72},  {mission_keys_join_session, 69, 0x65},
    {mission_keys_join_session, 70, 0x61},  {mission_keys_join_session, 71, 0x2d},
    {mission_keys_join_session, 72, 0x30},  {mission_keys_join_session, 73, 0x31},
    {mission_keys_join_session, 74, 0x32},  {mission_keys_join_session, 75, 0x33},
    {mission_keys_join_session, 76, 0x34},  {mission_keys_join_session, 77, 0x35},
    {mission_keys_join_session, 78, 0x36},  {mission_keys_join_session, 79, 0x37},
    {mission_keys_join_session, 80, 0x38},  {mission_keys_join_session, 81, 0x39},
    {mission_keys_join_session, 82, 0x61},  {mission_keys_join_session, 83, 0x62},
    {mission_keys_join_session, 84, 0x63},  {mission_keys_join_session, 85, 0x64},
    {mission_keys_join_session, 86, 0x65},  {mission_keys_join_session, 87, 0x66},
    {mission_keys_join_session, 88, 0x67},  {mission_keys_join_session, 89, 0x68},
    {mission_keys_join_session, 90, 0x69},  {mission_keys_join_session, 91, 0x6a},
    {mission_keys_join_session, 92, 0x6b},  {mission_keys_join_session, 93, 0x6c},
    {mission_keys_join_session, 94, 0x6d},  {mission_keys_join_session, 95, 0x6e},
    {mission_keys_join_session, 96, 0x6f},  {mission_keys_join_session, 97, 0x70},
    {mission_keys_join_session, 98, 0x71},  {mission_keys_join_session, 99, 0x72},
    {mission_keys_join_session, 100, 0x73}, {mission_keys_join_session, 101, 0x74},
    {mission_keys_join_session, 102, 0x75}, {mission_keys_join_session, 103, 0x00},
    {mission_keys_join_desk, 421, 0x01},    {mission_keys_join_desk, 469, 0x00},
    {mission_keys_join_session, 61, 0x01},  {mission_keys_join_session, 67, 0x41},
    {mission_keys_join_session, 68, 0x72},  {mission_keys_join_session, 69, 0x65},
    {mission_keys_join_session, 70, 0x61},  {mission_keys_join_session, 71, 0x2d},
    {mission_keys_join_session, 72, 0x30},  {mission_keys_join_session, 73, 0x31},
    {mission_keys_join_session, 74, 0x32},  {mission_keys_join_session, 75, 0x33},
    {mission_keys_join_session, 76, 0x34},  {mission_keys_join_session, 77, 0x35},
    {mission_keys_join_session, 78, 0x36},  {mission_keys_join_session, 79, 0x37},
    {mission_keys_join_session, 80, 0x38},  {mission_keys_join_session, 81, 0x39},
    {mission_keys_join_session, 82, 0x61},  {mission_keys_join_session, 83, 0x62},
    {mission_keys_join_session, 84, 0x63},  {mission_keys_join_session, 85, 0x64},
    {mission_keys_join_session, 86, 0x65},  {mission_keys_join_session, 87, 0x66},
    {mission_keys_join_session, 88, 0x67},  {mission_keys_join_session, 89, 0x68},
    {mission_keys_join_session, 90, 0x69},  {mission_keys_join_session, 91, 0x6a},
    {mission_keys_join_session, 92, 0x6b},  {mission_keys_join_session, 93, 0x6c},
    {mission_keys_join_session, 94, 0x6d},  {mission_keys_join_session, 95, 0x6e},
    {mission_keys_join_session, 96, 0x6f},  {mission_keys_join_session, 97, 0x70},
    {mission_keys_join_session, 98, 0x71},  {mission_keys_join_session, 99, 0x72},
    {mission_keys_join_session, 100, 0x73}, {mission_keys_join_session, 101, 0x74},
    {mission_keys_join_session, 102, 0x75}, {mission_keys_join_session, 103, 0x00},
    {mission_keys_join_desk, 469, 0x00},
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

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MissionKeysJoinCall {
    MissionKeysJoinCalled called{};
    uint8_t argument_count{};
    MissionKeysJoinRef arguments[3]{};
    MissionKeysJoinRef result{};
};

inline constexpr MissionKeysJoinCall mission_keys_join_calls[] = {
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_wide, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_wide, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_text, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {mission_keys_join_calls_copy_limited,
     3,
     {{-3, 0}, {mission_keys_join_host_text, 0}, {-1, 64}},
     {-1, 0}},
    {mission_keys_join_calls_copy_limited,
     3,
     {{-3, 0}, {mission_keys_join_session, 117}, {-1, 32}},
     {-1, 0}},
    {mission_keys_join_calls_copy_limited, 3, {{-3, 0}, {-3, 0}, {-1, 64}}, {-1, 0}},
    {mission_keys_join_calls_copy_limited,
     3,
     {{-3, 0}, {mission_keys_join_map_text, 0}, {-1, 32}},
     {-1, 0}},
    {mission_keys_join_calls_copy_limited,
     3,
     {{-3, 0}, {mission_keys_join_session, 117}, {-1, 32}},
     {-1, 0}},
    {mission_keys_join_calls_copy_limited,
     3,
     {{-3, 0}, {mission_keys_join_game_text, 0}, {-1, 64}},
     {-1, 0}},
    {mission_keys_join_calls_bind_list, 3, {{-1, 4}, {-1, 4008636142}, {-3, 0}}, {-1, 0}},
    {mission_keys_join_calls_bind_leave, 2, {{-1, 9}, {-3, 0}}, {-1, 0}},
    {mission_keys_join_calls_release, 1, {{mission_keys_join_mtext, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_wide, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_wide, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_text, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_copy_limited,
     3,
     {{-3, 0}, {mission_keys_join_host_text, 0}, {-1, 64}},
     {-1, 0}},
    {mission_keys_join_calls_copy_limited,
     3,
     {{-3, 0}, {mission_keys_join_session, 117}, {-1, 32}},
     {-1, 0}},
    {mission_keys_join_calls_copy_limited, 3, {{-3, 0}, {-3, 0}, {-1, 64}}, {-1, 0}},
    {mission_keys_join_calls_copy_limited,
     3,
     {{-3, 0}, {mission_keys_join_map_text, 0}, {-1, 32}},
     {-1, 0}},
    {mission_keys_join_calls_copy_limited,
     3,
     {{-3, 0}, {mission_keys_join_session, 117}, {-1, 32}},
     {-1, 0}},
    {mission_keys_join_calls_copy_limited,
     3,
     {{-3, 0}, {mission_keys_join_game_text, 0}, {-1, 64}},
     {-1, 0}},
    {mission_keys_join_calls_bind_list, 3, {{-1, 4}, {-1, 4008636142}, {-3, 0}}, {-1, 0}},
    {mission_keys_join_calls_bind_leave, 2, {{-1, 9}, {-3, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_wide, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_wide, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_text, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {mission_keys_join_calls_copy_limited,
     3,
     {{-3, 0}, {mission_keys_join_host_text, 0}, {-1, 64}},
     {-1, 0}},
    {mission_keys_join_calls_copy_limited,
     3,
     {{-3, 0}, {mission_keys_join_session, 117}, {-1, 32}},
     {-1, 0}},
    {mission_keys_join_calls_copy_whole, 2, {{-3, 0}, {mission_keys_join_mtext, 1}}, {-1, 0}},
    {mission_keys_join_calls_copy_limited,
     3,
     {{-3, 0}, {mission_keys_join_map_text, 0}, {-1, 32}},
     {-1, 0}},
    {mission_keys_join_calls_copy_limited,
     3,
     {{-3, 0}, {mission_keys_join_session, 117}, {-1, 32}},
     {-1, 0}},
    {mission_keys_join_calls_copy_limited,
     3,
     {{-3, 0}, {mission_keys_join_game_text, 0}, {-1, 64}},
     {-1, 0}},
    {mission_keys_join_calls_bind_list, 3, {{-1, 4}, {-1, 4008636142}, {-3, 0}}, {-1, 0}},
    {mission_keys_join_calls_bind_leave, 2, {{-1, 9}, {-3, 0}}, {-1, 0}},
    {mission_keys_join_calls_release, 1, {{mission_keys_join_mtext, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_wide, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_wide, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_number, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {mission_keys_join_calls_read_text, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {mission_keys_join_calls_read_text, 3, {{-1, 119}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {mission_keys_join_calls_release, 1, {{mission_keys_join_mtext, 0}}, {-1, 0}},
    {mission_keys_join_calls_copy_limited,
     3,
     {{-3, 0}, {mission_keys_join_host_text, 0}, {-1, 64}},
     {-1, 0}},
    {mission_keys_join_calls_copy_limited,
     3,
     {{-3, 0}, {mission_keys_join_session, 117}, {-1, 32}},
     {-1, 0}},
    {mission_keys_join_calls_copy_whole, 2, {{-3, 0}, {mission_keys_join_mtext, 1}}, {-1, 0}},
    {mission_keys_join_calls_copy_limited,
     3,
     {{-3, 0}, {mission_keys_join_map_text, 0}, {-1, 32}},
     {-1, 0}},
    {mission_keys_join_calls_copy_limited,
     3,
     {{-3, 0}, {mission_keys_join_session, 117}, {-1, 32}},
     {-1, 0}},
    {mission_keys_join_calls_copy_limited,
     3,
     {{-3, 0}, {mission_keys_join_game_text, 0}, {-1, 64}},
     {-1, 0}},
    {mission_keys_join_calls_bind_list, 3, {{-1, 4}, {-1, 4008636142}, {-3, 0}}, {-1, 0}},
    {mission_keys_join_calls_bind_leave, 2, {{-1, 9}, {-3, 0}}, {-1, 0}},
    {mission_keys_join_calls_release, 1, {{mission_keys_join_mtext, 0}}, {-1, 0}},
    {mission_keys_join_calls_allocate, 1, {{-1, 135}}, {-1, 0}},
};
// End of reference cases kgxhzxyvkr.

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

void check_recorded_children() {
    // Places seven children whose first word is a method table.
    struct Kids {
        uint8_t bytes[7][48]{};

        void place_all(SevenChildren& parent) {
            for (int index = 0; index < 7; ++index) {
                parent.child[index] = static_cast<oa_ref32>(0x80 + index);
                place(parent.child[index], bytes[index]);
            }
        }
    };

    for (const auto& item : ui_signal_seven_children_cases) {
        clear_store();
        const auto calls =
            std::span(ui_signal_seven_children_calls).subspan(item.first_call, item.call_count);
        OA_CHECK(calls.size() == 7);

        struct Count {
            int seen = 0;
            int32_t flag = 0;
        } count{0, static_cast<int32_t>(calls[0].arguments[1].offset)};

        OA_CHECK(calls[0].arguments[2].offset == 0);
        SevenChildHooks hooks{};
        hooks.context = &count;
        hooks.store = lobby_store();
        hooks.signal = [](void* context, oa_ref32 child, int32_t flag, int32_t zero) {
            auto* count = static_cast<Count*>(context);
            OA_CHECK(child == static_cast<oa_ref32>(0x80 + count->seen));
            count->seen += 1;
            OA_CHECK(flag == count->flag && zero == 0);
        };
        Kids kids;
        SevenChildren parent{};
        kids.place_all(parent);
        if (count.flag == 1)
            ui_signal_seven_children(parent, hooks);
        else
            ui_clear_seven_children(parent, hooks);
        OA_CHECK(count.seen == static_cast<int>(calls.size()));
    }
    for (const auto& item : ui_clear_seven_children_cases) {
        clear_store();
        const auto calls =
            std::span(ui_clear_seven_children_calls).subspan(item.first_call, item.call_count);
        OA_CHECK(calls.size() == 7);
        OA_CHECK(calls[0].arguments[1].offset == 0 && calls[0].arguments[2].offset == 0);

        struct Count {
            int seen = 0;
        } count;

        SevenChildHooks hooks{};
        hooks.context = &count;
        hooks.store = lobby_store();
        hooks.signal = [](void* context, oa_ref32 child, int32_t flag, int32_t zero) {
            auto* count = static_cast<Count*>(context);
            OA_CHECK(child == static_cast<oa_ref32>(0x80 + count->seen));
            count->seen += 1;
            OA_CHECK(flag == 0 && zero == 0);
        };
        Kids kids;
        SevenChildren parent{};
        kids.place_all(parent);
        ui_clear_seven_children(parent, hooks);
        OA_CHECK(count.seen == 7);
    }
    for (const auto& item : ui_create_seven_children_cases) {
        clear_store();
        const auto calls =
            std::span(ui_create_seven_children_calls).subspan(item.first_call, item.call_count);
        bool missing = false;
        std::size_t sizes[7]{};
        int allocated = 0;
        for (const auto& call : calls) {
            if (call.called != ui_create_seven_children_calls_allocate)
                continue;
            OA_CHECK(allocated < 7);
            if (allocated < 7)
                sizes[allocated] = static_cast<std::size_t>(call.arguments[0].offset);
            missing = call.result.buffer < 0;
            allocated += 1;
        }
        OA_CHECK(allocated == 7);
        // The routine writes the seven slots and each child's method word.
        for (const auto& change : std::span(ui_create_seven_children_changes)
                                      .subspan(item.first_change, item.change_count)) {
            if (change.buffer == ui_create_seven_children_parent)
                OA_CHECK(change.offset < sizeof(SevenChildren));
            else
                OA_CHECK(change.offset < sizeof(uint32_t));
        }
        if (missing)
            continue;

        struct Count {
            int seen = 0;
        } count;

        SevenChildHooks hooks{};
        hooks.context = &count;
        hooks.store = lobby_store();
        hooks.method_table = [](void*, int32_t slot) { return static_cast<uint32_t>(0x60 + slot); };
        hooks.signal = [](void* context, oa_ref32 child, int32_t flag, int32_t zero) {
            static_cast<Count*>(context)->seen += 1;
            OA_CHECK(block_bytes(child) != nullptr && flag == 1 && zero == 0);
        };
        SevenChildren parent{};
        OA_CHECK(ui_create_seven_children(parent, hooks) == &parent);
        OA_CHECK(count.seen == 7);
        OA_CHECK(g_sizes.size() == 7);
        for (int index = 0; index < 7 && static_cast<std::size_t>(index) < g_sizes.size();
             ++index) {
            OA_CHECK(g_sizes[static_cast<std::size_t>(index)] == sizes[index]);
            OA_CHECK(block_bytes(parent.child[index]) != nullptr);
        }
    }
    for (const auto& item : ui_free_seven_children_cases) {
        clear_store();
        const auto calls =
            std::span(ui_free_seven_children_calls).subspan(item.first_call, item.call_count);
        const UiFreeSevenChildrenRef children[] = {
            item.parent_c0,
            item.parent_c1,
            item.parent_c2,
            item.parent_c3,
            item.parent_c4,
            item.parent_c5,
            item.parent_c6
        };
        bool live = false;
        for (const auto& child : children)
            live = live || child.buffer >= 0;
        if (!live) {
            for (const auto& call : calls) {
                if (call.called == ui_free_seven_children_calls_release)
                    OA_CHECK(call.arguments[0].buffer < 0);
            }
            continue;
        }

        struct Count {
            int seen = 0;
        } count;

        SevenChildHooks hooks{};
        hooks.context = &count;
        hooks.store = lobby_store();
        hooks.signal = [](void* context, oa_ref32 child, int32_t flag, int32_t zero) {
            static_cast<Count*>(context)->seen += 1;
            OA_CHECK(child != 0 && flag == 0 && zero == 0);
        };
        SevenChildren parent{};
        for (int index = 0; index < 7; ++index)
            parent.child[index] = store_allocate(nullptr, 8);
        const SevenChildren kept = parent;
        ui_free_seven_children(parent, hooks);
        OA_CHECK(count.seen == 7);
        // The program releases the seven children in slot order.
        std::size_t at = 0;
        for (const auto& call : calls) {
            if (call.called != ui_free_seven_children_calls_release)
                continue;
            OA_CHECK(at < g_released.size() && at < 7);
            if (at < g_released.size() && at < 7)
                OA_CHECK(g_released[at] == kept.child[at]);
            at += 1;
        }
        OA_CHECK(at == g_released.size());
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

void check_recorded_screens() {
    for (const auto& item : select_game_destroy_cases) {
        clear_store();
        SelectGame screen{};
        screen.extra = item.dialog_extra.buffer < 0 ? 0 : 0x90;

        struct Count {
            int extras = 0;
            int closes = 0;
            const KingdomsWindow* screen = nullptr;
        } count;

        count.screen = &screen.window;
        ScreenHooks hooks{};
        hooks.context = &count;
        hooks.store = lobby_store();
        hooks.release_extra = [](void* context, oa_ref32 block) {
            OA_CHECK(block == 0x90);
            static_cast<Count*>(context)->extras += 1;
        };
        hooks.close_dialog = [](void* context, KingdomsWindow& screen) {
            OA_CHECK(&screen == static_cast<Count*>(context)->screen);
            static_cast<Count*>(context)->closes += 1;
        };
        select_game_destroy(screen, hooks);
        const auto calls =
            std::span(select_game_destroy_calls).subspan(item.first_call, item.call_count);
        int recorded_extras = 0;
        for (const auto& call : calls)
            if (call.called == select_game_destroy_calls_drop_extra)
                recorded_extras += 1;
        OA_CHECK(count.extras == recorded_extras);
        OA_CHECK(count.closes == 1);
        // Every byte the program changes is the dialog's own, which the close
        // call releases.
        for (const auto& change :
             std::span(select_game_destroy_changes).subspan(item.first_change, item.change_count))
            OA_CHECK(change.buffer == select_game_destroy_dialog);
    }
    for (const auto& item : ui_open_select_game_cases) {
        clear_store();
        const auto calls =
            std::span(ui_open_select_game_calls).subspan(item.first_call, item.call_count);
        bool found = false;
        bool alloc_fails = false;
        int alloc_size = 0;
        for (const auto& call : calls) {
            if (call.called == ui_open_select_game_calls_find_dialog)
                found = call.result.buffer >= 0;
            if (call.called == ui_open_select_game_calls_allocate) {
                alloc_size = static_cast<int>(call.arguments[0].offset);
                alloc_fails = call.result.buffer < 0;
            }
        }

        struct Count {
            int opens = 0;
            KingdomsWindow dialog{};
            bool found = false;
        } count;

        count.found = found;
        ScreenHooks hooks{};
        hooks.context = &count;
        hooks.store = lobby_store();
        hooks.find_dialog = [](void* context, const char*, const char*) -> KingdomsWindow* {
            auto* count = static_cast<Count*>(context);
            return count->found ? &count->dialog : nullptr;
        };
        hooks.open_follow = [](void* context, oa_ref32 follow, int32_t flag) {
            OA_CHECK(block_bytes(follow) != nullptr);
            OA_CHECK(flag == 0);
            static_cast<Count*>(context)->opens += 1;
        };
        g_fail_size = alloc_fails ? static_cast<std::size_t>(alloc_size) : 0;
        ui_open_select_game(item.reason, hooks);
        g_fail_size = 0;
        if (item.reason != 4) {
            OA_CHECK(count.opens == 0);
            OA_CHECK(g_sizes.empty());
        } else if (alloc_fails) {
            OA_CHECK(count.opens == 0);
        } else {
            OA_CHECK(count.opens == 1);
            OA_CHECK(saw(static_cast<std::size_t>(alloc_size)));
            OA_CHECK(count.dialog.close == ui_open_select_game_changes[item.first_change].value);
        }
    }
    for (const auto& item : select_player_destroy_cases) {
        const auto calls =
            std::span(select_player_destroy_calls).subspan(item.first_call, item.call_count);
        bool focused = false;
        for (const auto& call : calls)
            if (call.called == select_player_destroy_calls_find_dialog)
                focused = call.result.buffer >= 0;

        struct Count {
            int focuses = 0;
            int closes = 0;
            bool focused = false;
            KingdomsWindow label{};
        } count{0, 0, focused, {}};

        ScreenHooks hooks{};
        hooks.context = &count;
        hooks.store = lobby_store();
        hooks.find_label = [](void* context, const char*, const char*) -> KingdomsWindow* {
            auto* count = static_cast<Count*>(context);
            return count->focused ? &count->label : nullptr;
        };
        hooks.focus_widget = [](void* context, KingdomsWindow* widget) {
            OA_CHECK(widget == &static_cast<Count*>(context)->label);
            static_cast<Count*>(context)->focuses += 1;
        };
        hooks.close_dialog = [](void* context, KingdomsWindow&) {
            static_cast<Count*>(context)->closes += 1;
        };
        PlayerScreen screen{};
        select_player_destroy(screen, hooks);
        OA_CHECK(count.focuses == (focused ? 1 : 0));
        OA_CHECK(count.closes == 1);
        for (const auto& change :
             std::span(select_player_destroy_changes).subspan(item.first_change, item.change_count))
            OA_CHECK(change.buffer == select_player_destroy_dialog);
    }
    for (const auto& item : select_player_and_campaign_destroy_cases) {
        const auto calls = std::span(select_player_and_campaign_destroy_calls)
                               .subspan(item.first_call, item.call_count);
        bool focused = false;
        for (const auto& call : calls)
            if (call.called == select_player_and_campaign_destroy_calls_find_dialog)
                focused = call.result.buffer >= 0;

        struct Count {
            int focuses = 0;
            int closes = 0;
            bool focused = false;
            KingdomsWindow label{};
        } count{0, 0, focused, {}};

        ScreenHooks hooks{};
        hooks.context = &count;
        hooks.store = lobby_store();
        hooks.find_label = [](void* context, const char*, const char*) -> KingdomsWindow* {
            auto* count = static_cast<Count*>(context);
            return count->focused ? &count->label : nullptr;
        };
        hooks.focus_widget = [](void* context, KingdomsWindow*) {
            static_cast<Count*>(context)->focuses += 1;
        };
        hooks.close_dialog = [](void* context, KingdomsWindow&) {
            static_cast<Count*>(context)->closes += 1;
        };
        PlayerScreen screen{};
        select_player_and_campaign_destroy(screen, hooks);
        OA_CHECK(count.focuses == (focused ? 1 : 0));
        OA_CHECK(count.closes == 1);
        for (const auto& change : std::span(select_player_and_campaign_destroy_changes)
                                      .subspan(item.first_change, item.change_count))
            OA_CHECK(change.buffer == select_player_and_campaign_destroy_dialog);
    }
    for (const auto& item : bod_main_destroy_cases) {
        clear_store();
        const auto calls =
            std::span(bod_main_destroy_calls).subspan(item.first_call, item.call_count);
        BookScreen screen{};
        screen.title.length = item.screen_len_b;
        screen.title.capacity = item.screen_cap_b;
        screen.subtitle.length = item.screen_len_a;
        screen.subtitle.capacity = item.screen_cap_a;
        if (item.screen_chars_b.buffer >= 0)
            screen.title.characters = place_text(0x601, "t", item.text_b_share);
        if (item.screen_chars_a.buffer >= 0)
            screen.subtitle.characters = place_text(0x701, "s", item.text_a_share);

        struct Bag {
            int panels = 0;
        } bag;

        ScreenHooks hooks{};
        hooks.context = &bag;
        hooks.store = lobby_store();
        hooks.release_panel = [](void* context, KingdomsWindow&) {
            static_cast<Bag*>(context)->panels += 1;
        };
        bod_main_destroy(screen, hooks);
        OA_CHECK(bag.panels == 1);
        OA_CHECK(
            screen.title.characters == 0 && screen.title.length == 0 && screen.title.capacity == 0
        );
        OA_CHECK(
            screen.subtitle.characters == 0 && screen.subtitle.length == 0 &&
            screen.subtitle.capacity == 0
        );
        // The program releases the subtitle's block, then the title's.
        std::vector<oa_ref32> expected;
        for (const auto& call : calls) {
            if (call.called != bod_main_destroy_calls_release)
                continue;
            expected.push_back(call.arguments[0].buffer == bod_main_destroy_text_a ? 0x700 : 0x600);
        }
        OA_CHECK(g_released == expected);
        for (const auto& change :
             std::span(bod_main_destroy_changes).subspan(item.first_change, item.change_count)) {
            const oa_ref32 block = change.buffer == bod_main_destroy_text_a   ? 0x700
                                   : change.buffer == bod_main_destroy_text_b ? 0x600
                                                                              : 0;
            if (block != 0) {
                OA_CHECK(block_bytes(block) != nullptr);
                if (block_bytes(block) != nullptr)
                    OA_CHECK(block_bytes(block)[change.offset] == change.value);
            }
        }
    }
    for (const auto& item : choose_map_menu_destroy_cases) {
        clear_store();
        const auto calls =
            std::span(choose_map_menu_destroy_calls).subspan(item.first_call, item.call_count);
        profiles::MapChooser menu{};
        if (item.menu_name_a.buffer >= 0)
            menu.selected = store_allocate(nullptr, 4);
        if (item.menu_name_b.buffer >= 0)
            menu.original = store_allocate(nullptr, 4);
        oa_ref32 names = 0;
        oa_ref32 files = 0;
        if (item.menu_begin_a.buffer >= 0) {
            names = store_allocate(nullptr, 8);
            menu.names.begin = names;
            menu.names.end = names + static_cast<oa_ref32>(item.menu_end_a.offset);
            const oa_ref32 entry = 0x51;
            std::memcpy(block_bytes(names), &entry, sizeof entry);
        }
        if (item.menu_begin_b.buffer >= 0) {
            files = store_allocate(nullptr, 8);
            menu.files.begin = files;
            menu.files.end = files + static_cast<oa_ref32>(item.menu_end_b.offset);
            const oa_ref32 entry = 0x52;
            std::memcpy(block_bytes(files), &entry, sizeof entry);
        }
        const oa_ref32 selected = menu.selected;
        const oa_ref32 original = menu.original;

        struct Bag {
            int closes = 0;
            std::vector<oa_ref32> items;
            const KingdomsWindow* dialog = nullptr;
        } bag;

        bag.dialog = &menu.dialog;
        ScreenHooks hooks{};
        hooks.context = &bag;
        hooks.store = lobby_store();
        hooks.release_item = [](void* context, oa_ref32 item) {
            static_cast<Bag*>(context)->items.push_back(item);
        };
        hooks.close_dialog = [](void* context, KingdomsWindow& screen) {
            OA_CHECK(&screen == static_cast<Bag*>(context)->dialog);
            static_cast<Bag*>(context)->closes += 1;
        };
        choose_map_menu_destroy(menu, hooks);
        OA_CHECK(bag.closes == 1);
        OA_CHECK(menu.selected == 0 && menu.original == 0);
        OA_CHECK(menu.names.begin == 0 && menu.names.end == 0);
        OA_CHECK(menu.files.begin == 0 && menu.files.end == 0);
        // The releases and entry destroys in the program's order, up to the
        // dialog's own release.
        std::vector<oa_ref32> expected_releases;
        std::vector<oa_ref32> expected_items;
        for (const auto& call : calls) {
            if (call.called == choose_map_menu_destroy_calls_release) {
                const int8_t buffer = call.arguments[0].buffer;
                expected_releases.push_back(
                    buffer == choose_map_menu_destroy_label_a   ? selected
                    : buffer == choose_map_menu_destroy_label_b ? original
                    : buffer == choose_map_menu_destroy_vec_a   ? names
                    : buffer == choose_map_menu_destroy_vec_b   ? files
                                                                : 0
                );
            }
            if (call.called == choose_map_menu_destroy_calls_element)
                expected_items.push_back(
                    call.arguments[0].buffer == choose_map_menu_destroy_vec_a ? 0x51 : 0x52
                );
            if (call.called == choose_map_menu_destroy_calls_release_dialog)
                break;
        }
        OA_CHECK(g_released == expected_releases);
        OA_CHECK(bag.items == expected_items);
        // The vectors' words end cleared; the other changed bytes are the
        // dialog's own, which the close call releases.
        uint8_t bytes[sizeof menu];
        std::memcpy(bytes, &menu, sizeof bytes);
        for (const auto& change : std::span(choose_map_menu_destroy_changes)
                                      .subspan(item.first_change, item.change_count)) {
            OA_CHECK(change.buffer == choose_map_menu_destroy_menu);
            if (change.offset >= offsetof(profiles::MapChooser, names) &&
                change.offset < sizeof bytes)
                OA_CHECK(bytes[change.offset] == change.value);
        }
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

void check_recorded_battle() {
    for (const auto& item : ui_destroy_battle_menu_cases) {
        clear_store();
        const auto calls =
            std::span(ui_destroy_battle_menu_calls).subspan(item.first_call, item.call_count);
        bool panel = false;
        bool alloc_fails = false;
        int alloc_size = 0;
        for (const auto& call : calls) {
            if (call.called == ui_destroy_battle_menu_calls_find_dialog)
                panel = call.result.buffer >= 0;
            if (call.called == ui_destroy_battle_menu_calls_allocate) {
                alloc_size = static_cast<int>(call.arguments[0].offset);
                alloc_fails = call.result.buffer < 0;
            }
        }

        struct Bag {
            int modes = 0;
            int releases = 0;
            bool panel = false;
            KingdomsWindow window{};
        } bag{0, 0, panel, {}};

        FrontendSession session{};
        session.mode = static_cast<int32_t>(item.session_mode);
        session.joined = 1;
        session.carried_flag = item.session_mark;
        std::memcpy(session.title, "Hello", sizeof "Hello");
        BattleLeaveHooks hooks{};
        quiet_play(hooks.play);
        hooks.context = &bag;
        hooks.lock_screen = [](void*) {};
        hooks.hide_layer = [](void*) {};
        hooks.unlock_screen = [](void*) {};
        hooks.find_dialog = [](void* context, const char*, const char*) -> KingdomsWindow* {
            auto* bag = static_cast<Bag*>(context);
            return bag->panel ? &bag->window : nullptr;
        };
        hooks.release_widget = [](void* context, KingdomsWindow* widget) {
            OA_CHECK(widget != nullptr);
            static_cast<Bag*>(context)->releases += 1;
        };
        hooks.destroy_widget = [](void*, KingdomsWindow*, int32_t flag) { OA_CHECK(flag == 1); };
        hooks.disconnect = [](void*) {};
        hooks.notify_session = [](void*, uint32_t, const char* title) {
            OA_CHECK(title != nullptr);
        };
        hooks.open_mode = [](void* context, oa_ref32, uint8_t, int32_t mode) {
            OA_CHECK(mode == 1);
            static_cast<Bag*>(context)->modes += 1;
        };
        g_fail_size = alloc_fails ? static_cast<std::size_t>(alloc_size) : 0;
        ui_destroy_battle_menu(session, static_cast<int32_t>(item.unused), hooks);
        g_fail_size = 0;
        OA_CHECK(bag.releases == (panel ? 1 : 0));
        uint8_t expect_joined = 1;
        for (const auto& change : std::span(ui_destroy_battle_menu_changes)
                                      .subspan(item.first_change, item.change_count)) {
            if (change.buffer == ui_destroy_battle_menu_session && change.offset == 61)
                expect_joined = change.value;
        }
        OA_CHECK(session.joined == expect_joined);
        if (item.session_mode == 2) {
            OA_CHECK(session.joined == 0);
            OA_CHECK(bag.modes == (alloc_fails ? 0 : 1));
            if (!alloc_fails)
                OA_CHECK(saw(static_cast<std::size_t>(alloc_size)));
        } else {
            OA_CHECK(session.joined == 1);
            OA_CHECK(saw(static_cast<std::size_t>(alloc_size)));
        }
    }
    for (const auto& item : battle_menu_destroy_cases) {
        clear_store();
        const auto calls =
            std::span(battle_menu_destroy_calls).subspan(item.first_call, item.call_count);
        BattleMenuScreen screen{};
        screen.mode = static_cast<int32_t>(item.menu_mode);
        screen.list_live = item.menu_report;
        screen.list_quiet = item.menu_reported;
        const bool owned = item.menu_owned.buffer >= 0;
        screen.block = owned ? store_allocate(nullptr, 4) : 0;
        const oa_ref32 block = screen.block;
        const bool pictures = item.menu_begin_a.buffer >= 0;
        const bool sounds = item.menu_begin_b.buffer >= 0;
        if (pictures) {
            screen.pictures.begin = store_allocate(nullptr, 8);
            screen.pictures.end =
                screen.pictures.begin + static_cast<oa_ref32>(item.menu_end_a.offset);
            std::memset(block_bytes(screen.pictures.begin), 0, 8);
        }
        if (sounds) {
            screen.sounds.begin = store_allocate(nullptr, 8);
            screen.sounds.end = screen.sounds.begin + static_cast<oa_ref32>(item.menu_end_b.offset);
            std::memset(block_bytes(screen.sounds.begin), 0, 8);
        }
        if (item.menu_chars_b.buffer >= 0)
            screen.title.characters = place_text(0x601, "t", item.text_b_share);
        if (item.menu_chars_a.buffer >= 0)
            screen.subtitle.characters = place_text(0x701, "s", item.text_a_share);

        struct Bag {
            int writes = 0;
            int binds = 0;
            int panels = 0;
            int blocks = 0;
            int items = 0;
            oa_ref32 block = 0;
            const char* section = nullptr;
        } bag{};

        bag.block = block;
        FrontendSession session{};
        session.list_open = static_cast<int32_t>(item.session_link);
        session.token = item.session_aux;
        uint8_t mark = 1;
        BattleDestroyHooks hooks{};
        hooks.context = &bag;
        hooks.store = lobby_store();
        hooks.bind_list = [](void* context, int32_t, uint32_t) {
            static_cast<Bag*>(context)->binds += 1;
        };
        hooks.write_options = [](void* context, int32_t, const char* section) {
            auto* bag = static_cast<Bag*>(context);
            bag->writes += 1;
            bag->section = section;
        };
        hooks.release_block = [](void* context, oa_ref32 block) {
            OA_CHECK(block == static_cast<Bag*>(context)->block);
            static_cast<Bag*>(context)->blocks += 1;
        };
        hooks.release_menu = [](void*) {};
        hooks.release_panel = [](void* context, BattleMenuScreen* screen) {
            OA_CHECK(screen != nullptr);
            static_cast<Bag*>(context)->panels += 1;
        };
        hooks.release_item = [](void* context, oa_ref32) {
            static_cast<Bag*>(context)->items += 1;
        };
        battle_menu_destroy(screen, session, mark, hooks);
        OA_CHECK(item.cleared_written);
        OA_CHECK(mark == item.cleared_after);
        OA_CHECK(bag.panels == 1);
        OA_CHECK(bag.blocks == (owned ? 1 : 0));
        if (owned)
            OA_CHECK(released(block));
        const bool reports = item.menu_mode != 2;
        OA_CHECK(bag.writes == (reports ? 1 : 0));
        if (reports) {
            const char* section =
                item.menu_mode == 0 ? "Skirmish GameOptions" : "Netgame GameOptions";
            OA_CHECK(bag.section != nullptr && std::strcmp(bag.section, section) == 0);
        }
        const bool bind =
            item.menu_report != 0 && item.menu_reported == 0 && item.session_link != 0;
        OA_CHECK(bag.binds == (bind ? 1 : 0));
        int recorded_items = 0;
        int recorded_releases = 0;
        for (const auto& call : calls) {
            if (call.called == battle_menu_destroy_calls_element)
                recorded_items += 1;
            if (call.called == battle_menu_destroy_calls_release)
                recorded_releases += 1;
            if (call.called == battle_menu_destroy_calls_finish)
                break;
        }
        OA_CHECK(bag.items == recorded_items);
        OA_CHECK(static_cast<int>(g_released.size()) == recorded_releases);
        for (const auto& change :
             std::span(battle_menu_destroy_changes).subspan(item.first_change, item.change_count)) {
            const oa_ref32 text = change.buffer == battle_menu_destroy_text_a   ? 0x700
                                  : change.buffer == battle_menu_destroy_text_b ? 0x600
                                                                                : 0;
            if (text != 0 && block_bytes(text) != nullptr)
                OA_CHECK(block_bytes(text)[change.offset] == change.value);
        }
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
        const UiApplyMatchOptionWidgetsRef refs[] = {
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

void check_recorded_player_edit() {
    for (const auto& item : select_player_and_campaign_edit_player_cases) {
        clear_store();
        const auto calls = std::span(select_player_and_campaign_edit_player_calls)
                               .subspan(item.first_call, item.call_count);

        struct Bag {
            const SelectPlayerAndCampaignEditPlayerCall* row = nullptr;
            uint32_t index = 0;
            uint32_t end = 0;
            KingdomsSingleEdit edit{};
            KingdomsWindow button{};
            KingdomsListBox list{};
            KingdomsWindow spare{};
        } bag{calls.data(), 0, static_cast<uint32_t>(calls.size())};

        bag.button.state_index = static_cast<int32_t>(item.button_state);
        bag.list.item_count = static_cast<int32_t>(item.list_count);
        if (item.text_share != 0)
            bag.edit.text.characters = place_text(0xc01, "M", item.text_share);
        PlayerEditHooks hooks{};
        hooks.context = &bag;
        hooks.store = lobby_store();
        hooks.find_widget = [](void* context, PlayerScreen*, const char*, const char*) {
            return &static_cast<Bag*>(context)->spare;
        };
        hooks.as_kind = [](void* context, KingdomsWindow*, const char*) -> KingdomsWindow* {
            auto* bag = static_cast<Bag*>(context);
            while (bag->index < bag->end &&
                   bag->row[bag->index].called != select_player_and_campaign_edit_player_calls_cast)
                bag->index += 1;
            OA_CHECK(bag->index < bag->end);
            if (bag->index >= bag->end)
                return nullptr;
            const auto result = bag->row[bag->index].result;
            bag->index += 1;
            if (result.buffer == select_player_and_campaign_edit_player_edit)
                return &bag->edit.window;
            if (result.buffer == select_player_and_campaign_edit_player_button)
                return &bag->button;
            if (result.buffer == select_player_and_campaign_edit_player_list)
                return &bag->list.window;
            return nullptr;
        };
        hooks.set_state = [](void*, KingdomsWindow& widget, int32_t state) {
            widget.state_index = state;
        };
        PlayerScreen screen{};
        select_player_and_campaign_edit_player(screen, hooks);
        bool set = false;
        int32_t state = static_cast<int32_t>(item.button_state);
        for (const auto& call : calls) {
            if (call.called == select_player_and_campaign_edit_player_calls_set_state) {
                set = true;
                state = static_cast<int32_t>(call.arguments[1].offset);
            }
        }
        OA_CHECK(bag.button.state_index == state);
        OA_CHECK(set || bag.button.state_index == static_cast<int32_t>(item.button_state));
        // The program changes only the share count of the text it copies;
        // the routine reads the text in place and leaves the count as it was.
        for (const auto& change : std::span(select_player_and_campaign_edit_player_changes)
                                      .subspan(item.first_change, item.change_count))
            OA_CHECK(change.buffer == select_player_and_campaign_edit_player_text);
        if (item.text_share != 0)
            OA_CHECK(block_bytes(0xc00) != nullptr && block_bytes(0xc00)[0] == item.text_share);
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
    check_recorded_children();
    check_recorded_password();
    check_recorded_password_share();
    check_recorded_screens();
    check_recorded_host();
    check_recorded_battle();
    check_recorded_fill();
    check_recorded_map_choice();
    check_recorded_options();
    check_recorded_player_edit();
    check_recorded_pages();
    check_recorded_book_key();
}
} // namespace

int main() {
    OA_CHECK(lobby::not_implemented_routines().empty());
    check_children();
    check_keys();
    check_password();
    check_play_dialog();
    check_host_and_maps();
    check_options();
    check_recorded_menu_key();
    check_book();
    check_releases();
    check_leave();
    check_edges();
    check_program_cases();
    clear_store();
    std::printf("lobby checks passed\n");
    return oa::test::check_exit_status();
}
