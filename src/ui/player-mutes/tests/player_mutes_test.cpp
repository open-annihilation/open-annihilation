// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/test/check.hpp"
#include "oa/ui/player_mutes.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

// .mute and .unmute: what each line changes and answers.
int main() {
    namespace pm = oa::ui::player_mutes;
    using Lines = std::vector<std::string>;
    std::array<std::string, 3> names{};
    names[0] = "Ann";
    names[1] = "Annabel";
    names[2] = "Bo";
    std::array<uint8_t, 3> mutes{};
    OA_CHECK(!pm::run_mute_line("hello", names, mutes));
    OA_CHECK(!pm::run_mute_line(".muted Bo", names, mutes));
    OA_CHECK(pm::run_mute_line(".mute", names, mutes) == Lines{"[mute] nobody is muted"});
    OA_CHECK(
        pm::run_mute_line(".mute bo", names, mutes) == Lines{"[mute] Bo: chat pings drawings"}
    );
    OA_CHECK(mutes[2] == pm::mute_all);
    // A whole name wins over a longer one it starts.
    OA_CHECK(pm::run_mute_line(".mute chat ann", names, mutes) == Lines{"[mute] Ann: chat"});
    OA_CHECK(
        pm::run_mute_line(".mute draw annab", names, mutes) == Lines{"[mute] Annabel: drawings"}
    );
    OA_CHECK(
        pm::run_mute_line(".mute an", names, mutes) ==
        Lines{"[mute] that name matches more than one player"}
    );
    OA_CHECK(
        pm::run_mute_line(".mute Zed", names, mutes) == Lines{"[mute] no player called 'Zed'"}
    );
    OA_CHECK(pm::run_mute_line(".mute", names, mutes)->size() == 3);
    OA_CHECK(pm::run_mute_line(".unmute Bo", names, mutes) == Lines{"[mute] Bo: nothing muted"});
    OA_CHECK(mutes[2] == 0 && mutes[0] == pm::mute_chat);
    OA_CHECK(pm::run_mute_line(".unmute all", names, mutes) == Lines{"[mute] all mutes cleared"});
    OA_CHECK((mutes == std::array<uint8_t, 3>{}));
    OA_CHECK(pm::run_mute_line(".mute ping", names, mutes)->front().starts_with("[mute] usage"));
    std::puts("ui-player-mutes-test: ok");
    return oa::test::check_exit_status();
}
