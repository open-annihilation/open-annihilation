// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the runtime answers Brain Lab (oa/app/brain_lab_desk/hooks.hpp): its
// match's clock, seats and units, its brains, its maps, its views and its
// preferences. The lab's screens and its logic are in src/app/brain-lab-desk.
// The start of a match and its headless run are in runtime_brain_lab.cpp,
// the reading of a unit in runtime_brain_lab_inspector.cpp.

#include "oa/app/runtime.hpp"

#include "map_packs.hpp"
#include "match_models.hpp"
#include "oa_layer.hpp"
#include "oa/app/brain_lab_desk.hpp"
#include "oa/app/brain_match.hpp"
#include "oa/app/brain_seats.hpp"
#include "oa/app/far_view.hpp"
#include "oa/base/float_precision.hpp"
#include "oa/core/game_state.h"
#include "oa/core/unit.h"
#include "oa/core/unit_def.h"
#include "oa/data/brain_library/library.hpp"
#include "oa/data/map_fit/map_fit.hpp"
#include "oa/data/map_pack/manifest.hpp"
#include "oa/formats/ota.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/platform/files.hpp"
#include "oa/sim/brains/classic.hpp"
#include "oa/sim/brains/handles.hpp"
#include "oa/sim/brains/seat.hpp"
#include "oa/sim/match_runtime.hpp"
#include "oa/sim/messages.hpp"
#include "oa/sim/scenario/outcome.hpp"
#include "oa/sim/speed.hpp"
#include "oa/sim/unit_spawn/spawn.hpp"
#include "oa/ui/console/game_fields.hpp"
#include "oa/ui/console/hotkeys.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/hud/order_overlays.hpp"
#include "oa/ui/hud/shared_views.hpp"
#include "oa/ui/map_previews/map_previews.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

namespace hud = oa::ui::hud;
namespace fit = oa::data::map_fit;
namespace previews = oa::ui::map_previews;

/// The bytes a palette entry takes: red, green, blue and one unused.
constexpr std::size_t kPaletteStride = 4;
/// World units of a footprint cell.
constexpr int32_t kFootprintCell = 16;

/// Returns the seat a reload asks a brain's code for: the setup's level and
/// options for the seat.
///
/// @param installed the code read
/// @param seat the setup's seat
/// @return the choice
BrainSeatChoice seat_choice(const InstalledBrain& installed, const BrainLabSeat& seat) {
    BrainSeatChoice choice;
    choice.id = installed.manifest.id;
    choice.level = seat.level;
    choice.options = seat.options;
    return choice;
}

/// Returns why a seating failed, as one sentence.
///
/// @param outcome the seating
/// @return the refusal, the script error, or a general sentence
std::string seat_failure(const oa::sim::brains::SeatOutcome& outcome) {
    if (outcome.reason[0] != '\0')
        return std::string(outcome.reason.data());
    std::string described = oa::data::script_host::describe(outcome.error);
    return described.empty() ? brain_lab_word(brain_lab_not_seated) : described;
}

/// Returns what a save came to, as a seat's log names it.
///
/// @param saved what save came to
/// @return stored, omitted, absent or failed
std::string_view save_word(oa::sim::brains::SaveOutcome saved) noexcept {
    switch (saved) {
    case oa::sim::brains::SaveOutcome::stored:
        return "stored";
    case oa::sim::brains::SaveOutcome::omitted:
        return "omitted";
    case oa::sim::brains::SaveOutcome::failed:
        return "failed";
    case oa::sim::brains::SaveOutcome::absent:
        break;
    }
    return "absent";
}

/// Returns a unit type's unit name, such as ARMSOLAR.
///
/// @param world the match
/// @param type the type's index
/// @return the name; empty for no such type
std::string unit_name_of(const oa::World& world, uint16_t type) {
    if (type == 0 || world.unit_defs == nullptr || type >= world.unit_def_count)
        return {};
    const oa::UnitDef& definition = world.unit_defs[type];
    std::size_t length = 0;
    while (length < sizeof definition.unit_name && definition.unit_name[length] != '\0')
        ++length;
    return std::string(definition.unit_name, length);
}

/// Returns one of a palette's colours.
///
/// @param palette the palette's bytes
/// @param entry the entry, from 0
/// @return its red, green and blue; nothing past the palette's end
template <typename Palette>
std::optional<std::array<uint8_t, 3>> palette_entry(const Palette& palette, std::size_t entry) {
    const std::size_t at = entry * kPaletteStride;
    if (at + 2 >= palette.size())
        return std::nullopt;
    return std::array<uint8_t, 3>{palette[at], palette[at + 1], palette[at + 2]};
}

} // namespace

/// The runtime's answers to Brain Lab, one function a hook.
struct Runtime::BrainLabAnswers {
    /// Returns the runtime a hook was asked of.
    ///
    /// @param context the runtime
    /// @return the runtime
    static Runtime& of(void* context) { return *static_cast<Runtime*>(context); }

    // -- The match on screen -------------------------------------------------

    /// Plays ticks as a frame's steps are played.
    ///
    /// @param context the runtime
    /// @param ticks the most ticks to play
    /// @param budget the real time they may take; 0 for no limit
    /// @return the ticks played
    static uint32_t play(void* context, uint32_t ticks, std::chrono::milliseconds budget) {
        Runtime& runtime = of(context);
        const auto started = std::chrono::steady_clock::now();
        oa::base::float_precision::restore_program_float_control();
        uint32_t ran = 0;
        try {
            while (ran < ticks &&
                   (ran == 0 || runtime.match_->outcome() == oa::sim::scenario::Outcome::ongoing)) {
                if (!runtime.run_one_match_step())
                    break;
                ++ran;
                // A brain.debug.pause ends the run where it paused.
                if (runtime.brain_lab().take_stop() ||
                    (budget.count() > 0 && std::chrono::steady_clock::now() - started >= budget))
                    break;
            }
        } catch (const std::exception& error) {
            runtime.report_match_tick_error(error.what());
        }
        runtime.match_timing_.pending_steps = static_cast<int32_t>(ran);
        runtime.finish_match_steps();
        runtime.snap_held_clock();
        return ran;
    }

    /// Takes the game's own pause, which its clock holds the match by.
    ///
    /// @param context the runtime
    /// @param paused true to pause
    static void pause(void* context, bool paused) {
        Runtime& runtime = of(context);
        if (paused == held(context))
            return;
        runtime.run_console_hotkey(oa::ui::console::hotkey::pause);
        runtime.snap_held_clock();
    }

    /// Tells whether the game's own pause holds the match.
    ///
    /// @param context the runtime
    /// @return true while it does
    static bool held(void* context) {
        const Runtime& runtime = of(context);
        return runtime.match_ != nullptr &&
               (runtime.match_->state().game.sim_run_flags & oa::ui::console::kSimRunPaused) != 0;
    }

    /// Returns the match's speed in steps from normal.
    ///
    /// @param context the runtime
    /// @return the speed
    static BrainLabSpeed speed(void* context) {
        const Runtime& runtime = of(context);
        if (runtime.match_ == nullptr)
            return {};
        const oa::Game& game = runtime.match_->state().game;
        return {
            static_cast<int32_t>(game.current_speed) - oa::sim::speed::normal,
            static_cast<int32_t>(game.requested_speed) - oa::sim::speed::normal
        };
    }

    // -- Starting and ending -------------------------------------------------

    /// Tells whether the main menu shows with nothing over it.
    ///
    /// @param context the runtime
    /// @return true while it does
    static bool menu_free(void* context) {
        Runtime& runtime = of(context);
        return runtime.screen_ == Screen::main_menu && !runtime.frame_owned_by_package() &&
               runtime.state_.state == frontend::state_id::main_menu &&
               oa::ui::frontend_dialogs::dialog_count() == 0 &&
               !runtime.oa_layer().modal_shown(false);
    }

    /// Leaves the match and builds a setup's match again. As a skirmish's
    /// restart does, it is built over the skirmish setup it was started
    /// from. A replay keeps the camera, its zoom and the seat's view.
    ///
    /// @param context the runtime
    /// @param setup the setup
    /// @param replay the match replays the one on screen
    /// @return empty when the match started; otherwise why it did not
    static std::string start_again(void* context, const BrainLabSetup& setup, bool replay) {
        Runtime& runtime = of(context);
        const std::array<double, 2> place = runtime.match_view_place();
        const float zoom = runtime.match_zoom_;
        const float zoom_target = runtime.match_zoom_target_;
        const int32_t viewed = runtime.brain_lab().viewed();
        runtime.leave_match();
        std::string refused = runtime.build_brain_lab(setup, replay);
        if (!refused.empty() || !replay)
            return refused;
        runtime.brain_lab().show_view(viewed);
        runtime.match_zoom_ = zoom;
        runtime.match_zoom_target_ = zoom_target;
        runtime.place_match_view(place[0], place[1]);
        return {};
    }

    // -- Seats ---------------------------------------------------------------

    /// Returns how a seat is named and coloured.
    ///
    /// @param context the runtime
    /// @param seat the seat, from 0
    /// @return its brain's name, empty for the built-in player, and its colour
    static BrainLabSeatFace face(void* context, uint8_t seat) {
        const Runtime& runtime = of(context);
        BrainLabSeatFace face;
        if (runtime.match_ == nullptr || seat >= OA_PLAYER_COUNT)
            return face;
        const std::string_view named = runtime.brain_logs_[seat].name();
        face.name = named.empty() ? runtime.brain_seat_id_[seat] : std::string(named);
        face.colour = palette_entry(
                          runtime.match_palette_,
                          std::size_t{hud::player_dot_color(runtime.match_->state(), seat)}
        )
                          .value_or(face.colour);
        return face;
    }

    /// Reads every seat: its stores, its units and its brain's use.
    ///
    /// @param context the runtime
    /// @param seats where the seats are read to, in player order
    static void read_seats(void* context, std::span<BrainLabSeatReading> seats) {
        const Runtime& runtime = of(context);
        const oa::World& world = runtime.match_->state();
        const std::size_t count = std::min(seats.size(), std::size_t{OA_PLAYER_COUNT});
        for (const auto& slot : runtime.match_->world().slots) {
            if (slot.unit == nullptr || slot.record.type_index == 0 ||
                slot.record.owner_index >= count)
                continue;
            BrainLabSeatReading& owner = seats[slot.record.owner_index];
            ++owner.units;
            // A finished unit that moves counts toward the army, at its metal cost.
            if (slot.build_remaining != 0.0F || world.unit_defs == nullptr ||
                slot.record.type_index >= world.unit_def_count)
                continue;
            const oa::UnitDef& type = world.unit_defs[slot.record.type_index];
            if (type.max_velocity > 0)
                owner.army += brain_match_whole(static_cast<double>(type.build_cost_metal));
        }
        for (std::size_t seat = 0; seat < count; ++seat) {
            const auto player = static_cast<uint8_t>(seat);
            const oa::Player& record = world.game.players[seat];
            BrainLabSeatReading& read = seats[seat];
            read.stored = {
                brain_match_whole(static_cast<double>(record.metal)),
                brain_match_whole(static_cast<double>(record.energy))
            };
            read.instructions = oa::sim::brains::seat_instructions(*runtime.match_, player);
            read.sandbox = oa::sim::brains::seat_sandbox(*runtime.match_, player);
            const oa::sim::brains::SeatOrders orders =
                oa::sim::brains::seat_orders(*runtime.match_, player);
            read.refused = {
                orders.not_own,
                orders.dead,
                orders.not_seen,
                orders.not_buildable,
                orders.over_limit,
                orders.by_engine
            };
        }
    }

    /// Posts a line, in the lines it needs: one line holds 63 characters.
    ///
    /// @param context the runtime
    /// @param text the line
    static void post(void* context, const std::string& text) {
        Runtime& runtime = of(context);
        oa::sim::messages::post_wrapped(
            runtime.match_->state(),
            text.c_str(),
            oa::sim::messages::kind_status,
            runtime.message_hooks()
        );
    }

    /// Shows a seat's view, sight, radar and resources, or the whole map.
    ///
    /// @param context the runtime
    /// @param seat the seat, from 0; -1 for the whole map
    static void view(void* context, int32_t seat) {
        Runtime& runtime = of(context);
        if (seat < 0) {
            runtime.switch_watched_view(hud::ViewSwitch::own_view);
            return;
        }
        runtime.resource_panel_.viewed_slot = static_cast<uint8_t>(seat);
        runtime.switch_watched_view(hud::ViewSwitch::view_player);
        runtime.frame_brain_lab_seat(seat);
    }

    // -- Units ---------------------------------------------------------------

    /// Finds the unit a mark rings, at the place the frame shows it.
    ///
    /// @param context the runtime
    /// @param slot the unit's slot
    /// @param generation the unit's generation in that slot
    /// @param[out] found where it is and half its footprint's longer side
    /// @return false when the slot no longer holds that unit
    static bool marked(void* context, uint16_t slot, uint32_t generation, BrainLabMarked& found) {
        Runtime& runtime = of(context);
        if (!oa::sim::brains::unit_current(*runtime.match_, {slot, generation}))
            return false;
        oa::World& world = runtime.match_->state();
        const oa::Unit* unit = oa::world_unit_at(&world, slot);
        if (unit == nullptr)
            return false;
        if (unit->type_index != 0 && unit->type_index < world.unit_def_count) {
            const oa::UnitDef& type = world.unit_defs[unit->type_index];
            found.radius = static_cast<int32_t>(std::max(type.footprint_x, type.footprint_z)) *
                           kFootprintCell / 2;
        }
        const FixedVec3 place = shown_unit_position(runtime.match_models(), world, slot);
        found.x = place.x >> 16;
        found.z = place.z >> 16;
        return true;
    }

    // -- Brains --------------------------------------------------------------

    /// Returns the files of the shipped Classic for a Workbench copy of an
    /// installed classic whose own files are not this build's.
    ///
    /// @param context the runtime
    /// @param id the installed brain
    /// @return the files; nothing to copy the installed folder
    static std::optional<std::vector<std::pair<std::string, std::vector<uint8_t>>>>
    copy_files(void* context, std::string_view id) {
        std::string error;
        const BrainForSeat source =
            read_brain_for_seat(brains_folder(context), std::string(id), false, error);
        if (!source.swapped || !source.brain)
            return std::nullopt;
        return source.brain->files;
    }

    /// Returns the folder that holds the installed brains.
    ///
    /// @param context the runtime
    /// @return the folder
    static std::filesystem::path brains_folder(void* context) {
        return of(context).user_folder() / std::string(brains_folder_name);
    }

    /// Tells whether a folder is the Workbench copy of Classic: it lies in
    /// Brains/Workbench, and the installed brain of its name is Classic by
    /// its files, which the copy's own files may no longer be.
    ///
    /// @param context the runtime
    /// @param folder the brain's folder
    /// @return true for a Workbench copy of Classic
    static bool classic_copy(void* context, const std::filesystem::path& folder) {
        const std::filesystem::path brains = brains_folder(context);
        const std::filesystem::path workbench =
            brains / std::string(oa::data::brain_library::workbench_folder_name);
        if (folder.parent_path().lexically_normal() != workbench.lexically_normal())
            return false;
        try {
            std::string error;
            const std::optional<InstalledBrain> installed =
                read_installed_brain(brains, oa::platform::path_to_utf8(folder.filename()), error);
            if (!installed)
                return false;
            std::vector<oa::sim::brains::PackageFile> files;
            files.reserve(installed->files.size());
            for (const auto& [path, bytes] : installed->files)
                files.push_back({path, bytes});
            return oa::sim::brains::package_is_classic(files);
        } catch (const std::exception&) {
            return false;
        }
    }

    /// Reads a brain's folder.
    ///
    /// @param folder the folder
    /// @param[out] error why it was not read
    /// @return the brain; nothing when `error` is set
    static std::optional<InstalledBrain>
    read_brain(void* /*context*/, const std::filesystem::path& folder, std::string& error) {
        return read_installed_brain(
            folder.parent_path(), oa::platform::path_to_utf8(folder.filename()), error
        );
    }

    /// Applies a seat's level and options to a brain.
    ///
    /// @param context the runtime
    /// @param installed the brain
    /// @param seat the setup's seat
    /// @param[out] resolved the seat as the brain plays it
    /// @param[out] error why the brain does not offer them
    /// @return false when it does not
    static bool resolve(
        void* context,
        const InstalledBrain& installed,
        const BrainLabSeat& seat,
        ResolvedSeat& resolved,
        std::string& error
    ) {
        return resolve_seat(
            installed, seat_choice(installed, seat), of(context).difficulty_names(), resolved, error
        );
    }

    /// Seats new code in place of a seat's, with what the old code saved.
    ///
    /// @param context the runtime
    /// @param seat the seat, from 0
    /// @param installed the new code
    /// @param resolved its level and options
    /// @param classic_calls the code is given Classic's calls
    /// @return what came of it
    static BrainLabReseated reseat(
        void* context,
        uint8_t seat,
        const InstalledBrain& installed,
        const ResolvedSeat& resolved,
        bool classic_calls
    ) {
        Runtime& runtime = of(context);
        std::vector<oa::sim::brains::PackageFile> files;
        std::vector<oa::sim::brains::OptionValue> options;
        std::vector<oa::sim::brains::NetworkFile> networks;
        oa::sim::brains::SeatSpec spec =
            seat_spec(seat, installed, resolved, files, options, networks);
        spec.classic_calls = classic_calls;
        const oa::sim::brains::ReloadOutcome outcome =
            oa::sim::brains::reload_brain(*runtime.match_, spec);
        BrainLabReseated result;
        result.saved = outcome.saved;
        result.saved_bytes = outcome.saved_bytes;
        result.error = outcome.seated.error;
        if (outcome.seated.result != oa::sim::brains::SeatResult::seated)
            result.failure = seat_failure(outcome.seated);
        result.playing = oa::sim::brains::brain_seated(*runtime.match_, seat);
        // The notice of a seat handed to the built-in player is the game's.
        if (!result.playing)
            runtime.brain_lab_unseated_ = outcome.seated;
        return result;
    }

    /// Keeps a reloaded seat's name, version, level, log and stop.
    ///
    /// @param context the runtime
    /// @param seat the seat, from 0
    /// @param installed the code
    /// @param resolved its level and options
    /// @param outcome what seating it came to
    static void reseated(
        void* context,
        uint8_t seat,
        const InstalledBrain& installed,
        const ResolvedSeat& resolved,
        const BrainLabReseated& outcome
    ) {
        Runtime& runtime = of(context);
        const uint32_t tick = runtime.match_->state().game.tick;
        runtime.brain_seat_id_[seat] = installed.manifest.id;
        runtime.brain_seat_version_[seat] = resolved.version;
        runtime.brain_seat_level_[seat] = resolved.level;
        try {
            runtime.brain_logs_[seat].line(
                tick,
                "reloaded " + resolved.version + ", save " + std::string(save_word(outcome.saved))
            );
        } catch (const std::exception&) {
            // The seat's log is a note; the reload stands without it.
        }
        const bool stopped = !outcome.failure.empty();
        runtime.brain_seat_stopped_[seat] = stopped;
        runtime.brain_stop_tick_[seat] = stopped ? tick : 0;
        runtime.brain_stop_text_[seat] = outcome.failure;
        if (stopped)
            runtime.report_unseated_brain(
                seat, installed.manifest.name, runtime.brain_lab_unseated_
            );
    }

    // -- The setup screen ----------------------------------------------------

    /// Returns the skirmish's map, or the first one a match can play.
    ///
    /// @param context the runtime
    /// @return the map; empty when none is installed
    static std::string first_map(void* context) {
        Runtime& runtime = of(context);
        const auto& maps = runtime.eligible_map_names_;
        const std::string& map = runtime.skirmish_settings_.map_name;
        if (std::find(maps.begin(), maps.end(), map) != maps.end())
            return map;
        return maps.empty() ? std::string() : maps.front();
    }

    /// A map's terrain file while it is read.
    struct Terrain {
        Runtime* runtime{};           ///< the runtime whose files hold a base map's
        std::vector<uint8_t> bytes{}; ///< a pack map's file, read whole; empty for a base map
        std::string path{};           ///< the file's path in the game's files
    };

    /// Reads a range of a map's terrain file: from the pack map's bytes when
    /// they were read, else from the game's files.
    ///
    /// @param context the Terrain
    /// @param path the file
    /// @param offset where the range starts, in bytes
    /// @param[out] out where it is copied
    /// @param size its bytes
    /// @return false when fewer are there
    static bool
    read_terrain(void* context, const char* path, uint32_t offset, void* out, uint32_t size) {
        const Terrain& terrain = *static_cast<const Terrain*>(context);
        if (out == nullptr)
            return false;
        if (!terrain.bytes.empty()) {
            if (offset > terrain.bytes.size() || size > terrain.bytes.size() - offset)
                return false;
            std::memcpy(out, terrain.bytes.data() + offset, size);
            return true;
        }
        if (path == nullptr)
            return false;
        try {
            return terrain.runtime->assets_.read_chunk(
                path, offset, std::span<uint8_t>(static_cast<uint8_t*>(out), size)
            );
        } catch (const std::exception&) {
            return false;
        }
    }

    /// Reads the game palette the pictures and the seats' colours use.
    ///
    /// @param context the runtime
    /// @return the palette; nothing when it cannot be read
    static const std::optional<oa::PaletteBytes>& palette(void* context) {
        Runtime& runtime = of(context);
        if (!runtime.brain_lab_palette_read_) {
            runtime.brain_lab_palette_read_ = true;
            try {
                runtime.brain_lab_palette_ = load_active_palette(runtime.assets_);
            } catch (const std::exception& error) {
                std::cerr << "open-annihilation: brain lab: map previews: " << error.what() << '\n';
            }
        }
        return runtime.brain_lab_palette_;
    }

    /// Reads a map: its name, players and size, its start positions, its
    /// size in squares and its picture. A base map's files are read from the
    /// game's files; an installed pack map's from its folder, without
    /// mounting it, its settings the played mod's own when the mod has them,
    /// as a match would show them.
    ///
    /// @param context the runtime
    /// @param map the map, as the skirmish map list names it
    /// @return what was read
    static BrainLabMap read_map(void* context, const std::string& map) {
        Runtime& runtime = of(context);
        BrainLabMap read;
        std::unique_ptr<fit::MapFiles> files;
        std::shared_ptr<const std::vector<uint8_t>> mod_settings;
        oa::data::map_pack::MapEntry entry;
        const PackMap* pack = runtime.pack_map(map);
        if (pack != nullptr) {
            const std::string_view title = runtime.pack_map_title(*pack);
            read.title = title.empty() ? pack->name : std::string(title);
            if (const BaseMapSummary* kept = runtime.pack_map_mod_summary(*pack)) {
                read.size = kept->size;
                read.players = kept->players;
            } else {
                read.size = pack->size;
                read.players = pack->players;
            }
            entry.stem = pack->stem;
            entry.title = pack->title;
            entry.description = pack->description;
            entry.size = pack->size;
            entry.players = pack->players;
            entry.files = pack->files;
            mod_settings = runtime.mod_map_settings(pack->stem);
        } else {
            for (const BaseMapSummary& summary : runtime.base_map_summaries_) {
                if (summary.name != map)
                    continue;
                read.title = summary.title;
                read.size = summary.size;
                read.players = summary.players;
            }
        }
        const std::string base = "maps/" + map;
        Terrain terrain{&runtime, {}, base + ".tnt"};
        try {
            if (pack != nullptr)
                files = fit::folder_map_files(pack->folder, entry, pack->id);
            std::optional<std::vector<uint8_t>> settings;
            if (mod_settings)
                settings = *mod_settings;
            else if (files)
                settings = files->read(base + ".ota");
            else if (
                std::optional<oa::AssetData> found = runtime.assets_.read_if_present(base + ".ota")
            )
                settings = std::move(found->bytes);
            if (settings)
                read_starts(*settings, read);
            if (files)
                if (std::optional<std::vector<uint8_t>> bytes = files->read(terrain.path))
                    terrain.bytes = std::move(*bytes);
        } catch (const std::exception& error) {
            std::cerr << "open-annihilation: brain lab: map " << map << ": " << error.what()
                      << '\n';
        }

        // The size in squares, from the terrain file's header, and the
        // picture, drawn as the map browser draws a base map's card.
        const oa::formats::tnt::MapFileReader file{
            &terrain, [](void* open, uint32_t offset, void* out, uint32_t size) {
                return read_terrain(
                    open, static_cast<const Terrain*>(open)->path.c_str(), offset, out, size
                );
            }
        };
        oa::formats::tnt::RadarPicture radar;
        const bool sized = oa::formats::tnt::load_radar_picture(
            file, radar, &read.squares_wide, &read.squares_high
        );
        if (!sized || read.squares_wide <= 0 || read.squares_high <= 0) {
            read.squares_wide = 0;
            read.squares_high = 0;
        } else if (palette(context)) {
            previews::PreviewHost host;
            host.context = &terrain;
            host.read_map = read_terrain;
            host.palette = &*palette(context);
            previews::PreviewCache cache(1, brain_lab_preview_pixels);
            previews::PreviewRequest request;
            request.key = map;
            request.source = previews::PreviewSource::base;
            request.map = map;
            std::ignore = cache.ask(request);
            cache.pump(host, 1);
            if (const previews::Thumbnail* thumbnail = cache.ask(request);
                thumbnail != nullptr && thumbnail->width == brain_lab_preview_pixels &&
                thumbnail->height == brain_lab_preview_pixels)
                read.picture = thumbnail->rgba;
        }
        return read;
    }

    /// Reads a map's start positions for every count of seats, each from the
    /// schema a match of that count plays.
    ///
    /// @param settings the map's settings file
    /// @param[in,out] read the map
    static void read_starts(const std::vector<uint8_t>& settings, BrainLabMap& read) {
        const oa::formats::ota::ParseResult parsed = oa::formats::ota::parse(
            std::string_view(reinterpret_cast<const char*>(settings.data()), settings.size())
        );
        if (!parsed.ok() || !parsed.metadata)
            return;
        for (std::size_t seats = 0; seats < read.starts.size(); ++seats) {
            std::vector<brain_lab_setup::Start>& starts = read.starts[seats].emplace();
            const oa::formats::ota::Schema* schema = oa::formats::ota::select_multiplayer_schema(
                *parsed.metadata, static_cast<int32_t>(seats)
            );
            if (schema == nullptr)
                continue;
            for (const oa::formats::ota::StartPosition& position : schema->start_positions)
                starts.push_back({position.index, position.x, position.z});
        }
    }

    /// Returns the names of the loaded sides.
    ///
    /// @param context the runtime
    /// @return the names, in side order
    static std::vector<std::string> sides(void* context) {
        const auto& table = of(context).side_table_;
        std::vector<std::string> names;
        for (uint32_t side = 0; side < table.count; ++side)
            names.emplace_back(table.sides[side].name);
        return names;
    }

    /// Returns the colour a seat will have: the colour of its number
    /// (build_brain_lab), from the game palette.
    ///
    /// @param context the runtime
    /// @param seat the seat, from 0
    /// @return the colour; nothing without a palette
    static std::optional<oa::ui::kit::Colour> seat_colour(void* context, std::size_t seat) {
        const std::optional<oa::PaletteBytes>& colours = palette(context);
        if (!colours || seat >= OA_PLAYER_COUNT)
            return std::nullopt;
        const std::optional<std::array<uint8_t, 3>> entry =
            palette_entry(*colours, std::size_t{hud::colour_dot_index(static_cast<uint8_t>(seat))});
        if (!entry)
            return std::nullopt;
        return oa::ui::kit::Colour{(*entry)[0], (*entry)[1], (*entry)[2]};
    }

    /// Returns the name of an installed brain and of its level.
    ///
    /// @param context the runtime
    /// @param id the brain
    /// @param level the level's id; empty for the first
    /// @return the names, the level's empty when the brain has no such
    ///     level; nothing when the brain is not installed
    static std::optional<BrainLabBrainName>
    brain_name(void* context, std::string_view id, std::string_view level) {
        std::optional<BrainLabBrainName> name;
        for (const auto& installed : of(context).installed_brains().brains) {
            if (installed.manifest.id != id)
                continue;
            name.emplace().name = installed.manifest.name;
            for (const auto& offered : installed.manifest.levels) {
                if (level.empty() || offered.id == level) {
                    name->level = offered.name;
                    break;
                }
            }
        }
        return name;
    }

    // -- The game's shell ----------------------------------------------------

    /// Returns a stored preference.
    ///
    /// @param context the runtime
    /// @param key the preference
    /// @return its value; empty when it is not stored
    static std::string preference(void* context, std::string_view key) {
        const auto& values = of(context).preference_values_;
        const auto kept = values.find(std::string(key));
        return kept == values.end() ? std::string() : kept->second;
    }

    /// Stores a preference and saves the preferences.
    ///
    /// @param context the runtime
    /// @param key the preference
    /// @param value its value; empty takes it away
    static void keep_preference(void* context, std::string_view key, const std::string& value) {
        Runtime& runtime = of(context);
        if (value.empty())
            runtime.preference_values_.erase(std::string(key));
        else
            runtime.preference_values_[std::string(key)] = value;
        runtime.preferences_dirty_ = true;
        runtime.save_preferences();
    }
};

void Runtime::destroy_brain_lab(BrainLabDesk* desk) noexcept {
    delete desk;
}

BrainLabDesk& Runtime::brain_lab() const {
    return *brain_lab_;
}

bool Runtime::brain_lab_running() const noexcept {
    return brain_lab_->running();
}

BrainLabDesk* Runtime::make_brain_lab() {
    using Answers = BrainLabAnswers;
    BrainLabHooks hooks;
    hooks.context = this;
    hooks.game.resources = {"Metal", "Energy"};
    hooks.game.most_seats = brain_lab_most_seats;
    hooks.loaded = [](void* context) { return Answers::of(context).match_ != nullptr; };
    hooks.windowed = [](void* context) { return !Answers::of(context).options_.headless_check; };
    hooks.tick = [](void* context) { return Answers::of(context).match_->state().game.tick; };
    hooks.seed = [](void* context) { return Answers::of(context).brain_match_seed_; };
    hooks.speed = Answers::speed;
    hooks.paused = Answers::held;
    hooks.pause = Answers::pause;
    hooks.menu_open = [](void* context) { return Answers::of(context).match_paused_; };
    hooks.covered = [](void* context) { return Answers::of(context).photo_mode(); };
    hooks.finished = [](void* context) { return Answers::of(context).match_finished_; };
    hooks.decided = [](void* context) {
        return Answers::of(context).match_->outcome() != oa::sim::scenario::Outcome::ongoing;
    };
    hooks.blocked = [](void* context) { return Answers::of(context).match_tick_blocked_; };
    hooks.play = Answers::play;
    hooks.clear_selection = [](void* context) {
        if (Answers::of(context).has_local_selection())
            Answers::of(context).clear_local_selection();
    };
    hooks.menu_free = Answers::menu_free;
    hooks.menu_shown = [](void* context) {
        const Runtime& runtime = Answers::of(context);
        return runtime.screen_ == Screen::main_menu && runtime.match_ == nullptr;
    };
    hooks.start = [](void* context, const BrainLabSetup& setup) {
        return Answers::of(context).start_brain_lab(setup);
    };
    hooks.start_again = Answers::start_again;
    hooks.refuse = [](void* context, std::string_view reason) {
        Answers::of(context).refuse_brain_lab(reason);
    };
    // A watcher sees no title; the end-of-game screen follows.
    hooks.end = [](void* context) {
        Answers::of(context).show_match_outcome(oa::sim::scenario::Outcome::victory);
    };
    hooks.face = Answers::face;
    hooks.read_seats = Answers::read_seats;
    hooks.debt = [](void* context, uint8_t seat) {
        return oa::sim::brains::seat_debt(*Answers::of(context).match_, seat);
    };
    hooks.post = Answers::post;
    hooks.viewed = [](void* context) {
        const Runtime& runtime = Answers::of(context);
        return runtime.watched_player_ >= OA_PLAYER_COUNT
                   ? -1
                   : static_cast<int32_t>(runtime.watched_player_);
    };
    hooks.view = Answers::view;
    hooks.unit_there = [](void* context, uint16_t slot) {
        const oa::World& world = Answers::of(context).match_->state();
        return world.units != nullptr && slot < world.unit_slot_count &&
               world.units[slot].type_index != 0;
    };
    hooks.read_unit = [](void* context, uint16_t slot, uint16_t type, BrainLabUnit& unit) {
        return Answers::of(context).read_brain_lab_unit(slot, type, unit);
    };
    hooks.unit_type = [](void* context, uint16_t slot) {
        const oa::World& world = Answers::of(context).match_->state();
        return world.units == nullptr || slot >= world.unit_slot_count
                   ? std::string()
                   : unit_name_of(world, world.units[slot].type_index);
    };
    hooks.type_name = [](void* context, uint16_t type) {
        return unit_name_of(Answers::of(context).match_->state(), type);
    };
    hooks.marked = Answers::marked;
    hooks.brains_folder = Answers::brains_folder;
    hooks.read_brain = Answers::read_brain;
    hooks.resolve = Answers::resolve;
    hooks.package = [](void* context, uint8_t seat) {
        const auto& packages = Answers::of(context).brain_seat_packages_;
        return seat < packages.size() ? packages[seat] : nullptr;
    };
    hooks.copy_files = Answers::copy_files;
    hooks.classic_copy = Answers::classic_copy;
    hooks.reseat = Answers::reseat;
    hooks.reseated = Answers::reseated;
    hooks.first_map = Answers::first_map;
    hooks.read_map = Answers::read_map;
    // The skirmish's Location setting: fixed starts each seat at the start
    // position of its number, random deals them out at the match's start.
    hooks.random_starts = [](void* context) {
        return Answers::of(context).preferences_.skirmish_location == 0;
    };
    hooks.sides = Answers::sides;
    hooks.seat_colour = Answers::seat_colour;
    hooks.brain_name = Answers::brain_name;
    hooks.pick_brain = [](void* context, BrainPickerRequest request) {
        std::ignore = Answers::of(context).open_brain_picker(std::move(request));
    };
    hooks.browse_maps = [](void* context, const std::string& map) {
        std::ignore = Answers::of(context).open_brain_lab_map_browser(map);
    };
    hooks.layer = [](void* context) -> oa::ui::oa_layer::OaLayer& {
        return Answers::of(context).oa_layer();
    };
    hooks.preference = Answers::preference;
    hooks.keep_preference = Answers::keep_preference;
    hooks.key_means =
        [](void* context, std::string_view action, uint32_t sdl_key, uint16_t modifiers) {
            return Answers::of(context).key_means_action(action, sdl_key, modifiers);
        };
    hooks.key_fired = [](void* context, std::string_view action) {
        return Answers::of(context).fired_action(action) != nullptr;
    };
    return new BrainLabDesk(hooks);
}

bool Runtime::open_brain_lab_setup(std::string_view first_brain) {
    if (oa::ui::frontend_dialogs::dialog_count() != 0)
        return false;
    // Another mod's palette may be loaded since the setup last opened.
    brain_lab_palette_read_ = false;
    brain_lab_palette_.reset();
    if (eligible_map_names_.empty())
        discover_first_map();
    return brain_lab().open_setup(first_brain);
}

void Runtime::frame_brain_lab_seat(int32_t seat) {
    if (!brain_lab_running() || photo_mode() || seat < 0 || seat >= OA_PLAYER_COUNT)
        return;
    const oa::World& world = match_->state();
    const auto& slots = match_->world().slots;
    // The part of the picture the panels leave open, in map pixels: the
    // visible map less the rows the seat bar and the dock cover.
    const int32_t width = visible_map_width();
    const int32_t height = visible_map_height();
    const int32_t battlefield_rows = std::max(match_layout_.battlefield_height(), 1);
    const std::array<int32_t, 2> covered = brain_lab().panel_rows();
    const auto map_rows = [&](int32_t pixels) {
        return static_cast<int32_t>(static_cast<int64_t>(pixels) * height / battlefield_rows);
    };
    const int32_t top = match_camera_z_ + map_rows(covered[0]);
    const int32_t bottom = match_camera_z_ + height - map_rows(covered[1]);
    const int32_t left = match_camera_x_;
    uint16_t commander = 0;
    for (std::size_t index = 1; index < slots.size(); ++index) {
        const auto* unit = slots[index].unit;
        const oa::Unit& record = slots[index].record;
        if (unit == nullptr || record.type_index == 0 ||
            static_cast<int32_t>(record.owner_index) != seat ||
            !match_unit_present(static_cast<uint16_t>(index)))
            continue;
        const int32_t x = static_cast<int32_t>(unit->position[0] >> 16);
        const int32_t z = static_cast<int32_t>(unit->position[2] >> 16);
        if (x == 0 && z == 0)
            continue;
        if (x >= left && x < left + width && z >= top && z < bottom)
            return;
        if (commander == 0 && oa::sim::match_runtime::side_commander(world, record))
            commander = static_cast<uint16_t>(index);
    }
    std::optional<std::array<int32_t, 2>> place;
    if (commander != 0) {
        const auto* unit = slots[commander].unit;
        place = std::array<int32_t, 2>{
            static_cast<int32_t>(unit->position[0] >> 16),
            static_cast<int32_t>(unit->position[2] >> 16)
        };
    } else if (selected_map_metadata_) {
        // No commander on the map: the seat's start position.
        int32_t seated = 0;
        for (const oa::Player& player : world.game.players)
            if (player.in_use != 0)
                ++seated;
        if (const oa::formats::ota::Schema* schema =
                oa::formats::ota::select_multiplayer_schema(*selected_map_metadata_, seated)) {
            std::vector<oa::sim::unit_spawn::StartMarker> markers;
            markers.reserve(schema->start_positions.size());
            for (const auto& position : schema->start_positions)
                markers.push_back({1, position.index, position.x, position.z});
            std::array<uint32_t, 3> start{};
            if (oa::sim::unit_spawn::start_position(
                    markers, world.game.players[seat].start_position, start
                ))
                place = std::array<int32_t, 2>{
                    static_cast<int32_t>(start[0] >> 16), static_cast<int32_t>(start[2] >> 16)
                };
        }
    }
    if (!place)
        return;
    // The place in the middle of the open part (the seat bar's rows above
    // it and the dock's below it shift the middle), the whole view held on
    // the map, as the replay viewer frames a player.
    const int32_t middle =
        map_rows(covered[0]) + (height - map_rows(covered[0]) - map_rows(covered[1])) / 2;
    int32_t x = (*place)[0] - width / 2;
    int32_t z = (*place)[1] - middle;
    const auto [map_width, map_height] = shown_map_size();
    const double zoom = match_zoom() > 0.0F ? static_cast<double>(match_zoom()) : 1.0;
    const double visible_x = static_cast<double>(match_layout_.battlefield_width()) / zoom;
    const double visible_z = static_cast<double>(match_layout_.battlefield_height()) / zoom;
    if (map_width > 0 && map_height > 0 && visible_x > 0.0 && visible_z > 0.0) {
        const double on_map = oa::ui::engine_settings::past_map_edge_share(
            oa::ui::engine_settings::ViewPastMapEdge::off
        );
        x = held_camera(x, visible_x, static_cast<double>(map_width), on_map, std::nullopt);
        z = held_camera(z, visible_z, static_cast<double>(map_height), on_map, std::nullopt);
    }
    set_camera_position(x, z, 0);
}

std::size_t Runtime::draw_brain_lab_drawing(
    oa::present::world_renderer::Surface& destination,
    const oa::present::world_renderer::BattlefieldViewport& viewport
) {
    if (match_ == nullptr || !brain_lab().drawing_shown())
        return 0;

    /// What the drawing's hooks draw with.
    struct Painter {
        Runtime* runtime{};                                              ///< the runtime
        oa::present::world_renderer::Surface* destination{};             ///< the frame
        const oa::present::world_renderer::BattlefieldViewport* shown{}; ///< its viewport
        hud::OverlayView view{};              ///< how the order overlays place a point
        bool live{};                          ///< the graphics card draws the battlefield
        float scale{1.0F};                    ///< the frame's pixels to a map pixel
        int thickness{1};                     ///< the pixels a line is thick
        const oa::formats::fnt::Font* font{}; ///< the labels' font; null for none
    } painter;

    painter.runtime = this;
    painter.destination = &destination;
    painter.shown = &viewport;
    painter.live = live_renderer_active();
    painter.scale = painter.live || viewport.scale == 0.0F ? 1.0F : viewport.scale;
    // As thick as the game's one-pixel lines are at the frame's size: one
    // pixel for each 480 rows the window has, with the graphics card, and
    // the view's zoom otherwise.
    painter.thickness = painter.live ? std::max(1, static_cast<int>(match_layout_.height) / 480)
                                     : std::max(1, static_cast<int>(std::lround(painter.scale)));
    painter.view.camera_x = static_cast<int32_t>(viewport.source_x);
    painter.view.camera_y = static_cast<int32_t>(viewport.source_y);
    if (painter.live) {
        painter.view.projection_user = this;
        painter.view.project = [](void* user, const FixedVec3& point) {
            const auto p = static_cast<Runtime*>(user)->live_project_world(
                static_cast<int32_t>(point.x) / 65536.0F,
                static_cast<int32_t>(point.y) / 65536.0F,
                static_cast<int32_t>(point.z) / 65536.0F
            );
            return hud::ScreenPoint{p.x, p.y};
        };
    }
    painter.font = match_label_font();

    BrainLabCanvas canvas;
    canvas.context = &painter;
    canvas.thickness = painter.thickness;
    // A point of the map, on the ground, where the frame shows it.
    canvas.place = [](void* context, int32_t x, int32_t z) {
        const Painter& at = *static_cast<const Painter*>(context);
        const int32_t ground =
            at.runtime->match_->map_height(static_cast<uint32_t>(x), static_cast<uint32_t>(z));
        const FixedVec3 point{x, static_cast<int32_t>(static_cast<uint32_t>(ground) << 16), z};
        const hud::ScreenPoint shown = hud::overlay_project(at.view, point);
        if (at.live)
            return BrainLabScreenPoint{
                shown.x - at.runtime->match_layout_.left, shown.y - at.runtime->match_layout_.top
            };
        return BrainLabScreenPoint{
            at.shown->destination_x +
                static_cast<int32_t>(std::lround((shown.x - hud::kBattlefieldLeft) * at.scale)),
            at.shown->destination_y +
                static_cast<int32_t>(std::lround((shown.y - hud::kBattlefieldTop) * at.scale))
        };
    };
    canvas.line = [](void* context,
                     BrainLabScreenPoint from,
                     BrainLabScreenPoint to,
                     const std::array<uint8_t, 3>& colour) {
        const Painter& at = *static_cast<const Painter*>(context);
        at.runtime->draw_match_line(*at.destination, from.x, from.y, to.x, to.y, colour);
    };
    if (painter.font != nullptr) {
        canvas.measure = [](void* context, std::string_view text) {
            const Painter& at = *static_cast<const Painter*>(context);
            return std::array<int32_t, 2>{
                at.runtime->match_text_width(*at.font, text, at.thickness),
                static_cast<int32_t>(at.font->nominal_height) * at.thickness
            };
        };
        canvas.text = [](void* context,
                         int32_t left,
                         int32_t top,
                         std::string_view text,
                         const std::array<uint8_t, 3>& colour) {
            const Painter& at = *static_cast<const Painter*>(context);
            renderer::Surface drawn{
                at.destination->width, at.destination->height, std::move(at.destination->rgb)
            };
            auto* const kept_target = at.runtime->overlay_target_;
            at.runtime->overlay_target_ = &drawn;
            at.runtime->paint_text(*at.font, left, top, text, colour, at.thickness);
            at.runtime->overlay_target_ = kept_target;
            at.destination->rgb = std::move(drawn.rgb);
        };
    }
    return brain_lab().draw(canvas);
}

} // namespace oa::app
