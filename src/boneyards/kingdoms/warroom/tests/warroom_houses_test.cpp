// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The house screens on the game's multiplayer screens, driven by Rover
// replays through the War Room session. The player reaches them through the
// Crusades' war room, everything is done with the pointer and the keys, and
// what the service received is read from the replay.

#include "oa/boneyards/kingdoms_crusades.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_houses.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_profile/profile_page.hpp"
#include "oa/boneyards/kingdoms_warroom/front_dialogue.hpp"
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
#include <utility>
#include <vector>

namespace {

using namespace oa::boneyards::war_room_stage;
namespace fs = std::filesystem;
namespace crusades = oa::boneyards::kingdoms_crusades;
namespace profiles = oa::boneyards::kingdoms_ui_screens_by_profile;
using oa::boneyards::BoneyardsService;
using oa::boneyards::HouseReply;
using oa::boneyards::kingdoms_ui_screens_by_houses::HouseDialogues;
using oa::boneyards::kingdoms_ui_screens_by_nni::ContentsKind;
using oa::boneyards::kingdoms_warroom::FrontDialogue;

constexpr const char* kLeader = OA_KINGDOMS_WARROOM_TEST_DATA "/house_leader.replay";
constexpr const char* kMember = OA_KINGDOMS_WARROOM_TEST_DATA "/house_terror.replay";
constexpr const char* kLed = OA_KINGDOMS_WARROOM_TEST_DATA "/kingdoms_houses.replay";
constexpr const char* kTurncoat = OA_KINGDOMS_WARROOM_TEST_DATA "/house_affiliation.replay";
constexpr std::string_view kRejectAll = "Reject everyone who waits for your house?";
constexpr int32_t kDown = 0x40000051, kUp = 0x40000052;

constexpr std::string_view kWarRoom = "bymetawarconsole";
constexpr std::string_view kHonour = "byhouseconsole_honor";
constexpr std::string_view kTerror = "byhouseconsole_terror";
constexpr std::string_view kOutside = "byhousenonmember";
constexpr std::string_view kCrest = "byhcrestdialogue";
constexpr std::string_view kTexts = "byhcreate1dialogue";
constexpr std::string_view kMoreTexts = "byhcreate2dialogue";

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
    // The name takes the place of Overview when the house answers.
    const Rows parts = yard.rows("List");
    OA_CHECK(parts.size() == 2 && parts.back() == "Achievements");
    OA_CHECK(parts.front() == "House of Tests");
    const Page overview = page_of(yard.dialogue);
    OA_CHECK(yard.shade(0, chosen) == 190 && yard.shade(1, chosen) == 0);
    OA_CHECK(yard.help() == "Change Orders");
    yard.click(yard.row("List", 1));
    OA_CHECK(yard.shade(0, chosen) == 0 && yard.shade(1, chosen) == 190);
    OA_CHECK(page_of(yard.dialogue) != overview);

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
    OA_CHECK(yard.help() == "Reject All" && yard.at("ActionButton").state == 2);
    yard.click("Overview");
    OA_CHECK(yard.rows("List").size() == 2 && yard.shade(0, chosen) == 190);
    yard.click("ActionButton");
    // The house's texts are there to be changed, and Cancel sends nothing.
    OA_CHECK(yard.on(kTexts) && yard.typed("OotD") == "Hold the pass");
    OA_CHECK(yard.typed("Creed") == "For honour");
    yard.click("Cancel");
    OA_CHECK(yard.on(kHonour));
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
    OA_CHECK(yard.on("rc4line"));
    OA_CHECK(yard.menu() == (Rows{"View Profile", "Set Champion", "Set Leader", "Boot Member"}));
    // The lines are words alone, and the one under the pointer is shaded.
    OA_CHECK(yard.at("1").frames.empty() && yard.at("4").frames.empty());
    yard.screens.hover(yard.centre("4").x, yard.centre("4").y);
    OA_CHECK(yard.at("MenuShade").y == yard.at("4").y && yard.at("MenuShade").height > 0);
    yard.click("4");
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
    OA_CHECK(yard.on("rc4line"));
    OA_CHECK(yard.menu() == (Rows{"View Profile", "Page Member", "Set Leader", "Boot Member"}));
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

    // Only Eve and Finn answer for themselves. Eve's invitation is taken
    // back, and Finn cannot be turned away.
    yard.click("Pending");
    yard.click(yard.row("List", 0), true);
    OA_CHECK(yard.on("rc2line"));
    OA_CHECK(yard.menu() == (Rows{"View Profile", "Reject User"}));
    yard.click("2");
    yard.check_told("Reject Eve from your house?");
    yard.step(4);
    yard.check_sent({member_request("Boot", "37"), kAskMembers});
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
    yard.check_told(kRejectAll, "Cancel");
    OA_CHECK(yard.on(kHonour));
    yard.click("ActionButton");
    yard.check_told(kRejectAll);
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
    // The news and the help open in the house's place, still in the Crusades,
    // and lead to their war room and to their map.
    yard.click("News");
    yard.step(4);
    OA_CHECK(yard.on("bynniconsole"));
    yard.click("WarRoom");
    yard.step(4);
    enter();
    yard.click("Help");
    yard.step(4);
    OA_CHECK(yard.on("byhelpconsole"));
    yard.click("Metagame");
    yard.step(4);
    OA_CHECK(yard.on("bymetaconsole"));
    yard.click("MetaWarConsole");
    yard.step(4);
    enter();
    yard.click("Metagame");
    yard.step(2);
    OA_CHECK(yard.on("bymetaconsole"));
    yard.click("MetaWarConsole");
    yard.step(4);
    enter();
    // Escape stays in the house, and the way out leaves.
    yard.key(kEscape);
    yard.step(4);
    OA_CHECK(yard.on(kHonour));
    yard.click("Back");
    yard.step(4);
    OA_CHECK(yard.on("selectgame"));
}

/// A member who does not lead reads other buttons, and nothing is sent without their Ok.
void check_member(oa::AssetStore& files, const char* install) {
    Yard yard(files, kMember, install);
    yard.click("Quickplay");
    yard.step(6);
    OA_CHECK(yard.on(kTerror));
    (void)yard.sent();
    OA_CHECK(yard.help() == "Leave House");
    yard.click("ActionButton");
    yard.check_told("Leave the house House of Tests?", "Cancel");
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
    OA_CHECK(yard.rows("PeopleList") == (Rows{"No Battles", "elsin", "Kirenna", "oa_check"}));
    yard.click(yard.row("PeopleList", 1), true);
    OA_CHECK(yard.on("rc3line"));
    yard.key(kEscape);
    yard.click(yard.row("PeopleList", 2), true);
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
    Rows sent{}; ///< the house requests made since the last check
    std::deque<HouseReply> replies{};
    HouseDialogues dialogues{};
    profiles::ProfileDialogues sides{}; ///< asks for a side, over the houses
    FrontDialogue front{sides, dialogues};
    Stage stage;

    explicit Lone(oa::AssetStore& files, const crusades::CrestPictures* crests = nullptr)
        : stage(files, front, [this](uint32_t) {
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
        service.house_info_req = [](void* user, const char* type, uint32_t house_id) {
            return note(user, std::string("info ") + type + " " + hex(house_id));
        };
        service.set_house_member_info =
            [](void* user, const char* type, uint32_t user_id, uint32_t house_id) {
                return note(user, std::string(type) + " " + hex(user_id) + " in " + hex(house_id));
            };
        service.find_house_default_crest = [](void* user, uint32_t crest) {
            return note(user, "find " + hex(crest));
        };
        service.create_house = [](void* user, const char* name, uint32_t crest, int32_t side) {
            return note(
                user,
                std::string("create ") + name + ", " + hex(crest) + ", side " + std::to_string(side)
            );
        };
        service.set_affiliation = [](void* user, int32_t side) {
            return note(user, "side " + std::to_string(side));
        };
        service.set_house_info = [](void* user,
                                    uint32_t house_id,
                                    const char* orders,
                                    const char* creed,
                                    const char* contact_info,
                                    const char* house_desc) {
            return note(
                user,
                "texts " + hex(house_id) + ": " + orders + "|" + creed + "|" + contact_info + "|" +
                    house_desc
            );
        };
        dialogues.set_crests(crests);
        dialogues.set_profiles(&sides);
        sides.bind(&service);
        sides.set_player(1);
        dialogues.set_font_folder(
            oa::platform::path_to_utf8(oa::platform::text_font::bundled_font_directory())
        );
        dialogues.bind(&service);
        dialogues.set_player(1);
    }

    /// Writes a number as the server's requests do.
    static std::string hex(uint32_t number) {
        char digits[9]{};
        std::snprintf(digits, sizeof digits, "%x", static_cast<unsigned int>(number));
        return digits;
    }

    /// Keeps a house request made through the service.
    static oa::boneyards::ServiceResult note(void* user, std::string request) {
        static_cast<Lone*>(user)->sent.push_back(std::move(request));
        return oa::boneyards::ServiceResult::ok;
    }

    /// Checks the house requests made since the last call.
    void check_sent(const Rows& wanted) {
        const Rows found = std::exchange(sent, {});
        OA_CHECK(found == wanted);
        if (found != wanted)
            for (const auto& request : found)
                std::fprintf(stderr, "sent: %s\n", request.c_str());
    }

    /// Checks the sentence in front and closes it.
    void check_told(std::string_view text) {
        OA_CHECK(stage.text("Message") == text);
        if (stage.text("Message") != text)
            std::fprintf(stderr, "told: %s\n", stage.text("Message").c_str());
        stage.click("Ok");
    }

    /// Opens the crest of a new house as a player on a side who is in none.
    void open_crest(const char* side) {
        OA_CHECK(dialogues.enter());
        answer(0, {{"TEAM_ID", "0"}, {"CRUSADES_ALLEGIANCE", side}, {"CRUSADES_RANK", "4"}});
        OA_CHECK(stage.on(kOutside));
        stage.click("Ok");
        OA_CHECK(stage.on(kCrest));
    }

    /// The five sliders' values: the icon and its colour, the shield and its two.
    [[nodiscard]] std::vector<int32_t> crest() const {
        std::vector<int32_t> values;
        for (const char* slider :
             {"IconSlider",
              "IconColorSlider",
              "ShieldSlider",
              "ShieldColor1Slider",
              "ShieldColor2Slider"})
            values.push_back(stage.at(slider).value);
        return values;
    }

    /// Answers the last of the profile requests, which must be the player's own.
    void answer_own(const std::vector<std::pair<std::string, std::string>>& texts) {
        OA_CHECK(!asked.empty() && asked.back().user_id == 1);
        answer(asked.size() - 1, texts);
    }

    /// Delivers the answer to a change of who is in a house.
    void settle(const char* type, bool done) {
        reply("house_member_info_set_conf", {{"result", done ? "1" : "0"}, {"type", type}});
    }

    /// Delivers a list of members in one part.
    void list(const char* ids, const char* names, const char* status) {
        reply(
            "house_members",
            {{"user_ids", ids}, {"user_names", names}, {"status", status}, {"last", "1"}}
        );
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

using Parts = std::vector<int32_t>;

/// The crest's five sliders, their locks and the five shields.
void check_crest(oa::AssetStore& files, const crusades::CrestPictures& crests) {
    Lone lone(files, &crests);
    lone.open_crest("1");
    auto& stage = lone.stage;
    OA_CHECK(lone.crest() == (Parts{0, 0, 0, 0, 0}));
    OA_CHECK(stage.text("IconValue") == "1/150" && stage.text("IconColorValue") == "1/15");
    OA_CHECK(stage.text("ShieldValue") == "1/80" && stage.text("ShieldColor1Value") == "1/15");
    OA_CHECK(stage.text("ShieldColor2Value") == "1/15");
    const Page first = page_of(lone.dialogues);
    // Five shields of 32 by 34 samples.
    OA_CHECK(first.size() == 5 * 32 * 34);

    // Previous goes down and Next up, round the ends of each range.
    stage.click("Previous");
    OA_CHECK(lone.crest() == (Parts{149, 14, 79, 14, 14}));
    OA_CHECK(stage.text("IconValue") == "150/150" && stage.text("ShieldColor2Value") == "15/15");
    const Page previous = page_of(lone.dialogues);
    OA_CHECK(previous != first);
    stage.click("Next");
    OA_CHECK(lone.crest() == (Parts{0, 0, 0, 0, 0}) && page_of(lone.dialogues) == first);
    stage.click("Next");
    OA_CHECK(lone.crest() == (Parts{1, 1, 1, 1, 1}));

    // The shield pressed becomes the middle one, by any of its pieces.
    stage.click("40");
    OA_CHECK(lone.crest() == (Parts{149, 14, 79, 14, 14}) && page_of(lone.dialogues) == previous);
    stage.click("03");
    OA_CHECK(lone.crest() == (Parts{1, 1, 1, 1, 1}));
    stage.click("21");
    stage.click(stage.centre("10"), true);
    OA_CHECK(lone.crest() == (Parts{1, 1, 1, 1, 1}));
    stage.click("12");
    OA_CHECK(lone.crest() == (Parts{2, 2, 2, 2, 2}));

    // A locked part stays, and its slider is grey until it is let go.
    const std::pair<const char*, const char*> locks[] = {
        {"IconLock", "IconSlider"},
        {"IColorLock", "IconColorSlider"},
        {"ShieldLock", "ShieldSlider"},
        {"PSColorLock", "ShieldColor1Slider"},
        {"SSColorLock", "ShieldColor2Slider"},
    };
    for (std::size_t at = 0; at < std::size(locks); ++at) {
        const auto& [lock, slider] = locks[at];
        Parts before = lone.crest();
        stage.click(lock);
        OA_CHECK(stage.at(lock).state == 4 && stage.at(slider).state == 0);
        stage.click("Next");
        for (std::size_t part = 0; part < before.size(); ++part)
            before[part] += part == at ? 0 : 1;
        OA_CHECK(lone.crest() == before);
        stage.click(lock);
        OA_CHECK(stage.at(lock).state == 3 && stage.at(slider).state == 2);
        OA_CHECK(lone.crest() == before);
    }

    // A slider moves its own part and paints the shields at once.
    const Page before = page_of(lone.dialogues);
    const Parts values = lone.crest();
    stage.click(stage.centre("incbutton"));
    OA_CHECK(lone.crest()[0] == values[0] + 1 && lone.crest()[1] == values[1]);
    OA_CHECK(stage.text("IconValue") == std::to_string(values[0] + 2) + "/150");
    OA_CHECK(page_of(lone.dialogues) != before);
    lone.check_sent({});
}

/// The closest default crest, whose parts the sliders take when the server
/// answers: recorded, but for the installed pictures' own ranges.
void check_found_crest(oa::AssetStore& files, const crusades::CrestPictures& crests) {
    Lone lone(files, &crests);
    lone.open_crest("1");
    auto& stage = lone.stage;
    stage.click("Next");
    stage.click("ShieldLock");
    stage.click("IconLock");
    stage.click("Submit");
    lone.check_sent({"find 1101101"});
    for (const char* lock : {"IconLock", "IColorLock", "ShieldLock", "PSColorLock", "SSColorLock"})
        OA_CHECK(stage.at(lock).state == 3);
    OA_CHECK(stage.at("ShieldSlider").state == 0 && stage.at("IconSlider").state == 0);
    OA_CHECK(stage.at("IconColorSlider").state == 2);

    const std::string none = "Could not find a valid default house";
    for (const char* refused : {"0", "1000000", "e30fa2b"}) {
        lone.reply("house_found", {{"house_id", refused}});
        lone.check_told(none);
        OA_CHECK(lone.crest() == (Parts{1, 1, 1, 1, 1}));
    }
    // The sliders move, also the grey ones. The shields wait for the next step.
    const Page shown = page_of(lone.dialogues);
    lone.reply("house_found", {{"house_id", "30fa2b"}});
    OA_CHECK(lone.crest() == (Parts{43, 10, 15, 3, 0}));
    OA_CHECK(stage.at("ShieldSlider").state == 0 && stage.at("IconColorSlider").state == 2);
    OA_CHECK(stage.text("IconValue") == "2/150" && page_of(lone.dialogues) == shown);
    lone.reply("house_found", {{"house_id", "ffffff"}});
    OA_CHECK(lone.crest() == (Parts{149, 14, 79, 14, 0}));
    lone.reply("house_found", {{"house_id", "1"}});
    OA_CHECK(lone.crest() == (Parts{1, 0, 0, 0, 0}));
    stage.click("Next");
    OA_CHECK(lone.crest() == (Parts{2, 1, 1, 1, 1}));
    OA_CHECK(stage.text("IconValue") == "3/150" && page_of(lone.dialogues) != shown);
}

/// A house is asked for on the player's own side. What the server refuses can
/// be put right, and an answer to a closed dialogue changes nothing.
void check_creation(oa::AssetStore& files, const crusades::CrestPictures& crests) {
    Lone lone(files, &crests);
    lone.open_crest("2");
    auto& stage = lone.stage;
    OA_CHECK(stage.at("OK").state == 0);
    stage.click("Next");
    stage.click("OK");
    lone.check_sent({});
    stage.screens.type("Iron Oath of the Northern Marches");
    stage.step(1);
    OA_CHECK(stage.typed("HName") == "Iron Oath of the Northern");
    OA_CHECK(stage.at("OK").state == 2);

    // The first crest of all is one the game refuses itself.
    stage.click("Previous");
    stage.click("OK");
    lone.check_told(
        "The crest you have selected is alrealdy reserved. Please select a different one."
    );
    lone.check_sent({});
    stage.click("Next");
    stage.click("OK");
    lone.check_sent({"create Iron Oath of the Northern, 1101101, side 2"});
    OA_CHECK(stage.on(kCrest) && stage.at("OK").state == 0);
    stage.click("OK");
    stage.key(kEnter);
    lone.check_sent({});
    lone.reply("house_created_conf", {{"house_id", "0"}, {"result", "-3"}});
    lone.check_told(
        "Both your house name and crest are already taken. Please select a different name and "
        "crest."
    );
    stage.step(1);
    OA_CHECK(stage.on(kCrest) && stage.at("OK").state == 2);
    OA_CHECK(stage.typed("HName") == "Iron Oath of the Northern");

    stage.click("OK");
    lone.check_sent({"create Iron Oath of the Northern, 1101101, side 2"});
    stage.click("Cancel");
    OA_CHECK(stage.on("byupdateconsole"));
    lone.reply("house_created_conf", {{"house_id", "2b"}});
    lone.reply("house_found", {{"house_id", "0"}});
    OA_CHECK(stage.on("byupdateconsole") && lone.dialogues.screen().empty());
    lone.check_sent({});
}

/// A founder who has chosen no side is asked for one, and the house is of it.
void check_founder_without_a_side(oa::AssetStore& files, const crusades::CrestPictures& crests) {
    constexpr std::string_view asks = "byeditaffiliationdialogue";
    const auto take_side = [](Lone& lone, const char* result) {
        HouseReply reply{};
        std::snprintf(reply.command, sizeof reply.command, "set_affiliation_conf");
        std::snprintf(reply.fields[0].key, sizeof reply.fields[0].key, "result");
        std::snprintf(reply.fields[0].value, sizeof reply.fields[0].value, "%s", result);
        reply.field_count = 1;
        lone.sides.take(reply);
        lone.stage.step(2);
    };
    for (const int32_t side : {1, 2}) {
        Lone lone(files, &crests);
        auto& stage = lone.stage;
        const auto ask = [&](std::size_t request) {
            OA_CHECK(lone.dialogues.enter());
            lone.answer(
                request, {{"TEAM_ID", "0"}, {"CRUSADES_ALLEGIANCE", "0"}, {"CRUSADES_RANK", "4"}}
            );
            OA_CHECK(stage.on(kOutside));
            (void)lone.dialogues.takes_standing();
            stage.click("Ok");
            OA_CHECK(stage.on(asks));
        };
        // Without a choice there is no house.
        ask(0);
        stage.click("Cancel");
        OA_CHECK(stage.on("byupdateconsole") && !lone.dialogues.takes_standing());
        lone.check_sent({});
        ask(1);
        stage.click(side == 1 ? "Honor" : "Terror");
        stage.click("Ok");
        const std::string asked = "side " + std::to_string(side);
        lone.check_sent({asked});
        // Nor is there one while the server refuses the side.
        take_side(lone, "1");
        lone.check_told("Affiliation could not be changed.\nTry again later.");
        stage.step(1);
        OA_CHECK(stage.on("byupdateconsole") && !lone.dialogues.takes_standing());
        ask(2);
        stage.click(side == 1 ? "Honor" : "Terror");
        stage.click("Ok");
        lone.check_sent({asked});
        take_side(lone, "0");
        lone.check_told("Affiliation changed successfully.");
        stage.step(1);
        OA_CHECK(stage.on(kCrest));
        const auto standing = lone.dialogues.takes_standing();
        OA_CHECK(standing && standing->side == side);
        stage.click("Next");
        stage.screens.type("Iron Oath");
        stage.step(1);
        stage.click("OK");
        lone.check_sent({"create Iron Oath, 1101101, " + asked});
    }
}

/// The texts of a new house, the ways back from them, and its console.
void check_new_texts(oa::AssetStore& files, const crusades::CrestPictures& crests) {
    Lone lone(files, &crests);
    lone.open_crest("2");
    auto& stage = lone.stage;
    const auto create = [&] {
        stage.screens.type("Iron Oath");
        stage.click("Next");
        stage.click("OK");
        lone.check_sent({"create Iron Oath, 1101101, side 2"});
        lone.reply("house_created_conf", {{"house_id", "2b"}});
        OA_CHECK(stage.on(kTexts) && stage.typed("Creed").empty());
    };
    create();
    // Cancel goes back to the crest, which starts again.
    stage.click("Cancel");
    OA_CHECK(stage.on(kCrest) && stage.typed("HName").empty());
    OA_CHECK(lone.crest() == (Parts{0, 0, 0, 0, 0}));
    create();
    stage.screens.type("Hold fast");
    stage.click("OotD");
    stage.screens.type("Muster at dawn");
    stage.click("OK");
    lone.check_sent({"texts 2b: Muster at dawn|Hold fast||"});
    OA_CHECK(stage.on(kMoreTexts));
    stage.click("Cancel");
    OA_CHECK(stage.on(kTexts) && stage.typed("Creed").empty() && stage.typed("OotD").empty());
    stage.click("OK");
    lone.check_sent({"texts 2b: |||"});
    stage.screens.type("Smiths and shields");
    stage.click("ContactInfo");
    stage.screens.type("Ask oa_check");
    stage.click("OK");
    lone.check_sent({
        "texts 2b: ||Ask oa_check|Smiths and shields",
        "info core_info 2b",
        "info overview 2b",
        "info members 2b",
        "info history 2b",
    });
    OA_CHECK(stage.on(kTerror));

    // An answer that the texts were not taken is told, whatever is open.
    const std::string failed = "Warning: House info could not be set. Please try to set this "
                               "information again later.";
    lone.reply("house_info_set_conf", {{"result", "0"}});
    OA_CHECK(stage.on(kTerror));
    lone.reply("house_info_set_conf", {{"result", "1"}});
    lone.check_told(failed);
    lone.reply("house_info_set_conf", {});
    lone.check_told(failed);
}

/// A leader changes the texts of the house.
void check_orders(oa::AssetStore& files) {
    Lone lone(files);
    lone.open_house();
    auto& stage = lone.stage;
    lone.reply("house_overview", {{"creed", "For honour"}, {"contact_info", "Write to us"}});
    stage.click("Overview");
    (void)std::exchange(lone.sent, {});
    stage.click("ActionButton");
    OA_CHECK(stage.on(kTexts));
    OA_CHECK(stage.typed("OotD") == "Hold the pass" && stage.typed("Creed") == "For honour");
    stage.screens.type(" and home");
    stage.click("OK");
    lone.check_sent({"texts 2a: Hold the pass|For honour and home||", "info overview 2a"});
    OA_CHECK(stage.on(kMoreTexts));
    OA_CHECK(stage.typed("ContactInfo") == "Write to us" && stage.typed("HDesc").empty());
    // Cancel closes it, and the console knows the first two texts.
    stage.click("Cancel");
    OA_CHECK(stage.on(kHonour));
    lone.check_sent({});
    stage.click("ActionButton");
    OA_CHECK(stage.on(kTexts) && stage.typed("Creed") == "For honour and home");
    stage.click("OK");
    (void)std::exchange(lone.sent, {});
    stage.screens.type("A fine house");
    stage.click("OK");
    lone.check_sent({"texts 2a: ||Write to us|A fine house", "info overview 2a"});
    OA_CHECK(stage.on(kHonour));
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
        OA_CHECK(stage.on("byupdateconsole") && lone.dialogues.screen().empty());
        OA_CHECK(lone.dialogues.takes_contents() == ContentsKind::help);
        OA_CHECK(!lone.dialogues.takes_contents());
        // The list of houses is the news console's.
        OA_CHECK(lone.dialogues.enter());
        lone.answer(1, {{"TEAM_ID", player.team}, {"CRUSADES_RANK", player.rank}});
        OA_CHECK(stage.on(kOutside));
        stage.click("NewsNInfo");
        stage.click("Ok");
        OA_CHECK(stage.on("byupdateconsole"));
        OA_CHECK(lone.dialogues.takes_contents() == ContentsKind::news);
    }

    // A profile that says nothing of houses opens nothing.
    Lone lone(files);
    OA_CHECK(lone.dialogues.enter());
    lone.answer(0, {{"CRUSADES_RANK", "5"}});
    OA_CHECK(lone.stage.on("byupdateconsole"));
    lone.dialogues.bind(nullptr);
    OA_CHECK(!lone.dialogues.enter());
}

// ---- Invitations, and leaving a house ----

constexpr const char* kInvitedTeam = "50331648";
constexpr const char* kLionsText = "knight_ann has invited you to join the house Order of Lions.";

oa::boneyards::HouseInvitation invitation(uint32_t house_id, uint32_t crest, const char* name) {
    oa::boneyards::HouseInvitation made{};
    made.house_id = house_id;
    made.crest = crest;
    std::snprintf(made.name, sizeof made.name, "%s", name);
    return made;
}

using Profile = std::vector<std::pair<std::string, std::string>>;

/// Shows the service's texts as they arrive, without installed house pages.
void check_house_texts(oa::AssetStore& store) {
    Lone lone(store);
    lone.open_house();
    lone.stage.click("Overview");
    OA_CHECK(lone.stage.rows("List") == (Rows{"House of Tests", "Achievements"}));
    Page previous = page_of(lone.dialogues);
    for (const auto& [field, words] : Profile{
             {"creed", "For honour"},
             {"orders", "Guard the ford"},
             {"house_desc", "A fine house"},
             {"contact_info", "Write to us"}
         }) {
        lone.reply("house_overview", {{field.c_str(), words.c_str()}});
        Page now = page_of(lone.dialogues);
        OA_CHECK(now != previous);
        previous = std::move(now);
    }
    lone.stage.click(lone.stage.row("List", 1));
    const Page waiting = page_of(lone.dialogues);
    lone.reply("house_history", {{"description", "Founded on 26 December 2026"}});
    const Page founded = page_of(lone.dialogues);
    OA_CHECK(founded != waiting);
    lone.reply("house_history", {{"description", "Won the winter campaign"}});
    OA_CHECK(page_of(lone.dialogues) != founded);
    lone.stage.click(lone.stage.row("List", 0));
    OA_CHECK(page_of(lone.dialogues) == previous);
}

/// The profile of a player a house has invited.
Profile invited_profile(const char* house_id, const char* name) {
    return {
        {"TEAM_ID", kInvitedTeam},
        {"CRUSADES_RANK", "2"},
        {"HOUSE_INVITE_ID", house_id},
        {"HOUSE_INVITE_NAME", name},
        {"HOUSE_INVITE_CREST", "13634888"},
    };
}

const Profile kNoHouse{{"TEAM_ID", "0"}, {"CRUSADES_RANK", "2"}};

/// Presses an answer to an invitation and its Ok.
void choose_answer(Stage& stage, const char* radio) {
    OA_CHECK(stage.on(kOutside));
    stage.click(radio);
    stage.click("Ok");
}

/// An invitation that comes while the player is online, and its three answers.
void check_invited_online(oa::AssetStore& files, const crusades::CrestPictures& crests) {
    Lone lone(files, &crests);
    auto& stage = lone.stage;
    const auto lions = invitation(7, 0xd00d48, "Order of Lions");
    lone.dialogues.invited(lions, kLionsText);
    stage.step(1);
    // It waits until the player is at a console.
    OA_CHECK(stage.on("byupdateconsole"));
    lone.dialogues.show_invitation();
    lone.answer_own(invited_profile("7", "Order of Lions"));
    lone.dialogues.show_invitation();
    stage.step(1);
    OA_CHECK(stage.on(kOutside) && stage.text("Message") == kLionsText);
    OA_CHECK(stage.text("SChatRoom") == "Join the House" && stage.text("SNewsNInfo") == "Decline");
    OA_CHECK(stage.text("SHelp") == "Answer Later" && stage.text("Question") == "Your answer:");
    // A key meant for the chat answers nothing.
    OA_CHECK(stage.at("Help").state == 1 && stage.at("ChatRoom").state != 1);
    OA_CHECK(stage.at("CreateH").width == 0);
    const auto crest = crusades::paint_crest(crests, crusades::crest_from_number(0xd00d48));
    OA_CHECK(crest.width == 32 && crest.height == 34);
    OA_CHECK(page_of(lone.dialogues) == crest.pixels);
    stage.click("Ok");
    OA_CHECK(stage.on("byupdateconsole") && lone.dialogues.pictures().empty());
    // It is not pressed on them again, and stands behind the Houses button.
    lone.dialogues.show_invitation();
    stage.step(1);
    OA_CHECK(stage.on("byupdateconsole"));
    lone.check_sent({});
    OA_CHECK(!lone.dialogues.takes_contents());

    // A second house is told of; the first is the one to answer.
    lone.dialogues.invited(invitation(9, 0x10101, "Iron Oath"), "elsin has invited you, too.");
    stage.step(1);
    lone.check_told("elsin has invited you, too.");
    lone.dialogues.show_invitation();
    stage.step(1);
    OA_CHECK(stage.on("byupdateconsole"));
    OA_CHECK(lone.dialogues.enter());
    lone.answer_own(invited_profile("7", "Order of Lions"));
    OA_CHECK(stage.text("Message") == kLionsText);

    // The server does not take the refusal, then does, and names the next house.
    choose_answer(stage, "NewsNInfo");
    lone.check_sent({"Boot 1 in 7"});
    lone.settle("Reject", false);
    lone.check_told("Unable to decline this invitation at this time. It may have ended.");
    lone.answer_own(invited_profile("7", "Order of Lions"));
    lone.dialogues.show_invitation();
    stage.step(1);
    OA_CHECK(stage.on("byupdateconsole"));
    // An invitation the leader has taken back is refused as a boot.
    OA_CHECK(lone.dialogues.enter());
    lone.answer_own(invited_profile("7", "Order of Lions"));
    choose_answer(stage, "NewsNInfo");
    lone.check_sent({"Boot 1 in 7"});
    lone.settle("Boot", false);
    lone.check_told("Unable to decline this invitation at this time. It may have ended.");
    lone.answer_own(kNoHouse);
    // The house invites the player again.
    OA_CHECK(lone.dialogues.enter());
    lone.answer_own(invited_profile("7", "Order of Lions"));
    choose_answer(stage, "NewsNInfo");
    lone.settle("Reject", true);
    lone.answer_own(invited_profile("9", "Iron Oath"));
    lone.dialogues.show_invitation();
    stage.step(1);
    OA_CHECK(stage.on(kOutside));
    OA_CHECK(stage.text("Message") == "You have been invited to join the house Iron Oath.");
    lone.check_sent({"Boot 1 in 7"});

    // That one has been taken back by now.
    choose_answer(stage, "ChatRoom");
    lone.check_sent({"Accept 1 in 9"});
    lone.settle("Accept", false);
    lone.check_told("Unable to join this house at this time. The invitation may have ended.");
    lone.answer_own(kNoHouse);
    OA_CHECK(lone.dialogues.enter());
    lone.answer_own(kNoHouse);
    OA_CHECK(
        stage.on(kOutside) && stage.text("SChatRoom") != "Join the House" &&
        lone.dialogues.pictures().empty()
    );
    // An invitation that comes now takes the open dialogue's place.
    lone.dialogues.invited(lions, kLionsText);
    stage.step(1);
    OA_CHECK(stage.text("Message") == kLionsText && stage.at("Help").state == 1);

    // The player joins, and their house opens on its own side.
    choose_answer(stage, "ChatRoom");
    lone.check_sent({"Accept 1 in 7"});
    (void)lone.dialogues.takes_standing();
    lone.settle("Accept", true);
    lone.answer_own({{"TEAM_ID", "7"}, {"CRUSADES_ALLEGIANCE", "2"}, {"CRUSADES_RANK", "2"}});
    OA_CHECK(stage.on(kTerror));
    const auto standing = lone.dialogues.takes_standing();
    OA_CHECK(standing && standing->house == 7U && standing->side == 2);
    OA_CHECK(!lone.dialogues.takes_standing());
    lone.check_sent({"info core_info 7", "info overview 7", "info members 7", "info history 7"});
}

/// A player who founds a house has no invitation left.
void check_founder(oa::AssetStore& files, const crusades::CrestPictures& crests) {
    Profile profile = invited_profile("7", "Order of Lions");
    profile[1].second = "4";
    profile.emplace_back("CRUSADES_ALLEGIANCE", "2");
    {
        Lone online(files, &crests);
        online.dialogues.invited(invitation(7, 0xd00d48, "Order of Lions"), kLionsText);
        online.dialogues.show_invitation();
        online.stage.step(1);
        OA_CHECK(online.stage.on("byupdateconsole"));
        online.answer_own(profile);
        online.dialogues.show_invitation();
        online.stage.step(1);
        OA_CHECK(
            online.stage.text("Message") ==
            "knight_ann has invited you to join the house Order of Lions. Creating a house of your "
            "own ends the invitation."
        );
        OA_CHECK(online.stage.at("CreateH").width != 0);
    }
    Lone lone(files, &crests);
    auto& stage = lone.stage;
    OA_CHECK(lone.dialogues.enter());
    lone.answer_own(profile);
    OA_CHECK(
        stage.text("Message") == "You have been invited to join the house Order of Lions. Creating "
                                 "a house of your own ends the invitation."
    );
    OA_CHECK(stage.at("Help").state == 1 && stage.at("CreateH").width != 0);
    choose_answer(stage, "CreateH");
    OA_CHECK(stage.on(kCrest));
    stage.screens.type("Iron Oath");
    stage.click("Next");
    stage.click("OK");
    lone.reply("house_created_conf", {{"house_id", "2b"}});
    const auto standing = lone.dialogues.takes_standing();
    OA_CHECK(standing && standing->house == 0x2bU);
    lone.stage.click("Cancel");
    lone.stage.click("Cancel");
    lone.dialogues.show_invitation();
    stage.step(1);
    OA_CHECK(stage.on("byupdateconsole"));
}

/// Leaving a house: the question for each kind of member, and what follows.
void check_leaving(oa::AssetStore& files) {
    const struct {
        const char* ids;
        const char* names;
        const char* status;
        bool leads;
        const char* question;
    } houses[] = {
        {"16 1", "Bob oa_check", "I H", false, "Leave the house House of Tests?"},
        {"1 16 21",
         "oa_check Bob Carol",
         "I B @",
         true,
         "Leave the house House of Tests?\n\nIts champion becomes its leader."},
        {"1 16 37",
         "oa_check Bob Eve",
         "I @ P",
         true,
         "Leave the house House of Tests?\n\nThe member who joined first becomes its leader."},
        // Eve is invited and no member.
        {"1 37",
         "oa_check Eve",
         "I P",
         true,
         "Leave the house House of Tests?\n\nYou are its only member, so the house is disbanded."},
    };

    for (const auto& house : houses) {
        Lone lone(files);
        auto& stage = lone.stage;
        lone.open_house();
        stage.click("Overview");
        lone.dialogues.members_may_differ();
        lone.list(house.ids, house.names, house.status);
        (void)std::exchange(lone.sent, {});
        const auto ask = [&] {
            if (!house.leads) {
                stage.click("Overview");
                OA_CHECK(stage.at("ActionButton").help.text.text == "Leave House");
            } else {
                stage.click("Members");
                stage.click(stage.row("List", 0));
            }
            stage.click("ActionButton");
        };
        ask();
        lone.check_told(house.question);
        lone.check_sent({"Leave 1 in 2a"});
        // Refused: the house stays, and its list is asked for again.
        lone.settle("Leave", false);
        lone.check_told("Unable to leave the house at this time. Please try again later.");
        OA_CHECK(stage.on(kHonour));
        lone.check_sent({"info members 2a"});
        lone.list(house.ids, house.names, house.status);
        ask();
        lone.check_told(house.question);
        (void)std::exchange(lone.sent, {});
        lone.settle("Leave", true);
        lone.answer_own(kNoHouse);
        OA_CHECK(stage.on(kOutside));
        const auto standing = lone.dialogues.takes_standing();
        OA_CHECK(standing && standing->house == 0U);
        lone.check_sent({});
    }

    // A leader's own row says so in its menu too. A server without the word
    // refuses it and names nothing.
    Lone lone(files);
    lone.open_house();
    auto& stage = lone.stage;
    (void)std::exchange(lone.sent, {});
    stage.click(stage.row("List", 0), true);
    OA_CHECK(stage.menu() == (Rows{"View Profile", "Page Member", "Leave House"}));
    stage.click("3");
    lone.check_told(houses[1].question);
    lone.check_sent({"Leave 1 in 2a"});
    lone.reply("house_member_info_set_conf", {{"result", "0"}});
    lone.check_told("Unable to leave the house at this time. Please try again later.");
}

/// A leader hands the house over, and hears of what others have done.
void check_new_leader(oa::AssetStore& files) {
    Lone lone(files);
    lone.open_house();
    auto& stage = lone.stage;
    (void)std::exchange(lone.sent, {});
    const auto hand_over = [&] {
        stage.click(stage.row("List", 2), true);
        OA_CHECK(stage.on("rc4line"));
        stage.click("3");
        lone.check_told("Make Carol the leader of your house? You stay in it as a member.");
        lone.check_sent({"SetLeader 21 in 2a"});
    };
    hand_over();
    lone.settle("SetLeader", false);
    lone.check_told("Unable to set house leader at this time. Please try again later.");
    lone.check_sent({});
    hand_over();
    lone.settle("SetLeader", true);
    lone.check_sent({"info members 2a"});
    lone.list("16 1 21", "Bob oa_check Carol", "B H A");
    // Those who follow the leader follow the new one.
    lone.check_sent({"info core_info 2a"});
    OA_CHECK(lone.dialogues.leader_name() == "Carol");
    OA_CHECK(stage.rows("List") == (Rows{"Carol", "Bob", "oa_check"}));
    OA_CHECK(stage.at("ActionButton").help.text.text == "Pledge Fealty");

    // A message that comes while the list is on its way asks once more after it.
    lone.dialogues.members_may_differ();
    lone.check_sent({"info members 2a"});
    lone.dialogues.members_may_differ();
    lone.check_sent({});
    lone.list("16 1 21", "Bob oa_check Carol", "B H A");
    lone.check_sent({"info members 2a"});
    lone.list("16 1", "Bob oa_check", "A I");
    lone.check_sent({"info core_info 2a"});
    OA_CHECK(stage.at("ActionButton").help.text.text == "Boot House Member");
    OA_CHECK(lone.dialogues.member_count() == 2);

    // Bob, who leads now, has booted the player.
    lone.dialogues.members_may_differ();
    const std::size_t asked = lone.asked.size();
    lone.list("16", "Bob", "A");
    OA_CHECK(lone.asked.size() == asked + 1);
    lone.answer_own(kNoHouse);
    OA_CHECK(stage.on(kOutside));

    // With no house open a refusal is told, and nothing is asked again.
    stage.click("Cancel");
    (void)std::exchange(lone.sent, {});
    lone.dialogues.invite(5, 0x2a);
    lone.settle("Nominate", false);
    lone.check_told("Unable to nominate this user at this time. Please try again later.");
    lone.dialogues.members_may_differ();
    lone.check_sent({"Nominate 5 in 2a"});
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
    check_house_texts(store);
    check_outside(store);
    crusades::CrusadesData war;
    std::string error;
    OA_CHECK(crusades::load_crusades_data(install, &war, &error));
    check_crest(store, war.crests);
    check_found_crest(store, war.crests);
    check_creation(store, war.crests);
    check_founder_without_a_side(store, war.crests);
    check_new_texts(store, war.crests);
    check_orders(store);
    check_invited_online(store, war.crests);
    check_founder(store, war.crests);
    check_leaving(store);
    check_new_leader(store);
    return oa::test::check_exit_status();
}
