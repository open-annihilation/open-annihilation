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
    IndexPlane source{4, source_bytes};
    IndexPlane destination{5, dest_bytes};
    blend(BlendKind::alpha, destination, source, IndexWindow{1, 0, 2, 1}, 1, 1, 0x09, table.data());
    check_bytes("alpha-placed", dest_bytes, 15);

    uint8_t kept[] = {0x10, 0x20};
    IndexPlane same{2, kept};
    blend(BlendKind::alpha, same, same, IndexWindow{2, 0, 1, 0}, 0, 0, 0, table.data());
    OA_CHECK(kept[0] == 0x10);
    OA_CHECK(kept[1] == 0x20);
}

void check_shade_and_remap() {
    uint8_t source_bytes[] = {0x4f, 0x09, 0x50, 0x6e};
    uint8_t shade_dest[] = {0x10, 0x20, 0x30, 0x01};
    uint8_t light_dest[] = {0x10, 0x20, 0x30, 0x01};
    const auto shade = filled(8192, 5, 7);
    const auto light = filled(8192, 9, 2);
    IndexPlane source{2, source_bytes};
    IndexPlane shade_plane{2, shade_dest};
    IndexPlane light_plane{2, light_dest};
    blend(BlendKind::shade, shade_plane, source, IndexWindow{0, 0, 1, 1}, 0, 0, 0x09, shade.data());
    blend(BlendKind::shade, light_plane, source, IndexWindow{0, 0, 1, 1}, 0, 0, 0x09, light.data());
    check_bytes("shade-rows", shade_dest, 4);
    check_bytes("light-rows", light_dest, 4);

    uint8_t mask_source[] = {0x01, 0x09, 0x02, 0x03};
    uint8_t gray_dest[] = {0x10, 0x11, 0x12, 0x13};
    uint8_t blue_dest[] = {0x10, 0x11, 0x12, 0x13};
    const auto gray = filled(256, 9, 4);
    const auto blue = filled(256, 3, 11);
    IndexPlane mask{2, mask_source};
    IndexPlane gray_plane{2, gray_dest};
    IndexPlane blue_plane{2, blue_dest};
    blend(BlendKind::remap, gray_plane, mask, IndexWindow{0, 0, 1, 1}, 0, 0, 0x09, gray.data());
    blend(BlendKind::remap, blue_plane, mask, IndexWindow{0, 0, 1, 1}, 0, 0, 0x09, blue.data());
    check_bytes("gray-mask", gray_dest, 4);
    check_bytes("blue-mask", blue_dest, 4);
}

void check_remap() {
    std::array<uint8_t, 256> table{};
    for (int i = 0; i < 256; ++i)
        table[static_cast<std::size_t>(i)] = static_cast<uint8_t>(255 - i);
    uint8_t rows[] = {0x01, 0x02, 0x03, 0xaa, 0x04, 0x05, 0x06, 0xbb};
    remap(rows, 4, 3, 2, table.data());
    check_bytes("remap-bytes", rows, 8);

    uint8_t aligned[] = {0x01, 0x02, 0x00, 0x03};
    remap(aligned, 4, 4, 1, aligned);
    check_bytes("remap-aligned", aligned, 4);

    uint8_t narrow[] = {0xaa, 0x01, 0x02, 0x00};
    remap(narrow + 1, 4, 3, 1, narrow + 1);
    check_bytes("remap-narrow", narrow, 4);

    uint8_t idle[] = {0x01, 0x02};
    remap(idle, 2, 0, 2, table.data());
    remap(idle, 2, 2, 0, table.data());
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
    IndexPlane source{2, source_bytes};
    IndexPlane destination{2, dest_bytes};
    blend(
        BlendKind::shade, destination, source, IndexWindow{0, 0, 1, 1}, 0, 0, 0x09, selected.shade
    );
    check_bytes("shade-rows", dest_bytes, 4);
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
    bind(colours, tables, ramp, set);
    OA_CHECK(set.ramp == ramp.samples.data());
    OA_CHECK(set.colours == colours.data());
    OA_CHECK(set.alpha == nullptr);
    OA_CHECK(set.shade == nullptr);
    OA_CHECK(ramp.samples[0] == 0x7fff);
    OA_CHECK((ramp.samples[1] & 0x8000) == 0);
}

int main() {
    check_pack();
    check_alpha();
    check_shade_and_remap();
    check_remap();
    check_build();
    check_expand();
    check_selection();
    check_bind();
    return oa::test::check_exit_status();
}
