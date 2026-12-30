// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a turned view is drawn from: the player's sight, held against the cells
// the shroud draws from above, and the map places the battle's writers hand
// over with their lines, points and pictures, held against the pixels they
// draw those at.

#include "match_turned.hpp"

#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/present/effects.hpp"
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/kingdoms/present/view/projection.hpp"
#include "oa/kingdoms/sim/visibility/shroud.hpp"
#include "oa/kingdoms/ui/hud.hpp"
#include "oa/kingdoms/ui/hud/order_marks.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace {

using namespace oa::kingdoms;
namespace visibility = sim::visibility;
namespace view = present::view;
namespace effects = present::effects;
using present::core::HandlerVertex;
using sim::map::CellPoint;

constexpr int32_t fixed = 1 << 16;
constexpr int32_t view_x = 96;
constexpr int32_t view_z = 160;

/// What a sight cell shows, by either reading.
enum class Seen : uint8_t { never, before, now };

/// Reads a cell of the turned view's sight as its picture does.
///
/// @param sight the sight
/// @param x a painted map column
/// @param z a painted map row
Seen shown(const oa::app::LiveSight& sight, int32_t x, int32_t z) {
    constexpr int32_t cell = 32;
    const auto at = static_cast<std::size_t>(z / cell) * static_cast<std::size_t>(sight.width) +
                    static_cast<std::size_t>(x / cell);
    if (sight.mapping && (sight.player_bits[at] & sight.mapped_bits) == 0)
        return Seen::never;
    return sight.line_of_sight && sight.coverage[at] == 0 ? Seen::before : Seen::now;
}

/// Every corner the shroud draws lies on a cell of the turned view's sight that
/// shows the same, with the sight option on and off, for a seat whose own rows
/// are longer than the map's.
void sight_agrees_with_the_shroud() {
    constexpr int32_t across = 24;
    constexpr int32_t down = 28;
    constexpr uint8_t seat = 3;
    constexpr uint32_t pitch = across + 5;
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = across * 2;
    game->map_tiles_y = down * 2;
    // The view from above stops 128 pixels short of the map's last row.
    game->screen_div_y = down * 32 - 128;
    game->view_x = view_x;
    game->view_y = view_z;
    game->map_x = std::bit_cast<decltype(game->map_x)>(int32_t{416});
    game->map_y = std::bit_cast<decltype(game->map_y)>(int32_t{400});
    game->periodic_seat = seat;
    auto& player = game->players[seat];
    player.los_pitch = pitch;
    player.los_rows = down;
    std::vector<uint16_t> words(across * down);
    std::vector<uint8_t> bytes(pitch * down);
    std::vector<sim::map::MapPlot> plots(words.size() * 4);
    for (std::size_t i = 0; i < words.size(); ++i)
        words[i] = static_cast<uint16_t>(i * 7 % 5 < 3 ? 1U << seat : 1U << (seat + 1));
    for (std::size_t i = 0; i < bytes.size(); ++i)
        bytes[i] = i * 11 % 7 < 3 ? uint8_t{1} : uint8_t{0};

    struct Drawn {
        const oa::app::LiveSight& sight;
        std::array<std::size_t, 3> corners{};
    };

    for (const bool los : {true, false}) {
        KingdomsMatchSettings rules{};
        rules.los_on = los;
        app::TurnedSight sight;
        app::fill_sight(*game, rules, words, bytes, plots, sight);
        OA_CHECK(sight.view.width == across && sight.view.height * 32 == game->screen_div_y);
        Drawn drawn{sight.view};
        visibility::ShroudDevice device{};
        device.context = &drawn;
        device.manager = [](void* context) { return context; };
        device.lock = [](void* context, void*) { return context; };
        device.unlock = [](void*, void*) {};
        device.set_primitive = [](void*, void*, int32_t) {};
        device.draw = [](void* context, void*, uint32_t, const visibility::ShroudCorner* corners) {
            auto& log = *static_cast<Drawn*>(context);
            for (const auto& corner : std::span(corners, 4)) {
                const uint32_t alpha = corner.color >> 24;
                const auto kind = alpha == 0xff ? Seen::never
                                  : alpha == 0  ? Seen::now
                                                : Seen::before;
                const auto x = static_cast<int32_t>(corner.x) + view_x;
                const auto z = static_cast<int32_t>(corner.y) + view_z;
                OA_CHECK(shown(log.sight, x, z) == kind);
                ++log.corners[static_cast<std::size_t>(kind)];
            }
        };
        visibility::draw_shroud_cells(*game, rules, player, words.data(), bytes.data(), {}, device);
        OA_CHECK(drawn.corners[0] > 0 && drawn.corners[2] > 0);
        OA_CHECK((drawn.corners[1] > 0) == los);
    }
    // A map whose words are short of its cells gives no sight, not a wrong one.
    app::TurnedSight none;
    app::fill_sight(*game, {}, std::span(words).first(across), bytes, plots, none);
    OA_CHECK(none.view.player_bits.empty() && none.view.width == 0);
}

/// The sight ends with the rows the view from above shows where the ground does
/// too, and with the map where a hill or a valley crosses its lower edge.
void sight_ends_with_the_shown_map() {
    constexpr int32_t across = 20;
    constexpr int32_t down = 24;
    constexpr int32_t shown_rows = 20;
    constexpr int32_t map_rows = 22;
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = across * 2;
    game->map_tiles_y = down * 2;
    game->screen_div_y = down * 32 - 128;
    game->players[0].los_pitch = across;
    const std::vector<uint16_t> words(across * down);
    const std::vector<uint8_t> bytes(across * down);
    const auto rows = [&](const auto& height) {
        std::vector<sim::map::MapPlot> plots(words.size() * 4);
        for (int32_t row = 0; row < down * 2; ++row)
            for (int32_t column = 0; column < across * 2; ++column)
                plots[static_cast<std::size_t>(row * across * 2 + column)].height =
                    height(column, row);
        app::TurnedSight sight;
        app::fill_sight(*game, {}, words, bytes, plots, sight);
        return sight.view.height;
    };
    using Height = uint8_t;
    OA_CHECK(rows([](int32_t, int32_t) { return Height{80}; }) == shown_rows);
    // A river bed before the edge, which the bank closes: still a level end.
    OA_CHECK(rows([](int32_t column, int32_t row) {
                 return column > 8 && column < 14 && row <= 40 ? Height{9} : Height{80};
             }) == shown_rows);
    // The same bed two rows longer is past the end where the bank is not.
    OA_CHECK(rows([](int32_t column, int32_t row) {
                 return column > 8 && column < 14 && row <= 42 ? Height{9} : Height{80};
             }) == map_rows);
    // One hill on the last row.
    OA_CHECK(rows([](int32_t column, int32_t row) {
                 return column == 30 && row == down * 2 - 1 ? Height{250} : Height{0};
             }) == map_rows);
}

/// The places handed over last, and how often they came with what was drawn.
struct Places {
    const KingdomsGame& game;
    std::vector<CellPoint> held{};
    std::size_t lines{};    ///< vertices drawn with their places
    std::size_t pictures{}; ///< pictures drawn with theirs
    KingdomsDrawHolder holder{};

    static Places& of(void* context) { return *static_cast<Places*>(context); }

    static void hold(void* context, std::span<const CellPoint> points) {
        of(context).held.assign(points.begin(), points.end());
    }

    /// Each place shows at the pixel its vertex is drawn at.
    void draw(std::span<const HandlerVertex> vertices) {
        OA_CHECK(held.size() == vertices.size());
        for (std::size_t i = 0; i < std::min(held.size(), vertices.size()); ++i) {
            const auto at = view::project_world_point(game, held[i]);
            OA_CHECK(at.x == static_cast<int32_t>(vertices[i].x));
            OA_CHECK(at.y == static_cast<int32_t>(vertices[i].y));
        }
        lines += vertices.size();
        held.clear();
    }

    void draw(int32_t x, int32_t y) {
        OA_CHECK(held.size() == 1);
        if (!held.empty()) {
            const auto at = view::project_world_point(game, held.front());
            OA_CHECK(at.x == x && at.y == y);
        }
        ++pictures;
        held.clear();
    }

    [[nodiscard]] present::core::HandlerDrawHooks drawing() {
        present::core::HandlerDrawHooks draw{};
        draw.context = this;
        draw.holder = [](void* context) -> KingdomsDrawHolder& { return of(context).holder; };
        draw.acquire = [](void*, KingdomsDrawHolder&) { return oa_ref32{1}; };
        draw.leave = [](void*, KingdomsDrawHolder&) {};
        draw.set_state = [](void*, oa_ref32, int32_t) {};
        draw.places = hold;
        return draw;
    }

    [[nodiscard]] view::SpriteHooks sprites() {
        static const oa::formats::gaf::Sequence sequence = [] {
            oa::formats::gaf::Sequence made;
            made.frames.resize(1);
            made.frames.front().duration = 3;
            return made;
        }();
        view::SpriteHooks hooks{};
        hooks.context = this;
        hooks.sequence = [](void*, oa_ref32) -> const oa::formats::gaf::Sequence& {
            return sequence;
        };
        hooks.place = [](void* context, const CellPoint& point) { hold(context, {&point, 1}); };
        hooks.draw = [](void* context,
                        const oa::formats::gaf::Frame*,
                        int32_t x,
                        int32_t y,
                        uint8_t,
                        int32_t,
                        uint32_t) { of(context).draw(x, y); };
        return hooks;
    }
};

/// Makes a match over a slope, its camera away from the map's corner.
struct Match {
    static constexpr int32_t tiles = 96;
    std::unique_ptr<KingdomsGame> game{std::make_unique<KingdomsGame>()};
    std::vector<sim::map::MapPlot> plots{tiles * tiles};
    oa::Rect32 clip{0, 0, 511, 431};

    Match() {
        game->map_tiles_x = game->map_tiles_y = tiles;
        game->view_x = view_x;
        game->view_y = view_z;
        for (std::size_t i = 0; i < plots.size(); ++i)
            plots[i].height = static_cast<uint8_t>(i % tiles);
    }
};

constexpr CellPoint middle{(view_x + 200) * fixed + 1234, 37 * fixed + 77, (view_z + 220) * fixed};

/// An order's rings, box and cursor.
void order_marks_are_placed() {
    Match match;
    Places places{*match.game};
    ui::hud::MarkView marks{*match.game, match.plots, match.clip};
    auto& hooks = marks.hooks;
    hooks.context = &places;
    hooks.visible = [](void*, const CellPoint&) { return int32_t{1}; };
    hooks.state = [](void*, oa_ref32, uint32_t, uint32_t) {};
    hooks.submit = [](void* context, oa_ref32, uint32_t, std::span<const HandlerVertex> vertices) {
        Places::of(context).draw(vertices);
    };
    hooks.draw = places.drawing();
    hooks.sprites = places.sprites();
    view::OrderFrame frame{};
    frame.x = view_x;
    frame.z = view_z;
    ui::hud::render_draw_range_ring(marks, frame, middle, 90, 0xffffffff, nullptr, 0);
    OA_CHECK(places.lines >= 40);

    // Its label goes where the view shows the ring's point.
    struct Label {
        std::optional<present::core::PicturePoint> at{};
    };

    static Label label;
    label = {};
    hooks.label = [](void*, int32_t x, int32_t y, const char*, int32_t, int32_t) {
        label.at = {x, y};
    };
    hooks.screen = [](void*, const CellPoint&, present::core::PicturePoint& at) {
        at = {7, 9};
        return true;
    };
    ui::hud::render_draw_range_ring(marks, frame, middle, 90, 0xffffffff, "R", 1);
    OA_CHECK(label.at && label.at->x == 7 && label.at->y == 9);
    hooks.screen = [](void*, const CellPoint&, present::core::PicturePoint&) { return false; };
    label = {};
    ui::hud::render_draw_range_ring(marks, frame, middle, 90, 0xffffffff, "R", 1);
    OA_CHECK(!label.at);

    places.lines = 0;
    sim::orders::KingdomsOrder order{};
    order.pos_x = middle.x;
    order.pos_y = middle.y;
    order.pos_z = middle.z;
    CellPoint point{};
    ui::hud::render_draw_target_ring(marks, frame, order, point);
    OA_CHECK(places.lines == 17);

    places.lines = 0;
    order.span_a = middle.x - 40 * fixed;
    order.span_b = middle.y;
    order.span_c = middle.z - 30 * fixed;
    order.span_d = middle.x + 40 * fixed;
    order.span_e = middle.y + 20 * fixed;
    order.span_f = middle.z + 30 * fixed;
    view::OutlineHooks outline{};
    outline.context = &places;
    outline.visible = hooks.visible;
    static const KingdomsUnit owner{};
    outline.unit = [](void*, oa_ref32) -> const KingdomsUnit& { return owner; };
    outline.draw = places.drawing();
    outline.state = hooks.state;
    outline.submit = hooks.submit;
    view::render_draw_clipped_beam(frame, order, point, 511, 431, outline);
    OA_CHECK(places.lines == 16);

    // A turned view shows the map past the window, and the box keeps its
    // corners there: two of its sides reach the orders' own two points.
    static std::array<int32_t, 4> reach{};
    outline.submit = [](void* context, oa_ref32, uint32_t, std::span<const HandlerVertex> drawn) {
        reach = {
            std::numeric_limits<int32_t>::max(),
            std::numeric_limits<int32_t>::max(),
            std::numeric_limits<int32_t>::min(),
            std::numeric_limits<int32_t>::min()
        };
        for (const auto& vertex : drawn) {
            reach[0] = std::min(reach[0], static_cast<int32_t>(vertex.x));
            reach[1] = std::min(reach[1], static_cast<int32_t>(vertex.y));
            reach[2] = std::max(reach[2], static_cast<int32_t>(vertex.x));
            reach[3] = std::max(reach[3], static_cast<int32_t>(vertex.y));
        }
        Places::of(context).draw(drawn);
    };
    places.lines = 0;
    order.span_a = middle.x - 700 * fixed;
    order.span_d = middle.x + 700 * fixed;
    outline.whole = true;
    view::render_draw_clipped_beam(frame, order, point, 511, 431, outline);
    OA_CHECK(places.lines == 16);
    const auto first =
        view::project_world_point(*match.game, {order.span_a, order.span_b, order.span_c});
    const auto last =
        view::project_world_point(*match.game, {order.span_d, order.span_e, order.span_f});
    OA_CHECK(first.x < 0 && last.x > 511);
    OA_CHECK(reach[0] == first.x && reach[2] == last.x);
    OA_CHECK(reach[1] == std::min(first.y, last.y) && reach[3] == std::max(first.y, last.y));

    // A move order's cursor stands at its target, and the pips on the way.
    places.pictures = 0;
    hooks.kind_flags = [](void*, uint8_t) { return uint32_t{0}; };
    hooks.kind_cursor = [](void*, uint8_t) { return uint8_t{13}; };
    hooks.unit = outline.unit;
    CellPoint start{middle.x - 120 * fixed, middle.y, middle.z - 60 * fixed};
    match.game->sim_tick = 40;
    ui::hud::render_draw_cursor_path(marks, frame, order, start, 1);
    OA_CHECK(places.pictures >= 2);
}

/// A bolt bends on the screen and climbs evenly between its ends.
void bolts_are_placed() {
    Match match;
    Places places{*match.game};
    uint32_t stream = 5;
    sim::combat::ShotEnv shots{};
    shots.game = match.game.get();
    shots.random_state = &stream;
    std::vector<present::core::PicturePoint> points(512);
    effects::LightningDraw draw{shots};
    draw.clip = match.clip;
    draw.points = points;
    draw.lines.context = &places;
    draw.lines.state = [](void*, oa_ref32, uint32_t, uint32_t) {};
    draw.lines.submit =
        [](void* context, oa_ref32, uint32_t, std::span<const HandlerVertex> vertices) {
            Places::of(context).draw(vertices);
        };
    draw.lines.draw = places.drawing();
    draw.hooks.subdivide = [](void*,
                              std::span<present::core::PicturePoint> bent,
                              int32_t first,
                              int32_t last,
                              int32_t,
                              uint32_t&) {
        const auto from = bent[static_cast<std::size_t>(first)];
        const auto to = bent[static_cast<std::size_t>(last)];
        for (int32_t i = first + 1; i < last; ++i)
            bent[static_cast<std::size_t>(i)] = {
                from.x + (to.x - from.x) * i / last + i % 3, from.y + (to.y - from.y) * i / last
            };
    };
    const CellPoint to{middle.x + 70 * fixed, middle.y + 90 * fixed, middle.z + 10 * fixed};
    effects::render_draw_lightning(middle, to, {1, 4, 1, 2, 3}, draw);
    OA_CHECK(places.lines >= 10 * 60);
}

/// Smoke stands where its puff is, and nothing is lost turning a pixel back.
void smoke_and_pixels_are_placed() {
    Match match;
    Places places{*match.game};
    effects::SmokePuff puff{};
    puff.position = middle;
    effects::render_draw_smoke_sprite(*match.game, match.clip, puff, places.sprites());
    OA_CHECK(places.pictures == 1);
    for (const int32_t height : {-3 * fixed, 0, 5 * fixed + 9, 200 * fixed})
        for (const present::core::PicturePoint at :
             {present::core::PicturePoint{0, 0}, {511, 431}, {-40, 900}}) {
            const auto back = view::project_world_point(
                *match.game, view::unproject_point(at, height, view_x, view_z)
            );
            OA_CHECK(back.x == at.x && back.y == at.y);
        }
}

} // namespace

int main() {
    sight_agrees_with_the_shroud();
    sight_ends_with_the_shown_map();
    order_marks_are_placed();
    bolts_are_placed();
    smoke_and_pixels_are_placed();
    return oa::test::check_exit_status();
}
