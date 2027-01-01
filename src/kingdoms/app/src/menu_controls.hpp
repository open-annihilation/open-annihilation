// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The main menu's controls as they rest. Each control shows the picture its
// screen file names for the state it opens in, and a static control its text
// in its font; the main menu's four movie buttons carry no picture and show
// nothing until a movie plays. Everything is drawn over the background into
// the 16-bit frame, and each control gets one line that says what it is and
// what of it is drawn.
#pragma once

#include "oa/formats/gui.hpp"
#include "oa/kingdoms/ui/screens_mainmenu.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/present/drawing/caption_layout.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::present::blit {
struct Picture;
}

namespace oa::kingdoms::ui::text::modern {
struct Hooks;
}

namespace oa::kingdoms::ui::text::fonts {
struct FontHostStore;
}

namespace oa::kingdoms::app {

class MenuInput;

using oa::kingdoms::ui::screens_mainmenu::version_control;
using oa::kingdoms::ui::screens_mainmenu::version_state;
using oa::kingdoms::ui::screens_mainmenu::version_text;

/// Sets the hover line's caption. Hover help always wraps and centres both ways.
///
/// @param[out] caption the text and alignment for the help line's current state
/// @param text the hovered control's help text
void set_hover_text(oa::formats::gui::Caption& caption, const std::string& text);

using oa::kingdoms::ui::screens_mainmenu::same_name;

/// Gives a line to type in the colours, inset and blink its screen file names.
///
/// @param[out] edit the line
/// @param control the control as the screen file holds it
void style_edit_line(KingdomsSingleEdit& edit, const oa::formats::gui::Widget& control);

/// Moves a button to where it writes its caption, for the caption's drawing alone.
///
/// A stage button, such as a seat's team, writes five dots to the right of its place. A pressed
/// button writes one dot further right and down. Any other control stays.
///
/// @param[in,out] control the control, in the state it is drawn in
void place_caption(oa::formats::gui::Widget& control) noexcept;

/// Scales an indexed or truecolour picture into the bounds of a menu control.
/// @param picture source plane and optional palette
/// @param width target width in pixels
/// @param height target height in pixels
/// @return a menu picture at the requested size
[[nodiscard]] present::surface::Frame
scale_menu_picture(const present::blit::Picture& picture, int32_t width, int32_t height);

/// Draws a colour JPEG used by a screen layer or a unit portrait.
/// @param store mounted game files
/// @param file full asset path
/// @param[in,out] frame destination
/// @param x first column
/// @param y first row
/// @param width destination width, zero keeps the source dimensions
/// @param height destination height, zero keeps the source dimensions
/// @return empty on success or the error
[[nodiscard]] std::string draw_jpeg(
    oa::AssetStore& store,
    const std::string& file,
    present::surface::Frame& frame,
    int32_t x,
    int32_t y,
    int32_t width = 0,
    int32_t height = 0
);

/// The picture file that holds the pointer's cursor.
inline constexpr std::string_view cursor_file = "cursors.gaf";

/// The sequence of cursor_file the resting pointer shows.
inline constexpr std::string_view cursor_sequence = "cursornormal";
/// The hourglass, shown while the player can only wait.
inline constexpr std::string_view wait_cursor_sequence = "cursorhourglass";

/// The picture files and fonts a drawing has read, kept so the next drawing
/// reads none of them again.
struct PictureCache {
    /// Makes a cache that has read nothing.
    PictureCache();
    /// Lets go of everything read.
    ~PictureCache();
    PictureCache(const PictureCache&) = delete;
    PictureCache& operator=(const PictureCache&) = delete;

    /// Lets go of every picture file except fonts. A later drawing reads a
    /// released file again, so what is drawn does not change; a screen that
    /// is not coming back soon, such as the menu under a battle, gives its
    /// pictures up this way.
    void release_pictures() noexcept;

    /// Reads later pictures from this archive when it holds them.
    ///
    /// An empty path reads whichever archive is first. Releasing pictures
    /// does not clear it: the side stays until the next battle panel.
    ///
    /// @param archive the mount path, as the store names it
    void prefer_archive(std::string archive);

    /// @return the handler whose slots the cache owns
    [[nodiscard]] KingdomsFontHandler& font_handler();

    /// @return the glyph and metric storage shared by wrapping and drawing
    [[nodiscard]] ui::text::fonts::FontHostStore& font_store();

    /// Loads a control font in the same cache as the labels.
    /// @param store mounted game files
    /// @param[in,out] frame active screen
    /// @param name font file from the menu
    /// @return font slot or -1 if unavailable
    int32_t load_face(AssetStore& store, present::surface::Frame& frame, const char* name);

    /// Draws a battle label in the default face or an explicit font slot.
    /// @param store mounted game files
    /// @param[in,out] frame destination
    /// @param x horizontal pen position
    /// @param y vertical pen position
    /// @param slot font index, or -1 for the active font
    /// @param text label bytes
    /// @param limit byte limit
    /// @param colour red, green and blue of the letters; null keeps the font's own
    /// @return empty on success or a description of the missing font
    std::string draw_label(
        oa::AssetStore& store,
        present::surface::Frame& frame,
        int32_t x,
        int32_t y,
        int32_t slot,
        const char* text,
        int32_t limit,
        const uint8_t (*colour)[3] = nullptr
    );

    /// Draws a centred caption in the control's font.
    /// @param store mounted files
    /// @param[in,out] frame target frame
    /// @param slot font selected by the control
    /// @param x left edge in pixels
    /// @param y top edge in pixels
    /// @param width control width in pixels
    /// @param height control height in pixels
    /// @param text caption on the current face
    /// @return empty on success or the drawing error
    [[nodiscard]] std::string draw_caption(
        oa::AssetStore& store,
        present::surface::Frame& frame,
        int32_t slot,
        int32_t x,
        int32_t y,
        int32_t width,
        int32_t height,
        const char* text
    );

    /// Measures one line as a label draws it.
    ///
    /// Text an installed font cannot spell is measured in the bundled fonts,
    /// which draw it.
    ///
    /// @param store mounted files
    /// @param[in,out] frame active screen
    /// @param font font file from the menu
    /// @param text installed text or UTF-8
    /// @return width in pixels, zero when the font is unavailable
    [[nodiscard]] int32_t text_width(
        oa::AssetStore& store,
        present::surface::Frame& frame,
        const std::string& font,
        const std::string& text
    );

    /// Returns the modern fonts for a screen that measures its own rows.
    /// @return the fonts, which live as long as the cache
    [[nodiscard]] const ui::text::modern::Hooks* modern_fonts() const noexcept;

    /// Lists the characters of one line with the pen after each.
    ///
    /// The installed fonts measure each character by itself. Text they cannot spell is
    /// laid out whole, so a letter that joins the one before it takes no room.
    ///
    /// @param store mounted files
    /// @param[in,out] frame active screen
    /// @param font font file from the menu
    /// @param text installed text or UTF-8
    /// @return the characters in order, none when the font is unavailable
    [[nodiscard]] std::vector<oa::present::drawing::GlyphEnd> character_ends(
        oa::AssetStore& store,
        present::surface::Frame& frame,
        const std::string& font,
        std::string_view text
    );

    /// Measures the room a label's words take, broken into lines.
    ///
    /// @param store mounted files
    /// @param[in,out] frame active screen
    /// @param font font file from the menu
    /// @param text installed text or UTF-8
    /// @param width the label's width in pixels
    /// @return height in pixels that shows every line, zero when the font is unavailable
    [[nodiscard]] int32_t text_height(
        oa::AssetStore& store,
        present::surface::Frame& frame,
        const std::string& font,
        std::string text,
        int32_t width
    );

    struct Parts;
    std::unique_ptr<Parts> parts;
};

/// Breaks the map description at spaces using its installed row font.
/// @param[in,out] store mounted game files
/// @param[in,out] frame current menu canvas
/// @param[in,out] cache the desktop's font slots
/// @param line installed line template
/// @param[in,out] text paragraph, with newlines inserted on return
void wrap_caption(
    AssetStore& store,
    present::surface::Frame& frame,
    PictureCache& cache,
    const formats::gui::Widget& line,
    std::string& text
);

/// Halves each colour channel of a sample.
/// @param sample the sample; its top bit is dropped
/// @return the darker sample
[[nodiscard]] constexpr uint16_t dimmed(uint16_t sample) noexcept {
    constexpr uint16_t half_mask = 0x3def;
    return static_cast<uint16_t>((sample >> 1) & half_mask);
}

/// Halves each colour channel of the picture beneath a dialog.
/// @param[in,out] frame the picture, complete but for the dialog
void dim_frame(present::surface::Frame& frame);

/// Lays a translucent colour over a rectangle, as the lists mark a row.
/// @param[in,out] frame destination
/// @param x left edge in pixels
/// @param y top edge in pixels
/// @param width width in pixels
/// @param height height in pixels
/// @param colour red, green, blue and opacity, each 0 to 255
/// @param keep_clear leaves a sample of 0 as it is, for the card's picture to
///     show through
void fill_rectangle(
    present::surface::Frame& frame,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    const int32_t (&colour)[4],
    bool keep_clear = false
);

/// Lays a control's translucent brush over a rectangle, as the installed lists
/// mark a row and the loading bar fills. The brush keeps 32 steps of opacity.
/// @param[in,out] frame destination
/// @param x left edge in pixels
/// @param y top edge in pixels
/// @param width width in pixels
/// @param height height in pixels
/// @param colour red, green, blue and opacity, each 0 to 255
void fill_brush(
    present::surface::Frame& frame,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    const std::array<int32_t, 4>& colour
);

/// Draws the caret of a box of several lines, which wrap at its width and start at its top left.
///
/// @param store mounted game files
/// @param[in,out] frame the picture the box is in
/// @param[in,out] cache pictures and fonts read so far
/// @param box the box, with the font of its text
/// @param text the box's text, unwrapped
/// @param caret bytes of the text before the caret
void draw_box_caret(
    AssetStore& store,
    present::surface::Frame& frame,
    PictureCache& cache,
    const formats::gui::Widget& box,
    std::string_view text,
    std::size_t caret
);

/// What draw_controls drew, or why it stopped.
struct DrawnControls {
    /// One line per control of the screen's root, in the file's order.
    std::vector<std::string> lines{};
    /// Empty when every control was handled; otherwise why the start ends.
    std::string problem{};
};

/// Draws the root's controls over the frame as they rest, in the file's
/// order, and describes each.
///
/// A control's picture is the frame its screen file names for the state it
/// opens in: a frame of a sequence of a picture file under `anims/`, in the
/// colours `oa::formats::fnt::picture_palette` gives that file, stored as an
/// interface picture (`oa::kingdoms::present::palette::expand_interface`) and
/// copied into the frame with its keyed samples left out, its origin at the
/// control's corner. A picture list names separate pictures, drawn in their
/// own colours. A static control then draws its caption for that state in its
/// font under `fonts/` through the font handler, in its text colour when it
/// has one; a caption that font cannot spell is drawn in the bundled fonts.
/// The Version control's caption is the game's version, and on the full game
/// this build's name beside it. A framed window
/// that fills its client rectangle lays its colour over the frame. PlayStory, PlayPlayer, PlayComputer and Credits
/// are the main menu's movie buttons: they carry no picture and draw nothing
/// at rest. A control of a kind this start does not draw, and a control
/// inside a control, is described as not drawn.
///
/// @param store the installation's files
/// @param root the screen's first control, whose children are drawn
/// @param[in,out] frame the frame the background is already in
/// @return a line per control, or the reason a picture or font could not be
///     drawn
[[nodiscard]] DrawnControls draw_controls(
    oa::AssetStore& store,
    const oa::formats::gui::Widget& root,
    oa::kingdoms::present::surface::Frame& frame
);

/// Draws the controls as draw_controls does, reading each picture file and
/// font once for every drawing that shares `cache`.
///
/// @param store the installation's files
/// @param root the screen's first control, whose children are drawn
/// @param[in,out] frame the frame the background is already in
/// @param[in,out] cache the files read so far
/// @param version the version shown on the main menu
/// @param[in,out] menu supplies live text and the blink counter when drawing an edit
/// @return a line per control, or the reason a picture or font could not be
///     drawn
[[nodiscard]] DrawnControls draw_controls(
    oa::AssetStore& store,
    const oa::formats::gui::Widget& root,
    oa::kingdoms::present::surface::Frame& frame,
    PictureCache& cache,
    std::string_view version = version_text,
    MenuInput* menu = nullptr
);

/// Gives a help line room for every row of its sentence.
///
/// The help lines of some screens are a little lower than two rows. The line
/// keeps its foot and reaches up as far as the rows need.
///
/// @param store installation containing the font
/// @param[in,out] frame current drawing surface
/// @param[in,out] cache loaded pictures and fonts
/// @param[in,out] line the control, with the wrapped sentence in its state
void fit_help_line(
    AssetStore& store,
    oa::kingdoms::present::surface::Frame& frame,
    PictureCache& cache,
    oa::formats::gui::Widget& line
);

/// Wraps a mission briefing using the font and width of its line template.
///
/// @param store installation containing the font
/// @param[in,out] frame current drawing surface
/// @param[in,out] cache loaded pictures and fonts
/// @param label line template
/// @param[in,out] text body of the briefing
void wrap_briefing(
    AssetStore& store,
    oa::kingdoms::present::surface::Frame& frame,
    PictureCache& cache,
    const oa::formats::gui::Widget& label,
    std::string& text
);

/// Counts the installed frames of a picture sequence.
/// @param store mounted files
/// @param[in,out] cache pictures kept across screens
/// @param named picture and sequence to find
/// @return frame count, zero if absent
int32_t picture_count(AssetStore& store, PictureCache& cache, const formats::gui::Frame& named);

/// Reads the duration of one installed animation frame.
/// @param store mounted files
/// @param[in,out] cache pictures kept across screens
/// @param named picture, sequence and frame to find
/// @return frame duration in ticks, zero if absent
[[nodiscard]] uint32_t
picture_delay(AssetStore& store, PictureCache& cache, const formats::gui::Frame& named);

/// A picture's own dimensions in pixels, zero if it is absent.
struct PictureSize {
    int32_t width{}, height{};
};

/// Reads the dimensions of one frame of an installed picture sequence.
/// @param store mounted files
/// @param[in,out] cache pictures kept across screens
/// @param named picture, sequence and frame to find
/// @return the frame's width and height
[[nodiscard]] PictureSize
picture_size(AssetStore& store, PictureCache& cache, const formats::gui::Frame& named);

/// Draws a control picture. Animated GAF gauges keep both native dimensions
/// and their hotspot. JPEG portraits fit the control rectangle.
/// @param store mounted files
/// @param[in,out] cache pictures kept across screens
/// @param named picture, sequence and frame to draw
/// @param[in,out] frame destination
/// @param x horizontal origin
/// @param y vertical origin
/// @param width control width in pixels
/// @param height control height in pixels
/// @return empty on success or a description of the problem
[[nodiscard]] std::string draw_picture(
    AssetStore& store,
    PictureCache& cache,
    const formats::gui::Frame& named,
    present::surface::Frame& frame,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height
);

/// Draws a dialog or main menu's own picture from its picture file.
///
/// @param store the installation's files
/// @param root the screen whose picture is drawn
/// @param[in,out] frame the target
/// @param[in,out] cache the pictures loaded so far
/// @return empty on success or a description of what is missing
[[nodiscard]] std::string draw_panel(
    oa::AssetStore& store,
    const oa::formats::gui::Widget& root,
    oa::kingdoms::present::surface::Frame& frame,
    PictureCache& cache
);

/// Tells whether a picture file of `anims/` has a sequence.
/// @param store the installation's files
/// @param[in,out] cache the files read so far
/// @param file the picture file's name
/// @param sequence the sequence's name, in any letter case
[[nodiscard]] bool has_sequence(
    oa::AssetStore& store, PictureCache& cache, std::string_view file, std::string_view sequence
);

/// Finds the number of a cursor sequence of cursor_file.
/// @param store the installation's files
/// @param[in,out] cache the files read so far
/// @param sequence the sequence's name, in any letter case
/// @return its place in the file from 0, or -1 when the file has none of that name
[[nodiscard]] int32_t
cursor_number(oa::AssetStore& store, PictureCache& cache, std::string_view sequence);

/// Names the cursor sequence at a place in cursor_file.
/// @param store the installation's files
/// @param[in,out] cache the files read so far
/// @param number the place, from 0
/// @return the name as the file spells it, empty when there is no such place
[[nodiscard]] std::string_view
cursor_name(oa::AssetStore& store, PictureCache& cache, int32_t number);

/// Draws the first frame of the requested cursor in
/// `anims/` cursor_file in that file's colours, with its origin at the
/// pointer, leaving out its transparent samples.
///
/// @param store the installation's files
/// @param[in,out] frame the frame drawn into
/// @param x the pointer's column
/// @param y the pointer's row
/// @param[in,out] cache the files read so far
/// @param sequence cursor art selected by the menu or battle command
/// @param index current frame of the cursor sequence
/// @return an empty string on success or the drawing error
[[nodiscard]] std::string draw_cursor(
    oa::AssetStore& store,
    oa::kingdoms::present::surface::Frame& frame,
    int32_t x,
    int32_t y,
    PictureCache& cache,
    std::string_view sequence = cursor_sequence,
    int32_t index = 0
);

/// The part of a frame that a cursor is about to cover, kept and put back by the
/// drawing code both games share.
class CursorGround {
  public:

    /// Keeps what lies around a point, wider than any cursor.
    ///
    /// @param frame the frame, before the cursor is drawn into it
    /// @param x the pointer's column
    /// @param y the pointer's row
    void keep(oa::kingdoms::present::surface::Frame& frame, int32_t x, int32_t y);

    /// Takes the cursor out of the frame again. Without a kept part nothing changes.
    ///
    /// @param[in,out] frame the frame the cursor was drawn into
    void put_back(oa::kingdoms::present::surface::Frame& frame);

    /// Forgets the kept part, as when the frame is drawn anew.
    void clear() noexcept { kept_ = false; }

  private:

    /// Wide enough for a cursor at 400% of a sprite that fitted the old square.
    static constexpr int32_t reach = 256;
    static constexpr int32_t side = 2 * reach;

    int32_t left_{};
    int32_t top_{};
    bool kept_{};
    std::vector<uint16_t> samples_ = std::vector<uint16_t>(std::size_t{side} * side);
};

} // namespace oa::kingdoms::app
