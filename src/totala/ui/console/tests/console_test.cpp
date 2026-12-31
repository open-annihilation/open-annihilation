// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Command console: per-command state changes, dispatch masks, the passphrase,
// chat echo modes, the extension hook and the hotkey dispatcher.
#include "oa/ui/console/console.hpp"
#include "oa/core/player_setup.h"
#include "oa/data/campaign/campaign_file.hpp"
#include "oa/sim/scenario/commander_rules.hpp"
#include "oa/ui/console/game_fields.hpp"
#include "oa/ui/console/hotkeys.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

namespace {

namespace console = oa::ui::console;
using console::game_load;

int g_failures = 0;

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                                          \
        }                                                                                          \
    } while (0)

struct Recorder {
    std::vector<std::string> messages;
    std::vector<std::string> calls;
    int saves = 0;
    int cache = 0;
    std::vector<int> sight_resets;
    std::string script;
    std::vector<std::string> files;
};

Recorder g_rec;

void rec_save(void*) {
    ++g_rec.saves;
}

// "<kind>:<text>", with "@<sender>" after it for a line a player sent; the
// console's own lines come from no player.
void rec_post(void*, const char* text, uint8_t kind, uint8_t sender) {
    std::string line = std::to_string(kind) + ":" + text;
    if (sender != console::kMessageNoSender)
        line += "@" + std::to_string(sender);
    g_rec.messages.push_back(line);
}

void rec_cache(void*) {
    ++g_rec.cache;
}

void rec_sight(void*, bool refill) {
    g_rec.sight_resets.push_back(refill ? 1 : 0);
}

uint16_t rec_logos(void*) {
    return 8;
}

void rec_player_info(void*) {
    g_rec.calls.push_back("player info");
}

void rec_metal(void*, uint8_t from, uint8_t to, float amount) {
    g_rec.calls.push_back(
        "metal " + std::to_string(from) + ">" + std::to_string(to) + " " +
        std::to_string(static_cast<int>(amount))
    );
}

void rec_energy(void*, uint8_t from, uint8_t to, float amount) {
    g_rec.calls.push_back(
        "energy " + std::to_string(from) + ">" + std::to_string(to) + " " +
        std::to_string(static_cast<int>(amount))
    );
}

void rec_kill_player(void*, uint8_t player) {
    g_rec.calls.push_back("kill " + std::to_string(player));
}

void rec_kill_all(void*) {
    g_rec.calls.push_back("kill all");
}

void rec_disable(void*) {
    g_rec.calls.push_back("disable conditions");
}

void rec_snap(void*, uint16_t, oa::FixedVec3*) {
}

void rec_create(void*, uint8_t player, uint16_t type, const oa::FixedVec3* position) {
    g_rec.calls.push_back(
        "create " + std::to_string(player) + " " + std::to_string(type) + " " +
        std::to_string(position->x >> 16) + "," + std::to_string(position->z >> 16)
    );
}

char* rec_read(void*, const char* path, int32_t* length) {
    g_rec.calls.push_back(std::string("read ") + path);
    if (g_rec.script.empty())
        return nullptr;
    char* text = static_cast<char*>(std::malloc(g_rec.script.size() + 1));
    std::memcpy(text, g_rec.script.c_str(), g_rec.script.size() + 1);
    *length = static_cast<int32_t>(g_rec.script.size());
    return text;
}

void rec_free(void*, char* text) {
    std::free(text);
}

void rec_dirs(void*, const char* path) {
    g_rec.calls.push_back(std::string("mkdir ") + path);
}

void rec_poster(
    void*, const char* dir, const char* prefix, int32_t x, int32_t y, int32_t w, int32_t h
) {
    g_rec.calls.push_back(
        std::string("poster ") + dir + " " + prefix + " " + std::to_string(x) + " " +
        std::to_string(y) + " " + std::to_string(w) + " " + std::to_string(h)
    );
}

uint32_t rec_now(void*) {
    return 4321;
}

void rec_save_game(void*, const char* path, const char* description, int32_t kind) {
    g_rec.calls.push_back(
        std::string("save ") + path + "|" + description + "|" + std::to_string(kind)
    );
}

void rec_weight(void*, uint8_t player, const char* type, float percent) {
    g_rec.calls.push_back(
        "weight " + std::to_string(player) + " " + type + " " +
        std::to_string(static_cast<int>(percent))
    );
}

void rec_limit(void*, uint8_t player, const char* type, int32_t limit) {
    g_rec.calls.push_back(
        "limit " + std::to_string(player) + " " + type + " " + std::to_string(limit)
    );
}

void rec_weights(void*, uint8_t player, const char* path) {
    g_rec.calls.push_back("weights " + std::to_string(player) + " " + path);
}

void rec_voice(void*) {
    g_rec.calls.push_back("novelty voice");
}

void rec_sound_3d(void*) {
    g_rec.calls.push_back("3d sound");
}

void rec_crash(void*, console::CrashTest test) {
    g_rec.calls.push_back("crash " + std::to_string(static_cast<int>(test)));
}

void rec_mission(void*, uint8_t mission, int32_t parameter_1, int32_t parameter_2) {
    g_rec.calls.push_back(
        "mission " + std::to_string(mission) + " " + std::to_string(parameter_1) + " " +
        std::to_string(parameter_2)
    );
}

void rec_search_nodes(void*, int32_t nodes) {
    g_rec.calls.push_back("search nodes " + std::to_string(nodes));
}

void rec_search_weight(void*, int32_t weight) {
    g_rec.calls.push_back("search weight " + std::to_string(weight));
}

// The folder rec_output_directory gives.
std::string g_long_output;

const char* rec_output_directory(void*) {
    return g_long_output.c_str();
}

/// Returns a folder longer than any of the game's path fields: 600 characters
/// in folders of 100.
std::string long_folder() {
    std::string folder = "c:";
    for (int depth = 0; depth < 6; ++depth)
        folder += "\\" + std::string(99, static_cast<char>('a' + depth));
    return folder;
}

console::ConsoleHost make_host() {
    console::ConsoleHost host{};
    host.save_game_options = rec_save;
    host.post_message = rec_post;
    host.compact_render_cache = rec_cache;
    host.reset_sight_buffers = rec_sight;
    host.logo_count = rec_logos;
    host.player_info_changed = rec_player_info;
    host.transfer_metal = rec_metal;
    host.transfer_energy = rec_energy;
    host.kill_player_units = rec_kill_player;
    host.kill_all_units = rec_kill_all;
    host.disable_mission_conditions = rec_disable;
    host.snap_build_position = rec_snap;
    host.create_unit = rec_create;
    host.read_text_file = rec_read;
    host.free_text_file = rec_free;
    host.create_directories = rec_dirs;
    host.render_poster = rec_poster;
    host.now_ms = rec_now;
    host.save_game = rec_save_game;
    host.apply_ai_weight = rec_weight;
    host.apply_ai_limit = rec_limit;
    host.write_ai_weights = rec_weights;
    host.crash_test = rec_crash;
    host.toggle_novelty_voice = rec_voice;
    host.toggle_sound_3d = rec_sound_3d;
    host.issue_group_mission = rec_mission;
    host.set_search_node_credit = rec_search_nodes;
    host.set_search_heuristic = rec_search_weight;
    return host;
}

struct Fixture {
    oa::World* world;
    console::ConsoleHost host;
    console::Console con;
    oa::Unit units[4];
    oa::UnitDef defs[4];

    Fixture() : world(oa::world_create()), host(make_host()), con{}, units{}, defs{} {
        g_rec = Recorder{};
        oa::Game& g = world->game;
        for (uint8_t i = 0; i < 2; ++i) {
            oa::Player& p = g.players[i];
            p.in_use = 1;
            p.status = i == 0 ? OA_PLAYER_STATUS_LOCAL : OA_PLAYER_STATUS_COMPUTER;
            p.index = i;
            p.info = oa::oa_ref_from_index(i);
            p.energy_storage = 1000.0f;
            p.metal_storage = 500.0f;
        }
        for (uint8_t i = 2; i < OA_PLAYER_COUNT; ++i)
            g.players[i].index = 10;
        g.local_player_index = 0;
        g.viewpoint_player = 0;
        g.map_width_world = 2048;
        g.map_height_world = 2048;
        g.map_pixel_width = 2016;
        g.map_pixel_height = 1920;
        g.view_cells_width = 40;
        g.view_cells_height = 30;
        world->units = units;
        world->unit_slot_count = 4;
        world->unit_defs = defs;
        world->unit_def_count = 4;
        g.unit_def_count = 4;
        std::snprintf(defs[1].unit_name, sizeof defs[1].unit_name, "ARMCOM");
        std::snprintf(defs[2].unit_name, sizeof defs[2].unit_name, "CORCOM");
        std::snprintf(defs[3].unit_name, sizeof defs[3].unit_name, "ARMSOLAR");
        for (auto& def : defs) {
            def.bounds_min_x = -(10 << 16);
            def.bounds_max_x = 10 << 16;
        }
        CHECK(console::console_init(&con, world, &host));
        g_rec = Recorder{};
    }

    ~Fixture() {
        world->units = nullptr;
        world->unit_defs = nullptr;
        oa::world_destroy(world);
    }

    Fixture(const Fixture&) = delete;
    Fixture& operator=(const Fixture&) = delete;

    oa::Game& game() { return world->game; }

    uint32_t run(const char* text, uint32_t mask = console::command_class::all) {
        return console::console_execute(&con, text, mask);
    }
};

// One console-flag toggle per row: the command flips exactly its bit.
void test_console_flag_toggles() {
    struct Row {
        const char* command;
        uint16_t bit;
    };

    const Row rows[] = {
        {"NoShake", console::console_flag::no_shake},
        {"Clock", console::console_flag::clock},
        {"ShootAll", console::console_flag::shoot_all},
        {"Radar", console::console_flag::full_radar},
        {"DoubleShot", console::console_flag::double_shot},
        {"HalfShot", console::console_flag::half_shot},
        {"SelBoxes", console::console_flag::selection_boxes},
        {"TreeDeath", console::console_flag::tree_death},
    };
    for (const Row& row : rows) {
        Fixture f;
        CHECK(console::console_flags(f.game()) == 0);
        f.run(row.command);
        CHECK(console::console_flags(f.game()) == row.bit);
        f.run(row.command);
        CHECK(console::console_flags(f.game()) == 0);
    }
}

void test_graphics_toggles() {
    struct Row {
        const char* command;
        uint16_t bit;
        int saves;
        int cache;
    };

    const Row rows[] = {
        {"Shading", console::graphics_flag::shading, 1, 1},
        {"AntiAlias", console::graphics_flag::anti_alias, 1, 1},
        {"Shadow", console::graphics_flag::shadow, 1, 1},
        {"Dither", console::graphics_flag::dither, 1, 0},
        {"TShadow", console::graphics_flag::vehicle_shadow, 0, 0},
        {"FShadow", console::graphics_flag::feature_shadow, 0, 0},
        {"SwitchAlt", console::graphics_flag::switch_alt, 1, 0},
    };
    for (const Row& row : rows) {
        Fixture f;
        f.run(row.command);
        CHECK(f.game().graphics_flags == row.bit);
        CHECK(g_rec.saves == row.saves);
        CHECK(g_rec.cache == row.cache);
    }
    Fixture f;
    f.run("SwitchAlt 1");
    CHECK(f.game().graphics_flags == console::graphics_flag::switch_alt);
    f.run("SwitchAlt 2");
    CHECK(f.game().graphics_flags == 0);
    CHECK(g_rec.saves == 0);
}

void test_visibility_and_values() {
    Fixture f;
    f.run("LOS");
    CHECK(f.game().visibility_flags == console::visibility_flag::line_of_sight);
    f.run("Mapping");
    CHECK(f.game().visibility_flags == 3);
    f.run("LOSType");
    CHECK(f.game().visibility_flags == 7);
    f.run("NowISee");
    CHECK(f.game().visibility_flags == console::visibility_flag::los_type);
    CHECK((g_rec.sight_resets == std::vector<int>{0, 1, 0, 1}));

    f.run("ScrollSpeed 7");
    CHECK(f.game().scroll_speed == 7);
    f.run("SeaLevel 33");
    CHECK(f.game().sea_level == 33);
    f.run("IFace 1");
    CHECK(game_load<int32_t>(f.game(), console::game_offset::interface_mode) == 1);
    f.run("Gamma 12");
    CHECK(game_load<int32_t>(f.game(), console::game_offset::gamma) == 12);
    f.run("ScreenChat");
    CHECK(game_load<uint32_t>(f.game(), console::game_offset::screen_chat) == 1);
    f.run("ShowRanges");
    CHECK(game_load<uint32_t>(f.game(), console::game_offset::show_ranges) == 1);
    f.run("Profile");
    CHECK(f.game().profiling == 1);
    f.run("Edge");
    CHECK(f.game().map_pixel_width == 2048 - 0x20);
    CHECK(f.game().map_pixel_height == 2048 - 0x80);
    f.run("Contour 1.5");
    CHECK(f.con.contour_values[0] == 384);
    CHECK(f.con.contour_values[1] == 192);
    f.run("Sing");
    CHECK(g_rec.calls.back() == "novelty voice");
    // Sound3D flips the 3D switch, then saves the options.
    const auto saves = g_rec.saves;
    f.run("Sound3D");
    CHECK(g_rec.calls.back() == "3d sound");
    CHECK(g_rec.saves == saves + 1);
}

void test_resource_cheats() {
    Fixture f;
    f.game().players[0].energy = 5.0f;
    f.game().players[0].metal = 7.0f;
    f.run("ATM");
    CHECK(f.game().players[0].energy == 1005.0f);
    CHECK(f.game().players[0].metal == 1007.0f);
    f.run("NoMetal");
    CHECK(f.game().players[0].metal == 0.0f);
    f.run("NoEnergy 1 250");
    CHECK(f.game().players[1].energy == 250.0f);
    f.run("NoEnergy 4 250"); // inactive slot
    CHECK(f.game().players[4].energy == 0.0f);
    f.run("Give 1 300 metal");
    f.run("Give 1 40 ENERGY");
    f.run("Give 5 40 energy");
    CHECK((g_rec.calls == std::vector<std::string>{"metal 0>1 300", "energy 0>1 40"}));
}

void test_passphrase() {
    Fixture f;
    f.run("Now Film Chris Include Reload Assert");
    CHECK((console::console_flags(f.game()) & console::console_flag::developer) != 0);
    f.run("Now Film Chris Include Reload assert"); // case-sensitive words
    CHECK((console::console_flags(f.game()) & console::console_flag::developer) == 0);
    f.run("Now Film Chris Include Reload Assert");
    f.run("Now Film Chris Include Reload Assert extra");
    CHECK((console::console_flags(f.game()) & console::console_flag::developer) == 0);
    f.run("now Film Chris Include Reload Assert"); // command names ignore case
    CHECK((console::console_flags(f.game()) & console::console_flag::developer) != 0);
}

void test_masks_and_chat() {
    Fixture f;
    // Without the passphrase or cheats, the chat line reaches options only.
    CHECK(console::console_chat_mask(&f.con) == 0x11);
    const char* echo = nullptr;
    auto mode = console::console_submit_chat_line(&f.con, "  +atm", 1, &echo);
    CHECK(mode == 1);
    CHECK(std::strcmp(echo, "+atm") == 0);
    CHECK(f.game().players[0].metal == 0.0f);
    mode = console::console_submit_chat_line(&f.con, "+clock", 1, &echo);
    CHECK(mode == console::kChatModeLocalOnly);
    CHECK((console::console_flags(f.game()) & console::console_flag::clock) != 0);
    mode = console::console_submit_chat_line(&f.con, "hello", 3, &echo);
    CHECK(mode == 3);

    f.con.cheats_enabled = true;
    CHECK(console::console_chat_mask(&f.con) == 0x13);
    mode = console::console_submit_chat_line(&f.con, "+atm", 1, &echo);
    CHECK(mode == console::kChatModeEveryone);
    CHECK(f.game().players[0].metal == 1000.0f);
    // Developer commands still need the passphrase.
    console::console_submit_chat_line(&f.con, "+SeaLevel 9", 1, &echo);
    CHECK(f.game().sea_level == 0);
    console::console_submit_chat_line(&f.con, "+Now Film Chris Include Reload Assert", 1, &echo);
    CHECK(console::console_chat_mask(&f.con) == 0x17);
    console::console_submit_chat_line(&f.con, "+SeaLevel 9", 1, &echo);
    CHECK(f.game().sea_level == 9);

    // The passphrase does not grant cheats. With cheats off, +atm and +ai
    // do nothing even though developer commands such as SeaLevel ran above.
    f.con.cheats_enabled = false;
    CHECK(console::console_chat_mask(&f.con) == 0x15);
    const float held = f.game().players[0].metal;
    const auto local = f.game().players[0].status;
    mode = console::console_submit_chat_line(&f.con, "+atm", 1, &echo);
    CHECK(mode == 1);
    CHECK(f.game().players[0].metal == held);
    mode = console::console_submit_chat_line(&f.con, "+ai", 1, &echo);
    CHECK(mode == 1);
    CHECK(f.game().players[0].status == local);
    f.con.cheats_enabled = true;

    // A null line re-runs the previous command.
    f.run("ATM", 0x02);
    const float metal = f.game().players[0].metal;
    console::console_execute(&f.con, nullptr, console::command_class::all);
    CHECK(f.game().players[0].metal == metal + 1000.0f);
    // Unknown commands return 0 without the developer class.
    CHECK(f.run("NoSuchCommand", 0x11) == 0);
}

// The chat line in each kind of game, with the cheat flag its mission start
// sets (session_cheats_allowed): a campaign and a skirmish run "+atm" and
// echo it to everyone, a multiplayer game only while its host's CHEATING
// option is on, and refuses it otherwise, sending the line as plain chat.
// "+sing" is an option command: it runs in every kind of game and its echo
// stays on this machine.
void test_cheats_by_game_type() {
    using oa::data::campaign::SessionKind;

    struct Case {
        SessionKind kind;
        uint16_t host_options;
        bool runs;
    };

    for (const auto& c : {
             Case{SessionKind::campaign, 0, true},
             Case{SessionKind::skirmish, 0, true},
             Case{SessionKind::multiplayer, 0, false},
             Case{SessionKind::multiplayer, OA_SETUP_OPTION_CHEATS_ALLOWED, true},
         }) {
        Fixture f;
        // Player 1 holds the host role.
        f.world->player_info[1].role = 0x01;
        f.world->player_info[1].options = c.host_options;
        f.con.cheats_enabled = oa::sim::scenario::session_cheats_allowed(c.kind, *f.world, !c.runs);
        CHECK(f.con.cheats_enabled == c.runs);
        const char* echo = nullptr;
        const auto mode = console::console_submit_chat_line(&f.con, "+atm", 3, &echo);
        CHECK(mode == (c.runs ? console::kChatModeEveryone : 3));
        CHECK(f.game().players[0].metal == (c.runs ? 1000.0f : 0.0f));
        CHECK(f.game().players[0].energy == (c.runs ? 1000.0f : 0.0f));
        CHECK(
            console::console_submit_chat_line(&f.con, "+sing", 3, &echo) ==
            console::kChatModeLocalOnly
        );
        CHECK(!g_rec.calls.empty() && g_rec.calls.back() == "novelty voice");
    }
}

void test_share_commands() {
    Fixture f;
    f.run("ShareMetal");
    CHECK(g_rec.messages.empty()); // not a live game
    f.game().session_flags = 1;
    f.run("ShareMetal");
    CHECK(console::share_flags(f.world->player_info[0]) == console::share_flag::metal);
    f.run("ShareAll");
    CHECK(
        console::share_flags(f.world->player_info[0]) ==
        (console::share_flag::energy | console::share_flag::mapping | console::share_flag::radar)
    );
    CHECK(g_rec.messages.size() == 5);
    CHECK(g_rec.messages[0] == "2:Toggled ShareMetal to: ON");
    CHECK(g_rec.messages[1] == "2:Toggled ShareMetal to: OFF");
    CHECK(g_rec.messages[4] == "2:Toggled ShareRadar to: ON");
    g_rec.messages.clear();
    f.run("SetShareMetal 200");
    f.run("SetShareEnergy 5000");
    CHECK(console::player_load<float>(f.game().players[0], 0xe4) == 200.0f);
    CHECK(console::player_load<float>(f.game().players[0], 0xe8) == 1000.0f);
    CHECK(g_rec.messages[0] == "2:OK.  Will share metal if above 200");
    CHECK(g_rec.messages[1] == "2:OK.  Will share energy if above 5000");
    CHECK(g_rec.calls.back() == "player info");
}

// The console alone has no traffic, compression or page commands: the option
// mask finds nothing, and "Senderror" reaches the developer fallback, which
// looks for a debugdat script of that name. The share toggles stay.
void test_extension_commands_absent() {
    Fixture f;
    f.game().session_flags = 1;
    constexpr uint32_t kOptions =
        console::command_class::option | console::command_class::private_echo;
    for (const char* command : {"Drop 0", "Compression", "BPS", "Page Bob hi", "P Bob hi"})
        CHECK(f.run(command, kOptions) == 0);
    CHECK(console::console_flags(f.game()) == 0);
    CHECK(game_load<uint32_t>(f.game(), console::game_offset::show_bandwidth) == 0);
    CHECK(f.game().compression_off == 0);
    CHECK(g_rec.messages.empty());
    f.run("Senderror 40");
    CHECK(f.game().send_error_percent == 0);
    CHECK((g_rec.calls == std::vector<std::string>{"read debugdat\\Senderror.txt"}));
    f.run("ShareMetal", kOptions);
    f.run("ShareEnergy", kOptions);
    CHECK(
        console::share_flags(f.world->player_info[0]) ==
        (console::share_flag::metal | console::share_flag::energy)
    );
    CHECK(
        (g_rec.messages ==
         std::vector<std::string>{"2:Toggled ShareMetal to: ON", "2:Toggled ShareEnergy to: ON"})
    );
    CHECK(g_rec.calls.back() == "player info");
}

struct Extension {
    int calls = 0;
    console::Console* console = nullptr;
    std::size_t commands_before = 0;
    bool fallback_set = false;
    console::Console* active_in_handler = nullptr;
};

Extension g_extension;

void probe_command(oa::ui::services::TokenLine* line) {
    console::Console* active = console::console_active();
    g_extension.active_in_handler = active;
    console::console_post(
        active, oa::ui::services::token_line_get(line, 1, ""), console::kMessageService
    );
}

void extend_with_probe(void* context, console::Console* con) {
    auto& extension = *static_cast<Extension*>(context);
    ++extension.calls;
    extension.console = con;
    extension.commands_before = con->commands.count;
    extension.fallback_set = con->commands.fallback != nullptr;
    oa::ui::services::command_table_set(
        &con->commands, "Probe", probe_command, console::command_class::option
    );
}

// extend runs once, after the console's own commands and fallback, and what
// it registers dispatches like the console's own commands; the handler finds
// its console through console_active and posts through console_post.
void test_extension_hook() {
    oa::World* world = oa::world_create();
    g_extension = Extension{};
    console::ConsoleHost host = make_host();
    host.extension_context = &g_extension;
    host.extend = extend_with_probe;
    console::Console con{};
    CHECK(console::console_init(&con, world, &host));
    g_rec = Recorder{};
    CHECK(g_extension.calls == 1 && g_extension.console == &con);
    CHECK(g_extension.fallback_set && g_extension.commands_before > 0);
    CHECK(con.commands.count == g_extension.commands_before + 1);
    CHECK(console::console_active() == nullptr);
    CHECK(
        console::console_execute(&con, "probe hello", console::command_class::option) ==
        console::command_class::option
    );
    CHECK(g_extension.active_in_handler == &con);
    CHECK(console::console_active() == nullptr);
    CHECK(console::console_execute(&con, "Probe again", console::command_class::cheat) == 0);
    console::console_post(&con, "direct", console::kMessageNotice);
    CHECK((g_rec.messages == std::vector<std::string>{"4:hello", "2:direct"}));

    const console::ConsoleHost bare{};
    console::Console quiet{};
    CHECK(console::console_init(&quiet, world, &bare));
    console::console_post(&quiet, "dropped", console::kMessageNotice);
    CHECK(console::console_init(&quiet, world, nullptr));
    console::console_post(&quiet, "dropped", console::kMessageNotice);
    CHECK(g_extension.calls == 1 && g_rec.messages.size() == 2);
    oa::world_destroy(world);
}

void test_logo_and_control() {
    Fixture f;
    f.run("Logo 3 1");
    CHECK(f.world->player_info[1].color == 3);
    f.run("Logo 9 1");
    CHECK(g_rec.messages.back() == "2:Invalid logo setting");
    f.run("View 1");
    CHECK(f.game().viewpoint_player == 1);
    f.run("View 7");
    CHECK(f.game().viewpoint_player == 1);
    f.run("Control 1");
    CHECK(f.game().local_player_index == 1);
    const auto seated = f.world->player_info[1].state;
    f.run("AI 0");
    CHECK(f.game().players[0].status == OA_PLAYER_STATUS_COMPUTER);
    CHECK(f.world->player_info[0].state == OA_PLAYER_STATUS_COMPUTER);
    f.run("AI 0");
    CHECK(f.game().players[0].status == OA_PLAYER_STATUS_LOCAL);
    // The computer seated beside them is not handed back to a human.
    CHECK(f.game().players[1].status == OA_PLAYER_STATUS_COMPUTER);
    CHECK(f.world->player_info[1].state == seated);

    // A player another machine runs, human or computer, is refused here:
    // that player's own machine runs +AI for them.
    oa::Player& remote = f.game().players[2];
    remote.in_use = 1;
    remote.status = OA_PLAYER_STATUS_MIRRORED;
    remote.index = 2;
    remote.info = oa::oa_ref_from_index(2);
    for (const uint8_t state :
         std::initializer_list<uint8_t>{OA_PLAYER_STATUS_COMPUTER, OA_PLAYER_STATUS_LOCAL}) {
        f.world->player_info[2].state = state;
        g_rec.messages.clear();
        f.run("AI 2");
        CHECK(remote.status == OA_PLAYER_STATUS_MIRRORED);
        CHECK(f.world->player_info[2].state == state);
        CHECK(!g_rec.messages.empty());
        if (!g_rec.messages.empty())
            CHECK(g_rec.messages.back() == "2:That player is run from another machine");
    }
    CHECK(f.game().players[1].status == OA_PLAYER_STATUS_COMPUTER);
}

void test_outcomes_and_kill() {
    Fixture f;
    f.world->player_info[0].side = 0;
    f.run("IWin");
    CHECK(g_rec.calls.back() == "kill 1");
    CHECK(f.game().outcome_flags == 0x34);
    f.run("ILose");
    CHECK(g_rec.calls.back() == "kill 0");
    CHECK(f.game().outcome_flags == 0x64);
    g_rec.calls.clear();
    f.run("Kill");
    f.run("Kill 1");
    CHECK(
        (g_rec.calls ==
         std::vector<std::string>{"kill all", "disable conditions", "kill 1", "disable conditions"})
    );
}

void test_selectable_and_observer() {
    Fixture f;
    f.units[1].flags = OA_UNIT_FLAG_LIVE;
    f.units[2].flags = 0;
    f.run("Selectable");
    CHECK(f.units[1].flags == (OA_UNIT_FLAG_LIVE | console::kUnitFlagSelectable));
    CHECK(f.units[2].flags == 0);
    f.game().follow_unit = 5;
    f.run("BigBrother");
    CHECK(f.game().periodic_flags == console::kPeriodicFlagObserver);
    CHECK(f.game().periodic_countdown == 1);
    f.run("BigBrother");
    CHECK(f.game().periodic_flags == 0);
    CHECK(f.game().follow_unit == 0);
}

void test_film_and_poster() {
    Fixture f;
    f.run("Film c:\\movies\\");
    CHECK(
        std::strcmp(
            console::game_bytes(f.game(), console::game_offset::output_directory), "c:\\movies"
        ) == 0
    );
    CHECK(game_load<uint32_t>(f.game(), console::game_offset::output_directory_changed) == 1);
    f.run("FilmSpeed 0");
    CHECK(f.game().capture_rate == 0);
    f.run("FilmSpeed 3");
    CHECK(f.game().capture_rate == 3);
    g_rec.calls.clear();
    f.game().camera_x = 100;
    f.game().camera_y = 50;
    f.run("MakePoster 1000 800");
    // Centre (100 + 320 - 500) clamps to 0; y = 50 + 240 - 400 clamps to 0.
    CHECK(g_rec.calls.size() == 2);
    CHECK(g_rec.calls[0] == "mkdir c:\\movies\\screenshots");
    CHECK(g_rec.calls[1] == "poster c:\\movies\\screenshots BIGSHOT 0 0 1000 800");
    CHECK(f.game().last_frame_time == 4321);
    g_rec.calls.clear();
    f.run("MakePoster all");
    CHECK(g_rec.calls[1] == "poster c:\\movies\\screenshots BIGSHOT 0 0 2016 1920");
    g_rec.calls.clear();
    f.run("MakePoster 10 10"); // clamped up to the view size, centred on it
    CHECK(g_rec.calls[1] == "poster c:\\movies\\screenshots BIGSHOT 100 50 640 480");
    // An empty Game.output_directory defers to the host's folder, which the
    // field could not hold.
    const std::string deep = long_folder();
    g_long_output = deep;
    f.host.output_directory = rec_output_directory;
    CHECK(console::output_directory(f.game(), &f.host) == "c:\\movies");
    f.game().output_directory[0] = '\0';
    CHECK(console::output_directory(f.game(), &f.host) == deep);
    CHECK(console::output_directory(f.game(), nullptr).empty());
    g_rec.calls.clear();
    f.run("MakePoster 10 10");
    CHECK(g_rec.calls.size() == 2);
    CHECK(g_rec.calls[0] == "mkdir " + deep + "\\screenshots");
    CHECK(g_rec.calls[1] == "poster " + deep + "\\screenshots BIGSHOT 100 50 640 480");
    f.host.output_directory = nullptr;
    g_rec.calls.clear();
    f.run("Save test");
    CHECK(g_rec.calls[0] == "mkdir savegame");
    CHECK(g_rec.calls[1] == "save savegame\\test.sav|Generic Game Description|666");
}

void test_spawn_and_scripts() {
    Fixture f;
    f.run("Now Film Chris Include Reload Assert");
    console::game_store(
        f.game(), console::game_offset::cursor_position, oa::FixedVec3{100 << 16, 0, 200 << 16}
    );
    // Not registered: the developer fallback spawns by pattern.
    f.run("ARM* 1");
    CHECK((g_rec.calls == std::vector<std::string>{"create 1 1 100,200", "create 1 3 152,200"}));
    CHECK(std::strcmp(f.con.last_command, "ARM* 1") == 0);
    g_rec.calls.clear();
    // No match: the debugdat script of that name runs with the line as %N.
    g_rec.script = "SeaLevel %1\nScrollSpeed 4 # comment\n";
    f.run("myscript 17");
    CHECK(g_rec.calls[0] == "read debugdat\\myscript.txt");
    CHECK(f.game().sea_level == 17);
    CHECK(f.game().scroll_speed == 4);
    // Include always reads debugdat\Include.txt (token 0).
    g_rec.calls.clear();
    g_rec.script = "Move 2 3\n";
    f.run("Include anything");
    CHECK(g_rec.calls[0] == "read debugdat\\Include.txt");
    // The script's Move is undone: the cursor is restored after the script.
    CHECK(game_load<oa::FixedVec3>(f.game(), console::game_offset::cursor_position).x == 100 << 16);
    f.run("Move 2 3");
    CHECK(game_load<oa::FixedVec3>(f.game(), console::game_offset::cursor_position).x == 132 << 16);
    CHECK(game_load<oa::FixedVec3>(f.game(), console::game_offset::cursor_position).z == 248 << 16);
}

void test_name_matching() {
    CHECK(console::console_name_matches("ARMCOM", "armcom"));
    CHECK(console::console_name_matches("ARMCOM", "ARM*"));
    CHECK(console::console_name_matches("ARMCOM", "*COM"));
    CHECK(console::console_name_matches("ARMCOM", "A?MC*"));
    CHECK(!console::console_name_matches("ARMCOM", "COR*"));
    CHECK(!console::console_name_matches("ARMCOM", "ARM"));
    CHECK(console::console_name_matches("ARMCOM", "*"));
}

void test_ai_profile() {
    Fixture f;
    f.game().difficulty = OA_DIFFICULTY_MEDIUM;
    // The plan flag starts matched, as a game starts with it.
    CHECK(f.con.ai_plan_matches);
    f.run("plan easy hard", console::command_class::ai_profile);
    CHECK(!f.con.ai_plan_matches);
    f.run("weight ARMSOLAR 50", console::command_class::ai_profile);
    CHECK(g_rec.calls.empty());
    f.run("plan easy medium", console::command_class::ai_profile);
    CHECK(f.con.ai_plan_matches);
    // ai.difficulty-names: with Easy and Hard swapped, difficulty 0 answers to "hard".
    using Names = oa::data::match_rules::AiDifficultyNamesNames;
    f.host.difficulty_names.names = {Names::hard, Names::medium, Names::easy};
    f.game().difficulty = OA_DIFFICULTY_EASY;
    f.run("plan easy", console::command_class::ai_profile);
    CHECK(!f.con.ai_plan_matches);
    f.run("plan hard", console::command_class::ai_profile);
    CHECK(f.con.ai_plan_matches);
    f.host.difficulty_names = {};
    f.run("plan hard", console::command_class::ai_profile);
    CHECK(!f.con.ai_plan_matches);
    f.game().difficulty = OA_DIFFICULTY_MEDIUM;
    f.run("plan easy medium", console::command_class::ai_profile);
    CHECK(f.con.ai_plan_matches);
    // "weight" applies to every player with a controller, which the local
    // and the computer player have and a mirrored one or a free slot do not;
    // "limit" applies to computer players only.
    f.game().players[2].in_use = 1;
    f.game().players[2].status = OA_PLAYER_STATUS_MIRRORED;
    f.run("weight ARMSOLAR 50", console::command_class::ai_profile);
    f.run("limit ARMSOLAR 3", console::command_class::ai_profile);
    CHECK(
        (g_rec.calls == std::vector<std::string>{
                            "weight 0 ARMSOLAR 50", "weight 1 ARMSOLAR 50", "limit 1 ARMSOLAR 3"
                        })
    );
    f.run("plan hard any", console::command_class::ai_profile);
    CHECK(!f.con.ai_plan_matches); // "any" is only recognised as token 1
    f.run("plan any", console::command_class::ai_profile);
    CHECK(f.con.ai_plan_matches);
    // AI directives are not reachable from chat.
    CHECK(f.run("plan any", 0x13) == 0);
}

// PrintWeights needs exactly "PrintWeights <player> <file>" and an active slot.
void test_print_weights() {
    Fixture f;
    f.run("PrintWeights 1");
    f.run("PrintWeights 1 w.txt extra");
    f.run("PrintWeights 4 w.txt");
    f.run("PrintWeights 1 w.txt");
    f.run("PrintWeights x ai.txt");
    CHECK((g_rec.calls == std::vector<std::string>{"weights 1 w.txt", "weights 0 ai.txt"}));
}

// "Assign" looks its name up in the mission table (Stop 45,
// Standing_FireOrder 43) and passes tokens 1 and 2 as numbers; "Search"
// stores a nonzero node count and, with exactly three tokens, the weight
// times 65536 truncated. Both are developer commands; "ShootAll"
// is an option.
void test_unit_commands() {
    using Calls = std::vector<std::string>;
    Fixture f;
    const uint32_t chat = console::console_chat_mask(&f.con);
    CHECK(f.run("Assign Stop 1", chat) == 0);
    CHECK(f.run("Search 500 2", chat) == 0);
    CHECK(g_rec.calls.empty());
    CHECK(f.run("ShootAll", chat) != 0);
    CHECK(console::console_flags(f.game()) == console::console_flag::shoot_all);

    f.run("Assign Standing_FireOrder 2");
    f.run("assign STOP 1");
    f.run("Assign Unknown 1");
    f.run("Assign 5 7");
    f.run("Assign");
    CHECK((g_rec.calls == Calls{"mission 43 0 2", "mission 45 0 1"}));

    g_rec.calls.clear();
    f.run("Search 500");
    f.run("Search 0 2.5");
    f.run("Search 700 1.5 x");
    f.run("Search -3 0.25");
    f.run("Search 1 -1.5");
    CHECK(
        (g_rec.calls == Calls{
                            "search nodes 500",
                            "search weight 163840",
                            "search nodes 700",
                            "search nodes -3",
                            "search weight 16384",
                            "search nodes 1",
                            "search weight -98304",
                        })
    );
}

void test_debug_break_gate() {
    Fixture f;
    f.run("DebugBreak 1");
    CHECK(g_rec.calls.empty());
    f.run("Now Film Chris Include Reload Assert");
    f.game().outcome_flags = console::outcome_flag::debug_keys;
    f.run("DebugBreak 3");
    f.run("DebugBreak 7");
    f.run("DebugBreak");
    CHECK((g_rec.calls == std::vector<std::string>{"crash 3", "crash 0"}));
}

// --- Hotkeys ---------------------------------------------------------------

struct KeyRecorder {
    std::vector<std::string> calls;
    bool shift = false;
    bool alt = false;
    std::vector<std::string> listing;
};

KeyRecorder g_keys;

bool key_shift(void*) {
    return g_keys.shift;
}

bool key_alt(void*) {
    return g_keys.alt;
}

oa::data::campaign::SessionKind key_session(void*) {
    return oa::data::campaign::SessionKind::skirmish;
}

void key_sound(void*, const char* name) {
    g_keys.calls.push_back(std::string("sound ") + name);
}

void key_speed(void*, int32_t direction) {
    g_keys.calls.push_back("speed " + std::to_string(direction));
}

void key_squad(void*, int32_t squad, bool add) {
    g_keys.calls.push_back("squad " + std::to_string(squad) + (add ? "+" : ""));
}

void key_build(void*, int32_t index) {
    g_keys.calls.push_back("build " + std::to_string(index));
}

void key_category(void*, const char* category, bool) {
    g_keys.calls.push_back(std::string("category ") + category);
}

void key_options(void*) {
    g_keys.calls.push_back("options");
}

void key_list(void*, const char* pattern, void (*visit)(void*, const char*), void* user) {
    g_keys.calls.push_back(std::string("list ") + pattern);
    for (const auto& name : g_keys.listing)
        visit(user, name.c_str());
}

void key_movie(void*, const char* path) {
    g_keys.calls.push_back(std::string("movie ") + path);
}

console::HotkeyHost make_key_host() {
    console::HotkeyHost host{};
    host.shift_down = key_shift;
    host.alt_down = key_alt;
    host.session_kind = key_session;
    host.play_sound = key_sound;
    host.change_game_speed = key_speed;
    host.select_squad = key_squad;
    host.select_build_item = key_build;
    host.select_by_category = key_category;
    host.open_options_panel = key_options;
    host.list_files = key_list;
    host.begin_movie_capture = key_movie;
    return host;
}

void test_hotkeys() {
    Fixture f;
    const console::HotkeyHost keys = make_key_host();
    g_keys = KeyRecorder{};
    console::hotkey_dispatch(&f.con, &keys, '+');
    console::hotkey_dispatch(&f.con, &keys, '_');
    console::hotkey_dispatch(&f.con, &keys, '3');
    g_keys.alt = true;
    console::hotkey_dispatch(&f.con, &keys, '3');
    g_keys.alt = false;
    console::hotkey_dispatch(&f.con, &keys, 0xab);                 // Ctrl+B
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::tab); // not multiplayer: options
    CHECK(
        (g_keys.calls == std::vector<std::string>{
                             "speed 1",
                             "speed -1",
                             "build 2",
                             "squad 3",
                             "sound SelectSquad",
                             "category CTRL_B",
                             "options"
                         })
    );
    CHECK((f.game().frame_flags & console::kFrameFlagOptionsOpen) != 0);
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::escape);
    CHECK((f.game().frame_flags & console::kFrameFlagOptionsOpen) == 0);

    console::hotkey_dispatch(&f.con, &keys, '~');
    CHECK(f.game().graphics_flags == console::graphics_flag::damage_bars);
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::f1 + 3);
    CHECK(
        f.game().graphics_flags ==
        (console::graphics_flag::damage_bars | console::graphics_flag::kill_board)
    );
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::pause);
    CHECK(f.game().sim_run_flags == console::kSimRunPaused);

    // F11 needs the passphrase; debug keys then take over '='.
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::f11);
    CHECK((f.game().outcome_flags & console::outcome_flag::debug_keys) == 0);
    f.run("Now Film Chris Include Reload Assert");
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::f11);
    CHECK((f.game().outcome_flags & console::outcome_flag::debug_keys) != 0);
    g_keys.calls.clear();
    f.game().players[1].energy = 3.0f;
    console::hotkey_dispatch(&f.con, &keys, '=');
    CHECK(g_keys.calls.empty()); // speed locked in debug mode
    CHECK(f.game().players[1].energy == 1000.0f);
    CHECK(f.game().players[1].metal == 500.0f);
    console::hotkey_dispatch(&f.con, &keys, 'm');
    console::hotkey_dispatch(&f.con, &keys, 'm');
    CHECK(f.game().debug_overlay == 2);
    f.units[2].type_index = 7;
    f.game().cursor_unit_id = 2;
    console::hotkey_dispatch(&f.con, &keys, ']');
    CHECK((f.units[2].flags & OA_UNIT_FLAG_DEATH_PENDING) != 0);
    CHECK(f.units[2].last_attacker_owner == OA_PLAYER_COUNT);
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::f11);
    CHECK((f.game().outcome_flags & console::outcome_flag::debug_keys) == 0);
    CHECK(f.game().debug_overlay == 0);

    // '\' re-runs the last line under the chat gate. Clock is an option, so
    // it repeats with cheats still off. ATM repeats once cheats are allowed.
    f.run("Clock");
    const auto clock = console::console_flags(f.game()) & console::console_flag::clock;
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::repeat_command);
    CHECK((console::console_flags(f.game()) & console::console_flag::clock) != clock);
    f.run("Clock");
    f.run("Clock");
    f.con.cheats_enabled = true;
    f.run("ATM");
    const float metal = f.game().players[0].metal;
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::repeat_command);
    CHECK(f.game().players[0].metal == metal + 1000.0f);

    // Ctrl+F10 starts MOVIE<n+1> after the highest existing folder.
    std::snprintf(console::game_bytes(f.game(), console::game_offset::output_directory), 16, "out");
    g_keys.calls.clear();
    g_keys.listing = {"MOVIE003", "MOVIE011", "MOVIEX"};
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::control_f10);
    CHECK(f.game().capture_enabled == 12);
    CHECK(std::strcmp(f.game().capture_path, "out\\MOVIE012") == 0);
    CHECK((g_keys.calls == std::vector<std::string>{"list out\\MOVIE*", "movie out\\MOVIE012"}));
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::control_f10);
    CHECK(f.game().capture_enabled == 0);

    // A folder too long for Game.output_directory comes from the host, and
    // the movie folder too long for Game.capture_path is given whole to the
    // host while the field is left empty.
    const std::string deep = long_folder();
    g_long_output = deep;
    f.host.output_directory = rec_output_directory;
    f.game().output_directory[0] = '\0';
    g_keys.calls.clear();
    g_keys.listing = {"MOVIE002"};
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::control_f10);
    CHECK(f.game().capture_enabled == 3);
    CHECK(f.game().capture_path[0] == '\0');
    CHECK(
        (g_keys.calls ==
         std::vector<std::string>{"list " + deep + "\\MOVIE*", "movie " + deep + "\\MOVIE003"})
    );
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::control_f10);
    f.host.output_directory = nullptr;
}

// ScrollSpeed keeps the low byte and IFace the whole value, both saving;
// SwitchAlt with an odd argument sets the bit without saving, and a digit
// then picks its squad without Alt and a build item with it.
void test_option_saves() {
    Fixture f;
    f.run("ScrollSpeed 300");
    CHECK(f.game().scroll_speed == 44);
    CHECK(g_rec.saves == 1);
    f.run("IFace 1");
    CHECK(game_load<int32_t>(f.game(), console::game_offset::interface_mode) == 1);
    CHECK(g_rec.saves == 2);
    f.run("SwitchAlt 3");
    CHECK(f.game().graphics_flags == console::graphics_flag::switch_alt);
    CHECK(g_rec.saves == 2);
    const console::HotkeyHost keys = make_key_host();
    g_keys = KeyRecorder{};
    console::hotkey_dispatch(&f.con, &keys, '3');
    g_keys.alt = true;
    console::hotkey_dispatch(&f.con, &keys, '3');
    g_keys.alt = false;
    CHECK((g_keys.calls == std::vector<std::string>{"squad 3", "sound SelectSquad", "build 2"}));
}

void test_indexed_names() {
    const console::HotkeyHost keys = make_key_host();
    g_keys = KeyRecorder{};
    g_keys.listing = {"SHOT0007.PCX", "SHOT0002.PCX"};
    CHECK(console::next_indexed_file_name(&keys, "shots", "SHOT", "PCX") == "shots\\SHOT0008.PCX");
    CHECK(g_keys.calls.back() == "list shots\\SHOT*.PCX");
    g_keys.listing.clear();
    CHECK(console::next_indexed_file_name(&keys, "dir\\", "A", "pcx") == "dir\\A0001.pcx");
    CHECK(console::next_indexed_file_name(&keys, "", "A", "pcx") == "A0001.pcx");
    // A directory deeper than any of the game's fields is kept whole.
    const std::string deep = long_folder();
    CHECK(
        console::next_indexed_file_name(&keys, deep.c_str(), "BIGSHOT", "bmp") ==
        deep + "\\BIGSHOT0001.bmp"
    );
    CHECK(g_keys.calls.back() == "list " + deep + "\\BIGSHOT*.bmp");
}

void key_team_menu(void*) {
    g_keys.calls.push_back("team menu");
}

// A mod's console rules: AI and Control are cheats whatever
// console.ai-control-cheat-group says, LOSType moves only under its own
// rule, and the ATM amount follows console.atm-amount.
void test_mod_console_rules() {
    namespace rules = oa::data::match_rules;
    const uint32_t cheat = console::command_class::cheat;
    const uint32_t chat_options =
        console::command_class::option | console::command_class::private_echo;
    {
        // OA: AI and Control are cheats with the hack off. LOSType stays an option.
        Fixture f;
        console::console_apply_rules(&f.con, rules::MatchRules{});
        CHECK(f.run("AI", cheat) == cheat);
        CHECK(f.run("Control 1", cheat) == cheat);
        CHECK(f.run("LOSType", cheat) == 0);
        CHECK(f.run("LOSType", chat_options) == chat_options);
        CHECK(f.run("AI", console::command_class::developer) == 0);
        CHECK(f.con.atm_amount == 1000.0f && !f.con.key_remaps && !f.con.team_menu_every_game);
    }
    {
        Fixture f;
        rules::MatchRules mod{};
        mod.console.ai_control_cheat_group.enabled = true;
        console::console_apply_rules(&f.con, mod);
        CHECK(f.run("AI", cheat) == cheat);
        CHECK(f.run("Control 1", cheat) == cheat);
        // LOSType keeps its class unless its own rule is on.
        CHECK(f.run("LOSType", chat_options) == chat_options);
        // With cheats allowed, the chat line runs +AI and echoes it to everyone.
        f.con.cheats_enabled = true;
        const char* echo = nullptr;
        CHECK(
            console::console_submit_chat_line(&f.con, "+ai", 3, &echo) == console::kChatModeEveryone
        );
        f.con.cheats_enabled = false;
        CHECK(console::console_submit_chat_line(&f.con, "+ai", 3, &echo) == 3);
        // Turning the hack off leaves AI a cheat.
        console::console_apply_rules(&f.con, rules::MatchRules{});
        CHECK(f.run("AI", cheat) == cheat);
    }
    {
        Fixture f;
        rules::MatchRules mod{};
        mod.console.lostype_cheat_group.enabled = true;
        console::console_apply_rules(&f.con, mod);
        CHECK(f.run("LOSType", chat_options) == 0);
        CHECK(f.game().visibility_flags == 0);
        CHECK(f.run("LOSType", cheat) == cheat);
        CHECK(f.game().visibility_flags == console::visibility_flag::los_type);
        // Its chat echo goes to everyone, as a cheat's does.
        f.con.cheats_enabled = true;
        const char* echo = nullptr;
        CHECK(
            console::console_submit_chat_line(&f.con, "+LOSType", 3, &echo) ==
            console::kChatModeEveryone
        );
        CHECK(f.run("AI", cheat) == cheat);
    }
    {
        // ATM: the amount is added in single precision.
        Fixture f;
        rules::MatchRules mod{};
        mod.console.atm_amount.enabled = true;
        mod.console.atm_amount.amount = 1000.0;
        console::console_apply_rules(&f.con, mod);
        f.game().players[0].energy = 5.0f;
        f.run("ATM");
        CHECK(f.game().players[0].energy == 1005.0f);
        mod.console.atm_amount.amount = 4294967296000.0;
        console::console_apply_rules(&f.con, mod);
        f.run("ATM");
        CHECK(f.game().players[0].energy == 1005.0f + 4294967296000.0f);
        CHECK(f.game().players[0].metal == 1000.0f + 4294967296000.0f);
        // The amount is held in single precision.
        mod.console.atm_amount.amount = 1.0 + 0x1p-29;
        console::console_apply_rules(&f.con, mod);
        CHECK(f.con.atm_amount == 1.0f);
        mod.console.atm_amount.amount = 2.5;
        console::console_apply_rules(&f.con, mod);
        f.game().players[0].metal = 0.0f;
        f.run("ATM");
        CHECK(f.game().players[0].metal == 2.5f);
        // Off, the amount is 1000 whatever the parameter says.
        mod.console.atm_amount.enabled = false;
        console::console_apply_rules(&f.con, mod);
        f.run("ATM");
        CHECK(f.game().players[0].metal == 1002.5f);
    }
}

// Console key remaps: Insert re-runs the last line and F10 toggles the
// debug keys, '\' does nothing; without them Insert and F10 do nothing.
void test_key_remaps() {
    namespace rules = oa::data::match_rules;
    const console::HotkeyHost keys = make_key_host();
    g_keys = KeyRecorder{};
    {
        Fixture f;
        f.run("Now Film Chris Include Reload Assert");
        f.run("ATM");
        const float metal = f.game().players[0].metal;
        console::hotkey_dispatch(&f.con, &keys, console::hotkey::insert);
        console::hotkey_dispatch(&f.con, &keys, console::hotkey::f10);
        CHECK(f.game().players[0].metal == metal);
        CHECK((f.game().outcome_flags & console::outcome_flag::debug_keys) == 0);
    }
    Fixture f;
    rules::MatchRules mod{};
    mod.console.key_remaps.enabled = true;
    console::console_apply_rules(&f.con, mod);
    f.run("ATM");
    float metal = f.game().players[0].metal;
    // F10 still needs the passphrase. Insert repeats only while the last line may run.
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::insert);
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::f10);
    CHECK(f.game().players[0].metal == metal);
    CHECK((f.game().outcome_flags & console::outcome_flag::debug_keys) == 0);
    f.run("Now Film Chris Include Reload Assert");
    f.run("ATM");
    metal = f.game().players[0].metal;
    // The remapped backslash still does nothing. Insert repeats, and a cheat
    // repeats only while cheats are allowed: the passphrase is not enough.
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::repeat_command);
    CHECK(f.game().players[0].metal == metal);
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::insert);
    CHECK(f.game().players[0].metal == metal);
    f.con.cheats_enabled = true;
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::insert);
    CHECK(f.game().players[0].metal == metal + 1000.0f);
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::f10);
    CHECK((f.game().outcome_flags & console::outcome_flag::debug_keys) != 0);
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::f11);
    CHECK((f.game().outcome_flags & console::outcome_flag::debug_keys) == 0);
    // Ctrl+F10 keeps its own key.
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::control_f10);
    CHECK(f.game().capture_enabled != 0);
}

// Every listed code's gate. Universal commands run from the chat line with
// cheats off. +atm, +nowisee, +ai, +control and a unit name do not, and the
// passphrase does not let them. With cheats on they run, in the fixture
// that stands for a skirmish or a campaign (both allow cheats) and for a
// multiplayer game whose room allows them.
void test_listed_command_gates() {
    Fixture f;
    const char* echo = nullptr;
    const uint32_t options = console::command_class::option | console::command_class::private_echo;
    const char* universal[] = {
        "NoShake",
        "ShootAll",
        "SetShareMetal 10",
        "SetShareEnergy 10",
        "ShareRadar",
        "ShareMetal",
        "ShareEnergy",
        "ShareMapping",
        "ShareAll",
        "Give 1 1 metal",
        "Clock",
        "SwitchAlt",
        "BPS",
        "Dither",
        "Logo 1 0",
        "ScreenChat",
        "Contour 1",
        "ShowRanges",
        "SFX",
        "Compression",
        "Selectable",
        "BigBrother",
        "Gamma 10",
        "Shadow",
        "FShadow",
        "TShadow",
        "AntiAlias",
        "Shading",
        "Light 1 2 3",
        "ScrollSpeed 4",
        "Sound3D",
        "CDStop",
        "CDPlay 1",
        "MusicMode 1",
        "LOSType",
        "Sing",
        "IFace 1",
        "NoMetal",
        "NoEnergy",
        "MakePoster 10 10",
    };
    for (const char* command : universal) {
        const auto ran = f.run(command, options);
        const std::string line = std::string("+") + command;
        const auto mode = console::console_submit_chat_line(&f.con, line.c_str(), 3, &echo);
        // BPS and Compression are registered by network play, not the console
        // alone, so the option mask finds nothing here.
        const bool extension_only =
            std::strcmp(command, "BPS") == 0 || std::strcmp(command, "Compression") == 0;
        if (extension_only) {
            CHECK(ran == 0);
            CHECK(mode == 3);
            continue;
        }
        CHECK(ran == options);
        const bool shared = std::strncmp(command, "ShootAll", 8) == 0 ||
                            std::strncmp(command, "NoMetal", 7) == 0 ||
                            std::strncmp(command, "NoEnergy", 8) == 0;
        CHECK(mode == (shared ? console::kChatModeEveryone : console::kChatModeLocalOnly));
    }
    // BPS and Compression are registered by network play, not the console
    // alone, so the option mask finds nothing here. The extension test
    // covers them once that play is bound. They are still universal.
    CHECK(f.run("BPS", options) == 0);
    CHECK(f.run("Compression", options) == 0);

    const auto metal = f.game().players[0].metal;
    const auto local = f.game().local_player_index;
    const auto status = f.game().players[1].status;
    for (const char* command : {"atm", "nowisee", "ai 1", "control 1", "ARMCOM"}) {
        const std::string line = std::string("+") + command;
        CHECK(console::console_submit_chat_line(&f.con, line.c_str(), 3, &echo) == 3);
    }
    CHECK(f.game().players[0].metal == metal);
    CHECK(f.game().local_player_index == local);
    CHECK(f.game().players[1].status == status);
    CHECK(g_rec.calls.empty() || g_rec.calls.back() != "create 0 1 0,0");

    f.run("Now Film Chris Include Reload Assert");
    CHECK(console::console_submit_chat_line(&f.con, "+atm", 3, &echo) == 3);
    CHECK(f.game().players[0].metal == metal);
    CHECK(console::console_submit_chat_line(&f.con, "+SeaLevel 4", 3, &echo) == 3);
    CHECK(f.game().sea_level == 4);

    f.con.cheats_enabled = true;
    CHECK(
        console::console_submit_chat_line(&f.con, "+atm", 3, &echo) == console::kChatModeEveryone
    );
    CHECK(f.game().players[0].metal == metal + 1000.0f);
    f.game().visibility_flags = console::visibility_flag::mapping;
    CHECK(
        console::console_submit_chat_line(&f.con, "+nowisee", 3, &echo) ==
        console::kChatModeEveryone
    );
    CHECK((f.game().visibility_flags & console::visibility_flag::mapping) == 0);
    // Player 1 started as a computer. +AI says so and leaves them, then hands
    // the local human to the computer and back without touching that computer.
    g_rec.messages.clear();
    const auto computer_state = f.world->player_info[1].state;
    CHECK(
        console::console_submit_chat_line(&f.con, "+ai 1", 3, &echo) == console::kChatModeEveryone
    );
    CHECK(f.game().players[1].status == OA_PLAYER_STATUS_COMPUTER);
    CHECK(f.world->player_info[1].state == computer_state);
    CHECK(g_rec.messages.back() == "2:Already a computer player");
    CHECK(
        console::console_submit_chat_line(&f.con, "+ai 0", 3, &echo) == console::kChatModeEveryone
    );
    CHECK(f.game().players[0].status == OA_PLAYER_STATUS_COMPUTER);
    CHECK(f.game().players[1].status == OA_PLAYER_STATUS_COMPUTER);
    CHECK(
        console::console_submit_chat_line(&f.con, "+ai 0", 3, &echo) == console::kChatModeEveryone
    );
    CHECK(f.game().players[0].status == OA_PLAYER_STATUS_LOCAL);
    CHECK(f.game().players[1].status == OA_PLAYER_STATUS_COMPUTER);
    CHECK(f.world->player_info[1].state == computer_state);
    CHECK(
        console::console_submit_chat_line(&f.con, "+control 1", 3, &echo) ==
        console::kChatModeEveryone
    );
    CHECK(f.game().local_player_index == 1);
    CHECK(f.game().viewpoint_player == 1);
    CHECK(
        console::console_submit_chat_line(&f.con, "+control 0", 3, &echo) ==
        console::kChatModeEveryone
    );
    CHECK(f.game().local_player_index == 0);
    CHECK(f.game().viewpoint_player == 0);

    // The passphrase is still on. 3.1c then reads a debug script for a name
    // the command table does not have, so +xyzzy is not plain chat and not a unit.
    g_rec.calls.clear();
    CHECK(console::console_submit_chat_line(&f.con, "+xyzzy", 3, &echo) == 3);
    CHECK((g_rec.calls == std::vector<std::string>{"read debugdat\\xyzzy.txt"}));
    f.run("Now");
    g_rec.calls.clear();
    CHECK(console::console_submit_chat_line(&f.con, "+xyzzy", 3, &echo) == 3);
    CHECK(g_rec.calls.empty());
}

// +UNITNAME creates the unit at the pointer for player 0, or for the player
// named after it. A free slot still gets the unit. A number that is not a
// slot is announced and no unit is created. With cheats off the name does
// nothing, passphrase or not.
void test_unit_name_spawn() {
    Fixture f;
    console::game_store(
        f.game(), console::game_offset::cursor_position, oa::FixedVec3{100 << 16, 0, 200 << 16}
    );
    f.con.cheats_enabled = true;
    const char* echo = nullptr;
    CHECK(
        console::console_submit_chat_line(&f.con, "+ARMCOM", 3, &echo) == console::kChatModeEveryone
    );
    CHECK((g_rec.calls == std::vector<std::string>{"create 0 1 100,200"}));
    g_rec.calls.clear();
    CHECK(
        console::console_submit_chat_line(&f.con, "+ARMSOLAR 1", 3, &echo) ==
        console::kChatModeEveryone
    );
    CHECK((g_rec.calls == std::vector<std::string>{"create 1 3 100,200"}));
    g_rec.calls.clear();
    g_rec.messages.clear();
    CHECK(
        console::console_submit_chat_line(&f.con, "+ARMCOM 4", 3, &echo) ==
        console::kChatModeEveryone
    );
    CHECK((g_rec.calls == std::vector<std::string>{"create 4 1 100,200"}));
    CHECK(g_rec.messages.empty());
    g_rec.calls.clear();
    g_rec.messages.clear();
    CHECK(
        console::console_submit_chat_line(&f.con, "+ARM* 99", 3, &echo) ==
        console::kChatModeEveryone
    );
    CHECK(g_rec.calls.empty());
    CHECK(g_rec.messages.back() == "2:No such player");

    // A mirrored player is named, so the notice is not "No such player",
    // and this machine does not create the unit.
    oa::Player& remote = f.game().players[2];
    remote.in_use = 1;
    remote.status = OA_PLAYER_STATUS_MIRRORED;
    remote.index = 2;
    remote.info = oa::oa_ref_from_index(2);
    g_rec.calls.clear();
    g_rec.messages.clear();
    CHECK(
        console::console_submit_chat_line(&f.con, "+ARMCOM 2", 3, &echo) ==
        console::kChatModeEveryone
    );
    CHECK(g_rec.calls.empty());
    CHECK(g_rec.messages.empty());

    f.con.cheats_enabled = false;
    g_rec.calls.clear();
    CHECK(console::console_submit_chat_line(&f.con, "+ARMCOM", 3, &echo) == 3);
    CHECK(g_rec.calls.empty());
    f.run("Now Film Chris Include Reload Assert");
    CHECK(console::console_submit_chat_line(&f.con, "+ARMCOM", 3, &echo) == 3);
    CHECK(g_rec.calls.empty());
}

// A received line runs the shared commands and leaves +ATM and +Control to
// the machine that typed them.
void test_remote_command_lines() {
    Fixture f;
    f.con.cheats_enabled = true;
    f.game().players[0].metal = 3.0f;
    console::console_apply_remote_line(&f.con, "<Alpha> +atm");
    CHECK(f.game().players[0].metal == 3.0f);
    console::console_apply_remote_line(&f.con, "<Alpha> +control 1");
    CHECK(f.game().local_player_index == 0);
    console::console_apply_remote_line(&f.con, "<Alpha> +shootall");
    CHECK((console::console_flags(f.game()) & console::console_flag::shoot_all) != 0);
    console::console_apply_remote_line(&f.con, "<Alpha> +nometal 1 40");
    CHECK(f.game().players[1].metal == 40.0f);

    // A received +AI is the sender's own: it hands over nothing here.
    const auto local_status = f.game().players[0].status;
    const auto local_state = f.world->player_info[0].state;
    console::console_apply_remote_line(&f.con, "<Alpha> +ai", 0);
    console::console_apply_remote_line(&f.con, "<Alpha> +ai 0", 1);
    CHECK(f.game().players[0].status == local_status);
    CHECK(f.world->player_info[0].state == local_state);

    console::game_store(
        f.game(), console::game_offset::cursor_position, oa::FixedVec3{80 << 16, 0, 90 << 16}
    );
    g_rec.calls.clear();
    // A bare unit name is the sender's: no unit appears at this machine's pointer.
    console::console_apply_remote_line(&f.con, "<Alpha> +CORCOM", 1);
    CHECK(g_rec.calls.empty());
    console::console_apply_remote_line(&f.con, "<Alpha> +CORCOM 1");
    CHECK((g_rec.calls == std::vector<std::string>{"create 1 2 80,90"}));
    g_rec.calls.clear();
    oa::Player& remote = f.game().players[2];
    remote.in_use = 1;
    remote.status = OA_PLAYER_STATUS_MIRRORED;
    remote.index = 2;
    remote.info = oa::oa_ref_from_index(2);
    f.world->player_info[2].state = OA_PLAYER_STATUS_LOCAL;
    // Nor does a received +AI that names another machine's player.
    console::console_apply_remote_line(&f.con, "<Alpha> +ai 2");
    CHECK(remote.status == OA_PLAYER_STATUS_MIRRORED);
    CHECK(f.world->player_info[2].state == OA_PLAYER_STATUS_LOCAL);
    console::console_apply_remote_line(&f.con, "<Alpha> +ARMCOM 2");
    CHECK(g_rec.calls.empty());

    f.con.cheats_enabled = false;
    const auto status = f.game().players[1].status;
    console::console_apply_remote_line(&f.con, "<Alpha> +ai 1");
    CHECK(f.game().players[1].status == status);
    console::console_apply_remote_line(&f.con, "<Alpha> +ARMCOM 1");
    CHECK(g_rec.calls.empty());
    // A universal shared command still runs with cheats off.
    f.game().players[0].metal = 9.0f;
    console::console_apply_remote_line(&f.con, "<Alpha> +nometal");
    CHECK(f.game().players[0].metal == 0.0f);
    // A bare +NoMetal names the sender, not this machine's local player.
    f.game().local_player_index = 1;
    f.game().players[0].metal = 9.0f;
    f.game().players[1].metal = 4.0f;
    console::console_apply_remote_line(&f.con, "<Alpha> +nometal", 0);
    CHECK(f.game().players[0].metal == 0.0f);
    CHECK(f.game().players[1].metal == 4.0f);
}

// +AI hands over only the players this machine runs: its own human, handed
// to the computer and back, and never a player another machine runs, which
// is refused with a notice. A computer seated beside them is left alone.
void test_ai_is_this_machines_only() {
    Fixture f;
    f.con.cheats_enabled = true;
    oa::Game& g = f.game();
    g.players[0].status = OA_PLAYER_STATUS_LOCAL;
    f.world->player_info[0].state = OA_PLAYER_STATUS_LOCAL;
    oa::Player& other = g.players[1];
    other.in_use = 1;
    other.status = OA_PLAYER_STATUS_MIRRORED;
    other.index = 1;
    other.info = oa::oa_ref_from_index(1);
    f.world->player_info[1].state = OA_PLAYER_STATUS_LOCAL;
    oa::Player& computer = g.players[2];
    computer.in_use = 1;
    computer.status = OA_PLAYER_STATUS_COMPUTER;
    computer.index = 2;
    computer.info = oa::oa_ref_from_index(2);
    f.world->player_info[2].state = OA_PLAYER_STATUS_COMPUTER;

    f.run("AI");
    CHECK(g.players[0].status == OA_PLAYER_STATUS_COMPUTER);
    CHECK(f.world->player_info[0].state == OA_PLAYER_STATUS_COMPUTER);
    f.run("AI");
    CHECK(g.players[0].status == OA_PLAYER_STATUS_LOCAL);
    CHECK(f.world->player_info[0].state == OA_PLAYER_STATUS_LOCAL);
    CHECK(computer.status == OA_PLAYER_STATUS_COMPUTER);

    g_rec.messages.clear();
    f.run("AI 1");
    CHECK(other.status == OA_PLAYER_STATUS_MIRRORED);
    CHECK(f.world->player_info[1].state == OA_PLAYER_STATUS_LOCAL);
    CHECK(!g_rec.messages.empty());
    if (!g_rec.messages.empty())
        CHECK(g_rec.messages.back() == "2:That player is run from another machine");

    g_rec.messages.clear();
    f.run("AI 2");
    CHECK(computer.status == OA_PLAYER_STATUS_COMPUTER);
    CHECK(!g_rec.messages.empty());
    if (!g_rec.messages.empty())
        CHECK(g_rec.messages.back() == "2:Already a computer player");
}

// Tab opens the team menu outside multiplayer under the alliance-menu rule.
void test_team_menu_every_game() {
    namespace rules = oa::data::match_rules;
    console::HotkeyHost keys = make_key_host();
    keys.open_team_menu = key_team_menu;
    g_keys = KeyRecorder{};
    Fixture f;
    console::console_apply_rules(&f.con, rules::MatchRules{});
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::tab);
    CHECK((g_keys.calls == std::vector<std::string>{"options"}));
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::escape);
    rules::MatchRules mod{};
    mod.teams.alliance_menu_all_game_types.enabled = true;
    console::console_apply_rules(&f.con, mod);
    g_keys.calls.clear();
    console::hotkey_dispatch(&f.con, &keys, console::hotkey::tab);
    CHECK((g_keys.calls == std::vector<std::string>{"team menu"}));
    CHECK((f.game().frame_flags & console::kFrameFlagOptionsOpen) == 0);
}

} // namespace

// The local player's patrol reclaim shares, metal then energy.
int32_t g_patrol_shares[2] = {20, 20};

void test_give_commands() {
    namespace rules = oa::data::match_rules;
    Fixture f;
    rules::MatchRules mod{};
    mod.sharing.give_commands.enabled = true;
    console::console_apply_rules(&f.con, mod);
    auto& players = f.game().players;
    players[2] = players[1];
    players[2].index = 2;
    std::snprintf(players[0].name, sizeof players[0].name, "Me");
    std::snprintf(players[1].name, sizeof players[1].name, "Big Bob");
    std::snprintf(players[2].name, sizeof players[2].name, "Bill");
    players[0].metal = 400.0f;
    players[0].energy = 90.0f;
    players[1].metal = 450.0f;
    for (uint8_t slot = 1; slot < 3; ++slot) {
        players[0].alliance[slot] = 1;
        players[slot].alliance[0] = 1;
    }
    const auto said = [&](const char* line) {
        g_rec.messages.clear();
        g_rec.calls.clear();
        f.run(line);
        return g_rec.messages.empty() ? std::string{} : g_rec.messages.back();
    };
    // By slot, by the start of a name and by a name with a space; capped at
    // the ally's room and at what the giver has.
    CHECK(said("Give 2 30 metal") == "2:Gave 30 metal to Bill.");
    CHECK((g_rec.calls == std::vector<std::string>{"metal 0>2 30"}));
    CHECK(said("GiveMetal big bob 70") == "2:Gave 50 metal to Big Bob.");
    CHECK(said("GiveEnergy bil 500") == "2:Gave 90 energy to Bill.");
    CHECK((g_rec.calls == std::vector<std::string>{"energy 0>2 90"}));
    CHECK(said("Give b 5 metal") == "2:More than one player's name begins with \"b\".");
    CHECK(said("Give nobody 5 metal") == "2:No player matches \"nobody\".");
    CHECK(said("Give 7 5 metal") == "2:No player matches \"7\".");
    CHECK(said("Give me 5 metal") == "2:You cannot give resources to yourself.");
    CHECK(said("Give 2 -5 metal") == "2:The amount must be a whole number of at least 1.");
    CHECK(said("Give 2 5 wood") == "2:Usage: +give <player> <amount> metal|energy");
    CHECK(said("GiveMetal 2") == "2:Usage: +givemetal <player> <amount>");
    players[2].alliance[0] = 0;
    CHECK(said("Give 2 5 metal") == "2:You can only give to allies.");
    players[0].metal = 0.0f;
    CHECK(said("Give 1 5 metal") == "2:You have no metal to give.");
    CHECK(g_rec.calls.empty());
    // A share threshold may be a percentage of storage.
    f.game().session_flags = 1;
    CHECK(said("SetShareMetal 40%") == "2:OK.  Will share metal if above 40% (200)");
    CHECK(console::player_load<float>(players[0], 0xe4) == 200.0f);
    CHECK(said("SetShareEnergy 250") == "2:OK.  Will share energy if above 250");
}

// The percentages the local player's metal and energy thresholds follow; -1
// for a plain amount.
int32_t g_share_percents[2] = {-1, -1};

void test_share_percent_commands() {
    namespace rules = oa::data::match_rules;
    Fixture f;
    f.host.set_share_percent = [](void*, bool metal, int32_t percent) {
        g_share_percents[metal ? 0 : 1] = percent;
        return true;
    };
    rules::MatchRules mod{};
    mod.sharing.percent_thresholds.enabled = true;
    console::console_apply_rules(&f.con, mod);
    auto& player = f.game().players[0];
    player.metal_storage = 500.0f;
    f.game().session_flags = 1;
    f.run("SetShareMetal 40%");
    CHECK(g_rec.messages.back() == "2:OK.  Will share metal if above 40% (200)");
    CHECK(g_share_percents[0] == 40 && player.metal_share_threshold == 200.0f);
    f.run("SetShareMetal 250");
    CHECK(g_share_percents[0] == -1 && player.metal_share_threshold == 250.0f);
    // The gift commands stay 3.1c's.
    CHECK(!f.con.give_commands);
}

void test_patrol_reclaim_commands() {
    namespace rules = oa::data::match_rules;
    Fixture f;
    f.host.patrol_reclaim = [](void*, bool metal) { return g_patrol_shares[metal ? 0 : 1]; };
    f.host.set_patrol_reclaim = [](void*, bool metal, int32_t percent) {
        g_patrol_shares[metal ? 0 : 1] = percent;
        return true;
    };
    console::console_apply_rules(&f.con, rules::MatchRules{});
    f.run("SetReclaimMetal 40", console::command_class::option);
    CHECK(g_patrol_shares[0] == 20);
    rules::MatchRules mod{};
    mod.orders.patrol_reclaim_thresholds.enabled = true;
    console::console_apply_rules(&f.con, mod);
    f.run("SetReclaimMetal 40");
    CHECK(g_patrol_shares[0] == 40 && g_patrol_shares[1] == 20);
    CHECK(
        g_rec.messages.back() == "2:Patrols reclaim: metal below 40% of storage, energy below 20%."
    );
    f.run("SetReclaimEnergy 0%");
    CHECK(g_patrol_shares[1] == 0);
    f.run("SetReclaimEnergy 101");
    CHECK(g_patrol_shares[1] == 0);
    CHECK(g_rec.messages.back() == "2:Usage: +setreclaimenergy <0-100> (now 0%)");
}

int main() {
    test_give_commands();
    test_share_percent_commands();
    test_patrol_reclaim_commands();
    test_console_flag_toggles();
    test_graphics_toggles();
    test_visibility_and_values();
    test_resource_cheats();
    test_passphrase();
    test_masks_and_chat();
    test_cheats_by_game_type();
    test_share_commands();
    test_extension_commands_absent();
    test_extension_hook();
    test_logo_and_control();
    test_outcomes_and_kill();
    test_selectable_and_observer();
    test_film_and_poster();
    test_spawn_and_scripts();
    test_name_matching();
    test_ai_profile();
    test_print_weights();
    test_debug_break_gate();
    test_unit_commands();
    test_hotkeys();
    test_option_saves();
    test_indexed_names();
    test_mod_console_rules();
    test_key_remaps();
    test_listed_command_gates();
    test_unit_name_spawn();
    test_remote_command_lines();
    test_ai_is_this_machines_only();
    test_team_menu_every_game();
    if (g_failures != 0) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failures);
        return 1;
    }
    std::puts("console: all checks passed");
    return 0;
}
