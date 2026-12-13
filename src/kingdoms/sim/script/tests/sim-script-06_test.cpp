// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The script-file group declares no routine. A Kingdoms file is version 6,
// and the shared reader does that only when asked.

#include "oa/kingdoms/sim/script.hpp"

#include "oa/formats/cob.hpp"
#include "oa/test/check.hpp"

#include <cstdio>

void check_program() {
    using namespace oa::kingdoms::sim::script::program;
    using oa::formats::cob::ParseLimits;
    using oa::formats::cob::Rules;
    using oa::formats::cob::version_kingdoms;
    using oa::formats::cob::version_ta;
    std::printf("version_kingdoms=%u\n", version_kingdoms);
    OA_CHECK(not_implemented_routines().empty());
    OA_CHECK(version_kingdoms == 6);
    OA_CHECK(version_kingdoms != version_ta);
    OA_CHECK(ParseLimits{}.rules == Rules::total_annihilation);
    OA_CHECK(Rules::kingdoms != Rules::total_annihilation);
}
