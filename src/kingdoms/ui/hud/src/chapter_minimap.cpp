// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A chapter's small map lies in memory that the loading of the ground's JPEG
// pictures used last. Palette index zero of the map's picture leaves the
// destination intact, so that memory shows as specks. In all but one of the
// chapters where it shows it is the file of the last picture, or the tables of the
// reader.
//
// The tables are those of the standard at quality 75, which all but three of the
// game's 3261 ground pictures carry. No chapter whose small map leaves samples
// out uses one of the three.
//
// Six chapters leave samples out. The 33rd of the Book of Darien and the 13th and
// 16th of The Iron Plague show the file on every sample. The 15th of The Iron
// Plague and the 32nd of the Book of Darien show the tables, but for three samples
// of the latter. The 41st of the Book of Darien shows neither, and its five
// samples stay as the tables have them.

#include "oa/base/bytes.hpp"
#include "oa/kingdoms/ui/hud/radar_setup.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::ui::hud {

namespace {

using oa::base::bytes::store_le16;
using oa::base::bytes::store_le32;

// Where the reader's tables begin, in its 32-bit layout.
constexpr std::size_t limit_start = 276;
constexpr std::size_t error_start = 1860;
constexpr std::size_t colour_start = 3956;
constexpr std::size_t scaled_start = 8180, scaled_stride = 512;
constexpr std::size_t steps_start = 10276, steps_stride = 136;
constexpr std::size_t codes_start = 10684, codes_bytes = 1424;
constexpr std::size_t workspace_bytes = codes_start + 3 * codes_bytes;
constexpr std::size_t colour_end = colour_start + 4 * 1024;
using Workspace = std::array<uint8_t, workspace_bytes>;

/// A picture's quantisation steps, row by row.
using Steps = std::array<uint16_t, 64>;

constexpr Steps brightness_steps{
    8,  6,  5,  8,  12, 20, 26, 31, 6,  6,  7,  10, 13, 29, 30, 28, 7,  7,  8,  12, 20, 29,
    35, 28, 7,  9,  11, 15, 26, 44, 40, 31, 9,  11, 19, 28, 34, 55, 52, 39, 12, 18, 28, 32,
    41, 52, 57, 46, 25, 32, 39, 44, 52, 61, 60, 51, 36, 46, 48, 49, 56, 50, 52, 50,
};

constexpr Steps colour_steps = [] {
    Steps steps{9,  9,  12, 24, 50, 50, 50, 50, 9,  11, 13, 33, 50,
                50, 50, 50, 12, 13, 28, 50, 50, 50, 50, 50, 24, 33};
    std::fill(steps.begin() + 26, steps.end(), uint16_t{50});
    return steps;
}();

/// One table of Huffman codes.
struct Codes {
    /// How many codes there are of each length from 1 to 16 bits.
    std::array<uint8_t, 16> counts{};
    /// The symbols of the codes of up to 8 bits, the shortest first.
    std::array<uint8_t, 18> symbols{};
};

constexpr Codes brightness_averages{
    {0, 1, 5, 1, 1, 1, 1, 1, 1}, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}
};
constexpr Codes brightness_details{
    {0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 125},
    {1, 2, 3, 0, 4, 17, 5, 18, 33, 49, 65, 6, 19, 81, 97, 7, 34, 113}
};
constexpr Codes colour_averages{{0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1}, {0, 1, 2, 3, 4, 5, 6, 7, 8}};

/// The samples from -256 to 639 held to a byte, then those of -256 to 127 again:
/// the reader wraps its index.
void write_limits(uint8_t* out) {
    for (int32_t i = 0; i < 256; ++i)
        out[256 + i] = static_cast<uint8_t>(i);
    std::fill_n(out + 512, 384, uint8_t{255});
    for (int32_t i = 0; i < 128; ++i)
        out[1280 + i] = static_cast<uint8_t>(i);
}

/// The dither's errors: whole up to 16, halved up to 48, and 32 beyond.
void write_errors(uint8_t* out) {
    constexpr int32_t largest = 255, whole = 16, halved = 48;
    for (int32_t error = 0; error <= largest; ++error) {
        const int32_t held = std::min(error, halved);
        const int32_t kept = held < whole ? held : whole + (held - whole) / 2;
        store_le32(out + 4 * (largest + error), static_cast<uint32_t>(kept));
        store_le32(out + 4 * (largest - error), static_cast<uint32_t>(-kept));
    }
}

/// What each of 256 colour differences adds to red, blue and green.
void write_colours(uint8_t* out) {
    constexpr int32_t samples = 256, centre = samples / 2;
    constexpr int shift = 16;
    constexpr int32_t half = 1 << (shift - 1);
    constexpr int32_t red_cr = 91881, blue_cb = 116130, green_cr = -46802, green_cb = -22554;
    constexpr std::size_t stride = samples * sizeof(uint32_t);
    for (int32_t value = -centre; value < centre; ++value, out += sizeof(uint32_t)) {
        store_le32(out, static_cast<uint32_t>((red_cr * value + half) >> shift));
        store_le32(out + stride, static_cast<uint32_t>((blue_cb * value + half) >> shift));
        store_le32(out + 2 * stride, static_cast<uint32_t>(green_cr * value));
        store_le32(out + 3 * stride, static_cast<uint32_t>(green_cb * value + half));
    }
}

/// The quantisation steps, and the same steps with the fast transform's scale in them.
void write_steps(const Steps& steps, uint8_t* scaled, uint8_t* saved) {
    // cos(k * pi / 16) * sqrt(2) with 14 fractional bits, 1 for the first.
    constexpr std::array<int32_t, 8> scale{16384, 22725, 21407, 19266, 16384, 12873, 8867, 4520};
    for (std::size_t i = 0; i < steps.size(); ++i) {
        const int32_t both = (scale[i / 8] * scale[i % 8] + (1 << 13)) >> 14;
        store_le32(scaled + 4 * i, static_cast<uint32_t>((steps[i] * both + (1 << 11)) >> 12));
        store_le16(saved + 2 * i, steps[i]);
    }
}

/// One table of codes as the reader looks them up: the largest code of each
/// length, where its symbols begin, and the answer for each first byte.
void write_codes(const Codes& codes, uint8_t* out) {
    constexpr std::size_t first_symbol = 72, lengths = 144, symbols = 1168;
    int32_t code = 0, next = 0;
    for (int32_t length = 1; length <= 16; ++length, code <<= 1) {
        const int32_t count = codes.counts[static_cast<std::size_t>(length - 1)];
        if (count)
            store_le32(out + first_symbol + 4 * length, static_cast<uint32_t>(next - code));
        for (int32_t end = next + count; next < end; ++next, ++code) {
            if (length > 8)
                continue;
            const int32_t shown = 1 << (8 - length);
            for (int32_t entry = code * shown; entry < (code + 1) * shown; ++entry) {
                store_le32(out + lengths + 4 * entry, static_cast<uint32_t>(length));
                out[symbols + static_cast<std::size_t>(entry)] =
                    codes.symbols[static_cast<std::size_t>(next)];
            }
        }
        store_le32(out + 4 * length, static_cast<uint32_t>(count ? code - 1 : -1));
    }
    store_le32(out + 4 * 17, 0xfffff);
}

/// Bytes between the tables that are the top of an address in the original. The
/// first is the same on every map compared, the others on all but one. The rest
/// of the bytes there change with the map or the run, and stay clear.
struct AddressTop {
    uint16_t at{};
    uint8_t value{};
};

constexpr std::array<AddressTop, 3> address_tops{{{9803, 3}, {10267, 9}, {10271, 9}}};

/// The map's record stands before its samples, over the start of the file.
constexpr std::size_t record_bytes = 24;
/// A longer file is not reused for the map. The longest one seen beneath a
/// chapter has 26864 bytes, and the shortest one passed over has 40177.
constexpr std::size_t longest_file = 32768;

} // namespace

void prime_chapter_minimap(
    std::span<uint8_t> pixels, std::span<const uint8_t> last_picture
) noexcept {
    if (last_picture.size() > record_bytes && last_picture.size() <= longest_file) {
        const auto file = last_picture.subspan(record_bytes);
        std::copy_n(file.begin(), std::min(file.size(), pixels.size()), pixels.begin());
        return;
    }
    if (pixels.size() < colour_end)
        return;
    Workspace work{};
    write_limits(work.data() + limit_start);
    write_errors(work.data() + error_start);
    write_colours(work.data() + colour_start);
    // Brightness, then the two colour differences, which share their tables.
    for (std::size_t i = 0; i < 3; ++i)
        write_steps(
            i ? colour_steps : brightness_steps,
            work.data() + scaled_start + i * scaled_stride,
            work.data() + steps_start + i * steps_stride
        );
    write_codes(brightness_averages, work.data() + codes_start);
    write_codes(brightness_details, work.data() + codes_start + codes_bytes);
    write_codes(colour_averages, work.data() + codes_start + 2 * codes_bytes);
    for (const auto& top : address_tops)
        work[top.at] = top.value;
    std::copy_n(work.begin(), std::min(pixels.size(), work.size()), pixels.begin());
}

} // namespace oa::kingdoms::ui::hud
