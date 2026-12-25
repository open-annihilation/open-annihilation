// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Parts every installed panel shares: finding and captioning its controls,
// keeping nested ones in one list, menus, typing in an entry, choosing a
// radio button, the control under a point, and the slider and the list box,
// run by the toolkit's own records.
#pragma once

#include "oa/formats/gui.hpp"
#include "oa/kingdoms/ui/gui/anim_controls.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::ui::gui::panel {

/// Finds a control by name among a panel's own children.
///
/// @param root the panel
/// @param name the control's name in the screen file
/// @return the control, or null when the panel has none of that name
[[nodiscard]] formats::gui::Widget* find(formats::gui::Widget& root, std::string_view name);

/// Searches the panel itself, then its descendants in depth-first order.
///
/// @param root the panel
/// @param name the control's name in the screen file
/// @return the control, or null when the panel has none of that name
[[nodiscard]] formats::gui::Widget* find_deep(formats::gui::Widget& root, std::string_view name);

/// Returns the text in a panel's entry.
///
/// @param root the panel
/// @param name the entry's name in the screen file
/// @return its text; empty when the panel has no such entry
[[nodiscard]] std::string typed(formats::gui::Widget& root, std::string_view name);

/// Takes a control of a panel out of sight: no pictures, no words, no width,
/// and its first face.
///
/// @param[in,out] root the panel
/// @param name the control's name in the screen file; nothing happens when the panel has none
void hide(formats::gui::Widget& root, std::string_view name);

/// Gives a control a face: disabled, pressed or raised, or clear or ticked.
///
/// @param[in,out] root the panel
/// @param name the control's name in the screen file; nothing happens when the panel has none
/// @param face the face's place among the control's pictures
/// @return true when the control had another one
bool set_face(formats::gui::Widget& root, std::string_view name, int32_t face);

/// Writes a caption in the control's current state.
///
/// @param[in,out] w the control
/// @param text the caption
/// @param alignment its place in the control, or nothing to keep the file's
void caption(formats::gui::Widget& w, std::string_view text, std::optional<int32_t> alignment = {});

/// Updates the current face only if it already has a caption.
///
/// @param[in,out] w the control
/// @param text the caption
/// @param alignment its place in the control, or nothing to keep the file's
void caption_existing(
    formats::gui::Widget& w, std::string_view text, std::optional<int32_t> alignment = {}
);

/// Writes a caption in a named control's current state when it differs from
/// the one there.
///
/// @param[in,out] root the panel
/// @param name the control's name in the screen file
/// @param text the caption
/// @return true when the caption changed; false when it was already there,
///     the panel has no such control or its state holds no caption
bool recaption(formats::gui::Widget& root, std::string_view name, std::string_view text);

/// Gives every caption of a panel just read, and of the controls inside it,
/// the words a player reads.
///
/// A screen file names a caption by its text id. Each caption keeps its place
/// in its control, and one the lookup does not know stays as it is. Help texts
/// are left as they are: they are looked up when they are shown.
///
/// @param[in,out] root the panel
/// @param wording gives the words for a text id, or the id itself
void word_captions(
    formats::gui::Widget& root, const std::function<const char*(const char*)>& wording
);

/// Tells whether a control or a panel stands at a point.
///
/// @param item the control
/// @param x the point's column, measured as the control is
/// @param y the point's row
/// @return whether the point is inside its rectangle
[[nodiscard]] bool stands_at(const formats::gui::Widget& item, int32_t x, int32_t y);

/// The help text of the last control under a point.
///
/// @param controls a panel's own controls
/// @param x the point's column, measured as the controls are
/// @param y the point's row
/// @return its text id; empty when no enabled control with a help text is there
[[nodiscard]] std::string_view
help_at(std::span<const formats::gui::Widget> controls, int32_t x, int32_t y);

/// Adds a control to a panel with the controls inside it after it.
///
/// Screen coordinates and the depth-first order of the nested controls stay.
///
/// @param[in,out] root the panel
/// @param w the control
void append(formats::gui::Widget& root, formats::gui::Widget w);

/// Puts every nested control of a panel just read beside the panel's own.
///
/// @param[in,out] root the panel
void flatten(formats::gui::Widget& root);

/// Moves a control with everything inside it.
///
/// @param[in,out] w the control
/// @param dx columns to the right
/// @param dy rows down
void offset(formats::gui::Widget& w, int32_t dx, int32_t dy);

/// Makes a panel the menu a press opens: at the pointer but on the screen,
/// its lines words alone, and a shade under them for the line pointed at.
///
/// @param[in,out] root the installed panel, its lines named "1", "2" and so on
/// @param x the pointer's column on the 640 by 480 screen
/// @param y the pointer's row
/// @param captions the lines' words, from the first line down
void fill_menu(
    formats::gui::Widget& root, int32_t x, int32_t y, std::span<const std::string> captions
);

/// Shades the line of a menu under the pointer.
///
/// @param[in,out] root a panel fill_menu made a menu
/// @param name the line's name; empty for no line
void point_at_line(formats::gui::Widget& root, std::string_view name);

/// The caret of the entry typed in last.
struct Caret {
    std::string text{}; ///< the text it stands in
    int32_t at{};       ///< characters before it
};

/// Types a key in an entry, or moves its caret.
///
/// @param[in,out] entry a single-line or a larger edit
/// @param key a character from the space up, or a toolkit key
/// @param limit most characters the entry holds
/// @param[in,out] caret where the key goes; the end of any text not typed here
void type(formats::gui::Widget& entry, int32_t key, std::size_t limit, Caret& caret);

/// Chooses a radio button and raises the others of its group.
///
/// A group is the radio buttons between one group box and the next.
///
/// @param[in,out] root the panel
/// @param place the button's place in the panel
void choose_radio(formats::gui::Widget& root, std::size_t place);

/// Chooses a radio button by its name.
///
/// @param[in,out] root the panel
/// @param name the button's name in the screen file; nothing happens when the panel has none
void choose_radio(formats::gui::Widget& root, std::string_view name);

/// A console's way out, whose picture turns while the player waits for an answer.
class WayOut {
  public:

    /// Notes the picture the button of a newly loaded console rests on.
    ///
    /// @param root the console's panel; nothing is noted when it has no such button
    void opened(formats::gui::Widget& root);

    /// Turns the button, or lays it to rest.
    ///
    /// @param[in,out] root the console's panel
    /// @param waiting whether an answer is awaited
    /// @param clock_ms a running clock, in milliseconds
    /// @return true when the button shows another picture
    bool show(formats::gui::Widget& root, bool waiting, uint32_t clock_ms) const;

  private:

    int32_t rest_{}; ///< the picture while nothing is awaited
};

/// The strip at the top of an online console, whose installed pictures take turns.
///
/// The service no longer has advertisements to show. The strip shows the
/// game's own pictures, as Total Annihilation's does without a list of them.
class AdBanner {
  public:

    /// The installed picture list and its sequence.
    static constexpr std::string_view file = "png banners/BYAdBanners.tsf";
    static constexpr std::string_view sequence = "BYAdBanners";

    /// Shows the picture whose turn it is.
    ///
    /// @quirk The first picture stays for two turns when the strip starts.
    ///
    /// @param[in,out] root the console's panel; nothing happens when it has no strip
    /// @param pictures how many pictures are installed; none leaves the strip as it is
    /// @param clock_ms a running clock, in milliseconds
    /// @return true when the strip shows another picture
    bool show(formats::gui::Widget& root, int32_t pictures, uint32_t clock_ms);

  private:

    std::optional<uint32_t> began_{}; ///< the clock when the strip first showed
};

/// Puts the words of a check box beside its tick, as a caption of their own.
///
/// @param[in,out] root the panel, which gets the caption after its other controls
/// @param tick the check box, whose place and font the words take
/// @param name the caption's name
/// @param words what it says
void label_tick(
    formats::gui::Widget& root,
    const formats::gui::Widget& tick,
    std::string_view name,
    std::string_view words
);

/// Shows a player's logo in the colour cell of a battle room's row.
///
/// @param[in,out] cell the row's PlayerColor control
/// @param side the start of the side's file names, such as "ara"
/// @param colour the player's colour; one not given yet shows the first
void show_logo(formats::gui::Widget& cell, std::string_view side, int32_t colour);

/// Finds the control under a point as the toolkit does: the last one of the
/// panel that is shown and holds it, its far edges included.
///
/// @param root the panel, its controls in one list
/// @param x the point's column on the screen
/// @param y the point's row on the screen
/// @return the control, or null when only the panel or nothing is there
[[nodiscard]] formats::gui::Widget* control_at(formats::gui::Widget& root, int32_t x, int32_t y);

/// Holds the toolkit records of one press, drag or dialog notification.
struct Records {
    /// Bytes that hold a dialog or a slider.
    static constexpr std::size_t usual = 4096;

    std::vector<uint8_t> bytes;
    oa_ref32 used{1};
    DesktopRecords desktop{};

    /// Connects the desktop to this storage.
    ///
    /// @param size number of bytes
    explicit Records(std::size_t size = usual);
    Records(const Records&) = delete;
    Records& operator=(const Records&) = delete;

    /// Returns the bytes a reference names.
    ///
    /// @param p the records
    /// @param slot a reference allocate gave
    /// @return the bytes
    static uint8_t* at(void* p, oa_ref32 slot);

    /// Takes the next free bytes. Ends the program when the records are full.
    ///
    /// @param p the records
    /// @param n number of bytes
    /// @return their reference
    static oa_ref32 allocate(void* p, uint32_t n);

    /// Reads the record at a reference.
    ///
    /// @param slot the record's reference
    /// @return the record
    template <class T>
    [[nodiscard]] T& get(oa_ref32 slot) {
        return *reinterpret_cast<T*>(at(this, slot));
    }

    /// Stores a zero-terminated text.
    ///
    /// @param s the text
    /// @return its reference
    [[nodiscard]] oa_ref32 text(std::string_view s);

    /// Stores a button with a name.
    ///
    /// @param name the control's name
    /// @return its reference
    [[nodiscard]] oa_ref32 button(std::string_view name);
};

/// Paces the pulses of a held bar to the original's thirty a second. A window draws
/// more frames than that, and a bar that counted those would repeat too soon.
class HeldPulses {
  public:

    /// Counts the pulses that have come due.
    /// @param now_ms the frame's time, in milliseconds
    /// @return the pulses since the last frame: two at most, so a list never leaps after a stall
    [[nodiscard]] uint32_t due(uint32_t now_ms);

  private:

    uint64_t pulse_{}; ///< the thirtieth of a second the last frame was in
};

/// One slider and its three children in the installed panel's flattened order.
/// Keep the actual desktop capture, repeat counter and press until release.
struct ScrollBar {
    /// The track, its two buttons and its thumb.
    static constexpr std::size_t parts = 4;
    static constexpr auto rules = toolkit_rules::scroll;
    Records form;
    oa_ref32 desk = Records::allocate(&form, sizeof(KingdomsUiBlock));
    oa_ref32 message = Records::allocate(&form, sizeof(WindowMessage));
    oa_ref32 bar = Records::allocate(&form, sizeof(KingdomsSlider));
    KingdomsSlider& slider = form.get<KingdomsSlider>(bar);
    std::span<formats::gui::Widget> widgets;
    /// Plays a button's own sound. Null is silent.
    void (*sound)(void* context, std::string_view name){};
    void* sound_context{};

    /// Builds the slider's records from its controls.
    ///
    /// @param items the track, then its buttons and thumb
    /// @param size bytes for the records
    explicit ScrollBar(std::span<formats::gui::Widget> items, std::size_t size = Records::usual);
    virtual ~ScrollBar() = default;
    ScrollBar(const ScrollBar&) = delete;
    ScrollBar& operator=(const ScrollBar&) = delete;

    /// Opens the toolkit on this slider's records.
    ///
    /// @return the access its bodies take
    [[nodiscard]] ToolkitAccess access() const;

    /// Resolves the track and its buttons by their order in the panel.
    ///
    /// @param i 0 for the track, then its children
    /// @return the window record
    [[nodiscard]] KingdomsWindow& part(std::size_t i);

    /// Copies the current faces and thumb position back for drawing.
    virtual void display();

    /// Takes what one of the slider's controls reports.
    ///
    /// @param window the control told
    /// @param note the report
    virtual void notify(oa_ref32 window, const WindowNotify& note);

    /// Tells whether the slider moves its list's rows itself.
    [[nodiscard]] virtual bool moves_rows() const { return false; }

    /// Starts the hold on the track or on one of its buttons.
    ///
    /// @param i the part pressed
    /// @param x pointer column
    /// @param y pointer row
    /// @param wrap_arrows whether an arrow past an end continues from the other end
    void press(std::size_t i, int x, int y, bool wrap_arrows = false);

    /// Forwards captured motion even outside the track.
    ///
    /// @param x pointer column
    /// @param y pointer row
    void move(int x, int y);

    /// Advances the repeat delay while the pointer is over the pressed control.
    void pulse();

    /// Returns the button or track to its raised face.
    void release();

    /// Moves the thumb with a toolkit key.
    ///
    /// @param code an arrow key, Page Up or Page Down
    /// @return false for any other key, and for a slider that is out of use
    bool step(int32_t code);

  private:

    bool wrap_arrows_{};
};

/// A list box with its slider and rows in the installed panel's flattened order.
///
/// The list's children are its rows, each made of the same number of cells
/// side by side. A row that is out of view has its cells disabled and above the list.
struct RowList final : ScrollBar {
    /// Rows a list keeps unless told otherwise.
    static constexpr int32_t usual_limit = 500;

    formats::gui::Widget& box;
    std::size_t cells{}; ///< controls in one row
    oa_ref32 owner;
    KingdomsListBox& list;

    /// Builds the records of a list, its slider and its rows. Ends the
    /// program when no slider follows the list.
    ///
    /// @param root the panel
    /// @param place the list's place in the panel
    /// @param more rows that will be added
    /// @param limit most rows the list keeps
    RowList(
        formats::gui::Widget& root,
        std::size_t place,
        std::size_t more = 0,
        int32_t limit = usual_limit
    );

    /// Takes every row out.
    void clear();

    /// Adds a row at the end without moving the view.
    ///
    /// @param row its cells; the first one's height is the row's, and the
    ///        others keep their distance below it
    void insert(std::vector<formats::gui::Widget> row);

    /// Adds a line across the list and shows it, selected.
    ///
    /// @param line the line, which takes its place and size from the list
    /// @param text its words
    void add_line(formats::gui::Widget line, std::string_view text);

    /// Selects a row and brings it into view.
    ///
    /// @param row the row, from 0
    void select(int32_t row);

    /// Shows the rows from one on, or the last page.
    ///
    /// @param row the first row to show
    void show_from(int32_t row);

    /// Finds the row under a point.
    ///
    /// @param x pointer column
    /// @param y pointer row
    /// @return the row, from 0; -1 for none
    [[nodiscard]] int32_t row_at(int32_t x, int32_t y);

    /// Takes a click on a row in view.
    ///
    /// @param row the row, from 0
    void click(int32_t row);

    /// Moves the selection with a toolkit key.
    ///
    /// @param key Home, End, Page Up, Page Down, Up or Down
    void key(int32_t key);

    /// Writes the rows in view and the bar back to the panel.
    void display() override;
    /// Takes a notice of the list or the bar.
    ///
    /// @param window the record the notice is for
    /// @param note the notice
    void notify(oa_ref32 window, const WindowNotify& note) override;

    /// Tells that the bar moves the rows itself.
    [[nodiscard]] bool moves_rows() const override { return true; }

  private:

    /// Returns the list a callback was given.
    ///
    /// @param bar the list's scroll bar
    static RowList& self(void* bar) { return *static_cast<RowList*>(static_cast<ScrollBar*>(bar)); }

    /// Returns a row's record.
    [[nodiscard]] KingdomsWindow& row(int32_t index);
};

/// @param box the list control with its current visible rows
/// @param x pointer column
/// @param y pointer row
/// @param rows rows to scroll, positive towards the end
/// @return the new first row, or no value outside the list
[[nodiscard]] std::optional<int32_t>
wheel_row(const formats::gui::Widget& box, int x, int y, int rows);

/// Scrolls the list under the pointer, leaving standalone sliders alone.
///
/// @param[in,out] panel the current panel
/// @param x pointer column
/// @param y pointer row
/// @param rows rows to scroll, positive towards the end
/// @return true when the pointer was over a list
bool wheel(formats::gui::Widget& panel, int x, int y, int rows);

/// Finds the slider a pressed control belongs to.
///
/// @param root the panel
/// @param hit the control's place in the panel
/// @return the track with its buttons and thumb, or none when the control is no part of one
[[nodiscard]] std::span<formats::gui::Widget>
slider_at(formats::gui::Widget& root, std::size_t hit);

/// Sets a slider's travel and puts its thumb at a position.
///
/// Vertical lists count up from the bottom. The horizontal unit limit counts
/// from the left.
///
/// @param[in,out] root the panel that holds the slider
/// @param maximum rows past the first page; zero or less disables the slider
/// @param position the first row shown
/// @param name the track's name
/// @param enabled whether it may move
void place_slider(
    formats::gui::Widget& root,
    int maximum,
    int position,
    std::string_view name = "slider",
    bool enabled = true
);

/// Measures a text in pixels in the font of a control.
using TextMeasure =
    std::function<int32_t(const formats::gui::Widget& control, const std::string& text)>;

/// Tells how much room a text leaves in a single-line edit.
///
/// @param control the edit, with its width and inset
/// @param text the text, in the control's font
/// @param measure measures the text
/// @return the pixels left between the insets, negative when it is too wide
[[nodiscard]] int32_t
line_room(const formats::gui::Widget& control, const std::string& text, const TextMeasure& measure);

/// Cuts a text at its end until a single-line edit shows all of it with room to spare.
///
/// @param control the edit, with its width and inset
/// @param text the text, in the control's font
/// @param measure measures the text; without it nothing is cut
/// @return the start of the text that fits, whole characters only
[[nodiscard]] std::string
shortened_line(const formats::gui::Widget& control, std::string text, const TextMeasure& measure);

/// The colour a progress bar is filled with, as its screen gives it.
struct Brush {
    uint8_t red{}, green{}, blue{};
    uint8_t opacity{}; ///< kept with the brush; the fill is drawn opaque
};

/// Paints a progress bar's fill as the toolkit draws it, into a picture the
/// size of the bar.
///
/// The bar takes the brush, then the toolkit's own drawing fills the part of
/// it that `value` is of `range`.
///
/// @param bar the progress bar of an installed panel
/// @param value the part filled
/// @param range the whole of the bar
/// @param brush the fill's colour
/// @param clear the sample of the part the fill leaves
/// @return the bar's samples, top row first, as 5 red, 5 green and 5 blue bits
[[nodiscard]] std::vector<uint16_t> progress_fill(
    const formats::gui::Widget& bar, int32_t value, int32_t range, Brush brush, uint16_t clear
);

} // namespace oa::kingdoms::ui::gui::panel
