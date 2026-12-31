// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One --order-log line for an order at a target and one for a build.

#include "oa/app/order_log_line.hpp"

#include "oa/test/check.hpp"

namespace {

void an_order_line_names_its_fields() {
    oa::sim::match_runtime::IssuedOrder made{};
    made.tick = 3;
    made.seat = 1;
    made.unit = 4;
    made.type[0] = 'A';
    made.type[1] = 'R';
    made.type[2] = 'M';
    made.type[3] = 'C';
    made.type[4] = 'O';
    made.type[5] = 'M';
    made.order[0] = 'a';
    made.order[1] = 't';
    made.order[2] = 't';
    made.order[3] = 'a';
    made.order[4] = 'c';
    made.order[5] = 'k';
    made.x = -1;
    made.z = 2;
    made.has_target = true;
    made.target = 8;
    made.queued = true;
    OA_CHECK(
        oa::app::order_log_line(made) ==
        "{\"kind\":\"order\",\"tick\":3,\"seat\":1,\"unit\":4,\"type\":\"ARMCOM\",\"order\":"
        "\"attack\",\"x\":-1,\"z\":2,\"target\":8,\"build\":null,\"queued\":true}\n"
    );
    oa::sim::match_runtime::IssuedOrder built{};
    built.tick = 9;
    built.seat = 2;
    built.unit = 5;
    built.type[0] = 'A';
    built.type[1] = 'R';
    built.type[2] = 'M';
    built.type[3] = 'C';
    built.type[4] = 'V';
    built.order[0] = 'b';
    built.order[1] = 'u';
    built.order[2] = 'i';
    built.order[3] = 'l';
    built.order[4] = 'd';
    built.x = 480 * 65536;
    built.z = 480 * 65536;
    built.has_build = true;
    built.build[0] = 'A';
    built.build[1] = 'R';
    built.build[2] = 'M';
    built.build[3] = 'S';
    built.build[4] = 'O';
    built.build[5] = 'L';
    built.build[6] = 'A';
    built.build[7] = 'R';
    OA_CHECK(
        oa::app::order_log_line(built) ==
        "{\"kind\":\"order\",\"tick\":9,\"seat\":2,\"unit\":5,\"type\":\"ARMCV\",\"order\":"
        "\"build\",\"x\":31457280,\"z\":31457280,\"target\":null,\"build\":\"ARMSOLAR\","
        "\"queued\":false}\n"
    );
}

} // namespace

int main() {
    an_order_line_names_its_fields();
    return oa::test::check_exit_status();
}
