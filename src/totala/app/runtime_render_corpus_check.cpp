// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// --check-render-corpus FILE: renders representative Total Annihilation
// default-view scenes at 640x480 and 1280x1024 (zoom 1) in Software and in
// Full 3D's default view (Full tier), compares each scene's world and frames
// with the digests pinned in the manifest, and holds what the two frames show
// differently to the limits and ceilings of render_corpus_rules.hpp.

#include "match_models.hpp"
#include "oa/app/runtime.hpp"
#include "presentation_interpolation.hpp"
#include "render_corpus_rules.hpp"
#include "runtime_check_support.hpp"
#include "ta_render_profile.hpp"

#include "oa/platform/files.hpp"
#include "oa/sim/effect_particles.hpp"
#include "oa/sim/feature_runtime.hpp"
#include "oa/sim/unit_spawn/spawn_runtime.hpp"
#include "oa/ui/console/game_fields.hpp"
#include "oa/ui/engine_settings.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <iomanip>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {

namespace {

namespace corpus = oa::app::render_corpus;
namespace effects = oa::sim::effect_particles;
namespace features = oa::sim::feature_runtime;
namespace settings = oa::ui::engine_settings;
namespace visibility = oa::ui::console::visibility_flag;
namespace wr = oa::present::world_renderer;
using FrameSurface = oa::ui::frontend_renderer::Surface;

/// Exit code when the machine lacks memory or capability for the Full tier.
constexpr int kSkippedExitCode = 77;
/// Corpus resolutions, at zoom 1.
constexpr std::array<std::pair<int32_t, int32_t>, 2> kCorpusSizes{{
    {640, 480},
    {1280, 1024},
}};
/// Aircraft hover height above terrain for the land shadows scene.
constexpr int32_t kAircraftAltitude = 96;
/// Open water around the ships' site, in cells each way, and its least depth.
constexpr int32_t kSeaSiteCells = 10;
constexpr int32_t kSeaLeastDepth = 12;
/// The tank that leaves the burning wreck stands this far east and south of the
/// commander, in map pixels, and the tank blown up beside it this much further
/// east, clear of the wreck.
constexpr int32_t kWreckEast = 60;
constexpr int32_t kWreckSouth = 70;
constexpr int32_t kBlastApart = 130;
/// Ticks the wreck has smoked when the second tank blows up, and ticks its
/// explosion has burned in the frame.
constexpr int kWreckSmokeTicks = 60;
constexpr int kExplosionLeadTicks = 5;
/// How far from a tank's site its wreck or explosion may lie, in map pixels.
constexpr int32_t kSiteReach = 32;
/// Ticks a tree has burned in the frame.
constexpr int kFeatureBurnTicks = 20;
/// Tick the building under construction is shown at, part built.
constexpr int kConstructionTick = 150;
/// The part of the way from the tick before to the scene's tick a frame shows.
constexpr float kShownAlpha = 0.0F;
/// Low model light direction for the dark volcanic map scene.
constexpr int32_t kDarkLightX = -10;
constexpr int32_t kDarkLightY = -15;
constexpr int32_t kDarkLightZ = -10;

/// Throws a formatted render corpus check error.
///
/// @param what description of the failure
[[noreturn]] void fail_corpus(const std::string& what) {
    throw std::runtime_error("render corpus check: " + what);
}

/// Checks a condition and throws fail_corpus when false.
///
/// @param ok condition that must hold
/// @param what description of the failure
void require_corpus(bool ok, const std::string& what) {
    if (!ok)
        fail_corpus(what);
}

/// Formats a 64-bit simulation state hash as 16 lowercase hex characters.
///
/// @param value hash value
/// @return 16-character hexadecimal string
[[nodiscard]] std::string hex64(uint64_t value) {
    std::ostringstream oss;
    oss << std::hex << std::setfill('0') << std::setw(16) << value;
    return oss.str();
}

/// Finds a pinned entry matching `(scene, width, height)`, or nullptr.
///
/// @param rows loaded manifest rows
/// @param scene scene identifier
/// @param width frame width
/// @param height frame height
/// @return matching entry or nullptr
[[nodiscard]] const corpus::PinnedScene* find_pinned(
    const std::vector<corpus::PinnedScene>& rows,
    std::string_view scene,
    int32_t width,
    int32_t height
) noexcept {
    for (const auto& row : rows)
        if (row.scene == scene && row.width == width && row.height == height)
            return &row;
    return nullptr;
}

/// One prepared corpus scene: the tick it is shown at and what the view centres on.
struct PreparedScene {
    std::string name{};
    uint32_t tick{};
    int32_t focus_x{};
    int32_t focus_z{};
};

/// Tells whether a point lies near a place on the map.
///
/// @param point the point, 16.16
/// @param x the place's map column
/// @param z its map row
/// @return true within kSiteReach map pixels each way
template <typename Point>
[[nodiscard]] bool near_site(const Point& point, int32_t x, int32_t z) noexcept {
    return std::abs((point.x >> 16) - x) <= kSiteReach &&
           std::abs((point.z >> 16) - z) <= kSiteReach;
}

/// A feature's anchor cell and the map pixel in the middle of its footprint.
struct FeatureSite {
    int32_t cell_x{};
    int32_t cell_z{};
    int32_t x{};
    int32_t z{};
};

/// Finds the feature nearest a place that fire lights and that has pictures
/// of its burning.
///
/// @param world the match's map
/// @param x the place's map column
/// @param z its map row
/// @return the feature, or nothing on a map without one
[[nodiscard]] std::optional<FeatureSite>
nearest_burnable(const oa::World& world, int32_t x, int32_t z) {
    std::optional<FeatureSite> found;
    int64_t nearest = 0;
    for (int32_t row = 0; row < world.game.map_height; ++row) {
        for (int32_t column = 0; column < world.game.map_width; ++column) {
            const oa::MapPlot& plot = *oa::world_plot(&world, column, row);
            if (plot.feature >= world.feature_def_count ||
                (plot.flags & OA_PLOT_FLAG_ANIMATING_FEATURE) != 0)
                continue;
            const oa::FeatureDef& def = world.feature_defs[plot.feature];
            if ((def.flags & OA_FEATURE_FLAG_SPRITE) == 0 ||
                (def.flags & OA_FEATURE_FLAG_FLAMABLE) == 0 || def.seq_name_burn == 0)
                continue;
            const FeatureSite site{
                column,
                row,
                column * OA_MAP_CELL_PIXELS + def.footprint_x * OA_MAP_CELL_PIXELS / 2,
                row * OA_MAP_CELL_PIXELS + def.footprint_z * OA_MAP_CELL_PIXELS / 2
            };
            const int64_t across = site.x - x;
            const int64_t down = site.z - z;
            const int64_t distance = across * across + down * down;
            if (!found || distance < nearest) {
                found = site;
                nearest = distance;
            }
        }
    }
    return found;
}

/// Tells whether a sprite of a list reaches the battlefield shown.
///
/// @param sprite the sprite
/// @param field the battlefield
/// @return false for one wholly outside it
[[nodiscard]] bool sprite_shown(const SpriteDraw& sprite, const corpus::FrameArea& field) noexcept {
    if (sprite.frame == nullptr)
        return false;
    const SceneRect rect = sprite_scene_rect(sprite, 1.0F);
    return rect.left < field.width && rect.right > 0 && rect.top < field.height && rect.bottom > 0;
}

/// Returns where a frame shows the particles of one effect layer.
///
/// @param world the match's effects
/// @param layer the layer
/// @param models the models the frame was drawn with
/// @return the places, as the frame's planner worked them out
[[nodiscard]] std::vector<oa::FixedVec3>
shown_particles(const effects::EffectWorld& world, uint16_t layer, const MatchModels& models) {
    struct Visit {
        uint32_t batch{};
        std::vector<oa::FixedVec3> places{};
    } visit{models.presentation.batch};

    effects::draw_layer(world, layer, &visit, [](void* context, const effects::ParticleDraw& item) {
        auto& into = *static_cast<Visit*>(context);
        into.places.push_back(
            point_along_step(item.position, item.motion, into.batch, tick_fraction(kShownAlpha))
        );
    });
    return std::move(visit.places);
}

/// Tells whether a place is one of a list's.
///
/// @param places the list
/// @param place the place
/// @return true when the list holds it
[[nodiscard]] bool holds_place(
    const std::vector<oa::FixedVec3>& places, const oa::present::scene::FixedPoint& place
) noexcept {
    return std::any_of(places.begin(), places.end(), [&place](const oa::FixedVec3& at) {
        return at.x == place.x && at.y == place.y && at.z == place.z;
    });
}

/// Tells whether a frame draws a particle of an effect layer as a square on
/// the battlefield.
///
/// @param world the match's effects
/// @param layer the layer
/// @param models the models and the list of the frame
/// @return true when it draws one
[[nodiscard]] bool
draws_particle(const effects::EffectWorld& world, uint16_t layer, const MatchModels& models) {
    const auto places = shown_particles(world, layer, models);
    const WorldDrawList& draws = models.draws;
    // The planner adds each square with the particle it shows.
    for (std::size_t i = 0; i < draws.squares.size() && i < draws.spatial_particles.size(); ++i) {
        const SquareDraw& square = draws.squares[i];
        if (square.left < square.right && square.top < square.bottom &&
            holds_place(places, draws.spatial_particles[i].position))
            return true;
    }
    return false;
}

} // namespace

int Runtime::check_render_corpus() {
    using settings::HardwareAcceleration;
    if (const auto missing = check_tiers_missing(); !missing.empty()) {
        std::cout << "render corpus check: skipped: " << missing << "\n";
        return kSkippedExitCode;
    }

    const std::filesystem::path manifest_path =
        oa::platform::path_from_utf8(options_.check_render_corpus);
    const std::vector<corpus::PinnedScene> pinned = corpus::load_pinned_scenes(manifest_path);

    const char* raw_driver = SDL_GetRendererName(sdl_.renderer);
    const std::string driver = raw_driver != nullptr ? raw_driver : "unknown";
    const bool software_card = driver == "software";
    std::cout << "render corpus check: SDL renderer driver=" << driver << " ("
              << (software_card ? "SDL software renderer" : "hardware graphics card") << ")\n";

    const PresentedCheck window(*this);

    // The rest the check changes goes back on any exit path.
    struct RestoreGuard {
        Runtime& runtime;
        bool shift_held{};
        std::optional<uint32_t> seed{};
        oa::present::ModelPolicy lighting{};
        settings::EngineSettings saved_settings{};

        ~RestoreGuard() {
            runtime.shift_held_by_check_ = shift_held;
            runtime.options_.seed = seed;
            runtime.render_profile().model = lighting;
            try {
                runtime.apply_engine_settings(saved_settings);
            } catch (...) {
            }
        }
    } restore{
        *this, shift_held_by_check_, options_.seed, render_profile().model, engine_settings()
    };

    const auto apply_classic_settings = [&](HardwareAcceleration level) {
        settings::EngineSettings chosen = engine_settings();
        chosen.hardware_acceleration = level;
        chosen.weapon_lighting = 0;
        chosen.nanolathe_lighting = 0;
        chosen.wreck_glow = 0;
        chosen.heat_distortion = 0;
        chosen.water_ripples = 0;
        chosen.coastal_waves = 0;
        chosen.underwater_shimmer = 0;
        chosen.naval_reflections = 0;
        chosen.explosion_flash = settings::ExplosionFlash::off;
        chosen.fog_of_war = settings::FogOfWar::classic;
        chosen.new_unit_shadows = false;
        chosen.anti_aliasing = settings::AntiAliasing::off;
        chosen.modern_fonts = false;
        chosen.show_keys_on_buttons = false;
        chosen.smooth_motion = false;
        chosen.lighter_far_units = false;
        apply_engine_settings(chosen);
        switch_check_tier(level);
    };

    const auto resize_window = [&](int32_t width, int32_t height) {
        window.resize(width, height);
        apply_output_mode();
        require_corpus(
            match_layout_.width == width && match_layout_.height == height,
            "match layout did not resize to " + std::to_string(width) + "x" + std::to_string(height)
        );
    };

    const auto start_skirmish_map = [&](std::string_view map_name, uint32_t seed) {
        leave_match();
        load(Screen::main_menu);
        shift_held_by_check_ = false;
        render_profile().model = default_model_policy();
        options_.seed = seed;
        // Load in Full so the loading screen builds and uploads terrain pages.
        apply_classic_settings(HardwareAcceleration::full);
        window.resize(640, 480);

        require_corpus(
            seat_two_people(map_name), "cannot play two seats on \"" + std::string(map_name) + "\""
        );
        apply_skirmish_players();
        if (match_ && !altitude_sight_blocked_)
            enter_match_view();
        require_corpus(
            screen_ == Screen::match && match_ && selected_tnt_,
            "match did not start on \"" + std::string(map_name) + "\""
        );
        // The pinned world digests count the commander's selection mark.
        select_run_commander();
        apply_classic_settings(HardwareAcceleration::full);
        set_presentation_alpha(kShownAlpha);
    };

    const auto find_local_commander = [&]() -> uint16_t {
        for (const auto& slot : match_->world().slots) {
            if (slot.unit_index != 0 && slot.unit != nullptr && slot.record.type_index != 0 &&
                slot.record.owner_index == match_local_player_)
                return slot.unit_index;
        }
        fail_corpus("no local commander found");
    };

    // A unit's whole map pixels across and down.
    const auto unit_place = [&](uint16_t unit) {
        const auto& position = match_->world().slots[unit].unit->position;
        return std::pair{
            static_cast<int32_t>(position[0] >> 16), static_cast<int32_t>(position[2] >> 16)
        };
    };

    // Holds an aircraft at its altitude above the ground or the sea under it.
    const auto hold_altitude = [&](uint16_t unit) {
        const auto [x, z] = unit_place(unit);
        const int32_t ground = std::max(
            match_->map_height(static_cast<uint32_t>(x) << 16U, static_cast<uint32_t>(z) << 16U),
            static_cast<int32_t>(match_->state().game.sea_level)
        );
        const uint32_t height = static_cast<uint32_t>(ground + kAircraftAltitude) << 16U;
        match_->world().slots[unit].unit->position[1] = height;
        if (oa::Unit* record = oa::world_unit_at(&match_->state(), unit); record != nullptr)
            record->position.y = static_cast<int32_t>(height);
    };

    // Deals a tank its last hit: a light one leaves a wreck, a heavy one blows it apart.
    const auto destroy = [&](uint16_t unit, int32_t damage) {
        auto& slot = match_->world().slots[unit];
        slot.unit->health = 1;
        slot.unit->previous_health_percent = 0;
        match_->apply_damage_event(slot, nullptr, static_cast<int16_t>(damage), 1, 0);
    };

    const auto step_ticks = [&](int count) {
        auto& player = match_->world().players[match_local_player_];
        for (int i = 0; i < count; ++i) {
            player.metal = player.metal_cap;
            player.energy = player.energy_cap;
            step_match_simulation();
            require_corpus(match_->fault() == nullptr, "simulation raised a fault while stepping");
        }
    };

    const auto capture_presented = [&](const std::string& tag, int32_t width, int32_t height) {
        renderer::Surface frame = presented_check_frame();
        require_corpus(
            frame.width == static_cast<uint32_t>(width) &&
                frame.height == static_cast<uint32_t>(height),
            tag + ": the frame was not read back at the window's size"
        );
        return frame;
    };

    const std::filesystem::path report_directory = "local/reports";
    std::vector<std::string> all_failures;
    std::size_t scenes_checked = 0;

    // Throws when a frame's draw list lacks what its scene is there to show.
    using ContentCheck = std::function<void(const WorldDrawList&, const corpus::FrameArea&)>;

    // Captures Software and Full 3D at both corpus resolutions for the active match.
    const auto verify_scene = [&](const PreparedScene& scene, const ContentCheck& assert_content) {
        const uint32_t current_tick = match_->simulation().tick;
        require_corpus(
            current_tick == scene.tick,
            scene.name + ": expected tick " + std::to_string(scene.tick) + ", got " +
                std::to_string(current_tick)
        );
        const std::string world_hash = hex64(brain_lab_match_digest());

        for (const auto& [width, height] : kCorpusSizes) {
            const std::string tag =
                scene.name + " " + std::to_string(width) + "x" + std::to_string(height);
            resize_window(width, height);
            match_zoom_ = match_zoom_target_ = 1.0F;
            set_presentation_alpha(kShownAlpha);
            set_camera_position(
                scene.focus_x - visible_map_width() / 2, scene.focus_z - visible_map_height() / 2, 0
            );
            settle_resource_readout();
            const corpus::FrameArea field{
                match_layout_.left,
                match_layout_.top,
                match_layout_.battlefield_width(),
                match_layout_.battlefield_height(),
            };

            // 1. The Software frame, and what its models cover.
            apply_classic_settings(HardwareAcceleration::off);
            const renderer::Surface sw_frame = capture_presented(tag, width, height);
            MatchModels& models = match_models();
            assert_content(models.draws, field);
            const auto key = check_support::colour_outside_palette(models);
            const auto models_drawn = [&](bool shadows) {
                return check_support::draw_models_alone(
                    models,
                    match_palette_,
                    static_cast<uint32_t>(field.width),
                    static_cast<uint32_t>(field.height),
                    key,
                    shadows
                );
            };
            const std::vector<uint8_t> model_flags =
                corpus::mark_models(models_drawn(false), models_drawn(true), key);

            const std::vector<std::size_t> order_marks =
                shift_held_by_check_ ? see_through_order_marks() : std::vector<std::size_t>{};

            // 2. The Full 3D default-view frame (Full tier).
            apply_classic_settings(HardwareAcceleration::full);
            const renderer::Surface full_frame = capture_presented(tag, width, height);
            require_corpus(full_frame_drawn(), tag + ": the Full tier did not draw the frame");
            const WorldDrawList& draws = models.draws;
            assert_content(draws, field);

            std::vector<uint8_t> pixel_flags =
                corpus::classify_battlefield_pixels(draws, fog_grid_, field, model_flags);
            // The marks at the orders' ends are mixed over the drawn field.
            for (const std::size_t mark : order_marks)
                pixel_flags.at(mark) |= corpus::kPixelBlend;
            std::vector<std::array<uint8_t, 3>> line_colours;
            for (const auto& draw : draws.draws) {
                if (draw.kind != WorldDrawKind::line && draw.kind != WorldDrawKind::selection_line)
                    continue;
                const LineDraw& line = draws.lines[draw.index];
                const std::array<uint8_t, 3> rgb = line.color;
                if (std::find(line_colours.begin(), line_colours.end(), rgb) == line_colours.end())
                    line_colours.push_back(rgb);
            }
            const corpus::FrameComparison cmp = corpus::compare_corpus_frames(
                sw_frame,
                full_frame,
                field,
                match_camera_x_,
                match_camera_z_,
                pixel_flags,
                match_palette_,
                line_colours,
                software_card ? corpus::kMaxChannelDiff : corpus::kMaxCardChannelDiff
            );
            const corpus::PinnedScene measured{
                scene.name,
                width,
                height,
                scene.tick,
                world_hash,
                corpus::frame_sha256_hex(sw_frame),
                corpus::frame_sha256_hex(full_frame),
                {cmp.mesh_over,
                 cmp.mesh_share() > corpus::kMaxMeshBattlefieldShare,
                 cmp.mesh_seam_over,
                 cmp.blend_over,
                 cmp.blend_unmatched,
                 cmp.line_over},
            };

            std::cout << "render corpus: " << tag << " tick=" << scene.tick
                      << " opaque_differ=" << cmp.opaque_mismatches << "/" << cmp.opaque_pixels
                      << " seam_differ=" << cmp.seam_mismatches << "/" << cmp.seam_pixels
                      << " blend_over=" << cmp.blend_over << "/" << cmp.blend_pixels
                      << " blend_unmatched=" << cmp.blend_unmatched
                      << " blend_max=" << cmp.blend_max_diff << " line_over=" << cmp.line_over
                      << " line_uncovered=" << cmp.line_uncovered << " mesh_over=" << cmp.mesh_over
                      << "/" << cmp.mesh_pixels << " (" << std::fixed << std::setprecision(4)
                      << cmp.mesh_share() * 100.0
                      << "% of the battlefield) mesh_seam_over=" << cmp.mesh_seam_over
                      << " mesh_over_outside_one_px=" << cmp.mesh_over_outside_one_px
                      << " mesh_max=" << cmp.mesh_max_diff
                      << " battlefield_ssim=" << std::setprecision(6) << cmp.battlefield_ssim
                      << " frame_ssim=" << cmp.whole_frame_ssim << "\n";

            std::vector<std::string> failures;
            const corpus::PinnedScene* expected = find_pinned(pinned, scene.name, width, height);
            if (expected == nullptr)
                failures.push_back("no row in the manifest");
            for (const std::string& reason : corpus::check_limits(
                     cmp, expected != nullptr ? expected->ceilings : corpus::SceneCeilings{}
                 ))
                failures.push_back(reason);
            const auto expect_same = [&](std::string_view what,
                                         const std::string& wanted,
                                         const std::string& got) {
                if (wanted != got)
                    failures.push_back(std::string(what) + ": expected " + wanted + ", got " + got);
            };
            if (expected != nullptr) {
                expect_same("tick", std::to_string(expected->tick), std::to_string(scene.tick));
                expect_same("world digest", expected->world_hash, measured.world_hash);
                expect_same("Software frame", expected->software_sha256, measured.software_sha256);
                // A card rounds in its own way; only SDL's software renderer's frame is pinned.
                if (software_card)
                    expect_same(
                        "Full 3D frame",
                        expected->full_software_sha256,
                        measured.full_software_sha256
                    );
            }
            if (!failures.empty()) {
                std::cout << "render corpus measured: " << corpus::manifest_row(measured) << "\n";
                std::filesystem::create_directories(report_directory);
                const std::string stem = "render-corpus-" + scene.name + "-" +
                                         std::to_string(width) + "x" + std::to_string(height);
                check_support::write_png(report_directory / (stem + "-software.png"), sw_frame);
                check_support::write_png(report_directory / (stem + "-full-3d.png"), full_frame);
            }
            for (const std::string& failure : failures)
                all_failures.push_back(tag + ": " + failure);
            ++scenes_checked;
        }
    };

    const auto enemy_player = [&]() -> uint8_t {
        return static_cast<uint8_t>(match_local_player_ == 0 ? 1 : 0);
    };

    // Scene 1: Land with units and their shadows (ground units, aircraft, trees).
    {
        start_skirmish_map("Greenhaven", 13101U);
        const auto [cx, cz] = unit_place(find_local_commander());
        (void)place_check_unit("CORAK", enemy_player(), cx + 88, cz - 40);
        const uint16_t aircraft =
            place_check_unit("ARMFIG", match_local_player_, cx + 16, cz + 64, kAircraftAltitude);
        hold_altitude(aircraft);
        step_ticks(15);
        // Lifted again at the tick shown, so that its shadow is clearly offset.
        hold_altitude(aircraft);
        verify_scene(
            {"land-units-shadows", 15U, cx, cz},
            [](const WorldDrawList& draws, const corpus::FrameArea&) {
                require_corpus(
                    draws.models.size() >= 3U && shadows_drawn(draws),
                    "land-units-shadows drew fewer than 3 models with shadows"
                );
            }
        );
    }

    // Scene 2: Sea with ships and wakes.
    {
        start_skirmish_map("Coast To Coast", 13102U);
        const int32_t sea = match_->state().game.sea_level;
        // The largest view centred on the site stays on the map.
        const auto& largest = kCorpusSizes.back();
        const auto sites = check_support::open_water_sites(
            match_->state(),
            largest.first / (2 * OA_MAP_CELL_PIXELS) + kSeaSiteCells + 2,
            largest.second / (2 * OA_MAP_CELL_PIXELS) + kSeaSiteCells + 2,
            kSeaSiteCells,
            kSeaLeastDepth
        );
        require_corpus(!sites.empty(), "sea-ships-wakes found no open-water site");
        const int32_t sx = sites.front().x * OA_MAP_CELL_PIXELS;
        const int32_t sz = sites.front().z * OA_MAP_CELL_PIXELS;
        const uint16_t pt = place_check_unit("ARMPT", match_local_player_, sx - 120, sz + 24);
        const uint16_t second = place_check_unit("CORPT", match_local_player_, sx + 160, sz - 32);
        const auto water_point = [&](int32_t px, int32_t pz) {
            return oa::sim::ground_orders::Point{px * 65536, sea * 65536, pz * 65536};
        };
        (void)match_->issue_ground_move(pt, water_point(sx - 310, sz + 24), false);
        (void)match_->issue_ground_move(second, water_point(sx + 310, sz - 32), false);
        step_ticks(35);
        const auto [px, pz] = unit_place(pt);
        verify_scene(
            {"sea-ships-wakes", 35U, px, pz},
            [&](const WorldDrawList& draws, const corpus::FrameArea& field) {
                const std::size_t expected_ships = field.width > 640 ? 2U : 1U;
                require_corpus(
                    draws.models.size() >= expected_ships,
                    "sea-ships-wakes drew fewer ship models than expected"
                );
                require_corpus(
                    draws_particle(match_->effects(), effects::layer_wake, match_models()),
                    "sea-ships-wakes drew no particle of a wake"
                );
            }
        );
    }

    // Scene 3: Fog-of-war edge (clear in-sight, explored greyed, never-mapped black).
    {
        start_skirmish_map("Greenhaven", 13103U);
        auto& world = match_->state();
        const uint16_t commander = find_local_commander();
        const auto [cx, cz] = unit_place(commander);
        const auto base_flags = static_cast<uint8_t>(
            world.game.visibility_flags & ~(visibility::mapping | visibility::line_of_sight)
        );
        world.game.visibility_flags =
            static_cast<uint8_t>(base_flags | visibility::line_of_sight | visibility::mapping);
        reset_match_sight(true);
        // Spawn a scout east of the commander so that strip becomes explored,
        // then kill the scout so those cells turn greyed while further east stays never-mapped.
        const uint16_t scout = place_check_unit("ARMPW", match_local_player_, cx + 220, cz);
        step_ticks(10);
        destroy(scout, 10);
        step_ticks(10);
        // Focus near the eastern sight edge so clear, unseen and unmapped cells are all in frame.
        const int32_t focus_x = cx + 240;
        verify_scene(
            {"fog-of-war-edge", 20U, focus_x, cz},
            [&](const WorldDrawList&, const corpus::FrameArea&) {
                const wr::FogGrid& grid = fog_grid_;
                bool has_clear = false;
                bool has_unseen = false;
                bool has_unmapped = false;
                bool has_edge = false;
                for (int32_t r = 0; r < grid.height; ++r) {
                    for (int32_t c = 0; c < grid.width; ++c) {
                        const auto& m = grid.at(c, r);
                        if (m.unseen == 0U && m.unmapped == 0U)
                            has_clear = true;
                        if (m.unseen != 0U && m.unmapped != wr::fog_mask_full)
                            has_unseen = true;
                        if (m.unmapped == wr::fog_mask_full)
                            has_unmapped = true;
                        if ((m.unseen != 0U && m.unseen != wr::fog_mask_full) ||
                            (m.unmapped != 0U && m.unmapped != wr::fog_mask_full))
                            has_edge = true;
                    }
                }
                require_corpus(
                    has_clear && has_unseen && has_unmapped && has_edge,
                    "fog-of-war-edge does not show clear, unseen, unmapped and edge cells"
                );
            }
        );
    }

    // Scene 4: A wreck smoking where its tank died, and a tank blowing up beside it.
    {
        start_skirmish_map("Greenhaven", 13104U);
        const auto [cx, cz] = unit_place(find_local_commander());
        const int32_t wreck_x = cx + kWreckEast;
        const int32_t site_z = cz + kWreckSouth;
        const int32_t blast_x = wreck_x + kBlastApart;
        const uint16_t wrecked = place_check_unit("CORRAID", enemy_player(), wreck_x, site_z);
        const uint16_t blown_up =
            place_check_unit("ARMSTUMP", match_local_player_, blast_x, site_z);
        step_ticks(1);
        destroy(wrecked, 2);
        step_ticks(kWreckSmokeTicks);
        destroy(blown_up, 500);
        step_ticks(kExplosionLeadTicks);
        verify_scene(
            {"explosion-burning-wreck",
             static_cast<uint32_t>(1 + kWreckSmokeTicks + kExplosionLeadTicks),
             (wreck_x + blast_x) / 2,
             site_z},
            [&](const WorldDrawList& draws, const corpus::FrameArea& field) {
                // The wreck is the 3D feature drawn at the first tank's site.
                const auto wreck = std::find_if(
                    draws.models.begin(), draws.models.end(), [&](const ModelDraw& model) {
                        return model.stand_in >= 0 &&
                               near_site(
                                   draws.stand_ins[static_cast<std::size_t>(model.stand_in)]
                                       .position,
                                   wreck_x,
                                   site_z
                               );
                    }
                );
                require_corpus(
                    wreck != draws.models.end(), "explosion-burning-wreck drew no wreck"
                );
                const auto over_wreck = [&](const SpriteDraw& sprite) {
                    const SceneRect rect = sprite_scene_rect(sprite, 1.0F);
                    const oa::Rect32 wreck_at = wreck->plan.region;
                    return rect.left <= wreck_at.x2 && rect.right > wreck_at.x1 &&
                           rect.top <= wreck_at.y2 && rect.bottom > wreck_at.y1;
                };
                const auto smoke =
                    shown_particles(match_->effects(), effects::layer_smoke, match_models());
                bool smoking = false;
                bool exploding = false;
                for (const WorldDraw& draw : draws.draws) {
                    const bool see_through = draw.kind == WorldDrawKind::blended_sprite;
                    if (!see_through && draw.kind != WorldDrawKind::sprite)
                        continue;
                    const SpriteDraw& sprite = draws.sprites[draw.index];
                    if (!sprite.world_position || !sprite_shown(sprite, field))
                        continue;
                    // The game mixes its smoke with what is under it and copies
                    // its explosions.
                    if (sprite.explosion ||
                        (!sprite.on_map && holds_place(smoke, *sprite.world_position)))
                        require_corpus(
                            see_through != sprite.explosion,
                            "explosion-burning-wreck drew solid smoke or a see-through explosion"
                        );
                    if (!sprite.explosion) {
                        smoking = smoking || (near_site(*sprite.world_position, wreck_x, site_z) &&
                                              holds_place(smoke, *sprite.world_position) &&
                                              over_wreck(sprite));
                        continue;
                    }
                    require_corpus(
                        !over_wreck(sprite),
                        "explosion-burning-wreck drew the explosion on the wreck"
                    );
                    exploding = exploding || near_site(*sprite.world_position, blast_x, site_z);
                }
                require_corpus(smoking, "explosion-burning-wreck drew no smoke over the wreck");
                require_corpus(
                    exploding, "explosion-burning-wreck drew no explosion of the second tank"
                );
            }
        );
    }

    // Scene 5: A unit under construction (nano-lathe wireframe + particle stream).
    {
        start_skirmish_map("Greenhaven", 13105U);
        const uint16_t commander = find_local_commander();
        const auto solar = oa::sim::unit_spawn::find_type_index(spawn_type_names_, "ARMSOLAR");
        require_corpus(solar != 0, "installed game has no ARMSOLAR");
        const auto& cmd_pos = match_->world().slots[commander].unit->position;
        const int32_t cell_x = static_cast<int32_t>(cmd_pos[0] >> 20U);
        const int32_t cell_z = static_cast<int32_t>(cmd_pos[2] >> 20U);
        std::optional<PendingBuildSite> site;
        pending_build_type_ = solar;
        for (int ring = 4; ring < 14 && !site; ++ring) {
            for (int dz = -ring; dz <= ring && !site; dz += 2) {
                for (int dx = -ring; dx <= ring && !site; dx += 2) {
                    if (std::abs(dx) != ring && std::abs(dz) != ring)
                        continue;
                    const auto& type = spawn_types_[solar];
                    const oa::sim::ground_orders::Point candidate_point{
                        ((cell_x + dx) * 16 + type.footprint_x * 8) * 65536,
                        0,
                        ((cell_z + dz) * 16 + type.footprint_z * 8) * 65536,
                    };
                    if (auto candidate = pending_build_site(candidate_point);
                        candidate && candidate->legal)
                        site = candidate;
                }
            }
        }
        pending_build_type_ = 0;
        require_corpus(site.has_value(), "unit-under-construction found no legal build site");
        (void)match_->issue_mobile_build(commander, solar, site->world, false);
        step_ticks(kConstructionTick);
        verify_scene(
            {"unit-under-construction",
             static_cast<uint32_t>(kConstructionTick),
             site->world[0] >> 16,
             site->world[2] >> 16},
            [&](const WorldDrawList& draws, const corpus::FrameArea&) {
                require_corpus(
                    std::any_of(
                        draws.models.begin(),
                        draws.models.end(),
                        [&](const ModelDraw& model) {
                            const oa::Unit* unit = model.model.unit;
                            return model.stand_in < 0 && unit != nullptr &&
                                   unit->type_index == solar && unit->build_remaining > 0.0F &&
                                   unit->build_remaining < 1.0F;
                        }
                    ),
                    "unit-under-construction drew no part-built structure"
                );
                require_corpus(
                    draws_particle(match_->effects(), effects::layer_nano, match_models()),
                    "unit-under-construction drew no nano-lathe particles"
                );
            }
        );
    }

    // Scene 6: A selected group with selection boxes, health bars and queued order markers.
    {
        start_skirmish_map("Greenhaven", 13106U);
        const uint16_t commander = find_local_commander();
        const auto [cx, cz] = unit_place(commander);
        const uint16_t u1 = place_check_unit("ARMPW", match_local_player_, cx - 64, cz + 24);
        const uint16_t u2 = place_check_unit("ARMPW", match_local_player_, cx - 24, cz + 56);
        const uint16_t u3 = place_check_unit("ARMPW", match_local_player_, cx + 48, cz + 48);
        step_ticks(5);
        clear_local_selection();
        for (const uint16_t id : {commander, u1, u2, u3})
            adopt_selection(id);
        selected_match_unit_ = commander;
        apply_match_hud_for_selection();
        const auto target_point = [&](int32_t tx, int32_t tz) {
            const int32_t ground = match_->map_height(
                static_cast<uint32_t>(tx) << 16U, static_cast<uint32_t>(tz) << 16U
            );
            return oa::sim::ground_orders::Point{tx * 65536, ground * 65536, tz * 65536};
        };
        (void)match_->issue_patrol(u1, target_point(cx - 120, cz - 80), false);
        (void)match_->issue_ground_move(u2, target_point(cx + 120, cz + 100), false);
        (void)match_->issue_patrol(u3, target_point(cx + 136, cz - 64), false);
        step_ticks(10);
        // Hold Shift so queued move and patrol order lines/markers draw over the selected group.
        shift_held_by_check_ = true;
        verify_scene(
            {"selected-group-markers", 15U, cx, cz + 16},
            [](const WorldDrawList& draws, const corpus::FrameArea&) {
                std::size_t selection_lines = 0;
                for (const auto& d : draws.draws)
                    if (d.kind == WorldDrawKind::selection_line || d.kind == WorldDrawKind::line)
                        ++selection_lines;
                require_corpus(
                    selection_lines >= 8U,
                    "selected-group-markers drew fewer than 8 selection/order lines"
                );
            }
        );
        shift_held_by_check_ = false;
    }

    // Scene 7: Dark volcanic map with low directional model light.
    {
        start_skirmish_map("Lava Highground", 13107U);
        const uint16_t commander = find_local_commander();
        const auto [cx, cz] = unit_place(commander);
        set_match_model_light(kDarkLightX, kDarkLightY, kDarkLightZ);
        (void)place_check_unit("ARMPW", match_local_player_, cx - 56, cz + 32);
        (void)place_check_unit("CORAK", enemy_player(), cx + 64, cz - 24);
        step_ticks(15);
        verify_scene(
            {"dark-map-light", 15U, cx, cz},
            [](const WorldDrawList& draws, const corpus::FrameArea&) {
                require_corpus(
                    draws.models.size() >= 3U, "dark-map-light drew fewer than 3 models"
                );
            }
        );
        render_profile().model = default_model_policy();
    }

    // Scene 8: A tree on fire, lit as a weapon's hit lights it.
    {
        start_skirmish_map("Greenhaven", 13108U);
        const auto [cx, cz] = unit_place(find_local_commander());
        const auto tree = nearest_burnable(match_->state(), cx, cz);
        require_corpus(tree.has_value(), "burning-feature found no feature that burns");
        features::ignite_feature(
            match_->state(), match_->feature_host(), tree->cell_x, tree->cell_z, false
        );
        step_ticks(kFeatureBurnTicks);
        verify_scene(
            {"burning-feature", static_cast<uint32_t>(kFeatureBurnTicks), tree->x, tree->z},
            [&](const WorldDrawList& draws, const corpus::FrameArea& field) {
                const oa::World& world = match_->state();
                const auto* plot = oa::world_plot(&world, tree->cell_x, tree->cell_z);
                const auto* fire = (plot->flags & OA_PLOT_FLAG_ANIMATING_FEATURE) != 0
                                       ? features::feature_record(world, plot->feature_record)
                                       : nullptr;
                require_corpus(
                    fire != nullptr && plot->feature < world.feature_def_count &&
                        fire->sprite.animation.sequence ==
                            world.feature_defs[plot->feature].seq_name_burn,
                    "burning-feature has no feature on fire"
                );
                const auto& picture = fire->sprite.animation;
                const auto* image = feature_sequence_image(picture.sequence, picture.frame);
                require_corpus(
                    image != nullptr &&
                        std::any_of(
                            draws.sprites.begin(),
                            draws.sprites.end(),
                            [&](const SpriteDraw& sprite) {
                                return sprite.frame == image && !sprite.shadow &&
                                       sprite.world_position &&
                                       near_site(*sprite.world_position, tree->x, tree->z) &&
                                       sprite_shown(sprite, field);
                            }
                        ),
                    "burning-feature drew no picture of the fire"
                );
            }
        );
    }

    leave_match();
    std::cout << "render corpus check: verified " << scenes_checked << " scene-resolution pairs"
              << " on SDL driver=" << driver << ", failures=" << all_failures.size() << "\n";
    if (!all_failures.empty()) {
        for (const std::string& failure : all_failures)
            std::cerr << "render corpus FAIL: " << failure << "\n";
        fail_corpus(std::to_string(all_failures.size()) + " corpus check(s) failed");
    }
    return 0;
}

} // namespace oa::app
