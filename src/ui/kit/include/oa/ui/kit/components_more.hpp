// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Provisional: this header changes whenever OA's screens need it to, until the kit is declared stable (src/ui/kit/README.md).

// A notice and a question: a box in the window's chrome that tells the
// player something, with a button that opens a folder and OK, or asks with
// one to three buttons of its own, and the progress bar a question can show
// under its text. A work dialog is that box with a title, one line and a
// bar or a spinner, and no buttons: it tells the player what a long moment
// is for and closes on its own. Their models, where their parts lie, their
// display lists, what a pointer, a finger and the keys do to a notice and a
// question, and their drawing. Texts arrive as they are to be shown; a
// notice's pass through the look-up its caller gives, when it gives one.
#pragma once

#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/kit/theme.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::ui::kit {

/// A notice's or a question's width at Compact, in points. Each size class
/// has its own (Metrics::notice_width).
inline constexpr int32_t notice_width = compact_metrics.notice_width;
/// A notice's or a question's least height, in points; it grows with its text.
inline constexpr int32_t least_notice_height = compact_metrics.least_notice_height;
/// A notice's or a question's greatest height at Compact, in points: what the
/// 640 by 480 picture holds with a margin. Text below it is cut. Each size
/// class has its own (Metrics::greatest_notice_height).
inline constexpr int32_t greatest_notice_height = compact_metrics.greatest_notice_height;

/// A notice's OK, which closes it.
inline constexpr ControlId notice_ok = 0;
/// A notice's button that opens its folder.
inline constexpr ControlId notice_open = 1;
/// A notice's or a question's text as a control that takes no press, which
/// automation reads: past every button's number.
inline constexpr ControlId notice_body = 3;
/// A question's code (PartKind::code) as a control that takes no press, which
/// automation reads: past the text's number.
inline constexpr ControlId question_code = 4;
/// The points between two characters of a question's code.
inline constexpr int32_t question_code_tracking = 2;

/// The word a notice is named by unless it gives its own (Notice::word).
inline constexpr std::string_view notice_word = "notice";
/// The word a question is named by unless it gives its own (Question::word).
inline constexpr std::string_view question_word = "prompt";

/// The most buttons a question has. Its buttons are numbered from 0, left to right.
inline constexpr std::size_t most_question_buttons = 3;
/// A question's full progress bar (Question::progress).
inline constexpr int32_t question_progress_whole = 1000;

/// The header mark's place in a notice or a question, as the window's header
/// places it.
inline constexpr Rect notice_mark{
    compact_metrics.padding,
    compact_metrics.mark_top,
    compact_metrics.mark_side,
    compact_metrics.mark_side,
};

/// A paragraph of a notice's or a question's text.
struct Paragraph {
    /// UTF-8. A new line starts a line of its own, and the rest wraps
    /// between words. A path ignores that and wraps at its separators.
    std::string text{};
    /// A folder's path: drawn in the regular font and broken after a
    /// separator, a component too long for a line within it. Any other
    /// paragraph is drawn in the small font, a new line starting a line
    /// and the rest broken between words.
    bool path{};
};

/// One notice: it tells the player something once, with a folder's path, a
/// button that opens the folder and OK.
struct Notice {
    std::string title{};                 ///< the header's title, in capitals
    std::vector<Paragraph> paragraphs{}; ///< its text, top to bottom
    /// The caption of the button that opens the folder. Empty draws no
    /// second button and offers no control for it, so keys and Tab stay on OK.
    std::string open_caption{};
    /// Why the folder could not be opened, drawn in amber under the text;
    /// empty for none.
    std::string failure{};
    ControlId hovered{no_control}; ///< the button under the pointer
    ControlId pressed{no_control}; ///< the button a held press is on
    /// The button the keys mark and Space presses: OK at first.
    ControlId marked{notice_ok};
    /// The marked button wears the focus ring. A notice a screen opens sets
    /// this false until a key shows the ring. A notice drawn on its own,
    /// such as a pinned picture, keeps the ring. A pointer move does not
    /// clear it: the marked button keeps the keys (pointer_hid_ring).
    bool focus_shown{true};
    /// The pointer has hidden the ring. The marked button still takes the
    /// keys. Only the drawing reads this.
    bool pointer_hid_ring{};
    /// The columns a finger's held press was moved by to reach the button it
    /// took (notice_finger_down): its moves and its release are moved as far.
    int32_t finger_shift_x{};
    int32_t finger_shift_y{}; ///< the rows a finger's held press was moved by, as finger_shift_x
    std::string ok_caption{"OK"}; ///< OK's caption
    /// The size class it is laid out at: its width and greatest height are
    /// the class's (metrics_of). Its text wraps at that width; its buttons
    /// and lines keep their sizes.
    SizeClass size_class{SizeClass::compact};
    /// Its name to automation, which its controls' names start with: a word
    /// of a-z, 0-9 and hyphens; any other is notice_word. Nothing draws it.
    std::string word{notice_word};
};

/// What an event on a notice asks of its host.
enum class NoticeAction : uint8_t {
    none,        ///< nothing
    redraw,      ///< only its look changed: a hover, a press or the mark
    open_folder, ///< open the notice's folder in the file manager; the notice stays
    closed,      ///< OK, Enter or Escape: the notice is done with
};

/// One of a question's buttons.
struct QuestionButton {
    std::string caption{}; ///< drawn as given
    /// Drawn as a notice's OK is, in the accent: the answer the question leads to.
    bool accent{};
    /// The button's name to automation: a word of a-z, 0-9 and hyphens, or
    /// empty for a name by its place. Nothing draws it.
    std::string id{};
    /// Drawn in the quiet look, a caption with no face, at the footer's left,
    /// apart from the others: an answer that steps aside, such as Skip this
    /// version. Only the first button may stand there; a later one is drawn
    /// quiet in its place among the others.
    bool quiet{};
    /// Drawn in the danger look, outlined in red: an answer that undoes
    /// something, such as a roll back. The accent wins over it.
    bool danger{};
};

/// What starts a line of a question's box.
enum class LineMark : uint8_t {
    none,   ///< nothing: the line starts at the box's text column
    done,   ///< a check in the accent: a step that finished
    failed, ///< a cross in the danger red: a step that failed
    bullet, ///< a dot in the hint colour: one line of a list
};

/// One line of a question's box. Its text wraps under itself.
struct BoxLine {
    LineMark mark{LineMark::none}; ///< what starts it
    std::string text{};            ///< drawn as given, in the text colour
};

/// A box of a question: a heading and its lines on the list's surface,
/// such as What happened and the steps under it.
struct QuestionBox {
    std::string heading{};        ///< drawn as a section heading over the lines; empty for none
    std::vector<BoxLine> lines{}; ///< top to bottom
};

/// The colour and the mark of a question's callout.
enum class CalloutTone : uint8_t {
    ok,          ///< the accent's tint and a check: what is safe
    caution,     ///< the lock colour's tint and a warning: what to mind
    danger,      ///< the danger red's tint and a cross: what went wrong
    information, ///< the information blue's tint and a dot: what to know
};

/// What one part of a question's text is.
enum class PartKind : uint8_t {
    text,    ///< a paragraph in the small font, in the secondary text colour
    callout, ///< a tinted box with its tone's mark and the text
    boxes,   ///< one box across the question, or two side by side
    code,    ///< a code to type somewhere else, in a title's size, framed in the accent
};

/// One part of a question's text, under its paragraphs and items, in the
/// order given.
struct QuestionPart {
    PartKind kind{PartKind::text};     ///< what it is
    std::string text{};                ///< a paragraph's, a callout's or a code's words, as given
    CalloutTone tone{CalloutTone::ok}; ///< a callout's colour and mark
    std::vector<QuestionBox> boxes{};  ///< the boxes: one, or two side by side; more are left out
};

/// One line of a question's list: a badge, a name and an aside in the hint colour.
struct QuestionItem {
    BadgeLook badge{};   ///< the line's badge, 20 points square
    std::string text{};  ///< the name, drawn in the text colour
    std::string aside{}; ///< drawn after the name, in the hint colour; empty for none
};

/// One question: a notice's look that asks with one to most_question_buttons
/// buttons of its own, and can show a progress bar under its text. Its text
/// is given finished and drawn as given. A title wider than the header is
/// cut between words, and the cut ends with an ellipsis.
struct Question {
    std::string title{}; ///< the header's title; cut when it does not fit
    /// The header's second word, drawn after the title in the header's
    /// second colour, as Settings' header draws SETTINGS after OPEN
    /// ANNIHILATION. Empty draws the title alone.
    std::string second{};
    /// A line under the header, before the paragraphs, in the regular font
    /// and the text colour: what the question is about, when the header
    /// names the window. It wraps between words. Empty for none.
    std::string lead{};
    std::vector<Paragraph> paragraphs{}; ///< its text, top to bottom, as given
    /// Lines under the paragraphs, each a badge and a name. Empty leaves the
    /// question laid out as it was before the lines existed.
    std::vector<QuestionItem> items{};
    /// Parts under the paragraphs and the items: paragraphs in the secondary
    /// colour, callouts and boxes, in order. Empty leaves the question laid
    /// out as it was before the parts existed.
    std::vector<QuestionPart> parts{};
    std::vector<QuestionButton> buttons{}; ///< 1 to most_question_buttons, left to right
    int32_t cancel_button{};               ///< the button Escape and N answer
    int32_t primary_button{};              ///< the button Y answers
    /// Why something it asked for failed, drawn in amber under the text;
    /// empty for none.
    std::string failure{};
    /// A bar under the text, 0 to question_progress_whole filled; -1 for none.
    int32_t progress{-1};
    /// The bar is drawn paused, its fill in the lock colour: work the player
    /// or a match has paused.
    bool progress_paused{};
    ControlId hovered{no_control}; ///< the button under the pointer
    ControlId pressed{no_control}; ///< the button a held press is on
    /// The button the keys mark, which Enter and Space answer while the ring shows.
    ControlId marked{};
    /// The marked button wears the focus ring. A question a screen opens sets
    /// this false until a key shows the ring. A question drawn on its own
    /// keeps it. A pointer move does not clear it: the marked button keeps
    /// the keys (pointer_hid_ring).
    bool focus_shown{true};
    /// The pointer has hidden the ring. The marked button still takes the
    /// keys. Only the drawing reads this.
    bool pointer_hid_ring{};
    /// The columns a finger's held press was moved by to reach the button it
    /// took (question_finger_down); its moves and its release are moved as far.
    int32_t finger_shift_x{};
    int32_t finger_shift_y{}; ///< the rows, as finger_shift_x
    /// The size class it is laid out at, as a notice's (Notice::size_class).
    SizeClass size_class{SizeClass::compact};
    /// Its name to automation, which its controls' names start with: a word
    /// of a-z, 0-9 and hyphens; any other is question_word. Nothing draws it.
    std::string word{question_word};
};

/// What an event on a question asks of its host.
enum class QuestionAction : uint8_t {
    none,     ///< nothing
    redraw,   ///< only its look changed: a hover, a press or the mark
    answered, ///< a button was pressed: QuestionAnswer::button says which
};

/// What an event on a question did.
struct QuestionAnswer {
    QuestionAction action{QuestionAction::none}; ///< what the host does
    int32_t button{-1};                          ///< the button answered, from 0; -1 when none was
};

/// One line of a notice's or a question's text, placed.
struct PlacedLine {
    std::string text{}; ///< the line, UTF-8, as its paragraph gave it
    bool path{};        ///< drawn in the regular font, as a path
    bool failure{};     ///< drawn in amber: the failure's line
    Rect rect{};        ///< the line's box, in points from the box's top left corner
    bool lead{};        ///< drawn in the regular font in the text colour: a question's lead
};

/// A notice, placed, in points from its top left corner.
struct PlacedNotice {
    int32_t height{};                ///< the notice's height
    Rect title{};                    ///< the title's place in the header
    std::vector<PlacedLine> lines{}; ///< the lines that fit, top to bottom
    int32_t footer_rule{};           ///< the row of the line over the footer
    Rect open_button{};              ///< the button that opens the folder
    Rect ok_button{};                ///< OK, at the footer's right
};

/// One question item, placed, in points from the question's top left corner.
struct PlacedQuestionItem {
    Rect badge{};        ///< the 20-point badge
    BadgeLook look{};    ///< what the badge draws
    Rect text{};         ///< the name and aside, the small font centred on the badge
    std::string shown{}; ///< the line as it fits, the name then the aside
    /// The bytes of shown that are the name. The rest is the aside. When the
    /// cut lands inside the name, this is the whole shown line, ellipsis included.
    std::size_t text_bytes{};
};

/// One line of a question's part, placed: a paragraph's, a callout's or a box's.
struct PlacedPartLine {
    std::string text{}; ///< the line, UTF-8, as its part gave it
    Rect rect{};        ///< the line's box, in points from the question's top left corner
    LineMark mark{LineMark::none}; ///< the mark at its start; only a box line's first line has one
    Rect mark_rect{};              ///< where the mark is drawn; empty for none
    Colour colour{};               ///< the text's colour
};

/// A question's part, placed.
struct PlacedPart {
    PartKind kind{PartKind::text};     ///< what it is
    CalloutTone tone{CalloutTone::ok}; ///< a callout's tone
    Rect rect{};                       ///< its whole place; a callout's tinted box
    Rect mark{};                       ///< a callout's mark; empty for the other kinds
    std::vector<Rect> boxes{};         ///< each box's place, left to right
    /// Each box's heading and its place, beside boxes; an empty text draws none.
    std::vector<std::pair<std::string, Rect>> headings{};
    std::vector<PlacedPartLine> lines{}; ///< every line it draws, top to bottom
};

/// A question, placed, in points from its top left corner.
struct PlacedQuestion {
    int32_t width{};                 ///< the question's width, sized to its words
    int32_t height{};                ///< the question's height
    Rect title{};                    ///< the title's place in the header
    std::vector<PlacedLine> lines{}; ///< the lines that fit, top to bottom
    bool cut{};                      ///< a line of its text, an item, a part or its bar did not fit
    Rect bar{};                      ///< the progress bar; empty for none
    int32_t footer_rule{};           ///< the row of the line over the footer
    std::vector<Rect> buttons{};     ///< its buttons, left to right
    /// The items that fit, under the paragraphs and above the failure. Empty
    /// when the question has none.
    std::vector<PlacedQuestionItem> items{};
    /// The parts that fit whole, under the items and above the failure.
    /// Empty when the question has none.
    std::vector<PlacedPart> parts{};
};

/// Places a notice at its size class (Notice::size_class): its text wrapped
/// under the header at the class's width, paths in the regular font broken
/// at their separators and the rest in the small font, a new line starting a
/// line and the rest broken between words, paragraph_gap rows between
/// paragraphs and the failure last; its height from its text, from the
/// class's least to its greatest height, a line that height cuts left out;
/// and OK at the footer's right, with the open button before it when the
/// notice has an open caption.
///
/// @param notice the notice
/// @param regular a text's width in the regular font
/// @param small a text's width in the small font
/// @return the placed notice
[[nodiscard]] PlacedNotice
place_notice(const Notice& notice, const Measure& regular, const Measure& small);

/// Places a notice in its fonts, or at estimated widths without them.
///
/// @param notice the notice
/// @param fonts the fonts it is drawn in; null to estimate widths (estimated_width)
/// @return the placed notice
[[nodiscard]] PlacedNotice place_notice(const Notice& notice, const Fonts* fonts);

/// Returns a question's buttons' places, right-aligned in the footer of a box
/// of a height and as wide as its words (at the estimate for its text), as
/// Settings places its buttons: two of the class's spaces apart, each the
/// class's control height and as wide as its caption in the regular font
/// with two spaces either side, at least twice the control height; a first
/// button marked quiet stands alone at the footer's left. A caption counts as
/// the wider of its estimated_width and its width in the regular font, so a
/// caption the font draws wider than the estimate keeps the padding, and one
/// it draws narrower keeps the place the estimate gives it. A row wider than
/// the room between the box's paddings, less a quiet button's place, is
/// narrowed, its widest buttons first, until it fits, none below
/// button_width. Where that would leave a caption less than a space either
/// side, the buttons keep their widths and those that do not fit beside the
/// last stand in a row above, a control and a space higher. Buttons past most_question_buttons are not placed.
///
/// @param question the question
/// @param height the question's height
/// @param caption a caption's width in the regular font
/// @return the buttons' rectangles, left to right
[[nodiscard]] std::vector<Rect>
question_button_rects(const Question& question, int32_t height, const Measure& caption);

/// Returns a question's buttons' places in its fonts, or at estimated widths
/// without them. A press is tested on these places, so the pointer and finger
/// functions below take the fonts the question is drawn in, and a press lands
/// where a button is drawn.
///
/// @param question the question
/// @param height the question's height
/// @param fonts the fonts it is drawn in; null to estimate widths (estimated_width)
/// @return the buttons' rectangles, left to right
[[nodiscard]] std::vector<Rect>
question_button_rects(const Question& question, int32_t height, const Fonts* fonts = nullptr);

/// Places a question: as wide as its words on one line or its buttons in a
/// row, with the class's window padding either side, and with a second word
/// at least as wide as its header's words, from half the class's notice width
/// to that width. Its header is Compact's band at Compact and Kit 2's window
/// header at Regular and Large, and its text starts as far under it as a
/// notice's under its own. The lead comes first, wrapped in the regular font,
/// paragraph_gap rows over the paragraphs; then its text as a notice's at
/// that width, then
/// its items when it has any (one a line, a 20-point badge, a gap and the
/// name with the aside, cut with the kit's ellipsis), then its parts in
/// order, paragraph_gap rows apart (a paragraph wrapped in the small font; a
/// callout, its mark and its text wrapped in a tinted box; one box across or
/// two side by side, each a heading and its lines, a line's mark before it
/// and its text wrapped under itself), the failure under them, its progress
/// bar paragraph_gap rows under that. Its height is that text and a footer
/// the class's control height tall with a space above and below it (the
/// window footer at Regular and Large), taller by a row where its buttons take
/// a second one, with no least height, and at most the
/// class's greatest. Its buttons are Settings' (question_button_rects). With
/// no items and no parts the text and the
/// bar are placed as before. A line, an item or a bar the height cuts is
/// left out, and found cut; so is a part the height cuts any of.
///
/// @param question the question
/// @param regular a text's width in the regular font
/// @param small a text's width in the small font
/// @return the placed question
[[nodiscard]] PlacedQuestion
place_question(const Question& question, const Measure& regular, const Measure& small);

/// Returns the row a question's content starts at, under its header.
///
/// @param size_class the question's class
/// @return the row, in points from the question's top
[[nodiscard]] int32_t question_content_top(SizeClass size_class) noexcept;

/// Places a question's window round content its screen draws itself, such as
/// text fields: the class's notice width, the title, the footer and the
/// buttons, as a question has them. Its lines, items and parts are not placed.
///
/// @param question the title, the buttons and the size class
/// @param content_bottom the row under the content
/// @param fonts the fonts it is drawn in; null to estimate widths
/// @return the placed window
[[nodiscard]] PlacedQuestion
place_question_window(const Question& question, int32_t content_bottom, const Fonts* fonts);

/// Appends a question's window without its content: the face, the header and
/// the footer. The screen appends the content, the buttons and the edge.
///
/// @param[in,out] list the display list
/// @param question the title and the size class
/// @param placed its window (place_question_window)
/// @param fonts the fonts it is drawn in; null to estimate widths
void add_question_window(
    DisplayList& list, const Question& question, const PlacedQuestion& placed, const Fonts* fonts
);

/// Places a question in its fonts, or at estimated widths without them.
///
/// @param question the question
/// @param fonts the fonts it is drawn in; null to estimate widths (estimated_width)
/// @return the placed question
[[nodiscard]] PlacedQuestion place_question(const Question& question, const Fonts* fonts);

/// Returns the word a notice is named by to automation.
///
/// @param notice the notice
/// @return its word when that is a word of a-z, 0-9 and hyphens; else notice_word
[[nodiscard]] std::string_view notice_word_of(const Notice& notice) noexcept;

/// Returns the word a question is named by to automation.
///
/// @param question the question
/// @return its word when that is a word of a-z, 0-9 and hyphens; else question_word
[[nodiscard]] std::string_view question_word_of(const Question& question) noexcept;

/// Returns a notice's text as it is shown: the caller's look-up of a text in
/// the language shown. The kit never looks a text up itself.
using LookUp = std::function<std::string_view(std::string_view)>;

/// Returns a notice's display list: its face, its header with the title, its
/// lines, its footer band, the open button and OK each followed by the focus
/// ring when the keys mark it, and its edge, in that order. Its controls are
/// OK and, when open_caption is not empty, the open button, tested in that
/// order and named <word>.ok and <word>.open (its sound word, notice_word_of),
/// then its text. Tab goes left to right, the open button then OK, or OK
/// alone when there is no open button. Its text is the control notice_body,
/// named <word>.body, of kind area, neither enabled nor focusable, so that no
/// press, finger or key reaches it: it lies over the title and the lines that
/// fit, and its text is the title, the paragraphs and the failure, when there
/// is one, one a line, as shown.
///
/// @param notice the notice
/// @param fonts the fonts it is drawn in; null to estimate widths
/// @param look_up how the title, the lines and the captions are shown; unset shows them as given
/// @return the display list, in points from the notice's top left corner
[[nodiscard]] DisplayList
notice_list(const Notice& notice, const Fonts* fonts, const LookUp& look_up = {});

/// Returns a question's display list: its face, its header with the title
/// and the second word, its lines, its items' badges and text, its parts (a
/// callout's tinted box and its mark as an icon, a box's face, its heading,
/// each line's mark as an icon and its text, a code's frame and its text), its footer band and the band's
/// fill under its whole footer, its progress bar,
/// each button left to right followed by the focus ring when the keys mark
/// it, and its edge, in that order. Its controls are its buttons, numbered,
/// tested and in Tab order left to right, each named <word>.<id> (its sound
/// word, question_word_of), or <word>.button-1 to <word>.button-3 by its
/// place from the left when its id is empty or not a word of a-z, 0-9 and
/// hyphens; then its text, as a notice's is (notice_list), named <word>.body;
/// then its code, when it has one, named <word>.code, which takes no press.
/// That text starts with the title, the second word after it, and the lead
/// before the paragraphs. It lists each item's name and aside, one line, after the paragraphs,
/// then each part's lines, a box's heading first, and the failure last. With
/// no items and no parts the list is the one it was.
///
/// @param question the question
/// @param fonts the fonts it is drawn in; null to estimate widths
/// @return the display list, in points from the question's top left corner
[[nodiscard]] DisplayList question_list(const Question& question, const Fonts* fonts);

/// Moves the pointer over a notice: the button under it lights, and the
/// ring hides. The marked button keeps the keys. While a press is held,
/// the point is moved by the finger's shift first. An opening focus, whose
/// ring is already hidden, is left for its key table.
///
/// @param[in,out] notice the notice
/// @param at the pointer, in points from the notice's top left corner
/// @param height the notice's height (PlacedNotice::height)
/// @return NoticeAction::redraw when the look changed, else none
[[nodiscard]] NoticeAction notice_pointer_move(Notice& notice, Point at, int32_t height);

/// Presses the pointer's button on a notice: a press on a button holds it;
/// anywhere else it does nothing.
///
/// @param[in,out] notice the notice
/// @param at the pointer, in points from the notice's top left corner
/// @param height the notice's height
/// @return NoticeAction::redraw when a button is held, else none
[[nodiscard]] NoticeAction notice_pointer_down(Notice& notice, Point at, int32_t height);

/// Presses a notice with a finger: as notice_pointer_down at the point reach
/// gives, OK tried before the open button. The press's moves and its release
/// are then moved as far as the press was, so a release where the finger
/// landed presses the button it took.
///
/// @param[in,out] notice the notice
/// @param finger the finger, in points from the notice's top left corner
/// @param height the notice's height
/// @param reach how far a button may lie from the finger, in points
/// @return NoticeAction::redraw when a button is held, else none
[[nodiscard]] NoticeAction
notice_finger_down(Notice& notice, Point finger, int32_t height, int32_t reach);

/// Releases the pointer's button on a notice: a release over the button the
/// press held presses it, OK closing the notice and the other asking for the
/// folder. A release elsewhere only redraws.
///
/// @param[in,out] notice the notice
/// @param at the pointer, in points from the notice's top left corner
/// @param height the notice's height
/// @return what the release asks of the host
[[nodiscard]] NoticeAction notice_pointer_up(Notice& notice, Point at, int32_t height);

/// Takes a key on a notice: Enter and Escape close it, Space presses the
/// marked button, and Left, Right, Up, Down, Tab and Shift+Tab move the mark
/// to the other button. With no open caption the mark stays on OK, and those
/// keys do nothing. Any other key does nothing.
///
/// @param[in,out] notice the notice
/// @param key the key
/// @return what the key asks of the host
[[nodiscard]] NoticeAction notice_key(Notice& notice, Key key);

/// Takes a key on a notice under the screen focus model.
///
/// While the ring is hidden, Tab and Shift+Tab move the mark and show the
/// ring, Up shows it on the last button and Down, Left, Right and Space on
/// the first. Enter and Escape do what notice_key does. While the ring
/// shows, the keys do what notice_key does, and Enter presses the marked
/// button and hides the ring. A pointer move hides the ring without
/// clearing that: the next key still acts on the marked button, and the
/// ring shows again there.
///
/// @param[in,out] notice the notice
/// @param key the key
/// @return what the key asks of the host
[[nodiscard]] NoticeAction notice_model_key(Notice& notice, Key key);

/// Moves the pointer over a question: the button under it lights, and the
/// ring hides. The marked button keeps the keys. While a press is held,
/// the point is moved by the finger's shift first. An opening focus, whose
/// ring is already hidden, is left for its key table.
///
/// @param[in,out] question the question
/// @param at the pointer, in points from the question's top left corner
/// @param height the question's height (PlacedQuestion::height)
/// @param fonts the fonts it is drawn in, which place its buttons
///        (question_button_rects); null to estimate widths
/// @return a redraw when the look changed
[[nodiscard]] QuestionAnswer
question_pointer_move(Question& question, Point at, int32_t height, const Fonts* fonts = nullptr);

/// Presses the pointer's button on a question: a press on a button holds it.
///
/// @param[in,out] question the question
/// @param at the pointer, in points from the question's top left corner
/// @param height the question's height
/// @param fonts the fonts it is drawn in; null to estimate widths
/// @return a redraw when a button is held
[[nodiscard]] QuestionAnswer
question_pointer_down(Question& question, Point at, int32_t height, const Fonts* fonts = nullptr);

/// Presses a question with a finger: as question_pointer_down at the point
/// reach gives, the buttons tried left to right. The press's moves and its
/// release are moved as far as the press was.
///
/// @param[in,out] question the question
/// @param finger the finger, in points from the question's top left corner
/// @param height the question's height
/// @param reach how far a button may lie from the finger, in points
/// @param fonts the fonts it is drawn in; null to estimate widths
/// @return a redraw when a button is held
[[nodiscard]] QuestionAnswer question_finger_down(
    Question& question, Point finger, int32_t height, int32_t reach, const Fonts* fonts = nullptr
);

/// Releases the pointer's button on a question: a release over the button
/// the press held answers it.
///
/// @param[in,out] question the question
/// @param at the pointer, in points from the question's top left corner
/// @param height the question's height
/// @param fonts the fonts it is drawn in; null to estimate widths
/// @return the answer, or a redraw
[[nodiscard]] QuestionAnswer
question_pointer_up(Question& question, Point at, int32_t height, const Fonts* fonts = nullptr);

/// Takes a key on a question: Enter and Space answer the marked button,
/// Escape and No the cancel button, Yes the primary button; Left, Up and
/// Shift+Tab mark the button before, Right, Down and Tab the one after,
/// round to the other end. Any other key does nothing, and so does every key
/// on a question without buttons.
///
/// @param[in,out] question the question
/// @param key the key
/// @return the answer, a redraw, or nothing for a key it does not take
[[nodiscard]] QuestionAnswer question_key(Question& question, Key key);

/// Takes a key on a question under the screen focus model.
///
/// While the ring is hidden, Tab and Shift+Tab move the mark and show the
/// ring, Up shows it on the last button and Down, Left, Right and Space on
/// the first. Enter, Escape, Yes and No do what question_key does. While
/// the ring shows, the keys do what question_key does, and Enter answers
/// the marked button and hides the ring. A pointer move hides the ring
/// without clearing that: the next key still acts on the marked button,
/// and the ring shows again there.
///
/// @param[in,out] question the question
/// @param key the key
/// @return the answer, a redraw, or nothing for a key it does not take
[[nodiscard]] QuestionAnswer question_model_key(Question& question, Key key);

/// Draws a notice at the canvas's origin: the window's face, its header with
/// the header mark and the title in the regular font, the text in the text
/// colour with paths in the regular font, the failure in amber, the footer
/// band with the open button as a plain button and OK as an accent one, the
/// marked one ringed, and the window's edge. It is placed in the canvas's
/// fonts, or at estimated widths without them.
///
/// @param canvas where it is drawn; its icon is the header mark's
/// @param notice the notice
/// @param look_up how the title, the lines and the captions are shown; unset shows them as given
void draw_notice(const Canvas& canvas, const Notice& notice, const LookUp& look_up = {});

/// Draws a question at the canvas's origin in a notice's look: its header
/// with the title and the second word, its lead and its text, its items and
/// parts, the failure in amber, its progress bar, its footer band across the
/// whole footer, and its buttons in the footer, Settings' buttons with their
/// captions in the regular font: an accent one as OK looks, a danger one
/// outlined in red, a quiet one as a caption at the left and the others
/// plain, the marked one ringed. Its texts are drawn as given.
///
/// @param canvas where it is drawn; its icon is the header mark's
/// @param question the question
void draw_question(const Canvas& canvas, const Question& question);

/// Draws a progress bar: a rounded track of the selected surface, filled
/// in the accent, or in amber while the work is paused, from its left as
/// far as done is of whole, rounded down, the fill rounded as the track is.
/// done is held to 0 to whole. A whole of 0 or less, or an empty rectangle,
/// fills nothing; an empty rectangle draws nothing at all.
///
/// @param canvas where it is drawn
/// @param bar the bar
/// @param done how far it has come
/// @param whole the whole
/// @param paused true while the work is paused
void draw_progress(
    const Canvas& canvas, const Rect& bar, int32_t done, int32_t whole, bool paused = false
);

/// Appends a progress bar. It adds no control.
///
/// @param[in,out] list the display list
/// @param bar the bar
/// @param done how far it has come
/// @param whole the whole
/// @param paused true while the work is paused
void add_progress(
    DisplayList& list, const Rect& bar, int32_t done, int32_t whole, bool paused = false
);

/// The word a work dialog is named by. Its text's control is `<word>.body`.
inline constexpr std::string_view work_dialog_word = "progress";

/// The spinner's side, in points, when a work dialog does not know how far
/// the work has come.
inline constexpr int32_t work_spinner_side = 28;

/// One work dialog: a notice's panel and header, one line, and either a
/// progress bar or a spinner. It has no buttons. Its texts are given
/// finished and drawn as given.
struct WorkDialog {
    std::string title{}; ///< the header's title, as given
    std::string line{};  ///< the one line under the header, as given
    /// A bar under the line, 0 to question_progress_whole filled. -1 draws
    /// the spinner instead (work_spinner_side).
    int32_t progress{-1};
    /// Which of the spinner's eight places is brightest (draw_spinner).
    /// Ignored while a bar is shown.
    uint32_t turn{};
    /// The size class it is laid out at, as a notice's (Notice::size_class).
    SizeClass size_class{SizeClass::compact};
};

/// A work dialog, placed, in points from its top left corner.
struct PlacedWorkDialog {
    int32_t height{};  ///< the dialog's height
    Rect title{};      ///< the title's place in the header
    PlacedLine line{}; ///< the one line
    Rect bar{};        ///< the progress bar; empty when the spinner is shown
    Rect spinner{};    ///< the spinner; empty when the bar is shown
};

/// Places a work dialog at its size class: the title in the header, the line
/// fitted to one row under it, and the bar or the spinner just under that
/// line. Its height is that content plus the gap under the text and the
/// edge, and no taller than the class's greatest notice height.
///
/// @param dialog the dialog
/// @param measure a text's width in the small font
/// @return the placed dialog
[[nodiscard]] PlacedWorkDialog place_work_dialog(const WorkDialog& dialog, const Measure& measure);

/// Places a work dialog in its fonts, or at estimated widths without them.
///
/// @param dialog the dialog
/// @param fonts the fonts it is drawn in; null to estimate widths (estimated_width)
/// @return the placed dialog
[[nodiscard]] PlacedWorkDialog place_work_dialog(const WorkDialog& dialog, const Fonts* fonts);

/// Returns a work dialog's display list: the window's face, its header, the
/// line, the bar when the amount is known, and the window's edge. The text
/// is one control, `<progress>.body` unless the word changes, of kind area,
/// neither enabled nor focusable. The Tab order is empty. The spinner is
/// not a role of the list: draw_work_dialog draws it. No button is added.
///
/// @param dialog the dialog
/// @param fonts the fonts it is placed in; null to estimate widths
/// @return the display list
[[nodiscard]] DisplayList work_dialog_list(const WorkDialog& dialog, const Fonts* fonts);

/// Draws a work dialog at the canvas's origin: the window's face, its header
/// with the header mark and the title, the line in the small font, the
/// progress bar or the spinner, and the window's edge. It has no footer and
/// no buttons. The spinner is drawn directly (draw_spinner), not as a role.
///
/// @param canvas where it is drawn; its icon is the header mark's
/// @param dialog the dialog
void draw_work_dialog(const Canvas& canvas, const WorkDialog& dialog);

/// The word the update pill is named by to automation.
inline constexpr std::string_view update_pill_word = "update-pill";
/// The update pill itself, which opens where its state is told in full.
inline constexpr ControlId update_pill_body = 0;
/// The update pill's small button.
inline constexpr ControlId update_pill_button = 1;

/// The mark at an update pill's start.
enum class UpdatePillIcon : uint8_t {
    download,  ///< a download arrow in the information blue: a download under way
    paused,    ///< two bars in the lock colour: a download paused
    ready,     ///< a circled check in the secondary text colour: ready, nothing scheduled
    scheduled, ///< a circled check in the accent: it installs when the player quits
    problem,   ///< a warning in the lock colour: something stopped
};

/// The update pill: the update centre's state in short, on the main menu, a
/// thin bar under the words while a download is under way, and one small
/// button. Its texts are given finished and drawn as given.
struct UpdatePill {
    UpdatePillIcon icon{UpdatePillIcon::download}; ///< the mark at its start
    std::string text{};                            ///< the state in short, such as "0.8.8 · 41%"
    int32_t percent{-1};                           ///< the bar, 0 to 100; -1 draws none
    bool paused{};                                 ///< the bar is drawn paused, in the lock colour
    std::string caption{}; ///< the small button's caption; empty draws no button
    /// The button's name to automation: a word of a-z, 0-9 and hyphens; any
    /// other names it by its place. Nothing draws it.
    std::string button_id{};
    ControlId hovered{no_control}; ///< the control under the pointer
    ControlId pressed{no_control}; ///< the control a held press is on
    /// The size class it is laid out at: its height and fonts' room are the class's.
    SizeClass size_class{SizeClass::compact};
};

/// An update pill, placed, in points from its top left corner.
struct PlacedUpdatePill {
    int32_t width{};  ///< the pill's width
    int32_t height{}; ///< the pill's height
    Rect icon{};      ///< the mark
    Rect text{};      ///< the words
    Rect bar{};       ///< the bar under the words; empty for none
    Rect button{};    ///< the small button; empty for none
};

/// What the pointer did on an update pill.
enum class PillPointer : uint8_t {
    move,    ///< it moved
    press,   ///< its button went down
    release, ///< its button came up
};

/// What an event on an update pill asks of its host.
enum class UpdatePillAction : uint8_t {
    none,    ///< nothing
    redraw,  ///< only its look changed
    opened,  ///< a press on the pill, off its button, was released over it
    pressed, ///< a press on its button was released over it
};

/// Places an update pill at its size class: the mark, the words in the small
/// font as wide as they are, the bar under them while it has one, and the
/// button at its right, the pill rounded as a pill is.
///
/// @param pill the pill
/// @param small a text's width in the small font
/// @return the placed pill
[[nodiscard]] PlacedUpdatePill place_update_pill(const UpdatePill& pill, const Measure& small);

/// Places an update pill in its fonts, or at estimated widths without them.
///
/// @param pill the pill
/// @param fonts the fonts it is drawn in; null to estimate widths
/// @return the placed pill
[[nodiscard]] PlacedUpdatePill place_update_pill(const UpdatePill& pill, const Fonts* fonts);

/// Returns an update pill's display list: its face, its mark as an icon, its
/// words, its bar and its button. Its controls are the button, named
/// update-pill.<button id>, tested first, and the pill itself,
/// update-pill.open, of kind area, whose text is the pill's words.
///
/// @param pill the pill
/// @param fonts the fonts it is drawn in; null to estimate widths
/// @return the display list, in points from the pill's top left corner
[[nodiscard]] DisplayList update_pill_list(const UpdatePill& pill, const Fonts* fonts);

/// Draws an update pill at the canvas's origin: a raised face with the
/// strong edge, the mark, the words in the text colour, the bar and the
/// button in the plain look, lit under the pointer.
///
/// @param canvas where it is drawn
/// @param pill the pill
void draw_update_pill(const Canvas& canvas, const UpdatePill& pill);

/// Takes the pointer on an update pill: a move lights what is under it, a
/// press holds it, and a release over what the press held asks for it.
///
/// @param[in,out] pill the pill
/// @param kind what the pointer did
/// @param at the pointer, in points from the pill's top left corner
/// @param fonts the fonts it is drawn in, which place it; null to estimate widths
/// @return what the event asks of the host
[[nodiscard]] UpdatePillAction
update_pill_pointer(UpdatePill& pill, PillPointer kind, Point at, const Fonts* fonts);

} // namespace oa::ui::kit
