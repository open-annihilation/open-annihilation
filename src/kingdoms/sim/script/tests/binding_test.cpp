// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit placement, model and script caches, variant files and immediate Create.
#include "oa/kingdoms/sim/script.hpp"

#include "oa/base/bytes.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/test/check.hpp"
#include "expected_stop.hpp"
#include "resting_pieces.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>
#include <utility>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::sim::script;
namespace vm = oa::sim::script_vm;
namespace cob = oa::formats::cob;

struct Paths {
    std::string_view geometry;
    std::string_view probe;
    std::string_view load;
};

// Reference cases, generated: set tkyhknjhkv, 24 cases. Do not edit by hand.
enum BindBuffer : int8_t {
    bind_unit,
    bind_def,
    bind_object,
    bind_model_name,
    bind_owner,
    bind_image,
    bind_table,
    bind_create,
    bind_other,
    bind_links
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BindRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BindCase {
    const char* name{};
    BindRef target{};
    uint16_t unit_slot{};
    BindRef unit_definition{};
    uint32_t unit_script{};
    uint32_t unit_model{};
    uint16_t def_id{};
    uint32_t def_side{};
    int32_t def_height{};
    BindRef def_name{};
    BindRef def_image{};
    uint32_t def_model{};
    uint32_t object_draws{};
    uint32_t object_unit{};
    uint8_t model_name_first{};
    BindRef owner_image{};
    uint32_t image_count{};
    BindRef image_table{};
    BindRef table_first{};
    BindRef table_second{};
    uint32_t links_unit{};
    uint32_t links_owner{};
    uint32_t links_image{};
    uint32_t links_object{};
    uint32_t variant{};
    /// Index into bind_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bind_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BindCase bind_cases[] = {
    {"ARAKING",
     {bind_unit, 0},
     2u,
     {bind_def, 0},
     3346704918u,
     1060080717u,
     3u,
     6u,
     -73746,
     {-1, 0},
     {-1, 0},
     0u,
     152385199u,
     283596586u,
     0u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_create, 0},
     {bind_other, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     0u,
     0,
     22,
     0,
     6},
    {"TARNECRO",
     {bind_unit, 0},
     3u,
     {bind_def, 0},
     825806599u,
     500203924u,
     1u,
     6u,
     16321,
     {-1, 0},
     {-1, 0},
     0u,
     407804135u,
     1800945441u,
     0u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_create, 0},
     {bind_other, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     0u,
     22,
     24,
     6,
     11},
    {"foo.ext",
     {bind_unit, 0},
     3u,
     {bind_def, 0},
     300962077u,
     3867349828u,
     3u,
     12u,
     -98531,
     {-1, 0},
     {bind_image, 0},
     0u,
     2384810985u,
     1303655567u,
     0u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_create, 0},
     {bind_other, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     0u,
     46,
     22,
     17,
     9},
    {"Q",
     {bind_unit, 0},
     1u,
     {bind_def, 0},
     3826615407u,
     3968392661u,
     2u,
     15u,
     6649,
     {bind_model_name, 0},
     {-1, 0},
     0u,
     2359192877u,
     580184466u,
     0u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_other, 0},
     {bind_create, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     0u,
     68,
     21,
     26,
     7},
    {"vErLiege",
     {bind_unit, 0},
     1u,
     {bind_def, 0},
     2942304074u,
     2616130063u,
     1u,
     11u,
     -82911,
     {bind_model_name, 0},
     {-1, 0},
     0u,
     880042822u,
     2263191032u,
     0u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_other, 0},
     {bind_create, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     0u,
     89,
     23,
     33,
     12},
    {"1234567890123456789012345678901",
     {bind_unit, 0},
     0u,
     {bind_def, 0},
     814825253u,
     2868096188u,
     3u,
     15u,
     46616,
     {bind_model_name, 0},
     {bind_image, 0},
     0u,
     378093260u,
     3423553004u,
     0u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_other, 0},
     {bind_create, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     0u,
     112,
     22,
     45,
     10},
    {"TARNECRO",
     {bind_unit, 0},
     0u,
     {bind_def, 0},
     1404341618u,
     570576706u,
     0u,
     11u,
     4056,
     {bind_model_name, 0},
     {-1, 0},
     0u,
     2609615277u,
     2985164214u,
     68u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_other, 0},
     {bind_other, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     6582093u,
     134,
     22,
     55,
     8},
    {"foo.ext",
     {bind_unit, 0},
     1u,
     {bind_def, 0},
     2960778316u,
     754668966u,
     3u,
     8u,
     3679,
     {bind_model_name, 0},
     {-1, 0},
     0u,
     722090639u,
     4134970187u,
     68u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_other, 0},
     {bind_other, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     6582093u,
     156,
     24,
     63,
     14},
    {"Q",
     {bind_unit, 0},
     0u,
     {bind_def, 0},
     2182151927u,
     3568510805u,
     1u,
     8u,
     8484,
     {bind_model_name, 0},
     {bind_image, 0},
     0u,
     3328938022u,
     668484176u,
     68u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_other, 0},
     {bind_other, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     0u,
     180,
     22,
     77,
     10},
    {"vErLiege",
     {bind_unit, 0},
     3u,
     {bind_def, 0},
     598669704u,
     2459244040u,
     0u,
     2u,
     -61750,
     {-1, 0},
     {-1, 0},
     2532u,
     3278083184u,
     1310411675u,
     0u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_create, 0},
     {bind_other, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     6582093u,
     202,
     16,
     87,
     5},
    {"1234567890123456789012345678901",
     {bind_unit, 0},
     3u,
     {bind_def, 0},
     2217931818u,
     526957531u,
     0u,
     6u,
     93420,
     {-1, 0},
     {-1, 0},
     1925u,
     1069660817u,
     3119650453u,
     0u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_create, 0},
     {bind_other, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     6582093u,
     218,
     18,
     92,
     9},
    {"ARAKING",
     {bind_unit, 0},
     2u,
     {bind_def, 0},
     3537043438u,
     3963791466u,
     1u,
     12u,
     -78786,
     {-1, 0},
     {bind_image, 0},
     471u,
     769171312u,
     31586174u,
     0u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_create, 0},
     {bind_other, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     6582093u,
     236,
     16,
     101,
     6},
    {"foo.ext",
     {bind_unit, 0},
     2u,
     {bind_def, 0},
     1587981240u,
     2027245232u,
     3u,
     7u,
     53592,
     {bind_model_name, 0},
     {-1, 0},
     574u,
     205714563u,
     1729237460u,
     0u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_other, 0},
     {bind_create, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     0u,
     252,
     16,
     107,
     3},
    {"Q",
     {bind_unit, 0},
     3u,
     {bind_def, 0},
     3708328413u,
     4076622734u,
     2u,
     3u,
     80086,
     {bind_model_name, 0},
     {-1, 0},
     2382u,
     1372422678u,
     2556993642u,
     0u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_other, 0},
     {bind_create, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     6582093u,
     268,
     18,
     110,
     10},
    {"vErLiege",
     {bind_unit, 0},
     1u,
     {bind_def, 0},
     657378889u,
     797006047u,
     2u,
     3u,
     -67687,
     {bind_model_name, 0},
     {bind_image, 0},
     2919u,
     77954128u,
     1392390816u,
     0u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_other, 0},
     {bind_create, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     6582093u,
     286,
     16,
     120,
     6},
    {"1234567890123456789012345678901",
     {bind_unit, 0},
     3u,
     {bind_def, 0},
     4197525618u,
     1681041616u,
     1u,
     4u,
     -71387,
     {bind_model_name, 0},
     {-1, 0},
     394u,
     730235412u,
     3017329940u,
     68u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_other, 0},
     {bind_other, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     6582093u,
     302,
     16,
     126,
     5},
    {"ARAKING",
     {bind_unit, 0},
     1u,
     {bind_def, 0},
     2600751893u,
     1231673389u,
     3u,
     12u,
     -46258,
     {bind_model_name, 0},
     {-1, 0},
     599u,
     3701783825u,
     1109005691u,
     68u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_other, 0},
     {bind_other, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     0u,
     318,
     18,
     131,
     8},
    {"TARNECRO",
     {bind_unit, 0},
     1u,
     {bind_def, 0},
     4146053991u,
     1182001886u,
     3u,
     1u,
     -51671,
     {bind_model_name, 0},
     {bind_image, 0},
     1812u,
     298428345u,
     798601205u,
     68u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_other, 0},
     {bind_other, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     6582093u,
     336,
     16,
     139,
     6},
    {"Q",
     {bind_unit, 0},
     3u,
     {bind_def, 0},
     3742516111u,
     1418472496u,
     0u,
     14u,
     1986,
     {-1, 0},
     {-1, 0},
     0u,
     3543357641u,
     2086559801u,
     0u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_create, 0},
     {bind_other, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     6582093u,
     352,
     22,
     145,
     7},
    {"vErLiege",
     {bind_unit, 0},
     1u,
     {bind_def, 0},
     1800352153u,
     233996816u,
     2u,
     2u,
     -85202,
     {-1, 0},
     {-1, 0},
     0u,
     628039000u,
     4116208083u,
     0u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_create, 0},
     {bind_other, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     6582093u,
     374,
     24,
     152,
     13},
    {"1234567890123456789012345678901",
     {bind_unit, 0},
     3u,
     {bind_def, 0},
     3365505635u,
     1272289161u,
     0u,
     10u,
     -44454,
     {-1, 0},
     {bind_image, 0},
     0u,
     2427524659u,
     1935611417u,
     0u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_create, 0},
     {bind_other, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     0u,
     398,
     22,
     165,
     9},
    {"ARAKING",
     {bind_unit, 0},
     2u,
     {bind_def, 0},
     4020874096u,
     1846978246u,
     1u,
     15u,
     12347,
     {bind_model_name, 0},
     {-1, 0},
     0u,
     2124744875u,
     2205550634u,
     0u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_other, 0},
     {bind_create, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     6582093u,
     420,
     22,
     174,
     9},
    {"TARNECRO",
     {bind_unit, 0},
     3u,
     {bind_def, 0},
     4091993631u,
     2372867999u,
     1u,
     10u,
     -99129,
     {bind_model_name, 0},
     {-1, 0},
     0u,
     2485966864u,
     1377824273u,
     0u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_other, 0},
     {bind_create, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     6582093u,
     442,
     24,
     183,
     13},
    {"foo.ext",
     {bind_unit, 0},
     3u,
     {bind_def, 0},
     334924792u,
     4027782473u,
     2u,
     3u,
     -42765,
     {bind_model_name, 0},
     {bind_image, 0},
     0u,
     828523603u,
     850799126u,
     0u,
     {bind_image, 0},
     2u,
     {bind_table, 0},
     {bind_other, 0},
     {bind_create, 0},
     939528192u,
     939530240u,
     939533056u,
     939529472u,
     6582093u,
     466,
     19,
     196,
     10},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BindChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BindChange bind_changes[] = {
    {bind_unit, 188, 0x00},  {bind_unit, 189, 0x00},  {bind_unit, 190, 0x00},
    {bind_unit, 191, 0x00},  {bind_unit, 192, 0x00},  {bind_unit, 193, 0x15},
    {bind_unit, 194, 0x00},  {bind_unit, 195, 0x38},  {bind_def, 330, 0x61},
    {bind_def, 331, 0xb8},   {bind_def, 332, 0xaf},   {bind_def, 333, 0x50},
    {bind_def, 672, 0xb3},   {bind_def, 673, 0x0b},   {bind_object, 4, 0x00},
    {bind_object, 5, 0x00},  {bind_object, 6, 0x00},  {bind_object, 7, 0x00},
    {bind_object, 12, 0x00}, {bind_object, 13, 0x10}, {bind_object, 14, 0x00},
    {bind_object, 15, 0x38}, {bind_unit, 188, 0x00},  {bind_unit, 189, 0x18},
    {bind_unit, 190, 0x00},  {bind_unit, 191, 0x38},  {bind_unit, 192, 0x00},
    {bind_unit, 193, 0x15},  {bind_unit, 194, 0x00},  {bind_unit, 195, 0x38},
    {bind_def, 330, 0x36},   {bind_def, 331, 0x4d},   {bind_def, 332, 0xd4},
    {bind_def, 333, 0x24},   {bind_def, 669, 0x23},   {bind_def, 671, 0x38},
    {bind_def, 672, 0xc7},   {bind_def, 673, 0x04},   {bind_object, 4, 0x00},
    {bind_object, 5, 0x00},  {bind_object, 6, 0x00},  {bind_object, 7, 0x00},
    {bind_object, 12, 0x00}, {bind_object, 13, 0x10}, {bind_object, 14, 0x00},
    {bind_object, 15, 0x38}, {bind_unit, 188, 0x00},  {bind_unit, 189, 0x18},
    {bind_unit, 190, 0x00},  {bind_unit, 191, 0x38},  {bind_unit, 192, 0x00},
    {bind_unit, 193, 0x15},  {bind_unit, 194, 0x00},  {bind_unit, 195, 0x38},
    {bind_def, 330, 0x78},   {bind_def, 331, 0xae},   {bind_def, 332, 0xef},
    {bind_def, 333, 0x66},   {bind_def, 672, 0x25},   {bind_def, 673, 0x02},
    {bind_object, 4, 0x00},  {bind_object, 5, 0x00},  {bind_object, 6, 0x00},
    {bind_object, 7, 0x00},  {bind_object, 12, 0x00}, {bind_object, 13, 0x10},
    {bind_object, 14, 0x00}, {bind_object, 15, 0x38}, {bind_unit, 188, 0x00},
    {bind_unit, 189, 0x00},  {bind_unit, 190, 0x00},  {bind_unit, 191, 0x00},
    {bind_unit, 192, 0x00},  {bind_unit, 193, 0x15},  {bind_unit, 194, 0x00},
    {bind_unit, 195, 0x38},  {bind_def, 330, 0x4e},   {bind_def, 331, 0xb8},
    {bind_def, 332, 0xeb},   {bind_def, 333, 0x17},   {bind_def, 672, 0x1a},
    {bind_object, 4, 0x00},  {bind_object, 5, 0x00},  {bind_object, 6, 0x00},
    {bind_object, 7, 0x00},  {bind_object, 12, 0x00}, {bind_object, 13, 0x10},
    {bind_object, 14, 0x00}, {bind_object, 15, 0x38}, {bind_unit, 188, 0x00},
    {bind_unit, 189, 0x18},  {bind_unit, 190, 0x00},  {bind_unit, 191, 0x38},
    {bind_unit, 192, 0x00},  {bind_unit, 193, 0x15},  {bind_unit, 194, 0x00},
    {bind_unit, 195, 0x38},  {bind_def, 330, 0x30},   {bind_def, 331, 0x3c},
    {bind_def, 332, 0x46},   {bind_def, 333, 0x34},   {bind_def, 669, 0x23},
    {bind_def, 671, 0x38},   {bind_def, 672, 0x65},   {bind_object, 4, 0x00},
    {bind_object, 5, 0x00},  {bind_object, 6, 0x00},  {bind_object, 7, 0x00},
    {bind_object, 12, 0x00}, {bind_object, 13, 0x10}, {bind_object, 14, 0x00},
    {bind_object, 15, 0x38}, {bind_unit, 188, 0x00},  {bind_unit, 189, 0x18},
    {bind_unit, 190, 0x00},  {bind_unit, 191, 0x38},  {bind_unit, 192, 0x00},
    {bind_unit, 193, 0x15},  {bind_unit, 194, 0x00},  {bind_unit, 195, 0x38},
    {bind_def, 330, 0xd4},   {bind_def, 331, 0x14},   {bind_def, 332, 0xe2},
    {bind_def, 333, 0x50},   {bind_def, 672, 0x40},   {bind_def, 673, 0x07},
    {bind_object, 4, 0x00},  {bind_object, 5, 0x00},  {bind_object, 6, 0x00},
    {bind_object, 7, 0x00},  {bind_object, 12, 0x00}, {bind_object, 13, 0x10},
    {bind_object, 14, 0x00}, {bind_object, 15, 0x38}, {bind_unit, 188, 0x00},
    {bind_unit, 189, 0x00},  {bind_unit, 190, 0x00},  {bind_unit, 191, 0x00},
    {bind_unit, 192, 0x00},  {bind_unit, 193, 0x15},  {bind_unit, 194, 0x00},
    {bind_unit, 195, 0x38},  {bind_def, 330, 0xb0},   {bind_def, 331, 0x4b},
    {bind_def, 332, 0xed},   {bind_def, 333, 0x1b},   {bind_def, 672, 0x1e},
    {bind_def, 673, 0x02},   {bind_object, 4, 0x00},  {bind_object, 5, 0x00},
    {bind_object, 6, 0x00},  {bind_object, 7, 0x00},  {bind_object, 12, 0x00},
    {bind_object, 13, 0x10}, {bind_object, 14, 0x00}, {bind_object, 15, 0x38},
    {bind_unit, 188, 0x00},  {bind_unit, 189, 0x18},  {bind_unit, 190, 0x00},
    {bind_unit, 191, 0x38},  {bind_unit, 192, 0x00},  {bind_unit, 193, 0x15},
    {bind_unit, 194, 0x00},  {bind_unit, 195, 0x38},  {bind_def, 330, 0xd8},
    {bind_def, 331, 0xdb},   {bind_def, 332, 0xa6},   {bind_def, 333, 0x58},
    {bind_def, 669, 0x23},   {bind_def, 671, 0x38},   {bind_def, 672, 0x12},
    {bind_def, 673, 0x05},   {bind_object, 4, 0x00},  {bind_object, 5, 0x00},
    {bind_object, 6, 0x00},  {bind_object, 7, 0x00},  {bind_object, 12, 0x00},
    {bind_object, 13, 0x10}, {bind_object, 14, 0x00}, {bind_object, 15, 0x38},
    {bind_unit, 188, 0x00},  {bind_unit, 189, 0x18},  {bind_unit, 190, 0x00},
    {bind_unit, 191, 0x38},  {bind_unit, 192, 0x00},  {bind_unit, 193, 0x15},
    {bind_unit, 194, 0x00},  {bind_unit, 195, 0x38},  {bind_def, 330, 0x70},
    {bind_def, 331, 0x61},   {bind_def, 332, 0x85},   {bind_def, 333, 0x0f},
    {bind_def, 672, 0xae},   {bind_def, 673, 0x0a},   {bind_object, 4, 0x00},
    {bind_object, 5, 0x00},  {bind_object, 6, 0x00},  {bind_object, 7, 0x00},
    {bind_object, 12, 0x00}, {bind_object, 13, 0x10}, {bind_object, 14, 0x00},
    {bind_object, 15, 0x38}, {bind_unit, 188, 0x00},  {bind_unit, 189, 0x00},
    {bind_unit, 190, 0x00},  {bind_unit, 191, 0x00},  {bind_unit, 192, 0x00},
    {bind_unit, 193, 0x15},  {bind_unit, 194, 0x00},  {bind_unit, 195, 0x38},
    {bind_object, 4, 0x00},  {bind_object, 5, 0x00},  {bind_object, 6, 0x00},
    {bind_object, 7, 0x00},  {bind_object, 12, 0x00}, {bind_object, 13, 0x10},
    {bind_object, 14, 0x00}, {bind_object, 15, 0x38}, {bind_unit, 188, 0x00},
    {bind_unit, 189, 0x18},  {bind_unit, 190, 0x00},  {bind_unit, 191, 0x38},
    {bind_unit, 192, 0x00},  {bind_unit, 193, 0x15},  {bind_unit, 194, 0x00},
    {bind_unit, 195, 0x38},  {bind_def, 669, 0x23},   {bind_def, 671, 0x38},
    {bind_object, 4, 0x00},  {bind_object, 5, 0x00},  {bind_object, 6, 0x00},
    {bind_object, 7, 0x00},  {bind_object, 12, 0x00}, {bind_object, 13, 0x10},
    {bind_object, 14, 0x00}, {bind_object, 15, 0x38}, {bind_unit, 188, 0x00},
    {bind_unit, 189, 0x18},  {bind_unit, 190, 0x00},  {bind_unit, 191, 0x38},
    {bind_unit, 192, 0x00},  {bind_unit, 193, 0x15},  {bind_unit, 194, 0x00},
    {bind_unit, 195, 0x38},  {bind_object, 4, 0x00},  {bind_object, 5, 0x00},
    {bind_object, 6, 0x00},  {bind_object, 7, 0x00},  {bind_object, 12, 0x00},
    {bind_object, 13, 0x10}, {bind_object, 14, 0x00}, {bind_object, 15, 0x38},
    {bind_unit, 188, 0x00},  {bind_unit, 189, 0x00},  {bind_unit, 190, 0x00},
    {bind_unit, 191, 0x00},  {bind_unit, 192, 0x00},  {bind_unit, 193, 0x15},
    {bind_unit, 194, 0x00},  {bind_unit, 195, 0x38},  {bind_object, 4, 0x00},
    {bind_object, 5, 0x00},  {bind_object, 6, 0x00},  {bind_object, 7, 0x00},
    {bind_object, 12, 0x00}, {bind_object, 13, 0x10}, {bind_object, 14, 0x00},
    {bind_object, 15, 0x38}, {bind_unit, 188, 0x00},  {bind_unit, 189, 0x18},
    {bind_unit, 190, 0x00},  {bind_unit, 191, 0x38},  {bind_unit, 192, 0x00},
    {bind_unit, 193, 0x15},  {bind_unit, 194, 0x00},  {bind_unit, 195, 0x38},
    {bind_def, 669, 0x23},   {bind_def, 671, 0x38},   {bind_object, 4, 0x00},
    {bind_object, 5, 0x00},  {bind_object, 6, 0x00},  {bind_object, 7, 0x00},
    {bind_object, 12, 0x00}, {bind_object, 13, 0x10}, {bind_object, 14, 0x00},
    {bind_object, 15, 0x38}, {bind_unit, 188, 0x00},  {bind_unit, 189, 0x18},
    {bind_unit, 190, 0x00},  {bind_unit, 191, 0x38},  {bind_unit, 192, 0x00},
    {bind_unit, 193, 0x15},  {bind_unit, 194, 0x00},  {bind_unit, 195, 0x38},
    {bind_object, 4, 0x00},  {bind_object, 5, 0x00},  {bind_object, 6, 0x00},
    {bind_object, 7, 0x00},  {bind_object, 12, 0x00}, {bind_object, 13, 0x10},
    {bind_object, 14, 0x00}, {bind_object, 15, 0x38}, {bind_unit, 188, 0x00},
    {bind_unit, 189, 0x00},  {bind_unit, 190, 0x00},  {bind_unit, 191, 0x00},
    {bind_unit, 192, 0x00},  {bind_unit, 193, 0x15},  {bind_unit, 194, 0x00},
    {bind_unit, 195, 0x38},  {bind_object, 4, 0x00},  {bind_object, 5, 0x00},
    {bind_object, 6, 0x00},  {bind_object, 7, 0x00},  {bind_object, 12, 0x00},
    {bind_object, 13, 0x10}, {bind_object, 14, 0x00}, {bind_object, 15, 0x38},
    {bind_unit, 188, 0x00},  {bind_unit, 189, 0x18},  {bind_unit, 190, 0x00},
    {bind_unit, 191, 0x38},  {bind_unit, 192, 0x00},  {bind_unit, 193, 0x15},
    {bind_unit, 194, 0x00},  {bind_unit, 195, 0x38},  {bind_def, 669, 0x23},
    {bind_def, 671, 0x38},   {bind_object, 4, 0x00},  {bind_object, 5, 0x00},
    {bind_object, 6, 0x00},  {bind_object, 7, 0x00},  {bind_object, 12, 0x00},
    {bind_object, 13, 0x10}, {bind_object, 14, 0x00}, {bind_object, 15, 0x38},
    {bind_unit, 188, 0x00},  {bind_unit, 189, 0x18},  {bind_unit, 190, 0x00},
    {bind_unit, 191, 0x38},  {bind_unit, 192, 0x00},  {bind_unit, 193, 0x15},
    {bind_unit, 194, 0x00},  {bind_unit, 195, 0x38},  {bind_object, 4, 0x00},
    {bind_object, 5, 0x00},  {bind_object, 6, 0x00},  {bind_object, 7, 0x00},
    {bind_object, 12, 0x00}, {bind_object, 13, 0x10}, {bind_object, 14, 0x00},
    {bind_object, 15, 0x38}, {bind_unit, 188, 0x00},  {bind_unit, 189, 0x00},
    {bind_unit, 190, 0x00},  {bind_unit, 191, 0x00},  {bind_unit, 192, 0x00},
    {bind_unit, 193, 0x15},  {bind_unit, 194, 0x00},  {bind_unit, 195, 0x38},
    {bind_def, 330, 0x58},   {bind_def, 331, 0x6c},   {bind_def, 332, 0xaf},
    {bind_def, 333, 0x6b},   {bind_def, 672, 0x4b},   {bind_def, 673, 0x02},
    {bind_object, 4, 0x00},  {bind_object, 5, 0x00},  {bind_object, 6, 0x00},
    {bind_object, 7, 0x00},  {bind_object, 12, 0x00}, {bind_object, 13, 0x10},
    {bind_object, 14, 0x00}, {bind_object, 15, 0x38}, {bind_unit, 188, 0x00},
    {bind_unit, 189, 0x18},  {bind_unit, 190, 0x00},  {bind_unit, 191, 0x38},
    {bind_unit, 192, 0x00},  {bind_unit, 193, 0x15},  {bind_unit, 194, 0x00},
    {bind_unit, 195, 0x38},  {bind_def, 330, 0x46},   {bind_def, 331, 0x86},
    {bind_def, 332, 0xfa},   {bind_def, 333, 0x4c},   {bind_def, 669, 0x23},
    {bind_def, 671, 0x38},   {bind_def, 672, 0x72},   {bind_def, 673, 0x02},
    {bind_object, 4, 0x00},  {bind_object, 5, 0x00},  {bind_object, 6, 0x00},
    {bind_object, 7, 0x00},  {bind_object, 12, 0x00}, {bind_object, 13, 0x10},
    {bind_object, 14, 0x00}, {bind_object, 15, 0x38}, {bind_unit, 188, 0x00},
    {bind_unit, 189, 0x18},  {bind_unit, 190, 0x00},  {bind_unit, 191, 0x38},
    {bind_unit, 192, 0x00},  {bind_unit, 193, 0x15},  {bind_unit, 194, 0x00},
    {bind_unit, 195, 0x38},  {bind_def, 330, 0xd2},   {bind_def, 331, 0xef},
    {bind_def, 332, 0xa7},   {bind_def, 333, 0x76},   {bind_def, 672, 0xdc},
    {bind_def, 673, 0x08},   {bind_object, 4, 0x00},  {bind_object, 5, 0x00},
    {bind_object, 6, 0x00},  {bind_object, 7, 0x00},  {bind_object, 12, 0x00},
    {bind_object, 13, 0x10}, {bind_object, 14, 0x00}, {bind_object, 15, 0x38},
    {bind_unit, 188, 0x00},  {bind_unit, 189, 0x00},  {bind_unit, 190, 0x00},
    {bind_unit, 191, 0x00},  {bind_unit, 192, 0x00},  {bind_unit, 193, 0x15},
    {bind_unit, 194, 0x00},  {bind_unit, 195, 0x38},  {bind_def, 330, 0x1b},
    {bind_def, 331, 0xe4},   {bind_def, 332, 0x3d},   {bind_def, 333, 0x3a},
    {bind_def, 672, 0x5b},   {bind_def, 673, 0x06},   {bind_object, 4, 0x00},
    {bind_object, 5, 0x00},  {bind_object, 6, 0x00},  {bind_object, 7, 0x00},
    {bind_object, 12, 0x00}, {bind_object, 13, 0x10}, {bind_object, 14, 0x00},
    {bind_object, 15, 0x38}, {bind_unit, 188, 0x00},  {bind_unit, 189, 0x18},
    {bind_unit, 190, 0x00},  {bind_unit, 191, 0x38},  {bind_unit, 192, 0x00},
    {bind_unit, 193, 0x15},  {bind_unit, 194, 0x00},  {bind_unit, 195, 0x38},
    {bind_def, 330, 0xa2},   {bind_def, 331, 0x6d},   {bind_def, 332, 0xbe},
    {bind_def, 333, 0x53},   {bind_def, 669, 0x23},   {bind_def, 671, 0x38},
    {bind_def, 672, 0x93},   {bind_def, 673, 0x02},   {bind_object, 4, 0x00},
    {bind_object, 5, 0x00},  {bind_object, 6, 0x00},  {bind_object, 7, 0x00},
    {bind_object, 12, 0x00}, {bind_object, 13, 0x10}, {bind_object, 14, 0x00},
    {bind_object, 15, 0x38}, {bind_unit, 188, 0x00},  {bind_unit, 189, 0x18},
    {bind_unit, 190, 0x00},  {bind_unit, 191, 0x38},  {bind_unit, 192, 0x00},
    {bind_unit, 194, 0x00},  {bind_unit, 195, 0x38},  {bind_def, 330, 0x9b},
    {bind_def, 332, 0x66},   {bind_def, 333, 0x1b},   {bind_def, 672, 0xad},
    {bind_object, 4, 0x00},  {bind_object, 5, 0x00},  {bind_object, 6, 0x00},
    {bind_object, 7, 0x00},  {bind_object, 12, 0x00}, {bind_object, 13, 0x10},
    {bind_object, 14, 0x00}, {bind_object, 15, 0x38},
};

enum BindCalled : uint8_t {
    bind_calls_unlock,
    bind_calls_text,
    bind_calls_geometry,
    bind_calls_height,
    bind_calls_probe,
    bind_calls_close,
    bind_calls_load,
    bind_calls_allocate,
    bind_calls_title,
    bind_calls_attach,
    bind_calls_build,
    bind_calls_pieces,
    bind_calls_start,
    bind_calls_plain
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BindCall {
    BindCalled called{};
    uint8_t argument_count{};
    BindRef arguments[4]{};
    BindRef result{};
};

inline constexpr BindCall bind_calls[] = {
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_geometry, 1, {{bind_def, 32}}, {-1, 2995}},
    {bind_calls_height, 1, {{-1, 2995}}, {-1, 1353693281}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_load, 1, {{-2, 0}}, {-1, 0}},
    {bind_calls_plain, 2, {{-1, 2995}, {-1, 174}}, {bind_object, 0}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_geometry, 1, {{bind_def, 32}}, {-1, 1223}},
    {bind_calls_height, 1, {{-1, 1223}}, {-1, 617893174}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_load, 1, {{-2, 0}}, {bind_image, 0}},
    {bind_calls_allocate, 1, {{-1, 2664}}, {bind_owner, 0}},
    {bind_calls_title, 2, {{bind_owner, 0}, {bind_def, 32}}, {bind_owner, 0}},
    {bind_calls_attach, 2, {{bind_owner, 0}, {bind_image, 0}}, {-1, 0}},
    {bind_calls_build, 3, {{-1, 1223}, {bind_image, 0}, {bind_unit, 0}}, {bind_object, 0}},
    {bind_calls_pieces, 2, {{bind_owner, 0}, {bind_object, 0}}, {-1, 0}},
    {bind_calls_start, 4, {{bind_owner, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_geometry, 1, {{bind_def, 32}}, {-1, 549}},
    {bind_calls_height, 1, {{-1, 549}}, {-1, 1726983800}},
    {bind_calls_allocate, 1, {{-1, 2664}}, {bind_owner, 0}},
    {bind_calls_title, 2, {{bind_owner, 0}, {bind_def, 32}}, {bind_owner, 0}},
    {bind_calls_attach, 2, {{bind_owner, 0}, {bind_image, 0}}, {-1, 0}},
    {bind_calls_build, 3, {{-1, 549}, {bind_image, 0}, {bind_unit, 0}}, {bind_object, 0}},
    {bind_calls_pieces, 2, {{bind_owner, 0}, {bind_object, 0}}, {-1, 0}},
    {bind_calls_start, 4, {{bind_owner, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_text, 1, {{bind_def, 652}}, {-1, 0}},
    {bind_calls_geometry, 1, {{bind_def, 32}}, {-1, 26}},
    {bind_calls_height, 1, {{-1, 26}}, {-1, 401324110}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_load, 1, {{-2, 0}}, {-1, 0}},
    {bind_calls_plain, 2, {{-1, 26}, {-1, 183}}, {bind_object, 0}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_text, 1, {{bind_def, 652}}, {-1, 0}},
    {bind_calls_geometry, 1, {{bind_def, 32}}, {-1, 101}},
    {bind_calls_height, 1, {{-1, 101}}, {-1, 877018160}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_load, 1, {{-2, 0}}, {bind_image, 0}},
    {bind_calls_allocate, 1, {{-1, 2664}}, {bind_owner, 0}},
    {bind_calls_title, 2, {{bind_owner, 0}, {bind_def, 32}}, {bind_owner, 0}},
    {bind_calls_attach, 2, {{bind_owner, 0}, {bind_image, 0}}, {-1, 0}},
    {bind_calls_build, 3, {{-1, 101}, {bind_image, 0}, {bind_unit, 0}}, {bind_object, 0}},
    {bind_calls_pieces, 2, {{bind_owner, 0}, {bind_object, 0}}, {-1, 0}},
    {bind_calls_start, 4, {{bind_owner, 0}, {-1, 1}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_text, 1, {{bind_def, 652}}, {-1, 0}},
    {bind_calls_geometry, 1, {{bind_def, 32}}, {-1, 1856}},
    {bind_calls_height, 1, {{-1, 1856}}, {-1, 1356993748}},
    {bind_calls_allocate, 1, {{-1, 2664}}, {bind_owner, 0}},
    {bind_calls_title, 2, {{bind_owner, 0}, {bind_def, 32}}, {bind_owner, 0}},
    {bind_calls_attach, 2, {{bind_owner, 0}, {bind_image, 0}}, {-1, 0}},
    {bind_calls_build, 3, {{-1, 1856}, {bind_image, 0}, {bind_unit, 0}}, {bind_object, 0}},
    {bind_calls_pieces, 2, {{bind_owner, 0}, {bind_object, 0}}, {-1, 0}},
    {bind_calls_start, 4, {{bind_owner, 0}, {-1, 1}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_text, 1, {{bind_def, 652}}, {-1, 0}},
    {bind_calls_geometry, 1, {{bind_model_name, 0}}, {-1, 542}},
    {bind_calls_height, 1, {{-1, 542}}, {-1, 468536240}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_probe, 1, {{-2, 0}}, {-1, 0}},
    {bind_calls_load, 1, {{-2, 0}}, {-1, 0}},
    {bind_calls_plain, 2, {{-1, 542}, {-1, 179}}, {bind_object, 0}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_text, 1, {{bind_def, 652}}, {-1, 0}},
    {bind_calls_geometry, 1, {{bind_model_name, 0}}, {-1, 1298}},
    {bind_calls_height, 1, {{-1, 1298}}, {-1, 1487330264}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_probe, 1, {{-2, 0}}, {-1, 123}},
    {bind_calls_close, 1, {{-1, 123}}, {-1, 0}},
    {bind_calls_load, 1, {{-2, 0}}, {bind_image, 0}},
    {bind_calls_allocate, 1, {{-1, 2664}}, {bind_owner, 0}},
    {bind_calls_title, 2, {{bind_owner, 0}, {bind_def, 32}}, {bind_owner, 0}},
    {bind_calls_attach, 2, {{bind_owner, 0}, {bind_image, 0}}, {-1, 0}},
    {bind_calls_build, 3, {{-1, 1298}, {bind_image, 0}, {bind_unit, 0}}, {bind_object, 0}},
    {bind_calls_pieces, 2, {{bind_owner, 0}, {bind_object, 0}}, {-1, 0}},
    {bind_calls_start, 4, {{bind_owner, 0}, {-1, 4294967295}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_text, 1, {{bind_def, 652}}, {-1, 0}},
    {bind_calls_geometry, 1, {{bind_model_name, 0}}, {-1, 2734}},
    {bind_calls_height, 1, {{-1, 2734}}, {-1, 260399472}},
    {bind_calls_allocate, 1, {{-1, 2664}}, {bind_owner, 0}},
    {bind_calls_title, 2, {{bind_owner, 0}, {bind_def, 32}}, {bind_owner, 0}},
    {bind_calls_attach, 2, {{bind_owner, 0}, {bind_image, 0}}, {-1, 0}},
    {bind_calls_build, 3, {{-1, 2734}, {bind_image, 0}, {bind_unit, 0}}, {bind_object, 0}},
    {bind_calls_pieces, 2, {{bind_owner, 0}, {bind_object, 0}}, {-1, 0}},
    {bind_calls_start, 4, {{bind_owner, 0}, {-1, 4294967295}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_probe, 1, {{-2, 0}}, {-1, 123}},
    {bind_calls_close, 1, {{-1, 123}}, {-1, 0}},
    {bind_calls_load, 1, {{-2, 0}}, {-1, 0}},
    {bind_calls_plain, 2, {{-1, 2532}, {-1, 170}}, {bind_object, 0}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_probe, 1, {{-2, 0}}, {-1, 0}},
    {bind_calls_load, 1, {{-2, 0}}, {bind_image, 0}},
    {bind_calls_allocate, 1, {{-1, 2664}}, {bind_owner, 0}},
    {bind_calls_title, 2, {{bind_owner, 0}, {bind_def, 32}}, {bind_owner, 0}},
    {bind_calls_attach, 2, {{bind_owner, 0}, {bind_image, 0}}, {-1, 0}},
    {bind_calls_build, 3, {{-1, 1925}, {bind_image, 0}, {bind_unit, 0}}, {bind_object, 0}},
    {bind_calls_pieces, 2, {{bind_owner, 0}, {bind_object, 0}}, {-1, 0}},
    {bind_calls_start, 4, {{bind_owner, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {bind_calls_allocate, 1, {{-1, 2664}}, {bind_owner, 0}},
    {bind_calls_title, 2, {{bind_owner, 0}, {bind_def, 32}}, {bind_owner, 0}},
    {bind_calls_attach, 2, {{bind_owner, 0}, {bind_image, 0}}, {-1, 0}},
    {bind_calls_build, 3, {{-1, 471}, {bind_image, 0}, {bind_unit, 0}}, {bind_object, 0}},
    {bind_calls_pieces, 2, {{bind_owner, 0}, {bind_object, 0}}, {-1, 0}},
    {bind_calls_start, 4, {{bind_owner, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_load, 1, {{-2, 0}}, {-1, 0}},
    {bind_calls_plain, 2, {{-1, 574}, {-1, 175}}, {bind_object, 0}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_probe, 1, {{-2, 0}}, {-1, 123}},
    {bind_calls_close, 1, {{-1, 123}}, {-1, 0}},
    {bind_calls_load, 1, {{-2, 0}}, {bind_image, 0}},
    {bind_calls_allocate, 1, {{-1, 2664}}, {bind_owner, 0}},
    {bind_calls_title, 2, {{bind_owner, 0}, {bind_def, 32}}, {bind_owner, 0}},
    {bind_calls_attach, 2, {{bind_owner, 0}, {bind_image, 0}}, {-1, 0}},
    {bind_calls_build, 3, {{-1, 2382}, {bind_image, 0}, {bind_unit, 0}}, {bind_object, 0}},
    {bind_calls_pieces, 2, {{bind_owner, 0}, {bind_object, 0}}, {-1, 0}},
    {bind_calls_start, 4, {{bind_owner, 0}, {-1, 1}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {bind_calls_allocate, 1, {{-1, 2664}}, {bind_owner, 0}},
    {bind_calls_title, 2, {{bind_owner, 0}, {bind_def, 32}}, {bind_owner, 0}},
    {bind_calls_attach, 2, {{bind_owner, 0}, {bind_image, 0}}, {-1, 0}},
    {bind_calls_build, 3, {{-1, 2919}, {bind_image, 0}, {bind_unit, 0}}, {bind_object, 0}},
    {bind_calls_pieces, 2, {{bind_owner, 0}, {bind_object, 0}}, {-1, 0}},
    {bind_calls_start, 4, {{bind_owner, 0}, {-1, 1}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_probe, 1, {{-2, 0}}, {-1, 123}},
    {bind_calls_close, 1, {{-1, 123}}, {-1, 0}},
    {bind_calls_load, 1, {{-2, 0}}, {-1, 0}},
    {bind_calls_plain, 2, {{-1, 394}, {-1, 172}}, {bind_object, 0}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_load, 1, {{-2, 0}}, {bind_image, 0}},
    {bind_calls_allocate, 1, {{-1, 2664}}, {bind_owner, 0}},
    {bind_calls_title, 2, {{bind_owner, 0}, {bind_def, 32}}, {bind_owner, 0}},
    {bind_calls_attach, 2, {{bind_owner, 0}, {bind_image, 0}}, {-1, 0}},
    {bind_calls_build, 3, {{-1, 599}, {bind_image, 0}, {bind_unit, 0}}, {bind_object, 0}},
    {bind_calls_pieces, 2, {{bind_owner, 0}, {bind_object, 0}}, {-1, 0}},
    {bind_calls_start, 4, {{bind_owner, 0}, {-1, 4294967295}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {bind_calls_allocate, 1, {{-1, 2664}}, {bind_owner, 0}},
    {bind_calls_title, 2, {{bind_owner, 0}, {bind_def, 32}}, {bind_owner, 0}},
    {bind_calls_attach, 2, {{bind_owner, 0}, {bind_image, 0}}, {-1, 0}},
    {bind_calls_build, 3, {{-1, 1812}, {bind_image, 0}, {bind_unit, 0}}, {bind_object, 0}},
    {bind_calls_pieces, 2, {{bind_owner, 0}, {bind_object, 0}}, {-1, 0}},
    {bind_calls_start, 4, {{bind_owner, 0}, {-1, 4294967295}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_geometry, 1, {{bind_def, 32}}, {-1, 587}},
    {bind_calls_height, 1, {{-1, 587}}, {-1, 1806658648}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_probe, 1, {{-2, 0}}, {-1, 0}},
    {bind_calls_load, 1, {{-2, 0}}, {-1, 0}},
    {bind_calls_plain, 2, {{-1, 587}, {-1, 182}}, {bind_object, 0}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_geometry, 1, {{bind_def, 32}}, {-1, 626}},
    {bind_calls_height, 1, {{-1, 626}}, {-1, 1291486790}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_probe, 1, {{-2, 0}}, {-1, 123}},
    {bind_calls_close, 1, {{-1, 123}}, {-1, 0}},
    {bind_calls_load, 1, {{-2, 0}}, {bind_image, 0}},
    {bind_calls_allocate, 1, {{-1, 2664}}, {bind_owner, 0}},
    {bind_calls_title, 2, {{bind_owner, 0}, {bind_def, 32}}, {bind_owner, 0}},
    {bind_calls_attach, 2, {{bind_owner, 0}, {bind_image, 0}}, {-1, 0}},
    {bind_calls_build, 3, {{-1, 626}, {bind_image, 0}, {bind_unit, 0}}, {bind_object, 0}},
    {bind_calls_pieces, 2, {{bind_owner, 0}, {bind_object, 0}}, {-1, 0}},
    {bind_calls_start, 4, {{bind_owner, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_geometry, 1, {{bind_def, 32}}, {-1, 2268}},
    {bind_calls_height, 1, {{-1, 2268}}, {-1, 1990717394}},
    {bind_calls_allocate, 1, {{-1, 2664}}, {bind_owner, 0}},
    {bind_calls_title, 2, {{bind_owner, 0}, {bind_def, 32}}, {bind_owner, 0}},
    {bind_calls_attach, 2, {{bind_owner, 0}, {bind_image, 0}}, {-1, 0}},
    {bind_calls_build, 3, {{-1, 2268}, {bind_image, 0}, {bind_unit, 0}}, {bind_object, 0}},
    {bind_calls_pieces, 2, {{bind_owner, 0}, {bind_object, 0}}, {-1, 0}},
    {bind_calls_start, 4, {{bind_owner, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_text, 1, {{bind_def, 652}}, {-1, 0}},
    {bind_calls_geometry, 1, {{bind_def, 32}}, {-1, 1627}},
    {bind_calls_height, 1, {{-1, 1627}}, {-1, 977134619}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_probe, 1, {{-2, 0}}, {-1, 123}},
    {bind_calls_close, 1, {{-1, 123}}, {-1, 0}},
    {bind_calls_load, 1, {{-2, 0}}, {-1, 0}},
    {bind_calls_plain, 2, {{-1, 1627}, {-1, 183}}, {bind_object, 0}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_text, 1, {{bind_def, 652}}, {-1, 0}},
    {bind_calls_geometry, 1, {{bind_def, 32}}, {-1, 659}},
    {bind_calls_height, 1, {{-1, 659}}, {-1, 1404988834}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_probe, 1, {{-2, 0}}, {-1, 0}},
    {bind_calls_load, 1, {{-2, 0}}, {bind_image, 0}},
    {bind_calls_allocate, 1, {{-1, 2664}}, {bind_owner, 0}},
    {bind_calls_title, 2, {{bind_owner, 0}, {bind_def, 32}}, {bind_owner, 0}},
    {bind_calls_attach, 2, {{bind_owner, 0}, {bind_image, 0}}, {-1, 0}},
    {bind_calls_build, 3, {{-1, 659}, {bind_image, 0}, {bind_unit, 0}}, {bind_object, 0}},
    {bind_calls_pieces, 2, {{bind_owner, 0}, {bind_object, 0}}, {-1, 0}},
    {bind_calls_start, 4, {{bind_owner, 0}, {-1, 1}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {bind_calls_unlock, 0, {}, {-1, 0}},
    {bind_calls_text, 1, {{bind_def, 652}}, {-1, 0}},
    {bind_calls_geometry, 1, {{bind_def, 32}}, {-1, 173}},
    {bind_calls_height, 1, {{-1, 173}}, {-1, 459692187}},
    {bind_calls_allocate, 1, {{-1, 2664}}, {bind_owner, 0}},
    {bind_calls_title, 2, {{bind_owner, 0}, {bind_def, 32}}, {bind_owner, 0}},
    {bind_calls_attach, 2, {{bind_owner, 0}, {bind_image, 0}}, {-1, 0}},
    {bind_calls_build, 3, {{-1, 173}, {bind_image, 0}, {bind_unit, 0}}, {bind_object, 0}},
    {bind_calls_pieces, 2, {{bind_owner, 0}, {bind_object, 0}}, {-1, 0}},
    {bind_calls_start, 4, {{bind_owner, 0}, {-1, 1}, {-1, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases tkyhknjhkv.
constexpr Paths paths[] = {
    {"ARAKING", "", "scripts\\ARAKING.COB"},
    {"TARNECRO", "", "scripts\\TARNECRO.COB"},
    {"foo.ext", "", ""},
    {"Q", "", "scripts\\Q.COB"},
    {"vErLiege", "", "scripts\\vErLiege.COB"},
    {"1234567890123456789012345678901", "", ""},
    {"Dragon", "scripts-Mod\\TARNECRO.COB", "scripts\\TARNECRO.COB"},
    {"Dragon", "scripts-Mod\\foo.COB", "scripts-Mod\\foo.COB"},
    {"Dragon", "", ""},
    {"", "scripts-Mod\\vErLiege.COB", "scripts-Mod\\vErLiege.COB"},
    {"",
     "scripts-Mod\\1234567890123456789012345678901.COB",
     "scripts\\1234567890123456789012345678901.COB"},
    {"", "", ""},
    {"", "", "scripts\\foo.COB"},
    {"", "scripts-Mod\\Q.COB", "scripts-Mod\\Q.COB"},
    {"", "", ""},
    {"",
     "scripts-Mod\\1234567890123456789012345678901.COB",
     "scripts-Mod\\1234567890123456789012345678901.COB"},
    {"", "", "scripts\\ARAKING.COB"},
    {"", "", ""},
    {"Q", "scripts-Mod\\Q.COB", "scripts\\Q.COB"},
    {"vErLiege", "scripts-Mod\\vErLiege.COB", "scripts-Mod\\vErLiege.COB"},
    {"1234567890123456789012345678901", "", ""},
    {"ARAKING", "scripts-Mod\\ARAKING.COB", "scripts-Mod\\ARAKING.COB"},
    {"TARNECRO", "scripts-Mod\\TARNECRO.COB", "scripts\\TARNECRO.COB"},
    {"foo.ext", "", ""},
};

// Reference cases, generated: set gsxpzzhnwg, 6 cases. Do not edit by hand.
enum BindObjectRefBuffer : int8_t { bind_object_ref_machine };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BindObjectRefRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BindObjectRefCase {
    const char* name{};
    BindObjectRefRef owner{};
    uint32_t object{};
    uint32_t machine_object{};
    /// Index into bind_object_ref_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BindObjectRefCase bind_object_ref_cases[] = {
    {"case 0", {bind_object_ref_machine, 0}, 0u, 4294967295u, 0, 4},
    {"case 1", {bind_object_ref_machine, 0}, 12u, 12u, 4, 0},
    {"seed 151215 case 0", {bind_object_ref_machine, 0}, 432u, 199u, 4, 2},
    {"seed 151215 case 1", {bind_object_ref_machine, 0}, 8u, 2512837828u, 6, 4},
    {"seed 151215 case 2", {bind_object_ref_machine, 0}, 4294967161u, 4294966893u, 10, 2},
    {"seed 151215 case 3", {bind_object_ref_machine, 0}, 98322506u, 3544181809u, 12, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BindObjectRefChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BindObjectRefChange bind_object_ref_changes[] = {
    {bind_object_ref_machine, 2660, 0x00},
    {bind_object_ref_machine, 2661, 0x00},
    {bind_object_ref_machine, 2662, 0x00},
    {bind_object_ref_machine, 2663, 0x00},
    {bind_object_ref_machine, 2660, 0xb0},
    {bind_object_ref_machine, 2661, 0x01},
    {bind_object_ref_machine, 2660, 0x08},
    {bind_object_ref_machine, 2661, 0x00},
    {bind_object_ref_machine, 2662, 0x00},
    {bind_object_ref_machine, 2663, 0x00},
    {bind_object_ref_machine, 2660, 0x79},
    {bind_object_ref_machine, 2661, 0xff},
    {bind_object_ref_machine, 2660, 0x4a},
    {bind_object_ref_machine, 2661, 0x48},
    {bind_object_ref_machine, 2662, 0xdc},
    {bind_object_ref_machine, 2663, 0x05},
};
// End of reference cases gsxpzzhnwg.

/// Applies the recorded object link bytes, including a clear and an unchanged link.
void check_object_links() {
    for (const auto& row : bind_object_ref_cases) {
        OA_CHECK(row.owner.buffer == bind_object_ref_machine);
        UnitScriptSlot slot;
        slot.object = row.machine_object;
        std::array<uint8_t, 4> expected{};
        oa::base::bytes::store_le32(expected.data(), row.machine_object);
        for (const auto& change :
             std::span(bind_object_ref_changes).subspan(row.first_change, row.change_count)) {
            OA_CHECK(change.buffer == row.owner.buffer);
            expected.at(change.offset - 2660) = change.value;
        }
        pieces::cob_bind_script_object(slot, row.object);
        OA_CHECK(slot.object == oa::base::bytes::load_le32(expected.data()));
    }
}

/// Both functions set a different piece's flag and then sleep for one second.
using File = std::array<uint8_t, 144>;

File script_file(const BindCase& row) {
    File bytes{};
    const uint32_t words[] = {6,          row.image_count,
                              2,          10,
                              1,          0,
                              92,         100,
                              108,        52,
                              116,        0,
                              0,          0x10009000,
                              0,          0x10021001,
                              1000,       0x10013000,
                              0x10009000, 1,
                              0x10021001, 1000,
                              0x10013000, 0,
                              5,          116,
                              123,        130,
                              135};
    for (std::size_t i = 0; i < std::size(words); ++i)
        oa::base::bytes::store_le32(bytes.data() + i * 4, words[i]);
    OA_CHECK(row.image_table.buffer == bind_table);
    std::memcpy(bytes.data() + 116, row.table_first.buffer == bind_create ? "Create" : "create", 7);
    std::memcpy(
        bytes.data() + 123, row.table_second.buffer == bind_create ? "Create" : "create", 7
    );
    std::memcpy(bytes.data() + 130, "base\0arm", 9);
    return bytes;
}

/// Consumes calls in order. Script construction and dispatch use the running machine.
struct Placement {
    const BindCase& row;
    const Paths& path;
    std::span<const BindCall> calls;
    File file;
    test::RestingPieces host{};
    KingdomsUnit units[4]{};
    KingdomsUnitDef defs[4]{};
    KingdomsModelObject objects[2]{};
    cob::CobProgram images[4]{};
    UnitScriptSlot slots[4]{};
    const char* names[3]{nullptr, nullptr, "Create"};
    KingdomsUnit& unit;
    KingdomsUnitDef& def;
    UnitScriptSlot& slot;
    KingdomsModelObject& object = objects[1];
    int64_t started = 4294967295LL;
    bool rejected{};

    Placement(const BindCase& input, const Paths& expected)
        : row(input), path(expected),
          calls(std::span(bind_calls).subspan(row.first_call, row.call_count)),
          file(script_file(row)), unit(units[row.unit_slot]), def(defs[row.def_id]),
          slot(slots[row.unit_slot]) {
        OA_CHECK(row.target.buffer == bind_unit && row.unit_definition.buffer == bind_def);
        unit.slot_index = row.unit_slot;
        unit.def = row.def_id;
        unit.script = row.unit_script;
        unit.script_machine = row.unit_model;
        def.id = row.def_id;
        def.side = row.def_side;
        def.extent_or_model = row.def_height;
        def.object_name = row.def_name.buffer == bind_model_name ? 1 : 0;
        std::memcpy(def.unitname, row.name, std::strlen(row.name) + 1);
        def.model = row.def_model;
        if (row.def_image.buffer == bind_image) {
            auto loaded = program::cob_load_script_blob(file);
            OA_CHECK(loaded.ok());
            if (loaded.ok())
                images[row.def_id] = std::move(*loaded.value);
            def.script = row.def_id + 1u;
        }
        object.draw_count = row.object_draws;
        object.unit = row.object_unit;
    }

    const BindCall& next(BindCalled expected) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return bind_calls[0];
        const auto& call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == expected);
        return call;
    }

    static Placement& get(void* p) { return *static_cast<Placement*>(p); }

    static std::string_view object_name(void* p, const KingdomsUnitDef& definition) {
        auto& self = get(p);
        const auto& text = self.next(bind_calls_text);
        OA_CHECK(&definition == &self.def && text.arguments[0].buffer == bind_def);
        OA_CHECK(text.arguments[0].offset == 652);
        return self.row.model_name_first ? "Dragon" : "";
    }

    static oa_ref32 geometry(void* p, std::string_view key) {
        auto& self = get(p);
        const auto& load = self.next(bind_calls_geometry);
        OA_CHECK(key == self.path.geometry);
        const auto source = load.arguments[0];
        OA_CHECK(
            (source.buffer == bind_model_name && source.offset == 0) ||
            (source.buffer == bind_def && source.offset == 32)
        );
        return static_cast<oa_ref32>(load.result.offset);
    }

    static int32_t height(void* p, oa_ref32 root) {
        auto& self = get(p);
        const auto& call = self.next(bind_calls_height);
        OA_CHECK(root == call.arguments[0].offset && root == self.def.model);
        return static_cast<int32_t>(call.result.offset);
    }

    static bool exists(void* p, const char* candidate) {
        auto& self = get(p);
        const auto& probe = self.next(bind_calls_probe);
        OA_CHECK(probe.arguments[0].buffer == -2 && self.path.probe == candidate);
        if (probe.result.offset == 0)
            return false;
        OA_CHECK(self.next(bind_calls_close).arguments[0].offset == probe.result.offset);
        return true;
    }

    static std::span<const uint8_t> read(void* p, const char* filename) {
        auto& self = get(p);
        const auto& call = self.next(bind_calls_load);
        OA_CHECK(call.arguments[0].buffer == -2 && self.path.load == filename);
        if (call.result.buffer == bind_image)
            return self.file;
        if (self.rejected) {
            self.file[0] = 7;
            return self.file;
        }
        return {};
    }

    static oa_ref32 plain(void* p, oa_ref32 root, oa_ref32 palette) {
        auto& self = get(p);
        const auto& call = self.next(bind_calls_plain);
        OA_CHECK(call.arguments[0].offset == root && call.arguments[1].offset == palette);
        OA_CHECK(self.unit.script == 0 && call.result.buffer == bind_object);
        return 2;
    }

    static void set_flag(void* p, uint32_t piece, int32_t on) {
        auto& self = get(p);
        OA_CHECK(self.started == 4294967295LL && on == 1);
        OA_CHECK(self.unit.script_machine == 2 && self.slot.object == 2);
        OA_CHECK(self.object.unit == self.row.unit_slot + 1u);
        OA_CHECK(self.object.draw_count == self.row.object_draws);
        self.started = piece;
    }

    static UnitScriptHost machine_host(void* p, KingdomsUnit& placed) {
        auto& self = get(p);
        OA_CHECK(&placed == &self.unit && placed.script == self.row.unit_script);
        const auto& allocation = self.next(bind_calls_allocate);
        OA_CHECK(allocation.arguments[0].offset == 2664 && allocation.result.buffer == bind_owner);
        return {self.host, {.context = p, .set_piece_flag = set_flag}};
    }

    static oa_ref32
    build(void* p, oa_ref32 root, const cob::CobProgram& image, KingdomsUnit& placed) {
        auto& self = get(p);
        const auto& title = self.next(bind_calls_title);
        OA_CHECK(title.arguments[0].buffer == bind_owner && title.arguments[1].buffer == bind_def);
        OA_CHECK(title.arguments[1].offset == 32 && title.result.buffer == bind_owner);
        OA_CHECK(self.slot.owner.has_value());
        const auto& owner = self.slot.owner.value();
        OA_CHECK(owner.title == self.row.name && owner.title.data() == self.slot.title);
        const auto& attach = self.next(bind_calls_attach);
        OA_CHECK(
            attach.arguments[0].buffer == bind_owner &&
            attach.arguments[1].buffer == self.row.owner_image.buffer
        );
        OA_CHECK(owner.machine.program().code.data() == image.code.data());
        OA_CHECK(!owner.machine.program_error() && owner.machine.active_count() == 0);
        OA_CHECK(
            placed.script == self.row.unit_slot + 1u && placed.script_machine == self.row.unit_model
        );
        OA_CHECK(
            self.def.script == self.row.def_id + 1u && &image == &self.images[self.row.def_id]
        );
        const auto& call = self.next(bind_calls_build);
        OA_CHECK(root == call.arguments[0].offset && call.arguments[1].buffer == bind_image);
        OA_CHECK(call.arguments[2].buffer == bind_unit && &placed == &self.unit);
        OA_CHECK(call.result.buffer == bind_object);
        self.object.unit = placed.slot_index + 1u;
        return 2;
    }

    void check_start() {
        const auto& pieces_call = next(bind_calls_pieces);
        OA_CHECK(
            pieces_call.arguments[0].buffer == bind_owner &&
            pieces_call.arguments[1].buffer == bind_object
        );
        OA_CHECK(slot.object == 2);
        const auto& start = next(bind_calls_start);
        OA_CHECK(start.arguments[0].buffer == bind_owner && start.arguments[1].offset == started);
        OA_CHECK(start.arguments[2].offset == 0 && start.arguments[3].offset == 1);
        const auto& machine = slot.owner.value().machine;
        if (start.arguments[1].offset == 4294967295LL) {
            OA_CHECK(machine.active_count() == 0);
        } else {
            OA_CHECK(machine.active_count() == 1);
            OA_CHECK(machine.context(0).state == vm::ContextState::sleeping);
            OA_CHECK(machine.context(0).sleep_remaining == 30);
            OA_CHECK(machine.context(0).stack_pointer == -1);
        }
    }

    UnitScripts bindings() {
        return {
            defs,
            images,
            slots,
            objects,
            row.table_first.buffer == bind_create ? std::span(names).first(2)
                                                  : std::span<const char*>(names),
            row.variant ? "Mod" : nullptr,
            30,
            {this,
             [](void* p) { get(p).next(bind_calls_unlock); },
             object_name,
             geometry,
             height,
             exists,
             read,
             machine_host,
             plain,
             build}
        };
    }

    void check() {
        auto want_unit = unit;
        auto want_def = def;
        auto want_object = object;
        if (row.def_image.buffer == bind_image)
            want_def.script = row.links_image;
        for (const auto& change :
             std::span(bind_changes).subspan(row.first_change, row.change_count)) {
            if (change.buffer == bind_unit)
                reinterpret_cast<uint8_t*>(&want_unit)[change.offset] = change.value;
            else if (change.buffer == bind_def)
                reinterpret_cast<uint8_t*>(&want_def)[change.offset] = change.value;
            else {
                OA_CHECK(change.buffer == bind_object);
                reinterpret_cast<uint8_t*>(&want_object)[change.offset] = change.value;
            }
        }
        auto scripts = bindings();
        sim::core::units::UnitEnv env{};
        env.units = units;
        env.unit_count = 4;
        env.defs = defs;
        env.def_count = 4;
        env.calls.context = &scripts;
        env.calls.bind_script = [](void* p, KingdomsUnit& placed) {
            sim_bind_unit_script(*static_cast<UnitScripts*>(p), placed);
        };
        env.calls.bind_script(env.calls.context, env.units[row.unit_slot]);
        if (want_unit.script == row.links_owner) {
            check_start();
            want_unit.script = row.unit_slot + 1u;
        } else {
            OA_CHECK(want_unit.script == 0 && !slot.owner);
        }
        OA_CHECK(calls.empty());
        OA_CHECK(
            want_unit.script_machine == row.links_object && want_object.unit == row.links_unit
        );
        want_unit.script_machine = 2;
        want_object.unit = row.unit_slot + 1u;
        if (want_def.script == row.links_image)
            want_def.script = row.def_id + 1u;
        OA_CHECK(std::memcmp(&unit, &want_unit, sizeof unit) == 0);
        OA_CHECK(std::memcmp(&def, &want_def, sizeof def) == 0);
        OA_CHECK(std::memcmp(&object, &want_object, sizeof object) == 0);
    }
};

#ifndef _WIN32
/// Exercises the first missing entry of each bounded store.
void check_bounds() {
    test::expect_abort(
        [] {
            Placement p(bind_cases[1], paths[1]);
            auto storage = p.bindings();
            storage.definitions = storage.definitions.first(p.row.def_id);
            sim_bind_unit_script(storage, p.unit);
        },
        "unit definition"
    );
    test::expect_abort(
        [] {
            Placement p(bind_cases[10], paths[10]);
            auto storage = p.bindings();
            storage.images = {};
            sim_bind_unit_script(storage, p.unit);
        },
        "unit script images"
    );
    test::expect_abort(
        [] {
            Placement p(bind_cases[2], paths[2]);
            auto storage = p.bindings();
            storage.images = storage.images.first(p.row.def_id);
            sim_bind_unit_script(storage, p.unit);
        },
        "unit script images"
    );
    test::expect_abort(
        [] {
            Placement p(bind_cases[1], paths[1]);
            auto storage = p.bindings();
            storage.images = storage.images.first(p.row.def_id);
            sim_bind_unit_script(storage, p.unit);
        },
        "unit script images"
    );
    test::expect_abort(
        [] {
            Placement p(bind_cases[1], paths[1]);
            auto storage = p.bindings();
            storage.slots = storage.slots.first(p.row.unit_slot);
            sim_bind_unit_script(storage, p.unit);
        },
        "unit script slots"
    );
    test::expect_abort(
        [] {
            Placement p(bind_cases[0], paths[0]);
            auto storage = p.bindings();
            storage.objects = storage.objects.first(1);
            sim_bind_unit_script(storage, p.unit);
        },
        "unit model objects"
    );
    test::expect_abort(
        [] {
            Placement p(bind_cases[1], paths[1]);
            auto storage = p.bindings();
            storage.names = storage.names.first(1);
            sim_bind_unit_script(storage, p.unit);
        },
        "unit script names"
    );
    test::expect_abort(
        [] {
            Placement p(bind_cases[1], paths[1]);
            auto storage = p.bindings();
            storage.hooks.build_object = nullptr;
            sim_bind_unit_script(storage, p.unit);
        },
        "render_build_unit_object_state"
    );
}
#endif

} // namespace

int main() {
    OA_CHECK(script_path_bytes == 256 && script_title_bytes == 33);
#ifndef _WIN32
    check_bounds();
#endif
    check_object_links();
    static_assert(std::size(paths) == std::size(bind_cases));
    for (std::size_t i = 0; i < std::size(bind_cases); ++i)
        Placement(bind_cases[i], paths[i]).check();
    Placement refused(bind_cases[0], paths[0]);
    refused.rejected = true;
    refused.check();
    return oa::test::check_exit_status();
}
