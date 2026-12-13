// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Palette tables that recolour Kingdoms pictures.

#include "oa/formats/palette_sets.hpp"

#include "oa/base/game_math.hpp"

#include <utility>

namespace oa::formats::palette_sets {
namespace {

using base::bytes::DecodeCode;
using base::bytes::DecodeError;
using base::bytes::Decoded;
using base::game_math::truncate_low32;
using base::game_math::truncate_to_int64;

constexpr std::size_t picture_header_bytes = 128;
constexpr std::size_t colour_map_bytes = color_count * 3;
constexpr uint8_t picture_marker = 0x0A;
constexpr uint8_t picture_version = 5;
constexpr int32_t brightness_window = 40;
constexpr int32_t no_colour = 1000000000;
constexpr double shade_row_step = 0.06875;
constexpr double light_row_step = 0x1.1111111111111p-5;
constexpr double light_base_scale = 1.0;
constexpr uint16_t shade_channel_limit = 255;
constexpr int32_t light_channel_limit = 255;
constexpr int32_t blue_red_lift = 15;
constexpr int32_t blue_green_lift = 47;
constexpr int32_t blue_blue_lift = 47;

Decoded<TableSet> rejected(DecodeCode code, uint64_t offset, const char* message) {
    return DecodeError{code, offset, message};
}

bool accepted_file(std::span<const uint8_t> bytes, std::size_t expected) noexcept {
    return bytes.empty() || bytes.size() == expected;
}

std::vector<uint8_t> copied(std::span<const uint8_t> bytes) {
    return std::vector<uint8_t>(bytes.begin(), bytes.end());
}

void sort_by_brightness(const uint8_t* palette, int32_t* brightness, uint8_t* order) noexcept {
    for (int32_t index = 0; index < static_cast<int32_t>(color_count); ++index) {
        const uint8_t* colour = palette + static_cast<std::ptrdiff_t>(index) * 4;
        brightness[index] = static_cast<int32_t>(colour[0]) + colour[1] + colour[2];
        order[index] = static_cast<uint8_t>(index);
    }
    for (int32_t start = 0; start < static_cast<int32_t>(color_count); ++start) {
        for (int32_t index = start + 1; index < static_cast<int32_t>(color_count); ++index) {
            if (brightness[index] < brightness[start]) {
                std::swap(brightness[start], brightness[index]);
                std::swap(order[start], order[index]);
            }
        }
    }
}

uint8_t nearest_colour(
    const uint8_t* palette,
    const int32_t* brightness,
    const uint8_t* order,
    uint8_t red,
    uint8_t green,
    uint8_t blue
) noexcept {
    const int32_t target = static_cast<int32_t>(red) + green + blue;
    int32_t best = no_colour;
    uint8_t best_position = 0;
    int32_t position = 0;
    for (; position < static_cast<int32_t>(color_count); ++position) {
        if (brightness[position] < target - brightness_window)
            continue;
        if (brightness[position] > target + brightness_window)
            break;
        const uint8_t index = order[position];
        const uint8_t* colour = palette + static_cast<std::ptrdiff_t>(index) * 4;
        const int32_t red_distance = static_cast<int32_t>(colour[0]) - red;
        const int32_t green_distance = static_cast<int32_t>(colour[1]) - green;
        const int32_t blue_distance = static_cast<int32_t>(colour[2]) - blue;
        const int32_t distance = red_distance * red_distance + green_distance * green_distance +
                                 blue_distance * blue_distance;
        if (distance < best) {
            best = distance;
            best_position = static_cast<uint8_t>(position);
        }
    }
    if (best == no_colour)
        best_position = static_cast<uint8_t>(position);
    return order[best_position];
}

uint8_t shade_channel(uint8_t channel, double scale) noexcept {
    const auto value =
        static_cast<uint16_t>(truncate_to_int64(static_cast<double>(channel) * scale));
    return value <= shade_channel_limit ? static_cast<uint8_t>(value) : static_cast<uint8_t>(255);
}

uint8_t light_channel(uint8_t channel, double scale) noexcept {
    const int32_t value = truncate_low32(static_cast<double>(channel) * scale);
    return value > light_channel_limit ? static_cast<uint8_t>(255) : static_cast<uint8_t>(value);
}

uint8_t average_channel(uint8_t left, uint8_t right) noexcept {
    return static_cast<uint8_t>((static_cast<int32_t>(left) + right) / 2);
}

void fill_alpha(
    const uint8_t* palette, const int32_t* brightness, const uint8_t* order, uint8_t* table
) noexcept {
    for (int32_t first = 0; first < static_cast<int32_t>(color_count); ++first) {
        const uint8_t* left = palette + static_cast<std::ptrdiff_t>(first) * 4;
        uint8_t* row = table + static_cast<std::ptrdiff_t>(first) * color_count;
        for (int32_t second = 0; second < static_cast<int32_t>(color_count); ++second) {
            if (first == second) {
                row[second] = static_cast<uint8_t>(first);
                continue;
            }
            const uint8_t* right = palette + static_cast<std::ptrdiff_t>(second) * 4;
            row[second] = nearest_colour(
                palette,
                brightness,
                order,
                average_channel(left[0], right[0]),
                average_channel(left[1], right[1]),
                average_channel(left[2], right[2])
            );
        }
    }
}

void fill_shade(
    const uint8_t* palette, const int32_t* brightness, const uint8_t* order, uint8_t* table
) noexcept {
    double scale = 0.0;
    for (std::size_t row = 0; row < ramp_rows; ++row) {
        uint8_t* out = table + row * color_count;
        for (int32_t index = 0; index < static_cast<int32_t>(color_count); ++index) {
            const uint8_t* colour = palette + static_cast<std::ptrdiff_t>(index) * 4;
            out[index] = nearest_colour(
                palette,
                brightness,
                order,
                shade_channel(colour[0], scale),
                shade_channel(colour[1], scale),
                shade_channel(colour[2], scale)
            );
        }
        scale += shade_row_step;
    }
}

void fill_light(
    const uint8_t* palette, const int32_t* brightness, const uint8_t* order, uint8_t* table
) noexcept {
    for (int32_t row = 0; row < static_cast<int32_t>(ramp_rows); ++row) {
        const double step = static_cast<double>(row) * light_row_step;
        const double scale = step + light_base_scale;
        uint8_t* out = table + static_cast<std::ptrdiff_t>(row) * color_count;
        for (int32_t index = 0; index < static_cast<int32_t>(color_count); ++index) {
            const uint8_t* colour = palette + static_cast<std::ptrdiff_t>(index) * 4;
            out[index] = nearest_colour(
                palette,
                brightness,
                order,
                light_channel(colour[0], scale),
                light_channel(colour[1], scale),
                light_channel(colour[2], scale)
            );
        }
    }
}

void fill_gray(
    const uint8_t* palette, const int32_t* brightness, const uint8_t* order, uint8_t* table
) noexcept {
    for (int32_t index = 0; index < static_cast<int32_t>(color_count); ++index) {
        const uint8_t* colour = palette + static_cast<std::ptrdiff_t>(index) * 4;
        const auto gray =
            static_cast<uint8_t>((static_cast<int32_t>(colour[0]) + colour[1] + colour[2]) / 3);
        table[index] = nearest_colour(palette, brightness, order, gray, gray, gray);
    }
}

void fill_blue(
    const uint8_t* palette, const int32_t* brightness, const uint8_t* order, uint8_t* table
) noexcept {
    for (int32_t index = 0; index < static_cast<int32_t>(color_count); ++index) {
        const uint8_t* colour = palette + static_cast<std::ptrdiff_t>(index) * 4;
        const auto red = static_cast<uint8_t>((colour[0] + blue_red_lift) / 2);
        const auto green = static_cast<uint8_t>((colour[1] + blue_green_lift) / 2);
        const auto blue = static_cast<uint8_t>((colour[2] + blue_blue_lift) / 2);
        table[index] = nearest_colour(palette, brightness, order, red, green, blue);
    }
}

} // namespace

Decoded<TableSet> load_tables(const TableFiles& files) {
    if (!accepted_file(files.alpha, alpha_bytes))
        return rejected(DecodeCode::malformed, files.alpha.size(), "blend table is the wrong size");
    if (!accepted_file(files.shade, shade_bytes))
        return rejected(
            DecodeCode::malformed, files.shade.size(), "darkening ramp is the wrong size"
        );
    if (!accepted_file(files.light, light_bytes))
        return rejected(
            DecodeCode::malformed, files.light.size(), "brightening ramp is the wrong size"
        );
    if (!accepted_file(files.gray, gray_bytes))
        return rejected(DecodeCode::malformed, files.gray.size(), "gray table is the wrong size");
    if (!accepted_file(files.blue, blue_bytes))
        return rejected(
            DecodeCode::malformed, files.blue.size(), "underwater table is the wrong size"
        );

    TableSet tables;
    if (!files.alpha.empty())
        tables.alpha = copied(files.alpha);
    if (!files.shade.empty())
        tables.shade = copied(files.shade);
    if (!files.light.empty())
        tables.light = copied(files.light);
    if (!files.gray.empty())
        tables.gray = copied(files.gray);
    if (!files.blue.empty())
        tables.blue = copied(files.blue);
    return tables;
}

Decoded<Palette> palette_from_picture(std::span<const uint8_t> picture) {
    if (picture.size() < picture_header_bytes) {
        return DecodeError{
            DecodeCode::truncated, picture.size(), "picture header is shorter than 128 bytes"
        };
    }
    if (picture[0] != picture_marker)
        return DecodeError{DecodeCode::bad_signature, 0, "picture does not start with its marker"};
    if (picture[1] != picture_version) {
        return DecodeError{DecodeCode::unsupported_version, 1, "picture version is not 5"};
    }
    if (picture.size() < colour_map_bytes) {
        return DecodeError{DecodeCode::truncated, picture.size(), "picture has no 256-colour map"};
    }

    const uint8_t* map = picture.data() + picture.size() - colour_map_bytes;
    Palette palette{};
    for (std::size_t index = 0; index < color_count; ++index) {
        palette[index * 4] = map[index * 3];
        palette[index * 4 + 1] = map[index * 3 + 1];
        palette[index * 4 + 2] = map[index * 3 + 2];
    }
    return palette;
}

Decoded<TableSet> build_tables(std::span<const uint8_t> palette) {
    if (palette.size() != palette_bytes) {
        return rejected(DecodeCode::malformed, palette.size(), "palette is not 256 colours");
    }

    int32_t brightness[color_count];
    uint8_t order[color_count];
    sort_by_brightness(palette.data(), brightness, order);

    TableSet tables;
    tables.alpha.resize(alpha_bytes);
    tables.shade.resize(shade_bytes);
    tables.light.resize(light_bytes);
    tables.gray.resize(gray_bytes);
    tables.blue.resize(blue_bytes);
    fill_alpha(palette.data(), brightness, order, tables.alpha.data());
    fill_shade(palette.data(), brightness, order, tables.shade.data());
    fill_light(palette.data(), brightness, order, tables.light.data());
    fill_gray(palette.data(), brightness, order, tables.gray.data());
    fill_blue(palette.data(), brightness, order, tables.blue.data());
    return tables;
}

} // namespace oa::formats::palette_sets
