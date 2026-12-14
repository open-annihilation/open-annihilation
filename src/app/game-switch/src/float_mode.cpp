// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/game_switch.hpp"

#include "oa/base/float_precision.hpp"

namespace oa::app {
namespace {

namespace precision = oa::base::float_precision;
thread_local FloatMode current_mode = FloatMode::double_result;

#if (defined(__i386__) || defined(__x86_64__)) && (defined(__GNUC__) || defined(__clang__))
constexpr uint32_t precision_field = 0x0300U;
constexpr uint32_t extended_width = 0x0300U;
#endif

/// Checks the hardware setting as well as the mode recorded for this thread.
bool width_is_active(FloatMode mode) noexcept {
#if (defined(__i386__) || defined(__x86_64__)) && (defined(__GNUC__) || defined(__clang__))
    if (mode == FloatMode::extended_result)
        return (precision::save_float_control().older_unit & precision_field) == extended_width;
#else
    // Each operation already rounds to its own width.
    (void)mode;
#endif
    return precision::rounds_to_double();
}

} // namespace

bool settle_float_mode(FloatMode mode) noexcept {
    if (mode != FloatMode::double_result && mode != FloatMode::extended_result)
        return false;
    precision::select_extended_precision(mode == FloatMode::extended_result);
    if (!width_is_active(mode))
        return false;
    current_mode = mode;
    return true;
}

bool float_mode_is_active(GameId game) noexcept {
    return current_mode == float_mode_of(game) && width_is_active(current_mode);
}

GameId active_game() noexcept {
    return current_mode == FloatMode::double_result ? GameId::totala : GameId::kingdoms;
}

} // namespace oa::app
