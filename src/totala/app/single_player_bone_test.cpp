// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Single Player menu's Any Mission button, the bone, against its other
// buttons in the window. keep_any_mission_clear places the bone on the 640
// by 480 menu, on the full game's places and on layouts whose Previous Menu
// stands over the bone's own place; the menu is then drawn through
// its letterbox (frame_letterbox) in windows of 640x480 to 3840x2160, on
// drawing surfaces of a window's pixels and of its points at 150% and 200%
// display scaling, as a letterbox and in whole steps. The bone shares no
// window pixel with another button, or with the frame painted round it, at
// any of them.
#include "oa/app/shell/window_surface.hpp"
#include "oa/ui/frontend/single_player_menu.hpp"
#include "oa/ui/gui_layout.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>

namespace {

int failures = 0;

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition);     \
            ++failures;                                                                            \
        }                                                                                          \
    } while (false)

namespace frontend = oa::ui::frontend;

/// The menu's frame, in its own pixels.
constexpr int kFrameWidth = 640;
constexpr int kFrameHeight = 480;

/// The bone's picture over its 47 by 42 record, in the menu's pixels.
constexpr int kBoneWidth = 48;
constexpr int kBoneHeight = 44;

/// One record of a made-up single-player layout.
struct Record {
    const char* name{};
    int x{};
    int y{};
    int width{};
    int height{};
};

/// The full game's single-player places, by name and rectangle only.
constexpr std::array<Record, 6> kColumn{{
    {"NewCamp", 447, 136, 118, 18},
    {"LoadGame", 447, 262, 118, 18},
    {"Skirmish", 447, 178, 118, 18},
    {"PrevMenu", 447, 346, 118, 18},
    {"AnyMsn", 483, 292, 47, 42},
    {"Options", 447, 220, 118, 18},
}};

/// Loads a made-up layout of the records, every one shown, into a panel.
///
/// @param[out] panel the panel
/// @param records the records
/// @return false when the layout does not parse
bool load_records(frontend::Panel& panel, std::span<const Record> records) {
    std::string text = "[GADGET0]{[COMMON]{id=0;assoc=0;name=Single;xpos=0;ypos=0;width=640;"
                       "height=480;attribs=0;colorf=0;colorb=0;texturenumber=0;fontnumber=0;"
                       "active=1;commonattribs=0;}totalgadgets=" +
                       std::to_string(records.size()) + ";}";
    int index = 1;
    for (const Record& record : records) {
        text +=
            "[GADGET" + std::to_string(index++) + "]{[COMMON]{id=1;assoc=0;name=" + record.name +
            ";xpos=" + std::to_string(record.x) + ";ypos=" + std::to_string(record.y) +
            ";width=" + std::to_string(record.width) + ";height=" + std::to_string(record.height) +
            ";attribs=2;colorf=0;colorb=0;texturenumber=0;fontnumber=0;active=1;"
            "commonattribs=0;}status=0;text=" +
            record.name + ";quickkey=0;grayedout=0;}";
    }
    const auto parsed = oa::ui::gui_layout::parse(
        std::span(reinterpret_cast<const uint8_t*>(text.data()), text.size())
    );
    if (!parsed.ok())
        return false;
    panel = frontend::Panel{};
    frontend::panel_load_layout(panel, *parsed.layout);
    return true;
}

/// A rectangle of window pixels: the pixels a rectangle of the menu covers.
struct WindowBox {
    long left{};
    long top{};
    long right{};
    long bottom{};
};

/// Returns the window pixels a rectangle of the menu covers, the menu drawn
/// at a place in the window.
///
/// @param drawn the menu's place in the window
/// @param x the rectangle's left column on the menu
/// @param y its top row
/// @param width its width
/// @param height its height
/// @return every window pixel any part of it lands on
WindowBox to_window(const SDL_FRect& drawn, int x, int y, int width, int height) {
    const double across = static_cast<double>(drawn.w) / kFrameWidth;
    const double down = static_cast<double>(drawn.h) / kFrameHeight;
    return {
        static_cast<long>(std::floor(drawn.x + x * across)),
        static_cast<long>(std::floor(drawn.y + y * down)),
        static_cast<long>(std::ceil(drawn.x + (x + width) * across)),
        static_cast<long>(std::ceil(drawn.y + (y + height) * down)),
    };
}

/// Tells whether two rectangles of window pixels share one.
///
/// @param first one
/// @param second the other
/// @return true when they do
bool share_a_pixel(const WindowBox& first, const WindowBox& second) {
    return first.left < second.right && second.left < first.right && first.top < second.bottom &&
           second.top < first.bottom;
}

/// Checks that the bone shares no window pixel with another shown record's frame,
/// for every window, scale and way of drawing the menu.
///
/// @param panel the placed panel
/// @param what the layout's name, for a failure
void check_every_window(const frontend::Panel& panel, const char* what) {
    const frontend::Control* bone = frontend::panel_control(panel, frontend::kAnyMissionControl);
    CHECK(bone != nullptr && bone->active != 0);
    if (bone == nullptr)
        return;
    // Drawing surfaces in pixels: a window of each size at one pixel a
    // point, and at 150% and 200% display scaling the same pixels over
    // fewer points, for a path that would lay the menu out in points.
    constexpr std::array<std::array<int, 2>, 5> windows{{
        {640, 480},
        {1280, 720},
        {1920, 1080},
        {2560, 1440},
        {3840, 2160},
    }};
    constexpr std::array<int, 3> scales{100, 150, 200};
    for (const auto& window : windows) {
        for (const int scale : scales) {
            const int width = window[0] * 100 / scale;
            const int height = window[1] * 100 / scale;
            for (const bool whole_steps : {false, true}) {
                const SDL_FRect drawn =
                    oa::app::frame_letterbox(width, height, kFrameWidth, kFrameHeight, whole_steps);
                const WindowBox bone_box =
                    to_window(drawn, bone->x, bone->y, kBoneWidth, kBoneHeight);
                for (int index = 1; index <= panel.count; ++index) {
                    const frontend::Control& other =
                        panel.controls[static_cast<std::size_t>(index)];
                    if (&other == bone || other.active == 0)
                        continue;
                    // The button with the frame painted round it.
                    const auto& reach = frontend::kButtonFrameReach;
                    const bool shared = share_a_pixel(
                        bone_box,
                        to_window(
                            drawn,
                            other.x - reach.left,
                            other.y - reach.top,
                            other.width + reach.left + reach.right,
                            other.height + reach.top + reach.bottom
                        )
                    );
                    if (shared) {
                        const auto name = frontend::control_name(other);
                        std::fprintf(
                            stderr,
                            "%s: the bone meets %.*s in a %dx%d surface (%d%%)%s\n",
                            what,
                            static_cast<int>(name.size()),
                            name.data(),
                            width,
                            height,
                            scale,
                            whole_steps ? " in whole steps" : ""
                        );
                    }
                    CHECK(!shared);
                }
            }
        }
    }
}

/// The full game's places keep the bone where it is, clear at every size.
void test_full_game() {
    static frontend::Panel panel;
    CHECK(load_records(panel, kColumn));
    CHECK(frontend::keep_any_mission_clear(panel));
    const frontend::Control* bone = frontend::panel_control(panel, frontend::kAnyMissionControl);
    CHECK(bone != nullptr && bone->x == 483 && bone->y == 292);
    check_every_window(panel, "the full game's places");
}

/// Previous Menu moved up over the bone's place: the bone moves off it, and
/// stays off it at every size.
void test_previous_menu_over_the_bone() {
    std::array<Record, kColumn.size()> crowded = kColumn;
    crowded[3].y = 304;
    static frontend::Panel panel;
    CHECK(load_records(panel, crowded));
    frontend::SinglePlayerOffers full;
    frontend::apply_single_player_offers(panel, full);
    check_every_window(panel, "Previous Menu over the bone");
}

/// A mod's layout with no New Campaign and its buttons moved up, Previous
/// Menu over the bone's square: the bone moves off it at every size.
void test_raised_previous_menu() {
    constexpr std::array<Record, 5> raised{{
        {"LoadGame", 447, 224, 118, 18},
        {"Skirmish", 447, 140, 118, 18},
        {"PrevMenu", 447, 329, 118, 18},
        {"AnyMsn", 483, 292, 47, 42},
        {"Options", 447, 182, 118, 18},
    }};
    static frontend::Panel panel;
    CHECK(load_records(panel, raised));
    frontend::SinglePlayerOffers full;
    frontend::apply_single_player_offers(panel, full);
    check_every_window(panel, "a raised Previous Menu");
}

} // namespace

int main() {
    test_full_game();
    test_previous_menu_over_the_bone();
    test_raised_previous_menu();
    if (failures != 0)
        return 1;
    std::puts(
        "single player bone: clear of every button in every window, scale and way of drawing"
    );
    return 0;
}
