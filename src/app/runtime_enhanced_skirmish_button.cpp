// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The skirmish setup's Enhanced Mode switch. It is drawn as the battle
// room's switch is, in the setup's own art: a label "Enhanced Mode" over
// one of the setup's on and off buttons, with the OA stamp, reading
// "Revision 1" or "Off", its lamp green while On and red while Off. It
// stands right of SKIRMISH SETUP, in the title's strip, at the head of the
// rules column (Commander to Difficulty): as large as the column's own
// buttons, its edges theirs. Where a setup's own gadgets meet that place it
// stands just over the column instead, and where they meet that too, at the
// free place nearest the strip's, clear of every gadget. It is Settings ›
// Engine Limits › Enhanced Mode: a press, Return, Space or the pad's A turns
// that setting and saves it (Runtime::choose_enhanced_mode). While the
// settings' lock holds the setting, as --enhanced-mode or --no-enhanced-mode
// does for a run, the switch shows the run's choice grayed, and a press or
// those keys show its card, which gives the lock's words as Settings gives
// them. Tab reads it at the head of the setup's order, just before the
// column's first rule; Up from that rule reaches it too.

#include "brain_seats_room.hpp"
#include "oa_button_focus.hpp"
#include "oa_layer.hpp"

#include "oa/app/runtime.hpp"
#include "oa/data/enhanced_mode.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/frontend_multiplayer/presence_card.hpp"
#include "oa/ui/frontend_multiplayer/room_enhanced.hpp"
#include "oa/ui/frontend_renderer/room_parts.hpp"
#include "oa/ui/frontend_state/oa_button_place.hpp"
#include "oa/ui/gui_input/tab_order.hpp"
#include "oa/ui/gui_layout.hpp"
#include "oa/ui/gui_layout/gui_gadget.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/controls.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/kit/theme.hpp"
#include "oa/ui/pad_controls.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {

namespace {

namespace mp = oa::ui::frontend_multiplayer;
namespace kit = oa::ui::kit;
namespace pad = oa::ui::pad_controls;
namespace place = oa::ui::frontend_state;
namespace room = oa::ui::frontend_renderer;
namespace gui = oa::ui::gui_layout;
namespace mode = oa::data::enhanced_mode;
namespace settings = oa::ui::engine_settings;

constexpr std::string_view screen_name = "enhanced-skirmish";
constexpr std::string_view switch_name = "enhanced-mode";
constexpr std::string_view label_name = "enhanced-mode.label";
constexpr std::string_view word_label = "Enhanced Mode";
constexpr std::string_view word_automation_on = "Enhanced Mode · Revision {n}";
constexpr std::string_view word_automation_off = "Enhanced Mode · off";
constexpr std::string_view word_card_change = "Click to change.";
constexpr kit::ControlId switch_id = 1;
constexpr kit::ControlId label_id = 2;
/// The card's slot: the switch, the one thing it describes.
constexpr int32_t card_slot = 0;

/// The rules column's records, from Commander down to Difficulty. The
/// topmost of them heads the column, and the switch stands at its head.
constexpr std::array<std::string_view, 5> rule_names{
    "CommanderDeath", "StartLocation", "Mapping", "LineOfSight", "Difficulty"
};

/// The label's top row, in the frame's pixels from its top: the label and
/// the switch stand as high in the strip right of SKIRMISH SETUP as the
/// battle room's stand right of BATTLE ROOM, centred on the title's rows.
constexpr int32_t label_row = 13;
/// The switch's top row, under the label, as the battle room's is.
constexpr int32_t switch_row = 26;
/// The frame rows one line of the room's label font takes.
constexpr int32_t label_rows = 11;
/// The rows left between the switch's focus marker and the column's first
/// part, where the switch stands just over the column.
constexpr int32_t column_gap = 2;

/// Returns one of the switch's words in the language shown.
///
/// @param english the words, in English
/// @return their translation, or the English
std::string shown(std::string_view english) {
    return std::string(oa::data::languages::interface_text(english));
}

/// The switch's text for automation: "Enhanced Mode · Revision 1", or
/// "Enhanced Mode · off".
///
/// @param revision the revision Settings' choice plays; 0 is Off
/// @return the text, in the language shown
std::string automation_text(uint32_t revision) {
    if (revision == 0)
        return shown(word_automation_off);
    std::string text = shown(word_automation_on);
    constexpr std::string_view holder = "{n}";
    if (const std::size_t at = text.find(holder); at != std::string::npos)
        text.replace(at, holder.size(), std::to_string(revision));
    return text;
}

kit::Rect local_of(const kit::Rect& rect, const kit::Rect& origin) noexcept {
    return {rect.x - origin.x, rect.y - origin.y, rect.width, rect.height};
}

place::PlaceRect as_place(const kit::Rect& rect) noexcept {
    return {rect.x, rect.y, rect.width, rect.height};
}

/// Returns the union of two rectangles.
///
/// @param into the rectangle so far; empty when its width is not positive
/// @param extra the rectangle to include
/// @return the union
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

/// Grows a rectangle of frame pixels by the room's focus marker round it.
///
/// @param rect the rectangle
/// @return the rectangle with the marker
room::SourceRect marked(const room::SourceRect& rect) noexcept {
    return {
        rect.x - room_focus_margin,
        rect.y - room_focus_margin,
        rect.width + 2 * room_focus_margin,
        rect.height + 2 * room_focus_margin
    };
}

/// Tells whether two rectangles of frame pixels share a pixel.
///
/// @param one a rectangle
/// @param other another
/// @return true when they overlap
bool meet(const room::SourceRect& one, const room::SourceRect& other) noexcept {
    return one.x < other.x + other.width && other.x < one.x + one.width &&
           one.y < other.y + other.height && other.y < one.y + one.height;
}

/// Tells whether a gadget takes the keyboard focus on the setup: the gadget
/// engine's rule, for a gadget that has an area.
///
/// @param gadget the gadget
/// @return true when Tab can stop on it
bool takes_focus(const gui::Gadget& gadget) noexcept {
    if (gadget.common.width <= 0 || gadget.common.height <= 0)
        return false;
    return gui::keyboard_focusable(gadget);
}

/// The switch's look, its words aside: its place, and the room kept for
/// the stamp, as the battle room's switch keeps it.
///
/// @param frame the switch, in frame pixels
/// @return the look
room::RoomButtonLook switch_look(const room::SourceRect& frame) {
    room::RoomButtonLook look;
    look.rect = frame;
    const room::SourceRect stamp = room::room_stamp_rect(frame);
    look.inset_left = stamp.x - frame.x + stamp.width + 2;
    look.narrower_font = true;
    return look;
}

} // namespace

/// The switch as a screen of the OA layer: not modal, no backdrop, not
/// opaque, so the setup shows round it. It takes the switch, the focus
/// handed to it, and the keys and the pad's A while it holds the focus.
struct Runtime::EnhancedSkirmishScreen final : LayerScreen {
    /// Makes the switch.
    ///
    /// @param runtime the runtime
    explicit EnhancedSkirmishScreen(Runtime& runtime) : runtime_(runtime) {}

    /// Tells whether the switch shows: on the skirmish setup, with no match
    /// and no message box, once the layer has its fonts.
    ///
    /// @param runtime the runtime
    /// @return true while it shows
    [[nodiscard]] static bool shows(Runtime& runtime) {
        return runtime.screen_ == Screen::skirmish && runtime.match_ == nullptr &&
               oa::ui::frontend_dialogs::dialog_count() == 0 &&
               runtime.oa_layer().screen_fonts() != nullptr;
    }

    /// Where the switch and its label lie, and what they show.
    struct Geometry {
        bool ok{};                ///< the setup shows and the parts were placed
        bool locked{};            ///< the settings' lock holds Enhanced Mode
        std::string lock{};       ///< that lock's words, in the language shown; empty for none
        uint32_t revision{};      ///< the revision Settings' choice plays; 0 is Off
        room::SourceRect frame{}; ///< the switch, in frame pixels
        room::SourceRect label_frame{};          ///< the label over it, in frame pixels
        kit::Rect bounds{};                      ///< the screen's place, in the layer's points
        kit::Rect button{};                      ///< the switch, in the layer's points
        kit::Rect label{};                       ///< the label, in the layer's points
        std::vector<FocusRecord> focusable{};    ///< the setup's records Tab can stop on
        std::vector<place::PlaceRect> gadgets{}; ///< every gadget, in the screen's points
        place::PlaceRect button_points{};        ///< the switch, for the arrows
        int32_t anchor{-1};                      ///< the column's first rule, under the switch
        int32_t after{-1};                       ///< the record Tab reads just after the switch
        int32_t before{-1};                      ///< the record Tab reads just before it
        std::optional<kit::Rect> card{};         ///< the open card, in the layer's points
        std::optional<kit::Rect> arrow{};        ///< its arrow
        kit::HoverCardLook card_look{};          ///< the open card's look
    };

    /// Returns "enhanced-skirmish".
    ///
    /// @return the name
    [[nodiscard]] std::string_view name() const override { return screen_name; }

    /// Returns the parts and the focus margin, in the window.
    ///
    /// @param placed_on what the screen is placed on
    /// @return its place; empty while it does not show
    [[nodiscard]] LayerPlacement placement(const LayerView& placed_on) const override {
        const Geometry laid = laid_out(placed_on);
        if (!laid.ok)
            return {};
        const int32_t percent = std::max(placed_on.scale_percent, int32_t{100});
        const kit::Rect shown_at = kit::to_canvas(laid.bounds, percent);
        return {
            {shown_at.x, shown_at.y, shown_at.width, shown_at.height},
            laid.bounds.width,
            laid.bounds.height,
            percent
        };
    }

    /// Tells that what the switch does not take goes on.
    ///
    /// @return false
    [[nodiscard]] bool modal() const override { return false; }

    /// Tells that the switch darkens nothing.
    ///
    /// @return false
    [[nodiscard]] bool backdrop() const override { return false; }

    /// Tells that the setup shows round the parts.
    ///
    /// @return false
    [[nodiscard]] bool opaque() const override { return false; }

    /// Tells that the switch draws the setup's marker, not the kit's ring.
    ///
    /// @return false
    [[nodiscard]] bool draws_kit_focus_ring() const override { return false; }

    /// Follows the view the switch is placed on.
    ///
    /// @param placed_on what the screen is placed on
    void lay_out(const LayerView& placed_on) override { view_ = placed_on; }

    /// Draws the label and the switch with the OA stamp, its value and its
    /// lamp, in the setup's own art and fonts, and the card while it is open.
    ///
    /// @param canvas where it draws
    void draw(const kit::Canvas& canvas) const override {
        const Geometry laid = laid_out(view_);
        if (!laid.ok)
            return;
        const room::RoomArt art = BrainSeatsAccess::screen_art(runtime_);
        const room::Surface& frame = BrainSeatsAccess::frame(runtime_);
        room::RoomCanvas parts = room::room_canvas(marked(laid.frame), &frame);
        const std::string value = room::room_text(mp::enhanced_revision_word(laid.revision));
        room::RoomButtonLook look = switch_look(laid.frame);
        look.caption = value;
        look.condition = room::ButtonCondition::normal;
        if (laid.locked)
            look.condition = room::ButtonCondition::disabled;
        else if (pressed_ && hovered_)
            look.condition = room::ButtonCondition::pressed;
        room::draw_room_switch(parts, art, look, lamp(laid));
        room::draw_room_stamp(parts, art, room::room_stamp_rect(laid.frame), room_stamp_icon());
        if (focus_ring_)
            room::draw_room_focus(parts, art, laid.frame);
        paint_room_parts(canvas, view_, laid.bounds, parts);

        room::RoomCanvas label = room::room_canvas(laid.label_frame, &frame);
        const std::string text = room::fit_room_text(
            art, room::RoomFont::label, room::room_text(shown(word_label)), laid.label_frame.width
        );
        const int32_t height = room::room_line_height(art, room::RoomFont::label);
        std::ignore = room::draw_room_text(
            label,
            art,
            room::RoomFont::label,
            text,
            laid.label_frame.x,
            laid.label_frame.y + (laid.label_frame.height - height) / 2,
            laid.label_frame.width
        );
        paint_room_parts(canvas, view_, laid.bounds, label);

        if (laid.card) {
            kit::DisplayList card;
            kit::add_hover_card(card, local_of(*laid.card, laid.bounds), laid.card_look);
            kit::paint(canvas, card);
        }
    }

    /// Takes a press on the switch: it turns the setting, or, while the
    /// setting is locked, shows the card. A press anywhere else clears the
    /// focus and goes on.
    ///
    /// @param kind pointer_move, pointer_down or pointer_up
    /// @param button the pointer's button
    /// @param at the pointer, in the screen's points
    /// @param finger_reach a finger's reach; 0 for a mouse
    /// @return redraw for the switch's own press; pass otherwise
    LayerAnswer
    pointer(ScreenInputKind kind, uint8_t button, kit::Point at, int32_t finger_reach) override {
        const Geometry laid = laid_out(view_);
        const bool inside = laid.ok && kit::contains(local_of(laid.button, laid.bounds), at);
        if (inside != hovered_) {
            hovered_ = inside;
            ++revision_;
        }
        if (laid.ok) {
            pointer_layer_ = {at.x + laid.bounds.x, at.y + laid.bounds.y};
            have_pointer_ = true;
            const int32_t card_before = card_.open_slot();
            follow_card(laid);
            if (card_.open_slot() != card_before)
                ++revision_;
        }
        const bool over = kind != ScreenInputKind::pointer_move && finger_reach > 0
                              ? finger_reaches_switch(laid, at, finger_reach)
                              : inside;
        if (kind == ScreenInputKind::pointer_down && button == SDL_BUTTON_LEFT) {
            if (over) {
                if (laid.locked) {
                    // Locked: the press shows the card, which says why.
                    std::ignore = card_.tap(card_slot);
                    ++revision_;
                    return LayerAnswer::redraw;
                }
                card_.close();
                pressed_ = true;
                ++revision_;
                return LayerAnswer::redraw;
            }
            pressed_ = false;
            if (focused_) {
                focused_ = false;
                focus_ring_ = false;
                ++revision_;
            }
            return LayerAnswer::pass;
        }
        if (kind == ScreenInputKind::pointer_up && button == SDL_BUTTON_LEFT && pressed_) {
            pressed_ = false;
            ++revision_;
            if (over && !laid.locked)
                turn();
            return LayerAnswer::redraw;
        }
        if (kind == ScreenInputKind::pointer_up && button == SDL_BUTTON_LEFT && over)
            return LayerAnswer::redraw;
        return LayerAnswer::pass;
    }

    /// Takes the keys the switch holds the focus for, the information key,
    /// which shows the card, and Escape while the card is open.
    ///
    /// @param pressed the key
    /// @param sdl_key the platform key; 0 for a pad action
    /// @return none or redraw when the switch takes it; pass otherwise
    LayerAnswer key(kit::Key pressed, uint32_t sdl_key) override {
        // Tab and Shift+Tab reach the layer's screens as Next control and
        // Previous control; the setup's own order follows Next button and
        // Previous button (shortcut), so these go on.
        if ((pressed == kit::Key::tab || pressed == kit::Key::back_tab) && sdl_key != 0)
            return LayerAnswer::pass;
        if (pressed == kit::Key::info && focused_ && focus_ring_ && card_.key_info(card_slot)) {
            ++revision_;
            return LayerAnswer::none;
        }
        if (pressed == kit::Key::escape && card_.key_close()) {
            ++revision_;
            return LayerAnswer::none;
        }
        return answer_key(pressed);
    }

    /// Takes Next button and Previous button as Tab's steps.
    ///
    /// @return none or redraw when the switch takes the step; pass otherwise
    LayerAnswer shortcut(uint32_t /*sdl_key*/, uint16_t /*modifiers*/) override {
        const MenuMove move = runtime_.menu_move(MenuMoveCount::down).move;
        if (move == MenuMove::next)
            return answer_key(kit::Key::tab);
        if (move == MenuMove::previous)
            return answer_key(kit::Key::back_tab);
        return LayerAnswer::pass;
    }

    /// Takes the pad's A and its focus moves on the same terms as the keyboard.
    ///
    /// @param action the gamepad action
    /// @return none or redraw when the switch takes it; pass otherwise
    LayerAnswer pad_action(pad::Action action) override {
        if (action == pad::Action::press)
            return answer_key(kit::Key::enter);
        if (action == pad::Action::focus_next)
            return answer_key(kit::Key::tab);
        if (action == pad::Action::focus_previous)
            return answer_key(kit::Key::back_tab);
        if (action == pad::Action::focus_up)
            return answer_key(kit::Key::up);
        if (action == pad::Action::focus_down)
            return answer_key(kit::Key::down);
        if (action == pad::Action::focus_left)
            return answer_key(kit::Key::left);
        if (action == pad::Action::focus_right)
            return answer_key(kit::Key::right);
        return LayerAnswer::pass;
    }

    /// Lets the wheel go on.
    ///
    /// @return pass
    LayerAnswer wheel(kit::Point /*at*/, float /*notches*/) override { return LayerAnswer::pass; }

    /// Returns the switch and its label, for automation, the screen reader
    /// and the pointer.
    ///
    /// The switch is enhanced-mode, which the endpoint lists as
    /// oa.enhanced-mode, as the battle room's switch is: a switch named
    /// "Enhanced Mode", checked while Settings' choice is On, its text
    /// "Enhanced Mode · Revision 1" or "Enhanced Mode · off", its
    /// description the lock's words while the settings' lock holds it. The
    /// label is enhanced-mode.label, an area Tab passes over. The open card's
    /// lines are battleroom.tip.line.<n>.
    ///
    /// @return the display list
    [[nodiscard]] kit::DisplayList display_list() const override {
        kit::DisplayList list;
        const Geometry laid = laid_out(view_);
        if (!laid.ok)
            return list;
        kit::Control control;
        control.id = switch_id;
        control.rect = local_of(laid.button, laid.bounds);
        control.enabled = !laid.locked;
        control.name = std::string(switch_name);
        control.kind = kit::ControlKind::toggle;
        control.label = shown(word_label);
        control.text = automation_text(laid.revision);
        control.checked = laid.revision != 0;
        control.description = laid.lock;
        list.controls.push_back(std::move(control));
        list.tab_order.push_back(switch_id);
        kit::Control label;
        label.id = label_id;
        label.rect = local_of(laid.label, laid.bounds);
        label.enabled = false;
        label.name = std::string(label_name);
        label.kind = kit::ControlKind::area;
        label.focusable = false;
        label.text = shown(word_label);
        list.controls.push_back(std::move(label));
        if (laid.card) {
            const kit::Rect card = local_of(*laid.card, laid.bounds);
            kit::add_hover_card(list, card, laid.card_look);
            mp::presence_card_controls(list, card, laid.card_look);
        }
        return list;
    }

    /// Returns the switch's hover, press and focus.
    ///
    /// @return the interaction
    [[nodiscard]] kit::Interaction interaction() const override {
        kit::Interaction shown_state;
        shown_state.hovered = hovered_ ? switch_id : kit::no_control;
        shown_state.pressed = pressed_ ? switch_id : kit::no_control;
        shown_state.focused = focused_ ? switch_id : kit::no_control;
        shown_state.focus_shown = focus_ring_;
        return shown_state;
    }

    /// Closes once the setup is gone, a match has started, or a message box
    /// is up. Gives up the focus once the setup's own focus is on a record
    /// again. Follows the words, the lamp, the lock and the place.
    ///
    /// @return close when it should leave; otherwise none
    LayerAnswer tick() override {
        if (!shows(runtime_))
            return LayerAnswer::close;
        if (focused_ && runtime_.frontend_focus() >= 0) {
            focused_ = false;
            focus_ring_ = false;
            ++revision_;
        }
        const int32_t card_before = card_.open_slot();
        follow_card(laid_out(view_));
        if (card_.open_slot() != card_before)
            ++revision_;
        const Geometry laid = laid_out(view_);
        std::string now = automation_text(laid.revision);
        now += '/';
        now += laid.lock;
        now += '/';
        now += std::to_string(laid.frame.x) + ',' + std::to_string(laid.frame.y) + ',' +
               std::to_string(laid.frame.width) + ',' + std::to_string(laid.frame.height);
        if (now != seal_) {
            seal_ = std::move(now);
            ++revision_;
        }
        return LayerAnswer::none;
    }

    /// Returns the switch's revision.
    ///
    /// @return the revision
    [[nodiscard]] uint64_t revision() const override { return revision_; }

    /// Has nothing of its own to close.
    void close(bool /*by_key*/) override {}

  private:

    /// Turns Settings' choice and saves it, as its switch under Engine
    /// Limits and OK do.
    void turn() {
        std::ignore = runtime_.choose_enhanced_mode(!runtime_.engine_settings().enhanced_mode);
        ++revision_;
    }

    /// The card: "Enhanced Mode", the revision Settings' choice plays, and
    /// what a press does or the lock that keeps it.
    ///
    /// @param laid the geometry
    /// @return the card, its arrow not yet pointed
    [[nodiscard]] static kit::HoverCardLook card_of(const Geometry& laid) {
        kit::HoverCardLook look;
        look.arrow = kit::Side::none;
        look.title = shown(word_label);
        kit::HoverCardRow row;
        row.value = mp::enhanced_revision_word(laid.revision);
        look.rows.push_back(std::move(row));
        look.block.push_back(laid.locked ? laid.lock : shown(word_card_change));
        return look;
    }

    /// Places the switch and its label in frame pixels: at the head of the
    /// rules column, in the strip right of SKIRMISH SETUP; where the setup's
    /// gadgets meet that place, just over the column's first part; where
    /// they meet that too, at the free place nearest the strip's
    /// (place_nearest_free), the label, the switch and the marker round it
    /// clear of every gadget and inside the frame. Where there is none, in
    /// the strip.
    ///
    /// @param laid the geometry; its frame and label_frame are set
    /// @param column the column's first rule, in frame pixels
    /// @param gadgets every gadget, in frame pixels
    /// @param picture the frame's size
    static void place_switch(
        Geometry& laid,
        const room::SourceRect& column,
        const std::vector<room::SourceRect>& gadgets,
        oa::ui::display_layout::Point picture
    ) {
        const auto set_place = [&](int32_t left, int32_t label_top) {
            laid.label_frame = {left, label_top, column.width, label_rows};
            laid.frame = {left, label_top + (switch_row - label_row), column.width, column.height};
        };
        const auto set_rows = [&](int32_t label_top) { set_place(column.x, label_top); };
        const auto clear = [&] {
            const room::SourceRect marker = marked(laid.frame);
            if (marker.x < 0 || laid.label_frame.y < 0 || marker.x + marker.width > picture.x ||
                marker.y + marker.height > picture.y)
                return false;
            return std::none_of(gadgets.begin(), gadgets.end(), [&](const room::SourceRect& one) {
                return meet(marker, one) || meet(laid.label_frame, one);
            });
        };
        set_rows(label_row);
        if (clear())
            return;
        // Just over the column: the topmost part in its span, its label
        // included, with the marker clear of it.
        int32_t head = column.y;
        for (const room::SourceRect& one : gadgets)
            if (one.x < column.x + column.width && column.x < one.x + one.width &&
                one.y + one.height <= column.y)
                head = std::min(head, one.y);
        set_rows(head - column_gap - room_focus_margin - column.height - (switch_row - label_row));
        if (clear())
            return;
        // The label and the marked switch as one block: the marker's columns
        // over its full height, from the label's top to the marker's foot.
        set_rows(label_row);
        const room::SourceRect marker = marked(laid.frame);
        const place::PlaceRect block{
            marker.x,
            laid.label_frame.y,
            marker.width,
            marker.y + marker.height - laid.label_frame.y
        };
        std::vector<place::PlaceRect> others;
        others.reserve(gadgets.size());
        for (const room::SourceRect& one : gadgets)
            others.push_back({one.x, one.y, one.width, one.height});
        if (const std::optional<place::PlaceRect> nearest =
                place::place_nearest_free(block, others, {0, 0, picture.x, picture.y}, 0))
            set_place(nearest->x + room_focus_margin, nearest->y);
    }

    /// Places the parts, from the setup that shows and Settings' choice.
    ///
    /// @param placed_on what the screen is placed on
    /// @param with_card place the open card too
    /// @return the geometry; not ok while the setup, its column or the fonts are absent
    [[nodiscard]] Geometry geometry_of(const LayerView& placed_on, bool with_card) const {
        Geometry laid;
        const kit::Fonts* fonts = runtime_.oa_layer().screen_fonts();
        if (fonts == nullptr || placed_on.picture_size.x <= 0 || !shows(runtime_))
            return laid;
        const auto& gadgets = runtime_.resources_.layout.gadgets;
        if (gadgets.size() < 2)
            return laid;
        const auto origin = runtime_.panel_origin();
        std::vector<room::SourceRect> frames;
        frames.reserve(gadgets.size());
        std::optional<room::SourceRect> column;
        for (std::size_t index = 1; index < gadgets.size(); ++index) {
            const gui::CommonFields& common = gadgets[index].common;
            if (common.width <= 0 || common.height <= 0)
                continue;
            const room::SourceRect frame{
                static_cast<int32_t>(origin.x) + common.x,
                static_cast<int32_t>(origin.y) + common.y,
                static_cast<int32_t>(common.width),
                static_cast<int32_t>(common.height)
            };
            frames.push_back(frame);
            const kit::Rect points =
                frame_to_points(placed_on, {frame.x, frame.y, frame.width, frame.height});
            if (points.width > 0 && points.height > 0)
                laid.gadgets.push_back(as_place(points));
            const bool rule =
                std::any_of(rule_names.begin(), rule_names.end(), [&](std::string_view rule_name) {
                    return Runtime::tdf_names_equal(common.name, rule_name);
                });
            if (rule && (!column || frame.y < column->y)) {
                column = frame;
                laid.anchor = static_cast<int32_t>(index);
            }
            if (takes_focus(gadgets[index])) {
                FocusRecord record;
                record.index = static_cast<int32_t>(index);
                record.at = as_place(points);
                record.frame_x = frame.x;
                record.frame_y = frame.y;
                laid.focusable.push_back(record);
            }
        }
        if (!column)
            return laid;
        place_switch(laid, *column, frames, placed_on.picture_size);

        // Settings' choice, the run's while the lock holds it.
        const settings::Lock lock = runtime_.enhanced_mode_lock();
        laid.locked = lock != settings::Lock::none;
        if (laid.locked)
            laid.lock = shown(settings::lock_words(lock));
        laid.revision = runtime_.engine_settings().enhanced_mode ? mode::highest_revision : 0;

        laid.button = frame_rect_points(placed_on, laid.frame);
        laid.label = frame_rect_points(placed_on, laid.label_frame);
        laid.button_points = as_place(laid.button);
        kit::Rect bounds = unite(frame_rect_points(placed_on, marked(laid.frame)), laid.label);

        // Tab reads the switch at the head of the setup's order, just before
        // the column's first rule: after the record before that rule, the
        // last of the order where the rule comes first.
        const std::vector<int32_t> order = oa::ui::gui_input::tab_order(gadgets);
        for (std::size_t at = 0; at < order.size(); ++at) {
            if (order[at] != laid.anchor)
                continue;
            laid.after = laid.anchor;
            laid.before = order[at == 0 ? order.size() - 1 : at - 1];
        }

        if (with_card) {
            const int32_t arrow_depth =
                kit::metrics_of(placed_on.frame.size_class).hover_card_arrow;
            laid.card_look = card_of(laid);
            const kit::Point size = kit::hover_card_size(*fonts, laid.card_look);
            const kit::Rect placed =
                mp::presence_card_place(laid.button, size, placed_on.frame.area, arrow_depth);
            mp::presence_card_point(laid.card_look, placed, laid.button);
            laid.card = placed;
            bounds = unite(bounds, placed);
            const int32_t across = 2 * arrow_depth - 1;
            const int32_t left = placed.x + laid.card_look.arrow_at - (arrow_depth - 1);
            if (laid.card_look.arrow == kit::Side::top)
                laid.arrow = kit::Rect{left, placed.y - arrow_depth, across, arrow_depth};
            else if (laid.card_look.arrow == kit::Side::bottom)
                laid.arrow = kit::Rect{left, placed.y + placed.height, across, arrow_depth};
            if (laid.arrow)
                bounds = unite(bounds, *laid.arrow);
        }
        laid.bounds = bounds;
        for (place::PlaceRect& gadget : laid.gadgets) {
            gadget.x -= laid.bounds.x;
            gadget.y -= laid.bounds.y;
        }
        laid.ok = bounds.width > 0 && bounds.height > 0;
        return laid;
    }

    /// The geometry for a view, the card placed while it is open.
    ///
    /// @param placed_on what the screen is placed on
    /// @return the geometry
    [[nodiscard]] Geometry laid_out(const LayerView& placed_on) const {
        return geometry_of(placed_on, card_.open_slot() == card_slot);
    }

    /// The lamp, as the setup's on and off buttons light theirs: green while
    /// Settings' choice plays a revision, red while it is Off. A locked
    /// switch is drawn grayed, which darkens it.
    ///
    /// @param laid the geometry
    /// @return the lamp
    [[nodiscard]] static room::RoomLamp lamp(const Geometry& laid) noexcept {
        return laid.revision != 0 ? room::RoomLamp::green : room::RoomLamp::red;
    }

    /// Tells whether a finger's reach lands on the switch. A gadget nearer
    /// the point, or one the point lies inside, keeps it.
    ///
    /// @param laid where the switch and the setup's gadgets lie
    /// @param at the finger, in the screen's points
    /// @param finger_reach how far the finger reaches, in points
    /// @return true when the finger presses the switch
    [[nodiscard]] bool
    finger_reaches_switch(const Geometry& laid, kit::Point at, int32_t finger_reach) const {
        if (!laid.ok || finger_reach <= 0)
            return false;
        const kit::Rect button = local_of(laid.button, laid.bounds);
        if (button.width <= 0 || button.height <= 0)
            return false;
        const place::PlaceRect button_place{button.x, button.y, button.width, button.height};
        if (place::nearer_gadget(at.x, at.y, button_place, laid.gadgets))
            return false;
        kit::DisplayList list = display_list();
        for (kit::Control& control : list.controls)
            if (control.id == switch_id)
                control.enabled = true;
        kit::Interaction trial = interaction();
        return kit::finger_down(trial, list, at, finger_reach).control == switch_id;
    }

    /// Follows the pointer for the card: resting on the switch opens it, and
    /// it stays while the pointer is on the switch or the card.
    ///
    /// @param laid the geometry
    void follow_card(const Geometry& laid) {
        bool over_button = false;
        bool over_card = false;
        if (laid.ok && have_pointer_) {
            const kit::Point local{
                pointer_layer_.x - laid.bounds.x, pointer_layer_.y - laid.bounds.y
            };
            over_button = kit::contains(local_of(laid.button, laid.bounds), local);
            over_card = (laid.card && kit::contains(local_of(*laid.card, laid.bounds), local)) ||
                        (laid.arrow && kit::contains(local_of(*laid.arrow, laid.bounds), local));
        }
        card_.over_card(over_card);
        std::ignore = card_.pointer(
            over_button ? card_slot : mp::presence_card_no_slot,
            static_cast<uint64_t>(SDL_GetTicks())
        );
    }

    /// Takes the focus onto the switch and clears the setup's own, and
    /// Mutators' where the setup opened with it there.
    ///
    /// @return redraw
    LayerAnswer take_focus() {
        focused_ = true;
        pressed_ = false;
        focus_ring_ = true;
        runtime_.release_mutator_button_focus();
        runtime_.set_frontend_focus(-1);
        ++revision_;
        return LayerAnswer::redraw;
    }

    /// Hands the focus to a record of the setup and clears the switch's marker.
    ///
    /// @param index the record
    /// @return redraw
    LayerAnswer hand_focus(int32_t index) {
        focused_ = false;
        focus_ring_ = false;
        runtime_.set_frontend_focus(index);
        ++revision_;
        return LayerAnswer::redraw;
    }

    /// Answers one key, for the keyboard and for the pad actions that become keys.
    ///
    /// @param pressed the key
    /// @return none or redraw when the switch takes it; pass otherwise
    LayerAnswer answer_key(kit::Key pressed) {
        const Geometry laid = laid_out(view_);
        if (!laid.ok)
            return LayerAnswer::pass;
        const int32_t current = runtime_.frontend_focus();
        if (!focused_) {
            if (pressed == kit::Key::tab && current == laid.before && laid.before > 0)
                return take_focus();
            if (pressed == kit::Key::back_tab && current == laid.after && laid.after > 0)
                return take_focus();
            if (pressed == kit::Key::up && current == laid.anchor && laid.anchor > 0)
                return take_focus();
            return LayerAnswer::pass;
        }
        if (pressed == kit::Key::enter || pressed == kit::Key::space) {
            if (!laid.locked) {
                turn();
            } else {
                std::ignore = card_.key_info(card_slot);
                ++revision_;
            }
            return LayerAnswer::redraw;
        }
        if (pressed == kit::Key::tab) {
            const int32_t next = laid.after > 0 ? laid.after : laid.anchor;
            return next > 0 ? hand_focus(next) : LayerAnswer::none;
        }
        if (pressed == kit::Key::back_tab)
            return laid.before > 0 ? hand_focus(laid.before) : LayerAnswer::none;
        if (pressed == kit::Key::up || pressed == kit::Key::down || pressed == kit::Key::left ||
            pressed == kit::Key::right) {
            Aim aim = Aim::up;
            if (pressed == kit::Key::down)
                aim = Aim::down;
            else if (pressed == kit::Key::left)
                aim = Aim::left;
            else if (pressed == kit::Key::right)
                aim = Aim::right;
            const int32_t next = nearest_record(laid.focusable, laid.button_points, aim);
            return next > 0 ? hand_focus(next) : LayerAnswer::none;
        }
        return LayerAnswer::pass;
    }

    Runtime& runtime_;               ///< the runtime whose setup it shows over
    LayerView view_{};               ///< the view it was last laid out for
    bool hovered_{};                 ///< the pointer is over the switch
    bool pressed_{};                 ///< a press on the switch is held
    bool focused_{};                 ///< the keyboard focus is on the switch
    bool focus_ring_{};              ///< the setup's focus marker is drawn on it
    uint64_t revision_{};            ///< counts the changes to how it looks
    std::string seal_{};             ///< the words, lock and place last drawn
    mp::PresenceCardTrigger card_{}; ///< when the card opens and closes
    bool have_pointer_{};            ///< the pointer has been seen
    kit::Point pointer_layer_{};     ///< the pointer, in the layer's points
};

void Runtime::keep_enhanced_skirmish_screen() {
    OaLayer& layer = oa_layer();
    if (!EnhancedSkirmishScreen::shows(*this) || layer.find(screen_name) != nullptr)
        return;
    layer.push(std::make_unique<EnhancedSkirmishScreen>(*this));
}

} // namespace oa::app
