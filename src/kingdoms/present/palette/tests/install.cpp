// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Each installed picture class expands through the ramp recorded for it,
// and the display tables blend the recorded rectangles.

#include "oa/kingdoms/present/palette.hpp"

#include "oa/base/sha256.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>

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

void check_ramp(const Ramp& ramp, const char* name) {
    std::array<uint8_t, 512> bytes{};
    for (int i = 0; i < 256; ++i) {
        const uint16_t sample = ramp.samples[static_cast<std::size_t>(i)];
        bytes[static_cast<std::size_t>(i * 2)] = static_cast<uint8_t>(sample);
        bytes[static_cast<std::size_t>(i * 2 + 1)] = static_cast<uint8_t>(sample >> 8);
        OA_CHECK((sample & 0x8000) == 0);
    }
    const auto text = oa::base::sha256::to_hex(oa::base::sha256::digest_of(bytes));
    const char* expect = recorded(name);
    OA_CHECK(expect != nullptr);
    if (expect == nullptr)
        return;
    OA_CHECK(std::string_view(text.data(), text.size()) == expect);
}

struct Loaded {
    oa::formats::palette_sets::Palette colours{};
    oa::formats::palette_sets::TableSet tables{};
    Ramp ramp{};
    Set set{};
    bool ok = false;
};

Loaded load_picture(const oa::AssetStore& store, const char* stem, bool picture) {
    Loaded loaded;
    const std::string base = std::string("palettes/") + stem;
    const auto file = store.read(picture ? base + ".pcx" : base + ".pal");
    if (picture) {
        const auto palette = oa::formats::palette_sets::palette_from_picture(file.bytes);
        OA_CHECK(palette.ok());
        if (!palette.ok())
            return loaded;
        loaded.colours = *palette.value;
    } else {
        OA_CHECK(file.bytes.size() == 1024);
        if (file.bytes.size() != 1024)
            return loaded;
        std::memcpy(loaded.colours.data(), file.bytes.data(), 1024);
    }
    auto keep =
        [&](const char* ext, std::optional<oa::AssetData>& held, std::span<const uint8_t>& slot) {
            held = store.read_if_present(base + ext);
            if (held.has_value())
                slot = held->bytes;
        };
    oa::formats::palette_sets::TableFiles files;
    std::optional<oa::AssetData> alpha;
    std::optional<oa::AssetData> shade;
    std::optional<oa::AssetData> light;
    std::optional<oa::AssetData> gray;
    std::optional<oa::AssetData> blue;
    keep(".alp", alpha, files.alpha);
    keep(".shd", shade, files.shade);
    keep(".lht", light, files.light);
    keep(".gry", gray, files.gray);
    keep(".blu", blue, files.blue);
    const auto tables = oa::formats::palette_sets::load_tables(files);
    OA_CHECK(tables.ok());
    if (!tables.ok())
        return loaded;
    loaded.tables = *tables.value;
    oa::kingdoms::present::palette::bind(loaded.colours, loaded.tables, loaded.ramp, loaded.set);
    loaded.ok = true;
    return loaded;
}

void check_display_blends(const Set& display) {
    uint8_t alpha_source[] = {10, 20, 9, 30};
    uint8_t alpha_dest[] = {1, 2, 3, 4};
    IndexPlane alpha_src{2, 2, 2, alpha_source};
    IndexPlane alpha_dst{2, 2, 2, alpha_dest};
    blend(
        BlendKind::alpha,
        alpha_dst,
        alpha_src,
        IndexWindow{0, 0, 1, 1},
        0,
        0,
        9,
        std::span<const uint8_t>(display.alpha, oa::formats::palette_sets::alpha_bytes)
    );
    check_bytes("alpha-display", alpha_dest, 4);

    uint8_t shade_source[] = {0x4f, 0x09, 0x58, 0x6e};
    uint8_t shade_dest[] = {0x10, 0x20, 0x30, 0x40};
    uint8_t light_dest[] = {0x10, 0x20, 0x30, 0x40};
    IndexPlane shade_src{2, 2, 2, shade_source};
    IndexPlane shade_dst{2, 2, 2, shade_dest};
    IndexPlane light_dst{2, 2, 2, light_dest};
    blend(
        BlendKind::shade,
        shade_dst,
        shade_src,
        IndexWindow{0, 0, 1, 1},
        0,
        0,
        9,
        std::span<const uint8_t>(display.shade, oa::formats::palette_sets::shade_bytes)
    );
    blend(
        BlendKind::shade,
        light_dst,
        shade_src,
        IndexWindow{0, 0, 1, 1},
        0,
        0,
        9,
        std::span<const uint8_t>(display.light, oa::formats::palette_sets::light_bytes)
    );
    check_bytes("shade-display", shade_dest, 4);
    check_bytes("light-display", light_dest, 4);

    uint8_t mask_source[] = {1, 9, 2, 3};
    uint8_t gray_dest[] = {4, 5, 6, 7};
    uint8_t blue_dest[] = {4, 5, 6, 7};
    IndexPlane mask_src{2, 2, 2, mask_source};
    IndexPlane gray_dst{2, 2, 2, gray_dest};
    IndexPlane blue_dst{2, 2, 2, blue_dest};
    blend(
        BlendKind::remap,
        gray_dst,
        mask_src,
        IndexWindow{0, 0, 1, 1},
        0,
        0,
        9,
        std::span<const uint8_t>(display.gray, oa::formats::palette_sets::gray_bytes)
    );
    blend(
        BlendKind::remap,
        blue_dst,
        mask_src,
        IndexWindow{0, 0, 1, 1},
        0,
        0,
        9,
        std::span<const uint8_t>(display.blue, oa::formats::palette_sets::blue_bytes)
    );
    check_bytes("gray-display", gray_dest, 4);
    check_bytes("blue-display", blue_dest, 4);
}

int main() {
    constexpr auto what = "palette ramps and table blends";
    const auto folder = oa::test::require_kingdoms_game_directory(what);
    if (std::filesystem::is_empty(folder))
        oa::test::missing_directory(
            oa::test::kKingdomsDirectory, what, "OA_KINGDOMS_GAME_DIR names an empty directory"
        );
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());

    Loaded gameart = load_picture(store, "gameart", true);
    Loaded side = load_picture(store, "arabipal", true);
    Loaded kingdom = load_picture(store, "veruna", true);
    Loaded features = load_picture(store, "veruna_features", true);
    Loaded effects = load_picture(store, "fx", true);
    Loaded logos = load_picture(store, "colorlogos", true);
    Loaded cursors = load_picture(store, "cursors", true);
    Loaded window = load_picture(store, "guipal", false);
    const auto font_file = store.read("fonts/decorativesm.pcx");
    const auto font_palette = oa::formats::palette_sets::palette_from_picture(font_file.bytes);
    OA_CHECK(font_palette.ok());
    Ramp font_ramp;
    Set font_set;
    oa::formats::palette_sets::TableSet no_tables;
    if (font_palette.ok())
        oa::kingdoms::present::palette::bind(*font_palette.value, no_tables, font_ramp, font_set);

    OA_CHECK(
        gameart.ok && side.ok && kingdom.ok && features.ok && effects.ok && logos.ok &&
        cursors.ok && window.ok
    );
    if (!gameart.ok)
        return oa::test::check_exit_status();

    check_ramp(gameart.ramp, "ramp-display");
    check_ramp(side.ramp, "ramp-unit");
    check_ramp(kingdom.ramp, "ramp-map");
    check_ramp(features.ramp, "ramp-feature");
    check_ramp(effects.ramp, "ramp-effect");
    check_ramp(logos.ramp, "ramp-logo");
    check_ramp(cursors.ramp, "ramp-cursor");
    check_ramp(window.ramp, "ramp-window");
    check_ramp(font_ramp, "ramp-font");

    OA_CHECK(side.set.alpha != nullptr);
    OA_CHECK(side.set.shade != nullptr);
    OA_CHECK(side.set.blue != nullptr);
    OA_CHECK(effects.set.alpha != nullptr);
    OA_CHECK(features.set.alpha != nullptr);

    Sources sources{
        &gameart.set,
        &side.set,
        &kingdom.set,
        &features.set,
        &effects.set,
        &logos.set,
        &cursors.set,
        &window.set
    };
    const Set display = tables_for(Asset::display, sources);
    OA_CHECK(display.alpha == gameart.set.alpha);
    OA_CHECK(display.shade == gameart.set.shade);
    OA_CHECK(display.light == gameart.set.light);
    OA_CHECK(display.gray == gameart.set.gray);
    OA_CHECK(display.blue == gameart.set.blue);
    const bool complete =
        display.alpha && display.shade && display.light && display.gray && display.blue;
    OA_CHECK(complete);
    if (complete)
        check_display_blends(display);

    const Set unit = tables_for(Asset::unit, sources);
    OA_CHECK(unit.ramp == side.set.ramp);
    OA_CHECK(unit.alpha == side.set.alpha);
    OA_CHECK(unit.shade == side.set.shade);
    OA_CHECK(unit.blue == side.set.blue);
    OA_CHECK(unit.light == gameart.set.light);
    OA_CHECK(unit.gray == gameart.set.gray);
    OA_CHECK(unit.light != side.set.light);
    OA_CHECK(unit.gray != side.set.gray);

    const Set map = tables_for(Asset::map, sources);
    OA_CHECK(map.ramp == kingdom.set.ramp);
    OA_CHECK(map.gray == kingdom.set.gray);
    OA_CHECK(map.gray != nullptr);
    OA_CHECK(map.alpha == nullptr);

    OA_CHECK(tables_for(Asset::feature, sources).alpha == nullptr);
    OA_CHECK(tables_for(Asset::feature, sources).ramp == features.set.ramp);
    OA_CHECK(tables_for(Asset::shadow, sources).alpha == nullptr);
    OA_CHECK(tables_for(Asset::effect, sources).ramp == effects.set.ramp);
    OA_CHECK(tables_for(Asset::logo, sources).alpha == nullptr);
    OA_CHECK(tables_for(Asset::cursor, sources).alpha == nullptr);

    const Set gui = tables_for(Asset::gui, sources);
    OA_CHECK(gui.opaque);
    OA_CHECK(gui.ramp == nullptr);
    OA_CHECK(gui.colours == window.set.colours);
    Sources font_sources{};
    font_sources.window = &font_set;
    const Set font = tables_for(Asset::font, font_sources);
    OA_CHECK(font.opaque);
    OA_CHECK(font.ramp == nullptr);
    OA_CHECK(font.colours == font_set.colours);

    return oa::test::check_exit_status();
}
