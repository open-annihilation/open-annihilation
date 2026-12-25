// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The profile dialogues over a recorded Rover session: the fields and rank
// pictures of a profile's page, the change each Okay sends, and what the
// player reads when the server takes or refuses it, and the choice of a side in
// the Crusades. The same dialogue shows other installed pages, which keep apart
// from a profile's. With --data the installed page and rank pictures are read,
// and the multiplayer screens show the dialogues over the War Room: every
// control, typing, scrolling and notices.

#include "oa/boneyards/html.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_profile.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_profile/profile_page.hpp"
#include "oa/boneyards/rover_replay.hpp"
#include "oa/boneyards/rover_session.hpp"
#include "oa/kingdoms/ui/screens_multiplayer.hpp"
#include "oa/platform/files.hpp"
#include "oa/rover/profile.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <numeric>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace {

// Reference cases, generated: set gxxknkxgyr, 12 cases. Do not edit by hand.
enum LadderFieldsBuffer : int8_t { ladder_fields_dialogue, ladder_fields_heap, ladder_fields_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LadderFieldsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LadderFieldsCase {
    const char* name{};
    int32_t ladder{};
    int32_t division{};
    uint32_t standing{};
    LadderFieldsRef open_dialogue{};
    /// Index into ladder_fields_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LadderFieldsCase ladder_fields_cases[] = {
    {"all", 1, 0, 4660u, {ladder_fields_dialogue, 0}, 0, 17},
    {"scored only", 1, 2, 4660u, {ladder_fields_dialogue, 0}, 17, 14},
    {"nothing", 3, 4, 4660u, {ladder_fields_dialogue, 0}, 31, 5},
    {"unscored wins", 2, 1, 4660u, {ladder_fields_dialogue, 0}, 36, 11},
    {"losses", 4, 7, 4660u, {ladder_fields_dialogue, 0}, 47, 14},
    {"unscored losses", 0, 0, 4660u, {ladder_fields_dialogue, 0}, 61, 8},
    {"war division 0", 5, 0, 4660u, {ladder_fields_dialogue, 0}, 69, 0},
    {"war division 3", 5, 3, 4660u, {ladder_fields_dialogue, 0}, 69, 0},
    {"war division 1", 5, 1, 4660u, {ladder_fields_dialogue, 0}, 69, 73},
    {"war division 2, every second", 5, 2, 4660u, {ladder_fields_dialogue, 0}, 142, 46},
    {"ladder 6", 6, 1, 4660u, {ladder_fields_dialogue, 0}, 188, 0},
    {"ladder below 0", -1, 2, 4660u, {ladder_fields_dialogue, 0}, 188, 17},
};

enum LadderFieldsCalled : uint8_t {
    ladder_fields_calls_allocate,
    ladder_fields_calls_release,
    ladder_fields_calls_field,
    ladder_fields_calls_put
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LadderFieldsCall {
    LadderFieldsCalled called{};
    uint8_t argument_count{};
    LadderFieldsRef arguments[3]{};
    LadderFieldsRef result{};
};

inline constexpr LadderFieldsCall ladder_fields_calls[] = {
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_release, 1, {{ladder_fields_text, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_release, 1, {{ladder_fields_text, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_release, 1, {{ladder_fields_text, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_release, 1, {{ladder_fields_text, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_release, 1, {{ladder_fields_text, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_release, 1, {{ladder_fields_text, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_release, 1, {{ladder_fields_text, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_release, 1, {{ladder_fields_text, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_field, 3, {{-1, 4660}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_allocate, 1, {{-1, 33}}, {ladder_fields_heap, 0}},
    {ladder_fields_calls_put, 3, {{-1, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {ladder_fields_calls_release, 1, {{ladder_fields_heap, 0}}, {-1, 0}},
    {ladder_fields_calls_release, 1, {{ladder_fields_text, 0}}, {-1, 0}},
};
// End of reference cases gxxknkxgyr.

// Reference cases, generated: set qgzggnphyy, 24 cases. Do not edit by hand.
enum RankPictureBuffer : int8_t {
    rank_picture_kind,
    rank_picture_param,
    rank_picture_samples,
    rank_picture_dialogue,
    rank_picture_heap
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RankPictureRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RankPictureCase {
    const char* name{};
    RankPictureRef kind_text{};
    RankPictureRef picture{};
    uint32_t width{};
    uint32_t height{};
    RankPictureRef param_text{};
    RankPictureRef open_dialogue{};
    /// Index into rank_picture_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into rank_picture_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RankPictureCase rank_picture_cases[] = {
    {"rank 0 of 6",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     0,
     2,
     0,
     0},
    {"rank -1 of 6",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     2,
     2,
     0,
     0},
    {"rank 1 of 6",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     4,
     2,
     0,
     9},
    {"rank 5 of 6",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     6,
     2,
     9,
     9},
    {"rank 6 of 6",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     8,
     2,
     18,
     11},
    {"rank 7 of 6",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     10,
     2,
     29,
     11},
    {"RANK 3 of 6",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     12,
     2,
     40,
     9},
    {"rank  of 6",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     14,
     2,
     49,
     0},
    {"rank 2 of 0",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     16,
     2,
     49,
     10},
    {"metarank 0 0 of 20",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     18,
     2,
     59,
     0},
    {"metarank 1 0 of 20",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     20,
     2,
     59,
     0},
    {"metarank 2 -3 of 20",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     22,
     2,
     59,
     0},
    {"metarank 1 1 of 20",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     24,
     2,
     59,
     9},
    {"metarank 1 10 of 20",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     26,
     2,
     68,
     9},
    {"metarank 2 1 of 20",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     28,
     2,
     77,
     9},
    {"metarank 2 10 of 20",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     30,
     2,
     86,
     9},
    {"metarank 2 11 of 20",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     32,
     2,
     95,
     11},
    {"metarank 1 20 of 20",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     34,
     2,
     106,
     9},
    {"metarank 1 21 of 20",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     36,
     2,
     115,
     11},
    {"metarank 3 4 of 20",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     38,
     2,
     126,
     9},
    {"MetaRank 0 7 of 20",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     40,
     2,
     135,
     9},
    {"metarank 2 of 20",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     42,
     2,
     144,
     0},
    {"metarank 2 5 of 0",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     44,
     2,
     144,
     10},
    {"medal 1 1 of 20",
     {rank_picture_kind, 0},
     {rank_picture_samples, 0},
     1u,
     1u,
     {rank_picture_param, 0},
     {rank_picture_dialogue, 0},
     46,
     0,
     154,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RankPictureChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RankPictureChange rank_picture_changes[] = {
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
    {rank_picture_samples, 0, 0x1f}, {rank_picture_samples, 1, 0x7c},
};

enum RankPictureCalled : uint8_t {
    rank_picture_calls_allocate,
    rank_picture_calls_release,
    rank_picture_calls_count,
    rank_picture_calls_choose,
    rank_picture_calls_layer_file
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RankPictureCall {
    RankPictureCalled called{};
    uint8_t argument_count{};
    RankPictureRef arguments[2]{};
    RankPictureRef result{};
};

inline constexpr RankPictureCall rank_picture_calls[] = {
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 181}}, {-1, 6}},
    {rank_picture_calls_choose, 2, {{rank_picture_dialogue, 181}, {-1, 1}}, {-1, 0}},
    {rank_picture_calls_layer_file, 2, {{rank_picture_dialogue, 181}, {-2, 0}}, {-1, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 65}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 181}}, {-1, 6}},
    {rank_picture_calls_choose, 2, {{rank_picture_dialogue, 181}, {-1, 5}}, {-1, 0}},
    {rank_picture_calls_layer_file, 2, {{rank_picture_dialogue, 181}, {-2, 0}}, {-1, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 65}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 181}}, {-1, 6}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 181}}, {-1, 6}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 181}}, {-1, 6}},
    {rank_picture_calls_choose, 2, {{rank_picture_dialogue, 181}, {-1, 5}}, {-1, 0}},
    {rank_picture_calls_layer_file, 2, {{rank_picture_dialogue, 181}, {-2, 0}}, {-1, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 65}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 181}}, {-1, 6}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 181}}, {-1, 6}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 181}}, {-1, 6}},
    {rank_picture_calls_choose, 2, {{rank_picture_dialogue, 181}, {-1, 5}}, {-1, 0}},
    {rank_picture_calls_layer_file, 2, {{rank_picture_dialogue, 181}, {-2, 0}}, {-1, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 65}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 181}}, {-1, 6}},
    {rank_picture_calls_choose, 2, {{rank_picture_dialogue, 181}, {-1, 3}}, {-1, 0}},
    {rank_picture_calls_layer_file, 2, {{rank_picture_dialogue, 181}, {-2, 0}}, {-1, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 65}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 181}}, {-1, 0}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 181}}, {-1, 0}},
    {rank_picture_calls_choose, 2, {{rank_picture_dialogue, 181}, {-1, 0}}, {-1, 0}},
    {rank_picture_calls_layer_file, 2, {{rank_picture_dialogue, 181}, {-2, 0}}, {-1, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 65}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 221}}, {-1, 20}},
    {rank_picture_calls_choose, 2, {{rank_picture_dialogue, 221}, {-1, 0}}, {-1, 0}},
    {rank_picture_calls_layer_file, 2, {{rank_picture_dialogue, 221}, {-2, 0}}, {-1, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 65}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 221}}, {-1, 20}},
    {rank_picture_calls_choose, 2, {{rank_picture_dialogue, 221}, {-1, 9}}, {-1, 0}},
    {rank_picture_calls_layer_file, 2, {{rank_picture_dialogue, 221}, {-2, 0}}, {-1, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 65}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 221}}, {-1, 20}},
    {rank_picture_calls_choose, 2, {{rank_picture_dialogue, 221}, {-1, 10}}, {-1, 0}},
    {rank_picture_calls_layer_file, 2, {{rank_picture_dialogue, 221}, {-2, 0}}, {-1, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 65}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 221}}, {-1, 20}},
    {rank_picture_calls_choose, 2, {{rank_picture_dialogue, 221}, {-1, 19}}, {-1, 0}},
    {rank_picture_calls_layer_file, 2, {{rank_picture_dialogue, 221}, {-2, 0}}, {-1, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 65}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 221}}, {-1, 20}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 221}}, {-1, 20}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 221}}, {-1, 20}},
    {rank_picture_calls_choose, 2, {{rank_picture_dialogue, 221}, {-1, 19}}, {-1, 0}},
    {rank_picture_calls_layer_file, 2, {{rank_picture_dialogue, 221}, {-2, 0}}, {-1, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 65}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 221}}, {-1, 20}},
    {rank_picture_calls_choose, 2, {{rank_picture_dialogue, 221}, {-1, 19}}, {-1, 0}},
    {rank_picture_calls_layer_file, 2, {{rank_picture_dialogue, 221}, {-2, 0}}, {-1, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 65}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 221}}, {-1, 20}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 221}}, {-1, 20}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 221}}, {-1, 20}},
    {rank_picture_calls_choose, 2, {{rank_picture_dialogue, 221}, {-1, 19}}, {-1, 0}},
    {rank_picture_calls_layer_file, 2, {{rank_picture_dialogue, 221}, {-2, 0}}, {-1, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 65}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 221}}, {-1, 20}},
    {rank_picture_calls_choose, 2, {{rank_picture_dialogue, 221}, {-1, 3}}, {-1, 0}},
    {rank_picture_calls_layer_file, 2, {{rank_picture_dialogue, 221}, {-2, 0}}, {-1, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 65}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 221}}, {-1, 20}},
    {rank_picture_calls_choose, 2, {{rank_picture_dialogue, 221}, {-1, 6}}, {-1, 0}},
    {rank_picture_calls_layer_file, 2, {{rank_picture_dialogue, 221}, {-2, 0}}, {-1, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 65}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 221}}, {-1, 0}},
    {rank_picture_calls_count, 1, {{rank_picture_dialogue, 221}}, {-1, 0}},
    {rank_picture_calls_choose, 2, {{rank_picture_dialogue, 221}, {-1, 0}}, {-1, 0}},
    {rank_picture_calls_layer_file, 2, {{rank_picture_dialogue, 221}, {-2, 0}}, {-1, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 65}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_allocate, 1, {{-1, 33}}, {rank_picture_heap, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
    {rank_picture_calls_release, 1, {{rank_picture_heap, 0}}, {-1, 0}},
};
// End of reference cases qgzggnphyy.

namespace fs = std::filesystem;
namespace by = oa::boneyards::kingdoms_ui_screens_by_profile;
using oa::boneyards::BoneyardsService;
using oa::boneyards::HouseReply;
using oa::formats::gui::Kind;
using oa::formats::gui::Widget;
using by::ProfileDialogues;

constexpr const char* kReplay = OA_BY_PROFILE_TEST_DATA "/profiles.replay";
constexpr const char* kPagePath = "Boneyards/Profile/Personal_NoName.htm";
constexpr int32_t kChecked = 4;
constexpr int32_t kUnchecked = 3;

/// The fields a standing was asked for, answered as the case says.
struct Standing {
    std::vector<bool> answers{};
    std::vector<std::string> asked{};
};

bool standing_field(void* context, const char* key, std::string& text) {
    auto& standing = *static_cast<Standing*>(context);
    const bool held = standing.answers.at(standing.asked.size());
    standing.asked.emplace_back(key);
    if (held)
        text = "77";
    return held;
}

/// Each recorded standing asks for its fields and keeps them as the game did.
void check_ladder_fields() {
    for (const auto& c : ladder_fields_cases) {
        Standing standing;
        std::vector<bool> kept;
        for (uint32_t i = c.first_call; i < c.first_call + c.call_count; ++i) {
            const auto& call = ladder_fields_calls[i];
            if (call.called == ladder_fields_calls_field) {
                standing.answers.push_back(call.result.offset != 0);
                kept.push_back(false);
            } else if (call.called == ladder_fields_calls_put)
                kept.back() = true;
        }
        by::PageFields page;
        by::add_ladder_fields(c.ladder, c.division, standing_field, &standing, page);
        OA_CHECK(standing.asked.size() == kept.size());
        const std::string prefix =
            c.ladder == 5 ? "5_1or2_"
                          : std::to_string(c.ladder) + "_" + std::to_string(c.division) + "_";
        for (std::size_t i = 0; i < std::min(kept.size(), standing.asked.size()); ++i) {
            const auto field = page.find(prefix + standing.asked[i]);
            OA_CHECK((field != page.end()) == kept[i]);
            if (field != page.end())
                OA_CHECK(field->second == (standing.answers[i] ? "77" : "0"));
        }
        OA_CHECK(page.size() == static_cast<std::size_t>(std::ranges::count(kept, true)));
        if (c.ladder < 5)
            OA_CHECK(standing.asked == (std::vector<std::string>{"USERSCORE", "WS", "LS", "FWP"}));
    }
}

/// Splits a recorded rank case's name, "kind numbers of count".
struct RankAsked {
    std::string kind{};
    std::string param{};
    int32_t count{};
};

RankAsked rank_asked(std::string_view name) {
    const auto space = name.find(' ');
    const auto of = name.rfind(" of ");
    return {
        std::string(name.substr(0, space)),
        std::string(name.substr(space + 1, of - space - 1)),
        std::atoi(std::string(name.substr(of + 4)).c_str())
    };
}

/// Each recorded rank chooses the picture the game did, and an icon whose file
/// is missing leaves the samples the game left.
void check_rank_choices(const oa::AssetStore& nothing) {
    for (const auto& c : rank_picture_cases) {
        const RankAsked asked = rank_asked(c.name);
        int64_t chosen = -1;
        for (uint32_t i = c.first_call; i < c.first_call + c.call_count; ++i)
            if (rank_picture_calls[i].called == rank_picture_calls_choose)
                chosen = rank_picture_calls[i].arguments[1].offset;
        OA_CHECK(by::rank_picture(asked.kind.c_str(), asked.param.c_str(), asked.count) == chosen);

        uint16_t sample = 0;
        uint8_t expected[2] = {};
        for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i)
            expected[rank_picture_changes[i].offset] = rank_picture_changes[i].value;
        by::draw_rank(nothing, asked.kind.c_str(), asked.param.c_str(), &sample, 1, 1);
        OA_CHECK(sample == static_cast<uint16_t>(expected[0] | expected[1] << 8));
    }
}

/// A logged-in session over the recorded replies.
struct Session {
    BoneyardsService service{};
    ProfileDialogues dialogues{};
    bool ready{};

    Session() {
        char error[0x200] = {};
        OA_CHECK(oa::boneyards::rover_replay_install(kReplay, error, sizeof error));
        if (error[0] != '\0')
            std::fprintf(stderr, "%s\n", error);
        *oa::boneyards::rover_session() = oa::boneyards::RoverSession{};
        service = oa::boneyards::rover_session_service(oa::rover::kingdoms_profile());
        oa::boneyards::ServiceEvents events{};
        events.user = this;
        events.session_changed = [](void* user, const oa::boneyards::SessionRecord* record) {
            auto& self = *static_cast<Session*>(user);
            self.ready = record->level == oa::boneyards::SessionLevel::dossier_loaded;
        };
        service.set_events(service.user, &events);
        OA_CHECK(service.activate(service.user) == oa::boneyards::ActivationResult::ok);
        oa::boneyards::LoginRequest request{};
        request.user_name = "oa_check";
        request.password = "pw";
        request.server_name = oa::boneyards::rover_session_selected_server();
        OA_CHECK(service.login(service.user, &request) == oa::boneyards::ServiceResult::pending);
        pump(8);
        OA_CHECK(ready);
        dialogues.set_font_folder(OA_FONTS_DIR);
        dialogues.bind(&service);
        dialogues.set_player(1);
    }

    ~Session() {
        dialogues.bind(nullptr);
        service.close(service.user);
        pump(2);
        service.set_events(service.user, nullptr);
        oa::boneyards::rover_replay_uninstall();
    }

    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    void pump(int times) {
        for (int i = 0; i < times; ++i)
            service.pump(service.user);
        for (HouseReply reply{}; service.house_take(service.user, &reply); reply = {})
            dialogues.take(reply);
    }

    /// Returns every choice of a side sent so far.
    [[nodiscard]] static std::vector<std::string> side_requests() {
        std::vector<std::string> sent;
        oa::boneyards::ReplaySent request{};
        for (std::size_t i = 0; oa::boneyards::rover_replay_sent(i, &request); ++i)
            if (std::strstr(request.text, "command=set_affiliation>") != nullptr)
                sent.emplace_back(request.text);
        return sent;
    }

    /// Returns every profile change sent so far, as the server reads it.
    [[nodiscard]] static std::vector<std::string> changes() {
        std::vector<std::string> sent;
        oa::boneyards::ReplaySent request{};
        for (std::size_t i = 0; oa::boneyards::rover_replay_sent(i, &request); ++i)
            if (std::strstr(request.text, "command=set_profile>") != nullptr)
                sent.emplace_back(request.text);
        return sent;
    }
};

/// Returns the profile fields of a change, which a record keeps by name.
std::string change_fields(const std::string& record) {
    const auto id = record.find("<U:user_id=1>");
    OA_CHECK(id != std::string::npos);
    std::string fields;
    for (auto at = record.find("<S:"); at != std::string::npos; at = record.find("<S:", at + 1)) {
        const std::string field = record.substr(at, record.find('>', at) + 1 - at);
        if (field != "<S:command=set_profile>")
            fields += field;
    }
    return fields;
}

/// Builds a panel of named controls, each with one empty caption.
Widget panel_of(std::initializer_list<std::pair<const char*, Kind>> controls) {
    Widget panel;
    for (const auto& [name, kind] : controls) {
        Widget control;
        control.kind = kind;
        control.name.text = name;
        control.width = 10;
        control.texts.resize(1);
        if (kind == Kind::check_box)
            control.state = kUnchecked;
        panel.children.push_back(control);
    }
    return panel;
}

Widget edit_panel() {
    return panel_of(
        {{"EMail", Kind::single_edit},
         {"Biography", Kind::edit_box},
         {"PagesOkay", Kind::check_box},
         {"ObscenityFilter", Kind::check_box},
         {"StaticObsFilter", Kind::static_widget},
         {"EditAffiliation", Kind::button}}
    );
}

Widget registration_panel() {
    return panel_of({{"ChangePassword", Kind::single_edit}, {"ChangeEmail", Kind::single_edit}});
}

Widget& control(Widget& panel, std::string_view name) {
    for (auto& child : panel.children)
        if (child.name.text == name)
            return child;
    OA_CHECK(false);
    return panel;
}

void write(Widget& panel, std::string_view name, const std::string& text) {
    control(panel, name).edit_text = {static_cast<int32_t>(text.size()), text};
}

/// Opens the edit dialogue and waits for the player's own profile.
Widget open_edit(Session& session, const oa::AssetStore& files) {
    Widget panel = edit_panel();
    OA_CHECK(session.dialogues.edit());
    OA_CHECK(session.dialogues.screen() == "byprofileeditdialogue");
    session.dialogues.opened(panel, files);
    OA_CHECK(!session.dialogues.refresh(panel, files));
    // A newly received biography starts with its own view.
    control(panel, "Biography").first_row = 1;
    session.pump(2);
    OA_CHECK(session.dialogues.refresh(panel, files));
    OA_CHECK(control(panel, "Biography").first_row == 0);
    OA_CHECK(!session.dialogues.refresh(panel, files));
    return panel;
}

/// One's own profile fills the entries; Okay sends what changed, once, and the
/// answer closes the dialogue and tells the player.
void check_edit(const oa::AssetStore& files) {
    Session session;
    auto& dialogues = session.dialogues;
    OA_CHECK(dialogues.screen().empty());
    Widget panel = open_edit(session, files);
    OA_CHECK(control(panel, "EMail").edit_text.text == "find me in Athri Cay");
    OA_CHECK(control(panel, "EMail").edit_text.length == 20);
    OA_CHECK(control(panel, "Biography").edit_text.text == "Keeper of the gate");
    OA_CHECK(control(panel, "PagesOkay").state == kChecked);
    for (const char* name : {"ObscenityFilter", "StaticObsFilter"}) {
        const auto& filter = control(panel, name);
        OA_CHECK(filter.width == 0 && filter.state == 0);
        OA_CHECK(filter.texts.empty() && filter.frames.empty());
    }
    OA_CHECK(dialogues.text_limit("EMail") == 255 && dialogues.text_limit("Biography") == 255);
    OA_CHECK(!dialogues.masked("EMail") && !dialogues.masked("Biography"));
    OA_CHECK(dialogues.pictures().empty() && dialogues.scroll().last == 0);

    // Nothing changed: the dialogue closes and nothing is sent.
    dialogues.press(panel, "Okay");
    OA_CHECK(dialogues.screen().empty() && session.changes().empty());
    OA_CHECK(dialogues.take_notice().text.empty());

    // The server takes the first change.
    panel = open_edit(session, files);
    write(panel, "Biography", "Keeper of both gates");
    control(panel, "PagesOkay").state = kUnchecked;
    dialogues.press(panel, "Okay");
    OA_CHECK(dialogues.screen() == "byprofileeditdialogue");
    session.pump(3);
    auto sent = session.changes();
    OA_CHECK(sent.size() == 1);
    OA_CHECK(
        change_fields(sent.at(0)) ==
        "<S:BIOBOX=Keeper of both gates><S:CONTACTINFO=find me in Athri Cay><S:PAGEIGNORE=No>"
    );
    OA_CHECK(dialogues.screen().empty());
    OA_CHECK(dialogues.take_notice().text == "Profile updated successfully.");
    OA_CHECK(dialogues.take_notice().text.empty());

    // It refuses the second. An entry left empty is not sent.
    panel = open_edit(session, files);
    write(panel, "EMail", "");
    dialogues.press(panel, "Okay");
    session.pump(3);
    sent = session.changes();
    OA_CHECK(sent.size() == 2);
    OA_CHECK(change_fields(sent.at(1)) == "<S:BIOBOX=Keeper of the gate><S:PAGEIGNORE=Yes>");
    OA_CHECK(dialogues.screen().empty());
    OA_CHECK(dialogues.take_notice().text == "Profile could not be updated.\nTry again later.");

    // Okay before the profile has come, and Cancel after a change, send nothing.
    panel = edit_panel();
    OA_CHECK(dialogues.edit());
    write(panel, "EMail", "early");
    dialogues.press(panel, "Okay");
    OA_CHECK(dialogues.screen().empty());
    session.pump(2);
    OA_CHECK(!dialogues.refresh(panel, files));
    panel = open_edit(session, files);
    write(panel, "EMail", "other");
    dialogues.press(panel, "Cancel");
    OA_CHECK(dialogues.screen().empty() && session.changes().size() == 2);

    // An answer that came to a dialogue closed since is not the next one's.
    OA_CHECK(dialogues.edit());
    session.pump(2);
    dialogues.dismiss();
    OA_CHECK(dialogues.edit() && !dialogues.refresh(panel, files));
    dialogues.dismiss();
    OA_CHECK(dialogues.view(7));
    session.pump(3);
    OA_CHECK(dialogues.view(1) && !dialogues.refresh(panel, files));
    dialogues.dismiss();

    // Opened again while it is open, it is still one dialogue.
    OA_CHECK(dialogues.edit() && dialogues.edit());
    dialogues.dismiss();
    OA_CHECK(dialogues.screen().empty());
}

/// A change the service will not take is refused at once; one it takes waits.
void check_unsent(const oa::AssetStore& files) {
    using oa::boneyards::ServiceResult;
    static ServiceResult result;
    Session session;
    auto& dialogues = session.dialogues;
    BoneyardsService service = session.service;
    service.submit_profile = [](auto...) { return result; };
    dialogues.bind(&service);
    dialogues.set_player(1);
    for (const auto refused : {ServiceResult::not_connected, ServiceResult::failed}) {
        Widget panel = open_edit(session, files);
        write(panel, "EMail", "other");
        result = refused;
        dialogues.press(panel, "Okay");
        OA_CHECK(dialogues.screen().empty());
        OA_CHECK(dialogues.take_notice().text == "Profile could not be updated.\nTry again later.");
    }
    for (const auto taken : {ServiceResult::ok, ServiceResult::pending}) {
        Widget panel = open_edit(session, files);
        write(panel, "EMail", "other");
        result = taken;
        dialogues.press(panel, "Okay");
        OA_CHECK(dialogues.screen() == "byprofileeditdialogue");
        OA_CHECK(dialogues.take_notice().text.empty());
        dialogues.dismiss();
    }
    // What was still to be read goes with the session.
    Widget panel = open_edit(session, files);
    write(panel, "EMail", "other");
    result = ServiceResult::failed;
    dialogues.press(panel, "Okay");
    dialogues.bind(&service);
    OA_CHECK(dialogues.take_notice().text.empty());
}

// clang-format off
// Reference cases, generated: set vrrzxqhjmg, 32 cases. Do not edit by hand.
enum AffiliationPressBuffer : int8_t { affiliation_press_dialogue, affiliation_press_notice, affiliation_press_ok, affiliation_press_cancel, affiliation_press_honour, affiliation_press_standing, affiliation_press_box };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AffiliationPressRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AffiliationPressCase {
    const char* name{};
    AffiliationPressRef self{};
    AffiliationPressRef note{};
    uint8_t dialogue_closing{};
    AffiliationPressRef dialogue_cancel{};
    AffiliationPressRef dialogue_ok{};
    AffiliationPressRef dialogue_honour{};
    AffiliationPressRef dialogue_side_place{};
    int32_t dialogue_chosen{};
    int32_t dialogue_rank{};
    AffiliationPressRef notice_pressed{};
    int32_t honour_state{};
    int32_t standing_side{};
    /// Index into affiliation_press_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into affiliation_press_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AffiliationPressCase affiliation_press_cases[] = {
    {"side 0 rank -1 honour", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, -1, {affiliation_press_ok, 0}, 1, 0, 0, 1, 0, 2},
    {"side 0 rank 0 honour", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 0, {affiliation_press_ok, 0}, 1, 0, 1, 1, 2, 2},
    {"side 0 rank 1 honour", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 1, {affiliation_press_ok, 0}, 1, 0, 2, 1, 4, 2},
    {"side 0 rank 2 honour", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 2, {affiliation_press_ok, 0}, 1, 0, 3, 1, 6, 2},
    {"side 0 rank 9 honour", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 9, {affiliation_press_ok, 0}, 1, 0, 4, 1, 8, 2},
    {"side 0 rank -1 terror", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, -1, {affiliation_press_ok, 0}, 2, 0, 5, 1, 10, 2},
    {"side 0 rank 0 terror", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 0, {affiliation_press_ok, 0}, 2, 0, 6, 1, 12, 2},
    {"side 0 rank 1 terror", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 1, {affiliation_press_ok, 0}, 2, 0, 7, 1, 14, 2},
    {"side 0 rank 2 terror", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 2, {affiliation_press_ok, 0}, 2, 0, 8, 1, 16, 2},
    {"side 0 rank 9 terror", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 9, {affiliation_press_ok, 0}, 2, 0, 9, 1, 18, 2},
    {"side 1 rank -1 honour", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, -1, {affiliation_press_ok, 0}, 1, 1, 10, 2, 20, 1},
    {"side 1 rank 0 honour", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 0, {affiliation_press_ok, 0}, 1, 1, 12, 2, 21, 1},
    {"side 1 rank 1 honour", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 1, {affiliation_press_ok, 0}, 1, 1, 14, 2, 22, 1},
    {"side 1 rank 2 honour", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 2, {affiliation_press_ok, 0}, 1, 1, 16, 2, 23, 1},
    {"side 1 rank 9 honour", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 9, {affiliation_press_ok, 0}, 1, 1, 18, 2, 24, 1},
    {"side 1 rank -1 terror", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, -1, {affiliation_press_ok, 0}, 2, 1, 20, 1, 25, 2},
    {"side 1 rank 0 terror", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 0, {affiliation_press_ok, 0}, 2, 1, 21, 1, 27, 2},
    {"side 1 rank 1 terror", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 1, {affiliation_press_ok, 0}, 2, 1, 22, 1, 29, 2},
    {"side 1 rank 2 terror", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 2, {affiliation_press_ok, 0}, 2, 1, 23, 1, 31, 3},
    {"side 1 rank 9 terror", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 9, {affiliation_press_ok, 0}, 2, 1, 24, 1, 34, 3},
    {"side 2 rank -1 honour", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, -1, {affiliation_press_ok, 0}, 1, 2, 25, 1, 37, 2},
    {"side 2 rank 0 honour", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 0, {affiliation_press_ok, 0}, 1, 2, 26, 1, 39, 2},
    {"side 2 rank 1 honour", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 1, {affiliation_press_ok, 0}, 1, 2, 27, 1, 41, 2},
    {"side 2 rank 2 honour", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 2, {affiliation_press_ok, 0}, 1, 2, 28, 1, 43, 3},
    {"side 2 rank 9 honour", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 9, {affiliation_press_ok, 0}, 1, 2, 29, 1, 46, 3},
    {"side 2 rank -1 terror", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, -1, {affiliation_press_ok, 0}, 2, 2, 30, 2, 49, 1},
    {"side 2 rank 0 terror", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 0, {affiliation_press_ok, 0}, 2, 2, 32, 2, 50, 1},
    {"side 2 rank 1 terror", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 1, {affiliation_press_ok, 0}, 2, 2, 34, 2, 51, 1},
    {"side 2 rank 2 terror", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 2, {affiliation_press_ok, 0}, 2, 2, 36, 2, 52, 1},
    {"side 2 rank 9 terror", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 9, {affiliation_press_ok, 0}, 2, 2, 38, 2, 53, 1},
    {"cancel", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 5, {affiliation_press_cancel, 0}, 2, 1, 40, 1, 54, 0},
    {"a radio button", {affiliation_press_dialogue, 0}, {affiliation_press_notice, 0}, 0u, {affiliation_press_cancel, 0}, {affiliation_press_ok, 0}, {affiliation_press_honour, 0}, {affiliation_press_standing, 0}, 0, 5, {affiliation_press_honour, 0}, 1, 2, 41, 0, 54, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AffiliationPressChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AffiliationPressChange affiliation_press_changes[] = {
    {affiliation_press_dialogue, 182, 0x01},
    {affiliation_press_dialogue, 182, 0x01},
    {affiliation_press_dialogue, 182, 0x01},
    {affiliation_press_dialogue, 182, 0x01},
    {affiliation_press_dialogue, 182, 0x01},
    {affiliation_press_dialogue, 182, 0x02},
    {affiliation_press_dialogue, 182, 0x02},
    {affiliation_press_dialogue, 182, 0x02},
    {affiliation_press_dialogue, 182, 0x02},
    {affiliation_press_dialogue, 182, 0x02},
    {affiliation_press_dialogue, 23, 0x01},
    {affiliation_press_dialogue, 182, 0x01},
    {affiliation_press_dialogue, 23, 0x01},
    {affiliation_press_dialogue, 182, 0x01},
    {affiliation_press_dialogue, 23, 0x01},
    {affiliation_press_dialogue, 182, 0x01},
    {affiliation_press_dialogue, 23, 0x01},
    {affiliation_press_dialogue, 182, 0x01},
    {affiliation_press_dialogue, 23, 0x01},
    {affiliation_press_dialogue, 182, 0x01},
    {affiliation_press_dialogue, 182, 0x02},
    {affiliation_press_dialogue, 182, 0x02},
    {affiliation_press_dialogue, 182, 0x02},
    {affiliation_press_dialogue, 182, 0x02},
    {affiliation_press_dialogue, 182, 0x02},
    {affiliation_press_dialogue, 182, 0x01},
    {affiliation_press_dialogue, 182, 0x01},
    {affiliation_press_dialogue, 182, 0x01},
    {affiliation_press_dialogue, 182, 0x01},
    {affiliation_press_dialogue, 182, 0x01},
    {affiliation_press_dialogue, 23, 0x01},
    {affiliation_press_dialogue, 182, 0x02},
    {affiliation_press_dialogue, 23, 0x01},
    {affiliation_press_dialogue, 182, 0x02},
    {affiliation_press_dialogue, 23, 0x01},
    {affiliation_press_dialogue, 182, 0x02},
    {affiliation_press_dialogue, 23, 0x01},
    {affiliation_press_dialogue, 182, 0x02},
    {affiliation_press_dialogue, 23, 0x01},
    {affiliation_press_dialogue, 182, 0x02},
    {affiliation_press_dialogue, 23, 0x01},
};
enum AffiliationPressCalled : uint8_t { affiliation_press_calls_set_face, affiliation_press_calls_send, affiliation_press_calls_allocate, affiliation_press_calls_show_box };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AffiliationPressCall {
    AffiliationPressCalled called{};
    uint8_t argument_count{};
    AffiliationPressRef arguments[6]{};
    AffiliationPressRef result{};
};
inline constexpr AffiliationPressCall affiliation_press_calls[] = {
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_send, 0, {}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_send, 0, {}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_send, 0, {}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_send, 0, {}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_send, 0, {}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_send, 0, {}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_send, 0, {}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_send, 0, {}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_send, 0, {}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_send, 0, {}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_send, 0, {}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_send, 0, {}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_send, 0, {}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_allocate, 1, {{-1, 135}}, {affiliation_press_box, 0}},
    {affiliation_press_calls_show_box, 6, {{affiliation_press_box, 0}, {-3, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_allocate, 1, {{-1, 135}}, {affiliation_press_box, 0}},
    {affiliation_press_calls_show_box, 6, {{affiliation_press_box, 0}, {-3, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_send, 0, {}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_send, 0, {}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_send, 0, {}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_allocate, 1, {{-1, 135}}, {affiliation_press_box, 0}},
    {affiliation_press_calls_show_box, 6, {{affiliation_press_box, 0}, {-3, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_allocate, 1, {{-1, 135}}, {affiliation_press_box, 0}},
    {affiliation_press_calls_show_box, 6, {{affiliation_press_box, 0}, {-3, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
    {affiliation_press_calls_set_face, 2, {{affiliation_press_ok, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases vrrzxqhjmg.
// clang-format on

constexpr const char* kSideScreen = "byeditaffiliationdialogue";
constexpr const char* kRankCost =
    "Changing affiliations will cost you a rank. Press Ok to continue.";
constexpr const char* kSideChanged = "Affiliation changed successfully.";
constexpr const char* kSideKept = "Affiliation could not be changed.\nTry again later.";

Widget side_panel() {
    Widget panel = panel_of(
        {{"Honor", Kind::radio_button},
         {"Terror", Kind::radio_button},
         {"Ok", Kind::button},
         {"Cancel", Kind::button}}
    );
    constexpr int32_t faces = 3;
    for (auto& child : panel.children) {
        child.state = 2;
        child.state_count = faces;
    }
    return panel;
}

/// The sides asked for, and those the dialogue's owner is told of.
struct Sides {
    oa::boneyards::ServiceResult result{oa::boneyards::ServiceResult::pending};
    std::vector<int32_t> asked{}, changed{};

    static void note(void* context, int32_t side) {
        static_cast<Sides*>(context)->changed.push_back(side);
    }
};

/// Binds the dialogues to a service that only keeps the sides asked for.
BoneyardsService side_service(Sides& sides) {
    BoneyardsService service{};
    service.user = &sides;
    service.set_affiliation = [](void* user, int32_t side) {
        auto& self = *static_cast<Sides*>(user);
        self.asked.push_back(side);
        return self.result;
    };
    return service;
}

/// What Ok does with each side and rank: closes, asks the server, or warns
/// first, as the recorded cases do.
void check_side_presses(const oa::AssetStore& files) {
    // Where the recorded dialogue keeps that it closes, and the side chosen.
    constexpr uint32_t closing_byte = 23;
    constexpr uint32_t chosen_byte = 182;
    for (const auto& c : affiliation_press_cases) {
        Sides sides;
        const BoneyardsService service = side_service(sides);
        ProfileDialogues dialogues;
        dialogues.bind(&service);
        dialogues.set_player(1);
        Widget panel = side_panel();
        OA_CHECK(dialogues.choose_side({c.standing_side, c.dialogue_rank, 0}, Sides::note, &sides));
        OA_CHECK(dialogues.screen() == kSideScreen && dialogues.holds(kSideScreen));
        dialogues.opened(panel, files);
        OA_CHECK(control(panel, "Honor").state == 1 && control(panel, "Terror").state == 2);
        control(panel, "Honor").state = c.honour_state;
        control(panel, "Terror").state = c.honour_state == 1 ? 2 : 1;
        dialogues.press(
            panel,
            c.notice_pressed.buffer == affiliation_press_ok       ? "Ok"
            : c.notice_pressed.buffer == affiliation_press_cancel ? "Cancel"
                                                                  : "Honor"
        );

        int32_t chosen = 0;
        bool closes = false;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = affiliation_press_changes[c.first_change + i];
            if (change.offset == chosen_byte)
                chosen = change.value;
            closes = closes || change.offset == closing_byte;
        }
        bool greys = false, sends = false, warns = false;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto called = affiliation_press_calls[c.first_call + i].called;
            greys = greys || called == affiliation_press_calls_set_face;
            sends = sends || called == affiliation_press_calls_send;
            warns = warns || called == affiliation_press_calls_show_box;
        }
        const std::vector<int32_t> wanted{chosen};
        const auto notice = dialogues.take_notice();
        const bool same =
            dialogues.screen().empty() == closes && dialogues.holds(kSideScreen) != closes &&
            (control(panel, "Ok").state == 0) == greys &&
            (sends ? sides.asked == wanted : sides.asked.empty()) && notice.goes_on == warns &&
            !notice.asks && notice.text == (warns ? kRankCost : "");
        if (!same)
            std::fprintf(stderr, "side press: %s\n", c.name);
        OA_CHECK(same);
        if (warns) {
            dialogues.agree();
            OA_CHECK(sides.asked == wanted && dialogues.screen() == kSideScreen);
        }
        OA_CHECK(sides.changed.empty());
    }
}

/// What becomes of a side asked for: the server's answer, or a request that
/// does not go out, closes the dialogue, and only a change reaches its owner.
void check_side_answers(const oa::AssetStore& files) {
    constexpr struct {
        const char* command;
        const char* key;
        const char* value;
        const char* told; ///< null when the dialogue stays as it is
    } answers[] = {
        {"set_affiliation_conf", "result", "0", kSideChanged},
        {"set_affiliation_conf", "result", "1", kSideKept},
        {"set_affiliation_conf", "reason", "0", kSideKept},
        {"house_member_info_set_conf", "result", "0", nullptr},
    };

    Sides sides;
    const BoneyardsService service = side_service(sides);
    ProfileDialogues dialogues;
    OA_CHECK(!dialogues.choose_side({}, Sides::note, &sides));
    dialogues.bind(&service);
    OA_CHECK(!dialogues.choose_side({}, Sides::note, &sides) && dialogues.screen().empty());
    dialogues.set_player(1);
    const auto choose_terror = [&] {
        Widget panel = side_panel();
        OA_CHECK(dialogues.choose_side({}, Sides::note, &sides));
        dialogues.opened(panel, files);
        control(panel, "Honor").state = 2;
        dialogues.press(panel, "Ok");
    };
    for (const auto& answer : answers) {
        HouseReply reply{};
        std::snprintf(reply.command, sizeof reply.command, "%s", answer.command);
        std::snprintf(reply.fields[0].key, sizeof reply.fields[0].key, "%s", answer.key);
        std::snprintf(reply.fields[0].value, sizeof reply.fields[0].value, "%s", answer.value);
        reply.field_count = 1;
        sides.changed.clear();
        choose_terror();
        dialogues.take(reply);
        OA_CHECK(dialogues.screen().empty() == (answer.told != nullptr));
        OA_CHECK(dialogues.take_notice().text == (answer.told != nullptr ? answer.told : ""));
        const bool changed = answer.told == kSideChanged;
        OA_CHECK(sides.changed == (changed ? std::vector<int32_t>{2} : std::vector<int32_t>{}));

        // The answer to a dialogue closed since says nothing.
        sides.changed.clear();
        choose_terror();
        dialogues.dismiss();
        dialogues.take(reply);
        OA_CHECK(dialogues.take_notice().text.empty() && sides.changed.empty());
    }
    for (const auto refused :
         {oa::boneyards::ServiceResult::not_connected, oa::boneyards::ServiceResult::failed}) {
        sides.result = refused;
        choose_terror();
        OA_CHECK(dialogues.screen().empty() && dialogues.take_notice().text == kSideKept);
        OA_CHECK(sides.changed.empty());
    }
}

/// Outside a house the affiliation button asks for a side. The profile knows
/// the one the server has changed it to.
void check_no_house(const oa::AssetStore& files) {
    Session session;
    auto& dialogues = session.dialogues;
    Widget panel = open_edit(session, files);
    dialogues.press(panel, "EditAffiliation");
    OA_CHECK(dialogues.take_notice().asks);
    dialogues.dismiss();
    dialogues.set_player(7);
    panel = edit_panel();
    OA_CHECK(dialogues.edit());
    dialogues.opened(panel, files);
    session.pump(3);
    OA_CHECK(dialogues.refresh(panel, files));
    OA_CHECK(control(panel, "EditAffiliation").state == 2);
    // User 7 is of terror and has a rank to lose.
    dialogues.press(panel, "EditAffiliation");
    OA_CHECK(dialogues.take_notice().text.empty());
    OA_CHECK(dialogues.screen() == kSideScreen && dialogues.holds("byprofileeditdialogue"));
    Widget sides = side_panel();
    dialogues.opened(sides, files);
    dialogues.press(sides, "Ok");
    OA_CHECK(dialogues.take_notice().text == kRankCost && session.side_requests().empty());
    dialogues.agree();
    session.pump(3);
    const auto sent = session.side_requests();
    OA_CHECK(
        sent.size() == 1 &&
        sent.front() == "{[UserManager<I:affiliation=1><S:command=set_affiliation>]}"
    );
    OA_CHECK(dialogues.take_notice().text == kSideChanged);
    OA_CHECK(dialogues.screen() == "byprofileeditdialogue");

    dialogues.press(panel, "EditAffiliation");
    dialogues.opened(sides, files);
    control(sides, "Ok").state = 2;
    dialogues.press(sides, "Ok");
    OA_CHECK(dialogues.screen() == "byprofileeditdialogue");
    OA_CHECK(dialogues.take_notice().text.empty() && session.side_requests().size() == 1);
}

/// A panel without the dialogue's controls is left as it is.
void check_bare_panel(const oa::AssetStore& files) {
    Session session;
    auto& dialogues = session.dialogues;
    Widget bare;
    OA_CHECK(dialogues.view(7));
    dialogues.opened(bare, files);
    session.pump(3);
    OA_CHECK(dialogues.refresh(bare, files));
    dialogues.dismiss();
    OA_CHECK(dialogues.edit());
    dialogues.opened(bare, files);
    session.pump(3);
    OA_CHECK(dialogues.refresh(bare, files) && bare.children.empty());
    // A title without a face showing takes no text.
    Widget panel = panel_of({{"PlayerName", Kind::static_widget}});
    control(panel, "PlayerName").state = -1;
    dialogues.dismiss();
    OA_CHECK(dialogues.view(7));
    session.pump(3);
    OA_CHECK(dialogues.refresh(panel, files));
    OA_CHECK(control(panel, "PlayerName").texts.at(0).text.text.empty());
}

/// The registration opens over the profile, hides the password, and sends it.
void check_registration(const oa::AssetStore& files) {
    Session session;
    auto& dialogues = session.dialogues;
    const auto open = [&](Widget& under) {
        Widget panel = registration_panel();
        dialogues.press(under, "EditReg");
        OA_CHECK(dialogues.screen() == "byeditregistrationdialogue");
        dialogues.opened(panel, files);
        session.pump(2);
        OA_CHECK(dialogues.refresh(panel, files));
        return panel;
    };
    Widget profile = open_edit(session, files);
    Widget panel = open(profile);
    OA_CHECK(control(panel, "ChangeEmail").edit_text.text == "check@alpha.example");
    OA_CHECK(control(panel, "ChangePassword").edit_text.text.empty());
    OA_CHECK(dialogues.masked("ChangePassword") && !dialogues.masked("ChangeEmail"));
    OA_CHECK(dialogues.text_limit("ChangePassword") == 0x3ff);

    // Nothing changed: back to the profile, nothing sent.
    dialogues.press(panel, "Okay");
    OA_CHECK(dialogues.screen() == "byprofileeditdialogue" && session.changes().empty());

    panel = open(profile);
    write(panel, "ChangePassword", "oak door");
    dialogues.press(panel, "Okay");
    session.pump(3);
    OA_CHECK(session.changes().size() == 1);
    OA_CHECK(
        change_fields(session.changes().at(0)) ==
        "<S:EMAIL=check@alpha.example><S:PASSWORD=oak door>"
    );
    OA_CHECK(dialogues.screen() == "byprofileeditdialogue");
    OA_CHECK(dialogues.take_notice().text == "Registration updated successfully.");

    panel = open(profile);
    write(panel, "ChangeEmail", "new@alpha.example");
    dialogues.press(panel, "Okay");
    session.pump(3);
    OA_CHECK(session.changes().size() == 2);
    OA_CHECK(change_fields(session.changes().at(1)) == "<S:EMAIL=new@alpha.example>");
    OA_CHECK(
        dialogues.take_notice().text == "Registration could not be updated.\nTry again later."
    );

    // Opened again, it waits for the server's answer as it did the first time,
    // even when the last one came and was never shown.
    dialogues.press(profile, "EditReg");
    session.pump(2);
    dialogues.dismiss();
    dialogues.press(profile, "EditReg");
    OA_CHECK(!dialogues.refresh(panel, files));
    write(panel, "ChangeEmail", "early@alpha.example");
    dialogues.press(panel, "Okay");
    session.pump(3);
    OA_CHECK(dialogues.screen() == "byprofileeditdialogue" && session.changes().size() == 2);
    dialogues.press(profile, "Cancel");
    OA_CHECK(dialogues.screen().empty());
}

/// Without a session nothing opens, and a session that ends closes what is open.
void check_unbound() {
    ProfileDialogues alone;
    // None of its own dialogues is open. Another's screen is not its to close.
    for (const char* own :
         {"byviewprofiledialogue", "byprofileeditdialogue", "byeditregistrationdialogue"})
        OA_CHECK(!alone.holds(own));
    OA_CHECK(alone.holds("bywarconsole"));
    OA_CHECK(!alone.view(7) && !alone.edit() && alone.screen().empty());
    Session session;
    OA_CHECK(session.dialogues.view(7));
    OA_CHECK(session.dialogues.screen() == "byviewprofiledialogue");
    session.dialogues.bind(nullptr);
    OA_CHECK(session.dialogues.screen().empty() && !session.dialogues.edit());
    session.pump(3);
    session.dialogues.bind(&session.service);
    // Nobody is logged in on this one yet.
    OA_CHECK(!session.dialogues.edit() && !session.dialogues.view(7));
}

using Samples = std::vector<uint16_t>;

/// Copies both halves of the page in view.
std::pair<Samples, Samples>
page_samples(std::span<const oa::kingdoms::ui::screens_multiplayer::DialoguePicture> pictures) {
    OA_CHECK(pictures.size() == 2);
    if (pictures.size() != 2)
        return {};
    OA_CHECK(pictures[0].control == "HTML_Left" && pictures[0].width == 256);
    OA_CHECK(pictures[1].control == "HTML_Right" && pictures[1].width == 64);
    return {
        Samples(pictures[0].samples.begin(), pictures[0].samples.end()),
        Samples(pictures[1].samples.begin(), pictures[1].samples.end())
    };
}

/// Draws a Crusades rank's picture as the game's screen holds it: opaque
/// samples carry the top bit, which the page adds as it is copied out.
Samples rank_icon(const oa::AssetStore& files, const char* param) {
    Samples icon(11 * 11);
    by::draw_rank(files, "metarank", param, icon.data(), 11, 11);
    for (uint16_t& sample : icon)
        if (sample != 0x7c1f)
            sample |= 0x8000;
    return icon;
}

/// A rank list without the sequence, or with nothing in it, draws no picture.
void check_empty_rank_lists(const fs::path& scratch) {
    const fs::path root = scratch / "lists";
    const fs::path list = root / "anims" / "bymetaplayer" / "BYMetaPlayer.tsf";
    fs::create_directories(list.parent_path());
    for (const char* text :
         {"[Other]\n{\n[Frame0]\n{\n[Layer0]\n{\nFilename = a.png;\n}\n}\n}\n",
          "[BYPlayerMetaRankIcons]\n{\nLooping = 0;\n}\n"}) {
        std::ofstream(list, std::ios::binary) << text;
        oa::AssetStore files(root);
        files.discover(oa::kingdoms_discovery_plan());
        OA_CHECK(files.read_if_present(
            "anims/bymetaplayer/BYMetaPlayer.tsf", oa::LoosePolicy::prefer_loose
        ));
        Samples icon(4);
        by::draw_rank(files, "metarank", "1 1", icon.data(), 2, 2);
        OA_CHECK((icon == Samples{0x7c1f, 0x7c1f, 0x7c1f, 0x7c1f}));
    }
}

/// Returns a GIF of three pixels in a row.
std::string green_gif() {
    // Three pixels in a row of a red and green table: green, red, green.
    return std::string("GIF89a\x03\x00\x01\x00\x80\x00\x00", 13) +
           std::string("\xff\x00\x00\x00\xff\x00", 6) +
           std::string(",\x00\x00\x00\x00\x03\x00\x01\x00\x00", 10) +
           std::string("\x02\x03\x0c\x52\x00\x00;", 7);
}

/// Tells whether that picture is among a page's samples.
bool has_green_gif(const Samples& page) {
    const Samples pixels{0x83e0, 0xfc00, 0x83e0};
    return !std::ranges::search(page, pixels).empty();
}

/// A GIF is drawn from its own colours, and a picture no reader exists for is
/// a pattern of the size the page gives it.
void check_page_pictures(const fs::path& scratch) {
    const fs::path root = scratch / "pictures";
    fs::create_directories(root);
    const std::string gif = green_gif();
    std::ofstream(root / "green.gif", std::ios::binary) << gif;
    std::ofstream(root / "old.tga", std::ios::binary) << "none";
    // A picture's last row stands below its line, so another line follows.
    std::ofstream(root / "gif.htm", std::ios::binary)
        << "<BODY><IMG SRC=\"green.gif\"><BR>x</BODY>";
    std::ofstream(root / "tga.htm", std::ios::binary)
        << "<BODY><IMG SRC=\"old.tga\" WIDTH=20 HEIGHT=10></BODY>";
    const oa::AssetStore files(root);
    const auto drawn = [&](const char* name) {
        by::ProfilePage page(name);
        page.set_font_folder(OA_FONTS_DIR);
        page.load(files, {});
        return page_samples(page.pictures()).first;
    };
    const Samples shown = drawn("gif.htm");
    OA_CHECK(has_green_gif(shown));
    const Samples pattern = drawn("tga.htm");
    OA_CHECK(std::ranges::count(pattern, 0x7c1f) == std::ssize(pattern) - 20 * 10);
    const auto top = std::ranges::find_if(pattern, [](uint16_t at) { return at != 0x7c1f; });
    for (std::ptrdiff_t row = 0; row < 10 && std::ranges::distance(top, pattern.end()) > 10 * 256;
         ++row)
        OA_CHECK(std::ranges::count(top + row * 256, top + row * 256 + 20, 0x7c1f) == 0);
}

/// A page given as text: its links are found where they are drawn, moved with
/// the page, and a picture that is not installed is named and taken later.
void check_given_page(const fs::path& scratch) {
    const fs::path root = scratch / "given";
    fs::create_directories(root);
    std::ofstream(root / "fetched.tmp", std::ios::binary) << green_gif();
    std::ofstream(root / "plain.htm", std::ios::binary) << "<BODY>plain</BODY>";
    const oa::AssetStore files(root);
    std::string text = "<BODY><A HREF=\"one.htm\">ONE ONE ONE</A><BR>"
                       "<IMG SRC=\"#Remote#/far.gif\"><BR>";
    for (int line = 0; line < 30; ++line)
        text += "line<BR>";
    text += "<A HREF=\"two.htm\">TWO TWO TWO</A></BODY>";

    by::ProfilePage page("plain.htm");
    page.set_font_folder(OA_FONTS_DIR);
    page.load(files, {});
    const Samples plain = page_samples(page.pictures()).first;
    OA_CHECK(page.missing_pictures().empty() && page.link_at(20, 5).empty());

    page.set_text(text);
    page.load(files, {});
    // The links under a column of the view, each once, from its top.
    const auto links = [&] {
        std::vector<std::string> found;
        for (int32_t y = 0; y < 170; ++y)
            if (const auto link = page.link_at(20, y);
                !link.empty() && (found.empty() || found.back() != link))
                found.push_back(link);
        return found;
    };
    OA_CHECK(links() == std::vector<std::string>{"one.htm"});
    const std::string picture = "#Remote#/far.gif";
    OA_CHECK(page.missing_pictures() == std::vector<std::string>{picture});
    OA_CHECK(!has_green_gif(page_samples(page.pictures()).first));
    page.take_picture(picture, oa::platform::path_to_utf8(root / "fetched.tmp"));
    OA_CHECK(has_green_gif(page_samples(page.pictures()).first));
    OA_CHECK(page.missing_pictures().empty() && fs::exists(root / "fetched.tmp"));

    OA_CHECK(page.last() > 0);
    page.scroll_to(page.last());
    OA_CHECK(links() == std::vector<std::string>{"two.htm"});

    // Another file takes the text's place.
    page.set_file("plain.htm");
    page.load(files, {});
    OA_CHECK(page_samples(page.pictures()).first == plain);
}

/// The page the dialogue shows for other screens, and a viewed profile, each
/// keep their title, fields and pictures from the other.
void check_other_pages(const fs::path& scratch) {
    constexpr const char* page_file = "Boneyards/Profile/land.htm";
    const fs::path root = scratch / "pages";
    fs::create_directories((root / kPagePath).parent_path());
    fs::create_directories((root / page_file).parent_path());
    std::ofstream(root / kPagePath, std::ios::binary)
        << "<BODY><B><$LOGINNAME|nobody$> <$LAND|noland$></B>"
           "<game_render type=rank param=3 height=11 width=11></BODY>";
    std::ofstream(root / page_file, std::ios::binary)
        << "<BODY><$LAND|noland$> <$NEWS|nonews$> <$LOGINNAME|nobody$> <$READ|unread$>"
           "<game_render type=rank param=3 height=11 width=11></BODY>";
    const oa::AssetStore files(root);
    // Every page takes its fonts from the one that opened them last, so this
    // one stays open, and has all it needs before the dialogue opens its own.
    by::ProfilePage expected;
    expected.set_font_folder(OA_FONTS_DIR);
    const auto looks = [&](const char* file, const by::PageFields& fields) {
        expected.set_file(file);
        expected.load(files, fields);
        return page_samples(expected.pictures());
    };
    // A page that names no supplier draws the rank, which the compares expect.
    // Both pages are drawn here. A later load would open a new face on the
    // dialogue's library, which is already closed when this page is destroyed.
    (void)looks(kPagePath, {});
    (void)looks(page_file, {});

    ProfileDialogues closed;
    OA_CHECK(!closed.view_page({.file = page_file}) && closed.screen().empty());

    Session session;
    auto& dialogues = session.dialogues;
    Widget panel = panel_of({{"PlayerName", Kind::static_widget}});
    const auto title = [&] { return control(panel, "PlayerName").texts.at(0).text.text; };
    const auto shown = [&] { return page_samples(dialogues.pictures()); };
    OA_CHECK(!dialogues.view_page({}) && dialogues.screen().empty());

    // The page opens with what is known, and the files' part of it.
    by::PageRequest request;
    request.file = page_file;
    request.heading = "Overview";
    request.fields = {{"LAND", "Altus"}};
    request.complete = [](const oa::AssetStore& store, by::PageFields& fields) {
        OA_CHECK(store.read_if_present(page_file).has_value());
        fields["READ"] = fields.contains("NEWS") ? "again" : "first";
    };
    OA_CHECK(dialogues.view_page(request));
    OA_CHECK(dialogues.screen() == "byviewprofiledialogue");
    dialogues.opened(panel, files);
    OA_CHECK(title() == "Overview");
    OA_CHECK(shown() == looks(page_file, {{"LAND", "Altus"}, {"READ", "first"}}));
    OA_CHECK(!dialogues.refresh(panel, files));
    dialogues.add_page_fields({});
    OA_CHECK(!dialogues.refresh(panel, files));

    // News for it is shown once, and new texts replace the old.
    dialogues.add_page_fields({{"NEWS", "won"}, {"LAND", "Estoril"}});
    OA_CHECK(dialogues.refresh(panel, files) && !dialogues.refresh(panel, files));
    OA_CHECK(title() == "Overview");
    OA_CHECK(
        shown() == looks(page_file, {{"LAND", "Estoril"}, {"NEWS", "won"}, {"READ", "again"}})
    );

    // A profile opened in its place takes nothing from it or for it.
    OA_CHECK(dialogues.view(7));
    dialogues.opened(panel, files);
    OA_CHECK(shown() == looks(kPagePath, {}));
    dialogues.add_page_fields({{"LAND", "Kandra"}});
    OA_CHECK(!dialogues.refresh(panel, files));
    session.pump(3);
    OA_CHECK(dialogues.refresh(panel, files));
    OA_CHECK(title() == "Ghost_Commander's Profile");
    OA_CHECK(shown() == looks(kPagePath, {{"LOGINNAME", "Ghost_Commander"}}));

    // The answer about a player does not reach a page opened meanwhile.
    OA_CHECK(dialogues.view(1));
    dialogues.opened(panel, files);
    OA_CHECK(dialogues.view_page({.file = page_file, .heading = "Territory Details"}));
    dialogues.opened(panel, files);
    session.pump(3);
    OA_CHECK(!dialogues.refresh(panel, files));
    OA_CHECK(title() == "Territory Details" && shown() == looks(page_file, {}));

    // A closed page takes no news.
    dialogues.press(panel, "Okay");
    OA_CHECK(dialogues.screen().empty());
    dialogues.add_page_fields({{"NEWS", "lost"}});
    OA_CHECK(dialogues.view_page({.file = page_file}));
    dialogues.opened(panel, files);
    OA_CHECK(shown() == looks(page_file, {}) && !dialogues.refresh(panel, files));
}

/// Counts a picture's places on the page in view, whose halves stand side by side.
int count_icon(const std::pair<Samples, Samples>& view, const Samples& icon) {
    const auto sample = [&](std::size_t x, std::size_t y) {
        return x < 256 ? view.first[y * 256 + x] : view.second[y * 64 + x - 256];
    };
    const std::size_t rows = view.first.size() / 256;
    int count = 0;
    for (std::size_t y = 0; y + 11 <= rows; ++y)
        for (std::size_t x = 0; x + 11 <= 320; ++x) {
            bool same = true;
            for (std::size_t at = 0; same && at < icon.size(); ++at)
                same = sample(x + at % 11, y + at / 11) == icon[at];
            count += same ? 1 : 0;
        }
    return count;
}

/// Replaces a page's field with the text a player should read.
void put(std::string& page, std::string_view field, std::string_view text) {
    const auto at = page.find(std::string("<$") + std::string(field) + "|");
    OA_CHECK(at != std::string::npos);
    if (at != std::string::npos)
        page.replace(at, page.find("$>", at) + 2 - at, text);
}

/// Leaves every field not filled at its own default, the text after the bar.
void leave_defaults(std::string& page) {
    for (auto at = page.find("<$"); at != std::string::npos; at = page.find("<$", at)) {
        const auto bar = page.find('|', at);
        const auto end = page.find("$>", at);
        page.replace(at, end + 2 - at, page.substr(bar + 1, end - bar - 1));
    }
}

/// The installed page shows each field of the recorded profile where it belongs.
void check_view(const fs::path& game, const fs::path& scratch) {
    oa::AssetStore files(game);
    files.discover(oa::kingdoms_discovery_plan());
    const auto installed = files.read_if_present(kPagePath, oa::LoosePolicy::prefer_loose);
    OA_CHECK(installed.has_value());
    if (!installed)
        return;
    const std::string markup(
        reinterpret_cast<const char*>(installed->bytes.data()), installed->bytes.size()
    );
    // The same page with its fields typed in, read in place of the installed one.
    const auto typed = [&](const char* folder, const std::string& page) {
        const fs::path root = scratch / folder;
        fs::create_directories((root / kPagePath).parent_path());
        std::ofstream(root / kPagePath, std::ios::binary) << page;
        oa::AssetStore store(std::vector<fs::path>{root, game});
        store.discover(oa::kingdoms_discovery_plan());
        return store;
    };
    std::string waiting = markup;
    leave_defaults(waiting);
    std::string filled = markup;
    for (const auto& [field, text] : std::initializer_list<std::pair<const char*, const char*>>{
             {"VISITCOUNT", "212"},
             {"BONETIME", "3600"},
             {"PAGEIGNORE", "Yes"},
             {"DISCONNECTS", "3"},
             {"CONTACTINFO", "ghost@alpha.example"},
             {"BIOBOX", "Holds the north road"},
             {"CRUSADES_JOINDATE", "12 May 2000"},
             {"CRUSADES_RANK_TITLE", "Reaver"},
             {"CRUSADES_ALLEGIANCE", "2"},
             {"CRUSADES_RANK", "3"},
             {"5_1or2_GC", "41"},
             {"5_1or2_WS", "30"},
             {"5_1or2_LS", "11"},
             {"5_1or2_FWP", "73%"},
             {"5_1or2_LGR", "Veruna"},
             {"4_1_USERSCORE", "1640"},
             {"4_1_WS", "9"},
             {"4_1_LS", "0"},
             {"1_0_WS", "5"}
         })
        put(filled, field, text);
    leave_defaults(filled);

    Session session;
    auto& dialogues = session.dialogues;
    Widget panel = panel_of({{"PlayerName", Kind::static_widget}});
    OA_CHECK(dialogues.view(7));
    dialogues.opened(panel, files);
    by::ProfilePage expected;
    expected.set_font_folder(OA_FONTS_DIR);
    const oa::AssetStore before = typed("before", waiting);
    expected.load(before, {});
    OA_CHECK(page_samples(dialogues.pictures()) == page_samples(expected.pictures()));
    OA_CHECK(!dialogues.refresh(panel, files));

    session.pump(3);
    OA_CHECK(dialogues.refresh(panel, files));
    OA_CHECK(!dialogues.refresh(panel, files));
    OA_CHECK(control(panel, "PlayerName").texts.at(0).text.text == "Ghost_Commander's Profile");
    const oa::AssetStore after = typed("after", filled);
    expected.load(after, {});
    const auto scroll = dialogues.scroll();
    OA_CHECK(scroll.slider == "HTMLSlider" && scroll.position == 0);
    OA_CHECK(scroll.last == expected.last() && scroll.last > 300);
    // Three rows a step, so every row of the page passes through the view.
    const auto step = [&](int32_t position) {
        dialogues.scroll_to(position);
        expected.scroll_to(position);
        OA_CHECK(page_samples(dialogues.pictures()) == page_samples(expected.pictures()));
    };
    const Samples icon = rank_icon(files, "2 3");
    int icons = 0;
    std::size_t rows_seen = 0;
    for (int32_t position = 0; position < scroll.last; position += 20) {
        step(position);
        const auto view = page_samples(dialogues.pictures());
        icons += count_icon(view, icon);
        for (std::size_t at = 0; at < view.first.size(); ++at)
            if (view.first[at] != 0x7c1f)
                rows_seen = std::max(rows_seen, at / 256 + 1);
    }
    OA_CHECK(icons > 0);
    // The page shows through a window of 170 rows.
    OA_CHECK(rows_seen == 170);
    step(scroll.last);
    const auto bottom = page_samples(dialogues.pictures());
    step(scroll.last + 50);
    OA_CHECK(page_samples(dialogues.pictures()) == bottom);
    step(-4);
    OA_CHECK(dialogues.scroll().position == 0);
    OA_CHECK(page_samples(dialogues.pictures()) != bottom);
    dialogues.press(panel, "Okay");
    OA_CHECK(dialogues.screen().empty() && dialogues.pictures().empty());

    // The next player's page keeps nothing of the last one's.
    std::string own = markup;
    put(own, "PAGEIGNORE", "Yes");
    put(own, "CONTACTINFO", "find me in Athri Cay");
    put(own, "BIOBOX", "Keeper of the gate");
    leave_defaults(own);
    OA_CHECK(dialogues.view(1));
    dialogues.opened(panel, files);
    session.pump(3);
    OA_CHECK(dialogues.refresh(panel, files));
    OA_CHECK(control(panel, "PlayerName").texts.at(0).text.text == "oa_check's Profile");
    const oa::AssetStore other = typed("other", own);
    expected.load(other, {});
    for (int32_t position = 0; position < expected.last(); position += 20)
        step(position);
}

namespace mp = oa::kingdoms::ui::screens_multiplayer;

constexpr char kEnter = 13;
constexpr char kEscape = 27;
constexpr char kTab = 9;
constexpr char kBackspace = 8;

/// The multiplayer screens over the War Room, with the recorded session's dialogues.
struct Room {
    Session session{};
    mp::Screens screens;

    explicit Room(oa::AssetStore& files) : screens(files, settings(session.dialogues)) {
        OA_CHECK(screens.open("selectgame"));
        OA_CHECK(press("Boneyards") == mp::Action::online);
        OA_CHECK(screens.current() == "byupdateconsole" && screens.in_war_room());
        OA_CHECK(!screens.update() || screens.current() == "byupdateconsole");
    }

    static mp::Session settings(ProfileDialogues& dialogues) {
        mp::Session result;
        result.context = &dialogues;
        result.connected = [](void*) { return true; };
        result.war_room_dialogue = [](void* context) -> mp::WarRoomDialogue* {
            return static_cast<ProfileDialogues*>(context);
        };
        return result;
    }

    [[nodiscard]] std::size_t place(std::string_view name) const {
        for (std::size_t i = 0; i < screens.controls().size(); ++i)
            if (screens.controls()[i].name.text == name)
                return i;
        std::fprintf(stderr, "no control %s\n", std::string(name).c_str());
        OA_CHECK(false);
        return 0;
    }

    [[nodiscard]] const Widget& at(std::string_view name) const {
        return screens.controls()[place(name)];
    }

    mp::Action press(std::string_view name) { return screens.activate(place(name)); }

    void type(std::string_view text) {
        for (const char c : text)
            OA_CHECK(screens.key(c) == mp::Action::none);
    }

    /// Delivers the server's answers and lets the screens follow them.
    void answer() {
        session.pump(3);
        OA_CHECK(screens.update());
    }

    /// Shows one of the dialogues with its profile in it.
    void show(std::string_view screen) {
        if (screen == "byviewprofiledialogue")
            OA_CHECK(session.dialogues.view(7));
        else
            OA_CHECK(session.dialogues.edit());
        OA_CHECK(screens.update());
        answer();
        if (screen == "byeditregistrationdialogue") {
            OA_CHECK(press("EditReg") == mp::Action::none);
            answer();
        }
        OA_CHECK(screens.current() == screen && screens.in_war_room());
    }

    /// Closes whatever is open over the console.
    void home() {
        for (int i = 0; i < 4 && screens.current() != "byupdateconsole"; ++i)
            OA_CHECK(screens.key(kEscape) == mp::Action::none);
        OA_CHECK(screens.current() == "byupdateconsole");
    }
};

/// Every control of the three dialogues leads where it should.
void check_navigation(oa::AssetStore& files) {
    struct Dialogue {
        const char* screen;
        std::size_t controls;
        const char* after_okay;
    };

    constexpr Dialogue dialogues[] = {
        {"byviewprofiledialogue", 9, "byupdateconsole"},
        {"byprofileeditdialogue", 13, "byupdateconsole"},
        {"byeditregistrationdialogue", 7, "byprofileeditdialogue"},
    };
    Room room(files);
    for (const auto& dialogue : dialogues) {
        for (std::size_t i = 0; i < dialogue.controls; ++i) {
            room.show(dialogue.screen);
            OA_CHECK(room.screens.controls().size() == dialogue.controls);
            const Widget before = room.screens.controls()[i];
            const std::string& name = before.name.text;
            std::string_view destination = dialogue.screen;
            if (name == "Okay" || name == "Cancel")
                destination = dialogue.after_okay;
            if (name == "EditReg")
                destination = "byeditregistrationdialogue";
            if (name == "EditAffiliation")
                destination = "okcancel";
            OA_CHECK(room.screens.activate(i) == mp::Action::none);
            if (room.screens.current() != destination)
                std::fprintf(stderr, "%s.%s\n", dialogue.screen, name.c_str());
            OA_CHECK(room.screens.current() == destination);
            if (name == "PagesOkay")
                OA_CHECK(
                    before.state == kChecked && room.screens.controls()[i].state == kUnchecked
                );
            room.home();
        }
    }
    OA_CHECK(room.session.changes().empty());
    OA_CHECK(room.screens.key(kEscape) == mp::Action::dismiss);
    OA_CHECK(room.screens.current() == "selectgame" && !room.screens.in_war_room());
    // Away from the War Room the dialogues have nowhere to show.
    OA_CHECK(room.session.dialogues.view(7));
    room.session.pump(3);
    static_cast<void>(room.screens.update());
    OA_CHECK(room.screens.current() == "selectgame");
}

/// Typing a password shows asterisks, sends what was typed, and the answers
/// are read in the notice box over the dialogue below.
void check_typing(oa::AssetStore& files) {
    Room room(files);
    auto& screens = room.screens;
    room.show("byeditregistrationdialogue");
    room.type("oak doox");
    OA_CHECK(screens.key(kBackspace) == mp::Action::none);
    room.type("r");
    OA_CHECK(room.at("ChangePassword").edit_text.text == "oak door");
    OA_CHECK(screens.shown_text(room.at("ChangePassword")) == "********");
    OA_CHECK(room.at("ChangePassword").texts.at(0).text.text.find("oak") == std::string::npos);
    OA_CHECK(screens.key(kTab) == mp::Action::none);
    room.type(".org");
    OA_CHECK(room.at("ChangeEmail").edit_text.text == "check@alpha.example.org");
    OA_CHECK(screens.shown_text(room.at("ChangeEmail")) == "check@alpha.example.org");
    OA_CHECK(screens.key(kEnter) == mp::Action::none);
    OA_CHECK(screens.current() == "byeditregistrationdialogue");
    room.answer();
    OA_CHECK(
        change_fields(room.session.changes().at(0)) ==
        "<S:EMAIL=check@alpha.example.org><S:PASSWORD=oak door>"
    );
    OA_CHECK(screens.current() == "ok" && screens.in_war_room());
    OA_CHECK(screens.notice() == "Registration updated successfully.");
    OA_CHECK(screens.key(kEnter) == mp::Action::none);
    OA_CHECK(screens.current() == "byprofileeditdialogue");

    // Back on the profile its first entry has the keys, and it holds 255.
    room.type(std::string(300, 'x'));
    OA_CHECK(room.at("EMail").edit_text.text.size() == 255);
    OA_CHECK(room.at("EMail").edit_text.text.starts_with("find me in Athri Cayxxx"));
    OA_CHECK(screens.key(kTab) == mp::Action::none);
    room.type("s");
    OA_CHECK(room.at("Biography").edit_text.text == "Keeper of the gates");
    OA_CHECK(room.press("Okay") == mp::Action::none);
    room.answer();
    OA_CHECK(screens.current() == "ok");
    OA_CHECK(screens.notice() == "Profile could not be updated.\nTry again later.");
    OA_CHECK(screens.key(kEscape) == mp::Action::none);
    OA_CHECK(screens.current() == "byupdateconsole");
}

/// A member of a house is asked twice and then told, and Cancel ends it. The
/// button waits for the profile, and Okay for the answer to what it sent.
void check_affiliation_and_waiting(oa::AssetStore& files) {
    Room room(files);
    auto& screens = room.screens;
    OA_CHECK(room.session.dialogues.edit());
    OA_CHECK(screens.update() && screens.current() == "byprofileeditdialogue");
    OA_CHECK(room.at("EditAffiliation").state == 0 && room.at("Okay").state == 2);
    OA_CHECK(room.press("EditAffiliation") == mp::Action::none);
    OA_CHECK(screens.current() == "byprofileeditdialogue");
    room.answer();
    OA_CHECK(room.at("EditAffiliation").state == 2);

    const auto ask = [&] {
        OA_CHECK(room.press("EditAffiliation") == mp::Action::none);
        OA_CHECK(screens.current() == "okcancel");
        OA_CHECK(
            screens.notice() ==
            "You are currently a member of a house. You may not change your affiliation while you "
            "are a house member. To resign from your house press ok."
        );
        // The box wraps a sentence longer than one of its lines.
        const auto& message = room.at("Message");
        OA_CHECK(message.texts.at(static_cast<std::size_t>(message.state)).alignment == 0x10);
    };
    ask();
    OA_CHECK(screens.key(kEscape) == mp::Action::none);
    OA_CHECK(screens.current() == "byprofileeditdialogue");
    ask();
    OA_CHECK(screens.key(kEnter) == mp::Action::none);
    OA_CHECK(screens.current() == "okcancel");
    OA_CHECK(screens.notice() == "You are about to leave your House. Press Ok to confirm.");
    OA_CHECK(room.press("Cancel") == mp::Action::none);
    OA_CHECK(screens.current() == "byprofileeditdialogue");
    ask();
    OA_CHECK(room.press("Ok") == mp::Action::none);
    OA_CHECK(room.press("Ok") == mp::Action::none);
    OA_CHECK(screens.current() == "ok");
    OA_CHECK(screens.notice().starts_with("Congrats, you got this far. But, sorry this part"));
    OA_CHECK(room.press("Ok") == mp::Action::none);
    OA_CHECK(screens.current() == "byprofileeditdialogue");
    OA_CHECK(room.session.changes().empty());

    // One change is sent however often Okay is pressed before the answer.
    room.type("!");
    for (int i = 0; i < 3; ++i) {
        OA_CHECK(screens.key(kEnter) == mp::Action::none);
        OA_CHECK(room.press("Okay") == mp::Action::none);
    }
    OA_CHECK(room.at("Okay").state == 0);
    room.answer();
    OA_CHECK(room.session.changes().size() == 1 && screens.current() == "ok");
}

/// The installed choice of a side: the radio buttons, the warning a lost rank
/// is worth, which has Ok alone, and the answer read over the profile.
void check_side_screen(oa::AssetStore& files) {
    Room room(files);
    auto& screens = room.screens;
    room.session.dialogues.set_player(7);
    room.show("byprofileeditdialogue");
    const auto open_sides = [&] {
        OA_CHECK(room.press("EditAffiliation") == mp::Action::none);
        OA_CHECK(screens.current() == kSideScreen);
        OA_CHECK(room.at("Honor").state == 1 && room.at("Terror").state == 2);
    };
    // Cancel, Escape and the side the player has send nothing.
    open_sides();
    OA_CHECK(room.press("Cancel") == mp::Action::none);
    OA_CHECK(screens.current() == "byprofileeditdialogue");
    open_sides();
    OA_CHECK(screens.key(kEscape) == mp::Action::none);
    OA_CHECK(screens.current() == "byprofileeditdialogue");
    open_sides();
    OA_CHECK(room.press("Terror") == mp::Action::none);
    OA_CHECK(room.at("Honor").state == 2 && room.at("Terror").state == 1);
    OA_CHECK(room.press("Ok") == mp::Action::none);
    OA_CHECK(screens.current() == "byprofileeditdialogue");
    OA_CHECK(room.session.side_requests().empty());

    // Closing the warning goes on, whichever key closes it.
    for (const char key : {kEnter, kEscape}) {
        room.session.dialogues.dismiss();
        OA_CHECK(screens.update());
        room.show("byprofileeditdialogue");
        open_sides();
        const std::size_t sent = room.session.side_requests().size();
        OA_CHECK(room.press("Ok") == mp::Action::none);
        OA_CHECK(screens.current() == "ok" && screens.notice() == kRankCost);
        OA_CHECK(room.session.side_requests().size() == sent);
        OA_CHECK(screens.key(key) == mp::Action::none);
        OA_CHECK(screens.current() == kSideScreen && room.at("Ok").state == 0);
        OA_CHECK(room.press("Ok") == mp::Action::none);
        room.answer();
        OA_CHECK(room.session.side_requests().size() == sent + 1);
        OA_CHECK(screens.current() == "ok");
        OA_CHECK(screens.notice() == (key == kEnter ? kSideChanged : kSideKept));
        // This box closes and nothing goes on from it.
        OA_CHECK(room.press("Ok") == mp::Action::none);
        OA_CHECK(screens.current() == "byprofileeditdialogue");
        OA_CHECK(room.session.side_requests().size() == sent + 1);
    }
}

/// The view's title, page and slider, and the help under the pointer.
void check_view_screen(oa::AssetStore& files) {
    Room room(files);
    auto& screens = room.screens;
    auto& dialogues = room.session.dialogues;
    room.show("byviewprofiledialogue");
    const auto& title = room.at("PlayerName");
    OA_CHECK(
        title.texts.at(static_cast<std::size_t>(title.state)).text.text ==
        "Ghost_Commander's Profile"
    );
    // The page is drawn over its two panels and nowhere else.
    oa::kingdoms::present::surface::Frame frame(640, 480);
    screens.draw_pictures(screens.panels().front(), frame);
    const auto untouched = [&frame] {
        return std::count(frame.pixels(), frame.pixels() + 640 * 480, uint16_t{0});
    };
    OA_CHECK(untouched() == 640 * 480);
    screens.draw_pictures(screens.panels().back(), frame);
    const auto view = page_samples(dialogues.pictures());
    bool same = true;
    for (int32_t y = 0; y < 480; ++y)
        for (int32_t x = 0; x < 640; ++x) {
            // The page's own place, on a dialogue in the middle of the screen.
            const int32_t column = x - 171, row = y - 143;
            uint16_t expected = 0;
            if (column >= 0 && column < 320 && row >= 0 &&
                row < static_cast<int32_t>(view.first.size() / 256)) {
                const auto at = static_cast<std::size_t>(row);
                const auto across = static_cast<std::size_t>(column);
                expected = column < 256 ? view.first[at * 256 + across]
                                        : view.second[at * 64 + across - 256];
                if (expected == 0x7c1f)
                    expected = 0;
            }
            same =
                same &&
                frame.pixels()[static_cast<std::size_t>(y) * 640 + static_cast<std::size_t>(x)] ==
                    expected;
        }
    OA_CHECK(same && untouched() < 640 * 480);

    // The lower button moves the page down a step, the upper one back up.
    const auto click = [&](std::string_view name) {
        const auto& button = room.at(name);
        OA_CHECK(button.width > 0);
        const int x = button.x + 4, y = button.y + 4;
        OA_CHECK(screens.pointer(x, y, true) == mp::Action::none);
        OA_CHECK(screens.pointer(x, y, false) == mp::Action::none);
    };
    OA_CHECK(dialogues.scroll().position == 0);
    const auto slider_place = [&] {
        const auto& slider = room.at("HTMLSlider");
        return slider.maximum - slider.value;
    };
    // A press beside every control does nothing.
    OA_CHECK(screens.pointer(5, 5, true) == mp::Action::none);
    OA_CHECK(screens.pointer(5, 5, false) == mp::Action::none);
    OA_CHECK(screens.current() == "byviewprofiledialogue" && dialogues.scroll().position == 0);
    click("decbutton");
    const int32_t down = dialogues.scroll().position;
    OA_CHECK(down > 0 && slider_place() == down);
    OA_CHECK(page_samples(dialogues.pictures()) != view);
    click("incbutton");
    OA_CHECK(dialogues.scroll().position < down);
    OA_CHECK(slider_place() == dialogues.scroll().position);

    const auto& okay = room.at("Okay");
    screens.hover(okay.x + 5, okay.y + 5);
    const auto& help = room.at("HelpText");
    OA_CHECK(!okay.help.text.text.empty());
    OA_CHECK(help.texts.at(static_cast<std::size_t>(help.state)).text.text == okay.help.text.text);
    // The help covers the button's first pixel and not the ones past its edges.
    const auto helped = [&](int32_t x, int32_t y) {
        screens.hover(x, y);
        const auto& line = room.at("HelpText");
        return line.texts.at(static_cast<std::size_t>(line.state)).text.text ==
               room.at("Okay").help.text.text;
    };
    const int32_t left = okay.x, top = okay.y, wide = okay.width, high = okay.height;
    OA_CHECK(helped(left, top) && helped(left + wide - 1, top + high - 1));
    OA_CHECK(!helped(left - 1, top) && !helped(left, top - 1));
    OA_CHECK(!helped(left + wide, top) && !helped(left, top + high));
    screens.hover(0, 0);
    const auto& cleared = room.at("HelpText");
    OA_CHECK(cleared.texts.at(static_cast<std::size_t>(cleared.state)).text.text.empty());

    // Enter closes it as Okay does, and leaving the session closes it too.
    OA_CHECK(screens.key(kEnter) == mp::Action::none);
    OA_CHECK(screens.current() == "byupdateconsole" && dialogues.screen().empty());
    room.show("byviewprofiledialogue");
    dialogues.bind(nullptr);
    OA_CHECK(screens.update() && screens.current() == "byupdateconsole");
}

/// A page that fits needs no slider.
void check_short_page(const fs::path& game, const fs::path& scratch) {
    const fs::path root = scratch / "short";
    fs::create_directories((root / kPagePath).parent_path());
    std::ofstream(root / kPagePath, std::ios::binary) << "<BODY><B><$VISITCOUNT|none$></B></BODY>";
    oa::AssetStore files(std::vector<fs::path>{root, game});
    files.discover(oa::kingdoms_discovery_plan());
    Room room(files);
    room.show("byviewprofiledialogue");
    OA_CHECK(room.session.dialogues.scroll().last == 0);
    for (const char* part : {"HTMLSlider", "incbutton", "sbutton", "decbutton"})
        OA_CHECK(room.at(part).width == 0 && room.at(part).frames.empty());
}

/// Each Crusades rank draws its own installed picture: the sums of its first
/// eleven rows and columns, its clear samples being 0x7c1f.
void check_rank_pictures(const fs::path& game) {
    constexpr uint32_t sums[] = {5560716, 5609006, 5649813, 5661730, 5855961, 5923103, 5638011,
                                 5614488, 5777813, 5820226, 5647882, 5728622, 5899879, 5976562,
                                 5886446, 5709129, 5838502, 5658032, 5728478, 5779458};
    oa::AssetStore files(game);
    files.discover(oa::kingdoms_discovery_plan());
    for (int32_t i = 0; i < 20; ++i) {
        const std::string param = (i < 10 ? "1 " : "2 ") + std::to_string(i % 10 + 1);
        const Samples icon = rank_icon(files, param.c_str());
        OA_CHECK(std::accumulate(icon.begin(), icon.end(), uint32_t{0}) == sums[i]);
    }
    // The top left and the middle of the first picture are the right way up.
    const Samples icon = rank_icon(files, "1 1");
    OA_CHECK(icon[0] == 0xcaaf && icon[2 * 11 + 5] == 0xa988 && icon[5 * 11 + 5] == 0x8821);
    // The picture is twelve samples each way. A wider place stays clear beside it.
    Samples wide(std::size_t{13} * 14);
    by::draw_rank(files, "metarank", "1 1", wide.data(), 13, 14);
    for (std::size_t at = 0; at < wide.size(); ++at) {
        const std::size_t x = at % 13, y = at / 13;
        const uint16_t sample = wide[at] == 0x7c1f ? wide[at] : wide[at] | 0x8000;
        if (x < 11 && y < 11)
            OA_CHECK(sample == icon[y * 11 + x]);
        if (x >= 12 || y >= 12)
            OA_CHECK(sample == 0x7c1f);
    }
}

} // namespace

int main(int argc, char** argv) {
    const auto scratch = oa::test::make_scratch_directory("oa-kingdoms-profile-dialogues");
    oa::boneyards::rover_session_configure(oa::platform::path_to_utf8(scratch).c_str(), "");
    if (oa::test::game_data_requested(argc, argv)) {
        const auto game = oa::test::require_kingdoms_game_directory("the profile dialogues");
        check_rank_pictures(game);
        check_view(game, scratch);
        oa::AssetStore files(game);
        files.discover(oa::kingdoms_discovery_plan());
        check_navigation(files);
        check_typing(files);
        check_affiliation_and_waiting(files);
        check_side_screen(files);
        check_view_screen(files);
        check_short_page(game, scratch);
    } else {
        const auto empty = scratch / "empty";
        fs::create_directories(empty);
        const oa::AssetStore files(empty);
        check_ladder_fields();
        check_rank_choices(files);
        check_edit(files);
        check_registration(files);
        check_unsent(files);
        check_bare_panel(files);
        check_no_house(files);
        check_side_presses(files);
        check_side_answers(files);
        check_empty_rank_lists(scratch);
        check_page_pictures(scratch);
        check_given_page(scratch);
        check_other_pages(scratch);
        check_unbound();
    }
    std::error_code ignored;
    fs::remove_all(scratch, ignored);
    return oa::test::check_exit_status();
}
