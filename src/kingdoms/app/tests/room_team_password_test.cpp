// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle-room team changes and password-protected games against the recorded
// captures, through the room, multiplayer screens and application panel.

#include "capture_records.hpp"
#include "lan.hpp"
#include "menu_controls.hpp"
#include "runtime.hpp"

#include "oa/kingdoms/app/multiplayer_fixture.hpp"
#include "oa/kingdoms/app/start.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/netgame/lobby/seats.hpp"
#include "oa/kingdoms/netgame/session.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/ui/multiplayer.hpp"
#include "oa/kingdoms/ui/screens_multiplayer.hpp"
#include "oa/platform/system.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>
#if defined(__linux__)
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
namespace app = oa::kingdoms::app;
namespace lobby = netgame::lobby;
namespace mp = ui::multiplayer;
namespace screens = ui::screens_multiplayer;

constexpr uint8_t setup_record = 0x1e;
constexpr std::size_t side_byte_at = 1 + offsetof(KingdomsPlayerInfo, side);
constexpr std::size_t team_byte_at = 1 + offsetof(KingdomsPlayerInfo, block_after_copied_word);
constexpr std::size_t password_lo_at = 1 + offsetof(KingdomsPlayerInfo, block_after_stored_text);
constexpr std::size_t password_hi_at = password_lo_at + 1;
constexpr std::size_t flags_hi_at = 1 + offsetof(KingdomsPlayerInfo, flags_hi);

// Literal bytes from captures/password/host.pcap for password "secret".
constexpr uint8_t captured_password_lo = 0x3b;
constexpr uint8_t captured_password_hi = 0x1c;
constexpr uint8_t captured_password_flags_hi = 0x0c;
constexpr uint8_t unlocked_flags_hi = 0x08;
// Literal team bytes from captures/team-change/host.pcap: initial No Team (4), then Team 1 (0).
constexpr uint8_t captured_initial_team = 0x04;
constexpr uint8_t captured_changed_team = 0x00;

static_assert(team_byte_at == 139);
static_assert(password_lo_at == 150);
static_assert(password_hi_at == 151);
static_assert(flags_hi_at == 156);

bool failed() {
    return oa::test::failed_checks() != 0;
}

/// Every setup record (0x1e) from the host machine in one capture, in order.
bool read_host_setups(
    const std::filesystem::path& path, std::vector<std::vector<uint8_t>>& host_setups
) {
    app::test_capture::CaptureRecords captured;
    if (!app::test_capture::read_room_capture(path, captured))
        return false;
    host_setups.clear();
    for (const auto& [source, record] : captured.records) {
        if (source == captured.host_ip && !record.empty() && record[0] == setup_record)
            host_setups.push_back(record);
    }
    return !host_setups.empty();
}

/// First setup record emitted by a room in a batch of queued records.
const std::vector<uint8_t>* first_setup(const std::vector<std::vector<uint8_t>>& batch) {
    for (const auto& record : batch)
        if (!record.empty() && record[0] == setup_record)
            return &record;
    return nullptr;
}

std::size_t index_of(const screens::Screens& screen, std::string_view name) {
    for (std::size_t i = 0; i < screen.controls().size(); ++i)
        if (screen.controls()[i].name.text == name)
            return i;
    OA_CHECK(false);
    return screen.controls().size();
}

/// Finds the `PlayerTeam` control inside seat group `"0"`..`"7"`.
std::size_t seat_team_control(const screens::Screens& screen, uint32_t wanted_seat) {
    uint32_t seat = OA_KINGDOMS_PLAYER_COUNT;
    const auto controls = screen.controls();
    for (std::size_t i = 0; i < controls.size(); ++i) {
        const auto& w = controls[i];
        if (w.kind == oa::formats::gui::Kind::group_box) {
            seat = w.name.text.size() == 1 && w.name.text[0] >= '0' && w.name.text[0] <= '7'
                       ? static_cast<uint32_t>(w.name.text[0] - '0')
                       : OA_KINGDOMS_PLAYER_COUNT;
            continue;
        }
        if (seat == wanted_seat && w.name.text == "PlayerTeam")
            return i;
    }
    OA_CHECK(false);
    return controls.size();
}

void type(screens::Screens& screen, std::string_view text) {
    for (char ch : text)
        OA_CHECK(screen.key(ch) == screens::Action::none);
}

/// Room team changes send updated 0x1e records and update the peer's seat team.
void room_team_change_exchanges_settings() {
    std::ostringstream host_out, guest_out;
    app::LanRoom host(true, host_out);
    app::LanRoom guest(false, guest_out);
    OA_CHECK(host.seat_team(0) == captured_initial_team);
    OA_CHECK(guest.seat_team(0) == captured_initial_team);
    OA_CHECK(host.seat_team(OA_KINGDOMS_PLAYER_RECORD_COUNT) == captured_initial_team);
    OA_CHECK(host.seat_team(99) == captured_initial_team);

    app::LoadProbe::arm(host, 1, 2);
    app::LoadProbe::arm(guest, 2, 1);
    const auto initial_host = app::LoadProbe::take_sent(host);
    static_cast<void>(app::LoadProbe::take_sent(guest));
    const auto* opening = first_setup(initial_host);
    OA_CHECK(opening != nullptr);
    if (opening && opening->size() > team_byte_at)
        OA_CHECK((*opening)[team_byte_at] == captured_initial_team);

    // Out-of-range team values are refused without sending.
    OA_CHECK(!host.choose_team(5).empty());
    OA_CHECK(app::LoadProbe::take_sent(host).empty());

    // Changes before the room is seated are ignored without sending.
    app::LoadProbe::reach(host, app::LanStage::opening);
    OA_CHECK(host.choose_team(0).empty());
    OA_CHECK(app::LoadProbe::take_sent(host).empty());
    OA_CHECK(host.seat_team(0) == captured_initial_team);

    app::LoadProbe::reach(host, app::LanStage::seated);
    app::LoadProbe::reach(guest, app::LanStage::seated);
    app::LoadProbe::info(guest, 1).host = 1;

    for (const uint8_t chosen : {uint8_t{0}, uint8_t{1}, uint8_t{2}, uint8_t{3}, uint8_t{4}}) {
        OA_CHECK(host.choose_team(chosen).empty());
        OA_CHECK(host.seat_team(0) == chosen);
        const auto sent = app::LoadProbe::take_sent(host);
        OA_CHECK(sent.size() == 1);
        if (sent.size() == 1) {
            OA_CHECK(sent[0].size() == 1 + sizeof(KingdomsPlayerInfo));
            OA_CHECK(sent[0][0] == setup_record);
            OA_CHECK(sent[0][team_byte_at] == chosen);
            OA_CHECK(app::LoadProbe::accept_record(guest, sent[0]));
            app::LoadProbe::feed(guest, sent[0]);
            OA_CHECK(app::LoadProbe::dispatch(guest));
            OA_CHECK(guest.seat_team(1) == chosen);
        }
    }

    // A ready host can still change team; a ready guest cannot.
    app::LoadProbe::reach(host, app::LanStage::ready);
    OA_CHECK(host.choose_team(2).empty());
    OA_CHECK(host.seat_team(0) == 2);
    OA_CHECK(app::LoadProbe::take_sent(host).size() == 1);

    app::LoadProbe::reach(guest, app::LanStage::ready);
    OA_CHECK(guest.choose_team(1).empty());
    OA_CHECK(guest.seat_team(0) == captured_initial_team);
    OA_CHECK(app::LoadProbe::take_sent(guest).empty());
}

/// Hosting with a password writes `3b 1c 0c` into the 0x1e settings record.
void room_password_sets_settings_bytes() {
    std::ostringstream host_out, guest_out, plain_out;
    app::LanRoom host(true, host_out);
    app::LanRoom guest(false, guest_out);
    app::LanRoom plain(true, plain_out);

    OA_CHECK(!guest.password("secret"));
    OA_CHECK(!host.password(std::string(16, 'x')));
    OA_CHECK(host.password("0123456789abcde"));
    OA_CHECK(host.info(0).block_after_stored_text[0] == 0x07);
    OA_CHECK(host.info(0).block_after_stored_text[1] == 0x54);
    OA_CHECK(host.info(0).flags_hi == captured_password_flags_hi);

    OA_CHECK(host.password("secret"));
    OA_CHECK(host.info(0).block_after_stored_text[0] == captured_password_lo);
    OA_CHECK(host.info(0).block_after_stored_text[1] == captured_password_hi);
    OA_CHECK(host.info(0).flags_hi == captured_password_flags_hi);

    // Clearing the password returns to the unlocked bytes.
    OA_CHECK(host.password(""));
    OA_CHECK(host.info(0).block_after_stored_text[0] == 0x00);
    OA_CHECK(host.info(0).block_after_stored_text[1] == 0x00);
    OA_CHECK(host.info(0).flags_hi == unlocked_flags_hi);

    OA_CHECK(host.password("secret"));
    app::LoadProbe::arm(host, 1, 2);
    app::LoadProbe::arm(plain, 1, 2);

    // Once the room leaves idle, the password can no longer be changed.
    app::LoadProbe::reach(host, app::LanStage::waiting);
    OA_CHECK(!host.password("other"));

    const auto locked_sent = app::LoadProbe::take_sent(host);
    const auto plain_sent = app::LoadProbe::take_sent(plain);
    const auto* locked_setup = first_setup(locked_sent);
    const auto* plain_setup = first_setup(plain_sent);
    OA_CHECK(locked_setup != nullptr && plain_setup != nullptr);
    if (locked_setup && plain_setup) {
        OA_CHECK(locked_setup->size() == 1 + sizeof(KingdomsPlayerInfo));
        OA_CHECK((*locked_setup)[password_lo_at] == captured_password_lo);
        OA_CHECK((*locked_setup)[password_hi_at] == captured_password_hi);
        OA_CHECK((*locked_setup)[flags_hi_at] == captured_password_flags_hi);
        OA_CHECK((*plain_setup)[password_lo_at] == 0x00);
        OA_CHECK((*plain_setup)[password_hi_at] == 0x00);
        OA_CHECK((*plain_setup)[flags_hi_at] == unlocked_flags_hi);
    }
}

/// Before a room opens, bind_lan provides the password hash and harmless team callbacks.
void bind_lan_callbacks_without_room() {
    app::Runtime runtime;
    app::bind_lan(runtime);
    OA_CHECK(runtime.session.password_code != nullptr);
    if (runtime.session.password_code)
        OA_CHECK(
            static_cast<uint16_t>(runtime.session.password_code("secret")) ==
            static_cast<uint16_t>(
                captured_password_lo | (static_cast<uint16_t>(captured_password_hi) << 8)
            )
        );
    OA_CHECK(runtime.session.choose_team != nullptr);
    OA_CHECK(runtime.session.seat_team != nullptr);
    if (runtime.session.choose_team)
        OA_CHECK(runtime.session.choose_team(runtime.session.context, 0).empty());
    if (runtime.session.seat_team)
        OA_CHECK(runtime.session.seat_team(runtime.session.context, 0) == captured_initial_team);
}

/// Replays the team-change capture's settings bytes through `LanRoom::choose_team`.
void capture_team_change(const std::filesystem::path& file) {
    std::vector<std::vector<uint8_t>> host_setups;
    OA_CHECK(read_host_setups(file, host_setups));
    if (host_setups.empty())
        return;

    const std::vector<uint8_t>* initial = nullptr;
    const std::vector<uint8_t>* changed = nullptr;
    for (const auto& record : host_setups) {
        if (record.size() <= team_byte_at)
            continue;
        if (!initial)
            initial = &record;
        if (record[team_byte_at] == captured_changed_team && !changed)
            changed = &record;
    }
    OA_CHECK(initial != nullptr && changed != nullptr);
    if (!initial || !changed)
        return;
    OA_CHECK((*initial)[team_byte_at] == captured_initial_team);
    OA_CHECK((*changed)[team_byte_at] == captured_changed_team);

    std::ostringstream host_out, guest_out;
    app::LanRoom host(true, host_out);
    app::LanRoom guest(false, guest_out);
    app::LoadProbe::arm(host, 1, 2);
    app::LoadProbe::arm(guest, 2, 1);
    app::LoadProbe::info(guest, 1).host = 1;
    static_cast<void>(app::LoadProbe::take_sent(host));
    static_cast<void>(app::LoadProbe::take_sent(guest));

    lobby::net_store_player_count(
        app::LoadProbe::info(host, 0), static_cast<uint8_t>(host.game().player_count)
    );
    app::LoadProbe::reach(host, app::LanStage::seated);
    OA_CHECK(host.choose_side((*changed)[side_byte_at]).empty());
    static_cast<void>(app::LoadProbe::take_sent(host));

    OA_CHECK(host.choose_team(captured_changed_team).empty());
    const auto sent = app::LoadProbe::take_sent(host);
    OA_CHECK(sent.size() == 1);
    if (sent.size() == 1) {
        OA_CHECK(sent[0] == *changed);
        OA_CHECK(app::LoadProbe::accept_record(guest, sent[0]));
        app::LoadProbe::feed(guest, sent[0]);
        OA_CHECK(app::LoadProbe::dispatch(guest));
        OA_CHECK(guest.seat_team(1) == captured_changed_team);
    }
}

/// Checks the password capture's literal `3b 1c 0c` bytes against `LanRoom::password`.
void capture_password(const std::filesystem::path& file) {
    std::vector<std::vector<uint8_t>> host_setups;
    OA_CHECK(read_host_setups(file, host_setups));
    if (host_setups.empty())
        return;

    for (const auto& record : host_setups) {
        OA_CHECK(record.size() == 1 + sizeof(KingdomsPlayerInfo));
        if (record.size() == 1 + sizeof(KingdomsPlayerInfo)) {
            OA_CHECK(record[password_lo_at] == captured_password_lo);
            OA_CHECK(record[password_hi_at] == captured_password_hi);
            OA_CHECK(record[flags_hi_at] == captured_password_flags_hi);
        }
    }

    std::ostringstream host_out;
    app::LanRoom host(true, host_out);
    OA_CHECK(host.password("secret"));
    app::LoadProbe::arm(host, 1, 2);
    const auto sent = app::LoadProbe::take_sent(host);
    const auto* opening = first_setup(sent);
    OA_CHECK(opening != nullptr);
    if (opening)
        OA_CHECK(*opening == host_setups.front());
}

/// Clicking `PlayerTeam` on the host's battle screen sends the capture's bytes
/// and updates the peer's battle-room roster.
void screen_team_change_and_peer_roster(
    oa::AssetStore& assets, const std::filesystem::path& team_capture
) {
    std::vector<std::vector<uint8_t>> captured_setups;
    const bool have_capture = !team_capture.empty() &&
                              std::filesystem::is_regular_file(team_capture) &&
                              read_host_setups(team_capture, captured_setups);
    const std::vector<uint8_t>* expected_record = nullptr;
    if (have_capture) {
        for (const auto& record : captured_setups) {
            if (record.size() > team_byte_at && record[team_byte_at] == captured_changed_team) {
                expected_record = &record;
                break;
            }
        }
        OA_CHECK(expected_record != nullptr);
    }

    std::ostringstream host_out, guest_out;
    app::Runtime host_rt, guest_rt;
    host_rt.lan = std::make_unique<app::LanRoom>(true, host_out);
    guest_rt.lan = std::make_unique<app::LanRoom>(false, guest_out);
    app::LoadProbe::arm(*host_rt.lan, 1, 2);
    app::LoadProbe::arm(*guest_rt.lan, 2, 1);
    app::LoadProbe::info(*guest_rt.lan, 1).host = 1;
    static_cast<void>(app::LoadProbe::take_sent(*host_rt.lan));
    static_cast<void>(app::LoadProbe::take_sent(*guest_rt.lan));

    lobby::net_store_player_count(
        app::LoadProbe::info(*host_rt.lan, 0),
        static_cast<uint8_t>(host_rt.lan->game().player_count)
    );
    app::LoadProbe::reach(*host_rt.lan, app::LanStage::seated);
    app::LoadProbe::reach(*guest_rt.lan, app::LanStage::seated);
    if (expected_record) {
        OA_CHECK(host_rt.lan->choose_side((*expected_record)[side_byte_at]).empty());
        static_cast<void>(app::LoadProbe::take_sent(*host_rt.lan));
    }

    app::bind_lan(host_rt);
    app::bind_lan(guest_rt);
    screens::Screens host_screen(assets, host_rt.session);
    screens::Screens guest_screen(assets, guest_rt.session);
    OA_CHECK(host_screen.open("battlemenumulti"));
    OA_CHECK(guest_screen.open("battlemenumulti"));

    const auto host_team_btn = seat_team_control(host_screen, 0);
    const auto host_remote_btn = seat_team_control(host_screen, 1);
    const auto guest_peer_btn = seat_team_control(guest_screen, 1);
    OA_CHECK(host_screen.controls()[host_team_btn].state == mp::team_stage_base + 4);
    OA_CHECK(guest_screen.controls()[guest_peer_btn].state == mp::team_stage_base + 4);

    // Clicking the remote seat's team button does not change or send anything.
    OA_CHECK(host_screen.activate(host_remote_btn) == screens::Action::none);
    OA_CHECK(app::LoadProbe::take_sent(*host_rt.lan).empty());

    // Clicking the local seat's PlayerTeam button cycles 4 -> 0 (Team 1) and sends 0x1e.
    OA_CHECK(host_screen.activate(host_team_btn) == screens::Action::none);
    OA_CHECK(host_screen.controls()[host_team_btn].state == mp::team_stage_base + 0);
    OA_CHECK(host_rt.lan->seat_team(0) == captured_changed_team);

    const auto sent = app::LoadProbe::take_sent(*host_rt.lan);
    OA_CHECK(sent.size() == 1);
    if (sent.size() == 1) {
        OA_CHECK(sent[0][team_byte_at] == captured_changed_team);
        if (expected_record)
            OA_CHECK(sent[0] == *expected_record);
        OA_CHECK(app::LoadProbe::accept_record(*guest_rt.lan, sent[0]));
        app::LoadProbe::feed(*guest_rt.lan, sent[0]);
        OA_CHECK(app::LoadProbe::dispatch(*guest_rt.lan));
    }

    // The peer's battle-room roster reflects the host's new team.
    OA_CHECK(guest_screen.update());
    OA_CHECK(!guest_screen.update());
    OA_CHECK(guest_screen.controls()[guest_peer_btn].state == mp::team_stage_base + 0);
    OA_CHECK(guest_rt.lan->seat_team(1) == captured_changed_team);
}

/// Checks that `draw_controls` draws `PlayerTeam` (`stage_button`), `PlayerName`
/// and `PlayerSide` text, and leaves non-seat buttons without text drawn.
void draw_player_team_control(oa::AssetStore& assets) {
    using oa::formats::gui::Kind;
    using oa::formats::gui::Widget;

    Widget root{};
    root.kind = Kind::panel;
    root.width = 640;
    root.height = 480;

    auto make_control = [](Kind kind, std::string name, int32_t y, std::string text) {
        Widget w{};
        w.kind = kind;
        w.name = {static_cast<int32_t>(name.size()), std::move(name)};
        w.x = 10;
        w.y = y;
        w.width = 80;
        w.height = 20;
        w.state = 0;
        w.state_count = 1;
        w.font.name = {25, "times new roman (100).gaf"};
        oa::formats::gui::Caption cap{};
        cap.text = {static_cast<int32_t>(text.size()), std::move(text)};
        w.texts.push_back(std::move(cap));
        return w;
    };

    root.children.push_back(make_control(Kind::group_box, "0", 10, ""));
    root.children.push_back(make_control(Kind::button, "PlayerName", 30, "Host"));
    root.children.push_back(make_control(Kind::button, "PlayerSide", 55, "Aramon"));
    root.children.push_back(make_control(Kind::stage_button, "PlayerTeam", 80, "Team 1"));
    root.children.push_back(make_control(Kind::button, "OtherButton", 105, "Hidden"));
    root.children.push_back(make_control(Kind::stage_button, "OtherStage", 130, "Hidden"));

    present::surface::Frame frame(640, 480);
    app::PictureCache cache;
    const auto drawn = app::draw_controls(assets, root, frame, cache);
    OA_CHECK(drawn.problem.empty());
    OA_CHECK(drawn.lines.size() == 6);
    if (drawn.lines.size() == 6) {
        OA_CHECK(drawn.lines[0].find("nothing is drawn") != std::string::npos);
        OA_CHECK(drawn.lines[1].find("its text is drawn") != std::string::npos);
        OA_CHECK(drawn.lines[2].find("its text is drawn") != std::string::npos);
        OA_CHECK(drawn.lines[3].find("its text is drawn") != std::string::npos);
        OA_CHECK(drawn.lines[4].find("nothing is drawn") != std::string::npos);
        OA_CHECK(drawn.lines[5].find("nothing is drawn") != std::string::npos);
    }
}

/// Tests `entergamepassword`: a wrong password shows the original refusal text
/// and stays in the game list; the right password joins.
void screen_password_prompt(oa::AssetStore& assets) {
    data::languages::TranslationTable translations{};
    OA_CHECK(data::languages::load_translation_table(&translations, assets, ""));
    const std::string expected_refusal =
        data::languages::translate(&translations, "PASSWORD_DOES_NOT_MATCH");
    OA_CHECK(!expected_refusal.empty() && expected_refusal != "PASSWORD_DOES_NOT_MATCH");

    std::ostringstream host_out;
    app::LanRoom host(true, host_out);
    OA_CHECK(host.password("secret"));
    uint32_t words[4]{};
    netgame::session::user_words(host.info(0), words);

    ui::frontend::messages::ListedGame advertised{};
    std::memcpy(advertised.game, "Locked", 7);
    std::memcpy(advertised.host, "Host", 5);
    std::memcpy(advertised.map, "abnar's terrace", 16);
    std::memcpy(&advertised.description, words, sizeof advertised.description);
    advertised.instance = {{1, 2, 3, 4}};
    OA_CHECK(advertised.description.block_after_stored_text[0] == captured_password_lo);
    OA_CHECK(advertised.description.block_after_stored_text[1] == captured_password_hi);
    OA_CHECK(advertised.description.flags_hi == captured_password_flags_hi);

    int join_calls = 0;
    screens::Session session{};
    session.expansion = true;
    session.saved_player = "Guest";
    session.context = &join_calls;
    session.join = [](void* ctx, const ui::frontend::messages::ListedGame&, const char*) {
        ++*static_cast<int*>(ctx);
        return true;
    };
    screens::Screens screen(assets, session);
    screen.discovered({&advertised, 1});
    OA_CHECK(screen.current() == "selectgame");

    OA_CHECK(screen.activate(index_of(screen, "Join")) == screens::Action::none);
    OA_CHECK(screen.current() == "entergamepassword");

    type(screen, "wrong");
    OA_CHECK(screen.key(13) == screens::Action::none);
    OA_CHECK(join_calls == 0);
    OA_CHECK(screen.current() == "ok");
    OA_CHECK(screen.notice() == expected_refusal);
    const auto& message = screen.controls()[index_of(screen, "Message")];
    OA_CHECK(message.texts.at(message.state).text.text == expected_refusal);

    OA_CHECK(screen.key(13) == screens::Action::none);
    OA_CHECK(screen.current() == "entergamepassword");
    OA_CHECK(screen.key(27) == screens::Action::none);
    OA_CHECK(screen.current() == "selectgame");
    OA_CHECK(join_calls == 0);

    OA_CHECK(screen.activate(index_of(screen, "Join")) == screens::Action::none);
    OA_CHECK(screen.current() == "entergamepassword");
    type(screen, "secret");
    OA_CHECK(screen.key(13) == screens::Action::join);
    OA_CHECK(join_calls == 1);
    OA_CHECK(screen.current() == "battlemenumulti");
    data::languages::translation_table_free(&translations);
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

/// Reads the RGB bytes of a rectangle from a binary P6 PPM snapshot.
std::vector<uint8_t>
ppm_rect(const std::filesystem::path& path, int x0, int y0, int width, int height) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return {};
    std::string magic;
    int img_w{}, img_h{}, maxval{};
    in >> magic >> img_w >> img_h >> maxval;
    in.get();
    if (magic != "P6" || img_w < x0 + width || img_h < y0 + height || maxval != 255)
        return {};
    std::vector<uint8_t> pixels(static_cast<std::size_t>(img_w) * img_h * 3);
    in.read(reinterpret_cast<char*>(pixels.data()), static_cast<std::streamsize>(pixels.size()));
    std::vector<uint8_t> box;
    box.reserve(static_cast<std::size_t>(width) * height * 3);
    for (int y = y0; y < y0 + height; ++y) {
        const auto start = (static_cast<std::size_t>(y) * img_w + x0) * 3;
        box.insert(box.end(), pixels.begin() + start, pixels.begin() + start + width * 3);
    }
    return box;
}

/// Full loopback locked game: host advertises `3b 1c 0c`, joiner discovers it,
/// wrong password is refused and stays in `selectgame`, right password joins,
/// and a live team change reaches the peer's roster.
void loopback_locked_room_and_team(oa::AssetStore& assets) {
    data::languages::TranslationTable translations{};
    OA_CHECK(data::languages::load_translation_table(&translations, assets, ""));
    const std::string expected_refusal =
        data::languages::translate(&translations, "PASSWORD_DOES_NOT_MATCH");

    const auto pid = static_cast<unsigned>(::getpid());
    const auto ip = [&](int base) {
        return "127." + std::to_string(base) + "." + std::to_string((pid >> 8) & 255) + "." +
               std::to_string(pid & 255);
    };
    const auto host_ip = ip(76);
    const auto guest_ip = ip(77);

    std::ostringstream host_log, guest_log;
    app::Runtime host_rt, guest_rt;
    host_rt.lan = std::make_unique<app::LanRoom>(true, host_log);
    guest_rt.lan = std::make_unique<app::LanRoom>(false, guest_log);
    OA_CHECK(host_rt.lan->name("Host", "Locked"));
    OA_CHECK(host_rt.lan->password("secret"));
    OA_CHECK(host_rt.lan->addresses(host_ip, ""));
    OA_CHECK(guest_rt.lan->name("Join", "Locked"));
    OA_CHECK(guest_rt.lan->addresses(guest_ip, host_ip));
    OA_CHECK(host_rt.lan->connect().empty());

    std::atomic<bool> stop{};
    std::atomic<bool> host_ready{};
    std::thread host_thread([&] {
        while (!stop) {
            if (!host_rt.lan->poll(true).empty())
                break;
            if (host_rt.lan->stage() >= app::LanStage::seated)
                host_ready = true;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    });

    for (int attempt = 0; attempt < 40 && !guest_rt.lan->selection(); ++attempt) {
        if (!guest_rt.lan->search().empty())
            break;
    }
    const auto* discovered = guest_rt.lan->selection();
    OA_CHECK(discovered != nullptr);
    if (!discovered) {
        stop = true;
        host_thread.join();
        data::languages::translation_table_free(&translations);
        return;
    }
    OA_CHECK(discovered->description.block_after_stored_text[0] == captured_password_lo);
    OA_CHECK(discovered->description.block_after_stored_text[1] == captured_password_hi);
    OA_CHECK(discovered->description.flags_hi == captured_password_flags_hi);

    app::bind_lan(guest_rt);
    guest_rt.session.saved_player = "Join";
    guest_rt.session.expansion = true;
    screens::Screens guest_screen(assets, guest_rt.session);
    guest_screen.discovered({discovered, 1});

    // Wrong password stays in the game list and never connects.
    OA_CHECK(guest_screen.activate(index_of(guest_screen, "Join")) == screens::Action::none);
    OA_CHECK(guest_screen.current() == "entergamepassword");
    type(guest_screen, "wrong");
    OA_CHECK(guest_screen.key(13) == screens::Action::none);
    OA_CHECK(guest_screen.current() == "ok");
    OA_CHECK(guest_screen.notice() == expected_refusal);
    OA_CHECK(guest_screen.key(13) == screens::Action::none);
    OA_CHECK(guest_screen.key(27) == screens::Action::none);
    OA_CHECK(guest_screen.current() == "selectgame");
    OA_CHECK(guest_rt.lan->stage() == app::LanStage::listed);

    // Right password joins the room over loopback.
    OA_CHECK(guest_screen.activate(index_of(guest_screen, "Join")) == screens::Action::none);
    OA_CHECK(guest_screen.current() == "entergamepassword");
    type(guest_screen, "secret");
    OA_CHECK(guest_screen.key(13) == screens::Action::join);
    OA_CHECK(guest_screen.current() == "battlemenumulti");
    OA_CHECK(guest_rt.lan->connect().empty());

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    while (std::chrono::steady_clock::now() < deadline &&
           (!host_ready || guest_rt.lan->stage() < app::LanStage::seated)) {
        OA_CHECK(guest_rt.lan->poll(true).empty());
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    stop = true;
    host_thread.join();
    OA_CHECK(host_rt.lan->stage() >= app::LanStage::seated);
    OA_CHECK(guest_rt.lan->stage() >= app::LanStage::seated);

    // Host changes team via the battle-room screen and the peer's roster updates.
    app::bind_lan(host_rt);
    screens::Screens host_screen(assets, host_rt.session);
    OA_CHECK(host_screen.open("battlemenumulti"));
    OA_CHECK(host_screen.activate(seat_team_control(host_screen, 0)) == screens::Action::none);
    OA_CHECK(host_rt.lan->seat_team(0) == captured_changed_team);

    const auto team_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (std::chrono::steady_clock::now() < team_deadline &&
           guest_rt.lan->seat_team(1) != captured_changed_team) {
        OA_CHECK(host_rt.lan->poll(true).empty());
        OA_CHECK(guest_rt.lan->poll(true).empty());
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    OA_CHECK(guest_rt.lan->seat_team(1) == captured_changed_team);
    OA_CHECK(guest_screen.update());
    OA_CHECK(
        guest_screen.controls()[seat_team_control(guest_screen, 1)].state ==
        mp::team_stage_base + captured_changed_team
    );
    data::languages::translation_table_free(&translations);
}

/// After a room closes the game list is the plain panel. Its Join asks for a
/// locked game's password too: a wrong one is refused and the right one joins.
void list_after_room_asks_password(const std::filesystem::path& installed) {
    const auto pid = static_cast<unsigned>(::getpid());
    const auto ip = [&](int base) {
        return "127." + std::to_string(base) + "." + std::to_string((pid >> 8) & 255) + "." +
               std::to_string(pid & 255);
    };
    const auto host_ip = ip(84);
    const auto guest_ip = ip(85);
    ScopedEnv bind_env("OA_KINGDOMS_BIND_ADDRESS", guest_ip.c_str());
    ScopedEnv join_env("OA_KINGDOMS_JOIN_ADDRESS", host_ip.c_str());

    std::ostringstream host_log;
    app::LanRoom host(true, host_log);
    OA_CHECK(host.name("Host", "Locked") && host.password("secret"));
    OA_CHECK(host.addresses(host_ip, ""));
    OA_CHECK(host.connect().empty());
    std::atomic<bool> stop{};
    std::thread host_thread([&] {
        while (!stop && host.poll(true).empty())
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
    });

    app::Runtime run;
    run.folder = installed;
    run.headless = run.skip_intro = run.cinema.muted = true;
    run.frame_limit = 100;
    auto hooks = run.game_hooks();
    app::bind_lan(run);
    OA_CHECK(hooks.create(&run));
    run.session.saved_player = "Guest";
    const auto click = [&](int x, int y) {
        run.cinema.input.push_back({app::MenuEvent::Kind::press, x, y});
        run.cinema.input.push_back({app::MenuEvent::Kind::release, x, y});
        static_cast<void>(hooks.receive_input(&run));
    };
    const auto keys = [&](std::string_view text) {
        for (const char ch : text) {
            run.cinema.input.push_back({app::MenuEvent::Kind::key, 0, 0, ch});
            static_cast<void>(hooks.receive_input(&run));
        }
    };
    click(518, 300); // Play an Opponent
    // The room drops the connection screens when both players are seated.
    run.opponents.reset();
    click(212, 389); // Update
    OA_CHECK(run.lan && run.lan->stage() == app::LanStage::listed);
    click(558, 430); // Join
    OA_CHECK(run.lan && run.lan->stage() == app::LanStage::listed);
    const bool asked = run.opponents && run.opponents->current() == "entergamepassword";
    OA_CHECK(asked);
    if (asked) {
        keys("wrong\r");
        OA_CHECK(run.opponents->current() == "ok");
        OA_CHECK(run.lan->stage() == app::LanStage::listed);
        keys("\r\x1b");
        OA_CHECK(run.opponents->current() == "selectgame");
        click(558, 430);
        OA_CHECK(run.opponents->current() == "entergamepassword");
        keys("secret\r");
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
        while (std::chrono::steady_clock::now() < deadline && run.lan &&
               run.lan->stage() < app::LanStage::seated) {
            static_cast<void>(hooks.receive_input(&run));
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        OA_CHECK(run.lan && run.lan->stage() >= app::LanStage::seated);
    }
    stop = true;
    host_thread.join();
}

/// Captures stdout and signals when the host starts listening.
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

/// Runs the real headless application as a password-locked host and as a
/// seated guest, exercising `prepare_setup`, `MenuInput`, `take_menu_input`
/// and `poll_room`'s peer-team refresh on the live `battlemenumulti` panel.
void app_run_locked_room_team_change(const std::filesystem::path& installed) {
    const auto pid = static_cast<unsigned>(::getpid());
    const auto ip = [&](int base) {
        return "127." + std::to_string(base) + "." + std::to_string((pid >> 8) & 255) + "." +
               std::to_string(pid & 255);
    };
    const auto scratch = oa::test::make_scratch_directory("kingdoms-room-team-app");

    // 1. Host app: hosts a password-locked game, seats a guest on Team 2 (mark 1),
    //    then clicks seat 0 PlayerTeam at (347, 71) to advance seat 0 from 4 -> 0.
    {
        const auto host_ip = ip(78);
        const auto guest_ip = ip(79);
        ScopedEnv bind_env("OA_KINGDOMS_BIND_ADDRESS", host_ip.c_str());

        ListeningLog host_log;
        std::atomic<bool> stop{};
        std::atomic<bool> guest_done{};
        std::ostringstream guest_log;
        uint8_t seen_host = captured_initial_team;
        uint8_t advertised_lo = 0, advertised_hi = 0, advertised_flags = 0;

        std::thread guest_thread([&] {
            const auto start_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
            while (!stop && !host_log.listening.load() &&
                   std::chrono::steady_clock::now() < start_deadline)
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            if (stop || !host_log.listening.load())
                return;
            app::LanRoom guest(false, guest_log);
            if (!guest.name("Join", "locked") || !guest.addresses(guest_ip, host_ip))
                return;
            for (int attempt = 0; attempt < 20 && !stop && !guest.selection(); ++attempt) {
                if (!guest.search().empty())
                    return;
            }
            const auto* row = guest.selection();
            if (!row)
                return;
            advertised_lo = row->description.block_after_stored_text[0];
            advertised_hi = row->description.block_after_stored_text[1];
            advertised_flags = row->description.flags_hi;
            if (!guest.connect().empty())
                return;
            bool readied = false;
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
            while (!stop && std::chrono::steady_clock::now() < deadline) {
                if (!guest.poll(true).empty())
                    break;
                if (guest.stage() == app::LanStage::seated && !readied) {
                    static_cast<void>(guest.choose_team(1));
                    static_cast<void>(guest.toggle_guest_ready());
                    readied = true;
                }
                if (guest.stage() >= app::LanStage::seated &&
                    guest.seat_team(1) != captured_initial_team) {
                    seen_host = guest.seat_team(1);
                    guest_done = true;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        });

        const auto events = scratch / "host-events.json";
        {
            std::ofstream out(events);
            out << R"({"steps":[)"
                << R"({"frame":1,"events":[{"kind":"pointer_move","x":518,"y":300},{"kind":"button_down","x":518,"y":300},{"kind":"button_up","x":518,"y":300}]},)"
                << R"({"frame":2,"events":[{"kind":"pointer_move","x":488,"y":418},{"kind":"button_down","x":488,"y":418},{"kind":"button_up","x":488,"y":418}]},)"
                << R"({"frame":3,"events":[)";
            const std::string form = "host\tlocked\tsecret\r";
            for (std::size_t i = 0; i < form.size(); ++i) {
                if (i)
                    out << ',';
                out << R"({"kind":"key_down","scancode":4,"keycode":)" << static_cast<int>(form[i])
                    << "}";
            }
            out << R"(]},)"
                << R"({"frame":180,"events":[{"kind":"pointer_move","x":347,"y":71},{"kind":"button_down","x":347,"y":71},{"kind":"button_up","x":347,"y":71}]})";
            out << "]}";
        }

        const auto snap_host = scratch / "host.ppm";
        app::Launch launch;
        launch.headless = true;
        launch.mute = true;
        launch.skip_intro = true;
        launch.folder = installed;
        launch.user_folder = scratch / "user-host";
        launch.input_events = events;
        launch.snapshot = snap_host;
        launch.frame_limit = 210;

        auto* previous = std::cout.rdbuf(&host_log);
        const int status = app::run(launch);
        std::cout.rdbuf(previous);

        stop = true;
        guest_thread.join();
        OA_CHECK(status == 0);
        OA_CHECK(advertised_lo == captured_password_lo);
        OA_CHECK(advertised_hi == captured_password_hi);
        OA_CHECK(advertised_flags == captured_password_flags_hi);
        OA_CHECK(guest_done.load());
        // Seat 0 advanced 4 -> 0, not seat 1's team (1 -> 2).
        OA_CHECK(seen_host == captured_changed_team);
        const auto seat0 = ppm_rect(snap_host, 322, 61, 50, 20);
        const auto seat1 = ppm_rect(snap_host, 322, 83, 50, 20);
        OA_CHECK(!seat0.empty() && !seat1.empty() && seat0 != seat1);
    }

    // 2. Guest app: sits in seated battlemenumulti while the host changes team
    //    without changing stage, side or map, verifying poll_room refreshes seat 1.
    const auto run_guest = [&](int base,
                               bool host_changes_team,
                               const std::filesystem::path& snap) {
        const auto host_ip = ip(base);
        const auto guest_ip = ip(base + 1);
        ScopedEnv bind_env("OA_KINGDOMS_BIND_ADDRESS", guest_ip.c_str());
        ScopedEnv join_env("OA_KINGDOMS_JOIN_ADDRESS", host_ip.c_str());

        std::atomic<bool> stop{};
        std::atomic<bool> listening{};
        std::ostringstream host_log;

        std::thread host_thread([&] {
            app::LanRoom host(true, host_log);
            if (!host.name("Host", "Open") || !host.addresses(host_ip, ""))
                return;
            if (!host.connect().empty())
                return;
            listening = true;
            bool changed = false;
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
            while (!stop && std::chrono::steady_clock::now() < deadline) {
                if (!host.poll(true).empty())
                    break;
                if (host.stage() >= app::LanStage::seated && host_changes_team && !changed) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(80));
                    static_cast<void>(host.choose_team(0));
                    changed = true;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        });

        const auto listen_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (!listening && std::chrono::steady_clock::now() < listen_deadline)
            std::this_thread::sleep_for(std::chrono::milliseconds(5));

        const auto events = scratch / ("guest-events-" + std::to_string(base) + ".json");
        {
            std::ofstream out(events);
            out << R"({"steps":[)"
                << R"({"frame":1,"events":[{"kind":"pointer_move","x":518,"y":300},{"kind":"button_down","x":518,"y":300},{"kind":"button_up","x":518,"y":300}]},)"
                << R"({"frame":2,"events":[)";
            const std::string player = "guest";
            for (std::size_t i = 0; i < player.size(); ++i) {
                if (i)
                    out << ',';
                out << R"({"kind":"key_down","scancode":4,"keycode":)"
                    << static_cast<int>(player[i]) << "}";
            }
            out << R"(]},)"
                << R"({"frame":3,"events":[{"kind":"pointer_move","x":212,"y":389},{"kind":"button_down","x":212,"y":389},{"kind":"button_up","x":212,"y":389}]},)"
                << R"({"frame":8,"events":[{"kind":"pointer_move","x":100,"y":135},{"kind":"button_down","x":100,"y":135},{"kind":"button_up","x":100,"y":135}]},)"
                << R"({"frame":9,"events":[{"kind":"pointer_move","x":558,"y":430},{"kind":"button_down","x":558,"y":430},{"kind":"button_up","x":558,"y":430}]})";
            out << "]}";
        }

        app::Launch launch;
        launch.headless = true;
        launch.mute = true;
        launch.skip_intro = true;
        launch.folder = installed;
        launch.user_folder = scratch / ("user-guest-" + std::to_string(base));
        launch.input_events = events;
        launch.snapshot = snap;
        launch.frame_limit = 45;

        std::ostringstream report;
        auto* previous = std::cout.rdbuf(report.rdbuf());
        const int status = app::run(launch);
        std::cout.rdbuf(previous);

        stop = true;
        host_thread.join();
        OA_CHECK(status == 0);
    };

    const auto snap_before = scratch / "guest-before.ppm";
    const auto snap_after = scratch / "guest-after.ppm";
    run_guest(80, false, snap_before);
    run_guest(82, true, snap_after);

    const auto peer_before = ppm_rect(snap_before, 322, 83, 50, 20);
    const auto peer_after = ppm_rect(snap_after, 322, 83, 50, 20);
    OA_CHECK(!peer_before.empty() && !peer_after.empty());
    OA_CHECK(peer_before != peer_after);

    std::filesystem::remove_all(scratch);
}
#endif

} // namespace

int main() {
    room_team_change_exchanges_settings();
    room_password_sets_settings_bytes();
    bind_lan_callbacks_without_room();
    if (failed())
        return oa::test::check_exit_status();

    const auto corpus = oa::test::kingdoms_corpus_directory();
    if (corpus.empty())
        oa::test::skip_test(
            "battle room team and password captures",
            "set OA_KINGDOMS_CORPUS_DIR to the recordings directory"
        );
    const auto team_file = corpus / "captures" / "team-change" / "host.pcap";
    const auto password_file = corpus / "captures" / "password" / "host.pcap";
    if (!std::filesystem::is_regular_file(team_file) ||
        !std::filesystem::is_regular_file(password_file))
        oa::test::skip_test(
            "battle room team and password captures",
            "team-change or password capture is not in the corpus"
        );
    capture_team_change(team_file);
    capture_password(password_file);
    if (failed())
        return oa::test::check_exit_status();
    std::printf("room-team-password captures ran\n");

    const auto installed = oa::test::kingdoms_game_directory();
    if (installed.empty()) {
        std::printf("skipped battle room team/password screens: OA_KINGDOMS_GAME_DIR is not set\n");
        return oa::test::check_exit_status();
    }
    oa::AssetStore assets(installed);
    assets.discover(oa::kingdoms_discovery_plan());
    screen_team_change_and_peer_roster(assets, team_file);
    draw_player_team_control(assets);
    screen_password_prompt(assets);
#if defined(__linux__)
    loopback_locked_room_and_team(assets);
    list_after_room_asks_password(installed);
    app_run_locked_room_team_change(installed);
#endif
    std::printf("room-team-password screens ran\n");
    return oa::test::check_exit_status();
}
