// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Each game in each state, responsive layout across window sizes and high
// pixel densities, typography hierarchy, button and focus styles, card art,
// and keyboard, gamepad, pointer and touch navigation.
#include "oa/ui/game_picker/picker.hpp"

#include "oa/platform/text_font.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/kit/artless.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/first_run.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/theme.hpp"
#include "oa/ui/paint/painter.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace picker = oa::ui::game_picker;
namespace kit = oa::ui::kit;
namespace paint = oa::ui::paint;

/// One machine, and where each card's buttons go. A game with a full install
/// has no demo button, and its case's demo is not looked at.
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
    std::vector<std::pair<std::string_view, picker::Action>> want{
        {"totala-play", item.totala_main}, {"kingdoms-play", item.kingdoms_main}
    };
    if (!item.installs.totala_full)
        want.emplace_back("totala-demo", item.totala_demo);
    if (!item.installs.kingdoms_full)
        want.emplace_back("kingdoms-demo", item.kingdoms_demo);
    want.emplace_back("quit", picker::Action::cancel);
    OA_CHECK(screen.control_count == static_cast<int>(want.size()));
    OA_CHECK(picker::targets_fit(screen));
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
    for (int index = 0; index < screen.control_count; ++index) {
        const auto& [id, action] = want[static_cast<std::size_t>(index)];
        const picker::Control& control = screen.controls[static_cast<std::size_t>(index)];
        OA_CHECK(std::string_view(control.id) == id);
        OA_CHECK(control.action == action);
        by_key(item.installs, index, action);
        by_pad(item.installs, index, action);
        by_pointer(item.installs, index, action);
        by_touch(item.installs, index, action);
        if (control.caption == picker::ButtonCaption::quit)
            continue;
        // A button stands in its own game's card, also when only one has a demo.
        const std::size_t card = id.starts_with("totala") ? 0 : 1;
        OA_CHECK(
            kit::wholly_in(
                {control.x, control.y, control.width, control.height}, screen.cards[card].bounds
            )
        );
    }
}

picker::Installs
machine(bool totala_full, bool kingdoms_full, bool totala_demo, bool kingdoms_demo) {
    picker::Installs installs;
    installs.totala_full = totala_full;
    installs.kingdoms_full = kingdoms_full;
    installs.totala_demo = totala_demo;
    installs.kingdoms_demo = kingdoms_demo;
    return installs;
}

/// Full install, demo only, and neither, for each game.
void each_state_of_each_game() {
    using enum picker::Place;
    const Case cases[] = {
        {
            machine(true, true, false, false),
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
        picker::state_description(picker::Presence::found, "Documents › Open Annihilation") ==
        "Found at Documents › Open Annihilation"
    );
    OA_CHECK(picker::state_description(picker::Presence::found, "") == "Found");
    OA_CHECK(picker::state_description(picker::Presence::demo_only, "") == "Demo only");
    OA_CHECK(
        picker::state_description(picker::Presence::not_found, "") ==
        "Point at your installed game folder, or play the demo."
    );
    picker::Installs installs = machine(true, false, false, true);
    installs.totala_folder = "/opt/ta";
    installs.kingdoms_folder = "/ignored";
    const picker::Screen screen = picker::open(installs);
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
        {960, 540},
        {1280, 540},
        {1280, 800},
        {1920, 1080},
        {2560, 1600},
    };
    for (const auto& [w, h] : sizes) {
        const picker::Screen screen = picker::open(machine(false, false, false, false), w, h);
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
        // Between the setup's header and its footer's rule.
        const kit::Metrics& frame = kit::compact_metrics;
        OA_CHECK(screen.title_bounds.y > frame.edge + frame.header_height);
        OA_CHECK(left.bounds.y + left.bounds.height < h - frame.edge - frame.footer_height);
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

/// Where the cards sit in the setup's room of 960 by 540 points, which 1920 by
/// 1080 pixels give, centred across the window, and the smallest room the
/// layout takes.
void card_places_and_the_smallest_room() {
    const picker::Screen screen = picker::open(machine(true, true, false, false), 960, 540);
    const picker::Card& left = screen.cards[0];
    const picker::Card& right = screen.cards[1];
    // Two full games need one row of buttons, so the whole menus fit.
    OA_CHECK(left.art_bounds.height == left.art_bounds.width * 3 / 4);
    OA_CHECK(left.bounds.width > 300 && left.bounds.width < 450);
    // As much room right of the cards as left of them, within a point.
    const int right_room = 960 - (right.bounds.x + right.bounds.width);
    OA_CHECK(std::abs(right_room - left.bounds.x) <= 1);
    // The same two cards with a missing game's second button.
    const picker::Screen missing = picker::open(machine(true, false, false, false), 960, 540);
    OA_CHECK(missing.cards[0].art_bounds.height < left.art_bounds.height);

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

/// The screen stands in the setup's own frame: its step in the header, Quit at
/// the setup's place in the footer, and no Back or Next, since a card's button
/// is the way on.
void the_frame_is_the_setups() {
    picker::Screen screen = picker::open(machine(true, true, false, false), 960, 540);
    kit::SetupChromeLook look = picker::chrome_look(screen);
    OA_CHECK(look.width == 960 && look.height == 540);
    OA_CHECK(look.skip == "Quit" && look.back.empty() && look.next.empty());
    // A start without the setup shows no step.
    OA_CHECK(look.step_count == 0 && look.page.empty() && look.brand);
    screen.step.name = "THE GAMES";
    screen.step.index = 2;
    screen.step.count = 4;
    screen.windowed = true;
    look = picker::chrome_look(screen);
    OA_CHECK(look.page == "Setup" && look.step_name == "THE GAMES");
    OA_CHECK(look.step_index == 2 && look.step_count == 4 && !look.brand);

    kit::SetupChromeLook setup;
    setup.width = 960;
    setup.height = 540;
    setup.skip = "Quit";
    const picker::Control& quit = screen.controls[2];
    OA_CHECK(quit.caption == picker::ButtonCaption::quit);
    const kit::Rect want = kit::setup_buttons(nullptr, setup).skip;
    OA_CHECK(quit.face.x == want.x && quit.face.y == want.y);
    OA_CHECK(quit.face.width == want.width && quit.face.height == want.height);
    OA_CHECK(kit::wholly_in(quit.face, {quit.x, quit.y, quit.width, quit.height}));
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

    // Two cards' Play, then Quit: three stops, round and round.
    screen = picker::open(both, 1280, 800);
    OA_CHECK(picker::press_key(screen, picker::Key::right) == picker::Action::none);
    OA_CHECK(screen.focus == 1);
    OA_CHECK(picker::press_key(screen, picker::Key::left) == picker::Action::none);
    OA_CHECK(screen.focus == 0);
    OA_CHECK(picker::press_key(screen, picker::Key::back_tab) == picker::Action::none);
    OA_CHECK(screen.focus == 2);
    OA_CHECK(picker::press_key(screen, picker::Key::enter) == picker::Action::cancel);
    OA_CHECK(picker::press_key(screen, picker::Key::tab) == picker::Action::none);
    OA_CHECK(screen.focus == 0);
    OA_CHECK(picker::press_pad(screen, picker::PadButton::right) == picker::Action::none);
    OA_CHECK(screen.focus == 1);
    OA_CHECK(picker::press_pad(screen, picker::PadButton::left) == picker::Action::none);
    OA_CHECK(screen.focus == 0);
    OA_CHECK(picker::press_pad(screen, picker::PadButton::left) == picker::Action::none);
    OA_CHECK(screen.focus == 2);
    OA_CHECK(picker::press_key(screen, picker::Key::escape) == picker::Action::cancel);
    OA_CHECK(picker::place_of(picker::Action::cancel) == picker::Place::cancel);
    OA_CHECK(picker::press_pad(screen, picker::PadButton::cancel) == picker::Action::cancel);

    screen.focus = -1;
    OA_CHECK(picker::press_key(screen, picker::Key::enter) == picker::Action::none);
    screen.focus = screen.control_count;
    OA_CHECK(picker::press_key(screen, picker::Key::enter) == picker::Action::none);
}

bool same_rgba(const paint::Rgba& got, paint::Rgba want) {
    return got.r == want.r && got.g == want.g && got.b == want.b;
}

int count_non_colour_pixels(
    const paint::Canvas& canvas, int x, int y, int width, int height, paint::Rgba background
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

/// Counts a box's pixels that differ from their row's first pixel in the
/// window, which is the ground alone.
int ink_on_the_ground(const paint::Canvas& canvas, const kit::Rect& box, int scale) {
    int count = 0;
    for (int row = box.y * scale; row < (box.y + box.height) * scale; ++row)
        for (int col = box.x * scale; col < (box.x + box.width) * scale; ++col)
            count += paint::pixel_at(canvas, col, row) == paint::pixel_at(canvas, 6 * scale, row)
                         ? 0
                         : 1;
    return count;
}

/// A picture of one colour.
picker::CardArt plain_picture(uint32_t width, uint32_t height, paint::Rgba ink) {
    picker::CardArt art;
    art.width = width;
    art.height = height;
    for (std::size_t i = 0; i < std::size_t{width} * height; ++i)
        art.rgba.insert(art.rgba.end(), {ink.r, ink.g, ink.b, uint8_t{255}});
    return art;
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

    picker::Screen screen = picker::open(machine(true, false, false, false), 1280, 800);
    // Attach synthetic art to the left card and leave the right card with the neutral plate.
    screen.cards[0].art = plain_picture(64, 48, {180, 40, 30});
    screen.logo = plain_picture(16, 16, {20, 60, 210});

    kit::Fonts type;
    type.modern = fonts.get();
    type.size_class = screen.size_class;

    // 1x: 1280x800 pixels.
    paint::Canvas canvas_1x = paint::make_canvas(1280, 800);
    paint::Painter painter_1x(canvas_1x);
    kit::Canvas kit_1x{.tones = &kit::olive_tones};
    kit_1x.fonts = &type;
    kit_1x.smooth.painter = &painter_1x;
    kit_1x.smooth.fonts = fonts.get();
    kit_1x.smooth.scale_percent = 100;
    picker::draw(screen, kit_1x);

    // The setup's plain ground, not a gradient of this screen's own.
    const paint::Rgba high = paint::pixel_at(canvas_1x, 6, 60);
    const paint::Rgba low = paint::pixel_at(canvas_1x, 6, 700);
    OA_CHECK(same_rgba(high, kit::colour::panel.in(kit::olive_tones)));
    OA_CHECK(same_rgba(low, kit::colour::panel.in(kit::olive_tones)));
    // The setup's bands above and below it.
    OA_CHECK(same_rgba(paint::pixel_at(canvas_1x, 640, 4), kit::colour::band.in(kit::olive_tones)));
    OA_CHECK(
        same_rgba(paint::pixel_at(canvas_1x, 300, 797), kit::colour::band.in(kit::olive_tones))
    );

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
    OA_CHECK(same_rgba(fill0, kit::colour::accent.in(kit::olive_tones)));

    // Secondary button uses the kit's outlined secondary style (raised border + raised face).
    const picker::Control& d0 = screen.controls[2];
    const paint::Rgba demo_border = paint::pixel_at(canvas_1x, d0.x, d0.y + d0.height / 2);
    const paint::Rgba demo_inside = paint::pixel_at(canvas_1x, d0.x + 12, d0.y + d0.height / 2);
    OA_CHECK(same_rgba(demo_border, kit::colour::raised_border.in(kit::olive_tones)));
    OA_CHECK(same_rgba(demo_inside, kit::colour::raised.in(kit::olive_tones)));

    // Single kit focus ring outside b0 (focus == 0): 1pt ring at focus_inset (2pt),
    // clear 1pt gap between button edge and ring, and none outside unfocused b1.
    const paint::Rgba ring_b0 = paint::pixel_at(canvas_1x, b0.x - 2, b0.y + b0.height / 2);
    const paint::Rgba gap_b0 = paint::pixel_at(canvas_1x, b0.x - 1, b0.y + b0.height / 2);
    const paint::Rgba around_b1 = paint::pixel_at(canvas_1x, b1.x - 2, b1.y + b1.height / 2);
    OA_CHECK(same_rgba(ring_b0, kit::colour::focus.in(kit::olive_tones)));
    OA_CHECK(same_rgba(gap_b0, kit::colour::panel.in(kit::olive_tones)));
    OA_CHECK(same_rgba(around_b1, kit::colour::panel.in(kit::olive_tones)));

    // Moving focus to a secondary button puts the same single ring around it.
    picker::Screen demo_focused = screen;
    demo_focused.focus = 2;
    paint::Canvas canvas_demo = paint::make_canvas(1280, 800);
    paint::Painter painter_demo(canvas_demo);
    kit::Canvas kit_demo = kit_1x;
    kit_demo.smooth.painter = &painter_demo;
    picker::draw(demo_focused, kit_demo);
    OA_CHECK(same_rgba(
        paint::pixel_at(canvas_demo, d0.x - 2, d0.y + d0.height / 2),
        kit::colour::focus.in(kit::olive_tones)
    ));
    OA_CHECK(same_rgba(
        paint::pixel_at(canvas_demo, b0.x - 2, b0.y + b0.height / 2),
        kit::colour::panel.in(kit::olive_tones)
    ));

    // Longer game name draws more ink than the shorter one.
    const auto& n0 = screen.cards[0].name_bounds;
    const auto& n1 = screen.cards[1].name_bounds;
    const int ink_left = count_non_colour_pixels(
        canvas_1x, n0.x, n0.y, n0.width, n0.height, kit::colour::panel.in(kit::olive_tones)
    );
    const int ink_right = count_non_colour_pixels(
        canvas_1x, n1.x, n1.y, n1.width, n1.height, kit::colour::panel.in(kit::olive_tones)
    );
    OA_CHECK(ink_left > 0);
    OA_CHECK(ink_left < ink_right);

    // 2x high-DPI: 2560x1600 pixels for the same 1280x800 point layout.
    paint::Canvas canvas_2x = paint::make_canvas(2560, 1600);
    paint::Painter painter_2x(canvas_2x);
    kit::Canvas kit_2x{.tones = &kit::olive_tones};
    kit_2x.fonts = &type;
    kit_2x.smooth.painter = &painter_2x;
    kit_2x.smooth.fonts = fonts.get();
    kit_2x.smooth.scale_percent = 200;
    picker::draw(screen, kit_2x);

    const int title_ink_1x = ink_on_the_ground(canvas_1x, screen.title_bounds, 1);
    const int title_ink_2x = ink_on_the_ground(canvas_2x, screen.title_bounds, 2);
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
        kit::Canvas canvas{.tones = &kit::olive_tones};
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
                    kit::colour::panel.in(kit::olive_tones)
                ) > 0
            );
        }
    }
}

/// A card whose game is not found shows its picture, and what to do on the
/// line under Not found.
void a_not_found_card_shows_its_menu_and_what_to_do() {
    const auto fonts =
        oa::platform::text_font::FontStack::open(oa::platform::text_font::bundled_font_directory());
    OA_CHECK(fonts != nullptr);
    if (!fonts)
        return;
    const auto second_line_ink = [&fonts](const picker::Installs& installs) {
        picker::Screen screen = picker::open(installs, 1280, 800);
        for (picker::Card& card : screen.cards)
            card.art = plain_picture(64, 48, {180, 40, 30});
        kit::Fonts type;
        type.modern = fonts.get();
        type.size_class = screen.size_class;
        paint::Canvas pixels = paint::make_canvas(1280, 800);
        paint::Painter painter(pixels);
        kit::Canvas canvas{.tones = &kit::olive_tones};
        canvas.fonts = &type;
        canvas.smooth.painter = &painter;
        canvas.smooth.fonts = fonts.get();
        picker::draw(screen, canvas);
        for (const picker::Card& card : screen.cards) {
            const kit::Rect& art = card.art_bounds;
            OA_CHECK(same_rgba(
                paint::pixel_at(pixels, art.x + art.width / 2, art.y + art.height / 2),
                {180, 40, 30}
            ));
        }
        const kit::Rect& state = screen.cards[1].state_bounds;
        return count_non_colour_pixels(
            pixels,
            state.x,
            state.y + state.height / 2,
            state.width,
            state.height / 2,
            kit::colour::panel.in(kit::olive_tones)
        );
    };
    OA_CHECK(second_line_ink(machine(false, false, false, false)) > 0);
    OA_CHECK(second_line_ink(machine(false, false, true, true)) == 0);
}

/// The rows of each 480-row menu its game's name is drawn in, on the pictures
/// in res/game-picker, stay whole in the low banner of a phone's window.
void a_low_banner_keeps_each_games_name() {
    constexpr paint::Rgba name_ink{200, 180, 40};
    constexpr paint::Rgba other_ink{10, 20, 120};
    constexpr std::array<std::pair<uint32_t, uint32_t>, 2> name_rows{{{120, 274}, {40, 178}}};
    picker::Screen screen = picker::open(machine(true, true, false, false), 852, 393);
    for (std::size_t i = 0; i < 2; ++i) {
        picker::CardArt& art = screen.cards[i].art;
        art = plain_picture(640, 480, other_ink);
        const picker::CardArt name =
            plain_picture(640, name_rows[i].second - name_rows[i].first, name_ink);
        std::copy(
            name.rgba.begin(),
            name.rgba.end(),
            art.rgba.begin() + static_cast<std::ptrdiff_t>(name_rows[i].first * 640U * 4U)
        );
    }
    paint::Canvas pixels = paint::make_canvas(852, 393);
    paint::Painter painter(pixels);
    kit::Canvas canvas{.tones = &kit::olive_tones};
    canvas.smooth.painter = &painter;
    picker::draw(screen, canvas);
    for (const picker::Card& card : screen.cards) {
        const kit::Rect& art = card.art_bounds;
        const int x = art.x + art.width / 2;
        OA_CHECK(art.height < art.width * 3 / 4);
        OA_CHECK(same_rgba(paint::pixel_at(pixels, x, art.y), other_ink));
        OA_CHECK(same_rgba(paint::pixel_at(pixels, x, art.y + art.height * 2 / 5), name_ink));
        OA_CHECK(same_rgba(paint::pixel_at(pixels, x, art.y + art.height - 1), other_ink));
    }
}

/// A cropped menu is cut a tenth of the way down for Kingdoms and 36 percent
/// of the way down for Total Annihilation. The pictures here hold each row's
/// own number as its red, so the banner's first pixel tells where it is cut.
void a_low_banner_is_cut_where_each_game_asks() {
    picker::Screen screen = picker::open(machine(true, true, false, false), 852, 393);
    picker::CardArt rows = plain_picture(640, 480, {0, 0, 0});
    for (std::size_t i = 0; i < rows.rgba.size(); i += 4)
        rows.rgba[i] = static_cast<uint8_t>(std::min<std::size_t>(i / (640U * 4U), 255U));
    screen.cards[0].art = rows;
    screen.cards[1].art = rows;
    paint::Canvas pixels = paint::make_canvas(852, 393);
    paint::Painter painter(pixels);
    kit::Canvas canvas{.tones = &kit::olive_tones};
    canvas.smooth.painter = &painter;
    picker::draw(screen, canvas);
    const auto first_row = [&](const picker::Card& card) {
        const kit::Rect& art = card.art_bounds;
        return int{paint::pixel_at(pixels, art.x + art.width / 2, art.y).r};
    };
    const kit::Rect& art = screen.cards[0].art_bounds;
    const int cut = 480 - art.height * 640 / art.width;
    OA_CHECK(cut > 60);
    OA_CHECK(std::abs(first_row(screen.cards[0]) - cut * 36 / 100) <= 2);
    OA_CHECK(std::abs(first_row(screen.cards[1]) - cut * 10 / 100) <= 2);
}

/// The screen is drawn in the setup's own tones, whatever set was active.
void the_ground_is_the_setups() {
    const paint::Rgba want = kit::olive_tones.panel;
    OA_CHECK(!(kit::grey_tones.panel == want));
    oa::ui::frontend_renderer::Surface surface;
    surface.width = 640;
    surface.height = 480;
    surface.rgb.assign(static_cast<std::size_t>(surface.width) * surface.height * 3U, 0);
    const kit::Canvas canvas{&surface, {0, 0, 1, {}}, nullptr, {}, &kit::olive_tones};
    const picker::Screen screen = picker::open(machine(true, true, false, false), 640, 480);
    picker::draw(screen, canvas);
    const std::size_t at = (60U * surface.width + 4U) * 3U;
    OA_CHECK(surface.rgb[at] == want.r);
    OA_CHECK(surface.rgb[at + 1] == want.g);
    OA_CHECK(surface.rgb[at + 2] == want.b);
}

/// A button exactly 44 points wide is drawn; one under 44 points is refused.
void target_size_enforcement() {
    picker::Screen ok = picker::open(machine(true, false, false, false), 640, 480);
    ok.controls[0].width = 44;
    oa::ui::frontend_renderer::Surface surface;
    surface.width = 4;
    surface.height = 4;
    surface.rgb.assign(48, 1);
    const kit::Canvas canvas{&surface, {0, 0, 1, {}}, nullptr, {}, &kit::olive_tones};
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
    the_frame_is_the_setups();
    card_art_is_whole_or_empty();
    pointer_hover_and_finger();
    smooth_high_dpi_and_button_styles();
    not_found_card_has_no_tall_empty_block();
    a_not_found_card_shows_its_menu_and_what_to_do();
    a_low_banner_keeps_each_games_name();
    a_low_banner_is_cut_where_each_game_asks();
    the_ground_is_the_setups();
    target_size_enforcement();
    return oa::test::check_exit_status();
}
