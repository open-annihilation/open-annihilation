// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/battle_card.hpp"

#include "oa/present/card.hpp"
#include "oa/present/card/executor.hpp"
#include "oa/app/shell/card_picture.hpp"
#include "oa/app/shell/live_picture.hpp"
#include "oa/app/shell/render_policy.hpp"
#include "oa/app/shell/scaled_world.hpp"
#include "oa/base/card_copies.hpp"
#include "oa/base/float_precision.hpp"
#include "oa/platform/job_pool.hpp"
#include "oa/platform/system.hpp"
#include "oa/present/card_scene/battle_stage.hpp"
#include "oa/present/card_scene/full_supersampling.hpp"
#include "oa/present/card_scene/full_terrain.hpp"
#include "oa/present/card_scene/function_test.hpp"
#include "oa/present/card_scene/materials_stage.hpp"
#include "oa/present/gpu_world/terrain_atlas.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/render_profile.hpp"
#include "oa/present/scene/terrain_source.hpp"
#include "oa/ui/engine_settings.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <ostream>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {

namespace card = oa::present::card;

namespace {

namespace scene = card_scene;
namespace ft = full_terrain;
namespace gw = oa::present::gpu_world;
namespace policy = render_policy;
namespace supersampling = full_supersampling;

constexpr uint64_t bytes_per_pixel = 4;

/// A picture given up, with the reason its caller acts on.
struct Stopped {
    CardResult result{};
};

/// Frees what SDL made.
struct Release {
    void operator()(SDL_Renderer* renderer) const noexcept { SDL_DestroyRenderer(renderer); }

    void operator()(SDL_Surface* surface) const noexcept { SDL_DestroySurface(surface); }

    void operator()(SDL_Texture* texture) const noexcept { SDL_DestroyTexture(texture); }
};

} // namespace

struct BattleCard::Parts {
    /// A windowless run's own renderer and the surface under it. They go
    /// after the executor, which holds textures of the renderer.
    std::unique_ptr<SDL_Surface, Release> surface{};
    std::unique_ptr<SDL_Renderer, Release> own_renderer{};
    SDL_Renderer* renderer{};
    uint32_t texture_limit{};
    CardMemory memory{};
    card::Executor executor{};
    scene::BattleStage stage{executor};
    scene::MaterialsStage materials{}; ///< an installed graphics pack's pictures
    gw::TerrainAtlas atlas{};
    std::vector<card::PageHandle> ground{};
    uint64_t match{}; ///< the match whose ground the pages hold; 0 for none
    card::TargetHandle target{};
    /// The target the battlefield is drawn through for anti-aliasing.
    supersampling::WorldTarget world{};
    int32_t width{};
    int32_t height{};
    bool drawn{}; ///< the target holds a whole picture
    card::CardFrame frame{};
    CardCounts counts{};
    /// A picture the renderer could not draw from the card, and why.
    std::vector<uint32_t> taken{};
    std::string read_back{};
    /// The threads that turn the models into triangles, started by the first
    /// battlefield drawn here; none on a machine with one processor.
    std::unique_ptr<oa::platform::job_pool::Pool> threads{};

    /// Tells whether the machine has room for more.
    static bool fits(void* context, std::size_t bytes) {
        const auto& asked = static_cast<const Parts*>(context)->memory;
        return asked.fits == nullptr || asked.fits(asked.context, bytes);
    }

    /// Gives up the picture unless the machine has room for `bytes` more.
    void require(uint64_t bytes, const char* what) {
        if (!fits(this, bytes))
            throw Stopped{{CardStop::memory, std::string("no memory for ") + what}};
    }

    void free_ground() noexcept {
        for (const card::PageHandle page : ground)
            executor.destroy_page(page);
        ground.clear();
        atlas = {};
        match = 0;
    }

    /// Empties the pages that hold the pictures of the match, the pack's too.
    void empty_pages() {
        materials.close(executor);
        stage.destroy_pages();
        stage.end_match();
    }

    void free_target() noexcept {
        executor.destroy_target(target);
        target = {};
        drawn = false;
    }

    /// Tells whether the machine has room for a world target.
    static bool world_fits(void* context, uint32_t across, uint32_t down, uint32_t factor) {
        return fits(
            context, policy::supersample_target_pixels(across, down, factor) * bytes_per_pixel
        );
    }

    /// Writes a line of the world target's to the graphics log.
    static void say(void* context, const std::string& line) {
        const auto& told = static_cast<const Parts*>(context)->memory;
        told.say(told.context, line);
    }

    void ensure_ground(const CardView& view);
    void ensure_target(const CardView& view);
    supersampling::WorldTargetPlan plan_world(const CardView& view);
    void lay(const CardView& view);
    void draw(const CardView& view);
};

void BattleCard::Parts::ensure_ground(const CardView& view) {
    if (match == view.match)
        return;
    free_ground();
    empty_pages();
    const auto* terrain = view.profile->terrain;
    if (terrain == nullptr)
        throw Stopped{{CardStop::refused, "the match has no map"}};
    const auto colours =
        view.profile->colours(view.profile->context, oa::present::PictureUse::terrain, 0);
    oa::PaletteBytes palette{};
    if (colours.palette.size() != palette.size())
        throw Stopped{{CardStop::refused, "the map has no colours"}};
    std::copy(colours.palette.begin(), colours.palette.end(), palette.begin());
    const uint32_t edge =
        gw::fit_page_edge(texture_limit == 0 ? gw::page_edge_limit : texture_limit);
    const auto error = gw::build_terrain_atlas(
        *terrain,
        static_cast<uint32_t>(terrain->cells_x),
        static_cast<uint32_t>(terrain->cells_y),
        palette,
        nullptr,
        edge,
        atlas
    );
    if (error != gw::TerrainAtlasError::none)
        throw Stopped{
            {CardStop::refused,
             std::string("the ground could not be laid out: ") +
                 gw::terrain_atlas_error_text(error)}
        };
    require(scene::atlas_page_bytes(atlas), "the map's ground");
    uint64_t bytes{};
    scene::upload_atlas_pages(executor, atlas, ground, bytes, "the ground");
    match = view.match;
}

void BattleCard::Parts::ensure_target(const CardView& view) {
    if (executor.target_alive(target) && width == view.width && height == view.height)
        return;
    free_target();
    require(
        static_cast<uint64_t>(view.width) * static_cast<uint64_t>(view.height) * bytes_per_pixel,
        "the battle's picture"
    );
    target = executor.create_target(
        static_cast<uint32_t>(view.width), static_cast<uint32_t>(view.height), 1
    );
    if (!executor.target_alive(target))
        throw full::CardError(executor.error() + ", making the battle's picture");
    width = view.width;
    height = view.height;
}

supersampling::WorldTargetPlan BattleCard::Parts::plan_world(const CardView& view) {
    const auto across = static_cast<uint32_t>(view.view_width);
    const auto down = static_cast<uint32_t>(view.view_height);
    const uint32_t size_width = supersampling::rounded_up(across, supersampling::target_grain);
    const uint32_t size_height = supersampling::rounded_up(down, supersampling::target_grain);
    const uint32_t asked = std::max<uint32_t>(view.supersample, 1);
    const uint32_t fitted = policy::fit_supersample_factor(
        asked, size_width, size_height, policy::supersample_budget_pixels, texture_limit
    );
    supersampling::ensure_world_target(
        executor,
        world,
        asked,
        fitted,
        size_width,
        size_height,
        {this, &Parts::world_fits, memory.say != nullptr ? &Parts::say : nullptr}
    );
    // This card has no zoomed-out target of its own.
    return supersampling::plan_world_target(
        view.zoom, world.supersample, across, down, supersampling::ZoomedOut::world_target
    );
}

void BattleCard::Parts::lay(const CardView& view) {
    ensure_target(view);
    counts = {};
    drawn = false;
    // A picture left on the card is drawn from there. Only where the renderer
    // cannot is it read back, and goes the way of one that came in memory.
    SDL_Texture* picture = nullptr;
    auto pixels = view.drawn;
    if (view.kept != nullptr) {
        picture = view.kept->texture(view.kept->context, renderer, read_back);
        if (picture == nullptr) {
            taken.resize(
                static_cast<std::size_t>(view.view_width) *
                static_cast<std::size_t>(view.view_height)
            );
            std::string failed_read;
            if (!view.kept->read_back(view.kept->context, taken, failed_read))
                throw full::CardError(failed_read);
            pixels = taken;
        }
    }
    std::unique_ptr<SDL_Texture, Release> sent;
    if (picture == nullptr) {
        sent.reset(SDL_CreateTexture(
            renderer,
            SDL_PIXELFORMAT_XRGB8888,
            SDL_TEXTUREACCESS_STATIC,
            view.view_width,
            view.view_height
        ));
        picture = sent.get();
        if (picture == nullptr)
            throw full::CardError(std::string("SDL_CreateTexture: ") + SDL_GetError());
        if (!SDL_UpdateTexture(
                picture, nullptr, pixels.data(), view.view_width * static_cast<int>(bytes_per_pixel)
            ))
            throw full::CardError(std::string("SDL_UpdateTexture: ") + SDL_GetError());
        oa::base::card_copies::sent(pixels.size_bytes());
    }
    SDL_Texture* const before = SDL_GetRenderTarget(renderer);
    const SDL_FRect place{
        0, 0, static_cast<float>(view.view_width), static_cast<float>(view.view_height)
    };
    const char* failed = nullptr;
    if (!SDL_SetTextureBlendMode(picture, SDL_BLENDMODE_NONE) ||
        !SDL_SetTextureScaleMode(picture, SDL_SCALEMODE_NEAREST))
        failed = "SDL_SetTextureBlendMode: ";
    else if (!SDL_SetRenderTarget(renderer, executor.target_texture(target)))
        failed = "SDL_SetRenderTarget: ";
    else if (
        !SDL_SetRenderDrawColor(renderer, 0, 0, 0, SDL_ALPHA_OPAQUE) || !SDL_RenderClear(renderer)
    )
        failed = "SDL_RenderClear: ";
    else if (!SDL_RenderTexture(renderer, picture, nullptr, &place))
        failed = "SDL_RenderTexture: ";
    std::string problem = failed == nullptr ? std::string{} : failed + std::string(SDL_GetError());
    if (!SDL_SetRenderTarget(renderer, before) && problem.empty())
        problem = std::string("SDL_SetRenderTarget: ") + SDL_GetError();
    if (!problem.empty())
        throw full::CardError(problem);
    counts.supersample = std::max<uint32_t>(view.drawn_supersample, 1);
    drawn = true;
}

void BattleCard::Parts::draw(const CardView& view) {
    if (!view.drawn.empty() || view.kept != nullptr) {
        lay(view);
        return;
    }
    ensure_ground(view);
    ensure_target(view);
    // A pack installed or turned off since the last picture leaves none of
    // its pictures, nor the game's under their names, on the pages.
    if (materials.follow(*view.profile)) {
        stage.destroy_pages();
        stage.end_match();
    }
    // Anti-aliasing: the battlefield goes through the world target at the
    // factor the row asks for, as far as the card and the machine allow.
    const auto through = plan_world(view);
    const bool fine = through.factor > 1;
    const card::TargetHandle canvas = fine ? world.world_target : target;
    frame.reset();
    card::Batch clear;
    clear.operation = card::Operation::clear;
    clear.target = target;
    clear.colour = card::Colour{0.0F, 0.0F, 0.0F, 1.0F};
    frame.batches.push_back(clear);
    if (fine) {
        clear.target = canvas;
        frame.batches.push_back(clear);
    }

    const card::Rect battlefield{0, 0, view.view_width, view.view_height};
    // The ground reaches past the map the view shows, where a view wider than
    // the map has black.
    card::Rect shown = battlefield;
    if (view.frame->shown_map_width > 0 && view.frame->shown_map_height > 0) {
        full::SceneView above{};
        above.camera_x = view.camera_x;
        above.camera_y = view.camera_y;
        above.zoom = view.zoom;
        shown = full::shown_map_scissor(
            above, 0, 0, view.frame->shown_map_width, view.frame->shown_map_height, battlefield
        );
    }
    ft::TerrainView land{};
    land.camera_x = view.camera_x;
    land.camera_y = view.camera_y;
    land.width = fine ? through.size_width : static_cast<uint32_t>(view.view_width);
    land.height = fine ? through.size_height : static_cast<uint32_t>(view.view_height);
    land.scale = through.draw_scale;
    land.whole_pixels = view.zoom != 1.0F;
    // The world target holds the factor's texels a pixel, which the
    // reduction smooths.
    const auto plan = fine ? ft::plan_reduced_terrain(view.zoom, through.factor)
                           : ft::plan_terrain_draw(view.zoom, false);
    counts = {};
    counts.supersample = through.factor;
    const auto* const ground_scissor = fine ? nullptr : &shown;
    // A pack's picture of the map stands in for every tile.
    const bool pictured = materials.ensure_ground(
        executor, *view.profile->terrain, texture_limit, &Parts::fits, this
    );
    if (pictured)
        counts.terrain += materials.append_ground(frame, land, canvas, ground_scissor);
    for (std::size_t i = 0; !pictured && i < plan.pass_count; ++i) {
        // Between whole zooms the ground is filtered: a texel covers no whole
        // number of the picture's pixels.
        auto pass = plan.passes[i];
        if (plan.through_target)
            pass.sampling = card::Sampling::linear;
        counts.terrain +=
            ft::append_terrain_tiles(frame, atlas, ground, land, pass, canvas, ground_scissor);
    }

    scene::StageInputs inputs{};
    auto& sprites = inputs.sprites;
    sprites.list = view.frame;
    sprites.profile = view.profile;
    sprites.view.width = view.view_width;
    sprites.view.height = view.view_height;
    // What the frame holds was placed from its own camera.
    const auto& placed = view.frame->view;
    sprites.view.camera_x = placed.camera_x;
    sprites.view.camera_y = placed.camera_y;
    sprites.view.offset.x = view.camera_x - placed.camera_x;
    sprites.view.offset.y = view.camera_y - placed.camera_y;
    sprites.view.zoom = view.zoom;
    sprites.view.target = canvas;
    sprites.view.target_factor = through.factor;
    sprites.view.truncate_geometry = executor.capabilities().geometry_truncates;
    sprites.view.keeps_fractions = true;
    inputs.materials = &materials;
    if (!threads)
        threads = std::make_unique<oa::platform::job_pool::Pool>(
            oa::platform::job_pool::default_threads(oa::platform::processor_count())
        );
    inputs.pool = threads.get();
    inputs.models.draws = view.frame;
    inputs.models.policy = view.profile->model;
    inputs.models.blend_steps = view.profile->blend_steps;
    inputs.models.new_unit_shadows = false;
    inputs.models.share_solid_materials = true;
    const auto before = stage.models().counts();
    stage.begin_frame({this, &Parts::fits}, false);
    stage.emit(inputs, frame);
    const auto& after = stage.models().counts();
    counts.sprites = stage.sprites().sprites;
    counts.meshes = (after.units - before.units) + (after.projectiles - before.projectiles);
    counts.shadows = after.shadows - before.shadows;
    const auto& fog = stage.shroud();
    counts.shroud = fog.unseen + fog.explored + fog.mixed;
    if (fine) {
        // The card reduces the target by the factor's halvings.
        card::Batch reduce;
        reduce.operation = card::Operation::resolve;
        reduce.source = canvas;
        reduce.target = target;
        reduce.destination = through.destination;
        reduce.scissored = true;
        reduce.scissor = shown;
        frame.batches.push_back(reduce);
    }

    // A picture is whole or not there: a frame that fails half way leaves
    // nothing to show.
    drawn = false;
    if (!present_card(oa::ui::engine_settings::Renderer::full_3d, executor, frame, nullptr)) {
        if (executor.frame_refused())
            throw Stopped{{CardStop::refused, executor.error()}};
        throw full::CardError(executor.error() + ", running the battle");
    }
    drawn = true;
}

BattleCard::BattleCard() : parts_(std::make_unique<Parts>()) {
}

BattleCard::~BattleCard() {
    close();
}

CardResult
BattleCard::open(SDL_Renderer* renderer, uint32_t texture_limit, bool software, CardMemory memory) {
    auto& parts = *parts_;
    if (parts.executor.is_open())
        close();
    if (!parts.executor.open(renderer, texture_limit))
        return {CardStop::call, parts.executor.error()};
    parts.renderer = renderer;
    parts.texture_limit = texture_limit;
    parts.memory = memory;
    auto failure = scene::run_full_function_test(parts.executor, renderer, software);
    oa::base::float_precision::restore_program_float_control();
    if (failure.empty())
        return {};
    close();
    return {CardStop::function_test, std::move(failure)};
}

CardResult BattleCard::open_offscreen() {
    auto& parts = *parts_;
    close();
    // The battle is drawn into a target of its own, so the surface only
    // gives the renderer something to stand on.
    constexpr int side = 64;
    parts.surface.reset(SDL_CreateSurface(side, side, SDL_PIXELFORMAT_ARGB8888));
    if (!parts.surface)
        return {CardStop::call, std::string("SDL_CreateSurface: ") + SDL_GetError()};
    parts.own_renderer.reset(SDL_CreateSoftwareRenderer(parts.surface.get()));
    if (!parts.own_renderer)
        return {CardStop::call, std::string("SDL_CreateSoftwareRenderer: ") + SDL_GetError()};
    return open(parts.own_renderer.get(), 0, true, {});
}

bool BattleCard::is_open() const noexcept {
    return parts_->executor.is_open();
}

CardResult BattleCard::draw(const CardView& view) {
    auto& parts = *parts_;
    CardResult result{};
    parts.read_back.clear();
    try {
        parts.draw(view);
        result.read_back = std::move(parts.read_back);
    } catch (const Stopped& stopped) {
        result = stopped.result;
    } catch (const full::CardError& error) {
        result = {CardStop::call, error.what()};
    }
    oa::base::float_precision::restore_program_float_control();
    return result;
}

SDL_Texture* BattleCard::picture() const noexcept {
    const auto& parts = *parts_;
    return parts.drawn ? parts.executor.target_texture(parts.target) : nullptr;
}

const CardCounts& BattleCard::counts() const noexcept {
    return parts_->counts;
}

std::string BattleCard::read_back(std::span<uint32_t> pixels) {
    auto& parts = *parts_;
    SDL_Texture* picture = this->picture();
    if (picture == nullptr || pixels.size() != static_cast<std::size_t>(parts.width) *
                                                   static_cast<std::size_t>(parts.height))
        return "The battle has no picture of that size.";
    SDL_Texture* before = SDL_GetRenderTarget(parts.renderer);
    if (!SDL_SetRenderTarget(parts.renderer, picture))
        return std::string("SDL_SetRenderTarget: ") + SDL_GetError();
    const std::unique_ptr<SDL_Surface, Release> read{SDL_RenderReadPixels(parts.renderer, nullptr)};
    oa::base::card_copies::taken(pixels.size_bytes());
    std::string problem;
    if (!read)
        problem = std::string("SDL_RenderReadPixels: ") + SDL_GetError();
    else if (!SDL_ConvertPixels(
                 parts.width,
                 parts.height,
                 read->format,
                 read->pixels,
                 read->pitch,
                 SDL_PIXELFORMAT_XRGB8888,
                 pixels.data(),
                 parts.width * static_cast<int>(bytes_per_pixel)
             ))
        problem = std::string("SDL_ConvertPixels: ") + SDL_GetError();
    if (!SDL_SetRenderTarget(parts.renderer, before) && problem.empty())
        problem = std::string("SDL_SetRenderTarget: ") + SDL_GetError();
    constexpr uint32_t opaque = 0xff000000U;
    for (uint32_t& pixel : pixels)
        pixel |= opaque;
    return problem;
}

void BattleCard::drop_model_frames() noexcept {
    parts_->stage.models().drop_frames();
}

void BattleCard::close() noexcept {
    auto& parts = *parts_;
    if (parts.executor.is_open()) {
        parts.free_ground();
        parts.materials.close(parts.executor);
        parts.stage.destroy_pages();
        parts.free_target();
        supersampling::destroy_world_target(parts.executor, parts.world);
        parts.world = {};
        parts.executor.close();
        parts.stage.forget_card_pages();
    }
    parts.renderer = nullptr;
    parts.own_renderer.reset();
    parts.surface.reset();
}

CardPort offscreen_port(BattleCard& card) noexcept {
    return {
        &card,
        [](void* context) {
            auto& own = *static_cast<BattleCard*>(context);
            if (own.is_open())
                return true;
            const auto opened = own.open_offscreen();
            if (opened.stop != CardStop::none)
                throw std::runtime_error("The battle card could not be opened: " + opened.reason);
            return true;
        },
        nullptr,
        [](void* context, const CardView& view, CardCounts& counts) {
            auto& own = *static_cast<BattleCard*>(context);
            auto result = own.draw(view);
            if (result.stop != CardStop::none)
                throw std::runtime_error("The card could not draw the battle: " + result.reason);
            counts = own.counts();
            return result;
        },
        [](void* context, std::span<uint32_t> pixels) {
            const auto problem = static_cast<BattleCard*>(context)->read_back(pixels);
            if (!problem.empty())
                throw std::runtime_error(problem);
            return true;
        },
        nullptr,
        "SDL software card executor",
        [](void* context) { static_cast<BattleCard*>(context)->drop_model_frames(); }
    };
}

std::vector<uint32_t>
through_texture(std::span<const uint32_t> pixels, int32_t width, int32_t height) {
    std::vector<uint32_t> shown(pixels.size());
    const int pitch = width * static_cast<int>(bytes_per_pixel);
    const std::unique_ptr<SDL_Surface, Release> surface{
        SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_ARGB8888, shown.data(), pitch)
    };
    if (!surface)
        throw_present_error("SDL_CreateSurfaceFrom");
    const std::unique_ptr<SDL_Renderer, Release> renderer{
        SDL_CreateSoftwareRenderer(surface.get())
    };
    if (!renderer)
        throw_present_error("SDL_CreateSoftwareRenderer");
    TiledTexture texture;
    std::ignore = texture.ensure(
        renderer.get(), SDL_PIXELFORMAT_ARGB8888, width, height, 0, SDL_BLENDMODE_NONE
    );
    texture.update(
        reinterpret_cast<const uint8_t*>(pixels.data()), pitch, static_cast<int>(bytes_per_pixel)
    );
    draw_one_to_one(renderer.get(), texture, nullptr, nullptr, SDL_SCALEMODE_NEAREST);
    if (!SDL_FlushRenderer(renderer.get()))
        throw_present_error("SDL_FlushRenderer");
    return shown;
}

void report_card(std::ostream& report, const CardView& view, const CardCounts& counts) {
    report << "Card scene: " << view.width << 'x' << view.height;
    if (view.zoom != 1.0F)
        report << " at zoom " << view.zoom;
    if (counts.supersample > 1)
        report << ", " << counts.supersample << 'x' << counts.supersample << " samples a pixel";
    report << ", " << counts.terrain << " terrain quads, " << counts.sprites << " sprites, "
           << counts.meshes << " meshes, " << counts.shadows << " shadows, " << counts.shroud
           << " shroud tiles.\n";
}

} // namespace oa::app
