// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Lifetime and loading of a fixed two-seat skirmish.
#include "skirmish.hpp"

#include "load_clock.hpp"
#include "loading.hpp"
#include "match_display.hpp"
#include "menu_controls.hpp"
#include "menu_input.hpp"
#include "match_keys.hpp"
#include "match_motion.hpp"
#include "match_radar.hpp"
#include "match_terrain.hpp"
#include "terrain.hpp"
#include "oa/platform/files.hpp"
#include "match_trace.hpp"
#include "match_types.hpp"
#include "match_walk.hpp"
#include "prepare_seat.hpp"
#include "seat_picture.hpp"

#include "oa/kingdoms/core/net.hpp"
#include "oa/kingdoms/platform/options.hpp"
#include "oa/kingdoms/audio/music/tracks.hpp"
#include "oa/kingdoms/audio/sound.hpp"
#include "oa/kingdoms/data/defs_units/snapshot.hpp"
#include "oa/kingdoms/data/defs_effects/animations.hpp"
#include "oa/kingdoms/data/defs_sounds.hpp"
#include "oa/kingdoms/present/effects/match_emitters.hpp"
#include "oa/kingdoms/present/effects/render_effects_06.hpp"
#include "oa/kingdoms/present/effects/render_effects_04.hpp"
#include "oa/kingdoms/present/model/feature.hpp"
#include "oa/kingdoms/present/model/indexed_layers.hpp"
#include "oa/kingdoms/present/core/render_core_21.hpp"
#include "oa/kingdoms/present/core/render_core_04.hpp"
#include "oa/kingdoms/present/model/model_cache.hpp"
#include "oa/sim/sprite_animation.hpp"
#include "oa/kingdoms/present/model/pieces.hpp"
#include "oa/kingdoms/present/model/scene.hpp"
#include "oa/kingdoms/present/model/textures.hpp"
#include "oa/kingdoms/ui/console/labels.hpp"
#include "oa/kingdoms/ui/console/message_ring.hpp"
#include "oa/kingdoms/ui/console/startup.hpp"
#include "oa/kingdoms/ui/console/unit_commands.hpp"
#include "oa/kingdoms/ui/frontend/messages.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/kingdoms/ui/hud/unit_card.hpp"
#include "oa/kingdoms/ui/hud/playfield.hpp"
#include "oa/kingdoms/present/view/projection.hpp"
#include "oa/kingdoms/ui/hud/radar.hpp"
#include "oa/kingdoms/sim/movement/goals.hpp"
#include <cstring>
#include "oa/kingdoms/sim/orders/vtol_build.hpp"
#include "oa/kingdoms/sim/orders/ground_orders.hpp"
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
#include "oa/kingdoms/netgame/match_status/status.hpp"
#include "oa/kingdoms/netgame/records/delivery.hpp"
#include "oa/kingdoms/sim/ai/squads.hpp"
#include "oa/kingdoms/sim/scenario/mission_units.hpp"
#include "oa/base/game_math.hpp"
#include "oa/sim/ai_shared.hpp"
#include "oa/kingdoms/sim/economy/pool.hpp"
#include "oa/kingdoms/sim/map/minimap.hpp"
#include "oa/kingdoms/sim/map/paths.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/track.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"
#include "oa/kingdoms/sim/scenario/mission_end.hpp"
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
#include "oa/kingdoms/present/core/render_core_21.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/present/terrain.hpp"
#include "oa/base/text/variant_path.hpp"
#include "oa/base/sha256.hpp"
#include "oa/data/mission_bind.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/palette_sets.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/sim/features/objects.hpp"
#include "oa/kingdoms/sim/features/placement.hpp"
#include "oa/kingdoms/sim/features/update.hpp"
#include "oa/kingdoms/data/defs_features.hpp"
#include "oa/kingdoms/data/defs_movement.hpp"
#include "oa/kingdoms/data/defs_sides.hpp"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/sim/core/commands.hpp"
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/kingdoms/sim/core/mission_init.hpp"
#include "oa/kingdoms/sim/combat/trails.hpp"
#include "oa/kingdoms/sim/combat/slots.hpp"
#include "oa/kingdoms/sim/combat/shot_walk.hpp"
#include "oa/kingdoms/sim/core/pool.hpp"
#include "oa/kingdoms/sim/core/tick.hpp"
#include "oa/kingdoms/sim/visibility.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <limits>
#include <memory>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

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

// The battle room applies the favourite limit to every seat. Keep starts in
// seat order, with the local player first and the computer second.
constexpr int32_t skirmish_kind = 2;
constexpr int32_t favourite_units = 150;
constexpr int32_t timeout_seconds = 60;
constexpr KingdomsMatchSettings settings{
    .operations = 0,
    .side = 0,
    .monarch_death = OA_KINGDOMS_MONARCH_DEATH_ON,
    .unit_modulus = favourite_units,
    .multi_timeout_secs = timeout_seconds,
    .random_start_locations = 0,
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
namespace records = netgame::records;
namespace video = media::video;
namespace squads = sim::ai::squads;
constexpr std::size_t occupied_seats = 2;
constexpr int32_t scale = formats::tnt::layout::attribute_cell_pixels;
constexpr int32_t start_marker = 1;
constexpr uint32_t normal_clock_scale = 30;
constexpr std::size_t max_tail_pad = 6992;
constexpr std::size_t slot_count = pool::seat_windows * favourite_units + 1;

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

/// Keeps each instance's private points paired with its type's shared geometry.
struct MatchModel {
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
        return {state->pieces, links};
    }
};

// The game and its references live together. The unit pool uses one-based byte
// positions. Each seat owns one info slot, including the missing-player seat.
struct Setup {
    std::array<uint8_t, sizeof(KingdomsGame) + max_tail_pad> storage{};
    sim::core::phases::CycleSnapshots snapshots{};
    KingdomsPlayerInfo info[OA_KINGDOMS_PLAYER_RECORD_COUNT]{};
    KingdomsNetPlayerSetup seat_setup{};
    KingdomsGame& game;
    scenario::mission_state::Mission selected{.header = {skirmish_kind}};
    scenario::ScriptSchema schema{.header = {skirmish_kind}};
    KingdomsMatchSettings rules{settings};
    std::array<KingdomsUnit, slot_count> slots{};
    std::array<uint16_t, pool::hot_unit_bytes * favourite_units / sizeof(uint16_t)> hot{};
    static constexpr auto plot_slots =
        pool::hot_radar_bytes * favourite_units / sizeof(sim::orders::PlotMark);
    std::array<sim::orders::PlotMark, plot_slots> radar{};
    data::defs_sides::SideTable sides{};
    data::defs_movement::MovementTable movement{};
    sim::movement::ClassPassability passability{};

    struct PathStorage {
        std::vector<uint32_t> words{};
        std::vector<sim::features::ShoreGroups> sites{};
        sim::features::ShoreClusters groups{};
    };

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
    oa::audio::Mixer mixer{};
    audio::sound::SoundGate sound_gate{};
    audio::sound::PlaybackState playback{};
    audio::sound::PlaybackHooks audio_hooks{};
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
    MatchPalette effect_colours{};
    RadarRenderer radar_device{};
    present::view::ViewRadarHooks view_radar{};
    ui::hud::BattleView battle{game};
    ui::hud::DragView selection{};
    int32_t window_width{};
    int32_t window_height{};
    present::model::TextureFiles textures{};
    present::model::ModelCache geometry{};
    static constexpr auto model_count = slot_count + OA_KINGDOMS_FEATURE_ANIM_COUNT;
    std::array<present::model::BuildSlot, model_count> build_slots{};
    std::array<sim::orders::BuildSquadTable, occupied_seats> order_tables{};
    std::array<sim::ai::knowledge::SeatHooks, occupied_seats> ai_hooks{};
    sim::orders::VtolBuildHooks named_build{};
    std::array<sim::orders::BuilderTickHooks, occupied_seats> builders{};
    std::array<sim::orders::SeatSquadStore, occupied_seats> order_stores{};
    std::array<const sim::ai::knowledge::Knowledge*, occupied_seats> seat_data{};
    std::array<SeatPictureStorage, occupied_seats> picture_storage{};
    std::array<sim::orders::SeatPicture*, OA_KINGDOMS_PLAYER_RECORD_COUNT> build_pictures{};
    std::array<std::optional<sim::ai::knowledge::Knowledge>, occupied_seats> knowledge{};
    std::vector<sim::map::SearchCell> search_cells{};
    std::vector<uint32_t> touched{};
    std::array<int32_t, OA_KINGDOMS_PLAYER_COUNT> active_paths{};
    features::FeatureFiles feature_files{};
    std::size_t feature_file_count{};
    const formats::tdf::Block* wreck_section{};
    std::array<uint16_t, features::feature_table_limit> wreck_queue{};
    features::FeatureTable scenery{};
    features::FeatureHost feature_host{};
    defs::UnitTable feature_weapons{};
    units::UnitEnv env{};
    sim::combat::Announcements announcements{env};
    sim::orders::IssueOrderHooks activity{};
    sim::movement::PathHooks goals{};
    ui::console::StatusTable labels{};
    std::array<KingdomsUnit*, slot_count> candidates{};
    sim::orders::OrderQueueEnv order_queue{};
    sim::orders::OrderPieceEnv pieces{&order_queue};
    std::array<KingdomsPlayerPool, OA_KINGDOMS_PLAYER_COUNT> pools{};
    std::array<units::UnitMotion, slot_count + 1> motions{};
    std::array<int32_t, slot_count + 1> free_motions{};
    std::array<squads::SquadTable, occupied_seats> squads{};
    std::array<squads::SquadLists, occupied_seats> members{};
    static constexpr size_t member_capacity = std::bit_ceil(static_cast<size_t>(favourite_units));
    std::array<oa_ref32, occupied_seats * sim::orders::seat_squad_slots * member_capacity>
        member_slots{};
    std::array<sim::movement::Navigator, slot_count + 1> paths{};
    // A single active order per unit, two temporary entries and reserved slot zero.
    std::array<sim::orders::KingdomsOrder, slot_count + 3> nodes{};
    std::array<uint8_t, slot_count + 3> used{};
    sim::orders::OrderStore orders{nodes.data(), used.data(), static_cast<uint32_t>(nodes.size())};
    std::array<uint8_t, (slot_count + 3) * sim::orders::goal_slot_bytes> goal_bytes{};
    std::array<uint8_t, slot_count + 3> goal_used{};
    sim::orders::GoalStore goal_store{
        goal_bytes.data(), goal_used.data(), static_cast<uint32_t>(goal_used.size())
    };

    uint8_t* goal_slot(oa_ref32 token) {
        if (!token || !goal_used.at(token - 1))
            records::not_implemented("inactive movement goal");
        return goal_bytes.data() + (token - 1) * sim::orders::goal_slot_bytes;
    }

    using GoalOwner = sim::orders::OrderTarget::Owner;

    GoalOwner goal_owner(oa_ref32 token) {
        GoalOwner owner{};
        std::memcpy(&owner, goal_slot(token), sizeof owner);
        return owner;
    }

    static constexpr oa_ref32 rectangle_goal = 4;
    static constexpr oa_ref32 circle_goal = 5;

    template <class Goal>
    Goal read_goal(oa_ref32 token) {
        Goal goal{};
        static_assert(sizeof goal <= sim::orders::goal_slot_bytes);
        std::memcpy(&goal, goal_slot(token), sizeof goal);
        return goal;
    }

    template <class Goal>
    uint32_t
    store_goal(oa_ref32 token, oa_ref32 kind, sim::orders::KingdomsOrder& order, Goal& goal) {
        const GoalOwner link{kind, static_cast<oa_ref32>(&order - nodes.data())};
        static_assert(sizeof link == sizeof goal.carried);
        std::memcpy(goal.carried, &link, sizeof link);
        std::memcpy(goal_slot(token), &goal, sizeof goal);
        return token;
    }

    KingdomsUnit* ordered_commander{};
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
    TerrainLoadHooks terrain_hooks{};
    std::optional<AssetData> terrain_file{};
    sim::features::FeatureObjects feature_objects{game};
    MatchPalette ground{}, scenery_colours{};
    std::array<MatchPalette, OA_KINGDOMS_SIDE_SLOT_COUNT> model_colours{}, build_colours{};
    std::array<uint8_t, 512 * 512> model_tile{};
    present::model::ModelRefresh model_refresh{};
    int32_t texture_key{};
    std::vector<const char*> sound_names{};
    std::array<scenario::ScenarioMarker, occupied_seats> markers{};
    scenario::ActiveMapScript script{};
    outcome::EndState end{};
    outcome::EndHooks end_hooks{};
    uint8_t timed_defeat{};
    pool::GodSchedule gods{};
    video::DisplayTables display{};
    video::Countdowns timers{};
    music::MusicPlayer player{};
    std::string_view load_failure{};
    uint32_t runtime_seed{1};
    // The first 8 KiB block holds 186 whole 44-byte nodes. Each active
    // model separately owns a sentinel in its construction slot.
    std::array<effects::EnergyNode, 8192 / sizeof(effects::EnergyNode)> sparks{};
    effects::EnergyStore energy{{}, 0, {}, runtime_seed, {}};
    // The first slot is the circular list head. A new match has no live sprites.
    std::vector<effects::SpriteNode> sprite_nodes{{1, 1, {}}};
    effects::WorldSprites world_sprites{{1, sprite_nodes}, 1};
    effects::WorldEffects world_effects{game, explosions, runtime_seed};
    tick::MatchClock clock{.runtime_seed = &runtime_seed, .command_line = ""};
    tick::TickHooks hooks{};
    sim::core::walk::WalkHooks walk{};
    std::filesystem::path trace_path{};
    std::ofstream trace{};
    std::ostream* report{};
    std::size_t sampled{};
    std::size_t snapshot_tick{};
    GroundPicture* picture{};
    bool focused{};
    bool trace_failed{};
    tick::MatchStartArgs start{};
    records::StartRoster roster{};
    records::RecordSession delivery{game};
    KingdomsNetSession network{};
    records::Session session{game, network, env, info, {}};
    sim::map::PathSearch search{};
    sim::movement::SearchStores searches{};
    netgame::match_status::StatusState status{search, searches};

    defs::MissionUnits catalogue{};
    std::vector<uint8_t> snapshot_bytes{};
    defs::UnitSnapshot snapshot{};
    scenario::mission_state::SeatStore seats{};
    scenario::mission_state::EffectSteps effect_steps{};
    sim::combat::ShotPool shots{};
    sim::combat::ShotEnv shot_env{};
    sim::combat::ShotWalkHooks shot_hooks{};
    std::vector<KingdomsWeapon> weapons{};
    // Images outlive the per-unit machines. One object and one machine slot
    // per unit, and scratch room for any script the reader accepts.
    std::optional<AssetData> profile_file{};
    std::optional<AssetData> script_file{};
    std::vector<formats::cob::CobProgram> images{};
    present::model::ModelScene scene{display};
    std::array<MatchModel, model_count> models{};
    std::array<std::optional<sim::script::UnitHost>, slot_count> hosts{};
    std::array<sim::script::UnitScriptSlot, slot_count> machines{};
    std::array<const char*, formats::cob::ParseLimits{}.max_scripts> names{};
    sim::script::UnitScripts scripts{};
    uint32_t cleanup{};
    sim::features::FeatureTable features{game};
    MapFeatures map_features{feature_files, scenery, {}, features, feature_objects};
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
    std::array<std::vector<uint8_t>, occupied_seats> los{};

    Setup();
    ~Setup();
    Setup(const Setup&) = delete;
    Setup& operator=(const Setup&) = delete;
};

/// The two build labels are stored as references in the match.
constexpr std::string_view build_labels[] = {"Feb 17 2000", "17:45:38"};

KingdomsGame& allocate_match(Setup& setup) {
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

Setup::Setup() : game(allocate_match(*this)) {
    oa::audio::mixer_init(mixer);
    game.mission = 1;
    game.mission_end = 1;
    end.lists.enabled = 1;
    reset_skirmish_interface(options);
    commands.state.interface_options = &options;
    speed = std::bit_cast<sim::core::commands::GameSpeed>(options);
    video::video_set_time_scale(display, normal_clock_scale, timers, {.seconds = elapsed});
}

Setup::~Setup() {
    if (env.units)
        pool::sim_free_unit_pool(env, announcements.death);
    if (battle_map &&
        (battle_map->picture_surface || battle_map->mapped_surface || battle_map->final_surface ||
         battle_map->mapped_texture || battle_map->final_texture))
        ui::hud::release_radar_pictures(*battle_map, radar_images.setup());
    for (int32_t i = 0; i < terrain.tile_set.count; ++i) {
        auto handle = sections[static_cast<std::size_t>(i)].texture;
        software->backend.release_surface(handle);
    }
    effects::render_clear_effects_on_leave(world_sprites);
    effects::render_free_explosion_classes(explosions);
    data::defs_sounds::reset(&sounds);
    oa::audio::mixer_teardown(mixer);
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

void name_seats(Setup& setup) {
    setup.game.player_count = occupied_seats;
    const netgame::lobby::RosterHooks hooks{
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
    for (uint8_t index = 0; index < occupied_seats; ++index) {
        const auto mode = index == 0 ? tick::seat_mode_local : tick::seat_mode_remote;
        const auto side = index == 0 ? setup.rules.side : setup.rules.enemy_side;
        netgame::lobby::net_init_named_seat(
            setup.game,
            index,
            static_cast<int8_t>(mode),
            static_cast<int8_t>(side),
            nullptr,
            nullptr,
            hooks
        );
        auto& info = setup.info[index];
        info.colour = index;
        info.unit_modulus_low = static_cast<uint16_t>(setup.rules.unit_modulus);
    }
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

/// Opens the empty unit windows with the skirmish seat order.
void open_pool(Setup& setup, units::UnitEnv& env) {
    name_seats(setup);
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

/// Resolves the two fixed map starts through the same script interface as placement.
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
    queue.kind_for_name = sites.order_id;
    queue.unit_definition = sites.unit_definition;
    queue.drop_marked_orders = [](void* owner, KingdomsUnit& unit, int32_t flag) {
        sim::orders::sim_drop_order_pieces(unit, static_cast<uint32_t>(flag), match(owner).pieces);
    };
    auto& pieces = setup.pieces;
    pieces.hooks.script_by_kind = sites.order_kind;
    pieces.hooks.script_id_by_name = sites.order_id;
    pieces.choice.context = &setup;
    pieces.choice.script_index = sites.order_id;
    pieces.choice.definition_of = unit_definition;
    pieces.choice.seat_of = unit_owner;
    pieces.choice.weapon_of = sites.weapon_at;
    pieces.view = {setup.env.sight_words, setup.env.map.features, setup.env.plots};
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
        std::array<int32_t, 3> position{};
        if (point)
            position = {point->x, point->y, point->z};
        sim::orders::order_issue_built(
            script,
            gate,
            *unit,
            target,
            point ? position.data() : nullptr,
            count,
            extra,
            mode,
            rectangle,
            nullptr,
            nullptr,
            state.order_queue
        );
    };
}

oa_ref32 start_orders(void* context, KingdomsPlayer& player) {
    auto& setup = match(context);
    const auto seat = player.index;
    if (seat >= occupied_seats || &setup.game.players[seat] != &player)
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
        return ref && ref <= occupied_seats ? &match(owner).game.players[ref - 1] : nullptr;
    };
    links.table_at = [](void* owner, oa_ref32 ref) -> sim::orders::BuildSquadTable* {
        return ref && ref <= occupied_seats ? &match(owner).order_tables[ref - 1] : nullptr;
    };
    links.state_at = [](void* owner, oa_ref32 ref) -> sim::orders::SquadState* {
        const auto offset = ref - 1u;
        if (!ref || offset % sizeof(sim::orders::SquadState) != 0)
            return nullptr;
        const auto index = offset / sizeof(squads::SquadTable);
        const auto slot = offset % sizeof(squads::SquadTable) / sizeof(sim::orders::SquadState);
        return index < occupied_seats ? &match(owner).squads[index][slot] : nullptr;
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
    ai.enabled = player.status == tick::seat_mode_remote;
    ai.units_per_player = setup.rules.unit_modulus;
    ai.mission_kind = mission::campaign_kind(&setup.selected.header);
    ai.orders.context = context;
    ai.orders.sites.context = context;
    ai.orders.sites.links = links;
    ai.orders.sites.seat_pictures = setup.status.pictures;
    auto& builders = setup.builders[seat];
    builders.squad.context = context;
    builders.squad.links = links;
    ai.orders.assign_squad = builders.squad.assign_squad = setup.env.calls.assign_squad;
    builders.squad.unit_definition = unit_definition;
    ai.orders.squads = &builders.squad;
    ai.orders.unit_definition = builders.squad.unit_definition;
    auto& search = ai.orders.nearby;
    search.context = context;
    search.unit_definition = ai.orders.unit_definition;
    ai.orders.queue = builders.squad.queue = &setup.order_queue;
    ai.orders.pool = {setup.env.units, setup.env.map.units_end};
    search.unit_owner = ai.orders.unit_owner = builders.squad.unit_owner = unit_owner;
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
    search.behavior_extra = [](void* owner, const KingdomsWeapon& spell) {
        return match(owner).walk_state.melee_spell(spell.behavior);
    };
    search.weapon_range = [](void* owner, const KingdomsUnit& unit, uint32_t slot) {
        return sim::combat::sim_spell_range(match(owner).shot_env.weapons, unit, slot);
    };
    ai.orders.current_target = [](void* owner, KingdomsUnit& unit, int32_t slot) {
        return sim::combat::sim_weapon_target(
            match(owner).shot_env, unit, static_cast<uint8_t>(slot)
        );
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
        const auto& current = match(owner).builders.at(squad.table - 1).squad;
        int32_t out[3]{};
        if (!sim::orders::sim_average_squad_position(squad, out, 0, current))
            return 0;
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
    sites.build_by_name = &setup.named_build;
    sites.pieces = &setup.pieces;
    sites.map_world = &setup.env.map;
    sites.footprint = &setup.env.footprint;
    sites.order_at = [](void* owner, oa_ref32 ref) -> sim::orders::KingdomsOrder* {
        return match(owner).formations.order(ref);
    };
    bind_builder_orders(setup, sites);
    builders.build = sites;
    ai.orders.set_slot_changed =
        [](void* owner, KingdomsPlayer* player, int32_t number, int32_t value) {
            if (!player || !player->squads)
                return;
            auto& rows = match(owner).squads.at(player->index);
            auto copy = std::bit_cast<sim::orders::FormationSlots>(rows);
            sim::orders::sim_set_slot_watched(player, number, value, copy.data());
            rows = std::bit_cast<squads::SquadTable>(copy);
        };
    ai.run_squad = [](void* owner, sim::orders::BuildSquad& squad) {
        auto& active = match(owner);
        const auto index = squad.table - 1;
        auto& orders = active.ai_hooks.at(index).orders;
        auto& random = active.clock.generator;
        switch (static_cast<SquadKind>(squad.operations)) {
        case SquadKind::builder:
            sim::orders::sim_tick_builder(
                squad, active.game, random, {orders.primary, {}}, active.builders.at(index)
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
enum class ModelEmitter : oa_ref32 { inactive, construction };

/// Resolves the list head held by each live model and nodes in the shared pool.
void bind_construction(Setup& setup) {
    // Side data names each picture by file and frame. The particle pool uses
    // the animation directory shared with models and map features.
    for (int32_t i = 0; i < setup.game.side_count; ++i) {
        auto& side = setup.game.sides[i];
        if (!side.build_sparkle)
            continue;
        const auto& picture = setup.sides.assets[i].build_sparkle;
        const auto archive = setup.animations.open_taf(*setup.catalogue.files, picture.file);
        side.build_sparkle = setup.animations.find(archive, picture.frame);
    }
    auto& store = setup.energy;
    store.nodes.context = &setup;
    store.nodes.resolve = [](void* owner, oa_ref32 link) -> effects::EnergyNode& {
        auto& state = match(owner);
        if (link <= Setup::model_count)
            return state.build_slots.at(link - 1).links;
        return state.sparks.at(link - Setup::model_count - 1);
    };
    for (size_t i = setup.sparks.size(); i != 0; --i) {
        setup.sparks[i - 1].next = store.free_head;
        store.free_head = static_cast<oa_ref32>(Setup::model_count + i);
    }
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
oa_ref32 release_build_emitter(void* owner, oa_ref32 link, uint8_t flags) {
    auto& state = match(owner);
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
        return slot;
    };
    hooks.build_object =
        [](void* owner, oa_ref32 root, const formats::cob::CobProgram& image, KingdomsUnit& unit) {
            auto& state = match(owner);
            const auto slot = reserve_model(state);
            auto& definition = state.scripts.definitions[unit.def];
            const auto& assets = state.types.units.at(unit.def).assets;
            if (definition.shadow) {
                const auto archive = state.animations.open_gaf(
                    *state.catalogue.files, assets.shadow_gaf.c_str(), state.game.fx_pcx
                );
                definition.shadow = state.animations.find(archive, assets.shadow_art.c_str());
            }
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
                15,
                15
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
        release.drop_emitter = release_build_emitter;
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
        auto& state = match(owner);
        const auto file = state.animations.open_taf(*state.catalogue.files, name);
        return state.animations.find(file, name);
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
        auto& flags = match(owner).animations.sequence(link)->repeat_flags;
        set_feature_mode(flags, mode);
    };
    host.start_cursor = [](void* owner, KingdomsFeatureCursor* cursor, oa_ref32 link) {
        present::model::start_picture_cursor(*cursor, match(owner).animations.sequence(link), link);
    };
    auto& hooks = setup.feature_objects.hooks;
    hooks.create_model = setup.scripts.hooks.allocate_object;
    hooks.release_model = setup.env.calls.release_script_machine;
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

/// Reads the current seat's sight and audio gate for map and interface sounds.
audio::sound::SoundPlayback match_playback(Setup& active) {
    return {
        active.game,
        active.rules,
        active.sound_gate,
        active.playback,
        {},
        active.plots,
        active.sight_words.data(),
        active.los.at(active.game.periodic_seat).data(),
        active.audio_hooks
    };
}

int32_t register_match_sound(void* owner, const char* file) {
    auto& active = match(owner);
    return static_cast<int32_t>(data::defs_sounds::register_sound_file(
        {.game = active.game, .disabled = !active.sound_gate.armed}, file
    ));
}

/// Plays a map sound through the match gate, retaining its random draw when muted.
void play_map_sound(void* owner, int32_t category, const char* name, int32_t mode, int32_t volume) {
    auto& state = match(owner);
    audio::sound::SoundHooks sound{};
    sound.context = owner;
    sound.register_file = [](void* owner, const char* file) {
        return static_cast<uint32_t>(register_match_sound(owner, file));
    };
    sound.world =
        [](void* context, uint32_t index, int32_t priority, uint8_t repeat, int32_t level) {
            auto& active = match(context);
            const auto playback = match_playback(active);
            return audio::sound::audio_play_world_sound(
                playback, static_cast<int32_t>(index), priority, repeat, level
            );
        };
    audio::sound::audio_play_weighted_category_sound(
        state.sounds, category, name, mode, volume, state.runtime_seed, state.sound_weights, sound
    );
}

/// Uses the current view and definition storage, which can change during terrain loading.
void tick_map_features(void* owner) {
    auto& state = match(owner);
    sim::features::FeatureEvents events{state.feature_objects, state.runtime_seed};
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
    sim::features::FeatureUpdate update{events, state.features.definitions};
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
    auto& scan = update.scan;
    scan.settings = &state.rules;
    scan.los_bytes = state.los.at(state.game.periodic_seat);
    scan.sight_grid = state.sight_words;
    scan.random_state = &state.runtime_seed;
    scan.context = owner;
    scan.voices = [](void* context, oa_ref32) {
        return audio::sound::audio_available_voices(match(context).mixer);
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
    ui::console::console_set_view_seat(active.commands.state, line);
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

/// Loads the complete map into the same software display that owns the radar.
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
    active.sections.resize(section_capacity);
    const present::terrain::TerrainHooks hooks{
        .context = owner,
        .state =
            [](void* context, oa_ref32 device, int32_t selector, int32_t value) {
                software_render_property(
                    display_backend(match(context), device).record, selector, value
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
                auto& state = match(context);
                auto& backend = display_backend(state, device);
                const auto& access = backend.hooks.pixels;
                if (!palette || palette != state.terrain.tile_set.palette || !state.ground.set.ramp)
                    records::not_implemented("ground texture palette");
                const auto source = access.refer(access.context, indices.data());
                const auto colours = access.refer(access.context, state.ground.set.ramp);
                return backend.track_create(
                    format, width, height, source, static_cast<int32_t>(flags), colours
                );
            }
    };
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
        hooks
    );
    active.sections.resize(static_cast<std::size_t>(tiles.count));
}

/// Resolves the match from the current display.
Setup& display_match(void* context) {
    return match(static_cast<MatchSoftware*>(context)->owner);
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
        display.capture_layer(first, pose, at, layers.unit.pos_y >> 16, ramp, layers.lit(), cached);
    }

    /// Uses the match's runtime stream for the redraw decision.
    int32_t random() const { return oa::base::rand15::rand15_step(&active.runtime_seed); }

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
    void emitter(oa_ref32) const { records::not_implemented("unit particle emitter draw"); }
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

/// Draws one model into the active command stream at its current world anchor.
void draw_match_model(void* context, present::model::ModelView view) {
    namespace model = present::model;
    auto& active = match(context);
    auto& game = active.game;
    auto& object = view.object;
    const auto& unit = active.slots.at(object.unit - 1);
    auto& live = match_model(context, unit.script_machine);
    const auto& type = active.definitions.at(unit.def);
    const auto& side = active.scene.side(context, object.palette_slot);
    const auto index = static_cast<size_t>(&side - game.sides);
    auto& colours = model_palette(active, index);
    const auto& options = active.visual;
    auto& software = *active.software;
    const auto pixels = active.radar_images.access();
    const auto at = present::view::project_world_point(game, {unit.pos_x, unit.pos_y, unit.pos_z});
    const auto team = player_info(context, game.players[unit.seat_byte].player_info)->colour;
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
        *live.geometry,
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
        scene, mesh, cache, software.drawing(), tiles, blue, live.state->cache_owner, context
    };
    indexed.upload = [](void* owner, KingdomsModelLayer& layer, oa_ref32 palette, uint8_t packed) {
        auto& setup = match(owner);
        const auto access = setup.radar_images.access();
        const auto i = (palette >> 4) - 1;
        const auto& ramp = palette == setup.game.sides[i].palette ? setup.model_colours.at(i).set
                                                                  : setup.build_colours.at(i).set;
        if (!ramp.ramp)
            records::not_implemented("model texture palette");
        setup.software->bind_model_layer(layer, access.refer(access.context, ramp.ramp), packed);
    };
    MatchPainter painter{indexed, active, colours.set.ramp};
    model::ui_hud_draw_overlay_scene(painter, scene, active.model_refresh);
    if (active.sampled == active.snapshot_tick) {
        auto& out = *active.report;
        out << "Model slot " << unit.slot_index << " at " << at.x << ',' << at.y << " layers";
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

/// Paints the side's panel backgrounds at their native positions over the last battle frame.
std::string draw_battle_panels(Setup& setup, AssetStore& store, const GroundPicture* picture) {
    const auto& game = setup.game;
    const auto& viewer = game.players[game.periodic_seat];
    const auto side = player_info(&setup, viewer.player_info)->side;
    if (side >= game.side_count)
        return "Missing battle panel side.";
    const auto path = "guis/" + std::string(game.sides[side].nameprefix) + "ingame.gui";
    const auto file = store.read_if_present(path);
    if (!file)
        return "Could not find " + path + ".";
    auto gui = formats::gui::parse(
        {reinterpret_cast<const char*>(file->bytes.data()), file->bytes.size()}
    );
    if (!gui.ok() || gui.value->roots.size() != 1 ||
        !same_name(gui.value->roots.front().name.text, "InGameDesktop"))
        return "Could not read the desktop in " + path + ".";
    auto& root = gui.value->roots.front();
    const auto& local = game.players[game.local_seat];
    const auto units =
        std::span(setup.slots).subspan(local.units_begin, local.units_end - local.units_begin + 1);
    const bool selected = std::any_of(units.begin(), units.end(), [](const auto& unit) {
        constexpr auto mask = OA_KINGDOMS_UNIT_ALIVE | sim::orders::k_order_selected;
        return (unit.flags & (mask | sim::orders::k_order_held)) == mask;
    });
    ui::hud::InfoHooks info{};
    info.context = setup.status.hooks.context;
    info.pool = setup.status.hooks.pool;
    MenuInput::update_unit_menu(root, local, info, selected);
    auto& frame = setup.software->frame;
    PictureCache cache;
    for (auto& panel : root.children) {
        if (panel.kind != formats::gui::Kind::panel ||
            !(same_name(panel.name.text, "UnitMenu") || same_name(panel.name.text, "BottomBar")))
            continue;
        if (auto problem = draw_panel(store, panel, frame, cache); !problem.empty())
            return problem;
        *setup.report << "Panel " << panel.name.text << " at " << panel.x << ',' << panel.y
                      << " size " << panel.width << 'x' << panel.height << " state " << panel.state
                      << '\n';
        // Group coordinates are absolute. Inside a unit card the Static0
        // pictures are the bar backgrounds, independent of the unit readout.
        std::vector<formats::gui::Widget> fields;
        const auto collect = [&](auto&& self, auto& parent, bool grouped) -> void {
            for (auto& child : parent.children) {
                if (!child.enabled)
                    continue;
                if (child.kind == formats::gui::Kind::group_box)
                    self(self, child, true);
                else if (
                    child.kind == formats::gui::Kind::static_widget &&
                    (!grouped || same_name(child.name.text, "Static0"))
                )
                    fields.push_back(std::move(child));
            }
        };
        collect(collect, panel, false);
        panel.children = std::move(fields);
        if (auto drawn = draw_controls(store, panel, frame, cache); !drawn.problem.empty())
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
        const auto slot = (link - 1) / sizeof(KingdomsModelObject);
        const auto position = (link - 1) % sizeof(KingdomsModelObject);
        if (slot >= state.models.size() || !state.models[slot].state)
            return nullptr;
        auto& object = state.models[slot].state->object;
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

/// Draw features from the terrain and animation pool populated during loading.
void draw_feature(void* context, sim::map::MapPlot& plot, int32_t x, int32_t z) {
    auto& active = display_match(context);
    auto& view = active.battle;
    present::model::FeatureDraw draw{};
    draw.context = &active;
    draw.shadows = active.visual.draw_shadows != 0;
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

/// Keeps both texture layers bound to the live picture planes.
void bind_radar_textures(Setup& setup, RadarRenderer& renderer) {
    setup.software.emplace(setup.window_width, setup.window_height, setup.radar_images.access());
    setup.software->owner = &setup;
    // The match uses paired fills. Mixed shroud cells scale by the clear fraction.
    setup.software->backend.fast_fill = true;
    setup.software->bind_input(setup.battle);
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
    setup.weapons.resize(setup.types.weapons.size() + 1);
    for (std::size_t i = 0; i < setup.types.weapons.size(); ++i) {
        auto& spell = setup.weapons[i + 1];
        spell = setup.types.weapons[i].weapon;
        if (spell.behavior)
            spell.behavior = static_cast<oa_ref32>(i + 1);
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
}

/// The loader runs a full player update before either monarch is placed.
sim::movement::Navigator& ground_path(void* object) {
    auto* path = static_cast<sim::movement::Navigator*>(object);
    if (!path || path->kind != sim::movement::navigator_kind_waypoint_path)
        records::not_implemented("ground path method");
    return *path;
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

void check_motion_route(void* owner, sim::movement::Motion& motion, KingdomsUnit& unit) {
    namespace movement = sim::movement;
    auto& state = match(owner);
    movement::GroundProbe probe{
        owner,
        {state.env.units, static_cast<size_t>(state.env.unit_count)},
        state.motions,
        &state.walk.world.ground,
        grade_route,
        [](void* context, oa_ref32 group) {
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
    movement::movement_step_around_cells(
        motion,
        unit,
        *unit_definition(owner, unit),
        *unit_owner(owner, unit),
        state.game,
        ground_path(&state.paths.at(motion.navigator - 1)),
        survey
    );
}

/// Ground steering and class motion consult the same navigator, even after a
/// waypoint has been reached and removed in this tick.
void bind_waypoints(Setup& setup) {
    namespace movement = sim::movement;
    auto& world = setup.walk.world;
    world.motion.orders_when_due = check_motion_route;
    world.motion.navigator_step = [](void* owner, void* object) {
        auto& state = match(owner);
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
        return movement::path_has_waypoints(ground_path(object));
    };
    auto& steering = world.ground;
    steering.context = &setup;
    steering.scaled_speed_limit = [](void* owner, KingdomsUnit* unit, int32_t* out) {
        const auto flags = match(owner).motions.at(unit->motion - 1).flags;
        *out = sim::orders::sim_vtol_piece_extent(*unit, *unit_definition(owner, *unit), flags);
        return out;
    };
    steering.goal_present = [](void*, const movement::LiveNavigator& navigator) {
        return static_cast<int32_t>(movement::path_has_waypoints(ground_path(navigator.object)));
    };
    steering.terrain_enabled = [](void*, const movement::LiveNavigator& navigator) {
        return movement::path_is_held(ground_path(navigator.object));
    };
    steering.read_route = [](void*,
                             const movement::LiveNavigator& navigator,
                             movement::RouteSpan* out,
                             int32_t count) {
        // The second query asks for three points into an area overlapping
        // the first pair. Both queries aim from the first to the second.
        std::array<int32_t, 9> points{};
        if (count < 2 || count > 3)
            records::not_implemented("steering span");
        movement::path_expand_waypoints(ground_path(navigator.object), points.data(), count);
        out->from = {points[0], points[1], points[2]};
        out->to = {points[3], points[4], points[5]};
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
    calls.build_ids = [](void* owner, const KingdomsUnitDef& type) -> std::span<const int16_t> {
        const auto ids = build_menu(owner, type);
        // The order lookup reads the same 16-bit words as signed ids.
        return {reinterpret_cast<const int16_t*>(ids.data()), ids.size()};
    };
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

int32_t construction_order(
    Setup& state, KingdomsUnit& unit, sim::orders::KingdomsOrder& order, uint32_t flags, bool help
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
    if (!help && order.count > 0 && order.count < state.env.def_count)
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
    calls.allocate_order = [](void* owner, uint32_t bytes) {
        if (bytes != sizeof(orders::KingdomsOrder))
            records::not_implemented("construction order size");
        return &orders::order_store_take(match(owner).order_queue);
    };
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
    calls.advance_build = [](void* owner, KingdomsUnit& worker, KingdomsUnit& target, float work) {
        auto& state = match(owner);
        auto& pool = state.pools.at(unit_owner(owner, worker)->float_object - 1);
        orders::BuildTransitions transitions{};
        transitions.context = owner;
        transitions.finish =
            [](void* context, KingdomsUnit& builder, KingdomsUnit& subject, int32_t mode) {
                orders::ConstructionEnv completion{};
                bind_build_completion(match(context), completion.hooks);
                orders::sim_finish_construction(&builder, &subject, mode, completion);
            };
        return orders::sim_advance_build_remaining(
            worker, target, work, *unit_definition(owner, target), pool, transitions
        );
    };
    calls.emit_effect = [](void* owner, uint32_t machine, int32_t direction, int32_t sequence) {
        auto& active = match(owner);
        effects::EffectRecords<effects::EnergyEmitter> emitters{};
        emitters.context = owner;
        emitters.resolve = [](void* context, oa_ref32 ref) -> effects::EnergyEmitter& {
            return match(context).build_slots.at(ref - 1).emitter;
        };
        effects::EffectRecords<const KingdomsUnitDef> definitions{};
        definitions.context = owner;
        definitions.resolve = [](void* context, oa_ref32 ref) -> const KingdomsUnitDef& {
            const auto& match_state = match(context);
            return *match_state.sight.definition(context, ref);
        };
        effects::EffectRecords<const KingdomsSide> sides{};
        sides.context = owner;
        sides.resolve = [](void* context, oa_ref32 ref) -> const KingdomsSide& {
            auto& game = match(context).game;
            if (!ref || ref > static_cast<uint32_t>(game.side_count))
                records::not_implemented("construction side");
            return game.sides[ref - 1];
        };
        effects::render_emit_side_particle_burst(
            active.models.at(machine - 1).state->object,
            emitters,
            active.energy,
            definitions,
            sides,
            static_cast<uint8_t>(direction),
            static_cast<oa_ref32>(sequence)
        );
    };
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
    return help ? orders::sim_order_mobile_build(unit, order, flags, env)
                : orders::sim_order_build(unit, order, flags, env);
}

sim::orders::FormationView formation_view(Setup& state, const KingdomsUnit& unit) {
    const auto* seat = unit_owner(&state, unit);
    return {
        seat,
        seat->squads ? state.formations.movement.at(seat->index).data() : nullptr,
        unit_definition(&state, unit),
        state.formations.order(unit.node_list)
    };
}

int32_t ground_order(
    Setup& state,
    KingdomsUnit& unit,
    sim::orders::KingdomsOrder& order,
    uint32_t flags,
    bool get_built
) {
    namespace orders = sim::orders;
    orders::OrderEnv env{};
    env.random_state = state.env.draw_state;
    env.units_begin = state.env.units;
    env.units_end = state.env.map.units_end;
    env.orders = &state.orders;
    env.seats = state.order_queue.seats;
    auto& hooks = env.hooks;
    hooks.context = &state;
    hooks.named_kind = state.order_queue.hooks.kind_for_name;
    hooks.unit_definition = unit_definition;
    hooks.player_of = state.order_queue.hooks.player_from_ref;
    hooks.unit_at = state.pieces.hooks.unit_for_ref;
    hooks.order_at = [](void* owner, uint32_t ref) { return match(owner).formations.order(ref); };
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
    hooks.clear_weapon_busy = [](void* owner, KingdomsUnit& actor, uint8_t slot) {
        sim::combat::sim_clear_weapon_busy(actor, slot, {owner, clear_target});
    };
    if (get_built)
        return orders::sim_order_paralyze(env, unit, *unit_definition(&state, unit), order, flags);
    return orders::sim_order_move_ground_formation_standby(
        env, unit, *unit_definition(&state, unit), order, flags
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
    if (handles("Move_Ground"))
        return ground_order(state, *unit, order, flags, false);
    if (handles("GetBuilt"))
        return ground_order(state, *unit, order, flags, true);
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
    if (handles("MobileBuild"))
        return construction_order(state, *unit, order, flags, false);
    if (handles("HelpBuild"))
        return construction_order(state, *unit, order, flags, true);
    records::not_implemented(state.labels.labels.at(order.kind).name);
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
    queue.release_goal = [](void* owner, uint32_t goal, int32_t flag) {
        auto& state = match(owner);
        const auto kind = state.goal_owner(goal).kind;
        if (flag != 1 || (kind != Setup::rectangle_goal && kind != Setup::circle_goal))
            records::not_implemented("movement goal release");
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
        switch (state.goal_owner(goal).kind) {
        case Setup::circle_goal: {
            const auto accepted =
                movement::path_unit_in_circle(state.read_goal<movement::CircleGoal>(goal), *unit);
            if (accepted && unit == state.ordered_commander && !state.arrived)
                state.arrived = state.game.sim_tick;
            return accepted;
        }
        case Setup::rectangle_goal:
            return movement::path_unit_on_rect(state.read_goal<movement::RectGoal>(goal), *unit);
        default:
            records::not_implemented("movement goal arrival");
        }
    };
    setup.goals.goal_finished = [](void* owner, oa_ref32 goal) {
        const auto kind = match(owner).goal_owner(goal).kind;
        if (kind != Setup::rectangle_goal && kind != Setup::circle_goal)
            records::not_implemented("movement goal retention");
        return movement::path_keep_fixed_goal();
    };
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
        orders::notify_unit_callbacks(unit, match(owner).nodes, code, nullptr);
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
        namespace us = oa::sim::unit_script;
        if (callback || count < 0 || count > 4)
            records::not_implemented("indexed unit script call");
        auto script = match(owner).walk_state.unit_script(actor.script);
        const auto status = us::unit_script_call_index(
            script,
            index,
            {{a, b, c, d}, static_cast<uint32_t>(count)},
            immediate ? us::ScriptRun::immediate : us::ScriptRun::deferred
        );
        if (status == us::ScriptCallStatus::fault)
            records::not_implemented("unit script fault");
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
    queue.weapon_slot = [](void* owner, KingdomsUnit& actor) {
        return sim::combat::sim_selected_spell(actor, *unit_definition(owner, actor));
    };
    queue.motion_goal = [](void* owner, const KingdomsUnit& unit) {
        auto& state = match(owner);
        const auto navigator = state.motions.at(unit.motion - 1).navigator;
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
    announcements.calls.pieces = [](void* owner, const KingdomsUnit& unit) {
        auto& model = match(owner).models.at(unit.script_machine - 1);
        if (!model.state || !model.geometry)
            records::not_implemented("spell model");
        return model.table();
    };
    announcements.calls.weapon_target = [](void* owner, KingdomsUnit& unit, uint32_t slot) {
        return sim::combat::sim_weapon_target(match(owner).shot_env, unit, slot);
    };
    announcements.calls.aim =
        [](void* owner, oa_ref32 behavior, KingdomsUnit& unit, KingdomsWeaponSlot& slot) {
            return sim::combat::sim_aim_weapon(match(owner).announcements, behavior, unit, slot);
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
    announcements.calls.send_projectile =
        [](void* owner, uint32_t from, const sim::combat::ProjectileNotice& record) {
            const auto bytes = std::bit_cast<std::array<uint8_t, sizeof(record)>>(record);
            records::net_broadcast_record(match(owner).delivery, from, bytes);
        };
    announcements.calls.send_death =
        [](void* owner, uint32_t from, const pool::KillRecord& record) {
            const auto bytes = std::bit_cast<std::array<uint8_t, sizeof(record)>>(record);
            records::net_broadcast_record(match(owner).delivery, from, bytes);
        };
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
        auto& path = state.paths.at(ref - 1);
        if (path.kind != sim::movement::navigator_kind_waypoint_path)
            records::not_implemented("release non-ground navigator");
        sim::movement::path_release_ground_path(path, state.game, state.env.navigator_hooks);
    };
    death.clear_callbacks = [](void* owner, KingdomsUnit& unit) {
        sim::orders::sim_clear_unit_callbacks(
            match(owner).order_queue, unit, [](void* context, oa_ref32 slot, int32_t event) {
                auto& state = match(context);
                sim::orders::sim_or_child_flag(
                    state.formations.order(slot), static_cast<uint32_t>(event)
                );
            }
        );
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
    env.calls.mission_word_two = [](void* owner, KingdomsPlayer& player) {
        ui::hud::DeathTextHooks hooks{};
        hooks.context = owner;
        hooks.lookup = [](void*, const char* key) { return key; };
        hooks.post =
            [](void* context, const char* line, uint8_t kind, uint16_t code, uint8_t seat) {
                auto& active = match(context);
                const auto playback = match_playback(active);
                auto& console = active.commands.state;
                const auto* previous = console.playback;
                console.playback = &playback;
                ui::console::net_handle_chat(console, line, kind, code, seat);
                console.playback = previous;
            };
        ui::hud::ui_hud_post_death_text(player, match(owner).runtime_seed, hooks);
    };
}

void bind_player_status(Setup& setup) {
    auto& status = setup.status;
    auto& services = status.hooks;
    services.context = &setup;
    services.mission_kind = setup.hooks.session_kind;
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
    status.finish.sweep_enabled = [](void* owner) -> uint8_t {
        return skirmish_map_sweep(match(owner).script);
    };
    setup.end_hooks.context = &setup;
    setup.end_hooks.timed = [](void* owner) -> uint8_t { return match(owner).timed_defeat; };
    services.lost = [](void* owner, oa_ref32 ref) -> int32_t {
        auto& active = match(owner);
        if (ref != active.game.mission_end)
            records::not_implemented("mission end reference");
        return static_cast<int32_t>(
            outcome::sim_poll_mission_end(active.end, active.env, active.end_hooks)
        );
    };
    services.won = [](void* owner, oa_ref32 ref) -> int32_t {
        auto& active = match(owner);
        if (ref != active.game.mission_end)
            records::not_implemented("mission end reference");
        scenario::victory::Controller victory{};
        const auto& lists = active.end.lists;
        victory.enabled = lists.enabled;
        victory.scripted = lists.scripted;
        victory.won = lists.win;
        const sim::core::session::SeatInfoHooks info{
            owner, [](void* context, const KingdomsPlayer& seat) {
                return player_info(context, seat.player_info);
            }
        };
        return scenario::victory::sim_handle_game_end_check(
            victory, active.selected.header, active.game, info, {}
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

/// Binds the installed computer profile to the same filters, seats and command table as play.
void bind_profile(Setup& setup) {
    namespace profile = sim::ai::profile;
    namespace console = ui::console;
    setup.labels.register_orders();
    console::register_profile_commands(setup.commands);
    auto& commands = setup.commands.state.hooks;
    commands.context = &setup;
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
    env.motion = {setup.motions.data(), setup.free_motions.data(), capacity, capacity, setup.paths};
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
    for (std::size_t i = 0; i < occupied_seats; ++i) {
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
        storage->pool_base = 1;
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
    services.load_sounds = [](void* owner) {
        auto& active = match(owner);
        data::defs_sounds::load_sound_classes(
            *active.catalogue.files,
            active.sounds,
            {.game = active.game, .disabled = !active.sound_gate.armed}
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
            return effects::render_cull_dead_effects(
                state.emitters, state.game, &state.runtime_seed, [](void* source) {
                    return oa::base::rand15::rand15_step(static_cast<uint32_t*>(source));
                }
            );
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
        active.terrain_file = active.catalogue.files->read_if_present(path);
        if (!active.terrain_file)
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
        if (!load_match_terrain(
                active.selected,
                {},
                active.map_features,
                active.queue,
                active.clock.generator,
                active.terrain,
                active.terrain_hooks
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
        if (seat >= occupied_seats)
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
        if (player.units_begin > player.units_end || player.units_end >= active.slots.size())
            records::not_implemented("build picture unit window");
        active.seat_data[seat] = &data;
        active.status.pictures[seat] = data.picture;
        data.owned = {
            active.slots.data() + player.units_begin, active.slots.data() + player.units_end
        };
        data.pool_units = {active.env.units, active.env.map.units_end};
        data.sight.context = owner;
        data.sight.owner = [](void* context, const KingdomsUnit& unit) -> const KingdomsPlayer* {
            return unit_owner(context, unit);
        };
        data.sight.definition = unit_definition;
        data.sight.visible =
            [](void* context, const KingdomsPlayer& viewer, const KingdomsUnit& unit) -> int32_t {
            auto& state = match(context);
            const auto* def = unit_definition(context, unit);
            if (!def)
                records::not_implemented("sight definition");
            return sim::visibility::ui_hud_format_unit_number(
                state.game, viewer.index, unit, *def, state.rules, state.sight.buffers
            );
        };
    };
    setup.load.grid_hooks.release_build_picture = [](void* owner, uint8_t seat) {
        auto& active = match(owner);
        if (seat >= occupied_seats)
            records::not_implemented("build picture seat");
        sim::orders::close_seat_picture(seat, active.build_pictures.data());
        active.status.pictures[seat] = nullptr;
        active.seat_data[seat] = nullptr;
        active.knowledge[seat].reset();
        active.picture_storage[seat] = {};
    };
    setup.load.grid_hooks.alloc_squads = [](void* owner, KingdomsPlayer& player) {
        const auto seat = player.index;
        if (seat >= occupied_seats)
            records::not_implemented("squad table");
        auto& state = match(owner);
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
    env.calls.notify_placed = env.calls.notify_removed = [](void* owner, KingdomsUnit& unit) {
        match(owner).walk_state.plain_unit_event(unit);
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
        if (seat >= occupied_seats)
            records::not_implemented("squad seat");
        const auto reference = state.game.unit_array_begin +
                               static_cast<oa_ref32>(unit.slot_index * sizeof(KingdomsUnit));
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
    script.sight_buffers = &setup.sight.buffers;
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
                        }};
    setup.hooks.chase_focus = [](void* owner) {
        auto& state = match(owner);
        present::view::render_chase_focus(
            state.game, state.slots, state.shots.shots, state.runtime_seed, state.view_radar
        );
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
    named.type_id = [](void* owner, const char* name) {
        const auto& lookup = match(owner).load.script_hooks.owner;
        return static_cast<uint16_t>(lookup.type_id(lookup.context, name));
    };
    named.play_build_sound =
        [](void* owner, const char* name, int32_t priority, int32_t repeat, int32_t volume) {
            const auto playback = match_playback(match(owner));
            static_cast<void>(audio::sound::audio_play_named_sound(
                playback, name, priority, static_cast<uint32_t>(repeat), volume
            ));
        };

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
    hooks.scan_units = [](void* owner) { match(owner).formations.scan(); };
    hooks.virtual_slot = [](void* owner) {
        if (!tick_skirmish_map(match(owner).script))
            records::not_implemented("scripted map tick");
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
        const TickSample sample{
            state.game,
            state.slots,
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
    setup.world_effects.pictures.sequence = [](void* owner,
                                               oa_ref32 slot) -> const formats::gaf::Sequence& {
        const auto* picture = match(owner).animations.sequence(slot);
        if (!picture)
            records::not_implemented("world sprite sequence");
        return *picture;
    };
    setup.world_effects.hooks.context = &setup;
    setup.world_effects.hooks.settle = [](void* owner, effects::EffectPool& pool) {
        auto& state = match(owner);
        auto& cache = state.world_effects.manager->cache;
        sim::script::calls::FlyingHooks flight{};
        flight.context = owner;
        flight.effect = [](void* context,
                           effects::EffectPool&,
                           const sim::map::CellPoint& point,
                           int32_t kind,
                           int32_t light) {
            auto& world = match(context).world_effects;
            effects::render_spawn_world_effect(*world.manager, world, point, kind, light);
        };
        flight.free_surface = [](void* context, KingdomsModelLayer& layer) {
            const auto pictures = model_picture_hooks(context);
            present::core::render_release_surface(layer, nullptr, 0, pictures);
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
    hooks.tick_map_features = tick_map_features;
    bind_model_scene(setup);
    auto& visible = setup.battle.sight.effect_hooks;
    visible.context = &setup;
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
        draw_world_frame(
            state,
            frame,
            {x, y},
            elevation,
            static_cast<uint8_t>(shadow),
            fade,
            static_cast<uint32_t>(alpha)
        );
    };
    auto& battle = setup.battle.hooks;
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
        ui::hud::ui_hud_draw_selected_model(
            active.game, band, world, active.display, {.seconds = elapsed}, selection_drawing(view)
        );
    };
    battle.shroud_picture = [](void* context) -> sim::visibility::ShroudPicture& {
        auto& picture = display_match(context).terrain.shroud.picture;
        if (!picture)
            records::not_implemented("battle shroud picture");
        return *picture;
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
        if (!ref || ref > OA_KINGDOMS_PLAYER_RECORD_COUNT)
            records::not_implemented("battle player");
        return display_match(context).game.players[ref - 1];
    };
    battle.squads = [](void* context, const KingdomsPlayer& seat) -> const squads::SquadTable& {
        return display_match(context).squads.at(seat.index);
    };
    hooks.refresh_desktop = [](void* owner, int32_t draw, int32_t) {
        auto& active = match(owner);
        if (!active.software || !active.battle_map)
            records::not_implemented("battle display");
        auto& view = active.battle;
        auto& env = active.env;
        active.software->bind_view(
            view, active.terrain, active.sections, active.hot, active.play_area
        );
        if (active.software->radar != active.battle_map.get()) {
            const ui::hud::RadarLayout layout{
                active.radar_load,
                [](void* context) {
                    // The replay desktop has no captured pointer.
                    ui::hud::cancel_hud_drag(&match(context).game, 0, {});
                },
                active.sight.arm_object,
                active.sight.finish_object
            };
            ui::hud::render_set_radar_view_mode(active.game, *active.battle_map, layout);
        }
        active.software->bind_radar(view, *active.battle_map);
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
        view.tables.units = env.units;
        view.tables.unit_count = static_cast<uint32_t>(env.unit_count);
        view.tables.definitions = env.defs;
        view.tables.definition_count = static_cast<uint32_t>(env.def_count);
        view.tables.hot_ids = active.hot.data();
        view.tables.hot_capacity = static_cast<uint32_t>(active.hot.size());
        view.tables.plots = active.radar.data();
        view.tables.plot_capacity = static_cast<uint32_t>(active.radar.size());
        view.shots = active.shot_env;
        view.phases = env.phase;
        active.model_refresh.updates = 0;
        if (active.picture && active.sampled == active.snapshot_tick)
            active.software->begin_picture();
        ui::hud::ui_hud_refresh_ingame_desktop(view, draw);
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
    bind_footprint(setup);
    bind_player_status(setup);
    hooks.tick_player_status = [](void* owner, int32_t iterations, int32_t remaining) {
        auto& state = match(owner);
        netgame::match_status::net_tick_player_status(
            state.game, iterations, remaining, state.status
        );
    };
    // Local play has no downloads or remote peers. Poll the roster at the
    // loader's wait point so that the main thread can own the whole load.
    hooks.sleep = [](void* owner, uint32_t) { poll_load(match(owner).game, owner, send_roster); };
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
    game.reload_unit_defs = 1;
    defs::defs_reload_unit_fbi(game, catalogue);
    auto& env = setup.env;
    env.def_count = game.unit_def_count;
    env.map.definition_count = env.def_count;
    const map_script::MapScriptHooks& script = setup.load.script_hooks.owner;
    out << "Match types: " << env.def_count - 1;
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
    env.shots = &shots;
    setup.shot_hooks.context = &setup;
    setup.hooks.step_shots = [](void* owner) {
        auto& state = match(owner);
        sim::combat::sim_step_shot_records(state.shot_env, state.types.weapons, state.shot_hooks);
    };
    shots.calls.context = &setup;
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
    bind_construction(setup);
    bind_death(setup);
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
        const sim::script::HostServices services{owner, script_model, script_values};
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
    if (setup.script.kind != scenario::MapScriptKind::plain)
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
        (fillers && !frame.panel))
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
    constexpr int32_t loading_phase = 1;
    video::video_play_named_movie(game, loading_phase, movies);
    music::music_stop_stream(setup.player, {});
    music::music_shuffle_numbers(setup.player, nullptr, setup.runtime_seed);
    begin_load(game, setup.info, setup.roster, display_clock(setup));
    out << "Loading: " << game.players[0].name << " / " << game.players[1].name
        << ", acknowledgements " << game.loaded_ack[0] << ',' << game.loaded_ack[1] << ", gate "
        << +game.loaded_gate << '\n';
    tick::sim_time_match_load(game, setup.clock, 0, setup.start, setup.hooks);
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
        if (game.periodic_seat >= occupied_seats)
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
    map_script::place_match_starts(
        setup.script.holder, game, setup.rules, setup.clock.generator, setup.load.script_hooks.owner
    );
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
    for (const auto& slot : setup.slots) {
        word(hash, slot.slot_index);
        word(hash, slot.seat);
        word(hash, slot.seat_byte);
        word(hash, slot.flags);
    }
}

} // namespace

uint8_t skirmish_map_sweep(const sim::scenario::ActiveMapScript& script) noexcept {
    if (script.kind != scenario::MapScriptKind::plain)
        records::not_implemented("scripted map defeat");
    return 0;
}

bool tick_skirmish_map(const sim::scenario::ActiveMapScript& script) noexcept {
    // The plain script returns immediately. Scenario and COB scripts have their own handlers.
    return script.kind == sim::scenario::MapScriptKind::plain;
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

const KingdomsMatchSettings& skirmish_settings() noexcept {
    return settings;
}

static uint32_t commander_slot(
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
    return commander_slot(seat, slots, type) != 0;
}

/// The headless order uses the match's movement command and the active script table.
static bool move_commander(Setup& state, KingdomsUnit& unit, std::ostream& out) {
    namespace orders = sim::orders;
    constexpr int32_t world_pixel = 1 << 16;
    const int32_t offset =
        (unit.pos_x / world_pixel < state.game.map_pixels_x / 2 ? 64 : -64) * world_pixel;
    const int64_t x = static_cast<int64_t>(unit.pos_x) + offset;
    if (x < 0 || x > std::numeric_limits<int32_t>::max() ||
        x / world_pixel >= state.game.map_pixels_x)
        return false;
    orders::OrderPoint destination{static_cast<int32_t>(x), unit.pos_y, unit.pos_z};
    const auto height = sim::map::map_ground_height(state.game, state.env.plots, destination);
    if (height < 0)
        return false;
    destination.y = height * world_pixel;
    auto& pieces = state.pieces;
    const uint8_t kind = orders::sim_choose_order_script(
        pieces.choice,
        state.game,
        pieces.view,
        pieces.assist_mode,
        2,
        unit,
        nullptr,
        &destination,
        0
    );
    if (!kind)
        return false;
    const int32_t position[] = {destination.x, destination.y, destination.z};
    orders::order_issue_built(
        kind, 0, unit, nullptr, position, 0, 0, 0, 0, nullptr, nullptr, state.order_queue
    );
    state.ordered_commander = &unit;
    out << "MOVE slot " << unit.slot_index << " " << state.labels.labels.at(kind).name
        << " target XYZ " << position[0] << ',' << position[1] << ',' << position[2] << '\n';
    return true;
}

/// Prints the same live records at placement and after a completed replay.
static std::optional<std::size_t>
report_units(const Setup& state, const char* stage, std::ostream& out) {
    std::size_t live = 0;
    for (const auto& unit : state.slots) {
        if (!(unit.flags & OA_KINGDOMS_UNIT_ALIVE))
            continue;
        if (!unit.type_index || unit.type_index >= state.env.def_count)
            return std::nullopt;
        ++live;
        out << stage << " slot " << unit.slot_index << " "
            << state.env.defs[unit.type_index].unitname << " #" << unit.type_index << " XYZ "
            << unit.pos_x << ',' << unit.pos_y << ',' << unit.pos_z << " facing " << unit.heading
            << " health " << unit.health << '\n';
    }
    return live;
}

std::string check_skirmish(
    BattleKeyboard& keyboard,
    AssetStore& store,
    const std::string& terrain_path,
    const formats::ota::MapMetadata& metadata,
    const formats::tnt::Map& terrain,
    const formats::ota::MapMarker& first,
    const formats::ota::MapMarker& second,
    uint32_t display_width,
    uint32_t display_height,
    std::size_t ticks,
    present::surface::Frame& loading_frame,
    std::optional<present::surface::Frame>* snapshot,
    std::ostream& out,
    bool& completed,
    std::optional<uint32_t> seed,
    const std::filesystem::path& trace_digest,
    bool give_orders,
    GroundPicture* picture
) {
    completed = false;
    if (!metadata.has_scenario.empty() && metadata.has_scenario != "0")
        return "A scripted map cannot use fixed skirmish starts.";
    auto setup = std::make_unique<Setup>();
    setup->walk_state.keyboard = &keyboard;
    auto& game = setup->game;
    auto& selected = setup->selected;
    if (terrain_path.size() >= sizeof(selected.strings[1]) ||
        metadata.kingdom.size() >= sizeof(selected.kingdom))
        return "The map or kingdom name is too long.";
    std::copy(terrain_path.begin(), terrain_path.end(), selected.strings[1]);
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
    LoadDialog loading(store, loading_frame, metadata.mission_name, setup->selected.header.kind);
    // The map description, ground and map data have already been read.
    constexpr uint8_t complete = 100;
    ui::frontend::LoadStageMarks stages{.map = complete, .terrain = complete, .map_data = complete};
    loading.update(game, stages);
    const int32_t initial_percent = loading.percent;
    if (!read_table(store, "gamedata/sidedata.tdf", setup->sides, data::defs_sides::load_text))
        return "Could not read the side definitions.";
    data::defs_sides::store(&game, &setup->sides);
    if (game.side_count <= setup->rules.enemy_side)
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
    if (!defs::load_installed(store, set, &types, &context, nullptr) || types.units.size() <= 1 ||
        types.units.size() - 1 > std::numeric_limits<uint16_t>::max())
        return "Could not load the skirmish units.";
    stages.units = complete;
    loading.update(game, stages);
    if (!read_features(store, terrain, *setup))
        return "Could not load the map's feature definitions.";

    stages.features = complete;
    loading.update(game, stages);

    setup->definitions.reserve(types.units.size());
    for (const auto& type : types.units)
        setup->definitions.push_back(type.def);

    auto& env = setup->env;
    open_pool(*setup, env);
    const auto& map = *terrain.kingdoms;
    setup->window_width = static_cast<int32_t>(display_width);
    setup->window_height = static_cast<int32_t>(display_height);
    game.fx_pcx = setup->effect_colours.open(store, "fx", 3);
    if (!game.fx_pcx)
        return "Could not load the effect palette.";
    bind_start(*setup, map);
    setup->start.seed = seed;
    setup->trace_path = trace_digest;
    setup->report = &out;
    setup->snapshot_tick = ticks;
    if (snapshot && picture && picture->presenter.draw)
        setup->picture = picture;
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
    stages.move_info = complete;
    loading.update(game, stages);
    out << "Loading screen: " << initial_percent << "% to " << loading.percent << "%";
    if (!loading.picture.pixels.empty())
        out << ", movie picture " << loading.picture.index + 1 << " of "
            << loading.screen.movie_frames;
    out << '\n';
    out << "Skirmish setup: " << game.side_count << " sides, " << env.def_count - 1
        << " unit types, " << game.feature_def_count << " feature types\n"
        << "Unit pool: " << env.unit_count << " slots, " << game.units_per_player
        << " per seat, one spare\n";
    for (const auto& player : game.players) {
        if (player.occupied == 0)
            continue;
        const auto& info = setup->info[player.player_info - 1];
        const auto& side = game.sides[info.side];
        const auto* unit = defs::find_by_unitname(&types, side.commander);
        if (!unit || unit->def.id == 0 || unit->def.id >= env.def_count)
            return "Missing commander for " + std::string(side.nameprefix) + ".";
        const auto& definition = env.defs[unit->def.id];
        if (!unit->assets.movement_class.empty() && definition.movement_class == 0)
            return "Missing movement class for " + std::string(side.commander) + ".";
        char key[sizeof(KingdomsUnitDef::unitname)];
        sim::core::commands::sim_copy_unit_def_name(key, env.defs, unit->def.id);
        const auto& marker = player.index == 0 ? first : second;
        sim::map::CellPoint point{};
        if (!read_marker(*setup, marker, player.index, point))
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
        out << "Seat " << +player.index << " ("
            << (player.status == tick::seat_mode_local ? "local" : "computer") << ", "
            << side.nameprefix << "), slots " << player.units_begin << '-' << player.units_end
            << ": " << marker.special_what << " " << marker.x << ',' << marker.z
            << " cells, raw XZ " << x << ',' << z << ", definition " << name << " #"
            << definition.id << ", max health " << definition.max_damage << '\n';
    }
    const auto digest = sha::to_hex(sha::finish(hash));
    out << "Setup SHA-256: " << std::string_view(digest.data(), digest.size()) << '\n';
    for (const auto& marker : setup->markers) {
        sim::map::CellPoint point{};
        if (!scenario::sim_marker_point(setup->markers, point, marker.id))
            return "Missing start marker.";
        out << "Start " << marker.id + 1
            << " ground height: " << sim::map::map_ground_height(game, env.plots, point) << '\n';
    }
    if (!select_types(*setup, store, context, out))
        return "Missing commander in the match unit table.";
    ui::hud::set_hud_bounds(game, setup->play_area, display_width, display_height);
    const auto& area = setup->play_area;
    out << "Play area: " << area.x2 - area.x1 + 1 << 'x' << area.y2 - area.y1 + 1 << " pixels.\n";
    uint32_t local_slot = 0;
    const auto pending = ui_start_match_loading(*setup, out);
    const auto live = report_units(*setup, "LIVE", out);
    if (!live)
        return "Live unit has an invalid type.";
    if (!pending.empty()) {
        out << "Match start blocked. Units placed: " << *live << ".";
        if (!*live)
            out << " No live positions, facings or health.";
        out << '\n';
    } else {
        const auto& script = setup->load.script_hooks.owner;
        for (std::size_t i = 0; i < occupied_seats; ++i) {
            const auto& seat = game.players[i];
            if (!seat.occupied)
                return "Missing skirmish seat " + std::to_string(i) + ".";
            const auto side = script.player_info(script.context, seat)->side;
            const auto id = script.type_id(script.context, game.sides[side].commander);
            const auto slot = commander_slot(seat, setup->slots, id);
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
    const auto output = snapshot ? tick::ReplayOutput::desktop : tick::ReplayOutput::simulation;
    const auto missing = ticks || snapshot ? pending_tick(*setup, output) : std::string{};
    if (snapshot && !ticks && pending.empty() && missing.empty()) {
        focus_snapshot(*setup);
        setup->hooks.list_units(setup.get());
        setup->hooks.refresh_desktop(setup.get(), 1, 1);
    }
    if (ticks && pending.empty() && missing.empty()) {
        if (give_orders &&
            (!local_slot || !move_commander(*setup, setup->slots.at(local_slot), out)))
            return "Could not issue a movement order to the local commander.";
        const tick::TickRecords records{&env, &setup->walk, &setup->queue, &setup->sight};
        const auto advanced = tick::pump_local_ticks(
            game, setup->clock, setup->speed, records, setup->hooks, ticks, output
        );
        if (!setup->trace_failed && (advanced != ticks || advanced != setup->sampled))
            return "The skirmish stopped before the requested tick.";
    }
    if (setup->sampled && !report_units(*setup, "FINAL", out))
        return "Live unit has an invalid type.";
    if (const auto* unit = setup->ordered_commander) {
        out << "MOVE slot " << unit->slot_index << " final XYZ " << unit->pos_x << ','
            << unit->pos_y << ',' << unit->pos_z;
        if (setup->arrived)
            out << " arrived at tick " << *setup->arrived;
        else
            out << " has not reached the goal";
        out << '\n';
    }
    if (setup->trace.is_open())
        setup->trace.close();
    if (setup->trace_failed || setup->trace.fail())
        return "Could not write the skirmish tick trace.";
    if (!trace_digest.empty() && !setup->sampled)
        out << "No tick trace written.\n";
    completed = pending.empty() && missing.empty() && setup->sampled == ticks;
    if (snapshot && completed) {
        if (picture && picture->view_unit && !setup->focused)
            return "The requested unit is not live at the snapshot tick.";
        if (auto problem = draw_battle_panels(*setup, store, picture); !problem.empty())
            return problem;
        auto& frame = setup->software->frame;
        out << "Battle view: " << frame.width() << 'x' << frame.height() << " at " << game.view_x
            << ',' << game.view_y << " pixels, visible units: " << game.hot_index << ".\n"
            << "Not drawn: ";
        out << "command buttons, unit cards and messages.\n";
        if (setup->picture)
            setup->software->present(*setup->picture, setup->battle, map, out);
        snapshot->emplace(std::move(frame));
    }
    out << "Ticks run: " << setup->sampled << " of " << ticks << ".";
    if (!setup->sampled)
        out << " No simulation digest.";
    if (!pending.empty() || !missing.empty())
        out << "\nPending:" << pending << missing;
    out << '\n';
    return {};
}

} // namespace oa::kingdoms::app
