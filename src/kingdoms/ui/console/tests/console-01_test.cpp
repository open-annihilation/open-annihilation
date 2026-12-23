// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Status labels, console recipients and the profile and frame-rate keys.

#include "oa/kingdoms/ui/console.hpp"
#include "oa/kingdoms/ui/console/startup.hpp"

#include "oa/test/check.hpp"

#include "oa/ui/label_table/table.hpp"

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <vector>
#include <cstdio>
#include <cstring>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::console;
namespace gui = oa::kingdoms::ui::gui;
namespace screens = oa::kingdoms::ui::frontend::screens;
namespace profiles = oa::kingdoms::ui::frontend::profiles;

// Reference cases, generated: set kjwhtrqgpv, 51 cases. Do not edit by hand.
enum DisplayKeyBuffer : int8_t { display_key_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DisplayKeyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DisplayKeyCase {
    int32_t key{};
    uint32_t game_marks{};
    DisplayKeyRef current{};
    int32_t profile{};
    int32_t rate{};
    uint8_t visible{};
    uint8_t unlocked{};
    int32_t result{};
    bool profile_written{};
    int32_t profile_after{};
    bool rate_written{};
    int32_t rate_after{};
    bool visible_written{};
    uint8_t visible_after{};
    bool unlocked_written{};
    uint8_t unlocked_after{};
    /// Index into display_key_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr DisplayKeyCase display_key_cases[] = {
    {43, 0u, {display_key_game, 0}, 3, 3, 0u, 0u, 0, true, 1, true, 1, false, 0, false, 0, 0, 0},
    {43, 0u, {display_key_game, 0}, 0, 0, 0u, 0u, 0, true, 1, true, 1, false, 0, false, 0, 0, 0},
    {83, 0u, {display_key_game, 0}, 1, 1, 0u, 0u, 0, true, 2, true, 2, false, 0, false, 0, 0, 0},
    {115, 0u, {display_key_game, 0}, 2, 2, 0u, 0u, 0, false, 0, false, 0, false, 0, false, 0, 0, 0},
    {66, 0u, {display_key_game, 0}, 2, 2, 0u, 0u, 0, true, 0, true, 0, false, 0, false, 0, 0, 0},
    {80, 0u, {display_key_game, 0}, 5, 5, 0u, 0u, 0, true, 6, true, 0, false, 0, false, 0, 0, 0},
    {70, 0u, {display_key_game, 0}, 5, 5, 0u, 0u, 0, true, 0, true, 6, false, 0, false, 0, 0, 0},
    {69, 0u, {display_key_game, 0}, 11, 0, 1u, 0u, 0, true, 0, false, 0, false, 0, true, 1u, 0, 1},
    {101,
     65536u,
     {display_key_game, 0},
     11,
     0,
     0u,
     1u,
     0,
     true,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     1,
     1},
    {69, 0u, {display_key_game, 0}, 0, 13, 0u, 0u, 0, false, 0, true, 0, true, 1u, true, 1u, 2, 0},
    {101,
     17u,
     {display_key_game, 0},
     0,
     13,
     3u,
     1u,
     0,
     false,
     0,
     true,
     0,
     true,
     0u,
     false,
     0,
     2,
     0},
    {280, 0u, {display_key_game, 0}, 2, 2, 0u, 0u, 0, true, 0, true, 0, false, 0, false, 0, 2, 0},
    {280, 0u, {display_key_game, 0}, 0, 0, 0u, 1u, 1, false, 0, false, 0, true, 1u, false, 0, 2, 0},
    {280, 0u, {display_key_game, 0}, 0, 0, 5u, 1u, 1, false, 0, false, 0, true, 0u, false, 0, 2, 1},
    {280, 7u, {display_key_game, 0}, 0, 0, 1u, 1u, 1, false, 0, false, 0, true, 0u, false, 0, 3, 1},
    {280, 1u, {display_key_game, 0}, 0, 0, 0u, 1u, 1, false, 0, false, 0, false, 0, false, 0, 4, 1},
    {281, 1u, {display_key_game, 0}, 0, 0, 0u, 1u, 0, false, 0, false, 0, false, 0, false, 0, 5, 0},
    {279, 0u, {display_key_game, 0}, 0, 0, 1u, 1u, 0, false, 0, false, 0, false, 0, false, 0, 5, 0},
    {357, 0u, {display_key_game, 0}, 11, 0, 0u, 0u, 0, true, 0, false, 0, false, 0, false, 0, 5, 0},
    {97, 0u, {display_key_game, 0}, 0, 8, 0u, 0u, 0, false, 0, false, 0, false, 0, false, 0, 5, 0},
    {65, 0u, {display_key_game, 0}, 0, 8, 0u, 0u, 0, false, 0, false, 0, false, 0, false, 0, 5, 0},
    {72, 0u, {display_key_game, 0}, 2, 2, 0u, 0u, 0, true, 3, true, 3, false, 0, false, 0, 5, 0},
    {112, 0u, {display_key_game, 0}, 6, 0, 0u, 0u, 0, false, 0, false, 0, false, 0, false, 0, 5, 0},
    {102, 0u, {display_key_game, 0}, 0, 6, 0u, 0u, 0, false, 0, false, 0, false, 0, false, 0, 5, 0},
    {112, 0u, {display_key_game, 0}, 1, 1, 0u, 0u, 0, true, 0, true, 0, false, 0, false, 0, 5, 0},
    {43, 0u, {display_key_game, 0}, 0, 0, 0u, 0u, 0, true, 1, true, 1, false, 0, false, 0, 5, 0},
    {83, 0u, {display_key_game, 0}, 1, 1, 0u, 0u, 0, true, 2, true, 2, false, 0, false, 0, 5, 0},
    {72, 0u, {display_key_game, 0}, 2, 2, 0u, 0u, 0, true, 3, true, 3, false, 0, false, 0, 5, 0},
    {79, 0u, {display_key_game, 0}, 3, 3, 0u, 0u, 0, true, 4, true, 4, false, 0, false, 0, 5, 0},
    {87, 0u, {display_key_game, 0}, 4, 4, 0u, 0u, 0, true, 5, true, 5, false, 0, false, 0, 5, 0},
    {80, 0u, {display_key_game, 0}, 5, 5, 0u, 0u, 0, true, 6, true, 0, false, 0, false, 0, 5, 0},
    {82, 0u, {display_key_game, 0}, 6, 0, 0u, 0u, 0, true, 7, false, 0, false, 0, false, 0, 5, 0},
    {79, 0u, {display_key_game, 0}, 7, 0, 0u, 0u, 0, true, 8, false, 0, false, 0, false, 0, 5, 0},
    {70, 0u, {display_key_game, 0}, 8, 0, 0u, 0u, 0, true, 9, false, 0, false, 0, false, 0, 5, 0},
    {73, 0u, {display_key_game, 0}, 9, 0, 0u, 0u, 0, true, 10, false, 0, false, 0, false, 0, 5, 0},
    {76, 0u, {display_key_game, 0}, 10, 0, 0u, 0u, 0, true, 11, false, 0, false, 0, false, 0, 5, 0},
    {69, 0u, {display_key_game, 0}, 11, 0, 0u, 0u, 0, true, 0, false, 0, false, 0, true, 1u, 5, 1},
    {43, 0u, {display_key_game, 0}, 0, 0, 0u, 0u, 0, true, 1, true, 1, false, 0, false, 0, 6, 0},
    {83, 0u, {display_key_game, 0}, 1, 1, 0u, 0u, 0, true, 2, true, 2, false, 0, false, 0, 6, 0},
    {72, 0u, {display_key_game, 0}, 2, 2, 0u, 0u, 0, true, 3, true, 3, false, 0, false, 0, 6, 0},
    {79, 0u, {display_key_game, 0}, 3, 3, 0u, 0u, 0, true, 4, true, 4, false, 0, false, 0, 6, 0},
    {87, 0u, {display_key_game, 0}, 4, 4, 0u, 0u, 0, true, 5, true, 5, false, 0, false, 0, 6, 0},
    {70, 0u, {display_key_game, 0}, 5, 5, 0u, 0u, 0, true, 0, true, 6, false, 0, false, 0, 6, 0},
    {82, 0u, {display_key_game, 0}, 0, 6, 0u, 0u, 0, false, 0, true, 7, false, 0, false, 0, 6, 0},
    {65, 0u, {display_key_game, 0}, 0, 7, 0u, 0u, 0, false, 0, true, 8, false, 0, false, 0, 6, 0},
    {77, 0u, {display_key_game, 0}, 0, 8, 0u, 0u, 0, false, 0, true, 9, false, 0, false, 0, 6, 0},
    {69, 0u, {display_key_game, 0}, 0, 9, 0u, 0u, 0, false, 0, true, 10, false, 0, false, 0, 6, 0},
    {82, 0u, {display_key_game, 0}, 0, 10, 0u, 0u, 0, false, 0, true, 11, false, 0, false, 0, 6, 0},
    {65, 0u, {display_key_game, 0}, 0, 11, 0u, 0u, 0, false, 0, true, 12, false, 0, false, 0, 6, 0},
    {84, 0u, {display_key_game, 0}, 0, 12, 0u, 0u, 0, false, 0, true, 13, false, 0, false, 0, 6, 0},
    {69, 0u, {display_key_game, 0}, 0, 13, 0u, 0u, 0, false, 0, true, 0, true, 1u, true, 1u, 6, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DisplayKeyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DisplayKeyChange display_key_changes[] = {
    {display_key_game, 105584, 0x01},
    {display_key_game, 105586, 0x00},
    {display_key_game, 105584, 0x01},
    {display_key_game, 105584, 0x00},
    {display_key_game, 105584, 0x00},
    {display_key_game, 105584, 0x01},
};
// End of reference cases kjwhtrqgpv.

// Reference cases, generated: set yzvhxgygmr, 6 cases. Do not edit by hand.
enum BeforeLabelBuffer : int8_t {
    before_label_left,
    before_label_right,
    before_label_a,
    before_label_b
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BeforeLabelRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BeforeLabelCase {
    BeforeLabelRef first{};
    BeforeLabelRef second{};
    BeforeLabelRef left_text{};
    BeforeLabelRef right_text{};
    uint8_t a_word[4]{};
    uint8_t b_word[4]{};
    uint8_t result{};
};

inline constexpr BeforeLabelCase before_label_cases[] = {
    {{before_label_left, 0},
     {before_label_right, 0},
     {before_label_a, 0},
     {before_label_b, 0},
     {65u, 98u, 0u, 0u},
     {97u, 99u, 0u, 0u},
     1u},
    {{before_label_left, 0},
     {before_label_right, 0},
     {before_label_a, 0},
     {before_label_b, 0},
     {97u, 99u, 0u, 0u},
     {65u, 66u, 0u, 0u},
     0u},
    {{before_label_left, 0},
     {before_label_right, 0},
     {before_label_a, 0},
     {before_label_b, 0},
     {97u, 98u, 99u, 0u},
     {97u, 66u, 67u, 0u},
     0u},
    {{before_label_left, 0},
     {before_label_right, 0},
     {before_label_a, 0},
     {before_label_b, 0},
     {0u, 0u, 0u, 0u},
     {97u, 98u, 99u, 0u},
     1u},
    {{before_label_left, 0},
     {before_label_right, 0},
     {before_label_a, 0},
     {before_label_b, 0},
     {97u, 0u, 0u, 0u},
     {97u, 97u, 0u, 0u},
     1u},
    {{before_label_left, 0},
     {before_label_right, 0},
     {before_label_a, 0},
     {before_label_b, 0},
     {97u, 0u, 0u, 0u},
     {95u, 0u, 0u, 0u},
     0u},
};
// End of reference cases yzvhxgygmr.

// Reference cases, generated: set kpvnzywmgn, 4 cases. Do not edit by hand.
enum InsertLabelsBuffer : int8_t { insert_labels_table, insert_labels_source, insert_labels_names };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InsertLabelsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct InsertLabelsCase {
    InsertLabelsRef block{};
    uint32_t size{};
    uint8_t names_letters[36]{};
    InsertLabelsRef begin{};
    InsertLabelsRef end{};
    InsertLabelsRef capacity{};
    /// Index into insert_labels_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr InsertLabelsCase insert_labels_cases[] = {
    {{insert_labels_source, 0},
     2u,
     {87u,  0u, 97u,  0u, 66u, 0u, 99u,  0u, 67u, 0u, 81u,  0u, 101u, 0u, 70u,  0u, 65u, 0u,
      105u, 0u, 103u, 0u, 74u, 0u, 104u, 0u, 98u, 0u, 113u, 0u, 80u,  0u, 104u, 0u, 75u, 0u},
     {insert_labels_table, 0},
     {insert_labels_table, 0},
     {insert_labels_table, 1925},
     0,
     5},
    {{insert_labels_source, 0},
     16u,
     {87u,  0u, 97u,  0u, 66u, 0u, 99u,  0u, 67u, 0u, 81u,  0u, 101u, 0u, 70u,  0u, 65u, 0u,
      105u, 0u, 103u, 0u, 74u, 0u, 104u, 0u, 98u, 0u, 113u, 0u, 80u,  0u, 104u, 0u, 75u, 0u},
     {insert_labels_table, 0},
     {insert_labels_table, 0},
     {insert_labels_table, 1925},
     5,
     47},
    {{insert_labels_source, 0},
     17u,
     {87u,  0u, 97u,  0u, 66u, 0u, 99u,  0u, 67u, 0u, 81u,  0u, 101u, 0u, 70u,  0u, 65u, 0u,
      105u, 0u, 103u, 0u, 74u, 0u, 104u, 0u, 98u, 0u, 113u, 0u, 80u,  0u, 104u, 0u, 75u, 0u},
     {insert_labels_table, 0},
     {insert_labels_table, 0},
     {insert_labels_table, 1925},
     52,
     50},
    {{insert_labels_source, 0},
     18u,
     {87u,  0u, 97u,  0u, 66u, 0u, 99u,  0u, 67u, 0u, 81u,  0u, 101u, 0u, 70u,  0u, 65u, 0u,
      105u, 0u, 103u, 0u, 74u, 0u, 104u, 0u, 98u, 0u, 113u, 0u, 80u,  0u, 104u, 0u, 75u, 0u},
     {insert_labels_table, 0},
     {insert_labels_table, 0},
     {insert_labels_table, 1925},
     102,
     53},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct InsertLabelsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr InsertLabelsChange insert_labels_changes[] = {
    {insert_labels_table, 21, 0x02},  {insert_labels_table, 22, 0x1a},
    {insert_labels_table, 24, 0x38},  {insert_labels_table, 47, 0x1a},
    {insert_labels_table, 49, 0x38},  {insert_labels_table, 21, 0x02},
    {insert_labels_table, 22, 0x1a},  {insert_labels_table, 24, 0x38},
    {insert_labels_table, 46, 0x10},  {insert_labels_table, 47, 0x1a},
    {insert_labels_table, 49, 0x38},  {insert_labels_table, 71, 0x04},
    {insert_labels_table, 72, 0x1a},  {insert_labels_table, 74, 0x38},
    {insert_labels_table, 96, 0x1a},  {insert_labels_table, 97, 0x1a},
    {insert_labels_table, 99, 0x38},  {insert_labels_table, 121, 0x06},
    {insert_labels_table, 122, 0x1a}, {insert_labels_table, 124, 0x38},
    {insert_labels_table, 146, 0x08}, {insert_labels_table, 147, 0x1a},
    {insert_labels_table, 149, 0x38}, {insert_labels_table, 171, 0x0c},
    {insert_labels_table, 172, 0x1a}, {insert_labels_table, 174, 0x38},
    {insert_labels_table, 196, 0x0e}, {insert_labels_table, 197, 0x1a},
    {insert_labels_table, 199, 0x38}, {insert_labels_table, 221, 0x14},
    {insert_labels_table, 222, 0x1a}, {insert_labels_table, 224, 0x38},
    {insert_labels_table, 246, 0x18}, {insert_labels_table, 247, 0x1a},
    {insert_labels_table, 249, 0x38}, {insert_labels_table, 271, 0x12},
    {insert_labels_table, 272, 0x1a}, {insert_labels_table, 274, 0x38},
    {insert_labels_table, 296, 0x16}, {insert_labels_table, 297, 0x1a},
    {insert_labels_table, 299, 0x38}, {insert_labels_table, 321, 0x1e},
    {insert_labels_table, 322, 0x1a}, {insert_labels_table, 324, 0x38},
    {insert_labels_table, 346, 0x0a}, {insert_labels_table, 347, 0x1a},
    {insert_labels_table, 349, 0x38}, {insert_labels_table, 371, 0x1c},
    {insert_labels_table, 372, 0x1a}, {insert_labels_table, 374, 0x38},
    {insert_labels_table, 397, 0x1a}, {insert_labels_table, 399, 0x38},
    {insert_labels_table, 21, 0x02},  {insert_labels_table, 22, 0x1a},
    {insert_labels_table, 24, 0x38},  {insert_labels_table, 46, 0x10},
    {insert_labels_table, 47, 0x1a},  {insert_labels_table, 49, 0x38},
    {insert_labels_table, 71, 0x04},  {insert_labels_table, 72, 0x1a},
    {insert_labels_table, 74, 0x38},  {insert_labels_table, 96, 0x1a},
    {insert_labels_table, 97, 0x1a},  {insert_labels_table, 99, 0x38},
    {insert_labels_table, 121, 0x06}, {insert_labels_table, 122, 0x1a},
    {insert_labels_table, 124, 0x38}, {insert_labels_table, 146, 0x08},
    {insert_labels_table, 147, 0x1a}, {insert_labels_table, 149, 0x38},
    {insert_labels_table, 171, 0x0c}, {insert_labels_table, 172, 0x1a},
    {insert_labels_table, 174, 0x38}, {insert_labels_table, 196, 0x0e},
    {insert_labels_table, 197, 0x1a}, {insert_labels_table, 199, 0x38},
    {insert_labels_table, 221, 0x14}, {insert_labels_table, 222, 0x1a},
    {insert_labels_table, 224, 0x38}, {insert_labels_table, 246, 0x20},
    {insert_labels_table, 247, 0x1a}, {insert_labels_table, 249, 0x38},
    {insert_labels_table, 271, 0x18}, {insert_labels_table, 272, 0x1a},
    {insert_labels_table, 274, 0x38}, {insert_labels_table, 296, 0x12},
    {insert_labels_table, 297, 0x1a}, {insert_labels_table, 299, 0x38},
    {insert_labels_table, 321, 0x16}, {insert_labels_table, 322, 0x1a},
    {insert_labels_table, 324, 0x38}, {insert_labels_table, 346, 0x1e},
    {insert_labels_table, 347, 0x1a}, {insert_labels_table, 349, 0x38},
    {insert_labels_table, 371, 0x0a}, {insert_labels_table, 372, 0x1a},
    {insert_labels_table, 374, 0x38}, {insert_labels_table, 396, 0x1c},
    {insert_labels_table, 397, 0x1a}, {insert_labels_table, 399, 0x38},
    {insert_labels_table, 422, 0x1a}, {insert_labels_table, 424, 0x38},
    {insert_labels_table, 21, 0x02},  {insert_labels_table, 22, 0x1a},
    {insert_labels_table, 24, 0x38},  {insert_labels_table, 46, 0x10},
    {insert_labels_table, 47, 0x1a},  {insert_labels_table, 49, 0x38},
    {insert_labels_table, 71, 0x04},  {insert_labels_table, 72, 0x1a},
    {insert_labels_table, 74, 0x38},  {insert_labels_table, 96, 0x1a},
    {insert_labels_table, 97, 0x1a},  {insert_labels_table, 99, 0x38},
    {insert_labels_table, 121, 0x06}, {insert_labels_table, 122, 0x1a},
    {insert_labels_table, 124, 0x38}, {insert_labels_table, 146, 0x08},
    {insert_labels_table, 147, 0x1a}, {insert_labels_table, 149, 0x38},
    {insert_labels_table, 171, 0x0c}, {insert_labels_table, 172, 0x1a},
    {insert_labels_table, 174, 0x38}, {insert_labels_table, 196, 0x0e},
    {insert_labels_table, 197, 0x1a}, {insert_labels_table, 199, 0x38},
    {insert_labels_table, 221, 0x14}, {insert_labels_table, 222, 0x1a},
    {insert_labels_table, 224, 0x38}, {insert_labels_table, 246, 0x20},
    {insert_labels_table, 247, 0x1a}, {insert_labels_table, 249, 0x38},
    {insert_labels_table, 271, 0x18}, {insert_labels_table, 272, 0x1a},
    {insert_labels_table, 274, 0x38}, {insert_labels_table, 296, 0x12},
    {insert_labels_table, 297, 0x1a}, {insert_labels_table, 299, 0x38},
    {insert_labels_table, 321, 0x16}, {insert_labels_table, 322, 0x1a},
    {insert_labels_table, 324, 0x38}, {insert_labels_table, 346, 0x22},
    {insert_labels_table, 347, 0x1a}, {insert_labels_table, 349, 0x38},
    {insert_labels_table, 371, 0x1e}, {insert_labels_table, 372, 0x1a},
    {insert_labels_table, 374, 0x38}, {insert_labels_table, 396, 0x1c},
    {insert_labels_table, 397, 0x1a}, {insert_labels_table, 399, 0x38},
    {insert_labels_table, 421, 0x0a}, {insert_labels_table, 422, 0x1a},
    {insert_labels_table, 424, 0x38}, {insert_labels_table, 447, 0x1a},
    {insert_labels_table, 449, 0x38},
};
// End of reference cases kpvnzywmgn.

// Reference cases, generated: set skxpwpvqzx, 2 cases. Do not edit by hand.
struct ClearLabelsCase {
    uint32_t begin{};
    uint32_t end{};
    bool begin_written{};
    uint32_t begin_after{};
    bool end_written{};
    uint32_t end_after{};
};

inline constexpr ClearLabelsCase clear_labels_cases[] = {
    {100u, 2025u, false, 0, true, 100u},
    {100u, 100u, false, 0, false, 0},
};
// End of reference cases skxpwpvqzx.

// Reference cases, generated: set pmnywgjxhz, 1 case. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OrdersBlockRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OrdersBlockCase {
    /// Index into orders_block_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OrdersBlockCase orders_block_cases[] = {
    {0, 1},
};

enum OrdersBlockCalled : uint8_t { orders_block_calls_append };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OrdersBlockCall {
    OrdersBlockCalled called{};
    uint8_t argument_count{};
    OrdersBlockRef arguments[2]{};
    OrdersBlockRef result{};
};

inline constexpr OrdersBlockCall orders_block_calls[] = {
    {orders_block_calls_append, 2, {{-3, 0}, {-1, 24}}, {-1, 0}},
};
// End of reference cases pmnywgjxhz.

// Reference cases, generated: set jyrvqkzwxx, 1 case. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroundBlockRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GroundBlockCase {
    /// Index into ground_block_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GroundBlockCase ground_block_cases[] = {
    {0, 1},
};

enum GroundBlockCalled : uint8_t { ground_block_calls_append };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GroundBlockCall {
    GroundBlockCalled called{};
    uint8_t argument_count{};
    GroundBlockRef arguments[2]{};
    GroundBlockRef result{};
};

inline constexpr GroundBlockCall ground_block_calls[] = {
    {ground_block_calls_append, 2, {{-3, 0}, {-1, 25}}, {-1, 0}},
};
// End of reference cases jyrvqkzwxx.

// Reference cases, generated: set pypmrhgnht, 1 case. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AirBlockRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AirBlockCase {
    /// Index into air_block_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AirBlockCase air_block_cases[] = {
    {0, 1},
};

enum AirBlockCalled : uint8_t { air_block_calls_append };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AirBlockCall {
    AirBlockCalled called{};
    uint8_t argument_count{};
    AirBlockRef arguments[2]{};
    AirBlockRef result{};
};

inline constexpr AirBlockCall air_block_calls[] = {
    {air_block_calls_append, 2, {{-3, 0}, {-1, 27}}, {-1, 0}},
};
// End of reference cases pypmrhgnht.

// Reference cases, generated: set yjpmtpvyns, 1 case. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RegisterBlockRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RegisterBlockCase {
    /// Index into register_block_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RegisterBlockCase register_block_cases[] = {
    {0, 5},
};

enum RegisterBlockCalled : uint8_t { register_block_calls_append, register_block_calls_directives };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RegisterBlockCall {
    RegisterBlockCalled called{};
    uint8_t argument_count{};
    RegisterBlockRef arguments[2]{};
    RegisterBlockRef result{};
};

inline constexpr RegisterBlockCall register_block_calls[] = {
    {register_block_calls_append, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {register_block_calls_append, 2, {{-3, 0}, {-1, 25}}, {-1, 0}},
    {register_block_calls_append, 2, {{-3, 0}, {-1, 27}}, {-1, 0}},
    {register_block_calls_append, 2, {{-3, 0}, {-1, 24}}, {-1, 0}},
    {register_block_calls_directives, 0, {}, {-1, 0}},
};
// End of reference cases yjpmtpvyns.

// Reference cases, generated: set tkgyvsztmk, 1 case. Do not edit by hand.
enum OpenConsoleBuffer : int8_t {
    open_console_dialog,
    open_console_edit,
    open_console_game,
    open_console_roles
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenConsoleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OpenConsoleCase {
    OpenConsoleRef self{};
    uint8_t dialog_editing{};
    int32_t dialog_width{};
    uint8_t roles_role0{};
    uint8_t roles_role1{};
    uint8_t roles_role2{};
    uint8_t roles_role3{};
    uint8_t roles_role4{};
    uint8_t roles_role5{};
    uint8_t roles_role6{};
    uint8_t roles_role7{};
    uint8_t roles_role8{};
    uint8_t roles_role9{};
    OpenConsoleRef current{};
    OpenConsoleRef result{};
    /// Index into open_console_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_console_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OpenConsoleCase open_console_cases[] = {
    {{open_console_dialog, 0},
     165u,
     314,
     1u,
     1u,
     2u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     1u,
     {open_console_game, 0},
     {open_console_dialog, 0},
     0,
     29,
     0,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OpenConsoleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr OpenConsoleChange open_console_changes[] = {
    {open_console_dialog, 0, 0x10},   {open_console_dialog, 1, 0x5a},
    {open_console_dialog, 2, 0xf1},   {open_console_dialog, 161, 0x01},
    {open_console_dialog, 162, 0x00}, {open_console_dialog, 163, 0x00},
    {open_console_dialog, 164, 0x00}, {open_console_dialog, 165, 0x00},
    {open_console_dialog, 166, 0x00}, {open_console_dialog, 167, 0x00},
    {open_console_dialog, 168, 0x01}, {open_console_dialog, 169, 0x00},
    {open_console_dialog, 170, 0x01}, {open_console_dialog, 171, 0x01},
    {open_console_dialog, 172, 0x00}, {open_console_dialog, 173, 0x00},
    {open_console_dialog, 174, 0x00}, {open_console_dialog, 175, 0x00},
    {open_console_dialog, 176, 0x00}, {open_console_dialog, 177, 0x00},
    {open_console_dialog, 178, 0x01}, {open_console_dialog, 179, 0x00},
    {open_console_dialog, 180, 0x01}, {open_console_dialog, 181, 0x00},
    {open_console_dialog, 182, 0x00}, {open_console_dialog, 183, 0x11},
    {open_console_dialog, 184, 0x00}, {open_console_dialog, 185, 0x38},
    {open_console_edit, 189, 0x01},
};

enum OpenConsoleCalled : uint8_t {
    open_console_calls_base,
    open_console_calls_load,
    open_console_calls_find,
    open_console_calls_limit
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenConsoleCall {
    OpenConsoleCalled called{};
    uint8_t argument_count{};
    OpenConsoleRef arguments[4]{};
    OpenConsoleRef result{};
};

inline constexpr OpenConsoleCall open_console_calls[] = {
    {open_console_calls_base,
     4,
     {{open_console_dialog, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {open_console_dialog, 0}},
    {open_console_calls_load, 2, {{open_console_dialog, 0}, {-3, 0}}, {-1, 0}},
    {open_console_calls_find,
     3,
     {{open_console_dialog, 0}, {-3, 0}, {-3, 0}},
     {open_console_edit, 0}},
    {open_console_calls_limit, 2, {{open_console_edit, 0}, {-1, 256}}, {-1, 0}},
};
// End of reference cases tkgyvsztmk.

// Reference cases, generated: set sqqpxvvkyr, 1 case. Do not edit by hand.
enum LoadedConsoleBuffer : int8_t {
    loaded_console_dialog,
    loaded_console_edit,
    loaded_console_game,
    loaded_console_roles
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadedConsoleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadedConsoleCase {
    LoadedConsoleRef self{};
    uint8_t dialog_editing{};
    int32_t dialog_width{};
    uint8_t roles_role0{};
    uint8_t roles_role1{};
    uint8_t roles_role2{};
    uint8_t roles_role3{};
    uint8_t roles_role4{};
    uint8_t roles_role5{};
    uint8_t roles_role6{};
    uint8_t roles_role7{};
    uint8_t roles_role8{};
    uint8_t roles_role9{};
    LoadedConsoleRef current{};
    LoadedConsoleRef result{};
    /// Index into loaded_console_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into loaded_console_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadedConsoleCase loaded_console_cases[] = {
    {{loaded_console_dialog, 0},
     165u,
     314,
     1u,
     1u,
     2u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     1u,
     {loaded_console_game, 0},
     {loaded_console_dialog, 0},
     0,
     38,
     0,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadedConsoleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadedConsoleChange loaded_console_changes[] = {
    {loaded_console_dialog, 0, 0x10},   {loaded_console_dialog, 1, 0x5a},
    {loaded_console_dialog, 2, 0xf1},   {loaded_console_dialog, 20, 0x01},
    {loaded_console_dialog, 48, 0x80},  {loaded_console_dialog, 52, 0x84},
    {loaded_console_dialog, 153, 0x01}, {loaded_console_dialog, 154, 0x01},
    {loaded_console_dialog, 155, 0x4d}, {loaded_console_dialog, 159, 0x01},
    {loaded_console_dialog, 160, 0x01}, {loaded_console_dialog, 161, 0x01},
    {loaded_console_dialog, 162, 0x00}, {loaded_console_dialog, 163, 0x00},
    {loaded_console_dialog, 164, 0x00}, {loaded_console_dialog, 165, 0x00},
    {loaded_console_dialog, 166, 0x00}, {loaded_console_dialog, 167, 0x00},
    {loaded_console_dialog, 168, 0x01}, {loaded_console_dialog, 169, 0x00},
    {loaded_console_dialog, 170, 0x01}, {loaded_console_dialog, 171, 0x01},
    {loaded_console_dialog, 172, 0x00}, {loaded_console_dialog, 173, 0x00},
    {loaded_console_dialog, 174, 0x00}, {loaded_console_dialog, 175, 0x00},
    {loaded_console_dialog, 176, 0x00}, {loaded_console_dialog, 177, 0x00},
    {loaded_console_dialog, 178, 0x01}, {loaded_console_dialog, 179, 0x00},
    {loaded_console_dialog, 180, 0x01}, {loaded_console_dialog, 181, 0x00},
    {loaded_console_dialog, 182, 0x00}, {loaded_console_dialog, 183, 0x11},
    {loaded_console_dialog, 184, 0x00}, {loaded_console_dialog, 185, 0x38},
    {loaded_console_edit, 178, 0x01},   {loaded_console_edit, 189, 0x01},
};

enum LoadedConsoleCalled : uint8_t {
    loaded_console_calls_construct,
    loaded_console_calls_brush,
    loaded_console_calls_load,
    loaded_console_calls_find
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadedConsoleCall {
    LoadedConsoleCalled called{};
    uint8_t argument_count{};
    LoadedConsoleRef arguments[5]{};
    LoadedConsoleRef result{};
};

inline constexpr LoadedConsoleCall loaded_console_calls[] = {
    {loaded_console_calls_construct, 1, {{loaded_console_dialog, 0}}, {loaded_console_dialog, 0}},
    {loaded_console_calls_brush,
     5,
     {{loaded_console_dialog, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 128}},
     {-1, 77}},
    {loaded_console_calls_load, 2, {{loaded_console_dialog, 0}, {-3, 0}}, {-1, 0}},
    {loaded_console_calls_find,
     3,
     {{loaded_console_dialog, 0}, {-3, 0}, {-3, 0}},
     {loaded_console_edit, 0}},
};
// End of reference cases sqqpxvvkyr.

void check_display_keys() {
    auto game = std::make_unique<KingdomsGame>();
    auto expected = std::make_unique<KingdomsGame>();
    for (const auto& c : display_key_cases) {
        DisplayKeys keys{c.profile, c.rate, c.visible, c.unlocked};
        game->phase_timer.phase_marks = c.game_marks;
        expected->phase_timer.phase_marks = c.game_marks;
        for (const auto& change :
             std::span(display_key_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == display_key_game);
            reinterpret_cast<uint8_t*>(expected.get())[change.offset] = change.value;
        }
        OA_CHECK(console_handle_display_key(keys, game->phase_timer, c.key) == c.result);
        OA_CHECK(keys.profile == (c.profile_written ? c.profile_after : c.profile));
        OA_CHECK(keys.rate == (c.rate_written ? c.rate_after : c.rate));
        OA_CHECK(keys.frame_rate == (c.visible_written ? c.visible_after : c.visible));
        OA_CHECK(keys.unlocked == (c.unlocked_written ? c.unlocked_after : c.unlocked));
        OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof *game) == 0);
    }
}

void check_label_order() {
    for (const auto& c : before_label_cases) {
        StatusLabel first{}, second{};
        first.name = reinterpret_cast<const char*>(c.a_word);
        second.name = reinterpret_cast<const char*>(c.b_word);
        OA_CHECK(static_cast<uint8_t>(oa::ui::label_table::label_less(first, second)) == c.result);
    }
    for (const auto& c : insert_labels_cases) {
        StatusTable table{};
        std::array<StatusLabel, 18> source{};
        std::array<sim::orders::ScriptKind, 77> expected{};
        for (uint32_t i = 0; i < c.size; ++i) {
            source[i].name = reinterpret_cast<const char*>(c.names_letters + 2 * i);
            source[i].script.name = 0x38001a00u + 2 * i;
        }
        for (const auto& change :
             std::span(insert_labels_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == insert_labels_table);
            reinterpret_cast<uint8_t*>(expected.data())[change.offset] = change.value;
        }
        console_insert_status_labels(table, std::span(source).first(c.size));
        OA_CHECK(table.count == c.size);
        for (std::size_t i = 0; i < expected.size(); ++i) {
            OA_CHECK(std::memcmp(&table.labels[i].script, &expected[i], sizeof expected[i]) == 0);
        }
    }
    for (const auto& c : clear_labels_cases) {
        StatusTable table{};
        table.count = (c.end - c.begin) / 25;
        table.labels[0].name = "kept";
        console_clear_status_labels(table);
        OA_CHECK(c.begin + table.count * 25 == (c.end_written ? c.end_after : c.end));
        OA_CHECK(std::string_view(table.labels[0].name) == "kept");
    }
}

// Reference cases, generated: set wzsszhhryz, 1 case. Do not edit by hand.
struct MatchFlagCase {
    uint32_t flag{};
    bool flag_written{};
    uint32_t flag_after{};
};

inline constexpr MatchFlagCase match_flag_cases[] = {
    {257u, true, 1u},
};
// End of reference cases wzsszhhryz.

// Reference cases, generated: set stpvsphgnv, 1 case. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DirectivesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DirectivesCase {
    /// Index into directives_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DirectivesCase directives_cases[] = {
    {0, 3},
};

enum DirectivesCalled : uint8_t { directives_calls_bind };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DirectivesCall {
    DirectivesCalled called{};
    uint8_t argument_count{};
    DirectivesRef arguments[3]{};
    DirectivesRef result{};
};

inline constexpr DirectivesCall directives_calls[] = {
    {directives_calls_bind, 3, {{-3, 0}, {-3, 0}, {-1, 8}}, {-1, 0}},
    {directives_calls_bind, 3, {{-3, 0}, {-3, 0}, {-1, 8}}, {-1, 0}},
    {directives_calls_bind, 3, {{-3, 0}, {-3, 0}, {-1, 8}}, {-1, 0}},
};
// End of reference cases stpvsphgnv.

/// The command table of a match that has registered nothing yet.
struct EmptyMatch {
    KingdomsGame game{};
    oa::kingdoms::netgame::records::RecordSession session{game};
    MatchCommands commands{session};
};

void check_directives() {
    for (const auto& c : match_flag_cases) {
        auto flag = c.flag;
        core_set_quality_match_flag(flag);
        OA_CHECK(flag == c.flag_after);
    }
    for (const auto& c : directives_cases) {
        EmptyMatch match;
        const auto& table = match.commands.state.table;
        core_add_debug_vars(match.commands);
        OA_CHECK(table.count == c.call_count);
        const char* names[]{"plan", "weight", "limit"};
        constexpr oa_ref32 before = unit_command_count + match_command_count;
        for (oa_ref32 i = 0; i < c.call_count; ++i) {
            const auto& call = directives_calls[c.first_call + i];
            OA_CHECK(call.called == directives_calls_bind && call.argument_count == 3);
            const auto rows = table.rows.first(table.count);
            const auto row = std::ranges::find_if(rows, [&](const CommandBinding& each) {
                const oa_ref32 name = each.name;
                return name == before + i + 1;
            });
            OA_CHECK(row != rows.end());
            if (row == rows.end())
                continue;
            OA_CHECK(std::string_view(table.names[before + i]) == names[i]);
            OA_CHECK(row->mask == call.arguments[2].offset);
            OA_CHECK(row->handler != 0 && table.handlers[row->handler - 1] != nullptr);
        }
    }
}

// Reference cases, generated: set vsqxqjzmtw, 8 cases. Do not edit by hand.
enum ActionTextBuffer : int8_t {
    action_text_actor,
    action_text_order,
    action_text_labels,
    action_text_words,
    action_text_table,
    action_text_entry
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ActionTextRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ActionTextCase {
    const char* name{};
    ActionTextRef unit{};
    ActionTextRef actor_first{};
    uint8_t order_kind{};
    ActionTextRef labels_ready{};
    ActionTextRef labels_start{};
    ActionTextRef labels_build{};
    ActionTextRef labels_last{};
    ActionTextRef table_begin{};
    ActionTextRef table_end{};
    ActionTextRef entry_key{};
    ActionTextRef entry_value{};
    ActionTextRef rows{};
    ActionTextRef catalog{};
    ActionTextRef result{};
};

inline constexpr ActionTextCase action_text_cases[] = {
    {"no unit",
     {-1, 0},
     {action_text_order, 0},
     27u,
     {action_text_words, 0},
     {action_text_words, 2},
     {action_text_words, 4},
     {action_text_words, 6},
     {action_text_entry, 0},
     {action_text_entry, 8},
     {action_text_words, 4},
     {action_text_words, 8},
     {action_text_labels, 0},
     {action_text_table, 0},
     {action_text_words, 0}},
    {"no order",
     {action_text_actor, 0},
     {-1, 0},
     27u,
     {action_text_words, 0},
     {action_text_words, 2},
     {action_text_words, 4},
     {action_text_words, 6},
     {action_text_entry, 0},
     {action_text_entry, 8},
     {action_text_words, 4},
     {action_text_words, 8},
     {action_text_labels, 0},
     {action_text_table, 0},
     {action_text_words, 0}},
    {"ready",
     {action_text_actor, 0},
     {action_text_order, 0},
     0u,
     {action_text_words, 0},
     {action_text_words, 2},
     {action_text_words, 4},
     {action_text_words, 6},
     {action_text_entry, 0},
     {action_text_entry, 8},
     {action_text_words, 4},
     {action_text_words, 8},
     {action_text_labels, 0},
     {action_text_table, 0},
     {action_text_words, 0}},
    {"first named",
     {action_text_actor, 0},
     {action_text_order, 0},
     1u,
     {action_text_words, 0},
     {action_text_words, 2},
     {action_text_words, 4},
     {action_text_words, 6},
     {action_text_entry, 0},
     {action_text_entry, 8},
     {action_text_words, 4},
     {action_text_words, 8},
     {action_text_labels, 0},
     {action_text_table, 0},
     {action_text_words, 2}},
    {"translated",
     {action_text_actor, 0},
     {action_text_order, 0},
     27u,
     {action_text_words, 0},
     {action_text_words, 2},
     {action_text_words, 4},
     {action_text_words, 6},
     {action_text_entry, 0},
     {action_text_entry, 8},
     {action_text_words, 4},
     {action_text_words, 8},
     {action_text_labels, 0},
     {action_text_table, 0},
     {action_text_words, 8}},
    {"no catalogue",
     {action_text_actor, 0},
     {action_text_order, 0},
     27u,
     {action_text_words, 0},
     {action_text_words, 2},
     {action_text_words, 4},
     {action_text_words, 6},
     {action_text_entry, 0},
     {action_text_entry, 8},
     {action_text_words, 4},
     {action_text_words, 8},
     {action_text_labels, 0},
     {-1, 0},
     {action_text_words, 4}},
    {"last",
     {action_text_actor, 0},
     {action_text_order, 0},
     76u,
     {action_text_words, 0},
     {action_text_words, 2},
     {action_text_words, 4},
     {action_text_words, 6},
     {action_text_entry, 0},
     {action_text_entry, 8},
     {action_text_words, 4},
     {action_text_words, 8},
     {action_text_labels, 0},
     {action_text_table, 0},
     {action_text_words, 6}},
    {"null key",
     {action_text_actor, 0},
     {action_text_order, 0},
     42u,
     {action_text_words, 0},
     {action_text_words, 2},
     {action_text_words, 4},
     {action_text_words, 6},
     {action_text_entry, 0},
     {action_text_entry, 8},
     {action_text_words, 4},
     {action_text_words, 8},
     {action_text_labels, 0},
     {action_text_table, 0},
     {-1, 0}},
};
// End of reference cases vsqxqjzmtw.

void check_action_text() {
    for (const auto& c : action_text_cases) {
        char words[] = "A\0B\0C\0D\0E";
        const auto word = [&](ActionTextRef ref) -> char* {
            return ref.buffer == action_text_words ? words + ref.offset : nullptr;
        };
        StatusTable table{};
        table.count = 77;
        table.labels[0].status_key = word(c.labels_ready);
        table.labels[1].status_key = word(c.labels_start);
        table.labels[27].status_key = word(c.labels_build);
        table.labels[76].status_key = word(c.labels_last);
        data::languages::TranslationEntry entry{word(c.entry_key), word(c.entry_value)};
        data::languages::TranslationTable language{};
        if (c.catalog.buffer == action_text_table) {
            language.entries = &entry;
            language.count = 1;
        }
        KingdomsUnit unit{};
        unit.node_list = c.actor_first.buffer == action_text_order ? 1 : 0;
        sim::orders::KingdomsOrder slots[2]{};
        slots[1].kind = c.order_kind;
        sim::orders::OrderStore store{slots, nullptr, 2};
        sim::orders::OrderQueueEnv queue{};
        queue.orders = &store;
        const auto* actor = c.unit.buffer == action_text_actor ? &unit : nullptr;
        OA_CHECK(text_lookup_indexed_string(actor, queue, table, language) == word(c.result));
    }
}

/// An order kind's record is its registered label, found at the kind's index.
void check_kind_records() {
    StatusTable table{};
    table.register_orders();
    const auto& move = sim_named_record_at(table, table.find("Move_Ground"));
    OA_CHECK(std::strcmp(move.name, "Move_Ground") == 0);
    OA_CHECK(move.options == 18 && move.script.code == 14);
    const auto& reclaim = sim_named_record_at(table, table.find("ReclaimArea"));
    OA_CHECK(reclaim.options == 34 && reclaim.script.code == 11);
}

void check_registered_labels() {
    struct Expected {
        const char* name{};
        const char* key{};
        uint8_t overlay{};
        uint32_t options{};
        uint32_t handler{};
        uint8_t code{};
        uint32_t marks{};
        uint32_t token{};
    };

    constexpr Expected expected[] = {
        {"", "UNITMISSIONCODE_READY", 0, 0, 1, 15, 0x00000000, 1},
        {"Activate", "UNITMISSIONCODE_ACTIVATE", 0, 0, 56, 19, 0x00008060, 56},
        {"AirStrike", "UNITMISSIONCODE_AIRSTRIKE", 2, 8, 36, 2, 0x01000600, 36},
        {"AirToAir", "UNITMISSIONCODE_AIRATTACK", 2, 8, 37, 1, 0x01000200, 37},
        {"AirToGround", "UNITMISSIONCODE_AIRATTACK", 2, 8, 38, 1, 0x01000200, 38},
        {"AirToGroundHover", "UNITMISSIONCODE_AIRATTACK", 2, 8, 39, 1, 0x01000200, 39},
        {"Attack_Chase", "UNITMISSIONCODE_ATTACK", 2, 24, 11, 1, 0x01000280, 11},
        {"Attack_Kamikaze", "UNITMISSIONCODE_ATTACK", 2, 24, 13, 1, 0x01000600, 13},
        {"Attack_Melee", "UNITMISSIONCODE_ATTACK", 2, 24, 12, 1, 0x01000280, 12},
        {"Attack_NoMove", "UNITMISSIONCODE_ATTACK", 2, 8, 55, 1, 0x00000280, 55},
        {"AttackSpecial", "UNITMISSIONCODE_ATTACK", 2, 24, 14, 1, 0x01000680, 14},
        {"AttackUType", "UNITMISSIONCODE_ATTACK", 0, 0, 73, 19, 0x00000004, 73},
        {"BeCarried", "UNITMISSIONCODE_BEINGTRANSPORTED", 0, 0, 69, 19, 0x00000024, 69},
        {"BuildingBuild", "UNITMISSIONCODE_BUILD", 0, 0, 63, 19, 0x0008010c, 63},
        {"BuildWeapon", "UNITMISSIONCODE_BUILD", 0, 0, 64, 19, 0x00060140, 64},
        {"Cloak_Off", "UNITMISSIONCODE_DECLOAK", 0, 0, 59, 19, 0x00008060, 59},
        {"Cloak_On", "UNITMISSIONCODE_CLOAK", 0, 0, 58, 19, 0x00008060, 58},
        {"Deactivate", "UNITMISSIONCODE_DEACTIVATE", 0, 0, 57, 19, 0x00008060, 57},
        {"Facing", "UNITMISSIONCODE_FACING", 0, 0, 25, 0, 0x01000000, 25},
        {"FacingNoFormation", "UNITMISSIONCODE_FACING", 0, 0, 25, 0, 0x00000000, 26},
        {"Follow_Ground", "UNITMISSIONCODE_GUARD", 1, 18, 9, 5, 0x03000200, 9},
        {"GetBuilt", "UNITMISSIONCODE_BEINGBUILT", 0, 0, 68, 19, 0x00000224, 68},
        {"Ground_Pickup", "UNITMISSIONCODE_LOAD", 2, 8, 17, 12, 0x01000200, 17},
        {"Ground_Unload", "UNITMISSIONCODE_UNLOAD", 2, 8, 18, 13, 0x01000400, 18},
        {"Guard_NoMove", "UNITMISSIONCODE_READY", 0, 0, 74, 19, 0x00000020, 74},
        {"HelpBuild", "UNITMISSIONCODE_BUILD", 2, 24, 20, 6, 0x00080208, 20},
        {"MakeSelectable", "UNITMISSIONCODE_AVAILABLE", 0, 0, 70, 19, 0x00000004, 70},
        {"MobileBuild", "UNITMISSIONCODE_BUILD", 3, 19, 19, 0, 0x00080508, 19},
        {"Move_Ground", "UNITMISSIONCODE_MOVE", 1, 18, 7, 14, 0x03000400, 7},
        {"Move_Ground_Formation", "UNITMISSIONCODE_STANDBY", 1, 18, 5, 14, 0x11000400, 5},
        {"Move_Ground_FormationStandby", "UNITMISSIONCODE_STANDBY", 1, 18, 5, 14, 0x15000400, 6},
        {"Move_Seek_Pickup", "UNITMISSIONCODE_SEEKTRANSPORT", 1, 18, 8, 14, 0x01000200, 8},
        {"Paralyze", "UNITMISSIONCODE_PARALYZED", 0, 0, 67, 19, 0x00000024, 67},
        {"Park", "UNITMISSIONCODE_PARK", 0, 0, 15, 14, 0x00000200, 15},
        {"Patrol", "UNITMISSIONCODE_PATROL", 1, 18, 16, 7, 0x03000410, 16},
        {"QMove", "UNITMISSIONCODE_READYORDERS", 1, 2, 76, 14, 0x00000400, 76},
        {"QPatrol", "UNITMISSIONCODE_READYORDERS", 1, 2, 76, 7, 0x00000400, 77},
        {"Reclaim", "UNITMISSIONCODE_RECLAIM", 1, 18, 23, 11, 0x00000800, 23},
        {"ReclaimArea", "UNITMISSIONCODE_RECLAIMAREA", 4, 34, 24, 11, 0x00000000, 24},
        {"RepairUnit", "UNITMISSIONCODE_REPAIR", 1, 18, 21, 6, 0x00080200, 21},
        {"Resurrect", "UNITMISSIONCODE_RESURRECT", 1, 18, 22, 10, 0x00000800, 22},
        {"SelfDestruct", "UNITMISSIONCODE_SELFDESTRUCT", 0, 0, 65, 19, 0x00020040, 65},
        {"SelfDestructFG", "UNITMISSIONCODE_SELFDESTRUCT", 0, 0, 65, 19, 0x00000000, 66},
        {"SelfRepair", "UNITMISSIONCODE_REPAIR", 0, 0, 75, 19, 0x00000204, 75},
        {"Standby", "UNITMISSIONCODE_STANDBY", 0, 16, 2, 15, 0x05010000, 2},
        {"Standby_Mine", "UNITMISSIONCODE_STANDBY", 0, 16, 3, 15, 0x00010000, 3},
        {"Standby_Wander", "UNITMISSIONCODE_WANDER", 0, 16, 4, 15, 0x00010000, 4},
        {"Standing_FireOrder", "UNITMISSIONCODE_ACKNOWLEDGE", 0, 0, 61, 19, 0x00008060, 61},
        {"Standing_MoveOrder", "UNITMISSIONCODE_ACKNOWLEDGE", 0, 0, 60, 19, 0x00008060, 60},
        {"Standing_UnitOrder", "UNITMISSIONCODE_ACKNOWLEDGE", 0, 0, 62, 19, 0x00008060, 62},
        {"Stop", "UNITMISSIONCODE_STOP", 0, 0, 54, 19, 0x00000000, 54},
        {"Suppress", "UNITMISSIONCODE_SUPPRESS", 2, 24, 10, 1, 0x01000410, 10},
        {"VTOL_Evade", "UNITMISSIONCODE_EVADE", 0, 0, 46, 19, 0x01000200, 46},
        {"VTOL_Follow", "UNITMISSIONCODE_GUARD", 1, 2, 34, 5, 0x01000200, 34},
        {"VTOL_GetRepaired", "UNITMISSION_READY", 0, 0, 49, 19, 0x00000200, 49},
        {"VTOL_HelpBuild", "UNITMISSIONCODE_BUILD", 2, 8, 41, 6, 0x00080208, 41},
        {"VTOL_LandIfCan", "UNITMISSIONCODE_LAND", 0, 0, 50, 19, 0x05000400, 50},
        {"VTOL_Landing", "UNITMISSIONCODE_MOVE", 2, 8, 31, 14, 0x01000600, 31},
        {"VTOL_MobileBuild", "UNITMISSIONCODE_BUILD", 3, 3, 40, 0, 0x00080508, 40},
        {"VTOL_Move", "UNITMISSIONCODE_MOVE", 1, 2, 30, 14, 0x01000402, 30},
        {"VTOL_Move_Formation", "UNITMISSIONCODE_FORMATION", 1, 2, 28, 14, 0x01000402, 28},
        {"VTOL_Move_FormationStandby", "UNITMISSIONCODE_FORMATION", 1, 2, 28, 14, 0x05000402, 29},
        {"VTOL_Patrol", "UNITMISSIONCODE_PATROL", 1, 2, 35, 7, 0x01000412, 35},
        {"VTOL_Pickup", "UNITMISSIONCODE_LOAD", 2, 8, 32, 12, 0x01000200, 32},
        {"VTOL_Reclaim", "UNITMISSIONCODE_RECLAIM", 1, 2, 44, 11, 0x00000800, 44},
        {"VTOL_ReclaimArea", "UNITMISSIONCODE_RECLAIMAREA", 1, 34, 45, 11, 0x00000000, 45},
        {"VTOL_RepairUnit", "UNITMISSIONCODE_REPAIR", 1, 2, 42, 6, 0x00080200, 42},
        {"VTOL_Resurrect", "UNITMISSIONCODE_RESURRECT", 1, 2, 43, 10, 0x00000800, 43},
        {"VTOL_SeekAttack", "UNITMISSIONCODE_SEEKATTACK", 0, 0, 47, 19, 0x01000600, 47},
        {"VTOL_SeekGuard", "UNITMISSIONCODE_SEEKGUARD", 0, 0, 48, 19, 0x01000600, 48},
        {"VTOL_Standby", "UNITMISSIONCODE_STANDBY", 0, 0, 27, 15, 0x05010000, 27},
        {"VTOL_StepOut", "UNITMISSIONCODE_AVOIDAIRTRAFFIC", 0, 0, 51, 14, 0x01000000, 51},
        {"VTOL_StepOutNoFormation",
         "UNITMISSIONCODE_AVOIDAIRTRAFFIC",
         0,
         0,
         51,
         14,
         0x00000000,
         53},
        {"VTOL_StepOutStandby", "UNITMISSIONCODE_AVOIDAIRTRAFFIC", 0, 0, 51, 14, 0x05000000, 52},
        {"VTOL_Unload", "UNITMISSIONCODE_UNLOAD", 2, 8, 33, 13, 0x01000400, 33},
        {"Wait", "UNITMISSIONCODE_WAIT", 0, 0, 71, 19, 0x00000004, 71},
        {"WaitForAttack", "UNITMISSIONCODE_WAITATTACK", 0, 0, 72, 19, 0x00000204, 72},
    };
    const auto check_block = [](const auto& cases, const auto& calls, const auto& labels) {
        for (const auto& c : cases) {
            OA_CHECK(c.call_count == 1);
            const auto& append = calls[c.first_call];
            OA_CHECK(append.argument_count == 2);
            OA_CHECK(append.arguments[0].buffer == -3);
            OA_CHECK(append.arguments[1].offset == static_cast<int64_t>(labels.size()));
            StatusTable table{};
            console_insert_status_labels(table, labels);
            OA_CHECK(table.count == labels.size());
        }
    };
    check_block(ground_block_cases, ground_block_calls, ground_labels);
    check_block(air_block_cases, air_block_calls, air_labels);
    check_block(orders_block_cases, orders_block_calls, order_labels);
    const std::span<const StatusLabel> blocks[]{
        ready_labels, ground_labels, air_labels, order_labels
    };
    for (const auto& c : register_block_cases) {
        StatusTable table{};
        OA_CHECK(c.call_count == 5);
        for (std::size_t index = 0; index < std::size(blocks); ++index) {
            const auto& call = register_block_calls[c.first_call + index];
            OA_CHECK(call.called == register_block_calls_append);
            OA_CHECK(call.arguments[1].offset == static_cast<int64_t>(blocks[index].size()));
        }
        OA_CHECK(register_block_calls[c.first_call + 4].called == register_block_calls_directives);
        EmptyMatch match;
        core_register_status_labels(table, match.commands);
        OA_CHECK(match.commands.state.table.count == 3);
        OA_CHECK(table.count == 77);
        for (std::size_t i = 0; i < std::size(expected); ++i) {
            const auto& label = table.labels[i];
            const auto& e = expected[i];
            OA_CHECK(label.name && std::string_view(label.name) == e.name);
            OA_CHECK(label.status_key && std::string_view(label.status_key) == e.key);
            OA_CHECK(static_cast<uint8_t>(label.overlay) == e.overlay);
            OA_CHECK(label.options == e.options);
            OA_CHECK(label.script.handler == e.handler);
            OA_CHECK(label.script.code == e.code);
            OA_CHECK(label.script.marks == e.marks);
            OA_CHECK(label.script.name == e.token);
        }
    }
}

struct Screen {
    ConsoleDialog dialog{};
    KingdomsSingleEdit edit{};
    KingdomsNetPlayerSetup setup[10]{};
    KingdomsUi interface{};
    KingdomsDrawPrefix draw{};
    oa_ref32 cursors[21]{};
    oa_ref32 child{};
    oa_ref32 methods{};
    char name[14]{"ConsoleString"};
    std::string path{};
    std::string kind{};
    std::vector<OpenConsoleCalled> calls{};
    std::vector<LoadedConsoleCalled> loaded{};
    std::vector<oa_ref32> seats{};
    int32_t limit{};
    int placements{};
};

Screen& screen(void* p) {
    return *static_cast<Screen*>(p);
}

screens::ScreenHooks screen_hooks(Screen& s) {
    screens::ScreenHooks h{};
    h.context = &s;
    h.construct_dialog = [](void* p, KingdomsWindow& w) {
        auto& f = screen(p);
        OA_CHECK(static_cast<void*>(&w) == static_cast<void*>(&f.dialog));
        f.calls.push_back(open_console_calls_base);
        f.loaded.push_back(loaded_console_calls_construct);
    };
    h.create_brush =
        [](void* p, int32_t red, int32_t green, int32_t blue, int32_t alpha) -> oa_ref32 {
        screen(p).loaded.push_back(loaded_console_calls_brush);
        const auto& brush = loaded_console_calls[1];
        OA_CHECK(red == brush.arguments[1].offset && green == brush.arguments[2].offset);
        OA_CHECK(blue == brush.arguments[3].offset && alpha == brush.arguments[4].offset);
        return static_cast<oa_ref32>(brush.result.offset);
    };
    h.cursors = [](void* p) -> std::span<const oa_ref32> { return screen(p).cursors; };
    h.cursor.context = &s;
    h.cursor.interface.context = &s;
    h.cursor.interface.acquire = [](void* p) -> KingdomsUi& { return screen(p).interface; };
    h.cursor.interface.release = [](void*) {};
    h.cursor.acquire = [](void* p) -> KingdomsDrawPrefix& { return screen(p).draw; };
    h.cursor.drawing = [](void*, KingdomsDrawPrefix&) -> uint8_t { return 1; };
    h.cursor.cursor = [](void*, KingdomsUi&) { return 0; };
    h.cursor.select = [](void*, oa_ref32) {};
    h.cursor.release = [](void*) {};
    h.apply_cursor = [](void*, oa_ref32) {};
    h.file_size = [](void* p, const char* path) {
        screen(p).path = path;
        return 1u;
    };
    h.take_bytes = [](void*, uint32_t) { return 1u; };
    h.read_file = [](void*, const char*, oa_ref32, uint32_t, uint32_t) {};
    h.make_stream = [](void*, uint32_t) { return 2u; };
    h.open_stream = [](void*, oa_ref32, oa_ref32, uint32_t, int32_t, int32_t) {};
    h.prepare_load = [](void*, oa_ref32, int32_t*) {};
    h.load_dialog = [](void* p, KingdomsWindow& w, oa_ref32) {
        auto& f = screen(p);
        f.calls.push_back(open_console_calls_load);
        f.loaded.push_back(loaded_console_calls_load);
        OA_CHECK(static_cast<void*>(&w) == static_cast<void*>(&f.dialog));
        OA_CHECK(w.calls == f.methods);
        w.children_begin = 128;
        w.children_end = 132;
    };
    h.finish_stream = [](void*, oa_ref32) {};
    h.destroy_stream = [](void*, oa_ref32, int32_t) {};
    h.release_bytes = [](void*, oa_ref32) {};
    h.find_child = [](void*, KingdomsWindow*, const char*, const char*) -> KingdomsWindow* {
        return nullptr;
    };
    h.set_active = [](void*, KingdomsWindow&, oa_ref32) {};
    h.view_size = [](void*) { return profiles::ViewSize{640, 480}; };
    h.windows.context = &s;
    h.windows.move = [](void* p, KingdomsWindow&, int32_t, int32_t) { ++screen(p).placements; };
    h.parent_enabled = [](void*, const KingdomsWindow&) -> uint8_t { return 1; };
    h.text_lock = [](void*) { return 1u; };
    h.text_acquire = [](void*, oa_ref32) {};
    h.text_release = [](void*, oa_ref32) {};
    h.help_caption = [](void*, oa_ref32, oa_ref32, int32_t*) { return ""; };
    h.reserve_text = [](void*, KingdomsStringObject&, uint32_t, int32_t) { return false; };
    h.release_caption = [](void*, const char*) {};
    h.clear_caption = [](void*, KingdomsWindow&, int32_t) {};
    return h;
}

gui::DesktopRecords desktop_for(Screen& s) {
    gui::DesktopRecords d{};
    d.store.context = &s;
    d.store.bytes = [](void* p, oa_ref32 ref) {
        auto& f = screen(p);
        if (ref == 128)
            return reinterpret_cast<uint8_t*>(&f.child);
        OA_CHECK(ref == f.child);
        return reinterpret_cast<uint8_t*>(&f.edit);
    };
    d.store.reference_of = [](void* p, const void* item) {
        OA_CHECK(item == &screen(p).edit);
        return screen(p).child;
    };
    d.store.name_text = [](void* p, oa_ref32 ref) {
        OA_CHECK(ref == 1);
        return screen(p).name;
    };
    d.hooks.context = &s;
    d.hooks.is_class = [](void* p, oa_ref32 ref, const char* name) {
        auto& f = screen(p);
        OA_CHECK(ref == f.child);
        f.calls.push_back(open_console_calls_find);
        f.loaded.push_back(loaded_console_calls_find);
        f.kind = name;
        return f.kind == "SingleEdit";
    };
    return d;
}

void check_console() {
    for (const auto& c : loaded_console_cases) {
        auto game = std::make_unique<KingdomsGame>();
        Screen f{};
        const uint8_t roles[]{
            c.roles_role0,
            c.roles_role1,
            c.roles_role2,
            c.roles_role3,
            c.roles_role4,
            c.roles_role5,
            c.roles_role6,
            c.roles_role7,
            c.roles_role8,
            c.roles_role9
        };
        constexpr uint32_t occupied[]{1, 0, 1, 1, 1, 1, 1, 1, 1, 256};
        constexpr uint8_t statuses[]{2, 2, 2, 1, 4, 3, 2, 3, 3, 3};
        constexpr uint16_t limits[]{0, 0, 1, 1, 1, 0, 0, 256, 1, 1};
        constexpr uint32_t positions[]{0, 0, 0, 0, 0, 0, 65536, 1, 0, 0};
        constexpr uint8_t indices[]{0, 1, 2, 3, 4, 10, 6, 7, 8, 9};
        for (uint32_t i = 0; i < 10; ++i) {
            auto& seat = game->players[i];
            seat.occupied = occupied[i];
            seat.player_info = occupied[i] ? i + 1 : 0;
            seat.status = statuses[i];
            seat.index = indices[i];
            seat.units_built = positions[i];
            seat.unit_limit = limits[i];
            f.setup[i].role = roles[i];
        }
        f.edit.window.name = 1;
        std::fill_n(f.dialog.command_recipients, 10, uint8_t{165});
        std::fill_n(f.dialog.chat_recipients, 10, uint8_t{165});
        f.dialog.window.width = c.dialog_width;
        f.dialog.editing = c.dialog_editing;
        f.dialog.edit = 0xa5a5a5a5;
        ConsoleDialog expected = f.dialog;
        KingdomsSingleEdit edit = f.edit;
        for (const auto& change :
             std::span(loaded_console_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(
                change.buffer == loaded_console_dialog || change.buffer == loaded_console_edit
            );
            auto* bytes = change.buffer == loaded_console_dialog
                              ? reinterpret_cast<uint8_t*>(&expected)
                              : reinterpret_cast<uint8_t*>(&edit);
            bytes[change.offset] = change.value;
        }
        f.methods = expected.window.calls;
        f.child = expected.edit;
        ConsoleOpenHooks hooks{};
        hooks.context = &f;
        hooks.console_calls = f.methods;
        hooks.setup = [](void* p, oa_ref32 info) -> const KingdomsNetPlayerSetup& {
            auto& fixture = screen(p);
            fixture.seats.push_back(info);
            OA_CHECK(info >= 1 && info <= 10);
            return fixture.setup[(info - 1) % 10];
        };
        hooks.set_length_limit = [](void* p, KingdomsSingleEdit& line, int32_t limit) {
            auto& fixture = screen(p);
            fixture.calls.push_back(open_console_calls_limit);
            OA_CHECK(&line == &fixture.edit);
            OA_CHECK(fixture.dialog.edit == fixture.child);
            OA_CHECK(line.scrolls == 0);
            fixture.limit = limit;
            line.length_limit = std::max(0, limit);
        };
        screens::ScreenMenuState menu{};
        auto& result =
            console_construct_dialog(f.dialog, *game, menu, screen_hooks(f), desktop_for(f), hooks);
        OA_CHECK(c.result.buffer == loaded_console_dialog && &result == &f.dialog);
        OA_CHECK(f.path == "guis\\Console.gui");
        OA_CHECK(f.kind == "SingleEdit");
        OA_CHECK(f.placements == 1 && menu.counted_dialogs == 1);
        OA_CHECK((f.seats == std::vector<oa_ref32>{1, 3, 4, 5, 6, 7, 8, 9, 10}));
        OA_CHECK(std::memcmp(&result, &expected, sizeof expected) == 0);
        OA_CHECK(std::memcmp(&f.edit, &edit, sizeof edit) == 0);
        OA_CHECK(f.loaded.size() == c.call_count);
        for (std::size_t i = 0; i < std::min<std::size_t>(f.loaded.size(), c.call_count); ++i)
            OA_CHECK(f.loaded[i] == loaded_console_calls[c.first_call + i].called);
        for (const auto& open : open_console_cases) {
            OA_CHECK(result.window.width == open.dialog_width);
            OA_CHECK(open.result.buffer == open_console_dialog && &result == &f.dialog);
            OA_CHECK(f.calls.size() == open.call_count);
            const auto calls =
                std::span(open_console_calls).subspan(open.first_call, open.call_count);
            for (std::size_t i = 0; i < std::min(f.calls.size(), calls.size()); ++i)
                OA_CHECK(f.calls[i] == calls[i].called);
            screens::HelpDialog base{};
            std::memcpy(static_cast<void*>(&base), &result, sizeof base);
            OA_CHECK(base.count_when_open == calls[0].arguments[1].offset);
            OA_CHECK(base.place_when_open == calls[0].arguments[2].offset);
            OA_CHECK(base.dismiss_on_close == calls[0].arguments[3].offset);
            OA_CHECK(f.limit == calls[3].arguments[1].offset);
            for (const auto& change :
                 std::span(open_console_changes).subspan(open.first_change, open.change_count)) {
                const auto* bytes = change.buffer == open_console_dialog
                                        ? reinterpret_cast<const uint8_t*>(&result)
                                        : reinterpret_cast<const uint8_t*>(&f.edit);
                OA_CHECK(bytes[change.offset] == change.value);
            }
        }
    }
}

void check_not_implemented_names() {
    const auto names = oa::kingdoms::ui::console::not_implemented_routines();
    std::printf("not implemented %zu\n", names.size());
    for (const std::string_view name : names) {
        std::fwrite(name.data(), 1, name.size(), stdout);
        std::fputc('\n', stdout);
    }
    OA_CHECK(names.empty());
}

void check_label_counts() {
    using namespace oa::kingdoms::ui::console;
    OA_CHECK(ready_label_count == 1);
    OA_CHECK(ground_label_count == 25);
    OA_CHECK(air_label_count == 27);
    OA_CHECK(order_label_count == 24);
    OA_CHECK(ready_label_count + ground_label_count + air_label_count + order_label_count == 77);
}

// A new dialog has no edit line, and the line is a four-byte reference just past the
// editing byte, as the program lays it out on every host.
void check_dialog_starts_without_edit_line() {
    using oa::kingdoms::ui::console::ConsoleDialog;
    const ConsoleDialog dialog{};
    OA_CHECK(dialog.edit == 0);
    OA_CHECK(dialog.editing == 0);
    OA_CHECK(sizeof dialog.edit == 4);
    OA_CHECK(sizeof(ConsoleDialog) == 0xba);
}

#ifndef _WIN32
// The call proves the printer ends the program and
// writes the name it was given.
void check_ends_the_program(void (*operation)(), const char* message) {
    int pipe_ends[2] = {-1, -1};
    if (pipe(pipe_ends) != 0) {
        OA_CHECK(false);
        return;
    }
    std::fflush(stdout);
    const pid_t child = fork();
    if (child < 0) {
        close(pipe_ends[0]);
        close(pipe_ends[1]);
        OA_CHECK(false);
        return;
    }
    if (child == 0) {
        if (dup2(pipe_ends[1], STDERR_FILENO) != -1)
            operation();
        _exit(1);
    }
    close(pipe_ends[1]);
    char text[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof text) {
        const ssize_t got = read(pipe_ends[0], text + filled, sizeof text - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_ends[0]);
    text[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFSIGNALED(status));
    OA_CHECK(WTERMSIG(status) == SIGABRT);
    OA_CHECK(std::strstr(text, message) != nullptr);
}
#endif

} // namespace

int main() {
    check_not_implemented_names();
    check_label_counts();
    check_display_keys();
    check_label_order();
    check_directives();
    check_registered_labels();
    check_action_text();
    check_kind_records();
    check_console();
    check_dialog_starts_without_edit_line();
#ifndef _WIN32
    check_ends_the_program([] { not_implemented("pending"); }, "not implemented: pending");
    check_ends_the_program(
        [] {
            EmptyMatch match;
            match.commands.rows.fill({1, 1, 0});
            match.commands.state.table.count = match.commands.rows.size();
            core_add_debug_vars(match.commands);
        },
        "not implemented: command table full"
    );
    check_ends_the_program(
        [] {
            StatusTable table{};
            console_insert_status_labels(table, ready_labels);
            console_insert_status_labels(table, ground_labels);
            console_insert_status_labels(table, air_labels);
            console_insert_status_labels(table, order_labels);
            console_insert_status_labels(table, ready_labels);
        },
        "status label table full"
    );
    check_ends_the_program(
        [] {
            StatusTable table{};
            table.register_orders();
            (void)sim_named_record_at(table, static_cast<uint8_t>(table.count));
        },
        "not implemented: order kind"
    );
#endif
    return oa::test::check_exit_status();
}
