// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Radar surfaces, player logo geometry and timing display calls.
#include "oa/kingdoms/ui/hud.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <string>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::hud;
using namespace oa::kingdoms::present::core;

// Reference cases, generated: set twzzssxgjr, 12 cases. Do not edit by hand.
enum LayerBuffer : int8_t {
    layer_panel,
    layer_game,
    layer_source,
    layer_image,
    layer_tile,
    layer_device,
    layer_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LayerRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LayerCase {
    LayerRef self{};
    LayerRef picture{};
    int32_t surface{};
    int32_t panel_x{};
    int32_t panel_y{};
    int32_t panel_width{};
    int32_t panel_height{};
    int32_t panel_tw{};
    int32_t panel_th{};
    LayerRef game_tile{};
    LayerRef source_data{};
    uint8_t image_pixels[48]{};
    LayerRef match_ref{};
    /// Index into layer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into layer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LayerCase layer_cases[] = {
    {{layer_panel, 0},
     {layer_source, 0},
     49,
     -9,
     3,
     3,
     2,
     4,
     3,
     {layer_tile, 0},
     {layer_image, 0},
     {1u,  2u,  3u,  4u,  5u,  6u,  7u,  8u,  9u,  10u, 11u, 12u, 13u, 14u, 15u, 16u,
      17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u,
      33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u},
     {layer_game, 0},
     0,
     0,
     0,
     5},
    {{layer_panel, 0},
     {layer_source, 0},
     49,
     10,
     -3,
     4,
     3,
     4,
     3,
     {layer_tile, 0},
     {layer_image, 0},
     {1u,  2u,  3u,  4u,  5u,  6u,  7u,  8u,  9u,  10u, 11u, 12u, 13u, 14u, 15u, 16u,
      17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u,
      33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u},
     {layer_game, 0},
     0,
     0,
     5,
     5},
    {{layer_panel, 0},
     {layer_source, 0},
     49,
     17,
     -5,
     7,
     5,
     4,
     3,
     {layer_tile, 0},
     {layer_image, 0},
     {1u,  2u,  3u,  4u,  5u,  6u,  7u,  8u,  9u,  10u, 11u, 12u, 13u, 14u, 15u, 16u,
      17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u,
      33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u},
     {layer_game, 0},
     0,
     12,
     10,
     12},
    {{layer_panel, 0},
     {layer_source, 0},
     49,
     2,
     5,
     2,
     4,
     3,
     3,
     {layer_tile, 0},
     {layer_image, 0},
     {1u,  2u,  3u,  4u,  5u,  6u,  7u,  8u,  9u,  10u, 11u, 12u, 13u, 14u, 15u, 16u,
      17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u,
      33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u},
     {layer_game, 0},
     12,
     6,
     22,
     8},
    {{layer_panel, 0},
     {layer_source, 0},
     49,
     1,
     2,
     6,
     2,
     3,
     2,
     {layer_tile, 0},
     {layer_image, 0},
     {1u,  2u,  3u,  4u,  5u,  6u,  7u,  8u,  9u,  10u, 11u, 12u, 13u, 14u, 15u, 16u,
      17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u,
      33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u},
     {layer_game, 0},
     18,
     6,
     30,
     8},
    {{layer_panel, 0},
     {layer_source, 0},
     49,
     16777217,
     16777217,
     6,
     2,
     3,
     2,
     {layer_tile, 0},
     {layer_image, 0},
     {1u,  2u,  3u,  4u,  5u,  6u,  7u,  8u,  9u,  10u, 11u, 12u, 13u, 14u, 15u, 16u,
      17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u,
      33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u},
     {layer_game, 0},
     24,
     6,
     38,
     8},
    {{layer_panel, 0},
     {layer_source, 0},
     49,
     10,
     1,
     5,
     0,
     3,
     2,
     {layer_tile, 0},
     {layer_image, 0},
     {1u,  2u,  3u,  4u,  5u,  6u,  7u,  8u,  9u,  10u, 11u, 12u, 13u, 14u, 15u, 16u,
      17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u,
      33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u},
     {layer_game, 0},
     30,
     0,
     46,
     4},
    {{layer_panel, 0},
     {layer_source, 0},
     49,
     1,
     1,
     4,
     4,
     3,
     3,
     {layer_tile, 0},
     {layer_image, 0},
     {1u,  2u,  3u,  4u,  5u,  6u,  7u,  8u,  9u,  10u, 11u, 12u, 13u, 14u, 15u, 16u,
      17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u,
      33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u},
     {layer_game, 0},
     30,
     9,
     50,
     12},
    {{layer_panel, 0},
     {layer_source, 0},
     49,
     2,
     1,
     0,
     7,
     3,
     3,
     {layer_tile, 0},
     {layer_image, 0},
     {1u,  2u,  3u,  4u,  5u,  6u,  7u,  8u,  9u,  10u, 11u, 12u, 13u, 14u, 15u, 16u,
      17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u,
      33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u},
     {layer_game, 0},
     39,
     0,
     62,
     4},
    {{layer_panel, 0},
     {layer_source, 0},
     49,
     16777217,
     16777217,
     2,
     2,
     3,
     3,
     {layer_tile, 0},
     {layer_image, 0},
     {1u,  2u,  3u,  4u,  5u,  6u,  7u,  8u,  9u,  10u, 11u, 12u, 13u, 14u, 15u, 16u,
      17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u,
      33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u},
     {layer_game, 0},
     39,
     0,
     66,
     5},
    {{layer_panel, 0},
     {layer_source, 0},
     49,
     2147483647,
     2147483647,
     4,
     3,
     4,
     3,
     {layer_tile, 0},
     {layer_image, 0},
     {1u,  2u,  3u,  4u,  5u,  6u,  7u,  8u,  9u,  10u, 11u, 12u, 13u, 14u, 15u, 16u,
      17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u,
      33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u},
     {layer_game, 0},
     39,
     0,
     71,
     5},
    {{layer_panel, 0},
     {layer_source, 0},
     49,
     -9,
     3,
     2,
     2,
     1,
     1,
     {layer_tile, 0},
     {layer_image, 0},
     {1u,  2u,  3u,  4u,  5u,  6u,  7u,  8u,  9u,  10u, 11u, 12u, 13u, 14u, 15u, 16u,
      17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u,
      33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u},
     {layer_game, 0},
     39,
     1,
     76,
     12},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LayerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LayerChange layer_changes[] = {
    {layer_tile, 0, 0x1a}, {layer_tile, 1, 0x1b}, {layer_tile, 2, 0x1c},  {layer_tile, 3, 0x19},
    {layer_tile, 4, 0x21}, {layer_tile, 5, 0x22}, {layer_tile, 6, 0x23},  {layer_tile, 7, 0x20},
    {layer_tile, 8, 0x13}, {layer_tile, 9, 0x14}, {layer_tile, 10, 0x15}, {layer_tile, 11, 0x12},
    {layer_tile, 0, 0x07}, {layer_tile, 1, 0x08}, {layer_tile, 3, 0x03},  {layer_tile, 4, 0x04},
    {layer_tile, 6, 0x05}, {layer_tile, 7, 0x06}, {layer_tile, 0, 0x04},  {layer_tile, 1, 0x05},
    {layer_tile, 2, 0x06}, {layer_tile, 3, 0x0a}, {layer_tile, 4, 0x0b},  {layer_tile, 5, 0x0c},
    {layer_tile, 0, 0x04}, {layer_tile, 1, 0x05}, {layer_tile, 2, 0x06},  {layer_tile, 3, 0x0a},
    {layer_tile, 4, 0x0b}, {layer_tile, 5, 0x0c}, {layer_tile, 0, 0x10},  {layer_tile, 1, 0x0e},
    {layer_tile, 2, 0x0f}, {layer_tile, 3, 0x08}, {layer_tile, 4, 0x06},  {layer_tile, 5, 0x07},
    {layer_tile, 6, 0x0c}, {layer_tile, 7, 0x0a}, {layer_tile, 8, 0x0b},  {layer_tile, 0, 0x04},
};

enum LayerCalled : uint8_t {
    layer_calls_holder,
    layer_calls_acquire,
    layer_calls_leave,
    layer_calls_quad,
    layer_calls_refresh
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LayerCall {
    LayerCalled called{};
    uint8_t argument_count{};
    LayerRef arguments[3]{};
    LayerRef result{};
};

inline constexpr LayerCall layer_calls[] = {
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_acquire, 1, {{-1, 77}}, {layer_device, 0}},
    {layer_calls_quad, 3, {{layer_device, 0}, {-1, 49}, {-2, 0}}, {-1, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_leave, 1, {{-1, 77}}, {-1, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_acquire, 1, {{-1, 77}}, {layer_device, 0}},
    {layer_calls_quad, 3, {{layer_device, 0}, {-1, 49}, {-2, 0}}, {-1, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_leave, 1, {{-1, 77}}, {-1, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_acquire, 1, {{-1, 77}}, {layer_device, 0}},
    {layer_calls_refresh, 2, {{layer_device, 0}, {-1, 49}}, {-1, 0}},
    {layer_calls_quad, 3, {{layer_device, 0}, {-1, 49}, {-2, 0}}, {-1, 0}},
    {layer_calls_refresh, 2, {{layer_device, 0}, {-1, 49}}, {-1, 0}},
    {layer_calls_quad, 3, {{layer_device, 0}, {-1, 49}, {-2, 0}}, {-1, 0}},
    {layer_calls_refresh, 2, {{layer_device, 0}, {-1, 49}}, {-1, 0}},
    {layer_calls_quad, 3, {{layer_device, 0}, {-1, 49}, {-2, 0}}, {-1, 0}},
    {layer_calls_refresh, 2, {{layer_device, 0}, {-1, 49}}, {-1, 0}},
    {layer_calls_quad, 3, {{layer_device, 0}, {-1, 49}, {-2, 0}}, {-1, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_leave, 1, {{-1, 77}}, {-1, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_acquire, 1, {{-1, 77}}, {layer_device, 0}},
    {layer_calls_refresh, 2, {{layer_device, 0}, {-1, 49}}, {-1, 0}},
    {layer_calls_quad, 3, {{layer_device, 0}, {-1, 49}, {-2, 0}}, {-1, 0}},
    {layer_calls_refresh, 2, {{layer_device, 0}, {-1, 49}}, {-1, 0}},
    {layer_calls_quad, 3, {{layer_device, 0}, {-1, 49}, {-2, 0}}, {-1, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_leave, 1, {{-1, 77}}, {-1, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_acquire, 1, {{-1, 77}}, {layer_device, 0}},
    {layer_calls_refresh, 2, {{layer_device, 0}, {-1, 49}}, {-1, 0}},
    {layer_calls_quad, 3, {{layer_device, 0}, {-1, 49}, {-2, 0}}, {-1, 0}},
    {layer_calls_refresh, 2, {{layer_device, 0}, {-1, 49}}, {-1, 0}},
    {layer_calls_quad, 3, {{layer_device, 0}, {-1, 49}, {-2, 0}}, {-1, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_leave, 1, {{-1, 77}}, {-1, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_acquire, 1, {{-1, 77}}, {layer_device, 0}},
    {layer_calls_refresh, 2, {{layer_device, 0}, {-1, 49}}, {-1, 0}},
    {layer_calls_quad, 3, {{layer_device, 0}, {-1, 49}, {-2, 0}}, {-1, 0}},
    {layer_calls_refresh, 2, {{layer_device, 0}, {-1, 49}}, {-1, 0}},
    {layer_calls_quad, 3, {{layer_device, 0}, {-1, 49}, {-2, 0}}, {-1, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_leave, 1, {{-1, 77}}, {-1, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_acquire, 1, {{-1, 77}}, {layer_device, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_leave, 1, {{-1, 77}}, {-1, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_acquire, 1, {{-1, 77}}, {layer_device, 0}},
    {layer_calls_refresh, 2, {{layer_device, 0}, {-1, 49}}, {-1, 0}},
    {layer_calls_quad, 3, {{layer_device, 0}, {-1, 49}, {-2, 0}}, {-1, 0}},
    {layer_calls_refresh, 2, {{layer_device, 0}, {-1, 49}}, {-1, 0}},
    {layer_calls_quad, 3, {{layer_device, 0}, {-1, 49}, {-2, 0}}, {-1, 0}},
    {layer_calls_refresh, 2, {{layer_device, 0}, {-1, 49}}, {-1, 0}},
    {layer_calls_quad, 3, {{layer_device, 0}, {-1, 49}, {-2, 0}}, {-1, 0}},
    {layer_calls_refresh, 2, {{layer_device, 0}, {-1, 49}}, {-1, 0}},
    {layer_calls_quad, 3, {{layer_device, 0}, {-1, 49}, {-2, 0}}, {-1, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_leave, 1, {{-1, 77}}, {-1, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_acquire, 1, {{-1, 77}}, {layer_device, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_leave, 1, {{-1, 77}}, {-1, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_acquire, 1, {{-1, 77}}, {layer_device, 0}},
    {layer_calls_quad, 3, {{layer_device, 0}, {-1, 49}, {-2, 0}}, {-1, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_leave, 1, {{-1, 77}}, {-1, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_acquire, 1, {{-1, 77}}, {layer_device, 0}},
    {layer_calls_quad, 3, {{layer_device, 0}, {-1, 49}, {-2, 0}}, {-1, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_leave, 1, {{-1, 77}}, {-1, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_acquire, 1, {{-1, 77}}, {layer_device, 0}},
    {layer_calls_refresh, 2, {{layer_device, 0}, {-1, 49}}, {-1, 0}},
    {layer_calls_quad, 3, {{layer_device, 0}, {-1, 49}, {-2, 0}}, {-1, 0}},
    {layer_calls_refresh, 2, {{layer_device, 0}, {-1, 49}}, {-1, 0}},
    {layer_calls_quad, 3, {{layer_device, 0}, {-1, 49}, {-2, 0}}, {-1, 0}},
    {layer_calls_refresh, 2, {{layer_device, 0}, {-1, 49}}, {-1, 0}},
    {layer_calls_quad, 3, {{layer_device, 0}, {-1, 49}, {-2, 0}}, {-1, 0}},
    {layer_calls_refresh, 2, {{layer_device, 0}, {-1, 49}}, {-1, 0}},
    {layer_calls_quad, 3, {{layer_device, 0}, {-1, 49}, {-2, 0}}, {-1, 0}},
    {layer_calls_holder, 0, {}, {-1, 77}},
    {layer_calls_leave, 1, {{-1, 77}}, {-1, 0}},
};

// End of reference cases twzzssxgjr.
// Reference cases, generated: set jkqjryrnny, 3 cases. Do not edit by hand.
enum FrameBuffer : int8_t { frame_panel, frame_game, frame_device, frame_methods };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FrameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FrameCase {
    FrameRef self{};
    int32_t panel_bounds[18]{};
    uint8_t panel_expanded{};
    int32_t panel_back{};
    int32_t panel_front{};
    int32_t game_surface{};
    int32_t game_texture{};
    FrameRef match_ref{};
    uint8_t small{};
    /// Index into frame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FrameCase frame_cases[] = {
    {{frame_panel, 0},
     {10, -5, 60, 42, 11, 3, 52, 39, 64, 64, 7, 8, 45, 25, 22, 9, 13, 17},
     0u,
     61,
     64,
     91,
     97,
     {frame_game, 0},
     0u,
     0,
     33},
    {{frame_panel, 0},
     {10, -5, 60, 42, 11, 3, 52, 39, 64, 64, 7, 8, 45, 25, 22, 9, 13, 17},
     1u,
     61,
     64,
     91,
     97,
     {frame_game, 0},
     1u,
     33,
     32},
    {{frame_panel, 0},
     {10, -5, 60, 42, 11, 3, 52, 39, 64, 64, 7, 8, 45, 25, 22, 9, 13, 17},
     0u,
     61,
     64,
     91,
     97,
     {frame_game, 0},
     0u,
     65,
     41},
};

enum FrameCalled : uint8_t {
    frame_calls_holder,
    frame_calls_acquire,
    frame_calls_leave,
    frame_calls_query,
    frame_calls_quad,
    frame_calls_state,
    frame_calls_primitive,
    frame_calls_stage,
    frame_calls_bind,
    frame_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FrameCall {
    FrameCalled called{};
    uint8_t argument_count{};
    FrameRef arguments[6]{};
    FrameRef result{};
};

inline constexpr FrameCall frame_calls[] = {
    {frame_calls_holder, 0, {}, {-1, 77}},
    {frame_calls_acquire, 1, {{-1, 77}}, {frame_device, 0}},
    {frame_calls_state, 2, {{frame_device, 0}, {-1, 4}}, {-1, 0}},
    {frame_calls_state, 2, {{frame_device, 0}, {-1, 7}}, {-1, 0}},
    {frame_calls_query, 2, {{frame_device, 0}, {-1, 4}}, {-1, 0}},
    {frame_calls_bind,
     6,
     {{frame_device, 0}, {-1, 2}, {-1, 2}, {-1, 2}, {-2, 0}, {-1, 0}},
     {-1, 101}},
    {frame_calls_query, 2, {{frame_device, 0}, {-1, 4}}, {-1, 0}},
    {frame_calls_quad, 3, {{frame_device, 0}, {-1, 101}, {-2, 0}}, {-1, 0}},
    {frame_calls_holder, 0, {}, {-1, 77}},
    {frame_calls_acquire, 1, {{-1, 77}}, {frame_device, 0}},
    {frame_calls_quad, 3, {{frame_device, 0}, {-1, 61}, {-2, 0}}, {-1, 0}},
    {frame_calls_holder, 0, {}, {-1, 77}},
    {frame_calls_leave, 1, {{-1, 77}}, {-1, 0}},
    {frame_calls_state, 2, {{frame_device, 0}, {-1, 8}}, {-1, 0}},
    {frame_calls_holder, 0, {}, {-1, 77}},
    {frame_calls_acquire, 1, {{-1, 77}}, {frame_device, 0}},
    {frame_calls_quad, 3, {{frame_device, 0}, {-1, 64}, {-2, 0}}, {-1, 0}},
    {frame_calls_holder, 0, {}, {-1, 77}},
    {frame_calls_leave, 1, {{-1, 77}}, {-1, 0}},
    {frame_calls_query, 2, {{frame_device, 0}, {-1, 4}}, {-1, 0}},
    {frame_calls_quad, 3, {{frame_device, 0}, {-1, 101}, {-2, 0}}, {-1, 0}},
    {frame_calls_query, 2, {{frame_device, 0}, {-1, 4}}, {-1, 0}},
    {frame_calls_quad, 3, {{frame_device, 0}, {-1, 101}, {-2, 0}}, {-1, 0}},
    {frame_calls_query, 2, {{frame_device, 0}, {-1, 4}}, {-1, 0}},
    {frame_calls_quad, 3, {{frame_device, 0}, {-1, 101}, {-2, 0}}, {-1, 0}},
    {frame_calls_query, 2, {{frame_device, 0}, {-1, 4}}, {-1, 0}},
    {frame_calls_quad, 3, {{frame_device, 0}, {-1, 101}, {-2, 0}}, {-1, 0}},
    {frame_calls_stage, 3, {{frame_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {frame_calls_primitive, 4, {{frame_device, 0}, {-1, 3}, {-2, 0}, {-1, 5}}, {-1, 0}},
    {frame_calls_query, 2, {{frame_device, 0}, {-1, 4}}, {-1, 0}},
    {frame_calls_release, 2, {{frame_device, 0}, {-2, 0}}, {-1, 0}},
    {frame_calls_holder, 0, {}, {-1, 77}},
    {frame_calls_leave, 1, {{-1, 77}}, {-1, 0}},
    {frame_calls_holder, 0, {}, {-1, 77}},
    {frame_calls_acquire, 1, {{-1, 77}}, {frame_device, 0}},
    {frame_calls_state, 2, {{frame_device, 0}, {-1, 4}}, {-1, 0}},
    {frame_calls_state, 2, {{frame_device, 0}, {-1, 7}}, {-1, 0}},
    {frame_calls_query, 2, {{frame_device, 0}, {-1, 4}}, {-1, 0}},
    {frame_calls_bind,
     6,
     {{frame_device, 0}, {-1, 2}, {-1, 1}, {-1, 1}, {-2, 0}, {-1, 0}},
     {-1, 101}},
    {frame_calls_quad, 3, {{frame_device, 0}, {-1, 91}, {-2, 0}}, {-1, 0}},
    {frame_calls_holder, 0, {}, {-1, 77}},
    {frame_calls_acquire, 1, {{-1, 77}}, {frame_device, 0}},
    {frame_calls_quad, 3, {{frame_device, 0}, {-1, 61}, {-2, 0}}, {-1, 0}},
    {frame_calls_holder, 0, {}, {-1, 77}},
    {frame_calls_leave, 1, {{-1, 77}}, {-1, 0}},
    {frame_calls_state, 2, {{frame_device, 0}, {-1, 8}}, {-1, 0}},
    {frame_calls_holder, 0, {}, {-1, 77}},
    {frame_calls_acquire, 1, {{-1, 77}}, {frame_device, 0}},
    {frame_calls_quad, 3, {{frame_device, 0}, {-1, 64}, {-2, 0}}, {-1, 0}},
    {frame_calls_holder, 0, {}, {-1, 77}},
    {frame_calls_leave, 1, {{-1, 77}}, {-1, 0}},
    {frame_calls_query, 2, {{frame_device, 0}, {-1, 4}}, {-1, 0}},
    {frame_calls_quad, 3, {{frame_device, 0}, {-1, 101}, {-2, 0}}, {-1, 0}},
    {frame_calls_query, 2, {{frame_device, 0}, {-1, 4}}, {-1, 0}},
    {frame_calls_quad, 3, {{frame_device, 0}, {-1, 101}, {-2, 0}}, {-1, 0}},
    {frame_calls_query, 2, {{frame_device, 0}, {-1, 4}}, {-1, 0}},
    {frame_calls_quad, 3, {{frame_device, 0}, {-1, 101}, {-2, 0}}, {-1, 0}},
    {frame_calls_query, 2, {{frame_device, 0}, {-1, 4}}, {-1, 0}},
    {frame_calls_quad, 3, {{frame_device, 0}, {-1, 101}, {-2, 0}}, {-1, 0}},
    {frame_calls_stage, 3, {{frame_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {frame_calls_primitive, 4, {{frame_device, 0}, {-1, 3}, {-2, 0}, {-1, 5}}, {-1, 0}},
    {frame_calls_query, 2, {{frame_device, 0}, {-1, 4}}, {-1, 0}},
    {frame_calls_release, 2, {{frame_device, 0}, {-2, 0}}, {-1, 0}},
    {frame_calls_holder, 0, {}, {-1, 77}},
    {frame_calls_leave, 1, {{-1, 77}}, {-1, 0}},
    {frame_calls_holder, 0, {}, {-1, 77}},
    {frame_calls_acquire, 1, {{-1, 77}}, {frame_device, 0}},
    {frame_calls_state, 2, {{frame_device, 0}, {-1, 4}}, {-1, 0}},
    {frame_calls_state, 2, {{frame_device, 0}, {-1, 7}}, {-1, 0}},
    {frame_calls_query, 2, {{frame_device, 0}, {-1, 4}}, {-1, 1}},
    {frame_calls_query, 2, {{frame_device, 0}, {-1, 4}}, {-1, 1}},
    {frame_calls_stage, 3, {{frame_device, 0}, {-1, 21}, {-1, 2}}, {-1, 0}},
    {frame_calls_stage, 3, {{frame_device, 0}, {-1, 1}, {-1, 97}}, {-1, 0}},
    {frame_calls_primitive, 4, {{frame_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {frame_calls_holder, 0, {}, {-1, 77}},
    {frame_calls_acquire, 1, {{-1, 77}}, {frame_device, 0}},
    {frame_calls_quad, 3, {{frame_device, 0}, {-1, 61}, {-2, 0}}, {-1, 0}},
    {frame_calls_holder, 0, {}, {-1, 77}},
    {frame_calls_leave, 1, {{-1, 77}}, {-1, 0}},
    {frame_calls_state, 2, {{frame_device, 0}, {-1, 8}}, {-1, 0}},
    {frame_calls_holder, 0, {}, {-1, 77}},
    {frame_calls_acquire, 1, {{-1, 77}}, {frame_device, 0}},
    {frame_calls_quad, 3, {{frame_device, 0}, {-1, 64}, {-2, 0}}, {-1, 0}},
    {frame_calls_holder, 0, {}, {-1, 77}},
    {frame_calls_leave, 1, {{-1, 77}}, {-1, 0}},
    {frame_calls_query, 2, {{frame_device, 0}, {-1, 4}}, {-1, 1}},
    {frame_calls_stage, 3, {{frame_device, 0}, {-1, 21}, {-1, 2}}, {-1, 0}},
    {frame_calls_stage, 3, {{frame_device, 0}, {-1, 1}, {-1, 97}}, {-1, 0}},
    {frame_calls_primitive, 4, {{frame_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {frame_calls_query, 2, {{frame_device, 0}, {-1, 4}}, {-1, 1}},
    {frame_calls_stage, 3, {{frame_device, 0}, {-1, 21}, {-1, 2}}, {-1, 0}},
    {frame_calls_stage, 3, {{frame_device, 0}, {-1, 1}, {-1, 97}}, {-1, 0}},
    {frame_calls_primitive, 4, {{frame_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {frame_calls_query, 2, {{frame_device, 0}, {-1, 4}}, {-1, 1}},
    {frame_calls_stage, 3, {{frame_device, 0}, {-1, 21}, {-1, 2}}, {-1, 0}},
    {frame_calls_stage, 3, {{frame_device, 0}, {-1, 1}, {-1, 97}}, {-1, 0}},
    {frame_calls_primitive, 4, {{frame_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {frame_calls_query, 2, {{frame_device, 0}, {-1, 4}}, {-1, 1}},
    {frame_calls_stage, 3, {{frame_device, 0}, {-1, 21}, {-1, 2}}, {-1, 0}},
    {frame_calls_stage, 3, {{frame_device, 0}, {-1, 1}, {-1, 97}}, {-1, 0}},
    {frame_calls_primitive, 4, {{frame_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {frame_calls_stage, 3, {{frame_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {frame_calls_primitive, 4, {{frame_device, 0}, {-1, 3}, {-2, 0}, {-1, 5}}, {-1, 0}},
    {frame_calls_query, 2, {{frame_device, 0}, {-1, 4}}, {-1, 1}},
    {frame_calls_holder, 0, {}, {-1, 77}},
    {frame_calls_leave, 1, {{-1, 77}}, {-1, 0}},
};

// End of reference cases jkqjryrnny.
// Reference cases, generated: set rtqwhmrrwn, 2 cases. Do not edit by hand.
enum LogoBuffer : int8_t {
    logo_seat,
    logo_info,
    logo_game,
    logo_picture,
    logo_handle,
    logo_device,
    logo_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LogoRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LogoCase {
    LogoRef player{};
    int32_t x{};
    int32_t y{};
    LogoRef seat_info{};
    uint8_t info_side{};
    uint8_t info_colour{};
    int32_t game_sequence{};
    uint16_t picture_width{};
    uint16_t picture_height{};
    int16_t picture_ox{};
    int16_t picture_oy{};
    LogoRef picture_data{};
    int32_t handle_texture{};
    LogoRef match_ref{};
    /// Index into logo_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LogoCase logo_cases[] = {
    {{logo_seat, 0},
     22,
     31,
     {logo_info, 0},
     3u,
     7u,
     43,
     9u,
     16u,
     -5,
     7,
     {logo_handle, 0},
     89,
     {logo_game, 0},
     0,
     9},
    {{logo_seat, 0},
     2147483647,
     (-2147483647 - 1),
     {logo_info, 0},
     3u,
     135u,
     43,
     33001u,
     50014u,
     -4,
     38,
     {logo_handle, 0},
     89,
     {logo_game, 0},
     9,
     9},
};

enum LogoCalled : uint8_t {
    logo_calls_holder,
    logo_calls_acquire,
    logo_calls_leave,
    logo_calls_quad,
    logo_calls_state,
    logo_calls_mode,
    logo_calls_select
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LogoCall {
    LogoCalled called{};
    uint8_t argument_count{};
    LogoRef arguments[3]{};
    LogoRef result{};
};

inline constexpr LogoCall logo_calls[] = {
    {logo_calls_select, 2, {{-1, 43}, {-1, 7}}, {logo_picture, 0}},
    {logo_calls_holder, 0, {}, {-1, 77}},
    {logo_calls_acquire, 1, {{-1, 77}}, {logo_device, 0}},
    {logo_calls_state, 2, {{logo_device, 0}, {-1, 8}}, {-1, 0}},
    {logo_calls_mode, 2, {{logo_device, 0}, {-1, 9}}, {-1, 0}},
    {logo_calls_state, 2, {{logo_device, 0}, {-1, 4}}, {-1, 0}},
    {logo_calls_quad, 3, {{logo_device, 0}, {-1, 89}, {-2, 0}}, {-1, 0}},
    {logo_calls_holder, 0, {}, {-1, 77}},
    {logo_calls_leave, 1, {{-1, 77}}, {-1, 0}},
    {logo_calls_select, 2, {{-1, 43}, {-1, 135}}, {logo_picture, 0}},
    {logo_calls_holder, 0, {}, {-1, 77}},
    {logo_calls_acquire, 1, {{-1, 77}}, {logo_device, 0}},
    {logo_calls_state, 2, {{logo_device, 0}, {-1, 8}}, {-1, 0}},
    {logo_calls_mode, 2, {{logo_device, 0}, {-1, 9}}, {-1, 0}},
    {logo_calls_state, 2, {{logo_device, 0}, {-1, 4}}, {-1, 0}},
    {logo_calls_quad, 3, {{logo_device, 0}, {-1, 89}, {-2, 0}}, {-1, 0}},
    {logo_calls_holder, 0, {}, {-1, 77}},
    {logo_calls_leave, 1, {{-1, 77}}, {-1, 0}},
};

// End of reference cases rtqwhmrrwn.
// Reference cases, generated: set mvmhsqpjgg, 15 cases. Do not edit by hand.
enum RowBuffer : int8_t { row_game, row_labels };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RowCase {
    RowRef label{};
    RowRef alternate{};
    int32_t slot{};
    int32_t line{};
    int32_t game_cycles{};
    int32_t game_samples{};
    RowRef match_ref{};
    /// Index into row_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RowCase row_cases[] = {
    {{row_labels, 0}, {row_labels, 8}, 0, 43, 1000000, 1, {row_game, 0}, 0, 10},
    {{row_labels, 0}, {row_labels, 8}, 42, 39, 1000000, 1, {row_game, 0}, 10, 8},
    {{row_labels, 0}, {row_labels, 8}, 43, 40, 1000000, 1, {row_game, 0}, 18, 9},
    {{row_labels, 0}, {row_labels, 8}, 4, 13, 1000000, 1, {row_game, 0}, 27, 9},
    {{row_labels, 0}, {row_labels, 8}, 1, 12, 1000000, 1, {row_game, 0}, 36, 8},
    {{row_labels, 0}, {row_labels, 8}, 8, 31, 1000000, 1, {row_game, 0}, 44, 9},
    {{row_labels, 0}, {row_labels, 8}, 3, 2, 1000000, 1, {row_game, 0}, 53, 9},
    {{row_labels, 0}, {row_labels, 8}, 22, 3, 1000000, 1, {row_game, 0}, 62, 9},
    {{row_labels, 0}, {row_labels, 8}, 12, 6, 1000000, 1, {row_game, 0}, 71, 9},
    {{row_labels, 0}, {row_labels, 8}, 6, 7, 1000000, 1, {row_game, 0}, 80, 9},
    {{row_labels, 0}, {row_labels, 8}, 11, 8, 1000000, 1, {row_game, 0}, 89, 9},
    {{row_labels, 0}, {row_labels, 8}, 10, 9, 1000000, 1, {row_game, 0}, 98, 9},
    {{row_labels, 0}, {row_labels, 8}, 15, 10, 1000000, 1, {row_game, 0}, 107, 9},
    {{row_labels, 0}, {row_labels, 8}, 5, 11, 1000000, 1, {row_game, 0}, 116, 9},
    {{row_labels, 0}, {row_labels, 8}, 9, 2147483647, 1000000, 1, {row_game, 0}, 125, 9},
};

enum RowCalled : uint8_t {
    row_calls_holder,
    row_calls_enter,
    row_calls_leave,
    row_calls_measure,
    row_calls_text,
    row_calls_outline,
    row_calls_bar
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RowCall {
    RowCalled called{};
    uint8_t argument_count{};
    RowRef arguments[6]{};
    RowRef result{};
};

inline constexpr RowCall row_calls[] = {
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {row_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {row_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 422}, {-1, 505}, {row_labels, 8}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 384}, {-1, 505}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4286578816}}, {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4286578816}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {row_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 422}, {-1, 461}, {row_labels, 8}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4278190208}}, {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4278190208}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {row_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 422}, {-1, 472}, {row_labels, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 384}, {-1, 472}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4278222848}}, {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4278222848}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {row_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 422}, {-1, 175}, {row_labels, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 384}, {-1, 175}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4278190208}}, {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4278190208}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {row_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 422}, {-1, 164}, {row_labels, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {row_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 422}, {-1, 373}, {row_labels, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 384}, {-1, 373}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4286611456}}, {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4286611456}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {row_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 422}, {-1, 54}, {row_labels, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 384}, {-1, 54}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4278222976}}, {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4278222976}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {row_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 422}, {-1, 65}, {row_labels, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 384}, {-1, 65}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4286578688}}, {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4286578688}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {row_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 422}, {-1, 98}, {row_labels, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 384}, {-1, 98}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4278190335}}, {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4278190335}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {row_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 422}, {-1, 109}, {row_labels, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 384}, {-1, 109}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4278255360}}, {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4278255360}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {row_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 422}, {-1, 120}, {row_labels, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 384}, {-1, 120}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4278255615}}, {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4278255615}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {row_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 422}, {-1, 131}, {row_labels, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 384}, {-1, 131}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4294901760}}, {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4294901760}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {row_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 422}, {-1, 142}, {row_labels, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 384}, {-1, 142}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4294902015}}, {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4294902015}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {row_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 422}, {-1, 153}, {row_labels, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 384}, {-1, 153}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4294967040}}, {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4294967040}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {row_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 422}, {-1, 2147483669}, {row_labels, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_text,
     6,
     {{-1, 79}, {-1, 384}, {-1, 2147483669}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4294902015}}, {-1, 0}},
    {row_calls_bar, 2, {{-2, 0}, {-1, 4294902015}}, {-1, 0}},
    {row_calls_holder, 0, {}, {-1, 51}},
    {row_calls_leave, 1, {{-1, 51}}, {-1, 0}},
};

// End of reference cases mvmhsqpjgg.
// Reference cases, generated: set yqnkvkrxtj, 28 cases. Do not edit by hand.
enum MeterBuffer : int8_t { meter_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MeterRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MeterCase {
    const char* name{};
    int32_t game_marks{};
    int32_t game_alive{};
    int32_t game_hot{};
    MeterRef match_ref{};
    /// Bit pattern.
    uint32_t target{};
    int32_t rendered{};
    /// Bit pattern.
    uint32_t odds{};
    uint8_t details{};
    /// Bit pattern.
    uint64_t rate{};
    /// Bit pattern.
    uint64_t seconds{};
    uint32_t cursor{};
    /// Bit pattern.
    uint64_t first{};
    /// Bit pattern.
    uint64_t second{};
    /// Bit pattern.
    uint64_t last{};
    bool cursor_written{};
    uint32_t cursor_after{};
    bool first_written{};
    uint64_t first_after{};
    bool second_written{};
    uint64_t second_after{};
    bool last_written{};
    uint64_t last_after{};
    /// Index into meter_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MeterCase meter_cases[] = {
    {"case 0",
     0,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0x3e000000u,
     0u,
     0x4040100000000000ull,
     0x3f89ce075f6fd220ull,
     0u,
     0x401c000000000000ull,
     0x4034000000000000ull,
     0x0000000000000000ull,
     true,
     1u,
     true,
     0x4040100000000000ull,
     false,
     0,
     false,
     0,
     0,
     6},
    {"case 1",
     1,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0x3e000000u,
     1u,
     0x4050600000000000ull,
     0x3fa096bb98c7e282ull,
     9u,
     0x3ff0000000000000ull,
     0x4018000000000000ull,
     0x4044000000000000ull,
     true,
     0u,
     false,
     0,
     false,
     0,
     true,
     0x4050600000000000ull,
     6,
     53},
    {"case 2",
     0,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0x3e000000u,
     1u,
     0x0000000000000000ull,
     0x0000000000000000ull,
     1u,
     0x0000000000000000ull,
     0x3ff0000000000000ull,
     0x0000000000000000ull,
     true,
     2u,
     false,
     0,
     true,
     0x0000000000000000ull,
     false,
     0,
     59,
     7},
    {"case 3",
     0,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0x3e000000u,
     0u,
     0x4029fd70a3d70a3dull,
     0x3f91a9fbe76c8b44ull,
     1u,
     0x3ff0000000000000ull,
     0x4040800000000000ull,
     0x401c000000000000ull,
     true,
     2u,
     false,
     0,
     true,
     0x4029fd70a3d70a3dull,
     false,
     0,
     66,
     6},
    {"case 4",
     0,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0x3e000000u,
     0u,
     0x3ff0147ae147ae14ull,
     0x3f36f0068db8bac7ull,
     0u,
     0x3ff0000000000000ull,
     0x400828f5c28f5c29ull,
     0x0000000000000000ull,
     true,
     1u,
     true,
     0x3ff0147ae147ae14ull,
     false,
     0,
     false,
     0,
     72,
     6},
    {"case 5",
     0,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0x3e000000u,
     0u,
     0x3fc0000000000000ull,
     0x3f30624dd2f1a9fcull,
     0u,
     0x401c000000000000ull,
     0x7ff8000000000000ull,
     0x4039a00000000000ull,
     true,
     1u,
     true,
     0x3fc0000000000000ull,
     false,
     0,
     false,
     0,
     78,
     6},
    {"meter107",
     0,
     4488,
     48,
     {meter_game, 0},
     0xc2580ec9u,
     433,
     0x3e09069du,
     1u,
     0x405f6947ae147ae1ull,
     0x3f7bd4067cf1c326ull,
     9u,
     0x4052eaaaaaaaaaabull,
     0x402d555555555555ull,
     0x4054aaaaaaaaaaabull,
     true,
     0u,
     false,
     0,
     false,
     0,
     true,
     0x405f6947ae147ae1ull,
     84,
     7},
    {"meter223",
     0,
     3580,
     215,
     {meter_game, 0},
     0x434219bcu,
     364,
     0x3f1c7c82u,
     1u,
     0x405d723d70a3d70aull,
     0x3f8c7bcc2938de6eull,
     0u,
     0x4022000000000000ull,
     0x4042800000000000ull,
     0x4027555555555555ull,
     true,
     1u,
     true,
     0x405d723d70a3d70aull,
     false,
     0,
     false,
     0,
     91,
     7},
    {"meter475",
     0,
     3584,
     405,
     {meter_game, 0},
     0x43442e88u,
     30,
     0x3f76ddeau,
     0u,
     0x405e6051eb851eb8ull,
     0x3f93d4f15e7c8d19ull,
     0u,
     0x3ff5555555555555ull,
     0x4033000000000000ull,
     0x4056955555555555ull,
     true,
     1u,
     true,
     0x405e6051eb851eb8ull,
     false,
     0,
     false,
     0,
     98,
     6},
    {"meter591",
     0,
     4481,
     47,
     {meter_game, 0},
     0x41a5d71du,
     161,
     0x3f6cb262u,
     0u,
     0x4047870a3d70a3d7ull,
     0x3f9ce3de6149c6f3ull,
     9u,
     0x4042aaaaaaaaaaabull,
     0x404ad55555555555ull,
     0x3ffaaaaaaaaaaaabull,
     true,
     0u,
     false,
     0,
     false,
     0,
     true,
     0x4047870a3d70a3d7ull,
     104,
     6},
    {"meter855",
     0,
     3607,
     37,
     {meter_game, 0},
     0xc276d3a7u,
     476,
     0x3f68807au,
     1u,
     0x405e5f0a3d70a3d7ull,
     0x3f8d00f776c4827bull,
     9u,
     0x4058d55555555555ull,
     0x4057d55555555555ull,
     0x4046555555555555ull,
     true,
     0u,
     false,
     0,
     false,
     0,
     true,
     0x405e5f0a3d70a3d7ull,
     110,
     7},
    {"single0",
     0,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0x3e000000u,
     0u,
     0x405f6947ae147ae1ull,
     0x3f89ce075f6fd220ull,
     0u,
     0x0000000000000000ull,
     0x0000000000000000ull,
     0x0000000000000000ull,
     true,
     1u,
     true,
     0x405f6947ae147ae1ull,
     false,
     0,
     false,
     0,
     117,
     6},
    {"single1",
     0,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0x3e000000u,
     0u,
     0x4029fd70a3d70a3dull,
     0x3f89ce075f6fd220ull,
     0u,
     0x0000000000000000ull,
     0x0000000000000000ull,
     0x0000000000000000ull,
     true,
     1u,
     true,
     0x4029fd70a3d70a3dull,
     false,
     0,
     false,
     0,
     123,
     6},
    {"single2",
     0,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0x3e000000u,
     0u,
     0x3ff0147ae147ae14ull,
     0x3f89ce075f6fd220ull,
     0u,
     0x0000000000000000ull,
     0x0000000000000000ull,
     0x0000000000000000ull,
     true,
     1u,
     true,
     0x3ff0147ae147ae14ull,
     false,
     0,
     false,
     0,
     129,
     6},
    {"single3",
     0,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0x3e000000u,
     0u,
     0x4040100000000000ull,
     0x3f89ce075f6fd220ull,
     0u,
     0x0000000000000000ull,
     0x0000000000000000ull,
     0x0000000000000000ull,
     true,
     1u,
     true,
     0x4040100000000000ull,
     false,
     0,
     false,
     0,
     135,
     6},
    {"tenths",
     0,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0xbe000000u,
     1u,
     0x405f6947ae147ae0ull,
     0x3f57c1bda5119ce0ull,
     0u,
     0x0000000000000000ull,
     0x0000000000000000ull,
     0x0000000000000000ull,
     true,
     1u,
     true,
     0x405f6947ae147ae0ull,
     false,
     0,
     false,
     0,
     141,
     7},
    {"below",
     0,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0x3f80a3d7u,
     1u,
     0x405f6947ae147ae2ull,
     0x3f52d77318fc5048ull,
     0u,
     0x0000000000000000ull,
     0x0000000000000000ull,
     0x0000000000000000ull,
     true,
     1u,
     true,
     0x405f6947ae147ae2ull,
     false,
     0,
     false,
     0,
     148,
     7},
    {"carry",
     0,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0x411ffbe7u,
     1u,
     0x4023ff7ced916873ull,
     0x3f8460aa64c2f838ull,
     0u,
     0x0000000000000000ull,
     0x0000000000000000ull,
     0x0000000000000000ull,
     true,
     1u,
     true,
     0x4023ff7ced916873ull,
     false,
     0,
     false,
     0,
     155,
     7},
    {"negative",
     0,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0xbf200000u,
     1u,
     0xc05f6947ae147ae1ull,
     0xbf57c1bda5119ce0ull,
     0u,
     0x0000000000000000ull,
     0x0000000000000000ull,
     0x0000000000000000ull,
     true,
     1u,
     true,
     0xc05f6947ae147ae1ull,
     false,
     0,
     false,
     0,
     162,
     7},
    {"small",
     0,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0x3ba3d70au,
     1u,
     0x3f741205bc01a36eull,
     0x3f09b0ab2e1693c0ull,
     0u,
     0x0000000000000000ull,
     0x0000000000000000ull,
     0x0000000000000000ull,
     true,
     1u,
     true,
     0x3f741205bc01a36eull,
     false,
     0,
     false,
     0,
     169,
     7},
    {"mean",
     0,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0x3ec00000u,
     1u,
     0x405f400000000000ull,
     0x3f0a36e2eb1c432dull,
     0u,
     0x0000000000000000ull,
     0x405f928f5c28f5c3ull,
     0x0000000000000000ull,
     true,
     1u,
     true,
     0x405f400000000000ull,
     false,
     0,
     false,
     0,
     176,
     7},
    {"signed zero",
     0,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0x80000000u,
     1u,
     0x8000000000000000ull,
     0x8000000000000000ull,
     0u,
     0x0000000000000000ull,
     0x0000000000000000ull,
     0x0000000000000000ull,
     true,
     1u,
     true,
     0x8000000000000000ull,
     false,
     0,
     false,
     0,
     183,
     7},
    {"quiet",
     0,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0x7fc00000u,
     1u,
     0x7ff8000000000000ull,
     0x7ff8000000000000ull,
     0u,
     0x0000000000000000ull,
     0x0000000000000000ull,
     0x0000000000000000ull,
     true,
     1u,
     true,
     0x7ff8000000000000ull,
     false,
     0,
     false,
     0,
     190,
     7},
    {"indefinite",
     0,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0xffc00000u,
     1u,
     0xfff8000000000000ull,
     0xfff8000000000000ull,
     0u,
     0x0000000000000000ull,
     0x0000000000000000ull,
     0x0000000000000000ull,
     true,
     1u,
     true,
     0xfff8000000000000ull,
     false,
     0,
     false,
     0,
     197,
     7},
    {"infinite",
     0,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0x7f800000u,
     1u,
     0x7ff0000000000000ull,
     0x7ff0000000000000ull,
     0u,
     0x0000000000000000ull,
     0x0000000000000000ull,
     0x0000000000000000ull,
     true,
     1u,
     true,
     0x7ff0000000000000ull,
     false,
     0,
     false,
     0,
     204,
     7},
    {"signaling",
     0,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0x7fa00001u,
     1u,
     0x7ff0000000000001ull,
     0x7ff0000000000001ull,
     0u,
     0x0000000000000000ull,
     0x0000000000000000ull,
     0x0000000000000000ull,
     true,
     1u,
     true,
     0x7ff0000000000001ull,
     false,
     0,
     false,
     0,
     211,
     7},
    {"tiny",
     0,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0xb58637bdu,
     1u,
     0xbe7ad7f29abcaf48ull,
     0xbe7ad7f29abcaf48ull,
     0u,
     0x0000000000000000ull,
     0x0000000000000000ull,
     0x0000000000000000ull,
     true,
     1u,
     true,
     0xbe7ad7f29abcaf48ull,
     false,
     0,
     false,
     0,
     218,
     7},
    {"last significant digit",
     0,
     75,
     4,
     {meter_game, 0},
     0xc09c0000u,
     3,
     0x3e000000u,
     0u,
     0x42dc12218377de50ull,
     0x3f89ce075f6fd220ull,
     0u,
     0x0000000000000000ull,
     0x0000000000000000ull,
     0x0000000000000000ull,
     true,
     1u,
     true,
     0x42dc12218377de50ull,
     false,
     0,
     false,
     0,
     225,
     6},
};

enum MeterCalled : uint8_t {
    meter_calls_holder,
    meter_calls_enter,
    meter_calls_leave,
    meter_calls_measure,
    meter_calls_text,
    meter_calls_mark,
    meter_calls_row
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MeterCall {
    MeterCalled called{};
    uint8_t argument_count{};
    MeterRef arguments[6]{};
    MeterRef result{};
};

inline constexpr MeterCall meter_calls[] = {
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_mark, 2, {{meter_game, 97824}, {-1, 21}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 11}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 3}, {-1, 0}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 4}, {-1, 1}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 5}, {-1, 2}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 6}, {-1, 3}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 7}, {-1, 4}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 8}, {-1, 5}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 9}, {-1, 6}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 10}, {-1, 7}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 11}, {-1, 8}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 12}, {-1, 9}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 13}, {-1, 10}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 14}, {-1, 11}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 15}, {-1, 12}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 16}, {-1, 13}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 17}, {-1, 14}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 22}, {-1, 15}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 30}, {-1, 16}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 29}, {-1, 17}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 24}, {-1, 18}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 26}, {-1, 19}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 1}, {-1, 20}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 20}, {-1, 21}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 36}, {-1, 22}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 37}, {-1, 23}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 32}, {-1, 24}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 38}, {-1, 25}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 39}, {-1, 26}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 40}, {-1, 27}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 41}, {-1, 28}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 25}, {-1, 29}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 2}, {-1, 30}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 33}, {-1, 31}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 34}, {-1, 32}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 35}, {-1, 33}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 28}, {-1, 34}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 31}, {-1, 35}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 27}, {-1, 36}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 19}, {-1, 37}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 23}, {-1, 38}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 43}, {-1, 40}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 18}, {-1, 41}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 21}, {-1, 42}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 0}, {-1, 43}}, {-1, 0}},
    {meter_calls_mark, 2, {{meter_game, 97824}, {-1, 42}}, {-1, 0}},
    {meter_calls_row, 4, {{-3, 0}, {-3, 0}, {-1, 42}, {-1, 39}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 11}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 11}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 11}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 11}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 11}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 11}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 11}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 11}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 11}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 11}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 11}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 11}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 11}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 11}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 11}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 11}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_enter, 1, {{-1, 51}}, {-1, 79}},
    {meter_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {meter_calls_text,
     6,
     {{-1, 79}, {-1, 160}, {-1, 0}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {meter_calls_holder, 0, {}, {-1, 51}},
    {meter_calls_leave, 1, {{-1, 51}}, {-1, 0}},
};
// End of reference cases yqnkvkrxtj.

// The four corners share colour and depth. Only the right and bottom
// edges carry the far texture coordinates.
struct Bounds {
    float x{}, y{}, right{}, bottom{}, u{}, v{};
    uint32_t colour{};
};

constexpr Bounds layer_bounds[] = {
    {-9, 3, -6, 5, 0.75f, 0.6666666865348816f, 0xffffffff},
    {10, -3, 14, 0, 1, 1, 0xffffffff},
    {17, -5, 21, -2, 1, 1, 0xffffffff},
    {21, -5, 24, -2, 0.75f, 1, 0xffffffff},
    {17, -2, 21, 0, 1, 0.6666666865348816f, 0xffffffff},
    {21, -2, 24, 0, 0.75f, 0.6666666865348816f, 0xffffffff},
    {2, 5, 4, 8, 0.6666666865348816f, 1, 0xffffffff},
    {2, 8, 4, 9, 0.6666666865348816f, 0.3333333432674408f, 0xffffffff},
    {1, 2, 4, 4, 1, 1, 0xffffffff},
    {4, 2, 7, 4, 1, 1, 0xffffffff},
    {16777216.0f, 16777216.0f, 16777220.0f, 16777220.0f, 1, 1, 0xffffffff},
    {16777220.0f, 16777216.0f, 16777224.0f, 16777220.0f, 1, 1, 0xffffffff},
    {1, 1, 4, 4, 1, 1, 0xffffffff},
    {4, 1, 5, 4, 0.3333333432674408f, 1, 0xffffffff},
    {1, 4, 4, 5, 1, 0.3333333432674408f, 0xffffffff},
    {4, 4, 5, 5, 0.3333333432674408f, 0.3333333432674408f, 0xffffffff},
    {16777216.0f,
     16777216.0f,
     16777220.0f,
     16777220.0f,
     0.6666666865348816f,
     0.6666666865348816f,
     0xffffffff},
    {2147483648.0f, 2147483648.0f, -2147483648.0f, -2147483648.0f, 1, 1, 0xffffffff},
    {-9, 3, -8, 4, 1, 1, 0xffffffff},
    {-8, 3, -7, 4, 1, 1, 0xffffffff},
    {-9, 4, -8, 5, 1, 1, 0xffffffff},
    {-8, 4, -7, 5, 1, 1, 0xffffffff},
};
constexpr Bounds logo_bounds[] = {
    {27, 24, 36, 40, 1, 1, 0xffffffff},
    {-2147483648.0f, 2147483648.0f, -2147450624.0f, -2147433728.0f, 1, 1, 0xffffffff},
};
constexpr Bounds frame_bounds[] = {
    {10, 2, 64, 43, 1, 1, 0xff101010},
    {10, -5, 70, 37, 0.9375f, 0.65625f, 0xffffffff},
    {10, -5, 70, 37, 0.9375f, 0.65625f, 0xffffffff},
    {10, -5, 17, 37, 0, 0, 0xff101010},
    {62, -5, 70, 37, 0, 0, 0xff101010},
    {10, -5, 70, 3, 0, 0, 0xff101010},
    {10, 28, 70, 37, 0, 0, 0xff101010},
    {22, 9, 35, 26, 0, 0, 0xffffff00},
};

enum class Op {
    holder,
    acquire,
    leave,
    query,
    quad,
    state,
    primitive,
    stage,
    bind,
    release,
    refresh,
    mode,
    select,
    enter,
    measure,
    text,
    outline,
    bar,
    mark
};

struct Event {
    Op op{};
    std::vector<int64_t> args{};
    std::string text{};
    PictureRect rect{};
};

struct Renderer {
    KingdomsDrawHolder holder{0, 0, 17};
    std::vector<Event> events{};
    std::span<const Bounds> expected{};
    int32_t query{};
    PictureSurface picture{};
    std::span<const uint8_t> pixels{};
    KingdomsPlayerInfo info{};
    Picture logo{};
    oa_ref32 texture{};

    static Renderer& get(void* p) { return *static_cast<Renderer*>(p); }

    void check_vertices(std::span<const HandlerVertex> vertices) {
        OA_CHECK(!expected.empty());
        if (expected.empty())
            return;
        const auto b = expected.front();
        expected = expected.subspan(1);
        for (size_t i = 0; i < vertices.size(); ++i) {
            const bool right = i == 1 || i == 2;
            const bool bottom = i == 2 || i == 3;
            const auto v = vertices[i];
            OA_CHECK(v.x == (right ? b.right : b.x));
            OA_CHECK(v.y == (bottom ? b.bottom : b.y));
            OA_CHECK(v.z == 0 && v.rhw == 1);
            OA_CHECK(v.colour == b.colour);
            OA_CHECK(v.specular == 0);
            OA_CHECK(v.u == (right ? b.u : 0));
            OA_CHECK(v.v == (bottom ? b.v : 0));
        }
    }

    HandlerDrawHooks draw() {
        HandlerDrawHooks h{};
        h.context = this;
        h.holder = [](void* p) -> KingdomsDrawHolder& {
            get(p).events.push_back({Op::holder});
            return get(p).holder;
        };
        h.acquire = [](void* p, KingdomsDrawHolder& holder) {
            OA_CHECK(&holder == &get(p).holder);
            get(p).events.push_back({Op::acquire, {77}});
            holder.flag = 1;
            ++holder.use_count;
            return holder.backend;
        };
        h.leave = [](void* p, KingdomsDrawHolder& holder) {
            OA_CHECK(&holder == &get(p).holder);
            get(p).events.push_back({Op::leave, {77}});
            if (--holder.use_count == 0)
                holder.flag = 0;
        };
        h.query_value = [](void* p, oa_ref32 device, int32_t key) {
            get(p).events.push_back({Op::query, {device, key}});
            return get(p).query;
        };
        h.set_state = [](void* p, oa_ref32 device, int32_t value) {
            get(p).events.push_back({Op::state, {device, value}});
        };
        h.blit_sprite =
            [](void* p, oa_ref32 device, oa_ref32 surface, const HandlerQuad& vertices) {
                get(p).events.push_back({Op::quad, {device, surface, -2}});
                get(p).check_vertices(vertices);
            };
        h.bind_surface = [](void* p,
                            oa_ref32 device,
                            int32_t format,
                            int32_t width,
                            int32_t height,
                            std::span<const uint16_t> texels,
                            int32_t flags) -> oa_ref32 {
            get(p).events.push_back({Op::bind, {device, format, width, height, -2, flags}});
            OA_CHECK(texels.size() == 4);
            for (auto t : texels)
                OA_CHECK(t == 0x8842);
            return 101;
        };
        h.release_surface = [](void* p, oa_ref32 device, oa_ref32& handle) {
            get(p).events.push_back({Op::release, {device, -2}});
            OA_CHECK(handle == 101);
            handle = 0;
        };
        return h;
    }

    RadarDraw radar() {
        RadarDraw r{};
        r.draw = draw();
        r.hooks.context = this;
        r.hooks.picture = [](void* p, oa_ref32 slot) -> const PictureSurface& {
            OA_CHECK(slot == layer_source);
            return get(p).picture;
        };
        r.hooks.pixels = [](void* p, oa_ref32 slot) {
            OA_CHECK(slot == layer_image);
            return get(p).pixels;
        };
        r.hooks.refresh = [](void* p, oa_ref32 device, oa_ref32 surface) {
            get(p).events.push_back({Op::refresh, {device, surface}});
        };
        r.hooks.stage = [](void* p, oa_ref32 device, int32_t state, uint32_t value) {
            get(p).events.push_back({Op::stage, {device, state, value}});
        };
        r.hooks.primitive = [](void* p,
                               oa_ref32 device,
                               int32_t kind,
                               std::span<const HandlerVertex> vertices) {
            get(p).events.push_back({Op::primitive, {device, kind, -2, int64_t(vertices.size())}});
            get(p).check_vertices(vertices);
        };
        return r;
    }

    template <class Call>
    void check(std::span<const Call> calls, const std::vector<Op>& kinds, int device) {
        OA_CHECK(holder.use_count == 0 && holder.flag == 0);
        OA_CHECK(events.size() == calls.size());
        for (size_t i = 0; i < calls.size() && i < events.size(); ++i) {
            const auto& c = calls[i];
            OA_CHECK(events[i].op == kinds.at(c.called));
            std::vector<int64_t> args;
            for (auto a : std::span(c.arguments).first(c.argument_count))
                args.push_back(a.buffer == device ? 17 : a.buffer == -1 ? a.offset : a.buffer);
            OA_CHECK(events[i].args == args);
        }
    }
};

void check_layers() {
    std::span<const Bounds> bounds = layer_bounds;
    for (const auto& c : layer_cases) {
        RadarPanel panel{};
        panel.x = c.panel_x;
        panel.y = c.panel_y;
        panel.width = c.panel_width;
        panel.height = c.panel_height;
        panel.tile_width = c.panel_tw;
        panel.tile_height = c.panel_th;
        Renderer renderer{};
        renderer.expected = bounds;
        renderer.picture.pixels = c.source_data.buffer;
        renderer.pixels = c.image_pixels;
        std::array<uint8_t, 16> tile{};
        tile.fill(0xbb);
        auto expected = tile;
        for (const auto& change :
             std::span(layer_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == layer_tile);
            expected.at(change.offset) = change.value;
        }
        auto render = renderer.radar();
        render.tile = tile;
        ui_hud_draw_rect_edge(panel, c.picture.buffer, c.surface, render);
        OA_CHECK(tile == expected);
        renderer.check(
            std::span(layer_calls).subspan(c.first_call, c.call_count),
            {Op::holder, Op::acquire, Op::leave, Op::quad, Op::refresh},
            layer_device
        );
        bounds = renderer.expected;
    }
    OA_CHECK(bounds.empty());
}

void check_frames() {
    for (const auto& c : frame_cases) {
        RadarPanel panel{};
        const auto& b = c.panel_bounds;
        panel.x = b[0];
        panel.y = b[1];
        panel.width = b[2];
        panel.height = b[3];
        panel.frame_x = b[4];
        panel.frame_y = b[5];
        panel.frame_width = b[6];
        panel.frame_height = b[7];
        panel.tile_width = b[8];
        panel.tile_height = b[9];
        panel.inset_x = b[10];
        panel.inset_y = b[11];
        panel.map_width = b[12];
        panel.map_height = b[13];
        panel.camera_x = b[14];
        panel.camera_y = b[15];
        panel.camera_width = b[16];
        panel.camera_height = b[17];
        panel.expanded = c.panel_expanded;
        Radar radar{};
        std::memcpy(radar.view_and_blink, &panel, sizeof panel);
        radar.mapped_texture = c.panel_back;
        radar.final_texture = c.panel_front;
        Renderer renderer{};
        renderer.expected = frame_bounds;
        const auto calls = std::span(frame_calls).subspan(c.first_call, c.call_count);
        for (const auto& call : calls)
            if (call.called == frame_calls_query)
                renderer.query = static_cast<int32_t>(call.result.offset);
        auto render = renderer.radar();
        render.single_texel = c.small != 0;
        render.expanded_surface = c.game_surface;
        render.frame_texture = c.game_texture;
        ui_hud_draw_rect_frame(radar, render);
        renderer.check(
            calls,
            {Op::holder,
             Op::acquire,
             Op::leave,
             Op::query,
             Op::quad,
             Op::state,
             Op::primitive,
             Op::stage,
             Op::bind,
             Op::release},
            frame_device
        );
        OA_CHECK(renderer.expected.empty());
    }
}

void check_logos() {
    KingdomsGame game{};
    std::span<const Bounds> bounds = logo_bounds;
    for (const auto& c : logo_cases) {
        Renderer renderer{};
        renderer.expected = bounds;
        KingdomsPlayer player{};
        player.player_info = c.seat_info.buffer;
        renderer.info.side = c.info_side;
        renderer.info.colour = c.info_colour;
        game.sides[3].logo = c.game_sequence;
        renderer.logo.width = c.picture_width;
        renderer.logo.height = c.picture_height;
        renderer.logo.origin_x = c.picture_ox;
        renderer.logo.origin_y = c.picture_oy;
        renderer.logo.after_child_draw_mode = c.picture_data.buffer;
        LogoHooks hooks{};
        hooks.context = &renderer;
        hooks.info = [](void* p, oa_ref32 id) -> const KingdomsPlayerInfo& {
            OA_CHECK(id == logo_info);
            return Renderer::get(p).info;
        };
        hooks.frame = [](void* p, oa_ref32 sequence, int32_t index) -> const Picture* {
            auto& r = Renderer::get(p);
            r.events.push_back({Op::select, {sequence, index}});
            return sequence == 43 && index == r.info.colour ? &r.logo : nullptr;
        };
        hooks.mode = [](void* p, oa_ref32 device, int32_t mode) {
            Renderer::get(p).events.push_back({Op::mode, {device, mode}});
        };
        hooks.texture = [](void* p, oa_ref32 id) -> oa_ref32 {
            OA_CHECK(id == logo_handle);
            return Renderer::get(p).texture;
        };
        renderer.texture = c.handle_texture;
        hooks.draw = renderer.draw();
        ui_hud_draw_message_logo(game, player, c.x, c.y, hooks);
        renderer.check(
            std::span(logo_calls).subspan(c.first_call, c.call_count),
            {Op::holder, Op::acquire, Op::leave, Op::quad, Op::state, Op::mode, Op::select},
            logo_device
        );
        bounds = renderer.expected;
    }
    OA_CHECK(bounds.empty());
}

struct RowCheck {
    int32_t sample{};
    uint32_t peak{};
    uint32_t held{};
    const char* label{};
    const char* duration{};
    PictureRect current{};
    PictureRect marker{};
};

constexpr RowCheck row_checks[] = {
    {10999, 29876, 1, "(Held)", "10.9", {339, 505, 382, 516}, {263, 508, 273, 518}},
    {0, 100, 1, "(Held)", "", {382, 461, 382, 472}, {382, 464, 382, 474}},
    {101200, 120000, 1, "Normal", "101.2", {0, 472, 382, 483}, {0, 475, 10, 485}},
    {999, 2500, 0, "Normal", "0.9", {379, 175, 382, 186}, {372, 178, 382, 188}},
    {-900, 990, 0, "Normal", "", {385, 164, 382, 175}, {379, 167, 382, 177}},
    {1, 500, 0, "Normal", "0.0", {382, 373, 382, 384}, {380, 376, 382, 386}},
    {10500, 3000, 0, "Normal", "10.5", {340, 54, 382, 65}, {370, 57, 380, 67}},
    {4500, 250, 0, "Normal", "4.5", {364, 65, 382, 76}, {381, 68, 382, 78}},
    {500, 800, 0, "Normal", "0.5", {380, 98, 382, 109}, {379, 101, 382, 111}},
    {1000, 1250, 0, "Normal", "1.0", {378, 109, 382, 120}, {377, 112, 382, 122}},
    {5000, 2500, 0, "Normal", "5.0", {362, 120, 382, 131}, {372, 123, 382, 133}},
    {9800, 5000, 0, "Normal", "9.8", {343, 131, 382, 142}, {362, 134, 372, 144}},
    {120, 730, 0, "Normal", "0.1", {382, 142, 382, 153}, {380, 145, 382, 155}},
    {1200, 1100, 0, "Normal", "1.2", {378, 153, 382, 164}, {378, 156, 382, 166}},
    {2000,
     2000,
     0,
     "Normal",
     "2.0",
     {374, -2147483627, 382, -2147483616},
     {374, -2147483624, 382, -2147483614}},
};
constexpr const char* meter_text[] = {
    "32.13 (26.06) fps, 12.6 ms",
    "65.50 (24.17) fps, 32.4 ms",
    "Target: -4; Odds: 0.13; Rendered/OnScreen/Game: 03 / 04 / 075",
    "0.00 (-1.#J) fps, 0.0 ms",
    "Target: -4; Odds: 0.13; Rendered/OnScreen/Game: 03 / 04 / 075",
    "12.99 (7.00) fps, 17.3 ms",
    "1.00 (2.01) fps, 0.3 ms",
    "0.13 (12.88) fps, 0.3 ms",
    "125.65 (71.99) fps, 6.8 ms",
    "Target: -54; Odds: 0.13; Rendered/OnScreen/Game: 433 / 48 / 4488",
    "117.79 (55.48) fps, 13.9 ms",
    "Target: 194; Odds: 0.61; Rendered/OnScreen/Game: 364 / 215 / 3580",
    "121.51 (76.95) fps, 19.4 ms",
    "47.06 (46.02) fps, 28.2 ms",
    "121.49 (105.38) fps, 14.2 ms",
    "Target: -61; Odds: 0.91; Rendered/OnScreen/Game: 476 / 37 / 3607",
    "125.65 (125.65) fps, 12.6 ms",
    "12.99 (12.99) fps, 12.6 ms",
    "1.00 (1.00) fps, 12.6 ms",
    "32.13 (32.13) fps, 12.6 ms",
    "125.64 (125.64) fps, 1.5 ms",
    "Target: -4; Odds: -0.13; Rendered/OnScreen/Game: 03 / 04 / 075",
    "125.65 (125.65) fps, 1.1 ms",
    "Target: -4; Odds: 1.00; Rendered/OnScreen/Game: 03 / 04 / 075",
    "10.00 (10.00) fps, 10.0 ms",
    "Target: -4; Odds: 10.00; Rendered/OnScreen/Game: 03 / 04 / 075",
    "-125.65 (-125.65) fps, -1.5 ms",
    "Target: -4; Odds: -0.63; Rendered/OnScreen/Game: 03 / 04 / 075",
    "0.00 (0.00) fps, 0.0 ms",
    "Target: -4; Odds: 0.00; Rendered/OnScreen/Game: 03 / 04 / 075",
    "125.00 (125.65) fps, 0.1 ms",
    "Target: -4; Odds: 0.38; Rendered/OnScreen/Game: 03 / 04 / 075",
    "0.00 (-1.#J) fps, 0.0 ms",
    "Target: -4; Odds: 0.00; Rendered/OnScreen/Game: 03 / 04 / 075",
    "1.#R (-1.#J) fps, 1.$ ms",
    "Target: -4; Odds: 1.#R; Rendered/OnScreen/Game: 03 / 04 / 075",
    "-1.#J (-1.#J) fps, -1.$ ms",
    "Target: -4; Odds: -1.#J; Rendered/OnScreen/Game: 03 / 04 / 075",
    "1.#J (1.#J) fps, 1.$ ms",
    "Target: -4; Odds: 1.#J; Rendered/OnScreen/Game: 03 / 04 / 075",
    "1.#T (-1.#J) fps, 1.$ ms",
    "Target: -4; Odds: 1.#T; Rendered/OnScreen/Game: 03 / 04 / 075",
    "-0.00 (-0.00) fps, -0.0 ms",
    "Target: -4; Odds: -0.00; Rendered/OnScreen/Game: 03 / 04 / 075",
    "123456789012345.25 (123456789012345.25) fps, 12.6 ms",
};

struct Display {
    std::vector<Event> events{};
    KingdomsUi ui{};
    int depth{};
    uint64_t cycles{};
    static inline thread_local Display* active{};
    Display* previous{active};
    ProfileHooks hooks{};

    static Display& get(void* p) { return *static_cast<Display*>(p); }

    Display() {
        active = this;
        hooks.measure_string = [](int32_t font, const char* glyph, int32_t* w, int32_t* h) {
            OA_CHECK(active->depth > 0);
            active->events.push_back({Op::measure, {uint32_t(font)}, glyph});
            *w = 8;
            *h = 11;
        };
        ui.font_handler = 86;
        hooks.context = this;
        hooks.holder = [](void* p) -> oa_ref32 {
            get(p).events.push_back({Op::holder});
            return 51;
        };
        hooks.enter = [](void* p, oa_ref32 lock) -> const KingdomsUi& {
            get(p).events.push_back({Op::enter, {lock}});
            ++get(p).depth;
            return get(p).ui;
        };
        hooks.leave = [](void* p, oa_ref32 lock) {
            get(p).events.push_back({Op::leave, {lock}});
            --get(p).depth;
        };
        hooks.outline = [](void* p, const PictureRect& r, uint32_t colour) {
            get(p).events.push_back({Op::outline, {colour}, {}, r});
        };
        hooks.bar = [](void* p, const PictureRect& r, uint32_t colour) {
            get(p).events.push_back({Op::bar, {colour}, {}, r});
        };
        hooks.text.context = this;
        hooks.text.draw_glyphs = [](void* p,
                                    uint32_t font,
                                    int32_t x,
                                    int32_t y,
                                    int32_t slot,
                                    const char* line,
                                    int32_t limit) {
            OA_CHECK(font == 86);
            OA_CHECK(get(p).depth > 0);
            get(p).events.push_back(
                {Op::text, {uint32_t(x), uint32_t(y), uint32_t(slot), limit}, line}
            );
        };
        hooks.clock.context = this;
        hooks.clock.read_cycles = [](void* p) -> uint64_t {
            auto& d = get(p);
            d.events.push_back({Op::mark});
            d.cycles += 100;
            return d.cycles;
        };
    }

    ~Display() {
        OA_CHECK(depth == 0);
        active = previous;
    }

    size_t index{};

    const Event& next(Op op) {
        const auto& event = events.at(index++);
        OA_CHECK(event.op == op);
        return event;
    }
};

void check_rect(PictureRect r, PictureRect expected) {
    OA_CHECK(r.x1 == expected.x1);
    OA_CHECK(r.y1 == expected.y1);
    OA_CHECK(r.x2 == expected.x2);
    OA_CHECK(r.y2 == expected.y2);
}

template <class Call>
void check_text(const Event& event, const Call& call, const char* line) {
    const auto& args = call.arguments;
    OA_CHECK(event.args.at(0) == args[1].offset);
    OA_CHECK(event.args.at(1) == args[2].offset);
    OA_CHECK(event.args.at(2) == args[4].offset);
    OA_CHECK(event.args.at(3) == args[5].offset);
    if (event.text != line)
        std::fprintf(stderr, "Expected '%s', drew '%s'\n", line, event.text.c_str());
    OA_CHECK(event.text == line);
}

void check_rows() {
    size_t i = 0;
    for (const auto& c : row_cases) {
        const auto& ref = row_checks[i++];

        // The total has no held flag. A nonzero word just beyond the last
        // flag must leave the total's label alone.
        struct {
            KingdomsPhaseTimer timer{};
            uint32_t following{};
        } fixture;

        auto& timer = fixture.timer;
        timer.cycles_lo = c.game_cycles;
        timer.sample_count = c.game_samples;
        if (c.slot == 43) {
            timer.sum_lo = ref.sample;
            fixture.following = ref.held;
        } else {
            timer.published[c.slot].low = ref.sample;
            timer.published[c.slot].high = ref.sample < 0 ? 0xffffffff : 0;
            timer.held[c.slot] = ref.held;
        }
        timer.history[0][c.slot].low = ref.peak;
        Display d;
        ui_hud_format_tenths(timer, "Normal", "(Held)", c.slot, c.line, d.hooks);
        bool first = true;
        for (const auto& call : std::span(row_calls).subspan(c.first_call, c.call_count)) {
            const auto& a = call.arguments;
            switch (call.called) {
            case row_calls_holder:
                d.next(Op::holder);
                break;
            case row_calls_enter:
                OA_CHECK(d.next(Op::enter).args.at(0) == a[0].offset);
                break;
            case row_calls_leave:
                OA_CHECK(d.next(Op::leave).args.at(0) == a[0].offset);
                break;
            case row_calls_measure: {
                const auto& e = d.next(Op::measure);
                OA_CHECK(e.text == "A" && e.args.at(0) == a[0].offset);
                break;
            }
            case row_calls_outline: {
                const auto& e = d.next(Op::outline);
                OA_CHECK(e.args.at(0) == a[1].offset);
                check_rect(e.rect, {12, 30, 512, 517});
                break;
            }
            case row_calls_bar: {
                const auto& e = d.next(Op::bar);
                OA_CHECK(e.args.at(0) == a[1].offset);
                check_rect(e.rect, first ? ref.current : ref.marker);
                first = false;
                break;
            }
            case row_calls_text:
                check_text(
                    d.next(Op::text), call, a[3].buffer == row_labels ? ref.label : ref.duration
                );
                break;
            }
        }
        OA_CHECK(d.index == d.events.size());
    }
}

constexpr const char* labels[] = {
    "Render Terrain",
    "Render Fog",
    "Render Misc",
    "Render Blood",
    "Render ObjSort",
    "Render Wakes",
    "Render Low",
    "Render Units",
    "Render Unit Xfer",
    "Render Tall",
    "Render MissionQ",
    "Render Anims",
    "Render Weapons",
    "Render Explode",
    "Render Damage",
    "Frame",
    "Draw",
    "GUI",
    "Radar",
    "Unit Scripts",
    "Units",
    "Explode",
    "Mechanical",
    "Unit FX",
    "Unit Missions",
    "Mobile",
    "VTOL Control",
    "Crawler Control",
    "Nav",
    "Steering",
    "Logic",
    "Strategy",
    "Strategy Search",
    "Tactics",
    "Air Traffic",
    "Formations",
    "Visibility",
    "Weapon",
    "Search",
    "Profile",
    "Total",
    "SFX",
    "Misc",
    "Network"
};

void check_meter(const MeterCase& c, size_t& line, int held_slot) {
    KingdomsGame game{};
    game.phase_timer.phase_marks = c.game_marks;
    game.phase_timer.sampling = 1;
    if (held_slot >= 0)
        game.phase_timer.held[held_slot] = 1;
    game.hot_index = c.game_hot;
    game.alive_count = c.game_alive;
    ProfileMeters m{};
    m.fps = std::bit_cast<double>(c.rate);
    m.seconds = std::bit_cast<double>(c.seconds);
    m.target = std::bit_cast<float>(c.target);
    m.odds = std::bit_cast<float>(c.odds);
    m.rendered = c.rendered;
    m.details = c.details;
    m.cursor = c.cursor;
    m.history[0] = std::bit_cast<double>(c.first);
    m.history[1] = std::bit_cast<double>(c.second);
    m.history[9] = std::bit_cast<double>(c.last);
    Display d;
    ui_hud_draw_profile_meters(game, m, d.hooks);
    OA_CHECK(m.cursor == c.cursor_after);
    OA_CHECK(std::bit_cast<uint64_t>(m.history[0]) == (c.first_written ? c.first_after : c.first));
    OA_CHECK(
        std::bit_cast<uint64_t>(m.history[1]) == (c.second_written ? c.second_after : c.second)
    );
    OA_CHECK(std::bit_cast<uint64_t>(m.history[9]) == (c.last_written ? c.last_after : c.last));
    for (size_t i = 2; i < 9; ++i)
        OA_CHECK(m.history[i] == 0);
    for (const auto& call : std::span(meter_calls).subspan(c.first_call, c.call_count)) {
        const auto& a = call.arguments;
        switch (call.called) {
        case meter_calls_mark: {
            d.next(Op::mark);
            const auto slot = a[1].offset;
            OA_CHECK(game.phase_timer.accum[slot].low == (held_slot == slot ? 0u : 100u));
            break;
        }
        case meter_calls_holder:
            d.next(Op::holder);
            break;
        case meter_calls_enter:
            OA_CHECK(d.next(Op::enter).args.at(0) == a[0].offset);
            break;
        case meter_calls_leave:
            OA_CHECK(d.next(Op::leave).args.at(0) == a[0].offset);
            break;
        case meter_calls_measure: {
            const auto& e = d.next(Op::measure);
            OA_CHECK(e.text == "A" && e.args.at(0) == a[0].offset);
            break;
        }
        case meter_calls_text:
            check_text(d.next(Op::text), call, meter_text[line++]);
            break;
        case meter_calls_row: {
            const auto slot = a[2].offset;
            const auto row = a[3].offset;
            d.next(Op::holder);
            d.next(Op::enter);
            d.next(Op::measure);
            if (slot == 0)
                d.next(Op::outline);
            const auto& caption = d.next(Op::text);
            std::string label = labels[row];
            if (slot == held_slot)
                label = "(" + label + ")";
            OA_CHECK(caption.text == label);
            OA_CHECK(caption.args.at(1) == 32 + 11 * row);
            d.next(Op::bar);
            d.next(Op::bar);
            d.next(Op::holder);
            d.next(Op::leave);
            break;
        }
        }
    }
    OA_CHECK(d.index == d.events.size());
}

void check_meters() {
    size_t line = 0;
    for (const auto& c : meter_cases) {
        if (c.game_marks) {
            // Hold each phase alone to distinguish rows sharing a colour.
            for (int slot = 0; slot < 43; ++slot) {
                auto start = line;
                check_meter(c, start, slot);
            }
        }
        check_meter(c, line, -1);
    }
    OA_CHECK(line == std::size(meter_text));
}

} // namespace

int main() {
    check_layers();
    check_frames();
    check_logos();
    check_rows();
    check_meters();
    return oa::test::check_exit_status();
}
