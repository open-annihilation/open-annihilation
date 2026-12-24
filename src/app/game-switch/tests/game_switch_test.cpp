// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// First-start choices, and the one precision both games play at.
#include "oa/app/game_switch.hpp"
#include "oa/base/float_precision.hpp"
#include "oa/test/check.hpp"

#include <optional>

namespace {

using oa::app::GameId;
using oa::app::StartChoice;

void test_choice() {
    OA_CHECK(
        oa::app::choose_start("kingdoms", GameId::totala, true, true) == StartChoice::kingdoms
    );
    OA_CHECK(oa::app::choose_start("totala", GameId::kingdoms, true, true) == StartChoice::totala);
    OA_CHECK(oa::app::choose_start({}, GameId::kingdoms, true, false) == StartChoice::kingdoms);
    OA_CHECK(oa::app::choose_start({}, GameId::totala, true, true) == StartChoice::totala);
    OA_CHECK(oa::app::choose_start({}, std::nullopt, true, true) == StartChoice::ask);
    OA_CHECK(oa::app::choose_start({}, std::nullopt, true, false) == StartChoice::totala);
    OA_CHECK(oa::app::choose_start({}, std::nullopt, false, true) == StartChoice::totala);
    OA_CHECK(oa::app::choose_start("other", std::nullopt, true, true) == StartChoice::ask);
}

/// Adds half of a double's last step to 1 twice.
///
/// @return 1 where each sum is rounded to a double, and more where a wider
/// result is carried from the first sum to the second
double sum_of_two_half_steps() {
    volatile double one = 1.0;
    volatile double half_step = 0x1p-53;
    return one + half_step + half_step;
}

void test_active_game() {
    for (const GameId game : {GameId::kingdoms, GameId::totala}) {
        const GameId other = game == GameId::totala ? GameId::kingdoms : GameId::totala;
        oa::app::apply_float_mode(game);
        OA_CHECK(oa::app::active_game() == game);
        OA_CHECK(oa::app::float_mode_is_active(game));
        OA_CHECK(!oa::app::float_mode_is_active(other));
    }
}

/// A battle must end the same on every build, so neither game may carry a
/// double's result at a wider precision, whichever game was played before.
void test_same_precision() {
    for (const GameId game : {GameId::kingdoms, GameId::totala, GameId::kingdoms}) {
        oa::app::apply_float_mode(game);
        OA_CHECK(oa::base::float_precision::rounds_to_double());
        OA_CHECK(sum_of_two_half_steps() == 1.0);
    }
}

/// On x86 the older unit's precision is a setting. Neither game asks for more
/// than a double's, and neither takes the guard's settings for a change.
void test_older_unit() {
#if (defined(__i386__) || defined(__x86_64__)) && (defined(__GNUC__) || defined(__clang__))
    namespace fp = oa::base::float_precision;
    constexpr uint32_t precision_field = 0x0300U;
    constexpr uint32_t double_width = 0x0200U;
    const auto startup = fp::save_float_control();
    auto narrow = startup;
    narrow.older_unit = (startup.older_unit & ~precision_field) | double_width;
    auto& guard = fp::program_float_control();
    const auto previous = guard;
    guard.saved = narrow;
    for (const GameId game : {GameId::kingdoms, GameId::totala}) {
        fp::restore_float_control(narrow);
        oa::app::apply_float_mode(game);
        OA_CHECK((fp::save_float_control().older_unit & precision_field) == double_width);
        OA_CHECK(!fp::restore_program_float_control());
        auto wide = narrow;
        wide.older_unit |= precision_field;
        fp::restore_float_control(wide);
        OA_CHECK(fp::restore_program_float_control());
        OA_CHECK(fp::float_control_matches(narrow));
        OA_CHECK(oa::app::float_mode_is_active(game));
    }
    guard = previous;
    fp::restore_float_control(startup);
#endif
}

} // namespace

int main() {
    test_choice();
    test_active_game();
    test_same_precision();
    test_older_unit();
    return oa::test::check_exit_status();
}
