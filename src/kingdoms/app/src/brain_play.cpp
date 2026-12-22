// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seats Kingdoms brains through the shared host. Mana, the order queue, the
// sides and the monarchs are the calls this match supplies.
#include "oa/kingdoms/app/brain_play.hpp"
#include "oa/kingdoms/app/brain_publish.hpp"

#include "oa/kingdoms/app/brain_order.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/sim/brains.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/ui/screens_skirmish/room.hpp"

#include "oa/app/brain_match.hpp"
#include "oa/base/sha256.hpp"
#include "oa/base/text.hpp"
#include "oa/data/brain_library/library.hpp"
#include "oa/formats/oabrain/manifest.hpp"
#include "oa/formats/oamod.hpp"
#include "oa/formats/oamut/manifest.hpp"
#include "oa/platform/files.hpp"
#include "oa/sim/brains/seat.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {
namespace {

constexpr std::size_t kPackageBytes = std::size_t{128} << 20;

struct HeldSeat {
    bool used{false};
    bool builtin{false};
    bool stopped{false};
    uint32_t stopped_tick{};
    std::string stop_reason{};
    std::string id{};
    std::string version{};
    std::string level{};
    /// 0 easy, 1 medium, 2 hard. The report's built-in word is read from this.
    /// The original computer player has one profile and does not read it.
    int builtin_difficulty{2};
    int side{};
    std::string commander{};
    uint64_t instructions{};
    oa::sim::brains::ToolSeat tool{};
};

struct LoadedFile {
    std::string path{};
    std::vector<uint8_t> bytes{};
};

struct OptionStore {
    std::string id{};
    std::string text{};
    oa::sim::brains::OptionValue value{};
};

} // namespace

struct BrainMatch {
    KingdomsGame* game{};
    KingdomsUnit* units{};
    int unit_count{};
    const KingdomsUnitDef* defs{};
    int def_count{};
    KingdomsPlayerPool* pools{};
    int pool_count{};
    sim::orders::OrderQueueEnv* queue{};
    sim::orders::OrderPieceEnv* pieces{};
    std::span<const uint16_t> products{};
    const KingdomsPlayerInfo* info{};
    int info_count{};
    uint32_t seed{1};
    uint64_t ticks{};
    std::string map_name{};
    std::array<HeldSeat, OA_KINGDOMS_PLAYER_COUNT> seats{};
    uint8_t issuing{255};
    bool ended{false};
    uint32_t end_tick{};
    uint8_t winner{255};
    oa::app::BrainMatchEnd reason{oa::app::BrainMatchEnd::going};
    std::vector<std::string> listed_names{};
    std::string read_name{};
    std::vector<uint16_t> menu_runs{};
    std::vector<oa::data::unit_definitions::UnitDefinition> definitions{};
    std::array<std::vector<uint16_t>, OA_KINGDOMS_PLAYER_COUNT> seen_slots{};
    std::array<oa::sim::detection::Sightings, OA_KINGDOMS_PLAYER_COUNT> sightings{};
    bool (*sees_unit)(void* context, uint8_t viewer, uint16_t slot){};
    void* sees_context{};
    int32_t map_cells_x{};
    int32_t map_cells_z{};
    int32_t map_world_x{};
    int32_t map_world_z{};
    const KingdomsWeapon* weapons{};
    int weapon_count{};
};

namespace {

std::string packed_text(const char* text, int bytes) {
    std::string out;
    if (text == nullptr || bytes <= 0)
        return out;
    out.reserve(static_cast<std::size_t>(bytes));
    for (int index = 0; index < bytes && text[index] != '\0'; ++index)
        out.push_back(text[index]);
    return out;
}

std::string folder_id(std::string_view spec) {
    std::size_t start = 0;
    for (std::size_t index = 0; index < spec.size(); ++index) {
        if (spec[index] == '/' || spec[index] == '\\')
            start = index + 1;
    }
    if (start >= spec.size())
        return {};
    return std::string(spec.substr(start));
}

std::string printed_id(std::string_view spec) {
    if (oa::app::brain_match_folder(spec)) {
        const std::string id = folder_id(spec);
        return id.empty() ? std::string("brain") : id;
    }
    if (!spec.empty())
        return std::string(spec);
    return "brain";
}

const char* order_command(const char* name, bool flag) {
    if (name == nullptr)
        return nullptr;
    if (std::strcmp(name, "move") == 0)
        return "Move_Ground";
    if (std::strcmp(name, "patrol") == 0)
        return "Patrol";
    if (std::strcmp(name, "attack") == 0)
        return "Attack_Chase";
    if (std::strcmp(name, "attack_ground") == 0)
        return "Attack_NoMove";
    if (std::strcmp(name, "attack_point") == 0)
        return "Attack_NoMove";
    if (std::strcmp(name, "dgun") == 0)
        return "AttackSpecial";
    if (std::strcmp(name, "guard") == 0)
        return "Follow_Ground";
    if (std::strcmp(name, "stop") == 0)
        return "Stop";
    if (std::strcmp(name, "load") == 0)
        return "Ground_Pickup";
    if (std::strcmp(name, "unload") == 0)
        return "Ground_Unload";
    if (std::strcmp(name, "reclaim") == 0)
        return "Reclaim";
    if (std::strcmp(name, "repair") == 0)
        return "RepairUnit";
    if (std::strcmp(name, "help") == 0)
        return "HelpBuild";
    if (std::strcmp(name, "cloak") == 0)
        return flag ? "Cloak_On" : "Cloak_Off";
    if (std::strcmp(name, "activate") == 0)
        return flag ? "Activate" : "Deactivate";
    if (std::strcmp(name, "stance") == 0)
        return "Standing_UnitOrder";
    if (std::strcmp(name, "move_order") == 0)
        return "Standing_MoveOrder";
    if (std::strcmp(name, "fire_order") == 0)
        return "Standing_FireOrder";
    if (std::strcmp(name, "build") == 0)
        return "MobileBuild";
    if (std::strcmp(name, "queue") == 0)
        return "BuildingBuild";
    if (std::strcmp(name, "requeue") == 0)
        return "BuildingBuild";
    if (std::strcmp(name, "self_destruct") == 0)
        return "SelfDestruct";
    if (std::strcmp(name, "spell") == 0)
        return "AttackSpecial";
    return name;
}

int side_of(const BrainMatch& match, int player) {
    if (match.game == nullptr || player < 0 || player >= OA_KINGDOMS_PLAYER_COUNT)
        return player;
    const KingdomsPlayer seat = match.game->players[player];
    const oa_ref32 ref = seat.player_info;
    if (match.info == nullptr || ref == 0 || ref > static_cast<oa_ref32>(match.info_count))
        return player;
    const KingdomsPlayerInfo info = match.info[ref - 1];
    return info.side;
}

void remember_side(BrainMatch& match, int player) {
    HeldSeat& held = match.seats[static_cast<std::size_t>(player)];
    held.side = side_of(match, player);
    held.commander.clear();
    if (match.game == nullptr || held.side < 0 || held.side >= match.game->side_count)
        return;
    if (held.side >= OA_KINGDOMS_SIDE_SLOT_COUNT)
        return;
    const KingdomsSide side = match.game->sides[held.side];
    held.commander = packed_text(side.commander, OA_KINGDOMS_SIDE_TEXT_BYTES);
}

int type_index_of(const BrainMatch& match, const KingdomsUnit& unit) {
    if (match.defs == nullptr || match.def_count <= 0)
        return -1;
    // A live unit's type index is the definition. Zero is the unused slot.
    if (unit.type_index != 0 && unit.type_index < match.def_count)
        return unit.type_index;
    const oa_ref32 ref = unit.def;
    if (ref != 0 && ref < static_cast<oa_ref32>(match.def_count))
        return static_cast<int>(ref);
    const oa_ref32 base = match.game != nullptr ? match.game->unit_defs : 0;
    const oa_ref32 width = static_cast<oa_ref32>(sizeof(KingdomsUnitDef));
    if (base != 0 && ref >= base && width != 0 && (ref - base) % width == 0) {
        const oa_ref32 index = (ref - base) / width;
        if (index < static_cast<oa_ref32>(match.def_count))
            return static_cast<int>(index);
    }
    return -1;
}

bool monarch_of(const BrainMatch& match, const KingdomsUnit& unit) {
    const int index = type_index_of(match, unit);
    if (index < 0)
        return false;
    const KingdomsUnitDef def = match.defs[index];
    if ((def.capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0)
        return true;
    if (unit.seat_byte >= OA_KINGDOMS_PLAYER_COUNT)
        return false;
    const std::string& commander = match.seats[unit.seat_byte].commander;
    if (commander.empty())
        return false;
    const std::string unit_name = packed_text(def.unitname, 0x20);
    const std::string shown = packed_text(def.name, 0x20);
    return oa::base::text::iequals(unit_name, commander) ||
           oa::base::text::iequals(shown, commander);
}

int prepare_types(BrainMatch& match) {
    return publish_types(
        match.definitions,
        match.menu_runs,
        match.defs,
        match.weapons,
        match.products,
        match.def_count,
        match.weapon_count
    );
}

const oa::sim::detection::Sightings* sightings_of(void* context, uint8_t player) {
    return publish_sightings(static_cast<BrainMatch*>(context), player);
}

std::string type_name_of(const BrainMatch& match, const KingdomsUnit& unit) {
    const int index = type_index_of(match, unit);
    if (index < 0)
        return {};
    const KingdomsUnitDef def = match.defs[index];
    const char* text = def.unitname[0] != '\0' ? def.unitname : def.name;
    return packed_text(text, 0x20);
}

void fill_row(
    const BrainMatch& match, int slot, const KingdomsUnit& unit, oa::sim::brains::ListedUnit& row
) {
    row = {};
    row.slot = static_cast<uint16_t>(slot);
    row.x = unit.pos_x;
    row.y = unit.pos_y;
    row.z = unit.pos_z;
    row.health = unit.health;
    row.max_health = unit.health;
    row.owner = unit.seat_byte;
    row.alive = (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0;
    row.monarch = monarch_of(match, unit);
    const int index = type_index_of(match, unit);
    if (index >= 0) {
        row.type_index = static_cast<uint16_t>(index);
        const KingdomsUnitDef def = match.defs[index];
        const uint32_t damage = def.max_damage;
        row.max_health =
            damage > static_cast<uint32_t>(INT32_MAX) ? INT32_MAX : static_cast<int32_t>(damage);
    }
}

int32_t
list_units_of(void* context, uint8_t player, oa::sim::brains::ListedUnit* out, int32_t capacity) {
    auto* host = static_cast<oa::sim::ai::ComputerHost*>(context);
    if (host == nullptr || out == nullptr || capacity < 1)
        return 0;
    auto* match = static_cast<BrainMatch*>(host->context);
    if (match == nullptr || match->units == nullptr)
        return 0;
    const int32_t cap =
        capacity > oa::sim::brains::listed_unit_cap ? oa::sim::brains::listed_unit_cap : capacity;
    match->listed_names.clear();
    match->listed_names.reserve(static_cast<std::size_t>(cap));
    int32_t written = 0;
    const int count = match->unit_count < 0 ? 0 : match->unit_count;
    for (int index = 0; index < count && written < cap; ++index) {
        const KingdomsUnit unit = match->units[index];
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || unit.seat_byte != player)
            continue;
        oa::sim::brains::ListedUnit row{};
        fill_row(*match, index, unit, row);
        match->listed_names.push_back(type_name_of(*match, unit));
        row.type_name = match->listed_names.back().c_str();
        out[written] = row;
        ++written;
    }
    return written;
}

bool read_unit_of(void* context, uint16_t slot, oa::sim::brains::ListedUnit* out) {
    auto* host = static_cast<oa::sim::ai::ComputerHost*>(context);
    if (host == nullptr || out == nullptr)
        return false;
    auto* match = static_cast<BrainMatch*>(host->context);
    if (match == nullptr || match->units == nullptr || slot >= match->unit_count)
        return false;
    const KingdomsUnit unit = match->units[slot];
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return false;
    oa::sim::brains::ListedUnit row{};
    fill_row(*match, static_cast<int>(slot), unit, row);
    match->read_name = type_name_of(*match, unit);
    row.type_name = match->read_name.c_str();
    *out = row;
    return true;
}

int32_t resources_of(
    void* context, uint8_t player, oa::sim::brains::ResourceAmount* out, int32_t capacity
) {
    auto* host = static_cast<oa::sim::ai::ComputerHost*>(context);
    if (host == nullptr || out == nullptr || capacity < 1)
        return 0;
    auto* match = static_cast<BrainMatch*>(host->context);
    out[0] = {};
    out[0].name = "Mana";
    if (match == nullptr || match->game == nullptr || player >= OA_KINGDOMS_PLAYER_COUNT)
        return 1;
    const KingdomsPlayer seat = match->game->players[player];
    const oa_ref32 pool_ref = seat.float_object;
    if (match->pools == nullptr || pool_ref == 0 ||
        pool_ref > static_cast<oa_ref32>(match->pool_count))
        return 1;
    const KingdomsPlayerPool pool = match->pools[pool_ref - 1];
    out[0].stored = pool.level;
    out[0].storage = pool.cap;
    out[0].produced = pool.produced;
    out[0].requested = pool.requested;
    out[0].surplus = 0;
    out[0].known = true;
    out[0].spent_known = false;
    return 1;
}

bool play_order_of(void* context, const oa::sim::brains::PlayedOrder* order) {
    auto* host = static_cast<oa::sim::ai::ComputerHost*>(context);
    if (host == nullptr || order == nullptr)
        return false;
    auto* match = static_cast<BrainMatch*>(host->context);
    if (match == nullptr || match->queue == nullptr || match->issuing >= OA_KINGDOMS_PLAYER_COUNT)
        return false;
    const char* command = order_command(order->name, order->flag);
    if (command == nullptr)
        return false;
    BrainOrderRequest request;
    request.command = command;
    request.detail = order->detail;
    request.unit_slot = static_cast<int32_t>(order->slot);
    request.target_slot = order->target;
    request.x = order->x;
    request.y = order->y;
    request.z = order->z;
    request.value = order->number;
    request.type = order->type;
    request.defs = match->defs;
    request.def_count = match->def_count;
    request.products = match->products;
    request.pieces = match->pieces;
    if (request.unit_slot >= 0 && request.unit_slot < match->unit_count &&
        match->units != nullptr) {
        const int builder = type_index_of(*match, match->units[request.unit_slot]);
        if (builder >= 0)
            request.builder = &match->defs[builder];
    }
    request.has_point = order->has_point;
    request.has_target = order->target >= 0;
    return issue_brain_order(
        *match->queue, match->units, match->unit_count, static_cast<int>(match->issuing), request
    );
}

std::string read_one(
    const std::filesystem::path& root,
    const std::filesystem::path& path,
    std::vector<LoadedFile>& files,
    std::size_t& total
) {
    std::error_code code;
    const std::filesystem::path relative = std::filesystem::relative(path, root, code);
    if (code)
        return "the brain folder could not be read";
    const std::string generic = oa::platform::path_to_generic_utf8(relative);
    if (generic.empty() || generic == ".." || generic.rfind("../", 0) == 0 ||
        generic.find("/../") != std::string::npos)
        return "the brain folder could not be read";
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return "the brain folder could not be read";
    in.seekg(0, std::ios::end);
    const auto end = in.tellg();
    if (end < 0)
        return "the brain folder could not be read";
    const auto size = static_cast<std::size_t>(end);
    if (size > kPackageBytes || total > kPackageBytes - size)
        return "the brain package is larger than 128 MiB";
    in.seekg(0, std::ios::beg);
    LoadedFile file;
    file.path = generic;
    file.bytes.resize(size);
    if (size != 0 &&
        !in.read(reinterpret_cast<char*>(file.bytes.data()), static_cast<std::streamsize>(size)))
        return "the brain folder could not be read";
    total += size;
    files.push_back(std::move(file));
    return {};
}

/// Tells whether a name at the top of an installed brain's folder is the
/// installer's own: its origin record `.oa-origin.yaml`, or the `.backup`
/// that keeps the version an update replaced, for Roll back. Both are
/// matched without ASCII case, as the installer matches them.
///
/// @param name the entry's name
/// @return true for one of those two
bool installer_entry(std::string_view name) noexcept {
    return oa::base::text::iequals(name, ".oa-origin.yaml") ||
           oa::base::text::iequals(name, ".backup");
}

/// Reads every regular file under a folder of a brain's package.
///
/// The installer's entries at the package's top (installer_entry) are
/// passed over, whatever they are: nothing in them is walked, read or
/// counted toward the size guard.
///
/// @param root the package's folder
/// @param dir the folder being read, `root` or one inside it
/// @param[in,out] files the files read so far
/// @param[in,out] total their bytes
/// @return empty, or the reason the package cannot be read
std::string read_tree(
    const std::filesystem::path& root,
    const std::filesystem::path& dir,
    std::vector<LoadedFile>& files,
    std::size_t& total
) {
    std::error_code code;
    std::filesystem::directory_iterator cursor(dir, code);
    if (code)
        return "the brain folder could not be read";
    const std::filesystem::directory_iterator end;
    for (; cursor != end; cursor.increment(code)) {
        const std::filesystem::directory_entry entry = *cursor;
        if (dir == root && installer_entry(oa::platform::path_to_utf8(entry.path().filename())))
            continue;
        std::error_code status;
        if (entry.is_symlink(status) || status)
            return "a brain package cannot hold a symbolic link";
        if (entry.is_directory(status)) {
            const std::string nested = read_tree(root, entry.path(), files, total);
            if (!nested.empty())
                return nested;
        } else if (entry.is_regular_file(status)) {
            const std::string read = read_one(root, entry.path(), files, total);
            if (!read.empty())
                return read;
        }
    }
    if (code)
        return "the brain folder could not be read";
    return {};
}

std::string load_folder(
    const std::filesystem::path& folder,
    std::vector<LoadedFile>& files,
    oa::formats::oabrain::Manifest& manifest
) {
    std::error_code code;
    if (std::filesystem::is_symlink(folder, code) || code ||
        !std::filesystem::is_directory(folder, code) || code)
        return "the brain folder could not be read";
    std::size_t total = 0;
    const std::string walked = read_tree(folder, folder, files, total);
    if (!walked.empty())
        return walked;
    const LoadedFile* manifest_file = nullptr;
    for (const LoadedFile& file : files) {
        if (file.path == oa::formats::oabrain::manifest_file)
            manifest_file = &file;
    }
    if (manifest_file == nullptr)
        return "oabrain.yaml is missing";
    std::vector<oa::formats::oabrain::Problem> problems;
    if (!oa::formats::oabrain::read_manifest(manifest_file->bytes, manifest, problems)) {
        if (problems.empty())
            return "oabrain.yaml could not be read";
        return oa::formats::oabrain::describe(problems.front());
    }
    for (const LoadedFile& file : files) {
        if (oa::formats::oabrain::file_role(file.path, manifest) ==
            oa::formats::oabrain::FileRole::outside)
            return file.path + " is not a file a brain may hold";
    }
    return {};
}

void store_option(const oa::formats::oamut::Option& option, OptionStore& made) {
    made.id = option.id;
    made.text.clear();
    made.value = {};
    made.value.id = made.id;
    if (option.type == oa::formats::oamut::OptionType::number) {
        made.value.kind = oa::sim::brains::OptionKind::number;
        made.value.number = oa::formats::oamod::number_to_double(option.number_default);
        return;
    }
    if (option.type == oa::formats::oamut::OptionType::choice) {
        made.value.kind = oa::sim::brains::OptionKind::choice;
        if (option.values.empty())
            return;
        const std::size_t index =
            option.default_index < option.values.size() ? option.default_index : 0;
        const oa::formats::oamut::ChoiceValue& listed = option.values[index];
        if (listed.number) {
            made.value.number = oa::formats::oamod::number_to_double(listed.number_value);
            return;
        }
        made.text = listed.text;
        made.value.text = made.text;
        return;
    }
    made.value.kind = oa::sim::brains::OptionKind::toggle;
    made.value.toggle = option.toggle_default;
}

std::string open_reason(const oa::data::script_host::ScriptError& error) {
    const std::string text = oa::data::script_host::describe(error);
    if (!text.empty())
        return text;
    if (!error.message.empty())
        return error.message;
    return "the brain was not seated";
}

std::string seat_package(
    BrainMatch& match,
    int player,
    const std::filesystem::path& folder,
    std::string_view asked_level,
    const oa::data::brain_facts::GameFacts& facts
) {
    HeldSeat& held = match.seats[static_cast<std::size_t>(player)];
    std::vector<LoadedFile> loaded;
    oa::formats::oabrain::Manifest manifest;
    const std::string loaded_error = load_folder(folder, loaded, manifest);
    if (!loaded_error.empty())
        return loaded_error;
    if (!manifest.id.empty())
        held.id = manifest.id;
    if (manifest.levels.empty())
        return "the brain has no level";
    const oa::formats::oabrain::Level* level = nullptr;
    if (asked_level.empty())
        level = &manifest.levels.front();
    else {
        level = oa::formats::oabrain::find_level(manifest, asked_level);
        if (level == nullptr)
            return "unknown level " + std::string(asked_level);
    }
    std::vector<oa::sim::brains::NetworkFile> networks;
    networks.reserve(manifest.networks.size());
    for (const oa::formats::oabrain::Network& network : manifest.networks) {
        const LoadedFile* file = nullptr;
        for (const LoadedFile& candidate : loaded) {
            if (candidate.path == network.file)
                file = &candidate;
        }
        if (file == nullptr)
            return network.file + " is not among the package files";
        const std::optional<oa::base::sha256::Digest> digest =
            oa::base::sha256::parse_hex(network.sha256);
        if (!digest)
            return network.file + " has no sha256";
        if (oa::base::sha256::digest_of(file->bytes) != *digest)
            return network.file + " does not match its sha256 in oabrain.yaml";
        oa::sim::brains::NetworkFile row;
        row.id = network.id;
        row.path = network.file;
        row.sha256 = *digest;
        networks.push_back(row);
    }
    std::vector<OptionStore> stored;
    stored.reserve(manifest.options.size());
    for (const oa::formats::oamut::Option& option : manifest.options) {
        OptionStore made;
        store_option(option, made);
        stored.push_back(std::move(made));
    }
    std::vector<oa::sim::brains::OptionValue> options;
    options.reserve(stored.size());
    for (OptionStore& made : stored) {
        made.value.id = made.id;
        made.value.text = made.text;
        options.push_back(made.value);
    }
    std::vector<oa::sim::brains::PackageFile> files;
    files.reserve(loaded.size());
    for (const LoadedFile& file : loaded)
        files.push_back(oa::sim::brains::PackageFile{file.path, file.bytes});

    oa::sim::brains::ToolSeatSpec spec;
    spec.spec.player = static_cast<uint8_t>(player);
    spec.spec.id = manifest.id;
    spec.spec.name = manifest.name;
    spec.spec.entry = manifest.entry;
    spec.spec.level = level->id;
    const std::string version = oa::formats::oamut::version_text(manifest.version);
    spec.spec.version = version;
    spec.spec.difficulty = static_cast<int32_t>(level->difficulty);
    spec.spec.full_awareness = manifest.full_awareness;
    spec.spec.options = options;
    spec.spec.files = files;
    spec.spec.networks = networks;
    // ComputerHost is still the Total Annihilation host. Kingdoms leaves its
    // world null and answers through the calls below.
    spec.calls.host.context = &match;
    spec.calls.resources = resources_of;
    spec.calls.list_units = list_units_of;
    spec.calls.read_unit = read_unit_of;
    spec.calls.play_order = play_order_of;
    const uint16_t* runs = match.menu_runs.empty() ? nullptr : match.menu_runs.data();
    bind_seat_view(
        spec.calls.host,
        spec.calls,
        match.map_cells_x,
        match.map_cells_z,
        match.map_world_x,
        match.map_world_z,
        sightings_of,
        runs,
        static_cast<uint32_t>(match.menu_runs.size())
    );
    spec.facts = facts;
    const oa::data::unit_definitions::UnitDefinition* defs =
        match.definitions.empty() ? nullptr : match.definitions.data();
    bind_definitions(spec, defs, match.definitions.size());

    oa::data::script_host::ScriptError error;
    std::optional<oa::sim::brains::ToolSeat> opened = oa::sim::brains::ToolSeat::open(spec, error);
    if (!opened)
        return open_reason(error);
    held.tool = std::move(*opened);
    held.version = version;
    held.level = level->id;
    held.used = true;
    const oa::sim::brains::SeatOutcome& outcome = held.tool.outcome();
    if (outcome.load_ran)
        held.instructions += outcome.load_instructions;
    if (outcome.fits_ran)
        held.instructions += outcome.fits_instructions;
    if (outcome.start_ran)
        held.instructions += outcome.start_instructions;
    remember_side(match, player);
    return {};
}

std::string seat_one(
    BrainMatch& match,
    int player,
    std::string_view spec,
    std::string_view level,
    const oa::data::brain_facts::GameFacts& facts,
    const std::filesystem::path& user_folder
) {
    if (player < 0 || player >= OA_KINGDOMS_PLAYER_COUNT)
        return "the seat is out of range";
    HeldSeat& held = match.seats[static_cast<std::size_t>(player)];
    held.id = printed_id(spec);
    if (oa::app::brain_match_builtin(spec)) {
        held.used = true;
        held.builtin = true;
        held.builtin_difficulty = 2;
        if (level == "easy")
            held.builtin_difficulty = 0;
        else if (level == "medium")
            held.builtin_difficulty = 1;
        held.level = level.empty() ? std::string("hard") : std::string(level);
        remember_side(match, player);
        return {};
    }
    std::filesystem::path folder;
    if (oa::app::brain_match_folder(spec)) {
        folder = oa::platform::path_from_utf8(spec);
    } else {
        const oa::data::brain_library::Listing listing = oa::data::brain_library::list_installed(
            user_folder / std::string(oa::data::brain_library::brains_folder_name)
        );
        const oa::data::brain_library::InstalledBrain* found =
            oa::data::brain_library::find(listing, spec);
        if (found == nullptr)
            return "the brain is not installed";
        folder = found->folder;
    }
    return seat_package(match, player, folder, level, facts);
}

void refuse_seat(
    std::ostream& out, int seat, std::string_view id, std::string_view reason, std::string& error
) {
    oa::app::write_brain_match_unseated(out, seat, id, reason);
    oa::app::write_brain_match_unseated(std::cout, seat, id, reason);
    std::cout.flush();
    error = std::string(reason);
}

oa::data::brain_facts::GameFacts facts_of(const BrainMatch& match) {
    oa::data::brain_facts::GameFacts facts;
    facts.base = "kingdoms";
    facts.mode = oa::data::brain_facts::GameMode::skirmish;
    facts.map_name = match.map_name;
    facts.mod.id = "kingdoms";
    facts.mod.name = "Total Annihilation Kingdoms";
    facts.mod.version = "2.0";
    if (match.game == nullptr)
        return facts;
    int count = match.game->side_count;
    if (count < 0)
        count = 0;
    if (count > OA_KINGDOMS_SIDE_SLOT_COUNT)
        count = OA_KINGDOMS_SIDE_SLOT_COUNT;
    for (int index = 0; index < count; ++index) {
        const KingdomsSide side = match.game->sides[index];
        oa::data::brain_facts::SideFacts row;
        row.name = packed_text(side.name, OA_KINGDOMS_SIDE_TEXT_BYTES);
        row.prefix = packed_text(side.nameprefix, OA_KINGDOMS_SIDE_PREFIX_BYTES);
        row.commander = packed_text(side.commander, OA_KINGDOMS_SIDE_TEXT_BYTES);
        facts.mod.sides.push_back(std::move(row));
    }
    return facts;
}

void monarch_counts(const BrainMatch& match, std::array<uint32_t, 2>& live) {
    live = {0, 0};
    if (match.units == nullptr || match.unit_count <= 0)
        return;
    for (int index = 0; index < match.unit_count; ++index) {
        const KingdomsUnit unit = match.units[index];
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || unit.seat_byte > 1)
            continue;
        if (!monarch_of(match, unit))
            continue;
        live[unit.seat_byte] = 1;
    }
}

int64_t live_count(const BrainMatch& match, int seat) {
    if (match.units == nullptr || match.unit_count <= 0)
        return 0;
    int64_t count = 0;
    for (int index = 0; index < match.unit_count; ++index) {
        const KingdomsUnit unit = match.units[index];
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 &&
            unit.seat_byte == static_cast<uint8_t>(seat))
            ++count;
    }
    return count;
}

void pool_amounts(const BrainMatch& match, int seat, double& stored, double& produced) {
    stored = 0;
    produced = 0;
    if (match.game == nullptr || match.pools == nullptr || seat < 0 ||
        seat >= OA_KINGDOMS_PLAYER_COUNT)
        return;
    const KingdomsPlayer player = match.game->players[seat];
    const oa_ref32 ref = player.float_object;
    if (ref == 0 || ref > static_cast<oa_ref32>(match.pool_count))
        return;
    const KingdomsPlayerPool pool = match.pools[ref - 1];
    stored = pool.level;
    produced = pool.produced;
}

std::string status_of(const HeldSeat& held) {
    if (!held.used || held.builtin)
        return "built-in";
    if (held.stopped)
        return "stopped-at " + std::to_string(held.stopped_tick);
    return "playing";
}

uint32_t tick_limit(uint64_t ticks) {
    return ticks > UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>(ticks);
}

} // namespace

void destroy_brain_match(BrainMatch* match) {
    delete match;
}

std::unique_ptr<BrainMatch, BrainMatchDelete>
open_brain_match(const BrainMatchSources& sources, std::ostream& out, std::string& error) {
    error.clear();
    bool room_named = false;
    if (sources.brain_match.empty() && sources.battle != nullptr) {
        for (const std::string& spec : sources.battle->brains) {
            if (!spec.empty())
                room_named = true;
        }
    }
    if (sources.brain_match.empty() && !room_named)
        return nullptr;

    auto match = std::unique_ptr<BrainMatch, BrainMatchDelete>(new BrainMatch);
    match->game = sources.game;
    match->units = sources.units;
    match->unit_count = sources.unit_count;
    match->defs = sources.defs;
    match->def_count = sources.def_count;
    match->pools = sources.pools;
    match->pool_count = sources.pool_count;
    match->queue = sources.queue;
    match->pieces = sources.pieces;
    match->products = sources.products;
    match->info = sources.info;
    match->info_count = sources.info_count;
    match->seed = sources.seed;
    match->ticks = sources.ticks;
    match->map_name = sources.map_name;
    copy_match_view(*match, sources);
    prepare_types(*match);
    const oa::data::brain_facts::GameFacts facts = facts_of(*match);

    if (!sources.brain_match.empty()) {
        std::string parse_error;
        const std::optional<std::array<oa::app::BrainMatchSeat, 2>> parsed =
            oa::app::parse_brain_match(sources.brain_match, sources.brain_levels, parse_error);
        if (!parsed) {
            out << parse_error << '\n';
            std::cout << parse_error << '\n';
            std::cout.flush();
            error = parse_error;
            return nullptr;
        }
        for (int index = 0; index < 2; ++index) {
            const oa::app::BrainMatchSeat& asked = (*parsed)[static_cast<std::size_t>(index)];
            const std::string reason =
                seat_one(*match, index, asked.spec, asked.level, facts, sources.user_folder);
            if (!reason.empty()) {
                const std::string id = match->seats[static_cast<std::size_t>(index)].id.empty()
                                           ? printed_id(asked.spec)
                                           : match->seats[static_cast<std::size_t>(index)].id;
                refuse_seat(out, index + 1, id, reason, error);
                return nullptr;
            }
        }
        return match;
    }

    for (int index = 0; index < OA_KINGDOMS_PLAYER_COUNT; ++index) {
        const std::string& spec = sources.battle->brains[static_cast<std::size_t>(index)];
        if (spec.empty())
            continue;
        const std::string reason = seat_one(*match, index, spec, {}, facts, sources.user_folder);
        if (!reason.empty()) {
            const std::string id = match->seats[static_cast<std::size_t>(index)].id;
            refuse_seat(out, index + 1, id, reason, error);
            return nullptr;
        }
    }
    return match;
}

bool brain_match_playing(const BrainMatch* match, uint8_t seat) {
    if (match == nullptr || seat >= OA_KINGDOMS_PLAYER_COUNT)
        return false;
    const HeldSeat& held = match->seats[seat];
    return held.used && !held.builtin && !held.stopped;
}

void brain_match_play(BrainMatch* match, uint8_t seat) {
    if (!brain_match_playing(match, seat))
        return;
    HeldSeat& held = match->seats[seat];
    match->issuing = seat;
    oa::data::script_host::ScriptError error;
    const uint32_t tick = match->game != nullptr ? match->game->sim_tick : 0;
    if (!held.tool.tick(tick, error)) {
        held.stopped = true;
        held.stopped_tick = tick;
        held.stop_reason = open_reason(error);
        held.tool = oa::sim::brains::ToolSeat{};
    } else if (oa::data::script_host::Sandbox* box = held.tool.sandbox()) {
        held.instructions += box->instructions_used();
    }
    match->issuing = 255;
}

void brain_match_note(BrainMatch* match, uint32_t tick) {
    if (match == nullptr || match->ended)
        return;
    std::array<uint32_t, 2> live{};
    monarch_counts(*match, live);
    uint8_t winner = 255;
    const oa::app::BrainMatchEnd reason =
        oa::app::brain_match_end(live, tick, tick_limit(match->ticks), winner);
    if (reason == oa::app::BrainMatchEnd::going)
        return;
    match->ended = true;
    match->end_tick = tick;
    match->winner = winner;
    match->reason = reason;
}

bool brain_match_ended(const BrainMatch* match) {
    return match != nullptr && match->ended;
}

void write_brain_match_report(const BrainMatch* match, std::ostream& out) {
    if (match == nullptr)
        return;
    uint32_t tick = match->game != nullptr ? match->game->sim_tick : 0;
    uint8_t winner = 255;
    oa::app::BrainMatchEnd reason = oa::app::BrainMatchEnd::going;
    if (match->ended) {
        tick = match->end_tick;
        winner = match->winner;
        reason = match->reason;
    } else {
        std::array<uint32_t, 2> live{};
        monarch_counts(*match, live);
        reason = oa::app::brain_match_end(live, tick, tick_limit(match->ticks), winner);
        if (reason == oa::app::BrainMatchEnd::going) {
            reason = oa::app::BrainMatchEnd::time;
            winner = 255;
        }
    }
    oa::app::write_brain_match_heading(out, match->map_name, match->seed, match->ticks);
    for (int player = 0; player < 2; ++player) {
        const HeldSeat& held = match->seats[static_cast<std::size_t>(player)];
        const int seat = player + 1;
        if (!held.used || held.builtin) {
            const char* level = "hard";
            if (held.builtin_difficulty == 0)
                level = "easy";
            else if (held.builtin_difficulty == 1)
                level = "medium";
            oa::app::write_brain_match_builtin(out, seat, level, held.used ? held.side : player);
        } else {
            oa::app::write_brain_match_brain(
                out, seat, held.id, held.version, held.level, held.side
            );
        }
    }
    oa::app::write_brain_match_end(out, tick, winner, reason);
    for (int player = 0; player < 2; ++player) {
        const HeldSeat& held = match->seats[static_cast<std::size_t>(player)];
        const bool brain = held.used && !held.builtin;
        double stored = 0;
        double produced = 0;
        pool_amounts(*match, player, stored, produced);
        const std::string status = status_of(held);
        oa::app::write_brain_match_totals(
            out,
            player + 1,
            live_count(*match, player),
            0,
            0,
            0,
            oa::app::brain_match_whole(stored),
            0,
            oa::app::brain_match_whole(produced),
            0,
            brain,
            held.instructions,
            status
        );
        if (brain && held.stopped)
            oa::app::write_brain_match_stopped(out, player + 1, held.stop_reason);
    }
    std::vector<sim::brains::DigestUnit> units;
    if (match->units != nullptr && match->unit_count > 0) {
        for (int index = 0; index < match->unit_count; ++index) {
            const KingdomsUnit unit = match->units[index];
            const uint32_t flags = unit.flags;
            if ((flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
                continue;
            sim::brains::DigestUnit row{};
            row.slot = index;
            row.x = unit.pos_x;
            row.y = unit.pos_y;
            row.z = unit.pos_z;
            row.health = unit.health;
            const float mana = unit.mana_current;
            uint32_t bits = 0;
            std::memcpy(&bits, &mana, sizeof bits);
            row.mana_bits = bits;
            row.flags = flags;
            units.push_back(row);
        }
    }
    const uint64_t digest = sim::brains::world_digest(
        units.empty() ? nullptr : units.data(), static_cast<int>(units.size()), tick
    );
    oa::app::write_brain_match_digest(out, digest);
}

} // namespace oa::kingdoms::app
