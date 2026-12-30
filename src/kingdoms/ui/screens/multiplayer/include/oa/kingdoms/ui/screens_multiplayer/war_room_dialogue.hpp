// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A dialogue the online session shows over the War Room. The multiplayer
// screens load its installed panel, route the player's input to it and draw
// it. The session keeps what it shows and what its buttons do. Extensions
// include this header alone, so it names nothing of the online client.
#pragma once

#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::ui::screens_multiplayer {

/// Explains how to enable whispers from a battle room.
inline constexpr const char* whisper_disabled =
    "<Whisper disabled while not in gathering. Click the button at the end of the chat line "
    "to re-enter the gathering>";

/// The sample a dialogue's picture leaves see-through.
inline constexpr uint16_t dialogue_clear_sample = 0x7c1f;

/// A help panel grows from the control it describes, then reveals its words.
struct HintOpening {
    static constexpr int32_t growth = 20, fade = 10, full = growth + fade;
    static constexpr int32_t shade = 200;
    int32_t tick{full}; ///< the picture at thirty ticks a second

    /// @param pixels distance at full size
    /// @return the distance reached so far
    [[nodiscard]] int32_t distance(int32_t pixels) const {
        return tick < growth ? pixels * tick / growth : pixels;
    }

    /// @return the opacity of the background under the words
    [[nodiscard]] int32_t opacity() const {
        return tick < growth ? shade : shade * (tick - growth) / fade;
    }
};

/// A picture drawn over one of the panel's controls, its corner at the control's.
struct DialoguePicture {
    /// The control the picture covers; empty for the panel itself.
    std::string_view control{};
    /// Columns and rows of `samples`.
    int32_t width{}, height{};
    /// Frame samples, top row first. dialogue_clear_sample is not drawn.
    std::span<const uint16_t> samples{};
    /// Columns and rows from the control's corner to the picture's.
    int32_t x{}, y{};
    /// Opacity of each sample, 0 clear to 255 opaque; empty draws every sample opaque.
    std::span<const uint8_t> alpha{};
    /// Drawn after the panel's picture and before its controls.
    bool under{};
};

/// A sentence the player reads over the dialogue.
struct DialogueNotice {
    std::string text{};
    bool asks{};    ///< the box has Ok and Cancel, and Ok calls WarRoomDialogue::agree()
    bool goes_on{}; ///< the box has Ok alone, and closing it calls WarRoomDialogue::agree()
    /// Leaves the console beneath the box at full brightness.
    bool keep_bright{};
};

/// A page's place under its slider.
struct DialogueScroll {
    /// The slider that moves the page. Empty when the dialogue has none.
    std::string_view slider{};
    /// Steps between the first and last places; 0 when the page fits.
    int32_t last{};
    /// Steps below the first place.
    int32_t position{};
};

/// The shape of a list's rows.
enum class DialogueRows {
    lines,    ///< one line across the list each, the selected one shaded
    pictured, ///< lines with a picture before the words
    wrapped,  ///< words over as many rows as they need; the player cannot choose one
    counted,  ///< words after a picture or set in, a number at the right, and the row's own shades
    people,   ///< a name between two pictures, with no shade but the row's own
    spoken,   ///< a speaker's name and words beside it, over as many rows as they need
};

/// Red, green, blue and opacity, each 0 to 255.
struct DialogueColour {
    int32_t red{}, green{}, blue{}, opacity{255};
    bool operator==(const DialogueColour&) const = default;
};

/// A picture of a row, from an installed file.
struct DialogueIcon {
    std::string_view file{};     ///< empty for no picture
    std::string_view sequence{}; ///< the sequence in the file
    int32_t frame{};             ///< from 0; past the end shows the last one
    bool operator==(const DialogueIcon&) const = default;
};

/// One row of a list.
struct DialogueRow {
    std::string text{};
    std::string count{};                    ///< the number of a counted row
    bool current{};                         ///< in bold letters
    std::string_view font{};                ///< a font file for these words alone
    std::optional<DialogueColour> colour{}; ///< the letters' own colour
    DialogueIcon before{}, after{};         ///< a person's pictures, or a line's first one
    /// Shades under a row of a person or a number, the lower one first, and the one over a person's.
    std::optional<DialogueColour> shade{}, second_shade{}, cover{};
    /// A line of a list of people or numbers that is neither: its words alone, from the edge.
    bool heading{};
    /// Columns before the words of a wrapped list's row that has a picture, and rows over the
    /// picture. Such a row is one line.
    int32_t words_from{17}, picture_from{3};
    std::string speaker{}; ///< who says a spoken row's words
    bool operator==(const DialogueRow&) const = default;
};

/// One press on a row of a list by the pointer.
struct DialogueRowPress {
    int32_t row{};    ///< the row, from 0
    int32_t x{}, y{}; ///< the pointer on the screen
    bool secondary{}; ///< the secondary button
    bool twice{};     ///< the second press of a double click
};

/// What a list box of a dialogue's panel holds.
struct DialogueList {
    /// The list box.
    std::string_view control{};
    DialogueRows shape{};
    /// The rows, kept until the next call that changes them.
    std::span<const DialogueRow> rows{};
    /// A number that changes with the rows.
    uint32_t revision{};
    /// The selected row of a list of lines, with or without pictures. In a list
    /// of people it is the row the keys move from. -1 for none, which shades no row.
    int32_t selected{};
    /// Whether the list shows its newest row, unless the player has scrolled back.
    bool follows{};
    /// Pixels a row of wrapped words holds; 0 for the list's own width.
    int32_t wrap{};
    /// What each further row of a line's wrapped words begins with.
    std::string_view hanging{};
    /// Whether the rows are the game's own words, to be read in the player's language.
    bool translated{};
    /// Whether a list of wrapped words takes the secondary button on its rows,
    /// which it reports by WarRoomDialogue::press_row(). The primary button
    /// and the keys still choose nothing there.
    bool menus{};
    /// Cells of a spoken row: the name, then the words.
    static constexpr std::size_t spoken_cells = 2;
    /// How a spoken row looks: the layout's own cells for the name and the words. The
    /// words start as far after the name as they do there.
    std::span<const formats::gui::Widget> example{};
    /// Columns before the words of a line with a picture, and rows over the picture, which
    /// begins 14 columns before them.
    int32_t words_from{14}, picture_from{2};
};

/// An installed window that stands on a dialogue's panel as part of it.
struct DialogueWindow {
    /// The screen it stands on. Empty when there is no window.
    std::string_view screen{};
    /// The installed panel whose controls it adds.
    std::string_view file{};
};

/// The dialogue shown over the War Room, or the last of several.
class WarRoomDialogue {
  public:

    virtual ~WarRoomDialogue() = default;

    /// Returns the installed screen to show; empty when no dialogue is open.
    [[nodiscard]] virtual std::string_view screen() const = 0;

    /// Returns the panel of screen() when the game installs none: the text of
    /// a screen file that names installed pictures, fonts and sounds. The
    /// screens open it as they open an installed one.
    /// @return the text, kept as long as the dialogue; empty for an installed panel
    [[nodiscard]] virtual std::string_view layout() const { return {}; }

    /// Fills a newly loaded panel.
    /// @param[in,out] panel the panel, its controls in file order
    /// @param files the installed game files
    virtual void opened(formats::gui::Widget& panel, const AssetStore& files) = 0;

    /// Shows what the session learned since the last call.
    /// @param[in,out] panel the panel showing
    /// @param files the installed game files
    /// @return true when the panel, a picture or the scroll range changed
    virtual bool refresh(formats::gui::Widget& panel, const AssetStore& files) = 0;

    /// Takes a press of a button, after a check box or a radio button has
    /// changed its face. A disabled button is not pressed.
    /// @param[in,out] panel the panel showing, with the text the player typed
    /// @param control the control's name
    virtual void press(formats::gui::Widget& panel, std::string_view control) = 0;

    /// Closes the dialogue showing without sending anything. Escape does this
    /// on a box without a button for it, and nothing on a screen with a way
    /// out of the Boneyards.
    virtual void dismiss() = 0;

    /// Takes the next sentence for the player, who reads it in their language.
    /// @return the sentence; its text is empty when none is waiting
    [[nodiscard]] virtual DialogueNotice take_notice() = 0;

    /// Takes the player's Ok to the question taken last, or the end of a
    /// sentence that goes on.
    virtual void agree() = 0;

    /// Returns the most characters an entry holds.
    /// @param control the entry's name
    [[nodiscard]] virtual std::size_t text_limit(std::string_view control) const = 0;

    /// Tells whether an entry shows asterisks for what is typed.
    /// @param control the entry's name
    [[nodiscard]] virtual bool masked(std::string_view control) const = 0;

    /// Returns the pictures over the panel, kept until the next call that changes them.
    [[nodiscard]] virtual std::span<const DialoguePicture> pictures() const = 0;

    /// Returns the page's range and place.
    [[nodiscard]] virtual DialogueScroll scroll() const = 0;

    /// Moves the page.
    /// @param position steps below the first place
    virtual void scroll_to(int32_t position) = 0;

    /// Takes the player's move of a slider that is not the page's, which has
    /// its new value already. The panel is drawn again after it.
    /// @param[in,out] panel the panel showing
    /// @param slider the slider's name
    /// @param value its new value
    virtual void slid(
        [[maybe_unused]] formats::gui::Widget& panel,
        [[maybe_unused]] std::string_view slider,
        [[maybe_unused]] int32_t value
    ) {}

    /// Leaves the gathering for a private battle room or joins it again.
    virtual void set_public_chat([[maybe_unused]] bool enabled) {}

    /// Handles a whisper or page before the battle room sends ordinary chat.
    /// @param text the trimmed input line
    /// @return true when the command consumed the line, even on failure
    [[nodiscard]] virtual bool battle_command([[maybe_unused]] std::string_view text) {
        return false;
    }

    /// Sends a battle room line to the gathering.
    virtual void say_in_gathering([[maybe_unused]] std::string_view text) {}

    /// Takes the gathering's new lines for the battle room, oldest first.
    [[nodiscard]] virtual std::vector<DialogueRow> take_gathering_chat() { return {}; }

    /// Returns the lists of the dialogues showing.
    [[nodiscard]] virtual std::span<const DialogueList> lists() const { return {}; }

    /// Takes the player's choice of a row.
    /// @param[in,out] panel the panel showing
    /// @param list the list box's name
    /// @param row the row, from 0
    virtual void choose(
        [[maybe_unused]] formats::gui::Widget& panel,
        [[maybe_unused]] std::string_view list,
        [[maybe_unused]] int32_t row
    ) {}

    /// Takes a press on a row. Without a body of its own a dialogue gets the
    /// primary presses as choices.
    /// @param[in,out] panel the panel showing
    /// @param list the list box's name
    /// @param pressed the row, the place and the button
    virtual void
    press_row(formats::gui::Widget& panel, std::string_view list, const DialogueRowPress& pressed) {
        if (!pressed.secondary)
            choose(panel, list, pressed.row);
    }

    /// Takes a press that landed on none of the panel's controls, or on a plain
    /// window of it, which a page or a picture is shown over.
    /// @param[in,out] panel the panel showing
    /// @param x the pointer's column on the screen
    /// @param y the pointer's row on the screen
    /// @param secondary true for the secondary button
    virtual void pressed_away(
        [[maybe_unused]] formats::gui::Widget& panel,
        [[maybe_unused]] int32_t x,
        [[maybe_unused]] int32_t y,
        [[maybe_unused]] bool secondary
    ) {}

    /// Takes the second press of a double click on none of the panel's
    /// controls. Without a body of its own a dialogue gets it as one more press.
    /// @param[in,out] panel the panel showing
    /// @param x the pointer's column on the screen
    /// @param y the pointer's row on the screen
    virtual void pressed_twice(formats::gui::Widget& panel, int32_t x, int32_t y) {
        pressed_away(panel, x, y, false);
    }

    /// Takes the pointer's place each time it moves.
    /// @param[in,out] panel the panel showing
    /// @param x the pointer's column on the screen
    /// @param y the pointer's row on the screen
    virtual void moved(
        [[maybe_unused]] formats::gui::Widget& panel,
        [[maybe_unused]] int32_t x,
        [[maybe_unused]] int32_t y
    ) {}

    /// Takes a key before the panel's entries and lists.
    /// @param[in,out] panel the panel showing
    /// @param code the character, or the toolkit's code of an arrow or editing key
    /// @return false to let the entries and lists have it
    virtual bool key([[maybe_unused]] formats::gui::Widget& panel, [[maybe_unused]] int32_t code) {
        return false;
    }

    /// Takes the pointer's move to another control.
    /// @param[in,out] panel the panel showing
    /// @param control the name of the button under the pointer; empty for none
    virtual void pointed(
        [[maybe_unused]] formats::gui::Widget& panel, [[maybe_unused]] std::string_view control
    ) {}

    /// Takes Enter before the panel's own button for it.
    /// @param[in,out] panel the panel showing, with the text the player typed
    /// @return false to press that button
    virtual bool entered([[maybe_unused]] formats::gui::Widget& panel) { return false; }

    /// Tells whether a screen under the one showing is still open.
    /// @param screen a screen this dialogue showed before
    [[nodiscard]] virtual bool holds([[maybe_unused]] std::string_view screen) const {
        return true;
    }

    /// Shows what changed on a screen that stands under the one in front.
    /// @param screen the screen
    /// @param[in,out] panel its panel
    /// @return true when the panel changed
    virtual bool refresh_under(
        [[maybe_unused]] std::string_view screen, [[maybe_unused]] formats::gui::Widget& panel
    ) {
        return false;
    }

    /// Returns the window that stands on one of the dialogues showing.
    [[nodiscard]] virtual DialogueWindow window() const { return {}; }

    /// Returns the installed picture that covers the screens beneath the
    /// dialogue showing. It is darkened as they would be.
    [[nodiscard]] virtual DialogueIcon backdrop() const { return {}; }

    /// Tells whether the pointer is out of sight while the dialogue shows.
    [[nodiscard]] virtual bool pointer_hidden() const { return false; }

    /// Tells, once, that the player leaves the War Room.
    [[nodiscard]] virtual bool leaves() { return false; }
};

} // namespace oa::kingdoms::ui::screens_multiplayer
