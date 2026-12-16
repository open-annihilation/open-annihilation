// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Draws a Bink f movie. Each frame is a luma plane and two colour planes,
// packed as blue, green, red and a zero byte. The first frame copies from
// the picture it is drawing, which starts clear, so an early copy reads
// what that frame has already written.

#include "oa/formats/bink.hpp"

#include "oa/base/bytes.hpp"
#include "picture_tables.hpp"
#include "sound.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>

namespace oa::formats::bink {
namespace {

constexpr int kBlock = 0;
constexpr int kSub = 1;
constexpr int kColors = 2;
constexpr int kPattern = 3;
constexpr int kXOff = 4;
constexpr int kYOff = 5;
constexpr int kIntra = 6;
constexpr int kInter = 7;
constexpr int kRun = 8;
constexpr int kBundles = 9;

constexpr int32_t kA1 = 2896;
constexpr int32_t kA2 = 2217;
constexpr int32_t kA3 = 3784;
constexpr int32_t kA4 = -5352;

constexpr int32_t shr11(int32_t value, int32_t factor) {
    const uint32_t product = static_cast<uint32_t>(value) * static_cast<uint32_t>(factor);
    return static_cast<int32_t>(product) >> 11;
}

constexpr int32_t sum32(int32_t left, int32_t right) {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

constexpr int32_t diff32(int32_t left, int32_t right) {
    return static_cast<int32_t>(static_cast<uint32_t>(left) - static_cast<uint32_t>(right));
}

constexpr int32_t toward_zero(int32_t value) {
    const int32_t bias = value < 0 ? 32767 : 0;
    return (value + bias) >> 15;
}

constexpr int clamp8(int value) {
    if (value < 0)
        return 0;
    if (value > 255)
        return 255;
    return value;
}

struct ColorTables {
    int16_t y[256]{};
    int16_t blue[256]{};
    int16_t green_u[256]{};
    int16_t green_v[256]{};
    int16_t red[256]{};

    constexpr ColorTables() {
        // Seeds and steps of the four colour ramps. Neutral colour 128 is 0.
        int32_t red_acc = -8460928;
        int32_t blue_acc = -6694272;
        int32_t green_v_acc = 1643136;
        int32_t green_u_acc = 3409792;
        for (int index = 0; index < 256; ++index) {
            const int32_t base = green_u_acc < 2983568 ? (index - 16) : 0;
            y[index] = static_cast<int16_t>(toward_zero(base * 38154));
            green_u[index] = static_cast<int16_t>(toward_zero(green_u_acc));
            green_v[index] = static_cast<int16_t>(toward_zero(green_v_acc));
            blue[index] = static_cast<int16_t>(toward_zero(blue_acc));
            red[index] = static_cast<int16_t>(toward_zero(red_acc));
            green_u_acc -= 26639;
            blue_acc += 52299;
            red_acc += 66101;
            green_v_acc -= 12837;
        }
    }
};

constexpr ColorTables kColor{};

static_assert(kColor.y[0] == 0);
static_assert(kColor.y[16] == 0);
static_assert(kColor.y[17] == 1);
static_assert(kColor.blue[128] == 0);
static_assert(kColor.green_u[128] == 0);
static_assert(kColor.green_v[128] == 0);
static_assert(kColor.red[128] == 0);
static_assert(clamp8(kColor.y[0] + kColor.blue[0]) == 0);
static_assert(clamp8(kColor.y[0] + kColor.green_v[0] + kColor.green_u[0]) == 154);
static_assert(clamp8(kColor.y[0] + kColor.red[0]) == 0);

struct Bits {
    std::span<const uint8_t> packet;
    size_t words = 0;
    size_t index = 0;
    uint32_t cache = 0;
    int left = 0;
    int total = 0;
    bool bad = false;
    const char* why = "picture data ended early";

    explicit Bits(std::span<const uint8_t> bytes) : packet(bytes), words((bytes.size() + 4) / 4) {}

    [[nodiscard]] uint32_t word_at(size_t word) const {
        uint32_t value = 0;
        const size_t base = word * 4;
        for (int byte = 0; byte < 4; ++byte) {
            const size_t at = base + static_cast<size_t>(byte);
            if (at < packet.size())
                value |= static_cast<uint32_t>(packet[at]) << (8 * byte);
        }
        return value;
    }

    void fail(const char* reason) {
        if (!bad) {
            bad = true;
            why = reason;
        }
    }

    uint32_t get(int count) {
        if (bad || count <= 0)
            return 0;
        if (count > 31) {
            fail("picture data ended early");
            return 0;
        }
        total += count;
        const uint32_t mask = (uint32_t{1} << count) - 1U;
        if (left < count) {
            uint32_t next = 0;
            if (index >= words)
                fail("picture data ended early");
            else
                next = word_at(index++);
            const int have = left;
            const uint64_t merged = (static_cast<uint64_t>(next) << have) | cache;
            const int shift = count - have;
            cache = shift >= 32 ? 0 : next >> shift;
            left = have + 32 - count;
            return static_cast<uint32_t>(merged) & mask;
        }
        const uint32_t value = cache & mask;
        cache >>= static_cast<uint32_t>(count);
        left -= count;
        return value;
    }

    [[nodiscard]] uint32_t peek(int count) const {
        if (count <= 0)
            return 0;
        const uint32_t mask = (uint32_t{1} << count) - 1U;
        if (left >= count)
            return cache & mask;
        const uint32_t next = index < words ? word_at(index) : 0;
        const uint64_t merged = (static_cast<uint64_t>(next) << left) | cache;
        return static_cast<uint32_t>(merged) & mask;
    }

    void align() {
        const int extra = total & 31;
        if (extra != 0)
            get(32 - extra);
    }
};

struct Symbols {
    uint8_t value[16]{};
};

[[nodiscard]] Symbols identity_symbols() {
    Symbols symbols;
    for (int index = 0; index < 16; ++index)
        symbols.value[index] = static_cast<uint8_t>(index);
    return symbols;
}

void merge_lists(
    Bits& bits, const uint8_t* left, int left_n, const uint8_t* right, int right_n, uint8_t* out
) {
    int i = 0;
    int j = 0;
    int n = 0;
    while (i < left_n && j < right_n) {
        if (bits.get(1) == 0)
            out[n++] = left[i++];
        else
            out[n++] = right[j++];
    }
    while (i < left_n)
        out[n++] = left[i++];
    while (j < right_n)
        out[n++] = right[j++];
}

struct TreeChoice {
    int id = 0;
    Symbols symbols = identity_symbols();
};

[[nodiscard]] TreeChoice read_tree(Bits& bits) {
    TreeChoice choice;
    choice.id = static_cast<int>(bits.get(4));
    if (choice.id == 0)
        return choice;
    if (bits.get(1) != 0) {
        int length = static_cast<int>(bits.get(3));
        uint8_t seen[16] = {};
        for (int index = 0; index < length + 1; ++index) {
            choice.symbols.value[index] = static_cast<uint8_t>(bits.get(4));
            seen[choice.symbols.value[index]] = 1;
        }
        for (int value = 0; value < 16; ++value) {
            if (length >= 15)
                break;
            if (seen[value] == 0) {
                ++length;
                choice.symbols.value[length] = static_cast<uint8_t>(value);
            }
        }
        return choice;
    }
    const int rounds = static_cast<int>(bits.get(2));
    Symbols current = identity_symbols();
    for (int round = 0; round < rounds + 1; ++round) {
        const int size = 1 << round;
        Symbols next{};
        for (int start = 0; start < 16; start += size * 2) {
            uint8_t merged[16] = {};
            merge_lists(
                bits, current.value + start, size, current.value + start + size, size, merged
            );
            std::memcpy(next.value + start, merged, static_cast<size_t>(size * 2));
        }
        current = next;
    }
    choice.symbols = current;
    return choice;
}

[[nodiscard]] int read_huff(Bits& bits, int tree, const Symbols& symbols) {
    const int width = detail::kCodeBits[tree];
    const int entry = detail::kCodeBytes[detail::kCodeOffset[tree] + bits.peek(width)];
    bits.get(entry >> 4);
    return symbols.value[entry & 0x0F];
}

struct Bundle {
    int length_bits = 0;
    int tree = 0;
    Symbols symbols = identity_symbols();
    uint8_t* data = nullptr;
    int capacity = 0;
    int dec = 0;
    int ptr = 0;
    bool done = false;
};

[[nodiscard]] int bits_needed(int value) {
    if (value <= 0)
        return 0;
    return static_cast<int>(32 - std::countl_zero(static_cast<uint32_t>(value)));
}

[[nodiscard]] int need_bundle(Bits& bits, Bundle& bundle) {
    if (bundle.done || bundle.dec > bundle.ptr)
        return 0;
    const int count = static_cast<int>(bits.get(bundle.length_bits));
    if (count == 0) {
        bundle.done = true;
        return 0;
    }
    return count;
}

[[nodiscard]] bool room_for(Bits& bits, const Bundle& bundle, int count) {
    if (count < 0 || bundle.dec > bundle.capacity - count) {
        bits.fail("picture block list is too long");
        return false;
    }
    return true;
}

void read_types(Bits& bits, Bundle& bundle) {
    const int count = need_bundle(bits, bundle);
    if (count <= 0 || bits.bad)
        return;
    const int end = bundle.dec + count;
    if (!room_for(bits, bundle, count))
        return;
    if (bits.get(1) != 0) {
        const uint8_t value = static_cast<uint8_t>(bits.get(4));
        std::memset(bundle.data + bundle.dec, value, static_cast<size_t>(count));
        bundle.dec = end;
        return;
    }
    int last = 0;
    while (bundle.dec < end) {
        if (bits.bad)
            return;
        const int value = read_huff(bits, bundle.tree, bundle.symbols);
        if (value < 12) {
            last = value;
            bundle.data[bundle.dec++] = static_cast<uint8_t>(value);
        } else {
            static constexpr int kRuns[4] = {4, 8, 12, 32};
            const int run = kRuns[value - 12];
            if (bundle.dec + run > end) {
                bits.fail("picture block run is too long");
                return;
            }
            std::memset(bundle.data + bundle.dec, last, static_cast<size_t>(run));
            bundle.dec += run;
        }
    }
}

[[nodiscard]] int colour_byte(int high, int low) {
    int value = (high << 4) | low;
    if ((value & 0x80) != 0)
        value = 0x80 - (value & 0x7F);
    else
        value += 0x80;
    return value & 0xFF;
}

struct Plane {
    Bits* bits = nullptr;
    Bundle bundle[kBundles]{};
    TreeChoice high[16]{};
    int last_high = 0;
    int stride = 0;
    int bw = 0;
    int bh = 0;

    [[nodiscard]] int take_u8(int slot) {
        Bundle& item = bundle[slot];
        if (item.ptr >= item.dec) {
            ++item.ptr;
            return 0;
        }
        return item.data[item.ptr++];
    }

    [[nodiscard]] int take_i8(int slot) {
        const int value = take_u8(slot);
        return value >= 128 ? value - 256 : value;
    }

    [[nodiscard]] int take_i16(int slot) {
        Bundle& item = bundle[slot];
        if (item.ptr + 1 >= item.dec) {
            item.ptr += 2;
            return 0;
        }
        int value = item.data[item.ptr] | (item.data[item.ptr + 1] << 8);
        item.ptr += 2;
        if (value >= 32768)
            value -= 65536;
        return value;
    }
};

[[nodiscard]] int one_colour(Plane& plane) {
    const int tree_index = plane.last_high;
    const int high =
        read_huff(*plane.bits, plane.high[tree_index].id, plane.high[tree_index].symbols);
    plane.last_high = high;
    const Bundle& colours = plane.bundle[kColors];
    const int low = read_huff(*plane.bits, colours.tree, colours.symbols);
    return colour_byte(high, low);
}

void read_colours(Bits& bits, Plane& plane) {
    Bundle& bundle = plane.bundle[kColors];
    const int count = need_bundle(bits, bundle);
    if (count <= 0 || bits.bad)
        return;
    if (!room_for(bits, bundle, count))
        return;
    const int end = bundle.dec + count;
    if (bits.get(1) != 0) {
        const uint8_t value = static_cast<uint8_t>(one_colour(plane));
        std::memset(bundle.data + bundle.dec, value, static_cast<size_t>(count));
        bundle.dec = end;
        return;
    }
    while (bundle.dec < end) {
        if (bits.bad)
            return;
        bundle.data[bundle.dec++] = static_cast<uint8_t>(one_colour(plane));
    }
}

void read_patterns(Bits& bits, Plane& plane) {
    Bundle& bundle = plane.bundle[kPattern];
    const int count = need_bundle(bits, bundle);
    if (count <= 0 || bits.bad)
        return;
    if (!room_for(bits, bundle, count))
        return;
    const int end = bundle.dec + count;
    while (bundle.dec < end) {
        if (bits.bad)
            return;
        const int low = read_huff(bits, bundle.tree, bundle.symbols);
        const int high = read_huff(bits, bundle.tree, bundle.symbols);
        bundle.data[bundle.dec++] = static_cast<uint8_t>(low | (high << 4));
    }
}

void read_motion(Bits& bits, Bundle& bundle) {
    const int count = need_bundle(bits, bundle);
    if (count <= 0 || bits.bad)
        return;
    if (!room_for(bits, bundle, count))
        return;
    const int end = bundle.dec + count;
    if (bits.get(1) != 0) {
        int value = static_cast<int>(bits.get(4));
        if (value != 0 && bits.get(1) != 0)
            value = (-value) & 0xFF;
        std::memset(bundle.data + bundle.dec, value, static_cast<size_t>(count));
        bundle.dec = end;
        return;
    }
    while (bundle.dec < end) {
        if (bits.bad)
            return;
        int value = read_huff(bits, bundle.tree, bundle.symbols);
        if (value != 0 && bits.get(1) != 0)
            value = (-value) & 0xFF;
        bundle.data[bundle.dec++] = static_cast<uint8_t>(value);
    }
}

void read_runs(Bits& bits, Bundle& bundle) {
    const int count = need_bundle(bits, bundle);
    if (count <= 0 || bits.bad)
        return;
    if (!room_for(bits, bundle, count))
        return;
    const int end = bundle.dec + count;
    if (bits.get(1) != 0) {
        const uint8_t value = static_cast<uint8_t>(bits.get(4));
        std::memset(bundle.data + bundle.dec, value, static_cast<size_t>(count));
        bundle.dec = end;
        return;
    }
    while (bundle.dec < end) {
        if (bits.bad)
            return;
        bundle.data[bundle.dec++] =
            static_cast<uint8_t>(read_huff(bits, bundle.tree, bundle.symbols));
    }
}

[[nodiscard]] bool put_i16(Bits& bits, Bundle& bundle, int value) {
    if (value < -32768 || value > 32767) {
        bits.fail("picture coefficient is out of range");
        return false;
    }
    if (!room_for(bits, bundle, 2))
        return false;
    bundle.data[bundle.dec] = static_cast<uint8_t>(value);
    bundle.data[bundle.dec + 1] = static_cast<uint8_t>(static_cast<uint32_t>(value) >> 8);
    bundle.dec += 2;
    return true;
}

void read_dcs(Bits& bits, Bundle& bundle, bool is_signed) {
    if (bundle.done || bundle.dec > bundle.ptr)
        return;
    const int count = static_cast<int>(bits.get(bundle.length_bits));
    if (bits.bad)
        return;
    if (count == 0) {
        bundle.done = true;
        return;
    }
    const int start_bits = is_signed ? 10 : 11;
    int value = static_cast<int>(bits.get(start_bits));
    if (value != 0 && is_signed && bits.get(1) != 0)
        value = -value;
    if (!put_i16(bits, bundle, value))
        return;
    const int left = count - 1;
    int produced = 0;
    while (produced < left) {
        if (bits.bad)
            return;
        const int group = std::min(8, left - produced);
        const int size = static_cast<int>(bits.get(4));
        if (size != 0) {
            for (int step = 0; step < group; ++step) {
                int delta = static_cast<int>(bits.get(size));
                if (delta != 0 && bits.get(1) != 0)
                    delta = -delta;
                value += delta;
                if (!put_i16(bits, bundle, value))
                    return;
            }
        } else {
            for (int step = 0; step < group; ++step) {
                if (!put_i16(bits, bundle, value))
                    return;
            }
        }
        produced += group;
    }
}

void start_plane(Bits& bits, Plane& plane) {
    for (int slot = 0; slot < kBundles; ++slot) {
        if (slot == kColors) {
            for (int index = 0; index < 16; ++index)
                plane.high[index] = read_tree(bits);
            plane.last_high = 0;
        }
        if (slot != kIntra && slot != kInter) {
            const TreeChoice choice = read_tree(bits);
            plane.bundle[slot].tree = choice.id;
            plane.bundle[slot].symbols = choice.symbols;
        }
        plane.bundle[slot].dec = 0;
        plane.bundle[slot].ptr = 0;
        plane.bundle[slot].done = false;
        if (bits.bad)
            return;
    }
}

[[nodiscard]] int emit_level(Bits& bits, int coef_bits) {
    if (coef_bits == 0)
        return 1 - (static_cast<int>(bits.get(1)) << 1);
    int level = static_cast<int>(bits.get(coef_bits)) | (1 << coef_bits);
    if (bits.get(1) != 0)
        level = -level;
    return level;
}

[[nodiscard]] bool
note_coef(Bits& bits, int where, int32_t block[64], int level, int* listed, int& listed_count) {
    if (where < 0 || where >= 64) {
        bits.fail("picture transform is too long");
        return false;
    }
    block[detail::kScan[where]] = level;
    if (listed_count >= 128) {
        bits.fail("picture transform is too long");
        return false;
    }
    listed[listed_count++] = where;
    return true;
}

[[nodiscard]] int read_dct(Bits& bits, int32_t block[64], int* listed, int& listed_count) {
    int coef[128] = {};
    int mode[128] = {};
    int start = 64;
    int end = 64;
    static constexpr int kSeedCoef[6] = {4, 24, 44, 1, 2, 3};
    static constexpr int kSeedMode[6] = {0, 0, 0, 3, 3, 3};
    for (int seed = 0; seed < 6; ++seed) {
        coef[end] = kSeedCoef[seed];
        mode[end] = kSeedMode[seed];
        ++end;
    }
    listed_count = 0;
    const int widths = static_cast<int>(bits.get(4));
    for (int coef_bits = widths - 1; coef_bits >= 0; --coef_bits) {
        int pos = start;
        while (pos < end) {
            if (bits.bad)
                return 0;
            if ((mode[pos] | coef[pos]) == 0 || bits.get(1) == 0) {
                ++pos;
                continue;
            }
            int where = coef[pos];
            const int kind = mode[pos];
            if (kind == 0) {
                coef[pos] = where + 4;
                mode[pos] = 1;
            }
            if (kind == 2) {
                coef[pos] = 0;
                mode[pos] = 0;
                ++pos;
            }
            if (kind == 0 || kind == 2) {
                for (int child = 0; child < 4; ++child) {
                    if (bits.get(1) != 0) {
                        if (start <= 0) {
                            bits.fail("picture transform is too long");
                            return 0;
                        }
                        --start;
                        coef[start] = where;
                        mode[start] = 3;
                    } else if (!note_coef(
                                   bits,
                                   where,
                                   block,
                                   emit_level(bits, coef_bits),
                                   listed,
                                   listed_count
                               )) {
                        return 0;
                    }
                    ++where;
                }
                continue;
            }
            if (kind == 1) {
                mode[pos] = 2;
                for (int extra = 0; extra < 3; ++extra) {
                    where += 4;
                    if (end >= 128) {
                        bits.fail("picture transform is too long");
                        return 0;
                    }
                    coef[end] = where;
                    mode[end] = 2;
                    ++end;
                }
                continue;
            }
            if (!note_coef(bits, where, block, emit_level(bits, coef_bits), listed, listed_count))
                return 0;
            coef[pos] = 0;
            mode[pos] = 0;
            ++pos;
        }
    }
    return static_cast<int>(bits.get(4));
}

void unquant(int32_t block[64], const uint32_t* matrix, const int* listed, int listed_count) {
    block[0] = shr11(block[0], static_cast<int32_t>(matrix[0]));
    for (int index = 0; index < listed_count; ++index) {
        const int listed_at = listed[index];
        const int pos = detail::kScan[listed_at];
        block[pos] = shr11(block[pos], static_cast<int32_t>(matrix[pos]));
    }
}

void read_residue(Bits& bits, int32_t block[64], int masks) {
    int coef[128] = {};
    int mode[128] = {};
    int start = 64;
    int end = 64;
    static constexpr int kSeedCoef[4] = {4, 24, 44, 0};
    static constexpr int kSeedMode[4] = {0, 0, 0, 2};
    for (int seed = 0; seed < 4; ++seed) {
        coef[end] = kSeedCoef[seed];
        mode[end] = kSeedMode[seed];
        ++end;
    }
    int present[128] = {};
    int present_count = 0;
    int mask = 1 << static_cast<int>(bits.get(3));
    while (mask != 0) {
        if (bits.bad)
            return;
        const int have = present_count;
        for (int index = 0; index < have; ++index) {
            if (bits.get(1) == 0)
                continue;
            const int where = present[index];
            if (block[where] < 0)
                block[where] -= mask;
            else
                block[where] += mask;
            if (--masks < 0)
                return;
        }
        int pos = start;
        while (pos < end) {
            if (bits.bad)
                return;
            if ((coef[pos] | mode[pos]) == 0 || bits.get(1) == 0) {
                ++pos;
                continue;
            }
            int where = coef[pos];
            const int kind = mode[pos];
            if (kind == 0) {
                coef[pos] = where + 4;
                mode[pos] = 1;
            }
            if (kind == 2) {
                coef[pos] = 0;
                mode[pos] = 0;
                ++pos;
            }
            if (kind == 0 || kind == 2) {
                for (int child = 0; child < 4; ++child) {
                    if (bits.get(1) != 0) {
                        if (start <= 0) {
                            bits.fail("picture transform is too long");
                            return;
                        }
                        --start;
                        coef[start] = where;
                        mode[start] = 3;
                    } else {
                        if (where < 0 || where >= 64 || present_count >= 128) {
                            bits.fail("picture transform is too long");
                            return;
                        }
                        const int raster = detail::kScan[where];
                        present[present_count++] = raster;
                        const int sign = bits.get(1) != 0 ? -1 : 1;
                        block[raster] = sign * mask;
                        if (--masks < 0)
                            return;
                    }
                    ++where;
                }
                continue;
            }
            if (kind == 1) {
                mode[pos] = 2;
                for (int extra = 0; extra < 3; ++extra) {
                    where += 4;
                    if (end >= 128) {
                        bits.fail("picture transform is too long");
                        return;
                    }
                    coef[end] = where;
                    mode[end] = 2;
                    ++end;
                }
                continue;
            }
            if (where < 0 || where >= 64 || present_count >= 128) {
                bits.fail("picture transform is too long");
                return;
            }
            const int raster = detail::kScan[where];
            present[present_count++] = raster;
            const int sign = bits.get(1) != 0 ? -1 : 1;
            block[raster] = sign * mask;
            coef[pos] = 0;
            mode[pos] = 0;
            ++pos;
            if (--masks < 0)
                return;
        }
        mask >>= 1;
    }
}

void idct_lane(const int32_t* src, int step, bool munge_row, int32_t out[8]) {
    int32_t sample[8];
    for (int index = 0; index < 8; ++index)
        sample[index] = src[index * step];
    if (step != 1 && sample[1] == 0 && sample[2] == 0 && sample[3] == 0 && sample[4] == 0 &&
        sample[5] == 0 && sample[6] == 0 && sample[7] == 0) {
        for (int index = 0; index < 8; ++index)
            out[index] = sample[0];
        return;
    }
    const int32_t a0 = sum32(sample[0], sample[4]);
    const int32_t a1 = diff32(sample[0], sample[4]);
    const int32_t a2 = sum32(sample[2], sample[6]);
    const int32_t a3 = shr11(kA1, diff32(sample[2], sample[6]));
    const int32_t a4 = sum32(sample[5], sample[3]);
    const int32_t a5 = diff32(sample[5], sample[3]);
    const int32_t a6 = sum32(sample[1], sample[7]);
    const int32_t a7 = diff32(sample[1], sample[7]);
    const int32_t b0 = sum32(a4, a6);
    const int32_t b1 = shr11(kA3, sum32(a5, a7));
    const int32_t b2 = sum32(diff32(shr11(kA4, a5), b0), b1);
    const int32_t b3 = diff32(shr11(kA1, diff32(a6, a4)), b2);
    const int32_t b4 = diff32(sum32(shr11(kA2, a7), b3), b1);
    const int32_t mixed[8] = {
        sum32(sum32(a0, a2), b0),
        sum32(sum32(a1, a3), diff32(b2, a2)),
        sum32(diff32(a1, a3), sum32(a2, b3)),
        diff32(diff32(a0, a2), b4),
        sum32(diff32(a0, a2), b4),
        diff32(sum32(diff32(a1, a3), a2), b3),
        diff32(diff32(sum32(a1, a3), a2), b2),
        diff32(sum32(a0, a2), b0),
    };
    for (int index = 0; index < 8; ++index) {
        if (!munge_row)
            out[index] = mixed[index];
        else
            out[index] = sum32(mixed[index], 127) >> 8;
    }
}

void idct_put(uint8_t* dst, int stride, const int32_t block[64]) {
    int32_t temp[64];
    for (int col = 0; col < 8; ++col) {
        int32_t lane[8];
        idct_lane(block + col, 8, false, lane);
        for (int row = 0; row < 8; ++row)
            temp[row * 8 + col] = lane[row];
    }
    for (int row = 0; row < 8; ++row) {
        int32_t lane[8];
        idct_lane(temp + row * 8, 1, true, lane);
        uint8_t* dest = dst + row * stride;
        for (int col = 0; col < 8; ++col)
            dest[col] = static_cast<uint8_t>(lane[col]);
    }
}

void idct_add(uint8_t* dst, int stride, const int32_t block[64]) {
    int32_t temp[64];
    for (int col = 0; col < 8; ++col) {
        int32_t lane[8];
        idct_lane(block + col, 8, false, lane);
        for (int row = 0; row < 8; ++row)
            temp[row * 8 + col] = lane[row];
    }
    for (int row = 0; row < 8; ++row) {
        int32_t lane[8];
        idct_lane(temp + row * 8, 1, true, lane);
        uint8_t* dest = dst + row * stride;
        for (int col = 0; col < 8; ++col)
            dest[col] = static_cast<uint8_t>(static_cast<int>(dest[col]) + lane[col]);
    }
}

[[nodiscard]] bool block_fits(int origin, int rows, int cols, int stride, int plane_bytes) {
    if (origin < 0 || rows < 0 || cols < 0)
        return false;
    for (int row = 0; row < rows; ++row) {
        const int64_t at = static_cast<int64_t>(origin) + static_cast<int64_t>(row) * stride;
        if (at < 0 || at + cols > plane_bytes)
            return false;
    }
    return true;
}

void copy_block(uint8_t* dst, const uint8_t* src, int origin, int stride) {
    if (dst == src)
        return;
    for (int row = 0; row < 8; ++row)
        std::memmove(dst + origin + row * stride, src + origin + row * stride, 8);
}

[[nodiscard]] bool
put_motion(Plane& plane, uint8_t* dst, const uint8_t* prev, int origin, int plane_bytes) {
    const int x = plane.take_i8(kXOff);
    const int y = plane.take_i8(kYOff);
    const int source = origin + x + y * plane.stride;
    const int64_t last = static_cast<int64_t>(source) + static_cast<int64_t>(7) * plane.stride + 8;
    if (source < 0 || last > plane_bytes) {
        plane.bits->fail("motion leaves the picture");
        return false;
    }
    const bool overlap =
        !(source + 8 * plane.stride <= origin || source >= origin + 8 * plane.stride);
    if (overlap) {
        uint8_t temp[64];
        for (int row = 0; row < 8; ++row)
            std::memcpy(temp + row * 8, prev + source + row * plane.stride, 8);
        for (int row = 0; row < 8; ++row)
            std::memcpy(dst + origin + row * plane.stride, temp + row * 8, 8);
        return true;
    }
    for (int row = 0; row < 8; ++row)
        std::memcpy(dst + origin + row * plane.stride, prev + source + row * plane.stride, 8);
    return true;
}

[[nodiscard]] bool
write_run(Plane& plane, uint8_t* dst, int origin, int stride, int plane_bytes, uint8_t* block) {
    Bits& bits = *plane.bits;
    const int pattern = static_cast<int>(bits.get(4));
    const uint8_t* order = detail::kRunOrder[pattern];
    int cursor = 0;
    int filled = 0;
    while (filled < 63) {
        if (bits.bad)
            return false;
        const int run = plane.take_u8(kRun) + 1;
        filled += run;
        const bool solid = bits.get(1) != 0;
        const int solid_colour = solid ? plane.take_u8(kColors) : 0;
        for (int step = 0; step < run; ++step) {
            if (cursor >= 64) {
                bits.fail("colour run leaves its block");
                return false;
            }
            const int index = order[cursor++];
            if (index >= 64) {
                bits.fail("colour run leaves its block");
                return false;
            }
            const int colour = solid ? solid_colour : plane.take_u8(kColors);
            if (block != nullptr) {
                block[index] = static_cast<uint8_t>(colour);
            } else {
                const int at = origin + (index >> 3) * stride + (index & 7);
                if (at < 0 || at >= plane_bytes) {
                    bits.fail("colour run leaves its block");
                    return false;
                }
                dst[at] = static_cast<uint8_t>(colour);
            }
        }
    }
    if (filled == 63) {
        if (cursor >= 64) {
            bits.fail("colour run leaves its block");
            return false;
        }
        const int index = order[cursor];
        const int colour = plane.take_u8(kColors);
        if (block != nullptr) {
            if (index >= 64) {
                bits.fail("colour run leaves its block");
                return false;
            }
            block[index] = static_cast<uint8_t>(colour);
        } else {
            const int at = origin + (index >> 3) * stride + (index & 7);
            if (index >= 64 || at < 0 || at >= plane_bytes) {
                bits.fail("colour run leaves its block");
                return false;
            }
            dst[at] = static_cast<uint8_t>(colour);
        }
    }
    return !bits.bad;
}

void scale_block(const uint8_t block[64], uint8_t* dst, int origin, int stride) {
    for (int row = 0; row < 8; ++row) {
        uint8_t* even = dst + origin + (row * 2) * stride;
        uint8_t* odd = even + stride;
        for (int col = 0; col < 8; ++col) {
            const uint8_t value = block[row * 8 + col];
            even[col * 2] = value;
            even[col * 2 + 1] = value;
            odd[col * 2] = value;
            odd[col * 2 + 1] = value;
        }
    }
}

[[nodiscard]] bool
draw_pattern(Plane& plane, uint8_t* dst, int origin, int stride, uint8_t* block) {
    const int colours[2] = {plane.take_u8(kColors), plane.take_u8(kColors)};
    for (int row = 0; row < 8; ++row) {
        int mask = plane.take_u8(kPattern);
        for (int col = 0; col < 8; ++col) {
            const uint8_t value = static_cast<uint8_t>(colours[mask & 1]);
            mask >>= 1;
            if (block != nullptr)
                block[row * 8 + col] = value;
            else
                dst[origin + row * stride + col] = value;
        }
    }
    return !plane.bits->bad;
}

[[nodiscard]] bool draw_intra(Plane& plane, uint8_t* dst, int stride, bool add) {
    int32_t coeffs[64] = {};
    coeffs[0] = plane.take_i16(add ? kInter : kIntra);
    int listed[128] = {};
    int listed_count = 0;
    const int quant = read_dct(*plane.bits, coeffs, listed, listed_count);
    if (plane.bits->bad || quant < 0 || quant > 15) {
        plane.bits->fail("picture transform is too long");
        return false;
    }
    const uint32_t* matrix = add ? detail::kInterQuant[quant] : detail::kIntraQuant[quant];
    unquant(coeffs, matrix, listed, listed_count);
    if (add)
        idct_add(dst, stride, coeffs);
    else
        idct_put(dst, stride, coeffs);
    return !plane.bits->bad;
}

[[nodiscard]] bool
draw_scaled(Plane& plane, uint8_t* dst, int origin, int plane_bytes, BlockCounts& counts) {
    const int sub = plane.take_u8(kSub);
    if (sub > 9) {
        plane.bits->fail("picture block kind is not supported");
        return false;
    }
    ++counts.scaled[static_cast<size_t>(sub)];
    if (sub == 6) {
        if (!block_fits(origin, 16, 16, plane.stride, plane_bytes)) {
            plane.bits->fail("picture block leaves the frame");
            return false;
        }
        const uint8_t colour = static_cast<uint8_t>(plane.take_u8(kColors));
        for (int row = 0; row < 16; ++row)
            std::memset(dst + origin + row * plane.stride, colour, 16);
        return true;
    }
    if (sub != 3 && sub != 5 && sub != 8 && sub != 9) {
        plane.bits->fail("picture block kind is not supported");
        return false;
    }
    if (!block_fits(origin, 16, 16, plane.stride, plane_bytes)) {
        plane.bits->fail("picture block leaves the frame");
        return false;
    }
    uint8_t block[64] = {};
    if (sub == 3) {
        if (!write_run(plane, dst, origin, plane.stride, plane_bytes, block))
            return false;
    } else if (sub == 5) {
        if (!draw_intra(plane, block, 8, false))
            return false;
    } else if (sub == 8) {
        if (!draw_pattern(plane, dst, origin, plane.stride, block))
            return false;
    } else {
        for (int index = 0; index < 64; ++index)
            block[index] = static_cast<uint8_t>(plane.take_u8(kColors));
    }
    if (plane.bits->bad)
        return false;
    scale_block(block, dst, origin, plane.stride);
    return true;
}

[[nodiscard]] bool draw_plane(
    Bits& bits,
    uint8_t* dst,
    const uint8_t* prev,
    int width,
    int height,
    bool chroma,
    std::array<std::vector<uint8_t>, 9>& storage,
    int capacity,
    int plane_bytes,
    BlockCounts& counts
) {
    Plane plane;
    plane.bits = &bits;
    plane.bw = chroma ? (width + 15) >> 4 : (width + 7) >> 3;
    plane.bh = chroma ? (height + 15) >> 4 : (height + 7) >> 3;
    plane.stride = plane.bw * 8;
    const int aligned = plane.stride;
    plane.bundle[kBlock].length_bits = bits_needed((aligned >> 3) + 511);
    plane.bundle[kSub].length_bits = bits_needed((aligned >> 4) + 511);
    plane.bundle[kColors].length_bits = bits_needed(plane.bw * 64 + 511);
    plane.bundle[kPattern].length_bits = bits_needed((plane.bw << 3) + 511);
    plane.bundle[kXOff].length_bits = bits_needed((aligned >> 3) + 511);
    plane.bundle[kYOff].length_bits = plane.bundle[kXOff].length_bits;
    plane.bundle[kIntra].length_bits = plane.bundle[kXOff].length_bits;
    plane.bundle[kInter].length_bits = plane.bundle[kXOff].length_bits;
    plane.bundle[kRun].length_bits = bits_needed(plane.bw * 48 + 511);
    for (int slot = 0; slot < kBundles; ++slot) {
        plane.bundle[slot].data = storage[static_cast<size_t>(slot)].data();
        plane.bundle[slot].capacity = capacity;
    }
    std::memset(dst, 0, static_cast<size_t>(plane_bytes));
    if (prev == nullptr)
        prev = dst;
    start_plane(bits, plane);
    if (bits.bad)
        return false;
    for (int by = 0; by < plane.bh; ++by) {
        read_types(bits, plane.bundle[kBlock]);
        read_types(bits, plane.bundle[kSub]);
        read_colours(bits, plane);
        read_patterns(bits, plane);
        read_motion(bits, plane.bundle[kXOff]);
        read_motion(bits, plane.bundle[kYOff]);
        read_dcs(bits, plane.bundle[kIntra], false);
        read_dcs(bits, plane.bundle[kInter], true);
        read_runs(bits, plane.bundle[kRun]);
        if (bits.bad)
            return false;
        int bx = 0;
        while (bx < plane.bw) {
            const int kind = plane.take_u8(kBlock);
            if (kind > 9) {
                bits.fail("picture block kind is not supported");
                return false;
            }
            ++counts.kinds[static_cast<size_t>(kind)];
            // A 16 by 16 block covers this cell and the next. On the row
            // below, and on an odd column, the kind is only there to skip.
            if (((by & 1) != 0 || (bx & 1) != 0) && kind == 1) {
                bx += 2;
                continue;
            }
            const int origin = (by * 8) * plane.stride + bx * 8;
            bool drew = true;
            if (kind == 0) {
                if (!block_fits(origin, 8, 8, plane.stride, plane_bytes)) {
                    bits.fail("picture block leaves the frame");
                    return false;
                }
                copy_block(dst, prev, origin, plane.stride);
            } else if (kind == 1) {
                drew = draw_scaled(plane, dst, origin, plane_bytes, counts);
            } else if (kind == 2) {
                drew = put_motion(plane, dst, prev, origin, plane_bytes);
            } else if (kind == 3) {
                drew = write_run(plane, dst, origin, plane.stride, plane_bytes, nullptr);
            } else if (kind == 4) {
                drew = put_motion(plane, dst, prev, origin, plane_bytes);
                if (drew) {
                    int32_t residue[64] = {};
                    read_residue(bits, residue, static_cast<int>(bits.get(7)));
                    if (bits.bad)
                        return false;
                    for (int row = 0; row < 8; ++row) {
                        uint8_t* dest = dst + origin + row * plane.stride;
                        for (int col = 0; col < 8; ++col)
                            dest[col] = static_cast<uint8_t>(
                                static_cast<int>(dest[col]) + residue[row * 8 + col]
                            );
                    }
                }
            } else if (kind == 5) {
                if (!block_fits(origin, 8, 8, plane.stride, plane_bytes)) {
                    bits.fail("picture block leaves the frame");
                    return false;
                }
                drew = draw_intra(plane, dst + origin, plane.stride, false);
            } else if (kind == 6) {
                if (!block_fits(origin, 8, 8, plane.stride, plane_bytes)) {
                    bits.fail("picture block leaves the frame");
                    return false;
                }
                const uint8_t colour = static_cast<uint8_t>(plane.take_u8(kColors));
                for (int row = 0; row < 8; ++row)
                    std::memset(dst + origin + row * plane.stride, colour, 8);
            } else if (kind == 7) {
                drew = put_motion(plane, dst, prev, origin, plane_bytes);
                if (drew)
                    drew = draw_intra(plane, dst + origin, plane.stride, true);
            } else if (kind == 8) {
                if (!block_fits(origin, 8, 8, plane.stride, plane_bytes)) {
                    bits.fail("picture block leaves the frame");
                    return false;
                }
                drew = draw_pattern(plane, dst, origin, plane.stride, nullptr);
            } else {
                if (!block_fits(origin, 8, 8, plane.stride, plane_bytes)) {
                    bits.fail("picture block leaves the frame");
                    return false;
                }
                for (int row = 0; row < 8; ++row) {
                    uint8_t* dest = dst + origin + row * plane.stride;
                    for (int col = 0; col < 8; ++col)
                        dest[col] = static_cast<uint8_t>(plane.take_u8(kColors));
                }
            }
            if (!drew || bits.bad)
                return false;
            bx += kind == 1 ? 2 : 1;
        }
    }
    bits.align();
    return !bits.bad;
}

void paint_picture(
    const uint8_t* y,
    const uint8_t* u,
    const uint8_t* v,
    int y_stride,
    int c_stride,
    int width,
    int height,
    uint8_t* out
) {
    for (int row = 0; row < height; ++row) {
        const uint8_t* y_row = y + row * y_stride;
        const uint8_t* u_row = u + (row / 2) * c_stride;
        const uint8_t* v_row = v + (row / 2) * c_stride;
        uint8_t* dest = out + (static_cast<size_t>(row) * static_cast<size_t>(width) * 4);
        for (int col = 0; col < width; ++col) {
            const int luma = kColor.y[y_row[col]];
            const int cb = u_row[col / 2];
            const int cr = v_row[col / 2];
            dest[0] = static_cast<uint8_t>(clamp8(luma + kColor.blue[cb]));
            dest[1] = static_cast<uint8_t>(clamp8(luma + kColor.green_v[cr] + kColor.green_u[cb]));
            dest[2] = static_cast<uint8_t>(clamp8(luma + kColor.red[cr]));
            dest[3] = 0;
            dest += 4;
        }
    }
}

void add_counts(BlockCounts& dest, const BlockCounts& more) {
    for (size_t index = 0; index < dest.kinds.size(); ++index) {
        dest.kinds[index] += more.kinds[index];
        dest.scaled[index] += more.scaled[index];
    }
}

[[nodiscard]] uint32_t load32(std::span<const uint8_t> bytes, size_t offset) {
    return oa::base::bytes::load_le32(bytes.data() + offset);
}

} // namespace

Reader::Reader() = default;

Reader::~Reader() = default;

Reader::Reader(Reader&&) noexcept = default;

Reader& Reader::operator=(Reader&&) noexcept = default;

Error Reader::parse(std::span<const uint8_t> bytes, uint64_t file_size, Limits limits) {
    if (bytes.size() < 4 || bytes[0] != static_cast<uint8_t>('B') ||
        bytes[1] != static_cast<uint8_t>('I') || bytes[2] != static_cast<uint8_t>('K'))
        return Error::not_bink;
    if (bytes[3] != static_cast<uint8_t>('f'))
        return Error::unsupported;
    if (bytes.size() < 44)
        return Error::truncated;
    const uint32_t frames = load32(bytes, 8);
    const uint32_t largest = load32(bytes, 12);
    const uint32_t frames_again = load32(bytes, 16);
    const uint32_t width = load32(bytes, 20);
    const uint32_t height = load32(bytes, 24);
    const uint32_t fps_numerator = load32(bytes, 28);
    const uint32_t fps_denominator = load32(bytes, 32);
    const uint32_t flags = load32(bytes, 36);
    const uint32_t tracks = load32(bytes, 40);
    if (frames == 0 || frames != frames_again || width == 0 || height == 0)
        return Error::unsupported;
    if (flags != 0)
        return Error::unsupported;
    if (width > limits.max_width || height > limits.max_height || frames > limits.max_frames ||
        largest > limits.max_frame_bytes || tracks > 64)
        return Error::limits;
    size_t cursor = 44;
    const size_t track_bytes = static_cast<size_t>(tracks) * 12;
    if (cursor + track_bytes > bytes.size())
        return Error::truncated;
    auto audio = std::make_unique<AudioState>();
    const char* sound_detail = "";
    const Error sound =
        prepare_audio(bytes.subspan(cursor, track_bytes), tracks, *audio, sound_detail);
    if (sound != Error::none) {
        detail_ = sound_detail;
        return sound;
    }
    cursor += track_bytes;
    const size_t index_bytes = (static_cast<size_t>(frames) + 1) * 4;
    if (cursor + index_bytes > bytes.size())
        return Error::truncated;
    const int y_blocks_x = static_cast<int>((width + 7) >> 3);
    const int y_blocks_y = static_cast<int>((height + 7) >> 3);
    const int c_blocks_x = static_cast<int>((width + 15) >> 4);
    const int c_blocks_y = static_cast<int>((height + 15) >> 4);
    y_stride_ = y_blocks_x * 8;
    y_rows_ = y_blocks_y * 8;
    c_stride_ = c_blocks_x * 8;
    c_rows_ = c_blocks_y * 8;
    const size_t y_bytes = static_cast<size_t>(y_stride_) * static_cast<size_t>(y_rows_);
    const size_t c_bytes = static_cast<size_t>(c_stride_) * static_cast<size_t>(c_rows_);
    bundle_capacity_ = y_blocks_x * y_blocks_y * 128 + 8192;
    if (bundle_capacity_ < 8192)
        return Error::limits;
    movie_.width = width;
    movie_.height = height;
    movie_.frame_count = frames;
    movie_.fps_numerator = fps_numerator;
    movie_.fps_denominator = fps_denominator;
    movie_.audio_track_count = tracks;
    limits_ = limits;
    file_size_ = file_size;
    offsets_.resize(static_cast<size_t>(frames) + 1);
    for (uint32_t frame = 0; frame < frames + 1; ++frame) {
        const uint32_t raw = load32(bytes, cursor);
        cursor += 4;
        offsets_[frame] = raw & ~uint32_t{1};
    }
    for (Planes& bank : plane_) {
        bank.data[0].assign(y_bytes, 0);
        bank.data[1].assign(c_bytes, 0);
        bank.data[2].assign(c_bytes, 0);
    }
    for (std::vector<uint8_t>& bundle : bundle_bytes_)
        bundle.assign(static_cast<size_t>(bundle_capacity_), 0);
    audio_ = std::move(audio);
    open_ = true;
    return Error::none;
}

Error Reader::open(std::span<const uint8_t> bytes, Reader& reader, Limits limits) {
    Reader opened;
    const Error error = opened.parse(bytes, bytes.size(), limits);
    if (error != Error::none)
        return error;
    opened.bytes_ = bytes;
    reader = std::move(opened);
    return Error::none;
}

Error Reader::open(ReadFn read, void* context, uint64_t size, Reader& reader, Limits limits) {
    if (read == nullptr || size < 4)
        return Error::not_bink;
    if (size < 44)
        return Error::truncated;
    std::vector<uint8_t> header(44);
    if (!read(context, 0, header))
        return Error::truncated;
    if (header[0] != static_cast<uint8_t>('B') || header[1] != static_cast<uint8_t>('I') ||
        header[2] != static_cast<uint8_t>('K'))
        return Error::not_bink;
    if (header[3] != static_cast<uint8_t>('f'))
        return Error::unsupported;
    const uint32_t frames = load32(header, 8);
    const uint32_t tracks = load32(header, 40);
    if (tracks > 64 || frames > limits.max_frames)
        return Error::limits;
    const uint64_t need = 44ULL + static_cast<uint64_t>(tracks) * 12ULL +
                          (static_cast<uint64_t>(frames) + 1ULL) * 4ULL;
    if (need > size)
        return Error::truncated;
    header.resize(static_cast<size_t>(need));
    if (need > 44) {
        const std::span<uint8_t> rest(header.data() + 44, header.size() - 44);
        if (!read(context, 44, rest))
            return Error::truncated;
    }
    Reader opened;
    opened.read_ = read;
    opened.read_context_ = context;
    const Error error = opened.parse(header, size, limits);
    if (error != Error::none)
        return error;
    reader = std::move(opened);
    return Error::none;
}

Error join(std::span<const std::span<const uint8_t>> pieces, std::vector<uint8_t>& movie) {
    // Even the signature and length can straddle a cut.
    std::array<uint8_t, 8> first{};
    size_t sum = 0;
    for (const auto piece : pieces) {
        if (piece.size() > movie.max_size() - sum)
            return Error::limits;
        if (sum < first.size())
            std::copy_n(
                piece.data(), std::min(piece.size(), first.size() - sum), first.data() + sum
            );
        sum += piece.size();
    }
    if (sum < first.size())
        return Error::not_bink;
    if (first[0] != static_cast<uint8_t>('B') || first[1] != static_cast<uint8_t>('I') ||
        first[2] != static_cast<uint8_t>('K'))
        return Error::not_bink;
    if (first[3] != static_cast<uint8_t>('f'))
        return Error::unsupported;
    const uint32_t declared = load32(first, 4);
    if (static_cast<uint64_t>(declared) + 8ULL != sum)
        return Error::truncated;
    std::vector<uint8_t> joined;
    joined.reserve(sum);
    for (const std::span<const uint8_t> piece : pieces)
        joined.insert(joined.end(), piece.begin(), piece.end());
    movie.swap(joined);
    return Error::none;
}

const Movie& Reader::movie() const noexcept {
    return movie_;
}

const BlockCounts& Reader::blocks() const noexcept {
    return counts_;
}

const char* Reader::detail() const noexcept {
    return detail_;
}

void Reader::present(uint32_t index, Frame& frame) {
    frame.index = index;
    frame.width = movie_.width;
    frame.height = movie_.height;
    frame.stride = movie_.width * 4;
    const size_t bytes = static_cast<size_t>(frame.stride) * frame.height;
    if (frame.pixels.size() != bytes)
        frame.pixels.resize(bytes);
    paint_picture(
        plane_[current_].data[0].data(),
        plane_[current_].data[1].data(),
        plane_[current_].data[2].data(),
        y_stride_,
        c_stride_,
        static_cast<int>(movie_.width),
        static_cast<int>(movie_.height),
        frame.pixels.data()
    );
    const std::vector<Sound>& heard = audio_->heard;
    if (frame.sound.size() != heard.size())
        frame.sound.resize(heard.size());
    for (size_t track = 0; track < heard.size(); ++track) {
        frame.sound[track].rate = heard[track].rate;
        frame.sound[track].channels = heard[track].channels;
        frame.sound[track].samples.assign(heard[track].samples.begin(), heard[track].samples.end());
    }
}

Error Reader::load_packet(uint32_t index, std::span<const uint8_t>& packet) {
    const uint32_t start = offsets_[index];
    const uint32_t end = offsets_[index + 1];
    if (end < start) {
        detail_ = "frame index goes backwards";
        return Error::bad_frame;
    }
    const uint32_t packet_bytes = end - start;
    if (packet_bytes > limits_.max_frame_bytes) {
        detail_ = "frame is larger than the limit";
        return Error::limits;
    }
    if (static_cast<uint64_t>(end) > file_size_ || static_cast<uint64_t>(start) > file_size_) {
        detail_ = "frame runs past the end of the file";
        return Error::truncated;
    }
    if (read_ != nullptr) {
        packet_.resize(packet_bytes);
        if (packet_bytes != 0 &&
            !read_(read_context_, start, std::span<uint8_t>(packet_.data(), packet_.size()))) {
            detail_ = "frame runs past the end of the file";
            return Error::truncated;
        }
        packet = packet_;
        return Error::none;
    }
    packet = bytes_.subspan(start, packet_bytes);
    return Error::none;
}

Error Reader::decode(uint32_t index, Frame& frame) {
    if (!open_ || index >= movie_.frame_count) {
        detail_ = "that frame is not in the movie";
        return Error::bad_frame;
    }
    if (index + 1 == next_ && have_previous_) {
        present(index, frame);
        detail_ = "";
        return Error::none;
    }
    if (index < next_) {
        next_ = 0;
        have_previous_ = false;
        current_ = 0;
        counts_ = {};
        if (audio_)
            reset_audio(*audio_);
    }
    while (next_ < index) {
        const Error error = decode_next(nullptr);
        if (error != Error::none)
            return error;
    }
    return decode_next(&frame);
}

Error Reader::decode_next(Frame* frame) {
    const uint32_t index = next_;
    std::span<const uint8_t> packet;
    const Error loaded = load_packet(index, packet);
    if (loaded != Error::none)
        return loaded;

    struct Piece {
        size_t offset = 0;
        size_t size = 0;
    };

    std::vector<Piece> pieces;
    pieces.reserve(movie_.audio_track_count);
    size_t cursor = 0;
    for (uint32_t track = 0; track < movie_.audio_track_count; ++track) {
        if (cursor + 4 > packet.size()) {
            detail_ = "sound packet is truncated";
            return Error::truncated;
        }
        const uint32_t size = load32(packet, cursor);
        cursor += 4;
        if (size > packet.size() - cursor) {
            detail_ = "sound packet is truncated";
            return Error::truncated;
        }
        pieces.push_back(Piece{cursor, size});
        cursor += size;
    }
    const std::span<const uint8_t> picture = packet.subspan(cursor);
    Bits bits(picture);
    const int dest = have_previous_ ? 1 - current_ : current_;
    const uint8_t* previous_y = have_previous_ ? plane_[current_].data[0].data() : nullptr;
    const uint8_t* previous_u = have_previous_ ? plane_[current_].data[1].data() : nullptr;
    const uint8_t* previous_v = have_previous_ ? plane_[current_].data[2].data() : nullptr;
    BlockCounts grown;
    const int width = static_cast<int>(movie_.width);
    const int height = static_cast<int>(movie_.height);
    const int y_bytes = y_stride_ * y_rows_;
    const int c_bytes = c_stride_ * c_rows_;
    const uint8_t* previous[3] = {previous_y, previous_u, previous_v};
    const int plane_bytes[3] = {y_bytes, c_bytes, c_bytes};
    for (int plane = 0; plane < 3; ++plane) {
        const bool chroma = plane != 0;
        if (!draw_plane(
                bits,
                plane_[dest].data[plane].data(),
                previous[plane],
                width,
                height,
                chroma,
                bundle_bytes_,
                bundle_capacity_,
                plane_bytes[plane],
                grown
            )) {
            detail_ = bits.why;
            if (!have_previous_) {
                for (std::vector<uint8_t>& channel : plane_[dest].data)
                    std::fill(channel.begin(), channel.end(), uint8_t{0});
            }
            return Error::bad_frame;
        }
    }
    std::vector<Sound> heard(pieces.size());

    struct Saved {
        bool first = true;
        std::vector<int16_t> previous;
    };

    std::vector<Saved> saved(audio_->tracks.size());
    for (size_t track = 0; track < audio_->tracks.size(); ++track) {
        saved[track].first = audio_->tracks[track].first;
        saved[track].previous = audio_->tracks[track].previous;
    }
    for (size_t track = 0; track < pieces.size(); ++track) {
        const Piece piece = pieces[track];
        const Error error = decode_track(
            *audio_,
            audio_->tracks[track],
            packet.subspan(piece.offset, piece.size),
            heard[track].samples,
            detail_
        );
        if (error != Error::none) {
            for (size_t undo = 0; undo < saved.size(); ++undo) {
                audio_->tracks[undo].first = saved[undo].first;
                audio_->tracks[undo].previous.swap(saved[undo].previous);
            }
            if (!have_previous_) {
                for (std::vector<uint8_t>& channel : plane_[dest].data)
                    std::fill(channel.begin(), channel.end(), uint8_t{0});
            }
            return error;
        }
        heard[track].rate = audio_->tracks[track].rate;
        heard[track].channels = audio_->tracks[track].channels;
    }
    audio_->heard = std::move(heard);
    current_ = dest;
    have_previous_ = true;
    ++next_;
    add_counts(counts_, grown);
    detail_ = "";
    if (frame != nullptr)
        present(index, *frame);
    return Error::none;
}

} // namespace oa::formats::bink
