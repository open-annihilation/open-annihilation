// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' battle overlay: the flow map's places and orders on the shared
// touch and pad controls, and the bridge to the commands the match installed.
#pragma once

#include "oa/ui/pad_controls.hpp"
#include "oa/ui/touch_gestures.hpp"
#include "oa/ui/touch_hud.hpp"

#include <array>
#include <cstdint>

namespace oa::kingdoms::ui::touch {

/// The battle's frame the overlay is laid out on, and what the battle says of an event's point.
struct View {
    int width{};           ///< the frame's, in the pixels the events' points are in
    int height{};          ///< the frame's
    bool left_handed{};    ///< mirror the controls beside the side panel, which stays
    bool finger{};         ///< a finger has landed in this battle
    bool pad{};            ///< a gamepad is open; a grip key alone does not open it
    const char* faction{}; ///< the battle's faction screen while no overlay shows
    /// The window is a phone's (oa::ui::touch_hud::classify_device over its size in points).
    /// The frame says nothing of it: a small window's frame is larger than the window.
    bool phone{};
    /// The row the lower buttons stay above: the top of the build buttons, or of the bottom bar
    /// where none show. 0 leaves the buttons where the design has them.
    int floor{};
    bool panel_left{}; ///< the side panel and the minimap are at the left, not at the right
    uint64_t now_ms{}; ///< the time of the event
    uint32_t hold_ms{oa::ui::pad_controls::default_hold_ms}; ///< the player's hold delay
    /// The event's point is on the match's own panels, or a dialog holds the battle: a finger
    /// there presses as a mouse does, with no gesture.
    bool on_panel{};
    bool placing{};      ///< a building waits for its site
    bool drag_scrolls{}; ///< one finger's drag moves the map, and draws the box only after a hold
    /// Touch control size, as control_size_scale gives it. 1 is Standard. A factor that is not
    /// above zero is read as 1.
    float control_scale{1};
    /// QUEUE and ADD turn off after the first action that uses them.
    bool latch_one_action{};
    /// Button prompts. Off hides the badges; any other choice sets the glyph set.
    oa::ui::pad_controls::Prompts prompts{oa::ui::pad_controls::Prompts::automatic};
    /// The pad in use, which Automatic prompts follow.
    oa::ui::pad_controls::PadType pad_type{oa::ui::pad_controls::PadType::standard};
    /// Scheme, which the pad HUD's button map follows.
    oa::ui::pad_controls::Scheme scheme{oa::ui::pad_controls::Scheme::trackpads};
};

/// A build button the match shows.
struct BuildButton {
    oa::ui::touch_hud::Rect at{}; ///< its portrait, in the frame's pixels
    bool available{};             ///< it can be pressed
};

/// The most build buttons the ring turns its pages through.
inline constexpr std::size_t max_build_buttons = 48;

/// The build buttons of the selected builder, in the match's order. None without one.
struct BuildMenu {
    std::array<BuildButton, max_build_buttons> buttons{}; ///< the first count are used
    uint8_t count{};
    bool factory{}; ///< a press adds to a queue, rather than carrying a building to its site
};

/// What one event asks the battle to do.
enum class Effect : uint8_t {
    none,    ///< the battle's own handling
    consume, ///< the overlay took the event
    key,     ///< rewrite the event as an installed command
    click,   ///< rewrite the event as a pointer button
    chat,    ///< open the chat line in place of the event
    photo,   ///< open photo mode in place of the event
    steps,   ///< do Decision::steps in place of the event
};

/// One thing the battle does for a finger's gesture, a held button or a wedge of a ring.
struct Step {
    /// What it is.
    enum class Kind : uint8_t {
        move,    ///< the pointer moves to the point
        press,   ///< the main button goes down there
        release, ///< the main button comes up there
        command, ///< an installed command
        pan,     ///< the map moves with the fingers, by dx and dy
        zoom,    ///< the map grows by the factor about the point
    };
    Kind kind{Kind::move};
    int x{};               ///< the point's column
    int y{};               ///< the point's row
    const char* command{}; ///< the command's text
    bool double_click{};   ///< the press is a double tap's second
    bool right{};          ///< the press and the release are the second button's
    float dx{};            ///< the frame's pixels the fingers moved across
    float dy{};            ///< the frame's pixels they moved down
    float factor{1.0F};    ///< how much the fingers spread, above 0
};

/// The most steps one event gives.
inline constexpr std::size_t max_steps = 8;

/// The overlay's answer for one event.
struct Decision {
    Effect effect{Effect::none};
    const char* command{};               ///< installed command text when effect is key
    bool shift{};                        ///< QUEUE, ADD or x5 is held or latched
    bool control{};                      ///< FORCE is held
    bool right{};                        ///< the click is the secondary button
    bool down{true};                     ///< the click went down, rather than up
    std::array<Step, max_steps> steps{}; ///< the first step_count are used, in order
    uint8_t step_count{};
    bool queue{}; ///< the steps' order is queued, by the ring's QUEUE hub
    bool five{};  ///< the steps press a build button for five, by QUEUE or x5
    bool sound{}; ///< a button was pressed that has no sound of its own
};

/// One painted rectangle. Tone 0 is a control, 1 the aimed wedge, 2 the chrome.
struct Mark {
    int32_t x{};
    int32_t y{};
    int32_t w{};
    int32_t h{};
    uint8_t tone{};
};

/// Where a finger landed, which its moves and its lift follow.
enum class Landed : uint8_t {
    nowhere, ///< the finger is not down
    control, ///< on a button, or outside an open ring or sheet
    panel,   ///< on the match's own panels: it presses as a mouse does
    field,   ///< on the battlefield: it makes gestures
};

/// One finger that is down, or the mouse's main button.
struct Hold {
    Landed on{Landed::nowhere};
    uint64_t finger{};                        ///< which finger
    oa::ui::touch_hud::ControlRect control{}; ///< the button it landed on
    uint64_t landed_ms{};                     ///< when it landed there
    bool slid{}; ///< it left the button, or closed what was open, so its lift presses nothing
    bool held{}; ///< it was held for the delay, which showed the help or stored a group
};

/// The most fingers followed at once.
inline constexpr std::size_t max_fingers = 4;

/// The overlay for one battle. The shared HUD keeps the latches, the open rings and the sheet.
struct Overlay {
    oa::ui::touch_hud::HudState hud{};
    oa::ui::touch_hud::Viewport viewport{};
    oa::ui::touch_hud::Frame frame{};
    oa::ui::touch_gestures::Recogniser gestures{};
    const char* screen{};
    int scale_milli{1};
    bool active{};
    bool grips_seen{};
    bool groups_held{};
    bool game_held{}; ///< View is held on a pad with grips: the shared map's game layer
    bool force_held{};
    bool pad_open{}; ///< a gamepad button has been used; grip keys count only then
    oa::ui::touch_hud::RadialAvailability orders{}; ///< which order wedges the selection can use
    int order_button{-1};
    int build_button{-1};
    int layer_button{-1};                          ///< the button that holds a layer, or -1
    oa::ui::pad_controls::HoldTimer layer_press{}; ///< tells that button's tap from its hold
    int group_button{-1};                          ///< the button that is a group's, or -1
    uint8_t group_number{};                        ///< that group, 1..9
    oa::ui::pad_controls::HoldTimer group_press{}; ///< a tap selects the group, a hold stores it
    uint8_t group_aim{};  ///< the group ring's wedge under the pointer, 0 for none
    BuildMenu build{};    ///< the build buttons the ring gives
    uint8_t build_page{}; ///< which six of them it shows, from 0
    uint64_t clock_ms{};  ///< View::now_ms of the last refresh
    uint32_t hold_ms{};   ///< View::hold_ms
    bool on_panel{};      ///< View::on_panel
    bool placing{};       ///< View::placing
    std::array<Hold, max_fingers> fingers{}; ///< the fingers that are down
    Hold mouse{};                            ///< the mouse's main button, on a button
    bool dragging{};                       ///< a finger's drag holds the battle's main button down
    bool scrolling{};                      ///< a finger's drag moves the map
    oa::ui::touch_gestures::Coast coast{}; ///< the map's motion after two fingers let it go
    uint64_t ticked_ms{};                  ///< the clock at the last tick
    /// The last pointer was a finger, so the battle's is not drawn but under one on the field.
    bool finger_last{};
    /// The open ring came from a held finger, so a wedge gives its order at the held point. Any
    /// other ring's wedge only arms it.
    bool ring_at_point{};
    /// A gesture that asks for a haptic: 0 none, 1 a hold began, 2 a selection box began.
    /// The battle plays it and clears it. The overlay does not play it itself.
    uint8_t haptic_pulse{};
};

/// Lays the overlay out again. Keeps latches and any ring or sheet already open.
///
/// @param[in,out] overlay the battle's overlay
/// @param view the frame, the window's class, the time and which inputs have been used
void refresh(Overlay& overlay, const View& view) noexcept;

/// The installed command for a control, or null when it is a latch, opens something of the
/// overlay's own (SPEED, CHAT, MORE) or is left out.
///
/// @param control the shared control
/// @param index the control's index (a group, which STORE takes too, a phone order, a radial
///     item)
/// @return the command text, or null
[[nodiscard]] const char* command_for(oa::ui::touch_hud::Control control, uint8_t index) noexcept;

/// Records which order wedges the current selection can use. A wedge left false is grey and
/// gives no command.
///
/// @param[in,out] overlay the battle's overlay
/// @param orders the selection's orders
void set_orders(Overlay& overlay, const oa::ui::touch_hud::RadialAvailability& orders) noexcept;

/// Records the player's groups, which the chips and the group ring show.
///
/// @param[in,out] overlay the battle's overlay
/// @param groups the player's units, counted
void set_groups(Overlay& overlay, const oa::ui::touch_hud::GroupTally& groups) noexcept;

/// Records the selected builder's buttons. An open build ring shows them at once, and closes
/// when there are none.
///
/// @param[in,out] overlay the battle's overlay
/// @param menu the buttons, as the match shows them
void set_build(Overlay& overlay, const BuildMenu& menu) noexcept;

/// Does what comes due with no event: the help of a held button, a held group's chip, and the
/// map's motion after two fingers let it go. Call it once a frame, after refresh.
///
/// @param[in,out] overlay the battle's overlay
/// @return the steps for the battle, or no effect
[[nodiscard]] Decision tick(Overlay& overlay) noexcept;

/// Tells whether the battle's pointer is left out: a finger was used last, and none rests on
/// the battlefield, as in Total Annihilation.
///
/// @param overlay the battle's overlay
/// @return true where no pointer is drawn
[[nodiscard]] bool hides_pointer(const Overlay& overlay) noexcept;

/// A finger. `phase` is 0 for a move, 1 for a press and 2 for a release.
///
/// A button is pressed by a finger that lifts on it. On the match's own panels a finger is the
/// battle's, as a mouse is. On the battlefield it makes gestures, as in Total Annihilation: a tap
/// clicks, a drag draws the selection box or moves the map (View::drag_scrolls), and a finger
/// held for the delay opens the order ring when it lifts, so the selection stays. Two fingers
/// move and zoom the map, and a tap of both is CLEAR. While a building waits for its site a hold
/// sets it down, and a drag moves its outline.
///
/// @param[in,out] overlay the battle's overlay
/// @param phase 0 move, 1 down, 2 up
/// @param finger which finger
/// @param x the column, in the frame's pixels
/// @param y the row, in the frame's pixels
/// @return what the battle should do
[[nodiscard]] Decision
on_finger(Overlay& overlay, int phase, uint64_t finger, int x, int y) noexcept;

/// Forgets every finger that is down, for a battle that no longer sees them lift: its menu
/// opened over them.
///
/// @param[in,out] overlay the battle's overlay
void drop_fingers(Overlay& overlay) noexcept;

/// A pointer that is not a finger. Moves aim an open ring, and the group ring while its layer is
/// held. The main button presses the overlay's
/// buttons as a finger does, and the second one closes an open ring or sheet.
///
/// @param[in,out] overlay the battle's overlay
/// @param phase 0 move, 1 down, 2 up
/// @param x the column
/// @param y the row
/// @param secondary the button is the second one
/// @return what the battle should do
[[nodiscard]] Decision
on_pointer(Overlay& overlay, int phase, int x, int y, bool secondary = false) noexcept;

/// Says what a gamepad button means to a screen over the battle, which is offered it before
/// on_pad. Call it once for each press and release, in order.
///
/// A press means what the shared map gives the button in the layer that is held. View's release
/// means its tap, unless another button was pressed meanwhile or it was held for the delay.
///
/// @param[in,out] overlay the battle's overlay
/// @param sdl_button the SDL gamepad button
/// @param down true when the button went down
/// @param now_ms the time, in milliseconds
/// @param hold_ms the hold delay, in milliseconds
/// @return the shared action, or none
[[nodiscard]] oa::ui::pad_controls::Action
pad_action(Overlay& overlay, int sdl_button, bool down, uint64_t now_ms, uint32_t hold_ms) noexcept;

/// What a gamepad button does in photo mode. The photo layer is not held: the button is read
/// from that layer of the shared map.
///
/// @param overlay the battle's overlay, for the map it is using
/// @param sdl_button the SDL gamepad button
/// @return the shared action, or none
[[nodiscard]] oa::ui::pad_controls::Action
photo_pad_action(const Overlay& overlay, int sdl_button) noexcept;

/// A gamepad button, by its SDL number. B closes a ring or a sheet a finger or the mouse opened;
/// else B and Start are left to the battle.
///
/// @param[in,out] overlay the battle's overlay
/// @param sdl_button the SDL gamepad button
/// @param down true when the button went down
/// @param x the pointer column
/// @param y the pointer row
/// @return what the battle should do
[[nodiscard]] Decision on_pad(Overlay& overlay, int sdl_button, bool down, int x, int y) noexcept;

/// A key. Grip keys are the shared latches, and Escape closes a ring or a sheet a finger or the
/// mouse opened; any other key is the battle's.
///
/// @param[in,out] overlay the battle's overlay
/// @param keycode the key
/// @param down true on a press
/// @return what the battle should do
[[nodiscard]] Decision on_key(Overlay& overlay, int32_t keycode, bool down) noexcept;

/// Opens the order ring at a point. The same ring a touch order button opens.
///
/// @param[in,out] overlay the battle's overlay
/// @param x the pointer column
/// @param y the pointer row
/// @param at_point true when a wedge gives its order at this point
void open_order(Overlay& overlay, int x, int y, bool at_point) noexcept;

/// Gives the order the ring is aimed at, and closes the ring.
///
/// A grey wedge stays open and gives no command.
///
/// @param[in,out] overlay the battle's overlay
/// @return the order, or a consumed event when the ring had nothing to give
[[nodiscard]] Decision give_order(Overlay& overlay) noexcept;

/// Fills `out` with the rectangles to paint. None when the overlay is off.
///
/// @param overlay the battle's overlay
/// @param out the marks
/// @param cap how many `out` can hold
/// @return how many marks were written
[[nodiscard]] int marks(const Overlay& overlay, Mark* out, int cap) noexcept;

/// Paints the controls with the shared painter into a 5-5-5 frame, and into the
/// snapshot picture when that picture is the same size. The build ring's portraits are copied
/// from the frame, where the match drew them. A pinch does not change the scale.
///
/// @param overlay the battle's overlay
/// @param pixels the frame samples, bit 15 clear
/// @param width the frame width
/// @param height the frame height
/// @param stride samples from one row to the next
/// @param picture the snapshot, or null
/// @param picture_count samples in the snapshot; ignored unless it is width times height
void paint_frame(
    const Overlay& overlay,
    uint16_t* pixels,
    int width,
    int height,
    int stride,
    uint32_t* picture,
    int picture_count
) noexcept;

} // namespace oa::kingdoms::ui::touch
