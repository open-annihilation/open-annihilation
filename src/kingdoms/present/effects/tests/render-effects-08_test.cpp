// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The effect queue and the emitter pool. This unit registers no name: they are the engine's
// particle code, which this library does not link. The registered names are the ones with no body
// yet.

#include "oa/kingdoms/present/effects.hpp"

#include "oa/test/check.hpp"

#include <cstdio>

namespace {

void check_listed_names() {
    const auto listed = oa::kingdoms::present::effects::not_implemented_render_effects_08();
    std::printf("not implemented %zu\n", listed.size());
    OA_CHECK(listed.empty());
}

} // namespace

int main() {
    check_listed_names();
    return oa::test::check_exit_status();
}
