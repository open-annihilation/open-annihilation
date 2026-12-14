// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// First-start choices and each game's result precision.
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

void test_float_mode() {
    OA_CHECK(oa::app::float_mode_of(GameId::totala) == oa::app::FloatMode::double_result);
    OA_CHECK(oa::app::float_mode_of(GameId::kingdoms) == oa::app::FloatMode::extended_result);
#if (defined(__i386__) || defined(__x86_64__)) && (defined(__GNUC__) || defined(__clang__))
    namespace fp = oa::base::float_precision;
    const auto startup = fp::save_float_control();
    auto narrower = startup;
    narrower.older_unit = (startup.older_unit & ~0x300U) | 0x200U;
    auto& guard = fp::program_float_control();
    const auto previous = guard;
    guard.saved = narrower;
    fp::restore_float_control(narrower);
#endif
    oa::app::apply_float_mode(GameId::kingdoms);
#if (defined(__i386__) || defined(__x86_64__)) && (defined(__GNUC__) || defined(__clang__))
    OA_CHECK((fp::save_float_control().older_unit & 0x300U) == 0x300U);
    fp::restore_float_control(narrower);
    OA_CHECK(!oa::app::float_mode_is_active(GameId::kingdoms));
    OA_CHECK(fp::restore_program_float_control());
    OA_CHECK((fp::save_float_control().older_unit & 0x300U) == 0x300U);
#endif
    OA_CHECK(oa::app::active_game() == GameId::kingdoms);
    OA_CHECK(oa::app::float_mode_is_active(GameId::kingdoms));
    OA_CHECK(!oa::app::float_mode_is_active(GameId::totala));
    oa::app::apply_float_mode(GameId::totala);
    OA_CHECK(oa::app::active_game() == GameId::totala);
#if (defined(__i386__) || defined(__x86_64__)) && (defined(__GNUC__) || defined(__clang__))
    OA_CHECK(fp::float_control_matches(narrower));
    OA_CHECK(!fp::restore_program_float_control());
    guard = previous;
    fp::restore_float_control(startup);
#endif
    OA_CHECK(oa::app::float_mode_is_active(GameId::totala));
}

void test_precision_selection() {
    using oa::app::FloatMode;
    using oa::app::settle_float_mode;
    OA_CHECK(settle_float_mode(FloatMode::extended_result));
    OA_CHECK(oa::app::float_mode_is_active(GameId::kingdoms));
    OA_CHECK(!settle_float_mode(static_cast<FloatMode>(2)));
    OA_CHECK(oa::app::float_mode_is_active(GameId::kingdoms));
    OA_CHECK(settle_float_mode(FloatMode::double_result));
    OA_CHECK(oa::app::float_mode_is_active(GameId::totala));
    OA_CHECK(!oa::app::float_mode_is_active(GameId::kingdoms));
}

} // namespace

int main() {
    test_choice();
    test_precision_selection();
    test_float_mode();
    return oa::test::check_exit_status();
}
