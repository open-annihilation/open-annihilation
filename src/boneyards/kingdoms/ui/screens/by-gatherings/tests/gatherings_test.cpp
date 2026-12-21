// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the gathering, locator and Quick Play dialogues do with answers a
// replay does not give: refusals, late and partial answers, and limits. The
// service is scripted and no game files are read.
#include "oa/boneyards/kingdoms_ui_screens_by_gatherings.hpp"

#include "oa/boneyards/screens/chat.hpp"

#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace {

namespace fs = std::filesystem;
using namespace oa::boneyards;
using kingdoms_ui_screens_by_gatherings::Gathering;
using kingdoms_ui_screens_by_gatherings::Gatherings;
using oa::formats::gui::Kind;
using oa::formats::gui::Widget;

/// The service: what was asked of it, and the answers it holds back.
struct Service {
    OfflineServiceState people{};
    BoneyardsService table = boneyards_offline_service(&people);
    std::vector<std::string> sent{};
    LocateCallback person{};
    void* person_context{};
    GameLocateCallback battle{};
    void* battle_context{};
    ServiceResult join{ServiceResult::ok};
    std::deque<QuickPlayNotice> notices{};
};

/// A player in the War Room, with a panel that holds only the entries typed in.
struct Player {
    Service service{};
    screens::ChatSession session{};
    screens::ChatRules rules{};
    std::unique_ptr<screens::ChatConsole> chat{std::make_unique<screens::ChatConsole>()};
    Gatherings dialogues{};
    Widget panel{};

    Player() {
        auto& table = service.table;
        // The offline service keeps its own state; only these calls use the player.
        static Player* active{};
        active = this;
        table.locate_user = [](void*, const char*, LocateCallback answer, void* context) {
            active->service.person = answer;
            active->service.person_context = context;
            return ServiceResult::pending;
        };
        table.locate_game = [](void*, const char*, GameLocateCallback answer, void* context) {
            active->service.battle = answer;
            active->service.battle_context = context;
            return ServiceResult::pending;
        };
        table.quickplay_join = [](void*, const QuickPlayQuery*) { return active->service.join; };
        table.quickplay_cancel = [](void*) {
            active->service.sent.emplace_back("stop");
            return ServiceResult::ok;
        };
        table.quickplay_answer = [](void*, const char* offer, int32_t accept) {
            active->service.sent.push_back(offer + std::string(accept != 0 ? " yes" : " no"));
            return ServiceResult::ok;
        };
        table.quickplay_take = [](void*, QuickPlayNotice* out) {
            auto& notices = active->service.notices;
            if (notices.empty())
                return false;
            *out = notices.front();
            notices.pop_front();
            return true;
        };
        table.create_room =
            [](void*, uint32_t, const char* name, const char* description, const char* password) {
                for (const char* text : {name, description, password})
                    active->service.sent.emplace_back(text);
                return ServiceResult::pending;
            };
        session.area_id = 1;
        screens::ChatUi ui{};
        ui.message_box = [](void*, const char* text) { OA_CHECK(active->dialogues.tell(text)); };
        screens::chat_console_init(chat.get(), &session, &table, ui);
        kingdoms_ui_screens_by_gatherings::set_gathering_rules(rules);
        chat->rules = &rules;
        dialogues.begin(
            table, {chat.get(), this, [](void*, const Gathering& room, const char* password) {
                        active->service.sent.push_back(
                            std::to_string(room.area) + "/" + std::to_string(room.id) + " " +
                            (password != nullptr ? password : "asks")
                        );
                    }}
        );
        OA_CHECK(dialogues.open() && dialogues.screen().empty());
    }

    void type(const char* entry, const std::string& text) {
        Widget w;
        w.kind = Kind::single_edit;
        w.name.text = entry;
        w.edit_text.text = text;
        panel.children.push_back(std::move(w));
    }

    void press(const char* control) { dialogues.press(panel, control); }

    std::string notice() { return dialogues.take_notice().text; }

    /// Returns the words of one list's rows.
    [[nodiscard]] std::vector<std::string> rows(std::string_view list) const {
        std::vector<std::string> texts;
        for (const auto& one : dialogues.lists())
            if (one.control == list)
                for (const auto& row : one.rows)
                    texts.push_back(row.text);
        return texts;
    }
};

/// Each entry holds what the service keeps of it, and only a password is hidden.
void check_limits() {
    const Player player;
    OA_CHECK(player.dialogues.text_limit("Name") == 63);
    OA_CHECK(player.dialogues.text_limit("Password") == 63);
    OA_CHECK(player.dialogues.text_limit("GatheringDesc") == 255);
    OA_CHECK(player.dialogues.masked("Password") && !player.dialogues.masked("Name"));
}

/// A gathering that could not be made leaves its dialogue open and says so
/// over it. One made late leaves another dialogue open.
void check_creation() {
    Player player;
    OA_CHECK(!player.dialogues.tell("dropped") && player.notice().empty());
    player.dialogues.create();
    player.type("Name", std::string(70, 'n'));
    player.type("GatheringDesc", std::string(300, 'd'));
    player.type("Password", std::string(70, 'p'));
    player.press("Okay");
    OA_CHECK(
        player.service.sent == (std::vector<std::string>{
                                   std::string(63, 'n'), std::string(255, 'd'), std::string(63, 'p')
                               })
    );
    screens::chat_on_room_created(player.chat.get(), 0, 0, "");
    OA_CHECK(player.dialogues.screen() == "bygatheringcreatedialogue");
    OA_CHECK(player.notice() == "The gathering could not be created.");
    player.dialogues.locate();
    player.dialogues.created();
    OA_CHECK(player.dialogues.screen() == "bylocatordialogue");
    player.dialogues.create();
    player.dialogues.created();
    OA_CHECK(player.dialogues.screen().empty());
}

/// A gathering's page goes there without a password, which the console asks for.
void check_entry() {
    Player player;
    const Gathering keep{1, 102, "Locked Keep", 2, true};
    player.dialogues.view(keep);
    OA_CHECK(player.dialogues.screen() == "byviewgatheringdialogue");
    OA_CHECK(!player.dialogues.holds("oa_by_gathering_password"));
    player.press("Okay");
    player.dialogues.ask_password(keep);
    OA_CHECK(player.dialogues.screen() == "oa_by_gathering_password");
    OA_CHECK(
        !player.dialogues.holds("byviewgatheringdialogue") && player.dialogues.holds("rc3line")
    );
    player.type("Password", "key");
    player.press("Ok");
    OA_CHECK(player.service.sent == (std::vector<std::string>{"1/102 asks", "1/102 key"}));
    OA_CHECK(player.dialogues.screen().empty());
}

/// A search for a battle shows each answer, and its dialogue closes with the last.
void check_battle_search() {
    Player player;
    player.dialogues.locate();
    player.press("Game");
    player.type("Name", "lake");
    player.press("Ok");
    GameLocateReport report{};
    std::snprintf(report.name, sizeof report.name, "Lake Siege");
    std::snprintf(report.game_id, sizeof report.game_id, "lake1");
    for (const bool last : {false, true}) {
        OA_CHECK(player.dialogues.screen() == "bylocatordialogue");
        report.last = last;
        player.service.battle(player.service.battle_context, &report);
        OA_CHECK(player.rows("List").front() == "Lake Siege");
    }
    OA_CHECK(player.dialogues.screen().empty());
}

/// The answer about a person's battle goes with that person's rows: one that
/// comes after another search, or after the session, changes nothing.
void check_named_battle() {
    Player player;
    const auto find_person = [&] {
        player.dialogues.locate();
        player.press("Player");
        player.type("Name", "dorn");
        player.press("Ok");
        LocateReport report{};
        report.status = static_cast<int32_t>(LocateStatus::in_battle);
        std::snprintf(report.user_name, sizeof report.user_name, "dorn");
        std::snprintf(report.game_name, sizeof report.game_name, "Lake Siege");
        player.service.person(player.service.person_context, &report);
    };
    GameLocateReport battle{};
    std::snprintf(battle.name, sizeof battle.name, "Lake Siege");
    std::snprintf(battle.game_id, sizeof battle.game_id, "lake1");
    battle.last = true;
    const auto answer = [&] { player.service.battle(player.service.battle_context, &battle); };

    find_person();
    const auto alone = player.rows("List");
    OA_CHECK(player.dialogues.quick_access(0) && !player.dialogues.quick_access(1));
    player.dialogues.find_named("Lake Siege");
    OA_CHECK(player.rows("List") == alone);
    answer();
    OA_CHECK(player.rows("List").size() == alone.size() + 1);
    OA_CHECK(player.dialogues.quick_access(static_cast<int32_t>(alone.size())));
    // The search is over, so a second answer is nobody's.
    answer();
    OA_CHECK(player.rows("List").size() == alone.size() + 1);

    player.dialogues.find_named("Lake Siege");
    find_person();
    answer();
    OA_CHECK(player.rows("List") == alone);
    player.dialogues.find_named("Lake Siege");
    player.dialogues.locate();
    OA_CHECK(!player.dialogues.quick_access(0));
    answer();
    OA_CHECK(!player.dialogues.quick_access(0) && player.rows("List").size() == 1);

    player.dialogues.find_named("Lake Siege");
    player.dialogues.end();
    answer();
    OA_CHECK(player.dialogues.lists().empty() && !player.dialogues.quick_access(0));
}

/// An answer that comes after the session ended changes nothing.
void check_late_battle() {
    Player player;
    player.dialogues.locate();
    player.press("Game");
    player.type("Name", "lake");
    player.press("Ok");
    player.dialogues.end();
    GameLocateReport report{};
    std::snprintf(report.name, sizeof report.name, "Lake Siege");
    std::snprintf(report.game_id, sizeof report.game_id, "lake1");
    player.service.battle(player.service.battle_context, &report);
    OA_CHECK(player.dialogues.lists().empty() && !player.dialogues.open());
}

/// A battle nobody answers for is missing after 90 thirtieths of a second.
void check_unanswered_search() {
    Player player;
    player.dialogues.locate();
    player.press("Game");
    player.type("Name", "lake");
    uint32_t clock = 1000;
    player.dialogues.pump(clock);
    player.press("Ok");
    for (int tenths = 1; tenths <= 30; ++tenths) {
        OA_CHECK(player.dialogues.screen() == "bylocatordialogue");
        player.dialogues.pump(clock += 100);
    }
    OA_CHECK(player.dialogues.screen().empty());
    OA_CHECK(player.rows("List").front() == "Unable to find game: lake.");
}

/// A refused search goes back to the card, an offered battle is declined, and
/// leaving stops the search.
void check_quick_play(const fs::path& scratch) {
    Player player;
    player.dialogues.quick_play();
    player.service.join = ServiceResult::not_connected;
    player.press("Okay");
    OA_CHECK(player.dialogues.screen() == "oa_by_quickplay" && !player.notice().empty());

    player.service.join = ServiceResult::ok;
    player.press("Okay");
    OA_CHECK(player.dialogues.screen() == "oa_by_quickplay_searching");
    OA_CHECK(player.dialogues.holds("oa_by_quickplay"));
    OA_CHECK(!player.dialogues.holds("bylocatordialogue"));
    // A crystal ball that is missing or cannot be read is left out.
    const auto has_ball = [&] {
        const oa::AssetStore files(scratch);
        player.dialogues.opened(player.panel, files);
        return std::ranges::any_of(player.panel.children, [](const Widget& w) {
            return w.name.text == "CrystalBallEffect";
        });
    };
    OA_CHECK(!has_ball());
    fs::create_directories(scratch / "anims");
    std::ofstream(scratch / "anims" / "crystalballeffect.gaf", std::ios::binary) << "broken";
    OA_CHECK(!has_ball());

    QuickPlayNotice found;
    found.kind = QuickPlayNoticeKind::found;
    std::snprintf(found.found.offer_id, sizeof found.found.offer_id, "o9");
    std::snprintf(found.found.game_id, sizeof found.found.game_id, "g1");
    found.found.game_known = true;
    player.service.notices.push_back(found);
    player.dialogues.pump(1000);
    OA_CHECK(player.service.sent == std::vector<std::string>{"o9 no"});

    player.service.sent.clear();
    player.press("Cancel");
    player.press("Okay");
    player.service.sent.clear();
    player.dialogues.end();
    OA_CHECK(player.service.sent == std::vector<std::string>{"stop"});
    OA_CHECK(player.dialogues.screen().empty());
}

} // namespace

int main() {
    const fs::path scratch = oa::test::make_scratch_directory("oa-kingdoms-gatherings-test");
    check_limits();
    check_creation();
    check_entry();
    check_battle_search();
    check_named_battle();
    check_late_battle();
    check_unanswered_search();
    check_quick_play(scratch);
    std::error_code ignored;
    fs::remove_all(scratch, ignored);
    return oa::test::check_exit_status();
}
