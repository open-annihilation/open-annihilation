// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shared drawing code over a second, made-up record shape. Its surface
// keeps its fields in another order, with padding between them, and a pitch
// wider than its rows; its sprite and display likewise. Each draw runs on
// this game's records through the presenter's own functions and on the
// made-up records through the shared code, from the same pixels, and the
// results must agree. A 16-bit run carries a high byte the 8-bit run does
// not have, and must keep it.
#include "oa/present/blit.hpp"
#include "oa/present/display.hpp"
#include "oa/present/drawing/caption_layout.hpp"
#include "oa/present/drawing/copy.hpp"
#include "oa/present/drawing/health_shade.hpp"
#include "oa/present/drawing/radar.hpp"
#include "oa/present/scene/minimap_source.hpp"
#include "oa/present/drawing/display.hpp"
#include "oa/present/drawing/lines.hpp"
#include "oa/present/drawing/rle.hpp"
#include "oa/present/drawing/sprite.hpp"
#include "oa/present/drawing/surface.hpp"
#include "oa/present/game_text.hpp"
#include "oa/present/rle.hpp"
#include "oa/present/surface.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace {

namespace drawing = oa::present::drawing;

// A rectangle whose edges are named as the made-up records name them; the
// shared code reads x1, y1, x2, y2.
struct OddRect {
    int32_t x1{};
    int32_t y1{};
    int32_t x2{};
    int32_t y2{};
};

template <typename Pixel>
struct OddSurface {
    uint32_t marks{};
    int16_t hot_y{};
    uint8_t padding_a[6]{};
    int16_t hot_x{};
    int32_t clip_bottom{};
    int32_t clip_right{};
    uint8_t padding_b[3]{};
    int32_t clip_top{};
    int32_t clip_left{};
    Pixel* first_row{};
    int32_t columns{};
    uint8_t padding_c{};
    int32_t row_bytes{};
    int32_t rows{};
    int32_t memory_fields_written{};
};

template <typename Pixel>
struct OddSprite {
    uint8_t padding[5]{};
    void* plane{};
    uint8_t form{}; // 7: pixels; anything else: row commands
    Pixel transparent{};
    int16_t hot_y{};
    int16_t hot_x{};
    uint16_t rows{};
    uint8_t kids{};
    uint8_t blend_me{};
    uint16_t columns{};
};

template <typename Pixel>
struct OddDisplay {
    uint8_t padding[9]{};
    OddSurface<Pixel>* drawing_on{};
    int32_t presenting{};
    OddSurface<Pixel>* fallback{};
};

constexpr uint8_t odd_form_pixels = 7;
constexpr uint32_t odd_clear_forbidden = 0x10;

template <typename PixelType>
struct OddAccess {
    using Surface = OddSurface<PixelType>;
    using Sprite = OddSprite<PixelType>;
    using Display = OddDisplay<PixelType>;
    using Pixel = PixelType;
    using Rect = OddRect;

    static int32_t width(const Surface& s) noexcept { return s.columns; }

    static int32_t height(const Surface& s) noexcept { return s.rows; }

    static int32_t pitch(const Surface& s) noexcept { return s.row_bytes; }

    static Pixel* pixels(const Surface& s) noexcept { return s.first_row; }

    static OddRect clip(const Surface& s) noexcept {
        return {s.clip_left, s.clip_top, s.clip_right, s.clip_bottom};
    }

    static void set_clip(Surface& s, const OddRect& r) noexcept {
        s.clip_left = r.x1;
        s.clip_top = r.y1;
        s.clip_right = r.x2;
        s.clip_bottom = r.y2;
    }

    static int16_t origin_x(const Surface& s) noexcept { return s.hot_x; }

    static int16_t origin_y(const Surface& s) noexcept { return s.hot_y; }

    static drawing::Rows band(const Surface&) noexcept { return drawing::every_row(); }

    static void describe(
        Surface& s, int32_t w, int32_t h, int32_t p, Pixel* px, int16_t ox, int16_t oy
    ) noexcept {
        s.columns = w;
        s.rows = h;
        s.row_bytes = p;
        s.first_row = px;
        s.hot_x = ox;
        s.hot_y = oy;
        ++s.memory_fields_written;
    }

    static bool clear_allowed(const Surface& s) noexcept {
        return (s.marks & odd_clear_forbidden) == 0;
    }

    static int32_t width(const Sprite& s) noexcept { return s.columns; }

    static int32_t height(const Sprite& s) noexcept { return s.rows; }

    static int16_t origin_x(const Sprite& s) noexcept { return s.hot_x; }

    static int16_t origin_y(const Sprite& s) noexcept { return s.hot_y; }

    static Pixel key(const Sprite& s) noexcept { return s.transparent; }

    static bool raw(const Sprite& s) noexcept { return s.form == odd_form_pixels; }

    static int32_t child_count(const Sprite& s) noexcept { return s.kids; }

    static bool child_blended(const Sprite& s) noexcept { return s.blend_me != 0; }

    static const Sprite* child(const Sprite& s, int32_t index) noexcept {
        return static_cast<const Sprite* const*>(s.plane)[index];
    }

    static bool has_data(const Sprite& s) noexcept { return s.plane != nullptr; }

    static Pixel* pixels(const Sprite& s) noexcept { return static_cast<Pixel*>(s.plane); }

    static const uint8_t* row_commands(const Sprite& s) noexcept {
        return static_cast<const uint8_t*>(s.plane);
    }

    static int32_t use_active_surface(const Display& d) noexcept { return d.presenting; }

    static void set_use_active_surface(Display& d, int32_t use) noexcept { d.presenting = use; }

    static Surface* active_surface(const Display& d) noexcept { return d.drawing_on; }

    static void set_active_surface(Display& d, Surface* s) noexcept { d.drawing_on = s; }

    static const Surface* idle_surface(const Display& d) noexcept { return d.fallback; }
};

using Odd8 = OddAccess<uint8_t>;
using Odd16 = OddAccess<uint16_t>;

constexpr uint16_t high_byte = 0xA500;
constexpr int32_t padding_pixels = 3; // extra pixels at the end of each made-up row

// Pixels of one surface size in both shapes: this game's 8-bit surface,
// pitch equal to its width, and a made-up surface of the chosen pixel whose
// rows are padding_pixels wider.
template <typename Pixel>
struct Pair {
    std::vector<uint8_t> game_pixels;
    std::vector<Pixel> odd_pixels;
    oa::Surface game{};
    OddSurface<Pixel> odd{};

    Pair(int32_t width, int32_t height, uint8_t seed)
        : game_pixels(static_cast<size_t>(width) * height),
          odd_pixels(static_cast<size_t>(width + padding_pixels) * height) {
        for (size_t i = 0; i < game_pixels.size(); ++i) {
            game_pixels[i] = static_cast<uint8_t>(i * 7 + seed);
        }
        oa::present::init_surface(game, width, height, width, game_pixels.data());
        drawing::init_surface(
            OddAccess<Pixel>{},
            odd,
            width,
            height,
            static_cast<int32_t>((width + padding_pixels) * sizeof(Pixel)),
            odd_pixels.data()
        );
        for (int32_t y = 0; y < height; ++y) {
            for (int32_t x = 0; x < width + padding_pixels; ++x) {
                odd_pixels[static_cast<size_t>(y) * (width + padding_pixels) + x] =
                    x < width ? lift(game_pixels[static_cast<size_t>(y) * width + x]) : Pixel{0};
            }
        }
    }

    static Pixel lift(uint8_t value) noexcept {
        if constexpr (sizeof(Pixel) == 1) {
            return value;
        } else {
            return static_cast<Pixel>(high_byte | value);
        }
    }

    // Every pixel of the made-up surface is this game's pixel lifted, and the
    // padding is untouched. With `cleared`, a pixel this game's draw set to 0
    // may be 0 in the made-up surface too: a draw that stores 0 stores no
    // high byte.
    bool same(bool cleared = false) const {
        const int32_t width = game.width;
        for (int32_t y = 0; y < game.height; ++y) {
            for (int32_t x = 0; x < width + padding_pixels; ++x) {
                const Pixel want =
                    x < width ? lift(game_pixels[static_cast<size_t>(y) * width + x]) : Pixel{0};
                const Pixel got = odd_pixels[static_cast<size_t>(y) * (width + padding_pixels) + x];
                const bool zero = cleared && x < width && want == lift(0) && got == Pixel{0};
                if (got != want && !zero) {
                    return false;
                }
            }
        }
        return true;
    }
};

template <typename Pixel>
void check_surface_copies() {
    const OddAccess<Pixel> access{};
    const int32_t offsets[][2] = {{0, 0}, {3, 2}, {-4, -1}, {9, 7}, {-20, 0}, {11, 2}};
    for (const auto& offset : offsets) {
        Pair<Pixel> dst(12, 9, 1);
        const Pair<Pixel> src(7, 5, 90);
        oa::present::copy_surface_clipped(dst.game, src.game, offset[0], offset[1]);
        drawing::copy_surface_clipped(access, dst.odd, src.odd, offset[0], offset[1]);
        OA_CHECK(dst.same());

        Pair<Pixel> keyed(12, 9, 3);
        const uint8_t key = src.game_pixels[4];
        oa::present::copy_surface_keyed(keyed.game, src.game, offset[0], offset[1], key);
        drawing::copy_surface_keyed(
            access, keyed.odd, src.odd, offset[0], offset[1], Pair<Pixel>::lift(key)
        );
        OA_CHECK(keyed.same());
    }

    const OddRect odd_src{1, 1, 4, 3};
    const OddRect odd_dst{6, 4, 0, 0};
    const oa::Rect32 game_src{1, 1, 4, 3};
    const oa::Rect32 game_dst{6, 4, 0, 0};
    Pair<Pixel> dst(12, 9, 5);
    const Pair<Pixel> src(7, 5, 60);
    oa::present::copy_rect(dst.game, src.game, game_src, game_dst);
    drawing::copy_rect(access, dst.odd, src.odd, odd_src, odd_dst);
    OA_CHECK(dst.same());
    oa::present::blit_rect(&dst.game, src.game, game_src, oa::Rect32{0, 0, 0, 0});
    drawing::blit_rect(access, dst.odd, src.odd, odd_src, OddRect{0, 0, 0, 0});
    OA_CHECK(dst.same());
    const uint8_t key = src.game_pixels[9];
    oa::present::copy_rect_keyed(dst.game, src.game, game_src, oa::Rect32{2, 5, 0, 0}, key);
    drawing::copy_rect_keyed(
        access, dst.odd, src.odd, odd_src, OddRect{2, 5, 0, 0}, Pair<Pixel>::lift(key)
    );
    OA_CHECK(dst.same());

    // An empty rectangle copies nothing.
    oa::present::copy_rect(dst.game, src.game, oa::Rect32{3, 1, 2, 3}, game_dst);
    drawing::copy_rect(access, dst.odd, src.odd, OddRect{3, 1, 2, 3}, odd_dst);
    OA_CHECK(dst.same());

    // A tile of this game's size placed inside a larger surface.
    Pair<Pixel> big(40, 36, 2);
    std::vector<uint8_t> tile8(
        static_cast<size_t>(oa::present::tile_size) * oa::present::tile_size
    );
    std::vector<Pixel> tile(tile8.size());
    for (size_t i = 0; i < tile8.size(); ++i) {
        tile8[i] = static_cast<uint8_t>(i * 13);
        tile[i] = Pair<Pixel>::lift(tile8[i]);
    }
    oa::present::copy_tile(big.game, 5, 3, tile8.data());
    drawing::copy_tile(access, big.odd, 5, 3, tile.data(), oa::present::tile_size);
    OA_CHECK(big.same());
}

template <typename Pixel>
void check_surface_records() {
    const OddAccess<Pixel> access{};
    std::vector<Pixel> pixels(64);
    OddSurface<Pixel> surface{};
    surface.clip_left = 99;
    drawing::init_surface(access, surface, 6, 5, 20, pixels.data());
    OA_CHECK(surface.columns == 6);
    OA_CHECK(surface.rows == 5);
    OA_CHECK(surface.row_bytes == 20);
    OA_CHECK(surface.first_row == pixels.data());
    OA_CHECK(surface.hot_x == 0 && surface.hot_y == 0);
    OA_CHECK(surface.memory_fields_written == 1);
    OA_CHECK(surface.clip_left == 0 && surface.clip_top == 0);
    OA_CHECK(surface.clip_right == 5 && surface.clip_bottom == 4);

    drawing::set_surface_clip(access, surface, OddRect{1, 2, 3, 4});
    const OddRect clip = drawing::surface_clip(access, surface);
    OA_CHECK(clip.x1 == 1 && clip.y1 == 2 && clip.x2 == 3 && clip.y2 == 4);
    drawing::reset_clip(access, surface);
    OA_CHECK(surface.clip_right == 5 && surface.clip_bottom == 4 && surface.clip_left == 0);

    OddSprite<Pixel> sprite{};
    sprite.columns = 9;
    sprite.rows = 4;
    sprite.hot_x = -3;
    sprite.hot_y = 7;
    sprite.plane = pixels.data();
    drawing::surface_from_sprite(access, surface, sprite);
    OA_CHECK(surface.columns == 9);
    OA_CHECK(surface.rows == 4);
    OA_CHECK(surface.row_bytes == static_cast<int32_t>(9 * sizeof(Pixel)));
    OA_CHECK(surface.first_row == pixels.data());
    OA_CHECK(surface.hot_x == -3 && surface.hot_y == 7);
    OA_CHECK(surface.clip_right == 8 && surface.clip_bottom == 3);
    OA_CHECK(surface.memory_fields_written == 2);

    // Clearing fills pitch times height bytes, unless the record forbids it.
    for (auto& pixel : pixels) {
        pixel = 1;
    }
    drawing::init_surface(
        access, surface, 3, 2, static_cast<int32_t>(4 * sizeof(Pixel)), pixels.data()
    );
    const Pixel color = Pair<Pixel>::lift(0x5C);
    OA_CHECK(drawing::clear_surface(access, surface, color) == 1);
    for (size_t i = 0; i < pixels.size(); ++i) {
        OA_CHECK(pixels[i] == (i < 8 ? color : Pixel{1}));
    }
    surface.marks = odd_clear_forbidden;
    OA_CHECK(drawing::clear_surface(access, surface, Pixel{2}) == 0);
    OA_CHECK(pixels[0] == color);

    // A surface with no rows to fill, or a pitch that is not positive, is
    // left alone and still counts as cleared.
    surface.marks = 0;
    surface.row_bytes = -static_cast<int32_t>(4 * sizeof(Pixel));
    OA_CHECK(drawing::clear_surface(access, surface, Pixel{3}) == 1);
    surface.row_bytes = static_cast<int32_t>(4 * sizeof(Pixel));
    surface.rows = 0;
    OA_CHECK(drawing::clear_surface(access, surface, Pixel{3}) == 1);
    for (size_t i = 0; i < pixels.size(); ++i) {
        OA_CHECK(pixels[i] == (i < 8 ? color : Pixel{1}));
    }
}

// The presenter's own entry points reach the shared code with its records.
void check_game_entry_points() {
    std::vector<uint8_t> pixels(64, 1);
    oa::Surface surface{};
    oa::present::init_surface(surface, 6, 5, 8, pixels.data());
    oa::present::set_surface_clip(surface, oa::Rect32{1, 2, 3, 4});
    const oa::Rect32 clip = oa::present::surface_clip(surface);
    OA_CHECK(clip.x1 == 1 && clip.y1 == 2 && clip.x2 == 3 && clip.y2 == 4);
    oa::present::reset_clip(surface);
    OA_CHECK(surface.clip.x1 == 0 && surface.clip.y1 == 0);
    OA_CHECK(surface.clip.x2 == 5 && surface.clip.y2 == 4);

    oa::Sprite sprite{};
    sprite.width = 9;
    sprite.height = 4;
    sprite.origin_x = -3;
    sprite.origin_y = 7;
    sprite.data = pixels.data() + 2;
    oa::Surface view{};
    view.flags = OA_SURFACE_FLAG_BANDED | OA_SURFACE_FLAG_CLEARED_ON_INIT;
    oa::present::surface_from_sprite(view, sprite);
    OA_CHECK(view.width == 9 && view.height == 4 && view.pitch == 9);
    OA_CHECK(view.pixels == pixels.data() + 2);
    OA_CHECK(view.origin_x == -3 && view.origin_y == 7);
    OA_CHECK(view.clip.x2 == 8 && view.clip.y2 == 3);
    OA_CHECK(view.flags == OA_SURFACE_FLAG_MEMORY);
    OA_CHECK(view.reserved_after_pixels == OA_SURFACE_RESERVED_AFTER_PIXELS_INIT);
    OA_CHECK(view.reserved_before_origin == OA_SURFACE_RESERVED_BEFORE_ORIGIN_INIT);

    // With no display bound there is nothing to unlock.
    oa::present::bind_display(nullptr);
    OA_CHECK(oa::present::unlock_display_surface() == 0);
    oa::present::DisplayContext display{};
    oa::present::bind_display(&display);
    OA_CHECK(oa::present::unlock_display_surface() == 1);
    oa::present::bind_display(nullptr);
}

template <typename Pixel>
void check_display_records() {
    const OddAccess<Pixel> access{};
    std::vector<Pixel> active_pixels(4);
    std::vector<Pixel> idle_pixels(4);
    OddSurface<Pixel> active{};
    OddSurface<Pixel> idle{};
    drawing::init_surface(
        access, active, 2, 2, static_cast<int32_t>(2 * sizeof(Pixel)), active_pixels.data()
    );
    drawing::init_surface(
        access, idle, 2, 1, static_cast<int32_t>(4 * sizeof(Pixel)), idle_pixels.data()
    );
    OddDisplay<Pixel> display{};

    // Not drawing on the active surface and no idle surface: nothing is copied.
    OddSurface<Pixel> out{};
    out.columns = 77;
    OA_CHECK(drawing::lock_display_surface(access, display, out) == 1);
    OA_CHECK(out.columns == 77);

    display.fallback = &idle;
    OA_CHECK(drawing::lock_display_surface(access, display, out) == 1);
    OA_CHECK(out.first_row == idle_pixels.data() && out.rows == 1);

    drawing::set_active_surface(access, display, &active);
    OA_CHECK(display.presenting == 1 && display.drawing_on == &active);
    OA_CHECK(drawing::lock_display_surface(access, display, out) == 1);
    OA_CHECK(out.first_row == active_pixels.data() && out.rows == 2);
    OA_CHECK(drawing::unlock_display_surface() == 1);

    // A null target draws on the locked copy of the display's target.
    drawing::with_target(
        access, &display, static_cast<OddSurface<Pixel>*>(nullptr), [](OddSurface<Pixel>& target) {
            target.first_row[3] = Pixel{9};
        }
    );
    OA_CHECK(active_pixels[3] == Pixel{9});
    drawing::with_target(
        access,
        static_cast<const OddDisplay<Pixel>*>(nullptr),
        static_cast<OddSurface<Pixel>*>(nullptr),
        [](OddSurface<Pixel>&) { OA_CHECK(false); }
    );
}

// A sprite in both shapes from the same 8-bit pixels.
template <typename Pixel>
struct SpritePair {
    std::vector<uint8_t> game_pixels;
    std::vector<Pixel> odd_pixels;
    oa::Sprite game{};
    OddSprite<Pixel> odd{};

    SpritePair(uint16_t width, uint16_t height, int16_t hot_x, int16_t hot_y, uint8_t key)
        : game_pixels(static_cast<size_t>(width) * height), odd_pixels(game_pixels.size()) {
        for (size_t i = 0; i < game_pixels.size(); ++i) {
            game_pixels[i] = static_cast<uint8_t>((i * 5) % 11 == 0 ? key : i * 3 + 0x50);
            odd_pixels[i] = Pair<Pixel>::lift(game_pixels[i]);
        }
        game.width = width;
        game.height = height;
        game.origin_x = hot_x;
        game.origin_y = hot_y;
        game.key = key;
        game.encoding = OA_SPRITE_RAW;
        game.data = game_pixels.data();
        odd.columns = width;
        odd.rows = height;
        odd.hot_x = hot_x;
        odd.hot_y = hot_y;
        odd.transparent = Pair<Pixel>::lift(key);
        odd.form = odd_form_pixels;
        odd.plane = odd_pixels.data();
    }
};

void check_wide_sprite_draws() {
    const Odd16 access{};
    const int32_t places[][2] = {{4, 3}, {-1, -2}, {10, 8}, {0, 6}};
    for (const auto& place : places) {
        Pair<uint16_t> target(11, 9, 4);
        target.game.clip = oa::Rect32{1, 1, 9, 7};
        target.odd.clip_left = 1;
        target.odd.clip_top = 1;
        target.odd.clip_right = 9;
        target.odd.clip_bottom = 7;
        const SpritePair<uint16_t> sprite(5, 4, 2, 1, 0x50);
        for (int32_t phase = 0; phase < 2; ++phase) {
            oa::present::erase_sprite_dithered(
                &target.game, &sprite.game, place[0], place[1], phase
            );
            drawing::erase_sprite_dithered(
                access, target.odd, &sprite.odd, place[0], place[1], phase
            );
            OA_CHECK(target.same(true));
        }
    }
}

void check_palette_sprite_draws() {
    const Odd8 access{};
    std::vector<uint8_t> alpha(256 * 256);
    std::vector<uint8_t> light(256 * 256);
    std::vector<uint8_t> gray(256);
    for (size_t i = 0; i < alpha.size(); ++i) {
        alpha[i] = static_cast<uint8_t>((i >> 8) ^ (i * 3));
        light[i] = static_cast<uint8_t>(i * 11 + (i >> 8));
    }
    for (size_t i = 0; i < gray.size(); ++i) {
        gray[i] = static_cast<uint8_t>(255 - i);
    }
    oa::present::DisplayContext display{};
    display.flags = oa::present::display_flag_alpha_table | oa::present::display_flag_light_table |
                    oa::present::display_flag_gray_table;
    display.alpha_table = alpha.data();
    display.light_table = light.data();
    display.gray_table = gray.data();
    oa::present::bind_display(&display);

    // Row-command copies of the sprites, encoded once from the same pixels.
    const int32_t places[][2] = {{4, 3}, {-1, -2}, {10, 8}, {0, 6}, {30, 30}};
    for (const auto& place : places) {
        const int32_t x = place[0];
        const int32_t y = place[1];
        SpritePair<uint8_t> raw(5, 4, 2, 1, 0x50);
        // A shadow sprite's pixels select light rows from the ramp up.
        SpritePair<uint8_t> ramp(5, 4, 1, 2, 0x4E);
        for (auto* pixels : {&ramp.game_pixels, &ramp.odd_pixels}) {
            for (auto& pixel : *pixels) {
                pixel = static_cast<uint8_t>(pixel == 0x4E ? 0x4E : 0x4F + (pixel & 0x1F));
            }
        }

        oa::present::RleEncoder encoder{};
        std::vector<uint8_t> stream(
            static_cast<size_t>(oa::present::encode_rle_sprite(encoder, nullptr, raw.game))
        );
        OA_CHECK(
            oa::present::encode_rle_sprite(encoder, stream.data(), raw.game) ==
            static_cast<int32_t>(stream.size())
        );
        std::vector<uint8_t> odd_stream(stream.size());
        OA_CHECK(
            drawing::encode_rle_sprite(access, encoder, odd_stream.data(), raw.odd) ==
            static_cast<int32_t>(stream.size())
        );
        OA_CHECK(odd_stream == stream);
        oa::Sprite rows_game = raw.game;
        rows_game.encoding = OA_SPRITE_ROW_RLE;
        rows_game.data = stream.data();
        OddSprite<uint8_t> rows_odd = raw.odd;
        rows_odd.form = 1;
        rows_odd.plane = odd_stream.data();

        // A composite of a plain child and a blended child.
        oa::Sprite blended_child = raw.game;
        blended_child.child_draw_mode = 1;
        const oa::Sprite* game_children[] = {&rows_game, &blended_child};
        oa::Sprite composite_game{};
        composite_game.child_count = 2;
        composite_game.data = game_children;
        OddSprite<uint8_t> odd_blended_child = raw.odd;
        odd_blended_child.blend_me = 1;
        const OddSprite<uint8_t>* odd_children[] = {&rows_odd, &odd_blended_child};
        OddSprite<uint8_t> composite_odd{};
        composite_odd.form = odd_form_pixels;
        composite_odd.kids = 2;
        composite_odd.plane = odd_children;

        const oa::Sprite* game_sprites[] = {&raw.game, &rows_game, &composite_game};
        const OddSprite<uint8_t>* odd_sprites[] = {&raw.odd, &rows_odd, &composite_odd};
        for (size_t which = 0; which < 3; ++which) {
            Pair<uint8_t> target(11, 9, 4);
            target.game.clip = oa::Rect32{1, 1, 9, 7};
            drawing::set_surface_clip(access, target.odd, OddRect{1, 1, 9, 7});
            const oa::Sprite* game = game_sprites[which];
            const OddSprite<uint8_t>* odd = odd_sprites[which];

            oa::present::draw_sprite(&target.game, game, x, y);
            drawing::draw_sprite(access, target.odd, odd, x, y, alpha.data());
            OA_CHECK(target.same());
            oa::present::draw_sprite_opaque(&target.game, game, x + 1, y);
            drawing::draw_sprite_opaque(access, target.odd, odd, x + 1, y, alpha.data());
            OA_CHECK(target.same());
            oa::present::draw_sprite_blended(&target.game, game, x, y + 1);
            drawing::draw_sprite_blended(access, target.odd, odd, x, y + 1, alpha.data());
            OA_CHECK(target.same());
            oa::present::draw_sprite_lit(&target.game, game, x - 1, y, 3);
            drawing::draw_sprite_lit(
                access, target.odd, odd, x - 1, y, 3, light.data(), alpha.data()
            );
            OA_CHECK(target.same());
            oa::present::draw_sprite_gray(&target.game, game, x, y - 1);
            drawing::draw_sprite_gray(access, target.odd, odd, x, y - 1, gray.data());
            OA_CHECK(target.same());
        }

        Pair<uint8_t> shadowed(11, 9, 6);
        oa::Sprite ramp_rows = ramp.game;
        std::vector<uint8_t> ramp_stream(
            static_cast<size_t>(oa::present::encode_rle_sprite(encoder, nullptr, ramp.game))
        );
        oa::present::encode_rle_sprite(encoder, ramp_stream.data(), ramp.game);
        ramp_rows.encoding = OA_SPRITE_ROW_RLE;
        ramp_rows.data = ramp_stream.data();
        OddSprite<uint8_t> odd_ramp_rows = ramp.odd;
        odd_ramp_rows.form = 1;
        odd_ramp_rows.plane = ramp_stream.data();
        oa::present::draw_sprite_shadow(&shadowed.game, &ramp.game, x, y);
        drawing::draw_sprite_shadow(
            access, shadowed.odd, &ramp.odd, x, y, light.data(), oa::present::shade_ramp_base
        );
        OA_CHECK(shadowed.same());
        oa::present::draw_sprite_shadow(&shadowed.game, &ramp_rows, x + 2, y + 1);
        drawing::draw_sprite_shadow(
            access,
            shadowed.odd,
            &odd_ramp_rows,
            x + 2,
            y + 1,
            light.data(),
            oa::present::shade_ramp_base
        );
        OA_CHECK(shadowed.same());
    }
    oa::present::bind_display(nullptr);
}

// The leaf flag draws a composite from its own data, and a form the caller
// draws itself goes to its draw with the placed rectangles.
void check_leaf_and_other_form() {
    const Odd8 access{};
    Pair<uint8_t> target(8, 6, 1);
    const Pair<uint8_t> before(8, 6, 1);
    SpritePair<uint8_t> raw(3, 2, 0, 0, 0x50);
    const OddSprite<uint8_t>* children[] = {&raw.odd};
    OddSprite<uint8_t> composite = raw.odd;
    composite.kids = 1;
    composite.plane = children;
    composite.form = 2;

    int32_t other_calls = 0;
    OddRect seen_dst{};
    OddRect seen_src{};
    auto other = [&](OddSurface<uint8_t>&,
                     const OddSprite<uint8_t>& sprite,
                     const OddRect& dst,
                     const OddRect& src) {
        ++other_calls;
        seen_dst = dst;
        seen_src = src;
        return sprite.form == 2;
    };
    drawing::draw_sprite(access, target.odd, &composite, 2, 1, nullptr, true, other);
    OA_CHECK(other_calls == 1);
    OA_CHECK(seen_dst.x1 == 2 && seen_dst.y1 == 1 && seen_dst.x2 == 4 && seen_dst.y2 == 2);
    OA_CHECK(seen_src.x1 == 0 && seen_src.y1 == 0 && seen_src.x2 == 2 && seen_src.y2 == 1);
    OA_CHECK(target.odd_pixels == before.odd_pixels);

    // Without the leaf flag the child is drawn, and the other-form draw is not asked.
    drawing::draw_sprite(access, target.odd, &composite, 2, 1, nullptr, false, other);
    OA_CHECK(other_calls == 1);
    OA_CHECK(target.odd_pixels != before.odd_pixels);
}

// The presenter's band trim and its display target, through its own entry
// points: a sprite reaching the band's end row stops one row short of it, a
// null target clears the back buffer, and after set_active_surface the active
// surface instead.
void check_band_and_display_target() {
    std::vector<uint8_t> pixels(8 * 6, 1);
    oa::Surface surface{};
    oa::present::init_surface(surface, 8, 6, 8, pixels.data());
    oa::present::set_surface_band(surface, 1, 4);
    oa::Rect32 src{0, 0, 2, 3};
    oa::Rect32 dst{2, 1, 4, 4};
    oa::present::trim_to_surface(src, dst, surface);
    OA_CHECK(dst.x1 == 2 && dst.y1 == 1 && dst.x2 == 4 && dst.y2 == 3);
    OA_CHECK(src.x1 == 0 && src.y1 == 0 && src.x2 == 2 && src.y2 == 2);
    src = oa::Rect32{0, 0, 2, 3};
    dst = oa::Rect32{2, -1, 4, 2};
    oa::present::trim_to_surface(src, dst, surface);
    OA_CHECK(dst.x1 == 2 && dst.y1 == 1 && dst.x2 == 4 && dst.y2 == 2);
    OA_CHECK(src.x1 == 0 && src.y1 == 2 && src.x2 == 2 && src.y2 == 3);

    oa::present::DisplayContext display{};
    std::vector<uint8_t> back(4 * 3, 7);
    std::vector<uint8_t> front(4 * 3, 7);
    oa::present::init_surface(display.back_buffer, 4, 3, 4, back.data());
    oa::Surface active{};
    oa::present::init_surface(active, 4, 3, 4, front.data());
    oa::present::bind_display(&display);
    OA_CHECK(oa::present::clear_surface(nullptr, 0x2A) == 1);
    for (size_t i = 0; i < back.size(); ++i) {
        OA_CHECK(back[i] == 0x2A && front[i] == 7);
    }
    oa::present::set_active_surface(&active);
    OA_CHECK(display.use_active_surface == 1 && display.active_surface == &active);
    OA_CHECK(oa::present::clear_surface(nullptr, 0x3B) == 1);
    for (size_t i = 0; i < back.size(); ++i) {
        OA_CHECK(back[i] == 0x2A && front[i] == 0x3B);
    }
    oa::present::bind_display(nullptr);
}

void check_caption_layout() {
    // Alignment along one axis.
    OA_CHECK(drawing::resolve_span_align(true, true) == drawing::SpanAlign::near);
    OA_CHECK(drawing::resolve_span_align(true, false) == drawing::SpanAlign::near);
    OA_CHECK(drawing::resolve_span_align(false, true) == drawing::SpanAlign::far);
    OA_CHECK(drawing::resolve_span_align(false, false) == drawing::SpanAlign::centre);
    OA_CHECK(drawing::align_span(10, 40, 12, drawing::SpanAlign::near) == 10);
    OA_CHECK(drawing::align_span(10, 40, 12, drawing::SpanAlign::centre) == 24);
    OA_CHECK(drawing::align_span(10, 40, 12, drawing::SpanAlign::far) == 38);
    OA_CHECK(drawing::align_span(10, 8, 12, drawing::SpanAlign::far, false) == 6);
    OA_CHECK(drawing::align_span(10, 8, 12, drawing::SpanAlign::far, true) == 10);
    OA_CHECK(drawing::align_span(10, 8, 12, drawing::SpanAlign::centre, true) == 8);

    // TA 1-bit FNT glyph source: height at byte 0, first code at byte 3,
    // 16-bit glyph offsets from byte 4.
    std::array<uint8_t, 32> fnt{};
    fnt[0] = 9;
    fnt[3] = 'A';
    // Glyph 'A' at offset 16 (width 5), 'B' absent (0), 'C' at offset 18 (width 7).
    fnt[4] = 16;
    fnt[8] = 18;
    fnt[16] = 5;
    fnt[18] = 7;
    const oa::present::FntGlyphSource fnt_source{fnt.data()};
    const auto fnt_extent = drawing::measure_caption(fnt_source, "@ABC\nA", '\n');
    OA_CHECK(fnt_extent.width == 12 && fnt_extent.height == 9);
    OA_CHECK(oa::present::measure_text_width(fnt.data(), "@ABC\nA") == 12);
    OA_CHECK(drawing::measure_caption(fnt_source, "AC").width == 12);

    // Wrappable glyph source with kerning and distinct line spacing.
    struct MockSource {
        int32_t advance_at(const char* at, bool include_end) const {
            const int32_t base = *at == ' ' ? 2 : 4;
            const int32_t pair = (include_end || at[1] != '\0') && *at == 'A' && at[1] == 'B' ? -1
                                 : (include_end && *at == 'B' && at[1] == '\0')               ? 2
                                                                                              : 0;
            return base + pair;
        }

        int32_t wrap_advance_at(const char* at) const {
            if (*at == '\n')
                return 0;
            return *at == ' ' ? 2 : 4;
        }

        int32_t line_height() const noexcept { return 6; }

        int32_t wrapped_line_spacing() const noexcept { return 9; }
    };

    static_assert(drawing::WrappableGlyphSource<MockSource>);
    const MockSource source{};

    const auto measured = drawing::measure_caption(source, "AB");
    OA_CHECK(measured.width == 7 && measured.height == 6);
    const auto fitted = drawing::fit_caption_line(source, "AB\nC", 10, true);
    OA_CHECK(*fitted.end == '\n' && fitted.count == 2 && fitted.width == 7);
    const auto fitted_end = drawing::fit_caption_line(source, "AB", 10, true);
    OA_CHECK(*fitted_end.end == '\0' && fitted_end.count == 2 && fitted_end.width == 9);
    const auto overflow = drawing::fit_caption_line(source, "AB", 8, true);
    OA_CHECK(*overflow.end == '\0' && overflow.count == 1 && overflow.width == 8);

    std::string empty;
    OA_CHECK(drawing::wrap_caption_in_place(source, 0, empty.data()) == 0);
    OA_CHECK(drawing::wrap_caption_in_place(source, 10, nullptr) == 0);
    OA_CHECK(drawing::wrap_caption_in_place(source, 10, empty.data()) == 1);
    std::string too_wide = "ABCD";
    OA_CHECK(drawing::wrap_caption_in_place(source, 10, too_wide.data()) == 0);
    std::string words = "AA BB\nCC";
    OA_CHECK(drawing::wrap_caption_in_place(source, 11, words.data()) == 3);
    OA_CHECK(words == "AA\nBB\nCC");
    OA_CHECK(drawing::wrapped_caption_height(1, 6, 9) == 6);
    OA_CHECK(drawing::wrapped_caption_height(3, 6, 9) == 24);
    OA_CHECK(drawing::wrapped_caption_height(0, 6, 9) == -3);

    struct Emitted {
        int32_t x{};
        int32_t y{};
        std::string text{};
    };

    std::vector<Emitted> lines;
    const drawing::CaptionBoxStyle style{drawing::SpanAlign::far, drawing::SpanAlign::near, true};
    drawing::layout_caption_box(
        source,
        5,
        2,
        11,
        20,
        "AA BB",
        style,
        [&](int32_t col, int32_t row, const char* line, int32_t count) {
            lines.push_back({col, row, std::string(line, static_cast<std::size_t>(count))});
        }
    );
    OA_CHECK(lines.size() == 2);
    OA_CHECK(lines[0].x == 8 && lines[0].y == 2 && lines[0].text == "AA");
    OA_CHECK(lines[1].x == 6 && lines[1].y == 11 && lines[1].text == "BB");

    // Positioned glyph runs: prefix fit, tail fit and line-broken rows.
    const std::string_view phrase = "ab cd";
    const std::array<drawing::GlyphEnd, 5> glyphs{{
        {0, 1, 3},
        {1, 1, 6},
        {2, 1, 8},
        {3, 1, 11},
        {4, 1, 14},
    }};
    OA_CHECK(drawing::fit_glyph_prefix(glyphs, 7) == 2);
    OA_CHECK(drawing::fit_glyph_prefix(glyphs, 14) == 5);
    OA_CHECK(drawing::fit_glyph_prefix(glyphs, 2) == 0);
    OA_CHECK(drawing::fit_glyph_tail({}, 10) == 0);
    OA_CHECK(drawing::fit_glyph_tail(glyphs, 14) == 0);
    OA_CHECK(drawing::fit_glyph_tail(glyphs, 6) == 3);
    OA_CHECK(drawing::fit_glyph_tail(glyphs, 1) == 4);
    std::vector<std::string_view> rows;
    drawing::wrap_glyph_rows(phrase, glyphs, 8, [&](const drawing::CaptionRow& row) {
        rows.push_back(phrase.substr(row.offset, row.bytes));
    });
    OA_CHECK(rows.size() == 2 && rows[0] == "ab" && rows[1] == "cd");
}

/// Checks the shared lines on 16-bit samples: a fill and an XOR line keep
/// the high byte of each sample.
void check_lines_wide() {
    std::array<uint16_t, 48> pixels{};
    pixels.fill(0xEE00);
    const drawing::Plane<uint16_t> plane{pixels.data(), 16, 8, 6};
    drawing::fill_line(plane, drawing::every_row(), 0, 0, 4, 4, uint16_t(0x5AA5));
    for (int32_t i = 0; i <= 4; ++i)
        OA_CHECK(pixels[size_t(i) * 8 + size_t(i)] == 0x5AA5);
    drawing::xor_line(plane, 8, 6, 1, 2, 5, 2, uint16_t(0xFF00));
    for (int32_t x = 1; x <= 5; ++x)
        OA_CHECK(pixels[2 * 8 + size_t(x)] == (x == 2 ? 0xA5A5 : 0x1100));
}

/// Checks the behaviours the shared lines add beyond the two games'
/// recorded pictures: a band limits a fill to its rows, and a table policy
/// reads the row it is given.
void check_lines_representative() {
    std::array<uint8_t, 60> banded{};
    banded.fill(0xEE);
    const drawing::Plane<uint8_t> band_plane{banded.data(), 10, 8, 6};
    drawing::fill_line(band_plane, drawing::Rows{1, 2}, 0, 0, 4, 4, uint8_t(0x5A));
    OA_CHECK(banded[11] == 0x5A && banded[0] == 0xEE && banded[22] == 0xEE);

    std::array<uint8_t, 512> table{};
    for (int32_t i = 0; i < 512; ++i)
        table[size_t(i)] = static_cast<uint8_t>((i % 256) + (i / 256));
    std::array<uint8_t, 60> pixels{};
    pixels.fill(0x10);
    const drawing::Plane<uint8_t> plane{pixels.data(), 10, 8, 6};
    drawing::remap_line(plane, 1, 1, 3, 1, drawing::TableRow{table.data(), 1});
    OA_CHECK(pixels[11] == 0x11 && pixels[13] == 0x11 && pixels[14] == 0x10);
}

void check_radar_compositor() {
    // A source whose picture and colours the compositor asks for.
    struct FakeMap {
        std::array<uint8_t, 8> indices{1, 2, 3, 4, 5, 6, 7, 8};
        int32_t asked_width{};
        int32_t asked_height{};
    };

    FakeMap fake;
    oa::present::scene::MinimapSource source;
    source.context = &fake;
    source.picture = [](void* context, int32_t width, int32_t height) {
        auto& map = *static_cast<FakeMap*>(context);
        map.asked_width = width;
        map.asked_height = height;
        return oa::present::scene::MinimapPicture{map.indices, 4, 2, 4};
    };
    source.unexplored = 7;
    source.empty = 9;
    source.shot = 20;

    // The sight sampling colours a never-seen cell with the source's
    // unexplored index (7), an explored cell in sight with its picture
    // pixel and an explored cell out of sight greyed.
    const std::array<uint16_t, 4> mapped_cells{1, 1, 0, 0};
    const std::array<uint8_t, 4> coverage{1, 0, 0, 0};
    std::array<uint8_t, 256> grey{};
    for (std::size_t i = 0; i < grey.size(); ++i)
        grey[i] = static_cast<uint8_t>(i + 100);
    std::array<uint8_t, 4> sighted{};
    drawing::map_radar_picture(
        sighted.data(),
        4,
        fake.indices.data(),
        4,
        4,
        1,
        4,
        1,
        1,
        source,
        mapped_cells.data(),
        coverage.data(),
        grey.data()
    );
    OA_CHECK(sighted[0] == 1 && sighted[1] == 102 && sighted[2] == 7 && sighted[3] == 7);

    // The compositor asks the source for a picture of the panel's size, fits
    // it and hands both to the scaling step. This picture is not square, so
    // the map's proportions (1 to 4) do not matter.
    int32_t scaled = 0;
    auto fit = drawing::place_radar_picture(
        source,
        10,
        40,
        6,
        4,
        [&](const oa::present::scene::MinimapPicture& picture,
            const drawing::RadarFit& shown,
            const drawing::RadarFit& placed) {
            ++scaled;
            OA_CHECK(picture.indices.data() == fake.indices.data() && picture.stride == 4);
            OA_CHECK(shown.width == 4 && shown.height == 2);
            OA_CHECK(placed.y == 0 && placed.width == 6 && placed.height == 3);
        }
    );
    OA_CHECK(fake.asked_width == 6 && fake.asked_height == 4 && scaled == 1);
    OA_CHECK(fit.x == 0 && fit.y == 0 && fit.width == 6 && fit.height == 3);

    // A square picture shows the map as far as the map's proportions reach.
    source.picture = [](void* context, int32_t, int32_t) {
        auto& map = *static_cast<FakeMap*>(context);
        return oa::present::scene::MinimapPicture{std::span{map.indices}.first(4), 2, 2, 2};
    };
    fit = drawing::place_radar_picture(
        source, 10, 20, 8, 8, [](const auto&, const drawing::RadarFit& shown, const auto&) {
            OA_CHECK(shown.width == 1 && shown.height == 2);
        }
    );
    OA_CHECK(fit.x == 2 && fit.y == 0 && fit.width == 4 && fit.height == 8);

    // With no picture the map's own size is fitted.
    source.picture = [](void*, int32_t, int32_t) { return oa::present::scene::MinimapPicture{}; };
    fit = drawing::place_radar_picture(
        source,
        40,
        10,
        8,
        8,
        [](const oa::present::scene::MinimapPicture& picture,
           const drawing::RadarFit& shown,
           const auto&) {
            OA_CHECK(picture.indices.empty());
            OA_CHECK(shown.x == 0 && shown.y == 0 && shown.width == 40 && shown.height == 10);
        }
    );
    OA_CHECK(fit.x == 0 && fit.y == 3 && fit.width == 8 && fit.height == 2);

    // The view box projects the camera's corner and its span.
    const auto box = drawing::radar_view_box(32, 16, 2, 1, 16, 6, 3, 96, 48, 10, 20, 1, 2);
    OA_CHECK(box.x == 13 && box.y == 23 && box.width == 2 && box.height == 1);

    // A turned view's ground is projected corner by corner, onto a picture
    // of 60 by 30 at 10,20 over a map of 600 by 300.
    using Corners = std::array<std::array<float, 2>, 4>;
    const auto outline = [](const Corners& corners) {
        return drawing::radar_view_outline(corners, 60, 30, 600, 300, 10, 20);
    };
    const auto diamond = outline({{{300, 50}, {400, 150}, {300, 250}, {200, 150}}});
    OA_CHECK(diamond.count == 4);
    OA_CHECK((diamond.points[0] == drawing::RadarPoint{40, 25}));
    OA_CHECK((diamond.points[1] == drawing::RadarPoint{50, 35}));
    OA_CHECK((diamond.points[2] == drawing::RadarPoint{40, 45}));
    OA_CHECK((diamond.points[3] == drawing::RadarPoint{30, 35}));
    // What lies past the map is cut off along the picture's edges.
    const auto cut = outline({{{0, -100}, {100, 0}, {0, 100}, {-100, 0}}});
    OA_CHECK(cut.count >= 3);
    for (std::size_t i = 0; i < cut.count; ++i) {
        const auto& at = cut.points[i];
        OA_CHECK(at.x >= 10 && at.y >= 20 && (at.x - 10) + (at.y - 20) <= 10);
    }
    // A view of more than the map is marked along the last pixels inside.
    const auto whole = outline({{{300, -900}, {1500, 150}, {300, 1200}, {-900, 150}}});
    OA_CHECK(whole.count >= 4);
    for (std::size_t i = 0; i < whole.count; ++i) {
        const auto& at = whole.points[i];
        OA_CHECK((at.x == 10 || at.x == 69) && (at.y == 20 || at.y == 49));
    }
    OA_CHECK(outline({{{700, 0}, {800, 0}, {800, 100}, {700, 100}}}).count == 0);

    // Composing over a mapped picture copies it, plots the visible contact
    // and then draws shots in the source's shot index; composing apart
    // from it fills with the source's empty index.
    struct Contact {
        int32_t x{};
        bool visible{};
    };

    const std::array<Contact, 2> contacts{{{0x10000, true}, {0x20000, false}}};
    std::array<uint8_t, 24> mapped{};
    mapped.fill(4);
    std::array<uint8_t, 24> frame{};
    const drawing::Plane<uint8_t> mapped_plane{mapped.data(), 6, 6, 4};
    const drawing::Plane<uint8_t> frame_plane{frame.data(), 6, 6, 4};
    const drawing::RadarProjection projection{6, 3, 6, 3, 0, 1, 10, 20};
    int32_t drawn = 0;
    int32_t appended = 0;
    uint8_t shot_colour = 0;
    const auto compose = [&](const drawing::Plane<uint8_t>* base) {
        drawing::compose_radar_frame(
            source,
            frame_plane,
            base,
            std::span<const Contact>{contacts},
            projection,
            [](const Contact& contact) { return contact.visible; },
            [](const Contact& contact) {
                struct Point {
                    int32_t x, y, z;
                };
                return Point{contact.x, 0, 0};
            },
            [&](const Contact&, int32_t x, int32_t y) {
                ++drawn;
                frame[static_cast<std::size_t>(y) * 6 + static_cast<std::size_t>(x)] = 30;
            },
            [&](const Contact&, int32_t x, int32_t y) {
                ++appended;
                OA_CHECK(x == 11 && y == 21);
            },
            [&](uint8_t colour) { shot_colour = colour; }
        );
    };
    compose(&mapped_plane);
    OA_CHECK(frame[0] == 4 && drawn == 1 && appended == 1 && shot_colour == 20);
    OA_CHECK(frame[1 * 6 + 1] == 30);
    frame.fill(0);
    drawn = 0;
    appended = 0;
    shot_colour = 0;
    compose(nullptr);
    OA_CHECK(frame[0] == 9 && frame[1 * 6 + 1] == 30 && drawn == 1 && shot_colour == 20);
}

/// One health in each fifth, and both sides of an edge between two.
void check_health_shades() {
    using oa::present::drawing::health_shade;
    using oa::present::drawing::HealthShade;
    constexpr uint32_t full = 1000;
    OA_CHECK(health_shade(1, full) == HealthShade::failing);
    OA_CHECK(health_shade(199, full) == HealthShade::failing);
    OA_CHECK(health_shade(200, full) == HealthShade::poor);
    OA_CHECK(health_shade(500, full) == HealthShade::middle);
    OA_CHECK(health_shade(700, full) == HealthShade::good);
    OA_CHECK(health_shade(full, full) == HealthShade::high);
}

} // namespace

int main() {
    check_surface_copies<uint8_t>();
    check_surface_copies<uint16_t>();
    check_surface_records<uint8_t>();
    check_surface_records<uint16_t>();
    check_display_records<uint8_t>();
    check_display_records<uint16_t>();
    check_wide_sprite_draws();
    check_palette_sprite_draws();
    check_leaf_and_other_form();
    check_game_entry_points();
    check_band_and_display_target();
    check_caption_layout();
    check_lines_wide();
    check_lines_representative();
    check_radar_compositor();
    check_health_shades();
    return oa::test::check_exit_status();
}
