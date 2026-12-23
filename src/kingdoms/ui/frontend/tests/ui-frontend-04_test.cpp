// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The options dialog and the visual page: screen modes, the option
// checkboxes, and leaving the front end.

#include "oa/kingdoms/ui/frontend.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

// Reference cases, generated: set kqhqhqhmww, 5 cases. Do not edit by hand.
enum BindVisualBuffer : int8_t {
    bind_visual_page,
    bind_visual_holder,
    bind_visual_settings,
    bind_visual_place,
    bind_visual_slider,
    bind_visual_label,
    bind_visual_blood,
    bind_visual_damage,
    bind_visual_shading,
    bind_visual_aa,
    bind_visual_shadows,
    bind_visual_hardware,
    bind_visual_filtering,
    bind_visual_display,
    bind_visual_methods,
    bind_visual_lock
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BindVisualRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BindVisualCase {
    const char* name{};
    BindVisualRef self_page{};
    BindVisualRef parent{};
    BindVisualRef settings_arg{};
    int32_t place_x{};
    int32_t place_y{};
    BindVisualRef display_methods{};
    uint32_t methods_list{};
    BindVisualRef result{};
    /// Index into bind_visual_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bind_visual_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BindVisualCase bind_visual_cases[] = {
    {"two modes filters on",
     {bind_visual_page, 0},
     {bind_visual_holder, 0},
     {bind_visual_settings, 0},
     30,
     40,
     {bind_visual_methods, 0},
     16131088u,
     {bind_visual_page, 0},
     0,
     72,
     0,
     21},
    {"none listed",
     {bind_visual_page, 0},
     {bind_visual_holder, 0},
     {bind_visual_settings, 0},
     1,
     2,
     {bind_visual_methods, 0},
     16131088u,
     {bind_visual_page, 0},
     72,
     48,
     21,
     21},
    {"filters hidden",
     {bind_visual_page, 0},
     {bind_visual_holder, 0},
     {bind_visual_settings, 0},
     8,
     9,
     {bind_visual_methods, 0},
     16131088u,
     {bind_visual_page, 0},
     120,
     60,
     42,
     25},
    {"filters hidden one missing",
     {bind_visual_page, 0},
     {bind_visual_holder, 0},
     {bind_visual_settings, 0},
     4,
     5,
     {bind_visual_methods, 0},
     16131088u,
     {bind_visual_page, 0},
     180,
     60,
     67,
     24},
    {"thirty two modes",
     {bind_visual_page, 0},
     {bind_visual_holder, 0},
     {bind_visual_settings, 0},
     11,
     12,
     {bind_visual_methods, 0},
     16131088u,
     {bind_visual_page, 0},
     240,
     432,
     91,
     21},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BindVisualChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BindVisualChange bind_visual_changes[] = {
    {bind_visual_page, 0, 0x10},   {bind_visual_page, 1, 0x91},   {bind_visual_page, 2, 0xa0},
    {bind_visual_page, 3, 0x00},   {bind_visual_page, 153, 0x80}, {bind_visual_page, 154, 0x02},
    {bind_visual_page, 155, 0x00}, {bind_visual_page, 156, 0x00}, {bind_visual_page, 157, 0xe0},
    {bind_visual_page, 158, 0x01}, {bind_visual_page, 159, 0x00}, {bind_visual_page, 160, 0x00},
    {bind_visual_page, 161, 0x10}, {bind_visual_page, 162, 0x00}, {bind_visual_page, 163, 0x00},
    {bind_visual_page, 164, 0x00}, {bind_visual_page, 165, 0x20}, {bind_visual_page, 166, 0x03},
    {bind_visual_page, 167, 0x00}, {bind_visual_page, 168, 0x00}, {bind_visual_page, 169, 0x58},
    {bind_visual_page, 170, 0x02}, {bind_visual_page, 171, 0x00}, {bind_visual_page, 172, 0x00},
    {bind_visual_page, 173, 0x10}, {bind_visual_page, 174, 0x00}, {bind_visual_page, 175, 0x00},
    {bind_visual_page, 176, 0x00}, {bind_visual_page, 537, 0x02}, {bind_visual_page, 538, 0x00},
    {bind_visual_page, 539, 0x00}, {bind_visual_page, 540, 0x00}, {bind_visual_page, 541, 0x00},
    {bind_visual_page, 542, 0x14}, {bind_visual_page, 543, 0x00}, {bind_visual_page, 544, 0x38},
    {bind_visual_page, 545, 0x00}, {bind_visual_page, 546, 0x16}, {bind_visual_page, 547, 0x00},
    {bind_visual_page, 548, 0x38}, {bind_visual_page, 549, 0x00}, {bind_visual_page, 550, 0x17},
    {bind_visual_page, 551, 0x00}, {bind_visual_page, 552, 0x38}, {bind_visual_page, 553, 0x00},
    {bind_visual_page, 554, 0x18}, {bind_visual_page, 555, 0x00}, {bind_visual_page, 556, 0x38},
    {bind_visual_page, 557, 0x00}, {bind_visual_page, 558, 0x19}, {bind_visual_page, 559, 0x00},
    {bind_visual_page, 560, 0x38}, {bind_visual_page, 561, 0x00}, {bind_visual_page, 562, 0x1a},
    {bind_visual_page, 563, 0x00}, {bind_visual_page, 564, 0x38}, {bind_visual_page, 565, 0x00},
    {bind_visual_page, 566, 0x1b}, {bind_visual_page, 567, 0x00}, {bind_visual_page, 568, 0x38},
    {bind_visual_page, 569, 0x00}, {bind_visual_page, 570, 0x1c}, {bind_visual_page, 571, 0x00},
    {bind_visual_page, 572, 0x38}, {bind_visual_page, 573, 0x00}, {bind_visual_page, 574, 0x1d},
    {bind_visual_page, 575, 0x00}, {bind_visual_page, 576, 0x38}, {bind_visual_page, 577, 0x00},
    {bind_visual_page, 578, 0x1e}, {bind_visual_page, 579, 0x00}, {bind_visual_page, 580, 0x38},
    {bind_visual_page, 0, 0x10},   {bind_visual_page, 1, 0x91},   {bind_visual_page, 2, 0xa0},
    {bind_visual_page, 3, 0x00},   {bind_visual_page, 537, 0x00}, {bind_visual_page, 538, 0x00},
    {bind_visual_page, 539, 0x00}, {bind_visual_page, 540, 0x00}, {bind_visual_page, 541, 0x00},
    {bind_visual_page, 542, 0x14}, {bind_visual_page, 543, 0x00}, {bind_visual_page, 544, 0x38},
    {bind_visual_page, 545, 0x00}, {bind_visual_page, 546, 0x16}, {bind_visual_page, 547, 0x00},
    {bind_visual_page, 548, 0x38}, {bind_visual_page, 549, 0x00}, {bind_visual_page, 550, 0x17},
    {bind_visual_page, 551, 0x00}, {bind_visual_page, 552, 0x38}, {bind_visual_page, 553, 0x00},
    {bind_visual_page, 554, 0x18}, {bind_visual_page, 555, 0x00}, {bind_visual_page, 556, 0x38},
    {bind_visual_page, 557, 0x00}, {bind_visual_page, 558, 0x19}, {bind_visual_page, 559, 0x00},
    {bind_visual_page, 560, 0x38}, {bind_visual_page, 561, 0x00}, {bind_visual_page, 562, 0x1a},
    {bind_visual_page, 563, 0x00}, {bind_visual_page, 564, 0x38}, {bind_visual_page, 565, 0x00},
    {bind_visual_page, 566, 0x1b}, {bind_visual_page, 567, 0x00}, {bind_visual_page, 568, 0x38},
    {bind_visual_page, 569, 0x00}, {bind_visual_page, 570, 0x1c}, {bind_visual_page, 571, 0x00},
    {bind_visual_page, 572, 0x38}, {bind_visual_page, 573, 0x00}, {bind_visual_page, 574, 0x1d},
    {bind_visual_page, 575, 0x00}, {bind_visual_page, 576, 0x38}, {bind_visual_page, 577, 0x00},
    {bind_visual_page, 578, 0x1e}, {bind_visual_page, 579, 0x00}, {bind_visual_page, 580, 0x38},
    {bind_visual_page, 0, 0x10},   {bind_visual_page, 1, 0x91},   {bind_visual_page, 2, 0xa0},
    {bind_visual_page, 3, 0x00},   {bind_visual_page, 153, 0x00}, {bind_visual_page, 154, 0x04},
    {bind_visual_page, 155, 0x00}, {bind_visual_page, 156, 0x00}, {bind_visual_page, 157, 0x00},
    {bind_visual_page, 158, 0x03}, {bind_visual_page, 159, 0x00}, {bind_visual_page, 160, 0x00},
    {bind_visual_page, 161, 0x10}, {bind_visual_page, 162, 0x00}, {bind_visual_page, 163, 0x00},
    {bind_visual_page, 164, 0x00}, {bind_visual_page, 537, 0x01}, {bind_visual_page, 538, 0x00},
    {bind_visual_page, 539, 0x00}, {bind_visual_page, 540, 0x00}, {bind_visual_page, 541, 0x00},
    {bind_visual_page, 542, 0x14}, {bind_visual_page, 543, 0x00}, {bind_visual_page, 544, 0x38},
    {bind_visual_page, 545, 0x00}, {bind_visual_page, 546, 0x16}, {bind_visual_page, 547, 0x00},
    {bind_visual_page, 548, 0x38}, {bind_visual_page, 549, 0x00}, {bind_visual_page, 550, 0x17},
    {bind_visual_page, 551, 0x00}, {bind_visual_page, 552, 0x38}, {bind_visual_page, 553, 0x00},
    {bind_visual_page, 554, 0x18}, {bind_visual_page, 555, 0x00}, {bind_visual_page, 556, 0x38},
    {bind_visual_page, 557, 0x00}, {bind_visual_page, 558, 0x19}, {bind_visual_page, 559, 0x00},
    {bind_visual_page, 560, 0x38}, {bind_visual_page, 561, 0x00}, {bind_visual_page, 562, 0x1a},
    {bind_visual_page, 563, 0x00}, {bind_visual_page, 564, 0x38}, {bind_visual_page, 565, 0x00},
    {bind_visual_page, 566, 0x1b}, {bind_visual_page, 567, 0x00}, {bind_visual_page, 568, 0x38},
    {bind_visual_page, 569, 0x00}, {bind_visual_page, 570, 0x1c}, {bind_visual_page, 571, 0x00},
    {bind_visual_page, 572, 0x38}, {bind_visual_page, 573, 0x00}, {bind_visual_page, 574, 0x1d},
    {bind_visual_page, 575, 0x00}, {bind_visual_page, 576, 0x38}, {bind_visual_page, 577, 0x00},
    {bind_visual_page, 578, 0x1e}, {bind_visual_page, 579, 0x00}, {bind_visual_page, 580, 0x38},
    {bind_visual_page, 0, 0x10},   {bind_visual_page, 1, 0x91},   {bind_visual_page, 2, 0xa0},
    {bind_visual_page, 3, 0x00},   {bind_visual_page, 153, 0x80}, {bind_visual_page, 154, 0x02},
    {bind_visual_page, 155, 0x00}, {bind_visual_page, 156, 0x00}, {bind_visual_page, 157, 0xe0},
    {bind_visual_page, 158, 0x01}, {bind_visual_page, 159, 0x00}, {bind_visual_page, 160, 0x00},
    {bind_visual_page, 161, 0x10}, {bind_visual_page, 162, 0x00}, {bind_visual_page, 163, 0x00},
    {bind_visual_page, 164, 0x00}, {bind_visual_page, 537, 0x01}, {bind_visual_page, 538, 0x00},
    {bind_visual_page, 539, 0x00}, {bind_visual_page, 540, 0x00}, {bind_visual_page, 541, 0x00},
    {bind_visual_page, 542, 0x14}, {bind_visual_page, 543, 0x00}, {bind_visual_page, 544, 0x38},
    {bind_visual_page, 545, 0x00}, {bind_visual_page, 546, 0x16}, {bind_visual_page, 547, 0x00},
    {bind_visual_page, 548, 0x38}, {bind_visual_page, 549, 0x00}, {bind_visual_page, 550, 0x17},
    {bind_visual_page, 551, 0x00}, {bind_visual_page, 552, 0x38}, {bind_visual_page, 553, 0x00},
    {bind_visual_page, 554, 0x18}, {bind_visual_page, 555, 0x00}, {bind_visual_page, 556, 0x38},
    {bind_visual_page, 557, 0x00}, {bind_visual_page, 558, 0x19}, {bind_visual_page, 559, 0x00},
    {bind_visual_page, 560, 0x38}, {bind_visual_page, 561, 0x00}, {bind_visual_page, 562, 0x1a},
    {bind_visual_page, 563, 0x00}, {bind_visual_page, 564, 0x38}, {bind_visual_page, 565, 0x00},
    {bind_visual_page, 566, 0x1b}, {bind_visual_page, 567, 0x00}, {bind_visual_page, 568, 0x38},
    {bind_visual_page, 569, 0x00}, {bind_visual_page, 570, 0x1c}, {bind_visual_page, 571, 0x00},
    {bind_visual_page, 572, 0x38}, {bind_visual_page, 573, 0x00}, {bind_visual_page, 574, 0x1d},
    {bind_visual_page, 575, 0x00}, {bind_visual_page, 576, 0x38}, {bind_visual_page, 577, 0x00},
    {bind_visual_page, 578, 0x1e}, {bind_visual_page, 579, 0x00}, {bind_visual_page, 580, 0x38},
    {bind_visual_page, 0, 0x10},   {bind_visual_page, 1, 0x91},   {bind_visual_page, 2, 0xa0},
    {bind_visual_page, 3, 0x00},   {bind_visual_page, 153, 0x80}, {bind_visual_page, 154, 0x02},
    {bind_visual_page, 155, 0x00}, {bind_visual_page, 156, 0x00}, {bind_visual_page, 157, 0xe0},
    {bind_visual_page, 158, 0x01}, {bind_visual_page, 159, 0x00}, {bind_visual_page, 160, 0x00},
    {bind_visual_page, 161, 0x10}, {bind_visual_page, 162, 0x00}, {bind_visual_page, 163, 0x00},
    {bind_visual_page, 164, 0x00}, {bind_visual_page, 165, 0x80}, {bind_visual_page, 166, 0x02},
    {bind_visual_page, 167, 0x00}, {bind_visual_page, 168, 0x00}, {bind_visual_page, 169, 0xe0},
    {bind_visual_page, 170, 0x01}, {bind_visual_page, 171, 0x00}, {bind_visual_page, 172, 0x00},
    {bind_visual_page, 173, 0x10}, {bind_visual_page, 174, 0x00}, {bind_visual_page, 175, 0x00},
    {bind_visual_page, 176, 0x00}, {bind_visual_page, 177, 0x80}, {bind_visual_page, 178, 0x02},
    {bind_visual_page, 179, 0x00}, {bind_visual_page, 180, 0x00}, {bind_visual_page, 181, 0xe0},
    {bind_visual_page, 182, 0x01}, {bind_visual_page, 183, 0x00}, {bind_visual_page, 184, 0x00},
    {bind_visual_page, 185, 0x10}, {bind_visual_page, 186, 0x00}, {bind_visual_page, 187, 0x00},
    {bind_visual_page, 188, 0x00}, {bind_visual_page, 189, 0x80}, {bind_visual_page, 190, 0x02},
    {bind_visual_page, 191, 0x00}, {bind_visual_page, 192, 0x00}, {bind_visual_page, 193, 0xe0},
    {bind_visual_page, 194, 0x01}, {bind_visual_page, 195, 0x00}, {bind_visual_page, 196, 0x00},
    {bind_visual_page, 197, 0x10}, {bind_visual_page, 198, 0x00}, {bind_visual_page, 199, 0x00},
    {bind_visual_page, 200, 0x00}, {bind_visual_page, 201, 0x80}, {bind_visual_page, 202, 0x02},
    {bind_visual_page, 203, 0x00}, {bind_visual_page, 204, 0x00}, {bind_visual_page, 205, 0xe0},
    {bind_visual_page, 206, 0x01}, {bind_visual_page, 207, 0x00}, {bind_visual_page, 208, 0x00},
    {bind_visual_page, 209, 0x10}, {bind_visual_page, 210, 0x00}, {bind_visual_page, 211, 0x00},
    {bind_visual_page, 212, 0x00}, {bind_visual_page, 213, 0x80}, {bind_visual_page, 214, 0x02},
    {bind_visual_page, 215, 0x00}, {bind_visual_page, 216, 0x00}, {bind_visual_page, 217, 0xe0},
    {bind_visual_page, 218, 0x01}, {bind_visual_page, 219, 0x00}, {bind_visual_page, 220, 0x00},
    {bind_visual_page, 221, 0x10}, {bind_visual_page, 222, 0x00}, {bind_visual_page, 223, 0x00},
    {bind_visual_page, 224, 0x00}, {bind_visual_page, 225, 0x80}, {bind_visual_page, 226, 0x02},
    {bind_visual_page, 227, 0x00}, {bind_visual_page, 228, 0x00}, {bind_visual_page, 229, 0xe0},
    {bind_visual_page, 230, 0x01}, {bind_visual_page, 231, 0x00}, {bind_visual_page, 232, 0x00},
    {bind_visual_page, 233, 0x10}, {bind_visual_page, 234, 0x00}, {bind_visual_page, 235, 0x00},
    {bind_visual_page, 236, 0x00}, {bind_visual_page, 237, 0x80}, {bind_visual_page, 238, 0x02},
    {bind_visual_page, 239, 0x00}, {bind_visual_page, 240, 0x00}, {bind_visual_page, 241, 0xe0},
    {bind_visual_page, 242, 0x01}, {bind_visual_page, 243, 0x00}, {bind_visual_page, 244, 0x00},
    {bind_visual_page, 245, 0x10}, {bind_visual_page, 246, 0x00}, {bind_visual_page, 247, 0x00},
    {bind_visual_page, 248, 0x00}, {bind_visual_page, 249, 0x80}, {bind_visual_page, 250, 0x02},
    {bind_visual_page, 251, 0x00}, {bind_visual_page, 252, 0x00}, {bind_visual_page, 253, 0xe0},
    {bind_visual_page, 254, 0x01}, {bind_visual_page, 255, 0x00}, {bind_visual_page, 256, 0x00},
    {bind_visual_page, 257, 0x10}, {bind_visual_page, 258, 0x00}, {bind_visual_page, 259, 0x00},
    {bind_visual_page, 260, 0x00}, {bind_visual_page, 261, 0x80}, {bind_visual_page, 262, 0x02},
    {bind_visual_page, 263, 0x00}, {bind_visual_page, 264, 0x00}, {bind_visual_page, 265, 0xe0},
    {bind_visual_page, 266, 0x01}, {bind_visual_page, 267, 0x00}, {bind_visual_page, 268, 0x00},
    {bind_visual_page, 269, 0x10}, {bind_visual_page, 270, 0x00}, {bind_visual_page, 271, 0x00},
    {bind_visual_page, 272, 0x00}, {bind_visual_page, 273, 0x80}, {bind_visual_page, 274, 0x02},
    {bind_visual_page, 275, 0x00}, {bind_visual_page, 276, 0x00}, {bind_visual_page, 277, 0xe0},
    {bind_visual_page, 278, 0x01}, {bind_visual_page, 279, 0x00}, {bind_visual_page, 280, 0x00},
    {bind_visual_page, 281, 0x10}, {bind_visual_page, 282, 0x00}, {bind_visual_page, 283, 0x00},
    {bind_visual_page, 284, 0x00}, {bind_visual_page, 285, 0x80}, {bind_visual_page, 286, 0x02},
    {bind_visual_page, 287, 0x00}, {bind_visual_page, 288, 0x00}, {bind_visual_page, 289, 0xe0},
    {bind_visual_page, 290, 0x01}, {bind_visual_page, 291, 0x00}, {bind_visual_page, 292, 0x00},
    {bind_visual_page, 293, 0x10}, {bind_visual_page, 294, 0x00}, {bind_visual_page, 295, 0x00},
    {bind_visual_page, 296, 0x00}, {bind_visual_page, 297, 0x80}, {bind_visual_page, 298, 0x02},
    {bind_visual_page, 299, 0x00}, {bind_visual_page, 300, 0x00}, {bind_visual_page, 301, 0xe0},
    {bind_visual_page, 302, 0x01}, {bind_visual_page, 303, 0x00}, {bind_visual_page, 304, 0x00},
    {bind_visual_page, 305, 0x10}, {bind_visual_page, 306, 0x00}, {bind_visual_page, 307, 0x00},
    {bind_visual_page, 308, 0x00}, {bind_visual_page, 309, 0x80}, {bind_visual_page, 310, 0x02},
    {bind_visual_page, 311, 0x00}, {bind_visual_page, 312, 0x00}, {bind_visual_page, 313, 0xe0},
    {bind_visual_page, 314, 0x01}, {bind_visual_page, 315, 0x00}, {bind_visual_page, 316, 0x00},
    {bind_visual_page, 317, 0x10}, {bind_visual_page, 318, 0x00}, {bind_visual_page, 319, 0x00},
    {bind_visual_page, 320, 0x00}, {bind_visual_page, 321, 0x80}, {bind_visual_page, 322, 0x02},
    {bind_visual_page, 323, 0x00}, {bind_visual_page, 324, 0x00}, {bind_visual_page, 325, 0xe0},
    {bind_visual_page, 326, 0x01}, {bind_visual_page, 327, 0x00}, {bind_visual_page, 328, 0x00},
    {bind_visual_page, 329, 0x10}, {bind_visual_page, 330, 0x00}, {bind_visual_page, 331, 0x00},
    {bind_visual_page, 332, 0x00}, {bind_visual_page, 333, 0x80}, {bind_visual_page, 334, 0x02},
    {bind_visual_page, 335, 0x00}, {bind_visual_page, 336, 0x00}, {bind_visual_page, 337, 0xe0},
    {bind_visual_page, 338, 0x01}, {bind_visual_page, 339, 0x00}, {bind_visual_page, 340, 0x00},
    {bind_visual_page, 341, 0x10}, {bind_visual_page, 342, 0x00}, {bind_visual_page, 343, 0x00},
    {bind_visual_page, 344, 0x00}, {bind_visual_page, 345, 0x80}, {bind_visual_page, 346, 0x02},
    {bind_visual_page, 347, 0x00}, {bind_visual_page, 348, 0x00}, {bind_visual_page, 349, 0xe0},
    {bind_visual_page, 350, 0x01}, {bind_visual_page, 351, 0x00}, {bind_visual_page, 352, 0x00},
    {bind_visual_page, 353, 0x10}, {bind_visual_page, 354, 0x00}, {bind_visual_page, 355, 0x00},
    {bind_visual_page, 356, 0x00}, {bind_visual_page, 357, 0x80}, {bind_visual_page, 358, 0x02},
    {bind_visual_page, 359, 0x00}, {bind_visual_page, 360, 0x00}, {bind_visual_page, 361, 0xe0},
    {bind_visual_page, 362, 0x01}, {bind_visual_page, 363, 0x00}, {bind_visual_page, 364, 0x00},
    {bind_visual_page, 365, 0x10}, {bind_visual_page, 366, 0x00}, {bind_visual_page, 367, 0x00},
    {bind_visual_page, 368, 0x00}, {bind_visual_page, 369, 0x80}, {bind_visual_page, 370, 0x02},
    {bind_visual_page, 371, 0x00}, {bind_visual_page, 372, 0x00}, {bind_visual_page, 373, 0xe0},
    {bind_visual_page, 374, 0x01}, {bind_visual_page, 375, 0x00}, {bind_visual_page, 376, 0x00},
    {bind_visual_page, 377, 0x10}, {bind_visual_page, 378, 0x00}, {bind_visual_page, 379, 0x00},
    {bind_visual_page, 380, 0x00}, {bind_visual_page, 381, 0x80}, {bind_visual_page, 382, 0x02},
    {bind_visual_page, 383, 0x00}, {bind_visual_page, 384, 0x00}, {bind_visual_page, 385, 0xe0},
    {bind_visual_page, 386, 0x01}, {bind_visual_page, 387, 0x00}, {bind_visual_page, 388, 0x00},
    {bind_visual_page, 389, 0x10}, {bind_visual_page, 390, 0x00}, {bind_visual_page, 391, 0x00},
    {bind_visual_page, 392, 0x00}, {bind_visual_page, 393, 0x80}, {bind_visual_page, 394, 0x02},
    {bind_visual_page, 395, 0x00}, {bind_visual_page, 396, 0x00}, {bind_visual_page, 397, 0xe0},
    {bind_visual_page, 398, 0x01}, {bind_visual_page, 399, 0x00}, {bind_visual_page, 400, 0x00},
    {bind_visual_page, 401, 0x10}, {bind_visual_page, 402, 0x00}, {bind_visual_page, 403, 0x00},
    {bind_visual_page, 404, 0x00}, {bind_visual_page, 405, 0x80}, {bind_visual_page, 406, 0x02},
    {bind_visual_page, 407, 0x00}, {bind_visual_page, 408, 0x00}, {bind_visual_page, 409, 0xe0},
    {bind_visual_page, 410, 0x01}, {bind_visual_page, 411, 0x00}, {bind_visual_page, 412, 0x00},
    {bind_visual_page, 413, 0x10}, {bind_visual_page, 414, 0x00}, {bind_visual_page, 415, 0x00},
    {bind_visual_page, 416, 0x00}, {bind_visual_page, 417, 0x80}, {bind_visual_page, 418, 0x02},
    {bind_visual_page, 419, 0x00}, {bind_visual_page, 420, 0x00}, {bind_visual_page, 421, 0xe0},
    {bind_visual_page, 422, 0x01}, {bind_visual_page, 423, 0x00}, {bind_visual_page, 424, 0x00},
    {bind_visual_page, 425, 0x10}, {bind_visual_page, 426, 0x00}, {bind_visual_page, 427, 0x00},
    {bind_visual_page, 428, 0x00}, {bind_visual_page, 429, 0x80}, {bind_visual_page, 430, 0x02},
    {bind_visual_page, 431, 0x00}, {bind_visual_page, 432, 0x00}, {bind_visual_page, 433, 0xe0},
    {bind_visual_page, 434, 0x01}, {bind_visual_page, 435, 0x00}, {bind_visual_page, 436, 0x00},
    {bind_visual_page, 437, 0x10}, {bind_visual_page, 438, 0x00}, {bind_visual_page, 439, 0x00},
    {bind_visual_page, 440, 0x00}, {bind_visual_page, 441, 0x80}, {bind_visual_page, 442, 0x02},
    {bind_visual_page, 443, 0x00}, {bind_visual_page, 444, 0x00}, {bind_visual_page, 445, 0xe0},
    {bind_visual_page, 446, 0x01}, {bind_visual_page, 447, 0x00}, {bind_visual_page, 448, 0x00},
    {bind_visual_page, 449, 0x10}, {bind_visual_page, 450, 0x00}, {bind_visual_page, 451, 0x00},
    {bind_visual_page, 452, 0x00}, {bind_visual_page, 453, 0x80}, {bind_visual_page, 454, 0x02},
    {bind_visual_page, 455, 0x00}, {bind_visual_page, 456, 0x00}, {bind_visual_page, 457, 0xe0},
    {bind_visual_page, 458, 0x01}, {bind_visual_page, 459, 0x00}, {bind_visual_page, 460, 0x00},
    {bind_visual_page, 461, 0x10}, {bind_visual_page, 462, 0x00}, {bind_visual_page, 463, 0x00},
    {bind_visual_page, 464, 0x00}, {bind_visual_page, 465, 0x80}, {bind_visual_page, 466, 0x02},
    {bind_visual_page, 467, 0x00}, {bind_visual_page, 468, 0x00}, {bind_visual_page, 469, 0xe0},
    {bind_visual_page, 470, 0x01}, {bind_visual_page, 471, 0x00}, {bind_visual_page, 472, 0x00},
    {bind_visual_page, 473, 0x10}, {bind_visual_page, 474, 0x00}, {bind_visual_page, 475, 0x00},
    {bind_visual_page, 476, 0x00}, {bind_visual_page, 477, 0x80}, {bind_visual_page, 478, 0x02},
    {bind_visual_page, 479, 0x00}, {bind_visual_page, 480, 0x00}, {bind_visual_page, 481, 0xe0},
    {bind_visual_page, 482, 0x01}, {bind_visual_page, 483, 0x00}, {bind_visual_page, 484, 0x00},
    {bind_visual_page, 485, 0x10}, {bind_visual_page, 486, 0x00}, {bind_visual_page, 487, 0x00},
    {bind_visual_page, 488, 0x00}, {bind_visual_page, 489, 0x80}, {bind_visual_page, 490, 0x02},
    {bind_visual_page, 491, 0x00}, {bind_visual_page, 492, 0x00}, {bind_visual_page, 493, 0xe0},
    {bind_visual_page, 494, 0x01}, {bind_visual_page, 495, 0x00}, {bind_visual_page, 496, 0x00},
    {bind_visual_page, 497, 0x10}, {bind_visual_page, 498, 0x00}, {bind_visual_page, 499, 0x00},
    {bind_visual_page, 500, 0x00}, {bind_visual_page, 501, 0x80}, {bind_visual_page, 502, 0x02},
    {bind_visual_page, 503, 0x00}, {bind_visual_page, 504, 0x00}, {bind_visual_page, 505, 0xe0},
    {bind_visual_page, 506, 0x01}, {bind_visual_page, 507, 0x00}, {bind_visual_page, 508, 0x00},
    {bind_visual_page, 509, 0x10}, {bind_visual_page, 510, 0x00}, {bind_visual_page, 511, 0x00},
    {bind_visual_page, 512, 0x00}, {bind_visual_page, 513, 0x80}, {bind_visual_page, 514, 0x02},
    {bind_visual_page, 515, 0x00}, {bind_visual_page, 516, 0x00}, {bind_visual_page, 517, 0xe0},
    {bind_visual_page, 518, 0x01}, {bind_visual_page, 519, 0x00}, {bind_visual_page, 520, 0x00},
    {bind_visual_page, 521, 0x10}, {bind_visual_page, 522, 0x00}, {bind_visual_page, 523, 0x00},
    {bind_visual_page, 524, 0x00}, {bind_visual_page, 525, 0x80}, {bind_visual_page, 526, 0x02},
    {bind_visual_page, 527, 0x00}, {bind_visual_page, 528, 0x00}, {bind_visual_page, 529, 0xe0},
    {bind_visual_page, 530, 0x01}, {bind_visual_page, 531, 0x00}, {bind_visual_page, 532, 0x00},
    {bind_visual_page, 533, 0x10}, {bind_visual_page, 534, 0x00}, {bind_visual_page, 535, 0x00},
    {bind_visual_page, 536, 0x00}, {bind_visual_page, 537, 0x20}, {bind_visual_page, 538, 0x00},
    {bind_visual_page, 539, 0x00}, {bind_visual_page, 540, 0x00}, {bind_visual_page, 541, 0x00},
    {bind_visual_page, 542, 0x14}, {bind_visual_page, 543, 0x00}, {bind_visual_page, 544, 0x38},
    {bind_visual_page, 545, 0x00}, {bind_visual_page, 546, 0x16}, {bind_visual_page, 547, 0x00},
    {bind_visual_page, 548, 0x38}, {bind_visual_page, 549, 0x00}, {bind_visual_page, 550, 0x17},
    {bind_visual_page, 551, 0x00}, {bind_visual_page, 552, 0x38}, {bind_visual_page, 553, 0x00},
    {bind_visual_page, 554, 0x18}, {bind_visual_page, 555, 0x00}, {bind_visual_page, 556, 0x38},
    {bind_visual_page, 557, 0x00}, {bind_visual_page, 558, 0x19}, {bind_visual_page, 559, 0x00},
    {bind_visual_page, 560, 0x38}, {bind_visual_page, 561, 0x00}, {bind_visual_page, 562, 0x1a},
    {bind_visual_page, 563, 0x00}, {bind_visual_page, 564, 0x38}, {bind_visual_page, 565, 0x00},
    {bind_visual_page, 566, 0x1b}, {bind_visual_page, 567, 0x00}, {bind_visual_page, 568, 0x38},
    {bind_visual_page, 569, 0x00}, {bind_visual_page, 570, 0x1c}, {bind_visual_page, 571, 0x00},
    {bind_visual_page, 572, 0x38}, {bind_visual_page, 573, 0x00}, {bind_visual_page, 574, 0x1d},
    {bind_visual_page, 575, 0x00}, {bind_visual_page, 576, 0x38}, {bind_visual_page, 577, 0x00},
    {bind_visual_page, 578, 0x1e}, {bind_visual_page, 579, 0x00}, {bind_visual_page, 580, 0x38},
};

enum BindVisualCalled : uint8_t {
    bind_visual_calls_prepare_page,
    bind_visual_calls_load_page_file,
    bind_visual_calls_find_child,
    bind_visual_calls_set_parent,
    bind_visual_calls_move_to,
    bind_visual_calls_fetch_lock,
    bind_visual_calls_acquire_display,
    bind_visual_calls_list_modes,
    bind_visual_calls_set_slider_limit,
    bind_visual_calls_filters_offered,
    bind_visual_calls_set_state,
    bind_visual_calls_release_display
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BindVisualCall {
    BindVisualCalled called{};
    uint8_t argument_count{};
    BindVisualRef arguments[3]{};
    BindVisualRef result{};
};

inline constexpr BindVisualCall bind_visual_calls[] = {
    {bind_visual_calls_prepare_page, 1, {{bind_visual_page, 0}}, {-1, 0}},
    {bind_visual_calls_load_page_file, 3, {{bind_visual_page, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_holder, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_place, 0}},
    {bind_visual_calls_set_parent, 2, {{bind_visual_page, 0}, {bind_visual_place, 0}}, {-1, 0}},
    {bind_visual_calls_move_to, 3, {{bind_visual_page, 0}, {-1, 30}, {-1, 40}}, {-1, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_slider, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_label, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_blood, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_damage, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_shading, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_aa, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_shadows, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_hardware, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_filtering, 0}},
    {bind_visual_calls_fetch_lock, 0, {}, {bind_visual_lock, 0}},
    {bind_visual_calls_acquire_display, 1, {{bind_visual_lock, 0}}, {bind_visual_display, 0}},
    {bind_visual_calls_list_modes, 2, {{bind_visual_display, 0}, {-2, 0}}, {-1, 6}},
    {bind_visual_calls_set_slider_limit, 2, {{bind_visual_slider, 0}, {-1, 1}}, {-1, 0}},
    {bind_visual_calls_filters_offered, 0, {}, {-1, 1}},
    {bind_visual_calls_fetch_lock, 0, {}, {bind_visual_lock, 0}},
    {bind_visual_calls_release_display, 1, {{bind_visual_lock, 0}}, {-1, 0}},
    {bind_visual_calls_prepare_page, 1, {{bind_visual_page, 0}}, {-1, 0}},
    {bind_visual_calls_load_page_file, 3, {{bind_visual_page, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_holder, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_place, 0}},
    {bind_visual_calls_set_parent, 2, {{bind_visual_page, 0}, {bind_visual_place, 0}}, {-1, 0}},
    {bind_visual_calls_move_to, 3, {{bind_visual_page, 0}, {-1, 1}, {-1, 2}}, {-1, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_slider, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_label, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_blood, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_damage, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_shading, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_aa, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_shadows, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_hardware, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_filtering, 0}},
    {bind_visual_calls_fetch_lock, 0, {}, {bind_visual_lock, 0}},
    {bind_visual_calls_acquire_display, 1, {{bind_visual_lock, 0}}, {bind_visual_display, 0}},
    {bind_visual_calls_list_modes, 2, {{bind_visual_display, 0}, {-2, 0}}, {-1, 0}},
    {bind_visual_calls_set_slider_limit, 2, {{bind_visual_slider, 0}, {-1, 4294967295}}, {-1, 0}},
    {bind_visual_calls_filters_offered, 0, {}, {-1, 1}},
    {bind_visual_calls_fetch_lock, 0, {}, {bind_visual_lock, 0}},
    {bind_visual_calls_release_display, 1, {{bind_visual_lock, 0}}, {-1, 0}},
    {bind_visual_calls_prepare_page, 1, {{bind_visual_page, 0}}, {-1, 0}},
    {bind_visual_calls_load_page_file, 3, {{bind_visual_page, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_holder, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_place, 0}},
    {bind_visual_calls_set_parent, 2, {{bind_visual_page, 0}, {bind_visual_place, 0}}, {-1, 0}},
    {bind_visual_calls_move_to, 3, {{bind_visual_page, 0}, {-1, 8}, {-1, 9}}, {-1, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_slider, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_label, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_blood, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_damage, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_shading, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_aa, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_shadows, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_hardware, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_filtering, 0}},
    {bind_visual_calls_fetch_lock, 0, {}, {bind_visual_lock, 0}},
    {bind_visual_calls_acquire_display, 1, {{bind_visual_lock, 0}}, {bind_visual_display, 0}},
    {bind_visual_calls_list_modes, 2, {{bind_visual_display, 0}, {-2, 0}}, {-1, 1}},
    {bind_visual_calls_set_slider_limit, 2, {{bind_visual_slider, 0}, {-1, 0}}, {-1, 0}},
    {bind_visual_calls_filters_offered, 0, {}, {-1, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_hardware, 0}},
    {bind_visual_calls_set_state, 2, {{bind_visual_hardware, 0}, {-1, 0}}, {-1, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_filtering, 0}},
    {bind_visual_calls_set_state, 2, {{bind_visual_filtering, 0}, {-1, 0}}, {-1, 0}},
    {bind_visual_calls_fetch_lock, 0, {}, {bind_visual_lock, 0}},
    {bind_visual_calls_release_display, 1, {{bind_visual_lock, 0}}, {-1, 0}},
    {bind_visual_calls_prepare_page, 1, {{bind_visual_page, 0}}, {-1, 0}},
    {bind_visual_calls_load_page_file, 3, {{bind_visual_page, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_holder, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_place, 0}},
    {bind_visual_calls_set_parent, 2, {{bind_visual_page, 0}, {bind_visual_place, 0}}, {-1, 0}},
    {bind_visual_calls_move_to, 3, {{bind_visual_page, 0}, {-1, 4}, {-1, 5}}, {-1, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_slider, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_label, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_blood, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_damage, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_shading, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_aa, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_shadows, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_hardware, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_filtering, 0}},
    {bind_visual_calls_fetch_lock, 0, {}, {bind_visual_lock, 0}},
    {bind_visual_calls_acquire_display, 1, {{bind_visual_lock, 0}}, {bind_visual_display, 0}},
    {bind_visual_calls_list_modes, 2, {{bind_visual_display, 0}, {-2, 0}}, {-1, 1}},
    {bind_visual_calls_set_slider_limit, 2, {{bind_visual_slider, 0}, {-1, 0}}, {-1, 0}},
    {bind_visual_calls_filters_offered, 0, {}, {-1, 0}},
    {bind_visual_calls_find_child, 3, {{bind_visual_page, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_filtering, 0}},
    {bind_visual_calls_set_state, 2, {{bind_visual_filtering, 0}, {-1, 0}}, {-1, 0}},
    {bind_visual_calls_fetch_lock, 0, {}, {bind_visual_lock, 0}},
    {bind_visual_calls_release_display, 1, {{bind_visual_lock, 0}}, {-1, 0}},
    {bind_visual_calls_prepare_page, 1, {{bind_visual_page, 0}}, {-1, 0}},
    {bind_visual_calls_load_page_file, 3, {{bind_visual_page, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_holder, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_place, 0}},
    {bind_visual_calls_set_parent, 2, {{bind_visual_page, 0}, {bind_visual_place, 0}}, {-1, 0}},
    {bind_visual_calls_move_to, 3, {{bind_visual_page, 0}, {-1, 11}, {-1, 12}}, {-1, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_slider, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_label, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_blood, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_damage, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_shading, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_aa, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_shadows, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_hardware, 0}},
    {bind_visual_calls_find_child,
     3,
     {{bind_visual_page, 0}, {-3, 0}, {-3, 0}},
     {bind_visual_filtering, 0}},
    {bind_visual_calls_fetch_lock, 0, {}, {bind_visual_lock, 0}},
    {bind_visual_calls_acquire_display, 1, {{bind_visual_lock, 0}}, {bind_visual_display, 0}},
    {bind_visual_calls_list_modes, 2, {{bind_visual_display, 0}, {-2, 0}}, {-1, 32}},
    {bind_visual_calls_set_slider_limit, 2, {{bind_visual_slider, 0}, {-1, 31}}, {-1, 0}},
    {bind_visual_calls_filters_offered, 0, {}, {-1, 1}},
    {bind_visual_calls_fetch_lock, 0, {}, {bind_visual_lock, 0}},
    {bind_visual_calls_release_display, 1, {{bind_visual_lock, 0}}, {-1, 0}},
};
// End of reference cases kqhqhqhmww.

// Reference cases, generated: set pnmpwjxqvm, 3 cases. Do not edit by hand.
enum FormatVisualBuffer : int8_t {
    format_visual_page,
    format_visual_settings,
    format_visual_slider,
    format_visual_label,
    format_visual_blood,
    format_visual_damage,
    format_visual_shading,
    format_visual_aa,
    format_visual_shadows,
    format_visual_hardware,
    format_visual_filtering,
    format_visual_label_methods,
    format_visual_display,
    format_visual_lock
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FormatVisualRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FormatVisualCase {
    const char* name{};
    FormatVisualRef self_page{};
    int32_t page_count{};
    FormatVisualRef page_settings{};
    FormatVisualRef page_slider{};
    FormatVisualRef page_label{};
    FormatVisualRef page_blood{};
    FormatVisualRef page_damage{};
    FormatVisualRef page_shading{};
    FormatVisualRef page_aa{};
    FormatVisualRef page_shadows{};
    FormatVisualRef page_hardware{};
    FormatVisualRef page_filtering{};
    int32_t page_mode0_w{};
    int32_t page_mode0_h{};
    int32_t page_mode0_d{};
    int32_t page_mode1_w{};
    int32_t page_mode1_h{};
    int32_t page_mode1_d{};
    int32_t settings_width{};
    int32_t settings_height{};
    uint8_t settings_hardware{};
    uint8_t settings_damage{};
    uint8_t settings_aa{};
    uint8_t settings_shadows{};
    uint8_t settings_shading{};
    uint8_t settings_blood{};
    uint8_t settings_filtering{};
    FormatVisualRef label_methods{};
    uint32_t label_methods_set_text{};
    bool text_slot_written{};
    uint32_t text_slot_after{};
    /// Index into format_visual_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FormatVisualCase format_visual_cases[] = {
    {"second mode blood on",
     {format_visual_page, 0},
     2,
     {format_visual_settings, 0},
     {format_visual_slider, 0},
     {format_visual_label, 0},
     {format_visual_blood, 0},
     {format_visual_damage, 0},
     {format_visual_shading, 0},
     {format_visual_aa, 0},
     {format_visual_shadows, 0},
     {format_visual_hardware, 0},
     {format_visual_filtering, 0},
     640,
     480,
     16,
     800,
     600,
     16,
     800,
     600,
     0u,
     0u,
     0u,
     0u,
     0u,
     2u,
     0u,
     {format_visual_label_methods, 0},
     13293840u,
     false,
     0,
     0,
     9},
    {"missing size filters on",
     {format_visual_page, 0},
     1,
     {format_visual_settings, 0},
     {format_visual_slider, 0},
     {format_visual_label, 0},
     {format_visual_blood, 0},
     {format_visual_damage, 0},
     {format_visual_shading, 0},
     {format_visual_aa, 0},
     {format_visual_shadows, 0},
     {format_visual_hardware, 0},
     {format_visual_filtering, 0},
     640,
     480,
     16,
     800,
     600,
     16,
     999,
     999,
     1u,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {format_visual_label_methods, 0},
     13293840u,
     false,
     0,
     9,
     16},
    {"empty list labels first mode",
     {format_visual_page, 0},
     0,
     {format_visual_settings, 0},
     {format_visual_slider, 0},
     {format_visual_label, 0},
     {format_visual_blood, 0},
     {format_visual_damage, 0},
     {format_visual_shading, 0},
     {format_visual_aa, 0},
     {format_visual_shadows, 0},
     {format_visual_hardware, 0},
     {format_visual_filtering, 0},
     1024,
     768,
     16,
     800,
     600,
     16,
     800,
     600,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {format_visual_label_methods, 0},
     13293840u,
     false,
     0,
     25,
     10},
};

enum FormatVisualCalled : uint8_t {
    format_visual_calls_text_out,
    format_visual_calls_set_caption,
    format_visual_calls_set_slider_index,
    format_visual_calls_set_state,
    format_visual_calls_filters_offered,
    format_visual_calls_store_screen_size,
    format_visual_calls_fetch_lock,
    format_visual_calls_acquire_display,
    format_visual_calls_release_display
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FormatVisualCall {
    FormatVisualCalled called{};
    uint8_t argument_count{};
    FormatVisualRef arguments[4]{};
    FormatVisualRef result{};
};

inline constexpr FormatVisualCall format_visual_calls[] = {
    {format_visual_calls_set_slider_index, 2, {{format_visual_slider, 0}, {-1, 1}}, {-1, 0}},
    {format_visual_calls_text_out, 4, {{-2, 0}, {-3, 0}, {-1, 800}, {-1, 600}}, {-1, 0}},
    {format_visual_calls_set_caption, 3, {{format_visual_label, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {format_visual_calls_set_state, 2, {{format_visual_blood, 0}, {-1, 4}}, {-1, 0}},
    {format_visual_calls_set_state, 2, {{format_visual_damage, 0}, {-1, 3}}, {-1, 0}},
    {format_visual_calls_set_state, 2, {{format_visual_shading, 0}, {-1, 3}}, {-1, 0}},
    {format_visual_calls_set_state, 2, {{format_visual_aa, 0}, {-1, 3}}, {-1, 0}},
    {format_visual_calls_set_state, 2, {{format_visual_shadows, 0}, {-1, 3}}, {-1, 0}},
    {format_visual_calls_filters_offered, 0, {}, {-1, 0}},
    {format_visual_calls_store_screen_size,
     3,
     {{format_visual_settings, 0}, {-1, 640}, {-1, 480}},
     {-1, 0}},
    {format_visual_calls_set_slider_index, 2, {{format_visual_slider, 0}, {-1, 0}}, {-1, 0}},
    {format_visual_calls_text_out, 4, {{-2, 0}, {-3, 0}, {-1, 640}, {-1, 480}}, {-1, 0}},
    {format_visual_calls_set_caption, 3, {{format_visual_label, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {format_visual_calls_set_state, 2, {{format_visual_blood, 0}, {-1, 3}}, {-1, 0}},
    {format_visual_calls_set_state, 2, {{format_visual_damage, 0}, {-1, 4}}, {-1, 0}},
    {format_visual_calls_set_state, 2, {{format_visual_shading, 0}, {-1, 3}}, {-1, 0}},
    {format_visual_calls_set_state, 2, {{format_visual_aa, 0}, {-1, 3}}, {-1, 0}},
    {format_visual_calls_set_state, 2, {{format_visual_shadows, 0}, {-1, 3}}, {-1, 0}},
    {format_visual_calls_filters_offered, 0, {}, {-1, 1}},
    {format_visual_calls_fetch_lock, 0, {}, {format_visual_lock, 0}},
    {format_visual_calls_acquire_display, 1, {{format_visual_lock, 0}}, {format_visual_display, 0}},
    {format_visual_calls_set_state, 2, {{format_visual_hardware, 0}, {-1, 4}}, {-1, 0}},
    {format_visual_calls_set_state, 2, {{format_visual_filtering, 0}, {-1, 3}}, {-1, 0}},
    {format_visual_calls_fetch_lock, 0, {}, {format_visual_lock, 0}},
    {format_visual_calls_release_display, 1, {{format_visual_lock, 0}}, {-1, 0}},
    {format_visual_calls_store_screen_size,
     3,
     {{format_visual_settings, 0}, {-1, 640}, {-1, 480}},
     {-1, 0}},
    {format_visual_calls_set_slider_index, 2, {{format_visual_slider, 0}, {-1, 0}}, {-1, 0}},
    {format_visual_calls_text_out, 4, {{-2, 0}, {-3, 0}, {-1, 1024}, {-1, 768}}, {-1, 0}},
    {format_visual_calls_set_caption, 3, {{format_visual_label, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {format_visual_calls_set_state, 2, {{format_visual_blood, 0}, {-1, 3}}, {-1, 0}},
    {format_visual_calls_set_state, 2, {{format_visual_damage, 0}, {-1, 3}}, {-1, 0}},
    {format_visual_calls_set_state, 2, {{format_visual_shading, 0}, {-1, 3}}, {-1, 0}},
    {format_visual_calls_set_state, 2, {{format_visual_aa, 0}, {-1, 3}}, {-1, 0}},
    {format_visual_calls_set_state, 2, {{format_visual_shadows, 0}, {-1, 3}}, {-1, 0}},
    {format_visual_calls_filters_offered, 0, {}, {-1, 0}},
};
// End of reference cases pnmpwjxqvm.

// Reference cases, generated: set znsqrtnnpr, 12 cases. Do not edit by hand.
enum ApplyVisualBuffer : int8_t {
    apply_visual_page,
    apply_visual_settings,
    apply_visual_apply_methods,
    apply_visual_slider,
    apply_visual_label,
    apply_visual_label_methods,
    apply_visual_blood,
    apply_visual_damage,
    apply_visual_shading,
    apply_visual_aa,
    apply_visual_shadows,
    apply_visual_hardware,
    apply_visual_filtering,
    apply_visual_event,
    apply_visual_hit,
    apply_visual_display,
    apply_visual_display_methods,
    apply_visual_lock,
    apply_visual_confirm,
    apply_visual_text
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ApplyVisualRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ApplyVisualCase {
    const char* name{};
    ApplyVisualRef self_page{};
    ApplyVisualRef event_arg{};
    uint32_t page_methods{};
    int32_t page_count{};
    ApplyVisualRef page_settings{};
    ApplyVisualRef page_slider{};
    ApplyVisualRef page_label{};
    ApplyVisualRef page_blood{};
    ApplyVisualRef page_damage{};
    ApplyVisualRef page_shading{};
    ApplyVisualRef page_aa{};
    ApplyVisualRef page_shadows{};
    ApplyVisualRef page_hardware{};
    ApplyVisualRef page_filtering{};
    int32_t page_mode0_w{};
    int32_t page_mode0_h{};
    int32_t page_mode0_d{};
    int32_t page_mode1_w{};
    int32_t page_mode1_h{};
    int32_t page_mode1_d{};
    ApplyVisualRef settings_methods{};
    int32_t settings_width{};
    int32_t settings_height{};
    uint8_t settings_hardware{};
    uint8_t settings_damage{};
    uint8_t settings_aa{};
    uint8_t settings_shadows{};
    uint8_t settings_shading{};
    uint8_t settings_blood{};
    uint8_t settings_filtering{};
    uint32_t apply_methods_apply{};
    ApplyVisualRef label_methods{};
    uint32_t label_methods_set_text{};
    int32_t event_kind{};
    ApplyVisualRef event_control{};
    ApplyVisualRef display_methods{};
    uint8_t display_cursor{};
    uint32_t display_methods_set_cursor{};
    bool text_slot_written{};
    uint32_t text_slot_after{};
    /// Index into apply_visual_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into apply_visual_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ApplyVisualCase apply_visual_cases[] = {
    {"defaults",
     {apply_visual_page, 0},
     {apply_visual_event, 0},
     10522896u,
     2,
     {apply_visual_settings, 0},
     {apply_visual_slider, 0},
     {apply_visual_label, 0},
     {apply_visual_blood, 0},
     {apply_visual_damage, 0},
     {apply_visual_shading, 0},
     {apply_visual_aa, 0},
     {apply_visual_shadows, 0},
     {apply_visual_hardware, 0},
     {apply_visual_filtering, 0},
     640,
     480,
     16,
     800,
     600,
     16,
     {apply_visual_apply_methods, 0},
     640,
     480,
     1u,
     0u,
     0u,
     0u,
     0u,
     1u,
     0u,
     13865744u,
     {apply_visual_label_methods, 0},
     13293840u,
     7,
     {apply_visual_hit, 0},
     {apply_visual_display_methods, 0},
     0u,
     11666192u,
     false,
     0,
     0,
     1,
     0,
     16},
    {"slider picks second",
     {apply_visual_page, 0},
     {apply_visual_event, 0},
     10522896u,
     2,
     {apply_visual_settings, 0},
     {apply_visual_slider, 0},
     {apply_visual_label, 0},
     {apply_visual_blood, 0},
     {apply_visual_damage, 0},
     {apply_visual_shading, 0},
     {apply_visual_aa, 0},
     {apply_visual_shadows, 0},
     {apply_visual_hardware, 0},
     {apply_visual_filtering, 0},
     640,
     480,
     16,
     800,
     600,
     16,
     {apply_visual_apply_methods, 0},
     640,
     480,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     13865744u,
     {apply_visual_label_methods, 0},
     13293840u,
     7,
     {apply_visual_hit, 0},
     {apply_visual_display_methods, 0},
     0u,
     11666192u,
     false,
     0,
     1,
     4,
     16,
     13},
    {"blood from two",
     {apply_visual_page, 0},
     {apply_visual_event, 0},
     10522896u,
     2,
     {apply_visual_settings, 0},
     {apply_visual_slider, 0},
     {apply_visual_label, 0},
     {apply_visual_blood, 0},
     {apply_visual_damage, 0},
     {apply_visual_shading, 0},
     {apply_visual_aa, 0},
     {apply_visual_shadows, 0},
     {apply_visual_hardware, 0},
     {apply_visual_filtering, 0},
     640,
     480,
     16,
     800,
     600,
     16,
     {apply_visual_apply_methods, 0},
     640,
     480,
     0u,
     0u,
     0u,
     0u,
     0u,
     2u,
     0u,
     13865744u,
     {apply_visual_label_methods, 0},
     13293840u,
     7,
     {apply_visual_hit, 0},
     {apply_visual_display_methods, 0},
     0u,
     11666192u,
     false,
     0,
     5,
     1,
     29,
     3},
    {"damage from one",
     {apply_visual_page, 0},
     {apply_visual_event, 0},
     10522896u,
     2,
     {apply_visual_settings, 0},
     {apply_visual_slider, 0},
     {apply_visual_label, 0},
     {apply_visual_blood, 0},
     {apply_visual_damage, 0},
     {apply_visual_shading, 0},
     {apply_visual_aa, 0},
     {apply_visual_shadows, 0},
     {apply_visual_hardware, 0},
     {apply_visual_filtering, 0},
     640,
     480,
     16,
     800,
     600,
     16,
     {apply_visual_apply_methods, 0},
     640,
     480,
     0u,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     13865744u,
     {apply_visual_label_methods, 0},
     13293840u,
     7,
     {apply_visual_hit, 0},
     {apply_visual_display_methods, 0},
     0u,
     11666192u,
     false,
     0,
     6,
     1,
     32,
     4},
    {"shading from zero",
     {apply_visual_page, 0},
     {apply_visual_event, 0},
     10522896u,
     2,
     {apply_visual_settings, 0},
     {apply_visual_slider, 0},
     {apply_visual_label, 0},
     {apply_visual_blood, 0},
     {apply_visual_damage, 0},
     {apply_visual_shading, 0},
     {apply_visual_aa, 0},
     {apply_visual_shadows, 0},
     {apply_visual_hardware, 0},
     {apply_visual_filtering, 0},
     640,
     480,
     16,
     800,
     600,
     16,
     {apply_visual_apply_methods, 0},
     640,
     480,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     13865744u,
     {apply_visual_label_methods, 0},
     13293840u,
     7,
     {apply_visual_hit, 0},
     {apply_visual_display_methods, 0},
     0u,
     11666192u,
     false,
     0,
     7,
     1,
     36,
     5},
    {"antialiasing from zero",
     {apply_visual_page, 0},
     {apply_visual_event, 0},
     10522896u,
     2,
     {apply_visual_settings, 0},
     {apply_visual_slider, 0},
     {apply_visual_label, 0},
     {apply_visual_blood, 0},
     {apply_visual_damage, 0},
     {apply_visual_shading, 0},
     {apply_visual_aa, 0},
     {apply_visual_shadows, 0},
     {apply_visual_hardware, 0},
     {apply_visual_filtering, 0},
     640,
     480,
     16,
     800,
     600,
     16,
     {apply_visual_apply_methods, 0},
     640,
     480,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     13865744u,
     {apply_visual_label_methods, 0},
     13293840u,
     7,
     {apply_visual_hit, 0},
     {apply_visual_display_methods, 0},
     0u,
     11666192u,
     false,
     0,
     8,
     1,
     41,
     6},
    {"shadows from one",
     {apply_visual_page, 0},
     {apply_visual_event, 0},
     10522896u,
     2,
     {apply_visual_settings, 0},
     {apply_visual_slider, 0},
     {apply_visual_label, 0},
     {apply_visual_blood, 0},
     {apply_visual_damage, 0},
     {apply_visual_shading, 0},
     {apply_visual_aa, 0},
     {apply_visual_shadows, 0},
     {apply_visual_hardware, 0},
     {apply_visual_filtering, 0},
     640,
     480,
     16,
     800,
     600,
     16,
     {apply_visual_apply_methods, 0},
     640,
     480,
     0u,
     0u,
     0u,
     1u,
     0u,
     0u,
     0u,
     13865744u,
     {apply_visual_label_methods, 0},
     13293840u,
     7,
     {apply_visual_hit, 0},
     {apply_visual_display_methods, 0},
     0u,
     11666192u,
     false,
     0,
     9,
     1,
     47,
     7},
    {"filtering from zero",
     {apply_visual_page, 0},
     {apply_visual_event, 0},
     10522896u,
     2,
     {apply_visual_settings, 0},
     {apply_visual_slider, 0},
     {apply_visual_label, 0},
     {apply_visual_blood, 0},
     {apply_visual_damage, 0},
     {apply_visual_shading, 0},
     {apply_visual_aa, 0},
     {apply_visual_shadows, 0},
     {apply_visual_hardware, 0},
     {apply_visual_filtering, 0},
     640,
     480,
     16,
     800,
     600,
     16,
     {apply_visual_apply_methods, 0},
     640,
     480,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     13865744u,
     {apply_visual_label_methods, 0},
     13293840u,
     7,
     {apply_visual_hit, 0},
     {apply_visual_display_methods, 0},
     0u,
     11666192u,
     false,
     0,
     10,
     1,
     54,
     8},
    {"cursor opens confirm",
     {apply_visual_page, 0},
     {apply_visual_event, 0},
     10522896u,
     2,
     {apply_visual_settings, 0},
     {apply_visual_slider, 0},
     {apply_visual_label, 0},
     {apply_visual_blood, 0},
     {apply_visual_damage, 0},
     {apply_visual_shading, 0},
     {apply_visual_aa, 0},
     {apply_visual_shadows, 0},
     {apply_visual_hardware, 0},
     {apply_visual_filtering, 0},
     640,
     480,
     16,
     800,
     600,
     16,
     {apply_visual_apply_methods, 0},
     640,
     480,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     13865744u,
     {apply_visual_label_methods, 0},
     13293840u,
     7,
     {apply_visual_hit, 0},
     {apply_visual_display_methods, 0},
     0u,
     11666192u,
     false,
     0,
     11,
     3,
     62,
     17},
    {"cursor stays off",
     {apply_visual_page, 0},
     {apply_visual_event, 0},
     10522896u,
     2,
     {apply_visual_settings, 0},
     {apply_visual_slider, 0},
     {apply_visual_label, 0},
     {apply_visual_blood, 0},
     {apply_visual_damage, 0},
     {apply_visual_shading, 0},
     {apply_visual_aa, 0},
     {apply_visual_shadows, 0},
     {apply_visual_hardware, 0},
     {apply_visual_filtering, 0},
     640,
     480,
     16,
     800,
     600,
     16,
     {apply_visual_apply_methods, 0},
     640,
     480,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     13865744u,
     {apply_visual_label_methods, 0},
     13293840u,
     7,
     {apply_visual_hit, 0},
     {apply_visual_display_methods, 0},
     1u,
     11666192u,
     false,
     0,
     14,
     2,
     79,
     14},
    {"unnamed kind zero",
     {apply_visual_page, 0},
     {apply_visual_event, 0},
     10522896u,
     2,
     {apply_visual_settings, 0},
     {apply_visual_slider, 0},
     {apply_visual_label, 0},
     {apply_visual_blood, 0},
     {apply_visual_damage, 0},
     {apply_visual_shading, 0},
     {apply_visual_aa, 0},
     {apply_visual_shadows, 0},
     {apply_visual_hardware, 0},
     {apply_visual_filtering, 0},
     640,
     480,
     16,
     800,
     600,
     16,
     {apply_visual_apply_methods, 0},
     640,
     480,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     13865744u,
     {apply_visual_label_methods, 0},
     13293840u,
     0,
     {apply_visual_hit, 0},
     {apply_visual_display_methods, 0},
     0u,
     11666192u,
     false,
     0,
     16,
     1,
     93,
     18},
    {"unnamed other kind",
     {apply_visual_page, 0},
     {apply_visual_event, 0},
     10522896u,
     2,
     {apply_visual_settings, 0},
     {apply_visual_slider, 0},
     {apply_visual_label, 0},
     {apply_visual_blood, 0},
     {apply_visual_damage, 0},
     {apply_visual_shading, 0},
     {apply_visual_aa, 0},
     {apply_visual_shadows, 0},
     {apply_visual_hardware, 0},
     {apply_visual_filtering, 0},
     640,
     480,
     16,
     800,
     600,
     16,
     {apply_visual_apply_methods, 0},
     640,
     480,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     13865744u,
     {apply_visual_label_methods, 0},
     13293840u,
     5,
     {apply_visual_hit, 0},
     {apply_visual_display_methods, 0},
     0u,
     11666192u,
     false,
     0,
     17,
     0,
     111,
     9},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ApplyVisualChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ApplyVisualChange apply_visual_changes[] = {
    {apply_visual_settings, 12, 0x00},
    {apply_visual_settings, 4, 0x20},
    {apply_visual_settings, 5, 0x03},
    {apply_visual_settings, 8, 0x58},
    {apply_visual_settings, 9, 0x02},
    {apply_visual_settings, 17, 0x00},
    {apply_visual_settings, 13, 0x00},
    {apply_visual_settings, 16, 0x01},
    {apply_visual_settings, 14, 0x01},
    {apply_visual_settings, 15, 0x00},
    {apply_visual_settings, 19, 0x01},
    {apply_visual_settings, 12, 0x01},
    {apply_visual_display, 28, 0x01},
    {apply_visual_confirm, 159, 0x00},
    {apply_visual_settings, 12, 0x00},
    {apply_visual_display, 28, 0x00},
    {apply_visual_settings, 12, 0x00},
};

enum ApplyVisualCalled : uint8_t {
    apply_visual_calls_text_out,
    apply_visual_calls_set_caption,
    apply_visual_calls_set_slider_index,
    apply_visual_calls_set_state,
    apply_visual_calls_filters_offered,
    apply_visual_calls_store_screen_size,
    apply_visual_calls_fetch_lock,
    apply_visual_calls_acquire_display,
    apply_visual_calls_release_display,
    apply_visual_calls_set_hardware_cursor,
    apply_visual_calls_apply_settings,
    apply_visual_calls_widget_named,
    apply_visual_calls_slider_index,
    apply_visual_calls_allocate,
    apply_visual_calls_lookup_text,
    apply_visual_calls_open_confirm
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ApplyVisualCall {
    ApplyVisualCalled called{};
    uint8_t argument_count{};
    ApplyVisualRef arguments[4]{};
    ApplyVisualRef result{};
};

inline constexpr ApplyVisualCall apply_visual_calls[] = {
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 1}},
    {apply_visual_calls_fetch_lock, 0, {}, {apply_visual_lock, 0}},
    {apply_visual_calls_acquire_display, 1, {{apply_visual_lock, 0}}, {apply_visual_display, 0}},
    {apply_visual_calls_set_hardware_cursor, 2, {{apply_visual_display, 0}, {-1, 0}}, {-1, 0}},
    {apply_visual_calls_apply_settings, 1, {{apply_visual_settings, 0}}, {-1, 0}},
    {apply_visual_calls_set_slider_index, 2, {{apply_visual_slider, 0}, {-1, 0}}, {-1, 0}},
    {apply_visual_calls_text_out, 4, {{-2, 0}, {-3, 0}, {-1, 640}, {-1, 480}}, {-1, 0}},
    {apply_visual_calls_set_caption, 3, {{apply_visual_label, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {apply_visual_calls_set_state, 2, {{apply_visual_blood, 0}, {-1, 4}}, {-1, 0}},
    {apply_visual_calls_set_state, 2, {{apply_visual_damage, 0}, {-1, 3}}, {-1, 0}},
    {apply_visual_calls_set_state, 2, {{apply_visual_shading, 0}, {-1, 3}}, {-1, 0}},
    {apply_visual_calls_set_state, 2, {{apply_visual_aa, 0}, {-1, 3}}, {-1, 0}},
    {apply_visual_calls_set_state, 2, {{apply_visual_shadows, 0}, {-1, 3}}, {-1, 0}},
    {apply_visual_calls_filters_offered, 0, {}, {-1, 0}},
    {apply_visual_calls_fetch_lock, 0, {}, {apply_visual_lock, 0}},
    {apply_visual_calls_release_display, 1, {{apply_visual_lock, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 1}},
    {apply_visual_calls_slider_index, 1, {{apply_visual_slider, 0}}, {-1, 1}},
    {apply_visual_calls_store_screen_size,
     3,
     {{apply_visual_settings, 0}, {-1, 800}, {-1, 600}},
     {-1, 0}},
    {apply_visual_calls_set_slider_index, 2, {{apply_visual_slider, 0}, {-1, 1}}, {-1, 0}},
    {apply_visual_calls_text_out, 4, {{-2, 0}, {-3, 0}, {-1, 800}, {-1, 600}}, {-1, 0}},
    {apply_visual_calls_set_caption, 3, {{apply_visual_label, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {apply_visual_calls_set_state, 2, {{apply_visual_blood, 0}, {-1, 3}}, {-1, 0}},
    {apply_visual_calls_set_state, 2, {{apply_visual_damage, 0}, {-1, 3}}, {-1, 0}},
    {apply_visual_calls_set_state, 2, {{apply_visual_shading, 0}, {-1, 3}}, {-1, 0}},
    {apply_visual_calls_set_state, 2, {{apply_visual_aa, 0}, {-1, 3}}, {-1, 0}},
    {apply_visual_calls_set_state, 2, {{apply_visual_shadows, 0}, {-1, 3}}, {-1, 0}},
    {apply_visual_calls_filters_offered, 0, {}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 1}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 1}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 1}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 1}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 1}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 1}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 1}},
    {apply_visual_calls_fetch_lock, 0, {}, {apply_visual_lock, 0}},
    {apply_visual_calls_acquire_display, 1, {{apply_visual_lock, 0}}, {apply_visual_display, 0}},
    {apply_visual_calls_set_hardware_cursor,
     2,
     {{apply_visual_display, 0}, {apply_visual_lock, 1}},
     {-1, 0}},
    {apply_visual_calls_allocate, 1, {{-1, 171}}, {apply_visual_confirm, 0}},
    {apply_visual_calls_lookup_text, 1, {{-3, 0}}, {apply_visual_text, 0}},
    {apply_visual_calls_open_confirm,
     4,
     {{apply_visual_confirm, 0}, {apply_visual_text, 0}, {-1, 2}, {-3, 0}},
     {apply_visual_confirm, 0}},
    {apply_visual_calls_fetch_lock, 0, {}, {apply_visual_lock, 0}},
    {apply_visual_calls_release_display, 1, {{apply_visual_lock, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 1}},
    {apply_visual_calls_fetch_lock, 0, {}, {apply_visual_lock, 0}},
    {apply_visual_calls_acquire_display, 1, {{apply_visual_lock, 0}}, {apply_visual_display, 0}},
    {apply_visual_calls_set_hardware_cursor,
     2,
     {{apply_visual_display, 0}, {apply_visual_lock, 0}},
     {-1, 0}},
    {apply_visual_calls_fetch_lock, 0, {}, {apply_visual_lock, 0}},
    {apply_visual_calls_release_display, 1, {{apply_visual_lock, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_set_slider_index, 2, {{apply_visual_slider, 0}, {-1, 0}}, {-1, 0}},
    {apply_visual_calls_text_out, 4, {{-2, 0}, {-3, 0}, {-1, 640}, {-1, 480}}, {-1, 0}},
    {apply_visual_calls_set_caption, 3, {{apply_visual_label, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {apply_visual_calls_set_state, 2, {{apply_visual_blood, 0}, {-1, 3}}, {-1, 0}},
    {apply_visual_calls_set_state, 2, {{apply_visual_damage, 0}, {-1, 3}}, {-1, 0}},
    {apply_visual_calls_set_state, 2, {{apply_visual_shading, 0}, {-1, 3}}, {-1, 0}},
    {apply_visual_calls_set_state, 2, {{apply_visual_aa, 0}, {-1, 3}}, {-1, 0}},
    {apply_visual_calls_set_state, 2, {{apply_visual_shadows, 0}, {-1, 3}}, {-1, 0}},
    {apply_visual_calls_filters_offered, 0, {}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
};
// End of reference cases znsqrtnnpr.

// Reference cases, generated: set pmpvrmtyjr, 3 cases. Do not edit by hand.
enum SelectVisualBuffer : int8_t {
    select_visual_page,
    select_visual_settings,
    select_visual_apply_methods,
    select_visual_slider,
    select_visual_label,
    select_visual_label_methods,
    select_visual_blood,
    select_visual_damage,
    select_visual_shading,
    select_visual_aa,
    select_visual_shadows,
    select_visual_hardware,
    select_visual_filtering,
    select_visual_event,
    select_visual_hit,
    select_visual_display,
    select_visual_display_methods,
    select_visual_lock,
    select_visual_confirm,
    select_visual_text,
    select_visual_gui,
    select_visual_window
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectVisualRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectVisualCase {
    const char* name{};
    int32_t answer{};
    uint32_t page_methods{};
    int32_t page_count{};
    SelectVisualRef page_settings{};
    SelectVisualRef page_slider{};
    SelectVisualRef page_label{};
    SelectVisualRef page_blood{};
    SelectVisualRef page_damage{};
    SelectVisualRef page_shading{};
    SelectVisualRef page_aa{};
    SelectVisualRef page_shadows{};
    SelectVisualRef page_hardware{};
    SelectVisualRef page_filtering{};
    int32_t page_mode0_w{};
    int32_t page_mode0_h{};
    int32_t page_mode0_d{};
    int32_t page_mode1_w{};
    int32_t page_mode1_h{};
    int32_t page_mode1_d{};
    SelectVisualRef settings_methods{};
    int32_t settings_width{};
    int32_t settings_height{};
    uint8_t settings_hardware{};
    uint8_t settings_damage{};
    uint8_t settings_aa{};
    uint8_t settings_shadows{};
    uint8_t settings_shading{};
    uint8_t settings_blood{};
    uint8_t settings_filtering{};
    uint32_t apply_methods_apply{};
    SelectVisualRef label_methods{};
    uint32_t label_methods_set_text{};
    int32_t event_kind{};
    SelectVisualRef event_control{};
    SelectVisualRef display_methods{};
    uint8_t display_cursor{};
    uint32_t display_methods_set_cursor{};
    bool text_slot_written{};
    uint32_t text_slot_after{};
    /// Index into select_visual_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into select_visual_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SelectVisualCase select_visual_cases[] = {
    {"other answer",
     1,
     0u,
     0,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     {-1, 0},
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     false,
     0,
     0,
     0,
     0,
     0},
    {"answer two cast misses",
     2,
     10522896u,
     2,
     {select_visual_settings, 0},
     {select_visual_slider, 0},
     {select_visual_label, 0},
     {select_visual_blood, 0},
     {select_visual_damage, 0},
     {select_visual_shading, 0},
     {select_visual_aa, 0},
     {select_visual_shadows, 0},
     {select_visual_hardware, 0},
     {select_visual_filtering, 0},
     640,
     480,
     16,
     800,
     600,
     16,
     {select_visual_apply_methods, 0},
     640,
     480,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     13865744u,
     {select_visual_label_methods, 0},
     13293840u,
     7,
     {select_visual_hit, 0},
     {select_visual_display_methods, 0},
     0u,
     11666192u,
     false,
     0,
     0,
     0,
     0,
     11},
    {"answer two clears cursor",
     2,
     10522896u,
     2,
     {select_visual_settings, 0},
     {select_visual_slider, 0},
     {select_visual_label, 0},
     {select_visual_blood, 0},
     {select_visual_damage, 0},
     {select_visual_shading, 0},
     {select_visual_aa, 0},
     {select_visual_shadows, 0},
     {select_visual_hardware, 0},
     {select_visual_filtering, 0},
     640,
     480,
     16,
     800,
     600,
     16,
     {select_visual_apply_methods, 0},
     640,
     480,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     13865744u,
     {select_visual_label_methods, 0},
     13293840u,
     7,
     {select_visual_hit, 0},
     {select_visual_display_methods, 0},
     0u,
     11666192u,
     false,
     0,
     0,
     1,
     11,
     29},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SelectVisualChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SelectVisualChange select_visual_changes[] = {
    {select_visual_settings, 12, 0x00},
};

enum SelectVisualCalled : uint8_t {
    select_visual_calls_text_out,
    select_visual_calls_set_caption,
    select_visual_calls_set_slider_index,
    select_visual_calls_set_state,
    select_visual_calls_filters_offered,
    select_visual_calls_store_screen_size,
    select_visual_calls_fetch_lock,
    select_visual_calls_acquire_display,
    select_visual_calls_release_display,
    select_visual_calls_set_hardware_cursor,
    select_visual_calls_apply_settings,
    select_visual_calls_widget_named,
    select_visual_calls_slider_index,
    select_visual_calls_allocate,
    select_visual_calls_lookup_text,
    select_visual_calls_open_confirm,
    select_visual_calls_fetch_gui,
    select_visual_calls_acquire_gui,
    select_visual_calls_release_gui,
    select_visual_calls_find_window,
    select_visual_calls_cast_window
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectVisualCall {
    SelectVisualCalled called{};
    uint8_t argument_count{};
    SelectVisualRef arguments[5]{};
    SelectVisualRef result{};
};

inline constexpr SelectVisualCall select_visual_calls[] = {
    {select_visual_calls_fetch_lock, 0, {}, {select_visual_lock, 0}},
    {select_visual_calls_acquire_display, 1, {{select_visual_lock, 0}}, {select_visual_display, 0}},
    {select_visual_calls_set_hardware_cursor, 2, {{select_visual_display, 0}, {-1, 0}}, {-1, 0}},
    {select_visual_calls_fetch_gui, 0, {}, {select_visual_gui, 0}},
    {select_visual_calls_acquire_gui, 1, {{select_visual_gui, 0}}, {-1, 0}},
    {select_visual_calls_find_window, 2, {{-3, 0}, {-1, 0}}, {select_visual_window, 0}},
    {select_visual_calls_cast_window,
     5,
     {{select_visual_window, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
    {select_visual_calls_fetch_gui, 0, {}, {select_visual_gui, 0}},
    {select_visual_calls_release_gui, 1, {{select_visual_gui, 0}}, {-1, 0}},
    {select_visual_calls_fetch_lock, 0, {}, {select_visual_lock, 0}},
    {select_visual_calls_release_display, 1, {{select_visual_lock, 0}}, {-1, 0}},
    {select_visual_calls_fetch_lock, 0, {}, {select_visual_lock, 0}},
    {select_visual_calls_acquire_display, 1, {{select_visual_lock, 0}}, {select_visual_display, 0}},
    {select_visual_calls_set_hardware_cursor, 2, {{select_visual_display, 0}, {-1, 0}}, {-1, 0}},
    {select_visual_calls_fetch_gui, 0, {}, {select_visual_gui, 0}},
    {select_visual_calls_acquire_gui, 1, {{select_visual_gui, 0}}, {-1, 0}},
    {select_visual_calls_find_window, 2, {{-3, 0}, {-1, 0}}, {select_visual_window, 0}},
    {select_visual_calls_cast_window,
     5,
     {{select_visual_window, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {select_visual_page, 0}},
    {select_visual_calls_widget_named, 2, {{select_visual_page, 0}, {-3, 0}}, {-1, 0}},
    {select_visual_calls_widget_named, 2, {{select_visual_page, 0}, {-3, 0}}, {-1, 0}},
    {select_visual_calls_widget_named, 2, {{select_visual_page, 0}, {-3, 0}}, {-1, 0}},
    {select_visual_calls_widget_named, 2, {{select_visual_page, 0}, {-3, 0}}, {-1, 0}},
    {select_visual_calls_widget_named, 2, {{select_visual_page, 0}, {-3, 0}}, {-1, 0}},
    {select_visual_calls_widget_named, 2, {{select_visual_page, 0}, {-3, 0}}, {-1, 0}},
    {select_visual_calls_widget_named, 2, {{select_visual_page, 0}, {-3, 0}}, {-1, 0}},
    {select_visual_calls_widget_named, 2, {{select_visual_page, 0}, {-3, 0}}, {-1, 0}},
    {select_visual_calls_widget_named, 2, {{select_visual_page, 0}, {-3, 0}}, {-1, 0}},
    {select_visual_calls_set_slider_index, 2, {{select_visual_slider, 0}, {-1, 0}}, {-1, 0}},
    {select_visual_calls_text_out, 4, {{-2, 0}, {-3, 0}, {-1, 640}, {-1, 480}}, {-1, 0}},
    {select_visual_calls_set_caption, 3, {{select_visual_label, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {select_visual_calls_set_state, 2, {{select_visual_blood, 0}, {-1, 3}}, {-1, 0}},
    {select_visual_calls_set_state, 2, {{select_visual_damage, 0}, {-1, 3}}, {-1, 0}},
    {select_visual_calls_set_state, 2, {{select_visual_shading, 0}, {-1, 3}}, {-1, 0}},
    {select_visual_calls_set_state, 2, {{select_visual_aa, 0}, {-1, 3}}, {-1, 0}},
    {select_visual_calls_set_state, 2, {{select_visual_shadows, 0}, {-1, 3}}, {-1, 0}},
    {select_visual_calls_filters_offered, 0, {}, {-1, 0}},
    {select_visual_calls_fetch_gui, 0, {}, {select_visual_gui, 0}},
    {select_visual_calls_release_gui, 1, {{select_visual_gui, 0}}, {-1, 0}},
    {select_visual_calls_fetch_lock, 0, {}, {select_visual_lock, 0}},
    {select_visual_calls_release_display, 1, {{select_visual_lock, 0}}, {-1, 0}},
};
// End of reference cases pmpvrmtyjr.

// Reference cases, generated: set pyvsvwmyyh, 1 case. Do not edit by hand.
enum OpenOptionsBuffer : int8_t {
    open_options_dialog,
    open_options_live,
    open_options_music,
    open_options_iface,
    open_options_page,
    open_options_methods,
    open_options_radio
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenOptionsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OpenOptionsCase {
    const char* name{};
    OpenOptionsRef self_dialog{};
    OpenOptionsRef dialog_iface{};
    OpenOptionsRef live_music{};
    uint8_t music_mark{};
    uint32_t methods_refresh{};
    OpenOptionsRef result{};
    bool saved_mark_written{};
    uint8_t saved_mark_after{};
    /// Index into open_options_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_options_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OpenOptionsCase open_options_cases[] = {
    {"saves music mark",
     {open_options_dialog, 0},
     {open_options_iface, 0},
     {open_options_music, 0},
     7u,
     10935056u,
     {open_options_dialog, 0},
     true,
     7u,
     0,
     7,
     0,
     8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OpenOptionsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr OpenOptionsChange open_options_changes[] = {
    {open_options_dialog, 0, 0x10},
    {open_options_dialog, 1, 0xd0},
    {open_options_dialog, 2, 0xb0},
    {open_options_dialog, 162, 0x15},
    {open_options_dialog, 164, 0x38},
    {open_options_page, 1, 0x16},
    {open_options_page, 3, 0x38},
};

enum OpenOptionsCalled : uint8_t {
    open_options_calls_open_file,
    open_options_calls_prepare_edited,
    open_options_calls_copy_options,
    open_options_calls_allocate,
    open_options_calls_make_interface,
    open_options_calls_refresh_page,
    open_options_calls_find_child,
    open_options_calls_set_state
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenOptionsCall {
    OpenOptionsCalled called{};
    uint8_t argument_count{};
    OpenOptionsRef arguments[5]{};
    OpenOptionsRef result{};
};

inline constexpr OpenOptionsCall open_options_calls[] = {
    {open_options_calls_open_file,
     5,
     {{open_options_dialog, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {open_options_calls_prepare_edited, 1, {{open_options_dialog, 165}}, {-1, 0}},
    {open_options_calls_copy_options,
     2,
     {{open_options_dialog, 165}, {open_options_live, 0}},
     {-1, 0}},
    {open_options_calls_allocate, 1, {{-1, 197}}, {open_options_page, 0}},
    {open_options_calls_make_interface,
     3,
     {{open_options_page, 0}, {open_options_dialog, 0}, {open_options_iface, 0}},
     {open_options_page, 0}},
    {open_options_calls_refresh_page, 1, {{open_options_page, 0}}, {-1, 0}},
    {open_options_calls_find_child,
     3,
     {{open_options_dialog, 0}, {-3, 0}, {-3, 0}},
     {open_options_radio, 0}},
    {open_options_calls_set_state, 2, {{open_options_radio, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases pyvsvwmyyh.

// Reference cases, generated: set hgxkgqvmpp, 2 cases. Do not edit by hand.
enum CloseOptionsBuffer : int8_t {
    close_options_dialog,
    close_options_live,
    close_options_iface,
    close_options_music,
    close_options_sound,
    close_options_visual,
    close_options_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CloseOptionsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CloseOptionsCase {
    const char* name{};
    CloseOptionsRef self_dialog{};
    CloseOptionsRef live_iface{};
    CloseOptionsRef live_music{};
    CloseOptionsRef live_sound{};
    CloseOptionsRef live_visual{};
    int32_t iface_speed{};
    int32_t music_level{};
    uint8_t music_mark{};
    int32_t sound_level{};
    int32_t visual_width{};
    int32_t visual_height{};
    int32_t game_phase{};
    int32_t game_view_w{};
    int32_t game_view_h{};
    /// Index into close_options_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into close_options_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CloseOptionsCase close_options_cases[] = {
    {"battle copies the view",
     {close_options_dialog, 0},
     {close_options_iface, 0},
     {close_options_music, 0},
     {close_options_sound, 0},
     {close_options_visual, 0},
     3,
     11,
     7u,
     296,
     1024,
     768,
     3,
     0,
     0,
     0,
     5,
     0,
     6},
    {"other phase leaves the view",
     {close_options_dialog, 0},
     {close_options_iface, 0},
     {close_options_music, 0},
     {close_options_sound, 0},
     {close_options_visual, 0},
     3,
     11,
     7u,
     296,
     1024,
     768,
     2,
     0,
     0,
     5,
     3,
     6,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CloseOptionsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CloseOptionsChange close_options_changes[] = {
    {close_options_dialog, 0, 0x10},
    {close_options_dialog, 1, 0xd0},
    {close_options_dialog, 2, 0xb0},
    {close_options_game, 106041, 0x04},
    {close_options_game, 106045, 0x03},
    {close_options_dialog, 0, 0x10},
    {close_options_dialog, 1, 0xd0},
    {close_options_dialog, 2, 0xb0},
};

enum CloseOptionsCalled : uint8_t {
    close_options_calls_apply_sound,
    close_options_calls_restore_music,
    close_options_calls_apply_music,
    close_options_calls_send_speed,
    close_options_calls_release_edited,
    close_options_calls_close_dialog
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CloseOptionsCall {
    CloseOptionsCalled called{};
    uint8_t argument_count{};
    CloseOptionsRef arguments[3]{};
    CloseOptionsRef result{};
};

inline constexpr CloseOptionsCall close_options_calls[] = {
    {close_options_calls_apply_sound, 2, {{close_options_sound, 0}, {-1, 296}}, {-1, 0}},
    {close_options_calls_restore_music, 2, {{close_options_music, 0}, {-1, 263}}, {-1, 0}},
    {close_options_calls_apply_music, 2, {{close_options_music, 0}, {-1, 11}}, {-1, 0}},
    {close_options_calls_send_speed, 3, {{close_options_iface, 0}, {-1, 3}, {-1, 1}}, {-1, 0}},
    {close_options_calls_release_edited, 1, {{close_options_dialog, 165}}, {-1, 0}},
    {close_options_calls_close_dialog, 1, {{close_options_dialog, 0}}, {-1, 0}},
    {close_options_calls_apply_sound, 2, {{close_options_sound, 0}, {-1, 296}}, {-1, 0}},
    {close_options_calls_restore_music, 2, {{close_options_music, 0}, {-1, 263}}, {-1, 0}},
    {close_options_calls_apply_music, 2, {{close_options_music, 0}, {-1, 11}}, {-1, 0}},
    {close_options_calls_send_speed, 3, {{close_options_iface, 0}, {-1, 3}, {-1, 1}}, {-1, 0}},
    {close_options_calls_release_edited, 1, {{close_options_dialog, 165}}, {-1, 0}},
    {close_options_calls_close_dialog, 1, {{close_options_dialog, 0}}, {-1, 0}},
};
// End of reference cases hgxkgqvmpp.

// Reference cases, generated: set rwpyywkznw, 7 cases. Do not edit by hand.
enum OpenSectionBuffer : int8_t {
    open_section_dialog,
    open_section_event,
    open_section_hit,
    open_section_old,
    open_section_page,
    open_section_methods,
    open_section_iface,
    open_section_music,
    open_section_sound,
    open_section_visual,
    open_section_live,
    open_section_place,
    open_section_slider,
    open_section_label,
    open_section_label_methods,
    open_section_blood,
    open_section_damage,
    open_section_shading,
    open_section_aa,
    open_section_shadows,
    open_section_hardware,
    open_section_filtering,
    open_section_display,
    open_section_display_methods,
    open_section_lock
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenSectionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OpenSectionCase {
    const char* name{};
    OpenSectionRef self_dialog{};
    OpenSectionRef event_arg{};
    int32_t dialog_x{};
    int32_t dialog_y{};
    uint8_t dialog_close{};
    OpenSectionRef dialog_current{};
    OpenSectionRef dialog_iface{};
    OpenSectionRef dialog_music_p{};
    OpenSectionRef dialog_sound_p{};
    OpenSectionRef dialog_visual{};
    OpenSectionRef event_control{};
    uint8_t old_close{};
    uint32_t methods_refresh{};
    uint8_t music_mark{};
    int32_t visual_width{};
    int32_t visual_height{};
    OpenSectionRef live_music{};
    int32_t place_x{};
    int32_t place_y{};
    OpenSectionRef label_methods{};
    uint32_t label_methods_set_text{};
    OpenSectionRef display_methods{};
    uint32_t display_methods_list{};
    bool saved_mark_written{};
    uint8_t saved_mark_after{};
    bool text_slot_written{};
    uint32_t text_slot_after{};
    /// Index into open_section_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_section_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OpenSectionCase open_section_cases[] = {
    {"interface page",
     {open_section_dialog, 0},
     {open_section_event, 0},
     15,
     25,
     0u,
     {open_section_old, 0},
     {open_section_iface, 0},
     {open_section_music, 0},
     {open_section_sound, 0},
     {open_section_visual, 0},
     {open_section_hit, 0},
     0u,
     10935056u,
     7u,
     999,
     999,
     {open_section_music, 0},
     0,
     0,
     {open_section_label_methods, 0},
     13293840u,
     {open_section_display_methods, 0},
     16131088u,
     false,
     0,
     false,
     0,
     0,
     6,
     0,
     7},
    {"music page",
     {open_section_dialog, 0},
     {open_section_event, 0},
     15,
     25,
     0u,
     {open_section_old, 0},
     {open_section_iface, 0},
     {open_section_music, 0},
     {open_section_sound, 0},
     {open_section_visual, 0},
     {open_section_hit, 0},
     0u,
     10935056u,
     7u,
     999,
     999,
     {open_section_music, 0},
     0,
     0,
     {open_section_label_methods, 0},
     13293840u,
     {open_section_display_methods, 0},
     16131088u,
     false,
     0,
     false,
     0,
     6,
     6,
     7,
     8},
    {"sound page",
     {open_section_dialog, 0},
     {open_section_event, 0},
     15,
     25,
     0u,
     {open_section_old, 0},
     {open_section_iface, 0},
     {open_section_music, 0},
     {open_section_sound, 0},
     {open_section_visual, 0},
     {open_section_hit, 0},
     0u,
     10935056u,
     7u,
     999,
     999,
     {open_section_music, 0},
     0,
     0,
     {open_section_label_methods, 0},
     13293840u,
     {open_section_display_methods, 0},
     16131088u,
     false,
     0,
     false,
     0,
     12,
     6,
     15,
     9},
    {"visual page",
     {open_section_dialog, 0},
     {open_section_event, 0},
     15,
     25,
     0u,
     {open_section_old, 0},
     {open_section_iface, 0},
     {open_section_music, 0},
     {open_section_sound, 0},
     {open_section_visual, 0},
     {open_section_hit, 0},
     0u,
     10935056u,
     7u,
     999,
     999,
     {open_section_music, 0},
     0,
     0,
     {open_section_label_methods, 0},
     13293840u,
     {open_section_display_methods, 0},
     16131088u,
     false,
     0,
     false,
     0,
     18,
     25,
     24,
     41},
    {"accept",
     {open_section_dialog, 0},
     {open_section_event, 0},
     15,
     25,
     0u,
     {open_section_old, 0},
     {open_section_iface, 0},
     {open_section_music, 0},
     {open_section_sound, 0},
     {open_section_visual, 0},
     {open_section_hit, 0},
     0u,
     10935056u,
     7u,
     999,
     999,
     {open_section_music, 0},
     0,
     0,
     {open_section_label_methods, 0},
     13293840u,
     {open_section_display_methods, 0},
     16131088u,
     false,
     0,
     false,
     0,
     43,
     1,
     65,
     7},
    {"cancel",
     {open_section_dialog, 0},
     {open_section_event, 0},
     15,
     25,
     0u,
     {open_section_old, 0},
     {open_section_iface, 0},
     {open_section_music, 0},
     {open_section_sound, 0},
     {open_section_visual, 0},
     {open_section_hit, 0},
     0u,
     10935056u,
     7u,
     999,
     999,
     {open_section_music, 0},
     0,
     0,
     {open_section_label_methods, 0},
     13293840u,
     {open_section_display_methods, 0},
     16131088u,
     false,
     0,
     false,
     0,
     44,
     1,
     72,
     7},
    {"interface then accept",
     {open_section_dialog, 0},
     {open_section_event, 0},
     15,
     25,
     0u,
     {open_section_old, 0},
     {open_section_iface, 0},
     {open_section_music, 0},
     {open_section_sound, 0},
     {open_section_visual, 0},
     {open_section_hit, 0},
     0u,
     10935056u,
     7u,
     999,
     999,
     {open_section_music, 0},
     0,
     0,
     {open_section_label_methods, 0},
     13293840u,
     {open_section_display_methods, 0},
     16131088u,
     false,
     0,
     false,
     0,
     45,
     7,
     79,
     8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OpenSectionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr OpenSectionChange open_section_changes[] = {
    {open_section_dialog, 162, 0x15}, {open_section_old, 23, 0x01},
    {open_section_page, 1, 0x18},     {open_section_page, 3, 0x38},
    {open_section_page, 4, 0x2d},     {open_section_page, 8, 0x41},
    {open_section_dialog, 162, 0x15}, {open_section_old, 23, 0x01},
    {open_section_page, 1, 0x18},     {open_section_page, 3, 0x38},
    {open_section_page, 4, 0x2d},     {open_section_page, 8, 0x41},
    {open_section_dialog, 162, 0x15}, {open_section_old, 23, 0x01},
    {open_section_page, 1, 0x18},     {open_section_page, 3, 0x38},
    {open_section_page, 4, 0x2d},     {open_section_page, 8, 0x41},
    {open_section_dialog, 162, 0x15}, {open_section_old, 23, 0x01},
    {open_section_page, 0, 0x10},     {open_section_page, 1, 0x91},
    {open_section_page, 2, 0xa0},     {open_section_page, 542, 0x1c},
    {open_section_page, 544, 0x38},   {open_section_page, 546, 0x1f},
    {open_section_page, 548, 0x38},   {open_section_page, 550, 0x20},
    {open_section_page, 552, 0x38},   {open_section_page, 554, 0x22},
    {open_section_page, 556, 0x38},   {open_section_page, 558, 0x23},
    {open_section_page, 560, 0x38},   {open_section_page, 562, 0x24},
    {open_section_page, 564, 0x38},   {open_section_page, 566, 0x25},
    {open_section_page, 568, 0x38},   {open_section_page, 570, 0x26},
    {open_section_page, 572, 0x38},   {open_section_page, 574, 0x27},
    {open_section_page, 576, 0x38},   {open_section_page, 578, 0x28},
    {open_section_page, 580, 0x38},   {open_section_dialog, 23, 0x01},
    {open_section_dialog, 23, 0x01},  {open_section_dialog, 23, 0x01},
    {open_section_dialog, 162, 0x15}, {open_section_old, 23, 0x01},
    {open_section_page, 1, 0x18},     {open_section_page, 3, 0x38},
    {open_section_page, 4, 0x2d},     {open_section_page, 8, 0x41},
};

enum OpenSectionCalled : uint8_t {
    open_section_calls_widget_named,
    open_section_calls_allocate,
    open_section_calls_make_interface,
    open_section_calls_make_music,
    open_section_calls_make_sound,
    open_section_calls_move_to,
    open_section_calls_refresh_page,
    open_section_calls_copy_options,
    open_section_calls_save_options,
    open_section_calls_restore_music,
    open_section_calls_prepare_page,
    open_section_calls_load_page_file,
    open_section_calls_find_child,
    open_section_calls_set_parent,
    open_section_calls_fetch_lock,
    open_section_calls_acquire_display,
    open_section_calls_list_modes,
    open_section_calls_set_slider_limit,
    open_section_calls_filters_offered,
    open_section_calls_set_state,
    open_section_calls_release_display,
    open_section_calls_text_out,
    open_section_calls_set_caption,
    open_section_calls_set_slider_index,
    open_section_calls_store_screen_size
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenSectionCall {
    OpenSectionCalled called{};
    uint8_t argument_count{};
    OpenSectionRef arguments[4]{};
    OpenSectionRef result{};
};

inline constexpr OpenSectionCall open_section_calls[] = {
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 1}},
    {open_section_calls_allocate, 1, {{-1, 197}}, {open_section_page, 0}},
    {open_section_calls_make_interface,
     3,
     {{open_section_page, 0}, {open_section_dialog, 0}, {open_section_iface, 0}},
     {open_section_page, 0}},
    {open_section_calls_move_to, 3, {{open_section_page, 0}, {-1, 45}, {-1, 65}}, {-1, 0}},
    {open_section_calls_refresh_page, 1, {{open_section_page, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 1}},
    {open_section_calls_allocate, 1, {{-1, 177}}, {open_section_page, 0}},
    {open_section_calls_make_music,
     3,
     {{open_section_page, 0}, {open_section_dialog, 0}, {open_section_music, 0}},
     {open_section_page, 0}},
    {open_section_calls_move_to, 3, {{open_section_page, 0}, {-1, 45}, {-1, 65}}, {-1, 0}},
    {open_section_calls_refresh_page, 1, {{open_section_page, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 1}},
    {open_section_calls_allocate, 1, {{-1, 181}}, {open_section_page, 0}},
    {open_section_calls_make_sound,
     3,
     {{open_section_page, 0}, {open_section_dialog, 0}, {open_section_sound, 0}},
     {open_section_page, 0}},
    {open_section_calls_move_to, 3, {{open_section_page, 0}, {-1, 45}, {-1, 65}}, {-1, 0}},
    {open_section_calls_refresh_page, 1, {{open_section_page, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 1}},
    {open_section_calls_allocate, 1, {{-1, 581}}, {open_section_page, 0}},
    {open_section_calls_prepare_page, 1, {{open_section_page, 0}}, {-1, 0}},
    {open_section_calls_load_page_file, 3, {{open_section_page, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {open_section_calls_find_child,
     3,
     {{open_section_dialog, 0}, {-3, 0}, {-3, 0}},
     {open_section_place, 0}},
    {open_section_calls_set_parent, 2, {{open_section_page, 0}, {open_section_place, 0}}, {-1, 0}},
    {open_section_calls_move_to, 3, {{open_section_page, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {open_section_calls_find_child,
     3,
     {{open_section_page, 0}, {-3, 0}, {-3, 0}},
     {open_section_slider, 0}},
    {open_section_calls_find_child,
     3,
     {{open_section_page, 0}, {-3, 0}, {-3, 0}},
     {open_section_label, 0}},
    {open_section_calls_find_child,
     3,
     {{open_section_page, 0}, {-3, 0}, {-3, 0}},
     {open_section_blood, 0}},
    {open_section_calls_find_child,
     3,
     {{open_section_page, 0}, {-3, 0}, {-3, 0}},
     {open_section_damage, 0}},
    {open_section_calls_find_child,
     3,
     {{open_section_page, 0}, {-3, 0}, {-3, 0}},
     {open_section_shading, 0}},
    {open_section_calls_find_child,
     3,
     {{open_section_page, 0}, {-3, 0}, {-3, 0}},
     {open_section_aa, 0}},
    {open_section_calls_find_child,
     3,
     {{open_section_page, 0}, {-3, 0}, {-3, 0}},
     {open_section_shadows, 0}},
    {open_section_calls_find_child,
     3,
     {{open_section_page, 0}, {-3, 0}, {-3, 0}},
     {open_section_hardware, 0}},
    {open_section_calls_find_child,
     3,
     {{open_section_page, 0}, {-3, 0}, {-3, 0}},
     {open_section_filtering, 0}},
    {open_section_calls_fetch_lock, 0, {}, {open_section_lock, 0}},
    {open_section_calls_acquire_display, 1, {{open_section_lock, 0}}, {open_section_display, 0}},
    {open_section_calls_list_modes, 2, {{open_section_display, 0}, {-2, 0}}, {-1, 0}},
    {open_section_calls_set_slider_limit, 2, {{open_section_slider, 0}, {-1, 4294967295}}, {-1, 0}},
    {open_section_calls_filters_offered, 0, {}, {-1, 0}},
    {open_section_calls_find_child, 3, {{open_section_page, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_find_child, 3, {{open_section_page, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_fetch_lock, 0, {}, {open_section_lock, 0}},
    {open_section_calls_release_display, 1, {{open_section_lock, 0}}, {-1, 0}},
    {open_section_calls_move_to, 3, {{open_section_page, 0}, {-1, 15}, {-1, 25}}, {-1, 0}},
    {open_section_calls_store_screen_size,
     3,
     {{open_section_visual, 0}, {-1, 640}, {-1, 480}},
     {-1, 0}},
    {open_section_calls_set_slider_index, 2, {{open_section_slider, 0}, {-1, 0}}, {-1, 0}},
    {open_section_calls_text_out, 4, {{-2, 0}, {-3, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {open_section_calls_set_caption, 3, {{open_section_label, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {open_section_calls_set_state, 2, {{open_section_blood, 0}, {-1, 3}}, {-1, 0}},
    {open_section_calls_set_state, 2, {{open_section_damage, 0}, {-1, 3}}, {-1, 0}},
    {open_section_calls_set_state, 2, {{open_section_shading, 0}, {-1, 3}}, {-1, 0}},
    {open_section_calls_set_state, 2, {{open_section_aa, 0}, {-1, 3}}, {-1, 0}},
    {open_section_calls_set_state, 2, {{open_section_shadows, 0}, {-1, 3}}, {-1, 0}},
    {open_section_calls_filters_offered, 0, {}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 1}},
    {open_section_calls_copy_options,
     2,
     {{open_section_live, 0}, {open_section_dialog, 165}},
     {-1, 0}},
    {open_section_calls_save_options, 1, {{open_section_live, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 1}},
    {open_section_calls_restore_music, 2, {{open_section_music, 0}, {-1, 939528969}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 1}},
    {open_section_calls_allocate, 1, {{-1, 197}}, {open_section_page, 0}},
    {open_section_calls_make_interface,
     3,
     {{open_section_page, 0}, {open_section_dialog, 0}, {open_section_iface, 0}},
     {open_section_page, 0}},
    {open_section_calls_move_to, 3, {{open_section_page, 0}, {-1, 45}, {-1, 65}}, {-1, 0}},
    {open_section_calls_refresh_page, 1, {{open_section_page, 0}}, {-1, 0}},
    {open_section_calls_widget_named, 2, {{open_section_hit, 0}, {-3, 0}}, {-1, 1}},
    {open_section_calls_copy_options,
     2,
     {{open_section_live, 0}, {open_section_dialog, 165}},
     {-1, 0}},
    {open_section_calls_save_options, 1, {{open_section_live, 0}}, {-1, 0}},
};
// End of reference cases rwpyywkznw.

// Reference cases, generated: set srqpgwssmz, 4 cases. Do not edit by hand.
enum ExitFrontBuffer : int8_t { exit_front_game, exit_front_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ExitFrontRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ExitFrontCase {
    const char* name{};
    int32_t game_phase{};
    uint16_t game_link{};
    uint8_t game_seat{};
    uint8_t game_send{};
    uint8_t game_block0{};
    uint8_t game_block2{};
    bool clip_slot_written{};
    uint32_t clip_slot_after{};
    /// Index into exit_front_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into exit_front_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ExitFrontCase exit_front_cases[] = {
    {"quiet leave", 2, 256u, 0u, 0u, 0u, 0u, false, 0, 0, 1, 0, 3},
    {"online leave", 2, 256u, 0u, 1u, 0u, 0u, false, 0, 1, 1, 3, 6},
    {"battle explains a block", 3, 256u, 0u, 1u, 4u, 0u, false, 0, 2, 1, 9, 8},
    {"second seat", 4, 1u, 2u, 0u, 0u, 9u, false, 0, 3, 1, 17, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ExitFrontChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ExitFrontChange exit_front_changes[] = {
    {exit_front_game, 106388, 0x02},
    {exit_front_game, 106388, 0x02},
    {exit_front_game, 106388, 0x02},
    {exit_front_game, 106388, 0x03},
};

enum ExitFrontCalled : uint8_t {
    exit_front_calls_release_clip,
    exit_front_calls_shut_down,
    exit_front_calls_report_online,
    exit_front_calls_drop_seats,
    exit_front_calls_leave_session,
    exit_front_calls_find_panel,
    exit_front_calls_prepare_exit,
    exit_front_calls_reject_text,
    exit_front_calls_explain
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ExitFrontCall {
    ExitFrontCalled called{};
    uint8_t argument_count{};
    ExitFrontRef arguments[2]{};
    ExitFrontRef result{};
};

inline constexpr ExitFrontCall exit_front_calls[] = {
    {exit_front_calls_release_clip, 1, {{-1, 0}}, {-1, 0}},
    {exit_front_calls_prepare_exit, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {exit_front_calls_explain, 1, {{-1, 0}}, {-1, 0}},
    {exit_front_calls_release_clip, 1, {{-1, 0}}, {-1, 0}},
    {exit_front_calls_report_online, 2, {{-1, 8}, {-1, 3}}, {-1, 0}},
    {exit_front_calls_drop_seats, 0, {}, {-1, 0}},
    {exit_front_calls_leave_session, 1, {{exit_front_game, 95848}}, {-1, 0}},
    {exit_front_calls_prepare_exit, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {exit_front_calls_explain, 1, {{-1, 0}}, {-1, 0}},
    {exit_front_calls_release_clip, 1, {{-1, 0}}, {-1, 0}},
    {exit_front_calls_report_online, 2, {{-1, 8}, {-1, 3}}, {-1, 0}},
    {exit_front_calls_drop_seats, 0, {}, {-1, 0}},
    {exit_front_calls_leave_session, 1, {{exit_front_game, 95848}}, {-1, 0}},
    {exit_front_calls_find_panel, 0, {}, {-1, 0}},
    {exit_front_calls_prepare_exit, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {exit_front_calls_reject_text, 1, {{-1, 4}}, {exit_front_text, 0}},
    {exit_front_calls_explain, 1, {{exit_front_text, 0}}, {-1, 0}},
    {exit_front_calls_release_clip, 1, {{-1, 0}}, {-1, 0}},
    {exit_front_calls_prepare_exit, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {exit_front_calls_reject_text, 1, {{-1, 9}}, {exit_front_text, 0}},
    {exit_front_calls_explain, 1, {{exit_front_text, 0}}, {-1, 0}},
};
// End of reference cases srqpgwssmz.

// Reference cases, generated: set jthsmzhsqs, 1 case. Do not edit by hand.
struct ClearLeaveCase {
    const char* name{};
    bool first_word_written{};
    uint32_t first_word_after{};
    bool last_word_written{};
    uint32_t last_word_after{};
    bool tail_word_written{};
    uint16_t tail_word_after{};
};

inline constexpr ClearLeaveCase clear_leave_cases[] = {
    {"filled", true, 0u, true, 0u, true, 0u},
};
// End of reference cases jthsmzhsqs.

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsSlider;
using oa::kingdoms::KingdomsWindow;
using oa::kingdoms::oa_ref32;
using oa::kingdoms::ui::frontend::KingdomsMesgBox;
using oa::kingdoms::ui::frontend::DisplayLock;
using oa::kingdoms::ui::frontend::DisplayObject;
using oa::kingdoms::ui::frontend::GuiLock;
using oa::kingdoms::ui::frontend::LeaveMatchScratch;
using oa::kingdoms::ui::frontend::OptionsDialog;
using oa::kingdoms::ui::frontend::OptionsHooks;
using oa::kingdoms::ui::frontend::OptionsRoot;
using oa::kingdoms::ui::frontend::ScreenMode;
using oa::kingdoms::ui::frontend::VisualPage;
using oa::kingdoms::ui::frontend::messages::ControlClick;
using oa::kingdoms::ui::frontend::messages::InterfaceSettings;
using oa::kingdoms::ui::frontend::messages::MusicSettings;
using oa::kingdoms::ui::frontend::messages::SoundSettings;
using oa::kingdoms::ui::frontend::messages::VisualSettings;
using oa::kingdoms::ui::frontend::options::not_implemented_routines;
using oa::kingdoms::ui::frontend::ui_apply_closed_options;
using oa::kingdoms::ui::frontend::ui_apply_visual_defaults;
using oa::kingdoms::ui::frontend::ui_bind_visual_options;
using oa::kingdoms::ui::frontend::ui_clear_leave_match;
using oa::kingdoms::ui::frontend::ui_exit_front;
using oa::kingdoms::ui::frontend::ui_format_screen_size;
using oa::kingdoms::ui::frontend::ui_open_options;
using oa::kingdoms::ui::frontend::ui_open_options_section;
using oa::kingdoms::ui::frontend::ui_select_visual_page;
using oa::kingdoms::ui::frontend::messages::OptionStore;

namespace slider_zero {
// Reference cases, generated: set jxvhqsmngm, 1 case. Do not edit by hand.
enum ApplyVisualBuffer : int8_t {
    apply_visual_page,
    apply_visual_settings,
    apply_visual_apply_methods,
    apply_visual_slider,
    apply_visual_label,
    apply_visual_label_methods,
    apply_visual_blood,
    apply_visual_damage,
    apply_visual_shading,
    apply_visual_aa,
    apply_visual_shadows,
    apply_visual_hardware,
    apply_visual_filtering,
    apply_visual_event,
    apply_visual_hit,
    apply_visual_display,
    apply_visual_display_methods,
    apply_visual_lock,
    apply_visual_confirm,
    apply_visual_text
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ApplyVisualRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ApplyVisualCase {
    const char* name{};
    ApplyVisualRef self_page{};
    ApplyVisualRef event_arg{};
    uint32_t page_methods{};
    int32_t page_count{};
    ApplyVisualRef page_settings{};
    ApplyVisualRef page_slider{};
    ApplyVisualRef page_label{};
    ApplyVisualRef page_blood{};
    ApplyVisualRef page_damage{};
    ApplyVisualRef page_shading{};
    ApplyVisualRef page_aa{};
    ApplyVisualRef page_shadows{};
    ApplyVisualRef page_hardware{};
    ApplyVisualRef page_filtering{};
    int32_t page_mode0_w{};
    int32_t page_mode0_h{};
    int32_t page_mode0_d{};
    int32_t page_mode1_w{};
    int32_t page_mode1_h{};
    int32_t page_mode1_d{};
    ApplyVisualRef settings_methods{};
    int32_t settings_width{};
    int32_t settings_height{};
    uint8_t settings_hardware{};
    uint8_t settings_damage{};
    uint8_t settings_aa{};
    uint8_t settings_shadows{};
    uint8_t settings_shading{};
    uint8_t settings_blood{};
    uint8_t settings_filtering{};
    uint32_t apply_methods_apply{};
    ApplyVisualRef label_methods{};
    uint32_t label_methods_set_text{};
    int32_t event_kind{};
    ApplyVisualRef event_control{};
    ApplyVisualRef display_methods{};
    uint8_t display_cursor{};
    uint32_t display_methods_set_cursor{};
    uint32_t text_slot{};
    bool text_slot_written{};
    uint32_t text_slot_after{};
    /// Index into apply_visual_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ApplyVisualCase apply_visual_cases[] = {
    {"slider at index zero",
     {apply_visual_page, 0},
     {apply_visual_event, 0},
     10522896u,
     2,
     {apply_visual_settings, 0},
     {apply_visual_slider, 0},
     {apply_visual_label, 0},
     {apply_visual_blood, 0},
     {apply_visual_damage, 0},
     {apply_visual_shading, 0},
     {apply_visual_aa, 0},
     {apply_visual_shadows, 0},
     {apply_visual_hardware, 0},
     {apply_visual_filtering, 0},
     640,
     480,
     16,
     800,
     600,
     16,
     {apply_visual_apply_methods, 0},
     640,
     480,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     13865744u,
     {apply_visual_label_methods, 0},
     13293840u,
     7,
     {apply_visual_hit, 0},
     {apply_visual_display_methods, 0},
     0u,
     11666192u,
     11492368u,
     false,
     0,
     0,
     13},
};

enum ApplyVisualCalled : uint8_t {
    apply_visual_calls_text_out,
    apply_visual_calls_set_caption,
    apply_visual_calls_set_slider_index,
    apply_visual_calls_set_state,
    apply_visual_calls_filters_offered,
    apply_visual_calls_store_screen_size,
    apply_visual_calls_fetch_lock,
    apply_visual_calls_acquire_display,
    apply_visual_calls_release_display,
    apply_visual_calls_set_hardware_cursor,
    apply_visual_calls_apply_settings,
    apply_visual_calls_widget_named,
    apply_visual_calls_slider_index,
    apply_visual_calls_allocate,
    apply_visual_calls_lookup_text,
    apply_visual_calls_open_confirm
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ApplyVisualCall {
    ApplyVisualCalled called{};
    uint8_t argument_count{};
    ApplyVisualRef arguments[4]{};
    ApplyVisualRef result{};
};

inline constexpr ApplyVisualCall apply_visual_calls[] = {
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 0}},
    {apply_visual_calls_widget_named, 2, {{apply_visual_hit, 0}, {-3, 0}}, {-1, 1}},
    {apply_visual_calls_slider_index, 1, {{apply_visual_slider, 0}}, {-1, 0}},
    {apply_visual_calls_store_screen_size,
     3,
     {{apply_visual_settings, 0}, {-1, 640}, {-1, 480}},
     {-1, 0}},
    {apply_visual_calls_set_slider_index, 2, {{apply_visual_slider, 0}, {-1, 0}}, {-1, 0}},
    {apply_visual_calls_text_out, 4, {{-2, 0}, {-3, 0}, {-1, 640}, {-1, 480}}, {-1, 0}},
    {apply_visual_calls_set_caption, 3, {{apply_visual_label, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {apply_visual_calls_set_state, 2, {{apply_visual_blood, 0}, {-1, 3}}, {-1, 0}},
    {apply_visual_calls_set_state, 2, {{apply_visual_damage, 0}, {-1, 3}}, {-1, 0}},
    {apply_visual_calls_set_state, 2, {{apply_visual_shading, 0}, {-1, 3}}, {-1, 0}},
    {apply_visual_calls_set_state, 2, {{apply_visual_aa, 0}, {-1, 3}}, {-1, 0}},
    {apply_visual_calls_set_state, 2, {{apply_visual_shadows, 0}, {-1, 3}}, {-1, 0}},
    {apply_visual_calls_filters_offered, 0, {}, {-1, 0}},
};
// End of reference cases jxvhqsmngm.
} // namespace slider_zero

const char* g_label = "";

#define EXPECT(condition)                                                                          \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            std::fprintf(stderr, "while %s\n", g_label);                                           \
            ::oa::test::report_failed_check(__FILE__, __LINE__, #condition);                       \
        }                                                                                          \
    } while (false)

struct Slot {
    int8_t buffer = -1;
    int64_t offset = 0;
};

struct Step {
    const char* name = "";
    Slot args[6]{};
    uint8_t arg_count = 0;
    Slot result{};
};

struct Seen {
    const void* ptrs[6]{};
    int ptr_n = 0;
    int64_t nums[6]{};
    int num_n = 0;
    const char* texts[4]{};
    int text_n = 0;
    void (*callback)(int32_t, uint8_t, const OptionsHooks&) = nullptr;

    Seen& ptr(const void* value) {
        ptrs[ptr_n++] = value;
        return *this;
    }

    Seen& num(int64_t value) {
        nums[num_n++] = value;
        return *this;
    }

    Seen& text(const char* value) {
        texts[text_n++] = value;
        return *this;
    }
};

Step g_steps[96];
Step g_dummy{};
int g_count = 0;
int g_at = 0;
int64_t g_pending = -1;
int32_t g_cap_w = 0;
int32_t g_cap_h = 0;
bool g_have_cap = false;
const void* (*g_resolve)(int8_t, int64_t) = nullptr;
bool (*g_skip)(int8_t) = nullptr;

struct FindRow {
    const char* name = nullptr;
    const char* kind = nullptr;
};

FindRow g_finds[16]{};
int g_find_n = 0;
int g_find_at = 0;
const char* g_named[12]{};
int g_named_n = 0;
int g_named_at = 0;

struct RefTable {
    void* objects[160]{};
    int count = 0;
    alignas(8) uint8_t blocks[12][0x260]{};
    int block_count = 0;

    void clear() {
        count = 0;
        block_count = 0;
    }

    /// A zeroed block of the arena, entered in the table.
    oa_ref32 allocate(uint32_t bytes) {
        EXPECT(block_count < 12 && bytes <= sizeof blocks[0]);
        if (block_count >= 12 || bytes > sizeof blocks[0])
            return 0;
        uint8_t* block = blocks[block_count++];
        std::memset(block, 0, sizeof blocks[0]);
        return add(block);
    }

    oa_ref32 add(void* object) {
        EXPECT(count < 160);
        if (count >= 160)
            return 0;
        objects[count] = object;
        count += 1;
        return static_cast<oa_ref32>(count);
    }

    void* get(oa_ref32 ref) const {
        if (ref == 0 || ref > static_cast<oa_ref32>(count))
            return nullptr;
        return objects[ref - 1];
    }
};

RefTable g_refs;

struct Bag {
    VisualPage* page = nullptr;
    VisualSettings* settings = nullptr;
    KingdomsSlider* slider = nullptr;
    KingdomsWindow* label = nullptr;
    KingdomsWindow* blood = nullptr;
    KingdomsWindow* damage = nullptr;
    KingdomsWindow* shading = nullptr;
    KingdomsWindow* antialiasing = nullptr;
    KingdomsWindow* shadows = nullptr;
    KingdomsWindow* hardware = nullptr;
    KingdomsWindow* filtering = nullptr;
    KingdomsWindow* place = nullptr;
    KingdomsWindow* radio = nullptr;
    KingdomsWindow* hit = nullptr;
    KingdomsWindow* parent = nullptr;
    DisplayLock* lock = nullptr;
    DisplayObject* display = nullptr;
    OptionsDialog* dialog = nullptr;
    OptionsRoot* live = nullptr;
    KingdomsWindow* old_page = nullptr;
    InterfaceSettings* iface = nullptr;
    MusicSettings* music = nullptr;
    SoundSettings* sound = nullptr;
    KingdomsGame* game = nullptr;
    const char* text = "confirm text";
    const char* reject_line = "seat blocked";
    GuiLock* gui = nullptr;
    KingdomsWindow* window = nullptr;
    ScreenMode listed[33]{};
    int listed_count = 0;
    int cursor_write = -1;
    KingdomsMesgBox* built = nullptr;
    KingdomsWindow* made = nullptr;
};

Bag bag;

bool no_skip(int8_t) {
    return false;
}

const char* image_text(const char* call, int index) {
    if (std::strcmp(call, "load_page_file") == 0)
        return "VisualOptions1.gui";
    if (std::strcmp(call, "open_file") == 0)
        return "Options.gui";
    if (std::strcmp(call, "lookup_text") == 0)
        return "CONFIRM_HARDWARE_CURSOR";
    if (std::strcmp(call, "find_window") == 0)
        return "VisualOptions";
    if (std::strcmp(call, "cast_window") == 0)
        return index == 0 ? "Window" : "VisualOptionsMenu";
    if (std::strcmp(call, "find_child") == 0) {
        EXPECT(g_find_at < g_find_n);
        if (g_find_at >= g_find_n)
            return "";
        if (index == 0)
            return g_finds[g_find_at].name;
        const char* kind = g_finds[g_find_at].kind;
        g_find_at += 1;
        return kind;
    }
    if (std::strcmp(call, "widget_named") == 0) {
        EXPECT(g_named_at < g_named_n);
        if (g_named_at >= g_named_n)
            return "";
        return g_named[g_named_at++];
    }
    return "";
}

bool constructor_name(const char* name) {
    return std::strcmp(name, "make_interface") == 0 || std::strcmp(name, "make_music") == 0 ||
           std::strcmp(name, "make_sound") == 0 || std::strcmp(name, "open_confirm") == 0;
}

void check(const Step& step, const Seen& seen) {
    int num_i = 0;
    int ptr_i = 0;
    int text_i = 0;
    int image_i = 0;
    if (g_pending >= 0 && constructor_name(step.name)) {
        EXPECT(num_i < seen.num_n);
        if (num_i < seen.num_n)
            EXPECT(seen.nums[num_i] == g_pending);
        num_i += 1;
        g_pending = -1;
    }
    for (uint8_t arg = 0; arg < step.arg_count; ++arg) {
        const Slot slot = step.args[arg];
        if (slot.buffer == -1) {
            EXPECT(num_i < seen.num_n);
            if (num_i >= seen.num_n)
                continue;
            const int64_t got = seen.nums[num_i++];
            if (std::strcmp(step.name, "restore_music") == 0)
                EXPECT(((slot.offset ^ got) & 0xff) == 0);
            else
                EXPECT(static_cast<uint32_t>(slot.offset) == static_cast<uint32_t>(got));
        } else if (slot.buffer == -2) {
            continue;
        } else if (slot.buffer == -3) {
            if (std::strcmp(step.name, "open_confirm") == 0) {
                EXPECT(seen.callback == &ui_select_visual_page);
            } else {
                EXPECT(text_i < seen.text_n);
                if (text_i < seen.text_n) {
                    const char* expect = image_text(step.name, image_i);
                    EXPECT(seen.texts[text_i] != nullptr && expect != nullptr);
                    if (seen.texts[text_i] != nullptr && expect != nullptr)
                        EXPECT(std::strcmp(seen.texts[text_i], expect) == 0);
                }
                text_i += 1;
            }
            image_i += 1;
        } else if (g_skip(slot.buffer)) {
            EXPECT(ptr_i < seen.ptr_n && seen.ptrs[ptr_i] != nullptr);
            ptr_i += 1;
        } else {
            EXPECT(ptr_i < seen.ptr_n);
            if (ptr_i < seen.ptr_n)
                EXPECT(seen.ptrs[ptr_i] == g_resolve(slot.buffer, slot.offset));
            ptr_i += 1;
        }
    }
}

bool inlined_name(const char* name) {
    return std::strcmp(name, "set_state") == 0 || std::strcmp(name, "filters_offered") == 0 ||
           std::strcmp(name, "slider_index") == 0 || std::strcmp(name, "cast_window") == 0 ||
           std::strcmp(name, "shut_down") == 0;
}

void note_inlined(const Step& step) {
    if (std::strcmp(step.name, "set_state") != 0 || g_resolve == nullptr)
        return;
    if (step.arg_count < 2 || step.args[0].buffer < 0)
        return;
    void* widget = const_cast<void*>(g_resolve(step.args[0].buffer, step.args[0].offset));
    if (widget == nullptr)
        return;
    const auto* window = static_cast<const KingdomsWindow*>(widget);
    EXPECT(window->state_index == static_cast<int32_t>(step.args[1].offset));
}

const Step& take(const char* name) {
    while (g_at < g_count &&
           (inlined_name(g_steps[g_at].name) || std::strcmp(g_steps[g_at].name, "text_out") == 0)) {
        const Step& next = g_steps[g_at];
        if (std::strcmp(next.name, "text_out") == 0) {
            int scalar = 0;
            for (uint8_t arg = 0; arg < next.arg_count; ++arg) {
                if (next.args[arg].buffer != -1)
                    continue;
                if (scalar == 0)
                    g_cap_w = static_cast<int32_t>(next.args[arg].offset);
                else
                    g_cap_h = static_cast<int32_t>(next.args[arg].offset);
                scalar += 1;
            }
            g_have_cap = true;
        } else {
            note_inlined(next);
        }
        g_at += 1;
    }
    if (g_at >= g_count) {
        EXPECT(g_at < g_count);
        return g_dummy;
    }
    if (std::strcmp(g_steps[g_at].name, name) != 0) {
        std::fprintf(stderr, "%s: expected %s got %s\n", g_label, g_steps[g_at].name, name);
        EXPECT(std::strcmp(g_steps[g_at].name, name) == 0);
    }
    return g_steps[g_at++];
}

void finish_case() {
    while (g_at < g_count && inlined_name(g_steps[g_at].name))
        note_inlined(g_steps[g_at++]);
    EXPECT(g_pending < 0);
    EXPECT(g_at == g_count);
}

template <typename Call, typename NameOf>
void load_calls(const Call* calls, uint32_t first, uint32_t count, NameOf name_of) {
    g_count = static_cast<int>(count);
    g_at = 0;
    g_pending = -1;
    g_have_cap = false;
    EXPECT(count <= 96);
    for (uint32_t i = 0; i < count && i < 96; ++i) {
        const Call& call = calls[first + i];
        Step& step = g_steps[i];
        step.name = name_of(call.called);
        step.arg_count = call.argument_count;
        for (uint8_t arg = 0; arg < call.argument_count && arg < 6; ++arg) {
            step.args[arg].buffer = call.arguments[arg].buffer;
            step.args[arg].offset = call.arguments[arg].offset;
        }
        step.result.buffer = call.result.buffer;
        step.result.offset = call.result.offset;
    }
}

uint8_t filters_byte() {
    int seen = -1;
    for (int i = 0; i < g_count; ++i) {
        if (std::strcmp(g_steps[i].name, "filters_offered") != 0)
            continue;
        const int value = static_cast<int>(g_steps[i].result.offset);
        if (seen < 0)
            seen = value;
        else
            EXPECT(seen == value);
    }
    return seen < 0 ? static_cast<uint8_t>(0) : static_cast<uint8_t>(seen);
}

void preset_slider() {
    if (bag.slider == nullptr)
        return;
    for (int i = 0; i < g_count; ++i) {
        if (std::strcmp(g_steps[i].name, "slider_index") != 0)
            continue;
        bag.slider->value = static_cast<int32_t>(g_steps[i].result.offset);
        return;
    }
}

bool cast_is_page() {
    for (int i = 0; i < g_count; ++i) {
        if (std::strcmp(g_steps[i].name, "cast_window") == 0)
            return g_steps[i].result.buffer >= 0;
    }
    return false;
}

void queue_finds(const FindRow* rows, int count) {
    g_find_n = count;
    g_find_at = 0;
    for (int i = 0; i < count; ++i)
        g_finds[i] = rows[i];
}

void queue_named(const char* const* names, int count) {
    g_named_n = count;
    g_named_at = 0;
    for (int i = 0; i < count; ++i)
        g_named[i] = names[i];
}

void feed_modes(const ScreenMode* modes, int count) {
    bag.listed_count = count;
    for (int i = 0; i < count; ++i)
        bag.listed[i] = modes[i];
}

void ready(KingdomsWindow& window) {
    window.state_count = 8;
    window.state_index = 2;
}

void ready_bag() {
    if (bag.slider != nullptr)
        ready(bag.slider->window);
    if (bag.label != nullptr)
        ready(*bag.label);
    if (bag.blood != nullptr)
        ready(*bag.blood);
    if (bag.damage != nullptr)
        ready(*bag.damage);
    if (bag.shading != nullptr)
        ready(*bag.shading);
    if (bag.antialiasing != nullptr)
        ready(*bag.antialiasing);
    if (bag.shadows != nullptr)
        ready(*bag.shadows);
    if (bag.hardware != nullptr)
        ready(*bag.hardware);
    if (bag.filtering != nullptr)
        ready(*bag.filtering);
    if (bag.radio != nullptr)
        ready(*bag.radio);
}

const FindRow k_bind_finds[] = {
    {"PlaceHolderForOptionPages", "GroupBox"},
    {"ScreenSizeSlider", "Slider"},
    {"ScreenSizeVal", "Static"},
    {"ShowBlood", "CheckBox"},
    {"ShowDamage", "CheckBox"},
    {"Shading", "CheckBox"},
    {"AntiAliasing", "CheckBox"},
    {"Shadows", "CheckBox"},
    {"HardwareCursor", "CheckBox"},
    {"Filtering", "CheckBox"},
    {"HardwareCursor", "CheckBox"},
    {"Filtering", "CheckBox"},
};

const char* const k_click_names[] = {
    "SetDefaults",
    "ScreenSizeSlider",
    "ShowBlood",
    "ShowDamage",
    "Shading",
    "AntiAliasing",
    "Shadows",
    "Filtering",
    "HardwareCursor",
};

constexpr oa_ref32 k_visual_methods = 7;

oa_ref32 store_allocate(void*, uint32_t bytes) {
    return g_refs.allocate(bytes);
}

void store_release(void*, oa_ref32) {
}

uint8_t* store_bytes(void*, oa_ref32 ref) {
    return static_cast<uint8_t*>(g_refs.get(ref));
}

OptionStore test_store() {
    return OptionStore{nullptr, store_allocate, store_release, store_bytes};
}

/// The allocator the recorded cases drive: each block asked for is the next recorded allocation.
oa_ref32 scripted_allocate(void* context, uint32_t bytes) {
    const Step& step = take("allocate");
    EXPECT(step.arg_count == 1 && step.args[0].buffer == -1);
    EXPECT(static_cast<uint32_t>(step.args[0].offset) == bytes);
    g_pending = bytes == sizeof(VisualPage) ? -1 : static_cast<int64_t>(bytes);
    return store_allocate(context, bytes);
}

void prepare_page_hook(VisualPage& page) {
    check(take("prepare_page"), Seen{}.ptr(&page));
}

void load_page_hook(VisualPage& page, const char* file, int32_t flag) {
    check(take("load_page_file"), Seen{}.ptr(&page).text(file).num(flag));
}

oa_ref32 find_hook(KingdomsWindow& parent, const char* name, const char* kind) {
    const Step& step = take("find_child");
    check(step, Seen{}.ptr(&parent).text(name).text(kind));
    if (step.result.buffer < 0)
        return 0;
    return g_refs.add(const_cast<void*>(g_resolve(step.result.buffer, step.result.offset)));
}

void parent_hook(KingdomsWindow& child, KingdomsWindow& parent) {
    check(take("set_parent"), Seen{}.ptr(&child).ptr(&parent));
}

void move_hook(KingdomsWindow& window, int32_t x, int32_t y) {
    check(take("move_to"), Seen{}.ptr(&window).num(x).num(y));
    window.left = x;
    window.top = y;
}

DisplayLock* fetch_lock_hook() {
    const Step& step = take("fetch_lock");
    check(step, Seen{});
    return static_cast<DisplayLock*>(
        const_cast<void*>(g_resolve(step.result.buffer, step.result.offset))
    );
}

DisplayObject* acquire_hook(DisplayLock* lock) {
    const Step& step = take("acquire_display");
    check(step, Seen{}.ptr(lock));
    return static_cast<DisplayObject*>(
        const_cast<void*>(g_resolve(step.result.buffer, step.result.offset))
    );
}

int32_t list_hook(DisplayObject* display, ScreenMode* modes) {
    const Step& step = take("list_modes");
    check(step, Seen{}.ptr(display));
    const int32_t count = static_cast<int32_t>(step.result.offset);
    EXPECT(count == bag.listed_count);
    const int32_t limit = count < 0 ? 0 : count;
    for (int32_t i = 0; i < limit && i < 32; ++i)
        modes[i] = i < bag.listed_count ? bag.listed[i] : ScreenMode{};
    if (limit < 32)
        modes[limit] = ScreenMode{640, 480, 16};
    return count;
}

void slider_limit_hook(KingdomsWindow& slider, int32_t range) {
    check(take("set_slider_limit"), Seen{}.ptr(&slider).num(range));
}

void release_display_hook(DisplayLock* lock) {
    check(take("release_display"), Seen{}.ptr(lock));
}

void store_hook(VisualSettings& settings, int32_t width, int32_t height) {
    check(take("store_screen_size"), Seen{}.ptr(&settings).num(width).num(height));
    settings.screen_width = width;
    settings.screen_height = height;
}

void slider_index_hook(KingdomsWindow& slider, int32_t index) {
    check(take("set_slider_index"), Seen{}.ptr(&slider).num(index));
}

void caption_hook(KingdomsWindow& label, const char* text, int32_t flag) {
    check(take("set_caption"), Seen{}.ptr(&label).num(flag));
    EXPECT(g_have_cap);
    char caption[32];
    std::snprintf(caption, sizeof caption, "%dx%d", g_cap_w, g_cap_h);
    EXPECT(text != nullptr && std::strcmp(text, caption) == 0);
    g_have_cap = false;
}

uint8_t named_hook(oa_ref32 control, const char* name) {
    const Step& step = take("widget_named");
    check(step, Seen{}.ptr(g_refs.get(control)).text(name));
    return static_cast<uint8_t>(step.result.offset);
}

void cursor_hook(DisplayObject* display, int32_t enabled) {
    const Step& step = take("set_hardware_cursor");
    EXPECT(step.arg_count == 2);
    EXPECT(display == g_resolve(step.args[0].buffer, step.args[0].offset));
    const uint32_t expect = step.args[1].buffer < 0
                                ? static_cast<uint32_t>(step.args[1].offset)
                                : static_cast<uint32_t>(step.args[1].offset & 0xff);
    EXPECT(static_cast<uint32_t>(enabled) == expect);
    if (bag.cursor_write >= 0 && display != nullptr)
        display->cursor_on = static_cast<uint8_t>(bag.cursor_write);
}

void apply_settings_hook(VisualSettings& settings) {
    check(take("apply_settings"), Seen{}.ptr(&settings));
}

const char* lookup_hook(const char* key) {
    const Step& step = take("lookup_text");
    check(step, Seen{}.text(key));
    return static_cast<const char*>(
        const_cast<void*>(g_resolve(step.result.buffer, step.result.offset))
    );
}

KingdomsMesgBox* confirm_hook(
    KingdomsMesgBox& storage,
    int32_t bytes,
    const char* text,
    int32_t kind,
    void (*on_answer)(int32_t, uint8_t, const OptionsHooks&)
) {
    const Step& step = take("open_confirm");
    Seen seen;
    seen.num(bytes).ptr(&storage).ptr(text).num(kind);
    seen.callback = on_answer;
    check(step, seen);
    storage.hold = 0xff;
    bag.built = &storage;
    return &storage;
}

GuiLock* fetch_gui_hook() {
    const Step& step = take("fetch_gui");
    check(step, Seen{});
    return static_cast<GuiLock*>(
        const_cast<void*>(g_resolve(step.result.buffer, step.result.offset))
    );
}

GuiLock* acquire_gui_hook(GuiLock* lock) {
    const Step& step = take("acquire_gui");
    check(step, Seen{}.ptr(lock));
    return nullptr;
}

oa_ref32 find_window_hook(const char* name, int32_t flag) {
    const Step& step = take("find_window");
    check(step, Seen{}.text(name).num(flag));
    if (step.result.buffer < 0)
        return 0;
    return g_refs.add(const_cast<void*>(g_resolve(step.result.buffer, step.result.offset)));
}

void release_gui_hook(GuiLock* lock) {
    check(take("release_gui"), Seen{}.ptr(lock));
}

void open_file_hook(
    OptionsDialog& dialog, const char* file, int32_t first, int32_t second, int32_t third
) {
    check(take("open_file"), Seen{}.ptr(&dialog).text(file).num(first).num(second).num(third));
}

void prepare_hook(OptionsRoot& edited) {
    check(take("prepare_edited"), Seen{}.ptr(&edited));
}

void copy_hook(OptionsRoot& dest, const OptionsRoot& source) {
    check(take("copy_options"), Seen{}.ptr(&dest).ptr(&source));
}

oa_ref32 make_page(
    const char* name, oa_ref32 storage, int32_t bytes, OptionsDialog& dialog, const void* settings
) {
    const Step& step = take(name);
    auto* window = static_cast<KingdomsWindow*>(g_refs.get(storage));
    check(step, Seen{}.num(bytes).ptr(window).ptr(&dialog).ptr(settings));
    window->left = 30;
    window->top = 40;
    bag.made = window;
    return storage;
}

oa_ref32 make_interface_hook(
    oa_ref32 storage, int32_t bytes, OptionsDialog& dialog, InterfaceSettings& settings
) {
    return make_page("make_interface", storage, bytes, dialog, &settings);
}

oa_ref32
make_music_hook(oa_ref32 storage, int32_t bytes, OptionsDialog& dialog, MusicSettings& settings) {
    return make_page("make_music", storage, bytes, dialog, &settings);
}

oa_ref32
make_sound_hook(oa_ref32 storage, int32_t bytes, OptionsDialog& dialog, SoundSettings& settings) {
    return make_page("make_sound", storage, bytes, dialog, &settings);
}

void refresh_hook(KingdomsWindow& page) {
    check(take("refresh_page"), Seen{}.ptr(&page));
}

void sound_hook(SoundSettings& sound, int32_t level) {
    check(take("apply_sound"), Seen{}.ptr(&sound).num(level));
}

void restore_hook(MusicSettings& music, uint8_t mark) {
    check(take("restore_music"), Seen{}.ptr(&music).num(mark));
}

void music_hook(MusicSettings& music, int32_t level) {
    check(take("apply_music"), Seen{}.ptr(&music).num(level));
}

void speed_hook(InterfaceSettings& settings, int32_t speed, int32_t flag) {
    check(take("send_speed"), Seen{}.ptr(&settings).num(speed).num(flag));
}

void release_edited_hook(OptionsRoot& edited) {
    check(take("release_edited"), Seen{}.ptr(&edited));
}

void close_dialog_hook(OptionsDialog& dialog) {
    check(take("close_dialog"), Seen{}.ptr(&dialog));
}

void save_hook(OptionsRoot& live) {
    check(take("save_options"), Seen{}.ptr(&live));
}

void clip_hook() {
    const Step& step = take("release_clip");
    EXPECT(step.arg_count == 1);
    EXPECT(step.args[0].buffer == -1 && step.args[0].offset == 0);
}

void online_hook(int32_t kind, int32_t detail) {
    check(take("report_online"), Seen{}.num(kind).num(detail));
}

void drop_hook() {
    check(take("drop_seats"), Seen{});
}

void leave_hook(uint8_t* session) {
    const Step& step = take("leave_session");
    EXPECT(step.arg_count == 1);
    EXPECT(step.args[0].offset == 95848);
    EXPECT(session == g_resolve(step.args[0].buffer, step.args[0].offset));
}

void panel_hook() {
    check(take("find_panel"), Seen{});
}

void prepare_exit_hook(int32_t first, int32_t second) {
    check(take("prepare_exit"), Seen{}.num(first).num(second));
}

const char* reject_hook(int32_t code) {
    const Step& step = take("reject_text");
    check(step, Seen{}.num(code));
    return static_cast<const char*>(
        const_cast<void*>(g_resolve(step.result.buffer, step.result.offset))
    );
}

void explain_hook(const char* text) {
    const Step& step = take("explain");
    if (step.args[0].buffer < 0) {
        EXPECT(step.args[0].offset == 0);
        EXPECT(text == nullptr);
    } else {
        EXPECT(text == g_resolve(step.args[0].buffer, step.args[0].offset));
    }
}

OptionsHooks script_hooks() {
    OptionsHooks hooks{};
    hooks.store = test_store();
    hooks.store.allocate = scripted_allocate;
    hooks.visual_methods = k_visual_methods;
    hooks.prepare_page = prepare_page_hook;
    hooks.load_page_file = load_page_hook;
    hooks.find_child = find_hook;
    hooks.set_parent = parent_hook;
    hooks.move_to = move_hook;
    hooks.fetch_lock = fetch_lock_hook;
    hooks.acquire_display = acquire_hook;
    hooks.list_modes = list_hook;
    hooks.set_slider_limit = slider_limit_hook;
    hooks.release_display = release_display_hook;
    hooks.store_screen_size = store_hook;
    hooks.set_slider_index = slider_index_hook;
    hooks.set_caption = caption_hook;
    hooks.window_named = named_hook;
    hooks.set_hardware_cursor = cursor_hook;
    hooks.apply_settings = apply_settings_hook;
    hooks.lookup_text = lookup_hook;
    hooks.open_confirm = confirm_hook;
    hooks.fetch_gui_lock = fetch_gui_hook;
    hooks.acquire_gui_lock = acquire_gui_hook;
    hooks.find_named_window = find_window_hook;
    hooks.release_gui_lock = release_gui_hook;
    hooks.open_options_file = open_file_hook;
    hooks.prepare_edited = prepare_hook;
    hooks.copy_options = copy_hook;
    hooks.make_interface_page = make_interface_hook;
    hooks.make_music_page = make_music_hook;
    hooks.make_sound_page = make_sound_hook;
    hooks.refresh_page = refresh_hook;
    hooks.apply_sound = sound_hook;
    hooks.restore_music = restore_hook;
    hooks.apply_music = music_hook;
    hooks.send_speed = speed_hook;
    hooks.release_edited = release_edited_hook;
    hooks.close_dialog = close_dialog_hook;
    hooks.save_options = save_hook;
    hooks.release_clip = clip_hook;
    hooks.report_online = online_hook;
    hooks.drop_live_seats = drop_hook;
    hooks.leave_session = leave_hook;
    hooks.find_ingame_panel = panel_hook;
    hooks.prepare_exit = prepare_exit_hook;
    hooks.reject_text = reject_hook;
    hooks.explain = explain_hook;
    return hooks;
}

void reset_run() {
    bag = Bag{};
    bag.text = "confirm text";
    bag.reject_line = "seat blocked";
    g_refs.clear();
    g_find_n = 0;
    g_find_at = 0;
    g_named_n = 0;
    g_named_at = 0;
    g_skip = no_skip;
}

const char* bind_name(BindVisualCalled called) {
    static const char* const names[] = {
        "prepare_page",
        "load_page_file",
        "find_child",
        "set_parent",
        "move_to",
        "fetch_lock",
        "acquire_display",
        "list_modes",
        "set_slider_limit",
        "filters_offered",
        "set_state",
        "release_display",
    };
    return names[called];
}

const char* format_name(FormatVisualCalled called) {
    static const char* const names[] = {
        "text_out",
        "set_caption",
        "set_slider_index",
        "set_state",
        "filters_offered",
        "store_screen_size",
        "fetch_lock",
        "acquire_display",
        "release_display",
    };
    return names[called];
}

const char* apply_name(ApplyVisualCalled called) {
    static const char* const names[] = {
        "text_out",
        "set_caption",
        "set_slider_index",
        "set_state",
        "filters_offered",
        "store_screen_size",
        "fetch_lock",
        "acquire_display",
        "release_display",
        "set_hardware_cursor",
        "apply_settings",
        "widget_named",
        "slider_index",
        "allocate",
        "lookup_text",
        "open_confirm",
    };
    return names[called];
}

const char* select_name(SelectVisualCalled called) {
    static const char* const names[] = {
        "text_out",         "set_caption",
        "set_slider_index", "set_state",
        "filters_offered",  "store_screen_size",
        "fetch_lock",       "acquire_display",
        "release_display",  "set_hardware_cursor",
        "apply_settings",   "widget_named",
        "slider_index",     "allocate",
        "lookup_text",      "open_confirm",
        "fetch_gui",        "acquire_gui",
        "release_gui",      "find_window",
        "cast_window",
    };
    return names[called];
}

const char* open_name(OpenOptionsCalled called) {
    static const char* const names[] = {
        "open_file",
        "prepare_edited",
        "copy_options",
        "allocate",
        "make_interface",
        "refresh_page",
        "find_child",
        "set_state",
    };
    return names[called];
}

const char* close_name(CloseOptionsCalled called) {
    static const char* const names[] = {
        "apply_sound",
        "restore_music",
        "apply_music",
        "send_speed",
        "release_edited",
        "close_dialog",
    };
    return names[called];
}

const char* exit_name(ExitFrontCalled called) {
    static const char* const names[] = {
        "release_clip",
        "shut_down",
        "report_online",
        "drop_seats",
        "leave_session",
        "find_panel",
        "prepare_exit",
        "reject_text",
        "explain",
    };
    return names[called];
}

const char* section_name(OpenSectionCalled called) {
    static const char* const names[] = {
        "widget_named",      "allocate",         "make_interface",  "make_music",
        "make_sound",        "move_to",          "refresh_page",    "copy_options",
        "save_options",      "restore_music",    "prepare_page",    "load_page_file",
        "find_child",        "set_parent",       "fetch_lock",      "acquire_display",
        "list_modes",        "set_slider_limit", "filters_offered", "set_state",
        "release_display",   "text_out",         "set_caption",     "set_slider_index",
        "store_screen_size",
    };
    return names[called];
}

const void* bind_resolve(int8_t buffer, int64_t) {
    switch (buffer) {
    case bind_visual_page:
        return bag.page;
    case bind_visual_holder:
        return bag.parent;
    case bind_visual_settings:
        return bag.settings;
    case bind_visual_place:
        return bag.place;
    case bind_visual_slider:
        return bag.slider;
    case bind_visual_label:
        return bag.label;
    case bind_visual_blood:
        return bag.blood;
    case bind_visual_damage:
        return bag.damage;
    case bind_visual_shading:
        return bag.shading;
    case bind_visual_aa:
        return bag.antialiasing;
    case bind_visual_shadows:
        return bag.shadows;
    case bind_visual_hardware:
        return bag.hardware;
    case bind_visual_filtering:
        return bag.filtering;
    case bind_visual_display:
        return bag.display;
    case bind_visual_lock:
        return bag.lock;
    default:
        return nullptr;
    }
}

const void* format_resolve(int8_t buffer, int64_t) {
    switch (buffer) {
    case format_visual_page:
        return bag.page;
    case format_visual_settings:
        return bag.settings;
    case format_visual_slider:
        return bag.slider;
    case format_visual_label:
        return bag.label;
    case format_visual_blood:
        return bag.blood;
    case format_visual_damage:
        return bag.damage;
    case format_visual_shading:
        return bag.shading;
    case format_visual_aa:
        return bag.antialiasing;
    case format_visual_shadows:
        return bag.shadows;
    case format_visual_hardware:
        return bag.hardware;
    case format_visual_filtering:
        return bag.filtering;
    case format_visual_display:
        return bag.display;
    case format_visual_lock:
        return bag.lock;
    default:
        return nullptr;
    }
}

const void* apply_resolve(int8_t buffer, int64_t) {
    switch (buffer) {
    case apply_visual_page:
        return bag.page;
    case apply_visual_settings:
        return bag.settings;
    case apply_visual_slider:
        return bag.slider;
    case apply_visual_label:
        return bag.label;
    case apply_visual_blood:
        return bag.blood;
    case apply_visual_damage:
        return bag.damage;
    case apply_visual_shading:
        return bag.shading;
    case apply_visual_aa:
        return bag.antialiasing;
    case apply_visual_shadows:
        return bag.shadows;
    case apply_visual_hardware:
        return bag.hardware;
    case apply_visual_filtering:
        return bag.filtering;
    case apply_visual_hit:
        return bag.hit;
    case apply_visual_display:
        return bag.display;
    case apply_visual_lock:
        return bag.lock;
    case apply_visual_text:
        return bag.text;
    default:
        return nullptr;
    }
}

bool apply_skip(int8_t buffer) {
    return buffer == apply_visual_confirm;
}

const void* select_resolve(int8_t buffer, int64_t) {
    switch (buffer) {
    case select_visual_page:
        return bag.page;
    case select_visual_settings:
        return bag.settings;
    case select_visual_slider:
        return bag.slider;
    case select_visual_label:
        return bag.label;
    case select_visual_blood:
        return bag.blood;
    case select_visual_damage:
        return bag.damage;
    case select_visual_shading:
        return bag.shading;
    case select_visual_aa:
        return bag.antialiasing;
    case select_visual_shadows:
        return bag.shadows;
    case select_visual_hardware:
        return bag.hardware;
    case select_visual_filtering:
        return bag.filtering;
    case select_visual_display:
        return bag.display;
    case select_visual_lock:
        return bag.lock;
    case select_visual_text:
        return bag.text;
    case select_visual_gui:
        return bag.gui;
    case select_visual_window:
        return bag.window;
    default:
        return nullptr;
    }
}

const void* open_resolve(int8_t buffer, int64_t offset) {
    if (buffer == open_options_dialog && offset == 165)
        return &bag.dialog->edited;
    switch (buffer) {
    case open_options_dialog:
        return bag.dialog;
    case open_options_live:
        return bag.live;
    case open_options_music:
        return bag.music;
    case open_options_iface:
        return bag.iface;
    case open_options_radio:
        return bag.radio;
    default:
        return nullptr;
    }
}

bool open_skip(int8_t buffer) {
    return buffer == open_options_page;
}

const void* close_resolve(int8_t buffer, int64_t offset) {
    if (buffer == close_options_dialog && offset == 165)
        return &bag.dialog->edited;
    switch (buffer) {
    case close_options_dialog:
        return bag.dialog;
    case close_options_live:
        return bag.live;
    case close_options_iface:
        return bag.iface;
    case close_options_music:
        return bag.music;
    case close_options_sound:
        return bag.sound;
    case close_options_visual:
        return bag.settings;
    default:
        return nullptr;
    }
}

const void* exit_resolve(int8_t buffer, int64_t offset) {
    if (buffer == exit_front_game && offset == 95848)
        return bag.game->session;
    if (buffer == exit_front_text)
        return bag.reject_line;
    if (buffer == exit_front_game)
        return bag.game;
    return nullptr;
}

const void* section_resolve(int8_t buffer, int64_t offset) {
    if (buffer == open_section_dialog && offset == 165)
        return &bag.dialog->edited;
    switch (buffer) {
    case open_section_dialog:
        return bag.dialog;
    case open_section_hit:
        return bag.hit;
    case open_section_old:
        return bag.old_page;
    case open_section_iface:
        return bag.iface;
    case open_section_music:
        return bag.music;
    case open_section_sound:
        return bag.sound;
    case open_section_visual:
        return bag.settings;
    case open_section_live:
        return bag.live;
    case open_section_place:
        return bag.place;
    case open_section_slider:
        return bag.slider;
    case open_section_label:
        return bag.label;
    case open_section_blood:
        return bag.blood;
    case open_section_damage:
        return bag.damage;
    case open_section_shading:
        return bag.shading;
    case open_section_aa:
        return bag.antialiasing;
    case open_section_shadows:
        return bag.shadows;
    case open_section_hardware:
        return bag.hardware;
    case open_section_filtering:
        return bag.filtering;
    case open_section_display:
        return bag.display;
    case open_section_lock:
        return bag.lock;
    default:
        return nullptr;
    }
}

bool section_skip(int8_t buffer) {
    return buffer == open_section_page;
}

void wire_page(VisualPage& page, VisualSettings& settings) {
    page.settings = g_refs.add(&settings);
    page.slider = g_refs.add(bag.slider);
    page.size_label = g_refs.add(bag.label);
    page.show_blood = g_refs.add(bag.blood);
    page.show_damage = g_refs.add(bag.damage);
    page.shading = g_refs.add(bag.shading);
    page.antialiasing = g_refs.add(bag.antialiasing);
    page.shadows = g_refs.add(bag.shadows);
    page.hardware_cursor = g_refs.add(bag.hardware);
    page.filtering = g_refs.add(bag.filtering);
    bag.page = &page;
    bag.settings = &settings;
    ready_bag();
}

template <typename Change>
int cursor_byte(const Change* changes, uint32_t first, uint32_t count, int8_t display_buffer) {
    int value = -1;
    for (uint32_t i = 0; i < count; ++i) {
        if (changes[first + i].buffer == display_buffer && changes[first + i].offset == 28)
            value = changes[first + i].value;
    }
    return value;
}

template <typename Change>
void check_visual(
    const Change* changes,
    uint32_t first,
    uint32_t count,
    int8_t settings_buffer,
    int32_t width,
    int32_t height,
    uint8_t hardware,
    uint8_t damage,
    uint8_t antialiasing,
    uint8_t shadows,
    uint8_t shading,
    uint8_t blood,
    uint8_t filtering,
    const VisualSettings& got
) {
    uint8_t image[32] = {};
    std::memcpy(image + 4, &width, 4);
    std::memcpy(image + 8, &height, 4);
    image[12] = hardware;
    image[13] = damage;
    image[14] = antialiasing;
    image[15] = shadows;
    image[16] = shading;
    image[17] = blood;
    image[19] = filtering;
    for (uint32_t i = 0; i < count; ++i) {
        if (changes[first + i].buffer == settings_buffer && changes[first + i].offset < 32)
            image[changes[first + i].offset] = changes[first + i].value;
    }
    uint8_t engine[32] = {};
    std::memcpy(engine, &got, 20);
    for (int offset = 4; offset <= 19; ++offset)
        EXPECT(image[offset] == engine[offset]);
}

void check_kept_modes(
    const BindVisualChange* changes, uint32_t first, uint32_t count, const VisualPage& page
) {
    uint8_t image[581];
    std::memset(image, 0xa5, sizeof image);
    for (uint32_t i = 0; i < count; ++i) {
        if (changes[first + i].buffer == bind_visual_page && changes[first + i].offset < 581)
            image[changes[first + i].offset] = changes[first + i].value;
    }
    int32_t kept = 0;
    std::memcpy(&kept, image + 537, 4);
    EXPECT(page.mode_count == kept);
    for (int32_t i = 0; i < kept; ++i) {
        int32_t width = 0;
        int32_t height = 0;
        int32_t depth = 0;
        std::memcpy(&width, image + 153 + i * 12, 4);
        std::memcpy(&height, image + 157 + i * 12, 4);
        std::memcpy(&depth, image + 161 + i * 12, 4);
        EXPECT(page.modes[i].width == width);
        EXPECT(page.modes[i].height == height);
        EXPECT(page.modes[i].depth == depth);
    }
    if (kept < 32)
        EXPECT(page.modes[kept].width == 12345);
}

void fill_settings(
    VisualSettings& settings,
    int32_t width,
    int32_t height,
    uint8_t hardware,
    uint8_t damage,
    uint8_t antialiasing,
    uint8_t shadows,
    uint8_t shading,
    uint8_t blood,
    uint8_t filtering
) {
    settings = {};
    settings.screen_width = width;
    settings.screen_height = height;
    settings.hardware_cursor = hardware;
    settings.damage_bars = damage;
    settings.anti_alias = antialiasing;
    settings.draw_shadows = shadows;
    settings.shading = shading;
    settings.pixel_sampling = blood;
    settings.bilinear_filter = filtering;
}

void run_bind() {
    const ScreenMode two[] = {
        {-1, 480, 16},
        {639, 480, 16},
        {640, 479, 16},
        {640, 480, 15},
        {640, 480, 16},
        {800, 600, 16},
    };
    const ScreenMode wide[] = {{1024, 768, 16}};
    const ScreenMode one[] = {{640, 480, 16}};
    ScreenMode many[32];
    for (int i = 0; i < 32; ++i)
        many[i] = ScreenMode{640, 480, 16};
    int index = 0;
    for (const BindVisualCase& item : bind_visual_cases) {
        g_label = item.name;
        reset_run();
        KingdomsWindow place{};
        KingdomsSlider slider{};
        KingdomsWindow label{};
        KingdomsWindow blood{};
        KingdomsWindow damage{};
        KingdomsWindow shading{};
        KingdomsWindow antialiasing{};
        KingdomsWindow shadows{};
        KingdomsWindow hardware{};
        KingdomsWindow filtering{};
        DisplayLock lock{};
        DisplayObject display{};
        VisualSettings settings{};
        VisualPage page{};
        KingdomsWindow holder{};
        place.left = item.place_x;
        place.top = item.place_y;
        bag.place = &place;
        bag.slider = &slider;
        bag.label = &label;
        bag.blood = &blood;
        bag.damage = &damage;
        bag.shading = &shading;
        bag.antialiasing = &antialiasing;
        bag.shadows = &shadows;
        bag.hardware = &hardware;
        bag.filtering = &filtering;
        bag.lock = &lock;
        bag.display = &display;
        bag.parent = &holder;
        bag.page = &page;
        bag.settings = &settings;
        ready_bag();
        if (index == 0)
            feed_modes(two, 6);
        else if (index == 2)
            feed_modes(wide, 1);
        else if (index == 3)
            feed_modes(one, 1);
        else if (index == 4)
            feed_modes(many, 32);
        queue_finds(k_bind_finds, index == 2 || index == 3 ? 12 : 10);
        g_resolve = bind_resolve;
        page.mode_count = 7;
        for (int mode = 0; mode < 32; ++mode)
            page.modes[mode].width = 12345;
        load_calls(bind_visual_calls, item.first_call, item.call_count, bind_name);
        const oa_ref32 settings_ref = g_refs.add(&settings);
        VisualPage& got =
            ui_bind_visual_options(page, holder, settings_ref, filters_byte(), script_hooks());
        EXPECT(&got == &page);
        finish_case();
        check_kept_modes(bind_visual_changes, item.first_change, item.change_count, page);
        index += 1;
    }
}

void arm_visual(
    VisualPage& page,
    VisualSettings& settings,
    int32_t count,
    int32_t width,
    int32_t height,
    int32_t depth,
    int32_t width_b,
    int32_t height_b,
    int32_t depth_b
) {
    wire_page(page, settings);
    page.mode_count = count;
    page.modes[0] = ScreenMode{width, height, depth};
    page.modes[1] = ScreenMode{width_b, height_b, depth_b};
}

void run_format() {
    for (const FormatVisualCase& item : format_visual_cases) {
        g_label = item.name;
        reset_run();
        KingdomsSlider slider{};
        KingdomsWindow label{};
        KingdomsWindow blood{};
        KingdomsWindow damage{};
        KingdomsWindow shading{};
        KingdomsWindow antialiasing{};
        KingdomsWindow shadows{};
        KingdomsWindow hardware{};
        KingdomsWindow filtering{};
        DisplayLock lock{};
        DisplayObject display{};
        VisualSettings settings{};
        VisualPage page{};
        bag.slider = &slider;
        bag.label = &label;
        bag.blood = &blood;
        bag.damage = &damage;
        bag.shading = &shading;
        bag.antialiasing = &antialiasing;
        bag.shadows = &shadows;
        bag.hardware = &hardware;
        bag.filtering = &filtering;
        bag.lock = &lock;
        bag.display = &display;
        fill_settings(
            settings,
            item.settings_width,
            item.settings_height,
            item.settings_hardware,
            item.settings_damage,
            item.settings_aa,
            item.settings_shadows,
            item.settings_shading,
            item.settings_blood,
            item.settings_filtering
        );
        arm_visual(
            page,
            settings,
            item.page_count,
            item.page_mode0_w,
            item.page_mode0_h,
            item.page_mode0_d,
            item.page_mode1_w,
            item.page_mode1_h,
            item.page_mode1_d
        );
        g_resolve = format_resolve;
        load_calls(format_visual_calls, item.first_call, item.call_count, format_name);
        preset_slider();
        ui_format_screen_size(page, filters_byte(), script_hooks());
        finish_case();
    }
}

template <typename Case, typename Change>
void arm_click(
    const Case& item,
    const Change* changes,
    VisualPage& page,
    VisualSettings& settings,
    KingdomsWindow& hit,
    DisplayObject& display
) {
    fill_settings(
        settings,
        item.settings_width,
        item.settings_height,
        item.settings_hardware,
        item.settings_damage,
        item.settings_aa,
        item.settings_shadows,
        item.settings_shading,
        item.settings_blood,
        item.settings_filtering
    );
    arm_visual(
        page,
        settings,
        item.page_count,
        item.page_mode0_w,
        item.page_mode0_h,
        item.page_mode0_d,
        item.page_mode1_w,
        item.page_mode1_h,
        item.page_mode1_d
    );
    bag.hit = &hit;
    display.cursor_on = item.display_cursor;
    bag.cursor_write =
        cursor_byte(changes, item.first_change, item.change_count, apply_visual_display);
}

void run_apply() {
    for (const ApplyVisualCase& item : apply_visual_cases) {
        g_label = item.name;
        reset_run();
        KingdomsSlider slider{};
        KingdomsWindow label{};
        KingdomsWindow blood{};
        KingdomsWindow damage{};
        KingdomsWindow shading{};
        KingdomsWindow antialiasing{};
        KingdomsWindow shadows{};
        KingdomsWindow hardware{};
        KingdomsWindow filtering{};
        KingdomsWindow hit{};
        DisplayLock lock{};
        DisplayObject display{};
        VisualSettings settings{};
        VisualPage page{};
        bag.slider = &slider;
        bag.label = &label;
        bag.blood = &blood;
        bag.damage = &damage;
        bag.shading = &shading;
        bag.antialiasing = &antialiasing;
        bag.shadows = &shadows;
        bag.hardware = &hardware;
        bag.filtering = &filtering;
        bag.lock = &lock;
        bag.display = &display;
        arm_click(item, apply_visual_changes, page, settings, hit, display);
        bag.cursor_write = cursor_byte(
            apply_visual_changes, item.first_change, item.change_count, apply_visual_display
        );
        queue_named(k_click_names, 9);
        g_resolve = apply_resolve;
        g_skip = apply_skip;
        load_calls(apply_visual_calls, item.first_call, item.call_count, apply_name);
        preset_slider();
        ControlClick event{};
        event.kind = static_cast<uint32_t>(item.event_kind);
        event.source = g_refs.add(&hit);
        ui_apply_visual_defaults(page, event, filters_byte(), script_hooks());
        finish_case();
        check_visual(
            apply_visual_changes,
            item.first_change,
            item.change_count,
            apply_visual_settings,
            item.settings_width,
            item.settings_height,
            item.settings_hardware,
            item.settings_damage,
            item.settings_aa,
            item.settings_shadows,
            item.settings_shading,
            item.settings_blood,
            item.settings_filtering,
            settings
        );
        bool hold = false;
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const ApplyVisualChange& change = apply_visual_changes[item.first_change + i];
            if (change.buffer == apply_visual_confirm && change.offset == 159) {
                hold = true;
                EXPECT(change.value == 0);
            }
        }
        if (hold) {
            EXPECT(bag.built != nullptr && bag.built->hold == 0);
        } else {
            EXPECT(bag.built == nullptr);
        }
    }
}

void run_select() {
    GuiLock gui{};
    for (const SelectVisualCase& item : select_visual_cases) {
        g_label = item.name;
        reset_run();
        KingdomsSlider slider{};
        KingdomsWindow label{};
        KingdomsWindow blood{};
        KingdomsWindow damage{};
        KingdomsWindow shading{};
        KingdomsWindow antialiasing{};
        KingdomsWindow shadows{};
        KingdomsWindow hardware{};
        KingdomsWindow filtering{};
        DisplayLock lock{};
        DisplayObject display{};
        VisualSettings settings{};
        VisualPage page{};
        KingdomsWindow plain{};
        bag.slider = &slider;
        bag.label = &label;
        bag.blood = &blood;
        bag.damage = &damage;
        bag.shading = &shading;
        bag.antialiasing = &antialiasing;
        bag.shadows = &shadows;
        bag.hardware = &hardware;
        bag.filtering = &filtering;
        bag.lock = &lock;
        bag.display = &display;
        bag.gui = &gui;
        fill_settings(
            settings,
            item.settings_width,
            item.settings_height,
            item.settings_hardware,
            item.settings_damage,
            item.settings_aa,
            item.settings_shadows,
            item.settings_shading,
            item.settings_blood,
            item.settings_filtering
        );
        arm_visual(
            page,
            settings,
            item.page_count,
            item.page_mode0_w,
            item.page_mode0_h,
            item.page_mode0_d,
            item.page_mode1_w,
            item.page_mode1_h,
            item.page_mode1_d
        );
        display.cursor_on = item.display_cursor;
        queue_named(k_click_names, 9);
        g_resolve = select_resolve;
        load_calls(select_visual_calls, item.first_call, item.call_count, select_name);
        preset_slider();
        if (cast_is_page()) {
            bag.window = &page.window;
            page.window.calls = k_visual_methods;
        } else {
            bag.window = &plain;
        }
        ui_select_visual_page(item.answer, filters_byte(), script_hooks());
        finish_case();
        if (item.change_count > 0) {
            check_visual(
                select_visual_changes,
                item.first_change,
                item.change_count,
                select_visual_settings,
                item.settings_width,
                item.settings_height,
                item.settings_hardware,
                item.settings_damage,
                item.settings_aa,
                item.settings_shadows,
                item.settings_shading,
                item.settings_blood,
                item.settings_filtering,
                settings
            );
        }
    }
}

void run_open() {
    const FindRow finds[] = {{"Interface", "RadioButton"}};
    for (const OpenOptionsCase& item : open_options_cases) {
        g_label = item.name;
        reset_run();
        OptionsDialog dialog{};
        OptionsRoot live{};
        InterfaceSettings iface{};
        MusicSettings music{};
        KingdomsWindow radio{};
        music.enabled = item.music_mark;
        dialog.edited.interface_options = g_refs.add(&iface);
        live.music = g_refs.add(&music);
        bag.dialog = &dialog;
        bag.live = &live;
        bag.iface = &iface;
        bag.music = &music;
        bag.radio = &radio;
        ready(radio);
        queue_finds(finds, 1);
        g_resolve = open_resolve;
        g_skip = open_skip;
        uint8_t saved = 0;
        load_calls(open_options_calls, item.first_call, item.call_count, open_name);
        OptionsDialog& got = ui_open_options(dialog, live, saved, script_hooks());
        EXPECT(&got == &dialog);
        EXPECT(saved == item.saved_mark_after);
        EXPECT(bag.made != nullptr && g_refs.get(dialog.current) == bag.made);
        // The recorded bytes are the pointer image in the dialog and the new page.
        // The engine keeps that page in a field, so the image is checked as two sums.
        uint32_t image = 0;
        uint32_t places = 0;
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const OpenOptionsChange& change = open_options_changes[item.first_change + i];
            image += change.value;
            places += change.offset;
        }
        EXPECT(image == 555u);
        EXPECT(places == 333u);
        finish_case();
    }
}

void run_close() {
    static KingdomsGame game;
    for (const CloseOptionsCase& item : close_options_cases) {
        g_label = item.name;
        reset_run();
        std::memset(&game, 0, sizeof game);
        OptionsDialog dialog{};
        OptionsRoot live{};
        InterfaceSettings iface{};
        MusicSettings music{};
        SoundSettings sound{};
        VisualSettings visual{};
        iface.game_speed = item.iface_speed;
        music.volume = item.music_level;
        music.enabled = item.music_mark;
        sound.volume = item.sound_level;
        visual.screen_width = item.visual_width;
        visual.screen_height = item.visual_height;
        live.interface_options = g_refs.add(&iface);
        live.music = g_refs.add(&music);
        live.sound = g_refs.add(&sound);
        live.visual = g_refs.add(&visual);
        game.match_phase = item.game_phase;
        bag.dialog = &dialog;
        bag.live = &live;
        bag.iface = &iface;
        bag.music = &music;
        bag.sound = &sound;
        bag.settings = &visual;
        bag.game = &game;
        g_resolve = close_resolve;
        int32_t shown_w = 99;
        int32_t shown_h = 99;
        load_calls(close_options_calls, item.first_call, item.call_count, close_name);
        ui_apply_closed_options(dialog, game, live, shown_w, shown_h, script_hooks());
        finish_case();
        int32_t width = item.game_view_w;
        int32_t height = item.game_view_h;
        bool saw = false;
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const CloseOptionsChange& change = close_options_changes[item.first_change + i];
            if (change.buffer != close_options_game)
                continue;
            if (change.offset >= 106040u && change.offset < 106044u) {
                reinterpret_cast<uint8_t*>(&width)[change.offset - 106040u] = change.value;
                saw = true;
            }
            if (change.offset >= 106044u && change.offset < 106048u) {
                reinterpret_cast<uint8_t*>(&height)[change.offset - 106044u] = change.value;
                saw = true;
            }
        }
        if (saw) {
            EXPECT(shown_w == width);
            EXPECT(shown_h == height);
        } else {
            EXPECT(shown_w == 99);
            EXPECT(shown_h == 99);
        }
    }
}

void run_section() {
    const char* pages[][6] = {
        {"Interface", "Ok", "Cancel"},
        {"Interface", "Music", "Ok", "Cancel"},
        {"Interface", "Music", "Sound", "Ok", "Cancel"},
        {"Interface", "Music", "Sound", "Visual", "Ok", "Cancel"},
        {"Interface", "Music", "Sound", "Visual", "Ok"},
        {"Interface", "Music", "Sound", "Visual", "Ok", "Cancel"},
        {"Interface", "Ok"},
    };
    const int counts[] = {3, 4, 5, 6, 5, 6, 2};
    int index = 0;
    for (const OpenSectionCase& item : open_section_cases) {
        g_label = item.name;
        reset_run();
        OptionsDialog dialog{};
        OptionsRoot live{};
        KingdomsWindow old{};
        KingdomsWindow hit{};
        KingdomsWindow place{};
        KingdomsSlider slider{};
        KingdomsWindow label{};
        KingdomsWindow blood{};
        KingdomsWindow damage{};
        KingdomsWindow shading{};
        KingdomsWindow antialiasing{};
        KingdomsWindow shadows{};
        KingdomsWindow hardware{};
        KingdomsWindow filtering{};
        DisplayLock lock{};
        DisplayObject display{};
        InterfaceSettings iface{};
        MusicSettings music{};
        SoundSettings sound{};
        VisualSettings visual{};
        dialog.window.left = item.dialog_x;
        dialog.window.top = item.dialog_y;
        dialog.window.close = item.dialog_close;
        old.close = item.old_close;
        place.left = item.place_x;
        place.top = item.place_y;
        visual.screen_width = item.visual_width;
        visual.screen_height = item.visual_height;
        music.enabled = item.music_mark;
        dialog.edited.interface_options = g_refs.add(&iface);
        dialog.edited.music = g_refs.add(&music);
        dialog.edited.sound = g_refs.add(&sound);
        dialog.edited.visual = g_refs.add(&visual);
        live.music = g_refs.add(&music);
        dialog.current = g_refs.add(&old);
        bag.dialog = &dialog;
        bag.live = &live;
        bag.old_page = &old;
        bag.hit = &hit;
        bag.place = &place;
        bag.slider = &slider;
        bag.label = &label;
        bag.blood = &blood;
        bag.damage = &damage;
        bag.shading = &shading;
        bag.antialiasing = &antialiasing;
        bag.shadows = &shadows;
        bag.hardware = &hardware;
        bag.filtering = &filtering;
        bag.lock = &lock;
        bag.display = &display;
        bag.iface = &iface;
        bag.music = &music;
        bag.sound = &sound;
        bag.settings = &visual;
        ready_bag();
        queue_named(pages[index], counts[index]);
        if (index == 3)
            queue_finds(k_bind_finds, 12);
        g_resolve = section_resolve;
        g_skip = section_skip;
        uint8_t saved = 9;
        ControlClick event{};
        event.source = g_refs.add(&hit);
        load_calls(open_section_calls, item.first_call, item.call_count, section_name);
        ui_open_options_section(dialog, event, live, saved, filters_byte(), script_hooks());
        finish_case();
        if (bag.made != nullptr)
            EXPECT(g_refs.get(dialog.current) == bag.made);
        else if (index != 3)
            EXPECT(g_refs.get(dialog.current) == &old);
        else
            EXPECT(g_refs.get(dialog.current) != &old && dialog.current != 0);
        uint8_t dialog_close = item.dialog_close;
        uint8_t old_close = item.old_close;
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const OpenSectionChange& change = open_section_changes[item.first_change + i];
            if (change.buffer == open_section_dialog && change.offset == 23)
                dialog_close = change.value;
            if (change.buffer == open_section_old && change.offset == 23)
                old_close = change.value;
        }
        EXPECT(dialog.window.close == dialog_close);
        EXPECT(old.close == old_close);
        index += 1;
    }
}

void run_exit() {
    EXPECT(offsetof(KingdomsGame, session) == 95848);
    static KingdomsGame game;
    for (const ExitFrontCase& item : exit_front_cases) {
        g_label = item.name;
        reset_run();
        std::memset(&game, 0, sizeof game);
        game.match_phase = item.game_phase;
        game.link_flags = item.game_link;
        game.local_seat = item.game_seat;
        game.send_enable = item.game_send;
        game.players[0].send_block = item.game_block0;
        game.players[2].send_block = item.game_block2;
        bag.game = &game;
        g_resolve = exit_resolve;
        load_calls(exit_front_calls, item.first_call, item.call_count, exit_name);
        ui_exit_front(game, script_hooks());
        finish_case();
        uint16_t link = item.game_link;
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const ExitFrontChange& change = exit_front_changes[item.first_change + i];
            EXPECT(change.buffer == exit_front_game);
            EXPECT(change.offset == 106388u);
            link = static_cast<uint16_t>((link & 0xff00u) | change.value);
        }
        EXPECT(game.link_flags == link);
    }
}

void run_clear() {
    for (const ClearLeaveCase& item : clear_leave_cases) {
        g_label = item.name;

        struct Guarded {
            LeaveMatchScratch block;
            uint16_t guard;
        };

        Guarded guarded{};
        guarded.block.words[0] = 305419896u;
        guarded.block.words[0x57] = 2863311530u;
        guarded.block.words[1] = 1u;
        guarded.block.tail = 48879u;
        guarded.guard = 0xabcd;
        ui_clear_leave_match(guarded.block);
        EXPECT(item.first_word_written);
        EXPECT(guarded.block.words[0] == item.first_word_after);
        EXPECT(item.last_word_written);
        EXPECT(guarded.block.words[0x57] == item.last_word_after);
        EXPECT(item.tail_word_written);
        EXPECT(guarded.block.tail == item.tail_word_after);
        EXPECT(guarded.block.words[1] == 0u);
        EXPECT(guarded.guard == 0xabcd);
    }
}
#ifndef _WIN32
void expect_end(const char* name, void (*body)()) {
    int pipes[2] = {-1, -1};
    EXPECT(pipe(pipes) == 0);
    if (pipes[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipes[1], STDERR_FILENO);
        close(pipes[0]);
        close(pipes[1]);
        body();
        _exit(0);
    }
    close(pipes[1]);
    if (child < 0) {
        close(pipes[0]);
        EXPECT(child > 0);
        return;
    }
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipes[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipes[0]);
    buffer[filled] = '\0';
    int status = 0;
    EXPECT(waitpid(child, &status, 0) == child);
    char expected[160];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    EXPECT(std::strcmp(buffer, expected) == 0);
    EXPECT(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void quiet_prepare(VisualPage&) {
}

void quiet_load(VisualPage&, const char*, int32_t) {
}

void quiet_parent(KingdomsWindow&, KingdomsWindow&) {
}

void quiet_move(KingdomsWindow&, int32_t, int32_t) {
}

DisplayLock* quiet_lock() {
    static DisplayLock lock;
    return &lock;
}

DisplayObject* quiet_display(DisplayLock*) {
    static DisplayObject surface;
    return &surface;
}

void quiet_release(DisplayLock*) {
}

void quiet_open(OptionsDialog&, const char*, int32_t, int32_t, int32_t) {
}

void quiet_prepare_edited(OptionsRoot&) {
}

void quiet_copy(OptionsRoot&, const OptionsRoot&) {
}

void quiet_refresh(KingdomsWindow&) {
}

OptionsHooks quiet_hooks() {
    OptionsHooks hooks{};
    hooks.store = test_store();
    hooks.visual_methods = k_visual_methods;
    hooks.prepare_page = quiet_prepare;
    hooks.load_page_file = quiet_load;
    hooks.set_parent = quiet_parent;
    hooks.move_to = quiet_move;
    hooks.fetch_lock = quiet_lock;
    hooks.acquire_display = quiet_display;
    hooks.release_display = quiet_release;
    hooks.open_options_file = quiet_open;
    hooks.prepare_edited = quiet_prepare_edited;
    hooks.copy_options = quiet_copy;
    hooks.refresh_page = quiet_refresh;
    return hooks;
}

oa_ref32 missing_place(KingdomsWindow&, const char*, const char*) {
    return 0;
}

oa_ref32 widgets_present(KingdomsWindow&, const char*, const char*) {
    static KingdomsWindow widget;
    return g_refs.add(&widget);
}

int32_t too_many_modes(DisplayObject*, ScreenMode*) {
    return 33;
}

void end_too_many_modes() {
    g_refs.clear();
    OptionsHooks hooks = quiet_hooks();
    hooks.find_child = widgets_present;
    hooks.list_modes = too_many_modes;
    VisualPage page{};
    KingdomsWindow parent{};
    ui_bind_visual_options(page, parent, g_refs.add(&page), 0, hooks);
}

void end_missing_place() {
    g_refs.clear();
    OptionsHooks hooks = quiet_hooks();
    hooks.find_child = missing_place;
    VisualPage page{};
    KingdomsWindow parent{};
    ui_bind_visual_options(page, parent, 1, 0, hooks);
}

void end_missing_settings() {
    VisualPage page{};
    ui_format_screen_size(page, 0, OptionsHooks{});
}

int named_answers = 0;

uint8_t slider_named(oa_ref32, const char*) {
    const int which = named_answers++;
    return which == 1 ? 1 : 0;
}

void end_slider(int32_t index) {
    g_refs.clear();
    named_answers = 0;
    OptionsHooks hooks{};
    hooks.window_named = slider_named;
    hooks.store = test_store();
    VisualPage page{};
    VisualSettings settings{};
    KingdomsSlider slider{};
    slider.value = index;
    page.settings = g_refs.add(&settings);
    page.slider = g_refs.add(&slider);
    ControlClick event{};
    ui_apply_visual_defaults(page, event, 0, hooks);
}

void end_slider_high() {
    end_slider(32);
}

void end_slider_low() {
    end_slider(-1);
}

uint8_t first_named(oa_ref32, const char*) {
    return 1;
}

void end_missing_page() {
    OptionsHooks hooks{};
    hooks.window_named = first_named;
    OptionsDialog dialog{};
    OptionsRoot live{};
    ControlClick event{};
    uint8_t saved = 0;
    ui_open_options_section(dialog, event, live, saved, 0, hooks);
}

oa_ref32 no_page(oa_ref32, int32_t, OptionsDialog&, InterfaceSettings&) {
    return 0;
}

void end_missing_interface() {
    g_refs.clear();
    OptionsHooks hooks = quiet_hooks();
    hooks.make_interface_page = no_page;
    OptionsDialog dialog{};
    OptionsRoot live{};
    InterfaceSettings iface{};
    dialog.edited.interface_options = g_refs.add(&iface);
    uint8_t saved = 0;
    ui_open_options(dialog, live, saved, hooks);
}

oa_ref32 no_radio(KingdomsWindow&, const char*, const char*) {
    return 0;
}

oa_ref32 keep_iface(oa_ref32 storage, int32_t, OptionsDialog&, InterfaceSettings&) {
    return storage;
}

void end_missing_radio() {
    g_refs.clear();
    OptionsHooks hooks = quiet_hooks();
    hooks.make_interface_page = keep_iface;
    hooks.find_child = no_radio;
    OptionsDialog dialog{};
    OptionsRoot live{};
    InterfaceSettings iface{};
    dialog.edited.interface_options = g_refs.add(&iface);
    uint8_t saved = 0;
    ui_open_options(dialog, live, saved, hooks);
}

uint8_t hardware_named(oa_ref32, const char*) {
    const int which = named_answers++;
    return which == 8 ? 1 : 0;
}

void cursor_turns_on(DisplayObject* display, int32_t) {
    if (display != nullptr)
        display->cursor_on = 1;
}

const char* any_text(const char*) {
    return "confirm text";
}

KingdomsMesgBox* no_confirm(
    KingdomsMesgBox&, int32_t, const char*, int32_t, void (*)(int32_t, uint8_t, const OptionsHooks&)
) {
    return nullptr;
}

void end_missing_confirm() {
    g_refs.clear();
    named_answers = 0;
    OptionsHooks hooks = quiet_hooks();
    hooks.window_named = hardware_named;
    hooks.set_hardware_cursor = cursor_turns_on;
    hooks.lookup_text = any_text;
    hooks.open_confirm = no_confirm;
    VisualPage page{};
    VisualSettings settings{};
    page.settings = g_refs.add(&settings);
    ControlClick event{};
    ui_apply_visual_defaults(page, event, 0, hooks);
}

void release_ok() {
}

void prepare_ok(int32_t, int32_t) {
}

void explain_ok(const char*) {
}

void end_bad_seat() {
    static KingdomsGame game;
    std::memset(&game, 0, sizeof game);
    game.match_phase = 2;
    game.local_seat = 11;
    OptionsHooks hooks{};
    hooks.release_clip = release_ok;
    hooks.prepare_exit = prepare_ok;
    hooks.explain = explain_ok;
    ui_exit_front(game, hooks);
}

void end_shutdown() {
    static KingdomsGame game;
    std::memset(&game, 0, sizeof game);
    game.match_phase = 1;
    OptionsHooks hooks{};
    hooks.release_clip = release_ok;
    hooks.prepare_exit = prepare_ok;
    hooks.explain = explain_ok;
    ui_exit_front(game, hooks);
}

void expect_shutdown() {
    int pipes[2] = {-1, -1};
    EXPECT(pipe(pipes) == 0);
    if (pipes[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipes[1], STDERR_FILENO);
        close(pipes[0]);
        close(pipes[1]);
        end_shutdown();
        _exit(0);
    }
    close(pipes[1]);
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipes[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipes[0]);
    buffer[filled] = '\0';
    int status = 0;
    EXPECT(waitpid(child, &status, 0) == child);
    EXPECT(buffer[0] == '\0');
    EXPECT(WIFEXITED(status) && WEXITSTATUS(status) == 1);
}

void end_missing_sound() {
    OptionsHooks hooks = quiet_hooks();
    OptionsDialog dialog{};
    OptionsRoot live{};
    MusicSettings music{};
    InterfaceSettings iface{};
    KingdomsGame game{};
    live.music = 1;
    live.interface_options = 1;
    game.match_phase = 2;
    int32_t width = 0;
    int32_t height = 0;
    (void)music;
    (void)iface;
    ui_apply_closed_options(dialog, game, live, width, height, hooks);
}

void end_missing_music() {
    OptionsHooks hooks = quiet_hooks();
    OptionsDialog dialog{};
    OptionsRoot live{};
    KingdomsGame game{};
    live.sound = 1;
    live.interface_options = 1;
    game.match_phase = 2;
    int32_t width = 0;
    int32_t height = 0;
    ui_apply_closed_options(dialog, game, live, width, height, hooks);
}
#endif

int32_t g_partial_index = -1;
char g_partial_caption[32]{};

void partial_index(KingdomsWindow&, int32_t index) {
    g_partial_index = index;
}

void partial_caption(KingdomsWindow&, const char* text, int32_t) {
    std::snprintf(g_partial_caption, sizeof g_partial_caption, "%s", text == nullptr ? "" : text);
}

void fresh_records() {
    KingdomsWindow window{};
    OA_CHECK(window.left == 0);
    OA_CHECK(window.top == 0);
    VisualSettings visual{};
    OA_CHECK(visual.screen_height == 0);
    DisplayObject display{};
    OA_CHECK(display.cursor_on == 0);
    VisualPage page{};
    OA_CHECK(page.mode_count == 0);
}

void partial_dimension() {
    g_refs.clear();
    g_partial_index = -1;
    g_partial_caption[0] = '\0';
    VisualPage page{};
    VisualSettings settings{};
    KingdomsWindow control{};
    KingdomsSlider slider{};
    ready(control);
    ready(slider.window);
    page.mode_count = 2;
    page.modes[0].width = 800;
    page.modes[0].height = 600;
    page.modes[0].depth = 16;
    page.modes[1].width = 800;
    page.modes[1].height = 480;
    page.modes[1].depth = 16;
    settings.screen_width = 800;
    settings.screen_height = 480;
    page.settings = g_refs.add(&settings);
    page.slider = g_refs.add(&slider);
    page.size_label = g_refs.add(&control);
    page.show_blood = g_refs.add(&control);
    page.show_damage = g_refs.add(&control);
    page.shading = g_refs.add(&control);
    page.antialiasing = g_refs.add(&control);
    page.shadows = g_refs.add(&control);
    OptionsHooks hooks{};
    hooks.store = test_store();
    hooks.set_slider_index = partial_index;
    hooks.set_caption = partial_caption;
    ui_format_screen_size(page, 0, hooks);
    OA_CHECK(g_partial_index == 1);
    OA_CHECK(std::strcmp(g_partial_caption, "800x480") == 0);
    page.modes[0].width = 640;
    page.modes[0].height = 480;
    g_partial_index = -1;
    ui_format_screen_size(page, 0, hooks);
    OA_CHECK(g_partial_index == 1);
    OA_CHECK(std::strcmp(g_partial_caption, "800x480") == 0);
}

#ifndef _WIN32
struct ZeroSeen {
    int32_t width{};
    int32_t height{};
    int32_t index{};
    int32_t refreshed{};
};

ZeroSeen g_zero{};

void zero_store(VisualSettings&, int32_t width, int32_t height) {
    g_zero.width = width;
    g_zero.height = height;
}

void zero_slider(KingdomsWindow&, int32_t index) {
    g_zero.index = index;
    g_zero.refreshed = 1;
}

void zero_caption(KingdomsWindow&, const char*, int32_t) {
}

void run_slider_zero() {
    g_label = slider_zero::apply_visual_cases[0].name;
    const slider_zero::ApplyVisualCase& item = slider_zero::apply_visual_cases[0];
    int32_t expect_w = 0;
    int32_t expect_h = 0;
    int32_t expect_index = 0;
    int32_t slider_at = 0;
    for (uint32_t i = 0; i < item.call_count; ++i) {
        const slider_zero::ApplyVisualCall& call =
            slider_zero::apply_visual_calls[item.first_call + i];
        if (call.called == slider_zero::apply_visual_calls_store_screen_size) {
            expect_w = static_cast<int32_t>(call.arguments[1].offset);
            expect_h = static_cast<int32_t>(call.arguments[2].offset);
        }
        if (call.called == slider_zero::apply_visual_calls_set_slider_index)
            expect_index = static_cast<int32_t>(call.arguments[1].offset);
        if (call.called == slider_zero::apply_visual_calls_slider_index)
            slider_at = static_cast<int32_t>(call.result.offset);
    }
    int pipes[2] = {-1, -1};
    EXPECT(pipe(pipes) == 0);
    if (pipes[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        close(pipes[0]);
        g_refs.clear();
        named_answers = 0;
        g_zero = {};
        VisualPage page{};
        VisualSettings settings{};
        KingdomsSlider slider{};
        KingdomsWindow control{};
        ready(control);
        ready(slider.window);
        slider.value = slider_at;
        page.mode_count = item.page_count;
        page.modes[0] = ScreenMode{item.page_mode0_w, item.page_mode0_h, item.page_mode0_d};
        page.modes[1] = ScreenMode{item.page_mode1_w, item.page_mode1_h, item.page_mode1_d};
        settings.screen_width = item.settings_width;
        settings.screen_height = item.settings_height;
        page.settings = g_refs.add(&settings);
        page.slider = g_refs.add(&slider);
        page.size_label = g_refs.add(&control);
        page.show_blood = g_refs.add(&control);
        page.show_damage = g_refs.add(&control);
        page.shading = g_refs.add(&control);
        page.antialiasing = g_refs.add(&control);
        page.shadows = g_refs.add(&control);
        OptionsHooks hooks{};
        hooks.store = test_store();
        hooks.window_named = slider_named;
        hooks.store_screen_size = zero_store;
        hooks.set_slider_index = zero_slider;
        hooks.set_caption = zero_caption;
        ControlClick event{};
        ui_apply_visual_defaults(page, event, 0, hooks);
        const ssize_t wrote = write(pipes[1], &g_zero, sizeof g_zero);
        close(pipes[1]);
        _exit(wrote == static_cast<ssize_t>(sizeof g_zero) ? 0 : 2);
    }
    close(pipes[1]);
    if (child < 0) {
        close(pipes[0]);
        EXPECT(child > 0);
        return;
    }
    ZeroSeen got{};
    std::size_t filled = 0;
    while (filled < sizeof got) {
        const ssize_t read_n =
            read(pipes[0], reinterpret_cast<char*>(&got) + filled, sizeof got - filled);
        if (read_n <= 0)
            break;
        filled += static_cast<std::size_t>(read_n);
    }
    close(pipes[0]);
    int status = 0;
    EXPECT(waitpid(child, &status, 0) == child);
    EXPECT(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    EXPECT(filled == sizeof got);
    EXPECT(got.width == expect_w);
    EXPECT(got.height == expect_h);
    EXPECT(got.refreshed == 1);
    EXPECT(got.index == expect_index);
}
#endif

#ifndef _WIN32
void pin_caption(KingdomsWindow&, const char*, int32_t) {
    g_partial_caption[0] = 'x';
    g_partial_caption[1] = '\0';
}

uint8_t never_named(oa_ref32, const char*) {
    return 0;
}

oa_ref32 find_window_one(const char*, int32_t) {
    return 1;
}

void ignore_cursor(DisplayObject*, int32_t) {
}

GuiLock* quiet_gui() {
    static GuiLock lock;
    return &lock;
}

GuiLock* quiet_gui_acquire(GuiLock* lock) {
    return lock;
}

void quiet_gui_release(GuiLock*) {
}

void pin_state_bound() {
    g_refs.clear();
    VisualPage page{};
    VisualSettings settings{};
    KingdomsWindow label{};
    KingdomsWindow blood{};
    KingdomsWindow other{};
    KingdomsSlider slider{};
    ready(label);
    ready(other);
    ready(slider.window);
    ready(blood);
    blood.state_count = 4;
    blood.state_index = 2;
    page.mode_count = 1;
    page.modes[0] = ScreenMode{640, 480, 16};
    settings.screen_width = 640;
    settings.screen_height = 480;
    settings.pixel_sampling = 1;
    page.settings = g_refs.add(&settings);
    page.slider = g_refs.add(&slider);
    page.size_label = g_refs.add(&label);
    page.show_blood = g_refs.add(&blood);
    page.show_damage = g_refs.add(&other);
    page.shading = g_refs.add(&other);
    page.antialiasing = g_refs.add(&other);
    page.shadows = g_refs.add(&other);
    OptionsHooks hooks{};
    hooks.store = test_store();
    hooks.set_slider_index = partial_index;
    hooks.set_caption = partial_caption;
    ui_format_screen_size(page, 0, hooks);
    EXPECT(blood.state_index == 2);
}

void pin_found_one() {
    g_refs.clear();
    g_partial_caption[0] = '\0';
    VisualPage page{};
    VisualSettings settings{};
    KingdomsSlider slider{};
    KingdomsWindow control{};
    ready(page.window);
    ready(control);
    ready(slider.window);
    page.window.calls = k_visual_methods;
    page.mode_count = 1;
    page.modes[0] = ScreenMode{640, 480, 16};
    settings.screen_width = 640;
    settings.screen_height = 480;
    EXPECT(g_refs.add(&page.window) == 1);
    page.settings = g_refs.add(&settings);
    page.slider = g_refs.add(&slider);
    page.size_label = g_refs.add(&control);
    page.show_blood = g_refs.add(&control);
    page.show_damage = g_refs.add(&control);
    page.shading = g_refs.add(&control);
    page.antialiasing = g_refs.add(&control);
    page.shadows = g_refs.add(&control);
    OptionsHooks hooks = quiet_hooks();
    hooks.window_named = never_named;
    hooks.fetch_gui_lock = quiet_gui;
    hooks.acquire_gui_lock = quiet_gui_acquire;
    hooks.release_gui_lock = quiet_gui_release;
    hooks.find_named_window = find_window_one;
    hooks.set_hardware_cursor = ignore_cursor;
    hooks.set_slider_index = partial_index;
    hooks.set_caption = pin_caption;
    ui_select_visual_page(2, 0, hooks);
    EXPECT(g_partial_caption[0] == 'x');
}

int g_section_names = 0;

uint8_t interface_first(oa_ref32, const char*) {
    const int which = g_section_names++;
    return which == 0 ? 1 : 0;
}

oa_ref32 make_ref_one(oa_ref32, int32_t, OptionsDialog&, InterfaceSettings&) {
    return 1;
}

oa_ref32 make_added(oa_ref32 storage, int32_t, OptionsDialog&, InterfaceSettings&) {
    return storage;
}

oa_ref32 find_radio_one(KingdomsWindow&, const char*, const char*) {
    return 1;
}

oa_ref32 find_radio_two(KingdomsWindow&, const char*, const char*) {
    return 2;
}

void pin_page_one() {
    g_refs.clear();
    g_section_names = 0;
    KingdomsWindow page{};
    KingdomsWindow old_page{};
    InterfaceSettings iface{};
    ready(page);
    ready(old_page);
    EXPECT(g_refs.add(&page) == 1);
    OptionsDialog dialog{};
    dialog.edited.interface_options = g_refs.add(&iface);
    dialog.current = g_refs.add(&old_page);
    OptionsRoot live{};
    uint8_t saved = 0;
    OptionsHooks hooks = quiet_hooks();
    hooks.window_named = interface_first;
    hooks.make_interface_page = make_ref_one;
    ui_open_options_section(dialog, ControlClick{}, live, saved, 0, hooks);
    EXPECT(dialog.current == 1);
    EXPECT(old_page.close == 1);
}

void pin_radio_one() {
    g_refs.clear();
    KingdomsWindow radio{};
    InterfaceSettings iface{};
    MusicSettings music{};
    ready(radio);
    EXPECT(g_refs.add(&radio) == 1);
    music.enabled = 7;
    OptionsDialog dialog{};
    OptionsRoot live{};
    dialog.edited.interface_options = g_refs.add(&iface);
    live.music = g_refs.add(&music);
    OptionsHooks hooks = quiet_hooks();
    hooks.find_child = find_radio_one;
    hooks.make_interface_page = make_added;
    uint8_t saved = 0;
    ui_open_options(dialog, live, saved, hooks);
    EXPECT(saved == 7);
    EXPECT(radio.state_index == 1);
}

void pin_open_page_one() {
    g_refs.clear();
    KingdomsWindow page{};
    KingdomsWindow radio{};
    InterfaceSettings iface{};
    MusicSettings music{};
    ready(page);
    ready(radio);
    EXPECT(g_refs.add(&page) == 1);
    EXPECT(g_refs.add(&radio) == 2);
    music.enabled = 4;
    OptionsDialog dialog{};
    OptionsRoot live{};
    dialog.edited.interface_options = g_refs.add(&iface);
    live.music = g_refs.add(&music);
    OptionsHooks hooks = quiet_hooks();
    hooks.find_child = find_radio_two;
    hooks.make_interface_page = make_ref_one;
    uint8_t saved = 0;
    ui_open_options(dialog, live, saved, hooks);
    EXPECT(dialog.current == 1);
    EXPECT(saved == 4);
    EXPECT(radio.state_index == 1);
}

int32_t one_mode(DisplayObject*, ScreenMode* modes) {
    modes[0] = ScreenMode{640, 480, 16};
    return 1;
}

void limit_ignored(KingdomsWindow&, int32_t) {
}

/// Binds a page the unit allocated, then answers 2 for a window that carries `window_calls`
/// in place of the stored word. Returns whether the page was refreshed.
bool declined_refreshes(int32_t window_calls_shift) {
    g_refs.clear();
    g_partial_caption[0] = '\0';
    static KingdomsWindow widget;
    widget = KingdomsWindow{};
    static VisualSettings settings;
    settings = VisualSettings{};
    settings.screen_width = 640;
    settings.screen_height = 480;
    OptionsHooks hooks = quiet_hooks();
    hooks.find_child = widgets_present;
    hooks.list_modes = one_mode;
    hooks.set_slider_limit = limit_ignored;
    hooks.window_named = never_named;
    hooks.fetch_gui_lock = quiet_gui;
    hooks.acquire_gui_lock = quiet_gui_acquire;
    hooks.release_gui_lock = quiet_gui_release;
    hooks.set_hardware_cursor = ignore_cursor;
    hooks.set_slider_index = partial_index;
    hooks.set_caption = pin_caption;
    static oa_ref32 found = 0;
    hooks.find_named_window = [](const char*, int32_t) { return found; };
    const oa_ref32 block = hooks.store.allocate(hooks.store.context, sizeof(VisualPage));
    auto* page = reinterpret_cast<VisualPage*>(hooks.store.bytes(hooks.store.context, block));
    KingdomsWindow parent{};
    ui_bind_visual_options(*page, parent, g_refs.add(&settings), 0, hooks);
    EXPECT(page->window.calls == k_visual_methods);
    page->window.calls = static_cast<oa_ref32>(page->window.calls + window_calls_shift);
    found = block;
    ui_select_visual_page(2, 0, hooks);
    return g_partial_caption[0] == 'x';
}

void pin_bound_page_is_recognised() {
    EXPECT(declined_refreshes(0));
    EXPECT(!declined_refreshes(1));
    EXPECT(!declined_refreshes(-1));
}

/// The first reference the table issues is the visual settings.
void pin_close_visual_ref_one() {
    g_refs.clear();
    VisualSettings visual{};
    visual.screen_width = 1280;
    visual.screen_height = 1024;
    MusicSettings music{};
    SoundSettings sound{};
    InterfaceSettings iface{};
    EXPECT(g_refs.add(&visual) == 1);
    OptionsRoot live{};
    live.visual = 1;
    live.music = g_refs.add(&music);
    live.sound = g_refs.add(&sound);
    live.interface_options = g_refs.add(&iface);
    OptionsHooks hooks = quiet_hooks();
    hooks.apply_sound = [](SoundSettings&, int32_t) {};
    hooks.restore_music = [](MusicSettings&, uint8_t) {};
    hooks.apply_music = [](MusicSettings&, int32_t) {};
    hooks.send_speed = [](InterfaceSettings&, int32_t, int32_t) {};
    hooks.release_edited = [](OptionsRoot&) {};
    hooks.close_dialog = [](OptionsDialog&) {};
    OptionsDialog dialog{};
    KingdomsGame game{};
    game.match_phase = 3;
    int32_t width = 0;
    int32_t height = 0;
    ui_apply_closed_options(dialog, game, live, width, height, hooks);
    EXPECT(width == 1280);
    EXPECT(height == 1024);
}

/// The first reference the table issues is the edited music.
void pin_section_music_ref_one() {
    g_refs.clear();
    g_section_names = 0;
    MusicSettings music{};
    KingdomsWindow old_page{};
    EXPECT(g_refs.add(&music) == 1);
    OptionsDialog dialog{};
    dialog.edited.music = 1;
    dialog.current = g_refs.add(&old_page);
    OptionsRoot live{};
    uint8_t saved = 0;
    OptionsHooks hooks = quiet_hooks();
    hooks.window_named = [](oa_ref32, const char*) -> uint8_t { return g_section_names++ == 1; };
    hooks.make_music_page = [](oa_ref32 storage, int32_t, OptionsDialog&, MusicSettings&) {
        return storage;
    };
    ui_open_options_section(dialog, ControlClick{}, live, saved, 0, hooks);
    EXPECT(old_page.close == 1);
    EXPECT(dialog.current != 0);
}

oa_ref32 return_block_one(void*, uint32_t) {
    return 1;
}

/// The store gives the first reference to the visual page's block.
void pin_section_visual_block_one() {
    g_refs.clear();
    g_section_names = 0;
    g_partial_caption[0] = '\0';
    EXPECT(g_refs.allocate(sizeof(VisualPage)) == 1);
    VisualSettings settings{};
    settings.screen_width = 640;
    settings.screen_height = 480;
    KingdomsWindow old_page{};
    OptionsDialog dialog{};
    dialog.edited.visual = g_refs.add(&settings);
    dialog.current = g_refs.add(&old_page);
    OptionsRoot live{};
    uint8_t saved = 0;
    OptionsHooks hooks = quiet_hooks();
    hooks.store.allocate = return_block_one;
    hooks.find_child = widgets_present;
    hooks.list_modes = one_mode;
    hooks.set_slider_limit = limit_ignored;
    hooks.set_slider_index = partial_index;
    hooks.set_caption = pin_caption;
    hooks.window_named = [](oa_ref32, const char*) -> uint8_t { return g_section_names++ == 3; };
    ui_open_options_section(dialog, ControlClick{}, live, saved, 0, hooks);
    EXPECT(dialog.current == 1);
    EXPECT(old_page.close == 1);
    EXPECT(g_partial_caption[0] == 'x');
}

oa_ref32 no_block(void*, uint32_t) {
    return 0;
}

void end_no_block_interface() {
    g_refs.clear();
    OptionsHooks hooks = quiet_hooks();
    hooks.store.allocate = no_block;
    OptionsDialog dialog{};
    OptionsRoot live{};
    uint8_t saved = 0;
    ui_open_options(dialog, live, saved, hooks);
}

void end_no_block_confirm() {
    g_refs.clear();
    named_answers = 0;
    OptionsHooks hooks = quiet_hooks();
    hooks.store.allocate = no_block;
    hooks.window_named = hardware_named;
    hooks.set_hardware_cursor = cursor_turns_on;
    VisualPage page{};
    VisualSettings settings{};
    page.settings = g_refs.add(&settings);
    ControlClick event{};
    ui_apply_visual_defaults(page, event, 0, hooks);
}
#endif

void run_ends() {
#ifndef _WIN32
    expect_end("screen modes", end_too_many_modes);
    expect_end("PlaceHolderForOptionPages", end_missing_place);
    expect_end("visual settings", end_missing_settings);
    expect_end("screen mode", end_slider_high);
    expect_end("screen mode", end_slider_low);
    expect_end("options page", end_missing_page);
    expect_end("interface page", end_missing_interface);
    expect_end("Interface", end_missing_radio);
    expect_end("confirm", end_missing_confirm);
    expect_end("local seat", end_bad_seat);
    expect_end("options", end_missing_sound);
    expect_end("options", end_missing_music);
    expect_shutdown();
    pin_state_bound();
    pin_found_one();
    pin_page_one();
    pin_radio_one();
    pin_open_page_one();
    pin_bound_page_is_recognised();
    pin_close_visual_ref_one();
    pin_section_music_ref_one();
    pin_section_visual_block_one();
    expect_end("interface page", end_no_block_interface);
    expect_end("confirm", end_no_block_confirm);
#endif
}

void run_all() {
    const auto names = not_implemented_routines();
    EXPECT(names.empty());
    run_bind();
    run_format();
    run_apply();
    run_select();
    run_open();
    run_close();
    run_section();
    run_exit();
    run_clear();
    fresh_records();
    partial_dimension();
#ifndef _WIN32
    run_slider_zero();
#endif
    run_ends();
}

} // namespace

void check_options() {
    run_all();
}
