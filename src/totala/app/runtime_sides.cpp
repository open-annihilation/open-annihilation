// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The SIDEDATA side table, the player records of an offline match, and the
// viewpoint side of the deathmatch commander respawn.
#include "oa/app/runtime.hpp"

#include "oa/data/defs/asset_files.hpp"
#include "oa/base/sha256.hpp"
#include "oa/app/hook_call.hpp"
#include "oa/app/mod_profile.hpp"
#include "oa/app/mod_profile/discovery_plan.hpp"
#include "oa/data/defs/files.hpp"
#include "oa/data/defs/layout.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/sim/scenario/commander_rules.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/frontend_multiplayer/screens.hpp"
#include "oa/sim/selection.hpp"
#include "oa/present/world_renderer/world_camera.hpp"
#include "oa/ui/campaign/single_player.hpp"
#include "match_fault.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace oa::app {
namespace {

// Message box width the watch-mode notice opens with.
constexpr int32_t kWatchMessageWidth = 500;

#if OA_SELF_CHECKS
constexpr uint32_t kRespawnTickLimit = 30 * 20;
// Start storage the game grants the respawned commander's player from the
// no-player record's player-info block, which holds no resources.
constexpr float kRespawnStorageFloor = 200.0F;

// The player's first live unit of its side's commander type, or null.
const oa::Unit* live_side_commander(oa::World& world, uint8_t index) {
    oa::Player* player = oa::world_player(&world, index);
    const oa::PlayerSetupInfo* info =
        player != nullptr ? oa::world_player_info(&world, player) : nullptr;
    const oa::Side* side = info != nullptr ? oa::world_side(&world, info->side) : nullptr;
    if (info == nullptr || side == nullptr)
        return nullptr;
    uint32_t count = 0;
    const oa::Unit* units = oa::world_player_units(&world, player, &count);
    for (uint32_t i = 0; i < count; ++i) {
        const oa::UnitDef* def = oa::world_unit_def_of(&world, &units[i]);
        if ((units[i].flags & OA_UNIT_FLAG_LIVE) != 0 && def != nullptr &&
            std::strcmp(def->unit_name, side->commander) == 0)
            return &units[i];
    }
    return nullptr;
}
#endif

/// Returns the report that ends a start whose sides name a file the game's
/// files lack.
///
/// @param table the side table
/// @param missing the first missing file
/// @return the file's path and the side that names it
std::string side_file_report(
    const oa::data::defs::SideTable& table, const oa::data::defs::SideMissingFile& missing
) {
    const auto& name = oa::data::defs::side_at(table, missing.side)->name;
    return std::string(missing.path) + ", which GAMEDATA/SIDEDATA.TDF names for the " +
           std::string(name, strnlen(name, sizeof name)) + " side, is missing";
}

/// Returns what ends a start whose side table loaded so: the first section a
/// side lacks, or no side at all.
///
/// @param loaded the file loaded and every side was complete
/// @param table the side table
/// @return the report; empty when the table can be played
std::string side_table_problem(bool loaded, const oa::data::defs::SideTable& table) {
    if (!loaded && table.error[0] != '\0')
        return table.error;
    if (table.count == 0)
        return "gamedata/sidedata.tdf contains no side definitions";
    return {};
}

/// Returns the first file a side table's sides name that the files lack.
///
/// @param files the game's files
/// @param table the side table
/// @param language the language word whose folders are looked in first
/// @return the report; empty when every file is there
std::string first_side_file_gap(
    const oa::data::defs::Files& files, const oa::data::defs::SideTable& table, const char* language
) {
    std::array<oa::data::defs::SideMissingFile, oa::data::defs::side_missing_file_capacity>
        missing{};
    if (oa::data::defs::side_missing_files(&files, table, language, missing) == 0)
        return {};
    return side_file_report(table, missing.front());
}

// The bytes of gamedata/sidedata.tdf, or none when the store has no such file.
struct SideBytes {
    bool missing = true;
    oa::base::sha256::Digest digest{};
};

SideBytes side_bytes(const oa::AssetStore& assets, const std::string& path) {
    SideBytes read;
    try {
        const auto data = assets.read(path);
        read.missing = false;
        read.digest = oa::base::sha256::digest_of(data.bytes);
    } catch (const std::runtime_error& error) {
        if (std::string_view(error.what()).find("asset not found") == std::string_view::npos)
            throw;
    }
    return read;
}

/// Writes the commanders a match parsed, one line, when its side data differs from the run's.
void log_match_sides(const oa::data::defs::SideTable& table) {
    std::cerr << "open-annihilation: side data: this match reads gamedata/sidedata.tdf again: "
              << table.count << (table.count == 1 ? " side" : " sides") << ", commanders ";
    for (uint32_t side = 0; side < table.count; ++side) {
        if (side != 0)
            std::cerr << ", ";
        const auto& name = oa::data::defs::side_at(table, side)->commander;
        std::cerr << std::string_view(name, strnlen(name, sizeof name));
    }
    std::cerr << '\n';
}

/// Writes one line when the parse left SIDE sections out past the limit.
///
/// @param table the side table just parsed
void log_sides_left_out(const oa::data::defs::SideTable& table) {
    char line[256];
    if (!oa::data::defs::side_table_past_limit_line(table, line, sizeof line))
        return;
    std::cerr << "open-annihilation: side data: " << line << '\n';
}

} // namespace

void Runtime::load_side_table() {
    // The language the game starts in, whose folders are looked in first.
    // It stays the run's language: a language chosen later reads them at
    // the next start.
    const char* language = game_language();
    side_files_language_ = language != nullptr ? language : "";
    const SideBytes bytes = side_bytes(assets_, side_data_path());
    side_data_missing_ = bytes.missing;
    side_data_digest_ = bytes.digest;
    const auto files =
        oa::data::defs::asset_store_files(&assets_, oa::data::defs::AssetLimit::file);
    // Side.font stays null: the match HUD loads the viewed side's font by its
    // name and nothing reads the handle.
    const bool loaded = oa::data::defs::load_side_data(
        &files, &side_table_, side_files_language_.c_str(), nullptr, limits_.sides.count
    );
    if (auto problem = side_table_problem(loaded, side_table_); !problem.empty())
        throw std::runtime_error(problem);
    log_sides_left_out(side_table_);
    skirmish_ui_.side_count = static_cast<int32_t>(side_table_.count);
    skirmish_ui_.hidden_sides = oa::data::defs::skirmish_hidden_sides();
    const uint32_t allowed = oa::data::defs::computer_player_sides();
    skirmish_ui_.computer_hidden_sides = allowed == 0 ? 0U : ~allowed;
    // The battle room's SIDE button cycles the same sides and shows a name
    // the art has no frame for.
    oa::ui::frontend_multiplayer::multiplayer_bind_side_count(
        static_cast<int32_t>(side_table_.count)
    );
    std::vector<std::string> side_names;
    side_names.reserve(side_table_.count);
    for (uint32_t index = 0; index < side_table_.count; ++index) {
        const oa::Side* record = oa::data::defs::side_at(side_table_, index);
        side_names.emplace_back(record->name, ::strnlen(record->name, sizeof record->name));
    }
    oa::ui::frontend_multiplayer::multiplayer_bind_side_names(side_names);
}

uint32_t Runtime::sides_without_art() const {
    const auto& layout = oa::data::defs::data_layout();
    constexpr uint32_t arm_and_core = 0b11U;
    const bool plays_more_sides =
        limits_.sides.count > oa::data::limits::base_sides || layout.side_names.size() > 2 ||
        ((layout.skirmish_hidden_sides | layout.computer_player_sides) & ~arm_and_core) != 0;
    uint32_t side_art = arm_and_core;
    if (const auto* art = gaf_sequence(resources_.sprites, "SIDEx")) {
        const std::size_t watcher_frame = oa::data::defs::watcher_side_frame();
        for (std::size_t side = 2; side < art->frames.size() && side < 32; ++side) {
            const auto& frame = art->frames[side];
            if (side != watcher_frame && (frame.layer_count > 0 || !frame.layers.empty()))
                side_art |= 1U << side;
        }
    }
    return skirmish::sides_without_art(
        static_cast<int32_t>(side_table_.count), side_art, plays_more_sides
    );
}

void Runtime::load_match_side_table() {
    const SideBytes again = side_bytes(assets_, side_data_path());
    const bool same = again.missing == side_data_missing_ && again.digest == side_data_digest_;
    if (same) {
        // A match that played other bytes has ended, and this one has the run's file.
        if (run_side_table_)
            restore_run_side_table();
        return;
    }
    // Parsed aside, so a table that cannot be played leaves the one in place.
    const auto fresh = std::make_unique<oa::data::defs::SideTable>();
    const auto files =
        oa::data::defs::asset_store_files(&assets_, oa::data::defs::AssetLimit::file);
    const bool loaded = oa::data::defs::load_side_data(
        &files, fresh.get(), side_files_language_.c_str(), nullptr, limits_.sides.count
    );
    if (const auto problem = side_table_problem(loaded, *fresh); !problem.empty())
        throw std::runtime_error(problem);
    log_sides_left_out(*fresh);
    if (!plays_mod()) {
        if (const auto gap = first_side_file_gap(files, *fresh, side_files_language_.c_str());
            !gap.empty())
            throw std::runtime_error(gap);
    }
    if (!run_side_table_)
        run_side_table_ = std::make_unique<oa::data::defs::SideTable>(std::move(side_table_));
    side_table_ = std::move(*fresh);
    log_match_sides(side_table_);
}

void Runtime::restore_run_side_table() noexcept {
    if (!run_side_table_)
        return;
    side_table_ = std::move(*run_side_table_);
    run_side_table_.reset();
    std::cerr << "open-annihilation: side data: the run's sides are back\n";
}

std::string Runtime::side_data_path() const {
    const auto files =
        oa::data::defs::asset_store_files(&assets_, oa::data::defs::AssetLimit::file);
    char path[oa::data::defs::path_capacity];
    oa::data::defs::build_variant_path(
        &files,
        path,
        sizeof path,
        oa::data::defs::directory_name(oa::data::defs::DataDirectory::gamedata),
        "sidedata",
        "tdf",
        side_files_language_.c_str()
    );
    return path;
}

std::vector<oa::data::defs::SideMissingFile> Runtime::missing_side_files() const {
    const auto files =
        oa::data::defs::asset_store_files(&assets_, oa::data::defs::AssetLimit::file);
    std::array<oa::data::defs::SideMissingFile, oa::data::defs::side_missing_file_capacity>
        missing{};
    const auto count = oa::data::defs::side_missing_files(
        &files, side_table_, side_files_language_.c_str(), missing
    );
    return {missing.begin(), missing.begin() + std::min<std::size_t>(count, missing.size())};
}

void Runtime::require_side_files() {
    // A mod's games start without them, and it warns of them.
    if (plays_mod())
        return;
    const auto files =
        oa::data::defs::asset_store_files(&assets_, oa::data::defs::AssetLimit::file);
    if (auto gap = first_side_file_gap(files, side_table_, side_files_language_.c_str());
        !gap.empty())
        throw std::runtime_error(gap);
}

std::string Runtime::side_data_problem_over(
    const fs::path& folder, const fs::path& game_folder, const char* language
) const {
    // The mod folder over the game folder, with the archives discovery mounts
    // from both, as that start mounts them.
    oa::AssetStore probe(std::vector<fs::path>{folder, game_folder});
    std::ignore = probe.discover(discovery_plan_of(nullptr));
    const auto files = oa::data::defs::asset_store_files(&probe, oa::data::defs::AssetLimit::file);
    // Without a profile the base game's layout names the data's folders.
    const oa::data::defs::DataLayout base_layout;
    char path[oa::data::defs::path_capacity];
    oa::data::defs::build_variant_path(
        &files,
        path,
        sizeof path,
        base_layout.directories[static_cast<std::size_t>(oa::data::defs::DataDirectory::gamedata)]
            .c_str(),
        "sidedata",
        "tdf",
        language
    );
    oa::formats::tdf::Document document;
    oa::formats::tdf::document_init(&document);
    // As load_side_data reads it.
    const bool read = oa::data::defs::load_tdf_file(&files, path, &document, nullptr);
    const auto table = std::make_unique<oa::data::defs::SideTable>();
    const bool complete = oa::data::defs::side_table_load(&document, table.get(), nullptr);
    oa::formats::tdf::document_free(&document);
    return side_table_problem(read && complete, *table);
}

std::vector<std::string> Runtime::saved_game_side_names() const {
    namespace campaign = oa::ui::campaign;
    static_assert(sizeof(oa::Side::name) == campaign::kSideNameBytes);
    char names[oa::data::defs::side_table_capacity][campaign::kSideNameBytes] = {};
    const auto count = std::min<uint32_t>(side_table_.count, oa::data::defs::side_table_capacity);
    for (uint32_t side = 0; side < count; ++side)
        std::memcpy(
            names[side], oa::data::defs::side_at(side_table_, side)->name, campaign::kSideNameBytes
        );
    // The dialogs' side list: the names one after another, each ended by a
    // NUL, and one more NUL after the last.
    // The list is read to its closing NUL, so its length is not needed.
    char list[oa::data::defs::side_table_capacity * campaign::kSideNameBytes + 1] = {};
    std::ignore = campaign::build_side_name_list(names, count, list, sizeof list);
    std::vector<std::string> shown;
    for (const char* name = list; *name != '\0'; name += std::strlen(name) + 1)
        shown.emplace_back(name);
    return shown;
}

void Runtime::bind_player_records(oa::World& world) {
    const std::vector<oa::Side> records = oa::data::defs::side_records(side_table_);
    match_->bind_sides(records, side_table_.count);
    for (uint32_t slot = 0; slot < OA_PLAYER_RECORD_COUNT; ++slot) {
        oa::PlayerSetupInfo& info = world.player_info[slot];
        info = {};
        info.color = static_cast<uint8_t>(slot);
        oa::world_player_record(&world, slot)->info = oa::oa_ref_from_index(slot);
        if (slot == OA_PLAYER_COUNT)
            continue;
        const auto& setup = skirmish_settings_.slots[slot];
        if (setup.controller == entry::controller::disabled)
            continue;
        info.side = static_cast<uint8_t>(setup.side);
        info.color = static_cast<uint8_t>(setup.color);
        info.state = static_cast<uint8_t>(setup.controller);
    }
    world.player_info[match_local_player_].options |= OA_SETUP_OPTION_STARTED;
}

void Runtime::bind_respawn_view() {
    match_->respawn = {
        this,
        [](void* context) { static_cast<Runtime*>(context)->reset_sight_presentation(); },
        [](void* context) { static_cast<Runtime*>(context)->select_side_commander(); },
    };
    match_->watch = {
        this, [](void* context, oa::sim::match_runtime::Match::WatchNotice notice) {
            auto& self = *static_cast<Runtime*>(context);
            self.reset_sight_presentation();
            if (notice == oa::sim::match_runtime::Match::WatchNotice::continue_prompt) {
                auto ctx = self.screen_context();
                oa::ui::frontend_dialogs::open_continue_watching(
                    &ctx, &self, [](void* context, bool keep) {
                        auto& runtime = *static_cast<Runtime*>(context);
                        if (runtime.match_ != nullptr) {
                            runtime.match_->choose_continue_watching(keep);
                            if (keep)
                                call_hook_or_report<&Extension::match_event>(
                                    runtime.extension_,
                                    runtime.hook_error_report(),
                                    runtime,
                                    MatchEvent::watching_kept
                                );
                        }
                    }
                );
            }
            if (notice == oa::sim::match_runtime::Match::WatchNotice::host_watching)
                self.show_frontend_message(
                    "You have been defeated.  You stay in the game as a watcher so that it goes "
                    "on for the other players.",
                    kWatchMessageWidth,
                    1,
                    1
                );
            if (notice == oa::sim::match_runtime::Match::WatchNotice::hosting_computers)
                self.show_frontend_message(
                    "You are placed in watch mode because you are hosting AI players which are "
                    "still alive.  If you exit, they will be terminated.",
                    kWatchMessageWidth,
                    1,
                    1
                );
        }
    };
}

void Runtime::reset_sight_presentation() {
    radar_state_.reset_sight = true;
}

void Runtime::reset_match_sight(bool refill_mapped) {
    if (!match_ || altitude_sight_blocked_)
        return;
    match_->reset_sight_buffers(refill_mapped);
    reset_sight_presentation();
}

void Runtime::select_side_commander() {
    if (!match_)
        return;

    struct Finder {
        Runtime* runtime{};
        bool cleared{};
    } finder{this};

    oa::sim::selection::Hooks hooks{};
    hooks.context = &finder;
    hooks.stop_follow = [](void* context) {
        Runtime& runtime = *static_cast<Finder*>(context)->runtime;
        oa::present::world_renderer::camera_stop_follow(runtime.match_->state().game);
        runtime.stop_match_tracking();
    };
    // The camera has no glide target and moves at once.
    hooks.center_camera = [](void* context, const FixedVec3& position, bool) {
        Runtime& runtime = *static_cast<Finder*>(context)->runtime;
        runtime.set_camera_position(
            oa::present::world_renderer::world_screen_x(position) - runtime.visible_map_width() / 2,
            oa::present::world_renderer::world_screen_y(position) -
                runtime.visible_map_height() / 2,
            runtime.match_camera_flags_
        );
    };
    hooks.reset_command = [](void* context) {
        static_cast<Finder*>(context)->runtime->reset_match_command();
    };
    hooks.selection_cleared = [](void* context) {
        auto& finder = *static_cast<Finder*>(context);
        finder.cleared = true;
        finder.runtime->selected_match_unit_ = 0;
    };
    oa::World& world = match_->state();
    oa::sim::selection::find_commander(world, true, hooks);
    if (!finder.cleared)
        return;
    adopt_marked_selection();
    apply_match_hud_for_selection();
}

void Runtime::select_and_follow_commander(bool add) {
    if (!match_)
        return;
    oa::World& world = match_->state();
    auto& categories = unit_table_.tables.categories;
    const auto* mask = oa::data::defs::category_registry_find_or_add(
        &categories, oa::sim::selection::ctrl_c_category
    );
    if (mask == nullptr)
        return;
    oa::sim::selection::Hooks hooks{};
    hooks.context = this;
    hooks.reset_command = [](void* context) {
        static_cast<Runtime*>(context)->reset_match_command();
    };
    oa::sim::selection::apply_type_mask_selection(world, *mask, add, hooks);
    world.game.follow_unit = match_tracking_ ? oa::oa_unit_ref_from_slot(tracked_match_unit_) : 0u;
    oa::sim::selection::follow_commander(world, categories);
    if (world.game.follow_unit != 0u) {
        tracked_match_unit_ =
            static_cast<uint16_t>(oa::oa_unit_slot_from_ref(world.game.follow_unit));
        match_tracking_ = true;
    }
    adopt_marked_selection();
    apply_match_hud_for_selection();
}

void Runtime::check_opening_selection(std::string_view context) {
    const std::string label = std::string(context) + " opening check: ";
    if (!match_ || !match_hud_)
        throw std::runtime_error(label + "no match is shown");
    if (selected_match_unit_ != 0)
        throw std::runtime_error(
            label + "unit " + std::to_string(selected_match_unit_) + " is selected"
        );
    for (const auto& slot : match_->world().slots)
        if (slot.unit != nullptr && (slot.unit->flags & OA_UNIT_FLAG_SELECTED) != 0)
            throw std::runtime_error(
                label + "unit " + std::to_string(slot.unit_index) + " is marked selected"
            );
    for (const auto& gadget : match_hud_->layout.gadgets) {
        const auto action = match_hud_action(gadget.common.name);
        if (action == "BUILD" || action == "ORDERS" || action == "MOVE")
            throw std::runtime_error(label + "the side panel shows " + gadget.common.name);
    }
    std::cout << label << "nothing is selected\n";
}

void Runtime::check_opening_view() {
    const auto& slots = match_->world().slots;
    const auto own = std::find_if(slots.begin(), slots.end(), [this](const auto& slot) {
        return slot.unit != nullptr && slot.unit_index != 0 &&
               slot.owner_index == match_local_player_;
    });
    if (own == slots.end())
        throw std::runtime_error("opening view check: the player has no unit");
    const auto [map_width, map_height] = shown_map_size();
    const auto held = [](int32_t middle, int32_t shown, int32_t map) {
        return std::clamp(middle - shown / 2, 0, std::max(0, map - shown));
    };
    const std::array<int32_t, 2> wanted{
        held(static_cast<int32_t>(own->record.position.x) >> 16, visible_map_width(), map_width),
        held(static_cast<int32_t>(own->record.position.z) >> 16, visible_map_height(), map_height)
    };
    const auto place = std::to_string(match_camera_x_) + ',' + std::to_string(match_camera_z_);
    const auto size =
        std::to_string(match_layout_.width) + 'x' + std::to_string(match_layout_.height);
    // A pixel for the halves of odd sizes.
    if (std::abs(match_camera_x_ - wanted[0]) > 1 || std::abs(match_camera_z_ - wanted[1]) > 1)
        throw std::runtime_error(
            "opening view check: at " + size + " the view opens at " + place + ", not " +
            std::to_string(wanted[0]) + ',' + std::to_string(wanted[1])
        );
    std::cout << "opening view check: at " << size << " the view opens at " << place << "\n";
}

void Runtime::check_player_records(std::string_view context) {
    const std::string label(context);
    if (!match_)
        throw std::runtime_error(label + " player check needs a match");
    oa::World& world = match_->state();
    // Game.sides holds each SIDEDATA side, with the commander it names.
    if (oa::world_side_count(&world) < 2 || oa::world_side_count(&world) != side_table_.count)
        throw std::runtime_error(label + " player check: Game.sides lacks the SIDEDATA sides");
    for (uint32_t side = 0; side < oa::world_side_count(&world); ++side) {
        const oa::Side* record = oa::world_side(&world, side);
        if (record == nullptr ||
            std::strcmp(record->commander, oa::data::defs::side_at(side_table_, side)->commander) !=
                0)
            throw std::runtime_error(
                label + " player check: Game.sides " + std::to_string(side) +
                " does not name its SIDEDATA commander"
            );
    }
    uint32_t bound = 0;
    for (uint32_t slot = 0; slot < OA_PLAYER_COUNT; ++slot) {
        const auto& setup = skirmish_settings_.slots[slot];
        if (setup.controller == entry::controller::disabled)
            continue;
        const oa::PlayerSetupInfo* info = oa::world_player_info(&world, &world.game.players[slot]);
        if (info == nullptr || info->side != setup.side || info->color != setup.color ||
            info->state != setup.controller)
            throw std::runtime_error(
                label + " player check: Player.info of player " + std::to_string(slot) +
                " does not carry its slot"
            );
        ++bound;
    }
    if (bound < 2)
        throw std::runtime_error(label + " player check: fewer than two players are bound");
    std::cout << label << " player check: Game.sides " << world.game.sides[0].commander << "/"
              << world.game.sides[1].commander << ", Player.info bound for " << bound
              << " players\n";
}

// A step of the self-checks (runtime_checks.cpp), which a build without them
// leaves out.
#if OA_SELF_CHECKS
void Runtime::check_deathmatch_respawn() {
    // The match opens in a window larger than the game's own screen.
    const auto own_layout = match_layout_;
    match_layout_ = lay_out_match(1920, 1080);
    exercise_click(skirmish::resource_name(skirmish::Button::start));
    if (screen_ != Screen::match || !match_)
        throw std::runtime_error("respawn check: Start did not enter a match");
    check_opening_view();
    match_layout_ = own_layout;
    check_player_records("skirmish");
    oa::World& world = match_->state();
    const uint8_t local = match_local_player_;
    oa::Player& player = world.game.players[local];
    if (sim::scenario::host_player_index(world) != OA_PLAYER_COUNT)
        throw std::runtime_error("respawn check: the skirmish seats a host");
    world.game.session_rules = static_cast<int32_t>(sim::scenario::CommanderRule::deathmatch);
    clear_local_selection();
    match_->destroy_player_units(local);
    bool defeated = false;
    const oa::Unit* commander = nullptr;
    for (uint32_t step = 0; step < kRespawnTickLimit && commander == nullptr; ++step) {
        ++match_timing_.tick;
        match_->simulation().tick = match_timing_.tick;
        tick_or_raise(*match_);
        if (player.unit_count == 0)
            defeated = true;
        else if (defeated)
            commander = live_side_commander(world, local);
    }
    if (!defeated)
        throw std::runtime_error("respawn check: the local units survived the sweep");
    if (commander == nullptr || match_->outcome() != sim::scenario::Outcome::ongoing)
        throw std::runtime_error("respawn check: no commander respawned under the deathmatch rule");
    if (selected_match_unit_ != commander->id || (commander->flags & OA_UNIT_FLAG_SELECTED) == 0)
        throw std::runtime_error("respawn check: the respawned commander is not selected");
    const int32_t centre_x = oa::present::world_renderer::world_screen_x(commander->position);
    const int32_t centre_z = oa::present::world_renderer::world_screen_y(commander->position);
    if (match_camera_x_ != centre_x - visible_map_width() / 2 ||
        match_camera_z_ != centre_z - visible_map_height() / 2)
        throw std::runtime_error("respawn check: the camera is not centred on the new commander");
    if (player.shared_metal_storage != kRespawnStorageFloor ||
        player.shared_energy_storage != kRespawnStorageFloor)
        throw std::runtime_error(
            "respawn check: the start storage did not come from the no-player record"
        );
    std::cout << "respawn check: " << oa::world_unit_def_of(&world, commander)->unit_name
              << " respawned at tick " << match_timing_.tick << " (" << centre_x << ", " << centre_z
              << "), selected and centred, start storage " << player.shared_metal_storage << "\n";
    return_to_skirmish_menu();
}
#endif

} // namespace oa::app
