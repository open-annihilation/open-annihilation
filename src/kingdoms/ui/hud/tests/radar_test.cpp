// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/hud/radar.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <span>

namespace {
namespace hud = oa::kingdoms::ui::hud;
namespace core = oa::kingdoms::present::core;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::oa_ref32;

// clang-format off
// Reference cases, generated: set xwnghgnkgj, 12 cases. Do not edit by hand.
enum RadarViewBuffer : int8_t { radar_view_game, radar_view_radar };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadarViewRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RadarViewCase {
    RadarViewRef widget{};
    int32_t game_scale_x{};
    int32_t game_scale_y{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t radar_x{};
    int32_t radar_y{};
    int32_t radar_left{};
    int32_t radar_top{};
    int32_t radar_width{};
    int32_t radar_height{};
    int32_t radar_camera_x{};
    int32_t radar_camera_y{};
    RadarViewRef match{};
    /// Index into radar_view_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr RadarViewCase radar_view_cases[] = {
    {{radar_view_radar, 0}, 5768, 1287, -1, -1280494947, 174301711, -1389519981, 9, 0, 50, 6, 196253112, 1197870540, {radar_view_game, 0}, 0, 8},
    {{radar_view_radar, 0}, 5044, 4054, 0, 239058471, -243133232, -1441847944, 9, 1, 3, 3, 2142712995, 676543572, {radar_view_game, 0}, 8, 8},
    {{radar_view_radar, 0}, 2388, 3935, 1, 1243847142, -2008665957, -723543065, 40, 11, 200, 253, -1199229939, -479421047, {radar_view_game, 0}, 16, 8},
    {{radar_view_radar, 0}, 1689, 5895, 128, 403841884, -320960533, 1904164485, 1, 8, 50, 211, 1380011989, -1480238726, {radar_view_game, 0}, 24, 8},
    {{radar_view_radar, 0}, 2164, 6872, 100, 2105583269, -962015602, -835209880, 47, 6, 250, 151, 658996735, -1464387885, {radar_view_game, 0}, 32, 8},
    {{radar_view_radar, 0}, 3933, 8075, -300, 1744673667, -2000461688, -1254006928, 31, 25, 197, 24, -1237175159, -1257765049, {radar_view_game, 0}, 40, 7},
    {{radar_view_radar, 0}, 2918, 87, 893067006, -206680260, 186994905, -237680062, 36, 15, 55, 120, 770760259, 144649038, {radar_view_game, 0}, 47, 8},
    {{radar_view_radar, 0}, 3557, 8077, 371347010, -2139345633, 219228063, 1173279577, 38, 6, 246, 104, 99439140, -74438536, {radar_view_game, 0}, 55, 8},
    {{radar_view_radar, 0}, 4351, 4188, -1151291921, -467226275, -1750644397, 1535250280, 40, 21, 246, 99, -1180273839, -33814674, {radar_view_game, 0}, 63, 8},
    {{radar_view_radar, 0}, 2786, 5456, -1826317536, 1950002633, -891713791, 641201269, 49, 22, 234, 248, -84863415, 1819923700, {radar_view_game, 0}, 71, 8},
    {{radar_view_radar, 0}, 6815, 5138, 1855964106, 1780396364, 2005078436, 152177678, 25, 13, 56, 1, -695443576, -1214973302, {radar_view_game, 0}, 79, 8},
    {{radar_view_radar, 0}, 1971, 6208, -747484310, -650191814, -162539033, -730362431, 0, 22, 15, 132, -1357919440, -2094361970, {radar_view_game, 0}, 87, 8},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadarViewChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RadarViewChange radar_view_changes[] = {
    {radar_view_radar, 56, 0x18},
    {radar_view_radar, 57, 0xa2},
    {radar_view_radar, 58, 0x63},
    {radar_view_radar, 59, 0x0a},
    {radar_view_radar, 60, 0x5b},
    {radar_view_radar, 61, 0x5c},
    {radar_view_radar, 62, 0x38},
    {radar_view_radar, 63, 0xad},
    {radar_view_radar, 56, 0xd9},
    {radar_view_radar, 57, 0x14},
    {radar_view_radar, 58, 0x82},
    {radar_view_radar, 59, 0xf1},
    {radar_view_radar, 60, 0x82},
    {radar_view_radar, 61, 0xd8},
    {radar_view_radar, 62, 0x11},
    {radar_view_radar, 63, 0xaa},
    {radar_view_radar, 56, 0xc3},
    {radar_view_radar, 57, 0x30},
    {radar_view_radar, 58, 0x46},
    {radar_view_radar, 59, 0x88},
    {radar_view_radar, 60, 0x2d},
    {radar_view_radar, 61, 0x1c},
    {radar_view_radar, 62, 0xe4},
    {radar_view_radar, 63, 0xd4},
    {radar_view_radar, 56, 0xef},
    {radar_view_radar, 57, 0x87},
    {radar_view_radar, 58, 0xde},
    {radar_view_radar, 59, 0xec},
    {radar_view_radar, 60, 0x30},
    {radar_view_radar, 61, 0x76},
    {radar_view_radar, 62, 0x7d},
    {radar_view_radar, 63, 0x71},
    {radar_view_radar, 56, 0xc8},
    {radar_view_radar, 57, 0xce},
    {radar_view_radar, 58, 0xa8},
    {radar_view_radar, 59, 0xc6},
    {radar_view_radar, 60, 0x14},
    {radar_view_radar, 61, 0xf7},
    {radar_view_radar, 62, 0x37},
    {radar_view_radar, 63, 0xce},
    {radar_view_radar, 56, 0x98},
    {radar_view_radar, 57, 0x60},
    {radar_view_radar, 58, 0xc3},
    {radar_view_radar, 59, 0x88},
    {radar_view_radar, 60, 0x4c},
    {radar_view_radar, 61, 0x56},
    {radar_view_radar, 62, 0x3f},
    {radar_view_radar, 56, 0xb9},
    {radar_view_radar, 57, 0x1d},
    {radar_view_radar, 58, 0x2f},
    {radar_view_radar, 59, 0x0b},
    {radar_view_radar, 60, 0xb5},
    {radar_view_radar, 61, 0x18},
    {radar_view_radar, 62, 0x7f},
    {radar_view_radar, 63, 0xf2},
    {radar_view_radar, 56, 0x6d},
    {radar_view_radar, 57, 0x1e},
    {radar_view_radar, 58, 0x16},
    {radar_view_radar, 59, 0x0d},
    {radar_view_radar, 60, 0xb0},
    {radar_view_radar, 61, 0x6c},
    {radar_view_radar, 62, 0xf0},
    {radar_view_radar, 63, 0x45},
    {radar_view_radar, 56, 0xf3},
    {radar_view_radar, 57, 0x29},
    {radar_view_radar, 58, 0xa8},
    {radar_view_radar, 59, 0x97},
    {radar_view_radar, 60, 0x2c},
    {radar_view_radar, 61, 0xaa},
    {radar_view_radar, 62, 0x85},
    {radar_view_radar, 63, 0x5b},
    {radar_view_radar, 56, 0x7b},
    {radar_view_radar, 57, 0x3d},
    {radar_view_radar, 58, 0xe5},
    {radar_view_radar, 59, 0xca},
    {radar_view_radar, 60, 0x7a},
    {radar_view_radar, 61, 0x1d},
    {radar_view_radar, 62, 0x33},
    {radar_view_radar, 63, 0x26},
    {radar_view_radar, 56, 0xae},
    {radar_view_radar, 57, 0xfb},
    {radar_view_radar, 58, 0x84},
    {radar_view_radar, 59, 0x77},
    {radar_view_radar, 60, 0xae},
    {radar_view_radar, 61, 0x55},
    {radar_view_radar, 62, 0x17},
    {radar_view_radar, 63, 0x09},
    {radar_view_radar, 56, 0xd6},
    {radar_view_radar, 57, 0xcc},
    {radar_view_radar, 58, 0x5c},
    {radar_view_radar, 59, 0xf6},
    {radar_view_radar, 60, 0x6b},
    {radar_view_radar, 61, 0xbc},
    {radar_view_radar, 62, 0x77},
    {radar_view_radar, 63, 0xd4},
};
// End of reference cases xwnghgnkgj.
// Reference cases, generated: set nmhkskwghn, 12 cases. Do not edit by hand.
enum RadarMapBuffer : int8_t { radar_map_game, radar_map_radar, radar_map_target, radar_map_source, radar_map_mapped, radar_map_picture, radar_map_coverage, radar_map_words, radar_map_tiles, radar_map_grey, radar_map_host, radar_map_device, radar_map_dispatch };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadarMapRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RadarMapCase {
    RadarMapRef widget{};
    uint8_t game_seat{};
    RadarMapRef game_words{};
    RadarMapRef game_seat0{};
    RadarMapRef game_seat1{};
    RadarMapRef game_seat2{};
    RadarMapRef game_seat3{};
    RadarMapRef game_seat4{};
    RadarMapRef game_seat5{};
    RadarMapRef game_seat6{};
    RadarMapRef game_seat7{};
    RadarMapRef game_seat8{};
    RadarMapRef game_seat9{};
    int32_t game_columns{};
    int32_t game_rows{};
    RadarMapRef game_tiles{};
    int32_t radar_left{};
    int32_t radar_top{};
    int32_t radar_width{};
    int32_t radar_height{};
    uint8_t radar_mark{};
    uint32_t radar_texture{};
    RadarMapRef radar_target{};
    RadarMapRef radar_source{};
    int32_t target_width{};
    RadarMapRef target_pixels{};
    int32_t source_width{};
    RadarMapRef source_pixels{};
    uint8_t picture_colour[54]{};
    uint8_t coverage_visible[12]{};
    uint16_t words_mapped[12]{};
    RadarMapRef tiles_grey{};
    uint8_t grey_colour[16]{};
    RadarMapRef device_table{};
    RadarMapRef match{};
    /// Index into radar_map_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radar_map_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RadarMapCase radar_map_cases[] = {
    {{radar_map_radar, 0}, 0u, {radar_map_words, 0}, {radar_map_coverage, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 6, 6, {radar_map_tiles, 0}, 0, 1, 6, 5, 0u, 2u, {radar_map_target, 0}, {radar_map_source, 0}, 8, {radar_map_mapped, 0}, 9, {radar_map_picture, 0}, {9u, 4u, 10u, 5u, 5u, 8u, 14u, 9u, 10u, 0u, 13u, 14u, 5u, 6u, 2u, 7u, 8u, 2u, 12u, 5u, 10u, 4u, 1u, 13u, 11u, 14u, 7u, 3u, 7u, 15u, 10u, 5u, 1u, 6u, 2u, 3u, 2u, 10u, 6u, 7u, 5u, 6u, 8u, 13u, 0u, 1u, 5u, 7u, 12u, 7u, 9u, 4u, 8u, 3u}, {0u, 255u, 0u, 0u, 255u, 0u, 0u, 1u, 255u, 255u, 0u, 255u}, {52979u, 33719u, 60964u, 10665u, 9214u, 30787u, 41781u, 58663u, 29217u, 47729u, 49279u, 10905u}, {radar_map_grey, 0}, {56u, 102u, 45u, 185u, 225u, 59u, 43u, 162u, 152u, 84u, 221u, 66u, 217u, 200u, 93u, 36u}, {radar_map_dispatch, 0}, {radar_map_game, 0}, 0, 0, 0, 0},
    {{radar_map_radar, 0}, 1u, {radar_map_words, 0}, {-1, 0}, {radar_map_coverage, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 7, 6, {radar_map_tiles, 0}, 0, 1, 5, 4, 1u, 3u, {radar_map_target, 0}, {radar_map_source, 0}, 8, {radar_map_mapped, 0}, 9, {radar_map_picture, 0}, {12u, 7u, 2u, 10u, 9u, 11u, 5u, 6u, 6u, 5u, 4u, 15u, 8u, 4u, 12u, 3u, 13u, 13u, 9u, 14u, 0u, 6u, 5u, 2u, 6u, 10u, 14u, 4u, 1u, 0u, 14u, 6u, 15u, 0u, 5u, 9u, 12u, 3u, 1u, 10u, 0u, 15u, 0u, 0u, 15u, 1u, 2u, 15u, 1u, 13u, 8u, 14u, 0u, 12u}, {0u, 1u, 255u, 255u, 1u, 1u, 0u, 0u, 0u, 0u, 0u, 1u}, {14156u, 22845u, 39038u, 39062u, 15287u, 20256u, 65077u, 46520u, 12899u, 7450u, 42686u, 29701u}, {radar_map_grey, 0}, {193u, 20u, 255u, 220u, 141u, 197u, 181u, 40u, 59u, 155u, 246u, 188u, 195u, 199u, 168u, 46u}, {radar_map_dispatch, 0}, {radar_map_game, 0}, 0, 21, 0, 5},
    {{radar_map_radar, 0}, 2u, {radar_map_words, 0}, {-1, 0}, {-1, 0}, {radar_map_coverage, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 7, 4, {radar_map_tiles, 0}, 2, 0, 4, 3, 2u, 4u, {radar_map_target, 0}, {radar_map_source, 0}, 8, {radar_map_mapped, 0}, 9, {radar_map_picture, 0}, {4u, 1u, 9u, 10u, 6u, 9u, 14u, 0u, 13u, 3u, 9u, 6u, 14u, 12u, 4u, 5u, 14u, 10u, 4u, 9u, 3u, 2u, 15u, 1u, 11u, 6u, 9u, 9u, 8u, 11u, 5u, 14u, 2u, 15u, 0u, 13u, 3u, 9u, 0u, 15u, 10u, 0u, 12u, 3u, 9u, 10u, 4u, 6u, 12u, 2u, 9u, 13u, 7u, 0u}, {1u, 0u, 0u, 255u, 0u, 0u, 255u, 0u, 1u, 0u, 0u, 0u}, {35633u, 9572u, 38921u, 6270u, 50987u, 44743u, 7208u, 17494u, 53697u, 12234u, 20286u, 15842u}, {radar_map_grey, 0}, {47u, 40u, 28u, 104u, 148u, 63u, 160u, 201u, 220u, 195u, 35u, 69u, 90u, 139u, 253u, 232u}, {radar_map_dispatch, 0}, {radar_map_game, 0}, 21, 13, 5, 5},
    {{radar_map_radar, 0}, 3u, {radar_map_words, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {radar_map_coverage, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 9, 4, {radar_map_tiles, 0}, 0, 1, 6, 5, 3u, 5u, {radar_map_target, 0}, {radar_map_source, 0}, 8, {radar_map_mapped, 0}, 9, {radar_map_picture, 0}, {11u, 9u, 12u, 10u, 1u, 12u, 2u, 5u, 0u, 1u, 14u, 0u, 6u, 6u, 13u, 11u, 7u, 6u, 1u, 1u, 2u, 1u, 9u, 2u, 13u, 8u, 10u, 3u, 2u, 9u, 2u, 9u, 5u, 15u, 0u, 10u, 7u, 13u, 10u, 5u, 4u, 1u, 8u, 5u, 7u, 0u, 0u, 8u, 8u, 15u, 7u, 1u, 6u, 12u}, {255u, 255u, 255u, 255u, 0u, 255u, 255u, 1u, 1u, 0u, 0u, 0u}, {56222u, 60374u, 47425u, 45533u, 60962u, 7873u, 19866u, 31988u, 57424u, 43460u, 21565u, 58774u}, {radar_map_grey, 0}, {122u, 247u, 219u, 141u, 234u, 86u, 222u, 187u, 18u, 155u, 194u, 205u, 57u, 251u, 254u, 217u}, {radar_map_dispatch, 0}, {radar_map_game, 0}, 34, 31, 10, 5},
    {{radar_map_radar, 0}, 4u, {radar_map_words, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {radar_map_coverage, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 4, 6, {radar_map_tiles, 0}, 2, 1, 5, 4, 4u, 6u, {radar_map_target, 0}, {radar_map_source, 0}, 8, {radar_map_mapped, 0}, 9, {radar_map_picture, 0}, {12u, 0u, 15u, 8u, 11u, 2u, 15u, 11u, 12u, 14u, 13u, 2u, 3u, 11u, 9u, 4u, 6u, 10u, 8u, 15u, 2u, 4u, 12u, 10u, 9u, 2u, 14u, 12u, 1u, 13u, 15u, 1u, 0u, 1u, 15u, 7u, 1u, 12u, 1u, 1u, 10u, 4u, 15u, 15u, 4u, 9u, 5u, 14u, 1u, 8u, 12u, 11u, 2u, 11u}, {1u, 0u, 255u, 1u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0u}, {17555u, 22705u, 19804u, 56740u, 18617u, 18968u, 2912u, 33672u, 3486u, 36947u, 25245u, 6665u}, {radar_map_grey, 0}, {144u, 210u, 225u, 87u, 124u, 166u, 109u, 122u, 17u, 229u, 56u, 112u, 24u, 164u, 250u, 29u}, {radar_map_dispatch, 0}, {radar_map_game, 0}, 65, 21, 15, 5},
    {{radar_map_radar, 0}, 5u, {radar_map_words, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {radar_map_coverage, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 7, 2, {radar_map_tiles, 0}, 1, 0, 4, 3, 5u, 7u, {radar_map_target, 0}, {radar_map_source, 0}, 8, {radar_map_mapped, 0}, 9, {radar_map_picture, 0}, {8u, 14u, 0u, 9u, 9u, 11u, 9u, 4u, 0u, 3u, 2u, 5u, 13u, 5u, 6u, 11u, 11u, 0u, 1u, 15u, 0u, 8u, 8u, 14u, 13u, 6u, 12u, 2u, 15u, 1u, 12u, 2u, 6u, 7u, 1u, 12u, 5u, 0u, 7u, 11u, 8u, 13u, 11u, 12u, 4u, 0u, 0u, 1u, 8u, 11u, 8u, 13u, 14u, 5u}, {0u, 0u, 255u, 255u, 0u, 1u, 1u, 0u, 0u, 1u, 0u, 0u}, {43375u, 8874u, 14525u, 53310u, 44590u, 37228u, 16344u, 22984u, 54581u, 50938u, 7876u, 48978u}, {radar_map_grey, 0}, {198u, 243u, 222u, 239u, 197u, 83u, 145u, 80u, 186u, 113u, 139u, 38u, 130u, 149u, 75u, 207u}, {radar_map_dispatch, 0}, {radar_map_game, 0}, 86, 13, 20, 5},
    {{radar_map_radar, 0}, 6u, {radar_map_words, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {radar_map_coverage, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 4, 6, {radar_map_tiles, 0}, 2, 0, 6, 5, 6u, 8u, {radar_map_target, 0}, {radar_map_source, 0}, 8, {radar_map_mapped, 0}, 9, {radar_map_picture, 0}, {4u, 5u, 15u, 0u, 7u, 1u, 2u, 2u, 8u, 14u, 8u, 7u, 9u, 13u, 14u, 15u, 0u, 0u, 3u, 3u, 13u, 0u, 9u, 12u, 1u, 6u, 14u, 15u, 12u, 0u, 14u, 3u, 2u, 15u, 11u, 12u, 0u, 9u, 9u, 7u, 3u, 11u, 6u, 0u, 15u, 10u, 5u, 7u, 9u, 9u, 0u, 3u, 3u, 12u}, {1u, 0u, 0u, 1u, 255u, 0u, 0u, 0u, 0u, 1u, 0u, 0u}, {41161u, 61671u, 28010u, 18226u, 6289u, 2583u, 22506u, 5331u, 31419u, 54853u, 20452u, 8906u}, {radar_map_grey, 0}, {175u, 28u, 156u, 157u, 159u, 173u, 222u, 29u, 50u, 40u, 150u, 179u, 244u, 62u, 132u, 73u}, {radar_map_dispatch, 0}, {radar_map_game, 0}, 99, 31, 25, 5},
    {{radar_map_radar, 0}, 7u, {radar_map_words, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {radar_map_coverage, 0}, {-1, 0}, {-1, 0}, 6, 4, {radar_map_tiles, 0}, 1, 0, 5, 4, 0u, 9u, {radar_map_target, 0}, {radar_map_source, 0}, 8, {radar_map_mapped, 0}, 9, {radar_map_picture, 0}, {8u, 9u, 2u, 9u, 11u, 15u, 6u, 9u, 3u, 11u, 12u, 7u, 12u, 12u, 4u, 6u, 15u, 5u, 1u, 8u, 13u, 8u, 12u, 2u, 12u, 12u, 6u, 5u, 6u, 5u, 0u, 0u, 2u, 6u, 14u, 7u, 8u, 13u, 9u, 1u, 5u, 12u, 1u, 3u, 13u, 13u, 4u, 14u, 8u, 0u, 8u, 5u, 3u, 10u}, {255u, 255u, 0u, 0u, 255u, 0u, 0u, 0u, 0u, 255u, 1u, 1u}, {17582u, 5789u, 24613u, 47373u, 39870u, 12864u, 2646u, 21766u, 49319u, 40222u, 45902u, 33688u}, {radar_map_grey, 0}, {228u, 242u, 149u, 36u, 169u, 162u, 246u, 244u, 40u, 79u, 154u, 83u, 32u, 255u, 199u, 52u}, {radar_map_dispatch, 0}, {radar_map_game, 0}, 130, 0, 30, 0},
    {{radar_map_radar, 0}, 8u, {radar_map_words, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {radar_map_coverage, 0}, {-1, 0}, 7, 3, {radar_map_tiles, 0}, 0, 1, 4, 3, 1u, 10u, {radar_map_target, 0}, {radar_map_source, 0}, 8, {radar_map_mapped, 0}, 9, {radar_map_picture, 0}, {15u, 0u, 12u, 2u, 12u, 3u, 3u, 15u, 14u, 4u, 10u, 1u, 4u, 9u, 4u, 13u, 6u, 13u, 2u, 12u, 0u, 7u, 4u, 7u, 11u, 13u, 14u, 4u, 2u, 2u, 1u, 9u, 12u, 2u, 4u, 9u, 0u, 4u, 14u, 10u, 11u, 6u, 5u, 12u, 12u, 5u, 6u, 2u, 0u, 2u, 9u, 13u, 14u, 13u}, {1u, 0u, 255u, 255u, 0u, 1u, 255u, 0u, 0u, 0u, 255u, 0u}, {62389u, 21259u, 19127u, 16918u, 63594u, 21663u, 39020u, 57073u, 23318u, 19789u, 15660u, 11647u}, {radar_map_grey, 0}, {160u, 219u, 164u, 95u, 32u, 58u, 26u, 70u, 132u, 189u, 37u, 196u, 190u, 224u, 33u, 149u}, {radar_map_dispatch, 0}, {radar_map_game, 0}, 130, 13, 30, 5},
    {{radar_map_radar, 0}, 9u, {radar_map_words, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {radar_map_coverage, 0}, 7, 5, {radar_map_tiles, 0}, 0, 0, 6, 5, 2u, 11u, {radar_map_target, 0}, {radar_map_source, 0}, 8, {radar_map_mapped, 0}, 9, {radar_map_picture, 0}, {14u, 4u, 12u, 10u, 1u, 13u, 3u, 9u, 4u, 6u, 2u, 13u, 1u, 14u, 13u, 7u, 15u, 9u, 4u, 11u, 9u, 3u, 8u, 13u, 10u, 0u, 7u, 7u, 10u, 3u, 3u, 6u, 14u, 12u, 6u, 8u, 4u, 2u, 15u, 13u, 7u, 8u, 3u, 7u, 6u, 5u, 6u, 8u, 6u, 11u, 3u, 5u, 8u, 10u}, {255u, 0u, 0u, 0u, 0u, 0u, 1u, 255u, 255u, 1u, 255u, 0u}, {53090u, 37860u, 7475u, 54048u, 41315u, 42561u, 3091u, 18658u, 34352u, 30631u, 32770u, 32437u}, {radar_map_grey, 0}, {43u, 51u, 76u, 23u, 56u, 241u, 107u, 187u, 86u, 65u, 68u, 249u, 135u, 183u, 209u, 167u}, {radar_map_dispatch, 0}, {radar_map_game, 0}, 143, 31, 35, 5},
    {{radar_map_radar, 0}, 0u, {radar_map_words, 0}, {radar_map_coverage, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 5, 5, {radar_map_tiles, 0}, 2, 0, 5, 4, 3u, 12u, {radar_map_target, 0}, {radar_map_source, 0}, 8, {radar_map_mapped, 0}, 9, {radar_map_picture, 0}, {4u, 2u, 0u, 15u, 15u, 6u, 0u, 0u, 6u, 10u, 9u, 6u, 12u, 9u, 2u, 15u, 10u, 9u, 9u, 6u, 4u, 13u, 9u, 13u, 14u, 8u, 5u, 5u, 1u, 0u, 0u, 6u, 4u, 12u, 2u, 1u, 11u, 0u, 8u, 14u, 12u, 0u, 12u, 7u, 3u, 10u, 5u, 2u, 7u, 2u, 1u, 5u, 8u, 5u}, {0u, 0u, 255u, 255u, 1u, 0u, 0u, 1u, 255u, 1u, 1u, 0u}, {59877u, 44579u, 61617u, 14991u, 23696u, 18180u, 57512u, 4327u, 52251u, 23518u, 17231u, 17420u}, {radar_map_grey, 0}, {133u, 90u, 249u, 18u, 185u, 45u, 134u, 196u, 38u, 234u, 250u, 162u, 28u, 239u, 85u, 155u}, {radar_map_dispatch, 0}, {radar_map_game, 0}, 174, 21, 40, 5},
    {{radar_map_radar, 0}, 1u, {radar_map_words, 0}, {-1, 0}, {radar_map_coverage, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 8, 3, {radar_map_tiles, 0}, 1, 1, 4, 3, 4u, 13u, {radar_map_target, 0}, {radar_map_source, 0}, 8, {radar_map_mapped, 0}, 9, {radar_map_picture, 0}, {15u, 2u, 8u, 8u, 0u, 13u, 11u, 9u, 5u, 10u, 7u, 12u, 8u, 11u, 15u, 5u, 1u, 2u, 1u, 5u, 12u, 11u, 6u, 13u, 1u, 15u, 12u, 12u, 5u, 4u, 12u, 12u, 8u, 7u, 7u, 14u, 13u, 2u, 5u, 2u, 7u, 11u, 2u, 6u, 6u, 6u, 7u, 4u, 12u, 10u, 13u, 1u, 7u, 3u}, {0u, 1u, 0u, 1u, 0u, 0u, 0u, 1u, 1u, 255u, 255u, 0u}, {47812u, 1090u, 31041u, 50299u, 48347u, 55655u, 7411u, 3u, 34457u, 41287u, 23680u, 41173u}, {radar_map_grey, 0}, {215u, 114u, 19u, 182u, 200u, 31u, 61u, 126u, 243u, 164u, 199u, 130u, 202u, 239u, 48u, 119u}, {radar_map_dispatch, 0}, {radar_map_game, 0}, 195, 13, 45, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadarMapChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RadarMapChange radar_map_changes[] = {
    {radar_map_radar, 72, 0x00},
    {radar_map_mapped, 8, 0x00},
    {radar_map_mapped, 9, 0x00},
    {radar_map_mapped, 10, 0x00},
    {radar_map_mapped, 11, 0x00},
    {radar_map_mapped, 12, 0x04},
    {radar_map_mapped, 16, 0x00},
    {radar_map_mapped, 17, 0x00},
    {radar_map_mapped, 18, 0x00},
    {radar_map_mapped, 19, 0x00},
    {radar_map_mapped, 20, 0x05},
    {radar_map_mapped, 24, 0x04},
    {radar_map_mapped, 25, 0x01},
    {radar_map_mapped, 26, 0x00},
    {radar_map_mapped, 27, 0x0e},
    {radar_map_mapped, 28, 0x00},
    {radar_map_mapped, 32, 0x00},
    {radar_map_mapped, 33, 0x00},
    {radar_map_mapped, 34, 0x00},
    {radar_map_mapped, 35, 0x00},
    {radar_map_mapped, 36, 0xc1},
    {radar_map_radar, 72, 0x00},
    {radar_map_mapped, 2, 0x00},
    {radar_map_mapped, 3, 0x00},
    {radar_map_mapped, 4, 0xa0},
    {radar_map_mapped, 5, 0x00},
    {radar_map_mapped, 10, 0x00},
    {radar_map_mapped, 11, 0x00},
    {radar_map_mapped, 12, 0x5a},
    {radar_map_mapped, 13, 0x00},
    {radar_map_mapped, 18, 0x03},
    {radar_map_mapped, 19, 0x02},
    {radar_map_mapped, 20, 0x00},
    {radar_map_mapped, 21, 0x28},
    {radar_map_radar, 72, 0x00},
    {radar_map_mapped, 8, 0x01},
    {radar_map_mapped, 9, 0x0e},
    {radar_map_mapped, 10, 0x00},
    {radar_map_mapped, 11, 0x00},
    {radar_map_mapped, 12, 0x00},
    {radar_map_mapped, 13, 0x0d},
    {radar_map_mapped, 16, 0x01},
    {radar_map_mapped, 17, 0x01},
    {radar_map_mapped, 18, 0x00},
    {radar_map_mapped, 19, 0x00},
    {radar_map_mapped, 20, 0x00},
    {radar_map_mapped, 21, 0x02},
    {radar_map_mapped, 24, 0x03},
    {radar_map_mapped, 25, 0x02},
    {radar_map_mapped, 26, 0x00},
    {radar_map_mapped, 27, 0x00},
    {radar_map_mapped, 28, 0x00},
    {radar_map_mapped, 29, 0x05},
    {radar_map_mapped, 32, 0x00},
    {radar_map_mapped, 33, 0x00},
    {radar_map_mapped, 34, 0x00},
    {radar_map_mapped, 35, 0x05},
    {radar_map_mapped, 36, 0x04},
    {radar_map_mapped, 37, 0x00},
    {radar_map_mapped, 40, 0x00},
    {radar_map_mapped, 41, 0x00},
    {radar_map_mapped, 42, 0x00},
    {radar_map_mapped, 43, 0x08},
    {radar_map_mapped, 44, 0x0f},
    {radar_map_mapped, 45, 0x00},
    {radar_map_radar, 72, 0x00},
    {radar_map_mapped, 10, 0x02},
    {radar_map_mapped, 11, 0x03},
    {radar_map_mapped, 12, 0x0b},
    {radar_map_mapped, 13, 0xe5},
    {radar_map_mapped, 14, 0x7c},
    {radar_map_mapped, 18, 0x02},
    {radar_map_mapped, 19, 0x04},
    {radar_map_mapped, 20, 0x0c},
    {radar_map_mapped, 21, 0x38},
    {radar_map_mapped, 22, 0xe5},
    {radar_map_mapped, 26, 0x0d},
    {radar_map_mapped, 27, 0x0f},
    {radar_map_mapped, 28, 0x01},
    {radar_map_mapped, 29, 0x00},
    {radar_map_mapped, 30, 0x00},
    {radar_map_mapped, 34, 0xd2},
    {radar_map_mapped, 35, 0xd2},
    {radar_map_mapped, 36, 0x38},
    {radar_map_mapped, 37, 0x04},
    {radar_map_mapped, 38, 0x0f},
    {radar_map_radar, 72, 0x00},
    {radar_map_mapped, 1, 0x4b},
    {radar_map_mapped, 2, 0xc6},
    {radar_map_mapped, 3, 0x71},
    {radar_map_mapped, 4, 0x09},
    {radar_map_mapped, 9, 0xde},
    {radar_map_mapped, 10, 0x53},
    {radar_map_mapped, 11, 0x95},
    {radar_map_mapped, 12, 0x05},
    {radar_map_mapped, 17, 0xcf},
    {radar_map_mapped, 18, 0xc6},
    {radar_map_mapped, 19, 0xba},
    {radar_map_mapped, 20, 0x08},
    {radar_map_radar, 72, 0x00},
    {radar_map_mapped, 2, 0x0f},
    {radar_map_mapped, 3, 0x00},
    {radar_map_mapped, 4, 0x07},
    {radar_map_mapped, 5, 0x1c},
    {radar_map_mapped, 6, 0x9c},
    {radar_map_mapped, 7, 0x9c},
    {radar_map_mapped, 10, 0x07},
    {radar_map_mapped, 11, 0x09},
    {radar_map_mapped, 12, 0x0d},
    {radar_map_mapped, 13, 0x84},
    {radar_map_mapped, 14, 0x49},
    {radar_map_mapped, 15, 0xaf},
    {radar_map_mapped, 18, 0x3e},
    {radar_map_mapped, 19, 0xaf},
    {radar_map_mapped, 20, 0x28},
    {radar_map_mapped, 21, 0x00},
    {radar_map_mapped, 22, 0x00},
    {radar_map_mapped, 23, 0x00},
    {radar_map_mapped, 26, 0xaf},
    {radar_map_mapped, 27, 0x84},
    {radar_map_mapped, 28, 0x9d},
    {radar_map_mapped, 29, 0x00},
    {radar_map_mapped, 30, 0x00},
    {radar_map_mapped, 31, 0x00},
    {radar_map_mapped, 34, 0x00},
    {radar_map_mapped, 35, 0x00},
    {radar_map_mapped, 36, 0x00},
    {radar_map_mapped, 37, 0x00},
    {radar_map_mapped, 38, 0x00},
    {radar_map_mapped, 39, 0x00},
    {radar_map_radar, 72, 0x00},
    {radar_map_mapped, 8, 0x04},
    {radar_map_mapped, 9, 0x0a},
    {radar_map_mapped, 10, 0xdb},
    {radar_map_mapped, 11, 0x00},
    {radar_map_mapped, 16, 0x02},
    {radar_map_mapped, 17, 0x0c},
    {radar_map_mapped, 18, 0xa0},
    {radar_map_mapped, 19, 0x00},
    {radar_map_mapped, 24, 0x04},
    {radar_map_mapped, 25, 0x02},
    {radar_map_mapped, 26, 0xa4},
    {radar_map_mapped, 27, 0x00},
    {radar_map_radar, 72, 0x00},
    {radar_map_mapped, 0, 0x0e},
    {radar_map_mapped, 1, 0x04},
    {radar_map_mapped, 2, 0x87},
    {radar_map_mapped, 3, 0x44},
    {radar_map_mapped, 4, 0x00},
    {radar_map_mapped, 5, 0x00},
    {radar_map_mapped, 8, 0x06},
    {radar_map_mapped, 9, 0x02},
    {radar_map_mapped, 10, 0xb7},
    {radar_map_mapped, 11, 0x33},
    {radar_map_mapped, 12, 0x00},
    {radar_map_mapped, 13, 0x00},
    {radar_map_mapped, 16, 0x04},
    {radar_map_mapped, 17, 0x0b},
    {radar_map_mapped, 18, 0x41},
    {radar_map_mapped, 19, 0x17},
    {radar_map_mapped, 20, 0x00},
    {radar_map_mapped, 21, 0x00},
    {radar_map_mapped, 24, 0xbb},
    {radar_map_mapped, 25, 0x44},
    {radar_map_mapped, 26, 0x00},
    {radar_map_mapped, 27, 0x00},
    {radar_map_mapped, 28, 0x6b},
    {radar_map_mapped, 29, 0xd1},
    {radar_map_mapped, 32, 0x38},
    {radar_map_mapped, 33, 0x4c},
    {radar_map_mapped, 34, 0x00},
    {radar_map_mapped, 35, 0x00},
    {radar_map_mapped, 36, 0xbb},
    {radar_map_mapped, 37, 0x56},
    {radar_map_radar, 72, 0x00},
    {radar_map_mapped, 2, 0x85},
    {radar_map_mapped, 3, 0x9b},
    {radar_map_mapped, 4, 0x9b},
    {radar_map_mapped, 5, 0x86},
    {radar_map_mapped, 6, 0x85},
    {radar_map_mapped, 10, 0x86},
    {radar_map_mapped, 11, 0x1c},
    {radar_map_mapped, 12, 0xea},
    {radar_map_mapped, 13, 0xf9},
    {radar_map_mapped, 14, 0x9b},
    {radar_map_mapped, 18, 0x04},
    {radar_map_mapped, 19, 0x0d},
    {radar_map_mapped, 20, 0x09},
    {radar_map_mapped, 21, 0x0d},
    {radar_map_mapped, 22, 0x0e},
    {radar_map_mapped, 26, 0x00},
    {radar_map_mapped, 27, 0x00},
    {radar_map_mapped, 28, 0x06},
    {radar_map_mapped, 29, 0x04},
    {radar_map_mapped, 30, 0x0c},
    {radar_map_radar, 72, 0x00},
    {radar_map_mapped, 9, 0x00},
    {radar_map_mapped, 10, 0x0c},
    {radar_map_mapped, 11, 0x00},
    {radar_map_mapped, 12, 0x0b},
    {radar_map_mapped, 17, 0x00},
    {radar_map_mapped, 18, 0x0c},
    {radar_map_mapped, 19, 0x00},
    {radar_map_mapped, 20, 0x06},
    {radar_map_mapped, 25, 0x00},
    {radar_map_mapped, 26, 0x04},
    {radar_map_mapped, 27, 0x00},
    {radar_map_mapped, 28, 0x0c},
};
enum RadarMapCalled : uint8_t { radar_map_calls_get_host, radar_map_calls_get_device, radar_map_calls_upload, radar_map_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadarMapCall {
    RadarMapCalled called{};
    uint8_t argument_count{};
    RadarMapRef arguments[2]{};
    RadarMapRef result{};
};
inline constexpr RadarMapCall radar_map_calls[] = {
    {radar_map_calls_get_host, 0, {}, {radar_map_host, 0}},
    {radar_map_calls_get_device, 1, {{radar_map_host, 0}}, {radar_map_device, 0}},
    {radar_map_calls_upload, 2, {{radar_map_device, 0}, {-1, 3}}, {-1, 0}},
    {radar_map_calls_get_host, 0, {}, {radar_map_host, 0}},
    {radar_map_calls_release, 1, {{radar_map_host, 0}}, {-1, 0}},
    {radar_map_calls_get_host, 0, {}, {radar_map_host, 0}},
    {radar_map_calls_get_device, 1, {{radar_map_host, 0}}, {radar_map_device, 0}},
    {radar_map_calls_upload, 2, {{radar_map_device, 0}, {-1, 4}}, {-1, 0}},
    {radar_map_calls_get_host, 0, {}, {radar_map_host, 0}},
    {radar_map_calls_release, 1, {{radar_map_host, 0}}, {-1, 0}},
    {radar_map_calls_get_host, 0, {}, {radar_map_host, 0}},
    {radar_map_calls_get_device, 1, {{radar_map_host, 0}}, {radar_map_device, 0}},
    {radar_map_calls_upload, 2, {{radar_map_device, 0}, {-1, 5}}, {-1, 0}},
    {radar_map_calls_get_host, 0, {}, {radar_map_host, 0}},
    {radar_map_calls_release, 1, {{radar_map_host, 0}}, {-1, 0}},
    {radar_map_calls_get_host, 0, {}, {radar_map_host, 0}},
    {radar_map_calls_get_device, 1, {{radar_map_host, 0}}, {radar_map_device, 0}},
    {radar_map_calls_upload, 2, {{radar_map_device, 0}, {-1, 6}}, {-1, 0}},
    {radar_map_calls_get_host, 0, {}, {radar_map_host, 0}},
    {radar_map_calls_release, 1, {{radar_map_host, 0}}, {-1, 0}},
    {radar_map_calls_get_host, 0, {}, {radar_map_host, 0}},
    {radar_map_calls_get_device, 1, {{radar_map_host, 0}}, {radar_map_device, 0}},
    {radar_map_calls_upload, 2, {{radar_map_device, 0}, {-1, 7}}, {-1, 0}},
    {radar_map_calls_get_host, 0, {}, {radar_map_host, 0}},
    {radar_map_calls_release, 1, {{radar_map_host, 0}}, {-1, 0}},
    {radar_map_calls_get_host, 0, {}, {radar_map_host, 0}},
    {radar_map_calls_get_device, 1, {{radar_map_host, 0}}, {radar_map_device, 0}},
    {radar_map_calls_upload, 2, {{radar_map_device, 0}, {-1, 8}}, {-1, 0}},
    {radar_map_calls_get_host, 0, {}, {radar_map_host, 0}},
    {radar_map_calls_release, 1, {{radar_map_host, 0}}, {-1, 0}},
    {radar_map_calls_get_host, 0, {}, {radar_map_host, 0}},
    {radar_map_calls_get_device, 1, {{radar_map_host, 0}}, {radar_map_device, 0}},
    {radar_map_calls_upload, 2, {{radar_map_device, 0}, {-1, 10}}, {-1, 0}},
    {radar_map_calls_get_host, 0, {}, {radar_map_host, 0}},
    {radar_map_calls_release, 1, {{radar_map_host, 0}}, {-1, 0}},
    {radar_map_calls_get_host, 0, {}, {radar_map_host, 0}},
    {radar_map_calls_get_device, 1, {{radar_map_host, 0}}, {radar_map_device, 0}},
    {radar_map_calls_upload, 2, {{radar_map_device, 0}, {-1, 11}}, {-1, 0}},
    {radar_map_calls_get_host, 0, {}, {radar_map_host, 0}},
    {radar_map_calls_release, 1, {{radar_map_host, 0}}, {-1, 0}},
    {radar_map_calls_get_host, 0, {}, {radar_map_host, 0}},
    {radar_map_calls_get_device, 1, {{radar_map_host, 0}}, {radar_map_device, 0}},
    {radar_map_calls_upload, 2, {{radar_map_device, 0}, {-1, 12}}, {-1, 0}},
    {radar_map_calls_get_host, 0, {}, {radar_map_host, 0}},
    {radar_map_calls_release, 1, {{radar_map_host, 0}}, {-1, 0}},
    {radar_map_calls_get_host, 0, {}, {radar_map_host, 0}},
    {radar_map_calls_get_device, 1, {{radar_map_host, 0}}, {radar_map_device, 0}},
    {radar_map_calls_upload, 2, {{radar_map_device, 0}, {-1, 13}}, {-1, 0}},
    {radar_map_calls_get_host, 0, {}, {radar_map_host, 0}},
    {radar_map_calls_release, 1, {{radar_map_host, 0}}, {-1, 0}},
};
// End of reference cases nmhkskwghn.
// clang-format on

// clang-format off
// Reference cases, generated: set sqzwhnnwnj, 10 cases. Do not edit by hand.
enum RadarWorldBuffer : int8_t { radar_world_game, radar_world_radar, radar_world_cursor, radar_world_world };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadarWorldRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RadarWorldCase {
    const char* name{};
    RadarWorldRef widget{};
    RadarWorldRef mouse{};
    RadarWorldRef out_x{};
    RadarWorldRef out_y{};
    int32_t game_scale_x{};
    int32_t game_scale_y{};
    int32_t radar_x{};
    int32_t radar_y{};
    int32_t radar_left{};
    int32_t radar_top{};
    int32_t radar_width{};
    int32_t radar_height{};
    int32_t cursor_x{};
    int32_t cursor_y{};
    RadarWorldRef match{};
    /// Index into radar_world_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr RadarWorldCase radar_world_cases[] = {
    {"upper left", {radar_world_radar, 0}, {radar_world_cursor, 0}, {radar_world_world, 0}, {radar_world_world, 4}, 6144, 4608, 27, 53, 6, 12, 120, 90, 33, 65, {radar_world_game, 0}, 0, 0},
    {"lower right", {radar_world_radar, 0}, {radar_world_cursor, 0}, {radar_world_world, 0}, {radar_world_world, 4}, 6144, 4608, 27, 53, 6, 12, 120, 90, 153, 155, {radar_world_game, 0}, 0, 2},
    {"interior", {radar_world_radar, 0}, {radar_world_cursor, 0}, {radar_world_world, 0}, {radar_world_world, 4}, 6144, 4608, 27, 53, 6, 12, 120, 90, 109, 112, {radar_world_game, 0}, 2, 4},
    {"negative fractions", {radar_world_radar, 0}, {radar_world_cursor, 0}, {radar_world_world, 0}, {radar_world_world, 4}, 6144, 4608, 27, 53, 6, 12, 119, 91, 25, 50, {radar_world_game, 0}, 6, 8},
    {"outside", {radar_world_radar, 0}, {radar_world_cursor, 0}, {radar_world_world, 0}, {radar_world_world, 4}, 3168, 2640, 100, -50, 4, 10, 138, 165, 72, 400, {radar_world_game, 0}, 14, 6},
    {"fractional scale", {radar_world_radar, 0}, {radar_world_cursor, 0}, {radar_world_world, 0}, {radar_world_world, 4}, 202, 235, 25, 52, 1, 1, 340, 471, 27, 55, {radar_world_game, 0}, 20, 0},
    {"wrapped product", {radar_world_radar, 0}, {radar_world_cursor, 0}, {radar_world_world, 0}, {radar_world_world, 4}, 60001, 37091, 433, 377, 18, 23, 339, 266, 75644, 173455, {radar_world_game, 0}, 20, 6},
    {"wrapped difference", {radar_world_radar, 0}, {radar_world_cursor, 0}, {radar_world_world, 0}, {radar_world_world, 4}, 3501, 2291, -547, 523, 9, 7, 83, 129, 2147483645, -2147483646, {radar_world_game, 0}, 26, 7},
    {"negative divisors", {radar_world_radar, 0}, {radar_world_cursor, 0}, {radar_world_world, 0}, {radar_world_world, 4}, 3001, 2087, 74, 33, 14, 7, -170, -201, 52, 95, {radar_world_game, 0}, 33, 6},
    {"signed map spans", {radar_world_radar, 0}, {radar_world_cursor, 0}, {radar_world_world, 0}, {radar_world_world, 4}, -715, -599, -189, -97, 23, 9, 83, 127, -115, 87, {radar_world_game, 0}, 39, 8},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadarWorldChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RadarWorldChange radar_world_changes[] = {
    {radar_world_world, 1, 0x18},
    {radar_world_world, 5, 0x12},
    {radar_world_world, 0, 0x33},
    {radar_world_world, 1, 0x0f},
    {radar_world_world, 4, 0x66},
    {radar_world_world, 5, 0x09},
    {radar_world_world, 0, 0x63},
    {radar_world_world, 1, 0xfe},
    {radar_world_world, 2, 0xff},
    {radar_world_world, 3, 0xff},
    {radar_world_world, 4, 0x09},
    {radar_world_world, 5, 0xfd},
    {radar_world_world, 6, 0xff},
    {radar_world_world, 7, 0xff},
    {radar_world_world, 0, 0x22},
    {radar_world_world, 1, 0xfd},
    {radar_world_world, 2, 0xff},
    {radar_world_world, 3, 0xff},
    {radar_world_world, 4, 0x80},
    {radar_world_world, 5, 0x1b},
    {radar_world_world, 0, 0xdd},
    {radar_world_world, 1, 0xc0},
    {radar_world_world, 2, 0x09},
    {radar_world_world, 4, 0x8d},
    {radar_world_world, 5, 0xd4},
    {radar_world_world, 6, 0x79},
    {radar_world_world, 0, 0x96},
    {radar_world_world, 1, 0x8c},
    {radar_world_world, 2, 0x75},
    {radar_world_world, 3, 0xfe},
    {radar_world_world, 4, 0x56},
    {radar_world_world, 5, 0xdf},
    {radar_world_world, 6, 0xfd},
    {radar_world_world, 0, 0x7b},
    {radar_world_world, 1, 0x02},
    {radar_world_world, 4, 0xc5},
    {radar_world_world, 5, 0xfd},
    {radar_world_world, 6, 0xff},
    {radar_world_world, 7, 0xff},
    {radar_world_world, 0, 0x49},
    {radar_world_world, 1, 0xfe},
    {radar_world_world, 2, 0xff},
    {radar_world_world, 3, 0xff},
    {radar_world_world, 4, 0xc7},
    {radar_world_world, 5, 0xfc},
    {radar_world_world, 6, 0xff},
    {radar_world_world, 7, 0xff},
};
// End of reference cases sqzwhnnwnj.
// clang-format on

/// Applies a recorded change to the expected copy only.
template <class Record, class Change>
void apply(Record& record, const Change& change) {
    auto bytes = std::as_writable_bytes(std::span{&record, 1});
    OA_CHECK(change.offset < bytes.size());
    if (change.offset < bytes.size())
        bytes[change.offset] = static_cast<std::byte>(change.value);
}

template <class Case>
hud::Radar widget(const Case& sample) {
    hud::Radar radar{};
    auto& panel = radar.blink.panel;
    panel.inset_x = sample.radar_left;
    panel.inset_y = sample.radar_top;
    panel.map_width = sample.radar_width;
    panel.map_height = sample.radar_height;
    return radar;
}

void view_cases() {
    for (const auto& c : radar_view_cases) {
        KingdomsGame game{};
        game.screen_div_x = c.game_scale_x;
        game.screen_div_y = c.game_scale_y;
        game.view_x = c.game_view_x;
        game.view_y = c.game_view_y;
        auto radar = widget(c);
        auto& panel = radar.blink.panel;
        panel.x = c.radar_x;
        panel.y = c.radar_y;
        panel.camera_x = c.radar_camera_x;
        panel.camera_y = c.radar_camera_y;
        auto expected = radar;
        for (const auto& change :
             std::span{radar_view_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == radar_view_radar);
            apply(expected, change);
        }
        hud::render_project_view_to_widget(game, radar);
        OA_CHECK(std::memcmp(&expected, &radar, sizeof radar) == 0);
    }
}

void pointer_cases() {
    for (const auto& c : radar_world_cases) {
        KingdomsGame game{};
        game.screen_div_x = c.game_scale_x;
        game.screen_div_y = c.game_scale_y;
        auto radar = widget(c);
        auto& panel = radar.blink.panel;
        panel.x = c.radar_x;
        panel.y = c.radar_y;
        core::PicturePoint expected{};
        for (const auto& change :
             std::span{radar_world_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == radar_world_world);
            apply(expected, change);
        }
        const auto point =
            hud::render_project_widget_to_world(game, panel, {c.cursor_x, c.cursor_y});
        OA_CHECK(point.x == expected.x);
        OA_CHECK(point.y == expected.y);
    }
}

struct Pictures {
    core::PictureSurface target{};
    core::PictureSurface source{};
    std::array<uint8_t, 48> mapped{};
    std::array<uint8_t, 54> picture{};
    std::span<const RadarMapCall> calls{};

    static core::PictureSurface& surface(void* context, oa_ref32 slot) {
        auto& p = *static_cast<Pictures*>(context);
        OA_CHECK(slot == radar_map_target || slot == radar_map_source);
        return slot == radar_map_target ? p.target : p.source;
    }

    static uint8_t* resolve(void* context, oa_ref32 slot) {
        auto& p = *static_cast<Pictures*>(context);
        OA_CHECK(slot == radar_map_mapped || slot == radar_map_picture);
        return slot == radar_map_mapped ? p.mapped.data() : p.picture.data();
    }

    static void upload(void* context, oa_ref32 texture) {
        auto& p = *static_cast<Pictures*>(context);
        const auto trace = p.calls;
        OA_CHECK(trace.size() == 5);
        if (trace.size() != 5)
            return;
        OA_CHECK(trace[0].called == radar_map_calls_get_host);
        OA_CHECK(trace[1].called == radar_map_calls_get_device);
        OA_CHECK(trace[1].arguments[0].buffer == trace[0].result.buffer);
        OA_CHECK(trace[2].called == radar_map_calls_upload);
        OA_CHECK(trace[2].arguments[0].buffer == trace[1].result.buffer);
        OA_CHECK(trace[2].arguments[1].offset == texture);
        OA_CHECK(trace[3].called == radar_map_calls_get_host);
        OA_CHECK(trace[4].called == radar_map_calls_release);
        OA_CHECK(trace[4].arguments[0].buffer == trace[3].result.buffer);
        p.calls = {};
    }
};

void map_cases() {
    for (auto c : radar_map_cases) {
        KingdomsGame game{};
        game.map_tiles_x = c.game_columns;
        game.map_tiles_y = c.game_rows;
        game.periodic_seat = c.game_seat;
        auto radar = widget(c);
        radar.blink.mark = c.radar_mark;
        radar.mapped_texture = c.radar_texture;
        radar.mapped_surface = static_cast<oa_ref32>(c.radar_target.buffer);
        radar.picture_surface = static_cast<oa_ref32>(c.radar_source.buffer);
        oa::kingdoms::sim::visibility::SightBuffers sight{};
        sight.grid = c.words_mapped;
        sight.los[game.periodic_seat] = c.coverage_visible;
        Pictures images{};
        images.target.width = c.target_width;
        images.target.height = 6;
        images.target.pixels = static_cast<oa_ref32>(c.target_pixels.buffer);
        images.source.width = c.source_width;
        images.source.height = 6;
        images.source.pixels = static_cast<oa_ref32>(c.source_pixels.buffer);
        images.calls = std::span{radar_map_calls}.subspan(c.first_call, c.call_count);
        images.mapped.fill(0xc5);
        std::copy_n(c.picture_colour, images.picture.size(), images.picture.begin());
        auto expected = radar;
        auto pixels = images.mapped;
        for (const auto& change :
             std::span{radar_map_changes}.subspan(c.first_change, c.change_count)) {
            if (change.buffer == radar_map_radar)
                apply(expected, change);
            else {
                OA_CHECK(change.buffer == radar_map_mapped);
                apply(pixels, change);
            }
        }
        const hud::RadarDisplay display{
            {&images, Pictures::resolve, nullptr}, &images, Pictures::surface, Pictures::upload
        };
        hud::radar_fill_mapped(game, radar, sight, c.grey_colour, display);
        OA_CHECK(images.calls.empty());
        OA_CHECK(images.mapped == pixels);
        OA_CHECK(std::memcmp(&expected, &radar, sizeof radar) == 0);
    }
}

// clang-format off
// Reference cases, generated: set yngryrnswq, 20 cases. Do not edit by hand.
enum RadarPlotBuffer : int8_t { radar_plot_game, radar_plot_radar, radar_plot_options, radar_plot_prefs, radar_plot_settings, radar_plot_words, radar_plot_coverage, radar_plot_blue, radar_plot_red, radar_plot_units, radar_plot_traits, radar_plot_plots, radar_plot_shots, radar_plot_types, radar_plot_surface, radar_plot_pixels, radar_plot_sprite, radar_plot_ink, radar_plot_host, radar_plot_device, radar_plot_dispatch };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadarPlotRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RadarPlotCase {
    RadarPlotRef widget{};
    int32_t game_scale_x{};
    int32_t game_scale_y{};
    uint8_t game_seat{};
    RadarPlotRef game_words{};
    RadarPlotRef game_los{};
    uint32_t game_pitch{};
    uint32_t game_rows{};
    RadarPlotRef game_blue{};
    RadarPlotRef game_red{};
    RadarPlotRef game_begin{};
    RadarPlotRef game_end{};
    RadarPlotRef game_plots{};
    int32_t game_count{};
    uint16_t game_hover{};
    int32_t radar_x{};
    int32_t radar_y{};
    int32_t radar_left{};
    int32_t radar_top{};
    int32_t radar_width{};
    int32_t radar_height{};
    uint8_t radar_blink{};
    uint8_t radar_expanded{};
    uint32_t radar_texture{};
    RadarPlotRef radar_surface{};
    uint32_t radar_blips[5]{};
    uint32_t radar_highlights[5]{};
    RadarPlotRef options_prefs{};
    RadarPlotRef options_settings{};
    uint8_t prefs_reveal{};
    uint8_t settings_los{};
    uint8_t settings_mapping{};
    uint16_t words_bits[12]{};
    uint8_t coverage_value[12]{};
    uint8_t blue_index{};
    uint8_t red_index{};
    uint16_t units_slot0{};
    uint32_t units_carrier0{};
    RadarPlotRef units_def0{};
    uint8_t units_seat0{};
    uint8_t units_hit0{};
    uint32_t units_flags0{};
    int32_t units_x0{};
    int32_t units_y0{};
    int32_t units_z0{};
    uint16_t units_slot1{};
    uint32_t units_carrier1{};
    RadarPlotRef units_def1{};
    uint8_t units_seat1{};
    uint8_t units_hit1{};
    uint32_t units_flags1{};
    int32_t units_x1{};
    int32_t units_y1{};
    int32_t units_z1{};
    uint16_t units_slot2{};
    uint32_t units_carrier2{};
    RadarPlotRef units_def2{};
    uint8_t units_seat2{};
    uint8_t units_hit2{};
    uint32_t units_flags2{};
    int32_t units_x2{};
    int32_t units_y2{};
    int32_t units_z2{};
    uint32_t traits_flags0{};
    uint32_t traits_flags1{};
    uint32_t traits_flags2{};
    RadarPlotRef shots_type0{};
    uint8_t shots_owner0{};
    int32_t shots_x0{};
    int32_t shots_y0{};
    int32_t shots_z0{};
    RadarPlotRef shots_type1{};
    uint8_t shots_owner1{};
    int32_t shots_x1{};
    int32_t shots_y1{};
    int32_t shots_z1{};
    uint32_t types_flags0{};
    uint32_t types_flags1{};
    int32_t surface_dims[3]{};
    RadarPlotRef surface_plane{};
    int32_t surface_clip[4]{};
    uint32_t surface_flags{};
    uint16_t sprite_w{};
    uint16_t sprite_h{};
    RadarPlotRef sprite_data{};
    uint8_t ink_colour{};
    RadarPlotRef device_table{};
    RadarPlotRef match{};
    RadarPlotRef session{};
    int32_t count{};
    RadarPlotRef list{};
    bool count_written{};
    int32_t count_after{};
    /// Index into radar_plot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radar_plot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RadarPlotCase radar_plot_cases[] = {
    {{radar_plot_radar, 0}, 128, 96, 0u, {radar_plot_words, 0}, {radar_plot_coverage, 0}, 4u, 3u, {radar_plot_blue, 0}, {radar_plot_red, 0}, {radar_plot_units, 0}, {radar_plot_units, 624}, {radar_plot_plots, 0}, -7, 0u, 25, -36, 1, 1, 6, 4, 1u, 1u, 17u, {radar_plot_surface, 0}, {11u, 12u, 13u, 14u, 15u}, {21u, 22u, 23u, 24u, 25u}, {radar_plot_prefs, 0}, {radar_plot_settings, 0}, 1u, 0u, 0u, {0u, 2u, 0u, 1u, 2u, 0u, 3u, 3u, 2u, 1u, 3u, 2u}, {0u, 1u, 1u, 0u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 1u}, 2u, 5u, 52982u, 0u, {radar_plot_traits, 0}, 0u, 0u, 16777472u, 800311, 71158, 3583249, 37893u, 0u, {radar_plot_traits, 676}, 1u, 0u, 16777472u, 8465688, 3245031, 2834728, 22307u, 0u, {radar_plot_traits, 1352}, 1u, 0u, 50331904u, 191203, 2756908, 6580135, 0u, 2048u, 0u, {radar_plot_types, 0}, 0u, 4016261, -489950, 6116125, {radar_plot_types, 256}, 0u, -482234, 709614, 4546584, 16u, 16u, {8, 6, 8}, {radar_plot_pixels, 0}, {0, 0, 7, 5}, 1u, 1u, 1u, {radar_plot_ink, 0}, 62u, {radar_plot_dispatch, 0}, {radar_plot_game, 0}, {radar_plot_options, 0}, 0, {radar_plot_shots, 0}, false, 0, 0, 82, 0, 8},
    {{radar_plot_radar, 0}, 128, 96, 0u, {radar_plot_words, 0}, {radar_plot_coverage, 0}, 4u, 3u, {radar_plot_blue, 0}, {radar_plot_red, 0}, {radar_plot_units, 0}, {radar_plot_units, 624}, {radar_plot_plots, 0}, -7, 1u, 29, -22, 1, 1, 6, 4, 1u, 1u, 18u, {radar_plot_surface, 0}, {11u, 12u, 13u, 14u, 15u}, {21u, 22u, 23u, 24u, 25u}, {radar_plot_prefs, 0}, {radar_plot_settings, 0}, 0u, 1u, 0u, {1u, 3u, 3u, 0u, 3u, 3u, 0u, 1u, 1u, 1u, 2u, 3u}, {0u, 0u, 1u, 0u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u}, 2u, 5u, 63260u, 0u, {radar_plot_traits, 0}, 0u, 0u, 16777472u, 199301, 248649, -2053442, 46497u, 0u, {radar_plot_traits, 676}, 1u, 0u, 16777472u, 4115150, 2149716, 2722881, 32294u, 0u, {radar_plot_traits, 1352}, 1u, 0u, 50331904u, 8788218, 412533, 8560408, 0u, 524288u, 256u, {radar_plot_types, 0}, 1u, 9017808, -779528, 1674182, {radar_plot_types, 256}, 0u, 5941605, -741851, 4152697, 16u, 16u, {8, 6, 8}, {radar_plot_pixels, 0}, {0, 0, 7, 5}, 1u, 1u, 1u, {radar_plot_ink, 0}, 39u, {radar_plot_dispatch, 0}, {radar_plot_game, 0}, {radar_plot_options, 0}, 2, {radar_plot_shots, 0}, false, 0, 82, 82, 8, 9},
    {{radar_plot_radar, 0}, 128, 96, 0u, {radar_plot_words, 0}, {radar_plot_coverage, 0}, 4u, 3u, {radar_plot_blue, 0}, {radar_plot_red, 0}, {radar_plot_units, 0}, {radar_plot_units, 624}, {radar_plot_plots, 0}, -7, 2u, 111, 96, 1, 1, 6, 4, 1u, 1u, 19u, {radar_plot_surface, 0}, {11u, 12u, 13u, 14u, 15u}, {21u, 22u, 23u, 24u, 25u}, {radar_plot_prefs, 0}, {radar_plot_settings, 0}, 0u, 0u, 1u, {2u, 2u, 3u, 1u, 2u, 0u, 2u, 1u, 2u, 3u, 2u, 1u}, {0u, 1u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 1u, 0u, 1u}, 2u, 5u, 45723u, 0u, {radar_plot_traits, 0}, 1u, 0u, 16777472u, -115450, 316999, 7458043, 36030u, 0u, {radar_plot_traits, 676}, 0u, 0u, 16777472u, 3260456, -357276, 4441795, 19376u, 0u, {radar_plot_traits, 1352}, 1u, 0u, 50331904u, 280874, -193772, -42620, 0u, 2048u, 0u, {radar_plot_types, 0}, 0u, -297289, 590520, 5726958, {radar_plot_types, 256}, 0u, 9185305, 1620029, 4230688, 16u, 16u, {8, 6, 8}, {radar_plot_pixels, 0}, {0, 0, 7, 5}, 1u, 1u, 1u, {radar_plot_ink, 0}, 38u, {radar_plot_dispatch, 0}, {radar_plot_game, 0}, {radar_plot_options, 0}, 2, {radar_plot_shots, 0}, false, 0, 164, 82, 17, 9},
    {{radar_plot_radar, 0}, 128, 96, 0u, {radar_plot_words, 0}, {radar_plot_coverage, 0}, 4u, 3u, {radar_plot_blue, 0}, {radar_plot_red, 0}, {radar_plot_units, 0}, {radar_plot_units, 624}, {radar_plot_plots, 0}, -7, 3u, -5, 126, 1, 1, 6, 4, 0u, 1u, 20u, {radar_plot_surface, 0}, {11u, 12u, 13u, 14u, 15u}, {21u, 22u, 23u, 24u, 25u}, {radar_plot_prefs, 0}, {radar_plot_settings, 0}, 0u, 1u, 1u, {0u, 2u, 3u, 3u, 0u, 0u, 2u, 3u, 0u, 3u, 2u, 0u}, {1u, 0u, 1u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u}, 2u, 5u, 14727u, 0u, {radar_plot_traits, 0}, 0u, 0u, 16777472u, 5900389, -532683, 1386392, 61732u, 0u, {radar_plot_traits, 676}, 1u, 0u, 16777472u, 1619300, -862723, -446269, 63862u, 0u, {radar_plot_traits, 1352}, 0u, 0u, 50331904u, 10941305, 3138592, 3308255, 0u, 524288u, 256u, {radar_plot_types, 0}, 1u, -601939, 69958, 2445791, {radar_plot_types, 256}, 0u, 8072608, 1472653, 7585, 16u, 16u, {8, 6, 8}, {radar_plot_pixels, 0}, {0, 0, 7, 5}, 1u, 1u, 1u, {radar_plot_ink, 0}, 169u, {radar_plot_dispatch, 0}, {radar_plot_game, 0}, {radar_plot_options, 0}, 2, {radar_plot_shots, 0}, false, 0, 246, 82, 26, 8},
    {{radar_plot_radar, 0}, 128, 96, 0u, {radar_plot_words, 0}, {radar_plot_coverage, 0}, 4u, 3u, {radar_plot_blue, 0}, {radar_plot_red, 0}, {radar_plot_units, 0}, {radar_plot_units, 624}, {radar_plot_plots, 0}, -7, 0u, 113, -40, 1, 1, 6, 4, 0u, 1u, 21u, {radar_plot_surface, 0}, {11u, 12u, 13u, 14u, 15u}, {21u, 22u, 23u, 24u, 25u}, {radar_plot_prefs, 0}, {radar_plot_settings, 0}, 0u, 0u, 0u, {1u, 0u, 3u, 1u, 2u, 0u, 0u, 1u, 3u, 3u, 3u, 1u}, {0u, 1u, 0u, 0u, 1u, 1u, 0u, 0u, 0u, 1u, 1u, 1u}, 2u, 5u, 28928u, 0u, {radar_plot_traits, 0}, 0u, 0u, 16777472u, 6955851, 2430846, -1227049, 10097u, 0u, {radar_plot_traits, 676}, 0u, 0u, 16777472u, -2060548, 2867488, 6702402, 21588u, 0u, {radar_plot_traits, 1352}, 0u, 0u, 50331904u, 6577879, -400515, -2086778, 0u, 2048u, 0u, {radar_plot_types, 0}, 1u, 5612651, 2281951, 4695219, {radar_plot_types, 256}, 0u, 6814495, -247501, 5529568, 16u, 0u, {8, 6, 8}, {radar_plot_pixels, 0}, {0, 0, 7, 5}, 1u, 1u, 1u, {radar_plot_ink, 0}, 187u, {radar_plot_dispatch, 0}, {radar_plot_game, 0}, {radar_plot_options, 0}, 2, {radar_plot_shots, 0}, false, 0, 328, 82, 34, 8},
    {{radar_plot_radar, 0}, 128, 96, 0u, {radar_plot_words, 0}, {radar_plot_coverage, 0}, 4u, 3u, {radar_plot_blue, 0}, {radar_plot_red, 0}, {radar_plot_units, 0}, {radar_plot_units, 624}, {radar_plot_plots, 0}, -7, 1u, -32, 49, 1, 1, 6, 4, 1u, 1u, 22u, {radar_plot_surface, 0}, {11u, 12u, 13u, 14u, 15u}, {21u, 22u, 23u, 24u, 25u}, {radar_plot_prefs, 0}, {radar_plot_settings, 0}, 1u, 1u, 0u, {3u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 1u, 2u, 0u, 2u}, {1u, 1u, 0u, 0u, 0u, 1u, 1u, 0u, 0u, 1u, 1u, 1u}, 2u, 5u, 19952u, 0u, {radar_plot_traits, 0}, 0u, 0u, 16777472u, 8939734, 1034183, 7642647, 11637u, 0u, {radar_plot_traits, 676}, 0u, 0u, 16777472u, -1338311, -4953, 6703223, 40764u, 0u, {radar_plot_traits, 1352}, 1u, 0u, 50331904u, 2778577, 134872, 7692025, 0u, 524288u, 256u, {radar_plot_types, 0}, 0u, -510111, 663200, 942427, {radar_plot_types, 256}, 0u, 1234755, 1175326, 3028909, 16u, 0u, {8, 6, 8}, {radar_plot_pixels, 0}, {0, 0, 7, 5}, 1u, 1u, 1u, {radar_plot_ink, 0}, 49u, {radar_plot_dispatch, 0}, {radar_plot_game, 0}, {radar_plot_options, 0}, 2, {radar_plot_shots, 0}, false, 0, 410, 82, 42, 9},
    {{radar_plot_radar, 0}, 128, 96, 0u, {radar_plot_words, 0}, {radar_plot_coverage, 0}, 4u, 3u, {radar_plot_blue, 0}, {radar_plot_red, 0}, {radar_plot_units, 0}, {radar_plot_units, 624}, {radar_plot_plots, 0}, -7, 2u, 101, 42, 1, 1, 6, 4, 1u, 0u, 23u, {radar_plot_surface, 0}, {11u, 12u, 13u, 14u, 15u}, {21u, 22u, 23u, 24u, 25u}, {radar_plot_prefs, 0}, {radar_plot_settings, 0}, 0u, 0u, 1u, {2u, 3u, 3u, 1u, 3u, 2u, 0u, 2u, 0u, 1u, 2u, 3u}, {1u, 0u, 0u, 1u, 1u, 1u, 0u, 1u, 1u, 0u, 1u, 0u}, 2u, 5u, 24805u, 0u, {radar_plot_traits, 0}, 1u, 0u, 16777472u, 6756692, 2237846, 6049815, 5766u, 0u, {radar_plot_traits, 676}, 1u, 0u, 16777472u, 1246375, -192886, 3538734, 15847u, 1u, {radar_plot_traits, 1352}, 0u, 0u, 50331648u, 3155650, 2147781, -324284, 2048u, 524288u, 256u, {radar_plot_types, 0}, 1u, 8850641, 555484, 550284, {radar_plot_types, 256}, 0u, -1262225, 454239, 3958917, 0u, 16u, {8, 6, 8}, {radar_plot_pixels, 0}, {0, 0, 7, 5}, 1u, 1u, 1u, {radar_plot_ink, 0}, 159u, {radar_plot_dispatch, 0}, {radar_plot_game, 0}, {radar_plot_options, 0}, 0, {radar_plot_shots, 0}, false, 0, 492, 72, 51, 7},
    {{radar_plot_radar, 0}, 128, 96, 0u, {radar_plot_words, 0}, {radar_plot_coverage, 0}, 4u, 3u, {radar_plot_blue, 0}, {radar_plot_red, 0}, {radar_plot_units, 0}, {radar_plot_units, 624}, {radar_plot_plots, 0}, -7, 3u, 94, 113, 1, 1, 6, 4, 1u, 1u, 24u, {radar_plot_surface, 0}, {11u, 12u, 13u, 14u, 15u}, {21u, 22u, 23u, 24u, 25u}, {radar_plot_prefs, 0}, {radar_plot_settings, 0}, 0u, 1u, 1u, {3u, 1u, 2u, 0u, 0u, 0u, 3u, 2u, 3u, 3u, 0u, 1u}, {1u, 1u, 1u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 0u}, 2u, 5u, 11517u, 0u, {radar_plot_traits, 0}, 1u, 0u, 50331904u, 6842288, 3150643, -450773, 31450u, 0u, {radar_plot_traits, 676}, 0u, 1u, 16777472u, 2201444, 428347, -1356173, 49165u, 0u, {radar_plot_traits, 1352}, 0u, 1u, 50331648u, 3843571, 2125329, -864819, 2048u, 524288u, 0u, {radar_plot_types, 0}, 1u, 5948753, 2756205, 2822262, {radar_plot_types, 256}, 1u, 6827998, 2729842, 4744422, 0u, 16u, {8, 6, 8}, {radar_plot_pixels, 0}, {0, 0, 7, 5}, 1u, 1u, 1u, {radar_plot_ink, 0}, 40u, {radar_plot_dispatch, 0}, {radar_plot_game, 0}, {radar_plot_options, 0}, 2, {radar_plot_shots, 0}, false, 0, 564, 72, 58, 7},
    {{radar_plot_radar, 0}, 128, 96, 0u, {radar_plot_words, 0}, {radar_plot_coverage, 0}, 4u, 3u, {radar_plot_blue, 0}, {radar_plot_red, 0}, {radar_plot_units, 0}, {radar_plot_units, 624}, {radar_plot_plots, 0}, -7, 0u, 4, 18, 1, 1, 6, 4, 1u, 0u, 25u, {radar_plot_surface, 0}, {11u, 12u, 13u, 14u, 15u}, {21u, 22u, 23u, 24u, 25u}, {radar_plot_prefs, 0}, {radar_plot_settings, 0}, 0u, 0u, 0u, {0u, 0u, 2u, 3u, 1u, 1u, 3u, 2u, 1u, 3u, 2u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 0u, 1u, 1u, 1u}, 2u, 5u, 18348u, 0u, {radar_plot_traits, 0}, 0u, 1u, 0u, 3674455, 102599, -843122, 43092u, 1u, {radar_plot_traits, 676}, 1u, 0u, 0u, 5350761, -1270199, 8214700, 60217u, 0u, {radar_plot_traits, 1352}, 1u, 0u, 50331904u, 9590107, 2444639, -1998365, 256u, 0u, 524288u, {radar_plot_types, 0}, 1u, 1390160, 176483, 6330480, {radar_plot_types, 256}, 1u, 964120, 1107988, 1258134, 16u, 16u, {8, 6, 8}, {radar_plot_pixels, 0}, {0, 0, 7, 5}, 1u, 1u, 1u, {radar_plot_ink, 0}, 201u, {radar_plot_dispatch, 0}, {radar_plot_game, 0}, {radar_plot_options, 0}, 2, {radar_plot_shots, 0}, false, 0, 636, 62, 65, 6},
    {{radar_plot_radar, 0}, 128, 96, 0u, {radar_plot_words, 0}, {radar_plot_coverage, 0}, 4u, 3u, {radar_plot_blue, 0}, {radar_plot_red, 0}, {radar_plot_units, 0}, {radar_plot_units, 624}, {radar_plot_plots, 0}, -7, 1u, 3, 74, 1, 1, 6, 4, 0u, 1u, 26u, {radar_plot_surface, 0}, {11u, 12u, 13u, 14u, 15u}, {21u, 22u, 23u, 24u, 25u}, {radar_plot_prefs, 0}, {radar_plot_settings, 0}, 0u, 1u, 0u, {2u, 0u, 1u, 0u, 1u, 3u, 3u, 2u, 0u, 3u, 1u, 0u}, {1u, 1u, 1u, 1u, 0u, 1u, 0u, 1u, 0u, 0u, 1u, 1u}, 2u, 5u, 56472u, 0u, {radar_plot_traits, 0}, 0u, 0u, 50331904u, -1346065, 186166, 5326550, 18499u, 0u, {radar_plot_traits, 676}, 0u, 0u, 16777216u, 1194964, -1175372, -244007, 8412u, 0u, {radar_plot_traits, 1352}, 1u, 0u, 16777472u, 5195203, 2668223, 6250552, 2048u, 2048u, 0u, {radar_plot_types, 0}, 0u, -228840, 1241461, 2098082, {radar_plot_types, 256}, 1u, -1096414, 922613, 4982867, 16u, 16u, {8, 6, 8}, {radar_plot_pixels, 0}, {0, 0, 7, 5}, 1u, 1u, 1u, {radar_plot_ink, 0}, 148u, {radar_plot_dispatch, 0}, {radar_plot_game, 0}, {radar_plot_options, 0}, 2, {radar_plot_shots, 0}, false, 0, 698, 72, 71, 7},
    {{radar_plot_radar, 0}, 128, 96, 0u, {radar_plot_words, 0}, {radar_plot_coverage, 0}, 4u, 3u, {radar_plot_blue, 0}, {radar_plot_red, 0}, {radar_plot_units, 0}, {radar_plot_units, 624}, {radar_plot_plots, 0}, -7, 2u, 41, 39, 1, 1, 6, 4, 0u, 1u, 27u, {radar_plot_surface, 0}, {11u, 12u, 13u, 14u, 15u}, {21u, 22u, 23u, 24u, 25u}, {radar_plot_prefs, 0}, {radar_plot_settings, 0}, 1u, 0u, 1u, {0u, 1u, 3u, 0u, 1u, 2u, 2u, 1u, 3u, 2u, 0u, 0u}, {1u, 0u, 1u, 0u, 0u, 1u, 0u, 0u, 1u, 1u, 1u, 0u}, 2u, 5u, 64826u, 0u, {radar_plot_traits, 0}, 0u, 1u, 16777472u, 7509320, 3362858, 5115209, 23950u, 0u, {radar_plot_traits, 676}, 1u, 0u, 50331904u, 9744321, -746743, 3831154, 14172u, 0u, {radar_plot_traits, 1352}, 0u, 0u, 50331648u, 5068487, -610464, 6752315, 256u, 526336u, 256u, {radar_plot_types, 0}, 0u, 2025722, 2493269, 2880063, {radar_plot_types, 256}, 0u, 3020887, 488557, 4760262, 16u, 16u, {8, 6, 8}, {radar_plot_pixels, 0}, {0, 0, 7, 5}, 1u, 1u, 1u, {radar_plot_ink, 0}, 157u, {radar_plot_dispatch, 0}, {radar_plot_game, 0}, {radar_plot_options, 0}, 2, {radar_plot_shots, 0}, false, 0, 770, 82, 78, 8},
    {{radar_plot_radar, 0}, 128, 96, 0u, {radar_plot_words, 0}, {radar_plot_coverage, 0}, 4u, 3u, {radar_plot_blue, 0}, {radar_plot_red, 0}, {radar_plot_units, 0}, {radar_plot_units, 624}, {radar_plot_plots, 0}, -7, 3u, 110, 14, 1, 1, 6, 4, 1u, 0u, 28u, {radar_plot_surface, 0}, {11u, 12u, 13u, 14u, 15u}, {21u, 22u, 23u, 24u, 25u}, {radar_plot_prefs, 0}, {radar_plot_settings, 0}, 0u, 1u, 1u, {2u, 3u, 1u, 0u, 1u, 0u, 1u, 0u, 1u, 3u, 2u, 1u}, {0u, 0u, 0u, 1u, 1u, 0u, 1u, 1u, 0u, 1u, 1u, 0u}, 2u, 5u, 46144u, 0u, {radar_plot_traits, 0}, 1u, 0u, 50331648u, 8975405, 1356971, 7427787, 57008u, 0u, {radar_plot_traits, 676}, 0u, 1u, 50331904u, 7172262, 2585746, 6011698, 11773u, 0u, {radar_plot_traits, 1352}, 1u, 1u, 0u, -420366, 345684, 5630765, 0u, 0u, 2048u, {radar_plot_types, 0}, 1u, 8343633, 974257, 5448294, {radar_plot_types, 256}, 1u, 9117347, 2349940, 2094459, 16u, 16u, {8, 6, 8}, {radar_plot_pixels, 0}, {0, 0, 7, 5}, 1u, 1u, 1u, {radar_plot_ink, 0}, 213u, {radar_plot_dispatch, 0}, {radar_plot_game, 0}, {radar_plot_options, 0}, 2, {radar_plot_shots, 0}, false, 0, 852, 62, 86, 6},
    {{radar_plot_radar, 0}, 128, 96, 0u, {radar_plot_words, 0}, {radar_plot_coverage, 0}, 4u, 3u, {radar_plot_blue, 0}, {radar_plot_red, 0}, {radar_plot_units, 0}, {radar_plot_units, 624}, {radar_plot_plots, 0}, -7, 0u, -18, -30, 1, 1, 6, 4, 1u, 1u, 29u, {radar_plot_surface, 0}, {11u, 12u, 13u, 14u, 15u}, {21u, 22u, 23u, 24u, 25u}, {radar_plot_prefs, 0}, {radar_plot_settings, 0}, 0u, 0u, 0u, {0u, 3u, 1u, 1u, 1u, 2u, 3u, 0u, 1u, 1u, 2u, 3u}, {0u, 1u, 1u, 1u, 0u, 0u, 0u, 1u, 1u, 0u, 0u, 1u}, 2u, 5u, 45279u, 0u, {radar_plot_traits, 0}, 0u, 1u, 16777216u, -1935143, 2704340, -497272, 46622u, 0u, {radar_plot_traits, 676}, 1u, 1u, 0u, 3836479, 2925349, 7685945, 28209u, 0u, {radar_plot_traits, 1352}, 1u, 0u, 0u, 537394, 3174644, 7808469, 526336u, 256u, 256u, {radar_plot_types, 0}, 1u, 8595535, 1925995, 4021181, {radar_plot_types, 256}, 0u, -510940, -210165, 3592980, 16u, 16u, {8, 6, 8}, {radar_plot_pixels, 0}, {0, 0, 7, 5}, 1u, 1u, 1u, {radar_plot_ink, 0}, 57u, {radar_plot_dispatch, 0}, {radar_plot_game, 0}, {radar_plot_options, 0}, 0, {radar_plot_shots, 0}, false, 0, 914, 62, 92, 6},
    {{radar_plot_radar, 0}, 128, 96, 0u, {radar_plot_words, 0}, {radar_plot_coverage, 0}, 4u, 3u, {radar_plot_blue, 0}, {radar_plot_red, 0}, {radar_plot_units, 0}, {radar_plot_units, 624}, {radar_plot_plots, 0}, -7, 1u, 67, -21, 1, 1, 6, 4, 0u, 1u, 30u, {radar_plot_surface, 0}, {11u, 12u, 13u, 14u, 15u}, {21u, 22u, 23u, 24u, 25u}, {radar_plot_prefs, 0}, {radar_plot_settings, 0}, 0u, 1u, 0u, {3u, 3u, 2u, 0u, 2u, 3u, 3u, 3u, 2u, 0u, 1u, 3u}, {0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u}, 2u, 5u, 43260u, 0u, {radar_plot_traits, 0}, 0u, 1u, 16777216u, 4689102, -749211, 2294841, 13486u, 0u, {radar_plot_traits, 676}, 0u, 1u, 16777216u, 1930435, 3570967, 7162220, 56096u, 0u, {radar_plot_traits, 1352}, 0u, 1u, 50331904u, 10555162, 62027, 6492830, 2048u, 0u, 526336u, {radar_plot_types, 0}, 0u, 8001486, 2622288, 1792330, {radar_plot_types, 256}, 1u, 1001739, -673877, 3341913, 16u, 0u, {8, 6, 8}, {radar_plot_pixels, 0}, {0, 0, 7, 5}, 1u, 1u, 1u, {radar_plot_ink, 0}, 209u, {radar_plot_dispatch, 0}, {radar_plot_game, 0}, {radar_plot_options, 0}, 2, {radar_plot_shots, 0}, false, 0, 976, 62, 98, 5},
    {{radar_plot_radar, 0}, 128, 96, 0u, {radar_plot_words, 0}, {radar_plot_coverage, 0}, 4u, 3u, {radar_plot_blue, 0}, {radar_plot_red, 0}, {radar_plot_units, 0}, {radar_plot_units, 624}, {radar_plot_plots, 0}, -7, 2u, -6, 102, 1, 1, 6, 4, 1u, 0u, 31u, {radar_plot_surface, 0}, {11u, 12u, 13u, 14u, 15u}, {21u, 22u, 23u, 24u, 25u}, {radar_plot_prefs, 0}, {radar_plot_settings, 0}, 0u, 0u, 1u, {1u, 1u, 1u, 0u, 2u, 2u, 0u, 0u, 1u, 2u, 1u, 0u}, {0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0u, 1u, 1u, 1u}, 2u, 5u, 1551u, 0u, {radar_plot_traits, 0}, 1u, 1u, 16777216u, -91945, 475908, 5874537, 55224u, 1u, {radar_plot_traits, 676}, 0u, 0u, 16777472u, 10508448, -285608, -861774, 52642u, 0u, {radar_plot_traits, 1352}, 0u, 1u, 50331648u, -1834094, 3273117, -1717288, 524288u, 2048u, 2048u, {radar_plot_types, 0}, 1u, 4804635, 1113838, 1486365, {radar_plot_types, 256}, 1u, 7929292, 1126277, 4966920, 16u, 16u, {8, 6, 8}, {radar_plot_pixels, 0}, {0, 0, 7, 5}, 1u, 1u, 1u, {radar_plot_ink, 0}, 192u, {radar_plot_dispatch, 0}, {radar_plot_game, 0}, {radar_plot_options, 0}, 2, {radar_plot_shots, 0}, false, 0, 1038, 52, 103, 5},
    {{radar_plot_radar, 0}, 128, 96, 0u, {radar_plot_words, 0}, {radar_plot_coverage, 0}, 4u, 3u, {radar_plot_blue, 0}, {radar_plot_red, 0}, {radar_plot_units, 0}, {radar_plot_units, 624}, {radar_plot_plots, 0}, -7, 3u, 3, 16, 1, 1, 6, 4, 1u, 0u, 32u, {radar_plot_surface, 0}, {11u, 12u, 13u, 14u, 15u}, {21u, 22u, 23u, 24u, 25u}, {radar_plot_prefs, 0}, {radar_plot_settings, 0}, 1u, 1u, 1u, {2u, 1u, 3u, 0u, 3u, 3u, 3u, 1u, 3u, 2u, 1u, 2u}, {1u, 1u, 0u, 0u, 1u, 1u, 0u, 1u, 0u, 0u, 0u, 1u}, 2u, 5u, 15937u, 0u, {radar_plot_traits, 0}, 0u, 1u, 50331648u, 7595484, 1408253, 1178943, 45318u, 1u, {radar_plot_traits, 676}, 1u, 1u, 50331904u, -1706571, 1053640, 5867427, 47876u, 0u, {radar_plot_traits, 1352}, 0u, 0u, 16777472u, 8591346, 1481838, 4699929, 2048u, 256u, 2048u, {radar_plot_types, 0}, 1u, 1658446, 3095005, 6430013, {radar_plot_types, 256}, 1u, 5048400, 2759479, 4141067, 16u, 16u, {8, 6, 8}, {radar_plot_pixels, 0}, {0, 0, 7, 5}, 1u, 1u, 1u, {radar_plot_ink, 0}, 182u, {radar_plot_dispatch, 0}, {radar_plot_game, 0}, {radar_plot_options, 0}, 2, {radar_plot_shots, 0}, false, 0, 1090, 72, 108, 7},
    {{radar_plot_radar, 0}, 128, 96, 0u, {radar_plot_words, 0}, {radar_plot_coverage, 0}, 4u, 3u, {radar_plot_blue, 0}, {radar_plot_red, 0}, {radar_plot_units, 0}, {radar_plot_units, 624}, {radar_plot_plots, 0}, -7, 0u, 55, -8, 1, 1, 6, 4, 1u, 0u, 33u, {radar_plot_surface, 0}, {11u, 12u, 13u, 14u, 15u}, {21u, 22u, 23u, 24u, 25u}, {radar_plot_prefs, 0}, {radar_plot_settings, 0}, 0u, 0u, 0u, {1u, 2u, 1u, 3u, 1u, 2u, 1u, 0u, 3u, 0u, 0u, 2u}, {0u, 0u, 1u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 2u, 5u, 2946u, 0u, {radar_plot_traits, 0}, 0u, 1u, 50331904u, 362599, 983355, -669742, 46621u, 0u, {radar_plot_traits, 676}, 0u, 0u, 50331904u, -825327, 3027394, 1955418, 56686u, 1u, {radar_plot_traits, 1352}, 1u, 1u, 16777472u, 6226081, 3433099, 6956361, 2048u, 526336u, 2048u, {radar_plot_types, 0}, 0u, 9119062, 701583, 4823642, {radar_plot_types, 256}, 0u, 2326951, 1198271, 1069461, 0u, 0u, {8, 6, 8}, {radar_plot_pixels, 0}, {0, 0, 7, 5}, 1u, 1u, 1u, {radar_plot_ink, 0}, 210u, {radar_plot_dispatch, 0}, {radar_plot_game, 0}, {radar_plot_options, 0}, 2, {radar_plot_shots, 0}, false, 0, 1162, 72, 115, 7},
    {{radar_plot_radar, 0}, 128, 96, 0u, {radar_plot_words, 0}, {radar_plot_coverage, 0}, 4u, 3u, {radar_plot_blue, 0}, {radar_plot_red, 0}, {radar_plot_units, 0}, {radar_plot_units, 624}, {radar_plot_plots, 0}, -7, 1u, -25, -37, 1, 1, 6, 4, 0u, 0u, 34u, {radar_plot_surface, 0}, {11u, 12u, 13u, 14u, 15u}, {21u, 22u, 23u, 24u, 25u}, {radar_plot_prefs, 0}, {radar_plot_settings, 0}, 0u, 1u, 0u, {1u, 3u, 1u, 1u, 1u, 1u, 2u, 3u, 2u, 1u, 3u, 3u}, {0u, 1u, 1u, 0u, 1u, 1u, 1u, 0u, 0u, 1u, 1u, 1u}, 2u, 5u, 43409u, 0u, {radar_plot_traits, 0}, 1u, 0u, 50331904u, -972530, 3309368, 7184132, 1563u, 0u, {radar_plot_traits, 676}, 1u, 0u, 50331648u, 8362425, -212662, 5508542, 17597u, 0u, {radar_plot_traits, 1352}, 1u, 1u, 50331648u, 6946837, 2883845, -128056, 0u, 256u, 256u, {radar_plot_types, 0}, 0u, 4575937, 688122, 978062, {radar_plot_types, 256}, 1u, 8961396, 1212271, 2789981, 16u, 16u, {8, 6, 8}, {radar_plot_pixels, 0}, {0, 0, 7, 5}, 1u, 1u, 1u, {radar_plot_ink, 0}, 48u, {radar_plot_dispatch, 0}, {radar_plot_game, 0}, {radar_plot_options, 0}, 2, {radar_plot_shots, 0}, false, 0, 1234, 62, 122, 6},
    {{radar_plot_radar, 0}, 128, 96, 0u, {radar_plot_words, 0}, {radar_plot_coverage, 0}, 4u, 3u, {radar_plot_blue, 0}, {radar_plot_red, 0}, {radar_plot_units, 0}, {radar_plot_units, 624}, {radar_plot_plots, 0}, -7, 2u, 69, 23, 1, 1, 6, 4, 1u, 1u, 35u, {radar_plot_surface, 0}, {11u, 12u, 13u, 14u, 15u}, {21u, 22u, 23u, 24u, 25u}, {radar_plot_prefs, 0}, {radar_plot_settings, 0}, 0u, 0u, 1u, {0u, 1u, 2u, 1u, 0u, 2u, 0u, 0u, 3u, 2u, 3u, 0u}, {0u, 1u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 1u}, 2u, 5u, 33838u, 0u, {radar_plot_traits, 0}, 0u, 1u, 16777472u, 1742105, 2107910, 6290574, 434u, 1u, {radar_plot_traits, 676}, 1u, 0u, 0u, 5975863, -518743, 1456785, 4896u, 0u, {radar_plot_traits, 1352}, 1u, 0u, 50331904u, 9976083, 213487, 6988660, 256u, 2048u, 0u, {radar_plot_types, 0}, 1u, 2763156, 2279002, 5285311, {radar_plot_types, 256}, 0u, 9441338, 1581931, 6275914, 16u, 0u, {8, 6, 8}, {radar_plot_pixels, 0}, {0, 0, 7, 5}, 1u, 1u, 1u, {radar_plot_ink, 0}, 107u, {radar_plot_dispatch, 0}, {radar_plot_game, 0}, {radar_plot_options, 0}, 0, {radar_plot_shots, 0}, false, 0, 1296, 72, 128, 8},
    {{radar_plot_radar, 0}, 128, 96, 0u, {radar_plot_words, 0}, {radar_plot_coverage, 0}, 4u, 3u, {radar_plot_blue, 0}, {radar_plot_red, 0}, {radar_plot_units, 0}, {radar_plot_units, 624}, {radar_plot_plots, 0}, -7, 3u, -16, 101, 1, 1, 6, 4, 1u, 1u, 36u, {radar_plot_surface, 0}, {11u, 12u, 13u, 14u, 15u}, {21u, 22u, 23u, 24u, 25u}, {radar_plot_prefs, 0}, {radar_plot_settings, 0}, 0u, 1u, 1u, {0u, 2u, 3u, 0u, 3u, 1u, 2u, 2u, 0u, 1u, 3u, 3u}, {1u, 0u, 1u, 1u, 1u, 1u, 0u, 0u, 1u, 0u, 1u, 1u}, 2u, 5u, 40528u, 0u, {radar_plot_traits, 0}, 1u, 1u, 0u, 9511510, -544769, -760235, 5871u, 0u, {radar_plot_traits, 676}, 1u, 1u, 50331904u, 7301127, 3232617, -2004938, 31242u, 1u, {radar_plot_traits, 1352}, 1u, 0u, 16777472u, 3250044, 1275634, 5659985, 526336u, 2048u, 524288u, {radar_plot_types, 0}, 1u, -1556345, 47438, 783111, {radar_plot_types, 256}, 0u, 7650014, -491566, 1187234, 16u, 16u, {8, 6, 8}, {radar_plot_pixels, 0}, {0, 0, 7, 5}, 1u, 1u, 1u, {radar_plot_ink, 0}, 201u, {radar_plot_dispatch, 0}, {radar_plot_game, 0}, {radar_plot_options, 0}, 2, {radar_plot_shots, 0}, false, 0, 1368, 62, 136, 6},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadarPlotChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RadarPlotChange radar_plot_changes[] = {
    {radar_plot_game, 85656, 0x03},
    {radar_plot_game, 85657, 0x00},
    {radar_plot_game, 85658, 0x00},
    {radar_plot_game, 85659, 0x00},
    {radar_plot_plots, 0, 0xf6},
    {radar_plot_plots, 1, 0xce},
    {radar_plot_plots, 2, 0x1a},
    {radar_plot_plots, 3, 0x00},
    {radar_plot_plots, 4, 0x00},
    {radar_plot_plots, 5, 0x00},
    {radar_plot_plots, 6, 0xdf},
    {radar_plot_plots, 7, 0xff},
    {radar_plot_plots, 8, 0xff},
    {radar_plot_plots, 9, 0xff},
    {radar_plot_plots, 10, 0x05},
    {radar_plot_plots, 11, 0x94},
    {radar_plot_plots, 12, 0x20},
    {radar_plot_plots, 13, 0x00},
    {radar_plot_plots, 14, 0x00},
    {radar_plot_plots, 15, 0x00},
    {radar_plot_plots, 16, 0xdd},
    {radar_plot_plots, 17, 0xff},
    {radar_plot_plots, 18, 0xff},
    {radar_plot_plots, 19, 0xff},
    {radar_plot_plots, 20, 0x23},
    {radar_plot_plots, 21, 0x57},
    {radar_plot_plots, 22, 0x1a},
    {radar_plot_plots, 23, 0x00},
    {radar_plot_plots, 24, 0x00},
    {radar_plot_plots, 25, 0x00},
    {radar_plot_plots, 26, 0xe0},
    {radar_plot_plots, 27, 0xff},
    {radar_plot_plots, 28, 0xff},
    {radar_plot_plots, 29, 0xff},
    {radar_plot_pixels, 0, 0x09},
    {radar_plot_pixels, 1, 0x09},
    {radar_plot_pixels, 2, 0x09},
    {radar_plot_pixels, 3, 0x09},
    {radar_plot_pixels, 4, 0x09},
    {radar_plot_pixels, 5, 0x09},
    {radar_plot_pixels, 6, 0x09},
    {radar_plot_pixels, 7, 0x09},
    {radar_plot_pixels, 8, 0x09},
    {radar_plot_pixels, 9, 0x09},
    {radar_plot_pixels, 10, 0x09},
    {radar_plot_pixels, 11, 0x09},
    {radar_plot_pixels, 12, 0x09},
    {radar_plot_pixels, 13, 0x09},
    {radar_plot_pixels, 14, 0x09},
    {radar_plot_pixels, 15, 0x09},
    {radar_plot_pixels, 16, 0x09},
    {radar_plot_pixels, 17, 0x09},
    {radar_plot_pixels, 18, 0x09},
    {radar_plot_pixels, 19, 0x09},
    {radar_plot_pixels, 20, 0x09},
    {radar_plot_pixels, 21, 0x09},
    {radar_plot_pixels, 22, 0x09},
    {radar_plot_pixels, 23, 0x09},
    {radar_plot_pixels, 24, 0x09},
    {radar_plot_pixels, 25, 0x09},
    {radar_plot_pixels, 26, 0x09},
    {radar_plot_pixels, 27, 0x09},
    {radar_plot_pixels, 28, 0x09},
    {radar_plot_pixels, 29, 0x09},
    {radar_plot_pixels, 30, 0x09},
    {radar_plot_pixels, 31, 0x09},
    {radar_plot_pixels, 32, 0x09},
    {radar_plot_pixels, 33, 0x09},
    {radar_plot_pixels, 34, 0x09},
    {radar_plot_pixels, 35, 0x09},
    {radar_plot_pixels, 36, 0x09},
    {radar_plot_pixels, 37, 0x09},
    {radar_plot_pixels, 38, 0x09},
    {radar_plot_pixels, 39, 0x09},
    {radar_plot_pixels, 40, 0x09},
    {radar_plot_pixels, 41, 0x09},
    {radar_plot_pixels, 42, 0x09},
    {radar_plot_pixels, 43, 0x09},
    {radar_plot_pixels, 44, 0x09},
    {radar_plot_pixels, 45, 0x09},
    {radar_plot_pixels, 46, 0x09},
    {radar_plot_pixels, 47, 0x09},
    {radar_plot_game, 85656, 0x03},
    {radar_plot_game, 85657, 0x00},
    {radar_plot_game, 85658, 0x00},
    {radar_plot_game, 85659, 0x00},
    {radar_plot_plots, 0, 0x1c},
    {radar_plot_plots, 1, 0xf7},
    {radar_plot_plots, 2, 0x1e},
    {radar_plot_plots, 3, 0x00},
    {radar_plot_plots, 4, 0x00},
    {radar_plot_plots, 5, 0x00},
    {radar_plot_plots, 6, 0xea},
    {radar_plot_plots, 7, 0xff},
    {radar_plot_plots, 8, 0xff},
    {radar_plot_plots, 9, 0xff},
    {radar_plot_plots, 10, 0xa1},
    {radar_plot_plots, 11, 0xb5},
    {radar_plot_plots, 12, 0x20},
    {radar_plot_plots, 13, 0x00},
    {radar_plot_plots, 14, 0x00},
    {radar_plot_plots, 15, 0x00},
    {radar_plot_plots, 16, 0xec},
    {radar_plot_plots, 17, 0xff},
    {radar_plot_plots, 18, 0xff},
    {radar_plot_plots, 19, 0xff},
    {radar_plot_plots, 20, 0x26},
    {radar_plot_plots, 21, 0x7e},
    {radar_plot_plots, 22, 0x24},
    {radar_plot_plots, 23, 0x00},
    {radar_plot_plots, 24, 0x00},
    {radar_plot_plots, 25, 0x00},
    {radar_plot_plots, 26, 0xf0},
    {radar_plot_plots, 27, 0xff},
    {radar_plot_plots, 28, 0xff},
    {radar_plot_plots, 29, 0xff},
    {radar_plot_pixels, 0, 0x09},
    {radar_plot_pixels, 1, 0x27},
    {radar_plot_pixels, 2, 0x09},
    {radar_plot_pixels, 3, 0x09},
    {radar_plot_pixels, 4, 0x09},
    {radar_plot_pixels, 5, 0x09},
    {radar_plot_pixels, 6, 0x09},
    {radar_plot_pixels, 7, 0x09},
    {radar_plot_pixels, 8, 0x09},
    {radar_plot_pixels, 9, 0x09},
    {radar_plot_pixels, 10, 0x09},
    {radar_plot_pixels, 11, 0x09},
    {radar_plot_pixels, 12, 0x09},
    {radar_plot_pixels, 13, 0x09},
    {radar_plot_pixels, 14, 0x09},
    {radar_plot_pixels, 15, 0x09},
    {radar_plot_pixels, 16, 0x09},
    {radar_plot_pixels, 17, 0x09},
    {radar_plot_pixels, 18, 0x09},
    {radar_plot_pixels, 19, 0x27},
    {radar_plot_pixels, 20, 0x09},
    {radar_plot_pixels, 21, 0x09},
    {radar_plot_pixels, 22, 0x09},
    {radar_plot_pixels, 23, 0x09},
    {radar_plot_pixels, 24, 0x09},
    {radar_plot_pixels, 25, 0x09},
    {radar_plot_pixels, 26, 0x09},
    {radar_plot_pixels, 27, 0x09},
    {radar_plot_pixels, 28, 0x09},
    {radar_plot_pixels, 29, 0xff},
    {radar_plot_pixels, 30, 0x09},
    {radar_plot_pixels, 31, 0x09},
    {radar_plot_pixels, 32, 0x09},
    {radar_plot_pixels, 33, 0x09},
    {radar_plot_pixels, 34, 0x09},
    {radar_plot_pixels, 35, 0x09},
    {radar_plot_pixels, 36, 0x09},
    {radar_plot_pixels, 37, 0x09},
    {radar_plot_pixels, 38, 0x09},
    {radar_plot_pixels, 39, 0x09},
    {radar_plot_pixels, 40, 0x09},
    {radar_plot_pixels, 41, 0x09},
    {radar_plot_pixels, 42, 0x09},
    {radar_plot_pixels, 43, 0x09},
    {radar_plot_pixels, 44, 0x09},
    {radar_plot_pixels, 45, 0x09},
    {radar_plot_pixels, 46, 0x09},
    {radar_plot_pixels, 47, 0x09},
    {radar_plot_game, 85656, 0x03},
    {radar_plot_game, 85657, 0x00},
    {radar_plot_game, 85658, 0x00},
    {radar_plot_game, 85659, 0x00},
    {radar_plot_plots, 0, 0x9b},
    {radar_plot_plots, 1, 0xb2},
    {radar_plot_plots, 2, 0x70},
    {radar_plot_plots, 3, 0x00},
    {radar_plot_plots, 4, 0x00},
    {radar_plot_plots, 5, 0x00},
    {radar_plot_plots, 6, 0x65},
    {radar_plot_plots, 7, 0x00},
    {radar_plot_plots, 8, 0x00},
    {radar_plot_plots, 9, 0x00},
    {radar_plot_plots, 10, 0xbe},
    {radar_plot_plots, 11, 0x8c},
    {radar_plot_plots, 12, 0x72},
    {radar_plot_plots, 13, 0x00},
    {radar_plot_plots, 14, 0x00},
    {radar_plot_plots, 15, 0x00},
    {radar_plot_plots, 16, 0x63},
    {radar_plot_plots, 17, 0x00},
    {radar_plot_plots, 18, 0x00},
    {radar_plot_plots, 19, 0x00},
    {radar_plot_plots, 20, 0xb0},
    {radar_plot_plots, 21, 0x4b},
    {radar_plot_plots, 22, 0x70},
    {radar_plot_plots, 23, 0x00},
    {radar_plot_plots, 24, 0x00},
    {radar_plot_plots, 25, 0x00},
    {radar_plot_plots, 26, 0x61},
    {radar_plot_plots, 27, 0x00},
    {radar_plot_plots, 28, 0x00},
    {radar_plot_plots, 29, 0x00},
    {radar_plot_pixels, 0, 0x09},
    {radar_plot_pixels, 1, 0x09},
    {radar_plot_pixels, 2, 0x09},
    {radar_plot_pixels, 3, 0x09},
    {radar_plot_pixels, 4, 0x09},
    {radar_plot_pixels, 5, 0x09},
    {radar_plot_pixels, 6, 0x09},
    {radar_plot_pixels, 7, 0x09},
    {radar_plot_pixels, 8, 0x09},
    {radar_plot_pixels, 9, 0x26},
    {radar_plot_pixels, 10, 0x09},
    {radar_plot_pixels, 11, 0x09},
    {radar_plot_pixels, 12, 0x09},
    {radar_plot_pixels, 13, 0x09},
    {radar_plot_pixels, 14, 0x09},
    {radar_plot_pixels, 15, 0x09},
    {radar_plot_pixels, 16, 0x09},
    {radar_plot_pixels, 17, 0x09},
    {radar_plot_pixels, 18, 0x09},
    {radar_plot_pixels, 19, 0x09},
    {radar_plot_pixels, 20, 0x09},
    {radar_plot_pixels, 21, 0x09},
    {radar_plot_pixels, 22, 0x09},
    {radar_plot_pixels, 23, 0x09},
    {radar_plot_pixels, 24, 0x09},
    {radar_plot_pixels, 25, 0x09},
    {radar_plot_pixels, 26, 0x09},
    {radar_plot_pixels, 27, 0x26},
    {radar_plot_pixels, 28, 0x09},
    {radar_plot_pixels, 29, 0x09},
    {radar_plot_pixels, 30, 0x09},
    {radar_plot_pixels, 31, 0xff},
    {radar_plot_pixels, 32, 0x09},
    {radar_plot_pixels, 33, 0xff},
    {radar_plot_pixels, 34, 0x09},
    {radar_plot_pixels, 35, 0x09},
    {radar_plot_pixels, 36, 0x09},
    {radar_plot_pixels, 37, 0x09},
    {radar_plot_pixels, 38, 0x09},
    {radar_plot_pixels, 39, 0x09},
    {radar_plot_pixels, 40, 0x09},
    {radar_plot_pixels, 41, 0x26},
    {radar_plot_pixels, 42, 0x09},
    {radar_plot_pixels, 43, 0x09},
    {radar_plot_pixels, 44, 0x09},
    {radar_plot_pixels, 45, 0x09},
    {radar_plot_pixels, 46, 0x09},
    {radar_plot_pixels, 47, 0x09},
    {radar_plot_game, 85656, 0x03},
    {radar_plot_game, 85657, 0x00},
    {radar_plot_game, 85658, 0x00},
    {radar_plot_game, 85659, 0x00},
    {radar_plot_plots, 0, 0x87},
    {radar_plot_plots, 1, 0x39},
    {radar_plot_plots, 2, 0x00},
    {radar_plot_plots, 3, 0x00},
    {radar_plot_plots, 4, 0x00},
    {radar_plot_plots, 5, 0x00},
    {radar_plot_plots, 6, 0x80},
    {radar_plot_plots, 7, 0x00},
    {radar_plot_plots, 8, 0x00},
    {radar_plot_plots, 9, 0x00},
    {radar_plot_plots, 10, 0x24},
    {radar_plot_plots, 11, 0xf1},
    {radar_plot_plots, 12, 0xfd},
    {radar_plot_plots, 13, 0xff},
    {radar_plot_plots, 14, 0xff},
    {radar_plot_plots, 15, 0xff},
    {radar_plot_plots, 16, 0x7f},
    {radar_plot_plots, 17, 0x00},
    {radar_plot_plots, 18, 0x00},
    {radar_plot_plots, 19, 0x00},
    {radar_plot_plots, 20, 0x76},
    {radar_plot_plots, 21, 0xf9},
    {radar_plot_plots, 22, 0x03},
    {radar_plot_plots, 23, 0x00},
    {radar_plot_plots, 24, 0x00},
    {radar_plot_plots, 25, 0x00},
    {radar_plot_plots, 26, 0x80},
    {radar_plot_plots, 27, 0x00},
    {radar_plot_plots, 28, 0x00},
    {radar_plot_plots, 29, 0x00},
    {radar_plot_pixels, 0, 0x09},
    {radar_plot_pixels, 1, 0x09},
    {radar_plot_pixels, 2, 0x09},
    {radar_plot_pixels, 3, 0x09},
    {radar_plot_pixels, 4, 0x09},
    {radar_plot_pixels, 5, 0x09},
    {radar_plot_pixels, 6, 0x09},
    {radar_plot_pixels, 7, 0x09},
    {radar_plot_pixels, 8, 0x09},
    {radar_plot_pixels, 9, 0x09},
    {radar_plot_pixels, 10, 0xa9},
    {radar_plot_pixels, 11, 0x09},
    {radar_plot_pixels, 12, 0x09},
    {radar_plot_pixels, 13, 0x09},
    {radar_plot_pixels, 14, 0xff},
    {radar_plot_pixels, 15, 0x09},
    {radar_plot_pixels, 16, 0x09},
    {radar_plot_pixels, 17, 0x09},
    {radar_plot_pixels, 18, 0x09},
    {radar_plot_pixels, 19, 0x09},
    {radar_plot_pixels, 20, 0x09},
    {radar_plot_pixels, 21, 0xa9},
    {radar_plot_pixels, 22, 0x09},
    {radar_plot_pixels, 23, 0x09},
    {radar_plot_pixels, 24, 0x09},
    {radar_plot_pixels, 25, 0x09},
    {radar_plot_pixels, 26, 0x09},
    {radar_plot_pixels, 27, 0x09},
    {radar_plot_pixels, 28, 0x09},
    {radar_plot_pixels, 29, 0x09},
    {radar_plot_pixels, 30, 0x09},
    {radar_plot_pixels, 31, 0x09},
    {radar_plot_pixels, 32, 0x09},
    {radar_plot_pixels, 33, 0x09},
    {radar_plot_pixels, 34, 0x09},
    {radar_plot_pixels, 35, 0x09},
    {radar_plot_pixels, 36, 0x09},
    {radar_plot_pixels, 37, 0x09},
    {radar_plot_pixels, 38, 0x09},
    {radar_plot_pixels, 39, 0x09},
    {radar_plot_pixels, 40, 0x09},
    {radar_plot_pixels, 41, 0x09},
    {radar_plot_pixels, 42, 0x09},
    {radar_plot_pixels, 43, 0x09},
    {radar_plot_pixels, 44, 0x09},
    {radar_plot_pixels, 45, 0x09},
    {radar_plot_pixels, 46, 0x09},
    {radar_plot_pixels, 47, 0x09},
    {radar_plot_game, 85656, 0x03},
    {radar_plot_game, 85657, 0x00},
    {radar_plot_game, 85658, 0x00},
    {radar_plot_game, 85659, 0x00},
    {radar_plot_plots, 0, 0x00},
    {radar_plot_plots, 1, 0x71},
    {radar_plot_plots, 2, 0x76},
    {radar_plot_plots, 3, 0x00},
    {radar_plot_plots, 4, 0x00},
    {radar_plot_plots, 5, 0x00},
    {radar_plot_plots, 6, 0xd8},
    {radar_plot_plots, 7, 0xff},
    {radar_plot_plots, 8, 0xff},
    {radar_plot_plots, 9, 0xff},
    {radar_plot_plots, 10, 0x71},
    {radar_plot_plots, 11, 0x27},
    {radar_plot_plots, 12, 0x71},
    {radar_plot_plots, 13, 0x00},
    {radar_plot_plots, 14, 0x00},
    {radar_plot_plots, 15, 0x00},
    {radar_plot_plots, 16, 0xdc},
    {radar_plot_plots, 17, 0xff},
    {radar_plot_plots, 18, 0xff},
    {radar_plot_plots, 19, 0xff},
    {radar_plot_plots, 20, 0x54},
    {radar_plot_plots, 21, 0x54},
    {radar_plot_plots, 22, 0x76},
    {radar_plot_plots, 23, 0x00},
    {radar_plot_plots, 24, 0x00},
    {radar_plot_plots, 25, 0x00},
    {radar_plot_plots, 26, 0xd8},
    {radar_plot_plots, 27, 0xff},
    {radar_plot_plots, 28, 0xff},
    {radar_plot_plots, 29, 0xff},
    {radar_plot_pixels, 0, 0x09},
    {radar_plot_pixels, 1, 0x09},
    {radar_plot_pixels, 2, 0x09},
    {radar_plot_pixels, 3, 0x09},
    {radar_plot_pixels, 4, 0x09},
    {radar_plot_pixels, 5, 0x09},
    {radar_plot_pixels, 6, 0x09},
    {radar_plot_pixels, 7, 0x09},
    {radar_plot_pixels, 8, 0x09},
    {radar_plot_pixels, 9, 0x09},
    {radar_plot_pixels, 10, 0x09},
    {radar_plot_pixels, 11, 0x09},
    {radar_plot_pixels, 12, 0x09},
    {radar_plot_pixels, 13, 0x09},
    {radar_plot_pixels, 14, 0x09},
    {radar_plot_pixels, 15, 0x09},
    {radar_plot_pixels, 16, 0x09},
    {radar_plot_pixels, 17, 0x09},
    {radar_plot_pixels, 18, 0x09},
    {radar_plot_pixels, 19, 0x09},
    {radar_plot_pixels, 20, 0x09},
    {radar_plot_pixels, 21, 0x09},
    {radar_plot_pixels, 22, 0x09},
    {radar_plot_pixels, 23, 0x09},
    {radar_plot_pixels, 24, 0x09},
    {radar_plot_pixels, 25, 0x09},
    {radar_plot_pixels, 26, 0x09},
    {radar_plot_pixels, 27, 0x09},
    {radar_plot_pixels, 28, 0x09},
    {radar_plot_pixels, 29, 0x09},
    {radar_plot_pixels, 30, 0x09},
    {radar_plot_pixels, 31, 0x09},
    {radar_plot_pixels, 32, 0x09},
    {radar_plot_pixels, 33, 0x09},
    {radar_plot_pixels, 34, 0x09},
    {radar_plot_pixels, 35, 0x09},
    {radar_plot_pixels, 36, 0x09},
    {radar_plot_pixels, 37, 0x09},
    {radar_plot_pixels, 38, 0x09},
    {radar_plot_pixels, 39, 0x09},
    {radar_plot_pixels, 40, 0x09},
    {radar_plot_pixels, 41, 0x09},
    {radar_plot_pixels, 42, 0x09},
    {radar_plot_pixels, 43, 0x09},
    {radar_plot_pixels, 44, 0x09},
    {radar_plot_pixels, 45, 0x09},
    {radar_plot_pixels, 46, 0x09},
    {radar_plot_pixels, 47, 0x09},
    {radar_plot_game, 85656, 0x03},
    {radar_plot_game, 85657, 0x00},
    {radar_plot_game, 85658, 0x00},
    {radar_plot_game, 85659, 0x00},
    {radar_plot_plots, 0, 0xf0},
    {radar_plot_plots, 1, 0x4d},
    {radar_plot_plots, 2, 0xe7},
    {radar_plot_plots, 3, 0xff},
    {radar_plot_plots, 4, 0xff},
    {radar_plot_plots, 5, 0xff},
    {radar_plot_plots, 6, 0x36},
    {radar_plot_plots, 7, 0x00},
    {radar_plot_plots, 8, 0x00},
    {radar_plot_plots, 9, 0x00},
    {radar_plot_plots, 10, 0x75},
    {radar_plot_plots, 11, 0x2d},
    {radar_plot_plots, 12, 0xe1},
    {radar_plot_plots, 13, 0xff},
    {radar_plot_plots, 14, 0xff},
    {radar_plot_plots, 15, 0xff},
    {radar_plot_plots, 16, 0x36},
    {radar_plot_plots, 17, 0x00},
    {radar_plot_plots, 18, 0x00},
    {radar_plot_plots, 19, 0x00},
    {radar_plot_plots, 20, 0x3c},
    {radar_plot_plots, 21, 0x9f},
    {radar_plot_plots, 22, 0xe2},
    {radar_plot_plots, 23, 0xff},
    {radar_plot_plots, 24, 0xff},
    {radar_plot_plots, 25, 0xff},
    {radar_plot_plots, 26, 0x36},
    {radar_plot_plots, 27, 0x00},
    {radar_plot_plots, 28, 0x00},
    {radar_plot_plots, 29, 0x00},
    {radar_plot_pixels, 0, 0x09},
    {radar_plot_pixels, 1, 0x09},
    {radar_plot_pixels, 2, 0x09},
    {radar_plot_pixels, 3, 0x09},
    {radar_plot_pixels, 4, 0x09},
    {radar_plot_pixels, 5, 0x09},
    {radar_plot_pixels, 6, 0x09},
    {radar_plot_pixels, 7, 0x09},
    {radar_plot_pixels, 8, 0x09},
    {radar_plot_pixels, 9, 0xff},
    {radar_plot_pixels, 10, 0x09},
    {radar_plot_pixels, 11, 0x09},
    {radar_plot_pixels, 12, 0x09},
    {radar_plot_pixels, 13, 0x09},
    {radar_plot_pixels, 14, 0x09},
    {radar_plot_pixels, 15, 0x09},
    {radar_plot_pixels, 16, 0x09},
    {radar_plot_pixels, 17, 0x09},
    {radar_plot_pixels, 18, 0x09},
    {radar_plot_pixels, 19, 0x09},
    {radar_plot_pixels, 20, 0x09},
    {radar_plot_pixels, 21, 0x09},
    {radar_plot_pixels, 22, 0x09},
    {radar_plot_pixels, 23, 0x09},
    {radar_plot_pixels, 24, 0x09},
    {radar_plot_pixels, 25, 0x09},
    {radar_plot_pixels, 26, 0x09},
    {radar_plot_pixels, 27, 0x09},
    {radar_plot_pixels, 28, 0x09},
    {radar_plot_pixels, 29, 0x09},
    {radar_plot_pixels, 30, 0x09},
    {radar_plot_pixels, 31, 0x09},
    {radar_plot_pixels, 32, 0x09},
    {radar_plot_pixels, 33, 0x09},
    {radar_plot_pixels, 34, 0x09},
    {radar_plot_pixels, 35, 0x09},
    {radar_plot_pixels, 36, 0x09},
    {radar_plot_pixels, 37, 0x09},
    {radar_plot_pixels, 38, 0x09},
    {radar_plot_pixels, 39, 0x09},
    {radar_plot_pixels, 40, 0x09},
    {radar_plot_pixels, 41, 0x31},
    {radar_plot_pixels, 42, 0x31},
    {radar_plot_pixels, 43, 0x09},
    {radar_plot_pixels, 44, 0x09},
    {radar_plot_pixels, 45, 0x09},
    {radar_plot_pixels, 46, 0x09},
    {radar_plot_pixels, 47, 0x31},
    {radar_plot_game, 85656, 0x02},
    {radar_plot_game, 85657, 0x00},
    {radar_plot_game, 85658, 0x00},
    {radar_plot_game, 85659, 0x00},
    {radar_plot_plots, 0, 0xe5},
    {radar_plot_plots, 1, 0x60},
    {radar_plot_plots, 2, 0x6a},
    {radar_plot_plots, 3, 0x00},
    {radar_plot_plots, 4, 0x00},
    {radar_plot_plots, 5, 0x00},
    {radar_plot_plots, 6, 0x2e},
    {radar_plot_plots, 7, 0x00},
    {radar_plot_plots, 8, 0x00},
    {radar_plot_plots, 9, 0x00},
    {radar_plot_plots, 10, 0x86},
    {radar_plot_plots, 11, 0x16},
    {radar_plot_plots, 12, 0x66},
    {radar_plot_plots, 13, 0x00},
    {radar_plot_plots, 14, 0x00},
    {radar_plot_plots, 15, 0x00},
    {radar_plot_plots, 16, 0x2d},
    {radar_plot_plots, 17, 0x00},
    {radar_plot_plots, 18, 0x00},
    {radar_plot_plots, 19, 0x00},
    {radar_plot_pixels, 0, 0x09},
    {radar_plot_pixels, 1, 0x09},
    {radar_plot_pixels, 2, 0x09},
    {radar_plot_pixels, 3, 0x09},
    {radar_plot_pixels, 4, 0x09},
    {radar_plot_pixels, 5, 0x09},
    {radar_plot_pixels, 6, 0x09},
    {radar_plot_pixels, 7, 0x09},
    {radar_plot_pixels, 8, 0x09},
    {radar_plot_pixels, 9, 0x09},
    {radar_plot_pixels, 10, 0x09},
    {radar_plot_pixels, 11, 0x09},
    {radar_plot_pixels, 12, 0x09},
    {radar_plot_pixels, 13, 0x09},
    {radar_plot_pixels, 14, 0x09},
    {radar_plot_pixels, 15, 0x09},
    {radar_plot_pixels, 16, 0x09},
    {radar_plot_pixels, 17, 0x09},
    {radar_plot_pixels, 18, 0x09},
    {radar_plot_pixels, 19, 0x09},
    {radar_plot_pixels, 20, 0x09},
    {radar_plot_pixels, 21, 0x09},
    {radar_plot_pixels, 22, 0x09},
    {radar_plot_pixels, 23, 0x09},
    {radar_plot_pixels, 24, 0x09},
    {radar_plot_pixels, 25, 0x9f},
    {radar_plot_pixels, 26, 0x09},
    {radar_plot_pixels, 27, 0x09},
    {radar_plot_pixels, 28, 0x09},
    {radar_plot_pixels, 29, 0x09},
    {radar_plot_pixels, 30, 0x09},
    {radar_plot_pixels, 31, 0x09},
    {radar_plot_pixels, 32, 0x09},
    {radar_plot_pixels, 33, 0x09},
    {radar_plot_pixels, 34, 0x09},
    {radar_plot_pixels, 35, 0x09},
    {radar_plot_pixels, 36, 0x09},
    {radar_plot_pixels, 37, 0x9f},
    {radar_plot_pixels, 38, 0x09},
    {radar_plot_pixels, 39, 0x09},
    {radar_plot_pixels, 40, 0x09},
    {radar_plot_pixels, 41, 0x09},
    {radar_plot_pixels, 42, 0x09},
    {radar_plot_pixels, 43, 0x09},
    {radar_plot_pixels, 44, 0x09},
    {radar_plot_pixels, 45, 0x09},
    {radar_plot_pixels, 46, 0x09},
    {radar_plot_pixels, 47, 0x09},
    {radar_plot_game, 85656, 0x02},
    {radar_plot_game, 85657, 0x00},
    {radar_plot_game, 85658, 0x00},
    {radar_plot_game, 85659, 0x00},
    {radar_plot_plots, 0, 0xfd},
    {radar_plot_plots, 1, 0x2c},
    {radar_plot_plots, 2, 0x63},
    {radar_plot_plots, 3, 0x00},
    {radar_plot_plots, 4, 0x00},
    {radar_plot_plots, 5, 0x00},
    {radar_plot_plots, 6, 0x71},
    {radar_plot_plots, 7, 0x00},
    {radar_plot_plots, 8, 0x00},
    {radar_plot_plots, 9, 0x00},
    {radar_plot_plots, 10, 0xda},
    {radar_plot_plots, 11, 0x7a},
    {radar_plot_plots, 12, 0x60},
    {radar_plot_plots, 13, 0x00},
    {radar_plot_plots, 14, 0x00},
    {radar_plot_plots, 15, 0x00},
    {radar_plot_plots, 16, 0x71},
    {radar_plot_plots, 17, 0x00},
    {radar_plot_plots, 18, 0x00},
    {radar_plot_plots, 19, 0x00},
    {radar_plot_pixels, 0, 0x09},
    {radar_plot_pixels, 1, 0x09},
    {radar_plot_pixels, 2, 0x28},
    {radar_plot_pixels, 3, 0x09},
    {radar_plot_pixels, 4, 0x09},
    {radar_plot_pixels, 5, 0x28},
    {radar_plot_pixels, 6, 0x09},
    {radar_plot_pixels, 7, 0x09},
    {radar_plot_pixels, 8, 0x09},
    {radar_plot_pixels, 9, 0x09},
    {radar_plot_pixels, 10, 0x09},
    {radar_plot_pixels, 11, 0x09},
    {radar_plot_pixels, 12, 0x09},
    {radar_plot_pixels, 13, 0x09},
    {radar_plot_pixels, 14, 0x09},
    {radar_plot_pixels, 15, 0x09},
    {radar_plot_pixels, 16, 0x09},
    {radar_plot_pixels, 17, 0x09},
    {radar_plot_pixels, 18, 0x09},
    {radar_plot_pixels, 19, 0x09},
    {radar_plot_pixels, 20, 0x09},
    {radar_plot_pixels, 21, 0x09},
    {radar_plot_pixels, 22, 0x09},
    {radar_plot_pixels, 23, 0x09},
    {radar_plot_pixels, 24, 0x09},
    {radar_plot_pixels, 25, 0x09},
    {radar_plot_pixels, 26, 0x09},
    {radar_plot_pixels, 27, 0x09},
    {radar_plot_pixels, 28, 0x09},
    {radar_plot_pixels, 29, 0x09},
    {radar_plot_pixels, 30, 0x09},
    {radar_plot_pixels, 31, 0x09},
    {radar_plot_pixels, 32, 0x09},
    {radar_plot_pixels, 33, 0x09},
    {radar_plot_pixels, 34, 0x09},
    {radar_plot_pixels, 35, 0x09},
    {radar_plot_pixels, 36, 0x09},
    {radar_plot_pixels, 37, 0x09},
    {radar_plot_pixels, 38, 0x09},
    {radar_plot_pixels, 39, 0x09},
    {radar_plot_pixels, 40, 0x09},
    {radar_plot_pixels, 41, 0x09},
    {radar_plot_pixels, 42, 0x09},
    {radar_plot_pixels, 43, 0x09},
    {radar_plot_pixels, 44, 0x09},
    {radar_plot_pixels, 45, 0x09},
    {radar_plot_pixels, 46, 0x09},
    {radar_plot_pixels, 47, 0x09},
    {radar_plot_game, 85656, 0x01},
    {radar_plot_game, 85657, 0x00},
    {radar_plot_game, 85658, 0x00},
    {radar_plot_game, 85659, 0x00},
    {radar_plot_plots, 0, 0x39},
    {radar_plot_plots, 1, 0xeb},
    {radar_plot_plots, 2, 0x0b},
    {radar_plot_plots, 3, 0x00},
    {radar_plot_plots, 4, 0x00},
    {radar_plot_plots, 5, 0x00},
    {radar_plot_plots, 6, 0x11},
    {radar_plot_plots, 7, 0x00},
    {radar_plot_plots, 8, 0x00},
    {radar_plot_plots, 9, 0x00},
    {radar_plot_pixels, 0, 0x09},
    {radar_plot_pixels, 1, 0x09},
    {radar_plot_pixels, 2, 0x09},
    {radar_plot_pixels, 3, 0x09},
    {radar_plot_pixels, 4, 0x09},
    {radar_plot_pixels, 5, 0x09},
    {radar_plot_pixels, 6, 0x09},
    {radar_plot_pixels, 7, 0x09},
    {radar_plot_pixels, 8, 0x09},
    {radar_plot_pixels, 9, 0x09},
    {radar_plot_pixels, 10, 0x09},
    {radar_plot_pixels, 11, 0x09},
    {radar_plot_pixels, 12, 0x09},
    {radar_plot_pixels, 13, 0x09},
    {radar_plot_pixels, 14, 0x09},
    {radar_plot_pixels, 15, 0x09},
    {radar_plot_pixels, 16, 0x09},
    {radar_plot_pixels, 17, 0x09},
    {radar_plot_pixels, 18, 0x09},
    {radar_plot_pixels, 19, 0x09},
    {radar_plot_pixels, 20, 0x09},
    {radar_plot_pixels, 21, 0x09},
    {radar_plot_pixels, 22, 0x09},
    {radar_plot_pixels, 23, 0x09},
    {radar_plot_pixels, 24, 0x09},
    {radar_plot_pixels, 25, 0x09},
    {radar_plot_pixels, 26, 0x09},
    {radar_plot_pixels, 27, 0x09},
    {radar_plot_pixels, 28, 0x09},
    {radar_plot_pixels, 29, 0x09},
    {radar_plot_pixels, 30, 0x09},
    {radar_plot_pixels, 31, 0x09},
    {radar_plot_pixels, 32, 0x09},
    {radar_plot_pixels, 33, 0xff},
    {radar_plot_pixels, 34, 0x09},
    {radar_plot_pixels, 35, 0x09},
    {radar_plot_pixels, 36, 0x09},
    {radar_plot_pixels, 37, 0x09},
    {radar_plot_pixels, 38, 0x09},
    {radar_plot_pixels, 39, 0x09},
    {radar_plot_pixels, 40, 0x09},
    {radar_plot_pixels, 41, 0x09},
    {radar_plot_pixels, 42, 0x09},
    {radar_plot_pixels, 43, 0x09},
    {radar_plot_pixels, 44, 0x09},
    {radar_plot_pixels, 45, 0x09},
    {radar_plot_pixels, 46, 0x09},
    {radar_plot_pixels, 47, 0x09},
    {radar_plot_game, 85656, 0x02},
    {radar_plot_game, 85657, 0x00},
    {radar_plot_game, 85658, 0x00},
    {radar_plot_game, 85659, 0x00},
    {radar_plot_plots, 0, 0x98},
    {radar_plot_plots, 1, 0xdc},
    {radar_plot_plots, 2, 0x04},
    {radar_plot_plots, 3, 0x00},
    {radar_plot_plots, 4, 0x00},
    {radar_plot_plots, 5, 0x00},
    {radar_plot_plots, 6, 0x4e},
    {radar_plot_plots, 7, 0x00},
    {radar_plot_plots, 8, 0x00},
    {radar_plot_plots, 9, 0x00},
    {radar_plot_plots, 10, 0xdc},
    {radar_plot_plots, 11, 0x20},
    {radar_plot_plots, 12, 0x07},
    {radar_plot_plots, 13, 0x00},
    {radar_plot_plots, 14, 0x00},
    {radar_plot_plots, 15, 0x00},
    {radar_plot_plots, 16, 0x4e},
    {radar_plot_plots, 17, 0x00},
    {radar_plot_plots, 18, 0x00},
    {radar_plot_plots, 19, 0x00},
    {radar_plot_pixels, 0, 0x09},
    {radar_plot_pixels, 1, 0x09},
    {radar_plot_pixels, 2, 0x09},
    {radar_plot_pixels, 3, 0x09},
    {radar_plot_pixels, 4, 0x09},
    {radar_plot_pixels, 5, 0x09},
    {radar_plot_pixels, 6, 0x09},
    {radar_plot_pixels, 7, 0x09},
    {radar_plot_pixels, 8, 0x09},
    {radar_plot_pixels, 9, 0xff},
    {radar_plot_pixels, 10, 0x09},
    {radar_plot_pixels, 11, 0x09},
    {radar_plot_pixels, 12, 0x09},
    {radar_plot_pixels, 13, 0x09},
    {radar_plot_pixels, 14, 0x09},
    {radar_plot_pixels, 15, 0x09},
    {radar_plot_pixels, 16, 0x09},
    {radar_plot_pixels, 17, 0x09},
    {radar_plot_pixels, 18, 0x09},
    {radar_plot_pixels, 19, 0x09},
    {radar_plot_pixels, 20, 0x09},
    {radar_plot_pixels, 21, 0x09},
    {radar_plot_pixels, 22, 0x09},
    {radar_plot_pixels, 23, 0x09},
    {radar_plot_pixels, 24, 0x09},
    {radar_plot_pixels, 25, 0x09},
    {radar_plot_pixels, 26, 0x09},
    {radar_plot_pixels, 27, 0x09},
    {radar_plot_pixels, 28, 0x09},
    {radar_plot_pixels, 29, 0x09},
    {radar_plot_pixels, 30, 0x09},
    {radar_plot_pixels, 31, 0x09},
    {radar_plot_pixels, 32, 0x09},
    {radar_plot_pixels, 33, 0x94},
    {radar_plot_pixels, 34, 0x09},
    {radar_plot_pixels, 35, 0x09},
    {radar_plot_pixels, 36, 0x94},
    {radar_plot_pixels, 37, 0x09},
    {radar_plot_pixels, 38, 0x09},
    {radar_plot_pixels, 39, 0x09},
    {radar_plot_pixels, 40, 0x09},
    {radar_plot_pixels, 41, 0x09},
    {radar_plot_pixels, 42, 0x09},
    {radar_plot_pixels, 43, 0x09},
    {radar_plot_pixels, 44, 0x09},
    {radar_plot_pixels, 45, 0x09},
    {radar_plot_pixels, 46, 0x09},
    {radar_plot_pixels, 47, 0x09},
    {radar_plot_game, 85656, 0x03},
    {radar_plot_game, 85657, 0x00},
    {radar_plot_game, 85658, 0x00},
    {radar_plot_game, 85659, 0x00},
    {radar_plot_plots, 0, 0x3a},
    {radar_plot_plots, 1, 0xfd},
    {radar_plot_plots, 2, 0x2f},
    {radar_plot_plots, 3, 0x00},
    {radar_plot_plots, 4, 0x00},
    {radar_plot_plots, 5, 0x00},
    {radar_plot_plots, 6, 0x2a},
    {radar_plot_plots, 7, 0x00},
    {radar_plot_plots, 8, 0x00},
    {radar_plot_plots, 9, 0x00},
    {radar_plot_plots, 10, 0x8e},
    {radar_plot_plots, 11, 0x5d},
    {radar_plot_plots, 12, 0x30},
    {radar_plot_plots, 13, 0x00},
    {radar_plot_plots, 14, 0x00},
    {radar_plot_plots, 15, 0x00},
    {radar_plot_plots, 16, 0x2a},
    {radar_plot_plots, 17, 0x00},
    {radar_plot_plots, 18, 0x00},
    {radar_plot_plots, 19, 0x00},
    {radar_plot_plots, 20, 0x5c},
    {radar_plot_plots, 21, 0x37},
    {radar_plot_plots, 22, 0x2d},
    {radar_plot_plots, 23, 0x00},
    {radar_plot_plots, 24, 0x00},
    {radar_plot_plots, 25, 0x00},
    {radar_plot_plots, 26, 0x2c},
    {radar_plot_plots, 27, 0x00},
    {radar_plot_plots, 28, 0x00},
    {radar_plot_plots, 29, 0x00},
    {radar_plot_pixels, 0, 0x09},
    {radar_plot_pixels, 1, 0x09},
    {radar_plot_pixels, 2, 0x09},
    {radar_plot_pixels, 3, 0x09},
    {radar_plot_pixels, 4, 0x09},
    {radar_plot_pixels, 5, 0x09},
    {radar_plot_pixels, 6, 0x09},
    {radar_plot_pixels, 7, 0x09},
    {radar_plot_pixels, 8, 0x09},
    {radar_plot_pixels, 9, 0x09},
    {radar_plot_pixels, 10, 0x09},
    {radar_plot_pixels, 11, 0x09},
    {radar_plot_pixels, 12, 0x09},
    {radar_plot_pixels, 13, 0x09},
    {radar_plot_pixels, 14, 0x09},
    {radar_plot_pixels, 15, 0x09},
    {radar_plot_pixels, 16, 0x09},
    {radar_plot_pixels, 17, 0x09},
    {radar_plot_pixels, 18, 0xff},
    {radar_plot_pixels, 19, 0x09},
    {radar_plot_pixels, 20, 0x09},
    {radar_plot_pixels, 21, 0x09},
    {radar_plot_pixels, 22, 0x09},
    {radar_plot_pixels, 23, 0x09},
    {radar_plot_pixels, 24, 0x09},
    {radar_plot_pixels, 25, 0x09},
    {radar_plot_pixels, 26, 0x09},
    {radar_plot_pixels, 27, 0xff},
    {radar_plot_pixels, 28, 0x09},
    {radar_plot_pixels, 29, 0x09},
    {radar_plot_pixels, 30, 0x09},
    {radar_plot_pixels, 31, 0x9d},
    {radar_plot_pixels, 32, 0x09},
    {radar_plot_pixels, 33, 0x09},
    {radar_plot_pixels, 34, 0x09},
    {radar_plot_pixels, 35, 0x09},
    {radar_plot_pixels, 36, 0x09},
    {radar_plot_pixels, 37, 0x09},
    {radar_plot_pixels, 38, 0x09},
    {radar_plot_pixels, 39, 0x09},
    {radar_plot_pixels, 40, 0x09},
    {radar_plot_pixels, 41, 0x09},
    {radar_plot_pixels, 42, 0x09},
    {radar_plot_pixels, 43, 0x09},
    {radar_plot_pixels, 44, 0x9d},
    {radar_plot_pixels, 45, 0x09},
    {radar_plot_pixels, 46, 0x09},
    {radar_plot_pixels, 47, 0x09},
    {radar_plot_game, 85656, 0x01},
    {radar_plot_game, 85657, 0x00},
    {radar_plot_game, 85658, 0x00},
    {radar_plot_game, 85659, 0x00},
    {radar_plot_plots, 0, 0xb0},
    {radar_plot_plots, 1, 0xde},
    {radar_plot_plots, 2, 0x74},
    {radar_plot_plots, 3, 0x00},
    {radar_plot_plots, 4, 0x00},
    {radar_plot_plots, 5, 0x00},
    {radar_plot_plots, 6, 0x12},
    {radar_plot_plots, 7, 0x00},
    {radar_plot_plots, 8, 0x00},
    {radar_plot_plots, 9, 0x00},
    {radar_plot_pixels, 0, 0x09},
    {radar_plot_pixels, 1, 0x09},
    {radar_plot_pixels, 2, 0x09},
    {radar_plot_pixels, 3, 0x09},
    {radar_plot_pixels, 4, 0x09},
    {radar_plot_pixels, 5, 0x09},
    {radar_plot_pixels, 6, 0x09},
    {radar_plot_pixels, 7, 0x09},
    {radar_plot_pixels, 8, 0x09},
    {radar_plot_pixels, 9, 0x09},
    {radar_plot_pixels, 10, 0x09},
    {radar_plot_pixels, 11, 0x09},
    {radar_plot_pixels, 12, 0x09},
    {radar_plot_pixels, 13, 0x09},
    {radar_plot_pixels, 14, 0x09},
    {radar_plot_pixels, 15, 0x09},
    {radar_plot_pixels, 16, 0x09},
    {radar_plot_pixels, 17, 0x09},
    {radar_plot_pixels, 18, 0x09},
    {radar_plot_pixels, 19, 0x09},
    {radar_plot_pixels, 20, 0x09},
    {radar_plot_pixels, 21, 0x09},
    {radar_plot_pixels, 22, 0x09},
    {radar_plot_pixels, 23, 0x09},
    {radar_plot_pixels, 24, 0x09},
    {radar_plot_pixels, 25, 0x09},
    {radar_plot_pixels, 26, 0x09},
    {radar_plot_pixels, 27, 0x09},
    {radar_plot_pixels, 28, 0x09},
    {radar_plot_pixels, 29, 0x09},
    {radar_plot_pixels, 30, 0x09},
    {radar_plot_pixels, 31, 0x09},
    {radar_plot_pixels, 32, 0x09},
    {radar_plot_pixels, 33, 0x09},
    {radar_plot_pixels, 34, 0x09},
    {radar_plot_pixels, 35, 0x09},
    {radar_plot_pixels, 36, 0x09},
    {radar_plot_pixels, 37, 0x09},
    {radar_plot_pixels, 38, 0xd5},
    {radar_plot_pixels, 39, 0x09},
    {radar_plot_pixels, 40, 0x09},
    {radar_plot_pixels, 41, 0x09},
    {radar_plot_pixels, 42, 0x09},
    {radar_plot_pixels, 43, 0x09},
    {radar_plot_pixels, 44, 0x09},
    {radar_plot_pixels, 45, 0x09},
    {radar_plot_pixels, 46, 0x09},
    {radar_plot_pixels, 47, 0x09},
    {radar_plot_game, 85656, 0x01},
    {radar_plot_game, 85657, 0x00},
    {radar_plot_game, 85658, 0x00},
    {radar_plot_game, 85659, 0x00},
    {radar_plot_plots, 0, 0xdf},
    {radar_plot_plots, 1, 0xb0},
    {radar_plot_plots, 2, 0xee},
    {radar_plot_plots, 3, 0xff},
    {radar_plot_plots, 4, 0xff},
    {radar_plot_plots, 5, 0xff},
    {radar_plot_plots, 6, 0xe2},
    {radar_plot_plots, 7, 0xff},
    {radar_plot_plots, 8, 0xff},
    {radar_plot_plots, 9, 0xff},
    {radar_plot_pixels, 0, 0x09},
    {radar_plot_pixels, 1, 0x09},
    {radar_plot_pixels, 2, 0x09},
    {radar_plot_pixels, 3, 0x09},
    {radar_plot_pixels, 4, 0x09},
    {radar_plot_pixels, 5, 0x09},
    {radar_plot_pixels, 6, 0x09},
    {radar_plot_pixels, 7, 0x09},
    {radar_plot_pixels, 8, 0x09},
    {radar_plot_pixels, 9, 0x09},
    {radar_plot_pixels, 10, 0x09},
    {radar_plot_pixels, 11, 0x09},
    {radar_plot_pixels, 12, 0x09},
    {radar_plot_pixels, 13, 0x09},
    {radar_plot_pixels, 14, 0x09},
    {radar_plot_pixels, 15, 0x09},
    {radar_plot_pixels, 16, 0x09},
    {radar_plot_pixels, 17, 0x09},
    {radar_plot_pixels, 18, 0x09},
    {radar_plot_pixels, 19, 0x09},
    {radar_plot_pixels, 20, 0x09},
    {radar_plot_pixels, 21, 0x09},
    {radar_plot_pixels, 22, 0x09},
    {radar_plot_pixels, 23, 0x09},
    {radar_plot_pixels, 24, 0x09},
    {radar_plot_pixels, 25, 0x09},
    {radar_plot_pixels, 26, 0x09},
    {radar_plot_pixels, 27, 0x09},
    {radar_plot_pixels, 28, 0x09},
    {radar_plot_pixels, 29, 0x09},
    {radar_plot_pixels, 30, 0x09},
    {radar_plot_pixels, 31, 0x09},
    {radar_plot_pixels, 32, 0x09},
    {radar_plot_pixels, 33, 0x09},
    {radar_plot_pixels, 34, 0x09},
    {radar_plot_pixels, 35, 0x09},
    {radar_plot_pixels, 36, 0x09},
    {radar_plot_pixels, 37, 0x09},
    {radar_plot_pixels, 38, 0x09},
    {radar_plot_pixels, 39, 0x09},
    {radar_plot_pixels, 40, 0x09},
    {radar_plot_pixels, 41, 0x09},
    {radar_plot_pixels, 42, 0x09},
    {radar_plot_pixels, 43, 0x09},
    {radar_plot_pixels, 44, 0x09},
    {radar_plot_pixels, 45, 0x09},
    {radar_plot_pixels, 46, 0x09},
    {radar_plot_pixels, 47, 0x09},
    {radar_plot_game, 85656, 0x01},
    {radar_plot_game, 85657, 0x00},
    {radar_plot_game, 85658, 0x00},
    {radar_plot_game, 85659, 0x00},
    {radar_plot_plots, 0, 0x20},
    {radar_plot_plots, 1, 0xdb},
    {radar_plot_plots, 2, 0x4b},
    {radar_plot_plots, 3, 0x00},
    {radar_plot_plots, 4, 0x00},
    {radar_plot_plots, 5, 0x00},
    {radar_plot_plots, 6, 0xf0},
    {radar_plot_plots, 7, 0xff},
    {radar_plot_plots, 8, 0xff},
    {radar_plot_plots, 9, 0xff},
    {radar_plot_pixels, 0, 0x09},
    {radar_plot_pixels, 1, 0x09},
    {radar_plot_pixels, 2, 0x09},
    {radar_plot_pixels, 3, 0x09},
    {radar_plot_pixels, 4, 0x09},
    {radar_plot_pixels, 5, 0x09},
    {radar_plot_pixels, 6, 0x09},
    {radar_plot_pixels, 7, 0x09},
    {radar_plot_pixels, 8, 0x09},
    {radar_plot_pixels, 9, 0x09},
    {radar_plot_pixels, 10, 0x09},
    {radar_plot_pixels, 11, 0x09},
    {radar_plot_pixels, 12, 0x09},
    {radar_plot_pixels, 13, 0x09},
    {radar_plot_pixels, 14, 0xff},
    {radar_plot_pixels, 15, 0x09},
    {radar_plot_pixels, 16, 0x09},
    {radar_plot_pixels, 17, 0x09},
    {radar_plot_pixels, 18, 0x09},
    {radar_plot_pixels, 19, 0x09},
    {radar_plot_pixels, 20, 0x09},
    {radar_plot_pixels, 21, 0x09},
    {radar_plot_pixels, 22, 0x09},
    {radar_plot_pixels, 23, 0x09},
    {radar_plot_pixels, 24, 0x09},
    {radar_plot_pixels, 25, 0x09},
    {radar_plot_pixels, 26, 0x09},
    {radar_plot_pixels, 27, 0x09},
    {radar_plot_pixels, 28, 0x09},
    {radar_plot_pixels, 29, 0x09},
    {radar_plot_pixels, 30, 0x09},
    {radar_plot_pixels, 31, 0x09},
    {radar_plot_pixels, 32, 0x09},
    {radar_plot_pixels, 33, 0x09},
    {radar_plot_pixels, 34, 0x09},
    {radar_plot_pixels, 35, 0x09},
    {radar_plot_pixels, 36, 0x09},
    {radar_plot_pixels, 37, 0x09},
    {radar_plot_pixels, 38, 0x09},
    {radar_plot_pixels, 39, 0x09},
    {radar_plot_pixels, 40, 0x09},
    {radar_plot_pixels, 41, 0x09},
    {radar_plot_pixels, 42, 0x09},
    {radar_plot_pixels, 43, 0x09},
    {radar_plot_pixels, 44, 0x09},
    {radar_plot_pixels, 45, 0x09},
    {radar_plot_pixels, 46, 0x09},
    {radar_plot_pixels, 47, 0x09},
    {radar_plot_game, 85656, 0x00},
    {radar_plot_game, 85657, 0x00},
    {radar_plot_game, 85658, 0x00},
    {radar_plot_game, 85659, 0x00},
    {radar_plot_pixels, 0, 0x09},
    {radar_plot_pixels, 1, 0x09},
    {radar_plot_pixels, 2, 0x09},
    {radar_plot_pixels, 3, 0x09},
    {radar_plot_pixels, 4, 0x09},
    {radar_plot_pixels, 5, 0x09},
    {radar_plot_pixels, 6, 0x09},
    {radar_plot_pixels, 7, 0x09},
    {radar_plot_pixels, 8, 0x09},
    {radar_plot_pixels, 9, 0x09},
    {radar_plot_pixels, 10, 0x09},
    {radar_plot_pixels, 11, 0x09},
    {radar_plot_pixels, 12, 0xff},
    {radar_plot_pixels, 13, 0x09},
    {radar_plot_pixels, 14, 0x09},
    {radar_plot_pixels, 15, 0x09},
    {radar_plot_pixels, 16, 0x09},
    {radar_plot_pixels, 17, 0x09},
    {radar_plot_pixels, 18, 0x09},
    {radar_plot_pixels, 19, 0x09},
    {radar_plot_pixels, 20, 0x09},
    {radar_plot_pixels, 21, 0x09},
    {radar_plot_pixels, 22, 0x09},
    {radar_plot_pixels, 23, 0x09},
    {radar_plot_pixels, 24, 0x09},
    {radar_plot_pixels, 25, 0x09},
    {radar_plot_pixels, 26, 0x09},
    {radar_plot_pixels, 27, 0x09},
    {radar_plot_pixels, 28, 0x09},
    {radar_plot_pixels, 29, 0x09},
    {radar_plot_pixels, 30, 0x09},
    {radar_plot_pixels, 31, 0x09},
    {radar_plot_pixels, 32, 0x09},
    {radar_plot_pixels, 33, 0x09},
    {radar_plot_pixels, 34, 0x09},
    {radar_plot_pixels, 35, 0x09},
    {radar_plot_pixels, 36, 0x09},
    {radar_plot_pixels, 37, 0x09},
    {radar_plot_pixels, 38, 0x09},
    {radar_plot_pixels, 39, 0x09},
    {radar_plot_pixels, 40, 0x09},
    {radar_plot_pixels, 41, 0x09},
    {radar_plot_pixels, 42, 0x09},
    {radar_plot_pixels, 43, 0x09},
    {radar_plot_pixels, 44, 0x09},
    {radar_plot_pixels, 45, 0x09},
    {radar_plot_pixels, 46, 0x09},
    {radar_plot_pixels, 47, 0x09},
    {radar_plot_game, 85656, 0x02},
    {radar_plot_game, 85657, 0x00},
    {radar_plot_game, 85658, 0x00},
    {radar_plot_game, 85659, 0x00},
    {radar_plot_plots, 0, 0x41},
    {radar_plot_plots, 1, 0x3e},
    {radar_plot_plots, 2, 0x09},
    {radar_plot_plots, 3, 0x00},
    {radar_plot_plots, 4, 0x00},
    {radar_plot_plots, 5, 0x00},
    {radar_plot_plots, 6, 0x11},
    {radar_plot_plots, 7, 0x00},
    {radar_plot_plots, 8, 0x00},
    {radar_plot_plots, 9, 0x00},
    {radar_plot_plots, 10, 0x04},
    {radar_plot_plots, 11, 0xbb},
    {radar_plot_plots, 12, 0x0a},
    {radar_plot_plots, 13, 0x00},
    {radar_plot_plots, 14, 0x00},
    {radar_plot_plots, 15, 0x00},
    {radar_plot_plots, 16, 0x13},
    {radar_plot_plots, 17, 0x00},
    {radar_plot_plots, 18, 0x00},
    {radar_plot_plots, 19, 0x00},
    {radar_plot_pixels, 0, 0x09},
    {radar_plot_pixels, 1, 0x09},
    {radar_plot_pixels, 2, 0x09},
    {radar_plot_pixels, 3, 0x09},
    {radar_plot_pixels, 4, 0x09},
    {radar_plot_pixels, 5, 0x09},
    {radar_plot_pixels, 6, 0x09},
    {radar_plot_pixels, 7, 0x09},
    {radar_plot_pixels, 8, 0x09},
    {radar_plot_pixels, 9, 0x09},
    {radar_plot_pixels, 10, 0x09},
    {radar_plot_pixels, 11, 0x09},
    {radar_plot_pixels, 12, 0x09},
    {radar_plot_pixels, 13, 0x09},
    {radar_plot_pixels, 14, 0xb6},
    {radar_plot_pixels, 15, 0x09},
    {radar_plot_pixels, 16, 0x09},
    {radar_plot_pixels, 17, 0x09},
    {radar_plot_pixels, 18, 0x09},
    {radar_plot_pixels, 19, 0x09},
    {radar_plot_pixels, 20, 0x09},
    {radar_plot_pixels, 21, 0x09},
    {radar_plot_pixels, 22, 0x09},
    {radar_plot_pixels, 23, 0x09},
    {radar_plot_pixels, 24, 0x09},
    {radar_plot_pixels, 25, 0x09},
    {radar_plot_pixels, 26, 0x09},
    {radar_plot_pixels, 27, 0x09},
    {radar_plot_pixels, 28, 0x09},
    {radar_plot_pixels, 29, 0x09},
    {radar_plot_pixels, 30, 0x09},
    {radar_plot_pixels, 31, 0xb6},
    {radar_plot_pixels, 32, 0x09},
    {radar_plot_pixels, 33, 0x09},
    {radar_plot_pixels, 34, 0x09},
    {radar_plot_pixels, 35, 0x09},
    {radar_plot_pixels, 36, 0x09},
    {radar_plot_pixels, 37, 0x09},
    {radar_plot_pixels, 38, 0x09},
    {radar_plot_pixels, 39, 0x09},
    {radar_plot_pixels, 40, 0x09},
    {radar_plot_pixels, 41, 0x09},
    {radar_plot_pixels, 42, 0x09},
    {radar_plot_pixels, 43, 0x09},
    {radar_plot_pixels, 44, 0x09},
    {radar_plot_pixels, 45, 0x09},
    {radar_plot_pixels, 46, 0x09},
    {radar_plot_pixels, 47, 0x09},
    {radar_plot_game, 85656, 0x02},
    {radar_plot_game, 85657, 0x00},
    {radar_plot_game, 85658, 0x00},
    {radar_plot_game, 85659, 0x00},
    {radar_plot_plots, 0, 0x82},
    {radar_plot_plots, 1, 0x0b},
    {radar_plot_plots, 2, 0x38},
    {radar_plot_plots, 3, 0x00},
    {radar_plot_plots, 4, 0x00},
    {radar_plot_plots, 5, 0x00},
    {radar_plot_plots, 6, 0xf9},
    {radar_plot_plots, 7, 0xff},
    {radar_plot_plots, 8, 0xff},
    {radar_plot_plots, 9, 0xff},
    {radar_plot_plots, 10, 0x1d},
    {radar_plot_plots, 11, 0xb6},
    {radar_plot_plots, 12, 0x38},
    {radar_plot_plots, 13, 0x00},
    {radar_plot_plots, 14, 0x00},
    {radar_plot_plots, 15, 0x00},
    {radar_plot_plots, 16, 0xf9},
    {radar_plot_plots, 17, 0xff},
    {radar_plot_plots, 18, 0xff},
    {radar_plot_plots, 19, 0xff},
    {radar_plot_pixels, 0, 0x09},
    {radar_plot_pixels, 1, 0x09},
    {radar_plot_pixels, 2, 0x09},
    {radar_plot_pixels, 3, 0x09},
    {radar_plot_pixels, 4, 0x09},
    {radar_plot_pixels, 5, 0x09},
    {radar_plot_pixels, 6, 0x09},
    {radar_plot_pixels, 7, 0x09},
    {radar_plot_pixels, 8, 0x09},
    {radar_plot_pixels, 9, 0x09},
    {radar_plot_pixels, 10, 0x09},
    {radar_plot_pixels, 11, 0x09},
    {radar_plot_pixels, 12, 0x09},
    {radar_plot_pixels, 13, 0x09},
    {radar_plot_pixels, 14, 0x09},
    {radar_plot_pixels, 15, 0x09},
    {radar_plot_pixels, 16, 0x09},
    {radar_plot_pixels, 17, 0x09},
    {radar_plot_pixels, 18, 0x09},
    {radar_plot_pixels, 19, 0x09},
    {radar_plot_pixels, 20, 0x09},
    {radar_plot_pixels, 21, 0x09},
    {radar_plot_pixels, 22, 0x09},
    {radar_plot_pixels, 23, 0x09},
    {radar_plot_pixels, 24, 0x09},
    {radar_plot_pixels, 25, 0x09},
    {radar_plot_pixels, 26, 0x09},
    {radar_plot_pixels, 27, 0x09},
    {radar_plot_pixels, 28, 0x09},
    {radar_plot_pixels, 29, 0x09},
    {radar_plot_pixels, 30, 0x09},
    {radar_plot_pixels, 31, 0x09},
    {radar_plot_pixels, 32, 0x09},
    {radar_plot_pixels, 33, 0x09},
    {radar_plot_pixels, 34, 0x09},
    {radar_plot_pixels, 35, 0x09},
    {radar_plot_pixels, 36, 0x09},
    {radar_plot_pixels, 37, 0x09},
    {radar_plot_pixels, 38, 0x09},
    {radar_plot_pixels, 39, 0x09},
    {radar_plot_pixels, 40, 0x09},
    {radar_plot_pixels, 41, 0x09},
    {radar_plot_pixels, 42, 0x09},
    {radar_plot_pixels, 43, 0x09},
    {radar_plot_pixels, 44, 0x09},
    {radar_plot_pixels, 45, 0x09},
    {radar_plot_pixels, 46, 0x09},
    {radar_plot_pixels, 47, 0x09},
    {radar_plot_game, 85656, 0x01},
    {radar_plot_game, 85657, 0x00},
    {radar_plot_game, 85658, 0x00},
    {radar_plot_game, 85659, 0x00},
    {radar_plot_plots, 0, 0x91},
    {radar_plot_plots, 1, 0xa9},
    {radar_plot_plots, 2, 0xe8},
    {radar_plot_plots, 3, 0xff},
    {radar_plot_plots, 4, 0xff},
    {radar_plot_plots, 5, 0xff},
    {radar_plot_plots, 6, 0xdf},
    {radar_plot_plots, 7, 0xff},
    {radar_plot_plots, 8, 0xff},
    {radar_plot_plots, 9, 0xff},
    {radar_plot_pixels, 0, 0x09},
    {radar_plot_pixels, 1, 0x09},
    {radar_plot_pixels, 2, 0x09},
    {radar_plot_pixels, 3, 0x09},
    {radar_plot_pixels, 4, 0x09},
    {radar_plot_pixels, 5, 0x09},
    {radar_plot_pixels, 6, 0x09},
    {radar_plot_pixels, 7, 0x09},
    {radar_plot_pixels, 8, 0x09},
    {radar_plot_pixels, 9, 0x09},
    {radar_plot_pixels, 10, 0x09},
    {radar_plot_pixels, 11, 0x09},
    {radar_plot_pixels, 12, 0xff},
    {radar_plot_pixels, 13, 0x09},
    {radar_plot_pixels, 14, 0x09},
    {radar_plot_pixels, 15, 0x09},
    {radar_plot_pixels, 16, 0x09},
    {radar_plot_pixels, 17, 0x09},
    {radar_plot_pixels, 18, 0x09},
    {radar_plot_pixels, 19, 0x09},
    {radar_plot_pixels, 20, 0x09},
    {radar_plot_pixels, 21, 0x09},
    {radar_plot_pixels, 22, 0x09},
    {radar_plot_pixels, 23, 0x09},
    {radar_plot_pixels, 24, 0x09},
    {radar_plot_pixels, 25, 0x09},
    {radar_plot_pixels, 26, 0x09},
    {radar_plot_pixels, 27, 0x09},
    {radar_plot_pixels, 28, 0x09},
    {radar_plot_pixels, 29, 0x09},
    {radar_plot_pixels, 30, 0x09},
    {radar_plot_pixels, 31, 0x09},
    {radar_plot_pixels, 32, 0x09},
    {radar_plot_pixels, 33, 0x30},
    {radar_plot_pixels, 34, 0x09},
    {radar_plot_pixels, 35, 0x09},
    {radar_plot_pixels, 36, 0x09},
    {radar_plot_pixels, 37, 0x09},
    {radar_plot_pixels, 38, 0x09},
    {radar_plot_pixels, 39, 0x09},
    {radar_plot_pixels, 40, 0x09},
    {radar_plot_pixels, 41, 0x09},
    {radar_plot_pixels, 42, 0x09},
    {radar_plot_pixels, 43, 0x09},
    {radar_plot_pixels, 44, 0x09},
    {radar_plot_pixels, 45, 0x09},
    {radar_plot_pixels, 46, 0x09},
    {radar_plot_pixels, 47, 0x09},
    {radar_plot_game, 85656, 0x02},
    {radar_plot_game, 85657, 0x00},
    {radar_plot_game, 85658, 0x00},
    {radar_plot_game, 85659, 0x00},
    {radar_plot_plots, 0, 0x2e},
    {radar_plot_plots, 1, 0x84},
    {radar_plot_plots, 2, 0x47},
    {radar_plot_plots, 3, 0x00},
    {radar_plot_plots, 4, 0x00},
    {radar_plot_plots, 5, 0x00},
    {radar_plot_plots, 6, 0x1b},
    {radar_plot_plots, 7, 0x00},
    {radar_plot_plots, 8, 0x00},
    {radar_plot_plots, 9, 0x00},
    {radar_plot_plots, 10, 0x20},
    {radar_plot_plots, 11, 0x13},
    {radar_plot_plots, 12, 0x4d},
    {radar_plot_plots, 13, 0x00},
    {radar_plot_plots, 14, 0x00},
    {radar_plot_plots, 15, 0x00},
    {radar_plot_plots, 16, 0x1c},
    {radar_plot_plots, 17, 0x00},
    {radar_plot_plots, 18, 0x00},
    {radar_plot_plots, 19, 0x00},
    {radar_plot_pixels, 0, 0x09},
    {radar_plot_pixels, 1, 0x09},
    {radar_plot_pixels, 2, 0x09},
    {radar_plot_pixels, 3, 0x09},
    {radar_plot_pixels, 4, 0x09},
    {radar_plot_pixels, 5, 0x09},
    {radar_plot_pixels, 6, 0x09},
    {radar_plot_pixels, 7, 0x09},
    {radar_plot_pixels, 8, 0x09},
    {radar_plot_pixels, 9, 0x09},
    {radar_plot_pixels, 10, 0x09},
    {radar_plot_pixels, 11, 0x09},
    {radar_plot_pixels, 12, 0x09},
    {radar_plot_pixels, 13, 0x09},
    {radar_plot_pixels, 14, 0x09},
    {radar_plot_pixels, 15, 0x09},
    {radar_plot_pixels, 16, 0x09},
    {radar_plot_pixels, 17, 0x09},
    {radar_plot_pixels, 18, 0x09},
    {radar_plot_pixels, 19, 0x09},
    {radar_plot_pixels, 20, 0x09},
    {radar_plot_pixels, 21, 0x09},
    {radar_plot_pixels, 22, 0x09},
    {radar_plot_pixels, 23, 0x09},
    {radar_plot_pixels, 24, 0x09},
    {radar_plot_pixels, 25, 0x09},
    {radar_plot_pixels, 26, 0x09},
    {radar_plot_pixels, 27, 0x09},
    {radar_plot_pixels, 28, 0x09},
    {radar_plot_pixels, 29, 0x09},
    {radar_plot_pixels, 30, 0x09},
    {radar_plot_pixels, 31, 0x09},
    {radar_plot_pixels, 32, 0x09},
    {radar_plot_pixels, 33, 0x09},
    {radar_plot_pixels, 34, 0x6b},
    {radar_plot_pixels, 35, 0x09},
    {radar_plot_pixels, 36, 0x09},
    {radar_plot_pixels, 37, 0x09},
    {radar_plot_pixels, 38, 0x09},
    {radar_plot_pixels, 39, 0x09},
    {radar_plot_pixels, 40, 0x09},
    {radar_plot_pixels, 41, 0x09},
    {radar_plot_pixels, 42, 0x09},
    {radar_plot_pixels, 43, 0x09},
    {radar_plot_pixels, 44, 0x09},
    {radar_plot_pixels, 45, 0x09},
    {radar_plot_pixels, 46, 0x09},
    {radar_plot_pixels, 47, 0x09},
    {radar_plot_game, 85656, 0x01},
    {radar_plot_game, 85657, 0x00},
    {radar_plot_game, 85658, 0x00},
    {radar_plot_game, 85659, 0x00},
    {radar_plot_plots, 0, 0xef},
    {radar_plot_plots, 1, 0x16},
    {radar_plot_plots, 2, 0xf6},
    {radar_plot_plots, 3, 0xff},
    {radar_plot_plots, 4, 0xff},
    {radar_plot_plots, 5, 0xff},
    {radar_plot_plots, 6, 0x64},
    {radar_plot_plots, 7, 0x00},
    {radar_plot_plots, 8, 0x00},
    {radar_plot_plots, 9, 0x00},
    {radar_plot_pixels, 0, 0x09},
    {radar_plot_pixels, 1, 0x09},
    {radar_plot_pixels, 2, 0x09},
    {radar_plot_pixels, 3, 0x09},
    {radar_plot_pixels, 4, 0x09},
    {radar_plot_pixels, 5, 0x09},
    {radar_plot_pixels, 6, 0x09},
    {radar_plot_pixels, 7, 0x09},
    {radar_plot_pixels, 8, 0x09},
    {radar_plot_pixels, 9, 0x09},
    {radar_plot_pixels, 10, 0x09},
    {radar_plot_pixels, 11, 0x09},
    {radar_plot_pixels, 12, 0x09},
    {radar_plot_pixels, 13, 0x09},
    {radar_plot_pixels, 14, 0xff},
    {radar_plot_pixels, 15, 0x09},
    {radar_plot_pixels, 16, 0x09},
    {radar_plot_pixels, 17, 0x09},
    {radar_plot_pixels, 18, 0x09},
    {radar_plot_pixels, 19, 0x09},
    {radar_plot_pixels, 20, 0x09},
    {radar_plot_pixels, 21, 0x09},
    {radar_plot_pixels, 22, 0x09},
    {radar_plot_pixels, 23, 0x09},
    {radar_plot_pixels, 24, 0x09},
    {radar_plot_pixels, 25, 0x09},
    {radar_plot_pixels, 26, 0x09},
    {radar_plot_pixels, 27, 0x09},
    {radar_plot_pixels, 28, 0x09},
    {radar_plot_pixels, 29, 0x09},
    {radar_plot_pixels, 30, 0x09},
    {radar_plot_pixels, 31, 0x09},
    {radar_plot_pixels, 32, 0x09},
    {radar_plot_pixels, 33, 0x09},
    {radar_plot_pixels, 34, 0x09},
    {radar_plot_pixels, 35, 0x09},
    {radar_plot_pixels, 36, 0x09},
    {radar_plot_pixels, 37, 0x09},
    {radar_plot_pixels, 38, 0x09},
    {radar_plot_pixels, 39, 0x09},
    {radar_plot_pixels, 40, 0x09},
    {radar_plot_pixels, 41, 0x09},
    {radar_plot_pixels, 42, 0x09},
    {radar_plot_pixels, 43, 0x09},
    {radar_plot_pixels, 44, 0x09},
    {radar_plot_pixels, 45, 0x09},
    {radar_plot_pixels, 46, 0x09},
    {radar_plot_pixels, 47, 0x09},
};
enum RadarPlotCalled : uint8_t { radar_plot_calls_get_host, radar_plot_calls_get_device, radar_plot_calls_upload, radar_plot_calls_release, radar_plot_calls_frame };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadarPlotCall {
    RadarPlotCalled called{};
    uint8_t argument_count{};
    RadarPlotRef arguments[2]{};
    RadarPlotRef result{};
};
inline constexpr RadarPlotCall radar_plot_calls[] = {
    {radar_plot_calls_frame, 2, {{-1, 11}, {-1, 2}}, {-1, 0}},
    {radar_plot_calls_frame, 2, {{-1, 15}, {-1, 5}}, {-1, 0}},
    {radar_plot_calls_frame, 2, {{-1, 12}, {-1, 5}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_get_device, 1, {{radar_plot_host, 0}}, {radar_plot_device, 0}},
    {radar_plot_calls_upload, 2, {{radar_plot_device, 0}, {-1, 17}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_release, 1, {{radar_plot_host, 0}}, {-1, 0}},
    {radar_plot_calls_frame, 2, {{-1, 11}, {-1, 2}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_frame, 2, {{-1, 13}, {-1, 5}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_frame, 2, {{-1, 23}, {-1, 0}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_frame, 2, {{-1, 14}, {-1, 5}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_get_device, 1, {{radar_plot_host, 0}}, {radar_plot_device, 0}},
    {radar_plot_calls_upload, 2, {{radar_plot_device, 0}, {-1, 18}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_release, 1, {{radar_plot_host, 0}}, {-1, 0}},
    {radar_plot_calls_frame, 2, {{-1, 11}, {-1, 5}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_frame, 2, {{-1, 15}, {-1, 2}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_frame, 2, {{-1, 12}, {-1, 5}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_frame, 2, {{-1, 22}, {-1, 0}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_get_device, 1, {{radar_plot_host, 0}}, {radar_plot_device, 0}},
    {radar_plot_calls_upload, 2, {{radar_plot_device, 0}, {-1, 19}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_release, 1, {{radar_plot_host, 0}}, {-1, 0}},
    {radar_plot_calls_frame, 2, {{-1, 11}, {-1, 2}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_frame, 2, {{-1, 13}, {-1, 5}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_frame, 2, {{-1, 14}, {-1, 2}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_get_device, 1, {{radar_plot_host, 0}}, {radar_plot_device, 0}},
    {radar_plot_calls_upload, 2, {{radar_plot_device, 0}, {-1, 20}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_release, 1, {{radar_plot_host, 0}}, {-1, 0}},
    {radar_plot_calls_frame, 2, {{-1, 11}, {-1, 2}}, {-1, 0}},
    {radar_plot_calls_frame, 2, {{-1, 15}, {-1, 2}}, {-1, 0}},
    {radar_plot_calls_frame, 2, {{-1, 12}, {-1, 2}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_get_device, 1, {{radar_plot_host, 0}}, {radar_plot_device, 0}},
    {radar_plot_calls_upload, 2, {{radar_plot_device, 0}, {-1, 21}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_release, 1, {{radar_plot_host, 0}}, {-1, 0}},
    {radar_plot_calls_frame, 2, {{-1, 11}, {-1, 2}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_frame, 2, {{-1, 13}, {-1, 2}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_frame, 2, {{-1, 23}, {-1, 0}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_frame, 2, {{-1, 14}, {-1, 5}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_get_device, 1, {{radar_plot_host, 0}}, {radar_plot_device, 0}},
    {radar_plot_calls_upload, 2, {{radar_plot_device, 0}, {-1, 22}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_release, 1, {{radar_plot_host, 0}}, {-1, 0}},
    {radar_plot_calls_frame, 2, {{-1, 11}, {-1, 5}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_frame, 2, {{-1, 11}, {-1, 5}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_get_device, 1, {{radar_plot_host, 0}}, {radar_plot_device, 0}},
    {radar_plot_calls_upload, 2, {{radar_plot_device, 0}, {-1, 23}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_release, 1, {{radar_plot_host, 0}}, {-1, 0}},
    {radar_plot_calls_frame, 2, {{-1, 12}, {-1, 5}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_frame, 2, {{-1, 13}, {-1, 2}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_get_device, 1, {{radar_plot_host, 0}}, {radar_plot_device, 0}},
    {radar_plot_calls_upload, 2, {{radar_plot_device, 0}, {-1, 24}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_release, 1, {{radar_plot_host, 0}}, {-1, 0}},
    {radar_plot_calls_frame, 2, {{-1, 11}, {-1, 5}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_get_device, 1, {{radar_plot_host, 0}}, {radar_plot_device, 0}},
    {radar_plot_calls_upload, 2, {{radar_plot_device, 0}, {-1, 25}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_release, 1, {{radar_plot_host, 0}}, {-1, 0}},
    {radar_plot_calls_frame, 2, {{-1, 12}, {-1, 2}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_frame, 2, {{-1, 11}, {-1, 5}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_get_device, 1, {{radar_plot_host, 0}}, {radar_plot_device, 0}},
    {radar_plot_calls_upload, 2, {{radar_plot_device, 0}, {-1, 26}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_release, 1, {{radar_plot_host, 0}}, {-1, 0}},
    {radar_plot_calls_frame, 2, {{-1, 12}, {-1, 5}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_frame, 2, {{-1, 14}, {-1, 2}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_frame, 2, {{-1, 24}, {-1, 0}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_get_device, 1, {{radar_plot_host, 0}}, {radar_plot_device, 0}},
    {radar_plot_calls_upload, 2, {{radar_plot_device, 0}, {-1, 27}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_release, 1, {{radar_plot_host, 0}}, {-1, 0}},
    {radar_plot_calls_frame, 2, {{-1, 11}, {-1, 2}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_get_device, 1, {{radar_plot_host, 0}}, {radar_plot_device, 0}},
    {radar_plot_calls_upload, 2, {{radar_plot_device, 0}, {-1, 28}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_release, 1, {{radar_plot_host, 0}}, {-1, 0}},
    {radar_plot_calls_frame, 2, {{-1, 15}, {-1, 2}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_get_device, 1, {{radar_plot_host, 0}}, {radar_plot_device, 0}},
    {radar_plot_calls_upload, 2, {{radar_plot_device, 0}, {-1, 29}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_release, 1, {{radar_plot_host, 0}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_get_device, 1, {{radar_plot_host, 0}}, {radar_plot_device, 0}},
    {radar_plot_calls_upload, 2, {{radar_plot_device, 0}, {-1, 30}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_release, 1, {{radar_plot_host, 0}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_get_device, 1, {{radar_plot_host, 0}}, {radar_plot_device, 0}},
    {radar_plot_calls_upload, 2, {{radar_plot_device, 0}, {-1, 31}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_release, 1, {{radar_plot_host, 0}}, {-1, 0}},
    {radar_plot_calls_frame, 2, {{-1, 11}, {-1, 2}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_frame, 2, {{-1, 11}, {-1, 2}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_get_device, 1, {{radar_plot_host, 0}}, {radar_plot_device, 0}},
    {radar_plot_calls_upload, 2, {{radar_plot_device, 0}, {-1, 32}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_release, 1, {{radar_plot_host, 0}}, {-1, 0}},
    {radar_plot_calls_frame, 2, {{-1, 11}, {-1, 2}}, {-1, 0}},
    {radar_plot_calls_frame, 2, {{-1, 11}, {-1, 2}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_get_device, 1, {{radar_plot_host, 0}}, {radar_plot_device, 0}},
    {radar_plot_calls_upload, 2, {{radar_plot_device, 0}, {-1, 33}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_release, 1, {{radar_plot_host, 0}}, {-1, 0}},
    {radar_plot_calls_frame, 2, {{-1, 11}, {-1, 5}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_get_device, 1, {{radar_plot_host, 0}}, {radar_plot_device, 0}},
    {radar_plot_calls_upload, 2, {{radar_plot_device, 0}, {-1, 34}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_release, 1, {{radar_plot_host, 0}}, {-1, 0}},
    {radar_plot_calls_frame, 2, {{-1, 11}, {-1, 2}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_frame, 2, {{-1, 12}, {-1, 5}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_frame, 2, {{-1, 22}, {-1, 0}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_get_device, 1, {{radar_plot_host, 0}}, {radar_plot_device, 0}},
    {radar_plot_calls_upload, 2, {{radar_plot_device, 0}, {-1, 35}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_release, 1, {{radar_plot_host, 0}}, {-1, 0}},
    {radar_plot_calls_frame, 2, {{-1, 12}, {-1, 5}}, {radar_plot_sprite, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_get_device, 1, {{radar_plot_host, 0}}, {radar_plot_device, 0}},
    {radar_plot_calls_upload, 2, {{radar_plot_device, 0}, {-1, 36}}, {-1, 0}},
    {radar_plot_calls_get_host, 0, {}, {radar_plot_host, 0}},
    {radar_plot_calls_release, 1, {{radar_plot_host, 0}}, {-1, 0}},
};
// End of reference cases yngryrnswq.
// clang-format on

struct Markers {
    std::span<const RadarPlotCall> calls{};
    core::PictureSurface target{};
    core::Picture sprite{};
    uint8_t ink{};
    std::array<uint8_t, 48> pixels{};

    static core::PictureSurface& surface(void* context, oa_ref32 slot) {
        OA_CHECK(slot == radar_plot_surface);
        return static_cast<Markers*>(context)->target;
    }

    static uint8_t* resolve(void* context, oa_ref32 slot) {
        auto& images = *static_cast<Markers*>(context);
        OA_CHECK(slot == radar_plot_pixels || slot == radar_plot_ink);
        return slot == radar_plot_pixels ? images.pixels.data() : &images.ink;
    }

    static const core::Picture* frame(void* context, oa_ref32 sequence, int32_t index) {
        auto& images = *static_cast<Markers*>(context);
        OA_CHECK(!images.calls.empty());
        if (images.calls.empty())
            return nullptr;
        const auto& call = images.calls.front();
        images.calls = images.calls.subspan(1);
        OA_CHECK(call.called == radar_plot_calls_frame);
        OA_CHECK(call.arguments[0].offset == sequence);
        OA_CHECK(call.arguments[1].offset == index);
        return call.result.buffer == radar_plot_sprite ? &images.sprite : nullptr;
    }

    static void upload(void* context, oa_ref32 texture) {
        auto& images = *static_cast<Markers*>(context);
        const auto calls = images.calls;
        OA_CHECK(calls.size() == 5);
        if (calls.size() != 5)
            return;
        OA_CHECK(calls[0].called == radar_plot_calls_get_host);
        OA_CHECK(calls[1].called == radar_plot_calls_get_device);
        OA_CHECK(calls[2].called == radar_plot_calls_upload);
        OA_CHECK(calls[2].arguments[0].buffer == calls[1].result.buffer);
        OA_CHECK(calls[2].arguments[1].offset == texture);
        OA_CHECK(calls[3].called == radar_plot_calls_get_host);
        OA_CHECK(calls[4].called == radar_plot_calls_release);
        images.calls = {};
    }
};

void plot_cases() {
    using namespace oa::kingdoms;
    for (auto c : radar_plot_cases) {
        KingdomsGame game{};
        game.screen_div_x = c.game_scale_x;
        game.screen_div_y = c.game_scale_y;
        game.periodic_seat = c.game_seat;
        game.players[game.periodic_seat].los_pitch = c.game_pitch;
        game.players[game.periodic_seat].los_rows = c.game_rows;
        game.plot_count = c.game_count;
        game.hover_unit = c.game_hover;
        auto radar = widget(c);
        radar.blink.panel.x = c.radar_x;
        radar.blink.panel.y = c.radar_y;
        radar.blink.toggle = c.radar_blink;
        radar.expanded = c.radar_expanded;
        radar.final_texture = c.radar_texture;
        radar.final_surface = static_cast<oa_ref32>(c.radar_surface.buffer);
        std::copy_n(c.radar_blips, 5, radar.blips);
        std::copy_n(c.radar_highlights, 5, radar.highlights);
        KingdomsMatchSettings settings{};
        settings.los_on = c.settings_los;
        settings.mapping_on = c.settings_mapping;
        sim::visibility::SightBuffers sight{};
        sight.grid = c.words_bits;
        sight.los[game.periodic_seat] = c.coverage_value;
        std::array<KingdomsPlayerInfo, 2> players{};
        players[0].colour = c.blue_index;
        players[1].colour = c.red_index;
        std::array<KingdomsUnitDef, 4> defs{};
        std::array<KingdomsUnit, 3> units{};
        std::array<KingdomsShot, 2> shots{};
        std::array<KingdomsWeapon, 3> weapons{};
        units[0].slot_index = c.units_slot0;
        units[0].carrier = c.units_carrier0;
        units[0].seat_byte = c.units_seat0;
        units[0].attach_extra = c.units_hit0;
        units[0].flags = c.units_flags0;
        units[0].pos_x = c.units_x0;
        units[0].pos_y = c.units_y0;
        units[0].pos_z = c.units_z0;
        units[0].def = 1;
        defs[1].trait_flags = c.traits_flags0;
        units[1].slot_index = c.units_slot1;
        units[1].carrier = c.units_carrier1;
        units[1].seat_byte = c.units_seat1;
        units[1].attach_extra = c.units_hit1;
        units[1].flags = c.units_flags1;
        units[1].pos_x = c.units_x1;
        units[1].pos_y = c.units_y1;
        units[1].pos_z = c.units_z1;
        units[1].def = 2;
        defs[2].trait_flags = c.traits_flags1;
        units[2].slot_index = c.units_slot2;
        units[2].carrier = c.units_carrier2;
        units[2].seat_byte = c.units_seat2;
        units[2].attach_extra = c.units_hit2;
        units[2].flags = c.units_flags2;
        units[2].pos_x = c.units_x2;
        units[2].pos_y = c.units_y2;
        units[2].pos_z = c.units_z2;
        units[2].def = 3;
        defs[3].trait_flags = c.traits_flags2;
        shots[0].owner_byte = c.shots_owner0;
        shots[0].live_x = c.shots_x0;
        shots[0].live_y = c.shots_y0;
        shots[0].live_z = c.shots_z0;
        shots[0].weapon = 1;
        weapons[1].flags = c.types_flags0;
        shots[1].owner_byte = c.shots_owner1;
        shots[1].live_x = c.shots_x1;
        shots[1].live_y = c.shots_y1;
        shots[1].live_z = c.shots_z1;
        shots[1].weapon = 2;
        weapons[2].flags = c.types_flags1;
        Markers images{};
        images.target.width = c.surface_dims[0];
        images.target.height = c.surface_dims[1];
        images.target.pitch = c.surface_dims[2];
        images.target.clip = {
            c.surface_clip[0], c.surface_clip[1], c.surface_clip[2], c.surface_clip[3]
        };
        images.target.pixels = static_cast<oa_ref32>(c.surface_plane.buffer);
        images.target.flags = c.surface_flags;
        images.sprite.width = c.sprite_w;
        images.sprite.height = c.sprite_h;
        images.sprite.data = static_cast<oa_ref32>(c.sprite_data.buffer);
        images.ink = c.ink_colour;
        images.calls = std::span{radar_plot_calls}.subspan(c.first_call, c.call_count);
        std::array<sim::orders::PlotMark, 3> plots{};
        auto bytes = std::as_writable_bytes(std::span{plots});
        std::fill(bytes.begin(), bytes.end(), std::byte{0x5a});
        auto picks = plots;
        auto expected = game;
        auto pixels = images.pixels;
        for (const auto& change :
             std::span{radar_plot_changes}.subspan(c.first_change, c.change_count)) {
            if (change.buffer == radar_plot_game)
                apply(expected, change);
            else if (change.buffer == radar_plot_plots)
                apply(picks, change);
            else {
                OA_CHECK(change.buffer == radar_plot_pixels);
                apply(pixels, change);
            }
        }
        const hud::RadarContacts contacts{
            units,
            defs,
            players,
            std::span{shots}.first(static_cast<std::size_t>(c.count)),
            weapons,
            plots,
            sight,
            settings,
            c.prefs_reveal != 0
        };
        const core::CursorDisplay display{};
        const core::CursorHooks hooks{};
        const hud::RadarMarkers markers{
            {{&images, Markers::resolve, nullptr}, &images, Markers::surface, Markers::upload},
            display,
            hooks,
            Markers::frame
        };
        hud::match_plot_visible_units(game, radar, contacts, markers);
        OA_CHECK(images.calls.empty());
        OA_CHECK(images.pixels == pixels);
        OA_CHECK(std::memcmp(&expected, &game, sizeof game) == 0);
        OA_CHECK(std::memcmp(&picks, &plots, sizeof plots) == 0);
    }
}
} // namespace

int main() {
    view_cases();
    pointer_cases();
    map_cases();
    plot_cases();
    return oa::test::check_exit_status();
}
