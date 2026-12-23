// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The steps the game's self-checks share (runtime_check_support.hpp).

#include "runtime_check_support.hpp"

#include "match_models.hpp"
#include "oa/app/runtime.hpp"
#include "oa/app/shell/render_host.hpp"
#include "render_run.hpp"

#include "oa/core/map_plot.h"
#include "oa/formats/png.hpp"
#include "oa/platform/files.hpp"
#include "oa/present/model/rgb_bridge.hpp"
#include "oa/sim/unit_spawn/spawn_runtime.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/hud/resource_bar.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <ios>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace oa::app {
namespace check_support {
namespace {

namespace model_render = oa::present::model;

/// Steps of the resource readout's easing that settle it.
constexpr int readout_settle_steps = 256;

/// Tells whether a draw puts a model into the frame, or writes the models'
/// bridge back to it.
///
/// @param kind the draw's kind
/// @return false for sprites, squares, lines, lenses, rings, bolts and beams
bool draws_models(WorldDrawKind kind) noexcept {
    switch (kind) {
    case WorldDrawKind::model:
    case WorldDrawKind::projectile:
    case WorldDrawKind::debris:
    case WorldDrawKind::fragment:
    case WorldDrawKind::commit:
    case WorldDrawKind::commit_always:
        return true;
    case WorldDrawKind::pixel_square:
    case WorldDrawKind::sprite:
    case WorldDrawKind::blended_sprite:
    case WorldDrawKind::lit_sprite:
    case WorldDrawKind::line:
    case WorldDrawKind::selection_line:
    case WorldDrawKind::lens:
    case WorldDrawKind::ring:
    case WorldDrawKind::bolt:
    case WorldDrawKind::beam:
    case WorldDrawKind::model_shadow:
        return false;
    }
    return false;
}

} // namespace

std::vector<OpenWaterSite> open_water_sites(
    const World& world,
    int32_t margin_x,
    int32_t margin_z,
    int32_t cells_around,
    int32_t least_depth
) {
    const int32_t sea = world.game.sea_level;
    std::vector<OpenWaterSite> sites;
    for (int32_t z = margin_z; z < world.game.map_height - margin_z; ++z)
        for (int32_t x = margin_x; x < world.game.map_width - margin_x; ++x) {
            int32_t highest_bed = 0;
            bool open_water = true;
            for (int32_t dz = -cells_around; open_water && dz <= cells_around; ++dz)
                for (int32_t dx = -cells_around; open_water && dx <= cells_around; ++dx) {
                    const auto* plot = world_plot(&world, x + dx, z + dz);
                    open_water = plot != nullptr && plot->feature >= OA_PLOT_FEATURE_RESERVED &&
                                 sea - static_cast<int32_t>(plot->height) >= least_depth;
                    if (open_water)
                        highest_bed = std::max(highest_bed, static_cast<int32_t>(plot->height));
                }
            if (open_water)
                sites.push_back({sea - highest_bed, x, z});
        }
    std::stable_sort(sites.begin(), sites.end(), [](const auto& a, const auto& b) {
        return a.depth > b.depth;
    });
    return sites;
}

std::array<uint8_t, 3> colour_outside_palette(const MatchModels& models) {
    // Over a colour whose nearest entry darkens to itself the bridge would
    // write nothing back.
    const Palette& palette = models.display.palette;
    const auto& alpha = models.display.alpha;
    for (uint32_t candidate = 0xc1c2c3U;; candidate += 0x30507U) {
        const std::array<uint8_t, 3> colour{
            static_cast<uint8_t>(candidate >> 16),
            static_cast<uint8_t>(candidate >> 8),
            static_cast<uint8_t>(candidate)
        };
        bool used = false;
        uint8_t nearest = 0;
        int64_t least = INT64_MAX;
        for (std::size_t i = 0; i < OA_PALETTE_COLORS; ++i) {
            const auto& entry = palette.entries[i];
            if (entry.r == colour[0] && entry.g == colour[1] && entry.b == colour[2])
                used = true;
            const int64_t dr = int64_t{entry.r} - colour[0];
            const int64_t dg = int64_t{entry.g} - colour[1];
            const int64_t db = int64_t{entry.b} - colour[2];
            const int64_t distance = dr * dr + dg * dg + db * db;
            if (distance < least) {
                least = distance;
                nearest = static_cast<uint8_t>(i);
            }
        }
        if (!used && alpha.size() > nearest && alpha[nearest] != nearest)
            return colour;
    }
}

renderer::Surface draw_models_alone(
    MatchModels& models,
    const PaletteBytes& palette,
    uint32_t width,
    uint32_t height,
    const std::array<uint8_t, 3>& key,
    bool shadows
) {
    WorldDrawList models_only = models.draws;
    std::erase_if(models_only.draws, [](const WorldDraw& draw) {
        return !draws_models(draw.kind);
    });
    add_world_draw(models_only, WorldDrawKind::commit_always, 0);
    renderer::Surface picture{
        width, height, std::vector<uint8_t>(std::size_t{width} * height * 3U)
    };
    for (std::size_t i = 0; i < picture.rgb.size(); i += 3)
        std::copy(key.begin(), key.end(), picture.rgb.begin() + static_cast<std::ptrdiff_t>(i));
    const auto columns = static_cast<int32_t>(width);
    const auto rows = static_cast<int32_t>(height);
    // A model bridge of its own, as a band of the frame draws through.
    model_render::RgbBridge bridge;
    if (!model_render::bridge_begin(
            bridge,
            {picture.rgb.data(), columns, rows, columns * 3},
            models.bridge.area,
            1.0F,
            models.display.palette
        ))
        throw std::runtime_error("the models' picture could not be held");
    std::vector<model_render::BridgeBand> bands;
    model_render::bridge_split(bridge, 1, bands);
    models_only.view = {.width = columns, .height = rows, .clip = {0, 0, columns, rows}};
    models_only.line_thickness = 1;
    BandInputs frame{};
    frame.rgb = picture.rgb.data();
    frame.palette = &palette;
    frame.bridge = &bridge;
    frame.display = &models.display;
    frame.projectile_shadow = &models.projectile_shadow;
    frame.debris_view = {0, 0, columns - 1, rows - 1};

    // Without shadows the renderer's option is off, as the view far out has it.
    struct KeepGraphics {
        model_render::ModelRenderer& renderer;
        uint16_t flags{};

        ~KeepGraphics() { renderer.graphics_flags = flags; }
    } keep{models.renderer, models.renderer.graphics_flags};

    if (!shadows) {
        models_only.shadow_level = 0;
        models.renderer.graphics_flags =
            static_cast<uint16_t>(models.renderer.graphics_flags & ~model_render::graphics_shadows);
    }
    draw_world_band(
        models_only, frame, bands.front(), models.renderer, models.supersample, models.debris_points
    );
    model_render::bridge_join_band(bridge, bands.front());
    return picture;
}

void write_png(const std::filesystem::path& path, const renderer::Surface& frame) {
    std::vector<uint8_t> file;
    const formats::png::Header header{
        frame.width, frame.height, 8, formats::png::ColorType::rgb, {}
    };
    if (!formats::png::write(formats::png::Image{header, {}, frame.rgb}, &file))
        throw std::runtime_error("cannot encode " + platform::path_to_utf8(path));
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(
        reinterpret_cast<const char*>(file.data()), static_cast<std::streamsize>(file.size())
    );
    if (!output)
        throw std::runtime_error("cannot write " + platform::path_to_utf8(path));
}

} // namespace check_support

Runtime::PresentedCheck::PresentedCheck(Runtime& game)
    : runtime(game), without_cursor(game.frame_without_cursor_) {
    runtime.frame_without_cursor_ = true;
}

Runtime::PresentedCheck::~PresentedCheck() {
    runtime.frame_without_cursor_ = without_cursor;
    if (runtime.sdl_.window == nullptr)
        return;
    std::ignore = SDL_SetWindowSize(runtime.sdl_.window, kDefaultWindowWidth, kDefaultWindowHeight);
    std::ignore = SDL_SyncWindow(runtime.sdl_.window);
}

void Runtime::PresentedCheck::resize(int width, int height) const {
    if (!SDL_SetWindowSize(runtime.sdl_.window, width, height) ||
        !SDL_SyncWindow(runtime.sdl_.window))
        throw std::runtime_error(std::string("SDL_SetWindowSize: ") + SDL_GetError());
}

std::string_view Runtime::check_tiers_missing() const {
    using Level = ui::engine_settings::HardwareAcceleration;
    if (sdl_.renderer == nullptr || sdl_.window == nullptr || !render_run_ ||
        render_run_->host == nullptr)
        throw std::runtime_error("needs the SDL renderer and the renderer host that made it");
    const auto& inputs = render_run_->host->tier_inputs();
    if (inputs.memory < render_policy::smallest_accelerated_memory)
        return "the machine reports less than the 2 GiB threshold of memory";
    if (inputs.capability != render_policy::Capability::capable && !options_.force_capable)
        return "the renderer is not capable of the accelerated tiers";
    if (!options_.hardware_acceleration || *options_.hardware_acceleration != Level::full)
        throw std::runtime_error(
            "needs --hardware-acceleration=full, which lets the run switch to every tier"
        );
    return {};
}

void Runtime::switch_check_tier(ui::engine_settings::HardwareAcceleration level) {
    using Level = ui::engine_settings::HardwareAcceleration;
    options_.hardware_acceleration = level;
    update_render_tier();
    if ((level == Level::full) != full_presentation() ||
        (level != Level::off) != accelerated_presentation())
        throw std::runtime_error("the tier did not switch");
}

renderer::Surface Runtime::presented_check_frame() {
    renderer::Surface frame;
    capture_frame_ = &frame;
    render();
    capture_frame_ = nullptr;
    return frame;
}

void Runtime::settle_resource_readout() {
    const auto viewer = match_view_player();
    if (viewer >= OA_PLAYER_COUNT)
        return;
    auto& game = match_->state().game;
    for (int step = 0; step < check_support::readout_settle_steps; ++step)
        ui::hud::update_resource_readout(game.resource_readout, game.players[viewer], game.tick);
}

uint16_t Runtime::place_check_unit(
    std::string_view name, uint8_t player, int32_t x, int32_t z, int32_t lift
) {
    const auto type = sim::unit_spawn::find_type_index(spawn_type_names_, name);
    if (type == 0)
        throw std::runtime_error("the game has no " + std::string(name));
    sim::unit_spawn::Request request;
    request.player = player;
    request.type = type;
    request.finished = true;
    request.state = kGroundOccupancyState;
    const int32_t ground = std::max(
        match_->map_height(static_cast<uint32_t>(x) << 16U, static_cast<uint32_t>(z) << 16U),
        static_cast<int32_t>(match_->state().game.sea_level)
    );
    request.position = {
        static_cast<uint32_t>(x) << 16U,
        static_cast<uint32_t>(ground + lift) << 16U,
        static_cast<uint32_t>(z) << 16U
    };
    auto* slot = match_->create(request);
    if (slot == nullptr || slot->unit == nullptr)
        throw std::runtime_error("could not place " + std::string(name));
    slot->unit->object_present = true;
    return slot->unit_index;
}

} // namespace oa::app
