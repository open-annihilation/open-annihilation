// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The table of game starts: a game is found by any of its words and by no
// other, the ids are listed for a message, and the first command word a
// start does not honour is the one it refuses.
#include "oa/app/shell/game_starts.hpp"

#include "oa/test/check.hpp"
#include "oa/test/quiet_game_services.hpp"

#include <array>
#include <string>
#include <string_view>

namespace {

int start_other(const oa::app::GameStartFacts&, oa::ui::game_switch::GameServices&) {
    return 7;
}

constexpr std::array<std::string_view, 1> kFirstWords{"first"};
constexpr std::array<std::string_view, 2> kOtherWords{"other", "second"};
constexpr std::array<std::string_view, 1> kThirdWords{"third"};

} // namespace

int main() {
    using oa::app::GameStart;
    const std::array<GameStart, 3> starts{{
        {"first", kFirstWords, nullptr},
        {"other", kOtherWords, start_other},
        {"third", kThirdWords, nullptr},
    }};

    OA_CHECK(oa::app::find_game_start(starts, "first") == &starts[0]);
    OA_CHECK(oa::app::find_game_start(starts, "other") == &starts[1]);
    OA_CHECK(oa::app::find_game_start(starts, "second") == &starts[1]);
    OA_CHECK(oa::app::find_game_start(starts, "third") == &starts[2]);
    OA_CHECK(oa::app::find_game_start(starts, "Other") == nullptr);
    OA_CHECK(oa::app::find_game_start(starts, "") == nullptr);
    OA_CHECK(oa::app::find_game_start(starts, "fourth") == nullptr);
    OA_CHECK(oa::app::find_game_start({}, "first") == nullptr);
    oa::test::QuietGameServices services;
    OA_CHECK(starts[1].start(oa::app::GameStartFacts{}, services) == 7);

    OA_CHECK(oa::app::game_start_ids(starts) == "first, other or third");
    OA_CHECK(oa::app::game_start_ids(std::span(starts).first(2)) == "first or other");
    OA_CHECK(oa::app::game_start_ids(std::span(starts).first(1)) == "first");
    OA_CHECK(oa::app::game_start_ids({}).empty());

    constexpr std::array<std::string_view, 3> honoured{"--game", "--mute", "--skip-intro"};
    const std::array<std::string, 3> allowed{"--game", "--skip-intro", "--mute"};
    OA_CHECK(oa::app::first_refused_word(allowed, honoured).empty());
    const std::array<std::string, 5> asked{"--game", "--mute", "--seed", "--match-ticks", "--mute"};
    OA_CHECK(oa::app::first_refused_word(asked, honoured) == "--seed");
    OA_CHECK(oa::app::first_refused_word({}, honoured).empty());
    const std::array<std::string, 1> any{"--mute"};
    OA_CHECK(oa::app::first_refused_word(any, {}) == "--mute");

    return oa::test::check_exit_status();
}
