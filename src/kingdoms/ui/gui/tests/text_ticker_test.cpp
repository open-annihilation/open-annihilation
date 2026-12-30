// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The ticker's six routines against reference cases: drawing, closing, the
// click, queueing a line, saving an announcement and the pulse. Also how the stores grow.
#include "oa/kingdoms/ui/gui/text_ticker.hpp"

#include "oa/base/rand15.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/ui/toolkit/services.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;
namespace toolkit = oa::ui::toolkit;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/gui/tests/cases/text_ticker_test.txt"
};

enum ClickBuffer : int8_t {
    click_ticker,
    click_thread,
    click_message,
    click_line,
    click_newtext,
    click_newnode,
    click_queue,
    click_queue0,
    click_queue1,
    click_queue2,
    click_source,
    click_source0,
    click_source1,
    click_source2,
    click_global,
    click_global0,
    click_global1,
    click_global2
};

struct ClickCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t unused{};
    int32_t ticker_n{};
    int32_t ticker_m{};
    int32_t ticker_kind{};
    int32_t ticker_speed{};
    int32_t ticker_time{};
    uint32_t thread_seed{};
    uint8_t line_owners{};
    uint8_t result{};
    /// Index into click_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into click_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ClickCalled : uint8_t {
    click_calls_release,
    click_calls_release_sound,
    click_calls_draw,
    click_calls_draw_text,
    click_calls_measure,
    click_calls_set_font,
    click_calls_play,
    click_calls_window_release,
    click_calls_thread_state,
    click_calls_allocate,
    click_calls_free
};

inline const auto& click_cases = reference_file.cases<ClickCase, 11>("click");
inline const auto& click_changes = reference_file.changes<153>("click");
inline const auto& click_calls = reference_file.calls<ClickCalled, 1, 15>("click");

enum EnqueueBuffer : int8_t {
    enqueue_ticker,
    enqueue_thread,
    enqueue_message,
    enqueue_line,
    enqueue_newtext,
    enqueue_newnode,
    enqueue_queue,
    enqueue_queue0,
    enqueue_queue1,
    enqueue_queue2,
    enqueue_source,
    enqueue_source0,
    enqueue_source1,
    enqueue_source2,
    enqueue_global,
    enqueue_global0,
    enqueue_global1,
    enqueue_global2
};

struct EnqueueCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t mode{};
    oa::test::Ref input{};
    int32_t ticker_n{};
    uint32_t thread_seed{};
    uint32_t message_word0{};
    uint32_t message_word1{};
    uint8_t line_owners{};
    uint8_t result{};
    /// Index into enqueue_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into enqueue_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EnqueueCalled : uint8_t {
    enqueue_calls_release,
    enqueue_calls_release_sound,
    enqueue_calls_draw,
    enqueue_calls_draw_text,
    enqueue_calls_measure,
    enqueue_calls_set_font,
    enqueue_calls_play,
    enqueue_calls_window_release,
    enqueue_calls_thread_state,
    enqueue_calls_allocate,
    enqueue_calls_free
};

inline const auto& enqueue_cases = reference_file.cases<EnqueueCase, 9>("enqueue");
inline const auto& enqueue_changes = reference_file.changes<191>("enqueue");
inline const auto& enqueue_calls = reference_file.calls<EnqueueCalled, 1, 21>("enqueue");

enum PublishBuffer : int8_t {
    publish_ticker,
    publish_thread,
    publish_message,
    publish_line,
    publish_newtext,
    publish_newnode,
    publish_queue,
    publish_queue0,
    publish_queue1,
    publish_queue2,
    publish_source,
    publish_source0,
    publish_source1,
    publish_source2,
    publish_global,
    publish_global0,
    publish_global1,
    publish_global2
};

struct PublishCase {
    const char* name{};
    int32_t mode{};
    oa::test::Ref input{};
    int32_t ticker_n{};
    uint32_t thread_seed{};
    uint32_t message_word0{};
    uint32_t message_word1{};
    uint8_t line_owners{};
    int32_t global0_kind{};
    uint32_t global0_length{};
    int32_t global1_kind{};
    uint8_t result{};
    bool total_written{};
    uint32_t total_after{};
    /// Index into publish_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into publish_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PublishCalled : uint8_t {
    publish_calls_release,
    publish_calls_release_sound,
    publish_calls_draw,
    publish_calls_draw_text,
    publish_calls_measure,
    publish_calls_set_font,
    publish_calls_play,
    publish_calls_window_release,
    publish_calls_thread_state,
    publish_calls_allocate,
    publish_calls_free
};

inline const auto& publish_cases = reference_file.cases<PublishCase, 8>("publish");
inline const auto& publish_changes = reference_file.changes<94>("publish");
inline const auto& publish_calls = reference_file.calls<PublishCalled, 1, 9>("publish");

enum PulsePlays0Buffer : int8_t {
    pulse_plays_0_ticker,
    pulse_plays_0_thread,
    pulse_plays_0_message,
    pulse_plays_0_line,
    pulse_plays_0_newtext,
    pulse_plays_0_newnode,
    pulse_plays_0_queue,
    pulse_plays_0_queue0,
    pulse_plays_0_queue1,
    pulse_plays_0_queue2,
    pulse_plays_0_source,
    pulse_plays_0_source0,
    pulse_plays_0_source1,
    pulse_plays_0_source2,
    pulse_plays_0_global,
    pulse_plays_0_global0,
    pulse_plays_0_global1,
    pulse_plays_0_global2
};

struct PulsePlays0Case {
    const char* name{};
    oa::test::Ref self{};
    int32_t ticker_width{};
    int32_t ticker_n{};
    int32_t ticker_m{};
    int32_t ticker_kind{};
    int32_t ticker_speed{};
    int32_t ticker_time{};
    int32_t ticker_style{};
    int32_t ticker_length{};
    int32_t ticker_capacity{};
    int32_t ticker_w{};
    int32_t ticker_h{};
    int32_t ticker_x{};
    int32_t ticker_y{};
    int32_t ticker_sound{};
    int32_t ticker_alert{};
    uint8_t ticker_hold{};
    uint8_t ticker_enabled{};
    uint32_t thread_seed{};
    uint8_t line_owners{};
    int32_t queue0_kind{};
    int32_t queue0_style{};
    int32_t global0_kind{};
    int32_t global1_kind{};
    bool plays_written{};
    uint32_t plays_after{};
    /// Index into pulse_plays_0_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pulse_plays_0_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PulsePlays0Called : uint8_t {
    pulse_plays_0_calls_release,
    pulse_plays_0_calls_release_sound,
    pulse_plays_0_calls_draw,
    pulse_plays_0_calls_draw_text,
    pulse_plays_0_calls_measure,
    pulse_plays_0_calls_set_font,
    pulse_plays_0_calls_play,
    pulse_plays_0_calls_window_release,
    pulse_plays_0_calls_thread_state,
    pulse_plays_0_calls_allocate,
    pulse_plays_0_calls_free
};

inline const auto& pulse_plays_0_cases = reference_file.cases<PulsePlays0Case, 50>("pulse_plays_0");
inline const auto& pulse_plays_0_changes = reference_file.changes<281>("pulse_plays_0");
inline const auto& pulse_plays_0_calls =
    reference_file.calls<PulsePlays0Called, 4, 45>("pulse_plays_0");

enum PulsePlays1Buffer : int8_t {
    pulse_plays_1_ticker,
    pulse_plays_1_thread,
    pulse_plays_1_message,
    pulse_plays_1_line,
    pulse_plays_1_newtext,
    pulse_plays_1_newnode,
    pulse_plays_1_queue,
    pulse_plays_1_queue0,
    pulse_plays_1_queue1,
    pulse_plays_1_queue2,
    pulse_plays_1_source,
    pulse_plays_1_source0,
    pulse_plays_1_source1,
    pulse_plays_1_source2,
    pulse_plays_1_global,
    pulse_plays_1_global0,
    pulse_plays_1_global1,
    pulse_plays_1_global2
};

struct PulsePlays1Case {
    const char* name{};
    oa::test::Ref self{};
    int32_t ticker_width{};
    int32_t ticker_n{};
    int32_t ticker_m{};
    int32_t ticker_kind{};
    int32_t ticker_speed{};
    int32_t ticker_time{};
    int32_t ticker_style{};
    int32_t ticker_length{};
    int32_t ticker_capacity{};
    int32_t ticker_w{};
    int32_t ticker_h{};
    int32_t ticker_x{};
    int32_t ticker_y{};
    int32_t ticker_sound{};
    int32_t ticker_alert{};
    uint8_t ticker_hold{};
    uint8_t ticker_enabled{};
    uint32_t thread_seed{};
    uint8_t line_owners{};
    int32_t queue0_kind{};
    int32_t queue0_style{};
    int32_t global0_kind{};
    int32_t global1_kind{};
    bool plays_written{};
    uint32_t plays_after{};
    /// Index into pulse_plays_1_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pulse_plays_1_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PulsePlays1Called : uint8_t {
    pulse_plays_1_calls_release,
    pulse_plays_1_calls_release_sound,
    pulse_plays_1_calls_draw,
    pulse_plays_1_calls_draw_text,
    pulse_plays_1_calls_measure,
    pulse_plays_1_calls_set_font,
    pulse_plays_1_calls_play,
    pulse_plays_1_calls_window_release,
    pulse_plays_1_calls_thread_state,
    pulse_plays_1_calls_allocate,
    pulse_plays_1_calls_free
};

inline const auto& pulse_plays_1_cases = reference_file.cases<PulsePlays1Case, 6>("pulse_plays_1");
inline const auto& pulse_plays_1_changes = reference_file.changes<12>("pulse_plays_1");
inline const auto& pulse_plays_1_calls =
    reference_file.calls<PulsePlays1Called, 1, 10>("pulse_plays_1");

enum PulsePlays2Buffer : int8_t {
    pulse_plays_2_ticker,
    pulse_plays_2_thread,
    pulse_plays_2_message,
    pulse_plays_2_line,
    pulse_plays_2_newtext,
    pulse_plays_2_newnode,
    pulse_plays_2_queue,
    pulse_plays_2_queue0,
    pulse_plays_2_queue1,
    pulse_plays_2_queue2,
    pulse_plays_2_source,
    pulse_plays_2_source0,
    pulse_plays_2_source1,
    pulse_plays_2_source2,
    pulse_plays_2_global,
    pulse_plays_2_global0,
    pulse_plays_2_global1,
    pulse_plays_2_global2
};

struct PulsePlays2Case {
    const char* name{};
    oa::test::Ref self{};
    int32_t ticker_width{};
    int32_t ticker_n{};
    int32_t ticker_m{};
    int32_t ticker_kind{};
    int32_t ticker_speed{};
    int32_t ticker_time{};
    int32_t ticker_style{};
    int32_t ticker_length{};
    int32_t ticker_capacity{};
    int32_t ticker_w{};
    int32_t ticker_h{};
    int32_t ticker_x{};
    int32_t ticker_y{};
    int32_t ticker_sound{};
    int32_t ticker_alert{};
    uint8_t ticker_hold{};
    uint8_t ticker_enabled{};
    uint32_t thread_seed{};
    uint8_t line_owners{};
    int32_t queue0_kind{};
    int32_t queue0_style{};
    int32_t global0_kind{};
    int32_t global1_kind{};
    bool plays_written{};
    uint32_t plays_after{};
    /// Index into pulse_plays_2_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pulse_plays_2_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PulsePlays2Called : uint8_t {
    pulse_plays_2_calls_release,
    pulse_plays_2_calls_release_sound,
    pulse_plays_2_calls_draw,
    pulse_plays_2_calls_draw_text,
    pulse_plays_2_calls_measure,
    pulse_plays_2_calls_set_font,
    pulse_plays_2_calls_play,
    pulse_plays_2_calls_window_release,
    pulse_plays_2_calls_thread_state,
    pulse_plays_2_calls_allocate,
    pulse_plays_2_calls_free
};

inline const auto& pulse_plays_2_cases = reference_file.cases<PulsePlays2Case, 4>("pulse_plays_2");
inline const auto& pulse_plays_2_changes = reference_file.changes<9>("pulse_plays_2");
inline const auto& pulse_plays_2_calls =
    reference_file.calls<PulsePlays2Called, 1, 7>("pulse_plays_2");

// The buffers of every block, in the order the descriptions list them.
enum Buffer : int8_t {
    buffer_ticker,
    buffer_thread,
    buffer_message,
    buffer_line,
    buffer_newtext,
    buffer_newnode,
    buffer_queue,
    buffer_queue0,
    buffer_queue1,
    buffer_queue2,
    buffer_source,
    buffer_source0,
    buffer_source1,
    buffer_source2,
    buffer_global,
    buffer_global0,
    buffer_global1,
    buffer_global2
};

// The routines the blocks list as called, in their order. The first eight are the screen's
// services; the program's storage routines are not services here.
enum Service : int64_t {
    service_image_release,
    service_sound_release,
    service_image_draw,
    service_text_draw,
    service_measure,
    service_set_font,
    service_sound_play,
    service_window_release,
    service_thread_state,
    service_allocate,
    service_free
};

constexpr uint32_t ticker_bytes = 215;
constexpr uint32_t host_offset = 0x7a;
constexpr uint32_t queue_sentinel_offset = 0x82;
constexpr uint32_t tips_sentinel_offset = 0x8e;
constexpr uint32_t text_offset = 170;
constexpr uint32_t seed_offset = 20;
constexpr uint32_t node_size = 40;
constexpr uint32_t node_line = 8;
constexpr const char* font_face = "B_Times New Roman (100).gaf";
constexpr const char* shared_text = "news";

/// The slot a buffer of the cases has in the screen's node store.
oa_ref32 slot_of(int buffer) {
    switch (buffer) {
    case buffer_queue:
    case buffer_queue0:
    case buffer_queue1:
    case buffer_queue2:
        return static_cast<oa_ref32>(1 + buffer - buffer_queue);
    case buffer_source:
    case buffer_source0:
    case buffer_source1:
    case buffer_source2:
        return static_cast<oa_ref32>(6 + buffer - buffer_source);
    default:
        return static_cast<oa_ref32>(11 + buffer - buffer_global);
    }
}

/// A short code for a string the screen was given: the shared text, nothing, or other.
int64_t text_code(const char* text) {
    return std::string_view(text) == shared_text ? 1 : std::string_view(text).empty() ? 0 : 2;
}

struct Screen {
    TextTicker ticker{};
    TickerState state{};
    TickerHooks hooks{};
    std::vector<std::vector<int64_t>> calls;
    uint32_t colour{};
    toolkit::ImageService images{};
    toolkit::TextService texts{};
    toolkit::SoundService sounds{};
    toolkit::Services previous{};

    Screen(const Screen&) = delete;
    Screen& operator=(const Screen&) = delete;

    ~Screen() { toolkit::services_install(previous); }

    TickerNode& node(oa_ref32 id) { return state.nodes.at(id - 1); }

    static Screen& from(void* self) { return *static_cast<Screen*>(self); }

    // The sentinel has a distinct value so a walk one step too far is visible.
    void fill(TickerList& list, uint32_t id, uint32_t count, int32_t kind, int32_t style) {
        list = {0, {}, id, count};
        node(id) = {count ? id + 1 : id, id + count, {17, 1, 90, 18, 41}};
        for (uint32_t i = 1; i <= count; ++i) {
            node(id + i) = {
                i == count ? id : id + i + 1,
                id + i - 1,
                {kind,
                 i + 1,
                 90 + i,
                 style + static_cast<int32_t>(i) - 1,
                 static_cast<uint8_t>(41 + i),
                 {},
                 1,
                 4,
                 31}
            };
        }
        state.strings[0].owners += count;
    }

    Screen(
        uint32_t queued = 0,
        uint32_t tips = 0,
        uint32_t saved = 0,
        int32_t kind = 1,
        int32_t style = 1
    ) {
        state.nodes.resize(18);
        state.strings.resize(12);
        state.strings[0].bytes = shared_text;
        auto& w = ticker.window;
        w.enabled = 1;
        w.left = 8;
        w.top = 9;
        w.width = 101;
        w.height = 15;
        w.font_id = 13;
        ticker.x = 57;
        ticker.y = 2;
        ticker.text_width = 20;
        ticker.text_height = 6;
        ticker.background = 45;
        ticker.corners = 46;
        ticker.tip_sound = 71;
        ticker.alert_sound = 72;
        fill(ticker.queue, 1, queued, kind, style);
        fill(ticker.tips, 6, tips, 1, 2);
        fill(state.announcements, 11, saved, 2, 1);

        images.self = this;
        images.release = [](void* self, toolkit::Handle image) {
            from(self).calls.push_back({service_image_release, image});
        };
        images.draw =
            [](void* self, int32_t x, int32_t y, int32_t w, int32_t h, toolkit::Handle image) {
                from(self).calls.push_back({service_image_draw, x, y, w, h, image});
            };
        texts.self = this;
        texts.draw_string = [](void* self,
                               toolkit::Handle font,
                               int32_t x,
                               int32_t y,
                               int32_t w,
                               int32_t h,
                               const char* text,
                               int32_t align) {
            from(self).calls.push_back(
                {service_text_draw, font, x, y, w, h, text_code(text), align}
            );
        };
        texts.measure_string = [](void* self,
                                  toolkit::Handle font,
                                  int32_t* width,
                                  int32_t* height,
                                  const char* text) {
            OA_CHECK(width && height && width != height);
            *width = 20;
            *height = 6;
            from(self).calls.push_back({service_measure, font, 1, 1, text_code(text)});
        };
        sounds.self = this;
        sounds.release = [](void* self, toolkit::Handle sound) {
            from(self).calls.push_back({service_sound_release, sound});
        };
        sounds.play = [](void* self, toolkit::Handle sound) {
            from(self).calls.push_back({service_sound_play, sound});
        };
        previous = toolkit::services_install(
            {nullptr, &images, &texts, nullptr, nullptr, nullptr, nullptr, &sounds, nullptr}
        );

        hooks.context = this;
        hooks.shown = [](void*, const KingdomsWindow& window) { return window.enabled; };
        hooks.set_font = [](void* self, KingdomsWindow& window, const char* face, uint32_t colour) {
            auto& screen = from(self);
            screen.calls.push_back(
                {service_set_font,
                 &window == &screen.ticker.window ? 1 : 9,
                 std::string_view(face) == font_face ? 0 : 9,
                 colour}
            );
            screen.colour = colour;
            window.font_id = 51;
        };
        hooks.release_window = [](void* self, KingdomsWindow& window) {
            auto& screen = from(self);
            OA_CHECK(
                &window == &screen.ticker.window && !screen.ticker.queue.sentinel &&
                !screen.ticker.tips.sentinel
            );
            screen.calls.push_back({service_window_release, 1});
            window.font_id = -1;
        };
    }
};

/// A message from the two words the cases keep of it, up to its end.
std::string message_of(uint32_t first, uint32_t second) {
    std::array<char, 9> bytes{};
    std::memcpy(bytes.data(), &first, 4);
    std::memcpy(bytes.data() + 4, &second, 4);
    return bytes.data();
}

/// What a case's call changed in the buffers, as the block lists it.
template <typename Change>
struct Rows {
    std::span<const Change> rows;

    bool any(int buffer) const {
        return std::any_of(rows.begin(), rows.end(), [&](const Change& r) {
            return r.buffer == buffer;
        });
    }

    bool touches(int buffer, uint32_t first, uint32_t last) const {
        return std::any_of(rows.begin(), rows.end(), [&](const Change& r) {
            return r.buffer == buffer && r.offset >= first && r.offset < last;
        });
    }

    uint8_t byte(int buffer, uint32_t offset, uint8_t before) const {
        for (auto& r : rows)
            if (r.buffer == buffer && r.offset == offset)
                before = r.value;
        return before;
    }

    uint32_t word(int buffer, uint32_t offset, uint32_t before) const {
        for (uint32_t i = 0; i < 4; ++i) {
            const auto b = byte(buffer, offset + i, static_cast<uint8_t>(before >> (8 * i)));
            before = (before & ~(0xffu << (8 * i))) | (static_cast<uint32_t>(b) << (8 * i));
        }
        return before;
    }
};

/// The services a call row names, as the screen logs them. Arguments that are plain numbers
/// stay as they are, a reference to the game's own data is nothing, and any other reference
/// is one, which is what the screen logs for the text "news" and for a pointer it was given.
template <typename Call>
std::vector<std::vector<int64_t>> expected_calls(std::span<const Call> calls) {
    std::vector<std::vector<int64_t>> expected;
    for (auto& call : calls) {
        if (static_cast<int64_t>(call.called) >= service_thread_state)
            continue;
        std::vector<int64_t> row{static_cast<int64_t>(call.called)};
        for (int i = 0; i < call.argument_count; ++i) {
            const auto& a = call.arguments[i];
            row.push_back(a.buffer == -1 ? a.offset : a.buffer == -3 ? 0 : 1);
        }
        expected.push_back(row);
    }
    return expected;
}

#define CASE_CHECK(condition)                                                                      \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            std::fprintf(stderr, "case %s: ", name);                                               \
            ::oa::test::report_failed_check(__FILE__, __LINE__, #condition);                       \
        }                                                                                          \
    } while (false)

/// Everything a recorded call that changes the ticker says about the screen afterwards:
/// the record's bytes, the services used, the line added to a list and where, the freed
/// nodes, the text's owners and the draws taken from the random stream.
template <typename Change, typename Call>
void verify(
    Screen& s,
    const char* name,
    std::span<const Change> changes,
    std::span<const Call> calls,
    const TextTicker& before,
    uint32_t seed,
    uint32_t owners,
    const TickerList& list,
    int list_buffer,
    bool made
) {
    const Rows<Change> rows{changes};
    using Bytes = std::array<uint8_t, ticker_bytes>;
    auto expected = std::bit_cast<Bytes>(before);
    auto actual = std::bit_cast<Bytes>(s.ticker);
    for (auto& r : changes)
        if (r.buffer == buffer_ticker)
            expected.at(r.offset) = r.value;
    // References are slots here and addresses in the cases: the lists' ends, the host and the
    // current text are checked by what they stand for.
    for (const auto start : {host_offset, queue_sentinel_offset, tips_sentinel_offset, text_offset})
        for (uint32_t i = 0; i < 4; ++i)
            expected.at(start + i) = actual.at(start + i) = 0;
    CASE_CHECK(actual == expected);
    for (uint32_t i = 0; i < ticker_bytes; ++i)
        if (actual[i] != expected[i])
            std::fprintf(
                stderr,
                "case %s: record byte %u is 0x%02x, not 0x%02x\n",
                name,
                i,
                actual[i],
                expected[i]
            );
    CASE_CHECK(s.ticker.queue.sentinel == before.queue.sentinel);
    CASE_CHECK(s.ticker.tips.sentinel == before.tips.sentinel);
    // A line has text exactly when it has a length.
    CASE_CHECK((s.ticker.current.text != 0) == (s.ticker.current.length != 0));

    CASE_CHECK(s.calls == expected_calls(calls));

    // The program keeps one less than the count of owners.
    const auto owners_after = rows.byte(buffer_line, 0, static_cast<uint8_t>(owners)) + 1u;
    CASE_CHECK(s.state.strings[0].owners == owners_after);

    if (rows.any(buffer_newnode)) {
        std::array<uint8_t, node_size> image{};
        for (auto& r : changes)
            if (r.buffer == buffer_newnode)
                image.at(r.offset) = r.value;
        const auto field = [&](uint32_t offset) {
            uint32_t value = 0;
            std::memcpy(&value, image.data() + offset, 4);
            return value;
        };
        const auto& head = s.node(list.sentinel);
        const auto id = rows.touches(list_buffer, 0, 4) ? head.next : head.previous;
        const auto& line = s.node(id).line;
        CASE_CHECK(static_cast<uint32_t>(line.kind) == field(node_line));
        CASE_CHECK(line.speed == field(node_line + 4));
        CASE_CHECK(line.countdown == field(node_line + 8));
        CASE_CHECK(static_cast<uint32_t>(line.style) == field(node_line + 12));
        // A line made here has a byte of its allocator, which a line made here does not take from anywhere.
        CASE_CHECK(made || line.allocator == image.at(node_line + 16));
        CASE_CHECK(line.length == field(32) && line.capacity == field(36));
        CASE_CHECK((line.text != 0) == (line.length != 0));
        if (line.text) {
            const auto& string = s.state.strings.at(line.text - 1);
            if (rows.any(buffer_newtext)) {
                std::string text;
                std::array<uint8_t, 64> own{};
                for (auto& r : changes)
                    if (r.buffer == buffer_newtext)
                        own.at(r.offset) = r.value;
                for (size_t i = 1; i < own.size() && own[i]; ++i)
                    text += static_cast<char>(own[i]);
                CASE_CHECK(string.bytes == text && string.owners == own[0] + 1u);
            } else {
                CASE_CHECK(line.text == 1 && string.bytes == shared_text);
            }
        }
    }

    for (auto& call : calls)
        if (static_cast<int64_t>(call.called) == service_free)
            CASE_CHECK(!s.node(slot_of(call.arguments[0].buffer)).next);
    // The list is whole in both directions and has as many lines as it says.
    {
        uint32_t seen = 0;
        auto id = list.sentinel;
        for (auto next = s.node(id).next; next != list.sentinel && seen <= list.count;
             next = s.node(next).next) {
            CASE_CHECK(s.node(next).previous == id);
            id = next;
            ++seen;
        }
        CASE_CHECK(seen == list.count && s.node(list.sentinel).previous == id);
    }

    uint32_t stream = rows.word(buffer_thread, seed_offset, seed);
    CASE_CHECK(oa::base::rand15::rand15_step(&stream) == oa::base::rand15::rand15());
}

template <typename Case, typename Change, typename Call, size_t Cases, size_t Changes, size_t Calls>
void run_click(
    const Case (&cases)[Cases], const Change (&changes)[Changes], const Call (&calls)[Calls]
) {
    for (auto& c : cases) {
        const char* name = c.name;
        Screen s(static_cast<uint32_t>(c.ticker_n), static_cast<uint32_t>(c.ticker_m));
        s.ticker.current = {
            c.ticker_kind,
            static_cast<uint32_t>(c.ticker_speed),
            static_cast<uint32_t>(c.ticker_time)
        };
        s.state.strings[0].owners = c.line_owners + 1u;
        oa::base::rand15::rand15_seed(c.thread_seed);
        const auto before = s.ticker;
        CASE_CHECK(click_text_ticker(s.ticker, s.state, c.unused) == c.result);
        verify<Change, Call>(
            s,
            name,
            std::span(changes).subspan(c.first_change, c.change_count),
            std::span(calls).subspan(c.first_call, c.call_count),
            before,
            c.thread_seed,
            c.line_owners,
            s.ticker.queue,
            buffer_queue,
            false
        );
        CASE_CHECK(s.state.announcements.count == 0);
    }
}

template <typename Case, typename Change, typename Call, size_t Cases, size_t Changes, size_t Calls>
void run_enqueue(
    const Case (&cases)[Cases], const Change (&changes)[Changes], const Call (&calls)[Calls]
) {
    for (auto& c : cases) {
        const char* name = c.name;
        Screen s(static_cast<uint32_t>(c.ticker_n));
        s.state.strings[0].owners = c.line_owners + 1u;
        oa::base::rand15::rand15_seed(c.thread_seed);
        const auto before = s.ticker;
        const auto text = message_of(c.message_word0, c.message_word1);
        CASE_CHECK(queue_ticker_line(s.ticker, s.state, c.mode, text.c_str()) == c.result);
        verify<Change, Call>(
            s,
            name,
            std::span(changes).subspan(c.first_change, c.change_count),
            std::span(calls).subspan(c.first_call, c.call_count),
            before,
            c.thread_seed,
            c.line_owners,
            s.ticker.queue,
            buffer_queue,
            true
        );
        CASE_CHECK(s.state.announcements.count == 0);
    }
}

template <typename Case, typename Change, typename Call, size_t Cases, size_t Changes, size_t Calls>
void run_publish(
    const Case (&cases)[Cases], const Change (&changes)[Changes], const Call (&calls)[Calls]
) {
    for (auto& c : cases) {
        const char* name = c.name;
        const uint32_t saved = (c.global0_kind ? 1u : 0u) + (c.global1_kind ? 1u : 0u);
        Screen s(0, 0, saved);
        if (saved && !c.global0_length) {
            // The first saved announcement has no text.
            auto& line = s.node(12).line;
            line.text = line.length = line.capacity = 0;
        }
        s.state.strings[0].owners = c.line_owners + 1u;
        oa::base::rand15::rand15_seed(c.thread_seed);
        const auto before = s.ticker;
        const auto text = message_of(c.message_word0, c.message_word1);
        CASE_CHECK(save_ticker_announcement(s.state, c.mode, text.c_str()) == c.result);
        verify<Change, Call>(
            s,
            name,
            std::span(changes).subspan(c.first_change, c.change_count),
            std::span(calls).subspan(c.first_call, c.call_count),
            before,
            c.thread_seed,
            c.line_owners,
            s.state.announcements,
            buffer_global,
            true
        );
        CASE_CHECK(s.state.announcements.count == (c.total_written ? c.total_after : saved));
    }
}

template <typename Case, typename Change, typename Call, size_t Cases, size_t Changes, size_t Calls>
void run_pulse(
    const Case (&cases)[Cases],
    const Change (&changes)[Changes],
    const Call (&calls)[Calls],
    int32_t plays
) {
    for (auto& c : cases) {
        const char* name = c.name;
        const auto queued = static_cast<uint32_t>(c.ticker_n);
        const uint32_t saved = (c.global0_kind ? 1u : 0u) + (c.global1_kind ? 1u : 0u);
        Screen s(
            queued,
            static_cast<uint32_t>(c.ticker_m),
            saved,
            queued ? c.queue0_kind : 1,
            queued ? c.queue0_style : 1
        );
        auto& t = s.ticker;
        t.window.width = c.ticker_width;
        t.window.enabled = c.ticker_enabled;
        t.text_width = c.ticker_w;
        t.text_height = c.ticker_h;
        t.x = c.ticker_x;
        t.y = c.ticker_y;
        t.held = c.ticker_hold;
        t.tip_sound = c.ticker_sound;
        t.alert_sound = c.ticker_alert;
        t.current = {
            c.ticker_kind,
            static_cast<uint32_t>(c.ticker_speed),
            static_cast<uint32_t>(c.ticker_time),
            c.ticker_style
        };
        if (c.ticker_length) {
            t.current.text = 1;
            t.current.length = static_cast<uint32_t>(c.ticker_length);
            t.current.capacity = static_cast<uint32_t>(c.ticker_capacity);
        }
        s.state.alerts_played = plays;
        s.state.strings[0].owners = c.line_owners + 1u;
        oa::base::rand15::rand15_seed(c.thread_seed);
        const auto before = t;
        gui_layout_text_line(t, s.state, s.hooks);
        verify<Change, Call>(
            s,
            name,
            std::span(changes).subspan(c.first_change, c.change_count),
            std::span(calls).subspan(c.first_call, c.call_count),
            before,
            c.thread_seed,
            c.line_owners,
            t.queue,
            buffer_queue,
            false
        );
        CASE_CHECK(
            s.state.alerts_played == (c.plays_written ? static_cast<int32_t>(c.plays_after) : plays)
        );
        CASE_CHECK(s.state.announcements.count == saved);
    }
}

void test_recorded() {
    run_click(click_cases, click_changes, click_calls);
    run_enqueue(enqueue_cases, enqueue_changes, enqueue_calls);
    run_publish(publish_cases, publish_changes, publish_calls);
    run_pulse(pulse_plays_0_cases, pulse_plays_0_changes, pulse_plays_0_calls, 0);
    run_pulse(pulse_plays_1_cases, pulse_plays_1_changes, pulse_plays_1_calls, 1);
    run_pulse(pulse_plays_2_cases, pulse_plays_2_changes, pulse_plays_2_calls, 2);
}

/// Lines keep coming past the storage the screen gave: both stores grow and the list stays whole.
void test_growth() {
    Screen s;
    s.state.nodes.resize(11);
    s.state.strings.resize(2);
    s.state.strings[0].owners = 0;
    for (int i = 0; i < 20; ++i)
        OA_CHECK(
            queue_ticker_line(s.ticker, s.state, 2, ("line " + std::to_string(i)).c_str()) == 1
        );
    OA_CHECK(s.ticker.queue.count == 20);
    OA_CHECK(s.state.nodes.size() > 11 && s.state.strings.size() > 2);
    auto id = s.node(1).next;
    for (int i = 19; i >= 0; --i) {
        const auto& n = s.node(id);
        OA_CHECK(s.node(n.next).previous == id);
        OA_CHECK(s.state.strings.at(n.line.text - 1).bytes == "line " + std::to_string(i));
        id = n.next;
    }
    OA_CHECK(id == 1);
}

/// A text with the most owners is copied into a new string, which the store grows to hold.
void test_copy_grows() {
    Screen s(0, 1);
    s.state.strings.resize(1);
    s.state.strings[0].owners = 255;
    OA_CHECK(click_text_ticker(s.ticker, s.state, 0) == 1);
    OA_CHECK(s.state.strings.size() == 2 && s.state.strings[1].owners == 1);
    OA_CHECK(s.state.strings[1].bytes == shared_text && s.state.strings[0].owners == 255);
    OA_CHECK(s.node(s.node(1).next).line.text == 2);
}

void queue_when_nodes_full() {
    Screen s;
    s.state.nodes.resize(1);
    s.state.limit = 1;
    queue_ticker_line(s.ticker, s.state, 2, "");
}

void queue_when_strings_full() {
    Screen s;
    s.state.strings.resize(1);
    s.state.strings[0].owners = 1;
    s.state.limit = 1;
    queue_ticker_line(s.ticker, s.state, 2, "text");
}

void queue_into_missing_slot() {
    Screen s;
    s.state.nodes.resize(3);
    s.ticker.queue.sentinel = 6;
    queue_ticker_line(s.ticker, s.state, 2, "");
}

void test_storage_limits() {
    oa::test::expect_abort("ticker lines full\n", queue_when_nodes_full);
    oa::test::expect_abort("ticker strings full\n", queue_when_strings_full);
    oa::test::expect_abort("invalid ticker slot\n", queue_into_missing_slot);
}

} // namespace

int main() {
    // A one-pulse change to either interval leaves the same 15-bit draws eligible.
    OA_CHECK(ticker_alert_interval == 2000.0f);
    OA_CHECK(ticker_tip_interval == 8000.0f);
    OA_CHECK(ticker_store_limit == 65536);
    test_storage_limits();
    test_recorded();
    test_growth();
    test_copy_grows();
    return oa::test::check_exit_status();
}
