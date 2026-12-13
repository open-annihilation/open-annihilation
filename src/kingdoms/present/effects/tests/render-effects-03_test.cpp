// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Texture emitters: building one by name, copying a spray or a line of lightning, and the effect
// picture's colours. The registered names are the ones with no body yet.

#include "oa/kingdoms/present/effects.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdio>
#include <iterator>
#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
    "ParticleTextureSprayEmitter::construct",
    "ParticleTextureLineLightningEmitter::construct",
    "render_make_texture_emitter",
};

void check_listed_names() {
    const auto listed = oa::kingdoms::present::effects::not_implemented_render_effects_03();
    std::printf("not implemented %zu\n", listed.size());
    OA_CHECK(listed.size() == 3);
    OA_CHECK(listed.size() == std::size(k_expected));
    for (std::size_t i = 0; i < listed.size() && i < std::size(k_expected); ++i) {
        std::fwrite(listed[i].data(), 1, listed[i].size(), stdout);
        std::fputc('\n', stdout);
        OA_CHECK(listed[i] == k_expected[i]);
    }
}

} // namespace

int main() {
    check_listed_names();
    return oa::test::check_exit_status();
}
