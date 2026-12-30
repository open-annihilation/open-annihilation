// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The ring of light round a caster, with the installed game's own pictures:
// for every side it turns once a cast and is gone until the next one.

#include "match_setup.hpp"
#include "match_state.hpp"

#include "oa/kingdoms/data/defs_sides.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string_view>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::app;
using match_calls::Setup;

/// Plays every side's ring twice, as two casts by one unit.
void test_the_ring_turns_once_a_cast(oa::AssetStore& store) {
    constexpr std::array<std::string_view, 5> casters{"ARA", "TAR", "VER", "ZON", "CRE"};
    auto state = std::make_unique<MatchState>();
    auto setup = std::make_unique<Setup>(store, *state);
    setup->catalogue.files = &store;
    OA_CHECK(
        match_calls::read_table(
            store, "gamedata/sidedata.tdf", setup->sides, data::defs_sides::load_text
        )
    );
    auto& game = setup->game;
    data::defs_sides::store(&game, &setup->sides);
    game.fx_pcx = setup->effect_colours.open(store, "fx", 3);
    game.colorlogos_pcx = setup->logo_colours.open(store, "colorlogos", 4);
    OA_CHECK(game.fx_pcx != 0 && game.colorlogos_pcx != 0);
    match_calls::bind_model_effects(*setup);
    setup->walk_state.bind(setup->walk);

    size_t seen = 0;
    for (int32_t i = 0; i < game.side_count; ++i) {
        const auto& side = game.sides[i];
        const std::string_view prefix{side.nameprefix};
        if (std::ranges::find(casters, prefix) == casters.end())
            continue;
        ++seen;
        const auto* frames = setup->animations.sequence(side.nimbus);
        OA_CHECK(frames != nullptr);
        if (!frames)
            continue;
        uint32_t whole = 0;
        for (const auto& frame : frames->frames)
            whole += frame.duration;
        OA_CHECK(whole != 0);
        KingdomsFeatureCursor ring{};
        for (int cast = 0; cast < 2; ++cast) {
            match_calls::start_animation(*setup, ring, side.nimbus, 0);
            uint32_t shown = 0;
            while (ring.sequence != 0 && shown <= whole) {
                setup->walk.step_sequence(setup->walk.context, ring);
                ++shown;
            }
            std::cout << prefix << ": " << shown << " of " << whole << " ticks\n";
            OA_CHECK(ring.sequence == 0);
            OA_CHECK(shown == whole);
        }
    }
    OA_CHECK(seen == casters.size());
}

} // namespace

int main() {
    oa::AssetStore store{oa::test::require_kingdoms_game_directory("the ring round a caster")};
    store.discover(oa::kingdoms_discovery_plan());
    test_the_ring_turns_once_a_cast(store);
    return oa::test::check_exit_status();
}
