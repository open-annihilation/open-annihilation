// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The house screens on the game's multiplayer screens, driven by Rover
// replays through the War Room session. The player reaches them through the
// Crusades' war room, everything is done with the pointer and the keys, and
// what the service received is read from the replay.

#include "oa/boneyards/kingdoms_ui_screens_by_houses.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_profile/profile_page.hpp"
#include "oa/boneyards/rover_replay.hpp"
#include "oa/boneyards/screens/profile.hpp"
#include "oa/boneyards/war_room_stage.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/text_font.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

using namespace oa::boneyards::war_room_stage;
namespace fs = std::filesystem;
namespace profiles = oa::boneyards::kingdoms_ui_screens_by_profile;
using oa::boneyards::BoneyardsService;
using oa::boneyards::HouseReply;
using oa::boneyards::kingdoms_ui_screens_by_houses::HouseDialogues;

constexpr const char* kLeader = OA_KINGDOMS_WARROOM_TEST_DATA "/house_leader.replay";
constexpr const char* kMember = OA_KINGDOMS_WARROOM_TEST_DATA "/house_terror.replay";
constexpr const char* kLed = OA_KINGDOMS_WARROOM_TEST_DATA "/kingdoms_houses.replay";
constexpr const char* kTurncoat = OA_KINGDOMS_WARROOM_TEST_DATA "/house_affiliation.replay";
constexpr int32_t kDown = 0x40000051, kUp = 0x40000052;

constexpr std::string_view kWarRoom = "bymetawarconsole";
constexpr std::string_view kHonour = "byhouseconsole_honor";
constexpr std::string_view kTerror = "byhouseconsole_terror";
constexpr std::string_view kOutside = "byhousenonmember";
constexpr std::string_view kEveryone = "byacceptorrejectalldialogue";

/// The cells of a person's row.
enum PersonCell : std::size_t { chosen, followed, rank, name, after, cover, person_cells };

/// The samples of the page beside a house's list.
using Page = std::vector<uint16_t>;

Page page_of(const mp::WarRoomDialogue& dialogue) {
    Page samples;
    for (const auto& picture : dialogue.pictures())
        samples.insert(samples.end(), picture.samples.begin(), picture.samples.end());
    return samples;
}

/// A stage on a replayed session, led to the Crusades' war room.
struct Yard : public Replayed, public Stage {
    std::size_t heard{}; ///< the records of the replay already read

    Yard(oa::AssetStore& files, const char* replay, const char* install)
        : Replayed(replay, install), Stage(
                                         files,
                                         session.dialogue(),
                                         [this](uint32_t now) { session.pump(now); },
                                         [this] { return &session.dialogue(); }
                                     ) {
        step(20);
        OA_CHECK(on("bywarconsole"));
        click("Metagame");
        step(8);
        OA_CHECK(on("bymetaconsole"));
        click("MetaWarConsole");
        step(8);
        OA_CHECK(on(kWarRoom));
        (void)sent();
    }

    /// The house requests the service received since the last call.
    [[nodiscard]] Rows sent() {
        Rows found;
        oa::boneyards::ReplaySent request{};
        for (; oa::boneyards::rover_replay_sent(heard, &request); ++heard)
            if (std::strncmp(request.text, "{[HousesManager<S:command=house_info_req>", 41) == 0 ||
                std::strstr(request.text, "command=set_house_member_info>") != nullptr ||
                std::strstr(request.text, "command=set_affiliation>") != nullptr)
                found.emplace_back(request.text);
        return found;
    }

    /// Checks the house requests received since the last call.
    void check_sent(const Rows& wanted) {
        const Rows found = sent();
        OA_CHECK(found == wanted);
        if (found != wanted)
            for (const auto& request : found)
                std::fprintf(stderr, "sent: %s\n", request.c_str());
    }

    /// Checks the sentence in front and presses one of its buttons.
    void check_told(std::string_view text, std::string_view button = "Ok") {
        OA_CHECK(this->text("Message") == text);
        if (this->text("Message") != text)
            std::fprintf(stderr, "told: %s\n", this->text("Message").c_str());
        click(button);
    }

    /// The first part of a row's shade in the list; 0 when it is not shaded.
    [[nodiscard]] int32_t shade(std::size_t row, PersonCell cell) const {
        const auto& cells = at("List").children;
        const std::size_t place = row * person_cells + cell;
        OA_CHECK(place < cells.size());
        if (place >= cells.size() || cells[place].enabled == 0)
            return 0;
        const auto& colour = cells[place].colour;
        return colour.kind == 3 ? colour.component[0] : 0;
    }

    [[nodiscard]] std::string help() const { return at("ActionButton").help.text.text; }

    [[nodiscard]] Page page() { return page_of(session.dialogue()); }
};

std::string member_request(const char* type, const char* user) {
    return std::string("{[HousesManager<S:command=set_house_member_info><U:houseid=2a><S:type=") +
           type + "><U:uid=" + user + ">]}";
}

const std::string kAskMembers =
    "{[HousesManager<S:command=house_info_req><U:house_id=2a><S:type=members>]}";

/// The route in, what the console asks for, and its pages.
void check_pages(Yard& yard) {
    OA_CHECK(yard.at("Quickplay").state != 0);
    yard.click("Quickplay");
    yard.step(6);
    OA_CHECK(yard.on(kHonour));
    yard.check_sent({
        "{[HousesManager<S:command=house_info_req><U:house_id=2a><S:type=core_info>]}",
        "{[HousesManager<S:command=house_info_req><U:house_id=2a><S:type=overview>]}",
        "{[HousesManager<S:command=house_info_req><U:house_id=2a><S:type=members>]}",
        "{[HousesManager<S:command=house_info_req><U:house_id=2a><S:type=history>]}",
    });
    OA_CHECK(yard.text("HouseName") == "House of Tests");
    OA_CHECK(yard.at("Overview").state == 1 && yard.at("Members").state == 2);
    // The house's name follows the page's without a space, as far as the row has room.
    const Rows parts = yard.rows("List");
    OA_CHECK(parts.size() == 2 && parts.back() == "Achievements");
    OA_CHECK(
        parts.front().size() > 15 &&
        std::string_view("OverviewHouse of Tests").starts_with(parts.front())
    );
    OA_CHECK(yard.shade(0, chosen) == 190 && yard.shade(1, chosen) == 0);
    OA_CHECK(yard.help() == "Change Orders");
    yard.click(yard.row("List", 1));
    OA_CHECK(yard.shade(0, chosen) == 0 && yard.shade(1, chosen) == 190);

    // The leader, the champion, then the others as the server lists them.
    yard.click("Members");
    OA_CHECK(yard.at("Overview").state == 2 && yard.at("Members").state == 1);
    OA_CHECK(yard.rows("List") == (Rows{"oa_check", "Bob", "Carol", "Dave", "Eve", "Finn"}));
    OA_CHECK(yard.help() == "Boot House Member");
    const auto& cells = yard.at("List").children;
    const auto cell = [&](std::size_t row, PersonCell part) -> const Widget& {
        return cells.at(row * person_cells + part);
    };
    const auto is_coloured = [&](std::size_t row, int32_t red, int32_t green, int32_t blue) {
        const auto& colour = cell(row, name).text_colour;
        return colour.kind == 3 && colour.component[0] == red && colour.component[1] == green &&
               colour.component[2] == blue;
    };
    OA_CHECK(is_coloured(0, 0xb4, 0x9f, 0xef) && is_coloured(1, 0xef, 0x9f, 0xa3));
    OA_CHECK(cell(2, name).text_colour.kind == 0);
    OA_CHECK(cell(0, name).font.name.text == "B_Times New Roman (100).gaf");
    OA_CHECK(cell(1, name).font.name.text == cell(0, name).font.name.text);
    OA_CHECK(cell(2, name).font.name.text != cell(0, name).font.name.text);
    // Bob, whom the player follows, has the darker row.
    for (std::size_t row = 0; row < 6; ++row)
        OA_CHECK(yard.shade(row, chosen) == 0 && yard.shade(row, followed) == (row == 1 ? 50 : 0));
    // Each part of the answer starts the sixteen rank pictures again, and the
    // player keeps the picture of the row they came in.
    constexpr int32_t pictures[] = {1, 1, 3, 3, 5, 3};
    for (std::size_t row = 0; row < std::size(pictures); ++row) {
        const auto& picture = cell(row, rank);
        OA_CHECK(!picture.frames.empty() && picture.frames.front().frame == pictures[row]);
        OA_CHECK(picture.x == yard.at("List").x + 3);
    }

    yard.click("Online");
    OA_CHECK(yard.rows("List") == (Rows{"oa_check", "Dave"}));
    OA_CHECK(yard.help() == "Page House Members");
    yard.click("ActionButton");
    yard.check_told("Paging a house is not in this build.");
    yard.click("Pending");
    OA_CHECK(yard.rows("List") == (Rows{"Eve", "Finn"}));
    OA_CHECK(yard.help() == "Accept/Reject All" && yard.at("ActionButton").state == 2);
    yard.click("Overview");
    OA_CHECK(yard.rows("List").size() == 2 && yard.shade(0, chosen) == 190);
    yard.click("ActionButton");
    yard.check_told("Changing the house's orders is not in this build.");
    for (const auto& [control, told] :
         {std::pair{"News", "The news is not in this build."},
          {"Help", "The online help is not in this build."}}) {
        yard.click(control);
        yard.check_told(told);
        OA_CHECK(yard.on(kHonour));
    }
    yard.check_sent({});
}

/// A member's page beside the list, by the pointer and by the keys.
void check_member_pages(Yard& yard) {
    yard.click("Members");
    const Page house = yard.page();
    yard.click(yard.row("List", 1));
    OA_CHECK(yard.shade(1, chosen) == 190 && yard.shade(1, followed) == 50);
    yard.step(3);
    const Page bob = yard.page();
    OA_CHECK(!bob.empty() && bob != house);
    // Bob's page is long and moves under its slider. Dave's fits.
    const int32_t last = yard.session.dialogue().scroll().last;
    OA_CHECK(last > 0);
    OA_CHECK(yard.at("HTMLSlider").width > 0);
    yard.session.dialogue().scroll_to(last);
    yard.step(1);
    OA_CHECK(yard.page() != bob && yard.session.dialogue().scroll().position == last);

    // The keys move from the row chosen.
    yard.key(kDown);
    OA_CHECK(yard.shade(1, chosen) == 0 && yard.shade(2, chosen) == 190);
    yard.step(3);
    yard.key(kDown);
    OA_CHECK(yard.shade(3, chosen) == 190);
    yard.step(3);
    OA_CHECK(yard.page() != bob && yard.session.dialogue().scroll().last == 0);
    yard.key(kUp);
    yard.step(3);
    OA_CHECK(yard.shade(2, chosen) == 190);
    // Under the last row nothing is chosen.
    yard.click(yard.row("List", 8));
    OA_CHECK(yard.shade(2, chosen) == 190);
    yard.check_sent({});
}

/// A leader's actions, each asked first, with its request and what follows the answer.
void check_actions(Yard& yard) {
    // Changing the page drops the choice, and the button then does nothing.
    yard.click("Online");
    yard.click("Members");
    yard.click("ActionButton");
    OA_CHECK(yard.on(kHonour));

    // Carol is booted, once the player agrees.
    yard.click(yard.row("List", 2));
    yard.step(3);
    yard.click("ActionButton");
    OA_CHECK(yard.on("okcancel"));
    yard.check_told("Boot User: Carol?", "Cancel");
    yard.check_sent({});
    yard.click(yard.row("List", 2), true);
    OA_CHECK(yard.on("rc3line"));
    OA_CHECK(yard.menu() == (Rows{"View Profile", "Set Champion", "Boot Member"}));
    // The lines are words alone, and the one under the pointer is shaded.
    OA_CHECK(yard.at("1").frames.empty() && yard.at("3").frames.empty());
    yard.screens.hover(yard.centre("3").x, yard.centre("3").y);
    OA_CHECK(yard.at("MenuShade").y == yard.at("3").y && yard.at("MenuShade").height > 0);
    yard.click("3");
    yard.check_told("Boot User: Carol?");
    yard.step(4);
    yard.check_sent({member_request("Boot", "21"), kAskMembers});
    OA_CHECK(yard.on(kHonour));
    OA_CHECK(yard.rows("List") == (Rows{"oa_check", "Bob", "Dave", "Eve", "Finn"}));

    // The server refuses to make Dave the champion.
    yard.click(yard.row("List", 2), true);
    yard.click("2");
    yard.check_told("Make Dave the house champion?");
    yard.step(4);
    yard.check_sent({member_request("SetChampion", "2c")});
    yard.check_told("Unable to set house champion at this time. Please try again later.");

    // The champion's menu offers to page them instead. A press elsewhere closes it.
    yard.click(yard.row("List", 1), true);
    OA_CHECK(
        yard.on("rc3line") && yard.menu() == (Rows{"View Profile", "Page Member", "Boot Member"})
    );
    yard.click(Point{620, 20});
    OA_CHECK(yard.on(kHonour));
    yard.click(yard.row("List", 1), true);
    yard.click("2");
    yard.check_told("Paging a member is not in this build.");
    const Page before = yard.page();
    yard.click(yard.row("List", 1), true);
    yard.click("1");
    yard.step(3);
    OA_CHECK(yard.on(kHonour) && yard.shade(1, chosen) == 190 && yard.page() != before);

    // Eve is taken in, and Finn cannot be turned away.
    yard.click("Pending");
    yard.click(yard.row("List", 0), true);
    OA_CHECK(yard.on("rc2line"));
    OA_CHECK(yard.menu() == (Rows{"Accept User", "Reject User"}));
    yard.click("1");
    yard.check_told("Accept Eve into your house?");
    yard.step(4);
    yard.check_sent({member_request("Accept", "37"), kAskMembers});
    OA_CHECK(yard.rows("List") == (Rows{"Finn"}));
    yard.click(yard.row("List", 0), true);
    yard.click("2");
    yard.check_told("Reject Finn from your house?");
    yard.step(4);
    yard.check_sent({member_request("Boot", "42")});
    yard.check_told(
        "Unable to reject this user from your house at this time. Please try again later."
    );

    // Everyone who waits: Cancel sends nothing, and rejecting them boots them.
    yard.click("ActionButton");
    OA_CHECK(yard.on(kEveryone));
    OA_CHECK(yard.at("Honor").state == 1 && yard.at("Terror").state == 2);
    yard.click("Cancel");
    OA_CHECK(yard.on(kHonour));
    yard.click("ActionButton");
    yard.click("Terror");
    OA_CHECK(yard.at("Honor").state == 2 && yard.at("Terror").state == 1);
    yard.click("Ok");
    yard.step(2);
    OA_CHECK(yard.on(kHonour));
    yard.check_sent({member_request("Boot", "42")});
}

/// The ways out: to the Crusades' war room, the map, and out of the War Room.
void check_ways_out(Yard& yard) {
    const auto enter = [&] {
        OA_CHECK(yard.on(kWarRoom));
        yard.click("Quickplay");
        yard.step(4);
        OA_CHECK(yard.on(kHonour));
    };
    yard.click("WarRoom");
    enter();
    yard.click("Metagame");
    yard.step(2);
    OA_CHECK(yard.on("bymetaconsole"));
    yard.click("MetaWarConsole");
    yard.step(4);
    enter();
    // Escape presses the way out.
    yard.key(kEscape);
    yard.step(4);
    OA_CHECK(yard.on("selectgame"));
}

/// A member who does not lead reads other buttons, and theirs send nothing.
void check_member(oa::AssetStore& files, const char* install) {
    Yard yard(files, kMember, install);
    yard.click("Quickplay");
    yard.step(6);
    OA_CHECK(yard.on(kTerror));
    (void)yard.sent();
    OA_CHECK(yard.help() == "Leave House");
    yard.click("ActionButton");
    OA_CHECK(yard.on(kTerror));
    yard.click("Members");
    OA_CHECK(yard.help() == "Pledge Fealty");
    OA_CHECK(yard.rows("List") == (Rows{"Bob", "oa_check", "Eve"}));
    yard.click(yard.row("List", 1), true);
    OA_CHECK(yard.on("rc2line"));
    OA_CHECK(yard.menu() == (Rows{"View Profile", "Pledge Fealty"}));
    yard.click("2");
    OA_CHECK(yard.on(kTerror));
    yard.click("Online");
    yard.click(yard.row("List", 0), true);
    OA_CHECK(
        yard.on("rc3line") && yard.menu() == (Rows{"View Profile", "Page Member", "Pledge Fealty"})
    );
    yard.click("3");
    yard.click("Pending");
    OA_CHECK(yard.help() == "Accept/Reject Person" && yard.at("ActionButton").state == 0);
    yard.click(yard.row("List", 0), true);
    yard.click("ActionButton");
    OA_CHECK(yard.on(kTerror));
    yard.check_sent({});
}

/// A member of a house invites a person of the war room who is in none.
void check_invitation(oa::AssetStore& files, const char* install) {
    Yard yard(files, kLed, install);
    OA_CHECK(yard.rows("PeopleList") == (Rows{"elsin", "Kirenna", "oa_check"}));
    yard.click(yard.row("PeopleList", 0), true);
    OA_CHECK(yard.on("rc3line"));
    yard.key(kEscape);
    yard.click(yard.row("PeopleList", 1), true);
    OA_CHECK(yard.on("rc4line"));
    OA_CHECK(
        yard.menu() == (Rows{"View Profile", "Whisper Lock", "Mute User", "Invite into House"})
    );
    yard.click("4");
    yard.check_told(
        "Invite Kirenna into your House?\n\nYou will be notified when Kirenna accepts/rejects "
        "your invitation."
    );
    yard.step(4);
    yard.check_sent({member_request("Nominate", "7")});
    OA_CHECK(yard.on(kWarRoom));
}

/// A player in no house changes sides from their own profile, once they know what it costs.
void check_change_of_side(oa::AssetStore& files, const char* install) {
    constexpr std::string_view profile = "byprofileeditdialogue";
    constexpr std::string_view sides = "byeditaffiliationdialogue";
    Yard yard(files, kTurncoat, install);
    OA_CHECK(yard.session.profiles().edit());
    yard.step(4);
    OA_CHECK(yard.on(profile));
    yard.click("EditAffiliation");
    OA_CHECK(yard.on(sides) && yard.at("Honor").state == 1);
    yard.click("Terror");
    yard.click("Ok");
    yard.check_sent({});
    yard.check_told("Changing affiliations will cost you a rank. Press Ok to continue.");
    OA_CHECK(yard.on(sides));
    yard.step(4);
    yard.check_sent({"{[UserManager<I:affiliation=2><S:command=set_affiliation>]}"});
    yard.check_told("Affiliation changed successfully.");
    OA_CHECK(yard.on(profile));
    // The profile knows the new side, which closes the dialogue at once.
    yard.click("EditAffiliation");
    yard.click("Terror");
    yard.click("Ok");
    yard.step(4);
    OA_CHECK(yard.on(profile));
    yard.check_sent({});
}

// ---- The screens over a service of the test's own ----

/// The house screens alone on the stage. Profiles are kept until the test
/// answers them, in any order: a recording forgets a request once another is
/// made, and a server does not.
struct Lone {
    struct Asked {
        uint32_t user_id{};
        oa::boneyards::ProfileCallback profile{};
        void* context{};
    };

    std::vector<Asked> asked{};
    std::deque<HouseReply> replies{};
    HouseDialogues dialogues{};
    Stage stage;

    explicit Lone(oa::AssetStore& files)
        : stage(files, dialogues, [this](uint32_t) {
              for (; !replies.empty(); replies.pop_front())
                  dialogues.take(replies.front());
          }) {
        BoneyardsService service{};
        service.user = this;
        service.request_profile = [](void* user,
                                     uint32_t user_id,
                                     oa::boneyards::ProfileCallback profile,
                                     oa::boneyards::LadderCallback,
                                     void* context) {
            static_cast<Lone*>(user)->asked.push_back({user_id, profile, context});
            return oa::boneyards::ServiceResult::ok;
        };
        service.house_info_req = [](void*, const char*, uint32_t) {
            return oa::boneyards::ServiceResult::ok;
        };
        dialogues.set_font_folder(
            oa::platform::path_to_utf8(oa::platform::text_font::bundled_font_directory())
        );
        dialogues.bind(&service);
        dialogues.set_player(1);
    }

    /// Answers one of the profile requests.
    void answer(std::size_t at, const std::vector<std::pair<std::string, std::string>>& texts) {
        OA_CHECK(at < asked.size());
        if (at >= asked.size())
            return;
        Answer reply{texts};
        const auto fields = reply.fields();
        const Asked request = asked[at];
        request.profile(request.context, true, &fields);
        stage.step(1);
    }

    /// Delivers a house reply.
    void
    reply(const char* command, const std::vector<std::pair<const char*, const char*>>& fields) {
        HouseReply made{};
        std::snprintf(made.command, sizeof made.command, "%s", command);
        for (const auto& [key, value] : fields) {
            auto& field = made.fields[made.field_count++];
            std::snprintf(field.key, sizeof field.key, "%s", key);
            std::snprintf(field.value, sizeof field.value, "%s", value);
        }
        replies.push_back(made);
        stage.step(1);
    }

    /// Opens the house of a player on the side of honour, who leads it.
    void open_house() {
        OA_CHECK(dialogues.enter());
        answer(0, {{"TEAM_ID", "42"}, {"CRUSADES_ALLEGIANCE", "1"}, {"CRUSADES_RANK", "5"}});
        OA_CHECK(stage.on(kHonour));
        reply("house_core", {{"name", "House of Tests"}, {"fealty_uid", "16"}});
        reply("house_overview", {{"orders", "Hold the pass"}});
        // The first part of the list shows nothing yet.
        stage.click("Members");
        reply("house_members", {{"user_ids", "16"}, {"user_names", "Bob"}, {"status", "B"}});
        OA_CHECK(stage.rows("List").empty() && dialogues.member_count() == 0);
        reply(
            "house_members",
            {{"user_ids", "1 21"},
             {"user_names", "oa_check Carol"},
             {"status", "I @"},
             {"last", "1"}}
        );
        OA_CHECK(stage.rows("List") == (Rows{"oa_check", "Bob", "Carol"}));
        OA_CHECK(dialogues.member_count() == 3 && dialogues.leader_name() == "oa_check");
    }
};

std::string long_text() {
    std::string all;
    for (int i = 0; i < 30; ++i)
        all += "Bob kept the gates of Elsin. ";
    return all;
}

/// A member's answer is shown only while that member is the one chosen.
void check_late_profile(oa::AssetStore& files) {
    Lone lone(files);
    lone.open_house();
    auto& stage = lone.stage;
    stage.click(stage.row("List", 1));
    // Another row waits for this one's answer.
    stage.click(stage.row("List", 2));
    OA_CHECK(lone.asked.size() == 2);
    stage.click("Online");
    stage.click("Members");
    stage.click(stage.row("List", 2));
    OA_CHECK(lone.asked.size() == 3);
    if (lone.asked.size() != 3)
        return;
    OA_CHECK(lone.asked[1].user_id == 0x16 && lone.asked[2].user_id == 0x21);
    const Page waiting = page_of(lone.dialogues);
    lone.answer(1, {{"BIOBOX", long_text()}});
    OA_CHECK(page_of(lone.dialogues) == waiting && lone.dialogues.scroll().last == 0);
    lone.answer(2, {});
    OA_CHECK(lone.dialogues.scroll().last == 0);
    // Her answer has come, so Bob can be chosen, whose page is long.
    stage.click(stage.row("List", 1));
    lone.answer(3, {{"BIOBOX", long_text()}});
    OA_CHECK(page_of(lone.dialogues) != waiting && lone.dialogues.scroll().last > 0);

    // An answer after the console has closed changes nothing.
    stage.click(stage.row("List", 2));
    stage.click("WarRoom");
    lone.answer(4, {{"BIOBOX", long_text()}});
    OA_CHECK(stage.on("byupdateconsole") && lone.dialogues.screen().empty());
}

/// The overview and the achievements read a page each, filled in from the
/// house. The game installs neither, so two stand in for them here.
void check_house_pages(const fs::path& game) {
    const fs::path scratch = oa::test::make_scratch_directory("oa-kingdoms-house-pages");
    const auto store = [&](const char* folder, const char* overview, const char* achievements) {
        const fs::path pages = scratch / folder / "boneyards" / "Profile";
        fs::create_directories(pages);
        std::ofstream(pages / "TAK_HouseO.htm", std::ios::binary) << overview;
        std::ofstream(pages / "TAK_HouseA.htm", std::ios::binary) << achievements;
        oa::AssetStore files(std::vector<fs::path>{scratch / folder, game});
        files.discover(oa::kingdoms_discovery_plan());
        return files;
    };
    {
        oa::AssetStore tagged = store(
            "tagged",
            "<html><body>Orders: <$orders|none$><br>Side <$ladder_subid|0$></body></html>",
            "<html><body>Led by <$house_leader|nobody$></body></html>"
        );
        const oa::AssetStore typed = store(
            "typed",
            "<html><body>Orders: Hold the pass<br>Side 1</body></html>",
            "<html><body>Led by oa_check</body></html>"
        );
        const auto wanted = [&](const char* file) {
            profiles::ProfilePage page(file, {"HTML_LEFT", "HTML_RIGHT", 301, 239});
            page.set_font_folder(
                oa::platform::path_to_utf8(oa::platform::text_font::bundled_font_directory())
            );
            page.load(typed, {});
            Page samples;
            for (const auto& half : page.pictures())
                samples.insert(samples.end(), half.samples.begin(), half.samples.end());
            return samples;
        };
        const Page overview = wanted("boneyards/Profile/TAK_HouseO.htm");
        const Page achievements = wanted("boneyards/Profile/TAK_HouseA.htm");
        OA_CHECK(overview != achievements);
        Lone lone(tagged);
        lone.open_house();
        lone.stage.click("Overview");
        OA_CHECK(page_of(lone.dialogues) == overview);
        lone.stage.click(lone.stage.row("List", 1));
        OA_CHECK(page_of(lone.dialogues) == achievements);
    }
    std::error_code ignored;
    fs::remove_all(scratch, ignored);
}

/// What a player in no house reads, and the choice that stands first.
void check_outside(oa::AssetStore& files) {
    constexpr const char* none = "0";
    constexpr const char* waiting = "50331648";

    const struct {
        const char* team;
        const char* rank;
        const char* message;
        const char* first;
        bool creates;
    } players[] = {
        {none,
         "4",
         "You must be invited by a house member to join a house. You may create your own house.",
         "CreateH",
         true},
        {none,
         "3",
         "You must be invited by a house member to join a house. You must achieving the 4th rank "
         "before you can create a house.",
         "ChatRoom",
         false},
        {waiting,
         "4",
         "Your house membership is pending. You may create your own house. Doing so will cancel "
         "your pending membership.",
         "ChatRoom",
         true},
        {waiting,
         "3",
         "Your house membership is pending. You must achieving the 4th rank before you can create "
         "your own house.",
         "NewsNInfo",
         false},
    };

    for (const auto& player : players) {
        Lone lone(files);
        auto& stage = lone.stage;
        OA_CHECK(lone.dialogues.enter());
        lone.answer(0, {{"TEAM_ID", player.team}, {"CRUSADES_RANK", player.rank}});
        OA_CHECK(stage.on(kOutside));
        OA_CHECK(stage.text("Message") == player.message);
        for (const char* radio : {"ChatRoom", "NewsNInfo", "Help", "CreateH"})
            OA_CHECK((stage.at(radio).state == 1) == (std::string_view(radio) == player.first));
        OA_CHECK((stage.at("CreateH").width != 0) == player.creates);
        stage.click("Help");
        stage.click("Ok");
        OA_CHECK(stage.text("Message") == "The online help is not in this build.");
        stage.click("Ok");
        OA_CHECK(stage.on("byupdateconsole") && lone.dialogues.screen().empty());
    }

    // A profile that says nothing of houses opens nothing.
    Lone lone(files);
    OA_CHECK(lone.dialogues.enter());
    lone.answer(0, {{"CRUSADES_RANK", "5"}});
    OA_CHECK(lone.stage.on("byupdateconsole"));
    lone.dialogues.bind(nullptr);
    OA_CHECK(!lone.dialogues.enter());
}

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("the War Room's houses");
    const std::string install = oa::platform::path_to_utf8(folder);
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    {
        Yard yard(store, kLeader, install.c_str());
        check_pages(yard);
        if (yard.on(kHonour)) {
            check_member_pages(yard);
            check_actions(yard);
            check_ways_out(yard);
        }
    }
    check_member(store, install.c_str());
    check_invitation(store, install.c_str());
    check_change_of_side(store, install.c_str());
    check_late_profile(store);
    check_house_pages(folder);
    check_outside(store);
    return oa::test::check_exit_status();
}
