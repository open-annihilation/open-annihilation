// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The render profile's palettes and tables against the installed game's files.
#include "oa/formats/hpi.hpp"
#include "oa/formats/palette_sets.hpp"
#include "oa/kingdoms/present/scene/render_profile.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace {
using namespace oa::kingdoms::present;
namespace sets = oa::formats::palette_sets;
using oa::present::PictureUse;

/// One palette's files, bound as the match binds them.
struct Loaded {
    std::vector<uint8_t> shade{};
    std::vector<uint8_t> gray{};
    sets::Palette colours{};
    sets::TableSet tables{};
    palette::Ramp ramp{};
    palette::Set set{};

    Loaded(const oa::AssetStore& store, const char* stem) {
        const auto base = std::string("palettes/") + stem;
        const auto decoded = sets::palette_from_picture(store.read(base + ".pcx").bytes);
        OA_CHECK(decoded.ok());
        if (decoded.ok())
            colours = *decoded.value;
        const auto read = [&](const char* extension) {
            const auto file = store.read_if_present(base + extension);
            return file ? std::vector<uint8_t>(file->bytes.begin(), file->bytes.end())
                        : std::vector<uint8_t>{};
        };
        shade = read(".shd");
        gray = read(".gry");
        sets::TableFiles files{};
        files.shade = shade;
        files.gray = gray;
        auto held = sets::load_tables(files);
        OA_CHECK(held.ok());
        if (held.ok())
            tables = *held.value;
        palette::bind(colours, tables, ramp, set);
    }

    Loaded(const Loaded&) = delete;
    Loaded& operator=(const Loaded&) = delete;
};

/// Compares a use's colours with its file, reduced to the five bits a channel
/// the frame holds. The display gives green a sixth bit, which stays clear.
void check_palette(
    const oa::present::GameRenderProfile& rules,
    PictureUse use,
    std::size_t colour_set,
    const Loaded& file
) {
    const auto shown = rules.colours(rules.context, use, static_cast<uint8_t>(colour_set)).palette;
    OA_CHECK(shown.size() == file.colours.size());
    if (shown.size() != file.colours.size())
        return;
    for (std::size_t i = 0; i < shown.size(); i += 4) {
        const auto wide = [&](std::size_t channel) {
            const uint32_t five = file.colours[i + channel] >> 3;
            return static_cast<uint8_t>(five << 3 | five >> 2);
        };
        const uint32_t six = (file.colours[i + 1] >> 3) << 1;
        OA_CHECK(shown[i] == wide(0) && shown[i + 2] == wide(2));
        OA_CHECK(shown[i + 1] == static_cast<uint8_t>(six << 2 | six >> 4));
    }
}

} // namespace

int main() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("render profile palettes"));
    store.discover(oa::kingdoms_discovery_plan());

    const Loaded side(store, "arabipal");
    const Loaded kingdom(store, "veruna");
    const Loaded features(store, "veruna_features");
    const Loaded effects(store, "fx");
    const Loaded logos(store, "colorlogos");
    const Loaded cursors(store, "cursors");
    scene::KingdomsRenderProfile profile;
    profile.sources.kingdom = &kingdom.set;
    profile.sources.features = &features.set;
    profile.sources.effects = &effects.set;
    profile.sources.logos = &logos.set;
    profile.sources.cursors = &cursors.set;
    profile.units[2] = &side.set;
    profile.units[scene::feature_colour_set] = &features.set;

    const auto& rules = profile.rules;
    check_palette(rules, PictureUse::terrain, 0, kingdom);
    check_palette(rules, PictureUse::feature, 0, features);
    check_palette(rules, PictureUse::effect, 0, effects);
    check_palette(rules, PictureUse::logo, 0, logos);
    check_palette(rules, PictureUse::cursor, 0, cursors);
    check_palette(rules, PictureUse::unit, 2, side);
    check_palette(rules, PictureUse::unit, scene::feature_colour_set, features);

    const auto unit = rules.colours(rules.context, PictureUse::unit, 2);
    OA_CHECK(!side.shade.empty() && std::ranges::equal(unit.shade, side.shade));
    const auto ground = rules.colours(rules.context, PictureUse::terrain, 0);
    OA_CHECK(!kingdom.gray.empty() && std::ranges::equal(ground.gray, kingdom.gray));
    OA_CHECK(rules.colours(rules.context, PictureUse::unit, 3).palette.empty());
    return oa::test::check_exit_status();
}
