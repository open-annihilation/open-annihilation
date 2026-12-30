// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "dialogue_lists.hpp"

#include "dialogue_text.hpp"
#include "oa/kingdoms/ui/frontend.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/multiplayer.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"

#include <algorithm>
#include <iterator>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace oa::kingdoms::ui::screens_multiplayer {
namespace {

using formats::gui::Kind;
using formats::gui::Widget;

constexpr const char* plain_face = "times new roman (100).gaf";
constexpr const char* bold_face = "times new roman (100b).gaf";

/// Rows of a list that is not made of lines, in pixels.
constexpr int32_t row_height = 17;
/// Columns at a list's right edge that its rows leave free.
constexpr int32_t free_columns = 17;

constexpr int32_t left = 1;
constexpr int32_t right = 2;

/// Where wrapped words stand in their row, and the columns they leave free.
constexpr int32_t words_inset = 3;
constexpr int32_t words_margin = 7;

/// Where a counted row's words stand, and the room they leave on both sides.
constexpr int32_t name_inset = 17;
constexpr int32_t name_margins = 34;
/// Where its number stands, from the row's right edge.
constexpr int32_t count_place = 32;
constexpr int32_t count_width = 22;

/// Where a person's pictures stand: from the row's corner, and the second
/// one from the end of the name's room.
constexpr int32_t icon_inset = 3;
constexpr int32_t icon_back = 5;
/// Columns from a line's picture to its words, and rows over a counted row's picture.
constexpr int32_t icon_room = 14;
constexpr int32_t counted_icon_inset = 2;
/// A row's shades end this far before the row does.
constexpr int32_t shade_margin = 8;

/// Returns a colour as the screen files write one.
formats::gui::Colour colour_of(const DialogueColour& colour) {
    formats::gui::Colour made;
    made.kind = 3;
    const int32_t parts[] = {colour.red, colour.green, colour.blue, colour.opacity};
    std::ranges::copy(parts, std::begin(made.component));
    return made;
}

/// Makes the cells of a list's rows.
struct Cells {
    const Widget& box;
    const DialogueList& list;
    const Wording& wording;
    const Session& session;
    /// Columns of a row.
    int32_t width = box.width - free_columns;

    /// Returns the font file of a row's words.
    static std::string face(const DialogueRow& row) {
        return row.font.empty() ? std::string(row.current ? bold_face : plain_face)
                                : std::string(row.font);
    }

    /// Makes one cell with words.
    static Widget words(
        int32_t x, int32_t width, const std::string& text, int32_t alignment, const DialogueRow& row
    ) {
        Widget w;
        w.kind = Kind::static_widget;
        w.x = x;
        w.width = width;
        w.height = row_height;
        w.state_count = 1;
        w.font.name.text = face(row);
        if (row.colour)
            w.text_colour = colour_of(*row.colour);
        gui::panel::caption(w, text, alignment);
        return w;
    }

    /// Returns the start of a row's words that fits beside what follows them.
    [[nodiscard]] std::string
    cut(const std::string& text, int32_t room, const DialogueRow& row) const {
        if (!session.text_width)
            return text;
        const auto font = face(row);
        return fitting_start(text, room, [&](const std::string& part) {
            return session.text_width(font.c_str(), part);
        });
    }

    /// Makes a person's name. One too wide for its room is drawn whole in it, not cut,
    /// unless it has more letters than a player's name may have.
    [[nodiscard]] Widget name(const std::string& text, int32_t room, const DialogueRow& row) const {
        const int32_t x = box.x + name_inset;
        const std::string shown = cut(text, room - icon_back, row);
        const auto letters = std::ranges::count_if(text, [](char byte) {
            return (static_cast<unsigned char>(byte) & 0xc0U) != 0x80U;
        });
        if (shown == text || std::cmp_greater(letters, multiplayer::host_player_limit))
            return words(x, room, shown, left, row);
        return words(x, room - icon_back, text, left | text::fonts::caption_whole, row);
    }

    /// Makes a shade, or an empty cell in its place.
    [[nodiscard]] Widget shade(const std::optional<DialogueColour>& colour) const {
        Widget w;
        w.kind = colour ? Kind::framed_window : Kind::static_widget;
        w.fill_client = 1;
        w.x = box.x;
        w.width = width - shade_margin;
        w.height = row_height;
        if (colour)
            w.colour = colour_of(*colour);
        return w;
    }

    /// Makes a picture, or an empty cell in its place.
    [[nodiscard]] Widget icon(int32_t x, const DialogueIcon& shown, int32_t y = icon_inset) const {
        Widget w;
        w.kind = Kind::static_widget;
        w.x = x;
        w.y = y;
        w.height = row_height - icon_inset;
        const int32_t count =
            !shown.file.empty() && session.picture_frames ? session.picture_frames(shown) : 0;
        if (count <= 0)
            return w;
        w.kind = Kind::button;
        auto& named = w.frames.emplace_back();
        named.gaf.text = shown.file;
        named.sequence.text = shown.sequence;
        named.frame = std::clamp(shown.frame, 0, count - 1);
        return w;
    }

    /// Breaks words into rows of their own. A row with a picture is not broken.
    [[nodiscard]] std::vector<std::string> broken(const DialogueRow& row, std::string text) const {
        const int32_t room = list.wrap > 0 ? list.wrap : width - words_margin;
        const std::string font = face(row);
        if (!row.before.file.empty())
            return {std::move(text)};
        if (list.hanging.empty())
            return broken(font, room, std::move(text));
        // What a row begins with takes its share of the row, so each is broken by itself.
        std::vector<std::string> made;
        for (;;) {
            auto parts = broken(font, room, text);
            const std::size_t begins = made.empty() ? 0 : list.hanging.size();
            if (parts.size() < 2 || parts.front().size() <= begins) {
                std::ranges::move(parts, std::back_inserter(made));
                return made;
            }
            text.erase(0, parts.front().size());
            text.erase(0, std::min(text.find_first_not_of(" \n"), text.size()));
            made.push_back(std::move(parts.front()));
            if (text.empty())
                return made;
            text.insert(0, list.hanging);
        }
    }

    /// Makes the words of a heading.
    [[nodiscard]] Widget heading(const std::string& text, const DialogueRow& row) const {
        const int32_t room = width - words_margin;
        return words(box.x + words_inset, room, cut(text, room, row), left, row);
    }

    /// Breaks words into rows of a width.
    [[nodiscard]] std::vector<std::string>
    broken(const std::string& font, int32_t room, std::string text) const {
        const bool installed = std::ranges::all_of(text, [](char letter) {
            return static_cast<unsigned char>(letter) < 0x80;
        });
        if (installed || !session.text_width) {
            if (!session.chat_font)
                frontend::not_implemented("list font");
            const auto slot = session.chat_font(font.c_str());
            std::string lines = text;
            // Nothing is broken when a word is wider than the row.
            const int32_t count =
                slot.slot < 0
                    ? 0
                    : text::fonts::break_text(slot.handler, slot.store, room, lines, slot.slot);
            if (count > 0 || !session.text_width) {
                std::vector<std::string> rows;
                std::istringstream parts(lines);
                for (std::string part; std::getline(parts, part);)
                    rows.push_back(std::move(part));
                return rows;
            }
        }
        return wrap_text(text, room, [&](const std::string& part) {
            return session.text_width(font.c_str(), part);
        });
    }

    /// Makes the rows of what somebody says: the name, and the words after it.
    void
    say(const DialogueRow& row,
        const std::string& text,
        std::vector<std::vector<Widget>>& made) const {
        if (list.example.size() != DialogueList::spoken_cells)
            frontend::not_implemented("spoken row");
        Widget name = list.example[0], words = list.example[1];
        if (session.text_width) {
            const int32_t room =
                row.speaker.empty()
                    ? name.width
                    : session.text_width(name.font.name.text.c_str(), row.speaker) + 1;
            words.x += room - name.width;
            words.width += name.width - room;
            name.width = room;
        }
        gui::panel::caption(name, row.speaker);
        for (const auto& part : broken(words.font.name.text, words.width, text)) {
            gui::panel::caption(words, part);
            made.push_back({name, words});
            gui::panel::caption(name, {});
        }
    }

    /// Returns the rows as cells.
    [[nodiscard]] std::vector<std::vector<Widget>> rows() const {
        std::vector<std::vector<Widget>> made;
        const int32_t room = width - name_margins;
        const bool pictures = std::ranges::any_of(list.rows, [](const DialogueRow& row) {
            return !row.before.file.empty();
        });
        for (const auto& row : list.rows) {
            const std::string text = list.translated ? wording(row.text) : row.text;
            switch (list.shape) {
            case DialogueRows::counted: {
                const int32_t inset = row.before.file.empty() ? name_inset : icon_room;
                const int32_t space = row.count.empty() ? room : width - count_place - name_inset;
                made.push_back(
                    {shade(row.shade),
                     shade(row.second_shade),
                     icon(box.x, row.before, counted_icon_inset),
                     row.heading ? heading(text, row)
                                 : words(box.x + inset, room, cut(text, space, row), left, row),
                     words(box.x + width - count_place, count_width, row.count, right, row)}
                );
                break;
            }
            case DialogueRows::pictured: {
                const int32_t space = width - list.words_from;
                const bool fits = session.fits_labels != nullptr && session.fits_labels();
                made.push_back(
                    {words(
                         box.x + list.words_from,
                         space,
                         fits ? text : cut(text, space, row),
                         left,
                         row
                     ),
                     icon(box.x + list.words_from - icon_room, row.before, list.picture_from)}
                );
                break;
            }
            case DialogueRows::spoken:
                say(row, text, made);
                break;
            case DialogueRows::people:
                made.push_back(
                    {shade(row.shade),
                     shade(row.second_shade),
                     icon(box.x + icon_inset, row.before),
                     row.heading ? heading(text, row) : name(text, room, row),
                     icon(box.x + name_inset + room - icon_back, row.after),
                     shade(row.cover)}
                );
                break;
            default: {
                const bool pictured = !row.before.file.empty();
                const int32_t inset = pictured ? row.words_from : words_inset;
                const int32_t space = width - words_margin - (inset - words_inset);
                const auto picture = icon(box.x + inset - icon_room, row.before, row.picture_from);
                for (const auto& part : broken(row, pictured ? cut(text, space, row) : text)) {
                    auto& cells = made.emplace_back();
                    cells.push_back(words(box.x + inset, space, part, left, row));
                    if (pictures)
                        cells.push_back(picture);
                }
                break;
            }
            }
        }
        return made;
    }
};

} // namespace

void fill_list(
    Widget& root,
    std::size_t place,
    const DialogueList& list,
    const Wording& wording,
    const Session& session
) {
    auto& box = root.children[place];
    const int32_t first = box.first_row;
    const bool at_end = box.last_row >= box.item_count - 1;
    const bool lines = list.shape == DialogueRows::lines;
    const bool selects = lines || list.shape == DialogueRows::pictured;
    auto rows =
        lines ? std::vector<std::vector<Widget>>{} : Cells{box, list, wording, session}.rows();
    // A list of names loses none of them, however many files are installed.
    const auto kept =
        lines ? std::max(gui::panel::RowList::usual_limit, static_cast<int32_t>(list.rows.size()))
              : gui::panel::RowList::usual_limit;
    gui::panel::RowList shown(root, place, lines ? list.rows.size() : rows.size(), kept);
    shown.clear();
    if (lines)
        for (const auto& row : list.rows)
            shown.add_line(
                Cells::words(0, 0, {}, left, row), list.translated ? wording(row.text) : row.text
            );
    for (auto& row : rows)
        shown.insert(std::move(row));
    shown.show_from(list.follows && at_end ? shown.list.item_count : first);
    if (selects && list.selected >= 0)
        shown.select(list.selected);
    else
        shown.list.selection = -1;
    shown.display();
}

int32_t dialogue_row_at(
    const Widget& box,
    const DialogueList& list,
    int32_t line,
    const Wording& wording,
    const Session& session
) {
    if (list.shape != DialogueRows::wrapped || line < 0)
        return line;
    const Cells cells{box, list, wording, session};
    auto left_over = static_cast<std::size_t>(line);
    for (std::size_t i = 0; i < list.rows.size(); ++i) {
        const auto& row = list.rows[i];
        const auto parts = cells.broken(row, list.translated ? wording(row.text) : row.text).size();
        if (left_over < parts)
            return static_cast<int32_t>(i);
        left_over -= parts;
    }
    return -1;
}

} // namespace oa::kingdoms::ui::screens_multiplayer
