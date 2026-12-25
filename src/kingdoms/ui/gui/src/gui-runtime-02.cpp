// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/gui.hpp"

#include "oa/base/rand15.hpp"
#include "oa/boneyards/toolkit.hpp"

#include <algorithm>
#include <cstring>

namespace oa::kingdoms::ui::gui {
namespace {

constexpr int32_t tip = 1;
constexpr int32_t announcement = 2;
constexpr int32_t scroll = 1;
constexpr int32_t bounce = 2;
constexpr int32_t drop_scroll = 3;
constexpr int32_t scroll_rise = 4;
constexpr int32_t resting_y = 2;
constexpr uint32_t sound_inset = 30;
constexpr int32_t text_margin = 5;
constexpr int32_t align_top_left = 5;
constexpr uint32_t alert_colour = 0xff433e;
constexpr uint32_t default_colour = 0xffffffff;
constexpr int32_t alert_limit = 2;
constexpr uint32_t max_draw = 32767;
constexpr uint32_t text_capacity_mask = 31;
constexpr uint32_t maximum_owners = 255;

/// Requires a screen service only when the control uses it.
template <typename F>
F need(F service, const char* name) {
    if (!service)
        not_implemented(name);
    return service;
}

/// Takes the next 15-bit draw of the program's random stream.
uint32_t draw() {
    return static_cast<uint32_t>(oa::base::rand15::rand15());
}

/// Resolves a one-based slot in the screen's storage.
template <typename Entries>
auto& slot(Entries& entries, oa_ref32 id) {
    if (!id || id > entries.size()) {
        std::fputs("invalid ticker slot\n", stderr);
        std::abort();
    }
    return entries[id - 1];
}

/// Reserves a free slot, growing the storage by one when none is free. Any reference into the
/// storage taken earlier is invalid afterwards. Past the state's limit the program ends.
template <typename T, typename Predicate>
oa_ref32 reserve(std::vector<T>& entries, std::size_t limit, Predicate free, const char* name) {
    const auto it = std::find_if(entries.begin(), entries.end(), free);
    if (it != entries.end())
        return static_cast<oa_ref32>(it - entries.begin()) + 1;
    if (entries.size() >= limit) {
        std::fprintf(stderr, "%s full\n", name);
        std::abort();
    }
    entries.emplace_back();
    return static_cast<oa_ref32>(entries.size());
}

/// Substitutes the empty string for a line without a buffer.
const char* message(const TickerState& state, const TickerLine& line) {
    return line.text ? slot(state.strings, line.text).bytes.c_str() : "";
}

/// Keeps the text alive independently of the caller's buffer.
void store_text(TickerState& state, TickerLine& line, const char* text) {
    if (!*text)
        return;
    line.text = reserve(
        state.strings,
        state.limit,
        [](const TickerString& s) { return !s.owners; },
        "ticker strings"
    );
    auto& value = slot(state.strings, line.text);
    value.bytes = text;
    value.owners = 1;
    line.length = static_cast<uint32_t>(value.bytes.size());
    line.capacity = line.length | text_capacity_mask;
}

/// Shares the string unless its count is full, in which case the copy gets its own buffer.
TickerLine copy_line(TickerState& state, TickerLine line) {
    if (line.text) {
        auto& value = slot(state.strings, line.text);
        if (value.owners < maximum_owners)
            ++value.owners;
        else {
            const std::string own = value.bytes;
            store_text(state, line, own.c_str());
        }
    }
    return line;
}

/// Releases one reference and clears the line's string fields.
void drop_text(TickerState& state, TickerLine& line) {
    if (line.text) {
        auto& value = slot(state.strings, line.text);
        if (!--value.owners)
            value.bytes.clear();
    }
    line.text = line.length = line.capacity = 0;
}

/// Inserts a line immediately before the given node, taking ownership of its text.
void insert(TickerState& state, TickerList& list, oa_ref32 before, const TickerLine& line) {
    const auto id = reserve(
        state.nodes, state.limit, [](const TickerNode& n) { return !n.next; }, "ticker lines"
    );
    auto& next = slot(state.nodes, before);
    slot(state.nodes, id) = {before, next.previous, line};
    slot(state.nodes, next.previous).next = id;
    next.previous = id;
    ++list.count;
}

/// Removes the first node without disturbing the order of the remaining lines.
void pop(TickerState& state, TickerList& list) {
    auto& head = slot(state.nodes, list.sentinel);
    auto& first = slot(state.nodes, head.next);
    head.next = first.next;
    slot(state.nodes, first.next).previous = list.sentinel;
    drop_text(state, first.line);
    first = {};
    --list.count;
}

/// Frees the lines in order and the sentinel last.
void clear(TickerState& state, TickerList& list) {
    while (list.count)
        pop(state, list);
    slot(state.nodes, list.sentinel) = {};
    list.sentinel = 0;
}

/// Picks a line by walking from the head. A maximum draw may reach the sentinel.
void pick(TextTicker& ticker, TickerState& state, const TickerList& source) {
    auto steps = (draw() * source.count) / max_draw;
    auto id = slot(state.nodes, source.sentinel).next;
    while (steps && id != source.sentinel) {
        id = slot(state.nodes, id).next;
        --steps;
    }
    insert(
        state, ticker.queue, ticker.queue.sentinel, copy_line(state, slot(state.nodes, id).line)
    );
}

/// Only a tip without a fixed path draws a style and scales its pause.
TickerLine make_line(
    TickerState& state,
    int32_t kind,
    const char* text,
    uint32_t speed = 1,
    uint32_t duration = 100,
    int32_t style = 0
) {
    TickerLine line{kind, speed, duration, style ? style : scroll};
    store_text(state, line, text);
    if (kind == tip && !style) {
        constexpr uint32_t bounce_duration_factor = 4;
        constexpr uint32_t turn_duration_factor = 2;
        constexpr int32_t paths = 4;
        line.style = static_cast<int32_t>(draw()) * paths / static_cast<int32_t>(max_draw) + 1;
        if (line.style == bounce)
            line.countdown *= bounce_duration_factor;
        else if (line.style == drop_scroll || line.style == scroll_rise)
            line.countdown *= turn_duration_factor;
    }
    return line;
}

/// Keeps the signed pixel displacement after a 32-bit subtraction.
int32_t difference(int32_t left, uint32_t right) {
    return static_cast<int32_t>(static_cast<uint32_t>(left) - right);
}

/// Centres an overwide line by rounding the negative half towards zero.
int32_t centre(const TextTicker& ticker) {
    return difference(ticker.window.width, ticker.text_width) / 2;
}

/// Tests a nonnegative distance strictly below one horizontal step.
bool within_step(int32_t distance, uint32_t speed) {
    return distance >= 0 && static_cast<uint32_t>(distance) < speed;
}

/// Measures with the old font before choosing the new colour.
void begin_line(TextTicker& ticker, TickerState& state, const TickerHooks& hooks) {
    const auto first = slot(state.nodes, ticker.queue.sentinel).next;
    const auto line = copy_line(state, slot(state.nodes, first).line);
    auto& current = ticker.current;
    drop_text(state, current);
    current.kind = line.kind;
    current.speed = line.speed;
    current.countdown = line.countdown;
    current.style = line.style;
    current.text = line.text;
    current.length = line.length;
    current.capacity = line.capacity;
    pop(state, ticker.queue);

    int32_t width = ticker.text_width;
    int32_t height = ticker.text_height;
    oa::boneyards::text_measure_string(
        ticker.window.font_id, message(state, current), &width, &height
    );
    ticker.text_width = width;
    ticker.text_height = height;
    const auto colour = current.kind == announcement ? alert_colour : default_colour;
    need(hooks.set_font, "gui_set_widget_font")(
        hooks.context, ticker.window, "B_Times New Roman (100).gaf", colour
    );
    ticker.held = 0;
    switch (current.style) {
    case scroll:
    case scroll_rise:
        ticker.y = resting_y;
        ticker.x = ticker.window.width;
        break;
    case bounce:
    case drop_scroll:
        ticker.x = centre(ticker);
        ticker.y = difference(0, ticker.text_height);
        break;
    }
}

/// Plays the entry cue only when both sounds are available.
void cue(const TextTicker& ticker, TickerState& state) {
    if (ticker.tip_sound && ticker.alert_sound) {
        const bool alert = ticker.current.kind == announcement;
        oa::boneyards::sound_play(alert ? ticker.alert_sound : ticker.tip_sound);
        if (alert)
            state.alerts_played =
                static_cast<int32_t>(static_cast<uint32_t>(state.alerts_played) + 1);
    }
}

/// Advances one of the four paths, pausing at the centre before its exit leg.
void advance(TextTicker& ticker, TickerState& state) {
    auto& line = ticker.current;
    if (line.countdown && within_step(difference(ticker.x, centre(ticker)), line.speed) &&
        ticker.y == resting_y) {
        ticker.held = 1;
        --line.countdown;
        return;
    }
    constexpr unsigned vertical_shift = 2;
    const auto step = std::max(1u, line.speed >> vertical_shift);
    const auto top = difference(0, ticker.text_height);
    switch (line.style) {
    case scroll:
    case scroll_rise:
        if (line.style == scroll_rise && ticker.held)
            ticker.y = difference(ticker.y, step);
        else
            ticker.x = difference(ticker.x, line.speed);
        if (line.style == scroll_rise && ticker.x < centre(ticker))
            ticker.held = 1;
        if (within_step(
                difference(ticker.x, static_cast<uint32_t>(ticker.window.width) - sound_inset),
                line.speed
            ))
            cue(ticker, state);
        break;
    case bounce:
    case drop_scroll:
        if (!ticker.held) {
            if (ticker.y == top)
                cue(ticker, state);
            ticker.y = static_cast<int32_t>(static_cast<uint32_t>(ticker.y) + step);
        } else if (line.style == bounce) {
            ticker.y = difference(ticker.y, step);
        } else {
            ticker.x = difference(ticker.x, line.speed);
        }
        if (ticker.y > resting_y) {
            ticker.y = resting_y;
            ticker.held = 1;
        }
        break;
    default:
        return;
    }
    const bool exits_left = line.style == scroll || line.style == drop_scroll;
    if (exits_left ? ticker.x <= difference(0, ticker.text_width) : ticker.y < top)
        line.kind = 0;
}

/// Multiplies by the interval then by the single-precision reciprocal.
/// Both products fit exactly in a double for every 15-bit draw.
bool due(float interval) {
    constexpr float scale = 1.0f / max_draw;
    return static_cast<double>(draw()) * interval * scale < 1.0;
}

} // namespace

void destroy_text_ticker(TextTicker& ticker, TickerState& state, const TickerHooks& hooks) {
    if (ticker.corners)
        oa::boneyards::image_release(ticker.corners);
    if (ticker.background)
        oa::boneyards::image_release(ticker.background);
    if (ticker.tip_sound)
        oa::boneyards::sound_release(ticker.tip_sound);
    if (ticker.alert_sound)
        oa::boneyards::sound_release(ticker.alert_sound);
    drop_text(state, ticker.current);
    clear(state, ticker.tips);
    clear(state, ticker.queue);
    need(hooks.release_window, "window_release")(hooks.context, ticker.window);
}

uint8_t
draw_text_ticker(const TextTicker& ticker, const TickerState& state, const TickerHooks& hooks) {
    if (need(hooks.shown, "window_is_shown")(hooks.context, ticker.window)) {
        const auto& window = ticker.window;
        if (ticker.corners)
            oa::boneyards::image_draw(
                window.left, window.top, window.width, window.height, ticker.background
            );
        if (ticker.current.kind) {
            const auto width =
                static_cast<int32_t>(static_cast<uint32_t>(ticker.text_width) + text_margin);
            oa::boneyards::text_draw_string(
                window.font_id,
                ticker.x,
                ticker.y,
                width,
                window.height,
                message(state, ticker.current),
                align_top_left
            );
        }
        if (ticker.background)
            oa::boneyards::image_draw(
                window.left, window.top, window.width, window.height, ticker.corners
            );
    }
    return 1;
}

uint8_t click_text_ticker(TextTicker& ticker, TickerState& state, uint32_t) {
    if (!ticker.current.kind && !ticker.queue.count && ticker.tips.count) {
        pick(ticker, state, ticker.tips);
    } else if (ticker.current.kind == tip) {
        ticker.current.countdown = 0;
        ticker.current.speed <<= 1;
    }
    return 1;
}

uint8_t queue_ticker_line(TextTicker& ticker, TickerState& state, int32_t kind, const char* text) {
    auto& queue = ticker.queue;
    if (kind == tip) {
        insert(state, queue, queue.sentinel, make_line(state, kind, text));
    } else if (kind == announcement) {
        insert(state, queue, slot(state.nodes, queue.sentinel).next, make_line(state, kind, text));
    }
    return 1;
}

void prepend_ticker_tip(
    TextTicker& ticker,
    TickerState& state,
    const char* text,
    uint32_t speed,
    uint32_t duration,
    int32_t style
) {
    auto& list = ticker.tips;
    const auto line = make_line(state, tip, text, speed, duration, style);
    insert(state, list, slot(state.nodes, list.sentinel).next, line);
}

uint8_t save_ticker_announcement(TickerState& state, int32_t kind, const char* text) {
    auto& list = state.announcements;
    if (kind == announcement) {
        if (list.count) {
            const auto first = slot(state.nodes, list.sentinel).next;
            if (std::strcmp(message(state, slot(state.nodes, first).line), text) == 0)
                return 1;
        }
        insert(state, list, list.sentinel, make_line(state, kind, text));
    }
    return 1;
}

void gui_layout_text_line(TextTicker& ticker, TickerState& state, const TickerHooks& hooks) {
    if (!need(hooks.shown, "window_is_shown")(hooks.context, ticker.window))
        return;
    if (ticker.current.kind)
        advance(ticker, state);
    else if (ticker.queue.count)
        begin_line(ticker, state, hooks);

    if (state.alerts_played >= alert_limit) {
        if (ticker.tip_sound) {
            oa::boneyards::sound_release(ticker.tip_sound);
            ticker.tip_sound = 0;
        }
        if (ticker.alert_sound) {
            oa::boneyards::sound_release(ticker.alert_sound);
            ticker.alert_sound = 0;
        }
    }

    if (!ticker.current.kind && !ticker.queue.count) {
        if (state.announcements.count && due(ticker_alert_interval))
            pick(ticker, state, state.announcements);
        if (!ticker.current.kind && !ticker.queue.count && ticker.tips.count &&
            due(ticker_tip_interval))
            pick(ticker, state, ticker.tips);
    }
}

} // namespace oa::kingdoms::ui::gui
