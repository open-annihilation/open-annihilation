// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/textures.hpp"

#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace {

namespace model = oa::kingdoms::present::model;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::oa_ref32;

// clang-format off
// Reference cases, generated: set rnqgqqyqwg, 9 cases. Do not edit by hand.
enum TexturesBuffer : int8_t { textures_game, textures_links, textures_input };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TexturesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TexturesCase {
    uint32_t game_old_count{};
    uint32_t game_old_list{};
    uint32_t game_play_count{};
    uint32_t game_play_list{};
    uint8_t game_percent{};
    uint32_t input_first{};
    uint32_t input_next{};
    uint32_t input_count{};
    uint32_t input_failed{};
    TexturesRef game_ref{};
    /// Index into textures_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into textures_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr TexturesCase textures_cases[] = {
    {2287490167u, 3123114736u, 3133979723u, 3292449668u, 37u, 0u, 2u, 0u, 1u, {textures_game, 0}, 0, 16, 0, 3},
    {4103293873u, 2290973649u, 419675408u, 498980586u, 111u, 2u, 3u, 3u, 1u, {textures_game, 0}, 16, 16, 3, 3},
    {1619971494u, 3958190354u, 3106263456u, 3077255041u, 215u, 1u, 3u, 1u, 0u, {textures_game, 0}, 32, 17, 6, 5},
    {2453829106u, 167759935u, 2951263797u, 4097960865u, 30u, 0u, 2u, 2u, 0u, {textures_game, 0}, 49, 21, 11, 7},
    {1275182356u, 2011005124u, 866584728u, 1502590532u, 248u, 2u, 1u, 2u, 0u, {textures_game, 0}, 70, 21, 18, 7},
    {3780172334u, 4281799130u, 2993781154u, 2173622715u, 39u, 3u, 2u, 2u, 0u, {textures_game, 0}, 91, 25, 25, 8},
    {3650933136u, 295763137u, 2776114512u, 732812410u, 138u, 1u, 2u, 4u, 0u, {textures_game, 0}, 116, 29, 33, 11},
    {1497335533u, 3616973356u, 278006085u, 2484159340u, 32u, 0u, 3u, 8u, 0u, {textures_game, 0}, 145, 45, 44, 19},
    {3036153595u, 3002404565u, 566114946u, 488302031u, 57u, 2u, 3u, 5u, 0u, {textures_game, 0}, 190, 37, 63, 14},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TexturesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr TexturesChange textures_changes[] = {
    {textures_game, 95640, 0xff},
    {textures_game, 95641, 0xff},
    {textures_game, 95642, 0xff},
    {textures_game, 95643, 0xff},
    {textures_game, 95644, 0x00},
    {textures_game, 95645, 0xb0},
    {textures_game, 95646, 0x01},
    {textures_game, 95647, 0x38},
    {textures_game, 95648, 0x00},
    {textures_game, 95649, 0x00},
    {textures_game, 95650, 0x00},
    {textures_game, 95651, 0x00},
    {textures_game, 95652, 0x00},
    {textures_game, 95653, 0x00},
    {textures_game, 95654, 0x00},
    {textures_game, 95655, 0x00},
    {textures_game, 95640, 0x02},
    {textures_game, 95641, 0x00},
    {textures_game, 95642, 0x00},
    {textures_game, 95643, 0x00},
    {textures_game, 95644, 0x00},
    {textures_game, 95645, 0xb0},
    {textures_game, 95646, 0x01},
    {textures_game, 95647, 0x38},
    {textures_game, 95648, 0x00},
    {textures_game, 95649, 0x00},
    {textures_game, 95650, 0x00},
    {textures_game, 95651, 0x00},
    {textures_game, 95652, 0x00},
    {textures_game, 95653, 0x00},
    {textures_game, 95654, 0x00},
    {textures_game, 95655, 0x00},
    {textures_game, 95640, 0x00},
    {textures_game, 95641, 0x00},
    {textures_game, 95642, 0x00},
    {textures_game, 95643, 0x00},
    {textures_game, 95644, 0x00},
    {textures_game, 95645, 0xb0},
    {textures_game, 95646, 0x01},
    {textures_game, 95647, 0x38},
    {textures_game, 95648, 0x00},
    {textures_game, 95649, 0x00},
    {textures_game, 95650, 0x00},
    {textures_game, 95651, 0x00},
    {textures_game, 95652, 0x00},
    {textures_game, 95653, 0x00},
    {textures_game, 95654, 0x00},
    {textures_game, 95655, 0x00},
    {textures_game, 95697, 0x64},
    {textures_game, 95640, 0x01},
    {textures_game, 95641, 0x00},
    {textures_game, 95642, 0x00},
    {textures_game, 95643, 0x00},
    {textures_game, 95644, 0x00},
    {textures_game, 95645, 0xb0},
    {textures_game, 95646, 0x01},
    {textures_game, 95647, 0x38},
    {textures_game, 95648, 0x00},
    {textures_game, 95649, 0x00},
    {textures_game, 95650, 0x00},
    {textures_game, 95651, 0x00},
    {textures_game, 95652, 0x00},
    {textures_game, 95653, 0x00},
    {textures_game, 95654, 0x00},
    {textures_game, 95655, 0x00},
    {textures_game, 95697, 0x64},
    {textures_links, 0, 0x00},
    {textures_links, 1, 0x00},
    {textures_links, 2, 0x00},
    {textures_links, 3, 0x00},
    {textures_game, 95640, 0x01},
    {textures_game, 95641, 0x00},
    {textures_game, 95642, 0x00},
    {textures_game, 95643, 0x00},
    {textures_game, 95644, 0x00},
    {textures_game, 95645, 0xb0},
    {textures_game, 95646, 0x01},
    {textures_game, 95647, 0x38},
    {textures_game, 95648, 0x00},
    {textures_game, 95649, 0x00},
    {textures_game, 95650, 0x00},
    {textures_game, 95651, 0x00},
    {textures_game, 95652, 0x00},
    {textures_game, 95653, 0x00},
    {textures_game, 95654, 0x00},
    {textures_game, 95655, 0x00},
    {textures_game, 95697, 0x64},
    {textures_links, 0, 0x00},
    {textures_links, 1, 0x71},
    {textures_links, 2, 0x02},
    {textures_links, 3, 0x00},
    {textures_game, 95640, 0x01},
    {textures_game, 95641, 0x00},
    {textures_game, 95642, 0x00},
    {textures_game, 95643, 0x00},
    {textures_game, 95644, 0x00},
    {textures_game, 95645, 0xb0},
    {textures_game, 95646, 0x01},
    {textures_game, 95647, 0x38},
    {textures_game, 95648, 0x00},
    {textures_game, 95649, 0x00},
    {textures_game, 95650, 0x00},
    {textures_game, 95651, 0x00},
    {textures_game, 95652, 0x00},
    {textures_game, 95653, 0x00},
    {textures_game, 95654, 0x00},
    {textures_game, 95655, 0x00},
    {textures_game, 95697, 0x64},
    {textures_links, 0, 0xb2},
    {textures_links, 1, 0x5e},
    {textures_links, 2, 0x0e},
    {textures_links, 3, 0x00},
    {textures_links, 4, 0x00},
    {textures_links, 5, 0x00},
    {textures_links, 6, 0x00},
    {textures_links, 7, 0x00},
    {textures_game, 95640, 0x03},
    {textures_game, 95641, 0x00},
    {textures_game, 95642, 0x00},
    {textures_game, 95643, 0x00},
    {textures_game, 95644, 0x00},
    {textures_game, 95645, 0xb0},
    {textures_game, 95646, 0x01},
    {textures_game, 95647, 0x38},
    {textures_game, 95648, 0x00},
    {textures_game, 95649, 0x00},
    {textures_game, 95650, 0x00},
    {textures_game, 95651, 0x00},
    {textures_game, 95652, 0x00},
    {textures_game, 95653, 0x00},
    {textures_game, 95654, 0x00},
    {textures_game, 95655, 0x00},
    {textures_game, 95697, 0x64},
    {textures_links, 0, 0x00},
    {textures_links, 1, 0x00},
    {textures_links, 2, 0x00},
    {textures_links, 3, 0x00},
    {textures_links, 4, 0xd1},
    {textures_links, 5, 0xf6},
    {textures_links, 6, 0x06},
    {textures_links, 7, 0x00},
    {textures_links, 8, 0x58},
    {textures_links, 9, 0x0c},
    {textures_links, 10, 0x0d},
    {textures_links, 11, 0x00},
    {textures_game, 95640, 0x07},
    {textures_game, 95641, 0x00},
    {textures_game, 95642, 0x00},
    {textures_game, 95643, 0x00},
    {textures_game, 95644, 0x00},
    {textures_game, 95645, 0xb0},
    {textures_game, 95646, 0x01},
    {textures_game, 95647, 0x38},
    {textures_game, 95648, 0x00},
    {textures_game, 95649, 0x00},
    {textures_game, 95650, 0x00},
    {textures_game, 95651, 0x00},
    {textures_game, 95652, 0x00},
    {textures_game, 95653, 0x00},
    {textures_game, 95654, 0x00},
    {textures_game, 95655, 0x00},
    {textures_game, 95697, 0x64},
    {textures_links, 0, 0x00},
    {textures_links, 1, 0x00},
    {textures_links, 2, 0x00},
    {textures_links, 3, 0x00},
    {textures_links, 4, 0x00},
    {textures_links, 5, 0x00},
    {textures_links, 6, 0x00},
    {textures_links, 7, 0x00},
    {textures_links, 8, 0x00},
    {textures_links, 9, 0x00},
    {textures_links, 10, 0x00},
    {textures_links, 11, 0x00},
    {textures_links, 12, 0xb2},
    {textures_links, 13, 0xab},
    {textures_links, 14, 0x0c},
    {textures_links, 15, 0x00},
    {textures_links, 16, 0x35},
    {textures_links, 17, 0x99},
    {textures_links, 18, 0x05},
    {textures_links, 19, 0x00},
    {textures_links, 20, 0xd6},
    {textures_links, 21, 0x15},
    {textures_links, 22, 0x09},
    {textures_links, 23, 0x00},
    {textures_links, 24, 0x00},
    {textures_links, 25, 0x00},
    {textures_links, 26, 0x00},
    {textures_links, 27, 0x00},
    {textures_game, 95640, 0x04},
    {textures_game, 95641, 0x00},
    {textures_game, 95642, 0x00},
    {textures_game, 95643, 0x00},
    {textures_game, 95644, 0x00},
    {textures_game, 95645, 0xb0},
    {textures_game, 95646, 0x01},
    {textures_game, 95647, 0x38},
    {textures_game, 95648, 0x00},
    {textures_game, 95649, 0x00},
    {textures_game, 95650, 0x00},
    {textures_game, 95651, 0x00},
    {textures_game, 95652, 0x00},
    {textures_game, 95653, 0x00},
    {textures_game, 95654, 0x00},
    {textures_game, 95655, 0x00},
    {textures_game, 95697, 0x64},
    {textures_links, 0, 0x00},
    {textures_links, 1, 0x00},
    {textures_links, 2, 0x00},
    {textures_links, 3, 0x00},
    {textures_links, 4, 0x00},
    {textures_links, 5, 0x00},
    {textures_links, 6, 0x00},
    {textures_links, 7, 0x00},
    {textures_links, 8, 0x00},
    {textures_links, 9, 0x00},
    {textures_links, 10, 0x00},
    {textures_links, 11, 0x00},
    {textures_links, 12, 0xa6},
    {textures_links, 13, 0xbe},
    {textures_links, 14, 0x06},
    {textures_links, 15, 0x00},
    {textures_links, 16, 0xb2},
    {textures_links, 17, 0x8e},
    {textures_links, 18, 0x00},
    {textures_links, 19, 0x00},
};
enum TexturesCalled : uint8_t { textures_calls_count, textures_calls_allocate, textures_calls_first, textures_calls_next, textures_calls_close, textures_calls_load };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TexturesCall {
    TexturesCalled called{};
    uint8_t argument_count{};
    TexturesRef arguments[2]{};
    TexturesRef result{};
};
inline constexpr TexturesCall textures_calls[] = {
    {textures_calls_count, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {textures_calls_allocate, 2, {{-3, 0}, {-1, 0}}, {textures_links, 0}},
    {textures_calls_first, 2, {{-2, 0}, {-2, 0}}, {-1, 4294967295}},
    {textures_calls_count, 2, {{-2, 0}, {-1, 0}}, {-1, 3}},
    {textures_calls_allocate, 2, {{-3, 0}, {-1, 12}}, {textures_links, 0}},
    {textures_calls_first, 2, {{-2, 0}, {-2, 0}}, {-1, 4294967295}},
    {textures_calls_count, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {textures_calls_allocate, 2, {{-3, 0}, {-1, 4}}, {textures_links, 0}},
    {textures_calls_first, 2, {{-2, 0}, {-2, 0}}, {-1, 11}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 4294967295}},
    {textures_calls_close, 1, {{-1, 11}}, {-1, 0}},
    {textures_calls_count, 2, {{-2, 0}, {-1, 0}}, {-1, 2}},
    {textures_calls_allocate, 2, {{-3, 0}, {-1, 8}}, {textures_links, 0}},
    {textures_calls_first, 2, {{-2, 0}, {-2, 0}}, {-1, 11}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 0}},
    {textures_calls_load, 1, {{-2, 0}}, {-1, 0}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 4294967295}},
    {textures_calls_close, 1, {{-1, 11}}, {-1, 0}},
    {textures_calls_count, 2, {{-2, 0}, {-1, 0}}, {-1, 2}},
    {textures_calls_allocate, 2, {{-3, 0}, {-1, 8}}, {textures_links, 0}},
    {textures_calls_first, 2, {{-2, 0}, {-2, 0}}, {-1, 11}},
    {textures_calls_load, 1, {{-2, 0}}, {-1, 160000}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 0}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 4294967295}},
    {textures_calls_close, 1, {{-1, 11}}, {-1, 0}},
    {textures_calls_count, 2, {{-2, 0}, {-1, 0}}, {-1, 2}},
    {textures_calls_allocate, 2, {{-3, 0}, {-1, 8}}, {textures_links, 0}},
    {textures_calls_first, 2, {{-2, 0}, {-2, 0}}, {-1, 11}},
    {textures_calls_load, 1, {{-2, 0}}, {-1, 941746}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 0}},
    {textures_calls_load, 1, {{-2, 0}}, {-1, 0}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 4294967295}},
    {textures_calls_close, 1, {{-1, 11}}, {-1, 0}},
    {textures_calls_count, 2, {{-2, 0}, {-1, 0}}, {-1, 4}},
    {textures_calls_allocate, 2, {{-3, 0}, {-1, 16}}, {textures_links, 0}},
    {textures_calls_first, 2, {{-2, 0}, {-2, 0}}, {-1, 11}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 0}},
    {textures_calls_load, 1, {{-2, 0}}, {-1, 0}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 0}},
    {textures_calls_load, 1, {{-2, 0}}, {-1, 456401}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 0}},
    {textures_calls_load, 1, {{-2, 0}}, {-1, 855128}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 4294967295}},
    {textures_calls_close, 1, {{-1, 11}}, {-1, 0}},
    {textures_calls_count, 2, {{-2, 0}, {-1, 0}}, {-1, 8}},
    {textures_calls_allocate, 2, {{-3, 0}, {-1, 32}}, {textures_links, 0}},
    {textures_calls_first, 2, {{-2, 0}, {-2, 0}}, {-1, 11}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 0}},
    {textures_calls_load, 1, {{-2, 0}}, {-1, 0}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 0}},
    {textures_calls_load, 1, {{-2, 0}}, {-1, 0}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 0}},
    {textures_calls_load, 1, {{-2, 0}}, {-1, 0}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 0}},
    {textures_calls_load, 1, {{-2, 0}}, {-1, 830386}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 0}},
    {textures_calls_load, 1, {{-2, 0}}, {-1, 366901}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 0}},
    {textures_calls_load, 1, {{-2, 0}}, {-1, 595414}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 0}},
    {textures_calls_load, 1, {{-2, 0}}, {-1, 0}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 4294967295}},
    {textures_calls_close, 1, {{-1, 11}}, {-1, 0}},
    {textures_calls_count, 2, {{-2, 0}, {-1, 0}}, {-1, 5}},
    {textures_calls_allocate, 2, {{-3, 0}, {-1, 20}}, {textures_links, 0}},
    {textures_calls_first, 2, {{-2, 0}, {-2, 0}}, {-1, 11}},
    {textures_calls_load, 1, {{-2, 0}}, {-1, 0}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 0}},
    {textures_calls_load, 1, {{-2, 0}}, {-1, 0}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 0}},
    {textures_calls_load, 1, {{-2, 0}}, {-1, 0}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 0}},
    {textures_calls_load, 1, {{-2, 0}}, {-1, 442022}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 0}},
    {textures_calls_load, 1, {{-2, 0}}, {-1, 36530}},
    {textures_calls_next, 2, {{-1, 11}, {-2, 0}}, {-1, 4294967295}},
    {textures_calls_close, 1, {{-1, 11}}, {-1, 0}},
};
// End of reference cases rnqgqqyqwg.
// clang-format on

struct TextureWalk {
    const TexturesCase& row;
    const KingdomsGame& game;
    std::span<const TexturesCall> calls;
    uint32_t position{};

    TexturesCall take(TexturesCalled kind) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        const auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }

    static int32_t count(void* context, std::string_view pattern) {
        auto& walk = *static_cast<TextureWalk*>(context);
        OA_CHECK(pattern == "textures\\*.GAF");
        const auto call = walk.take(textures_calls_count);
        OA_CHECK(call.arguments[1].offset == 0);
        OA_CHECK(call.result.offset == walk.row.input_count);
        return static_cast<int32_t>(call.result.offset);
    }

    static std::vector<oa::FoundEntry> find(void* context, std::string_view pattern) {
        auto& walk = *static_cast<TextureWalk*>(context);
        OA_CHECK(pattern == "textures\\*.GAF");
        const auto allocation = walk.take(textures_calls_allocate);
        OA_CHECK(allocation.arguments[1].offset == 4 * walk.row.input_count);
        OA_CHECK(allocation.result.buffer == textures_links);
        const auto call = walk.take(textures_calls_first);
        OA_CHECK((call.result.offset == UINT32_MAX) == (walk.row.input_failed != 0));
        if (walk.row.input_failed)
            return {};
        constexpr const char* names[] = {"logos.GAF", "LOGOS.gaf", "trees.gaf", "logos2.GAF"};
        std::vector<oa::FoundEntry> entries(walk.row.input_count);
        for (uint32_t i = 0; i < walk.row.input_count; ++i)
            entries[i].name = names[i == 0 ? walk.row.input_first : walk.row.input_next];
        return entries;
    }

    void advance() {
        const auto step = take(textures_calls_next);
        ++position;
        OA_CHECK(step.arguments[0].offset == 11);
        OA_CHECK(step.result.offset == (position == row.input_count ? UINT32_MAX : 0));
    }

    static oa_ref32 load(void* context, std::string_view path) {
        auto& walk = *static_cast<TextureWalk*>(context);
        while (!walk.calls.empty() && walk.calls.front().called == textures_calls_next)
            walk.advance();
        if (walk.row.input_count == 8 && walk.row.input_first == 0 && walk.row.input_next == 3 &&
            walk.position == 4)
            OA_CHECK(walk.game.texture_percent == 42);
        const auto step = walk.take(textures_calls_load);
        const auto index = walk.position == 0 ? walk.row.input_first : walk.row.input_next;
        OA_CHECK(index == 2 || index == 3);
        OA_CHECK(path == (index == 2 ? "textures\\trees.GAF" : "textures\\logos2.GAF"));
        return static_cast<oa_ref32>(step.result.offset);
    }

    void finish() {
        if (!row.input_failed) {
            while (!calls.empty() && calls.front().called == textures_calls_next)
                advance();
            OA_CHECK(position == row.input_count);
            const auto close = take(textures_calls_close);
            OA_CHECK(close.arguments[0].offset == 11);
        }
        OA_CHECK(calls.empty());
    }
};

void check_textures() {
    for (const auto& c : textures_cases) {
        auto game = std::make_unique<KingdomsGame>();
        game->texture_count = static_cast<int32_t>(c.game_old_count);
        game->texture_list = c.game_old_list;
        game->anim_play_count = static_cast<int32_t>(c.game_play_count);
        game->anim_play_list = c.game_play_list;
        game->texture_percent = c.game_percent;
        auto expected = std::make_unique<KingdomsGame>(*game);
        std::array<oa_ref32, 8> table{};
        table.fill(0xeeeeeeeeu);
        auto* game_bytes = reinterpret_cast<uint8_t*>(expected.get());
        auto* table_bytes = reinterpret_cast<uint8_t*>(table.data());
        for (const auto& change :
             std::span{textures_changes}.subspan(c.first_change, c.change_count)) {
            if (change.buffer == textures_game)
                game_bytes[change.offset] = change.value;
            else {
                OA_CHECK(change.buffer == textures_links && change.offset < c.input_count * 4);
                table_bytes[change.offset] = change.value;
            }
        }

        TextureWalk walk{c, *game, std::span{textures_calls}.subspan(c.first_call, c.call_count)};
        std::vector<oa_ref32> links(c.input_count, 0xeeeeeeeeu);
        // The table occupies the first slot of the match.
        OA_CHECK(expected->texture_list != 0);
        expected->texture_list = 1;
        model::render_load_logo_textures(
            *game, links, 1, {&walk, TextureWalk::count, TextureWalk::find, TextureWalk::load}
        );
        walk.finish();
        OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof(KingdomsGame)) == 0);
        OA_CHECK(links.size() == c.input_count);
        if (!links.empty())
            OA_CHECK(std::memcmp(links.data(), table.data(), links.size() * sizeof(oa_ref32)) == 0);
    }
}

void installed_textures() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("unit textures"));
    store.discover(oa::kingdoms_discovery_plan());
    auto game = std::make_unique<KingdomsGame>();
    model::TextureFiles files;
    model::render_load_logo_textures(*game, files, store);
    OA_CHECK(game->texture_list == 1);
    OA_CHECK(game->texture_percent == 100);
    OA_CHECK(!files.archives.empty());
    OA_CHECK(files.links.size() == store.find("textures\\*.GAF").size());
    uint32_t opened = 0;
    for (const auto link : files.links) {
        if (!link)
            continue;
        ++opened;
        OA_CHECK(link == opened);
    }
    OA_CHECK(opened == files.archives.size());
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv))
        installed_textures();
    else
        check_textures();
    return oa::test::check_exit_status();
}
