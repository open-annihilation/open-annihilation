// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle-room chat against the recorded games. Each captured chat line goes
// through the room the game itself uses: the room accepts it, holds it in
// its chat list in order, and hands it to the screen in that order through
// the application's own LAN binding. A line the room sends carries the
// recorded line's bytes: the type, the text and its terminator, with zero
// bytes after it. The recorded line's later bytes are what an earlier record
// left in that machine's buffer, so they are not part of the line.

#include "loopback_address.hpp"
#include "capture_records.hpp"
#include "lan.hpp"
#include "runtime_calls.hpp"

#include "oa/app/shell/web_address_opener.hpp"
#include "oa/kingdoms/app/multiplayer_fixture.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/screens_multiplayer.hpp"
#include "oa/platform/system.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/quiet_game_services.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <streambuf>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#if defined(__linux__)
#include <unistd.h>
#endif

namespace {

/// The shell of every run and room here, which does nothing for them.
oa::test::QuietGameServices quiet{};

using namespace oa::kingdoms;
namespace records = netgame::records;
namespace app = oa::kingdoms::app;
namespace screens = ui::screens_multiplayer;

constexpr uint8_t chat = 0x05;

bool failed() {
    return oa::test::failed_checks() != 0;
}

/// Chat lines in capture order, split by the machine that sent them.
/// Each machine registered its own address as its player name.
struct Filed {
    std::vector<std::vector<uint8_t>> host_sent;
    std::vector<std::vector<uint8_t>> guest_sent;
    std::string host_player;
    std::string guest_player;
};

std::string dotted(std::array<uint8_t, 4> ip) {
    return std::to_string(ip[0]) + "." + std::to_string(ip[1]) + "." + std::to_string(ip[2]) + "." +
           std::to_string(ip[3]);
}

bool read_capture(const std::filesystem::path& path, Filed& filed) {
    app::test_capture::CaptureRecords captured;
    if (!app::test_capture::read_room_capture(path, captured))
        return false;
    filed.host_player = dotted(captured.host_ip);
    for (const auto& [source, record] : captured.records) {
        if (source != captured.host_ip && filed.guest_player.empty())
            filed.guest_player = dotted(source);
        if (record.empty() || record[0] != chat)
            continue;
        (source == captured.host_ip ? filed.host_sent : filed.guest_sent).push_back(record);
    }
    return !filed.guest_player.empty();
}

std::string chat_text(const std::vector<uint8_t>& record) {
    std::string text;
    for (std::size_t index = 1; index < record.size() && record[index]; ++index)
        text += static_cast<char>(record[index]);
    return text;
}

/// The bytes of the line itself: the type, the text and its terminator.
bool line_bytes_match(const std::vector<uint8_t>& got, const std::vector<uint8_t>& recorded) {
    if (got.size() != recorded.size() || got.empty())
        return false;
    const auto text = chat_text(recorded);
    const std::size_t line = 1 + text.size() + 1;
    if (got.size() < line)
        return false;
    return std::memcmp(got.data(), recorded.data(), line) == 0 &&
           std::all_of(
               got.begin() + static_cast<std::ptrdiff_t>(line), got.end(), [](uint8_t byte) {
                   return byte == 0;
               }
           );
}

/// One side of a recorded room: the peer's lines land in the chat list, and
/// the room's own send carries the recorded line's bytes.
void check_side(const Filed& filed, bool hosting) {
    const auto& peer_lines = hosting ? filed.guest_sent : filed.host_sent;
    const auto& own_lines = hosting ? filed.host_sent : filed.guest_sent;
    OA_CHECK(!peer_lines.empty());
    OA_CHECK(!own_lines.empty());
    if (peer_lines.empty() || own_lines.empty())
        return;
    std::ostringstream out;
    app::LanRoom room(hosting, out, quiet);
    app::LoadProbe::arm(room, hosting ? 1 : 2, hosting ? 2 : 1);
    static_cast<void>(app::LoadProbe::take_sent(room));
    for (const auto& record : peer_lines) {
        OA_CHECK(app::LoadProbe::accept_record(room, record));
        app::LoadProbe::feed(room, record);
        OA_CHECK(app::LoadProbe::dispatch(room));
    }
    const auto lines = room.chat_lines();
    OA_CHECK(lines.size() == peer_lines.size());
    const auto count = std::min(lines.size(), peer_lines.size());
    for (std::size_t index = 0; index < count; ++index) {
        OA_CHECK(lines[index].seat == 1);
        OA_CHECK(lines[index].text == chat_text(peer_lines[index]));
    }
    // The screen takes the same lines in the same order, then no more.
    for (const auto& record : peer_lines) {
        uint32_t seat{};
        std::string text;
        OA_CHECK(room.take_chat(seat, text));
        OA_CHECK(seat == 1);
        OA_CHECK(text == chat_text(record));
    }
    uint32_t seat{};
    std::string text;
    OA_CHECK(!room.take_chat(seat, text));

    OA_CHECK(!room.send_chat("").empty());
    OA_CHECK(app::LoadProbe::take_sent(room).empty());
    OA_CHECK(room.send_chat(chat_text(own_lines.front())).empty());
    const auto sent = app::LoadProbe::take_sent(room);
    OA_CHECK(sent.size() == 1);
    if (sent.size() == 1) {
        if (!line_bytes_match(sent.front(), own_lines.front()))
            std::printf("room-chat sent line differs from the recorded line\n");
        OA_CHECK(line_bytes_match(sent.front(), own_lines.front()));
    }
}

/// A line one engine room sends is the next line in the other room's list.
void two_rooms_chat() {
    std::ostringstream host_out, guest_out;
    app::LanRoom host(true, host_out, quiet);
    app::LanRoom guest(false, guest_out, quiet);
    app::LoadProbe::arm(host, 1, 2);
    app::LoadProbe::arm(guest, 2, 1);
    static_cast<void>(app::LoadProbe::take_sent(host));
    static_cast<void>(app::LoadProbe::take_sent(guest));
    OA_CHECK(host.send_chat("hello room").empty());
    OA_CHECK(host.send_chat("again room").empty());
    const auto sent = app::LoadProbe::take_sent(host);
    OA_CHECK(sent.size() == 2);
    if (sent.size() != 2)
        return;
    for (const auto& record : sent) {
        app::LoadProbe::feed(guest, record);
        OA_CHECK(app::LoadProbe::dispatch(guest));
    }
    const auto lines = guest.chat_lines();
    OA_CHECK(lines.size() == 2);
    if (lines.size() == 2) {
        OA_CHECK(lines[0].seat == 1);
        OA_CHECK(lines[0].text == "hello room");
        OA_CHECK(lines[1].seat == 1);
        OA_CHECK(lines[1].text == "again room");
    }
    // The screen takes both lines in order, then no more.
    for (const char* expected : {"hello room", "again room"}) {
        uint32_t seat{};
        std::string text;
        OA_CHECK(guest.take_chat(seat, text));
        OA_CHECK(seat == 1);
        OA_CHECK(text == expected);
    }
    uint32_t seat{};
    std::string text;
    OA_CHECK(!guest.take_chat(seat, text));
    OA_CHECK(guest.send_chat("hello back").empty());
    const auto reply = app::LoadProbe::take_sent(guest);
    OA_CHECK(reply.size() == 1);
    if (reply.size() != 1)
        return;
    app::LoadProbe::feed(host, reply.front());
    OA_CHECK(app::LoadProbe::dispatch(host));
    const auto host_lines = host.chat_lines();
    OA_CHECK(host_lines.size() == 1);
    if (host_lines.size() == 1) {
        OA_CHECK(host_lines[0].seat == 1);
        OA_CHECK(host_lines[0].text == "hello back");
    }
}

/// A line that arrives after the room has handed over to the match is
/// admitted, but it does not join the room's list.
void in_play_line_stays_out_of_the_room_list() {
    for (const auto stage : {app::LanStage::starting, app::LanStage::placed}) {
        std::ostringstream out;
        app::LanRoom room(true, out, quiet);
        app::LoadProbe::arm(room, 1, 2);
        static_cast<void>(app::LoadProbe::take_sent(room));
        app::LoadProbe::reach(room, stage);
        std::vector<uint8_t> record(records::kingdoms_record_layout().length[chat], 0);
        record[0] = chat;
        std::memcpy(record.data() + 1, "in play", 8);
        OA_CHECK(app::LoadProbe::accept_record(room, record));
        app::LoadProbe::feed(room, record);
        OA_CHECK(app::LoadProbe::dispatch(room));
        OA_CHECK(room.chat_lines().empty());
        uint32_t seat{};
        std::string text;
        OA_CHECK(!room.take_chat(seat, text));
    }
    // Combat records with no match bound are refused at the same gate, and
    // admitted once the match services are bound.
    std::ostringstream out;
    app::LanRoom room(true, out, quiet);
    app::LoadProbe::arm(room, 1, 2);
    for (const uint8_t type : {uint8_t{0x0b}, uint8_t{0x0f}, uint8_t{0x10}}) {
        std::vector<uint8_t> record(records::kingdoms_record_layout().length[type], 0);
        record[0] = type;
        OA_CHECK(!app::LoadProbe::accept_record(room, record));
    }
    KingdomsNetSession network{};
    sim::core::units::UnitEnv world{};
    std::array<KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_RECORD_COUNT> infos{};
    std::array<uint8_t, 299> packet{};
    records::Session events{app::LoadProbe::game(room), network, world, infos, packet};
    app::LoadProbe::bind_events(room, events);
    for (const uint8_t type : {uint8_t{0x0b}, uint8_t{0x0f}, uint8_t{0x10}}) {
        std::vector<uint8_t> record(records::kingdoms_record_layout().length[type], 0);
        record[0] = type;
        OA_CHECK(app::LoadProbe::accept_record(room, record));
    }
    // The room names its seats, and no seat past the last one.
    OA_CHECK(room.player_name(0) == "Host");
    OA_CHECK(room.player_name(1) == "Join");
    OA_CHECK(room.player_name(static_cast<uint32_t>(std::size(room.game().players))).empty());
}

#if defined(__linux__)
/// Restores one environment variable on exit from a scope.
struct ScopedEnv {
    std::string name;
    std::optional<std::string> previous;

    ScopedEnv(std::string key, const char* value)
        : name(std::move(key)), previous(oa::platform::environment_value(name.c_str())) {
        if (value != nullptr)
            static_cast<void>(::setenv(name.c_str(), value, 1));
        else
            static_cast<void>(::unsetenv(name.c_str()));
    }

    ~ScopedEnv() {
        if (previous)
            static_cast<void>(::setenv(name.c_str(), previous->c_str(), 1));
        else
            static_cast<void>(::unsetenv(name.c_str()));
    }
};

/// Collects a room's output and signals as soon as the host starts listening.
class ListeningLog final : public std::streambuf {
  public:

    std::atomic<bool> listening{};

    std::string str() const { return text_; }

  protected:

    int_type overflow(int_type ch) override {
        if (ch == traits_type::eof())
            return ch;
        text_.push_back(static_cast<char>(ch));
        if (ch == '\n' && text_.find("Kingdoms host listening\n") != std::string::npos)
            listening.store(true);
        return ch;
    }

  private:

    std::string text_;
};

/// Headless loopback exchange with and without OA_KINGDOMS_ROOM_CHAT.
void loopback_setup_exchanges_room_chat() {
    const auto address = oa::kingdoms::app::tests::loopback_address;
    const auto run_pair =
        [&](int base, const char* line, std::string& host_log, std::string& guest_log) {
            ScopedEnv env("OA_KINGDOMS_ROOM_CHAT", line);
            const auto host_ip = address(base);
            const auto guest_ip = address(base + 1);
            ListeningLog host_buf;
            std::ostream host_stream(&host_buf);
            std::string host_error;
            std::string guest_error;
            std::thread host([&] {
                host_error =
                    app::exchange_lan_setup(true, host_stream, quiet, host_ip, "", "", "", "");
            });
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
            while (!host_buf.listening.load() && std::chrono::steady_clock::now() < deadline)
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            std::ostringstream guest_stream;
            guest_error =
                app::exchange_lan_setup(false, guest_stream, quiet, guest_ip, host_ip, "", "", "");
            host.join();
            host_log = host_buf.str();
            guest_log = guest_stream.str();
            OA_CHECK(host_error.empty());
            OA_CHECK(guest_error.empty());
        };

    std::string host_plain;
    std::string guest_plain;
    run_pair(71, nullptr, host_plain, guest_plain);
    OA_CHECK(host_plain.find("Kingdoms room chat ") == std::string::npos);
    OA_CHECK(guest_plain.find("Kingdoms room chat ") == std::string::npos);

    std::string host_chat;
    std::string guest_chat;
    run_pair(73, "hello loopback", host_chat, guest_chat);
    OA_CHECK(host_chat.find("Kingdoms room chat Join: hello loopback\n") != std::string::npos);
    OA_CHECK(guest_chat.find("Kingdoms room chat Host: hello loopback\n") != std::string::npos);
}
#endif

std::size_t index_of(const screens::Screens& screen, std::string_view name) {
    for (std::size_t i = 0; i < screen.controls().size(); ++i)
        if (screen.controls()[i].name.text == name)
            return i;
    OA_CHECK(false);
    return screen.controls().size();
}

bool displays(const oa::formats::gui::Widget& widget, std::string_view text) {
    if (widget.state >= 0 && static_cast<std::size_t>(widget.state) < widget.texts.size() &&
        widget.texts[widget.state].text.text == text)
        return true;
    return std::ranges::any_of(widget.children, [&](const auto& child) {
        return displays(child, text);
    });
}

/// Before a room exists, bind_lan's chat callbacks stay harmless and empty.
void bind_lan_without_room() {
    app::Runtime runtime(quiet);
    app::bind_lan(runtime);
    OA_CHECK(runtime.session.context == &runtime);
    OA_CHECK(runtime.session.chat != nullptr);
    OA_CHECK(runtime.session.receive_chat != nullptr);
    OA_CHECK(runtime.session.player_name != nullptr);
    runtime.session.chat(runtime.session.context, "ignored");
    uint32_t seat = 99;
    std::string text = "kept";
    OA_CHECK(!runtime.session.receive_chat(runtime.session.context, seat, text));
    OA_CHECK(seat == 99);
    OA_CHECK(text == "kept");
    OA_CHECK(runtime.session.player_name(runtime.session.context, 0).empty());
}

#if defined(OA_TEST_WEB_LINKS)
/// bind_lan installs the run's web links. A run without a window keeps the
/// address, and the opener goes with the run.
void bind_lan_installs_the_web_links() {
    const char* const address = "https://example.test/register";
    const app::Launch windowless = [] {
        app::Launch launch;
        launch.headless = true;
        return launch;
    }();
    for (const app::Launch* launch : {static_cast<const app::Launch*>(nullptr), &windowless}) {
        {
            app::Runtime runtime(quiet);
            runtime.launch = launch;
            app::bind_lan(runtime);
            const auto opener = oa::app::installed_web_address_opener();
            OA_CHECK(opener.context == &runtime.web_links.requests);
            OA_CHECK(oa::app::open_web_address_with(address, opener));
            OA_CHECK(runtime.web_links.requests == std::vector<std::string>{address});
        }
        OA_CHECK(oa::app::installed_web_address_opener().open == nullptr);
    }
}
#endif

/// One recorded room on its battle screen, bound through the product's
/// `bind_lan`: typing sends through the room, and the room's lines appear in
/// the list beside the sender's name.
void screen_side(const Filed& filed, bool hosting, oa::AssetStore& assets) {
    const auto& peer_lines = hosting ? filed.guest_sent : filed.host_sent;
    const auto& own_lines = hosting ? filed.host_sent : filed.guest_sent;
    const std::string& peer_name = hosting ? filed.guest_player : filed.host_player;
    const std::string& own_name = hosting ? filed.host_player : filed.guest_player;
    if (peer_lines.empty() || own_lines.empty())
        return;
    std::ostringstream out;
    app::Runtime runtime(quiet);
    runtime.lan = std::make_unique<app::LanRoom>(hosting, out, quiet);
    auto& room = *runtime.lan;
    app::LoadProbe::arm(room, hosting ? 1 : 2, hosting ? 2 : 1);
    static_cast<void>(app::LoadProbe::take_sent(room));
    auto& game = app::LoadProbe::game(room);
    for (uint8_t slot = 0; slot < 2; ++slot) {
        auto& player = game.players[slot];
        const std::string& name = slot == 0 ? own_name : peer_name;
        std::snprintf(player.name, sizeof player.name, "%s", name.c_str());
    }

    app::bind_lan(runtime);
    runtime.session.launch = {1, "Ari", "Isles", "Cloud"};
    app::fixture::bind_chat_font(runtime.session, assets);
    screens::Screens screen(assets, runtime.session);
    OA_CHECK(screen.open("battlemenumulti"));
    OA_CHECK(screen.current() == "battlemenumulti");
    for (const auto& record : peer_lines) {
        OA_CHECK(app::LoadProbe::accept_record(room, record));
        app::LoadProbe::feed(room, record);
        OA_CHECK(app::LoadProbe::dispatch(room));
    }
    while (screen.update()) {
    }
    const auto& list = screen.controls()[index_of(screen, "UserChat")];
    OA_CHECK(list.item_count == static_cast<int>(peer_lines.size()));
    for (std::size_t index = 0; index < peer_lines.size() && 2 * index + 1 < list.children.size();
         ++index) {
        OA_CHECK(displays(list.children[2 * index], peer_name + ":"));
        OA_CHECK(displays(list.children[2 * index + 1], chat_text(peer_lines[index])));
    }
    const std::string typed = chat_text(own_lines.front());
    for (char letter : typed)
        OA_CHECK(screen.key(letter) == screens::Action::none);
    OA_CHECK(screen.key(13) == screens::Action::chat);
    OA_CHECK(screen.controls()[index_of(screen, "Chat")].edit_text.text.empty());
    const auto sent = app::LoadProbe::take_sent(room);
    OA_CHECK(sent.size() == 1);
    if (sent.size() == 1)
        OA_CHECK(line_bytes_match(sent.front(), own_lines.front()));
}

/// With a match bound, its player names win over the room's name service.
void screen_match_names_win(oa::AssetStore& assets) {
    std::ostringstream out;
    app::Runtime runtime(quiet);
    runtime.lan = std::make_unique<app::LanRoom>(true, out, quiet);
    auto& room = *runtime.lan;
    app::LoadProbe::arm(room, 1, 2);
    static_cast<void>(app::LoadProbe::take_sent(room));
    auto& game = app::LoadProbe::game(room);
    std::snprintf(game.players[0].name, sizeof game.players[0].name, "%s", "HostName");
    std::snprintf(game.players[1].name, sizeof game.players[1].name, "%s", "GuestName");
    KingdomsNetSession network{};
    sim::core::units::UnitEnv world{};
    std::array<KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_RECORD_COUNT> infos{};
    std::array<uint8_t, 299> packet{};
    records::Session match{game, network, world, infos, packet};

    app::bind_lan(runtime);
    runtime.session.launch = {1, "Ari", "Isles", "Cloud"};
    runtime.session.match = &match;
    runtime.session.player_name = [](void*, uint32_t) -> std::string { return "WrongName"; };
    app::fixture::bind_chat_font(runtime.session, assets);
    screens::Screens screen(assets, runtime.session);
    OA_CHECK(screen.open("battlemenumulti"));
    std::vector<uint8_t> record(records::kingdoms_record_layout().length[chat], 0);
    record[0] = chat;
    std::memcpy(record.data() + 1, "hello", 6);
    app::LoadProbe::feed(room, record);
    OA_CHECK(app::LoadProbe::dispatch(room));
    while (screen.update()) {
    }
    const auto& list = screen.controls()[index_of(screen, "UserChat")];
    OA_CHECK(list.item_count == 1 && list.children.size() == 2);
    if (list.children.size() == 2) {
        OA_CHECK(displays(list.children[0], "GuestName:"));
        OA_CHECK(!displays(list.children[0], "WrongName:"));
        OA_CHECK(displays(list.children[1], "hello"));
    }
}

/// With no match and no name service, a guest line keeps an empty name and
/// the player's own line keeps the hosted name.
void screen_fallback_names(oa::AssetStore& assets) {
    std::ostringstream out;
    app::Runtime runtime(quiet);
    runtime.lan = std::make_unique<app::LanRoom>(true, out, quiet);
    auto& room = *runtime.lan;
    app::LoadProbe::arm(room, 1, 2);
    static_cast<void>(app::LoadProbe::take_sent(room));

    app::bind_lan(runtime);
    runtime.session.player_name = nullptr;
    app::fixture::bind_chat_font(runtime.session, assets);
    screens::Screens screen(assets, runtime.session);
    OA_CHECK(screen.pointer(488, 418, true) == screens::Action::none);
    OA_CHECK(screen.pointer(488, 418, false) == screens::Action::none);
    OA_CHECK(screen.current() == "hostgame");
    // Past Password to Player Name.
    for (char letter : std::string_view("\t\tLocal"))
        OA_CHECK(screen.key(letter) == screens::Action::none);
    OA_CHECK(screen.key(13) == screens::Action::none);
    for (char letter : std::string_view("Game"))
        OA_CHECK(screen.key(letter) == screens::Action::none);
    if (screen.key(13) != screens::Action::host) {
        for (char letter : std::string_view("May"))
            OA_CHECK(screen.key(letter) == screens::Action::none);
        OA_CHECK(screen.key(13) == screens::Action::host);
    }
    OA_CHECK(screen.current() == "battlemenumulti");
    OA_CHECK(screen.hosted().player == "Local");
    std::vector<uint8_t> record(records::kingdoms_record_layout().length[chat], 0);
    record[0] = chat;
    std::memcpy(record.data() + 1, "ping", 5);
    app::LoadProbe::feed(room, record);
    OA_CHECK(app::LoadProbe::dispatch(room));
    while (screen.update()) {
    }
    for (char letter : std::string_view("pong"))
        OA_CHECK(screen.key(letter) == screens::Action::none);
    OA_CHECK(screen.key(13) == screens::Action::chat);
    const auto& list = screen.controls()[index_of(screen, "UserChat")];
    OA_CHECK(list.item_count == 2 && list.children.size() == 4);
    if (list.children.size() == 4) {
        OA_CHECK(displays(list.children[0], ":"));
        OA_CHECK(!displays(list.children[0], "Local:"));
        OA_CHECK(displays(list.children[1], "ping"));
        OA_CHECK(displays(list.children[2], "Local:"));
        OA_CHECK(displays(list.children[3], "pong"));
    }
}

/// One machine in the installed online battle room.
struct OnlineRoom {
    std::ostringstream log;
    oa::kingdoms::platform::Options preferences;
    app::MenuPanels panels;
    netgame::lobby::BattleRoomMenu controls{};
    app::Runtime runtime{quiet};

    OnlineRoom(oa::AssetStore& assets, bool hosting) : panels(assets, preferences, quiet, nullptr) {
        runtime.lan = std::make_unique<app::LanRoom>(hosting, log, quiet);
        app::LoadProbe::arm(*runtime.lan, hosting ? 1 : 2, hosting ? 2 : 1);
        static_cast<void>(app::LoadProbe::take_sent(*runtime.lan));
        app::fixture::bind_chat_font(runtime.session, assets);
        panels.open(app::menu::Destination::machine, &controls, 1, 1);
        OA_CHECK(panels.root.has_value());
        // The room draws the list's bar after the list.
        if (panels.root) {
            runtime.panel_root = *panels.root;
            ui::gui::panel::flatten(runtime.panel_root);
        }
        runtime.menu = std::make_unique<app::MenuInput>(runtime.panel_root);
        runtime.war_room_launch_active = runtime.in_room = true;
        OA_CHECK(runtime.room_open());
    }

    /// Types a line and presses Enter.
    void say(std::string_view line) {
        using app::MenuEvent;
        for (char letter : line)
            static_cast<void>(runtime.menu->handle({MenuEvent::Kind::key, 0, 0, letter}));
        OA_CHECK(runtime.menu->edit_text() == line);
        static_cast<void>(
            runtime.menu->handle({MenuEvent::Kind::key, 0, 0, app::menu_keys::enter})
        );
        OA_CHECK(runtime.menu->take_action() == app::MenuAction::chat);
        OA_CHECK(app::runtime_calls::take_room_line(runtime));
        OA_CHECK(runtime.menu->edit_text().empty());
    }

    /// Takes what the other machine sent and shows it.
    bool hear(OnlineRoom& other) {
        for (const auto& record : app::LoadProbe::take_sent(*other.runtime.lan)) {
            app::LoadProbe::feed(*runtime.lan, record);
            OA_CHECK(app::LoadProbe::dispatch(*runtime.lan));
        }
        return app::runtime_calls::take_room_chat(runtime);
    }

    /// The chat list's box.
    const oa::formats::gui::Widget& list() {
        auto* found = ui::gui::panel::find(runtime.panel_root, "UserChat");
        OA_CHECK(found != nullptr);
        return found != nullptr ? *found : runtime.panel_root;
    }

    /// The words of a row of the chat list.
    std::string row(std::size_t index) {
        const auto& rows = list().children;
        OA_CHECK(index < rows.size() && !rows[index].texts.empty());
        return index < rows.size() && !rows[index].texts.empty()
                   ? rows[index].texts.front().text.text
                   : std::string{};
    }
};

/// In the online battle room a line one player types reaches the other one's
/// list, and both lists show it with its writer's name.
void online_rooms_chat(oa::AssetStore& assets) {
    OnlineRoom host(assets, true);
    OnlineRoom guest(assets, false);
    host.say("hello, room");
    OA_CHECK(host.list().item_count == 1 && host.row(0) == "Host: hello, room");
    OA_CHECK(guest.list().item_count == 0);
    OA_CHECK(guest.hear(host));
    // The guest's own seat is the first of its machine, so its host has the other name.
    const auto writer = guest.runtime.lan->player_name(1);
    OA_CHECK(guest.list().item_count == 1 && guest.row(0) == writer + ": hello, room");
    guest.say("hello back");
    OA_CHECK(host.hear(guest));
    OA_CHECK(host.list().item_count == 2 && guest.list().item_count == 2);
    OA_CHECK(host.row(1) == host.runtime.lan->player_name(1) + ": hello back");
    OA_CHECK(!host.hear(guest));

    // The recorder's command stays on the machine it is typed on.
    host.say(".record evening");
    OA_CHECK(app::LoadProbe::take_sent(*host.runtime.lan).empty());
    OA_CHECK(host.list().item_count == 2);

    // A long line takes more rows and loses nothing.
    const std::string sentence =
        "shall we take the bridge together, or hold the gate until the dragons arrive?";
    host.say(sentence);
    OA_CHECK(guest.hear(host));
    const auto rows = static_cast<std::size_t>(guest.list().item_count);
    OA_CHECK(rows > 3);
    std::string joined;
    for (std::size_t row = 2; row < rows; ++row)
        joined += guest.row(row);
    std::erase(joined, ' ');
    auto expected = writer + ":" + sentence;
    std::erase(expected, ' ');
    OA_CHECK(joined == expected);

    // A full list follows its newest line until the player scrolls back.
    for (int line = 0; line < 30; ++line)
        host.say("line " + std::to_string(line));
    OA_CHECK(guest.hear(host));
    auto& shown = guest.list();
    OA_CHECK(shown.last_row == shown.item_count - 1);
    app::MenuEvent wheel{app::MenuEvent::Kind::wheel, shown.x + 5, shown.y + 5};
    wheel.notches = 100;
    OA_CHECK(
        ui::gui::panel::wheel(
            guest.runtime.panel_root, wheel.x, wheel.y, app::runtime_calls::wheel_rows(wheel)
        )
    );
    OA_CHECK(shown.first_row == 0);
    host.say("one more");
    OA_CHECK(guest.hear(host));
    OA_CHECK(shown.first_row == 0);

    // The bar's lower arrow goes down one row, and the lines that come while it is
    // held are in the list once it is let go.
    const auto pointer = [&](app::MenuEvent::Kind kind) {
        const auto& arrow = *(&shown + 4);
        return app::take_room_slider(
            guest.runtime, {kind, arrow.x + arrow.width / 2, arrow.y + arrow.height / 2}
        );
    };
    OA_CHECK(pointer(app::MenuEvent::Kind::press) == true);
    OA_CHECK(shown.first_row == 1);
    const auto before = shown.item_count;
    host.say("while held");
    OA_CHECK(guest.hear(host));
    OA_CHECK(shown.item_count == before);
    OA_CHECK(pointer(app::MenuEvent::Kind::release) == true);
    OA_CHECK(shown.item_count == before + 1 && shown.first_row == 1);
}

} // namespace

int main() {
    two_rooms_chat();
    in_play_line_stays_out_of_the_room_list();
    bind_lan_without_room();
#if defined(OA_TEST_WEB_LINKS)
    bind_lan_installs_the_web_links();
#endif
#if defined(__linux__)
    loopback_setup_exchanges_room_chat();
#else
    app::tests::leave_out_rooms("two machines that chat");
#endif
    if (failed())
        return oa::test::check_exit_status();
    const auto corpus = oa::test::kingdoms_corpus_directory();
    if (corpus.empty())
        oa::test::skip_test(
            "battle room chat captures", "set OA_KINGDOMS_CORPUS_DIR to the recordings directory"
        );
    for (const char* scenario : {"chat", "team-change"}) {
        const auto file = corpus / "captures" / scenario / "host.pcap";
        if (!std::filesystem::is_regular_file(file))
            oa::test::skip_test("battle room chat captures", "a chat capture is not in the corpus");
        Filed filed;
        OA_CHECK(read_capture(file, filed));
        if (failed())
            return oa::test::check_exit_status();
        check_side(filed, true);
        check_side(filed, false);
        if (failed())
            return oa::test::check_exit_status();
        std::printf("room-chat capture %s ran\n", scenario);
    }
    const auto installed = oa::test::kingdoms_game_directory();
    if (installed.empty()) {
        std::printf("skipped battle room chat screen: OA_KINGDOMS_GAME_DIR is not set\n");
        return oa::test::check_exit_status();
    }
    oa::AssetStore assets(installed);
    assets.discover(oa::kingdoms_discovery_plan());
    for (const char* scenario : {"chat", "team-change"}) {
        Filed filed;
        OA_CHECK(read_capture(corpus / "captures" / scenario / "host.pcap", filed));
        if (failed())
            return oa::test::check_exit_status();
        screen_side(filed, true, assets);
        screen_side(filed, false, assets);
        if (failed())
            return oa::test::check_exit_status();
        std::printf("room-chat screen %s ran\n", scenario);
    }
    online_rooms_chat(assets);
    screen_match_names_win(assets);
    screen_fallback_names(assets);
    std::printf("room-chat screen names ran\n");
    return oa::test::check_exit_status();
}
