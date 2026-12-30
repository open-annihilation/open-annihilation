// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "room_part_screen.hpp"

#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/gui_layout.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/controls.hpp"
#include "oa/ui/kit/theme.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstddef>
#include <tuple>
#include <utility>

namespace oa::app {

namespace mp = oa::ui::frontend_multiplayer;
namespace kit = oa::ui::kit;
namespace picker = oa::ui::brain_picker;
namespace place = oa::ui::frontend_state;
namespace room = oa::ui::frontend_renderer;

namespace {

/// Points between the brain menu and the card beside it.
constexpr int32_t card_gap = 6;

/// Tells whether a key is one of Tab's steps.
///
/// @param pressed the key
/// @return true for Tab and Shift+Tab
bool tab_step(kit::Key pressed) noexcept {
    return pressed == kit::Key::tab || pressed == kit::Key::back_tab;
}

/// The way an arrow looks for a record.
///
/// @param pressed the key
/// @return the way; nothing for a key that is no arrow
std::optional<Aim> aim_of(kit::Key pressed) noexcept {
    switch (pressed) {
    case kit::Key::up:
        return Aim::up;
    case kit::Key::down:
        return Aim::down;
    case kit::Key::left:
        return Aim::left;
    case kit::Key::right:
        return Aim::right;
    default:
        return std::nullopt;
    }
}

/// Moves rectangles in the layer's points into a screen's own.
///
/// @param[in,out] rects the rectangles
/// @param bounds the screen's place, in the layer's points
void into_screen(std::vector<place::PlaceRect>& rects, const kit::Rect& bounds) noexcept {
    for (place::PlaceRect& rect : rects) {
        rect.x -= bounds.x;
        rect.y -= bounds.y;
    }
}

} // namespace

kit::Rect unite(const kit::Rect& into, const kit::Rect& extra) noexcept {
    if (into.width <= 0 || into.height <= 0)
        return extra;
    if (extra.width <= 0 || extra.height <= 0)
        return into;
    const int32_t left = std::min(into.x, extra.x);
    const int32_t top = std::min(into.y, extra.y);
    const int32_t right = std::max(into.x + into.width, extra.x + extra.width);
    const int32_t bottom = std::max(into.y + into.height, extra.y + extra.height);
    return {left, top, right - left, bottom - top};
}

kit::Rect local_of(const kit::Rect& rect, const kit::Rect& origin) noexcept {
    return {rect.x - origin.x, rect.y - origin.y, rect.width, rect.height};
}

place::PlaceRect as_place(const kit::Rect& rect) noexcept {
    return {rect.x, rect.y, rect.width, rect.height};
}

kit::Rect as_kit(const place::PlaceRect& rect) noexcept {
    return {rect.x, rect.y, rect.width, rect.height};
}

room::SourceRect focus_marked(const room::SourceRect& rect) noexcept {
    return {
        rect.x - room_focus_margin,
        rect.y - room_focus_margin,
        rect.width + 2 * room_focus_margin,
        rect.height + 2 * room_focus_margin
    };
}

bool meets(const room::SourceRect& first, const room::SourceRect& second) noexcept {
    return first.x < second.x + second.width && second.x < first.x + first.width &&
           first.y < second.y + second.height && second.y < first.y + first.height;
}

bool holds_pixel(const room::SourceRect& rect, kit::Point at) noexcept {
    return at.x >= rect.x && at.y >= rect.y && at.x < rect.x + rect.width &&
           at.y < rect.y + rect.height;
}

bool takes_focus(const oa::ui::gui_layout::Gadget& gadget) noexcept {
    return gadget.common.width > 0 && gadget.common.height > 0 &&
           oa::ui::gui_layout::keyboard_focusable(gadget);
}

room::RoomButtonLook stamped_look(const room::SourceRect& frame) {
    room::RoomButtonLook look;
    look.rect = frame;
    const room::SourceRect stamp = room::room_stamp_rect(frame);
    look.inset_left = stamp.x - frame.x + stamp.width + 2;
    look.narrower_font = true;
    return look;
}

oa::ui::library::TextHooks room_text_hooks() {
    return {nullptr, [](void*, std::string_view english) {
                return oa::data::languages::interface_text(english);
            }};
}

void add_words_area(
    kit::DisplayList& list,
    kit::ControlId id,
    const kit::Rect& rect,
    std::string_view name,
    std::string text
) {
    kit::Control area;
    area.id = id;
    area.rect = rect;
    area.enabled = false;
    area.focusable = false;
    area.name = std::string(name);
    area.kind = kit::ControlKind::area;
    area.text = std::move(text);
    list.controls.push_back(std::move(area));
}

void draw_waiting_line(
    const kit::Canvas& canvas,
    const LayerView& seen,
    const kit::Rect& bounds,
    const room::RoomArt& art,
    const room::Surface& room_frame,
    const room::SourceRect& line,
    std::string_view text
) {
    room::RoomCanvas parts =
        room::room_line_canvas(line, &room_frame, art, room::RoomFont::label, text);
    const int32_t width = room::room_text_width(art, room::RoomFont::label, text, line.width);
    const int32_t height = room::room_line_height(art, room::RoomFont::label);
    std::ignore = room::draw_room_text(
        parts,
        art,
        room::RoomFont::label,
        text,
        line.x + line.width - width,
        line.y + (line.height - height) / 2,
        line.width
    );
    paint_room_parts(canvas, seen, bounds, parts);
}

RoomOrder battle_room_order(const std::vector<FocusRecord>& records, int32_t before) noexcept {
    RoomOrder order;
    int32_t before_place = -1;
    int32_t earliest = 0;
    int32_t latest = -1;
    for (const FocusRecord& record : records) {
        if (record.index == before)
            before_place = record.focus_place;
        if (order.first < 0 || record.focus_place < earliest) {
            earliest = record.focus_place;
            order.first = record.index;
        }
        if (record.focus_place > latest) {
            latest = record.focus_place;
            order.last = record.index;
        }
    }
    for (const FocusRecord& record : records)
        if (before_place >= 0 && record.focus_place == before_place + 1)
            order.after = record.index;
    return order;
}

// ---- The open card ----

void RoomCard::open(
    kit::HoverCardLook words,
    const kit::Fonts& fonts,
    const LayerView& seen,
    const kit::Rect& badge,
    kit::Rect& bounds
) {
    const int32_t arrow_depth = kit::metrics_of(seen.frame.size_class).hover_card_arrow;
    look = std::move(words);
    const kit::Point size = kit::hover_card_size(fonts, look);
    const kit::Rect placed = mp::presence_card_place(badge, size, seen.frame.area, arrow_depth);
    mp::presence_card_point(look, placed, badge);
    at = placed;
    bounds = unite(bounds, placed);
    const int32_t across = 2 * arrow_depth - 1;
    const int32_t left = placed.x + look.arrow_at - (arrow_depth - 1);
    if (look.arrow == kit::Side::top)
        arrow = kit::Rect{left, placed.y - arrow_depth, across, arrow_depth};
    else if (look.arrow == kit::Side::bottom)
        arrow = kit::Rect{left, placed.y + placed.height, across, arrow_depth};
    if (arrow)
        bounds = unite(bounds, *arrow);
}

bool RoomCard::holds(kit::Point point) const noexcept {
    return (at && kit::contains(*at, point)) || (arrow && kit::contains(*arrow, point));
}

void RoomCard::draw(const kit::Canvas& canvas, const kit::Rect& bounds) const {
    if (!at)
        return;
    kit::DisplayList card;
    kit::add_hover_card(card, local_of(*at, bounds), look);
    kit::paint(canvas, card);
}

void RoomCard::add_controls(kit::DisplayList& list, const kit::Rect& bounds) const {
    if (!at)
        return;
    const kit::Rect card = local_of(*at, bounds);
    kit::add_hover_card(list, card, look);
    mp::presence_card_controls(list, card, look);
}

// ---- A part of a room ----

LayerPlacement RoomPartScreen::placement(const LayerView& placed_on) const {
    const kit::Rect bounds = bounds_on(placed_on);
    if (bounds.width <= 0 || bounds.height <= 0)
        return {};
    const int32_t percent = std::max(placed_on.scale_percent, int32_t{100});
    const kit::Rect shown_at = kit::to_canvas(bounds, percent);
    return {
        {shown_at.x, shown_at.y, shown_at.width, shown_at.height},
        bounds.width,
        bounds.height,
        percent
    };
}

LayerAnswer RoomPartScreen::key(kit::Key pressed, uint32_t sdl_key) {
    if (tab_step(pressed) && sdl_key != 0)
        return LayerAnswer::pass;
    const std::optional<int32_t> slot = focused_card();
    if ((pressed == kit::Key::info && slot && card_.key_info(*slot)) ||
        (pressed == kit::Key::escape && card_.key_close())) {
        ++revision_;
        return LayerAnswer::none;
    }
    return answer_key(pressed);
}

LayerAnswer RoomPartScreen::shortcut(uint32_t /*sdl_key*/, uint16_t /*modifiers*/) {
    if (const std::optional<kit::Key> step = BrainSeatsAccess::order_step(runtime_))
        return key(*step, 0);
    return LayerAnswer::pass;
}

LayerAnswer RoomPartScreen::pad_action(oa::ui::pad_controls::Action action) {
    if (const std::optional<kit::Key> pressed = oa::ui::oa_layer::focus_key(action))
        return key(*pressed, 0);
    return LayerAnswer::pass;
}

room::RoomArt RoomPartScreen::battle_art() const {
    if (!battle_art_read_) {
        battle_art_read_ = true;
        battle_art_ = BrainSeatsAccess::load_art(runtime_, battle_room_art_names());
    }
    if (!battle_art_)
        return {};
    return {&*battle_art_, room::room_palette(*battle_art_)};
}

void RoomPartScreen::note_pointer(kit::Point at, const kit::Rect& bounds) noexcept {
    pointer_layer_ = {at.x + bounds.x, at.y + bounds.y};
    have_pointer_ = true;
}

void RoomPartScreen::follow_seal(std::string now) {
    if (now == seal_)
        return;
    seal_ = std::move(now);
    ++revision_;
}

// ---- One button on a room ----

void RoomButtonPlace::finish(
    const kit::HoverCardLook* card_look, const kit::Fonts& fonts, const LayerView& seen
) {
    if (card_look != nullptr)
        card.open(*card_look, fonts, seen, button, bounds);
    into_screen(gadgets, bounds);
    ok = bounds.width > 0 && bounds.height > 0;
}

LayerAnswer RoomButtonScreen::pointer(
    ScreenInputKind kind, uint8_t button, kit::Point at, int32_t finger_reach
) {
    const RoomButtonPlace laid = place_on(view_);
    const bool inside = laid.ok && kit::contains(local_of(laid.button, laid.bounds), at);
    if (inside != hovered_) {
        hovered_ = inside;
        ++revision_;
    }
    if (laid.ok) {
        note_pointer(at, laid.bounds);
        follow_card(laid);
    }
    if (kind == ScreenInputKind::pointer_move || button != SDL_BUTTON_LEFT)
        return LayerAnswer::pass;
    const bool over = finger_reach > 0 ? finger_reaches(laid, at, finger_reach) : inside;
    if (kind == ScreenInputKind::pointer_down) {
        if (!over) {
            pressed_ = false;
            if (focused_)
                drop_focus();
            return LayerAnswer::pass;
        }
        ++revision_;
        if (laid.locked && use_ == RoomButtonUse::turns_setting) {
            std::ignore = card_.tap(card_slot);
            return LayerAnswer::redraw;
        }
        card_.close();
        pressed_ = pressed_ || !laid.locked;
        return LayerAnswer::redraw;
    }
    if (kind != ScreenInputKind::pointer_up)
        return LayerAnswer::pass;
    if (pressed_) {
        pressed_ = false;
        ++revision_;
        if (over && !laid.locked)
            press();
        return LayerAnswer::redraw;
    }
    // The release of a press that began elsewhere is the room's where the
    // button opens a window.
    return over && (laid.locked || use_ == RoomButtonUse::turns_setting) ? LayerAnswer::redraw
                                                                         : LayerAnswer::pass;
}

kit::Interaction RoomButtonScreen::interaction() const {
    kit::Interaction shown;
    shown.hovered = hovered_ ? button_id : kit::no_control;
    shown.pressed = pressed_ ? button_id : kit::no_control;
    shown.focused = focused_ ? button_id : kit::no_control;
    shown.focus_shown = focus_ring_;
    return shown;
}

LayerAnswer RoomButtonScreen::tick() {
    if (room_gone())
        return LayerAnswer::close;
    if (focused_ && room_has_focus())
        drop_focus();
    follow_card(place_on(view_));
    follow_seal(seal());
    return LayerAnswer::none;
}

LayerAnswer RoomButtonScreen::answer_key(kit::Key pressed) {
    const RoomButtonPlace laid = place_on(view_);
    if (!laid.ok)
        return LayerAnswer::pass;
    if (!focused_) {
        const int32_t current = room_focus();
        const bool reached = (pressed == kit::Key::tab && current == laid.before) ||
                             (pressed == kit::Key::back_tab && current == laid.after) ||
                             (pressed == kit::Key::down && current == laid.over) ||
                             (pressed == kit::Key::up && current == laid.under);
        return reached && current > 0 ? take_focus() : LayerAnswer::pass;
    }
    if (pressed == kit::Key::tab)
        return hand_focus(laid.after > 0 ? laid.after : laid.first);
    if (pressed == kit::Key::back_tab)
        return hand_focus(laid.before > 0 ? laid.before : laid.last);
    if (!focus_ring_)
        return LayerAnswer::pass;
    if (pressed == kit::Key::enter || pressed == kit::Key::space) {
        const bool turns = use_ == RoomButtonUse::turns_setting;
        if (!laid.locked)
            press();
        else if (turns)
            std::ignore = card_.key_info(card_slot);
        if (!turns && pressed == kit::Key::space)
            return LayerAnswer::none;
        focus_ring_ = turns;
        ++revision_;
        return LayerAnswer::redraw;
    }
    if (const std::optional<Aim> aim = aim_of(pressed))
        return hand_focus(nearest_record(laid.focusable, as_place(laid.button), *aim));
    return LayerAnswer::pass;
}

LayerAnswer RoomButtonScreen::take_focus() {
    focused_ = true;
    pressed_ = false;
    focus_ring_ = true;
    set_room_focus(-1);
    ++revision_;
    return LayerAnswer::redraw;
}

void RoomButtonScreen::drop_focus() noexcept {
    focused_ = false;
    focus_ring_ = false;
    ++revision_;
}

kit::Rect RoomButtonScreen::bounds_on(const LayerView& placed_on) const {
    const RoomButtonPlace laid = place_on(placed_on);
    return laid.ok ? laid.bounds : kit::Rect{};
}

std::optional<int32_t> RoomButtonScreen::focused_card() const {
    return focused_ && focus_ring_ ? std::optional<int32_t>(card_slot) : std::nullopt;
}

bool RoomButtonScreen::finger_reaches(
    const RoomButtonPlace& laid, kit::Point at, int32_t finger_reach
) const {
    if (!laid.ok)
        return false;
    const kit::Rect button = local_of(laid.button, laid.bounds);
    if (button.width <= 0 || button.height <= 0 ||
        place::nearer_gadget(at.x, at.y, as_place(button), laid.gadgets))
        return false;
    kit::DisplayList list = display_list();
    for (kit::Control& control : list.controls)
        if (control.id == button_id)
            control.enabled = true;
    kit::Interaction trial = interaction();
    return kit::finger_down(trial, list, at, finger_reach).control == button_id;
}

void RoomButtonScreen::follow_card(const RoomButtonPlace& laid) {
    const int32_t before = card_.open_slot();
    follow_button_card(
        BrainSeatsAccess::layer(runtime_),
        card_,
        card_slot,
        have_pointer_,
        pointer_layer_,
        laid.ok ? std::optional<kit::Rect>(laid.button) : std::nullopt,
        laid.card.at,
        laid.card.arrow
    );
    if (card_.open_slot() != before)
        ++revision_;
}

LayerAnswer RoomButtonScreen::hand_focus(int32_t index) {
    if (index <= 0)
        return LayerAnswer::none;
    drop_focus();
    set_room_focus(index);
    return LayerAnswer::redraw;
}

// ---- The brains of a room's seats ----

LayerAnswer BrainMenuScreen::key(kit::Key pressed, uint32_t sdl_key) {
    if (menu_.seat < 0)
        return RoomPartScreen::key(pressed, sdl_key);
    if (tab_step(pressed))
        return sdl_key != 0 ? LayerAnswer::pass : LayerAnswer::none;
    apply(brain_menu_key(menu_, pressed));
    ++revision_;
    return LayerAnswer::redraw;
}

void BrainMenuScreen::follow_card(const SeatCardInput& input) {
    const int32_t before = card_.open_slot();
    follow_seat_card(
        BrainSeatsAccess::layer(runtime_), card_, menu_card_slot, menu_, input, have_pointer_
    );
    if (card_.open_slot() != before)
        ++revision_;
}

LayerAnswer BrainMenuScreen::menu_pointer(ScreenInputKind kind, uint8_t button, kit::Point pixel) {
    if (kind == ScreenInputKind::pointer_move) {
        const int32_t row = brain_menu_row_at(menu_art(), menu_, pixel);
        if (row < 0 || row == menu_.selected ||
            !picker::choosable(menu_.rows[static_cast<std::size_t>(row)]))
            return LayerAnswer::none;
        menu_.selected = row;
        ++revision_;
        follow_card(card_input());
        return LayerAnswer::redraw;
    }
    if (kind == ScreenInputKind::pointer_down) {
        menu_press_ = button;
        return LayerAnswer::none;
    }
    if (kind != ScreenInputKind::pointer_up || menu_press_ != button)
        return LayerAnswer::none;
    menu_press_ = 0;
    apply(brain_menu_press(menu_art(), menu_, pixel));
    ++revision_;
    return LayerAnswer::redraw;
}

void BrainMenuScreen::draw_menu(const kit::Canvas& canvas, const kit::Rect& bounds) const {
    if (menu_.seat < 0)
        return;
    room::RoomCanvas parts = room::room_canvas(menu_.rect, &BrainSeatsAccess::frame(runtime_));
    const std::vector<room::RoomListRow> rows = brain_menu_list_rows(menu_);
    room::RoomListLook look;
    look.rect = menu_.rect;
    look.rows = rows;
    look.value_width = brain_menu_value_width;
    room::draw_room_list(parts, menu_art(), look);
    paint_room_parts(canvas, view_, bounds, parts);
}

void BrainMenuScreen::finish_place(
    BrainRoomPlace& laid,
    const picker::SeatShown* seat,
    const kit::Rect& badge,
    const LayerView& seen
) const {
    if (menu_.seat >= 0)
        laid.bounds = unite(laid.bounds, frame_rect_points(seen, menu_.rect));
    place_card(laid, seat, badge, seen);
    into_screen(laid.gadgets, laid.bounds);
    laid.ok = laid.bounds.width > 0 && laid.bounds.height > 0;
}

void BrainMenuScreen::place_card(
    BrainRoomPlace& laid,
    const picker::SeatShown* seat,
    const kit::Rect& badge,
    const LayerView& seen
) const {
    const kit::Fonts* fonts = BrainSeatsAccess::layer(runtime_).screen_fonts();
    if (fonts == nullptr)
        return;
    if (menu_.seat < 0) {
        if (seat != nullptr)
            laid.card.open(
                picker::seat_card(*seat, room_text_hooks()), *fonts, seen, badge, laid.bounds
            );
        return;
    }
    const auto selected = static_cast<std::size_t>(std::max(menu_.selected, int32_t{0}));
    if (card_.open_slot() != menu_card_slot || menu_.selected < 0 || selected >= menu_.rows.size())
        return;
    const BrainMenuRow& row = menu_.rows[selected];
    if (row.kind != BrainMenuKind::brain && row.kind != BrainMenuKind::built_in)
        return;
    RoomCard& card = laid.card;
    card.look = picker::seat_card(row.shown, room_text_hooks());
    card.look.arrow = kit::Side::none;
    const kit::Point size = kit::hover_card_size(*fonts, card.look);
    const kit::Rect list = frame_rect_points(seen, menu_.rect);
    const kit::Rect area = seen.frame.area;
    int32_t x = list.x + list.width + card_gap;
    if (x + size.x > area.x + area.width)
        x = list.x - card_gap - size.x;
    x = std::max(x, area.x);
    const int32_t y = std::clamp(list.y, area.y, std::max(area.y, area.y + area.height - size.y));
    card.at = kit::Rect{x, y, size.x, size.y};
    laid.bounds = unite(laid.bounds, *card.at);
}

std::string BrainMenuScreen::menu_seal() const {
    std::string text = std::to_string(focused_slot_) + '/' + std::to_string(card_.open_slot()) +
                       '/' + std::to_string(menu_.seat) + ':' + std::to_string(menu_.selected);
    text += menu_.every ? "e" : "-";
    for (const BrainMenuRow& row : menu_.rows) {
        text += row.level_id;
        text += row.current ? "*" : ".";
    }
    return text;
}

int32_t BrainMenuScreen::neighbour_seat(
    std::span<const SeatRowTop> rows, int32_t slot, bool down
) noexcept {
    const auto current = std::find_if(rows.begin(), rows.end(), [slot](const SeatRowTop& row) {
        return row.slot == slot;
    });
    if (current == rows.end())
        return -1;
    int32_t found = -1;
    int32_t nearest = 0;
    for (const SeatRowTop& row : rows) {
        const int32_t step = down ? row.y - current->y : current->y - row.y;
        if (step <= 0 || (found >= 0 && step >= nearest))
            continue;
        found = row.slot;
        nearest = step;
    }
    return found;
}

void BrainMenuScreen::open_focus(int32_t slot) {
    if (slot < 0)
        return;
    focused_slot_ = slot;
    focus_ring_ = BrainSeatsAccess::layer(runtime_).always_show_focus();
    if (focus_ring_)
        ++revision_;
}

std::optional<int32_t> BrainMenuScreen::focused_card() const {
    return focused_slot_ >= 0 ? focused_slot_ : mp::presence_card_no_slot;
}

void BrainMenuScreen::apply(const BrainMenuAnswer& answer) {
    using Kind = BrainMenuAnswer::Kind;
    if (answer.kind == Kind::none)
        return;
    const int32_t seat = menu_.seat;
    const bool stays = answer.kind == Kind::level || answer.kind == Kind::every;
    if (stays || answer.kind == Kind::choose)
        write_choice(seat, answer.choice, answer.every);
    if (stays) {
        // The menu reads the seat again and keeps its place.
        const int32_t selected = menu_.selected;
        const bool every = menu_.every;
        open_menu(seat);
        menu_.selected = selected;
        menu_.every = every;
        return;
    }
    menu_ = {};
    card_.close();
    if (answer.kind == Kind::options)
        open_picker(seat);
    else if (answer.kind == Kind::get_brains)
        get_more_brains();
}

} // namespace oa::app
