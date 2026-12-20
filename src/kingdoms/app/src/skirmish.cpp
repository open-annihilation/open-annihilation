// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Lifetime and loading of a skirmish or a campaign chapter.
#include "skirmish.hpp"
#include "oa/kingdoms/app/start.hpp"
#include "game_sound.hpp"

#include "campaign.hpp"
#include "campaign_save.hpp"
#include "campaign_restore.hpp"
#include "oa/kingdoms/ui/hud/radar_preview.hpp"
#include "input_script.hpp"
#include "load_clock.hpp"
#include "loading.hpp"
#include "match_state.hpp"
#include "lan.hpp"
#include "leader_board.hpp"
#include "diplomacy.hpp"
#include "match_display.hpp"
#include "menu_controls.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/ui/screens_options.hpp"
#include "oa/kingdoms/ui/screens_skirmish/room.hpp"
#include "oa/kingdoms/app/brain_play.hpp"
#include "oa/kingdoms/app/brain_publish.hpp"
#include "oa/app/brain_match.hpp"
#include "match_keys.hpp"
#include "match_motion.hpp"
#include "match_radar.hpp"
#include "match_terrain.hpp"
#include "terrain.hpp"
#include "oa/kingdoms/present/live/battle_camera.hpp"
#include "oa/kingdoms/present/live.hpp"
#include "oa/app/shell/structure_ground.hpp"
#include "oa/platform/files.hpp"
#include "match_trace.hpp"
#include "match_types.hpp"
#include "match_walk.hpp"
#include "picture_pace.hpp"
#include "prepare_seat.hpp"
#include "seat_picture.hpp"
#include "saved_units.hpp"

#include "oa/kingdoms/core/net.hpp"
#include "oa/kingdoms/netgame/records/setup_records.hpp"
#include "oa/netgame/match_records/seats.hpp"
#include "oa/kingdoms/platform/options.hpp"
#include "oa/kingdoms/audio/music/tracks.hpp"
#include "oa/kingdoms/audio/sound.hpp"
#include "oa/kingdoms/data/content_digest.hpp"
#include "oa/kingdoms/data/defs_units/categories.hpp"
#include "oa/kingdoms/data/defs_units/snapshot.hpp"
#include "oa/kingdoms/data/defs_effects/animations.hpp"
#include "oa/kingdoms/data/defs_sounds.hpp"
#include "oa/kingdoms/present/effects/match_emitters.hpp"
#include "oa/kingdoms/present/effects/render_effects_05.hpp"
#include "oa/kingdoms/present/effects/render_effects_06.hpp"
#include "oa/sim/particles_shared/pool.hpp"
#include "oa/kingdoms/present/effects/render_effects_07.hpp"
#include "oa/kingdoms/present/effects/render_effects_10.hpp"
#include "oa/kingdoms/present/effects/render_effects_04.hpp"
#include "oa/kingdoms/present/model/feature.hpp"
#include "oa/kingdoms/present/model/indexed_layers.hpp"
#include "oa/kingdoms/present/core/render_core_04.hpp"
#include "oa/kingdoms/present/core/render_core_21.hpp"
#include "oa/kingdoms/present/model/model_cache.hpp"
#include "oa/sim/sprite_animation.hpp"
#include "oa/kingdoms/present/model/pieces.hpp"
#include "oa/kingdoms/present/model/scene.hpp"
#include "oa/kingdoms/present/model/shot.hpp"
#include "oa/kingdoms/present/model/textures.hpp"
#include "oa/kingdoms/ui/console/dialog.hpp"
#include "oa/ui/engine_settings/escape.hpp"
#include "oa/kingdoms/ui/console/labels.hpp"
#include "oa/kingdoms/ui/console/message_ring.hpp"
#include "oa/kingdoms/ui/console/startup.hpp"
#include "oa/kingdoms/ui/console/unit_commands.hpp"
#include "oa/kingdoms/ui/frontend/messages.hpp"
#include "oa/kingdoms/ui/hud/battle_widgets.hpp"
#include "oa/kingdoms/ui/hud/order_marks.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/kingdoms/ui/hud/footprints.hpp"
#include "oa/kingdoms/netgame/records/transfer_records.hpp"
#include "oa/kingdoms/present/core/render_core_01.hpp"
#include "oa/kingdoms/ui/hud/commands.hpp"
#include "oa/kingdoms/ui/hud/unit_card.hpp"
#include "oa/kingdoms/ui/hud/playfield.hpp"
#include "oa/kingdoms/present/view/projection.hpp"
#include "oa/kingdoms/ui/hud/radar.hpp"
#include "oa/kingdoms/session/recorder.hpp"
#include "oa/kingdoms/sim/movement/goals.hpp"
#include "oa/kingdoms/sim/movement/vtol_goal.hpp"
#include "oa/kingdoms/sim/orders/air_patrol.hpp"
#include "oa/kingdoms/sim/orders/air_strike.hpp"
#include "oa/kingdoms/sim/orders/flying_goal.hpp"
#include "oa/kingdoms/sim/orders/vtol_flight.hpp"
#include "oa/kingdoms/sim/orders/vtol_formation.hpp"
#include "oa/kingdoms/sim/orders/landing_orders.hpp"
#include <cstring>
#include "oa/kingdoms/sim/orders/command_dispatch.hpp"
#include "oa/kingdoms/sim/combat/flight.hpp"
#include "oa/kingdoms/sim/combat/trails.hpp"
#include "oa/kingdoms/sim/core/battle.hpp"
#include "oa/kingdoms/sim/movement/grades.hpp"
#include "oa/kingdoms/sim/orders/vtol_build.hpp"
#include "oa/kingdoms/sim/orders/ground_orders.hpp"
#include "oa/kingdoms/sim/orders/chase_orders.hpp"
#include "oa/kingdoms/sim/orders/reclaim_orders.hpp"
#include "oa/kingdoms/sim/orders/seat_orders.hpp"
#include "oa/kingdoms/sim/orders/construction_orders.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"
#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/combat/hits.hpp"
#include "oa/kingdoms/ui/hud/messages.hpp"
#include "oa/kingdoms/sim/orders/placement.hpp"
#include "oa/kingdoms/sim/orders/order_text.hpp"
#include "oa/kingdoms/sim/movement/flyers.hpp"
#include "oa/sim/unit_script.hpp"
#include "oa/kingdoms/media/video/display.hpp"
#include "oa/kingdoms/media/video/player.hpp"
#include "oa/kingdoms/sim/core/session.hpp"
#include "oa/kingdoms/netgame/lobby/roster.hpp"
#include "oa/kingdoms/netgame/match_status/unit_stream.hpp"
#include "oa/kingdoms/sim/core/session.hpp"
#include "oa/kingdoms/netgame/match_status/status.hpp"
#include "oa/kingdoms/netgame/match_status/reports.hpp"
#include "oa/kingdoms/netgame/records/setup_records.hpp"
#include "oa/kingdoms/netgame/records/unit_records.hpp"
#include "oa/kingdoms/netgame/records/status_records.hpp"
#include "oa/kingdoms/netgame/records/delivery.hpp"
#include "oa/kingdoms/sim/ai/knowledge.hpp"
#include "oa/kingdoms/sim/ai/squads.hpp"
#include "oa/kingdoms/sim/scenario/mission_units.hpp"
#include "oa/base/game_math.hpp"
#include "oa/data/campaign_file.hpp"
#include "oa/sim/ai_shared.hpp"
#include "oa/kingdoms/sim/economy/pool.hpp"
#include "oa/kingdoms/sim/map/minimap.hpp"
#include "oa/kingdoms/sim/map/path_heap.hpp"
#include "oa/kingdoms/sim/map/paths.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/track.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"
#include "oa/kingdoms/sim/scenario/mission_end.hpp"
#include "oa/kingdoms/sim/scenario/mission_files.hpp"
#include "oa/kingdoms/sim/script/machine.hpp"
#include "oa/kingdoms/sim/script/program.hpp"
#include "oa/kingdoms/sim/scenario/victory.hpp"
#include "oa/kingdoms/sim/scenario/scenario_script.hpp"
#include "oa/kingdoms/sim/script/binding.hpp"
#include "oa/kingdoms/sim/script/unit_host.hpp"
#include "oa/audio/sound_keys.hpp"
#include "oa/base/bytes.hpp"
#include "oa/base/threads.hpp"
#include "oa/kingdoms/present/core/render_core_03.hpp"
#include "oa/kingdoms/present/core/render_core_15.hpp"
#include "oa/kingdoms/present/core/render_core_16.hpp"
#include "oa/kingdoms/present/core/render_core_04.hpp"
#include "oa/kingdoms/present/core/render_core_21.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/present/terrain.hpp"
#include "oa/kingdoms/present/terrain/sections.hpp"
#include "oa/kingdoms/present/terrain_cache.hpp"
#include "oa/platform/memory_status.hpp"
#include "oa/platform/system.hpp"
#include "oa/base/text/variant_path.hpp"
#include "oa/base/sha256.hpp"
#if __has_include("oa_engine_build.hpp")
#include "oa_engine_build.hpp"
#endif
#include "oa/base/text.hpp"
#include "oa/data/mission_bind.hpp"
#include "oa/app/shell/script_save.hpp"
#include "oa/sim/script_state.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/palette_sets.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/sim/features/objects.hpp"
#include "oa/kingdoms/sim/features/placement.hpp"
#include "oa/kingdoms/sim/features/update.hpp"
#include "oa/kingdoms/sim/features/scatter.hpp"
#include "oa/kingdoms/data/defs_features.hpp"
#include "oa/kingdoms/data/defs_movement.hpp"
#include "oa/kingdoms/data/defs_sides.hpp"
#include "oa/kingdoms/data/defs_canbuild.hpp"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/sim/core/commands.hpp"
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/kingdoms/present/view/start_and_cursor.hpp"
#include "oa/kingdoms/sim/core/mission_init.hpp"
#include "oa/kingdoms/sim/combat/trails.hpp"
#include "oa/kingdoms/sim/combat/slots.hpp"
#include "oa/kingdoms/sim/combat/shot_walk.hpp"
#include "oa/kingdoms/sim/core/pool.hpp"
#include "oa/kingdoms/sim/core/tick.hpp"
#include "oa/kingdoms/sim/visibility.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <array>
#include <bit>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <iostream>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <ostream>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sstream>
#include <stdexcept>
#include <vector>

#include "oa/data/mod_profile/games.hpp"
#include "oa/data/mutator_library/library.hpp"
#include "oa/data/mutators/loadout.hpp"
#include "oa/data/mutators/match_apply.hpp"
#include "oa/data/saves/save_mod.hpp"
#include "oa/data/saves/save_mutators.hpp"
#include "oa/platform/preferences.hpp"

#ifndef OA_ENGINE_VERSION
#error "OA_ENGINE_VERSION names the engine for a mutator's requirement"
#endif

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <sys/resource.h>
#endif

namespace oa::kingdoms::app {
namespace {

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
constexpr int32_t network_kind = 3;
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
constexpr int32_t start_marker = 1;
constexpr uint32_t normal_clock_scale = 30;
// Match storage covers the full range of the room's unit slider.
constexpr int32_t max_seat_units = OA_KINGDOMS_UNIT_MODULUS_MAX;
constexpr std::size_t slot_count = pool::seat_windows * max_seat_units + 1;

/// The display clock and match load timer have a common origin.
double elapsed(void*) {
    using Clock = std::chrono::steady_clock;
    static const auto origin = Clock::now();
    return std::chrono::duration<double>(Clock::now() - origin).count();
}

namespace palettes = formats::palette_sets;

/// A match keeps each palette's software ramp and its optional lookup tables
/// at a fixed address for the lifetime of the corresponding pictures.
struct MatchPalette {
    palettes::Palette colours{};
    palettes::TableSet tables{};
    present::palette::Ramp ramp{};
    present::palette::Set set{};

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

/// Retains the mission tables, decoded program and script machine across match loading.
struct ChapterLoad {
    std::string player{};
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

/// A model's wake uses one node per reserved vertex plus a sentinel.
/// Slot zero terminates the free list. All three passes use the same ring.
struct ModelWake {
    effects::WakeStorage storage{};
    static constexpr size_t capacity = std::tuple_size_v<decltype(storage.vertices)>;
    std::array<sim::map::SprayNode, capacity + 2> nodes{};
    oa_ref32 free_head{};

    ModelWake(oa_ref32 model, oa_ref32 link, oa_ref32 methods) {
        storage.slot.reference = link;
        storage.slot.operations = methods;
        storage.slot.head = 1;
        storage.owner = model;
        storage.buffer = 1;
        nodes[1].next = nodes[1].prev = 1;
    }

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

    ModelSmoke(oa_ref32 link) {
        storage.slot.reference = link;
        storage.slot.operations = static_cast<oa_ref32>(effects::ParticleOperations::smoke);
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

/// Keeps each instance's private points paired with its type's shared geometry.
struct MatchModel {
    std::unique_ptr<ModelWake> wake{};
    std::unique_ptr<ModelSmoke> smoke{};
    std::unique_ptr<present::model::ModelState> state{};
    present::model::LoadedGeometry* geometry{};

    /// Resolves the script's piece numbers and the owning model's local links.
    sim::script::calls::PieceTable table() {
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

    auto& node(oa_ref32 link) { return nodes.at((link - store.base) / sizeof(nodes.front())); }

    oa_ref32 end() const { return emitter.head; }

    oa_ref32 first() { return successor(end()); }

    oa_ref32 successor(oa_ref32 link) { return node(link).next; }

    auto& record(oa_ref32 link) { return node(link).particle; }

    void erase(oa_ref32 previous, oa_ref32 link, oa_ref32 next) {
        node(previous).next = next;
        node(next).previous = previous;
        recycled.at(store.available++) = link;
        --emitter.count;
    }
};

struct Setup {
    AssetStore& artwork;
    std::unique_ptr<MatchState> owned_state;
    KingdomsPlayerInfo (&info)[OA_KINGDOMS_PLAYER_RECORD_COUNT];
    KingdomsNetPlayerSetup seat_setup{};
    KingdomsGame& game;
    scenario::mission_state::Mission& selected;
    scenario::ScriptSchema schema{.header = {skirmish_kind}};
    KingdomsMatchSettings rules{settings};
    std::array<KingdomsUnit, slot_count> slots{};
    std::array<uint16_t, pool::hot_unit_bytes * max_seat_units / sizeof(uint16_t)> hot{};
    static constexpr auto plot_slots =
        pool::hot_radar_bytes * max_seat_units / sizeof(sim::orders::PlotMark);
    std::array<sim::orders::PlotMark, plot_slots> radar{};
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
    present::core::PictureRect play_area{};
    std::unique_ptr<ui::hud::Radar> battle_map{};
    ui::hud::RadarLoad radar_load{};
    MatchRadar radar_images{};
    std::optional<MatchSoftware> software{};
    std::vector<std::unique_ptr<ShotLayer>> shot_layers{};
    size_t next_layer{};
    MatchPalette effect_colours{};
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
    present::model::ModelCache geometry{};
    // One model per live unit and animated feature. Unit slot zero is unused,
    // leaving one model available for the building under the pointer.
    static constexpr auto model_count = slot_count + OA_KINGDOMS_FEATURE_ANIM_COUNT;
    std::array<present::model::BuildSlot, model_count> build_slots{};
    std::array<effects::EmitterSlot<effects::ParticleChain>, model_count> fires{};
    std::vector<effects::ParticleNode<effects::DamageFlame>> fire_nodes{};
    effects::ParticleStore<effects::DamageFlame> fire_store{};
    std::array<sim::orders::BuildSquadTable, OA_KINGDOMS_PLAYER_COUNT> order_tables{};
    std::array<sim::ai::knowledge::SeatHooks, OA_KINGDOMS_PLAYER_COUNT> ai_hooks{};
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
    std::array<KingdomsUnit*, slot_count> candidates{};
    // One patrol scan at a time, at most one reference per unit in the ten seat windows.
    sim::orders::RepairTargetList repairs{};
    std::array<oa_ref32, sim::orders::k_repair_target_limit> repair_units{};
    sim::orders::OrderQueueEnv order_queue{};
    sim::orders::OrderPieceEnv pieces{&order_queue};
    std::array<KingdomsPlayerPool, OA_KINGDOMS_PLAYER_COUNT> pools{};
    std::array<units::UnitMotion, slot_count + 1> motions{};
    std::array<int32_t, slot_count + 1> free_motions{};
    std::array<squads::SquadTable, OA_KINGDOMS_PLAYER_COUNT> squads{};
    std::array<squads::SquadLists, OA_KINGDOMS_PLAYER_COUNT> members{};
    static constexpr size_t member_capacity = std::bit_ceil(static_cast<size_t>(max_seat_units));
    std::array<oa_ref32, OA_KINGDOMS_PLAYER_COUNT * sim::orders::seat_squad_slots * member_capacity>
        member_slots{};
    std::array<sim::movement::Navigator, slot_count + 1> paths{};
    std::array<sim::movement::RemotePath, slot_count + 1> remote_paths{};
    std::array<sim::movement::LocalFlyer, slot_count + 1> local_flyers{};
    std::array<sim::movement::RemoteFlyer, slot_count + 1> remote_flyers{};

    sim::movement::RemoteFlyer* remote_flight(oa_ref32 ref) {
        const auto base = paths.size() + remote_paths.size() + local_flyers.size();
        return ref > base ? &remote_flyers.at(ref - base - 1) : nullptr;
    }

    void drop_flight_goal(oa_ref32 token) {
        order_queue.hooks.release_goal(this, token, 1);
        sim::orders::goal_store_release(goal_store, token);
    }

    // A single active order per unit, two temporary entries and reserved slot zero.
    std::array<sim::orders::KingdomsOrder, slot_count + 3> nodes{};
    std::array<uint8_t, slot_count + 3> used{};
    sim::orders::OrderStore orders{nodes.data(), used.data(), static_cast<uint32_t>(nodes.size())};
    std::array<uint8_t, (slot_count + 3) * sim::orders::goal_slot_bytes> goal_bytes{};
    std::array<uint8_t, slot_count + 3> goal_used{};
    sim::orders::GoalStore goal_store{
        goal_bytes.data(), goal_used.data(), static_cast<uint32_t>(goal_used.size())
    };

    uint8_t* goal_slot(oa_ref32 token) { return goal_store.slot(token); }

    using GoalOwner = sim::orders::OrderTarget::Owner;

    GoalOwner goal_owner(oa_ref32 token) { return goal_store.read<GoalOwner>(token); }

    static constexpr oa_ref32 rectangle_goal = sim::orders::GoalStore::rectangle;
    static constexpr oa_ref32 circle_goal = sim::orders::GoalStore::circle;
    static constexpr oa_ref32 ring_goal = sim::orders::GoalStore::ring;

    static bool fixed_goal(oa_ref32 kind) {
        return kind == rectangle_goal || kind == circle_goal || kind == ring_goal;
    }

    template <class Goal>
    Goal read_goal(oa_ref32 token) {
        return goal_store.read<Goal>(token);
    }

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
    /// One stamp per section. Zero means the section's texture is not uploaded.
    std::vector<uint32_t> section_used{};
    uint32_t section_clock{1};
    /// Sections stamped at or above this belong to the desktop pass being drawn.
    /// Zero means that pass has not pinned any handle yet.
    uint32_t ground_pin{};
    /// Graphic units the machine's terrain row allows, and how many are uploaded.
    uint32_t ground_unit_budget{};
    uint32_t ground_units_live{};
    /// Sections released to stay inside the row, and sections uploaded this match.
    uint32_t ground_evictions{};
    uint32_t ground_uploads{};
    /// Sections are uploaded when the camera draws them, not all at load.
    bool ground_on_demand{};
    std::optional<present::terrain::GroundPalette> indexed_ground{};
    present::core::ImageBuffers ground_sheets{};
    present::terrain::GroundSheet held_sheet{};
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
    /// OA_KINGDOMS_POINTER_CURSOR was 1 at setup: each pointer event names the cursor.
    bool pointer_cursor_report{};
    /// Drawn-frame digests at two ticks, empty until that frame has been drawn.
    std::array<uint32_t, 2> castle_picture_tick{};
    std::array<std::array<char, sha::hex_size>, 2> castle_picture_hex{};
    TerrainLoadHooks terrain_hooks{};
    std::optional<AssetData> terrain_file{};
    sim::features::FeatureObjects feature_objects{game};
    MatchPalette ground{}, scenery_colours{};
    std::array<MatchPalette, OA_KINGDOMS_SIDE_SLOT_COUNT> model_colours{}, build_colours{};
    std::array<uint8_t, 512 * 512> model_tile{};
    /// The pace of a match with no window to time.
    FixedPace fixed_pace{};
    /// The program's own pace, or the fixed one above.
    PicturePace* pace{&fixed_pace.pace};
    int32_t texture_key{};
    std::vector<const char*> sound_names{};
    std::optional<ChapterLoad> chapter{};
    std::optional<data::persist::SavedGame> resume{};
    /// Set for a match opened from a save, including after the bank is released.
    bool resume_loaded{};
    std::vector<scenario::ScenarioMarker> markers =
        std::vector<scenario::ScenarioMarker>(occupied_seats);
    scenario::ActiveMapScript script{};
    goals::Controller objectives{};
    outcome::EndState end{};
    outcome::EndHooks end_hooks{};
    uint8_t timed_defeat{};
    pool::GodSchedule gods{};
    video::DisplayTables display{};
    video::Countdowns timers{};
    music::MusicPlayer player{};
    std::string_view load_failure{};
    uint32_t runtime_seed{1};
    /// Stream of the rolls made while a match loads: water waves, feature
    /// facing and the slots of a mission's own units. It starts at the match
    /// seed and is separate from the tick's stream, which starts there too.
    uint32_t load_seed{1};
    /// Stream of the per-frame redraw rolls. The menus drew from it first: the
    /// order of their music, then the order of the computer players' names.
    uint32_t picture_seed{1};
    // Each model owns a list head. Construction particles share the following slots.
    std::vector<effects::EnergyNode> sparks{};
    effects::EnergyStore energy{{}, 0, {}, runtime_seed, {}};
    // The first slot is the circular list head. A new match has no live sprites.
    std::vector<effects::SpriteNode> sprite_nodes{{1, 1, {}}};
    std::vector<oa_ref32> spare_sprites{};
    effects::WorldSprites world_sprites{{1, sprite_nodes}, 1};
    effects::WorldEffects world_effects{game, explosions, runtime_seed};
    std::vector<present::core::PicturePoint> bolt_points{};
    // A single map visit can return every occupied slot once.
    std::array<const KingdomsUnit*, slot_count> bolt_targets{};
    tick::MatchClock clock{.runtime_seed = &runtime_seed, .command_line = ""};
    tick::TickHooks hooks{};
    sim::core::walk::WalkHooks walk{};
    std::filesystem::path trace_path{};
    std::ofstream trace{};
    std::ostream* report{};
    std::size_t sampled{};
    std::size_t snapshot_tick{};
    bool presenting{};
    std::optional<formats::gui::Widget> panel_root{};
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
    bool trace_failed{};
    tick::MatchStartArgs start{};
    records::StartRoster& roster;
    records::UnitStateCursors state_cursors{};
    records::RecordSession& delivery;
    KingdomsNetSession network{};
    records::Session session{game, network, env, info, {}};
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
    std::array<std::unique_ptr<HailSpray>, sim::combat::ShotPool::capacity> hail_sprays{};
    std::array<std::unique_ptr<effects::FlameEmitter>, sim::combat::ShotPool::capacity> flames{};
    std::array<WaveEmitter, sim::combat::ShotPool::capacity> waves{};
    std::vector<oa_ref32> wave_pictures{};
    std::vector<effects::ParticleNode<effects::FlameParticle>> flame_nodes{};
    effects::ParticleStore<effects::FlameParticle> flame_store{};
    sim::features::FeatureEvents feature_events{feature_objects, runtime_seed};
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
    std::array<MatchModel, model_count> models{};
    std::array<std::optional<ModelSmoke>, OA_KINGDOMS_FEATURE_ANIM_COUNT> feature_smoke{};
    // A model keeps one spray for its life and a flying piece one for its
    // flight, so the sprays never outnumber the models and pieces together.
    static constexpr auto spray_count =
        model_count + static_cast<size_t>(sim::script::calls::flying_capacity);
    std::array<std::unique_ptr<ModelSpray>, spray_count> sprays{};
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

    std::array<ScriptSound, slot_count> script_sounds{};
    std::array<std::optional<sim::script::UnitHost>, slot_count> hosts{};
    std::array<sim::script::UnitScriptSlot, slot_count> machines{};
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
    ui::frontend::messages::ExtraGameSettings extra_settings{};
    std::array<uint16_t, slot_count> ordinary{};
    std::array<uint16_t, slot_count> gates{};
    ui::frontend::messages::InterfaceSettings options{};
    ui::frontend::messages::VisualSettings visual{
        .anti_alias = 1, .draw_shadows = 1, .shading = 1, .unit_redraw_pct = 101
    };
    ui::console::UnitKeys keys{};
    int32_t pending_key{};
    /// A screen a key asked the application to open. Taken after each key.
    BattleAction requested{};
    present::core::CursorDisplay pointer{};
    bool pointer_seen{};
    bool pointer_focused{};
    /// The last pointer event reached the field's command picker, not a panel.
    bool pointer_on_field{};
    std::unique_ptr<MenuInput> battle_controls{};
    bool external_saves{};
    std::unique_ptr<MenuInput> pause_menu{};
    formats::gui::Widget pause_root{};
    std::pair<int32_t, int32_t> pause_shift{};
    std::unique_ptr<MenuInput> exit_menu{};
    formats::gui::Widget exit_root{};
    /// The leader board the scorecard key shows.
    LeaderBoardScreen leader_board{};
    /// The diplomacy dialog of a network battle, while it is open.
    std::unique_ptr<DiplomacyScreen> diplomacy{};
    /// The console's chat recipients, which the diplomacy dialog shows and sets.
    ui::console::ConsoleDialog console{};
    bool console_recipients{};
    /// The release of the press that closed the dialog still belongs to it.
    bool diplomacy_release{};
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
    MatchWalk walk_state{env, scripts, info, selected, gods, script, features, types, animations};
    // Transformed points, projected points and the assembly workspace.
    std::array<std::byte, 2400 + 1600 + 160> points{};
    std::array<std::vector<uint8_t>, OA_KINGDOMS_PLAYER_COUNT> los{};

    LanRoom* room{};
    /// The recording this battle shows, when it shows one, and its records' buffer.
    std::optional<session::demo::Playback> recorded{};
    std::vector<uint8_t> recorded_packet{};
    /// The battle follows the display's clock, and not one tick for each frame.
    bool display_clock{};
    /// Canonical loadout text recorded with a match save. Empty writes no account.
    std::string mutator_loadout;
    /// The mod recorded with a match save. Empty writes no account.
    std::optional<oa::data::saves::SavedMod> saved_mod;
    /// The side this match plays. Null is the side the original game ships.
    const oa::data::limits::MapSide* map_side{};
    /// Brains seated for this match. Empty leaves the original computer player.
    std::unique_ptr<BrainMatch, BrainMatchDelete> brain_match{};
    OwnerStream owner_state{env, goal_store, order_queue, walk, load_failure};

    Setup(AssetStore& store, MatchState& state);
    ~Setup();
    Setup(const Setup&) = delete;
    Setup& operator=(const Setup&) = delete;
};

/// The two build labels are stored as references in the match.
constexpr std::string_view build_labels[] = {"Feb 17 2000", "17:45:38"};

KingdomsGame& allocate_match(MatchState& setup) {
    sim::map::TailStore store{setup.storage.data(), static_cast<uint32_t>(setup.storage.size())};

    struct Seats {
        KingdomsPlayerInfo* info;
        oa_ref32 next;
    } seats{setup.info, 0};

    const sim::map::MatchAllocHooks hooks{
        .context = &seats,
        .build_labels =
            [](void*, oa_ref32& date, oa_ref32& time) {
                date = 1;
                time = std::size(build_labels);
            },
        .prepare_seat =
            [](void* context, KingdomsPlayer& seat) {
                auto& records = *static_cast<Seats*>(context);
                const auto slot = records.next++;
                prepare_seat(seat, records.info[slot], slot + 1);
            }
    };
    return *sim::map::sim_alloc_game_object(store, {.seconds = elapsed}, setup.snapshots, hooks);
}

} // namespace

MatchState::MatchState() : game(allocate_match(*this)) {
    selected.header = {skirmish_kind};
    game.mission = 1;
    game.mission_end = 1;
}

namespace {
Setup::Setup(AssetStore& store, MatchState& state)
    : artwork(store), info(state.info), game(state.game), selected(state.selected), env(state.env),
      roster(state.roster), delivery(state.delivery), reports(state.reports) {
    end.lists.enabled = 1;
    reset_skirmish_interface(options);
    commands.state.interface_options = &options;
    commands.state.visual = &visual;
    speed = std::bit_cast<sim::core::commands::GameSpeed>(options);
    video::video_set_time_scale(display, normal_clock_scale, timers, {.seconds = elapsed});
}

Setup& display_match(void* context);

/// Releases the building's layers and model before reusing the preview unit.
void release_build_preview(Setup& setup, oa_ref32 model) {
    if (model != setup.selection.machine)
        records::not_implemented("build preview reference");
    setup.env.calls.release_script_machine(&setup, model);
    setup.selection.machine = 0;
}

Setup::~Setup() {
    if (selection.machine)
        release_build_preview(*this, selection.machine);
    for (auto& layer : shot_layers)
        software->backend.release_surface(layer->picture.texture);
    if (env.units) {
        // After the score panel opens, the last unit messages still take the
        // desktop text lock. A local battle has no network chat panel.
        ui::hud::Desktop desktop{game, slots, hot, definitions};
        desktop.hooks.context = battle.hooks.context;
        desktop.hooks.gui_lock = battle.hooks.text_lock;
        desktop.hooks.enter = [](void* context, oa_ref32 lock) {
            (void)display_match(context).battle.hooks.enter(context, lock);
        };
        desktop.hooks.leave = battle.hooks.leave;
        desktop.hooks.find_panel = [](void*, const char*, const char*) {
            return ui::hud::DesktopPanel{};
        };
        commands.state.desktop = &desktop;
        pool::sim_free_unit_pool(env, announcements.death);
        commands.state.desktop = nullptr;
    }
    if (battle_map &&
        (battle_map->picture_surface || battle_map->mapped_surface || battle_map->final_surface ||
         battle_map->mapped_texture || battle_map->final_texture))
        ui::hud::release_radar_pictures(*battle_map, radar_images.setup());
    if (held_sheet.block)
        ground_sheets.release(held_sheet.block);
    for (int32_t i = 0; i < terrain.tile_set.count; ++i) {
        auto handle = sections[static_cast<std::size_t>(i)].texture;
        software->backend.release_surface(handle);
    }
    effects::render_clear_effects_on_leave(world_sprites);
    effects::render_free_explosion_classes(explosions);
    data::defs_sounds::reset(&sounds);
    if (sound_device && game.sound_count)
        audio::sound::audio_free_sound_handles(
            game,
            {.context = sound_device, .free_sample = [](void* context, oa_ref32 sample) {
                 oa::audio::mixer_release_sample(static_cast<GameSound*>(context)->mixer, sample);
             }}
        );
    data::defs_effects::reset(&spray.flames);
    scenario::sim_close_map_script(script, load.script_hooks);
}

Setup& match(void* context) {
    return *static_cast<Setup*>(context);
}

KingdomsPlayerInfo* player_info(void* context, oa_ref32 ref) {
    if (!ref || ref > OA_KINGDOMS_PLAYER_RECORD_COUNT)
        records::not_implemented("player info");
    return &match(context).info[ref - 1];
}

netgame::lobby::RosterHooks match_roster(Setup& setup) {
    return {
        .context = &setup,
        .info_for = player_info,
        .set_status = set_status<player_info>,
        .mission_kind =
            [](void* context, oa_ref32) {
                return static_cast<uint32_t>(
                    mission::campaign_kind(&match(context).selected.header)
                );
            },
        // With no language table selected, text lookup returns its key.
        .lookup = [](void*, const char* key) { return key; }
    };
}

void name_seat(Setup& setup, uint8_t index, int8_t mode, int8_t side, const char* name) {
    const auto hooks = match_roster(setup);
    netgame::lobby::net_init_named_seat(
        setup.game,
        index,
        mode,
        side,
        name,
        setup.chapter ? setup.chapter->player.c_str() : nullptr,
        hooks
    );
    auto& info = setup.info[index];
    info.colour = index;
    info.unit_modulus_low = static_cast<uint16_t>(setup.rules.unit_modulus);
}

/// Resolves the map program's string operand and passes its stack arguments
/// to the same mission commands that operate on the live unit pool.
int32_t mission_command(void* owner, uint32_t index, const uint32_t* args, size_t argc) {
    auto& state = match(owner);
    auto& chapter = *state.chapter;
    chapter.command_error = nullptr;
    const auto& commands = chapter.image->strings;
    std::array<uint32_t, oa::sim::script_vm::stack_capacity> words{};
    if (index >= commands.size() || argc > words.size())
        records::not_implemented("mission command operands");
    if (argc)
        std::copy_n(args, argc, words.begin());
    int32_t count = static_cast<int32_t>(argc);
    return static_cast<int32_t>(map_script::sim_exec_mission_command(
        state.script.holder.script,
        state.game,
        {state.env.units, static_cast<size_t>(state.env.unit_count)},
        commands[index].c_str(),
        count,
        words.data(),
        state.load.script_hooks.owner
    ));
}

int32_t mission_value(void* owner, int32_t selector, int32_t first, int32_t, int32_t, int32_t) {
    auto& state = match(owner);
    return static_cast<int32_t>(map_script::cob_get_mission_value(
        state.game,
        state.rules,
        {state.env.units, static_cast<size_t>(state.env.unit_count)},
        selector,
        first,
        state.load.script_hooks.owner
    ));
}

/// Runs a named map event with the same four local slots as a unit script.
void call_map_script(
    void* owner,
    map_script::MapScript& script,
    const char* name,
    int32_t callback,
    int32_t immediate,
    int32_t count,
    int32_t a,
    int32_t b,
    int32_t c,
    int32_t d
) {
    namespace vm = oa::sim::script_vm;
    namespace us = oa::sim::unit_script;
    auto& state = match(owner);
    if (&script != &state.script.holder.script || callback || count < 0 ||
        static_cast<uint32_t>(count) > us::max_arguments)
        records::not_implemented("map script call");
    auto& chapter = *state.chapter;
    if (std::string_view(name) == "TriggerHit")
        ++chapter.trigger_hits;
    us::UnitScript<vm::Vm> program{&chapter.owner->machine};
    const auto names = sim::script::script_names(*chapter.image, state.names);
    const auto result = us::unit_script_call_name(
        program,
        name,
        names,
        vm::find_script,
        {{a, b, c, d}, static_cast<uint32_t>(count)},
        us::CallForm::arguments,
        immediate ? us::ScriptRun::immediate : us::ScriptRun::deferred
    );
    if (result == us::ScriptCallStatus::fault) {
        if (!chapter.command_error)
            records::not_implemented(name);
        if (state.load_failure.empty())
            state.load_failure = chapter.command_error;
        if (state.report)
            *state.report << "Map event " << name << " stopped at " << chapter.command_error
                          << ".\n";
    }
}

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
) {
    using Position = std::array<int32_t, 3>;
    const auto words = [](const sim::map::CellPoint* value) {
        return value ? Position{value->x, value->y, value->z} : Position{};
    };
    const auto position = words(point);
    const auto from = words(first);
    const auto to = words(last);
    sim::orders::order_issue_built(
        script,
        gate,
        unit,
        target,
        point ? position.data() : nullptr,
        count,
        extra,
        mode,
        rectangle,
        first ? from.data() : nullptr,
        last ? to.data() : nullptr,
        match(owner).order_queue
    );
}

/// These spell flags are common to the seat AI, order choice and the nearby search.
uint8_t melee_query(void* owner, const KingdomsWeapon& spell) {
    return match(owner).walk_state.melee_spell(spell.behavior);
}

uint32_t stone_behavior(void* owner, oa_ref32 behavior) {
    return match(owner).walk_state.spell_kind(behavior) == defs::BehaviorKind::line_stone;
}

uint8_t stone_query(void* owner, const KingdomsWeapon& spell) {
    return static_cast<uint8_t>(stone_behavior(owner, spell.behavior));
}

uint32_t freeze_behavior(void* owner, oa_ref32 behavior) {
    const auto kind = match(owner).walk_state.spell_kind(behavior);
    return kind == defs::BehaviorKind::line_frozen || kind == defs::BehaviorKind::remote_frozen;
}

uint8_t freeze_query(void* owner, const KingdomsWeapon& spell) {
    return static_cast<uint8_t>(freeze_behavior(owner, spell.behavior));
}

uint8_t mind_query(void* owner, const KingdomsWeapon& spell) {
    const auto kind = match(owner).walk_state.spell_kind(spell.behavior);
    return kind == defs::BehaviorKind::line_mind || kind == defs::BehaviorKind::remote_mind;
}

uint8_t spell_behavior(void* owner, const KingdomsWeapon& spell, int32_t query) {
    switch (query) {
    case 0x14:
        return melee_query(owner, spell);
    case 0x1c:
        return stone_query(owner, spell);
    case 0x20:
        return freeze_query(owner, spell);
    case 0x24:
        return mind_query(owner, spell);
    default:
        records::not_implemented("spell behavior query");
    }
}

/// Nearby searches and impacts share the installed damage category table.
int32_t spell_damage(void* owner, const KingdomsWeapon& spell, const KingdomsUnit& target) {
    const auto& state = match(owner);
    const auto& types = state.active_types;
    return static_cast<int32_t>(sim::orders::sim_lookup_unit_damage(
        spell, &target, state.definitions, {types.damage_headers, types.damage_nodes}
    ));
}

uint16_t mission_type(void* owner, const char* name) {
    return static_cast<uint16_t>(match(owner).load.script_hooks.owner.type_id(owner, name));
}

/// Binds the mission's program and both placement passes to the live match.
void bind_story(Setup& setup) {
    auto& hooks = setup.load.script_hooks;
    hooks.context = &setup;
    auto& script = hooks.owner;
    setup.walk_state.events = &script;
    script.invoke = call_map_script;
    script.missing_command = &setup.chapter->command_error;
    script.tokenize =
        [](void* owner, map_script::CommandWords& words, const char* line, const char* end) {
            auto& text = match(owner).chapter->command;
            ui::console::console_tokenize_line(text, line, end);
            words.count = text.tokens.count;
            for (int32_t i = 0; i < words.count; ++i)
                words.words[static_cast<size_t>(i)] = ui::console::console_get_token(text, i, "");
        };
    script.find_def = [](void* owner, const char* name) -> const KingdomsUnitDef* {
        auto& state = match(owner);
        const auto id = state.load.script_hooks.owner.type_id(owner, name);
        return id && id < static_cast<uint32_t>(state.env.def_count) ? &state.env.defs[id]
                                                                     : nullptr;
    };
    script.unit_seat = [](void* owner, const KingdomsUnit& unit) -> KingdomsPlayer* {
        if (!unit.seat || unit.seat > OA_KINGDOMS_PLAYER_RECORD_COUNT)
            return nullptr;
        return &match(owner).game.players[unit.seat - 1];
    };
    script.mission_scale = setup.selected.cell_scale;
    script.queue = &setup.order_queue;
    auto& pieces = setup.pieces;
    auto& commands = setup.chapter->orders.emplace(
        sim::orders::OrderTextHooks{pieces.choice, setup.game, pieces.view, pieces.assist_mode}
    );
    commands.issue_order = issue_match_order;
    commands.find_unit_type_id = mission_type;
    commands.send_carry_link = [](void* owner,
                                  KingdomsUnit& child,
                                  KingdomsUnit& carrier,
                                  int32_t piece,
                                  int32_t mode,
                                  int32_t play) {
        auto& ground = match(owner).walk.world.ground;
        ground.send_carry_link(ground.carry, child, &carrier, piece, mode, play);
    };
    script.order_text = &commands;
    script.deaths = &setup.announcements.death;
    auto& heights = setup.chapter->heights;
    heights.context = &setup;
    heights.footprint_height = [](void* owner, const KingdomsUnitDef* def, uint32_t cell) {
        auto& state = match(owner);
        const auto& yard = state.types.units.at(def->id).assets.yard;
        return sim::map::map_footprint_base_height(*def, yard.data(), cell, state.env.map);
    };
    script.heights = &heights;
    setup.hooks.camera_start = [](void* owner) {
        auto& state = match(owner);
        const auto count = static_cast<int32_t>(state.selected.rule_count);
        if (count > 0 && static_cast<size_t>(count) > state.markers.size())
            records::not_implemented("mission start marker count");
        present::view::render_set_camera_to_start_entry(
            state.game, state.markers.data(), count, state.load.script_hooks.owner
        );
    };
    setup.hooks.spawn_units = [](void* owner) {
        auto& state = match(owner);
        auto& chapter = *state.chapter;
        // The mission's own units are placed while the match loads, so each
        // slot is drawn from the loading stream, after the map's rolls. A unit
        // the mission program adds later draws from the tick stream.
        uint32_t* const tick_stream = std::exchange(state.env.slot_seed, &state.load_seed);
        scenario::mission_units::sim_spawn_mission_units(
            state.selected,
            chapter.placements,
            chapter.names,
            chapter.placed,
            state.load.script_hooks.owner,
            state.start.missing_service
        );
        state.env.slot_seed = tick_stream;
    };
    hooks.file_length = [](void* owner, const char* path) -> int32_t {
        if (!path)
            return 0;
        const auto length = match(owner).catalogue.files->file_size(path);
        return length <= INT32_MAX ? static_cast<int32_t>(length) : 0;
    };
    hooks.file_bytes = setup.scripts.hooks.read;
    hooks.register_image = [](void* owner,
                              formats::cob::CobProgram&& image) -> formats::cob::CobProgram& {
        return match(owner).chapter->image.emplace(std::move(image));
    };
    hooks.release_image = [](void* owner, formats::cob::CobProgram&) {
        match(owner).chapter->image.reset();
    };
    hooks.owner.init_script = [](void* owner, map_script::MapScript&, const char* title) {
        namespace vm = oa::sim::script_vm;
        auto& state = match(owner);
        const auto profile = sim::script::machine::profile(
            state.scripts.time_scale,
            {.context = owner,
             .play_sound =
                 [](void* context, uint32_t index, int32_t kind) {
                     auto& active = match(context);
                     const auto& names = active.chapter->image->strings;
                     if (index >= names.size())
                         records::not_implemented("mission sound name");
                     return map_script::play_mission_cue(
                         active.game, names[index].c_str(), kind, active.load.script_hooks.owner
                     );
                 },
             .mission_command = mission_command,
             .get_unit_value = mission_value,
             .set_unit_value =
                 [](void* context, int32_t selector, int32_t value) {
                     auto& active = match(context);
                     map_script::cob_set_mission_value(
                         active.game,
                         active.rules,
                         active.end.lists,
                         selector,
                         value,
                         active.load.script_hooks.owner
                     );
                 },
             .query_common_values = true,
             .random_bounded =
                 [](void* context, uint32_t bound) {
                     return oa::base::game_math::random_bounded(
                         *match(context).env.draw_state, bound
                     );
                 },
             .mission_error = &state.chapter->command_error}
        );
        state.chapter->owner.emplace(
            sim::script::program::ScriptOwner{title, vm::Vm(vm::Program{}, profile)}
        );
    };
    hooks.owner.alloc_script_state = [](void* owner, map_script::MapScript&, void* image) {
        sim::script::program::cob_alloc_script_state(
            *match(owner).chapter->owner, static_cast<formats::cob::CobProgram*>(image)
        );
    };
    hooks.owner.save_pieces = [](void* owner,
                                 map_script::MapScript&,
                                 oa::data::save_bank::Bank* bank) {
        auto& chapter = *match(owner).chapter;
        if (!chapter.owner || !chapter.image ||
            !oa::app::shell::write_script_state(
                *bank, chapter.owner->machine, *chapter.image, {sim::script::machine::thread_count}
            ))
            throw std::runtime_error("could not save the mission script");
    };
    hooks.owner.load_pieces = [](void* owner,
                                 map_script::MapScript&,
                                 oa::data::save_bank::Bank* bank) {
        auto& chapter = *match(owner).chapter;
        if (!chapter.owner || !chapter.image ||
            !oa::app::shell::read_script_state(
                *bank, chapter.owner->machine, *chapter.image, {sim::script::machine::thread_count}
            ))
            throw std::runtime_error("could not restore the mission script");
    };
    hooks.destroy_owner = [](void* owner, map_script::MapScript&) {
        match(owner).chapter->owner.reset();
    };
    hooks.player_info = [](void* owner, const KingdomsPlayer& seat) -> KingdomsPlayerInfo& {
        return *player_info(owner, seat.player_info);
    };
    hooks.init_seat = [](void* owner, uint8_t index, uint8_t mode, int8_t side, const char* name) {
        auto& state = match(owner);
        name_seat(
            state,
            index,
            static_cast<int8_t>(mode),
            side,
            index ? name : state.chapter->player.c_str()
        );
    };
}

} // namespace

void take_vacant_seats(KingdomsGame& match, const KingdomsGame& room) noexcept {
    for (size_t i = 0; i < std::size(match.players); ++i) {
        if (room.players[i].occupied)
            continue;
        const auto settings = match.players[i].player_info;
        match.players[i] = room.players[i];
        match.players[i].player_info = settings;
    }
}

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
) {
    for (int32_t index = 0; index != count; ++index) {
        const std::string_view name(sides[index].name);
        if (name.empty())
            continue;
        const auto found = std::search(
            description.begin(),
            description.end(),
            name.begin(),
            name.end(),
            [](char left, char right) { return same_name({&left, 1}, {&right, 1}); }
        );
        if (found == description.end())
            continue;
        side = static_cast<int8_t>(index);
        return true;
    }
    return false;
}

namespace {

/// Uses the campaign's seat declarations, with additional seats supplied by placements.
std::string
read_chapter(Setup& setup, const Campaign& story, std::string_view source, std::ostream& out) {
    namespace tdf = formats::tdf;
    namespace files = scenario::mission_files;
    auto& chapter = setup.chapter.emplace();
    chapter.player = story.journal.player();
    tdf::OwnedDocument document;
    if (!document.parse(source))
        return "Could not read mission data.";
    const auto* header = tdf::find_child(document.root(), "GlobalHeader");
    constexpr auto section = "Map Data";
    const auto* map = tdf::find_child(header, section);
    if (!map)
        return "Mission has no Map Data.";
    auto& selected = setup.selected;
    out << "Campaign file: " << selected.strings[0]
        << "\nMission description: " << oa::data::campaign_file::description(selected) << '\n';
    auto& objectives = setup.objectives;
    const goals::ConditionSource condition_keys{
        &document, [](void* owner, const char* key) {
            auto& data = *static_cast<tdf::OwnedDocument*>(owner);
            return tdf::find_value(tdf::find_child(data.root(), "GlobalHeader"), key);
        }
    };
    if (!goals::sim_bind_mission_conditions(objectives, selected.header, condition_keys))
        return "Could not register mission objectives.";
    auto& lists = setup.end.lists;
    lists.victory_count = objectives.victory_count;
    lists.defeat_count = objectives.defeat_count;
    for (int32_t i = 0; i < lists.victory_count; ++i)
        lists.victory[i] = static_cast<oa_ref32>(1 + i);
    for (int32_t i = 0; i < lists.defeat_count; ++i)
        lists.defeat[i] = static_cast<oa_ref32>(1 + outcome::group_capacity + i);
    out << "Mission objectives: " << lists.victory_count << " victory, " << lists.defeat_count
        << " defeat.\n";
    for (int32_t i = 0; i < lists.victory_count; ++i) {
        const auto& objective = objectives.victory[static_cast<size_t>(i)];
        if (objective.kind == goals::Kind::move_unit_to_radius)
            out << "MoveUnitToRadius " << objective.type_name << " at " << (objective.point.x >> 20)
                << ',' << (objective.point.z >> 20) << " radius " << (objective.radius >> 20)
                << '\n';
        if (objective.kind == goals::Kind::kill_all_of_type)
            out << "KillAllOfType " << objective.type_name << '\n';
    }
    for (int32_t i = 0; i < lists.defeat_count; ++i) {
        const auto& objective = objectives.defeat[static_cast<size_t>(i)];
        if (objective.kind == goals::Kind::all_units_killed_of_type)
            out << "AllUnitsKilledOfType " << objective.type_name << '\n';
    }
    selected.cell_scale = scale;
    auto& rules = setup.rules;
    rules.unit_modulus = tdf::get_int(header, "MaxUnits", favourite_units);
    if (rules.unit_modulus < 1 || rules.unit_modulus > max_seat_units)
        return "Mission unit limit outside the match pool.";
    rules.los_on = tdf::get_int(header, "LineOfSight", 1) != 0;
    rules.mapping_on = tdf::get_int(header, "Mapping", 0) != 0;
    rules.disable_map_script = 0;
    for (size_t i = 0; i < std::size(selected.seats); ++i) {
        auto& seat = selected.seats[i];
        seat.colour = -1;
        const auto key = "Player" + std::to_string(i + 1);
        const char* row = tdf::find_value(header, key.c_str());
        if (!row)
            continue;
        const std::string_view description(row);
        const auto has = [&](std::string_view token) {
            return std::search(
                       description.begin(),
                       description.end(),
                       token.begin(),
                       token.end(),
                       [](char a, char b) { return same_name({&a, 1}, {&b, 1}); }
                   ) != description.end();
        };
        const bool active = has("strategic"), passive = has("passive");
        const bool opponent = has("opponent"), ally = has("ally"), neutral = has("neutral");
        seat.present = i == 0 || active + passive + opponent + ally + neutral == 2;
        seat.units_live = active && !passive;
        seat.alliance = neutral ? 0 : ally ? 1 : opponent ? 2 : 0;
        assign_declared_side(seat.side, description, setup.game.sides, setup.game.side_count);
        constexpr std::string_view logo = "logo ";
        if (const auto where = description.find(logo); where != std::string_view::npos)
            seat.colour = tdf::parse_int(row + where + logo.size());
    }
    const auto count = [map](const char* name) {
        return tdf::child_count(tdf::find_child(map, name));
    };
    chapter.placements.resize(count("units"));
    setup.markers.resize(count("specials"));
    std::vector<files::MissionFeature> features(count("features"));
    // Unit names and orders are substrings of the source. The pool has two spare pages.
    constexpr uint32_t page = 8192;
    chapter.strings.resize(
        mission::unit_block_bytes(static_cast<uint32_t>(source.size()), 0, page, 0)
    );
    files::PlacementStore storage{
        chapter.placements, chapter.strings, setup.markers, features, 1, 1, 1
    };
    files::sim_load_mission_units(selected, section, *document.get(), storage);
    chapter.strings.resize(storage.strings.size());
    chapter.placed.resize(selected.unit_count);
    // The name references count bytes from the beginning of the placement
    // block. Preserve those references for the second pass over the same rows.
    const size_t base = storage.unit_base + storage.units.size_bytes();
    chapter.names.resize(base + chapter.strings.size());
    for (const auto& row : storage.units) {
        for (const auto ref : {row.unit_name, row.identifier, row.initial_mission}) {
            if (!ref)
                continue;
            if (ref < base || ref >= chapter.names.size())
                return "Mission text outside placement storage.";
            chapter.names[ref] = chapter.strings.data() + (ref - base);
        }
    }
    for (const auto& row : storage.features)
        chapter.features.push_back(std::bit_cast<sim::features::MissionFeature>(row));
    auto& schema = setup.schema;
    schema.header = selected.header;
    std::copy_n(selected.seats, std::size(selected.seats), schema.seats);
    base::text::copy_terminated(schema.cob, selected.strings[2]);
    base::text::copy_terminated(schema.crt, selected.strings[3]);
    out << "Campaign mission: " << story.mission_path << ", " << selected.unit_count
        << " unit placements, " << selected.rule_count << " markers, " << selected.feature_count
        << " features\n";
    return {};
}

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

/// Loads only the map's feature names, in grid index order, and their wrecks.
bool read_features(const AssetStore& store, const formats::tnt::Map& terrain, Setup& setup) {
    features::net_list_feature_files(store, setup.feature_files);
    std::vector<const char*> names;
    for (const auto& feature : terrain.features)
        names.push_back(feature.name.c_str());
    const features::FeatureSources context{
        .sides = setup.game.sides, .side_count = setup.game.side_count
    };
    return features::load_feature_names(setup.feature_files, names, &setup.scenery, &context);
}

/// Transfer the room's seats to the live store. A watcher contributes to the room
/// total but takes neither a start marker nor a commander in the local match.
std::string take_room(Setup& setup, const ui::screens_skirmish::Battle& room) {
    const auto& roster = room.game;
    if (roster.local_seat != 0 || !roster.players[0].occupied ||
        roster.players[OA_KINGDOMS_PLAYER_COUNT].occupied)
        return "Invalid local roster.";
    setup.rules = room.rules;
    setup.game.player_count = roster.player_count;
    take_vacant_seats(setup.game, roster);
    size_t participants = 0;
    size_t assigned = 0;
    for (size_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        const auto& seat = roster.players[i];
        if (!seat.occupied)
            continue;
        if (seat.index != i || seat.player_info != i + 1 ||
            seat.status != (i ? tick::seat_mode_remote : tick::seat_mode_local))
            return "Invalid skirmish seat.";
        ++assigned;
        const auto& data = room.info[i];
        if (data.flags_hi & OA_KINGDOMS_INFO_HI_OPEN) {
            if (!i)
                return "The local player needs a start.";
            continue;
        }
        if (data.side >= setup.game.side_count || data.colour >= OA_KINGDOMS_PLAYER_COUNT ||
            !setup.game.sides[data.side].commander[0])
            return "Invalid skirmish side or colour.";
        setup.game.players[i] = seat;
        setup.info[i] = data;
        setup.info[i].unit_modulus_low = static_cast<uint16_t>(setup.rules.unit_modulus);
        ++participants;
    }
    if (participants < 2 || assigned != roster.player_count)
        return "Invalid skirmish player count.";
    set_solo_balance(setup.info[0], setup.rules);
    setup.markers.resize(participants);
    return {};
}

/// Bytes of one definition opened from the mounted game data.
struct OpenedDefinition {
    const AssetStore* store{};
    std::optional<AssetData> data{};
    /// Filled when the opener describes a roster file. The loader passes this
    /// object, not the roster that owns it.
    formats::tdf::Document* document{};
    const formats::tdf::Block** section{};

    OpenedDefinition() = default;

    explicit OpenedDefinition(const AssetStore& files) : store(&files) {}
};

/// Opens, sizes and reads one archived definition. The description is supplied by the caller.
void bind_archived_read(data::tdf::reader::OpenPathHooks& hooks, OpenedDefinition& opened) {
    hooks.context = &opened;
    hooks.open_archived = [](void* context, const char* path) -> void* {
        auto& file = *static_cast<OpenedDefinition*>(context);
        file.data = file.store->read_if_present(path);
        if (!file.data || file.data->bytes.empty() ||
            file.data->bytes.size() > formats::tdf::max_input_bytes ||
            file.data->bytes.size() > static_cast<size_t>(std::numeric_limits<int32_t>::max()))
            return nullptr;
        return &file;
    };
    hooks.file_size = [](void* context, void*) -> int32_t {
        const auto& file = *static_cast<OpenedDefinition*>(context);
        return static_cast<int32_t>(file.data->bytes.size());
    };
    hooks.seek = [](void*, void*, int32_t) {};
    hooks.read = [](void* context, void*, void* dest, int32_t size) -> int32_t {
        const auto& file = *static_cast<OpenedDefinition*>(context);
        std::memcpy(dest, file.data->bytes.data(), static_cast<size_t>(size));
        return size;
    };
    hooks.file_flag = [](void*, void*) -> int32_t { return 0; };
    hooks.close = [](void* context, void*) {
        static_cast<OpenedDefinition*>(context)->data.reset();
    };
}

/// Writes a variant path with the base directory when no variant is selected.
void write_definition_path(
    void*,
    const char* variant,
    std::span<char> dest,
    const char* directory,
    const char* stem,
    const char* extension
) {
    oa::base::text::build_variant_path(dest, directory, stem, extension, variant, [](const char*) {
        return false;
    });
}

/// Shuffles the menu playlist on a private copy of the match's fifteen-bit stream.
void shuffle_menu_playlist(const AssetStore& store, uint32_t& stream) {
    OpenedDefinition opened(store);
    music::InterfaceHooks hooks{};
    hooks.variant = [](void*) -> const char* { return nullptr; };
    hooks.build_path = write_definition_path;
    bind_archived_read(hooks.file, opened);
    std::array<uint8_t, OA_KINGDOMS_MUSIC_TRACK_COUNT> tracks{};
    music::music_load_interface_tracks(tracks, hooks);
    music::MusicPlayer playlist{};
    music::music_shuffle_numbers(playlist, tracks.data(), stream);
}

/// Names held while the roster is shuffled. The list reads them back through the same section.
struct RosterNames {
    Setup* setup{};
    OpenedDefinition opened{};
    formats::tdf::Document document{};
    const formats::tdf::Block* section{};

    explicit RosterNames(Setup& match) : setup(&match), opened(match.artwork) {
        formats::tdf::document_init(&document);
    }

    ~RosterNames() { formats::tdf::document_free(&document); }
};

/// How many numbered names the roster keeps: each nonempty NameN before the first missing key.
uint32_t count_roster_names(const formats::tdf::Block* section) {
    uint32_t count = 0;
    if (!section)
        return count;
    for (uint32_t index = 0;; ++index) {
        char key[32]{};
        std::snprintf(key, sizeof key, "Name%d", static_cast<int32_t>(index));
        const char* value = formats::tdf::find_value(section, key);
        if (!value)
            break;
        if (value[0] != '\0')
            ++count;
    }
    return count;
}

/// Reads the roster once so the name list can be reserved before the shuffle fills it.
uint32_t reserve_roster_names(const AssetStore& store) {
    const auto file = store.read_if_present("gamedata/ainames.tdf");
    if (!file || file->bytes.empty() || file->bytes.size() > formats::tdf::max_input_bytes)
        return 0;
    formats::tdf::Document document{};
    formats::tdf::document_init(&document);
    formats::tdf::ParseError error{};
    const bool parsed = formats::tdf::parse_text(
        &document,
        reinterpret_cast<const char*>(file->bytes.data()),
        static_cast<uint32_t>(file->bytes.size()),
        true,
        &error
    );
    const uint32_t count =
        parsed ? count_roster_names(formats::tdf::find_child(document.root, "AI_NAMES")) : 0;
    formats::tdf::document_free(&document);
    return count;
}

/// The computer's label is the second shuffled roster name. The menu's own stream draws it, so
/// the shared generator and the tick stream stay put.
bool computer_roster_name(Setup& setup, uint32_t& stream, std::span<char> label) {
    if (label.empty())
        return false;
    label[0] = '\0';
    const uint32_t count = reserve_roster_names(setup.artwork);
    if (count < 2)
        return false;

    RosterNames names(setup);
    namespace roster = sim::ai::knowledge;
    roster::AiNameHooks hooks{};
    hooks.context = &names;
    hooks.variant = [](void*) -> const char* { return nullptr; };
    hooks.build_path = write_definition_path;
    bind_archived_read(hooks.file, names.opened);
    names.opened.document = &names.document;
    names.opened.section = &names.section;
    hooks.file.describe = [](void* context,
                             data::tdf::reader::DefinitionDocument&,
                             void* buffer,
                             int32_t size,
                             int32_t,
                             const char*) {
        auto& opened = *static_cast<OpenedDefinition*>(context);
        if (!opened.document || !opened.section)
            return;
        formats::tdf::ParseError error{};
        const bool parsed = formats::tdf::parse_text(
            opened.document,
            static_cast<const char*>(buffer),
            static_cast<uint32_t>(size),
            true,
            &error
        );
        *opened.section =
            parsed ? formats::tdf::find_child(opened.document->root, "AI_NAMES") : nullptr;
    };
    hooks.section =
        [](void* context, data::tdf::reader::DefinitionDocument&, const char* name) -> int32_t {
        const auto& names = *static_cast<RosterNames*>(context);
        return names.section != nullptr && formats::tdf::compare_nocase(name, "AI_NAMES") == 0;
    };
    hooks.read_text = [](void* context,
                         data::tdf::reader::DefinitionDocument&,
                         char* dest,
                         const char* key,
                         uint32_t capacity,
                         const char* fallback) -> int32_t {
        const auto& names = *static_cast<RosterNames*>(context);
        const char* value = formats::tdf::find_value(names.section, key);
        const char* text = value != nullptr ? value : fallback;
        uint32_t used = 0;
        if (capacity > 0) {
            if (text != nullptr) {
                while (text[used] != '\0' && used + 1 < capacity) {
                    dest[used] = text[used];
                    ++used;
                }
            }
            dest[used] = '\0';
        }
        return value != nullptr;
    };
    hooks.lookup = [](void* context, const char* key) -> const char* {
        const auto& names = *static_cast<RosterNames*>(context);
        return data::languages::translate(&names.setup->battle_labels, key);
    };
    hooks.release = [](void* context, data::tdf::reader::DefinitionDocument&) {
        auto& names = *static_cast<RosterNames*>(context);
        formats::tdf::document_free(&names.document);
        names.section = nullptr;
    };

    roster::AiNameList list{};
    const auto slot_bytes = static_cast<uint32_t>(sizeof(KingdomsStringObject));
    list.limit = count * slot_bytes;
    std::vector<KingdomsStringObject> slots(count);
    std::vector<roster::AiNameText> text(count);
    roster::sim_load_ai_names(list, {slots, text, 0}, stream, hooks);
    const uint32_t stored = (list.end - list.begin) / slot_bytes;
    if (stored < 2 || slots[1].characters == 0 || slots[1].length == 0)
        return false;
    const auto* bytes = reinterpret_cast<const char*>(text.data());
    const char* source = bytes + slots[1].characters;
    std::size_t used = 0;
    while (source[used] != '\0' && used + 1 < label.size()) {
        label[used] = source[used];
        ++used;
    }
    label[used] = '\0';
    return used > 0;
}

/// A brain match's built-in seats are computer seats, on either side.
///
/// The local seat is seated as a human. The computer player runs only for a
/// remote seat, so a built-in seat has to be remote before orders are armed.
/// A scripted seat stays local: its orders are issued for that seat. An empty
/// request, or one the shared parser refuses, leaves the seats just named.
void seat_builtin_computers(Setup& setup, std::string_view brain_match) {
    if (brain_match.empty())
        return;
    std::string error;
    const auto parsed = oa::app::parse_brain_match(brain_match, {}, error);
    if (!parsed)
        return;
    for (std::size_t index = 0; index < parsed->size(); ++index) {
        if (!oa::app::brain_match_builtin((*parsed)[index].spec))
            continue;
        setup.game.players[index].status = tick::seat_mode_remote;
    }
}

/// Opens the empty unit windows. A skirmish also seats its two players; a
/// chapter's seats are named later, by its mission.
void open_pool(
    Setup& setup,
    units::UnitEnv& env,
    bool fixed_seats,
    bool chapter,
    std::optional<uint32_t> match_seed
) {
    setup.picture_seed = match_seed.value_or(setup.runtime_seed);
    shuffle_menu_playlist(setup.artwork, setup.picture_seed);
    if (fixed_seats || chapter) {
        // The roster labels every seat, and gives a vacant seat no network id,
        // before the occupied seats are named. The local label is written over
        // that text, so a vacant seat keeps both. A new match keeps no chat.
        auto hooks = match_roster(setup);
        hooks.clear_chat = [](void*, KingdomsGame& game) { ui::console::clear_message_ring(game); };
        netgame::lobby::net_reset_player_roster(setup.game, 0, hooks);
    }
    if (fixed_seats) {
        setup.game.player_count = occupied_seats;
        std::array<char, 16> computer_label{};
        const char* computer = nullptr;
        if (match_seed && computer_roster_name(setup, setup.picture_seed, computer_label))
            computer = computer_label.data();
        for (uint8_t index = 0; index < occupied_seats; ++index) {
            const auto mode = index == 0 ? tick::seat_mode_local : tick::seat_mode_remote;
            const auto side = index == 0 ? setup.rules.side : setup.rules.enemy_side;
            const char* name = index == 0 ? nullptr : computer;
            name_seat(setup, index, static_cast<int8_t>(mode), static_cast<int8_t>(side), name);
        }
        set_solo_balance(setup.info[0], setup.rules);
    }
    setup.game.unit_def_count = static_cast<int32_t>(setup.definitions.size());
    setup.game.feature_def_count = static_cast<int32_t>(setup.scenery.features.size());
    env.game = &setup.game;
    setup.game.unit_defs = 1;
    env.calls.seat_type_limit = [](void* owner, uint32_t seat, uint32_t type, int32_t count) {
        const auto& state = match(owner);
        return sim::ai::knowledge::sim_seat_allows_type(
            state.game, state.seat_data, seat, type, count
        );
    };
    env.defs = setup.definitions.data();
    env.def_count = setup.game.unit_def_count;
    env.settings = &setup.rules;
    env.mission = &setup.selected.header;
    setup.load.storage = {
        .units = setup.slots,
        .units_ref = 1,
        .hot_units = std::as_writable_bytes(std::span{setup.hot}),
        .hot_units_ref = 1 + sizeof(setup.slots),
        .hot_radar = std::as_writable_bytes(std::span{setup.radar}),
        .hot_radar_ref = 1 + sizeof(setup.slots) + sizeof(setup.hot),
    };
    setup.load.order = {
        .context = &setup.selected.header,
        .order_mode = [](void* context) {
            return mission::campaign_kind(static_cast<units::MissionHeader*>(context));
        },
    };
    pool::sim_allocate_unit_pool(
        env, setup.rules.unit_modulus, setup.load.storage, setup.load.order
    );
}

/// Resolves the map starts through the same script interface as placement.
bool read_marker(
    Setup& setup, const formats::ota::MapMarker& source, uint8_t seat, sim::map::CellPoint& point
) {
    constexpr int32_t limit = std::numeric_limits<int16_t>::max() / scale;
    if (source.x < 0 || source.x > limit || source.z < 0 || source.z > limit)
        return false;
    setup.markers[seat] = {
        start_marker,
        seat,
        static_cast<int16_t>(source.x * scale),
        static_cast<int16_t>(source.z * scale)
    };
    const map_script::MapScriptHooks& script = setup.load.script_hooks.owner;
    return script.marker_point(script.context, setup.game, point, seat) != 0;
}

uint32_t send_roster(void* context) {
    auto& setup = match(context);
    const records::RosterHooks hooks{
        .context = context,
        .player_info = [](void* owner, oa_ref32 ref) -> const KingdomsPlayerInfo& {
            return *player_info(owner, ref);
        }
    };
    return records::net_send_loaded_and_roster(
        setup.delivery, setup.roster, setup.runtime_seed, hooks
    );
}

uint32_t display_clock(Setup& setup) {
    // A fixed replay advances the display by the same 30 Hz steps as the
    // simulation. Time spent loading assets is outside the replay timeline.
    if (setup.clock.lock_step && setup.clock.lock_ratio)
        return static_cast<uint32_t>(setup.sampled + 1) *
               static_cast<uint32_t>(setup.clock.lock_ratio);
    return video::video_scale_display_clock(setup.display, {.seconds = elapsed});
}

/// The helper's operation reference identifies which squad routine runs.
enum class SquadKind : oa_ref32 { builder = 1, strike, backup, vtol, helper };

/// The knowledge lists and order choices refer to the same live seat and type.
KingdomsPlayer* unit_owner(void* context, const KingdomsUnit& unit) {
    auto& queue = match(context).order_queue;
    return queue.hooks.player_from_ref(queue.hooks.context, unit.seat);
}

const KingdomsUnitDef* unit_definition(void* context, const KingdomsUnit& unit) {
    const auto& sight = match(context).sight;
    return sight.definition(sight.context, unit.def);
}

/// The equipped spell's low byte selects a slot in both order paths.
uint32_t chosen_spell(void* owner, const KingdomsUnit& unit) {
    return sim::combat::sim_selected_spell(unit, *unit_definition(owner, unit));
}

data::defs_movement::MovementClass* movement_class(Setup& state, oa_ref32 name) {
    if (!name)
        return nullptr;
    auto* end = std::end(state.movement.classes);
    auto* move = std::find_if(std::begin(state.movement.classes), end, [name](const auto& value) {
        return value.name == name;
    });
    return move == end ? nullptr : move;
}

std::span<const uint16_t> build_menu(void* owner, const KingdomsUnitDef& def) {
    const std::span<const uint16_t> entries = match(owner).active_types.products;
    const size_t first = def.build_list_b - 1u;
    if (first >= entries.size() || def.build_list_a > entries.size() - first)
        return {};
    return entries.subspan(first, def.build_list_a);
}

std::span<const int16_t> build_ids(void* owner, const KingdomsUnitDef& type) {
    const auto ids = build_menu(owner, type);
    // The order lookup reads the same 16-bit words as signed ids.
    return {reinterpret_cast<const int16_t*>(ids.data()), ids.size()};
}

sim::orders::CategoryTable category_table(void* owner, oa_ref32 link) {
    const auto& words = match(owner).active_types.categories.masks.at(link - 1);
    return sim::orders::CategoryTable{words.data(), static_cast<uint32_t>(words.size())};
}

/// Tests the feature under the pointer with the match's current animation records.
template <auto Check>
uint32_t command_feature(void* owner, const sim::map::MapPlot* plot) {
    auto& state = match(owner);
    return static_cast<uint32_t>(Check(
        plot, state.game, state.features.definitions.data(), state.map_features.animations.data()
    ));
}

/// The seat window includes its last unit even for a seat without computer orders.
sim::map::UnitWindow seat_units(void* owner, const KingdomsPlayer& player) {
    auto& slots = match(owner).slots;
    if (player.units_begin > player.units_end || player.units_end >= slots.size())
        records::not_implemented("seat unit window");
    return {slots.data() + player.units_begin, slots.data() + player.units_end};
}

/// Sound and AI both use the viewer's sight of the unit footprint.
int32_t unit_in_sight(void* context, const KingdomsPlayer& viewer, const KingdomsUnit& unit) {
    auto& state = match(context);
    const auto* def = unit_definition(context, unit);
    if (!def)
        records::not_implemented("sight definition");
    return sim::visibility::ui_hud_format_unit_number(
        state.game, viewer.index, unit, *def, state.rules, state.sight.buffers
    );
}

/// Whether `viewer` sees the unit in `slot` through that seat's own sight.
bool brain_sees_unit(void* context, uint8_t viewer, uint16_t slot) {
    auto& state = match(context);
    if (state.env.units == nullptr || viewer >= OA_KINGDOMS_PLAYER_COUNT)
        return false;
    if (slot >= static_cast<uint32_t>(state.env.unit_count))
        return false;
    return unit_in_sight(context, state.game.players[viewer], state.env.units[slot]) != 0;
}

void bind_builder_orders(Setup& setup, sim::orders::BuildSiteHooks& sites) {
    sites.motion_probe = [](void* owner, oa_ref32 ref) -> void* {
        auto& state = match(owner);
        const auto name = state.motions.at(ref - 1).movement_class;
        auto* move = movement_class(state, name);
        if (name && !move)
            records::not_implemented("builder movement class");
        return move;
    };
    sites.probe_cell = [](void* owner,
                          void* probe,
                          int32_t origin,
                          int32_t span,
                          int32_t other,
                          int32_t rect,
                          int32_t mode,
                          int32_t limit) {
        auto& state = match(owner);
        const auto index = static_cast<size_t>(
            static_cast<data::defs_movement::MovementClass*>(probe) - state.movement.classes
        );
        sim::orders::PlacementCells cells{state.border.data(), sim::orders::k_placement_cell_limit};
        return sim::orders::sim_probe_placement(
            state.yard(state.class_paths.at(index)),
            static_cast<uint32_t>(origin),
            static_cast<uint32_t>(span),
            static_cast<uint32_t>(other),
            static_cast<uint32_t>(rect),
            static_cast<uint32_t>(mode),
            static_cast<uint32_t>(limit),
            cells
        );
    };
    sites.order_id = [](void* owner, const char* name) { return match(owner).labels.find(name); };
    setup.named_build.find_named_index = sites.order_id;
    sites.order_kind = [](void* owner, uint8_t id) { return match(owner).labels.script_at(id); };
    auto& queue = setup.order_queue.hooks;
    queue.script_at = sites.order_kind;
    queue.script_name = [](void* owner, uint8_t id) {
        return match(owner).labels.labels.at(id).name;
    };
    queue.kind_for_name = sites.order_id;
    queue.unit_definition = sites.unit_definition;
    queue.drop_marked_orders = [](void* owner, KingdomsUnit& unit, int32_t flag) {
        sim::orders::sim_drop_order_pieces(unit, static_cast<uint32_t>(flag), match(owner).pieces);
    };
    auto& pieces = setup.pieces;
    pieces.hooks.script_by_kind = sites.order_kind;
    pieces.hooks.script_id_by_name = sites.order_id;
    pieces.choice.context = &setup;
    pieces.choice.feature_can_resurrect = command_feature<sim::orders::feature_flight_mark>;
    pieces.choice.feature_can_animate = command_feature<sim::orders::feature_wide_mark>;
    pieces.choice.feature_can_reclaim = command_feature<sim::orders::feature_low_byte_mark>;
    pieces.choice.can_load =
        [](void* owner, const KingdomsUnit& actor, const KingdomsUnit& target) {
            auto& state = match(owner);
            return sim::orders::transport_can_load(
                actor,
                *unit_definition(owner, actor),
                *unit_owner(owner, actor),
                &target,
                unit_definition(owner, target),
                unit_owner(owner, target),
                state.slots,
                state.definitions,
                state.game.sea_level,
                state.game.unit_array_begin
            );
        };
    pieces.choice.local_builders = [](void* owner, int32_t mode) {
        auto& state = match(owner);
        auto tables = state.battle.tables;
        tables.seat_slots = true;
        return sim::orders::selection_is_single_transport(state.game, tables, mode);
    };
    pieces.choice.unit_at = [](void* owner, oa_ref32 ref) -> const KingdomsUnit* {
        return match(owner).pieces.hooks.unit_for_ref(owner, ref);
    };
    pieces.choice.script_index = sites.order_id;
    pieces.choice.definition_of = unit_definition;
    pieces.choice.seat_of = unit_owner;
    pieces.choice.can_help_build =
        [](void* owner, const KingdomsUnit& actor, const KingdomsUnit& target) {
            const auto& definition = *unit_definition(owner, actor);
            return sim::orders::unfinished_build_target(
                actor,
                definition,
                *unit_owner(owner, actor),
                &target,
                unit_owner(owner, target),
                build_ids(owner, definition)
            );
        };
    pieces.choice.can_repair =
        [](void* owner, const KingdomsUnit& actor, const KingdomsUnit& target) {
            return sim::orders::can_repair_target(
                actor,
                *unit_definition(owner, actor),
                *unit_owner(owner, actor),
                &target,
                unit_definition(owner, target),
                unit_owner(owner, target),
                match(owner).game.sea_level
            );
        };
    pieces.choice.weapon_of = sites.weapon_at;
    pieces.choice.selected_slot = chosen_spell;
    pieces.choice.weapon_engages = spell_damage;
    pieces.choice.excluded_types = [](void* owner, const KingdomsUnitDef& def) -> const uint32_t* {
        return match(owner).active_types.categories.masks.at(def.no_target - 1).data();
    };
    pieces.choice.behavior_hold = [](void* owner, oa_ref32 behavior) -> uint32_t {
        return match(owner).walk_state.melee_spell(behavior);
    };
    pieces.choice.behavior_stone = stone_behavior;
    pieces.choice.behavior_freeze = freeze_behavior;
    pieces.view = {setup.env.sight_words, setup.env.map.features, setup.env.plots};
    setup.order_queue.choice_hooks = &pieces.choice;
    setup.order_queue.choice_view = &pieces.view;
    setup.order_queue.assist_mode = pieces.assist_mode;
    sites.choice = &pieces.choice;
    sites.choice_view = pieces.view;
    sites.queue_script = [](void* owner,
                            uint8_t script,
                            int32_t gate,
                            KingdomsUnit* unit,
                            int32_t link,
                            const sim::map::CellPoint* point,
                            int32_t count,
                            int32_t extra,
                            int32_t mode,
                            int32_t rectangle,
                            int32_t from,
                            int32_t to) {
        auto& state = match(owner);
        if (rectangle || from || to)
            records::not_implemented("builder order rectangle");
        auto* target =
            link ? state.pieces.hooks.unit_for_ref(owner, static_cast<oa_ref32>(link)) : nullptr;
        issue_match_order(
            owner,
            script,
            gate,
            *unit,
            target,
            point,
            count,
            extra,
            mode,
            rectangle,
            nullptr,
            nullptr
        );
    };
}

/// Human and computer orders mark the same formation slot for the next scan.
void set_squad_formation(void* owner, KingdomsPlayer* player, int32_t number, int32_t value) {
    if (!player || !player->squads)
        return;
    auto& rows = match(owner).squads.at(player->index);
    auto copy = std::bit_cast<sim::orders::FormationSlots>(rows);
    sim::orders::sim_set_slot_watched(player, number, value, copy.data());
    rows = std::bit_cast<squads::SquadTable>(copy);
}

oa_ref32 start_orders(void* context, KingdomsPlayer& player) {
    auto& setup = match(context);
    const auto seat = player.index;
    if (seat >= OA_KINGDOMS_PLAYER_COUNT || &setup.game.players[seat] != &player)
        records::not_implemented("order seat");
    auto& store = setup.order_stores[seat];
    store.count = 0;
    store.first = 1u + static_cast<oa_ref32>(seat * store.helpers.size());
    sim::orders::SeatSquadBindings bindings{};
    bindings.table = seat + 1u;
    bindings.builder = static_cast<oa_ref32>(SquadKind::builder);
    bindings.strike = static_cast<oa_ref32>(SquadKind::strike);
    bindings.backup = static_cast<oa_ref32>(SquadKind::backup);
    bindings.vtol = static_cast<oa_ref32>(SquadKind::vtol);
    bindings.helper = static_cast<oa_ref32>(SquadKind::helper);
    auto& links = bindings.links;
    links.list_entry = [](void* owner, oa_ref32 position) -> oa_ref32 {
        const auto offset = position - 1;
        if (!position || offset % sizeof(oa_ref32))
            records::not_implemented("squad member position");
        return match(owner).member_slots.at(offset / sizeof(oa_ref32));
    };
    links.context = context;
    links.seat_at = [](void* owner, oa_ref32 ref) -> KingdomsPlayer* {
        return ref && ref <= OA_KINGDOMS_PLAYER_COUNT ? &match(owner).game.players[ref - 1]
                                                      : nullptr;
    };
    links.table_at = [](void* owner, oa_ref32 ref) -> sim::orders::BuildSquadTable* {
        return ref && ref <= OA_KINGDOMS_PLAYER_COUNT ? &match(owner).order_tables[ref - 1]
                                                      : nullptr;
    };
    links.state_at = [](void* owner, oa_ref32 ref) -> sim::orders::SquadState* {
        const auto offset = ref - 1u;
        if (!ref || offset % sizeof(sim::orders::SquadState) != 0)
            return nullptr;
        const auto index = offset / sizeof(squads::SquadTable);
        const auto slot = offset % sizeof(squads::SquadTable) / sizeof(sim::orders::SquadState);
        return index < OA_KINGDOMS_PLAYER_COUNT ? &match(owner).squads[index][slot] : nullptr;
    };
    links.unit_at = [](void* owner, oa_ref32 ref) -> KingdomsUnit* {
        auto& active = match(owner);
        const auto offset = ref - active.game.unit_array_begin;
        if (offset % sizeof(KingdomsUnit) != 0 || ref > active.game.unit_array_end)
            return nullptr;
        return &active.slots[offset / sizeof(KingdomsUnit)];
    };
    links.squad_at = [](void* owner, oa_ref32 ref) -> sim::orders::BuildSquad* {
        for (auto& storage : match(owner).order_stores) {
            const auto index = ref - storage.first;
            if (index < storage.count)
                return &storage.helpers[index];
        }
        return nullptr;
    };
    auto& ai = setup.ai_hooks[seat];
    ai.context = context;
    // The pointers stay set when no brain is seated. A null match keeps the
    // original computer player. The match is seated after these hooks.
    ai.brain_seated = [](void* owner, uint8_t playing) {
        return brain_match_playing(match(owner).brain_match.get(), playing);
    };
    ai.play_brain = [](void* owner, uint8_t playing) {
        auto& state = match(owner);
        if (state.brain_match)
            brain_match_play(state.brain_match.get(), playing);
    };
    ai.enabled = player.status == tick::seat_mode_remote;
    ai.units_per_player = setup.rules.unit_modulus;
    ai.mission_kind = mission::campaign_kind(&setup.selected.header);
    ai.orders.context = context;
    ai.orders.sites.context = context;
    ai.orders.sites.links = links;
    ai.orders.sites.seat_pictures = setup.status.pictures;
    auto& builders = setup.builders[seat];
    ai.orders.primary = setup.builder_sites().primary;
    builders.gather = &setup.builder_nearby;
    builders.gather->accepted = {setup.builder_units.data(), 0, sim::orders::k_nearby_unit_limit};
    builders.motion_site_lists =
        [](void* owner, const KingdomsUnit& unit) -> const sim::orders::MotionSiteLists* {
        auto& state = match(owner);
        const auto name = state.motions.at(unit.motion - 1).movement_class;
        if (!name)
            return nullptr;
        const auto* move = movement_class(state, name);
        if (!move)
            records::not_implemented("builder movement class");
        return &state.class_paths.at(static_cast<size_t>(move - state.movement.classes)).lists;
    };
    builders.squad.seat_units = seat_units;
    builders.squad.hud_interest =
        [](void* owner, const KingdomsPlayer* viewer, const KingdomsUnit& candidate) {
            return unit_in_sight(owner, *viewer, candidate);
        };
    ai.orders.issue_matching = [](void* owner,
                                  KingdomsPlayer* issuer,
                                  int32_t number,
                                  int32_t command,
                                  int32_t gate,
                                  int32_t link,
                                  const int32_t point[3],
                                  int32_t count,
                                  int32_t extra) {
        if (!issuer)
            records::not_implemented("squad issuer");
        auto& active = match(owner);
        auto* target =
            link ? active.pieces.hooks.unit_for_ref(owner, static_cast<oa_ref32>(link)) : nullptr;
        const sim::orders::OrderPoint destination{point[0], point[1], point[2]};
        sim::orders::issue_squad_order(
            seat_units(owner, *issuer),
            static_cast<uint32_t>(number),
            {static_cast<uint32_t>(command), gate, target, &destination, count, extra},
            active.order_queue
        );
    };
    ai.orders.motion_gate = [](void* owner, const KingdomsUnit& actor) {
        return static_cast<int32_t>(match(owner).motions.at(actor.motion - 1).movement_class);
    };
    ai.orders.probe_placement = builders.squad.probe_placement = [](void* owner,
                                                                    const KingdomsUnit& actor,
                                                                    int32_t origin,
                                                                    int32_t span,
                                                                    int32_t other,
                                                                    int32_t rect,
                                                                    int32_t mode,
                                                                    int32_t water) {
        const auto& site = match(owner).ai_hooks.at(actor.seat_byte).orders.sites;
        auto* probe = site.motion_probe(owner, actor.motion);
        return site.probe_cell(owner, probe, origin, span, other, rect, mode, water);
    };
    builders.squad.links = links;
    builders.squad.sea_level = setup.game.sea_level;
    builders.squad.build_ids = build_ids;
    builders.squad.repair_list = [](void* owner, oa_ref32 ref) {
        return ref == 1 ? &match(owner).repairs : nullptr;
    };
    builders.squad.repair_storage = [](void* owner, oa_ref32 ref) -> std::span<oa_ref32> {
        if (ref != 1)
            records::not_implemented("repair list storage");
        return match(owner).repair_units;
    };
    builders.squad.plots = setup.env.plots;
    builders.squad.unit_array = [](void* owner, const KingdomsGame&) {
        auto& env = match(owner).env;
        return sim::map::UnitWindow{env.units, env.map.units_end};
    };
    builders.squad.unit_motion = [](void* owner,
                                    const KingdomsUnit& unit) -> const sim::movement::Motion* {
        return &match(owner).motions.at(unit.motion - 1);
    };
    ai.orders.assign_squad = builders.squad.assign_squad = setup.env.calls.assign_squad;
    ai.orders.squads = &builders.squad;
    ai.orders.unit_carrier =
        builders.squad.unit_carrier = [](void* owner, const KingdomsUnit& unit) {
            return match(owner).pieces.hooks.unit_for_ref(owner, unit.carrier);
        };
    ai.orders.unit_definition = builders.squad.unit_definition;
    auto& search = ai.orders.nearby;
    search.context = context;
    search.unit_definition = ai.orders.unit_definition;
    ai.orders.queue = builders.squad.queue = &setup.order_queue;
    ai.orders.pool = {setup.env.units, setup.env.map.units_end};
    search.unit_owner = ai.orders.unit_owner = builders.squad.unit_owner;
    search.slot_weapon = ai.orders.slot_weapon =
        builders.squad.slot_weapon = [](void* owner, const KingdomsUnit& unit, int32_t slot) {
            const auto index = static_cast<uint8_t>(slot);
            if (index >= std::size(unit.weapons))
                records::not_implemented("unit spell slot");
            return sim::combat::weapon_from(
                match(owner).shot_env.weapons, unit.weapons[index].weapon
            );
        };
    search.defined_weapon =
        builders.squad.defined_weapon = [](void* owner, const KingdomsUnitDef& def, int32_t slot) {
            return sim::combat::weapon_from(
                match(owner).shot_env.weapons,
                sim::combat::slot_reference(def, static_cast<uint8_t>(slot))
            );
        };
    search.motion_marks = [](void* owner, const KingdomsUnit& actor) -> uint16_t {
        return match(owner).motions.at(actor.motion - 1).flags;
    };
    search.heading_between =
        [](void*, const sim::map::CellPoint& from, const sim::map::CellPoint& to) {
            return static_cast<int16_t>(sim::movement::sim_heading_between_points(from, to));
        };
    search.category_words =
        [](void* owner, const KingdomsUnitDef& def, int32_t which) -> const uint32_t* {
        const auto link = which == 3
                              ? def.no_target
                              : sim::orders::bad_target_table(def, static_cast<uint32_t>(which));
        return match(owner).active_types.categories.masks.at(link - 1).data();
    };
    ai.orders.bad_target =
        [](void* owner, const KingdomsUnitDef& def, int32_t slot, uint16_t type) {
            const auto link = sim::orders::bad_target_table(def, static_cast<uint32_t>(slot));
            const auto& words = match(owner).active_types.categories.masks.at(link - 1);
            return sim::orders::category_contains(
                {words.data(), static_cast<uint32_t>(words.size())}, type
            );
        };
    search.weapon_damage = [](void* owner,
                              const KingdomsUnit& actor,
                              const KingdomsUnit& target,
                              uint32_t slot) {
        return sim::combat::sim_slot_target_range(match(owner).announcements, actor, target, slot);
    };
    search.weapon_min_range = [](void* owner,
                                 const KingdomsUnit& actor,
                                 const KingdomsUnit& target,
                                 uint32_t slot) -> int32_t {
        return sim::combat::sim_slot_inside_minimum_range(
            match(owner).shot_env.weapons, actor, target, slot
        );
    };
    search.damage_divisor = builders.squad.weapon_damage = spell_damage;
    search.behavior_extra = melee_query;
    search.behavior_stone = stone_query;
    search.behavior_freeze = freeze_query;
    search.behavior_hold = mind_query;
    ai.orders.behavior_byte = spell_behavior;
    search.weapon_range = [](void* owner, const KingdomsUnit& unit, uint32_t slot) {
        return sim::combat::sim_spell_range(match(owner).shot_env.weapons, unit, slot);
    };
    ai.orders.current_target = [](void* owner, KingdomsUnit& unit, int32_t slot) {
        return sim::combat::sim_weapon_target(
            match(owner).shot_env, unit, static_cast<uint8_t>(slot)
        );
    };
    ai.orders.store_target =
        [](void* owner, KingdomsUnit& unit, KingdomsUnit& target, int32_t slot) {
            sim::combat::sim_set_weapon_target(
                match(owner).shot_env, unit, target, static_cast<uint32_t>(slot)
            );
        };
    auto& reactions = builders.squad;
    reactions.play_alarm = [](void* owner, KingdomsUnit&) {
        auto& state = match(owner);
        audio::sound::audio_alarm_monitor(elapsed(owner), state.alarm_deadline, state.alerts);
    };
    reactions.on_screen = [](void* owner, KingdomsUnit& unit) -> int32_t {
        auto& state = match(owner);
        return ui::hud::unit_listed({state.game, state.slots, state.hot}, unit);
    };
    reactions.play_unit_sound = [](void* owner, KingdomsUnit& unit) {
        auto& state = match(owner);
        audio::sound::audio_play_unit_sound(
            unit, elapsed(owner), state.attack_deadline, state.alerts
        );
    };
    reactions.weapon_query = ai.orders.behavior_byte;
    reactions.weapon_damage = spell_damage;
    reactions.activity_byte = [](void* owner, const KingdomsUnit& unit) {
        auto& state = match(owner);
        const auto* order = state.formations.order(unit.node_list);
        const auto* script = order ? state.labels.script_at(order->kind) : nullptr;
        if (!script)
            records::not_implemented("reaction order");
        return script->code;
    };
    reactions.in_range = search.weapon_damage;
    reactions.bad_target = search.weapon_min_range;
    reactions.selected_weapon = [](void* owner, const KingdomsUnit& unit) {
        return static_cast<uint8_t>(chosen_spell(owner, unit));
    };
    reactions.owner_table = [](void* owner, KingdomsPlayer& player) {
        return &match(owner).order_tables.at(player.index);
    };
    reactions.category_table = category_table;
    reactions.order_at = [](void* owner, oa_ref32 link) -> const sim::orders::KingdomsOrder* {
        return match(owner).formations.order(link);
    };
    reactions.current_target = [](void* owner, const KingdomsUnit& unit, uint32_t slot) {
        auto& state = match(owner);
        return sim::combat::sim_weapon_target(
            state.shot_env, state.slots.at(unit.slot_index), slot
        );
    };
    reactions.set_target =
        [](void* owner, KingdomsUnit& unit, KingdomsUnit& target, uint32_t slot) {
            sim::combat::sim_set_weapon_target(match(owner).shot_env, unit, target, slot);
        };
    ai.orders.clear_target = [](void* owner, KingdomsUnit& unit, int32_t slot) {
        sim::combat::sim_clear_weapon_target(
            match(owner).shot_env, unit, static_cast<uint8_t>(slot)
        );
    };
    ai.orders.switch_weapon = [](void* owner, KingdomsUnit& unit, int32_t slot) {
        sim::combat::sim_switch_weapon(unit, static_cast<uint8_t>(slot), match(owner).shot_env);
    };
    ai.orders.mana_cost = [](void* owner, const KingdomsWeapon& weapon, const KingdomsUnit& unit) {
        return static_cast<float>(sim::combat::mana_per_shot(weapon, &unit, match(owner).walk));
    };
    ai.orders.sites.squad_position = [](void* owner,
                                        const sim::orders::BuildSquad& squad,
                                        sim::map::CellPoint& point) -> uint8_t {
        auto& active = match(owner);
        const auto& current = active.builders.at(squad.table - 1);
        // A builder with a live site stands on that cell. Everyone else uses the average.
        int32_t out[3]{point.x, point.y, point.z};
        if (squad.operations == static_cast<oa_ref32>(SquadKind::builder)) {
            if (!sim::orders::sim_squad_anchor_position(
                    squad, out, active.builder_sites(), current
                ))
                return 0;
        } else if (!sim::orders::sim_average_squad_position(squad, out, 0, current.squad)) {
            return 0;
        }
        point = {out[0], out[1], out[2]};
        return 1;
    };
    auto& sites = ai.orders.sites;
    sites.site_measure = [](void* owner, const sim::orders::BuildSquad& squad, int32_t category) {
        return sim::orders::sim_sum_squad_footprint_span(
            squad, category, match(owner).builders.at(squad.table - 1).squad
        );
    };
    sites.order_count = [](void* owner, const sim::orders::BuildSquad& squad, int32_t category) {
        return sim::orders::sim_sum_squad_weapon_field(
            squad, category, match(owner).builders.at(squad.table - 1).squad
        );
    };
    sites.build_progress = [](void* owner, const sim::orders::BuildSquad& squad, int32_t category) {
        return sim::orders::sim_count_squad_class(
            squad, category, match(owner).builders.at(squad.table - 1).squad
        );
    };
    sites.definition_array = [](void* owner, oa_ref32 ref) -> const KingdomsUnitDef* {
        auto& state = match(owner);
        return ref && ref == state.game.unit_defs ? state.env.defs : nullptr;
    };
    search.type_limit = [](void* owner, int32_t seat, uint32_t type, int32_t count) {
        const auto& state = match(owner);
        return state.env.calls.seat_type_limit(owner, static_cast<uint32_t>(seat), type, count);
    };
    search.build_entries = [](void* owner, const KingdomsUnitDef& def) -> const uint16_t* {
        return build_menu(owner, def).data();
    };
    search.side_text = [](void* owner, const KingdomsUnitDef& def) {
        return match(owner).types.units.at(def.id).assets.side.c_str();
    };
    search.yard_mark = [](void* owner, const KingdomsUnitDef& def) -> const uint8_t* {
        const auto& yard = match(owner).types.units.at(def.id).assets.yard;
        return yard.empty() ? nullptr : yard.data();
    };
    search.yard_cell = [](void* owner,
                          sim::orders::SeatPicture& picture,
                          const KingdomsUnitDef& def,
                          const sim::map::CellPoint& point,
                          uint32_t& cell) -> uint8_t {
        auto& state = match(owner);
        for (const auto* data : state.seat_data) {
            if (data && data->picture == &picture) {
                const auto& yard = state.types.units.at(def.id).assets.yard;
                const auto* weapon = sim::combat::weapon_from(state.shot_env.weapons, def.weapon_1);
                return sim::map::map_find_build_cell(
                    data->seat,
                    def,
                    yard.empty() ? nullptr : yard.data(),
                    weapon,
                    point,
                    static_cast<int32_t>(cell),
                    &cell,
                    state.env.map,
                    state.env.footprint
                );
            }
        }
        records::not_implemented("builder seat");
    };
    search.feature_cell = [](void* owner,
                             sim::orders::SeatPicture&,
                             const KingdomsUnitDef& def,
                             const sim::map::CellPoint& point,
                             uint32_t& cell) {
        auto& state = match(owner);
        const auto& yard = state.types.units.at(def.id).assets.yard;
        const auto samples = state.sites.storage.first(static_cast<size_t>(state.sites.count));
        return sim::features::sim_nearest_open_feature(
            def,
            yard.data(),
            point,
            static_cast<int32_t>(cell),
            cell,
            samples,
            state.env.map,
            state.env.footprint
        );
    };
    sites.place_footprint = [](void* owner,
                               uint32_t index,
                               const sim::map::CellPoint& point,
                               int32_t radius,
                               const KingdomsUnitDef& def,
                               sim::map::CellPoint& placed) {
        const auto& orders = match(owner).ai_hooks.at(index).orders;
        return sim::orders::snap_build_cell(
            static_cast<int32_t>(index),
            point,
            static_cast<uint32_t>(radius),
            def,
            placed,
            orders.sites.seat_pictures,
            orders.nearby
        );
    };
    sites.piece_index = [](void* owner, uint32_t index, const KingdomsUnit& factory, int32_t flag) {
        auto& state = match(owner);
        auto& orders = state.ai_hooks.at(index).orders;
        return static_cast<uint32_t>(sim::orders::draw_build_entry(
            static_cast<int32_t>(index),
            factory,
            flag,
            state.env.defs,
            orders.sites.seat_pictures,
            state.clock.generator,
            orders.nearby
        ));
    };
    sites.piece_class = [](void* owner, uint32_t index, uint32_t piece) {
        auto& state = match(owner);
        return sim::ai::knowledge::sim_live_type_count(
            state.game, state.knowledge.at(index).value(), piece
        );
    };
    sites.unit_definition = setup.sight.definition;
    sites.weapon_at = [](void* owner, oa_ref32 ref) {
        return sim::combat::weapon_from(match(owner).shot_env.weapons, ref);
    };
    sites.pool_at = [](void* owner, oa_ref32 ref) -> const KingdomsPlayerPool* {
        return ref ? &match(owner).pools.at(ref - 1) : nullptr;
    };
    sites.shot_cost = ai.orders.mana_cost;
    sites.weapon_behavior = melee_query;
    sites.weapon_reach = spell_damage;
    sites.build_by_name = &setup.named_build;
    sites.pieces = &setup.pieces;
    sites.map_world = &setup.env.map;
    sites.footprint = &setup.env.footprint;
    sites.order_at = [](void* owner, oa_ref32 ref) -> sim::orders::KingdomsOrder* {
        return match(owner).formations.order(ref);
    };
    ai.orders.set_slot_changed = set_squad_formation;
    sites.note_empty_slot = [](void* owner, oa_ref32 ref, int32_t number, int32_t value) {
        auto& orders = match(owner).ai_hooks.at(ref - 1).orders;
        const auto& lookup = orders.sites.links;
        orders.set_slot_changed(owner, lookup.seat_at(lookup.context, ref), number, value);
    };
    bind_builder_orders(setup, sites);
    builders.build = sites;
    ai.run_squad = [](void* owner, sim::orders::BuildSquad& squad) {
        auto& active = match(owner);
        const auto index = squad.table - 1;
        auto& orders = active.ai_hooks.at(index).orders;
        auto& random = active.clock.generator;
        switch (static_cast<SquadKind>(squad.operations)) {
        case SquadKind::builder:
            sim::orders::sim_tick_builder(
                squad, active.game, random, active.builder_sites(), active.builders.at(index)
            );
            break;
        case SquadKind::strike:
            sim::orders::sim_tick_build_queue(squad, active.game, random, orders);
            break;
        case SquadKind::backup:
            sim::orders::sim_tick_backup_squad(squad, active.game, orders);
            break;
        case SquadKind::vtol:
            sim::orders::sim_tick_vtol_squad(squad, active.game, random, orders);
            break;
        case SquadKind::helper:
            sim::orders::sim_tick_squad_helper(squad, active.game);
            break;
        default:
            records::not_implemented("squad operation");
        }
    };
    sim::orders::sim_init_seat_orders(
        setup.order_tables[seat],
        seat + 1u,
        player,
        store,
        setup.game,
        setup.clock.generator,
        bindings
    );
    // Seat ranges store slot numbers. The retarget walk advances by record bytes.
    setup.order_tables[seat].cursor =
        setup.game.unit_array_begin +
        static_cast<oa_ref32>(player.units_end * sizeof(KingdomsUnit));
    return bindings.table;
}

void clear_target(void* owner, KingdomsUnit& unit, uint32_t slot) {
    sim::combat::sim_clear_weapon_target(match(owner).shot_env, unit, slot);
}

/// A model holds one emitter for construction. Its method slot also
/// distinguishes it from the other kinds released with the model.
enum class ModelEmitter : oa_ref32 { inactive, construction, wake, damage, flame, wave, hail };

constexpr auto fire_base = 2 * Setup::model_count;

constexpr auto smoke_base = 3 * Setup::model_count;

constexpr auto feature_smoke_base = smoke_base + Setup::model_count;

ModelSmoke& attached_smoke(Setup& state, oa_ref32 link) {
    if (link > feature_smoke_base)
        return state.feature_smoke.at(link - feature_smoke_base - 1).value();
    auto& smoke = state.models.at(link - smoke_base - 1).smoke;
    if (!smoke || smoke->storage.slot.reference != link)
        records::not_implemented("model smoke");
    return *smoke;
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

/// Spray references follow the feature smoke slots.
constexpr oa_ref32 spray_base = feature_smoke_base + OA_KINGDOMS_FEATURE_ANIM_COUNT;

ModelSpray& model_spray(Setup& state, oa_ref32 link) {
    if (link <= spray_base || link - spray_base > state.sprays.size() ||
        !state.sprays[link - spray_base - 1])
        records::not_implemented("model spray");
    return *state.sprays[link - spray_base - 1];
}

/// Starts a spray in the unit's blood colours in the first free slot.
oa_ref32
make_spray(void* owner, uint32_t capacity, const KingdomsUnitDef& definition, uint32_t colours) {
    auto& state = match(owner);
    auto& sprays = state.sprays;
    if ((capacity != ModelSpray::wound_capacity && capacity != ModelSpray::piece_capacity) ||
        colours != ModelSpray::colour_count)
        records::not_implemented("spray emitter size");
    const auto free = std::find(sprays.begin(), sprays.end(), nullptr);
    if (free == sprays.end())
        records::not_implemented("spray emitter storage");
    *free = std::make_unique<ModelSpray>(capacity, definition, state.spray_vertices);
    return spray_base + static_cast<oa_ref32>(free - sprays.begin() + 1);
}

/// A wound sprays along the blood piece's direction, five draws a drop on the tick's stream.
void emit_spray(
    void* owner,
    oa_ref32 link,
    int32_t count,
    const sim::map::CellPoint& point,
    const sim::map::CellPoint& direction
) {
    auto& state = match(owner);
    auto& spray = model_spray(state, link);
    effects::render_emit_scaled_heading(
        spray.emitter,
        spray.store,
        state.runtime_seed,
        static_cast<uint32_t>(count),
        point,
        direction
    );
}

/// A flying piece sprays on random headings, four draws a drop on the tick's stream.
void place_spray(void* owner, oa_ref32 link, uint32_t count, const sim::map::CellPoint& position) {
    auto& state = match(owner);
    auto& spray = model_spray(state, link);
    effects::render_emit_on_random_heading(
        spray.emitter, spray.store, state.runtime_seed, count, position
    );
}

/// Drops fall under the match's gravity and leave spots where they land above the sea.
uint8_t step_spray(Setup& state, oa_ref32 link) {
    auto& spray = model_spray(state, link);
    return effects::render_step_spray_freelist(
        spray.emitter, spray.store, state.game, state.plots, state.splash.list, state.emitters.spots
    );
}

/// Destroys the spray with its drops.
void release_spray(Setup& state, oa_ref32 link) {
    auto& spray = model_spray(state, link);
    spray.emitter.destroy(spray.store);
    state.sprays[link - spray_base - 1].reset();
}

/// Point draws of the spray and the ground spots on the battle's renderer.
present::core::PictureHooks point_picture_hooks(Setup& state, uint32_t& drawn);

bool advance_smoke(Setup& state, effects::MatchEmitters& emitters) {
    return effects::render_cull_dead_effects(
        emitters, state.game, &state.runtime_seed, [](void* source) {
            return oa::base::rand15::rand15_step(static_cast<uint32_t*>(source));
        }
    );
}

/// Wake references follow the construction slots, in the same model order.
ModelWake& model_wake(Setup& state, oa_ref32 link) {
    auto& wake = state.models.at(link - Setup::model_count - 1).wake;
    if (!wake || wake->storage.slot.reference != link)
        records::not_implemented("model wake");
    return *wake;
}

/// Fire references follow both the construction and wake slots.
auto& model_fire(Setup& active, oa_ref32 link) {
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

/// Reserve one independently owned emitter and the head of its circular list.
void launch_flame(Setup& state, KingdomsShot& shot, const KingdomsFlameWeapon& behavior) {
    auto& slots = state.flames;
    const auto free = std::find(slots.begin(), slots.end(), nullptr);
    if (free == slots.end())
        records::not_implemented("flame emitter capacity");
    effects::EmitterSlot<effects::FlameEmitter> slot{};
    free->reset(new (std::nothrow) effects::FlameEmitter{});
    auto& store = state.flame_store;
    if (*free) {
        reserve_particle_node(store, state.flame_nodes);
        slot.reference = static_cast<oa_ref32>(free - slots.begin() + 1);
        slot.operations = static_cast<oa_ref32>(ModelEmitter::flame);
        slot.head = store.free_head;
        store.free_head = store.nodes[slot.head - 1].next;
    }
    effects::render_attach_flame(shot, behavior, slot);
    if (*free) {
        **free = slot.emitter;
        auto& head = store.nodes[slot.head - 1];
        head.next = slot.sentinel.next;
        head.previous = slot.sentinel.previous;
    }
}

/// Follow the projectile's attachment through pool compaction.
effects::FlameEmitter& flame_emitter(Setup& state, oa_ref32 ref) {
    const auto& emitter = state.flames.at(ref - 1);
    if (!emitter)
        records::not_implemented("missing flame emitter");
    return *emitter;
}

/// Resolve the model and its animation pool before inserting at the tail.
void emit_fire(
    Setup& active,
    KingdomsModelObject& model,
    oa_ref32 slot,
    const KingdomsPoint& point,
    int32_t variant
) {
    auto& fire = active.fires.at(slot - 1);
    if (!model.damage_flame_emitter) {
        reserve_particle_node(active.fire_store, active.fire_nodes);
        auto& store = active.fire_store;
        fire.reference = static_cast<oa_ref32>(fire_base + slot);
        fire.operations = static_cast<oa_ref32>(ModelEmitter::damage);
        fire.head = store.free_head;
        store.free_head = store.nodes[fire.head - 1].next;
    }
    effects::ParticleSpawnHooks hooks{&active};
    hooks.damage =
        [](void* owner, oa_ref32 link, uint32_t count, const KingdomsPoint& origin, int32_t size) {
            auto& state = match(owner);
            auto& attached = model_fire(state, link);
            auto& list = attached.emitter;
            auto& store = state.fire_store;
            if (!list.count) {
                auto& head = store.nodes[list.sentinel - 1];
                head.next = attached.sentinel.next;
                head.previous = attached.sentinel.previous;
            }
            if (list.count < list.cap)
                reserve_particle_node(state.fire_store, state.fire_nodes);
            const auto& table = state.spray.flames;
            const auto total =
                static_cast<size_t>(table.small.count + table.medium.count + table.large.count);
            effects::DamageFlamePools pools{
                {table.small, table.medium, table.large},
                {table.sequences, total},
                effects::ParticleSequences(state.animations)
            };
            effects::render_spawn_spray_variants(
                list,
                store,
                state.runtime_seed,
                count,
                {origin.x, origin.y, origin.z},
                static_cast<uint32_t>(size),
                pools
            );
        };
    effects::render_emit_damage_flame(point, variant, model, fire, hooks);
}

/// Draw the flame only when one of its two endpoints is in sight.
void draw_flame(Setup& state, const KingdomsShot& shot) {
    struct Segment {
        Setup& active;
        const KingdomsShot& shot;
        oa_ref32 holder{};
    } segment{state, shot};

    sim::map::SegmentEnds ends{};
    ends.hud = {shot.live_x, shot.live_y, shot.live_z};
    std::memcpy(&ends.first, shot.block_after_live, sizeof ends.first);
    ends.second = {shot.pos_a, shot.pos_b, shot.pos_c};
    sim::map::SegmentHooks draw{};
    draw.context = &segment;
    draw.endpoint_visible = [](void* context, const sim::map::CellPoint& point) -> int32_t {
        auto& active = static_cast<Segment*>(context)->active;
        return present::view::console_test_point_in_view(active.game, point);
    };
    draw.hud_key = [](void* context, const sim::map::SegmentMark*) -> int32_t {
        auto& source = *static_cast<Segment*>(context);
        const auto& visible = source.active.battle.sight.effect_hooks;
        return visible.sprite(
            visible.context, std::as_bytes(std::span{source.shot.weapon_art_state})
        );
    };
    draw.draw_hud = [](void* context,
                       int32_t slot,
                       int32_t x,
                       int32_t y,
                       int32_t shadow,
                       int32_t fade,
                       int32_t alpha) {
        auto& source = *static_cast<Segment*>(context);
        const auto& visible = source.active.battle.sight.effect_hooks;
        visible.draw_sprite(
            visible.context, slot, x, y, shadow, fade, alpha, source.shot.live_y >> 16
        );
    };
    draw.begin_scene = [](void* context) {
        auto& source = *static_cast<Segment*>(context);
        const auto& h = source.active.battle.hooks;
        source.holder = h.holder(h.context);
    };
    draw.device = [](void* context) -> void* {
        auto& source = *static_cast<Segment*>(context);
        const auto& h = source.active.battle.hooks;
        (void)h.acquire(h.context, source.holder);
        return &source.active.software->backend;
    };
    draw.begin_pass = [](void* context, int32_t mode) {
        static_cast<Segment*>(context)->active.software->backend.set_state(mode);
    };
    draw.draw_object = [](void* context) {
        auto& source = *static_cast<Segment*>(context);
        auto& active = source.active;
        const auto& h = active.battle.hooks;
        const auto& box = active.play_area;
        const effects::ParticleView camera{
            active.game, {box.x1, box.y1, box.x2, box.y2}, active.world_effects.pictures
        };
        const effects::ParticleDrawHooks device{h.context, h.holder, h.acquire, h.release};
        effects::render_draw_flame_frames(
            flame_emitter(active, source.shot.object_a).list,
            active.flame_store.nodes,
            camera,
            device
        );
    };
    draw.end_scene = [](void* context) {
        auto& source = *static_cast<Segment*>(context);
        const auto& h = source.active.battle.hooks;
        h.release(h.context, source.holder);
    };
    const auto* spell = sim::combat::weapon_from(state.shot_env.weapons, shot.weapon);
    sim::map::map_draw_segment_if_visible(
        state.game,
        ends,
        state.rules,
        state.sight_words,
        state.los.at(state.game.periodic_seat),
        spell->weapon_art != 0,
        nullptr,
        draw
    );
}

/// Side, feature and spell pictures share a single archive directory.
oa_ref32 animation(Setup& state, const char* file, const char* name) {
    const auto archive = state.animations.open_taf(*state.catalogue.files, file);
    return state.animations.find(archive, name);
}

/// Art references are one-based byte positions in the match's picture list.
void bind_wave_pictures(Setup& state, defs::WeaponAssets& assets) {
    auto& remote = assets.remote;
    if (!assets.shot_art.empty())
        remote.shot_art = animation(state, assets.shot_art.c_str(), assets.shot_art.c_str());
    if (remote.radius_begin || assets.radius_art.empty())
        return;
    const auto next = [&] {
        return static_cast<oa_ref32>(1 + state.wave_pictures.size() * sizeof(oa_ref32));
    };
    remote.radius_begin = next();
    for (const auto& name : assets.radius_art)
        state.wave_pictures.push_back(animation(state, name.c_str(), name.c_str()));
    remote.radius_end = next();
    remote.radius_cap = remote.radius_end;
}

/// The operation table selects the pulse and any bolt that precedes the rings.
std::optional<sim::combat::WaveImpact> wave_impact(defs::BehaviorKind kind) {
    using enum defs::BehaviorKind;
    using sim::combat::WaveImpact;
    switch (kind) {
    case remote_other:
        return WaveImpact::strike;
    case earthquake:
        return WaveImpact::earthquake;
    case remote_mind:
        return WaveImpact::convert;
    case remote_frozen:
        return WaveImpact::freeze;
    default:
        return std::nullopt;
    }
}

/// The pulse and picture visit the same units in terrain order.
sim::combat::BeamHooks beam_area(Setup& state) {
    sim::combat::BeamHooks hooks{};
    hooks.context = &state;
    hooks.storage = state.bolt_targets;
    hooks.visit = [](void* owner,
                     const sim::map::CellPoint& point,
                     int32_t radius,
                     void (*accept)(void*, const KingdomsUnit&),
                     void* data) {
        struct Visit {
            void (*call)(void*, const KingdomsUnit&){};
            void* context{};
        } visit{accept, data};
        sim::map::sim_visit_area(
            point,
            radius,
            match(owner).env.map,
            [](void* context, KingdomsUnit& unit) {
                const auto& op = *static_cast<Visit*>(context);
                op.call(op.context, unit);
            },
            &visit
        );
    };
    return hooks;
}

/// Line and area spells share the camera, drawing device and caster's muzzle.
void draw_bolt(Setup& state, const defs::WeaponAssets& assets, KingdomsShot& shot) {
    auto* owner = &state;
    const auto* caster = sim::combat::unit_from(state.shot_env.units, shot.owner);
    if (!caster)
        records::not_implemented("lightning caster");
    const auto& frame = state.software->frame;
    // A bolt's jagged line, and the target an area bolt is drawn to, are
    // rolled once per drawn frame, so they use the picture's stream.
    auto drawn = state.shot_env;
    drawn.random_state = &state.picture_seed;
    effects::LightningDraw bolt{drawn};
    bolt.clip = {frame.clip_left(), frame.clip_top(), frame.clip_right(), frame.clip_bottom()};
    bolt.width = frame.width();
    bolt.height = frame.height();
    // Two signed whole coordinates, half the height and a quarter of the short axis.
    constexpr size_t reach = 65535 + 32767 + 65535 / 4;
    state.bolt_points.resize(reach + 1);
    bolt.points = state.bolt_points;
    bolt.lines.context = owner;
    bolt.lines.visible = state.battle.sight.effect_hooks.on_screen;
    bolt.lines.draw = state.software->drawing();
    bolt.lines.state = [](void* context, oa_ref32 device, uint32_t mode, uint32_t value) {
        const auto draw = match(context).software->drawing();
        draw.bind(draw.context, device, static_cast<int32_t>(mode), value);
    };
    bolt.lines.submit = [](void* context,
                           oa_ref32 device,
                           uint32_t primitive,
                           std::span<const present::core::HandlerVertex> vertices) {
        const auto draw = match(context).software->drawing();
        draw.lines(draw.context, device, static_cast<int32_t>(primitive), vertices);
    };
    bolt.sprites = state.world_effects.pictures;
    bolt.hooks.subdivide = [](void*,
                              std::span<present::core::PicturePoint> points,
                              int32_t first,
                              int32_t last,
                              int32_t amplitude,
                              uint32_t& seed) {
        effects::render_subdivide_lightning(points, first, last, amplitude, seed);
    };
    const auto& calls = state.announcements;
    bolt.pieces = calls.calls.pieces(owner, *caster);
    bolt.scripts = calls.scripts;
    bolt.settings = &state.rules;
    bolt.sight_grid = state.sight.buffers.grid;
    bolt.seat_sight = state.los.at(state.game.periodic_seat).data();

    if (assets.kind == defs::BehaviorKind::lightning)
        return effects::render_draw_textured_beam(assets.lightning, shot, bolt);
    bolt.area = beam_area(state);
    if (assets.kind == defs::BehaviorKind::remote_mind)
        return effects::render_draw_mind_control_lightning(assets.bolt, shot, bolt);
    effects::render_draw_freeze_lightning(assets.bolt, shot, bolt);
}

/// The shot release call shares one reference space with flame emitters.
constexpr oa_ref32 wave_base = sim::combat::ShotPool::capacity;

/// Match resources for one spell step or draw. The shot owns the emitter across frames.
struct WaveContext {
    Setup& state;
    const defs::WeaponAssets& assets;
    KingdomsShot& shot;

    WaveEmitter& emitter(oa_ref32 ref) const {
        auto& wave = state.waves.at(ref - wave_base - 1);
        if (!wave.list.calls)
            records::not_implemented("missing wave emitter");
        return wave;
    }

    sim::combat::RingHooks hooks() {
        sim::combat::RingHooks actions{};
        actions.context = this;
        actions.create = [](void* owner, uint32_t limit) -> oa_ref32 {
            auto& waves = static_cast<WaveContext*>(owner)->state.waves;
            const auto free = std::find_if(waves.begin(), waves.end(), [](const auto& wave) {
                return !wave.list.calls;
            });
            if (free == waves.end() || limit >= free->nodes.size())
                records::not_implemented("wave emitter capacity");
            free->list = {};
            free->list.calls = static_cast<oa_ref32>(ModelEmitter::wave);
            free->list.cap = limit;
            free->store = {free->nodes, 0, 1};
            free->nodes.front().next = free->nodes.front().previous = free->list.sentinel;
            return wave_base + static_cast<oa_ref32>(free - waves.begin() + 1);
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
            const auto& box = active.play_area;
            const effects::ParticleView camera{
                active.game, {box.x1, box.y1, box.x2, box.y2}, active.world_effects.pictures
            };
            const effects::ParticleDrawHooks device{h.context, h.holder, h.acquire, h.release};
            const auto holder = h.holder(h.context);
            (void)h.acquire(h.context, holder);
            constexpr int ring_state = 5;
            active.software->backend.set_state(ring_state);
            effects::render_draw_sequence_frames(wave.list, wave.store.nodes, camera, device);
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
                active.world_effects.pictures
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

/// The three attachment ranges keep their identity when the shot pool compacts.
constexpr oa_ref32 hail_base = wave_base + sim::combat::ShotPool::capacity;

HailSpray& hail_spray(Setup& state, oa_ref32 ref) {
    auto& item = state.hail_sprays.at(ref - hail_base - 1);
    if (!item)
        records::not_implemented("missing hail emitter");
    return *item;
}

void launch_hail(
    Setup& state,
    const KingdomsHailBehavior& hail,
    KingdomsShot& shot,
    const KingdomsUnit& unit,
    const KingdomsWeaponSlot& slot,
    const sim::combat::LaunchSite& site
) {
    auto& pool = state.hail_sprays;
    const auto free = std::find(pool.begin(), pool.end(), nullptr);
    if (free == pool.end())
        records::not_implemented("hail emitter capacity");
    const auto ref = hail_base + static_cast<oa_ref32>(free - pool.begin() + 1);

    struct Launch {
        Setup& state;
        const sim::combat::LaunchSite& site;
    } launch{state, site};

    sim::combat::HailHooks actions{};
    actions.context = &launch;
    actions.launch = [](void* owner,
                        const KingdomsHailBehavior&,
                        KingdomsShot& current,
                        const KingdomsUnit& caster,
                        const KingdomsWeaponSlot&) {
        auto& start = *static_cast<Launch*>(owner);
        sim::combat::sim_launch_remote_shot(
            current, caster, start.site, start.state.shot_env, start.state.shot_hooks.flight
        );
    };
    sim::combat::HailEmitter ring{};
    sim::combat::HailNode head{};
    sim::combat::sim_attach_hail_emitter(
        hail,
        shot,
        unit,
        slot,
        {&ring, &head, ref, 1, static_cast<oa_ref32>(ModelEmitter::hail)},
        state.game,
        actions
    );
    *free = std::make_unique<HailSpray>();
    auto& spray = **free;
    spray.emitter = std::bit_cast<effects::ParticleEmitter>(ring);
    spray.nodes.resize(ring.limit + 1u);
    spray.recycled.resize(ring.limit);
    spray.nodes.front().next = head.next;
    spray.nodes.front().previous = head.previous;
    spray.store = {ring.head, spray.nodes, 1, spray.recycled, 0};
}

void bind_hail(Setup& setup) {
    auto& hooks = setup.shot_hooks.hail;
    hooks.context = &setup;
    hooks.burst = [](void* owner,
                     oa_ref32 child,
                     int32_t count,
                     const sim::map::CellPoint& point,
                     oa_ref32 art,
                     int32_t explosion,
                     int32_t delay) {
        auto& state = match(owner);
        auto& spray = hail_spray(state, child);
        effects::render_spawn_velocity_burst(
            spray.emitter,
            spray.store,
            static_cast<uint32_t>(count),
            point,
            {art, state.animations.sequence(art)},
            explosion,
            delay,
            state.game
        );
    };
    hooks.reap = [](void* owner, oa_ref32 child) -> uint8_t {
        auto& state = match(owner);
        auto& spray = hail_spray(state, child);
        effects::ParticleHooks particles{};
        particles.context = owner;
        particles.smoke = [](void* context,
                             oa_ref32 ref,
                             uint32_t count,
                             const sim::map::CellPoint& point,
                             int32_t period,
                             uint8_t kind,
                             uint8_t steam) {
            auto& active = match(context);
            if (!ref || ref != active.spray.smoke)
                records::not_implemented("hail smoke");
            effects::render_spawn_smoke(
                active.smoke,
                active.emitters.puffs,
                active.game,
                effects::ParticleSequences(active.animations),
                active.runtime_seed,
                count,
                point,
                period,
                kind,
                steam
            );
        };
        return oa::sim::particles_shared::walk_particles(
            spray, [&](effects::HailParticle& particle) {
                const auto* frames = state.animations.sequence(particle.animation.sequence);
                if (!frames)
                    records::not_implemented("hail animation");
                return !effects::render_step_particle_gravity(
                    particle, state.world_effects, state.plots, *frames, state.spray, particles
                );
            }
        );
    };
    hooks.draw = [](void* owner, oa_ref32 child) {
        auto& state = match(owner);
        const auto& spray = hail_spray(state, child);
        const auto& h = state.battle.hooks;
        const auto& box = state.play_area;
        effects::render_draw_list_frames(
            std::bit_cast<effects::ParticleChain>(spray.emitter),
            spray.store,
            {state.game, {box.x1, box.y1, box.x2, box.y2}, state.world_effects.pictures},
            {h.context, h.holder, h.acquire, h.release}
        );
    };
}

void start_animation(Setup& state, KingdomsFeatureCursor& cursor, oa_ref32 art, int32_t frame) {
    const auto* sequence = state.animations.sequence(art);
    if (!sequence)
        records::not_implemented("spell animation");
    present::core::render_bind_frame_sequence(cursor, art, *sequence, frame);
}

/// Loads side animations and connects live models to the shared particle pool.
void bind_model_effects(Setup& setup) {
    setup.game.fx_steam = animation(setup, "steam", "steam");
    const auto smoke =
        setup.animations.open_gaf(*setup.catalogue.files, "smoke", setup.game.fx_pcx);
    setup.game.fx_smoke = setup.animations.find(smoke, "smoke01");
    setup.game.fx_bigsmoke = animation(setup, "bigsmoke", "bigsmoke");
    // Side data names each picture by file and frame. The particle pool uses
    // the animation directory shared with models and map features.
    for (int32_t i = 0; i < setup.game.side_count; ++i) {
        auto& side = setup.game.sides[i];
        const auto& assets = setup.sides.assets[i];
        if (side.logo) {
            const auto file = setup.animations.open_gaf(
                *setup.catalogue.files, assets.logo.file, setup.game.colorlogos_pcx
            );
            side.logo = setup.animations.find(file, assets.logo.frame);
        }
        if (side.build_sparkle)
            side.build_sparkle =
                animation(setup, assets.build_sparkle.file, assets.build_sparkle.frame);
        if (side.nimbus)
            side.nimbus = animation(setup, assets.nimbus, assets.nimbus);
    }
    auto& store = setup.energy;
    store.nodes.context = &setup;
    store.nodes.resolve = [](void* owner, oa_ref32 link) -> effects::EnergyNode& {
        auto& state = match(owner);
        if (link <= Setup::model_count)
            return state.build_slots.at(link - 1).links;
        return state.sparks.at(link - Setup::model_count - 1);
    };
    // The model and its emitter hold the same one-based unit slot.
    store.units.context = &setup;
    store.units.resolve = [](void* owner, oa_ref32 ref) -> const KingdomsUnit& {
        return match(owner).slots.at(ref - 1);
    };
    store.pictures = setup.world_effects.pictures;
    setup.walk_state.energy = &store;
    setup.walk_state.construction = setup.build_slots;
    setup.walk.step_emitter = [](void* context, oa_ref32 link) {
        auto& state = *static_cast<MatchWalk*>(context);
        if (link > spray_base) {
            (void)step_spray(match(state.env.calls.context), link);
            return;
        }
        if (link > smoke_base) {
            auto& active = match(state.env.calls.context);
            (void)advance_smoke(active, attached_smoke(active, link).emitters);
            return;
        }
        if (link > fire_base) {
            auto& active = match(state.env.calls.context);
            auto& fire = model_fire(active, link);
            (void)effects::render_step_damage_flames(
                fire.emitter, active.fire_store, effects::ParticleSequences(state.animations)
            );
            return;
        }
        if (link > Setup::model_count) {
            model_wake(match(state.env.calls.context), link).advance(state.env.map);
            return;
        }
        if (!link || link > state.construction.size())
            records::not_implemented("unit emitter slot");
        auto& build = state.construction[link - 1];
        if (build.reference != link ||
            build.emitter.methods != static_cast<oa_ref32>(ModelEmitter::construction))
            records::not_implemented("unit emitter method");
        (void)effects::render_step_build_energy_freelist(build.emitter, *state.energy);
    };
}

/// Returns an available one-based model slot, shared by both allocation paths.
oa_ref32 reserve_model(const Setup& setup) {
    for (std::size_t i = 0; i < setup.models.size(); ++i)
        if (!setup.models[i].state)
            return static_cast<oa_ref32>(i + 1);
    records::not_implemented("model slots exhausted");
}

/// Each live model has one list head in the match's construction table.
present::model::BuildSlot& reserve_emitter(Setup& setup, oa_ref32 slot) {
    auto& build = setup.build_slots.at(slot - 1);
    build.reference = slot;
    build.methods = static_cast<oa_ref32>(ModelEmitter::construction);
    build.head = slot;
    return build;
}

/// Reclaim live particles before returning the model's embedded list head.
oa_ref32 release_model_emitter(void* owner, oa_ref32 link, uint8_t flags) {
    auto& state = match(owner);
    if (link > spray_base) {
        release_spray(state, link);
        return link;
    }
    if (link > smoke_base) {
        state.models.at(link - smoke_base - 1).smoke.reset();
        return link;
    }
    if (link > fire_base) {
        auto& fire = model_fire(state, link);
        if (effects::render_release_damage_flames(
                fire.emitter, state.fire_store, flags, static_cast<oa_ref32>(ModelEmitter::inactive)
            ))
            fire = {};
        return link;
    }
    if (link > Setup::model_count) {
        auto& wake = state.models.at(link - Setup::model_count - 1).wake;
        if (!wake || wake->storage.slot.reference != link)
            records::not_implemented("release model wake");
        wake.reset();
        return link;
    }
    auto& build = state.build_slots.at(link - 1);
    if (build.reference != link || build.emitter.head != link ||
        build.emitter.methods != static_cast<oa_ref32>(ModelEmitter::construction))
        records::not_implemented("model emitter kind");
    const bool release = effects::render_release_build_energy(
        build.emitter, state.energy, flags, static_cast<oa_ref32>(ModelEmitter::inactive)
    );
    // The last node returned belongs to the model slot. Only the particles
    // following it can be allocated by a different model.
    state.energy.free_head = build.links.next;
    if (release)
        build = {};
    return link;
}

/// Locks and releases cached textures through the same device that uploaded them.
present::core::PictureHooks model_picture_hooks(void* context) {
    present::core::PictureHooks pictures{};
    pictures.context = context;
    pictures.lock = [](void* owner) { (void)match(owner).software->acquire(); };
    pictures.unlock = [](void* owner) { match(owner).software->leave(); };
    pictures.release = [](void* owner, oa_ref32& handle) {
        match(owner).software->backend.release_surface(handle);
    };
    return pictures;
}

/// Connects each live unit to its model and the shared tree of its type.
void bind_models(Setup& setup) {
    auto& hooks = setup.scripts.hooks;
    hooks.exists = [](void* owner, const char* path) {
        auto* file = match(owner).catalogue.files->open(path);
        if (!file)
            return false;
        AssetStore::close(file);
        return true;
    };
    hooks.geometry = [](void* owner, std::string_view name) {
        auto& state = match(owner);
        const std::string stem(name);
        char path[260]{};
        base::text::build_variant_path(
            path,
            "objects3d",
            stem.c_str(),
            "3DO",
            state.scripts.variant,
            [&](const char* candidate) { return state.scripts.hooks.exists(owner, candidate); }
        );
        return present::model::load_unit_geometry(
            state.game, state.geometry, state.textures, *state.catalogue.files, name, path
        );
    };
    hooks.height = [](void* owner, oa_ref32 root) {
        return present::model::render_max_piece_extent(match(owner).geometry, root);
    };
    hooks.allocate_object = [](void* owner, oa_ref32 root, oa_ref32 palette) {
        auto& state = match(owner);
        const auto slot = reserve_model(state);
        auto& instance = state.models[slot - 1];
        instance.geometry = &state.geometry.models.at(root);
        instance.state = present::model::render_alloc_model_object_state(
            slot, root, palette, instance.geometry->pieces()
        );
        instance.state->cache_owner =
            static_cast<oa_ref32>(1 + (slot - 1) * sizeof(KingdomsModelObject));
        return slot;
    };
    hooks.build_object =
        [](void* owner, oa_ref32 root, const formats::cob::CobProgram& image, KingdomsUnit& unit) {
            auto& state = match(owner);
            const auto slot = reserve_model(state);
            auto& definition = state.scripts.definitions[unit.def];
            const auto& assets = state.types.units.at(unit.def).assets;
            if (definition.shadow)
                definition.shadow = shadow_animation(state, assets);
            const std::vector<std::string_view> names(
                image.piece_names.begin(), image.piece_names.end()
            );
            const present::model::UnitModel model{
                unit.slot_index + 1u,
                unit,
                definition,
                names,
                state.animations.sequence(definition.shadow),
                true,
                state.pace->refresh.detail_limit,
                present::model::ModelRefresh::detail_end
            };
            auto& build = reserve_emitter(state, slot);
            auto& instance = state.models[slot - 1];
            instance.geometry = &state.geometry.models.at(root);
            instance.state = present::model::render_build_unit_object_state(
                slot, root, model, &build, instance.geometry->pieces()
            );
            instance.state->cache_owner =
                static_cast<oa_ref32>(1 + (slot - 1) * sizeof(KingdomsModelObject));
            return slot;
        };
    setup.env.calls.release_script_machine = [](void* owner, oa_ref32 link) {
        auto& state = match(owner);
        auto& model = state.models.at(link - 1).state;
        if (!model)
            records::not_implemented("unit model release");
        present::model::PieceHooks release{};
        release.context = owner;
        release.drop_emitter = release_model_emitter;
        present::model::render_free_model_object_state(
            model, &state.active_types.pictures.memory, model_picture_hooks(owner), release
        );
    };
}

/// Connects the map and mission definitions to the match's live image and model stores.
void bind_feature_assets(Setup& setup) {
    auto& host = setup.feature_host;
    host.user = &setup;
    host.open_picture = [](void* owner, const char* stem) {
        auto& state = match(owner);
        return state.animations.open_gaf(*state.catalogue.files, stem, state.game.feature_palette);
    };
    host.open_sequence = [](void* owner, oa_ref32 file, const char* name) {
        return match(owner).animations.find(file, name);
    };
    host.open_flame = [](void* owner, const char* name) {
        return animation(match(owner), name, name);
    };
    host.open_model = [](void* owner, const char* name) {
        return match(owner).scripts.hooks.geometry(owner, name);
    };
    host.open_burn_weapon = [](void* owner, const formats::tdf::Block* block) {
        auto& state = match(owner);
        const defs::LoadContext context{
            .movement = &state.movement,
            .sides = state.game.sides,
            .side_count = state.game.side_count,
            .lava_map = state.selected.lava_world == 1
        };
        return defs::add_weapon(&state.feature_weapons, block, &context);
    };
    host.mark_sequence = [](void* owner, oa_ref32 link, uint8_t mode) {
        set_feature_mode(*match(owner).animations.repeat_flags(link), mode);
    };
    host.start_cursor = [](void* owner, KingdomsFeatureCursor* cursor, oa_ref32 link) {
        present::model::start_picture_cursor(*cursor, match(owner).animations.sequence(link), link);
    };
    auto& hooks = setup.feature_objects.hooks;
    hooks.create_model = [](void* owner, oa_ref32 root, oa_ref32 palette) {
        auto& state = match(owner);
        // Side features name the palette itself. The scene takes its member slot.
        for (int32_t i = 0; i < state.game.side_count; ++i) {
            if (state.game.sides[i].palette == palette) {
                palette = static_cast<oa_ref32>(i + 1 + offsetof(KingdomsSide, palette));
                break;
            }
        }
        return state.scripts.hooks.allocate_object(owner, root, palette);
    };
    hooks.release_model = setup.env.calls.release_script_machine;
    hooks.release_effect = [](void* owner, oa_ref32 link, int32_t) {
        match(owner).feature_smoke.at(link - feature_smoke_base - 1).reset();
    };
    hooks.bind_bounds = [](void* owner, oa_ref32 slot, const sim::features::FeatureBounds& bounds) {
        auto& state = match(owner);
        auto& build = reserve_emitter(state, slot);
        present::model::bind_build_emitter(
            state.models.at(slot - 1).state->object,
            &build,
            bounds.unit,
            bounds.radius,
            bounds.height,
            bounds.range
        );
    };
}

/// Resolves the model id supplied by the two model constructors.
MatchModel& match_model(void* owner, oa_ref32 link) {
    auto& models = match(owner).models;
    if (!link || link > models.size() || !models[link - 1].state)
        records::not_implemented("unit model");
    return models[link - 1];
}

sim::script::HostModel script_model(void* owner, oa_ref32 link) {
    auto& model = *match_model(owner, link).state;
    return {model.object, model.pieces};
}

/// Unit scripts and squads both address units within the match's packed pool.
oa_ref32 match_unit_ref(const Setup& state, const KingdomsUnit& unit) {
    return state.game.unit_array_begin +
           static_cast<oa_ref32>(unit.slot_index * sizeof(KingdomsUnit));
}

/// The burst describes the front of the flying request. The launcher fills
/// the remaining fields from the unit and the detached model piece.
void launch_script_piece(void* owner, const sim::combat::SpreadBurst& burst) {
    auto& state = match(owner);
    auto& unit = *state.pieces.hooks.unit_for_ref(owner, burst.source);
    auto& model = match_model(owner, unit.script_machine);
    const auto table = model.table();
    const auto* definition = unit_definition(owner, unit);
    auto* storage = state.world_effects.manager.get();
    if (!definition || !storage || burst.subject >= table.pieces.size())
        records::not_implemented("script burst model");
    sim::script::calls::FlyingRequest request{};
    request.unit = burst.source;
    request.piece_index = static_cast<int32_t>(burst.subject);
    request.velocity = {burst.along, burst.across, burst.vertical};
    request.lifetime = burst.reach;
    request.carried = static_cast<uint32_t>(burst.primary);
    request.flags = burst.marks;
    auto& cache = storage->cache;
    sim::script::calls::FlyingHooks spray{};
    spray.context = owner;
    spray.make_emitter = make_spray;
    spray.place_emitter = place_spray;
    sim::combat::sim_forward_unit_blood(
        {storage->pool, {reinterpret_cast<uint8_t*>(&cache), sizeof(cache)}},
        request,
        unit,
        *definition,
        model.state->object,
        model.state->pieces.data(),
        state.visual.pixel_sampling,
        table.links,
        state.announcements.scripts,
        spray
    );
}

/// Unit scripts and passenger transfers share the list of world pictures.
void append_sprite(Setup& active, const sim::map::CellPoint& position, oa_ref32 art) {
    auto& list = active.world_sprites;
    if (art && !list.returned) {
        const auto offset = active.sprite_nodes.size() * sizeof(effects::SpriteNode);
        if (offset > std::numeric_limits<oa_ref32>::max() - list.nodes.base)
            records::not_implemented("world sprite address");
        active.sprite_nodes.emplace_back();
        active.spare_sprites.resize(active.sprite_nodes.size() - 1);
        list.nodes.records = active.sprite_nodes;
        list.available = active.spare_sprites;
        list.available[list.returned++] = list.nodes.base + static_cast<oa_ref32>(offset);
    }
    effects::render_append_world_sprite(
        list, {position.x, position.y, position.z}, art, active.world_effects.pictures
    );
}

/// Resolve the piece after the viewer's sight test and the model transform.
void script_effect(void* owner, KingdomsUnit& unit, uint32_t piece, int32_t code) {
    auto& state = match(owner);
    auto& model = match_model(owner, unit.script_machine);
    effects::PieceEffectHooks hooks{};

    struct Source {
        Setup& state;
        MatchModel& model;
        oa_ref32 slot{};
    } source{state, model, unit.script_machine};

    hooks.context = &source;
    hooks.visible = [](void* context, const KingdomsPlayer& viewer, const KingdomsUnit& actor) {
        return unit_in_sight(&static_cast<Source*>(context)->state, viewer, actor);
    };
    hooks.transform =
        [](void* context, const KingdomsUnit& actor, uint32_t index) -> const KingdomsModelPiece& {
        auto& live = static_cast<Source*>(context)->model;
        present::model::render_build_object_rotation(*live.state, actor, live.geometry->pieces());
        return live.state->pieces.at(index);
    };
    hooks.vertices = [](void* context, oa_ref32 ref) -> const KingdomsPoint* {
        const auto links = static_cast<Source*>(context)->model.table().links;
        return links.vertices(links.context, ref);
    };
    hooks.picture = [](void* context, const KingdomsPoint& position, oa_ref32 art) {
        auto& active = static_cast<Source*>(context)->state;
        append_sprite(active, {position.x, position.y, position.z}, art);
    };
    hooks.wake = [](void* context,
                    const KingdomsPoint& from,
                    const KingdomsPoint& to,
                    int32_t period,
                    KingdomsModelObject& object) {
        auto& active = *static_cast<Source*>(context);
        auto& wake = active.model.wake;
        if (!object.wake_emitter) {
            const auto link = static_cast<oa_ref32>(Setup::model_count + active.slot);
            wake = std::make_unique<ModelWake>(
                active.slot, link, static_cast<oa_ref32>(ModelEmitter::wake)
            );
        }
        if (!wake)
            records::not_implemented("script wake");
        effects::ParticleSpawnHooks spawn{};
        spawn.context = &active.state;
        spawn.wake = [](void* data,
                        oa_ref32 link,
                        uint32_t count,
                        const KingdomsPoint& a,
                        const KingdomsPoint& b,
                        int32_t life) {
            auto& session = match(data);
            auto& target = model_wake(session, link);
            effects::WakeStore store{std::span(target.nodes).subspan(1), target.free_head};
            effects::render_spawn_nodes_along_segment(
                target.storage.slot.emitter.list, store, session.runtime_seed, count, a, b, life
            );
            target.free_head = store.free_head;
        };
        effects::render_make_fx_list(from, to, period, object, wake->storage, spawn);
    };
    const auto smoke = []<auto emit>() {
        return +[](void* context, const KingdomsPoint& point, KingdomsModelObject& object) {
            auto& active = *static_cast<Source*>(context);
            auto& ring = active.model.smoke;
            if (!object.smoke_emitter)
                ring =
                    std::make_unique<ModelSmoke>(static_cast<oa_ref32>(smoke_base + active.slot));
            if (!ring)
                records::not_implemented("model smoke storage");
            effects::ParticleSpawnHooks spawn{};
            spawn.context = &active.state;
            spawn.smoke = spawn_attached_smoke<KingdomsPoint, uint32_t, bool>;
            emit(point, &object, ring->storage, spawn);
        };
    };
    hooks.smoke = smoke.operator()<effects::render_construct_particle_emitter>();
    hooks.dark = smoke.operator()<effects::render_emit_dark_smoke>();
    hooks.steam = smoke.operator()<effects::render_emit_steam>();
    hooks.damage =
        [](void* context, const KingdomsPoint& at, int32_t size, KingdomsModelObject& object) {
            auto& active = *static_cast<Source*>(context);
            emit_fire(active.state, object, active.slot, at, size);
        };
    hooks.bubbles =
        [](void*, const KingdomsPoint& from, const KingdomsPoint& to, int32_t life, int32_t layer) {
            effects::render_submerged_bubbles(from, to, life, layer);
        };
    effects::render_emit_piece_fx(state.game, unit, model.state->object, piece, code, hooks);
}

/// Reads the current seat's sight and audio gate for map and interface sounds.
audio::sound::SoundPlayback match_playback(Setup& active) {
    return {
        active.game,
        active.rules,
        active.sound_device->gate,
        active.playback,
        {active.game.view_columns, active.game.view_rows},
        active.plots,
        active.sight_words.data(),
        active.los.at(active.game.periodic_seat).data(),
        active.audio_hooks
    };
}

/// Terrain impact calls receive the shot environment that scored the contact.
Setup& impact_match(void* context) {
    return match(static_cast<sim::combat::ShotEnv*>(context)->calls.context);
}

/// Plays a shot or impact through the periodic seat's visibility and camera.
int32_t play_at(Setup& active, int32_t index, int32_t channel, const sim::map::CellPoint& pos) {
    const auto playback = match_playback(active);
    return audio::sound::audio_play_positional(
        playback.game,
        playback.settings,
        playback.gate,
        playback.state,
        {pos.x, pos.y, pos.z},
        index,
        channel,
        playback.view,
        playback.plots,
        playback.sight,
        playback.los,
        playback.hooks
    );
}

/// Plays a named cue at the point where the passenger enters or leaves.
void play_transfer(void* owner, const char* name, int32_t priority, const sim::map::CellPoint& at) {
    const auto playback = match_playback(match(owner));
    (void)audio::sound::play_named_at(
        playback.game,
        playback.settings,
        playback.gate,
        playback.state,
        {at.x, at.y, at.z},
        name,
        priority,
        playback.view,
        playback.plots,
        playback.sight,
        playback.los,
        playback.hooks
    );
}

/// The indexed string belongs to the calling unit's current program.
int32_t play_unit_script_sound(void* owner, uint32_t index, int32_t flags) {
    const auto& sound = *static_cast<Setup::ScriptSound*>(owner);
    auto& state = *sound.match;
    const auto* def = unit_definition(&state, *sound.unit);
    if (!def || !def->script || def->script > state.scripts.images.size())
        records::not_implemented("unit sound program");
    const auto& names = state.scripts.images[def->script - 1].strings;
    if (index >= names.size())
        records::not_implemented("unit sound name");
    return audio::sound::audio_play_positional_sound(
        match_playback(state),
        sound.unit,
        names[index].c_str(),
        static_cast<uint32_t>(flags),
        state.hot,
        state.sound_device->mixer,
        {&state, unit_in_sight}
    );
}

/// Resolve class choices on demand, including their registry slot when muted.
data::defs_sounds::MatchSounds match_sounds(Setup& active) {
    return {
        .game = active.game,
        .defer_sounds = true,
        // The slot keeps its sample for the match, even if the player raises volume later.
        .disabled = !active.sound_device->mixer.device_open,
        .context = active.sound_device,
        .load = [](void* context, const char* name) {
            return static_cast<GameSound*>(context)->load(name);
        }
    };
}

/// Registers a name on first use and returns its match index.
int32_t register_match_sound(void* owner, const char* file) {
    return static_cast<int32_t>(
        data::defs_sounds::register_sound_file(match_sounds(match(owner)), file)
    );
}

/// Send a complete packed simulation notice through the match's active delivery mode.
template <class Record>
void broadcast_notice(void* owner, uint32_t from, const Record& record) {
    const auto bytes = std::bit_cast<std::array<uint8_t, sizeof(record)>>(record);
    records::net_broadcast_record(match(owner).delivery, from, bytes);
}

/// Selects from the same class pools for centred cues and impacts on the map.
void play_category(
    Setup& state,
    int32_t category,
    const char* name,
    int32_t mode,
    int32_t volume,
    const sim::map::CellPoint* position
) {
    struct Request {
        Setup& state;
        const sim::map::CellPoint* position;
    } request{state, position};

    audio::sound::SoundHooks sound{};
    sound.context = &request;
    sound.register_file = [](void* context, const char* file) {
        return static_cast<uint32_t>(
            register_match_sound(&static_cast<Request*>(context)->state, file)
        );
    };
    sound.world = [](
                      void* context, uint32_t index, int32_t priority, uint8_t repeat, int32_t level
                  ) {
        auto& current = *static_cast<Request*>(context);
        if (current.position)
            return play_at(current.state, static_cast<int32_t>(index), priority, *current.position);
        return audio::sound::audio_play_world_sound(
            match_playback(current.state), static_cast<int32_t>(index), priority, repeat, level
        );
    };
    audio::sound::audio_play_weighted_category_sound(
        state.sounds, category, name, mode, volume, state.runtime_seed, state.sound_weights, sound
    );
}

/// Plays a map or order cue at centre pan.
void play_map_sound(void* owner, int32_t category, const char* name, int32_t mode, int32_t volume) {
    play_category(match(owner), category, name, mode, volume, nullptr);
}

/// Damage and regular updates share the same animation pool and match services.
void bind_feature_events(Setup& state) {
    auto* owner = &state;
    auto& events = state.feature_events;
    events.context = owner;
    events.session_kind = [](void* context, oa_ref32 ref) {
        return static_cast<uint32_t>(match(context).hooks.session_kind(context, ref));
    };
    events.info = [](void* context, oa_ref32 ref) -> const KingdomsPlayerInfo* {
        return player_info(context, ref);
    };
    events.player = [](void* context, oa_ref32 ref) -> const KingdomsPlayer* {
        if (!ref || ref > OA_KINGDOMS_PLAYER_RECORD_COUNT)
            return nullptr;
        return &match(context).game.players[ref - 1];
    };
    events.sequence = [](void* context, oa_ref32 ref) -> const formats::gaf::Sequence* {
        return match(context).animations.sequence(ref);
    };
    events.broadcast = broadcast_notice<sim::features::FeatureEvent>;
    state.shot_env.feature_events = &events;
    state.shot_env.effects.scatter_wide = sim::features::net_send_area_tile_damage;
}

/// Uses the current view and definition storage, which can change during terrain loading.
void tick_map_features(void* owner) {
    auto& state = match(owner);
    sim::features::FeatureUpdate update{state.feature_events, state.features.definitions};
    update.context = owner;
    update.model = [](void* context, oa_ref32 link) {
        auto& slot = match(context).models.at(link - 1).state;
        if (!slot)
            records::not_implemented("feature model");
        auto& object = slot->object;
        return sim::features::FeatureModelState{
            &object, &slot->piece(object.root_piece), slot->pieces, object.build_emitter
        };
    };
    update.advance = [](void* context, oa_ref32 emitter) {
        const auto& walk = match(context).walk;
        walk.step_emitter(walk.context, emitter);
    };
    update.create_effect = [](void* context, uint32_t capacity) -> oa_ref32 {
        auto& rings = match(context).feature_smoke;
        if (capacity != ModelSmoke::capacity)
            records::not_implemented("feature smoke capacity");
        const auto slot =
            std::find_if(rings.begin(), rings.end(), [](const auto& ring) { return !ring; });
        if (slot == rings.end())
            records::not_implemented("feature smoke storage");
        const auto link = static_cast<oa_ref32>(
            feature_smoke_base + 1 + static_cast<size_t>(slot - rings.begin())
        );
        slot->emplace(link);
        return link;
    };
    update.smoke = spawn_attached_smoke<sim::map::CellPoint, int32_t, int32_t>;
    auto& scan = update.scan;
    scan.settings = &state.rules;
    scan.los_bytes = state.los.at(state.game.periodic_seat);
    scan.sight_grid = state.sight_words;
    scan.random_state = &state.runtime_seed;
    scan.context = owner;
    scan.voices = [](void* context, oa_ref32) {
        return audio::sound::audio_available_voices(match(context).sound_device->mixer);
    };
    scan.play = play_map_sound;
    sim::features::net_tick_map_features(update);
}

/// Resolves the current motion after the placement code has attached it.
sim::script::values::ValueWorld script_values(void* owner, KingdomsUnit& unit) {
    auto& setup = match(owner);
    const auto& env = setup.env;
    sim::script::values::ValueWorld world{};
    world.grid = env.map;
    world.health_context = setup.walk.context;
    world.veteran_level = setup.walk.veteran_level;
    world.plot_count = env.plots.size();
    world.footprint = env.footprint;
    if (env.activity)
        world.orders = *env.activity;
    if (env.def_count > 0 && unit.def < static_cast<oa_ref32>(env.def_count))
        world.links.definition = env.defs + unit.def;
    if (unit.seat_byte < OA_KINGDOMS_PLAYER_RECORD_COUNT)
        world.links.seat = &setup.game.players[unit.seat_byte];
    if (unit.motion) {
        if (!env.motion.blocks || unit.motion > static_cast<oa_ref32>(env.motion.capacity))
            records::not_implemented("unit motion");
        world.links.motion = env.motion.blocks + unit.motion - 1;
    }
    return world;
}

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
) {
    namespace us = oa::sim::unit_script;
    if (callback || count < 0 || count > 4)
        records::not_implemented("indexed unit script call");
    auto script = match(owner).walk_state.unit_script(ref);
    const auto status = us::unit_script_call_index(
        script,
        index,
        {{a, b, c, d}, static_cast<uint32_t>(count)},
        immediate ? us::ScriptRun::immediate : us::ScriptRun::deferred
    );
    if (status == us::ScriptCallStatus::fault)
        records::not_implemented("unit script fault");
}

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
) {
    namespace vm = oa::sim::script_vm;
    namespace us = oa::sim::unit_script;
    auto& setup = match(owner);
    if (!ref || ref > setup.machines.size() || callback || count < 0 || count > 4)
        records::not_implemented("named unit script call");
    auto script = setup.walk_state.unit_script(ref);
    const auto names = setup.walk_state.names(setup.slots[ref - 1]);
    const auto status = us::unit_script_call_name(
        script,
        name,
        names,
        vm::find_script,
        {{a, b, c, d}, static_cast<uint32_t>(count)},
        us::CallForm::arguments,
        immediate ? us::ScriptRun::immediate : us::ScriptRun::deferred
    );
    return status == us::ScriptCallStatus::started;
}

/// All three sight operations act on the same HUD widget.
ui::hud::Radar& battle_radar(Setup& setup, tick::EffectSlot& blink) {
    if (!setup.battle_map || &setup.battle_map->blink != &blink)
        records::not_implemented("battle map");
    return *setup.battle_map;
}

/// Loads the viewing side's installed panels at startup and when changing seats.
std::string load_battle_panels(Setup& setup) {
    const auto& game = setup.game;
    const auto& viewer = game.players[game.periodic_seat];
    const auto side = player_info(&setup, viewer.player_info)->side;
    if (side >= game.side_count)
        return "Missing battle panel side.";
    const auto stem = std::string(game.sides[side].nameprefix) + "ingame";
    formats::gui::Widget root{};
    if (auto problem = read_panel(setup.artwork, stem.c_str(), root); !problem.empty())
        return problem;
    if (!same_name(root.name.text, "InGameDesktop"))
        return "Could not read the desktop in " + stem + ".";
    root.width = setup.window_width;
    root.height = setup.window_height;
    setup.faction_screen = stem;
    setup.panel_layout = std::make_unique<MenuInput>(root);
    setup.panel_layout->align_battle(root);
    setup.panel_root = std::move(root);
    setup.build_buttons.reset();
    setup.build_owner = 0;
    return {};
}

/// Move the snapshot camera before the final radar and playfield walks.
/// A replay can inspect another seat without issuing any orders for it.
void focus_snapshot(Setup& active) {
    if (active.focused || !active.picture || !active.picture->view_unit ||
        active.sampled != active.snapshot_tick)
        return;
    const auto slot = *active.picture->view_unit;
    if (slot >= active.slots.size())
        return;
    const auto& unit = active.slots[slot];
    if (!(unit.flags & OA_KINGDOMS_UNIT_ALIVE) || unit.slot_index != slot)
        return;
    ui::console::CommandLine line{};
    const auto command = "View " + std::to_string(unit.seat_byte);
    ui::console::console_tokenize_line(line, command.c_str());
    const auto previous = active.game.periodic_seat;
    ui::console::console_set_view_seat(active.commands.state, line);
    if (active.game.periodic_seat != previous) {
        if (auto problem = load_battle_panels(active); !problem.empty())
            throw std::runtime_error(problem);
    }
    if (active.battle_map) {
        auto& blink = active.battle_map->blink;
        blink.mark = 1;
        active.sight.arm_object(&active, blink);
    }
    present::view::render_center_view_on_point(
        active.game, {unit.pos_x, unit.pos_y, unit.pos_z}, 0, active.view_radar
    );
    *active.report << "Viewing seat " << +active.game.periodic_seat << ", slot " << slot
                   << ", build remaining " << unit.build_remaining << ".\n";
    active.focused = true;
}

/// Shares the pool's plot records with the HUD and the order picker.
void plot_radar(void* owner, tick::EffectSlot& blink) {
    auto& active = match(owner);
    focus_snapshot(active);
    const auto& flying = active.shots;
    if (flying.count < 0 || flying.count > flying.capacity)
        records::not_implemented("active radar shots");
    const ui::hud::RadarContacts contacts{
        std::span{active.slots}.first(static_cast<std::size_t>(active.env.unit_count)),
        active.definitions,
        active.info,
        std::span{flying.shots}.first(static_cast<std::size_t>(flying.count)),
        active.weapons,
        active.radar,
        active.sight.buffers,
        active.rules,
        active.radar_device.reveal
    };
    ui::hud::match_plot_visible_units(
        active.game, battle_radar(active, blink), contacts, active.radar_images.markers()
    );
}

/// Resolves the renderer reference published by the active holder.
present::core::SoftwareBackend& display_backend(Setup& state, oa_ref32 device) {
    if (!state.software || !device || device != state.software->holder.backend)
        records::not_implemented("battle renderer");
    return state.software->backend;
}

present::core::PictureHooks point_picture_hooks(Setup& state, uint32_t& drawn) {
    state.points_drawn = &drawn;
    auto pictures = model_picture_hooks(&state);
    // The software device draws points directly, without a texture stage.
    pictures.state = [](void* owner, int32_t, int32_t) {
        auto& active = match(owner);
        (void)display_backend(active, active.software->holder.backend);
    };
    pictures.fan =
        [](void* owner, int32_t primitive, std::span<const present::core::MarkerVertex> vertices) {
            auto& active = match(owner);
            display_backend(active, active.software->holder.backend)
                .draw_batch(primitive, vertices, static_cast<int32_t>(vertices.size()));
            *active.points_drawn += static_cast<uint32_t>(vertices.size());
        };
    return pictures;
}

/// Device operations that upload one indexed ground section.
present::terrain::TerrainHooks ground_texture_hooks(Setup& state) {
    return {
        .context = &state,
        .state =
            [](void* context, oa_ref32 device, int32_t selector, int32_t value) {
                software_render_property(
                    display_backend(*static_cast<Setup*>(context), device).record, selector, value
                );
            },
        .upload =
            [](void* context,
               oa_ref32 device,
               int32_t format,
               int32_t width,
               int32_t height,
               std::span<const uint8_t> indices,
               uint32_t flags,
               oa_ref32 palette) {
                auto& owner = *static_cast<Setup*>(context);
                auto& backend = display_backend(owner, device);
                const auto& access = backend.hooks.pixels;
                if (!palette || palette != owner.terrain.tile_set.palette || !owner.ground.set.ramp)
                    records::not_implemented("ground texture palette");
                const auto source = access.refer(access.context, indices.data());
                const auto colours = access.refer(access.context, owner.ground.set.ramp);
                return backend.track_create(
                    format, width, height, source, static_cast<int32_t>(flags), colours
                );
            }
    };
}

/// One graphic section of a ground picture, in section coordinates.
struct SectionKey {
    uint32_t name{};
    uint16_t row{};
    uint16_t column{};

    friend bool operator==(SectionKey left, SectionKey right) {
        return left.name == right.name && left.row == right.row && left.column == right.column;
    }

    friend bool operator<(SectionKey left, SectionKey right) {
        if (left.name != right.name)
            return left.name < right.name;
        if (left.row != right.row)
            return left.row < right.row;
        return left.column < right.column;
    }
};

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
) {
    auto& active = match(owner);
    // The tile field of a terrain texel is a zero-based 16-bit index.
    constexpr std::size_t section_capacity = std::size_t{1} << 16;
    constexpr oa_ref32 section_base = 1;
    constexpr int squares_per_section = static_cast<int>(
        present::terrain::section_pixels / present::terrain_cache::graphic_unit_pixels
    );
    static_assert(squares_per_section == 8);
    static_assert(present::terrain_cache::graphic_units_per_section == 64);
    const auto cap = present::terrain_cache::slots_for(std::numeric_limits<uint32_t>::max());
    const bool whole_map = present::terrain_cache::whole_map_upload_for_test();
    std::vector<SectionKey> keys;
    keys.reserve(cells.size());
    for (const auto& cell : cells) {
        keys.push_back(
            {cell.texture_name,
             static_cast<uint16_t>(cell.row / squares_per_section),
             static_cast<uint16_t>(cell.column / squares_per_section)}
        );
    }
    std::sort(keys.begin(), keys.end());
    keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
    const auto asked =
        static_cast<uint64_t>(keys.size()) * present::terrain_cache::graphic_units_per_section;
    active.ground_unit_budget = cap;
    if (whole_map || asked <= cap) {
        active.sections.resize(section_capacity);
        present::core::ImageBuffers pictures;
        present::terrain::render_load_terrain_section(
            active.game,
            load,
            active.selected,
            {cells, tiles, active.sections, section_base, texels},
            *active.catalogue.files,
            pictures,
            active.terrain_hooks.pictures,
            active.radar_images.setup().draw,
            ground_texture_hooks(active)
        );
        active.sections.resize(static_cast<std::size_t>(tiles.count));
        active.ground_on_demand = false;
        active.ground_units_live = static_cast<uint32_t>(active.sections.size()) *
                                   present::terrain_cache::graphic_units_per_section;
        if (whole_map)
            active.ground_unit_budget = active.ground_units_live;
        return;
    }
    if (keys.size() > section_capacity)
        records::not_implemented("terrain sections");
    const char* kingdom = scenario::mission_files::map_get_mission_name(active.selected);
    if (!kingdom)
        records::not_implemented("kingdom palette");
    const auto colours_file =
        active.catalogue.files->read_if_present(std::string("palettes/") + kingdom + ".pcx");
    if (!colours_file)
        records::not_implemented("kingdom palette");
    const auto colours = present::terrain::ground_palette(colours_file->bytes);
    if (!colours)
        records::not_implemented("kingdom palette");
    active.indexed_ground = *colours;
    active.sections.resize(keys.size());
    active.section_used.assign(keys.size(), 0);
    for (std::size_t i = 0; i < keys.size(); ++i) {
        active.sections[i] = {
            keys[i].name,
            keys[i].row,
            keys[i].column,
            static_cast<uint16_t>(present::terrain::section_pixels),
            static_cast<uint16_t>(present::terrain::section_pixels),
            0
        };
    }
    tiles.sections = section_base;
    tiles.count = static_cast<int32_t>(keys.size());
    const auto placed = std::span<const KingdomsTerrainTile>(active.sections.data(), keys.size());
    for (std::size_t i = 0; i < cells.size(); ++i) {
        const auto texel = present::terrain::terrain_texel(placed, cells[i]);
        if (texel.tile >= placed.size() || placed[texel.tile].texture_name != cells[i].texture_name)
            records::not_implemented("terrain section");
        texels[i] = texel;
    }
    active.ground_on_demand = true;
    active.ground_units_live = 0;
}

/// Resolves the match from the current display.
void model_bounds(
    Setup& state,
    oa_ref32 root,
    sim::core::battle::AxisVector& low,
    sim::core::battle::AxisVector& high,
    int32_t recurse
) {
    namespace core = present::core;
    auto& model = state.geometry.models.at(root);
    const auto pieces = model.pieces();
    const auto node = std::bit_cast<core::PackedNode>(pieces.node(pieces.context, root));
    core::PictureAccess access{};
    access.context = &model;
    access.resolve = [](void* context, oa_ref32 ref) {
        auto& tree = *static_cast<present::model::LoadedGeometry*>(context);
        return &tree.bytes.at(ref - tree.root);
    };
    core::ModelPoint minimum{}, maximum{};
    core::render_accumulate_bounds(node, {}, minimum, maximum, recurse, access);
    low = {minimum.x, minimum.y, minimum.z};
    high = {maximum.x, maximum.y, maximum.z};
}

Setup& display_match(void* context) {
    return match(static_cast<MatchSoftware*>(context)->owner);
}

/// One map pixel. The two axes travel together so a call cannot exchange them.
struct MapPixel {
    int32_t x{};
    int32_t z{};
};

/// Height byte at a map pixel, or zero off the map.
static int battle_height(const Setup& state, MapPixel pixel) {
    return present::live::height_at_pixel(
        [&](present::live::Cell cell) {
            return sim::map::map_plot_cell(state.game, state.env.plots, cell.x, cell.z);
        },
        pixel.x,
        pixel.z
    );
}

/// Lists units the turned camera can still see outside the classic window.
/// The classic list is left in place when the camera is not turned.
/// @return true when the hot list was replaced and must be restored
static bool widen_turned_list(Setup& active, ui::hud::BattleView& view) {
    if (active.picture == nullptr || !present::live::camera_turned(active.picture->live_camera))
        return false;
    const auto& box = active.play_area;
    const int width = present::live::edge_span(box.x1, box.x2);
    const int height = present::live::edge_span(box.y1, box.y2);
    if (width <= 0 || height <= 0)
        return false;
    constexpr float height_cell = 16.F;
    const auto height_at = [&](int32_t pixel_x, int32_t pixel_z) {
        return oa::app::structure_ground::painted_row_height(
            static_cast<float>(pixel_x),
            static_cast<float>(pixel_z),
            height_cell,
            [&](float x, float z) {
                return static_cast<float>(battle_height(
                    active, MapPixel{static_cast<int32_t>(x), static_cast<int32_t>(z)}
                ));
            }
        );
    };
    oa::app::renderer_live_camera::Matrix matrix{};
    if (!present::live::battle_view_matrix(
            active.picture->live_camera,
            active.game.view_x,
            active.game.view_y,
            width,
            height,
            height_at,
            matrix
        ))
        return false;
    constexpr float tall_margin = 256.F;
    oa::app::renderer_live_camera::TerrainBounds bounds{};
    if (!oa::app::renderer_live_camera::visible_terrain_bounds(
            matrix, static_cast<float>(width), static_cast<float>(height), tall_margin, bounds
        ))
        return false;
    constexpr int32_t force_top = 96;
    constexpr int32_t cell = 16;
    constexpr int32_t row_margin = 32 * cell;
    const auto side = [](float near_edge, float far_edge, float span, int32_t forced) {
        constexpr int32_t cap = 1024;
        const int32_t before = std::max(forced, static_cast<int32_t>(std::floor(0.F - near_edge)));
        const int32_t after =
            std::max(int32_t{0}, static_cast<int32_t>(std::ceil(far_edge - span)));
        return std::pair<int32_t, int32_t>{
            std::clamp(before, int32_t{0}, cap), std::clamp(after, int32_t{0}, cap)
        };
    };
    const auto [extra_left, extra_right] =
        side(bounds.min_x, bounds.max_x, static_cast<float>(width), 0);
    const auto [extra_top, extra_bottom] =
        side(bounds.min_y, bounds.max_y, static_cast<float>(height), force_top);
    present::view::render_list_playfield_units(
        active.game,
        active.rules,
        {box.x1 - extra_left, box.y1 - extra_top, box.x2 + extra_right, box.y2 + extra_bottom},
        active.slots,
        active.definitions,
        active.plots,
        active.sight.buffers,
        active.hot
    );
    const int32_t past = std::max(int32_t{0}, extra_top - row_margin);
    view.turned_rows = std::min(int32_t{64}, (past + cell - 1) / cell);
    return true;
}

/// Feature under a map cell, or none when the cell is off the map.
static uint16_t battle_feature(const Setup& state, present::live::Cell cell) {
    const auto* plot = sim::map::map_plot_cell(state.game, state.env.plots, cell.x, cell.z);
    if (present::live::absent(plot))
        return sim::map::feature_none;
    return sim::map::feature_index(state.game, *plot);
}

/// Projection and drawing share the definition's loaded model tree.
static int32_t cursor_hits(void* owner, KingdomsUnit* unit, const int32_t*) {
    auto& state = match(owner);
    present::view::ModelHooks models{};
    models.context = owner;
    models.definition = [](void* target, oa_ref32 ref) -> defs::LoadedUnit& {
        auto& active = match(target);
        auto& type = active.types.units.at(ref);
        type.def.model = active.definitions.at(ref).model;
        if (!type.def.model)
            records::not_implemented("visible model");
        return type;
    };
    models.bounds = [](void* target,
                       oa_ref32 root,
                       sim::core::battle::AxisVector& low,
                       sim::core::battle::AxisVector& high,
                       int32_t recurse) { model_bounds(match(target), root, low, high, recurse); };
    const present::core::PicturePoint cursor{state.game.mouse_x, state.game.mouse_y};
    const auto& camera =
        present::live::camera_or_classic(state.picture ? &state.picture->live_camera : nullptr);
    if (present::live::camera_turned(camera)) {
        auto& loaded = models.definition(owner, unit->def);
        sim::core::battle::AxisVector low{};
        sim::core::battle::AxisVector high{};
        // clang-format off
        models.bounds(
            owner, loaded.def.model, low, high, present::live::no_recurse);
        // clang-format on
        const auto* plot = sim::map::map_plot_cell_at_world(
            state.game,
            state.env.plots,
            {state.game.point_x, state.game.point_z, state.game.point_y}
        );
        const bool plotted = !present::live::absent(plot);
        const auto marks =
            present::live::marks_or_zero(plotted, plot ? plot->marks : present::live::empty_marks);
        const auto& area = state.play_area;
        if (present::live::footprint_hit_battle(
                camera,
                state.game.view_x,
                state.game.view_y,
                present::live::edge_span(area.x1, area.x2),
                present::live::edge_span(area.y1, area.y2),
                unit->pos_x,
                unit->pos_y,
                unit->pos_z,
                static_cast<int16_t>(unit->bank),
                static_cast<int16_t>(unit->heading),
                static_cast<int16_t>(unit->pitch),
                present::live::Corner{low.x, low.y, low.z},
                present::live::Corner{high.x, high.y, high.z},
                present::live::view_offset(state.game.mouse_x, area.x1),
                present::live::view_offset(state.game.mouse_y, area.y1),
                plotted,
                marks,
                static_cast<uint32_t>(unit->script_bits),
                [&](int32_t x, int32_t z) { return battle_height(state, MapPixel{x, z}); }
            ))
            return present::live::hit_yes;
        return present::live::hit_no;
    }
    return present::view::render_project_unit_quad(
        state.game, state.env.plots, *unit, cursor, models
    );
}

/// Provides the fitted, half-open bounds used for radar clicks and pointer picking.
sim::orders::CommandArea battle_radar_area(const ui::hud::RadarPanel& panel) {
    sim::orders::CommandArea area{};
    area.origin_x = panel.x;
    area.origin_y = panel.y;
    area.pad_x = panel.inset_x;
    area.pad_y = panel.inset_y;
    area.extent_x = panel.map_width;
    area.extent_y = panel.map_height;
    return area;
}

/// Returns the game's radar hit result for the command picker.
int32_t on_battle_radar(void*, const sim::orders::CursorObject& map, int32_t x, int32_t y) {
    return static_cast<int32_t>(
        sim::orders::command_rect_contains(battle_radar_area(map.blink.panel), x, y)
    );
}

/// Camera projection and focus for the current battle map.
sim::map::ViewShiftHooks battle_view(Setup& state) {
    sim::map::ViewShiftHooks hooks{};
    hooks.context = &state;
    hooks.effect = [](void* owner) -> void* {
        auto* widget = ui::hud::render_effect_singleton(match(owner).battle_map);
        if (!widget)
            records::not_implemented("battle map");
        return widget;
    };
    hooks.project = [](void*, void* effect, const KingdomsGame& game, int32_t& x, int32_t& y) {
        const auto& panel = static_cast<ui::hud::Radar*>(effect)->blink.panel;
        const auto point =
            ui::hud::render_project_widget_to_world(game, panel, {game.mouse_x, game.mouse_y});
        x = point.x;
        y = point.y;
    };
    hooks.place_view = [](void* owner, KingdomsGame& game, int32_t x, int32_t y, int32_t glide) {
        present::view::render_set_view_or_target(game, x, y, glide, match(owner).view_radar);
    };
    hooks.clear_focus = [](void*, KingdomsGame& game) {
        present::view::render_clear_view_focus(game);
    };
    return hooks;
}

/// Tracks the pointer while the map owns the button and releases any camera focus.
void pan_battle_radar(Setup& state) {
    sim::map::map_shift_saved_point_by_half_map(state.game, battle_view(state));
}

/// Samples terrain and features under the pointer on the playfield or radar.
void pick_battle_point(Setup& state) {
    auto& game = state.game;
    const auto& area = state.play_area;
    const auto& map = *state.battle_map;

    struct MapArea {
        const KingdomsGame& game;
        const ui::hud::Radar& map;
        sim::orders::CommandArea bounds;
    } radar{game, map, battle_radar_area(map.blink.panel)};

    present::view::RadarHooks picking{};
    picking.context = &radar;
    picking.radar = [](void* context, uint8_t& expanded) -> const sim::orders::CommandArea& {
        const auto& geometry = *static_cast<MapArea*>(context);
        expanded = geometry.map.expanded;
        return geometry.bounds;
    };
    picking.project =
        [](void* context, const sim::orders::CommandArea&, present::core::PicturePoint point) {
            const auto& geometry = *static_cast<MapArea*>(context);
            return ui::hud::render_project_widget_to_world(
                geometry.game, geometry.map.blink.panel, point
            );
        };
    sim::map::CellIndex cell{};
    uint16_t hover_feature = game.hover_feature;
    uint32_t command_flags = game.command_flags;
    const auto& camera =
        present::live::camera_or_classic(state.picture ? &state.picture->live_camera : nullptr);
    if (present::live::pick_turned(
            camera,
            present::live::PickWrite{
                .point_x = &game.point_x,
                .point_y = &game.point_y,
                .point_z = &game.point_z,
                .cell_x = &cell.x,
                .cell_z = &cell.z,
                .hover_feature = &hover_feature,
                .command_flags = &command_flags,
                .mouse_x = game.mouse_x,
                .mouse_y = game.mouse_y,
                .view_x = game.view_x,
                .view_y = game.view_y,
                .play_x1 = area.x1,
                .play_y1 = area.y1,
                .play_x2 = area.x2,
                .play_y2 = area.y2,
                .inside = present::live::inside_span(
                    game.mouse_x, game.mouse_y, area.x1, area.y1, area.x2, area.y2
                ),
                .radar = present::live::either(
                    map.expanded,
                    present::live::flag_set(
                        // clang-format off
                        on_battle_radar(
                            nullptr, map, game.mouse_x, game.mouse_y)
                        // clang-format on
                    )
                ),
            },
            [&](int32_t x, int32_t z) { return battle_height(state, MapPixel{x, z}); },
            [&](present::live::Cell picked) { return battle_feature(state, picked); }
        )) {
        game.hover_feature = hover_feature;
        game.command_flags = command_flags;
        return;
    }
    present::view::render_pick_hovered_feature(
        game,
        {area.x1, area.y1, area.x2, area.y2},
        state.env.plots,
        {game.mouse_x, game.mouse_y},
        cell,
        picking
    );
}

/// Samples both terrain and visible units for a held snapshot gesture.
void pick_battle_pointer(Setup& state) {
    pick_battle_point(state);
    auto& game = state.game;
    const auto& area = state.play_area;
    namespace orders = sim::orders;
    auto tables = state.battle.tables;
    const orders::CommandRect rect{area.x1, area.y1, area.x2, area.y2};
    tables.command_rect = &rect;
    orders::IssueOrderHooks hooks{};
    hooks.context = &state;
    hooks.cursor_object = [](void* owner) -> const orders::CursorObject* {
        return match(owner).battle_map.get();
    };
    hooks.inside_command_rect = on_battle_radar;
    hooks.cursor_hits_unit = cursor_hits;
    game.hover_unit = orders::unit_under_cursor(game, tables, hooks);
}

/// Feed both corners through the command picker, including the terrain height at each pixel.
void pick_selection_drag(Setup& active, uint32_t sample) {
    auto& game = active.game;
    ui::hud::Desktop desktop{game, active.slots, active.hot, active.definitions};
    const auto pick = [&](const auto& mouse, uint32_t message) {
        game.mouse_x = mouse.first;
        game.mouse_y = mouse.second;
        game.mouse_msg = message;
        game.mouse_keys = 1;
        pick_battle_pointer(active);
        ui::hud::update_playfield_drag(desktop, sample, false);
    };
    constexpr uint32_t left_down = 0x201, motion = 0x200;
    pick(*active.picture->drag_start, left_down);
    pick(*active.picture->pointer, motion);
}

/// Draw operations for a unit and its attached pictures. A second presentation
/// consumes the captured commands without touching these simulation owners.
struct MatchPainter : present::model::IndexedLayers {
    Setup& active;
    const uint16_t* ramp{};

    /// Keep the original ordered picture for reset. A live view also needs the
    /// posed faces while this unit still owns its cache and side tables.
    void quad(KingdomsModelLayer& layer, present::core::PicturePoint at, uint8_t alpha) const {
        auto& display = *active.software;
        const auto first = display.world.size();
        IndexedLayers::quad(layer, at, alpha);
        if (!display.recording || !active.picture || !active.picture->presenter.turned)
            return;
        const auto& layers = scene.layers;
        const auto& object = layers.object;
        const bool cached = &layer == &object.first_surface;
        if ((!cached && &layer != &object.second_surface) || object.silhouette ||
            layers.unit.build_remaining != 0 || (layers.unit.pos_y >> 16) < layers.sea ||
            (layers.traits & OA_KINGDOMS_TRAIT_DIGGER))
            return;
        display.capture_layer(
            first,
            pose,
            at,
            layers.unit.pos_y >> 16,
            ramp,
            layers.lit(),
            cached,
            (layers.unit.flags & OA_KINGDOMS_UNIT_STRUCTURE) != 0,
            layers.unit.slot_index
        );
    }

    /// Rolls the redraw decision on the picture's own stream. How many models
    /// a frame draws follows the view and the frame rate, so these rolls leave
    /// the tick's stream where the simulation put it.
    int32_t random() const { return oa::base::rand15::rand15_step(&active.picture_seed); }

    /// Samples ground at the unit, independent of its current flight height.
    int32_t height(const KingdomsUnit& unit) const {
        return sim::map::map_ground_height(
            active.game, active.plots, {unit.pos_x, unit.pos_y, unit.pos_z}
        );
    }

    /// Draws a completed passenger before its carrier and a building passenger after.
    void carried(oa_ref32 link, bool building) const {
        auto& host = active.scene;
        const auto& unit = host.unit(host.context, link);
        if (!(unit.flags & present::model::hidden_attachment) &&
            (unit.build_remaining != 0) == building)
            present::model::render_draw_side_model(
                host, host.model(host.context, unit.script_machine).state
            );
    }

    /// Selects the front or back half of the construction particle list.
    void energy(oa_ref32 link, bool front) const {
        const auto paint =
            front ? effects::render_draw_energy_in_front : effects::render_draw_energy_behind;
        paint(active.build_slots.at(link - 1).emitter, active.energy, active.game, draw);
    }

    /// Draws an attached picture through the same animation store as world effects.
    void animation(
        const KingdomsFeatureCursor& cursor,
        present::core::PicturePoint at,
        uint8_t shadow = 0,
        int32_t fade = 0,
        uint32_t opacity = 0
    ) const {
        auto& pictures = active.world_effects.pictures;
        const auto* frame = present::core::render_frame_pointer(
            cursor, active.animations.sequence(cursor.sequence)
        );
        pictures.draw(pictures.context, frame, at.x, at.y, shadow, fade, opacity);
    }

    /// Advances a moving unit's alternate shadow unless the game is paused.
    void alternate(present::core::PicturePoint at) const {
        const auto& unit = scene.layers.unit;
        auto& cursor = pose.state.object.alternate_shadow;
        if (unit.motion && !(active.game.pause_bit & 1)) {
            const auto& motion = active.motions.at(unit.motion - 1);
            if ((motion.speed >> 16) || motion.turn)
                (void)present::core::render_step_frame(
                    cursor, active.animations.sequence(cursor.sequence)
                );
        }
        if (unit.build_remaining < 0.5f) {
            const bool fade = unit.build_remaining > 0;
            state(active.software->holder.backend, 8);
            animation(
                cursor,
                at,
                !fade,
                fade,
                fade ? present::model::overlay::alpha((0.5 - unit.build_remaining) * 255) : 255
            );
        }
    }

    /// Dispatches an attached smoke, spray or flame emitter.
    void emitter(oa_ref32 link) const { draw_attached(active, link); }

    static void draw_attached(Setup& active, oa_ref32 link) {
        if (link > spray_base) {
            auto& spray = model_spray(active, link);
            const auto& box = active.play_area;
            effects::render_draw_spray_particles(
                spray.emitter.list,
                spray.store.drops,
                active.spray_points,
                active.game,
                {box.x1, box.y1, box.x2, box.y2},
                point_picture_hooks(active, active.drops_drawn)
            );
            return;
        }
        if (link <= fire_base)
            records::not_implemented("unit particle emitter draw");
        if (link > smoke_base) {
            const auto& smoke = attached_smoke(active, link);
            const auto& chain = smoke.storage.slot.emitter;

            // The emitter links are one-based slots. The legacy smoke draw normally
            // resolves byte offsets, so expose its packed view through a slot lookup.
            struct SmokeView {
                const ModelSmoke& smoke;
                effects::SmokeNode current{};
            } view{smoke};

            effects::EffectRecords<const effects::SmokeNode> nodes{};
            nodes.context = &view;
            nodes.resolve = [](void* record_view, oa_ref32 slot) -> const effects::SmokeNode& {
                auto& source = *static_cast<SmokeView*>(record_view);
                const auto& item = source.smoke.nodes.at(slot - 1);
                source.current = {
                    item.next, item.previous, std::bit_cast<effects::SmokeSprite>(item.particle)
                };
                return source.current;
            };
            effects::EffectDrawHooks smoke_draw{};
            smoke_draw.context = &active;
            smoke_draw.smoke = [](void* session, const effects::SmokeSprite& puff) {
                auto& state = match(session);
                const auto& box = state.play_area;
                effects::render_draw_smoke_sprite(
                    state.game,
                    {box.x1, box.y1, box.x2, box.y2},
                    std::bit_cast<effects::SmokePuff>(puff),
                    state.world_effects.pictures
                );
            };
            smoke_draw.device = active.software->drawing();
            effects::render_draw_effect_list(
                {chain.calls, chain.allocator, chain.sentinel, chain.count}, nodes, smoke_draw
            );
            return;
        }
        const auto& list = model_fire(active, link).emitter;
        const auto& box = active.play_area;
        const auto& hooks = active.battle.hooks;
        const effects::ParticleView camera{
            active.game, {box.x1, box.y1, box.x2, box.y2}, active.world_effects.pictures
        };
        const effects::ParticleDrawHooks device{
            hooks.context, hooks.holder, hooks.acquire, hooks.release
        };
        effects::render_draw_sprite_list(list, active.fire_store.nodes, camera, device);
    }
};

/// Loads a side's tables once, retaining the indexed textures and display palette.
MatchPalette& model_palette(Setup& active, size_t index) {
    auto& colours = active.model_colours.at(index);
    if (!colours.set.ramp) {
        const auto& files = *active.catalogue.files;
        const auto& names = active.sides.assets[index];
        const auto palette_stem = [](const char* path) {
            return oa::platform::path_to_utf8(oa::platform::path_from_utf8(path).stem());
        };
        const auto name = palette_stem(names.palette);
        const auto* stem = name.c_str();
        if (!colours.open(files, stem, active.game.sides[index].palette))
            records::not_implemented("model side palette");
        colours.open_table(
            files, stem, ".shd", &palettes::TableFiles::shade, &palettes::TableSet::shade
        );
        colours.open_table(
            files, stem, ".blu", &palettes::TableFiles::blue, &palettes::TableSet::blue
        );
        colours.open_table(
            files, stem, ".alp", &palettes::TableFiles::alpha, &palettes::TableSet::alpha
        );
        if (names.build_palette[0])
            active.build_colours.at(index).open(
                files,
                palette_stem(names.build_palette).c_str(),
                active.game.sides[index].build_palette
            );
    }
    return colours;
}

/// Looks up one frame in the match's bound model textures.
present::core::Picture model_texture(void* context, oa_ref32 slot, uint16_t frame) {
    auto& active = match(context);
    const auto& sequence = *active.geometry.textures.at(slot - 1);
    const auto& cel = sequence.frames.at(frame);
    if (!cel.layers.empty() || cel.pixels.size() != size_t(cel.width) * cel.height)
        records::not_implemented("indexed model texture");
    auto image = frame_header(cel);
    const auto pixels = active.radar_images.access();
    image.data = pixels.refer(pixels.context, cel.pixels.data());
    return image;
}

/// Projectiles share the model texture catalogue and indexed polygon rasterizer.
struct ShotPaint {
    Setup& state;
    std::vector<present::core::DepthVertex> points{};
    std::array<present::core::PolygonSpanRow, 256> rows{};
    present::core::PictureAccess access{};
    uint16_t frame{};

    void face(
        const present::core::PictureSurface& surface,
        std::span<const present::core::PicturePoint> outline,
        oa_ref32 texture,
        uint8_t colour
    ) {
        namespace core = present::core;
        core::Picture image{};
        image.data = surface.pixels;
        image.width = static_cast<uint16_t>(surface.width);
        image.height = static_cast<uint16_t>(surface.height);
        points.clear();
        for (const auto& vertex : outline)
            points.push_back({vertex.x, vertex.y, 0});
        const core::FaceTarget target{image, access, rows, {}, 0, false, false};
        if (texture) {
            const auto material = model_texture(&state, texture, frame);
            core::ui_hud_build_overlay_span(target, material, points, {}, 0);
            frame = 0;
        } else
            core::ui_hud_project_overlay_span(target, points, colour);
    }
};

void draw_shot_model(
    void* owner,
    const sim::map::CellPoint& point,
    oa_ref32 root,
    std::span<const std::byte, 8> orientation,
    uint32_t palette_member
) {
    namespace core = present::core;
    auto& state = match(owner);
    auto& software = *state.software;
    const auto side = palette_member - offsetof(KingdomsSide, palette) - 1;
    auto& colours = model_palette(state, side);
    ShotPaint paint{state};
    paint.access = state.radar_images.access();
    const auto& access = paint.access;
    const auto palette = access.refer(access.context, colours.set.ramp);
    // Recorded pictures borrow their textures until the last camera has consumed them.
    const auto index = software.recording ? state.next_layer++ : 0u;
    if (index == state.shot_layers.size()) {
        auto& layer = *state.shot_layers.emplace_back(std::make_unique<ShotLayer>());
        auto& surface = layer.picture.surface;
        surface.flags = core::picture_surface_in_memory;
        surface.pixels = access.refer(access.context, layer.bytes.data());
        layer.picture.texture = software.backend.bind_surface(6, 256, 256, surface.pixels, palette);
    }
    auto& picture = state.shot_layers.at(index)->picture;
    present::model::ShotDisplay display{};
    display.draw = software.drawing();
    display.context = &paint;
    display.clear = [](void* context, core::PictureSurface& surface, uint8_t key) {
        auto& painter = *static_cast<ShotPaint*>(context);
        painter.state.software->backend.set_color8(key);
        (void)core::render_fill_surface(painter.access, surface, key);
    };
    display.current = [](void* context, const KingdomsFeatureCursor& cursor) {
        auto& painter = *static_cast<ShotPaint*>(context);
        const auto& sequence = *painter.state.geometry.textures.at(cursor.sequence - 1);
        const auto* frame = core::render_frame_pointer(cursor, &sequence);
        painter.frame = static_cast<uint16_t>(frame - sequence.frames.data());
        return cursor.sequence;
    };
    display.solid = [](void* context,
                       const core::PictureSurface& surface,
                       std::span<const core::PicturePoint> outline,
                       uint8_t colour) {
        static_cast<ShotPaint*>(context)->face(surface, outline, 0, colour);
    };
    display.textured = [](void* context,
                          const core::PictureSurface& surface,
                          std::span<const core::PicturePoint> outline,
                          oa_ref32 texture) {
        static_cast<ShotPaint*>(context)->face(surface, outline, texture, 0);
    };
    display.palette = [](void* context, oa_ref32 handle, oa_ref32 ramp) {
        auto& device = *static_cast<ShotPaint*>(context)->state.software;
        device.backend.set_surface_palette(device.texture(handle), ramp);
    };
    display.changed = [](void* context, oa_ref32 handle) {
        auto& device = *static_cast<ShotPaint*>(context)->state.software;
        device.backend.track_bytes(device.texture(handle));
    };
    sim::core::battle::AxisAngles angles{};
    std::memcpy(&angles, orientation.data(), sizeof(angles));
    const auto start = software.world.size();
    const auto old_key = software.record.index_key;
    present::model::render_project_shot(
        state.game, point, state.geometry.models.at(root), angles, palette, picture, display
    );
    software.backend.set_color8(old_key);
    const auto at = present::view::project_world_point(state.game, point);
    software.anchor_picture(start, at.y, point.y >> 16);
}

/// Detached models live in the effect cache. Their picture owners follow the
/// fixed model slots, in the same byte order as the flying blocks.
constexpr oa_ref32 flying_picture_base = 1 + Setup::model_count * sizeof(KingdomsModelObject);

/// The flying pieces' pool starts at reference 1. A flying piece's model names the pool's
/// preview unit as its owner, and its model reference lies in the pool's cache, which follows
/// the pool. Every live unit, the building under the pointer and every live model stay below
/// both, so a unit or model is never taken for a flying piece.
constexpr oa_ref32 effect_pool_base = 1;
static_assert(slot_count + 1 < effect_pool_base + offsetof(effects::EffectPool, preview));
static_assert(Setup::model_count < effect_pool_base + sizeof(effects::EffectPool));

/// Draws one model into the active command stream at its current world anchor.
void draw_match_model(void* context, present::model::ModelView view) {
    namespace model = present::model;
    auto& active = match(context);
    auto& game = active.game;
    auto& object = view.object;
    const auto& feature = active.map_features.feature_unit;
    const bool placed = object.unit == game.feature_unit;
    const bool order_preview = object.unit == active.order_marks.preview_ref;
    const bool preview = object.unit == active.selection.ghost_slot || order_preview;
    const auto& storage = *active.world_effects.manager;
    const bool flying = object.unit == storage.pool_base + offsetof(effects::EffectPool, preview);
    const auto& unit = placed          ? feature.unit
                       : order_preview ? active.order_marks.preview
                       : preview       ? active.selection.ghost
                       : flying        ? storage.pool.preview
                                       : active.slots.at(object.unit - 1);
    // A preview carries a packed definition reference and its catalogue index.
    const auto& type =
        placed ? feature.definition : active.definitions.at(preview ? unit.type_index : unit.def);
    auto* live = flying ? nullptr : &match_model(context, unit.script_machine);
    auto& geometry = live ? *live->geometry : active.geometry.models.at(type.model);
    const auto owner_link = live ? live->state->cache_owner
                                 : flying_picture_base + (unit.script_machine - storage.cache_base);
    const auto& side = active.scene.side(context, object.palette_slot);
    auto& colours = &side == &active.feature_colours
                        ? active.scenery_colours
                        : model_palette(active, static_cast<size_t>(&side - game.sides));
    const auto& options = active.visual;
    auto& software = *active.software;
    const auto pixels = active.radar_images.access();
    const auto at = present::view::project_world_point(game, {unit.pos_x, unit.pos_y, unit.pos_z});
    const uint8_t team =
        placed ? 0 : player_info(context, game.players[unit.seat_byte].player_info)->colour;
    model::ModelOverlay scene{
        {object, unit, type.trait_flags, side.palette, game.sea_level, options.shading != 0},
        at,
        game.view_y,
        type.special_flags,
        side.build_palette,
        game.sim_tick,
        options.unit_scale,
        options.shadow_scale,
        options.unit_redraw_pct,
        options.draw_shadows != 0,
        options.bilinear_filter != 0,
        options.scale_all != 0
    };
    model::ModelMesh mesh{
        view,
        geometry,
        pixels,
        type.trait_flags,
        team,
        static_cast<uint8_t>(active.texture_key),
        {},
        colours.tables.shade,
        context,
        model_texture,
        options.anti_alias && (unit.flags & OA_KINGDOMS_UNIT_STRUCTURE)
    };
    auto& cache = active.active_types.pictures;
    mesh.composite = &cache.picture;
    mesh.workspace = {cache.planes.get(), size_t(cache.picture.aux - cache.picture.data) * 2};
    mesh.alpha = colours.tables.alpha;
    present::core::PictureTiles tiles{};
    tiles.tile = active.model_tile;
    tiles.context = context;
    tiles.pixels = [](void* owner, oa_ref32 ref) -> std::span<const uint8_t> {
        auto& setup = match(owner);
        auto& memory = setup.active_types.pictures.memory;
        const auto access = setup.radar_images.access();
        auto* first = access.resolve(access.context, ref);
        return {first, memory.base + memory.capacity};
    };
    tiles.refresh = [](void* owner, oa_ref32, oa_ref32 handle) {
        auto& display = *match(owner).software;
        display.backend.track_bytes(display.texture(handle));
    };
    const auto blue =
        colours.tables.blue.empty() ? 0 : pixels.refer(pixels.context, colours.tables.blue.data());
    model::IndexedLayers indexed{
        scene, mesh, cache, software.drawing(), tiles, blue, owner_link, context
    };
    indexed.upload = [](void* owner, KingdomsModelLayer& layer, oa_ref32 palette, uint8_t packed) {
        auto& setup = match(owner);
        const auto access = setup.radar_images.access();
        const auto i = (palette >> 4) - 1;
        const auto& ramp = palette == setup.game.feature_palette    ? setup.scenery_colours.set
                           : palette == setup.game.sides[i].palette ? setup.model_colours.at(i).set
                                                                    : setup.build_colours.at(i).set;
        if (!ramp.ramp)
            records::not_implemented("model texture palette");
        setup.software->bind_model_layer(layer, access.refer(access.context, ramp.ramp), packed);
    };
    MatchPainter painter{indexed, active, colours.set.ramp};
    model::ui_hud_draw_overlay_scene(painter, scene, active.pace->refresh);
    if (active.sampled == active.snapshot_tick) {
        auto& out = *active.report;
        if (placed)
            out << "Feature model " << unit.script_machine;
        else if (flying)
            out << "Flying piece " << type.unitname;
        else if (preview)
            out << "Build preview " << type.unitname;
        else
            out << "Model slot " << unit.slot_index;
        out << " at " << at.x << ',' << at.y << " layers";
        for (const auto* layer : {&object.first_surface, &object.second_surface}) {
            if (!layer->picture)
                out << " empty";
            else
                out << ' ' << at.x + layer->left << ',' << at.y + layer->top << ".."
                    << at.x + layer->right << ',' << at.y + layer->bottom;
        }
        out << " shadow "
            << (object.shadow.picture              ? "projected"
                : object.alternate_shadow.sequence ? "animated"
                                                   : "none")
            << '\n';
    }
}

/// Poses the unit and its attachments once before submitting the scene.
void display_unit(Setup& active, const KingdomsUnit& unit) {
    present::model::render_draw_unit_models(active.scene, unit);
}

/// Visits the live selection in local slot order for the desktop and the command picker.
template <class Visit>
void visit_selected(Setup& setup, Visit visit) {
    const auto& local = setup.game.players[setup.game.local_seat];
    const auto units =
        std::span(setup.slots).subspan(local.units_begin, local.units_end - local.units_begin + 1);
    for (auto& unit : units) {
        constexpr auto mask = OA_KINGDOMS_UNIT_ALIVE | sim::orders::k_order_selected;
        if ((unit.flags & (mask | sim::orders::k_order_held)) == mask)
            visit(unit);
    }
}

/// Updates the panel with the number of selected units and the last selected slot.
void refresh_unit_panel(void* owner) {
    auto& setup = match(owner);
    auto& selection = setup.panel_selection;
    selection = {};
    visit_selected(setup, [&](const KingdomsUnit& unit) {
        ++selection.count;
        selection.last_slot = unit.slot_index;
    });
    if (setup.picture && setup.picture->select_visible)
        *setup.report << "Selected local units: " << selection.count << ".\n";
}

/// Updates the interactive command panel from the latest selection and spell costs.
void refresh_battle_controls(Setup& setup, formats::gui::Widget& root) {
    const auto& game = setup.game;
    ui::hud::InfoHooks info{};
    info.context = setup.status.hooks.context;
    info.pool = setup.status.hooks.pool;
    const auto& selection = setup.panel_selection;
    info.unit = [](void* owner, oa_ref32 link) -> const KingdomsUnit* {
        return match(owner).pieces.hooks.unit_for_ref(owner, link);
    };
    info.feature = [](void* owner, oa_ref32, uint16_t id) -> const KingdomsFeature* {
        const auto& features = match(owner).features.definitions;
        return id < features.size() ? &features[id] : nullptr;
    };
    info.action = [](void* owner, const KingdomsUnit& unit) {
        const auto& state = match(owner);
        return ui::console::text_lookup_indexed_string(
            &unit, state.order_queue, state.labels, state.battle_labels
        );
    };
    info.target = [](void* owner, const KingdomsUnit& unit) -> const KingdomsUnit* {
        return sim::orders::sim_worker_target(match(owner).order_queue, &unit);
    };
    info.card.context = &setup;
    info.card.definition = setup.sight.definition;
    info.card.lookup = setup.pieces.hooks.lookup_text;
    info.card.game_mode = static_cast<uint32_t>(mission::campaign_kind(&setup.selected.header));
    info.card.type = [](void* owner, uint16_t index) -> const KingdomsUnitDef* {
        return &match(owner).definitions.at(index);
    };
    info.card.owner = [](void* owner, oa_ref32 ref) -> const KingdomsPlayer* {
        return match(owner).activity.player_from_ref(owner, ref);
    };
    info.card.level = [](void* owner, const KingdomsUnit& unit) -> int32_t {
        return match(owner).walk_state.level(unit);
    };
    const auto& area = setup.play_area;
    const bool playfield = setup.pointer_received && game.mouse_x >= area.x1 &&
                           game.mouse_x <= area.x2 && game.mouse_y >= area.y1 &&
                           game.mouse_y <= area.y2 && !setup.battle_map->expanded;
    // A stationary pointer can outlive the model under it. The selected
    // builder can also disappear between input events, including at defeat.
    if (playfield && setup.presenting)
        pick_battle_pointer(setup);
    std::vector<const KingdomsUnit*> selected;
    if (selection.count) {
        visit_selected(setup, [&](const KingdomsUnit& unit) { selected.push_back(&unit); });
        if (selected.size() != selection.count ||
            selected.back()->slot_index != selection.last_slot)
            refresh_unit_panel(&setup);
    }
    const auto* inspected = playfield && game.hover_unit ? &setup.slots.at(game.hover_unit)
                            : selected.size() == 1       ? selected.front()
                                                         : nullptr;
    MenuInput::update_unit_menu(
        setup.battle_controls,
        root,
        game,
        inspected,
        playfield,
        info,
        {selection,
         setup.slots,
         selected,
         setup.types.weapons,
         setup.battle.hooks,
         setup.artwork,
         setup.panel_pictures},
        setup.sound_device
    );
}

/// The active buttons belong to the selection on the last completed frame.
std::string prepare_battle_panels(Setup& setup, AssetStore& store, formats::gui::Widget& root) {
    if (!setup.panel_root) {
        if (auto problem = load_battle_panels(setup); !problem.empty())
            return problem;
    }
    root = *setup.panel_root;
    refresh_battle_controls(setup, root);
    auto& frame = setup.software->frame;
    auto& cache = setup.panel_pictures;
    const auto& selection = setup.panel_selection;
    const auto builder_slot = selection.count == 1 ? selection.last_slot : uint16_t{};
    const bool changed = builder_slot != setup.build_owner;
    if (changed) {
        setup.build_buttons.reset();
        setup.build_owner = builder_slot;
        if (builder_slot) {
            const auto& builder = setup.slots.at(builder_slot);
            const auto products = build_menu(&setup, *unit_definition(&setup, builder));
            setup.build_buttons = MenuInput::update_build_menu(
                root,
                store,
                cache,
                frame,
                setup.animations,
                setup.definitions,
                setup.battle_labels,
                products,
                setup.sound_device
            );
        }
    }
    // Build portraits cover the bottom of the map. Their captions take
    // precedence over the resource readout for the terrain underneath.
    const auto& game = setup.game;
    std::string help;
    if (setup.pointer_received && !setup.battle_map->expanded) {
        if (setup.build_buttons)
            help = setup.build_buttons->battle_help(game.mouse_x, game.mouse_y);
        if (help.empty()) {
            const auto key = setup.battle_controls->battle_help(game.mouse_x, game.mouse_y);
            if (!key.empty())
                help = data::languages::translate(&setup.battle_labels, key.c_str());
        }
    }
    for (auto& panel : root.children) {
        if (same_name(panel.name.text, "UnitMenu")) {
            setup.battle_controls->apply_help(
                panel, help.empty() ? setup.battle_controls->help_text() : help
            );
        } else if (same_name(panel.name.text, "BuildMenu") && setup.build_buttons) {
            if (changed)
                setup.build_panel = panel;
            else
                panel = setup.build_panel;
            setup.build_buttons->build_states(panel);
        }
    }
    return {};
}

/// The match's players, translations and message list for the leader board.
/// A row names its seat's player as the seat number plus one.
ui::ingame_menus::LeaderBoardHooks leader_board_hooks(Setup& setup) {
    ui::ingame_menus::LeaderBoardHooks hooks{};
    hooks.context = &setup;
    hooks.player_reference = [](void*, uint8_t seat) { return static_cast<oa_ref32>(seat + 1u); };
    hooks.player = [](void* owner, oa_ref32 row) -> const KingdomsPlayer& {
        if (row == 0 || row > OA_KINGDOMS_PLAYER_COUNT)
            records::not_implemented("leader board row outside the seats");
        return match(owner).game.players[row - 1];
    };
    hooks.info = [](void* owner, oa_ref32 ref) -> const KingdomsPlayerInfo& {
        return *player_info(owner, ref);
    };
    hooks.mission_kind = [](void* owner, oa_ref32 mission) {
        return match(owner).hooks.session_kind(owner, mission);
    };
    hooks.lookup = [](void* owner, const char* key) -> const char* {
        auto& pieces = match(owner).pieces.hooks;
        return pieces.lookup_text(pieces.context, key);
    };
    hooks.announce = [](void* owner, const char* line) {
        // The game's own announcement: the message list's system kind, no sender code.
        constexpr uint32_t system = 2, no_code = 0;
        constexpr uint8_t everyone = 10;
        auto& pieces = match(owner).pieces.hooks;
        pieces.post_text(pieces.context, line, system, no_code, everyone);
    };
    return hooks;
}

/// Paints the side's panels and active controls over the last battle frame.
std::string draw_battle_panels(Setup& setup, AssetStore& store, const GroundPicture* picture) {
    formats::gui::Widget root{};
    if (auto problem = prepare_battle_panels(setup, store, root); !problem.empty())
        return problem;
    const auto& game = setup.game;
    auto& frame = setup.software->frame;
    auto& cache = setup.panel_pictures;
    for (auto& panel : root.children) {
        if (same_name(panel.name.text, "BuildMenu")) {
            if (setup.build_buttons && panel.enabled && !panel.children.empty()) {
                ui::hud::Desktop desktop{setup.game, setup.slots};
                ui::gui::UnitLinkReader links{};
                links.context = &setup;
                links.read =
                    [](void* owner, oa_ref32 ref, uint32_t& marks, uint32_t& id, int32_t& amount) {
                        const auto* order = match(owner).formations.order(ref);
                        if (!order)
                            records::not_implemented("missing builder order");
                        marks = order->marks;
                        id = static_cast<uint32_t>(order->count);
                        amount = order->extra;
                        return order->next;
                    };
                auto problem = setup.build_buttons->draw_build_menu(
                    store, cache, frame, setup.panel_selection, desktop, links
                );
                if (!problem.empty())
                    return problem;
                *setup.report << "Build menu:";
                for (const auto& button : panel.children)
                    *setup.report << ' ' << button.name.text;
                *setup.report << '\n';
            }
            continue;
        }
        if (panel.kind != formats::gui::Kind::panel ||
            !(same_name(panel.name.text, "UnitMenu") || same_name(panel.name.text, "BottomBar")))
            continue;
        if (auto problem = draw_panel(store, panel, frame, cache); !problem.empty())
            return problem;
        *setup.report << "Panel " << panel.name.text << " at " << panel.x << ',' << panel.y
                      << " size " << panel.width << 'x' << panel.height << " state " << panel.state
                      << '\n';
        // Group coordinates are absolute. The bottom bar aligns its
        // unit-info group on the card windows, which move every child
        // together; this draw reads that moved place so the backgrounds,
        // card text and action text it paints land with the gauges the
        // cards draw from their own records.
        const int32_t group_shift = same_name(panel.name.text, "BottomBar") && setup.battle_controls
                                        ? setup.battle_controls->unit_group_shift()
                                        : 0;
        std::vector<formats::gui::Widget> fields;
        const auto collect = [&](auto&& self, auto& parent, bool grouped) -> void {
            for (auto& child : parent.children) {
                if (!child.enabled)
                    continue;
                if (child.kind == formats::gui::Kind::group_box)
                    self(self, child, true);
                else if (
                    (child.kind == formats::gui::Kind::static_widget ||
                     child.kind == formats::gui::Kind::button ||
                     child.kind == formats::gui::Kind::check_box ||
                     child.kind == formats::gui::Kind::radio_button) &&
                    (!grouped || same_name(panel.name.text, "UnitMenu") ||
                     same_name(child.name.text, "Static0") ||
                     (same_name(parent.name.text, "UnitInfoGroup") &&
                      (same_name(child.name.text, "ActionText") ||
                       same_name(child.name.text, "ActionTextBack"))) ||
                     ((same_name(parent.name.text, "UnitInfo1") ||
                       same_name(parent.name.text, "UnitInfo2")) &&
                      !same_name(child.name.text, "HealthBar") &&
                      !same_name(child.name.text, "ManaBar")))
                ) {
                    if (grouped)
                        child.x += group_shift;
                    fields.push_back(std::move(child));
                }
            }
        };
        collect(collect, panel, false);
        panel.children = std::move(fields);
        if (auto drawn = draw_controls(store, panel, frame, cache); !drawn.problem.empty())
            return drawn.problem;
    }
    setup.battle_controls->draw_cards(frame);
    if (auto problem = draw_leader_board(
            setup.leader_board,
            game,
            setup.options.display_clock != 0,
            leader_board_hooks(setup),
            store,
            frame,
            cache
        );
        !problem.empty())
        return problem;
    if (setup.diplomacy) {
        if (auto problem = setup.diplomacy->draw(store, frame, cache); !problem.empty())
            return problem;
    }
    if (setup.room) {
        if (auto problem = setup.room->draw_reject_dialog(store, frame, cache); !problem.empty())
            return problem;
    }
    if (game.finish_clock >= 0) {
        const bool cleared = (game.link_flags & OA_KINGDOMS_LINK_CLEARED) != 0;
        const std::string_view file = cleared ? ui::hud::victory_file : ui::hud::defeat_file;
        const std::string stem(file.substr(0, file.rfind('.')));
        root.children.clear();
        auto& result = root.children.emplace_back();
        if (auto problem = read_panel(store, stem.c_str(), result); !problem.empty())
            return problem;
        MenuInput::center_result(root, frame);
        auto drawn = draw_controls(store, root, frame, cache);
        if (!drawn.problem.empty())
            return drawn.problem;
        for (const auto& line : drawn.lines)
            *setup.report << line << '\n';
    }
    if (setup.pause_menu) {
        auto& menu = setup.exit_menu ? setup.exit_root : setup.pause_root;
        auto& dialog = setup.exit_menu ? setup.exit_menu : setup.pause_menu;
        dialog->build_states(menu);
        dialog->apply_help(
            menu, data::languages::translate(&setup.battle_labels, dialog->help_text().c_str())
        );
        if (auto problem = draw_panel(store, menu, frame, cache); !problem.empty())
            return problem;
        if (auto drawn = draw_controls(store, menu, frame, cache); !drawn.problem.empty())
            return drawn.problem;
    }
    if (picture && picture->pointer) {
        const auto [x, y] = *picture->pointer;
        return draw_cursor(store, frame, x, y, cache);
    }
    return {};
}

/// The script and the display refer to the same private vertex arrays. The
/// preview unit instead names a model inside the flying piece cache.
void bind_model_scene(Setup& setup) {
    namespace model = present::model;
    auto& scene = setup.scene;
    scene.context = &setup;
    scene.draw = draw_match_model;
    auto& cache = setup.active_types.pictures.memory;
    cache.context = &setup;
    cache.resolve_slot = [](void* context, oa_ref32 link) noexcept -> oa_ref32* {
        auto& state = match(context);
        KingdomsModelObject* model{};
        size_t position{};
        if (link >= flying_picture_base) {
            auto& storage = *state.world_effects.manager;
            for (const auto block : storage.pool.slots) {
                if (!block)
                    continue;
                const auto offset =
                    block +
                    static_cast<oa_ref32>(offsetof(sim::script::calls::FlyingBlock, machine));
                position = link - flying_picture_base - offset;
                if (position < sizeof(KingdomsModelObject)) {
                    model = &storage.flying_block(storage.cache_base + offset).machine;
                    break;
                }
            }
            if (!model)
                return nullptr;
        } else {
            const auto slot = (link - 1) / sizeof(KingdomsModelObject);
            position = (link - 1) % sizeof(KingdomsModelObject);
            if (slot >= state.models.size() || !state.models[slot].state)
                return nullptr;
            model = &state.models[slot].state->object;
        }
        auto& object = *model;
        for (auto* layer :
             {&object.first_surface,
              &object.second_surface,
              &object.shadow,
              &object.build_shimmer}) {
            const auto offset = reinterpret_cast<const uint8_t*>(&layer->picture) -
                                reinterpret_cast<const uint8_t*>(&object);
            if (position == static_cast<size_t>(offset))
                return &layer->picture;
        }
        return nullptr;
    };
    scene.unit = [](void* owner, oa_ref32 ref) -> const KingdomsUnit& {
        return *match(owner).pieces.hooks.unit_for_ref(owner, ref);
    };
    scene.side = [](void* owner, oa_ref32 palette) -> const KingdomsSide& {
        auto& game = match(owner).game;
        if (palette == offsetof(KingdomsGame, feature_palette)) {
            auto& tables = match(owner).feature_colours;
            tables.palette = game.feature_palette;
            tables.shade_file = game.feature_shade;
            tables.blue_file = game.feature_blue;
            tables.alpha_file = game.feature_alpha;
            return tables;
        }
        const auto side = palette - offsetof(KingdomsSide, palette);
        if (!side || side > std::size(game.sides))
            records::not_implemented("model palette side");
        return game.sides[side - 1];
    };
    scene.model = [](void* owner, oa_ref32 ref) -> model::SceneModel {
        auto& state = match(owner);
        if (ref <= state.models.size()) {
            auto& live = match_model(owner, ref);
            return {model::ModelView{*live.state}, live.geometry->pieces()};
        }
        auto& storage = *state.world_effects.manager;
        auto& block = storage.flying_block(ref);
        auto& cache = storage.cache;
        const auto root = state.definitions.at(block.request.definition).model;
        return {
            model::ModelView{block.machine, cache.remaining, sizeof(cache.first)},
            state.geometry.models.at(root).pieces()
        };
    };
    setup.battle.hooks.bounds = [](void* context,
                                   oa_ref32 root,
                                   sim::core::battle::AxisVector& low,
                                   sim::core::battle::AxisVector& high,
                                   int32_t recurse) {
        auto& geometry = display_match(context).geometry.models.at(root);
        present::core::PictureAccess access{};
        access.context = &geometry;
        access.resolve = [](void* owner, oa_ref32 link) {
            auto& tree = *static_cast<model::LoadedGeometry*>(owner);
            return &tree.bytes.at(link - tree.root);
        };
        present::core::PackedNode node{};
        std::memcpy(&node, geometry.bytes.data(), sizeof node);
        present::core::ModelPoint minimum{}, maximum{};
        present::core::render_node_bounds(node, minimum, maximum, recurse, access);
        low = {minimum.x, minimum.y, minimum.z};
        high = {maximum.x, maximum.y, maximum.z};
    };
    setup.battle.hooks.model = [](void* context, KingdomsUnit& unit) {
        display_unit(display_match(context), unit);
    };
}

/// Resolves the owner of the HUD's selection and placement drawing services.
Setup& preview_match(void* context) {
    return display_match(static_cast<ui::hud::BattleView*>(context)->hooks.context);
}

/// Uses the match's geometry, picture cache and renderer for the pending building.
ui::hud::DragHooks placement_drawing(ui::hud::BattleView& view) {
    auto draw = selection_drawing(view);
    draw.definition = [](void* context, oa_ref32 ref) -> KingdomsUnitDef& {
        auto& state = preview_match(context);
        return state.definitions.at((ref - state.game.unit_defs) / sizeof(KingdomsUnitDef));
    };
    draw.clear = [](void* context) {
        auto& hooks = preview_match(context).scripts.hooks;
        hooks.unlock(hooks.context);
    };
    draw.object_name = [](void* context, KingdomsUnitDef& def) {
        return preview_match(context).types.units.at(def.id).assets.object_name.c_str();
    };
    draw.load = [](void* context, const char* name) {
        auto& hooks = preview_match(context).scripts.hooks;
        return hooks.geometry(hooks.context, name);
    };
    draw.model = [](void* context, KingdomsUnitDef& def) {
        return sim::script::unit_model(def, def.unitname, preview_match(context).scripts.hooks);
    };
    draw.height = [](void* context, oa_ref32 root) {
        auto& hooks = preview_match(context).scripts.hooks;
        return hooks.height(hooks.context, root);
    };
    draw.make = [](void* context, oa_ref32 root, oa_ref32 palette) {
        auto& hooks = preview_match(context).scripts.hooks;
        return hooks.allocate_object(hooks.context, root, palette);
    };
    draw.machine = [](void* context, oa_ref32 model) -> KingdomsModelObject& {
        return sim::script::model_object(preview_match(context).scripts, model);
    };
    draw.state = [](void* context, oa_ref32 device, uint32_t mode) {
        const auto& hooks = static_cast<ui::hud::BattleView*>(context)->hooks;
        hooks.state(hooks.context, device, static_cast<int32_t>(mode));
    };
    draw.draw_model = [](void* context, KingdomsUnit& unit) {
        const auto& hooks = static_cast<ui::hud::BattleView*>(context)->hooks;
        hooks.model(hooks.context, unit);
    };
    draw.frame = [](void* context, oa_ref32 sequence, int32_t index) {
        auto& state = preview_match(context);
        const auto* frame = formats::gaf::frame_at(state.animations.sequence(sequence), index);
        const auto pixels = state.radar_images.access();
        return pixels.refer(pixels.context, frame);
    };
    draw.picture = [](void* context,
                      oa_ref32 frame,
                      int32_t x,
                      int32_t y,
                      uint8_t shadow,
                      int32_t fade,
                      uint32_t alpha) {
        auto& state = preview_match(context);
        const auto pixels = state.radar_images.access();
        const auto* picture =
            reinterpret_cast<const formats::gaf::Frame*>(pixels.resolve(pixels.context, frame));
        const auto& images = state.world_effects.pictures;
        images.draw(images.context, picture, x, y, shadow, fade, alpha);
    };
    return draw;
}

/// The services the marks of queued orders draw with, over the match's records.
ui::hud::MarkView order_mark_view(Setup& active) {
    const auto& box = active.play_area;
    // The ShowRanges command has no handler yet, so the range display stays off.
    ui::hud::MarkView view{active.game, active.battle.plots, {box.x1, box.y1, box.x2, box.y2}};
    auto& hooks = view.hooks;
    hooks.context = &active;
    hooks.visible = [](void* owner, const sim::map::CellPoint& point) -> int32_t {
        return present::view::console_test_point_in_view(match(owner).game, point);
    };
    hooks.kind_flags = [](void* owner, uint8_t kind) {
        return ui::console::sim_named_record_at(match(owner).labels, kind).options;
    };
    hooks.kind_cursor = [](void* owner, uint8_t kind) {
        return ui::console::sim_named_record_at(match(owner).labels, kind).script.code;
    };
    hooks.unit = [](void* owner, oa_ref32 ref) -> const KingdomsUnit& {
        return *match(owner).pieces.hooks.unit_for_ref(owner, ref);
    };
    hooks.definition = [](void* owner, oa_ref32 ref) -> const KingdomsUnitDef& {
        return match(owner).definitions.at(ref);
    };
    hooks.weapon = [](void* owner, oa_ref32 ref) -> const KingdomsWeapon& {
        const auto& weapons = match(owner).weapons;
        if (!ref || ref >= weapons.size())
            records::not_implemented("order mark weapon");
        return weapons[ref];
    };
    hooks.in_sight = [](void* owner, oa_ref32 seat, const KingdomsUnit& target) {
        const auto* viewer = match(owner).activity.player_from_ref(owner, seat);
        if (!viewer)
            records::not_implemented("order mark seat");
        return unit_in_sight(owner, *viewer, target);
    };
    hooks.label =
        [](void* owner, int32_t x, int32_t y, const char* text, int32_t slot, int32_t limit) {
            auto& state = match(owner);
            const auto& h = state.battle.hooks;
            const auto lock = h.text_lock(h.context);
            const auto& ui = h.enter(h.context, lock);
            ui::text::startup::text_draw_glyphs(ui, x, y, text, slot, limit, state.battle.text);
            h.leave(h.context, lock);
        };
    hooks.draw = active.software->drawing();
    hooks.state = [](void* owner, oa_ref32 device, uint32_t mode, uint32_t value) {
        software_render_property(
            display_backend(match(owner), device).record,
            static_cast<int32_t>(mode),
            static_cast<int32_t>(value)
        );
    };
    hooks.submit = [](void* owner,
                      oa_ref32 device,
                      uint32_t primitive,
                      std::span<const present::core::HandlerVertex> vertices) {
        const auto& draw = match(owner).order_marks.draw.device;
        draw.lines(draw.context, device, static_cast<int32_t>(primitive), vertices);
    };
    hooks.sprites = active.world_effects.pictures;
    return view;
}

/// Readies the order marks' scene for this frame and gives the battle view the
/// battle slot, the hovered unit and the call that draws one unit's marks.
void bind_order_marks(Setup& active) {
    auto& scene = active.order_marks;
    scene.definitions.base = active.game.unit_defs;
    scene.definitions.context = &active;
    // A unit names its type by index, the preview by a packed reference past the types.
    scene.definitions.resolve = [](void* owner, oa_ref32 ref) -> KingdomsUnitDef& {
        auto& state = match(owner);
        auto& types = state.definitions;
        if (ref < types.size())
            return types[ref];
        const auto offset = ref - state.game.unit_defs;
        if (offset % sizeof(KingdomsUnitDef) != 0)
            records::not_implemented("order mark type");
        return types.at(offset / sizeof(KingdomsUnitDef));
    };
    scene.models.context = &active;
    scene.models.resolve = [](void* owner, oa_ref32 ref) -> KingdomsModelObject& {
        return sim::script::model_object(match(owner).scripts, ref);
    };
    scene.orders.context = &active;
    scene.orders.resolve = [](void* owner, oa_ref32 slot) -> sim::orders::KingdomsOrder& {
        auto* order = sim::orders::order_from_slot(match(owner).order_queue, slot);
        if (!order)
            records::not_implemented("order mark order");
        return *order;
    };
    // The range the type shows is the marked unit's own adjustment.
    scene.other_ranges.context = &active;
    scene.other_ranges.resolve = [](void* owner, oa_ref32 ref) -> const KingdomsAdjust& {
        auto& state = match(owner);
        if (!state.marked)
            records::not_implemented("order mark unit");
        const auto& type = state.definitions.at(state.marked->def);
        if (ref == offsetof(KingdomsUnitDef, adjust_joy))
            return type.adjust_joy;
        if (ref == offsetof(KingdomsUnitDef, adjust_armor))
            return type.adjust_armor;
        if (ref == offsetof(KingdomsUnitDef, adjust_attack))
            return type.adjust_attack;
        records::not_implemented("order mark range");
    };
    const auto& box = active.play_area;
    scene.clip = {box.x1, box.y1, box.x2, box.y2};
    scene.plots = active.battle.plots;
    scene.width = box.x2;
    scene.height = box.y2;
    scene.pictures = active.world_effects.pictures;
    scene.draw.context = &active;
    // The software display keeps its own blending; the two factors leave it as it is.
    scene.draw.source = [](void* owner, oa_ref32 device, int32_t factor) {
        software_render_property(display_backend(match(owner), device).record, 0, factor);
    };
    scene.draw.destination = scene.draw.source;
    scene.draw.device = active.software->drawing();

    auto& pieces = scene.hooks;
    pieces.context = &active;
    pieces.prepare = [](void* owner) {
        const auto& hooks = match(owner).scripts.hooks;
        hooks.unlock(hooks.context);
    };
    pieces.object_name = [](void* owner, const KingdomsUnitDef& def) {
        return match(owner).types.units.at(def.id).assets.object_name.c_str();
    };
    pieces.load = [](void* owner, const char* name) {
        const auto& hooks = match(owner).scripts.hooks;
        return hooks.geometry(hooks.context, name);
    };
    pieces.extent = [](void* owner, oa_ref32 root) {
        const auto& hooks = match(owner).scripts.hooks;
        return hooks.height(hooks.context, root);
    };
    pieces.allocate = [](void* owner, oa_ref32 root, oa_ref32 palette) {
        const auto& hooks = match(owner).scripts.hooks;
        return hooks.allocate_object(hooks.context, root, palette);
    };
    pieces.paint = [](void* owner, KingdomsUnit& unit) {
        const auto& hooks = match(owner).battle.hooks;
        hooks.model(hooks.context, unit);
    };
    pieces.flags = [](void* owner, uint8_t kind) {
        return ui::console::sim_named_record_at(match(owner).labels, kind).options;
    };
    pieces.path = [](void* owner,
                     const present::view::OrderFrame& frame,
                     sim::orders::KingdomsOrder& order,
                     sim::map::CellPoint& point,
                     uint32_t style) {
        ui::hud::render_draw_cursor_path(order_mark_view(match(owner)), frame, order, point, style);
    };
    pieces.target = [](void* owner,
                       const present::view::OrderFrame& frame,
                       sim::orders::KingdomsOrder& order,
                       sim::map::CellPoint& point,
                       uint32_t) {
        ui::hud::render_draw_target_ring(order_mark_view(match(owner)), frame, order, point);
    };
    pieces.weapon = [](void* owner,
                       const present::view::OrderFrame& frame,
                       sim::orders::KingdomsOrder& order,
                       sim::map::CellPoint& point,
                       uint32_t) {
        ui::hud::render_draw_weapon_overlay(order_mark_view(match(owner)), frame, order, point);
    };
    pieces.circles = [](void* owner,
                        const present::view::OrderFrame& frame,
                        const sim::orders::KingdomsOrder& order) {
        ui::hud::render_draw_range_rings(order_mark_view(match(owner)), frame, order);
    };
    pieces.labels =
        [](void* owner, const present::view::OrderFrame& frame, const KingdomsUnit& unit) {
            ui::hud::sim_load_unit_ranges(order_mark_view(match(owner)), frame, unit);
        };

    auto& outline = scene.outline;
    outline.context = &active;
    outline.visible = [](void* owner, const sim::map::CellPoint& point) -> int32_t {
        return present::view::console_test_point_in_view(match(owner).game, point);
    };
    outline.unit = [](void* owner, oa_ref32 ref) -> const KingdomsUnit& {
        return *match(owner).pieces.hooks.unit_for_ref(owner, ref);
    };
    outline.outcode = [](void* owner, int32_t x, int32_t y) {
        const auto& box = match(owner).play_area;
        return present::view::render_screen_outcode(x, y, box.x2, box.y2);
    };
    outline.draw = active.software->drawing();
    outline.state = [](void* owner, oa_ref32 device, uint32_t mode, uint32_t value) {
        software_render_property(
            display_backend(match(owner), device).record,
            static_cast<int32_t>(mode),
            static_cast<int32_t>(value)
        );
    };
    outline.submit = [](void* owner,
                        oa_ref32 device,
                        uint32_t primitive,
                        std::span<const present::core::HandlerVertex> vertices) {
        const auto& draw = match(owner).order_marks.outline.draw;
        draw.lines(draw.context, device, static_cast<int32_t>(primitive), vertices);
    };

    // The local seat's window holds slots, and a unit's machine is its model's.
    auto& tables = active.battle.tables;
    tables.seat_slots = true;
    tables.machine_context = &active;
    tables.machine = [](void* owner, oa_ref32 ref) -> KingdomsModelObject& {
        return sim::script::model_object(match(owner).scripts, ref);
    };
    auto& orders = active.battle.orders;
    orders.context = &active;
    orders.battle_slot = [](void* owner) -> uint32_t {
        const auto& selected = match(owner).panel_selection;
        return selected.count == 1 ? selected.last_slot : 0;
    };
    orders.hover_unit = [](void* owner, KingdomsGame& current) {
        return ui::hud::hovered_unit({current, match(owner).slots});
    };
    orders.mark_order = [](void* owner,
                           KingdomsUnit* unit,
                           uint32_t mask,
                           KingdomsUnit**,
                           int32_t style,
                           int32_t extra) {
        auto& state = match(owner);
        // The marks are drawn in view pixels: the camera origin is the frame's.
        const present::view::OrderFrame frame{{}, state.game.view_x, state.game.view_y};
        state.marked = unit;
        effects::render_draw_effect_pieces(
            state.order_marks, *unit, mask, frame, static_cast<uint32_t>(style), extra
        );
        state.marked = nullptr;
    };
}

/// Draw features from the terrain and animation pool populated during loading.
void draw_feature(void* context, sim::map::MapPlot& plot, int32_t x, int32_t z) {
    auto& active = display_match(context);
    auto& view = active.battle;
    present::model::FeatureDraw draw{};
    draw.context = &active;
    draw.shadows = active.visual.draw_shadows != 0;
    draw.model = [](void* owner, oa_ref32 link) -> present::model::FeatureModel {
        auto& feature = match(owner).map_features.feature_unit;
        return {feature.unit, feature.definition, match_model(owner, link).state->object};
    };
    draw.submit = [](void* owner, const KingdomsUnit& unit) { display_unit(match(owner), unit); };
    draw.effect = [](void* owner, oa_ref32 link) {
        MatchPainter::draw_attached(match(owner), link);
    };
    draw.acquire = [](void* owner) {
        const auto& h = match(owner).battle.hooks;
        return h.acquire(h.context, h.holder(h.context));
    };
    draw.release = [](void* owner) {
        const auto& h = match(owner).battle.hooks;
        h.release(h.context, h.holder(h.context));
    };
    draw.state = [](void* owner, oa_ref32 device, int32_t state) {
        const auto& h = match(owner).battle.hooks;
        h.state(h.context, device, state);
    };
    draw.draw = active.world_effects.pictures.draw;
    draw.standing = active.world_effects.pictures.standing;
    draw.first = [](void* owner, oa_ref32 link) -> const formats::gaf::Frame* {
        const auto* sequence = match(owner).animations.sequence(link);
        return sequence && !sequence->frames.empty() ? &sequence->frames.front() : nullptr;
    };
    draw.current = [](void* owner, const KingdomsFeatureCursor& picture) {
        oa::sim::sprite_animation::Cursor cursor{};
        cursor.frame_index = picture.frame;
        if (picture.sequence)
            cursor.sequence = match(owner).animations.sequence(picture.sequence);
        return oa::sim::sprite_animation::current_frame(cursor);
    };
    draw.whitened = [](void* owner, const formats::gaf::Frame* frame) {
        auto& pictures = match(owner).whitened_features;
        auto found = pictures.find(frame);
        if (found == pictures.end())
            found = pictures.emplace(frame, present::model::whitened_frame(*frame)).first;
        return static_cast<const formats::gaf::Frame*>(&found->second);
    };
    const auto offset = static_cast<size_t>(&plot - view.plots.data());
    present::model::render_draw_map_feature(
        active.game,
        view.plots.subspan(offset),
        view.features[plot.feature],
        active.feature_objects.animations,
        x,
        z,
        draw
    );
}

/// Resolves the palette retained when the match opened the picture.
const uint16_t* match_ramp(const Setup& state, oa_ref32 palette) {
    if (palette && palette == state.terrain.tile_set.palette)
        return state.ground.set.ramp;
    if (palette && palette == state.game.fx_pcx)
        return state.effect_colours.set.ramp;
    if (palette && palette == state.game.feature_palette)
        return state.scenery_colours.set.ramp;
    if (palette && palette == state.game.cursors_pcx)
        return state.cursor_colours.set.ramp;
    return nullptr;
}

/// Draws the original scene layers, retaining the world height when known.
void draw_world_frame(
    Setup& active,
    const formats::gaf::Frame* frame,
    present::core::PicturePoint at,
    std::optional<int32_t> elevation,
    uint8_t shadow = 0,
    int32_t fade = 0,
    uint32_t alpha = 0
) {
    if (!frame || !active.software)
        records::not_implemented("world animation frame");
    active.software->draw_animation(
        *frame, at, shadow, fade, alpha, elevation, match_ramp(active, frame->palette_handle)
    );
}

/// Connects the message ring to the battle's text lock, font cache and side emblems.
void bind_messages(Setup& setup) {
    auto& messages = setup.battle.messages;
    messages.context = &*setup.software;
    messages.text_lock = setup.battle.hooks.text_lock;
    messages.release = setup.battle.hooks.leave;
    messages.acquire = [](void* context, oa_ref32 lock) -> ui::hud::MessageDisplay {
        auto& state = display_match(context);
        auto& battle = state.battle;
        return {
            battle.hooks.enter(context, lock),
            state.battle_fonts.font_handler(),
            state.battle_fonts.font_store(),
            battle.text,
            state.message_text
        };
    };
    messages.font_slot = [](void* context) {
        auto& state = display_match(context);
        const auto slot = state.battle_fonts.load_face(
            state.artwork, state.software->frame, ui::text::fonts::default_font_file.data()
        );
        if (slot < 0)
            records::not_implemented("message font");
        return slot;
    };
    messages.logo = [](void* context, const KingdomsPlayer& player, int32_t x, int32_t y) {
        auto& state = display_match(context);
        ui::hud::LogoHooks logo{};
        logo.context = context;
        logo.info = [](void* source, oa_ref32 link) -> const KingdomsPlayerInfo& {
            return *player_info(&display_match(source), link);
        };
        logo.frame =
            [](void* source, oa_ref32 link, int32_t colour) -> const present::core::Picture* {
            auto& active = display_match(source);
            const auto* sequence = active.animations.sequence(link);
            if (!sequence || static_cast<size_t>(colour) >= sequence->frames.size())
                return nullptr;
            return &active.software->bind_indexed(
                sequence->frames[colour], active.logo_colours.set.ramp
            );
        };
        logo.texture = [](void* source, oa_ref32 link) {
            const auto& pixels = display_match(source).software->backend.hooks.pixels;
            const auto* binding = reinterpret_cast<const present::core::PictureTexture*>(
                pixels.resolve(pixels.context, link)
            );
            return binding->handle;
        };
        logo.mode = state.battle.hooks.pass;
        state.software->draw_message_logo(state.game, player, x, y, logo);
    };
}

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
) {
    auto& world = state.software->world;
    const auto first = world.size();
    draw_world_frame(state, frame, at, elevation, shadow, fade, alpha);
    for (auto& quad : std::span(world).subspan(first)) {
        if (attached && quad.texture && quad.keyed && quad.blend && !quad.weighted)
            quad.upright = true;
        if (quad.upright)
            quad.anchor = KingdomsPoint{
                at.x + state.game.view_x, elevation, at.y + state.game.view_y + (elevation >> 1)
            };
    }
}

/// Keeps both texture layers bound to the live picture planes.
void bind_radar_textures(Setup& setup, RadarRenderer& renderer) {
    setup.software.emplace(setup.window_width, setup.window_height, setup.radar_images.access());
    setup.software->owner = &setup;
    // The match uses paired fills. Mixed shroud cells scale by the clear fraction.
    setup.software->backend.fast_fill = true;
    setup.software->bind_input(setup.battle);
    const auto& pixels = setup.software->backend.hooks.pixels;
    setup.label_ui.font_handler = pixels.refer(pixels.context, &setup.battle_fonts.font_handler());
    auto& hooks = setup.battle.hooks;
    hooks.text_lock = [](void* context) {
        auto& screen = *display_match(context).software;
        const auto& images = screen.backend.hooks.pixels;
        return images.refer(images.context, &screen.access);
    };
    hooks.enter = [](void* context, oa_ref32 lock) -> const KingdomsUi& {
        auto& state = display_match(context);
        const auto& images = state.software->backend.hooks.pixels;
        if (images.resolve(images.context, lock) !=
            reinterpret_cast<uint8_t*>(&state.software->access))
            records::not_implemented("battle text lock");
        state.software->access.lock();
        return state.label_ui;
    };
    hooks.leave = [](void* context, oa_ref32 lock) {
        auto& screen = *display_match(context).software;
        const auto& images = screen.backend.hooks.pixels;
        if (images.resolve(images.context, lock) != reinterpret_cast<uint8_t*>(&screen.access))
            records::not_implemented("battle text unlock");
        screen.access.unlock();
    };
    // The clock and slowing-down lines sit their own height above the bottom bar.
    setup.battle.text_handler = &setup.battle_text;
    setup.battle.text_hooks.context = &setup;
    setup.battle.text_hooks.font_handler =
        [](void* owner, const KingdomsTextHandler&) -> const KingdomsFontHandler* {
        return &match(owner).battle_fonts.font_handler();
    };
    setup.battle.text_hooks.measure_text = [](void* owner,
                                              const KingdomsFontHandler* handler,
                                              int32_t* width,
                                              int32_t* height,
                                              int32_t font,
                                              const char* text) {
        ui::text::fonts::gui_measure_font_text(
            *handler, match(owner).battle_fonts.font_store(), *width, *height, font, text
        );
    };
    setup.battle.text.context = &setup;
    setup.battle.text.draw_glyphs = [](void* owner,
                                       uint32_t font,
                                       int32_t x,
                                       int32_t y,
                                       int32_t slot,
                                       const char* label,
                                       int32_t limit) {
        auto& active = match(owner);
        if (font != active.label_ui.font_handler)
            records::not_implemented("battle font handler");
        const auto problem = active.battle_fonts.draw_label(
            active.artwork, active.software->frame, x, y, slot, label, limit
        );
        if (!problem.empty())
            records::not_implemented(problem.c_str());
    };
    bind_messages(setup);
    setup.animations.bind_display(
        &*setup.software, [](void* owner, const formats::gaf::Sequence& sequence, bool argb4444) {
            static_cast<MatchSoftware*>(owner)->upload_animation(sequence, argb4444);
        }
    );
    renderer.draw = setup.software->drawing();
    renderer.set_key = [](void* owner, oa_ref32 device, int32_t index) {
        display_backend(display_match(owner), device).set_color8(static_cast<uint32_t>(index));
    };
    renderer.texture = [](void* owner,
                          oa_ref32 device,
                          int32_t format,
                          int32_t width,
                          int32_t height,
                          oa_ref32 pixels,
                          oa_ref32 palette,
                          const present::core::PictureAccess& access) {
        auto& state = display_match(owner);
        const auto* ramp = match_ramp(state, palette);
        if (!pixels || !ramp)
            records::not_implemented("radar pixels and palette");
        return display_backend(state, device)
            .bind_surface(format, width, height, pixels, access.refer(access.context, ramp));
    };
    renderer.upload = [](void* owner, oa_ref32 texture) {
        auto& state = display_match(owner);
        const auto& draw = state.radar_images.setup().draw;
        const auto device = draw.acquire(draw.context, draw.holder(draw.context));
        auto& backend = display_backend(state, device);
        backend.track_bytes(state.software->texture(texture));
        draw.leave(draw.context, draw.holder(draw.context));
    };
}

/// Rebinds all spans after a definition pass. Weapon slot zero is empty.
void publish_types(Setup& setup) {
    auto& env = setup.env;
    env.def_count = setup.game.unit_def_count;
    env.map.definition_count = env.def_count;
    setup.active_types.bind_spells(setup.types.weapons, setup.weapons);
    size_t pictures = 0;
    size_t capacity = 0;
    for (const auto& spell : setup.types.weapons) {
        if (!wave_impact(spell.assets.kind))
            continue;
        const auto& remote = spell.assets.remote;
        pictures += spell.assets.radius_art.size();
        if (remote.sprite_count > 0 && remote.ring_count > 0)
            capacity = std::max(
                capacity,
                static_cast<size_t>(remote.sprite_count) * static_cast<size_t>(remote.ring_count)
            );
    }
    setup.wave_pictures.reserve(pictures);
    for (auto& wave : setup.waves) {
        if (wave.nodes.size() <= capacity) {
            wave.nodes.resize(capacity + 1);
            wave.store.nodes = wave.nodes;
        }
    }
    auto& shots = setup.shot_env;
    shots.definitions = {env.defs, env.def_count};
    shots.weapons = {setup.weapons.data(), static_cast<int32_t>(setup.weapons.size())};
}

/// Bind the class grids and the two shoreline lists to the same match.
void bind_class_paths(Setup& setup) {
    namespace movement = sim::movement;
    using MoveClass = data::defs_movement::MovementClass;
    auto& paths = setup.path_hooks;
    paths.context = &setup;
    paths.start_position = [](void* owner, uint32_t, movement::PathStartPosition* out, int32_t id) {
        sim::map::CellPoint point{};
        const auto found = scenario::sim_marker_point(match(owner).markers, point, id);
        if (found) {
            *out = {
                static_cast<uint32_t>(point.x),
                static_cast<uint32_t>(point.y),
                static_cast<uint32_t>(point.z)
            };
        }
        return found;
    };
    paths.clear_sample = [](void*, movement::PathShoreSample* sample) {
        movement::sim_clear_sample_24(*sample);
    };
    paths.shore_slot =
        [](void* owner, const movement::PathTile* tile, int32_t slot, movement::PathTile* out) {
            const sim::map::CellIndex origin{
                static_cast<int16_t>(tile->column), static_cast<int16_t>(tile->row)
            };
            sim::map::CellIndex point{};
            const auto found =
                sim::map::map_walk_until_shore_change(origin, slot, point, match(owner).env.map);
            if (found)
                *out = {static_cast<uint16_t>(point.x), static_cast<uint16_t>(point.z)};
            return found;
        };
    paths.allocate_path_grid = [](void* owner, MoveClass* move, int32_t width, int32_t height) {
        auto& active = match(owner);
        const auto index = static_cast<std::size_t>(move - active.movement.classes);
        auto& words = active.class_paths[index].words;
        words.resize(movement::sim_class_grid_words(width, height));
        auto& grid = active.passability.grids[index];
        grid.cells = words;
        movement::sim_alloc_class_grid(*move, width, height, grid);
    };
    paths.fill_path_grid = [](void* owner, MoveClass* move) {
        auto& active = match(owner);
        const auto index = static_cast<std::size_t>(move - active.movement.classes);
        std::vector<uint8_t> line(movement::sim_class_grid_line_size(*move));
        movement::sim_fill_class_grid(
            *move,
            active.passability.grids[index],
            active.game,
            active.plots,
            active.features.definitions,
            line
        );
    };
    paths.refresh_move_class = [](void* owner, MoveClass* move) {
        auto& active = match(owner);
        const auto index = static_cast<std::size_t>(move - active.movement.classes);
        auto& storage = active.class_paths[index];
        const auto sites = active.sites.storage.first(static_cast<std::size_t>(active.sites.count));
        storage.sites.resize(sites.size());
        storage.groups.sites = storage.sites;
        sim::features::sim_cluster_shore_records(
            active.yard(storage),
            active.start_samples,
            sites,
            active.env.map,
            storage.groups,
            active.border
        );
        storage.lists = {
            storage.groups.starts, storage.groups.sites.first(storage.groups.site_count)
        };
    };
}

/// Tests the selected type bit in a profile command.
bool profile_member(const ui::console::UnitMask& mask, uint32_t type) {
    constexpr uint32_t word_bits = 32;
    return type / word_bits < std::size(mask.word) &&
           (mask.word[type / word_bits] & (uint32_t{1} << (type % word_bits))) != 0;
}

/// Runs the type's own directives with the lock column for the current pass.
void downloadable_profile(Setup& state, std::span<const uint32_t> locks) {
    using Lines = sim::ai::profile::ProfileLines;
    auto& console = state.commands.state;
    const Lines lines{state.definitions, locks};
    bool matches{};
    oa::sim::ai_shared::apply_downloadable<Lines, Lines>(
        lines,
        static_cast<uint32_t>(locks.size()),
        matches,
        [&](const char* text, std::size_t length, bool& active) {
            console.plan_matches = active;
            ui::console::CommandLine caller{};
            ui::console::console_clear_tokens(caller);
            static_cast<void>(
                ui::console::console_exec_script(console, {text, length}, caller, UINT32_MAX)
            );
            active = console.plan_matches != 0;
        }
    );
    console.plan_matches = matches;
}

/// The terrain reader places the outside cell after all padded buckets.
/// Ordinary cells use byte links from the match grid's one-based reference.
sim::map::GridCell* linked_cell(Setup& setup, oa_ref32 ref) {
    if (!ref)
        return nullptr;
    if (ref == static_cast<uint32_t>(setup.game.altitude_limit))
        return &setup.terrain.outside;
    const auto offset = ref - setup.game.unit_grid;
    if (offset % sizeof(sim::map::GridCell))
        records::not_implemented("unaligned grid cell");
    return &setup.terrain.buckets.at(offset / sizeof(sim::map::GridCell));
}

void bind_footprint(Setup& setup) {
    auto& footprint = setup.env.footprint;
    footprint.context = &setup;
    footprint.yard_bytes = [](void* owner, const KingdomsUnit& unit) -> const uint8_t* {
        return match(owner).types.units.at(unit.def).assets.yard.data();
    };
    footprint.grow_footprint = [](void* owner, uint32_t origin, uint32_t extent) {
        sim::map::map_refresh_plot_heights(origin, extent, match(owner).env.map);
    };
    footprint.refresh_window = [](void* owner, uint32_t origin, uint32_t extent) {
        auto& state = match(owner);
        state.passability.world = state.env.map;
        sim::movement::sim_stamp_class_grids(
            state.movement.classes, origin, extent, state.passability
        );
    };
    footprint.stamp_class_grids = [](void* owner, KingdomsUnit& unit) {
        auto& state = match(owner);
        state.passability.world = state.env.map;
        sim::movement::sim_stamp_unit_on_class_grids(
            state.movement.classes,
            unit,
            unit.motion ? &state.motions.at(unit.motion - 1) : nullptr,
            state.game,
            {state.env.units, state.env.map.units_end},
            state.passability
        );
    };
    footprint.note_motion_tick = [](void* owner, oa_ref32 motion, uint32_t tick) {
        match(owner).motions.at(motion - 1).stamp = tick;
    };
    footprint.unit_grid_cell = [](void* owner, KingdomsUnit& unit) {
        return linked_cell(match(owner), unit.grid_cell);
    };
    footprint.retarget_grid_link = [](void* owner, KingdomsUnit& unit, uint32_t offset) {
        auto& active = match(owner);
        auto* linked = linked_cell(active, unit.grid_cell);
        const auto ref = offset == static_cast<uint32_t>(active.game.altitude_limit)
                             ? offset
                             : active.game.unit_grid + offset;
        sim::movement::sim_retarget_grid_link(
            unit, linked_cell(active, ref), linked, {active.env.map.units, active.env.map.units_end}
        );
        unit.grid_cell = ref;
    };
    footprint.unlink_grid_unit = [](void* owner, KingdomsUnit& unit) {
        auto& active = match(owner);
        auto* cell = linked_cell(active, unit.grid_cell);
        if (!cell)
            records::not_implemented("grid cell");
        sim::movement::sim_unlink_grid_unit(
            *cell, unit, {active.env.map.units, active.env.map.units_end}
        );
    };
    footprint.cell_height = [](void* owner, int16_t x, int16_t z) {
        const auto& state = match(owner);
        return static_cast<uint8_t>(
            sim::map::map_cell_height_byte(state.game, state.env.plots, {x, z})
        );
    };

    auto& build = setup.named_build;
    build.yard_test = [](void* owner,
                         const KingdomsUnitDef& def,
                         uint32_t cell,
                         int32_t allowed_slot,
                         KingdomsPlayer& seat,
                         int32_t allow_moving) {
        auto& state = match(owner);
        const auto& yard = state.types.units.at(def.id).assets.yard;
        return static_cast<uint32_t>(sim::map::map_test_yard_cells(
            def,
            yard.data(),
            cell,
            static_cast<uint16_t>(allowed_slot),
            &seat,
            state.los.at(seat.index).data(),
            state.rules.los_on != 0,
            allow_moving,
            state.build_height,
            state.env.map,
            state.env.footprint
        ));
    };
    build.place_byte = [](void* owner) { return static_cast<uint8_t>(match(owner).build_height); };
    build.footprint_height = [](void* owner, const KingdomsUnitDef& def, uint32_t cell) {
        const auto& state = match(owner);
        const auto& yard = state.types.units.at(def.id).assets.yard;
        return sim::map::map_footprint_base_height(def, yard.data(), cell, state.env.map);
    };
    build.seat_units = seat_units;
    build.build_list_has = [](void* owner, KingdomsUnit& builder, uint16_t product) {
        const auto& def = *unit_definition(owner, builder);
        return sim::orders::build_list_has_type(def, build_ids(owner, def), product);
    };
    build.issue_mobile = [](void* owner, const sim::orders::IssueCall& call) {
        const int32_t point[] = {call.position->x, call.position->y, call.position->z};
        return static_cast<uint8_t>(sim::orders::sim_issue_pickup(
            call.index,
            call.select_wide,
            call.select_bit,
            *call.unit,
            nullptr,
            point,
            static_cast<int32_t>(call.order_def),
            call.priority,
            call.argument,
            call.one,
            match(owner).order_queue
        ));
    };
}

sim::movement::FlyerPrefix* flight_pose(void* object) {
    uint32_t kind{};
    std::memcpy(&kind, object, sizeof kind);
    if (kind == sim::movement::navigator_kind_local_vtol)
        return &static_cast<sim::movement::LocalFlyer*>(object)->prefix;
    if (kind == sim::movement::navigator_kind_remote_vtol)
        return &static_cast<sim::movement::RemoteFlyer*>(object)->prefix;
    return nullptr;
}

sim::movement::Navigator& ground_path(void* object) {
    auto* path = static_cast<sim::movement::Navigator*>(object);
    if (!path || path->kind != sim::movement::navigator_kind_waypoint_path)
        records::not_implemented("ground path method");
    return *path;
}

/// The two packed navigator records start with the same kind word.
sim::movement::RemotePath* remote_path(void* object) {
    namespace movement = sim::movement;
    static_assert(offsetof(movement::RemotePath, kind) == 0);
    static_assert(offsetof(movement::Navigator, kind) == 0);
    uint32_t kind{};
    if (object)
        std::memcpy(&kind, object, sizeof kind);
    return kind == movement::navigator_kind_remote_path ? static_cast<movement::RemotePath*>(object)
                                                        : nullptr;
}

/// The footprint grader expects a class index, while live definitions carry a name.
sim::movement::RouteOccupants
grade_route(void* owner, const KingdomsUnit& unit, int32_t cell, int32_t mode) {
    auto& state = match(owner);
    auto definition = *unit_definition(owner, unit);
    if (definition.movement_class) {
        const auto* move = movement_class(state, definition.movement_class);
        if (!move)
            records::not_implemented("probe movement class");
        definition.movement_class = static_cast<oa_ref32>(move - state.movement.classes) + 1;
    }
    sim::orders::FootprintGrade result{};
    result.occupants = {state.ordinary.data(), 0, static_cast<int32_t>(state.ordinary.size())};
    result.gate_occupants = {state.gates.data(), 0, static_cast<int32_t>(state.gates.size())};
    const auto grade = sim::orders::map_grade_footprint_occupants(
        definition,
        unit.slot_index,
        cell,
        mode,
        result,
        state.game,
        state.env.plots,
        state.features.definitions,
        {state.env.units, static_cast<size_t>(state.env.unit_count)},
        state.definitions,
        state.movement.classes
    );
    return {
        grade,
        {result.occupants.slots, static_cast<size_t>(result.occupants.count)},
        {result.gate_occupants.slots, static_cast<size_t>(result.gate_occupants.count)}
    };
}

uint8_t open_motion_gate(void* context, oa_ref32 group) {
    auto& active = match(context);
    const auto& orders = active.order_tables.at(group - 1);
    const sim::orders::ActivateReadiness ready{
        active.extra_settings.corpse_allowed_frozen_bluefire_reloadtime,
        active.console_settings.after_no_shake[0]
    };
    return sim::orders::sim_activate_gate(
        orders, ready, active.ai_hooks.at(group - 1).orders.sites.links
    );
}

void check_motion_route(void* owner, sim::movement::Motion& motion, KingdomsUnit& unit) {
    namespace movement = sim::movement;
    auto& state = match(owner);
    movement::GroundProbe probe{
        owner,
        {state.env.units, static_cast<size_t>(state.env.unit_count)},
        state.motions,
        &state.walk.world.ground,
        grade_route,
        open_motion_gate
    };
    const movement::RouteSurvey survey{
        &probe,
        state.console_settings.after_no_shake[1],
        state.sight_words,
        [](void* context,
           KingdomsUnit& mover,
           const KingdomsPlayer& player,
           const movement::WorldPoint& point) {
            return movement::movement_probe_occupied_cell(
                mover, player, point, *static_cast<movement::GroundProbe*>(context)
            );
        }
    };
    auto check = [&](auto* path) {
        movement::movement_step_around_cells(
            motion,
            unit,
            *unit_definition(owner, unit),
            *unit_owner(owner, unit),
            state.game,
            path,
            survey
        );
    };
    if (state.env.motion.local_flyer(motion.navigator) || state.remote_flight(motion.navigator))
        check(static_cast<movement::Navigator*>(nullptr));
    else if (motion.navigator > state.paths.size())
        check(&state.remote_paths.at(motion.navigator - state.paths.size() - 1));
    else
        check(&ground_path(&state.paths.at(motion.navigator - 1)));
}

int32_t search_occupied_cell(
    void* owner, const sim::orders::SearchProbe&, int32_t x, int32_t y, int32_t z
) {
    auto& state = match(owner);
    if (!state.env.units || state.env.unit_count <= 0 || state.search.unit_slot == 0 ||
        state.search.unit_slot >= static_cast<uint32_t>(state.env.unit_count))
        records::not_implemented("search unit");
    auto& unit = state.env.units[state.search.unit_slot];
    const auto* seat = unit_owner(owner, unit);
    if (!seat)
        records::not_implemented("search seat");
    const sim::movement::GroundProbe probe{
        owner,
        {state.env.units, static_cast<size_t>(state.env.unit_count)},
        state.motions,
        &state.walk.world.ground,
        grade_route,
        open_motion_gate
    };
    return sim::movement::movement_probe_occupied_cell(unit, *seat, {x, y, z}, probe);
}

int32_t
search_terrain_class(void* owner, sim::map::PathSearch& search, int32_t x, int32_t y, int32_t) {
    auto& state = match(owner);
    if (!state.env.units || state.env.unit_count <= 0 || search.unit_slot == 0 ||
        search.unit_slot >= static_cast<uint32_t>(state.env.unit_count))
        records::not_implemented("search unit");
    auto& unit = state.env.units[search.unit_slot];
    if (unit.motion == 0 || unit.motion > state.motions.size())
        records::not_implemented("search motion");
    const auto* move = movement_class(state, state.motions[unit.motion - 1].movement_class);
    if (!move)
        records::not_implemented("search movement class");
    const auto index = static_cast<size_t>(move - state.movement.classes);
    sim::orders::SearchGrid grid{};
    grid.span_x = move->footprint_x;
    grid.span_z = move->footprint_z;
    static_assert(
        sizeof(move->kept) == sizeof(grid.width) + sizeof(grid.height) + sizeof(grid.classes)
    );
    std::memcpy(&grid.width, move->kept, sizeof(move->kept));
    sim::orders::SearchProbe body{};
    body.cell_x = unit.footprint_x;
    body.cell_z = unit.footprint_z;
    sim::orders::CellSearch cells{};
    cells.origin_x = search.start_x;
    cells.origin_z = search.start_y;
    cells.probe = search.unit_slot == 0 ? 0 : 1;
    cells.grid = search.footprint == 0 ? 0 : 1;
    cells.seat = search.seat_cursor;
    cells.depth = search.retry;
    if (search.seat_cursor >= state.order_tables.size())
        records::not_implemented("search seat");
    const sim::orders::SearchViews views{
        state.passability.grids[index].cells, state.plots, state.sight_words
    };
    sim::orders::NearbyHooks hooks{};
    hooks.context = owner;
    hooks.unit_definition = unit_definition;
    hooks.occupied_cell = search_occupied_cell;
    const sim::orders::ActivateGate squad{
        &state.game.players[search.seat_cursor],
        state.order_tables[search.seat_cursor].gate_fallback
    };
    const sim::orders::ActivateReadiness ready{
        state.extra_settings.corpse_allowed_frozen_bluefire_reloadtime,
        state.console_settings.after_no_shake[0]
    };
    return sim::orders::classify_search_cell(
        cells,
        grid,
        body,
        views,
        x,
        y,
        0,
        state.game,
        squad,
        ready,
        state.env.units,
        state.env.units + state.env.unit_count - 1,
        hooks
    );
}

uint32_t search_goal_distance(void* owner, void* held, uint32_t first, uint32_t second) {
    namespace movement = sim::movement;
    auto& state = match(owner);
    auto& path = ground_path(held);
    const auto x = static_cast<int32_t>(first);
    const auto z = static_cast<int32_t>(second);
    int32_t distance = 0;
    switch (state.goal_owner(path.goal).kind) {
    case Setup::rectangle_goal:
        distance =
            movement::path_rect_distance(state.read_goal<movement::RectGoal>(path.goal), x, z);
        break;
    case Setup::circle_goal:
        distance =
            movement::path_circle_distance(state.read_goal<movement::CircleGoal>(path.goal), x, z);
        break;
    case Setup::ring_goal:
        distance =
            movement::path_ring_distance(state.read_goal<movement::RingGoal>(path.goal), x, z);
        break;
    default:
        records::not_implemented("search distance");
    }
    return static_cast<uint32_t>(distance);
}

void fill_search_probes(
    Setup& state, const KingdomsUnit& unit, oa_ref32 token, sim::movement::SearchCaller& prepared
) {
    namespace movement = sim::movement;
    movement::GoalCellList cells{};
    const auto kind = state.goal_owner(token).kind;
    if (kind == Setup::rectangle_goal) {
        const auto goal = state.read_goal<movement::RectGoal>(token);
        int64_t columns = 0;
        if (goal.right >= goal.left)
            columns = static_cast<int64_t>(goal.right) - goal.left + 1;
        int64_t inner = 0;
        if (static_cast<int64_t>(goal.top) > static_cast<int64_t>(goal.bottom) + 1)
            inner = static_cast<int64_t>(goal.top) - goal.bottom - 1;
        const auto need = (columns + inner) * 2;
        if (need < 0)
            records::not_implemented("search probes");
        state.search_probes.resize(static_cast<size_t>(need));
        cells.storage = state.search_probes;
        movement::path_push_rect_edges(goal, cells);
        prepared.start_blocked = movement::path_cell_on_rect(goal, unit.cell[0], unit.cell[1]);
    } else if (kind == Setup::circle_goal) {
        const auto goal = state.read_goal<movement::CircleGoal>(token);
        state.search_probes.resize(1);
        cells.storage = state.search_probes;
        movement::path_push_circle_cell(goal, cells);
        prepared.start_blocked = movement::path_cell_in_circle(goal, unit.cell[0], unit.cell[1]);
    } else if (kind == Setup::ring_goal) {
        const auto goal = state.read_goal<movement::RingGoal>(token);
        // Four axis samples, then one sample for each stored heading.
        state.search_probes.resize(4 + 12);
        cells.storage = state.search_probes;
        movement::path_push_ring_samples(goal, &unit, cells);
        prepared.start_blocked = movement::path_cell_in_ring(goal, unit.cell[0], unit.cell[1]);
    } else {
        records::not_implemented("search probes");
    }
    if (cells.count < 0)
        records::not_implemented("search probes");
    prepared.probes = std::span<const movement::PathWaypoint>(
        state.search_probes.data(), static_cast<size_t>(cells.count)
    );
}

void prepare_seat_search(
    void* owner,
    KingdomsUnit& unit,
    const sim::movement::SeatChoice& choice,
    bool restamp,
    sim::movement::SearchCaller& prepared
) {
    auto& state = match(owner);
    if (!choice.footprint_class || !choice.class_grid || !choice.motion || !prepared.units.begin ||
        prepared.units.end < prepared.units.begin)
        records::not_implemented("search class window");
    // Every search slides the class windows. The last retry also samples every moving unit.
    const auto count = static_cast<size_t>(prepared.units.end - prepared.units.begin) + 1;
    state.search_motions.assign(count, nullptr);
    const std::span<KingdomsUnit> units{prepared.units.begin, count};
    for (size_t index = 0; index < count; ++index) {
        const auto named = units[index].motion;
        if (named == 0 || named > state.motions.size())
            continue;
        state.search_motions[index] = &state.motions[named - 1];
    }
    sim::movement::sim_advance_class_windows(
        *choice.footprint_class,
        *choice.class_grid,
        unit,
        *choice.motion,
        units,
        state.search_motions,
        state.game,
        restamp ? 1 : 0,
        prepared.units,
        state.passability
    );
    fill_search_probes(state, unit, choice.navigator, prepared);
}

sim::movement::SeatChoice resolve_search_unit(void* owner, KingdomsUnit& unit) {
    namespace movement = sim::movement;
    auto& state = match(owner);
    movement::SeatChoice choice{};
    if (unit.motion == 0 || unit.motion > state.motions.size())
        records::not_implemented("search motion");
    choice.motion = &state.motions[unit.motion - 1];
    const auto& motion = *choice.motion;
    if (motion.movement_class == 0)
        return choice;
    if (state.env.motion.local_flyer(motion.navigator) || state.remote_flight(motion.navigator))
        return choice;
    if (motion.navigator == 0 || motion.navigator > state.paths.size())
        return choice;
    auto& path = state.paths[motion.navigator - 1];
    if (path.kind != movement::navigator_kind_waypoint_path || path.goal == 0)
        return choice;
    if (!Setup::fixed_goal(state.goal_owner(path.goal).kind))
        return choice;
    auto* move = movement_class(state, motion.movement_class);
    if (!move)
        return choice;
    const auto* definition = unit_definition(owner, unit);
    const auto* seat = unit_owner(owner, unit);
    if (!definition || !seat)
        records::not_implemented("search unit");
    choice.definition = definition;
    choice.seat = seat;
    choice.footprint_class = move;
    choice.class_grid =
        &state.passability.grids[static_cast<size_t>(move - state.movement.classes)];
    // The search word names the path. The following word names its goal.
    choice.goal = motion.navigator;
    choice.navigator = path.goal;
    choice.path = &path;
    return choice;
}

void bind_seat_search(Setup& active) {
    if (!active.env.units || active.env.unit_count <= 0)
        records::not_implemented("search units");
    active.search_nodes.resize(sim::map::PathNodes::limit);
    active.search_heap.resize(sim::map::PathNodes::limit);
    active.searches.nodes = active.search_nodes;
    active.searches.heap = active.search_heap;
    for (int32_t seat = 0; seat < sim::movement::path_search_seats; ++seat) {
        const auto& player = active.game.players[seat];
        active.seat_walks[static_cast<size_t>(seat)] = {player.units_begin, player.units_end, {}};
    }
    auto& caller = active.status.caller;
    caller.units = {active.env.units, active.env.units + active.env.unit_count - 1};
    caller.context = &active;
    caller.resolve = resolve_search_unit;
    caller.prepare = prepare_seat_search;
    caller.path_hooks = active.goals;
    caller.navigator_hooks = active.env.navigator_hooks;
    caller.game = &active.game;
    // A seat's shared budget grows once it holds twenty active paths.
    caller.path_count_limit = 20;
    caller.visit_modulus = active.rules.unit_modulus;
    caller.walks = active.seat_walks;
    caller.held_hooks.context = &active;
    caller.held_hooks.held_call = search_goal_distance;
    active.status.terrain.context = &active;
    active.status.terrain.terrain_class = search_terrain_class;
}

/// Orders and speed limits use the formation scan from the start of this tick.
sim::orders::SquadSlot* formation_slots(Setup& state, const KingdomsPlayer& seat) {
    return seat.squads ? state.formations.movement.at(seat.index).data() : nullptr;
}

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

/// A sliding attack goal takes its pace from the target and its turn rate from the flyer.
sim::orders::FlyingGoalHooks sliding_links(Setup& active) {
    sim::orders::FlyingGoalHooks links{};
    links.context = &active;
    links.unit = [](void* owner, oa_ref32 ref) -> KingdomsUnit& {
        return *match(owner).pieces.hooks.unit_for_ref(owner, ref);
    };
    links.definition = [](void* owner, oa_ref32 ref) -> const KingdomsUnitDef& {
        return match(owner).definitions.at(ref);
    };
    links.motion = [](void* owner, oa_ref32 ref) -> const sim::movement::Motion& {
        return match(owner).motions.at(ref - 1);
    };
    return links;
}

/// Air formations use a seat reference for the same counts ground steering reads.
template <auto Read>
int32_t flight_slot(void* owner, uint32_t ref, uint32_t number) {
    auto* seat = match(owner).activity.player_from_ref(owner, ref);
    if (!seat)
        return Read(nullptr, static_cast<int32_t>(number), nullptr);
    return steering_slot<Read>(owner, seat, static_cast<int32_t>(number));
}

/// Ground steering and class motion consult the same navigator, even after a
/// waypoint has been reached and removed in this tick.
void bind_waypoints(Setup& setup) {
    namespace movement = sim::movement;
    auto& world = setup.walk.world;
    world.motion.orders_when_due = check_motion_route;
    world.motion.piece_world_position = [](void* owner,
                                           sim::map::CellPoint* out,
                                           const KingdomsUnit& carrier,
                                           int32_t index) {
        auto& model = match(owner).announcements.calls;
        *out =
            sim::script::calls::piece_world_position(carrier, model.pieces(owner, carrier), index);
        return out;
    };
    world.motion.piece_orientation =
        [](void* owner, sim::movement::PiecePose* out, const KingdomsUnit& carrier, int32_t index) {
            const auto& model = *match_model(owner, carrier.script_machine).state;
            if (index != -1 && static_cast<size_t>(index) >= model.pieces.size())
                records::not_implemented("carrier piece");
            sim::script::calls::PackedPieceAngles angles{};
            (void)sim::script::calls::pack_piece_angles(
                angles, carrier, model.object, model.pieces.data(), index
            );
            *out = std::bit_cast<sim::movement::PiecePose>(angles);
            return out;
        };
    world.motion.navigator_step = [](void* owner, void* object) {
        auto& state = match(owner);
        if (auto* route = remote_path(object)) {
            movement::path_step_remote(*route, state.slots.at(route->unit));
            return;
        }
        if (auto* flight = flight_pose(object)) {
            const auto& actor = state.slots.at(flight->unit);
            const auto* cell = linked_cell(state, actor.grid_cell);
            if (!cell)
                records::not_implemented("flight grid cell");
            struct Sample {
                Setup& state;
                movement::FlyerPrefix& flight;
                oa_ref32 goal;
            } sample{state, *flight, flight->goal};
            sim::map::TrackHooks track{};
            track.context = &sample;
            track.write_point = [](void* context, sim::map::CellPoint& point) {
                auto& entry = *static_cast<Sample*>(context);
                auto& nav = entry.state.env.navigator_hooks;
                nav.sample_goal(nav.context, entry.goal, &point);
            };
            track.cruise_kind = [](void* context) {
                auto& entry = *static_cast<Sample*>(context);
                return static_cast<int32_t>(entry.state.goal_owner(entry.goal).kind);
            };
            track.hold_heading = [](void* context, uint16_t* heading) {
                auto& entry = *static_cast<Sample*>(context);
                auto& active = entry.state;
                if (active.goal_owner(entry.goal).kind == sim::orders::seek_kind) {
                    const auto seek = active.read_goal<sim::orders::SeekGoal>(entry.goal);
                    uint16_t bearing{};
                    const auto held =
                        sim::orders::air_goal_heading(seek, bearing, sliding_links(active));
                    std::memcpy(heading, &bearing, sizeof bearing);
                    return held;
                }
                if (active.goal_owner(entry.goal).kind != sim::orders::flying_target_kind)
                    records::not_implemented("flight goal heading");
                const auto goal = active.read_goal<movement::VtolGoal>(entry.goal);
                const auto* actor = active.pieces.hooks.unit_for_ref(&active, goal.unit);
                const auto* target =
                    goal.target ? active.pieces.hooks.unit_for_ref(&active, goal.target) : nullptr;
                uint16_t angle{};
                std::memcpy(&angle, heading, sizeof angle);
                movement::VtolGoalHooks steering{};
                steering.context = &active;
                steering.sweet_spot = [](void* owner,
                                         const KingdomsUnit& subject,
                                         movement::WorldPoint& out) {
                    auto& calls = match(owner).announcements;
                    const auto pieces = calls.calls.pieces(calls.calls.context, subject);
                    out = sim::script::calls::sim_query_sweet_spot(subject, pieces, calls.scripts);
                };
                const auto result =
                    movement::sim_pick_goal_heading(goal, actor, target, angle, steering);
                std::memcpy(heading, &angle, sizeof angle);
                return result;
            };
            track.notice = [](void* context, const KingdomsUnit& unit) {
                auto& entry = *static_cast<Sample*>(context);
                auto& goals = entry.state.goals;
                return goals.goal_accepts(goals.context, entry.goal, &unit);
            };
            track.emit_notice = [](void* context, int32_t code) {
                auto& entry = *static_cast<Sample*>(context);
                auto& nav = entry.state.env.navigator_hooks;
                nav.mark_goal(nav.context, entry.goal, static_cast<uint32_t>(code));
            };
            track.notice_done = [](void* context) {
                auto& entry = *static_cast<Sample*>(context);
                auto& goals = entry.state.goals;
                return goals.goal_finished(goals.context, entry.goal);
            };
            track.release = [](void* context, int32_t ref) {
                auto& entry = *static_cast<Sample*>(context);
                const auto& mover = entry.state.slots.at(entry.flight.unit);
                const auto nav = entry.state.motions.at(mover.motion - 1).navigator;
                entry.state.order_queue.hooks.bind_goal(
                    &entry.state, nav, static_cast<oa_ref32>(ref)
                );
            };
            const auto& motion = state.motions.at(actor.motion - 1);
            const auto& def = state.definitions.at(actor.def);
            if (auto* local = state.env.motion.local_flyer(motion.navigator))
                movement::path_step_local_vtol(
                    *local, motion, state.game, actor, def, cell->area_high_height, track
                );
            else
                movement::path_refresh_vtol(
                    *flight, state.game, actor, def, cell->area_high_height, track
                );
            return;
        }
        auto& path = ground_path(object);
        const auto& unit = state.slots.at(path.unit);
        movement::path_poll_path_goal(
            path,
            state.game,
            state.clock.generator,
            state.active_paths,
            state.motions.at(unit.motion - 1),
            state.definitions.at(unit.def),
            state.game.players[unit.seat_byte],
            {state.env.units, state.env.map.units_end},
            state.goals,
            state.env.navigator_hooks
        );
    };
    world.motion.navigator_query = [](void*, void* object) {
        if (auto* route = remote_path(object))
            return movement::path_remote_ready(*route);
        if (const auto* flight = flight_pose(object))
            return movement::path_flyer_has_goal(*flight);
        return movement::path_has_waypoints(ground_path(object));
    };
    world.motion.navigator_aim = [](void*,
                                    void* object,
                                    sim::map::CellPoint* goal,
                                    sim::map::CellPoint* desired,
                                    uint16_t* heading) {
        const auto* flight = flight_pose(object);
        if (!flight)
            records::not_implemented("flying navigator pose");
        int32_t position[3]{}, delta[3]{};
        movement::path_copy_vtol_pose(
            std::bit_cast<movement::VtolNavigator>(*flight), position, delta, *heading
        );
        *goal = {position[0], position[1], position[2]};
        *desired = {delta[0], delta[1], delta[2]};
    };
    auto& steering = world.ground;
    steering.context = &setup;
    steering.clear_weapon_busy = [](void* owner, KingdomsUnit* actor, int32_t slot) {
        sim::combat::sim_clear_weapon_busy(
            *actor, static_cast<uint8_t>(slot), {owner, clear_target}
        );
    };
    steering.play_and_post =
        [](void* owner, oa_ref32 ref, const char* name, int32_t arg, int32_t immediate) {
            match(owner).activity.start_script(owner, ref, name, arg, immediate);
        };
    steering.post_script_event = [](void* owner, KingdomsUnit* actor, const char* name) {
        auto& active = match(owner);
        sim::script::machine::post_script_event(
            match_unit_ref(active, *actor),
            active.walk_state.names(*actor),
            name,
            active.order_queue.hooks
        );
    };
    steering.scaled_speed_limit = [](void* owner, KingdomsUnit* unit, int32_t* out) {
        const auto flags = match(owner).motions.at(unit->motion - 1).flags;
        *out = sim::orders::sim_vtol_piece_extent(*unit, *unit_definition(owner, *unit), flags);
        return out;
    };
    steering.goal_present = [](void*, const movement::LiveNavigator& navigator) {
        if (auto* route = remote_path(navigator.object))
            return static_cast<int32_t>(movement::path_remote_ready(*route));
        return static_cast<int32_t>(movement::path_has_waypoints(ground_path(navigator.object)));
    };
    steering.terrain_enabled = [](void*, const movement::LiveNavigator& navigator) {
        if (auto* route = remote_path(navigator.object))
            return movement::path_remote_extra(*route);
        return movement::path_is_held(ground_path(navigator.object));
    };
    steering.terrain_present = steering_slot<sim::orders::sim_slot_occupied>;
    steering.terrain_ground = steering_slot<sim::orders::sim_ground_top_speed>;
    steering.terrain_water = steering_slot<sim::orders::sim_floater_top_speed>;
    steering.terrain_factor = [](void*, const movement::LiveNavigator& navigator, int32_t* out) {
        if (auto* route = remote_path(navigator.object))
            movement::path_copy_remote_dword(*route, *out);
        else
            movement::path_clear_dword(*out);
        return out;
    };
    steering.read_route = [](void*,
                             const movement::LiveNavigator& navigator,
                             movement::RouteSpan* out,
                             int32_t count) {
        // The second query asks for three points into an area overlapping
        // the first pair. Both queries aim from the first to the second, and
        // the three-point query also keeps the point after that aim.
        std::array<int32_t, 9> points{};
        if (count < 2 || count > 3)
            records::not_implemented("steering span");
        if (auto* route = remote_path(navigator.object))
            movement::path_expand_remote_points(*route, points.data(), count);
        else
            movement::path_expand_waypoints(ground_path(navigator.object), points.data(), count);
        out->from = {points[0], points[1], points[2]};
        out->to = {points[3], points[4], points[5]};
        out->after = count == 3 ? movement::WorldPoint{points[6], points[7], points[8]} : out->to;
    };
    steering.toggle_activity = [](void* owner, KingdomsUnit* unit, int32_t kind, int32_t mode) {
        sim::orders::net_send_unit_activity(
            *unit, static_cast<uint32_t>(kind), static_cast<uint32_t>(mode), match(owner).activity
        );
    };
}

void sleep_order(void* owner, sim::orders::KingdomsOrder& order, int32_t ticks) {
    sim::orders::sim_sleep_piece(order, static_cast<uint32_t>(ticks), match(owner).game);
}

void clear_order_goal(void* owner, sim::orders::KingdomsOrder& order, int32_t value) {
    sim::orders::sim_replace_bound_object(
        order, static_cast<uint32_t>(value), match(owner).order_queue
    );
}

/// Construction uses the same scripts, terrain and occupancy as placement.
void bind_build_completion(Setup& state, sim::orders::ConstructionHooks& calls) {
    namespace orders = sim::orders;
    calls.context = &state;
    calls.definition_of = unit_definition;
    calls.seat_of = unit_owner;
    calls.set_activity = [](void* owner, KingdomsUnit& builder, uint32_t mask, uint32_t value) {
        orders::net_send_unit_activity(builder, mask, value, match(owner).activity);
    };
    calls.build_ids = build_ids;
    calls.carry_link = [](void* owner,
                          KingdomsUnit& child,
                          KingdomsUnit* parent,
                          int32_t piece,
                          int32_t mode,
                          int32_t play) {
        auto& ground = match(owner).walk.world.ground;
        ground.send_carry_link(ground.carry, child, parent, piece, mode, play);
    };
    calls.send_complete = state.env.calls.send_build_complete;
}

/// The three references on a type use the live spell table.
const KingdomsWeapon& order_spell(void* owner, oa_ref32 ref) {
    const auto* spell = sim::combat::weapon_from(match(owner).shot_env.weapons, ref);
    if (!spell)
        records::not_implemented("order spell");
    return *spell;
}

void bind_slot_changes(sim::orders::GroundOrderHooks& hooks) {
    hooks.reach_slot = [](void* context, KingdomsUnit& unit, KingdomsUnit& other, uint32_t slot) {
        return sim::combat::sim_slot_target_range(match(context).announcements, unit, other, slot);
    };
    hooks.reach_other =
        [](void* context, KingdomsUnit& unit, KingdomsUnit& other, uint32_t slot) -> int32_t {
        return sim::combat::sim_slot_inside_minimum_range(
            match(context).shot_env.weapons, unit, other, slot
        );
    };
    hooks.clear_weapon_busy = [](void* owner, KingdomsUnit& actor, uint8_t slot) {
        sim::combat::sim_clear_weapon_busy(actor, slot, {owner, clear_target});
    };
    hooks.set_weapon_busy = [](void* owner, KingdomsUnit& actor, uint8_t slot) {
        sim::combat::sim_set_weapon_busy(actor, slot, {owner, clear_target});
    };
}

void refresh_structure(void* owner, KingdomsUnit& actor) {
    auto& active = match(owner);
    sim::orders::OrderEnv env{};
    env.random_state = active.env.draw_state;
    auto& hooks = env.hooks;
    hooks.context = owner;
    bind_slot_changes(hooks);
    hooks.current_target = active.announcements.calls.weapon_target;
    sim::orders::sim_refresh_building_weapons(env, actor, *unit_definition(owner, actor));
}

/// Apply a local hit through the shared combat and record services.
void submit_local_hit(
    void* owner,
    KingdomsUnit& builder,
    KingdomsUnit& subject,
    int32_t amount,
    int32_t kind,
    int32_t heading
) {
    match(owner).shot_env.calls.submit_hit(owner, &builder, subject, amount, kind, heading);
}

/// Complete the builder's current product, including cancellation.
void complete_product(void* owner, KingdomsUnit* builder, KingdomsUnit* subject, int32_t mode) {
    sim::orders::ConstructionEnv completion{};
    bind_build_completion(match(owner), completion.hooks);
    sim::orders::sim_finish_construction(builder, subject, mode, completion);
}

/// Charge the worker's seat and send completion or reclaim through the match.
int32_t advance_construction(void* owner, KingdomsUnit& worker, KingdomsUnit& target, float work) {
    auto& state = match(owner);
    auto& pool = state.pools.at(unit_owner(owner, worker)->float_object - 1);
    sim::orders::BuildTransitions transitions{};
    transitions.context = owner;
    transitions.finish =
        [](void* context, KingdomsUnit& builder, KingdomsUnit& subject, int32_t mode) {
            complete_product(context, &builder, &subject, mode);
        };
    transitions.damage = submit_local_hit;
    const auto remaining = target.build_remaining;
    const auto& type = *unit_definition(owner, target);
    const auto changed =
        sim::orders::sim_advance_build_remaining(worker, target, work, type, pool, transitions);
    if (state.presenting && remaining == 1.0f && target.build_remaining < remaining) {
        *state.report << "Construction slot " << target.slot_index << " " << type.unitname
                      << " XYZ " << target.pos_x << ',' << target.pos_y << ',' << target.pos_z
                      << " by slot " << worker.slot_index << " remaining " << target.build_remaining
                      << " at tick " << state.game.sim_tick << '\n';
    }
    return changed;
}

/// Fixed flight destinations construct an empty unit callback.
sim::movement::GoalHooks point_links() {
    namespace orders = sim::orders;
    namespace movement = sim::movement;
    movement::GoalHooks links{};
    links.link_make =
        [](void*, movement::AirborneLink* link, KingdomsUnit* target, uint32_t extra) {
            if (target)
                records::not_implemented("flying target list");
            orders::make_unit_link(*link, 0, nullptr, 0, extra);
        };
    return links;
}

/// An aircraft following a live unit holds a link in the order queue's goal store.
struct FlightLink {
    Setup& active;
    uint8_t* bytes{};

    sim::movement::GoalHooks hooks() {
        auto links = point_links();
        links.context = this;
        links.link_rebind = [](void* owner,
                               sim::movement::AirborneLink* link,
                               KingdomsUnit* subject) {
            auto& bound = *static_cast<FlightLink*>(owner);
            const auto offset = static_cast<size_t>(bound.bytes - bound.active.goal_bytes.data());
            const auto token = static_cast<oa_ref32>(offset / sim::orders::goal_slot_bytes + 1);
            sim::orders::rebind_flying_goal_link(bound.active.order_queue, token, *link, subject);
        };
        return links;
    }
};

/// Construction and transport failures both respect the local chat level.
void unit_chatter(void* owner, KingdomsUnit& actor, const char* key) {
    auto& active = match(owner);
    sim::orders::sim_send_local_unit_chat(
        active.game, actor, key, active.options.chat_level, active.pieces.hooks
    );
}

/// Flying builders and carriers both test the cells under the incoming unit.
int32_t check_landing_cells(
    void* owner,
    const KingdomsUnitDef& def,
    int32_t allowed,
    uint32_t cells,
    int32_t mode,
    int32_t moving
) {
    auto& active = match(owner);
    const auto& yard = active.types.units.at(def.id).assets.yard;
    int32_t height{};
    return sim::map::map_test_move_cells(
        def,
        yard.data(),
        static_cast<uint16_t>(allowed),
        cells,
        mode,
        moving,
        height,
        active.env.map,
        active.env.footprint
    );
}

/// Draws the construction spark at one end of a builder's energy beam.
void emit_build_effect(void* owner, uint32_t machine, int32_t direction, int32_t sequence) {
    auto& active = match(owner);
    effects::EffectRecords<effects::EnergyEmitter> emitters{};
    emitters.context = owner;
    emitters.resolve = [](void* context, oa_ref32 ref) -> effects::EnergyEmitter& {
        return match(context).build_slots.at(ref - 1).emitter;
    };
    effects::EffectRecords<const KingdomsUnitDef> definitions{};
    definitions.context = owner;
    definitions.resolve = active.alerts.definition;
    effects::EffectRecords<const KingdomsSide> sides{};
    sides.context = owner;
    sides.resolve = active.alerts.side;
    const auto& model = active.models.at(machine - 1).state->object;
    if (model.build_emitter && !active.energy.free_head) {
        const auto& emitter = emitters.at(model.build_emitter);
        if (emitter.live < emitter.capacity) {
            effects::ParticleStore<effects::EnergyParticle, effects::EnergyNode> pool{
                active.sparks, 0, static_cast<uint32_t>(active.sparks.size())
            };
            reserve_particle_node(pool, active.sparks, Setup::model_count);
            active.energy.free_head = pool.free_head;
        }
    }
    effects::render_emit_side_particle_burst(
        model,
        emitters,
        active.energy,
        definitions,
        sides,
        static_cast<uint8_t>(direction),
        static_cast<oa_ref32>(sequence)
    );
}

sim::movement::UnitLinks flight_links(void* owner, KingdomsUnit& actor) {
    sim::movement::UnitLinks links{};
    links.definition = unit_definition(owner, actor);
    links.seat = unit_owner(owner, actor);
    links.motion = &match(owner).motions.at(actor.motion - 1);
    return links;
}

void flight_altitude(void* owner, sim::orders::OrderTarget& goal, int32_t height) {
    auto& active = match(owner);
    sim::orders::air_goal_set_altitude(
        goal, static_cast<int16_t>(height), active.game, active.plots
    );
}

/// Starts flight for both construction orders and navigation orders.
void begin_order_flight(
    void* owner, KingdomsUnit& actor, sim::orders::KingdomsOrder&, int32_t third, int32_t fourth
) {
    auto& active = match(owner);
    auto& world = active.walk.world;
    auto& motion = active.motions.at(actor.motion - 1);
    const auto links = flight_links(owner, actor);
    sim::movement::sim_begin_flight(
        actor, 0, third, fourth, &motion, active.game, links, world.motion, world.ground
    );
}

/// Measures the bearing from a flyer to its next destination.
uint32_t flight_heading(void*, const sim::map::CellPoint& from, const sim::map::CellPoint& to) {
    return static_cast<uint32_t>(sim::movement::sim_heading_between_points(from, to));
}

sim::orders::KingdomsOrder* take_match_order(void* owner, uint32_t bytes) {
    if (bytes != sizeof(sim::orders::KingdomsOrder))
        records::not_implemented("match order size");
    return &sim::orders::order_store_take(match(owner).order_queue);
}

enum class ConstructionKind { mobile, flying, flying_help, help, building, repair };

int32_t construction_order(
    Setup& state,
    KingdomsUnit& unit,
    sim::orders::KingdomsOrder& order,
    uint32_t flags,
    ConstructionKind kind
) {
    namespace orders = sim::orders;
    orders::ConstructionEnv env{};
    env.game = &state.game;
    env.unit_defs = state.env.defs;
    env.feature_defs = state.env.map.features;
    env.plots = state.env.plots;
    env.map_world = state.env.map;
    env.footprint = state.env.footprint;
    env.random_state = state.env.draw_state;
    auto& calls = env.hooks;
    bind_build_completion(state, calls);
    calls.unit_at = state.pieces.hooks.unit_for_ref;
    calls.unit_chatter = unit_chatter;
    calls.script_index = state.pieces.hooks.script_id_by_name;
    calls.clear_bound = clear_order_goal;
    calls.sleep_order = sleep_order;
    calls.clear_weapon = [](void* owner, KingdomsUnit& actor, uint32_t slot) {
        sim::combat::sim_clear_weapon_busy(
            actor, static_cast<uint8_t>(slot), {owner, clear_target}
        );
    };
    calls.pool_of = [](void* owner, const KingdomsPlayer& seat) {
        return seat.float_object ? &match(owner).pools.at(seat.float_object - 1) : nullptr;
    };
    if ((kind == ConstructionKind::building || kind == ConstructionKind::mobile) &&
        order.count > 0 && order.count < state.env.def_count)
        env.yard = state.types.units.at(state.env.defs[order.count].id).assets.yard.data();
    calls.snap_position = [](void* owner, const KingdomsUnitDef& def, sim::map::CellPoint& pos) {
        sim::map::CellHeightHooks heights{};
        heights.context = owner;
        heights.footprint_height = [](void* context, const KingdomsUnitDef* type, uint32_t cell) {
            auto& active = match(context);
            const auto& yard = active.types.units.at(type->id).assets.yard;
            return sim::map::map_footprint_base_height(*type, yard.data(), cell, active.env.map);
        };
        sim::map::map_snap_immobile_to_cell(def, pos.x, pos.y, pos.z, heights);
    };
    calls.place_unit = [](void* owner, const orders::PlaceCall& call) {
        return units::sim_place_unit(
            match(owner).env,
            call.seat,
            call.type,
            call.pos_x,
            call.pos_y,
            call.pos_z,
            static_cast<int32_t>(call.zero_a),
            call.one_a,
            call.zero_b,
            static_cast<int32_t>(call.one_b),
            static_cast<int32_t>(call.zero_c)
        );
    };
    calls.rebind = [](void* owner, orders::KingdomsOrder& piece, KingdomsUnit* target) {
        orders::order_rebind_target(piece, target, match(owner).order_queue);
    };
    calls.queue_script = [](void* owner, const orders::ScriptCall& call) {
        orders::order_issue_built(
            call.index,
            static_cast<int32_t>(call.one),
            *call.subject,
            call.builder,
            nullptr,
            static_cast<int32_t>(call.extra[1]),
            static_cast<int32_t>(call.extra[2]),
            static_cast<int32_t>(call.extra[3]),
            static_cast<int32_t>(call.extra[4]),
            nullptr,
            nullptr,
            match(owner).order_queue
        );
    };
    calls.motion_flags = [](void* owner, const KingdomsUnit& actor) {
        return match(owner).motions.at(actor.motion - 1).flags;
    };
    calls.heading_between =
        [](void*, const sim::map::CellPoint& from, const sim::map::CellPoint& to) {
            return static_cast<uint16_t>(sim::movement::sim_heading_between_points(from, to));
        };
    calls.allocate_order = take_match_order;
    calls.fill_order = [](void* owner,
                          orders::KingdomsOrder& made,
                          uint8_t kind,
                          KingdomsUnit* target,
                          uint16_t heading) {
        orders::order_construct(
            made, kind, target, nullptr, heading, 0, 0, 0, 0, 0, 0, 0, 0, match(owner).order_queue
        );
    };
    calls.attach_order = [](void* owner, KingdomsUnit& builder, orders::KingdomsOrder* made) {
        orders::order_queue_at_head(builder, made, match(owner).order_queue);
    };
    calls.start_building =
        [](void* owner, KingdomsUnit& builder, orders::KingdomsOrder& piece, uint32_t delta) {
            orders::sim_script_start_building(
                builder, piece, static_cast<uint16_t>(delta), match(owner).order_queue
            );
        };
    calls.advance_build = advance_construction;
    calls.emit_effect = emit_build_effect;
    calls.run_script = [](void* owner, KingdomsUnit& builder, const char* name) {
        match(owner).activity.start_script(owner, builder.script, name, 0, 1);
    };
    calls.store_cell =
        [](void* owner, orders::KingdomsOrder& piece, uint32_t origin, uint32_t footprint) {
            orders::order_attach_rect(piece, origin, footprint, match(owner).order_queue);
        };
    calls.retarget = [](void* owner, orders::KingdomsOrder& piece, uint8_t kind) {
        orders::order_set_kind(piece, kind, match(owner).order_queue);
    };
    calls.can_help_build = state.pieces.choice.can_help_build;
    calls.can_build_mobile = [](void* owner, KingdomsUnit& actor, KingdomsUnit& target) -> int32_t {
        return match(owner).pieces.choice.can_help_build(owner, actor, target);
    };
    calls.can_repair = state.pieces.choice.can_repair;
    if (kind == ConstructionKind::flying_help) {
        auto help = state.named_build;
        help.unit_from_ref = calls.unit_at;
        help.chatter = calls.unit_chatter;
        help.clear_subject = [](void* owner, orders::KingdomsOrder& piece, int32_t) {
            orders::order_rebind_target(piece, nullptr, match(owner).order_queue);
        };
        help.begin_query = calls.can_build_mobile;
        help.run_script = [](void* owner,
                             KingdomsUnit& actor,
                             const char* name,
                             int32_t callback,
                             int32_t immediate) {
            match(owner).activity.start_script(owner, actor.script, name, callback, immediate);
        };
        help.begin_flight = begin_order_flight;
        help.set_goal_heading = [](void*, void* goal, uint16_t heading) {
            orders::air_goal_set_bearing(*static_cast<orders::OrderTarget*>(goal), heading);
        };
        help.notify_unit = state.activity.walk_callbacks;
        help.heading_between = flight_heading;
        help.turn_toward = calls.start_building;
        help.advance_build = calls.advance_build;
        help.step_script =
            [](void* owner, KingdomsUnit& actor, int32_t direction, int32_t sequence) {
                emit_build_effect(owner, actor.script_machine, direction, sequence);
            };
        help.queue_park = [](void* owner, const orders::ParkCall& call) {
            orders::order_issue_built(
                call.index,
                call.one,
                *call.target,
                nullptr,
                nullptr,
                call.distance,
                call.tail_0,
                call.tail_1,
                call.tail_2,
                nullptr,
                nullptr,
                match(owner).order_queue
            );
        };
        return orders::sim_order_vtol_mobile_build(
            unit,
            order,
            flags,
            unit.held_altitude,
            state.game,
            *env.random_state,
            state.order_queue,
            help
        );
    }
    if (kind == ConstructionKind::repair) {
        calls.advance_repair = [](void* owner,
                                  KingdomsUnit& builder,
                                  KingdomsUnit& target,
                                  float amount,
                                  uint32_t charge) {
            return match(owner).walk_state.repair(
                builder, target, amount, static_cast<uint8_t>(charge)
            );
        };
        return orders::sim_order_repair(unit, order, flags, env);
    }
    calls.count_type = [](void* owner, uint8_t seat, uint16_t type) {
        auto& active = match(owner);
        return static_cast<uint32_t>(sim::ai::knowledge::sim_live_type_count(
            active.game, active.knowledge.at(seat).value(), type
        ));
    };
    calls.allow_type = [](void* owner, uint8_t seat, uint16_t type, uint32_t count) {
        auto& active = match(owner);
        return static_cast<uint32_t>(
            active.env.calls.seat_type_limit(owner, seat, type, static_cast<int32_t>(count))
        );
    };
    if (kind == ConstructionKind::flying) {
        orders::SeatEnv flight{};
        flight.random_state = env.random_state;
        flight.queue = state.order_queue;
        flight.goal_hooks = point_links();
        flight.class_hooks = state.walk.world.motion;
        flight.ground_hooks = state.walk.world.ground;
        flight.links.definition = unit_definition(&state, unit);
        flight.links.seat = unit_owner(&state, unit);
        auto& hooks = flight.hooks;
        hooks.context = &state;
        hooks.motion_from = [](void* owner, uint32_t ref) {
            return &match(owner).motions.at(ref - 1);
        };
        if (unit.motion)
            flight.links.motion = hooks.motion_from(&state, unit.motion);
        hooks.script_id = calls.script_index;
        hooks.follow_near = [](void*,
                               KingdomsUnit& actor,
                               orders::KingdomsOrder& piece,
                               int32_t limit) {
            return orders::sim_mark_unless_script_bit(actor, piece, static_cast<uint32_t>(limit));
        };
        hooks.attach_goal = flight.queue.hooks.replace_goal;
        hooks.start_line = state.activity.start_script;
        hooks.cell_open = check_landing_cells;
        hooks.prepare_site = calls.snap_position;
        hooks.place_unit = [](void* owner,
                              uint8_t seat,
                              uint16_t type,
                              int32_t x,
                              int32_t y,
                              int32_t z,
                              int32_t selector,
                              int32_t merge,
                              int32_t slot,
                              int32_t gate,
                              int32_t pool) -> oa_ref32 {
            auto& active = match(owner);
            auto* placed = units::sim_place_unit(
                active.env,
                seat,
                type,
                x,
                y,
                z,
                selector,
                static_cast<uint32_t>(merge),
                static_cast<uint32_t>(slot),
                gate,
                pool
            );
            return placed ? match_unit_ref(active, *placed) : 0;
        };
        hooks.rebind = [](void* owner, orders::KingdomsOrder& piece, uint32_t ref) {
            auto& active = match(owner);
            auto* target = ref ? active.pieces.hooks.unit_for_ref(owner, ref) : nullptr;
            orders::order_rebind_target(piece, target, active.order_queue);
        };
        hooks.blocked_count = calls.count_type;
        hooks.report_blocked = [](void* owner, uint8_t seat, uint16_t type, uint32_t count) {
            return match(owner).env.calls.seat_type_limit(
                owner, seat, type, static_cast<int32_t>(count)
            );
        };
        hooks.clear_weapons = [](void* owner, KingdomsUnit& actor, int32_t slot) {
            match(owner).walk.world.ground.clear_weapon_busy(owner, &actor, slot);
        };
        hooks.advance_build = calls.advance_build;
        hooks.emit_spark = calls.emit_effect;
        hooks.say = calls.unit_chatter;
        hooks.definition_of = state.sight.definition;
        hooks.definition_at = [](void* owner, uint32_t, int32_t index) {
            auto& active = match(owner);
            return active.sight.definition(owner, static_cast<uint32_t>(index));
        };
        hooks.unit_from = calls.unit_at;
        hooks.player_from = flight.queue.hooks.player_from_ref;
        hooks.pool_from = [](void* owner, uint32_t ref) -> const KingdomsPlayerPool* {
            return &match(owner).pools.at(ref - 1);
        };
        return orders::sim_order_vtol_build(unit, order, flags, state.game, flight);
    }
    if (kind == ConstructionKind::building) {
        orders::FactoryHooks factory{};
        factory.context = &state;
        factory.refresh_weapons = refresh_structure;
        factory.carry = calls.carry_link;
        factory.complete =
            [](void* owner, KingdomsUnit& builder, KingdomsUnit* product, int32_t mode) {
                complete_product(owner, &builder, product, mode);
                auto& active = match(owner);
                if (!product || !active.picture)
                    return;
                const auto slot = product->slot_index;
                if (active.picture->view_unit == slot && product->build_remaining == 0 &&
                    (product->flags & OA_KINGDOMS_UNIT_ALIVE)) {
                    *active.report << "Factory slot " << builder.slot_index << " completed slot "
                                   << slot << ".\n";
                }
            };
        factory.damage = submit_local_hit;
        factory.query_piece = [](void* owner, KingdomsUnit& builder) {
            auto& scripts = match(owner).announcements.scripts;
            int32_t piece = -1;
            scripts.query_script(
                scripts.context, builder.script, "QueryBuildInfo", &piece, nullptr, nullptr, nullptr
            );
            return piece;
        };
        factory.position = [](void* owner, KingdomsUnit& builder, int32_t piece) {
            sim::map::CellPoint point{};
            return *match(owner).walk.world.motion.piece_world_position(
                owner, &point, builder, piece
            );
        };
        factory.nano_piece = [](void* owner, KingdomsUnit& builder) {
            auto& a = match(owner).announcements;
            (void)sim::script::calls::sim_query_nano_piece(
                builder, a.calls.pieces(owner, builder), a.scripts
            );
        };
        return orders::audio_chatter_for_construction(
            unit, order, flags, env, state.order_queue, factory
        );
    }
    return kind == ConstructionKind::help ? orders::sim_order_mobile_build(unit, order, flags, env)
                                          : orders::sim_order_build(unit, order, flags, env);
}

sim::orders::FormationView formation_view(Setup& state, const KingdomsUnit& unit) {
    const auto* seat = unit_owner(&state, unit);
    return {
        seat,
        formation_slots(state, *seat),
        unit_definition(&state, unit),
        state.formations.order(unit.node_list)
    };
}

namespace remote = sim::core::remote;

/// Keeps single-bit and wider reads at one bounded position, including the
/// final partial word of a record.
remote::BitCursor stream_cursor(oa::netgame::BitReader& reader) {
    return {
        .stream = &reader, .single_bit = [](void* source) -> uint32_t {
            return oa::netgame::bit_reader_read_bit(static_cast<oa::netgame::BitReader*>(source));
        }
    };
}

uint32_t stream_field(void*, remote::BitCursor& cursor, int32_t width) {
    return oa::netgame::bit_reader_read(static_cast<oa::netgame::BitReader*>(cursor.stream), width);
}

remote::MapCoordBits coordinate_bits(const KingdomsGame& game) {
    return {game.map_bits_x, game.map_bits_y};
}

/// Reads an unsigned bit field from a network bit reader.
uint32_t read_stream_bits(void*, void* stream, int32_t width) {
    return oa::netgame::bit_reader_read(
        static_cast<oa::netgame::BitReader*>(stream), static_cast<unsigned>(width)
    );
}

/// Resolves a remote flying navigator in the match's combined path ranges.
sim::movement::RemoteFlyer*
remote_flight_in(const sim::core::units::MotionStore& store, oa_ref32 ref) {
    const auto base = store.paths.size() + store.remote_paths.size() + store.local_flyers.size();
    return ref > base ? &store.remote_flyers[ref - base - 1] : nullptr;
}

/// Consumes a flying unit's movement delta for a slot this machine does not hold.
void read_discarded_flyer(void*, oa::netgame::BitReader& reader) {
    sim::movement::RemoteFlyer scratch{};
    sim::movement::NavigatorHooks nav{};
    nav.read_bits = [](void*, void* stream, int32_t width) {
        return static_cast<int32_t>(read_stream_bits(nullptr, stream, width));
    };
    nav.release_goal_link = [](void*, void*) {};
    nav.read_goal_b = [](void*, void* stream, void*) {
        sim::orders::SeekGoal goal{};
        sim::orders::PlacementHooks place{};
        place.read_bits = read_stream_bits;
        (void)sim::orders::seek_goal_unpack_free(goal, stream, place);
    };
    auto goals = point_links();
    goals.read_bits = read_stream_bits;
    (void)sim::movement::path_read_remote_vtol(scratch, &reader, nav, goals);
}

/// Apply the remote navigator's point and motion fields without disturbing
/// the owning unit or the active goal.
void read_owner_path(void* owner, KingdomsUnit& unit, oa::netgame::BitReader& reader) {
    auto& active = *static_cast<OwnerStream*>(owner);
    auto& store = active.env.motion;
    auto& motion = store.blocks[unit.motion - 1];
    if (auto* flight = remote_flight_in(store, motion.navigator)) {
        namespace orders = sim::orders;
        auto fresh = orders::take_flying_goal(&active.goal_store);

        struct GoalBinding {
            OwnerStream& stream;
            oa_ref32 token{};
        } binding{active, fresh.token};

        auto goal_hooks = point_links();
        goal_hooks.context = &binding;
        goal_hooks.link_rebind = [](void* context,
                                    sim::movement::AirborneLink* link,
                                    KingdomsUnit* subject) {
            auto& bound = *static_cast<GoalBinding*>(context);
            orders::rebind_flying_goal_link(bound.stream.order_queue, bound.token, *link, subject);
        };
        records::FlyerGoalHooks hooks{};
        hooks.context = owner;
        hooks.drop = [](void* context, oa_ref32 goal, uint8_t release) {
            if (!release)
                return;
            auto& state = *static_cast<OwnerStream*>(context);
            state.order_queue.hooks.release_goal(state.order_queue.hooks.context, goal, 1);
            orders::goal_store_release(state.goal_store, goal);
        };
        orders::SeekGoal sliding{};
        const auto links =
            sim::core::walk::motion_links(unit, active.env.defs[unit.def], &motion, active.walk);
        const bool ok = records::net_read_unit_child_bits(
            *flight,
            unit,
            motion,
            *active.env.game,
            links,
            {active.env.units, active.env.map.units_end},
            {fresh.token, &fresh.goal, &sliding},
            reader,
            hooks,
            goal_hooks,
            active.walk.world.motion
        );
        const oa_ref32 unit_ref = active.env.game->unit_array_begin +
                                  static_cast<oa_ref32>(unit.slot_index * sizeof(KingdomsUnit));
        // Navigators carry a slot. Orders and their goals address the packed unit pool.
        if (!flight->prefix.goal) {
            orders::goal_store_release(active.goal_store, fresh.token);
        } else if (sliding.owner.kind == orders::seek_kind) {
            sliding.unit = unit_ref;
            std::memcpy(active.goal_store.slot(fresh.token), &sliding, sizeof sliding);
        } else {
            fresh.goal.unit = unit_ref;
            fresh.goal.owner = {orders::flying_target_kind, 0};
        }
        if (!ok)
            active.load_failure = "network flight goal";
        return;
    }
    auto& route = store.remote_paths[motion.navigator - store.paths.size() - 1];
    remote::RemotePath points{};
    static_assert(std::size(points.points) == sim::movement::path_remote_points);
    for (size_t i = 0; i < std::size(points.points); ++i)
        points.points[i] = {route.points[i].x, route.points[i].z};
    remote::MotionMarks marks{};
    marks.mode = motion.flags;
    marks.mark = static_cast<uint16_t>(motion.rest_heading);
    auto cursor = stream_cursor(reader);
    remote::sim_unpack_motion_bits(
        points, unit, marks, cursor, coordinate_bits(*active.env.game), {owner, stream_field}
    );
    if (oa::netgame::bit_reader_overrun(&reader))
        return;
    for (size_t i = 0; i < std::size(points.points); ++i)
        route.points[i] = {points.points[i].x, points.points[i].z};
    route.count = points.count;
    route.spare = points.extra_present;
    route.copied = points.extra_value;
    motion.flags = marks.mode;
    motion.rest_heading = static_cast<int16_t>(marks.mark);
    motion.due = marks.step_hold;
}

/// Prints live units at placement and replay end. A traced network game
/// records each owner update, including those batched in the same datagram.
std::optional<std::size_t> report_units(
    Setup& state, const char* stage, std::ostream& out, const KingdomsPlayer* owner = nullptr
) {
    std::size_t live = 0;
    std::span<const KingdomsUnit> slots = state.slots;
    if (owner) {
        const auto begin = owner->units_begin;
        const auto end = owner->units_end;
        if (!begin || end < begin || end >= slots.size())
            return std::nullopt;
        slots = slots.subspan(begin, end - begin + 1);
    }
    for (const auto& unit : slots) {
        if (!(unit.flags & OA_KINGDOMS_UNIT_ALIVE))
            continue;
        if (!unit.type_index || unit.type_index >= state.env.def_count)
            return std::nullopt;
        ++live;
        out << stage << " slot " << unit.slot_index << " "
            << state.env.defs[unit.type_index].unitname << " #" << unit.type_index << " XYZ "
            << unit.pos_x << ',' << unit.pos_y << ',' << unit.pos_z << " facing " << unit.heading
            << " health " << unit.health;
        if (owner) {
            const auto& seat = *owner;
            if (unit.seat_byte >= OA_KINGDOMS_PLAYER_COUNT || unit.seat_byte != seat.index)
                return std::nullopt;
            const auto pool = seat.float_object;
            if (!pool || pool > state.pools.size())
                return std::nullopt;
            const auto& info = state.info[unit.seat_byte];
            out << " tick " << state.game.sim_tick << " update " << seat.body_tick << " seat "
                << +seat.index << " id " << seat.directplay_id << " status " << +seat.status
                << " group " << seat.group << " colour " << +info.colour << " mana "
                << state.pools[pool - 1].level << " build " << unit.build_remaining << " dying "
                << bool(unit.flags & OA_KINGDOMS_UNIT_DYING) << " selected "
                << bool(unit.flags & sim::orders::k_order_selected);
        }
        if (state.chapter) {
            out << " seat " << +unit.seat_byte;
            auto link = unit.node_list;
            std::size_t count = 0;
            while (link) {
                const auto* order = state.formations.order(link);
                if (!order || ++count > state.nodes.size())
                    return std::nullopt;
                out << (count == 1 ? " orders " : ",") << state.labels.labels.at(order->kind).name;
                link = order->next;
            }
        }
        out << '\n';
    }
    return live;
}

/// Sums up the live units in one line, so a network game, its other machines
/// and a recording of it can be compared. It covers what every machine holds
/// alike once the units are at rest: the owner, slot, type, whole position and
/// the facing as it is sent. Health is left out: a unit's owner sends it only in
/// the unit's turn for a full state, so another machine's copy is often behind.
/// A dying unit is not live: its owner removes a monarch at once, and the other
/// machines show it falling first.
std::string unit_digest(const Setup& state) {
    constexpr int fraction_bits = 16;
    sha::Hasher hasher;
    std::size_t live = 0;
    for (const auto& unit : state.slots) {
        if (!(unit.flags & OA_KINGDOMS_UNIT_ALIVE) || (unit.flags & OA_KINGDOMS_UNIT_DYING) ||
            unit.seat_byte >= OA_KINGDOMS_PLAYER_COUNT)
            continue;
        ++live;
        const uint32_t words[]{
            state.game.players[unit.seat_byte].directplay_id,
            static_cast<uint32_t>(unit.slot_index),
            static_cast<uint32_t>(unit.type_index),
            static_cast<uint32_t>(unit.pos_x >> fraction_bits),
            static_cast<uint32_t>(unit.pos_y >> fraction_bits),
            static_cast<uint32_t>(unit.pos_z >> fraction_bits),
            static_cast<uint32_t>(static_cast<uint16_t>(unit.heading) >> 8)
        };
        for (const auto word : words) {
            uint8_t bytes[sizeof word];
            oa::base::bytes::store_le32(bytes, word);
            sha::update(hasher, bytes);
        }
    }
    const auto hex = sha::to_hex(sha::finish(hasher));
    constexpr std::size_t shown = 16;
    return "Unit digest " + std::string(hex.data(), shown) + " of " + std::to_string(live) +
           " units at tick " + std::to_string(state.game.sim_tick) + ".";
}

/// The owner clock can run ahead of the local clock. Sample only after
/// the corresponding unit walk or receipt of the complete update.
void report_owner_update(Setup& state, uint8_t seat) {
    if (state.trace_path.empty() || !state.load_failure.empty())
        return;
    if (seat >= OA_KINGDOMS_PLAYER_COUNT ||
        !report_units(state, "NET", *state.report, &state.game.players[seat]))
        state.load_failure = "invalid network unit or controller";
}

/// Apply the sender's rotating full record to the same map and scripts used
/// by local placement.
void read_owner_unit(void* owner, KingdomsUnit& unit, oa::netgame::BitReader& reader) {
    namespace session = sim::core::session;
    auto& active = match(owner);
    auto cursor = stream_cursor(reader);
    session::ApplyHooks apply{};
    apply.context = owner;
    apply.read_bits = stream_field;
    apply.read_signed_bits = [](void*, remote::BitCursor& source, int32_t width) {
        return static_cast<int32_t>(oa::netgame::bit_reader_read_signed(
            static_cast<oa::netgame::BitReader*>(source.stream), width
        ));
    };
    apply.clear_script_word = [](void* context, KingdomsUnit& target) {
        sim::script::model_object(match(context).scripts, target.script_machine).draw_count = 0;
    };
    apply.motion_record = [](void* context, KingdomsUnit& target) {
        return &match(context).motions.at(target.motion - 1);
    };
    apply.reparent = [](void* context, const session::CarryLink* link, uint32_t flag) {
        sim::movement::net_handle_carry_link(
            match(context).walk.world.ground.carry, std::bit_cast<KingdomsCarryRecord>(*link), flag
        );
    };
    apply.unit_at = active.pieces.hooks.unit_for_ref;
    apply.activity = active.activity;
    constexpr uint32_t level_bits = 4;
    session::sim_apply_full_unit_state(
        active.env, cursor, unit, level_bits, active.env.map, active.env.footprint, apply
    );
    if (!oa::netgame::bit_reader_overrun(&reader))
        report_owner_update(active, unit.seat_byte);
}

} // namespace

netgame::match_status::UnitStreamHooks owner_stream(OwnerStream& active) {
    netgame::match_status::UnitStreamHooks hooks{};
    hooks.context = &active;
    hooks.delta = read_owner_path;
    hooks.ground = [](void* owner, oa::netgame::BitReader& reader) {
        sim::movement::RemotePath scratch{};
        netgame::match_status::net_read_discarded_unit_delta(
            scratch, reader, coordinate_bits(*static_cast<OwnerStream*>(owner)->env.game)
        );
    };
    hooks.flyer = read_discarded_flyer;
    hooks.release_flyer = [](void*) {};
    hooks.move = [](void* owner, KingdomsUnit& unit) {
        auto& state = *static_cast<OwnerStream*>(owner);
        state.move(state.owner, unit);
    };
    hooks.settle = [](void* owner, KingdomsUnit& unit) {
        auto& state = *static_cast<OwnerStream*>(owner);
        state.settle(state.owner, unit);
    };
    hooks.full = [](void* owner, KingdomsUnit& unit, oa::netgame::BitReader& reader) {
        auto& state = *static_cast<OwnerStream*>(owner);
        state.full(state.owner, unit, reader);
    };
    return hooks;
}

namespace {

netgame::match_status::UnitStreamHooks owner_stream(Setup& active) {
    active.owner_state.owner = &active;
    active.owner_state.move = [](void* owner, KingdomsUnit& unit) {
        auto& state = match(owner);
        sim::core::walk::step_motion(state.game, unit, *unit_definition(owner, unit), state.walk);
    };
    active.owner_state.settle = [](void* owner, KingdomsUnit& unit) {
        auto& state = match(owner);
        sim::core::walk::settle_unit(state.game, unit, *unit_definition(owner, unit), state.walk);
    };
    active.owner_state.full = read_owner_unit;
    return owner_stream(active.owner_state);
}

/// Broadcasts the commanded seat after its live units have stepped.
void send_owner_state(void* context, KingdomsPlayer& player) {
    auto& walk = *static_cast<MatchWalk*>(context);
    auto& state = match(walk.env.calls.context);
    const auto first = player.units_begin;
    const auto last = player.units_end;
    if (!first || last < first || last >= state.slots.size() || last - first >= favourite_units ||
        state.rules.unit_modulus <= 0 ||
        static_cast<uint32_t>(state.rules.unit_modulus) > last - first + 1)
        records::not_implemented("owner unit window");
    auto units = std::span(state.slots).subspan(first, last - first + 1);
    std::array<sim::movement::UnitLinks, favourite_units> links{};
    for (size_t i = 0; i < units.size(); ++i) {
        const auto& unit = units[i];
        if (!(unit.flags & OA_KINGDOMS_UNIT_ALIVE))
            continue;
        const auto* motion = unit.motion ? &state.motions.at(unit.motion - 1) : nullptr;
        links[i] =
            sim::core::walk::motion_links(unit, *unit_definition(&state, unit), motion, state.walk);
    }
    records::UnitStateHooks hooks{};
    hooks.context = &state;
    hooks.veteran_level = [](void* owner, const KingdomsUnit& unit) {
        return match(owner).walk_state.level(unit);
    };
    hooks.changed = [](void* owner, oa_ref32 ref) {
        auto& active = match(owner);
        if (const auto* flight = active.env.motion.local_flyer(ref))
            return static_cast<uint32_t>(flight->flag & 1u);
        const auto& path = ground_path(&active.paths.at(ref - 1));
        const auto& unit = active.slots.at(path.unit);
        return records::net_path_changed(path, active.motions.at(unit.motion - 1));
    };
    hooks.write_delta = [](void* owner, oa_ref32 ref, oa::netgame::BitWriter& writer) {
        auto& active = match(owner);
        if (auto* flight = active.env.motion.local_flyer(ref)) {
            const auto& unit = active.slots.at(flight->prefix.unit);
            records::FlyerGoalHooks goals{};
            goals.context = owner;
            goals.kind = [](void* context, oa_ref32 goal) {
                return match(context).goal_owner(goal).kind;
            };
            const auto token = flight->prefix.goal;
            sim::orders::OrderTarget target{};
            sim::orders::SeekGoal sliding{};
            const KingdomsUnit* followed = nullptr;
            if (token && active.goal_owner(token).kind == sim::orders::seek_kind)
                sliding = active.read_goal<sim::orders::SeekGoal>(token);
            else if (token) {
                target = active.read_goal<sim::orders::OrderTarget>(token);
                if (target.target)
                    followed = active.pieces.hooks.unit_for_ref(owner, target.target);
            }
            records::net_write_unit_child_bits(
                *flight,
                active.motions.at(unit.motion - 1),
                {token, &target, &sliding},
                followed,
                writer,
                goals
            );
            return;
        }
        auto& path = ground_path(&active.paths.at(ref - 1));
        const auto& unit = active.slots.at(path.unit);
        const auto view = formation_view(active, unit);
        records::net_pack_path_state(
            path,
            unit,
            active.motions.at(unit.motion - 1),
            *view.definition,
            view.seat,
            view.slots,
            active.game,
            active.game.map_bits_x,
            active.game.map_bits_y,
            writer
        );
    };
    records::net_send_unit_state(
        state.delivery,
        state.state_cursors,
        player,
        state.rules,
        {units.data(), &units.back()},
        std::span(links).first(units.size()),
        hooks
    );
    report_owner_update(state, player.index);
}

/// Ground and flight orders write the same packed order in the match store.
void construct_match_order(
    void* owner, sim::orders::KingdomsOrder& piece, const sim::orders::OrderSpec& spec
) {
    std::array<int32_t, 3> point{};
    if (spec.position)
        std::memcpy(point.data(), spec.position, sizeof point);
    sim::orders::order_construct(
        piece,
        spec.kind,
        spec.target,
        spec.position ? point.data() : nullptr,
        spec.count,
        spec.extra,
        spec.limit,
        spec.span_a,
        spec.span_b,
        spec.span_c,
        spec.span_d,
        spec.span_e,
        spec.span_f,
        match(owner).order_queue
    );
}

uint8_t choose_match_script(
    void* owner,
    uint32_t code,
    KingdomsUnit& actor,
    KingdomsUnit* other,
    const sim::orders::OrderPoint* point,
    uint32_t last
) {
    auto& active = match(owner);
    auto& pieces = active.pieces;
    return sim::orders::sim_choose_order_script(
        pieces.choice, active.game, pieces.view, pieces.assist_mode, code, actor, other, point, last
    );
}

/// Attack and evasion both construct their flight goals in the queue's byte store.
void* flight_point(
    void*, void* bytes, sim::orders::KingdomsOrder& order, const sim::map::CellPoint& point
) {
    auto* goal = ::new (bytes) sim::orders::OrderTarget{};
    sim::orders::init_flying_point(*goal, order, point, point_links());
    return goal;
}

/// Builds the sliding goal for a moving target.
void* flight_seek(
    void*,
    void* bytes,
    sim::orders::KingdomsOrder& order,
    const sim::map::CellPoint& point,
    const sim::map::CellPoint& step
) {
    auto* goal = ::new (bytes) sim::orders::SeekGoal{};
    return &sim::orders::air_goal_seek(*goal, order, point, step);
}

/// Transfers the newly allocated goal to the active order.
void attach_flight_goal(void* owner, sim::orders::KingdomsOrder& piece, void* goal) {
    auto& active = match(owner);
    const auto token = goal ? active.goal_store.cursor + 1u : 0u;
    if (goal && goal != active.goal_slot(token))
        records::not_implemented("flight goal slot");
    sim::orders::sim_replace_bound_object(piece, token, active.order_queue);
}

void send_order_activity(void* owner, KingdomsUnit& unit, uint8_t mask, uint32_t mode) {
    sim::orders::net_send_unit_activity(unit, mask, mode, match(owner).activity);
}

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
    evade,
    seek_attack,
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
    stationary_attack,
    melee,
    suppress,
    chase
};

/// Withdraws a unit from the formation totals without changing its squad membership.
void leave_formation(void* owner, KingdomsUnit& unit) {
    namespace orders = sim::orders;
    auto& active = match(owner);
    const auto* seat = unit_owner(owner, unit);
    auto& membership = active.squads.at(seat->index);
    auto& slots = active.formations.movement.at(seat->index);
    // The squad may have gained or lost members since the formation scan.
    slots = std::bit_cast<orders::FormationSlots>(membership);
    orders::sim_withdraw_listed_unit(
        &unit, unit_definition(owner, unit), seat, slots.data(), withdrawal
    );
    membership = std::bit_cast<squads::SquadTable>(slots);
}

/// Collects repair and construction candidates for both ground and flying patrols.
std::span<const oa_ref32> patrol_targets(
    Setup& active,
    KingdomsPlayer& seat,
    KingdomsUnit& actor,
    const sim::map::CellPoint& center,
    int32_t radius
) {
    const auto& squad = active.builders.at(seat.index).squad;
    constexpr oa_ref32 begin = 1;
    active.repairs = {0, begin, begin, begin + static_cast<oa_ref32>(sizeof(active.repair_units))};

    struct Scan {
        const sim::orders::BuilderSquadHooks& squad;
        sim::orders::RepairCollector collector;
    } scan{squad, {0, actor.seat, 1, match_unit_ref(active, actor)}};

    sim::map::sim_visit_area(
        center,
        radius,
        active.env.map,
        [](void* data, KingdomsUnit& candidate) {
            auto& walk = *static_cast<Scan*>(data);
            sim::orders::sim_collect_repair_target(
                walk.collector, match_unit_ref(match(walk.squad.context), candidate), walk.squad
            );
        },
        &scan
    );
    const auto count = (active.repairs.end - begin) / sizeof(oa_ref32);
    return std::span(active.repair_units).first(count);
}

int32_t ground_order(
    Setup& state,
    KingdomsUnit& unit,
    sim::orders::KingdomsOrder& order,
    uint32_t flags,
    GroundAction action
) {
    namespace orders = sim::orders;
    orders::OrderEnv env{};
    env.random_state = state.env.draw_state;
    env.units_begin = state.env.units;
    env.units_end = state.env.map.units_end;
    env.orders = &state.orders;
    env.seats = state.order_queue.seats;
    env.gathered = state.candidates.data();
    env.gathered_capacity = static_cast<int32_t>(state.candidates.size());
    auto& hooks = env.hooks;
    hooks.context = &state;
    hooks.named_kind = state.order_queue.hooks.kind_for_name;
    hooks.unit_definition = unit_definition;
    hooks.player_of = state.order_queue.hooks.player_from_ref;
    hooks.unit_at = state.pieces.hooks.unit_for_ref;
    hooks.credit_at = [](void* owner, oa_ref32 credit) {
        auto& active = match(owner);
        return sim::combat::unit_from({active.env.units, active.env.map.units_end}, credit);
    };
    hooks.order_at = [](void* owner, uint32_t ref) { return match(owner).formations.order(ref); };
    hooks.visit_area = [](void* owner,
                          orders::AreaKind,
                          KingdomsPlayer& seat,
                          KingdomsUnit& actor,
                          int32_t radius,
                          const int32_t* position,
                          orders::NearbyUnitList& out) {
        auto& active = match(owner);
        sim::map::CellPoint center{};
        std::memcpy(static_cast<void*>(&center), position, sizeof center);
        const auto targets = patrol_targets(active, seat, actor, center, radius);
        if (targets.size() > static_cast<size_t>(out.capacity - out.count))
            records::not_implemented("list full: patrol candidates");
        const auto& links = active.builders.at(seat.index).squad.links;
        for (const auto ref : targets)
            out.units[out.count++] = links.unit_at(links.context, ref);
    };
    hooks.find_subject = [](void* owner, KingdomsUnit& actor) -> KingdomsUnit* {
        auto& active = match(owner);
        auto search = active.order_queue;
        orders::NearbyUnitList gathered{
            active.candidates.data(), 0, static_cast<int32_t>(active.candidates.size())
        };
        search.gathered = &gathered;
        search.nearby_hooks = &active.ai_hooks.at(actor.seat_byte).orders.nearby;
        const auto ref = orders::order_pick_nearby_builder(actor, search);
        return ref ? active.pieces.hooks.unit_for_ref(owner, ref) : nullptr;
    };
    hooks.sleep_order = sleep_order;
    hooks.scale_build = [](void* owner, KingdomsUnit& actor, int32_t amount) {
        orders::SeatEnv progress{};
        progress.hooks.context = owner;
        progress.hooks.advance_build = advance_construction;
        orders::sim_scale_build_progress(actor, amount, progress);
    };
    hooks.assign_squad = state.env.calls.assign_squad;
    hooks.detach_unit = leave_formation;
    hooks.drop_pieces = state.order_queue.hooks.drop_marked_orders;
    hooks.issue_order = [](void* owner, const orders::IssuedOrder& call) {
        std::array<int32_t, 3> words{};
        if (call.point)
            std::memcpy(words.data(), call.point, sizeof words);
        orders::order_issue_built(
            call.kind,
            call.number,
            *call.unit,
            call.other,
            call.point ? words.data() : nullptr,
            call.first,
            call.second,
            0,
            0,
            nullptr,
            nullptr,
            match(owner).order_queue
        );
    };
    hooks.replace_bound = clear_order_goal;
    hooks.within_span = [](void* owner, KingdomsUnit& actor, int32_t mode, int32_t level) {
        return orders::sim_order_within_span(
            actor, mode, level, formation_view(match(owner), actor)
        );
    };
    hooks.span_point = [](void* owner,
                          int32_t* out,
                          KingdomsUnit& actor,
                          int32_t blend,
                          int32_t listed) -> const int32_t* {
        sim::map::CellPoint point{};
        (void)orders::sim_order_span_point(
            point, actor, blend, listed, formation_view(match(owner), actor)
        );
        std::memcpy(out, &point, sizeof point);
        return out;
    };
    hooks.aim_order =
        [](void* owner, orders::KingdomsOrder& piece, const int32_t* point, int32_t radius) {
            orders::order_attach_circle(
                piece, point, static_cast<uint32_t>(radius), match(owner).order_queue
            );
        };
    bind_slot_changes(hooks);
    hooks.refresh_weapon_slots = refresh_structure;
    hooks.prepare_park = [](void* owner, KingdomsUnit& actor, orders::KingdomsOrder& piece) {
        orders::order_ensure_parked(actor, piece, match(owner).order_queue);
    };
    hooks.queue_chosen = [](void* owner,
                            KingdomsUnit& actor,
                            KingdomsUnit* other,
                            uint32_t engage,
                            const int32_t* position,
                            int32_t counted,
                            int32_t force) {
        std::array<int32_t, 3> point{};
        if (position)
            std::memcpy(point.data(), position, sizeof point);
        return orders::sim_queue_chosen_order(
            actor,
            *other,
            static_cast<int32_t>(engage),
            position ? point.data() : nullptr,
            counted,
            force,
            match(owner).order_queue
        );
    };
    hooks.construct_order = construct_match_order;
    hooks.category_table = category_table;
    hooks.piece_query = [](void* owner, KingdomsUnit& actor) {
        return static_cast<uint8_t>(chosen_spell(owner, actor));
    };
    hooks.weapon_method = [](void* owner, oa_ref32 ref, uint32_t method) {
        return spell_behavior(owner, order_spell(owner, ref), static_cast<int32_t>(method));
    };
    hooks.weapon_reach_addend = [](void* owner, oa_ref32 ref) {
        return order_spell(owner, ref).range;
    };
    hooks.weapon_limit_bits = [](void* owner, oa_ref32 ref) {
        return order_spell(owner, ref).flags;
    };
    hooks.weapon_accepts = [](void* owner, oa_ref32 ref, KingdomsUnit& subject) {
        return spell_damage(owner, order_spell(owner, ref), subject);
    };
    hooks.queue_order = [](void* owner, KingdomsUnit& actor, orders::KingdomsOrder& piece) {
        orders::order_queue_at_head(actor, &piece, match(owner).order_queue);
    };
    hooks.destroy_order = [](void* owner, orders::KingdomsOrder& piece) {
        orders::order_destroy(piece, match(owner).order_queue);
    };
    hooks.choose_script = [](void* owner,
                             uint32_t code,
                             KingdomsUnit& actor,
                             KingdomsUnit* other,
                             const int32_t* position,
                             uint32_t last) {
        orders::OrderPoint point{};
        if (position)
            std::memcpy(static_cast<void*>(&point), position, sizeof point);
        return choose_match_script(owner, code, actor, other, position ? &point : nullptr, last);
    };
    const auto& def = *unit_definition(&state, unit);
    auto queue = state.order_queue;
    orders::NearbyUnitList gathered{env.gathered, 0, env.gathered_capacity};
    queue.gathered = &gathered;
    queue.nearby_hooks = &state.ai_hooks.at(unit.seat_byte).orders.nearby;
    switch (action) {
    case GroundAction::seek_pickup:
        hooks.can_load = state.pieces.choice.can_load;
        return orders::sim_order_move_ground(env, unit, order, flags);
    case GroundAction::pickup:
    case GroundAction::unload:
    case GroundAction::air_unload:
    case GroundAction::air_pickup:
    case GroundAction::air_step_out:
    case GroundAction::air_follow:
    case GroundAction::strafe:
    case GroundAction::evade:
    case GroundAction::seek_attack:
    case GroundAction::air_strike:
    case GroundAction::hover:
    case GroundAction::air_patrol:
    case GroundAction::air_land:
    case GroundAction::air_standby:
    case GroundAction::air_formation:
    case GroundAction::fly: {
        namespace movement = sim::movement;
        orders::VtolFormationHooks flight{};
        flight.release_formation = leave_formation;
        flight.clear_hold = queue.hooks.drop_marked_orders;
        flight.context = &state;
        flight.definition_of = unit_definition;
        flight.unit_from_ref = hooks.unit_at;
        flight.credit_at = hooks.credit_at;
        flight.player_from_ref = queue.hooks.player_from_ref;
        flight.weapon_from_ref = state.pieces.choice.weapon_of;
        flight.selected_weapon = queue.hooks.weapon_slot;
        flight.engage = hooks.reach_slot;
        flight.category_bit = [](void* owner, uint32_t link, uint16_t type) -> int32_t {
            return orders::category_contains(category_table(owner, link), type);
        };
        flight.behavior_range = melee_query;
        flight.behavior_stone = stone_query;
        flight.behavior_freeze = freeze_query;
        flight.weapon_accepts = [](void* owner, const KingdomsWeapon& weapon, KingdomsUnit& other) {
            return spell_damage(owner, weapon, other);
        };
        flight.script_id_of = state.pieces.hooks.script_id_by_name;
        flight.wait_order = sleep_order;
        flight.within_span = hooks.within_span;
        flight.pick_builder = hooks.find_subject;
        flight.choose_script = [](void* owner,
                                  int32_t command,
                                  KingdomsUnit& actor,
                                  KingdomsUnit* other,
                                  const orders::WorldPos* point,
                                  int32_t trailing) {
            return choose_match_script(
                owner,
                static_cast<uint32_t>(command),
                actor,
                other,
                point,
                static_cast<uint32_t>(trailing)
            );
        };
        flight.make_order = [](void* owner, const orders::OrderDraft& draft) {
            auto& made = orders::order_store_take(match(owner).order_queue);
            std::array<int32_t, 3> point{};
            if (draft.goal)
                point = {draft.goal->x, draft.goal->y, draft.goal->z};
            construct_match_order(
                owner,
                made,
                {draft.script_id,
                 draft.subject,
                 draft.goal ? point.data() : nullptr,
                 draft.heading_seed,
                 draft.tag,
                 draft.span,
                 draft.area_a.x,
                 draft.area_a.y,
                 draft.area_a.z,
                 draft.area_b.x,
                 draft.area_b.y,
                 draft.area_b.z}
            );
            return &made;
        };
        flight.queue_order = hooks.queue_order;
        flight.destroy_order = hooks.destroy_order;
        flight.span_point = [](void* owner,
                               orders::WorldPos& out,
                               KingdomsUnit& actor,
                               int32_t blend,
                               int32_t listed) {
            return orders::sim_order_span_point(
                out, actor, blend, listed, formation_view(match(owner), actor)
            );
        };
        flight.busy_weapons = [](void* owner, KingdomsUnit& actor, int32_t slot) {
            sim::combat::sim_set_weapon_busy(
                actor, static_cast<uint8_t>(slot), {owner, clear_target}
            );
        };
        flight.prepare_flight = begin_order_flight;
        flight.heading_between = flight_heading;
        flight.apply_move = [](
                                void* owner, orders::KingdomsOrder& piece, orders::OrderTarget* goal
                            ) { attach_flight_goal(owner, piece, goal); };
        const auto altitude = [](void*, const KingdomsUnit& actor) { return actor.held_altitude; };
        if (action == GroundAction::evade) {
            auto evade = state.named_build;
            evade.context = &state;
            evade.unit_from_ref = flight.unit_from_ref;
            evade.unit_definition = flight.definition_of;
            evade.within_span = flight.within_span;
            evade.heading_between = flight.heading_between;
            const auto& search = state.ai_hooks.at(unit.seat_byte).orders.nearby;
            evade.motion_word = search.motion_marks;
            evade.slot_weapon = search.slot_weapon;
            evade.weapon_slot = [](void* owner, const KingdomsUnit& actor) {
                return static_cast<uint8_t>(chosen_spell(owner, actor));
            };
            evade.bind_area_goal = flight_seek;
            evade.aim_goal = [](void*, void* bytes, uint16_t heading) {
                orders::seek_goal_set_heading(*static_cast<orders::SeekGoal*>(bytes), heading);
            };
            return orders::sim_order_vtol_reclaim_area(
                unit,
                order,
                flags,
                unit.held_altitude,
                state.game,
                *state.env.draw_state,
                queue,
                evade
            );
        }
        if (action == GroundAction::hover || action == GroundAction::air_strike ||
            action == GroundAction::strafe) {
            orders::AirHooks air{};
            air.context = &state;
            air.pick_nearby = hooks.find_subject;
            air.queue_chosen = [](void* owner,
                                  KingdomsUnit& actor,
                                  KingdomsUnit& other,
                                  int32_t engage,
                                  const int32_t* point,
                                  int32_t count,
                                  int32_t force) {
                return orders::sim_queue_chosen_order(
                    actor, other, engage, point, count, force, match(owner).order_queue
                );
            };
            air.sleep_order = flight.wait_order;
            air.replace_bound = queue.hooks.replace_goal;
            air.beyond_span = flight.within_span;
            air.rewrite_squad = flight.release_formation;
            air.begin_flight = flight.prepare_flight;
            air.selected_weapon = queue.hooks.weapon_slot;
            air.unit_from_ref = flight.unit_from_ref;
            air.order_from_ref = hooks.order_at;
            air.definition_of = unit_definition;
            air.weapon_from_ref = state.pieces.choice.weapon_of;
            air.cruise_level = altitude;
            air.set_busy = [](void* owner, KingdomsUnit& actor, uint32_t slot) {
                sim::combat::sim_set_weapon_busy(
                    actor, static_cast<uint8_t>(slot), {owner, clear_target}
                );
            };
            air.clear_busy = [](void* owner, KingdomsUnit& actor, uint32_t slot) {
                sim::combat::sim_clear_weapon_busy(
                    actor, static_cast<uint8_t>(slot), {owner, clear_target}
                );
            };
            air.store_aim =
                [](void* owner, KingdomsUnit& actor, KingdomsUnit* target, uint32_t slot) {
                    sim::combat::sim_set_weapon_target(match(owner).shot_env, actor, *target, slot);
                };
            air.write_aim = [](void* owner,
                               KingdomsUnit& actor,
                               orders::StrikePoint& point,
                               uint32_t slot) {
                (void)sim::combat::sim_weapon_point(match(owner).announcements, actor, point, slot);
            };
            air.aim_ground = [](void* owner,
                                KingdomsUnit& actor,
                                const orders::StrikePoint& point,
                                uint32_t slot) {
                sim::combat::sim_aim_ground(match(owner).shot_env, actor, point, slot);
            };
            if (action == GroundAction::strafe) {
                orders::AirPatrolHooks pass{};
                pass.context = &state;
                pass.selected_weapon = air.selected_weapon;
                pass.definition_weapon = queue.nearby_hooks->defined_weapon;
                pass.carried_weapon = queue.nearby_hooks->slot_weapon;
                pass.sleep_order = air.sleep_order;
                pass.within_span = flight.within_span;
                pass.rewrite_squad = air.rewrite_squad;
                pass.begin_flight = air.begin_flight;
                pass.set_weapon_busy = air.set_busy;
                pass.clear_weapon_busy = air.clear_busy;
                pass.aim_unit = air.store_aim;
                pass.aim_point = air.aim_ground;
                pass.heading_between = flight.heading_between;
                pass.held_altitude = altitude;
                pass.goal_at_point = [](void*,
                                        orders::AirPatrolGoal& goal,
                                        orders::KingdomsOrder& piece,
                                        const orders::WorldPos& point) {
                    orders::init_flying_point(goal, piece, point, point_links());
                    return &goal;
                };
                pass.hold_goal = [](void*, orders::AirPatrolGoal& goal, int32_t radius) {
                    orders::air_goal_set_arrival_radius(goal, static_cast<int16_t>(radius));
                };
                pass.replace_bound = flight.apply_move;
                return orders::sim_order_air_to_air(
                    unit, def, order, flags, *state.env.draw_state, queue, pass
                );
            }
            air.make_move_at = [](void*,
                                  uint8_t* bytes,
                                  orders::KingdomsOrder& piece,
                                  const orders::StrikePoint& point) {
                flight_point(nullptr, bytes, piece, point);
            };
            air.make_move_bound = [](void* owner,
                                     uint8_t* bytes,
                                     orders::KingdomsOrder& piece,
                                     KingdomsUnit* target,
                                     const orders::StrikePoint& point) {
                auto& active = match(owner);
                FlightLink binding{active, bytes};
                auto links = binding.hooks();
                auto* goal = ::new (bytes) orders::OrderTarget{};
                movement::GoalNavigator navigator{};
                navigator.unit = piece.bound;
                (void)movement::path_init_vtol_goal_bound(*goal, &navigator, target, point, links);
                goal->owner = {orders::flying_target_kind, piece.self};
            };
            air.move_radius = [](void*, uint8_t* bytes, int32_t radius) {
                orders::air_goal_set_arrival_radius(
                    *reinterpret_cast<orders::OrderTarget*>(bytes), static_cast<int16_t>(radius)
                );
            };
            air.move_heading = [](void*, uint8_t* bytes, int32_t heading) {
                orders::air_goal_set_bearing(
                    *reinterpret_cast<orders::OrderTarget*>(bytes), static_cast<uint16_t>(heading)
                );
            };
            air.move_height = [](void* owner, uint8_t* bytes, int32_t height) {
                flight_altitude(owner, *reinterpret_cast<orders::OrderTarget*>(bytes), height);
            };
            if (action == GroundAction::air_strike) {
                air.motion_of = [](void* owner, const KingdomsUnit& actor) {
                    const auto& motion = match(owner).motions.at(actor.motion - 1);
                    return orders::AirMotion{
                        motion.speed, motion.flags, {motion.along, motion.cross, motion.lateral}
                    };
                };
                air.make_attack_move = [](void*,
                                          uint8_t* bytes,
                                          orders::KingdomsOrder& piece,
                                          const orders::StrikePoint& from,
                                          const orders::StrikePoint& step) {
                    flight_seek(nullptr, bytes, piece, from, step);
                };
                air.move_face = [](void*, uint8_t* bytes, int32_t heading) {
                    orders::seek_goal_set_heading(
                        *reinterpret_cast<orders::SeekGoal*>(bytes), static_cast<uint16_t>(heading)
                    );
                };
                return orders::sim_order_air_strike(
                    unit, order, flags, *state.env.draw_state, queue, air
                );
            }
            return orders::sim_order_air_to_ground(
                unit, order, flags, *state.env.draw_state, queue, air
            );
        }
        const bool pickup = action == GroundAction::pickup || action == GroundAction::air_pickup;
        const bool unload = action == GroundAction::unload || action == GroundAction::air_unload;
        if (action == GroundAction::air_patrol || pickup || unload) {
            const auto approach = action == GroundAction::pickup || action == GroundAction::unload
                                      ? orders::DropApproach::surface
                                      : orders::DropApproach::flight;
            orders::LandingHooks patrol{};
            patrol.release_formation = leave_formation;
            patrol.context = &state;
            patrol.visit_area = [](void* owner,
                                   const sim::map::CellPoint& center,
                                   int32_t radius,
                                   KingdomsUnit& actor,
                                   KingdomsPlayer& seat,
                                   void (*sink)(void*, uint32_t),
                                   void* data) {
                for (const auto ref : patrol_targets(match(owner), seat, actor, center, radius))
                    sink(data, ref);
            };
            patrol.held_altitude = altitude;
            patrol.heading_between = flight.heading_between;
            patrol.within_span = flight.within_span;
            patrol.span_point = flight.span_point;
            patrol.begin_flight = flight.prepare_flight;
            patrol.signal_weapons = queue.hooks.signal_effect;
            patrol.goal_at_point = [](void*,
                                      orders::AirGoal* goal,
                                      orders::KingdomsOrder& piece,
                                      const orders::WorldPos& point) {
                orders::init_flying_point(*goal, piece, point, point_links());
            };
            patrol.set_arrival = [](void*, orders::AirGoal* goal, int32_t radius) {
                orders::air_goal_set_arrival_radius(*goal, static_cast<int16_t>(radius));
            };
            if (unload || pickup) {
                patrol.send_chat = unit_chatter;
                patrol.carry = state.walk.world.ground.carry;
                patrol.signal_cob = patrol.carry.play_sound;
                patrol.spawn_effect = patrol.carry.spawn_effect;
            }
            if (unload) {
                patrol.rebind_subject = [](void* owner,
                                           orders::KingdomsOrder& piece,
                                           oa_ref32 ref) {
                    auto& active = match(owner);
                    auto* passenger = ref ? active.pieces.hooks.unit_for_ref(owner, ref) : nullptr;
                    orders::order_rebind_target(piece, passenger, active.order_queue);
                };
                patrol.test_cells = [](void* owner,
                                       const KingdomsUnitDef* subject,
                                       uint16_t slot,
                                       uint32_t point,
                                       int32_t mode,
                                       int32_t moving) {
                    return check_landing_cells(owner, *subject, slot, point, mode, moving);
                };
                patrol.send_position =
                    [](void* owner, oa_ref32 ref, const sim::map::CellPoint& at) {
                        auto& active = match(owner);
                        auto& passenger = *active.pieces.hooks.unit_for_ref(owner, ref);
                        records::net_send_unit_position(
                            active.delivery,
                            passenger,
                            at.x,
                            at.y,
                            at.z,
                            active.env.map,
                            active.env.footprint
                        );
                    };
                return orders::sim_order_vtol_pickup(
                    unit, order, flags, *state.env.draw_state, queue, patrol, approach
                );
            }
            if (pickup) {
                patrol.can_carry = [](void* owner, KingdomsUnit& carrier, KingdomsUnit& passenger) {
                    return match(owner).pieces.choice.can_load(owner, carrier, passenger);
                };
                patrol.seat_units = seat_units;
                patrol.goal_seek = [](void* owner,
                                      orders::AirGoal* goal,
                                      orders::KingdomsOrder& piece,
                                      oa_ref32 target) {
                    auto& active = match(owner);
                    FlightLink binding{active, reinterpret_cast<uint8_t*>(goal)};
                    auto tables = sliding_links(active);
                    tables.selected_slot = chosen_spell;
                    tables.weapon = [](void* context, oa_ref32 ref) -> const KingdomsWeapon& {
                        return *match(context).pieces.choice.weapon_of(context, ref);
                    };
                    auto& subject = *active.pieces.hooks.unit_for_ref(owner, target);
                    orders::air_goal_follow_unit(*goal, piece, subject, binding.hooks(), tables);
                };
                patrol.motion_word = [](void* owner, oa_ref32 ref) {
                    return match(owner).motions.at(ref - 1).speed;
                };
                return orders::sim_order_vtol_landing(
                    unit, order, flags, *state.env.draw_state, queue, patrol, approach
                );
            }
            return orders::sim_order_vtol_follow(
                unit, order, flags, *state.env.draw_state, queue, state.pieces, patrol
            );
        }
        flight.make_move = [](void* owner,
                              const orders::WorldPos& point,
                              orders::KingdomsOrder& piece) {
            return &orders::air_goal_at_point(match(owner).goal_store, piece, point, point_links())
                        .goal;
        };
        flight.mark_move_hold = [](void*, orders::OrderTarget& goal, uint16_t radius) {
            orders::air_goal_set_arrival_radius(goal, static_cast<int16_t>(radius));
        };
        if (action == GroundAction::air_land) {
            flight.motion_state = [](void* owner, KingdomsUnit& actor) {
                const auto links = flight_links(owner, actor);
                return movement::sim_speed_percent(*links.motion, actor, links);
            };
            flight.motion_command = [](void* owner, KingdomsUnit& actor, int32_t mode) {
                auto& active = match(owner);
                auto& motion = active.motions.at(actor.motion - 1);
                movement::sim_set_motion_mode(
                    motion,
                    actor,
                    active.game,
                    flight_links(owner, actor),
                    mode,
                    active.walk.world.motion
                );
            };
            flight.landing_clear =
                [](void* owner, KingdomsUnit& actor, const orders::WorldPos& pos) {
                    auto& active = match(owner);
                    const auto& env = active.env;
                    movement::MoveMap map{};
                    map.game = &active.game;
                    map.plots = active.plots.data();
                    map.plot_count = static_cast<int32_t>(active.plots.size());
                    map.features = env.map.features;
                    map.units = {env.units, env.map.units_end};
                    map.definitions = env.defs;
                    map.definition_count = env.def_count;
                    map.sight = env.sight_words;
                    map.sight_count = static_cast<int32_t>(active.sight_words.size());
                    return movement::map_footprint_is_open(actor, pos, map);
                };
            flight.terrain_height = [](void* owner, const orders::WorldPos& pos) {
                const auto& active = match(owner);
                return sim::map::map_ground_height(active.game, active.plots, pos);
            };
            flight.start_script = state.activity.start_script;
            flight.notify_script = [](void* owner, KingdomsUnit& actor, const char* name) {
                match(owner).walk.world.ground.post_script_event(owner, &actor, name);
            };
            flight.mark_move_height = flight_altitude;
            flight.report_activity =
                [](void* owner, KingdomsUnit& actor, int32_t mask, int32_t mode) {
                    send_order_activity(
                        owner, actor, static_cast<uint8_t>(mask), static_cast<uint32_t>(mode)
                    );
                };
            return orders::sim_order_vtol_get_repaired(
                unit, order, flags, state.game, *state.env.draw_state, flight
            );
        }
        if (action == GroundAction::air_formation || action == GroundAction::air_standby) {
            flight.squad_first = flight_slot<orders::sim_slot_occupied>;
            flight.squad_second = flight_slot<orders::sim_air_listed>;
            flight.squad_third = flight_slot<orders::sim_floater_listed>;
            flight.squad_fourth = flight_slot<orders::sim_ground_listed>;
            flight.queue_chosen = [](void* owner,
                                     KingdomsUnit& actor,
                                     KingdomsUnit& other,
                                     int32_t engage,
                                     int32_t position,
                                     int32_t counted,
                                     int32_t force) -> int32_t {
                if (position)
                    records::not_implemented("formation builder position");
                return orders::sim_queue_chosen_order(
                    actor, other, engage, nullptr, counted, force, match(owner).order_queue
                );
            };
            if (action == GroundAction::air_standby) {
                flight.signal_weapons = [](void* owner, KingdomsUnit& actor, int32_t slot) {
                    auto& ground = match(owner).walk.world.ground;
                    ground.clear_weapon_busy(owner, &actor, slot);
                };
                return orders::sim_step_vtol_air_order(
                    unit, order, flags, state.game, *state.env.draw_state, flight
                );
            }
            return orders::sim_order_vtol_standby_and_vtol_move_formation(
                unit, order, flags, state.game, *state.env.draw_state, flight
            );
        }
        if (action == GroundAction::air_step_out) {
            return orders::sim_order_vtol_step_out(
                unit,
                order,
                state.game,
                {state.env.units, static_cast<size_t>(state.env.unit_count)},
                *state.env.draw_state,
                flight
            );
        }
        if (action == GroundAction::air_follow || action == GroundAction::seek_attack) {
            orders::FlightStore store{};
            store.squads = formation_slots(state, *unit_owner(&state, unit));
            store.withdrawal = &withdrawal;
            store.queue = &queue;
            store.pieces = &state.pieces;
            store.sea_level = state.game.sea_level;
            store.build_ids = build_ids(&state, def);
            store.reserve_order = [](orders::OrderQueueEnv& env) {
                return &orders::order_store_take(env);
            };
            store.reserve_goal = [](orders::OrderQueueEnv& env) {
                return &orders::take_flying_goal(env.goals).goal;
            };
            orders::FlightHooks follow{};
            follow.context = &state;
            follow.script_id_of = flight.script_id_of;
            follow.construct_goal = [](void*,
                                       orders::FlightGoal& goal,
                                       const orders::FlightPos& point,
                                       orders::KingdomsOrder& piece) {
                orders::init_flying_point(goal, piece, point, point_links());
            };
            follow.mark_goal = flight.mark_move_hold;
            follow.attach_goal = flight.apply_move;
            follow.begin_flight = flight.prepare_flight;
            follow.within_span = flight.within_span;
            follow.weapon_notify = queue.hooks.signal_effect;
            follow.selected_weapon = flight.selected_weapon;
            follow.weapon_target = state.announcements.calls.weapon_target;
            follow.weapon_damage = flight.engage;
            follow.store_target = state.builders.at(unit.seat_byte).squad.set_target;
            follow.unit_from_ref = flight.unit_from_ref;
            follow.credit_at = flight.credit_at;
            follow.unit_ref = [](void* owner, const KingdomsUnit& actor) {
                return match_unit_ref(match(owner), actor);
            };
            follow.definition_of = unit_definition;
            follow.player_from_ref = queue.hooks.player_from_ref;
            follow.weapon_from_ref = state.pieces.choice.weapon_of;
            follow.order_from_ref = state.ai_hooks.at(unit.seat_byte).orders.sites.order_at;
            follow.category_bit = flight.category_bit;
            if (action == GroundAction::seek_attack)
                return orders::sim_order_vtol_evade(
                    unit, order, flags, state.game, *state.env.draw_state, store, follow
                );
            return orders::sim_order_vtol_unload(
                unit, order, flags, state.game, *state.env.draw_state, store, follow
            );
        }
        return orders::sim_order_vtol_move_formation_standby(
            unit, order, flags, state.game, *state.env.draw_state, flight
        );
    }
    case GroundAction::standing_move:
        return orders::sim_order_cloak_off(env, unit, order, flags);
    case GroundAction::standing_fire:
        hooks.clear_weapon_target = clear_target;
        return orders::sim_order_standing_move_order(env, unit, order, flags);
    case GroundAction::stance:
        hooks.clear_weapon_target = clear_target;
        hooks.rewrite_fire_order = [](void*, KingdomsUnit& actor, int32_t mode) {
            orders::set_standing_fire_order(&actor, mode);
        };
        return orders::sim_order_standing_fire_order(env, unit, order, flags);
    case GroundAction::stop:
        hooks.clear_weapon_target = clear_target;
        return orders::sim_try_vtol_land_if_can(env, unit, def, order, flags);
    case GroundAction::paralyze:
        hooks.clear_weapon_target = clear_target;
        hooks.send_activity = send_order_activity;
        return orders::sim_order_self_destruct_fg(env, unit, order, flags);
    case GroundAction::self_destruct:
        hooks.weapon_hit = submit_local_hit;
        return orders::sim_order_build_weapon_and_self_destruct(env, unit, def, order, flags);
    case GroundAction::move:
        return orders::sim_order_move_ground_formation_standby(env, unit, def, order, flags);
    case GroundAction::guard:
        return orders::sim_order_guard_no_move(env, unit, order);
    case GroundAction::carried:
        return orders::sim_order_get_built(env, unit, order, flags);
    case GroundAction::construction:
        return orders::sim_order_paralyze(env, unit, def, order, flags);
    case GroundAction::patrol:
        return orders::sim_order_park(env, unit, def, order, flags);
    case GroundAction::formation:
        return orders::sim_order_standby_wander_and_move_ground_formation(
            env, unit, def, order, flags
        );
    case GroundAction::selectable:
        return orders::sim_order_be_carried(env, unit, order, flags);
    case GroundAction::wait:
        return orders::sim_order_make_selectable(env, unit, order, flags);
    case GroundAction::stationary_attack:
        // The stationary attack checks the selected spell before engaging the target.
        hooks.engage = state.builders.at(unit.seat_byte).squad.set_target;
        return orders::sim_order_stop(env, unit, def, order, flags);
    case GroundAction::watch:
        return orders::sim_order_wait(env, unit, order, flags);
    case GroundAction::attack_type:
        return orders::sim_order_wait_for_attack(env, unit, def, order, flags);
    case GroundAction::melee:
    case GroundAction::suppress:
    case GroundAction::chase: {
        orders::ChaseEnv pursuit{};
        pursuit.random_state = env.random_state;
        pursuit.units_begin = env.units_begin;
        pursuit.units_end = env.units_end;
        pursuit.definitions = state.env.defs;
        pursuit.definition_count = static_cast<uint32_t>(state.env.def_count);
        pursuit.weapons = state.weapons.data();
        pursuit.weapon_count = static_cast<uint32_t>(state.weapons.size());
        pursuit.game = &state.game;
        pursuit.plots = state.plots;
        pursuit.features = state.features.definitions.data();
        pursuit.feature_count = static_cast<uint32_t>(state.features.definitions.size());
        pursuit.orders = state.nodes.data() + 1;
        pursuit.order_count = static_cast<uint32_t>(state.nodes.size() - 1);
        auto& chase = pursuit.hooks;
        chase.context = &state;
        chase.target_unit = state.pieces.hooks.unit_for_ref;
        chase.sleep_order = hooks.sleep_order;
        chase.replace_bound = hooks.replace_bound;
        chase.within_span = hooks.within_span;
        chase.nearby_builder = hooks.find_subject;
        chase.leave_squad = leave_formation;
        chase.allocate_order = take_match_order;
        chase.release_order = [](void* owner, orders::KingdomsOrder* piece) {
            orders::order_store_release(match(owner).order_queue, *piece);
        };
        chase.make_order =
            [](void* owner, orders::KingdomsOrder& piece, const orders::FormationDraft& draft) {
                orders::OrderSpec spec{};
                spec.kind = draft.script;
                spec.extra = draft.counter;
                spec.limit = draft.leash;
                construct_match_order(owner, piece, spec);
                return &piece;
            };
        chase.queue_order = hooks.queue_order;
        chase.destroy_order = hooks.destroy_order;
        chase.script_id_of = [](void* owner, uint8_t* id, const char* name) {
            *id = match(owner).labels.find(name);
        };
        chase.apply_script = [](void* owner, orders::KingdomsOrder& piece, uint8_t kind) {
            orders::order_set_kind(piece, kind, match(owner).order_queue);
        };
        chase.rebind = [](void* owner, orders::KingdomsOrder& piece, KingdomsUnit* target) {
            orders::order_rebind_target(piece, target, match(owner).order_queue);
        };
        chase.selected_weapon = hooks.piece_query;
        chase.behavior_query =
            [](void* owner, const KingdomsWeapon& weapon, uint32_t method) -> uint8_t {
            return spell_behavior(owner, weapon, static_cast<int32_t>(method));
        };
        chase.damage_accepts = [](void* owner, const KingdomsWeapon& weapon, KingdomsUnit& other) {
            return spell_damage(owner, weapon, other);
        };
        chase.can_hit = [](void* owner, KingdomsUnit& actor, KingdomsUnit& other, int32_t slot) {
            return sim::combat::sim_slot_target_range(
                match(owner).announcements, actor, other, static_cast<uint32_t>(slot)
            );
        };
        chase.inside_min_range =
            [](void* owner, KingdomsUnit& actor, KingdomsUnit& other, int32_t slot) -> int32_t {
            return sim::combat::sim_slot_inside_minimum_range(
                match(owner).shot_env.weapons, actor, other, static_cast<uint32_t>(slot)
            );
        };
        chase.weapon_range = [](void* owner, KingdomsUnit& actor, int32_t slot) {
            return sim::combat::sim_spell_range(
                match(owner).shot_env.weapons, actor, static_cast<uint32_t>(slot)
            );
        };
        chase.weapon_min_range = [](void* owner, KingdomsUnit& actor, int32_t slot) {
            return sim::combat::sim_spell_range(
                match(owner).shot_env.weapons,
                actor,
                static_cast<uint32_t>(slot),
                sim::combat::SpellRange::minimum
            );
        };
        chase.set_busy = [](void* owner, KingdomsUnit& actor, int32_t slot) {
            sim::combat::sim_set_weapon_busy(
                actor, static_cast<uint8_t>(slot), {owner, clear_target}
            );
        };
        chase.weapon_target = state.ai_hooks.at(unit.seat_byte).orders.current_target;
        chase.assign_target = state.ai_hooks.at(unit.seat_byte).orders.store_target;
        chase.clear_busy = [](void* owner, KingdomsUnit& actor, int32_t slot) {
            sim::combat::sim_clear_weapon_busy(
                actor, static_cast<uint8_t>(slot), {owner, clear_target}
            );
        };
        chase.movement_open = [](void* owner, const KingdomsUnit& actor) {
            auto& active = match(owner);
            const auto navigator = active.motions.at(actor.motion - 1).navigator;
            return navigator && active.paths.at(navigator - 1).goal != 0;
        };
        chase.circle_goal = [](void* owner,
                               orders::KingdomsOrder& piece,
                               const sim::map::CellPoint& point,
                               int32_t radius) {
            const auto xyz = std::bit_cast<std::array<int32_t, 3>>(point);
            orders::order_attach_circle(
                piece, xyz.data(), static_cast<uint32_t>(radius), match(owner).order_queue
            );
        };
        chase.ring_goal = [](void* owner,
                             orders::KingdomsOrder& piece,
                             const sim::map::CellPoint& point,
                             int32_t outer,
                             int32_t inner) {
            const auto xyz = std::bit_cast<std::array<int32_t, 3>>(point);
            orders::order_attach_ring(
                piece,
                xyz.data(),
                static_cast<uint32_t>(outer),
                static_cast<uint32_t>(inner),
                match(owner).order_queue
            );
        };
        chase.rect_goal =
            [](void* owner, orders::KingdomsOrder& piece, uint32_t cell, uint32_t footprint) {
                orders::order_attach_rect(piece, cell, footprint, match(owner).order_queue);
            };
        if (action == GroundAction::suppress) {
            chase.feature_cell = [](void* owner,
                                    const sim::map::CellPoint& point,
                                    uint32_t& cell,
                                    uint32_t& footprint) -> int32_t {
                const auto& objects = match(owner).feature_objects;
                return sim::features::sim_feature_at_point(
                    objects.game, objects.plots, objects.definitions, point, &cell, &footprint
                );
            };
            chase.accepts_point = [](void* owner,
                                     KingdomsUnit& actor,
                                     const sim::map::CellPoint& point,
                                     int32_t slot) {
                return sim::combat::sim_weapon_accepts_point(
                    match(owner).announcements, actor, point, static_cast<uint32_t>(slot)
                );
            };
            chase.aim_ground = [](void* owner,
                                  KingdomsUnit& actor,
                                  const sim::map::CellPoint& point,
                                  int32_t slot) {
                sim::combat::sim_aim_ground(
                    match(owner).shot_env, actor, point, static_cast<uint32_t>(slot)
                );
            };
            return orders::sim_order_follow_ground(pursuit, unit, order, flags);
        }
        return action == GroundAction::melee
                   ? orders::sim_order_attack_chase(pursuit, unit, order, flags)
                   : orders::sim_order_suppress(pursuit, unit, order, flags);
    }
    case GroundAction::follow:
    case GroundAction::park:
    case GroundAction::wander:
    case GroundAction::standby: {
        orders::ReclaimEnv standby{};
        standby.random_state = env.random_state;
        standby.queue = &queue;
        standby.hooks.context = &state;
        standby.hooks.within_span = hooks.within_span;
        standby.hooks.unit_at = hooks.unit_at;
        standby.hooks.set_weapon_busy = hooks.set_weapon_busy;
        standby.hooks.step_motion = [](void* owner, uint32_t ref) {
            auto& active = match(owner);
            auto& motion = active.motions.at(ref - 1);
            sim::movement::clear_rest_heading(motion, active.paths.at(motion.navigator - 1));
        };
        standby.hooks.definition_of = hooks.unit_definition;
        standby.hooks.prepare_follow = [](void* owner, orders::KingdomsOrder& piece, int32_t goal) {
            auto& queue = match(owner).order_queue;
            queue.hooks.replace_goal(owner, piece, static_cast<uint32_t>(goal));
        };
        if (action == GroundAction::wander)
            return orders::sim_order_standby_mine(standby, unit, def, order, flags);
        if (action == GroundAction::follow) {
            standby.weapons = state.weapons.data();
            standby.weapon_count = static_cast<uint32_t>(state.weapons.size());
            standby.hooks.order_at = hooks.order_at;
            standby.hooks.player_of = unit_owner;
            standby.hooks.credit_at = hooks.credit_at;
            standby.hooks.weapon_unit = state.announcements.calls.weapon_target;
            standby.hooks.motion_word = [](void* owner, uint32_t ref) {
                return match(owner).motions.at(ref - 1).flags;
            };
            standby.hooks.order_link_a = [](void* owner, KingdomsUnit& actor, KingdomsUnit* other) {
                const auto& choice = match(owner).pieces.choice;
                return other ? choice.can_repair(owner, actor, *other) : 0;
            };
            standby.hooks.order_link_b = [](void* owner, KingdomsUnit& actor, KingdomsUnit* other) {
                const auto& choice = match(owner).pieces.choice;
                return other ? choice.can_help_build(owner, actor, *other) : 0;
            };
            standby.hooks.category_words = [](void* owner, uint32_t link) -> const uint32_t* {
                return match(owner).active_types.categories.masks.at(link - 1).data();
            };
            return orders::sim_order_move_seek_pickup(standby, unit, def, order, flags);
        }
        if (action == GroundAction::park) {
            standby.hooks.detach_target =
                [](void* owner, orders::KingdomsOrder& piece, KingdomsUnit* other) {
                    orders::order_rebind_target(piece, other, match(owner).order_queue);
                };
            return orders::sim_order_attack_special(standby, unit, def, order, flags);
        }
        return orders::sim_step_off_formation(standby, unit, order, flags);
    }
    }
    records::not_implemented("ground order");
}

/// The three words of an order's point.
sim::map::CellPoint order_cell_point(const int32_t* point) {
    sim::map::CellPoint where{};
    std::memcpy(static_cast<void*>(&where), point, sizeof where);
    return where;
}

/// Clears a feature: the unit turns to it, works it down and takes it off the map.
int32_t
reclaim_order(Setup& state, KingdomsUnit& unit, sim::orders::KingdomsOrder& order, uint32_t flags) {
    namespace orders = sim::orders;
    const auto& objects = state.feature_objects;
    orders::ReclaimEnv env{};
    env.random_state = state.env.draw_state;
    env.queue = &state.order_queue;
    env.features = objects.definitions.data();
    env.feature_count = static_cast<uint32_t>(objects.definitions.size());
    env.feature_anims = objects.animations.data();
    env.feature_anim_count = static_cast<uint32_t>(objects.animations.size());
    auto& hooks = env.hooks;
    hooks.context = &state;
    hooks.feature_at = [](void* owner, const int32_t* point, uint32_t* cell, uint32_t* footprint) {
        const auto& active = match(owner).feature_objects;
        return sim::features::sim_feature_at_point(
            active.game, active.plots, active.definitions, order_cell_point(point), cell, footprint
        );
    };
    hooks.plot_at = [](void* owner, const int32_t* point) {
        const auto& active = match(owner).feature_objects;
        return sim::map::map_plot_cell_at_world(active.game, active.plots, order_cell_point(point));
    };
    hooks.feature_ready = [](void* owner, const sim::map::MapPlot* plot) {
        const auto& active = match(owner).feature_objects;
        return static_cast<uint8_t>(orders::feature_low_byte_mark(
            plot, active.game, active.definitions.data(), active.animations.data()
        ));
    };
    hooks.ground_height = [](void* owner, const int32_t* point) {
        const auto& active = match(owner).feature_objects;
        return sim::map::map_ground_height(active.game, active.plots, order_cell_point(point));
    };
    hooks.start_script =
        [](void* owner, uint32_t script, const char* name, int32_t callback, int32_t immediate) {
            auto& calls = match(owner).activity;
            calls.start_script(calls.context, script, name, callback, immediate);
        };
    hooks.unit_chatter = unit_chatter;
    hooks.gate_order = [](void*, KingdomsUnit& actor, orders::KingdomsOrder& piece, uint32_t bits) {
        return orders::sim_mark_unless_script_bit(actor, piece, bits);
    };
    hooks.clear_weapon_busy = [](void* owner, KingdomsUnit& actor, uint8_t slot) {
        sim::combat::sim_clear_weapon_busy(actor, slot, {owner, clear_target});
    };
    hooks.motion_word = [](void* owner, uint32_t ref) {
        return match(owner).motions.at(ref - 1).flags;
    };
    hooks.emit_burst = [](void* owner, uint32_t machine, int32_t direction, int32_t sequence) {
        emit_build_effect(owner, machine, direction, sequence);
    };
    hooks.store_decompose_time = [](void*, sim::features::FeatureAnimation& anim, uint32_t time) {
        anim.decompose_time = time;
    };
    hooks.send_feature = [](void* owner, KingdomsUnit& actor, const int32_t* point) {
        (void)sim::features::net_send_map_tile_followup(
            match(owner).feature_events, actor, order_cell_point(point)
        );
    };
    return orders::sim_order_resurrect(
        env, state.game, unit, *unit_definition(&state, unit), order, flags
    );
}

int32_t order_handler(
    void* owner,
    uint32_t handler,
    KingdomsUnit* unit,
    sim::orders::KingdomsOrder& order,
    uint32_t flags
) {
    auto& state = match(owner);
    const auto handles = [&](const char* name) {
        const auto* script = state.labels.script_at(state.labels.find(name));
        return script && script->handler == handler;
    };
    if (!unit)
        records::not_implemented("missing order unit");
    const auto ground = [&](GroundAction action) {
        return ground_order(state, *unit, order, flags, action);
    };
    if (handles("Standing_MoveOrder"))
        return ground(GroundAction::standing_move);
    if (handles("Standing_FireOrder"))
        return ground(GroundAction::standing_fire);
    if (handles("Standing_UnitOrder"))
        return ground(GroundAction::stance);
    if (handles("Stop"))
        return ground(GroundAction::stop);
    if (handles("Paralyze"))
        return ground(GroundAction::paralyze);
    if (handles("SelfDestruct"))
        return ground(GroundAction::self_destruct);
    if (handles("VTOL_StepOut") || handles("VTOL_StepOutStandby") ||
        handles("VTOL_StepOutNoFormation"))
        return ground(GroundAction::air_step_out);
    if (handles("Move_Seek_Pickup"))
        return ground(GroundAction::seek_pickup);
    if (handles("VTOL_Pickup"))
        return ground(GroundAction::air_pickup);
    if (handles("VTOL_Unload"))
        return ground(GroundAction::air_unload);
    if (handles("VTOL_Follow"))
        return ground(GroundAction::air_follow);
    if (handles("AirToGround"))
        return ground(GroundAction::strafe);
    if (handles("VTOL_Evade"))
        return ground(GroundAction::evade);
    if (handles("VTOL_SeekAttack"))
        return ground(GroundAction::seek_attack);
    if (handles("AirToAir"))
        return ground(GroundAction::air_strike);
    if (handles("AirToGroundHover"))
        return ground(GroundAction::hover);
    if (handles("VTOL_Patrol"))
        return ground(GroundAction::air_patrol);
    if (handles("VTOL_LandIfCan"))
        return ground(GroundAction::air_land);
    if (handles("VTOL_Standby"))
        return ground(GroundAction::air_standby);
    if (handles("VTOL_Move_Formation"))
        return ground(GroundAction::air_formation);
    if (handles("VTOL_Move"))
        return ground(GroundAction::fly);
    if (handles("Move_Ground"))
        return ground(GroundAction::move);
    if (handles("Follow_Ground"))
        return ground(GroundAction::follow);
    if (handles("Guard_NoMove"))
        return ground(GroundAction::guard);
    if (handles("Ground_Pickup"))
        return ground(GroundAction::pickup);
    if (handles("Ground_Unload"))
        return ground(GroundAction::unload);
    if (handles("BeCarried"))
        return ground(GroundAction::carried);
    if (handles("GetBuilt"))
        return ground(GroundAction::construction);
    if (handles("Park"))
        return ground(GroundAction::park);
    if (handles("Patrol"))
        return ground(GroundAction::patrol);
    if (handles("Move_Ground_Formation"))
        return ground(GroundAction::formation);
    if (handles("Standby_Wander"))
        return ground(GroundAction::wander);
    if (handles("Standby"))
        return ground(GroundAction::standby);
    if (handles("MakeSelectable"))
        return ground(GroundAction::selectable);
    if (handles("Wait"))
        return ground(GroundAction::wait);
    if (handles("WaitForAttack"))
        return ground(GroundAction::watch);
    if (handles("Attack_NoMove"))
        return ground(GroundAction::stationary_attack);
    if (handles("Attack_Melee"))
        return ground(GroundAction::melee);
    if (handles("Suppress"))
        return ground(GroundAction::suppress);
    if (handles("Attack_Chase"))
        return ground(GroundAction::chase);
    if (handles("AttackUType"))
        return ground(GroundAction::attack_type);
    if (handles("FacingNoFormation")) {
        sim::orders::SeatEnv turn{};
        turn.hooks.context = &state;
        turn.hooks.definition_of = state.sight.definition;
        turn.hooks.motion_from = [](void* context, uint32_t ref) {
            return &match(context).motions.at(ref - 1);
        };
        turn.hooks.set_heading = [](void* context, uint32_t ref, uint16_t heading) {
            auto& active = match(context);
            auto& motion = active.motions.at(ref - 1);
            sim::movement::set_rest_heading(motion, active.paths.at(motion.navigator - 1), heading);
        };
        turn.hooks.clear_heading = [](void* context, uint32_t ref) {
            auto& active = match(context);
            auto& motion = active.motions.at(ref - 1);
            sim::movement::clear_rest_heading(motion, active.paths.at(motion.navigator - 1));
        };
        return sim::orders::sim_order_turn(*unit, order, flags, state.game, turn);
    }
    const bool activate = handles("Activate");
    if (activate || handles("Deactivate")) {
        namespace orders = sim::orders;
        orders::OrderEnv activity{};
        activity.hooks.context = &state;
        activity.hooks.send_activity = send_order_activity;
        // The order table names the on and off actions in this order.
        const auto step = activate ? orders::sim_order_attack_no_move : orders::sim_order_activate;
        return step(activity, *unit, *unit_definition(&state, *unit), order, flags);
    }
    const bool cloak = handles("Cloak_On");
    if (cloak || handles("Cloak_Off")) {
        namespace orders = sim::orders;
        orders::OrderEnv activity{};
        activity.hooks.context = &state;
        activity.hooks.start_script = [](void* owner, uint32_t ref, const char* name) {
            auto& calls = match(owner).activity;
            calls.start_script(calls.context, ref, name, 0, 0);
        };
        const auto step = cloak ? orders::sim_order_deactivate : orders::sim_order_cloak_on;
        return step(activity, *unit, *unit_definition(&state, *unit), order, flags);
    }
    if (handles("VTOL_HelpBuild"))
        return construction_order(state, *unit, order, flags, ConstructionKind::flying_help);
    if (handles("VTOL_MobileBuild"))
        return construction_order(state, *unit, order, flags, ConstructionKind::flying);
    if (handles("MobileBuild"))
        return construction_order(state, *unit, order, flags, ConstructionKind::mobile);
    if (handles("HelpBuild"))
        return construction_order(state, *unit, order, flags, ConstructionKind::help);
    if (handles("RepairUnit"))
        return construction_order(state, *unit, order, flags, ConstructionKind::repair);
    // A factory keeps its rally orders for units completing production.
    if (handles("QMove") || handles("QPatrol"))
        return sim::combat::sim_order_weapon_wait(*unit, order, flags, state.shot_env);
    if (handles("BuildingBuild"))
        return construction_order(state, *unit, order, flags, ConstructionKind::building);
    if (handles("Reclaim"))
        return reclaim_order(state, *unit, order, flags);
    records::not_implemented(state.labels.labels.at(order.kind).name);
}

/// The map addresses a unit by slot, the queue by its packed reference.
int32_t sample_flight_goal(Setup& state, oa_ref32 token, sim::map::CellPoint& point) {
    auto goal = state.read_goal<sim::movement::VtolGoal>(token);
    const auto ref = goal.unit;
    const auto followed = goal.target;
    if (followed)
        goal.target = state.pieces.hooks.unit_for_ref(&state, followed)->slot_index;
    goal.unit = state.pieces.hooks.unit_for_ref(&state, ref)->slot_index;
    const auto result =
        sim::map::map_resolve_aim_position(goal, point, state.env.map, state.env.footprint);
    goal.unit = ref;
    goal.target = followed;
    std::memcpy(state.goal_slot(token), &goal, sizeof goal);
    return result;
}

/// Each live goal starts with the kind and the slot of its owning order.
void bind_order_goals(Setup& setup) {
    namespace orders = sim::orders;
    namespace movement = sim::movement;
    setup.order_queue.goals = &setup.goal_store;
    auto& queue = setup.order_queue.hooks;
    queue.navigator_of = [](void* owner, oa_ref32 motion) {
        return match(owner).motions.at(motion - 1).navigator;
    };
    queue.bind_goal = [](void* owner, oa_ref32 navigator, uint32_t goal) {
        auto& state = match(owner);
        if (auto* flight = state.env.motion.local_flyer(navigator)) {
            movement::path_set_local_vtol_goal(*flight, goal, state.env.navigator_hooks);
            return;
        }
        if (auto* flight = state.remote_flight(navigator)) {
            if (flight->prefix.goal && flight->prefix.goal != goal)
                state.drop_flight_goal(flight->prefix.goal);
            flight->prefix.goal = goal;
            return;
        }
        if (navigator > state.paths.size()) {
            movement::path_set_goal(
                state.remote_paths.at(navigator - state.paths.size() - 1),
                goal,
                state.env.navigator_hooks
            );
            return;
        }
        auto& path = ground_path(&state.paths.at(navigator - 1));
        movement::path_bind_goal(
            path,
            goal,
            {state.env.units, state.env.map.units_end},
            state.game,
            state.env.navigator_hooks
        );
    };
    queue.replace_goal = [](void* owner, orders::KingdomsOrder& order, uint32_t goal) {
        orders::sim_replace_bound_object(order, goal, match(owner).order_queue);
    };
    queue.make_rect = [](void* owner,
                         uint32_t token,
                         orders::KingdomsOrder& order,
                         uint32_t origin,
                         uint32_t extent) {
        auto& state = match(owner);
        const auto* unit = state.pieces.hooks.unit_for_ref(owner, order.bound);
        movement::RectGoal goal{};
        (void)movement::path_init_rect_goal(goal, unit, origin, extent);
        return state.store_goal(token, Setup::rectangle_goal, order, goal);
    };
    queue.make_circle = [](void* owner,
                           uint32_t token,
                           orders::KingdomsOrder& order,
                           int32_t x,
                           int32_t z,
                           uint32_t radius) {
        auto& state = match(owner);
        const auto* unit = state.pieces.hooks.unit_for_ref(owner, order.bound);
        movement::CircleGoal goal{};
        (void)movement::path_init_circle_goal(goal, unit, x, z, static_cast<int32_t>(radius));
        return state.store_goal(token, Setup::circle_goal, order, goal);
    };
    queue.make_ring = [](void* owner,
                         uint32_t token,
                         orders::KingdomsOrder& order,
                         int32_t x,
                         int32_t z,
                         uint32_t outer,
                         uint32_t inner) {
        auto& state = match(owner);
        const auto* unit = state.pieces.hooks.unit_for_ref(owner, order.bound);
        movement::RingGoal goal{};
        (void)movement::path_init_ring_goal(
            goal, unit, x, z, static_cast<int32_t>(outer), static_cast<int32_t>(inner)
        );
        return state.store_goal(token, Setup::ring_goal, order, goal);
    };
    queue.release_goal = [](void* owner, uint32_t goal, int32_t flag) {
        auto& state = match(owner);
        const auto kind = state.goal_owner(goal).kind;
        if (flag != 1 || (kind != orders::flying_target_kind && kind != orders::seek_kind &&
                          !Setup::fixed_goal(kind)))
            records::not_implemented("movement goal release");
        if (kind == orders::flying_target_kind)
            orders::unlink_flying_goal(state.order_queue, goal);
        std::memset(state.goal_slot(goal), 0, orders::goal_slot_bytes);
    };
    auto& nav = setup.env.navigator_hooks;
    nav.mark_goal = [](void* owner, oa_ref32 goal, uint32_t bits) {
        auto& state = match(owner);
        orders::sim_or_child_flag(state.formations.order(state.goal_owner(goal).order), bits);
    };
    nav.sample_goal = [](void* owner, oa_ref32 goal, movement::NavigatorSample* sample) {
        auto& state = match(owner);
        const auto* order = state.formations.order(state.goal_owner(goal).order);
        const auto* unit = order ? state.pieces.hooks.unit_for_ref(owner, order->bound) : nullptr;
        switch (state.goal_owner(goal).kind) {
        case orders::seek_kind: {
            auto seek = state.read_goal<orders::SeekGoal>(goal);
            const auto advanced = orders::air_goal_step(seek, *sample, sliding_links(state));
            std::memcpy(state.goal_slot(goal), &seek, sizeof seek);
            return advanced;
        }
        case orders::flying_target_kind:
            return sample_flight_goal(state, goal, *sample);
        case Setup::ring_goal:
            return movement::path_ring_world_point(
                state.read_goal<movement::RingGoal>(goal), unit, *sample
            );
        case Setup::circle_goal:
            return movement::path_circle_world_point(
                state.read_goal<movement::CircleGoal>(goal), unit, *sample
            );
        case Setup::rectangle_goal:
            return movement::path_rect_world_point(
                state.read_goal<movement::RectGoal>(goal), unit, *sample
            );
        default:
            records::not_implemented("movement goal point");
        }
    };
    nav.order_marks = [](void* owner, const KingdomsUnit* unit) {
        return match(owner).formations.order(unit->node_list)->marks;
    };
    setup.goals.context = &setup;
    setup.goals.goal_accepts = [](void* owner, oa_ref32 goal, const KingdomsUnit* unit) {
        if (!unit)
            records::not_implemented("movement goal unit");
        auto& state = match(owner);
        const auto note_arrival = [&](int32_t accepted) {
            if (accepted && unit == state.ordered_unit && !state.arrived)
                state.arrived = state.game.sim_tick;
            return accepted;
        };
        switch (state.goal_owner(goal).kind) {
        case orders::seek_kind:
            return orders::air_goal_near(state.read_goal<orders::SeekGoal>(goal), *unit);
        case orders::flying_target_kind: {
            struct Query {
                Setup& active;
                oa_ref32 token;
            } query{state, goal};
            movement::VtolGoalHooks hooks{};
            hooks.context = &query;
            hooks.goal_point =
                [](void* context, const movement::VtolGoal&, movement::WorldPoint& out) {
                    auto& q = *static_cast<Query*>(context);
                    sample_flight_goal(q.active, q.token, out);
                };
            const auto flight = state.read_goal<movement::VtolGoal>(goal);
            const auto* target =
                flight.target ? state.pieces.hooks.unit_for_ref(owner, flight.target) : nullptr;
            const auto accepted = movement::sim_unit_reaches_goal(flight, *unit, target, hooks);
            // A flying move first approaches within a wide radius, then aims at the point.
            return (flight.flags & movement::goal_own_radius) ? accepted : note_arrival(accepted);
        }
        case Setup::ring_goal:
            return movement::path_unit_in_ring(state.read_goal<movement::RingGoal>(goal), *unit);
        case Setup::circle_goal:
            return note_arrival(
                movement::path_unit_in_circle(state.read_goal<movement::CircleGoal>(goal), *unit)
            );
        case Setup::rectangle_goal:
            return movement::path_unit_on_rect(state.read_goal<movement::RectGoal>(goal), *unit);
        default:
            records::not_implemented("movement goal arrival");
        }
    };
    setup.goals.goal_finished = [](void* owner, oa_ref32 goal) {
        const auto kind = match(owner).goal_owner(goal).kind;
        if (kind == orders::seek_kind)
            return orders::keep_sliding_goal;
        if (kind == orders::flying_target_kind)
            return movement::path_keep_vtol_goal(match(owner).read_goal<movement::VtolGoal>(goal));
        if (!Setup::fixed_goal(kind))
            records::not_implemented("movement goal retention");
        return movement::path_keep_fixed_goal();
    };
}

void notify_order(void* owner, oa_ref32 slot, int32_t event) {
    sim::orders::sim_or_child_flag(
        match(owner).formations.order(slot), static_cast<uint32_t>(event)
    );
}

/// The script host, motion and order queues all observe the same activity byte.
void bind_activity(Setup& setup) {
    namespace orders = sim::orders;
    auto& activity = setup.activity;
    activity.context = &setup;
    activity.player_from_ref = [](void* owner, oa_ref32 ref) -> KingdomsPlayer* {
        auto& seats = match(owner).game.players;
        return ref && ref <= std::size(seats) ? &seats[ref - 1] : nullptr;
    };
    activity.start_script =
        [](void* owner, oa_ref32 ref, const char* name, int32_t callback, int32_t immediate) {
            namespace us = oa::sim::unit_script;
            auto& state = match(owner);
            if (!ref)
                return;
            if (callback)
                records::not_implemented("activity script callback");
            auto script = state.walk_state.unit_script(ref);
            us::unit_script_call_name(
                script,
                name,
                state.walk_state.names(state.slots.at(ref - 1)),
                oa::sim::script_vm::find_script,
                {},
                us::CallForm::bare,
                immediate ? us::ScriptRun::immediate : us::ScriptRun::deferred
            );
        };
    activity.walk_callbacks = [](void* owner, KingdomsUnit& unit, int32_t code) {
        auto& active = match(owner);
        orders::notify_unit_callbacks(
            unit, active.nodes, code, owner, notify_order, &active.goal_store
        );
    };
    activity.send_notice = [](void* owner, uint32_t from, const orders::ActivityNotice& notice) {
        const auto bytes = std::bit_cast<std::array<uint8_t, sizeof(notice)>>(notice);
        records::net_broadcast_record(match(owner).delivery, from, bytes);
    };
    setup.env.activity = &activity;
    setup.order_queue.activity_hooks = &activity;
    setup.order_queue.hooks.player_from_ref = activity.player_from_ref;
    auto& queue = setup.order_queue.hooks;
    queue.find_script = [](void* owner, KingdomsUnit& actor, const char* name) {
        return oa::sim::script_vm::find_script(match(owner).walk_state.names(actor), name);
    };
    queue.start_script = [](void* owner,
                            KingdomsUnit& actor,
                            int32_t index,
                            int32_t callback,
                            int32_t immediate,
                            int32_t count,
                            int32_t a,
                            int32_t b,
                            int32_t c,
                            int32_t d) {
        start_indexed_script(owner, actor.script, index, callback, immediate, count, a, b, c, d);
    };
    setup.session.hooks.script = [](void* owner,
                                    oa_ref32 ref,
                                    int32_t function,
                                    oa_ref32 callback,
                                    int32_t immediate,
                                    uint8_t count,
                                    std::array<uint32_t, 4> args) {
        start_indexed_script(
            owner,
            ref,
            function,
            static_cast<int32_t>(callback),
            immediate,
            count,
            static_cast<int32_t>(args[0]),
            static_cast<int32_t>(args[1]),
            static_cast<int32_t>(args[2]),
            static_cast<int32_t>(args[3])
        );
    };
    queue.send_script_call = [](void* owner,
                                uint32_t ref,
                                int32_t index,
                                int32_t count,
                                int32_t a,
                                int32_t b,
                                int32_t c,
                                int32_t d) {
        auto& state = match(owner);
        const auto* actor = state.pieces.hooks.unit_for_ref(owner, ref);
        records::net_send_script_call(
            state.session,
            *actor,
            static_cast<int16_t>(index),
            static_cast<uint8_t>(count),
            {static_cast<uint32_t>(a),
             static_cast<uint32_t>(b),
             static_cast<uint32_t>(c),
             static_cast<uint32_t>(d)}
        );
    };
    queue.weapon_slot = [](void* owner, KingdomsUnit& actor) { return chosen_spell(owner, actor); };
    queue.motion_goal = [](void* owner, const KingdomsUnit& unit) {
        auto& state = match(owner);
        const auto navigator = state.motions.at(unit.motion - 1).navigator;
        if (const auto* flight = state.env.motion.local_flyer(navigator))
            return flight->prefix.goal;
        if (const auto* flight = state.remote_flight(navigator))
            return flight->prefix.goal;
        if (navigator > state.paths.size())
            return state.remote_paths.at(navigator - state.paths.size() - 1).goal;
        return navigator ? state.paths.at(navigator - 1).goal : 0u;
    };
    queue.signal_effect = [](void* owner, KingdomsUnit& unit, int32_t code) {
        sim::combat::sim_set_weapon_busy(unit, static_cast<uint8_t>(code), {owner, clear_target});
    };
    queue.script_piece = [](void* owner,
                            uint32_t handler,
                            KingdomsUnit* unit,
                            orders::KingdomsOrder& order,
                            int32_t flags) {
        order_handler(owner, handler, unit, order, static_cast<uint32_t>(flags));
    };
    setup.pieces.hooks.run_handler = [](void* owner,
                                        const orders::ScriptKind& script,
                                        uint32_t ref,
                                        orders::KingdomsOrder& order,
                                        uint32_t flags) {
        auto* unit = match(owner).pieces.hooks.unit_for_ref(owner, ref);
        return order_handler(owner, script.handler, unit, order, flags);
    };
    setup.pieces.issue_hooks = &activity;
    setup.pieces.crt_seed = setup.env.slot_seed;
    auto& piece = setup.pieces.hooks;
    piece.context = &setup;
    piece.definition = setup.sight.definition;
    piece.player_for_seat = [](void* owner, oa_ref32 ref) -> const KingdomsPlayer* {
        return match(owner).activity.player_from_ref(owner, ref);
    };
    piece.unit_for_ref = [](void* owner, oa_ref32 ref) {
        auto& state = match(owner);
        return &orders::seat_selection::unit_at(
            state.game, {state.env.units, static_cast<uint32_t>(state.env.unit_count)}, ref
        );
    };
    setup.order_queue.random_state = setup.env.draw_state;
    setup.order_queue.seats = setup.build_pictures.data();
    setup.walk.world.scripts.context = &setup;
    setup.walk.world.scripts.start_named_script = start_unit_script;
    auto& world = setup.walk.world;
    world.motion.context = &setup;
    world.motion.send_activity = [](void* owner, KingdomsUnit& unit, int32_t kind, int32_t mode) {
        orders::net_send_unit_activity(
            unit, static_cast<uint32_t>(kind), static_cast<uint32_t>(mode), match(owner).activity
        );
    };
    world.motion.accumulate_phase = [](void* owner, KingdomsGame& game, int32_t phase) {
        sim::core::phases::sim_accumulate_phase_cycles(
            game.phase_timer, phase, match(owner).env.phase
        );
    };
    world.motion_plots.context = &setup;
    world.motion_plots.plot_at = [](void* owner, int32_t x, int32_t z) {
        auto& state = match(owner);
        return sim::map::map_plot_cell(state.game, state.env.plots, x, z);
    };
    world.orders = &setup.pieces;
    setup.walk.worker_target = [](void* context, KingdomsUnit& worker) {
        auto& walk = *static_cast<MatchWalk*>(context);
        return sim::orders::sim_worker_target(match(walk.env.calls.context).order_queue, &worker);
    };
}

/// Unit links and movement goals can refer to a slot before its numbered record is visited.
void bind_saved_units(Setup& setup) {
    setup.unit_session.type = mission_type;
    setup.order_queue.hooks.saved_unit =
        [](void* owner, uint32_t word, oa::data::save_bank::Bank& bank) {
            auto& saved = match(owner).saved_units;
            return saved.restore(saved.context, static_cast<uint16_t>(word), bank);
        };
}

/// The same kill record path serves offline play, incoming deaths and pool teardown.
void bind_death(Setup& setup) {
    auto& env = setup.env;
    auto& announcements = setup.announcements;
    auto& death = announcements.death;
    setup.status.finish.announcements = &announcements;
    setup.walk_state.announcements = &announcements;
    setup.session.death = &death;
    setup.order_queue.game = &setup.game;
    setup.order_queue.units = env.units;
    setup.order_queue.unit_count = static_cast<uint32_t>(env.unit_count);
    setup.order_queue.unit_defs = env.defs;
    setup.order_queue.orders = &setup.orders;
    setup.order_queue.hooks.context = &setup;
    setup.pieces.draw_state = env.draw_state;
    death.context = announcements.calls.context = &setup;
    announcements.calls.credit_id = [](void* owner, uint8_t slot) {
        return records::net_player_id(match(owner).session, slot);
    };
    announcements.scripts = setup.walk.world.scripts;
    announcements.scripts.query_script = [](void* owner,
                                            oa_ref32 ref,
                                            const char* name,
                                            int32_t* a,
                                            int32_t* b,
                                            int32_t* c,
                                            int32_t* d) -> int32_t {
        if (!ref)
            return 0;
        auto& state = match(owner);
        auto script = state.walk_state.unit_script(ref);
        const auto names = state.walk_state.names(state.slots.at(ref - 1));
        const auto status = oa::sim::unit_script::unit_script_query_name(
            script, name, names, oa::sim::script_vm::find_script, a, b, c, d
        );
        if (status == oa::sim::unit_script::ScriptCallStatus::fault)
            records::not_implemented("unit script query");
        return status == oa::sim::unit_script::ScriptCallStatus::started;
    };
    announcements.scripts.refresh_piece_transforms = [](void* owner, KingdomsUnit* unit) {
        auto& state = match(owner);
        auto& model = match_model(owner, unit->script_machine);
        if (!model.state || !model.geometry)
            records::not_implemented("blood model");
        present::model::render_build_object_rotation(*model.state, *unit, model.geometry->pieces());
        state.posed = &model;
    };
    announcements.scripts.resolve_vertices = [](void* owner, oa_ref32 ref) {
        auto* model = match(owner).posed;
        if (!model)
            records::not_implemented("blood piece vertices");
        const auto links = model->table().links;
        return links.vertices(links.context, ref);
    };
    announcements.calls.pieces = [](void* owner, const KingdomsUnit& unit) {
        auto& model = match(owner).models.at(unit.script_machine - 1);
        if (!model.state || !model.geometry)
            records::not_implemented("spell model");
        return model.table();
    };
    bind_hail(setup);
    setup.shot_hooks.scripts = announcements.scripts;
    setup.shot_hooks.pieces = [](void* owner, const KingdomsUnit& unit, uint32_t, int32_t) {
        return match(owner).announcements.calls.pieces(owner, unit);
    };
    auto& trails = setup.shot_hooks.trails;
    trails.context = &setup;
    trails.step = [](void* owner, oa_ref32 ref) -> uint8_t {
        auto& state = match(owner);
        return effects::render_reap_life_particles(
            flame_emitter(state, ref).list, state.flame_store
        );
    };
    trails.emit = [](void* owner,
                     oa_ref32 ref,
                     uint32_t count,
                     const sim::map::CellPoint& at,
                     const sim::map::CellPoint& velocity,
                     int32_t life) {
        auto& state = match(owner);
        auto& emitter = flame_emitter(state, ref);
        auto& store = state.flame_store;
        // The batch may use the last free slot partway through an append.
        if (store.nodes.size() - store.used < count) {
            constexpr size_t block = 8192 / sizeof(effects::ParticleNode<effects::FlameParticle>);
            state.flame_nodes.resize(store.used + std::max<size_t>(block, count));
            store.nodes = state.flame_nodes;
        }
        effects::render_splice_particle_records(emitter, store, count, at, velocity, life);
    };
    setup.shot_env.calls.release_attachment = [](void* owner, oa_ref32 ref, int32_t flags) {
        auto& state = match(owner);
        if (ref > hail_base) {
            state.hail_sprays.at(ref - hail_base - 1).reset();
            return;
        }
        if (ref > wave_base) {
            auto& wave = state.waves.at(ref - wave_base - 1);
            wave.list = {};
            wave.store = {};
            return;
        }
        auto& emitter = flame_emitter(state, ref);
        if (effects::render_release_flames(
                emitter.list,
                state.flame_store,
                static_cast<uint8_t>(flags),
                static_cast<oa_ref32>(ModelEmitter::inactive)
            ))
            state.flames.at(ref - 1).reset();
    };
    setup.shot_hooks.remote = [](void* owner,
                                 const defs::LoadedWeapon& spell,
                                 KingdomsShot& shot,
                                 sim::combat::ShotEnv& shots) {
        const auto impact = wave_impact(spell.assets.kind);
        if (!impact)
            records::not_implemented("remote effect");
        WaveContext wave{match(owner), spell.assets, shot};
        const auto area = beam_area(wave.state);
        sim::combat::sim_step_wave(wave.assets.remote, shot, shots, wave.hooks(), *impact, &area);
    };
    setup.shot_hooks.guided = [](void* owner,
                                 const KingdomsGuidedBehavior& guide,
                                 KingdomsShot& shot,
                                 sim::combat::ShotEnv& shots) {
        auto& active = match(owner);
        sim::combat::sim_step_guided_shot(
            guide, shot, shots, active.announcements, active.shot_hooks.flight
        );
    };
    announcements.calls.weapon_target = [](void* owner, KingdomsUnit& unit, uint32_t slot) {
        return sim::combat::sim_weapon_target(match(owner).shot_env, unit, slot);
    };
    announcements.calls.aim =
        [](void* owner, oa_ref32 behavior, KingdomsUnit& unit, KingdomsWeaponSlot& slot) {
            return sim::combat::sim_aim_weapon(match(owner).announcements, behavior, unit, slot);
        };
    announcements.calls.direct_aim =
        announcements.calls.keep_shot = [](void* owner, oa_ref32 behavior) -> int32_t {
        return match(owner).walk_state.melee_spell(behavior);
    };
    setup.shot_env.calls.hits_unit = announcements.calls.direct_aim;
    announcements.calls.solve_aim = [](void* owner,
                                       oa_ref32 behavior,
                                       KingdomsUnit& unit,
                                       KingdomsWeaponSlot& slot,
                                       const sim::map::CellPoint& delta) {
        using enum defs::BehaviorKind;
        auto& state = match(owner);
        switch (state.walk_state.spell_kind(behavior)) {
        case melee:
        case dropped:
        case remote_mind:
        case remote_frozen:
        case remote_other:
        case earthquake:
        case hail:
            // These spells leave the slot angles unchanged.
            return;
        case ballistic:
            return sim::combat::sim_store_ballistic_aim(
                state.types.weapons.at(behavior - 1).assets.ballistic,
                unit,
                slot,
                delta,
                state.shot_env
            );
        case wandering:
            return sim::core::battle::sim_store_tick_in_pair(state.game, slot);
        default:
            return sim::combat::sim_store_aim_angles(unit, slot, delta);
        }
    };
    announcements.calls.point_range = [](void* owner,
                                         oa_ref32 behavior,
                                         const KingdomsUnit& unit,
                                         const sim::map::CellPoint& point,
                                         const KingdomsWeapon& spell) -> int32_t {
        using enum defs::BehaviorKind;
        auto& state = match(owner);
        const int32_t xyz[]{point.x, point.y, point.z};
        switch (state.walk_state.spell_kind(behavior)) {
        case melee:
            return sim::combat::sim_point_in_footprint(unit, point);
        case ballistic:
            return sim::combat::sim_ballistic_point_in_range(
                state.types.weapons.at(behavior - 1).assets.ballistic,
                unit,
                point,
                spell,
                state.game
            );
        case dropped:
            return sim::combat::sim_forward_point_range(unit, xyz, spell);
        default:
            return sim::combat::sim_point_in_weapon_range(unit, xyz, spell);
        }
    };
    announcements.calls.unit_range = [](void* owner,
                                        oa_ref32 behavior,
                                        const KingdomsUnit& actor,
                                        const KingdomsUnit& target,
                                        const KingdomsWeapon& spell) {
        using enum defs::BehaviorKind;
        auto& state = match(owner);
        switch (match(owner).walk_state.spell_kind(behavior)) {
        case melee:
            return sim::movement::sim_footprints_overlap(actor, target, 0);
        case ballistic:
            return sim::combat::sim_ballistic_target_in_range(
                state.types.weapons.at(behavior - 1).assets.ballistic,
                actor,
                target,
                spell,
                state.game
            );
        case dropped:
            return sim::combat::sim_forward_target_range(actor, target, spell);
        default:
            return sim::combat::sim_target_in_weapon_range(actor, target, spell);
        }
    };
    announcements.calls.send_aim =
        [](void* owner, const KingdomsUnit& unit, uint16_t heading, uint16_t pitch, uint8_t slot) {
            records::net_send_aim(match(owner).session, unit, heading, pitch, slot);
        };
    announcements.calls.ready =
        [](void* owner, oa_ref32 behavior, KingdomsUnit& unit, KingdomsWeaponSlot& slot) {
            return sim::combat::sim_weapon_ready(match(owner).announcements, behavior, unit, slot);
        };
    announcements.calls.slot_position = [](void*, const KingdomsWeaponSlot& slot) {
        return sim::combat::read_target(slot).position;
    };
    announcements.calls.local_route = [](void* owner) {
        return oa::netgame::match_records::
            first_machine_player_id<KingdomsPlayer, records::SetupSeatAccess>(
                {match(owner).game.players, OA_KINGDOMS_PLAYER_COUNT}, records::setup_seat_rules
            );
    };
    auto& carry = setup.walk.world.ground.carry;
    env.calls.send_carry_link = [](void* owner,
                                   KingdomsUnit& child,
                                   int32_t parent,
                                   int32_t piece,
                                   int32_t mode,
                                   int32_t play) {
        auto& state = match(owner);
        auto& ground = state.walk.world.ground;
        auto* carrier = parent == 0
                            ? nullptr
                            : state.pieces.hooks.unit_for_ref(owner, static_cast<oa_ref32>(parent));
        ground.send_carry_link(ground.carry, child, carrier, piece, mode, play);
    };
    carry.game = &setup.game;
    carry.context = &setup;
    carry.units = {env.units, static_cast<size_t>(env.unit_count)};
    carry.local_route = announcements.calls.local_route;
    carry.broadcast_record = [](void* owner, uint32_t from, const KingdomsCarryRecord& record) {
        const auto bytes = std::bit_cast<std::array<uint8_t, sizeof(record)>>(record);
        return records::net_broadcast_record(match(owner).delivery, from, bytes);
    };
    carry.motion = [](void* owner, oa_ref32 ref) { return &match(owner).motions.at(ref - 1); };
    carry.seat = [](void* owner, oa_ref32 ref) -> const KingdomsPlayer* {
        return match(owner).activity.player_from_ref(owner, ref);
    };
    carry.definition = setup.sight.definition;
    carry.grid_cell = [](void* owner, const KingdomsUnit& actor) {
        return linked_cell(match(owner), actor.grid_cell);
    };
    carry.play_sound = play_transfer;
    carry.spawn_effect = [](void* owner, const sim::map::CellPoint& at, oa_ref32 picture) {
        append_sprite(match(owner), at, picture);
    };
    carry.refresh = [](void* owner, KingdomsUnit& actor) {
        auto& active = match(owner);
        ui::hud::Desktop desktop{active.game, active.walk.world.ground.carry.units};
        ui::hud::recheck_unit_selection(desktop, actor);
    };
    carry.queue_becarried = [](void* owner, KingdomsUnit& actor) {
        sim::orders::sim_queue_becarried(actor, match(owner).pieces);
    };
    announcements.calls.send_projectile = broadcast_notice<sim::combat::ProjectileNotice>;
    announcements.calls.send_hit = broadcast_notice<sim::combat::HitRecord>;
    announcements.calls.apply_hit = [](void* owner, const sim::combat::HitRecord& hit) {
        auto& state = match(owner);
        const auto seat = state.slots.at(hit.target).seat_byte;
        auto& reactions = state.builders.at(seat).squad;
        sim::combat::HitEnv hit_env{state.order_queue, reactions, state.announcements.scripts};
        hit_env.blood = state.visual.pixel_sampling;
        hit_env.effects.context = owner;
        hit_env.effects.make_emitter = make_spray;
        hit_env.calls.context = owner;
        hit_env.calls.emit = emit_spray;
        hit_env.calls.model = [](void* context, oa_ref32 link) -> sim::combat::HitModel {
            auto& model = match(context).models.at(link - 1).state;
            if (!model)
                records::not_implemented("hit model");
            return {&model->object, model->pieces.data()};
        };
        sim::combat::net_handle_weapon_hit(hit_env, hit);
    };
    setup.session.links = &carry;
    setup.session.hooks.hit = announcements.calls.apply_hit;
    setup.session.scripts = announcements.scripts;
    announcements.calls.send_death = broadcast_notice<pool::KillRecord>;
    death.credit_seat = [](void* owner, uint32_t id) {
        return records::net_find_player_slot(match(owner).session, id);
    };
    death.mark_death = [](void* owner, KingdomsUnit& unit, int32_t which) {
        sim::orders::sim_drop_order_pieces(unit, static_cast<uint32_t>(which), match(owner).pieces);
    };
    death.assign_squad = env.calls.assign_squad;
    death.stop_orders = [](void* owner, KingdomsUnit& unit, int32_t all) {
        auto& shots = match(owner).shot_env;
        sim::combat::sim_retire_owned_shots(shots, sim::combat::ref_of(shots.units, &unit), all);
    };
    bind_order_goals(setup);
    auto& nav = env.navigator_hooks;
    nav.context = &setup;
    nav.release_search = [](void* owner, oa_ref32 search, sim::movement::Navigator* path) {
        auto& state = match(owner);
        if (!search || search != state.game.ai_search)
            records::not_implemented("match path search");
        auto& unit = state.slots.at(path->unit);
        auto& motion = state.motions.at(unit.motion - 1);
        const auto slot = static_cast<oa_ref32>(path - state.paths.data()) + 1;
        auto* move = movement_class(state, motion.movement_class);
        if (!move && state.search.goal_slot == slot && state.search.footprint)
            records::not_implemented("path movement class");
        sim::movement::path_release_search_if_match(
            state.search,
            &unit,
            &motion,
            slot,
            move,
            !move ? nullptr
                  : &state.passability.grids.at(static_cast<size_t>(move - state.movement.classes))
        );
    };
    nav.set_navigator_active = [](void* owner, sim::movement::Navigator* path, int32_t active) {
        auto& state = match(owner);
        const auto& unit = state.slots.at(path->unit);
        sim::movement::path_note_path_active(
            *path,
            active,
            state.game.players[unit.seat_byte],
            state.active_paths,
            {state.env.units, state.env.map.units_end}
        );
    };
    death.stop_motion = [](void* owner, KingdomsUnit&, units::UnitMotion& block, int32_t goal) {
        auto& state = match(owner);
        state.order_queue.hooks.bind_goal(owner, block.navigator, static_cast<oa_ref32>(goal));
    };
    env.calls.release_navigator = [](void* owner, oa_ref32 ref, int32_t) {
        auto& state = match(owner);
        if (auto* flight = state.remote_flight(ref)) {
            if (flight->prefix.goal)
                state.drop_flight_goal(flight->prefix.goal);
            *flight = {};
            return;
        }
        if (ref > state.paths.size()) {
            auto& remote = state.remote_paths.at(ref - state.paths.size() - 1);
            if (remote.kind != sim::movement::navigator_kind_remote_path || remote.goal)
                records::not_implemented("release remote path goal");
            remote = {};
            return;
        }
        auto& path = state.paths.at(ref - 1);
        if (path.kind != sim::movement::navigator_kind_waypoint_path)
            records::not_implemented("release non-ground navigator");
        sim::movement::path_release_ground_path(path, state.game, state.env.navigator_hooks);
    };
    death.find_dying = setup.order_queue.hooks.find_script;
    death.run_dying = [](void* owner,
                         KingdomsUnit& unit,
                         const char* name,
                         int32_t callback,
                         int32_t now,
                         int32_t count,
                         uint8_t high,
                         int32_t a,
                         int32_t b,
                         int32_t c) {
        return start_unit_script(
            owner, unit.script, name, static_cast<oa_ref32>(callback), now, count, high, a, b, c
        );
    };
    death.run_killed = [](void* owner,
                          KingdomsUnit& unit,
                          const char* name,
                          int32_t callback,
                          int32_t now,
                          int32_t count,
                          int32_t severity,
                          uint8_t low,
                          uint8_t high,
                          int32_t tail) {
        start_unit_script(
            owner,
            unit.script,
            name,
            static_cast<oa_ref32>(callback),
            now,
            count,
            severity,
            low,
            high,
            tail
        );
    };
    death.clear_callbacks = [](void* owner, KingdomsUnit& unit) {
        sim::orders::sim_clear_unit_callbacks(match(owner).order_queue, unit, notify_order);
    };
    death.hold = [](void* owner, const KingdomsUnit& unit) -> int8_t {
        return static_cast<int8_t>(
            match(owner).models.at(unit.script_machine - 1).state->object.silhouette
        );
    };
    death.clear_hold = [](void* owner, KingdomsUnit& unit) {
        match(owner).models.at(unit.script_machine - 1).state->object.silhouette = 0;
    };
    death.announce_death =
        env.calls.send_unit_death = [](void* owner, KingdomsUnit& unit, int32_t kind) {
            sim::combat::net_send_unit_death(match(owner).announcements, unit, kind);
        };
    env.calls.mission_word_three = [](void* owner, uint32_t id) {
        auto& active = match(owner);
        if (auto* player = records::net_death_notice_player(active.game, id))
            active.env.calls.mission_word_two(owner, *player);
    };
    auto& piece = setup.pieces.hooks;
    piece.lookup_text = [](void* owner, const char* key) {
        return data::languages::translate(&match(owner).battle_labels, key);
    };
    piece.post_text =
        [](void* context, const char* line, uint32_t kind, uint32_t code, uint8_t seat) {
            auto& active = match(context);
            auto& console = active.commands.state;
            const auto playback = match_playback(active);
            const auto* previous = console.playback;
            console.playback = &playback;
            ui::console::net_handle_chat(
                console, line, static_cast<uint8_t>(kind), static_cast<uint16_t>(code), seat
            );
            console.playback = previous;
        };
    env.calls.mission_word_two = [](void* owner, KingdomsPlayer& player) {
        ui::hud::DeathTextHooks hooks{};
        hooks.context = owner;
        hooks.lookup = match(owner).pieces.hooks.lookup_text;
        hooks.post =
            [](void* context, const char* line, uint8_t kind, uint16_t code, uint8_t seat) {
                auto& orders = match(context).pieces.hooks;
                orders.post_text(orders.context, line, kind, code, seat);
            };
        ui::hud::ui_hud_post_death_text(player, match(owner).runtime_seed, hooks);
    };
}

/// Local result checks and placement replies consult the same end conditions.
goals::Controller& current_victory(Setup& active) {
    auto& victory = active.objectives;
    const auto& lists = active.end.lists;
    victory.enabled = lists.enabled;
    victory.scripted = lists.scripted;
    victory.won = lists.win;
    return victory;
}

sim::core::session::SeatInfoHooks victory_seats(Setup& active) {
    return {&active, [](void* context, const KingdomsPlayer& seat) {
                return player_info(context, seat.player_info);
            }};
}

/// The first sixteen references name victories, the next sixteen defeats.
goals::Condition& objective_at(Setup& state, oa_ref32 ref) {
    auto& list = state.objectives;
    const auto index = ref - 1;
    if (index < static_cast<uint32_t>(list.victory_count))
        return list.victory[index];
    const auto loss = index - outcome::group_capacity;
    if (loss < static_cast<uint32_t>(list.defeat_count))
        return list.defeat[loss];
    records::not_implemented("mission objective reference");
}

/// Resolves both inclusive seat windows anew after the pool has been allocated.
goals::Hooks objective_hooks(Setup& state) {
    goals::Hooks hooks{};
    hooks.context = &state;
    const auto units = [&](size_t seat) -> std::span<const KingdomsUnit> {
        const auto range = seat_units(&state, state.game.players[seat]);
        return {range.begin, range.end + 1};
    };
    hooks.local = units(0);
    hooks.enemy = units(1);
    const auto& script = state.load.script_hooks.owner;
    hooks.unit_def = script.unit_def;
    hooks.type_id = mission_type;
    hooks.carrier = [](void* owner, const KingdomsUnit& unit) {
        return match(owner).end_hooks.carrier(owner, unit.carrier);
    };
    hooks.play_named_sound = script.play_named_sound;
    hooks.visit_area = [](void* owner,
                          const sim::map::CellPoint& point,
                          int32_t radius,
                          goals::RadiusVisitor visitor) {
        sim::map::sim_visit_area(
            point,
            radius,
            match(owner).env.map,
            [](void* data, KingdomsUnit& unit) {
                (*static_cast<goals::RadiusVisitor*>(data))(unit);
            },
            &visitor
        );
    };
    return hooks;
}

/// Dispatches the destruction event to the condition that owns the count or latch.
void objective_destroyed(void* owner, oa_ref32 ref, const KingdomsUnit& unit) {
    auto& state = match(owner);
    auto& goal = objective_at(state, ref);
    auto& script = state.load.script_hooks.owner;
    using enum goals::Kind;
    switch (goal.kind) {
    case kill_enemy_commander:
    case commander_killed: {
        outcome::Condition check{outcome::Kind::commander, goal.satisfied, goal.celebrated};
        if (goal.kind == kill_enemy_commander)
            outcome::sim_note_enemy_commander(check, unit, script);
        else
            outcome::sim_note_commander_dead(check, unit, script);
        goal.satisfied = check.satisfied;
        goal.celebrated = check.celebrated;
        break;
    }
    case kill_all_mobile_units:
        goals::sim_test_kill_all_mobile_units(goal, unit, objective_hooks(state));
        break;
    case kill_all_of_type:
        goals::sim_test_kill_all_of_type(goal, unit, objective_hooks(state));
        break;
    case kill_unit_type:
        goals::sim_count_kill_unit_type(goal, unit, objective_hooks(state));
        break;
    case all_units_killed_of_type: {
        outcome::TypeSearch check{};
        check.check.state = {outcome::Kind::wiped, goal.satisfied, goal.celebrated};
        std::copy_n(goal.type_name, sizeof goal.type_name, check.type_name);
        check.type_index = goal.type_index;
        check.found = goal.units_counted;
        outcome::sim_note_type_wiped(check, unit, script);
        goal.satisfied = check.check.state.satisfied;
        goal.type_index = check.type_index;
        goal.units_counted = check.found;
        break;
    }
    case unit_type_killed: {
        outcome::Quota check{};
        std::copy_n(goal.type_name, sizeof goal.type_name, check.type_name);
        check.kills_left = goal.kills_left;
        check.satisfied = goal.satisfied;
        outcome::sim_note_type_killed(check, unit, script);
        goal.satisfied = check.satisfied;
        goal.kills_left = check.kills_left;
        break;
    }
    default:
        break;
    }
}

/// Returns the full condition word, scanning the map only for spatial rules.
uint32_t query_objective(void* owner, oa_ref32 ref) {
    auto& state = match(owner);
    auto& goal = objective_at(state, ref);
    if (state.chapter)
        ++state.chapter->queries.at(ref - 1);
    using enum goals::Kind;
    switch (goal.kind) {
    case move_unit_to_radius:
        return static_cast<uint32_t>(goals::sim_scan_move_to_radius(goal, objective_hooks(state)));
    case unit_type_passes_x:
    case unit_type_passes_z:
        return static_cast<uint32_t>(goals::sim_walk_unit_type_pass(goal, objective_hooks(state)));
    case build_unit_type:
        return static_cast<uint32_t>(goals::sim_walk_build_unit_type(goal, objective_hooks(state)));
    case all_units_killed: {
        outcome::UnitCheck check{{outcome::Kind::all_killed, goal.satisfied, goal.celebrated}};
        const auto result = outcome::sim_test_seat_cleared(check, state.env, state.end_hooks);
        goal.satisfied = check.state.satisfied;
        return result;
    }
    case any_unit_passes_x:
    case any_unit_passes_z: {
        outcome::Line check{};
        check.check.state = {
            goal.kind == any_unit_passes_x ? outcome::Kind::pass_x : outcome::Kind::pass_z,
            goal.satisfied,
            goal.celebrated
        };
        check.line = goal.line;
        const auto result = outcome::sim_scan_second_seat(check, state.env);
        goal.satisfied = check.check.state.satisfied;
        return result;
    }
    case destroy_all_units:
        return goals::sim_test_destroy_all_units(goal, state.game, objective_hooks(state));
    case victory_timer:
    case death_timer:
        return goals::sim_test_mission_timer(goal, state.game);
    default:
        return goal.result();
    }
}

/// Both local conversion requests report the original unit to the mission before placement.
uint32_t convert_unit(void* owner, KingdomsUnit& unit, KingdomsPlayer& target, int32_t) {
    auto& state = match(owner);
    records::ConvertHooks hooks{};
    hooks.context = owner;
    hooks.mission_convert = [](void* context, oa_ref32 ref, KingdomsUnit& original) {
        auto& active = match(context);
        if (ref != active.game.mission_end)
            records::not_implemented("mission end reference");
        outcome::sim_fanout_end_slot2(active.end.lists, original, active.end_hooks);
    };
    return records::net_send_unit_convert(
        state.delivery, state.announcements, hooks, unit, target, nullptr
    );
}

/// The result can arrive before the requested picture. Capture that same frame.
void report_result(Setup& state, const char* result) {
    state.snapshot_tick = state.sampled;
    *state.report << result << " at tick " << state.game.sim_tick << ".\n";
}

void bind_player_status(Setup& setup) {
    auto& status = setup.status;
    auto& services = status.hooks;
    services.context = &setup;
    services.mission_kind = setup.hooks.session_kind;
    // Direct LAN games have neither an online launch record nor a reporting library.
    if (setup.room)
        services.send_status =
            [](void* owner, KingdomsPlayer& seat, uint32_t destination, uint8_t request) {
                match(owner).room->send_status(seat, destination, request);
            };
    else if (setup.recorded)
        services.send_status = [](void*, KingdomsPlayer&, uint32_t, uint8_t) {};
    services.step_countdown = [](void*) {
        netgame::match_status::core_step_countdown_timer(nullptr, false, {});
    };
    setup.hooks.step_countdown = services.step_countdown;
    services.info = [](void* owner, oa_ref32 ref) -> const KingdomsPlayerInfo& {
        return *player_info(owner, ref);
    };
    services.pool = [](void* owner, oa_ref32 ref) -> const KingdomsPlayerPool& {
        return match(owner).pools.at(ref - 1);
    };
    services.squads = [](void* owner, oa_ref32 ref) -> netgame::match_status::SquadStep {
        auto& active = match(owner);
        const auto index = ref - 1;
        return {
            active.order_tables.at(index),
            active.knowledge.at(index).value().owned,
            active.clock.generator,
            active.ai_hooks.at(index)
        };
    };
    status.nearby.context = &setup;
    status.nearby.refresh_counts = [](void* owner, sim::orders::SeatPicture& picture) {
        auto& active = match(owner);
        for (auto& data : active.knowledge) {
            if (data && data->picture == &picture) {
                sim::ai::knowledge::sim_refresh_ai_counts(
                    *data, active.game, active.clock.generator
                );
                return;
            }
        }
        records::not_implemented("seat picture");
    };
    status.finish.context = &setup;
    status.finish.display = &setup.display;
    status.finish.clock.seconds = elapsed;
    status.finish.victory = [](void* owner, int32_t) { report_result(match(owner), "Victory"); };
    status.finish.defeat = [](void* owner, int32_t) { report_result(match(owner), "Defeat"); };
    status.finish.sweep_enabled = [](void* owner) -> uint8_t {
        return skirmish_map_sweep(match(owner).script);
    };
    setup.end_hooks.context = &setup;
    setup.end_hooks.carrier = [](void* owner, oa_ref32 ref) -> const KingdomsUnit* {
        return match(owner).pieces.hooks.unit_for_ref(owner, ref);
    };
    setup.end_hooks.save = [](void* owner, oa_ref32 ref, oa::data::save_bank::Bank& bank) {
        goals::save_victory_condition(objective_at(match(owner), ref), &bank);
    };
    setup.end_hooks.load = [](void* owner, oa_ref32 ref, oa::data::save_bank::Bank& bank) {
        goals::load_victory_condition(objective_at(match(owner), ref), &bank);
    };
    setup.end_hooks.query = query_objective;
    setup.end_hooks.destroyed = objective_destroyed;
    setup.end_hooks.second = [](void* owner, oa_ref32 ref, const KingdomsUnit& unit) {
        auto& state = match(owner);
        auto& goal = objective_at(state, ref);
        if (goal.kind == goals::Kind::capture_unit_type)
            goals::sim_test_capture_unit_type(goal, unit, objective_hooks(state));
    };
    // All eighteen mission conditions inherit the empty placement event.
    setup.end_hooks.third = [](void* owner, oa_ref32 ref, const KingdomsUnit& unit) {
        objective_at(match(owner), ref).placed(unit);
    };

    setup.end_hooks.timed = [](void* owner) -> uint8_t { return match(owner).timed_defeat; };
    services.lost = [](void* owner, oa_ref32 ref) -> int32_t {
        auto& active = match(owner);
        if (ref != active.game.mission_end)
            records::not_implemented("mission end reference");
        if (active.chapter)
            ++active.chapter->defeat_checks;
        return static_cast<int32_t>(
            outcome::sim_poll_mission_end(active.end, active.env, active.end_hooks)
        );
    };
    services.won = [](void* owner, oa_ref32 ref) -> int32_t {
        auto& active = match(owner);
        if (ref != active.game.mission_end)
            records::not_implemented("mission end reference");
        // A watcher has no side in the battle. The recording decides when it ends.
        if (active.recorded)
            return 0;
        if (active.chapter)
            ++active.chapter->victory_checks;
        auto& victory = current_victory(active);
        const auto info = victory_seats(active);
        goals::Hooks hooks{};
        hooks.context = owner;
        hooks.campaign_victory = [](void* context, goals::Controller&) {
            const auto& state = match(context);
            return outcome::sim_end_list_all_pass(state.end.lists, state.game, state.end_hooks) !=
                   0;
        };
        return goals::sim_handle_game_end_check(
            victory, active.selected.header, active.game, info, hooks
        );
    };
    services.radar = [](void* owner) -> oa_ref32 {
        auto& active = match(owner);
        return active.hooks.effect_slot(owner) ? 1u : 0u;
    };
    services.mark_units = [](void* owner, oa_ref32 ref) {
        auto& active = match(owner);
        if (ref != 1 || !active.battle_map)
            records::not_implemented("battle map");
        netgame::match_status::RadarSightHooks sight{};
        sight.context = owner;
        sight.area = [](void* context,
                        const sim::map::CellPoint& point,
                        int32_t radius,
                        void (*visit)(void*, KingdomsUnit&),
                        void* data) {
            sim::map::sim_visit_area(point, radius, match(context).env.map, visit, data);
        };
        sight.nearby =
            [](void* context, int32_t seat, const sim::map::CellPoint& point, int32_t radius) {
                return sim::orders::any_unit_inside_radius(
                    seat, point, radius, match(context).status.pictures
                );
            };
        const auto& seat = active.game.players[active.game.periodic_seat];
        netgame::match_status::net_mark_units_to_draw(
            active.env.map,
            *player_info(owner, seat.player_info),
            active.rules,
            active.sight.buffers,
            sight
        );
    };
    services.refresh_map = [](void* owner, oa_ref32 ref) {
        auto& active = match(owner);
        if (ref != 1 || !active.battle_map)
            records::not_implemented("battle map");
        active.sight.arm_object(owner, active.battle_map->blink);
    };
}

void battle_unit_command(
    ui::console::CommandContext& command, const ui::console::CommandLine& line
);
void battle_self_destruct(ui::console::CommandContext& command, const ui::console::CommandLine&);

/// Supplies the live command, seat and desktop to numbered squad and bookmark actions.
template <auto Action>
void battle_numbered_command(
    ui::console::CommandContext& command, const ui::console::CommandLine& line
) {
    namespace knowledge = sim::ai::knowledge;
    namespace console = ui::console;
    auto& state = match(command.hooks.context);
    knowledge::SquadCommandHooks hooks{};
    hooks.context = &command;
    hooks.token_int = [](void*, void* text, int32_t index, int32_t fallback) {
        return console::console_get_token_int(
            *static_cast<const console::CommandLine*>(text), index, fallback
        );
    };
    hooks.token_text = [](void*, void* text, int32_t index, const char* fallback) {
        return console::console_get_token(
            *static_cast<const console::CommandLine*>(text), index, fallback
        );
    };
    hooks.set_formation = [](void* context, KingdomsPlayer& player, int32_t slot, int32_t mode) {
        auto& active = *static_cast<console::CommandContext*>(context);
        set_squad_formation(active.hooks.context, &player, slot, mode);
    };
    hooks.assign_selection = [](void* context, int32_t slot) {
        auto& active = *static_cast<console::CommandContext*>(context);
        ui::hud::ui_hud_file_control_group(
            *active.desktop, slot, match(active.hooks.context).env.calls
        );
    };
    hooks.recall_squad = [](void* context, int32_t slot, int32_t additive) -> uint8_t {
        auto& active = *static_cast<console::CommandContext*>(context);
        return ui::hud::recall_squad(*active.desktop, static_cast<uint32_t>(slot), additive != 0);
    };
    hooks.play_named_sound =
        [](void* context, const char* name, int32_t priority, int32_t repeat, int32_t volume) {
            auto& active = *static_cast<console::CommandContext*>(context);
            auto& sounds = match(active.hooks.context).named_build;
            sounds.play_build_sound(sounds.context, name, priority, repeat, volume);
        };
    auto tokens = line;
    if constexpr (requires { Action(&tokens, state.game, hooks, state.view_radar); })
        Action(&tokens, state.game, hooks, state.view_radar);
    else if constexpr (requires { Action(&tokens, state.game, hooks); })
        Action(&tokens, state.game, hooks);
    else
        Action(&tokens, hooks);
}

/// Binds category filters to the definitions and selection of this match.
void bind_selection_filters(Setup& setup) {
    namespace console = ui::console;
    constexpr size_t select_units = 6, add_units = 7, matching_units = 9, visible_units = 10,
                     add_visible = 11, matching_visible = 12;
    auto& handlers = setup.commands.handlers;
    handlers[select_units] = console::console_select_units;
    handlers[add_units] = console::console_select_units_add;
    handlers[visible_units] = console::console_select_units_on_screen;
    handlers[add_visible] = console::console_select_units_on_screen_add;
    handlers[matching_units] = console::console_select_all_units_selected_type;
    handlers[matching_visible] = console::console_select_units_on_screen_selected_type;

    auto& filters = setup.commands.state.unit_filters;
    filters.context = &setup;
    filters.token_count = [](void*, const void* source) {
        return static_cast<const console::CommandLine*>(source)->tokens.count;
    };
    filters.token_word = [](void*, const void* source, int32_t index, const void* fallback) {
        return console::console_get_token(
            *static_cast<const console::CommandLine*>(source),
            index,
            static_cast<const char*>(fallback)
        );
    };
    filters.has_operator = [](void*, const char* text) -> int32_t {
        return defs::category_expression(text);
    };
    filters.is_definition = [](void* owner, const char* text) -> int32_t {
        auto& active = match(owner);
        defs::CategoryLookup lookup{active.types, active.active_types.categories};
        return lookup.names().unit(&lookup, text) != 0;
    };
    filters.is_category = [](void* owner, const char* text) -> int32_t {
        auto& active = match(owner);
        defs::CategoryLookup lookup{active.types, active.active_types.categories};
        return lookup.names().category(&lookup, text) != nullptr;
    };
    filters.compile_name = [](void* owner, const char* text) {
        auto& commands = match(owner).commands.state.hooks;
        console::UnitMask mask{};
        commands.parse_mask(owner, mask, text);
        return mask;
    };
    filters.compile_expression = [](void* owner, const char* text) {
        auto& active = match(owner);
        defs::CategoryLookup lookup{active.types, active.active_types.categories};
        return std::bit_cast<console::UnitMask>(
            defs::defs_compile_category_mask(text, lookup.names())
        );
    };
    filters.apply_mask = [](
                             void* owner, const console::UnitMask& mask, int32_t add, int32_t shown
                         ) {
        auto bits = std::bit_cast<ui::hud::SelectionMask>(mask);
        ui::hud::select_type_mask(*match(owner).commands.state.desktop, bits, add != 0, shown != 0);
    };
}

/// Points the camera at the next selected unit.
///
/// TrackUnit walks forward and TrackUnitReverse walks back. The shared
/// selection walk supplies the unit, and the camera follows it on later frames
/// until the view is scrolled.
void render_cycle_focus_unit(ui::console::CommandContext& command, bool backward) {
    auto& desktop = *command.desktop;
    auto& game = desktop.game;
    const KingdomsUnit* start = nullptr;
    const auto base = game.unit_array_begin;
    const auto bytes = static_cast<uint32_t>(sizeof(KingdomsUnit));
    if (game.focus_unit >= base && (game.focus_unit - base) % bytes == 0) {
        const auto index = (game.focus_unit - base) / bytes;
        if (index < desktop.units.size())
            start = &desktop.units[index];
    }
    const auto& seat = game.players[game.local_seat];
    auto* next = ui::hud::next_selected_unit(
        desktop,
        static_cast<uint16_t>(seat.units_begin),
        static_cast<uint16_t>(seat.units_end),
        start,
        backward
    );
    auto& state = match(command.hooks.context);
    game.focus_unit = next == nullptr ? 0 : match_unit_ref(state, *next);
    if (next != nullptr)
        *state.report << "Tracking slot " << next->slot_index << '\n';
}

/// The launch, mission, labels and message list a speed change uses.
records::SpeedHooks speed_hooks(Setup& state) {
    records::SpeedHooks hooks{};
    hooks.context = &state;
    // The engine never starts from an online launch that fixes the speed.
    hooks.online_speed_fixed = [](void*) { return false; };
    hooks.mission_kind = [](void* owner) {
        auto& active = match(owner);
        return active.hooks.session_kind(owner, active.game.mission);
    };
    hooks.lookup_text = [](void* owner, const char* key) -> const char* {
        auto& pieces = match(owner).pieces.hooks;
        return pieces.lookup_text(pieces.context, key);
    };
    hooks.post_text =
        [](void* owner, const char* line, uint32_t kind, uint32_t code, uint8_t seat) {
            auto& pieces = match(owner).pieces.hooks;
            pieces.post_text(pieces.context, line, kind, code, seat);
        };
    return hooks;
}

/// Gives the selected local units to a seat whose setup is not marked open:
/// each one that is not being built, carried or carrying, and whose type may
/// change sides.
void battle_share_units(Setup& state, uint8_t seat) {
    constexpr uint32_t building_mask = 3, building = 2, keeps_side = 0x40000;
    auto& target = state.game.players[seat];
    if (target.occupied &&
        (player_info(&state, target.player_info)->flags_hi & OA_KINGDOMS_INFO_HI_OPEN) != 0)
        return;
    int32_t given = 0;
    visit_selected(state, [&](KingdomsUnit& unit) {
        const auto& def = state.definitions.at(unit.def);
        if ((unit.flags & building_mask) != building && unit.chain == 0 && unit.carrier == 0 &&
            (def.capability_flags & keeps_side) == 0) {
            (void)convert_unit(&state, unit, target, 0);
            ++given;
        }
    });
    *state.report << "Shared " << given << " units with seat " << +seat << " at tick "
                  << state.game.sim_tick << ".\n";
}

/// Shares the local player's sight with a seat or stops sharing it. A remote
/// player who is not watching is told with a directed team record.
void battle_share_map(Setup& state, uint8_t seat, bool enabled) {
    constexpr uint8_t remote = 3;
    auto& game = state.game;
    auto& local = game.players[game.local_seat];
    const auto& target = game.players[seat];
    if (target.occupied && target.status == remote) {
        records::DirectedHooks hooks{};
        hooks.context = &state;
        hooks.guaranteed = [](void* owner,
                              uint32_t from,
                              uint32_t to,
                              const records::wire::DirectedMessage& message) {
            // The match's delivery queues a directed record with guaranteed delivery.
            auto& delivery = match(owner).delivery;
            const auto* bytes = reinterpret_cast<const uint8_t*>(&message);
            if (!delivery.hooks.directed)
                records::not_implemented("net_send_directed_guaranteed");
            return delivery.hooks.directed(
                delivery.hooks.context, from, to, {bytes, sizeof message}
            );
        };
        records::net_send_directed_byte(state.session, local, seat, enabled ? 1 : 0, hooks);
    }
    local.team_follow[seat] = enabled ? 1 : 0;
    *state.report << "Sight " << (enabled ? "shared with" : "withheld from") << " seat " << +seat
                  << " at tick " << game.sim_tick << ".\n";
}

/// Opens the diplomacy dialog in a network battle; any other battle has none.
void battle_open_diplomacy(ui::console::CommandContext& command) {
    constexpr int32_t network = 3;
    auto& state = match(command.hooks.context);
    if (state.hooks.session_kind(&state, state.game.mission) != network || state.diplomacy)
        return;
    if (!state.console_recipients) {
        // The recipients start as building the console chooses them.
        struct SetupLookup {
            /// The match whose seats are read.
            Setup* state{};
            /// The setup of the seat last asked for.
            KingdomsNetPlayerSetup setup{};
        } lookup{&state};

        ui::console::ConsoleOpenHooks open{};
        open.context = &lookup;
        open.setup = [](void* context, oa_ref32 ref) -> const KingdomsNetPlayerSetup& {
            auto& found = *static_cast<SetupLookup*>(context);
            found.setup = std::bit_cast<KingdomsNetPlayerSetup>(*player_info(found.state, ref));
            return found.setup;
        };
        ui::console::console_choose_recipients(state.console, state.game, open);
        state.console_recipients = true;
    }
    DiplomacyServices services{};
    services.context = &state;
    services.info = [](void* owner, oa_ref32 ref) -> KingdomsPlayerInfo& {
        return *player_info(owner, ref);
    };
    services.share_units = [](void* owner, uint8_t seat) {
        battle_share_units(match(owner), seat);
    };
    services.share_map = [](void* owner, uint8_t seat, bool enabled) {
        battle_share_map(match(owner), seat, enabled);
    };
    const auto& frame = state.software->frame;
    std::string problem;
    state.diplomacy = DiplomacyScreen::open(
        *state.catalogue.files,
        frame.width(),
        frame.height(),
        state.play_area.x2 - state.play_area.x1,
        state.game,
        state.console,
        services,
        problem
    );
    if (!state.diplomacy)
        throw std::runtime_error(problem);
    *state.report << "Diplomacy opened at tick " << state.game.sim_tick << ". "
                  << state.diplomacy->describe() << '\n';
}

/// Raises or lowers the game speed by one step and tells the other players.
///
/// Nothing changes while both developer switches are on, or when the local
/// seat's player record is marked open. The speed stays within 0 through 20.
void battle_step_speed(ui::console::CommandContext& command, int32_t step) {
    constexpr int32_t slowest = 0, fastest = 20;
    auto& state = match(command.hooks.context);
    if (command.developer && command.breaks)
        return;
    const auto& seat = state.game.players[state.game.local_seat];
    if (seat.occupied && seat.player_info &&
        (player_info(&state, seat.player_info)->flags_hi & OA_KINGDOMS_INFO_HI_OPEN) &&
        !state.recorded)
        return;
    const int32_t target = state.speed.target;
    if (step > 0 ? target >= fastest : target <= slowest)
        return;
    records::net_send_speed(*command.session, state.speed, target + step, true, speed_hooks(state));
    *state.report << "Game speed " << state.speed.target << " at tick " << state.game.sim_tick
                  << ".\n";
}

/// Centres on the local player's next unit not yet visited and marks it.
///
/// The units then on screen are marked visited too, so later presses move on
/// to units elsewhere.
void move_to_next_unit(ui::console::CommandContext& command) {
    namespace walk = sim::core::walk;
    auto& desktop = *command.desktop;
    auto& state = match(command.hooks.context);
    auto& game = state.game;
    auto* unit = ui::hud::next_unvisited_unit(desktop);
    if (unit == nullptr)
        return;
    const uint16_t slot = unit->slot_index;
    static_assert(sizeof game.block_after_plot_count == sizeof slot);
    std::memcpy(game.block_after_plot_count, &slot, sizeof slot);
    constexpr int32_t glide = 1;
    present::view::render_center_view_on_point(
        game, {unit->pos_x, unit->pos_y, unit->pos_z}, glide, state.view_radar
    );
    state.hooks.list_units(state.hooks.context);
    ui::hud::mark_visible(desktop);
    unit->flags = (unit->flags & ~walk::extra_mark) | walk::grouped_mark;
    *state.report << "Next unit slot " << slot << " at tick " << game.sim_tick << ".\n";
}

/// Glides to the unit of the next report and says which report it was.
void move_to_last_report(ui::console::CommandContext& command) {
    auto& state = match(command.hooks.context);
    auto& game = state.game;
    present::view::ReportViewHooks hooks{};
    hooks.place.context = &state.view_radar;
    hooks.place.place_view =
        [](void* context, KingdomsGame& active, int32_t x, int32_t y, int32_t aim) {
            present::view::render_set_view_or_target(
                active, x, y, aim, *static_cast<const present::view::ViewRadarHooks*>(context)
            );
        };
    present::view::render_center_view_on_last_report(
        game, {state.slots.data(), state.slots.size()}, hooks
    );
    constexpr uint8_t current = 0x20;
    for (const auto& message : game.messages)
        if (message.tag & current)
            *state.report << "Report unit slot " << message.code << " at tick " << game.sim_tick
                          << ".\n";
}

/// Binds the installed computer profile to the same filters, seats and command table as play.
void bind_profile(Setup& setup) {
    namespace profile = sim::ai::profile;
    namespace console = ui::console;
    setup.labels.register_orders();
    console::register_profile_commands(setup.commands);
    auto& commands = setup.commands.state.hooks;
    commands.context = &setup;
    commands.run_binding = [](void* owner, int32_t code) {
        auto& active = match(owner);
        console::console_exec_key_binding(active.commands.state, active.keys, code);
    };
    commands.cheats = [](void* owner, const KingdomsMatchSettings& rules) {
        auto& active = match(owner);
        return console::console_effective_cheats(active.game, rules, active.selected.header);
    };
    commands.pop_key = [](void* owner) { return std::exchange(match(owner).pending_key, 0); };
    constexpr size_t unit_command = 0, toggle_pause = 1, select_all = 8;
    setup.commands.handlers[unit_command] = battle_unit_command;
    namespace knowledge = sim::ai::knowledge;
    constexpr size_t create_squad = 2, recall_squad = 3, add_squad = 4;
    setup.commands.handlers[create_squad] =
        battle_numbered_command<knowledge::sim_command_create_squad>;
    setup.commands.handlers[recall_squad] =
        battle_numbered_command<knowledge::sim_command_select_squad>;
    setup.commands.handlers[add_squad] = battle_numbered_command<knowledge::sim_command_add_squad>;
    constexpr size_t store_view = 15, recall_view = 16;
    setup.commands.handlers[store_view] =
        battle_numbered_command<present::view::sim_command_select_group>;
    setup.commands.handlers[recall_view] =
        battle_numbered_command<present::view::sim_command_add_group>;
    constexpr size_t toggle_damage_bars = 19, f2_menu = 21, clear_chat = 27;
    setup.commands.handlers[toggle_damage_bars] = console::console_toggle_damage_bars;
    setup.commands.handlers[clear_chat] = console::console_clear_chat;
    setup.commands.handlers[f2_menu] = [](console::CommandContext& command,
                                          const console::CommandLine&) {
        auto& active = match(command.hooks.context);
        auto& root = active.pause_root;
        root = formats::gui::Widget{};
        const auto* screen = active.chapter ? "f2menusingleplayer"
                             : active.room  ? "f2menumultiplayer"
                                            : "f2menuskirmish";
        if (auto problem = read_panel(*active.catalogue.files, screen, root); !problem.empty())
            throw std::runtime_error(problem);
        const auto left = root.x;
        const auto top = root.y;
        active.pause_menu = active.battle_controls->open_battle_menu(
            root,
            active.game,
            active.rules,
            *command.desktop,
            active.software->frame,
            !active.room,
            !active.room
        );
        if (active.pause_menu) {
            active.pause_shift = {root.x - left, root.y - top};
            active.pause_menu->update_battle_hold(
                *active.battle_controls,
                *command.desktop,
                active.hooks.session_kind(&active, active.game.mission)
            );
            *active.report << "F2Menu at " << root.x << ',' << root.y << " opened at tick "
                           << active.game.sim_tick << ".\n";
        }
    };
    bind_selection_filters(setup);
    setup.commands.handlers[select_all] = console::console_select_all_units;
    constexpr size_t track_unit = 13, track_back = 14;
    setup.commands.handlers[track_unit] = [](console::CommandContext& command,
                                             const console::CommandLine&) {
        render_cycle_focus_unit(command, false);
    };
    setup.commands.handlers[track_back] = [](console::CommandContext& command,
                                             const console::CommandLine&) {
        render_cycle_focus_unit(command, true);
    };
    constexpr size_t self_destruct = 5, last_report = 17, next_unit = 18, scorecard = 26,
                     faster = 28, slower = 29;
    setup.commands.handlers[self_destruct] = battle_self_destruct;
    setup.commands.handlers[last_report] = [](console::CommandContext& command,
                                              const console::CommandLine&) {
        move_to_last_report(command);
    };
    setup.commands.handlers[next_unit] = [](console::CommandContext& command,
                                            const console::CommandLine&) {
        move_to_next_unit(command);
    };
    setup.commands.handlers[scorecard] = [](console::CommandContext& command,
                                            const console::CommandLine&) {
        constexpr uint16_t scorecard_shown = 0x8;
        auto& active = match(command.hooks.context);
        active.game.link_flags = static_cast<uint16_t>(active.game.link_flags ^ scorecard_shown);
        *active.report << "Scorecard "
                       << ((active.game.link_flags & scorecard_shown) ? "on" : "off") << " at tick "
                       << active.game.sim_tick << ".\n";
    };
    constexpr size_t diplomacy = 22;
    setup.commands.handlers[diplomacy] = [](console::CommandContext& command,
                                            const console::CommandLine&) {
        battle_open_diplomacy(command);
    };
    constexpr size_t briefing = 23;
    setup.commands.handlers[briefing] = [](console::CommandContext& command,
                                           const console::CommandLine&) {
        // A mission with a briefing shows its game information, in a network
        // game only while map scripts are switched off.
        constexpr int32_t network = 3;
        auto& active = match(command.hooks.context);
        if (!active.selected.briefing)
            return;
        if (active.hooks.session_kind(&active, active.game.mission) == network &&
            !active.rules.disable_map_script)
            return;
        active.requested = BattleAction::information;
        *active.report << "Briefing at tick " << active.game.sim_tick << ".\n";
    };
    setup.commands.handlers[faster] = [](console::CommandContext& command,
                                         const console::CommandLine&) {
        battle_step_speed(command, 1);
    };
    setup.commands.handlers[slower] = [](console::CommandContext& command,
                                         const console::CommandLine&) {
        battle_step_speed(command, -1);
    };
    setup.commands.handlers[toggle_pause] = [](console::CommandContext& command,
                                               const console::CommandLine&) {
        records::net_broadcast_pause_toggle(*command.session);
        auto& active = match(command.hooks.context);
        *active.report << ((active.game.pause_bit & OA_KINGDOMS_PAUSE_BIT) ? "Paused" : "Resumed")
                       << " at tick " << active.game.sim_tick << ".\n";
    };
    commands.parse_mask = [](void* owner, console::UnitMask& mask, const char* text) -> int32_t {
        auto& state = match(owner);
        return defs::defs_or_name_into_bitset(
            mask.word, text, state.types, state.active_types.categories
        );
    };
    commands.weight =
        [](void* owner, int32_t seat, const console::UnitMask& mask, float factor, int32_t lock) {
            using Weights = profile::ProfileEntries<uint8_t>;
            auto& storage = match(owner).picture_storage.at(static_cast<std::size_t>(seat));
            Weights rows{storage.weight_percent, storage.weight_locked};
            oa::sim::ai_shared::scale_weights<Weights, Weights>(
                rows,
                static_cast<uint32_t>(rows.values.size()),
                lock != 0,
                factor,
                [&](uint32_t type) { return profile_member(mask, type); },
                oa::base::game_math::truncate_low32
            );
        };
    commands.limit =
        [](void* owner, int32_t seat, const console::UnitMask& mask, int32_t value, int32_t lock) {
            using Limits = profile::ProfileEntries<uint32_t>;
            auto& storage = match(owner).picture_storage.at(static_cast<std::size_t>(seat));
            Limits rows{storage.limits, storage.limit_locked};
            oa::sim::ai_shared::store_limits<Limits, Limits>(
                rows,
                static_cast<uint32_t>(rows.values.size()),
                lock != 0,
                value,
                [&](uint32_t type) { return profile_member(mask, type); }
            );
        };
    auto& hooks = setup.load.profile;
    hooks.context = &setup;
    hooks.mission_string = [](void* owner, oa_ref32 mission, int32_t slot) {
        auto& state = match(owner);
        if (!mission || mission != state.game.mission)
            records::not_implemented("profile mission");
        return scenario::mission_units::sim_mission_string(state.selected, slot);
    };
    hooks.load_file = [](void* owner, const char* path, int32_t& size) -> const char* {
        auto& state = match(owner);
        size = -1;
        if (!path || !*path)
            return nullptr;
        state.profile_file = state.catalogue.files->read_if_present(path);
        if (!state.profile_file)
            return nullptr;
        const auto& data = state.profile_file->bytes;
        if (data.size() > static_cast<std::size_t>(INT32_MAX))
            records::not_implemented("profile size");
        size = static_cast<int32_t>(data.size());
        return data.empty() ? "" : reinterpret_cast<const char*>(data.data());
    };
    hooks.clear_tokens = [](void*, profile::ProfileTokens& tokens) {
        console::CommandLine line{std::bit_cast<console::TokenRecord>(tokens)};
        console::console_clear_tokens(line);
        tokens = std::bit_cast<profile::ProfileTokens>(line.tokens);
    };
    hooks.exec_script = [](void* owner,
                           const char* text,
                           int32_t size,
                           const profile::ProfileTokens& tokens,
                           uint32_t mask) {
        auto& state = match(owner);
        const console::CommandLine caller{std::bit_cast<console::TokenRecord>(tokens)};
        const auto result = console::console_exec_script(
            state.commands.state, {text, static_cast<std::size_t>(size)}, caller, mask
        );
        state.profile_file.reset();
        return result;
    };
    hooks.apply_weights = [](void* owner, uint32_t seat) {
        auto& state = match(owner);
        downloadable_profile(state, state.picture_storage.at(seat).weight_locked);
    };
    hooks.apply_limits = [](void* owner, uint32_t seat) {
        auto& state = match(owner);
        downloadable_profile(state, state.picture_storage.at(seat).limit_locked);
    };
}

/// Storage shared by the campaign reader and writer.
data::persist::SightGridStorage saved_sight(Setup& state) {
    const auto grid = std::span(state.sight_words);
    return {state.game.sight_grid, {reinterpret_cast<uint8_t*>(grid.data()), grid.size_bytes()}};
}

data::persist::PlayerScoreHooks chapter_scores(Setup& state) {
    return {
        .context = &state,
        .info = [](void* owner, oa_ref32 ref) -> KingdomsPlayerInfo& {
            return *player_info(owner, ref);
        },
        .pool = [](void* owner, oa_ref32 ref) -> KingdomsPlayerPool& {
            return match(owner).pools.at(ref - 1);
        },
        .mission_kind = state.hooks.session_kind,
        .set_team = [](void*, KingdomsPlayer& player, uint8_t team) { player.group = team; },
        .team = [](void*, const KingdomsPlayer& player) -> uint8_t {
            return static_cast<uint8_t>(player.group);
        }
    };
}

oa::data::save_bank::Bank& chapter_bank(void* owner, oa_ref32 ref) {
    auto& state = match(owner);
    if (!state.resume || !*state.resume || !ref || ref != state.game.mission_script)
        records::not_implemented("campaign save bank");
    return **state.resume;
}

/// ASCII case-insensitive match of one account name against Resume.
bool same_resume_name(const char* name) {
    const char* expected = "resume";
    if (name == nullptr)
        return false;
    for (; *expected != 0; ++expected, ++name) {
        unsigned char letter = static_cast<unsigned char>(*name);
        if (letter >= 'A' && letter <= 'Z')
            letter = static_cast<unsigned char>(letter - 'A' + 'a');
        if (letter != static_cast<unsigned char>(*expected))
            return false;
    }
    return *name == 0;
}

/// True when the bank already names a Resume account.
/// Opening a missing name would create it, so only stored names are compared.
bool save_carries_resume(const oa::data::save_bank::Bank& bank) {
    const auto* table = bank.accounts;
    if (table == nullptr)
        return false;
    for (int32_t i = 0; i < table->count; ++i) {
        if (same_resume_name(table->items[i].name))
            return true;
    }
    return false;
}

void restore_chapter(void* owner, oa_ref32 ref) {
    auto& state = match(owner);
    auto& bank = chapter_bank(owner, ref);
    // Resume holds words an earlier engine build wrote. A file that still
    // carries that account is refused before any of its sections are applied.
    if (save_carries_resume(bank)) {
        state.load_failure = "SAVED_GAME_CURRUPT";
        return;
    }
    // Feature names may include definitions first encountered after map loading.
    std::vector<sim::features::SavedFeatureName> names(features::feature_table_limit);
    std::vector<uint16_t> indices(names.size());
    uint8_t progress = state.game.plot_load_percent;
    sim::features::FeatureRestore terrain{
        state.features,
        progress,
        names,
        indices,
        state.wreck_queue,
        state.load.wreck,
        [](void* context) {
            auto& active = match(static_cast<MapFeatures*>(context)->objects.hooks.context);
            active.load.services.open_features(&active);
        },
        [](void* context) {
            auto& active = match(static_cast<MapFeatures*>(context)->objects.hooks.context);
            active.load.services.close_features(&active);
        }
    };
    const auto scores = chapter_scores(state);
    const auto view = battle_view(state);
    std::vector<uint8_t> packed(state.feature_objects.plots.size() / 2);
    SessionRestore load{
        state.feature_events,
        terrain,
        packed,
        saved_sight(state),
        state.end,
        state.selected.header,
        state.end_hooks,
        scores,
        view,
        state.saved_units,
        state.rules
    };
    campaign_load_session_state(bank, load);
    state.sites.count = static_cast<int32_t>(state.feature_objects.site_count);
    *state.report << "Restored chapter at tick " << state.game.sim_tick << ".\n";
}

void bind_resume(Setup& state) {
    auto& hooks = state.hooks;
    hooks.open_account = [](void* owner, oa_ref32 ref, const char* name) {
        bank_open_account(&chapter_bank(owner, ref), name);
    };
    hooks.section_has_key = [](void* owner, oa_ref32 ref, const char* key) -> int32_t {
        return bank_has_field(&chapter_bank(owner, ref), key);
    };
    hooks.load_controllers = [](void* owner, oa_ref32 ref) {
        auto& active = match(owner);
        netgame::lobby::net_load_seat_controllers(
            active.game, chapter_bank(owner, ref), match_roster(active)
        );
    };
    hooks.load_campaign = restore_chapter;
    hooks.free_account = [](void* owner, oa_ref32 ref) { bank_destroy(&chapter_bank(owner, ref)); };
    hooks.release_script = [](void* owner, oa_ref32 ref) {
        auto& active = match(owner);
        (void)chapter_bank(owner, ref);
        active.resume.reset();
    };
    state.load.script_hooks.saved_bank = chapter_bank;
}

/// The desktop and saved game capture rebuild the same pair of radar layers.
ui::hud::RadarLayout radar_layout(Setup& active) {
    return {
        active.radar_load,
        [](void* context) { ui::hud::cancel_hud_drag(&match(context).game, 0, {}); },
        active.sight.arm_object,
        active.sight.finish_object
    };
}

/// Fills the battle issue tables from the match stores.
///
/// The visible-unit list is rebuilt every frame, in headless and windowed
/// matches alike, so the tables that picking and selection read are filled
/// with it. Drawing reads the same tables and stays in the desktop refresh.
/// @param[in,out] active match whose battle view receives the tables
static void fill_battle_issue_tables(Setup& active) {
    auto& view = active.battle;
    auto& env = active.env;
    view.tables.units = env.units;
    view.tables.unit_count = static_cast<uint32_t>(env.unit_count);
    view.tables.definitions = env.defs;
    view.tables.definition_count = static_cast<uint32_t>(env.def_count);
    view.tables.hot_ids = active.hot.data();
    view.tables.hot_capacity = static_cast<uint32_t>(active.hot.size());
    view.tables.plots = active.radar.data();
    view.tables.plot_capacity = static_cast<uint32_t>(active.radar.size());
}

/// Tests whether a recorded record names units the battle can hold. A hit must
/// name a slot of a seated player, and a placement a free slot of its sender's.
bool playable_record(const Setup& state, std::span<const uint8_t> bytes, uint32_t from) {
    constexpr uint8_t placement = 0x06, hit = 0x08;
    const auto holds = [](const KingdomsPlayer& seat, uint32_t slot) {
        return seat.occupied && slot >= seat.units_begin && slot <= seat.units_end;
    };
    if (bytes.front() == hit) {
        sim::combat::HitRecord record{};
        std::memcpy(&record, bytes.data(), std::min(bytes.size(), sizeof record));
        return std::ranges::any_of(state.game.players, [&](const KingdomsPlayer& seat) {
            return holds(seat, record.target);
        });
    }
    if (bytes.front() != placement)
        return true;
    units::UnitSpawnMessage spawn{};
    std::memcpy(&spawn, bytes.data(), std::min(bytes.size(), sizeof spawn));
    return spawn.type && spawn.type < state.env.def_count &&
           std::ranges::any_of(
               state.game.players,
               [&](const KingdomsPlayer& seat) {
                   return seat.directplay_id == from && holds(seat, spawn.slot);
               }
           ) &&
           !(state.slots.at(spawn.slot).flags & OA_KINGDOMS_UNIT_ALIVE);
}

/// Applies the records due by this tick, then holds the battle once the last
/// one has been played.
void play_recorded_tick(void* owner) {
    auto& active = match(owner);
    auto& playback = *active.recorded;
    if (!active.load_failure.empty())
        return;
    const bool ended = playback.ended();
    records::net_dispatch_records(active.session);
    if (active.session.malformed && active.load_failure.empty())
        active.load_failure = "a recorded game record";
    // The player's machine had stopped sending, so no record ends their units.
    for (int seat; (seat = playback.next_departure(active.game.sim_tick)) >= 0;)
        sim::combat::sim_destroy_player_units(active.announcements, static_cast<uint8_t>(seat + 1));
    playback.release_ended_players(active.game);
    if (ended || !playback.ended())
        return;
    leader_board_hooks(active).announce(owner, "The recording has ended.");
    active.game.pause_bit |= OA_KINGDOMS_PAUSE_BIT;
    *active.report << "Recording ended at tick " << active.game.sim_tick << ", " << playback.taken()
                   << " records played.\n";
    for (const auto& seat : active.game.players)
        if (seat.occupied && seat.index != active.game.local_seat)
            *active.report << "Recorded player " << seat.name << " ended with " << seat.kills
                           << " kills, " << seat.losses << " losses, score " << seat.score << ".\n";
    *active.report << unit_digest(active) << '\n';
    // A run counted in ticks lists its units once it has stopped.
    if (active.presenting && !report_units(active, "WATCH", *active.report))
        active.load_failure = "a recorded unit";
}

/// Feeds the recording to the step that receives a network match's records.
/// Nothing is sent: the recorded players are not there to answer.
void bind_playback(Setup& setup) {
    auto& hooks = setup.hooks;
    hooks.send_ping = [](void*) {};
    hooks.sync_object = [](void*, int32_t) {};
    hooks.dispatch_records = play_recorded_tick;
    setup.game.send_enable |= OA_KINGDOMS_SEND_ENABLE;
    setup.delivery.hooks.send =
        [](oa::netgame::session::Session*, uint32_t, uint32_t, const uint8_t*, uint32_t) noexcept {
            return uint32_t{};
        };
    setup.delivery.hooks.directed = [](void*, uint32_t, uint32_t, std::span<const uint8_t>) {
        return uint32_t{};
    };
    constexpr std::size_t reply_bytes = 256;
    setup.recorded_packet.resize(std::max(setup.recorded->watch().largest, reply_bytes));
    setup.session.packet = setup.recorded_packet;
    auto& events = setup.session.hooks;
    events.receive = [](void* owner,
                        std::span<uint8_t> packet,
                        KingdomsNetSession& network,
                        records::SessionNotice&) -> size_t {
        auto& active = match(owner);
        if (!active.load_failure.empty())
            return 0;
        const auto& watcher = active.game.players[active.game.local_seat];
        const auto size =
            active.recorded->receive(active.game.sim_tick, packet, network, watcher.directplay_id);
        if (size && !playable_record(active, packet.first(size), network.receive_from)) {
            active.load_failure = "a recorded game record";
            return {};
        }
        return size;
    };
    events.tick = [](void* owner) { return match(owner).game.sim_tick; };
    events.groups = [](void*) {};
    events.timeout = [](void*) {};
    // The recorded speed changes how fast a player sees the ticks pass. A run
    // that steps by frames or ticks has no such clock and stays at normal speed.
    events.speed = [](void* owner, uint8_t speed, int32_t) {
        auto& active = match(owner);
        if (!active.display_clock)
            return;
        records::net_send_speed(active.delivery, active.speed, speed, false, speed_hooks(active));
        *active.report << "Game speed " << active.speed.target << " at tick "
                       << active.game.sim_tick << ".\n";
    };
    events.state = [](void* owner, KingdomsPlayer& sender, std::span<const uint8_t> bytes) {
        auto& active = match(owner);
        if (active.load_failure.empty() &&
            netgame::match_status::net_apply_unit_state(
                active.env, &sender, bytes, active.rules, owner_stream(active)
            ) != oa::netgame::WireError::ok)
            active.load_failure = "a recorded unit state";
    };
    events.placement = [](void* owner, std::span<const uint8_t> bytes, KingdomsPlayer& sender) {
        auto& active = match(owner);
        records::wire::PlayerStatus message{};
        std::memcpy(&message, bytes.data(), sizeof message);
        // The players answered each other when the game was played. An answer
        // from the watcher would hold the sender's score at its present value.
        message.request = 0;
        records::StatusSession status{
            active.delivery, std::span(active.info).first<OA_KINGDOMS_PLAYER_COUNT>()
        };
        const auto seats = victory_seats(active);
        records::net_handle_player_status(
            status, message, &sender, {current_victory(active), active.selected.header, seats, {}}
        );
    };
    events.tile = [](void* owner, uint16_t x, uint16_t z, int32_t reclaim) {
        sim::features::net_apply_map_tile_action(match(owner).feature_events, x, z, reclaim);
    };
    events.remove_tile = [](void* owner, uint16_t x, uint16_t z, int32_t received) {
        sim::features::net_send_map_tile_action(match(owner).feature_events, x, z, received);
    };
}

void bind_start(Setup& setup, const formats::tnt::KingdomsMap& map) {
    auto& game = setup.game;
    auto& env = setup.env;
    game.map_tiles_x = static_cast<int32_t>(map.width);
    game.map_tiles_y = static_cast<int32_t>(map.height);
    game.map_pixels_x = game.map_tiles_x * scale;
    game.map_pixels_y = game.map_tiles_y * scale;
    game.sea_level = static_cast<uint8_t>(map.sea_level);
    // These are raw map cells. Feature footprints and movement marks still
    // need the occupancy pass before any unit can be linked to the grid.
    // Each terrain anchor and each mission placement can add at most one site.
    const auto candidates =
        std::count_if(map.feature_cells.begin(), map.feature_cells.end(), [](uint16_t index) {
            return index < formats::tnt::value::kingdoms_feature_index_limit;
        });
    setup.site_samples.resize(static_cast<std::size_t>(candidates) + setup.selected.feature_count);
    setup.starts.storage = setup.start_samples;
    setup.sites.storage = setup.site_samples;
    setup.feature_objects.sites = setup.sites.storage;
    setup.feature_objects.hooks.context = &setup;
    setup.feature_objects.hooks.stamp = [](void* owner, uint32_t cell, uint32_t footprint) {
        auto& active = match(owner);
        auto& samples = active.passability;
        samples.world = active.env.map;
        // Terrain loading can replace both arrays before it places the anchors.
        samples.world.plots = active.feature_objects.plots.data();
        samples.world.features = active.feature_objects.definitions.data();
        sim::movement::sim_stamp_class_grids(active.movement.classes, cell, footprint, samples);
    };
    setup.plots.resize(map.heights.size());
    for (std::size_t i = 0; i < setup.plots.size(); ++i) {
        setup.plots[i].height = map.heights[i];
        setup.plots[i].feature = map.feature_cells[i];
    }
    env.plots = setup.plots;
    env.pools = setup.pools.data();
    env.pool_count = OA_KINGDOMS_PLAYER_COUNT;
    env.draw_state = &setup.clock.generator;
    env.slot_seed = &setup.runtime_seed;
    const auto capacity = static_cast<int32_t>(setup.motions.size());
    for (int32_t i = 0; i < capacity; ++i)
        setup.free_motions[static_cast<std::size_t>(i)] = capacity - i;
    env.motion = {
        setup.motions.data(),
        setup.free_motions.data(),
        capacity,
        capacity,
        setup.paths,
        setup.remote_paths
    };
    env.motion.local_flyers = setup.local_flyers;
    env.motion.remote_flyers = setup.remote_flyers;
    constexpr std::size_t cells_per_word = 4;
    setup.sight_words.resize((map.heights.size() + cells_per_word - 1) / cells_per_word);
    env.sight_words = setup.sight_words.data();
    env.sight_queue = &setup.queue;
    setup.sight.context = &setup;
    setup.sight.make_object = [](void* owner) {
        auto& state = match(owner);
        return state.hooks.effect_slot(owner);
    };
    setup.sight.area_sight = {&setup, setup.sight.make_object};
    env.area_sight = setup.sight.area_sight;
    setup.sight.arm_object = [](void* owner, tick::EffectSlot& blink) {
        auto& active = match(owner);
        const auto& grey = active.ground.tables.gray;
        if (grey.size() < 256)
            records::not_implemented("terrain grey table");
        ui::hud::radar_fill_mapped(
            active.game,
            battle_radar(active, blink),
            active.sight.buffers,
            grey.data(),
            active.radar_images.setup().display
        );
    };
    setup.sight.finish_object = plot_radar;
    setup.hooks.plot_visible = plot_radar;
    setup.sight.buffers.grid = env.sight_words;
    setup.sight.definition = [](void* owner, oa_ref32 id) -> const KingdomsUnitDef* {
        const auto& world = match(owner).env;
        return id < static_cast<uint32_t>(world.def_count) ? &world.defs[id] : nullptr;
    };
    env.sight = &setup.sight;
    setup.seats.available = 1;
    setup.load.points = setup.points;
    setup.load.point_base = 1;
    setup.features.definitions = setup.scenery.features;
    env.map.features = setup.features.definitions.data();
    constexpr std::size_t grid_alignment = 8;
    const auto bytes = (setup.sight_words.size() + grid_alignment - 1) & ~(grid_alignment - 1);
    for (std::size_t i = 0; i < setup.los.size(); ++i) {
        if (!setup.game.players[i].occupied && !setup.selected.seats[i].present &&
            (!setup.chapter || i >= occupied_seats))
            continue;
        setup.los[i].resize(bytes);
        setup.load.grids[i] = setup.los[i];
        setup.sight.buffers.los[i] = setup.los[i].data();
    }
    auto& services = setup.load.services;
    services.context = &setup;
    services.clear_messages = [](void* owner) {
        ui::console::clear_message_ring(match(owner).game);
    };
    services.load_textures = [](void* owner) {
        auto& active = match(owner);
        present::model::render_load_logo_textures(
            active.game, active.textures, *active.catalogue.files
        );
    };
    services.open_features = [](void* owner) {
        auto& active = match(owner);
        features::net_list_feature_files(*active.catalogue.files, active.feature_files);
        active.feature_file_count = active.feature_files.documents.size();
    };
    services.load_movement = [](void* owner) {
        auto& active = match(owner);
        auto& catalogue = active.catalogue;
        auto& resources = active.active_types;
        data::defs_canbuild::MatchDefinitions tables{
            *catalogue.files,
            active.movement,
            active.types,
            catalogue.definitions,
            active.snapshot,
            resources.menus,
            resources.products,
            catalogue.context,
            active.rules.crusades_balance ? defs::UnitSet::crusades : defs::UnitSet::standard
        };
        // Sight reads the definition height before placement binds the script.
        if (!tables.delay_scripts) {
            tables.context.model_context = &active.scripts;
            tables.context.load_model = [](void* context, KingdomsUnitDef& def) {
                auto& scripts = *static_cast<sim::script::UnitScripts*>(context);
                (void)sim::script::unit_model(def, def.unitname, scripts.hooks);
            };
        }
        if (!resources.load(
                active.game, tables, active.scripts, active.window_width, active.window_height
            )) {
            active.load_failure = "tdf_load_moveinfo_and_canbuild";
            return;
        }
        publish_types(active);
        const auto category = [&](const std::string& name) {
            int32_t index{};
            audio::sound::audio_store_sound_category(active.sounds, name.c_str(), index);
            return static_cast<uint32_t>(index);
        };
        const auto wave = [&](const std::string& name) -> uint16_t {
            return name.empty() ? OA_KINGDOMS_SOUND_NONE
                                : static_cast<uint16_t>(register_match_sound(owner, name.c_str()));
        };
        for (size_t i = 0; i < active.types.weapons.size(); ++i) {
            const auto& assets = active.types.weapons[i].assets;
            auto& weapon = active.weapons.at(i + 1);
            weapon.sound_start = wave(assets.sound_start);
            weapon.sound_water = wave(assets.sound_water);
            weapon.sound_hit = wave(assets.sound_hit);
            weapon.sound_hit_class = category(assets.sound_hit_class);
        }
        // Load unit remains before the replacement walk links their later stages.
        // The same feature may already have been named by the terrain or mission.
        const auto remains = [&](const std::string& name) -> uint16_t {
            return name.empty()
                       ? OA_KINGDOMS_NO_FEATURE
                       : sim::features::sim_ensure_feature_def(active.features, name.c_str());
        };
        for (int32_t id = 1; id < active.env.def_count; ++id) {
            auto& def = active.definitions.at(static_cast<size_t>(id));
            const auto& type = active.types.units.at(static_cast<size_t>(id));
            const auto& assets = type.assets;
            base::text::copy_terminated(
                def.name, data::languages::translate(&active.battle_labels, type.def.name)
            );
            def.sound_class = category(assets.sound_class);
            // The idle pass reads this byte as an order index. A name that is
            // not in the order table stays zero and queues nothing.
            def.mission = active.labels.find(assets.mission.c_str());
            def.corpse = remains(assets.corpse);
            def.stone = remains(assets.stone);
            def.frozen = remains(assets.frozen);
        }
        if (active.chapter) {
            auto& lists = active.chapter->build_lists;
            lists.resize(static_cast<size_t>(active.env.def_count));
            for (size_t id = 0; id < lists.size(); ++id) {
                const auto& def = active.env.defs[id];
                if (static_cast<int32_t>(def.build_list_a) <= 0)
                    continue;
                const auto start = def.build_list_b - 1u;
                if (start > resources.products.size() ||
                    def.build_list_a > resources.products.size() - start)
                    records::not_implemented("mission build list bounds");
                // The menu uses unsigned type ids. Mission text compares their signed low words.
                lists[id] = {
                    reinterpret_cast<const int16_t*>(resources.products.data() + start),
                    def.build_list_a
                };
            }
            active.load.script_hooks.owner.build_lists = lists;
        }
    };
    setup.load.pending_wrecks = setup.wreck_queue;
    setup.load.wreck.context = &setup;
    setup.load.wreck.select = [](void* owner, const KingdomsFeature& feature) -> oa_ref32 {
        auto& active = match(owner);
        active.wreck_section = features::feature_section(active.feature_files, feature);
        return active.wreck_section ? 1 : 0;
    };
    setup.load.wreck.read = [](void* owner,
                               oa_ref32 section,
                               std::span<char> text,
                               const char* key,
                               const char* fallback) -> int32_t {
        return formats::tdf::get_string(
            section ? match(owner).wreck_section : nullptr, key, text.data(), text.size(), fallback
        );
    };
    services.close_features = [](void* owner) {
        auto& active = match(owner);
        // Loading either replacement can grow the definition table.
        active.env.map.features = active.shot_env.features = active.features.definitions.data();
        active.wreck_section = nullptr;
        features::release_feature_files(active.feature_files);
    };
    services.latch_samples = [](void* owner) {
        auto& active = match(owner);
        sim::movement::sim_latch_sample_heads(active.starts, active.sites);
    };
    services.create_emitters = [](void* owner) {
        auto& active = match(owner);
        auto& pictures = active.animations;
        const auto& files = *active.catalogue.files;
        active.software->load_effect_textures(active.game);
        active.game.fx_flame = animation(active, "flame", "flame");
        active.game.fx_blue_fire = animation(active, "BlueFire", "BlueFire");
        active.game.fx_diesel_flame = animation(active, "DieselFlame", "DieselFlame");
        const auto death = pictures.open_gaf(files, "deathmagic", active.game.fx_pcx);
        active.game.fx_purpledeath = active.game.fx_purpledeath_b =
            pictures.find(death, "purpledeath");
        active.game.fx_pillar =
            pictures.find(pictures.open_taf(files, "pillaroflight"), "pillaroflight");
        active.game.fx_mindspin = animation(active, "mindspin", "mindspin");
        const auto transfer = pictures.open_gaf(files, "transportfx", active.game.fx_pcx);
        active.game.fx_transswirl = pictures.find(transfer, "transswirl");
        for (auto art :
             {active.game.fx_purpledeath_b,
              active.game.fx_pillar,
              active.game.fx_mindspin,
              active.game.fx_transswirl}) {
            auto* flags = pictures.repeat_flags(art);
            if (!flags)
                records::not_implemented("piece effect sequence");
            set_feature_mode(*flags, 0);
        }
        effects::create_smoke_and_spray_emitters(
            active.spray,
            active.emitters,
            active.game,
            *active.catalogue.files,
            active.animations,
            0
        );
    };
    services.clear_effects = [](void* owner) {
        effects::render_clear_effects_while_loading(match(owner).world_sprites);
    };
    services.create_manager = [](void* owner) {
        auto storage = std::make_unique<effects::EffectStorage>();
        storage->pool_base = effect_pool_base;
        storage->cache_base = storage->pool_base + sizeof(storage->pool);
        auto& active = match(owner);
        effects::render_create_effect_manager(active.world_effects, std::move(storage));
        active.battle.sight.effects = &active.world_effects.manager->pool.effects;
    };
    services.load_explosions = [](void* owner) {
        auto& active = match(owner);
        static_cast<void>(data::defs_effects::tdf_load_explosions(
            *active.catalogue.files, active.explosions, active.animations
        ));
    };
    setup.audio_hooks.context = &setup;
    setup.audio_hooks.find_sound = [](void* owner, const char* name) -> int32_t {
        auto& world = match(owner).game;
        if (world.sound_count < 0 || world.sound_count > OA_KINGDOMS_SOUND_SLOT_COUNT)
            records::not_implemented("sound count");
        return oa::audio::game_audio::find_sound_key(
            {world.sound_key, static_cast<size_t>(world.sound_count)}, name
        );
    };
    setup.audio_hooks.register_sound = register_match_sound;
    setup.audio_hooks.play_sample = [](void* owner,
                                       uint32_t sample,
                                       int32_t volume,
                                       int32_t priority,
                                       int32_t pan,
                                       uint8_t repeat) {
        return match(owner).sound_device->play(sample, volume, priority, pan, repeat);
    };
    services.load_sounds = [](void* owner) {
        auto& active = match(owner);
        data::defs_sounds::load_sound_classes(
            *active.catalogue.files, active.sounds, match_sounds(active)
        );
        int32_t largest = 0;
        for (int32_t i = 0; i < active.sounds.count; ++i) {
            const auto& group = active.sounds.classes[i];
            for (int32_t j = 0; j < group.pool_count; ++j)
                largest = std::max(largest, group.pools[j].count);
        }
        active.sound_weights.resize(static_cast<std::size_t>(largest));
    };
    setup.hooks.prune_effects = [](void* owner) {
        auto& active = match(owner);
        scenario::mission_state::render_forward_effect_prune(
            active.game, active.seats, active.effect_steps
        );
    };
    setup.hooks.step_smoke = [](void* owner) {
        auto& active = match(owner);
        effects::ParticleHooks smoke{};
        smoke.context = owner;
        smoke.step = [](void* context, oa_ref32 emitter) -> uint8_t {
            auto& state = match(context);
            if (!emitter || emitter != state.spray.smoke)
                records::not_implemented("smoke emitter");
            return advance_smoke(state, state.emitters);
        };
        (void)effects::render_step_smoke_emitter(active.spray, smoke);
    };
    setup.hooks.effect_slot = [](void* owner) -> tick::EffectSlot* {
        auto* display = ui::hud::render_effect_singleton(match(owner).battle_map);
        return display ? &display->blink : nullptr;
    };
    auto& renderer = setup.radar_device;
    bind_radar_textures(setup, renderer);
    setup.radar_images.connect(renderer, setup.terrain.tile_set);
    setup.radar_load.context = &setup;
    setup.radar_load.rectangles = [](void* owner, ui::hud::Radar& radar) {
        auto& state = match(owner);
        ui::hud::render_radar_rectangles(
            state.game,
            radar,
            state.window_width,
            state.window_height,
            state.radar_images.setup().draw
        );
    };
    setup.radar_load.pictures = [](void* owner, ui::hud::Radar& radar) {
        auto& state = match(owner);
        ui::hud::render_size_radar_pictures(state.game, radar, state.radar_images.setup());
    };
    setup.radar_load.load = [](void* owner, std::string_view name) -> oa_ref32 {
        auto& active = match(owner);
        auto file = active.catalogue.files->load_file_contents(std::string(name));
        return file ? active.radar_images.open_blips(std::move(*file)) : 0;
    };
    setup.radar_load.find = [](void* owner, oa_ref32 archive, std::string_view name) -> oa_ref32 {
        if (!archive)
            return 0;
        const auto& entries = match(owner).radar_images.blips().sequences;
        for (std::size_t i = 0; i < entries.size(); ++i)
            if (same_archive_file_name(entries[i].name, name))
                return static_cast<oa_ref32>(i + 1);
        return 0;
    };
    services.load_blips = [](void* owner, tick::EffectSlot& blink) {
        auto& active = match(owner);
        if (!active.battle_map || &active.battle_map->blink != &blink)
            records::not_implemented("battle map");
        if (!active.radar_images.ready()) {
            active.radar_load.rectangles(owner, *active.battle_map);
            active.load_failure = "radar_renderer";
            return;
        }
        ui::hud::render_load_radar_blips(*active.battle_map, active.radar_load);
    };
    auto& terrain = setup.terrain_hooks;
    terrain.context = &setup;
    terrain.sections = load_sections;
    terrain.pictures = setup.radar_images.access();
    terrain.allocate_picture = [](void* owner, const char* name, uint32_t width, uint32_t height) {
        return match(owner).radar_images.allocate(name, width, height);
    };
    terrain.missing_service = &setup.load_failure;
    terrain.read = [](void* owner, const char* path) -> std::span<const uint8_t> {
        auto& active = match(owner);
        if (!active.terrain_file || !same_name(active.selected.strings[1], path))
            return {};
        return active.terrain_file->bytes;
    };
    terrain.release = [](void* owner, std::span<const uint8_t>) {
        match(owner).terrain_file.reset();
    };
    terrain.palette = [](void* owner, const char* kingdom) {
        auto& active = match(owner);
        return active.ground.open(*active.catalogue.files, kingdom, 1);
    };
    terrain.grey = [](void* owner, const char* kingdom) {
        auto& active = match(owner);
        return active.ground.open_table(
            *active.catalogue.files,
            kingdom,
            ".gry",
            &palettes::TableFiles::gray,
            &palettes::TableSet::gray
        );
    };
    auto& colours = terrain.feature_colours;
    colours.context = &setup;
    colours.palette = [](void* owner, const char* stem) {
        auto& active = match(owner);
        return active.scenery_colours.open(*active.catalogue.files, stem, 2);
    };
    colours.shade = [](void* owner, const char* stem) {
        auto& active = match(owner);
        return active.scenery_colours.open_table(
            *active.catalogue.files,
            stem,
            ".shd",
            &palettes::TableFiles::shade,
            &palettes::TableSet::shade
        );
    };
    colours.blue = [](void* owner, const char* stem) {
        auto& active = match(owner);
        return active.scenery_colours.open_table(
            *active.catalogue.files,
            stem,
            ".blu",
            &palettes::TableFiles::blue,
            &palettes::TableSet::blue
        );
    };
    colours.alpha = [](void* owner, const char* stem) {
        auto& active = match(owner);
        return active.scenery_colours.open_table(
            *active.catalogue.files,
            stem,
            ".alp",
            &palettes::TableFiles::alpha,
            &palettes::TableSet::alpha
        );
    };
    // This match uses the software renderer. Its shroud query selects cell quads.
    auto& shroud = terrain.shroud_device;
    shroud.context = &setup;
    shroud.manager = [](void* owner) -> void* { return &match(owner).software->access; };
    shroud.lock = [](void* owner, void* manager) -> void* {
        static_cast<std::recursive_mutex*>(manager)->lock();
        return &match(owner).renderer_query;
    };
    shroud.unlock = [](void*, void* manager) {
        static_cast<std::recursive_mutex*>(manager)->unlock();
    };
    shroud.query = [](void*, void* device, int32_t selector) {
        return (*static_cast<Setup::RendererQuery*>(device))(selector);
    };
    shroud.set_primitive = [](void* owner, void*, int32_t kind) {
        match(owner).software->backend.set_state(kind);
    };
    shroud.draw = [](void* owner, void*, uint32_t, const sim::visibility::ShroudCorner* corners) {
        present::core::HandlerQuad quad{};
        for (size_t i = 0; i < quad.size(); ++i)
            quad[i] = std::bit_cast<KingdomsDrawVertex>(corners[i]);
        match(owner).software->submit(0, quad, true);
    };
    shroud.side_index = [](void* owner, oa_ref32 slot) -> uint8_t {
        return player_info(owner, slot)->side;
    };
    services.load_terrain = [](void* owner) {
        auto& active = match(owner);
        active.sound_names.clear();
        for (int32_t i = 0; i < active.sounds.count; ++i)
            active.sound_names.push_back(active.sounds.classes[i].name);
        defs::reset(&active.feature_weapons);
        active.map_features.sources = {
            .sides = active.game.sides,
            .side_count = active.game.side_count,
            .sound_classes = active.sound_names.data(),
            .sound_class_count = active.sounds.count,
            .host = &active.feature_host
        };
        // Water waves and feature facing roll on the stream that loads the map.
        // It starts at the tick stream's starting value, so those rolls leave
        // the shared match generator and the tick stream where they are.
        active.load_seed = active.runtime_seed;
        if (!load_match_terrain(
                active.selected,
                active.chapter
                    ? std::span<const sim::features::MissionFeature>(active.chapter->features)
                    : std::span<const sim::features::MissionFeature>{},
                active.map_features,
                active.queue,
                active.load_seed,
                active.terrain,
                active.terrain_hooks,
                active.map_side
            ) &&
            active.load_failure.empty())
            active.load_failure = "read_match_terrain";
        active.sites.count = static_cast<int32_t>(active.feature_objects.site_count);
        // The terrain load can resize the plot, sight and definition arrays.
        active.env.map.features = active.shot_env.features = active.features.definitions.data();
        active.env.plots = active.shot_env.plots = active.plots;
        active.env.map.plots = active.plots.data();
        active.env.map.unit_grid = active.env.map.world_grid = active.terrain.buckets.data();
        active.env.map.off_map_cell = &active.terrain.outside;
        // Each sight cell samples the projected pair for a two-by-two terrain block.
        active.env.height_bytes = active.sight.buffers.heights =
            reinterpret_cast<const uint8_t*>(active.terrain.heights.data());
        active.env.map.sight_words = active.env.sight_words = active.sight.buffers.grid =
            active.sight_words.data();
    };
    services.create_search = [](void* owner) {
        auto& active = match(owner);
        constexpr std::size_t cell_alignment = 8;
        constexpr std::size_t cells_per_group = 256;
        const auto count = (active.plots.size() + cell_alignment - 1) & ~(cell_alignment - 1);
        active.search_cells.resize(count);
        active.touched.resize((count + cells_per_group - 1) / cells_per_group);
        active.searches.cells = active.search_cells;
        active.searches.touched = active.touched;
        active.status.caller.counts = active.active_paths;
        active.status.caller.active_counts = active.active_paths;
        sim::movement::sim_alloc_ai_search(
            active.game, &active.search, active.searches, active.active_paths
        );
        bind_seat_search(active);
    };
    services.register_commands = [](void* owner) {
        auto& active = match(owner);
        ui::console::register_unit_commands(
            active.commands.state.table, active.keys, *active.catalogue.files
        );
    };
    services.register_startup = [](void* owner) {
        auto& active = match(owner);
        auto& state = active.commands.state;
        state.units = &active.env;
        state.match = &active.rules;
        state.pools = active.pools;
        ui::console::core_register_startup_hooks(active.commands);
    };
    setup.load.grid_hooks.context = &setup;
    setup.load.grid_hooks.init_seat_orders = start_orders;
    setup.load.grid_hooks.fill_build_picture = [](void* owner, uint8_t seat) {
        auto& active = match(owner);
        if (seat >= OA_KINGDOMS_PLAYER_COUNT)
            records::not_implemented("build picture seat");
        auto& data = active.knowledge[seat].emplace(open_match_seat_picture(
            active.game,
            seat,
            active.build_pictures,
            active.picture_storage[seat],
            active.pools[seat],
            active.definitions,
            active.weapons,
            active.clock.generator
        ));
        const auto& player = active.game.players[seat];
        active.seat_data[seat] = &data;
        active.status.pictures[seat] = data.picture;
        data.owned = seat_units(owner, player);
        data.pool_units = {active.env.units, active.env.map.units_end};
        data.sight.context = owner;
        data.sight.owner = [](void* context, const KingdomsUnit& unit) -> const KingdomsPlayer* {
            return unit_owner(context, unit);
        };
        data.sight.definition = unit_definition;
        data.sight.visible = unit_in_sight;
    };
    setup.load.grid_hooks.release_build_picture = [](void* owner, uint8_t seat) {
        auto& active = match(owner);
        if (seat >= OA_KINGDOMS_PLAYER_COUNT)
            records::not_implemented("build picture seat");
        sim::orders::close_seat_picture(seat, active.build_pictures.data());
        active.status.pictures[seat] = nullptr;
        active.seat_data[seat] = nullptr;
        active.knowledge[seat].reset();
        active.picture_storage[seat] = {};
    };
    setup.load.grid_hooks.alloc_squads = [](void* owner, KingdomsPlayer& player) {
        const auto seat = player.index;
        if (seat >= OA_KINGDOMS_PLAYER_COUNT)
            records::not_implemented("squad table");
        auto& state = match(owner);
        // Mirrored units receive hits too, but their seat has no local order table.
        auto& reactions = state.builders.at(seat).squad;
        reactions.context = owner;
        reactions.unit_definition = unit_definition;
        reactions.unit_owner = unit_owner;
        reactions.pieces = &state.pieces;
        reactions.notify_unit = state.activity.walk_callbacks;
        auto& lists = state.members.at(seat);
        for (size_t i = 0; i < lists.size(); ++i) {
            const size_t start = (seat * lists.size() + i) * Setup::member_capacity;
            lists[i].base = static_cast<oa_ref32>(1 + start * sizeof(oa_ref32));
            lists[i].units = std::span(state.member_slots).subspan(start, Setup::member_capacity);
        }
        sim::ai::knowledge::sim_alloc_squads(
            player,
            seat + 1u,
            static_cast<oa_ref32>(1 + seat * sizeof(squads::SquadTable)),
            match(owner).squads[seat]
        );
    };
    env.map.game = &game;
    env.map.motions = env.motion.blocks;
    env.map.motion_count = env.motion.capacity;
    env.map.plots = setup.plots.data();
    env.map.units = env.units;
    env.map.units_end = env.units + env.unit_count - 1;
    env.map.definitions = env.defs;
    env.map.definition_count = env.def_count;
    env.map.sight_words = env.sight_words;
    env.map.random_state = env.draw_state;
    env.calls.context = &setup;
    env.settle.context = &setup;
    env.settle.settle_pieces = [](void* owner, KingdomsUnit& actor) {
        auto& active = match(owner);
        auto& scripts = active.scripts;
        if (actor.def >= scripts.definitions.size())
            records::not_implemented("unit definition");
        auto& def = scripts.definitions[actor.def];
        char name[sim::script::script_title_bytes]{};
        std::memcpy(name, def.unitname, sizeof def.unitname);
        const auto root = sim::script::unit_model(def, name, scripts.hooks);
        const auto corners = active.geometry.models.at(root).selection_corners();
        if (!corners)
            return;
        sim::map::map_settle_pieces(
            active.game,
            active.env.plots,
            actor,
            def,
            *corners,
            actor.motion ? &active.motions.at(actor.motion - 1) : nullptr,
            owner,
            [](void* context) { return display_clock(match(context)); }
        );
    };
    env.calls.notify_placed = [](void* owner, KingdomsUnit&) {
        // Plain and COB maps do nothing at placement. The unit walk sends
        // UnitCreated after the unit script runs, even for reinforcements
        // spawned by a map command that is still on the script stack.
        const auto kind = match(owner).script.kind;
        if (kind != scenario::MapScriptKind::plain && kind != scenario::MapScriptKind::cob)
            records::not_implemented("scenario unit placement");
    };
    env.calls.notify_removed = [](void* owner, KingdomsUnit& unit) {
        auto& state = match(owner);
        if (state.game.hover_unit == unit.slot_index)
            state.game.hover_unit = 0;
        if (state.script.kind == scenario::MapScriptKind::cob)
            map_script::sim_script_unit_destroyed(
                state.script.holder, unit, state.load.script_hooks.owner
            );
        else if (state.script.kind != scenario::MapScriptKind::plain)
            records::not_implemented("scripted map unit removal");
    };
    env.calls.mission_placed = [](void* owner, KingdomsGame& game, KingdomsUnit& unit) {
        auto& state = match(owner);
        if (game.mission_end != 1)
            records::not_implemented("mission end reference");
        outcome::sim_fanout_end_slot3(state.end.lists, unit, state.end_hooks);
    };
    env.calls.mission_removed = [](void* owner, KingdomsGame& game, KingdomsUnit& unit) {
        auto& state = match(owner);
        if (game.mission_end != 1)
            records::not_implemented("mission end reference");
        outcome::sim_fanout_end_slot1(state.end.lists, unit, state.end_hooks);
    };
    env.calls.assign_squad = [](void* owner, KingdomsUnit& unit, int32_t which) {
        auto& state = match(owner);
        const auto seat = unit.seat_byte;
        if (seat >= OA_KINGDOMS_PLAYER_COUNT)
            records::not_implemented("squad seat");
        const auto reference = match_unit_ref(state, unit);
        squads::sim_assign_unit_squad(
            unit,
            reference,
            which,
            state.game,
            state.game.players[seat],
            state.squads[seat],
            state.members[seat],
            unit.motion ? &state.motions.at(unit.motion - 1) : nullptr,
            {owner, [](void* context, oa_ref32 ref) {
                 auto& nav = match(context).paths.at(ref - 1);
                 if (nav.kind == sim::movement::navigator_kind_waypoint_path)
                     nav.flags |= sim::movement::path_mark_changed;
             }}
        );
    };
    setup.session.hooks.context = &setup;
    setup.session.hooks.chat =
        [](void* owner, std::string_view text, uint8_t channel, uint16_t flags, uint8_t seat) {
            char line[OA_KINGDOMS_MESSAGE_TEXT_BYTES];
            base::text::copy_terminated(line, text);
            const auto& pieces = match(owner).pieces.hooks;
            pieces.post_text(pieces.context, line, channel, flags, seat);
        };
    setup.session.hooks.team =
        [](void* owner, KingdomsPlayer& receiver, uint8_t sender, uint8_t value) {
            auto& state = match(owner);
            records::net_handle_directed_byte(state.session, receiver, sender, value);
            *state.report << "Sight from seat " << +sender << (value ? " shared" : " withheld")
                          << " at tick " << state.game.sim_tick << ".\n";
        };
    setup.session.hooks.speed = [](void* owner, uint8_t speed, int32_t send) {
        auto& state = match(owner);
        records::net_send_speed(state.delivery, state.speed, speed, send != 0, speed_hooks(state));
    };
    setup.session.hooks.finish = [](void* owner, uint8_t seat, bool victory) {
        auto& state = match(owner);
        if (victory)
            netgame::match_status::net_mark_respawn_wait(state.game, seat, state.status.finish);
        else
            netgame::match_status::net_clear_respawn_wait(state.game, seat, state.status.finish);
    };
    setup.session.hooks.builder =
        [](void* owner, KingdomsUnit* source, KingdomsUnit& subject, int32_t mode) {
            complete_product(owner, source, &subject, mode);
        };
    setup.session.hooks.broadcast =
        [](void* owner, uint32_t from, std::span<const uint8_t> bytes, records::Delivery mode) {
            auto& delivery = match(owner).delivery;
            if (mode == records::Delivery::unguaranteed)
                return records::net_broadcast_unguaranteed(delivery, from, bytes);
            return records::net_broadcast_record(delivery, from, bytes);
        };
    env.calls.send_unit_spawn = [](void* owner, KingdomsUnit& unit) {
        records::net_send_unit_spawn(match(owner).session, unit);
    };
    env.calls.send_build_complete = [](void* owner, KingdomsUnit& unit, KingdomsUnit& subject) {
        records::net_send_build_complete(match(owner).session, unit, subject);
    };
    map_script::MapScriptHooks& script = setup.load.script_hooks.owner;
    script.context = &setup;
    script.units = &env;
    script.convert_unit = convert_unit;
    script.sight_buffers = &setup.sight.buffers;
    script.finish_starts = [](void* owner, int32_t event, int32_t routes) {
        auto& state = match(owner);
        (void)netgame::match_status::net_submit_match_report(
            state.reports, event, static_cast<uint8_t>(routes), {}
        );
    };
    script.set_view = [](void* owner, int32_t x, int32_t y, int32_t glide) {
        auto& state = match(owner);
        present::view::render_set_view_or_target(state.game, x, y, glide, state.view_radar);
    };
    setup.view_radar = {&setup, [](void* context, const KingdomsGame& current) {
                            auto* widget =
                                ui::hud::render_effect_singleton(match(context).battle_map);
                            if (!widget)
                                records::not_implemented("battle map");
                            ui::hud::render_project_view_to_widget(current, *widget);
                            auto& state = match(context);
                            auto& panel = widget->blink.panel;
                            const auto& radar_camera = present::live::camera_or_classic(
                                state.picture ? &state.picture->live_camera : nullptr
                            );
                            const auto& radar_area = state.play_area;
                            if (present::live::turn_radar(
                                    radar_camera,
                                    current.view_x,
                                    current.view_y,
                                    present::live::edge_span(radar_area.x1, radar_area.x2),
                                    present::live::edge_span(radar_area.y1, radar_area.y2),
                                    panel.map_width,
                                    panel.map_height,
                                    static_cast<int32_t>(current.screen_div_x),
                                    static_cast<int32_t>(current.screen_div_y),
                                    panel.x,
                                    panel.y,
                                    panel.inset_x,
                                    panel.inset_y,
                                    &panel.camera_x,
                                    &panel.camera_y,
                                    &panel.camera_width,
                                    &panel.camera_height,
                                    [&](int32_t pixel_x, int32_t pixel_z) {
                                        return battle_height(state, MapPixel{pixel_x, pixel_z});
                                    }
                                )) {
                            }
                        }};
    setup.hooks.chase_focus = [](void* owner) {
        auto& state = match(owner);
        const int32_t x = state.game.view_x;
        const int32_t y = state.game.view_y;
        const bool tracking = state.game.focus_unit != 0;
        present::view::render_chase_focus(
            state.game, state.slots, state.shots.shots, state.runtime_seed, state.view_radar
        );
        if (tracking && (x != state.game.view_x || y != state.game.view_y))
            *state.report << "Followed view to " << state.game.view_x << ',' << state.game.view_y
                          << " at tick " << state.game.sim_tick << ".\n";
    };
    script.sound_gap = [](void* owner, const KingdomsGame&) {
        return audio::sound::audio_available_voices(match(owner).sound_device->mixer);
    };
    script.marker_point =
        [](void* owner, const KingdomsGame&, sim::map::CellPoint& point, int32_t index) {
            return scenario::sim_marker_point(match(owner).markers, point, index);
        };
    script.player_info = [](void* owner, const KingdomsPlayer& seat) -> const KingdomsPlayerInfo* {
        return player_info(owner, seat.player_info);
    };
    script.type_id = [](void* owner, const char* name) -> uint32_t {
        const auto* type = defs::find_by_unitname(&match(owner).types, name);
        return type ? type->def.id : 0;
    };
    script.unit_def = [](void* owner, const KingdomsUnit& unit) {
        const auto& sight = match(owner).sight;
        return sight.definition(owner, unit.def);
    };

    auto& named = setup.named_build;
    named.context = &setup;
    named.unit_definition = unit_definition;
    named.init_goal = flight_point;
    named.attach_goal = attach_flight_goal;
    named.set_goal_limit = [](void*, void* bytes, uint16_t radius) {
        sim::orders::air_goal_set_arrival_radius(
            *static_cast<sim::orders::OrderTarget*>(bytes), static_cast<int16_t>(radius)
        );
    };
    named.type_id = [](void* owner, const char* name) {
        const auto& lookup = match(owner).load.script_hooks.owner;
        return static_cast<uint16_t>(lookup.type_id(lookup.context, name));
    };
    setup.alerts.context = &setup;
    setup.alerts.definition = [](void* context, oa_ref32 ref) -> const KingdomsUnitDef& {
        const auto& match_state = match(context);
        return *match_state.sight.definition(context, ref);
    };
    setup.alerts.side = [](void* context, oa_ref32 ref) -> const KingdomsSide& {
        auto& game = match(context).game;
        if (!ref || ref > static_cast<uint32_t>(game.side_count))
            records::not_implemented("unit side");
        return game.sides[ref - 1];
    };
    setup.alerts.named =
        [](void* owner, const char* name, int32_t priority, uint8_t repeat, int32_t volume) {
            match(owner).named_build.play_build_sound(owner, name, priority, repeat, volume);
        };
    named.play_build_sound =
        [](void* owner, const char* name, int32_t priority, int32_t repeat, int32_t volume) {
            const auto playback = match_playback(match(owner));
            static_cast<void>(audio::sound::audio_play_named_sound(
                playback, name, priority, static_cast<uint32_t>(repeat), volume
            ));
        };

    script.play_named_sound = named.play_build_sound;
    bind_profile(setup);
    auto& allies = setup.load.allies;
    allies.context = &setup;
    allies.seats = {&setup, player_info};
    allies.setup_for = [](void* owner, KingdomsGame& session, int32_t index) {
        auto& copy = match(owner).seat_setup;
        copy = std::bit_cast<KingdomsNetPlayerSetup>(
            *player_info(owner, session.players[index].player_info)
        );
        return &copy;
    };
    allies.next_allied_seat = [](void* owner, int32_t seat, int32_t start) {
        auto& active = match(owner);
        return sim::core::remote::sim_next_allied_seat(
            active.game, seat, start, active.load.allies.seats
        );
    };
    bind_class_paths(setup);
    setup.start = {
        .settings = &setup.rules,
        .mission = &setup.load,
        .sight = script.sight_buffers,
        .sight_queue = env.sight_queue,
        .sight_hooks = env.sight,
        .classes = setup.movement.classes,
        .path_hooks = &setup.path_hooks,
        .units = &env,
        .missing_service = &setup.load_failure
    };
    auto& hooks = setup.hooks;
    hooks.context = &setup;
    hooks.seconds = elapsed;
    if (setup.room) {
        hooks.send_ping = [](void* owner) { match(owner).room->send_ping(); };
        hooks.sync_object = [](void* owner, int32_t force) {
            auto& active = match(owner);
            // Channel deadlines follow the display even when the match clock stops.
            const auto now =
                video::video_scale_display_clock(active.display, active.status.finish.clock);
            if (active.load_failure.empty() && !active.room->flush(now, force != 0))
                active.load_failure = "network channel flush";
        };
        hooks.dispatch_records = [](void* owner) {
            auto& active = match(owner);
            if (!active.load_failure.empty())
                return;
            auto& victory = current_victory(active);
            const auto seats = victory_seats(active);
            if (!active.room->dispatch(
                    active.rules,
                    owner_stream(active),
                    active.session,
                    {victory, active.selected.header, seats, {}},
                    active.clock.lock_step ? LanPace::locked : LanPace::live
                ))
                active.load_failure = "network state dispatch";
        };
    } else if (setup.recorded)
        bind_playback(setup);
    hooks.scan_units = [](void* owner) { match(owner).formations.scan(); };
    hooks.virtual_slot = [](void* owner) {
        auto& state = match(owner);
        auto* machine =
            state.chapter && state.chapter->owner ? &state.chapter->owner->machine : nullptr;
        if (!tick_skirmish_map(state.script, machine)) {
            if (state.chapter && state.chapter->command_error)
                records::not_implemented(state.chapter->command_error);
            records::not_implemented("scripted map tick");
        }
        if (state.chapter)
            ++state.chapter->map_ticks;
    };
    hooks.advance_messages = [](void* owner) {
        auto& state = match(owner);
        const auto options = std::bit_cast<ui::frontend::messages::InterfaceSettings>(state.speed);
        static_cast<void>(records::net_advance_message_ring(
            state.game, static_cast<uint32_t>(options.text_scroll_time)
        ));
    };
    hooks.sample_tick = [](void* owner) {
        auto& state = match(owner);
        if (state.trace_failed)
            return;
        const bool first = state.sampled == 0;
        if (first && !state.trace_path.empty())
            state.trace.open(state.trace_path, std::ios::binary);
        // The seat modulus sets the active pool, including its spare slot.
        // The backing store also has room for larger missions.
        const TickSample sample{
            state.game,
            std::span(state.slots).first(static_cast<size_t>(state.env.unit_count)),
            state.pools,
            state.shots,
            state.clock.generator,
            state.runtime_seed
        };
        state.trace_failed = !write_match_tick(
            sample,
            state.clock.match_seed,
            first,
            state.trace_path.empty() ? nullptr : &state.trace,
            *state.report
        );
        ++state.sampled;
    };
    setup.world_effects.pictures.context = &setup;
    setup.world_effects.pictures.draw = [](void* owner,
                                           const formats::gaf::Frame* frame,
                                           int32_t x,
                                           int32_t y,
                                           uint8_t shadow,
                                           int32_t fade,
                                           uint32_t alpha) {
        draw_world_frame(match(owner), frame, {x, y}, {}, shadow, fade, alpha);
    };
    setup.world_effects.pictures.standing =
        [](void* owner, const formats::gaf::Frame* frame, int32_t x, int32_t y, int32_t elevation) {
            draw_world_frame(match(owner), frame, {x, y}, elevation);
        };
    setup.world_effects.pictures.blended =
        [](void* owner, const formats::gaf::Frame* frame, int32_t x, int32_t y, int32_t elevation) {
            draw_effect(match(owner), frame, {x, y}, elevation, 1, 0, 0, true);
        };
    setup.world_effects.pictures.sequence = [](void* owner,
                                               oa_ref32 slot) -> const formats::gaf::Sequence& {
        const auto* picture = match(owner).animations.sequence(slot);
        if (!picture)
            records::not_implemented("world sprite sequence");
        return *picture;
    };
    setup.world_effects.hooks.context = &setup;
    setup.world_effects.hooks.column =
        [](void*, const sim::map::CellPoint& point, int32_t size, int32_t duration, int32_t layer) {
            units::sim_effect_column(point, size, duration, layer);
        };
    setup.world_effects.hooks.settle = [](void* owner, effects::EffectPool& pool) {
        auto& state = match(owner);
        auto& cache = state.world_effects.manager->cache;
        sim::script::calls::FlyingHooks flight{};
        flight.context = owner;
        flight.step_emitter = [](void* context, oa_ref32 emitter) {
            return step_spray(match(context), emitter);
        };
        flight.drop_emitter = [](void* context, oa_ref32 emitter, uint8_t) {
            release_spray(match(context), emitter);
            return emitter;
        };
        flight.effect = [](void* context,
                           effects::EffectPool&,
                           const sim::map::CellPoint& point,
                           int32_t kind,
                           int32_t light) {
            auto& world = match(context).world_effects;
            effects::render_spawn_world_effect(*world.manager, world, point, kind, light);
        };
        flight.free_surface = [](void* context, KingdomsModelLayer& layer) {
            auto& active = match(context);
            const auto& store = active.world_effects.manager->cache;
            const auto offset =
                reinterpret_cast<const uint8_t*>(&layer) - reinterpret_cast<const uint8_t*>(&store);
            const auto slot = flying_picture_base +
                              static_cast<oa_ref32>(offset + offsetof(KingdomsModelLayer, picture));
            present::core::render_release_surface(
                layer, &active.active_types.pictures.memory, slot, model_picture_hooks(context)
            );
        };
        sim::script::calls::tick_flying_pieces(
            {pool, {reinterpret_cast<uint8_t*>(&cache), sizeof(cache)}},
            state.game,
            state.plots,
            state.selected.lava_world,
            state.selected.no_sea_level_trigger,
            flight
        );
    };
    hooks.destroy_fixed = [](void* owner) {
        auto& world = match(owner).world_effects;
        if (!world.manager)
            records::not_implemented("match effects manager");
        effects::render_expire_effect_nodes(*world.manager, world);
    };
    bind_feature_events(setup);
    hooks.tick_map_features = tick_map_features;
    bind_model_scene(setup);
    auto& visible = setup.battle.sight.effect_hooks;
    visible.context = &setup;
    visible.linked_draw = draw_shot_model;
    visible.draw_frame = [](void* owner,
                            int32_t x,
                            int32_t y,
                            int32_t half_width,
                            int32_t half_height,
                            int32_t alpha) {
        auto pictures = model_picture_hooks(owner);
        pictures.query = [](void* context, int32_t selector) {
            return match(context).software->backend.query_value(selector);
        };
        pictures.mode = [](void* context, int32_t mode) {
            match(context).software->backend.set_state(mode);
        };
        pictures.quad = [](void* context,
                           oa_ref32 texture,
                           std::span<const present::core::MarkerVertex, 4> corners) {
            auto& state = match(context);
            const auto& display = state.battle.hooks;
            display.quad(
                display.context, state.software->holder.backend, texture, corners, nullptr
            );
        };
        present::core::render_draw_alpha_marker(
            x,
            y,
            half_width,
            half_height,
            static_cast<uint32_t>(alpha),
            match(owner).game.fx_white_texture,
            pictures
        );
    };
    visible.prepare = [](void* owner, sim::visibility::EffectOwner&) {
        auto& state = match(owner);
        effects::FlyingDraw draw{};
        draw.context = owner;
        draw.paint = [](void* context, const KingdomsUnit& unit, sim::script::calls::FlyingBlock&) {
            display_unit(match(context), unit);
        };
        effects::render_draw_flying_pieces(
            *state.world_effects.manager, state.game, state.rules, state.sight.buffers, draw
        );
    };
    visible.resolve = [](void* owner, oa_ref32 slot) -> const sim::visibility::EffectNode* {
        return &match(owner).world_effects.manager->effect(slot);
    };
    visible.on_screen = [](void* owner, const sim::map::CellPoint& point) -> int {
        return present::view::console_test_point_in_view(match(owner).game, point);
    };
    visible.sprite = [](void* owner, std::span<const std::byte, 12> bytes) -> int {
        KingdomsFeatureCursor cursor{};
        std::memcpy(&cursor, bytes.data(), sizeof(cursor));
        auto& state = match(owner);
        const auto* frame =
            present::core::render_frame_pointer(cursor, state.animations.sequence(cursor.sequence));
        const auto& access = state.software->backend.hooks.pixels;
        return frame ? static_cast<int>(access.refer(access.context, frame)) : 0;
    };
    visible.draw_sprite = [](void* owner,
                             int slot,
                             int32_t x,
                             int32_t y,
                             int32_t shadow,
                             int32_t fade,
                             int32_t alpha,
                             int32_t elevation) {
        auto& state = match(owner);
        const auto& access = state.software->backend.hooks.pixels;
        const auto* frame = reinterpret_cast<const formats::gaf::Frame*>(
            access.resolve(access.context, static_cast<oa_ref32>(slot))
        );
        draw_effect(
            state,
            frame,
            {x, y},
            elevation,
            static_cast<uint8_t>(shadow),
            fade,
            static_cast<uint32_t>(alpha),
            false
        );
    };
    setup.battle.flight.context = &setup;
    setup.battle.flight.step = [](void* owner, oa_ref32 behavior, KingdomsShot& shot) {
        auto& state = match(owner);
        using enum defs::BehaviorKind;
        const auto kind = state.walk_state.spell_kind(behavior);
        if (kind == melee)
            return; // Melee has no flying picture.
        if (kind == lightning)
            return draw_bolt(state, state.types.weapons.at(behavior - 1).assets, shot);
        if (kind == fire || kind == bluefire || kind == dieselflame)
            return draw_flame(state, shot);
        if (const auto impact = wave_impact(kind)) {
            WaveContext wave{state, state.types.weapons.at(behavior - 1).assets, shot};
            return sim::combat::render_draw_wave(
                wave.assets.remote, shot, state.shot_env, wave.hooks(), *impact
            );
        }
        if (kind == hail)
            return sim::combat::sim_forward_hail_slot_38(shot, state.shot_hooks.hail);
        if (kind == wandering) {
            present::view::DueSprite sprite{};
            sprite.position = {shot.live_x, shot.live_y, shot.live_z};
            sprite.tick = shot.ready_tick;
            std::memcpy(&sprite.cursor, shot.weapon_art_state, sizeof sprite.cursor);
            const auto& frame = state.software->frame;
            present::view::render_draw_due_sprite(
                state.game,
                {frame.clip_left(), frame.clip_top(), frame.clip_right(), frame.clip_bottom()},
                state.env.plots,
                sprite,
                state.world_effects.pictures
            );
            shot.live_y = sprite.position.y;
            return;
        }
        auto draw = sim::visibility::draw_timed_effect;
        switch (kind) {
        case ballistic:
        case dropped:
            break;
        case line_mind:
        case line_stone:
        case line_frozen:
        case line_other:
        case guided:
            draw = sim::visibility::draw_due_effect;
            break;
        default:
            records::not_implemented("spell picture");
        }
        const auto seat = state.game.periodic_seat;
        const auto* spell = sim::combat::weapon_from(state.shot_env.weapons, shot.weapon);
        draw(
            shot,
            *spell,
            state.env.plots,
            state.game,
            state.rules,
            state.game.players[seat],
            state.sight.buffers.grid,
            state.los.at(seat).data(),
            state.battle.sight.effect_hooks
        );
    };
    auto& display = setup.battle.display;
    display.automatic = true;
    display.margin = 2;
    display.speed = setup.pace->refresh.detail_limit;
    auto& battle = setup.battle.hooks;
    battle.bounds = [](void* target,
                       oa_ref32 root,
                       sim::core::battle::AxisVector& low,
                       sim::core::battle::AxisVector& high,
                       int32_t recurse) {
        model_bounds(display_match(target), root, low, high, recurse);
    };
    battle.feature = draw_feature;
    battle.effects = [](void* context) {
        auto& active = display_match(context);
        effects::gui_draw_visible_effect_nodes(
            active.world_sprites,
            active.game,
            active.rules,
            active.sight.buffers,
            active.world_effects.pictures
        );
    };
    battle.key = [](void* context, int32_t code) -> int32_t {
        return display_match(context).walk_state.keyboard->held(code);
    };
    battle.visible = [](void* context,
                        const KingdomsPlayer& viewer,
                        int16_t x,
                        int16_t z,
                        int16_t width,
                        int16_t depth,
                        int16_t height) -> int32_t {
        auto& active = display_match(context);
        const auto seat = active.game.periodic_seat;
        return sim::visibility::feature_in_sight(
            viewer,
            x,
            z,
            width,
            depth,
            height,
            active.rules,
            active.sight_words.data(),
            active.los.at(seat).data(),
            seat
        );
    };
    battle.weapon = [](void* context, oa_ref32 ref) -> const KingdomsWeapon& {
        const auto& weapons = display_match(context).weapons;
        if (!ref || ref >= weapons.size())
            records::not_implemented("battle mana definition");
        return weapons[ref];
    };
    battle.mana_per_shot =
        [](void* context, const KingdomsWeapon& spell, const KingdomsUnit& unit) {
            return sim::combat::mana_per_shot(spell, &unit, display_match(context).walk);
        };
    battle.panel = [](void* context, const char* name, const char* kind) {
        return display_match(context).panel_layout->battle_panel(name, kind);
    };
    battle.ghost = [](void* context) {
        auto& active = display_match(context);
        auto& band = active.selection;
        auto& view = active.battle;
        band.playfield = active.play_area;
        band.max_x = view.display.width - 1;
        band.max_y = view.display.height - 1;
        sim::orders::OrderCommandWorld world{};
        world.tables = view.tables;
        world.plain_command_byte = active.options.use_left_click;
        video::ClockHooks clock{.seconds = elapsed};
        if (active.sampled == active.snapshot_tick && active.picture && active.picture->drag_start)
            pick_selection_drag(active, video::video_scale_display_clock(active.display, clock));
        ui::hud::ui_hud_draw_selected_model(
            active.game, band, world, active.display, clock, placement_drawing(view)
        );
    };
    battle.shroud_picture = [](void* context) -> sim::visibility::ShroudPicture& {
        auto& picture = display_match(context).terrain.shroud.picture;
        if (!picture)
            records::not_implemented("battle shroud picture");
        return *picture;
    };
    battle.node = [](void* context, oa_ref32 link) {
        auto& active = display_match(context);
        if (link && link == active.spray.splash) {
            const auto& box = active.play_area;
            effects::render_draw_visible_particles(
                active.splash.list,
                active.emitters.spots,
                active.splash_vertices,
                active.game,
                {box.x1, box.y1, box.x2, box.y2},
                point_picture_hooks(active, active.spots_drawn)
            );
            return;
        }
        auto& wake = model_wake(active, link);
        auto& slot = wake.storage.slot;
        const auto& head = wake.nodes.at(slot.emitter.list.sentinel);
        slot.sentinel = {head.next, head.prev};
        const auto& frame = active.software->frame;
        effects::ParticleView camera{
            active.game,
            {frame.clip_left(), frame.clip_top(), frame.clip_right(), frame.clip_bottom()}
        };
        const auto& display = active.battle.hooks;
        effects::ParticleDrawHooks draw{};
        draw.context = context;
        draw.holder = display.holder;
        draw.enter = display.acquire;
        draw.leave = display.release;
        // The software device draws points directly, without a texture stage.
        draw.mode = [](void* data, oa_ref32 device, uint32_t, uint32_t) {
            (void)display_backend(display_match(data), device);
        };
        draw.submit = [](void* data,
                         oa_ref32 device,
                         uint32_t primitive,
                         std::span<const effects::ParticleVertex> vertices) {
            std::array<KingdomsDrawVertex, ModelWake::capacity> points{};
            for (size_t i = 0; i < vertices.size(); ++i)
                points.at(i) = std::bit_cast<KingdomsDrawVertex>(vertices[i]);
            display_backend(display_match(data), device)
                .draw_batch(
                    static_cast<int32_t>(primitive), points, static_cast<int32_t>(vertices.size())
                );
        };
        effects::render_submit_point_batch(wake.storage, wake.nodes, camera, draw);
    };
    battle.model_object = [](void* context, oa_ref32 link) -> const KingdomsModelObject& {
        return script_model(&display_match(context), link).object;
    };
    battle.definition = [](void* context, oa_ref32 ref) -> KingdomsUnitDef& {
        auto& active = display_match(context);
        if (!ref || ref >= active.definitions.size())
            records::not_implemented("battle unit type");
        return active.definitions[ref];
    };
    battle.player = [](void* context, oa_ref32 ref) -> const KingdomsPlayer& {
        const auto& players = display_match(context).game.players;
        // The battle names a seat by its number, counted from one. The match clock names the
        // player it waits for by the row's place in the game record.
        for (size_t row = 0; row < std::size(players); ++row)
            if (ref == row + 1 ||
                ref == offsetof(KingdomsGame, players) + row * sizeof(KingdomsPlayer))
                return players[row];
        records::not_implemented("battle player");
    };
    battle.label = [](void* context, const char* key) {
        return data::languages::translate(&display_match(context).battle_labels, key);
    };
    battle.squads = [](void* context, const KingdomsPlayer& seat) -> const squads::SquadTable& {
        return display_match(context).squads.at(seat.index);
    };
    hooks.refresh_desktop = [](void* owner, int32_t draw, int32_t) {
        auto& active = match(owner);
        if (!active.software || !active.battle_map)
            records::not_implemented("battle display");
        // The previous pass has finished with its handles. The next begin_scene pins anew.
        active.ground_pin = 0;
        active.drops_drawn = 0;
        active.spots_drawn = 0;
        auto& view = active.battle;
        auto& env = active.env;
        active.software->bind_view(
            view, active.terrain, active.sections, active.hot, active.play_area
        );
        if (active.software->radar != active.battle_map.get()) {
            ui::hud::render_set_radar_view_mode(
                active.game, *active.battle_map, radar_layout(active)
            );
        }
        active.software->bind_radar(view, *active.battle_map);
        bind_order_marks(active);
        view.display.filler_texture = active.game.fx_black_texture;
        view.display.message_limit = active.options.max_text_lines;
        view.display.show_all_messages = active.options.chat_level != 0;
        view.display.bars = active.visual.damage_bars != 0;
        view.display.blood = active.visual.pixel_sampling != 0;
        view.display.blood_spots = true;
        view.display.spots_node = active.spray.splash;
        if (view.display.bars)
            active.software->bind_health(view.display);
        view.sight.settings = &active.rules;
        view.sight.device = active.terrain.shroud.device;
        view.sight.bytes = active.los.at(active.game.periodic_seat);
        view.features = active.features.definitions;
        const auto& local = active.game.players[active.game.local_seat];
        view.first_slot = view.overlay.first_unit = static_cast<uint16_t>(local.units_begin);
        view.last_slot = view.overlay.last_unit = static_cast<uint16_t>(local.units_end);
        view.overlay.visibility = view.sight.bytes;
        view.overlay.units = active.slots;
        view.overlay.definitions = active.definitions;
        view.overlay.cells = active.search_cells;
        view.overlay.screen_height = active.window_height;
        fill_battle_issue_tables(active);
        view.shots = active.shot_env;
        view.phases = env.phase;
        if (active.pace == &active.fixed_pace.pace)
            active.fixed_pace.step();
        auto& pace = *active.pace;
        // The battle display moves its detail speed toward this rate after the
        // picture is drawn, so the models below use the speed it left last time.
        view.display.rate = static_cast<uint16_t>(pace.counted);
        pace.refresh.updates = 0;
        active.next_layer = 0;
        // A display frame steps twice. The result is latched on its own step,
        // and this draw is the picture of the frame that reached it.
        if (active.picture && (active.presenting || active.sampled >= active.snapshot_tick))
            active.software->begin_picture();
        const auto classic_count = active.game.hot_index;
        std::vector<uint16_t> classic_ids;
        const bool countable =
            classic_count >= 0 && static_cast<std::size_t>(classic_count) <= active.hot.size();
        if (countable)
            classic_ids.assign(
                active.hot.begin(), active.hot.begin() + static_cast<std::size_t>(classic_count)
            );
        const bool widened = countable && widen_turned_list(active, view);
        ui::hud::ui_hud_refresh_ingame_desktop(view, draw);
        pace.refresh.detail_limit = view.display.speed;
        if (widened) {
            std::copy(classic_ids.begin(), classic_ids.end(), active.hot.begin());
            active.game.hot_index = classic_count;
            view.turned_rows = 0;
        }
    };
    hooks.dispatch_keys = [](void* owner) {
        ui::console::console_dispatch_key(match(owner).commands.state);
    };
    hooks.edge_scroll = [](void* owner) {
        auto& state = match(owner);
        if (!state.battle_controls || state.pause_menu)
            return;
        auto& game = state.game;
        if (!state.pointer_seen)
            present::core::restore_cursor_sample(
                state.pointer, {state.window_width / 2, state.window_height / 2}
            );
        present::view::ViewScrollHooks scroll{};
        scroll.context = owner;
        scroll.display = [](void* context) -> const present::core::CursorDisplay& {
            return match(context).pointer;
        };
        scroll.position = [](void* context, int32_t& x, int32_t& y) {
            const auto& point = match(context).pointer.sample;
            x = point.x;
            y = point.y;
        };
        scroll.focus = [](void* context) {
            auto& current = match(context);
            return current.pointer_focused ? current.game.window : oa_ref32{};
        };
        scroll.key = [](void* context, int32_t key) {
            return match(context).walk_state.keyboard->held(key);
        };
        scroll.allowed = [](void* context) {
            ui::hud::ScrollHooks access{};
            access.context = context;
            access.mutex = [](void* p) {
                auto& h = match(p).battle.hooks;
                return h.text_lock(h.context);
            };
            access.acquire = [](void* p, oa_ref32 lock) {
                auto& current = match(p);
                auto& h = current.battle.hooks;
                const auto& ui = h.enter(h.context, lock);
                const auto& pixels = current.software->backend.hooks.pixels;
                return pixels.refer(pixels.context, &ui);
            };
            access.release = [](void* p, oa_ref32 lock) {
                auto& h = match(p).battle.hooks;
                h.leave(h.context, lock);
            };
            access.root = [](void* p) { return match(p).battle_controls->desktop_records(); };
            return ui::hud::ui_hud_pick_end_banner(access);
        };
        const int32_t x = game.view_x, y = game.view_y;
        const auto options = std::bit_cast<ui::frontend::messages::InterfaceSettings>(state.speed);
        present::view::render_edge_scroll_view(
            game,
            options.scroll_speed,
            state.window_width,
            state.window_height,
            scroll,
            state.view_radar
        );
        const auto& edge_camera =
            present::live::camera_or_classic(state.picture ? &state.picture->live_camera : nullptr);
        int32_t turned_x = x;
        int32_t turned_y = y;
        const auto& edge_area = state.play_area;
        if (present::live::turned_edge(
                edge_camera,
                x,
                y,
                game.view_x,
                game.view_y,
                present::live::edge_span(edge_area.x1, edge_area.x2),
                present::live::edge_span(edge_area.y1, edge_area.y2),
                turned_x,
                turned_y,
                [&](int32_t pixel_x, int32_t pixel_z) {
                    return battle_height(state, MapPixel{pixel_x, pixel_z});
                }
            ))
            present::view::render_set_view_or_target(
                game, turned_x, turned_y, present::live::no_glide, state.view_radar
            );
        if (x != game.view_x || y != game.view_y)
            *state.report << "Scrolled view to " << game.view_x << ',' << game.view_y << " at tick "
                          << game.sim_tick << ".\n";
    };
    hooks.list_units = [](void* owner) {
        auto& active = match(owner);
        const auto& box = active.play_area;
        present::view::render_list_playfield_units(
            active.game,
            active.rules,
            {box.x1, box.y1, box.x2, box.y2},
            active.slots,
            active.definitions,
            active.plots,
            active.sight.buffers,
            active.hot
        );
        fill_battle_issue_tables(active);
        const auto& listed = present::live::camera_or_classic(
            active.picture ? &active.picture->live_camera : nullptr
        );
        const auto& local = active.game.players[active.game.local_seat];
        if (present::live::report_unit_screens(
                listed,
                active.game.view_x,
                active.game.view_y,
                present::live::edge_span(box.x1, box.x2),
                present::live::edge_span(box.y1, box.y2),
                box.x1,
                box.y1,
                active.report,
                static_cast<int>(local.units_begin),
                static_cast<int>(local.units_end),
                [&](int slot) {
                    const auto& unit = active.slots[static_cast<std::size_t>(slot)];
                    return present::live::screen_unit(
                        slot, unit.pos_x, unit.pos_y, unit.pos_z, unit.flags, unit.health
                    );
                },
                [&](int32_t pixel_x, int32_t pixel_z) {
                    return battle_height(active, MapPixel{pixel_x, pixel_z});
                }
            )) {
        }
        if (active.sampled == active.snapshot_tick && active.picture) {
            if (active.picture->select_visible) {
                ui::hud::Desktop desktop{active.game, active.slots, active.hot, active.definitions};
                desktop.hooks.context = owner;
                desktop.hooks.refresh_selection = refresh_unit_panel;
                ui::hud::select_visible_units(desktop, true);
            } else
                refresh_unit_panel(owner);
        }
    };
    hooks.advance_effects = [](void* owner) {
        auto& state = match(owner);
        effects::render_advance_effect_nodes(state.world_sprites, state.world_effects.pictures);
    };
    hooks.tick_anim_plays = [](void* owner) {
        auto& state = match(owner);
        auto& cache = state.geometry;
        effects::EffectRecords<KingdomsFeatureCursor> cursors{};
        cursors.context = &cache;
        cursors.resolve = [](void* context, oa_ref32 link) -> KingdomsFeatureCursor& {
            return static_cast<present::model::ModelCache*>(context)->cursor(link);
        };
        effects::PictureHooks pictures{};
        pictures.context = &cache;
        pictures.sequence = [](void* context, oa_ref32 link) -> const formats::gaf::Sequence& {
            return *static_cast<present::model::ModelCache*>(context)->textures.at(link - 1);
        };
        effects::render_tick_anim_plays(
            state.game, {state.game.anim_play_list, cache.animations}, cursors, pictures
        );
    };
    hooks.counter = [](void*, tick::CounterParts& parts) {
        const auto count =
            static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
        parts.low = static_cast<uint32_t>(count);
        parts.high = static_cast<uint32_t>(count >> 32);
    };
    hooks.milliseconds = [](void* owner) {
        return static_cast<int32_t>(display_clock(match(owner)));
    };
    hooks.session_kind = [](void* owner, oa_ref32) {
        return mission::campaign_kind(&match(owner).selected.header);
    };
    // Match start names every seat, including seats a save did not list.
    // The score reader then fills the seats that save recorded.
    hooks.init_seat = [](void* owner, int32_t seat, int32_t mode, int32_t side, int32_t) {
        if (seat < 0 || seat >= OA_KINGDOMS_PLAYER_COUNT)
            return;
        name_seat(
            match(owner),
            static_cast<uint8_t>(seat),
            static_cast<int8_t>(mode),
            static_cast<int8_t>(side),
            nullptr
        );
    };
    bind_footprint(setup);
    bind_player_status(setup);
    hooks.tick_player_status = [](void* owner, int32_t iterations, int32_t remaining) {
        auto& state = match(owner);
        netgame::match_status::net_tick_player_status(
            state.game, iterations, remaining, state.status
        );
    };
    hooks.mission_name = [](void* owner, oa_ref32 ref) -> const char* {
        auto& state = match(owner);
        if (ref != state.game.mission)
            records::not_implemented("selected network mission");
        return state.selected.mission_name;
    };
    hooks.mission_ready = [](void* owner, oa_ref32 ref, const char* name) -> uint32_t {
        const auto& state = match(owner);
        return ref == state.game.mission && state.selected.after_kingdom &&
               !std::strcmp(name, state.selected.mission_name);
    };
    hooks.resolve_mission = [](void* owner, oa_ref32 ref, const char* name) -> int32_t {
        auto& state = match(owner);
        return state.hooks.mission_ready(owner, ref, name) && state.selected.strings[1][0] &&
               state.game.unit_def_count > 1;
    };
    hooks.host_id = [](void* owner) {
        auto& state = match(owner);
        return state.room ? state.room->host_id()
                          : static_cast<int32_t>(records::net_setup_host_id(state.session));
    };
    hooks.host_seat = [](void* owner) -> uint32_t { return match(owner).room->host_seat(); };
    hooks.request_file = [](void* owner, char* path, KingdomsPlayer& seat) {
        (void)match(owner).room->request_map_file(path, seat);
    };
    hooks.file_pending = [](void* owner) -> uint32_t {
        return match(owner).room->file_transfer_pending();
    };
    hooks.file_progress = [](void* owner) -> uint32_t {
        return match(owner).room->file_transfer_progress();
    };
    hooks.sleep = [](void* owner, uint32_t) {
        auto& state = match(owner);
        // The recorded players finished loading before their battle was played.
        if (state.recorded)
            std::ranges::fill(state.game.loaded_ack, uint8_t{1});
        if (!state.room)
            poll_load(state.game, owner, send_roster);
        else if (!state.room->poll_load(owner, send_roster))
            state.load_failure = "network load acknowledgement";
    };
}

/// The side stored for one numbered seat, or -1 when that seat has none.
/// A missing account is created and then skipped: it has no side text yet.
/// The stored name matches a loaded side without regard to letter case.
int32_t saved_seat_side(const KingdomsGame& game, oa::data::save_bank::Bank& bank, int seat) {
    // Seats are Player0 through Player9. The buffer fits any int so the
    // formatted name is never cut off.
    char account[32];
    std::snprintf(account, sizeof account, "Player%i", seat);
    if (!bank_open_account(&bank, account))
        return -1;
    const char* stored = bank_get_text(&bank, "Side", nullptr);
    if (stored == nullptr || stored[0] == '\0')
        return -1;
    const int32_t limit = static_cast<int32_t>(OA_KINGDOMS_SIDE_SLOT_COUNT);
    const int32_t count = game.side_count < limit ? game.side_count : limit;
    for (int32_t index = 0; index < count; ++index) {
        const char* name = game.sides[index].name;
        std::size_t length = 0;
        while (length < OA_KINGDOMS_SIDE_TEXT_BYTES && name[length] != '\0')
            ++length;
        std::size_t at = 0;
        for (; at < length; ++at) {
            unsigned char left = static_cast<unsigned char>(name[at]);
            unsigned char right = static_cast<unsigned char>(stored[at]);
            if (right == '\0')
                break;
            if (left >= 'A' && left <= 'Z')
                left = static_cast<unsigned char>(left - 'A' + 'a');
            if (right >= 'A' && right <= 'Z')
                right = static_cast<unsigned char>(right - 'A' + 'a');
            if (left != right)
                break;
        }
        if (at == length && stored[at] == '\0')
            return index;
    }
    return -1;
}

constexpr std::size_t saved_prefix_letters = OA_KINGDOMS_SIDE_PREFIX_BYTES - 1;

/// Appends each saved seat's side prefix and a separating space. A seat with
/// no account, no side text, or a name that matches no loaded side is left out.
void saved_side_prefixes(
    void* owner, oa_ref32 ref, std::span<char, defs::side_list_bytes> prefixes
) {
    auto& game = match(owner).game;
    auto& bank = chapter_bank(owner, ref);
    for (int seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        const auto side = saved_seat_side(game, bank, seat);
        if (side < 0)
            continue;
        const char* prefix = game.sides[side].nameprefix;
        std::size_t length = 0;
        while (length < saved_prefix_letters && prefix[length] != '\0')
            ++length;
        oa::base::text::append_terminated(prefixes, {prefix, length});
        oa::base::text::append_terminated(prefixes, " ");
    }
}

/// Switches from the installed directory to the active sides. Keep the directory
/// digest separate, since mission type numbers only exist after selection.
bool select_types(
    Setup& setup, const AssetStore& store, const defs::LoadContext& context, std::ostream& out
) {
    auto& catalogue = setup.catalogue;
    catalogue.files = &store;
    catalogue.context = context;
    catalogue.loaded = &setup.types;
    catalogue.definitions = setup.definitions;
    setup.snapshot_bytes.resize(catalogue.definitions.size_bytes());
    setup.snapshot.storage = setup.snapshot_bytes;
    catalogue.snapshots.context = &setup;
    catalogue.snapshots.discard = [](void* owner, std::span<KingdomsUnitDef>) {
        defs::discard_unit_snapshot(match(owner).snapshot);
    };
    catalogue.snapshots.store = [](void* owner, std::span<const KingdomsUnitDef> active) {
        defs::store_unit_snapshot(match(owner).snapshot, active);
    };
    auto& filter = catalogue.filter;
    filter.crusades_balance = setup.rules.crusades_balance;
    filter.settings = &setup.rules;
    filter.hooks.context = &setup;
    filter.hooks.mission_kind = setup.hooks.session_kind;
    filter.hooks.info_for = [](void* owner, oa_ref32 ref) -> const KingdomsPlayerInfo* {
        return player_info(owner, ref);
    };
    auto& game = setup.game;
    if (setup.resume && *setup.resume && game.mission_script != 0)
        filter.hooks.saved_prefixes = saved_side_prefixes;
    game.reload_unit_defs = 1;
    defs::defs_reload_unit_fbi(game, catalogue);
    auto& env = setup.env;
    env.def_count = game.unit_def_count;
    env.map.definition_count = env.def_count;
    const map_script::MapScriptHooks& script = setup.load.script_hooks.owner;
    out << "Match types: " << env.def_count - 1;
    if (!setup.chapter) {
        if (setup.resume && *setup.resume && game.mission_script != 0) {
            auto& bank = chapter_bank(&setup, game.mission_script);
            for (int seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
                const auto side = saved_seat_side(game, bank, seat);
                if (side < 0)
                    continue;
                const char* name = game.sides[side].commander;
                const auto id = script.type_id(script.context, name);
                if (!id || id >= static_cast<uint32_t>(env.def_count))
                    return false;
                out << ", " << env.defs[id].unitname << " #" << id;
            }
        } else {
            for (const auto& seat : game.players) {
                if (!seat.occupied)
                    continue;
                const auto side = script.player_info(script.context, seat)->side;
                const char* name = game.sides[side].commander;
                const auto id = script.type_id(script.context, name);
                if (!id || id >= static_cast<uint32_t>(env.def_count))
                    return false;
                out << ", " << env.defs[id].unitname << " #" << id;
            }
        }
    }
    out << '\n';
    publish_types(setup);
    auto& shots = setup.shot_env;
    shots.units = {env.units, env.map.units_end};
    shots.game = &game;
    shots.features = setup.features.definitions.data();
    shots.pool = &setup.shots;
    shots.plots = env.plots;
    shots.draw_state = env.draw_state;
    shots.random_state = env.slot_seed;
    shots.damage_scatter = 1;
    shots.damage_scale = &setup.damage_scale;
    shots.effects.shake_visible = [](void* owner, const sim::map::CellPoint& pos) -> int32_t {
        return present::view::console_test_point_in_view(impact_match(owner).game, pos);
    };
    shots.effects.shake = [](void* owner, int32_t magnitude, int32_t duration) {
        auto& state = impact_match(owner);
        present::view::console_blend_saved_point(
            state.game, state.console_settings.no_shake, magnitude, duration
        );
    };
    shots.effects.play_sound =
        [](void* owner, uint16_t index, int32_t channel, const sim::map::CellPoint& pos) {
            play_at(impact_match(owner), index, channel, pos);
        };
    shots.effects.play_class = [](void* owner,
                                  int32_t category,
                                  const char* body,
                                  int32_t channel,
                                  const sim::map::CellPoint& pos) {
        play_category(
            impact_match(owner), category, body, channel, audio::sound::volume_in_view, &pos
        );
    };
    setup.shot_hooks.sound =
        [](void* owner, uint16_t index, int32_t channel, sim::map::CellPoint pos) {
            play_at(match(owner), index, channel, pos);
        };
    shots.effects.spawn_effect =
        [](void* context, const sim::map::CellPoint& pos, int32_t kind, int32_t light) {
            auto& world = impact_match(context).world_effects;
            if (!world.manager)
                records::not_implemented("impact effect storage");
            effects::render_spawn_world_effect(*world.manager, world, pos, kind, light);
        };
    env.shots = &shots;
    setup.shot_hooks.context = &setup;
    setup.shot_hooks.flight.context = &setup;
    setup.shot_hooks.flight.start_nimbus =
        [](void* owner, oa_ref32 machine, oa_ref32 art, int32_t frame) {
            auto& state = match(owner);
            auto& object = state.models.at(machine - 1).state->object;
            start_animation(state, object.background, art, frame);
        };
    shots.calls.start_art = [](void* owner, uint8_t* bytes, oa_ref32 art, int32_t frame) {
        KingdomsFeatureCursor cursor{};
        std::memcpy(&cursor, bytes, sizeof(cursor));
        start_animation(match(owner), cursor, art, frame);
        std::memcpy(bytes, &cursor, sizeof(cursor));
    };
    shots.calls.step_art = [](void* owner, uint8_t* bytes) {
        auto& state = match(owner);
        KingdomsFeatureCursor cursor{};
        std::memcpy(&cursor, bytes, sizeof(cursor));
        state.walk.step_sequence(state.walk.context, cursor);
        std::memcpy(bytes, &cursor, sizeof(cursor));
    };
    setup.hooks.step_shots = [](void* owner) {
        auto& state = match(owner);
        sim::combat::sim_step_shot_records(state.shot_env, state.types.weapons, state.shot_hooks);
    };
    shots.calls.context = &setup;
    shots.calls.fire_armed = refresh_structure;
    shots.calls.take_mind = [](
                                void* owner, KingdomsUnit& unit, KingdomsPlayer& seat, int32_t mode
                            ) { (void)convert_unit(owner, unit, seat, mode); };
    env.calls.place_feature = [](void* owner,
                                 KingdomsUnit& unit,
                                 int32_t level,
                                 int32_t effect,
                                 int32_t stone,
                                 int32_t frozen) {
        const auto* definition = unit_definition(owner, unit);
        if (!definition)
            records::not_implemented("unit remains definition");
        sim::features::sim_place_unit_remains(
            match(owner).feature_objects,
            unit,
            *definition,
            level,
            effect,
            static_cast<uint8_t>(stone),
            static_cast<uint8_t>(frozen)
        );
    };
    env.calls.notify_activity = [](void* owner, KingdomsUnit& unit, int32_t self_destruct) {
        const auto* definition = unit_definition(owner, unit);
        if (!definition)
            records::not_implemented("death explosion definition");
        sim::combat::sim_detonate_unit(unit, *definition, self_destruct, match(owner).shot_env);
    };
    setup.announcements.calls.explode = env.calls.notify_activity;
    shots.calls.weapon_damage = spell_damage;
    shots.spread_extra = setup.visual.pixel_sampling;
    shots.calls.emit_burst = launch_script_piece;
    shots.calls.spread_position = [](void* owner, int32_t* out, oa_ref32 ref, oa_ref32 piece) {
        auto& state = match(owner);
        auto& unit = *state.pieces.hooks.unit_for_ref(owner, ref);
        const auto position = sim::script::calls::piece_world_position(
            unit, match_model(owner, unit.script_machine).table(), static_cast<int32_t>(piece)
        );
        out[0] = position.x;
        out[1] = position.y;
        out[2] = position.z;
        return out;
    };
    shots.calls.emit_at = [](void* owner, const int32_t* point, int32_t kind, int32_t delay) {
        auto& world = match(owner).world_effects;
        if (!world.manager)
            records::not_implemented("script effect storage");
        effects::render_spawn_world_effect(
            *world.manager, world, {point[0], point[1], point[2]}, kind, delay
        );
    };
    shots.calls.point_inside_unit = [](void* owner, const KingdomsUnit& unit, const int32_t* live) {
        auto& state = match(owner);
        const auto* def = unit_definition(owner, unit);
        if (!def || !def->model)
            records::not_implemented("shot target model");
        const oa_ref32 root = def->model;
        const auto hooks = state.geometry.models.at(root).picker(*def);
        std::array<int32_t, 3> xyz{};
        std::memcpy(xyz.data(), live, sizeof(xyz));
        const auto point = std::bit_cast<KingdomsPoint>(xyz);
        return present::model::render_pick_model_piece(unit, point, hooks);
    };
    shots.calls.release_shot = [](void* owner, KingdomsShot& shot) {
        sim::combat::render_release_focus_object(shot, match(owner).shot_env);
    };
    shots.calls.submit_hit = [](void* owner,
                                KingdomsUnit* attacker,
                                KingdomsUnit& target,
                                int32_t amount,
                                int32_t kind,
                                int32_t heading) {
        sim::combat::net_send_weapon_hit(
            match(owner).announcements,
            attacker,
            target,
            amount,
            static_cast<uint32_t>(kind),
            static_cast<uint32_t>(heading)
        );
    };
    shots.calls.on_spawn = [](void* owner,
                              oa_ref32 behavior,
                              KingdomsShot& shot,
                              KingdomsUnit& unit,
                              KingdomsWeaponSlot& slot) {
        using enum defs::BehaviorKind;
        auto& state = match(owner);
        const auto kind = state.walk_state.spell_kind(behavior);
        if (kind == melee)
            return sim::combat::sim_launch_melee_shot(shot, unit, slot, state.announcements);
        auto& assets = state.types.weapons.at(behavior - 1).assets;
        auto& weapon = state.weapons.at(behavior);
        weapon.explosion_class =
            data::defs_effects::find_explosion(state.explosions, assets.explosion_class.c_str());
        weapon.water_or_lava_class = data::defs_effects::find_explosion(
            state.explosions, assets.water_or_lava_class.c_str()
        );
        if (!assets.weapon_art.empty())
            weapon.weapon_art =
                animation(state, assets.weapon_art.c_str(), assets.weapon_art.c_str());
        if (!assets.shadow_gaf.empty())
            weapon.shadow = shadow_animation(state, assets);
        const auto geometry = [&](const std::string& name) {
            const auto root = state.scripts.hooks.geometry(owner, name);
            if (!root)
                records::not_implemented("projectile geometry");
            return root;
        };
        if (!assets.model.empty())
            weapon.model = geometry(assets.model);
        if (!assets.veteran_model.empty())
            weapon.veteran_model = geometry(assets.veteran_model);
        const auto& calls = state.announcements;
        std::array<sim::combat::LaunchSide, std::extent_v<decltype(KingdomsGame::sides)>> sides{};
        for (size_t i = 0; i < static_cast<size_t>(state.game.side_count); ++i) {
            sides.at(i) = {
                &state.game.sides[i], static_cast<oa_ref32>(i + 1 + offsetof(KingdomsSide, palette))
            };
        }
        const sim::combat::LaunchSite site{calls.calls.pieces(owner, unit), calls.scripts, sides};
        switch (kind) {
        case remote_mind:
        case remote_frozen:
        case earthquake:
        case remote_other:
            bind_wave_pictures(state, assets);
            return sim::combat::sim_launch_remote_shot(
                shot, unit, site, state.shot_env, state.shot_hooks.flight
            );
        case hail:
            return launch_hail(state, assets.hail, shot, unit, slot, site);
        case wandering: {
            const auto phase = [&](const std::string& name, uint8_t mode) -> oa_ref32 {
                if (name.empty())
                    return 0;
                const auto art = animation(state, name.c_str(), name.c_str());
                if (auto* flags = state.animations.repeat_flags(art))
                    set_feature_mode(*flags, mode);
                return art;
            };
            auto& path = assets.wandering;
            path.wander_start_art = phase(assets.wander_start, 0);
            path.wander_loop_art = phase(assets.wander_loop, 1);
            path.wander_end_art = phase(assets.wander_end, 0);
            return sim::combat::sim_launch_ground_shot(
                path, shot, unit, slot, site, state.shot_env, state.shot_hooks.flight
            );
        }
        case ballistic:
            return sim::combat::sim_init_ballistic_velocity(shot, unit, slot, site, state.shot_env);
        case dropped:
            return sim::combat::sim_init_interpolated_shot(shot, unit, slot, site, state.shot_env);
        case fire:
        case bluefire:
        case dieselflame:
            sim::combat::sim_init_timed_shot(
                shot, unit, slot, site, state.shot_env, state.shot_hooks.flight
            );
            return launch_flame(state, shot, assets.flame);
        case lightning:
            // Software spells have no hardware effect name or texture table.
            return sim::combat::sim_bind_named_weapon(
                assets.lightning,
                shot,
                unit,
                slot,
                site,
                state.shot_env,
                state.shot_hooks.flight,
                {},
                nullptr,
                state.shot_hooks.trails
            );
        case line_mind:
        case line_stone:
        case line_frozen:
        case line_other:
        case guided:
            return sim::combat::sim_init_timed_shot(
                shot, unit, slot, site, state.shot_env, state.shot_hooks.flight
            );
        default:
            records::not_implemented("spell launch");
        }
    };
    shots.calls.run_script = [](void* owner,
                                oa_ref32 ref,
                                const char* name,
                                int32_t callback,
                                int32_t now,
                                int32_t count,
                                int32_t a,
                                int32_t b,
                                int32_t c,
                                int32_t d) {
        start_unit_script(
            owner, ref, name, static_cast<oa_ref32>(callback), now, count, a, b, c, d
        );
    };
    shots.calls.after_fire = [](void* owner, KingdomsUnit& unit, int32_t slot) {
        records::net_send_fire(match(owner).session, unit, static_cast<uint8_t>(slot));
    };
    shots.walk = &setup.walk;
    shots.calls.experience_scale = sim::core::walk::unit_strength_scale;
    shots.calls.veteran_level = [](void* owner, const KingdomsUnit& unit) {
        return match(owner).walk_state.level(unit);
    };
    bind_activity(setup);
    bind_waypoints(setup);
    bind_model_effects(setup);
    bind_death(setup);
    bind_saved_units(setup);
    if (setup.room)
        setup.walk.send_state = send_owner_state;
    else if (setup.recorded)
        setup.walk.send_state = [](void*, KingdomsPlayer&) {};
    setup.walk_state.bind(setup.walk);
    sim::combat::bind_weapon_slots<clear_target>(env.calls);
    setup.images.resize(setup.types.units.size());
    auto& scripts = setup.scripts;
    scripts.definitions = catalogue.definitions.first(setup.images.size());
    scripts.images = setup.images;
    scripts.slots = setup.machines;
    scripts.names = setup.names;
    scripts.time_scale = static_cast<int32_t>(setup.display.time_scale);
    scripts.hooks.context = &setup;
    bind_models(setup);
    present::core::PictureFileHooks files{};
    files.context = &setup;
    files.path = [](void* context, const char* directory, const char* stem, const char* extension) {
        auto& state = match(context);
        char path[260]{};
        base::text::build_variant_path(
            path, directory, stem, extension, state.scripts.variant, [&](const char* candidate) {
                return state.scripts.hooks.exists(context, candidate);
            }
        );
        return std::string(path);
    };
    present::core::render_read_renderinfo(*setup.catalogue.files, setup.texture_key, files);
    bind_feature_assets(setup);
    scripts.hooks.unlock = [](void* owner) { defs::discard_unit_snapshot(match(owner).snapshot); };
    scripts.hooks.object_name = [](void* owner, const KingdomsUnitDef& def) -> std::string_view {
        return match(owner).types.units[def.id].assets.object_name;
    };
    scripts.hooks.read = [](void* owner, const char* path) -> std::span<const uint8_t> {
        auto& state = match(owner);
        state.script_file = state.catalogue.files->read_if_present(path);
        if (!state.script_file)
            return {};
        return state.script_file->bytes;
    };
    scripts.hooks.model_object = [](void* owner, oa_ref32 link) -> KingdomsModelObject& {
        return script_model(owner, link).object;
    };
    scripts.hooks.host = [](void* owner, KingdomsUnit& unit) -> sim::script::UnitScriptHost {
        auto& hosts = match(owner).hosts;
        if (unit.slot_index >= hosts.size())
            records::not_implemented("script host slot");
        auto& sound = match(owner).script_sounds[unit.slot_index];
        sound = {&match(owner), &unit};
        sim::script::HostServices services{owner, script_model, script_values};
        services.emit = script_effect;
        services.explode = [](void* context, KingdomsUnit& source, uint32_t piece, int32_t flags) {
            auto& state = match(context);
            sim::combat::SpreadSource origin{};
            origin.piece = match_unit_ref(state, source);
            sim::combat::cob_emit_piece_burst(
                origin, piece, static_cast<uint32_t>(flags), state.shot_env
            );
        };
        services.commands.context = &sound;
        services.commands.play_sound = play_unit_script_sound;
        auto& host = hosts[unit.slot_index].emplace(unit, services);
        return {host, host.hooks()};
    };
    env.calls.release_script = [](void* owner, KingdomsUnit& unit, int32_t) {
        auto& state = match(owner);
        const auto index = unit.slot_index;
        if (index >= state.machines.size())
            records::not_implemented("script release slot");
        auto& slot = state.machines[index];
        slot.owner.reset();
        slot.object = 0;
        state.hosts[index].reset();
    };
    env.calls.bind_script = [](void* owner, KingdomsUnit& unit) {
        sim::script::sim_bind_unit_script(match(owner).scripts, unit);
    };
    return true;
}

/// Reports remaining dependencies separately from the first failed operation.
std::string pending_start(const Setup& setup) {
    std::string result;
    for (const auto name : tick::not_implemented_routines()) {
        result += ' ';
        result += name;
    }
    if (!setup.status.hooks.mark_units)
        result += " net_mark_units_to_draw";
    if (!setup.radar_images.ready())
        result += " radar_renderer";
    if (!setup.load.grid_hooks.fill_build_picture)
        result += " open_seat_picture";
    if (!setup.sight.make_object || !setup.sight.arm_object || !setup.sight.finish_object)
        result += " sight_refresh";
    if (setup.script.kind != scenario::MapScriptKind::plain && !setup.walk_state.events)
        result += " scripted_map_unit_events";
    if (!setup.scripts.hooks.geometry)
        result += " load_unit_geometry";
    if (!setup.scripts.hooks.build_object)
        result += " render_build_unit_object_state";
    if (!setup.scripts.hooks.host)
        result += " unit_script_host";
    if (!setup.shot_env.calls.run_script)
        result += " SetMaxReloadTime";
    if (!setup.load.script_hooks.owner.set_view)
        result += " set_view";
    return result;
}

/// Offline frames still run the unit walk, effects and the visible-list pass.
std::string pending_tick(const Setup& state, tick::ReplayOutput output) {
    const auto& hooks = state.hooks;
    std::string result;
    const auto& walk = state.walk;
    if (!walk.record_at || !walk.start_wind_change || !walk.key_held || !walk.world.activity.send ||
        !walk.world.orders || !walk.world.flyers)
        result += " unit_walk";
    if (!walk.step_weapons)
        result += " step_weapons";
    if (!walk.step_emitter)
        result += " step_unit_emitter";
    if (!walk.world.motion.navigator_step || !walk.world.motion.navigator_query)
        result += " navigator";
    if (!hooks.destroy_fixed)
        result += " expire_effect_nodes";
    if (!hooks.tick_map_features)
        result += " tick_map_features";
    if (!hooks.prune_effects)
        result += " prune_effects";
    if (!hooks.step_smoke)
        result += " step_smoke";
    if (!hooks.list_units)
        result += " list_playfield_units";
    if (output == tick::ReplayOutput::simulation && state.game.movie_index <= 0)
        return result;
    const auto& frame = state.battle.hooks;
    ui::hud::HudSize native{};
    ui::hud::reset_hud_size(native);
    const bool fillers = state.window_width > static_cast<int32_t>(native.width) ||
                         state.window_height > static_cast<int32_t>(native.height);
    if (!hooks.refresh_desktop || !frame.feature || !frame.model || !frame.visible ||
        !state.world_effects.manager || !frame.effects || !state.battle.sight.effects ||
        !frame.input || !frame.key || !frame.ghost || !state.terrain_hooks.shroud_device.draw ||
        (fillers && (!frame.panel || !state.panel_layout || !state.game.fx_black_texture)))
        result += " refresh_ingame_desktop";
    if (!state.scene.draw)
        result += " ui_hud_draw_overlay_scene";
    return result;
}

/// The simulation owns the open bit. Placement follows it on a fresh skirmish.
std::string ui_start_match_loading(Setup& setup, std::ostream& out) {
    auto& game = setup.game;
    video::CampaignMovieHooks movies{};
    movies.context = &setup;
    movies.mode = [](void* owner, oa_ref32) -> int32_t {
        return mission::campaign_kind(&match(owner).selected.header);
    };
    movies.side = [](void* owner, oa_ref32) {
        const auto& state = match(owner);
        const auto side = state.selected.seats[0].side;
        if (side < 0 || side >= state.game.side_count)
            records::not_implemented("campaign movie side");
        return static_cast<uint8_t>(side);
    };
    movies.slot = [](void* owner, oa_ref32, int32_t slot) {
        return scenario::mission_units::sim_mission_string(match(owner).selected, slot);
    };
    movies.play = [](void* owner, const char* path) -> int32_t {
        *match(owner).report << "Movie not played: " << path << '\n';
        return OA_KINGDOMS_MOVIE_NOT_PLAYED;
    };
    constexpr int32_t loading_phase = 1;
    video::video_play_named_movie(game, loading_phase, movies);
    music::music_stop_stream(setup.player, {});
    music::music_shuffle_numbers(setup.player, nullptr, setup.runtime_seed);
    begin_load(game, setup.info, setup.roster, display_clock(setup));
    if (setup.chapter)
        out << "Loading: " << setup.chapter->player << ", " << setup.rules.unit_modulus
            << " units per seat\n";
    else {
        out << "Loading: ";
        for (const auto& player : game.players)
            if (player.occupied)
                out << (player.index ? " / " : "") << player.name;
        out << ", acknowledgements ";
        for (const auto& player : game.players)
            if (player.occupied)
                out << (player.index ? "," : "") << game.loaded_ack[player.index];
        out << ", gate " << +game.loaded_gate << '\n';
    }
    // The stamp is still clear. A display that has already run sends 0% on
    // this pass, before the load writes a percentage.
    if (setup.room)
        setup.hooks.sleep(setup.hooks.context, 0);
    if (!setup.load_failure.empty())
        return std::string(setup.load_failure);
    tick::sim_time_match_load(game, setup.clock, 0, setup.start, setup.hooks);
    if (setup.room && !setup.room->close_load_screen() && setup.load_failure.empty())
        setup.load_failure = "CREATOR_WENT_AWAY";
    if (game.plot_load_percent == 100)
        out << "Terrain loaded: " << setup.terrain.tile_set.count << " sections, "
            << setup.terrain.plots.size() << " plots, " << setup.terrain.sight_words.size()
            << " sight words.\n";
    if (setup.ground.set.ramp && setup.ground.set.gray)
        out << "Terrain file: " << setup.selected.strings[1] << ", " << setup.terrain.texels.size()
            << " graphic cells, " << setup.selected.kingdom << " palette, "
            << setup.ground.tables.gray.size() << " grey entries.\n";
    const auto& flames = setup.spray.flames;
    out << "Mission load: " << +game.load_percent << "%, " << setup.textures.archives.size()
        << " texture archives, " << setup.feature_file_count << " feature files, "
        << setup.smoke.cap << " smoke slots, " << setup.splash.list.cap
        << " splash slots, damage flames " << flames.small.count << '/' << flames.medium.count
        << '/' << flames.large.count << ", " << setup.explosions.count
        << " explosion classes, gate " << +game.loaded_gate << ".\n";
    if (!setup.load_failure.empty()) {
        out << "Stopped at " << setup.load_failure << ".\n";
        auto pending = pending_start(setup);
        if (pending.empty())
            pending = " " + std::string(setup.load_failure);
        return pending;
    }
    if (!(game.loaded_gate & tick::loaded_gate_open_bit))
        return " loaded_gate";
    music::music_stop_stream(setup.player, {});
    if (game.music_track[0][0]) {
        music::music_shuffle_track_list(setup.player, game, setup.runtime_seed);
    } else {
        if (game.periodic_seat >= OA_KINGDOMS_PLAYER_COUNT)
            return " music_seat";
        const auto side = player_info(&setup, game.players[game.periodic_seat].player_info)->side;
        if (side >= game.side_count)
            return " side_music";
        const auto* tracks = reinterpret_cast<const uint8_t*>(game.sides[side].musictracks);
        music::music_shuffle_numbers(setup.player, tracks, setup.runtime_seed);
    }
    const auto pending = pending_start(setup);
    if (!pending.empty())
        return pending;
    setup.impact_seed = setup.runtime_seed;
    if (setup.resume_loaded)
        setup.script.holder.loaded = 1;
    setup.sound_device->battle(setup.player);
    constexpr int32_t ready_phase = 2;
    video::video_play_named_movie(game, ready_phase, movies);
    sim::core::session::PhaseHooks phase{};
    phase.context = &setup;
    phase.session_kind = [](void* owner, oa_ref32) {
        return static_cast<uint32_t>(mission::campaign_kind(&match(owner).selected.header));
    };
    phase.alliance_rebuild = [](void* owner, uint32_t*) {
        auto& state = match(owner);
        sim::core::remote::sim_rebuild_alliance_rows(state.game, state.load.allies);
    };
    phase.set_phase = [](void* owner, int32_t value) {
        video::video_play_named_movie(match(owner).game, value, {});
    };
    sim::core::session::sim_set_match_phase_3(game, phase);
    out << "Match phase: " << game.match_phase << '\n';
    const auto& script = setup.load.script_hooks.owner;
    switch (setup.script.kind) {
    case scenario::MapScriptKind::plain:
        map_script::place_match_starts(
            setup.script.holder, game, setup.rules, setup.clock.generator, script
        );
        break;
    case scenario::MapScriptKind::cob:
        map_script::sim_script_map_start(setup.script.holder, game, script);
        if (!setup.load_failure.empty())
            return " " + std::string(setup.load_failure);
        break;
    default:
        return " scenario_map_start";
    }
    return {};
}

/// Hashes setup fields in little-endian order, independent of host addresses.
void word(sha::Hasher& hash, uint32_t value) {
    uint8_t bytes[sizeof(value)];
    oa::base::bytes::store_le32(bytes, value);
    sha::update(hash, bytes);
}

/// Hashes the actual slot assignments, including the spare and unused seats.
void hash_pool(sha::Hasher& hash, const Setup& setup) {
    for (const auto& seat : setup.game.players) {
        word(hash, seat.index);
        word(hash, seat.occupied);
        word(hash, seat.status);
        word(hash, seat.units_begin);
        word(hash, seat.units_end);
    }
    for (const auto& slot :
         std::span(setup.slots).first(static_cast<size_t>(setup.env.unit_count))) {
        word(hash, slot.slot_index);
        word(hash, slot.seat);
        word(hash, slot.seat_byte);
        word(hash, slot.flags);
    }
}

} // namespace

void retain_ground_section(void* owner, KingdomsTerrainTile& tile) {
    auto& active = match(owner);
    if (!active.ground_on_demand || tile.texture != 0)
        return;
    if (!active.software || !active.indexed_ground)
        records::not_implemented("ground section");
    constexpr auto unit = present::terrain_cache::graphic_units_per_section;
    if (active.ground_unit_budget < unit)
        records::not_implemented("ground cache");
    while (active.ground_units_live + unit > active.ground_unit_budget) {
        uint32_t oldest = UINT32_MAX;
        std::size_t which = active.sections.size();
        for (std::size_t i = 0; i < active.sections.size(); ++i) {
            if (active.sections[i].texture == 0)
                continue;
            // A handle pinned for this desktop pass is already in the draw, or
            // about to be copied into it. Releasing it would leave that pass blank.
            if (active.ground_pin != 0 && active.section_used[i] >= active.ground_pin)
                continue;
            if (active.section_used[i] < oldest) {
                oldest = active.section_used[i];
                which = i;
            }
        }
        if (which == active.sections.size())
            return;
        active.software->backend.release_surface(active.sections[which].texture);
        active.sections[which].texture = 0;
        active.section_used[which] = 0;
        active.ground_units_live -= unit;
        ++active.ground_evictions;
    }
    const auto handle = present::terrain::upload_ground_section(
        *active.catalogue.files,
        tile.texture_name,
        *active.indexed_ground,
        tile.section_row,
        tile.section_column,
        active.ground_sheets,
        active.held_sheet,
        active.terrain_hooks.pictures,
        active.radar_images.setup().draw,
        ground_texture_hooks(active),
        active.terrain.tile_set.palette
    );
    if (!handle)
        records::not_implemented("ground section");
    tile.texture = handle;
    ++active.ground_uploads;
    const auto index = static_cast<std::size_t>(&tile - active.sections.data());
    if (index >= active.section_used.size())
        records::not_implemented("ground section");
    active.section_used[index] = active.section_clock++;
    active.ground_units_live += unit;
}

namespace {

/// Same window map_draw_terrain walks: one extra cell past the view edge.
int32_t ground_cell(int32_t value) noexcept {
    constexpr int32_t mask = 31;
    constexpr int32_t shift = 5;
    return (value + (value >> 31 & mask)) >> shift;
}

int32_t ground_view_pixels(float value) noexcept {
    int32_t bits = 0;
    std::memcpy(&bits, &value, sizeof bits);
    return bits;
}

} // namespace

void retain_visible_ground(void* owner) {
    if (!owner)
        return;
    auto& active = match(owner);
    if (!active.ground_on_demand)
        return;
    if (active.ground_pin == 0)
        active.ground_pin = active.section_clock;
    const auto& game = active.game;
    const int32_t column0 = ground_cell(game.view_x);
    const int32_t column1 = ground_cell(ground_view_pixels(game.map_x) - 1 + game.view_x);
    const int32_t row0 = ground_cell(game.view_y);
    const int32_t row1 = ground_cell(ground_view_pixels(game.map_y) - 1 + game.view_y);
    constexpr int32_t row_half = 2;
    constexpr int32_t past_last = 1;
    for (int32_t row = row0; row < row1 + past_last; ++row) {
        const int32_t base = game.map_tiles_x * row / row_half + column0;
        for (int32_t column = column0; column < column1 + past_last; ++column) {
            const int32_t index = base + (column - column0);
            if (index < 0 || static_cast<std::size_t>(index) >= active.terrain.texels.size())
                records::not_implemented("texel");
            const auto tile = active.terrain.texels[static_cast<std::size_t>(index)].tile;
            if (static_cast<std::size_t>(tile) >= active.sections.size())
                records::not_implemented("tile");
            retain_ground_section(owner, active.sections[tile]);
        }
    }
}

uint8_t skirmish_map_sweep(const sim::scenario::ActiveMapScript& script) noexcept {
    if (script.kind != scenario::MapScriptKind::plain &&
        script.kind != scenario::MapScriptKind::cob)
        records::not_implemented("scenario map defeat");
    return 0;
}

bool tick_skirmish_map(
    const sim::scenario::ActiveMapScript& script, oa::sim::script_vm::Vm* machine
) {
    if (script.kind == scenario::MapScriptKind::plain)
        return true;
    return script.kind == scenario::MapScriptKind::cob && machine && machine->tick(1).ok();
}

void reset_skirmish_interface(ui::frontend::messages::InterfaceSettings& options) noexcept {
    options.chat_level = 1;
    options.use_left_click = 1;
    options.use_default_alt = 1;
    options.display_clock = 0;
    options.text_scroll_time = 10;
    options.max_text_lines = 10;
    options.scroll_speed = 32;
    options.game_speed = platform::default_game_speed;
}

SkirmishMatch::SkirmishMatch() : rules(settings) {
}

bool SkirmishMatch::load_sides(const AssetStore& store) {
    auto sides = std::make_unique<data::defs_sides::SideTable>();
    if (!read_table(store, "gamedata/sidedata.tdf", *sides, data::defs_sides::load_text))
        return false;
    data::defs_sides::store(&game, sides.get());
    return true;
}

void SkirmishMatch::open_seats(int32_t local, int32_t opponent) {
    rules.side = local;
    rules.enemy_side = opponent;
    mission.header.kind = skirmish_kind;
    game.mission = 1;
    game.finish_clock = -1;
    for (KingdomsPlayer& player : game.players)
        player.index = OA_KINGDOMS_PLAYER_COUNT;
    for (uint8_t index = 0; index < occupied_seats; ++index) {
        auto& player = game.players[index];
        player.occupied = 1;
        player.index = index;
        player.status = index == 0 ? tick::seat_mode_local : tick::seat_mode_remote;
        player.player_info = index + 1u;
        auto& details = info[index];
        details.side = static_cast<uint8_t>(index == 0 ? local : opponent);
        details.colour = index;
    }
}

void SkirmishMatch::resume(const AssetStore& store, const SkirmishFinish& match) {
    if (!load_sides(store))
        throw std::runtime_error("Could not read the side definitions.");
    auto installed_side = [&](const std::string& prefix) {
        for (int32_t i = 0; i < game.side_count; ++i)
            if (same_name(game.sides[i].nameprefix, prefix))
                return i;
        throw std::runtime_error("Unknown skirmish side " + prefix + ".");
    };
    const auto side = installed_side(match.side);
    if (game.side_count < 2)
        throw std::runtime_error("The skirmish needs two installed sides.");
    open_seats(
        side, match.players ? installed_side((*match.players)[1].side) : (side == 0 ? 1 : 0)
    );
    game.sim_tick = match.tick;
    game.players[0].unit_limit = match.local_units;
    game.players[1].unit_limit = match.enemy_units;
    if (!match.players)
        return;
    if (installed_side(match.players->front().side) != side)
        throw std::runtime_error("The local player's side differs from the skirmish side.");
    for (size_t i = 0; i < match.players->size(); ++i) {
        auto& seat = game.players[i];
        const auto& row = (*match.players)[i];
        if (row.name.size() >= sizeof seat.name || row.colour >= OA_KINGDOMS_PLAYER_COUNT)
            throw std::runtime_error("Invalid skirmish name or colour.");
        std::memcpy(seat.name, row.name.c_str(), row.name.size() + 1);
        info[i].colour = row.colour;
        seat.units_built = row.built;
        seat.losses = static_cast<uint16_t>(row.losses);
        seat.kills = static_cast<uint16_t>(row.kills);
        seat.score = static_cast<uint32_t>(row.score);
        seat.pos_tick = static_cast<int32_t>(row.ticks);
    }
}

const KingdomsMatchSettings& skirmish_settings() noexcept {
    return settings;
}

static uint32_t live_type_slot(
    const KingdomsPlayer& seat, std::span<const KingdomsUnit> slots, uint32_t type
) noexcept {
    if (!seat.occupied || !type || !seat.units_begin || seat.units_begin > seat.units_end ||
        seat.units_end >= slots.size())
        return 0;
    for (size_t i = seat.units_begin; i <= seat.units_end; ++i) {
        const auto& unit = slots[i];
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) && unit.slot_index == i &&
            unit.seat_byte == seat.index && unit.type_index == type && unit.health > 0)
            return unit.slot_index;
    }
    return 0;
}

bool has_live_commander(
    const KingdomsPlayer& seat, std::span<const KingdomsUnit> slots, uint32_t type
) noexcept {
    return live_type_slot(seat, slots, type) != 0;
}

constexpr uint8_t attack_mode = 3;

constexpr uint8_t unload_mode = 5;

/// Chooses a movement, construction or attack script and submits it to the live command queue.
static bool issue_ground_order(
    Setup& state,
    uint32_t slot,
    sim::orders::OrderPoint destination,
    std::ostream& out,
    const std::string& build = {},
    const char* unit_order = nullptr,
    uint8_t command = sim::orders::k_move_command,
    KingdomsUnit* target = nullptr
) {
    namespace orders = sim::orders;
    constexpr int32_t world_pixel = 1 << 16;
    if (destination.x < 0 || destination.z < 0 ||
        destination.x / world_pixel >= state.game.map_pixels_x ||
        destination.z / world_pixel >= state.game.map_pixels_y)
        return false;
    if (slot == 0 || slot >= state.slots.size())
        return false;
    auto& unit = state.slots[slot];
    constexpr uint32_t selectable = 0x20u;
    if (unit.seat_byte != state.game.local_seat || unit.slot_index != slot || unit.health <= 0 ||
        !(unit.flags & OA_KINGDOMS_UNIT_ALIVE) || (unit.flags & orders::k_order_held) ||
        (state.chapter && !(unit.flags & selectable)))
        return false;
    if (unit_order) {
        const auto kind = state.labels.find(unit_order);
        if (!kind || unit.build_remaining != 0)
            return false;
        orders::order_issue_built(
            kind, 0, unit, nullptr, nullptr, 0, 0, 0, 0, nullptr, nullptr, state.order_queue
        );
        out << unit_order << " slot " << unit.slot_index << '\n';
        if (state.ordered_unit == &unit)
            state.ordered_unit = nullptr;
        return true;
    }
    const auto height = sim::map::map_ground_height(state.game, state.env.plots, destination);
    if (height < 0)
        return false;
    destination.y = height * world_pixel;
    uint16_t product = 0;
    if (!build.empty()) {
        product = mission_type(&state, build.c_str());
        const auto* def = unit_definition(&state, unit);
        if (!product || !def ||
            !orders::build_list_has_type(*def, build_ids(&state, *def), product))
            return false;
        if (!unit.motion) {
            const auto factory = state.labels.find("BuildingBuild");
            if (!factory || unit.build_remaining != 0)
                return false;
            orders::sim_adjust_piece_count(unit, factory, product, 1, state.pieces);
            out << "BUILD " << build << " slot " << unit.slot_index << " BuildingBuild\n";
            return true;
        }
    }
    constexpr int32_t mobile_build = 14;
    const uint8_t kind = choose_match_script(
        &state, product ? mobile_build : command, unit, target, target ? nullptr : &destination, 0
    );
    if (!kind)
        return false;
    const int32_t position[] = {destination.x, destination.y, destination.z};
    orders::order_issue_built(
        kind,
        0,
        unit,
        target,
        target ? nullptr : position,
        product,
        product ? 1 : 0,
        0,
        0,
        nullptr,
        nullptr,
        state.order_queue
    );
    state.ordered_unit = !product && command == orders::k_move_command ? &unit : nullptr;
    state.arrived.reset();
    if (product)
        out << "BUILD " << build;
    else if (command == attack_mode)
        out << "ATTACK";
    else if (command == unload_mode)
        out << "UNLOAD";
    else
        out << "MOVE";
    out << " slot " << unit.slot_index << " " << state.labels.labels.at(kind).name;
    if (target)
        out << " target slot " << target->slot_index << '\n';
    else
        out << " target XYZ " << position[0] << ',' << position[1] << ',' << position[2] << '\n';
    return true;
}

/// Uses the first local unit named by a movement objective. Skirmish moves
/// its commander a short distance toward the middle of the map instead.
static bool issue_replay_move(Setup& state, uint32_t slot, std::ostream& out) {
    namespace orders = sim::orders;
    constexpr int32_t world_pixel = 1 << 16;
    orders::OrderPoint destination{};
    if (state.chapter) {
        const auto& seat = state.game.players[state.game.local_seat];
        const auto& goals_list = state.objectives;
        for (int32_t i = 0; i < goals_list.victory_count; ++i) {
            const auto& goal = goals_list.victory[static_cast<size_t>(i)];
            if (goal.kind != goals::Kind::move_unit_to_radius)
                continue;
            slot = live_type_slot(seat, state.slots, mission_type(&state, goal.type_name));
            if (slot) {
                destination = goal.point;
                break;
            }
        }
    } else {
        if (!slot)
            return false;
        const auto& commander = state.slots.at(slot);
        const int32_t offset =
            (commander.pos_x / world_pixel < state.game.map_pixels_x / 2 ? 64 : -64) * world_pixel;
        const int64_t x = static_cast<int64_t>(commander.pos_x) + offset;
        if (x < 0 || x > std::numeric_limits<int32_t>::max())
            return false;
        destination = {static_cast<int32_t>(x), commander.pos_y, commander.pos_z};
    }
    return issue_ground_order(state, slot, destination, out);
}

/// Processor time this process has used, in microseconds. Empty when the host
/// cannot say, so a missing counter is not stored as zero.
static std::optional<uint64_t> process_cpu_microseconds() {
#if defined(_WIN32)
    FILETIME created{}, exited{}, kernel{}, user{};
    if (!GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user))
        return std::nullopt;
    const auto ticks = [](FILETIME value) {
        return (static_cast<uint64_t>(value.dwHighDateTime) << 32) |
               static_cast<uint64_t>(value.dwLowDateTime);
    };
    return (ticks(kernel) + ticks(user)) / 10;
#else
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) != 0)
        return std::nullopt;
    const auto microseconds = [](const timeval& time) {
        return static_cast<uint64_t>(time.tv_sec) * 1000000ull +
               static_cast<uint64_t>(time.tv_usec);
    };
    return microseconds(usage.ru_utime) + microseconds(usage.ru_stime);
#endif
}

/// The tick at which --give-orders sends each monarch of a network match
/// against another player's monarch, after its opening move.
constexpr uint32_t network_attack_tick = 60;

/// Orders the local monarch of a network match to attack the monarch of the
/// next player in the room's id order, the first player after the last.
/// Every machine chooses alike, so each player's monarch goes after another's.
static bool issue_network_attack(Setup& state, uint32_t slot, std::ostream& out) {
    const auto& game = state.game;
    const auto& own = game.players[game.local_seat];
    const KingdomsPlayer* next = nullptr;
    const KingdomsPlayer* lowest = nullptr;
    for (const auto& seat : game.players) {
        if (!seat.occupied || &seat == &own || seat.index >= OA_KINGDOMS_PLAYER_COUNT)
            continue;
        if (!lowest || seat.directplay_id < lowest->directplay_id)
            lowest = &seat;
        if (seat.directplay_id > own.directplay_id &&
            (!next || seat.directplay_id < next->directplay_id))
            next = &seat;
    }
    if (!next)
        next = lowest;
    if (!next || !next->units_begin || next->units_begin > next->units_end ||
        next->units_end >= state.slots.size())
        return false;
    const auto& script = state.load.script_hooks.owner;
    const auto* info = script.player_info(script.context, *next);
    if (!info || info->side >= game.side_count)
        return false;
    const auto type = script.type_id(script.context, game.sides[info->side].commander);
    // A remote unit's health comes from its owner's state stream, so only
    // the unit's presence is checked here.
    for (uint32_t i = next->units_begin; i <= next->units_end; ++i) {
        auto& target = state.slots[i];
        if ((target.flags & OA_KINGDOMS_UNIT_ALIVE) && !(target.flags & OA_KINGDOMS_UNIT_DYING) &&
            target.slot_index == i && target.seat_byte == next->index && target.type_index == type)
            return issue_ground_order(
                state,
                slot,
                {target.pos_x, target.pos_y, target.pos_z},
                out,
                {},
                nullptr,
                attack_mode,
                &target
            );
    }
    return false;
}

/// What the report says of a network player before the starts are assigned.
struct NetworkSeat {
    uint8_t index{};
    std::string side;
    std::string definition;
    uint16_t type{};
    uint32_t max_health{};
};

/// Reports where each network player starts: the start the host assigned
/// to that player, which every machine received while the match loaded.
/// The map's starts are in the marker table, one for each start number.
static std::string
report_network_starts(Setup& setup, std::span<const NetworkSeat> seats, std::ostream& out) {
    constexpr int32_t fixed_scale = 65536;
    for (const auto& row : seats) {
        const auto& player = setup.game.players[row.index];
        const int32_t number = player.roster_flag;
        sim::map::CellPoint point{};
        if (!scenario::sim_marker_point(setup.markers, point, number))
            return "Missing or invalid StartPos" + std::to_string(number + 1) + ".";
        out << "Seat " << +player.index << " ("
            << (player.status == tick::seat_mode_local ? "local" : "remote") << ", " << row.side
            << "), slots " << player.units_begin << '-' << player.units_end << ": StartPos"
            << number + 1 << " " << point.x / fixed_scale / scale << ','
            << point.z / fixed_scale / scale << " cells, raw XZ " << point.x << ',' << point.z
            << ", definition " << row.definition << " #" << row.type << ", max health "
            << row.max_health << '\n';
    }
    return {};
}

/// Digests of the software frame after the pumps that first pass two ticks.
void note_castle_picture(Setup& state) {
    if (!state.castle_check || !state.software)
        return;
    constexpr uint32_t marks[] = {80, 360};
    const auto& frame = state.software->frame;
    if (frame.pixel_count() <= 0 || frame.pixels() == nullptr)
        return;
    const auto bytes = std::span<const uint8_t>(
        reinterpret_cast<const uint8_t*>(frame.pixels()),
        static_cast<std::size_t>(frame.pixel_count()) * sizeof(uint16_t)
    );
    for (std::size_t i = 0; i < 2; ++i) {
        if (state.castle_picture_tick[i] != 0 || state.sampled < marks[i])
            continue;
        sha::Hasher hash;
        sha::update(hash, bytes);
        state.castle_picture_hex[i] = sha::to_hex(sha::finish(hash));
        state.castle_picture_tick[i] = static_cast<uint32_t>(state.sampled);
    }
}

/// The local result is latched by the match, even if more input is scheduled.
static std::size_t advance_match(Setup& state, std::size_t count, tick::ReplayOutput output) {
    const tick::TickRecords records{&state.env, &state.walk, &state.queue, &state.sight};
    auto& game = state.game;
    std::size_t done = 0;
    while (done < count && state.load_failure.empty() && game.finish_clock < 0) {
        // One startup frame is two steps. The sight pass runs after the frame.
        const auto room = count - done;
        const auto batch = room < 2 ? room : static_cast<std::size_t>(2);
        const auto uploads = state.ground_uploads;
        const bool time_frame = state.castle_check && output == tick::ReplayOutput::desktop;
        const auto began_cpu = time_frame ? process_cpu_microseconds() : std::nullopt;
        const auto began_wall = std::chrono::steady_clock::now();
        const auto ran = tick::pump_match_ticks(
            game,
            state.clock,
            state.speed,
            records,
            state.hooks,
            batch,
            output,
            state.room || state.recorded ? tick::ReplaySession::network
                                         : tick::ReplaySession::local,
            {.quiet = static_cast<uint8_t>(!state.presenting)}
        );
        if (ran == 0)
            break;
        if (time_frame) {
            // This pump simulated its ticks and drew the software battle view.
            // The sample is this process's own processor time, so another job on
            // the machine does not add to it. frame_microseconds is a frame whose
            // terrain is already cached, so a pump that uploaded sections is the
            // cold view, not that sample. When the processor time cannot be read,
            // the wall time is kept: a missing counter must not record zero and
            // pass the ceiling.
            const auto ended_cpu = process_cpu_microseconds();
            uint64_t us = 0;
            if (began_cpu && ended_cpu && *ended_cpu >= *began_cpu) {
                us = *ended_cpu - *began_cpu;
            } else {
                const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::steady_clock::now() - began_wall
                );
                us = static_cast<uint64_t>(elapsed.count());
            }
            if (state.ground_uploads == uploads) {
                ++state.cached_pumps;
                if (us > state.slowest_tick_us)
                    state.slowest_tick_us = us;
            } else if (us > state.slowest_cold_us) {
                state.slowest_cold_us = us;
            }
            note_castle_picture(state);
        }
        done += ran;
        if (state.brain_match) {
            brain_match_note(state.brain_match.get(), game.sim_tick);
            if (brain_match_ended(state.brain_match.get()))
                break;
        }
    }
    return done;
}

/// The match keeps pointers into its own records. Move ownership, never the records.
/// The report must outlive shutdown, which can also raise mission events.
struct LiveBattle {
    std::optional<data::persist::SavedGame> resume{};
    bool external_saves{};
    bool use_left_click{};
    PicturePace* pace{};        ///< the window's pace, absent without one
    GroundPicture* ground{};    ///< shell choice, including changes accepted during play
    oa::app::GroundPath path{}; ///< path used for the previous frame
    uint32_t display_frames{};
    std::ostringstream report{};
    formats::tnt::KingdomsMap terrain{};
    std::unique_ptr<Setup> state{};
};

bool arm_campaign_result(LiveBattle& battle, bool won) {
    if (!battle.state)
        return false;
    auto& setup = *battle.state;
    auto& game = setup.game;
    if (won)
        game.link_flags = static_cast<uint16_t>(game.link_flags | OA_KINGDOMS_LINK_CLEARED);
    else
        game.link_flags = static_cast<uint16_t>(
            game.link_flags & static_cast<uint16_t>(~OA_KINGDOMS_LINK_CLEARED)
        );
    game.finish_clock = 0;
    if (!setup.battle_controls)
        setup.battle_controls = std::move(setup.panel_layout);
    return setup.battle_controls != nullptr;
}

MatchFinish take_battle_finish(LiveBattle& battle) {
    auto& state = *battle.state;
    auto& game = state.game;
    const std::string_view path = state.selected.strings[1];
    const auto name = path.substr(path.find_last_of("/\\") + 1);
    return {
        game,
        state.selected,
        state.rules,
        &state,
        [](void* context, oa_ref32 ref) -> const KingdomsPlayerInfo& {
            return *player_info(context, ref);
        },
        std::move(state.battle_controls),
        state.software->frame,
        std::string(name.substr(0, name.rfind('.'))),
        (game.link_flags & OA_KINGDOMS_LINK_CLEARED) != 0
    };
}

bool battle_menu_open(const LiveBattle& battle) {
    return battle.state->pause_menu != nullptr;
}

bool resume_file_readable(const char* path) {
    auto bank = data::persist::save_open_kingdoms_saved_game(
        path, oa::data::save_bank::stdio_file_source()
    );
    if (!bank)
        return false;
    return !save_carries_resume(*bank);
}

std::optional<ChapterLocation> prepare_chapter_resume(
    LiveBattle& battle, const Campaign& story, const AssetStore& store, const char* path
) {
    if (!resume_file_readable(path))
        return std::nullopt;
    auto bank = data::persist::save_open_kingdoms_saved_game(
        path, oa::data::save_bank::stdio_file_source()
    );
    if (!bank || !bank_open_account(bank.get(), "Summary") ||
        bank_get_int(bank.get(), "Gametype", 0) != 1 ||
        bank_has_field(bank.get(), "BetweenMissions"))
        return std::nullopt;
    const auto chapter = story.find_chapter(
        store, bank_get_text(bank.get(), "Campaign", ""), bank_get_text(bank.get(), "Mission", "")
    );
    if (!chapter || !bank_open_account(bank.get(), "Players") ||
        !bank_open_account(bank.get(), "Units") ||
        bank_get_int(bank.get(), "Number of Units", 0) <= 0)
        return std::nullopt;
    battle.resume.emplace(std::move(bank));
    return chapter;
}

bool write_battle_save(Setup& state, const char* path) {
    if (state.room || state.game.match_phase != 3)
        return false;
    const auto scores = chapter_scores(state);
    std::vector<sim::features::SavedFeatureName> names(state.feature_objects.definitions.size());
    std::vector<uint8_t> packed(state.feature_objects.plots.size() / 2);
    SessionSave save{
        .mission = state.selected,
        .settings = state.rules,
        .terrain = state.feature_objects,
        .names = names,
        .packed_plots = packed,
        .sight = saved_sight(state),
        .units = state.slots,
        .unit_hooks = state.saved_units,
        .scores = scores,
        .end = state.end,
        .conditions = state.end_hooks,
        .script = state.script,
        .script_hooks = state.load.script_hooks.owner,
        .radar = state.battle_map,
        .unit_balance = state.rules.crusades_balance != 0,
        .context = &state,
        .text =
            [](void*, oa_ref32 ref) {
                if (!ref || ref > std::size(build_labels))
                    records::not_implemented("saved build label");
                return build_labels[ref - 1].data();
            },
        .capture =
            [](void* owner, ui::hud::Radar& radar, uint32_t& width, uint32_t& height) {
                auto& active = match(owner);
                return ui::hud::render_load_effect_palette(
                    active.game,
                    radar,
                    radar_layout(active),
                    active.radar_images.setup().display,
                    active.ground.ramp,
                    active.effect_colours.ramp,
                    width,
                    height
                );
            },
        .mutator_loadout = state.mutator_loadout.c_str(),
        .mod = state.saved_mod ? &*state.saved_mod : nullptr,
    };
    return sim_write_scenario_summary(
        save, path, "No Description", 0, oa::data::save_bank::stdio_file_sink()
    );
}

bool save_chapter(LiveBattle& battle, const char* path) {
    auto& state = *battle.state;
    if (!state.chapter || !state.pause_menu)
        return false;
    return write_battle_save(state, path);
}

bool save_match(LiveBattle& battle, const char* path) {
    if (!battle.state)
        return false;
    return write_battle_save(*battle.state, path);
}

namespace {

/// The unit's first weapon, copied out of the packed definition.
std::optional<oa::kingdoms::KingdomsWeapon>
first_weapon(const LiveBattle& battle, const char* unitname) {
    if (battle.state == nullptr || unitname == nullptr)
        return std::nullopt;
    const data::defs_units::LoadedUnit* unit =
        data::defs_units::find_by_unitname(&battle.state->types, unitname);
    if (unit == nullptr)
        return std::nullopt;
    const oa_ref32 slot = unit->def.weapon_1;
    if (slot == 0 || static_cast<std::size_t>(slot) > battle.state->types.weapons.size())
        return std::nullopt;
    return battle.state->types.weapons[static_cast<std::size_t>(slot) - 1].weapon;
}

} // namespace

std::optional<int32_t> match_weapon_range(const LiveBattle& battle, const char* unitname) {
    const std::optional<oa::kingdoms::KingdomsWeapon> weapon = first_weapon(battle, unitname);
    if (!weapon)
        return std::nullopt;
    return weapon->range;
}

std::optional<int32_t> match_closing_weapon_range(const LiveBattle& battle) {
    if (battle.state == nullptr)
        return std::nullopt;
    const std::size_t last = battle.state->types.weapons.size();
    for (const data::defs_units::LoadedUnit& unit : battle.state->types.units) {
        if (static_cast<std::size_t>(unit.def.weapon_1) != last)
            continue;
        return match_weapon_range(battle, unit.def.unitname);
    }
    return std::nullopt;
}

std::optional<std::string> match_weapon_name(const LiveBattle& battle, const char* unitname) {
    const std::optional<oa::kingdoms::KingdomsWeapon> weapon = first_weapon(battle, unitname);
    if (!weapon)
        return std::nullopt;
    std::string name;
    name.reserve(OA_KINGDOMS_WEAPON_NAME_BYTES);
    for (std::size_t index = 0; index != OA_KINGDOMS_WEAPON_NAME_BYTES; ++index) {
        const char byte = weapon->name[index];
        if (byte == '\0')
            break;
        name.push_back(byte);
    }
    return name;
}

std::optional<double>
match_menu_priority(const LiveBattle& battle, const char* builder, const char* product) {
    if (battle.state == nullptr || builder == nullptr || product == nullptr)
        return std::nullopt;
    const data::defs_canbuild::BuilderMenu* menu =
        data::defs_canbuild::find_menu(&battle.state->active_types.menus, builder);
    if (menu == nullptr)
        return std::nullopt;
    const std::vector<data::defs_canbuild::MenuEntry>& entries =
        battle.state->active_types.menus.entries;
    for (uint32_t index = 0; index < menu->count; ++index) {
        const std::size_t at = static_cast<std::size_t>(menu->begin) + index;
        if (at >= entries.size())
            break;
        if (same_name(entries[at].unitname, product))
            return entries[at].priority;
    }
    return std::nullopt;
}

std::optional<std::string> prepare_skirmish_resume(LiveBattle& battle, const char* path) {
    if (!resume_file_readable(path))
        return std::nullopt;
    auto bank = data::persist::save_open_kingdoms_saved_game(
        path, oa::data::save_bank::stdio_file_source()
    );
    if (!bank || !bank_open_account(bank.get(), "Summary") ||
        bank_get_int(bank.get(), "Gametype", 0) != 2 ||
        bank_has_field(bank.get(), "BetweenMissions"))
        return std::nullopt;
    if (!bank_open_account(bank.get(), "Players") || !bank_open_account(bank.get(), "Units") ||
        bank_get_int(bank.get(), "Number of Units", 0) <= 0)
        return std::nullopt;
    if (!bank_open_account(bank.get(), "Summary"))
        return std::nullopt;
    const char* ground = bank_get_text(bank.get(), "Map", nullptr);
    if (!ground || !ground[0])
        ground = bank_get_text(bank.get(), "Mission", nullptr);
    if (!ground || !ground[0])
        return std::nullopt;
    std::string map(ground);
    battle.resume.emplace(std::move(bank));
    return map;
}

std::pair<int32_t, int32_t> battle_menu_shift(const LiveBattle& battle) {
    return battle.state->pause_shift;
}

/// The animation the battle draws at the pointer.
static std::string_view shown_cursor(Setup& state) {
    return state.active_cursor
               ? std::string_view(state.animations.sequence(state.active_cursor)->name)
               : cursor_sequence;
}

std::string_view battle_cursor(LiveBattle& battle) {
    return shown_cursor(*battle.state);
}

int32_t battle_cursor_frame(LiveBattle& battle) {
    auto& controls = battle.state->battle_controls;
    return controls ? controls->cursor_frame(battle_cursor(battle)) : 0;
}

std::shared_ptr<LiveBattle>
begin_battle(const platform::Options& options, bool external_saves, PicturePace* pace) {
    auto battle = std::make_shared<LiveBattle>();
    battle->pace = pace;
    battle->external_saves = external_saves;
    set_battle_order_button(*battle, options.flag("InterfaceOptions", "UseLeftClickIface", true));
    return battle;
}

void set_battle_order_button(LiveBattle& battle, bool left) noexcept {
    battle.use_left_click = left;
    if (battle.state)
        battle.state->options.use_left_click = left;
}

void set_battle_language(LiveBattle& battle, AssetStore& store, const char* language) {
    if (!battle.state)
        return;
    using Words = data::languages::TranslationTable;
    auto& words = *battle.state->earlier_labels.emplace_back(std::make_unique<InterfaceLabels>());
    words.load(store, language);
    std::swap<Words>(words, battle.state->battle_labels);
}

void set_battle_blood(LiveBattle& battle, uint8_t show) noexcept {
    if (!battle.state)
        return;
    battle.state->visual.pixel_sampling = show;
    battle.state->shot_env.spread_extra = show;
}

ui::ingame_menus::Menus& live_battle_menus(LiveBattle& battle, const Launch& launch) {
    auto& state = *battle.state;
    const auto kind = state.hooks.session_kind(&state, state.game.mission);
    return launch.live_menus(state.game, state.rules, kind);
}

namespace {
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
    std::array<KingdomsUnit*, slot_count> visible{};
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
        world.plain_command_byte = state.options.use_left_click;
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
            -1,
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
                input.desktop, mouse, -1, input.state.sound_device->speech, input.sound
            );
        };
        actions.reset = [](void* context, KingdomsGame&) {
            ui::hud::reset_order(from(context).desktop);
        };
        actions.show_desktop = actions.refresh_selection = [](void* context) {
            auto& active = from(context).state;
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
                ui::hud::hud_drag_active(input.game, input.state.display, clock)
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
        const orders::OrderGesture gesture{.flags = game.mouse_keys};
        using enum ui::hud::FieldAction;
        switch (action) {
        case click:
            orders::sim_dispatch_order_command(gesture, 0, dispatch);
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
        constexpr int32_t select_cursor = 15, first_non_order = 17;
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
            if (present::live::camera_turned(
                    present::live::camera_or_classic(
                        state.picture ? &state.picture->live_camera : nullptr
                    )
                ))
                present::live::write_order_cell(order->pos_x, order->pos_z, state.report);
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
        const auto& area = state.play_area;
        const orders::CommandRect rect{area.x1, area.y1, area.x2, area.y2};
        auto& tables = world.tables;
        tables.command_rect = &rect;
        orders::IssueOrderHooks picker{};
        picker.context = this;
        picker.envs = issue.envs;
        picker.cursor_object = [](void* context) -> const orders::CursorObject* {
            return from(context).state.battle_map.get();
        };
        picker.inside_command_rect = on_battle_radar;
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
        orders::issue_command_at_point(game, tables, point, collected, picker);
        tables.command_rect = nullptr;
    }
};

/// Dispatches button and key activations through the same live order services.
bool battle_unit_input(BattleGesture& input, MenuInput::UnitInput event) {
    auto& active = input.state;
    orders::CommandIssue issue{
        input.world.tables, input.collected, input.selected, input.dispatch.crt_seed, input.issue
    };
    ui::hud::DispatchHooks hooks{};
    hooks.context = &active;
    hooks.switch_weapon = [](void* p, KingdomsUnit& unit, uint32_t index) {
        auto& battle = match(p);
        sim::combat::sim_switch_weapon(unit, index, battle.shot_env);
        *battle.report << "Selected spell " << (unit.flags >> 30) << " for slot " << unit.slot_index
                       << ".\n";
    };
    hooks.selected_slot = [](void* p) -> uint16_t {
        const auto& selected = match(p).panel_selection;
        return selected.count == 1 ? selected.last_slot : 0;
    };
    hooks.play_named_sound = active.named_build.play_build_sound;
    auto command = active.commands.state;
    command.desktop = &input.desktop;
    return active.battle_controls->unit_input(
        event, command, issue, input.dispatch.random_state, hooks
    );
}

/// A binding may follow a selection change before the next display frame.
void battle_unit_command(
    ui::console::CommandContext& command, const ui::console::CommandLine& line
) {
    auto& input = BattleGesture::from(command.desktop->hooks.context);
    auto root = *input.state.panel_root;
    refresh_battle_controls(input.state, root);
    (void)battle_unit_input(input, &line);
}

/// Starts or cancels self-destruct for the selected local units.
///
/// When any selected unit is already counting down, every countdown stops.
/// Otherwise each selected unit is ordered to self-destruct, and the message
/// list says so.
void battle_self_destruct(ui::console::CommandContext& command, const ui::console::CommandLine&) {
    auto& input = BattleGesture::from(command.desktop->hooks.context);
    auto& state = input.state;
    std::array<KingdomsUnit*, max_seat_units> chosen{};
    orders::SelectedUnits selected{chosen.data(), static_cast<uint32_t>(chosen.size()), 0};
    auto pieces = state.pieces;
    pieces.issue_tables = &input.world.tables;
    pieces.issue_hooks = &input.issue;
    pieces.collected = &input.collected;
    pieces.local_units = &input.selected;
    pieces.crt_seed = &input.dispatch.crt_seed;
    pieces.hooks.fill_selected =
        [](void* owner, void* output, orders::OrderPieceHooks::AppendSelected append) {
            namespace walk = sim::core::walk;
            auto& active = match(owner);
            const auto& seat = active.game.players[active.game.local_seat];
            if (seat.units_begin > seat.units_end || seat.units_end >= active.slots.size())
                records::not_implemented("local unit range");
            for (auto slot = seat.units_begin; slot <= seat.units_end; ++slot) {
                auto& unit = active.slots[slot];
                const uint32_t flags = unit.flags;
                if ((flags & OA_KINGDOMS_UNIT_ALIVE) && !(flags & orders::k_order_held) &&
                    (flags & walk::selected_mark))
                    append(output, &unit);
            }
        };
    orders::sim_order_self_destruct(0, selected, pieces);
    *state.report << "SelfDestruct for " << selected.count << " selected at tick "
                  << state.game.sim_tick << ".\n";
}

} // namespace

/// Updates the hover position when the playfield has the pointer again.
static void update_playfield_pointer(Setup& state) {
    state.pointer_received = true;
    state.game.mouse_x = state.pointer.sample.x;
    state.game.mouse_y = state.pointer.sample.y;
    state.game.hover_unit = 0;
}

/// Records the pointer position even while a dialog owns the gesture.
static void sample_battle_pointer(Setup& state, int32_t x, int32_t y, bool focused) {
    state.pointer_seen = true;
    state.pointer_focused = focused;
    present::core::restore_cursor_sample(state.pointer, {x, y});
    if (!state.pause_menu)
        update_playfield_pointer(state);
}

void track_menu_pointer(LiveBattle& battle, int32_t x, int32_t y, bool focused) {
    sample_battle_pointer(*battle.state, x, y, focused);
}

static_assert(static_cast<int>(MenuEvent::Kind::move) == present::live::kind_move);
static_assert(static_cast<int>(MenuEvent::Kind::press) == present::live::kind_press);
static_assert(static_cast<int>(MenuEvent::Kind::release) == present::live::kind_release);
static_assert(static_cast<int>(MenuEvent::Kind::key) == present::live::kind_key);
static_assert(static_cast<int>(MenuEvent::Kind::key_up) == present::live::kind_key_up);
static_assert(static_cast<int>(MenuEvent::Kind::pad) == present::live::kind_pad);
static_assert(static_cast<int>(MenuEvent::Kind::wheel) == present::live::kind_wheel);
static_assert(OA_KINGDOMS_UNIT_ALIVE == present::live::unit_alive);
static_assert(sim::map::feature_none == present::live::feature_none_value);

/// Picks the ground point and the command cursor under the pointer on the field.
static void pick_field_cursor(Setup& state, BattleGesture& input) {
    state.pointer_on_field = true;
    pick_battle_point(state);
    const video::ClockHooks clock{.seconds = elapsed};
    input.dragging = ui::hud::hud_drag_active(state.game, state.display, clock);
    input.pick();
}

/// Picks the point and the command cursor under a resting pointer, as each
/// display frame of the battle does.
///
/// The cursor follows an order mode chosen by key and whatever moves under
/// the pointer, not only the pointer's own motion. Buttons stay with the
/// pointer events.
static void pick_resting_cursor(Setup& state) {
    constexpr uint32_t radar_drag = 0x20;
    if (!state.pointer_on_field || state.pause_menu || state.exit_menu ||
        state.battle_map->expanded || (state.game.command_flags & radar_drag))
        return;
    const oa_ref32 shown = state.active_cursor;
    BattleGesture input(state);
    state.active_cursor = state.cursors[Setup::normal_cursor];
    pick_field_cursor(state, input);
    if (state.pointer_cursor_report && state.active_cursor != shown)
        *state.report << "Pointer cursor " << shown_cursor(state) << " at " << state.game.mouse_x
                      << ',' << state.game.mouse_y << '\n';
}

/// What the battle has for Escape to take back.
static oa::ui::engine_settings::EscapeState escape_state(Setup& state) {
    constexpr uint8_t normal_order = 1;
    bool selected = false;
    visit_selected(state, [&](const KingdomsUnit&) { selected = true; });
    return {
        .panel_open = state.diplomacy != nullptr,
        .order_armed = state.game.order_mode != normal_order,
        .selected = selected
    };
}

/// Runs a key's command, or the one named, on the battle desktop.
/// @param[in,out] state the battle
/// @param code the key as the installed key table numbers it
/// @param command the command to run whatever its key, or null for the key's own
static void run_battle_key(Setup& state, int32_t code, const char* command = nullptr) {
    BattleGesture input(state);
    state.commands.state.desktop = &input.desktop;
    if (command) {
        (void)ui::console::console_exec_typed_line(state.commands.state, command, 0);
    } else {
        state.pending_key = code;
        state.hooks.dispatch_keys(&state);
    }
    state.commands.state.desktop = nullptr;
}

/// Reports what a press in the diplomacy dialog did, and drops a closed dialog.
/// @param[in,out] state the battle whose dialog is open
/// @param name the control pressed, empty for none
/// @return whether the press closed it
static bool finish_diplomacy_press(Setup& state, const std::string& name) {
    if (!name.empty())
        *state.report << "Diplomacy " << name << " at tick " << state.game.sim_tick << ". "
                      << state.diplomacy->describe() << '\n';
    if (!state.diplomacy->closed())
        return false;
    state.diplomacy.reset();
    *state.report << "Diplomacy closed at tick " << state.game.sim_tick << ".\n";
    return true;
}

/// Takes back one thing: the diplomacy dialog, the armed order or the selection.
static void apply_battle_escape(Setup& state) {
    using Step = oa::ui::engine_settings::EscapeStep;
    const auto tick = state.game.sim_tick;
    switch (oa::ui::engine_settings::escape_step(escape_state(state), false)) {
    case Step::close_panel:
        (void)finish_diplomacy_press(state, state.diplomacy->escape(state.game, state.console));
        break;
    case Step::cancel_order:
        run_battle_key(state, menu_keys::escape);
        *state.report << "Escape cancelled the order at tick " << tick
                      << ", selected local units: " << state.panel_selection.count << ".\n";
        break;
    case Step::clear_selection:
        run_battle_key(state, menu_keys::escape);
        *state.report << "Escape cleared the selection at tick " << tick << ".\n";
        break;
    default:
        break;
    }
}

/// Adds a device event to the recording of a network game.
static void record_input(const Setup& state, const MenuEvent& event) {
    namespace recorder = oa::kingdoms::session::recorder;
    if (!state.room || !state.room->listening())
        return;
    recorder::InputKind kind{};
    switch (event.kind) {
    case MenuEvent::Kind::move:
        kind = recorder::InputKind::move;
        break;
    case MenuEvent::Kind::press:
        kind = recorder::InputKind::press;
        break;
    case MenuEvent::Kind::release:
        kind = recorder::InputKind::release;
        break;
    case MenuEvent::Kind::key:
        kind = recorder::InputKind::key_down;
        break;
    case MenuEvent::Kind::key_up:
        kind = recorder::InputKind::key_up;
        break;
    case MenuEvent::Kind::pad:
        kind = event.released ? recorder::InputKind::pad_up : recorder::InputKind::pad_down;
        break;
    case MenuEvent::Kind::wheel:
        kind = recorder::InputKind::wheel;
        break;
    case MenuEvent::Kind::text: // a battle takes the keys, not the text they type
    case MenuEvent::Kind::accept_exit:
    case MenuEvent::Kind::decline_exit:
    case MenuEvent::Kind::battle_menu: // the player's own menu, not the battle's input
        return;
    }
    namespace flag = recorder::input_flag;
    const auto mark = [](bool set, uint8_t bit) { return set ? bit : uint8_t{}; };
    state.room->record_input(
        {.kind = kind,
         .flags = static_cast<uint8_t>(
             mark(event.right, flag::right) | mark(event.middle, flag::middle) |
             mark(event.shift, flag::shift) | mark(event.primary, flag::primary) |
             mark(event.double_click, flag::double_click) | mark(event.finger, flag::finger)
         ),
         .scancode = event.scancode,
         .key = event.key,
         .x = event.x,
         .y = event.y,
         .view_x = static_cast<int32_t>(state.game.view_x),
         .view_y = static_cast<int32_t>(state.game.view_y),
         .notches = event.notches}
    );
}

/// Applies a device event to the last displayed battle frame.
///
/// Save and Load are returned to the caller, which opens the matching screen.
static void apply_battle_input(Setup& state, const MenuEvent& event, BattleAction& chosen) {
    auto& game = state.game;
    // Software and Hardware 2D keep a null picture. Their pointer and keys still apply.
    if (!present::live::absent(state.picture)) {
        const bool alt = present::live::either(event.system, state.walk_state.keyboard->alt_down());
        if (present::live::take_battle_camera(
                present::live::BattleIo{
                    .camera = &state.picture->live_camera,
                    .orbiting = &state.picture->orbiting,
                    .orbit_x = &state.picture->orbit_x,
                    .orbit_y = &state.picture->orbit_y,
                    .told = &state.picture->told_refusal,
                    .graphics = state.picture->presenter.graphics,
                    .layered = present::live::layered_choice(
                        static_cast<int>(state.picture->presenter.path()),
                        static_cast<int>(oa::app::GroundPath::layered)
                    ),
                    .report = state.report,
                    .kind = static_cast<int>(event.kind),
                    .key = event.key,
                    .scancode = event.scancode,
                    .alt = alt,
                    .shift = state.walk_state.keyboard->held(present::live::shift_key),
                    .control = state.walk_state.keyboard->held(present::live::control_key),
                    .right = event.right,
                    .middle = event.middle,
                    .focused = event.focused,
                    .notches = event.notches,
                    .x = event.x,
                    .y = event.y,
                    .play_x1 = state.play_area.x1,
                    .play_y1 = state.play_area.y1,
                    .play_x2 = state.play_area.x2,
                    .play_y2 = state.play_area.y2,
                    .view_x = game.view_x,
                    .view_y = game.view_y,
                },
                [&](int32_t x, int32_t z) { return battle_height(state, MapPixel{x, z}); },
                [&](int32_t code) { return state.keys.find(code); },
                [&](present::live::Point point) {
                    // clang-format off
                sample_battle_pointer(
                    state, point.x, point.y, event.focused);
                    // clang-format on
                }
            ))
            return;
    }
    if (state.diplomacy_release && event.kind == MenuEvent::Kind::release) {
        state.diplomacy_release = false;
        return;
    }
    if (event.kind == MenuEvent::Kind::key && event.key == menu_keys::escape) {
        if (!event.repeat)
            apply_battle_escape(state);
        return;
    }
    // The diplomacy dialog takes the pointer while it is open.
    if (state.diplomacy) {
        if (event.kind == MenuEvent::Kind::press && !event.right) {
            const auto name = state.diplomacy->press(event.x, event.y, game, state.console);
            if (finish_diplomacy_press(state, name))
                state.diplomacy_release = true;
        }
        return;
    }
    if (state.room && state.room->handle_reject_input(event))
        return;
    if (event.kind == MenuEvent::Kind::battle_menu) {
        if (state.battle_controls)
            run_battle_key(state, 0, "F2Menu");
        return;
    }
    if (event.kind == MenuEvent::Kind::key) {
        constexpr int32_t control_key = 0x199, shift_key = 0x198;
        const bool shift = state.walk_state.keyboard->held(shift_key);
        const bool control = state.walk_state.keyboard->held(control_key);
        const bool alt = event.system || state.walk_state.keyboard->alt_down();
        static_assert(menu_keys::f1 == ui::screens_options::function_key_1);
        const int32_t code =
            ui::screens_options::battle_binding_code(event.key, shift, control, alt);
        const auto binding = state.keys.find(code);
        // A comma binding runs every command. The monarch key is
        // "SelectUnits Monarch, TrackUnit": the selection, then the camera.
        const auto comma = binding.find(',');
        const auto head = binding.substr(0, comma);
        const auto action = head.substr(0, head.find_first_of(" \t"));
        const bool unit_key = same_name(action, "UnitCommand");
        const bool filter_key = same_name(action, "SelectUnits") ||
                                same_name(action, "SelectUnitsAdd") ||
                                same_name(action, "SelectUnitsOnScreen") ||
                                same_name(action, "SelectUnitsOnScreenAdd") ||
                                same_name(action, "SelectAllUnitsSelectedType") ||
                                same_name(action, "SelectUnitsOnScreenSelectedType");
        const bool numbered_key =
            same_name(action, "CreateSquad") || same_name(action, "RetrieveSquad") ||
            same_name(action, "RetrieveSquadAdd") || same_name(action, "MapBookmarkStore") ||
            same_name(action, "MapBookmarkRetrieve");
        const bool track_key =
            same_name(action, "TrackUnit") || same_name(action, "TrackUnitReverse");
        // The developer keys run only in developer mode; the console refuses them otherwise.
        const bool family_key =
            same_name(action, "SelfDestruct") || same_name(action, "IncreaseSpeed") ||
            same_name(action, "DecreaseSpeed") || same_name(action, "NetScorecard") ||
            same_name(action, "MoveToNextUnit") || same_name(action, "MoveToLastReport") ||
            same_name(action, "Briefing") || same_name(action, "DiplomacyMenu") ||
            (action.size() > 5 && same_name(action.substr(0, 5), "Debug")) ||
            same_name(action, "CopyUnitToClipboard") || same_name(action, "CutUnitToClipboard") ||
            same_name(action, "PasteUnitFromClipboard");
        if (same_name(action, "SaveGame")) {
            chosen = BattleAction::save;
            return;
        }
        if (same_name(action, "LoadGame")) {
            chosen = BattleAction::load;
            return;
        }
        if ((state.battle_controls && same_name(binding, "F2Menu")) || filter_key || numbered_key ||
            track_key || family_key || same_name(binding, "TogglePause") ||
            same_name(binding, "SelectAllUnits") || same_name(binding, "ClearChat") ||
            same_name(binding, "ToggleDamageBars") ||
            (state.panel_root && state.panel_selection.count && unit_key)) {
            run_battle_key(state, code);
            if (state.requested != BattleAction::none)
                chosen = std::exchange(state.requested, BattleAction::none);
            if (unit_key)
                *state.report << binding << " mode " << +game.order_mode << '\n';
            return;
        }
        const int32_t dx = (event.key == menu_keys::right) - (event.key == menu_keys::left);
        const int32_t dy = (event.key == menu_keys::down) - (event.key == menu_keys::up);
        if (dx || dy)
            present::view::render_set_view_or_target(
                game, game.view_x + dx * scale, game.view_y + dy * scale, 0, state.view_radar
            );
        return;
    }
    using Kind = MenuEvent::Kind;
    if (event.kind != Kind::move && event.kind != Kind::press && event.kind != Kind::release)
        return;

    // Names the cursor the event leaves on the battle, on every return below.
    struct PointerCursorReport {
        Setup& state;
        const MenuEvent& event;

        ~PointerCursorReport() {
            if (state.pointer_cursor_report)
                *state.report << "Pointer cursor " << shown_cursor(state) << " at " << event.x
                              << ',' << event.y << '\n';
        }
    } pointer_cursor{state, event};

    sample_battle_pointer(state, event.x, event.y, event.focused);
    state.pointer_on_field = false;
    const auto& area = state.play_area;
    constexpr uint32_t captured = 8, radar_drag = 0x20;
    const bool inside =
        event.x >= area.x1 && event.x <= area.x2 && event.y >= area.y1 && event.y <= area.y2;
    if (state.battle_map->expanded)
        return;
    constexpr uint32_t motion = 0x200, left_down = 0x201, left_up = 0x202, right_down = 0x204,
                       right_up = 0x205;
    constexpr uint32_t left = 1, right = 2, shift = 4, control = 8;
    constexpr int32_t shift_key = 0x198, control_key = 0x199;
    auto& keys = *state.walk_state.keyboard;
    const auto button = event.right ? right : left;
    auto held = game.mouse_keys & (left | right);
    game.mouse_msg = motion;
    if (event.kind == Kind::press) {
        game.mouse_msg = event.right ? right_down : left_down;
        held |= button;
    } else if (event.kind == Kind::release) {
        game.mouse_msg = event.right ? right_up : left_up;
        held &= ~button;
    }
    game.mouse_keys =
        held | (keys.held(shift_key) ? shift : 0u) | (keys.held(control_key) ? control : 0u);
    BattleGesture input(state);
    constexpr uint8_t placement = 14;
    if (game.command_flags & radar_drag) {
        pan_battle_radar(state);
        if (event.kind != Kind::move || !held) {
            game.command_flags &= ~radar_drag;
            *state.report << "Radar view at " << game.view_x << ',' << game.view_y << ".\n";
        }
        return;
    }
    state.active_cursor = state.cursors[Setup::normal_cursor];
    if (!(game.command_flags & captured)) {
        if (state.build_buttons && game.order_mode != placement &&
            state.panel_selection.count == 1 &&
            state.panel_selection.last_slot == state.build_owner) {
            ui::hud::BattleDisplay display{};
            display.hooks.context = &state;
            display.hooks.selected = [](void* owner) -> uint16_t {
                return match(owner).panel_selection.last_slot;
            };
            display.hooks.play = [](void* owner,
                                    const char* name,
                                    int32_t priority,
                                    int32_t repeat,
                                    int32_t volume) {
                match(owner).named_build.play_build_sound(
                    owner, name, priority, static_cast<uint8_t>(repeat), volume
                );
            };
            const uint32_t latch = 0;
            ui::hud::BuildControls controls{
                input.desktop, latch, state.pieces, state.named_build, display
            };
            if (state.build_buttons->build_input(event, controls)) {
                if (game.order_mode == placement)
                    *state.report << "Place " << state.definitions.at(game.order_def).unitname
                                  << " from slot " << state.build_owner << '\n';
                return;
            }
        }
        if (!event.right && state.battle_controls && state.panel_selection.count &&
            battle_unit_input(input, &event))
            return;
        if (!inside && !static_cast<uint8_t>(sim::orders::command_rect_contains(
                           battle_radar_area(state.battle_map->blink.panel), event.x, event.y
                       )))
            return;
    }
    pick_field_cursor(state, input);
    const video::ClockHooks clock{.seconds = elapsed};
    constexpr uint32_t build_pressed = 0x200, active = 4;
    const bool alternate = state.options.use_left_click != 0;
    if (game.mouse_msg == right_down && (game.command_flags & active)) {
        // Control with the secondary button belongs to mouse look.
        if ((game.mouse_keys & control) && game.order_mode == 1 && (game.command_flags & 2))
            return;
        const bool placing = game.order_mode == placement;
        if (ui::hud::handle_right_press(
                input.desktop, {.flags = game.mouse_keys}, alternate, state.cursors
            )) {
            if (placing)
                *state.report << "Placement cancelled.\n";
            else if (!(game.command_flags & radar_drag))
                input.actions.refresh_selection(&input);
            return;
        }
    }
    if (game.mouse_msg == left_down && (game.command_flags & active)) {
        game.command_flags &= ~build_pressed;
        constexpr uint32_t accepted_site = 0x80;
        const bool accepted = game.command_flags & accepted_site;
        if (ui::hud::sim_confirm_build(
                input.desktop,
                {.flags = game.mouse_keys},
                alternate,
                state.cursors,
                state.order_queue,
                state.named_build
            )) {
            if (accepted)
                input.report_orders();
            else if (game.order_mode == placement)
                *state.report << "Building site refused.\n";
            return;
        }
    }
    ui::hud::render_dispatch_view_input(
        input.desktop, video::video_scale_display_clock(state.display, clock), false, input.dragging
    );
}

int32_t installed_key_for_command(const LiveBattle& battle, const char* command) {
    if (battle.state == nullptr || command == nullptr || command[0] == '\0')
        return 0;
    const auto want = std::string_view(command);
    const auto& keys = battle.state->keys;
    int32_t prefix = 0;
    for (std::size_t i = 0; i < keys.count; ++i) {
        const auto& row = keys.rows[i];
        const auto stored = std::string_view(row.command);
        if (stored == want)
            return row.code;
        if (prefix != 0 || stored.size() <= want.size() || !stored.starts_with(want))
            continue;
        const char next = stored[want.size()];
        if (next == ' ' || next == ',' || next == ';' || next == '\t')
            prefix = row.code;
    }
    return prefix;
}

void set_battle_modifiers(LiveBattle& battle, bool order_shift, bool select_shift, bool control) {
    if (battle.state == nullptr || battle.state->walk_state.keyboard == nullptr)
        return;
    // 0 and 1 are no armed command. QUEUE shifts an order; ADD shifts a selection.
    const int mode = battle.state->game.order_mode;
    const bool armed = mode != 0 && mode != 1;
    auto& keys = *battle.state->walk_state.keyboard;
    keys.update(menu_keys::left_shift, armed ? order_shift : select_shift);
    keys.update(menu_keys::left_ctrl, control);
}

oa::ui::touch_hud::RadialAvailability battle_order_availability(const LiveBattle& battle) {
    oa::ui::touch_hud::RadialAvailability availability{};
    if (battle.state == nullptr)
        return availability;
    const Setup& state = *battle.state;
    bool any = false;
    bool heal = true;
    bool cloak = false;
    visit_selected(const_cast<Setup&>(state), [&](const KingdomsUnit& unit) {
        any = true;
        const KingdomsUnitDef* definition = unit_definition(const_cast<Setup*>(&state), unit);
        if (definition == nullptr) {
            heal = false;
            return;
        }
        const uint32_t caps = definition->capability_flags;
        namespace hud = oa::ui::touch_hud;
        auto allow = [&](hud::Order order, uint32_t flag) {
            if (caps & flag)
                availability.orders[static_cast<std::size_t>(order)] = true;
        };
        allow(hud::Order::move, OA_KINGDOMS_CAP_CAN_MOVE);
        allow(hud::Order::attack, OA_KINGDOMS_CAP_WEAPON1);
        allow(hud::Order::patrol, OA_KINGDOMS_CAP_CAN_PATROL);
        allow(hud::Order::guard, OA_KINGDOMS_CAP_CAN_GUARD);
        allow(hud::Order::stop, OA_KINGDOMS_CAP_CAN_STOP);
        allow(hud::Order::blast, OA_KINGDOMS_CAP_CAN_DGUN);
        allow(hud::Order::load, OA_KINGDOMS_CAP_CAN_TRANSPORT);
        allow(hud::Order::unload, OA_KINGDOMS_CAP_CAN_TRANSPORT);
        allow(hud::Order::capture, OA_KINGDOMS_CAP_CAN_CAPTURE);
        allow(hud::Order::reclaim, OA_KINGDOMS_CAP_CAN_RECLAIM);
        if (caps & OA_KINGDOMS_CAP_BUILDER)
            availability.orders[static_cast<std::size_t>(hud::Order::repair)] = true;
        else
            heal = false;
        if (caps & OA_KINGDOMS_CAP_CAN_DGUN)
            availability.special = true;
        if (definition->cloak_cost > 0.0f)
            cloak = true;
    });
    if (!any)
        heal = false;
    availability.orders[static_cast<std::size_t>(oa::ui::touch_hud::Order::heal)] = heal;
    availability.cloak = cloak;
    availability.info = any;
    availability.type = any;
    return availability;
}

const char* battle_faction_screen(const LiveBattle& battle) {
    if (battle.state == nullptr || battle.state->faction_screen.empty())
        return "";
    return battle.state->faction_screen.c_str();
}

oa::ui::engine_settings::EscapeStep battle_escape_step(const LiveBattle& battle, bool opens_menu) {
    auto& state = *battle.state;
    if (!state.presenting || state.game.finish_clock >= 0)
        return oa::ui::engine_settings::EscapeStep::none;
    return oa::ui::engine_settings::escape_step(escape_state(state), opens_menu);
}

BattleAction
battle_input(LiveBattle& battle, const MenuEvent& event, std::vector<std::string>& messages) {
    if (!battle.state->presenting || battle.state->game.finish_clock >= 0)
        return BattleAction::none;
    auto& state = *battle.state;
    record_input(state, event);
    auto action = BattleAction::none;
    if (state.pause_menu) {
        auto& dialog = state.exit_menu ? state.exit_menu : state.pause_menu;
        if (!event.right)
            action = dialog->battle_menu_input(event);
        if (action == BattleAction::exit_dialog) {
            state.exit_menu = state.pause_menu->open_exit_menu(
                *state.catalogue.files,
                state.exit_root,
                state.software->frame,
                state.cursors,
                state.active_cursor
            );
            *state.report << "Exit menu at " << state.exit_root.x << ',' << state.exit_root.y
                          << " opened at tick " << state.game.sim_tick << ".\n";
        } else if (action == BattleAction::cancel) {
            state.exit_menu.reset();
        } else if (
            action != BattleAction::none && action != BattleAction::settings &&
            action != BattleAction::save && action != BattleAction::load &&
            action != BattleAction::confirm_exit
        ) {
            state.exit_menu.reset();
            BattleGesture input(state);
            state.pause_menu->update_battle_hold(
                *state.battle_controls,
                input.desktop,
                state.hooks.session_kind(&state, state.game.mission)
            );
            state.pause_menu.reset();
            if (state.pointer_seen)
                update_playfield_pointer(state);
            state.game.last_clock = display_clock(state);
            *state.report << "F2Menu closed at tick " << state.game.sim_tick << ".\n";
        }
    } else
        apply_battle_input(state, event, action);
    if (!battle.report.view().empty())
        messages.push_back(battle.report.str());
    battle.report.str({});
    return action;
}

/// Reads the local result before shutdown can trigger any further unit events.
static std::optional<bool> match_result(const KingdomsGame& game) {
    if (game.finish_clock < 0)
        return std::nullopt;
    return (game.link_flags & OA_KINGDOMS_LINK_CLEARED) != 0;
}

std::string watched_units(const LiveBattle& battle) {
    auto& state = *battle.state;
    std::ostringstream lines;
    lines << "Stopped at tick " << state.game.sim_tick << ".\n";
    (void)report_units(state, "WATCH", lines);
    auto text = lines.str();
    text.pop_back();
    return text;
}

std::optional<bool> battle_result(const LiveBattle& battle) {
    return match_result(battle.state->game);
}

/// Live orders and bounded runs report arrival from the same movement goal.
static void report_move(const Setup& state, std::ostream& out) {
    if (const auto* unit = state.ordered_unit) {
        out << "MOVE slot " << unit->slot_index << " final XYZ " << unit->pos_x << ','
            << unit->pos_y << ',' << unit->pos_z;
        if (state.arrived)
            out << " arrived at tick " << *state.arrived;
        else
            out << " has not reached the goal";
        out << '\n';
    }
    if (state.search.worked_count > 0 || state.search.seed_count > 0 ||
        state.search.expand_total > 0) {
        out << "SEARCH worked " << state.search.worked_count << " seeds " << state.search.seed_count
            << " expansions " << state.search.expand_total << '\n';
    }
}

/// Both live and recorded input use the side's desktop and placement cursors.
static std::string open_battle_desktop(Setup& state, AssetStore& store) {
    auto& game = state.game;
    constexpr const char* names[] = {nullptr,          "cursorattack",   "cursorairstrike",
                                     "cursortoofar",   "cursorcapture",  "cursordefend",
                                     "cursorrepair",   "cursorpatrol",   "cursorpickup",
                                     "cursorteleport", "cursorrevive",   "cursorreclamate",
                                     "cursorload",     "cursorunload",   "cursormove",
                                     "cursorselect",   "cursorfindsite", "cursorred",
                                     "cursorgrn",      "cursornormal",   "cursorhourglass"};
    static_assert(std::size(names) == std::tuple_size_v<decltype(state.cursors)>);
    // The pointer is drawn by name; the cursor pictures the order marks draw use the cursor palette.
    const auto cursors = state.animations.open_gaf(store, "cursors", game.cursors_pcx);
    for (size_t i = 1; i < state.cursors.size(); ++i)
        state.cursors[i] = state.animations.find(cursors, names[i]);
    // The marks of queued orders show these cursors at their targets, the path
    // pips between them and the radiance rings of the ranges units show.
    constexpr oa_ref32 KingdomsGame::* order_cursors[] = {
        nullptr,
        &KingdomsGame::cursor_attack,
        &KingdomsGame::cursor_airstrike,
        &KingdomsGame::cursor_toofar,
        &KingdomsGame::cursor_capture,
        &KingdomsGame::cursor_defend,
        &KingdomsGame::cursor_repair,
        &KingdomsGame::cursor_patrol,
        &KingdomsGame::cursor_pickup,
        &KingdomsGame::cursor_teleport,
        &KingdomsGame::cursor_revive,
        &KingdomsGame::cursor_reclaim,
        &KingdomsGame::cursor_load,
        &KingdomsGame::cursor_unload,
        &KingdomsGame::cursor_move,
        &KingdomsGame::cursor_select,
        &KingdomsGame::cursor_findsite,
        &KingdomsGame::cursor_red,
        &KingdomsGame::cursor_grn,
        &KingdomsGame::cursor_normal,
        &KingdomsGame::cursor_hourglass,
    };
    static_assert(std::size(order_cursors) == std::size(names));
    for (size_t i = 1; i < std::size(order_cursors); ++i)
        game.*order_cursors[i] = state.cursors[i];
    game.cursor_path = state.animations.find(cursors, "pathicon");
    const auto radiance = state.animations.open_gaf(store, "radiated", game.fx_pcx);
    game.fx_radiance02 = state.animations.find(radiance, "radiance02");
    game.fx_radiance03 = state.animations.find(radiance, "radiance03");
    game.fx_radiance04 = state.animations.find(radiance, "radiance04");
    const auto archive = state.animations.open_gaf(store, "nobuild", game.fx_pcx);
    game.fx_nobuild = state.animations.find(archive, "nobuildx");
    if (!game.fx_nobuild)
        return "Could not load the building placement marker.";
    state.presenting = true;
    game.last_clock = display_clock(state);
    return {};
}

std::string step_battle(
    LiveBattle& battle,
    std::optional<bool>& victory,
    AssetStore& store,
    present::surface::Frame& frame,
    bool fixed,
    std::vector<std::string>& messages
) {
    auto& state = *battle.state;
    auto& game = state.game;
    state.display_clock = !fixed;
    if (fixed) {
        auto& clock = state.status.finish.clock;
        clock.context = &battle;
        clock.seconds = [](void* context) {
            const auto& live = *static_cast<LiveBattle*>(context);
            return static_cast<double>(live.display_frames) / normal_clock_scale;
        };
        ++battle.display_frames;
    }
    const bool decided = game.finish_clock >= 0;
    // A live network match plays on under its result, so the other machines keep
    // hearing this one. Its own status pass closes it once the deadline has gone.
    const bool plays_on = decided && state.room && !fixed;
    if (decided) {
        // Keep presenting the final image while the display clock runs on.
        if (!plays_on)
            netgame::match_status::net_check_finish_clock(game, state.status.finish);
        const bool closed = (game.link_flags & OA_KINGDOMS_LINK_LOCAL_LOST) != 0;
        if (closed)
            victory = match_result(game);
        else if (!plays_on)
            frame = state.software->frame;
        if (closed || !plays_on)
            return {};
    }
    if (state.battle_controls)
        state.battle_controls->pulse_cards(
            fixed ? battle.display_frames : display_clock(state), battle_cursor(battle)
        );
    // Choose before the world walk so capture and presentation use the same settings.
    const auto path =
        battle.ground ? battle.ground->presenter.path() : oa::app::GroundPath::automatic;
    const bool changed = path != battle.path;
    battle.path = path;
    state.picture = path == oa::app::GroundPath::layered ? battle.ground : nullptr;
    const bool first = !state.presenting;
    const bool had_arrived = state.arrived.has_value();
    if (first) {
        if (auto problem = open_battle_desktop(state, store); !problem.empty())
            return problem;
        // Only this machine's player is told: nothing about a recording is sent.
        if (const auto note = state.room ? state.room->take_recording_note() : std::string{};
            !note.empty())
            leader_board_hooks(state).announce(&state, note.c_str());
    }
    pick_resting_cursor(state);
    const bool paused = (game.pause_bit & OA_KINGDOMS_PAUSE_BIT) != 0;
    if (fixed && paused && !state.room) {
        state.hooks.list_units(&state);
        state.hooks.refresh_desktop(&state, 1, 1);
    } else if (fixed && !paused) {
        if (!advance_match(state, 1, tick::ReplayOutput::desktop))
            return "The battle clock stopped.";
    } else {
        const tick::TickRecords records{&state.env, &state.walk, &state.queue, &state.sight};
        tick::InputHold input{};
        tick::sim_pump_frame(game, state.clock, state.speed, input, records, state.hooks);
    }
    if (!state.load_failure.empty())
        return "Battle stopped at tick " + std::to_string(game.sim_tick) + ": " +
               std::string(state.load_failure) + ".";
    if (!had_arrived && state.arrived) {
        std::ostringstream movement;
        report_move(state, movement);
        messages.push_back(movement.str());
    }
    const bool finished = !decided && game.finish_clock >= 0;
    if (first || finished)
        messages.push_back(
            std::string(
                state.chapter    ? "Campaign"
                : state.room     ? "Network"
                : state.recorded ? "Recorded"
                                 : "Skirmish"
            ) +
            " battle at tick " + std::to_string(game.sim_tick) + ", visible units " +
            std::to_string(game.hot_index) + "."
        );
    auto* output = path == oa::app::GroundPath::texture ? battle.ground : state.picture;
    const bool report_picture = finished || ((first || changed) && output);
    if (!report_picture && !battle.report.view().empty())
        messages.push_back(battle.report.str());
    if (auto problem = draw_battle_panels(state, store, state.picture); !problem.empty())
        return problem;
    if (!state.leader_board.news.empty())
        messages.push_back(std::exchange(state.leader_board.news, {}));
    if (output) {
        state.software->present(*output, state.battle, battle.terrain, battle.report);
        // Live snapshots use the final window frame, including its colour expansion.
        output->pixels.clear();
    }
    frame = state.software->frame;
    if (path == oa::app::GroundPath::software && (first || changed || finished))
        messages.emplace_back("Renderer: software (packed desktop)");
    if (report_picture)
        messages.push_back(battle.report.str());
    battle.report.str({});
    return {};
}

namespace {

/// Unmounts a layer this start mounted, unless the live match keeps it.
struct MutatorLayerHold {
    AssetStore& store;
    bool hold{false};
    bool keep{false};

    explicit MutatorLayerHold(AssetStore& files) : store(files) {}

    MutatorLayerHold(const MutatorLayerHold&) = delete;
    MutatorLayerHold& operator=(const MutatorLayerHold&) = delete;

    ~MutatorLayerHold() {
        if (hold && !keep && store.mutator_layer_mounted())
            static_cast<void>(store.unmount_mutator_layer());
    }
};

/// Why a run cannot be played, as one line the match start can return.
std::string mutator_reason(const oa::data::mutators::MatchMutatorRun& run) {
    namespace mut = oa::data::mutators;
    if (run.stop == mut::MatchMutatorStop::release_failed)
        return "the mutator layer could not be released";
    if (!run.result.refusal.empty())
        return run.result.refusal;
    // The run lists one outcome per judged mutator. Another length has no
    // slot this reason can name.
    if (run.result.mutators.size() != run.judged.size())
        return "the mutators did not apply";
    const std::size_t count = run.judged.size();
    for (std::size_t index = 0; index != count; ++index) {
        if (run.result.mutators[index].outcome == mut::Outcome::applied)
            continue;
        const std::string& id = run.judged[index].manifest.id.empty()
                                    ? run.result.mutators[index].id
                                    : run.judged[index].manifest.id;
        if (run.result.mutators[index].message.empty())
            return id + " did not apply";
        return id + ": " + run.result.mutators[index].message;
    }
    return "the mutators did not apply";
}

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
    const LiveBattle* live,
    bool& mounted,
    bool no_mutators
) {
    namespace mut = oa::data::mutators;
    mounted = false;
    std::vector<mut::ResolvedMutator> playing = chosen;
    std::filesystem::path folder = mutators_folder;
    if (folder.empty()) {
        folder = oa::platform::preferences::default_user_folder() / "Kingdoms" /
                 std::string(oa::data::mutator_library::mutators_folder_name);
    }
    if (no_mutators)
        playing.clear();
    else if (live != nullptr && live->resume) {
        oa::data::save_bank::Bank* bank = live->resume->get();
        const std::optional<std::string> saved = oa::data::saves::save_read_mutators(bank);
        oa::data::save_bank::bank_open_account(bank, "Summary");
        playing.clear();
        if (saved && !saved->empty()) {
            std::string error;
            const std::optional<mut::Loadout> loadout = mut::parse_loadout(*saved, &error);
            if (!loadout)
                return error.empty() ? std::string{"the saved mutators cannot be read"} : error;
            const std::optional<std::vector<mut::ResolvedMutator>> resolved =
                mut::resolve_loadout(*loadout, folder, &error);
            if (!resolved)
                return error.empty() ? std::string{"the saved mutators cannot be read"} : error;
            playing = *resolved;
        }
    }
    if (playing.empty()) {
        if (store.mutator_layer_mounted() && !store.unmount_mutator_layer())
            return "the mutator layer could not be released";
        return {};
    }
    const auto prepare = [&](std::span<const mut::ResolvedMutator> list) {
        mut::PipelineInput input;
        input.check_integrity = false;
        input.mod.id = std::string(oa::data::mod_profile::kingdoms_base_game_id);
        input.mod.game = input.mod.id;
        input.engine_version = OA_ENGINE_VERSION;
        // Left unset, the pipeline uses the layout in force. The layout
        // module is the other game's, so this start does not name it.
        input.seed = seed ? static_cast<uint64_t>(*seed) : 1;
        input.mutators.reserve(list.size());
        for (const mut::ResolvedMutator& one : list) {
            mut::PipelineMutator item;
            item.package = one.package_folder;
            item.manifest = one.manifest;
            item.options = one.options;
            item.clashes = one.clashes;
            input.mutators.push_back(std::move(item));
        }
        return input;
    };
    const mut::MatchMutatorRun run = mut::run_match_mutators(store, playing, prepare);
    if (!run.ok) {
        if (store.mutator_layer_mounted())
            static_cast<void>(store.unmount_mutator_layer());
        return mutator_reason(run);
    }
    setup.mutator_loadout = run.canonical;
    mounted = store.mutator_layer_mounted();
    return {};
}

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
) {
    const std::optional<oa::data::saves::SavedMod> saved = oa::data::saves::save_read_mod(&bank);
    oa::data::save_bank::bank_open_account(&bank, "Summary");
    if (!saved || saved == playing)
        return {};
    const std::string named = saved->name.empty() ? saved->id : saved->name;
    return "This save was played with the mod " + named +
           ", which is not installed for this game. Start with that mod to load it.";
}

/// One line of the match report, and the save a headless start can be checked by.
///
/// Written only when this start played a mutator. The weapon range, the grant
/// the menu sorts first, and the build-menu priority are what the loaders read.
/// A `--terrain` start that named its mutators on the command line also writes
/// the battle save the Mutators account is stored in. A resumed loadout writes
/// none, so resuming a save does not add a file beside it.
void note_played_mutators(
    Setup& setup,
    std::ostream& out,
    const std::filesystem::path& mutators_folder,
    const LiveBattle* live,
    bool named
) {
    const data::defs_units::LoadedUnit* unit =
        data::defs_units::find_by_unitname(&setup.types, "ARAKING");
    if (unit == nullptr)
        return;
    // A unit without a first weapon, or a slot past the weapon table, has no
    // range to report.
    const oa_ref32 slot = unit->def.weapon_1;
    if (slot == 0 || slot > setup.types.weapons.size())
        return;
    const int32_t range = setup.types.weapons[static_cast<std::size_t>(slot) - 1].weapon.range;
    const data::defs_canbuild::BuilderMenu* menu =
        data::defs_canbuild::find_menu(&setup.active_types.menus, "ARAKING");
    if (menu == nullptr)
        return;
    std::optional<double> priority;
    std::string first;
    const std::size_t count = menu->count;
    for (std::size_t index = 0; index != count; ++index) {
        const data::defs_canbuild::MenuEntry& entry =
            setup.active_types.menus.entries[static_cast<std::size_t>(menu->begin) + index];
        if (first.empty())
            first = entry.unitname;
        if (same_name(entry.unitname, "ARAWALL"))
            priority = entry.priority;
    }
    if (!priority)
        return;
    if (first.empty())
        return;
    out << "Mutators: ARAKING weapon 1 range " << range << ", first " << first
        << ", ARAKING/ARAWALL priority " << *priority << ", loadout " << setup.mutator_loadout;
    const bool write_save = live == nullptr && named;
    if (write_save) {
        if (!mutators_folder.empty()) {
            const std::filesystem::path save =
                mutators_folder.parent_path() / "SavedGames" / "mutators.tak";
            std::error_code error;
            std::filesystem::create_directories(save.parent_path(), error);
            if (!error) {
                const std::string text = oa::platform::path_to_utf8(save);
                if (write_battle_save(setup, text.c_str()))
                    out << ", save " << text;
            }
        }
    }
    out << '\n';
}

/// Writes the player rows the loading screen last drew.
void report_loading_players(const formats::gui::Widget& panel, std::ostream& out) {
    const auto captions = [&](std::string_view column) {
        std::vector<std::string> rows;
        for (const auto& child : panel.children)
            if (child.enabled && child.name.text.starts_with(column) && !child.texts.empty())
                rows.push_back(child.texts.front().text.text);
        return rows;
    };
    const auto names = captions("PlayerName");
    const auto loaded = captions("PlayerPercent");
    out << "Loading screen players:";
    for (std::size_t row = 0; row != std::min(names.size(), loaded.size()); ++row)
        if (!names[row].empty())
            out << ' ' << names[row] << ' ' << loaded[row];
    out << '\n';
}

/// Compares this match's unit catalogue with the one the recorded players
/// agreed. Records name units by their place in it.
std::string check_recorded_names(Setup& setup, const session::demo::Watch& watch) {
    const auto& types = setup.types.units;
    std::vector<records::UnitName> names(types.size() - 1);
    std::ranges::transform(types | std::views::drop(1), names.begin(), [](const auto& type) {
        records::UnitName name{};
        base::text::copy_terminated(name.text, type.stem);
        return name;
    });
    std::array<KingdomsNetPlayerSetup, OA_KINGDOMS_PLAYER_COUNT> seats{};
    records::UnitNameExchange exchange{setup.delivery, setup.selected.header, seats};
    exchange.storage[0] = names;
    exchange.list.names[0].names_begin = 1;
    exchange.list.names[0].names_end = static_cast<uint32_t>(names.size()) + 1;
    if (records::net_checksum_unit_names(exchange, 0) != watch.names_checksum)
        return "The recording was played with other unit files than this installation's.";
    return {};
}

} // namespace

std::string check_match(
    BattleKeyboard& keyboard,
    AssetStore& store,
    const std::string& terrain_path,
    AssetData terrain_file,
    const formats::ota::MapMetadata& metadata,
    const formats::tnt::Map& terrain,
    const formats::ota::MapMarker& first,
    const formats::ota::MapMarker* second,
    uint32_t display_width,
    uint32_t display_height,
    std::size_t ticks,
    present::surface::Frame& loading_frame,
    std::optional<present::surface::Frame>* snapshot,
    std::ostream& out,
    bool& completed,
    std::optional<uint32_t> seed,
    const std::filesystem::path& trace_digest,
    Campaign* story,
    std::string_view source,
    bool give_orders,
    GroundPicture* picture,
    LiveBattle* live,
    const SkirmishSides* sides,
    LanRoom* lan,
    GameSound* sound_device,
    const KingdomsMatchSettings* solo_rules,
    const std::string& language,
    const ui::screens_skirmish::Battle* battle,
    const std::vector<oa::data::mutators::ResolvedMutator>& mutators,
    const std::filesystem::path& mutators_folder,
    bool no_mutators,
    const oa::data::limits::MapSide* map_side,
    std::string_view brain_match,
    const std::filesystem::path& user_folder,
    std::string_view map_name,
    std::string_view brain_levels,
    const oa::data::mod_profile::ModProfile* played_profile,
    const session::demo::Watch* watch,
    uint8_t show_blood
) {
    completed = false;
    const auto castle_flag = oa::platform::environment_value("OA_CASTLE_CHECK");
    const bool castle_check = castle_flag && *castle_flag == "1";
    const auto whole_flag = oa::platform::environment_value("OA_CASTLE_WHOLE");
    const bool castle_whole = castle_check && whole_flag && *whole_flag == "1";
    if (castle_whole)
        present::terrain_cache::upload_whole_map_for_test();
    else if (castle_check)
        present::terrain_cache::force_host_platform_for_test(
            present::terrain_cache::Platform::windows_xp
        );
    if (battle && (battle->rules.unit_modulus < OA_KINGDOMS_UNIT_MODULUS_MIN ||
                   battle->rules.unit_modulus > max_seat_units))
        return "Invalid unit limit.";
    if (!story && !metadata.has_scenario.empty() && metadata.has_scenario != "0")
        return "A scripted map cannot use fixed skirmish starts.";
    auto state = lan ? nullptr : std::make_unique<MatchState>();
    auto setup = std::make_unique<Setup>(store, lan ? lan->state() : *state);
    setup->owned_state = std::move(state);
    setup->map_side = map_side;
    setup->visual.pixel_sampling = show_blood;
    setup->castle_check = castle_check;
    setup->castle_whole = castle_whole;
    const auto pointer_flag = oa::platform::environment_value("OA_KINGDOMS_POINTER_CURSOR");
    setup->pointer_cursor_report = pointer_flag && *pointer_flag == "1";
    if (!story && !lan && solo_rules)
        setup->rules = *solo_rules;
    if (story)
        setup->fixed_pace.follow_briefing();
    if (live) {
        if (live->pace)
            setup->pace = live->pace;
        setup->external_saves = live->external_saves;
        setup->options.use_left_click = live->use_left_click;
        setup->speed = std::bit_cast<sim::core::commands::GameSpeed>(setup->options);
    } else if (picture && picture->left_click_orders) {
        setup->options.use_left_click = *picture->left_click_orders;
    }
    if (!sound_device) {
        setup->silent_device = std::make_unique<GameSound>();
        sound_device = setup->silent_device.get();
    }
    setup->sound_device = sound_device;
    if (watch) {
        if (!watch->problem.empty())
            return watch->problem;
        if (ticks > watch->last_tick)
            return "The recording ends at tick " + std::to_string(watch->last_tick) + ".";
        setup->recorded.emplace(*watch);
        setup->selected.header.kind = network_kind;
        // The recorded map is installed, so nothing is fetched from a host.
        setup->selected.after_kingdom = 1;
        setup->schema.header = setup->selected.header;
        setup->rules = host_settings(watch->rules);
        setup->rules.unit_modulus = watch->unit_limit;
        setup->gods.second = watch->rules.copied_word;
    }
    if (lan) {
        setup->room = lan;
        lan->bind_load_clock(setup->display, {.seconds = elapsed});
        lan->bind_transfer_store(&store, user_folder);
        setup->rules = lan->settings();
        // The host publishes the god appearance time in its player setup.
        // Map scripts can still cancel the schedule during mission setup.
        setup->gods.second = lan->host_info().copied_word;
        out << "Kingdoms god appearance second " << setup->gods.second << '\n';
        setup->schema.header = setup->selected.header;
        if (setup->rules.unit_modulus <= 0 || setup->rules.unit_modulus > favourite_units)
            return "The network unit limit is outside the pool.";
    }
    setup->terrain_file = std::move(terrain_file);
    setup->walk_state.keyboard = &keyboard;
    auto& game = setup->game;
    auto& selected = setup->selected;
    if (story) {
        story->victory.reset();
        selected = story->mission;
    }
    if (terrain_path.size() >= sizeof(selected.strings[1]) ||
        metadata.kingdom.size() >= sizeof(selected.kingdom))
        return "The map or kingdom name is too long.";
    std::copy(terrain_path.begin(), terrain_path.end(), selected.strings[1]);
    // A local skirmish has no host map name. The saved Mission is the ground file's stem.
    if (!story && !lan && selected.mission_name[0] == '\0') {
        const auto slash = terrain_path.find_last_of("/\\");
        const auto leaf =
            std::string_view(terrain_path).substr(slash == std::string::npos ? 0 : slash + 1);
        auto stem = leaf;
        if (stem.size() > 4) {
            const auto ext = stem.substr(stem.size() - 4);
            if (ext == ".tnt" || ext == ".TNT" || ext == ".ota" || ext == ".OTA")
                stem.remove_suffix(4);
        }
        if (stem.empty() || stem.size() >= sizeof(selected.mission_name))
            return "The map name is too long.";
        std::copy(stem.begin(), stem.end(), selected.mission_name);
    }
    std::copy(metadata.kingdom.begin(), metadata.kingdom.end(), selected.kingdom);
    selected.min_wind = metadata.min_wind_speed.empty()
                            ? 100
                            : formats::tdf::parse_int(metadata.min_wind_speed.c_str());
    selected.max_wind = metadata.max_wind_speed.empty()
                            ? 2000
                            : formats::tdf::parse_int(metadata.max_wind_speed.c_str());
    selected.tidal_strength =
        static_cast<float>(formats::tdf::parse_double(metadata.tidal_strength.c_str()));
    selected.lava_world = formats::tdf::parse_int(metadata.lava_world.c_str());
    selected.no_sea_level_trigger = formats::tdf::parse_int(metadata.no_sea_level_trigger.c_str());
    selected.water_does_damage = formats::tdf::parse_int(metadata.water_does_damage.c_str());
    selected.water_damage = formats::tdf::parse_int(metadata.water_damage.c_str());
    selected.has_scenario = formats::tdf::parse_int(metadata.has_scenario.c_str());
    if (lan) {
        const auto& host = lan->host_info();
        static_assert(sizeof(selected.mission_name) >= sizeof(host.map_name));
        std::memcpy(selected.mission_name, host.map_name, sizeof(host.map_name));
        selected.after_kingdom = 1;
        if (auto error = lan->start_loading(); !error.empty())
            return error;
    }
    setup->battle_labels.load(store, language.c_str());
    if (lan) {
        lan->bind_match_services(
            setup->announcements,
            &store,
            &setup->battle_labels,
            loading_frame.width(),
            loading_frame.height()
        );
    }
    // No [Map Data] block uses the default computer profile.
    const std::string_view profile = metadata.kingdoms_map
                                         ? std::string_view{metadata.kingdoms_map->ai_profile}
                                         : std::string_view{};
    if (!set_computer_profile(selected, store, profile, setup->battle_labels.language))
        return "Computer profile path too long.";
    LoadDialog loading(
        store,
        setup->battle_labels,
        loading_frame,
        metadata.mission_name,
        setup->selected.header.kind,
        setup->info
    );
    // The map description, ground and map data have already been read.
    constexpr uint8_t complete = 100;
    ui::frontend::LoadStageMarks stages{.map = complete, .terrain = complete, .map_data = complete};
    const auto update_loading = [&] {
        loading.update(game, stages);
        if (story) {
            story->journal.root = loading.panel();
            if (story->present_loading)
                story->present_loading(loading_frame);
        }
    };
    update_loading();
    const int32_t initial_percent = loading.percent;
    if (!read_table(store, "gamedata/sidedata.tdf", setup->sides, data::defs_sides::load_text))
        return "Could not read the side definitions.";
    data::defs_sides::store(&game, &setup->sides);
    if (story) {
        if (auto error = read_chapter(*setup, *story, source, out); !error.empty())
            return error;
    } else if (!second)
        return "Missing second skirmish start.";
    if (battle) {
        if (auto error = take_room(*setup, *battle); !error.empty())
            return error;
    } else if (watch) {
        auto hooks = match_roster(*setup);
        hooks.clear_chat = [](void*, KingdomsGame& match_game) {
            ui::console::clear_message_ring(match_game);
        };
        if (auto error = session::demo::seat_players(game, setup->info, hooks, *watch);
            !error.empty())
            return error;
        setup->rules.side = setup->info[0].side;
        setup->markers.resize(watch->seats.size());
        update_loading();
        report_loading_players(loading.panel(), out);
    } else if (!story && sides) {
        const auto playable = [&game](const std::string& name) -> int32_t {
            for (int32_t i = 0; i < game.side_count; ++i) {
                const auto& side = game.sides[i];
                if (side.commander[0] && same_name(side.name, name))
                    return i;
            }
            return -1;
        };
        setup->rules.side = playable(sides->player);
        setup->rules.enemy_side = playable(sides->computer);
        if (setup->rules.side < 0)
            return "Unknown or unplayable side: " + sides->player + ".";
        if (setup->rules.enemy_side < 0)
            return "Unknown or unplayable side: " + sides->computer + ".";
    } else if (
        !story &&
        (game.side_count <= setup->rules.side || game.side_count <= setup->rules.enemy_side)
    )
        return "The two skirmish sides are missing.";
    if (!read_table(
            store, "gamedata/moveinfo.tdf", setup->movement, data::defs_movement::load_text
        ))
        return "Could not read the movement classes.";
    const defs::LoadContext context{
        .movement = &setup->movement,
        .sides = game.sides,
        .side_count = game.side_count,
        .lava_map = metadata.lava_world == "1"
    };
    auto& types = setup->types;
    const auto set =
        setup->rules.crusades_balance ? defs::UnitSet::crusades : defs::UnitSet::standard;
    if (played_profile) {
        const auto hash = oa::base::sha256::to_hex(played_profile->sim_hash);
        setup->saved_mod = oa::data::saves::SavedMod{
            played_profile->id,
            played_profile->name,
            played_profile->version,
            std::string(hash.data(), hash.size())
        };
    }
    if (live != nullptr && live->resume) {
        if (auto reason = check_saved_mod(*live->resume->get(), setup->saved_mod); !reason.empty())
            return reason;
    }
    MutatorLayerHold layers{store};
    // A recording is played with the installed units, whatever the run asks for.
    const bool play_none = no_mutators || watch;
    if (const std::string mutator_reason = mount_match_mutators(
            store, *setup, mutators, mutators_folder, seed, live, layers.hold, play_none
        );
        !mutator_reason.empty())
        return mutator_reason;
    if (!defs::load_installed(store, set, &types, &context, nullptr) || types.units.size() <= 1 ||
        types.units.size() - 1 > std::numeric_limits<uint16_t>::max())
        return "Could not load the skirmish units.";
    stages.units = complete;
    update_loading();
    if (!read_features(store, terrain, *setup))
        return "Could not load the map's feature definitions.";

    stages.features = complete;
    update_loading();

    setup->definitions.reserve(types.units.size());
    for (const auto& type : types.units)
        setup->definitions.push_back(type.def);

    auto& env = setup->env;
    // No campaign, room or recording has chosen the players of such a battle.
    const bool own_players = !story && !battle && !lan && !watch;
    open_pool(*setup, env, own_players, story != nullptr, seed);
    if (own_players)
        seat_builtin_computers(*setup, brain_match);
    const auto& map = *terrain.kingdoms;
    setup->window_width = static_cast<int32_t>(display_width);
    setup->window_height = static_cast<int32_t>(display_height);
    game.fx_pcx = setup->effect_colours.open(store, "fx", 3);
    if (!game.fx_pcx)
        return "Could not load the effect palette.";
    game.colorlogos_pcx = setup->logo_colours.open(store, "colorlogos", 4);
    if (!game.colorlogos_pcx)
        return "Could not load the side logo palette.";
    game.cursors_pcx = setup->cursor_colours.open(store, "cursors", 5);
    if (!game.cursors_pcx)
        return "Could not load the cursor palette.";
    bind_start(*setup, map);
    setup->start.seed = seed;
    setup->trace_path = trace_digest;
    setup->report = &out;
    setup->snapshot_tick = ticks;
    if ((snapshot || live) && picture &&
        picture->presenter.path() == oa::app::GroundPath::layered) {
        setup->picture = picture;
        setup->visual.damage_bars = picture->show_damage;
        if (picture->pointer) {
            setup->pointer_received = true;
            game.mouse_x = picture->pointer->first;
            game.mouse_y = picture->pointer->second;
        }
    }
    stages.move_info = complete;
    update_loading();
    out << "Loading screen: " << initial_percent << "% to " << loading.percent << "%";
    if (!loading.picture.pixels.empty())
        out << ", movie picture " << loading.picture.index + 1 << " of "
            << loading.screen.movie_frames;
    out << '\n';
    std::vector<NetworkSeat> lan_seats;
    if (!story) {
        sha::Hasher hash;
        word(hash, static_cast<uint32_t>(game.map_tiles_x));
        word(hash, static_cast<uint32_t>(game.map_tiles_y));
        word(hash, game.sea_level);
        sha::update(hash, map.heights);
        for (const auto cell : map.feature_cells)
            word(hash, cell);
        word(hash, static_cast<uint32_t>(game.units_per_player));
        word(hash, setup->rules.monarch_death);
        word(hash, setup->rules.los_on);
        word(hash, setup->rules.mapping_on);
        word(hash, setup->rules.random_start_locations);
        word(hash, setup->rules.crusades_balance);
        hash_pool(hash, *setup);
        out << (lan     ? "Network setup: "
                : watch ? "Recorded setup: "
                        : "Skirmish setup: ")
            << game.side_count << " sides, " << env.def_count - 1 << " unit types, "
            << game.feature_def_count << " feature types\n"
            << "Unit pool: " << env.unit_count << " slots, " << game.units_per_player
            << " per seat, one spare\n";
        if (battle)
            out << "Players: " << game.player_count << '\n';
        size_t ordinal = 0;
        for (const auto& player : game.players) {
            if (player.occupied == 0)
                continue;
            const auto& info = setup->info[player.player_info - 1];
            const auto& side = game.sides[info.side];
            if (watch && player.index == game.local_seat)
                continue;
            const auto* unit = defs::find_by_unitname(&types, side.commander);
            if (!unit || unit->def.id == 0 || unit->def.id >= env.def_count)
                return "Missing commander for " + std::string(side.nameprefix) + ".";
            const auto& definition = env.defs[unit->def.id];
            if (!unit->assets.movement_class.empty() && definition.movement_class == 0)
                return "Missing movement class for " + std::string(side.commander) + ".";
            char key[sizeof(KingdomsUnitDef::unitname)];
            sim::core::commands::sim_copy_unit_def_name(key, env.defs, unit->def.id);
            const auto* start = ordinal == 0 ? &first : second;
            if (ordinal >= occupied_seats) {
                const auto label = "StartPos" + std::to_string(ordinal + 1);
                if (!metadata.kingdoms_map)
                    return "Missing or invalid " + label + ".";
                const auto& markers = metadata.kingdoms_map->specials;
                const auto it = std::find_if(markers.begin(), markers.end(), [&](const auto& item) {
                    return same_name(item.special_what, label);
                });
                if (it == markers.end() || it->x < 0 || it->z < 0 ||
                    it->x >= static_cast<int32_t>(map.width) ||
                    it->z >= static_cast<int32_t>(map.height))
                    return "Missing or invalid " + label + ".";
                start = &*it;
            }
            const auto& marker = *start;
            if (battle) {
                const auto team =
                    sim::core::phases::info_alliance_mark(setup->info[player.player_info - 1]).mark;
                word(hash, team);
                out << "Player " << +player.index << ": " << player.name << ", colour "
                    << +info.colour << ", team " << +team << '\n';
            }
            sim::map::CellPoint point{};
            if (!read_marker(*setup, marker, static_cast<uint8_t>(ordinal++), point))
                return "Start marker outside the world coordinate range.";
            const int32_t x = point.x;
            const int32_t z = point.z;
            word(hash, info.side);
            word(hash, info.colour);
            word(hash, static_cast<uint32_t>(x));
            word(hash, static_cast<uint32_t>(z));
            word(hash, definition.id);
            word(hash, definition.max_damage);
            word(hash, definition.movement_class);
            const std::string_view name(key);
            sha::update(hash, {reinterpret_cast<const uint8_t*>(name.data()), name.size()});
            if (lan) {
                // The host assigns the starts while the match loads.
                lan_seats.push_back(
                    {player.index,
                     side.nameprefix,
                     std::string(name),
                     definition.id,
                     definition.max_damage}
                );
                continue;
            }
            if (watch) {
                // The recording places the players' units itself.
                out << "Recorded player " << player.name << ": " << side.name << ", colour "
                    << +info.colour << ", slots " << player.units_begin << '-' << player.units_end
                    << ", definition " << name << '\n';
                continue;
            }
            out << "Seat " << +player.index << " ("
                << (player.status == tick::seat_mode_local ? "local"
                                                           : (lan ? "remote" : "computer"))
                << ", " << side.nameprefix << "), slots " << player.units_begin << '-'
                << player.units_end << ": " << marker.special_what << " " << marker.x << ','
                << marker.z << " cells, raw XZ " << x << ',' << z << ", definition " << name << " #"
                << definition.id << ", max health " << definition.max_damage << '\n';
        }
        const auto digest = sha::to_hex(sha::finish(hash));
        out << "Setup SHA-256: " << std::string_view(digest.data(), digest.size()) << '\n';
        for (const auto& marker : setup->markers) {
            sim::map::CellPoint point{};
            if (!scenario::sim_marker_point(setup->markers, point, marker.id))
                return "Missing start marker.";
            out << "Start " << marker.id + 1
                << " ground height: " << sim::map::map_ground_height(game, env.plots, point)
                << '\n';
        }
    }
    if (live && live->resume) {
        setup->resume = std::move(live->resume);
        setup->resume_loaded = true;
        game.mission_script = 1;
        bind_resume(*setup);
    }
    if (!select_types(*setup, store, context, out))
        return "Missing commander in the match unit table.";
    if (watch) {
        if (auto error = check_recorded_names(*setup, *watch); !error.empty())
            return error;
        out << "Recorded unit names agreed.\n";
    }
    if (lan) {
        const auto content = data::content_digest::content_digests(store);
        if (auto error = lan->exchange_units(types, content); !error.empty())
            return error;
        out << "Network mission selected. Unit names agreed.\n";
    }
    ui::hud::set_hud_bounds(game, setup->play_area, display_width, display_height);
    const auto& area = setup->play_area;
    if (lan) {
        // The battle's windows sit in the middle of the play area, not of the screen.
        lan->bind_match_services(
            setup->announcements,
            &store,
            &setup->battle_labels,
            area.x2 - area.x1 + 1,
            area.y2 - area.y1 + 1
        );
    }
    if (area.x2 >= game.map_pixels_x || area.y2 >= game.map_pixels_y)
        return "The play area is larger than the map. Choose a smaller resolution.";
    if (picture && picture->drag_start) {
        const auto [x, y] = *picture->drag_start;
        if (!picture->pointer || x < area.x1 || x > area.x2 || y < area.y1 || y > area.y2)
            return "A selection drag must start in the playfield.";
    }
    out << "Play area: " << area.x2 - area.x1 + 1 << 'x' << area.y2 - area.y1 + 1 << " pixels.\n";
    if (story)
        bind_story(*setup);
    uint32_t local_slot = 0;
    const auto pending = ui_start_match_loading(*setup, out);
    if (lan) {
        if (!pending.empty() || lan->stage() != LanStage::loaded)
            return "The network match did not finish loading." + pending;
        if (auto error = report_network_starts(*setup, lan_seats, out); !error.empty())
            return error;
        const auto& script = setup->load.script_hooks.owner;
        const auto& remote = game.players[game.local_seat == 0 ? 1 : 0];
        const auto side = script.player_info(script.context, remote)->side;
        const auto id = script.type_id(script.context, game.sides[side].commander);
        sim::orders::ConstructionEnv build{};
        bind_build_completion(*setup, build.hooks);
        if (auto error = lan->exchange_commanders(build, static_cast<uint16_t>(id)); !error.empty())
            return error;
    }
    if (story) {
        auto& chapter = *setup->chapter;
        out << "Scenario: " << setup->schema.cob;
        if (chapter.image && chapter.owner) {
            out << ", " << store.file_size(setup->schema.cob) << " bytes, "
                << chapter.image->entry_points.size() << " entries, "
                << (chapter.owner->machine.program_error() ? "program error" : "program bound")
                << "\n";
        } else
            out << ", no bound program\n";
        for (const auto& seat : game.players) {
            if (!seat.occupied)
                continue;
            const auto& info = *player_info(setup.get(), seat.player_info);
            out << "Campaign seat " << +seat.index << " " << game.sides[info.side].name
                << " colour " << +info.colour << " active " << +seat.units_live << "\n";
        }
        if (pending.empty()) {
            const auto& script = setup->script.holder.script;
            out << "Map triggers: " << script.trigger_count << '\n';
            for (size_t i = 0; i < script.trigger_filled.size(); ++i) {
                if (!script.trigger_filled[i])
                    continue;
                const auto& rect = script.triggers[i];
                out << "Trigger " << i << " at " << rect.origin_x << ',' << rect.origin_z;
                if (rect.radius)
                    out << " radius " << rect.radius;
                else
                    out << " to " << rect.far_x << ',' << rect.far_z;
                out << '\n';
            }
            story->notice.clear();
        } else {
            story->notice = "Stopped at" + pending;
        }
    }
    const auto live_count = report_units(*setup, "LIVE", out);
    if (!live_count)
        return "Live unit has an invalid type or order queue.";
    if (!pending.empty()) {
        out << "Match start blocked. Units placed: " << *live_count << ".";
        if (!*live_count)
            out << " No live positions, facings or health.";
        out << '\n';
    } else if (story) {
        out << "Mission started. Live units: " << *live_count << ".\n";
    } else if (watch) {
        out << "Watching " << watch->map << " to tick " << watch->last_tick << ": "
            << watch->records.size() << " records.\n";
    } else {
        const auto& script = setup->load.script_hooks.owner;
        for (std::size_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
            const auto& seat = game.players[i];
            // Match start names every seat. A seat with no player has no commander.
            if (!seat.occupied || seat.status == 0)
                continue;
            const auto side = script.player_info(script.context, seat)->side;
            const auto id = script.type_id(script.context, game.sides[side].commander);
            if (lan && i != game.local_seat) {
                // exchange_commanders checked this slot and the completed build.
                // The first full state from its owner is still outstanding.
                if (seat.unit_limit != 1 || lan->stage() != LanStage::placed)
                    return "Missing remote commander placement.";
                out << "Remote commander built. Awaiting owner state.\n";
                continue;
            }
            const auto slot = live_type_slot(seat, setup->slots, id);
            if (i == game.local_seat)
                local_slot = slot;
            if (!slot)
                return "Missing live commander for seat " + std::to_string(i) + ".";
        }
    }
    if (setup->start.seed)
        out << "Requested match seed: " << *setup->start.seed << '\n';
    // Terrain and mission loading can both replace records named by this walk.
    setup->walk_state.bind(setup->walk);
    // A chapter runs the desktop every frame. Model redraw decisions use the
    // match's random stream even when no picture is being saved.
    // The castle check was read once at setup. It uses the same desktop output
    // as any other snapshot match, so every pump draws the software battle view.
    const bool budget_run = setup->castle_check;
    const auto output =
        snapshot || story || live ? tick::ReplayOutput::desktop : tick::ReplayOutput::simulation;
    if (pending.empty() && (output == tick::ReplayOutput::desktop || game.movie_index > 0)) {
        if (auto problem = load_battle_panels(*setup); !problem.empty())
            return problem;
    }
    const auto missing = ticks || snapshot || live ? pending_tick(*setup, output) : std::string{};
    if (snapshot && !ticks && pending.empty() && missing.empty()) {
        focus_snapshot(*setup);
        setup->hooks.list_units(setup.get());
        setup->hooks.refresh_desktop(setup.get(), 1, 1);
    }
    bool brain_done = false;
    if (ticks && pending.empty() && missing.empty()) {
        BrainMatchSources brains;
        brains.game = &setup->game;
        brains.units = setup->env.units;
        brains.unit_count = setup->env.unit_count;
        brains.defs = setup->env.defs;
        brains.def_count = setup->env.def_count;
        brains.pools = setup->pools.data();
        brains.pool_count = static_cast<int>(setup->pools.size());
        brains.queue = &setup->order_queue;
        brains.pieces = &setup->pieces;
        brains.products = setup->active_types.products;
        brains.info = setup->info;
        brains.info_count = OA_KINGDOMS_PLAYER_RECORD_COUNT;
        brains.seed = seed.value_or(1);
        brains.ticks = ticks;
        brains.map_name = std::string(map_name);
        brains.user_folder = user_folder;
        brains.battle = battle;
        brains.brain_match = brain_match;
        brains.brain_levels = brain_levels;
        bind_brain_sight(
            brains,
            brain_sees_unit,
            setup.get(),
            setup->weapons.data(),
            static_cast<int>(setup->weapons.size())
        );
        std::string brain_error;
        setup->brain_match = open_brain_match(brains, out, brain_error);
        if (!brain_error.empty())
            return brain_error;
        // The frame budget is for a seat at its unit limit. Place a mobile unit from the
        // installation on a grid until that seat is full, then time the ticks.
        if (budget_run && setup->rules.unit_modulus > 0 && setup->env.defs) {
            const int32_t want = setup->rules.unit_modulus;
            uint32_t type = 0;
            for (int32_t i = 1; i < setup->game.unit_def_count; ++i) {
                const auto& def = setup->env.defs[i];
                if (def.bmcode != 1 || (def.trait_flags & OA_KINGDOMS_TRAIT_ACCEPTED) == 0)
                    continue;
                const auto allowed = static_cast<int32_t>(def.total_allowed);
                if (allowed != -1 && allowed < want)
                    continue;
                type = static_cast<uint32_t>(i);
                break;
            }
            int32_t height = 0;
            for (const auto& unit : setup->slots) {
                if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0) {
                    height = unit.pos_y;
                    break;
                }
            }
            if (type != 0 && setup->game.map_pixels_x > 1 && setup->game.map_pixels_y > 1) {
                constexpr int32_t world = 1 << 16;
                constexpr int32_t side = 23;
                const int32_t step_x = setup->game.map_pixels_x / (side + 1);
                const int32_t step_y = setup->game.map_pixels_y / (side + 1);
                bool full = false;
                for (int32_t row = 1; row <= side && !full; ++row) {
                    for (int32_t col = 1; col <= side; ++col) {
                        const int32_t x = col * step_x * world;
                        const int32_t z = row * step_y * world;
                        if (!units::sim_place_unit(
                                setup->env,
                                setup->game.local_seat,
                                type,
                                x,
                                height,
                                z,
                                0,
                                0,
                                0,
                                0,
                                0
                            )) {
                            full = true;
                            break;
                        }
                    }
                }
            }
        }
        if (budget_run && picture && picture->input.empty()) {
            // The same arrow-key hold the campaign checks use. Each key moves one
            // attribute cell. Right, then left, so the view crosses castle.tnt
            // whichever edge it started on.
            const auto hold = [&](int32_t key, std::size_t first, std::size_t last) {
                for (std::size_t frame = first; frame <= last && frame <= ticks; ++frame) {
                    MenuEvent event{};
                    event.kind = MenuEvent::Kind::key;
                    event.key = key;
                    picture->input.emplace_back(frame, event);
                }
            };
            hold(menu_keys::right, 1, 200);
            if (ticks > 200) {
                MenuEvent release{};
                release.kind = MenuEvent::Kind::key_up;
                release.key = menu_keys::right;
                picture->input.emplace_back(201, release);
            }
            hold(menu_keys::left, 202, 400);
        }
        if (picture && !picture->input.empty()) {
            if (auto problem = open_battle_desktop(*setup, store); !problem.empty())
                return problem;
        }
        std::size_t next_input = 0;
        std::string panel_error;
        const auto advance = [&](std::size_t count) {
            std::size_t done = 0;
            while (picture && game.finish_clock < 0 && next_input < picture->input.size()) {
                const auto& [frame, event] = picture->input[next_input];
                if (frame > setup->sampled + count - done)
                    break;
                const auto wait = frame - 1 - setup->sampled;
                if (wait) {
                    const auto ran = advance_match(*setup, wait, output);
                    done += ran;
                    if (ran != wait || game.finish_clock >= 0)
                        return done;
                }
                // Drawing only the last snapshot must not leave earlier events
                // hitting terrain through a build or command button. A press that
                // follows another input in its frame also needs the panels that
                // input brought up, as a player sees them before pressing again.
                if (!next_input || picture->input[next_input - 1].first != frame ||
                    event.kind == MenuEvent::Kind::press) {
                    formats::gui::Widget root{};
                    panel_error = prepare_battle_panels(*setup, store, root);
                    if (!panel_error.empty())
                        return done;
                }
                if (event.kind == MenuEvent::Kind::key || event.kind == MenuEvent::Kind::key_up)
                    keyboard.update(event.key, event.kind == MenuEvent::Kind::key);
                BattleAction chosen = BattleAction::none;
                record_input(*setup, event);
                apply_battle_input(*setup, event, chosen);
                ++next_input;
            }
            return done + advance_match(*setup, count - done, output);
        };
        // Let the opening script make its units selectable before giving an order.
        std::size_t advanced = 0;
        if (give_orders) {
            if (story) {
                advanced = advance(1);
                if (!advanced)
                    return "The mission stopped before its first order.";
            }
            if (!issue_replay_move(*setup, local_slot, out))
                return story ? "Could not order a local unit to a movement objective."
                             : "Could not issue a movement order to the local commander.";
        }
        if (story || picture) {
            const auto moves = story ? story->moves : picture->moves;
            constexpr int32_t cell = scale * (1 << 16);
            for (const auto& move : moves) {
                if (move.tick < advanced || move.tick >= ticks || move.x > INT32_MAX / cell ||
                    move.z > INT32_MAX / cell)
                    return "Move outside the match.";
                advanced += advance(move.tick - advanced);
                if (!panel_error.empty())
                    return panel_error;
                if (game.finish_clock >= 0)
                    break;
                if (advanced != move.tick)
                    return "The match stopped before a move.";
                out << "Order after tick " << move.tick << ": ";
                // A player cannot order a unit that has died, nor attack one.
                const auto gone = [&](uint32_t slot) {
                    return slot >= setup->slots.size() ||
                           !(setup->slots[slot].flags & OA_KINGDOMS_UNIT_ALIVE) ||
                           setup->slots[slot].health <= 0;
                };
                if (gone(move.slot) || (move.target && gone(move.target))) {
                    out << "slot " << (gone(move.slot) ? move.slot : move.target) << " is gone\n";
                    continue;
                }
                auto* target = move.target && move.target < setup->slots.size()
                                   ? &setup->slots[move.target]
                                   : nullptr;
                if (target && (target->slot_index != move.target ||
                               !(target->flags & OA_KINGDOMS_UNIT_ALIVE)))
                    target = nullptr;
                const char* unit_order = move.self_destruct ? "SelfDestruct"
                                         : move.activate    ? "Activate"
                                         : move.cloak       ? "Cloak_On"
                                                            : nullptr;
                const bool issued =
                    move.target ? target && issue_ground_order(
                                                *setup,
                                                move.slot,
                                                {target->pos_x, target->pos_y, target->pos_z},
                                                out,
                                                {},
                                                nullptr,
                                                attack_mode,
                                                target
                                            )
                                : issue_ground_order(
                                      *setup,
                                      move.slot,
                                      {move.x * cell, 0, move.z * cell},
                                      out,
                                      move.build,
                                      unit_order,
                                      move.unload ? unload_mode : sim::orders::k_move_command
                                  );
                if (!issued)
                    return std::string(
                               move.self_destruct   ? "Could not self-destruct local slot "
                               : move.activate      ? "Could not activate local slot "
                               : move.cloak         ? "Could not cloak local slot "
                               : move.target        ? "Could not attack with local slot "
                               : move.unload        ? "Could not unload local slot "
                               : move.build.empty() ? "Could not move local slot "
                                                    : "Could not build with local slot "
                           ) +
                           std::to_string(move.slot) + " after tick " + std::to_string(move.tick) +
                           ".";
            }
        }
        if (give_orders && lan && advanced < network_attack_tick && ticks > network_attack_tick) {
            advanced += advance(network_attack_tick - advanced);
            if (!panel_error.empty())
                return panel_error;
            if (advanced == network_attack_tick && game.finish_clock < 0 &&
                setup->load_failure.empty() && !issue_network_attack(*setup, local_slot, out))
                return "Could not order the local monarch to attack.";
        }
        advanced += advance(ticks - advanced);
        if (!panel_error.empty())
            return panel_error;
        // Receive the peer's final update before closing both channels.
        if (lan && advanced && setup->load_failure.empty()) {
            // A match that played every tick waits for it, as each fixed step
            // does. One that ended early may have no such update to come.
            const auto stepped = setup->clock.lock_step;
            if (advanced == ticks)
                setup->clock.lock_step = 1;
            setup->hooks.dispatch_records(setup.get());
            setup->clock.lock_step = stepped;
        }
        if (!setup->load_failure.empty())
            return "Match stopped at " + std::string(setup->load_failure) + ".";
        brain_done = setup->brain_match && brain_match_ended(setup->brain_match.get());
        if (!setup->trace_failed && (advanced != setup->sampled ||
                                     (advanced != ticks && game.finish_clock < 0 && !brain_done)))
            return "The skirmish stopped before the requested tick.";
    }
    if (story && setup->sampled) {
        const auto& chapter = *setup->chapter;
        out << "Map ticks: " << chapter.map_ticks << ", trigger hits: " << chapter.trigger_hits
            << ", victory checks: " << chapter.victory_checks
            << ", defeat checks: " << chapter.defeat_checks << ".\n";
        const auto report_conditions = [&](const char* name, int32_t count, bool victory) {
            for (int32_t i = 0; i < count; ++i) {
                const auto ref = victory ? setup->end.lists.victory[i] : setup->end.lists.defeat[i];
                const auto& condition = objective_at(*setup, ref);
                out << name << " condition " << i + 1 << ": " << chapter.queries.at(ref - 1)
                    << " queries, satisfied " << condition.satisfied << ", celebrated "
                    << condition.celebrated << ".\n";
            }
        };
        report_conditions("Victory", setup->objectives.victory_count, true);
        report_conditions("Defeat", setup->objectives.defeat_count, false);
    }
    if (setup->sampled && !report_units(*setup, "FINAL", out))
        return "Live unit has an invalid type or order queue.";
    if (setup->sampled && lan)
        out << unit_digest(*setup) << '\n';
    report_move(*setup, out);
    if (setup->trace.is_open())
        setup->trace.close();
    if (setup->trace_failed || setup->trace.fail())
        return "Could not write the skirmish tick trace.";
    if (!trace_digest.empty() && !setup->sampled)
        out << "No tick trace written.\n";
    completed = pending.empty() && missing.empty() &&
                (setup->sampled == ticks || game.finish_clock >= 0 || brain_done);
    // Unit removal at shutdown can also notify the mission. Only a result
    // reached during play belongs to the player returning to the book.
    if (story && completed)
        story->victory = match_result(game);
    if (snapshot && completed && !(story && story->victory)) {
        if (picture && picture->view_unit && !setup->focused)
            return "The requested unit is not live at the snapshot tick.";
        if (auto problem = draw_battle_panels(*setup, store, picture); !problem.empty())
            return problem;
        if (!setup->leader_board.news.empty())
            out << std::exchange(setup->leader_board.news, {}) << '\n';
        auto& frame = setup->software->frame;
        out << "Battle view: " << frame.width() << 'x' << frame.height() << " at " << game.view_x
            << ',' << game.view_y << " pixels, visible units: " << game.hot_index << ".\n";
        if (setup->next_layer)
            out << "Linked shot pictures: " << setup->next_layer << ".\n";
        if (setup->drops_drawn || setup->spots_drawn)
            out << "Blood drawn: " << setup->drops_drawn << " drops, " << setup->spots_drawn
                << " ground spots.\n";
        if (setup->picture)
            setup->software->present(*setup->picture, setup->battle, map, out);
        snapshot->emplace(std::move(frame));
    }
    write_brain_match_report(setup->brain_match.get(), out);
    if (live && completed) {
        out << "Ready for play.";
    } else {
        out << "Ticks run: " << setup->sampled << " of " << ticks << ".";
        if (!setup->sampled)
            out << " No simulation digest.";
    }
    if (!pending.empty() || !missing.empty())
        out << "\nPending:" << pending << missing;
    out << '\n';
    if (!setup->mutator_loadout.empty())
        note_played_mutators(*setup, out, mutators_folder, live, !play_none && !mutators.empty());
    if (budget_run && setup) {
        namespace cache = present::terrain_cache;
        const auto& xp = cache::budget_for(cache::Platform::windows_xp);
        const auto& pi = cache::budget_for(cache::Platform::raspberry_pi_4);
        auto peak_limit = std::min(xp.peak_bytes, pi.peak_bytes);
        auto frame_limit =
            static_cast<uint64_t>(std::min(xp.frame_microseconds, pi.frame_microseconds));
        auto view_limit = static_cast<uint64_t>(
            std::min(xp.view_decode_microseconds, pi.view_decode_microseconds)
        );
        const auto number = [](const char* name) -> std::optional<uint64_t> {
            const auto text = oa::platform::environment_value(name);
            if (!text || text->empty())
                return std::nullopt;
            uint64_t value = 0;
            const auto* begin = text->data();
            const auto parsed = std::from_chars(begin, begin + text->size(), value);
            if (parsed.ec != std::errc{} || parsed.ptr != begin + text->size())
                return std::nullopt;
            return value;
        };
        if (const auto over = number("OA_CASTLE_PEAK_BYTES"))
            peak_limit = *over;
        if (const auto over = number("OA_CASTLE_FRAME_US"))
            frame_limit = *over;
        oa::platform::MemorySample sample{};
        const bool sampled =
            oa::platform::sample_process_memory(nullptr, &sample) && sample.peak_working_set != 0;
        const uint64_t peak = sampled ? sample.peak_working_set : 0;
        uint32_t live_units = 0;
        for (const auto& unit : setup->slots)
            if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0)
                ++live_units;
        std::ostringstream line;
        line << "Castle budget: peak " << peak << " slowest " << setup->slowest_tick_us << " units "
             << live_units << " cache " << setup->ground_units_live << '/'
             << setup->ground_unit_budget << " evict " << setup->ground_evictions << " pool "
             << setup->game.units_per_player << " cold " << setup->slowest_cold_us;
        out << line.str() << '\n';
        std::cout << line.str() << std::endl;
        std::string commit_text = "unknown";
#ifdef OA_ENGINE_BUILD
        {
            constexpr std::string_view build = OA_ENGINE_BUILD;
            const auto plus = build.rfind('+');
            if (plus != std::string_view::npos && plus + 1 < build.size())
                commit_text.assign(build.substr(plus + 1));
            else if (!build.empty())
                commit_text.assign(build);
        }
#endif
        std::cout << "Castle budget commit: " << commit_text << std::endl;
        for (std::size_t i = 0; i < setup->castle_picture_tick.size(); ++i) {
            if (setup->castle_picture_tick[i] == 0)
                continue;
            const auto hex = std::string_view(
                setup->castle_picture_hex[i].data(), setup->castle_picture_hex[i].size()
            );
            std::ostringstream picture_line;
            picture_line << "Castle picture " << setup->castle_picture_tick[i] << ' ' << hex;
            out << picture_line.str() << '\n';
            std::cout << picture_line.str() << std::endl;
        }
        const bool pictures =
            setup->castle_picture_tick[0] != 0 && setup->castle_picture_tick[1] != 0;
        const bool over_budget =
            !setup->castle_whole &&
            (!sampled || peak > peak_limit || setup->cached_pumps == 0 ||
             setup->slowest_tick_us > frame_limit || setup->slowest_cold_us > view_limit ||
             setup->ground_units_live == 0 ||
             setup->ground_units_live > setup->ground_unit_budget || setup->ground_evictions == 0 ||
             !pictures);
        if (over_budget) {
            std::cout << "Castle budget exceeded" << std::endl;
            return "Castle budget exceeded";
        }
    }
    if (live && completed && !(story && story->victory)) {
        setup->report = &live->report;
        live->ground = picture;
        // Only a turned camera reads map elevations. Classic frames use the match tiles.
        if (picture && picture->presenter.turned)
            live->terrain = map;
        live->state = std::move(setup);
        layers.keep = true;
    }
    return {};
}

} // namespace oa::kingdoms::app
