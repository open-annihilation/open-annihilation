// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The key editor's keys, typed search and finger at Large (1280x720, 1x),
// Enter on Compact's list, a key changed with the mouse alone at every size,
// and the details walked with Tab and the arrows. The pad's Y is
// EditorCommand::find: the kit has no Y key, so the test calls editor_command.
//
// oa-ui-key-editor-input-test

#include "oa/test/check.hpp"
#include "oa/ui/key_bindings/key_codes.hpp"
#include "oa/ui/key_editor/model.hpp"
#include "oa/ui/key_editor/screen.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/looks.hpp"
#include "screen_fixture.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {

namespace kit = oa::ui::kit;
namespace keys = oa::ui::key_bindings;
namespace editor = oa::ui::key_editor;
using key_editor_fixture::binding_of;
using key_editor_fixture::editor_fixture;
using key_editor_fixture::fonts;
using key_editor_fixture::frame_for;
using key_editor_fixture::has_room;
using key_editor_fixture::press_area;

/// True when a name starts with a prefix.
///
/// @param name the name
/// @param prefix the prefix
/// @return true when it does
bool starts(std::string_view name, std::string_view prefix) {
    return name.size() >= prefix.size() && name.compare(0, prefix.size(), prefix) == 0;
}

/// A control of a name, or null.
///
/// @param list the display list
/// @param name the name
/// @return the control
const kit::Control* find_named(const kit::DisplayList& list, std::string_view name) {
    return kit::control_of(list, kit::control_named(list, name));
}

/// True when a control of a name shows, in whole or in part.
///
/// @param list the display list
/// @param name the name
/// @return true when a press can reach it
bool shows(const kit::DisplayList& list, std::string_view name) {
    const kit::Control* control = find_named(list, name);
    return control != nullptr && has_room(press_area(*control));
}

/// How many row controls a list has.
///
/// @param list the display list
/// @return the count
std::size_t row_controls(const kit::DisplayList& list) {
    std::size_t count = 0;
    for (const kit::Control& control : list.controls) {
        if (starts(control.name, editor::name_row_prefix))
            ++count;
    }
    return count;
}

/// True when the chosen action is one of the rows the screen is filtering.
///
/// @param model the editor
/// @param state the screen's state
/// @return true when the id is among those rows
bool selected_is_listed(const editor::Editor& model, const editor::ScreenState& state) {
    if (state.selected.empty())
        return false;
    const std::vector<editor::Row> rows =
        model.rows(state.category, state.filter, state.search.text);
    for (const editor::Row& row : rows) {
        if (row.id == state.selected)
            return true;
    }
    return false;
}

/// The editor, its screen state and the list last laid out.
struct Session {
    editor::Editor model;
    editor::ScreenState state{};
    kit::Frame frame{};
    kit::DisplayList list{};

    /// Lays the fixture out for a frame.
    ///
    /// @param framed the frame
    explicit Session(kit::Frame framed) : model(editor_fixture()), frame(std::move(framed)) {
        show();
    }

    /// Lays the screen out again.
    void show() { list = editor::editor_layout(model, state, frame, fonts()); }

    /// Lays the screen out again when the result asks for it.
    ///
    /// @param result what the input returned
    /// @return that result
    editor::EditorResult take(editor::EditorResult result) {
        if (result.redraw)
            show();
        return result;
    }

    /// A primary click on a named control: down, then up.
    ///
    /// @param name the control's automation name
    /// @return what the release returned; nothing when the control is absent
    editor::EditorResult click(std::string_view name) {
        const kit::Control* control = kit::control_of(list, kit::control_named(list, name));
        OA_CHECK(control != nullptr);
        if (control == nullptr)
            return {};
        const kit::Rect area = press_area(*control);
        const kit::Point at{area.x + area.width / 2, area.y + area.height / 2};
        take(editor::editor_pointer(model, state, list, editor::PointerKind::down, 1, at, 0));
        return take(editor::editor_pointer(model, state, list, editor::PointerKind::up, 1, at, 0));
    }
};

/// Puts the focus on the list, laying out first so the control id is current.
///
/// @param session the session
void focus_list(Session& session) {
    session.show();
    const kit::Control* list = find_named(session.list, editor::name_list);
    if (list == nullptr)
        std::fprintf(stderr, "the list is not a control\n");
    OA_CHECK(list != nullptr);
    if (list != nullptr) {
        session.state.interaction.focused = list->id;
        session.state.interaction.focus_shown = true;
    }
}

/// A point inside a control's press area.
///
/// @param control the control
/// @return the point
kit::Point centre_of(const kit::Control& control) {
    const kit::Rect area = press_area(control);
    return {area.x + area.width / 2, area.y + area.height / 2};
}

/// A click in the search, a pointer move and then typing leave the text in
/// the field, and the field is still drawn focused.
void a_pointer_move_keeps_the_search() {
    const kit::Frame frame = frame_for(1280, 720, 100);
    Session session(frame);
    session.click(editor::name_search);
    OA_CHECK(editor::focused_field(session.state, session.list).has_value());
    const kit::Control* search = find_named(session.list, editor::name_search);
    OA_CHECK(search != nullptr);
    if (search == nullptr)
        return;
    const kit::Point away{search->rect.x + search->rect.width + 8, search->rect.y + 4};
    session.take(
        editor::editor_pointer(
            session.model, session.state, session.list, editor::PointerKind::move, 0, away, 0
        )
    );
    OA_CHECK(editor::focused_field(session.state, session.list).has_value());
    session.take(editor::editor_text(session.model, session.state, session.list, "atta"));
    OA_CHECK(session.state.search.text == "atta");
    session.show();
    bool drawn = false;
    for (const kit::Item& item : session.list.items)
        if (const auto* look = std::get_if<kit::SearchLook>(&item.look))
            if (look->focused && look->field.text == "atta")
                drawn = true;
    OA_CHECK(drawn);
}

/// A click on Attack, then a pointer move: at Compact the row's details stay
/// and Return goes to their page's first control, and at Regular Down chooses
/// Move. The move hides the ring and leaves the keys on the list.
void a_move_after_a_click_keeps_the_row() {
    const std::string attack = std::string(editor::name_row_prefix) + "order.attack";
    Session session(frame_for(640, 480, 100));
    OA_CHECK(session.frame.size_class == kit::SizeClass::compact);
    session.click(attack);
    if (session.state.selected != "order.attack")
        std::fprintf(stderr, "the click selected \"%s\"\n", session.state.selected.c_str());
    OA_CHECK(session.state.selected == "order.attack");
    OA_CHECK(session.state.interaction.focus_shown);
    const kit::Point away{4, 4};
    session.take(
        editor::editor_pointer(
            session.model, session.state, session.list, editor::PointerKind::move, 0, away, 0
        )
    );
    OA_CHECK(session.state.selected == "order.attack");
    OA_CHECK(session.state.interaction.focus_shown && session.state.interaction.pointer_hid_ring);
    session.take(editor::editor_key(session.model, session.state, session.list, kit::Key::enter));
    if (!session.state.details_page)
        std::fprintf(stderr, "return after the move did not keep the details\n");
    OA_CHECK(session.state.details_page);
    OA_CHECK(find_named(session.list, editor::name_back) != nullptr);
    OA_CHECK(
        session.state.interaction.focused == kit::control_named(session.list, editor::name_back)
    );

    Session down(frame_for(1920, 1080, 200));
    down.click(attack);
    down.take(
        editor::editor_pointer(
            down.model, down.state, down.list, editor::PointerKind::move, 0, away, 0
        )
    );
    OA_CHECK(down.state.interaction.pointer_hid_ring && down.state.selected == "order.attack");
    down.take(editor::editor_key(down.model, down.state, down.list, kit::Key::down));
    if (down.state.selected != "order.move")
        std::fprintf(stderr, "down after the move chose \"%s\"\n", down.state.selected.c_str());
    OA_CHECK(down.state.selected == "order.move");
    OA_CHECK(down.state.interaction.focus_shown && !down.state.interaction.pointer_hid_ring);
}

/// Click the search, type, press Return and type again: every character
/// stays in the field. Return hides the ring and does not stop the typing.
void return_in_the_search_keeps_the_typing() {
    Session session(frame_for(1280, 720, 100));
    session.click(editor::name_search);
    session.take(editor::editor_text(session.model, session.state, session.list, "at"));
    OA_CHECK(session.state.search.text == "at");
    session.take(editor::editor_key(session.model, session.state, session.list, kit::Key::enter));
    OA_CHECK(
        session.state.interaction.focused == kit::control_named(session.list, editor::name_search)
    );
    session.take(editor::editor_text(session.model, session.state, session.list, "x"));
    if (session.state.search.text != "atx")
        std::fprintf(stderr, "the search holds \"%s\"\n", session.state.search.text.c_str());
    OA_CHECK(session.state.search.text == "atx");
}

/// The search takes the focus, and typing "attack" leaves fewer rows.
void search_and_escape() {
    const kit::Frame frame = frame_for(1280, 720, 100);
    OA_CHECK(frame.size_class == kit::SizeClass::large);
    Session session(frame);
    const std::size_t before = row_controls(session.list);
    // The pad's Y. editor_command is how it arrives; Key has no Y.
    session.take(
        editor::editor_command(
            session.model, session.state, session.list, editor::EditorCommand::find
        )
    );
    const std::optional<kit::Rect> field = editor::focused_field(session.state, session.list);
    if (!field)
        std::fprintf(stderr, "find did not focus the search\n");
    OA_CHECK(field.has_value());

    session.take(editor::editor_text(session.model, session.state, session.list, "attack"));
    if (session.state.search.text != "attack")
        std::fprintf(stderr, "search text is \"%s\"\n", session.state.search.text.c_str());
    OA_CHECK(session.state.search.text == "attack");
    session.show();
    const std::size_t after = row_controls(session.list);
    if (after >= before)
        std::fprintf(stderr, "search rows %zu of %zu\n", after, before);
    OA_CHECK(after < before);

    const editor::EditorResult cleared = session.take(
        editor::editor_key(session.model, session.state, session.list, kit::Key::escape)
    );
    OA_CHECK(cleared.action == editor::EditorAction::none);
    OA_CHECK(session.state.search.text.empty());

    OA_CHECK(session.model.unsaved() == 0);
    const editor::EditorResult closed = session.take(
        editor::editor_key(session.model, session.state, session.list, kit::Key::escape)
    );
    OA_CHECK(closed.action == editor::EditorAction::cancel);
}

/// True when the close question is up and offers Save as asked.
///
/// @param session the session
/// @param offers_save true when Save should be offered
/// @return true when the question shows Discard, Keep editing and Save as asked
bool asks_before_closing(const Session& session, bool offers_save) {
    return session.state.prompt == editor::Prompt::leave &&
           kit::control_named(session.list, editor::name_leave_discard) != kit::no_control &&
           kit::control_named(session.list, editor::name_leave_keep) != kit::no_control &&
           (kit::control_named(session.list, editor::name_leave_save) != kit::no_control) ==
               offers_save;
}

/// Escape, Back, Cancel and the close mark ask before closing once a chord
/// has been removed, in the editor's own question. Keep editing and Back
/// leave the draft open, Discard closes, Save and Menu save; nothing is
/// written before one of them. While a clash holds Save back the question
/// offers Discard and Keep editing only. Save on a clean editor saves.
void leave_and_save() {
    Session dirty(frame_for(1280, 720, 100));
    const editor::Details attack = dirty.model.details("order.attack");
    OA_CHECK(!attack.chords.empty());
    OA_CHECK(dirty.model.remove_chord("order.attack", 0));
    OA_CHECK(dirty.model.unsaved() > 0);
    const editor::EditorResult escape =
        dirty.take(editor::editor_key(dirty.model, dirty.state, dirty.list, kit::Key::escape));
    OA_CHECK(escape.action == editor::EditorAction::none);
    OA_CHECK(asks_before_closing(dirty, true));
    OA_CHECK(
        dirty.state.interaction.focused == kit::control_named(dirty.list, editor::name_leave_save)
    );
    // Keep editing goes back to the draft, which still holds the edit.
    OA_CHECK(dirty.click(editor::name_leave_keep).action == editor::EditorAction::none);
    OA_CHECK(dirty.state.prompt == editor::Prompt::none);
    OA_CHECK(dirty.model.unsaved() > 0);
    // Only an explicit answer can close the question.
    dirty.take(editor::editor_key(dirty.model, dirty.state, dirty.list, kit::Key::escape));
    OA_CHECK(asks_before_closing(dirty, true));
    for (const auto key : {kit::Key::escape, kit::Key::yes, kit::Key::no, kit::Key::info}) {
        dirty.take(editor::editor_key(dirty.model, dirty.state, dirty.list, key));
        OA_CHECK(asks_before_closing(dirty, true));
    }
    OA_CHECK(
        dirty.take(editor::editor_key(dirty.model, dirty.state, dirty.list, kit::Key::space))
            .action == editor::EditorAction::save
    );

    Session back(frame_for(1280, 720, 100));
    OA_CHECK(back.model.remove_chord("order.attack", 0));
    const editor::EditorResult leaving = back.take(
        editor::editor_command(back.model, back.state, back.list, editor::EditorCommand::back)
    );
    OA_CHECK(leaving.action == editor::EditorAction::none);
    OA_CHECK(asks_before_closing(back, true));
    // Back on the question keeps editing; Menu on it saves.
    back.take(
        editor::editor_command(back.model, back.state, back.list, editor::EditorCommand::back)
    );
    OA_CHECK(back.state.prompt == editor::Prompt::none);
    back.take(
        editor::editor_command(back.model, back.state, back.list, editor::EditorCommand::back)
    );
    OA_CHECK(
        back.take(
                editor::editor_command(
                    back.model, back.state, back.list, editor::EditorCommand::save
                )
        )
            .action == editor::EditorAction::save
    );

    // Cancel and the close mark ask too; with nothing unsaved they close.
    Session asked(frame_for(1280, 720, 100));
    OA_CHECK(asked.model.remove_chord("order.attack", 0));
    asked.show();
    OA_CHECK(asked.click(editor::name_close).action == editor::EditorAction::none);
    OA_CHECK(asks_before_closing(asked, true));
    OA_CHECK(asked.click(editor::name_leave_save).action == editor::EditorAction::save);
    OA_CHECK(asked.state.prompt == editor::Prompt::none);
    OA_CHECK(asked.click(editor::name_cancel).action == editor::EditorAction::none);
    OA_CHECK(asks_before_closing(asked, true));
    OA_CHECK(asked.click(editor::name_leave_discard).action == editor::EditorAction::cancel);
    OA_CHECK(asked.model.unsaved() > 0);
    // Undo takes the change back; then Cancel closes at once.
    asked.show();
    asked.click(editor::name_undo);
    OA_CHECK(asked.model.unsaved() == 0);
    asked.show();
    OA_CHECK(asked.click(editor::name_cancel).action == editor::EditorAction::cancel);
    // Primary+Z is Undo too.
    OA_CHECK(asked.model.remove_chord("order.attack", 0));
    asked.take(
        editor::editor_command(asked.model, asked.state, asked.list, editor::EditorCommand::undo)
    );
    OA_CHECK(asked.model.unsaved() == 0);

    // A draft clash holds Save back: the question offers Discard and Keep editing.
    Session held(frame_for(1280, 720, 100));
    editor::EditorInputs inputs = editor_fixture();
    inputs.number_keys_select_groups = true;
    inputs.own.bindings.push_back(binding_of("order.move", "Alt+Shift+@Digit1"));
    held.model = editor::Editor(std::move(inputs));
    OA_CHECK(held.model.remove_chord("order.attack", 0));
    OA_CHECK(!held.model.can_save());
    held.show();
    OA_CHECK(held.click(editor::name_cancel).action == editor::EditorAction::none);
    OA_CHECK(asks_before_closing(held, false));
    OA_CHECK(
        held.state.interaction.focused == kit::control_named(held.list, editor::name_leave_keep)
    );
    const kit::Control* question =
        kit::control_of(held.list, kit::control_named(held.list, editor::name_leave));
    OA_CHECK(question != nullptr && question->text.find("Settle") != std::string::npos);
    OA_CHECK(
        held.take(
                editor::editor_command(
                    held.model, held.state, held.list, editor::EditorCommand::save
                )
        )
            .action == editor::EditorAction::none
    );

    const auto* keep =
        kit::control_of(held.list, kit::control_named(held.list, editor::name_leave_keep));
    const auto* discard =
        kit::control_of(held.list, kit::control_named(held.list, editor::name_leave_discard));
    OA_CHECK(keep && discard && keep->rect.x < discard->rect.x);
    held.take(editor::editor_key(held.model, held.state, held.list, kit::Key::enter));
    OA_CHECK(held.state.prompt == editor::Prompt::none && held.model.unsaved() > 0);

    Session clean(frame_for(1280, 720, 100));
    if (!clean.model.can_save())
        std::fprintf(stderr, "the fixture cannot save\n");
    OA_CHECK(clean.model.can_save());
    const editor::EditorResult saved = clean.take(
        editor::editor_command(clean.model, clean.state, clean.list, editor::EditorCommand::save)
    );
    OA_CHECK(saved.action == editor::EditorAction::save);
}

/// Up and Down on the focused list move the chosen row.
void arrows_move_the_row() {
    Session session(frame_for(1280, 720, 100));
    const std::size_t rows =
        session.model.rows(session.state.category, session.state.filter, "").size();
    OA_CHECK(rows > 2);
    focus_list(session);
    const std::string first = session.state.selected;
    session.take(editor::editor_key(session.model, session.state, session.list, kit::Key::down));
    focus_list(session);
    if (session.state.selected == first || !selected_is_listed(session.model, session.state))
        std::fprintf(stderr, "down stayed on \"%s\"\n", session.state.selected.c_str());
    OA_CHECK(session.state.selected != first);
    OA_CHECK(selected_is_listed(session.model, session.state));

    const std::string second = session.state.selected;
    session.take(editor::editor_key(session.model, session.state, session.list, kit::Key::down));
    focus_list(session);
    OA_CHECK(session.state.selected != second);
    OA_CHECK(selected_is_listed(session.model, session.state));

    const std::string third = session.state.selected;
    session.take(editor::editor_key(session.model, session.state, session.list, kit::Key::up));
    OA_CHECK(session.state.selected != third);
    OA_CHECK(selected_is_listed(session.model, session.state));
}

/// How many of Tab's stops have names that start with a prefix.
///
/// @param list the display list
/// @param prefix the prefix
/// @return the count
std::size_t tab_stops(const kit::DisplayList& list, std::string_view prefix) {
    std::size_t count = 0;
    for (const kit::ControlId id : list.tab_order) {
        const kit::Control* control = kit::control_of(list, id);
        if (control != nullptr && starts(control->name, prefix))
            ++count;
    }
    return count;
}

/// Large's nav and its filter pills are one Tab stop each, the category and
/// the filter in use. Down and Up choose the next and the previous category,
/// Right and Left the next and the previous filter, and the focus stays on
/// the one chosen.
void nav_and_pills_are_one_stop() {
    Session session(frame_for(1280, 720, 100));
    OA_CHECK(tab_stops(session.list, editor::name_nav_prefix) == 1);
    OA_CHECK(tab_stops(session.list, "key-editor.filter.") == 1);
    const kit::Control* common = find_named(session.list, "key-editor.nav.common");
    OA_CHECK(common != nullptr && common->focusable);
    const kit::Control* orders = find_named(session.list, "key-editor.nav.orders");
    OA_CHECK(orders != nullptr && !orders->focusable);
    if (common == nullptr)
        return;
    session.state.interaction.focused = common->id;
    session.state.interaction.focus_shown = true;
    session.take(editor::editor_key(session.model, session.state, session.list, kit::Key::down));
    if (session.state.category != "orders")
        std::fprintf(stderr, "down chose \"%s\"\n", session.state.category.c_str());
    OA_CHECK(session.state.category == "orders");
    const kit::Control* focused = kit::control_of(session.list, session.state.interaction.focused);
    OA_CHECK(focused != nullptr && focused->name == "key-editor.nav.orders" && focused->focusable);
    session.take(editor::editor_key(session.model, session.state, session.list, kit::Key::up));
    OA_CHECK(session.state.category == "common");
    // Up at the top stays where it is.
    session.take(editor::editor_key(session.model, session.state, session.list, kit::Key::up));
    OA_CHECK(session.state.category == "common");

    const kit::Control* all = find_named(session.list, editor::name_filter_all);
    OA_CHECK(all != nullptr);
    if (all == nullptr)
        return;
    session.state.interaction.focused = all->id;
    session.take(editor::editor_key(session.model, session.state, session.list, kit::Key::right));
    OA_CHECK(session.state.filter == editor::Filter::changed);
    focused = kit::control_of(session.list, session.state.interaction.focused);
    OA_CHECK(focused != nullptr && focused->name == "key-editor.filter.changed");
    OA_CHECK(tab_stops(session.list, "key-editor.filter.") == 1);
    // Left from All goes round to Latchable.
    session.take(editor::editor_key(session.model, session.state, session.list, kit::Key::left));
    session.take(editor::editor_key(session.model, session.state, session.list, kit::Key::left));
    OA_CHECK(session.state.filter == editor::Filter::latchable);
}

/// Enter on Compact's focused list opens the details page.
void enter_opens_details() {
    Session session(frame_for(640, 480, 100));
    OA_CHECK(session.frame.size_class == kit::SizeClass::compact);
    focus_list(session);
    session.take(editor::editor_key(session.model, session.state, session.list, kit::Key::down));
    focus_list(session);
    if (session.state.selected.empty())
        std::fprintf(stderr, "enter had no selected row\n");
    OA_CHECK(!session.state.selected.empty());
    session.take(editor::editor_key(session.model, session.state, session.list, kit::Key::enter));
    if (!session.state.details_page)
        std::fprintf(stderr, "enter did not open the details page\n");
    OA_CHECK(session.state.details_page);

    // The arrows walk the page, as a gamepad without Tab does, and never the
    // list under it. Leaving it puts them back on the row.
    const std::string chosen = session.state.selected;
    const auto send = [&](kit::Key pressed) {
        session.take(editor::editor_key(session.model, session.state, session.list, pressed));
    };
    const kit::ControlId add = kit::control_named(session.list, editor::name_detail_add);
    for (int step = 0; step < 6 && session.state.interaction.focused != add; ++step)
        send(kit::Key::down);
    OA_CHECK(session.state.interaction.focused == add && session.state.selected == chosen);
    send(kit::Key::enter);
    OA_CHECK(session.state.prompt == editor::Prompt::capture);
    send(kit::Key::escape);
    send(kit::Key::escape);
    OA_CHECK(!session.state.details_page && session.state.selected == chosen);
    send(kit::Key::down);
    OA_CHECK(!session.state.selected.empty() && session.state.selected != chosen);
}

/// Turns the wheel over a point until a control is shown, down and then up.
///
/// @param session the session
/// @param name the control's automation name
/// @param over where the pointer is
/// @return true when the control is shown
bool wheel_to(Session& session, std::string_view name, kit::Point over) {
    for (const float turn : {-1.0F, 1.0F}) {
        for (int notch = 0; notch < 400; ++notch) {
            if (shows(session.list, name))
                return true;
            if (!session
                     .take(
                         editor::editor_wheel(
                             session.model, session.state, session.list, over, turn, 0
                         )
                     )
                     .redraw)
                break;
        }
    }
    return shows(session.list, name);
}

/// Clicks one of the details' controls, turning the wheel over the details'
/// middle when it lies out of view.
///
/// @param session the session
/// @param name the control's automation name
void click_detail(Session& session, std::string_view name) {
    if (const kit::Control* bar = find_named(session.list, editor::name_details_bar)) {
        const kit::Point beside{bar->rect.x - 100, bar->rect.y + bar->rect.height / 2};
        wheel_to(session, name, beside);
    }
    session.click(name);
}

/// The mouse alone opens every command in the smallest window, and at every
/// size opens the common ones, takes their key off, puts it back and gives
/// them a button.
void the_mouse_changes_every_command() {
    const std::string first = std::string(editor::name_chord_prefix) + "1";
    for (const kit::Frame& frame :
         {frame_for(640, 480, 100),
          frame_for(1920, 1080, 200),
          frame_for(1280, 720, 100),
          frame_for(1920, 1080, 100)}) {
        Session session(frame);
        const bool compact = frame.size_class == kit::SizeClass::compact;
        session.state.category = compact ? "all" : "common";
        session.show();
        std::vector<std::string> common;
        for (const editor::Row& row : session.model.rows("common", editor::Filter::all, ""))
            common.push_back(row.id);
        std::size_t changed = 0;
        for (const editor::Row& row :
             session.model.rows(session.state.category, editor::Filter::all, "")) {
            const kit::Control* list = find_named(session.list, editor::name_list);
            OA_CHECK(list != nullptr);
            if (list == nullptr)
                return;
            const std::string name = std::string(editor::name_row_prefix) + row.id;
            const bool shown = wheel_to(session, name, centre_of(*list));
            OA_CHECK(shown);
            if (!shown)
                return;
            session.click(name);
            OA_CHECK(session.state.selected == row.id);
            OA_CHECK(session.state.details_page == compact);
            // A key taken shows the list from its top: go on from here instead.
            const int32_t scrolled = session.state.list_scroll;
            const editor::Details before = session.model.details(row.id);
            const bool fixed = !before.chords.empty() && before.chords.front().fixed;
            const bool change = std::find(common.begin(), common.end(), row.id) != common.end();
            if (change && !before.read_only && !fixed && before.chords.size() == 1) {
                click_detail(session, first + ".remove");
                OA_CHECK(session.model.details(row.id).chords.empty());
                click_detail(session, editor::name_detail_reset);
                session.click(editor::name_undo);
                OA_CHECK(session.model.details(row.id).chords.empty());
                click_detail(session, editor::name_detail_add);
                OA_CHECK(session.state.prompt == editor::Prompt::capture);
                const kit::Control* well = find_named(session.list, editor::name_capture_well);
                OA_CHECK(well != nullptr);
                if (well == nullptr)
                    return;
                session.take(
                    editor::editor_pointer(
                        session.model,
                        session.state,
                        session.list,
                        editor::PointerKind::down,
                        8,
                        centre_of(*well),
                        0
                    )
                );
                const bool can = session.state.capture.state == editor::CaptureState::complete;
                session.click(can ? editor::name_capture_ok : editor::name_capture_cancel);
                OA_CHECK(session.state.prompt == editor::Prompt::none);
                OA_CHECK(session.model.details(row.id).chords.size() == (can ? 1U : 0U));
                while (session.model.can_undo())
                    session.click(editor::name_undo);
                changed += can ? 1U : 0U;
            }
            if (compact)
                session.click(editor::name_back);
            OA_CHECK(!session.state.details_page);
            session.state.list_scroll = scrolled;
            session.show();
        }
        OA_CHECK(changed > 10);
    }
}

/// The wheel anywhere over details that do not fit scrolls them to their last
/// control, on Compact's page and beside Regular's list, and so does the bar's
/// foot. The list stays where it is. Every number of keys is tried, with More
/// options closed and open.
void the_details_scroll_to_their_end() {
    constexpr std::string_view texts[] = {"A", "Ctrl+Alt+J", "Ctrl+Alt+K", "Ctrl+Alt+L"};
    for (const kit::Frame& frame : {frame_for(640, 480, 100), frame_for(1920, 1080, 200)}) {
        std::size_t scrolled = 0;
        for (std::size_t keys_held = 1; keys_held <= 4; ++keys_held) {
            for (const bool more : {false, true}) {
                Session session(frame);
                std::vector<keys::Chord> chords;
                for (std::size_t at = 0; at < keys_held; ++at)
                    chords.push_back(key_editor_fixture::parsed_chord(texts[at]));
                session.model.set_chords("order.attack", std::move(chords));
                session.state.details_more = more;
                session.show();
                session.click(std::string(editor::name_row_prefix) + "order.attack");
                const kit::Control* bar = find_named(session.list, editor::name_details_bar);
                if (bar == nullptr) {
                    OA_CHECK(shows(session.list, editor::name_detail_reset));
                    continue;
                }
                ++scrolled;
                const kit::Rect well = bar->rect;
                const kit::Point beside{well.x - 100, well.y + well.height / 2};
                OA_CHECK(wheel_to(session, editor::name_detail_reset, beside));
                OA_CHECK(session.state.details_scroll > 0 && session.state.list_scroll == 0);
                session.state.details_scroll = 0;
                session.show();
                const kit::Point foot{well.x + 2, well.y + well.height - 1};
                for (const editor::PointerKind kind :
                     {editor::PointerKind::down, editor::PointerKind::up})
                    session.take(
                        editor::editor_pointer(
                            session.model, session.state, session.list, kind, 1, foot, 0
                        )
                    );
                OA_CHECK(shows(session.list, editor::name_detail_reset));
            }
        }
        OA_CHECK(scrolled > 2);
    }
}

/// The focused control's name.
///
/// @param session the session
/// @return the name; empty when the focus is on nothing the list has
std::string focused_name(const Session& session) {
    const kit::Control* control = kit::control_of(session.list, session.state.interaction.focused);
    return control != nullptr ? control->name : std::string();
}

/// True when the focused control shows whole, inside the details' view where
/// they scroll, with the ring around it.
///
/// @param session the session
/// @return true when the player sees where the keys are
bool focus_seen(const Session& session) {
    const kit::Control* control = kit::control_of(session.list, session.state.interaction.focused);
    if (control == nullptr || !kit::wholly_in(control->rect, press_area(*control)))
        return false;
    if (const kit::Control* bar = find_named(session.list, editor::name_details_bar)) {
        const bool detail = starts(control->name, "key-editor.detail.");
        if (detail && (control->rect.y < bar->rect.y ||
                       control->rect.y + control->rect.height > bar->rect.y + bar->rect.height))
            return false;
    }
    return std::any_of(
        session.list.items.begin(), session.list.items.end(), [&](const kit::Item& item) {
            return item.role == kit::Role::focus_ring &&
                   has_room(kit::intersect(item.rect, control->rect));
        }
    );
}

/// The sizes the details are walked at, and whether they are Compact's page.
///
/// @return the frames
std::vector<kit::Frame> walked_frames() {
    return {
        frame_for(640, 480, 100),
        frame_for(1920, 1080, 200),
        frame_for(1280, 720, 100),
        frame_for(1920, 1080, 100)
    };
}

/// Opens Attack's details with a number of keys on it.
///
/// @param session the session
/// @param keys_held how many keys, 1 to 4
/// @param more true with More options open
void show_attack(Session& session, std::size_t keys_held, bool more) {
    constexpr std::string_view texts[] = {"A", "Ctrl+Alt+J", "Ctrl+Alt+K", "Ctrl+Alt+L"};
    std::vector<keys::Chord> chords;
    for (std::size_t at = 0; at < keys_held; ++at)
        chords.push_back(key_editor_fixture::parsed_chord(texts[at]));
    session.model.set_chords("order.attack", std::move(chords));
    session.state.details_more = more;
    session.show();
    session.click(std::string(editor::name_row_prefix) + "order.attack");
}

/// Presses a key.
///
/// @param session the session
/// @param pressed the key
void send(Session& session, kit::Key pressed) {
    session.take(editor::editor_key(session.model, session.state, session.list, pressed));
}

/// The close question starts on Save. Both arrow axes cycle through the
/// buttons, and only the one carrying the ring takes Enter or Space.
void leave_by_keyboard() {
    for (const auto& frame : walked_frames()) {
        Session session(frame);
        OA_CHECK(session.model.remove_chord("order.attack", 0));
        const auto press = [&](kit::Key key) {
            return session.take(editor::editor_key(session.model, session.state, session.list, key))
                .action;
        };
        const auto mark = [&](std::string_view name) {
            OA_CHECK(focused_name(session) == name && focus_seen(session));
        };
        press(kit::Key::escape);
        mark("key-editor.leave.save");
        press(kit::Key::down);
        mark("key-editor.leave.discard");
        press(kit::Key::tab);
        mark("key-editor.leave.keep-editing");
        press(kit::Key::info);
        mark("key-editor.leave.keep-editing");
        OA_CHECK(press(kit::Key::space) == editor::EditorAction::none);
        OA_CHECK(session.state.prompt == editor::Prompt::none && session.model.unsaved() == 1);
        press(kit::Key::escape);
        press(kit::Key::left);
        mark("key-editor.leave.keep-editing");
        press(kit::Key::right);
        mark("key-editor.leave.save");
        press(kit::Key::tab);
        press(kit::Key::up);
        mark("key-editor.leave.save");
        OA_CHECK(press(kit::Key::enter) == editor::EditorAction::save);
        press(kit::Key::escape);
        press(kit::Key::right);
        mark("key-editor.leave.discard");
        OA_CHECK(press(kit::Key::space) == editor::EditorAction::cancel);
    }
}

/// Tab goes through every control of the details in order, down to Reset, and
/// Shift+Tab from Undo goes back up from Reset. The details scroll so the
/// focused one shows whole with its ring. Every number of keys is tried, with
/// More options closed and open.
void tab_reaches_every_detail() {
    std::size_t scrolled = 0;
    for (const kit::Frame& frame : walked_frames()) {
        for (std::size_t keys_held = 1; keys_held <= 4; ++keys_held) {
            for (const bool more : {false, true}) {
                Session session(frame);
                show_attack(session, keys_held, more);
                std::vector<std::string> expected;
                for (std::size_t at = 1; at <= keys_held; ++at) {
                    const std::string chord =
                        std::string(editor::name_chord_prefix) + std::to_string(at);
                    expected.push_back(chord);
                    expected.push_back(chord + ".remove");
                }
                if (keys_held < 4)
                    expected.emplace_back(editor::name_detail_add);
                expected.emplace_back(editor::name_detail_more);
                if (more) {
                    for (const std::string_view name :
                         {editor::name_latch, editor::name_confirm, editor::name_detail_find})
                        if (find_named(session.list, name) != nullptr)
                            expected.emplace_back(name);
                    OA_CHECK(expected.back() == editor::name_detail_find);
                }
                expected.emplace_back(editor::name_detail_reset);

                for (int step = 0; step < 30 && focused_name(session) != expected.front(); ++step)
                    send(session, kit::Key::tab);
                for (const std::string& name : expected) {
                    if (focused_name(session) != name)
                        std::fprintf(
                            stderr,
                            "Tab is on %s, not %s\n",
                            focused_name(session).c_str(),
                            name.c_str()
                        );
                    OA_CHECK(focused_name(session) == name);
                    OA_CHECK(focus_seen(session));
                    send(session, kit::Key::tab);
                }
                OA_CHECK(focused_name(session) == editor::name_undo);
                scrolled += session.state.details_scroll > 0 ? 1U : 0U;
                session.state.details_scroll = 0;
                session.show();
                for (std::size_t at = expected.size(); at-- > 0;) {
                    send(session, kit::Key::back_tab);
                    OA_CHECK(focused_name(session) == expected[at]);
                    OA_CHECK(focus_seen(session));
                }
            }
        }
    }
    OA_CHECK(scrolled > 6);
}

/// The arrows alone, as a gamepad's D-pad gives them, add a key and reach
/// Reset. The focus is on the new key once the prompt closes, and on + Add a
/// key when it is cancelled.
void the_arrows_reach_reset_after_a_key() {
    for (const kit::Frame& frame : walked_frames()) {
        for (std::size_t keys_held = 1; keys_held <= 3; ++keys_held) {
            Session session(frame);
            show_attack(session, keys_held, false);
            const auto walk_to = [&](std::string_view name) {
                if (session.state.interaction.focused ==
                    kit::control_named(session.list, editor::name_list))
                    send(session, kit::Key::enter);
                for (int step = 0; step < 14 && focused_name(session) != name; ++step)
                    send(session, kit::Key::down);
                OA_CHECK(focused_name(session) == name && focus_seen(session));
            };
            walk_to(editor::name_detail_add);
            send(session, kit::Key::enter);
            OA_CHECK(session.state.prompt == editor::Prompt::capture);
            send(session, kit::Key::escape);
            OA_CHECK(session.state.prompt == editor::Prompt::none);
            OA_CHECK(focused_name(session) == editor::name_detail_add && focus_seen(session));

            send(session, kit::Key::enter);
            const kit::Control* well = find_named(session.list, editor::name_capture_well);
            OA_CHECK(well != nullptr);
            if (well == nullptr)
                return;
            // A button, or a letter with modifiers, which is kept another way.
            if (keys_held == 2) {
                keys::InputEvent event;
                event.kind = keys::InputKind::key;
                event.down = true;
                event.scancode = *keys::scancode_of("KeyM");
                event.key_code = 'm';
                event.modifiers = keys::Modifier::ctrl | keys::Modifier::alt;
                session.take(editor::editor_capture_input(session.model, session.state, event));
            } else {
                session.take(
                    editor::editor_pointer(
                        session.model,
                        session.state,
                        session.list,
                        editor::PointerKind::down,
                        8,
                        centre_of(*well),
                        0
                    )
                );
            }
            OA_CHECK(focused_name(session) == editor::name_capture_ok);
            send(session, kit::Key::enter);
            OA_CHECK(session.state.prompt == editor::Prompt::none);
            OA_CHECK(session.model.details("order.attack").chords.size() == keys_held + 1);
            const std::string given =
                std::string(editor::name_chord_prefix) + std::to_string(keys_held + 1);
            OA_CHECK(focused_name(session) == given && focus_seen(session));

            walk_to(editor::name_detail_reset);
            send(session, kit::Key::enter);
            OA_CHECK(session.model.details("order.attack").chords.size() == 1);
        }
    }
}

/// Left goes from every control of the details to the list beside them, and
/// from a key's ✕ to the key.
void left_goes_back_to_the_list() {
    for (const kit::Frame& frame : walked_frames()) {
        if (frame.size_class == kit::SizeClass::compact)
            continue;
        for (std::size_t keys_held = 1; keys_held <= 4; ++keys_held) {
            Session session(frame);
            show_attack(session, keys_held, true);
            const std::vector<kit::ControlId> order = session.list.tab_order;
            std::size_t tried = 0;
            for (const kit::ControlId id : order) {
                const kit::Control* control = kit::control_of(session.list, id);
                if (control == nullptr || !starts(control->name, "key-editor.detail."))
                    continue;
                const std::string from = control->name;
                const std::size_t mark = from.rfind(".remove");
                session.state.interaction.focused = id;
                session.state.interaction.focus_shown = true;
                send(session, kit::Key::left);
                const std::string expected = mark != std::string::npos
                                                 ? from.substr(0, mark)
                                                 : std::string(editor::name_list);
                if (focused_name(session) != expected)
                    std::fprintf(
                        stderr,
                        "Left from %s is on %s\n",
                        from.c_str(),
                        focused_name(session).c_str()
                    );
                OA_CHECK(focused_name(session) == expected);
                ++tried;
            }
            OA_CHECK(tried >= keys_held * 2 + 3);
        }
    }
}

/// A key acts on a control the player sees. One the wheel took out of view is
/// shown first, and when the focused control has gone, the keys go on from
/// + Add a key.
void a_key_acts_on_what_shows() {
    Session session(frame_for(640, 480, 100));
    show_attack(session, 4, true);
    for (int step = 0; step < 30 && focused_name(session) != editor::name_detail_reset; ++step)
        send(session, kit::Key::tab);
    session.state.details_scroll = 0;
    session.show();
    OA_CHECK(!shows(session.list, editor::name_detail_reset));
    OA_CHECK(
        std::none_of(
            session.list.items.begin(), session.list.items.end(), [](const kit::Item& item) {
                return item.role == kit::Role::focus_ring;
            }
        )
    );
    send(session, kit::Key::enter);
    OA_CHECK(session.model.details("order.attack").chords.size() == 4);
    OA_CHECK(focused_name(session) == editor::name_detail_reset && focus_seen(session));

    const std::string last = std::string(editor::name_chord_prefix) + "4.remove";
    for (int step = 0; step < 30 && focused_name(session) != last; ++step)
        send(session, kit::Key::back_tab);
    send(session, kit::Key::space);
    OA_CHECK(session.model.details("order.attack").chords.size() == 3);
    OA_CHECK(focused_name(session).empty());
    send(session, kit::Key::down);
    OA_CHECK(focused_name(session) == editor::name_detail_add && focus_seen(session));
}

/// Every prompt the keys open gives the focus back to a control Tab has.
void a_closed_prompt_gives_the_focus_back() {
    for (const kit::Frame& frame : walked_frames()) {
        const auto closes = [&](Session& session, editor::Prompt which) {
            OA_CHECK(session.state.prompt == which);
            if (which == editor::Prompt::leave) {
                send(session, kit::Key::left);
                send(session, kit::Key::enter);
            } else
                send(session, kit::Key::escape);
            OA_CHECK(session.state.prompt == editor::Prompt::none);
            const std::vector<kit::ControlId>& order = session.list.tab_order;
            OA_CHECK(
                std::find(order.begin(), order.end(), session.state.interaction.focused) !=
                order.end()
            );
            OA_CHECK(!focused_name(session).empty());
        };
        Session session(frame);
        focus_list(session);
        session.click(editor::name_find);
        closes(session, editor::Prompt::find);
        const bool compact = frame.size_class == kit::SizeClass::compact;
        const std::string clone =
            compact ? std::string(editor::name_layout) + ".clone" : std::string(editor::name_clone);
        for (const auto& [item, which] :
             {std::pair{std::string(editor::name_share), editor::Prompt::share},
              std::pair{std::string(editor::name_import), editor::Prompt::import},
              std::pair{clone, editor::Prompt::clone}}) {
            session.click(editor::name_more);
            // Compact's menu starts with the filters, and has these further down.
            for (int step = 0; step < 40 && !shows(session.list, item); ++step)
                send(session, kit::Key::down);
            session.click(item);
            closes(session, which);
        }
        session.model.set_chords("order.attack", {});
        session.show();
        focus_list(session);
        send(session, kit::Key::escape);
        closes(session, editor::Prompt::leave);

        // The inspector's Use … for … goes once the key is the action's.
        const std::string key = "key-editor.keyboard.f10";
        session.state.selected = "order.attack";
        session.click(editor::name_view_keyboard);
        session.click(key);
        session.click(editor::name_card_use);
        OA_CHECK(session.state.prompt == editor::Prompt::capture);
        send(session, kit::Key::enter);
        OA_CHECK(session.state.prompt == editor::Prompt::none);
        OA_CHECK(session.model.details("order.attack").chords.size() == 1);
        OA_CHECK(focused_name(session) == key);
    }
}

/// A double click on any of Compact's rows opens its page once: the second
/// press takes no key off and presses nothing on the page. The next press is
/// one of its own, also when it comes as fast.
void a_double_click_only_opens() {
    Session session(frame_for(640, 480, 100));
    const auto press = [&](kit::Point at, uint8_t clicks) {
        session.take(
            editor::editor_pointer(
                session.model,
                session.state,
                session.list,
                editor::PointerKind::down,
                1,
                at,
                0,
                clicks
            )
        );
        session.take(
            editor::editor_pointer(
                session.model,
                session.state,
                session.list,
                editor::PointerKind::up,
                1,
                at,
                0,
                clicks
            )
        );
    };
    std::vector<std::string> names;
    for (const kit::Control& control : session.list.controls)
        if (starts(control.name, editor::name_row_prefix))
            names.push_back(control.name);
    OA_CHECK(names.size() > 3);
    std::size_t covered = 0;
    for (const std::string& name : names) {
        const kit::Control* row = find_named(session.list, name);
        OA_CHECK(row != nullptr);
        if (row == nullptr)
            return;
        // All along the row: the page has its controls at other places.
        const kit::Rect area = press_area(*row);
        for (int32_t x = area.x + 4; x < area.x + area.width; x += 8) {
            const kit::Point at{x, area.y + area.height / 2};
            press(at, 1);
            OA_CHECK(session.state.details_page);
            covered += kit::hit(session.list, at) != kit::no_control ? 1U : 0U;
            const int32_t scrolled = session.state.details_scroll;
            press(at, 2);
            OA_CHECK(session.state.details_page && session.state.prompt == editor::Prompt::none);
            OA_CHECK(!session.state.details_more && session.state.details_scroll == scrolled);
            OA_CHECK(!session.model.can_undo() && session.state.view == editor::View::list);
            session.click(editor::name_back);
        }
    }
    OA_CHECK(covered > 0);

    session.click(names.front());
    const kit::Control* back = find_named(session.list, editor::name_back);
    OA_CHECK(back != nullptr);
    if (back == nullptr)
        return;
    const kit::Point at = centre_of(*back);
    press(at, 1);
    OA_CHECK(!session.state.details_page);
}

/// The wheel over Large's nav scrolls it and chooses nothing; a click on an
/// entry leaves the nav where it is; a notch over the list still moves it by
/// one row; and Down reaches All actions, in view.
void the_nav_scrolls() {
    Session session(frame_for(1280, 720, 100));
    const auto shown = [&](std::string_view name) {
        return find_named(session.list, name) != nullptr;
    };
    OA_CHECK(shown("key-editor.nav.common") && !shown("key-editor.nav.all"));
    const kit::Control* groups = find_named(session.list, "key-editor.nav.groups");
    OA_CHECK(groups != nullptr);
    if (groups == nullptr)
        return;
    const kit::Point over = centre_of(*groups);
    session.take(editor::editor_wheel(session.model, session.state, session.list, over, -2.0F, 0));
    OA_CHECK(session.state.category == "common" && !shown("key-editor.nav.orders"));
    const kit::Control* camera = find_named(session.list, "key-editor.nav.camera");
    OA_CHECK(camera != nullptr);
    if (camera == nullptr)
        return;
    const int32_t before = camera->rect.y;
    session.click("key-editor.nav.camera");
    camera = find_named(session.list, "key-editor.nav.camera");
    OA_CHECK(session.state.category == "camera");
    OA_CHECK(camera != nullptr && camera->rect.y == before);
    const std::vector<editor::Row> rows = session.model.rows("camera", editor::Filter::all, "");
    OA_CHECK(rows.size() > 2 && shown("key-editor.row." + rows[0].id));
    const kit::Control* second = find_named(session.list, "key-editor.row." + rows[1].id);
    OA_CHECK(second != nullptr);
    if (second == nullptr)
        return;
    const kit::Point row = centre_of(*second);
    session.take(editor::editor_wheel(session.model, session.state, session.list, row, -1.0F, 0));
    OA_CHECK(!shown("key-editor.row." + rows[0].id) && shown("key-editor.row." + rows[1].id));
    for (int step = 0; step < 30; ++step)
        session.take(
            editor::editor_key(session.model, session.state, session.list, kit::Key::down)
        );
    OA_CHECK(session.state.category == "all" && shown("key-editor.nav.all"));
}

/// The mouse table scrolls to its last role by the wheel, by its bar and by
/// the keys once Tab has reached it, and a click there still changes a role.
void the_mouse_table_scrolls() {
    const std::string last = [] {
        const Session session(frame_for(1920, 1080, 200));
        const std::vector<editor::RoleLine> roles =
            editor::mouse_table(session.model, session.model.scheme());
        return "key-editor.mouse-table." + roles.back().place_id + ".1";
    }();
    const auto open = [] {
        Session session(frame_for(1920, 1080, 200));
        session.state.view = editor::View::mouse;
        session.show();
        return session;
    };
    Session wheel = open();
    const kit::Control* table = find_named(wheel.list, "key-editor.mouse-table");
    OA_CHECK(table != nullptr && find_named(wheel.list, last) == nullptr);
    if (table == nullptr)
        return;
    const kit::Point over = centre_of(*table);
    wheel.take(editor::editor_wheel(wheel.model, wheel.state, wheel.list, over, -60.0F, 0));
    OA_CHECK(find_named(wheel.list, last) != nullptr);
    wheel.click(last);
    OA_CHECK(wheel.state.prompt == editor::Prompt::capture);

    Session keyed = open();
    const kit::ControlId stop = kit::control_named(keyed.list, "key-editor.mouse-table");
    bool stopped = false;
    for (const kit::ControlId id : keyed.list.tab_order)
        stopped = stopped || id == stop;
    OA_CHECK(stopped);
    keyed.state.interaction.focused = stop;
    keyed.state.interaction.focus_shown = true;
    keyed.take(editor::editor_key(keyed.model, keyed.state, keyed.list, kit::Key::end));
    OA_CHECK(find_named(keyed.list, last) != nullptr);
    keyed.take(editor::editor_key(keyed.model, keyed.state, keyed.list, kit::Key::home));
    OA_CHECK(find_named(keyed.list, last) == nullptr);

    Session dragged = open();
    const kit::Control* bar = find_named(dragged.list, "key-editor.mouse-table-bar");
    OA_CHECK(bar != nullptr);
    if (bar == nullptr)
        return;
    const kit::Point foot{bar->rect.x + 2, bar->rect.y + bar->rect.height - 2};
    dragged.take(
        editor::editor_pointer(
            dragged.model, dragged.state, dragged.list, editor::PointerKind::down, 1, foot, 0
        )
    );
    OA_CHECK(find_named(dragged.list, last) != nullptr);
}

/// A finger drag in the list scrolls it. A tap with no move chooses a row.
void finger_scrolls_and_taps() {
    constexpr int32_t reach = 12;
    bool scrolled = false;
    for (const int32_t dy : {int32_t{-80}, int32_t{80}}) {
        Session session(frame_for(1280, 720, 100));
        const kit::Control* list = find_named(session.list, editor::name_list);
        OA_CHECK(list != nullptr && has_room(press_area(*list)));
        if (list == nullptr || !has_room(press_area(*list)))
            continue;
        const kit::Point at = centre_of(*list);
        const kit::Point moved{at.x, at.y + dy};
        session.take(
            editor::editor_pointer(
                session.model, session.state, session.list, editor::PointerKind::down, 1, at, reach
            )
        );
        session.take(
            editor::editor_pointer(
                session.model,
                session.state,
                session.list,
                editor::PointerKind::move,
                0,
                moved,
                reach
            )
        );
        if (session.state.list_scroll != 0)
            scrolled = true;
    }
    if (!scrolled)
        std::fprintf(stderr, "a finger drag did not scroll the list\n");
    OA_CHECK(scrolled);

    Session tap(frame_for(1280, 720, 100));
    const kit::Control* row = nullptr;
    for (const kit::Control& control : tap.list.controls) {
        if (starts(control.name, editor::name_row_prefix) && has_room(press_area(control))) {
            row = &control;
            break;
        }
    }
    if (row == nullptr)
        std::fprintf(stderr, "the list has no row to tap\n");
    OA_CHECK(row != nullptr);
    if (row == nullptr)
        return;
    const kit::Point at = centre_of(*row);
    const std::string before = tap.state.selected;
    tap.take(
        editor::editor_pointer(
            tap.model, tap.state, tap.list, editor::PointerKind::down, 1, at, reach
        )
    );
    tap.take(
        editor::editor_pointer(
            tap.model, tap.state, tap.list, editor::PointerKind::up, 1, at, reach
        )
    );
    if (tap.state.selected == before || !selected_is_listed(tap.model, tap.state))
        std::fprintf(stderr, "tap selected \"%s\"\n", tap.state.selected.c_str());
    OA_CHECK(tap.state.selected != before);
    OA_CHECK(selected_is_listed(tap.model, tap.state));
}

/// Taps a control with a finger that lands a little beside it.
///
/// @param session the session
/// @param name the control's automation name
/// @return what the tap asked of the host
editor::EditorResult tap_beside(Session& session, std::string_view name) {
    constexpr int32_t reach = 12;
    const kit::Control* control = find_named(session.list, name);
    OA_CHECK(control != nullptr);
    if (control == nullptr)
        return {};
    kit::Point at = centre_of(*control);
    if (control->rect.height < 2 * reach)
        at.y = control->rect.y;
    session.take(
        editor::editor_pointer(
            session.model, session.state, session.list, editor::PointerKind::down, 1, at, reach
        )
    );
    return session.take(
        editor::editor_pointer(
            session.model, session.state, session.list, editor::PointerKind::up, 1, at, reach
        )
    );
}

/// Taps a point with a finger of twelve points' reach.
///
/// @param session the session
/// @param at the point
void tap_point(Session& session, kit::Point at) {
    for (const editor::PointerKind kind : {editor::PointerKind::down, editor::PointerKind::up})
        session.take(
            editor::editor_pointer(session.model, session.state, session.list, kind, 1, at, 12)
        );
}

/// A tap beside a scroll bar, or on the bar of an open menu, neither holds
/// the bar nor scrolls, so the next tap still lands.
void a_tap_takes_no_scroll_bar() {
    constexpr std::string_view bars[] = {editor::name_details_bar, editor::name_list_bar};
    for (const std::string_view name : bars) {
        Session opened(frame_for(1280, 720, 100));
        show_attack(opened, 4, true);
        const kit::Control* bar = find_named(opened.list, name);
        OA_CHECK(bar != nullptr);
        if (bar == nullptr)
            continue;
        const kit::Rect well = bar->rect;
        for (const int32_t x : {well.x - 1, well.x - 8, well.x + well.width + 4}) {
            for (int32_t y = well.y + 2; y < well.y + well.height; y += 7) {
                Session session = opened;
                const int32_t details = session.state.details_scroll;
                const int32_t rows = session.state.list_scroll;
                session.state.finger = false;
                tap_point(session, {x, y});
                OA_CHECK(session.state.bar == editor::ScreenState::Bar::none);
                if (session.state.selected == opened.state.selected && !session.model.can_undo())
                    OA_CHECK(session.state.details_scroll == details);
                OA_CHECK(session.state.list_scroll == rows);
                if (session.state.prompt != editor::Prompt::none)
                    continue;
                tap_beside(session, editor::name_more);
                OA_CHECK(session.state.menu == editor::Menu::more);
            }
        }
    }

    Session menu(frame_for(640, 480, 100));
    menu.click(editor::name_category);
    OA_CHECK(menu.state.menu == editor::Menu::category);
    std::optional<kit::Rect> well;
    for (const kit::Item& item : menu.list.items) {
        const auto* look = std::get_if<kit::ChoiceMenuLook>(&item.look);
        if (look == nullptr || look->total <= static_cast<int32_t>(look->shown.size()))
            continue;
        const int32_t width = kit::metrics_of(kit::SizeClass::compact).scroll_thumb_width;
        well =
            kit::Rect{item.rect.x + item.rect.width - width, item.rect.y, width, item.rect.height};
    }
    OA_CHECK(well);
    if (!well)
        return;
    const int32_t first = menu.state.menu_first;
    tap_point(menu, {well->x + 1, well->y + well->height - 4});
    OA_CHECK(menu.state.bar == editor::ScreenState::Bar::none);
    OA_CHECK(menu.state.menu == editor::Menu::category && menu.state.menu_first == first);
    tap_beside(menu, editor::name_search);
    OA_CHECK(menu.state.menu == editor::Menu::none);
}

/// A finger alone opens a command, takes its key off, asks for a new one,
/// opens and closes a menu and leaves, in the smallest window and beside the
/// details.
void finger_presses_the_buttons() {
    const std::string first = std::string(editor::name_chord_prefix) + "1.remove";
    for (const kit::Frame& frame : {frame_for(640, 480, 100), frame_for(1280, 720, 100)}) {
        Session session(frame);
        const bool compact = frame.size_class == kit::SizeClass::compact;
        std::string row;
        for (const editor::Row& listed : session.model.rows(
                 session.state.category, session.state.filter, session.state.search.text
             ))
            if (row.empty() && !listed.read_only && !listed.chords.empty())
                row = std::string(editor::name_row_prefix) + listed.id;
        tap_beside(session, row);
        OA_CHECK(session.state.details_page == compact);
        const std::size_t keys = session.model.details(session.state.selected).chords.size();
        tap_beside(session, first);
        OA_CHECK(session.model.details(session.state.selected).chords.size() + 1 == keys);
        tap_beside(session, editor::name_detail_add);
        OA_CHECK(session.state.prompt == editor::Prompt::capture);
        session.take(
            editor::editor_key(session.model, session.state, session.list, kit::Key::escape)
        );
        if (compact)
            tap_beside(session, editor::name_back);
        OA_CHECK(!session.state.details_page);
        tap_beside(session, editor::name_more);
        OA_CHECK(session.state.menu == editor::Menu::more);
        tap_beside(session, editor::name_search);
        OA_CHECK(session.state.menu == editor::Menu::none);
        const auto saved = tap_beside(session, editor::name_save);
        OA_CHECK(saved.action == editor::EditorAction::save);
    }
}

} // namespace

/// More › Clone… opens Clone's question on Copy of Ridge grid and Based on
/// Ridge grid; typing a taken name keeps Clone off, a new one and Enter make
/// the clone and choose it; More › Rename and Describe… then changes its
/// description, and Escape closes the question with nothing changed.
void clone_from_more() {
    Session session(frame_for(1280, 720, 100));
    session.click(editor::name_more);
    session.click(editor::name_clone);
    OA_CHECK(session.state.prompt == editor::Prompt::clone);
    OA_CHECK(session.state.layout_name_field.text == "Copy of Ridge grid");
    OA_CHECK(session.state.layout_description_field.text == "Based on Ridge grid");
    OA_CHECK(
        session.state.interaction.focused ==
        kit::control_named(session.list, editor::name_layout_name)
    );
    // Escape leaves the layouts as they were.
    session.take(editor::editor_key(session.model, session.state, session.list, kit::Key::escape));
    OA_CHECK(session.state.prompt == editor::Prompt::none);
    OA_CHECK(session.model.layout_id() == "ridge-grid");

    session.click(editor::name_more);
    session.click(editor::name_clone);
    for (int erase = 0; erase < 40; ++erase)
        session.take(
            editor::editor_key(session.model, session.state, session.list, kit::Key::backspace)
        );
    session.take(editor::editor_text(session.model, session.state, session.list, "Ridge grid"));
    const kit::Control* ok = find_named(session.list, editor::name_layout_ok);
    OA_CHECK(ok != nullptr && !ok->enabled);
    session.take(editor::editor_key(session.model, session.state, session.list, kit::Key::enter));
    OA_CHECK(session.state.prompt == editor::Prompt::clone);
    OA_CHECK(session.model.layout_id() == "ridge-grid");
    session.take(editor::editor_text(session.model, session.state, session.list, " left"));
    session.take(editor::editor_key(session.model, session.state, session.list, kit::Key::enter));
    OA_CHECK(session.state.prompt == editor::Prompt::none);
    OA_CHECK(session.model.layout_id() == "ridge-grid-left");
    OA_CHECK(session.model.layout_name() == "Ridge grid left");
    OA_CHECK(session.model.layout_description() == "Based on Ridge grid");

    session.click(editor::name_more);
    session.click(editor::name_describe);
    OA_CHECK(session.state.prompt == editor::Prompt::describe);
    OA_CHECK(session.state.layout_name_field.text == "Ridge grid left");
    session.click(editor::name_layout_description);
    session.take(editor::editor_text(session.model, session.state, session.list, ", mine"));
    session.click(editor::name_layout_ok);
    OA_CHECK(session.state.prompt == editor::Prompt::none);
    OA_CHECK(session.model.layout_description() == "Based on Ridge grid, mine");
}

/// The editor opens on its first stop with the ring hidden. The first Tab is
/// the second stop, Shift+Tab is the last, and Return does nothing until the
/// ring shows, when it presses the focused control and hides the ring.
void the_screen_opens_on_its_first_stop() {
    Session session(frame_for(1280, 720, 100));
    OA_CHECK(!session.list.tab_order.empty());
    if (session.list.tab_order.empty())
        return;
    const kit::ControlId first = session.list.tab_order.front();
    const kit::ControlId last = session.list.tab_order.back();
    kit::focus_opened(session.state.interaction, session.list, false);
    OA_CHECK(session.state.interaction.focused == first);
    OA_CHECK(!session.state.interaction.focus_shown);
    session.take(editor::editor_key(session.model, session.state, session.list, kit::Key::tab));
    OA_CHECK(session.list.tab_order.size() > 1);
    if (session.list.tab_order.size() > 1)
        OA_CHECK(session.state.interaction.focused == session.list.tab_order[1]);
    OA_CHECK(session.state.interaction.focus_shown);

    Session back(frame_for(1280, 720, 100));
    kit::focus_opened(back.state.interaction, back.list, false);
    back.take(editor::editor_key(back.model, back.state, back.list, kit::Key::back_tab));
    OA_CHECK(back.state.interaction.focused == last);
    OA_CHECK(back.state.interaction.focus_shown);

    Session plain(frame_for(1280, 720, 100));
    kit::focus_opened(plain.state.interaction, plain.list, false);
    const editor::EditorResult accepted =
        plain.take(editor::editor_key(plain.model, plain.state, plain.list, kit::Key::enter));
    OA_CHECK(accepted.action == editor::EditorAction::none);
    OA_CHECK(plain.state.interaction.focused == first);
    OA_CHECK(!plain.state.interaction.focus_shown);

    const kit::Control* cancel = find_named(session.list, editor::name_cancel);
    OA_CHECK(cancel != nullptr);
    if (cancel == nullptr)
        return;
    session.state.interaction.focused = cancel->id;
    session.state.interaction.focus_shown = true;
    const editor::EditorResult closed = session.take(
        editor::editor_key(session.model, session.state, session.list, kit::Key::enter)
    );
    OA_CHECK(
        closed.action == editor::EditorAction::cancel ||
        closed.action == editor::EditorAction::ask_keep_changes
    );
    OA_CHECK(!session.state.interaction.focus_shown);
}

int main() {
    a_pointer_move_keeps_the_search();
    a_move_after_a_click_keeps_the_row();
    return_in_the_search_keeps_the_typing();
    search_and_escape();
    leave_and_save();
    leave_by_keyboard();
    clone_from_more();
    arrows_move_the_row();
    nav_and_pills_are_one_stop();
    the_nav_scrolls();
    the_mouse_table_scrolls();
    enter_opens_details();
    the_mouse_changes_every_command();
    the_details_scroll_to_their_end();
    tab_reaches_every_detail();
    the_arrows_reach_reset_after_a_key();
    left_goes_back_to_the_list();
    a_key_acts_on_what_shows();
    a_closed_prompt_gives_the_focus_back();
    a_double_click_only_opens();
    finger_scrolls_and_taps();
    finger_presses_the_buttons();
    a_tap_takes_no_scroll_bar();
    the_screen_opens_on_its_first_stop();
    return oa::test::check_exit_status();
}
