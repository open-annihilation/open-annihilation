// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The scale under the territory's labels: its frame, and one tick of its
// flames, against the cases recorded for them.

#include "capture_scale.hpp"
#include "capture_scale_cases.hpp"

#include "oa/test/check.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

using namespace oa::boneyards::kingdoms_ui_screens_by_meta;
using namespace oa::test::capture_scale;
using oa::boneyards::kingdoms_crusades::ColourPicture;
using oa::boneyards::kingdoms_crusades::IndexedPicture;
using oa::boneyards::kingdoms_crusades::Territory;

/// The territory of a case.
template <typename Case>
Territory of_case(const Case& c) {
    Territory territory;
    territory.activity_side = static_cast<int32_t>(c.scale_side);
    territory.activity_count = c.scale_count;
    territory.activity_scale = std::bit_cast<float>(c.scale_part);
    return territory;
}

/// Puts the bytes a case changed in one buffer over a picture, whose first
/// byte stands at `first` and whose rows are `stride` pixels apart there.
template <typename Changes, typename Case>
void apply(
    const Changes& changes,
    const Case& c,
    int8_t buffer,
    uint32_t first,
    uint32_t stride,
    ColourPicture& picture
) {
    for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& changed = changes[i];
        if (changed.buffer != buffer || changed.offset < first)
            continue;
        const uint32_t pixel = (changed.offset - first) / 2;
        const uint32_t shift = 8 * ((changed.offset - first) % 2);
        uint16_t& at = picture.pixels
                           [static_cast<std::size_t>(pixel / stride) *
                                static_cast<std::size_t>(picture.width) +
                            pixel % stride];
        at = static_cast<uint16_t>((at & ~(0xff << shift)) | changed.value << shift);
    }
}

void check_frame() {
    for (const ScaleFrameCase& c : scale_frame_cases) {
        const auto width = static_cast<int32_t>(c.window_width);
        const auto height = static_cast<int32_t>(c.window_height);
        const CaptureScale made = scale_picture(of_case(c), width, height);
        ColourPicture wanted{
            width, height, std::vector<uint16_t>(static_cast<std::size_t>(width) * height, 0xeeee)
        };
        apply(scale_frame_changes, c, scale_frame_pixels, 0, c.window_width, wanted);
        if (made.shown.pixels != wanted.pixels)
            std::fprintf(stderr, "%s\n", c.name);
        OA_CHECK(made.shown.pixels == wanted.pixels && made.flame.pixels == wanted.pixels);
    }
}

/// The numbers a case drew, in order.
struct Drawn {
    const ScaleFlameCall* next{};
    std::size_t count{};

    static int32_t draw(void* user) {
        auto& self = *static_cast<Drawn*>(user);
        ++self.count;
        return static_cast<int32_t>((self.next++)->result.offset);
    }
};

void check_flame() {
    constexpr uint32_t flame_offset = 0x40d, flame_stride = 156;
    for (const ScaleFlameCase& c : scale_flame_cases) {
        const auto width = static_cast<int32_t>(c.window_width);
        const auto height = static_cast<int32_t>(c.window_height);
        const std::size_t pixels = static_cast<std::size_t>(width) * height;
        // The cases began with these flames, under this mask.
        CaptureScale scale{{width, height, {}}, {width, height, {}}};
        IndexedPicture mask;
        mask.width = width;
        mask.height = height;
        for (int32_t y = 0; y < height; ++y)
            for (int32_t x = 0; x < width; ++x) {
                scale.flame.pixels.push_back(
                    static_cast<uint16_t>(0x8000 | ((x * 1103 + y * 2477 + 977) & 0x7fff))
                );
                mask.pixels.push_back(
                    static_cast<uint8_t>((x + y) % 5 == 0 ? 0xf6 : x * 37 + y * 59)
                );
            }
        scale.shown.pixels.assign(pixels, 0xeeee);
        for (std::size_t i = 0; i < 256; ++i)
            for (int channel = 0; channel < 3; ++channel)
                mask.palette[i][channel] =
                    static_cast<uint8_t>((c.scale_colours[i] >> (10 - 5 * channel) & 0x1f) << 3);
        CaptureScale wanted = scale;
        apply(scale_flame_changes, c, scale_flame_scale, flame_offset, flame_stride, wanted.flame);
        apply(scale_flame_changes, c, scale_flame_pixels, 0, c.window_width, wanted.shown);

        Drawn drawn{scale_flame_calls + c.first_call};
        burn_scale(scale, of_case(c), mask, Drawn::draw, &drawn);
        OA_CHECK(drawn.count == 8 * static_cast<std::size_t>((width - 6) * (height - 6)));
        if (scale.flame.pixels != wanted.flame.pixels || scale.shown.pixels != wanted.shown.pixels)
            std::fprintf(stderr, "%s\n", c.name);
        OA_CHECK(scale.flame.pixels == wanted.flame.pixels);
        OA_CHECK(scale.shown.pixels == wanted.shown.pixels);
    }
}

} // namespace

int main() {
    check_frame();
    check_flame();
    return oa::test::check_exit_status();
}
