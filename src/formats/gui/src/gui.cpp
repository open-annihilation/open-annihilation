// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/formats/gui.hpp"

#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::formats::gui {
namespace {

using base::bytes::DecodeCode;
using base::bytes::DecodeError;

constexpr int32_t kInt32Min = std::numeric_limits<int32_t>::min();
constexpr int32_t kInt32Max = std::numeric_limits<int32_t>::max();
/// Digits past this are refused before the value is accumulated.
constexpr int kMaxDigits = 16;

bool whitespace(unsigned char byte) {
    return byte == ' ' || byte == '\t' || byte == '\r' || byte == '\n';
}

bool digit(unsigned char byte) {
    return byte >= '0' && byte <= '9';
}

/// A length of zero on a control name or a grid label has no separator.
/// Every other string discards bytes through the next space, even at length 0.
enum class EmptySpan { bare, separator };

const char* kind_name(Kind kind) {
    switch (kind) {
    case Kind::window:
        return "window";
    case Kind::dialog:
        return "dialog";
    case Kind::panel:
        return "panel";
    case Kind::gadget:
        return "gadget";
    case Kind::button:
        return "button";
    case Kind::check_box:
        return "check_box";
    case Kind::dock_bar:
        return "dock_bar";
    case Kind::edit_box:
        return "edit_box";
    case Kind::grid_box:
        return "grid_box";
    case Kind::group_box:
        return "group_box";
    case Kind::framed_window:
        return "framed_window";
    case Kind::drag_window:
        return "drag_window";
    case Kind::slider:
        return "slider";
    case Kind::plain_button:
        return "plain_button";
    case Kind::scroll_button:
        return "scroll_button";
    case Kind::list_box:
        return "list_box";
    case Kind::progress:
        return "progress";
    case Kind::radio_button:
        return "radio_button";
    case Kind::stage_button:
        return "stage_button";
    case Kind::static_widget:
        return "static_widget";
    case Kind::page_control:
        return "page_control";
    case Kind::single_edit:
        return "single_edit";
    }
    return "window";
}

class Reader {
  public:

    explicit Reader(std::string_view text) : text_(text) {}

    [[nodiscard]] bool ok() const { return code_ == DecodeCode::none; }

    [[nodiscard]] DecodeError error() const { return {code_, offset_, message_, detail_}; }

    /// Skips spaces and returns the offset of the next token.
    [[nodiscard]] std::size_t where() {
        if (ok())
            skip();
        return pos_;
    }

    [[nodiscard]] bool eof() {
        if (!ok())
            return true;
        skip();
        return pos_ >= text_.size();
    }

    void bind_prefix(std::vector<int32_t>* prefix) { prefix_ = prefix; }

    void fail_at(std::size_t at, DecodeCode code, Fault fault, const char* message) {
        if (!ok())
            return;
        code_ = code;
        offset_ = at;
        message_ = message;
        detail_ = static_cast<uint16_t>(fault);
    }

    void fail_token(DecodeCode code, Fault fault, const char* message) {
        fail_at(token_at_, code, fault, message);
    }

    int32_t read_int() {
        if (!ok())
            return 0;
        skip();
        if (pos_ >= text_.size()) {
            fail_at(pos_, DecodeCode::truncated, Fault::not_integer, "expected an integer");
            return 0;
        }
        const std::size_t start = pos_;
        token_at_ = start;
        int sign = 1;
        if (text_[pos_] == '+' || text_[pos_] == '-') {
            if (text_[pos_] == '-')
                sign = -1;
            ++pos_;
        }
        if (pos_ >= text_.size() || !digit(static_cast<unsigned char>(text_[pos_]))) {
            fail_at(start, DecodeCode::malformed, Fault::not_integer, "expected an integer");
            return 0;
        }
        int digits = 0;
        int64_t magnitude = 0;
        while (pos_ < text_.size() && digit(static_cast<unsigned char>(text_[pos_]))) {
            ++digits;
            if (digits > kMaxDigits) {
                fail_at(
                    start,
                    DecodeCode::out_of_range,
                    Fault::not_integer,
                    "integer is outside the range of a 32-bit value"
                );
                return 0;
            }
            magnitude = magnitude * 10 + (text_[pos_] - '0');
            ++pos_;
        }
        if (sign < 0)
            magnitude = -magnitude;
        if (magnitude < kInt32Min || magnitude > kInt32Max) {
            fail_at(
                start,
                DecodeCode::out_of_range,
                Fault::not_integer,
                "integer is outside the range of a 32-bit value"
            );
            return 0;
        }
        const auto value = static_cast<int32_t>(magnitude);
        if (prefix_ != nullptr)
            prefix_->push_back(value);
        return value;
    }

    TextSpan read_span(EmptySpan empty = EmptySpan::separator) {
        const int32_t length = read_int();
        if (!ok())
            return {};
        if (length < 0) {
            fail_token(
                DecodeCode::out_of_range, Fault::negative_length, "string length is negative"
            );
            return {};
        }
        if (length > limit::string_bytes) {
            fail_token(
                DecodeCode::limit_exceeded, Fault::string_limit, "string is longer than the limit"
            );
            return {};
        }
        if (length == 0 && empty == EmptySpan::bare)
            return {};
        // Discard every byte through the next space, then take `length` bytes.
        while (pos_ < text_.size() && text_[pos_] != ' ')
            ++pos_;
        if (pos_ >= text_.size()) {
            fail_at(
                pos_,
                DecodeCode::truncated,
                Fault::string_truncated,
                "string runs past the end of the file"
            );
            return {};
        }
        ++pos_;
        if (static_cast<std::size_t>(length) > text_.size() - pos_) {
            fail_at(
                pos_,
                DecodeCode::truncated,
                Fault::string_truncated,
                "string runs past the end of the file"
            );
            return {};
        }
        std::string payload(text_.substr(pos_, static_cast<std::size_t>(length)));
        pos_ += static_cast<std::size_t>(length);
        // A length of zero takes no bytes, so the next token follows the space
        // just discarded. A longer string that stops before whitespace has
        // ended inside its token, unless its last byte was the whitespace.
        if (length > 0 && pos_ < text_.size() &&
            !whitespace(static_cast<unsigned char>(text_[pos_])) &&
            !whitespace(static_cast<unsigned char>(payload.back()))) {
            fail_at(
                pos_, DecodeCode::malformed, Fault::mid_token, "string length stops inside a token"
            );
            return {};
        }
        return TextSpan{length, std::move(payload)};
    }

    bool count_ok(int32_t count, int32_t cap, Fault fault, const char* over, const char* negative) {
        if (!ok())
            return false;
        if (count < 0) {
            fail_token(DecodeCode::out_of_range, fault, negative);
            return false;
        }
        if (count > cap) {
            fail_token(DecodeCode::limit_exceeded, fault, over);
            return false;
        }
        return true;
    }

  private:

    void skip() {
        while (pos_ < text_.size() && whitespace(static_cast<unsigned char>(text_[pos_])))
            ++pos_;
    }

    std::string_view text_;
    std::size_t pos_ = 0;
    std::size_t token_at_ = 0;
    DecodeCode code_ = DecodeCode::none;
    uint64_t offset_ = 0;
    const char* message_ = "";
    uint16_t detail_ = 0;
    std::vector<int32_t>* prefix_ = nullptr;
};

struct PrefixBind {
    Reader& reader;

    explicit PrefixBind(Reader& reader, std::vector<int32_t>& prefix) : reader(reader) {
        reader.bind_prefix(&prefix);
    }

    ~PrefixBind() { reader.bind_prefix(nullptr); }

    PrefixBind(const PrefixBind&) = delete;
    PrefixBind& operator=(const PrefixBind&) = delete;
};

Colour read_colour(Reader& reader) {
    Colour colour;
    colour.kind = reader.read_int();
    if (!reader.ok())
        return colour;
    if (colour.kind != 3) {
        reader.fail_token(DecodeCode::malformed, Fault::colour_kind, "colour record kind is not 3");
        return colour;
    }
    for (int32_t& component : colour.component)
        component = reader.read_int();
    return colour;
}

Frame read_frame(Reader& reader) {
    Frame frame;
    frame.kind = reader.read_int();
    frame.gaf = reader.read_span();
    frame.sequence = reader.read_span();
    frame.frame = reader.read_int();
    frame.flag = reader.read_int();
    return frame;
}

Named read_named(Reader& reader) {
    Named named;
    named.kind = reader.read_int();
    named.name = reader.read_span();
    return named;
}

Caption read_caption(Reader& reader) {
    Caption caption;
    caption.kind = reader.read_int();
    if (reader.ok() && caption.kind >= 2)
        caption.alignment = reader.read_int();
    caption.text = reader.read_span();
    return caption;
}

void hot_keys(const std::string& text, std::string& enter, std::string& escape) {
    std::vector<std::string_view> parts;
    std::size_t start = 0;
    for (std::size_t index = 0; index <= text.size(); ++index) {
        if (index == text.size() || text[index] == '#') {
            parts.emplace_back(text.data() + start, index - start);
            start = index + 1;
        }
    }
    bool seen_enter = false;
    bool seen_escape = false;
    for (std::size_t index = 0; index + 1 < parts.size(); ++index) {
        std::string key(parts[index]);
        for (char& character : key) {
            if (character >= 'A' && character <= 'Z')
                character = static_cast<char>(character - 'A' + 'a');
        }
        if (key == "enter" && !seen_enter) {
            enter.assign(parts[index + 1]);
            seen_enter = true;
        } else if (key == "esc" && !seen_escape) {
            escape.assign(parts[index + 1]);
            seen_escape = true;
        }
    }
}

void read_grid(Reader& reader, Widget& widget) {
    widget.format_version = reader.read_int();
    widget.cell_width = reader.read_int();
    widget.cell_height = reader.read_int();
    const int32_t count = reader.read_int();
    if (!reader.count_ok(
            count,
            limit::cells,
            Fault::cell_limit,
            "cell count is over the limit",
            "cell count is negative"
        ))
        return;
    widget.cells.reserve(static_cast<std::size_t>(count));
    for (int32_t index = 0; index < count; ++index) {
        GridCell cell;
        cell.label = reader.read_span(EmptySpan::bare);
        cell.value = reader.read_int();
        for (Frame& frame : cell.frame)
            frame = read_frame(reader);
        if (!reader.ok())
            return;
        widget.cells.push_back(std::move(cell));
    }
    widget.row_count = reader.read_int();
    widget.column_count = reader.read_int();
    widget.saved_span = reader.read_int();
    widget.grid_frame = read_frame(reader);
    for (Named& sound : widget.grid_sound)
        sound = read_named(reader);
    widget.gadget_version = reader.read_int();
}

void read_page(Reader& reader, Widget& widget) {
    widget.spare = reader.read_int();
    widget.page = reader.read_int();
    const int32_t count = reader.read_int();
    if (!reader.count_ok(
            count,
            limit::page_links,
            Fault::page_limit,
            "page link count is over the limit",
            "page link count is negative"
        ))
        return;
    widget.links.reserve(static_cast<std::size_t>(count));
    for (int32_t index = 0; index < count; ++index) {
        PageLink link;
        link.first = reader.read_int();
        link.second = reader.read_int();
        if (!reader.ok())
            return;
        widget.links.push_back(link);
    }
    widget.panel_version = reader.read_int();
}

void read_preamble(Reader& reader, Widget& widget) {
    switch (widget.kind) {
    case Kind::window:
        break;
    case Kind::dialog:
    case Kind::panel:
    case Kind::gadget:
        widget.format_version = reader.read_int();
        break;
    case Kind::button:
    case Kind::radio_button:
    case Kind::static_widget:
        widget.format_version = reader.read_int();
        widget.gadget_version = reader.read_int();
        break;
    case Kind::group_box:
        widget.format_version = reader.read_int();
        widget.panel_version = reader.read_int();
        break;
    case Kind::plain_button:
        widget.format_version = reader.read_int();
        widget.button_version = reader.read_int();
        widget.gadget_version = reader.read_int();
        break;
    case Kind::scroll_button:
        widget.format_version = reader.read_int();
        widget.plain_version = reader.read_int();
        widget.button_version = reader.read_int();
        widget.gadget_version = reader.read_int();
        break;
    case Kind::check_box:
        widget.format_version = reader.read_int();
        widget.caption_inset = reader.read_int();
        widget.gadget_version = reader.read_int();
        break;
    case Kind::stage_button:
        widget.format_version = reader.read_int();
        widget.latched_state = reader.read_int();
        widget.latched_text = reader.read_int();
        widget.gadget_version = reader.read_int();
        break;
    case Kind::slider:
        widget.format_version = reader.read_int();
        widget.maximum = reader.read_int();
        widget.value = reader.read_int();
        widget.step = reader.read_int();
        widget.track_start = reader.read_int();
        widget.track_end = reader.read_int();
        widget.gadget_version = reader.read_int();
        break;
    case Kind::progress:
        widget.format_version = reader.read_int();
        widget.value = reader.read_int();
        widget.kept = reader.read_int();
        widget.range = reader.read_int();
        if (reader.ok() && widget.format_version >= 2)
            widget.reverse = reader.read_int();
        widget.gadget_version = reader.read_int();
        break;
    case Kind::list_box:
        widget.format_version = reader.read_int();
        if (reader.ok() && widget.format_version >= 2)
            widget.selected_colour = read_colour(reader);
        widget.item_count = reader.read_int();
        widget.first_row = reader.read_int();
        widget.selection = reader.read_int();
        widget.last_row = reader.read_int();
        widget.gadget_version = reader.read_int();
        break;
    case Kind::edit_box:
        widget.format_version = reader.read_int();
        widget.edit_text = reader.read_span();
        widget.anchor = reader.read_int();
        widget.caret = reader.read_int();
        widget.measured = reader.read_int();
        widget.inset = reader.read_int();
        widget.gadget_version = reader.read_int();
        break;
    case Kind::single_edit:
        widget.format_version = reader.read_int();
        if (!reader.ok())
            return;
        widget.text_width = widget.format_version >= 3 ? reader.read_int() : -1;
        if (reader.ok() && widget.format_version >= 2)
            widget.kept_width = reader.read_int();
        widget.edit_text = reader.read_span();
        widget.kept_lead = reader.read_int();
        widget.kept_follow = reader.read_int();
        widget.selection_start = reader.read_int();
        widget.selection_end = reader.read_int();
        widget.inset = reader.read_int();
        widget.repeat_period = reader.read_int();
        widget.repeat_half = reader.read_int();
        widget.repeat_calls = reader.read_int();
        widget.repeat_mark = reader.read_int();
        widget.kept_flag = reader.read_int();
        widget.text_colour = read_colour(reader);
        widget.edge_colour = read_colour(reader);
        widget.gadget_version = reader.read_int();
        break;
    case Kind::dock_bar:
        widget.format_version = reader.read_int();
        widget.saved_head = reader.read_int();
        widget.position = reader.read_int();
        widget.extent = reader.read_int();
        widget.shows_band = reader.read_int();
        widget.band_x = reader.read_int();
        widget.band_y = reader.read_int();
        widget.band_width = reader.read_int();
        widget.band_height = reader.read_int();
        for (int32_t& saved : widget.saved_after_band)
            saved = reader.read_int();
        widget.anchor_x = reader.read_int();
        widget.anchor_y = reader.read_int();
        widget.saved_tail = reader.read_int();
        widget.panel_version = reader.read_int();
        break;
    case Kind::framed_window:
        widget.format_version = reader.read_int();
        for (int32_t& value : widget.frame_value)
            value = reader.read_int();
        widget.fill_client = reader.read_int();
        break;
    case Kind::drag_window:
        widget.format_version = reader.read_int();
        widget.dragged = reader.read_int();
        widget.anchor_x = reader.read_int();
        widget.anchor_y = reader.read_int();
        widget.frame_version = reader.read_int();
        for (int32_t& value : widget.frame_value)
            value = reader.read_int();
        widget.fill_client = reader.read_int();
        break;
    case Kind::page_control:
        read_page(reader, widget);
        break;
    case Kind::grid_box:
        read_grid(reader, widget);
        break;
    }
}

Widget parse_widget(Reader& reader, int depth, int32_t& widgets);

void read_window(Reader& reader, Widget& widget, int depth, int32_t& widgets) {
    widget.record_version = reader.read_int();
    widget.x = reader.read_int();
    widget.y = reader.read_int();
    widget.width = reader.read_int();
    widget.height = reader.read_int();
    widget.enabled = reader.read_int();
    widget.hittable = reader.read_int();
    widget.active = reader.read_int();
    widget.close_byte = reader.read_int();
    widget.colour = read_colour(reader);
    widget.cursor.kind = reader.read_int();
    widget.cursor.gaf = reader.read_span();
    widget.cursor.sequence = reader.read_span();
    widget.font = read_named(reader);
    widget.name = reader.read_span(EmptySpan::bare);
    widget.state = reader.read_int();
    widget.state_count = reader.read_int();
    const int32_t frames = reader.read_int();
    if (!reader.count_ok(
            frames,
            limit::states,
            Fault::frame_limit,
            "frame count is over the limit",
            "frame count is negative"
        ))
        return;
    widget.frames.reserve(static_cast<std::size_t>(frames));
    for (int32_t index = 0; index < frames; ++index)
        widget.frames.push_back(read_frame(reader));
    const int32_t texts = reader.read_int();
    if (!reader.count_ok(
            texts,
            limit::states,
            Fault::text_limit,
            "text count is over the limit",
            "text count is negative"
        ))
        return;
    widget.texts.reserve(static_cast<std::size_t>(texts));
    for (int32_t index = 0; index < texts; ++index)
        widget.texts.push_back(read_caption(reader));
    const int32_t sounds = reader.read_int();
    if (!reader.count_ok(
            sounds,
            limit::states,
            Fault::sound_limit,
            "sound count is over the limit",
            "sound count is negative"
        ))
        return;
    widget.sounds.reserve(static_cast<std::size_t>(sounds));
    for (int32_t index = 0; index < sounds; ++index)
        widget.sounds.push_back(read_named(reader));
    if (!reader.ok())
        return;
    if (widget.record_version >= 2) {
        widget.help = read_caption(reader);
        if (reader.ok())
            hot_keys(widget.help.text.text, widget.enter_key, widget.escape_key);
    } else {
        widget.help.kind = -1;
    }
    const int32_t children = reader.read_int();
    if (!reader.count_ok(
            children,
            limit::children,
            Fault::child_limit,
            "child count is over the limit",
            "child count is negative"
        ))
        return;
    widget.children.reserve(static_cast<std::size_t>(children));
    for (int32_t index = 0; index < children; ++index) {
        widget.children.push_back(parse_widget(reader, depth + 1, widgets));
        if (!reader.ok())
            return;
    }
}

Widget parse_widget(Reader& reader, int depth, int32_t& widgets) {
    if (!reader.ok())
        return Widget();
    if (depth > limit::depth) {
        reader.fail_at(
            reader.where(),
            DecodeCode::limit_exceeded,
            Fault::depth_limit,
            "control nesting is over the limit"
        );
        return Widget();
    }
    if (widgets >= limit::widgets) {
        reader.fail_at(
            reader.where(),
            DecodeCode::limit_exceeded,
            Fault::widget_limit,
            "control count is over the limit"
        );
        return Widget();
    }
    ++widgets;
    const int32_t code = reader.read_int();
    if (!reader.ok())
        return Widget();
    if (code < 0 || code > static_cast<int32_t>(Kind::single_edit)) {
        reader.fail_token(
            DecodeCode::out_of_range,
            Fault::unknown_type,
            "control type is not one this reader knows"
        );
        return Widget();
    }
    Widget widget;
    widget.kind = static_cast<Kind>(code);
    {
        PrefixBind bind(reader, widget.prefix);
        read_preamble(reader, widget);
    }
    if (!reader.ok())
        return Widget();
    read_window(reader, widget, depth, widgets);
    return widget;
}

void emit_int(std::vector<std::string>& out, int32_t value) {
    out.push_back(std::to_string(value));
}

void emit_span(std::vector<std::string>& out, const TextSpan& span) {
    emit_int(out, span.length);
    if (!span.text.empty())
        out.push_back(span.text);
}

void emit_frame(std::vector<std::string>& out, const Frame& frame) {
    emit_int(out, frame.kind);
    emit_span(out, frame.gaf);
    emit_span(out, frame.sequence);
    emit_int(out, frame.frame);
    emit_int(out, frame.flag);
}

void emit_named(std::vector<std::string>& out, const Named& named) {
    emit_int(out, named.kind);
    emit_span(out, named.name);
}

void emit_caption(std::vector<std::string>& out, const Caption& caption) {
    emit_int(out, caption.kind);
    if (caption.kind >= 2)
        emit_int(out, caption.alignment);
    emit_span(out, caption.text);
}

void emit_colour(std::vector<std::string>& out, const Colour& colour) {
    emit_int(out, colour.kind);
    for (int32_t component : colour.component)
        emit_int(out, component);
}

void emit_preamble(std::vector<std::string>& out, const Widget& widget) {
    switch (widget.kind) {
    case Kind::window:
        break;
    case Kind::dialog:
    case Kind::panel:
    case Kind::gadget:
        emit_int(out, widget.format_version);
        break;
    case Kind::button:
    case Kind::radio_button:
    case Kind::static_widget:
        emit_int(out, widget.format_version);
        emit_int(out, widget.gadget_version);
        break;
    case Kind::group_box:
        emit_int(out, widget.format_version);
        emit_int(out, widget.panel_version);
        break;
    case Kind::plain_button:
        emit_int(out, widget.format_version);
        emit_int(out, widget.button_version);
        emit_int(out, widget.gadget_version);
        break;
    case Kind::scroll_button:
        emit_int(out, widget.format_version);
        emit_int(out, widget.plain_version);
        emit_int(out, widget.button_version);
        emit_int(out, widget.gadget_version);
        break;
    case Kind::check_box:
        emit_int(out, widget.format_version);
        emit_int(out, widget.caption_inset);
        emit_int(out, widget.gadget_version);
        break;
    case Kind::stage_button:
        emit_int(out, widget.format_version);
        emit_int(out, widget.latched_state);
        emit_int(out, widget.latched_text);
        emit_int(out, widget.gadget_version);
        break;
    case Kind::slider:
        emit_int(out, widget.format_version);
        emit_int(out, widget.maximum);
        emit_int(out, widget.value);
        emit_int(out, widget.step);
        emit_int(out, widget.track_start);
        emit_int(out, widget.track_end);
        emit_int(out, widget.gadget_version);
        break;
    case Kind::progress:
        emit_int(out, widget.format_version);
        emit_int(out, widget.value);
        emit_int(out, widget.kept);
        emit_int(out, widget.range);
        if (widget.format_version >= 2)
            emit_int(out, widget.reverse);
        emit_int(out, widget.gadget_version);
        break;
    case Kind::list_box:
        emit_int(out, widget.format_version);
        if (widget.format_version >= 2)
            emit_colour(out, widget.selected_colour);
        emit_int(out, widget.item_count);
        emit_int(out, widget.first_row);
        emit_int(out, widget.selection);
        emit_int(out, widget.last_row);
        emit_int(out, widget.gadget_version);
        break;
    case Kind::edit_box:
        emit_int(out, widget.format_version);
        emit_span(out, widget.edit_text);
        emit_int(out, widget.anchor);
        emit_int(out, widget.caret);
        emit_int(out, widget.measured);
        emit_int(out, widget.inset);
        emit_int(out, widget.gadget_version);
        break;
    case Kind::single_edit:
        emit_int(out, widget.format_version);
        if (widget.format_version >= 3)
            emit_int(out, widget.text_width);
        if (widget.format_version >= 2)
            emit_int(out, widget.kept_width);
        emit_span(out, widget.edit_text);
        emit_int(out, widget.kept_lead);
        emit_int(out, widget.kept_follow);
        emit_int(out, widget.selection_start);
        emit_int(out, widget.selection_end);
        emit_int(out, widget.inset);
        emit_int(out, widget.repeat_period);
        emit_int(out, widget.repeat_half);
        emit_int(out, widget.repeat_calls);
        emit_int(out, widget.repeat_mark);
        emit_int(out, widget.kept_flag);
        emit_colour(out, widget.text_colour);
        emit_colour(out, widget.edge_colour);
        emit_int(out, widget.gadget_version);
        break;
    case Kind::dock_bar:
        emit_int(out, widget.format_version);
        emit_int(out, widget.saved_head);
        emit_int(out, widget.position);
        emit_int(out, widget.extent);
        emit_int(out, widget.shows_band);
        emit_int(out, widget.band_x);
        emit_int(out, widget.band_y);
        emit_int(out, widget.band_width);
        emit_int(out, widget.band_height);
        for (int32_t saved : widget.saved_after_band)
            emit_int(out, saved);
        emit_int(out, widget.anchor_x);
        emit_int(out, widget.anchor_y);
        emit_int(out, widget.saved_tail);
        emit_int(out, widget.panel_version);
        break;
    case Kind::framed_window:
        emit_int(out, widget.format_version);
        for (int32_t value : widget.frame_value)
            emit_int(out, value);
        emit_int(out, widget.fill_client);
        break;
    case Kind::drag_window:
        emit_int(out, widget.format_version);
        emit_int(out, widget.dragged);
        emit_int(out, widget.anchor_x);
        emit_int(out, widget.anchor_y);
        emit_int(out, widget.frame_version);
        for (int32_t value : widget.frame_value)
            emit_int(out, value);
        emit_int(out, widget.fill_client);
        break;
    case Kind::page_control:
        emit_int(out, widget.spare);
        emit_int(out, widget.page);
        emit_int(out, static_cast<int32_t>(widget.links.size()));
        for (const PageLink& link : widget.links) {
            emit_int(out, link.first);
            emit_int(out, link.second);
        }
        emit_int(out, widget.panel_version);
        break;
    case Kind::grid_box:
        emit_int(out, widget.format_version);
        emit_int(out, widget.cell_width);
        emit_int(out, widget.cell_height);
        emit_int(out, static_cast<int32_t>(widget.cells.size()));
        for (const GridCell& cell : widget.cells) {
            emit_span(out, cell.label);
            emit_int(out, cell.value);
            for (const Frame& frame : cell.frame)
                emit_frame(out, frame);
        }
        emit_int(out, widget.row_count);
        emit_int(out, widget.column_count);
        emit_int(out, widget.saved_span);
        emit_frame(out, widget.grid_frame);
        for (const Named& sound : widget.grid_sound)
            emit_named(out, sound);
        emit_int(out, widget.gadget_version);
        break;
    }
}

void emit_widget(std::vector<std::string>& out, const Widget& widget) {
    emit_int(out, static_cast<int32_t>(widget.kind));
    emit_preamble(out, widget);
    emit_int(out, widget.record_version);
    emit_int(out, widget.x);
    emit_int(out, widget.y);
    emit_int(out, widget.width);
    emit_int(out, widget.height);
    emit_int(out, widget.enabled);
    emit_int(out, widget.hittable);
    emit_int(out, widget.active);
    emit_int(out, widget.close_byte);
    emit_colour(out, widget.colour);
    emit_int(out, widget.cursor.kind);
    emit_span(out, widget.cursor.gaf);
    emit_span(out, widget.cursor.sequence);
    emit_named(out, widget.font);
    emit_span(out, widget.name);
    emit_int(out, widget.state);
    emit_int(out, widget.state_count);
    emit_int(out, static_cast<int32_t>(widget.frames.size()));
    for (const Frame& frame : widget.frames)
        emit_frame(out, frame);
    emit_int(out, static_cast<int32_t>(widget.texts.size()));
    for (const Caption& caption : widget.texts)
        emit_caption(out, caption);
    emit_int(out, static_cast<int32_t>(widget.sounds.size()));
    for (const Named& sound : widget.sounds)
        emit_named(out, sound);
    if (widget.record_version >= 2)
        emit_caption(out, widget.help);
    emit_int(out, static_cast<int32_t>(widget.children.size()));
    for (const Widget& child : widget.children)
        emit_widget(out, child);
}

void append_json_string(std::string& out, std::string_view text) {
    static constexpr char kHex[] = "0123456789abcdef";
    out.push_back('"');
    for (unsigned char byte : text) {
        switch (byte) {
        case '"':
            out.append("\\\"");
            break;
        case '\\':
            out.append("\\\\");
            break;
        case '\b':
            out.append("\\b");
            break;
        case '\f':
            out.append("\\f");
            break;
        case '\n':
            out.append("\\n");
            break;
        case '\r':
            out.append("\\r");
            break;
        case '\t':
            out.append("\\t");
            break;
        default:
            if (byte < 0x20 || byte >= 0x80) {
                out.append("\\u00");
                out.push_back(kHex[byte >> 4U]);
                out.push_back(kHex[byte & 0x0fU]);
            } else {
                out.push_back(static_cast<char>(byte));
            }
            break;
        }
    }
    out.push_back('"');
}

struct Json {
    std::string& out;
    bool first = true;

    void key(std::string_view name) {
        if (!first)
            out.push_back(',');
        first = false;
        append_json_string(out, name);
        out.push_back(':');
    }

    void integer(std::string_view name, int32_t value) {
        key(name);
        out.append(std::to_string(value));
    }
};

void append_span_json(std::string& out, const TextSpan& span) {
    if (span.length == static_cast<int32_t>(span.text.size())) {
        append_json_string(out, span.text);
        return;
    }
    out.append("{\"text\":");
    append_json_string(out, span.text);
    out.append(",\"length\":");
    out.append(std::to_string(span.length));
    out.push_back('}');
}

void append_colour_json(std::string& out, const Colour& colour) {
    out.append("{\"kind\":");
    out.append(std::to_string(colour.kind));
    out.append(",\"components\":[");
    for (int index = 0; index < 4; ++index) {
        if (index != 0)
            out.push_back(',');
        out.append(std::to_string(colour.component[index]));
    }
    out.append("]}");
}

void append_frame_json(std::string& out, const Frame& frame) {
    out.append("{\"kind\":");
    out.append(std::to_string(frame.kind));
    out.append(",\"gaf\":");
    append_span_json(out, frame.gaf);
    out.append(",\"sequence\":");
    append_span_json(out, frame.sequence);
    out.append(",\"frame\":");
    out.append(std::to_string(frame.frame));
    out.append(",\"flag\":");
    out.append(std::to_string(frame.flag));
    out.push_back('}');
}

void append_named_json(std::string& out, const Named& named) {
    out.append("{\"kind\":");
    out.append(std::to_string(named.kind));
    out.append(",\"name\":");
    append_span_json(out, named.name);
    out.push_back('}');
}

void append_caption_json(std::string& out, const Caption& caption) {
    out.append("{\"kind\":");
    out.append(std::to_string(caption.kind));
    out.append(",\"align\":");
    out.append(std::to_string(caption.alignment));
    out.append(",\"text\":");
    append_span_json(out, caption.text);
    out.push_back('}');
}

void append_int_array(std::string& out, const int32_t* values, int count) {
    out.push_back('[');
    for (int index = 0; index < count; ++index) {
        if (index != 0)
            out.push_back(',');
        out.append(std::to_string(values[index]));
    }
    out.push_back(']');
}

void append_fields(Json& json, const Widget& widget) {
    switch (widget.kind) {
    case Kind::window:
        break;
    case Kind::dialog:
    case Kind::panel:
    case Kind::gadget:
        json.integer("format_version", widget.format_version);
        break;
    case Kind::button:
    case Kind::radio_button:
    case Kind::static_widget:
        json.integer("format_version", widget.format_version);
        json.integer("gadget_version", widget.gadget_version);
        break;
    case Kind::group_box:
        json.integer("format_version", widget.format_version);
        json.integer("panel_version", widget.panel_version);
        break;
    case Kind::plain_button:
        json.integer("format_version", widget.format_version);
        json.integer("button_version", widget.button_version);
        json.integer("gadget_version", widget.gadget_version);
        break;
    case Kind::scroll_button:
        json.integer("format_version", widget.format_version);
        json.integer("plain_version", widget.plain_version);
        json.integer("button_version", widget.button_version);
        json.integer("gadget_version", widget.gadget_version);
        break;
    case Kind::check_box:
        json.integer("format_version", widget.format_version);
        json.integer("caption_inset", widget.caption_inset);
        json.integer("gadget_version", widget.gadget_version);
        break;
    case Kind::stage_button:
        json.integer("format_version", widget.format_version);
        json.integer("latched_state", widget.latched_state);
        json.integer("latched_text", widget.latched_text);
        json.integer("gadget_version", widget.gadget_version);
        break;
    case Kind::slider:
        json.integer("format_version", widget.format_version);
        json.integer("maximum", widget.maximum);
        json.integer("value", widget.value);
        json.integer("step", widget.step);
        json.integer("track_start", widget.track_start);
        json.integer("track_end", widget.track_end);
        json.integer("gadget_version", widget.gadget_version);
        break;
    case Kind::progress:
        json.integer("format_version", widget.format_version);
        json.integer("value", widget.value);
        json.integer("kept", widget.kept);
        json.integer("range", widget.range);
        json.integer("reverse", widget.reverse);
        json.integer("gadget_version", widget.gadget_version);
        break;
    case Kind::list_box:
        json.integer("format_version", widget.format_version);
        json.key("selected_colour");
        if (widget.format_version >= 2)
            append_colour_json(json.out, widget.selected_colour);
        else
            json.out.append("null");
        json.integer("item_count", widget.item_count);
        json.integer("first_row", widget.first_row);
        json.integer("selection", widget.selection);
        json.integer("last_row", widget.last_row);
        json.integer("gadget_version", widget.gadget_version);
        break;
    case Kind::edit_box:
        json.integer("format_version", widget.format_version);
        json.key("text");
        append_span_json(json.out, widget.edit_text);
        json.integer("anchor", widget.anchor);
        json.integer("caret", widget.caret);
        json.integer("measured", widget.measured);
        json.integer("inset", widget.inset);
        json.integer("gadget_version", widget.gadget_version);
        break;
    case Kind::single_edit:
        json.integer("format_version", widget.format_version);
        json.integer("text_width", widget.text_width);
        json.integer("kept_width", widget.kept_width);
        json.key("text");
        append_span_json(json.out, widget.edit_text);
        json.integer("kept_lead", widget.kept_lead);
        json.integer("kept_follow", widget.kept_follow);
        json.integer("selection_start", widget.selection_start);
        json.integer("selection_end", widget.selection_end);
        json.integer("inset", widget.inset);
        json.integer("repeat_period", widget.repeat_period);
        json.integer("repeat_half", widget.repeat_half);
        json.integer("repeat_calls", widget.repeat_calls);
        json.integer("repeat_mark", widget.repeat_mark);
        json.integer("kept_flag", widget.kept_flag);
        json.key("text_colour");
        append_colour_json(json.out, widget.text_colour);
        json.key("edge_colour");
        append_colour_json(json.out, widget.edge_colour);
        json.integer("gadget_version", widget.gadget_version);
        break;
    case Kind::dock_bar:
        json.integer("format_version", widget.format_version);
        json.integer("saved_head", widget.saved_head);
        json.integer("position", widget.position);
        json.integer("extent", widget.extent);
        json.integer("shows_band", widget.shows_band);
        json.integer("band_x", widget.band_x);
        json.integer("band_y", widget.band_y);
        json.integer("band_width", widget.band_width);
        json.integer("band_height", widget.band_height);
        json.key("saved_after_band");
        append_int_array(json.out, widget.saved_after_band, 4);
        json.integer("anchor_x", widget.anchor_x);
        json.integer("anchor_y", widget.anchor_y);
        json.integer("saved_tail", widget.saved_tail);
        json.integer("panel_version", widget.panel_version);
        break;
    case Kind::framed_window:
        json.integer("format_version", widget.format_version);
        json.key("frame_value");
        append_int_array(json.out, widget.frame_value, 8);
        json.integer("fill_client", widget.fill_client);
        break;
    case Kind::drag_window:
        json.integer("format_version", widget.format_version);
        json.integer("dragged", widget.dragged);
        json.integer("anchor_x", widget.anchor_x);
        json.integer("anchor_y", widget.anchor_y);
        json.integer("frame_version", widget.frame_version);
        json.key("frame_value");
        append_int_array(json.out, widget.frame_value, 8);
        json.integer("fill_client", widget.fill_client);
        break;
    case Kind::page_control:
        json.integer("spare", widget.spare);
        json.integer("page", widget.page);
        json.key("links");
        json.out.push_back('[');
        for (std::size_t index = 0; index < widget.links.size(); ++index) {
            if (index != 0)
                json.out.push_back(',');
            json.out.append("{\"first\":");
            json.out.append(std::to_string(widget.links[index].first));
            json.out.append(",\"second\":");
            json.out.append(std::to_string(widget.links[index].second));
            json.out.push_back('}');
        }
        json.out.push_back(']');
        json.integer("panel_version", widget.panel_version);
        break;
    case Kind::grid_box:
        json.integer("format_version", widget.format_version);
        json.integer("cell_width", widget.cell_width);
        json.integer("cell_height", widget.cell_height);
        json.key("cells");
        json.out.push_back('[');
        for (std::size_t index = 0; index < widget.cells.size(); ++index) {
            if (index != 0)
                json.out.push_back(',');
            const GridCell& cell = widget.cells[index];
            json.out.append("{\"label\":");
            append_span_json(json.out, cell.label);
            json.out.append(",\"value\":");
            json.out.append(std::to_string(cell.value));
            json.out.append(",\"frames\":[");
            for (int frame = 0; frame < 3; ++frame) {
                if (frame != 0)
                    json.out.push_back(',');
                append_frame_json(json.out, cell.frame[frame]);
            }
            json.out.append("]}");
        }
        json.out.push_back(']');
        json.integer("row_count", widget.row_count);
        json.integer("column_count", widget.column_count);
        json.integer("saved_span", widget.saved_span);
        json.key("grid_frame");
        append_frame_json(json.out, widget.grid_frame);
        json.key("grid_sound");
        json.out.push_back('[');
        for (int index = 0; index < 3; ++index) {
            if (index != 0)
                json.out.push_back(',');
            append_named_json(json.out, widget.grid_sound[index]);
        }
        json.out.push_back(']');
        json.integer("gadget_version", widget.gadget_version);
        break;
    }
}

void append_widget(std::string& out, const Widget& widget) {
    out.push_back('{');
    Json json{out};
    json.integer("code", static_cast<int32_t>(widget.kind));
    json.key("type");
    append_json_string(out, kind_name(widget.kind));
    append_fields(json, widget);
    json.key("prefix");
    append_int_array(out, widget.prefix.data(), static_cast<int>(widget.prefix.size()));
    json.integer("record_version", widget.record_version);
    json.integer("x", widget.x);
    json.integer("y", widget.y);
    json.integer("width", widget.width);
    json.integer("height", widget.height);
    json.integer("enabled", widget.enabled);
    json.integer("hittable", widget.hittable);
    json.integer("active", widget.active);
    json.integer("close", widget.close_byte);
    json.key("colour");
    append_colour_json(out, widget.colour);
    json.key("cursor");
    out.append("{\"kind\":");
    out.append(std::to_string(widget.cursor.kind));
    out.append(",\"gaf\":");
    append_span_json(out, widget.cursor.gaf);
    out.append(",\"sequence\":");
    append_span_json(out, widget.cursor.sequence);
    out.push_back('}');
    json.key("font");
    append_named_json(out, widget.font);
    json.key("name");
    append_span_json(out, widget.name);
    json.integer("state", widget.state);
    json.integer("states", widget.state_count);
    json.key("frames");
    out.push_back('[');
    for (std::size_t index = 0; index < widget.frames.size(); ++index) {
        if (index != 0)
            out.push_back(',');
        append_frame_json(out, widget.frames[index]);
    }
    out.push_back(']');
    json.key("texts");
    out.push_back('[');
    for (std::size_t index = 0; index < widget.texts.size(); ++index) {
        if (index != 0)
            out.push_back(',');
        append_caption_json(out, widget.texts[index]);
    }
    out.push_back(']');
    json.key("sounds");
    out.push_back('[');
    for (std::size_t index = 0; index < widget.sounds.size(); ++index) {
        if (index != 0)
            out.push_back(',');
        append_named_json(out, widget.sounds[index]);
    }
    out.push_back(']');
    json.key("help");
    if (widget.record_version >= 2)
        append_caption_json(out, widget.help);
    else
        out.append("null");
    json.key("enter");
    append_json_string(out, widget.enter_key);
    json.key("escape");
    append_json_string(out, widget.escape_key);
    json.key("children");
    out.push_back('[');
    for (std::size_t index = 0; index < widget.children.size(); ++index) {
        if (index != 0)
            out.push_back(',');
        append_widget(out, widget.children[index]);
    }
    out.append("]}");
}

} // namespace

base::bytes::Decoded<Document> parse(std::string_view text) {
    if (text.size() > limit::input_bytes) {
        return DecodeError{
            DecodeCode::limit_exceeded,
            0,
            "file is over the limit",
            static_cast<uint16_t>(Fault::input_limit)
        };
    }
    Reader reader(text);
    Document document;
    int32_t widgets = 0;
    while (!reader.eof()) {
        document.roots.push_back(parse_widget(reader, 1, widgets));
        if (!reader.ok())
            return reader.error();
    }
    return document;
}

std::vector<std::string> tokens(const Document& document) {
    std::vector<std::string> out;
    for (const Widget& root : document.roots)
        emit_widget(out, root);
    return out;
}

std::string to_json(const Document& document) {
    std::string out;
    out.append("{\"roots\":[");
    for (std::size_t index = 0; index < document.roots.size(); ++index) {
        if (index != 0)
            out.push_back(',');
        append_widget(out, document.roots[index]);
    }
    out.append("]}");
    return out;
}

} // namespace oa::formats::gui
