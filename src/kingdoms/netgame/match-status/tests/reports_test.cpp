// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Skipped ground paths and the score and chat service.
#include "oa/kingdoms/netgame/match_status.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <string_view>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::netgame::match_status;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/netgame/match-status/tests/cases/reports_test.txt"
};

enum DiscardBuffer : int8_t { discard_path, discard_cursor, discard_wire, discard_game };

struct DiscardCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref input{};
    oa::test::Ref cursor_data{};
    uint32_t cursor_word{};
    uint32_t cursor_bit{};
    uint8_t wire_data[24]{};
    uint32_t game_x{};
    uint32_t game_z{};
    oa::test::Ref match{};
    oa::test::Ref result{};
    /// Index into discard_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& discard_cases = reference_file.cases<DiscardCase, 7>("discard");
inline const auto& discard_changes = reference_file.changes<132>("discard");

enum ChatBuffer : int8_t { chat_line, chat_game, chat_launch, chat_players, chat_people };

struct ChatCase {
    const char* name{};
    oa::test::Ref message{};
    uint8_t line_text[12]{};
    uint8_t game_seat{};
    uint8_t launch_online{};
    uint8_t launch_identifier[37]{};
    uint32_t launch_area{};
    oa::test::Ref players_slots[10]{};
    uint32_t people_first{};
    uint32_t people_last{};
    oa::test::Ref session{};
    uint32_t loaded{};
    uint32_t active{};
    uint32_t mask{};
    oa::test::Ref world{};
    oa::test::Ref directory{};
    oa::test::Ref callback{};
    uint32_t result{};
    /// Index into chat_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into chat_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ChatCalled : uint8_t {
    chat_calls_fill,
    chat_calls_online,
    chat_calls_upload,
    chat_calls_library
};

using ChatCall = oa::test::Call<ChatCalled, 4>;

inline const auto& chat_cases = reference_file.cases<ChatCase, 10>("chat");
inline const auto& chat_changes = reference_file.changes<1>("chat");
inline const auto& chat_calls = reference_file.calls<ChatCalled, 4, 24>("chat");

template <class T>
auto bytes_of(T& object) {
    return std::as_writable_bytes(std::span{&object, 1});
}

void check_discard() {
    for (const auto& c : discard_cases) {
        sim::movement::RemotePath path{};
        auto bytes = bytes_of(path);
        std::fill(bytes.begin(), bytes.end(), std::byte{0xa5});
        auto expected = path;
        expected.kind = 4;
        uint32_t cursor[3]{0, c.cursor_word, c.cursor_bit};
        for (auto change : std::span(discard_changes).subspan(c.first_change, c.change_count)) {
            if (change.buffer == discard_path)
                bytes_of(expected)[change.offset] = std::byte{change.value};
            else {
                OA_CHECK(change.buffer == discard_cursor);
                bytes_of(cursor)[change.offset] = std::byte{change.value};
            }
        }
        oa::netgame::BitReader reader{c.wire_data, sizeof c.wire_data, c.cursor_word, c.cursor_bit};
        const sim::core::remote::MapCoordBits widths{
            static_cast<int32_t>(c.game_x), static_cast<int32_t>(c.game_z)
        };
        auto& result = net_read_discarded_unit_delta(path, reader, widths);
        OA_CHECK(c.result.buffer == c.self.buffer && c.result.offset == 0 && &result == &path);
        OA_CHECK(std::memcmp(&path, &expected, sizeof path) == 0);
        OA_CHECK(reader.word_index == cursor[1] && reader.bit_position == cursor[2]);
        OA_CHECK(!oa::netgame::bit_reader_overrun(&reader));
        reader = {c.wire_data, 1, c.cursor_word, c.cursor_bit};
        net_read_discarded_unit_delta(path, reader, widths);
        if (cursor[1] || cursor[2] > 8)
            OA_CHECK(oa::netgame::bit_reader_overrun(&reader));
    }
    oa::netgame::BitReader empty{};
    sim::movement::RemotePath path{};
    net_read_discarded_unit_delta(path, empty, {9, 11});
    OA_CHECK(oa::netgame::bit_reader_overrun(&empty));
}

struct Delivery {
    const ChatCase& c;
    std::span<const ChatCall> calls{};
    ReportTables tables{};
    ReportLaunch launch{};
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    std::string_view scenario{};
    std::string line{};

    explicit Delivery(const ChatCase& record)
        : c(record), calls(std::span(chat_calls).subspan(c.first_call, c.call_count)),
          scenario(c.name), line(reinterpret_cast<const char*>(c.line_text)) {
        game->local_seat = c.game_seat;
        tables.active = c.active;
        tables.sends = c.mask;
        tables.library_loaded = c.loaded != 0;
        tables.launch = &launch;
        launch.online = c.launch_online;
        launch.area = c.launch_area;
        std::memcpy(launch.game_id, c.launch_identifier, 37);
    }

    ChatCall take(ChatCalled which, uint8_t arguments) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == which && call.argument_count == arguments);
        return call;
    }

    static int32_t fill(void* context, ReportTables& t, uint8_t full, uint8_t last) {
        auto& d = *static_cast<Delivery*>(context);
        const auto call = d.take(chat_calls_fill, 2);
        OA_CHECK(
            &t == &d.tables && call.arguments[0].offset == full && call.arguments[1].offset == last
        );
        t.seats[0].player.net_id = d.c.people_first;
        t.seats[9].player.net_id = d.c.people_last;
        if (d.scenario == "disabled during fill")
            t.sends = 0;
        if (d.scenario == "enabled during fill")
            t.active = 1;
        return static_cast<int32_t>(call.result.offset);
    }

    static uint8_t online(void* context, const ReportLaunch* session) {
        auto& d = *static_cast<Delivery*>(context);
        OA_CHECK(session == &d.launch);
        auto result = static_cast<uint8_t>(d.take(chat_calls_online, 0).result.offset);
        OA_CHECK(result == d.launch.online);
        return result;
    }

    static uint8_t
    upload(void* context, uint32_t area, const char* id, uint32_t net_id, std::string_view line) {
        auto& d = *static_cast<Delivery*>(context);
        const auto call = d.take(chat_calls_upload, 4);
        OA_CHECK(area == call.arguments[0].offset && call.arguments[1].buffer == -2);
        OA_CHECK(id != d.launch.game_id);
        const std::string copy(id, 37);
        OA_CHECK(std::memcmp(copy.data(), d.c.launch_identifier, 37) == 0);
        OA_CHECK(
            net_id == call.arguments[2].offset && call.arguments[3].buffer == d.c.message.buffer
        );
        OA_CHECK(std::string(line) == d.line);
        if (d.scenario == "library removed")
            d.tables.library_loaded = false;
        if (d.scenario == "new seat")
            d.game->local_seat = 9;
        return static_cast<uint8_t>(call.result.offset);
    }

    static uint32_t library(void* context, const ReportPlayer& player, std::string_view line) {
        auto& d = *static_cast<Delivery*>(context);
        const auto call = d.take(chat_calls_library, 2);
        OA_CHECK(call.arguments[0].buffer == chat_people);
        const auto seat = call.arguments[0].offset / 36;
        OA_CHECK(seat >= 0 && seat < 10 && &player == &d.tables.seats[seat].player);
        OA_CHECK(call.arguments[1].buffer == d.c.message.buffer && std::string(line) == d.line);
        return static_cast<uint32_t>(call.result.offset);
    }
};

void check_chat() {
    for (const auto& c : chat_cases) {
        Delivery d(c);
        ReportHooks hooks{
            &d,
            nullptr,
            nullptr,
            Delivery::fill,
            Delivery::online,
            Delivery::upload,
            Delivery::library
        };
        const auto result = net_submit_chat_report(*d.game, d.tables, d.line, hooks);
        OA_CHECK(result == c.result && d.calls.empty());
        uint8_t seat = c.game_seat;
        for (auto change : std::span(chat_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(
                change.buffer == chat_game && change.offset == offsetof(KingdomsGame, local_seat)
            );
            seat = change.value;
        }
        OA_CHECK(d.game->local_seat == seat);
    }
}

/// A chat line of a seat outside the table ends the program.
void check_local_report_seat() {
    oa::test::expect_not_implemented("local report seat", [] {
        auto game = std::make_unique<KingdomsGame>();
        game->local_seat = 10;
        ReportTables tables{};
        tables.library_loaded = true;
        ReportHooks hooks{};
        hooks.fill = [](void*, ReportTables&, uint8_t, uint8_t) { return 0; };
        hooks.library_chat = [](void*, const ReportPlayer&, std::string_view) { return 0u; };
        net_submit_chat_report(*game, tables, "line", hooks);
    });
}

// clang-format off
enum ReportTimerBuffer : int8_t { report_timer_session };

struct ReportTimerCase {
    const char* name{};
    uint8_t session_online{};
    int32_t session_countdown{};
    oa::test::Ref launch{};
    uint32_t loaded{};
    oa::test::Ref timer{};
    bool loaded_written{};
    uint32_t loaded_after{};
    /// Index into report_timer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into report_timer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReportTimerCalled : uint8_t { report_timer_calls_interval, report_timer_calls_event };

inline const auto& report_timer_cases = reference_file.cases<ReportTimerCase, 11>("report_timer");
inline const auto& report_timer_changes = reference_file.changes<5>("report_timer");
inline const auto& report_timer_calls = reference_file.calls<ReportTimerCalled, 2, 8>("report_timer");

// clang-format on

void check_timer() {
    for (const auto& c : report_timer_cases) {
        ReportLaunch launch{};
        launch.online = c.session_online;
        launch.countdown = c.session_countdown;
        auto expected = launch;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto change = report_timer_changes[c.first_change + i];
            OA_CHECK(change.buffer == report_timer_session);
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }

        struct Calls {
            uint32_t count{};
            std::array<ReportTimerCalled, 2> sequence{};
            int32_t event{};
            uint8_t routes{};
        } calls;

        ReportHooks hooks{};
        hooks.context = &calls;
        hooks.interval = [](void* ctx) {
            auto& log = *static_cast<Calls*>(ctx);
            log.sequence.at(log.count++) = report_timer_calls_interval;
        };
        hooks.submit = [](void* ctx, int32_t event, uint8_t routes) {
            auto& log = *static_cast<Calls*>(ctx);
            log.sequence.at(log.count++) = report_timer_calls_event;
            log.event = event;
            log.routes = routes;
            return 0u;
        };
        auto* session = c.launch.buffer == report_timer_session ? &launch : nullptr;
        core_step_countdown_timer(session, c.loaded != 0, hooks);
        OA_CHECK(std::memcmp(&launch, &expected, sizeof(launch)) == 0);
        OA_CHECK(calls.count == c.call_count);
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = report_timer_calls[c.first_call + i];
            OA_CHECK(calls.sequence[i] == call.called);
            if (call.called == report_timer_calls_event) {
                OA_CHECK(calls.event == call.arguments[0].offset);
                OA_CHECK(calls.routes == call.arguments[1].offset);
            }
        }
    }
}

// clang-format off
struct DirectEventCase {
    const char* name{};
    int32_t event{};
    uint8_t routes{};
    uint32_t library{};
    uint32_t active{};
    uint32_t result{};
    bool library_written{};
    uint32_t library_after{};
    bool active_written{};
    uint32_t active_after{};
};

inline const auto& direct_event_cases = reference_file.cases<DirectEventCase, 3>("direct_event");

// clang-format on

void check_direct_launch() {
    for (const auto& c : direct_event_cases) {
        ReportTables tables{};
        tables.library_loaded = c.library != 0;
        tables.active = c.active;
        OA_CHECK(net_submit_match_report(tables, c.event, c.routes, {}) == c.result);
    }
}

} // namespace

int main() {
    check_direct_launch();
    check_timer();
    check_discard();
    check_chat();
    check_local_report_seat();
    return oa::test::check_exit_status();
}
