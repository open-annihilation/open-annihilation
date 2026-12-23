// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The two reference shaders run by the live renderer on a graphics card,
// read back: Predator Cloak draws a half-transparent unit as the stripes
// behind it, bent, with nothing of the unit's own colour but a trace;
// Damage Flash brightens a unit toward warm white; a shader the compiler
// refuses leaves its unit drawn as it was. Skipped where SDL opens no
// graphics device.

#include "renderer_live_gpu.hpp"

#include "oa/present/shader_packs.hpp"
#include "oa/present/shader_packs/compile.hpp"
#include "oa/present/shader_packs/unit_shading.hpp"
#include "oa/test/check.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

namespace gpu = oa::app::renderer_live_gpu;
namespace shaders = oa::present::shader_packs;

constexpr int skipped = 77;
constexpr uint32_t size = 40;
constexpr std::array<float, 12> classic_projection{1, 0, 0, 0, 0, -0.5F, 1, 0, 0, 1, 0.5F, 0};
// Four texels: red and green for the ground's stripes, blue unused, and
// magenta, the unit's own colour. The stripes hold no blue, so any blue
// inside the unit beyond the cloak's trace is the unit's own.
constexpr uint32_t atlas_width = 4;
constexpr uint32_t atlas_height = 1;
const std::vector<uint8_t> atlas{
    255,
    0,
    0,
    255,
    0,
    255,
    0,
    255,
    0,
    0,
    255,
    255,
    255,
    0,
    255,
    255,
};

/// The ground: stripes four pixels wide across the picture, at height 0.
/// The unit: a magenta square at height 4, at the given opacity.
std::vector<gpu::Vertex> frame(float unit_opacity, bool with_unit) {
    std::vector<gpu::Vertex> vertices;
    const auto quad = [&](float left,
                          float right,
                          float front,
                          float back,
                          float height,
                          float u_left,
                          float u_right,
                          float opacity) {
        gpu::Vertex a{left, height, front, u_left, 0.5F};
        a.opacity = opacity;
        gpu::Vertex b = a, c = a, d = a;
        b.x = c.x = right;
        b.u = c.u = u_right;
        c.z = d.z = back;
        vertices.insert(vertices.end(), {a, b, d, b, c, d});
    };
    constexpr float stripe = 4;
    for (float left = 0; left < size; left += stripe) {
        const float texel = static_cast<float>(static_cast<int>(left / stripe) % 2);
        const float u = (texel + 0.5F) / atlas_width;
        quad(left, left + stripe, 0, 48, 0, u, u, 1);
    }
    if (with_unit)
        quad(10, 30, 14, 34, 4, 3.5F / atlas_width, 3.5F / atlas_width, unit_opacity);
    return vertices;
}

/// Draws a frame and reads it back.
gpu::Result draw(
    gpu::Context& context, const std::vector<gpu::Vertex>& vertices, std::vector<uint8_t>& picture
) {
    std::string error;
    const gpu::Result result = gpu::render(
        context,
        vertices,
        atlas,
        atlas_width,
        atlas_height,
        1,
        size,
        size,
        classic_projection,
        picture,
        error,
        1
    );
    if (result != gpu::Result::success)
        std::printf("render: %s\n", error.c_str());
    return result;
}

/// One pixel's red, green and blue.
std::array<int, 3> pixel(const std::vector<uint8_t>& picture, uint32_t x, uint32_t y) {
    const std::size_t at = (std::size_t{y} * size + x) * 4;
    return {picture[at], picture[at + 1], picture[at + 2]};
}

/// Whether a colour holds no more blue than the cloak's trace of the unit:
/// the stripes, or a filtered mix of them, bent or not.
bool ground_colour(const std::array<int, 3>& colour) {
    constexpr int trace_most = 12;
    return colour[2] <= trace_most;
}

/// Whether two colours differ by more than filtering at a stripe's edge
/// could make them.
bool moved(const std::array<int, 3>& left, const std::array<int, 3>& right) {
    constexpr int moved_least = 40;
    return std::abs(left[0] - right[0]) > moved_least || std::abs(left[1] - right[1]) > moved_least;
}

shaders::InstalledShader reference(const char* folder, int32_t priority) {
    shaders::InstalledShader entry;
    std::string error;
    entry.pack_id = "example-units";
    entry.priority = priority;
    OA_CHECK(
        shaders::load_shader_folder(
            std::filesystem::path(OA_EXAMPLE_SHADERS) / folder, entry.shader, error
        )
    );
    return entry;
}

} // namespace

int main() {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::printf("SKIP: video initialization: %s\n", SDL_GetError());
        return skipped;
    }
    if (!shaders::compiler_built()) {
        std::printf("SKIP: this build cannot compile shaders\n");
        return skipped;
    }
    gpu::Context context;
    std::vector<uint8_t> plain;
    const gpu::Result first = draw(context, frame(0.5F, true), plain);
    if (first == gpu::Result::unavailable) {
        std::printf("SKIP: no graphics device\n");
        return skipped;
    }
    OA_CHECK(first == gpu::Result::success);
    std::vector<uint8_t> ground_only;
    OA_CHECK(draw(context, frame(1, false), ground_only) == gpu::Result::success);

    shaders::InstalledShader broken = reference("damage-flash", -1);
    broken.shader.source = "vec4 oa_unit_colour(vec4 standard) { return standard * missing; }\n";
    shaders::UnitShading shading;
    shading.set_shaders({reference("predator-cloak", 2), reference("damage-flash", 1), broken});
    OA_CHECK(shading.shaders()[0].shader.manifest.id == "predator-cloak");
    OA_CHECK(shading.shaders()[1].shader.manifest.id == "damage-flash");
    // The unit is the frame's last six vertices.
    const std::vector<gpu::Vertex> cloaked = frame(0.5F, true);
    shaders::UnitInputs inputs;
    inputs.health = 1;
    inputs.build = 1;
    inputs.cloaked = true;
    inputs.time = 1.5F;
    std::array<gpu::PackShadedRange, 1> ranges{
        {{cloaked.size() - 6, 6, 0, shaders::unit_block(inputs)}}
    };
    context.pack_shading = &shading;
    context.pack_shaded = ranges;
    std::vector<uint8_t> cloak;
    // The first frame compiles the set; the refused shader's line goes to
    // the log.
    std::ostringstream log;
    std::streambuf* const kept_log = std::cerr.rdbuf(log.rdbuf());
    OA_CHECK(draw(context, cloaked, cloak) == gpu::Result::success);
    std::cerr.rdbuf(kept_log);
    std::printf("%s", log.str().c_str());
    OA_CHECK(
        log.str().find(
            "open-annihilation: graphics pack example-units: damage-flash: "
            "damage-flash.glsl:1: "
        ) != std::string::npos
    );
    OA_CHECK(log.str().find("missing") != std::string::npos);
    OA_CHECK(shading.state(0) == shaders::ShaderState::ready);
    OA_CHECK(shading.state(1) == shaders::ShaderState::ready);
    OA_CHECK(shading.state(2) == shaders::ShaderState::failed);

    // Inside the unit: the standard cloak shows the unit's magenta half
    // over the stripes; Predator Cloak shows only stripes, some of them
    // moved from where the ground alone has them.
    int magenta_plain = 0;
    int stripes = 0;
    int bent = 0;
    int inside = 0;
    for (uint32_t y = 14; y < 30; ++y)
        for (uint32_t x = 12; x < 28; ++x) {
            ++inside;
            const auto standard = pixel(plain, x, y);
            magenta_plain += standard[2] > 100 ? 1 : 0;
            const auto shimmer = pixel(cloak, x, y);
            stripes += ground_colour(shimmer) ? 1 : 0;
            bent += moved(shimmer, pixel(ground_only, x, y)) ? 1 : 0;
        }
    std::printf(
        "cloak: %d of %d pixels magenta plain, %d stripes, %d bent\n",
        magenta_plain,
        inside,
        stripes,
        bent
    );
    OA_CHECK(magenta_plain > inside / 2);
    OA_CHECK(stripes == inside);
    OA_CHECK(bent > 0);
    OA_CHECK(bent < inside);
    // Outside the unit the picture is the scene's.
    OA_CHECK(pixel(cloak, 2, 2) == pixel(plain, 2, 2));

    // Damage Flash on an opaque unit: magenta toward warm white. At oa_time
    // 0 the pulse is 0.6, so the weight is 0.45 * 0.6 = 0.27 at full health.
    const std::vector<gpu::Vertex> opaque = frame(1, true);
    std::vector<uint8_t> unflashed;
    context.pack_shading = nullptr;
    context.pack_shaded = {};
    OA_CHECK(draw(context, opaque, unflashed) == gpu::Result::success);
    inputs.cloaked = false;
    inputs.damage = 1;
    inputs.time = 0;
    ranges[0] = {opaque.size() - 6, 6, 1, shaders::unit_block(inputs)};
    context.pack_shading = &shading;
    context.pack_shaded = ranges;
    std::vector<uint8_t> flash;
    OA_CHECK(draw(context, opaque, flash) == gpu::Result::success);
    const auto before = pixel(unflashed, 20, 22);
    const auto after = pixel(flash, 20, 22);
    std::printf(
        "flash: (%d, %d, %d) to (%d, %d, %d)\n",
        before[0],
        before[1],
        before[2],
        after[0],
        after[1],
        after[2]
    );
    OA_CHECK(before[0] == 255 && before[1] == 0 && before[2] == 255);
    // 0.27 * 0.92 of 255 is 63; 1 - 0.27 * 0.15 of 255 is 245.
    OA_CHECK(std::abs(after[1] - 63) <= 2);
    OA_CHECK(std::abs(after[2] - 245) <= 2);
    OA_CHECK(after[0] == 255);

    // The refused shader draws its unit as the scene does.
    ranges[0].shader = 2;
    std::vector<uint8_t> refused;
    OA_CHECK(draw(context, opaque, refused) == gpu::Result::success);
    OA_CHECK(refused == unflashed);
    return oa::test::check_exit_status();
}
