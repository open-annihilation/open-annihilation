// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/build_card.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>

namespace oa::ui::build_card {
namespace {

/// Returns the bytes of the character at a place of a text. A text in a
/// one-byte code page reads the same, some of its letters taken together.
///
/// @param text the text
/// @param at the place, before its end
/// @return 1 or more
std::size_t character_bytes(std::string_view text, std::size_t at) {
    std::size_t end = at + 1;
    constexpr unsigned top_bits = 0xc0u, continuation = 0x80u;
    while (end < text.size() && (static_cast<unsigned char>(text[end]) & top_bits) == continuation)
        ++end;
    return end - at;
}

/// Breaks a text into lines no wider than a width. A character wider than the
/// width has a line of its own.
std::vector<std::string> break_lines(std::string_view text, const Metrics& metrics, int32_t width) {
    std::vector<std::string> lines;
    while (!text.empty()) {
        if (text.front() == ' ') {
            text.remove_prefix(1);
            continue;
        }
        std::size_t fits = 0;
        std::size_t space = 0;
        for (std::size_t at = 0; at < text.size();) {
            const std::size_t next = at + character_bytes(text, at);
            if (metrics.width(metrics.context, text.substr(0, next)) > width && at != 0)
                break;
            if (text[at] == ' ')
                space = at;
            fits = next;
            at = next;
        }
        std::size_t end = fits;
        if (fits < text.size() && text[fits] != ' ' && space != 0)
            end = space;
        std::string_view line = text.substr(0, end);
        while (line.ends_with(' '))
            line.remove_suffix(1);
        lines.emplace_back(line);
        text.remove_prefix(end);
    }
    return lines;
}

/// Tells whether two rectangles share a pixel.
bool overlap(const Rect& a, const Rect& b) {
    return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height &&
           b.y < a.y + a.height;
}

} // namespace

std::string time_text(int32_t seconds) {
    constexpr int32_t minute = 60;
    const int32_t whole = std::max(seconds, 0);
    char text[32];
    std::snprintf(text, sizeof text, "%d:%02d", whole / minute, whole % minute);
    return text;
}

Card lay_out(const Facts& facts, const Metrics& metrics, int32_t widest) {
    Card card;
    if (metrics.width == nullptr)
        return card;
    const auto width_of = [&](std::string_view text) {
        return metrics.width(metrics.context, text);
    };
    const int32_t room = std::max(widest - 2 * padding, 1);
    int32_t used = 0;
    int32_t y = padding;
    const auto add_lines = [&](std::string_view text, TextRole role) {
        for (std::string& line : break_lines(text, metrics, room)) {
            used = std::max(used, width_of(line));
            card.texts.push_back(Text{padding, y, role, std::move(line)});
            y += metrics.line_height;
        }
    };
    add_lines(facts.name, TextRole::name);
    add_lines(facts.description, TextRole::description);
    card.rule = y + rule_rows / 2;
    y += rule_rows;

    // The figures, label and amount, side by side while the line has room.
    int32_t x = 0;
    const auto add_figure = [&](std::string_view label, std::string amount, TextRole role) {
        const int32_t label_width = width_of(label);
        const int32_t width = label_width + label_gap + width_of(amount);
        if (width > room) {
            // Too wide for a line: the label over its amount.
            if (x != 0)
                y += metrics.line_height;
            add_lines(label, TextRole::label);
            add_lines(amount, role);
            y -= metrics.line_height;
            x = room;
            return;
        }
        if (x != 0 && x + figure_gap + width > room) {
            x = 0;
            y += metrics.line_height;
        }
        const int32_t left = x == 0 ? 0 : x + figure_gap;
        card.texts.push_back(Text{padding + left, y, TextRole::label, std::string(label)});
        card.texts.push_back(
            Text{padding + left + label_width + label_gap, y, role, std::move(amount)}
        );
        x = left + width;
        used = std::max(used, x);
    };
    for (std::size_t index = 0; index < facts.costs.size(); ++index)
        add_figure(
            facts.costs[index].label,
            std::to_string(facts.costs[index].amount),
            index == 0 ? TextRole::first_cost : TextRole::second_cost
        );
    if (x != 0)
        y += metrics.line_height;
    if (facts.build_seconds > 0) {
        x = 0;
        add_figure(facts.time_label, time_text(facts.build_seconds), TextRole::time);
        y += metrics.line_height;
    }
    card.width = used + 2 * padding;
    card.height = y + padding;
    return card;
}

std::optional<Point> place(
    const Rect& area,
    const Rect& panel,
    const Rect& picture,
    int32_t width,
    int32_t height,
    int32_t gap,
    Side first
) {
    if (width > area.width || height > area.height)
        return std::nullopt;
    enum class Way : uint8_t { right, left, above, below };
    const std::array<Way, 4> ways =
        first == Side::right ? std::array<Way, 4>{Way::right, Way::left, Way::above, Way::below}
                             : std::array<Way, 4>{Way::above, Way::below, Way::right, Way::left};
    const int32_t last_x = area.x + area.width - width;
    const int32_t last_y = area.y + area.height - height;
    for (const Rect* beside : {&panel, &picture}) {
        for (const Way way : ways) {
            Point corner{picture.x, picture.y};
            switch (way) {
            case Way::right:
                corner.x = std::max(beside->x + beside->width + gap, area.x);
                break;
            case Way::left:
                corner.x = std::min(beside->x - gap - width, last_x);
                break;
            case Way::above:
                corner.y = std::min(beside->y - gap - height, last_y);
                break;
            case Way::below:
                corner.y = std::max(beside->y + beside->height + gap, area.y);
                break;
            }
            // Only the axis along the side moves; the other must have room.
            if (way == Way::right || way == Way::left) {
                if (corner.x < area.x || corner.x > last_x)
                    continue;
                corner.y = std::clamp(corner.y, area.y, last_y);
            } else {
                if (corner.y < area.y || corner.y > last_y)
                    continue;
                corner.x = std::clamp(corner.x, area.x, last_x);
            }
            if (!overlap({corner.x, corner.y, width, height}, picture))
                return corner;
        }
    }
    return std::nullopt;
}

} // namespace oa::ui::build_card
