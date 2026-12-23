// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_keys.hpp"
#include "oa/test/check.hpp"

namespace {
// clang-format off
// Reference cases, generated: set xxxrgzgkwz, 71 cases. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HeldKeyRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HeldKeyCase {
    int32_t key{};
    uint32_t query{};
    int32_t result{};
    bool query_written{};
    uint32_t query_after{};
    /// Index into held_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr HeldKeyCase held_key_cases[] = {
    {32, 13831696u, 0, false, 0, 0, 1},
    {32, 13831696u, 0, false, 0, 1, 1},
    {32, 13831696u, 1, false, 0, 2, 1},
    {32, 13831696u, 1, false, 0, 3, 1},
    {32, 13831696u, 1, false, 0, 4, 1},
    {32, 13831696u, 1, false, 0, 5, 1},
    {32, 13831696u, 0, false, 0, 6, 1},
    {32, 13831696u, 1, false, 0, 7, 1},
    {403, 13831696u, 0, false, 0, 8, 1},
    {403, 13831696u, 0, false, 0, 9, 1},
    {403, 13831696u, 1, false, 0, 10, 1},
    {403, 13831696u, 1, false, 0, 11, 1},
    {403, 13831696u, 1, false, 0, 12, 1},
    {403, 13831696u, 1, false, 0, 13, 1},
    {403, 13831696u, 0, false, 0, 14, 1},
    {403, 13831696u, 1, false, 0, 15, 1},
    {404, 13831696u, 0, false, 0, 16, 1},
    {404, 13831696u, 0, false, 0, 17, 1},
    {404, 13831696u, 1, false, 0, 18, 1},
    {404, 13831696u, 1, false, 0, 19, 1},
    {404, 13831696u, 1, false, 0, 20, 1},
    {404, 13831696u, 1, false, 0, 21, 1},
    {404, 13831696u, 0, false, 0, 22, 1},
    {404, 13831696u, 1, false, 0, 23, 1},
    {405, 13831696u, 0, false, 0, 24, 1},
    {405, 13831696u, 0, false, 0, 25, 1},
    {405, 13831696u, 1, false, 0, 26, 1},
    {405, 13831696u, 1, false, 0, 27, 1},
    {405, 13831696u, 1, false, 0, 28, 1},
    {405, 13831696u, 1, false, 0, 29, 1},
    {405, 13831696u, 0, false, 0, 30, 1},
    {405, 13831696u, 1, false, 0, 31, 1},
    {406, 13831696u, 0, false, 0, 32, 1},
    {406, 13831696u, 0, false, 0, 33, 1},
    {406, 13831696u, 1, false, 0, 34, 1},
    {406, 13831696u, 1, false, 0, 35, 1},
    {406, 13831696u, 1, false, 0, 36, 1},
    {406, 13831696u, 1, false, 0, 37, 1},
    {406, 13831696u, 0, false, 0, 38, 1},
    {406, 13831696u, 1, false, 0, 39, 1},
    {408, 13831696u, 0, false, 0, 40, 1},
    {408, 13831696u, 0, false, 0, 41, 1},
    {408, 13831696u, 1, false, 0, 42, 1},
    {408, 13831696u, 1, false, 0, 43, 1},
    {408, 13831696u, 1, false, 0, 44, 1},
    {408, 13831696u, 1, false, 0, 45, 1},
    {408, 13831696u, 0, false, 0, 46, 1},
    {408, 13831696u, 1, false, 0, 47, 1},
    {409, 13831696u, 0, false, 0, 48, 1},
    {409, 13831696u, 0, false, 0, 49, 1},
    {409, 13831696u, 1, false, 0, 50, 1},
    {409, 13831696u, 1, false, 0, 51, 1},
    {409, 13831696u, 1, false, 0, 52, 1},
    {409, 13831696u, 1, false, 0, 53, 1},
    {409, 13831696u, 0, false, 0, 54, 1},
    {409, 13831696u, 1, false, 0, 55, 1},
    {(-2147483647 - 1), 13831696u, 0, false, 0, 56, 0},
    {-1, 13831696u, 0, false, 0, 56, 0},
    {0, 13831696u, 0, false, 0, 56, 0},
    {16, 13831696u, 0, false, 0, 56, 0},
    {17, 13831696u, 0, false, 0, 56, 0},
    {31, 13831696u, 0, false, 0, 56, 0},
    {33, 13831696u, 0, false, 0, 56, 0},
    {37, 13831696u, 0, false, 0, 56, 0},
    {38, 13831696u, 0, false, 0, 56, 0},
    {39, 13831696u, 0, false, 0, 56, 0},
    {40, 13831696u, 0, false, 0, 56, 0},
    {402, 13831696u, 0, false, 0, 56, 0},
    {407, 13831696u, 0, false, 0, 56, 0},
    {410, 13831696u, 0, false, 0, 56, 0},
    {2147483647, 13831696u, 0, false, 0, 56, 0},
};
enum HeldKeyCalled : uint8_t { held_key_calls_state };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HeldKeyCall {
    HeldKeyCalled called{};
    uint8_t argument_count{};
    HeldKeyRef arguments[1]{};
    HeldKeyRef result{};
};
inline constexpr HeldKeyCall held_key_calls[] = {
    {held_key_calls_state, 1, {{-1, 32}}, {-1, 0}},
    {held_key_calls_state, 1, {{-1, 32}}, {-1, 1}},
    {held_key_calls_state, 1, {{-1, 32}}, {-1, 2}},
    {held_key_calls_state, 1, {{-1, 32}}, {-1, 256}},
    {held_key_calls_state, 1, {{-1, 32}}, {-1, 32768}},
    {held_key_calls_state, 1, {{-1, 32}}, {-1, 32769}},
    {held_key_calls_state, 1, {{-1, 32}}, {-1, 4294901760}},
    {held_key_calls_state, 1, {{-1, 32}}, {-1, 4294967294}},
    {held_key_calls_state, 1, {{-1, 37}}, {-1, 0}},
    {held_key_calls_state, 1, {{-1, 37}}, {-1, 1}},
    {held_key_calls_state, 1, {{-1, 37}}, {-1, 2}},
    {held_key_calls_state, 1, {{-1, 37}}, {-1, 256}},
    {held_key_calls_state, 1, {{-1, 37}}, {-1, 32768}},
    {held_key_calls_state, 1, {{-1, 37}}, {-1, 32769}},
    {held_key_calls_state, 1, {{-1, 37}}, {-1, 4294901760}},
    {held_key_calls_state, 1, {{-1, 37}}, {-1, 4294967294}},
    {held_key_calls_state, 1, {{-1, 38}}, {-1, 0}},
    {held_key_calls_state, 1, {{-1, 38}}, {-1, 1}},
    {held_key_calls_state, 1, {{-1, 38}}, {-1, 2}},
    {held_key_calls_state, 1, {{-1, 38}}, {-1, 256}},
    {held_key_calls_state, 1, {{-1, 38}}, {-1, 32768}},
    {held_key_calls_state, 1, {{-1, 38}}, {-1, 32769}},
    {held_key_calls_state, 1, {{-1, 38}}, {-1, 4294901760}},
    {held_key_calls_state, 1, {{-1, 38}}, {-1, 4294967294}},
    {held_key_calls_state, 1, {{-1, 39}}, {-1, 0}},
    {held_key_calls_state, 1, {{-1, 39}}, {-1, 1}},
    {held_key_calls_state, 1, {{-1, 39}}, {-1, 2}},
    {held_key_calls_state, 1, {{-1, 39}}, {-1, 256}},
    {held_key_calls_state, 1, {{-1, 39}}, {-1, 32768}},
    {held_key_calls_state, 1, {{-1, 39}}, {-1, 32769}},
    {held_key_calls_state, 1, {{-1, 39}}, {-1, 4294901760}},
    {held_key_calls_state, 1, {{-1, 39}}, {-1, 4294967294}},
    {held_key_calls_state, 1, {{-1, 40}}, {-1, 0}},
    {held_key_calls_state, 1, {{-1, 40}}, {-1, 1}},
    {held_key_calls_state, 1, {{-1, 40}}, {-1, 2}},
    {held_key_calls_state, 1, {{-1, 40}}, {-1, 256}},
    {held_key_calls_state, 1, {{-1, 40}}, {-1, 32768}},
    {held_key_calls_state, 1, {{-1, 40}}, {-1, 32769}},
    {held_key_calls_state, 1, {{-1, 40}}, {-1, 4294901760}},
    {held_key_calls_state, 1, {{-1, 40}}, {-1, 4294967294}},
    {held_key_calls_state, 1, {{-1, 16}}, {-1, 0}},
    {held_key_calls_state, 1, {{-1, 16}}, {-1, 1}},
    {held_key_calls_state, 1, {{-1, 16}}, {-1, 2}},
    {held_key_calls_state, 1, {{-1, 16}}, {-1, 256}},
    {held_key_calls_state, 1, {{-1, 16}}, {-1, 32768}},
    {held_key_calls_state, 1, {{-1, 16}}, {-1, 32769}},
    {held_key_calls_state, 1, {{-1, 16}}, {-1, 4294901760}},
    {held_key_calls_state, 1, {{-1, 16}}, {-1, 4294967294}},
    {held_key_calls_state, 1, {{-1, 17}}, {-1, 0}},
    {held_key_calls_state, 1, {{-1, 17}}, {-1, 1}},
    {held_key_calls_state, 1, {{-1, 17}}, {-1, 2}},
    {held_key_calls_state, 1, {{-1, 17}}, {-1, 256}},
    {held_key_calls_state, 1, {{-1, 17}}, {-1, 32768}},
    {held_key_calls_state, 1, {{-1, 17}}, {-1, 32769}},
    {held_key_calls_state, 1, {{-1, 17}}, {-1, 4294901760}},
    {held_key_calls_state, 1, {{-1, 17}}, {-1, 4294967294}},
};
// End of reference cases xxxrgzgkwz.
// clang-format on

struct Reading {
    uint16_t word{};
    int32_t key{};
    unsigned calls{};
};

uint16_t read(void* context, oa::ui::key_bindings::VirtualKey key) {
    auto& state = *static_cast<Reading*>(context);
    state.key = static_cast<int32_t>(key);
    ++state.calls;
    return state.word;
}

/// Check that either Alt key can hold a chord across the other key's release.
void alt_chords() {
    oa::kingdoms::app::BattleKeyboard keys;
    constexpr int32_t left_alt = 0x400000e2, right_alt = 0x400000e6;
    OA_CHECK(!keys.alt_down());
    keys.update(left_alt, true);
    OA_CHECK(keys.alt_down());
    OA_CHECK(!keys.held(408) && !keys.held(409));
    keys.update(right_alt, true);
    keys.update(left_alt, false);
    OA_CHECK(keys.alt_down());
    keys.update(right_alt, false);
    OA_CHECK(!keys.alt_down());

    keys.update(0x400000e0, true);
    keys.update(0x400000e5, true);
    OA_CHECK(!keys.alt_down());
    keys.update(right_alt, true);
    OA_CHECK(keys.alt_down() && keys.held(408) && keys.held(409));
    keys.update(right_alt, false);
    OA_CHECK(!keys.alt_down() && keys.held(408) && keys.held(409));
}
} // namespace

int main() {
    using namespace oa::kingdoms::app;
    for (const auto& c : held_key_cases) {
        Reading state{};
        if (c.call_count) {
            const auto& call = held_key_calls[c.first_call];
            OA_CHECK(call.called == held_key_calls_state && call.argument_count == 1);
            state.word = static_cast<uint16_t>(call.result.offset);
        }
        OA_CHECK(static_cast<int32_t>(held_key(c.key, read, &state)) == c.result);
        OA_CHECK(state.calls == c.call_count);
        if (c.call_count)
            OA_CHECK(state.key == held_key_calls[c.first_call].arguments[0].offset);
    }
    BattleKeyboard keys;
    constexpr int32_t codes[] = {403, 404, 405, 406, 32, 408, 409};
    constexpr int32_t keyboard[] = {
        0x40000050, 0x40000052, 0x4000004f, 0x40000051, 32, 0x400000e1, 0x400000e0
    };
    for (std::size_t i = 0; i < std::size(codes); ++i) {
        keys.update(keyboard[i], true);
        for (std::size_t j = 0; j < std::size(codes); ++j)
            OA_CHECK(keys.held(codes[j]) == (j == i));
        keys.update(keyboard[i], false);
        OA_CHECK(!keys.held(codes[i]));
    }
    keys.update(0x400000e5, true);
    keys.update(0x400000e1, true);
    keys.update(0x400000e4, true);
    keys.update(0x400000e1, false);
    OA_CHECK(keys.held(408) && keys.held(409));
    keys.update(0x400000e5, false);
    OA_CHECK(!keys.held(408) && keys.held(409));
    keys.update(0x400000e4, false);
    OA_CHECK(!keys.held(409));
    alt_chords();
    return oa::test::check_exit_status();
}
