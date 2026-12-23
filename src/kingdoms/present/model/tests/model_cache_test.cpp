// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model.hpp"

#include "oa/formats/objects3d.hpp"
#include "oa/kingdoms/data/defs_effects/animations.hpp"
#include "oa/kingdoms/present/scene/render_profile.hpp"
#include "oa/present/gpu_world/model_meshes.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace oa::kingdoms;
namespace model = oa::kingdoms::present::model;
using Bytes = std::vector<uint8_t>;

// clang-format off
// Reference cases, generated: set zjtxzjqntz, 8 cases. Do not edit by hand.
enum UnitGeometryBuffer : int8_t { unit_geometry_packed, unit_geometry_source, unit_geometry_film, unit_geometry_plays, unit_geometry_archive, unit_geometry_table, unit_geometry_key, unit_geometry_lookup, unit_geometry_node, unit_geometry_key_copy, unit_geometry_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UnitGeometryRef {
    int8_t buffer{};
    int64_t offset{};
};
struct UnitGeometryCase {
    UnitGeometryRef model{};
    uint32_t source_words[102]{};
    uint16_t film_length{};
    uint16_t film_repeat{};
    uint8_t film_name[16]{};
    UnitGeometryRef film_picture{};
    uint16_t film_duration{};
    uint16_t archive_count{};
    UnitGeometryRef archive_sequence{};
    UnitGeometryRef table_second{};
    uint8_t key_text[5]{};
    UnitGeometryRef lookup_record{};
    UnitGeometryRef lookup_insert{};
    UnitGeometryRef node_root{};
    int32_t game_count{};
    UnitGeometryRef game_refs{};
    UnitGeometryRef active{};
    UnitGeometryRef end{};
    UnitGeometryRef result{};
    /// Index into unit_geometry_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into unit_geometry_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr UnitGeometryCase unit_geometry_cases[] = {
    {{unit_geometry_key, 0}, {1u, 3u, 1u, 4294967295u, 2147483647u, 4294967295u, 2147483647u, 360u, 0u, 156u, 264u, 0u, 0u, 1u, 3u, 1u, 4294967295u, 2147483648u, 2147483648u, 2147483648u, 368u, 0u, 192u, 296u, 0u, 0u, 1u, 3u, 1u, 4294967295u, 2147483647u, 0u, 2147483648u, 376u, 0u, 228u, 328u, 0u, 0u, 2147483648u, 2198579920u, 209091625u, 2147483648u, 2147483648u, 2147483647u, 847024322u, 3945352928u, 4294965768u, 4294967295u, 2829366880u, 4294967295u, 4294967295u, 2147483648u, 4294967295u, 2147483647u, 0u, 2147483647u, 0u, 2147483647u, 594912222u, 0u, 3228072391u, 4294966190u, 4264u, 2147483648u, 2228u, 19u, 3u, 0u, 384u, 392u, 1312084250u, 2147483647u, 6u, 19u, 3u, 0u, 384u, 392u, 2147483647u, 747u, 6u, 19u, 3u, 0u, 384u, 392u, 4294967295u, 0u, 6u, 1702060386u, 0u, 1735289207u, 0u, 6776172u, 0u, 65536u, 2u, 5205862u, 0u, 0u, 0u}, 1u, 19812u, {70u, 79u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {unit_geometry_film, 128}, 49911u, 1u, {unit_geometry_film, 0}, {unit_geometry_archive, 0}, {85u, 110u, 73u, 116u, 0u}, {-1, 0}, {unit_geometry_node, 0}, {-1, 0}, 2, {unit_geometry_table, 0}, {unit_geometry_game, 0}, {-1, 0}, {unit_geometry_packed, 0}, 0, 89, 0, 8},
    {{unit_geometry_key, 0}, {1u, 3u, 1u, 4294967295u, 2147483647u, 0u, 3214947390u, 360u, 0u, 156u, 264u, 0u, 104u, 1u, 3u, 1u, 4294967295u, 2147483648u, 2147483648u, 2147483648u, 368u, 0u, 192u, 296u, 0u, 0u, 1u, 3u, 1u, 4294967295u, 2147483648u, 1385084237u, 2069796638u, 376u, 0u, 228u, 328u, 0u, 0u, 0u, 0u, 4294967295u, 2147483648u, 4294965869u, 0u, 4294967134u, 0u, 2147483647u, 0u, 2147483647u, 3475u, 0u, 3038852568u, 2147483648u, 2147483647u, 1079354881u, 3460187774u, 2147483647u, 0u, 4294964830u, 0u, 4294967295u, 2147483648u, 1020u, 4294967295u, 0u, 19u, 3u, 0u, 384u, 392u, 4294965095u, 3267u, 6u, 19u, 3u, 0u, 384u, 392u, 2147483648u, 2147483647u, 6u, 19u, 3u, 0u, 384u, 392u, 3458491787u, 4154649352u, 6u, 1702060386u, 0u, 1735289207u, 0u, 6776172u, 0u, 65536u, 2u, 1702060387u, 0u, 0u, 0u}, 1u, 36265u, {111u, 116u, 104u, 101u, 114u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {unit_geometry_film, 128}, 65329u, 1u, {unit_geometry_film, 0}, {unit_geometry_archive, 0}, {85u, 110u, 73u, 116u, 0u}, {-1, 0}, {unit_geometry_node, 0}, {-1, 0}, 2, {unit_geometry_table, 0}, {unit_geometry_game, 0}, {-1, 0}, {unit_geometry_packed, 0}, 89, 155, 8, 8},
    {{unit_geometry_key, 0}, {1u, 3u, 1u, 4294967295u, 1962649354u, 4294967295u, 2147483647u, 360u, 0u, 156u, 264u, 52u, 0u, 1u, 3u, 1u, 4294967295u, 0u, 90166388u, 2147483648u, 368u, 0u, 192u, 296u, 0u, 0u, 1u, 3u, 1u, 4294967295u, 0u, 2147483648u, 4593u, 376u, 0u, 228u, 328u, 0u, 0u, 4294967295u, 4294967295u, 2147483647u, 2147483647u, 0u, 3356429938u, 1505660805u, 975u, 4294966329u, 4294967295u, 2147483648u, 0u, 4294967295u, 864995156u, 0u, 4294964882u, 0u, 2147483647u, 2147483648u, 2147483648u, 2147483647u, 0u, 2378860126u, 2147483648u, 2147483648u, 2147483648u, 4294963774u, 19u, 3u, 0u, 384u, 392u, 2147483648u, 0u, 6u, 19u, 3u, 0u, 384u, 392u, 0u, 2147483648u, 6u, 19u, 3u, 0u, 384u, 392u, 2147483647u, 0u, 6u, 1702060386u, 0u, 1735289207u, 0u, 6776172u, 0u, 65536u, 2u, 5205862u, 0u, 0u, 0u}, 2u, 12859u, {70u, 79u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {unit_geometry_film, 128}, 3625u, 1u, {unit_geometry_film, 0}, {unit_geometry_archive, 0}, {85u, 110u, 73u, 116u, 0u}, {-1, 0}, {unit_geometry_node, 0}, {-1, 0}, 2, {unit_geometry_table, 0}, {unit_geometry_game, 0}, {-1, 0}, {unit_geometry_packed, 0}, 244, 160, 16, 10},
    {{unit_geometry_key, 0}, {1u, 3u, 1u, 4294967295u, 4294967295u, 2147483647u, 956268122u, 360u, 0u, 156u, 264u, 52u, 104u, 1u, 3u, 1u, 4294967295u, 4294967295u, 2147483647u, 4294967295u, 368u, 0u, 192u, 296u, 0u, 0u, 1u, 3u, 1u, 4294967295u, 2604692345u, 4294964176u, 916u, 376u, 0u, 228u, 328u, 0u, 0u, 0u, 2147483647u, 4294967295u, 4294962955u, 2147483648u, 4294962591u, 4294967295u, 3432159041u, 2147483647u, 2147483648u, 4838u, 2147483647u, 2147483647u, 2147483648u, 2231395673u, 4294967295u, 4294965098u, 0u, 4294962484u, 2147483647u, 1649u, 0u, 0u, 4294967295u, 0u, 0u, 4294967295u, 19u, 3u, 0u, 384u, 392u, 2147483647u, 4294963603u, 6u, 19u, 3u, 0u, 384u, 392u, 1610185129u, 4025u, 6u, 19u, 3u, 0u, 384u, 392u, 4154728419u, 4294965098u, 6u, 1702060386u, 0u, 1735289207u, 0u, 6776172u, 0u, 65536u, 2u, 1953066581u, 1330073420u, 49u, 0u}, 10u, 18064u, {117u, 78u, 73u, 84u, 108u, 111u, 103u, 111u, 49u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {unit_geometry_film, 128}, 47974u, 1u, {unit_geometry_film, 0}, {unit_geometry_archive, 0}, {85u, 110u, 73u, 116u, 0u}, {-1, 0}, {unit_geometry_node, 0}, {-1, 0}, 2, {unit_geometry_table, 0}, {unit_geometry_game, 0}, {-1, 0}, {unit_geometry_packed, 0}, 404, 252, 26, 8},
    {{unit_geometry_key, 0}, {1u, 3u, 1u, 4294967295u, 4294967295u, 4294967295u, 4294966946u, 360u, 0u, 156u, 264u, 52u, 104u, 1u, 3u, 1u, 4294967295u, 4294967295u, 2147483647u, 4294964663u, 368u, 0u, 192u, 296u, 0u, 0u, 1u, 3u, 1u, 4294967295u, 4294964547u, 2147483647u, 4294967295u, 376u, 0u, 228u, 328u, 0u, 0u, 2147483648u, 4294964596u, 3555u, 4294967295u, 2487u, 4294967295u, 2147483648u, 2147483648u, 2147483648u, 2949u, 2147483647u, 4294967295u, 3991914277u, 4701u, 2147483647u, 2147483648u, 2147483647u, 2147483648u, 0u, 4294966115u, 4294967295u, 2147483647u, 4294967295u, 690070038u, 3610096601u, 4294967295u, 2147483647u, 19u, 3u, 0u, 384u, 392u, 2147483647u, 0u, 6u, 19u, 3u, 0u, 384u, 392u, 4294967295u, 0u, 6u, 19u, 3u, 0u, 384u, 392u, 1295u, 689u, 6u, 1702060386u, 0u, 1735289207u, 0u, 6776172u, 0u, 65536u, 2u, 1701344367u, 114u, 0u, 0u}, 10u, 1601u, {79u, 84u, 72u, 69u, 82u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {unit_geometry_film, 128}, 34888u, 1u, {unit_geometry_film, 0}, {unit_geometry_archive, 0}, {85u, 110u, 73u, 116u, 0u}, {-1, 0}, {unit_geometry_node, 0}, {-1, 0}, 2, {unit_geometry_table, 0}, {unit_geometry_game, 0}, {-1, 0}, {unit_geometry_packed, 0}, 656, 262, 34, 11},
    {{unit_geometry_key, 0}, {1u, 3u, 1u, 4294967295u, 4294967295u, 2147483647u, 2147483648u, 360u, 0u, 156u, 264u, 52u, 104u, 1u, 3u, 1u, 4294967295u, 2594405095u, 4294967295u, 2147483647u, 368u, 0u, 192u, 296u, 0u, 0u, 1u, 3u, 1u, 4294967295u, 4294967295u, 0u, 2147483647u, 376u, 0u, 228u, 328u, 0u, 0u, 654469391u, 2147483647u, 4294967295u, 2147483648u, 4294965530u, 0u, 4294967295u, 1978466153u, 4510u, 2147483647u, 2147483648u, 0u, 2147483647u, 0u, 2147483648u, 0u, 2147483648u, 4294963107u, 0u, 2147483647u, 2147483647u, 0u, 2147483648u, 2573859196u, 4294966621u, 2147483647u, 0u, 19u, 3u, 0u, 384u, 392u, 2147483647u, 0u, 1u, 19u, 3u, 0u, 384u, 392u, 1987186314u, 3966u, 1u, 19u, 3u, 0u, 384u, 392u, 2147483647u, 1278133217u, 1u, 1702060386u, 0u, 1735289207u, 0u, 6776172u, 0u, 65536u, 2u, 1330073420u, 0u, 0u, 0u}, 4u, 57275u, {108u, 111u, 103u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {unit_geometry_film, 128}, 64056u, 1u, {unit_geometry_film, 0}, {unit_geometry_archive, 0}, {85u, 110u, 73u, 116u, 0u}, {-1, 0}, {unit_geometry_node, 0}, {-1, 0}, 2, {unit_geometry_table, 0}, {unit_geometry_game, 0}, {-1, 0}, {unit_geometry_packed, 0}, 918, 244, 45, 11},
    {{unit_geometry_key, 0}, {1u, 3u, 1u, 4294967295u, 1288u, 4294962800u, 2147483647u, 360u, 0u, 156u, 264u, 52u, 104u, 1u, 3u, 1u, 4294967295u, 2147483647u, 4294964386u, 0u, 368u, 0u, 192u, 296u, 0u, 0u, 1u, 3u, 1u, 4294967295u, 2147483647u, 2147483648u, 2147483647u, 376u, 0u, 228u, 328u, 0u, 0u, 1212170149u, 1975u, 0u, 2637u, 2147483647u, 2147483648u, 2147483648u, 2147483647u, 4294963701u, 0u, 2147483648u, 3143527568u, 0u, 4055u, 4294967295u, 2147483648u, 4294967295u, 2147483648u, 4294967295u, 4294967295u, 0u, 2147483647u, 563474132u, 4294967295u, 4294964160u, 2147483648u, 4294967295u, 19u, 3u, 0u, 384u, 0u, 4294967295u, 2147483647u, 6u, 19u, 3u, 0u, 384u, 0u, 2147483648u, 0u, 6u, 19u, 3u, 0u, 384u, 0u, 4294966087u, 0u, 6u, 1702060386u, 0u, 1735289207u, 0u, 6776172u, 0u, 65536u, 2u, 0u, 0u, 0u, 0u}, 3u, 31725u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {unit_geometry_film, 128}, 54530u, 1u, {unit_geometry_film, 0}, {unit_geometry_archive, 0}, {85u, 110u, 73u, 116u, 0u}, {-1, 0}, {unit_geometry_node, 0}, {-1, 0}, 2, {unit_geometry_table, 0}, {unit_geometry_game, 0}, {-1, 0}, {unit_geometry_packed, 0}, 1162, 209, 56, 8},
    {{unit_geometry_key, 0}, {1u, 3u, 1u, 4294967295u, 2147483648u, 4294962426u, 1331u, 360u, 0u, 156u, 264u, 0u, 0u, 1u, 3u, 1u, 4294967295u, 1291993241u, 2147483648u, 2147483648u, 368u, 0u, 192u, 296u, 0u, 0u, 1u, 3u, 1u, 4294967295u, 2147483648u, 4294964543u, 0u, 376u, 0u, 228u, 328u, 0u, 0u, 2366u, 0u, 2147483647u, 0u, 1929u, 4294965488u, 1392984925u, 2147483648u, 2147483647u, 2147483647u, 4294967295u, 2147483648u, 4294967295u, 2147483648u, 0u, 2501891085u, 2147483648u, 2147483648u, 953034538u, 4294962476u, 4294967295u, 4294964804u, 4294967295u, 2147483647u, 4294967295u, 3409u, 0u, 19u, 3u, 0u, 384u, 392u, 2147483647u, 2147483647u, 6u, 19u, 3u, 0u, 384u, 392u, 4294967295u, 1868724260u, 6u, 19u, 3u, 0u, 384u, 392u, 2147483647u, 3548934760u, 6u, 1702060386u, 0u, 1735289207u, 0u, 6776172u, 0u, 65536u, 2u, 5205862u, 0u, 0u, 0u}, 1u, 18644u, {70u, 79u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {unit_geometry_film, 128}, 17299u, 1u, {unit_geometry_film, 0}, {unit_geometry_archive, 0}, {85u, 110u, 73u, 116u, 0u}, {unit_geometry_node, 0}, {unit_geometry_node, 0}, {unit_geometry_packed, 0}, 2, {unit_geometry_table, 0}, {unit_geometry_game, 0}, {-1, 0}, {unit_geometry_packed, 0}, 1371, 4, 64, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UnitGeometryChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr UnitGeometryChange unit_geometry_changes[] = {
    {unit_geometry_packed, 0, 0x01},
    {unit_geometry_packed, 4, 0x03},
    {unit_geometry_packed, 8, 0x01},
    {unit_geometry_packed, 12, 0xff},
    {unit_geometry_packed, 13, 0xff},
    {unit_geometry_packed, 14, 0xff},
    {unit_geometry_packed, 15, 0xff},
    {unit_geometry_packed, 16, 0x01},
    {unit_geometry_packed, 19, 0x80},
    {unit_geometry_packed, 20, 0xff},
    {unit_geometry_packed, 21, 0xff},
    {unit_geometry_packed, 22, 0xff},
    {unit_geometry_packed, 23, 0xff},
    {unit_geometry_packed, 24, 0x01},
    {unit_geometry_packed, 27, 0x80},
    {unit_geometry_packed, 28, 0x34},
    {unit_geometry_packed, 29, 0x10},
    {unit_geometry_packed, 31, 0x38},
    {unit_geometry_packed, 36, 0x3c},
    {unit_geometry_packed, 37, 0x10},
    {unit_geometry_packed, 39, 0x38},
    {unit_geometry_packed, 40, 0x60},
    {unit_geometry_packed, 41, 0x10},
    {unit_geometry_packed, 43, 0x38},
    {unit_geometry_packed, 52, 0x62},
    {unit_geometry_packed, 53, 0x61},
    {unit_geometry_packed, 54, 0x73},
    {unit_geometry_packed, 55, 0x65},
    {unit_geometry_packed, 63, 0x80},
    {unit_geometry_packed, 64, 0xd0},
    {unit_geometry_packed, 65, 0xaa},
    {unit_geometry_packed, 66, 0x0b},
    {unit_geometry_packed, 67, 0x83},
    {unit_geometry_packed, 68, 0xd7},
    {unit_geometry_packed, 69, 0x83},
    {unit_geometry_packed, 70, 0x89},
    {unit_geometry_packed, 71, 0xf3},
    {unit_geometry_packed, 75, 0x80},
    {unit_geometry_packed, 79, 0x80},
    {unit_geometry_packed, 80, 0x01},
    {unit_geometry_packed, 83, 0x80},
    {unit_geometry_packed, 84, 0x3e},
    {unit_geometry_packed, 85, 0x6f},
    {unit_geometry_packed, 86, 0x83},
    {unit_geometry_packed, 87, 0xcd},
    {unit_geometry_packed, 88, 0xe0},
    {unit_geometry_packed, 89, 0x4e},
    {unit_geometry_packed, 90, 0x29},
    {unit_geometry_packed, 91, 0xeb},
    {unit_geometry_packed, 92, 0xf8},
    {unit_geometry_packed, 93, 0x05},
    {unit_geometry_packed, 96, 0x13},
    {unit_geometry_packed, 100, 0x03},
    {unit_geometry_packed, 108, 0x80},
    {unit_geometry_packed, 109, 0x10},
    {unit_geometry_packed, 111, 0x38},
    {unit_geometry_packed, 112, 0x80},
    {unit_geometry_packed, 113, 0x14},
    {unit_geometry_packed, 115, 0x38},
    {unit_geometry_packed, 116, 0x1a},
    {unit_geometry_packed, 117, 0xd1},
    {unit_geometry_packed, 118, 0x34},
    {unit_geometry_packed, 119, 0x4e},
    {unit_geometry_packed, 120, 0xff},
    {unit_geometry_packed, 121, 0xff},
    {unit_geometry_packed, 122, 0xff},
    {unit_geometry_packed, 123, 0x7f},
    {unit_geometry_packed, 124, 0x04},
    {unit_geometry_packed, 130, 0x01},
    {unit_geometry_packed, 132, 0x02},
    {unit_geometry_packed, 136, 0x66},
    {unit_geometry_packed, 137, 0x6f},
    {unit_geometry_packed, 138, 0x4f},
    {unit_geometry_source, 29, 0x13},
    {unit_geometry_source, 31, 0x38},
    {unit_geometry_source, 37, 0x12},
    {unit_geometry_source, 39, 0x38},
    {unit_geometry_source, 41, 0x13},
    {unit_geometry_source, 43, 0x38},
    {unit_geometry_source, 277, 0x13},
    {unit_geometry_source, 279, 0x38},
    {unit_geometry_source, 281, 0x13},
    {unit_geometry_source, 283, 0x38},
    {unit_geometry_node, 29, 0x10},
    {unit_geometry_node, 31, 0x38},
    {unit_geometry_key_copy, 1, 0x75},
    {unit_geometry_key_copy, 2, 0x6e},
    {unit_geometry_key_copy, 3, 0x69},
    {unit_geometry_key_copy, 4, 0x74},
    {unit_geometry_packed, 0, 0x01},
    {unit_geometry_packed, 4, 0x03},
    {unit_geometry_packed, 8, 0x01},
    {unit_geometry_packed, 12, 0xff},
    {unit_geometry_packed, 13, 0xff},
    {unit_geometry_packed, 14, 0xff},
    {unit_geometry_packed, 15, 0xff},
    {unit_geometry_packed, 16, 0x01},
    {unit_geometry_packed, 19, 0x80},
    {unit_geometry_packed, 24, 0xc2},
    {unit_geometry_packed, 25, 0xcb},
    {unit_geometry_packed, 26, 0x5f},
    {unit_geometry_packed, 27, 0x40},
    {unit_geometry_packed, 28, 0x34},
    {unit_geometry_packed, 29, 0x10},
    {unit_geometry_packed, 31, 0x38},
    {unit_geometry_packed, 36, 0x3c},
    {unit_geometry_packed, 37, 0x10},
    {unit_geometry_packed, 39, 0x38},
    {unit_geometry_packed, 40, 0x60},
    {unit_geometry_packed, 41, 0x10},
    {unit_geometry_packed, 43, 0x38},
    {unit_geometry_packed, 48, 0x90},
    {unit_geometry_packed, 49, 0x10},
    {unit_geometry_packed, 51, 0x38},
    {unit_geometry_packed, 52, 0x62},
    {unit_geometry_packed, 53, 0x61},
    {unit_geometry_packed, 54, 0x73},
    {unit_geometry_packed, 55, 0x65},
    {unit_geometry_packed, 68, 0x01},
    {unit_geometry_packed, 75, 0x80},
    {unit_geometry_packed, 76, 0x6d},
    {unit_geometry_packed, 77, 0xfa},
    {unit_geometry_packed, 78, 0xff},
    {unit_geometry_packed, 79, 0xff},
    {unit_geometry_packed, 84, 0xa2},
    {unit_geometry_packed, 92, 0x01},
    {unit_geometry_packed, 95, 0x80},
    {unit_geometry_packed, 96, 0xff},
    {unit_geometry_packed, 100, 0x03},
    {unit_geometry_packed, 108, 0x80},
    {unit_geometry_packed, 109, 0x10},
    {unit_geometry_packed, 111, 0x38},
    {unit_geometry_packed, 112, 0x88},
    {unit_geometry_packed, 113, 0x10},
    {unit_geometry_packed, 115, 0x38},
    {unit_geometry_packed, 116, 0x67},
    {unit_geometry_packed, 117, 0xf7},
    {unit_geometry_packed, 118, 0xff},
    {unit_geometry_packed, 119, 0xff},
    {unit_geometry_packed, 120, 0xc3},
    {unit_geometry_packed, 121, 0x0c},
    {unit_geometry_packed, 124, 0x07},
    {unit_geometry_packed, 130, 0x01},
    {unit_geometry_packed, 132, 0x02},
    {unit_geometry_packed, 136, 0x63},
    {unit_geometry_packed, 137, 0x61},
    {unit_geometry_packed, 138, 0x73},
    {unit_geometry_packed, 139, 0x65},
    {unit_geometry_packed, 144, 0x01},
    {unit_geometry_packed, 148, 0x03},
    {unit_geometry_packed, 152, 0x01},
    {unit_geometry_packed, 156, 0xff},
    {unit_geometry_packed, 157, 0xff},
    {unit_geometry_packed, 158, 0xff},
    {unit_geometry_packed, 159, 0xff},
    {unit_geometry_packed, 163, 0x80},
    {unit_geometry_packed, 164, 0x4d},
    {unit_geometry_packed, 165, 0xb5},
    {unit_geometry_packed, 166, 0x8e},
    {unit_geometry_packed, 167, 0x52},
    {unit_geometry_packed, 168, 0xe2},
    {unit_geometry_packed, 169, 0x68},
    {unit_geometry_packed, 170, 0xa1},
    {unit_geometry_packed, 171, 0x84},
    {unit_geometry_packed, 172, 0xc4},
    {unit_geometry_packed, 173, 0x10},
    {unit_geometry_packed, 175, 0x38},
    {unit_geometry_packed, 180, 0xc8},
    {unit_geometry_packed, 181, 0x10},
    {unit_geometry_packed, 183, 0x38},
    {unit_geometry_packed, 184, 0xec},
    {unit_geometry_packed, 185, 0x10},
    {unit_geometry_packed, 187, 0x38},
    {unit_geometry_packed, 196, 0x6c},
    {unit_geometry_packed, 197, 0x65},
    {unit_geometry_packed, 198, 0x67},
    {unit_geometry_packed, 200, 0x01},
    {unit_geometry_packed, 203, 0x80},
    {unit_geometry_packed, 208, 0xa2},
    {unit_geometry_packed, 209, 0x09},
    {unit_geometry_packed, 216, 0xff},
    {unit_geometry_packed, 217, 0xff},
    {unit_geometry_packed, 218, 0xff},
    {unit_geometry_packed, 219, 0xff},
    {unit_geometry_packed, 223, 0x80},
    {unit_geometry_packed, 224, 0x04},
    {unit_geometry_packed, 225, 0xfc},
    {unit_geometry_packed, 226, 0xff},
    {unit_geometry_packed, 227, 0xff},
    {unit_geometry_packed, 228, 0xff},
    {unit_geometry_packed, 229, 0xff},
    {unit_geometry_packed, 230, 0xff},
    {unit_geometry_packed, 231, 0xff},
    {unit_geometry_packed, 236, 0xff},
    {unit_geometry_packed, 240, 0x03},
    {unit_geometry_packed, 248, 0x0c},
    {unit_geometry_packed, 249, 0x11},
    {unit_geometry_packed, 251, 0x38},
    {unit_geometry_packed, 252, 0x14},
    {unit_geometry_packed, 253, 0x11},
    {unit_geometry_packed, 255, 0x38},
    {unit_geometry_packed, 256, 0x8b},
    {unit_geometry_packed, 257, 0x65},
    {unit_geometry_packed, 258, 0x24},
    {unit_geometry_packed, 259, 0xce},
    {unit_geometry_packed, 260, 0x08},
    {unit_geometry_packed, 261, 0xeb},
    {unit_geometry_packed, 262, 0xa2},
    {unit_geometry_packed, 263, 0xf7},
    {unit_geometry_packed, 264, 0x07},
    {unit_geometry_packed, 270, 0x01},
    {unit_geometry_packed, 272, 0x02},
    {unit_geometry_packed, 276, 0x63},
    {unit_geometry_packed, 277, 0x61},
    {unit_geometry_packed, 278, 0x73},
    {unit_geometry_packed, 279, 0x65},
    {unit_geometry_source, 29, 0x13},
    {unit_geometry_source, 31, 0x38},
    {unit_geometry_source, 37, 0x12},
    {unit_geometry_source, 39, 0x38},
    {unit_geometry_source, 41, 0x13},
    {unit_geometry_source, 43, 0x38},
    {unit_geometry_source, 49, 0x12},
    {unit_geometry_source, 51, 0x38},
    {unit_geometry_source, 133, 0x13},
    {unit_geometry_source, 135, 0x38},
    {unit_geometry_source, 141, 0x12},
    {unit_geometry_source, 143, 0x38},
    {unit_geometry_source, 145, 0x13},
    {unit_geometry_source, 147, 0x38},
    {unit_geometry_source, 277, 0x13},
    {unit_geometry_source, 279, 0x38},
    {unit_geometry_source, 281, 0x13},
    {unit_geometry_source, 283, 0x38},
    {unit_geometry_source, 341, 0x13},
    {unit_geometry_source, 343, 0x38},
    {unit_geometry_source, 345, 0x13},
    {unit_geometry_source, 347, 0x38},
    {unit_geometry_node, 29, 0x10},
    {unit_geometry_node, 31, 0x38},
    {unit_geometry_key_copy, 1, 0x75},
    {unit_geometry_key_copy, 2, 0x6e},
    {unit_geometry_key_copy, 3, 0x69},
    {unit_geometry_key_copy, 4, 0x74},
    {unit_geometry_packed, 0, 0x01},
    {unit_geometry_packed, 4, 0x03},
    {unit_geometry_packed, 8, 0x01},
    {unit_geometry_packed, 12, 0xff},
    {unit_geometry_packed, 13, 0xff},
    {unit_geometry_packed, 14, 0xff},
    {unit_geometry_packed, 15, 0xff},
    {unit_geometry_packed, 16, 0xf6},
    {unit_geometry_packed, 17, 0x58},
    {unit_geometry_packed, 18, 0x04},
    {unit_geometry_packed, 19, 0x8b},
    {unit_geometry_packed, 20, 0xff},
    {unit_geometry_packed, 21, 0xff},
    {unit_geometry_packed, 22, 0xff},
    {unit_geometry_packed, 23, 0xff},
    {unit_geometry_packed, 24, 0x01},
    {unit_geometry_packed, 27, 0x80},
    {unit_geometry_packed, 28, 0x34},
    {unit_geometry_packed, 29, 0x10},
    {unit_geometry_packed, 31, 0x38},
    {unit_geometry_packed, 36, 0x3c},
    {unit_geometry_packed, 37, 0x10},
    {unit_geometry_packed, 39, 0x38},
    {unit_geometry_packed, 40, 0x60},
    {unit_geometry_packed, 41, 0x10},
    {unit_geometry_packed, 43, 0x38},
    {unit_geometry_packed, 44, 0x8c},
    {unit_geometry_packed, 45, 0x10},
    {unit_geometry_packed, 47, 0x38},
    {unit_geometry_packed, 52, 0x62},
    {unit_geometry_packed, 53, 0x61},
    {unit_geometry_packed, 54, 0x73},
    {unit_geometry_packed, 55, 0x65},
    {unit_geometry_packed, 60, 0x01},
    {unit_geometry_packed, 64, 0xff},
    {unit_geometry_packed, 65, 0xff},
    {unit_geometry_packed, 66, 0xff},
    {unit_geometry_packed, 67, 0xff},
    {unit_geometry_packed, 68, 0x01},
    {unit_geometry_packed, 71, 0x80},
    {unit_geometry_packed, 72, 0x01},
    {unit_geometry_packed, 75, 0x80},
    {unit_geometry_packed, 80, 0x8e},
    {unit_geometry_packed, 81, 0xf1},
    {unit_geometry_packed, 82, 0xf0},
    {unit_geometry_packed, 83, 0x37},
    {unit_geometry_packed, 84, 0x7b},
    {unit_geometry_packed, 85, 0x70},
    {unit_geometry_packed, 86, 0x41},
    {unit_geometry_packed, 87, 0xa6},
    {unit_geometry_packed, 88, 0xcf},
    {unit_geometry_packed, 89, 0x03},
    {unit_geometry_packed, 92, 0xc7},
    {unit_geometry_packed, 93, 0x03},
    {unit_geometry_packed, 96, 0x13},
    {unit_geometry_packed, 100, 0x03},
    {unit_geometry_packed, 108, 0x80},
    {unit_geometry_packed, 109, 0x10},
    {unit_geometry_packed, 111, 0x38},
    {unit_geometry_packed, 114, 0x29},
    {unit_geometry_packed, 115, 0x0e},
    {unit_geometry_packed, 116, 0x3b},
    {unit_geometry_packed, 119, 0x80},
    {unit_geometry_packed, 121, 0x14},
    {unit_geometry_packed, 123, 0x38},
    {unit_geometry_packed, 124, 0x02},
    {unit_geometry_packed, 130, 0x01},
    {unit_geometry_packed, 132, 0x02},
    {unit_geometry_packed, 136, 0x66},
    {unit_geometry_packed, 137, 0x6f},
    {unit_geometry_packed, 138, 0x4f},
    {unit_geometry_packed, 140, 0x01},
    {unit_geometry_packed, 144, 0x03},
    {unit_geometry_packed, 148, 0x01},
    {unit_geometry_packed, 152, 0xff},
    {unit_geometry_packed, 153, 0xff},
    {unit_geometry_packed, 154, 0xff},
    {unit_geometry_packed, 155, 0xff},
    {unit_geometry_packed, 160, 0x74},
    {unit_geometry_packed, 161, 0xd4},
    {unit_geometry_packed, 162, 0x5f},
    {unit_geometry_packed, 163, 0x05},
    {unit_geometry_packed, 167, 0x80},
    {unit_geometry_packed, 168, 0xc0},
    {unit_geometry_packed, 169, 0x10},
    {unit_geometry_packed, 171, 0x38},
    {unit_geometry_packed, 176, 0xc8},
    {unit_geometry_packed, 177, 0x10},
    {unit_geometry_packed, 179, 0x38},
    {unit_geometry_packed, 180, 0xec},
    {unit_geometry_packed, 181, 0x10},
    {unit_geometry_packed, 183, 0x38},
    {unit_geometry_packed, 192, 0x77},
    {unit_geometry_packed, 193, 0x69},
    {unit_geometry_packed, 194, 0x6e},
    {unit_geometry_packed, 195, 0x67},
    {unit_geometry_packed, 200, 0x01},
    {unit_geometry_packed, 207, 0x80},
    {unit_geometry_packed, 212, 0x01},
    {unit_geometry_packed, 216, 0x54},
    {unit_geometry_packed, 217, 0xc7},
    {unit_geometry_packed, 218, 0x8e},
    {unit_geometry_packed, 219, 0x33},
    {unit_geometry_packed, 224, 0x6e},
    {unit_geometry_packed, 225, 0x09},
    {unit_geometry_packed, 232, 0x01},
    {unit_geometry_packed, 235, 0x80},
    {unit_geometry_packed, 236, 0x13},
    {unit_geometry_packed, 240, 0x03},
    {unit_geometry_packed, 248, 0x0c},
    {unit_geometry_packed, 249, 0x11},
    {unit_geometry_packed, 251, 0x38},
    {unit_geometry_packed, 254, 0x29},
    {unit_geometry_packed, 255, 0x0e},
    {unit_geometry_packed, 256, 0x3b},
    {unit_geometry_packed, 261, 0x14},
    {unit_geometry_packed, 263, 0x38},
    {unit_geometry_packed, 264, 0x02},
    {unit_geometry_packed, 270, 0x01},
    {unit_geometry_packed, 272, 0x02},
    {unit_geometry_packed, 276, 0x66},
    {unit_geometry_packed, 277, 0x6f},
    {unit_geometry_packed, 278, 0x4f},
    {unit_geometry_source, 29, 0x13},
    {unit_geometry_source, 31, 0x38},
    {unit_geometry_source, 37, 0x12},
    {unit_geometry_source, 39, 0x38},
    {unit_geometry_source, 41, 0x13},
    {unit_geometry_source, 43, 0x38},
    {unit_geometry_source, 45, 0x12},
    {unit_geometry_source, 47, 0x38},
    {unit_geometry_source, 81, 0x13},
    {unit_geometry_source, 83, 0x38},
    {unit_geometry_source, 89, 0x12},
    {unit_geometry_source, 91, 0x38},
    {unit_geometry_source, 93, 0x13},
    {unit_geometry_source, 95, 0x38},
    {unit_geometry_source, 277, 0x13},
    {unit_geometry_source, 279, 0x38},
    {unit_geometry_source, 281, 0x13},
    {unit_geometry_source, 283, 0x38},
    {unit_geometry_source, 309, 0x13},
    {unit_geometry_source, 311, 0x38},
    {unit_geometry_source, 313, 0x13},
    {unit_geometry_source, 315, 0x38},
    {unit_geometry_plays, 0, 0xfc},
    {unit_geometry_plays, 1, 0x10},
    {unit_geometry_plays, 3, 0x38},
    {unit_geometry_plays, 4, 0x70},
    {unit_geometry_plays, 5, 0x10},
    {unit_geometry_plays, 7, 0x38},
    {unit_geometry_node, 29, 0x10},
    {unit_geometry_node, 31, 0x38},
    {unit_geometry_key_copy, 1, 0x75},
    {unit_geometry_key_copy, 2, 0x6e},
    {unit_geometry_key_copy, 3, 0x69},
    {unit_geometry_key_copy, 4, 0x74},
    {unit_geometry_game, 95648, 0x02},
    {unit_geometry_game, 95653, 0x15},
    {unit_geometry_game, 95655, 0x38},
    {unit_geometry_packed, 0, 0x01},
    {unit_geometry_packed, 4, 0x03},
    {unit_geometry_packed, 8, 0x01},
    {unit_geometry_packed, 12, 0xff},
    {unit_geometry_packed, 13, 0xff},
    {unit_geometry_packed, 14, 0xff},
    {unit_geometry_packed, 15, 0xff},
    {unit_geometry_packed, 16, 0x01},
    {unit_geometry_packed, 20, 0xff},
    {unit_geometry_packed, 21, 0xff},
    {unit_geometry_packed, 22, 0xff},
    {unit_geometry_packed, 23, 0x7f},
    {unit_geometry_packed, 24, 0xa6},
    {unit_geometry_packed, 25, 0x81},
    {unit_geometry_packed, 27, 0xc7},
    {unit_geometry_packed, 28, 0x34},
    {unit_geometry_packed, 29, 0x10},
    {unit_geometry_packed, 31, 0x38},
    {unit_geometry_packed, 36, 0x3c},
    {unit_geometry_packed, 37, 0x10},
    {unit_geometry_packed, 39, 0x38},
    {unit_geometry_packed, 40, 0x60},
    {unit_geometry_packed, 41, 0x10},
    {unit_geometry_packed, 43, 0x38},
    {unit_geometry_packed, 44, 0x94},
    {unit_geometry_packed, 45, 0x10},
    {unit_geometry_packed, 47, 0x38},
    {unit_geometry_packed, 48, 0x28},
    {unit_geometry_packed, 49, 0x11},
    {unit_geometry_packed, 51, 0x38},
    {unit_geometry_packed, 52, 0x62},
    {unit_geometry_packed, 53, 0x61},
    {unit_geometry_packed, 54, 0x73},
    {unit_geometry_packed, 55, 0x65},
    {unit_geometry_packed, 64, 0xff},
    {unit_geometry_packed, 65, 0xff},
    {unit_geometry_packed, 66, 0xff},
    {unit_geometry_packed, 67, 0x7f},
    {unit_geometry_packed, 68, 0x01},
    {unit_geometry_packed, 72, 0xf5},
    {unit_geometry_packed, 73, 0x10},
    {unit_geometry_packed, 79, 0x80},
    {unit_geometry_packed, 80, 0x61},
    {unit_geometry_packed, 81, 0x12},
    {unit_geometry_packed, 84, 0x01},
    {unit_geometry_packed, 88, 0x41},
    {unit_geometry_packed, 89, 0x97},
    {unit_geometry_packed, 90, 0x92},
    {unit_geometry_packed, 91, 0xcc},
    {unit_geometry_packed, 92, 0x01},
    {unit_geometry_packed, 95, 0x80},
    {unit_geometry_packed, 96, 0x13},
    {unit_geometry_packed, 100, 0x03},
    {unit_geometry_packed, 108, 0x80},
    {unit_geometry_packed, 109, 0x10},
    {unit_geometry_packed, 111, 0x38},
    {unit_geometry_packed, 114, 0x66},
    {unit_geometry_packed, 115, 0xbb},
    {unit_geometry_packed, 116, 0x90},
    {unit_geometry_packed, 117, 0xff},
    {unit_geometry_packed, 118, 0xff},
    {unit_geometry_packed, 119, 0x7f},
    {unit_geometry_packed, 121, 0x14},
    {unit_geometry_packed, 123, 0x38},
    {unit_geometry_packed, 124, 0x06},
    {unit_geometry_packed, 130, 0x01},
    {unit_geometry_packed, 132, 0x02},
    {unit_geometry_packed, 136, 0x55},
    {unit_geometry_packed, 137, 0x6e},
    {unit_geometry_packed, 138, 0x69},
    {unit_geometry_packed, 139, 0x74},
    {unit_geometry_packed, 140, 0x4c},
    {unit_geometry_packed, 141, 0x4f},
    {unit_geometry_packed, 142, 0x47},
    {unit_geometry_packed, 143, 0x4f},
    {unit_geometry_packed, 144, 0x31},
    {unit_geometry_packed, 148, 0x01},
    {unit_geometry_packed, 152, 0x03},
    {unit_geometry_packed, 156, 0x01},
    {unit_geometry_packed, 160, 0xff},
    {unit_geometry_packed, 161, 0xff},
    {unit_geometry_packed, 162, 0xff},
    {unit_geometry_packed, 163, 0xff},
    {unit_geometry_packed, 164, 0x01},
    {unit_geometry_packed, 168, 0xff},
    {unit_geometry_packed, 169, 0xff},
    {unit_geometry_packed, 170, 0xff},
    {unit_geometry_packed, 171, 0x7f},
    {unit_geometry_packed, 172, 0x01},
    {unit_geometry_packed, 176, 0xc8},
    {unit_geometry_packed, 177, 0x10},
    {unit_geometry_packed, 179, 0x38},
    {unit_geometry_packed, 184, 0xd0},
    {unit_geometry_packed, 185, 0x10},
    {unit_geometry_packed, 187, 0x38},
    {unit_geometry_packed, 188, 0xf4},
    {unit_geometry_packed, 189, 0x10},
    {unit_geometry_packed, 191, 0x38},
    {unit_geometry_packed, 200, 0x77},
    {unit_geometry_packed, 201, 0x69},
    {unit_geometry_packed, 202, 0x6e},
    {unit_geometry_packed, 203, 0x67},
    {unit_geometry_packed, 211, 0x80},
    {unit_geometry_packed, 212, 0xe6},
    {unit_geometry_packed, 213, 0x12},
    {unit_geometry_packed, 216, 0x01},
    {unit_geometry_packed, 219, 0x80},
    {unit_geometry_packed, 220, 0x01},
    {unit_geometry_packed, 223, 0x80},
    {unit_geometry_packed, 227, 0x80},
    {unit_geometry_packed, 228, 0xa7},
    {unit_geometry_packed, 229, 0x9a},
    {unit_geometry_packed, 230, 0xff},
    {unit_geometry_packed, 231, 0x7a},
    {unit_geometry_packed, 232, 0x01},
    {unit_geometry_packed, 236, 0x6a},
    {unit_geometry_packed, 237, 0xf7},
    {unit_geometry_packed, 238, 0xff},
    {unit_geometry_packed, 239, 0xff},
    {unit_geometry_packed, 244, 0x13},
    {unit_geometry_packed, 248, 0x03},
    {unit_geometry_packed, 256, 0x14},
    {unit_geometry_packed, 257, 0x11},
    {unit_geometry_packed, 259, 0x38},
    {unit_geometry_packed, 262, 0x66},
    {unit_geometry_packed, 263, 0xbb},
    {unit_geometry_packed, 264, 0x90},
    {unit_geometry_packed, 265, 0x79},
    {unit_geometry_packed, 266, 0xf9},
    {unit_geometry_packed, 267, 0x5f},
    {unit_geometry_packed, 269, 0x14},
    {unit_geometry_packed, 271, 0x38},
    {unit_geometry_packed, 272, 0x06},
    {unit_geometry_packed, 278, 0x01},
    {unit_geometry_packed, 280, 0x02},
    {unit_geometry_packed, 284, 0x55},
    {unit_geometry_packed, 285, 0x6e},
    {unit_geometry_packed, 286, 0x69},
    {unit_geometry_packed, 287, 0x74},
    {unit_geometry_packed, 288, 0x4c},
    {unit_geometry_packed, 289, 0x4f},
    {unit_geometry_packed, 290, 0x47},
    {unit_geometry_packed, 291, 0x4f},
    {unit_geometry_packed, 292, 0x31},
    {unit_geometry_packed, 296, 0x01},
    {unit_geometry_packed, 300, 0x03},
    {unit_geometry_packed, 304, 0x01},
    {unit_geometry_packed, 308, 0xff},
    {unit_geometry_packed, 309, 0xff},
    {unit_geometry_packed, 310, 0xff},
    {unit_geometry_packed, 311, 0xff},
    {unit_geometry_packed, 312, 0x87},
    {unit_geometry_packed, 313, 0x8c},
    {unit_geometry_packed, 314, 0xbf},
    {unit_geometry_packed, 315, 0x64},
    {unit_geometry_packed, 316, 0xd0},
    {unit_geometry_packed, 317, 0xf3},
    {unit_geometry_packed, 318, 0xff},
    {unit_geometry_packed, 319, 0xff},
    {unit_geometry_packed, 320, 0x6c},
    {unit_geometry_packed, 321, 0xfc},
    {unit_geometry_packed, 322, 0xff},
    {unit_geometry_packed, 323, 0xff},
    {unit_geometry_packed, 324, 0x5c},
    {unit_geometry_packed, 325, 0x11},
    {unit_geometry_packed, 327, 0x38},
    {unit_geometry_packed, 332, 0x60},
    {unit_geometry_packed, 333, 0x11},
    {unit_geometry_packed, 335, 0x38},
    {unit_geometry_packed, 336, 0x84},
    {unit_geometry_packed, 337, 0x11},
    {unit_geometry_packed, 339, 0x38},
    {unit_geometry_packed, 348, 0x6c},
    {unit_geometry_packed, 349, 0x65},
    {unit_geometry_packed, 350, 0x67},
    {unit_geometry_packed, 352, 0xcc},
    {unit_geometry_packed, 353, 0x12},
    {unit_geometry_packed, 356, 0xff},
    {unit_geometry_packed, 357, 0xff},
    {unit_geometry_packed, 358, 0xff},
    {unit_geometry_packed, 359, 0x7f},
    {unit_geometry_packed, 360, 0x8f},
    {unit_geometry_packed, 361, 0xf9},
    {unit_geometry_packed, 362, 0xff},
    {unit_geometry_packed, 363, 0xff},
    {unit_geometry_packed, 372, 0x01},
    {unit_geometry_packed, 384, 0x01},
    {unit_geometry_packed, 388, 0x13},
    {unit_geometry_packed, 392, 0x03},
    {unit_geometry_packed, 400, 0xa4},
    {unit_geometry_packed, 401, 0x11},
    {unit_geometry_packed, 403, 0x38},
    {unit_geometry_packed, 406, 0x66},
    {unit_geometry_packed, 407, 0xbb},
    {unit_geometry_packed, 408, 0x90},
    {unit_geometry_packed, 409, 0x1f},
    {unit_geometry_packed, 410, 0xa4},
    {unit_geometry_packed, 411, 0xf7},
    {unit_geometry_packed, 413, 0x14},
    {unit_geometry_packed, 415, 0x38},
    {unit_geometry_packed, 416, 0x06},
    {unit_geometry_packed, 422, 0x01},
    {unit_geometry_packed, 424, 0x02},
    {unit_geometry_packed, 428, 0x55},
    {unit_geometry_packed, 429, 0x6e},
    {unit_geometry_packed, 430, 0x69},
    {unit_geometry_packed, 431, 0x74},
    {unit_geometry_packed, 432, 0x4c},
    {unit_geometry_packed, 433, 0x4f},
    {unit_geometry_packed, 434, 0x47},
    {unit_geometry_packed, 435, 0x4f},
    {unit_geometry_packed, 436, 0x31},
    {unit_geometry_source, 29, 0x13},
    {unit_geometry_source, 31, 0x38},
    {unit_geometry_source, 37, 0x12},
    {unit_geometry_source, 39, 0x38},
    {unit_geometry_source, 41, 0x13},
    {unit_geometry_source, 43, 0x38},
    {unit_geometry_source, 45, 0x12},
    {unit_geometry_source, 47, 0x38},
    {unit_geometry_source, 49, 0x12},
    {unit_geometry_source, 51, 0x38},
    {unit_geometry_source, 81, 0x13},
    {unit_geometry_source, 83, 0x38},
    {unit_geometry_source, 89, 0x12},
    {unit_geometry_source, 91, 0x38},
    {unit_geometry_source, 93, 0x13},
    {unit_geometry_source, 95, 0x38},
    {unit_geometry_source, 133, 0x13},
    {unit_geometry_source, 135, 0x38},
    {unit_geometry_source, 141, 0x12},
    {unit_geometry_source, 143, 0x38},
    {unit_geometry_source, 145, 0x13},
    {unit_geometry_source, 147, 0x38},
    {unit_geometry_source, 277, 0x13},
    {unit_geometry_source, 279, 0x38},
    {unit_geometry_source, 281, 0x13},
    {unit_geometry_source, 283, 0x38},
    {unit_geometry_source, 309, 0x13},
    {unit_geometry_source, 311, 0x38},
    {unit_geometry_source, 313, 0x13},
    {unit_geometry_source, 315, 0x38},
    {unit_geometry_source, 341, 0x13},
    {unit_geometry_source, 343, 0x38},
    {unit_geometry_source, 345, 0x13},
    {unit_geometry_source, 347, 0x38},
    {unit_geometry_node, 29, 0x10},
    {unit_geometry_node, 31, 0x38},
    {unit_geometry_key_copy, 1, 0x75},
    {unit_geometry_key_copy, 2, 0x6e},
    {unit_geometry_key_copy, 3, 0x69},
    {unit_geometry_key_copy, 4, 0x74},
    {unit_geometry_packed, 0, 0x01},
    {unit_geometry_packed, 4, 0x03},
    {unit_geometry_packed, 8, 0x01},
    {unit_geometry_packed, 12, 0xff},
    {unit_geometry_packed, 13, 0xff},
    {unit_geometry_packed, 14, 0xff},
    {unit_geometry_packed, 15, 0xff},
    {unit_geometry_packed, 16, 0x01},
    {unit_geometry_packed, 20, 0xff},
    {unit_geometry_packed, 21, 0xff},
    {unit_geometry_packed, 22, 0xff},
    {unit_geometry_packed, 23, 0xff},
    {unit_geometry_packed, 24, 0x5e},
    {unit_geometry_packed, 25, 0x01},
    {unit_geometry_packed, 28, 0x34},
    {unit_geometry_packed, 29, 0x10},
    {unit_geometry_packed, 31, 0x38},
    {unit_geometry_packed, 36, 0x3c},
    {unit_geometry_packed, 37, 0x10},
    {unit_geometry_packed, 39, 0x38},
    {unit_geometry_packed, 40, 0x60},
    {unit_geometry_packed, 41, 0x10},
    {unit_geometry_packed, 43, 0x38},
    {unit_geometry_packed, 44, 0x90},
    {unit_geometry_packed, 45, 0x10},
    {unit_geometry_packed, 47, 0x38},
    {unit_geometry_packed, 48, 0x20},
    {unit_geometry_packed, 49, 0x11},
    {unit_geometry_packed, 51, 0x38},
    {unit_geometry_packed, 52, 0x62},
    {unit_geometry_packed, 53, 0x61},
    {unit_geometry_packed, 54, 0x73},
    {unit_geometry_packed, 55, 0x65},
    {unit_geometry_packed, 63, 0x80},
    {unit_geometry_packed, 64, 0x74},
    {unit_geometry_packed, 65, 0xf5},
    {unit_geometry_packed, 66, 0xff},
    {unit_geometry_packed, 67, 0xff},
    {unit_geometry_packed, 68, 0x1d},
    {unit_geometry_packed, 69, 0xf2},
    {unit_geometry_packed, 70, 0xff},
    {unit_geometry_packed, 71, 0xff},
    {unit_geometry_packed, 72, 0x01},
    {unit_geometry_packed, 76, 0xb7},
    {unit_geometry_packed, 77, 0x09},
    {unit_geometry_packed, 80, 0x01},
    {unit_geometry_packed, 87, 0x80},
    {unit_geometry_packed, 91, 0x80},
    {unit_geometry_packed, 95, 0x80},
    {unit_geometry_packed, 96, 0x13},
    {unit_geometry_packed, 100, 0x03},
    {unit_geometry_packed, 108, 0x80},
    {unit_geometry_packed, 109, 0x10},
    {unit_geometry_packed, 111, 0x38},
    {unit_geometry_packed, 114, 0x48},
    {unit_geometry_packed, 115, 0x88},
    {unit_geometry_packed, 116, 0x41},
    {unit_geometry_packed, 117, 0xff},
    {unit_geometry_packed, 118, 0xff},
    {unit_geometry_packed, 119, 0x7f},
    {unit_geometry_packed, 121, 0x14},
    {unit_geometry_packed, 123, 0x38},
    {unit_geometry_packed, 124, 0x02},
    {unit_geometry_packed, 130, 0x01},
    {unit_geometry_packed, 132, 0x02},
    {unit_geometry_packed, 136, 0x6f},
    {unit_geometry_packed, 137, 0x74},
    {unit_geometry_packed, 138, 0x68},
    {unit_geometry_packed, 139, 0x65},
    {unit_geometry_packed, 140, 0x72},
    {unit_geometry_packed, 144, 0x01},
    {unit_geometry_packed, 148, 0x03},
    {unit_geometry_packed, 152, 0x01},
    {unit_geometry_packed, 156, 0xff},
    {unit_geometry_packed, 157, 0xff},
    {unit_geometry_packed, 158, 0xff},
    {unit_geometry_packed, 159, 0xff},
    {unit_geometry_packed, 160, 0x01},
    {unit_geometry_packed, 164, 0xff},
    {unit_geometry_packed, 165, 0xff},
    {unit_geometry_packed, 166, 0xff},
    {unit_geometry_packed, 167, 0x7f},
    {unit_geometry_packed, 168, 0x49},
    {unit_geometry_packed, 169, 0x0a},
    {unit_geometry_packed, 172, 0xc4},
    {unit_geometry_packed, 173, 0x10},
    {unit_geometry_packed, 175, 0x38},
    {unit_geometry_packed, 180, 0xcc},
    {unit_geometry_packed, 181, 0x10},
    {unit_geometry_packed, 183, 0x38},
    {unit_geometry_packed, 184, 0xf0},
    {unit_geometry_packed, 185, 0x10},
    {unit_geometry_packed, 187, 0x38},
    {unit_geometry_packed, 196, 0x77},
    {unit_geometry_packed, 197, 0x69},
    {unit_geometry_packed, 198, 0x6e},
    {unit_geometry_packed, 199, 0x67},
    {unit_geometry_packed, 204, 0x7b},
    {unit_geometry_packed, 205, 0xf4},
    {unit_geometry_packed, 206, 0xff},
    {unit_geometry_packed, 207, 0xff},
    {unit_geometry_packed, 208, 0xff},
    {unit_geometry_packed, 209, 0xff},
    {unit_geometry_packed, 210, 0xff},
    {unit_geometry_packed, 211, 0x7f},
    {unit_geometry_packed, 212, 0x01},
    {unit_geometry_packed, 216, 0xdb},
    {unit_geometry_packed, 217, 0x38},
    {unit_geometry_packed, 218, 0x10},
    {unit_geometry_packed, 219, 0x12},
    {unit_geometry_packed, 220, 0x5d},
    {unit_geometry_packed, 221, 0x12},
    {unit_geometry_packed, 224, 0x01},
    {unit_geometry_packed, 227, 0x80},
    {unit_geometry_packed, 231, 0x80},
    {unit_geometry_packed, 232, 0xff},
    {unit_geometry_packed, 233, 0xff},
    {unit_geometry_packed, 234, 0xff},
    {unit_geometry_packed, 235, 0x7f},
    {unit_geometry_packed, 239, 0x80},
    {unit_geometry_packed, 240, 0x13},
    {unit_geometry_packed, 244, 0x03},
    {unit_geometry_packed, 252, 0x10},
    {unit_geometry_packed, 253, 0x11},
    {unit_geometry_packed, 255, 0x38},
    {unit_geometry_packed, 258, 0x48},
    {unit_geometry_packed, 259, 0x88},
    {unit_geometry_packed, 260, 0x41},
    {unit_geometry_packed, 261, 0xff},
    {unit_geometry_packed, 262, 0xff},
    {unit_geometry_packed, 263, 0xff},
    {unit_geometry_packed, 265, 0x14},
    {unit_geometry_packed, 267, 0x38},
    {unit_geometry_packed, 268, 0x02},
    {unit_geometry_packed, 274, 0x01},
    {unit_geometry_packed, 276, 0x02},
    {unit_geometry_packed, 280, 0x6f},
    {unit_geometry_packed, 281, 0x74},
    {unit_geometry_packed, 282, 0x68},
    {unit_geometry_packed, 283, 0x65},
    {unit_geometry_packed, 284, 0x72},
    {unit_geometry_packed, 288, 0x01},
    {unit_geometry_packed, 292, 0x03},
    {unit_geometry_packed, 296, 0x01},
    {unit_geometry_packed, 300, 0xff},
    {unit_geometry_packed, 301, 0xff},
    {unit_geometry_packed, 302, 0xff},
    {unit_geometry_packed, 303, 0xff},
    {unit_geometry_packed, 304, 0xbd},
    {unit_geometry_packed, 305, 0x0a},
    {unit_geometry_packed, 308, 0xff},
    {unit_geometry_packed, 309, 0xff},
    {unit_geometry_packed, 310, 0xff},
    {unit_geometry_packed, 311, 0x7f},
    {unit_geometry_packed, 312, 0x01},
    {unit_geometry_packed, 316, 0x54},
    {unit_geometry_packed, 317, 0x11},
    {unit_geometry_packed, 319, 0x38},
    {unit_geometry_packed, 324, 0x58},
    {unit_geometry_packed, 325, 0x11},
    {unit_geometry_packed, 327, 0x38},
    {unit_geometry_packed, 328, 0x7c},
    {unit_geometry_packed, 329, 0x11},
    {unit_geometry_packed, 331, 0x38},
    {unit_geometry_packed, 340, 0x6c},
    {unit_geometry_packed, 341, 0x65},
    {unit_geometry_packed, 342, 0x67},
    {unit_geometry_packed, 348, 0x63},
    {unit_geometry_packed, 349, 0xfb},
    {unit_geometry_packed, 350, 0xff},
    {unit_geometry_packed, 351, 0xff},
    {unit_geometry_packed, 352, 0x01},
    {unit_geometry_packed, 356, 0x01},
    {unit_geometry_packed, 359, 0x80},
    {unit_geometry_packed, 360, 0xff},
    {unit_geometry_packed, 361, 0xff},
    {unit_geometry_packed, 362, 0xff},
    {unit_geometry_packed, 363, 0xff},
    {unit_geometry_packed, 364, 0xea},
    {unit_geometry_packed, 365, 0x5d},
    {unit_geometry_packed, 366, 0xde},
    {unit_geometry_packed, 367, 0xd6},
    {unit_geometry_packed, 368, 0x27},
    {unit_geometry_packed, 369, 0x4c},
    {unit_geometry_packed, 370, 0xd2},
    {unit_geometry_packed, 371, 0x28},
    {unit_geometry_packed, 372, 0xff},
    {unit_geometry_packed, 373, 0xff},
    {unit_geometry_packed, 374, 0xff},
    {unit_geometry_packed, 375, 0xff},
    {unit_geometry_packed, 376, 0x01},
    {unit_geometry_packed, 379, 0x80},
    {unit_geometry_packed, 380, 0x13},
    {unit_geometry_packed, 384, 0x03},
    {unit_geometry_packed, 392, 0x9c},
    {unit_geometry_packed, 393, 0x11},
    {unit_geometry_packed, 395, 0x38},
    {unit_geometry_packed, 398, 0x48},
    {unit_geometry_packed, 399, 0x88},
    {unit_geometry_packed, 400, 0x41},
    {unit_geometry_packed, 401, 0x05},
    {unit_geometry_packed, 405, 0x14},
    {unit_geometry_packed, 407, 0x38},
    {unit_geometry_packed, 408, 0x02},
    {unit_geometry_packed, 414, 0x01},
    {unit_geometry_packed, 416, 0x02},
    {unit_geometry_packed, 420, 0x6f},
    {unit_geometry_packed, 421, 0x74},
    {unit_geometry_packed, 422, 0x68},
    {unit_geometry_packed, 423, 0x65},
    {unit_geometry_packed, 424, 0x72},
    {unit_geometry_source, 29, 0x13},
    {unit_geometry_source, 31, 0x38},
    {unit_geometry_source, 37, 0x12},
    {unit_geometry_source, 39, 0x38},
    {unit_geometry_source, 41, 0x13},
    {unit_geometry_source, 43, 0x38},
    {unit_geometry_source, 45, 0x12},
    {unit_geometry_source, 47, 0x38},
    {unit_geometry_source, 49, 0x12},
    {unit_geometry_source, 51, 0x38},
    {unit_geometry_source, 81, 0x13},
    {unit_geometry_source, 83, 0x38},
    {unit_geometry_source, 89, 0x12},
    {unit_geometry_source, 91, 0x38},
    {unit_geometry_source, 93, 0x13},
    {unit_geometry_source, 95, 0x38},
    {unit_geometry_source, 133, 0x13},
    {unit_geometry_source, 135, 0x38},
    {unit_geometry_source, 141, 0x12},
    {unit_geometry_source, 143, 0x38},
    {unit_geometry_source, 145, 0x13},
    {unit_geometry_source, 147, 0x38},
    {unit_geometry_source, 277, 0x13},
    {unit_geometry_source, 279, 0x38},
    {unit_geometry_source, 281, 0x13},
    {unit_geometry_source, 283, 0x38},
    {unit_geometry_source, 309, 0x13},
    {unit_geometry_source, 311, 0x38},
    {unit_geometry_source, 313, 0x13},
    {unit_geometry_source, 315, 0x38},
    {unit_geometry_source, 341, 0x13},
    {unit_geometry_source, 343, 0x38},
    {unit_geometry_source, 345, 0x13},
    {unit_geometry_source, 347, 0x38},
    {unit_geometry_plays, 1, 0x11},
    {unit_geometry_plays, 3, 0x38},
    {unit_geometry_plays, 4, 0x8c},
    {unit_geometry_plays, 5, 0x11},
    {unit_geometry_plays, 7, 0x38},
    {unit_geometry_plays, 8, 0x70},
    {unit_geometry_plays, 9, 0x10},
    {unit_geometry_plays, 11, 0x38},
    {unit_geometry_node, 29, 0x10},
    {unit_geometry_node, 31, 0x38},
    {unit_geometry_key_copy, 1, 0x75},
    {unit_geometry_key_copy, 2, 0x6e},
    {unit_geometry_key_copy, 3, 0x69},
    {unit_geometry_key_copy, 4, 0x74},
    {unit_geometry_game, 95648, 0x03},
    {unit_geometry_game, 95653, 0x15},
    {unit_geometry_game, 95655, 0x38},
    {unit_geometry_packed, 0, 0x01},
    {unit_geometry_packed, 4, 0x03},
    {unit_geometry_packed, 8, 0x01},
    {unit_geometry_packed, 12, 0xff},
    {unit_geometry_packed, 13, 0xff},
    {unit_geometry_packed, 14, 0xff},
    {unit_geometry_packed, 15, 0xff},
    {unit_geometry_packed, 16, 0x01},
    {unit_geometry_packed, 20, 0xff},
    {unit_geometry_packed, 21, 0xff},
    {unit_geometry_packed, 22, 0xff},
    {unit_geometry_packed, 23, 0x7f},
    {unit_geometry_packed, 27, 0x80},
    {unit_geometry_packed, 28, 0x34},
    {unit_geometry_packed, 29, 0x10},
    {unit_geometry_packed, 31, 0x38},
    {unit_geometry_packed, 36, 0x3c},
    {unit_geometry_packed, 37, 0x10},
    {unit_geometry_packed, 39, 0x38},
    {unit_geometry_packed, 40, 0x60},
    {unit_geometry_packed, 41, 0x10},
    {unit_geometry_packed, 43, 0x38},
    {unit_geometry_packed, 44, 0x90},
    {unit_geometry_packed, 45, 0x10},
    {unit_geometry_packed, 47, 0x38},
    {unit_geometry_packed, 48, 0x20},
    {unit_geometry_packed, 49, 0x11},
    {unit_geometry_packed, 51, 0x38},
    {unit_geometry_packed, 52, 0x62},
    {unit_geometry_packed, 53, 0x61},
    {unit_geometry_packed, 54, 0x73},
    {unit_geometry_packed, 55, 0x65},
    {unit_geometry_packed, 60, 0xf1},
    {unit_geometry_packed, 61, 0x96},
    {unit_geometry_packed, 62, 0xfd},
    {unit_geometry_packed, 63, 0xd8},
    {unit_geometry_packed, 64, 0xff},
    {unit_geometry_packed, 65, 0xff},
    {unit_geometry_packed, 66, 0xff},
    {unit_geometry_packed, 67, 0x7f},
    {unit_geometry_packed, 68, 0x01},
    {unit_geometry_packed, 75, 0x80},
    {unit_geometry_packed, 76, 0x1a},
    {unit_geometry_packed, 77, 0xf9},
    {unit_geometry_packed, 78, 0xff},
    {unit_geometry_packed, 79, 0xff},
    {unit_geometry_packed, 84, 0x01},
    {unit_geometry_packed, 88, 0x69},
    {unit_geometry_packed, 89, 0xff},
    {unit_geometry_packed, 90, 0xec},
    {unit_geometry_packed, 91, 0x75},
    {unit_geometry_packed, 92, 0x62},
    {unit_geometry_packed, 93, 0xee},
    {unit_geometry_packed, 94, 0xff},
    {unit_geometry_packed, 95, 0xff},
    {unit_geometry_packed, 96, 0x13},
    {unit_geometry_packed, 100, 0x03},
    {unit_geometry_packed, 108, 0x80},
    {unit_geometry_packed, 109, 0x10},
    {unit_geometry_packed, 111, 0x38},
    {unit_geometry_packed, 114, 0x38},
    {unit_geometry_packed, 115, 0xfa},
    {unit_geometry_packed, 116, 0xbb},
    {unit_geometry_packed, 117, 0xff},
    {unit_geometry_packed, 118, 0xff},
    {unit_geometry_packed, 119, 0x7f},
    {unit_geometry_packed, 121, 0x14},
    {unit_geometry_packed, 123, 0x38},
    {unit_geometry_packed, 124, 0x03},
    {unit_geometry_packed, 130, 0x01},
    {unit_geometry_packed, 132, 0x02},
    {unit_geometry_packed, 136, 0x4c},
    {unit_geometry_packed, 137, 0x4f},
    {unit_geometry_packed, 138, 0x47},
    {unit_geometry_packed, 139, 0x4f},
    {unit_geometry_packed, 144, 0x01},
    {unit_geometry_packed, 148, 0x03},
    {unit_geometry_packed, 152, 0x01},
    {unit_geometry_packed, 156, 0xff},
    {unit_geometry_packed, 157, 0xff},
    {unit_geometry_packed, 158, 0xff},
    {unit_geometry_packed, 159, 0xff},
    {unit_geometry_packed, 160, 0x19},
    {unit_geometry_packed, 161, 0x85},
    {unit_geometry_packed, 162, 0x5c},
    {unit_geometry_packed, 163, 0x65},
    {unit_geometry_packed, 164, 0xff},
    {unit_geometry_packed, 165, 0xff},
    {unit_geometry_packed, 166, 0xff},
    {unit_geometry_packed, 167, 0xff},
    {unit_geometry_packed, 168, 0x01},
    {unit_geometry_packed, 171, 0x80},
    {unit_geometry_packed, 172, 0xc4},
    {unit_geometry_packed, 173, 0x10},
    {unit_geometry_packed, 175, 0x38},
    {unit_geometry_packed, 180, 0xcc},
    {unit_geometry_packed, 181, 0x10},
    {unit_geometry_packed, 183, 0x38},
    {unit_geometry_packed, 184, 0xf0},
    {unit_geometry_packed, 185, 0x10},
    {unit_geometry_packed, 187, 0x38},
    {unit_geometry_packed, 196, 0x77},
    {unit_geometry_packed, 197, 0x69},
    {unit_geometry_packed, 198, 0x6e},
    {unit_geometry_packed, 199, 0x67},
    {unit_geometry_packed, 204, 0x01},
    {unit_geometry_packed, 207, 0x80},
    {unit_geometry_packed, 211, 0x80},
    {unit_geometry_packed, 216, 0x01},
    {unit_geometry_packed, 219, 0x80},
    {unit_geometry_packed, 227, 0x80},
    {unit_geometry_packed, 235, 0x80},
    {unit_geometry_packed, 236, 0x5d},
    {unit_geometry_packed, 237, 0x10},
    {unit_geometry_packed, 240, 0x13},
    {unit_geometry_packed, 244, 0x03},
    {unit_geometry_packed, 252, 0x10},
    {unit_geometry_packed, 253, 0x11},
    {unit_geometry_packed, 255, 0x38},
    {unit_geometry_packed, 258, 0x38},
    {unit_geometry_packed, 259, 0xfa},
    {unit_geometry_packed, 260, 0xbb},
    {unit_geometry_packed, 261, 0x0e},
    {unit_geometry_packed, 262, 0x72},
    {unit_geometry_packed, 263, 0x76},
    {unit_geometry_packed, 265, 0x14},
    {unit_geometry_packed, 267, 0x38},
    {unit_geometry_packed, 268, 0x03},
    {unit_geometry_packed, 274, 0x01},
    {unit_geometry_packed, 276, 0x02},
    {unit_geometry_packed, 280, 0x4c},
    {unit_geometry_packed, 281, 0x4f},
    {unit_geometry_packed, 282, 0x47},
    {unit_geometry_packed, 283, 0x4f},
    {unit_geometry_packed, 288, 0x01},
    {unit_geometry_packed, 292, 0x03},
    {unit_geometry_packed, 296, 0x01},
    {unit_geometry_packed, 300, 0xff},
    {unit_geometry_packed, 301, 0xff},
    {unit_geometry_packed, 302, 0xff},
    {unit_geometry_packed, 303, 0xff},
    {unit_geometry_packed, 304, 0x01},
    {unit_geometry_packed, 312, 0x01},
    {unit_geometry_packed, 315, 0x80},
    {unit_geometry_packed, 316, 0x54},
    {unit_geometry_packed, 317, 0x11},
    {unit_geometry_packed, 319, 0x38},
    {unit_geometry_packed, 324, 0x58},
    {unit_geometry_packed, 325, 0x11},
    {unit_geometry_packed, 327, 0x38},
    {unit_geometry_packed, 328, 0x7c},
    {unit_geometry_packed, 329, 0x11},
    {unit_geometry_packed, 331, 0x38},
    {unit_geometry_packed, 340, 0x6c},
    {unit_geometry_packed, 341, 0x65},
    {unit_geometry_packed, 342, 0x67},
    {unit_geometry_packed, 348, 0xff},
    {unit_geometry_packed, 349, 0xff},
    {unit_geometry_packed, 350, 0xff},
    {unit_geometry_packed, 351, 0x7f},
    {unit_geometry_packed, 352, 0x01},
    {unit_geometry_packed, 355, 0x80},
    {unit_geometry_packed, 363, 0x80},
    {unit_geometry_packed, 364, 0x84},
    {unit_geometry_packed, 365, 0x06},
    {unit_geometry_packed, 366, 0x96},
    {unit_geometry_packed, 367, 0x66},
    {unit_geometry_packed, 368, 0xa3},
    {unit_geometry_packed, 369, 0x02},
    {unit_geometry_packed, 372, 0xff},
    {unit_geometry_packed, 373, 0xff},
    {unit_geometry_packed, 374, 0xff},
    {unit_geometry_packed, 375, 0x7f},
    {unit_geometry_packed, 380, 0x13},
    {unit_geometry_packed, 384, 0x03},
    {unit_geometry_packed, 392, 0x9c},
    {unit_geometry_packed, 393, 0x11},
    {unit_geometry_packed, 395, 0x38},
    {unit_geometry_packed, 398, 0x38},
    {unit_geometry_packed, 399, 0xfa},
    {unit_geometry_packed, 400, 0xbb},
    {unit_geometry_packed, 401, 0xff},
    {unit_geometry_packed, 402, 0xff},
    {unit_geometry_packed, 403, 0x7f},
    {unit_geometry_packed, 405, 0x14},
    {unit_geometry_packed, 407, 0x38},
    {unit_geometry_packed, 408, 0x03},
    {unit_geometry_packed, 414, 0x01},
    {unit_geometry_packed, 416, 0x02},
    {unit_geometry_packed, 420, 0x4c},
    {unit_geometry_packed, 421, 0x4f},
    {unit_geometry_packed, 422, 0x47},
    {unit_geometry_packed, 423, 0x4f},
    {unit_geometry_source, 29, 0x13},
    {unit_geometry_source, 31, 0x38},
    {unit_geometry_source, 37, 0x12},
    {unit_geometry_source, 39, 0x38},
    {unit_geometry_source, 41, 0x13},
    {unit_geometry_source, 43, 0x38},
    {unit_geometry_source, 45, 0x12},
    {unit_geometry_source, 47, 0x38},
    {unit_geometry_source, 49, 0x12},
    {unit_geometry_source, 51, 0x38},
    {unit_geometry_source, 81, 0x13},
    {unit_geometry_source, 83, 0x38},
    {unit_geometry_source, 89, 0x12},
    {unit_geometry_source, 91, 0x38},
    {unit_geometry_source, 93, 0x13},
    {unit_geometry_source, 95, 0x38},
    {unit_geometry_source, 133, 0x13},
    {unit_geometry_source, 135, 0x38},
    {unit_geometry_source, 141, 0x12},
    {unit_geometry_source, 143, 0x38},
    {unit_geometry_source, 145, 0x13},
    {unit_geometry_source, 147, 0x38},
    {unit_geometry_source, 277, 0x13},
    {unit_geometry_source, 279, 0x38},
    {unit_geometry_source, 281, 0x13},
    {unit_geometry_source, 283, 0x38},
    {unit_geometry_source, 309, 0x13},
    {unit_geometry_source, 311, 0x38},
    {unit_geometry_source, 313, 0x13},
    {unit_geometry_source, 315, 0x38},
    {unit_geometry_source, 341, 0x13},
    {unit_geometry_source, 343, 0x38},
    {unit_geometry_source, 345, 0x13},
    {unit_geometry_source, 347, 0x38},
    {unit_geometry_plays, 1, 0x11},
    {unit_geometry_plays, 3, 0x38},
    {unit_geometry_plays, 4, 0x8c},
    {unit_geometry_plays, 5, 0x11},
    {unit_geometry_plays, 7, 0x38},
    {unit_geometry_plays, 8, 0x70},
    {unit_geometry_plays, 9, 0x10},
    {unit_geometry_plays, 11, 0x38},
    {unit_geometry_node, 29, 0x10},
    {unit_geometry_node, 31, 0x38},
    {unit_geometry_key_copy, 1, 0x75},
    {unit_geometry_key_copy, 2, 0x6e},
    {unit_geometry_key_copy, 3, 0x69},
    {unit_geometry_key_copy, 4, 0x74},
    {unit_geometry_game, 95648, 0x03},
    {unit_geometry_game, 95653, 0x15},
    {unit_geometry_game, 95655, 0x38},
    {unit_geometry_packed, 0, 0x01},
    {unit_geometry_packed, 4, 0x03},
    {unit_geometry_packed, 8, 0x01},
    {unit_geometry_packed, 12, 0xff},
    {unit_geometry_packed, 13, 0xff},
    {unit_geometry_packed, 14, 0xff},
    {unit_geometry_packed, 15, 0xff},
    {unit_geometry_packed, 16, 0xf8},
    {unit_geometry_packed, 17, 0xfa},
    {unit_geometry_packed, 18, 0xff},
    {unit_geometry_packed, 19, 0xff},
    {unit_geometry_packed, 20, 0x70},
    {unit_geometry_packed, 21, 0xee},
    {unit_geometry_packed, 22, 0xff},
    {unit_geometry_packed, 23, 0xff},
    {unit_geometry_packed, 24, 0x01},
    {unit_geometry_packed, 27, 0x80},
    {unit_geometry_packed, 28, 0x34},
    {unit_geometry_packed, 29, 0x10},
    {unit_geometry_packed, 31, 0x38},
    {unit_geometry_packed, 36, 0x3c},
    {unit_geometry_packed, 37, 0x10},
    {unit_geometry_packed, 39, 0x38},
    {unit_geometry_packed, 40, 0x60},
    {unit_geometry_packed, 41, 0x10},
    {unit_geometry_packed, 43, 0x38},
    {unit_geometry_packed, 44, 0x88},
    {unit_geometry_packed, 45, 0x10},
    {unit_geometry_packed, 47, 0x38},
    {unit_geometry_packed, 48, 0x10},
    {unit_geometry_packed, 49, 0x11},
    {unit_geometry_packed, 51, 0x38},
    {unit_geometry_packed, 52, 0x62},
    {unit_geometry_packed, 53, 0x61},
    {unit_geometry_packed, 54, 0x73},
    {unit_geometry_packed, 55, 0x65},
    {unit_geometry_packed, 60, 0x5b},
    {unit_geometry_packed, 61, 0xc0},
    {unit_geometry_packed, 62, 0xbf},
    {unit_geometry_packed, 63, 0xb7},
    {unit_geometry_packed, 64, 0xb7},
    {unit_geometry_packed, 65, 0x07},
    {unit_geometry_packed, 72, 0xb3},
    {unit_geometry_packed, 73, 0xf5},
    {unit_geometry_packed, 74, 0xff},
    {unit_geometry_packed, 75, 0xff},
    {unit_geometry_packed, 76, 0xff},
    {unit_geometry_packed, 77, 0xff},
    {unit_geometry_packed, 78, 0xff},
    {unit_geometry_packed, 79, 0x7f},
    {unit_geometry_packed, 83, 0x80},
    {unit_geometry_packed, 87, 0x80},
    {unit_geometry_packed, 88, 0xff},
    {unit_geometry_packed, 89, 0xff},
    {unit_geometry_packed, 90, 0xff},
    {unit_geometry_packed, 91, 0x7f},
    {unit_geometry_packed, 92, 0x0b},
    {unit_geometry_packed, 93, 0x0e},
    {unit_geometry_packed, 96, 0x13},
    {unit_geometry_packed, 100, 0x03},
    {unit_geometry_packed, 108, 0x80},
    {unit_geometry_packed, 109, 0x10},
    {unit_geometry_packed, 111, 0x38},
    {unit_geometry_packed, 116, 0xff},
    {unit_geometry_packed, 117, 0xff},
    {unit_geometry_packed, 118, 0xff},
    {unit_geometry_packed, 119, 0xff},
    {unit_geometry_packed, 120, 0xff},
    {unit_geometry_packed, 121, 0xff},
    {unit_geometry_packed, 122, 0xff},
    {unit_geometry_packed, 123, 0x7f},
    {unit_geometry_packed, 124, 0x06},
    {unit_geometry_packed, 130, 0x01},
    {unit_geometry_packed, 132, 0x02},
    {unit_geometry_packed, 136, 0x01},
    {unit_geometry_packed, 140, 0x03},
    {unit_geometry_packed, 144, 0x01},
    {unit_geometry_packed, 148, 0xff},
    {unit_geometry_packed, 149, 0xff},
    {unit_geometry_packed, 150, 0xff},
    {unit_geometry_packed, 151, 0xff},
    {unit_geometry_packed, 152, 0x01},
    {unit_geometry_packed, 155, 0x80},
    {unit_geometry_packed, 156, 0xa2},
    {unit_geometry_packed, 157, 0xf4},
    {unit_geometry_packed, 158, 0xff},
    {unit_geometry_packed, 159, 0xff},
    {unit_geometry_packed, 164, 0xbc},
    {unit_geometry_packed, 165, 0x10},
    {unit_geometry_packed, 167, 0x38},
    {unit_geometry_packed, 172, 0xc4},
    {unit_geometry_packed, 173, 0x10},
    {unit_geometry_packed, 175, 0x38},
    {unit_geometry_packed, 176, 0xe8},
    {unit_geometry_packed, 177, 0x10},
    {unit_geometry_packed, 179, 0x38},
    {unit_geometry_packed, 188, 0x77},
    {unit_geometry_packed, 189, 0x69},
    {unit_geometry_packed, 190, 0x6e},
    {unit_geometry_packed, 191, 0x67},
    {unit_geometry_packed, 203, 0x80},
    {unit_geometry_packed, 204, 0x70},
    {unit_geometry_packed, 205, 0x93},
    {unit_geometry_packed, 206, 0xa1},
    {unit_geometry_packed, 207, 0x44},
    {unit_geometry_packed, 212, 0xd7},
    {unit_geometry_packed, 213, 0x0f},
    {unit_geometry_packed, 216, 0x01},
    {unit_geometry_packed, 223, 0x80},
    {unit_geometry_packed, 224, 0xff},
    {unit_geometry_packed, 225, 0xff},
    {unit_geometry_packed, 226, 0xff},
    {unit_geometry_packed, 227, 0xff},
    {unit_geometry_packed, 231, 0x80},
    {unit_geometry_packed, 232, 0x13},
    {unit_geometry_packed, 236, 0x03},
    {unit_geometry_packed, 244, 0x08},
    {unit_geometry_packed, 245, 0x11},
    {unit_geometry_packed, 247, 0x38},
    {unit_geometry_packed, 255, 0x80},
    {unit_geometry_packed, 260, 0x06},
    {unit_geometry_packed, 266, 0x01},
    {unit_geometry_packed, 268, 0x02},
    {unit_geometry_packed, 272, 0x01},
    {unit_geometry_packed, 276, 0x03},
    {unit_geometry_packed, 280, 0x01},
    {unit_geometry_packed, 284, 0xff},
    {unit_geometry_packed, 285, 0xff},
    {unit_geometry_packed, 286, 0xff},
    {unit_geometry_packed, 287, 0xff},
    {unit_geometry_packed, 288, 0x01},
    {unit_geometry_packed, 291, 0x80},
    {unit_geometry_packed, 295, 0x80},
    {unit_geometry_packed, 296, 0x01},
    {unit_geometry_packed, 299, 0x80},
    {unit_geometry_packed, 300, 0x44},
    {unit_geometry_packed, 301, 0x11},
    {unit_geometry_packed, 303, 0x38},
    {unit_geometry_packed, 308, 0x48},
    {unit_geometry_packed, 309, 0x11},
    {unit_geometry_packed, 311, 0x38},
    {unit_geometry_packed, 312, 0x6c},
    {unit_geometry_packed, 313, 0x11},
    {unit_geometry_packed, 315, 0x38},
    {unit_geometry_packed, 324, 0x6c},
    {unit_geometry_packed, 325, 0x65},
    {unit_geometry_packed, 326, 0x67},
    {unit_geometry_packed, 328, 0x01},
    {unit_geometry_packed, 332, 0xff},
    {unit_geometry_packed, 333, 0xff},
    {unit_geometry_packed, 334, 0xff},
    {unit_geometry_packed, 335, 0xff},
    {unit_geometry_packed, 340, 0x01},
    {unit_geometry_packed, 343, 0x80},
    {unit_geometry_packed, 344, 0xd4},
    {unit_geometry_packed, 345, 0xee},
    {unit_geometry_packed, 346, 0x95},
    {unit_geometry_packed, 347, 0x21},
    {unit_geometry_packed, 348, 0x01},
    {unit_geometry_packed, 352, 0x40},
    {unit_geometry_packed, 353, 0x0c},
    {unit_geometry_packed, 359, 0x80},
    {unit_geometry_packed, 360, 0x01},
    {unit_geometry_packed, 364, 0x13},
    {unit_geometry_packed, 368, 0x03},
    {unit_geometry_packed, 376, 0x8c},
    {unit_geometry_packed, 377, 0x11},
    {unit_geometry_packed, 379, 0x38},
    {unit_geometry_packed, 384, 0x47},
    {unit_geometry_packed, 385, 0xfb},
    {unit_geometry_packed, 386, 0xff},
    {unit_geometry_packed, 387, 0xff},
    {unit_geometry_packed, 392, 0x06},
    {unit_geometry_packed, 398, 0x01},
    {unit_geometry_packed, 400, 0x02},
    {unit_geometry_source, 29, 0x13},
    {unit_geometry_source, 31, 0x38},
    {unit_geometry_source, 37, 0x12},
    {unit_geometry_source, 39, 0x38},
    {unit_geometry_source, 41, 0x13},
    {unit_geometry_source, 43, 0x38},
    {unit_geometry_source, 45, 0x12},
    {unit_geometry_source, 47, 0x38},
    {unit_geometry_source, 49, 0x12},
    {unit_geometry_source, 51, 0x38},
    {unit_geometry_source, 81, 0x13},
    {unit_geometry_source, 83, 0x38},
    {unit_geometry_source, 89, 0x12},
    {unit_geometry_source, 91, 0x38},
    {unit_geometry_source, 93, 0x13},
    {unit_geometry_source, 95, 0x38},
    {unit_geometry_source, 133, 0x13},
    {unit_geometry_source, 135, 0x38},
    {unit_geometry_source, 141, 0x12},
    {unit_geometry_source, 143, 0x38},
    {unit_geometry_source, 145, 0x13},
    {unit_geometry_source, 147, 0x38},
    {unit_geometry_source, 277, 0x13},
    {unit_geometry_source, 279, 0x38},
    {unit_geometry_source, 309, 0x13},
    {unit_geometry_source, 311, 0x38},
    {unit_geometry_source, 341, 0x13},
    {unit_geometry_source, 343, 0x38},
    {unit_geometry_node, 29, 0x10},
    {unit_geometry_node, 31, 0x38},
    {unit_geometry_key_copy, 1, 0x75},
    {unit_geometry_key_copy, 2, 0x6e},
    {unit_geometry_key_copy, 3, 0x69},
    {unit_geometry_key_copy, 4, 0x74},
    {unit_geometry_key_copy, 1, 0x75},
    {unit_geometry_key_copy, 2, 0x6e},
    {unit_geometry_key_copy, 3, 0x69},
    {unit_geometry_key_copy, 4, 0x74},
};
enum UnitGeometryCalled : uint8_t { unit_geometry_calls_make_key, unit_geometry_calls_drop_key, unit_geometry_calls_locate, unit_geometry_calls_compare, unit_geometry_calls_insert, unit_geometry_calls_iterator, unit_geometry_calls_read, unit_geometry_calls_reserve, unit_geometry_calls_release, unit_geometry_calls_grow };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UnitGeometryCall {
    UnitGeometryCalled called{};
    uint8_t argument_count{};
    UnitGeometryRef arguments[3]{};
    UnitGeometryRef result{};
};
inline constexpr UnitGeometryCall unit_geometry_calls[] = {
    {unit_geometry_calls_make_key, 1, {{-1, 33}}, {unit_geometry_key_copy, 0}},
    {unit_geometry_calls_locate, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {unit_geometry_lookup, 0}},
    {unit_geometry_calls_read, 2, {{-2, 0}, {-1, 0}}, {unit_geometry_source, 0}},
    {unit_geometry_calls_reserve, 2, {{-2, 0}, {-1, 140}}, {unit_geometry_packed, 0}},
    {unit_geometry_calls_release, 1, {{unit_geometry_source, 0}}, {-1, 0}},
    {unit_geometry_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {unit_geometry_lookup, 4}},
    {unit_geometry_calls_iterator, 3, {{-2, 0}, {-2, 0}, {-2, 0}}, {unit_geometry_lookup, 4}},
    {unit_geometry_calls_drop_key, 1, {{unit_geometry_key_copy, 0}}, {-1, 0}},
    {unit_geometry_calls_make_key, 1, {{-1, 33}}, {unit_geometry_key_copy, 0}},
    {unit_geometry_calls_locate, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {unit_geometry_lookup, 0}},
    {unit_geometry_calls_read, 2, {{-2, 0}, {-1, 0}}, {unit_geometry_source, 0}},
    {unit_geometry_calls_reserve, 2, {{-2, 0}, {-1, 284}}, {unit_geometry_packed, 0}},
    {unit_geometry_calls_release, 1, {{unit_geometry_source, 0}}, {-1, 0}},
    {unit_geometry_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {unit_geometry_lookup, 4}},
    {unit_geometry_calls_iterator, 3, {{-2, 0}, {-2, 0}, {-2, 0}}, {unit_geometry_lookup, 4}},
    {unit_geometry_calls_drop_key, 1, {{unit_geometry_key_copy, 0}}, {-1, 0}},
    {unit_geometry_calls_make_key, 1, {{-1, 33}}, {unit_geometry_key_copy, 0}},
    {unit_geometry_calls_locate, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {unit_geometry_lookup, 0}},
    {unit_geometry_calls_read, 2, {{-2, 0}, {-1, 0}}, {unit_geometry_source, 0}},
    {unit_geometry_calls_reserve, 2, {{-2, 0}, {-1, 280}}, {unit_geometry_packed, 0}},
    {unit_geometry_calls_release, 1, {{unit_geometry_source, 0}}, {-1, 0}},
    {unit_geometry_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 4}}, {unit_geometry_plays, 0}},
    {unit_geometry_calls_grow, 3, {{unit_geometry_plays, 0}, {-3, 0}, {-1, 8}}, {unit_geometry_plays, 0}},
    {unit_geometry_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {unit_geometry_lookup, 4}},
    {unit_geometry_calls_iterator, 3, {{-2, 0}, {-2, 0}, {-2, 0}}, {unit_geometry_lookup, 4}},
    {unit_geometry_calls_drop_key, 1, {{unit_geometry_key_copy, 0}}, {-1, 0}},
    {unit_geometry_calls_make_key, 1, {{-1, 33}}, {unit_geometry_key_copy, 0}},
    {unit_geometry_calls_locate, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {unit_geometry_lookup, 0}},
    {unit_geometry_calls_read, 2, {{-2, 0}, {-1, 0}}, {unit_geometry_source, 0}},
    {unit_geometry_calls_reserve, 2, {{-2, 0}, {-1, 440}}, {unit_geometry_packed, 0}},
    {unit_geometry_calls_release, 1, {{unit_geometry_source, 0}}, {-1, 0}},
    {unit_geometry_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {unit_geometry_lookup, 4}},
    {unit_geometry_calls_iterator, 3, {{-2, 0}, {-2, 0}, {-2, 0}}, {unit_geometry_lookup, 4}},
    {unit_geometry_calls_drop_key, 1, {{unit_geometry_key_copy, 0}}, {-1, 0}},
    {unit_geometry_calls_make_key, 1, {{-1, 33}}, {unit_geometry_key_copy, 0}},
    {unit_geometry_calls_locate, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {unit_geometry_lookup, 0}},
    {unit_geometry_calls_read, 2, {{-2, 0}, {-1, 0}}, {unit_geometry_source, 0}},
    {unit_geometry_calls_reserve, 2, {{-2, 0}, {-1, 428}}, {unit_geometry_packed, 0}},
    {unit_geometry_calls_release, 1, {{unit_geometry_source, 0}}, {-1, 0}},
    {unit_geometry_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 4}}, {unit_geometry_plays, 0}},
    {unit_geometry_calls_grow, 3, {{unit_geometry_plays, 0}, {-3, 0}, {-1, 8}}, {unit_geometry_plays, 0}},
    {unit_geometry_calls_grow, 3, {{unit_geometry_plays, 0}, {-3, 0}, {-1, 12}}, {unit_geometry_plays, 0}},
    {unit_geometry_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {unit_geometry_lookup, 4}},
    {unit_geometry_calls_iterator, 3, {{-2, 0}, {-2, 0}, {-2, 0}}, {unit_geometry_lookup, 4}},
    {unit_geometry_calls_drop_key, 1, {{unit_geometry_key_copy, 0}}, {-1, 0}},
    {unit_geometry_calls_make_key, 1, {{-1, 33}}, {unit_geometry_key_copy, 0}},
    {unit_geometry_calls_locate, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {unit_geometry_lookup, 0}},
    {unit_geometry_calls_read, 2, {{-2, 0}, {-1, 0}}, {unit_geometry_source, 0}},
    {unit_geometry_calls_reserve, 2, {{-2, 0}, {-1, 428}}, {unit_geometry_packed, 0}},
    {unit_geometry_calls_release, 1, {{unit_geometry_source, 0}}, {-1, 0}},
    {unit_geometry_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 4}}, {unit_geometry_plays, 0}},
    {unit_geometry_calls_grow, 3, {{unit_geometry_plays, 0}, {-3, 0}, {-1, 8}}, {unit_geometry_plays, 0}},
    {unit_geometry_calls_grow, 3, {{unit_geometry_plays, 0}, {-3, 0}, {-1, 12}}, {unit_geometry_plays, 0}},
    {unit_geometry_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {unit_geometry_lookup, 4}},
    {unit_geometry_calls_iterator, 3, {{-2, 0}, {-2, 0}, {-2, 0}}, {unit_geometry_lookup, 4}},
    {unit_geometry_calls_drop_key, 1, {{unit_geometry_key_copy, 0}}, {-1, 0}},
    {unit_geometry_calls_make_key, 1, {{-1, 33}}, {unit_geometry_key_copy, 0}},
    {unit_geometry_calls_locate, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {unit_geometry_lookup, 0}},
    {unit_geometry_calls_read, 2, {{-2, 0}, {-1, 0}}, {unit_geometry_source, 0}},
    {unit_geometry_calls_reserve, 2, {{-2, 0}, {-1, 404}}, {unit_geometry_packed, 0}},
    {unit_geometry_calls_release, 1, {{unit_geometry_source, 0}}, {-1, 0}},
    {unit_geometry_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {unit_geometry_lookup, 4}},
    {unit_geometry_calls_iterator, 3, {{-2, 0}, {-2, 0}, {-2, 0}}, {unit_geometry_lookup, 4}},
    {unit_geometry_calls_drop_key, 1, {{unit_geometry_key_copy, 0}}, {-1, 0}},
    {unit_geometry_calls_make_key, 1, {{-1, 33}}, {unit_geometry_key_copy, 0}},
    {unit_geometry_calls_locate, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {unit_geometry_lookup, 0}},
    {unit_geometry_calls_compare, 2, {{-2, 0}, {unit_geometry_node, 12}}, {-1, 0}},
    {unit_geometry_calls_drop_key, 1, {{unit_geometry_key_copy, 0}}, {-1, 0}},
};
// End of reference cases zjtxzjqntz.
// Reference cases, generated: set kvyjqjgjny, 8 cases. Do not edit by hand.
enum PieceExtentBuffer : int8_t { piece_extent_tree };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PieceExtentRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PieceExtentCase {
    PieceExtentRef root{};
    int32_t tree_origin0[3]{};
    int32_t tree_count0{};
    PieceExtentRef tree_point0{};
    int32_t tree_origin1[3]{};
    int32_t tree_count1{};
    PieceExtentRef tree_point1{};
    int32_t tree_origin2[3]{};
    int32_t tree_count2{};
    PieceExtentRef tree_point2{};
    PieceExtentRef tree_sibling{};
    PieceExtentRef tree_child{};
    int32_t tree_xyz[27]{};
    int32_t result{};
};
inline constexpr PieceExtentCase piece_extent_cases[] = {
    {{piece_extent_tree, 0}, {(-2147483647 - 1), (-2147483647 - 1), 124674944}, 3, {piece_extent_tree, 156}, {2147483647, 1864537875, 2147483647}, 3, {piece_extent_tree, 192}, {-502732863, 2147483647, (-2147483647 - 1)}, 3, {piece_extent_tree, 228}, {-1, 0}, {-1, 0}, {0, 2147483647, 2147483647, 1207923486, 0, 0, (-2147483647 - 1), (-2147483647 - 1), (-2147483647 - 1), 2066520903, 2147483647, (-2147483647 - 1), -2144128832, 2147483647, 2147483647, 0, 0, 0, (-2147483647 - 1), 0, 0, 0, 0, 0, 0, 0, (-2147483647 - 1)}, 0},
    {{piece_extent_tree, 0}, {-613190071, 2147483647, 2147483647}, 3, {piece_extent_tree, 156}, {0, 446630877, 0}, 2, {piece_extent_tree, 192}, {(-2147483647 - 1), -673112458, 2147483647}, 1, {piece_extent_tree, 228}, {piece_extent_tree, 52}, {-1, 0}, {(-2147483647 - 1), 0, -16868907, -1747573075, 0, 2147483647, -1794459630, 2147483647, 0, 2017680505, 0, (-2147483647 - 1), 0, 0, 2147483647, (-2147483647 - 1), (-2147483647 - 1), 869527029, 2147483647, 2147483647, (-2147483647 - 1), -1468452112, 174998588, 1604649475, (-2147483647 - 1), 2147483647, 2147483647}, 2147483647},
    {{piece_extent_tree, 0}, {1500077124, (-2147483647 - 1), (-2147483647 - 1)}, 1, {piece_extent_tree, 156}, {2147483647, 0, (-2147483647 - 1)}, 2, {piece_extent_tree, 192}, {1403030365, (-2147483647 - 1), -538945216}, 2, {piece_extent_tree, 228}, {-1, 0}, {piece_extent_tree, 104}, {(-2147483647 - 1), -400025817, -1797562483, 1821692436, (-2147483647 - 1), -1049496605, 1817766059, 0, (-2147483647 - 1), 707640602, 662508852, 0, (-2147483647 - 1), 0, 2147483647, 0, 379595387, (-2147483647 - 1), 0, 1807865235, 1797867963, 0, 1321752446, 2147483647, (-2147483647 - 1), -866654360, 0}, 1747457831},
    {{piece_extent_tree, 0}, {0, (-2147483647 - 1), 2147483647}, 3, {piece_extent_tree, 156}, {2147483647, -1452000030, (-2147483647 - 1)}, 1, {piece_extent_tree, 192}, {0, 1482079575, 1251340945}, 2, {piece_extent_tree, 228}, {piece_extent_tree, 52}, {piece_extent_tree, 104}, {1525578890, 2147483647, 612877388, 0, 2147483647, 1097025325, 2097510824, 188952798, 2147483647, 0, 2147483647, 0, 0, (-2147483647 - 1), 0, (-2147483647 - 1), 0, (-2147483647 - 1), 1375782586, -118342326, 2147483647, 0, (-2147483647 - 1), 0, 0, 2147483647, 0}, 695483617},
    {{piece_extent_tree, 0}, {-1993763704, 1332960602, -2014460364}, 0, {piece_extent_tree, 156}, {0, 2147483647, 2147483647}, 1, {piece_extent_tree, 192}, {-387103940, -1314809458, 951174869}, 3, {piece_extent_tree, 228}, {-1, 0}, {-1, 0}, {2147483647, (-2147483647 - 1), -189404623, 0, (-2147483647 - 1), 0, (-2147483647 - 1), 0, 2147483647, 2147483647, 0, (-2147483647 - 1), -350038789, -1395433316, 2147483647, -519698741, 301936461, 2147483647, (-2147483647 - 1), 1604744096, 2147483647, 0, 2147483647, -492950103, 2147483647, 0, 2147483647}, 0},
    {{piece_extent_tree, 0}, {1351912447, -1484961521, 2016145333}, 0, {piece_extent_tree, 156}, {2147483647, 2147483647, 0}, 3, {piece_extent_tree, 192}, {0, (-2147483647 - 1), (-2147483647 - 1)}, 0, {piece_extent_tree, 228}, {piece_extent_tree, 52}, {-1, 0}, {-2126847637, 2147483647, 2147483647, 0, 626292032, (-2147483647 - 1), 2147483647, 2147483647, (-2147483647 - 1), 2147483647, 2147483647, 0, 1487329829, (-2147483647 - 1), 0, 2147483647, 2147483647, (-2147483647 - 1), 2147483647, (-2147483647 - 1), 0, 2147483647, 0, 0, -921020613, (-2147483647 - 1), 0}, 0},
    {{piece_extent_tree, 0}, {0, 1267723840, -1326851743}, 3, {piece_extent_tree, 156}, {2126929638, 0, 2147483647}, 1, {piece_extent_tree, 192}, {-2010939941, 0, 1816947341}, 2, {piece_extent_tree, 228}, {-1, 0}, {piece_extent_tree, 104}, {-1096307793, (-2147483647 - 1), 1838254936, (-2147483647 - 1), 0, 0, (-2147483647 - 1), (-2147483647 - 1), 1114411163, 0, 0, (-2147483647 - 1), (-2147483647 - 1), 2147483647, (-2147483647 - 1), (-2147483647 - 1), 2147483647, (-2147483647 - 1), -1421458356, 2147483647, (-2147483647 - 1), 2147483647, 2147483647, (-2147483647 - 1), 2147483647, (-2147483647 - 1), 2147483647}, 1267723840},
    {{piece_extent_tree, 0}, {2147483647, -340926494, -1667450956}, 1, {piece_extent_tree, 156}, {-1482762057, 0, 0}, 2, {piece_extent_tree, 192}, {(-2147483647 - 1), 2147483647, 2147483647}, 2, {piece_extent_tree, 228}, {piece_extent_tree, 52}, {piece_extent_tree, 104}, {2147483647, 0, 0, (-2147483647 - 1), (-2147483647 - 1), 2147483647, (-2147483647 - 1), 1950241991, 2147483647, 0, 2147483647, 2147483647, 1313447407, (-2147483647 - 1), 2147483647, 2147483647, 592274903, 0, (-2147483647 - 1), -1711938329, 78574218, (-2147483647 - 1), (-2147483647 - 1), 2066011996, 0, 2147483647, -972869357}, 2147483647},
};
// End of reference cases kvyjqjgjny.
// Reference cases, generated: set mhygymjptp, 4 cases. Do not edit by hand.
enum OrientModelBuffer : int8_t { orient_model_tree };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OrientModelRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OrientModelCase {
    OrientModelRef root{};
    int32_t tree_origin0[3]{};
    int32_t tree_count0{};
    OrientModelRef tree_point0{};
    int32_t tree_origin1[3]{};
    int32_t tree_count1{};
    OrientModelRef tree_point1{};
    int32_t tree_origin2[3]{};
    int32_t tree_count2{};
    OrientModelRef tree_point2{};
    OrientModelRef tree_sibling{};
    OrientModelRef tree_child{};
    int32_t tree_xyz[27]{};
    /// Index into orient_model_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr OrientModelCase orient_model_cases[] = {
    {{orient_model_tree, 0}, {(-2147483647 - 1), (-2147483647 - 1), 124674944}, 3, {orient_model_tree, 156}, {2147483647, 1864537875, 2147483647}, 3, {orient_model_tree, 192}, {-502732863, 2147483647, (-2147483647 - 1)}, 3, {orient_model_tree, 228}, {-1, 0}, {-1, 0}, {0, 2147483647, 2147483647, 1207923486, 0, 0, (-2147483647 - 1), (-2147483647 - 1), (-2147483647 - 1), 2066520903, 2147483647, (-2147483647 - 1), -2144128832, 2147483647, 2147483647, 0, 0, 0, (-2147483647 - 1), 0, 0, 0, 0, 0, 0, 0, (-2147483647 - 1)}, 0, 11},
    {{orient_model_tree, 0}, {-613190071, 2147483647, 2147483647}, 3, {orient_model_tree, 156}, {0, 446630877, 0}, 2, {orient_model_tree, 192}, {(-2147483647 - 1), -673112458, 2147483647}, 1, {orient_model_tree, 228}, {orient_model_tree, 52}, {-1, 0}, {(-2147483647 - 1), 0, -16868907, -1747573075, 0, 2147483647, -1794459630, 2147483647, 0, 2017680505, 0, (-2147483647 - 1), 0, 0, 2147483647, (-2147483647 - 1), (-2147483647 - 1), 869527029, 2147483647, 2147483647, (-2147483647 - 1), -1468452112, 174998588, 1604649475, (-2147483647 - 1), 2147483647, 2147483647}, 11, 32},
    {{orient_model_tree, 0}, {1500077124, (-2147483647 - 1), (-2147483647 - 1)}, 1, {orient_model_tree, 156}, {2147483647, 0, (-2147483647 - 1)}, 2, {orient_model_tree, 192}, {1403030365, (-2147483647 - 1), -538945216}, 2, {orient_model_tree, 228}, {-1, 0}, {orient_model_tree, 104}, {(-2147483647 - 1), -400025817, -1797562483, 1821692436, (-2147483647 - 1), -1049496605, 1817766059, 0, (-2147483647 - 1), 707640602, 662508852, 0, (-2147483647 - 1), 0, 2147483647, 0, 379595387, (-2147483647 - 1), 0, 1807865235, 1797867963, 0, 1321752446, 2147483647, (-2147483647 - 1), -866654360, 0}, 43, 24},
    {{orient_model_tree, 0}, {0, (-2147483647 - 1), 2147483647}, 3, {orient_model_tree, 156}, {2147483647, -1452000030, (-2147483647 - 1)}, 1, {orient_model_tree, 192}, {0, 1482079575, 1251340945}, 2, {orient_model_tree, 228}, {orient_model_tree, 52}, {orient_model_tree, 104}, {1525578890, 2147483647, 612877388, 0, 2147483647, 1097025325, 2097510824, 188952798, 2147483647, 0, 2147483647, 0, 0, (-2147483647 - 1), 0, (-2147483647 - 1), 0, (-2147483647 - 1), 1375782586, -118342326, 2147483647, 0, (-2147483647 - 1), 0, 0, 2147483647, 0}, 67, 40},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OrientModelChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OrientModelChange orient_model_changes[] = {
    {orient_model_tree, 25, 0x9c},
    {orient_model_tree, 26, 0x91},
    {orient_model_tree, 27, 0xf8},
    {orient_model_tree, 164, 0x01},
    {orient_model_tree, 165, 0x00},
    {orient_model_tree, 166, 0x00},
    {orient_model_tree, 167, 0x80},
    {orient_model_tree, 168, 0xe2},
    {orient_model_tree, 169, 0x8c},
    {orient_model_tree, 170, 0x00},
    {orient_model_tree, 171, 0xb8},
    {orient_model_tree, 16, 0xb7},
    {orient_model_tree, 17, 0x89},
    {orient_model_tree, 18, 0x8c},
    {orient_model_tree, 19, 0x24},
    {orient_model_tree, 24, 0x01},
    {orient_model_tree, 25, 0x00},
    {orient_model_tree, 26, 0x00},
    {orient_model_tree, 27, 0x80},
    {orient_model_tree, 164, 0x2b},
    {orient_model_tree, 165, 0x66},
    {orient_model_tree, 166, 0x01},
    {orient_model_tree, 167, 0x01},
    {orient_model_tree, 168, 0x53},
    {orient_model_tree, 169, 0xd9},
    {orient_model_tree, 170, 0x29},
    {orient_model_tree, 171, 0x68},
    {orient_model_tree, 176, 0x01},
    {orient_model_tree, 177, 0x00},
    {orient_model_tree, 178, 0x00},
    {orient_model_tree, 179, 0x80},
    {orient_model_tree, 180, 0xee},
    {orient_model_tree, 181, 0x47},
    {orient_model_tree, 182, 0xf5},
    {orient_model_tree, 183, 0x6a},
    {orient_model_tree, 192, 0x87},
    {orient_model_tree, 193, 0xa3},
    {orient_model_tree, 194, 0xbc},
    {orient_model_tree, 195, 0x87},
    {orient_model_tree, 212, 0x01},
    {orient_model_tree, 213, 0x00},
    {orient_model_tree, 214, 0x00},
    {orient_model_tree, 215, 0x80},
    {orient_model_tree, 16, 0xbc},
    {orient_model_tree, 17, 0xa3},
    {orient_model_tree, 18, 0x96},
    {orient_model_tree, 19, 0xa6},
    {orient_model_tree, 120, 0xa3},
    {orient_model_tree, 121, 0x74},
    {orient_model_tree, 122, 0x5f},
    {orient_model_tree, 123, 0xac},
    {orient_model_tree, 128, 0xc0},
    {orient_model_tree, 129, 0xa6},
    {orient_model_tree, 130, 0x1f},
    {orient_model_tree, 131, 0x20},
    {orient_model_tree, 164, 0x73},
    {orient_model_tree, 165, 0xa0},
    {orient_model_tree, 166, 0x24},
    {orient_model_tree, 167, 0x6b},
    {orient_model_tree, 236, 0x45},
    {orient_model_tree, 237, 0xb6},
    {orient_model_tree, 238, 0xd6},
    {orient_model_tree, 239, 0x94},
    {orient_model_tree, 248, 0x01},
    {orient_model_tree, 249, 0x00},
    {orient_model_tree, 250, 0x00},
    {orient_model_tree, 251, 0x80},
    {orient_model_tree, 24, 0x01},
    {orient_model_tree, 25, 0x00},
    {orient_model_tree, 26, 0x00},
    {orient_model_tree, 27, 0x80},
    {orient_model_tree, 68, 0x01},
    {orient_model_tree, 69, 0x00},
    {orient_model_tree, 70, 0x00},
    {orient_model_tree, 71, 0x80},
    {orient_model_tree, 128, 0x6f},
    {orient_model_tree, 129, 0x0d},
    {orient_model_tree, 130, 0x6a},
    {orient_model_tree, 131, 0xb5},
    {orient_model_tree, 156, 0x76},
    {orient_model_tree, 157, 0x83},
    {orient_model_tree, 158, 0x11},
    {orient_model_tree, 159, 0xa5},
    {orient_model_tree, 164, 0xb4},
    {orient_model_tree, 165, 0x3b},
    {orient_model_tree, 166, 0x78},
    {orient_model_tree, 167, 0xdb},
    {orient_model_tree, 176, 0xd3},
    {orient_model_tree, 177, 0xb8},
    {orient_model_tree, 178, 0x9c},
    {orient_model_tree, 179, 0xbe},
    {orient_model_tree, 180, 0x58},
    {orient_model_tree, 181, 0x86},
    {orient_model_tree, 182, 0xfa},
    {orient_model_tree, 183, 0x82},
    {orient_model_tree, 188, 0x01},
    {orient_model_tree, 189, 0x00},
    {orient_model_tree, 190, 0x00},
    {orient_model_tree, 191, 0x80},
    {orient_model_tree, 228, 0x46},
    {orient_model_tree, 229, 0x39},
    {orient_model_tree, 230, 0xff},
    {orient_model_tree, 231, 0xad},
    {orient_model_tree, 236, 0x01},
    {orient_model_tree, 237, 0x00},
    {orient_model_tree, 238, 0x00},
    {orient_model_tree, 239, 0x80},
};
// End of reference cases mhygymjptp.
// Reference cases, generated: set xzhznpwjtj, 2 cases. Do not edit by hand.
enum PackGeometryBuffer : int8_t { pack_geometry_packed, pack_geometry_file, pack_geometry_key };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PackGeometryRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PackGeometryCase {
    PackGeometryRef path{};
    uint32_t file_words[15]{};
    PackGeometryRef result{};
    /// Index into pack_geometry_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pack_geometry_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PackGeometryCase pack_geometry_cases[] = {
    {{pack_geometry_key, 0}, {1u, 0u, 0u, 4294967295u, 10u, 0u, 4294967294u, 52u, 0u, 0u, 0u, 0u, 0u, 472882u, 0u}, {pack_geometry_packed, 0}, 0, 28, 0, 3},
    {{pack_geometry_key, 0}, {1u, 0u, 0u, 4294967295u, 10u, 0u, 4294967294u, 52u, 0u, 0u, 0u, 0u, 0u, 472882u, 0u}, {-1, 0}, 28, 0, 3, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PackGeometryChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PackGeometryChange pack_geometry_changes[] = {
    {pack_geometry_packed, 0, 0x01},
    {pack_geometry_packed, 12, 0xff},
    {pack_geometry_packed, 13, 0xff},
    {pack_geometry_packed, 14, 0xff},
    {pack_geometry_packed, 15, 0xff},
    {pack_geometry_packed, 16, 0x0a},
    {pack_geometry_packed, 24, 0xfe},
    {pack_geometry_packed, 25, 0xff},
    {pack_geometry_packed, 26, 0xff},
    {pack_geometry_packed, 27, 0xff},
    {pack_geometry_packed, 28, 0x34},
    {pack_geometry_packed, 29, 0x10},
    {pack_geometry_packed, 31, 0x38},
    {pack_geometry_packed, 36, 0x38},
    {pack_geometry_packed, 37, 0x10},
    {pack_geometry_packed, 39, 0x38},
    {pack_geometry_packed, 40, 0x38},
    {pack_geometry_packed, 41, 0x10},
    {pack_geometry_packed, 43, 0x38},
    {pack_geometry_packed, 52, 0x32},
    {pack_geometry_packed, 53, 0x37},
    {pack_geometry_packed, 54, 0x07},
    {pack_geometry_file, 29, 0x11},
    {pack_geometry_file, 31, 0x38},
    {pack_geometry_file, 37, 0x11},
    {pack_geometry_file, 39, 0x38},
    {pack_geometry_file, 41, 0x11},
    {pack_geometry_file, 43, 0x38},
};
enum PackGeometryCalled : uint8_t { pack_geometry_calls_read, pack_geometry_calls_reserve, pack_geometry_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PackGeometryCall {
    PackGeometryCalled called{};
    uint8_t argument_count{};
    PackGeometryRef arguments[2]{};
    PackGeometryRef result{};
};
inline constexpr PackGeometryCall pack_geometry_calls[] = {
    {pack_geometry_calls_read, 2, {{pack_geometry_key, 0}, {-1, 0}}, {pack_geometry_file, 0}},
    {pack_geometry_calls_reserve, 2, {{pack_geometry_key, 0}, {-1, 56}}, {pack_geometry_packed, 0}},
    {pack_geometry_calls_release, 1, {{pack_geometry_file, 0}}, {-1, 0}},
    {pack_geometry_calls_read, 2, {{pack_geometry_key, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases xzhznpwjtj.
// Reference cases, generated: set gkgmszrqrv, 6 cases. Do not edit by hand.
enum TextureNameBuffer : int8_t { texture_name_archive, texture_name_film, texture_name_text };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TextureNameRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TextureNameCase {
    TextureNameRef file{};
    TextureNameRef name{};
    uint16_t archive_count{};
    TextureNameRef archive_sequence{};
    uint16_t film_length{};
    uint16_t film_repeat{};
    uint8_t film_name[16]{};
    TextureNameRef film_picture{};
    uint16_t film_duration{};
    uint8_t text_name[16]{};
    TextureNameRef result{};
};
inline constexpr TextureNameCase texture_name_cases[] = {
    {{texture_name_archive, 0}, {texture_name_text, 0}, 1u, {texture_name_film, 0}, 1u, 19812u, {70u, 79u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {texture_name_film, 128}, 49911u, {102u, 111u, 79u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {texture_name_film, 0}},
    {{texture_name_archive, 0}, {texture_name_text, 0}, 1u, {texture_name_film, 0}, 1u, 36265u, {111u, 116u, 104u, 101u, 114u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {texture_name_film, 128}, 65329u, {99u, 97u, 115u, 101u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {-1, 0}},
    {{texture_name_archive, 0}, {texture_name_text, 0}, 1u, {texture_name_film, 0}, 2u, 12859u, {70u, 79u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {texture_name_film, 128}, 3625u, {102u, 111u, 79u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {texture_name_film, 0}},
    {{texture_name_archive, 0}, {texture_name_text, 0}, 1u, {texture_name_film, 0}, 10u, 18064u, {117u, 78u, 73u, 84u, 108u, 111u, 103u, 111u, 49u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {texture_name_film, 128}, 47974u, {85u, 110u, 105u, 116u, 76u, 79u, 71u, 79u, 49u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {texture_name_film, 0}},
    {{texture_name_archive, 0}, {texture_name_text, 0}, 1u, {texture_name_film, 0}, 10u, 1601u, {79u, 84u, 72u, 69u, 82u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {texture_name_film, 128}, 34888u, {111u, 116u, 104u, 101u, 114u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {texture_name_film, 0}},
    {{texture_name_archive, 0}, {texture_name_text, 0}, 1u, {texture_name_film, 0}, 4u, 57275u, {108u, 111u, 103u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {texture_name_film, 128}, 64056u, {76u, 79u, 71u, 79u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {texture_name_film, 0}},
};
// End of reference cases gkgmszrqrv.
// Reference cases, generated: set prqyqsqpkk, 3 cases. Do not edit by hand.
enum AddTextureBuffer : int8_t { add_texture_cursor, add_texture_plays, add_texture_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AddTextureRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AddTextureCase {
    AddTextureRef entry{};
    uint32_t cursor_slot{};
    int32_t game_count{};
    AddTextureRef game_refs{};
    int32_t game_size{};
    AddTextureRef game_list{};
    AddTextureRef active{};
    /// Index into add_texture_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into add_texture_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AddTextureCase add_texture_cases[] = {
    {{add_texture_cursor, 0}, 500u, 0, {-1, 0}, 0, {-1, 0}, {add_texture_game, 0}, 0, 5, 0, 1},
    {{add_texture_cursor, 0}, 501u, 0, {-1, 0}, 1, {add_texture_plays, 0}, {add_texture_game, 0}, 5, 3, 1, 1},
    {{add_texture_cursor, 0}, 502u, 0, {-1, 0}, 2, {add_texture_plays, 0}, {add_texture_game, 0}, 8, 3, 2, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AddTextureChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AddTextureChange add_texture_changes[] = {
    {add_texture_plays, 1, 0x10},
    {add_texture_plays, 3, 0x38},
    {add_texture_game, 95648, 0x01},
    {add_texture_game, 95653, 0x11},
    {add_texture_game, 95655, 0x38},
    {add_texture_plays, 5, 0x10},
    {add_texture_plays, 7, 0x38},
    {add_texture_game, 95648, 0x02},
    {add_texture_plays, 9, 0x10},
    {add_texture_plays, 11, 0x38},
    {add_texture_game, 95648, 0x03},
};
enum AddTextureCalled : uint8_t { add_texture_calls_grow };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AddTextureCall {
    AddTextureCalled called{};
    uint8_t argument_count{};
    AddTextureRef arguments[3]{};
    AddTextureRef result{};
};
inline constexpr AddTextureCall add_texture_calls[] = {
    {add_texture_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 4}}, {add_texture_plays, 0}},
    {add_texture_calls_grow, 3, {{add_texture_plays, 0}, {-3, 0}, {-1, 8}}, {add_texture_plays, 0}},
    {add_texture_calls_grow, 3, {{add_texture_plays, 0}, {-3, 0}, {-1, 12}}, {add_texture_plays, 0}},
};
// End of reference cases prqyqsqpkk.
// Reference cases, generated: set vvrnnphxqh, 6 cases. Do not edit by hand.
enum BindTexturesBuffer : int8_t { bind_textures_tree, bind_textures_film, bind_textures_archive, bind_textures_table, bind_textures_plays, bind_textures_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BindTexturesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BindTexturesCase {
    BindTexturesRef root{};
    uint32_t unused{};
    int32_t tree_size{};
    BindTexturesRef tree_face{};
    BindTexturesRef tree_texture{};
    uint32_t tree_flags{};
    uint8_t tree_label[16]{};
    uint16_t film_length{};
    uint16_t film_repeat{};
    uint8_t film_name[16]{};
    BindTexturesRef film_picture{};
    uint16_t film_duration{};
    uint16_t archive_count{};
    BindTexturesRef archive_sequence{};
    BindTexturesRef table_link{};
    int32_t game_count{};
    BindTexturesRef game_refs{};
    int32_t game_size{};
    BindTexturesRef game_list{};
    BindTexturesRef active{};
    /// Index into bind_textures_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bind_textures_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BindTexturesCase bind_textures_cases[] = {
    {{bind_textures_tree, 0}, 0u, 1, {bind_textures_tree, 52}, {bind_textures_tree, 84}, 6u, {102u, 111u, 79u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 1u, 19812u, {70u, 79u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {bind_textures_film, 128}, 49911u, 1u, {bind_textures_film, 0}, {bind_textures_archive, 0}, 1, {bind_textures_table, 0}, 0, {-1, 0}, {bind_textures_game, 0}, 0, 3, 0, 0},
    {{bind_textures_tree, 0}, 0u, 1, {bind_textures_tree, 52}, {bind_textures_tree, 84}, 6u, {99u, 97u, 115u, 101u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 1u, 36265u, {111u, 116u, 104u, 101u, 114u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {bind_textures_film, 128}, 65329u, 1u, {bind_textures_film, 0}, {bind_textures_archive, 0}, 1, {bind_textures_table, 0}, 0, {-1, 0}, {bind_textures_game, 0}, 3, 2, 0, 0},
    {{bind_textures_tree, 0}, 0u, 1, {bind_textures_tree, 52}, {bind_textures_tree, 84}, 6u, {102u, 111u, 79u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 2u, 12859u, {70u, 79u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {bind_textures_film, 128}, 3625u, 1u, {bind_textures_film, 0}, {bind_textures_archive, 0}, 1, {bind_textures_table, 0}, 0, {-1, 0}, {bind_textures_game, 0}, 5, 14, 0, 1},
    {{bind_textures_tree, 0}, 0u, 1, {bind_textures_tree, 52}, {bind_textures_tree, 84}, 6u, {85u, 110u, 105u, 116u, 76u, 79u, 71u, 79u, 49u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 10u, 18064u, {117u, 78u, 73u, 84u, 108u, 111u, 103u, 111u, 49u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {bind_textures_film, 128}, 47974u, 1u, {bind_textures_film, 0}, {bind_textures_archive, 0}, 1, {bind_textures_table, 0}, 0, {-1, 0}, {bind_textures_game, 0}, 19, 7, 1, 0},
    {{bind_textures_tree, 0}, 0u, 1, {bind_textures_tree, 52}, {bind_textures_tree, 84}, 6u, {111u, 116u, 104u, 101u, 114u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 10u, 1601u, {79u, 84u, 72u, 69u, 82u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {bind_textures_film, 128}, 34888u, 1u, {bind_textures_film, 0}, {bind_textures_archive, 0}, 1, {bind_textures_table, 0}, 0, {-1, 0}, {bind_textures_game, 0}, 26, 14, 1, 1},
    {{bind_textures_tree, 0}, 0u, 1, {bind_textures_tree, 52}, {bind_textures_tree, 84}, 6u, {76u, 79u, 71u, 79u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 4u, 57275u, {108u, 111u, 103u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {bind_textures_film, 128}, 64056u, 1u, {bind_textures_film, 0}, {bind_textures_archive, 0}, 1, {bind_textures_table, 0}, 0, {-1, 0}, {bind_textures_game, 0}, 40, 14, 2, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BindTexturesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BindTexturesChange bind_textures_changes[] = {
    {bind_textures_tree, 68, 0x80},
    {bind_textures_tree, 69, 0x11},
    {bind_textures_tree, 80, 0x04},
    {bind_textures_tree, 52, 0xff},
    {bind_textures_tree, 80, 0x07},
    {bind_textures_tree, 68, 0x00},
    {bind_textures_tree, 69, 0x00},
    {bind_textures_tree, 70, 0x29},
    {bind_textures_tree, 71, 0x0e},
    {bind_textures_tree, 72, 0x3b},
    {bind_textures_tree, 77, 0x11},
    {bind_textures_tree, 79, 0x38},
    {bind_textures_tree, 80, 0x02},
    {bind_textures_plays, 0, 0x44},
    {bind_textures_plays, 1, 0x10},
    {bind_textures_plays, 3, 0x38},
    {bind_textures_game, 95648, 0x01},
    {bind_textures_game, 95653, 0x14},
    {bind_textures_game, 95655, 0x38},
    {bind_textures_tree, 68, 0x00},
    {bind_textures_tree, 69, 0x00},
    {bind_textures_tree, 70, 0x66},
    {bind_textures_tree, 71, 0xbb},
    {bind_textures_tree, 72, 0x90},
    {bind_textures_tree, 77, 0x11},
    {bind_textures_tree, 79, 0x38},
    {bind_textures_tree, 68, 0x00},
    {bind_textures_tree, 69, 0x00},
    {bind_textures_tree, 70, 0x48},
    {bind_textures_tree, 71, 0x88},
    {bind_textures_tree, 72, 0x41},
    {bind_textures_tree, 77, 0x11},
    {bind_textures_tree, 79, 0x38},
    {bind_textures_tree, 80, 0x02},
    {bind_textures_plays, 0, 0x44},
    {bind_textures_plays, 1, 0x10},
    {bind_textures_plays, 3, 0x38},
    {bind_textures_game, 95648, 0x01},
    {bind_textures_game, 95653, 0x14},
    {bind_textures_game, 95655, 0x38},
    {bind_textures_tree, 68, 0x00},
    {bind_textures_tree, 69, 0x00},
    {bind_textures_tree, 70, 0x38},
    {bind_textures_tree, 71, 0xfa},
    {bind_textures_tree, 72, 0xbb},
    {bind_textures_tree, 77, 0x11},
    {bind_textures_tree, 79, 0x38},
    {bind_textures_tree, 80, 0x02},
    {bind_textures_plays, 0, 0x44},
    {bind_textures_plays, 1, 0x10},
    {bind_textures_plays, 3, 0x38},
    {bind_textures_game, 95648, 0x01},
    {bind_textures_game, 95653, 0x14},
    {bind_textures_game, 95655, 0x38},
};
enum BindTexturesCalled : uint8_t { bind_textures_calls_grow };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BindTexturesCall {
    BindTexturesCalled called{};
    uint8_t argument_count{};
    BindTexturesRef arguments[3]{};
    BindTexturesRef result{};
};
inline constexpr BindTexturesCall bind_textures_calls[] = {
    {bind_textures_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 4}}, {bind_textures_plays, 0}},
    {bind_textures_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 4}}, {bind_textures_plays, 0}},
    {bind_textures_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 4}}, {bind_textures_plays, 0}},
};
// End of reference cases vvrnnphxqh.
// clang-format on

constexpr oa_ref32 first = 0x38001000;
constexpr oa_ref32 page = 256;
constexpr char path[] = "objects3d\\UnIt.3DO";

/// Mounts just the file supplied by this case.
void mount(oa::AssetStore& store, Bytes bytes) {
    oa::MutatorLayerSpec layer;
    layer.label = "Geometry";
    auto& entry = layer.entries.emplace_back();
    entry.owner = "models";
    entry.path = "objects3d/UnIt.3DO";
    entry.kind = oa::MutatorSourceKind::contents;
    entry.contents = std::make_shared<const Bytes>(std::move(bytes));
    OA_CHECK(store.mount_mutator_layer(std::move(layer)));
}

/// Copies all words of an input file into the model reader's byte buffer.
template <std::size_t N>
Bytes file_bytes(const uint32_t (&words)[N]) {
    Bytes bytes(sizeof words);
    std::memcpy(bytes.data(), words, sizeof words);
    return bytes;
}

/// Uses the same three separate pieces for height and orientation.
template <class Case>
Bytes tree(const Case& c, oa_ref32 base) {
    Bytes result(264);
    const int32_t* origins[] = {c.tree_origin0, c.tree_origin1, c.tree_origin2};
    const int32_t counts[] = {c.tree_count0, c.tree_count1, c.tree_count2};
    const auto point = std::array{c.tree_point0, c.tree_point1, c.tree_point2};
    for (std::size_t i = 0; i < 3; ++i) {
        KingdomsModelNode node{};
        node.version_signature = 1;
        node.selection_face = -1;
        node.vertex_count = counts[i];
        node.offset = {origins[i][0], origins[i][1], origins[i][2]};
        node.vertices = base + static_cast<oa_ref32>(point[i].offset);
        if (!i) {
            if (c.tree_sibling.buffer >= 0)
                node.sibling = base + static_cast<oa_ref32>(c.tree_sibling.offset);
            if (c.tree_child.buffer >= 0)
                node.child = base + static_cast<oa_ref32>(c.tree_child.offset);
        }
        std::memcpy(result.data() + i * sizeof node, &node, sizeof node);
    }
    std::memcpy(result.data() + 156, c.tree_xyz, sizeof c.tree_xyz);
    return result;
}

/// Verifies all coordinates, including carry bytes, in the original block.
void geometry_checks() {
    for (const auto& c : orient_model_cases) {
        model::LoadedGeometry geometry{first, 0, tree(c, first)};
        auto expected = geometry.bytes;
        for (const auto& change :
             std::span{orient_model_changes}.subspan(c.first_change, c.change_count))
            expected.at(change.offset) = change.value;
        model::defs_negate_object3d_xz(geometry);
        OA_CHECK(geometry.bytes == expected);
    }
    for (const auto& c : piece_extent_cases) {
        auto raw = tree(c, 0);
        model::ModelCache cache;
        auto& geometry = cache.models[first];
        const auto error = model::fs_relocate_object3d_tree(first, raw, {}, &geometry.height);
        OA_CHECK(error.code == oa::base::bytes::DecodeCode::none);
        OA_CHECK(model::render_max_piece_extent(cache, first) == c.result);
    }
    for (const auto& c : pack_geometry_cases) {
        oa::AssetStore store("empty-model-folder");
        const auto calls = std::span{pack_geometry_calls}.subspan(c.first_call, c.call_count);
        OA_CHECK(calls.front().called == pack_geometry_calls_read);
        auto raw = file_bytes(c.file_words);
        if (calls.front().result.buffer == pack_geometry_file)
            mount(store, raw);
        const auto geometry = model::defs_load_object3d(store, path, first);
        OA_CHECK(geometry.root == (c.result.buffer == pack_geometry_packed ? first : 0u));
        if (!geometry.root)
            continue;
        OA_CHECK(
            calls.size() == 3 && calls[1].called == pack_geometry_calls_reserve &&
            calls[2].called == pack_geometry_calls_release
        );
        Bytes packed(static_cast<std::size_t>(calls[1].arguments[1].offset));
        auto expected = raw;
        for (const auto& change :
             std::span{pack_geometry_changes}.subspan(c.first_change, c.change_count))
            (change.buffer == pack_geometry_packed ? packed : expected).at(change.offset) =
                change.value;
        OA_CHECK(geometry.bytes == packed);
        OA_CHECK(
            model::fs_relocate_object3d_tree(first + page, raw).code ==
            oa::base::bytes::DecodeCode::none
        );
        OA_CHECK(raw == expected);
    }
}

/// Supplies the sequence, its first frame and the file's ordinal.
template <class Case>
model::TextureFiles textures(const Case& c, int32_t count) {
    model::TextureFiles files;
    if (count <= 0)
        return files;
    files.links.resize(static_cast<std::size_t>(count));
    files.links.back() = 1;
    auto& archive = files.archives.emplace_back();
    archive.header_sequence_count = static_cast<int16_t>(c.archive_count);
    auto& sequence = archive.sequences.emplace_back();
    sequence.name = reinterpret_cast<const char*>(c.film_name);
    sequence.repeat_flags = c.film_repeat;
    sequence.frames.resize(c.film_length);
    sequence.frames.front().duration = c.film_duration;
    return files;
}

/// Converts the recorded file links to the cache's distinct one-based slots.
void texture_slots(KingdomsModelFace& face, oa_ref32 film) {
    if (face.texture.source.name_or_picture == film + 128)
        face.texture.source.name_or_picture = 1;
    else if (static_cast<uint32_t>(face.texture.source.word_before_flags) == film)
        face.texture.source.word_before_flags = 1;
}

/// Checks every game byte and the order of the playback links.
void check_plays(
    const KingdomsGame& game,
    const model::ModelCache& cache,
    KingdomsGame& expected,
    oa_ref32 table,
    const std::array<oa_ref32, 3>& entries,
    oa_ref32 root
) {
    if (expected.anim_play_list) {
        OA_CHECK(expected.anim_play_list == table);
        expected.anim_play_list = 1;
    }
    OA_CHECK(std::memcmp(&game, &expected, sizeof game) == 0);
    OA_CHECK(cache.animations.size() == static_cast<std::size_t>(expected.anim_play_count));
    for (std::size_t i = 0; i < cache.animations.size(); ++i)
        OA_CHECK(cache.animations[i] == (entries.at(i) ? entries.at(i) - first + root : 0));
}

/// Checks direct registration with empty and occupied tables.
void check_registration(const AddTextureCase& c) {
    auto game = std::make_unique<KingdomsGame>();
    game->anim_play_count = c.game_size;
    game->anim_play_list = c.game_size ? 1 : 0;
    auto expected = std::make_unique<KingdomsGame>(*game);
    if (c.game_size)
        expected->anim_play_list = first + page;
    std::array<oa_ref32, 3> entries{};
    for (const auto& change :
         std::span{add_texture_changes}.subspan(c.first_change, c.change_count)) {
        auto* bytes = change.buffer == add_texture_game
                          ? reinterpret_cast<uint8_t*>(expected.get())
                          : reinterpret_cast<uint8_t*>(entries.data());
        bytes[change.offset] = change.value;
    }
    model::ModelCache cache;
    cache.animations.resize(static_cast<std::size_t>(c.game_size));
    model::register_texture_animation(*game, cache, first);
    const auto& grow = add_texture_calls[c.first_call];
    OA_CHECK(c.call_count == 1 && grow.called == add_texture_calls_grow);
    OA_CHECK(grow.arguments[2].offset == game->anim_play_count * 4);
    check_plays(*game, cache, *expected, first + page, entries, first);
}

/// Resolves a face without going through the file reader.
void check_binding(const BindTexturesCase& c) {
    const present::scene::KingdomsRenderProfile profile;
    auto game = std::make_unique<KingdomsGame>();
    game->texture_count = c.game_count;
    auto expected = std::make_unique<KingdomsGame>(*game);
    const auto files = textures(c, c.game_count);
    model::ModelCache cache;
    model::LoadedGeometry geometry{first, 0, Bytes(128)};
    KingdomsModelNode node{};
    node.face_count = c.tree_size;
    node.faces = first + static_cast<oa_ref32>(c.tree_face.offset);
    KingdomsModelFace face{};
    face.texture.source.name_or_picture = first + static_cast<oa_ref32>(c.tree_texture.offset);
    face.flags = c.tree_flags;
    std::memcpy(geometry.bytes.data(), &node, sizeof node);
    std::memcpy(geometry.bytes.data() + sizeof node, &face, sizeof face);
    std::memcpy(geometry.bytes.data() + 84, c.tree_label, sizeof c.tree_label);
    auto packed = geometry.bytes;
    std::array<oa_ref32, 3> entries{};
    for (const auto& change :
         std::span{bind_textures_changes}.subspan(c.first_change, c.change_count)) {
        auto* bytes =
            change.buffer == bind_textures_game   ? reinterpret_cast<uint8_t*>(expected.get())
            : change.buffer == bind_textures_tree ? packed.data()
                                                  : reinterpret_cast<uint8_t*>(entries.data());
        bytes[change.offset] = change.value;
    }
    std::memcpy(&face, packed.data() + sizeof node, sizeof face);
    texture_slots(face, first + page);
    std::memcpy(packed.data() + sizeof node, &face, sizeof face);
    model::bind_model_textures(*game, cache, files, profile.rules, geometry);
    OA_CHECK(geometry.bytes == packed);
    OA_CHECK(cache.animations.size() == c.call_count);
    for (const auto& call : std::span{bind_textures_calls}.subspan(c.first_call, c.call_count))
        OA_CHECK(call.called == bind_textures_calls_grow && call.arguments[2].offset == 4);
    check_plays(*game, cache, *expected, first + 4 * page, entries, first);
}

/// Replaces byte links to the recorded model and file with the cache's own slots.
void relocate(Bytes& block, oa_ref32 at, oa_ref32 root) {
    const auto link = [root](oa_ref32 value) { return value ? value - first + root : 0u; };
    KingdomsModelNode node{};
    std::memcpy(&node, block.data() + at, sizeof node);
    if (node.sibling)
        relocate(block, node.sibling - first, root);
    if (node.child)
        relocate(block, node.child - first, root);
    for (int32_t i = 0; i < node.face_count; ++i) {
        KingdomsModelFace face{};
        auto* place = block.data() + (node.faces - first) + static_cast<uint32_t>(i) * sizeof face;
        std::memcpy(&face, place, sizeof face);
        face.vertex_indices = link(face.vertex_indices);
        face.corner_words = link(face.corner_words);
        auto& source = face.texture.source;
        if (source.name_or_picture >= first && source.name_or_picture < first + block.size())
            source.name_or_picture = link(source.name_or_picture);
        texture_slots(face, first + 4 * page);
        std::memcpy(place, &face, sizeof face);
    }
    node.name = link(node.name);
    node.secondary_string = link(node.secondary_string);
    node.vertices = link(node.vertices);
    node.faces = link(node.faces);
    node.sibling = link(node.sibling);
    node.child = link(node.child);
    std::memcpy(block.data() + at, &node, sizeof node);
}

/// Runs the complete lookup from an empty cache or an existing name.
void compare(const UnitGeometryCase& c) {
    const present::scene::KingdomsRenderProfile profile;
    oa::AssetStore store("empty-model-folder");
    auto raw = file_bytes(c.source_words);
    auto source = raw;
    const auto files = textures(c, c.game_count);
    auto game = std::make_unique<KingdomsGame>();
    game->texture_count = c.game_count;
    auto expected = std::make_unique<KingdomsGame>(*game);
    model::ModelCache cache;
    const auto calls = std::span{unit_geometry_calls}.subspan(c.first_call, c.call_count);
    const bool hit = c.lookup_record.buffer == unit_geometry_node;
    OA_CHECK(calls.front().called == unit_geometry_calls_make_key);
    OA_CHECK(calls[1].called == unit_geometry_calls_locate);
    OA_CHECK(calls.back().called == unit_geometry_calls_drop_key);
    Bytes packed;
    if (hit) {
        OA_CHECK(calls.size() == 4 && calls[2].called == unit_geometry_calls_compare);
        cache.names.emplace("unit", first);
    } else {
        OA_CHECK(
            calls[2].called == unit_geometry_calls_read &&
            calls[2].result.buffer == unit_geometry_source
        );
        OA_CHECK(
            calls[3].called == unit_geometry_calls_reserve &&
            calls[3].result.buffer == unit_geometry_packed
        );
        OA_CHECK(calls[4].called == unit_geometry_calls_release);
        OA_CHECK(calls[calls.size() - 3].called == unit_geometry_calls_insert);
        OA_CHECK(calls[calls.size() - 2].called == unit_geometry_calls_iterator);
        packed.resize(static_cast<std::size_t>(calls[3].arguments[1].offset));
        mount(store, raw);
    }
    std::array<oa_ref32, 3> entries{};
    std::array<char, 40> key{};
    oa_ref32 result = hit ? first : 0;
    for (const auto& change :
         std::span{unit_geometry_changes}.subspan(c.first_change, c.change_count)) {
        switch (change.buffer) {
        case unit_geometry_packed:
            packed.at(change.offset) = change.value;
            break;
        case unit_geometry_source:
            source.at(change.offset) = change.value;
            break;
        case unit_geometry_game:
            reinterpret_cast<uint8_t*>(expected.get())[change.offset] = change.value;
            break;
        case unit_geometry_plays:
            reinterpret_cast<uint8_t*>(entries.data())[change.offset] = change.value;
            break;
        case unit_geometry_node:
            reinterpret_cast<uint8_t*>(&result)[change.offset - 28] = change.value;
            break;
        case unit_geometry_key_copy:
            key.at(change.offset) = static_cast<char>(change.value);
            break;
        default:
            OA_CHECK(false);
        }
    }
    const auto name = reinterpret_cast<const char*>(c.key_text);
    const auto root =
        model::load_unit_geometry(*game, cache, files, store, profile.rules, name, path);
    OA_CHECK(c.result.buffer == unit_geometry_packed && result == first && root);
    OA_CHECK(cache.names.size() == 1 && cache.names.at(key.data() + 1) == root);
    check_plays(*game, cache, *expected, first + 5 * page, entries, root);
    if (hit) {
        OA_CHECK(root == result && cache.models.empty());
        return;
    }
    OA_CHECK(
        model::fs_relocate_object3d_tree(first + 2 * page, raw).code ==
        oa::base::bytes::DecodeCode::none
    );
    OA_CHECK(raw == source);
    OA_CHECK(calls.size() == 8 + cache.animations.size());
    for (std::size_t i = 0; i < cache.animations.size(); ++i) {
        const auto& grow = calls[5 + i];
        OA_CHECK(
            grow.called == unit_geometry_calls_grow && grow.result.buffer == unit_geometry_plays
        );
        OA_CHECK(grow.arguments[2].offset == static_cast<int64_t>((i + 1) * sizeof(oa_ref32)));
    }
    relocate(packed, 0, root);
    auto& model_data = cache.models.at(root);
    OA_CHECK(model_data.bytes == packed);
    for (const auto link : cache.animations) {
        const auto& cursor = cache.cursor(link);
        OA_CHECK(
            reinterpret_cast<const uint8_t*>(&cursor) == model_data.bytes.data() + (link - root)
        );
        OA_CHECK(cursor.sequence == 1);
    }
    OA_CHECK(
        model::load_unit_geometry(
            *game, cache, files, store, profile.rules, "UNIT", "missing.3do"
        ) == root
    );
    OA_CHECK(cache.models.size() == 1);
    const auto hooks = model_data.pieces();
    const auto& node = hooks.node(hooks.context, root);
    OA_CHECK(hooks.name(hooks.context, node.name) == "base");
    const auto live = model::render_alloc_model_object_state(1, root, 0, hooks);
    OA_CHECK(live->pieces.front().model == root);
    OA_CHECK(
        std::memcmp(
            live->points.at(1).get(),
            hooks.vertices(hooks.context, node.vertices),
            sizeof(KingdomsPoint) * 3
        ) == 0
    );
}

/// Keeps both models and their live pieces valid in the same match.
void installed() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("unit geometry"));
    store.discover(oa::kingdoms_discovery_plan());
    auto game = std::make_unique<KingdomsGame>();
    const present::scene::KingdomsRenderProfile profile;
    model::TextureFiles files;
    model::render_load_logo_textures(*game, files, store);
    model::ModelCache cache;
    for (const std::string name : {"araking", "tarnecro"}) {
        const auto file = "objects3d/" + name + ".3do";
        const auto root =
            model::load_unit_geometry(*game, cache, files, store, profile.rules, name, file);
        OA_CHECK(root && model::render_max_piece_extent(cache, root) > 0);
        OA_CHECK(
            model::load_unit_geometry(*game, cache, files, store, profile.rules, name, file) == root
        );
    }
    OA_CHECK(cache.models.size() == 2);
    for (auto& [root, geometry] : cache.models) {
        const auto hooks = geometry.pieces();
        const auto live = model::render_alloc_model_object_state(1, root, 0, hooks);
        OA_CHECK(!live->pieces.empty());
        OA_CHECK(live->pieces.size() == live->points.size());
        for (const auto& piece : live->pieces) {
            const auto& node = hooks.node(hooks.context, piece.model);
            OA_CHECK(node.name && !hooks.name(hooks.context, node.name).empty());
        }
    }
}

/// Counts the outlines of the installed models with fewer corners than four.
struct Outlines {
    uint32_t triangles{};       ///< on three corners, with a texture's name
    uint32_t triangle_models{}; ///< models with one
    uint32_t plain{};           ///< of them, those the game ships no texture for
    uint32_t edges{};           ///< of one colour, on two corners
    uint32_t edge_models{};     ///< models with one
};

/// Holds a prepared model against the packed tree the software painter reads.
void compare_prepared(
    model::LoadedGeometry& geometry, const oa::present::ModelPolicy& policy, Outlines& outlines
) {
    namespace scene = oa::present::scene;
    const auto& source = *geometry.source.model;
    const auto hooks = geometry.pieces();
    OA_CHECK(geometry.mesh.object_of.size() == source.objects.size());
    uint32_t triangles = 0, plain = 0, edges = 0;
    for (const auto& [link, index] : geometry.mesh.object_of) {
        const auto& node = hooks.node(hooks.context, link);
        const auto& object = source.objects.at(index);
        const auto& prepared = geometry.mesh.objects.at(index);
        OA_CHECK(object.name == hooks.name(hooks.context, node.name));
        OA_CHECK(object.vertices.size() == static_cast<size_t>(node.vertex_count));
        const auto* points = hooks.vertices(hooks.context, node.vertices);
        for (size_t i = 0; i < object.vertices.size(); ++i) {
            const auto& at = object.vertices[i];
            OA_CHECK(points[i].x == -at.x && points[i].y == at.y && points[i].z == -at.z);
        }
        const auto packed = geometry.faces(node);
        OA_CHECK(packed.size() == prepared.faces.size());
        OA_CHECK(packed.size() == object.primitives.size());
        OA_CHECK(prepared.skips_first == (node.selection_face != -1 && !packed.empty()));
        std::vector<bool> named(packed.size());
        for (size_t i = 0; i < packed.size() && i < prepared.faces.size(); ++i) {
            const auto& face = prepared.faces[i];
            OA_CHECK(!named.at(face.primitive));
            named.at(face.primitive) = true;
            const auto& corners = object.primitives.at(face.primitive).vertex_indices;
            OA_CHECK(corners.size() == static_cast<size_t>(packed[i].index_count));
            for (size_t corner = 0; corner < corners.size(); ++corner)
                OA_CHECK(corners[corner] == geometry.index(packed[i], corner));
            const bool coloured = (packed[i].flags & scene::face_colored) != 0;
            OA_CHECK(((face.flags & scene::face_colored) != 0) == coloured);
            if (i == 0 && prepared.skips_first)
                continue;
            if (corners.size() == 3 && !object.primitives.at(face.primitive).texture_name.empty())
                ++(coloured ? plain : triangles);
            edges += coloured && corners.size() < 3;
        }
    }
    outlines.triangles += triangles + plain;
    outlines.triangle_models += triangles + plain != 0;
    outlines.plain += plain;
    outlines.edges += edges;
    outlines.edge_models += edges != 0;

    namespace gpu = oa::present::gpu_world;
    gpu::ModelMesh built;
    const auto error =
        gpu::build_model_mesh(source, geometry.mesh.model, oa::Palette{}, 1, built, policy);
    if (error.message)
        std::cerr << error.message << '\n';
    OA_CHECK(!error.message);
    OA_CHECK(built.dropped_invisible_primitives == 0);
    OA_CHECK(built.dropped_short_primitives == edges);
    OA_CHECK(built.dropped_textured_primitives == 0);
}

/// Every model of the game can be recorded: the decoded model and its
/// prepared faces say what the packed tree says, and a running texture's
/// frame follows the match's.
void every_model() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("installed models"));
    store.discover(oa::kingdoms_discovery_plan());
    auto game = std::make_unique<KingdomsGame>();
    const present::scene::KingdomsRenderProfile profile;
    model::TextureFiles files;
    model::render_load_logo_textures(*game, files, store);
    model::ModelCache cache;
    Outlines outlines;
    size_t running = 0;
    for (const auto& entry : store.find("objects3d/*.3do")) {
        const auto file = "objects3d/" + entry.name;
        const auto root =
            model::load_unit_geometry(*game, cache, files, store, profile.rules, entry.name, file);
        OA_CHECK(root);
        if (!root)
            continue;
        auto& geometry = cache.models.at(root);
        model::load_source_model(store, geometry);
        model::prepare_mesh_model(cache, root);
        compare_prepared(geometry, profile.rules.model, outlines);
        for (const auto& texture : geometry.mesh.running) {
            auto& live = cache.cursor(texture.link);
            OA_CHECK(texture.cursor.frame_index == live.frame);
            ++live.frame;
            OA_CHECK(texture.cursor.frame_index != live.frame);
            model::sync_mesh_cursors(cache);
            OA_CHECK(texture.cursor.frame_index == live.frame);
            ++running;
        }
    }
    OA_CHECK(cache.models.size() == 447);
    OA_CHECK(running != 0);
    // The shared mesh fills a textured triangle, as Software does. Neither
    // draws a model's two-corner faces.
    OA_CHECK(outlines.triangles == 3913 && outlines.triangle_models == 342);
    OA_CHECK(outlines.plain == 47);
    OA_CHECK(outlines.edges == 1342 && outlines.edge_models == 229);
}

/// Face indices need not follow vertex order or start on a word boundary.
void selection_checks() {
    model::LoadedGeometry geometry{};
    geometry.root = 88;
    auto append = [&](const auto& record) {
        const auto link = geometry.root + static_cast<oa_ref32>(geometry.bytes.size());
        const auto* bytes = reinterpret_cast<const uint8_t*>(&record);
        geometry.bytes.insert(geometry.bytes.end(), bytes, bytes + sizeof(record));
        return link;
    };
    KingdomsModelNode node{};
    node.selection_face = -1;
    append(node);
    OA_CHECK(!geometry.selection_corners());
    node.selection_face = 1;
    node.vertex_count = 4;
    node.face_count = 2;
    node.vertices =
        append(std::array<KingdomsPoint, 4>{{{1, 2, 3}, {4, 5, 6}, {7, 8, 9}, {10, 11, 12}}});
    append(uint8_t{0});
    KingdomsModelFace face{};
    face.index_count = 4;
    face.vertex_indices = append(std::array<uint16_t, 4>{2, 1, 3, 0});
    node.faces = append(std::array<KingdomsModelFace, 2>{{{}, face}});
    std::memcpy(geometry.bytes.data(), &node, sizeof(node));
    const auto corners = geometry.selection_corners();
    OA_CHECK(
        corners && (*corners)[0].x == 7 && (*corners)[1].y == 5 && (*corners)[2].z == 12 &&
        (*corners)[3].x == 1
    );
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv)) {
        installed();
        every_model();
    } else {
        selection_checks();
        geometry_checks();
        for (const auto& c : texture_name_cases) {
            const auto files = textures(c, 1);
            const auto name = reinterpret_cast<const char*>(c.text_name);
            const auto found =
                data::defs_effects::defs_find_animation(files.archives.front(), 1, name);
            OA_CHECK(found == (c.result.buffer == texture_name_film ? 1u : 0u));
        }
        for (const auto& c : add_texture_cases)
            check_registration(c);
        for (const auto& c : bind_textures_cases)
            check_binding(c);
        for (const auto& c : unit_geometry_cases)
            compare(c);
    }
    return oa::test::check_exit_status();
}
