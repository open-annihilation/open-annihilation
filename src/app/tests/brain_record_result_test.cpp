// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A --brain-record result line for a seat that won, one that lost, and one
// that drew when time ran out with more than one team still in play.

#include "oa/app/brain_lab.hpp"

#include "oa/test/check.hpp"

namespace {

void result_lines_name_a_win_a_loss_and_a_draw() {
    const oa::app::BrainRecordSeat won{1, 0, true, 12, "won", "last-standing"};
    const oa::app::BrainRecordSeat lost{2, 1, false, 0, "lost", "last-standing"};
    const oa::app::BrainRecordSeat drew{3, 0, false, 4, "draw", "time"};
    OA_CHECK(
        oa::app::brain_record_result_line(won, 900) ==
        "{\"kind\":\"result\",\"seat\":1,\"winner\":true,\"tick\":900,\"units\":12,"
        "\"team\":0,\"outcome\":\"won\",\"reason\":\"last-standing\"}\n"
    );
    OA_CHECK(
        oa::app::brain_record_result_line(lost, 900) ==
        "{\"kind\":\"result\",\"seat\":2,\"winner\":false,\"tick\":900,\"units\":0,"
        "\"team\":1,\"outcome\":\"lost\",\"reason\":\"last-standing\"}\n"
    );
    OA_CHECK(
        oa::app::brain_record_result_line(drew, 1800) ==
        "{\"kind\":\"result\",\"seat\":3,\"winner\":false,\"tick\":1800,\"units\":4,"
        "\"team\":0,\"outcome\":\"draw\",\"reason\":\"time\"}\n"
    );
    OA_CHECK(oa::app::brain_record_outcome(true, 12, "last-standing") == "won");
    OA_CHECK(oa::app::brain_record_outcome(false, 0, "last-standing") == "lost");
    OA_CHECK(oa::app::brain_record_outcome(false, 4, "time") == "draw");
    OA_CHECK(oa::app::brain_record_outcome(false, 0, "time") == "lost");
    OA_CHECK(oa::app::brain_record_outcome(false, 0, "draw") == "draw");
    OA_CHECK(oa::app::brain_record_outcome(false, 3, "first-defeat") == "draw");
    OA_CHECK(oa::app::brain_record_outcome(false, 0, "first-defeat") == "lost");
}

} // namespace

// brain_lab_test.cpp owns main and calls this.
void brain_record_result_lines_are_checked();

void brain_record_result_lines_are_checked() {
    result_lines_name_a_win_a_loss_and_a_draw();
}
