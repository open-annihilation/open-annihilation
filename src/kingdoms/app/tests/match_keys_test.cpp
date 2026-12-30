// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_keys.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

namespace {
// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/app/tests/cases/match_keys_test.txt"};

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

enum HeldKeyCalled : uint8_t { held_key_calls_state };

inline const auto& held_key_cases = reference_file.cases<HeldKeyCase, 71>("held_key");
inline const auto& held_key_calls = reference_file.calls<HeldKeyCalled, 1, 56>("held_key");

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
