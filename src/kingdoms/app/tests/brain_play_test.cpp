// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms brain match: the monarch, the mana, the folder name, and the report.
#include "oa/kingdoms/app/brain_order.hpp"
#include "oa/kingdoms/app/brain_play.hpp"

#include "oa/base/sha256.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/ui/screens_skirmish/room.hpp"
#include "oa/test/check.hpp"

#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <span>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

namespace {

namespace app = oa::kingdoms::app;

/// The status of a seat a computer player sits in, and of a person's.
constexpr uint8_t computer_status = 2;
constexpr uint8_t person_status = 1;

struct Silence {
    std::ostringstream sink;
    std::streambuf* previous{nullptr};

    Silence() : previous(std::cout.rdbuf(sink.rdbuf())) {}

    ~Silence() { std::cout.rdbuf(previous); }
};

struct TempTree {
    std::filesystem::path path;

    explicit TempTree(std::filesystem::path made) : path(std::move(made)) {
        std::filesystem::create_directories(path);
    }

    ~TempTree() { std::filesystem::remove_all(path); }
};

void write_file(const std::filesystem::path& path, std::string_view text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out << text;
}

void put_text(char* dest, int bytes, const char* text) {
    std::memset(dest, 0, static_cast<std::size_t>(bytes));
    if (bytes <= 1)
        return;
    const std::size_t room = static_cast<std::size_t>(bytes - 1);
    const std::size_t length = std::strlen(text);
    std::memcpy(dest, text, length < room ? length : room);
}

const char* manifest_text() {
    return "oabrain: 1\n"
           "id: kingdoms-patrol\n"
           "name: \"Patrol Brain\"\n"
           "version: \"1.0\"\n"
           "author:\n"
           "  name: \"Ridge Testers\"\n"
           "description: \"Moves one unit.\"\n"
           "tags: [\"teaching\"]\n"
           "works-with: [\"*\"]\n"
           "levels:\n"
           "  - id: patrol\n"
           "    name: \"Patrol\"\n"
           "    difficulty: hard\n"
           "entry: brain.lua\n";
}

const char* play_script() {
    return "local hooks = {}\n"
           "function hooks.start()\n"
           "  brain.interface(2)\n"
           "end\n"
           "function hooks.onTick()\n"
           "  local units = me:units()\n"
           "  if #units ~= 2 then error(\"count\") end\n"
           "  local peasant, king = false, false\n"
           "  for i = 1, #units do\n"
           "    local name = units[i].type_name\n"
           "    if name == \"PEASANT\" then peasant = true end\n"
           "    if name == \"ARAKING\" then\n"
           "      king = true\n"
           "      if units[i].monarch ~= true then error(\"monarch\") end\n"
           "      if not units[i]:move({x = 1, y = 0, z = 0}) then error(\"move\") end\n"
           "    end\n"
           "  end\n"
           "  if not peasant or not king then error(\"names\") end\n"
           "  local mana = me.resources\n"
           "  if mana == nil or mana[1] == nil or mana[1].stored:tonumber() ~= 42 then "
           "error(\"mana\") end\n"
           "end\n"
           "return hooks\n";
}

const char* boom_script() {
    return "local hooks = {}\n"
           "function hooks.start()\n"
           "  brain.interface(2)\n"
           "end\n"
           "function hooks.onTick()\n"
           "  error(\"boom\")\n"
           "end\n"
           "return hooks\n";
}

const char* endless_script() {
    return "local hooks = {}\n"
           "function hooks.start()\n"
           "  brain.interface(2)\n"
           "end\n"
           "function hooks.onTick()\n"
           "  while true do end\n"
           "end\n"
           "return hooks\n";
}

/// Loops on tick 1, then stops itself on tick 4 with the ticks it played.
const char* slow_once_script() {
    return "local hooks = {}\n"
           "local played = \"\"\n"
           "function hooks.start()\n"
           "  brain.interface(2)\n"
           "end\n"
           "function hooks.onTick(tick)\n"
           "  played = played .. \" \" .. tick\n"
           "  if tick == 1 then\n"
           "    while true do end\n"
           "  end\n"
           "  if tick == 4 then error(\"played\" .. played) end\n"
           "end\n"
           "return hooks\n";
}

const char* ignore_script() {
    return "local hooks = {}\n"
           "function hooks.start()\n"
           "  brain.interface(2)\n"
           "end\n"
           "function hooks.onTick()\n"
           "  local units = me:units()\n"
           "  if #units < 1 then error(\"none\") end\n"
           "  units[1]:move({x = 1, y = 0, z = 0})\n"
           "end\n"
           "return hooks\n";
}

const char* build_script() {
    return "local hooks = {}\n"
           "function hooks.start()\n"
           "  brain.interface(2)\n"
           "end\n"
           "function hooks.onTick()\n"
           "  local units = me:units()\n"
           "  if #units ~= 1 then error(\"count\") end\n"
           "  if units[1].max_health ~= 400 then error(\"health\") end\n"
           "  if not units[1]:build(\"wall\", {x = 1, y = 0, z = 2}) then error(\"build\") end\n"
           "end\n"
           "return hooks\n";
}

const char* stockpile_script() {
    return "local hooks = {}\n"
           "function hooks.start()\n"
           "  brain.interface(2)\n"
           "end\n"
           "function hooks.onTick()\n"
           "  local units = me:units()\n"
           "  if #units ~= 1 then error(\"count\") end\n"
           "  if units[1]:stockpile(2) then error(\"stockpiled\") end\n"
           "end\n"
           "return hooks\n";
}

const char* two_level_manifest() {
    return "oabrain: 1\n"
           "id: kingdoms-patrol\n"
           "name: \"Patrol Brain\"\n"
           "version: \"1.0\"\n"
           "author:\n"
           "  name: \"Ridge Testers\"\n"
           "description: \"Moves one unit.\"\n"
           "tags: [\"teaching\"]\n"
           "works-with: [\"*\"]\n"
           "levels:\n"
           "  - id: patrol\n"
           "    name: \"Patrol\"\n"
           "    difficulty: hard\n"
           "  - id: second\n"
           "    name: \"Second\"\n"
           "    difficulty: easy\n"
           "entry: brain.lua\n";
}

struct Fixture {
    std::unique_ptr<oa::kingdoms::KingdomsGame> game{
        std::make_unique<oa::kingdoms::KingdomsGame>()
    };
    oa::kingdoms::KingdomsUnit units[4]{};
    oa::kingdoms::sim::orders::KingdomsOrder orders[4]{};
    uint8_t in_use[4]{};
    oa::kingdoms::sim::orders::OrderStore store{};
    oa::kingdoms::sim::orders::OrderQueueEnv env{};
    oa::kingdoms::sim::orders::ScriptKind script{};
};

uint8_t kind_for_name(void*, const char* name) {
    if (name == nullptr)
        return 0;
    if (std::strcmp(name, "Move_Ground") == 0)
        return 1;
    if (std::strcmp(name, "MobileBuild") == 0)
        return 6;
    return 0;
}

const oa::kingdoms::sim::orders::ScriptKind* script_at(void* context, uint8_t) {
    return &static_cast<Fixture*>(context)->script;
}

oa::kingdoms::KingdomsPlayer* player_from_ref(void* context, oa::kingdoms::oa_ref32 seat) {
    auto* fixture = static_cast<Fixture*>(context);
    if (seat == 0 || seat > OA_KINGDOMS_PLAYER_COUNT)
        return nullptr;
    return &fixture->game->players[seat - 1];
}

void prepare(Fixture& fixture) {
    fixture.game->unit_array_begin = 0x138;
    fixture.game->sim_tick = 1;
    fixture.script.marks = 0x40;
    fixture.store.orders = fixture.orders;
    fixture.store.in_use = fixture.in_use;
    fixture.store.capacity = 4;
    fixture.env.game = fixture.game.get();
    fixture.env.units = fixture.units;
    fixture.env.unit_count = 4;
    fixture.env.orders = &fixture.store;
    fixture.env.hooks.context = &fixture;
    fixture.env.hooks.kind_for_name = kind_for_name;
    fixture.env.hooks.script_at = script_at;
    fixture.env.hooks.player_from_ref = player_from_ref;
}

std::filesystem::path package_at(const TempTree& tree, const char* name, const char* script) {
    const auto folder = tree.path / name;
    write_file(folder / "oabrain.yaml", manifest_text());
    write_file(folder / "brain.lua", script);
    write_file(folder / ".oa-origin.yaml", "origin\n");
    return folder;
}

std::unique_ptr<app::BrainMatch, app::BrainMatchDelete>
open_of(const app::BrainMatchSources& sources, std::string& error, std::string& report) {
    Silence quiet;
    std::ostringstream out;
    auto match = app::open_brain_match(sources, out, error);
    report = out.str();
    return match;
}

void monarch_match(const TempTree& tree) {
    const auto folder = package_at(tree, "patrol", play_script());
    Fixture fixture;
    prepare(fixture);
    auto defs = std::make_unique<oa::kingdoms::KingdomsUnitDef[]>(3);
    put_text(defs[0].unitname, 0x20, "PEASANT");
    put_text(defs[1].unitname, 0x20, "ARAKING");
    put_text(defs[1].name, 0x20, "Other");
    fixture.game->side_count = 2;
    fixture.game->unit_defs = 100;
    put_text(fixture.game->sides[0].commander, OA_KINGDOMS_SIDE_TEXT_BYTES, "araking");
    put_text(fixture.game->sides[1].commander, OA_KINGDOMS_SIDE_TEXT_BYTES, "tarnecro");

    oa::kingdoms::KingdomsPlayerInfo info[2]{};
    info[0].side = 0;
    info[1].side = 1;
    fixture.game->players[0].player_info = 1;
    fixture.game->players[0].occupied = 1;
    fixture.game->players[0].status = 1;
    fixture.game->players[1].player_info = 2;
    fixture.game->players[1].occupied = 1;

    oa::kingdoms::KingdomsPlayerPool pool{};
    pool.level = 42;
    fixture.game->players[0].float_object = 1;

    fixture.units[0].flags = OA_KINGDOMS_UNIT_ALIVE;
    fixture.units[0].seat = 1;
    fixture.units[0].seat_byte = 0;
    fixture.units[0].type_index = 0;
    fixture.units[0].def = 1;
    fixture.units[0].health = 89;
    fixture.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    fixture.units[1].seat = 1;
    fixture.units[1].seat_byte = 0;
    fixture.units[1].type_index = 0;
    fixture.units[1].def = 100;
    fixture.units[2].seat = 1;
    fixture.units[2].seat_byte = 0;
    fixture.units[2].type_index = 0;
    fixture.units[2].def = 1;
    fixture.units[3].flags = OA_KINGDOMS_UNIT_ALIVE;
    fixture.units[3].seat = 2;
    fixture.units[3].seat_byte = 1;
    fixture.units[3].type_index = 2;

    const std::string spec = folder.string() + ",builtin";
    app::BrainMatchSources sources;
    sources.game = fixture.game.get();
    sources.units = fixture.units;
    sources.unit_count = 4;
    sources.defs = defs.get();
    sources.def_count = 3;
    sources.pools = &pool;
    sources.pool_count = 1;
    sources.queue = &fixture.env;
    sources.info = info;
    sources.info_count = 2;
    sources.ticks = 100;
    sources.map_name = "Alkhest Quadrille";
    sources.brain_match = spec;
    std::string error;
    std::string report;
    auto match = open_of(sources, error, report);
    OA_CHECK(match != nullptr);
    OA_CHECK(error.empty());
    if (match == nullptr)
        return;
    app::brain_match_play(match.get(), 0);
    app::brain_match_note(match.get(), 1);
    OA_CHECK(app::brain_match_ended(match.get()));
    std::ostringstream out;
    app::write_brain_match_report(match.get(), out);
    const std::string text = out.str();
    OA_CHECK(text.find("seat 1 kingdoms-patrol 1.0 level patrol side 0") != std::string::npos);
    OA_CHECK(text.find("winner seat 1") != std::string::npos);
    OA_CHECK(text.find("last-standing") != std::string::npos);
    OA_CHECK(text.find("metal 42") != std::string::npos);
    OA_CHECK(text.find("status playing") != std::string::npos);
    const auto* order =
        oa::kingdoms::sim::orders::order_from_slot(fixture.env, fixture.units[0].node_list);
    OA_CHECK(order != nullptr && order->kind == 1);
}

void folder_name_is_the_last_piece(const TempTree& tree) {
    const auto folder = tree.path / "patrolbrain";
    std::filesystem::create_directories(folder);
    const std::string spec = folder.string() + ",builtin";
    app::BrainMatchSources sources;
    sources.brain_match = spec;
    std::string error;
    std::string report;
    auto match = open_of(sources, error, report);
    OA_CHECK(match == nullptr);
    OA_CHECK(report.find("seat 1 patrolbrain was not seated") != std::string::npos);
}

void a_file_is_not_a_brain_folder(const TempTree& tree) {
    const auto file = tree.path / "not-a-dir";
    write_file(file, "text\n");
    const std::string spec = file.string() + ",builtin";
    app::BrainMatchSources sources;
    sources.brain_match = spec;
    std::string error;
    std::string report;
    auto match = open_of(sources, error, report);
    OA_CHECK(match == nullptr);
    OA_CHECK(error == "the brain folder could not be read");
}

void a_matching_network_that_is_not_a_network(const TempTree& tree) {
    const auto folder = tree.path / "nets-brain";
    const std::string bytes = "not-a-network";
    const auto digest = oa::base::sha256::digest_of(
        std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size())
    );
    const auto hex = oa::base::sha256::to_hex(digest);
    const std::string hex_text(hex.data(), hex.size());
    const std::string yaml = std::string(manifest_text()) +
                             "networks:\n  - id: scout\n    file: nets/scout.oann\n    sha256: \"" +
                             hex_text + "\"\n";
    write_file(folder / "oabrain.yaml", yaml);
    write_file(folder / "brain.lua", boom_script());
    write_file(folder / "nets" / "scout.oann", bytes);
    const std::string spec = folder.string() + ",builtin";
    app::BrainMatchSources sources;
    sources.brain_match = spec;
    std::string error;
    std::string report;
    auto match = open_of(sources, error, report);
    OA_CHECK(match == nullptr);
    OA_CHECK(error.find("does not match") == std::string::npos);
}

/// Seats the brain in a folder against the built-in player.
///
/// @param folder the package folder
/// @param[out] seated true when the match opened
/// @return the sentence the match was refused with, or nothing
std::string refusal_of(const std::filesystem::path& folder, bool& seated) {
    const std::string spec = folder.string() + ",builtin";
    app::BrainMatchSources sources;
    sources.ticks = 10;
    sources.brain_match = spec;
    std::string error;
    std::string report;
    seated = open_of(sources, error, report) != nullptr;
    return error;
}

/// Makes a symbolic link, where the system allows one.
///
/// @param target what the link names
/// @param link the link's path
/// @param folder true when the target is a folder
/// @return true when the link is there
bool linked(const std::filesystem::path& target, const std::filesystem::path& link, bool folder) {
    std::error_code code;
    if (folder)
        std::filesystem::create_directory_symlink(target, link, code);
    else
        std::filesystem::create_symlink(target, link, code);
    std::error_code status;
    if (!code && std::filesystem::is_symlink(link, status))
        return true;
    std::cerr << "brain play: skipped a symbolic link case\n";
    return false;
}

void a_link_in_the_package_is_refused(const TempTree& tree) {
    const auto folder = package_at(tree, "holds-a-link", boom_script());
    if (!linked(folder / "brain.lua", folder / "linked.lua", false))
        return;
    bool seated = true;
    OA_CHECK(refusal_of(folder, seated) == "a brain package cannot hold a symbolic link");
    OA_CHECK(!seated);
}

void a_linked_folder_is_refused(const TempTree& tree) {
    const auto folder = package_at(tree, "link-target", boom_script());
    const auto link = tree.path / "linked-folder";
    if (!linked(folder, link, true))
        return;
    bool seated = true;
    OA_CHECK(refusal_of(link, seated) == "the brain folder could not be read");
    OA_CHECK(!seated);
}

void a_package_over_the_size_guard_is_refused(const TempTree& tree) {
    const auto folder = package_at(tree, "too-large", boom_script());
    write_file(folder / "data" / "plans.csv", "plan\n");
    std::filesystem::resize_file(folder / "data" / "plans.csv", (uintmax_t{128} << 20) + 1);
    bool seated = true;
    OA_CHECK(refusal_of(folder, seated) == "the brain package is larger than 128 MiB");
    OA_CHECK(!seated);
}

void a_network_is_held_to_its_file(const TempTree& tree) {
    const auto folder = tree.path / "changed-network";
    const std::string yaml = std::string(manifest_text()) +
                             "networks:\n  - id: scout\n    file: nets/scout.oann\n    sha256: \"" +
                             std::string(64, '0') + "\"\n";
    write_file(folder / "oabrain.yaml", yaml);
    write_file(folder / "brain.lua", boom_script());
    bool seated = true;
    OA_CHECK(refusal_of(folder, seated) == "nets/scout.oann is not among the package files");
    OA_CHECK(!seated);
    write_file(folder / "nets" / "scout.oann", "scout");
    seated = true;
    OA_CHECK(
        refusal_of(folder, seated) == "nets/scout.oann does not match its sha256 in oabrain.yaml"
    );
    OA_CHECK(!seated);
}

/// Writes what the installer keeps after an update: the version it replaced,
/// with that version's own origin record, in a backup folder at the top. It
/// holds a file no brain may hold, a file over the size guard and, where the
/// system makes one, a link, so any of them read would refuse the brain.
void plant_backup(const std::filesystem::path& folder, const char* backup) {
    const auto kept = folder / backup;
    std::string older = manifest_text();
    const std::string version = "version: \"1.0\"";
    older.replace(older.find(version), version.size(), "version: \"0.9\"");
    write_file(kept / "oabrain.yaml", older);
    write_file(kept / "brain.lua", "error(\"the older version\")\n");
    write_file(kept / "data" / "plans.csv", "plan\n");
    std::filesystem::resize_file(kept / "data" / "plans.csv", (uintmax_t{128} << 20) + 1);
    write_file(kept / "notes.txt", "not a file a brain may hold\n");
    write_file(kept / ".oa-origin.yaml", "origin: older\n");
    std::error_code link_error;
    std::filesystem::create_symlink(kept / "brain.lua", kept / "linked.lua", link_error);
}

// A brain the Library updated seats as its new version. The `.backup` and the
// origin record at the top are passed over in any case, whatever they hold.
void an_updated_brain_is_seated_past_its_backup(const TempTree& tree) {
    int index = 0;
    for (const char* backup : {".backup", ".Backup", ".BACKUP"}) {
        const std::string name = "updated-" + std::to_string(++index);
        const auto folder = package_at(tree, name.c_str(), boom_script());
        std::filesystem::remove(folder / ".oa-origin.yaml");
        write_file(folder / ".OA-Origin.yaml", "origin: kept\n");
        plant_backup(folder, backup);
        const std::string spec = folder.string() + ",builtin";
        app::BrainMatchSources sources;
        sources.ticks = 10;
        sources.brain_match = spec;
        std::string error;
        std::string report;
        const auto match = open_of(sources, error, report);
        OA_CHECK(match != nullptr);
        OA_CHECK(error.empty());
        if (match == nullptr) {
            std::cerr << backup << ": " << error << '\n';
            continue;
        }
        std::ostringstream out;
        app::write_brain_match_report(match.get(), out);
        OA_CHECK(out.str().find("seat 1 kingdoms-patrol 1.0 level patrol") != std::string::npos);
    }
}

// Only the top's two entries are the installer's. The same names deeper in
// the folder, and any other stray file, still refuse the brain.
void the_installers_names_below_the_top_are_refused(const TempTree& tree) {
    int index = 0;
    for (const char* stray :
         {"lua/.backup/old.lua", "data/.oa-origin.yaml", ".backups/brain.lua", "notes.txt"}) {
        const std::string name = "stray-" + std::to_string(++index);
        const auto folder = package_at(tree, name.c_str(), boom_script());
        plant_backup(folder, ".backup");
        write_file(folder / stray, "return {}\n");
        bool seated = true;
        OA_CHECK(
            refusal_of(folder, seated) == std::string(stray) + " is not a file a brain may hold"
        );
        OA_CHECK(!seated);
    }
}

void a_stopped_brain_names_tick_zero(const TempTree& tree) {
    const auto folder = package_at(tree, "boom", boom_script());
    oa::kingdoms::KingdomsPlayerPool pool{};
    const std::string spec = folder.string() + ",builtin";
    app::BrainMatchSources sources;
    sources.pools = &pool;
    sources.pool_count = 0;
    sources.ticks = 100;
    sources.brain_match = spec;
    std::string error;
    std::string report;
    auto match = open_of(sources, error, report);
    OA_CHECK(match != nullptr);
    if (match == nullptr)
        return;
    app::brain_match_play(match.get(), 0);
    std::ostringstream out;
    app::write_brain_match_report(match.get(), out);
    const std::string text = out.str();
    OA_CHECK(text.find("stopped-at 0") != std::string::npos);
    OA_CHECK(text.find("boom") != std::string::npos);
}

/// One brain on seat 1 with a bank of the test's, and a clock to play it by.
struct BankedMatch {
    std::unique_ptr<oa::kingdoms::KingdomsGame> game{
        std::make_unique<oa::kingdoms::KingdomsGame>()
    };
    std::unique_ptr<app::BrainMatch, app::BrainMatchDelete> match{};

    BankedMatch(const std::filesystem::path& folder, const oa::data::script_host::Bank& bank) {
        game->side_count = 2;
        const std::string spec = folder.string() + ",builtin";
        app::BrainMatchSources sources;
        sources.game = game.get();
        sources.ticks = 1000;
        sources.brain_match = spec;
        sources.bank = &bank;
        std::string error;
        std::string report;
        match = open_of(sources, error, report);
        OA_CHECK(match != nullptr);
    }

    void play(int turns) {
        for (int turn = 0; turn < turns; ++turn) {
            ++game->sim_tick;
            app::brain_match_play(match.get(), 0);
        }
    }

    [[nodiscard]] bool playing() const { return app::brain_match_playing(match.get(), 0); }

    [[nodiscard]] std::string report() const {
        std::ostringstream out;
        app::write_brain_match_report(match.get(), out);
        return out.str();
    }

    /// The instructions the report gives seat 1.
    [[nodiscard]] uint64_t instructions() const {
        const std::string text = report();
        const std::string word = " instructions ";
        const std::size_t at = text.find(word);
        OA_CHECK(at != std::string::npos);
        return at == std::string::npos ? 0 : std::stoull(text.substr(at + word.size()));
    }
};

// Every turn loops. The first spends the bank and ten ticks' allowance past
// it, each later one ten ticks' allowance, until a hundred are owed. The turns
// then rest until ninety are, and one more is cut short. The brain keeps its
// seat throughout.
void a_loop_past_the_bank_is_cut_short_and_rests(const TempTree& tree) {
    // A small bank keeps each cut quick; the clock stays out of it.
    oa::data::script_host::Bank bank;
    bank.per_tick = 200'000;
    bank.call_time_limit = std::chrono::milliseconds(60'000);
    BankedMatch battle(package_at(tree, "loops", endless_script()), bank);
    if (battle.match == nullptr)
        return;
    const uint64_t opened = battle.instructions();
    battle.play(1);
    OA_CHECK(battle.playing());
    const uint64_t first = battle.instructions() - opened;
    OA_CHECK(first >= 8'000'000 && first < 8'010'000);

    // 2,000,000 owed, then 1,800,000 more a turn: the eleventh cut reaches
    // 20,000,000 and the twelfth turn rests.
    battle.play(10);
    const uint64_t eleven = battle.instructions() - opened;
    OA_CHECK(eleven >= 28'000'000 && eleven < 28'100'000);
    battle.play(9);
    OA_CHECK(battle.instructions() - opened == eleven);
    OA_CHECK(battle.playing());

    // The tenth refill brings it to about 18,000,000: the turn of that
    // refill, or the next, is made.
    battle.play(2);
    const uint64_t resumed = battle.instructions() - opened;
    OA_CHECK(resumed >= eleven + 2'000'000 && resumed < eleven + 2'010'000);
    battle.play(40);
    OA_CHECK(battle.playing());
    OA_CHECK(battle.report().find("status playing") != std::string::npos);
}

// The first turn runs for ten times its 5 milliseconds and is cut short. The
// brain plays every later turn, with its values as the cut left them.
void a_slow_turn_is_cut_short_and_plays_on(const TempTree& tree) {
    oa::data::script_host::Bank bank;
    bank.per_tick = 50'000'000'000ULL;
    bank.ticks = 1;
    bank.call_time_limit = std::chrono::milliseconds(5);
    BankedMatch battle(package_at(tree, "slow-once", slow_once_script()), bank);
    if (battle.match == nullptr)
        return;
    battle.play(1);
    OA_CHECK(battle.playing());
    battle.play(2);
    OA_CHECK(battle.playing());
    battle.play(1);
    OA_CHECK(!battle.playing());
    const std::string text = battle.report();
    OA_CHECK(text.find("stopped-at 4") != std::string::npos);
    OA_CHECK(text.find("played 1 2 3 4") != std::string::npos);
}

// Turns cut short for the hang limit in a row stop the brain, and its seat
// goes to the original computer player.
void a_hung_brain_stops(const TempTree& tree) {
    oa::data::script_host::Bank bank;
    bank.per_tick = 50'000'000'000ULL;
    bank.ticks = 1;
    bank.call_time_limit = std::chrono::milliseconds(10);
    bank.hang_limit = std::chrono::milliseconds(300);
    BankedMatch battle(package_at(tree, "hangs", endless_script()), bank);
    if (battle.match == nullptr)
        return;
    battle.play(1);
    OA_CHECK(battle.playing());
    battle.play(20);
    OA_CHECK(!battle.playing());
    OA_CHECK(
        battle.report().find("tick ran for 300 milliseconds on this computer without finishing") !=
        std::string::npos
    );
}

void null_units_are_a_draw() {
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    game->side_count = 2;
    app::BrainMatchSources sources;
    sources.game = game.get();
    sources.unit_count = 4;
    sources.ticks = 100;
    sources.brain_match = "builtin,builtin";
    std::string error;
    std::string report;
    auto match = open_of(sources, error, report);
    OA_CHECK(match != nullptr);
    if (match == nullptr)
        return;
    app::brain_match_note(match.get(), 1);
    OA_CHECK(app::brain_match_ended(match.get()));
    std::ostringstream out;
    app::write_brain_match_report(match.get(), out);
    OA_CHECK(out.str().find("reason draw") != std::string::npos);
}

void a_missing_side_record_keeps_the_seat_index() {
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    game->side_count = 2;
    oa::kingdoms::KingdomsPlayerInfo info[1]{};
    info[0].side = 3;
    game->players[0].player_info = 0;
    game->players[1].player_info = 0;
    app::BrainMatchSources sources;
    sources.game = game.get();
    sources.info = info;
    sources.info_count = 1;
    sources.ticks = 10;
    sources.brain_match = "builtin,builtin";
    std::string error;
    std::string report;
    auto match = open_of(sources, error, report);
    OA_CHECK(match != nullptr);
    if (match == nullptr)
        return;
    std::ostringstream out;
    app::write_brain_match_report(match.get(), out);
    const std::string text = out.str();
    OA_CHECK(text.find("seat 1 built-in level hard side 0") != std::string::npos);
    OA_CHECK(text.find("seat 2 built-in level hard side 1") != std::string::npos);
}

void an_empty_queue_refuses_the_move(const TempTree& tree) {
    const auto folder = package_at(tree, "ignore", ignore_script());
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    game->side_count = 1;
    put_text(game->sides[0].commander, OA_KINGDOMS_SIDE_TEXT_BYTES, "araking");
    oa::kingdoms::KingdomsUnit unit{};
    unit.flags = OA_KINGDOMS_UNIT_ALIVE;
    unit.seat = 1;
    unit.seat_byte = 0;
    unit.type_index = 1;
    auto defs = std::make_unique<oa::kingdoms::KingdomsUnitDef[]>(2);
    put_text(defs[1].unitname, 0x20, "ARAKING");
    defs[1].capability_flags = OA_KINGDOMS_CAP_COMMANDER;
    const std::string spec = folder.string() + ",builtin";
    app::BrainMatchSources sources;
    sources.game = game.get();
    sources.units = &unit;
    sources.unit_count = 1;
    sources.defs = defs.get();
    sources.def_count = 2;
    sources.ticks = 10;
    sources.brain_match = spec;
    std::string error;
    std::string report;
    auto match = open_of(sources, error, report);
    OA_CHECK(match != nullptr);
    if (match == nullptr)
        return;
    app::brain_match_play(match.get(), 0);
    std::ostringstream out;
    app::write_brain_match_report(match.get(), out);
    OA_CHECK(out.str().find("status playing") != std::string::npos);
}

void an_unused_room_seat_stays_the_computer(const TempTree& tree) {
    const auto folder = package_at(tree, "room", play_script());
    auto battle = std::make_unique<oa::kingdoms::ui::screens_skirmish::Battle>();
    battle->game.players[0].status = computer_status;
    battle->brains[0] = folder.string();
    app::BrainMatchSources sources;
    sources.battle = battle.get();
    sources.ticks = 10;
    std::string error;
    std::string report;
    auto match = open_of(sources, error, report);
    OA_CHECK(match != nullptr);
    if (match == nullptr)
        return;
    std::ostringstream out;
    app::write_brain_match_report(match.get(), out);
    const std::string text = out.str();
    OA_CHECK(text.find("seat 2 built-in level hard side 1") != std::string::npos);
    OA_CHECK(text.find("status built-in") != std::string::npos);
}

// A match a player starts from the room has no tick budget and no report. It
// says who plays each computer seat, at which level and with which options.
void a_room_choice_plays_without_a_tick_budget(const TempTree& tree) {
    namespace room = oa::kingdoms::ui::screens_skirmish;
    const auto folder = tree.path / "chosen";
    write_file(
        folder / "oabrain.yaml",
        std::string(two_level_manifest()) + "options:\n"
                                            "  hold:\n"
                                            "    type: toggle\n"
                                            "    label: \"Hold\"\n"
                                            "    default: false\n"
    );
    write_file(
        folder / "brain.lua",
        "local hooks = {}\n"
        "function hooks.onTick()\n"
        "  if me.options.hold ~= true then error(\"not held\") end\n"
        "end\n"
        "return hooks\n"
    );
    auto battle = std::make_unique<room::Battle>();
    battle->game.players[0].status = person_status;
    battle->game.players[1].status = computer_status;
    const oa::ui::brain_picker::Choice choice{
        .brain = folder.string(), .level = "second", .options = {{"hold", "true"}}
    };
    // A person's seat takes no choice, however it is asked.
    room::choose_brain(*battle, 0, choice, false);
    app::BrainMatchSources sources;
    sources.battle = battle.get();
    std::string error;
    std::string report;
    OA_CHECK(open_of(sources, error, report) == nullptr);
    OA_CHECK(error.empty() && report.empty());

    room::choose_brain(*battle, 0, choice, true);
    auto match = open_of(sources, error, report);
    OA_CHECK(match != nullptr);
    if (match == nullptr)
        return;
    OA_CHECK(report.find("seat 1") == std::string::npos);
    OA_CHECK(
        report.find("brain match: seat 2 kingdoms-patrol 1.0 level second side 1\n") !=
        std::string::npos
    );
    OA_CHECK(report.find("brain match: seat 2 option hold true\n") != std::string::npos);

    std::string said;
    {
        Silence silence;
        app::brain_match_play(match.get(), 1);
        app::brain_match_play(match.get(), 1);
        said = silence.sink.str();
    }
    OA_CHECK(said == "brain match: seat 2 playing\n");
    // The script stops the seat when it does not get the option.
    OA_CHECK(app::brain_match_playing(match.get(), 1));
    // Neither monarch is alive here, which would end a match with a budget.
    app::brain_match_note(match.get(), 1);
    OA_CHECK(!app::brain_match_ended(match.get()));
}

void builtin_levels_are_printed() {
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    game->side_count = 2;
    app::BrainMatchSources sources;
    sources.game = game.get();
    sources.ticks = 10;
    sources.brain_match = "builtin,builtin";
    sources.brain_levels = "easy,medium";
    std::string error;
    std::string report;
    auto match = open_of(sources, error, report);
    OA_CHECK(match != nullptr);
    OA_CHECK(error.empty());
    if (match == nullptr)
        return;
    std::ostringstream out;
    app::write_brain_match_report(match.get(), out);
    const std::string text = out.str();
    OA_CHECK(text.find("seat 1 built-in level easy side 0") != std::string::npos);
    OA_CHECK(text.find("seat 2 built-in level medium side 1") != std::string::npos);
}

void a_built_in_level_must_be_named() {
    app::BrainMatchSources sources;
    sources.ticks = 10;
    sources.brain_match = "builtin,builtin";
    sources.brain_levels = "silly,hard";
    std::string error;
    std::string report;
    auto match = open_of(sources, error, report);
    OA_CHECK(match == nullptr);
    OA_CHECK(error.find("easy, medium or hard") != std::string::npos);
}

std::filesystem::path two_level_package(const TempTree& tree, const char* name) {
    const auto folder = tree.path / name;
    write_file(folder / "oabrain.yaml", two_level_manifest());
    write_file(folder / "brain.lua", boom_script());
    return folder;
}

void a_named_level_is_the_one_asked(const TempTree& tree) {
    const auto folder = two_level_package(tree, "second-level");
    const std::string spec = folder.string() + ",builtin";
    app::BrainMatchSources sources;
    sources.ticks = 10;
    sources.brain_match = spec;
    sources.brain_levels = "second,hard";
    std::string error;
    std::string report;
    auto match = open_of(sources, error, report);
    OA_CHECK(match != nullptr);
    OA_CHECK(error.empty());
    if (match == nullptr)
        return;
    std::ostringstream out;
    app::write_brain_match_report(match.get(), out);
    const std::string text = out.str();
    OA_CHECK(text.find("seat 1 kingdoms-patrol 1.0 level second side 0") != std::string::npos);
    OA_CHECK(text.find("seat 2 built-in level hard side 1") != std::string::npos);
}

// The script says the difficulty it was seated at. This game has no names of
// its own for the difficulties: a level plays at the word its manifest writes.
void a_level_plays_at_its_manifest_difficulty(const TempTree& tree) {
    const auto folder = tree.path / "says-difficulty";
    write_file(folder / "oabrain.yaml", two_level_manifest());
    write_file(
        folder / "brain.lua",
        "local hooks = {}\n"
        "function hooks.onTick()\n"
        "  error(\"plays at \" .. me.difficulty)\n"
        "end\n"
        "return hooks\n"
    );
    const std::string spec = folder.string() + "," + folder.string();
    app::BrainMatchSources sources;
    sources.ticks = 10;
    sources.brain_match = spec;
    sources.brain_levels = "patrol,second";
    std::string error;
    std::string report;
    auto match = open_of(sources, error, report);
    OA_CHECK(match != nullptr);
    if (match == nullptr)
        return;
    app::brain_match_play(match.get(), 0);
    app::brain_match_play(match.get(), 1);
    std::ostringstream out;
    app::write_brain_match_report(match.get(), out);
    const std::string text = out.str();
    const std::size_t first = text.find("plays at hard");
    const std::size_t second = text.find("plays at easy");
    OA_CHECK(first != std::string::npos);
    OA_CHECK(second != std::string::npos);
    OA_CHECK(first < second);
}

void a_missing_level_unseats(const TempTree& tree) {
    const auto folder = two_level_package(tree, "missing-level");
    const std::string spec = folder.string() + ",builtin";
    app::BrainMatchSources sources;
    sources.ticks = 10;
    sources.brain_match = spec;
    sources.brain_levels = "missing,hard";
    std::string error;
    std::string report;
    auto match = open_of(sources, error, report);
    OA_CHECK(match == nullptr);
    OA_CHECK(error.find("unknown level missing") != std::string::npos);
}

void a_brain_builds_the_named_type(const TempTree& tree) {
    const auto folder = package_at(tree, "builder", build_script());
    Fixture fixture;
    prepare(fixture);
    auto defs = std::make_unique<oa::kingdoms::KingdomsUnitDef[]>(3);
    defs[0].max_damage = 400;
    // The builder's menu holds WALL, by id.
    const uint16_t menu[1]{5};
    defs[0].build_list_b = 1;
    defs[0].build_list_a = 1;
    put_text(defs[2].unitname, 0x20, "WALL");
    defs[2].id = 5;
    fixture.game->unit_defs = 80;
    fixture.game->side_count = 1;
    fixture.game->players[0].occupied = 1;
    fixture.game->players[0].status = 1;
    fixture.units[0].flags = OA_KINGDOMS_UNIT_ALIVE;
    fixture.units[0].seat = 1;
    fixture.units[0].seat_byte = 0;
    fixture.units[0].type_index = 0;
    fixture.units[0].def = 80;
    fixture.units[0].health = 89;
    const std::string spec = folder.string() + ",builtin";
    app::BrainMatchSources sources;
    sources.game = fixture.game.get();
    sources.units = fixture.units;
    sources.unit_count = 4;
    sources.defs = defs.get();
    sources.def_count = 3;
    sources.queue = &fixture.env;
    sources.products = menu;
    sources.ticks = 10;
    sources.brain_match = spec;
    std::string error;
    std::string report;
    auto match = open_of(sources, error, report);
    OA_CHECK(match != nullptr);
    OA_CHECK(error.empty());
    if (match == nullptr)
        return;
    app::brain_match_play(match.get(), 0);
    std::ostringstream out;
    app::write_brain_match_report(match.get(), out);
    OA_CHECK(out.str().find("status playing") != std::string::npos);
    const auto* order =
        oa::kingdoms::sim::orders::order_from_slot(fixture.env, fixture.units[0].node_list);
    OA_CHECK(order != nullptr && order->kind == 6 && order->count == 5 && order->extra == 1);
}

// Kingdoms has no stockpile order: the brain is told no and plays on.
void a_stockpile_is_refused(const TempTree& tree) {
    const auto folder = package_at(tree, "stockpiler", stockpile_script());
    Fixture fixture;
    prepare(fixture);
    auto defs = std::make_unique<oa::kingdoms::KingdomsUnitDef[]>(1);
    fixture.game->unit_defs = 80;
    fixture.game->side_count = 1;
    fixture.game->players[0].occupied = 1;
    fixture.game->players[0].status = 1;
    fixture.units[0].flags = OA_KINGDOMS_UNIT_ALIVE;
    fixture.units[0].seat = 1;
    fixture.units[0].seat_byte = 0;
    fixture.units[0].type_index = 0;
    fixture.units[0].def = 80;
    fixture.units[0].health = 89;
    const std::string spec = folder.string() + ",builtin";
    app::BrainMatchSources sources;
    sources.game = fixture.game.get();
    sources.units = fixture.units;
    sources.unit_count = 4;
    sources.defs = defs.get();
    sources.def_count = 1;
    sources.queue = &fixture.env;
    sources.ticks = 10;
    sources.brain_match = spec;
    std::string error;
    std::string report;
    auto match = open_of(sources, error, report);
    OA_CHECK(match != nullptr);
    OA_CHECK(error.empty());
    if (match == nullptr)
        return;
    app::brain_match_play(match.get(), 0);
    std::ostringstream out;
    app::write_brain_match_report(match.get(), out);
    OA_CHECK(out.str().find("status playing") != std::string::npos);
    OA_CHECK(out.str().find("stockpiled") == std::string::npos);
    OA_CHECK(
        oa::kingdoms::sim::orders::order_from_slot(fixture.env, fixture.units[0].node_list) ==
        nullptr
    );
}

void null_calls_do_nothing() {
    OA_CHECK(app::BrainMatchSources{}.seed == 1);
    OA_CHECK(!app::brain_match_playing(nullptr, 0));
    OA_CHECK(!app::brain_match_ended(nullptr));
    app::brain_match_note(nullptr, 1);
    app::brain_match_play(nullptr, 0);
    std::ostringstream out;
    app::write_brain_match_report(nullptr, out);
    OA_CHECK(out.str().empty());
}

} // namespace

int main() {
    TempTree tree{
        std::filesystem::temp_directory_path() /
        ("k118-brain-" + std::to_string(std::mt19937{std::random_device{}()}()))
    };
    null_calls_do_nothing();
    folder_name_is_the_last_piece(tree);
    a_file_is_not_a_brain_folder(tree);
    a_matching_network_that_is_not_a_network(tree);
    a_link_in_the_package_is_refused(tree);
    a_linked_folder_is_refused(tree);
    a_package_over_the_size_guard_is_refused(tree);
    a_network_is_held_to_its_file(tree);
    an_updated_brain_is_seated_past_its_backup(tree);
    the_installers_names_below_the_top_are_refused(tree);
    a_missing_side_record_keeps_the_seat_index();
    null_units_are_a_draw();
    a_stopped_brain_names_tick_zero(tree);
    a_loop_past_the_bank_is_cut_short_and_rests(tree);
    a_slow_turn_is_cut_short_and_plays_on(tree);
    a_hung_brain_stops(tree);
    an_empty_queue_refuses_the_move(tree);
    an_unused_room_seat_stays_the_computer(tree);
    a_room_choice_plays_without_a_tick_budget(tree);
    builtin_levels_are_printed();
    a_built_in_level_must_be_named();
    a_named_level_is_the_one_asked(tree);
    a_level_plays_at_its_manifest_difficulty(tree);
    a_missing_level_unseats(tree);
    a_brain_builds_the_named_type(tree);
    a_stockpile_is_refused(tree);
    monarch_match(tree);
    return oa::test::check_exit_status();
}
