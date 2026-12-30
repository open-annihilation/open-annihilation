// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A score report carries the caller's record, not either game's layout.
#include "oa/boneyards/score_send.hpp"

#include "oa/boneyards/rover_calls.hpp"
#include "oa/boneyards/rover_replay.hpp"
#include "oa/test/check.hpp"

#include <cstdio>
#include <fstream>
#include <string>

namespace {

struct ToyScore {
    uint32_t dpid{};
    int32_t kills{};
    int32_t losses{};
    int32_t mana{};

    static constexpr int32_t field_count = 3;

    static const char* field_key(int32_t index) noexcept {
        static const char* keys[] = {"kills", "losses", "mana"};
        return keys[index];
    }

    [[nodiscard]] int32_t field_value(int32_t index) const noexcept {
        switch (index) {
        case 0:
            return kills;
        case 1:
            return losses;
        default:
            return mana;
        }
    }
};

} // namespace

int main() {
    const char* path = "score-send-replay.txt";
    {
        std::ofstream file(path);
        file << "delay 0\n";
    }
    char error[0x200]{};
    OA_CHECK(oa::boneyards::rover_replay_install(path, error, sizeof error));
    OA_CHECK(oa::boneyards::rover_module_load());
    OA_CHECK(oa::boneyards::rover_call_attach());

    ToyScore record{};
    record.dpid = 0x2a;
    record.kills = 3;
    record.losses = 0;
    record.mana = -4;
    const std::size_t from = oa::boneyards::rover_replay_sent_count();
    OA_CHECK(oa::boneyards::score_send::send_score_report(1, "abc", true, record));
    oa::boneyards::rover_call_pump_events();

    oa::boneyards::ReplaySent sent{};
    OA_CHECK(oa::boneyards::rover_replay_sent(from, &sent));
    OA_CHECK(sent.request == oa::boneyards::ReplayRequest::record);
    OA_CHECK(
        std::string(sent.text) ==
        "{[GameManager<U:area_id=1><S:command=score_report><U:dpid=2a><S:game_id=abc>"
        "<I:kills=3><I:last=1><I:losses=0><I:mana=-4>]}"
    );

    oa::boneyards::rover_call_detach();
    oa::boneyards::rover_module_unload();
    oa::boneyards::rover_replay_uninstall();
    std::remove(path);
    return oa::test::check_exit_status();
}
