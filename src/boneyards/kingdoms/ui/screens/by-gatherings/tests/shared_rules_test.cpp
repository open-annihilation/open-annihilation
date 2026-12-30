// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a game can set on the shared chat, locator and release rules, and what
// they do when it sets nothing.
#include "oa/boneyards/release.hpp"
#include "oa/boneyards/screens/chat.hpp"
#include "oa/boneyards/screens/locator.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <utility>

namespace {

using namespace oa::boneyards;
using namespace oa::boneyards::screens;

/// A chat console whose requests, lines and messages are kept.
struct Chat {
    OfflineServiceState people{};
    BoneyardsService service{};
    ChatSession session{};
    std::unique_ptr<ChatConsole> console{std::make_unique<ChatConsole>()};
    std::string created{};
    std::string box{};

    explicit Chat(const ChatRules* rules = nullptr) {
        static Chat* self;
        self = this;
        service = boneyards_offline_service(&people);
        service.create_room = [](void*,
                                 uint32_t area,
                                 const char* name,
                                 const char* description,
                                 const char* password) {
            self->created = std::to_string(area) + "|" + name + "|" + description + "|" + password;
            return ServiceResult::pending;
        };
        session.self_user_id = 1;
        session.area_id = 7;
        session.room_id = 70;
        ChatUi ui{};
        ui.user = this;
        ui.message_box = [](void* user, const char* text) { static_cast<Chat*>(user)->box = text; };
        chat_console_init(console.get(), &session, &service, ui);
        console->rules = rules;
    }
};

const std::string kName(80, 'n');
const std::string kWord(80, 'p');
const std::string kText(300, 'd');

void check_chat_defaults() {
    Chat chat;
    OA_CHECK(chat_create_room(chat.console.get(), kName.c_str(), kText.c_str(), kWord.c_str()));
    OA_CHECK(
        chat.created == "7|" + std::string(kRoomNameMax, 'n') + "|" +
                            std::string(kRoomDescriptionMax, 'd') + "|" +
                            std::string(kRoomPasswordMax, 'p')
    );
    chat_on_room_created(chat.console.get(), 7, 0, "");
    OA_CHECK(chat.box == "Unable to Create New Frequency");
    OA_CHECK(chat_go_to_room(chat.console.get(), 7, 71, nullptr, kName.c_str()));
    OA_CHECK(std::strlen(chat.session.pending_room_name) == kRoomNameMax);
}

void check_shortest_rule() {
    ChatRules rules;
    rules.name_max = 1;
    Chat chat(&rules);
    OA_CHECK(chat_create_room(chat.console.get(), "Hall", "about", "key"));
    OA_CHECK(chat.created == "7|H|about|key");
}

void check_chat_rules() {
    ChatRules rules;
    rules.create_area = 0x1001;
    rules.name_max = 30;
    rules.password_max = 20;
    rules.description_max = 130;
    rules.create_failed = "No room";
    Chat chat(&rules);
    OA_CHECK(chat_create_room(chat.console.get(), kName.c_str(), kText.c_str(), kWord.c_str()));
    OA_CHECK(
        chat.created ==
        "4097|" + std::string(30, 'n') + "|" + std::string(130, 'd') + "|" + std::string(20, 'p')
    );
    chat_on_room_created(chat.console.get(), 0, 900, "");
    OA_CHECK(chat.box == "No room");
    OA_CHECK(chat_go_to_room(chat.console.get(), 7, 71, nullptr, kName.c_str()));
    OA_CHECK(std::strlen(chat.session.pending_room_name) == 30);
}

/// Fills a row's name, so a game's own rows can be told from the standard ones.
void own_player_rows(Locator* locator, const LocateReport* report) {
    std::snprintf(
        locator_add_row(locator)->name, sizeof(LocatorResult::name), "own %.50s", report->user_name
    );
}

void own_battle_rows(Locator* locator, const GameLocateReport* report) {
    std::snprintf(
        locator_add_row(locator)->name, sizeof(LocatorResult::name), "own %.50s", report->name
    );
}

std::string first_name(const Locator& locator) {
    return locator_result_count(&locator) == 0 ? "" : locator_result(&locator, 0)->name;
}

void check_locator_rows() {
    OA_CHECK(locator_add_row(nullptr) == nullptr);
    const auto locator = std::make_unique<Locator>();
    locator_init(locator.get(), nullptr);
    for (int32_t i = 0; i < kLocatorResultCapacity; ++i) {
        const auto* added = locator_add_row(locator.get());
        OA_CHECK(added != nullptr && added == locator_result(locator.get(), i));
    }
    OA_CHECK(locator_add_row(locator.get()) == nullptr);
    OA_CHECK(locator_result_count(locator.get()) == kLocatorResultCapacity);

    LocateReport player{};
    player.status = static_cast<int32_t>(LocateStatus::chatting);
    std::snprintf(player.user_name, sizeof player.user_name, "vera");
    GameLocateReport battle{};
    std::snprintf(battle.game_id, sizeof battle.game_id, "a1");
    std::snprintf(battle.name, sizeof battle.name, "Siege");
    battle.last = true;
    for (const bool own : {false, true}) {
        locator_init(locator.get(), nullptr);
        locator->player_rows = own ? own_player_rows : nullptr;
        locator->battle_rows = own ? own_battle_rows : nullptr;
        locator->kind = locator_kind::player;
        locator_on_located(locator.get(), &player);
        OA_CHECK(locator_result_count(locator.get()) == 1);
        OA_CHECK(first_name(*locator) == (own ? "own vera" : "vera"));

        // The standard list chooses its first battle; a game's own rows are only text.
        locator_init(locator.get(), nullptr);
        locator->player_rows = own ? own_player_rows : nullptr;
        locator->battle_rows = own ? own_battle_rows : nullptr;
        locator->kind = locator_kind::battle;
        locator->listening_battles = true;
        // Each answer is told of when it comes.
        int told = 0;
        locator->user = &told;
        locator->changed = [](void* user) { ++*static_cast<int*>(user); };
        battle.last = false;
        locator_on_game_located(locator.get(), &battle);
        OA_CHECK(told == 1);
        battle.last = true;
        locator_on_game_located(locator.get(), &battle);
        OA_CHECK(first_name(*locator) == (own ? "own Siege" : "Siege"));
        OA_CHECK(locator_selected(locator.get()) == (own ? -1 : 0));
        OA_CHECK(!locator_listening_battles(locator.get()));
    }
    // An answer without a battle adds no standard row.
    locator_init(locator.get(), nullptr);
    locator->kind = locator_kind::battle;
    locator->listening_battles = true;
    battle.game_id[0] = '\0';
    locator_on_game_located(locator.get(), &battle);
    OA_CHECK(locator_result_count(locator.get()) == 0);

    // A game's battle rows leave a frequency search as it was.
    locator_init(locator.get(), nullptr);
    locator->battle_rows = own_battle_rows;
    locator->kind = locator_kind::frequency;
    locator->listening_rooms = true;
    locator->asked_area = 7;
    std::snprintf(locator->query, sizeof locator->query, "hall");
    locator_on_room(locator.get(), 0, 7, 71, "Hall", false, 2, 1, true);
    OA_CHECK(first_name(*locator) == "Hall");
    OA_CHECK(locator_selected(locator.get()) == 0);
}

void check_release() {
    const bool released = release_flag(ReleaseFeature::kingdoms_quickplay) != 0;
    OA_CHECK(released == (OA_BONEYARDS_QUICKPLAY_RELEASED != 0));
    OA_CHECK(gated_feature_shown(ReleaseFeature::kingdoms_quickplay, 0) == released);
    OA_CHECK(gated_feature_shown(ReleaseFeature::kingdoms_quickplay, 1));
}

} // namespace

int main() {
    check_chat_defaults();
    check_chat_rules();
    check_shortest_rule();
    check_locator_rows();
    check_release();
    return oa::test::check_exit_status();
}
