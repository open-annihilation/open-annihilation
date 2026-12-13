// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// This unit implements nothing here. Its list of names is empty.

#include "oa/kingdoms/netgame/records_port.hpp"

#include "oa/test/check.hpp"

#include <cstdio>

int main() {
    using oa::kingdoms::netgame::records_port::feature_row_not_implemented;
    std::printf("not implemented %zu\n", feature_row_not_implemented.size());
    OA_CHECK(feature_row_not_implemented.empty());
    return oa::test::check_exit_status();
}
