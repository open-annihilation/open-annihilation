// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Choices and keys shared by the rooms' seat menus.
#include "oa/ui/brain_picker/menu.hpp"

#include "internal.hpp"

#include <cctype>

namespace oa::ui::brain_picker {

void finish_brain_menu(
    BrainMenu& menu, const library::TextHooks& text, bool options, bool every, bool library_row
) {
    const auto add = [&](BrainMenuKind kind, std::string_view word) {
        auto& row = menu.rows.emplace_back();
        row.kind = kind;
        row.words = library::shown(text, word);
    };
    if (options)
        add(BrainMenuKind::options, brain_menu_words::options);
    if (every)
        add(BrainMenuKind::every_seat, brain_menu_words::every_seat);
    if (library_row)
        add(BrainMenuKind::get_brains, brain_menu_words::get_brains);
    for (std::size_t index = 0; index < menu.rows.size(); ++index)
        if (menu.rows[index].current)
            menu.selected = static_cast<int32_t>(index);
}

BrainMenu seat_menu(const Picker& picker, bool library_row) {
    BrainMenu menu;
    const auto& inputs = picker.inputs;
    menu.options = picker.choice.options;
    menu.every = picker.every_seat;
    auto& title = menu.rows.emplace_back();
    title.kind = BrainMenuKind::heading;
    title.words = library::shown(inputs.text, brain_menu_words::seat_heading);
    bool options = false;
    for (const auto& brain : inputs.brains) {
        auto& row = menu.rows.emplace_back();
        row.id = brain.id;
        row.words = brain.name;
        row.current = picker.choice.brain == row.id;
        row.unfit = !brain.unfit.empty();
        if (row.id.empty()) {
            row.kind = BrainMenuKind::built_in;
            continue;
        }
        row.kind = BrainMenuKind::brain;
        if (row.current)
            options = !brain.options.empty();
        row.level_id = row.current ? picker.choice.level
                                   : detail::default_level_id(brain, inputs.setup_difficulty);
        row.level_words = detail::level_name(brain, row.level_id);
        for (const auto& level : brain.levels)
            row.level_ids.push_back(level.id);
    }
    finish_brain_menu(menu, inputs.text, options, inputs.offer_every_seat, library_row);
    return menu;
}

bool choosable(const BrainMenuRow& row) noexcept {
    if (row.kind == BrainMenuKind::heading)
        return false;
    return !(row.kind == BrainMenuKind::brain && row.unfit);
}

/// An automation word from a brain's id: lower-case letters, digits and
/// hyphens, anything else a hyphen.
///
/// @param id the id
/// @return the word; "brain" for an empty id
static std::string automation_word(std::string_view id) {
    std::string word;
    word.reserve(id.size());
    for (const char letter : id) {
        const auto byte = static_cast<unsigned char>(letter);
        if (std::isalnum(byte) != 0)
            word.push_back(static_cast<char>(std::tolower(byte)));
        else
            word.push_back('-');
    }
    if (word.empty())
        word = "brain";
    return word;
}

kit::Control menu_control(const BrainMenu& menu, const BrainMenuRow& row) {
    kit::Control control;
    control.text = row.words;
    control.enabled = choosable(row);
    control.focusable = control.enabled;
    control.kind = kit::ControlKind::button;
    switch (row.kind) {
    case BrainMenuKind::heading:
        break;
    case BrainMenuKind::built_in:
    case BrainMenuKind::brain:
        control.name = "brain-menu.row." +
                       (row.kind == BrainMenuKind::built_in ? "built-in" : automation_word(row.id));
        control.kind = kit::ControlKind::list_item;
        control.checked = row.current;
        if (!row.level_words.empty())
            control.text += " · " + row.level_words;
        break;
    case BrainMenuKind::options:
        control.name = "brain-menu.options";
        break;
    case BrainMenuKind::every_seat:
        control.name = "brain-menu.every-seat";
        control.kind = kit::ControlKind::toggle;
        control.checked = menu.every;
        break;
    case BrainMenuKind::get_brains:
        control.name = "brain-menu.get-brains";
        break;
    }
    return control;
}

/// The choice a row plays.
///
/// @param menu the menu
/// @param row the row
/// @return the choice
static Choice choice_of(const BrainMenu& menu, const BrainMenuRow& row) {
    Choice choice;
    if (row.kind == BrainMenuKind::brain) {
        choice.brain = row.id;
        choice.level = row.level_id;
        if (row.current)
            choice.options = menu.options;
        return choice;
    }
    choice.level = row.level_id;
    return choice;
}

/// The current row of the menu, or null.
///
/// @param menu the menu
/// @return the row the seat plays now
static const BrainMenuRow* current_row(const BrainMenu& menu) noexcept {
    for (const BrainMenuRow& row : menu.rows)
        if (row.current)
            return &row;
    return nullptr;
}

BrainMenuAnswer step_level(const BrainMenu& menu, const BrainMenuRow& row, bool forward) {
    BrainMenuAnswer answer;
    if ((row.kind != BrainMenuKind::brain && row.kind != BrainMenuKind::built_in) || !row.current ||
        row.level_ids.size() < 2)
        return answer;
    std::size_t at = 0;
    for (std::size_t index = 0; index < row.level_ids.size(); ++index)
        if (row.level_ids[index] == row.level_id)
            at = index;
    const std::size_t count = row.level_ids.size();
    at = forward ? (at + 1) % count : (at + count - 1) % count;
    answer.kind = BrainMenuAnswer::Kind::level;
    answer.choice = choice_of(menu, row);
    answer.choice.level = row.level_ids[at];
    answer.every = menu.every;
    return answer;
}

BrainMenuAnswer press_row(BrainMenu& menu, int32_t index) {
    BrainMenuAnswer answer;
    if (index < 0 || static_cast<std::size_t>(index) >= menu.rows.size())
        return answer;
    const BrainMenuRow& row = menu.rows[static_cast<std::size_t>(index)];
    if (!choosable(row))
        return answer;
    switch (row.kind) {
    case BrainMenuKind::heading:
        break;
    case BrainMenuKind::built_in:
    case BrainMenuKind::brain:
        answer.kind = BrainMenuAnswer::Kind::choose;
        answer.choice = choice_of(menu, row);
        answer.every = menu.every;
        break;
    case BrainMenuKind::every_seat:
        menu.every = !menu.every;
        if (menu.every) {
            if (const BrainMenuRow* current = current_row(menu)) {
                answer.kind = BrainMenuAnswer::Kind::every;
                answer.choice = choice_of(menu, *current);
                answer.every = true;
            }
        }
        break;
    case BrainMenuKind::options:
        if (const BrainMenuRow* current = current_row(menu)) {
            answer.kind = BrainMenuAnswer::Kind::options;
            answer.choice = choice_of(menu, *current);
        }
        break;
    case BrainMenuKind::get_brains:
        answer.kind = BrainMenuAnswer::Kind::get_brains;
        break;
    }
    return answer;
}

BrainMenuAnswer brain_menu_key(BrainMenu& menu, kit::Key pressed) {
    BrainMenuAnswer answer;
    const auto count = static_cast<int32_t>(menu.rows.size());
    switch (pressed) {
    case kit::Key::escape:
        answer.kind = BrainMenuAnswer::Kind::close;
        return answer;
    case kit::Key::up:
    case kit::Key::down: {
        const int32_t step = pressed == kit::Key::down ? 1 : -1;
        for (int32_t at = menu.selected + step; at >= 0 && at < count; at += step) {
            if (choosable(menu.rows[static_cast<std::size_t>(at)])) {
                menu.selected = at;
                break;
            }
        }
        return answer;
    }
    case kit::Key::left:
    case kit::Key::right:
        if (menu.selected >= 0 && menu.selected < count)
            return step_level(
                menu, menu.rows[static_cast<std::size_t>(menu.selected)], pressed == kit::Key::right
            );
        return answer;
    case kit::Key::enter:
    case kit::Key::space:
        return press_row(menu, menu.selected);
    default:
        break;
    }
    return answer;
}

} // namespace oa::ui::brain_picker
