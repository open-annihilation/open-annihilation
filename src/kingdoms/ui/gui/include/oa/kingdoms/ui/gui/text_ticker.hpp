// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/ui.h"

#include <cstddef>
#include <string>
#include <vector>

namespace oa::kingdoms::ui::gui {

/// Nominal intervals in idle pulses, before quantisation to a 15-bit draw.
inline constexpr float ticker_alert_interval = 2000.0f;
inline constexpr float ticker_tip_interval = 8000.0f;

#pragma pack(push, 1)

/// A circular list. Even an empty list has a sentinel.
struct TickerList {
    uint8_t allocator{};
    uint8_t padding[3]{};
    oa_ref32 sentinel{};
    uint32_t count{};
};

/// A tip or announcement and its movement, in pixels and pulses.
struct TickerLine {
    int32_t kind{};
    uint32_t speed{};
    uint32_t countdown{};
    int32_t style{};
    uint8_t allocator{};
    uint8_t padding[3]{};
    oa_ref32 text{};
    uint32_t length{};
    uint32_t capacity{};
};

struct TickerNode {
    oa_ref32 next{};
    oa_ref32 previous{};
    TickerLine line{};
};

/// A scrolling message control. The line's x runs from the window's width down to minus the
/// text's width; its y rests at 2.
struct TextTicker {
    KingdomsWindow window{};
    uint8_t muted{};
    oa_ref32 host{};
    TickerList queue{};
    TickerList tips{};
    TickerLine current{};
    uint8_t held{};
    int32_t text_width{};
    int32_t text_height{};
    int32_t x{};
    int32_t y{};
    int32_t background{};
    int32_t corners{};
    int32_t tip_sound{};
    int32_t alert_sound{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(TickerList, 12);
OA_ASSERT_OFFSET(TickerList, allocator, 0);
OA_ASSERT_OFFSET(TickerList, padding, 1);
OA_ASSERT_OFFSET(TickerList, sentinel, 4);
OA_ASSERT_OFFSET(TickerList, count, 8);
OA_ASSERT_SIZE(TickerLine, 32);
OA_ASSERT_OFFSET(TickerLine, kind, 0);
OA_ASSERT_OFFSET(TickerLine, speed, 4);
OA_ASSERT_OFFSET(TickerLine, countdown, 8);
OA_ASSERT_OFFSET(TickerLine, style, 12);
OA_ASSERT_OFFSET(TickerLine, allocator, 16);
OA_ASSERT_OFFSET(TickerLine, padding, 17);
OA_ASSERT_OFFSET(TickerLine, text, 20);
OA_ASSERT_OFFSET(TickerLine, length, 24);
OA_ASSERT_OFFSET(TickerLine, capacity, 28);
OA_ASSERT_SIZE(TickerNode, 40);
OA_ASSERT_OFFSET(TickerNode, next, 0);
OA_ASSERT_OFFSET(TickerNode, previous, 4);
OA_ASSERT_OFFSET(TickerNode, line, 8);
OA_ASSERT_SIZE(TextTicker, 0xd7);
OA_ASSERT_OFFSET(TextTicker, window, 0);
OA_ASSERT_OFFSET(TextTicker, muted, 0x79);
OA_ASSERT_OFFSET(TextTicker, host, 0x7a);
OA_ASSERT_OFFSET(TextTicker, queue, 0x7e);
OA_ASSERT_OFFSET(TextTicker, tips, 0x8a);
OA_ASSERT_OFFSET(TextTicker, current, 0x96);
OA_ASSERT_OFFSET(TextTicker, held, 0xb6);
OA_ASSERT_OFFSET(TextTicker, text_width, 0xb7);
OA_ASSERT_OFFSET(TextTicker, text_height, 0xbb);
OA_ASSERT_OFFSET(TextTicker, x, 0xbf);
OA_ASSERT_OFFSET(TextTicker, y, 0xc3);
OA_ASSERT_OFFSET(TextTicker, background, 0xc7);
OA_ASSERT_OFFSET(TextTicker, corners, 0xcb);
OA_ASSERT_OFFSET(TextTicker, tip_sound, 0xcf);
OA_ASSERT_OFFSET(TextTicker, alert_sound, 0xd3);

/// Text may outlive its node when a line starts scrolling.
struct TickerString {
    std::string bytes;
    uint32_t owners{};
};

/// Most slots each of the two stores may hold. The program's three lists have no limit, but
/// lines arrive one at a time from the lobby, so a store this size is far above anything that
/// is sent. Past it the engine ends the program, naming the store that filled.
inline constexpr std::size_t ticker_store_limit = 65536;

/// The storage of every ticker on a screen and the state they share. References are
/// one-based slots in `nodes` and `strings`; zero means absent or free. Both stores grow when
/// no slot is free, up to `limit` slots each. The screen provides the three sentinels (one for
/// each ticker's two lists and one for the saved announcements) as nodes before first use.
struct TickerState {
    std::vector<TickerNode> nodes{};
    std::vector<TickerString> strings{};
    TickerList announcements{};
    int32_t alerts_played{};
    std::size_t limit{ticker_store_limit};
};

/// Screen services. Each call is required on the path that uses it. Pictures, text and
/// sounds are not here: the controls call the toolkit's image, text and sound services.
struct TickerHooks {
    void* context{};
    /// Tests the window and its parents, returning a byte. Null is fatal.
    uint8_t (*shown)(void*, const KingdomsWindow&){};
    /// Replaces the window's font with the named face and colour. Null is fatal.
    void (*set_font)(void*, KingdomsWindow&, const char*, uint32_t){};
    /// Releases window children, name and state resources. Null is fatal.
    void (*release_window)(void*, KingdomsWindow&){};
};

/// Releases the ticker's pictures, sounds, current text and lists before its window.
/// @param[in,out] ticker control being closed
/// @param[in,out] state storage shared with the announcement list
/// @param hooks screen services
void destroy_text_ticker(TextTicker& ticker, TickerState& state, const TickerHooks& hooks);

/// Draws the background, current line and corners of a visible ticker.
/// @param ticker control to draw
/// @param state storage holding the current text
/// @param hooks screen services
/// @return one even when hidden
/// @quirk Each picture is drawn only if the other picture has a nonzero handle.
uint8_t
draw_text_ticker(const TextTicker& ticker, const TickerState& state, const TickerHooks& hooks);

/// Picks a tip for an idle ticker or doubles the speed of a running tip.
/// @param[in,out] ticker control receiving the click
/// @param[in,out] state list storage
/// @return one even when the click has no effect
/// @quirk A click on a running tip also clears its countdown.
/// @quirk The largest draw walks to the sentinel and picks the sentinel's own line.
uint8_t click_text_ticker(TextTicker& ticker, TickerState& state, uint32_t);

/// Queues a tip at the back or an announcement at the front.
/// @param[in,out] ticker destination control
/// @param[in,out] state list storage
/// @param kind one for a tip, two for an announcement
/// @param text null-terminated message
/// @return one even for an ignored kind
/// @quirk The largest draw chooses style five, which has no movement.
uint8_t queue_ticker_line(TextTicker& ticker, TickerState& state, int32_t kind, const char* text);

/// Adds a line at the front of the tips available for selection.
/// @param[in,out] ticker destination control
/// @param[in,out] state list storage
/// @param text null-terminated message
/// @param speed horizontal pixels per pulse
/// @param duration pause in pulses before adjustment for a random path
/// @param style zero to draw a path, otherwise the fixed movement style
void prepend_ticker_tip(
    TextTicker& ticker,
    TickerState& state,
    const char* text,
    uint32_t speed,
    uint32_t duration,
    int32_t style
);

/// Appends an announcement to the list shared by all tickers.
/// @param[in,out] state announcement list and its storage
/// @param kind two for an announcement
/// @param text null-terminated message
/// @return one even when the message is ignored
/// @quirk Only the first saved announcement is compared for duplicates.
uint8_t save_ticker_announcement(TickerState& state, int32_t kind, const char* text);

/// Starts or advances a visible ticker line by one pulse and refills an idle queue.
/// @param[in,out] ticker control whose line moves
/// @param[in,out] state lists and shared alert sound count
/// @param hooks screen services
void gui_layout_text_line(TextTicker& ticker, TickerState& state, const TickerHooks& hooks);

} // namespace oa::kingdoms::ui::gui
