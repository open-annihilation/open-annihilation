// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the rows tell a player, one check a promise: a renderer just chosen
// says what it does; each effect's slider and each key repeat row has a hint
// of its own; a limit no player changes stands under who set it; Arrange…
// says what it waits for; Check again says what it found; the practice pad
// shows no key before one is pressed. And how the rows hold still: a section
// opens at its top, a drop-down's list is as tall as its field and lies
// beside it, Controls' fields are one width, Look moves no row, and each
// kind of registered page has its own icon.

#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/rows.hpp"
#include "oa/ui/kit/theme.hpp"

#include "geometry.hpp"
#include "section_icons.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <iterator>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace settings = oa::ui::engine_settings;
namespace geometry = oa::ui::engine_settings::geometry;
namespace kit = oa::ui::kit;

using settings::Page;
using settings::Setting;

/// Opens a section, every section and row listed.
///
/// @param page the section
/// @param look the look
/// @param size_class the size class
/// @return the dialog
settings::Dialog opened(
    Page page,
    settings::Look look = settings::Look::modern,
    kit::SizeClass size_class = kit::SizeClass::compact
) {
    settings::EngineSettings stored{};
    stored.look = look;
    settings::Dialog dialog;
    settings::open_dialog(
        dialog,
        stored,
        stored,
        {},
        "v0.2.0",
        page,
        {},
        settings::highest_unit_limit,
        {},
        nullptr,
        true,
        true,
        true
    );
    settings::set_dialog_size_class(dialog, size_class);
    return dialog;
}

/// Returns the row of a setting on the open section.
///
/// @param dialog the dialog
/// @param setting the setting
/// @return the row; none when the section has none
std::optional<geometry::Row> row_of(const settings::Dialog& dialog, Setting setting) {
    for (const geometry::Row& row : geometry::open_rows(dialog).rows.rows)
        if (row.setting == setting)
            return row;
    return std::nullopt;
}

/// Returns every text of the open section and the words round it, one after
/// another, a broken line's parts joined.
///
/// @param dialog the dialog
/// @return the texts
std::string said(const settings::Dialog& dialog) {
    std::string text;
    for (const settings::LayoutPart& part : settings::dialog_layout(dialog))
        text += part.text + " ";
    return text;
}

/// Returns the texts right under a row's label: its hint, its lines joined.
///
/// @param dialog the dialog
/// @param setting the row's setting
/// @return the hint; empty for none
std::string hint_of(settings::Dialog dialog, Setting setting) {
    int32_t& scroll = dialog.scroll[static_cast<std::size_t>(dialog.page)];
    scroll = 0;
    auto row = row_of(dialog, setting);
    OA_CHECK(row.has_value());
    if (!row)
        return {};
    scroll = std::min(row->top - geometry::sizes_of(dialog).view.y, settings::scroll_limit(dialog));
    row = row_of(dialog, setting);
    const auto parts = settings::dialog_layout(dialog);
    std::string hint;
    for (std::size_t line = 0; row && line < row->hint_lines; ++line)
        for (const settings::LayoutPart& part : parts)
            if (part.rect.x == row->hints[line].x && part.rect.y == row->hints[line].y &&
                !part.text.empty())
                hint += (hint.empty() ? "" : " ") + part.text;
    return hint;
}

void a_renderer_just_chosen_says_what_it_does() {
    settings::Dialog dialog = opened(Page::graphics);
    dialog.acceleration.renderer = settings::Renderer::full_3d;
    dialog.opened.renderer = settings::Renderer::full_3d;
    dialog.chosen.renderer = settings::Renderer::full_3d;
    const std::string in_use = hint_of(dialog, Setting::renderer);
    dialog.chosen.renderer = settings::Renderer::hardware_2d;
    const std::string chosen = hint_of(dialog, Setting::renderer);
    OA_CHECK(chosen != in_use);
    OA_CHECK(chosen.starts_with("Hardware 2D: the graphics card scales the picture."));
    OA_CHECK(chosen.ends_with("Takes effect when you press OK."));
    dialog.chosen.renderer = settings::Renderer::software;
    OA_CHECK(hint_of(dialog, Setting::renderer).starts_with("Software"));
    dialog.chosen.renderer = settings::Renderer::full_3d;
    OA_CHECK(hint_of(dialog, Setting::renderer) == in_use);
}

void every_effect_and_repeat_row_has_a_hint_of_its_own() {
    std::set<std::string> hints;
    const settings::Dialog graphics = opened(Page::graphics);
    constexpr std::array kEffects{
        Setting::weapon_lighting,
        Setting::nanolathe_lighting,
        Setting::wreck_glow,
        Setting::heat_distortion,
        Setting::water_ripples,
        Setting::coastal_waves,
        Setting::underwater_shimmer,
        Setting::naval_reflections,
    };
    for (const Setting effect : kEffects) {
        const std::string hint = hint_of(graphics, effect);
        OA_CHECK(hint.find("100% is normal") != std::string::npos);
        hints.insert(hint);
    }
    OA_CHECK(hints.size() == kEffects.size());
    settings::Dialog keys = opened(Page::accessibility);
    const std::string delay = hint_of(keys, Setting::repeat_delay);
    const std::string rate = hint_of(keys, Setting::repeat_rate);
    OA_CHECK(!delay.empty() && !rate.empty() && delay != rate);
}

void a_grey_choice_and_a_locked_button_say_why() {
    const settings::Dialog units = opened(Page::graphics);
    OA_CHECK(hint_of(units, Setting::zoomed_out_units).ends_with("Icons cannot be chosen yet."));
    settings::Dialog dialog = opened(Page::accessibility);
    dialog.chosen.move_overlays = false;
    auto row = row_of(dialog, Setting::arrange_overlays);
    OA_CHECK(row && row->lock == settings::Lock::needs_move_overlays);
    if (row)
        dialog.scroll[static_cast<std::size_t>(Page::accessibility)] =
            row->top - geometry::sizes_of(dialog).view.y;
    OA_CHECK(said(dialog).find("Needs Move overlays") != std::string::npos);
    dialog.chosen.move_overlays = true;
    row = row_of(dialog, Setting::arrange_overlays);
    OA_CHECK(row && row->lock == settings::Lock::none);
}

void the_limits_stand_under_who_set_them() {
    settings::Dialog dialog = opened(Page::common_tweaks);
    const auto end = [&dialog] {
        dialog.scroll[static_cast<std::size_t>(Page::common_tweaks)] = 100000;
        return said(dialog);
    };
    OA_CHECK(end().find("SET BY THE GAME") != std::string::npos);
    dialog.mod_limits.mod = true;
    OA_CHECK(end().find("SET BY THE MOD") != std::string::npos);
    OA_CHECK(hint_of(dialog, Setting::weapon_types) == "Every player in a game has the same.");
    OA_CHECK(hint_of(dialog, Setting::sides).empty());
    // A game that leaves both limits out has nothing under the heading, and
    // shows none.
    static constexpr std::array kNoLimits{Setting::weapon_types, Setting::sides};
    dialog.left_out = kNoLimits;
    OA_CHECK(end().find("SET BY") == std::string::npos);
}

void check_again_says_what_it_found() {
    settings::Dialog dialog = opened(Page::game_content);
    settings::GameContentRow bundle;
    bundle.id = "totala";
    bundle.name = "Total Annihilation";
    bundle.check = "Installed · not checked";
    dialog.game_content.push_back(bundle);
    const std::string found = "Checked. Every file OA copied is right.";
    const auto all = [&dialog] {
        dialog.scroll[static_cast<std::size_t>(Page::game_content)] = 100000;
        return said(dialog);
    };
    OA_CHECK(all().find("Checked.") == std::string::npos);
    const std::size_t rows = geometry::open_rows(dialog).rows.rows.size();
    dialog.game_content_result = found;
    OA_CHECK(all().find("Checked.") != std::string::npos);
    OA_CHECK(geometry::open_rows(dialog).rows.rows.size() == rows);
}

void the_pad_shows_no_key_before_one_is_pressed() {
    settings::Dialog dialog = opened(Page::accessibility);
    dialog.scroll[static_cast<std::size_t>(Page::accessibility)] = 100000;
    const auto caps = [&dialog] {
        const kit::DisplayList list = geometry::dialog_list(dialog, nullptr);
        return std::ranges::count_if(list.items, [](const kit::Item& item) {
            return item.text == "Shift" || item.text == "A";
        });
    };
    dialog.chosen.sticky_modifiers = true;
    OA_CHECK(caps() == 0);
    settings::PracticeKey shift;
    shift.modifier = settings::PracticeModifier::shift;
    shift.label = "Shift";
    OA_CHECK(
        settings::dialog_practice_key(dialog, shift, true, 0) == settings::DialogAction::redraw
    );
    OA_CHECK(caps() == 1);
}

void a_colour_chip_has_an_edge() {
    settings::Dialog dialog = opened(Page::accessibility);
    // Each chip is a square of its colour on a square two points larger.
    int edged = 0;
    for (int32_t scroll = 0; scroll <= settings::scroll_limit(dialog); scroll += 40) {
        dialog.scroll[static_cast<std::size_t>(Page::accessibility)] = scroll;
        const auto items = geometry::dialog_list(dialog, nullptr).items;
        for (std::size_t at = 1; at < items.size(); ++at) {
            const kit::Rect& chip = items[at].rect;
            const kit::Rect& edge = items[at - 1].rect;
            if (chip.width == 12 && chip.height == 12 && edge.width == 14 && edge.height == 14 &&
                edge.x == chip.x - 1 && edge.y == chip.y - 1)
                ++edged;
        }
    }
    OA_CHECK(edged >= 10);
}

void a_section_opens_at_its_top() {
    settings::Dialog dialog = opened(Page::graphics);
    int32_t& scroll = dialog.scroll[static_cast<std::size_t>(Page::graphics)];
    scroll = 60;
    const auto press = [&dialog](Page page) {
        const auto entry = geometry::dialog_list_item(dialog, page);
        const int32_t x = entry.x + entry.width / 2;
        const int32_t y = entry.y + entry.height / 2;
        static_cast<void>(settings::dialog_pointer_down(dialog, x, y));
        static_cast<void>(settings::dialog_pointer_up(dialog, x, y));
        OA_CHECK(dialog.page == page);
    };
    press(Page::graphics);
    OA_CHECK(scroll == 60);
    press(Page::controls);
    press(Page::graphics);
    OA_CHECK(scroll == 0);
}

void an_open_list_is_as_tall_as_its_field_and_lies_beside_it() {
    for (const kit::SizeClass size_class :
         {kit::SizeClass::compact, kit::SizeClass::regular, kit::SizeClass::large}) {
        const settings::Dialog dialog =
            opened(Page::user_interface, settings::Look::modern, size_class);
        const geometry::Sizes sized = geometry::sizes_of(dialog);
        const kit::Metrics& metrics = kit::metrics_of(size_class);
        OA_CHECK(geometry::menu_rows(sized, 2).height == metrics.control_height);
        // The four window sizes show at once, larger than the classic look's.
        const kit::MenuRows four = geometry::menu_rows(sized, 4);
        OA_CHECK(four.most >= 4 && four.height > kit::MenuRows{}.height);
        const kit::MenuRows many = geometry::menu_rows(sized, 20);
        OA_CHECK(many.height >= kit::MenuRows{}.height && many.most >= 5);
        // Wherever its field stands in the section, the list covers no part
        // of the field and stays inside the section.
        for (int32_t top = sized.view.y; top + metrics.text_field_height <= sized.footer_rule_row;
             ++top) {
            const oa::ui::frontend_renderer::SourceRect field{
                sized.content_left, top, 200, metrics.text_field_height
            };
            for (const std::size_t choices : {2U, 4U, 6U, 20U}) {
                const auto list = geometry::choice_list(field, choices, sized);
                OA_CHECK(list.y >= field.y + field.height || list.y + list.height <= field.y);
                OA_CHECK(list.y >= sized.body_top);
                OA_CHECK(list.y + list.height <= sized.footer_rule_row);
            }
        }
    }
}

void controls_fields_are_one_width() {
    settings::Dialog dialog = opened(Page::controls);
    std::set<int32_t> widths;
    int fields = 0;
    for (const geometry::Row& row : geometry::open_rows(dialog).rows.rows)
        if (row.setting == Setting::max_zoom_out || row.setting == Setting::max_zoom_in ||
            row.setting == Setting::key_layout_for_mod) {
            ++fields;
            widths.insert(row.control_area.width);
        }
    OA_CHECK(fields >= 2 && widths.size() == 1);
}

void choosing_a_look_moves_no_row() {
    for (const settings::Look look : {settings::Look::modern, settings::Look::classic}) {
        settings::Dialog dialog = opened(Page::user_interface, look);
        const auto before = geometry::open_rows(dialog).rows.rows;
        dialog.chosen.look =
            look == settings::Look::modern ? settings::Look::classic : settings::Look::modern;
        const auto after = geometry::open_rows(dialog).rows.rows;
        OA_CHECK(before.size() == after.size());
        for (std::size_t at = 0; at < std::min(before.size(), after.size()); ++at) {
            OA_CHECK(before[at].top == after[at].top);
            OA_CHECK(before[at].control_area.y == after[at].control_area.y);
            OA_CHECK(before[at].control_area.height == after[at].control_area.height);
        }
    }
}

void a_long_registered_page_shows_its_scroll_bar() {
    std::vector<kit::PreferenceRow> rows(
        20, kit::preference_toggle("row", "Row", "check.row", "1")
    );
    settings::RegisteredPage page;
    page.id = page.title = "one";
    page.owner = "Check";
    page.rows = rows.data();
    const auto bar = [&page](std::size_t count, bool drag) {
        page.row_count = count;
        settings::Dialog dialog = opened(Page::controls);
        settings::set_registered_pages(dialog, std::span(&page, 1), {});
        dialog.page = Page::registered;
        const kit::DisplayList list = geometry::dialog_list(dialog, nullptr);
        const kit::Control* found =
            kit::control_of(list, kit::control_named(list, "settings.scroll-bar"));
        if (found != nullptr && drag) {
            // A press at the bar's foot goes to the page's end.
            const int32_t x = found->rect.x + found->rect.width / 2;
            const int32_t y = found->rect.y + found->rect.height - 1;
            static_cast<void>(settings::dialog_pointer_down(dialog, x, y));
            static_cast<void>(settings::dialog_pointer_up(dialog, x, y));
            OA_CHECK(dialog.scroll[static_cast<std::size_t>(Page::registered)] > 100);
        }
        return found != nullptr;
    };
    OA_CHECK(!bar(1, false));
    OA_CHECK(bar(rows.size(), true));
}

void each_kind_of_registered_page_has_its_icon() {
    namespace icons = settings::icons;
    using settings::PageIcon;
    std::set<std::vector<uint8_t>> seen;
    for (const PageIcon icon : {PageIcon::window, PageIcon::play, PageIcon::packages}) {
        const auto& picture = icons::registered_icon(icon, icons::Tone::quiet, &kit::olive_tones);
        std::vector<uint8_t> pixels(picture.pixels.begin(), picture.pixels.end());
        OA_CHECK(std::ranges::any_of(pixels, [](uint8_t value) { return value != 0; }));
        // Another table's icon is kept beside this one, not in its place.
        const auto& other = icons::registered_icon(icon, icons::Tone::quiet, &kit::parchment_tones);
        OA_CHECK(!std::ranges::equal(other.pixels, pixels));
        OA_CHECK(
            std::ranges::equal(
                icons::registered_icon(icon, icons::Tone::quiet, &kit::olive_tones).pixels, pixels
            )
        );
        seen.insert(std::move(pixels));
    }
    OA_CHECK(seen.size() == 3);
}

} // namespace

int main() {
    a_renderer_just_chosen_says_what_it_does();
    every_effect_and_repeat_row_has_a_hint_of_its_own();
    a_grey_choice_and_a_locked_button_say_why();
    the_limits_stand_under_who_set_them();
    check_again_says_what_it_found();
    the_pad_shows_no_key_before_one_is_pressed();
    a_colour_chip_has_an_edge();
    a_section_opens_at_its_top();
    an_open_list_is_as_tall_as_its_field_and_lies_beside_it();
    controls_fields_are_one_width();
    choosing_a_look_moves_no_row();
    a_long_registered_page_shows_its_scroll_bar();
    each_kind_of_registered_page_has_its_icon();
    return oa::test::check_exit_status();
}
