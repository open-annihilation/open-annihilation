// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Each game in each state, responsive layout across window sizes and high
// pixel densities, typography hierarchy, button and focus styles, card art,
// and keyboard, gamepad, pointer and touch navigation.
#include "oa/ui/game_picker/picker.hpp"

#include "oa/platform/text_font.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/frontend_renderer/artless.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/theme.hpp"
#include "oa/ui/paint/painter.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

namespace picker = oa::ui::game_picker;
namespace kit = oa::ui::kit;
namespace paint = oa::ui::paint;

/// One machine, and where each card's two buttons go.
struct Case {
    picker::Installs installs;
    const char* totala_state{};
    const char* kingdoms_state{};
    picker::Action totala_main{};
    picker::Place totala_main_place{};
    picker::Action totala_demo{};
    picker::Place totala_demo_place{};
    picker::Action kingdoms_main{};
    picker::Place kingdoms_main_place{};
    picker::Action kingdoms_demo{};
    picker::Place kingdoms_demo_place{};
};

void by_key(const picker::Installs& installs, int index, picker::Action want) {
    auto screen = picker::open(installs);
    for (int step = 0; step < index; ++step)
        OA_CHECK(picker::press_key(screen, picker::Key::right) == picker::Action::none);
    OA_CHECK(screen.focus == index);
    OA_CHECK(picker::press_key(screen, picker::Key::enter) == want);

    auto again = picker::open(installs);
    for (int step = 0; step < index; ++step)
        OA_CHECK(picker::press_key(again, picker::Key::tab) == picker::Action::none);
    OA_CHECK(again.focus == index);
    OA_CHECK(picker::press_key(again, picker::Key::space) == want);

    auto down = picker::open(installs);
    for (int step = 0; step < index; ++step)
        OA_CHECK(picker::press_key(down, picker::Key::down) == picker::Action::none);
    OA_CHECK(picker::press_key(down, picker::Key::enter) == want);
}

void by_pad(const picker::Installs& installs, int index, picker::Action want) {
    auto screen = picker::open(installs);
    for (int step = 0; step < index; ++step)
        OA_CHECK(picker::press_pad(screen, picker::PadButton::right) == picker::Action::none);
    OA_CHECK(picker::press_pad(screen, picker::PadButton::accept) == want);
}

void by_pointer(const picker::Installs& installs, int index, picker::Action want) {
    auto screen = picker::open(installs);
    const picker::Control& control = screen.controls[static_cast<std::size_t>(index)];
    OA_CHECK(picker::press_pointer(screen, control.x + 1, control.y + 1) == want);
}

void by_touch(const picker::Installs& installs, int index, picker::Action want) {
    auto screen = picker::open(installs);
    const picker::Control& control = screen.controls[static_cast<std::size_t>(index)];
    OA_CHECK(picker::press_touch(screen, control.x + 1, control.y + 1) == want);
}

void reaches(picker::Action action, picker::Place place) {
    OA_CHECK(picker::place_of(action) == place);
}

void one_case(const Case& item) {
    const picker::Screen screen = picker::open(item.installs);
    OA_CHECK(std::string_view(screen.id) == "oa_choose_game");
    OA_CHECK(screen.tone == kit::ToneSet::neutral);
    OA_CHECK(screen.cards[0].game == picker::Game::total_annihilation);
    OA_CHECK(std::string_view(screen.cards[0].name) == "Total Annihilation");
    OA_CHECK(screen.cards[1].game == picker::Game::kingdoms);
    OA_CHECK(std::string_view(screen.cards[1].name) == "Total Annihilation: Kingdoms");
    OA_CHECK(
        std::string_view(picker::state_english(screen.cards[0].presence)) == item.totala_state
    );
    OA_CHECK(
        std::string_view(picker::state_english(screen.cards[1].presence)) == item.kingdoms_state
    );
    OA_CHECK(screen.cards.size() == 2);
    OA_CHECK(screen.controls.size() == 4);
    OA_CHECK(screen.control_count == 4);
    OA_CHECK(picker::targets_fit(screen));
    OA_CHECK(std::string_view(screen.controls[0].id) == "totala-play");
    OA_CHECK(std::string_view(screen.controls[1].id) == "kingdoms-play");
    OA_CHECK(std::string_view(screen.controls[2].id) == "totala-demo");
    OA_CHECK(std::string_view(screen.controls[3].id) == "kingdoms-demo");
    for (int index = 0; index < screen.control_count; ++index) {
        const picker::Control& control = screen.controls[static_cast<std::size_t>(index)];
        OA_CHECK(control.width >= picker::minimum_target);
        OA_CHECK(control.height >= picker::minimum_target);
        OA_CHECK(!picker::caption_english(control.caption).empty());
    }
    reaches(item.totala_main, item.totala_main_place);
    reaches(item.totala_demo, item.totala_demo_place);
    reaches(item.kingdoms_main, item.kingdoms_main_place);
    reaches(item.kingdoms_demo, item.kingdoms_demo_place);
    const picker::Action actions[] = {
        item.totala_main, item.kingdoms_main, item.totala_demo, item.kingdoms_demo
    };
    for (int index = 0; index < 4; ++index) {
        OA_CHECK(screen.controls[static_cast<std::size_t>(index)].action == actions[index]);
        by_key(item.installs, index, actions[index]);
        by_pad(item.installs, index, actions[index]);
        by_pointer(item.installs, index, actions[index]);
        by_touch(item.installs, index, actions[index]);
    }
}

picker::Installs machine(
    bool totala_full,
    bool kingdoms_full,
    bool totala_demo,
    bool kingdoms_demo,
    std::string totala_folder = {},
    std::string kingdoms_folder = {}
) {
    picker::Installs installs;
    installs.totala_full = totala_full;
    installs.kingdoms_full = kingdoms_full;
    installs.totala_demo = totala_demo;
    installs.kingdoms_demo = kingdoms_demo;
    installs.totala_folder = std::move(totala_folder);
    installs.kingdoms_folder = std::move(kingdoms_folder);
    return installs;
}

/// Full install, demo only, and neither, for each game.
void each_state_of_each_game() {
    using enum picker::Place;
    const Case cases[] = {
        {
            machine(true, true, false, false, "/games/Total Annihilation", "/games/Kingdoms"),
            "Found",
            "Found",
            picker::Action::play_totala,
            totala_first,
            picker::Action::installer_totala,
            installer_chooser,
            picker::Action::play_kingdoms,
            kingdoms_first,
            picker::Action::installer_kingdoms,
            installer_chooser,
        },
        {
            machine(true, true, true, true),
            "Found",
            "Found",
            picker::Action::play_totala,
            totala_first,
            picker::Action::play_totala_demo,
            totala_demo_first,
            picker::Action::play_kingdoms,
            kingdoms_first,
            picker::Action::play_kingdoms_demo,
            kingdoms_demo_first,
        },
        {
            machine(false, false, false, false),
            "Not found",
            "Not found",
            picker::Action::locate_totala,
            game_files,
            picker::Action::installer_totala,
            installer_chooser,
            picker::Action::locate_kingdoms,
            game_files,
            picker::Action::installer_kingdoms,
            installer_chooser,
        },
        {
            machine(false, false, true, true),
            "Demo only",
            "Demo only",
            picker::Action::play_totala_demo,
            totala_demo_first,
            picker::Action::play_totala_demo,
            totala_demo_first,
            picker::Action::play_kingdoms_demo,
            kingdoms_demo_first,
            picker::Action::play_kingdoms_demo,
            kingdoms_demo_first,
        },
        {
            machine(true, false, false, false),
            "Found",
            "Not found",
            picker::Action::play_totala,
            totala_first,
            picker::Action::installer_totala,
            installer_chooser,
            picker::Action::locate_kingdoms,
            game_files,
            picker::Action::installer_kingdoms,
            installer_chooser,
        },
        {
            machine(false, true, true, false),
            "Demo only",
            "Found",
            picker::Action::play_totala_demo,
            totala_demo_first,
            picker::Action::play_totala_demo,
            totala_demo_first,
            picker::Action::play_kingdoms,
            kingdoms_first,
            picker::Action::installer_kingdoms,
            installer_chooser,
        },
        {
            machine(false, false, false, true),
            "Not found",
            "Demo only",
            picker::Action::locate_totala,
            game_files,
            picker::Action::installer_totala,
            installer_chooser,
            picker::Action::play_kingdoms_demo,
            kingdoms_demo_first,
            picker::Action::play_kingdoms_demo,
            kingdoms_demo_first,
        },
    };
    for (const Case& item : cases)
        one_case(item);
}

/// Player-facing state wording for each presence.
void state_descriptions_are_clear() {
    OA_CHECK(
        picker::state_description(picker::Presence::found, "/Games/Total Annihilation") ==
        "Found at /Games/Total Annihilation"
    );
    OA_CHECK(picker::state_description(picker::Presence::found, "") == "Found");
    OA_CHECK(picker::state_description(picker::Presence::demo_only, "") == "Demo only");
    OA_CHECK(
        picker::state_description(picker::Presence::not_found, "") ==
        "Point at your installed game folder, or play the demo."
    );
    const picker::Screen screen =
        picker::open(machine(true, false, false, true, "/opt/ta", "/ignored"));
    OA_CHECK(screen.cards[0].folder == "/opt/ta");
    OA_CHECK(screen.cards[1].folder.empty());
}

/// A missing game on a phone says Set up….
void a_phone_says_set_up() {
    picker::Installs installs;
    installs.phone = true;
    const picker::Screen screen = picker::open(installs);
    OA_CHECK(screen.controls[0].caption == picker::ButtonCaption::set_up);
    OA_CHECK(std::string_view(picker::caption_english(screen.controls[0].caption)) == "Set up…");
    OA_CHECK(screen.controls[1].caption == picker::ButtonCaption::set_up);
    OA_CHECK(screen.controls[2].caption == picker::ButtonCaption::play_demo);
    OA_CHECK(
        std::string_view(picker::caption_english(screen.controls[2].caption)) == "Play the Demo"
    );
}

/// Responsive layout holds hierarchy, bounds and no large empty gaps at every
/// window size from 640x480 through 2560x1600.
void responsive_layout_and_proportions() {
    const std::pair<int, int> sizes[] = {
        {640, 480},
        {852, 393},
        {1280, 800},
        {1920, 1080},
        {2560, 1600},
    };
    for (const auto& [w, h] : sizes) {
        const picker::Screen screen = picker::open(machine(true, false, false, false), w, h);
        OA_CHECK(screen.width == w);
        OA_CHECK(screen.height == h);
        OA_CHECK(picker::targets_fit(screen));
        const kit::Metrics& metrics = kit::metrics_of(screen.size_class);
        OA_CHECK(metrics.title_size > metrics.label_size);
        OA_CHECK(metrics.label_size > metrics.small_size);
        OA_CHECK(screen.title_bounds.y >= 0);
        OA_CHECK(screen.footer_bounds.y + screen.footer_bounds.height <= h);
        // Two cards side by side without overlap.
        const picker::Card& left = screen.cards[0];
        const picker::Card& right = screen.cards[1];
        OA_CHECK(left.bounds.x >= 0);
        OA_CHECK(left.bounds.x + left.bounds.width < right.bounds.x);
        OA_CHECK(right.bounds.x + right.bounds.width <= w);
        OA_CHECK(left.bounds.width == right.bounds.width);
        OA_CHECK(left.bounds.height == right.bounds.height);
        OA_CHECK(left.bounds.y >= screen.title_bounds.y + screen.title_bounds.height);
        OA_CHECK(left.bounds.y + left.bounds.height <= screen.footer_bounds.y);
        for (int i = 0; i < 2; ++i) {
            const picker::Card& card = screen.cards[static_cast<std::size_t>(i)];
            const picker::Control& primary = screen.controls[static_cast<std::size_t>(i)];
            const picker::Control& secondary = screen.controls[static_cast<std::size_t>(i + 2)];
            OA_CHECK(card.art_bounds.width == card.bounds.width - 2);
            OA_CHECK(card.art_bounds.height > 0);
            OA_CHECK(primary.x >= card.bounds.x);
            OA_CHECK(primary.x + primary.width <= card.bounds.x + card.bounds.width);
            OA_CHECK(secondary.y >= primary.y + primary.height);
            OA_CHECK(secondary.y + secondary.height <= card.bounds.y + card.bounds.height);
            // No empty block taller than a third of the card.
            const int max_gap = card.bounds.height / 3;
            const int art_to_name =
                card.name_bounds.y - (card.art_bounds.y + card.art_bounds.height);
            const int name_to_state =
                card.state_bounds.y - (card.name_bounds.y + card.name_bounds.height);
            const int state_to_primary =
                primary.y - (card.state_bounds.y + card.state_bounds.height);
            const int primary_to_secondary = secondary.y - (primary.y + primary.height);
            const int bottom_pad =
                (card.bounds.y + card.bounds.height) - (secondary.y + secondary.height);
            OA_CHECK(art_to_name >= 0 && art_to_name <= max_gap);
            OA_CHECK(name_to_state >= 0 && name_to_state <= max_gap);
            OA_CHECK(state_to_primary >= 0 && state_to_primary <= max_gap);
            OA_CHECK(primary_to_secondary >= 0 && primary_to_secondary <= max_gap);
            OA_CHECK(bottom_pad >= 0 && bottom_pad <= max_gap);
        }
    }
}

/// Where the cards sit at 1280 by 800 and at 1920 by 1080 (as the screenshots
/// show them), centred across the window, and the smallest room the layout
/// takes.
void card_places_and_the_smallest_room() {
    const picker::Screen screen = picker::open(machine(true, false, false, false), 1280, 800);
    const picker::Card& left = screen.cards[0];
    const picker::Card& right = screen.cards[1];
    OA_CHECK(left.bounds.x == 174 && left.bounds.y == 176);
    OA_CHECK(left.bounds.width == 450 && left.bounds.height == 461);
    OA_CHECK(left.art_bounds.height == 252);
    OA_CHECK(right.bounds.x == 656);
    OA_CHECK(screen.title_bounds.y == 116);
    OA_CHECK(screen.footer_bounds.y == 661);
    // As much room right of the cards as left of them.
    OA_CHECK(1280 - (right.bounds.x + right.bounds.width) == left.bounds.x);

    const picker::Screen wide = picker::open(machine(true, false, false, false), 1920, 1080);
    OA_CHECK(wide.cards[0].bounds.x == 494 && wide.cards[0].bounds.y == 316);
    OA_CHECK(wide.cards[0].bounds.width == 450 && wide.cards[0].bounds.height == 461);
    OA_CHECK(wide.cards[1].bounds.x == 976);
    OA_CHECK(1920 - (wide.cards[1].bounds.x + 450) == wide.cards[0].bounds.x);

    // Below 320 by 320 points the layout keeps 320 by 320.
    picker::Screen small = picker::open(machine(true, false, false, false), 640, 480);
    picker::layout(small, 200, 100);
    OA_CHECK(small.width == 320);
    OA_CHECK(small.height == 320);
    picker::layout(small, 320, 320);
    OA_CHECK(small.width == 320 && small.height == 320);
    picker::layout(small, 321, 321);
    OA_CHECK(small.width == 321 && small.height == 321);
}

/// Card art counts only when every pixel is there.
void card_art_is_whole_or_empty() {
    picker::CardArt art;
    art.width = 4;
    art.height = 2;
    art.rgba.assign(4U * 2U * 4U, 0);
    OA_CHECK(art.valid());
    art.height = 0;
    OA_CHECK(!art.valid());
    art.height = 2;
    art.width = 0;
    OA_CHECK(!art.valid());
    art.width = 4;
    art.rgba.pop_back();
    OA_CHECK(!art.valid());
    // No height, or no width, and no pixels is still no picture.
    art.height = 0;
    art.rgba.clear();
    OA_CHECK(!art.valid());
    art.height = 2;
    art.width = 0;
    OA_CHECK(!art.valid());
}

/// Pointer stops at the button's edge, hover updates without moving focus,
/// and a finger reaches past the edge by finger_reach_points.
void pointer_hover_and_finger() {
    const picker::Installs both = machine(true, true, false, false);
    auto screen = picker::open(both, 1280, 800);
    const picker::Control& kplay = screen.controls[1];
    const int right_edge = kplay.x + kplay.width - 1;
    const int bottom_edge = kplay.y + kplay.height - 1;

    OA_CHECK(screen.hover == -1);
    OA_CHECK(picker::hover_pointer(screen, right_edge, bottom_edge));
    OA_CHECK(screen.hover == 1);
    OA_CHECK(screen.focus == 0);
    OA_CHECK(!picker::hover_pointer(screen, right_edge, bottom_edge));
    OA_CHECK(picker::hover_pointer(screen, 0, 0));
    OA_CHECK(screen.hover == -1);
    // A pointer one point past the edge hovers nothing.
    OA_CHECK(!picker::hover_pointer(screen, right_edge + 1, bottom_edge));
    OA_CHECK(screen.hover == -1);

    OA_CHECK(
        picker::press_pointer(screen, right_edge, bottom_edge) == picker::Action::play_kingdoms
    );
    OA_CHECK(picker::press_touch(screen, right_edge, bottom_edge) == picker::Action::play_kingdoms);

    screen = picker::open(both, 1280, 800);
    OA_CHECK(picker::press_pointer(screen, right_edge + 1, bottom_edge) == picker::Action::none);
    OA_CHECK(
        picker::press_touch(screen, right_edge + 1, bottom_edge) == picker::Action::play_kingdoms
    );
    screen = picker::open(both, 1280, 800);
    OA_CHECK(
        picker::press_touch(screen, right_edge + picker::finger_reach_points, kplay.y) ==
        picker::Action::play_kingdoms
    );
    screen = picker::open(both, 1280, 800);
    OA_CHECK(
        picker::press_touch(screen, right_edge + picker::finger_reach_points + 1, kplay.y) ==
        picker::Action::none
    );

    screen = picker::open(both, 1280, 800);
    OA_CHECK(picker::press_key(screen, picker::Key::right) == picker::Action::none);
    OA_CHECK(screen.focus == 1);
    OA_CHECK(picker::press_key(screen, picker::Key::left) == picker::Action::none);
    OA_CHECK(screen.focus == 0);
    OA_CHECK(picker::press_key(screen, picker::Key::back_tab) == picker::Action::none);
    OA_CHECK(screen.focus == 3);
    OA_CHECK(picker::press_key(screen, picker::Key::tab) == picker::Action::none);
    OA_CHECK(screen.focus == 0);
    OA_CHECK(picker::press_pad(screen, picker::PadButton::right) == picker::Action::none);
    OA_CHECK(screen.focus == 1);
    OA_CHECK(picker::press_pad(screen, picker::PadButton::left) == picker::Action::none);
    OA_CHECK(screen.focus == 0);
    OA_CHECK(picker::press_pad(screen, picker::PadButton::left) == picker::Action::none);
    OA_CHECK(screen.focus == 3);
    OA_CHECK(picker::press_key(screen, picker::Key::escape) == picker::Action::cancel);
    OA_CHECK(picker::place_of(picker::Action::cancel) == picker::Place::cancel);
    OA_CHECK(picker::press_pad(screen, picker::PadButton::cancel) == picker::Action::cancel);

    screen.focus = -1;
    OA_CHECK(picker::press_key(screen, picker::Key::enter) == picker::Action::none);
    screen.focus = screen.control_count;
    OA_CHECK(picker::press_key(screen, picker::Key::enter) == picker::Action::none);
}

bool same_rgba(const paint::Rgba& got, kit::Colour want) {
    return got.r == want.r && got.g == want.g && got.b == want.b;
}

int count_non_colour_pixels(
    const paint::Canvas& canvas, int x, int y, int width, int height, kit::Colour background
) {
    int count = 0;
    const int x1 = std::min(canvas.width, x + width);
    const int y1 = std::min(canvas.height, y + height);
    for (int row = std::max(0, y); row < y1; ++row) {
        for (int col = std::max(0, x); col < x1; ++col) {
            if (!same_rgba(paint::pixel_at(canvas, col, row), background))
                ++count;
        }
    }
    return count;
}

/// Smooth high-DPI painting: real window pixels at 1280x800 and 2560x1600 (2x),
/// identical primary button fill on both twins, outlined secondary buttons,
/// single focus ring, card art and sharper 2x text ink.
void smooth_high_dpi_and_button_styles() {
    const auto fonts =
        oa::platform::text_font::FontStack::open(oa::platform::text_font::bundled_font_directory());
    OA_CHECK(fonts != nullptr);
    if (!fonts)
        return;

    picker::Screen screen = picker::open(
        machine(true, true, false, false, "/games/Total Annihilation", "/games/Kingdoms"), 1280, 800
    );
    // Attach synthetic art to the left card and leave the right card with the neutral plate.
    screen.cards[0].art.width = 64;
    screen.cards[0].art.height = 48;
    screen.cards[0].art.rgba.resize(64U * 48U * 4U);
    for (std::size_t i = 0; i < 64U * 48U; ++i) {
        screen.cards[0].art.rgba[i * 4U + 0U] = 180;
        screen.cards[0].art.rgba[i * 4U + 1U] = 40;
        screen.cards[0].art.rgba[i * 4U + 2U] = 30;
        screen.cards[0].art.rgba[i * 4U + 3U] = 255;
    }

    kit::Fonts type;
    type.modern = fonts.get();
    type.size_class = screen.size_class;

    // 1x: 1280x800 pixels.
    paint::Canvas canvas_1x = paint::make_canvas(1280, 800);
    paint::Painter painter_1x(canvas_1x);
    kit::Canvas kit_1x;
    kit_1x.fonts = &type;
    kit_1x.smooth.painter = &painter_1x;
    kit_1x.smooth.fonts = fonts.get();
    kit_1x.smooth.scale_percent = 100;
    picker::draw(screen, kit_1x);

    // Whole 1280x800 window is painted with the neutral band (no 640x480 letterbox).
    OA_CHECK(same_rgba(paint::pixel_at(canvas_1x, 0, 0), kit::colour::band.get()));
    OA_CHECK(same_rgba(paint::pixel_at(canvas_1x, 1279, 799), kit::colour::band.get()));

    // Left card art painted red inside the art banner.
    const auto& left_art = screen.cards[0].art_bounds;
    const paint::Rgba art_sample = paint::pixel_at(
        canvas_1x, left_art.x + left_art.width / 2, left_art.y + left_art.height / 2
    );
    OA_CHECK(art_sample.r > 150 && art_sample.g < 60 && art_sample.b < 60);

    // Focused primary button has the EXACT same fill as its unfocused twin.
    const picker::Control& b0 = screen.controls[0];
    const picker::Control& b1 = screen.controls[1];
    const paint::Rgba fill0 = paint::pixel_at(canvas_1x, b0.x + 12, b0.y + b0.height / 2);
    const paint::Rgba fill1 = paint::pixel_at(canvas_1x, b1.x + 12, b1.y + b1.height / 2);
    OA_CHECK(fill0 == fill1);
    OA_CHECK(same_rgba(fill0, kit::colour::accent.get()));

    // Secondary button uses the kit's outlined secondary style (raised border + raised face).
    const picker::Control& d0 = screen.controls[2];
    const paint::Rgba demo_border = paint::pixel_at(canvas_1x, d0.x, d0.y + d0.height / 2);
    const paint::Rgba demo_inside = paint::pixel_at(canvas_1x, d0.x + 12, d0.y + d0.height / 2);
    OA_CHECK(same_rgba(demo_border, kit::colour::raised_border.get()));
    OA_CHECK(same_rgba(demo_inside, kit::colour::raised.get()));

    // Single kit focus ring outside b0 (focus == 0): 1pt ring at focus_inset (2pt),
    // clear 1pt gap between button edge and ring, and none outside unfocused b1.
    const paint::Rgba ring_b0 = paint::pixel_at(canvas_1x, b0.x - 2, b0.y + b0.height / 2);
    const paint::Rgba gap_b0 = paint::pixel_at(canvas_1x, b0.x - 1, b0.y + b0.height / 2);
    const paint::Rgba around_b1 = paint::pixel_at(canvas_1x, b1.x - 2, b1.y + b1.height / 2);
    OA_CHECK(same_rgba(ring_b0, kit::colour::focus.get()));
    OA_CHECK(same_rgba(gap_b0, kit::colour::panel.get()));
    OA_CHECK(same_rgba(around_b1, kit::colour::panel.get()));

    // Moving focus to a secondary button puts the same single ring around it.
    picker::Screen demo_focused = screen;
    demo_focused.focus = 2;
    paint::Canvas canvas_demo = paint::make_canvas(1280, 800);
    paint::Painter painter_demo(canvas_demo);
    kit::Canvas kit_demo = kit_1x;
    kit_demo.smooth.painter = &painter_demo;
    picker::draw(demo_focused, kit_demo);
    OA_CHECK(same_rgba(
        paint::pixel_at(canvas_demo, d0.x - 2, d0.y + d0.height / 2), kit::colour::focus.get()
    ));
    OA_CHECK(same_rgba(
        paint::pixel_at(canvas_demo, b0.x - 2, b0.y + b0.height / 2), kit::colour::panel.get()
    ));

    // Longer game name draws more ink than the shorter one.
    const auto& n0 = screen.cards[0].name_bounds;
    const auto& n1 = screen.cards[1].name_bounds;
    const int ink_left = count_non_colour_pixels(
        canvas_1x, n0.x, n0.y, n0.width, n0.height, kit::colour::panel.get()
    );
    const int ink_right = count_non_colour_pixels(
        canvas_1x, n1.x, n1.y, n1.width, n1.height, kit::colour::panel.get()
    );
    OA_CHECK(ink_left > 0);
    OA_CHECK(ink_left < ink_right);

    // 2x high-DPI: 2560x1600 pixels for the same 1280x800 point layout.
    paint::Canvas canvas_2x = paint::make_canvas(2560, 1600);
    paint::Painter painter_2x(canvas_2x);
    kit::Canvas kit_2x;
    kit_2x.fonts = &type;
    kit_2x.smooth.painter = &painter_2x;
    kit_2x.smooth.fonts = fonts.get();
    kit_2x.smooth.scale_percent = 200;
    picker::draw(screen, kit_2x);

    OA_CHECK(same_rgba(paint::pixel_at(canvas_2x, 2559, 1599), kit::colour::band.get()));
    const int title_ink_1x = count_non_colour_pixels(
        canvas_1x,
        screen.title_bounds.x,
        screen.title_bounds.y,
        screen.title_bounds.width,
        screen.title_bounds.height,
        kit::colour::band.get()
    );
    const int title_ink_2x = count_non_colour_pixels(
        canvas_2x,
        screen.title_bounds.x * 2,
        screen.title_bounds.y * 2,
        screen.title_bounds.width * 2,
        screen.title_bounds.height * 2,
        kit::colour::band.get()
    );
    OA_CHECK(title_ink_1x > 0);
    OA_CHECK(title_ink_2x > title_ink_1x * 3);
}

/// Longest run of rows, from y0 up to y1, whose pixels from x0 up to x1 are
/// all one colour: an empty block across the card.
int longest_plain_run(const paint::Canvas& canvas, int x0, int x1, int y0, int y1) {
    int longest = 0;
    int run = 0;
    for (int row = y0; row < y1; ++row) {
        const paint::Rgba first = paint::pixel_at(canvas, x0, row);
        bool plain = true;
        for (int col = x0 + 1; col < x1 && plain; ++col)
            plain = paint::pixel_at(canvas, col, row) == first;
        run = plain ? run + 1 : 0;
        longest = std::max(longest, run);
    }
    return longest;
}

/// Widest span of ink, from x0 up to x1, in any row from y0 up to y1: from
/// the first to the last pixel unlike the row's pixel at x0.
int widest_ink(const paint::Canvas& canvas, int x0, int x1, int y0, int y1) {
    int widest = 0;
    for (int row = y0; row < y1; ++row) {
        const paint::Rgba first = paint::pixel_at(canvas, x0, row);
        int left = -1;
        int right = -1;
        for (int col = x0 + 1; col < x1; ++col) {
            if (paint::pixel_at(canvas, col, row) == first)
                continue;
            if (left < 0)
                left = col;
            right = col;
        }
        if (left >= 0)
            widest = std::max(widest, right - left + 1);
    }
    return widest;
}

/// A card whose game is not found has no empty block taller than a third of
/// the card: its empty well holds what to do, written across the well, and
/// no row band from the card's top to its first button is blank for longer.
void not_found_card_has_no_tall_empty_block() {
    const auto fonts =
        oa::platform::text_font::FontStack::open(oa::platform::text_font::bundled_font_directory());
    OA_CHECK(fonts != nullptr);
    if (!fonts)
        return;
    const picker::Screen screen = picker::open(machine(false, false, false, false), 1280, 800);
    kit::Fonts type;
    type.modern = fonts.get();
    type.size_class = screen.size_class;
    const kit::Metrics& metrics = kit::metrics_of(screen.size_class);
    for (const int scale : {1, 2}) {
        paint::Canvas pixels = paint::make_canvas(1280 * scale, 800 * scale);
        paint::Painter painter(pixels);
        kit::Canvas canvas;
        canvas.fonts = &type;
        canvas.smooth.painter = &painter;
        canvas.smooth.fonts = fonts.get();
        canvas.smooth.scale_percent = 100 * scale;
        picker::draw(screen, canvas);
        for (int i = 0; i < 2; ++i) {
            const picker::Card& card = screen.cards[static_cast<std::size_t>(i)];
            const picker::Control& primary = screen.controls[static_cast<std::size_t>(i)];
            OA_CHECK(!card.art.valid());
            // Inside the well's frame and the buttons' edges.
            const int x0 = (card.bounds.x + metrics.padding + 16) * scale;
            const int x1 = (card.bounds.x + card.bounds.width - metrics.padding - 16) * scale;
            const int top = (card.bounds.y + metrics.card_radius) * scale;
            const int run = longest_plain_run(pixels, x0, x1, top, primary.y * scale);
            OA_CHECK(run > 0);
            OA_CHECK(run <= card.bounds.height * scale / 3);
            // The well's words reach across at least half of it, not a small badge.
            const int well_ink = widest_ink(
                pixels,
                x0,
                x1,
                card.art_bounds.y * scale,
                (card.art_bounds.y + card.art_bounds.height) * scale
            );
            OA_CHECK(well_ink >= (x1 - x0) / 2);
            // The line under the name says Not found.
            const kit::Rect& state = card.state_bounds;
            OA_CHECK(
                count_non_colour_pixels(
                    pixels,
                    state.x * scale,
                    state.y * scale,
                    state.width * scale,
                    state.height * scale,
                    kit::colour::panel.get()
                ) > 0
            );
        }
    }
}

/// The band is the neutral token. Changing the set afterwards changes the
/// token and leaves the drawn pixel.
void the_band_is_neutral() {
    kit::set_active_tone_set(kit::ToneSet::total_annihilation);
    const kit::Colour totala = kit::colour::band.get();
    oa::ui::frontend_renderer::Surface surface;
    surface.width = 640;
    surface.height = 480;
    surface.rgb.assign(static_cast<std::size_t>(surface.width) * surface.height * 3U, 0);
    const kit::Canvas canvas{&surface, {0, 0, 1, {}}, nullptr, {}};
    const picker::Screen screen = picker::open(machine(true, true, false, false), 640, 480);
    picker::draw(screen, canvas);
    const kit::Colour neutral = kit::colour::band.get();
    OA_CHECK(!(neutral == totala));
    OA_CHECK(surface.rgb[0] == neutral.r);
    OA_CHECK(surface.rgb[1] == neutral.g);
    OA_CHECK(surface.rgb[2] == neutral.b);
    kit::set_active_tone_set(kit::ToneSet::total_annihilation);
    const kit::Colour later = kit::colour::band.get();
    OA_CHECK(later == totala);
    OA_CHECK(surface.rgb[0] == neutral.r);
    OA_CHECK(surface.rgb[1] == neutral.g);
    OA_CHECK(surface.rgb[2] == neutral.b);
}

/// A button exactly 44 points wide is drawn; one under 44 points is refused.
void target_size_enforcement() {
    picker::Screen ok = picker::open(machine(true, false, false, false), 640, 480);
    ok.controls[0].width = 44;
    oa::ui::frontend_renderer::Surface surface;
    surface.width = 4;
    surface.height = 4;
    surface.rgb.assign(48, 1);
    const kit::Canvas canvas{&surface, {0, 0, 1, {}}, nullptr, {}};
    bool refused = false;
    try {
        picker::draw(ok, canvas);
    } catch (const std::logic_error&) {
        refused = true;
    }
    OA_CHECK(!refused);

    picker::Screen too_small = picker::open(machine(true, false, false, false), 640, 480);
    too_small.controls[0].height = 28;
    refused = false;
    try {
        picker::draw(too_small, canvas);
    } catch (const std::logic_error&) {
        refused = true;
    }
    OA_CHECK(refused);
}

} // namespace

int main() {
    each_state_of_each_game();
    state_descriptions_are_clear();
    a_phone_says_set_up();
    responsive_layout_and_proportions();
    card_places_and_the_smallest_room();
    card_art_is_whole_or_empty();
    pointer_hover_and_finger();
    smooth_high_dpi_and_button_styles();
    not_found_card_has_no_tall_empty_block();
    the_band_is_neutral();
    target_size_enforcement();
    return oa::test::check_exit_status();
}
