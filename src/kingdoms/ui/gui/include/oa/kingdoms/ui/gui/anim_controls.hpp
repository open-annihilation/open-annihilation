// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Animated screen widgets and their window services.
#pragma once

#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/ui/gui/gui_host.hpp"

#include <iosfwd>
#include <span>
#include <string>
#include <string_view>

namespace oa::kingdoms::ui::gui {

#pragma pack(push, 1)

/// Describes a half-open range of entries in a widget's store.
struct AnimRange {
    uint8_t allocator{};
    uint8_t padding[3]{};
    oa_ref32 begin{};
    oa_ref32 end{};
    oa_ref32 capacity{};
};

/// Holds the animation shared by buttons and labels.
struct Animation {
    KingdomsWindow window{};
    int32_t interval{};
    int32_t elapsed{};
    int32_t frame{};
    int32_t last_state{};
    AnimRange sequences{};
    AnimRange flags{};
};

/// Holds the dialog that can fill the desktop behind its children.
struct BackdropDialog {
    KingdomsIWindow panel{};
    uint8_t reserved_after_panel{};
    int32_t brush{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(AnimRange, 16);
OA_ASSERT_OFFSET(AnimRange, allocator, 0);
OA_ASSERT_OFFSET(AnimRange, padding, 1);
OA_ASSERT_OFFSET(AnimRange, begin, 4);
OA_ASSERT_OFFSET(AnimRange, end, 8);
OA_ASSERT_OFFSET(AnimRange, capacity, 12);
OA_ASSERT_SIZE(Animation, 0xa9);
OA_ASSERT_OFFSET(Animation, window, 0);
OA_ASSERT_OFFSET(Animation, interval, 0x79);
OA_ASSERT_OFFSET(Animation, elapsed, 0x7d);
OA_ASSERT_OFFSET(Animation, frame, 0x81);
OA_ASSERT_OFFSET(Animation, last_state, 0x85);
OA_ASSERT_OFFSET(Animation, sequences, 0x89);
OA_ASSERT_OFFSET(Animation, flags, 0x99);
OA_ASSERT_SIZE(BackdropDialog, 0x9f);
OA_ASSERT_OFFSET(BackdropDialog, panel, 0);
OA_ASSERT_OFFSET(BackdropDialog, reserved_after_panel, 0x9a);
OA_ASSERT_OFFSET(BackdropDialog, brush, 0x9b);

/// Pairs a nonzero reference with the storage starting there.
template <class T>
struct AnimBuffer {
    oa_ref32 base{};
    std::span<T> entries{};
};

/// Supplies one sequence and flag word per window state. Each picture buffer
/// holds at least one handle and enough for the longest sequence in that state.
struct AnimStore {
    AnimBuffer<AnimRange> sequences{};
    AnimBuffer<uint32_t> flags{};
    std::span<AnimBuffer<int32_t>> pictures{};
};

/// Identifies a picture in a named sequence.
struct PictureInfo {
    std::string file;
    std::string sequence;
    int32_t index{};
    int32_t options{};
};

struct AnimButton;

/// Supplies the widget host. A missing operation ends the program when called.
struct AnimHooks {
    void* context{};
    oa_ref32 button_calls{};
    oa_ref32 static_calls{};
    /// Initializes a regular button, including its three states.
    void (*button_init)(void*, KingdomsWindow&){};
    /// Initializes a non-interactive label.
    void (*static_init)(void*, KingdomsWindow&){};
    /// Releases the base window and its resources.
    void (*release_window)(void*, KingdomsWindow&){};
    /// Returns the source widget's type number.
    int32_t (*widget_type)(void*, KingdomsWindow&){};
    /// Writes the fields after the type number.
    void (*write_fields)(void*, KingdomsWindow&, std::ostream&){};
    /// Reads a regular button starting with its version.
    void (*load_button)(void*, KingdomsWindow&, std::istream&){};
    /// Replaces the frame, text and sound lists and writes the new state count.
    void (*resize_states)(void*, KingdomsWindow&, int32_t){};
    /// Selects an existing state.
    void (*set_state)(void*, KingdomsWindow&, int32_t){};
    /// Sets the width in pixels and sends the size notification.
    void (*set_width)(void*, KingdomsWindow&, int32_t){};
    /// Sets the height in pixels and sends the size notification.
    void (*set_height)(void*, KingdomsWindow&, int32_t){};
    /// Reports visibility through all ancestors.
    bool (*shown)(void*, const KingdomsWindow&){};
    /// Gives the window the desktop focus.
    void (*focus)(void*, KingdomsWindow&){};
    /// Copies the name at the supplied reference.
    void (*set_name)(void*, KingdomsWindow&, oa_ref32){};
    /// Attaches the window to the specified parent.
    void (*set_parent)(void*, KingdomsWindow&, oa_ref32){};
    /// Resolves the frame, text or sound handles of a window.
    std::span<const int32_t> (*handles)(void*, oa_ref32){};
    /// Locks the resource tables and returns their owner.
    const KingdomsUi& (*acquire)(void*){};
    /// Leaves the resource lock.
    void (*unlock)(void*){};
    /// Supplies the image handler under the resource lock.
    ImageInfoHooks images{};
    /// Takes ownership of a copied image name and returns its text.
    std::string (*take_name)(void*, oa_ref32){};
    /// Copies the caption under the lock, discarding its style.
    std::string (*label)(void*, const KingdomsUi&, int32_t){};
    /// Builds the button's named sequences.
    void (*button_frames)(void*, AnimButton&, AnimStore, const PictureInfo&){};
    /// Replaces a state's text with a caption and style.
    void (*state_text)(void*, KingdomsWindow&, int32_t, const char*, int32_t){};
    /// Replaces a state's sound handle.
    void (*state_sound)(void*, KingdomsWindow&, int32_t, int32_t){};
    /// Adds a reference to the supplied sound.
    void (*retain_sound)(void*, int32_t){};
    /// Draws the children in window order.
    void (*children)(void*, KingdomsWindow&){};
    /// Finishes a plain window draw and returns its success flag.
    bool (*plain_draw)(void*, KingdomsWindow&){};
    /// Paints a window's background and children and returns its handled byte.
    uint8_t (*background)(void*, KingdomsWindow&){};
    /// Creates the chat row from the current stream position.
    KingdomsWindow& (*read_row)(void*, std::istream&){};
    /// Finds a named child of the requested class, or returns null.
    KingdomsWindow* (*find)(void*, KingdomsWindow&, const char*, const char*){};
    /// Sets a label's caption and style.
    void (*caption)(void*, KingdomsWindow&, const char*, int32_t){};
    /// Inserts a row and updates the item count.
    void (*insert)(void*, KingdomsListBox&, KingdomsWindow&){};
    /// Sends a sequence completion notice to the label's parent.
    void (*notify_parent)(void*, KingdomsWindow&, int32_t){};
    /// Reads a picture's frame delay from the image handler.
    uint32_t (*frame_delay)(void*, oa_ref32, int32_t){};
    /// Selects a row, clamping to the last item.
    void (*select)(void*, KingdomsListBox&, int32_t){};
};

#pragma pack(push, 1)

struct AnimButton {
    Animation animation{};
    uint8_t pressed{};

    /// Builds a button with eight single-frame states.
    ///
    /// @param[in,out] store storage for the eight states
    /// @param hooks window services
    /// @return this button
    AnimButton& construct(AnimStore store, const AnimHooks& hooks);

    /// Builds an animated button from a regular button's saved fields and resources.
    ///
    /// @param[in,out] source button to mark for cleanup with its parent
    /// @param[in,out] store storage for the eight states
    /// @param hooks window and resource services
    /// @return this button
    AnimButton& construct(KingdomsWindow& source, AnimStore store, const AnimHooks& hooks);

    /// Paints the current frame and caption with the pressed-state inset.
    ///
    /// @param[in,out] store sequences and state flags
    /// @param hooks drawing services
    /// @return true for a missing state, otherwise the plain draw result
    bool draw(AnimStore store, const AnimHooks& hooks);
};

struct AnimStatic {
    Animation animation{};

    /// Builds a label with two single-frame states.
    ///
    /// @param[in,out] store storage for the label's states
    /// @param hooks window services
    /// @return this label
    AnimStatic& construct(AnimStore store, const AnimHooks& hooks);

    /// Releases every frame in state order, then the window.
    ///
    /// @param[in,out] store lists to clear
    /// @param hooks window services
    void destroy(AnimStore store, const AnimHooks& hooks);

    /// Advances the timer and changes frames when the current delay expires.
    ///
    /// @param[in,out] store sequences and playback flags
    /// @param hooks parent notifications and locked picture access
    void pulse(AnimStore store, const AnimHooks& hooks);

    /// Advances one frame, notifying the parent at the end of the sequence.
    ///
    /// @param[in,out] store sequences and playback flags
    /// @param hooks parent notifications and locked picture access
    void gui_advance_button_notify(AnimStore store, const AnimHooks& hooks);

    /// Sets a positive frame interval or reads the current one.
    ///
    /// @param ticks requested interval in ticks
    /// @return the previous interval
    int32_t set_interval(int32_t ticks);

    /// Replaces a state's pictures and playback flags.
    ///
    /// @param state zero-based state number
    /// @param file picture file name, null leaves the state alone
    /// @param sequence sequence name, null leaves the state alone
    /// @param options picture options
    /// @param flags playback flags
    /// @param[in,out] store picture and flag lists
    void set_state_frames(
        int32_t state,
        const char* file,
        const char* sequence,
        int32_t options,
        uint32_t flags,
        AnimStore store
    );

    /// Assigns sequences named for the file stem and decimal state number.
    ///
    /// @param picture source picture whose file and options determine the sequences
    /// @param[in,out] store picture and flag lists
    /// @return zero
    int32_t set_frames(const PictureInfo& picture, AnimStore store);

    /// Tests the exact class name of an animated label.
    ///
    /// @param name candidate class name, possibly null
    /// @return true for AnimStatic
    static bool class_name_is(const char* name);

    /// Paints the frame, caption, focus and children of a visible label.
    ///
    /// @param[in,out] store sequences and state flags
    /// @param hooks drawing services
    /// @return true for a missing state, otherwise the plain draw result
    bool draw(AnimStore store, const AnimHooks& hooks);
};

#pragma pack(pop)

OA_ASSERT_SIZE(AnimButton, 0xaa);
OA_ASSERT_OFFSET(AnimButton, animation, 0);
OA_ASSERT_OFFSET(AnimButton, pressed, 0xa9);
OA_ASSERT_SIZE(AnimStatic, 0xa9);
OA_ASSERT_OFFSET(AnimStatic, animation, 0);

/// Applies the same caption to the seven animated button states.
///
/// @param[in,out] button button whose base caption stays unchanged
/// @param text caption or null to clear
/// @param style text style bits
/// @param hooks window services
void gui_init_control_slots(
    AnimButton& button, const char* text, int32_t style, const AnimHooks& hooks
);

/// Converts a window to an animated label, keeping its parent and state count.
///
/// @param[out] label destination label
/// @param[in,out] source window to mark for cleanup with its parent
/// @param[in,out] store storage for the new states
/// @param hooks window and resource services
/// @return the destination label
AnimStatic& gui_load_progress_widget(
    AnimStatic& label, KingdomsWindow& source, AnimStore store, const AnimHooks& hooks
);

/// Paints the desktop behind the last visible filled dialog.
///
/// @param[in,out] dialog dialog being drawn
/// @param[in,out] remaining filled dialogs left to draw
/// @param hooks window services
/// @return the handled byte from the window's background drawing
[[nodiscard]] uint8_t
draw_dialog_backdrop(BackdropDialog& dialog, uint32_t& remaining, const AnimHooks& hooks);

/// Fits an in-game desktop window to the display.
///
/// @param[in,out] window window to resize
/// @param hooks window services
/// @return true
bool fit_game_desktop(KingdomsWindow& window, const AnimHooks& hooks);

/// Fills a chat row and selects it in the chat list.
///
/// @param[in,out] panel window containing the chat list
/// @param[in,out] rows row template stream
/// @param author player name, null for an empty label
/// @param message text to show, null skips insertion
/// @param width width of the player column in pixels
/// @param hooks widget services
void gui_bind_user_chat(
    KingdomsWindow& panel,
    std::istream& rows,
    const char* author,
    const char* message,
    int32_t width,
    const AnimHooks& hooks
);

/// Names in this part of the screen widgets that have no body yet.
[[nodiscard]] std::span<const std::string_view> not_implemented_anim_controls() noexcept;

} // namespace oa::kingdoms::ui::gui
