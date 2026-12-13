// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Index blends and the expansion onto a 16-bit frame.

#include "oa/kingdoms/present/palette.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstring>
#include <vector>

using namespace oa::kingdoms::present::palette;

struct Recorded {
    const char* name{};
    const char* text{};
};

constexpr Recorded kRecorded[] = {
#include "recorded.inc"
};

const char* recorded(const char* name) {
    for (const Recorded& row : kRecorded) {
        if (std::strcmp(row.name, name) == 0)
            return row.text;
    }
    return nullptr;
}

void check_bytes(const char* name, const uint8_t* bytes, int count) {
    const char* hex = recorded(name);
    OA_CHECK(hex != nullptr);
    OA_CHECK(hex != nullptr && int(std::strlen(hex)) == count * 2);
    if (hex == nullptr || int(std::strlen(hex)) != count * 2)
        return;
    for (int i = 0; i < count; ++i) {
        unsigned value = 0;
        for (int nibble = 0; nibble < 2; ++nibble) {
            const char c = hex[i * 2 + nibble];
            value = value * 16u + unsigned(c <= '9' ? c - '0' : c - 'a' + 10);
        }
        OA_CHECK(bytes[i] == value);
    }
}

void check_samples(const char* name, const uint16_t* samples, int count) {
    const char* hex = recorded(name);
    OA_CHECK(hex != nullptr);
    OA_CHECK(hex != nullptr && int(std::strlen(hex)) == count * 4);
    if (hex == nullptr || int(std::strlen(hex)) != count * 4)
        return;
    for (int i = 0; i < count; ++i) {
        unsigned value = 0;
        for (int nibble = 0; nibble < 4; ++nibble) {
            const char c = hex[i * 4 + nibble];
            value = value * 16u + unsigned(c <= '9' ? c - '0' : c - 'a' + 10);
        }
        OA_CHECK(samples[i] == value);
    }
}

std::vector<uint8_t> filled(int count, int mul, int add) {
    std::vector<uint8_t> table(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i)
        table[static_cast<std::size_t>(i)] = static_cast<uint8_t>((i * mul + add) & 0xff);
    return table;
}

void check_pack() {
    OA_CHECK(pack_sample(0, 0, 0) == 0x0000);
    OA_CHECK(pack_sample(1, 0, 0) == 0x0000);
    OA_CHECK(pack_sample(0xf8, 0, 0) == 0x7c00);
    OA_CHECK(pack_sample(0, 0xf8, 0) == 0x03e0);
    OA_CHECK(pack_sample(0, 0, 0xf8) == 0x001f);
    OA_CHECK(pack_opaque(0, 0, 0) == 0x8000);
    OA_CHECK(pack_opaque(0xf8, 0xf8, 0xf8) == 0xffff);
    OA_CHECK((pack_sample(0xff, 0xff, 0xff) & 0x8000) == 0);

    std::array<uint8_t, 1024> colours{};
    for (int i = 0; i < 256; ++i) {
        colours[static_cast<std::size_t>(i * 4)] = static_cast<uint8_t>(i);
        colours[static_cast<std::size_t>(i * 4 + 1)] = static_cast<uint8_t>(255 - i);
        colours[static_cast<std::size_t>(i * 4 + 2)] = static_cast<uint8_t>(i * 3);
        colours[static_cast<std::size_t>(i * 4 + 3)] = 0xab;
    }
    Ramp ramp;
    pack_ramp(colours, ramp);
    OA_CHECK(int(ramp.samples.size()) == 256);
    check_samples("ramp-synthetic", ramp.samples.data(), 256);
    OA_CHECK(ramp.samples[0] == 0x03e0);
    OA_CHECK(ramp.samples[255] == 0x7c1f);
}

void check_alpha() {
    const auto table = filled(65536, 3, 1);
    uint8_t source_bytes[] = {0x01, 0x02, 0x09, 0x04, 0x10, 0x11, 0x12, 0x13};
    uint8_t dest_bytes[] = {
        0xaa, 0x21, 0x22, 0x23, 0xbb, 0x31, 0x32, 0x33, 0xcc, 0x41, 0x51, 0x52, 0x53, 0xdd, 0x61
    };
    IndexPlane source{4, 2, 4, source_bytes};
    IndexPlane destination{5, 3, 5, dest_bytes};
    blend(BlendKind::alpha, destination, source, IndexWindow{1, 0, 2, 1}, 1, 1, 0x09, table);
    check_bytes("alpha-placed", dest_bytes, 15);

    uint8_t kept[] = {0x10, 0x20};
    IndexPlane same{2, 1, 2, kept};
    blend(BlendKind::alpha, same, same, IndexWindow{2, 0, 1, 0}, 0, 0, 0, table);
    OA_CHECK(kept[0] == 0x10);
    OA_CHECK(kept[1] == 0x20);
}

void check_shade_and_remap() {
    uint8_t source_bytes[] = {0x4f, 0x09, 0x50, 0x6e};
    uint8_t shade_dest[] = {0x10, 0x20, 0x30, 0x01};
    uint8_t light_dest[] = {0x10, 0x20, 0x30, 0x01};
    const auto shade = filled(8192, 5, 7);
    const auto light = filled(8192, 9, 2);
    IndexPlane source{2, 2, 2, source_bytes};
    IndexPlane shade_plane{2, 2, 2, shade_dest};
    IndexPlane light_plane{2, 2, 2, light_dest};
    blend(BlendKind::shade, shade_plane, source, IndexWindow{0, 0, 1, 1}, 0, 0, 0x09, shade);
    blend(BlendKind::shade, light_plane, source, IndexWindow{0, 0, 1, 1}, 0, 0, 0x09, light);
    check_bytes("shade-rows", shade_dest, 4);
    check_bytes("light-rows", light_dest, 4);

    uint8_t mask_source[] = {0x01, 0x09, 0x02, 0x03};
    uint8_t gray_dest[] = {0x10, 0x11, 0x12, 0x13};
    uint8_t blue_dest[] = {0x10, 0x11, 0x12, 0x13};
    const auto gray = filled(256, 9, 4);
    const auto blue = filled(256, 3, 11);
    IndexPlane mask{2, 2, 2, mask_source};
    IndexPlane gray_plane{2, 2, 2, gray_dest};
    IndexPlane blue_plane{2, 2, 2, blue_dest};
    blend(BlendKind::remap, gray_plane, mask, IndexWindow{0, 0, 1, 1}, 0, 0, 0x09, gray);
    blend(BlendKind::remap, blue_plane, mask, IndexWindow{0, 0, 1, 1}, 0, 0, 0x09, blue);
    check_bytes("gray-mask", gray_dest, 4);
    check_bytes("blue-mask", blue_dest, 4);
}

void check_remap() {
    std::array<uint8_t, 256> table{};
    for (int i = 0; i < 256; ++i)
        table[static_cast<std::size_t>(i)] = static_cast<uint8_t>(255 - i);
    uint8_t rows[] = {0x01, 0x02, 0x03, 0xaa, 0x04, 0x05, 0x06, 0xbb};
    IndexPlane row_plane{4, 2, 4, rows};
    remap(row_plane, 3, 2, table);
    check_bytes("remap-bytes", rows, 8);

    alignas(4) uint8_t aligned[] = {0x01, 0x02, 0x00, 0x03};
    IndexPlane aligned_plane{4, 1, 4, aligned, 4};
    remap(aligned_plane, 4, 1, std::span<const uint8_t>(aligned, 4));
    check_bytes("remap-aligned", aligned, 4);

    // Width 2 is not a 4-byte group, so this stays on the byte walk.
    alignas(4) uint8_t pair[] = {0x01, 0x02, 0x03, 0x04};
    IndexPlane pair_plane{2, 1, 4, pair, 4};
    std::array<uint8_t, 256> pair_table{};
    pair_table[0x01] = 0x10;
    pair_table[0x02] = 0x20;
    remap(pair_plane, 2, 1, pair_table);
    OA_CHECK(pair[0] == 0x10);
    OA_CHECK(pair[1] == 0x20);
    OA_CHECK(pair[2] == 0x03);
    OA_CHECK(pair[3] == 0x04);

    uint8_t narrow[] = {0xaa, 0x01, 0x02, 0x00};
    IndexPlane narrow_plane{3, 1, 4, narrow + 1, 3};
    remap(narrow_plane, 3, 1, std::span<const uint8_t>(narrow + 1, 3));
    check_bytes("remap-narrow", narrow, 4);

    uint8_t idle[] = {0x01, 0x02};
    IndexPlane idle_plane{2, 1, 2, idle};
    remap(idle_plane, 0, 2, table);
    remap(idle_plane, 2, 0, table);
    OA_CHECK(idle[0] == 0x01);
    OA_CHECK(idle[1] == 0x02);
}

void check_build() {
    std::array<int32_t, 256> noise{};
    for (int i = 0; i < 256; ++i)
        noise[static_cast<std::size_t>(i)] = ((i * 17 + 3) & 0xff) | (0x5a0000 + i * 0x100);
    uint8_t indices[] = {0x01, 0x09, 0x7f, 0x00, 0x10, 0xff, 0x20, 0x09, 0x55, 0x02, 0x03, 0x04};
    IndexedPicture picture{4, 3, 4, 0x09, indices};
    rewrite_build(picture, noise, 0x12345);
    check_bytes("build-noise", indices, 12);
    OA_CHECK(indices[1] == 0x09);
    OA_CHECK(indices[7] == 0x09);
}

void check_expand() {
    std::array<uint8_t, 1024> colours{};
    for (int i = 0; i < 256; ++i) {
        colours[static_cast<std::size_t>(i * 4)] = static_cast<uint8_t>(i);
        colours[static_cast<std::size_t>(i * 4 + 1)] = static_cast<uint8_t>(255 - i);
        colours[static_cast<std::size_t>(i * 4 + 2)] = static_cast<uint8_t>(i * 3);
        colours[static_cast<std::size_t>(i * 4 + 3)] = 0xab;
    }
    Ramp ramp;
    pack_ramp(colours, ramp);

    uint8_t indices[256];
    for (int i = 0; i < 256; ++i)
        indices[i] = static_cast<uint8_t>(i);
    oa::kingdoms::present::surface::Frame frame(256, 1);
    for (int i = 0; i < frame.pixel_count(); ++i)
        frame.pixels()[i] = 0x1111;
    IndexedPicture picture{256, 1, 256, 0x00, indices};
    expand(picture, ramp.samples.data(), frame, 0, 0);
    OA_CHECK(frame.pixels()[0] == 0x1111);
    OA_CHECK(frame.pixels()[1] == ramp.samples[1]);
    OA_CHECK(frame.pixels()[255] == 0x7c1f);
    OA_CHECK((frame.pixels()[1] & 0x8000) == 0);

    std::array<uint8_t, 1024> tight{};
    tight[1 * 4] = 0xf8;
    tight[2 * 4 + 1] = 0xf8;
    tight[3 * 4 + 2] = 0xf8;
    tight[4 * 4] = 0xf8;
    tight[4 * 4 + 1] = 0xf8;
    tight[4 * 4 + 2] = 0xf8;
    Ramp tight_ramp;
    pack_ramp(tight, tight_ramp);
    uint8_t tight_indices[] = {0x01, 0x02, 0x03, 0x04};
    IndexedPicture tight_picture{2, 2, 0, 0x00, tight_indices};
    oa::kingdoms::present::surface::Frame tight_frame(2, 2);
    expand(tight_picture, tight_ramp.samples.data(), tight_frame, 0, 0);
    OA_CHECK(tight_frame.pixels()[0] == 0x7c00);
    OA_CHECK(tight_frame.pixels()[1] == 0x03e0);
    OA_CHECK(tight_frame.pixels()[2] == 0x001f);
    OA_CHECK(tight_frame.pixels()[3] == 0x7fff);

    oa::kingdoms::present::surface::Frame interface_frame(256, 1);
    expand_interface(picture, colours, interface_frame, 0, 0, nullptr);
    check_samples("interface-key0", interface_frame.pixels(), 256);
    OA_CHECK(interface_frame.pixels()[0] == 0x7c1f);
    OA_CHECK(interface_frame.pixels()[1] == 0x83e0);

    EntryColour replacement{255, 10, 20, 30};
    expand_interface(picture, colours, interface_frame, 0, 0, &replacement);
    OA_CHECK(interface_frame.pixels()[254] == 0xfc1f);
    OA_CHECK(interface_frame.pixels()[255] == 0x8443);
    OA_CHECK(colours[255 * 4] == 255);
}

void check_selection() {
    const uint16_t display_ramp[1] = {1};
    const uint16_t side_ramp[1] = {2};
    const uint16_t kingdom_ramp[1] = {3};
    const uint16_t feature_ramp[1] = {4};
    const uint16_t effect_ramp[1] = {5};
    const uint16_t logo_ramp[1] = {6};
    const uint16_t cursor_ramp[1] = {7};
    const uint8_t display_colours[1] = {1};
    const uint8_t side_colours[1] = {2};
    const uint8_t window_colours[1] = {8};
    const uint8_t display_alpha[1] = {11};
    const uint8_t side_alpha[1] = {12};
    const uint8_t display_shade[1] = {13};
    const uint8_t side_shade[1] = {14};
    const uint8_t display_light[1] = {15};
    const uint8_t display_gray[1] = {16};
    const uint8_t side_blue[1] = {17};
    const uint8_t kingdom_gray[1] = {18};
    const uint8_t feature_alpha[1] = {19};
    const uint8_t effect_alpha[1] = {20};

    Set gameart{
        display_ramp,
        display_colours,
        display_alpha,
        display_shade,
        display_light,
        display_gray,
        nullptr,
        false
    };
    Set side{side_ramp, side_colours, side_alpha, side_shade, nullptr, nullptr, side_blue, false};
    Set kingdom{kingdom_ramp, nullptr, nullptr, nullptr, nullptr, kingdom_gray, nullptr, false};
    Set features{feature_ramp, nullptr, feature_alpha, nullptr, nullptr, nullptr, nullptr, false};
    Set effects{effect_ramp, nullptr, effect_alpha, nullptr, nullptr, nullptr, nullptr, false};
    Set logos{logo_ramp, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, false};
    Set cursors{cursor_ramp, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, false};
    Set window{nullptr, window_colours, nullptr, nullptr, nullptr, nullptr, nullptr, false};
    Sources sources{&gameart, &side, &kingdom, &features, &effects, &logos, &cursors, &window};

    const Set display = tables_for(Asset::display, sources);
    OA_CHECK(display.ramp == display_ramp);
    OA_CHECK(display.alpha == display_alpha);
    OA_CHECK(display.shade == display_shade);
    OA_CHECK(display.light == display_light);
    OA_CHECK(display.gray == display_gray);
    OA_CHECK(display.opaque == false);

    const Set unit = tables_for(Asset::unit, sources);
    OA_CHECK(unit.ramp == side_ramp);
    OA_CHECK(unit.alpha == side_alpha);
    OA_CHECK(unit.shade == side_shade);
    OA_CHECK(unit.blue == side_blue);
    OA_CHECK(unit.light == display_light);
    OA_CHECK(unit.gray == display_gray);
    OA_CHECK(unit.opaque == false);

    const Set map = tables_for(Asset::map, sources);
    OA_CHECK(map.ramp == kingdom_ramp);
    OA_CHECK(map.gray == kingdom_gray);
    OA_CHECK(map.alpha == nullptr);
    OA_CHECK(map.shade == nullptr);

    const Set feature = tables_for(Asset::feature, sources);
    OA_CHECK(feature.ramp == feature_ramp);
    OA_CHECK(feature.alpha == nullptr);

    const Set shadow = tables_for(Asset::shadow, sources);
    const Set effect = tables_for(Asset::effect, sources);
    OA_CHECK(shadow.ramp == effect_ramp);
    OA_CHECK(effect.ramp == effect_ramp);
    OA_CHECK(shadow.alpha == nullptr);
    OA_CHECK(effect.alpha == nullptr);

    OA_CHECK(tables_for(Asset::logo, sources).ramp == logo_ramp);
    OA_CHECK(tables_for(Asset::cursor, sources).ramp == cursor_ramp);
    OA_CHECK(tables_for(Asset::logo, sources).alpha == nullptr);

    const Set gui = tables_for(Asset::gui, sources);
    const Set font = tables_for(Asset::font, sources);
    OA_CHECK(gui.opaque);
    OA_CHECK(font.opaque);
    OA_CHECK(gui.ramp == nullptr);
    OA_CHECK(font.ramp == nullptr);
    OA_CHECK(gui.colours == window_colours);
    OA_CHECK(font.colours == window_colours);
    OA_CHECK(gui.alpha == nullptr);

    uint8_t source_bytes[] = {0x4f, 0x09, 0x50, 0x6e};
    uint8_t dest_bytes[] = {0x10, 0x20, 0x30, 0x01};
    const auto chosen = filled(8192, 5, 7);
    const auto other = filled(8192, 9, 2);
    Set side_tables{};
    side_tables.shade = chosen.data();
    Set display_tables{};
    display_tables.light = other.data();
    Sources choice{
        &display_tables, &side_tables, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr
    };
    const Set selected = tables_for(Asset::unit, choice);
    IndexPlane source{2, 2, 2, source_bytes};
    IndexPlane destination{2, 2, 2, dest_bytes};
    blend(
        BlendKind::shade,
        destination,
        source,
        IndexWindow{0, 0, 1, 1},
        0,
        0,
        0x09,
        std::span<const uint8_t>(selected.shade, 8192)
    );
    check_bytes("shade-rows", dest_bytes, 4);
}

void check_bounds() {
    std::array<uint8_t, 1024> colours{};
    colours[1 * 4] = 0xf8;
    colours[2 * 4 + 1] = 0xf8;
    colours[3 * 4 + 2] = 0xf8;
    colours[4 * 4] = 0xf8;
    colours[4 * 4 + 1] = 0xf8;
    colours[4 * 4 + 2] = 0xf8;
    Ramp ramp;
    pack_ramp(colours, ramp);
    uint8_t indices[] = {0x01, 0x02, 0x00, 0x04, 0x04, 0x03, 0x02, 0x01};
    IndexedPicture picture{4, 2, 0, 0x00, indices};
    auto fresh = [] {
        oa::kingdoms::present::surface::Frame frame(6, 3);
        for (int i = 0; i < frame.pixel_count(); ++i)
            frame.pixels()[i] = 0x1234;
        return frame;
    };
    auto same = [](const oa::kingdoms::present::surface::Frame& frame, const uint16_t* expect) {
        for (int i = 0; i < frame.pixel_count(); ++i)
            OA_CHECK(frame.pixels()[i] == expect[i]);
    };

    oa::kingdoms::present::surface::Frame outside = fresh();
    expand(picture, ramp.samples.data(), outside, 100, 0);
    uint16_t untouched[18];
    for (uint16_t& sample : untouched)
        sample = 0x1234;
    same(outside, untouched);

    oa::kingdoms::present::surface::Frame left = fresh();
    expand(picture, ramp.samples.data(), left, -2, 0);
    uint16_t left_expect[18];
    for (uint16_t& sample : left_expect)
        sample = 0x1234;
    left_expect[1] = 0x7fff;
    left_expect[6] = 0x03e0;
    left_expect[7] = 0x7c00;
    same(left, left_expect);

    oa::kingdoms::present::surface::Frame right = fresh();
    expand(picture, ramp.samples.data(), right, 4, 0);
    uint16_t right_expect[18];
    for (uint16_t& sample : right_expect)
        sample = 0x1234;
    right_expect[4] = 0x7c00;
    right_expect[5] = 0x03e0;
    right_expect[10] = 0x7fff;
    right_expect[11] = 0x001f;
    same(right, right_expect);

    oa::kingdoms::present::surface::Frame top = fresh();
    expand(picture, ramp.samples.data(), top, 0, -1);
    uint16_t top_expect[18];
    for (uint16_t& sample : top_expect)
        sample = 0x1234;
    top_expect[0] = 0x7fff;
    top_expect[1] = 0x001f;
    top_expect[2] = 0x03e0;
    top_expect[3] = 0x7c00;
    same(top, top_expect);

    oa::kingdoms::present::surface::Frame bottom = fresh();
    expand(picture, ramp.samples.data(), bottom, 0, 2);
    uint16_t bottom_expect[18];
    for (uint16_t& sample : bottom_expect)
        sample = 0x1234;
    bottom_expect[12] = 0x7c00;
    bottom_expect[13] = 0x03e0;
    bottom_expect[15] = 0x7fff;
    same(bottom, bottom_expect);

    uint8_t shade_source[] = {0x00, 0x6f};
    uint8_t shade_dest[] = {0x10, 0x20};
    const auto wide = filled(8192 + 64, 5, 7);
    IndexPlane shade_src{2, 1, 2, shade_source};
    IndexPlane shade_dst{2, 1, 2, shade_dest};
    blend(BlendKind::shade, shade_dst, shade_src, IndexWindow{0, 0, 1, 0}, 0, 0, 0xff, wide);
    OA_CHECK(shade_dest[0] == 0x10);
    OA_CHECK(shade_dest[1] == 0x20);

    // One row past the plane. The buffers cover that row, so only the plane size refuses it.
    uint8_t tall_source[] = {0x01, 0x02, 0x03, 0x04, 0x09, 0x0a};
    uint8_t tall_dest[] = {0x05, 0x06, 0x07, 0x08, 0xaa, 0xbb};
    const auto pairs = filled(65536, 3, 1);
    IndexPlane tall_src{2, 2, 2, tall_source, 6};
    IndexPlane tall_dst{2, 2, 2, tall_dest, 6};
    blend(BlendKind::alpha, tall_dst, tall_src, IndexWindow{0, 0, 1, 2}, 0, 0, 0, pairs);
    OA_CHECK(tall_dest[0] == 0x05);
    OA_CHECK(tall_dest[1] == 0x06);
    OA_CHECK(tall_dest[2] == 0x07);
    OA_CHECK(tall_dest[3] == 0x08);
    OA_CHECK(tall_dest[4] == 0xaa);
    OA_CHECK(tall_dest[5] == 0xbb);

    std::array<int32_t, 256> noise{};
    noise.fill(9);
    uint8_t crowded[] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
    IndexedPicture too_tall{4, 4, 4, 0x00, crowded, 8};
    rewrite_build(too_tall, noise, 1);
    OA_CHECK(crowded[0] == 0x01);
    OA_CHECK(crowded[7] == 0x08);
}

// bind is called by its whole name: unqualified, a standard library that
// declares std::bind finds it through the std::array and std::vector
// arguments and prefers it, and the call only builds a binder.
void check_shipped_tables_stay() {
    oa::formats::palette_sets::Palette colours{};
    oa::formats::palette_sets::TableSet tables;
    tables.alpha.assign(oa::formats::palette_sets::alpha_bytes, 0x11);
    tables.shade.assign(oa::formats::palette_sets::shade_bytes, 0x22);
    tables.light.assign(oa::formats::palette_sets::light_bytes, 0x33);
    tables.gray.assign(oa::formats::palette_sets::gray_bytes, 0x44);
    tables.blue.assign(oa::formats::palette_sets::blue_bytes, 0x55);
    Ramp ramp;
    Set set;
    oa::kingdoms::present::palette::bind(colours, tables, ramp, set);
    OA_CHECK(set.alpha == tables.alpha.data());
    OA_CHECK(set.shade == tables.shade.data());
    OA_CHECK(set.light == tables.light.data());
    OA_CHECK(set.gray == tables.gray.data());
    OA_CHECK(set.blue == tables.blue.data());
    OA_CHECK(tables.alpha.front() == 0x11);
    OA_CHECK(tables.alpha.back() == 0x11);
    OA_CHECK(tables.shade.front() == 0x22);
    OA_CHECK(tables.shade.back() == 0x22);
    OA_CHECK(tables.light.front() == 0x33);
    OA_CHECK(tables.light.back() == 0x33);
    OA_CHECK(tables.gray.front() == 0x44);
    OA_CHECK(tables.gray.back() == 0x44);
    OA_CHECK(tables.blue.front() == 0x55);
    OA_CHECK(tables.blue.back() == 0x55);
}

void check_bind() {
    oa::formats::palette_sets::Palette colours{};
    colours[0] = 0xf8;
    colours[1] = 0xf8;
    colours[2] = 0xf8;
    oa::formats::palette_sets::TableSet tables;
    tables.alpha.resize(3);
    Ramp ramp;
    Set set;
    oa::kingdoms::present::palette::bind(colours, tables, ramp, set);
    OA_CHECK(set.ramp == ramp.samples.data());
    OA_CHECK(set.colours == colours.data());
    OA_CHECK(set.alpha == nullptr);
    OA_CHECK(set.shade == nullptr);
    OA_CHECK(ramp.samples[0] == 0x7fff);
    OA_CHECK((ramp.samples[1] & 0x8000) == 0);
}

// Clipped draws, short tables and uneven pitches. Values marked "program" are the original's own output.
void check_clipped_draws() {
    // 1. Both pitches wider than the walked planes (program: 316191ffc15021ff).
    {
        const auto pairs = filled(65536, 3, 1);
        uint8_t source_bytes[] = {0x01, 0x02, 0x03, 0xee, 0xee, 0x04, 0x09, 0x06, 0xee, 0xee};
        uint8_t dest_bytes[] = {0x10, 0x20, 0x30, 0xff, 0x40, 0x50, 0x60, 0xff};
        IndexPlane source{3, 2, 5, source_bytes, 10};
        IndexPlane destination{3, 2, 4, dest_bytes, 8};
        blend(BlendKind::alpha, destination, source, IndexWindow{0, 0, 2, 1}, 0, 0, 0x09, pairs);
        const uint8_t expect[] = {0x31, 0x61, 0x91, 0xff, 0xc1, 0x50, 0x21, 0xff};
        for (int i = 0; i < 8; ++i)
            OA_CHECK(dest_bytes[i] == expect[i]);
    }
    // 2. A window one column past the source alone, and a destination one column short alone.
    {
        const auto pairs = filled(65536, 3, 1);
        uint8_t wide_bytes[] = {0x01, 0x02, 0x03, 0x04};
        uint8_t other_bytes[] = {0x10, 0x20, 0x30, 0x40};
        IndexPlane narrow_source{2, 1, 4, wide_bytes, 4};
        IndexPlane roomy{4, 1, 4, other_bytes, 4};
        blend(BlendKind::alpha, roomy, narrow_source, IndexWindow{0, 0, 2, 0}, 0, 0, 0xee, pairs);
        OA_CHECK(other_bytes[0] == 0x10 && other_bytes[1] == 0x20 && other_bytes[2] == 0x30);
        IndexPlane roomy_source{4, 1, 4, wide_bytes, 4};
        IndexPlane narrow{2, 1, 4, other_bytes, 4};
        blend(BlendKind::alpha, narrow, roomy_source, IndexWindow{0, 0, 1, 0}, 1, 0, 0xee, pairs);
        OA_CHECK(other_bytes[1] == 0x20 && other_bytes[2] == 0x30);
    }
    // 3. A remap one column wider than its plane, and an index past a short table.
    {
        std::array<uint8_t, 256> table{};
        for (int i = 0; i < 256; ++i)
            table[static_cast<std::size_t>(i)] = static_cast<uint8_t>(255 - i);
        uint8_t row[] = {0x01, 0x02, 0x03, 0x04};
        IndexPlane plane{2, 1, 4, row, 4};
        remap(plane, 3, 1, table);
        OA_CHECK(row[0] == 0x01 && row[1] == 0x02 && row[2] == 0x03);
        const uint8_t three[] = {0x10, 0x20, 0x30};
        uint8_t pair[] = {0x01, 0x05};
        IndexPlane pair_plane{2, 1, 2, pair, 2};
        remap(pair_plane, 2, 1, three);
        OA_CHECK(pair[0] == 0x20);
        OA_CHECK(pair[1] == 0x05);
    }
    // 4. A build rewrite one byte short of its picture is refused.
    {
        std::array<int32_t, 256> noise{};
        noise.fill(9);
        uint8_t indices[] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
        IndexedPicture short_picture{4, 2, 4, 0x00, indices, 7};
        rewrite_build(short_picture, noise, 1);
        for (int i = 0; i < 8; ++i)
            OA_CHECK(indices[i] == i + 1);
    }
    // 5. Noise whose low bytes do not repeat every 128 entries (program: 8809477f40787f0978303772).
    {
        std::array<int32_t, 256> noise{};
        for (int i = 0; i < 256; ++i)
            noise[static_cast<std::size_t>(i)] =
                ((i * 7 + (i >> 7) * 3) & 0xff) | (0x5a0000 + i * 0x100);
        uint8_t indices[] = {
            0x01, 0x09, 0x7f, 0x00, 0x10, 0xff, 0x20, 0x09, 0x55, 0x02, 0x03, 0x04
        };
        IndexedPicture picture{4, 3, 4, 0x09, indices};
        rewrite_build(picture, noise, 0x12345);
        const uint8_t expect[] = {
            0x88, 0x09, 0x47, 0x7f, 0x40, 0x78, 0x7f, 0x09, 0x78, 0x30, 0x37, 0x72
        };
        for (int i = 0; i < 12; ++i)
            OA_CHECK(indices[i] == expect[i]);
    }
    std::array<uint8_t, 1024> colours{};
    colours[1 * 4] = 0xf8;
    colours[2 * 4 + 1] = 0xf8;
    colours[3 * 4 + 2] = 0xf8;
    colours[4 * 4] = 0xf8;
    colours[4 * 4 + 1] = 0xf8;
    colours[4 * 4 + 2] = 0xf8;
    Ramp ramp;
    pack_ramp(colours, ramp);
    uint8_t indices[] = {0x01, 0x02, 0x00, 0x04, 0x04, 0x03, 0x02, 0x01};
    // 6. A picture cut short by its byte count: whole rows only, then part of the first row.
    {
        uint8_t tall[] = {0x01, 0x02, 0x03, 0x04, 0x01, 0x02};
        IndexedPicture cut{2, 3, 0, 0x00, tall, 4};
        oa::kingdoms::present::surface::Frame frame(2, 3);
        for (int i = 0; i < frame.pixel_count(); ++i)
            frame.pixels()[i] = 0x1234;
        expand(cut, ramp.samples.data(), frame, 0, 0);
        const uint16_t expect[] = {0x7c00, 0x03e0, 0x001f, 0x7fff, 0x1234, 0x1234};
        for (int i = 0; i < 6; ++i)
            OA_CHECK(frame.pixels()[i] == expect[i]);
        IndexedPicture part{4, 1, 0, 0x00, tall, 2};
        oa::kingdoms::present::surface::Frame line(4, 1);
        for (int i = 0; i < line.pixel_count(); ++i)
            line.pixels()[i] = 0x1234;
        expand(part, ramp.samples.data(), line, 0, 0);
        const uint16_t part_expect[] = {0x7c00, 0x03e0, 0x1234, 0x1234};
        for (int i = 0; i < 4; ++i)
            OA_CHECK(line.pixels()[i] == part_expect[i]);
    }
    // 7. The interface expand clipped on the left, on the top, and on the right and bottom.
    {
        IndexedPicture picture{4, 2, 0, 0x00, indices};
        auto fresh = [] {
            oa::kingdoms::present::surface::Frame frame(6, 3);
            for (int i = 0; i < frame.pixel_count(); ++i)
                frame.pixels()[i] = 0x1234;
            return frame;
        };
        auto same = [](const oa::kingdoms::present::surface::Frame& frame, const uint16_t* expect) {
            for (int i = 0; i < frame.pixel_count(); ++i)
                OA_CHECK(frame.pixels()[i] == expect[i]);
        };
        uint16_t expect[18];
        auto reset = [&expect] {
            for (uint16_t& sample : expect)
                sample = 0x1234;
        };
        oa::kingdoms::present::surface::Frame left = fresh();
        expand_interface(picture, colours, left, -2, 0, nullptr);
        reset();
        expect[0] = 0x7c1f;
        expect[1] = 0xffff;
        expect[6] = 0x83e0;
        expect[7] = 0xfc00;
        same(left, expect);
        oa::kingdoms::present::surface::Frame top = fresh();
        expand_interface(picture, colours, top, 0, -1, nullptr);
        reset();
        expect[0] = 0xffff;
        expect[1] = 0x801f;
        expect[2] = 0x83e0;
        expect[3] = 0xfc00;
        same(top, expect);
        oa::kingdoms::present::surface::Frame corner = fresh();
        expand_interface(picture, colours, corner, 4, 2, nullptr);
        reset();
        expect[16] = 0xfc00;
        expect[17] = 0x83e0;
        same(corner, expect);
    }
}

int main() {
    check_pack();
    check_alpha();
    check_shade_and_remap();
    check_remap();
    check_build();
    check_expand();
    check_selection();
    check_bounds();
    check_shipped_tables_stay();
    check_bind();
    check_clipped_draws();
    return oa::test::check_exit_status();
}
