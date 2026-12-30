// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/base/game_math/wrap.hpp"
#include "oa/test/check.hpp"

#include <type_traits>

int main() {
    using namespace oa::base::game_math;
    static_assert(std::is_same_v<decltype(high_word(0)), int16_t>);
    static_assert(std::is_same_v<decltype(signed_high_word(0)), int32_t>);
    static_assert(std::is_same_v<decltype(square_high(0)), uint32_t>);
    static_assert(std::is_same_v<decltype(squared_high(0)), int32_t>);

    OA_CHECK(wrap_add(INT32_MAX, 1) == INT32_MIN);
    OA_CHECK(wrap_add(INT32_MIN, INT32_MIN) == 0);
    OA_CHECK(wrap_sub(INT32_MIN, 1) == INT32_MAX);
    OA_CHECK(wrap_sub(INT32_MAX, -1) == INT32_MIN);
    OA_CHECK(wrap_mul(INT32_MAX, 2) == -2);
    OA_CHECK(wrap_mul(INT32_MIN, -1) == INT32_MIN);
    OA_CHECK(wrap_neg(INT32_MIN) == INT32_MIN);
    OA_CHECK(wrap_abs(INT32_MIN) == INT32_MIN);
    OA_CHECK(wrap_abs(-INT32_MAX) == INT32_MAX);
    OA_CHECK(wrap_abs(INT32_MAX) == INT32_MAX);
    OA_CHECK(mul_high32(-1, 1) == -1);
    OA_CHECK(mul_high32(INT32_MIN, INT32_MAX) == -1073741824);
    OA_CHECK(square_high(INT32_MIN) == 0x40000000u);
    OA_CHECK(squared_high(INT32_MAX) == 0x3fffffff);
    OA_CHECK(high_word(0x8000ffffu) == -32768);
    OA_CHECK(high_word(0x7fffffffu) == 32767);
    OA_CHECK(signed_high_word(-1) == -1);
    OA_CHECK(unsigned_high_word(-1) == 65535);
    OA_CHECK(signed_high_word(INT32_MIN) == -32768);
    return oa::test::check_exit_status();
}
