// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How the dialog looks in the modern look, one check a promise: every
// section's buttons are one kind, each in a row that says what it does; Game
// Content names the folder the game plays from; a hint always stands as far
// under its label and as far over its control; one heading names each group;
// a phone's dialog fills its room, with nothing to touch lower than a finger
// needs; Developer scrolls as one list; Accessibility's rows are as wide as
// every section's; and a game with sound options lists them under Sound, in
// percent.

#include "oa/data/languages.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/rows.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/kit/theme.hpp"

#include "geometry.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace {

namespace settings = oa::ui::engine_settings;
namespace geometry = oa::ui::engine_settings::geometry;
namespace kit = oa::ui::kit;

using settings::Page;
using settings::Setting;

constexpr std::array<kit::SizeClass, 3> kClasses{
    kit::SizeClass::compact, kit::SizeClass::regular, kit::SizeClass::large
};

/// Opens a section in the modern look, every section and row listed.
///
/// @param page the section
/// @param size_class the size class
/// @return the dialog
settings::Dialog opened(Page page, kit::SizeClass size_class = kit::SizeClass::compact) {
    settings::EngineSettings modern{};
    modern.look = settings::Look::modern;
    settings::Dialog dialog;
    settings::open_dialog(
        dialog,
        modern,
        modern,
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

/// Returns the rows of the open section.
///
/// @param dialog the dialog
/// @return the rows, placed
std::vector<geometry::Row> rows_of(const settings::Dialog& dialog) {
    return geometry::open_rows(dialog).rows.rows;
}

/// Returns the row of a setting.
///
/// @param dialog the dialog, its section open
/// @param setting the setting
/// @return the row; an empty one when the section has none
geometry::Row row_of(const settings::Dialog& dialog, Setting setting) {
    for (const geometry::Row& row : rows_of(dialog))
        if (row.setting == setting)
            return row;
    OA_CHECK(false);
    return {};
}

/// Tells whether the dialog shows a text, whole or as the start of a line.
///
/// @param dialog the dialog
/// @param text the text
/// @return true when a part shows it
bool shows(const settings::Dialog& dialog, std::string_view text) {
    const auto parts = settings::dialog_layout(dialog);
    return std::any_of(parts.begin(), parts.end(), [&](const settings::LayoutPart& part) {
        return part.text.starts_with(text);
    });
}

/// One bundle, as Game Content lists it.
///
/// @return the bundle
settings::GameContentRow bundle() {
    settings::GameContentRow row;
    row.id = "totala";
    row.name = "Total Annihilation";
    row.size = "188 MB";
    row.check = "All files match";
    return row;
}

void game_contents_buttons_are_every_sections_and_say_what_they_do() {
    for (const kit::SizeClass size_class : kClasses) {
        const int32_t height =
            row_of(opened(Page::user_interface, size_class), Setting::reset_window_positions)
                .control_area.height;
        OA_CHECK(height == kit::metrics_of(size_class).control_height);
        settings::Dialog dialog = opened(Page::game_content, size_class);
        dialog.game_content.push_back(bundle());
        int buttons = 0;
        for (const geometry::Row& row : rows_of(dialog)) {
            if (row.control_area.width <= 0)
                continue;
            ++buttons;
            OA_CHECK(row.control_area.height == height);
            OA_CHECK(row.label.width > 0);
        }
        OA_CHECK(buttons == 3);
        dialog.scroll[static_cast<std::size_t>(Page::game_content)] = 100000;
        for (const std::string_view name :
             {"Check the files", "Copy the files", "Show the files", "Restore defaults"})
            OA_CHECK(shows(dialog, name));
        OA_CHECK(!shows(dialog, "RESTORE DEFAULTS"));
    }
}

void game_content_names_the_folder_the_game_plays_from() {
    settings::Dialog dialog = opened(Page::game_content, kit::SizeClass::large);
    dialog.game_content.push_back(bundle());
    dialog.game_content_folder = "/games/ta";
    dialog.game_content_own_copy = false;
    OA_CHECK(shows(dialog, "Game folder"));
    OA_CHECK(shows(dialog, "/games/ta"));
    OA_CHECK(shows(dialog, "OA plays the files where they are"));
    OA_CHECK(!shows(dialog, "This is OA's own copy."));
    dialog.game_content_folder = "/home/player/Documents/Open Annihilation/games/totala";
    dialog.game_content_own_copy = true;
    OA_CHECK(shows(dialog, "This is OA's own copy."));
    OA_CHECK(!shows(dialog, "OA plays the files where they are"));
}

void every_hint_stands_as_far_from_its_label_and_its_control() {
    for (const kit::SizeClass size_class : kClasses) {
        for (const Page page :
             {Page::controls,
              Page::common_tweaks,
              Page::language,
              Page::graphics,
              Page::user_interface,
              Page::accessibility}) {
            for (const geometry::Row& row : rows_of(opened(page, size_class))) {
                // A lock that dropped under its label has the line between.
                if (row.hint_lines == 0 || row.label.width <= 0 ||
                    row.lock_area.y > row.label.y + row.label.height / 2)
                    continue;
                const auto& first = row.hints[0];
                const auto& last = row.hints[row.hint_lines - 1];
                const bool label_gap =
                    first.y - (row.label.y + row.label.height) == geometry::hint_gap;
                OA_CHECK(label_gap);
                const bool under = row.control_area.y >= last.y + last.height;
                const bool control_gap =
                    !under || row.control_area.width <= 0 ||
                    row.control_area.y - (last.y + last.height) == kit::control_gap;
                OA_CHECK(control_gap);
                if (!label_gap || !control_gap)
                    std::cerr << "class " << static_cast<int>(size_class) << " section "
                              << static_cast<int>(page) << " row "
                              << geometry::label_of(row.setting) << '\n';
            }
        }
    }
}

/// Every hint goes to its row whole, so the row's own width is all that
/// wraps it: it takes the lines its sentence takes there, and no more.
void a_hint_is_wrapped_only_by_its_row() {
    constexpr std::string_view gallery =
        "Every part of OA's own screens, in each of its states, at this size.";
    constexpr std::string_view welcome =
        "Walk through the language, online features and the OA buttons again.";
    for (const kit::SizeClass size_class : kClasses) {
        for (const auto& [page, setting, hint] :
             {std::tuple{Page::developer, Setting::kit_gallery, gallery},
              std::tuple{Page::system, Setting::welcome_setup, welcome}}) {
            const geometry::TextWidth measured{[](std::string_view text) {
                return 5 * static_cast<int32_t>(text.size());
            }};
            const auto rows =
                geometry::open_rows(opened(page, size_class), &measured, nullptr, &measured)
                    .rows.rows;
            const auto row = std::ranges::find(rows, setting, &geometry::Row::setting);
            OA_CHECK(row != rows.end());
            if (row != rows.end())
                OA_CHECK(row->hint_lines == kit::wrap(hint, row->hints[0].width, measured).size());
        }
    }
}

void graphics_opens_under_one_heading() {
    const settings::Dialog dialog = opened(Page::graphics);
    int headings = 0;
    for (const auto& part : settings::dialog_layout(dialog))
        if (part.text.starts_with("GRAPHICS"))
            ++headings;
    OA_CHECK(headings == 1);
    OA_CHECK(rows_of(dialog).front().setting == Setting::renderer);
}

void a_phones_dialog_fills_its_room_with_controls_a_finger_can_touch() {
    constexpr kit::Point room{852, 393};
    for (const Page page :
         {Page::controls,
          Page::common_tweaks,
          Page::language,
          Page::graphics,
          Page::user_interface,
          Page::touch,
          Page::controller,
          Page::developer,
          Page::downloads,
          Page::updates,
          Page::accessibility,
          Page::replays,
          Page::game_content}) {
        settings::Dialog dialog = opened(page);
        dialog.phone_room = room;
        dialog.game_content.push_back(bundle());
        const geometry::Sizes sized = geometry::sizes_of(dialog);
        OA_CHECK(sized.dialog_width == room.x && sized.dialog_height == room.y);
        const kit::DisplayList list = geometry::dialog_list(dialog, nullptr);
        for (const kit::Control& control : list.controls) {
            // A scroll bar is dragged anywhere along its length.
            if (control.kind == kit::ControlKind::scroll_bar ||
                control.kind == kit::ControlKind::area)
                continue;
            const bool tall = control.rect.height >= kit::touch_target;
            OA_CHECK(tall);
            if (!tall)
                std::cerr << control.name << " is " << control.rect.height << " points high\n";
        }
    }
    // An open menu's items are as tall, and all of it stands in the dialog.
    settings::Dialog dialog = opened(Page::language);
    dialog.phone_room = room;
    const geometry::Row language = row_of(dialog, Setting::language);
    const kit::Point at{language.control_area.x + 4, language.control_area.y + 4};
    OA_CHECK(
        settings::dialog_pointer_down(dialog, at.x, at.y) != settings::DialogAction::changed &&
        settings::dialog_pointer_up(dialog, at.x, at.y) != settings::DialogAction::changed
    );
    OA_CHECK(dialog.open_list == language.control);
    const auto sized = geometry::sizes_of(dialog);
    const std::size_t count = geometry::choice_count(dialog, Setting::language);
    const auto menu = geometry::choice_list(language.control_area, count, sized);
    OA_CHECK(menu.y >= 0 && menu.y + menu.height <= room.y);
    OA_CHECK(geometry::choice_item(menu, 0, count, sized).height >= kit::touch_target);
}

void developer_scrolls_as_one_list() {
    for (const kit::SizeClass size_class : kClasses) {
        settings::Dialog dialog = opened(Page::developer, size_class);
        const auto sized = geometry::sizes_of(dialog);
        const auto top = geometry::open_rows(dialog);
        // The whole section scrolls: its view is every section's view, and
        // the switches at its top leave it with the list under them.
        OA_CHECK(top.area.view.y == sized.view.y && top.area.view.height == sized.view.height);
        OA_CHECK(top.limit > 0);
        dialog.scroll[static_cast<std::size_t>(Page::developer)] = 60;
        const auto moved = geometry::open_rows(dialog);
        OA_CHECK(moved.rows.rows[0].top == top.rows.rows[0].top - 60);
        OA_CHECK(moved.list.rows[0].top == top.list.rows[0].top - 60);
        // Its names are as large as every row's.
        OA_CHECK(top.list.rows[0].height >= kit::metrics_of(size_class).control_height);
        int bars = 0;
        for (const kit::Control& control : geometry::dialog_list(dialog, nullptr).controls)
            if (control.kind == kit::ControlKind::scroll_bar)
                ++bars;
        OA_CHECK(bars == 1);
    }
    OA_CHECK(shows(opened(Page::developer, kit::SizeClass::large), "Your own changes to the mod"));
}

void accessibilitys_rows_are_as_wide_as_every_sections() {
    for (const kit::SizeClass size_class : kClasses) {
        const settings::Dialog dialog = opened(Page::accessibility, size_class);
        const geometry::Sizes sized = geometry::sizes_of(dialog);
        for (const Setting setting : {Setting::shape_cues, Setting::always_show_focus}) {
            const geometry::Row row = row_of(dialog, setting);
            OA_CHECK(row.control_area.x + row.control_area.width == sized.content_right);
        }
    }
}

void hints_are_in_plain_words() {
    const settings::EngineSettings shown{};
    const std::string fonts =
        std::string(geometry::hint_line(Setting::modern_fonts, shown, {}, 0)) +
        std::string(geometry::hint_line(Setting::modern_fonts, shown, {}, 1));
    OA_CHECK(fonts.find("internationalization") == std::string::npos);
    OA_CHECK(fonts.find("Clearer letters") != std::string::npos);
    settings::EngineSettings zoom{};
    zoom.max_zoom_out = settings::ZoomOutLimit::automatic;
    const std::string out(geometry::hint_line(Setting::max_zoom_out, zoom, {}, 0));
    OA_CHECK(out.starts_with("Zooms out to 1/6 of normal size"));
}

/// The Classic look says when the game's fonts lack the language's letters,
/// and Language says that most words in the game's pictures stay English.
void hints_say_what_a_language_does_not_change() {
    namespace languages = oa::data::languages;
    settings::Dialog dialog = opened(Page::user_interface);
    dialog.chosen.look = settings::Look::classic;
    const auto look = [&dialog] { return geometry::row_hint(dialog, Setting::look, 0).text; };
    const auto language = [&dialog] {
        return geometry::row_hint(dialog, Setting::language, 0).text;
    };
    OA_CHECK(look() == "OA's screens in the game's own bitmap fonts.");
    OA_CHECK(language().find("pictures") == std::string::npos);
    for (const char* tag : {"de", "fr", "es", "it"}) {
        dialog.chosen.language = tag;
        OA_CHECK(look() == "OA's screens in the game's own bitmap fonts.");
        OA_CHECK(language().ends_with("Most words in its pictures stay English."));
    }
    // A language the operating system chooses, drawn in the modern fonts.
    languages::Language chinese = languages::english();
    chinese.tag = "zh-Hans";
    chinese.needs = languages::TextNeeds::modern_fonts;
    chinese.source = languages::Source::installed;
    dialog.system_language = &chinese;
    dialog.chosen.language = std::string(languages::system_choice);
    OA_CHECK(look().find("They lack this language's letters") != std::string::npos);
    OA_CHECK(language().find("pictures") == std::string::npos);
    dialog.chosen.look = settings::Look::modern;
    OA_CHECK(look().find("lack") == std::string::npos);
}

/// The Language field is as wide before the packages' list arrives as after,
/// in a language whose heading over them is long.
void the_language_field_keeps_its_width() {
    // Seven points a character and nine a W, about the modern look's label
    // type. One width for all would be taken for the estimate, whose fields
    // do not grow.
    const auto measure = [](std::string_view text) {
        return static_cast<int32_t>(kit::character_count(text)) * 7 +
               static_cast<int32_t>(std::count(text.begin(), text.end(), 'W')) * 2;
    };
    const geometry::TextWidth width{measure};
    settings::Dialog dialog = opened(Page::language);
    constexpr int32_t section = 700;
    const auto field = [&] {
        return geometry::row_view(
                   dialog, Setting::language, settings::Lock::none, false, width, section, &width
        )
            .control_width;
    };
    const int32_t before = field();
    settings::AvailableLanguage pack;
    pack.tag = "pt-BR";
    pack.endonym = "Português do Brasil, completo";
    pack.endonym_drawable = true;
    dialog.available_languages = {pack};
    OA_CHECK(measure(pack.endonym) > geometry::choice_width);
    OA_CHECK(field() == before);
}

void a_game_with_sound_options_lists_them_under_sound_in_percent() {
    settings::Dialog dialog = opened(Page::controls);
    dialog.game_controls = true;
    constexpr std::array kSound{
        Setting::effects_volume, Setting::music_volume, Setting::music_enabled, Setting::unit_speech
    };
    // Not among the keys and the mouse.
    for (const geometry::Row& row : rows_of(dialog))
        OA_CHECK(std::find(kSound.begin(), kSound.end(), row.setting) == kSound.end());
    OA_CHECK(shows(dialog, "Sound"));

    dialog.page = Page::sound;
    dialog.chosen.effects_volume = 32;
    dialog.chosen.music_volume = 127;
    const auto rows = rows_of(dialog);
    OA_CHECK(rows.size() == kSound.size());
    for (std::size_t at = 0; at < std::min(rows.size(), kSound.size()); ++at)
        OA_CHECK(rows[at].setting == kSound[at]);
    OA_CHECK(shows(dialog, "50%"));
    OA_CHECK(shows(dialog, "100%"));
    for (const std::string_view scale : {"0 to 64.", "0 to 127."})
        OA_CHECK(!shows(dialog, scale));

    // A game without them has no such section.
    settings::Dialog without = opened(Page::controls);
    OA_CHECK(!shows(without, "Sound"));
}

void the_section_list_stands_whole_where_it_nearly_fits() {
    // Kingdoms' settings list Sound too, and none of the touch or controller
    // sections on a computer without them.
    settings::EngineSettings modern{};
    modern.look = settings::Look::modern;
    settings::Dialog dialog;
    settings::open_dialog(dialog, modern, modern, {}, "v0.2.0", Page::controls);
    dialog.game_controls = true;
    for (const kit::SizeClass size_class : kClasses) {
        settings::set_dialog_size_class(dialog, size_class);
        const auto nav = geometry::nav_layout(dialog);
        OA_CHECK(nav.limit == 0);
    }
    // The game's own three pages stand under its name. Compact has no room for
    // so many and scrolls.
    std::vector<settings::RegisteredPage> own(3);
    for (std::size_t at = 0; at < own.size(); ++at) {
        own[at].id = "own-" + std::to_string(at);
        own[at].title = "Own";
        own[at].owner = "Kingdoms";
    }
    settings::set_registered_pages(dialog, own, {});
    for (const kit::SizeClass size_class : {kit::SizeClass::regular, kit::SizeClass::large}) {
        settings::set_dialog_size_class(dialog, size_class);
        OA_CHECK(geometry::nav_layout(dialog).limit == 0);
    }
}

} // namespace

int main() {
    game_contents_buttons_are_every_sections_and_say_what_they_do();
    game_content_names_the_folder_the_game_plays_from();
    every_hint_stands_as_far_from_its_label_and_its_control();
    a_hint_is_wrapped_only_by_its_row();
    graphics_opens_under_one_heading();
    a_phones_dialog_fills_its_room_with_controls_a_finger_can_touch();
    developer_scrolls_as_one_list();
    accessibilitys_rows_are_as_wide_as_every_sections();
    hints_are_in_plain_words();
    hints_say_what_a_language_does_not_change();
    the_language_field_keeps_its_width();
    a_game_with_sound_options_lists_them_under_sound_in_percent();
    the_section_list_stands_whole_where_it_nearly_fits();
    return oa::test::check_exit_status();
}
