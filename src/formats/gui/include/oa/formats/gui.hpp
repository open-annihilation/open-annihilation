// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms screen files. A screen is a tree of controls in a whitespace
// separated token stream: an integer, or a length and that many bytes.
#pragma once

#include "oa/base/bytes.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace oa::formats::gui {

namespace limit {
/// Largest screen file accepted, in bytes. The shipped screens are smaller.
inline constexpr std::size_t input_bytes = 1U << 20U;
/// Most characters one length-prefixed string may hold.
inline constexpr int32_t string_bytes = 65536;
/// Most frames, captions or sounds on one control.
inline constexpr int32_t states = 64;
/// Most children of one control.
inline constexpr int32_t children = 500;
/// Most controls in one file, counting every nested control.
inline constexpr int32_t widgets = 10000;
/// Most nested controls, the root being depth 1.
inline constexpr int depth = 32;
/// Most cells of a grid.
inline constexpr int32_t cells = 4096;
/// Most page links of a page control.
inline constexpr int32_t page_links = 256;
} // namespace limit

/// Why a screen file was refused. Stored in DecodeError::detail.
enum class Fault : uint16_t {
    none = 0,
    not_integer,
    negative_length,
    string_truncated,
    // The length ended before the next whitespace. The offset is that byte.
    mid_token,
    unknown_type,
    colour_kind,
    frame_limit,
    text_limit,
    sound_limit,
    child_limit,
    depth_limit,
    widget_limit,
    input_limit,
    string_limit,
    cell_limit,
    page_limit,
};

/// Control kind. The value is the type number the file writes.
enum class Kind : int32_t {
    window = 0,
    dialog = 1,
    panel = 2,
    gadget = 3,
    button = 4,
    check_box = 5,
    dock_bar = 6,
    edit_box = 7,
    grid_box = 8,
    group_box = 9,
    framed_window = 10,
    drag_window = 11,
    slider = 12,
    plain_button = 13,
    scroll_button = 14,
    list_box = 15,
    progress = 16,
    radio_button = 17,
    stage_button = 18,
    static_widget = 19,
    page_control = 20,
    single_edit = 21,
};

/// A length-prefixed string. `length` is the length token and the character
/// count: a length that stops inside a token is refused, so a span that
/// `parse` returns holds exactly `length` bytes.
struct TextSpan {
    int32_t length = 0;
    std::string text;
};

/// Four colour components. A kind of 3 is the record the screens write. A
/// first component of 0 is no colour.
struct Colour {
    int32_t kind = 0;
    int32_t component[4]{};
};

/// A picture named by a GAF file and a sequence in it.
struct Frame {
    int32_t kind = 0;
    TextSpan gaf;
    TextSpan sequence;
    int32_t frame = 0;
    int32_t flag = 0;
};

/// A cursor. Empty names are no cursor.
struct Cursor {
    int32_t kind = 0;
    TextSpan gaf;
    TextSpan sequence;
};

/// A font or a sound, named by one string.
struct Named {
    int32_t kind = 0;
    TextSpan name;
};

/// A caption. `alignment` is in the file when `kind` is 2 or more; otherwise
/// it is 0.
struct Caption {
    int32_t kind = 0;
    int32_t alignment = 0;
    TextSpan text;
};

/// One cell of a grid: a label, a saved value, and three pictures.
struct GridCell {
    TextSpan label;
    /// Stored with the cell and written back. Drawing the grid does not read it.
    int32_t value = 0;
    Frame frame[3]{};
};

/// Two child indexes a page control stores as a pair.
struct PageLink {
    int32_t first = 0;
    int32_t second = 0;
};

/// One control and the controls drawn inside it.
///
/// Fields that belong to another kind stay zero. `prefix` is every integer
/// before the window record, in the order the file writes them. An edit box,
/// a single-line edit and a grid include each string's length in `prefix`
/// and not the string's bytes. The named fields are those integers.
struct Widget {
    Kind kind = Kind::window;
    std::vector<int32_t> prefix;

    /// Version word the kind reads and does not use as a coordinate.
    int32_t format_version = 0;
    /// Version word of the button, gadget or panel record underneath.
    int32_t button_version = 0;
    int32_t plain_version = 0;
    int32_t gadget_version = 0;
    int32_t panel_version = 0;

    /// Check box: extra pixels before the caption. The usual value is 6.
    int32_t caption_inset = 0;

    /// Stage button: state and caption handle latched when the file was written.
    int32_t latched_state = 0;
    int32_t latched_text = 0;

    /// Slider range, position, step and the two track ends the file stores.
    int32_t maximum = 0;
    int32_t value = 0;
    int32_t step = 0;
    int32_t track_start = 0;
    int32_t track_end = 0;

    /// Progress bar. `kept` is saved with the bar; the fill does not read it.
    /// `reverse` slides the fill to the far end. Below format version 2 the
    /// file has no reverse byte and `reverse` is 0.
    int32_t kept = 0;
    int32_t range = 0;
    int32_t reverse = 0;

    /// List box. `selected_colour` is in the file when the format version is
    /// 2 or more; otherwise the list uses its default and the colour kind is 0.
    Colour selected_colour;
    int32_t item_count = 0;
    int32_t first_row = 0;
    int32_t selection = 0;
    int32_t last_row = 0;
    /// Set while the panel is open for a list whose rows stand on its lower edge.
    int32_t rows_at_bottom = 0;

    /// Edit box. The text is empty in the shipped screens. `anchor` is the
    /// index the caret is pulled back to, `caret` is the moving index,
    /// `measured` is a pixel width and `inset` is added to x.
    TextSpan edit_text;
    int32_t anchor = 0;
    int32_t caret = 0;
    int32_t measured = 0;
    int32_t inset = 0;

    /// Single-line edit. `text_width` is the measured text width; below
    /// format version 3 the file omits it and the width is -1, which means
    /// measure it. `kept_width` is in the file from version 2 and is saved
    /// with the line. The selection is the span between the two indexes.
    /// `repeat_period` is how long a held key waits. `repeat_half` set makes
    /// that wait out half the period first. `repeat_calls` set invokes the
    /// line when the wait ends. `repeat_mark` set draws the focus mark.
    int32_t text_width = 0;
    int32_t kept_width = 0;
    /// Stored with the line, before the selection, and written back. The line
    /// does not read it.
    int32_t kept_lead = 0;
    /// Stored with the line, after the selection, and written back. The line
    /// does not read it.
    int32_t kept_follow = 0;
    int32_t selection_start = 0;
    int32_t selection_end = 0;
    int32_t repeat_period = 0;
    int32_t repeat_half = 0;
    int32_t repeat_calls = 0;
    int32_t repeat_mark = 0;
    /// Stored with the line and written back. The line does not read it.
    int32_t kept_flag = 0;
    Colour text_colour;
    Colour edge_colour;

    /// Dock bar. `shows_band` set draws the band rectangle. `position` is
    /// copied from `extent` when the bar is read. `saved_head` and
    /// `saved_tail` are stored with the bar and written back; the bar does
    /// not read them.
    int32_t saved_head = 0;
    int32_t position = 0;
    int32_t extent = 0;
    int32_t shows_band = 0;
    int32_t band_x = 0;
    int32_t band_y = 0;
    int32_t band_width = 0;
    int32_t band_height = 0;
    /// Four integers stored after the band and written back. The bar does not
    /// read them.
    int32_t saved_after_band[4]{};
    int32_t anchor_x = 0;
    int32_t anchor_y = 0;
    int32_t saved_tail = 0;

    /// Framed window. A drag window reads its own version, the drag flag and
    /// the anchor, then this same record (`frame_version` is that inner
    /// version; `format_version` is the drag window's own). `fill_client`
    /// clear draws the frame. `fill_client` set, while the window is active,
    /// paints the client rectangle instead.
    int32_t frame_version = 0;
    /// Eight integers stored with the frame and written back. Drawing does
    /// not read them.
    int32_t frame_value[8]{};
    int32_t fill_client = 0;
    int32_t dragged = 0;

    /// Page control. `page` is the child index of the current page, or -1
    /// when there is none. `spare` is the first integer: it is stored and
    /// written back, and the page does not read it again.
    int32_t spare = 0;
    int32_t page = 0;
    std::vector<PageLink> links;

    /// Grid. `row_count` scales y and `column_count` scales x.
    int32_t cell_width = 0;
    int32_t cell_height = 0;
    std::vector<GridCell> cells;
    int32_t row_count = 0;
    int32_t column_count = 0;
    /// Stored with the grid and written back. The grid does not read it.
    int32_t saved_span = 0;
    Frame grid_frame{};
    Named grid_sound[3]{};

    /// Window record shared by every kind.
    int32_t record_version = 0;
    int32_t x = 0;
    int32_t y = 0;
    int32_t width = 0;
    int32_t height = 0;
    int32_t enabled = 0;
    int32_t hittable = 0;
    int32_t active = 0;
    /// The file's close byte. A screen starts open; this byte is not that flag.
    int32_t close_byte = 0;
    Colour colour;
    Cursor cursor{};
    Named font;
    TextSpan name;
    /// State selected when the screen opens, and how many states the three
    /// lists hold. Each list has one entry per state.
    int32_t state = 0;
    int32_t state_count = 0;
    std::vector<Frame> frames;
    std::vector<Caption> texts;
    std::vector<Named> sounds;
    /// Help caption. Absent when the record version is below 2: `help.kind`
    /// is then -1 and the key names are empty.
    Caption help;
    /// Control named by the help text's enter and esc keys, or empty.
    std::string enter_key;
    std::string escape_key;
    std::vector<Widget> children;
};

/// One screen file. Any number of root controls is accepted, including none
/// when the file is empty. A shipped screen has one root.
struct Document {
    std::vector<Widget> roots;
};

/// Parses a screen file.
///
/// Integers may carry a sign. After a length, every byte through the next
/// space is discarded and the following bytes, exactly `length` of them, are
/// the string. A length of zero does this too, except on a control's name and
/// a grid cell's label: those have no bytes and discard nothing. A length that
/// takes bytes, the last of them not whitespace, and is then followed by a
/// non-whitespace byte is `Fault::mid_token` at that byte. The file is bytes, not necessarily text: a
/// byte above 127 is kept as
/// it is. Counts, depth, string length and the whole file are bounded.
///
/// Where this is wider than a shipped screen: a flag is any integer, not only
/// 0 and 1; a file may hold any number of roots, and an empty file has none;
/// a root's kind is its type integer, whereas a screen is opened as one known
/// kind; `enter_key` and `escape_key` are filled on every control from its
/// whole help text, keeping empty pieces between `#`. A shipped screen names
/// those keys from the root's help only, from its first 127 bytes, and skips
/// empty pieces.
///
/// @param text the whole file
/// @return the controls, or the first error and the byte offset it was found at
[[nodiscard]] base::bytes::Decoded<Document> parse(std::string_view text);

/// Writes the tokens of a screen, in file order.
///
/// An integer is its decimal spelling. A string is its length and, when the
/// text is not empty, the text. The spelling is built from the tree; a sign
/// or a leading zero in the file is not kept. Joining the tokens with single
/// spaces parses back to the same tree.
///
/// @param document a screen `parse` returned
/// @return the tokens
[[nodiscard]] std::vector<std::string> tokens(const Document& document);

/// Writes a screen as one JSON object, with no space around `:` or `,`.
///
/// `roots` holds the controls in order. Each control names its type, the
/// integers that precede its window record, and those integers as the fields
/// of that type. A string whose length token matches its text is a JSON
/// string; otherwise it is an object with `text` and `length`.
///
/// @param document a screen `parse` returned
/// @return the JSON object, without a trailing newline
[[nodiscard]] std::string to_json(const Document& document);

} // namespace oa::formats::gui
