// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/hud/megamap.hpp"

#include "oa/present/polygon.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstring>
#include <limits>

namespace oa::ui::hud {
namespace {

constexpr std::size_t kPaletteEntryBytes = 4;
constexpr std::size_t kPaletteEntries = 256;
/// Values a colour channel takes, 0 to 255.
constexpr std::size_t kChannelValues = 256;
/// Picture rows each band of a terrain downscale holds.
constexpr uint32_t kTerrainBandRows = 16;
/// UI colours (Game.ui_colors) of the rings, as the minimap draws them.
constexpr std::size_t kSensorRingColor = 10;
constexpr std::size_t kJammerRingColor = 12;
constexpr std::size_t kInterceptorRingColor = 15;
/// UI colour of the first weapon's ring and palette index of the second's
/// and third's, while the order-queue modifier is held.
constexpr std::size_t kFirstWeaponRingColor = 6;
constexpr uint8_t kOtherWeaponRingColor = 1;
/// Chords of a dotted ring.
constexpr int32_t kDottedRingChords = 0x20;
/// Steps the ground point under a megamap pixel takes at most.
constexpr int kGroundSteps = 8;
/// Rows tried past the steps' furthest rows each way, beyond a pixel's worth.
constexpr int32_t kGroundSearchPad = 2;
/// Megamap pixels between path dots, across and down; the dots lie this far
/// apart along the diagonal.
constexpr int32_t kPathDotSpacing = 20;
/// Map pixels across and down one footprint cell.
constexpr int32_t kFootprintCellPixels = 16;
/// Ticks a second, squared: a gravity a tick each tick times this is the
/// gravity a second each second.
constexpr int64_t kTicksSquared = 30 * 30;
/// One in 16.16 fixed point.
constexpr int64_t kFixedOne = 65536;

std::string lower(std::string_view text) {
    std::string out(text);
    for (auto& c : out)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::string_view trim(std::string_view text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front())) != 0)
        text.remove_prefix(1);
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back())) != 0)
        text.remove_suffix(1);
    return text;
}

/// The value of a line, up to its ';' comment, trimmed.
std::string_view value_of(std::string_view text) {
    const auto comment = text.find(';');
    if (comment != std::string_view::npos)
        text = text.substr(0, comment);
    return trim(text);
}

bool read_switch(std::string_view value) {
    return lower(value) == "true" || value == "1";
}

uint8_t read_index(std::string_view value, uint8_t fallback) {
    int32_t number = 0;
    const auto result = std::from_chars(value.data(), value.data() + value.size(), number);
    if (result.ec != std::errc{} || number < 0 || number > 255)
        return fallback;
    return static_cast<uint8_t>(number);
}

/// Squared distance between a palette entry and a colour.
int32_t
distance(std::span<const uint8_t> palette, std::size_t entry, int32_t r, int32_t g, int32_t b) {
    const auto at = entry * kPaletteEntryBytes;
    const int32_t dr = palette[at] - r, dg = palette[at + 1] - g, db = palette[at + 2] - b;
    return dr * dr + dg * dg + db * db;
}

/// Turns an sRGB channel, 0 to 255, into linear light, 0 to 1.
float linear_channel(int32_t value) {
    const float channel = static_cast<float>(value) / 255.0F;
    if (channel <= 0.04045F)
        return channel / 12.92F;
    const float base = (channel + 0.055F) / 1.055F;
    return static_cast<float>(std::pow(static_cast<double>(base), static_cast<double>(2.4F)));
}

/// Each sRGB channel's linear light (linear_channel), worked out once.
const std::array<float, kChannelValues>& linear_channels() {
    static const std::array<float, kChannelValues> table = [] {
        std::array<float, kChannelValues> out{};
        for (std::size_t value = 0; value < out.size(); ++value)
            out[value] = linear_channel(static_cast<int32_t>(value));
        return out;
    }();
    return table;
}

/// Converts an sRGB colour to OKLab: lightness and two colour axes.
///
/// @param red red, 0 to 255
/// @param green green, 0 to 255
/// @param blue blue, 0 to 255
/// @return the lightness and the two axes
std::array<float, 3> oklab(int32_t red, int32_t green, int32_t blue) {
    const auto& linear = linear_channels();
    const float r = linear[static_cast<std::size_t>(red)];
    const float g = linear[static_cast<std::size_t>(green)];
    const float b = linear[static_cast<std::size_t>(blue)];
    const float l = std::cbrt(0.4122214708F * r + 0.5363325363F * g + 0.0514459929F * b);
    const float m = std::cbrt(0.2119034982F * r + 0.6806995451F * g + 0.1073969566F * b);
    const float s = std::cbrt(0.0883024619F * r + 0.2817188376F * g + 0.6299787005F * b);
    return {
        0.2104542553F * l + 0.7936177850F * m - 0.0040720468F * s,
        1.9779984951F * l - 2.4285922050F * m + 0.4505937099F * s,
        0.0259040371F * l + 0.7827717662F * m - 0.8086757660F * s,
    };
}

/// Squared distance between two OKLab colours.
float lab_distance(const std::array<float, 3>& a, const std::array<float, 3>& b) {
    const float dl = a[0] - b[0], da = a[1] - b[1], db = a[2] - b[2];
    return dl * dl + da * da + db * db;
}

/// The two entries of the whole palette nearest a colour by squared
/// distance in red, green and blue; the first one found wins a tie. The
/// second is none when the palette has a single entry.
std::array<std::size_t, 2>
nearest_two(std::span<const uint8_t> palette, int32_t r, int32_t g, int32_t b, bool& has_second) {
    std::size_t nearest = 0, second = 0;
    int32_t best = std::numeric_limits<int32_t>::max(), runner = best;
    for (std::size_t entry = 0; entry < kPaletteEntries; ++entry) {
        const int32_t d = distance(palette, entry, r, g, b);
        if (d < best) {
            runner = best;
            second = nearest;
            best = d;
            nearest = entry;
        } else if (d < runner) {
            runner = d;
            second = entry;
        }
    }
    has_second = runner != std::numeric_limits<int32_t>::max();
    return {nearest, second};
}

/// The two entries of a perceptual palette that look nearest a colour; the
/// first one found wins a tie.
std::array<std::size_t, 2> nearest_two_perceptual(
    const PerceptualPalette& palette, int32_t r, int32_t g, int32_t b, bool& has_second
) {
    const auto lab = oklab(r, g, b);
    std::size_t nearest = 0, second = 0;
    float best = std::numeric_limits<float>::max(), runner = best;
    for (std::size_t index = 0; index < palette.lab.size(); ++index) {
        const float d = lab_distance(palette.lab[index], lab);
        if (d < best) {
            runner = best;
            second = nearest;
            best = d;
            nearest = index;
        } else if (d < runner) {
            runner = d;
            second = index;
        }
    }
    has_second = palette.lab.size() > 1;
    return {palette.entries[nearest], palette.entries[second]};
}

/// A perceptual palette's entries in order of lightness, for a search that
/// stops where lightness alone puts every entry left farther than the two
/// nearest found.
struct LightnessOrder {
    std::vector<uint32_t> positions; ///< places in the palette, by lightness, ties by place
    std::vector<float> lightness;    ///< each one's lightness, in that order
};

/// Orders a perceptual palette's entries by lightness.
///
/// @param palette the palette
/// @return its entries' places and lightness, darkest first
LightnessOrder lightness_order(const PerceptualPalette& palette) {
    LightnessOrder order;
    order.positions.resize(palette.lab.size());
    for (std::size_t index = 0; index < order.positions.size(); ++index)
        order.positions[index] = static_cast<uint32_t>(index);
    std::stable_sort(order.positions.begin(), order.positions.end(), [&](uint32_t a, uint32_t b) {
        return palette.lab[a][0] < palette.lab[b][0];
    });
    order.lightness.reserve(order.positions.size());
    for (const uint32_t position : order.positions)
        order.lightness.push_back(palette.lab[position][0]);
    return order;
}

/// An entry a search found: its squared distance and its place in the palette.
struct Found {
    float distance{std::numeric_limits<float>::infinity()};
    uint32_t position{std::numeric_limits<uint32_t>::max()};
};

/// Tells whether a found entry ranks before another: nearer, or as near and
/// earlier in the palette, as a search in the palette's order keeps them.
bool ranks_before(const Found& a, const Found& b) {
    return a.distance < b.distance || (a.distance == b.distance && a.position < b.position);
}

/// Returns the two entries of a perceptual palette that look nearest a
/// colour, the same two nearest_two_perceptual finds, searching outward in
/// lightness from the colour's.
///
/// An entry's squared distance is at least the square of its difference in
/// lightness, so each way stops at the first entry whose difference alone
/// is past the second nearest found.
///
/// @param palette the entries to choose from; not empty
/// @param order its entries by lightness (lightness_order)
/// @param lab the colour in OKLab
/// @param[out] has_second whether the palette has a second entry
/// @return the nearest entry's palette index and the second's
std::array<std::size_t, 2> nearest_two_by_lightness(
    const PerceptualPalette& palette,
    const LightnessOrder& order,
    const std::array<float, 3>& lab,
    bool& has_second
) {
    Found nearest, second;
    const auto consider = [&](std::size_t rank) {
        const uint32_t position = order.positions[rank];
        const Found found{lab_distance(palette.lab[position], lab), position};
        if (ranks_before(found, nearest)) {
            second = nearest;
            nearest = found;
        } else if (ranks_before(found, second)) {
            second = found;
        }
    };
    // Whether an entry's difference in lightness alone puts it past the
    // second nearest found, and so every entry farther that way.
    const auto beyond = [&](std::size_t rank) {
        const float difference = order.lightness[rank] - lab[0];
        return difference * difference > second.distance;
    };
    const auto& lightness = order.lightness;
    std::size_t up = static_cast<std::size_t>(
        std::lower_bound(lightness.begin(), lightness.end(), lab[0]) - lightness.begin()
    );
    std::size_t down = up;
    bool upward = up < lightness.size();
    bool downward = down > 0;
    while (upward || downward) {
        if (upward) {
            if (beyond(up)) {
                upward = false;
            } else {
                consider(up);
                upward = ++up < lightness.size();
            }
        }
        if (downward) {
            if (beyond(down - 1)) {
                downward = false;
            } else {
                consider(down - 1);
                downward = --down > 0;
            }
        }
    }
    has_second = palette.lab.size() > 1;
    const uint32_t second_position =
        second.position < palette.lab.size() ? second.position : nearest.position;
    return {palette.entries[nearest.position], palette.entries[second_position]};
}

} // namespace

PerceptualPalette
perceptual_palette(std::span<const uint8_t> palette, std::span<const uint8_t> pixels) {
    PerceptualPalette out;
    if (palette.size() < kPaletteEntries * kPaletteEntryBytes)
        return out;
    std::array<bool, kPaletteEntries> used{};
    for (const uint8_t pixel : pixels)
        used[pixel] = true;
    const bool every = pixels.empty();
    for (std::size_t entry = 0; entry < kPaletteEntries; ++entry) {
        if (!every && !used[entry])
            continue;
        const auto at = entry * kPaletteEntryBytes;
        out.entries.push_back(static_cast<uint8_t>(entry));
        out.lab.push_back(oklab(palette[at], palette[at + 1], palette[at + 2]));
    }
    return out;
}

uint8_t nearest_perceptual(const PerceptualPalette& palette, int32_t r, int32_t g, int32_t b) {
    if (palette.entries.empty())
        return 0;
    bool has_second = false;
    return static_cast<uint8_t>(nearest_two_perceptual(palette, r, g, b, has_second)[0]);
}

uint8_t nearest_palette_entry(std::span<const uint8_t> palette, int32_t r, int32_t g, int32_t b) {
    if (palette.size() < kPaletteEntries * kPaletteEntryBytes)
        return 0;
    bool has_second = false;
    return static_cast<uint8_t>(nearest_two(palette, r, g, b, has_second)[0]);
}

MegamapLayout megamap_layout(
    int32_t view_left,
    int32_t view_top,
    int32_t view_width,
    int32_t view_height,
    int32_t map_width,
    int32_t map_height
) noexcept {
    MegamapLayout layout{};
    if (view_width <= 0 || view_height <= 0 || map_width <= 0 || map_height <= 0)
        return layout;
    layout.map_width = map_width;
    layout.map_height = map_height;
    // The map's aspect kept: the wider side fills the view.
    if (static_cast<int64_t>(map_width) * view_height >=
        static_cast<int64_t>(map_height) * view_width) {
        layout.width = view_width;
        layout.height = std::max<int32_t>(
            1, static_cast<int32_t>(static_cast<int64_t>(map_height) * view_width / map_width)
        );
    } else {
        layout.height = view_height;
        layout.width = std::max<int32_t>(
            1, static_cast<int32_t>(static_cast<int64_t>(map_width) * view_height / map_height)
        );
    }
    layout.left = view_left + (view_width - layout.width) / 2;
    layout.top = view_top + (view_height - layout.height) / 2;
    return layout;
}

std::array<int32_t, 2>
megamap_point(const MegamapLayout& layout, int32_t map_x, int32_t map_z) noexcept {
    if (layout.map_width <= 0 || layout.map_height <= 0)
        return {layout.left, layout.top};
    return {
        layout.left +
            static_cast<int32_t>(static_cast<int64_t>(map_x) * layout.width / layout.map_width),
        layout.top +
            static_cast<int32_t>(static_cast<int64_t>(map_z) * layout.height / layout.map_height),
    };
}

std::optional<std::array<int32_t, 2>>
megamap_map_point(const MegamapLayout& layout, int32_t x, int32_t y) noexcept {
    if (layout.width <= 0 || layout.height <= 0 || x < layout.left || y < layout.top ||
        x >= layout.left + layout.width || y >= layout.top + layout.height)
        return std::nullopt;
    return std::array<int32_t, 2>{
        static_cast<int32_t>(
            static_cast<int64_t>(x - layout.left) * layout.map_width / layout.width
        ),
        static_cast<int32_t>(
            static_cast<int64_t>(y - layout.top) * layout.map_height / layout.height
        ),
    };
}

std::array<int32_t, 2> megamap_lifted_point(
    const MegamapLayout& layout, int32_t map_x, int32_t height, int32_t map_z
) noexcept {
    return megamap_point(layout, map_x, map_z - height / 2);
}

namespace {

/// The map coordinate whose megamap pixel is `pixel`, taken from the middle
/// of the pixel and moved until it lies in that pixel.
int32_t middle_of_pixel(int32_t pixel, int32_t size, int32_t map_size) noexcept {
    const auto drawn = [&](int32_t map) {
        return static_cast<int32_t>(static_cast<int64_t>(map) * size / map_size);
    };
    auto map = static_cast<int32_t>((2 * static_cast<int64_t>(pixel) + 1) * map_size / (2 * size));
    while (drawn(map) < pixel)
        ++map;
    while (map > 0 && drawn(map) > pixel)
        --map;
    return map;
}

} // namespace

std::optional<MegamapGround> megamap_ground_point(
    const MegamapLayout& layout, int32_t x, int32_t y, const GroundHeights& ground
) noexcept {
    if (!megamap_map_point(layout, x, y))
        return std::nullopt;
    const auto height_at = [&](int32_t map_x, int32_t map_z) {
        return ground.height != nullptr ? ground.height(ground.user, map_x, map_z) : 0;
    };
    MegamapGround out{};
    out.x = middle_of_pixel(x - layout.left, layout.width, layout.map_width);
    const int32_t projected = middle_of_pixel(y - layout.top, layout.height, layout.map_height);
    const int32_t last_row = std::max(0, layout.map_height - 1);
    out.z = projected;
    int32_t lowest = out.z;
    int32_t highest = out.z;
    for (int step = 0; step < kGroundSteps; ++step) {
        const int32_t row = std::clamp(projected + height_at(out.x, out.z) / 2, 0, last_row);
        lowest = std::min(lowest, row);
        highest = std::max(highest, row);
        if (row == out.z)
            break;
        out.z = row;
    }
    out.height = height_at(out.x, out.z);
    const auto drawn_row = [&](int32_t row, int32_t height) {
        return megamap_lifted_point(layout, out.x, height, row)[1];
    };
    if (drawn_row(out.z, out.height) == y)
        return out;
    // Across a sharp change of height the steps go back and forth: every row
    // between the furthest two is tried, and the one drawn nearest the pixel
    // wins.
    const int32_t pad = (layout.map_height + layout.height - 1) / layout.height + kGroundSearchPad;
    const int32_t first = std::max(0, lowest - pad);
    const int32_t last = std::min(last_row, highest + pad);
    int32_t best_row = out.z;
    int32_t best_height = out.height;
    int32_t best_screen = std::abs(drawn_row(out.z, out.height) - y);
    int32_t best_world = std::abs(out.z - out.height / 2 - projected);
    for (int32_t row = first; row <= last; ++row) {
        const int32_t height = height_at(out.x, row);
        const int32_t screen = std::abs(drawn_row(row, height) - y);
        const int32_t world = std::abs(row - height / 2 - projected);
        if (screen < best_screen || (screen == best_screen && world < best_world)) {
            best_row = row;
            best_height = height;
            best_screen = screen;
            best_world = world;
        }
    }
    out.z = best_row;
    out.height = best_height;
    return out;
}

std::vector<uint8_t> downscale_terrain(
    const TerrainSource& source,
    int32_t map_width,
    int32_t map_height,
    int32_t width,
    int32_t height,
    std::span<const uint8_t> palette,
    bool dither,
    const PerceptualPalette* perceptual,
    oa::platform::job_pool::Pool* pool
) {
    std::vector<uint8_t> out;
    if (width <= 0 || height <= 0 || map_width <= 0 || map_height <= 0 || source.pixel == nullptr ||
        palette.size() < kPaletteEntries * kPaletteEntryBytes ||
        (perceptual != nullptr && perceptual->entries.empty()))
        return out;
    out.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    const LightnessOrder order =
        perceptual != nullptr ? lightness_order(*perceptual) : LightnessOrder{};
    // The map columns each picture column covers, the same on every row.
    std::vector<std::array<int32_t, 2>> columns(static_cast<std::size_t>(width));
    for (int32_t x = 0; x < width; ++x) {
        const int32_t x0 = static_cast<int32_t>(static_cast<int64_t>(x) * map_width / width);
        const int32_t x1 =
            std::max(x0 + 1, static_cast<int32_t>(static_cast<int64_t>(x + 1) * map_width / width));
        columns[static_cast<std::size_t>(x)] = {x0, x1};
    }
    namespace job_pool = oa::platform::job_pool;
    const uint32_t bands = job_pool::bands_of_rows(static_cast<uint32_t>(height), kTerrainBandRows);
    // Each band's map row and its columns' sums of red, green and blue.
    std::vector<uint8_t> lines(
        static_cast<std::size_t>(bands) * static_cast<std::size_t>(map_width)
    );
    std::vector<std::array<int64_t, 3>> band_sums(
        static_cast<std::size_t>(bands) * static_cast<std::size_t>(width)
    );
    const auto downscale_row = [&](int32_t y, uint8_t* line, std::array<int64_t, 3>* sums) {
        const int32_t z0 = static_cast<int32_t>(static_cast<int64_t>(y) * map_height / height);
        const int32_t z1 = std::max(
            z0 + 1, static_cast<int32_t>(static_cast<int64_t>(y + 1) * map_height / height)
        );
        std::fill(sums, sums + width, std::array<int64_t, 3>{});
        for (int32_t z = z0; z < z1; ++z) {
            if (source.row != nullptr)
                source.row(source.user, z, 0, map_width, line);
            else
                for (int32_t column = 0; column < map_width; ++column)
                    line[column] = source.pixel(source.user, column, z);
            for (int32_t x = 0; x < width; ++x) {
                const auto [x0, x1] = columns[static_cast<std::size_t>(x)];
                auto& sum = sums[x];
                for (int32_t column = x0; column < x1; ++column) {
                    const std::size_t at =
                        static_cast<std::size_t>(line[column]) * kPaletteEntryBytes;
                    sum[0] += palette[at];
                    sum[1] += palette[at + 1];
                    sum[2] += palette[at + 2];
                }
            }
        }
        // The entries found for the last mean, which a neighbour often shares.
        std::array<int32_t, 3> last_mean{-1, -1, -1};
        std::array<std::size_t, 2> last_nearest{};
        bool last_second = false;
        for (int32_t x = 0; x < width; ++x) {
            const auto [x0, x1] = columns[static_cast<std::size_t>(x)];
            const int64_t count = static_cast<int64_t>(z1 - z0) * (x1 - x0);
            const auto& sum = sums[x];
            const std::array<int32_t, 3> mean{
                static_cast<int32_t>(sum[0] / count),
                static_cast<int32_t>(sum[1] / count),
                static_cast<int32_t>(sum[2] / count),
            };
            if (mean != last_mean) {
                last_mean = mean;
                last_nearest =
                    perceptual != nullptr
                        ? nearest_two_by_lightness(
                              *perceptual, order, oklab(mean[0], mean[1], mean[2]), last_second
                          )
                        : nearest_two(palette, mean[0], mean[1], mean[2], last_second);
            }
            const bool alternate = dither && ((x + y) & 1) != 0 && last_second;
            out[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                static_cast<std::size_t>(x)] =
                static_cast<uint8_t>(last_nearest[alternate ? 1 : 0]);
        }
    };
    job_pool::run_bands(pool, bands, [&](uint32_t band) {
        const auto first = static_cast<int32_t>(band * kTerrainBandRows);
        const int32_t end = std::min(height, first + static_cast<int32_t>(kTerrainBandRows));
        uint8_t* line = lines.data() + static_cast<std::size_t>(band) * map_width;
        auto* sums = band_sums.data() + static_cast<std::size_t>(band) * width;
        for (int32_t y = first; y < end; ++y)
            downscale_row(y, line, sums);
    });
    return out;
}

bool megamap_draws_feature(const FeatureDef& def) noexcept {
    return (def.flags & OA_FEATURE_FLAG_INDESTRUCTIBLE) != 0 &&
           (def.flags & OA_FEATURE_FLAG_RECLAIMABLE) == 0;
}

uint8_t feature_mark_color(const FeatureDef& def) noexcept {
    if (def.metal > 0.0F)
        return feature_mark_metal;
    constexpr std::string_view spire = "Spire";
    const std::string_view description(
        def.description, ::strnlen(def.description, sizeof def.description)
    );
    const bool is_spire =
        description.size() == spire.size() &&
        std::equal(description.begin(), description.end(), spire.begin(), [](char a, char b) {
            return std::tolower(static_cast<unsigned char>(a)) ==
                   std::tolower(static_cast<unsigned char>(b));
        });
    return is_spire ? feature_mark_spire : feature_mark_other;
}

ShrunkPicture shrink_picture(
    std::span<const uint8_t> pixels,
    int32_t width,
    int32_t height,
    uint8_t transparent,
    std::span<const uint8_t> palette,
    int32_t longest
) {
    ShrunkPicture out;
    if (width <= 0 || height <= 0 || longest < 1 ||
        pixels.size() < static_cast<std::size_t>(width) * static_cast<std::size_t>(height) ||
        palette.size() < kPaletteEntries * kPaletteEntryBytes)
        return out;
    // The longer side becomes `longest`, the other in proportion, in single
    // precision rounded to the nearest pixel.
    const auto larger = static_cast<float>(std::max(width, height));
    const auto side = [&](int32_t source) {
        return std::max<int32_t>(
            1,
            static_cast<int32_t>(
                static_cast<float>(source) * static_cast<float>(longest) / larger + 0.5F
            )
        );
    };
    out.width = side(width);
    out.height = side(height);
    out.rgba.assign(
        static_cast<std::size_t>(out.width) * static_cast<std::size_t>(out.height) * 4U, 0
    );
    for (int32_t y = 0; y < out.height; ++y) {
        const int32_t y0 = y * height / out.height;
        const int32_t y1 = std::min(height, std::max(y0 + 1, (y + 1) * height / out.height));
        for (int32_t x = 0; x < out.width; ++x) {
            const int32_t x0 = x * width / out.width;
            const int32_t x1 = std::min(width, std::max(x0 + 1, (x + 1) * width / out.width));
            int32_t r = 0, g = 0, b = 0, opaque = 0, area = 0;
            for (int32_t row = y0; row < y1; ++row)
                for (int32_t column = x0; column < x1; ++column) {
                    ++area;
                    const uint8_t index = pixels
                        [static_cast<std::size_t>(row) * static_cast<std::size_t>(width) +
                         static_cast<std::size_t>(column)];
                    if (index == transparent)
                        continue;
                    const auto at = static_cast<std::size_t>(index) * kPaletteEntryBytes;
                    r += palette[at];
                    g += palette[at + 1];
                    b += palette[at + 2];
                    ++opaque;
                }
            if (opaque == 0)
                continue;
            auto* pixel = &out.rgba
                               [(static_cast<std::size_t>(y) * static_cast<std::size_t>(out.width) +
                                 static_cast<std::size_t>(x)) *
                                4U];
            pixel[0] = static_cast<uint8_t>(r / opaque);
            pixel[1] = static_cast<uint8_t>(g / opaque);
            pixel[2] = static_cast<uint8_t>(b / opaque);
            pixel[3] = static_cast<uint8_t>((opaque * 255 + area / 2) / area);
        }
    }
    return out;
}

void blend_picture(
    std::span<uint8_t> canvas,
    int32_t canvas_width,
    int32_t canvas_height,
    const ShrunkPicture& picture,
    int32_t left,
    int32_t top,
    std::span<const uint8_t> palette
) {
    if (canvas_width <= 0 || canvas_height <= 0 ||
        canvas.size() <
            static_cast<std::size_t>(canvas_width) * static_cast<std::size_t>(canvas_height) ||
        palette.size() < kPaletteEntries * kPaletteEntryBytes ||
        picture.rgba.size() <
            static_cast<std::size_t>(picture.width) * static_cast<std::size_t>(picture.height) * 4U)
        return;
    constexpr int32_t opaque = 255;
    for (int32_t y = 0; y < picture.height; ++y) {
        const int32_t row = top + y;
        if (row < 0 || row >= canvas_height)
            continue;
        for (int32_t x = 0; x < picture.width; ++x) {
            const int32_t column = left + x;
            if (column < 0 || column >= canvas_width)
                continue;
            const auto* pixel =
                &picture.rgba
                     [(static_cast<std::size_t>(y) * static_cast<std::size_t>(picture.width) +
                       static_cast<std::size_t>(x)) *
                      4U];
            const int32_t alpha = pixel[3];
            if (alpha == 0)
                continue;
            auto& under = canvas
                [static_cast<std::size_t>(row) * static_cast<std::size_t>(canvas_width) +
                 static_cast<std::size_t>(column)];
            int32_t r = pixel[0], g = pixel[1], b = pixel[2];
            if (alpha < opaque) {
                const auto at = static_cast<std::size_t>(under) * kPaletteEntryBytes;
                r = (r * alpha + palette[at] * (opaque - alpha)) / opaque;
                g = (g * alpha + palette[at + 1] * (opaque - alpha)) / opaque;
                b = (b * alpha + palette[at + 2] * (opaque - alpha)) / opaque;
            }
            under = nearest_palette_entry(palette, r, g, b);
        }
    }
}

FeatureSpot megamap_feature_spot(
    const MegamapLayout& layout,
    int32_t cell_x,
    int32_t cell_z,
    int32_t footprint_x,
    int32_t footprint_z,
    int32_t ground_height,
    int32_t frame_longest
) noexcept {
    FeatureSpot spot{};
    if (layout.map_width <= 0 || layout.map_height <= 0)
        return spot;
    constexpr int32_t cell_pixels = 16;
    constexpr int32_t frame_without_size = 32;
    constexpr int32_t least_side = 2;
    const auto width = static_cast<float>(layout.width);
    const auto map_width = static_cast<float>(layout.map_width);
    const int32_t centre_x = cell_x * cell_pixels + std::max(1, footprint_x) * cell_pixels / 2;
    const int32_t centre_z =
        cell_z * cell_pixels + std::max(1, footprint_z) * cell_pixels / 2 - ground_height / 2;
    spot.x = static_cast<int32_t>(static_cast<float>(centre_x) * width / map_width);
    spot.y = static_cast<int32_t>(
        static_cast<float>(centre_z) * static_cast<float>(layout.height) /
        static_cast<float>(layout.map_height)
    );
    const int32_t frame = frame_longest < 1 ? frame_without_size : frame_longest;
    spot.longest = std::max(
        least_side, static_cast<int32_t>(width / map_width * static_cast<float>(frame) + 0.5F)
    );
    return spot;
}

int32_t feature_picture_top(
    int32_t spot_y, int32_t origin_y, int32_t frame_height, int32_t shrunk_height
) noexcept {
    if (frame_height == 0)
        return spot_y - shrunk_height;
    return spot_y - static_cast<int32_t>(
                        static_cast<float>(origin_y) * static_cast<float>(shrunk_height) /
                            static_cast<float>(frame_height) +
                        0.5F
                    );
}

IconConfig parse_icon_config(std::string_view text, uint32_t category_limit) {
    IconConfig config{};
    std::string section;
    while (!text.empty()) {
        const auto end = text.find('\n');
        std::string_view line = text.substr(0, end);
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
        line = trim(line);
        if (line.empty() || line.front() == ';')
            continue;
        if (line.front() == '[') {
            const auto close = line.find(']');
            section = lower(
                line.substr(1, close == std::string_view::npos ? line.size() - 1 : close - 1)
            );
            continue;
        }
        const auto equals = line.find('=');
        if (equals == std::string_view::npos)
            continue;
        const std::string key = lower(trim(line.substr(0, equals)));
        const std::string_view value = value_of(line.substr(equals + 1));
        if (section == "option") {
            auto& options = config.options;
            if (key == "fillcolor")
                options.fill_color = read_index(value, options.fill_color);
            else if (key == "transparentcolor")
                options.transparent_color = read_index(value, options.transparent_color);
            else if (key == "selectedcolor")
                options.selected_color = read_index(value, options.selected_color);
            else if (key == "hovercolor")
                options.hover_color = read_index(value, options.hover_color);
            else if (key == "usecirclehover")
                options.circle_hover = read_switch(value);
            else if (key == "usedefaulticon")
                options.default_icons = read_switch(value);
        } else if (section == "icon") {
            if (key == "unknow")
                config.unknown_file = std::string(value);
            else if (key == "nothing")
                config.nothing_file = std::string(value);
            else if (key == "nukeicon")
                config.nuke_file = std::string(value);
            else if (config.lines.size() < category_limit)
                config.lines.push_back({key, std::string(value)});
        }
    }
    return config;
}

const data::defs::CategoryMask*
icon_category_mask(const data::defs::CategoryRegistry& registry, const IconLine& line) noexcept {
    return data::defs::category_registry_find(&registry, line.category.c_str());
}

IconChoice choose_icon(
    bool visible,
    uint16_t type_id,
    std::span<const data::defs::CategoryMask* const> categories,
    std::size_t& line
) noexcept {
    if (!visible)
        return IconChoice::nothing;
    for (std::size_t index = 0; index < categories.size(); ++index)
        if (categories[index] != nullptr &&
            data::defs::category_mask_contains(categories[index], type_id)) {
            line = index;
            return IconChoice::category;
        }
    return IconChoice::unknown;
}

std::optional<uint8_t> icon_pixel(
    const IconOptions& options, uint8_t pixel, uint8_t dot_color, bool selected, bool hovered
) noexcept {
    if (pixel == options.transparent_color)
        return std::nullopt;
    if (pixel == options.fill_color)
        return dot_color;
    if (pixel == options.selected_color && !selected) {
        if (hovered && !options.circle_hover)
            return options.hover_color;
        return std::nullopt;
    }
    return pixel;
}

uint32_t megamap_rings(
    const World& world,
    const Unit& unit,
    const UnitDef& def,
    const std::array<int32_t, 5>& minimums,
    std::array<MegamapRing, kMegamapRingLimit>& out
) noexcept {
    const auto& colors = world.game.ui_colors;
    uint32_t count = 0;
    const auto add = [&](int32_t radius, int32_t minimum, std::size_t color) {
        if (radius > 0 && radius >= minimum)
            out[count++] = {radius, colors[color], false};
    };
    add(def.radar_distance, minimums[0], kSensorRingColor);
    add(def.sonar_distance, minimums[1], kSensorRingColor);
    add(def.radar_distance_jam, minimums[2], kJammerRingColor);
    add(def.sonar_distance_jam, minimums[3], kJammerRingColor);
    if ((def.flags & OA_UNIT_DEF_FLAG_ANTI_WEAPONS) == 0)
        return count;
    for (const UnitWeapon& slot : unit.weapons) {
        const WeaponDef* weapon = world_weapon_def(&world, slot.def);
        if (weapon == nullptr || (weapon->flags & OA_WEAPON_FLAG_INTERCEPTOR) == 0)
            continue;
        const int32_t radius =
            weapon->coverage -
            ((weapon->flags & OA_WEAPON_FLAG_STOCKPILE) != 0 ? kInterceptorRingInset : 0);
        if (radius > 0 && radius > minimums[4])
            out[count++] = {radius, colors[kInterceptorRingColor], slot.stockpile != 0};
    }
    return count;
}

int32_t megamap_weapon_reach(const WeaponDef& weapon, oa_fixed gravity) noexcept {
    int32_t reach = weapon.range;
    if ((weapon.flags & OA_WEAPON_FLAG_BALLISTIC) == 0 || weapon.weapon_velocity <= 0 ||
        gravity <= 0)
        return reach;
    // The map's gravity in map pixels a second each second, rounded, as the
    // map file gives it; the velocity is 16.16 map pixels a tick.
    const int64_t map_gravity =
        (static_cast<int64_t>(gravity) * kTicksSquared + kFixedOne / 2) / kFixedOne;
    if (map_gravity <= 0)
        return reach;
    const int64_t velocity = weapon.weapon_velocity;
    const int64_t flat =
        velocity * velocity * kTicksSquared / (kFixedOne * kFixedOne * map_gravity);
    if (flat < reach)
        reach = static_cast<int32_t>(flat);
    return reach;
}

uint32_t megamap_weapon_rings(
    const World& world, const Unit& unit, std::array<MegamapWeaponRing, 3>& out
) noexcept {
    uint32_t count = 0;
    for (std::size_t index = 3; index-- > 0;) {
        const UnitWeapon& slot = unit.weapons[index];
        const WeaponDef* weapon = world_weapon_def(&world, slot.def);
        if ((slot.flags & OA_UNIT_WEAPON_ENABLED) == 0 || weapon == nullptr || weapon->range == 0)
            continue;
        const uint8_t color =
            index == 0 ? world.game.ui_colors[kFirstWeaponRingColor] : kOtherWeaponRingColor;
        out[count++] = {megamap_weapon_reach(*weapon, world.game.gravity), color};
    }
    return count;
}

void draw_megamap_ring(
    oa::Surface& picture,
    int32_t x,
    int32_t y,
    int32_t radius,
    uint8_t color,
    bool dotted,
    int32_t phase
) noexcept {
    if (radius <= 0)
        return;
    if (dotted)
        oa::present::draw_dashed_range_ring(
            &picture, x, y, radius, color, kDottedRingChords, phase
        );
    else
        oa::present::draw_range_ring(&picture, x, y, radius, color);
}

bool megamap_icon_shown(const Unit& unit, bool under_attack_flash, int32_t phase) noexcept {
    return !under_attack_flash || unit.damage_countdown == 0 || (phase & 1) != 0;
}

OpaqueBounds opaque_bounds(
    std::span<const uint8_t> pixels, int32_t width, int32_t height, uint8_t transparent
) noexcept {
    OpaqueBounds bounds{width, height, -1, -1, false};
    if (width <= 0 || height <= 0 ||
        pixels.size() < static_cast<std::size_t>(width) * static_cast<std::size_t>(height))
        return {};
    for (int32_t y = 0; y < height; ++y)
        for (int32_t x = 0; x < width; ++x) {
            if (pixels[static_cast<std::size_t>(y * width + x)] == transparent)
                continue;
            bounds.left = std::min(bounds.left, x);
            bounds.right = std::max(bounds.right, x);
            bounds.top = std::min(bounds.top, y);
            bounds.bottom = std::max(bounds.bottom, y);
            bounds.any = true;
        }
    return bounds.any ? bounds : OpaqueBounds{};
}

ShotMark megamap_shot_mark(const WeaponDef& weapon, bool hidden) noexcept {
    if (hidden)
        return ShotMark::none;
    constexpr uint32_t missile = OA_WEAPON_FLAG_CRUISE | OA_WEAPON_FLAG_TARGETABLE;
    if ((weapon.flags & missile) == missile || (weapon.flags & OA_WEAPON_FLAG_INTERCEPTOR) != 0)
        return ShotMark::icon;
    return ShotMark::dot;
}

void megamap_path_dots(
    const MegamapLayout& layout,
    int32_t from_x,
    int32_t from_z,
    int32_t to_x,
    int32_t to_z,
    int32_t age,
    uint16_t frames,
    uint16_t rate,
    std::vector<PathDot>& out
) {
    if (layout.width <= 0 || layout.height <= 0 || layout.map_width <= 0 || layout.map_height <= 0)
        return;
    const int32_t right = layout.map_width;
    const int32_t bottom = layout.map_height;
    from_x = std::clamp(from_x, 0, right);
    to_x = std::clamp(to_x, 0, right);
    from_z = std::clamp(from_z, 0, bottom);
    to_z = std::clamp(to_z, 0, bottom);
    const double across = static_cast<double>(to_x) - static_cast<double>(from_x);
    const double down = static_cast<double>(to_z) - static_cast<double>(from_z);
    const double length = std::sqrt(across * across + down * down);
    // The spacing is the megamap's 20 pixels across and down, in map pixels,
    // measured along the diagonal.
    const auto spacing_x = static_cast<int32_t>(
        static_cast<float>(kPathDotSpacing) /
        (static_cast<float>(layout.width) / static_cast<float>(layout.map_width))
    );
    const auto spacing_z = static_cast<int32_t>(
        static_cast<float>(kPathDotSpacing) /
        (static_cast<float>(layout.height) / static_cast<float>(layout.map_height))
    );
    const double spacing = std::sqrt(
        static_cast<double>(spacing_x) * spacing_x + static_cast<double>(spacing_z) * spacing_z
    );
    if (!(spacing < length))
        return;
    age = std::max(0, age);
    const uint16_t count = std::max<uint16_t>(1, frames);
    auto frame = static_cast<uint16_t>((age / std::max<uint16_t>(1, rate)) % count);
    double along = spacing * static_cast<double>(age % kPathDotSpacing) / kPathDotSpacing;
    while (along < length) {
        const double share = along / length;
        const auto at = megamap_point(
            layout,
            from_x + static_cast<int32_t>(across * share),
            from_z + static_cast<int32_t>(down * share)
        );
        out.push_back({at[0] - layout.left, at[1] - layout.top, frame});
        along += spacing;
        frame = static_cast<uint16_t>((frame + 1) % count);
    }
}

FootprintBox megamap_footprint(
    const MegamapLayout& layout,
    int32_t x,
    int32_t height,
    int32_t z,
    int32_t footprint_x,
    int32_t footprint_z,
    int32_t facing
) noexcept {
    if ((facing & 1) != 0)
        std::swap(footprint_x, footprint_z);
    const auto centre = megamap_lifted_point(layout, x, height, z);
    const auto size = megamap_point(
        layout, footprint_x * kFootprintCellPixels, footprint_z * kFootprintCellPixels
    );
    const int32_t across = std::max(1, size[0] - layout.left);
    const int32_t down = std::max(1, size[1] - layout.top);
    FootprintBox box{};
    box.left = std::max(0, centre[0] - layout.left - across / 2);
    box.top = std::max(0, centre[1] - layout.top - down / 2);
    box.right = box.left + across;
    box.bottom = box.top + down;
    if (box.right > layout.width) {
        box.right = layout.width;
        box.left = box.right - across;
    }
    if (box.bottom > layout.height) {
        box.bottom = layout.height;
        box.top = box.bottom - down;
    }
    return box;
}

} // namespace oa::ui::hud
