// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/feature.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstring>
#include <memory>
#include <optional>
#include <type_traits>

namespace {
using namespace oa::kingdoms;
using oa::formats::gaf::Frame;

// Reference cases, generated: set kthywmrvqq, 20 cases. Do not edit by hand.
enum DrawMapFeatureBuffer : int8_t {
    draw_map_feature_game,
    draw_map_feature_options,
    draw_map_feature_graphics,
    draw_map_feature_plots,
    draw_map_feature_type,
    draw_map_feature_anim,
    draw_map_feature_device,
    draw_map_feature_table
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawMapFeatureRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DrawMapFeatureCase {
    const char* name{};
    DrawMapFeatureRef origin{};
    int32_t x{};
    int32_t z{};
    int32_t game_vx{};
    int32_t game_vy{};
    DrawMapFeatureRef game_types{};
    uint32_t game_width{};
    DrawMapFeatureRef game_anim{};
    DrawMapFeatureRef options_graphics{};
    uint8_t graphics_shadows{};
    uint8_t plots_h0{};
    uint8_t plots_h1{};
    uint8_t plots_h2{};
    uint8_t plots_h3{};
    uint8_t plots_bits{};
    int16_t type_width{};
    int16_t type_depth{};
    uint32_t type_body{};
    uint32_t type_shade{};
    uint32_t type_bits{};
    uint8_t anim_shadow{};
    uint32_t anim_front{};
    uint32_t anim_back{};
    DrawMapFeatureRef device_methods{};
    uint32_t table_state{};
    DrawMapFeatureRef match{};
    DrawMapFeatureRef settings{};
    /// Index into draw_map_feature_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DrawMapFeatureCase draw_map_feature_cases[] = {
    {"ordinary",
     {draw_map_feature_plots, 0},
     18,
     23,
     301,
     367,
     {draw_map_feature_type, 0},
     3u,
     {draw_map_feature_anim, 0},
     {draw_map_feature_graphics, 0},
     1u,
     0u,
     3u,
     45u,
     113u,
     0u,
     2,
     3,
     11u,
     13u,
     1u,
     4u,
     0u,
     0u,
     {draw_map_feature_table, 0},
     8538384u,
     {draw_map_feature_game, 0},
     {draw_map_feature_options, 0},
     0,
     8},
    {"invisible",
     {draw_map_feature_plots, 0},
     18,
     23,
     301,
     367,
     {draw_map_feature_type, 0},
     3u,
     {draw_map_feature_anim, 0},
     {draw_map_feature_graphics, 0},
     1u,
     0u,
     3u,
     45u,
     113u,
     0u,
     2,
     3,
     0u,
     0u,
     1u,
     0u,
     0u,
     0u,
     {draw_map_feature_table, 0},
     8538384u,
     {draw_map_feature_game, 0},
     {draw_map_feature_options, 0},
     8,
     4},
    {"shade only",
     {draw_map_feature_plots, 0},
     18,
     23,
     301,
     367,
     {draw_map_feature_type, 0},
     3u,
     {draw_map_feature_anim, 0},
     {draw_map_feature_graphics, 0},
     1u,
     0u,
     3u,
     45u,
     113u,
     0u,
     2,
     3,
     0u,
     13u,
     1u,
     4u,
     0u,
     0u,
     {draw_map_feature_table, 0},
     8538384u,
     {draw_map_feature_game, 0},
     {draw_map_feature_options, 0},
     12,
     6},
    {"body only",
     {draw_map_feature_plots, 0},
     18,
     23,
     301,
     367,
     {draw_map_feature_type, 0},
     3u,
     {draw_map_feature_anim, 0},
     {draw_map_feature_graphics, 0},
     1u,
     0u,
     3u,
     45u,
     113u,
     0u,
     2,
     3,
     11u,
     0u,
     1u,
     0u,
     0u,
     0u,
     {draw_map_feature_table, 0},
     8538384u,
     {draw_map_feature_game, 0},
     {draw_map_feature_options, 0},
     18,
     6},
    {"shadows disabled",
     {draw_map_feature_plots, 0},
     18,
     23,
     301,
     367,
     {draw_map_feature_type, 0},
     3u,
     {draw_map_feature_anim, 0},
     {draw_map_feature_graphics, 0},
     0u,
     0u,
     3u,
     45u,
     113u,
     0u,
     2,
     3,
     11u,
     13u,
     1u,
     4u,
     0u,
     0u,
     {draw_map_feature_table, 0},
     8538384u,
     {draw_map_feature_game, 0},
     {draw_map_feature_options, 0},
     24,
     6},
    {"animated",
     {draw_map_feature_plots, 0},
     18,
     23,
     301,
     367,
     {draw_map_feature_type, 0},
     3u,
     {draw_map_feature_anim, 0},
     {draw_map_feature_graphics, 0},
     1u,
     0u,
     3u,
     45u,
     113u,
     0u,
     2,
     3,
     11u,
     13u,
     3u,
     4u,
     0u,
     0u,
     {draw_map_feature_table, 0},
     8538384u,
     {draw_map_feature_game, 0},
     {draw_map_feature_options, 0},
     30,
     8},
    {"moving shade",
     {draw_map_feature_plots, 0},
     18,
     23,
     301,
     367,
     {draw_map_feature_type, 0},
     3u,
     {draw_map_feature_anim, 0},
     {draw_map_feature_graphics, 0},
     1u,
     0u,
     3u,
     45u,
     113u,
     0u,
     2,
     3,
     11u,
     13u,
     11u,
     4u,
     0u,
     0u,
     {draw_map_feature_table, 0},
     8538384u,
     {draw_map_feature_game, 0},
     {draw_map_feature_options, 0},
     38,
     8},
    {"animated body",
     {draw_map_feature_plots, 0},
     18,
     23,
     301,
     367,
     {draw_map_feature_type, 0},
     3u,
     {draw_map_feature_anim, 0},
     {draw_map_feature_graphics, 0},
     1u,
     0u,
     3u,
     45u,
     113u,
     0u,
     2,
     3,
     11u,
     0u,
     7u,
     0u,
     0u,
     0u,
     {draw_map_feature_table, 0},
     8538384u,
     {draw_map_feature_game, 0},
     {draw_map_feature_options, 0},
     46,
     6},
    {"hidden shade",
     {draw_map_feature_plots, 0},
     18,
     23,
     301,
     367,
     {draw_map_feature_type, 0},
     3u,
     {draw_map_feature_anim, 0},
     {draw_map_feature_graphics, 0},
     1u,
     0u,
     3u,
     45u,
     113u,
     0u,
     2,
     3,
     11u,
     13u,
     8207u,
     4u,
     0u,
     0u,
     {draw_map_feature_table, 0},
     8538384u,
     {draw_map_feature_game, 0},
     {draw_map_feature_options, 0},
     52,
     7},
    {"mixed",
     {draw_map_feature_plots, 0},
     -7,
     0,
     301,
     367,
     {draw_map_feature_type, 0},
     3u,
     {draw_map_feature_anim, 0},
     {draw_map_feature_graphics, 0},
     1u,
     0u,
     3u,
     45u,
     113u,
     0u,
     5,
     1,
     11u,
     13u,
     13u,
     4u,
     0u,
     0u,
     {draw_map_feature_table, 0},
     8538384u,
     {draw_map_feature_game, 0},
     {draw_map_feature_options, 0},
     59,
     8},
    {"max heights",
     {draw_map_feature_plots, 0},
     18,
     23,
     301,
     367,
     {draw_map_feature_type, 0},
     3u,
     {draw_map_feature_anim, 0},
     {draw_map_feature_graphics, 0},
     1u,
     255u,
     255u,
     255u,
     255u,
     0u,
     2,
     3,
     11u,
     13u,
     9u,
     4u,
     0u,
     0u,
     {draw_map_feature_table, 0},
     8538384u,
     {draw_map_feature_game, 0},
     {draw_map_feature_options, 0},
     67,
     8},
    {"first corner",
     {draw_map_feature_plots, 0},
     18,
     23,
     301,
     367,
     {draw_map_feature_type, 0},
     3u,
     {draw_map_feature_anim, 0},
     {draw_map_feature_graphics, 0},
     1u,
     8u,
     0u,
     0u,
     0u,
     0u,
     2,
     3,
     11u,
     13u,
     3u,
     4u,
     0u,
     0u,
     {draw_map_feature_table, 0},
     8538384u,
     {draw_map_feature_game, 0},
     {draw_map_feature_options, 0},
     75,
     8},
    {"second corner",
     {draw_map_feature_plots, 0},
     18,
     23,
     301,
     367,
     {draw_map_feature_type, 0},
     3u,
     {draw_map_feature_anim, 0},
     {draw_map_feature_graphics, 0},
     1u,
     0u,
     16u,
     0u,
     0u,
     0u,
     2,
     3,
     11u,
     13u,
     3u,
     4u,
     0u,
     0u,
     {draw_map_feature_table, 0},
     8538384u,
     {draw_map_feature_game, 0},
     {draw_map_feature_options, 0},
     83,
     8},
    {"third corner",
     {draw_map_feature_plots, 0},
     18,
     23,
     301,
     367,
     {draw_map_feature_type, 0},
     3u,
     {draw_map_feature_anim, 0},
     {draw_map_feature_graphics, 0},
     1u,
     0u,
     0u,
     24u,
     0u,
     0u,
     2,
     3,
     11u,
     13u,
     3u,
     4u,
     0u,
     0u,
     {draw_map_feature_table, 0},
     8538384u,
     {draw_map_feature_game, 0},
     {draw_map_feature_options, 0},
     91,
     8},
    {"fourth corner",
     {draw_map_feature_plots, 0},
     18,
     23,
     301,
     367,
     {draw_map_feature_type, 0},
     3u,
     {draw_map_feature_anim, 0},
     {draw_map_feature_graphics, 0},
     1u,
     0u,
     0u,
     0u,
     32u,
     0u,
     2,
     3,
     11u,
     13u,
     3u,
     4u,
     0u,
     0u,
     {draw_map_feature_table, 0},
     8538384u,
     {draw_map_feature_game, 0},
     {draw_map_feature_options, 0},
     99,
     8},
    {"living",
     {draw_map_feature_plots, 0},
     18,
     23,
     301,
     367,
     {draw_map_feature_type, 0},
     3u,
     {draw_map_feature_anim, 0},
     {draw_map_feature_graphics, 0},
     1u,
     0u,
     3u,
     45u,
     113u,
     8u,
     2,
     3,
     11u,
     13u,
     1u,
     4u,
     0u,
     0u,
     {draw_map_feature_table, 0},
     8538384u,
     {draw_map_feature_game, 0},
     {draw_map_feature_options, 0},
     107,
     13},
    {"lit",
     {draw_map_feature_plots, 0},
     18,
     23,
     301,
     367,
     {draw_map_feature_type, 0},
     3u,
     {draw_map_feature_anim, 0},
     {draw_map_feature_graphics, 0},
     1u,
     0u,
     3u,
     45u,
     113u,
     8u,
     2,
     3,
     11u,
     13u,
     15u,
     4u,
     9u,
     17u,
     {draw_map_feature_table, 0},
     8538384u,
     {draw_map_feature_game, 0},
     {draw_map_feature_options, 0},
     120,
     17},
    {"front",
     {draw_map_feature_plots, 0},
     18,
     23,
     301,
     367,
     {draw_map_feature_type, 0},
     3u,
     {draw_map_feature_anim, 0},
     {draw_map_feature_graphics, 0},
     0u,
     0u,
     3u,
     45u,
     113u,
     8u,
     2,
     3,
     11u,
     13u,
     1u,
     4u,
     9u,
     0u,
     {draw_map_feature_table, 0},
     8538384u,
     {draw_map_feature_game, 0},
     {draw_map_feature_options, 0},
     137,
     13},
    {"back",
     {draw_map_feature_plots, 0},
     18,
     23,
     301,
     367,
     {draw_map_feature_type, 0},
     3u,
     {draw_map_feature_anim, 0},
     {draw_map_feature_graphics, 0},
     1u,
     0u,
     3u,
     45u,
     113u,
     8u,
     2,
     3,
     11u,
     0u,
     1u,
     0u,
     0u,
     17u,
     {draw_map_feature_table, 0},
     8538384u,
     {draw_map_feature_game, 0},
     {draw_map_feature_options, 0},
     150,
     13},
    {"covered",
     {draw_map_feature_plots, 0},
     18,
     23,
     301,
     367,
     {draw_map_feature_type, 0},
     3u,
     {draw_map_feature_anim, 0},
     {draw_map_feature_graphics, 0},
     1u,
     0u,
     3u,
     45u,
     113u,
     8u,
     2,
     3,
     11u,
     13u,
     8193u,
     4u,
     9u,
     17u,
     {draw_map_feature_table, 0},
     8538384u,
     {draw_map_feature_game, 0},
     {draw_map_feature_options, 0},
     163,
     16},
};

enum DrawMapFeatureCalled : uint8_t {
    draw_map_feature_calls_manager,
    draw_map_feature_calls_acquire,
    draw_map_feature_calls_release,
    draw_map_feature_calls_current,
    draw_map_feature_calls_first,
    draw_map_feature_calls_draw,
    draw_map_feature_calls_state
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DrawMapFeatureCall {
    DrawMapFeatureCalled called{};
    uint8_t argument_count{};
    DrawMapFeatureRef arguments[6]{};
    DrawMapFeatureRef result{};
};

inline constexpr DrawMapFeatureCall draw_map_feature_calls[] = {
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_first, 2, {{-1, 13}, {-1, 0}}, {-1, 201}},
    {draw_map_feature_calls_first, 2, {{-1, 11}, {-1, 0}}, {-1, 202}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 201}, {-1, 3}, {-1, 5}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 202}, {-1, 3}, {-1, 5}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_first, 2, {{-1, 13}, {-1, 0}}, {-1, 201}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 201}, {-1, 3}, {-1, 5}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_first, 2, {{-1, 11}, {-1, 0}}, {-1, 201}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 201}, {-1, 3}, {-1, 5}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_first, 2, {{-1, 11}, {-1, 0}}, {-1, 201}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 201}, {-1, 3}, {-1, 5}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_type, 252}}, {-1, 101}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_type, 240}}, {-1, 102}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 101}, {-1, 3}, {-1, 5}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 102}, {-1, 3}, {-1, 5}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_type, 252}}, {-1, 101}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_type, 240}}, {-1, 102}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 101}, {-1, 3}, {-1, 5}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 102}, {-1, 3}, {-1, 5}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_type, 240}}, {-1, 101}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 101}, {-1, 3}, {-1, 5}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_type, 252}}, {-1, 101}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_type, 240}}, {-1, 102}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 102}, {-1, 3}, {-1, 5}, {-1, 2049}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_first, 2, {{-1, 13}, {-1, 0}}, {-1, 201}},
    {draw_map_feature_calls_first, 2, {{-1, 11}, {-1, 0}}, {-1, 202}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 201}, {-1, 4294966923}, {-1, 4294966917}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 202}, {-1, 4294966923}, {-1, 4294966917}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_first, 2, {{-1, 13}, {-1, 0}}, {-1, 201}},
    {draw_map_feature_calls_first, 2, {{-1, 11}, {-1, 0}}, {-1, 202}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 201}, {-1, 3}, {-1, 4294967194}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 202}, {-1, 3}, {-1, 4294967194}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_type, 252}}, {-1, 101}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_type, 240}}, {-1, 102}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 101}, {-1, 3}, {-1, 24}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 102}, {-1, 3}, {-1, 24}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_type, 252}}, {-1, 101}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_type, 240}}, {-1, 102}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 101}, {-1, 3}, {-1, 23}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 102}, {-1, 3}, {-1, 23}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_type, 252}}, {-1, 101}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_type, 240}}, {-1, 102}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 101}, {-1, 3}, {-1, 22}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 102}, {-1, 3}, {-1, 22}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_type, 252}}, {-1, 101}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_type, 240}}, {-1, 102}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 101}, {-1, 3}, {-1, 21}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 102}, {-1, 3}, {-1, 21}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_anim, 16}}, {-1, 101}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_anim, 4}}, {-1, 102}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 101}, {-1, 3}, {-1, 5}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 102}, {-1, 3}, {-1, 5}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_state, 2, {{draw_map_feature_device, 0}, {-1, 5}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_anim, 16}}, {-1, 101}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_anim, 81}}, {-1, 102}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_anim, 69}}, {-1, 103}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_anim, 4}}, {-1, 104}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 101}, {-1, 3}, {-1, 5}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 102}, {-1, 3}, {-1, 5}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 104}, {-1, 3}, {-1, 5}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 103}, {-1, 3}, {-1, 5}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_state, 2, {{draw_map_feature_device, 0}, {-1, 5}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_anim, 69}}, {-1, 101}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_anim, 4}}, {-1, 102}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 102}, {-1, 3}, {-1, 5}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 101}, {-1, 3}, {-1, 5}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_state, 2, {{draw_map_feature_device, 0}, {-1, 5}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_anim, 81}}, {-1, 101}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_anim, 4}}, {-1, 102}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 101}, {-1, 3}, {-1, 5}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 102}, {-1, 3}, {-1, 5}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_state, 2, {{draw_map_feature_device, 0}, {-1, 5}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_anim, 16}}, {-1, 101}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_anim, 81}}, {-1, 102}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_anim, 69}}, {-1, 103}},
    {draw_map_feature_calls_current, 1, {{draw_map_feature_anim, 4}}, {-1, 104}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 102}, {-1, 3}, {-1, 5}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 104}, {-1, 3}, {-1, 5}, {-1, 2048}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_draw,
     6,
     {{-1, 103}, {-1, 3}, {-1, 5}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_acquire,
     1,
     {{draw_map_feature_device, 0}},
     {draw_map_feature_device, 0}},
    {draw_map_feature_calls_state, 2, {{draw_map_feature_device, 0}, {-1, 5}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
    {draw_map_feature_calls_manager, 0, {}, {draw_map_feature_device, 0}},
    {draw_map_feature_calls_release, 1, {{draw_map_feature_device, 0}}, {-1, 0}},
};
// End of reference cases kthywmrvqq.

// Reference cases, generated: set hxjwsgygzh, 2 cases. Do not edit by hand.
enum FeatureSmokeBuffer : int8_t {
    feature_smoke_game,
    feature_smoke_options,
    feature_smoke_graphics,
    feature_smoke_plots,
    feature_smoke_type,
    feature_smoke_anim,
    feature_smoke_device,
    feature_smoke_table,
    feature_smoke_emitter,
    feature_smoke_ops
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FeatureSmokeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FeatureSmokeCase {
    const char* name{};
    FeatureSmokeRef origin{};
    int32_t x{};
    int32_t z{};
    int32_t game_vx{};
    int32_t game_vy{};
    FeatureSmokeRef game_types{};
    uint32_t game_width{};
    FeatureSmokeRef game_anim{};
    FeatureSmokeRef options_graphics{};
    uint8_t graphics_shadows{};
    uint8_t plots_h0{};
    uint8_t plots_h1{};
    uint8_t plots_h2{};
    uint8_t plots_h3{};
    uint8_t plots_bits{};
    int16_t type_width{};
    int16_t type_depth{};
    uint32_t type_body{};
    uint32_t type_shade{};
    uint32_t type_bits{};
    uint8_t anim_shadow{};
    uint32_t anim_front{};
    uint32_t anim_back{};
    FeatureSmokeRef anim_effect{};
    FeatureSmokeRef device_methods{};
    uint32_t table_state{};
    FeatureSmokeRef emitter_methods{};
    uint32_t ops_paint{};
    FeatureSmokeRef match{};
    FeatureSmokeRef settings{};
    /// Index into feature_smoke_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FeatureSmokeCase feature_smoke_cases[] = {
    {"living",
     {feature_smoke_plots, 0},
     18,
     23,
     301,
     367,
     {feature_smoke_type, 0},
     3u,
     {feature_smoke_anim, 0},
     {feature_smoke_graphics, 0},
     1u,
     0u,
     3u,
     45u,
     113u,
     8u,
     2,
     3,
     11u,
     13u,
     1u,
     4u,
     0u,
     0u,
     {feature_smoke_emitter, 0},
     {feature_smoke_table, 0},
     8538384u,
     {feature_smoke_ops, 0},
     9625360u,
     {feature_smoke_game, 0},
     {feature_smoke_options, 0},
     0,
     14},
    {"lit",
     {feature_smoke_plots, 0},
     18,
     23,
     301,
     367,
     {feature_smoke_type, 0},
     3u,
     {feature_smoke_anim, 0},
     {feature_smoke_graphics, 0},
     1u,
     0u,
     3u,
     45u,
     113u,
     8u,
     2,
     3,
     11u,
     13u,
     15u,
     4u,
     9u,
     17u,
     {feature_smoke_emitter, 0},
     {feature_smoke_table, 0},
     8538384u,
     {feature_smoke_ops, 0},
     9625360u,
     {feature_smoke_game, 0},
     {feature_smoke_options, 0},
     14,
     18},
};

enum FeatureSmokeCalled : uint8_t {
    feature_smoke_calls_manager,
    feature_smoke_calls_acquire,
    feature_smoke_calls_release,
    feature_smoke_calls_current,
    feature_smoke_calls_first,
    feature_smoke_calls_draw,
    feature_smoke_calls_state,
    feature_smoke_calls_effect
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FeatureSmokeCall {
    FeatureSmokeCalled called{};
    uint8_t argument_count{};
    FeatureSmokeRef arguments[6]{};
    FeatureSmokeRef result{};
};

inline constexpr FeatureSmokeCall feature_smoke_calls[] = {
    {feature_smoke_calls_manager, 0, {}, {feature_smoke_device, 0}},
    {feature_smoke_calls_acquire, 1, {{feature_smoke_device, 0}}, {feature_smoke_device, 0}},
    {feature_smoke_calls_current, 1, {{feature_smoke_anim, 16}}, {-1, 101}},
    {feature_smoke_calls_current, 1, {{feature_smoke_anim, 4}}, {-1, 102}},
    {feature_smoke_calls_draw,
     6,
     {{-1, 101}, {-1, 3}, {-1, 5}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {feature_smoke_calls_draw,
     6,
     {{-1, 102}, {-1, 3}, {-1, 5}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {feature_smoke_calls_manager, 0, {}, {feature_smoke_device, 0}},
    {feature_smoke_calls_acquire, 1, {{feature_smoke_device, 0}}, {feature_smoke_device, 0}},
    {feature_smoke_calls_state, 2, {{feature_smoke_device, 0}, {-1, 5}}, {-1, 0}},
    {feature_smoke_calls_effect, 1, {{feature_smoke_emitter, 0}}, {-1, 0}},
    {feature_smoke_calls_manager, 0, {}, {feature_smoke_device, 0}},
    {feature_smoke_calls_release, 1, {{feature_smoke_device, 0}}, {-1, 0}},
    {feature_smoke_calls_manager, 0, {}, {feature_smoke_device, 0}},
    {feature_smoke_calls_release, 1, {{feature_smoke_device, 0}}, {-1, 0}},
    {feature_smoke_calls_manager, 0, {}, {feature_smoke_device, 0}},
    {feature_smoke_calls_acquire, 1, {{feature_smoke_device, 0}}, {feature_smoke_device, 0}},
    {feature_smoke_calls_current, 1, {{feature_smoke_anim, 16}}, {-1, 101}},
    {feature_smoke_calls_current, 1, {{feature_smoke_anim, 81}}, {-1, 102}},
    {feature_smoke_calls_current, 1, {{feature_smoke_anim, 69}}, {-1, 103}},
    {feature_smoke_calls_current, 1, {{feature_smoke_anim, 4}}, {-1, 104}},
    {feature_smoke_calls_draw,
     6,
     {{-1, 101}, {-1, 3}, {-1, 5}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {feature_smoke_calls_draw,
     6,
     {{-1, 102}, {-1, 3}, {-1, 5}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {feature_smoke_calls_draw,
     6,
     {{-1, 104}, {-1, 3}, {-1, 5}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {feature_smoke_calls_draw,
     6,
     {{-1, 103}, {-1, 3}, {-1, 5}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {feature_smoke_calls_manager, 0, {}, {feature_smoke_device, 0}},
    {feature_smoke_calls_acquire, 1, {{feature_smoke_device, 0}}, {feature_smoke_device, 0}},
    {feature_smoke_calls_state, 2, {{feature_smoke_device, 0}, {-1, 5}}, {-1, 0}},
    {feature_smoke_calls_effect, 1, {{feature_smoke_emitter, 0}}, {-1, 0}},
    {feature_smoke_calls_manager, 0, {}, {feature_smoke_device, 0}},
    {feature_smoke_calls_release, 1, {{feature_smoke_device, 0}}, {-1, 0}},
    {feature_smoke_calls_manager, 0, {}, {feature_smoke_device, 0}},
    {feature_smoke_calls_release, 1, {{feature_smoke_device, 0}}, {-1, 0}},
};
// End of reference cases hxjwsgygzh.

template <const auto& Calls>
struct PictureTrace {
    size_t index{};
    const size_t stop{};
    std::array<Frame, 203> frames{};
    const KingdomsGame* game{};
    std::optional<sim::map::CellPoint> placed{};        ///< the next picture's map place
    decltype(present::model::FeatureDraw::draw) draw{}; ///< checks a picture
    const Frame* shade{};                               ///< the shadow's picture
    oa_ref32 shadow_name{};
    int32_t elevation{};
    bool upright{};

    const auto& take(uint8_t which) {
        OA_CHECK(index < stop);
        const auto& call = std::span(Calls)[index++];
        OA_CHECK(call.called == which);
        return call;
    }

    static PictureTrace& get(void* p) { return *static_cast<PictureTrace*>(p); }
};

// Reference cases, generated: set nngjvvyvtm, 6 cases. Do not edit by hand.
enum FeatureModelBuffer : int8_t {
    feature_model_game,
    feature_model_options,
    feature_model_graphics,
    feature_model_plots,
    feature_model_type,
    feature_model_anim,
    feature_model_device,
    feature_model_table,
    feature_model_actor,
    feature_model_kind,
    feature_model_mesh
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FeatureModelRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FeatureModelCase {
    const char* name{};
    FeatureModelRef origin{};
    int32_t x{};
    int32_t z{};
    int32_t game_vx{};
    int32_t game_vy{};
    FeatureModelRef game_types{};
    uint32_t game_width{};
    FeatureModelRef game_anim{};
    FeatureModelRef game_unit{};
    FeatureModelRef options_graphics{};
    uint8_t graphics_shadows{};
    uint8_t plots_h0{};
    uint8_t plots_h1{};
    uint8_t plots_h2{};
    uint8_t plots_h3{};
    uint8_t plots_bits{};
    int16_t type_width{};
    int16_t type_depth{};
    uint32_t type_body{};
    uint32_t type_shade{};
    uint32_t type_bits{};
    uint32_t type_rock{};
    uint32_t type_ice{};
    uint8_t anim_shadow{};
    uint32_t anim_front{};
    uint32_t anim_back{};
    FeatureModelRef anim_mesh{};
    int32_t anim_px{};
    int32_t anim_py{};
    int32_t anim_pz{};
    uint16_t anim_rx{};
    uint16_t anim_ry{};
    uint16_t anim_rz{};
    uint8_t anim_mode{};
    uint8_t anim_blend{};
    uint32_t anim_scale{};
    uint32_t anim_sink{};
    FeatureModelRef device_methods{};
    uint32_t table_state{};
    FeatureModelRef actor_kind{};
    uint32_t actor_flags{};
    uint32_t kind_traits{};
    FeatureModelRef match{};
    FeatureModelRef settings{};
    /// Index into feature_model_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into feature_model_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FeatureModelCase feature_model_cases[] = {
    {"feature0",
     {feature_model_plots, 0},
     18,
     23,
     301,
     367,
     {feature_model_type, 0},
     3u,
     {feature_model_anim, 0},
     {feature_model_actor, 0},
     {feature_model_graphics, 0},
     1u,
     0u,
     3u,
     45u,
     113u,
     8u,
     2,
     3,
     11u,
     13u,
     0u,
     27u,
     59u,
     4u,
     9u,
     17u,
     {feature_model_mesh, 0},
     12345,
     0,
     890123,
     65432u,
     897u,
     42u,
     0u,
     0u,
     1065353216u,
     0u,
     {feature_model_table, 0},
     8538384u,
     {feature_model_kind, 0},
     301990660u,
     1342177328u,
     {feature_model_game, 0},
     {feature_model_options, 0},
     0,
     22,
     0,
     5},
    {"feature1",
     {feature_model_plots, 0},
     18,
     23,
     301,
     367,
     {feature_model_type, 0},
     3u,
     {feature_model_anim, 0},
     {feature_model_actor, 0},
     {feature_model_graphics, 0},
     1u,
     0u,
     3u,
     45u,
     113u,
     8u,
     2,
     3,
     11u,
     13u,
     8192u,
     28u,
     60u,
     4u,
     9u,
     17u,
     {feature_model_mesh, 0},
     12346,
     -67,
     890123,
     65432u,
     897u,
     43u,
     1u,
     0u,
     1065352960u,
     1u,
     {feature_model_table, 0},
     8538384u,
     {feature_model_kind, 0},
     301990660u,
     1342177328u,
     {feature_model_game, 0},
     {feature_model_options, 0},
     22,
     28,
     5,
     5},
    {"feature2",
     {feature_model_plots, 0},
     18,
     23,
     301,
     367,
     {feature_model_type, 0},
     3u,
     {feature_model_anim, 0},
     {feature_model_actor, 0},
     {feature_model_graphics, 0},
     1u,
     0u,
     3u,
     45u,
     113u,
     8u,
     2,
     3,
     11u,
     13u,
     16384u,
     29u,
     61u,
     4u,
     9u,
     17u,
     {feature_model_mesh, 0},
     12347,
     -134,
     890123,
     65432u,
     897u,
     44u,
     0u,
     1u,
     1065352704u,
     0u,
     {feature_model_table, 0},
     8538384u,
     {feature_model_kind, 0},
     301990660u,
     1342177328u,
     {feature_model_game, 0},
     {feature_model_options, 0},
     50,
     27,
     10,
     5},
    {"feature3",
     {feature_model_plots, 0},
     18,
     23,
     301,
     367,
     {feature_model_type, 0},
     3u,
     {feature_model_anim, 0},
     {feature_model_actor, 0},
     {feature_model_graphics, 0},
     1u,
     0u,
     3u,
     45u,
     113u,
     8u,
     2,
     3,
     11u,
     13u,
     32768u,
     30u,
     62u,
     4u,
     9u,
     17u,
     {feature_model_mesh, 0},
     12348,
     -201,
     890123,
     65432u,
     897u,
     45u,
     1u,
     1u,
     1065352448u,
     1u,
     {feature_model_table, 0},
     8538384u,
     {feature_model_kind, 0},
     301990660u,
     1342177328u,
     {feature_model_game, 0},
     {feature_model_options, 0},
     77,
     29,
     15,
     5},
    {"feature4",
     {feature_model_plots, 0},
     18,
     23,
     301,
     367,
     {feature_model_type, 0},
     3u,
     {feature_model_anim, 0},
     {feature_model_actor, 0},
     {feature_model_graphics, 0},
     1u,
     0u,
     3u,
     45u,
     113u,
     8u,
     2,
     3,
     11u,
     13u,
     262144u,
     31u,
     63u,
     4u,
     9u,
     17u,
     {feature_model_mesh, 0},
     12349,
     -268,
     890123,
     65432u,
     897u,
     46u,
     0u,
     2u,
     1065352192u,
     0u,
     {feature_model_table, 0},
     8538384u,
     {feature_model_kind, 0},
     301990660u,
     1342177328u,
     {feature_model_game, 0},
     {feature_model_options, 0},
     106,
     29,
     20,
     5},
    {"feature5",
     {feature_model_plots, 0},
     18,
     23,
     301,
     367,
     {feature_model_type, 0},
     3u,
     {feature_model_anim, 0},
     {feature_model_actor, 0},
     {feature_model_graphics, 0},
     1u,
     0u,
     3u,
     45u,
     113u,
     8u,
     2,
     3,
     11u,
     13u,
     319488u,
     32u,
     64u,
     4u,
     9u,
     17u,
     {feature_model_mesh, 0},
     12350,
     -335,
     890123,
     65432u,
     897u,
     47u,
     1u,
     2u,
     1065351936u,
     1u,
     {feature_model_table, 0},
     8538384u,
     {feature_model_kind, 0},
     301990660u,
     1342177328u,
     {feature_model_game, 0},
     {feature_model_options, 0},
     135,
     30,
     25,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FeatureModelChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FeatureModelChange feature_model_changes[] = {
    {feature_model_actor, 104, 0x39}, {feature_model_actor, 105, 0x30},
    {feature_model_actor, 112, 0x0b}, {feature_model_actor, 113, 0x95},
    {feature_model_actor, 114, 0x0d}, {feature_model_actor, 124, 0x98},
    {feature_model_actor, 125, 0xff}, {feature_model_actor, 126, 0x81},
    {feature_model_actor, 127, 0x03}, {feature_model_actor, 128, 0x2a},
    {feature_model_actor, 193, 0xbd}, {feature_model_actor, 194, 0x01},
    {feature_model_actor, 195, 0x38}, {feature_model_actor, 307, 0x10},
    {feature_model_kind, 611, 0x10},  {feature_model_mesh, 13, 0xb8},
    {feature_model_mesh, 14, 0x01},   {feature_model_mesh, 15, 0x38},
    {feature_model_mesh, 26, 0x80},   {feature_model_mesh, 27, 0x3f},
    {feature_model_mesh, 28, 0x1b},   {feature_model_mesh, 32, 0x3b},
    {feature_model_actor, 104, 0x3a}, {feature_model_actor, 105, 0x30},
    {feature_model_actor, 108, 0xbd}, {feature_model_actor, 109, 0xff},
    {feature_model_actor, 110, 0xff}, {feature_model_actor, 111, 0xff},
    {feature_model_actor, 112, 0x0b}, {feature_model_actor, 113, 0x95},
    {feature_model_actor, 114, 0x0d}, {feature_model_actor, 124, 0x98},
    {feature_model_actor, 125, 0xff}, {feature_model_actor, 126, 0x81},
    {feature_model_actor, 127, 0x03}, {feature_model_actor, 128, 0x2b},
    {feature_model_actor, 193, 0xbd}, {feature_model_actor, 194, 0x01},
    {feature_model_actor, 195, 0x38}, {feature_model_actor, 307, 0x10},
    {feature_model_mesh, 13, 0xb8},   {feature_model_mesh, 14, 0x01},
    {feature_model_mesh, 15, 0x38},   {feature_model_mesh, 17, 0x01},
    {feature_model_mesh, 19, 0x01},   {feature_model_mesh, 25, 0xff},
    {feature_model_mesh, 26, 0x7f},   {feature_model_mesh, 27, 0x3f},
    {feature_model_mesh, 28, 0x1c},   {feature_model_mesh, 32, 0x3c},
    {feature_model_actor, 104, 0x3b}, {feature_model_actor, 105, 0x30},
    {feature_model_actor, 108, 0x7a}, {feature_model_actor, 109, 0xff},
    {feature_model_actor, 110, 0xff}, {feature_model_actor, 111, 0xff},
    {feature_model_actor, 112, 0x0b}, {feature_model_actor, 113, 0x95},
    {feature_model_actor, 114, 0x0d}, {feature_model_actor, 124, 0x98},
    {feature_model_actor, 125, 0xff}, {feature_model_actor, 126, 0x81},
    {feature_model_actor, 127, 0x03}, {feature_model_actor, 128, 0x2c},
    {feature_model_actor, 193, 0xbd}, {feature_model_actor, 194, 0x01},
    {feature_model_actor, 195, 0x38}, {feature_model_kind, 611, 0x10},
    {feature_model_mesh, 13, 0xb8},   {feature_model_mesh, 14, 0x01},
    {feature_model_mesh, 15, 0x38},   {feature_model_mesh, 18, 0x01},
    {feature_model_mesh, 25, 0xfe},   {feature_model_mesh, 26, 0x7f},
    {feature_model_mesh, 27, 0x3f},   {feature_model_mesh, 28, 0x1d},
    {feature_model_mesh, 32, 0x3d},   {feature_model_actor, 104, 0x3c},
    {feature_model_actor, 105, 0x30}, {feature_model_actor, 108, 0x37},
    {feature_model_actor, 109, 0xff}, {feature_model_actor, 110, 0xff},
    {feature_model_actor, 111, 0xff}, {feature_model_actor, 112, 0x0b},
    {feature_model_actor, 113, 0x95}, {feature_model_actor, 114, 0x0d},
    {feature_model_actor, 124, 0x98}, {feature_model_actor, 125, 0xff},
    {feature_model_actor, 126, 0x81}, {feature_model_actor, 127, 0x03},
    {feature_model_actor, 128, 0x2d}, {feature_model_actor, 193, 0xbd},
    {feature_model_actor, 194, 0x01}, {feature_model_actor, 195, 0x38},
    {feature_model_actor, 307, 0x10}, {feature_model_mesh, 13, 0xb8},
    {feature_model_mesh, 14, 0x01},   {feature_model_mesh, 15, 0x38},
    {feature_model_mesh, 18, 0x01},   {feature_model_mesh, 19, 0x01},
    {feature_model_mesh, 20, 0x01},   {feature_model_mesh, 25, 0xfd},
    {feature_model_mesh, 26, 0x7f},   {feature_model_mesh, 27, 0x3f},
    {feature_model_mesh, 28, 0x1e},   {feature_model_mesh, 32, 0x3e},
    {feature_model_actor, 104, 0x3d}, {feature_model_actor, 105, 0x30},
    {feature_model_actor, 108, 0xf4}, {feature_model_actor, 109, 0xfe},
    {feature_model_actor, 110, 0xff}, {feature_model_actor, 111, 0xff},
    {feature_model_actor, 112, 0x0b}, {feature_model_actor, 113, 0x95},
    {feature_model_actor, 114, 0x0d}, {feature_model_actor, 124, 0x98},
    {feature_model_actor, 125, 0xff}, {feature_model_actor, 126, 0x81},
    {feature_model_actor, 127, 0x03}, {feature_model_actor, 128, 0x2e},
    {feature_model_actor, 193, 0xbd}, {feature_model_actor, 194, 0x01},
    {feature_model_actor, 195, 0x38}, {feature_model_actor, 307, 0x10},
    {feature_model_kind, 611, 0x10},  {feature_model_mesh, 13, 0xb8},
    {feature_model_mesh, 14, 0x01},   {feature_model_mesh, 15, 0x38},
    {feature_model_mesh, 18, 0x02},   {feature_model_mesh, 22, 0x01},
    {feature_model_mesh, 25, 0xfc},   {feature_model_mesh, 26, 0x7f},
    {feature_model_mesh, 27, 0x3f},   {feature_model_mesh, 28, 0x1f},
    {feature_model_mesh, 32, 0x3f},   {feature_model_actor, 104, 0x3e},
    {feature_model_actor, 105, 0x30}, {feature_model_actor, 108, 0xb1},
    {feature_model_actor, 109, 0xfe}, {feature_model_actor, 110, 0xff},
    {feature_model_actor, 111, 0xff}, {feature_model_actor, 112, 0x0b},
    {feature_model_actor, 113, 0x95}, {feature_model_actor, 114, 0x0d},
    {feature_model_actor, 124, 0x98}, {feature_model_actor, 125, 0xff},
    {feature_model_actor, 126, 0x81}, {feature_model_actor, 127, 0x03},
    {feature_model_actor, 128, 0x2f}, {feature_model_actor, 193, 0xbd},
    {feature_model_actor, 194, 0x01}, {feature_model_actor, 195, 0x38},
    {feature_model_mesh, 13, 0xb8},   {feature_model_mesh, 14, 0x01},
    {feature_model_mesh, 15, 0x38},   {feature_model_mesh, 17, 0x01},
    {feature_model_mesh, 18, 0x02},   {feature_model_mesh, 19, 0x01},
    {feature_model_mesh, 20, 0x01},   {feature_model_mesh, 22, 0x01},
    {feature_model_mesh, 25, 0xfb},   {feature_model_mesh, 26, 0x7f},
    {feature_model_mesh, 27, 0x3f},   {feature_model_mesh, 28, 0x20},
    {feature_model_mesh, 32, 0x40},
};

enum FeatureModelCalled : uint8_t {
    feature_model_calls_manager,
    feature_model_calls_acquire,
    feature_model_calls_release,
    feature_model_calls_current,
    feature_model_calls_first,
    feature_model_calls_draw,
    feature_model_calls_state,
    feature_model_calls_submit
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FeatureModelCall {
    FeatureModelCalled called{};
    uint8_t argument_count{};
    FeatureModelRef arguments[1]{};
    FeatureModelRef result{};
};

inline constexpr FeatureModelCall feature_model_calls[] = {
    {feature_model_calls_manager, 0, {}, {feature_model_device, 0}},
    {feature_model_calls_acquire, 1, {{feature_model_device, 0}}, {feature_model_device, 0}},
    {feature_model_calls_submit, 1, {{feature_model_actor, 0}}, {-1, 0}},
    {feature_model_calls_manager, 0, {}, {feature_model_device, 0}},
    {feature_model_calls_release, 1, {{feature_model_device, 0}}, {-1, 0}},
    {feature_model_calls_manager, 0, {}, {feature_model_device, 0}},
    {feature_model_calls_acquire, 1, {{feature_model_device, 0}}, {feature_model_device, 0}},
    {feature_model_calls_submit, 1, {{feature_model_actor, 0}}, {-1, 0}},
    {feature_model_calls_manager, 0, {}, {feature_model_device, 0}},
    {feature_model_calls_release, 1, {{feature_model_device, 0}}, {-1, 0}},
    {feature_model_calls_manager, 0, {}, {feature_model_device, 0}},
    {feature_model_calls_acquire, 1, {{feature_model_device, 0}}, {feature_model_device, 0}},
    {feature_model_calls_submit, 1, {{feature_model_actor, 0}}, {-1, 0}},
    {feature_model_calls_manager, 0, {}, {feature_model_device, 0}},
    {feature_model_calls_release, 1, {{feature_model_device, 0}}, {-1, 0}},
    {feature_model_calls_manager, 0, {}, {feature_model_device, 0}},
    {feature_model_calls_acquire, 1, {{feature_model_device, 0}}, {feature_model_device, 0}},
    {feature_model_calls_submit, 1, {{feature_model_actor, 0}}, {-1, 0}},
    {feature_model_calls_manager, 0, {}, {feature_model_device, 0}},
    {feature_model_calls_release, 1, {{feature_model_device, 0}}, {-1, 0}},
    {feature_model_calls_manager, 0, {}, {feature_model_device, 0}},
    {feature_model_calls_acquire, 1, {{feature_model_device, 0}}, {feature_model_device, 0}},
    {feature_model_calls_submit, 1, {{feature_model_actor, 0}}, {-1, 0}},
    {feature_model_calls_manager, 0, {}, {feature_model_device, 0}},
    {feature_model_calls_release, 1, {{feature_model_device, 0}}, {-1, 0}},
    {feature_model_calls_manager, 0, {}, {feature_model_device, 0}},
    {feature_model_calls_acquire, 1, {{feature_model_device, 0}}, {feature_model_device, 0}},
    {feature_model_calls_submit, 1, {{feature_model_actor, 0}}, {-1, 0}},
    {feature_model_calls_manager, 0, {}, {feature_model_device, 0}},
    {feature_model_calls_release, 1, {{feature_model_device, 0}}, {-1, 0}},
};
// End of reference cases nngjvvyvtm.

/// Draws a case's feature, whose pictures must be the recorded ones.
/// @param stands it has a height, and is drawn for a view from another side
template <typename Case>
void check(const Case& c, bool stands = false) {
    auto game = std::make_unique<KingdomsGame>();
    game->view_x = c.game_vx;
    game->view_y = c.game_vy;
    game->map_tiles_x = static_cast<int32_t>(c.game_width);
    std::array<sim::map::MapPlot, 6> cells{};
    auto& origin = cells[0];
    origin.height = c.plots_h0;
    cells[1].height = c.plots_h1;
    cells[c.game_width].height = c.plots_h2;
    cells[c.game_width + 1].height = c.plots_h3;
    origin.marks = static_cast<uint16_t>(c.plots_bits << 8);
    KingdomsFeature type{};
    type.footprint_x = static_cast<uint16_t>(c.type_width);
    type.footprint_z = static_cast<uint16_t>(c.type_depth);
    type.flags = c.type_bits;
    type.seq_name = c.type_body;
    type.seq_name_shadow = c.type_shade;
    type.animation_cursor.frame = offsetof(KingdomsFeature, animation_cursor);
    type.shadow_cursor.frame = offsetof(KingdomsFeature, shadow_cursor);
    using sim::features::FeatureAnimation;
    FeatureAnimation live{};
    live.allow = c.anim_shadow;
    live.front_flame.sequence = c.anim_front;
    live.back_flame.sequence = c.anim_back;
    live.front_flame.frame = offsetof(FeatureAnimation, front_flame);
    live.back_flame.frame = offsetof(FeatureAnimation, back_flame);
    if constexpr (requires { c.anim_mesh; }) {
        struct Capture {
            KingdomsUnit unit{};
            KingdomsUnitDef def{};
            KingdomsModelObject object{};
            size_t call{};

            void take(FeatureModelCalled expected) {
                OA_CHECK(feature_model_calls[call++].called == expected);
            }
        } capture;

        capture.call = c.first_call;
        capture.unit.flags = c.actor_flags;
        capture.def.trait_flags = c.kind_traits;
        type.stone = c.type_rock;
        type.frozen = c.type_ice;
        game->feature_unit = static_cast<oa_ref32>(c.game_unit.buffer);
        live.model = static_cast<oa_ref32>(c.anim_mesh.buffer);
        live.phase = c.anim_blend;
        live.state = c.anim_mode;
        live.scale = std::bit_cast<float>(c.anim_scale);
        live.sink_ticks = c.anim_sink;
        live.pos_x = c.anim_px;
        live.pos_y = c.anim_py;
        live.pos_z = c.anim_pz;
        live.angle_xy = static_cast<int16_t>(c.anim_rx);
        live.angle_xz = static_cast<int16_t>(c.anim_ry);
        live.angle_yz = static_cast<int16_t>(c.anim_rz);
        auto expected = capture;
        for (auto change :
             std::span(feature_model_changes).subspan(c.first_change, c.change_count)) {
            auto apply = [&](auto& value) {
                OA_CHECK(change.offset < sizeof(value));
                if (change.offset < sizeof(value))
                    reinterpret_cast<uint8_t*>(&value)[change.offset] = change.value;
            };
            switch (change.buffer) {
            case feature_model_actor:
                apply(expected.unit);
                break;
            case feature_model_kind:
                apply(expected.def);
                break;
            case feature_model_mesh:
                apply(expected.object);
                break;
            default:
                OA_CHECK(false);
                break;
            }
        }
        // Compare references by their buffer ordinals rather than their storage addresses.
        OA_CHECK(expected.unit.script_machine && expected.object.unit);
        expected.unit.script_machine = live.model;
        expected.object.unit = game->feature_unit;
        present::model::FeatureDraw h{&capture, c.graphics_shadows != 0};
        h.acquire = [](void* p) -> oa_ref32 {
            auto& log = *static_cast<Capture*>(p);
            log.take(feature_model_calls_manager);
            log.take(feature_model_calls_acquire);
            return feature_model_device;
        };
        h.release = [](void* p) {
            auto& log = *static_cast<Capture*>(p);
            log.take(feature_model_calls_manager);
            log.take(feature_model_calls_release);
        };
        h.model = [](void* p, oa_ref32 ref) -> present::model::FeatureModel {
            auto& log = *static_cast<Capture*>(p);
            OA_CHECK(ref == feature_model_mesh);
            return {log.unit, log.def, log.object};
        };
        h.submit = [](void* p, const KingdomsUnit& u) {
            auto& log = *static_cast<Capture*>(p);
            OA_CHECK(&u == &log.unit);
            OA_CHECK(feature_model_calls[log.call].arguments[0].buffer == feature_model_actor);
            log.take(feature_model_calls_submit);
        };
        present::model::render_draw_map_feature(*game, cells, type, {&live, 1}, c.x, c.z, h);
        OA_CHECK(capture.call == c.first_call + c.call_count);
        OA_CHECK(!std::memcmp(&capture.unit, &expected.unit, sizeof(capture.unit)));
        OA_CHECK(!std::memcmp(&capture.def, &expected.def, sizeof(capture.def)));
        OA_CHECK(!std::memcmp(&capture.object, &expected.object, sizeof(capture.object)));
        return;
    }
    for (const auto offset :
         {offsetof(FeatureAnimation, model), offsetof(FeatureAnimation, pos_z)}) {
        KingdomsFeatureCursor cursor{};
        cursor.frame = static_cast<uint16_t>(offset);
        sim::features::set_picture_cursor(live, offset, cursor);
    }
    using Draws = std::conditional_t<requires {
        c.anim_effect;
    }, PictureTrace<feature_smoke_calls>, PictureTrace<draw_map_feature_calls>>;
    Draws trace{c.first_call, c.first_call + c.call_count};
    trace.game = &*game;
    present::model::FeatureDraw h{&trace, c.graphics_shadows != 0};
    h.place = [](void* p, const sim::map::CellPoint& point) { Draws::get(p).placed = point; };
    if constexpr (requires { c.anim_effect; }) {
        live.effect = static_cast<oa_ref32>(c.anim_effect.buffer);
        h.effect = [](void* p, oa_ref32 link) {
            const auto& call = Draws::get(p).take(feature_smoke_calls_effect);
            OA_CHECK(link == static_cast<oa_ref32>(call.arguments[0].buffer));
        };
    }
    h.acquire = [](void* p) -> oa_ref32 {
        auto& log = Draws::get(p);
        log.take(draw_map_feature_calls_manager);
        return static_cast<oa_ref32>(log.take(draw_map_feature_calls_acquire).result.buffer);
    };
    h.release = [](void* p) {
        auto& log = Draws::get(p);
        log.take(draw_map_feature_calls_manager);
        log.take(draw_map_feature_calls_release);
    };
    h.state = [](void* p, oa_ref32 device, int32_t state) {
        const auto& call = Draws::get(p).take(draw_map_feature_calls_state);
        OA_CHECK(device == static_cast<oa_ref32>(call.arguments[0].buffer));
        OA_CHECK(state == call.arguments[1].offset);
    };
    h.current = [](void* p, const KingdomsFeatureCursor& cursor) -> const Frame* {
        auto& log = Draws::get(p);
        const auto& call = log.take(draw_map_feature_calls_current);
        OA_CHECK(cursor.frame == call.arguments[0].offset);
        const auto* frame = &log.frames.at(static_cast<size_t>(call.result.offset));
        if (cursor.frame == offsetof(KingdomsFeature, shadow_cursor) ||
            cursor.frame == offsetof(FeatureAnimation, pos_z))
            log.shade = frame;
        return frame;
    };
    h.first = [](void* p, oa_ref32 link) -> const Frame* {
        auto& log = Draws::get(p);
        const auto& call = log.take(draw_map_feature_calls_first);
        OA_CHECK(link == call.arguments[0].offset && call.arguments[1].offset == 0);
        const auto* frame = &log.frames.at(static_cast<size_t>(call.result.offset));
        if (link == log.shadow_name)
            log.shade = frame;
        return frame;
    };
    h.draw = [](void* p,
                const Frame* frame,
                int32_t x,
                int32_t y,
                uint8_t shade,
                int32_t fade,
                uint32_t alpha) {
        auto& log = Draws::get(p);
        const auto& call = log.take(draw_map_feature_calls_draw);
        const auto& args = call.arguments;
        OA_CHECK(frame - log.frames.data() == args[0].offset);
        OA_CHECK(x == static_cast<int32_t>(args[1].offset));
        OA_CHECK(y == static_cast<int32_t>(args[2].offset));
        // The picture is drawn where its place on the map shows.
        OA_CHECK(log.placed.has_value() != log.upright);
        if (log.placed) {
            const auto& at = *log.placed;
            OA_CHECK((at.x >> 16) - log.game->view_x == x);
            OA_CHECK((at.z >> 16) - (at.y >> 17) - log.game->view_y == y);
        }
        OA_CHECK(shade == static_cast<uint8_t>(args[3].offset));
        OA_CHECK(fade == args[4].offset && alpha == args[5].offset);
    };
    if (stands) {
        // All its pictures stand together, and only its shadow lies.
        type.height = 40;
        h.standing = [](void* p, const present::model::StandingPicture& picture) {
            auto& log = Draws::get(p);
            OA_CHECK(!log.placed);
            log.draw(
                p, picture.frame, picture.x, picture.y, picture.blend, picture.mode, picture.alpha
            );
            OA_CHECK(picture.elevation == log.elevation);
            OA_CHECK(picture.shadow == (picture.frame == log.shade));
        };
        trace.upright = !(type.flags & OA_KINGDOMS_FEATURE_ANIM_TRANS);
        trace.draw = h.draw;
        trace.shadow_name = c.type_shade;
        trace.elevation = (c.plots_h0 + c.plots_h1 + c.plots_h2 + c.plots_h3) >> 3 << 1;
    }
    present::model::render_draw_map_feature(*game, cells, type, {&live, 1}, c.x, c.z, h);
    OA_CHECK(trace.index == trace.stop);
}
} // namespace

int main() {
    for (const auto& c : feature_model_cases)
        check(c);
    for (const bool stands : {false, true}) {
        for (const auto& c : feature_smoke_cases)
            check(c, stands);
        for (const auto& c : draw_map_feature_cases)
            check(c, stands);
    }
    return oa::test::check_exit_status();
}
