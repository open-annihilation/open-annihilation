// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Names and passwords typed in every box on the way to a Kingdoms battle room,
// over a local network and through the War Room on recorded replies. The room's
// line opens empty, and a password is heard only where it belongs.

#include "oa/boneyards/kingdoms_warroom.hpp"
#include "oa/boneyards/rover_replay.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/app/visitor_fixture.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/quiet_game_services.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

namespace {

using namespace oa::boneyards;
using oa::kingdoms::app::fixture::Visitor;
namespace menu_keys = oa::kingdoms::app::menu_keys;
using oa::boneyards::kingdoms_warroom::WarRoomSession;
namespace fs = std::filesystem;

void private_lan_entries() {
    Visitor host;
    OA_CHECK(host.start_at_games(91));
    host.click(495, 435);
    host.fill("GameName", "isles");
    host.fill("GamePassword", "lanword");
    host.fill("PlayerName", "host");
    host.press(menu_keys::enter);
    host.meet_guest(91, "lanword");
}

/// Writes replies made from the recorded battles. They add an open and a locked gathering
/// and the way into the Crusades, and answer a host with a battle on this machine.
void write_replies(const fs::path& file, std::string_view password) {
    std::ifstream recorded(OA_KINGDOMS_WARROOM_TEST_DATA "/kingdoms_battles.replay");
    OA_CHECK(recorded.good());
    std::ofstream out(file);
    const auto put = [](std::string& line, std::string_view old, std::string_view now) {
        const auto at = line.find(old);
        OA_CHECK(at != line.npos);
        if (at != line.npos)
            line.replace(at, old.size(), now);
    };
    std::string line;
    while (std::getline(recorded, line)) {
        if (line.starts_with("answer host_game"))
            put(line, "joinpass", password);
        out << line << '\n';
        if (line.starts_with("dossier ALLEGIANCE"))
            out << "dossier CRUSADES_ALLEGIANCE int 1\n"
                   "profile 1 CRUSADES_ALLEGIANCE int 1\nprofile 1 EMAIL string check@example.org\n"
                   "area 7 3 Halls of Darien\nroom 7 13 1 3 1 Locked Tower\n"
                   "area 8193 1 Crusade Halls\nroom 8193 44 1 1 0 First Hall\nentered 8193 44 0\n"
                   "crusades_reply {[Rover<S:command=terr_status>]}\n"
                   "crusades_reply {[Rover<S:command=metagame_enter_conf><I:result=0>]}\n";
    }
}

/// Goes through the boxes of the War Room, or those of the Crusades, that take a password,
/// and hosts from the last one. The service hears each password only where it belongs.
void private_online_entries(const fs::path& home, bool crusades) {
    fs::create_directories(home);
    const auto replies = home / "room.replay";
    const std::string password = crusades ? "metaword" : "pw";
    write_replies(replies, password);
    oa::platform::preferences::save(
        home / "warroom.conf",
        {{"open-annihilation.kingdoms.boneyards.BetaLoginUX", "1"},
         {"open-annihilation.kingdoms.boneyards.BYGoPlayTheMetaGame", "1"}}
    );
    oa::test::QuietGameServices services;
    Visitor host;
    auto& session = WarRoomSession::instance();
    oa::kingdoms::app::Extension table{};
    oa_extension_init_kingdoms_warroom(&table);
    host.war_room() = *table.war_room;
    host.war_room().network_available = [](void*) { return true; };
    if (!session.configure(
            {.install_dir = host.folder().string(),
             .player_folder = home.string(),
             .replay_file = replies.string(),
             .services = &services}
        )) {
        OA_CHECK(false);
        return;
    }
    const int address = crusades ? 95 : 93;
    OA_CHECK(host.start_at_games(address));
    host.click(450, 43);
    OA_CHECK(host.wait_for("byloginconsole"));
    if (crusades) {
        host.select("Register");
        host.select("InGame");
        OA_CHECK(host.wait_for("byregisterconsole"));
        host.fill("Password", "regword");
        host.select("Cancel");
        OA_CHECK(host.on("byloginconsole"));
    }
    host.fill("Username", "oacheck");
    host.fill("Password", "loginword");
    host.select("Okay");
    OA_CHECK(host.wait_for("bywarconsole"));
    ReplayLogin login{};
    OA_CHECK(rover_replay_login(&login) && std::string_view(login.password) == "loginword");
    if (crusades) {
        OA_CHECK(session.profiles().edit());
        OA_CHECK(host.wait_for("byprofileeditdialogue"));
        host.select("EditReg");
        OA_CHECK(host.wait_for("byeditregistrationdialogue"));
        host.fill("ChangePassword", "editword");
        host.select("Cancel");
        OA_CHECK(host.on("byprofileeditdialogue"));
        host.select("Cancel");
        host.click(447, 113);
        host.click(513, 369);
        OA_CHECK(host.on("bygatheringcreatedialogue"));
        host.fill("Password", "newword");
        host.select("Cancel");
        host.click(440, 200);
        OA_CHECK(host.on("oa_by_gathering_password"));
        host.fill("Password", "lockword");
        host.press(menu_keys::escape);
        host.click(530, 110);
        for (int i = 0; i < 8; ++i)
            host.frame();
        host.click(460, 183);
        host.click(460, 183);
        OA_CHECK(host.wait_for("bybattleformingdialogue"));
        for (int i = 0; i < 8; ++i)
            host.frame();
        host.select("Okay");
        OA_CHECK(host.wait_for("oa_by_battle_password"));
        host.fill("Password", "joinword");
        host.press(menu_keys::escape);
        if (host.on("bybattleformingdialogue"))
            host.select("Cancel");
        OA_CHECK(host.wait_for("bywarconsole"));
        host.click(141, 432);
        OA_CHECK(host.wait_for("bymetaconsole"));
        for (int i = 0; i < 8; ++i)
            host.frame();
        host.click(251, 417);
        OA_CHECK(host.wait_for("bymetawarconsole"));
        host.click(501, 308);
        host.click(530, 110);
        host.click(510, 368);
        OA_CHECK(host.wait_for("bymetabattlehostdialogue"));
        host.fill("GameName", "dawn");
        host.fill("GamePassword", password);
    } else {
        host.click(530, 110);
        const auto fill_host = [&] {
            OA_CHECK(host.on("bybattlehostdialogue"));
            host.fill("GameName", "Test One", true);
            host.fill("GamePassword", "pw", true);
        };
        host.click(510, 368);
        fill_host();
        host.press(menu_keys::escape);
        OA_CHECK(host.on("bywarconsole"));
        host.click(510, 368);
        host.select("Cancel");
        OA_CHECK(host.on("bywarconsole"));
        host.click(510, 368);
        fill_host();
    }
    host.press(menu_keys::enter);
    host.meet_guest(address, password);
    // The service keeps all it has heard since the sign-in, each closing of a box too.
    int hosts = 0;
    ReplaySent sent{};
    for (std::size_t i = 0; rover_replay_sent(i, &sent); ++i) {
        OA_CHECK(sent.request != ReplayRequest::say && sent.request != ReplayRequest::page);
        const std::string_view text(sent.text);
        if (text.find("<S:command=host_game>") != text.npos) {
            ++hosts;
            OA_CHECK(text.find(crusades ? "<S:name=dawn>" : "<S:name=Test One>") != text.npos);
            OA_CHECK(text.find("<S:password=" + password + ">") != text.npos);
        } else {
            for (const auto word :
                 {"loginword",
                  "regword",
                  "editword",
                  "newword",
                  "lockword",
                  "joinword",
                  "metaword",
                  "Test One",
                  "pw"})
                OA_CHECK(text.find(word) == text.npos);
        }
    }
    OA_CHECK(hosts == 1);
    host.leave_online();
    session.shutdown();
}

} // namespace

int main() {
    private_lan_entries();
    const auto home = oa::test::make_scratch_directory("kingdoms-passwords");
    private_online_entries(home / "war", false);
    private_online_entries(home / "crusades", true);
    fs::remove_all(home);
    return oa::test::check_exit_status();
}
