// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the screens of the OA layer that stand on a room of the game share:
// the Enhanced Mode switches, the Mutators buttons and the computer seats'
// brains, on the skirmish setup, the campaign's setups and the battle room.
// RoomPartScreen gives the layer the answers they have in common;
// RoomButtonScreen is one of them that is a single button with a card;
// BrainMenuScreen is one that opens the brain menu on a seat. Each screen
// supplies its controls, where it stands, what a press does and where the
// focus goes.
#pragma once

#include "brain_seats_room.hpp"
#include "oa_button_focus.hpp"
#include "oa_layer.hpp"

#include "oa/app/runtime.hpp"
#include "oa/ui/brain_picker/menu.hpp"
#include "oa/ui/brain_picker/model.hpp"
#include "oa/ui/frontend_multiplayer/presence_card.hpp"
#include "oa/ui/frontend_renderer/room_parts.hpp"
#include "oa/ui/frontend_state/oa_button_place.hpp"
#include "oa/ui/gui_layout/gui_gadget.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/pad_controls.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {

/// Returns the union of two rectangles.
///
/// @param into the rectangle so far; empty when its width is not positive
/// @param extra the rectangle to include; nothing when it is empty
/// @return the union
[[nodiscard]] oa::ui::kit::Rect
unite(const oa::ui::kit::Rect& into, const oa::ui::kit::Rect& extra) noexcept;

/// Returns a rectangle in a screen's own points.
///
/// @param rect the rectangle, in the layer's points
/// @param origin the screen's place, in the layer's points
/// @return the rectangle
[[nodiscard]] oa::ui::kit::Rect
local_of(const oa::ui::kit::Rect& rect, const oa::ui::kit::Rect& origin) noexcept;

/// Returns a rectangle as the placing rules take it.
///
/// @param rect the rectangle, in points or in frame pixels
/// @return the same rectangle
[[nodiscard]] oa::ui::frontend_state::PlaceRect as_place(const oa::ui::kit::Rect& rect) noexcept;

/// Returns a placed rectangle as the kit and the room's art take it.
///
/// @param rect the rectangle
/// @return the same rectangle
[[nodiscard]] oa::ui::kit::Rect as_kit(const oa::ui::frontend_state::PlaceRect& rect) noexcept;

/// Grows a part by the room's focus marker round it.
///
/// @param rect the part, in frame pixels
/// @return the part with the marker
[[nodiscard]] oa::ui::frontend_renderer::SourceRect
focus_marked(const oa::ui::frontend_renderer::SourceRect& rect) noexcept;

/// Tells whether two rectangles of frame pixels share a pixel.
///
/// @param first a rectangle
/// @param second another
/// @return true when they do
[[nodiscard]] bool meets(
    const oa::ui::frontend_renderer::SourceRect& first,
    const oa::ui::frontend_renderer::SourceRect& second
) noexcept;

/// Tells whether a rectangle of frame pixels holds a pixel.
///
/// @param rect the rectangle
/// @param at the pixel
/// @return true when it does
[[nodiscard]] bool
holds_pixel(const oa::ui::frontend_renderer::SourceRect& rect, oa::ui::kit::Point at) noexcept;

/// Tells whether a gadget takes the keyboard focus on a setup: the gadget
/// engine's rule, for a gadget that has an area. One without is not drawn.
///
/// @param gadget the gadget
/// @return true when Tab can stop on it
[[nodiscard]] bool takes_focus(const oa::ui::gui_layout::Gadget& gadget) noexcept;

/// Returns the look of a button with the OA stamp, its words aside: its
/// place, the room kept for the stamp, and words that may be drawn narrower.
///
/// @param frame the button, in frame pixels
/// @return the look
[[nodiscard]] oa::ui::frontend_renderer::RoomButtonLook
stamped_look(const oa::ui::frontend_renderer::SourceRect& frame);

/// Returns the hooks a seat's label and card look their words up through, in
/// the language shown.
///
/// @return the hooks
[[nodiscard]] oa::ui::library::TextHooks room_text_hooks();

/// Adds words to a display list as an area Tab passes over.
///
/// @param[in,out] list the list
/// @param id the control's id
/// @param rect its place, in the screen's points
/// @param name its automation name, without oa.
/// @param text the words
void add_words_area(
    oa::ui::kit::DisplayList& list,
    oa::ui::kit::ControlId id,
    const oa::ui::kit::Rect& rect,
    std::string_view name,
    std::string text
);

/// Draws a line beside START in the room's label font, ended at the line's
/// right edge.
///
/// @param canvas the screen's canvas
/// @param seen what the layer's screens are placed on
/// @param bounds the screen's place, in the layer's points
/// @param art the room's art
/// @param room_frame the room's picture
/// @param line the line's place, in frame pixels
/// @param text the words, in the room's bytes, cut to the place
void draw_waiting_line(
    const oa::ui::kit::Canvas& canvas,
    const LayerView& seen,
    const oa::ui::kit::Rect& bounds,
    const oa::ui::frontend_renderer::RoomArt& art,
    const oa::ui::frontend_renderer::Surface& room_frame,
    const oa::ui::frontend_renderer::SourceRect& line,
    std::string_view text
);

/// Tab's neighbours of a part that follows one record of the battle room.
struct RoomOrder {
    int32_t after{-1}; ///< the record just after that one
    int32_t first{-1}; ///< the first record of the room's order
    int32_t last{-1};  ///< the last one
};

/// Finds Tab's neighbours in the battle room's own order.
///
/// @param records the records Tab can stop on
/// @param before the record the part follows; -1 for none
/// @return the neighbours; -1 for each there is none of
[[nodiscard]] RoomOrder
battle_room_order(const std::vector<FocusRecord>& records, int32_t before) noexcept;

/// The open card of a screen, in the layer's points.
struct RoomCard {
    std::optional<oa::ui::kit::Rect> at{};    ///< the card; nothing while it is closed
    std::optional<oa::ui::kit::Rect> arrow{}; ///< its arrow; nothing without one
    oa::ui::kit::HoverCardLook look{};        ///< its look, its arrow pointed

    /// Opens the card by what it describes, its arrow pointed there.
    ///
    /// @param words the card's look, its arrow not yet pointed
    /// @param fonts the fonts it is measured in
    /// @param seen what the layer's screens are placed on
    /// @param badge what it describes, in the layer's points
    /// @param[in,out] bounds the screen's place, grown by the card and its arrow
    void open(
        oa::ui::kit::HoverCardLook words,
        const oa::ui::kit::Fonts& fonts,
        const LayerView& seen,
        const oa::ui::kit::Rect& badge,
        oa::ui::kit::Rect& bounds
    );

    /// Tells whether the card or its arrow holds a point.
    ///
    /// @param point the point, in the layer's points
    /// @return true when it does
    [[nodiscard]] bool holds(oa::ui::kit::Point point) const noexcept;

    /// Draws the card while it is open.
    ///
    /// @param canvas the screen's canvas
    /// @param bounds the screen's place, in the layer's points
    void draw(const oa::ui::kit::Canvas& canvas, const oa::ui::kit::Rect& bounds) const;

    /// Adds the card's lines while it is open, battleroom.tip.line.<n>.
    ///
    /// @param[in,out] list the display list
    /// @param bounds the screen's place, in the layer's points
    void add_controls(oa::ui::kit::DisplayList& list, const oa::ui::kit::Rect& bounds) const;
};

/// A screen of the OA layer that stands on a room: not modal, no backdrop,
/// not opaque, so the room shows round it, its focus marker the room's. It
/// takes the keys, Next button and Previous button, and the pad's focus
/// moves and A, all on the same terms; what it does not take goes on.
class RoomPartScreen : public LayerScreen {
  public:

    /// Returns the screen's parts and their focus margin, in the window.
    ///
    /// @param placed_on what the screen is placed on
    /// @return its place; empty while it does not show
    [[nodiscard]] LayerPlacement placement(const LayerView& placed_on) const final;

    /// Tells that what the screen does not take goes on.
    ///
    /// @return false
    [[nodiscard]] bool modal() const final { return false; }

    /// Tells that the screen darkens nothing.
    ///
    /// @return false
    [[nodiscard]] bool backdrop() const final { return false; }

    /// Tells that the room shows round the parts.
    ///
    /// @return false
    [[nodiscard]] bool opaque() const final { return false; }

    /// Tells that the parts draw the room's marker, not the kit's ring. They
    /// sit in the room's Tab order, so the family's ring is the one drawn,
    /// and the tree follows it.
    ///
    /// @return false
    [[nodiscard]] bool draws_kit_focus_ring() const final { return false; }

    /// Follows the view the screen is placed on.
    ///
    /// @param placed_on what the screen is placed on
    void lay_out(const LayerView& placed_on) final { view_ = placed_on; }

    /// Takes the information key, which shows the focused part's card,
    /// Escape while a card is open, and the keys answer_key takes. Tab and
    /// Shift+Tab of the keyboard go on: they reach the layer's screens as
    /// Next control and Previous control, and the room's own order follows
    /// Next button and Previous button (shortcut).
    ///
    /// @param pressed the key
    /// @param sdl_key the platform key; 0 for a pad action or an order step
    /// @return none or redraw when the screen takes it; pass otherwise
    LayerAnswer key(oa::ui::kit::Key pressed, uint32_t sdl_key) override;

    /// Takes Next button and Previous button as Tab's steps, whichever keys
    /// the player's layout binds, and lets every other shortcut go on.
    ///
    /// @return none or redraw when the screen takes the step; pass otherwise
    LayerAnswer shortcut(uint32_t /*sdl_key*/, uint16_t /*modifiers*/) override;

    /// Takes the pad's focus moves and A on the same terms as the keyboard.
    ///
    /// @param action the gamepad action
    /// @return none or redraw when the screen takes it; pass otherwise
    LayerAnswer pad_action(oa::ui::pad_controls::Action action) override;

    /// Lets the wheel go on.
    ///
    /// @return pass
    LayerAnswer wheel(oa::ui::kit::Point /*at*/, float /*notches*/) override {
        return LayerAnswer::pass;
    }

    /// Returns the screen's revision.
    ///
    /// @return the revision
    [[nodiscard]] uint64_t revision() const final { return revision_; }

    /// Has nothing of its own to close.
    void close(bool /*by_key*/) override {}

  protected:

    /// Makes the screen.
    ///
    /// @param runtime the runtime whose room it stands on
    explicit RoomPartScreen(Runtime& runtime) : runtime_(runtime) {}

    /// Returns the place of the screen's parts, their focus margin and its
    /// open card.
    ///
    /// @param placed_on what the screen is placed on
    /// @return the place, in the layer's points; empty while it does not show
    [[nodiscard]] virtual oa::ui::kit::Rect bounds_on(const LayerView& placed_on) const = 0;

    /// Returns the slot whose card the information key shows.
    ///
    /// @return the slot; presence_card_no_slot where the key may only close
    ///     the open card; nothing where it goes on
    [[nodiscard]] virtual std::optional<int32_t> focused_card() const = 0;

    /// Answers one key: Tab's steps, the arrows and a press.
    ///
    /// @param pressed the key
    /// @return none or redraw when the screen takes it; pass otherwise
    virtual LayerAnswer answer_key(oa::ui::kit::Key pressed) = 0;

    /// Returns the battle room's art, read once while the screen lives.
    ///
    /// @return the art; without resources when it could not be read
    [[nodiscard]] oa::ui::frontend_renderer::RoomArt battle_art() const;

    /// Notes where the pointer is, by the layer's points: a card that opens
    /// moves the screen's own.
    ///
    /// @param at the pointer, in the screen's points
    /// @param bounds the screen's place, in the layer's points
    void note_pointer(oa::ui::kit::Point at, const oa::ui::kit::Rect& bounds) noexcept;

    /// Counts a change when what the screen shows is no longer what it was.
    ///
    /// @param now a text that changes with what the screen shows
    void follow_seal(std::string now);

    Runtime& runtime_;    ///< the runtime whose room it stands on
    LayerView view_{};    ///< the view it was last laid out for
    uint64_t revision_{}; ///< counts the changes to how it looks
    oa::ui::frontend_multiplayer::PresenceCardTrigger card_{}; ///< when the card opens and closes
    bool focus_ring_{};                                        ///< the focus marker is drawn
    bool opened_focus_{};                ///< the screen has placed its opening focus
    bool have_pointer_{};                ///< the pointer has been seen
    oa::ui::kit::Point pointer_layer_{}; ///< the pointer, in the layer's points

  private:

    std::string seal_{}; ///< what the screen last showed
    /// The battle room's art; nothing before its first use or when it could not be read.
    mutable std::optional<oa::ui::frontend_renderer::ScreenResources> battle_art_{};
    mutable bool battle_art_read_{}; ///< the battle room's art has been read
};

/// Where one button stands on a room, and the room's records round it.
struct RoomButtonPlace {
    bool ok{};                                     ///< the room shows and the button was placed
    bool locked{};                                 ///< a press does not do what the button does
    oa::ui::frontend_renderer::SourceRect frame{}; ///< the button, in frame pixels
    oa::ui::kit::Rect button{};                    ///< the button, in the layer's points
    oa::ui::kit::Rect bounds{};                    ///< the screen's place, in the layer's points
    std::vector<FocusRecord> focusable{};          ///< the room's records Tab can stop on
    /// Every control of the room with an area, in the screen's points.
    std::vector<oa::ui::frontend_state::PlaceRect> gadgets{};
    int32_t before{-1}; ///< the record Tab reads just before the button
    int32_t after{-1};  ///< the record Tab reads just after it
    int32_t first{-1};  ///< the record Tab goes to where none is after
    int32_t last{-1};   ///< the record Shift+Tab goes to where none is before
    int32_t over{-1};   ///< the record over the button, which Down leaves for it
    int32_t under{-1};  ///< the record under the button, which Up leaves for it
    RoomCard card{};    ///< the open card

    /// Opens the card, moves the gadgets into the screen's points and tells
    /// whether the button has a place. Its button, bounds and gadgets, those
    /// in the layer's points, are set.
    ///
    /// @param card_look the card's look; null while it is closed
    /// @param fonts the fonts the card is measured in
    /// @param seen what the layer's screens are placed on
    void finish(
        const oa::ui::kit::HoverCardLook* card_look,
        const oa::ui::kit::Fonts& fonts,
        const LayerView& seen
    );
};

/// What a room's button is for, which decides how it answers beside its press.
enum class RoomButtonUse : uint8_t {
    /// A press opens a window. A locked button takes a press and does
    /// nothing. Return hides the focus marker as the window opens.
    opens_window,
    /// A press turns a setting. A locked button shows its card instead, to
    /// the pointer and to the keys, and the button takes every release over
    /// it.
    turns_setting,
};

/// One button on a room, with a card: its press, hover, focus and card.
class RoomButtonScreen : public RoomPartScreen {
  public:

    /// Takes a press on the button. A press anywhere else clears the focus
    /// and goes on.
    ///
    /// A mouse presses the drawn rectangle. A finger presses by its reach
    /// when no control of the room is nearer the point. A point inside a
    /// control stays that control's.
    ///
    /// @param kind pointer_move, pointer_down or pointer_up
    /// @param button the pointer's button
    /// @param at the pointer, in the screen's points
    /// @param finger_reach a finger's reach; 0 for a mouse
    /// @return redraw for the button's own press; pass otherwise
    LayerAnswer pointer(
        ScreenInputKind kind, uint8_t button, oa::ui::kit::Point at, int32_t finger_reach
    ) final;

    /// Returns the button's hover, press and focus.
    ///
    /// @return the interaction
    [[nodiscard]] oa::ui::kit::Interaction interaction() const final;

    /// Closes once the room is gone. Gives up the focus once the room's own
    /// focus is on a record again, so the two markers never show at once.
    /// Follows the pointer for the card, and what the button shows.
    ///
    /// @return close when it should leave; otherwise none
    LayerAnswer tick() override;

  protected:

    /// The button's control id.
    static constexpr oa::ui::kit::ControlId button_id = 1;

    /// Makes the button.
    ///
    /// @param runtime the runtime whose room it stands on
    /// @param use what a press is for
    RoomButtonScreen(Runtime& runtime, RoomButtonUse use) : RoomPartScreen(runtime), use_(use) {}

    /// Places the button, and its card while that is open.
    ///
    /// @param placed_on what the screen is placed on
    /// @return the place; not ok while the button does not show
    [[nodiscard]] virtual RoomButtonPlace place_on(const LayerView& placed_on) const = 0;

    /// Tells whether the room the button stands on is gone.
    ///
    /// @return true when the screen should leave
    [[nodiscard]] virtual bool room_gone() const = 0;

    /// Returns the record the room's own focus is on.
    ///
    /// @return the record; -1 for none
    [[nodiscard]] virtual int32_t room_focus() const = 0;

    /// Tells whether the room's own focus is on a record, which takes the
    /// button's away.
    ///
    /// @return true while it is
    [[nodiscard]] virtual bool room_has_focus() const = 0;

    /// Moves the room's own focus.
    ///
    /// @param index the record; -1 for none
    virtual void set_room_focus(int32_t index) = 0;

    /// Does what the button does. It is called only while it is not locked.
    virtual void press() = 0;

    /// Returns a text that changes when the button's words, lamp or place do.
    ///
    /// @return the text
    [[nodiscard]] virtual std::string seal() const = 0;

    /// Answers one key: Tab and the arrows reach the button from the records
    /// beside it and leave it for them, and Return and Space press it. While
    /// the focus marker is hidden only Tab's steps are the button's.
    ///
    /// @param pressed the key
    /// @return none or redraw when the button takes it; pass otherwise
    LayerAnswer answer_key(oa::ui::kit::Key pressed) override;

    /// Tells whether the button's card is open.
    ///
    /// @return true while it is
    [[nodiscard]] bool card_open() const noexcept { return card_.open_slot() == card_slot; }

    /// Takes the focus onto the button and clears the room's own.
    ///
    /// @return redraw
    LayerAnswer take_focus();

    /// Clears the button's focus and leaves the room's where it is.
    void drop_focus() noexcept;

    bool hovered_{}; ///< the pointer is over the button
    bool pressed_{}; ///< a press on the button is held
    bool focused_{}; ///< the keyboard focus is on the button

  private:

    /// The card's slot: the button, the one thing it describes.
    static constexpr int32_t card_slot = 0;

    /// Returns the button's place with its focus margin and open card.
    ///
    /// @param placed_on what the screen is placed on
    /// @return the place, in the layer's points; empty while the button does not show
    [[nodiscard]] oa::ui::kit::Rect bounds_on(const LayerView& placed_on) const final;

    /// Returns the button's card slot while its focus marker shows.
    ///
    /// @return the slot; nothing otherwise
    [[nodiscard]] std::optional<int32_t> focused_card() const final;

    /// Tells whether a finger's reach lands on the button. A control nearer
    /// the point, or one the point lies inside, keeps it. A locked button is
    /// still the one the finger lands on.
    ///
    /// @param laid where the button and the room's controls lie
    /// @param at the finger, in the screen's points
    /// @param finger_reach how far the finger reaches, in points
    /// @return true when the finger presses the button
    [[nodiscard]] bool
    finger_reaches(const RoomButtonPlace& laid, oa::ui::kit::Point at, int32_t finger_reach) const;

    /// Follows the pointer for the card: resting on the button opens it, and
    /// it stays while the pointer is on the button or the card.
    ///
    /// @param laid the place
    void follow_card(const RoomButtonPlace& laid);

    /// Hands the focus to a record of the room and clears the button's marker.
    ///
    /// @param index the record
    /// @return redraw; none when there is no record
    LayerAnswer hand_focus(int32_t index);

    RoomButtonUse use_; ///< what a press is for
};

/// Where a room's computer seats stand, beside the seats themselves.
struct BrainRoomPlace {
    bool ok{};                            ///< a seat was placed
    oa::ui::kit::Rect bounds{};           ///< the screen's place, in the layer's points
    std::vector<FocusRecord> focusable{}; ///< the room's records Tab can stop on
    /// Every control of the room, in the screen's points.
    std::vector<oa::ui::frontend_state::PlaceRect> gadgets{};
    RoomCard card{}; ///< the open card
};

/// The brains of a room's computer seats: the menu a seat opens, and the
/// seat the pointer, a press and the focus are on.
class BrainMenuScreen : public RoomPartScreen {
  public:

    /// Takes the open menu's keys, and otherwise the keys every part takes.
    ///
    /// @param pressed the key
    /// @param sdl_key the platform key; 0 for a pad action or an order step
    /// @return none or redraw when the screen takes it; pass otherwise
    LayerAnswer key(oa::ui::kit::Key pressed, uint32_t sdl_key) override;

    /// Lets the wheel go on, and takes it while the menu is open.
    ///
    /// @return pass, or none while the menu is open
    LayerAnswer wheel(oa::ui::kit::Point /*at*/, float /*notches*/) final {
        return menu_.seat >= 0 ? LayerAnswer::none : LayerAnswer::pass;
    }

    /// Closes the menu, when it is open.
    void close(bool /*by_key*/) final { menu_ = {}; }

  protected:

    /// The card's slot while the menu is open: the menu's selected row.
    static constexpr int32_t menu_card_slot = 1000;
    /// The menu's control ids start here.
    static constexpr oa::ui::kit::ControlId menu_id_base = 200;

    /// A seat and the row it stands on.
    struct SeatRowTop {
        int32_t slot{-1}; ///< the seat's slot
        int32_t y{};      ///< its top
    };

    using RoomPartScreen::RoomPartScreen;

    /// Returns the art the menu is drawn with.
    ///
    /// @return the art
    [[nodiscard]] virtual oa::ui::frontend_renderer::RoomArt menu_art() const = 0;

    /// Opens the menu on a seat; nothing on one that has none.
    ///
    /// @param slot the seat's slot
    virtual void open_menu(int32_t slot) = 0;

    /// Opens the brain picker on a seat; nothing on one that has none.
    ///
    /// @param slot the seat's slot
    virtual void open_picker(int32_t slot) = 0;

    /// Writes the menu's choice.
    ///
    /// @param slot the seat's slot
    /// @param choice the choice
    /// @param every true for every computer seat
    virtual void
    write_choice(int32_t slot, const oa::ui::brain_picker::Choice& choice, bool every) = 0;

    /// Goes to the Library for more brains, where the menu offers that row.
    virtual void get_more_brains() {}

    /// Tells where the pointer and the focus are among the seats.
    ///
    /// @return where they are
    [[nodiscard]] virtual SeatCardInput card_input() const = 0;

    /// Follows the pointer and the focus for the card, and counts a change
    /// when it opens or closes. While the menu is open, the card is the
    /// selected row's, at once.
    ///
    /// @param input where the pointer and the focus are
    void follow_card(const SeatCardInput& input);

    /// Takes the pointer while the menu is open: a move selects the row
    /// under it, a press on a row answers it, and a press outside closes
    /// the menu. Every press is taken.
    ///
    /// @param kind pointer_move, pointer_down or pointer_up
    /// @param button the pointer's button
    /// @param pixel the pointer, in frame pixels
    /// @return redraw when it changed what is drawn; none otherwise
    LayerAnswer menu_pointer(ScreenInputKind kind, uint8_t button, oa::ui::kit::Point pixel);

    /// Draws the menu as the room's list box, while it is open.
    ///
    /// @param canvas the screen's canvas
    /// @param bounds the screen's place, in the layer's points
    void draw_menu(const oa::ui::kit::Canvas& canvas, const oa::ui::kit::Rect& bounds) const;

    /// Finishes the place: adds the open menu and the open card, moves the
    /// gadgets into the screen's points and tells whether it has a place. The
    /// card is, beside the open menu, at the menu's top and with no arrow,
    /// that of its selected row, a brain's or the built-in player's; otherwise
    /// a seat's, by its button.
    ///
    /// @param[in,out] laid the place, its bounds holding the seats and its
    ///     gadgets in the layer's points
    /// @param seat what the open card's seat shows; null for none
    /// @param badge that seat's button, in the layer's points
    /// @param seen what the layer's screens are placed on
    void finish_place(
        BrainRoomPlace& laid,
        const oa::ui::brain_picker::SeatShown* seat,
        const oa::ui::kit::Rect& badge,
        const LayerView& seen
    ) const;

    /// Returns a text that changes when the focused seat, the card or the menu do.
    ///
    /// @return the text
    [[nodiscard]] std::string menu_seal() const;

    /// Finds the seat on the nearest row above or below a seat's.
    ///
    /// @param rows the seats
    /// @param slot the seat's slot
    /// @param down true for the row below
    /// @return that seat's slot, or -1
    [[nodiscard]] static int32_t
    neighbour_seat(std::span<const SeatRowTop> rows, int32_t slot, bool down) noexcept;

    /// Puts the opening focus on a seat, its marker hidden unless the player
    /// always shows it.
    ///
    /// @param slot the seat's slot; nothing changes for -1
    void open_focus(int32_t slot);

    BrainMenu menu_{};         ///< the brain menu; closed while its seat is -1
    uint8_t menu_press_{};     ///< the button a press on the open menu is held with; 0 for none
    int32_t hovered_slot_{-1}; ///< the seat the pointer is over; -1 for none
    int32_t pressed_slot_{-1}; ///< the seat a press is held on; -1 for none
    int32_t focused_slot_{-1}; ///< the seat the keyboard focus is on; -1 for none
    bool card_pressed_{};      ///< a press started on the open card

  private:

    /// Places the open card on a place.
    ///
    /// @param[in,out] laid the place, its bounds grown by the card
    /// @param seat what the open card's seat shows; null for none
    /// @param badge that seat's button, in the layer's points
    /// @param seen what the layer's screens are placed on
    void place_card(
        BrainRoomPlace& laid,
        const oa::ui::brain_picker::SeatShown* seat,
        const oa::ui::kit::Rect& badge,
        const LayerView& seen
    ) const;

    /// Returns the focused seat, whose card the information key shows.
    ///
    /// @return the seat's slot; presence_card_no_slot while none is focused
    [[nodiscard]] std::optional<int32_t> focused_card() const final;

    /// Does what the menu asked: writes the choice, closes, opens the
    /// picker, or leaves for the Library.
    ///
    /// @param answer the menu's answer
    void apply(const BrainMenuAnswer& answer);
};

} // namespace oa::app
