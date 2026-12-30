// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The plot accessors: what the spatial state reads of a cell's canonical
// plot and FeatureDef table, and what a copy of its own words holds.
#include "oa/sim/spatial_state/spatial.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace {
namespace spatial = oa::sim::spatial_state;

constexpr uint16_t marker = 0xfffc;       // a reserved word other than a continuation
constexpr uint16_t continuation = 0xfffe; // spatial::feature_continuation

/// A FeatureDef with the fields the accessors read.
oa::FeatureDef def(uint16_t flags, int8_t height, int16_t x, int16_t z, float metal) {
    oa::FeatureDef d{};
    d.flags = flags;
    d.height = height;
    d.footprint_x = x;
    d.footprint_z = z;
    d.metal = metal;
    return d;
}

/// A canonical plot holding a feature word and its record word.
oa::MapPlot cell(uint16_t word, uint16_t record = 0) {
    oa::MapPlot plot{};
    plot.feature = word;
    plot.feature_record = record;
    return plot;
}

/// A world of `width` by `height` plots over `cells` and `defs`.
spatial::World world(
    uint32_t width,
    uint32_t height,
    std::vector<oa::MapPlot>& cells,
    std::span<const oa::FeatureDef> defs
) {
    spatial::World w;
    w.terrain_width = width;
    w.terrain_height = height;
    w.plots.resize(cells.size());
    w.map_plots = cells;
    w.feature_defs = defs;
    return w;
}

// Each plot's own fields, the back offsets of continuations only, and the
// table coverage of its tables.
void plain_fields() {
    std::vector<oa::MapPlot> cells(4, cell(spatial::no_feature));
    cells[1].high_height = 9;
    cells[1].low_height = 3;
    cells[1].metal = 77;
    cells[2] = cell(continuation, 0x0201); // two columns and one row back
    cells[3] = cell(5, 0x0201);            // an origin's record word is its slot
    const std::array<oa::FeatureDef, 0> none{};
    auto w = world(2, 2, cells, none);
    OA_CHECK(spatial::plots_cover_map(w));
    OA_CHECK(spatial::plot_high_height(w, 1) == 9 && spatial::plot_low_height(w, 1) == 3);
    OA_CHECK(spatial::plot_metal(w, 1) == 77 && spatial::plot_metal(w, 0) == 0);
    OA_CHECK(spatial::plot_feature_word(w, 2) == continuation);
    OA_CHECK(spatial::plot_feature_back_x(w, 2) == 2 && spatial::plot_feature_back_z(w, 2) == 1);
    OA_CHECK(spatial::plot_feature_back_x(w, 3) == 0 && spatial::plot_feature_back_z(w, 3) == 0);
    w.plots.resize(3);
    OA_CHECK(!spatial::plots_cover_map(w));
    w.plots.resize(4);
    w.map_plots = std::span(cells).first(3);
    OA_CHECK(!spatial::plots_cover_map(w));
    // The claim mark is MapPlot.flags bit plot_claimed, beside the others.
    cells[0].flags = 0x80;
    OA_CHECK(!spatial::plot_claimed_by_yard(w, 0));
    cells[0].flags = 0x82;
    OA_CHECK(spatial::plot_claimed_by_yard(w, 0));
}

// The origin word and its definition through a continuation, and each
// feature fact of the definition.
void feature_facts() {
    const std::array<oa::FeatureDef, 3> defs{
        def(OA_FEATURE_FLAG_BLOCKING | OA_FEATURE_FLAG_INDESTRUCTIBLE, -2, 2, 3, 40.0F),
        def(OA_FEATURE_FLAG_GEOTHERMAL, 12, 1, 1, 0.0F),
        def(0, 0, 4, 1, 0.5F),
    };
    // A 3 by 2 map: feature 0 at 0 with continuations at 1 (back 1, 0) and
    // 4 (back 1, 1); feature 1 at 2; feature 2 at 3; an empty plot at 5.
    std::vector<oa::MapPlot> cells{
        cell(0, 17),
        cell(continuation, 0x0100),
        cell(1),
        cell(2),
        cell(continuation, 0x0101),
        cell(spatial::no_feature)
    };
    auto w = world(3, 2, cells, defs);
    OA_CHECK(spatial::plot_origin_word(w, 0) == 0 && spatial::plot_origin_word(w, 1) == 0);
    OA_CHECK(spatial::plot_origin_word(w, 4) == 0 && spatial::plot_origin_word(w, 5) == 0xffff);
    OA_CHECK(spatial::plot_feature_def(w, 4) == &defs[0]);
    OA_CHECK(spatial::plot_feature_def(w, 5) == nullptr);
    OA_CHECK(spatial::feature_def_of(w, 2) == &defs[2] && spatial::feature_def_of(w, 3) == nullptr);
    OA_CHECK(spatial::feature_def_of(w, marker) == nullptr);
    // FeatureDef.height is signed; the byte keeps its bits.
    OA_CHECK(
        spatial::plot_feature_height(w, 1) == 0xfe && spatial::plot_feature_height(w, 2) == 12
    );
    OA_CHECK(spatial::plot_feature_height(w, 5) == 0);
    const auto origin_foot = spatial::plot_feature_footprint(w, 4);
    const auto empty_foot = spatial::plot_feature_footprint(w, 5);
    OA_CHECK(origin_foot[0] == 2 && origin_foot[1] == 3);
    OA_CHECK(empty_foot[0] == 1 && empty_foot[1] == 1);
    OA_CHECK(spatial::plot_metal_feature(w, 1) && spatial::plot_metal_feature(w, 3));
    OA_CHECK(!spatial::plot_metal_feature(w, 2) && !spatial::plot_metal_feature(w, 5));
    OA_CHECK(spatial::plot_geo_feature(w, 2) && !spatial::plot_geo_feature(w, 0));
    OA_CHECK(spatial::plot_indestructible_feature(w, 4));
    OA_CHECK(!spatial::plot_indestructible_feature(w, 3));
}

// Every branch of the blocking test.
void blocking() {
    const std::array<oa::FeatureDef, 2> defs{
        def(OA_FEATURE_FLAG_BLOCKING, 0, 1, 1, 0.0F), def(0, 0, 1, 1, 0.0F)
    };
    std::vector<oa::MapPlot> cells{
        cell(spatial::no_feature),  // 0: empty
        cell(0),                    // 1: a blocking definition
        cell(1),                    // 2: an open definition
        cell(9),                    // 3: a word past the table
        cell(marker),               // 4: a reserved marker
        cell(continuation, 0x0300), // 5: back to 2, open
        cell(continuation, 0x0500), // 6: back to 1, blocking
        cell(continuation, 0x0200), // 7: back to 5, a continuation
        cell(continuation, 0x0500), // 8: back to 3, past the table
        cell(continuation, 0x0a00), // 9: back past the first plot
    };
    auto w = world(10, 1, cells, defs);
    const std::array<bool, 10> blocks{
        false, true, false, true, true, false, true, false, false, false
    };
    for (std::size_t index = 0; index < blocks.size(); ++index)
        OA_CHECK(spatial::plot_feature_blocks(w, index) == blocks[index]);
}

/// The feature facts a match used to copy into every plot when a footprint
/// changed: the reference the accessors are held to.
struct Projected {
    bool blocking{}, metal{}, geo{}, indestructible{};
    uint8_t height{};
    int16_t footprint_x = 1, footprint_z = 1;
    uint16_t word = spatial::no_feature;
    uint8_t back_x{}, back_z{};
};

Projected project(
    const std::vector<oa::MapPlot>& plots,
    std::span<const oa::FeatureDef> defs,
    std::size_t width,
    std::size_t index
) {
    const auto table = [&](uint16_t word) -> const oa::FeatureDef* {
        return word < defs.size() ? &defs[word] : nullptr;
    };
    const auto origin_word = [&](std::size_t at) -> uint16_t {
        const auto& plot = plots[at];
        if (plot.feature != continuation)
            return plot.feature;
        const uint16_t record = plot.feature_record;
        const auto back = static_cast<std::size_t>(record & 0xffu) * width + (record >> 8);
        return back <= at ? plots[at - back].feature : spatial::no_feature;
    };
    Projected out;
    const auto& from = plots[index];
    const uint16_t word = from.feature;
    const uint16_t record = from.feature_record;
    out.word = word;
    out.back_x = word == continuation ? static_cast<uint8_t>(record >> 8) : uint8_t{0};
    out.back_z = word == continuation ? static_cast<uint8_t>(record & 0xffu) : uint8_t{0};
    if (word == spatial::no_feature)
        out.blocking = false;
    else if (word < OA_PLOT_FEATURE_RESERVED) {
        const auto* d = table(word);
        out.blocking = d == nullptr || (d->flags & OA_FEATURE_FLAG_BLOCKING) != 0;
    } else if (word != continuation)
        out.blocking = true;
    else {
        const auto origin = origin_word(index);
        const auto* d = origin >= OA_PLOT_FEATURE_RESERVED ? nullptr : table(origin);
        out.blocking = d != nullptr && (d->flags & OA_FEATURE_FLAG_BLOCKING) != 0;
    }
    const auto origin = origin_word(index);
    const auto* d = origin < OA_PLOT_FEATURE_RESERVED ? table(origin) : nullptr;
    out.height = d != nullptr ? static_cast<uint8_t>(d->height) : uint8_t{0};
    out.footprint_x = d != nullptr ? d->footprint_x : int16_t{1};
    out.footprint_z = d != nullptr ? d->footprint_z : int16_t{1};
    out.metal = d != nullptr && d->metal != 0.0F;
    out.geo = d != nullptr && (d->flags & OA_FEATURE_FLAG_GEOTHERMAL) != 0;
    out.indestructible = d != nullptr && (d->flags & OA_FEATURE_FLAG_INDESTRUCTIBLE) != 0;
    return out;
}

// Generated maps of every word kind: the accessors read what the projection
// copied, plot for plot.
void matches_projection() {
    const std::array<oa::FeatureDef, 4> defs{
        def(OA_FEATURE_FLAG_BLOCKING | OA_FEATURE_FLAG_INDESTRUCTIBLE, 7, 2, 2, 10.0F),
        def(OA_FEATURE_FLAG_GEOTHERMAL, -5, 3, 1, 0.0F),
        def(0, 0, 1, 1, 0.0F),
        def(OA_FEATURE_FLAG_BLOCKING, 100, 1, 4, -1.0F),
    };
    constexpr std::size_t width = 7, height = 5;
    uint32_t state = 0x2545f491u;
    const auto next = [&state] {
        state = state * 1664525u + 1013904223u;
        return state >> 8;
    };
    const std::array<uint16_t, 8> words{0, 1, 2, 3, 6, marker, 0xfffb, spatial::no_feature};
    for (int round = 0; round < 200; ++round) {
        std::vector<oa::MapPlot> cells(width * height);
        for (auto& plot : cells) {
            const auto bits = next();
            plot.feature = bits % 3 == 0 ? continuation : words[bits % words.size()];
            plot.feature_record = static_cast<uint16_t>(bits >> 4);
            if (plot.feature == continuation)
                plot.feature_record =
                    static_cast<uint16_t>(((bits >> 4) % 4 << 8) | ((bits >> 7) % 3));
        }
        const auto table = std::span(defs).first(round % 5);
        auto w = world(width, height, cells, table);
        for (std::size_t index = 0; index < cells.size(); ++index) {
            const auto want = project(cells, table, width, index);
            const auto foot = spatial::plot_feature_footprint(w, index);
            OA_CHECK(spatial::plot_feature_word(w, index) == want.word);
            OA_CHECK(spatial::plot_feature_back_x(w, index) == want.back_x);
            OA_CHECK(spatial::plot_feature_back_z(w, index) == want.back_z);
            OA_CHECK(spatial::plot_feature_blocks(w, index) == want.blocking);
            OA_CHECK(spatial::plot_feature_height(w, index) == want.height);
            OA_CHECK(foot[0] == want.footprint_x && foot[1] == want.footprint_z);
            OA_CHECK(spatial::plot_metal_feature(w, index) == want.metal);
            OA_CHECK(spatial::plot_geo_feature(w, index) == want.geo);
            OA_CHECK(spatial::plot_indestructible_feature(w, index) == want.indestructible);
        }
    }
}

// A spatial plot holds the occupants and nothing else: a copy is the whole
// plot. A copy of the world views the same canonical plots.
void copies() {
    static_assert(sizeof(spatial::Plot) == 2 * sizeof(spatial::UnitId));
    spatial::Plot plot{};
    plot.ground = 3;
    plot.air = 4;
    const spatial::Plot copy = plot;
    OA_CHECK(copy.ground == 3 && copy.air == 4);
    std::vector<oa::MapPlot> cells(1, cell(spatial::no_feature));
    const std::array<oa::FeatureDef, 0> none{};
    auto w = world(1, 1, cells, none);
    const auto other = w;
    cells[0].high_height = 50;
    OA_CHECK(spatial::plot_high_height(other, 0) == 50);
    OA_CHECK(other.map_plots.data() == w.map_plots.data());
}

// The canonical plots back the helpers that take them: the mean height and
// the origin under a point read the MapPlot's own fields.
void point_helpers() {
    std::array<oa::MapPlot, 2> plots{cell(4), cell(continuation, 0x0100)};
    plots[1].high_height = 8;
    plots[1].low_height = 3;
    OA_CHECK(spatial::plot_mean_height_at(16 << 16, 0, plots, 2, 1) == 5);
    OA_CHECK(spatial::feature_origin_plot_at(0x100000, 0, plots, 2, 1) == 0);
    OA_CHECK(spatial::plot_index_at(1, 0, plots, 2, 1) == 1);
}
} // namespace

int main() {
    plain_fields();
    feature_facts();
    blocking();
    matches_projection();
    copies();
    point_helpers();
    return oa::test::check_exit_status();
}
