// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/display.hpp"
#include "oa/present/drawing/span_sample.hpp"
#include "oa/present/model/mesh_raster.hpp"
#include "oa/present/palette_tables.hpp"
#include "oa/present/span_sample.hpp"
#include "oa/present/surface.hpp"

#include <array>
#include <cmath>
#include <utility>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {

int failures = 0;

#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #x);             \
            ++failures;                                                                            \
        }                                                                                          \
    } while (false)

using namespace oa::present;
using oa::Sprite;

// 16x16 surface whose texel at (x, y) is y * 16 + x.
SurfaceBuffer ramp_surface() {
    auto b = create_surface(16, 16);
    for (int i = 0; i < 256; ++i)
        b.pixels[static_cast<std::size_t>(i)] = static_cast<uint8_t>(i);
    return b;
}

uint8_t texel(int x, int y) {
    return static_cast<uint8_t>(y * 16 + x);
}

void test_line_straight() {
    const auto b = ramp_surface();
    std::array<uint8_t, 16> out{};
    sample_surface_line(out.data(), b.surface, 2, 3, 9, 3, 8);
    for (int i = 0; i < 8; ++i)
        CHECK(out[static_cast<std::size_t>(i)] == texel(2 + i, 3));
    sample_surface_line(out.data(), b.surface, 9, 3, 2, 3, 8);
    for (int i = 0; i < 8; ++i)
        CHECK(out[static_cast<std::size_t>(i)] == texel(9 - i, 3));
    sample_surface_line(out.data(), b.surface, 4, 1, 4, 6, 6);
    for (int i = 0; i < 6; ++i)
        CHECK(out[static_cast<std::size_t>(i)] == texel(4, 1 + i));
    sample_surface_line(out.data(), b.surface, 4, 6, 4, 1, 6);
    for (int i = 0; i < 6; ++i)
        CHECK(out[static_cast<std::size_t>(i)] == texel(4, 6 - i));
    sample_surface_line(out.data(), b.surface, 1, 1, 5, 5, 5);
    for (int i = 0; i < 5; ++i)
        CHECK(out[static_cast<std::size_t>(i)] == texel(1 + i, 1 + i));
}

void test_line_stretch_and_shrink() {
    const auto b = ramp_surface();
    std::array<uint8_t, 16> out{};
    // Twice as many samples as texels: each texel repeats.
    sample_surface_line(out.data(), b.surface, 0, 2, 3, 2, 8);
    const uint8_t doubled[] = {
        texel(0, 2),
        texel(0, 2),
        texel(1, 2),
        texel(1, 2),
        texel(2, 2),
        texel(2, 2),
        texel(3, 2),
        texel(3, 2)
    };
    for (int i = 0; i < 8; ++i)
        CHECK(out[static_cast<std::size_t>(i)] == doubled[i]);
    // Half as many samples: every other texel.
    sample_surface_line(out.data(), b.surface, 0, 5, 0, 12, 4);
    for (int i = 0; i < 4; ++i)
        CHECK(out[static_cast<std::size_t>(i)] == texel(0, 5 + 2 * i));
    // A single point stretched stays on that texel.
    sample_surface_line(out.data(), b.surface, 7, 7, 7, 7, 5);
    for (int i = 0; i < 5; ++i)
        CHECK(out[static_cast<std::size_t>(i)] == texel(7, 7));
    // Diagonal stretch walks both axes and ends on the far endpoint's row.
    sample_surface_line(out.data(), b.surface, 2, 9, 4, 5, 10);
    CHECK(out[0] == texel(2, 9));
    CHECK(out[9] == texel(4, 5));
    out.fill(0xEE);
    sample_surface_line(out.data(), b.surface, 0, 0, 3, 0, 0);
    CHECK(out[0] == 0xEE);
}

void test_texture_rows() {
    std::vector<uint8_t> texture(0x10000);
    for (std::size_t i = 0; i < texture.size(); ++i)
        texture[i] = static_cast<uint8_t>(i * 7 + (i >> 8));
    std::array<uint8_t, 4> out{};
    const uint32_t u = 5u << 16;
    const uint32_t v = 3u << 16;
    namespace drawing = oa::present::drawing;
    drawing::sample_texture_row_shifted<9>(out.data(), texture.data(), 3, u, v, 1u << 16, 1u << 16);
    CHECK(out[0] == texture[3 * 128 + 5]);
    CHECK(out[1] == texture[4 * 128 + 6]);
    CHECK(out[2] == texture[5 * 128 + 7]);
    drawing::sample_texture_row_shifted<10>(out.data(), texture.data(), 1, u, v, 0, 0);
    CHECK(out[0] == texture[3 * 64 + 5]);
    drawing::sample_texture_row_shifted<11>(out.data(), texture.data(), 1, u, v, 0, 0);
    CHECK(out[0] == texture[3 * 32 + 5]);
    drawing::sample_texture_row_shifted<12>(out.data(), texture.data(), 1, u, v, 0, 0);
    CHECK(out[0] == texture[3 * 16 + 5]);
    // Row bits above the texture height wrap.
    drawing::sample_texture_row_shifted<9>(
        out.data(), texture.data(), 1, 0, (512u + 2u) << 16, 0, 0
    );
    CHECK(out[0] == texture[2 * 128]);
    out.fill(0xEE);
    drawing::sample_texture_row_shifted<12>(out.data(), texture.data(), 0, u, v, 0, 0);
    CHECK(out[0] == 0xEE);
}

// The shared samplers keep a 16-bit pixel's whole value, and the general
// address walk uses the width its caller gives it.
void test_shared_rows_wide_pixels() {
    namespace drawing = oa::present::drawing;
    std::vector<uint16_t> texture(0x10000);
    for (std::size_t i = 0; i < texture.size(); ++i)
        texture[i] = static_cast<uint16_t>(0x1000 + i);
    std::array<uint16_t, 3> out{};
    drawing::sample_texture_row_shifted<9>(
        out.data(), texture.data(), 3, 5u << 16, 3u << 16, 1u << 16, 1u << 16
    );
    CHECK(out[0] == static_cast<uint16_t>(0x1000 + 3 * 128 + 5));
    CHECK(out[2] == static_cast<uint16_t>(0x1000 + 5 * 128 + 7));
    std::array<uint16_t, 2> general{};
    drawing::sample_texture_row_by_address(
        general.data(),
        [&texture](uint32_t u, uint32_t v) { return texture[(v >> 16) * 20 + (u >> 16)]; },
        2,
        1u << 16,
        2u << 16,
        1u << 16,
        1u << 16
    );
    CHECK(general[0] == static_cast<uint16_t>(0x1000 + 2 * 20 + 1));
    CHECK(general[1] == static_cast<uint16_t>(0x1000 + 3 * 20 + 2));
    // A row fraction below one texel does not move the sample to the next row.
    std::array<uint16_t, 1> fraction{};
    drawing::sample_texture_row_shifted<9>(
        fraction.data(), texture.data(), 1, 5u << 16, (3u << 16) + 0x8000u, 0, 0
    );
    CHECK(fraction[0] == static_cast<uint16_t>(0x1000 + 3 * 128 + 5));
}

// The width choice picks each masked sampler, repeats a 128-wide row at 64
// wide when asked, and falls back to the caller's address for other widths.
void test_shared_row_for_width() {
    namespace drawing = oa::present::drawing;
    std::vector<uint8_t> texture(0x10000);
    for (std::size_t i = 0; i < texture.size(); ++i)
        texture[i] = static_cast<uint8_t>(i * 7 + (i >> 8));
    const auto address = [&texture](uint32_t u, uint32_t v, int32_t width) {
        const auto source = (v >> 16) * static_cast<std::size_t>(width) + (u >> 16);
        return source < texture.size() ? texture[source] : static_cast<uint8_t>(0xEE);
    };
    for (const int32_t width : {16, 32, 64, 128}) {
        std::array<uint8_t, 2> out{};
        drawing::sample_texture_row_for_width(
            out.data(),
            texture.data(),
            width,
            [address, width](uint32_t u, uint32_t v) { return address(u, v, width); },
            2,
            5u << 16,
            3u << 16,
            1u << 16,
            1u << 16,
            false
        );
        CHECK(out[0] == texture[static_cast<std::size_t>(3 * width + 5)]);
        CHECK(out[1] == texture[static_cast<std::size_t>(4 * width + 6)]);
    }
    std::array<uint8_t, 1> repeated{};
    drawing::sample_texture_row_for_width(
        repeated.data(),
        texture.data(),
        128,
        [address](uint32_t u, uint32_t v) { return address(u, v, 128); },
        1,
        5u << 16,
        3u << 16,
        0,
        0,
        true
    );
    CHECK(repeated[0] == texture[3 * 64 + 5]);
    std::array<uint8_t, 1> other{};
    drawing::sample_texture_row_for_width(
        other.data(),
        texture.data(),
        20,
        [address](uint32_t u, uint32_t v) { return address(u, v, 20); },
        1,
        5u << 16,
        3u << 16,
        0,
        0,
        false
    );
    CHECK(other[0] == texture[3 * 20 + 5]);
    // A masked sampler wraps a row past its height back to the first rows;
    // the caller's address for another width reads the sentinel instead.
    for (const auto& width_height : {std::pair{32, 2048}, std::pair{64, 1024}}) {
        const auto width = width_height.first;
        const auto height = width_height.second;
        std::array<uint8_t, 1> wrapped{};
        drawing::sample_texture_row_for_width(
            wrapped.data(),
            texture.data(),
            width,
            [address, width](uint32_t u, uint32_t v) { return address(u, v, width); },
            1,
            5u << 16,
            static_cast<uint32_t>(height + 3) << 16,
            0,
            0,
            false
        );
        CHECK(wrapped[0] == texture[static_cast<std::size_t>(3 * width + 5)]);
        CHECK(wrapped[0] != 0xEE);
    }
}

// One span through the shared sampler: clipping advances the texture start,
// the transparent texel leaves its depth alone, and an equal depth lands
// only when the source allows it.
void test_shared_textured_span() {
    namespace drawing = oa::present::drawing;
    std::array<uint16_t, 16> samples{};
    for (std::size_t i = 0; i < samples.size(); ++i)
        samples[i] = static_cast<uint16_t>(0x200 + i);
    samples[6] = 0x2EE; // transparent texel at (2, 1)
    const auto address = [&samples](uint32_t u, uint32_t v) {
        return samples[(v >> 16) * 4 + (u >> 16)];
    };
    const auto shade = [](uint16_t sample, uint32_t shade_value) {
        return static_cast<uint16_t>(sample + drawing::span_shade_level(shade_value));
    };
    drawing::TexturedSpanSource<uint16_t, decltype(address), decltype(shade)> source{
        address, shade, static_cast<uint16_t>(0x2EE), true, true, false
    };
    const auto divide_steps = [](int32_t extent) {
        return [extent](int32_t delta) { return delta / extent; };
    };
    const auto reciprocal_rule = [](int32_t extent) {
        return [inverse = 1.0 / extent](int32_t delta) {
            return static_cast<int32_t>(
                static_cast<int64_t>(std::nearbyint(delta * inverse - 0.5))
            );
        };
    };
    // Clipped from column -2: the first drawn texel is the third across.
    std::array<uint16_t, 4> pixels{0xEEEE, 0xEEEE, 0xEEEE, 0xEEEE};
    std::array<uint8_t, 4> depth{4, 4, 4, 4};
    drawing::PolygonSpanRow row{};
    row.left = -2;
    row.right = 2;
    row.left_u = 0;
    row.right_u = 4 << 16;
    row.left_v = 1 << 16;
    row.right_v = 1 << 16;
    row.left_depth = 5 << 16;
    row.right_depth = 5 << 16;
    row.left_shade = 0x10 << 16;
    row.right_shade = 0x10 << 16;
    drawing::sample_textured_span(
        row, pixels.data(), depth.data(), 0, 2, true, source, divide_steps
    );
    CHECK(row.left == 0 && row.right == 2);
    CHECK(pixels[0] == 0xEEEE && depth[0] == 4); // transparent texel
    CHECK(pixels[1] == static_cast<uint16_t>(0x200 + 7 + 0x10));
    CHECK(depth[1] == 5);
    // An equal depth is refused when the source refuses it.
    std::array<uint16_t, 2> guarded{0xEEEE, 0xEEEE};
    std::array<uint8_t, 2> guarded_depth{5, 4};
    drawing::PolygonSpanRow equal{};
    equal.left = 0;
    equal.right = 2;
    equal.left_u = 0;
    equal.right_u = 2 << 16;
    equal.left_v = 0;
    equal.right_v = 0;
    equal.left_depth = 5 << 16;
    equal.right_depth = 5 << 16;
    source.refuse_equal_depth = true;
    drawing::sample_textured_span(
        equal, guarded.data(), guarded_depth.data(), 0, 2, true, source, divide_steps
    );
    CHECK(guarded[0] == 0xEEEE && guarded_depth[0] == 5);
    CHECK(guarded[1] == static_cast<uint16_t>(0x200 + 1) && guarded_depth[1] == 5);
    // A rounded reciprocal step walks a falling coordinate one texel sooner
    // than the dividing step does.
    std::array<uint16_t, 3> falling{0xEEEE, 0xEEEE, 0xEEEE};
    drawing::PolygonSpanRow slope{};
    slope.left = 0;
    slope.right = 3;
    slope.left_u = 0;
    slope.right_u = 0;
    slope.left_v = (3 << 16) + 1;
    slope.right_v = static_cast<int32_t>((3 << 16) + 1 - 5);
    source.refuse_equal_depth = false;
    source.interpolate_shade = false;
    drawing::sample_textured_span(
        slope, falling.data(), nullptr, 0, 3, true, source, reciprocal_rule
    );
    CHECK(falling[0] == static_cast<uint16_t>(0x200 + 12));
    CHECK(falling[1] == static_cast<uint16_t>(0x200 + 8));
    CHECK(falling[2] == static_cast<uint16_t>(0x200 + 8));
    // An empty span draws nothing and keeps its crossings.
    drawing::PolygonSpanRow empty{};
    empty.left = 2;
    empty.right = 2;
    std::array<uint16_t, 2> untouched{0xEEEE, 0xEEEE};
    drawing::sample_textured_span(
        empty, untouched.data(), nullptr, 0, 2, true, source, divide_steps
    );
    CHECK(empty.left == 2 && empty.right == 2);
    CHECK(untouched[0] == 0xEEEE && untouched[1] == 0xEEEE);
}

struct DepthSprite {
    Sprite sprite{};
    std::vector<uint8_t> pixels;
    std::vector<uint8_t> depth;
};

DepthSprite depth_sprite(int w, int h, uint8_t pixel, uint8_t depth) {
    DepthSprite s;
    s.pixels.assign(static_cast<std::size_t>(w * h), pixel);
    s.depth.assign(s.pixels.size(), depth);
    s.sprite.width = static_cast<uint16_t>(w);
    s.sprite.height = static_cast<uint16_t>(h);
    s.sprite.data = s.pixels.data();
    s.sprite.aux = s.depth.data();
    return s;
}

void test_composite() {
    auto source = depth_sprite(2, 2, 7, 10);
    source.pixels[1] = 0; // key
    source.sprite.key = 0;
    source.depth[2] = 1;
    auto target = depth_sprite(6, 4, 3, 12);
    composite_depth_sprite(source.sprite, target.sprite, 1, 1, 2);
    // Source depth 10 + 2 reaches the stored 12 except where it is 1 + 2.
    CHECK(target.pixels[1 * 6 + 1] == 7);
    CHECK(target.depth[1 * 6 + 1] == 12);
    CHECK(target.pixels[1 * 6 + 2] == 3); // key
    CHECK(target.pixels[2 * 6 + 1] == 3); // too deep
    CHECK(target.pixels[2 * 6 + 2] == 7);
    auto untouched = depth_sprite(6, 4, 3, 0);
    composite_depth_sprite(source.sprite, untouched.sprite, -1, 0, 0);
    for (auto p : untouched.pixels)
        CHECK(p == 3);
    // Hotspots shift the placement.
    source.sprite.origin_x = 1;
    auto shifted = depth_sprite(6, 4, 3, 0);
    composite_depth_sprite(source.sprite, shifted.sprite, 3, 0, 0);
    CHECK(shifted.pixels[2] == 7);
    CHECK(shifted.pixels[1] == 3);
}

// A source reaching past the target's right and bottom edges draws only
// the part inside it: none past its rows, none wrapped into the next row.
void test_composite_past_the_target() {
    constexpr uint8_t room_fill = 0xEE;
    constexpr std::size_t size = 6 * 4;
    constexpr std::size_t room = 64;
    const auto source = depth_sprite(4, 4, 7, 10);
    auto target = depth_sprite(6, 4, 3, 0);
    target.pixels.resize(size + room, room_fill);
    target.depth.resize(size + room, 0);
    target.sprite.data = target.pixels.data();
    target.sprite.aux = target.depth.data();
    composite_depth_sprite(source.sprite, target.sprite, 4, 2, 0);
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 6; ++x) {
            const bool inside = x >= 4 && y >= 2;
            const auto at = static_cast<std::size_t>(y * 6 + x);
            CHECK(target.pixels[at] == (inside ? 7 : 3));
            CHECK(target.depth[at] == (inside ? 10 : 0));
        }
    for (std::size_t i = size; i < size + room; ++i)
        CHECK(target.pixels[i] == room_fill && target.depth[i] == 0);
}

void test_depth_masks() {
    std::array<uint8_t, 256> blue{};
    for (int i = 0; i < 256; ++i)
        blue[static_cast<std::size_t>(i)] = static_cast<uint8_t>(255 - i);
    DisplayContext display{};
    display.blue_table = blue.data();
    bind_display(&display);
    auto s = depth_sprite(4, 1, 10, 0);
    s.sprite.key = 9;
    s.pixels[1] = 9;
    const uint8_t depths[] = {5, 5, 6, 7};
    for (std::size_t i = 0; i < 4; ++i)
        s.depth[i] = depths[i];
    tint_sprite_below_depth(s.sprite, 6);
    CHECK(s.pixels[0] == 245);
    CHECK(s.pixels[1] == 9);
    CHECK(s.pixels[2] == 245);
    CHECK(s.pixels[3] == 10);
    bind_display(nullptr);

    clear_sprite_below_depth(s.sprite, 5);
    CHECK(s.pixels[0] == 9);
    CHECK(s.pixels[2] == 245);
}

// The mesh raster's spans run through the shared sampler: without a depth
// plane, shaded through the display's table, and clipped to the sprite.
void test_mesh_spans() {
    using namespace oa::present::model;
    auto texture = depth_sprite(20, 4, 0, 0);
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 20; ++x)
            texture.pixels[static_cast<std::size_t>(y * 20 + x)] =
                static_cast<uint8_t>((x + 16 * y) & 0xff);
    auto plain = depth_sprite(8, 4, 0xEE, 0);
    plain.sprite.aux = nullptr;
    MeshSpanRow row{};
    row.right = 3;
    row.right_u = 3 << 16;
    sample_mesh_span(1, row, plain.sprite, texture.sprite);
    CHECK(plain.pixels[8] == 0 && plain.pixels[9] == 1 && plain.pixels[10] == 2);
    CHECK(plain.pixels[11] == 0xEE);

    std::vector<uint8_t> shade_table(oa::present::shade_table_size);
    for (std::size_t i = 0; i < shade_table.size(); ++i)
        shade_table[i] = static_cast<uint8_t>(i >> 8);
    DisplayContext display{};
    display.shade_table = shade_table.data();
    bind_display(&display);
    auto shaded = depth_sprite(8, 4, 0xEE, 0);
    MeshSpanRow shaded_row{};
    shaded_row.right = 2;
    shaded_row.right_u = 2 << 16;
    shaded_row.left_depth = shaded_row.right_depth = 5 << 16;
    shaded_row.left_shade = shaded_row.right_shade = 2 << 16;
    sample_shaded_mesh_span(0, shaded_row, shaded.sprite, texture.sprite);
    CHECK(shaded.pixels[0] == 2 && shaded.pixels[1] == 2);
    CHECK(shaded.depth[0] == 5 && shaded.depth[1] == 5);
    auto unshaded = depth_sprite(8, 4, 0xEE, 0);
    MeshSpanRow plain_row{};
    plain_row.right = 2;
    plain_row.right_u = 2 << 16;
    plain_row.left_depth = plain_row.right_depth = 5 << 16;
    plain_row.left_shade = plain_row.right_shade = 2 << 16;
    sample_mesh_span(0, plain_row, unshaded.sprite, texture.sprite);
    CHECK(unshaded.pixels[0] == 0 && unshaded.pixels[1] == 1);
    bind_display(nullptr);

    auto clipped = depth_sprite(8, 4, 0xEE, 0);
    MeshSpanRow clipped_row{};
    clipped_row.left = -2;
    clipped_row.right = 12;
    clipped_row.right_u = 14 << 16;
    clipped_row.left_v = clipped_row.right_v = 1 << 16;
    clipped_row.left_depth = clipped_row.right_depth = 5 << 16;
    sample_mesh_span(1, clipped_row, clipped.sprite, texture.sprite);
    CHECK(clipped_row.left == 0 && clipped_row.right == 7);
    CHECK(clipped.pixels[8] == 18 && clipped.pixels[14] == 24);
    CHECK(clipped.pixels[15] == 0xEE && clipped.pixels[0] == 0xEE);
    CHECK(clipped.depth[8] == 5 && clipped.depth[14] == 5 && clipped.depth[0] == 0);
}

std::array<int, 4> visit_order{};
int visits = 0;

int32_t record_visit(void* cursor) {
    visit_order[static_cast<std::size_t>(visits++)] = *static_cast<int*>(cursor);
    return 0;
}

void test_step_all_cursors() {
    int a = 1, b = 2, c = 3;
    void* cursors[] = {&a, &b, &c};
    step_all_cursors(cursors, 3, record_visit);
    CHECK(visits == 3);
    CHECK(visit_order[0] == 3 && visit_order[1] == 2 && visit_order[2] == 1);
    step_all_cursors(cursors, 0, record_visit);
    CHECK(visits == 3);
}

} // namespace

int main() {
    test_line_straight();
    test_line_stretch_and_shrink();
    test_texture_rows();
    test_shared_rows_wide_pixels();
    test_shared_row_for_width();
    test_shared_textured_span();
    test_composite();
    test_composite_past_the_target();
    test_depth_masks();
    test_mesh_spans();
    test_step_all_cursors();
    if (failures != 0) {
        std::fprintf(stderr, "%d failure(s)\n", failures);
        return EXIT_FAILURE;
    }
    std::puts("span sample tests passed");
    return EXIT_SUCCESS;
}
