// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The light and the heat the card draws, held to the processor's picture of
// the same sources: on SDL's software renderer always, and on its renderer on
// a graphics card where the machine has one. Neither reads the battlefield
// back.
#include "renderer_effects.hpp"
#include "renderer_effects_mesh.hpp"
#include "oa/test/check.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <vector>

namespace {
using namespace oa::app;
using renderer_effects::Source;

constexpr int canvas_width = 320;
constexpr int canvas_height = 240;
constexpr SDL_Rect field{16, 8, 288, 216};
constexpr double seconds = 0.75;
constexpr int channels = 4;

using SurfaceOwner = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
using TextureOwner = std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)>;
using Bytes = std::vector<uint8_t>;

/// The world under the effects: smooth colour with an edge every 24 columns.
Bytes world_pixels(int width, int height) {
    Bytes pixels(std::size_t(width) * height * channels, 255);
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            auto* const pixel = pixels.data() + (std::size_t(y) * width + x) * channels;
            pixel[0] = static_cast<uint8_t>(30 + x / 4);
            pixel[1] = static_cast<uint8_t>(40 + y / 4);
            pixel[2] = (x / 24) % 2 == 0 ? 20 : 120;
        }
    return pixels;
}

Source light(float x, float y, float radius, std::array<float, 3> colour, float strength) {
    Source source;
    source.screen_x = x;
    source.screen_y = y;
    source.radius_pixels = radius;
    source.red = colour[0];
    source.green = colour[1];
    source.blue = colour[2];
    source.light = strength;
    return source;
}

/// Ground seen left of a column, fading over the eight pixels before it.
struct Edge {
    float column{};
};

float edge_share(const void* context, float x, float) {
    return std::clamp((static_cast<const Edge*>(context)->column - x) / 8, 0.0F, 1.0F);
}

bool edge_open(const void* context, float, float, float right, float) {
    return right <= static_cast<const Edge*>(context)->column - 8;
}

/// Draws the effects over the world on a renderer.
///
/// @param renderer the renderer
/// @param sources the sources, in the area's pixels
/// @param moved the world lies in a target of its own, as a zoomed-out one does
/// @param edge where the seen ground ends; null for ground all seen
/// @return the battlefield's pixels
Bytes drawn(
    SDL_Renderer* renderer, const std::vector<Source>& sources, bool moved, const Edge* edge
) {
    const int width = moved ? field.w + 2 : canvas_width;
    const int height = moved ? field.h + 2 : canvas_height;
    const auto target_of = [&] {
        return TextureOwner(
            SDL_CreateTexture(
                renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, width, height
            ),
            SDL_DestroyTexture
        );
    };
    const TextureOwner final_target = target_of();
    const TextureOwner picture(
        SDL_CreateTexture(
            renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, width, height
        ),
        SDL_DestroyTexture
    );
    const Bytes pixels = world_pixels(width, height);
    OA_CHECK(final_target && picture);
    OA_CHECK(SDL_UpdateTexture(picture.get(), nullptr, pixels.data(), width * channels));
    OA_CHECK(SDL_SetTextureScaleMode(picture.get(), SDL_SCALEMODE_NEAREST));
    OA_CHECK(SDL_SetTextureBlendMode(picture.get(), SDL_BLENDMODE_NONE));
    full_effects::CardEffects effects;
    const bool heat =
        std::ranges::any_of(sources, [](const Source& source) { return source.heat > 0; });
    SDL_Texture* const world =
        heat && !moved ? effects.begin_world(renderer, field, final_target.get()) : nullptr;
    OA_CHECK((world != nullptr) == (heat && !moved));
    OA_CHECK(SDL_SetRenderTarget(renderer, world != nullptr ? world : final_target.get()));
    OA_CHECK(SDL_RenderTexture(renderer, picture.get(), nullptr, nullptr));
    // As the card's frame leaves it: the world's texture stays the target.
    if (world == nullptr)
        OA_CHECK(SDL_SetRenderTarget(renderer, nullptr));
    renderer_effects_mesh::Scratch scratch;
    const std::string failure = effects.draw(
        renderer,
        field,
        moved ? final_target.get() : nullptr,
        1,
        [&](const full_effects::Place& place, full_effects::CardMesh& mesh) {
            renderer_effects_mesh::lay_out(
                sources,
                {true, true, true},
                seconds,
                {place.area.w,
                 place.area.h,
                 static_cast<float>(place.area.x),
                 static_cast<float>(place.area.y),
                 static_cast<float>(place.target_width),
                 static_cast<float>(place.target_height),
                 4,
                 0,
                 0},
                edge != nullptr ? renderer_effects_mesh::Sight{edge, edge_open, edge_share}
                                : renderer_effects_mesh::Sight{},
                scratch,
                mesh
            );
        },
        {},
        final_target.get(),
        world != nullptr
    );
    OA_CHECK(failure.empty());
    if (!failure.empty())
        std::fprintf(stderr, "%s\n", failure.c_str());
    OA_CHECK(SDL_GetRenderTarget(renderer) == (world != nullptr ? final_target.get() : nullptr));
    OA_CHECK(SDL_SetRenderTarget(renderer, final_target.get()));
    const SDL_Rect area = moved ? SDL_Rect{0, 0, width, height} : field;
    const SurfaceOwner read(SDL_RenderReadPixels(renderer, &area), SDL_DestroySurface);
    OA_CHECK(SDL_SetRenderTarget(renderer, nullptr));
    const SurfaceOwner rgba(
        read ? SDL_ConvertSurface(read.get(), SDL_PIXELFORMAT_RGBA32) : nullptr, SDL_DestroySurface
    );
    OA_CHECK(rgba != nullptr);
    Bytes result(std::size_t(area.w) * area.h * channels);
    for (int y = 0; rgba && y < area.h; ++y)
        std::copy_n(
            static_cast<const uint8_t*>(rgba->pixels) + std::size_t(y) * rgba->pitch,
            std::size_t(area.w) * channels,
            result.data() + std::size_t(y) * area.w * channels
        );
    return result;
}

/// The processor's picture of the same.
Bytes composed(const std::vector<Source>& sources, bool moved, const Edge* edge) {
    const int width = moved ? field.w + 2 : field.w;
    const int height = moved ? field.h + 2 : field.h;
    const int world_width = moved ? width : canvas_width;
    const Bytes world = world_pixels(world_width, moved ? height : canvas_height);
    Bytes pixels(std::size_t(width) * height * channels);
    std::vector<uint8_t> visibility;
    for (int y = 0; y < height; ++y) {
        std::copy_n(
            world.data() +
                (std::size_t(y + (moved ? 0 : field.y)) * world_width + (moved ? 0 : field.x)) *
                    channels,
            std::size_t(width) * channels,
            pixels.data() + std::size_t(y) * width * channels
        );
        for (int x = 0; edge != nullptr && x < width; ++x)
            visibility.push_back(
                static_cast<uint8_t>(edge_share(edge, static_cast<float>(x) + 0.5F, 0) * 255)
            );
    }
    renderer_effects::compose(
        {pixels, width, height, width * channels, channels, visibility, {}},
        sources,
        {true, true, true},
        seconds
    );
    return pixels;
}

/// Checks the card's picture against the processor's.
///
/// @param what the case, for a failure's line
/// @param most the most a channel may differ by
/// @param mean the most the channels may differ by on the mean
void matches(const char* what, const Bytes& got, const Bytes& want, int most, double mean) {
    OA_CHECK(got.size() == want.size());
    if (got.size() != want.size())
        return;
    int largest = 0;
    double sum = 0;
    for (std::size_t at = 0; at < got.size(); ++at) {
        if (at % channels == channels - 1)
            continue;
        const int difference = std::abs(int(got[at]) - int(want[at]));
        largest = std::max(largest, difference);
        sum += difference;
    }
    sum /= double(got.size()) / channels * (channels - 1);
    std::printf("%s: largest %d, mean %.4f\n", what, largest, sum);
    OA_CHECK(largest <= most);
    OA_CHECK(sum <= mean);
}

/// Draws a world whose battlefield's edges fall inside the target's pixels,
/// as a window scaled by part of a pixel has them.
///
/// @param renderer the renderer
/// @param read through the texture heat reads the world from, else straight to the target
/// @return the target's pixels
Bytes cut_edges(SDL_Renderer* renderer, bool read) {
    constexpr float scale = 1.3F;
    const TextureOwner final_target(
        SDL_CreateTexture(
            renderer,
            SDL_PIXELFORMAT_ARGB8888,
            SDL_TEXTUREACCESS_TARGET,
            canvas_width,
            canvas_height
        ),
        SDL_DestroyTexture
    );
    constexpr SDL_Rect cut{11, 7, 201, 133};
    full_effects::CardEffects effects;
    OA_CHECK(SDL_SetRenderTarget(renderer, final_target.get()));
    OA_CHECK(SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255) && SDL_RenderClear(renderer));
    OA_CHECK(SDL_SetRenderScale(renderer, scale, scale));
    if (read) {
        SDL_Texture* const world = effects.begin_world(renderer, cut, final_target.get());
        OA_CHECK(world != nullptr && SDL_SetRenderTarget(renderer, world));
    }
    const SDL_FRect filled{
        static_cast<float>(cut.x),
        static_cast<float>(cut.y),
        static_cast<float>(cut.w),
        static_cast<float>(cut.h)
    };
    OA_CHECK(SDL_SetRenderDrawColor(renderer, 90, 140, 200, 255));
    OA_CHECK(SDL_RenderFillRect(renderer, &filled));
    if (read) {
        const std::string failure = effects.draw(
            renderer,
            cut,
            nullptr,
            1,
            [](const full_effects::Place&, full_effects::CardMesh& mesh) { mesh.clear(); },
            {},
            final_target.get(),
            true
        );
        OA_CHECK(failure.empty());
    }
    const SurfaceOwner pixels(SDL_RenderReadPixels(renderer, nullptr), SDL_DestroySurface);
    OA_CHECK(SDL_SetRenderScale(renderer, 1, 1));
    OA_CHECK(SDL_SetRenderTarget(renderer, nullptr));
    OA_CHECK(pixels != nullptr);
    Bytes result;
    for (int y = 0; pixels && y < pixels->h; ++y) {
        const auto* const row = static_cast<const uint8_t*>(pixels->pixels) + y * pixels->pitch;
        result.insert(result.end(), row, row + std::size_t(pixels->w) * channels);
    }
    return result;
}

/// Checks a renderer's effects.
///
/// @param renderer the renderer
/// @param blends it samples between texels, as every graphics card does;
///        SDL's software renderer takes the nearest, so that heat that moves
///        an edge by part of a pixel moves it by a whole one or not at all
void check_renderer(SDL_Renderer* renderer, bool blends) {
    const auto most = [blends](int on_a_card, int on_the_processor) {
        return blends ? on_a_card : on_the_processor;
    };
    const uint64_t reads = full_effects::world_reads();
    // A white light, an orange one over part of it, and one past an edge of
    // the battlefield.
    std::vector<Source> lights{
        light(80, 70, 60, {1, 1, 1}, 0.8F),
        light(120, 90, 45, {1, 0.45F, 0.1F}, 1.5F),
        light(-10, 200, 50, {0.2F, 0.6F, 1}, 2)
    };
    for (const bool moved : {false, true})
        matches(
            moved ? "lights, moved" : "lights",
            drawn(renderer, lights, moved, nullptr),
            composed(lights, moved, nullptr),
            most(3, 8),
            0.5
        );
    // A wreck's glow, past what a vertex's colour holds.
    lights[0].glow = 2;
    matches(
        "glow",
        drawn(renderer, lights, false, nullptr),
        composed(lights, false, nullptr),
        most(4, 24),
        0.5
    );
    const Edge edge{100};
    matches(
        "lights at an edge of sight",
        drawn(renderer, lights, false, &edge),
        composed(lights, false, &edge),
        most(4, 16),
        0.5
    );
    const auto unlit = drawn(renderer, lights, false, &edge);
    const auto world = composed({}, false, nullptr);
    for (int y = 0; y < field.h; ++y)
        for (int x = 100; x < field.w; ++x)
            for (int channel = 0; channel < 3; ++channel) {
                const auto at = (std::size_t(y) * field.w + x) * channels + channel;
                if (unlit[at] != world[at]) {
                    OA_CHECK(unlit[at] == world[at]);
                    return;
                }
            }
    // Heat alone, then with its light. The card samples between two pixels
    // in steps of its own.
    std::vector<Source> heated{light(150, 100, 50, {1, 0.5F, 0.2F}, 0)};
    heated[0].heat = 1;
    heated[0].phase = 0.5F;
    for (const bool moved : {false, true})
        matches(
            moved ? "heat, moved" : "heat",
            drawn(renderer, heated, moved, nullptr),
            composed(heated, moved, nullptr),
            most(4, 100),
            blends ? 0.01 : 0.2
        );
    OA_CHECK(composed(heated, false, nullptr) != world);
    heated[0].light = 1;
    matches(
        "heat and light",
        drawn(renderer, heated, false, nullptr),
        composed(heated, false, nullptr),
        most(5, 110),
        0.3
    );
    // A battlefield whose edges cut pixels keeps every pixel it covers.
    OA_CHECK(cut_edges(renderer, true) == cut_edges(renderer, false));
    // Nothing reached: the world as it is.
    matches("none", drawn(renderer, {}, false, nullptr), world, 0, 0);
    OA_CHECK(full_effects::world_reads() == reads);
}

/// Lays light over ground half seen at many zooms and places: each of the
/// sight's lines is laid once, however its place rounds.
void sight_lines_end() {
    constexpr int wide = 1280;
    constexpr int high = 720;
    const Edge edge{600};
    const std::vector<Source> lights{light(600, 300, 400, {1, 1, 1}, 1)};
    renderer_effects_mesh::Scratch scratch;
    full_effects::CardMesh mesh;
    for (const float pitch : {5.12F, 8.0F, 10.4F, 32.0F / 3, 16.1F})
        for (int step = 0; step < 100; ++step) {
            const float through = -0.0137F * pitch * static_cast<float>(step);
            renderer_effects_mesh::lay_out(
                lights,
                {true, false, false},
                seconds,
                {wide, high, 0, 0, wide, high, pitch, through, through},
                {&edge, edge_open, edge_share},
                scratch,
                mesh
            );
            const auto columns = static_cast<std::size_t>(800 / pitch) + 3;
            const auto rows = static_cast<std::size_t>(high / pitch) + 3;
            OA_CHECK(!mesh.lights.empty());
            OA_CHECK(mesh.lights.size() <= columns * rows * 4);
        }
}
} // namespace

int main() {
    sight_lines_end();
    {
        const SurfaceOwner canvas(
            SDL_CreateSurface(canvas_width, canvas_height, SDL_PIXELFORMAT_RGBA32),
            SDL_DestroySurface
        );
        SDL_Renderer* const renderer = canvas ? SDL_CreateSoftwareRenderer(canvas.get()) : nullptr;
        OA_CHECK(renderer != nullptr);
        OA_CHECK(!full_effects::CardEffects::draws_with(renderer));
        check_renderer(renderer, false);
        SDL_DestroyRenderer(renderer);
    }
#if SDL_VERSION_ATLEAST(3, 4, 0)
    SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
    if (SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        if (SDL_Renderer* const renderer = SDL_CreateGPURenderer(nullptr, nullptr);
            renderer != nullptr) {
            OA_CHECK(full_effects::CardEffects::draws_with(renderer));
            std::printf("on the graphics card:\n");
            check_renderer(renderer, true);
            SDL_DestroyRenderer(renderer);
        } else {
            std::printf("no renderer on a graphics card: %s\n", SDL_GetError());
        }
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
#endif
    return oa::test::check_exit_status();
}
