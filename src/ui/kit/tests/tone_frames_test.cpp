// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The gallery of components, drawn once in each tone set on the classic
// look's synthetic font, at Compact, 640 by 480 points, 1x. Each picture's
// digest is stored here. The synthetic font's glyph for byte b is 2 + b % 4
// columns by 8 rows, as the other kit tests draw, so the picture does not
// depend on a game's fonts.

#include "oa/base/sha256.hpp"
#include "oa/formats/fnt.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/frontend_renderer.hpp"
#include "oa/ui/kit/gallery.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/theme.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace kit = oa::ui::kit;
namespace renderer = oa::ui::frontend_renderer;

/// The synthetic font of the other kit picture tests, for both roles.
kit::Fonts block_fonts() {
    renderer::TextFont font;
    font.font.nominal_height = 8;
    constexpr uint8_t ink_index = 1;
    for (int byte = 0; byte < 256; ++byte) {
        const auto width = static_cast<uint16_t>(2 + byte % 4);
        constexpr uint16_t height = 8;
        const auto count = static_cast<std::size_t>(width) * height;
        std::vector<uint8_t> pixels(count, ink_index);
        std::vector<uint8_t> coverage(count, 0);
        for (uint16_t y = 0; y < height; ++y)
            for (uint16_t x = 0; x < width; ++x)
                if ((static_cast<int>(x) + y + byte) % 3 != 0)
                    coverage[static_cast<std::size_t>(y) * width + x] = 1;
        font.font.glyphs[static_cast<std::size_t>(byte)] =
            oa::formats::fnt::Glyph{width, height, 0, 0, std::move(pixels), std::move(coverage)};
    }
    font.ink[ink_index] = static_cast<uint16_t>(renderer::blend_opaque);
    return {font, font, {}, {}};
}

/// Draws the gallery at Compact, 640 by 480, 1x, in the active tone set.
///
/// @param fonts the synthetic fonts
/// @return the picture's red, green and blue
renderer::Surface gallery_frame(const kit::Fonts& fonts) {
    const kit::Viewport viewport{640, 480, 1.0F, 100, {}};
    kit::Frame frame = kit::frame_of(viewport);
    frame.area.x = 0;
    frame.area.y = 0;
    const kit::GalleryModel model;
    const kit::GalleryLayout laid = kit::gallery_layout(model, frame, fonts);
    renderer::Surface surface;
    surface.width = static_cast<uint32_t>(frame.area.width);
    surface.height = static_cast<uint32_t>(frame.area.height);
    surface.rgb.assign(static_cast<std::size_t>(surface.width) * surface.height * 3U, 0);
    const kit::Canvas canvas{&surface, {0, 0, 1, {}}, &fonts, {}};
    kit::draw_gallery(canvas, laid);
    return surface;
}

/// The digest of a picture's pixels.
///
/// @param surface the picture
/// @return the digest, as hex
std::string digest_of(const renderer::Surface& surface) {
    const auto text = oa::base::sha256::to_hex(oa::base::sha256::digest_of(surface.rgb));
    return std::string(text.begin(), text.end());
}

/// One stored gallery picture.
struct StoredFrame {
    kit::ToneSet set{};        ///< the set it was drawn in
    std::string_view name{};   ///< as the message names it
    std::string_view digest{}; ///< sha256 of its red, green and blue
};

// A mismatch prints the digest the picture actually has.
constexpr std::array<StoredFrame, 3> kFrames{{
    {kit::ToneSet::total_annihilation,
     "total-annihilation",
     "8fe29783de168f8ffe84cb7b70fad681e00af30262014e65c51100000ccf2d8f"},
    {kit::ToneSet::kingdoms,
     "kingdoms",
     "def00b2d3591b032e0523ac38fd3cbab14176a074203db945846d1e663bc0c40"},
    {kit::ToneSet::neutral,
     "neutral",
     "050d08ed69fcca0415393f3e9c8d82c5976a429970f6d07b8196cd934a568040"},
}};

/// The header band's pixel is that set's band, and the picture matches the
/// stored digest. The three pictures are not the same.
void each_set_matches_its_frame() {
    const kit::Fonts fonts = block_fonts();
    std::array<std::string, 3> digests{};
    for (std::size_t index = 0; index < kFrames.size(); ++index) {
        const StoredFrame& stored = kFrames[index];
        const kit::ToneSetGuard guard{stored.set};
        const renderer::Surface surface = gallery_frame(fonts);
        const std::size_t at = (static_cast<std::size_t>(2) * surface.width + 2U) * 3U;
        OA_CHECK(surface.rgb.size() > at + 2);
        OA_CHECK(surface.rgb[at] == kit::colour::band.r);
        OA_CHECK(surface.rgb[at + 1] == kit::colour::band.g);
        OA_CHECK(surface.rgb[at + 2] == kit::colour::band.b);
        digests[index] = digest_of(surface);
        if (digests[index] != stored.digest)
            std::fprintf(
                stderr, "%s digest %s\n", std::string(stored.name).c_str(), digests[index].c_str()
            );
        OA_CHECK(digests[index] == stored.digest);
    }
    OA_CHECK(digests[0] != digests[1]);
    OA_CHECK(digests[1] != digests[2]);
    OA_CHECK(digests[0] != digests[2]);
    OA_CHECK(kit::active_tone_set() == kit::ToneSet::total_annihilation);
}

} // namespace

int main() {
    each_set_matches_its_frame();
    return oa::test::check_exit_status();
}
