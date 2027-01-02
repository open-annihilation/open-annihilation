// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Lifetime and loading of a skirmish or a campaign chapter.
//
// A battle on the simulation's side, as the files that bind and run it share
// it: the match's records with `Setup`, which owns them all, the names those
// files use for the simulation's namespaces, and the functions more than one of
// them calls. These sit in oa::kingdoms::app::match_calls, a named internal
// namespace beside runtime_calls: they are the battle's own and no other file
// of the game calls them. A using-directive brings the namespace into
// oa::kingdoms::app, as an anonymous namespace is brought in, so every body
// calls them by their plain names. A function only one file calls stays in that
// file's anonymous namespace, and so does a record only one file uses. This
// header includes what its own declarations need, and each file includes what it
// uses itself. The match_*.cpp files hold what binds the Kingdoms simulation; the
// runtime_*.cpp files that include this header do the job the other game's
// runtime file of that name does. runtime_skirmish_host.cpp and
// runtime_skirmish_start.cpp alone also include runtime_calls.hpp, the menu
// side's header.
#pragma once

#include "battle_message.hpp"
#include "brain_library.hpp"
#include "brain_shadow.hpp"
#include "campaign.hpp"
#include "campaign_save.hpp"
#include "control_box.hpp"
#include "diplomacy.hpp"
#include "game_sound.hpp"
#include "lan.hpp"
#include "leader_board.hpp"
#include "loading.hpp"
#include "map_features.hpp"
#include "match_card.hpp"
#include "match_display.hpp"
#include "match_fixed_view.hpp"
#include "match_keys.hpp"
#include "match_motion.hpp"
#include "match_photo.hpp"
#include "match_radar.hpp"
#include "match_state.hpp"
#include "match_terrain.hpp"
#include "match_types.hpp"
#include "match_walk.hpp"
#include "menu_controls.hpp"
#include "picture_pace.hpp"
#include "prebuilt_base.hpp"
#include "runtime_camera.hpp"
#include "runtime_frame_stats.hpp"
#include "runtime_megamap.hpp"
#include "runtime_shared_views.hpp"
#include "runtime_whiteboard.hpp"
#include "saved_units.hpp"
#include "seat_picture.hpp"
#include "skirmish.hpp"
#include "terrain.hpp"
#include "unit_info_box.hpp"
#include "take_commands.hpp"

#include "oa/app/mutators_memory.hpp"
#include "oa/app/shell/script_save.hpp"
#include "oa/app/shell/sticky_edge.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/base/bytes.hpp"
#include "oa/base/sha256.hpp"
#include "oa/base/threads/parts.hpp"
#include "oa/data/match_rules.hpp"
#include "oa/sim/structure_gifts.hpp"
#include "oa/data/mission_bind.hpp"
#include "oa/data/mutators/loadout.hpp"
#include "oa/data/saves/save_mod.hpp"
#include "oa/data/saves/content_record.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/ota.hpp"
#include "oa/formats/palette_sets.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/kingdoms/app/brain_play.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/audio/music/tracks.hpp"
#include "oa/kingdoms/audio/sound/channels.hpp"
#include "oa/kingdoms/audio/sound/playback.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/core/combat/point.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/game/terrain.h"
#include "oa/kingdoms/core/net.h"
#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/data/content_digest.hpp"
#include "oa/kingdoms/data/defs_effects/animations.hpp"
#include "oa/kingdoms/data/defs_features.hpp"
#include "oa/kingdoms/data/defs_movement.hpp"
#include "oa/kingdoms/data/defs_sides.hpp"
#include "oa/kingdoms/data/defs_sounds.hpp"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/data/defs_units/categories.hpp"
#include "oa/kingdoms/data/defs_units/mission_units.hpp"
#include "oa/kingdoms/data/defs_units/snapshot.hpp"
#include "oa/kingdoms/data/persist/match_sections.hpp"
#include "oa/kingdoms/media/video/display.hpp"
#include "oa/kingdoms/media/video/show.hpp"
#include "oa/kingdoms/netgame/lobby/roster.hpp"
#include "oa/kingdoms/netgame/match_status/reports.hpp"
#include "oa/kingdoms/netgame/match_status/status.hpp"
#include "oa/kingdoms/netgame/match_status/unit_stream.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/netgame/records/delivery.hpp"
#include "oa/kingdoms/netgame/records/setup_records.hpp"
#include "oa/kingdoms/netgame/records/transfer_records.hpp"
#include "oa/kingdoms/netgame/records/unit_records.hpp"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/present/core/sprites.hpp"
#include "oa/kingdoms/present/core/renderer_resources.hpp"
#include "oa/kingdoms/present/core/picture_points.hpp"
#include "oa/kingdoms/present/core/software_backend.hpp"
#include "oa/kingdoms/present/effects/match_emitters.hpp"
#include "oa/kingdoms/present/effects/world_effects.hpp"
#include "oa/kingdoms/present/effects/flames_and_spray.hpp"
#include "oa/kingdoms/present/effects/airborne_particles.hpp"
#include "oa/kingdoms/present/effects/model_emitters.hpp"
#include "oa/kingdoms/present/live.hpp"
#include "oa/kingdoms/present/model/indexed_layers.hpp" // for the card picture test alone
#include "oa/kingdoms/present/model/model_cache.hpp"
#include "oa/kingdoms/present/model/pieces.hpp"
#include "oa/kingdoms/present/model/scene.hpp"
#include "oa/kingdoms/present/model/shot.hpp"
#include "oa/kingdoms/present/model/textures.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/present/scene/frame.hpp"
#include "oa/kingdoms/present/scene/render_profile.hpp"
#include "oa/kingdoms/present/scene/replay.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/present/terrain/sections.hpp"
#include "oa/kingdoms/present/terrain_cache.hpp"
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/kingdoms/present/view/projection.hpp"
#include "oa/kingdoms/session/demo.hpp"
#include "oa/kingdoms/session/recorder.hpp"
#include "oa/kingdoms/sim/ai/knowledge.hpp"
#include "oa/kingdoms/sim/ai/squads.hpp"
#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/combat/flight.hpp"
#include "oa/kingdoms/sim/combat/hits.hpp"
#include "oa/kingdoms/sim/combat/pulses.hpp"
#include "oa/kingdoms/sim/combat/shot_walk.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/combat/trails.hpp"
#include "oa/kingdoms/sim/core/vector_turns.hpp"
#include "oa/kingdoms/sim/core/commands.hpp"
#include "oa/kingdoms/sim/core/effect_slot.hpp"
#include "oa/kingdoms/sim/core/mission_init.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/core/pool.hpp"
#include "oa/kingdoms/sim/core/session.hpp"
#include "oa/kingdoms/sim/core/tick.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/features/events.hpp"
#include "oa/kingdoms/sim/features/objects.hpp"
#include "oa/kingdoms/sim/features/placement.hpp"
#include "oa/kingdoms/sim/features/shore_groups.hpp"
#include "oa/kingdoms/sim/features/update.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/map/minimap.hpp"
#include "oa/kingdoms/sim/map/paths.hpp"
#include "oa/kingdoms/sim/map/search_records.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/goals.hpp"
#include "oa/kingdoms/sim/movement/grades.hpp"
#include "oa/kingdoms/sim/movement/path_grids.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"
#include "oa/kingdoms/sim/movement/path_search.hpp"
#include "oa/kingdoms/sim/orders/build_sites.hpp"
#include "oa/kingdoms/sim/orders/builder_squads.hpp"
#include "oa/kingdoms/sim/orders/builder_tick.hpp"
#include "oa/kingdoms/sim/orders/command_dispatch.hpp"
#include "oa/kingdoms/sim/orders/construction_orders.hpp"
#include "oa/kingdoms/sim/orders/flying_goal.hpp"
#include "oa/kingdoms/sim/orders/formation_span.hpp"
#include "oa/kingdoms/sim/orders/ground_orders.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/nearby_units.hpp"
#include "oa/kingdoms/sim/orders/order_commands.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/orders/order_text.hpp"
#include "oa/kingdoms/sim/orders/placement.hpp"
#include "oa/kingdoms/sim/orders/seat_grids.hpp"
#include "oa/kingdoms/sim/orders/seat_orders.hpp"
#include "oa/kingdoms/sim/orders/squad_slots.hpp"
#include "oa/kingdoms/sim/orders/vtol_build.hpp"
#include "oa/kingdoms/sim/scenario/mission_end.hpp"
#include "oa/kingdoms/sim/scenario/mission_state.hpp"
#include "oa/kingdoms/sim/scenario/scenario_script.hpp"
#include "oa/kingdoms/sim/scenario/victory.hpp"
#include "oa/kingdoms/sim/script/binding.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"
#include "oa/kingdoms/sim/script/machine.hpp"
#include "oa/kingdoms/sim/script/program.hpp"
#include "oa/kingdoms/sim/script/unit_host.hpp"
#include "oa/kingdoms/sim/script/values.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"
#include "oa/kingdoms/ui/console/dialog.hpp"
#include "oa/kingdoms/ui/console/labels.hpp"
#include "oa/kingdoms/ui/console/startup.hpp"
#include "oa/kingdoms/ui/console/unit_commands.hpp"
#include "oa/kingdoms/ui/frontend/messages.hpp"
#include "oa/kingdoms/ui/gui/text_handler.hpp"
#include "oa/kingdoms/ui/hud/battle_widgets.hpp"
#include "oa/kingdoms/ui/hud/commands.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/kingdoms/ui/hud/order_marks.hpp"
#include "oa/kingdoms/ui/hud/radar_frame.hpp"
#include "oa/kingdoms/ui/hud/radar_blips.hpp"
#include "oa/kingdoms/ui/hud/radar.hpp"
#include "oa/kingdoms/ui/hud/radar_setup.hpp"
#include "oa/kingdoms/ui/hud/readout.hpp"
#include "oa/kingdoms/ui/hud/selection.hpp"
#include "oa/kingdoms/ui/hud/unit_card.hpp"
#include "oa/kingdoms/ui/ingame_menus/battle_menus.hpp"
#include "oa/kingdoms/ui/screens_skirmish/room.hpp"
#include "oa/sim/factory_controls.hpp"
#include "oa/platform/job_pool.hpp"
#include "oa/present/model_binding/replacements.hpp"
#include "oa/sim/particles_shared/pool.hpp"
#include "oa/ui/placement_tools/move_formation.hpp"
#include "oa/ui/placement_tools/placement_tools.hpp"
#include "oa/sim/speed_range.hpp"
#include "oa/ui/engine_settings.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <new>
#include <optional>
#include <ostream>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {

/// Moments of a recording kept in memory so a jump back can continue.
struct RecordingKeyframes;

namespace match_calls {

namespace music = audio::music;
namespace pool = sim::core::pool;
namespace units = sim::core::units;
namespace tick = sim::core::tick;
namespace features = data::defs_features;
namespace effects = present::effects;
namespace defs = data::defs_units;
namespace sha = oa::base::sha256;
namespace mission = oa::data::mission_bind;

// The battle room applies the favourite limit to every seat. The marker
// draw precedes both slot draws even when the seats keep their order.
constexpr int32_t skirmish_kind = 2;

constexpr int32_t favourite_units = 150;
constexpr int32_t timeout_seconds = 60;
constexpr KingdomsMatchSettings settings{
    .operations = 0,
    .side = 0,
    .monarch_death = OA_KINGDOMS_MONARCH_DEATH_ON,
    .unit_modulus = favourite_units,
    .multi_timeout_secs = timeout_seconds,
    .random_start_locations = 1,
    .los_on = 1,
    .mapping_on = 1,
    .can_drop_player = 1,
    .allow_cheating = 0,
    .disable_map_script = 1,
    .option_low = 1,
    .option_high = 0,
    .crusades_balance = 0,
    .enemy_side = 1,
    .favorite_units = favourite_units,
};

namespace scenario = sim::scenario;
namespace map_script = scenario::map_script;
namespace outcome = scenario::mission_end;
namespace goals = scenario::victory;
namespace records = netgame::records;
namespace video = media::video;
namespace squads = sim::ai::squads;
constexpr std::size_t occupied_seats = 2;
constexpr int32_t scale = formats::tnt::layout::attribute_cell_pixels;

constexpr uint32_t normal_clock_scale = 30;
// A match can be asked for every unit limit Settings offers.
constexpr int32_t max_seat_units = OA_KINGDOMS_UNIT_MODULUS_MAX;
static_assert(max_seat_units == oa::ui::engine_settings::highest_unit_limit);

/// The slots of a pool with this many units for each seat, the spare one included.
constexpr std::size_t pool_slots(int32_t seat_units) {
    return static_cast<std::size_t>(pool::seat_windows) * static_cast<std::size_t>(seat_units) + 1;
}

// The slots of the largest pool. The references a match gives its previews, models and
// effects start past them, whatever the match's own limit is.
constexpr std::size_t slot_count = pool_slots(max_seat_units);

/// The unit limit the storage of a match is made for. A match at one of the original game's
/// limits keeps the storage of its largest, so the references its saved games and traces hold
/// keep their values.
constexpr int32_t stored_seat_units(int32_t seat_units) {
    return std::max(seat_units, OA_KINGDOMS_RELEASED_UNIT_MODULUS_MAX);
}

/// Order records beyond one for each unit. Kingdoms' queues have no limit; these hold what a
/// player queues.
constexpr uint32_t queued_orders = 8192;

/// The last free order records, which only the orders units give themselves may take.
constexpr uint32_t units_own_orders = 1024;

/// The order records of a match with this many units for each seat, the unused first one included.
constexpr std::size_t order_slots(int32_t seat_units) {
    return pool_slots(stored_seat_units(seat_units)) + 3 + queued_orders;
}

/// Hands out memory that the system has already zeroed and leaves the new entries as they are,
/// so the entries of a large list that no battle uses take no memory. For types whose empty value
/// is all zero bytes.
template <class T>
struct ZeroedMemory {
    static_assert(std::is_trivially_copyable_v<T>);
    using value_type = T;

    ZeroedMemory() = default;

    /// Every one hands out the same memory, whatever type it serves.
    template <class U>
    explicit constexpr ZeroedMemory(const ZeroedMemory<U>&) noexcept {}

    /// Takes zeroed memory for this many entries.
    /// @throws std::bad_alloc when there is no memory left
    [[nodiscard]] T* allocate(std::size_t entries) {
        void* const memory = std::calloc(entries, sizeof(T));
        if (memory == nullptr)
            throw std::bad_alloc{};
        return static_cast<T*>(memory);
    }

    /// Gives memory from allocate back.
    void deallocate(T* memory, std::size_t) noexcept { std::free(memory); }

    /// A new entry is empty already.
    void construct(T*) noexcept {}

    /// Memory from one can be given back to any other.
    template <class U>
    bool operator==(const ZeroedMemory<U>&) const noexcept {
        return true;
    }
};

namespace palettes = formats::palette_sets;

/// A match keeps each palette's software ramp and its optional lookup tables
/// at a fixed address for the lifetime of the corresponding pictures.
struct MatchPalette {
    palettes::Palette colours{};
    palettes::TableSet tables{};
    present::palette::Ramp ramp{};
    present::palette::Set set{};

    /// Reads the palette picture and returns `slot`, or zero when it cannot be read.
    oa_ref32 open(const AssetStore& store, const char* stem, oa_ref32 slot) {
        const auto file = store.read_if_present(std::string("palettes/") + stem + ".pcx");
        if (!file)
            return 0;
        const auto decoded = palettes::palette_from_picture(file->bytes);
        if (!decoded.ok())
            return 0;
        colours = *decoded.value;
        present::palette::bind(colours, tables, ramp, set);
        return slot;
    }

    /// Reads one lookup table beside the palette. Returns zero when there is none.
    oa_ref32 open_table(
        const AssetStore& store,
        const char* stem,
        const char* extension,
        std::span<const uint8_t> palettes::TableFiles::* file_field,
        std::vector<uint8_t> palettes::TableSet::* table_field
    ) {
        const auto file = store.read_if_present(std::string("palettes/") + stem + extension);
        if (!file)
            return 0;
        palettes::TableFiles files{};
        files.*file_field = file->bytes;
        auto decoded = palettes::load_tables(files);
        if (!decoded.ok() || ((*decoded.value).*table_field).empty())
            return 0;
        tables.*table_field = std::move((*decoded.value).*table_field);
        present::palette::bind(colours, tables, ramp, set);
        return 1;
    }
};

/// The move the player draws as a line (ui.move-formations).
struct DrawnMove {
    bool pressed{};    ///< the button that gives a move is down
    bool moved{};      ///< the pointer has gone far enough to draw
    bool right{};      ///< it is the right button
    int32_t press_x{}; ///< where it went down, in the picture's columns
    int32_t press_y{}; ///< and rows
    std::vector<oa::ui::move_formation::Place> line{}; ///< the points drawn, in map pixels
};

/// The page over a chapter's battle that has not begun. It holds the pause.
struct BattleAims {
    /// The filled page, where the screen shows it.
    formats::gui::Widget root{};
    /// The picture's size the page was placed for.
    ui::frontend::profiles::ViewSize placed{};
    uint8_t held{};
};

/// Retains the mission tables, decoded program and script machine across match loading.
struct ChapterLoad {
    std::string player{};
    /// The text of what the mission asks for.
    std::string aims{};
    std::vector<sim::orders::MissionPlacement> placements{};
    std::vector<char> strings{};
    std::vector<const char*> names{};
    std::vector<KingdomsUnit*> placed{};
    std::optional<sim::orders::OrderTextHooks> orders{};
    std::vector<std::span<const int16_t>> build_lists{};
    sim::map::CellHeightHooks heights{};
    ui::console::CommandLine command{};
    const char* command_error{};
    std::size_t map_ticks{};
    std::size_t trigger_hits{};
    std::size_t victory_checks{};
    std::size_t defeat_checks{};
    std::array<std::size_t, 2 * outcome::group_capacity> queries{};
    std::vector<sim::features::MissionFeature> features{};
    std::optional<formats::cob::CobProgram> image{};
    std::optional<sim::script::program::ScriptOwner> owner{};
};

/// The scenario file of a network match and the room its rules need.
struct ScenarioLoad {
    std::vector<uint8_t> file{};
    std::size_t at{}; ///< where the next read starts
    std::vector<sim::scenario::ScenarioType> types{};
    std::vector<sim::scenario::ScenarioUnit> units{};
    std::vector<sim::map::AreaLoadRecord> areas{};
    std::vector<sim::scenario::ScenarioCount> counts{};
    std::vector<sim::map::PackedRule> conditions{};
    std::vector<sim::map::TypedField> actions{};
    sim::scenario::RulePackingStore packing{};
    sim::map::CellHeightHooks heights{};
};

/// A model's wake uses one node per reserved vertex plus a sentinel.
/// Slot zero terminates the free list. All three passes use the same ring.
struct ModelWake {
    effects::WakeStorage storage{};
    static constexpr size_t capacity = std::tuple_size_v<decltype(storage.vertices)>;
    std::array<sim::map::SprayNode, capacity + 2> nodes{};
    oa_ref32 free_head{};

    /// Starts an empty wake for a model.
    ModelWake(oa_ref32 model, oa_ref32 link, oa_ref32 methods) {
        storage.slot.reference = link;
        storage.slot.operations = methods;
        storage.slot.head = 1;
        storage.owner = model;
        storage.buffer = 1;
        nodes[1].next = nodes[1].prev = 1;
    }

    /// Steps the wake over the water and frees the spent points.
    void advance(const sim::map::MapWorld& world) {
        auto& chain = storage.slot.emitter.list;
        sim::map::SprayList list{{}, chain.sentinel, static_cast<int32_t>(chain.count)};
        (void)sim::map::map_step_spray_list(
            list, nodes.data(), static_cast<int32_t>(nodes.size()), free_head, world
        );
        chain.count = static_cast<uint32_t>(list.count);
    }
};

/// Each smoking model or feature owns a ten-puff ring and one sentinel.
struct ModelSmoke {
    static constexpr uint32_t capacity = 10;
    effects::SmokeStorage storage{};
    std::array<effects::ParticleNode<effects::SmokePuff>, capacity + 1> nodes{};
    effects::MatchEmitters emitters{nullptr, &storage.slot.emitter, {}, {nodes, 0, 1}, {}};

    /// Starts an empty puff ring under the emitter link.
    ModelSmoke(oa_ref32 link) {
        storage.slot.reference = link;
        storage.slot.operations = static_cast<oa_ref32>(effects::ParticleOperations::smoke);
        storage.slot.emitter.cap = capacity;
        storage.slot.head = 1;
        nodes[0].next = nodes[0].previous = 1;
    }
};

/// Blood sprayed by a wounded unit (fifty drops) or by a flying piece of one
/// (a hundred): its drops after the sentinel in slot one and the unit's three
/// blood colours. The store holds views of the storage beside it and of the
/// match's point buffer, so a spray never moves.
struct ModelSpray {
    static constexpr uint32_t wound_capacity = 50;
    static constexpr uint32_t piece_capacity = 100;
    static constexpr uint32_t colour_count = 3;
    std::unique_ptr<effects::ParticleNode<effects::SprayParticle>[]> nodes{};
    std::array<uint32_t, colour_count> colours{};
    effects::SprayStore store{};
    effects::SprayEmitter emitter{};

    ModelSpray(const ModelSpray&) = delete;
    ModelSpray& operator=(const ModelSpray&) = delete;

    /// Starts an empty spray in the unit's blood colours.
    /// @param capacity most drops in the air at once
    /// @param definition the bleeding unit's type
    /// @param vertices the match's projected points, one for each drop
    ModelSpray(
        uint32_t capacity,
        const KingdomsUnitDef& definition,
        std::span<effects::ParticleVertex> vertices
    )
        : nodes(std::make_unique<effects::ParticleNode<effects::SprayParticle>[]>(capacity + 1)),
          store{{{nodes.get(), capacity + 1}}, vertices, colours} {
        const uint32_t blood[colour_count] = {
            definition.blood_1, definition.blood_2, definition.blood_3
        };
        emitter.construct(store, capacity, blood);
    }
};

/// The picture the processor keeps of a unit drawn from the model an
/// installed graphics pack gives it: an index plane and a height plane, and
/// the display's texture of the first. It is drawn again only when what it
/// shows has changed.
struct PackPicture {
    /// The index plane, then the height plane, each of the picture's size.
    /// The texture borrows the first, so the bytes move only as they grow.
    std::vector<uint8_t> planes{};
    present::core::Picture image{}; ///< its size, hotspot and key; no reference
    int32_t width{};                ///< the columns the model takes of it
    int32_t height{};               ///< and the rows
    oa_ref32 texture{};             ///< the display's texture of the index plane
    oa_ref32 palette{};             ///< the ramp the texture shows it in
    const uint8_t* bound{};         ///< where the planes were when the texture took them
    /// What the planes were drawn from, folded to one number; 0 for nothing.
    uint64_t drawn_from{};
    uint64_t pose{};          ///< the pose the frame last recorded, folded to one number
    uint64_t pose_revision{}; ///< the frame that pose was first recorded in
};

/// How the display mixes one rectangle, as the walk left it.
struct PackMix {
    decltype(KingdomsSoftwareBackend::blend_enabled) blend{};
    decltype(KingdomsSoftwareBackend::weighted_blend) weighted{};
    decltype(KingdomsSoftwareBackend::key_enabled) keyed{};
    decltype(KingdomsSoftwareBackend::index_key) index_key{};
    decltype(KingdomsSoftwareBackend::sample_key) sample_key{};
};

/// What the walk knows of one unit a graphics pack gives the model of, kept
/// until the next walk for the draws that show it (draw_pack_model,
/// draw_pack_shadow).
struct PackDraw {
    uint32_t mesh{};                         ///< its place among the frame's meshes
    PackPicture* kept{};                     ///< the unit's picture
    const MatchPalette* colours{};           ///< its side's colours and tables
    const MatchPalette* building{};          ///< the colours of the glow over its construction
    present::core::PicturePoint at{};        ///< where its position lies, frame pixels
    present::core::PicturePoint shadow_at{}; ///< and where its shadow's does
    PackMix body{};
    PackMix shadow{};
    PackMix glow{};
    uint8_t opacity{255};
    uint8_t shadow_opacity{};
    uint8_t glow_opacity{};
    /// The glow over its construction, as the frame recorded it
    /// (present::scene::record_shimmer); null where it has none.
    const oa::formats::gaf::RenderedFrame* glow_picture{};
    bool shows_body{};   ///< the walk reached its body
    bool shows_shadow{}; ///< and its shadow
    uint8_t detail{1};   ///< frame pixels to each of the picture's
    bool filter{};       ///< a coarser picture is smoothed
    bool doubled{};      ///< its cached pieces are drawn at twice the size and halved
    bool tints{};        ///< the heights up to `cut` take the water's colours
    bool erases{};       ///< the heights up to `cut` do not show
    uint8_t cut{};
};

/// Keeps each instance's private points paired with its type's shared geometry.
struct MatchModel {
    std::unique_ptr<ModelWake> wake{};
    std::unique_ptr<ModelSmoke> smoke{};
    std::unique_ptr<present::model::ModelState> state{};
    present::model::LoadedGeometry* geometry{};
    /// Its pose as the battle's own view last showed it, which a shot aims at.
    /// The pieces in `state` are posed by the player's picture. It goes with
    /// `state`.
    present::model::HeldPose held{};
    /// Its pose of the model an installed graphics pack gives it, once a
    /// frame has drawn it so. It goes with `state`.
    std::unique_ptr<present::model::DrawnPose> drawn{};
    /// The picture the processor keeps of it so drawn. It goes with `state`,
    /// back to the match's spare ones (Setup::pack_spare).
    std::unique_ptr<PackPicture> pack{};
    /// The last frame drew it on the card, from a pack's model or its own, so
    /// the game's own picture of it was counted as drawn and was not.
    bool own_picture_skipped{};

    /// Resolves the script's piece numbers and the owning model's local links,
    /// in the pose the battle plays by.
    sim::script::calls::PieceTable table() {
        auto pose = drawn_table();
        pose.links.vertices = [](void* context, oa_ref32 link) -> const KingdomsPoint* {
            auto& model = *static_cast<MatchModel*>(context);
            return present::model::held_points(
                model.held, *model.state, link, model.geometry->pieces()
            );
        };
        return pose;
    }

    /// The same in the pose the player's picture last gave it, for drawing.
    sim::script::calls::PieceTable drawn_table() {
        sim::script::calls::PieceLinks links{};
        links.context = this;
        links.piece = [](void* context, oa_ref32 link) {
            return &static_cast<MatchModel*>(context)->state->piece(link);
        };
        links.model = [](void* context, oa_ref32 link) -> const KingdomsModelNode* {
            auto hooks = static_cast<MatchModel*>(context)->geometry->pieces();
            return &hooks.node(hooks.context, link);
        };
        links.vertices = [](void* context, oa_ref32 link) -> const KingdomsPoint* {
            return static_cast<MatchModel*>(context)->state->points.at(link).get();
        };
        links.model_vertices = [](void* context, oa_ref32 link) {
            auto hooks = static_cast<MatchModel*>(context)->geometry->pieces();
            return hooks.vertices(hooks.context, link);
        };
        return {state->pieces, links};
    }
};

// The game and its references live together. The unit pool uses one-based byte
// positions. Each seat owns one info slot, including the missing-player seat.
struct ShotLayer {
    // The renderer temporarily draws into the first quarter of this picture.
    std::array<uint8_t, 512 * 512> bytes{};
    present::model::ShotPicture picture{};
};

/// One sentinel followed by enough nodes for all rings of the largest loaded wave.
struct WaveEmitter {
    effects::ParticleChain list{};
    std::vector<effects::ParticleNode<effects::CircleParticle>> nodes{};
    effects::ParticleStore<effects::CircleParticle> store{};
};

/// Hail keeps byte links into a bounded ring, including a live sentinel.
struct HailSpray {
    effects::ParticleEmitter emitter{};
    std::vector<effects::ParticleNode<effects::HailParticle>> nodes{};
    std::vector<oa_ref32> recycled{};
    effects::ParticleRange<effects::HailParticle> store{};

    /// The ring node a link names.
    auto& node(oa_ref32 link) { return nodes.at((link - store.base) / sizeof(nodes.front())); }

    /// The sentinel's link, which ends a walk.
    oa_ref32 end() const { return emitter.head; }

    /// The first live piece's link, or the sentinel's.
    oa_ref32 first() { return successor(end()); }

    /// The link after this one.
    oa_ref32 successor(oa_ref32 link) { return node(link).next; }

    /// The hail piece a link names.
    auto& record(oa_ref32 link) { return node(link).particle; }

    /// Takes a piece out of the ring and keeps its node for reuse.
    void erase(oa_ref32 previous, oa_ref32 link, oa_ref32 next) {
        node(previous).next = next;
        node(next).previous = previous;
        recycled.at(store.available++) = link;
        --emitter.count;
    }
};

/// Which of the two buttons the game knows a mouse button stands for.
enum class GameButton : uint8_t {
    none, ///< a button the player's layout gives no work there
    left,
    right
};

/// What one press of a mouse button is for, as the player's layout has it.
struct PressRoles {
    GameButton field{GameButton::none}; ///< on the battlefield, the radar and the panels
    GameButton build{GameButton::none}; ///< on a build button: left adds, right removes
    bool selects_type{false};           ///< the press selects the type under the pointer
    bool jumps{false};                  ///< the press takes the view to a place on the radar
    bool known{false};                  ///< the button went down and has not come up
};

struct Setup {
    AssetStore& artwork;
    std::unique_ptr<MatchState> owned_state;
    KingdomsPlayerInfo (&info)[OA_KINGDOMS_PLAYER_RECORD_COUNT];
    KingdomsNetPlayerSetup seat_setup{};
    KingdomsGame& game;
    sim::core::phases::CycleSnapshots& snapshots;
    scenario::mission_state::Mission& selected;
    scenario::ScriptSchema schema{.header = {skirmish_kind}};
    KingdomsMatchSettings rules{settings};

    /// Makes the storage that holds one entry for each unit slot, once the match's
    /// unit limit is known and before anything takes a pointer into it.
    ///
    /// @param seat_units the units each seat may have
    void size_pool(int32_t seat_units);

    // Sized by size_pool, like every array below that is said to follow the pool.
    std::vector<KingdomsUnit> slots{};
    std::vector<uint16_t> hot{};
    /// The units the last picture drew, which are the ones that get a shape mark.
    std::vector<uint16_t> drawn_units{};
    /// Poses the units of a picture, several at once. It starts with the first
    /// picture that has units enough, and is null where one thread does it all.
    std::unique_ptr<oa::platform::job_pool::Pool> pose_pool{};
    /// The models pose_pool poses, which holds its memory between pictures.
    std::vector<const KingdomsUnit*> posing{};
    std::vector<sim::orders::PlotMark> radar{};
    data::defs_sides::SideTable sides{};
    data::defs_movement::MovementTable movement{};
    sim::movement::ClassPassability passability{};

    struct PathStorage {
        std::vector<uint32_t> words{};
        std::vector<sim::features::ShoreGroups> sites{};
        sim::features::ShoreClusters groups{};
        sim::orders::MotionSiteLists lists{};
    };

    sim::orders::BuilderGather builder_nearby{};
    std::array<KingdomsUnit*, sim::orders::k_nearby_unit_limit> builder_units{};

    /// The start and shore sites a builder may choose from.
    sim::orders::BuildSiteTables builder_sites() const {
        const auto view = [](const sim::movement::PathShoreList& samples) {
            const auto live = samples.storage.first(static_cast<size_t>(samples.count));
            if (live.empty())
                return sim::orders::BuildSiteSpan{};
            return sim::orders::BuildSiteSpan{live.data(), live.data() + live.size()};
        };
        return {view(starts), view(sites)};
    }

    std::array<PathStorage, data::defs_movement::move_class_count> class_paths{};
    std::array<uint32_t, sim::orders::k_placement_cell_limit> border{};

    /// The build yard grid over one movement class.
    sim::orders::YardGrid yard(const PathStorage& paths_for_class) const {
        return {game.map_tiles_x, game.map_tiles_y, paths_for_class.words.data()};
    }

    sim::movement::PathGridHooks path_hooks{};
    defs::UnitTable types{};
    MatchTypes active_types{};
    std::vector<KingdomsUnitDef> definitions{};
    data::defs_sounds::SoundClassTable sounds{};
    std::unique_ptr<GameSound> silent_device{};
    GameSound* sound_device{};
    int32_t order_voice{-1}; ///< Sound class selected by sing, or the unit's own when negative.
    audio::sound::SoundHooks alerts{};
    int32_t alarm_deadline{};
    int32_t attack_deadline{};
    audio::sound::PlaybackState playback{};
    audio::sound::PlaybackHooks audio_hooks{};
    // Impacts, map events and order replies all choose their sample on the
    // tick's stream, even when muted. Nothing draws from this word: it is
    // only read back from the Resume account of a file an earlier engine
    // build wrote.
    uint32_t impact_seed{1};
    std::vector<float> sound_weights{};
    data::defs_effects::AnimationCache animations{};
    data::defs_effects::ExplosionClasses explosions{};
    effects::SprayState spray{};
    effects::SplashEmitter splash{};
    effects::ParticleChain smoke{};
    std::array<effects::ParticleNode<effects::SplashParticle>, effects::splash_capacity + 1>
        spots{};
    std::array<effects::ParticleNode<effects::SmokePuff>, effects::smoke_capacity + 1> puffs{};
    std::array<sim::map::TerrainVertex, effects::splash_capacity> splash_vertices{};
    effects::MatchEmitters emitters{&splash, &smoke, {spots}, {puffs}, splash_vertices};
    /// The playfield, in the map pixels the view shows of it.
    present::core::PictureRect play_area{};
    /// The view's pan and zoom, once the player's choices are known.
    std::unique_ptr<MatchCamera> camera{};
    /// Photo mode's hold on the battle's picture and its clock; empty outside it.
    std::unique_ptr<PhotoScene> photo{};
    /// When a group's key also moves the view onto the units it selected.
    oa::ui::engine_settings::GroupKeysCentre group_keys_centre{
        oa::ui::engine_settings::GroupKeysCentre::never
    };
    /// The group of the last group key, or 0 when the next press starts again.
    int group_key_squad{};
    /// The time of the last group key, in steady-clock milliseconds.
    uint64_t group_key_ms{};
    /// Show keys on buttons. Off draws the panels as they are.
    bool show_keys_on_buttons{false};
    /// Build cards: the card beside the build picture under the pointer.
    bool build_cards{false};
    /// Double-click selects the unit's type on screen, or across the map.
    oa::ui::engine_settings::DoubleClickSelects double_click_selects{
        oa::ui::engine_settings::DoubleClickSelects::on_screen
    };
    /// Battle panels grow in whole pixels with the window, up to twice.
    bool hud_scaling{false};
    /// The pointer is free until the player chooses Capture or Sticky.
    oa::ui::engine_settings::WindowEdge window_edge{oa::ui::engine_settings::WindowEdge::free};
    /// Edge stickiness in tenths. It holds only while Window edge is Sticky.
    uint32_t edge_stickiness{10};
    /// A single-player battle keeps playing when the window loses focus.
    oa::ui::engine_settings::FocusLost focus_lost{oa::ui::engine_settings::FocusLost::keep_playing};
    /// This battle's pause was set because the window lost focus.
    bool focus_held{false};
    /// Escape let a captured pointer go until the next battlefield click.
    bool edge_waiting{false};
    /// The next battlefield click only brings the window back.
    bool swallow_focus_click{false};
    /// What each mouse button that is down was pressed for, by the number chords give it.
    std::array<PressRoles, 6> presses{};
    /// The pointer last moved or pressed for a finger or a pad, not for a mouse.
    bool pointer_made{false};
    /// The key that opened the typed line, by its position, until it comes up. What it
    /// types while it is held is not the player's text.
    uint16_t line_key{};
    /// The side panel as drawn, before HUD scaling enlarges it.
    int32_t side_x{};
    int32_t side_y{};
    int32_t side_w{};
    int32_t side_h{};
    /// The bottom bar as drawn, before HUD scaling enlarges it.
    int32_t bar_x{};
    int32_t bar_y{};
    int32_t bar_w{};
    int32_t bar_h{};
    /// Whole pixels per panel pixel. One leaves the panels as they were drawn.
    int panel_scale{1};
    /// This field release selects the hovered unit's type.
    bool field_double_click{false};
    /// What Window edge Sticky remembers between frames.
    oa::app::StickyEdge window_sticky{};
    float sticky_x{};
    float sticky_y{};
    bool sticky_seen{false};
    /// How far the turned view reaches past the play area, in the pixels of the
    /// view from above; none while the view is not turned.
    std::optional<present::core::PictureRect> turned_reach{};
    TurnedSight turned_sight{};  ///< the sight the turned view was last drawn with
    bool picked_drawn_ground{};  ///< the last turned pick found the ground the picture shows
    bool turn_failed_as_asked{}; ///< the turned frame a check has fail was asked for
    bool told_turn_failed{};     ///< the report names a turned view that could not be drawn
    bool told_view_kept{};       ///< the report names a view kept, until another is drawn
    /// The card scene draws the view from above without a graphics pack's
    /// shaders at this zoom and further out: the renderer that runs them had
    /// no room for it, or failed, which refuses every zoom. 0 for none.
    float shaders_refused_zoom{};
    /// The card scene draws the view from above without the sea at this zoom
    /// and further out: drawing the sea had no room, or failed, which refuses
    /// every zoom. 0 for none. A pack's failure does not set it.
    float water_refused_zoom{};
    bool told_water_failed{}; ///< the report names a sea that could not be drawn from above
    std::unique_ptr<ui::hud::Radar> battle_map{};
    ui::hud::RadarLoad radar_load{};
    MatchRadar radar_images{};
    MegamapState megamap{};
    WhiteboardState whiteboard{};
    SharedCameras shared_cameras{};
    /// The other machines' mana (ui.resource-panel).
    SharedManaFigures shared_mana{};
    /// What the shared backends ask about this game's pictures, with the match's
    /// palettes. The display reads it, so it outlives the display.
    present::scene::KingdomsRenderProfile profile{};
    ui::hud::RadarMinimapContext minimap_context{};
    std::optional<MatchSoftware> software{};
    std::vector<std::unique_ptr<ShotLayer>> shot_layers{};
    size_t next_layer{};
    MatchPalette effect_colours{};
    /// The terrain's and the markers' samples of the map opened over the battlefield.
    std::array<present::palette::Ramp, 2> opened_map_ramps{};
    MatchPalette logo_colours{};
    MatchPalette cursor_colours{};
    ui::gui::TextHooks message_text{};
    RadarRenderer radar_device{};
    present::view::ViewRadarHooks view_radar{};
    ui::hud::BattleView battle{game};
    // The preview has its own unit immediately beyond the pool's one-based references.
    ui::hud::DragView selection{.ghost_slot = static_cast<oa_ref32>(slot_count + 1)};
    // The marks of queued orders drawn while Shift is held. Their building
    // preview has its own unit beyond the placement preview's; `marked` is
    // the unit whose marks are being drawn.
    effects::PieceScene order_marks{
        .game = game, .preview_ref = static_cast<oa_ref32>(slot_count + 2)
    };
    const KingdomsUnit* marked{};
    KingdomsUi label_ui{};
    PictureCache battle_fonts{};
    KingdomsTextHandler battle_text{};
    InterfaceLabels battle_labels{};
    /// The words of the languages shown earlier in this match. A line already
    /// on screen may still point at them.
    std::vector<std::unique_ptr<InterfaceLabels>> earlier_labels{};
    bool pointer_received{};
    int32_t window_width{};
    int32_t window_height{};
    present::model::TextureFiles textures{};
    /// The models the installed graphics packs give in place of the game's
    /// own (oa::present::model_binding::Replacements), found as the frames
    /// draw them. `geometry` names their pictures, so it goes first.
    oa::present::model_binding::Replacements replacements{};

    /// Where the packs are read from.
    struct PackSource {
        /// What the player chose for the battle's picture, whether or not
        /// the card draws it; null where no picture is asked for.
        const GroundPicture* player{};
        std::filesystem::path user{}; ///< the player's folder, once a frame was drawn
        std::string map{};            ///< and the map's name
    } packs{};

    /// The name the game's archives give each model a frame looked for a
    /// replacement of, by its root.
    std::map<oa_ref32, std::string> model_archives{};
    /// The units of the frame being recorded that a pack gives the model of,
    /// in the order of their places among its meshes.
    std::vector<PackDraw> pack_draws{};
    /// Pictures of units that are gone, for the next unit a pack gives a
    /// model: the display's texture of one borrows its bytes.
    std::vector<std::unique_ptr<PackPicture>> pack_spare{};
    /// The picture a shadow or a glow is laid from, made anew for each.
    PackPicture pack_scratch{};
    /// The draws of those units, as the display's replay calls them.
    present::scene::PackDraws pack_hooks{};
    /// The cached pieces at twice the size, before they are halved.
    std::vector<uint8_t> pack_doubled{};
    present::model::ModelCache geometry{};
    // One model per live unit and animated feature. Unit slot zero is unused,
    // leaving one model available for the building under the pointer.
    // The storage follows the pool; the count is the largest pool's.
    static constexpr auto model_count = slot_count + OA_KINGDOMS_FEATURE_ANIM_COUNT;
    std::vector<present::model::BuildSlot> build_slots{};
    std::vector<effects::EmitterSlot<effects::ParticleChain>> fires{};
    std::vector<effects::ParticleNode<effects::DamageFlame>> fire_nodes{};
    effects::ParticleStore<effects::DamageFlame> fire_store{};
    std::array<sim::orders::BuildSquadTable, OA_KINGDOMS_PLAYER_COUNT> order_tables{};
    std::array<sim::ai::knowledge::SeatHooks, OA_KINGDOMS_PLAYER_COUNT> ai_hooks{};
    /// What each seat's brain is given, and the parts of the tick it plays.
    std::array<BrainSeat, OA_KINGDOMS_PLAYER_COUNT> brain_seats{};
    sim::orders::VtolBuildHooks named_build{};
    int32_t build_height{};
    std::array<sim::orders::BuilderTickHooks, OA_KINGDOMS_PLAYER_COUNT> builders{};
    std::array<sim::orders::SeatSquadStore, OA_KINGDOMS_PLAYER_COUNT> order_stores{};
    std::array<const sim::ai::knowledge::Knowledge*, OA_KINGDOMS_PLAYER_COUNT> seat_data{};
    std::array<SeatPictureStorage, OA_KINGDOMS_PLAYER_COUNT> picture_storage{};
    std::array<sim::orders::SeatPicture*, OA_KINGDOMS_PLAYER_RECORD_COUNT> build_pictures{};
    std::array<std::optional<sim::ai::knowledge::Knowledge>, OA_KINGDOMS_PLAYER_COUNT> knowledge{};
    std::vector<sim::map::SearchCell> search_cells{};
    std::vector<uint32_t> touched{};
    std::vector<sim::map::SearchNode> search_nodes{};
    std::vector<int32_t> search_heap{};
    std::array<sim::movement::SeatWalk, sim::movement::path_search_seats> seat_walks{};
    std::vector<sim::movement::PathWaypoint> search_probes{};
    std::vector<sim::movement::Motion*> search_motions{};
    std::array<int32_t, OA_KINGDOMS_PLAYER_COUNT> active_paths{};
    features::FeatureFiles feature_files{};
    std::size_t feature_file_count{};
    const formats::tdf::Block* wreck_section{};
    std::array<uint16_t, features::feature_table_limit> wreck_queue{};
    features::FeatureTable scenery{};
    features::FeatureHost feature_host{};
    defs::UnitTable feature_weapons{};
    units::UnitEnv& env;
    sim::combat::Announcements announcements{env};
    sim::orders::IssueOrderHooks activity{};
    sim::movement::PathHooks goals{};
    ui::console::StatusTable labels{};
    std::vector<KingdomsUnit*> candidates{}; ///< follows the pool
    // One patrol scan at a time, at most one reference per unit in the ten seat windows.
    sim::orders::RepairTargetList repairs{};
    std::array<oa_ref32, sim::orders::k_repair_target_limit> repair_units{};
    sim::orders::OrderQueueEnv order_queue{};
    sim::orders::OrderPieceEnv pieces{&order_queue};
    std::array<KingdomsPlayerPool, OA_KINGDOMS_PLAYER_COUNT> pools{};
    // The motions and their free list follow the pool.
    std::vector<units::UnitMotion> motions{};
    std::vector<int32_t> free_motions{};
    std::array<squads::SquadTable, OA_KINGDOMS_PLAYER_COUNT> squads{};
    std::array<squads::SquadLists, OA_KINGDOMS_PLAYER_COUNT> members{};
    // Each squad's room for a whole seat, and the four kinds of navigator, follow the pool.
    size_t member_capacity{};
    std::vector<oa_ref32> member_slots{};
    std::vector<sim::movement::Navigator> paths{};
    std::vector<sim::movement::RemotePath> remote_paths{};
    std::vector<sim::movement::LocalFlyer> local_flyers{};
    std::vector<sim::movement::RemoteFlyer> remote_flyers{};

    /// The flyer moved by another machine that a path reference names, or null.
    sim::movement::RemoteFlyer* remote_flight(oa_ref32 ref) {
        const auto base = paths.size() + remote_paths.size() + local_flyers.size();
        return ref > base ? &remote_flyers.at(ref - base - 1) : nullptr;
    }

    /// Releases a flying order's goal and its slot.
    void drop_flight_goal(oa_ref32 token) {
        order_queue.hooks.release_goal(this, token, 1);
        sim::orders::goal_store_release(goal_store, token);
    }

    // A single active order per unit, two temporary entries and reserved slot zero, so
    // the orders and their goals follow the pool. The two stores are views of them.
    std::vector<sim::orders::KingdomsOrder, ZeroedMemory<sim::orders::KingdomsOrder>> nodes{};
    std::vector<uint8_t> used{};
    sim::orders::OrderStore orders{};
    std::vector<uint8_t, ZeroedMemory<uint8_t>> goal_bytes{};
    std::vector<uint8_t> goal_used{};
    sim::orders::GoalStore goal_store{};

    /// The bytes of a goal's slot.
    uint8_t* goal_slot(oa_ref32 token) { return goal_store.slot(token); }

    using GoalOwner = sim::orders::OrderTarget::Owner;

    /// The order that owns a goal.
    GoalOwner goal_owner(oa_ref32 token) { return goal_store.read<GoalOwner>(token); }

    static constexpr oa_ref32 rectangle_goal = sim::orders::GoalStore::rectangle;
    static constexpr oa_ref32 circle_goal = sim::orders::GoalStore::circle;
    static constexpr oa_ref32 ring_goal = sim::orders::GoalStore::ring;

    /// Whether the goal is a rectangle, a circle or a ring.
    static bool fixed_goal(oa_ref32 kind) {
        return kind == rectangle_goal || kind == circle_goal || kind == ring_goal;
    }

    /// Reads a goal out of its slot.
    template <class Goal>
    Goal read_goal(oa_ref32 token) {
        return goal_store.read<Goal>(token);
    }

    /// Writes a fixed goal for an order and returns its token.
    template <class Goal>
    uint32_t
    store_goal(oa_ref32 token, oa_ref32 kind, sim::orders::KingdomsOrder& order, Goal& goal) {
        goal_store.put_fixed(token, kind, static_cast<oa_ref32>(&order - nodes.data()), goal);
        return token;
    }

    KingdomsUnit* ordered_unit{};
    std::optional<uint32_t> arrived{};

    MatchFormations formations{env, squads, orders};
    sim::visibility::SightHooks sight{};
    sim::visibility::SightQueue queue{};
    std::vector<uint16_t> sight_words{};
    std::vector<sim::map::MapPlot> plots{};
    using RendererQuery = int32_t (*)(int32_t) noexcept;
    RendererQuery renderer_query{present::core::SoftwareBackend::query_value};
    MatchTerrain terrain{plots, sight_words};
    std::vector<KingdomsTerrainTile> sections{};
    /// Uploads a map's sections as they are drawn, where they do not all fit.
    present::terrain_cache::SectionCache ground_cache{};
    std::optional<present::terrain::GroundPalette> indexed_ground{};
    present::terrain::GroundSheet held_sheet{};
    /// The ground picture a load in the order of the map's squares reads last.
    std::optional<uint32_t> last_ground_picture{};
    /// Longest desktop pump whose terrain was already uploaded, in microseconds
    /// of this process's own processor time. frame_microseconds is that kind of
    /// frame. A pump that decodes new sections is timed in slowest_cold_us
    /// against the cold-view budget instead. Another job on the machine does
    /// not add to either figure. The recorded value is that slowest cached
    /// frame, not a percentile.
    uint64_t slowest_tick_us{};
    uint64_t slowest_cold_us{};
    uint32_t cached_pumps{};
    /// The castle budget check read OA_CASTLE_CHECK once at setup.
    bool castle_check{};
    /// The same check uploaded every ground section, for a picture digest.
    bool castle_whole{};
    /// OA_KINGDOMS_POINTER_CURSOR was 1 at setup: each pointer event names the cursor,
    /// and the card of a build picture is told.
    bool pointer_cursor_report{};
    /// The build card drawn since the last picture was told, where that report asks for it.
    std::string build_card_news{};
    oa_ref32 gone_piece_picture{}; ///< the picture slot of a flying piece already replaced
    /// With OA_KINGDOMS_COMBAT set to 1, report weapon scripts and projectile launches.
    bool report_combat{};
    std::array<uint64_t, OA_KINGDOMS_PLAYER_COUNT> shots_fired{}; ///< each seat's, for a bench
    /// The cursor picture that report named last: its sequence and frame.
    std::string reported_cursor;
    int32_t reported_cursor_frame{-1};
    /// Drawn-frame digests at two ticks, empty until that frame has been drawn.
    std::array<uint32_t, 2> castle_picture_tick{};
    std::array<std::array<char, sha::hex_size>, 2> castle_picture_hex{};
    TerrainLoadHooks terrain_hooks{};
    std::optional<AssetData> terrain_file{};
    sim::features::FeatureObjects feature_objects{game};
    MatchPalette ground{}, scenery_colours{};
    std::array<MatchPalette, OA_KINGDOMS_SIDE_SLOT_COUNT> model_colours{}, build_colours{};
    /// The colour-vision stamp the ramps were last painted for. 0 has not been painted.
    uint64_t colour_stamp{};
    std::array<uint8_t, 512 * 512> model_tile{};
    /// The pace of a match with no window to time.
    FixedPace fixed_pace{};
    /// The program's own pace, or the fixed one above.
    PicturePace* pace{&fixed_pace.pace};
    /// The run's performance statistics; null until the shell shows the battle.
    BattleFrameStats* frame_stats{};
    int32_t texture_key{};
    std::vector<const char*> sound_names{};
    std::optional<ChapterLoad> chapter{};
    std::optional<data::persist::SavedGame> resume{};
    /// Set for a match opened from a save, including after the bank is released.
    bool resume_loaded{};
    /// The units no player owns have yet to appear.
    bool wild_due{};
    std::vector<scenario::ScenarioMarker> markers =
        std::vector<scenario::ScenarioMarker>(occupied_seats);
    scenario::ActiveMapScript script{};
    std::optional<ScenarioLoad> scenario{};
    goals::Controller objectives{};
    outcome::EndState end{};
    outcome::EndHooks end_hooks{};
    uint8_t timed_defeat{};
    pool::GodSchedule gods{};
    video::DisplayTables display{};
    video::Countdowns timers{};
    music::MusicPlayer player{};
    std::string_view load_failure{};
    /// Redraws the network loading dialog while the mission services run.
    std::function<void()> show_loading{};
    /// Seats the brains that play the pass which ends the match's start, just
    /// before that pass. It is called once.
    std::function<void()> before_first_pass{};
    uint32_t runtime_seed{1};
    /// Stream of the rolls made while a match loads: water waves, feature
    /// facing and the slots of a mission's own units. It starts at the match
    /// seed and is separate from the tick's stream, which starts there too.
    uint32_t load_seed{1};
    /// Stream of the per-frame redraw rolls. The menus drew from it first: the
    /// order of their music, then the order of the computer players' names.
    uint32_t picture_seed{1};
    /// The view the battle is played by, whatever the player looks at.
    FixedView fixed_view{};
    /// Each plot's countdown to the next sound the player hears from its
    /// feature, and the stream of those sounds. The battle has its own.
    std::vector<uint16_t> heard_features{};
    uint32_t heard_seed{1};
    /// The area bolts in the picture, each with the target it is drawn to.
    std::vector<KingdomsShot> drawn_bolts{};
    // Each model owns a list head. Construction particles share the following slots.
    std::vector<effects::EnergyNode> sparks{};
    effects::EnergyStore energy{{}, 0, {}, runtime_seed, {}};
    // The first slot is the circular list head. A new match has no live sprites.
    std::vector<effects::SpriteNode> sprite_nodes{{1, 1, {}}};
    std::vector<oa_ref32> spare_sprites{};
    effects::WorldSprites world_sprites{{1, sprite_nodes}, 1};
    effects::WorldEffects world_effects{game, explosions, runtime_seed};
    std::vector<present::core::PicturePoint> bolt_points{};
    // A single map visit can return every occupied slot once, so this follows the pool.
    std::vector<const KingdomsUnit*> bolt_targets{};
    tick::MatchClock clock{.runtime_seed = &runtime_seed, .command_line = ""};
    tick::TickHooks hooks{};
    sim::core::walk::WalkHooks walk{};
    std::filesystem::path trace_path{};
    std::ofstream trace{};
    std::ostream* report{};
    std::size_t sampled{};
    std::size_t snapshot_tick{};
    /// Gives the scripted orders due after the ticks played so far. A bounded
    /// run sets it; it is called inside the frame, before each tick.
    std::function<void()> give_due_orders{};
    /// Notes one watched tick for a recording's timeline. Copied from the
    /// picture for the run, and empty otherwise.
    void (*note_tick)(void* context, const Setup& setup){};
    void* note_tick_context{}; ///< passed to `note_tick`
    /// Why a scripted order could not be given. The run stops there.
    std::string order_problem{};
    /// The bounded run keeps ticking once its result would open.
    bool play_past_end{};
    /// Nobody plays the battle: every seat is a computer player's. No order,
    /// selection or defeat is the person's, who watches from the first seat's
    /// view until another is chosen, and who started it says when it ends.
    bool watched{};
    /// The slot last pressed on a watched battlefield, 0 for open ground,
    /// until who watches takes it.
    std::optional<uint16_t> watched_press{};
    /// The seat each unit a spell turned was taken from, by its slot, kept for
    /// a watched battle. Who plays its ticks takes out the ones no longer live.
    std::map<uint16_t, uint8_t> taken_units{};

    /// Draws over the units of a watched battle, once a frame, while the
    /// frame takes the marks of queued orders. Null draws nothing.
    struct WatchedDrawing {
        void* context{};                             ///< passed back to `draw`
        void (*draw)(void* context, Setup& state){}; ///< draws
    } watched_drawing{};

    /// The run plays a number of ticks at any speed, so its finish wait is counted in them.
    bool counted_run{};
    bool presenting{};
    /// Every picture of the next walk is the card's: nothing draws the
    /// recorded battlefield with the processor, so no unit's picture is made.
    bool card_alone{};
    std::optional<formats::gui::Widget> panel_root{};
    /// The panels of the last picture, each with the controls drawn on it.
    std::vector<formats::gui::Widget> drawn_panels{};
    /// Where Repeat and Pause were drawn last, empty when they were not (draw_factory_controls).
    std::array<formats::gui::Widget, 2> factory_buttons{};
    /// The faction screen stem, such as araingame. Empty before the panels load.
    std::string faction_screen{};
    std::unique_ptr<MenuInput> panel_layout{};
    static constexpr size_t normal_cursor = 19;
    std::array<oa_ref32, normal_cursor + 2> cursors{};
    oa_ref32 active_cursor{};
    std::unique_ptr<MenuInput> build_buttons{};
    uint16_t build_owner{};
    formats::gui::Widget build_panel{};
    PictureCache panel_pictures{};
    GroundPicture* picture{};
    bool focused{};
    ui::hud::HudSelection panel_selection{};
    /// The units whose orders the panel shows, each as it last was while it was chosen.
    std::vector<KingdomsUnit> panel_units{};
    ui::hud::PressedLamps pressed_lamps{};
    /// QUEUE of the touch or pad screen gave the armed order its Shift.
    bool overlay_queued{};
    bool trace_failed{};
    tick::MatchStartArgs start{};
    records::StartRoster& roster;
    records::UnitStateCursors state_cursors{};
    records::RecordSession& delivery;
    KingdomsNetSession network{};
    /// Outgoing records, including chat, are written here. The longest fixed record is 299 bytes.
    std::array<uint8_t, 512> session_packet{};
    records::Session session{game, network, env, info, session_packet};
    sim::map::PathSearch search{};
    sim::movement::SearchStores searches{};
    netgame::match_status::ReportTables& reports;
    netgame::match_status::StatusState status{search, searches};

    defs::MissionUnits catalogue{};
    std::vector<uint8_t> snapshot_bytes{};
    defs::UnitSnapshot snapshot{};
    scenario::mission_state::SeatStore seats{};
    scenario::mission_state::EffectSteps effect_steps{};
    sim::combat::ShotPool shots{};
    // Shot records move during compaction. Their emitter references remain stable.
    std::vector<std::unique_ptr<HailSpray>> hail_sprays =
        std::vector<std::unique_ptr<HailSpray>>(sim::combat::ShotPool::capacity);
    std::vector<std::unique_ptr<effects::FlameEmitter>> flames =
        std::vector<std::unique_ptr<effects::FlameEmitter>>(sim::combat::ShotPool::capacity);
    std::vector<WaveEmitter> waves = std::vector<WaveEmitter>(sim::combat::ShotPool::capacity);
    std::vector<oa_ref32> wave_pictures{};
    std::vector<effects::ParticleNode<effects::FlameParticle>> flame_nodes{};
    effects::ParticleStore<effects::FlameParticle> flame_store{};
    sim::features::FeatureEvents feature_events{feature_objects, clock.generator};
    sim::combat::AircraftList aircraft_list{};
    /// What aircraft_list and a larger shot pool are kept in, while a hack asks for them.
    std::vector<KingdomsUnit*> aircraft_room{};
    std::vector<const KingdomsUnit*> met_room{};
    std::vector<KingdomsShot> larger_shots{};
    sim::combat::ShotEnv shot_env{};
    sim::combat::DamageScale damage_scale{};
    sim::combat::ShotWalkHooks shot_hooks{};
    std::vector<KingdomsWeapon> weapons{};
    // Images outlive the per-unit machines. One object and one machine slot
    // per unit, and scratch room for any script the reader accepts.
    std::optional<AssetData> profile_file{};
    std::optional<AssetData> script_file{};
    std::vector<formats::cob::CobProgram> images{};
    present::model::ModelScene scene{display};
    KingdomsSide feature_colours{};
    std::vector<MatchModel> models{}; ///< follows the pool, as the build slots do
    std::array<std::optional<ModelSmoke>, OA_KINGDOMS_FEATURE_ANIM_COUNT> feature_smoke{};
    // A model keeps one spray for its life and a flying piece one for its
    // flight, so the sprays never outnumber the models and pieces together.
    std::vector<std::unique_ptr<ModelSpray>> sprays{};
    // Every spray's drawn points. Sprays are drawn one at a time.
    std::array<effects::ParticleVertex, ModelSpray::piece_capacity> spray_vertices{};
    std::array<sim::map::TerrainVertex, ModelSpray::piece_capacity> spray_points{};
    // Blood drops and ground spots drawn in the latest picture, and the count
    // the point draw under way adds to.
    uint32_t drops_drawn{};
    uint32_t spots_drawn{};
    uint32_t* points_drawn{};
    // The model whose pieces a blood query refreshed last. The piece's vertex
    // reference it reads next belongs to that model.
    MatchModel* posed{};

    struct ScriptSound {
        Setup* match{};
        KingdomsUnit* unit{};
    };

    // One script machine for each slot of the pool.
    std::vector<ScriptSound> script_sounds{};
    std::vector<std::optional<sim::script::UnitHost>> hosts{};
    std::vector<sim::script::UnitScriptSlot> machines{};
    std::array<const char*, formats::cob::ParseLimits{}.max_scripts> names{};
    sim::script::UnitScripts scripts{};
    UnitSession unit_session{env, order_queue, squads, scripts};
    data::persist::UnitSaveHooks saved_units{unit_save_hooks(unit_session)};
    uint32_t cleanup{};
    sim::features::FeatureTable features{game};
    MapFeatures map_features{feature_files, scenery, {}, features, feature_objects};
    /// White pictures of cleared features, by the frame each was made from.
    std::map<const formats::gaf::Frame*, formats::gaf::Frame> whitened_features{};
    std::array<sim::movement::PathShoreSample, sim::movement::path_start_count> start_samples{};
    std::vector<sim::movement::PathShoreSample> site_samples{};
    sim::movement::PathShoreList starts{};
    sim::movement::PathShoreList sites{};
    sim::core::commands::GameSpeed speed{};
    ui::console::MatchCommands commands{delivery};
    ui::frontend::messages::ConsoleSettings console_settings{};
    /// One given name for each unit slot of the pool.
    std::vector<records::GivenName> given_names{};
    /// Nanoseconds the profile clock was moved on instead of waiting.
    uint64_t profile_ahead{};
    /// Nonzero while a poster is drawn, which shows no selection rings.
    int32_t capturing{};
    /// Where posters go while no film folder is chosen.
    std::filesystem::path screenshots{};
    ui::frontend::messages::ExtraGameSettings extra_settings{};
    // Every unit a search can stand on; they follow the pool.
    std::vector<uint16_t> ordinary{};
    std::vector<uint16_t> gates{};
    ui::frontend::messages::InterfaceSettings options{};
    ui::frontend::messages::VisualSettings visual{
        .anti_alias = 1, .draw_shadows = 1, .shading = 1, .unit_redraw_pct = 101
    };
    /// The display rules of the profile in play, read as a frame is drawn.
    oa::data::mod_profile::UiRules view_hacks{};
    /// Building sparkles in a player's colour, by sequence slot and colour
    /// (ui.team-coloured-nanolathe). Their frames' textures stay for the match.
    std::map<std::pair<oa_ref32, uint32_t>, formats::gaf::Sequence> tinted_sparkles{};
    /// The colour of the unit whose sparkles are being drawn, 0xRRGGBB.
    uint32_t sparkle_colour{};
    /// The slots of the last idle builder and the last idle building the cycles of
    /// ui.selection-shortcuts gave; 0 before the first.
    std::array<uint16_t, 2> idle_after{};
    /// What each seat is kept from showing here (ui.player-mute), as mute_ bits.
    std::array<uint8_t, OA_KINGDOMS_PLAYER_COUNT> mutes{};
    /// The count of a self-destructing unit shows over it.
    bool show_countdown{};
    /// Health bars in the five colours of ui.health-bar-colours.
    bool five_health_colours{};
    /// The unit panel names a veteran's level.
    bool show_veteran_level{};
    /// The hacks of the view this battle shows (set_battle_hacks).
    oa::data::mod_profile::UiRules view_rules{};
    /// How often select_opening_monarch still looks for the monarch as the battle opens.
    uint8_t monarch_tries{};
    ui::console::UnitKeys keys{};
    /// The keys above under the player's layout.
    BattleKeys battle_keys{};
    int32_t pending_key{};
    /// A screen a key asked the application to open. Taken after each key.
    BattleAction requested{};
    present::core::CursorDisplay pointer{};
    bool pointer_seen{};
    bool pointer_focused{};
    /// The last pointer event reached the field's command picker, not a panel.
    bool pointer_on_field{};
    /// UnitInfo remembers the last contact over the side panel after the radar clears it.
    uint16_t unit_info_contact{};
    /// Where the box of the word "Paused" stands over the field, while it shows.
    std::optional<present::core::PictureRect> paused_word{};
    std::unique_ptr<MenuInput> battle_controls{};
    bool external_saves{};
    std::unique_ptr<MenuInput> pause_menu{};
    /// A page or another box lies over the battle and its menu, which is then not drawn.
    bool pause_covered{};
    /// The picture being drawn goes behind a message box of the game's own.
    bool behind_message{};
    /// Help from the settings button in the battle menu.
    std::string pause_help{};
    formats::gui::Widget pause_root{};
    std::pair<int32_t, int32_t> pause_shift{};
    std::unique_ptr<MenuInput> exit_menu{};
    formats::gui::Widget exit_root{};
    /// The chapter's aims, until the player starts the battle.
    std::optional<BattleAims> aims{};

    /// What a player with a result does while others play on.
    struct Watching {
        /// The question whether to watch, or the notice that this player must.
        std::unique_ptr<BattleMessage> question{};
        /// The player watches: "Defeat" is gone, and the battle takes the player's input again.
        bool watching{};
    };

    Watching watch{};
    /// The pause under the game information, while it covers the battle.
    std::optional<ui::hud::BattleHold> information_hold{};
    /// The leader board the scorecard key shows.
    LeaderBoardScreen leader_board{};
    /// The diplomacy dialog of a network battle, while it is open.
    std::unique_ptr<DiplomacyScreen> diplomacy{};
    /// The host's control dialog, over the battle menu it was opened from.
    std::unique_ptr<ControlScreen> control{};

    /// @return the open one of the two, or null
    [[nodiscard]] NetworkBox* network_box() const {
        return diplomacy ? static_cast<NetworkBox*>(diplomacy.get()) : control.get();
    }

    /// The figures of one unit type, while their box is open.
    std::unique_ptr<UnitInfoBox> unit_info{};

    /// The console's chat recipients, which the diplomacy dialog shows and sets.
    ui::console::ConsoleDialog console{};
    bool console_recipients{};

    /// The open console line: its edit, the display keys and the frame-rate meter.
    struct ConsoleLine {
        formats::gui::Widget root{};
        std::unique_ptr<MenuInput> menu{};
        ui::console::DisplayKeys keys{};
        ui::hud::ProfileMeters meters{};
        std::string typed{};
    };

    ConsoleLine console_line{};
    /// The release of the press that closed a network box still belongs to it.
    bool network_box_release{};
    tick::MissionSetup load{
        selected,
        schema,
        script,
        gods,
        seats,
        catalogue,
        shots,
        cleanup,
        features,
        starts,
        sites,
        speed,
        pools,
        present::view::render_zero_camera_block
    };
    MatchWalk walk_state{
        env, scripts, info, selected, gods, script, features, types, animations, mod_rules
    };
    // Transformed points, projected points and the assembly workspace.
    std::array<std::byte, 2400 + 1600 + 160> points{};
    std::array<std::vector<uint8_t>, OA_KINGDOMS_PLAYER_COUNT> los{};

    LanRoom* room{};
    /// An online launch fixes the speed: no player may change it. No launch does so yet.
    bool online_speed_fixed{};
    /// The local battle has no network room to keep its recording.
    std::unique_ptr<session::recorder::Recorder> recorder{};
    std::string recording_note{};
    /// The recording this battle shows, when it shows one, and its records' buffer.
    std::optional<session::demo::Playback> recorded{};
    /// Moments of that recording. The same object is on the live battle, so a
    /// jump that drops this match still has them.
    std::shared_ptr<RecordingKeyframes> recording_keyframes{};
    std::vector<uint8_t> recorded_packet{};
    /// A viewer hides the message ring without dropping records from the stream.
    bool hide_recorded_chat{};
    /// The battle follows the display's clock, and not one tick for each frame.
    bool display_clock{};
    /// The speed a recording asked for while no display's clock was followed.
    std::optional<uint8_t> recorded_speed{};
    /// Canonical loadout text recorded with a match save. Empty writes no account.
    std::string mutator_loadout;
    /// The mutators the match plays, which a saved match brings itself. Restart plays them again.
    std::vector<oa::data::mutators::ResolvedMutator> mutators;
    /// The mod recorded with a match save. Empty writes no account.
    std::optional<oa::data::saves::SavedMod> saved_mod;
    /// The rules of the standard hacks this match plays by (play_by_profile), as Total
    /// Annihilation's `Match::rules()` holds them. Every hack is off without a profile.
    oa::data::match_rules::MatchRules mod_rules{};
    /// The structures given lately and those that wait, while
    /// sharing.structure-gift-rate-limit is on. A saved game does not keep them.
    std::unique_ptr<oa::sim::structure_gifts::StructureGiftState> structure_gifts{};
    TakeOrders takes{};
    BaseOffer base_offer{};
    /// Path search work every tick, for all seats together (limits.path-search-budget).
    int32_t search_budget{sim::map::path_search_budget};
    /// Most entries each builder's menu keeps (limits.build-list-entries).
    uint32_t menu_entries{data::defs_canbuild::max_grants};

    /// What the rules above keep beside the game's own records, which a save holds too.
    oa::sim::rule_state::RuleState rule_state{};
    /// The row, grid or ring of buildings being laid, and whether its key is held.
    oa::ui::placement_tools::BuildTool build_tool{};
    bool build_line_held{};
    /// The move being drawn as a line.
    DrawnMove drawn_move{};
    /// Which factories repeat and which are paused (orders.factory-repeat).
    oa::sim::factory_controls::FactoryControls factory_controls{};

    /// Returns the rules above as the simulation reads them, in force for as long as the battle.
    [[nodiscard]] oa::data::match_rules::MatchRulesView rules_view() const noexcept {
        return {.match = &mod_rules};
    }

    /// A defeated host stays as a watcher (network.host-stays-as-watcher).
    bool host_stays_watching{};
    /// The host's lock on the game speed (console.game-speed-range's syncon).
    std::optional<oa::sim::speed::Range> speed_lock{};
    /// The side this match plays. Null is the side the original game ships.
    const oa::data::limits::MapSide* map_side{};
    /// Brains seated for this match. Empty leaves the original computer player.
    std::unique_ptr<BrainMatch, BrainMatchDelete> brain_match{};
    /// The brains that play beside the built-in players, or null.
    std::unique_ptr<BrainShadows, BrainShadowsDelete> brain_shadow{};
    /// A shadow's turn is being played. What it changes is put back after it,
    /// so it starts no unit script and tells nobody.
    bool trial_turn{};
    OwnerStream owner_state{env, goal_store, order_queue, walk, load_failure};

    /// The parsed map, kept so the live picture can sample the sea. Empty
    /// before the terrain loads.
    std::unique_ptr<formats::tnt::Map> sea_map{};
    /// The ground palette as 256 colours of red, green and blue, for that sample.
    std::vector<uint8_t> sea_palette{};
    /// Rings the battle's shots and hits have left on the sea, kept until they fade.
    std::vector<oa::app::LiveStir> sea_stirs{};

    /// Opens the match over the shared players, rules and reports.
    Setup(AssetStore& store, MatchState& state);
    /// Frees the units, pictures, effects and sounds the match holds.
    ~Setup();
    Setup(const Setup&) = delete;
    Setup& operator=(const Setup&) = delete;
};

/// The two build labels are stored as references in the match.
constexpr std::string_view build_labels[] = {"Feb 17 2000", "17:45:38"};

/// A model holds one emitter for construction. Its method slot also
/// distinguishes it from the other kinds released with the model.
enum class ModelEmitter : oa_ref32 { inactive, construction, wake, damage, flame, wave, hail };

constexpr auto fire_base = 2 * Setup::model_count;

constexpr auto smoke_base = 3 * Setup::model_count;

constexpr auto feature_smoke_base = smoke_base + Setup::model_count;

/// Spray references follow the feature smoke slots.
constexpr oa_ref32 spray_base = feature_smoke_base + OA_KINGDOMS_FEATURE_ANIM_COUNT;

/// The shot release call shares one reference space with flame emitters.
///
/// @param state the match, whose shot pool sets how many references each range holds
/// @return the reference before the first wave emitter's
inline oa_ref32 wave_base(const Setup& state) {
    return static_cast<oa_ref32>(state.shots.limit());
}

/// The three attachment ranges keep their identity when the shot pool compacts.
///
/// @param state the match
/// @return the reference before the first hail spray's
inline oa_ref32 hail_base(const Setup& state) {
    return wave_base(state) + static_cast<oa_ref32>(state.shots.limit());
}

/// One map pixel. The two axes travel together so a call cannot exchange them.
struct MapPixel {
    int32_t x{};
    int32_t z{};
};

/// Detached models live in the effect cache. Their picture owners follow the
/// fixed model slots, in the same byte order as the flying blocks.
constexpr oa_ref32 flying_picture_base = 1 + Setup::model_count * sizeof(KingdomsModelObject);

enum class ConstructionKind {
    mobile,
    flying,
    flying_help,
    flying_repair,
    help,
    building,
    repair,
    resurrect,
    flying_resurrect
};

/// The orders that clear features off the map.
enum class FeatureAction { reclaim, reclaim_area, flying_reclaim, flying_reclaim_area };

/// Common queue services for standing orders, movement and mission patrols.
enum class GroundAction {
    stop,
    standing_move,
    standing_fire,
    stance,
    self_destruct,
    paralyze,
    move,
    fly,
    air_standby,
    air_land,
    air_formation,
    air_patrol,
    air_strike,
    strafe,
    bombing,
    evade,
    seek_attack,
    seek_guard,
    follow,
    hover,
    seek_pickup,
    air_pickup,
    air_unload,
    air_step_out,
    air_follow,
    construction,
    pickup,
    unload,
    carried,
    guard,
    park,
    patrol,
    formation,
    wander,
    standby,
    selectable,
    wait,
    watch,
    attack_type,
    special_attack,
    stationary_attack,
    melee,
    suppress,
    chase
};

constexpr uint8_t attack_mode = 3;

constexpr uint8_t unload_mode = 5;

constexpr uint8_t guard_mode = 7;

constexpr uint8_t reclaim_mode = 12;

/// What the report says of a network player before the starts are assigned.
struct NetworkSeat {
    uint8_t index{};
    std::string side;
    std::string definition;
    uint16_t type{};
    uint32_t max_health{};
};

/// The pointer picker and order dispatcher of one gesture, defined below.
struct BattleGesture;

// Defined in match_setup.cpp.

/// The display clock and match load timer have a common origin.
double elapsed(void*);

/// Releases the building's layers and model before reusing the preview unit.
void release_build_preview(Setup& setup, oa_ref32 model);

/// The match whose hooks were given `context`.
Setup& match(void* context);

/// The match behind the software display that `context` points at.
Setup& display_match(void* context);

// Defined in match_story.cpp.

/// The player record a one-based reference names. A reference outside the
/// table ends the program.
KingdomsPlayerInfo* player_info(void* context, oa_ref32 ref);

/// The room's seat services over this match's players, rules and mission.
netgame::lobby::RosterHooks match_roster(Setup& setup);

/// Opens a seat for a player or a computer and names it, with the match's
/// colour and unit limit for that seat.
void name_seat(Setup& setup, uint8_t index, int8_t mode, int8_t side, const char* name);

/// Tells whether a seat holds the units no player owns: its side has no monarch.
///
/// @param setup the match, with its sides loaded
/// @param player one of its seats
[[nodiscard]] bool wild_seat(const Setup& setup, const KingdomsPlayer& player);

/// Takes a wild seat out of the contest: it watches, and no computer player runs it.
///
/// @param[in,out] setup the match
/// @param seat the seat's index
void mark_wild_seat(Setup& setup, uint8_t seat);

/// Opens the seat of the units no player owns, when a unit type asks for some.
///
/// A network room has such a seat already, and so has a saved match that was
/// played with them. Without an empty seat the match is played without them.
///
/// @param[in,out] setup the match, with its types and sides loaded
/// @param room the network room, or null
/// @param resumed the match goes on from a save
void open_wild_seat(Setup& setup, const LanRoom* room, bool resumed);

/// Places the units no player owns, once, on the machine that runs their seat.
///
/// Each stands where its type can move, away from the players. The match's
/// random streams stay where they were.
///
/// @param[in,out] setup a match in play
void place_wild_units(Setup& setup);

/// Mission scripts and builders both submit orders to the active unit queue.
/// Copy each packed point by value before passing its words to the queue.
void issue_match_order(
    void* owner,
    uint8_t script,
    int32_t gate,
    KingdomsUnit& unit,
    KingdomsUnit* target,
    const sim::map::CellPoint* point,
    int32_t count,
    int32_t extra,
    int32_t mode,
    int32_t rectangle,
    const sim::map::CellPoint* first,
    const sim::map::CellPoint* last
);

/// These spell flags are common to the seat AI, order choice and the nearby search.
uint8_t melee_query(void* owner, const KingdomsWeapon& spell);

/// Whether the spell behaviour turns its target to stone.
uint32_t stone_behavior(void* owner, oa_ref32 behavior);

/// Whether the spell turns its target to stone.
uint8_t stone_query(void* owner, const KingdomsWeapon& spell);

/// Whether the spell behaviour freezes its target, along a line or at a distance.
uint32_t freeze_behavior(void* owner, oa_ref32 behavior);

/// Whether the spell freezes its target.
uint8_t freeze_query(void* owner, const KingdomsWeapon& spell);

/// Whether the spell takes over its target's mind.
uint8_t mind_query(void* owner, const KingdomsWeapon& spell);

/// Answers the seat AI's numbered question about a spell: melee, stone, freeze
/// or mind.
uint8_t spell_behavior(void* owner, const KingdomsWeapon& spell, int32_t query);

/// Nearby searches and impacts share the installed damage category table.
int32_t spell_damage(void* owner, const KingdomsWeapon& spell, const KingdomsUnit& target);

/// The unit type a mission script's name stands for, zero for none.
uint16_t mission_type(void* owner, const char* name);

/// The size of an installed file a mission names, zero for a missing one.
int32_t mission_file_length(void* owner, const char* path);

/// The definition of the unit a mission names, null for none.
const KingdomsUnitDef* find_mission_definition(void* owner, const char* name);

/// The heights of the ground under a structure a mission places.
sim::map::CellHeightHooks footprint_heights(Setup& setup);

/// Binds the mission's program and both placement passes to the live match.
void bind_story(Setup& setup);

// Defined in match_scenario.cpp.

/// Prepares the scenario of a network match's map, when the room uses it.
///
/// A map without a scenario, or a room that turned map scripts off, leaves the
/// match with its plain starts.
///
/// @param[in,out] setup match whose rules, map and unit types are chosen
/// @param[out] out line naming the script
/// @return empty on success, otherwise why the script cannot be played
std::string bind_scenario(Setup& setup, std::ostream& out);

/// Places the scenario's units for this machine's seats and runs its first rules.
void start_scenario(Setup& setup);

/// Runs the scenario's rules when a new second of the match has begun.
void run_scenario(Setup& setup);

/// Gives a placed unit the strength and level the scenario sets for its type.
void scale_scenario_unit(Setup& setup, KingdomsUnit& unit);

// Defined in match_load.cpp.

/// Uses the campaign's seat declarations, with additional seats supplied by placements.
std::string
read_chapter(Setup& setup, const Campaign& story, std::string_view source, std::ostream& out);

/// Loads only the map's feature names, in grid index order, and their wrecks.
bool read_features(const AssetStore& store, const formats::tnt::Map& terrain, Setup& setup);

/// Lists the script, model and feature files that the selected units and the map need, as
/// AssetStore lists them. Feature files must still be open.
/// @param store mounted game files
/// @param terrain the battle's map
/// @param mission text of the map's mission, which can place features too
/// @param setup match with its selected units
/// @return the files' folded, '/'-separated names
std::set<std::string> played_files(
    const AssetStore& store,
    const formats::tnt::Map& terrain,
    std::string_view mission,
    const Setup& setup
);

/// Transfer the room's seats to the live store. A watcher contributes to the room
/// total but takes neither a start marker nor a commander in the local match.
std::string take_room(Setup& setup, const ui::screens_skirmish::Battle& room);

/// A brain match's built-in seats are computer seats, on either side.
///
/// The local seat is seated as a human. The computer player runs only for a
/// remote seat, so a built-in seat has to be remote before orders are armed.
/// A scripted seat stays local: its orders are issued for that seat. An empty
/// request, or one the shared parser refuses, leaves the seats just named.
void seat_builtin_computers(Setup& setup, std::string_view brain_match);

/// Opens the empty unit windows. A skirmish also seats its players: the two of
/// a new one, or those a saved one lists. A chapter's seats are named later, by
/// its mission.
/// @param setup match being prepared
/// @param env unit storage the windows are opened in
/// @param fixed_seats true when no room, network or recording chose the players
/// @param chapter true for a campaign mission
/// @param match_seed requested seed, which also draws the computers' names
/// @param saved the save the match goes on from, or null for a new match
void open_pool(
    Setup& setup,
    units::UnitEnv& env,
    bool fixed_seats,
    bool chapter,
    std::optional<uint32_t> match_seed,
    oa::data::save_bank::Bank* saved
);

/// Resolves the map starts through the same script interface as placement.
bool read_marker(
    Setup& setup, const formats::ota::MapMarker& source, uint8_t seat, sim::map::CellPoint& point
);

/// Starts team-mates next to each other (setup.team-start-positions).
/// @param context the match
/// @param shuffled whether the room asks for random starts
/// @param[in,out] seed state of the draws a shuffled order takes
/// @param[out] starts each seat's start, -1 for a seat that takes none
/// @return false without the hack, when the game's own order holds
bool choose_starts(
    void* context,
    bool shuffled,
    uint32_t& seed,
    std::span<int32_t, OA_KINGDOMS_PLAYER_COUNT> starts
);

/// Tells the other players that this machine has loaded, and sends the roster.
uint32_t send_roster(void* context);

/// Rebinds all spans after a definition pass. Weapon slot zero is empty.
void publish_types(Setup& setup);

/// Returns what shares a battle's loading among the machine's processors.
///
/// Each job starts its threads and ends them with the job, so a battle that
/// has loaded keeps none. The OA_DRAW_THREADS environment variable (1 to
/// job_pool::max_threads) sets their number.
///
/// @return empty hooks where one thread does the work
base::threads::PartsHooks load_parts();

/// Returns the threads a battle's work is shared between, the calling one
/// included: what OA_DRAW_THREADS says, or else what suits the machine.
///
/// @return threads, 1 where the calling thread does everything
uint32_t battle_threads();

/// Bind the class grids and the two shoreline lists to the same match.
void bind_class_paths(Setup& setup);

/// Tests the selected type bit in a profile command.
bool profile_member(const ui::console::UnitMask& mask, uint32_t type);

/// Runs the type's own directives with the lock column for the current pass.
void downloadable_profile(Setup& state, std::span<const uint32_t> locks);

// Defined in match_unit_hooks.cpp.

/// The display clock, 30 a second. A fixed replay's clock follows the match: it
/// moves by two for each picture of two ticks, as on a machine that keeps up.
uint32_t display_clock(Setup& setup);

/// The knowledge lists and order choices refer to the same live seat and type.
KingdomsPlayer* unit_owner(void* context, const KingdomsUnit& unit);

/// The definition of a unit's type.
const KingdomsUnitDef* unit_definition(void* context, const KingdomsUnit& unit);

/// What ui.unit-counters prints over a unit's health bar: its load, as the units it
/// carries of the most it can.
/// @param setup the match
/// @param unit one of its units
/// @return the line, empty for a unit that carries none
[[nodiscard]] std::string unit_counter_line(Setup& setup, const KingdomsUnit& unit);

/// The equipped spell's low byte selects a slot in both order paths.
uint32_t chosen_spell(void* owner, const KingdomsUnit& unit);

/// The movement class with this name reference, or null when there is none.
data::defs_movement::MovementClass* movement_class(Setup& state, oa_ref32 name);

/// The types a unit of this definition can build.
std::span<const uint16_t> build_menu(void* owner, const KingdomsUnitDef& def);

/// The same build menu as signed type numbers.
std::span<const int16_t> build_ids(void* owner, const KingdomsUnitDef& type);

/// The unit types in the category a one-based link names.
sim::orders::CategoryTable category_table(void* owner, oa_ref32 link);

/// The seat window includes its last unit even for a seat without computer orders.
sim::map::UnitWindow seat_units(void* owner, const KingdomsPlayer& player);

/// Sound and AI both use the viewer's sight of the unit footprint.
int32_t unit_in_sight(void* context, const KingdomsPlayer& viewer, const KingdomsUnit& unit);

/// Whether `viewer` sees the unit in `slot` through that seat's own sight.
bool brain_sees_unit(void* context, uint8_t viewer, uint16_t slot);

/// Points brains at a loaded match. The caller adds the seats and the mod.
BrainMatchSources brain_sources(Setup& setup);

/// Human and computer orders mark the same formation slot for the next scan.
void set_squad_formation(void* owner, KingdomsPlayer* player, int32_t number, int32_t value);

/// Opens a seat's squads, helpers and orders for the match, and returns the
/// reference of its order table.
oa_ref32 start_orders(void* context, KingdomsPlayer& player);

/// Drops the target of one of the unit's weapon slots.
void clear_target(void* owner, KingdomsUnit& unit, uint32_t slot);

// Defined in match_models.cpp.

/// Locks and releases cached textures through the same device that uploaded them.
present::core::PictureHooks model_picture_hooks(void* context);

/// Opens the pictures each side's units show in stone and in ice, and gives them
/// slots among the models' textures. Features take them from their side as they load.
void bind_model_covers(Setup& setup);

/// Loads the models every weapon throws, so that their textures run from the
/// start of the match, not from the first shot. A model that cannot be read is
/// left out here and refused when it flies.
void load_shot_models(Setup& setup);

/// Connects each live unit to its model and the shared tree of its type.
void bind_models(Setup& setup);

/// Binds the player's installed graphics packs for the frame the world walk
/// is about to record (oa::app::bind_live_picture_replacements), so that the
/// walk finds each unit's replacement model. The renderer the player chose
/// decides what of a pack is held: Software and Hardware 2D hold the models
/// and their pictures alone. The folders are read when that choice changes,
/// not each frame, and a zoomed view, which Software draws, keeps what the
/// chosen renderer holds.
/// @param[in,out] setup the match (Setup::packs)
void bind_model_replacements(Setup& setup);

/// Paints unit and build ramps for the colour-vision mode now in effect.
///
/// Runs once per mode stamp. Only each team's shade indices change. Pictures
/// already on the field take the new samples on their next draw.
///
/// @param[in,out] setup the match
void paint_displayed_colours(Setup& setup);

/// Matches the players' dots of the colour-vision mode to the palette the
/// minimap is shown in. Applying the settings puts back the stock palette's
/// indices, so each picture that uses the dots asks for this first.
void match_minimap_dots(const Setup& setup);

/// Draws each unit's shape cue beside it on the software picture.
///
/// The mark is not written into the unit's texture. A moving army would
/// unpack and pack that texture again for every unit, every frame.
///
/// @param[in,out] setup the match
void stamp_field_marks(Setup& setup);

/// Draws the same marks on the live picture, in that picture's pixels.
///
/// @param setup the match
/// @param[in,out] pixels the picture, one opaque pixel each
/// @param width the picture's width
/// @param height the picture's height
/// @param corner where the picture starts in the view, for a piece of a photo
void stamp_turned_marks(
    Setup& setup,
    std::vector<uint32_t>& pixels,
    int32_t width,
    int32_t height,
    std::array<int32_t, 2> corner
);

/// Returns the draws of units a graphics pack gives the model of, bound to
/// the match (draw_pack_model, draw_pack_shadow).
/// @param setup the match, which outlives the result's use
[[nodiscard]] present::scene::PackDraws pack_draws(Setup& setup);

/// Returns the picture kept of a unit a pack gives the model of, taking one
/// a unit that is gone left behind before making another.
/// @param[in,out] setup the match
/// @param[in,out] model the unit's model
[[nodiscard]] PackPicture& pack_picture(Setup& setup, MatchModel& model);

/// Connects the map and mission definitions to the match's live image and model stores.
void bind_feature_assets(Setup& setup);

/// Resolves the model id supplied by the two model constructors.
MatchModel& match_model(void* owner, oa_ref32 link);

/// The posed model a unit script moves.
sim::script::HostModel script_model(void* owner, oa_ref32 link);

/// Unit scripts and squads both address units within the match's packed pool.
oa_ref32 match_unit_ref(const Setup& state, const KingdomsUnit& unit);

/// The burst describes the front of the flying request. The launcher fills
/// the remaining fields from the unit and the detached model piece.
void launch_script_piece(void* owner, const sim::combat::SpreadBurst& burst);

/// Unit scripts and passenger transfers share the list of world pictures.
void append_sprite(Setup& active, const sim::map::CellPoint& position, oa_ref32 art);

/// Resolve the piece after the viewer's sight test and the model transform.
void script_effect(void* owner, KingdomsUnit& unit, uint32_t piece, int32_t code);

/// Resolves the match from the current display.
void model_bounds(
    Setup& state,
    oa_ref32 root,
    sim::core::battle::AxisVector& low,
    sim::core::battle::AxisVector& high,
    int32_t recurse
);

// Defined in match_sound.cpp.

/// Reads the current seat's sight and audio gate for map and interface sounds.
audio::sound::SoundPlayback match_playback(Setup& active);

/// Terrain impact calls receive the shot environment that scored the contact.
Setup& impact_match(void* context);

/// Plays a shot or impact through the periodic seat's visibility and camera.
int32_t play_at(Setup& active, int32_t index, int32_t channel, const sim::map::CellPoint& pos);

/// Plays a named cue at the point where the passenger enters or leaves.
void play_transfer(void* owner, const char* name, int32_t priority, const sim::map::CellPoint& at);

/// The indexed string belongs to the calling unit's current program.
int32_t play_unit_script_sound(void* owner, uint32_t index, int32_t flags);

/// Resolve class choices on demand, including their registry slot when muted.
data::defs_sounds::MatchSounds match_sounds(Setup& active);

/// Registers a name on first use and returns its match index.
int32_t register_match_sound(void* owner, const char* file);

/// Selects from the same class pools for centred cues and impacts on the map.
void play_category(
    Setup& state,
    int32_t category,
    const char* name,
    int32_t mode,
    int32_t volume,
    const sim::map::CellPoint* position
);

/// Rolls a class's next sound as `play_category` does, without playing it.
void roll_category(Setup& state, int32_t category, const char* name);

/// Plays a sound at centre pan that only this player hears, on their own rolls.
void play_heard_sound(
    void* owner, int32_t category, const char* name, int32_t mode, int32_t volume
);

/// Plays a map or order cue at centre pan.
void play_map_sound(void* owner, int32_t category, const char* name, int32_t mode, int32_t volume);

/// Damage and regular updates share the same animation pool and match services.
void bind_feature_events(Setup& state);

/// Sets fire to a feature as a fire weapon's hit does, for a check's script,
/// and reports its name.
///
/// @param[in,out] state the match
/// @param x the feature's anchor column
/// @param z its anchor row
/// @param out the report
/// @return false when no feature there burns afterwards
bool light_feature(Setup& state, int32_t x, int32_t z, std::ostream& out);

/// Uses the current view and definition storage, which can change during terrain loading.
void tick_map_features(void* owner);

/// Resolves the current motion after the placement code has attached it.
sim::script::values::ValueWorld script_values(void* owner, KingdomsUnit& unit);

/// Run local orders and received script calls on the same unit interpreter.
void start_indexed_script(
    void* owner,
    oa_ref32 ref,
    int32_t index,
    int32_t callback,
    int32_t immediate,
    int32_t count,
    int32_t a,
    int32_t b,
    int32_t c,
    int32_t d
);

/// Combat sends the same four locals as the unit's other named calls.
int32_t start_unit_script(
    void* owner,
    oa_ref32 ref,
    const char* name,
    oa_ref32 callback,
    int32_t immediate,
    int32_t count,
    int32_t a,
    int32_t b,
    int32_t c,
    int32_t d
);

// Defined in match_ground.cpp.

/// Loads the map's ground.
///
/// A map whose sections fit the machine is uploaded now. A larger map keeps a placeholder per
/// referenced section and uploads it when the camera draws it.
void load_sections(
    void* owner,
    const KingdomsTerrainLoad& load,
    std::span<const KingdomsGraphicCell> cells,
    std::span<const formats::tnt::TileAttr>,
    KingdomsTerrainTileSet& tiles,
    std::span<KingdomsTerrainTexel> texels
);

/// Points the match's render profile at the loaded map: its sections, its
/// heights and the sun an installed graphics pack gives it (bind_terrain_light).
void bind_terrain_picture(Setup& state);

/// Reads the sun the installed graphics packs give the loaded map, and lights
/// the match's render profile by it from the next picture on.
void bind_terrain_light(Setup& state);

/// Height byte at a map pixel, or zero off the map.
int battle_height(const Setup& state, MapPixel pixel);

/// Feature under a map cell, or none when the cell is off the map.
uint16_t battle_feature(const Setup& state, present::live::Cell cell);

// Defined in match_paths.cpp.

/// The terrain reader places the outside cell after all padded buckets.
/// Ordinary cells use byte links from the match grid's one-based reference.
sim::map::GridCell* linked_cell(Setup& setup, oa_ref32 ref);

/// Binds how units mark and clear the ground they stand on.
void bind_footprint(Setup& setup);

/// The waypoint path a navigator holds; any other kind ends the program.
sim::movement::Navigator& ground_path(void* object);

/// Gives the path search its nodes, its heap and each seat's window of units.
void bind_seat_search(Setup& active);

/// Orders and speed limits use the formation scan from the start of this tick.
sim::orders::SquadSlot* formation_slots(Setup& state, const KingdomsPlayer& seat);

/// A sliding attack goal takes its pace from the target and its turn rate from the flyer.
sim::orders::FlyingGoalHooks sliding_links(Setup& active);

/// Ground steering and class motion consult the same navigator, even after a
/// waypoint has been reached and removed in this tick.
void bind_waypoints(Setup& setup);

// Defined in match_orders.cpp.

/// Holds an order for a number of ticks.
void sleep_order(void* owner, sim::orders::KingdomsOrder& order, int32_t ticks);

/// Replaces the object an order is bound to.
void clear_order_goal(void* owner, sim::orders::KingdomsOrder& order, int32_t value);

/// Finds the feature a unit can work that lies nearest to it between two corners of the map.
///
/// @param owner the match
/// @param unit the unit, whose seat must see the feature
/// @param from,to the corners; what lies off the map is passed over
/// @param[out] found where the feature stands, written when there is one
/// @return nonzero when there is one
int32_t nearest_feature(
    void* owner,
    KingdomsUnit& unit,
    const sim::map::CellPoint& from,
    const sim::map::CellPoint& to,
    sim::map::CellPoint& found
);

/// Construction uses the same scripts, terrain and occupancy as placement.
void bind_build_completion(Setup& state, sim::orders::ConstructionHooks& calls);

/// The three references on a type use the live spell table.
const KingdomsWeapon& order_spell(void* owner, oa_ref32 ref);

/// Binds the weapon slot questions and changes a ground order asks for.
void bind_slot_changes(sim::orders::GroundOrderHooks& hooks);

/// Lets a building's weapons choose their targets again.
void refresh_structure(void* owner, KingdomsUnit& actor);

/// Apply a local hit through the shared combat and record services.
void submit_local_hit(
    void* owner,
    KingdomsUnit& builder,
    KingdomsUnit& subject,
    int32_t amount,
    int32_t kind,
    int32_t heading
);

/// Complete the builder's current product, including cancellation.
void complete_product(void* owner, KingdomsUnit* builder, KingdomsUnit* subject, int32_t mode);

/// Charge the worker's seat and send completion or reclaim through the match.
int32_t advance_construction(void* owner, KingdomsUnit& worker, KingdomsUnit& target, float work);

/// Fixed flight destinations construct an empty unit callback.
sim::movement::GoalHooks point_links();

/// Construction and transport failures both respect the local chat level.
void unit_chatter(void* owner, KingdomsUnit& actor, const char* key);

/// Flying builders and carriers both test the cells under the incoming unit.
int32_t check_landing_cells(
    void* owner,
    const KingdomsUnitDef& def,
    int32_t allowed,
    uint32_t cells,
    int32_t mode,
    int32_t moving
);

/// Draws the construction spark at one end of a builder's energy beam.
void emit_build_effect(void* owner, uint32_t machine, int32_t direction, int32_t sequence);

/// A flyer's definition, seat and motion, as the flight steps read them.
sim::movement::UnitLinks flight_links(void* owner, KingdomsUnit& actor);

/// Sets the height a flying goal keeps above the ground.
void flight_altitude(void* owner, sim::orders::OrderTarget& goal, int32_t height);

/// Starts flight for both construction orders and navigation orders.
void begin_order_flight(
    void* owner, KingdomsUnit& actor, sim::orders::KingdomsOrder&, int32_t third, int32_t fourth
);

/// Measures the bearing from a flyer to its next destination.
uint32_t flight_heading(void*, const sim::map::CellPoint& from, const sim::map::CellPoint& to);

/// Takes a free order from the match's queue. `bytes` is the size of an order.
sim::orders::KingdomsOrder* take_match_order(void* owner, uint32_t bytes);

/// A unit's place in its formation, with its seat, definition and first order.
sim::orders::FormationView formation_view(Setup& state, const KingdomsUnit& unit);

/// Ground and flight orders write the same packed order in the match store.
void construct_match_order(
    void* owner, sim::orders::KingdomsOrder& piece, const sim::orders::OrderSpec& spec
);

/// Chooses the order script for a command given to a unit, at a target or a
/// point; zero for none.
uint8_t choose_match_script(
    void* owner,
    uint32_t code,
    KingdomsUnit& actor,
    KingdomsUnit* other,
    const sim::orders::OrderPoint* point,
    uint32_t last
);

/// Attack and evasion both construct their flight goals in the queue's byte store.
void* flight_point(
    void*, void* bytes, sim::orders::KingdomsOrder& order, const sim::map::CellPoint& point
);

/// Builds the sliding goal for a moving target.
void* flight_seek(
    void*,
    void* bytes,
    sim::orders::KingdomsOrder& order,
    const sim::map::CellPoint& point,
    const sim::map::CellPoint& step
);

/// Transfers the newly allocated goal to the active order.
void attach_flight_goal(void* owner, sim::orders::KingdomsOrder& piece, void* goal);

/// Tells the other players which of a unit's activities changed.
void send_order_activity(void* owner, KingdomsUnit& unit, uint8_t mask, uint32_t mode);

/// Withdraws a unit from the formation totals without changing its squad membership.
void leave_formation(void* owner, KingdomsUnit& unit);

/// Collects repair and construction candidates for both ground and flying patrols.
std::span<const oa_ref32> patrol_targets(
    Setup& active,
    KingdomsPlayer& seat,
    KingdomsUnit& actor,
    const sim::map::CellPoint& center,
    int32_t radius
);

/// Runs one tick of one order and returns what the order queue does with it.
using OrderRoutine = int32_t (*)(Setup&, KingdomsUnit&, sim::orders::KingdomsOrder&, uint32_t);

/// Finds the routine of the orders with this handler.
/// @param labels the registered orders
/// @param handler handler of the order's script
/// @return the routine, or null when no order with this handler has one
[[nodiscard]] OrderRoutine
order_routine(const ui::console::StatusTable& labels, uint32_t handler) noexcept;

/// Runs one tick of an order by the handler its script names.
int32_t order_handler(
    void* owner,
    uint32_t handler,
    KingdomsUnit* unit,
    sim::orders::KingdomsOrder& order,
    uint32_t flags
);

/// Each live goal starts with the kind and the slot of its owning order.
void bind_order_goals(Setup& setup);

// Defined in match_construction.cpp.

/// Runs one tick of a build, help or repair order and returns what the order
/// queue does with it.
int32_t construction_order(
    Setup& state,
    KingdomsUnit& unit,
    sim::orders::KingdomsOrder& order,
    uint32_t flags,
    ConstructionKind kind
);

// Defined in match_feature_orders.cpp.

/// Runs one tick of an order to clear a feature or an area of them, and returns
/// what the order queue does with it.
int32_t feature_order(
    Setup& state,
    KingdomsUnit& unit,
    sim::orders::KingdomsOrder& order,
    uint32_t flags,
    FeatureAction action
);

// Defined in match_ground_order.cpp.

/// Runs one tick of a standing, movement, combat or patrol order and returns
/// what the order queue does with it.
int32_t ground_order(
    Setup& state,
    KingdomsUnit& unit,
    sim::orders::KingdomsOrder& order,
    uint32_t flags,
    GroundAction action
);

// Defined in match_owner_stream.cpp.

/// Prints live units at placement and replay end. A traced network game
/// records each owner update, including those batched in the same datagram.
std::optional<std::size_t> report_units(
    Setup& state, const char* stage, std::ostream& out, const KingdomsPlayer* owner = nullptr
);

/// Sums up the live units in one line, so a network game, its other machines
/// and a recording of it can be compared. It covers what every machine holds
/// alike once the units are at rest: the owner, slot, type, whole position and
/// the facing as it is sent. Health is left out: a unit's owner sends it only in
/// the unit's turn for a full state, so another machine's copy is often behind.
/// A dying unit is not live: its owner removes a monarch at once, and the other
/// machines show it falling first.
std::string unit_digest(const Setup& state);

/// The match's hooks for a sender's unit-state stream, bound to its live units.
netgame::match_status::UnitStreamHooks owner_stream(Setup& active);

/// Broadcasts the commanded seat after its live units have stepped.
void send_owner_state(void* context, KingdomsPlayer& player);

// Defined in match_death.cpp.

/// The script host, motion and order queues all observe the same activity byte.
void bind_activity(Setup& setup);

/// Unit links and movement goals can refer to a slot before its numbered record is visited.
void bind_saved_units(Setup& setup);

/// The same kill record path serves offline play, incoming deaths and pool teardown.
void bind_death(Setup& setup);

// Defined in match_victory.cpp.

/// Local result checks and placement replies consult the same end conditions.
goals::Controller& current_victory(Setup& active);

/// Resolves a seat's player record for the victory rules.
sim::core::session::SeatInfoHooks victory_seats(Setup& active);

/// The first sixteen references name victories, the next sixteen defeats.
goals::Condition& objective_at(Setup& state, oa_ref32 ref);

/// Both local conversion requests report the original unit to the mission before placement.
uint32_t convert_unit(void* owner, KingdomsUnit& unit, KingdomsPlayer& target, int32_t);

/// Hands over the units whose wait is over: shared structures under
/// sharing.structure-gift-rate-limit and a silent player's units.
void hand_over_units(void* owner);

/// Places the unit another machine gave to a seat here, from the record that machine sent.
void receive_unit(
    void* owner, KingdomsUnit& unit, KingdomsPlayer& target, std::span<const uint8_t> bytes
);

/// Binds the players' status reports, their countdowns and the end of the match.
void bind_player_status(Setup& setup);

// Defined in match_playback.cpp.

/// Fills the battle issue tables from the match stores.
///
/// The visible-unit list is rebuilt every frame, in headless and windowed
/// matches alike, so the tables that picking and selection read are filled
/// with it. Drawing reads the same tables and stays in the desktop refresh.
/// @param[in,out] active match whose battle view receives the tables
void fill_battle_issue_tables(Setup& active);

/// Feeds the recording to the step that receives a network match's records.
/// Nothing is sent: the recorded players are not there to answer.
void bind_playback(Setup& setup);

/// Runs a recording on towards `LiveBattle::run_ahead_to` without drawing it,
/// and clears that tick once the battle is there or can go no further.
/// @param[in,out] battle a battle that shows a recording and has not been drawn
/// @param whole runs all of it now; else a tenth of a second's worth, so that
///     the window goes on answering
void run_recording_ahead(LiveBattle& battle, bool whole);

// Defined in match_start.cpp.

/// Binds the match start: the map's grid, the load services, sight, the
/// terrain, the scripts and the drawing. Calls the four parts below in order;
/// each reads what the parts before it bound.
void bind_start(Setup& setup, const formats::tnt::KingdomsMap& map);

// Defined in match_start_world.cpp.

/// Binds the map's grid, the movement pools and sight.
void bind_world(Setup& setup, const formats::tnt::KingdomsMap& map);

// Defined in match_start_services.cpp.

/// Finds the explosion each weapon makes on a hit, on land and on water or lava.
/// The match does it once for every weapon, because a weapon can strike without
/// being fired: a dying unit's blast is one. The explosion classes and the
/// weapons must be loaded.
void bind_weapon_explosions(Setup& setup);

/// Binds the load services for features, unit types, effects, sounds and radar pictures.
void bind_services(Setup& setup);

// Defined in match_start_terrain.cpp.

/// Binds the terrain, its colours and the shroud, then the path search and console services.
void bind_terrain(Setup& setup);

// Defined in match_start_session.cpp.

/// Binds seat orders, unit placement, the session, the map script, the drawing
/// and the hooks the match clock calls.
void bind_session(Setup& setup);

// Defined in match_sides.cpp.

/// Keeps the unit types of the sides in play, in the order every player numbers them.
void filter_types(Setup& setup, const AssetStore& store, const defs::LoadContext& context);

/// Switches from the installed directory to the active sides. Keep the directory
/// digest separate, since mission type numbers only exist after selection.
bool select_types(
    Setup& setup, const AssetStore& store, const defs::LoadContext& context, std::ostream& out
);

// Defined in match_live.cpp.

/// The animation the battle draws at the pointer.
std::string_view shown_cursor(Setup& state);

// Defined in runtime_effects.cpp.

/// The smoke of the model or burning feature a smoke link names.
ModelSmoke& attached_smoke(Setup& state, oa_ref32 link);

/// The blood spray a spray link names.
ModelSpray& model_spray(Setup& state, oa_ref32 link);

/// Starts a spray in the unit's blood colours in the first free slot.
oa_ref32
make_spray(void* owner, uint32_t capacity, const KingdomsUnitDef& definition, uint32_t colours);

/// A wound sprays along the blood piece's direction, five draws a drop on the tick's stream.
void emit_spray(
    void* owner,
    oa_ref32 link,
    int32_t count,
    const sim::map::CellPoint& point,
    const sim::map::CellPoint& direction
);

/// A flying piece sprays on random headings, four draws a drop on the tick's stream.
void place_spray(void* owner, oa_ref32 link, uint32_t count, const sim::map::CellPoint& position);

/// Drops fall under the match's gravity and leave spots where they land above the sea.
uint8_t step_spray(Setup& state, oa_ref32 link);

/// Destroys the spray with its drops.
void release_spray(Setup& state, oa_ref32 link);

/// Adds puffs to the smoke no unit owns, as falling hail and a shot's trail make them.
/// @param[in,out] state the match
/// @param count puffs asked for
/// @param point place in the world, in 16.16 units
/// @param period ticks each picture stays, or zero for the usual eight
/// @param dark nonzero for dark smoke
/// @param steam nonzero for steam
void spawn_shared_smoke(
    Setup& state,
    uint32_t count,
    const sim::map::CellPoint& point,
    int32_t period,
    uint8_t dark,
    uint8_t steam
);

/// Draws every puff of one smoke ring, oldest first.
/// @param[in,out] state the match
/// @param chain the ring's links
/// @param nodes its puffs, by one-based slot
void draw_smoke_ring(
    Setup& state,
    const effects::ParticleChain& chain,
    std::span<const effects::ParticleNode<effects::SmokePuff>> nodes
);

/// Steps the match's smoke and splashes and drops those that have ended.
bool advance_smoke(Setup& state, effects::MatchEmitters& emitters);

/// Wake references follow the construction slots, in the same model order.
ModelWake& model_wake(Setup& state, oa_ref32 link);

/// Reserve one independently owned emitter and the head of its circular list.
void launch_flame(Setup& state, KingdomsShot& shot, const KingdomsFlameWeapon& behavior);

/// Follow the projectile's attachment through pool compaction.
effects::FlameEmitter& flame_emitter(Setup& state, oa_ref32 ref);

/// Resolve the model and its animation pool before inserting at the tail.
void emit_fire(
    Setup& active,
    KingdomsModelObject& model,
    oa_ref32 slot,
    const KingdomsPoint& point,
    int32_t variant
);

/// Draw the flame only when one of its two endpoints is in sight.
void draw_flame(Setup& state, const KingdomsShot& shot);

/// Side, feature and spell pictures share a single archive directory.
oa_ref32 animation(Setup& state, const char* file, const char* name);

/// Art references are one-based byte positions in the match's picture list.
void bind_wave_pictures(Setup& state, defs::WeaponAssets& assets);

/// The operation table selects the pulse and any bolt that precedes the rings.
std::optional<sim::combat::WaveImpact> wave_impact(defs::BehaviorKind kind);

/// The pulse and picture visit the same units in terrain order.
sim::combat::BeamHooks beam_area(Setup& state);

/// Line and area spells share the camera, drawing device and caster's muzzle.
void draw_bolt(Setup& state, const defs::WeaponAssets& assets, const KingdomsShot& shot);

/// Moves the shots in flight as drawing them does in Kingdoms: the near
/// end of a line-of-sight bolt moves to its caster's weapon, and a wandering
/// spell settles on the ground. Drawing itself leaves the shots alone.
void step_viewed_shots(Setup& state);

/// Starts a hail spell's falling pieces for a shot that has just left the unit.
void launch_hail(
    Setup& state,
    const KingdomsHailBehavior& hail,
    KingdomsShot& shot,
    const KingdomsUnit& unit,
    const KingdomsWeaponSlot& slot,
    const sim::combat::LaunchSite& site
);

/// Binds the hail spell's burst, step and draw to the match.
void bind_hail(Setup& setup);

/// Points a cursor at one frame of an animation.
void start_animation(Setup& state, KingdomsFeatureCursor& cursor, oa_ref32 art, int32_t frame);

/// Loads side animations and connects live models to the shared particle pool.
void bind_model_effects(Setup& setup);

/// Flight art and attached flames follow their world hotspot above the posed
/// model. Only the attached emitter blends in the air. Shot shadows stay below.
void draw_effect(
    Setup& state,
    const formats::gaf::Frame* frame,
    present::core::PicturePoint at,
    int32_t elevation,
    uint8_t shadow,
    int32_t fade,
    uint32_t alpha,
    bool attached
);

// Defined in runtime_radar.cpp.

/// All three sight operations act on the same HUD widget.
ui::hud::Radar& battle_radar(Setup& setup, tick::EffectSlot& blink);

/// Shares the pool's plot records with the HUD and the order picker.
void plot_radar(void* owner, tick::EffectSlot& blink);

/// Redraws the battle's radar from what the viewing seat sees now.
void refresh_radar_picture(Setup& setup);

/// Provides the fitted, half-open bounds used for radar clicks and pointer picking.
sim::orders::CommandArea battle_radar_area(const ui::hud::RadarPanel& panel);

/// Returns the game's radar hit result for the command picker.
int32_t on_battle_radar(void*, const sim::orders::CursorObject& map, int32_t x, int32_t y);

/// A line laid over the battlefield.
struct OverlayLine {
    sim::map::CellPoint from{}; ///< where it starts, 16.16 world units
    sim::map::CellPoint to{};   ///< where it ends
    uint32_t colour{};          ///< 0xAARRGGBB
};

/// A text laid over the battlefield, in the battle's font.
struct OverlayLabel {
    sim::map::CellPoint at{}; ///< the point it goes with, 16.16 world units
    int32_t right{};          ///< pixels its left edge is right of the point; negative for left
    int32_t down{};           ///< pixels its top is below the point; negative for above
    std::string text{};       ///< the text
};

/// Draws lines and then texts over the battlefield as the marks of queued
/// orders are drawn: a turned view draws them where it shows their points. A
/// line with both ends out of view is left out, and so is a text whose point
/// is out of view.
///
/// @param[in,out] active the match, whose frame is being drawn
/// @param lines the lines
/// @param labels the texts
void draw_overlay(
    Setup& active, std::span<const OverlayLine> lines, std::span<const OverlayLabel> labels
);

/// Measures a text in the battle's font.
///
/// @param[in,out] active the match
/// @param text the text
/// @return its width and height in pixels
[[nodiscard]] std::array<int32_t, 2> overlay_text_size(Setup& active, const std::string& text);

/// Tracks the pointer while the map owns the button and releases any camera focus.
void pan_battle_radar(Setup& state);

/// Keeps both texture layers bound to the live picture planes.
void bind_radar_textures(Setup& setup, RadarRenderer& renderer);

/// The desktop and saved game capture rebuild the same pair of radar layers.
ui::hud::RadarLayout radar_layout(Setup& active);

// Defined in runtime_megamap.cpp.

/// The map as ui.megamap draws it from the ground, at the size the radar
/// shows it: the full map, and the small one with the minimap redrawn.
///
/// @param setup the match
/// @param radar the radar, its panel laid out
/// @return the picture, or null where the game's own is shown
const present::core::Picture* redrawn_map(Setup& setup, const ui::hud::Radar& radar);

/// Draws ui.megamap's marks over the full map's units: shots in sight, and
/// the selected units' radar rings; with Shift, their weapon ranges and orders.
///
/// @param context the match
/// @param[in,out] target the full map's picture
/// @param map where the map lies in it
void draw_over_megamap(
    void* context,
    present::core::PictureSurface& target,
    const oa::present::drawing::RadarProjection& map
);

/// Fills the battlefield with the map, or puts the map back in its corner.
void show_full_map(Setup& setup, bool full);

/// Opens the full map with a wheel turn toward the player, and closes it with
/// one away, the map point under the pointer kept under it. Nothing without
/// ui.megamap, or while the wheel zooms the battlefield.
///
/// @param setup the match
/// @param notches the turn, above 0 away from the player
/// @param x the pointer's column in the window
/// @param y its row
/// @param battlefield the pointer is on the battlefield
/// @return true when the turn was the full map's
bool megamap_wheel(Setup& setup, float notches, int32_t x, int32_t y, bool battlefield);

// Defined in runtime_order_overlays.cpp.

/// The services the marks of queued orders draw with, over the match's records.
/// @param active the match
/// @return the view and its hooks, good for the frame being drawn
ui::hud::MarkView order_mark_view(Setup& active);

// Defined in runtime_shared_views.cpp.

/// Sends the other players what they may see of this one's view since the last
/// frame, and keeps what they sent.
/// @param state the match
void exchange_views(Setup& state);

/// Each player colour as marks over the battle draw it.
/// @param state the match
/// @return opaque colours, by the colour's number
[[nodiscard]] std::array<uint32_t, OA_KINGDOMS_PLAYER_COUNT> player_mark_colours(Setup& state);

/// Carries out a .sharemappos line (ui.camera-sharing), which is not sent.
/// @param[in,out] state the match
/// @param line the line typed
/// @return true when it was one
bool take_camera_line(Setup& state, std::string_view line);

/// Carries out a .reject or .vote line (network.vote-reject), which is not sent.
/// @param[in,out] state the match
/// @param line the line typed
/// @return true when it was one
bool take_vote_line(Setup& state, std::string_view line);

/// Where the players who share their camera look, on the radar.
/// @param state the match
/// @return a box for each, empty without ui.camera-sharing
[[nodiscard]] std::vector<ui::hud::SharedCameraBox> shared_camera_boxes(Setup& state);

/// One row of the resource panel (ui.resource-panel).
struct ManaRow {
    uint8_t seat{};
    uint32_t colour{}; ///< the player's, opaque
    std::string name{};
    SharedMana mana{};
};

/// The players whose mana this one may see: those allied with them, and every
/// player for someone who watches.
/// @param state the match
/// @return a row for each whose mana is known, empty without ui.resource-panel
[[nodiscard]] std::vector<ManaRow> mana_rows(Setup& state);

/// Tells whether a seat's chat or drawings are kept from view (ui.player-mute).
/// @param state the match
/// @param seat the sender
/// @param what one of oa::ui::player_mutes' mute_ bits
/// @return true when they are
[[nodiscard]] bool seat_muted(const Setup& state, uint8_t seat, uint8_t what);

// Defined in runtime_whiteboard.cpp.

/// Takes what this player drew since the last call, for their allies.
/// @param state the match
/// @return the records, empty without ui.whiteboard or another player's machine
[[nodiscard]] std::vector<uint8_t> take_whiteboard_batch(Setup& state);

/// Adds what an ally drew.
/// @param state the match
/// @param seat the ally
/// @param bytes the records
void take_whiteboard_message(Setup& state, uint8_t seat, std::span<const uint8_t> bytes);

/// Gives the whiteboard an event while its key is held, a stroke is under way
/// or a marker's text is open. Nothing without ui.whiteboard.
///
/// @param state the match
/// @param event the event, before the camera has it
/// @return true when the event was the whiteboard's
bool take_whiteboard_input(Setup& state, const MenuEvent& event);

/// Tells whether the text of a marker is being written.
/// @param state the match
/// @return true while its text takes the keys
[[nodiscard]] bool whiteboard_text_open(const Setup& state);

/// Draws the whiteboard's marks over the battlefield. Nothing without ui.whiteboard.
/// @param state the match, its frame being drawn
void draw_whiteboard_marks(Setup& state);

// Defined in match_turned.cpp.

/// Tells whether the battle's view can be turned: there is a renderer for it,
/// and it can draw on this machine.
[[nodiscard]] bool turns_on_card(GroundPicture& picture);

/// Tells whether the window presents the next frame through the device the
/// live picture is drawn on, so that the picture stays there.
///
/// @param state the match
/// @param picture its picture
[[nodiscard]] bool follows_card(const Setup& state, const GroundPicture& picture);

/// Finds where the turned view shows a map point (MatchCamera::screen_place),
/// for a drawing hook whose context is the match.
bool turned_place(Setup& state, const sim::map::CellPoint& point, present::core::PicturePoint& at);

/// Returns the part of the map this frame draws, in the pixels of the view
/// from above: the play area, or all the turned view reaches.
[[nodiscard]] const present::core::PictureRect& drawn_area(const Setup& state) noexcept;

/// Works out this frame's turned view before the lists and the walk, which
/// reach as far as it does; none while the view is not turned.
///
/// @param[in,out] state the match
/// @param drawing the frame is about to be drawn, for which a check turns the
///     view
void aim_turned_view(Setup& state, bool drawing);

/// Finds the ground this frame shows, as the radar marks it, cut at the edges
/// of the small map.
///
/// A turned view's is the level ground at the height the view turns about,
/// under the battlefield's corners. A view from above that is only zoomed has
/// the panel's camera box.
///
/// @param state the match, whose turned view aim_turned_view has worked out
/// @return the outline in screen pixels, or nothing while the view is neither
///     turned nor zoomed
[[nodiscard]] std::optional<oa::present::drawing::RadarOutline>
shown_radar_outline(const Setup& state);

/// Keeps each walked picture, and on the snapshot holds `OA_KINGDOMS_SMOOTH_PART`.
///
/// A headless match draws the desktop every picture and the card once, at the
/// last tick. The part is set before that walk and the walk is kept after it,
/// so the card can stand between that picture and the one before it. With the
/// variable unset this does nothing.
///
/// @param[in,out] state the match
/// @param walked the desktop walk has filled this picture
void hold_smooth_part(Setup& state, bool walked);

/// Draws the walked battlefield as the turned view shows it, for the card to
/// lay down (MatchSoftware::draw_on_card). While the view is not turned it
/// draws the view from above, in the same places, where a graphics pack's
/// shader draws a unit of it, and nothing otherwise. Where a turned view cannot be drawn the view is straightened, and the card
/// draws the same walk from above; where it needs more room than there is,
/// the view goes back to where it was last drawn.
///
/// @param[in,out] state the match, just walked
/// @param[in,out] picture takes the picture
/// @return false when the frame before stays up instead
[[nodiscard]] bool draw_turned_view(Setup& state, GroundPicture& picture);

/// Places one of every unit type about the middle of the view, turns the view
/// all the way round at three tilts and draws every frame, for a check. The
/// report says how many frames did not show the angle and the zoom asked for.
///
/// @param[in,out] state the match, its last frame drawn
/// @param[in,out] picture takes the pictures
/// @param zoom the scale, held within the player's limits
/// @param out the report
/// @return the problem that ended the check, or empty
[[nodiscard]] std::string
draw_full_turn(Setup& state, GroundPicture& picture, float zoom, std::ostream& out);

// Defined in runtime_pointer_roles.cpp.

/// Works out how far the turned view reaches (Setup::turned_reach).
void reach_turned_view(Setup& active);

/// Lists the units and the features the turned view shows outside the classic
/// window. The classic list is left in place when the camera is not turned.
/// @return true when the hot list was replaced and must be restored
bool widen_turned_list(Setup& active, ui::hud::BattleView& view);

/// Projection and drawing share the definition's loaded model tree.
int32_t cursor_hits(void* owner, KingdomsUnit* unit, const int32_t*);

/// Camera projection and focus for the current battle map.
sim::map::ViewShiftHooks battle_view(Setup& state);

/// Samples terrain and features under the pointer on the playfield or radar.
void pick_battle_point(Setup& state);

/// Samples both terrain and visible units for a held snapshot gesture.
void pick_battle_pointer(Setup& state);

/// Feed both corners through the command picker, including the terrain height at each pixel.
void pick_selection_drag(Setup& active, uint32_t sample);

// Defined in runtime_match_render.cpp.

/// Resolves the renderer reference published by the active holder.
present::core::SoftwareBackend& display_backend(Setup& state, oa_ref32 device);

/// Point draws of the spray and the ground spots on the battle's renderer.
present::core::PictureHooks point_picture_hooks(Setup& state, uint32_t& drawn);

/// Draws a shot's model at its place in the air, in the colours of its side.
void draw_shot_model(
    void* owner,
    const sim::map::CellPoint& point,
    oa_ref32 root,
    std::span<const std::byte, 8> orientation,
    uint32_t palette_member
);

/// The script and the display refer to the same private vertex arrays. The
/// preview unit instead names a model inside the flying piece cache.
void bind_model_scene(Setup& setup);

/// Finds the slot that holds a model's cached picture by the name the picture
/// store keeps for it. The effect cache gives an old flying piece's storage to
/// new ones without freeing its pictures, so the store may name a piece that
/// is no longer there, and its slot's place may lie anywhere in a newer one:
/// such a name finds an empty slot, which the store then leaves alone.
/// @param[in,out] state the match
/// @param link the slot's name: a fixed model's, or from flying_picture_base a flying piece's
/// @return the slot; null when no fixed model has it
[[nodiscard]] oa_ref32* model_picture_slot(Setup& state, oa_ref32 link) noexcept;

/// Draw features from the terrain and animation pool populated during loading.
void draw_feature(void* context, sim::map::MapPlot& plot, int32_t x, int32_t z);

/// Resolves the palette retained when the match opened the picture.
const uint16_t* match_ramp(const Setup& state, oa_ref32 palette);

/// Draws the original scene layers, retaining the world height when known.
void draw_world_frame(
    Setup& active, const formats::gaf::Frame* frame, const present::scene::SpriteRequest& request
);

/// The picture operations of a visit that draws smoke, flames or the
/// pictures a script starts. Each picture is recorded as one of the effects
/// both games draw, so its layers reach the frame through the shared effect
/// draws.
/// @param state the match
/// @return the match's picture operations, drawing effects
[[nodiscard]] present::view::SpriteHooks effect_pictures(Setup& state);

/// The camera of a visit that draws flames, hail or circle particles. Their
/// pictures reach the frame as effects.
/// @param state the match
/// @return the part of the map this frame draws (drawn_area), with the match's
///     effect pictures
[[nodiscard]] effects::ParticleView particle_view(Setup& state);

/// The draw lock such a visit holds.
/// @param state the match
/// @return the battle's lock operations
[[nodiscard]] effects::ParticleDrawHooks particle_device(const Setup& state);

/// Who a visit that draws wake pixels, drops or the spots they leave tells
/// where each point is in the world. The display keeps the places for the
/// batch of points that follows.
/// @param state the match
/// @return the receiver for a point draw
[[nodiscard]] effects::PointPlaces point_places(Setup& state);

// Defined in runtime_order_overlays.cpp.

/// Uses the match's geometry, picture cache and renderer for the pending building.
ui::hud::DragHooks placement_drawing(ui::hud::BattleView& view);

/// Readies the order marks' scene for this frame and gives the battle view the
/// battle slot, the hovered unit and the call that draws one unit's marks.
void bind_order_marks(Setup& active);

// Defined in match_fixed_view.cpp.

/// Moves the battle's view with the player's when a script places it.
/// @param[in,out] state the match, before its player's view moves
/// @param x left edge the script asks for, given the player's window
/// @param y top edge
/// @param glide nonzero to approach it over the next ticks
/// @param origin what that corner follows from
void move_fixed_view(
    Setup& state, int32_t x, int32_t y, int32_t glide, sim::scenario::map_script::ViewOrigin origin
);

/// Puts the battle's view at a corner that does not follow from the player's
/// window, such as the one a saved battle holds.
/// @param[in,out] state the match
/// @param x left edge on the map, pixels
/// @param y top edge
/// @param glide nonzero to approach it over the next ticks
void place_fixed_view(Setup& state, int32_t x, int32_t y, int32_t glide);

/// Takes up the battle's view before every second tick: the units in it are
/// posed, so that shots aim at them so, and what a picture changes in the
/// battle is changed.
void look_fixed_view(Setup& state);

/// Moves the battle's view one tick, by its glide and its shake.
void chase_fixed_view(Setup& state);

/// Shakes the battle's view and the player's, each by half when the blast lies
/// outside it. The player's setting against shaking keeps only their own still.
/// @param[in,out] state the match, holding where the blast fell
/// @param magnitude full span in pixels
/// @param duration ticks
void shake_views(Setup& state, int32_t magnitude, int32_t duration);

/// Counts down the sounds of the features in the battle's view, unheard, and
/// plays those in the player's own view when there is a sound device.
void hear_features(sim::features::FeatureUpdate& update);

// Defined in runtime_hud.cpp.

/// The clock of the profile bars. It counts nanoseconds.
[[nodiscard]] sim::core::phases::PhaseClockHooks profile_clock(Setup& setup);

/// Adds the time since the last mark to one profile bar.
void mark_phase(void* owner, KingdomsPhaseTimer& timer, int32_t slot);

/// Loads the viewing side's installed panels at startup and when changing seats.
std::string load_battle_panels(Setup& setup);

/// Lays the battlefield and the panels out for the HUD scale now chosen.
/// The camera, when there is one, shows the battlefield that leaves.
void adopt_hud_scale(Setup& setup);

/// Clips the world to the battlefield the enlarged panels leave, when the
/// frame on screen is the window. A frame swapped for a zoomed world is left.
void clip_enlarged_play(Setup& setup);

/// Draws the panels that follow the world into the laid-out window.
void prepare_scaled_hud(void* context, ui::hud::BattleFrameDisplay& display);

/// Puts the screen frame back once those panels are drawn.
void finish_scaled_hud(void* context, ui::hud::BattleFrameDisplay& display);

/// Poses the unit and its attachments once before submitting the scene.
void display_unit(Setup& active, const KingdomsUnit& unit);

/// Shows the orders of the units chosen now. The panel keeps them until the player
/// chooses again, a box of the battle closes or none of the units is left.
void refresh_unit_panel(void* owner);

/// Updates the interactive command panel from the latest selection and spell costs.
/// @return whether the desktop supplies the panel's default help
bool refresh_battle_controls(Setup& setup, formats::gui::Widget& root);

/// The active buttons belong to the selection on the last completed frame.
std::string prepare_battle_panels(Setup& setup, AssetStore& store, formats::gui::Widget& root);

/// Posts one system line to the battle's message list.
/// @param owner the running setup
/// @param line the text to show
void announce_battle_line(void* owner, const char* line);

/// Shows the battle as a seat sees it, with its panels and its radar.
///
/// @param[in,out] active the match
/// @param seat the seat
/// @return empty, or why the seat's panels could not be read
std::string show_seat_view(Setup& active, uint8_t seat);

/// Moves the view to the first living unit of a seat; it stays where it is
/// when the seat has none.
///
/// @param[in,out] active the match
/// @param seat the seat
void centre_on_seat(Setup& active, uint8_t seat);

/// The match's players, translations and message list for the leader board.
/// A row names its seat's player as the seat number plus one.
ui::ingame_menus::LeaderBoardHooks leader_board_hooks(Setup& setup);

/// Opens the page with the chapter's aims over a new battle and pauses it.
///
/// Nothing opens in a battle that is no chapter, or whose chapter has no text.
/// @return empty on success or what could not be read
std::string open_aims(Setup& state, AssetStore& store);

/// Dims the battle and draws its open aims over it.
/// @return empty on success or what could not be drawn
std::string draw_aims(Setup& state, AssetStore& store);

/// Paints the side's panels and active controls over the last battle frame.
std::string draw_battle_panels(
    Setup& setup, AssetStore& store, const GroundPicture* picture, formats::gui::Widget& root
);

// Defined in runtime_messages.cpp.

/// Connects the message ring to the battle's text lock, font cache and side emblems.
void bind_messages(Setup& setup);

// Defined in runtime_console.cpp.

/// The launch, mission, labels and message list a speed change uses.
records::SpeedHooks speed_hooks(Setup& state);

/// Changes the game's speed as the player asks, by the keys or in the options, and tells
/// the other players. Nothing changes when the local seat's player record is marked open,
/// or when an online launch fixes the speed.
///
/// @param[in,out] state the match
/// @param speed the speed, held to 0 to 20 and to at least 1 in a network game
/// @param shown whether this player has seen the new speed over the battle already
void change_speed(Setup& state, int32_t speed, bool shown);

/// The speeds console.game-speed-range and the host's lock allow.
/// @param state the match
/// @return the range, or nothing without the hack
[[nodiscard]] std::optional<oa::sim::speed::Range> game_speed_range(const Setup& state);

/// Locks or unlocks the game speed for a .syncon or .syncoff line of the host's.
/// @param[in,out] state the match
/// @param seat the player who typed the line
/// @param line the chat line as shown, with the player's name in front
void take_speed_lock_line(Setup& state, uint8_t seat, std::string_view line);

/// Binds the installed computer profile to the same filters, seats and command table as play.
void bind_profile(Setup& setup);

/// Attaches the battle command bodies to rows already registered under their names.
void bind_battle_commands(Setup& setup);

/// Attaches the option by which the installed Tab key names the full map.
void bind_full_map_option(Setup& setup);

/// Attaches the player's typed options to the live battle.
/// @param[in,out] setup match with its startup commands registered
void bind_player_options(Setup& setup);

// Defined in runtime_saveload.cpp.

/// The open saved game the match resumes from. Any other reference ends the
/// program.
oa::data::save_bank::Bank& chapter_bank(void* owner, oa_ref32 ref);

/// Binds how a resumed match reads its saved accounts.
void bind_resume(Setup& state);

/// Starts what the match's rules keep beside the game's own records. The unit
/// slots must have been sized. A match that has started it is left as it is.
///
/// @param[in,out] state the match
void start_rule_state(Setup& state);

/// The two controls of a factory (orders.factory-repeat).
enum class FactoryControl : uint8_t { repeat, pause };

/// Presses Repeat or Pause for every factory the local player has selected.
///
/// @param[in,out] state the match
/// @param control which one
/// @return false when the hack is off, the match is watched or no factory is selected
bool press_factory_control(Setup& state, FactoryControl control);

/// Draws the card of the build picture under the pointer, over the row of
/// pictures, while Build cards is on.
///
/// @param[in,out] state the match
/// @param root the battle's panels
/// @param[in,out] frame the picture the panels are drawn on
void draw_build_card(
    Setup& state, const formats::gui::Widget& root, present::surface::Frame& frame
);

/// Draws Repeat and Pause over the build pictures of a selected factory.
///
/// @param[in,out] state the match, which keeps where they are
/// @param root the battle's panels
/// @param[in,out] frame the picture the panels are drawn on
void draw_factory_controls(
    Setup& state, const formats::gui::Widget& root, present::surface::Frame& frame
);

/// Presses Repeat or Pause when a click falls on one.
///
/// @param[in,out] state the match
/// @param event the pointer event, where the panels are laid out
/// @return true when the event was theirs
bool factory_control_pointer(Setup& state, const MenuEvent& event);

/// Follows the keys the placement tools are held with, after each key of the battle.
///
/// @param[in,out] state the match
/// @return true when the key belongs to a tool and does nothing else
bool note_placement_keys(Setup& state);

/// Moves a building being placed to the nearest place it is for (ui.click-snap): a building for
/// a sacred stone goes to the stone.
///
/// @param[in,out] state the match, whose picked point moves
void snap_building_site(Setup& state);

/// Follows the pointer with the row, grid or ring being laid (ui.build-tools, ui.grid-build).
///
/// @param[in,out] state the match, with the pointer's place picked
void follow_build_tool(Setup& state);

/// Takes a click while the line key is held: it starts a row, gives the one drawn, or gives the
/// ring round a unit.
///
/// @param[in,out] input the click's gesture, with the pointer's place picked
/// @return false when no tool is used, and the click places one building
bool click_build_tool(BattleGesture& input);

/// Draws a building at each place of the row, grid or ring being laid.
///
/// @param[in,out] state the match
/// @param draw draws the building being placed at the match's picked point
/// @return false when none is being laid
bool draw_build_tool(Setup& state, const std::function<void()>& draw);

/// Draws or gives a move drawn as a line (ui.move-formations).
///
/// @param[in,out] input the pointer event's gesture, with its place picked
/// @param event the pointer event
/// @return true when the event was part of a drawn move
bool draw_move(BattleGesture& input, const MenuEvent& event);

/// Marks where each unit of a drawn move goes.
///
/// @param[in,out] state the match
/// @param mark draws the mark of one place at the match's picked point
void mark_drawn_move(Setup& state, const std::function<void(const sim::map::CellPoint&)>& mark);

/// Draws a short word in the small capitals of the key labels.
///
/// @param[in,out] frame the picture
/// @param x the word's left
/// @param y its top, of 7 rows
/// @param text the word
/// @param ink the colour, in the frame's own pixels
void draw_small_text(
    present::surface::Frame& frame, int x, int y, std::string_view text, uint16_t ink
);

/// Who plays each of the ten seats, zero for a seat with no player.
using SeatModes = std::array<int32_t, OA_KINGDOMS_PLAYER_COUNT>;

/// Reads the map or, for a save with no map name, the mission.
/// @param[in,out] bank the saved game, left on its summary
/// @return the map name or an empty string if neither name is present
std::string saved_map_name(oa::data::save_bank::Bank& bank);

/// The players of a saved match, by seat. A seat the save has no account for has none.
SeatModes saved_seat_modes(oa::data::save_bank::Bank& bank);

/// The side stored for one numbered seat, or -1 when that seat has none.
/// A missing account is created and then skipped: it has no side text yet.
/// The stored name matches a loaded side without regard to letter case.
int32_t saved_seat_side(const KingdomsGame& game, oa::data::save_bank::Bank& bank, int seat);

/// Writes the running match to a saved game. A room's match, or one that is not
/// being played, is not saved. Null files write the file alone, without a note.
bool write_battle_save(
    Setup& state, const char* path, const oa::data::save_bank::FileSink* files = nullptr
);

// Defined in runtime_loading.cpp.

/// Services the room and refreshes the player rows between mission loading steps.
/// @param[in,out] setup match being loaded, left alone for a local battle
void poll_network_loading(Setup& setup);

/// Offline frames still run the unit walk, effects and the visible-list pass.
std::string pending_tick(const Setup& state, tick::ReplayOutput output);

/// The simulation owns the open bit. Placement follows it on a fresh skirmish.
std::string ui_start_match_loading(Setup& setup, std::ostream& out);

/// Hashes setup fields in little-endian order, independent of host addresses.
void word(sha::Hasher& hash, uint32_t value);

/// Hashes the actual slot assignments, including the spare and unused seats.
void hash_pool(sha::Hasher& hash, const Setup& setup);

// Defined in runtime_checks.cpp.

/// The slot of the seat's first living unit, zero for none.
uint32_t first_live_slot(const KingdomsPlayer& seat, std::span<const KingdomsUnit> slots) noexcept;

/// The slot of the seat's first living unit of a type, zero for none.
uint32_t live_type_slot(
    const KingdomsPlayer& seat, std::span<const KingdomsUnit> slots, uint32_t type
) noexcept;

/// Chooses a movement, construction or attack script and submits it to the live command queue.
bool issue_ground_order(
    Setup& state,
    uint32_t slot,
    sim::orders::OrderPoint destination,
    std::ostream& out,
    const std::string& build = {},
    const char* unit_order = nullptr,
    uint8_t command = sim::orders::k_move_command,
    KingdomsUnit* target = nullptr
);

/// Uses the first local unit named by a movement objective. Skirmish moves
/// its commander a short distance toward the middle of the map instead.
bool issue_replay_move(Setup& state, uint32_t slot, std::ostream& out);

/// Gives one order of an input file to the match.
///
/// An order to or against a unit that is gone is reported and passed over.
///
/// @param[in,out] state the match
/// @param move the order, its cell inside the world coordinate range
/// @param[out] out the report
/// @return why the order could not be given, empty when it was
std::string give_scripted_order(Setup& state, const MatchMove& move, std::ostream& out);

/// Orders the local monarch of a network match to attack the monarch of the
/// next player in the room's id order, the first player after the last.
/// Every machine chooses alike, so each player's monarch goes after another's.
bool issue_network_attack(Setup& state, uint32_t slot, std::ostream& out);

/// Reports where each network player starts: the start the host assigned
/// to that player, which every machine received while the match loaded.
/// The map's starts are in the marker table, one for each start number.
/// Then it names each player's allies, before the battle's first update.
std::string
report_network_starts(Setup& setup, std::span<const NetworkSeat> seats, std::ostream& out);

/// Whether a bounded run still has ticks to play: the result does not open
/// yet, or the run was asked to play past it.
bool plays_on(const Setup& state) noexcept;

/// Whether a bounded run still gives orders and input. A player gives none once the
/// match is decided.
bool takes_orders(const Setup& state) noexcept;

/// The local result is latched by the match, even if more input is scheduled. The ticks are
/// counted, so the player's game speed makes no difference.
std::size_t advance_match(Setup& state, std::size_t count, tick::ReplayOutput output);

/// Saves this tick of a watched battle when the shared schedule asks for one.
void take_recording_keyframe(Setup& state, uint32_t tick);

/// Gives a watched battle that was restored from a kept moment what the
/// saved game leaves out: the random numbers, the wind and the computer players' state.
void restore_recording_moment(Setup& state);

/// Saves each completed tick the schedule keeps, then drops the ones it does not.
///
/// @param after the tick the battle had reached before this step
/// @param through the tick the step arrived at
void note_recording_keyframes(Setup& state, uint32_t after, uint32_t through);

/// Writes one line for each recorded player except the seat that is watching.
void write_recorded_scores(const Setup& state, std::ostream& out);

/// Places two armies and measures the requested live pictures as they fight.
///
/// @param[in,out] state loaded two-player skirmish
/// @param bench camera and timing settings
/// @param[out] out battle report
/// @return the problem, empty on success
std::string run_bench(Setup& state, const oa::app::BattleBench& bench, std::ostream& out);

/// Places the frame bench's two armies in the middle of a started match's
/// map, the local player's in the north, each unit ordered to attack the one
/// across from it.
///
/// @param[in,out] state the match, its two seats with room for the units
/// @param per_side the units of each army
/// @return why they could not be placed; empty when they were
std::string stage_played_battle(Setup& state, uint32_t per_side);

/// Writes the player rows the loading screen last drew.
void report_loading_players(const formats::gui::Widget& panel, std::ostream& out);

/// Identifies the unit catalogue used to record or watch a battle.
/// @param setup the battle with its loaded units
/// @return the checksum of the units in order
uint32_t recorded_names_checksum(Setup& setup);

// Defined in runtime_pointer.cpp.

/// Dispatches button and key activations through the same live order services.
bool battle_unit_input(BattleGesture& input, MenuInput::UnitInput event);

/// A binding may follow a selection change before the next display frame.
void battle_unit_command(
    ui::console::CommandContext& command, const ui::console::CommandLine& line
);

/// Starts or cancels self-destruct for the selected local units.
///
/// When any selected unit is already counting down, every countdown stops.
/// Otherwise each selected unit is ordered to self-destruct, and the message
/// list says so.
void battle_self_destruct(ui::console::CommandContext& command, const ui::console::CommandLine&);

/// Updates the hover position when the playfield has the pointer again.
void update_playfield_pointer(Setup& state);

/// Records the pointer position even while a dialog owns the gesture.
void sample_battle_pointer(Setup& state, int32_t x, int32_t y, bool focused);

/// Picks the ground point and the command cursor under the pointer on the field.
void pick_field_cursor(Setup& state, BattleGesture& input);

/// Picks the point and the command cursor under a resting pointer, as each
/// display frame of the battle does.
///
/// The cursor follows an order mode chosen by key and whatever moves under
/// the pointer, not only the pointer's own motion. Buttons stay with the
/// pointer events.
void pick_resting_cursor(Setup& state);

/// Tells whether the pointer is over the box of the word "Paused".
///
/// The box spans the field. Orders pass through it, but the pointer keeps the
/// cursor it came with.
/// @param state the battle
[[nodiscard]] bool on_paused_word(const Setup& state);

// Defined in runtime_hotkeys.cpp.

/// Puts a pointer on a scaled battle panel back onto the panel's own pixels.
///
/// The sheet is the window the panels were laid out for. A drawn pixel there
/// is a panel: the side, the bar, a build picture, the small map, a tooltip
/// or the news. The battlefield's empty pixels stay in screen pixels.
///
/// @param state the match
/// @param[in,out] x the pointer's column
/// @param[in,out] y its row
void map_scaled_pointer(Setup& state, int32_t& x, int32_t& y);

/// Adds a device event to the recording of a network game.
void record_input(const Setup& state, const MenuEvent& event);

/// Applies a device event to the last displayed battle frame.
///
/// Save and Load are returned to the caller, which opens the matching screen.
void apply_battle_input(Setup& state, const MenuEvent& event, BattleAction& chosen);

/// Selects the player's monarch as a battle opens, where ui.select-commander-at-start is on.
/// Called with the desktop open, before each step; it looks as the battle opens and once more
/// after the first tick. A battle without a monarch opens with nothing selected, a loaded one
/// with what its save holds, and a watched recording's viewer has no units.
void select_opening_monarch(Setup& state);

/// Refills sight for every unit currently in the match, after its rules change.
void refill_match_sight(Setup& active);

// Defined in match_watch.cpp.

/// Tells whether "Victory" or "Defeat" stands over the battle, which then takes no
/// orders: the pointer still names units, and Pause works.
[[nodiscard]] bool result_shown(const Setup& state) noexcept;

/// The sound files of the battle's controls, or of the menu that stands over them.
[[nodiscard]] std::vector<std::string> screen_sounds(const Setup& state);

/// Tells whether the player with a result has been asked to watch, or told to.
[[nodiscard]] bool result_asked(const KingdomsGame& game) noexcept;

/// Writes how many of the battle's living units the local player sees.
void report_sight(Setup& state, std::ostream& out);

/// Ends the battle for a player whose result has stood long enough, or asks that player
/// to watch the others. Does nothing before that.
/// @param[in,out] state the match
/// @param fixed whether the battle runs by counted frames, which wait for no other machine
/// @return whether the battle is over for this player, and the statistics follow
[[nodiscard]] bool end_match(Setup& state, bool fixed);

/// Tells whether a menu, a dialog or the typed line is open over the battle.
///
/// It has the keyboard, and the unit card is empty under it.
[[nodiscard]] bool dialog_open(const Setup& state);

/// Opens the box of the unit type under the pointer, or shows that type in the open
/// one: a build button's type, else that of the last unit the pointer was over, while
/// it is in sight. Nothing opens over open ground or the map.
/// @param[in,out] state the match
void open_unit_info(Setup& state);

/// Tells whether this battle has a diplomacy dialog: a network battle, and a
/// skirmish with teams.alliance-menu-all-game-types.
/// @param state the match
/// @return true when it has
[[nodiscard]] bool diplomacy_opens(Setup& state);

/// Opens the diplomacy dialog of a battle that has one (diplomacy_opens).
/// @param[in,out] state the match; nothing changes while a network box is open
void open_diplomacy(Setup& state);

/// Tells whether the local player may put others out of the battle: the host
/// may, outside a tournament.
[[nodiscard]] bool may_control(Setup& state);

/// Opens the host's control dialog; a player who may not use it has none.
/// @param[in,out] state the match; nothing changes while a network box is open
void open_control(Setup& state);

/// Says what is open in the battle, which a key binding's contexts are tested by.
[[nodiscard]] oa::ui::key_bindings::Contexts key_contexts(const Setup& state);

/// Moves the keys' clock by one display frame and runs what a held key started.
///
/// A menu, a dialog or the typed line has the keyboard while it is open, so
/// the keys held as it opened are let go.
///
/// @param[in,out] state the battle
/// @param now_ms the display's clock, in milliseconds
void tick_battle_keys(Setup& state, uint64_t now_ms);

// Defined in runtime_key_roles.cpp.

/// Tells whether a key goes down for an action, as the player's layout has it.
///
/// @param[in,out] state the battle, which reads its key table the first time
/// @param event the event
/// @param action the action's id
/// @param alone read the key as if Shift, Control and Alt were up
/// @return true for a press or a repeat of one of the action's keys
[[nodiscard]] bool battle_key_presses(
    Setup& state, const MenuEvent& event, std::string_view action, bool alone = false
);

/// Tells whether an order given now would be queued: Shift, or the key a layout has for it.
///
/// @param state the battle
[[nodiscard]] bool queue_held(const Setup& state);

/// What the pointer's Shift and Control are read for.
enum class PointerUse : uint8_t {
    order,       ///< an order takes QUEUE and FORCE
    selection,   ///< a click or a box takes ADD
    build_button ///< a build button takes QUEUE FIVE
};

/// Gives the pointer the Shift and Control of one use, and leaves its buttons.
///
/// A key that goes down or up changes them at once, so an order a key gives does
/// not wait for the pointer to move.
///
/// @param[in,out] state the battle
/// @param use what they are read for
void set_pointer_modifiers(Setup& state, PointerUse use);

/// Tells whether the button that selects gives orders too, as the left-click interface has it.
///
/// @param state the battle
[[nodiscard]] bool left_click_orders(const Setup& state);

/// Works out what a press is for from the player's layout.
///
/// A finger's or a pad's press keeps the button it names.
///
/// @param state the battle
/// @param event the press or the release, with the pointer's place in the picture
/// @return the press's work
[[nodiscard]] PressRoles press_roles(Setup& state, const MenuEvent& event);

/// Ends an order that Shift kept armed once Shift is let go: a building being
/// placed loses its outline, and the next press orders nothing.
///
/// An order kept by QUEUE of the touch or pad screen, which gives Shift for the
/// press alone, stays armed.
///
/// @param[in,out] state the battle
void end_released_order(Setup& state);

// Defined in runtime_match_view.cpp.

/// Move the snapshot camera before the final radar and playfield walks.
/// A replay can inspect another seat without issuing any orders for it.
void focus_snapshot(Setup& active);

/// Reads the local result before shutdown can trigger any further unit events.
std::optional<bool> match_result(const KingdomsGame& game);

/// Whether the wait under "Victory" or "Defeat" is over, so the result screen opens.
bool result_opens(const KingdomsGame& game) noexcept;

/// The middle of a frame of a display that shows 30 a second, in seconds. The clock's count
/// drops the fraction, and a time in the frame's middle always counts as that frame.
double frame_middle(std::size_t frame) noexcept;

/// Copies listed seats. A seat is listed while it is occupied or it has
/// built units. A seat whose player left has no id of its own, so it keeps
/// the one the report table holds. Packed fields are read into locals.
int32_t copy_score_seats(
    const Setup& state,
    WarRoomScoreSeat* seats,
    int32_t capacity,
    uint8_t* local_seat,
    uint16_t* link_flags,
    int32_t* finish_clock
);

/// Live orders and bounded runs report arrival from the same movement goal.
void report_move(const Setup& state, std::ostream& out);

/// Both live and recorded input use the side's desktop and placement cursors.
std::string open_battle_desktop(Setup& state, AssetStore& store);

// Defined in runtime_mutators.cpp.

/// Mounts the mutators this start plays and records their canonical loadout.
///
/// `--no-mutators` plays none, including a loadout the save holds. A resume
/// with saved text otherwise replaces `chosen`. An absent account, an empty
/// blob, or a blob over the save limit reads as none and plays no mutators:
/// the reader does not distinguish an over-limit blob from an absent account,
/// which is what Total Annihilation does with the same account. Unreadable
/// text, a missing package, a version mismatch or a folder-digest mismatch
/// is the returned reason. An empty list unmounts a layer already mounted,
/// so the loaders read the installation.
///
/// @param[out] mounted true when the layer stays mounted for the loaders
/// @return a reason, or empty when the loaders may read
std::string mount_match_mutators(
    AssetStore& store,
    Setup& setup,
    const std::vector<oa::data::mutators::ResolvedMutator>& chosen,
    const std::filesystem::path& mutators_folder,
    std::optional<uint32_t> seed,
    LiveBattle* live,
    bool& mounted,
    bool no_mutators
);

/// Refuses a save played with a mod this run does not play.
///
/// A save that records no mod loads as it did before, whatever this run plays.
/// A recorded mod loads only when this run plays the same mod, profile digest
/// included, and the refusal names it.
///
/// @param bank the save being resumed; the Summary account is opened again
/// @param playing the mod this run plays, or nothing
/// @return the reason, or empty when the save may load
std::string check_saved_mod(
    oa::data::save_bank::Bank& bank, const std::optional<oa::data::saves::SavedMod>& playing
);

/// Gives a match the profile it plays by: the rules of its standard hacks, and the record its
/// saves keep.
///
/// @param[in,out] setup the match, before its definitions load
/// @param profile the profile, or null for 4.0BB's rules
void play_by_profile(Setup& setup, const oa::data::mod_profile::ModProfile* profile);

/// The record a save keeps of the mod this run plays.
///
/// @param profile the mod's profile, or null
/// @return the record, or nothing without a mod
std::optional<oa::data::saves::SavedMod>
played_mod_of(const oa::data::mod_profile::ModProfile* profile);

/// One line of the match report, and the save a headless start can be checked by.
///
/// Written only when this start played a mutator. The weapon range, the grant
/// the menu sorts first, and the build-menu priority are what the loaders read.
/// A `--terrain` start that named its mutators on the command line also writes
/// the battle save the Mutators account is stored in, under `user_folder`. A
/// resumed loadout writes none, so resuming a save does not add a file beside
/// it.
void note_played_mutators(
    Setup& setup,
    std::ostream& out,
    const std::filesystem::path& user_folder,
    const LiveBattle* live,
    bool named
);

// The templates and records whose bodies more than one file needs.

/// Reads one definition table from the mounted game data.
template <typename Table, typename Reader>
bool read_table(const AssetStore& store, const char* path, Table& table, Reader read) {
    const auto file = store.read_if_present(path);
    return file && file->bytes.size() <= std::numeric_limits<uint32_t>::max() &&
           read(
               reinterpret_cast<const char*>(file->bytes.data()),
               static_cast<uint32_t>(file->bytes.size()),
               &table,
               nullptr
           );
}

/// Piece effects and burning features draw from the same match particle sequences.
template <class Point, class Count, class Flag>
void spawn_attached_smoke(
    void* owner,
    oa_ref32 link,
    Count count,
    const Point& point,
    int32_t period,
    Flag dark,
    Flag steam
) {
    auto& session = match(owner);
    auto& target = attached_smoke(session, link);
    effects::render_spawn_smoke(
        target.storage.slot.emitter,
        target.emitters.puffs,
        session.game,
        effects::ParticleSequences(session.animations),
        session.runtime_seed,
        static_cast<uint32_t>(count),
        {point.x, point.y, point.z},
        period,
        dark != 0,
        steam != 0
    );
}

/// Fire references follow both the construction and wake slots.
inline auto& model_fire(Setup& active, oa_ref32 link) {
    auto& fire = active.fires.at(link - fire_base - 1);
    if (fire.reference != link || fire.emitter.calls != static_cast<oa_ref32>(ModelEmitter::damage))
        records::not_implemented("model damage emitter");
    return fire;
}

/// Supply a whole block when the shared particle free list is empty.
template <class Particle, class Node>
void reserve_particle_node(
    effects::ParticleStore<Particle, Node>& store, std::vector<Node>& nodes, oa_ref32 base = 0
) {
    if (store.free_head)
        return;
    if (store.used == store.nodes.size()) {
        constexpr size_t block = 8192 / sizeof(Node);
        nodes.resize(store.used + block);
        store.nodes = nodes;
    }
    if (!store.refill(base))
        records::not_implemented("particle storage");
}

/// Match resources for one spell step or draw. The shot owns the emitter across frames.
struct WaveContext {
    Setup& state;
    const defs::WeaponAssets& assets;
    KingdomsShot& shot;

    /// The wave emitter a reference names.
    WaveEmitter& emitter(oa_ref32 ref) const {
        auto& wave = state.waves.at(ref - wave_base(state) - 1);
        if (!wave.list.calls)
            records::not_implemented("missing wave emitter");
        return wave;
    }

    /// The ring services of this spell and shot.
    sim::combat::RingHooks hooks() {
        sim::combat::RingHooks actions{};
        actions.context = this;
        actions.create = [](void* owner, uint32_t limit) -> oa_ref32 {
            const auto& state = static_cast<WaveContext*>(owner)->state;
            auto& waves = static_cast<WaveContext*>(owner)->state.waves;
            const auto free = std::find_if(waves.begin(), waves.end(), [](const auto& wave) {
                return !wave.list.calls;
            });
            if (free == waves.end())
                records::not_implemented("wave emitter capacity");
            if (limit >= free->nodes.size())
                free->nodes.resize(static_cast<std::size_t>(limit) + 1);
            free->list = {};
            free->list.calls = static_cast<oa_ref32>(ModelEmitter::wave);
            free->list.cap = limit;
            free->store = {free->nodes, 0, 1};
            free->nodes.front().next = free->nodes.front().previous = free->list.sentinel;
            return wave_base(state) + static_cast<oa_ref32>(free - waves.begin() + 1);
        };
        actions.emit = [](void* owner,
                          oa_ref32 ref,
                          int32_t count,
                          const sim::map::CellPoint& at,
                          int32_t duration,
                          int32_t speed) {
            auto& source = *static_cast<WaveContext*>(owner);
            auto& wave = source.emitter(ref);
            const auto& remote = source.assets.remote;
            const auto pictures = std::span{source.state.wave_pictures}.subspan(
                (remote.radius_begin - 1) / sizeof(oa_ref32),
                (remote.radius_end - remote.radius_begin) / sizeof(oa_ref32)
            );
            effects::render_emit_circle(
                wave.list,
                wave.store,
                source.state.runtime_seed,
                static_cast<uint32_t>(count),
                at,
                duration,
                speed,
                pictures
            );
        };
        actions.step = [](void* owner, oa_ref32 ref) {
            auto& wave = static_cast<WaveContext*>(owner)->emitter(ref);
            oa::sim::particles_shared::step_particles(
                wave.store, wave.list, effects::render_add_particle_velocity
            );
        };
        actions.draw = [](void* owner, oa_ref32 ref) {
            auto& source = *static_cast<WaveContext*>(owner);
            const auto& wave = source.emitter(ref);
            auto& active = source.state;
            const auto& h = active.battle.hooks;
            const auto holder = h.holder(h.context);
            (void)h.acquire(h.context, holder);
            constexpr int ring_state = 5;
            active.software->backend.set_state(ring_state);
            effects::render_draw_sequence_frames(
                wave.list, wave.store.nodes, particle_view(active), particle_device(active)
            );
            h.release(h.context, holder);
        };
        actions.bolt = [](void* owner) {
            auto& source = *static_cast<WaveContext*>(owner);
            draw_bolt(source.state, source.assets, source.shot);
        };
        actions.picture = [](void* owner, sim::map::CellPoint point, KingdomsFeatureCursor cursor) {
            auto& active = static_cast<WaveContext*>(owner)->state;
            const auto& frame = active.software->frame;
            present::view::render_blit_keyed_sprite(
                active.game,
                {frame.clip_left(), frame.clip_top(), frame.clip_right(), frame.clip_bottom()},
                {point, {}, cursor},
                effect_pictures(active)
            );
        };
        return actions;
    }
};

/// Unit and flight shadows use indexed pictures in the effects palette.
oa_ref32 shadow_animation(Setup& state, const auto& assets) {
    const auto archive = state.animations.open_gaf(
        *state.catalogue.files, assets.shadow_gaf.c_str(), state.game.fx_pcx
    );
    return state.animations.find(archive, assets.shadow_art.c_str());
}

/// Tells whether a unit is alive and among those the player chose.
inline bool unit_chosen(const KingdomsUnit& unit) {
    constexpr auto mask = OA_KINGDOMS_UNIT_ALIVE | sim::orders::k_order_selected;
    return (unit.flags & (mask | sim::orders::k_order_held)) == mask;
}

/// Visits the live selection in local slot order for the desktop and the command picker.
template <class Visit>
void visit_selected(Setup& setup, Visit visit) {
    const auto& local = setup.game.players[setup.game.local_seat];
    const auto units =
        std::span(setup.slots).subspan(local.units_begin, local.units_end - local.units_begin + 1);
    for (auto& unit : units)
        if (unit_chosen(unit))
            visit(unit);
}

/// Reads one count of a formation slot for the seat's ground steering.
template <auto Read>
int32_t steering_slot(void* owner, KingdomsPlayer* seat, int32_t number) {
    return Read(seat, number, formation_slots(match(owner), *seat));
}

/// Reads formation counts through the order's seat and slot.
template <auto Read>
int32_t
listed_value(void*, const KingdomsPlayer& seat, int32_t slot, const sim::orders::SquadSlot* slots) {
    return Read(&seat, slot, slots);
}

/// Updates the ground totals after a formation loses a unit.
template <auto Write>
void set_listed_value(
    void*, const KingdomsPlayer& seat, int32_t slot, sim::orders::SquadSlot* slots, int32_t value
) {
    Write(&seat, slot, value, slots);
}

/// A unit leaving a formation changes the listed totals for subsequent orders this tick.
constexpr sim::orders::SquadWithdrawHooks withdrawal{
    .slot_occupied = listed_value<sim::orders::sim_slot_occupied>,
    .ground_listed_count = listed_value<sim::orders::sim_ground_listed>,
    .ground_listed_footprint = listed_value<sim::orders::sim_ground_listed_footprint>,
    .set_ground_listed_count = set_listed_value<sim::orders::sim_set_ground_listed>,
    .set_ground_listed_footprint = set_listed_value<sim::orders::sim_set_ground_listed_footprint>,
    .set_ground_listed_average = [](void*,
                                    const KingdomsPlayer& seat,
                                    int32_t slot,
                                    sim::orders::SquadSlot* slots,
                                    int32_t x,
                                    int32_t y,
                                    int32_t z) {
        sim::orders::sim_set_ground_listed_average(&seat, slot, x, y, z, slots);
    }
};

namespace orders = sim::orders;

/// Binds the pointer picker, order dispatcher and queue to one live seat.
/// The hover scan can collect the entire pool. Only one seat can give commands.
struct BattleGesture {
    Setup& state;
    KingdomsGame& game{state.game};
    ui::hud::Desktop desktop{game, state.slots, state.hot, state.definitions};
    orders::OrderCommandWorld world{};
    orders::OrderCommandHooks commands{};
    orders::IssueOrderHooks issue{state.activity};
    orders::OrderSoundHooks sound{&state, play_map_sound};
    orders::DispatchHooks actions{};
    std::vector<KingdomsUnit*> visible{std::vector<KingdomsUnit*>(state.slots.size())};
    std::array<KingdomsUnit*, max_seat_units> local{};
    orders::UnitList collected{visible.data(), 0, static_cast<int32_t>(visible.size())};
    orders::UnitList selected{local.data(), 0, max_seat_units};
    orders::DispatchEnv dispatch{
        game,
        world,
        commands,
        issue,
        actions,
        collected,
        selected,
        *state.env.draw_state,
        *state.env.slot_seed,
        state.walk,
        sim::core::walk::clear_selected_units
    };
    int32_t cursor{};
    bool dragging{};

    /// Returns the active gesture for this dispatch.
    static BattleGesture& from(void* context) { return *static_cast<BattleGesture*>(context); }

    /// Resolves cursor and command questions from the same tables as the unit walk.
    explicit BattleGesture(Setup& setup) : state(setup) {
        desktop.rules = state.rules_view();
        desktop.full_map = state.battle_map && state.battle_map->expanded;
        world.plain_command_byte = left_click_orders(state) ? 1 : 0;
        world.sight_words = state.sight_words.data();
        world.sight_word_count = static_cast<uint32_t>(state.sight_words.size());
        world.feature_defs = state.features.definitions.data();
        world.feature_def_limit = static_cast<uint32_t>(state.features.definitions.size());
        world.feature_animations = state.map_features.animations.data();
        world.plots = state.env.plots;
        world.players = game.players;
        world.player_count = std::size(game.players);
        world.first_player_ref = 1;
        world.weapons = state.weapons.data();
        world.weapon_count = static_cast<uint32_t>(state.weapons.size());
        world.tables = state.battle.tables;
        world.tables.seat_slots = true;
        world.tables.nodes = state.nodes.data();
        world.tables.node_count = static_cast<uint32_t>(state.nodes.size());
        commands.context = &state;
        commands.rules = state.rules_view();
        commands.selected_weapon = chosen_spell;
        commands.behavior_ground = melee_query;
        commands.behavior_stone = stone_query;
        commands.behavior_freeze = freeze_query;
        commands.weapon_accepts = spell_damage;
        commands.special_mana_cost =
            [](void* owner, const KingdomsWeapon& weapon, const KingdomsUnit& unit) {
                return sim::combat::mana_per_shot(weapon, &unit, match(owner).walk);
            };
        // A unit that cannot move attacks only what its chosen spell reaches.
        commands.reach_point = [](void* owner,
                                  const KingdomsUnit& unit,
                                  const orders::OrderPoint* point,
                                  uint32_t slot) {
            return sim::combat::sim_weapon_accepts_point(
                match(owner).announcements, unit, *point, slot
            );
        };
        commands.reach_point_again = [](void* owner,
                                        const KingdomsUnit& unit,
                                        const orders::OrderPoint* point,
                                        uint32_t slot) -> int32_t {
            return sim::combat::sim_slot_point_inside_minimum_range(
                match(owner).shot_env.weapons, unit, *point, slot
            );
        };
        commands.reach_target = [](void* owner,
                                   const KingdomsUnit& unit,
                                   const KingdomsUnit& target,
                                   uint32_t slot) -> int32_t {
            return sim::combat::sim_slot_inside_minimum_range(
                match(owner).shot_env.weapons, unit, target, slot
            );
        };
        commands.reach_target_last =
            [](void* owner, const KingdomsUnit& unit, const KingdomsUnit& target, uint32_t slot) {
                return sim::combat::sim_slot_target_range(
                    match(owner).announcements, unit, target, slot
                );
            };
        commands.no_target_words = [](void* owner, uint32_t ref) -> std::span<const uint32_t> {
            return match(owner).active_types.categories.masks.at(ref - 1);
        };
        commands.can_repair = state.pieces.choice.can_repair;
        commands.can_load = state.pieces.choice.can_load;
        commands.build_ids = [](void* owner, uint32_t ref) -> std::span<const int16_t> {
            for (const auto& def : match(owner).definitions)
                if (def.build_list_b == ref)
                    return build_ids(owner, def);
            records::not_implemented("command build list");
        };
        issue.envs = {
            &world,
            &commands,
            &state.pieces.choice,
            &state.pieces.view,
            state.pieces.assist_mode,
            &state.order_queue,
            &state.named_build,
            &sound,
            state.order_voice,
            state.sound_device->speech
        };
        issue.script_id = [](void* owner, uint8_t* id, const char* name) {
            *id = match(owner).labels.find(name);
        };
        issue.hover_unit = [](void* owner, KingdomsGame& current) {
            auto& active = match(owner);
            return ui::hud::hovered_unit({current, active.slots});
        };
        issue.unit_in_sight = [](void* owner, const KingdomsPlayer* player, KingdomsUnit* unit) {
            return unit_in_sight(owner, *player, *unit);
        };
        actions.context = this;
        actions.collect = [](void* context, orders::UnitList& list) {
            auto& input = from(context);
            visit_selected(input.state, [&](KingdomsUnit& unit) {
                if (list.count >= list.capacity)
                    records::not_implemented("selected unit list");
                list.units[list.count++] = &unit;
            });
        };
        actions.cursor = [](void* context) { return from(context).cursor; };
        actions.toggle = [](void* context, const orders::OrderGesture& mouse) {
            auto& input = from(context);
            ui::hud::select_hovered_unit(
                input.desktop,
                mouse,
                input.state.order_voice,
                input.state.sound_device->speech,
                input.sound
            );
        };
        actions.reset = [](void* context, KingdomsGame&) {
            ui::hud::reset_order(from(context).desktop);
        };
        actions.show_desktop = actions.refresh_selection = [](void* context) {
            auto& active = from(context).state;
            active.pressed_lamps = {};
            refresh_unit_panel(&active);
            *active.report << "Selected local units: " << active.panel_selection.count << ".\n";
            visit_selected(active, [&](const KingdomsUnit& unit) {
                *active.report << "Selected slot " << unit.slot_index << '\n';
            });
        };
        desktop.walk = &state.walk;
        desktop.seat_slots = true;
        desktop.hooks.context = this;
        desktop.hooks.gui_lock = [](void* context) {
            auto& h = from(context).state.battle.hooks;
            return h.text_lock(h.context);
        };
        desktop.hooks.enter = [](void* context, oa_ref32 lock) {
            auto& h = from(context).state.battle.hooks;
            (void)h.enter(h.context, lock);
        };
        desktop.hooks.leave = [](void* context, oa_ref32 lock) {
            auto& h = from(context).state.battle.hooks;
            h.leave(h.context, lock);
        };
        desktop.hooks.show_cursor = [](void* context, oa_ref32 ref) {
            from(context).state.active_cursor = ref;
        };
        desktop.hooks.find_panel = [](void* context, const char* name, const char* kind) {
            auto& active = from(context).state;
            if (!active.panel_root || !same_name(active.panel_root->name.text, name) ||
                !same_name(kind, "Panel"))
                return ui::hud::DesktopPanel{};
            const auto& pixels = active.software->backend.hooks.pixels;
            return ui::hud::DesktopPanel{pixels.refer(pixels.context, &*active.panel_root), true};
        };
        desktop.hooks.reset_panel = [](void* context, oa_ref32) {
            auto& active = from(context).state;
            active.build_buttons.reset();
            active.build_owner = 0;
            active.panel_selection = {};
            active.panel_units.clear();
            active.pressed_lamps = {};
        };
        desktop.order_object = state.selection.machine;
        desktop.hooks.release_order = [](void* context, oa_ref32 model) {
            release_build_preview(from(context).state, model);
        };
        desktop.hooks.has_selection = [](void* context) -> uint8_t {
            return from(context).state.panel_selection.count != 0;
        };
        desktop.hooks.clear_selection_display = [](void* context) {
            ui::hud::ui_hud_query_desktop_root(from(context).desktop.hooks);
        };
        desktop.hooks.menu_cursor = [](void* context, const KingdomsGame&) {
            return static_cast<int32_t>(from(context).state.cursors[Setup::normal_cursor]);
        };
        desktop.hooks.window_cursor = [](void*, KingdomsWindow& window, int32_t cursor) {
            // The match animation cache owns the sequences for the entire battle.
            window.cursor_id = cursor;
        };
        desktop.hooks.dispatch_view_input = [](void* context) {
            auto& input = from(context);
            const video::ClockHooks clock{.seconds = elapsed};
            ui::hud::render_dispatch_view_input(
                input.desktop,
                video::video_scale_display_clock(input.state.display, clock),
                true,
                ui::hud::hud_drag_active(
                    input.game,
                    input.state.display,
                    clock,
                    input.state.battle_keys.ready()
                        ? input.state.battle_keys.access().drag_threshold
                        : 32U,
                    input.state.battle_keys.ready() ? input.state.battle_keys.drag_ticks() : 25U
                )
            );
        };
        desktop.hooks.resting_cursor = [](void* context, oa_ref32) {
            return static_cast<int32_t>(from(context).state.active_cursor);
        };
        desktop.hooks.refresh_selection = actions.refresh_selection;
        desktop.hooks.field_action = [](void* context, ui::hud::FieldAction action) {
            from(context).dispatch_action(action);
        };
    }

    /// Routes radar presses and playfield releases through the same order queue.
    void dispatch_action(ui::hud::FieldAction action) {
        using enum ui::hud::FieldAction;
        constexpr int32_t select_cursor = 15, first_non_order = 17;
        constexpr uint8_t normal_order = 1;
        const bool selects = (action == click && cursor == select_cursor) ||
                             (action == box && game.order_mode == normal_order);
        set_pointer_modifiers(state, selects ? PointerUse::selection : PointerUse::order);
        const orders::OrderGesture gesture{.flags = game.mouse_keys};
        switch (action) {
        case click:
            orders::sim_dispatch_order_command(gesture, 0, dispatch);
            if (state.field_double_click) {
                state.field_double_click = false;
                auto* unit = ui::hud::hovered_unit(desktop);
                if (unit != nullptr && unit->seat_byte == game.local_seat &&
                    (unit->flags & sim::core::walk::selected_mark) != 0) {
                    ui::hud::select_matching_types(
                        desktop,
                        state.double_click_selects ==
                            oa::ui::engine_settings::DoubleClickSelects::on_screen
                    );
                }
            }
            break;
        case stored: {
            constexpr uint32_t stored_point_armed = 4;
            const bool armed =
                !world.plain_command_byte && (game.command_flags & stored_point_armed);
            orders::sim_issue_stored_order(gesture, 0, dispatch);
            if (armed)
                report_orders();
            break;
        }
        case box:
            orders::sim_issue_or_select(gesture, 0, dispatch);
            break;
        case move:
            orders::issue_move_when_command_armed(
                game,
                world.tables,
                gesture,
                collected,
                selected,
                dispatch.random_state,
                dispatch.crt_seed,
                issue
            );
            break;
        }
        if (action != click || cursor == select_cursor || cursor >= first_non_order)
            return;
        report_orders();
    }

    /// Reads back the head of each selected unit's live order queue.
    void report_orders() {
        visit_selected(state, [&](KingdomsUnit& unit) {
            const auto* order = state.formations.order(unit.node_list);
            if (!order)
                return;
            const auto* name = state.labels.labels.at(order->kind).name;
            if (same_name(name, "Move_Ground") || same_name(name, "VTOL_Move")) {
                state.ordered_unit = &unit;
                state.arrived.reset();
                *state.report << "MOVE";
            } else {
                if (state.ordered_unit == &unit)
                    state.ordered_unit = nullptr;
                *state.report << "ORDER";
            }
            *state.report << " slot " << unit.slot_index << " " << name << " target XYZ "
                          << order->pos_x << ',' << order->pos_y << ',' << order->pos_z;
            if (order->target)
                *state.report << " target slot "
                              << state.pieces.hooks.unit_for_ref(&state, order->target)->slot_index;
            *state.report << '\n';
            if (state.camera && state.camera->turned())
                present::live::write_order_cell(order->pos_x, order->pos_z, state.report);
            if (state.camera && state.camera->turned() && state.picked_drawn_ground)
                *state.report << "Order target on the drawn ground\n";
            int queued = 0;
            for (uint32_t ref = unit.node_list; ref != 0 && queued < 8;) {
                const auto* node = state.formations.order(ref);
                if (node == nullptr)
                    break;
                ++queued;
                ref = node->next;
            }
            if (queued > 1)
                *state.report << "Order queue count " << queued << '\n';
        });
        // Shift while the order is given is the queue bit on the pointer.
        // Control is FORCE: it is the other bit the same pointer carries.
        constexpr uint32_t shift_bit = 4;
        constexpr uint32_t control_bit = 8;
        if (state.game.mouse_keys & shift_bit)
            *state.report << "Order queue bit\n";
        if (state.game.mouse_keys & control_bit)
            *state.report << "Order force bit\n";
    }

    /// Sends the cursor code selected by the command picker to the input dispatcher.
    void pick() {
        const auto& area = battle_pointer_area(state);
        const orders::CommandRect rect{area.x1, area.y1, area.x2, area.y2};
        auto& tables = world.tables;
        tables.command_rect = &rect;
        orders::IssueOrderHooks picker{};
        picker.context = this;
        picker.envs = issue.envs;
        picker.cursor_object = [](void* context) -> const orders::CursorObject* {
            return from(context).state.battle_map.get();
        };
        picker.inside_command_rect =
            [](void* context, const orders::CursorObject& panel, int32_t x, int32_t y) {
                return battle_pointer_mapped(from(context).state)
                           ? 0
                           : on_battle_radar(context, panel, x, y);
            };
        picker.cursor_hits_unit = [](void* context, KingdomsUnit* unit, const int32_t* point) {
            return cursor_hits(&from(context).state, unit, point);
        };
        picker.drag_held = [](void* context, KingdomsGame&) -> int32_t {
            return from(context).dragging;
        };
        picker.command_result = [](void* context, uint32_t command, int32_t skip) {
            auto& input = from(context);
            return orders::sim_best_order_command(command, skip, input.selected, input.dispatch);
        };
        picker.show_command = [](void* context, int32_t code) {
            auto& input = from(context);
            input.cursor = code;
            if (static_cast<uint32_t>(code) < input.state.cursors.size())
                ui::hud::select_hud_cursor(
                    input.desktop.hooks, input.state.cursors, static_cast<uint32_t>(code)
                );
        };
        int32_t point[] = {game.mouse_x, game.mouse_y};
        snap_building_site(state);
        orders::issue_command_at_point(game, tables, point, collected, picker);
        tables.command_rect = nullptr;
    }
};

/// The battle's console line is open and taking text.
[[nodiscard]] bool console_line_open(const Setup& state);

/// A box over the battle that dims what is beneath it, from back to front.
enum class BattleBox : uint8_t {
    none,
    aims,
    unit_info,
    diplomacy,
    late_player,
    menu,
    typed_line,
    question
};

/// Returns the box in front of the others, the only one of them that dims.
/// @param state the match
/// @return the box, or none while the battle shows without one
[[nodiscard]] BattleBox front_battle_box(const Setup& state);

/// Loads the console dialog, places it on the bottom edge and focuses its edit.
void open_console_line(Setup& state);

/// Inserts typed characters into the open line and matches the display keys.
void type_console_line(Setup& state, std::string_view text);

/// Submits the open line, then closes it.
void submit_console_line(Setup& state);

/// Closes the open line without opening the battle menu.
void close_console_line(Setup& state);

} // namespace match_calls

using namespace match_calls;

/// The match keeps pointers into its own records. Move ownership, never the records.
/// The report must outlive shutdown, which can also raise mission events.
struct LiveBattle {
    LiveBattle() = default;
    LiveBattle(const LiveBattle&) = delete;
    LiveBattle& operator=(const LiveBattle&) = delete;

    /// Has the turned view forget the match (defined in match_turned.cpp).
    ~LiveBattle();

    bool record_skirmish{};
    oa::app::ModStartGaps mod_gaps{};
    std::vector<oa::data::saves::ContentBrain> saved_brains{};
    /// The players whose saved brain is installed but did not start.
    std::vector<int32_t> failed_brains{};
    /// The failed start hands these to the setup's question.
    std::vector<oa::app::MutatorStartStop> mutator_stops{};
    /// A clean end or refusal clears the record. An interruption leaves it for the next run.
    oa::app::mutators_memory::Sentinel sentinel = oa::app::mutators_memory::Sentinel::disabled();

    std::optional<data::persist::SavedGame> resume{};
    /// Moments kept while this battle is watched. The match inside `state` shares them,
    /// and dropping that match keeps the moments for the next one.
    std::shared_ptr<RecordingKeyframes> recording_keyframes{};
    bool external_saves{};
    bool use_left_click{};
    /// The player's choices as the battle was last given them (set_battle_interface).
    ui::frontend::messages::InterfaceSettings interface_choices{};
    ui::screens_options::BattleVisuals visuals{}; ///< likewise (set_battle_visuals)
    /// Standard hacks of the view (set_battle_hacks).
    oa::data::mod_profile::UiRules hacks{};
    /// The profile this battle plays by, kept while it runs. Null plays by 4.0BB's rules.
    std::shared_ptr<const oa::data::mod_profile::ModProfile> played_profile{};
    PicturePace* pace{};     ///< the window's pace, absent without one
    GroundPicture* ground{}; ///< shell choice, including changes accepted during play
    /// The renderer that drew the previous frame; empty before the first.
    std::optional<oa::ui::engine_settings::Renderer> drawn{};
    /// How the software frame's battlefield is held, for each copy of it.
    std::optional<BattleShown> shown{};
    uint32_t display_frames{};
    /// The tick Watch from runs a recording to before its first picture, until it is there.
    std::optional<uint32_t> run_ahead_to{};
    /// A photo-mode jump, asked of the same seek the playback bar uses.
    std::optional<uint32_t> photo_seek{};

    /// Viewer time is separate from the speeds sent by the recorded players.
    struct ViewerClock {
        ViewerClock() = default;

        uint32_t milli{1000};
        double last_frame{};
        double fraction{};
        bool paused{};
        bool seeking{};
        uint8_t seat{};
    };

    std::optional<ViewerClock> viewer{};

    /// Who steps a battle nobody plays, such as Brain Lab's. Its ticks are
    /// theirs to spend, and so is the seat whose view shows.
    struct Watcher {
        void* context{}; ///< passed to `step`
        /// Plays the ticks the frame owes, none while the battle is held, and
        /// leaves the desktop drawn. Returns false when the clock stopped.
        ///
        /// `fixed` counts one normal tick a frame.
        bool (*step)(void* context, LiveBattle& battle, bool fixed){};
        /// What the match's brains are seated with; it outlives the battle.
        const BrainLabSeating* brains{};
        /// The part of the next tick gone by, from 0 to 1.
        double fraction{};
    };

    std::optional<Watcher> watcher{};
    std::ostringstream report{};
    std::unique_ptr<Setup> state{};
    /// The map, players and rules of a skirmish that came from a save, for Restart.
    /// Empty for one the room started, which the room still holds.
    std::shared_ptr<const ui::screens_skirmish::Battle> loaded{};
};

// Defined in runtime_match_view.cpp.

namespace match_calls {

/// Makes the picture of a walked battlefield, on the card where the card draws
/// it, and says how in the battle's `shown`.
/// @param[in,out] battle running match, walked and its panels drawn
/// @param drawn the renderer that draws it
/// @param told whether to name the renderer in the report
/// @return false when the card failed: the frame before stays, and Software draws the next
bool draw_battle_picture(LiveBattle& battle, oa::ui::engine_settings::Renderer drawn, bool told);

/// Says at which tick a battle stopped, and what it could not load.
///
/// @param state the match, whose `load_failure` is set
/// @return the sentence
std::string stopped_battle(const Setup& state);

} // namespace match_calls

// Defined in match_story.cpp.

/// Writes the first side whose name occurs in the mission's player line.
///
/// Player lines and side records do not share a spelling, so each character is
/// compared the same way the role words in the line are compared.
///
/// @param[out] side receives the matching side, and is left unchanged otherwise
/// @param description the Player row from the mission
/// @param sides the installation's side records
/// @param count how many of those records are filled
/// @return true when a side name occurred in the line
bool assign_declared_side(
    int8_t& side, std::string_view description, const KingdomsSide* sides, int32_t count
);

/// Puts the standard hacks that act while a battle is on in effect in its match.
/// @param[in,out] setup the battle's match
/// @param hacks the hacks, with the player's own changes
void take_view_hacks(Setup& setup, const oa::data::mod_profile::UiRules& hacks) noexcept;

} // namespace oa::kingdoms::app
