// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Full's effects over the world the card drew: laid over it by the card, or
// drawn by the processor over a readback and uploaded.
#include "oa/present/card_scene/full_effects.hpp"
#include "oa/base/card_copies.hpp"
#include "oa/present/renderer/render_state.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace oa::app::full_effects {
namespace {
/// Bytes a pixel of the readback, its RGBA copy and the upload holds.
constexpr uint64_t pixel_bytes = 4;
/// The falloff picture's edge, in texels.
constexpr int falloff_edge = 128;

std::atomic<uint64_t> reads_of_the_world{0};
} // namespace

std::string find_place(
    SDL_Renderer* renderer,
    const SDL_Rect& battlefield,
    SDL_Texture* moved_target,
    uint32_t moved_factor,
    Place& place
) {
    place = {};
    if (moved_target != nullptr) {
        place.scale_x = place.scale_y = static_cast<float>(moved_factor);
        place.origin_x = place.origin_y = -1.0F;
        place.area = {
            0,
            0,
            static_cast<int>((battlefield.w + 2) * moved_factor),
            static_cast<int>((battlefield.h + 2) * moved_factor)
        };
        place.target_width = moved_target->w;
        place.target_height = moved_target->h;
        place.covered = place.area;
        return {};
    }
    int logical_width = 0;
    int logical_height = 0;
    SDL_RendererLogicalPresentation mode = SDL_LOGICAL_PRESENTATION_DISABLED;
    SDL_FRect presentation{};
    float& scale_x = place.scale_x;
    float& scale_y = place.scale_y;
    if (!SDL_GetRenderLogicalPresentation(renderer, &logical_width, &logical_height, &mode) ||
        !SDL_GetRenderLogicalPresentationRect(renderer, &presentation) ||
        !SDL_GetRenderScale(renderer, &scale_x, &scale_y))
        return ("the effects window coordinates: " + std::string(SDL_GetError()));
    if (mode != SDL_LOGICAL_PRESENTATION_DISABLED && logical_width > 0 && logical_height > 0) {
        scale_x *= presentation.w / static_cast<float>(logical_width);
        scale_y *= presentation.h / static_cast<float>(logical_height);
    } else {
        presentation.x = presentation.y = 0.0F;
    }
    const float left = presentation.x + static_cast<float>(battlefield.x) * scale_x;
    const float top = presentation.y + static_cast<float>(battlefield.y) * scale_y;
    const float right = left + static_cast<float>(battlefield.w) * scale_x;
    const float bottom = top + static_cast<float>(battlefield.h) * scale_y;
    SDL_Rect& area = place.area;
    area = {
        static_cast<int>(std::ceil(left)),
        static_cast<int>(std::ceil(top)),
        static_cast<int>(std::floor(right)) - static_cast<int>(std::ceil(left)),
        static_cast<int>(std::floor(bottom)) - static_cast<int>(std::ceil(top))
    };
    if (!SDL_GetCurrentRenderOutputSize(renderer, &place.target_width, &place.target_height))
        return "the effects output size: " + std::string(SDL_GetError());
    const int shown_right = std::min(area.x + area.w, place.target_width);
    const int shown_bottom = std::min(area.y + area.h, place.target_height);
    area.x = std::max(area.x, 0);
    area.y = std::max(area.y, 0);
    area.w = std::max(shown_right - area.x, 0);
    area.h = std::max(shown_bottom - area.y, 0);
    SDL_Rect& covered = place.covered;
    covered.x = std::max(static_cast<int>(std::floor(left)), 0);
    covered.y = std::max(static_cast<int>(std::floor(top)), 0);
    covered.w =
        std::max(std::min(static_cast<int>(std::ceil(right)), place.target_width) - covered.x, 0);
    covered.h =
        std::max(std::min(static_cast<int>(std::ceil(bottom)), place.target_height) - covered.y, 0);
    place.origin_x = (static_cast<float>(area.x) - left) / scale_x;
    place.origin_y = (static_cast<float>(area.y) - top) / scale_y;
    return {};
}

Upload::~Upload() {
    reset();
}

void Upload::reset() noexcept {
    SDL_DestroyTexture(texture);
    texture = nullptr;
    width = height = 0;
}

std::string compose(
    SDL_Renderer* renderer,
    Upload& upload,
    const SDL_Rect& battlefield,
    SDL_Texture* moved_target,
    uint32_t moved_factor,
    const std::function<void(const Pixels&)>& process,
    const SDL_FRect* effect_bounds,
    const std::function<bool(uint64_t bytes)>& fits,
    SDL_Texture* final_target,
    Pass pass
) {
    RenderState saved(renderer);
    std::optional<RenderState> moved_state;
    Place place;
    if (moved_target != nullptr) {
        if (!SDL_SetRenderTarget(renderer, moved_target))
            return ("the effects world target: " + std::string(SDL_GetError()));
        moved_state.emplace(renderer);
        if (!SDL_SetRenderScale(renderer, 1.0F, 1.0F) ||
            !SDL_SetRenderViewport(renderer, nullptr) || !SDL_SetRenderClipRect(renderer, nullptr))
            return ("the effects target coordinates: " + std::string(SDL_GetError()));
    }
    if (const std::string failure =
            find_place(renderer, battlefield, moved_target, moved_factor, place);
        !failure.empty())
        return failure;
    if (moved_target == nullptr)
        saved.use_target_pixels(final_target);
    auto& [area, origin_x, origin_y, scale_x, scale_y, target_w, target_h, covered] = place;
    int row_offset = 0;
    if (effect_bounds != nullptr) {
        // Clamp before conversion: an off-screen source may be far outside the target.
        const int left = static_cast<int>(
            std::clamp(std::floor((effect_bounds->x - origin_x) * scale_x), 0.0F, float(area.w))
        );
        const int top = static_cast<int>(
            std::clamp(std::floor((effect_bounds->y - origin_y) * scale_y), 0.0F, float(area.h))
        );
        const int right = static_cast<int>(std::clamp(
            std::ceil((effect_bounds->x + effect_bounds->w - origin_x) * scale_x),
            0.0F,
            float(area.w)
        ));
        const int bottom = static_cast<int>(std::clamp(
            std::ceil((effect_bounds->y + effect_bounds->h - origin_y) * scale_y),
            0.0F,
            float(area.h)
        ));
        row_offset = top;
        area.x += left;
        area.y += top;
        area.w = std::max(0, right - left);
        area.h = std::max(0, bottom - top);
        origin_x += float(left) / scale_x;
        origin_y += float(top) / scale_y;
    }
    if (area.w > 0 && area.h > 0) {
        // The readback and its RGBA copy are held at once, or the light
        // pass's layer alone, with the upload when it must grow to take them.
        const bool read_world = pass == Pass::world;
        const uint64_t area_bytes = uint64_t(area.w) * uint64_t(area.h) * pixel_bytes;
        uint64_t held = (read_world ? 2 : 1) * area_bytes;
        if (!upload.texture || upload.width < area.w || upload.height < area.h)
            held += uint64_t(std::max(upload.width, area.w)) *
                    uint64_t(std::max(upload.height, area.h)) * pixel_bytes;
        if (fits && !fits(held))
            return "the effects " + std::string(read_world ? "readback" : "light") + " of " +
                   std::to_string(area.w) + "x" + std::to_string(area.h) +
                   " would leave too little memory";
        using SurfaceOwner = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
        SurfaceOwner rgba(nullptr, SDL_DestroySurface);
        if (read_world) {
            // Reading waits for the card to finish the world.
            ++reads_of_the_world;
            oa::base::card_copies::taken(static_cast<std::size_t>(area.w) * area.h * 4);
            const SurfaceOwner read(SDL_RenderReadPixels(renderer, &area), SDL_DestroySurface);
            rgba.reset(read ? SDL_ConvertSurface(read.get(), SDL_PIXELFORMAT_RGBA32) : nullptr);
        } else {
            // Opaque black, to which the light is added; the card adds the
            // layer to the world at its full alpha.
            rgba.reset(SDL_CreateSurface(area.w, area.h, SDL_PIXELFORMAT_RGBA32));
            if (rgba && !SDL_FillSurfaceRect(
                            rgba.get(), nullptr, SDL_MapSurfaceRGBA(rgba.get(), 0, 0, 0, 255)
                        ))
                rgba.reset();
        }
        if (!rgba)
            return (
                (read_world ? "reading the effects world: " : "making the effects light: ") +
                std::string(SDL_GetError())
            );
        process(
            {{static_cast<uint8_t*>(rgba->pixels), static_cast<std::size_t>(rgba->pitch) * rgba->h},
             static_cast<uint32_t>(rgba->w),
             static_cast<uint32_t>(rgba->h),
             static_cast<uint32_t>(rgba->pitch),
             origin_x,
             origin_y,
             scale_x,
             scale_y,
             row_offset}
        );
        if (!upload.texture || upload.width < rgba->w || upload.height < rgba->h) {
            const int width = std::max(upload.width, rgba->w);
            const int height = std::max(upload.height, rgba->h);
            upload.reset();
            upload.texture = SDL_CreateTexture(
                renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, width, height
            );
            if (!upload.texture)
                return "allocating the effects upload: " + std::string(SDL_GetError());
            upload.width = width;
            upload.height = height;
        }
        const SDL_FRect destination{
            static_cast<float>(area.x),
            static_cast<float>(area.y),
            static_cast<float>(rgba->w),
            static_cast<float>(rgba->h)
        };
        const SDL_Rect updated{0, 0, rgba->w, rgba->h};
        const SDL_FRect source{0, 0, static_cast<float>(rgba->w), static_cast<float>(rgba->h)};
        oa::base::card_copies::sent(static_cast<std::size_t>(rgba->pitch) * rgba->h);
        if (!SDL_UpdateTexture(upload.texture, &updated, rgba->pixels, rgba->pitch) ||
            !SDL_SetTextureBlendMode(
                upload.texture, read_world ? SDL_BLENDMODE_NONE : SDL_BLENDMODE_ADD
            ) ||
            !SDL_SetTextureScaleMode(upload.texture, SDL_SCALEMODE_NEAREST) ||
            !SDL_RenderTexture(renderer, upload.texture, &source, &destination))
            return ("presenting the effects world: " + std::string(SDL_GetError()));
    }

    return {};
}

void CardMesh::clear() noexcept {
    heat.clear();
    heat_indices.clear();
    lights.clear();
    light_indices.clear();
}

float falloff_share(float x, float y) noexcept {
    const float falloff = std::max(0.0F, 1 - x * x - y * y);
    return falloff * falloff;
}

uint64_t world_reads() noexcept {
    return reads_of_the_world.load(std::memory_order_relaxed);
}

CardEffects::~CardEffects() {
    reset();
}

void CardEffects::reset() noexcept {
    SDL_DestroyTexture(world_);
    SDL_DestroyTexture(falloff_);
    forget();
}

void CardEffects::forget() noexcept {
    world_ = nullptr;
    falloff_ = nullptr;
    world_width_ = world_height_ = 0;
}

bool CardEffects::draws_with(SDL_Renderer* renderer) noexcept {
    const char* const name = SDL_GetRendererName(renderer);
    return name != nullptr && std::string_view(name) != SDL_SOFTWARE_RENDERER;
}

bool CardEffects::hold_world(
    SDL_Renderer* renderer, int width, int height, const std::function<bool(uint64_t bytes)>& fits
) {
    if (world_ != nullptr && world_width_ == width && world_height_ == height)
        return true;
    SDL_DestroyTexture(world_);
    world_ = nullptr;
    world_width_ = world_height_ = 0;
    if (width <= 0 || height <= 0 ||
        (fits && !fits(uint64_t(width) * uint64_t(height) * pixel_bytes)))
        return false;
    world_ = SDL_CreateTexture(
        renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, width, height
    );
    if (world_ == nullptr || !SDL_SetTextureBlendMode(world_, SDL_BLENDMODE_NONE)) {
        SDL_DestroyTexture(world_);
        world_ = nullptr;
        return false;
    }
    world_width_ = width;
    world_height_ = height;
    return true;
}

bool CardEffects::hold_falloff(SDL_Renderer* renderer) {
    if (falloff_ != nullptr)
        return true;
    std::vector<uint8_t> texels(std::size_t{falloff_edge} * falloff_edge * pixel_bytes, 255);
    for (int y = 0; y < falloff_edge; ++y)
        for (int x = 0; x < falloff_edge; ++x) {
            const auto from_centre = [](int texel) {
                return (static_cast<float>(texel) + 0.5F) * 2 / falloff_edge - 1;
            };
            const float share = falloff_share(from_centre(x), from_centre(y));
            const auto level = static_cast<uint8_t>(std::lround(share * 255));
            auto* const texel =
                texels.data() + (std::size_t(y) * falloff_edge + std::size_t(x)) * pixel_bytes;
            std::fill_n(texel, 3, level);
        }
    falloff_ = SDL_CreateTexture(
        renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, falloff_edge, falloff_edge
    );
    if (falloff_ != nullptr &&
        SDL_UpdateTexture(
            falloff_, nullptr, texels.data(), falloff_edge * static_cast<int>(pixel_bytes)
        ) &&
        SDL_SetTextureBlendMode(falloff_, SDL_BLENDMODE_ADD) &&
        SDL_SetTextureScaleMode(falloff_, SDL_SCALEMODE_LINEAR))
        return true;
    SDL_DestroyTexture(falloff_);
    falloff_ = nullptr;
    return false;
}

SDL_Texture* CardEffects::begin_world(
    SDL_Renderer* renderer,
    const SDL_Rect& battlefield,
    SDL_Texture* final_target,
    const std::function<bool(uint64_t bytes)>& fits
) {
    const RenderState saved(renderer);
    if (!SDL_SetRenderTarget(renderer, final_target))
        return nullptr;
    Place place;
    if (!find_place(renderer, battlefield, nullptr, 1, place).empty())
        return nullptr;
    int logical_width = 0;
    int logical_height = 0;
    SDL_RendererLogicalPresentation mode = SDL_LOGICAL_PRESENTATION_DISABLED;
    float scale_x = 1;
    float scale_y = 1;
    SDL_GetRenderLogicalPresentation(renderer, &logical_width, &logical_height, &mode);
    SDL_GetRenderScale(renderer, &scale_x, &scale_y);
    if (!hold_world(renderer, place.target_width, place.target_height, fits) ||
        !SDL_SetRenderTarget(renderer, world_) ||
        !SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED) ||
        !SDL_SetRenderScale(renderer, 1, 1) || !SDL_SetRenderViewport(renderer, nullptr) ||
        !SDL_SetRenderClipRect(renderer, nullptr) ||
        !SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255) || !SDL_RenderClear(renderer) ||
        !SDL_SetRenderLogicalPresentation(renderer, logical_width, logical_height, mode) ||
        !SDL_SetRenderScale(renderer, scale_x, scale_y))
        return nullptr;
    return world_;
}

std::string CardEffects::draw(
    SDL_Renderer* renderer,
    const SDL_Rect& battlefield,
    SDL_Texture* moved_target,
    uint32_t moved_factor,
    const std::function<void(const Place&, CardMesh&)>& lay_out,
    const std::function<bool(uint64_t bytes)>& fits,
    SDL_Texture* final_target,
    bool world_drawn
) {
    const auto failed = [](std::string_view step) {
        return std::string(step) + ": " + SDL_GetError();
    };
    // Drawing the world left its texture the target: what the frame draws
    // after the effects goes over the final one.
    if (world_drawn && !SDL_SetRenderTarget(renderer, final_target))
        return failed("the frame's target");
    const RenderState saved(renderer);
    SDL_Texture* const onto = moved_target != nullptr ? moved_target : final_target;
    if (!SDL_SetRenderTarget(renderer, onto))
        return failed("the effects target");
    const RenderState target_state(renderer);
    Place place;
    if (std::string failure = find_place(renderer, battlefield, moved_target, moved_factor, place);
        !failure.empty())
        return failure;
    target_state.use_target_pixels(onto);
    const SDL_FRect covered{
        static_cast<float>(place.covered.x),
        static_cast<float>(place.covered.y),
        static_cast<float>(place.covered.w),
        static_cast<float>(place.covered.h)
    };
    // The world first, so that the frame has it whatever fails after.
    if (world_drawn && (!SDL_SetTextureScaleMode(world_, SDL_SCALEMODE_NEAREST) ||
                        !SDL_RenderTexture(renderer, world_, &covered, &covered)))
        return failed("the effects world");
    if (place.area.w <= 0 || place.area.h <= 0)
        return {};
    lay_out(place, mesh_);
    if (!mesh_.heat_indices.empty()) {
        if (!world_drawn) {
            // The world is in a target of its own: the heat reads a copy of it.
            if (moved_target == nullptr)
                return "the effects world is on the window";
            if (!hold_world(renderer, place.target_width, place.target_height, fits))
                return "the effects copy of the world would leave too little memory";
            SDL_BlendMode blend = SDL_BLENDMODE_NONE;
            SDL_ScaleMode scale = SDL_SCALEMODE_LINEAR;
            SDL_GetTextureBlendMode(moved_target, &blend);
            SDL_GetTextureScaleMode(moved_target, &scale);
            saved.use_target_pixels(world_);
            const bool copied = SDL_SetTextureBlendMode(moved_target, SDL_BLENDMODE_NONE) &&
                                SDL_SetTextureScaleMode(moved_target, SDL_SCALEMODE_NEAREST) &&
                                SDL_RenderTexture(renderer, moved_target, &covered, &covered);
            const std::string copy_failure = copied ? "" : failed("the effects copy of the world");
            SDL_SetTextureBlendMode(moved_target, blend);
            SDL_SetTextureScaleMode(moved_target, scale);
            target_state.use_target_pixels(onto);
            if (!copied)
                return copy_failure;
        }
        if (!SDL_SetRenderClipRect(renderer, &place.area) ||
            !SDL_SetTextureScaleMode(world_, SDL_SCALEMODE_LINEAR) ||
            !SDL_RenderGeometry(
                renderer,
                world_,
                mesh_.heat.data(),
                static_cast<int>(mesh_.heat.size()),
                mesh_.heat_indices.data(),
                static_cast<int>(mesh_.heat_indices.size())
            ))
            return failed("the heat distortion");
    }
    if (!mesh_.light_indices.empty() &&
        (!hold_falloff(renderer) || !SDL_SetRenderClipRect(renderer, &place.area) ||
         !SDL_RenderGeometry(
             renderer,
             falloff_,
             mesh_.lights.data(),
             static_cast<int>(mesh_.lights.size()),
             mesh_.light_indices.data(),
             static_cast<int>(mesh_.light_indices.size())
         )))
        return failed("the effects light");
    return {};
}
} // namespace oa::app::full_effects
