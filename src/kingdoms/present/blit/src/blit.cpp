// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Copying Kingdoms pictures onto a 16-bit frame.

#include "oa/kingdoms/present/blit.hpp"

namespace oa::kingdoms::present::blit {
namespace {

constexpr uint16_t kGreen = 0x03e0;
constexpr uint16_t kRedBlue = 0x7c1f;
constexpr uint16_t kHalf = 0x7bdf;
constexpr uint32_t kPairHalf = 0x7bdf7bdfu;
constexpr uint16_t kDarkMask = 0x3def;
constexpr uint16_t kHighBitOnly = 0x8000;

struct ShadeLine {
    int32_t left{};
    int32_t step{};
};

ShadeLine shade_line(const Draw& draw, int32_t row) {
    const int32_t height = draw.dest_bottom - draw.dest_y;
    const int32_t width = draw.dest_right - draw.dest_x;
    if (height == 0) {
        return {};
    }
    const int32_t down = row - draw.dest_y;
    const int32_t up = height - down;
    const auto mix = [&](uint8_t bottom, uint8_t top) {
        const uint32_t sum = uint32_t(bottom) * uint32_t(down) + uint32_t(top) * uint32_t(up);
        return int32_t(sum) / height;
    };
    const int32_t left = mix(draw.shade.bottom_left, draw.shade.top_left);
    const int32_t right = mix(draw.shade.bottom_right, draw.shade.top_right);
    const int32_t step = width == 0 ? 0 : (right - left) * 0x10000 / width;
    return {left, step};
}

uint32_t mul_low(uint32_t sample, int32_t factor) {
    return uint32_t(uint64_t(int64_t(int32_t(sample)) * int64_t(factor)));
}

uint16_t averaged(uint16_t src, uint16_t dst) {
    return uint16_t((int32_t((src & kHalf) + (dst & kHalf)) >> 1));
}

/// The whole shares of weight_shares in a 16.16 coverage.
int32_t shares_of(uint32_t weight) {
    return int32_t(weight) >> 19;
}

uint16_t weighted(uint16_t src, uint16_t dst, uint32_t weight) {
    const int32_t shifted = shares_of(weight);
    const uint32_t src_w = uint32_t(shifted) & 0xffu;
    const uint32_t dst_w = uint8_t(int32_t(0x20) - int32_t(int8_t(shifted)));
    const uint32_t green =
        ((uint32_t(src & kGreen) * src_w + uint32_t(dst & kGreen) * dst_w) >> 5) & kGreen;
    const uint32_t red_blue =
        ((uint32_t(src & kRedBlue) * src_w + uint32_t(dst & kRedBlue) * dst_w) >> 5) & kRedBlue;
    return uint16_t(green | red_blue);
}

uint16_t darkened(uint16_t dst, uint32_t weight) {
    const int32_t factor = 0x20 - (int32_t(weight) >> 19);
    const uint32_t red_blue = mul_low(dst & kRedBlue, factor) & 0xf83e0u;
    const uint32_t green = mul_low(dst & kGreen, factor) & 0x7c00u;
    return uint16_t((red_blue | green) >> 5);
}

uint16_t blended(uint16_t src, uint16_t dst, Blend blend, uint32_t weight) {
    if (blend == Blend::copy) {
        return src;
    }
    if (blend == Blend::average) {
        return averaged(src, dst);
    }
    return weighted(src, dst, weight);
}

void paint(uint16_t* pixel, uint16_t src, Blend blend, uint32_t weight) {
    *pixel = blended(src, *pixel, blend, weight);
}

bool indexed(const Picture& picture) {
    return picture.ramp != nullptr;
}

// A one-pixel-wide column of the high-bit sample is halved in pairs. The
// shift moves the low bit of the right-hand sample into the high bit of the
// left-hand sample, so the two samples of a pair are not independent.
void darken_span(uint16_t* row, int32_t dest_x, int32_t dest_right) {
    int32_t count = dest_right - dest_x;
    while ((count & 3) != 0) {
        uint16_t& sample = row[dest_right - (count & 3)];
        sample = uint16_t((sample >> 1) & kDarkMask);
        --count;
    }
    uint16_t* pixel = row + dest_x;
    for (int32_t group = 0; group < (count >> 2); ++group) {
        for (int half = 0; half < 2; ++half) {
            uint32_t pair = uint32_t(pixel[0]) | (uint32_t(pixel[1]) << 16);
            pair = (pair & kPairHalf) >> 1;
            pixel[0] = uint16_t(pair);
            pixel[1] = uint16_t(pair >> 16);
            pixel += 2;
        }
    }
}

} // namespace

void weigh_row(const Draw& draw, int32_t row, std::span<uint8_t> shares) {
    const ShadeLine line = shade_line(draw, row);
    uint32_t weight = uint32_t(line.left) << 16;
    const int32_t width = draw.dest_right - draw.dest_x;
    for (int32_t column = 0; column < width; ++column) {
        shares[std::size_t(column)] = uint8_t(shares_of(weight));
        weight += uint32_t(line.step);
    }
}

void copy_picture(surface::Frame& frame, const Picture& picture, const Draw& draw) {
    const int32_t rows = draw.dest_bottom - draw.dest_y;
    const int32_t count = draw.source_right - draw.source_x;
    if (rows <= 0 || count <= 0) {
        return;
    }
    uint16_t* pixels = frame.pixels();
    const int32_t stride = frame.stride();
    int32_t source_y = draw.source_y;
    for (int32_t y = draw.dest_y; y < draw.dest_bottom; ++y, ++source_y) {
        uint16_t* dest = pixels + y * stride + draw.dest_x;
        uint32_t weight = 0;
        int32_t step = 0;
        if (draw.blend == Blend::weighted) {
            const ShadeLine line = shade_line(draw, y);
            weight = uint32_t(line.left) << 16;
            step = line.step;
        }
        if (indexed(picture)) {
            const uint8_t* indices = picture.indices + source_y * picture.width + draw.source_x;
            for (int32_t i = 0; i < count; ++i) {
                const uint8_t index = indices[i];
                if (!(draw.keyed && index == uint8_t(draw.key))) {
                    paint(dest + i, picture.ramp[index], draw.blend, weight);
                }
                if (draw.blend == Blend::weighted) {
                    weight += uint32_t(step);
                }
            }
        } else {
            const uint16_t* colours = picture.colours + source_y * picture.width + draw.source_x;
            for (int32_t i = 0; i < count; ++i) {
                const uint16_t src = colours[i];
                if (!(draw.keyed && src == draw.key)) {
                    paint(dest + i, src, draw.blend, weight);
                }
                if (draw.blend == Blend::weighted) {
                    weight += uint32_t(step);
                }
            }
        }
    }
}

void scale_picture(surface::Frame& frame, const Picture& picture, const Draw& draw) {
    if (draw.dest_bottom <= draw.dest_y || draw.dest_right <= draw.dest_x) {
        return;
    }
    uint16_t* pixels = frame.pixels();
    const int32_t stride = frame.stride();
    const bool narrow = !indexed(picture) && !draw.keyed && picture.width == 1;
    uint32_t y_fixed = uint32_t(draw.source_y) << 16;
    for (int32_t y = draw.dest_y; y < draw.dest_bottom; ++y) {
        const int32_t sample_y = int32_t(y_fixed) >> 16;
        uint16_t* dest = pixels + y * stride + draw.dest_x;
        uint16_t column = 0;
        if (narrow) {
            column = picture.colours[sample_y * picture.width];
        }
        if (narrow && draw.blend == Blend::average && column == kHighBitOnly) {
            darken_span(pixels + y * stride, draw.dest_x, draw.dest_right);
            y_fixed += uint32_t(draw.y_step);
            continue;
        }
        uint32_t weight = 0;
        int32_t step = 0;
        if (draw.blend == Blend::weighted) {
            const ShadeLine line = shade_line(draw, y);
            weight = uint32_t(line.left) << 16;
            step = line.step;
        }
        uint32_t x_fixed = uint32_t(draw.source_x) << 16;
        const int32_t span = draw.dest_right - draw.dest_x;
        for (int32_t i = 0; i < span; ++i) {
            if (narrow && draw.blend == Blend::copy) {
                dest[i] = column;
            } else if (narrow && draw.blend == Blend::weighted && column == kHighBitOnly) {
                dest[i] = darkened(dest[i], weight);
            } else if (indexed(picture)) {
                const int32_t sample_x = int32_t(x_fixed) >> 16;
                const uint8_t index = picture.indices[sample_y * picture.width + sample_x];
                if (!(draw.keyed && index == uint8_t(draw.key))) {
                    paint(dest + i, picture.ramp[index], draw.blend, weight);
                }
            } else {
                const int32_t sample_x = int32_t(x_fixed) >> 16;
                const uint16_t src = picture.colours[sample_y * picture.width + sample_x];
                if (!(draw.keyed && src == draw.key)) {
                    paint(dest + i, src, draw.blend, weight);
                }
            }
            x_fixed += uint32_t(draw.x_step);
            if (draw.blend == Blend::weighted) {
                weight += uint32_t(step);
            }
        }
        y_fixed += uint32_t(draw.y_step);
    }
}

void copy_index_runs(surface::Frame& frame, const Picture& picture, const Draw& draw) {
    const uint8_t* packed = picture.packed;
    int32_t cursor = 0;
    int32_t row = 0;
    if (draw.source_y > 0) {
        for (int32_t skipped = 0; skipped < draw.source_y; ++skipped) {
            uint32_t length = packed[cursor++];
            if ((length & 0x80u) != 0) {
                length = ((length & 0x7fu) << 8) | packed[cursor++];
            }
            cursor += int32_t(length);
        }
        row = draw.source_y;
    }
    uint16_t* pixels = frame.pixels();
    const int32_t stride = frame.stride();
    int32_t y = draw.dest_y;
    while (row < draw.source_bottom) {
        uint32_t length = packed[cursor++];
        if ((length & 0x80u) != 0) {
            length = ((length & 0x7fu) << 8) | packed[cursor++];
        }
        const int32_t payload = cursor;
        if (length == 0) {
            ++y;
            ++row;
            continue;
        }
        uint32_t count = packed[cursor++];
        int32_t consumed = 1;
        int32_t x = 0;
        bool skipping = true;
        if (draw.source_x > 0) {
            while (x < draw.source_x) {
                if (consumed >= int32_t(length)) {
                    break;
                }
                const int32_t room = draw.source_x - x;
                const int32_t take = int32_t(count) < room ? int32_t(count) : room;
                count -= uint32_t(take);
                x += take;
                if (!skipping) {
                    consumed += take;
                    cursor += take;
                }
                if (count != 0) {
                    break;
                }
                count = packed[cursor++];
                ++consumed;
                skipping = !skipping;
                if (x >= draw.source_x) {
                    break;
                }
            }
        }
        uint16_t* dest = pixels + y * stride + draw.dest_x;
        if (x < draw.source_right) {
            while (consumed < int32_t(length)) {
                if (skipping) {
                    dest += count;
                    x += int32_t(count);
                    if (x >= draw.source_right) {
                        break;
                    }
                    count = packed[cursor++];
                    ++consumed;
                    skipping = false;
                    continue;
                }
                const int32_t room = draw.source_right - x;
                const int32_t take = int32_t(count) <= room ? int32_t(count) : room;
                uint32_t weight = 0;
                int32_t step = 0;
                if (draw.blend == Blend::weighted) {
                    const ShadeLine line = shade_line(draw, row);
                    step = line.step;
                    weight = uint32_t(int64_t(step) * x + (int64_t(line.left) << 16));
                }
                for (int32_t i = 0; i < take; ++i) {
                    const uint8_t index = packed[cursor++];
                    paint(dest, picture.ramp[index], draw.blend, weight);
                    ++dest;
                    if (draw.blend == Blend::weighted) {
                        weight += uint32_t(step);
                    }
                }
                consumed += take;
                x += take;
                if (x >= draw.source_right || consumed >= int32_t(length)) {
                    break;
                }
                count = packed[cursor++];
                ++consumed;
                skipping = true;
            }
        }
        cursor = payload + int32_t(length);
        ++y;
        ++row;
    }
}

namespace {

enum class Phase { skip, draw, literal, solid };

} // namespace

void copy_packed_rows(surface::Frame& frame, const Picture& picture, const Draw& draw) {
    const uint8_t* packed = picture.packed;
    int32_t cursor = 0;
    int32_t row = 0;
    if (draw.source_y > 0) {
        for (int32_t skipped = 0; skipped < draw.source_y; ++skipped) {
            const int32_t nbytes = int32_t(packed[cursor] | (packed[cursor + 1] << 8));
            cursor += nbytes + 2;
        }
        row = draw.source_y;
    }
    uint16_t* pixels = frame.pixels();
    const int32_t stride = frame.stride();
    int32_t y = draw.dest_y;
    while (row < draw.source_bottom) {
        const int32_t nbytes = int32_t(packed[cursor] | (packed[cursor + 1] << 8));
        const int32_t row_end = cursor + nbytes + 2;
        if (nbytes == 0) {
            ++y;
            ++row;
            cursor = row_end;
            continue;
        }
        int32_t cmd = cursor + 2;
        int32_t skip = draw.source_x;
        int32_t remain = draw.source_right - draw.source_x;
        int32_t x = 0;
        uint16_t* dest = pixels + y * stride + draw.dest_x;
        Phase phase = Phase::skip;
        int32_t pending = 0;
        uint8_t colour = 0;
        while (true) {
            if (phase == Phase::skip) {
                if (skip < 1) {
                    phase = Phase::draw;
                    continue;
                }
                const uint8_t byte = packed[cmd++];
                if ((byte & 1u) != 0) {
                    const int32_t run = byte >> 1;
                    if (skip < run) {
                        const int32_t overflow = run - skip;
                        x += skip;
                        remain -= overflow;
                        if (remain > 0) {
                            dest += overflow;
                            x += overflow;
                        }
                        phase = Phase::draw;
                    } else {
                        skip -= run;
                        x += run;
                    }
                    continue;
                }
                if ((byte & 2u) != 0) {
                    const int32_t run = (byte >> 2) + 1;
                    if (skip < run) {
                        pending = run - skip;
                        x += skip;
                        colour = packed[cmd++];
                        phase = Phase::solid;
                    } else {
                        skip -= run;
                        x += run;
                        ++cmd;
                    }
                    continue;
                }
                const int32_t run = (byte >> 2) + 1;
                if (skip < run) {
                    pending = run - skip;
                    x += skip;
                    cmd += skip;
                    phase = Phase::literal;
                } else {
                    skip -= run;
                    x += run;
                    cmd += run;
                }
                continue;
            }
            if (phase == Phase::draw) {
                if (remain < 1) {
                    break;
                }
                const uint8_t byte = packed[cmd++];
                if ((byte & 1u) != 0) {
                    const int32_t run = byte >> 1;
                    remain -= run;
                    if (remain > 0) {
                        dest += run;
                        x += run;
                    } else {
                        break;
                    }
                    continue;
                }
                if ((byte & 2u) != 0) {
                    pending = (byte >> 2) + 1;
                    colour = packed[cmd++];
                    phase = Phase::solid;
                    continue;
                }
                pending = (byte >> 2) + 1;
                phase = Phase::literal;
                continue;
            }
            remain -= pending;
            x += pending;
            int32_t count = pending;
            if (remain < 0) {
                count += remain;
                x += remain;
            }
            if (count > 0) {
                uint32_t weight = 0;
                int32_t step = 0;
                if (draw.blend == Blend::weighted) {
                    const ShadeLine line = shade_line(draw, row);
                    weight = uint32_t(int64_t(line.step) * x + (int64_t(line.left) << 16));
                    step = line.step;
                }
                for (int32_t i = 0; i < count; ++i) {
                    const uint16_t src =
                        phase == Phase::solid ? picture.ramp[colour] : picture.ramp[packed[cmd++]];
                    paint(dest, src, draw.blend, weight);
                    ++dest;
                    if (draw.blend == Blend::weighted) {
                        weight += uint32_t(step);
                    }
                }
            }
            phase = Phase::draw;
        }
        cursor = row_end;
        ++y;
        ++row;
    }
}

void scale_packed_rows(surface::Frame&, const Picture&, const Draw&) {
}

} // namespace oa::kingdoms::present::blit
