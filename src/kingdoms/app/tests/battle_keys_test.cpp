// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's keys: with no layout chosen every press runs the row the key
// table numbers it with, and a layout moves its own actions and nothing else.
// With --installed the table is the installed keys.tdf.

#include "match_keys.hpp"
#include "oa/app/shell/battle_camera.hpp"
#include "oa/app/shell/battle_camera_state.hpp"
#include "oa/app/shell/game_surface.hpp"
#include "oa/data/input_actions/actions.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/ui/console/unit_commands.hpp"
#include "oa/kingdoms/ui/screens_options.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/key_bindings/input.hpp"
#include "oa/ui/key_bindings/key_codes.hpp"
#include "oa/ui/key_editor/model.hpp"
#include "oa/ui/key_editor/text.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace app = oa::kingdoms::app;
namespace console = oa::kingdoms::ui::console;
namespace keys = oa::ui::key_bindings;
using keys::Modifier;

// Reference cases, generated: set tvhkpgzpsz, 32 cases. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct QueueKeyDownRef {
    int8_t buffer{};
    int64_t offset{};
};

struct QueueKeyDownCase {
    const char* name{};
    uint32_t key{};
    uint32_t system{};
    uint32_t key_state_slot{};
    uint32_t result{};
    bool key_state_slot_written{};
    uint32_t key_state_slot_after{};
    /// Index into queue_key_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr QueueKeyDownCase queue_key_down_cases[] = {
    {"1", 49u, 0u, 13234960u, 0u, false, 0, 0, 3},
    {"1 shift", 49u, 0u, 13234960u, 0u, false, 0, 3, 3},
    {"1 ctrl", 49u, 0u, 13234960u, 1u, false, 0, 6, 4},
    {"1 shift ctrl", 49u, 0u, 13234960u, 1u, false, 0, 10, 4},
    {"1 alt", 49u, 0u, 13234960u, 1u, false, 0, 14, 4},
    {"1 shift alt", 49u, 0u, 13234960u, 1u, false, 0, 18, 4},
    {"2", 50u, 0u, 13234960u, 0u, false, 0, 22, 3},
    {"2 shift", 50u, 0u, 13234960u, 0u, false, 0, 25, 3},
    {"2 ctrl", 50u, 0u, 13234960u, 1u, false, 0, 28, 4},
    {"2 shift ctrl", 50u, 0u, 13234960u, 1u, false, 0, 32, 4},
    {"2 alt", 50u, 0u, 13234960u, 1u, false, 0, 36, 4},
    {"2 shift alt", 50u, 0u, 13234960u, 1u, false, 0, 40, 4},
    {"3", 51u, 0u, 13234960u, 0u, false, 0, 44, 3},
    {"3 shift", 51u, 0u, 13234960u, 0u, false, 0, 47, 3},
    {"3 ctrl", 51u, 0u, 13234960u, 1u, false, 0, 50, 4},
    {"3 shift ctrl", 51u, 0u, 13234960u, 1u, false, 0, 54, 4},
    {"3 alt", 51u, 0u, 13234960u, 1u, false, 0, 58, 4},
    {"3 shift alt", 51u, 0u, 13234960u, 1u, false, 0, 62, 4},
    {"8", 56u, 0u, 13234960u, 0u, false, 0, 66, 3},
    {"8 shift", 56u, 0u, 13234960u, 0u, false, 0, 69, 3},
    {"8 ctrl", 56u, 0u, 13234960u, 1u, false, 0, 72, 4},
    {"8 shift ctrl", 56u, 0u, 13234960u, 1u, false, 0, 76, 4},
    {"8 alt", 56u, 0u, 13234960u, 1u, false, 0, 80, 4},
    {"8 shift alt", 56u, 0u, 13234960u, 1u, false, 0, 84, 4},
    {"1 ctrl alt", 49u, 0u, 13234960u, 0u, false, 0, 88, 3},
    {"1 shift ctrl alt", 49u, 0u, 13234960u, 0u, false, 0, 91, 3},
    {"2 ctrl alt", 50u, 0u, 13234960u, 0u, false, 0, 94, 3},
    {"2 shift ctrl alt", 50u, 0u, 13234960u, 0u, false, 0, 97, 3},
    {"3 ctrl alt", 51u, 0u, 13234960u, 0u, false, 0, 100, 3},
    {"3 shift ctrl alt", 51u, 0u, 13234960u, 0u, false, 0, 103, 3},
    {"8 ctrl alt", 56u, 0u, 13234960u, 0u, false, 0, 106, 3},
    {"8 shift ctrl alt", 56u, 0u, 13234960u, 0u, false, 0, 109, 3},
};

enum QueueKeyDownCalled : uint8_t {
    queue_key_down_calls_key_state,
    queue_key_down_calls_queue_key
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct QueueKeyDownCall {
    QueueKeyDownCalled called{};
    uint8_t argument_count{};
    QueueKeyDownRef arguments[1]{};
    QueueKeyDownRef result{};
};

inline constexpr QueueKeyDownCall queue_key_down_calls[] = {
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 0}},
    {queue_key_down_calls_queue_key, 1, {{-1, 358}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 4294934528}},
    {queue_key_down_calls_queue_key, 1, {{-1, 368}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 0}},
    {queue_key_down_calls_queue_key, 1, {{-1, 378}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 4294934528}},
    {queue_key_down_calls_queue_key, 1, {{-1, 388}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 0}},
    {queue_key_down_calls_queue_key, 1, {{-1, 359}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 4294934528}},
    {queue_key_down_calls_queue_key, 1, {{-1, 369}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 0}},
    {queue_key_down_calls_queue_key, 1, {{-1, 379}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 4294934528}},
    {queue_key_down_calls_queue_key, 1, {{-1, 389}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 0}},
    {queue_key_down_calls_queue_key, 1, {{-1, 360}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 4294934528}},
    {queue_key_down_calls_queue_key, 1, {{-1, 370}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 0}},
    {queue_key_down_calls_queue_key, 1, {{-1, 380}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 4294934528}},
    {queue_key_down_calls_queue_key, 1, {{-1, 390}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 0}},
    {queue_key_down_calls_queue_key, 1, {{-1, 365}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 4294934528}},
    {queue_key_down_calls_queue_key, 1, {{-1, 375}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 0}},
    {queue_key_down_calls_queue_key, 1, {{-1, 385}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 4294934528}},
    {queue_key_down_calls_queue_key, 1, {{-1, 395}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 0}},
    {queue_key_down_calls_key_state, 1, {{-1, 18}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_key_down_calls_key_state, 1, {{-1, 16}}, {-1, 4294934528}},
};
// End of reference cases tvhkpgzpsz.

// Reference cases, generated: set yvnvwtmhvy, 16 cases. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct QueueCharacterRef {
    int8_t buffer{};
    int64_t offset{};
};

struct QueueCharacterCase {
    const char* name{};
    uint32_t window{};
    uint32_t message{};
    uint32_t character{};
    uint32_t details{};
    uint32_t key_state_slot{};
    uint32_t result{};
    bool key_state_slot_written{};
    uint32_t key_state_slot_after{};
    /// Index into queue_character_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr QueueCharacterCase queue_character_cases[] = {
    {"1", 1u, 258u, 49u, 1u, 13234960u, 0u, false, 0, 0, 3},
    {"2", 1u, 258u, 50u, 1u, 13234960u, 0u, false, 0, 3, 3},
    {"3", 1u, 258u, 51u, 1u, 13234960u, 0u, false, 0, 6, 3},
    {"8", 1u, 258u, 56u, 1u, 13234960u, 0u, false, 0, 9, 3},
    {"!", 1u, 258u, 33u, 1u, 13234960u, 0u, false, 0, 12, 3},
    {"@", 1u, 258u, 64u, 1u, 13234960u, 0u, false, 0, 15, 3},
    {"#", 1u, 258u, 35u, 1u, 13234960u, 0u, false, 0, 18, 3},
    {"*", 1u, 258u, 42u, 1u, 13234960u, 0u, false, 0, 21, 3},
    {"1 ctrl alt", 1u, 258u, 49u, 1u, 13234960u, 0u, false, 0, 24, 1},
    {"2 ctrl alt", 1u, 258u, 50u, 1u, 13234960u, 0u, false, 0, 25, 1},
    {"3 ctrl alt", 1u, 258u, 51u, 1u, 13234960u, 0u, false, 0, 26, 1},
    {"8 ctrl alt", 1u, 258u, 56u, 1u, 13234960u, 0u, false, 0, 27, 1},
    {"! ctrl alt", 1u, 258u, 33u, 1u, 13234960u, 0u, false, 0, 28, 1},
    {"@ ctrl alt", 1u, 258u, 64u, 1u, 13234960u, 0u, false, 0, 29, 1},
    {"# ctrl alt", 1u, 258u, 35u, 1u, 13234960u, 0u, false, 0, 30, 1},
    {"* ctrl alt", 1u, 258u, 42u, 1u, 13234960u, 0u, false, 0, 31, 1},
};

enum QueueCharacterCalled : uint8_t {
    queue_character_calls_key_state,
    queue_character_calls_queue_key
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct QueueCharacterCall {
    QueueCharacterCalled called{};
    uint8_t argument_count{};
    QueueCharacterRef arguments[1]{};
    QueueCharacterRef result{};
};

inline constexpr QueueCharacterCall queue_character_calls[] = {
    {queue_character_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_character_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_character_calls_queue_key, 1, {{-1, 49}}, {-1, 0}},
    {queue_character_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_character_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_character_calls_queue_key, 1, {{-1, 50}}, {-1, 0}},
    {queue_character_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_character_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_character_calls_queue_key, 1, {{-1, 51}}, {-1, 0}},
    {queue_character_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_character_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_character_calls_queue_key, 1, {{-1, 56}}, {-1, 0}},
    {queue_character_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_character_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_character_calls_queue_key, 1, {{-1, 33}}, {-1, 0}},
    {queue_character_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_character_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_character_calls_queue_key, 1, {{-1, 64}}, {-1, 0}},
    {queue_character_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_character_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_character_calls_queue_key, 1, {{-1, 35}}, {-1, 0}},
    {queue_character_calls_key_state, 1, {{-1, 17}}, {-1, 0}},
    {queue_character_calls_key_state, 1, {{-1, 18}}, {-1, 0}},
    {queue_character_calls_queue_key, 1, {{-1, 42}}, {-1, 0}},
    {queue_character_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_character_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_character_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_character_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_character_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_character_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_character_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
    {queue_character_calls_key_state, 1, {{-1, 17}}, {-1, 4294934528}},
};
// End of reference cases yvnvwtmhvy.

constexpr uint64_t apart_ms = 5000; ///< far enough that two presses are not one gesture

/// A key of the US keyboard: what it prints and its place.
struct Key {
    uint32_t code{};
    uint16_t scancode{};
};

/// Every key a table row can name, by what the key's events carry.
std::vector<Key> all_keys() {
    std::vector<Key> all;
    for (const auto& named : keys::named_keys())
        all.push_back({named.key_code, named.scancode});
    constexpr uint16_t place_a = 4, place_1 = 30, place_0 = 39, elsewhere = 100;
    for (uint32_t code = '!'; code <= 0xff; ++code) {
        if (code >= 'A' && code <= 'Z')
            continue;
        uint16_t place = elsewhere;
        if (code >= 'a' && code <= 'z')
            place = static_cast<uint16_t>(place_a + code - 'a');
        else if (code >= '1' && code <= '9')
            place = static_cast<uint16_t>(place_1 + code - '1');
        else if (code == '0')
            place = place_0;
        all.push_back({code, place});
    }
    return all;
}

/// The contexts of a battle being played with a unit selected.
keys::Contexts playing() {
    namespace actions = oa::data::input_actions;
    keys::Contexts open;
    const auto contexts = actions::contexts();
    for (std::size_t i = 0; i < contexts.size(); ++i)
        if (contexts[i].name == "global" || contexts[i].name == "match" ||
            contexts[i].name == "play")
            open.active |= 1U << i;
    const auto conditions = actions::conditions();
    for (std::size_t i = 0; i < conditions.size(); ++i)
        if (conditions[i] == "selection" || conditions[i] == "single-player")
            open.conditions |= 1U << i;
    return open;
}

/// One battle's keys and its clock.
struct Battle {
    std::unique_ptr<app::BattleKeys> battle{std::make_unique<app::BattleKeys>()};
    uint64_t now{};

    /// @param table the key table
    /// @param bindings the chosen layout, or empty for none
    /// @param keyboard what the keys print
    explicit Battle(
        const console::UnitKeys& table,
        std::initializer_list<std::pair<const char*, const char*>> bindings = {},
        const keys::KeyboardMap& keyboard = keys::KeyboardMap::us()
    ) {
        keys::LoadedKeys loaded;
        if (bindings.size()) {
            loaded.chosen.emplace();
            loaded.chosen->id = "test";
        }
        for (const auto& [action, text] : bindings) {
            keys::ChordError error;
            const auto chord = keys::parse_chord(text, error);
            OA_CHECK(chord.has_value());
            if (chord)
                loaded.chosen->bindings.push_back({.action = action, .chords = {*chord}});
        }
        battle->use(std::move(loaded), {}, table, {}, keyboard);
    }

    static keys::InputEvent event(Key key, uint8_t modifiers) {
        keys::InputEvent made;
        made.kind = keys::InputKind::key;
        made.key_code = key.code;
        made.scancode = key.scancode;
        made.modifiers = modifiers;
        made.down = true;
        return made;
    }

    app::KeyAnswer down(Key key, uint8_t modifiers = 0, bool repeat = false) {
        auto made = event(key, modifiers);
        made.repeat = repeat;
        return battle->take(made, playing());
    }

    app::KeyAnswer up(Key key, uint8_t modifiers = 0) {
        auto made = event(key, modifiers);
        made.down = false;
        return battle->take(made, playing());
    }

    app::KeyAnswer wait(uint64_t milliseconds) {
        now += milliseconds;
        return battle->advance(now, playing());
    }

    /// Presses and releases a key, and returns the commands the press ran.
    std::string press(Key key, uint8_t modifiers = 0) {
        const auto answer = down(key, modifiers);
        const auto later = up(key, modifiers);
        OA_CHECK(later.text.empty());
        OA_CHECK(wait(apart_ms).text.empty());
        return answer.text;
    }
};

Key letter(char name) {
    return {static_cast<uint32_t>(name), static_cast<uint16_t>(4 + name - 'a')};
}

/// What Shift with 0 to 9 types on a US keyboard.
constexpr std::string_view shifted_digits = ")!@#$%^&*(";

constexpr Key equals{'=', 46}, minus{'-', 45}, one{'1', 30}, two{'2', 31};

/// Every press runs the row its number has in the table, as with no layout
/// machinery at all, and a held key runs it again.
///
/// @param table the key table
/// @param whole the table names every action, so no other key does anything
void every_press(const console::UnitKeys& table, bool whole) {
    Battle battle(table);
    std::size_t ran = 0;
    std::vector<int32_t> reached;
    for (const Key key : all_keys())
        for (unsigned modifiers = 0; modifiers < 8; ++modifiers) {
            const bool shift = modifiers & 1, control = modifiers & 2, alt = modifiers & 4;
            const auto held = static_cast<uint8_t>(
                (shift ? Modifier::shift : 0) | (control ? Modifier::ctrl : 0) |
                (alt ? Modifier::alt : 0)
            );
            const bool digit = key.code >= '0' && key.code <= '9';
            const bool types_symbol = digit && shift && !control && !alt;
            const int32_t code = types_symbol
                                     ? shifted_digits[key.code - '0']
                                     : oa::kingdoms::ui::screens_options::battle_binding_code(
                                           static_cast<int32_t>(key.code), shift, control, alt
                                       );
            const std::string expected(table.find(code));
            const auto first = battle.down(key, held);
            const auto again = battle.down(key, held, true);
            const auto last = battle.up(key, held);
            const auto idle = battle.wait(apart_ms);
            if (expected.empty() && !whole)
                continue;
            const bool same = first.text == expected && again.text == expected &&
                              last.text.empty() && idle.text.empty();
            if (!same)
                std::fprintf(
                    stderr,
                    "key %#x shift %d ctrl %d alt %d ran '%s' then '%s', not '%s'\n",
                    key.code,
                    shift,
                    control,
                    alt,
                    first.text.c_str(),
                    again.text.c_str(),
                    expected.c_str()
                );
            OA_CHECK(same);
            const auto* row = battle.battle->row_for(Battle::event(key, held));
            OA_CHECK((row ? row->text : std::string{}) == expected);
            if (expected.empty())
                continue;
            ++ran;
            if (std::find(reached.begin(), reached.end(), code) == reached.end())
                reached.push_back(code);
        }
    std::printf("%zu rows, %zu presses\n", reached.size(), ran);
    OA_CHECK(reached.size() == table.count);
}

/// Returns the number the original game looks a digit's press up by. A press it
/// queues nothing for goes on as the character the keyboard types.
///
/// @param pressed the recorded press
/// @param shift Shift is held
/// @param both Control and Alt are held
/// @return the number, or 0 when the game queues neither
int32_t queued_number(const QueueKeyDownCase& pressed, bool shift, bool both) {
    for (uint32_t i = 0; i < pressed.call_count; ++i) {
        const auto& call = queue_key_down_calls[pressed.first_call + i];
        if (call.called == queue_key_down_calls_queue_key)
            return static_cast<int32_t>(call.arguments[0].offset);
    }
    std::string typed(
        1, shift ? shifted_digits[pressed.key - '0'] : static_cast<char>(pressed.key)
    );
    if (both)
        typed += " ctrl alt";
    for (const auto& character : queue_character_cases)
        for (uint32_t i = 0; character.name == typed && i < character.call_count; ++i) {
            const auto& call = queue_character_calls[character.first_call + i];
            if (call.called == queue_character_calls_queue_key)
                return static_cast<int32_t>(call.arguments[0].offset);
        }
    return 0;
}

/// A digit runs the row the original game looks its press up by, with every
/// modifier: Shift with 1 is the `!` row, and Control and Alt together run none.
void digits_as_the_original() {
    struct Press {
        Key key{};
        uint8_t held{};
        int32_t number{};
    };

    std::vector<Press> presses;
    std::set<int32_t> numbers;
    std::size_t unanswered = 0;
    for (const auto& recorded : queue_key_down_cases) {
        const std::string_view name = recorded.name;
        const auto has = [&](std::string_view word) { return name.find(word) != name.npos; };
        const auto held = static_cast<uint8_t>(
            (has("shift") ? Modifier::shift : 0) | (has("ctrl") ? Modifier::ctrl : 0) |
            (has("alt") ? Modifier::alt : 0)
        );
        constexpr uint32_t place_1 = 30;
        const Key key{recorded.key, static_cast<uint16_t>(place_1 + recorded.key - '1')};
        const bool both = has("ctrl") && has("alt");
        const int32_t number = queued_number(recorded, has("shift"), both);
        OA_CHECK((number == 0) == both);
        presses.push_back({key, held, number});
        if (number != 0)
            numbers.insert(number);
        else
            ++unanswered;
    }
    OA_CHECK(unanswered == 8 && numbers.size() + unanswered == presses.size());
    const auto table = std::make_unique<console::UnitKeys>();
    for (const int32_t number : numbers) {
        auto& row = table->rows[table->count++];
        row.code = number;
        std::snprintf(row.command, sizeof(row.command), "Row %d", number);
    }
    Battle battle(*table);
    for (const auto& press : presses)
        OA_CHECK(
            battle.press(press.key, press.held) ==
            (press.number != 0 ? "Row " + std::to_string(press.number) : std::string{})
        );
}

/// Shift types what the player's own keyboard has on the key: on a German one
/// `*` is over `+`, and Shift with 3 is a character the table has no row for.
void symbols_of_another_keyboard() {
    constexpr uint16_t place_3 = 32, place_plus = 48;
    auto german = keys::KeyboardMap::us();
    german.set(place_3, '3', U'3', U'\u00a7');
    german.set(place_plus, '+', U'+', U'*');
    const auto table = std::make_unique<console::UnitKeys>();
    for (const auto& [code, command] : {
             std::pair{'#', "ToggleDamageBars"},
             std::pair{'*', "ToggleDamageBars"},
             std::pair{'+', "IncreaseSpeed"},
             std::pair{'3', "RetrieveSquad 3"},
         }) {
        auto& row = table->rows[table->count++];
        row.code = code;
        std::strcpy(row.command, command);
    }
    Battle battle(*table, {}, german);
    OA_CHECK(battle.press({'3', place_3}) == "RetrieveSquad 3");
    OA_CHECK(battle.press({'3', place_3}, Modifier::shift).empty());
    OA_CHECK(battle.press({'+', place_plus}) == "IncreaseSpeed");
    OA_CHECK(battle.press({'+', place_plus}, Modifier::shift) == "ToggleDamageBars");
}

/// A moved action leaves all its keys, and the rest of the table stays.
void moved_actions(const console::UnitKeys& table) {
    Battle speed(table, {{"game.speed-up", "J"}});
    OA_CHECK(speed.press(letter('j')) == "IncreaseSpeed");
    OA_CHECK(speed.press(equals).empty());
    OA_CHECK(speed.press(equals, Modifier::shift).empty());
    OA_CHECK(speed.battle->row_for(Battle::event(equals, 0)) == nullptr);
    OA_CHECK(speed.press(minus) == "DecreaseSpeed");
    OA_CHECK(speed.press(minus, Modifier::shift) == "DecreaseSpeed");

    // The chosen layout wins a key of the table, and only that key.
    Battle stop(table, {{"order.stop", "N"}});
    OA_CHECK(stop.press(letter('n')) == "UnitCommand Stop");
    OA_CHECK(stop.press(letter('n'), Modifier::shift) == "MoveToNextUnit");
    OA_CHECK(stop.press(letter('s')).empty());
    OA_CHECK(stop.press(letter('s'), Modifier::shift).empty());
    OA_CHECK(stop.press(letter('s'), Modifier::ctrl) == "SaveGame");
    OA_CHECK(stop.press(letter('m')) == "UnitCommand Move");

    // Words the table selects by, and a row that runs more than its action.
    Battle words(table, {{"select.tag-factory", "J"}, {"select.tag-monarch", "I"}});
    OA_CHECK(words.press(letter('j')) == "SelectUnits FACTORY");
    OA_CHECK(words.press(letter('f'), Modifier::ctrl).empty());
    OA_CHECK(words.press(letter('f'), Modifier::ctrl | Modifier::shift).empty());
    OA_CHECK(words.press(letter('i')) == "SelectUnits Monarch, TrackUnit");

    // The special order is Kingdoms' special weapon.
    Battle special(table, {{"order.dgun", "J"}});
    OA_CHECK(special.press(letter('j')) == "UnitCommand SpecialWeapon");

    // The numbered actions run the plain command, not the formation's.
    Battle squads(table, {{"group.assign-1", "J"}});
    OA_CHECK(squads.press(letter('j')) == "CreateSquad 1");
    OA_CHECK(squads.press(one, Modifier::ctrl).empty());
    OA_CHECK(squads.press(one, Modifier::alt).empty());
    OA_CHECK(squads.press(two, Modifier::alt) == "CreateSquad 2 formation");
    OA_CHECK(squads.press(one) == "RetrieveSquad 1");
}

/// A key of the layout repeats only where its action does.
void held_keys(const console::UnitKeys& table) {
    Battle battle(
        table, {{"order.stop", "J"}, {"game.speed-down", "I:hold"}, {"game.speed-up", "U"}}
    );
    OA_CHECK(battle.down(letter('j')).text == "UnitCommand Stop");
    const auto again = battle.down(letter('j'), 0, true);
    OA_CHECK(again.taken && again.text.empty());
    OA_CHECK(!battle.up(letter('j')).taken);
    OA_CHECK(battle.down(letter('j')).text == "UnitCommand Stop");
    (void)battle.up(letter('j'));

    OA_CHECK(battle.down(letter('u')).text == "IncreaseSpeed");
    OA_CHECK(battle.down(letter('u'), 0, true).text == "IncreaseSpeed");
    (void)battle.up(letter('u'));

    // A held chord fires as time passes, unless the keyboard went elsewhere.
    OA_CHECK(battle.down(letter('i')).text.empty());
    OA_CHECK(battle.wait(apart_ms).text == "DecreaseSpeed");
    (void)battle.up(letter('i'));
    OA_CHECK(battle.down(letter('i')).text.empty());
    battle.battle->release();
    OA_CHECK(battle.wait(apart_ms).text.empty());
}

/// Six keys of one action, two more than an action keeps: all run while the
/// table has them, and all go quiet with the action.
void more_keys_than_an_action_keeps() {
    const auto table = std::make_unique<console::UnitKeys>();
    constexpr char codes[] = {'!', '#', '*', '<', '>', '~'};
    for (const char code : codes) {
        auto& row = table->rows[table->count++];
        row.code = code;
        std::strcpy(row.command, "ToggleDamageBars");
    }
    every_press(*table, false);
    Battle moved(*table, {{"game.health-bars", "J"}});
    for (const char code : codes)
        OA_CHECK(moved.press({static_cast<uint32_t>(code), 100}).empty());
    OA_CHECK(moved.press(letter('j')) == "ToggleDamageBars");
}

/// An action the table leaves out keeps the engine's own key.
void actions_the_table_leaves_out(const console::UnitKeys& table) {
    constexpr Key pause{0x40000048, 72};
    Battle battle(table);
    OA_CHECK(table.find(407).empty());
    OA_CHECK(battle.press(pause) == "TogglePause");
}

/// Every tag the installed table selects by has a name of Kingdoms' own, and
/// the special weapon has its name and the table's key.
void named_actions(const console::UnitKeys& table) {
    const auto name_of = [](std::string_view action) -> std::string_view {
        for (const auto& own : app::action_words())
            if (own.action == action)
                return own.name;
        return {};
    };
    std::vector<std::string> tags;
    bool special = false;
    for (const auto& row : app::table_rows(table)) {
        if (row.action.starts_with("select.tag-")) {
            if (name_of(row.action).empty())
                std::fprintf(stderr, "%s has no name\n", row.action.c_str());
            OA_CHECK(!name_of(row.action).empty());
            if (std::find(tags.begin(), tags.end(), row.action) == tags.end())
                tags.push_back(row.action);
        }
        special =
            special || (row.action == "order.dgun" && row.text == "UnitCommand SpecialWeapon");
    }
    OA_CHECK(tags.size() == 11);
    OA_CHECK(special);
    OA_CHECK(name_of("order.dgun") == "Special weapon");
    OA_CHECK(name_of("select.tag-attack") == "Select attackers");
    // The usual name is right for every order both games have.
    OA_CHECK(name_of("order.attack").empty());
}

/// Every action the bindings name is one Kingdoms answers. Each that a layout
/// moves is bound to J here and must run a command, apart from those the
/// camera and the engine's own screens read, which are named one by one: a new
/// one has to be given to what answers it first. The key editor and the keys
/// panel list these bindings and no others.
///
/// @param table the key table
void every_listed_action_is_answered(const console::UnitKeys& table) {
    static const std::set<std::string_view> read_elsewhere{
        "camera.classic-view",
        "camera.unlocked",
        "camera.zoom-in",
        "camera.zoom-in-key",
        "camera.zoom-out",
        "camera.zoom-out-key",
        "camera.zoom-reset",
        "pointer.camera-orbit",
        "pointer.camera-pan",
        "pointer.pan",
        "ui.keys-overlay",
        "ui.settings",
    };
    const Battle stock(table);
    std::set<std::string_view> elsewhere, screens;
    std::size_t moved = 0;
    for (const auto& bound : stock.battle->bindings().actions) {
        const std::string_view id = bound.id;
        if (bound.fixed) {
            OA_CHECK(!bound.chords.empty());
            continue;
        }
        if (id.starts_with("ui.screen-")) {
            screens.insert(id);
            continue;
        }
        if (read_elsewhere.contains(id)) {
            elsewhere.insert(id);
            continue;
        }
        Battle battle(table, {{bound.id.c_str(), "J"}});
        const bool answered = !battle.press(letter('j')).empty();
        if (!answered)
            std::fprintf(stderr, "%s is listed and nothing answers it\n", bound.id.c_str());
        OA_CHECK(answered);
        ++moved;
    }
    OA_CHECK(elsewhere == read_elsewhere);
    OA_CHECK(!screens.empty());
    OA_CHECK(moved > 40);

    // What only Total Annihilation has.
    for (const auto& bound : stock.battle->bindings().actions) {
        const std::string_view id = bound.id;
        const bool other_game = id.starts_with("photo.") || id.starts_with("watch.") ||
                                id == "game.photo-mode" || id == "select.clear" ||
                                id == "chat.open-allies" || id == "ui.hud-focus" ||
                                id == "game.options-dialog" || id == "ui.quit";
        if (other_game)
            std::fprintf(stderr, "%s is listed\n", bound.id.c_str());
        OA_CHECK(!other_game);
    }

    // A layout that names one of them takes no key from Kingdoms' commands.
    Battle layout(table, {{"photo.capture", "M"}, {"chat.open", "S"}});
    OA_CHECK(layout.press(letter('m')) == "UnitCommand Move");
    OA_CHECK(layout.press(letter('s')) == "UnitCommand Stop");
}

/// A battlefield for the shared camera, which reads the commands the battle's
/// table does not.
struct Field {
    [[nodiscard]] oa::app::CameraAdapter adapter() {
        oa::app::CameraAdapter made;
        made.context = this;
        made.play_area = [](void*) { return oa::app::CameraArea{0, 0, 800, 600}; };
        made.shown_map = [](void*) { return std::array<int32_t, 2>{2000, 1500}; };
        made.height_at = [](void*, int32_t, int32_t) { return 0.0F; };
        made.scroll_distance = [](void*, uint64_t) { return 0.0; };
        made.start_view = [](void*) { return std::optional<std::array<int32_t, 2>>{{300, 200}}; };
        return made;
    }
};

/// Presses what a layout gives a command and reports whether the battle runs
/// a command for it or its camera answers.
///
/// @param table the key table
/// @param id the command
/// @param text the key, button or turn it has
/// @return true when something answered
bool battle_answers(const console::UnitKeys& table, const std::string& id, const char* text) {
    Battle battle(table, {{id.c_str(), text}});
    keys::ChordError error;
    const auto chord = keys::parse_chord(text, error);
    OA_CHECK(chord.has_value());
    Field field;
    oa::app::BattleCamera camera(field.adapter());
    camera.configure({});
    camera.use_renderer({.turned_drawable = true});
    camera.use_layout(battle.battle->bindings(), {});
    camera.start_battle();
    if (chord->kind == keys::TriggerKind::mouse)
        return camera.role_button(id) == chord->button;
    if (chord->kind == keys::TriggerKind::wheel) {
        keys::InputEvent turn;
        turn.kind = keys::InputKind::wheel;
        turn.wheel_y = static_cast<float>(chord->wheel);
        turn.modifiers = chord->modifiers;
        oa::app::CameraPointer pointer;
        pointer.x = 400;
        pointer.y = 300;
        pointer.wheel = turn.wheel_y;
        const float before = camera.state().zoom_target;
        (void)camera.take_wheel(turn, pointer);
        return camera.state().zoom_target != before;
    }
    return !battle.press(letter('j')).empty() || camera.take_action(id, nullptr);
}

/// Every command the editor offers for the battle is given a new key, or a
/// button or a turn where it takes no key, and answers it. The windows'
/// commands are pressed in the windows (oa_screens_test.cpp).
///
/// @param table the key table
void editor_keys(const console::UnitKeys& table) {
    namespace editor = oa::ui::key_editor;
    namespace actions = oa::data::input_actions;
    editor::EditorInputs inputs;
    auto rows = app::table_rows(table);
    auto game = app::game_keys(rows);
    inputs.game = std::move(game.table);
    inputs.mod = std::move(game.menus);
    inputs.action_context = &rows;
    inputs.action_use = [](void* context, std::string_view id, keys::PointerScheme) {
        return app::action_use(*static_cast<std::vector<app::TableRow>*>(context), id);
    };
    const editor::Editor stock(inputs);
    OA_CHECK(!stock.details("order.queue-modifier").latch_offered);
    std::size_t pressed = 0;
    for (const auto& row : stock.rows("all", editor::Filter::all, "")) {
        if (row.read_only || row.id.starts_with("ui."))
            continue;
        bool taken = false;
        for (const char* text : {"J", "MouseBack", "Alt+WheelUp", "Alt+WheelDown"}) {
            keys::ChordError error;
            const auto chord = keys::parse_chord(text, error);
            OA_CHECK(chord.has_value());
            const auto* action = actions::find(row.id);
            // A command a key works may take a button or a turn as well.
            if (taken && (!action || action->kind != actions::Kind::wheel))
                break;
            editor::Editor draft(stock);
            if (!draft.set_chords(row.id, {chord.value()}))
                continue;
            taken = true;
            const bool answered = battle_answers(table, row.id, text);
            if (!answered)
                std::fprintf(stderr, "No answer for %s on %s\n", row.id.c_str(), text);
            OA_CHECK(answered);
        }
        if (!taken)
            std::fprintf(stderr, "%s takes nothing\n", row.id.c_str());
        OA_CHECK(taken);
        ++pressed;
    }
    OA_CHECK(pressed > 40);

    // A layout shared between the games includes a fixed key and a command
    // only Total Annihilation has. Neither changes a Kingdoms key.
    constexpr std::string_view text = "# oakeys bindings, base oa-default\n"
                                      "order.stop: [J]\n"
                                      "order.move: [K]\n"
                                      "chat.open: [Enter]\n"
                                      "photo.capture: [Enter, Ctrl+F9]\n"
                                      "pointer.select-type-on-screen: [Ctrl+Alt+B]\n"
                                      "ui.screen-info: [F3]\n";
    const auto preview =
        editor::paste_preview(stock, {reinterpret_cast<const uint8_t*>(text.data()), text.size()});
    OA_CHECK(preview.problems.empty());
    OA_CHECK(preview.changes == 2);
    OA_CHECK(preview.rows.size() == 2);

    // A saved key for a command no longer offered survives an unrelated edit.
    keys::ChordError error;
    const auto original = keys::parse_chord("F3", error).value();
    inputs.own.bindings.push_back({.action = "ui.screen-info", .chords = {original}});
    editor::Editor saved(inputs);
    const auto changed = keys::parse_chord("J", error).value();
    OA_CHECK(saved.set_chords("order.stop", {changed}));
    const auto result = saved.result();
    OA_CHECK(std::ranges::any_of(result.manifest.bindings, [](const auto& binding) {
        return binding.action == "ui.screen-info" && binding.chords.size() == 1 &&
               binding.chords.front().text == "F3";
    }));
}

/// Adds a row; the rows go in by rising number.
void add(console::UnitKeys& table, int32_t code, const char* command) {
    auto& row = table.rows[table.count++];
    row.code = code;
    std::strcpy(row.command, command);
}

/// The rows the checks above press, numbered as the table numbers them.
std::unique_ptr<console::UnitKeys> small_table() {
    auto table = std::make_unique<console::UnitKeys>();
    add(*table, '+', "IncreaseSpeed");
    add(*table, '-', "DecreaseSpeed");
    add(*table, '1', "RetrieveSquad 1");
    add(*table, '=', "IncreaseSpeed");
    add(*table, 'N', "MoveToNextUnit");
    add(*table, 'S', "UnitCommand Stop");
    add(*table, '_', "DecreaseSpeed");
    add(*table, 'm', "UnitCommand Move");
    add(*table, 'n', "MoveToNextUnit");
    add(*table, 's', "UnitCommand Stop");
    add(*table, 310, "SelectUnits FACTORY");
    add(*table, 317, "SelectUnits Monarch, TrackUnit");
    add(*table, 323, "SaveGame");
    add(*table, 336, "SelectUnitsAdd FACTORY");
    add(*table, 358, "CreateSquad 1");
    add(*table, 378, "CreateSquad 1 formation");
    add(*table, 379, "CreateSquad 2 formation");
    return table;
}
} // namespace

int main(int argc, char** argv) {
    auto table = small_table();
    const bool installed = argc > 1 && std::string_view(argv[1]) == "--installed";
    if (installed) {
        const auto folder = oa::test::require_kingdoms_game_directory("the installed key table");
        const oa::AssetStore store(folder);
        *table = {};
        console::tdf_load_keys(*table, store);
        OA_CHECK(table->count == 152);
        named_actions(*table);
    } else {
        digits_as_the_original();
        symbols_of_another_keyboard();
        more_keys_than_an_action_keeps();
        actions_the_table_leaves_out(*table);
    }
    editor_keys(*table);
    every_press(*table, installed);
    moved_actions(*table);
    every_listed_action_is_answered(*table);
    held_keys(*table);
    return oa::test::check_exit_status();
}
