// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Copying Kingdoms pictures onto a 16-bit frame.

#include "oa/kingdoms/present/blit.hpp"
#include "oa/kingdoms/present/surface.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

using oa::kingdoms::present::surface::Frame;
using namespace oa::kingdoms::present::blit;

struct Recorded {
    const char* name{};
    const char* pixels{};
};

constexpr Recorded kRecorded[] = {
#include "recorded.inc"
};

const char* recorded_pixels(const char* name) {
    for (const Recorded& row : kRecorded) {
        if (std::strcmp(row.name, name) == 0) {
            return row.pixels;
        }
    }
    return nullptr;
}

void check_pixels(const char* name, const uint16_t* pixels, int count) {
    const char* hex = recorded_pixels(name);
    OA_CHECK(hex != nullptr);
    OA_CHECK(int(std::strlen(hex)) == count * 4);
    if (hex == nullptr || int(std::strlen(hex)) != count * 4) {
        return;
    }
    for (int i = 0; i < count; ++i) {
        unsigned value = 0;
        for (int nibble = 0; nibble < 4; ++nibble) {
            const char c = hex[i * 4 + nibble];
            value = value * 16u + unsigned(c <= '9' ? c - '0' : c - 'a' + 10);
        }
        OA_CHECK(pixels[i] == value);
    }
}

static std::vector<uint16_t> ramp_of() {
    std::vector<uint16_t> ramp(256);
    for (int i = 0; i < 256; ++i) {
        ramp[size_t(i)] = uint16_t((i * 0x421) & 0x7fff);
    }
    return ramp;
}

static void paint_background(Frame& frame) {
    static const uint16_t bg[] = {0x2108, 0x4210, 0x6318, 0x0421, 0x294a, 0x4a52, 0x18c6, 0x39ce};
    for (int i = 0; i < frame.pixel_count(); ++i) {
        frame.pixels()[i] = bg[i % 8];
    }
}

static Draw base_draw() {
    Draw draw;
    draw.dest_right = 4;
    draw.dest_bottom = 2;
    draw.source_right = 4;
    draw.source_bottom = 2;
    draw.x_step = 0x10000;
    draw.y_step = 0x10000;
    return draw;
}

/// The shares of a weighted copy mix the picture and what was under it to the
/// pixels recorded for that copy.
static void check_shares(const char* name, const Picture& picture, const Draw& draw, int stride) {
    const char* hex = recorded_pixels(name);
    OA_CHECK(hex != nullptr);
    if (hex == nullptr)
        return;
    const int height = (draw.dest_bottom > 2 ? draw.dest_bottom : 2) + 1;
    Frame under(stride, height, stride);
    paint_background(under);
    std::vector<uint8_t> shares(size_t(draw.dest_right - draw.dest_x));
    for (int y = draw.dest_y; y < draw.dest_bottom; ++y) {
        weigh_row(draw, y, shares);
        for (int x = draw.dest_x; x < draw.dest_right; ++x) {
            const int share = shares[size_t(x - draw.dest_x)];
            const uint16_t source = picture.colours
                                        [(draw.source_y + y - draw.dest_y) * picture.width +
                                         draw.source_x + x - draw.dest_x];
            const uint16_t before = under.pixels()[y * stride + x];
            const std::string text(hex + (y * stride + x) * 4, 4);
            const unsigned recorded = unsigned(std::stoul(text, nullptr, 16));
            for (const int shift : {0, 5, 10}) {
                const int from = (source >> shift) & 31, onto = (before >> shift) & 31;
                const int mixed = (from * share + onto * (weight_shares - share)) / weight_shares;
                OA_CHECK(mixed == int((recorded >> shift) & 31));
            }
        }
    }
}

int main() {
    const uint16_t colours[] = {
        0x7c00,
        0x03e0,
        0x001f,
        0x7fff,
        0x8000,
        0x7c1f,
        0x0000,
        0x4210,
        0x1111,
        0x2222,
        0x3333,
        0x4444
    };
    const uint8_t indices[] = {1, 9, 0, 4, 2, 8, 3, 7, 5, 6, 10, 11};
    const auto ramp = ramp_of();
    Picture picture{4, 3, colours, indices, nullptr, nullptr};
    Picture indexed{4, 3, nullptr, indices, ramp.data(), nullptr};
    const uint16_t thin_colours[] = {0x7c00, 0x03e0, 0x001f};
    const uint16_t dark_colours[] = {0x8000, 0x8000};
    Picture thin{1, 3, thin_colours, nullptr, nullptr, nullptr};
    Picture dark{1, 2, dark_colours, nullptr, nullptr, nullptr};

    const uint8_t runs[] = {6, 1, 2, 9, 4, 1, 2, 0, 0x80, 6, 1, 3, 1, 8, 3, 1};
    Picture runs_pic{8, 3, nullptr, nullptr, ramp.data(), runs};

    auto row = [](std::initializer_list<uint8_t> cmds, std::vector<uint8_t>& out) {
        const uint16_t n = uint16_t(cmds.size());
        out.push_back(uint8_t(n));
        out.push_back(uint8_t(n >> 8));
        out.insert(out.end(), cmds.begin(), cmds.end());
    };
    std::vector<uint8_t> packed;
    row({8, 1, 2, 3, 5, 6, 9}, packed);
    row({}, packed);
    row({5, 6, 9, 0, 7, 5}, packed);
    Picture pack_pic{8, 3, nullptr, nullptr, ramp.data(), packed.data()};
    const uint8_t packed_odd_bytes[] = {7, 0, 20, 4, 5, 6, 7, 8, 9};
    Picture pack_odd{8, 1, nullptr, nullptr, ramp.data(), packed_odd_bytes};

    struct Item {
        const char* name;
        void (*fn)(Frame&, const Picture&, const Draw&);
        const Picture* picture;
        Draw draw;
        int stride;
    };

    std::vector<Item> items;

    auto add = [&](const char* name,
                   void (*fn)(Frame&, const Picture&, const Draw&),
                   const Picture* pic,
                   Draw draw,
                   int stride) { items.push_back({name, fn, pic, draw, stride}); };

    auto shade = [](Draw draw, uint8_t tl, uint8_t tr, uint8_t br, uint8_t bl) {
        draw.shade = {tl, tr, br, bl};
        return draw;
    };

    {
        Draw d = shade(base_draw(), 8, 255, 40, 200);
        d.blend = Blend::copy;
        add("align-tc-copy", copy_picture, &picture, d, 6);
        d.keyed = true;
        d.key = 0x03e0;
        add("align-tc-key", copy_picture, &picture, d, 6);
        d.keyed = false;
        d.blend = Blend::average;
        add("align-tc-avg", copy_picture, &picture, d, 6);
        d.keyed = true;
        add("align-tc-avg-key", copy_picture, &picture, d, 6);
        d.keyed = false;
        d.blend = Blend::weighted;
        add("align-tc-shade", copy_picture, &picture, d, 6);
        d.keyed = true;
        add("align-tc-shade-key", copy_picture, &picture, d, 6);
    }
    {
        Draw d = base_draw();
        d.dest_x = 1;
        d.dest_y = 1;
        d.dest_bottom = 3;
        d.source_x = 1;
        d.source_y = 1;
        d.source_right = 3;
        add("align-tc-sub", copy_picture, &picture, d, 6);
        d = base_draw();
        d.source_right = 3;
        d.dest_right = 3;
        d.keyed = true;
        d.key = 0x001f;
        d.dest_bottom = 1;
        add("align-tc-odd-key", copy_picture, &picture, d, 6);
    }
    {
        Draw d = base_draw();
        d.dest_bottom = 2;
        d.source_right = 3;
        add("align-ix-copy", copy_picture, &indexed, d, 6);
        d.source_right = 4;
        add("align-ix-only", copy_picture, &indexed, d, 6);
        d.keyed = true;
        d.key = 9;
        add("align-ix-key", copy_picture, &indexed, d, 6);
        d.keyed = false;
        d.blend = Blend::average;
        add("align-ix-avg", copy_picture, &indexed, d, 6);
        d.blend = Blend::weighted;
        d = shade(d, 0, 255, 128, 64);
        add("align-ix-shade", copy_picture, &indexed, d, 6);
    }
    {
        Draw d = base_draw();
        d.dest_right = 5;
        d.dest_bottom = 3;
        d.x_step = 0xc000;
        d.y_step = 0xa000;
        add("scale-tc", scale_picture, &picture, d, 6);
        d = base_draw();
        d.x_step = 0x18000;
        d.keyed = true;
        d.key = 0x7c00;
        add("scale-tc-key", scale_picture, &picture, d, 6);
        d.keyed = false;
        d.x_step = 0x8000;
        d.blend = Blend::average;
        add("scale-tc-avg", scale_picture, &picture, d, 6);
        d.x_step = 0x10000;
        d.blend = Blend::weighted;
        d = shade(d, 16, 240, 8, 180);
        add("scale-tc-shade", scale_picture, &picture, d, 6);
        d = base_draw();
        d.dest_right = 5;
        d.x_step = 0xc000;
        d.y_step = 0x18000;
        add("scale-ix", scale_picture, &indexed, d, 6);
        d = base_draw();
        d.keyed = true;
        d.key = 1;
        d.blend = Blend::average;
        add("scale-ix-key", scale_picture, &indexed, d, 6);
        d = base_draw();
        d.dest_right = 3;
        d.x_step = 0x15555;
        d.blend = Blend::weighted;
        d = shade(d, 255, 0, 255, 0);
        add("scale-ix-shade", scale_picture, &indexed, d, 6);
    }
    {
        Draw d = base_draw();
        d.dest_right = 5;
        d.source_x = 3;
        d.x_step = 0x30000;
        add("scale-w1-copy", scale_picture, &thin, d, 6);
        d = base_draw();
        d.x_step = 0;
        d.blend = Blend::average;
        add("scale-w1-avg-other", scale_picture, &thin, d, 6);
        d = base_draw();
        d.dest_right = 5;
        d.blend = Blend::average;
        add("scale-w1-avg-8000", scale_picture, &dark, d, 6);
        d.dest_right = 4;
        d.blend = Blend::weighted;
        d = shade(d, 0, 255, 32, 200);
        add("scale-w1-shade-8000", scale_picture, &dark, d, 6);
        d = base_draw();
        d.dest_right = 3;
        d.x_step = 0;
        d.blend = Blend::weighted;
        d = shade(d, 64, 192, 16, 240);
        add("scale-w1-shade-other", scale_picture, &thin, d, 6);
        d = base_draw();
        d.dest_right = 6;
        d.dest_bottom = 1;
        d.blend = Blend::average;
        add("scale-w1-avg-8000-wide", scale_picture, &dark, d, 8);
        d.dest_right = 1;
        add("scale-w1-avg-8000-one", scale_picture, &dark, d, 6);
    }
    {
        Draw d = shade(base_draw(), 10, 250, 20, 200);
        d.source_right = 5;
        d.source_bottom = 3;
        d.dest_bottom = 3;
        d.dest_right = 6;
        add("runs-copy", copy_index_runs, &runs_pic, d, 8);
        d.blend = Blend::average;
        add("runs-avg", copy_index_runs, &runs_pic, d, 8);
        d.blend = Blend::weighted;
        add("runs-shade", copy_index_runs, &runs_pic, d, 8);
        d = base_draw();
        d.source_x = 2;
        d.source_right = 5;
        d.source_bottom = 3;
        d.dest_bottom = 3;
        add("runs-clip", copy_index_runs, &runs_pic, d, 8);
    }
    {
        Draw d = shade(base_draw(), 0, 255, 255, 0);
        d.source_right = 7;
        d.source_bottom = 3;
        d.dest_bottom = 3;
        d.dest_right = 8;
        add("pack-copy", copy_packed_rows, &pack_pic, d, 8);
        d.blend = Blend::average;
        add("pack-avg", copy_packed_rows, &pack_pic, d, 8);
        d.blend = Blend::weighted;
        add("pack-shade", copy_packed_rows, &pack_pic, d, 8);
        d = base_draw();
        d.source_x = 2;
        d.source_right = 7;
        d.source_bottom = 3;
        d.dest_bottom = 3;
        add("pack-clip", copy_packed_rows, &pack_pic, d, 8);
        d = base_draw();
        d.source_right = 6;
        d.source_bottom = 1;
        d.dest_bottom = 1;
        add("pack-odd", copy_packed_rows, &pack_odd, d, 8);
        d.dest_bottom = 2;
        d.dest_right = 6;
        d.blend = Blend::weighted;
        d = shade(d, 32, 220, 10, 180);
        add("pack-odd-shade", copy_packed_rows, &pack_odd, d, 8);
    }

    int weighed = 0;
    for (const Item& item : items) {
        const int height = (item.draw.dest_bottom > 2 ? item.draw.dest_bottom : 2) + 1;
        Frame frame(item.stride, height, item.stride);
        paint_background(frame);
        item.fn(frame, *item.picture, item.draw);
        check_pixels(item.name, frame.pixels(), frame.pixel_count());
        if (item.fn == copy_picture && item.picture == &picture && !item.draw.keyed &&
            item.draw.blend == Blend::weighted) {
            check_shares(item.name, picture, item.draw, item.stride);
            ++weighed;
        }
    }

    OA_CHECK(weighed == 1);

    Frame empty(4, 2);
    empty.pixels()[0] = 0x1234;
    copy_picture(empty, picture, Draw{});
    OA_CHECK(empty.pixels()[0] == 0x1234);
    scale_picture(empty, picture, Draw{});
    OA_CHECK(empty.pixels()[0] == 0x1234);

    Frame untouched(4, 2);
    paint_background(untouched);
    const uint16_t before = untouched.pixels()[0];
    scale_packed_rows(untouched, picture, base_draw());
    OA_CHECK(untouched.pixels()[0] == before);
    OA_CHECK(untouched.pixels()[7] == 0x39ce);
    return oa::test::check_exit_status();
}
