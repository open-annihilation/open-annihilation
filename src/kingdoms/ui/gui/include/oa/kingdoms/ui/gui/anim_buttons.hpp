// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Animated buttons, the group box, the message box, the progress child, and the help clock.
#pragma once

#include "oa/kingdoms/ui/gui/anim_controls.hpp"
#include "oa/kingdoms/ui/gui/desktop_services.hpp"
#include "oa/kingdoms/ui/gui/room_lists.hpp"
#include "oa/kingdoms/ui/gui/toolkit_store.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::gui {

/// Names in this part of the screen widgets that have no body yet.
[[nodiscard]] std::span<const std::string_view> not_implemented_anim_buttons() noexcept;

struct WindowNotify;
struct ToolkitHooks;

#pragma pack(push, 1)

/// Holds one embedded movie without the standalone player's result word.
struct MovieSlot {
    oa_ref32 handle{};
    uint8_t rest[0x14]{};
};

OA_ASSERT_SIZE(MovieSlot, 0x18);
OA_ASSERT_OFFSET(MovieSlot, handle, 0);

/// Holds one movie per state, the pointer mark and an optional hit rectangle.
struct BinkAnimButton {
    KingdomsWindow window{};
    MovieSlot movies[8]{};
    uint8_t hot{};
    int32_t shown_state{};
    int32_t hit_left{};
    int32_t hit_top{};
    int32_t hit_width{};
    int32_t hit_height{};
};

OA_ASSERT_SIZE(BinkAnimButton, 0x14e);
OA_ASSERT_OFFSET(BinkAnimButton, window, 0);
OA_ASSERT_OFFSET(BinkAnimButton, movies, 0x79);
OA_ASSERT_OFFSET(BinkAnimButton, hot, 0x139);
OA_ASSERT_OFFSET(BinkAnimButton, shown_state, 0x13a);
OA_ASSERT_OFFSET(BinkAnimButton, hit_left, 0x13e);
OA_ASSERT_OFFSET(BinkAnimButton, hit_top, 0x142);
OA_ASSERT_OFFSET(BinkAnimButton, hit_width, 0x146);
OA_ASSERT_OFFSET(BinkAnimButton, hit_height, 0x14a);

/// Holds the two shared texts of a panel.
struct PanelText {
    KingdomsWindow window{};
    KingdomsStringObject lower{};
    KingdomsStringObject upper{};
};

OA_ASSERT_SIZE(PanelText, 0x99);
OA_ASSERT_OFFSET(PanelText, window, 0);
OA_ASSERT_OFFSET(PanelText, lower, 0x79);
OA_ASSERT_OFFSET(PanelText, upper, 0x89);

/// Saved and live open-panel totals, and the word the open test reads.
struct OpenPanelCount {
    int32_t snapshot{};
    int32_t current{};
    int32_t presence{};
};

OA_ASSERT_SIZE(OpenPanelCount, 12);
OA_ASSERT_OFFSET(OpenPanelCount, snapshot, 0);
OA_ASSERT_OFFSET(OpenPanelCount, current, 4);
OA_ASSERT_OFFSET(OpenPanelCount, presence, 8);

/// Ticks left before the help line is read again, and the value those ticks reload from.
struct HelpHoverClock {
    int32_t remaining{};
    int32_t reload{};
};

OA_ASSERT_SIZE(HelpHoverClock, 8);
OA_ASSERT_OFFSET(HelpHoverClock, remaining, 0);
OA_ASSERT_OFFSET(HelpHoverClock, reload, 4);

#pragma pack(pop)

/// Supplies the screen's records, desktop and resource operations.
/// Each operation is required when reached. A missing one ends the program with its name.
struct WidgetHooks {
    void* context{};
    ToolkitStore store{};
    const ToolkitHooks* toolkit{};
    oa_ref32 desktop{};
    RoomListHooks transfer{};
    DesktopServiceHooks services{};
    KingdomsSoundHandler* sounds{};
    ImageInfoHooks images{};
    const KingdomsUi* ui{};
    oa_ref32 base_button_method{};
    oa_ref32 base_radio_method{};
    oa_ref32 anim_method{};
    oa_ref32 bink_method{};
    oa_ref32 progress_method{};
    oa_ref32 help_method{};
    oa_ref32 radio_method{};

    /// Tests a point in pixels on the given window and returns a boolean in the low byte.
    int32_t (*contains)(void* context, const KingdomsWindow& window, int32_t x, int32_t y){};
    /// Sends the notice to the parent and returns its full response.
    int32_t (*notify)(void* context, KingdomsWindow& parent, WindowNotify& notice){};
    /// Replaces the caption on the given window in the supplied style.
    void (*set_caption)(void* context, KingdomsWindow& window, const char* text, int32_t style){};
    /// Tests the window class and returns a boolean in the low byte.
    int32_t (*is_class)(void* context, const KingdomsWindow& window, const char* name){};
    /// Returns the window under the pointer or null.
    KingdomsWindow* (*hover)(void* context){};
    /// Releases a text or object token.
    void (*release_memory)(void* context, uintptr_t token){};
    /// Resolves text with a share count immediately before the first character.
    char* (*text_chars)(void* context, oa_ref32 text){};
    /// Tears down the button base after releasing the animation.
    void (*finish_button)(void* context, KingdomsWindow& window){};
    /// Initializes a single embedded movie and its sound system.
    void (*open_movie)(void* context, MovieSlot& slot){};
    /// Closes one embedded movie.
    void (*close_movie)(void* context, MovieSlot& slot){};
    /// Seeks to a one-based frame.
    void (*seek_movie)(void* context, MovieSlot& slot, int32_t frame){};
    /// Returns the movie frame count.
    int32_t (*movie_span)(void* context, const MovieSlot& slot){};
    /// Returns the current frame number.
    int32_t (*movie_place)(void* context, const MovieSlot& slot){};
    /// Notifies the parent and sibling radios of the selection.
    void (*notify_radios)(void* context, KingdomsWindow& window){};
    /// Supplies storage for one progress control, or null on allocation failure. Required.
    KingdomsProgress* (*make_progress)(void* context, uint32_t bytes){};
    /// Initializes the progress control in the supplied storage. Required for live storage.
    KingdomsProgress* (*create_progress)(void* context, KingdomsProgress& storage){};
    /// Names and attaches the child at the given pixel bounds, initially hidden. Required.
    void (*place_child)(
        void* context,
        KingdomsProgress* child,
        const char* name,
        int32_t left,
        int32_t top,
        int32_t width,
        int32_t height,
        KingdomsWindow* parent,
        int32_t zero
    ){};
    /// Replaces the child brush with the given red, green, blue and alpha channels. Required.
    void (*set_colour)(
        void* context,
        KingdomsProgress* child,
        int32_t red,
        int32_t green,
        int32_t blue,
        int32_t alpha
    ){};
    /// Tears down the static label.
    void (*finish_static)(void* context, KingdomsWindow& window){};
    /// Tears down the panel after both strings are empty.
    void (*finish_panel)(void* context, KingdomsWindow& window){};
    /// Returns the active game mode.
    int32_t (*game_mode)(void* context){};
    /// Copies the help line and supplies the style and the token to release.
    const char* (*copy_help)(void* context, int32_t help_id, uint32_t* scratch, uintptr_t* token){};
    /// Acquires the interface owner.
    void (*interface_open)(void* context){};
    /// Locks the resource tables.
    void (*interface_read)(void* context){};
    /// Unlocks the resource tables.
    void (*interface_close)(void* context){};
    /// Looks up the named cursor and sets it on this window.
    void (*set_cursor)(
        void* context, KingdomsWindow& window, const char* group, const char* name
    ){};
    /// Reads one child reference from the vector.
    uint32_t (*load_dword)(void* context, oa_ref32 address){};
    /// Resolves a window reference, returning null for zero.
    KingdomsWindow* (*window_at)(void* context, oa_ref32 address){};
    /// Returns the signed reference of a window.
    int32_t (*object_address)(void* context, const KingdomsWindow& window){};
    /// Returns the sender reference for a notice.
    oa_ref32 (*identity)(void* context, const KingdomsWindow& window){};
    /// Links the button under its new parent.
    void (*reparent)(void* context, KingdomsWindow& window, oa_ref32 parent){};
    /// Binds consecutive frames from a named file and sequence.
    void (*bind_images)(
        void*, KingdomsWindow&, oa_ref32 file, oa_ref32 sequence, uint32_t index, uint32_t options
    ){};
    /// Removes the source from its parent and the desktop.
    void (*detach)(void* context, KingdomsWindow& window){};
    /// Destroys the source and releases it when requested.
    void (*destroy_source)(void* context, KingdomsWindow& source, uint32_t flag){};
    /// Passes the answer code to the registered callback.
    void (*message_result)(void* context, oa_ref32 call, int32_t code){};
};

/// Copies the live open-panel total into the saved total.
///
/// @param panels snapshot, live total, and presence word
void gui_snapshot_open_panel_count(OpenPanelCount& panels) noexcept;

/// Reports whether any panel is open, keeping the high 24 bits of the presence word.
///
/// The low byte is 1 when the presence word is not 0, and 0 when it is.
///
/// @param presence panel-open word
/// @return that word with its low byte replaced by 0 or 1.
[[nodiscard]] int32_t gui_panels_are_open(int32_t presence) noexcept;

/// Returns the group box on a hit through a visible chain of parents.
///
/// @param self group box
/// @param x point, in the same units as the control's box
/// @param y point, in the same units as the control's box
/// @param hooks screen and toolkit services
/// @return `self` when both low bytes are set, otherwise null.
[[nodiscard]] KingdomsWindow*
group_box_hit_self(KingdomsWindow& self, int32_t x, int32_t y, WidgetHooks& hooks) noexcept;

/// Posts code 1 to the parent. The low byte of the result is 1.
///
/// With no parent the bits above that byte are 0. Otherwise they are the bits `notify` returned.
///
/// @param self group box
/// @param hooks `identity`, `window_at`, and `notify`
/// @return the kept bits with the low byte set to 1.
[[nodiscard]] int32_t group_box_notify_parent(KingdomsWindow& self, WidgetHooks& hooks) noexcept;

/// Posts code 2 to the parent. The low byte of the result is 1.
///
/// With no parent the bits above that byte are 0. Otherwise they are the bits `notify` returned.
///
/// @param self group box
/// @param hooks `identity`, `window_at`, and `notify`
/// @return the kept bits with the low byte set to 1.
[[nodiscard]] int32_t
group_box_notify_parent_secondary(KingdomsWindow& self, WidgetHooks& hooks) noexcept;

/// Writes this control's identity into the notice and posts that notice to the parent.
///
/// A null notice or a missing parent returns without a post.
///
/// @param self group box
/// @param notice notice whose source word is replaced. Null skips the post
/// @param hooks `identity`, `window_at`, and `notify`
void group_box_relay_command(
    KingdomsWindow& self, WindowNotify* notice, WidgetHooks& hooks
) noexcept;

/// Closes the message box when the notice source is named Ok, Cancel, Yes, or No.
///
/// Ok posts 1, Cancel posts 2, Yes posts 4, and No posts 8, and only when the result call is set.
/// Any of those four names marks the box to close. Any other name leaves the box open.
///
/// @param[in,out] self message box window
/// @param answer the box's answer callback reference, or zero
/// @param notice notice whose source is the named control. Null ends the program and names
/// `message source`.
/// @param hooks screen and toolkit services
/// @quirk The box is marked to close even when the result call is absent.
void message_box_on_notify(
    KingdomsWindow& self, oa_ref32 answer, const WindowNotify* notice, WidgetHooks& hooks
) noexcept;

/// Releases both counted texts, finishes the panel, and releases the panel when `flag` bit 0 is set.
///
/// @param self panel text
/// @param flag low bit requests release of the panel itself
/// @param hooks `text_chars`, `release_memory`, `finish_panel`, and `object_address`
/// @return `self`. The caller still holds the record after a release request.
/// @quirk A share count of 0 or 255 releases the block. Any other count loses one share.
PanelText* panel_release_text(PanelText& self, uint32_t flag, WidgetHooks& hooks) noexcept;

/// Clears the hittable byte, then does the same for every child.
///
/// A null control returns. A malformed child list ends the program.
///
/// @param self control, or null
/// @param hooks `object_address`, `load_dword`, and `window_at` when the control has children
/// @quirk The address whose child vector would sit at address 0 is cleared and then not walked.
void gui_clear_hittable(KingdomsWindow* self, WidgetHooks& hooks) noexcept;

/// Sets the cursor on the control and on every child.
///
/// A null control or a null name returns before any call.
///
/// @param self control, or null
/// @param group cursor group. Null returns
/// @param name cursor name. Null returns
/// @param hooks `set_cursor`, and the child services when the control has children
void gui_set_cursor_on_children(
    KingdomsWindow* self, const char* group, const char* name, WidgetHooks& hooks
) noexcept;

/// Drops the button's pictures and state ids, then finishes the button.
///
/// @param self animated button
/// @param hooks picture store and frame services
void anim_button_destroy(AnimButton& self, WidgetHooks& hooks) noexcept;

/// Replaces one state's frame words and stores `flag` as that state's id.
///
/// The state must be inside both `state_count` and the picture rows, and both names must be set.
/// Otherwise the button is left unchanged. A frame list that does not fit ends the program and
/// names `animation frames`.
///
/// @param self animated button
/// @param index state index
/// @param name animation name
/// @param indexed name with the state index appended
/// @param frame_param value passed with each frame word
/// @param flag word stored for this state
/// @param hooks picture store and frame services
void gui_replace_row_ids(
    AnimButton& self,
    uint32_t index,
    const char* name,
    const char* indexed,
    uint32_t frame_param,
    uint32_t flag,
    WidgetHooks& hooks
) noexcept;

/// Replaces the last extension with a decimal index and fills one row per state.
///
/// The second and third arguments are not read. The id flag is 1 for state 1 and state 6.
/// A name that does not fit the name buffer ends the program and names `state name`.
///
/// @param self animated button
/// @param name animation name
/// @param unused_second not read
/// @param unused_third not read
/// @param frame_param value passed with each frame word
/// @param hooks picture store and frame services
/// @return 0.
[[nodiscard]] int32_t anim_button_set_state_frames(
    AnimButton& self,
    const char* name,
    uint32_t unused_second,
    uint32_t unused_third,
    uint32_t frame_param,
    WidgetHooks& hooks
) noexcept;

/// Finds the state index of `name`, or -1 when the name is absent or the button has no states.
///
/// @param self animated button
/// @param name state name. Null returns -1
/// @return the index, or -1.
/// @quirk A state count past the eight state names ends the program and names `state-name table`.
[[nodiscard]] int32_t
anim_button_state_index_for_name(const AnimButton& self, const char* name) noexcept;

/// Returns the name of one state, or null when the index is outside the button's state count.
///
/// @param self animated button
/// @param index state index
/// @return the name, or null.
[[nodiscard]] const char* anim_button_state_name(const AnimButton& self, int32_t index) noexcept;

/// Tests the animated button class name byte for byte.
///
/// @param name class name or null
/// @return true for AnimButton
[[nodiscard]] bool anim_button_class_name_is(const char* name) noexcept;

/// Captures and starts a press when the state is above one.
///
/// @param[in,out] self animated button
/// @param hooks desktop and sound services
/// @return true even when the button was disabled
[[nodiscard]] bool anim_button_press(AnimButton& self, WidgetHooks& hooks) noexcept;

/// Releases capture and activates a pressed button on a hit.
///
/// @param[in,out] self animated button
/// @param message pointer release, or null to ignore
/// @param hooks desktop, hit test, sound and notification services
/// @return true for a non-null message
[[nodiscard]] bool anim_button_handle_release(
    AnimButton& self, const WindowMessage* message, WidgetHooks& hooks
) noexcept;

/// Marks the button under the pointer. State 2 and every state above 4 select the enter state.
///
/// @param self animated button
/// @param hooks screen and toolkit services
void anim_button_enter_hover(AnimButton& self, WidgetHooks& hooks) noexcept;

/// Clears the pointer mark. State 5 and state 6 select the leave state.
///
/// @param self animated button
/// @param hooks screen and toolkit services
void anim_button_leave_hover(AnimButton& self, WidgetHooks& hooks) noexcept;

/// Builds a movie button from `source`, opens eight movies, and selects state 2.
///
/// @param self movie button
/// @param source control the stream reads. A null source ends the program and names `button source`
/// @param hooks construct, movie, stream, sound, and state services
/// @return `self`.
BinkAnimButton* bink_anim_button_construct(
    BinkAnimButton& self, KingdomsWindow* source, WidgetHooks& hooks
) noexcept;

/// Closes the eight movies from last to first, then finishes the button.
///
/// @param self movie button
/// @param hooks `close_movie` and `finish_button`
void bink_anim_button_destroy(BinkAnimButton& self, WidgetHooks& hooks) noexcept;

/// Tests whether the point lies in the hit box, or in the control box when either hit size is 0.
///
/// The edges are included. A size that overflows the coordinate wraps.
///
/// @param self movie button
/// @param x point
/// @param y point
/// @return 1 when the point is inside, otherwise 0.
[[nodiscard]] int32_t
bink_anim_button_contains_point(const BinkAnimButton& self, int32_t x, int32_t y) noexcept;

/// Plays the press and release and activates the movie button when its state exceeds one.
///
/// @param[in,out] self movie button
/// @param hooks desktop, sound and notification services
/// @return true even for a disabled button
[[nodiscard]] bool bink_anim_button_activate(BinkAnimButton& self, WidgetHooks& hooks) noexcept;

/// Advances the movie that belongs to the current state.
///
/// A hot button that is no longer under the pointer leaves the over state. A movie that has
/// reached its span moves to the next state. State 6 does not change. The shown state is then
/// stored, and that state's movie seeks frame 1 when the shown state changed.
///
/// @param self movie button
/// @param hooks hover, state, movie span, movie place, and seek
/// @quirk A state outside the eight movies ends the program and names `movie slot`.
void bink_anim_button_sync_movie(BinkAnimButton& self, WidgetHooks& hooks) noexcept;

/// Marks the movie hot. State 2 selects the enter state, plays its sound, and seeks frame 1.
///
/// @param self movie button
/// @param hooks screen and toolkit services
void bink_anim_button_show_hot(BinkAnimButton& self, WidgetHooks& hooks) noexcept;

/// Loads an animated label and adds a progress child with the same bounds.
///
/// @param[out] self animated label that owns the child
/// @param[in,out] source control whose caption, frames and bounds are copied before it closes
/// @param[in,out] store picture rows and playback flags for the label
/// @param animation label and resource services
/// @param hooks child storage, construction, placement and colour services
/// @return the newly built label
/// @quirk The child becomes visible and its fill direction flips after placement.
AnimStatic* anim_progress_bar_construct(
    AnimStatic& self,
    KingdomsWindow& source,
    AnimStore store,
    const AnimHooks& animation,
    WidgetHooks& hooks
);

/// Tests the animated progress class name byte for byte.
///
/// @param name class name or null
/// @return true for AnimProgressBar
[[nodiscard]] bool anim_progress_bar_class_name_is(const char* name) noexcept;

/// Stores the help method, drops one from the reload count, and finishes the static control.
///
/// @param self help text
/// @param clock reload count. It can become negative
/// @param hooks `finish_static`
/// @quirk The reload count is not stopped at 0.
void help_text_static_destroy(
    KingdomsWindow& self, HelpHoverClock& clock, WidgetHooks& hooks
) noexcept;

/// Refreshes the help line when the tick count reaches 0.
///
/// Any other count shows the idle caption and leaves the count where the drop put it.
/// A rejected hover leaves the count at 0.
///
/// @param self help text
/// @param clock remaining ticks and the reload value
/// @param idle_caption caption shown while the help line is waiting
/// @param hooks caption, hover, class, name, help copy, and the interface services
/// @quirk A remaining count of 0 becomes -1 and shows the idle caption.
/// @quirk A hover rejected at 0 does not reload the count.
void help_text_static_refresh(
    KingdomsWindow& self, HelpHoverClock& clock, const char* idle_caption, WidgetHooks& hooks
) noexcept;

/// Builds an active radio, binds its images and selects state 2.
///
/// @param self radio button
/// @param source control the stream reads. A null source ends the program and names `button source`
/// @param hooks radio, stream, image and state services
/// @return `self`.
KingdomsWindow* active_radio_button_construct(
    KingdomsWindow& self, KingdomsWindow* source, WidgetHooks& hooks
) noexcept;

/// Plays the disabled sound at zero, ignores one and starts a press otherwise.
///
/// @param[in,out] self radio button
/// @param hooks desktop and sound services
/// @return true for every state
[[nodiscard]] bool active_radio_button_press(KingdomsWindow& self, WidgetHooks& hooks) noexcept;

/// Selects and notifies on a captured hit, then releases capture.
///
/// @param[in,out] self radio button
/// @param message pointer release or null
/// @param hooks desktop, hit test and radio group operations
/// @return true for a non-null message
/// @quirk A disabled radio leaves another control's capture intact.
[[nodiscard]] bool active_radio_button_left_up(
    KingdomsWindow& self, const WindowMessage* message, WidgetHooks& hooks
) noexcept;

} // namespace oa::kingdoms::ui::gui
