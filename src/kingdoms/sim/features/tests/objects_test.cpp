// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match terrain, object placement and removal.
#include "oa/kingdoms/sim/features/objects.hpp"

#include "oa/test/check.hpp"

#include "limits.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::features;

// Reference cases, generated: set sqwtxzxjqh, 9 cases. Do not edit by hand.
enum LocateBuffer : int8_t {
    locate_game,
    locate_plots,
    locate_defs,
    locate_point,
    locate_cell,
    locate_size
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LocateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LocateCase {
    const char* name{};
    LocateRef position{};
    LocateRef anchor{};
    LocateRef extent{};
    int32_t game_width{};
    int32_t game_height{};
    LocateRef game_defs{};
    LocateRef game_plots{};
    uint16_t plots_index{};
    uint16_t plots_continuation{};
    uint16_t plots_back{};
    uint8_t plots_h5{};
    uint8_t plots_h6{};
    uint8_t plots_h9{};
    uint8_t plots_h10{};
    uint16_t defs_sx{};
    uint16_t defs_sz{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    uint32_t cell_tile{};
    LocateRef match{};
    uint16_t result{};
    /// Index into locate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr LocateCase locate_cases[] = {
    {"direct",
     {locate_point, 0},
     {locate_cell, 0},
     {locate_size, 0},
     4,
     4,
     {locate_defs, 0},
     {locate_plots, 0},
     1u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     3u,
     7u,
     1048831,
     -7,
     1049810,
     9911u,
     {locate_game, 0},
     1u,
     0,
     7},
    {"continuation",
     {locate_point, 0},
     {locate_cell, 0},
     {locate_size, 0},
     4,
     4,
     {locate_defs, 0},
     {locate_plots, 0},
     1u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     3u,
     7u,
     2097407,
     -7,
     2098386,
     9911u,
     {locate_game, 0},
     1u,
     7,
     7},
    {"no outputs",
     {locate_point, 0},
     {-1, 0},
     {-1, 0},
     4,
     4,
     {locate_defs, 0},
     {locate_plots, 0},
     1u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     3u,
     7u,
     2097407,
     -7,
     2098386,
     9911u,
     {locate_game, 0},
     1u,
     14,
     0},
    {"cell only",
     {locate_point, 0},
     {locate_cell, 0},
     {-1, 0},
     4,
     4,
     {locate_defs, 0},
     {locate_plots, 0},
     1u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     3u,
     7u,
     1048831,
     -7,
     1049810,
     9911u,
     {locate_game, 0},
     1u,
     14,
     3},
    {"size only",
     {locate_point, 0},
     {-1, 0},
     {locate_size, 0},
     4,
     4,
     {locate_defs, 0},
     {locate_plots, 0},
     1u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     3u,
     7u,
     1048831,
     -7,
     1049810,
     9911u,
     {locate_game, 0},
     1u,
     17,
     4},
    {"reserved",
     {locate_point, 0},
     {locate_cell, 0},
     {locate_size, 0},
     4,
     4,
     {locate_defs, 0},
     {locate_plots, 0},
     65530u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     3u,
     7u,
     2097407,
     -7,
     2098386,
     9911u,
     {locate_game, 0},
     65535u,
     21,
     0},
    {"outside",
     {locate_point, 0},
     {locate_cell, 0},
     {locate_size, 0},
     4,
     4,
     {locate_defs, 0},
     {locate_plots, 0},
     1u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     3u,
     7u,
     -1048321,
     -7,
     1049810,
     9911u,
     {locate_game, 0},
     65535u,
     21,
     0},
    {"empty",
     {locate_point, 0},
     {locate_cell, 0},
     {locate_size, 0},
     4,
     4,
     {locate_defs, 0},
     {locate_plots, 0},
     65535u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     3u,
     7u,
     1048831,
     -7,
     1049810,
     9911u,
     {locate_game, 0},
     65535u,
     21,
     0},
    {"second continuation",
     {locate_point, 0},
     {locate_cell, 0},
     {locate_size, 0},
     4,
     4,
     {locate_defs, 0},
     {locate_plots, 0},
     65534u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     3u,
     7u,
     2097407,
     -7,
     2098386,
     9911u,
     {locate_game, 0},
     65535u,
     21,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LocateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LocateChange locate_changes[] = {
    {locate_cell, 0, 0x01}, {locate_cell, 1, 0x00}, {locate_cell, 2, 0x01}, {locate_size, 0, 0x03},
    {locate_size, 1, 0x00}, {locate_size, 2, 0x07}, {locate_size, 3, 0x00}, {locate_cell, 0, 0x01},
    {locate_cell, 1, 0x00}, {locate_cell, 2, 0x01}, {locate_size, 0, 0x03}, {locate_size, 1, 0x00},
    {locate_size, 2, 0x07}, {locate_size, 3, 0x00}, {locate_cell, 0, 0x01}, {locate_cell, 1, 0x00},
    {locate_cell, 2, 0x01}, {locate_size, 0, 0x03}, {locate_size, 1, 0x00}, {locate_size, 2, 0x07},
    {locate_size, 3, 0x00},
};

// End of reference cases sqwtxzxjqh.
// Reference cases, generated: set kmykmjnpvt, 5 cases. Do not edit by hand.
enum CentreBuffer : int8_t { centre_game, centre_plots, centre_defs, centre_cell, centre_point };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CentreRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CentreCase {
    const char* name{};
    CentreRef out{};
    CentreRef anchor{};
    CentreRef definition{};
    int32_t game_width{};
    int32_t game_height{};
    CentreRef game_defs{};
    CentreRef game_plots{};
    uint16_t plots_index{};
    uint16_t plots_continuation{};
    uint16_t plots_back{};
    uint8_t plots_h5{};
    uint8_t plots_h6{};
    uint8_t plots_h9{};
    uint8_t plots_h10{};
    uint16_t defs_sx{};
    uint16_t defs_sz{};
    uint32_t cell_tile{};
    CentreRef match{};
    CentreRef result{};
    /// Index into centre_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr CentreCase centre_cases[] = {
    {"even",
     {centre_point, 0},
     {centre_cell, 0},
     {centre_defs, 320},
     4,
     4,
     {centre_defs, 0},
     {centre_plots, 0},
     1u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     2u,
     2u,
     65537u,
     {centre_game, 0},
     {centre_point, 0},
     0,
     12},
    {"odd",
     {centre_point, 0},
     {centre_cell, 0},
     {centre_defs, 320},
     4,
     4,
     {centre_defs, 0},
     {centre_plots, 0},
     1u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     1u,
     1u,
     65537u,
     {centre_game, 0},
     {centre_point, 0},
     12,
     12},
    {"edge",
     {centre_point, 0},
     {centre_cell, 0},
     {centre_defs, 320},
     4,
     4,
     {centre_defs, 0},
     {centre_plots, 0},
     1u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     2u,
     1u,
     65538u,
     {centre_game, 0},
     {centre_point, 0},
     24,
     12},
    {"negative",
     {centre_point, 0},
     {centre_cell, 0},
     {centre_defs, 320},
     4,
     4,
     {centre_defs, 0},
     {centre_plots, 0},
     1u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     0u,
     0u,
     65535u,
     {centre_game, 0},
     {centre_point, 0},
     36,
     12},
    {"signed size",
     {centre_point, 0},
     {centre_cell, 0},
     {centre_defs, 320},
     4,
     4,
     {centre_defs, 0},
     {centre_plots, 0},
     1u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65535u,
     2u,
     65537u,
     {centre_game, 0},
     {centre_point, 0},
     48,
     12},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CentreChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CentreChange centre_changes[] = {
    {centre_point, 0, 0x00}, {centre_point, 1, 0x00},  {centre_point, 2, 0x20},
    {centre_point, 3, 0x00}, {centre_point, 4, 0x00},  {centre_point, 5, 0x00},
    {centre_point, 6, 0xc9}, {centre_point, 7, 0x00},  {centre_point, 8, 0x00},
    {centre_point, 9, 0x00}, {centre_point, 10, 0x20}, {centre_point, 11, 0x00},
    {centre_point, 0, 0x00}, {centre_point, 1, 0x00},  {centre_point, 2, 0x18},
    {centre_point, 3, 0x00}, {centre_point, 4, 0x00},  {centre_point, 5, 0x00},
    {centre_point, 6, 0x4e}, {centre_point, 7, 0x00},  {centre_point, 8, 0x00},
    {centre_point, 9, 0x00}, {centre_point, 10, 0x18}, {centre_point, 11, 0x00},
    {centre_point, 0, 0x00}, {centre_point, 1, 0x00},  {centre_point, 2, 0x30},
    {centre_point, 3, 0x00}, {centre_point, 4, 0x00},  {centre_point, 5, 0x00},
    {centre_point, 6, 0xff}, {centre_point, 7, 0xff},  {centre_point, 8, 0x00},
    {centre_point, 9, 0x00}, {centre_point, 10, 0x18}, {centre_point, 11, 0x00},
    {centre_point, 0, 0x00}, {centre_point, 1, 0x00},  {centre_point, 2, 0xf0},
    {centre_point, 3, 0xff}, {centre_point, 4, 0x00},  {centre_point, 5, 0x00},
    {centre_point, 6, 0xff}, {centre_point, 7, 0xff},  {centre_point, 8, 0x00},
    {centre_point, 9, 0x00}, {centre_point, 10, 0x00}, {centre_point, 11, 0x00},
    {centre_point, 0, 0x00}, {centre_point, 1, 0x00},  {centre_point, 2, 0x08},
    {centre_point, 3, 0x00}, {centre_point, 4, 0x00},  {centre_point, 5, 0x00},
    {centre_point, 6, 0x19}, {centre_point, 7, 0x00},  {centre_point, 8, 0x00},
    {centre_point, 9, 0x00}, {centre_point, 10, 0x20}, {centre_point, 11, 0x00},
};

// End of reference cases kmykmjnpvt.
// Reference cases, generated: set xwjvnvxrhs, 4 cases. Do not edit by hand.
enum TakeBuffer : int8_t { take_game, take_anims };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TakeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TakeCase {
    const char* name{};
    TakeRef game_anims{};
    int32_t game_active{};
    int32_t game_settled{};
    int32_t game_free{};
    uint32_t anims_deep{};
    uint32_t anims_owner{};
    uint32_t anims_attachment{};
    uint32_t anims_last{};
    uint32_t anims_first{};
    uint32_t anims_second{};
    uint32_t anims_third{};
    uint32_t anims_model{};
    TakeRef anims_effect{};
    uint8_t anims_allow{};
    TakeRef match{};
    int32_t result{};
    /// Index into take_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr TakeCase take_cases[] = {
    {"empty",
     {take_anims, 0},
     0,
     -1,
     -1,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 87},
     255u,
     {take_game, 0},
     2048,
     0,
     0},
    {"chain",
     {take_anims, 0},
     0,
     -1,
     1,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 87},
     255u,
     {take_game, 0},
     1,
     0,
     28},
    {"last",
     {take_anims, 0},
     -1,
     -1,
     1,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294967295u,
     131071u,
     45u,
     {-1, 87},
     121u,
     {take_game, 0},
     1,
     28,
     29},
    {"clear",
     {take_anims, 0},
     0,
     -1,
     1,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 87},
     0u,
     {take_game, 0},
     1,
     57,
     27},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TakeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr TakeChange take_changes[] = {
    {take_game, 106108, 0x01}, {take_game, 106116, 0x02}, {take_anims, 2, 0x01},
    {take_anims, 3, 0x00},     {take_anims, 96, 0x00},    {take_anims, 100, 0x00},
    {take_anims, 142, 0x00},   {take_anims, 143, 0x00},   {take_anims, 152, 0x00},
    {take_anims, 156, 0x00},   {take_anims, 157, 0x00},   {take_anims, 158, 0x00},
    {take_anims, 159, 0x00},   {take_anims, 160, 0x00},   {take_anims, 161, 0x00},
    {take_anims, 162, 0x00},   {take_anims, 163, 0x00},   {take_anims, 173, 0x00},
    {take_anims, 174, 0x00},   {take_anims, 175, 0x00},   {take_anims, 176, 0x00},
    {take_anims, 185, 0x00},   {take_anims, 186, 0x00},   {take_anims, 187, 0x00},
    {take_anims, 188, 0x00},   {take_anims, 189, 0x8c},   {take_anims, 194, 0xff},
    {take_anims, 195, 0xff},   {take_game, 106108, 0x01}, {take_game, 106109, 0x00},
    {take_game, 106110, 0x00}, {take_game, 106111, 0x00}, {take_game, 106116, 0xff},
    {take_game, 106117, 0xff}, {take_game, 106118, 0xff}, {take_game, 106119, 0xff},
    {take_anims, 100, 0x00},   {take_anims, 142, 0x00},   {take_anims, 143, 0x00},
    {take_anims, 152, 0x00},   {take_anims, 156, 0x00},   {take_anims, 157, 0x00},
    {take_anims, 158, 0x00},   {take_anims, 159, 0x00},   {take_anims, 160, 0x00},
    {take_anims, 161, 0x00},   {take_anims, 162, 0x00},   {take_anims, 163, 0x00},
    {take_anims, 173, 0x00},   {take_anims, 174, 0x00},   {take_anims, 175, 0x00},
    {take_anims, 176, 0x00},   {take_anims, 185, 0x00},   {take_anims, 186, 0x00},
    {take_anims, 187, 0x00},   {take_anims, 188, 0x00},   {take_anims, 189, 0x08},
    {take_game, 106108, 0x01}, {take_game, 106116, 0x02}, {take_anims, 2, 0x01},
    {take_anims, 3, 0x00},     {take_anims, 96, 0x00},    {take_anims, 100, 0x00},
    {take_anims, 142, 0x00},   {take_anims, 143, 0x00},   {take_anims, 152, 0x00},
    {take_anims, 156, 0x00},   {take_anims, 157, 0x00},   {take_anims, 158, 0x00},
    {take_anims, 159, 0x00},   {take_anims, 160, 0x00},   {take_anims, 161, 0x00},
    {take_anims, 162, 0x00},   {take_anims, 163, 0x00},   {take_anims, 173, 0x00},
    {take_anims, 174, 0x00},   {take_anims, 175, 0x00},   {take_anims, 176, 0x00},
    {take_anims, 185, 0x00},   {take_anims, 186, 0x00},   {take_anims, 187, 0x00},
    {take_anims, 188, 0x00},   {take_anims, 194, 0xff},   {take_anims, 195, 0xff},
};

// End of reference cases xwjvnvxrhs.
// Reference cases, generated: set xvqwqkppqg, 10 cases. Do not edit by hand.
enum RemoveBuffer : int8_t {
    remove_game,
    remove_plots,
    remove_defs,
    remove_anims,
    remove_sites,
    remove_object,
    remove_table
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RemoveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RemoveCase {
    const char* name{};
    RemoveRef target{};
    uint32_t force{};
    RemoveRef game_anims{};
    int32_t game_active{};
    int32_t game_settled{};
    int32_t game_free{};
    uint32_t game_unit{};
    int32_t game_width{};
    int32_t game_height{};
    RemoveRef game_defs{};
    RemoveRef game_plots{};
    uint16_t plots_beyond_x{};
    uint16_t plots_beyond_z{};
    uint16_t plots_east_marks{};
    uint16_t plots_tile{};
    uint16_t plots_slot{};
    uint16_t plots_marks{};
    uint16_t plots_east{};
    uint16_t plots_south{};
    uint16_t plots_far{};
    uint16_t plots_back{};
    uint8_t plots_h5{};
    uint8_t plots_h6{};
    uint8_t plots_h9{};
    uint8_t plots_h10{};
    uint32_t defs_old_size{};
    uint32_t defs_old_flags{};
    uint16_t defs_sx{};
    uint16_t defs_sz{};
    uint32_t defs_model{};
    uint32_t defs_palette{};
    /// Bit pattern.
    uint32_t defs_sacred{};
    uint8_t defs_height{};
    uint32_t defs_flags{};
    uint32_t anims_deep{};
    uint32_t anims_owner{};
    uint32_t anims_attachment{};
    uint32_t anims_last{};
    uint32_t anims_first{};
    uint32_t anims_second{};
    uint32_t anims_third{};
    uint32_t anims_model{};
    RemoveRef anims_effect{};
    uint8_t anims_allow{};
    uint32_t sites_site0{};
    uint32_t sites_site1{};
    uint32_t sites_site2{};
    RemoveRef object_table{};
    RemoveRef match{};
    RemoveRef begin{};
    RemoveRef end{};
    RemoveRef limit{};
    int32_t result{};
    /// Index into remove_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into remove_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RemoveCase remove_cases[] = {
    {"empty",
     {remove_plots, 70},
     0u,
     {remove_anims, 0},
     1,
     -1,
     0,
     21u,
     4,
     4,
     {remove_defs, 0},
     {remove_plots, 0},
     65535u,
     65535u,
     63351u,
     65535u,
     1u,
     64206u,
     65534u,
     0u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     2u,
     2u,
     59u,
     72u,
     0x00000000u,
     221u,
     0u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     {-1, 0},
     {remove_game, 0},
     {remove_sites, 0},
     {remove_sites, 303},
     {remove_sites, 404},
     0,
     0,
     0,
     0,
     0},
    {"marker",
     {remove_plots, 70},
     0u,
     {remove_anims, 0},
     1,
     -1,
     0,
     21u,
     4,
     4,
     {remove_defs, 0},
     {remove_plots, 0},
     65535u,
     65535u,
     63351u,
     65530u,
     1u,
     64206u,
     65534u,
     0u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     2u,
     2u,
     59u,
     72u,
     0x00000000u,
     221u,
     0u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     {-1, 0},
     {remove_game, 0},
     {remove_sites, 0},
     {remove_sites, 303},
     {remove_sites, 404},
     0,
     0,
     0,
     0,
     0},
    {"protected",
     {remove_plots, 70},
     0u,
     {remove_anims, 0},
     1,
     -1,
     0,
     21u,
     4,
     4,
     {remove_defs, 0},
     {remove_plots, 0},
     65535u,
     65535u,
     63351u,
     1u,
     1u,
     64206u,
     65534u,
     0u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     2u,
     2u,
     59u,
     72u,
     0x00000000u,
     221u,
     256u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     {-1, 0},
     {remove_game, 0},
     {remove_sites, 0},
     {remove_sites, 303},
     {remove_sites, 404},
     0,
     0,
     0,
     0,
     0},
    {"forced",
     {remove_plots, 70},
     2u,
     {remove_anims, 0},
     1,
     -1,
     0,
     21u,
     4,
     4,
     {remove_defs, 0},
     {remove_plots, 0},
     65535u,
     65535u,
     63351u,
     1u,
     1u,
     64206u,
     65534u,
     0u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     2u,
     2u,
     59u,
     72u,
     0x00000000u,
     221u,
     256u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     {-1, 0},
     {remove_game, 0},
     {remove_sites, 0},
     {remove_sites, 303},
     {remove_sites, 404},
     1,
     0,
     14,
     0,
     2},
    {"retire repeated",
     {remove_plots, 140},
     0u,
     {remove_anims, 0},
     1,
     -1,
     0,
     21u,
     4,
     4,
     {remove_defs, 0},
     {remove_plots, 0},
     65535u,
     65535u,
     63351u,
     1u,
     1u,
     64206u,
     65534u,
     0u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     2u,
     2u,
     59u,
     72u,
     0xbf000000u,
     221u,
     0u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     {-1, 0},
     {remove_game, 0},
     {remove_sites, 0},
     {remove_sites, 303},
     {remove_sites, 404},
     1,
     14,
     16,
     2,
     2},
    {"no slot",
     {remove_plots, 70},
     0u,
     {remove_anims, 0},
     1,
     -1,
     0,
     21u,
     4,
     4,
     {remove_defs, 0},
     {remove_plots, 0},
     65535u,
     65535u,
     63351u,
     1u,
     1u,
     17u,
     65534u,
     0u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     2u,
     2u,
     59u,
     72u,
     0x00000000u,
     221u,
     0u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     {-1, 0},
     {remove_game, 0},
     {remove_sites, 0},
     {remove_sites, 303},
     {remove_sites, 404},
     1,
     30,
     5,
     4,
     1},
    {"picture slot",
     {remove_plots, 70},
     0u,
     {remove_anims, 0},
     1,
     -1,
     0,
     21u,
     4,
     4,
     {remove_defs, 0},
     {remove_plots, 0},
     65535u,
     65535u,
     63351u,
     1u,
     1u,
     64206u,
     65534u,
     0u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     2u,
     2u,
     59u,
     72u,
     0x00000000u,
     221u,
     1u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     {-1, 0},
     {remove_game, 0},
     {remove_sites, 0},
     {remove_sites, 303},
     {remove_sites, 404},
     1,
     35,
     13,
     5,
     1},
    {"effect",
     {remove_plots, 70},
     0u,
     {remove_anims, 0},
     1,
     -1,
     0,
     21u,
     4,
     4,
     {remove_defs, 0},
     {remove_plots, 0},
     65535u,
     65535u,
     63351u,
     1u,
     1u,
     64206u,
     65534u,
     0u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     2u,
     2u,
     59u,
     72u,
     0x00000000u,
     221u,
     0u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {remove_object, 0},
     255u,
     65537u,
     65538u,
     65537u,
     {remove_table, 0},
     {remove_game, 0},
     {remove_sites, 0},
     {remove_sites, 303},
     {remove_sites, 404},
     1,
     48,
     14,
     6,
     3},
    {"deep slot",
     {remove_plots, 70},
     0u,
     {remove_anims, 0},
     257,
     -1,
     0,
     21u,
     4,
     4,
     {remove_defs, 0},
     {remove_plots, 0},
     65535u,
     65535u,
     63351u,
     1u,
     257u,
     64206u,
     65534u,
     0u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     2u,
     2u,
     59u,
     72u,
     0x00000000u,
     221u,
     0u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     {-1, 0},
     {remove_game, 0},
     {remove_sites, 0},
     {remove_sites, 303},
     {remove_sites, 404},
     1,
     62,
     17,
     9,
     2},
    {"neighbouring continuations",
     {remove_plots, 70},
     0u,
     {remove_anims, 0},
     1,
     -1,
     0,
     21u,
     4,
     4,
     {remove_defs, 0},
     {remove_plots, 0},
     65534u,
     65534u,
     63351u,
     1u,
     1u,
     64206u,
     65534u,
     65534u,
     65534u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     2u,
     2u,
     59u,
     72u,
     0x00000000u,
     221u,
     0u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     {-1, 0},
     {remove_game, 0},
     {remove_sites, 0},
     {remove_sites, 303},
     {remove_sites, 404},
     1,
     79,
     16,
     11,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RemoveChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RemoveChange remove_changes[] = {
    {remove_game, 106108, 0x02}, {remove_game, 106116, 0x01}, {remove_plots, 78, 0xff},
    {remove_plots, 79, 0xff},    {remove_plots, 83, 0xf2},    {remove_plots, 92, 0xff},
    {remove_plots, 148, 0xff},   {remove_plots, 153, 0xf7},   {remove_anims, 2, 0x01},
    {remove_anims, 3, 0x00},     {remove_anims, 96, 0x00},    {remove_anims, 100, 0x00},
    {remove_anims, 194, 0xff},   {remove_anims, 195, 0xff},   {remove_game, 106108, 0x02},
    {remove_game, 106116, 0x01}, {remove_plots, 78, 0xff},    {remove_plots, 79, 0xff},
    {remove_plots, 83, 0xf2},    {remove_plots, 92, 0xff},    {remove_plots, 148, 0xff},
    {remove_plots, 153, 0xf7},   {remove_anims, 2, 0x01},     {remove_anims, 3, 0x00},
    {remove_anims, 96, 0x00},    {remove_anims, 100, 0x00},   {remove_anims, 194, 0xff},
    {remove_anims, 195, 0xff},   {remove_sites, 0, 0x00},     {remove_sites, 202, 0x00},
    {remove_plots, 78, 0xff},    {remove_plots, 79, 0xff},    {remove_plots, 92, 0xff},
    {remove_plots, 148, 0xff},   {remove_plots, 153, 0xf7},   {remove_game, 106108, 0x02},
    {remove_game, 106116, 0x01}, {remove_plots, 78, 0xff},    {remove_plots, 79, 0xff},
    {remove_plots, 83, 0xf2},    {remove_plots, 92, 0xff},    {remove_plots, 148, 0xff},
    {remove_plots, 153, 0xf7},   {remove_anims, 2, 0x01},     {remove_anims, 3, 0x00},
    {remove_anims, 96, 0x00},    {remove_anims, 194, 0xff},   {remove_anims, 195, 0xff},
    {remove_game, 106108, 0x02}, {remove_game, 106116, 0x01}, {remove_plots, 78, 0xff},
    {remove_plots, 79, 0xff},    {remove_plots, 83, 0xf2},    {remove_plots, 92, 0xff},
    {remove_plots, 148, 0xff},   {remove_plots, 153, 0xf7},   {remove_anims, 2, 0x01},
    {remove_anims, 3, 0x00},     {remove_anims, 96, 0x00},    {remove_anims, 100, 0x00},
    {remove_anims, 194, 0xff},   {remove_anims, 195, 0xff},   {remove_game, 106108, 0xff},
    {remove_game, 106109, 0xff}, {remove_game, 106110, 0xff}, {remove_game, 106111, 0xff},
    {remove_game, 106116, 0x01}, {remove_game, 106117, 0x01}, {remove_plots, 78, 0xff},
    {remove_plots, 79, 0xff},    {remove_plots, 83, 0xf2},    {remove_plots, 92, 0xff},
    {remove_plots, 148, 0xff},   {remove_plots, 153, 0xf7},   {remove_anims, 2, 0x01},
    {remove_anims, 3, 0x01},     {remove_anims, 24672, 0x00}, {remove_anims, 24673, 0x00},
    {remove_anims, 24676, 0x00}, {remove_game, 106108, 0x02}, {remove_game, 106116, 0x01},
    {remove_plots, 78, 0xff},    {remove_plots, 79, 0xff},    {remove_plots, 83, 0xf2},
    {remove_plots, 92, 0xff},    {remove_plots, 134, 0xff},   {remove_plots, 139, 0xf7},
    {remove_plots, 148, 0xff},   {remove_plots, 153, 0xf7},   {remove_anims, 2, 0x01},
    {remove_anims, 3, 0x00},     {remove_anims, 96, 0x00},    {remove_anims, 100, 0x00},
    {remove_anims, 194, 0xff},   {remove_anims, 195, 0xff},
};

enum RemoveCalled : uint8_t { remove_calls_stamp, remove_calls_release, remove_calls_destroy };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RemoveCall {
    RemoveCalled called{};
    uint8_t argument_count{};
    RemoveRef arguments[2]{};
    RemoveRef result{};
};

inline constexpr RemoveCall remove_calls[] = {
    {remove_calls_release, 1, {{-1, 45}}, {-1, 0}},
    {remove_calls_stamp, 2, {{-1, 65537}, {-1, 131074}}, {-1, 0}},
    {remove_calls_release, 1, {{-1, 45}}, {-1, 0}},
    {remove_calls_stamp, 2, {{-1, 65537}, {-1, 131074}}, {-1, 0}},
    {remove_calls_stamp, 2, {{-1, 65537}, {-1, 131074}}, {-1, 0}},
    {remove_calls_stamp, 2, {{-1, 65537}, {-1, 131074}}, {-1, 0}},
    {remove_calls_release, 1, {{-1, 45}}, {-1, 0}},
    {remove_calls_destroy, 2, {{remove_object, 0}, {-1, 1}}, {-1, 0}},
    {remove_calls_stamp, 2, {{-1, 65537}, {-1, 131074}}, {-1, 0}},
    {remove_calls_release, 1, {{-1, 92}}, {-1, 0}},
    {remove_calls_stamp, 2, {{-1, 65537}, {-1, 131074}}, {-1, 0}},
    {remove_calls_release, 1, {{-1, 45}}, {-1, 0}},
    {remove_calls_stamp, 2, {{-1, 65537}, {-1, 131074}}, {-1, 0}},
};

// End of reference cases xvqwqkppqg.
// Reference cases, generated: set mhsmjvyygx, 16 cases. Do not edit by hand.
enum PlaceBuffer : int8_t {
    place_game,
    place_plots,
    place_defs,
    place_anims,
    place_sites,
    place_point,
    place_angles,
    place_model,
    place_bounds
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlaceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PlaceCase {
    const char* name{};
    PlaceRef target{};
    uint16_t index{};
    PlaceRef position{};
    PlaceRef rotation{};
    uint8_t metal{};
    PlaceRef game_anims{};
    int32_t game_active{};
    int32_t game_settled{};
    int32_t game_free{};
    uint32_t game_unit{};
    int32_t game_width{};
    int32_t game_height{};
    PlaceRef game_defs{};
    PlaceRef game_plots{};
    uint16_t plots_beyond_x{};
    uint16_t plots_beyond_z{};
    uint16_t plots_east_marks{};
    uint16_t plots_tile{};
    uint16_t plots_slot{};
    uint16_t plots_marks{};
    uint16_t plots_east{};
    uint16_t plots_south{};
    uint16_t plots_far{};
    uint16_t plots_back{};
    uint8_t plots_h5{};
    uint8_t plots_h6{};
    uint8_t plots_h9{};
    uint8_t plots_h10{};
    uint32_t defs_old_size{};
    uint32_t defs_old_flags{};
    uint16_t defs_sx{};
    uint16_t defs_sz{};
    uint32_t defs_model{};
    uint32_t defs_palette{};
    /// Bit pattern.
    uint32_t defs_sacred{};
    uint8_t defs_height{};
    uint32_t defs_flags{};
    uint32_t anims_deep{};
    uint32_t anims_owner{};
    uint32_t anims_attachment{};
    uint32_t anims_last{};
    uint32_t anims_first{};
    uint32_t anims_second{};
    uint32_t anims_third{};
    uint32_t anims_model{};
    PlaceRef anims_effect{};
    uint8_t anims_allow{};
    uint32_t sites_site0{};
    uint32_t sites_site1{};
    uint32_t sites_site2{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    int16_t angles_xy{};
    int16_t angles_xz{};
    int16_t angles_yz{};
    PlaceRef match{};
    PlaceRef begin{};
    PlaceRef end{};
    PlaceRef limit{};
    PlaceRef result{};
    /// Index into place_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into place_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PlaceCase place_cases[] = {
    {"none",
     {place_plots, 70},
     65535u,
     {-1, 0},
     {-1, 0},
     17u,
     {place_anims, 0},
     0,
     -1,
     1,
     21u,
     4,
     4,
     {place_defs, 0},
     {place_plots, 0},
     65535u,
     65535u,
     63351u,
     65535u,
     13124u,
     64205u,
     65535u,
     65535u,
     65535u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     2u,
     2u,
     59u,
     72u,
     0x00000000u,
     221u,
     1u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     -938886,
     71,
     339,
     -712,
     198,
     -1,
     {place_game, 0},
     {place_sites, 0},
     {place_sites, 303},
     {place_sites, 404},
     {-1, 0},
     0,
     0,
     0,
     0},
    {"marker",
     {place_plots, 70},
     65532u,
     {-1, 0},
     {-1, 0},
     17u,
     {place_anims, 0},
     0,
     -1,
     1,
     21u,
     4,
     4,
     {place_defs, 0},
     {place_plots, 0},
     65535u,
     65535u,
     63351u,
     65535u,
     13124u,
     64205u,
     65535u,
     65535u,
     65535u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     2u,
     2u,
     59u,
     72u,
     0x00000000u,
     221u,
     1u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     -938886,
     71,
     339,
     -712,
     198,
     -1,
     {place_game, 0},
     {place_sites, 0},
     {place_sites, 303},
     {place_sites, 404},
     {-1, 0},
     0,
     1,
     0,
     0},
    {"right edge",
     {place_plots, 98},
     1u,
     {-1, 0},
     {-1, 0},
     17u,
     {place_anims, 0},
     0,
     -1,
     1,
     21u,
     4,
     4,
     {place_defs, 0},
     {place_plots, 0},
     65535u,
     65535u,
     63351u,
     65535u,
     13124u,
     64205u,
     65535u,
     65535u,
     65535u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     2u,
     2u,
     59u,
     72u,
     0x00000000u,
     221u,
     1u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     -938886,
     71,
     339,
     -712,
     198,
     -1,
     {place_game, 0},
     {place_sites, 0},
     {place_sites, 303},
     {place_sites, 404},
     {-1, 0},
     1,
     0,
     0,
     0},
    {"bottom edge",
     {place_plots, 182},
     1u,
     {-1, 0},
     {-1, 0},
     17u,
     {place_anims, 0},
     0,
     -1,
     1,
     21u,
     4,
     4,
     {place_defs, 0},
     {place_plots, 0},
     65535u,
     65535u,
     63351u,
     65535u,
     13124u,
     64205u,
     65535u,
     65535u,
     65535u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     2u,
     2u,
     59u,
     72u,
     0x00000000u,
     221u,
     1u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     -938886,
     71,
     339,
     -712,
     198,
     -1,
     {place_game, 0},
     {place_sites, 0},
     {place_sites, 303},
     {place_sites, 404},
     {-1, 0},
     1,
     0,
     0,
     0},
    {"earlier clear",
     {place_plots, 70},
     1u,
     {-1, 0},
     {-1, 0},
     17u,
     {place_anims, 0},
     0,
     -1,
     1,
     21u,
     4,
     4,
     {place_defs, 0},
     {place_plots, 0},
     65535u,
     65535u,
     63351u,
     0u,
     13124u,
     62157u,
     1u,
     65535u,
     65535u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     2u,
     2u,
     59u,
     72u,
     0x00000000u,
     221u,
     257u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     -938886,
     71,
     339,
     -712,
     198,
     -1,
     {place_game, 0},
     {place_sites, 0},
     {place_sites, 303},
     {place_sites, 404},
     {-1, 0},
     1,
     2,
     0,
     1},
    {"full after clear",
     {place_plots, 70},
     1u,
     {-1, 0},
     {-1, 0},
     17u,
     {place_anims, 0},
     0,
     -1,
     -1,
     21u,
     4,
     4,
     {place_defs, 0},
     {place_plots, 0},
     65535u,
     65535u,
     63351u,
     0u,
     13124u,
     62157u,
     65535u,
     65535u,
     65535u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     2u,
     2u,
     59u,
     72u,
     0x00000000u,
     221u,
     0u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     -938886,
     71,
     339,
     -712,
     198,
     -1,
     {place_game, 0},
     {place_sites, 0},
     {place_sites, 303},
     {place_sites, 404},
     {-1, 0},
     3,
     2,
     1,
     1},
    {"picture",
     {place_plots, 70},
     1u,
     {-1, 0},
     {-1, 0},
     17u,
     {place_anims, 0},
     0,
     -1,
     1,
     21u,
     4,
     4,
     {place_defs, 0},
     {place_plots, 0},
     65535u,
     65535u,
     63351u,
     0u,
     13124u,
     62157u,
     65535u,
     65535u,
     65535u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     2u,
     2u,
     59u,
     72u,
     0x00000000u,
     221u,
     1u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     -938886,
     71,
     339,
     -712,
     198,
     -1,
     {place_game, 0},
     {place_sites, 0},
     {place_sites, 303},
     {place_sites, 404},
     {-1, 0},
     5,
     13,
     2,
     2},
    {"sacred",
     {place_plots, 70},
     1u,
     {-1, 0},
     {-1, 0},
     17u,
     {place_anims, 0},
     0,
     -1,
     1,
     21u,
     4,
     4,
     {place_defs, 0},
     {place_plots, 0},
     65535u,
     65535u,
     63351u,
     65535u,
     13124u,
     64205u,
     65535u,
     65535u,
     65535u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     2u,
     2u,
     59u,
     72u,
     0x3f000000u,
     221u,
     1u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     -938886,
     71,
     339,
     -712,
     198,
     -1,
     {place_game, 0},
     {place_sites, 0},
     {place_sites, 303},
     {place_sites, 404},
     {-1, 0},
     18,
     116,
     4,
     1},
    {"unordered",
     {place_plots, 70},
     1u,
     {-1, 0},
     {-1, 0},
     17u,
     {place_anims, 0},
     0,
     -1,
     1,
     21u,
     4,
     4,
     {place_defs, 0},
     {place_plots, 0},
     65535u,
     65535u,
     63351u,
     65535u,
     13124u,
     64205u,
     65535u,
     65535u,
     65535u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     2u,
     2u,
     59u,
     72u,
     0x7fc00000u,
     221u,
     1u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     -938886,
     71,
     339,
     -712,
     198,
     -1,
     {place_game, 0},
     {place_sites, 0},
     {place_sites, 303},
     {place_sites, 404},
     {-1, 0},
     134,
     15,
     5,
     1},
    {"model",
     {place_plots, 70},
     1u,
     {-1, 0},
     {-1, 0},
     17u,
     {place_anims, 0},
     0,
     -1,
     1,
     21u,
     4,
     4,
     {place_defs, 0},
     {place_plots, 0},
     65535u,
     65535u,
     63351u,
     65535u,
     13124u,
     64205u,
     65535u,
     65535u,
     65535u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     1u,
     2u,
     59u,
     72u,
     0x00000000u,
     221u,
     0u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     -938886,
     71,
     339,
     -712,
     198,
     -1,
     {place_game, 0},
     {place_sites, 0},
     {place_sites, 303},
     {place_sites, 404},
     {place_anims, 96},
     149,
     68,
     6,
     4},
    {"explicit model",
     {place_plots, 70},
     1u,
     {place_point, 0},
     {place_angles, 0},
     17u,
     {place_anims, 0},
     0,
     -1,
     1,
     21u,
     4,
     4,
     {place_defs, 0},
     {place_plots, 0},
     65535u,
     65535u,
     63351u,
     65535u,
     13124u,
     64205u,
     65535u,
     65535u,
     65535u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     2u,
     2u,
     59u,
     72u,
     0x00000000u,
     221u,
     6208u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     -938886,
     71,
     339,
     -712,
     198,
     -1,
     {place_game, 0},
     {place_sites, 0},
     {place_sites, 303},
     {place_sites, 404},
     {place_anims, 96},
     217,
     73,
     10,
     4},
    {"zero width",
     {place_plots, 70},
     1u,
     {-1, 0},
     {-1, 0},
     17u,
     {place_anims, 0},
     0,
     -1,
     1,
     21u,
     4,
     4,
     {place_defs, 0},
     {place_plots, 0},
     65535u,
     65535u,
     63351u,
     65535u,
     13124u,
     64205u,
     65535u,
     65535u,
     65535u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     0u,
     1u,
     59u,
     72u,
     0x00000000u,
     221u,
     2048u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     -938886,
     71,
     339,
     -712,
     198,
     -1,
     {place_game, 0},
     {place_sites, 0},
     {place_sites, 303},
     {place_sites, 404},
     {place_anims, 96},
     290,
     64,
     14,
     4},
    {"one square",
     {place_plots, 70},
     1u,
     {-1, 0},
     {-1, 0},
     17u,
     {place_anims, 0},
     0,
     -1,
     1,
     21u,
     4,
     4,
     {place_defs, 0},
     {place_plots, 0},
     65535u,
     65535u,
     63351u,
     65535u,
     13124u,
     64205u,
     65535u,
     65535u,
     65535u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     1u,
     1u,
     59u,
     72u,
     0x00000000u,
     221u,
     64u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     -938886,
     71,
     339,
     -712,
     198,
     -1,
     {place_game, 0},
     {place_sites, 0},
     {place_sites, 303},
     {place_sites, 404},
     {place_anims, 96},
     354,
     64,
     18,
     4},
    {"large",
     {place_plots, 70},
     1u,
     {-1, 0},
     {-1, 0},
     17u,
     {place_anims, 0},
     0,
     -1,
     1,
     21u,
     4,
     4,
     {place_defs, 0},
     {place_plots, 0},
     65535u,
     65535u,
     63351u,
     65535u,
     13124u,
     64205u,
     65535u,
     65535u,
     65535u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     3u,
     2u,
     59u,
     72u,
     0x00000000u,
     221u,
     4096u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     -938886,
     71,
     339,
     -712,
     198,
     -1,
     {place_game, 0},
     {place_sites, 0},
     {place_sites, 303},
     {place_sites, 404},
     {place_anims, 96},
     418,
     81,
     22,
     4},
    {"deep slot",
     {place_plots, 70},
     1u,
     {-1, 0},
     {-1, 0},
     17u,
     {place_anims, 0},
     0,
     -1,
     257,
     21u,
     4,
     4,
     {place_defs, 0},
     {place_plots, 0},
     65535u,
     65535u,
     63351u,
     65535u,
     13124u,
     64205u,
     65535u,
     65535u,
     65535u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     2u,
     2u,
     59u,
     72u,
     0x00000000u,
     221u,
     0u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     -938886,
     71,
     339,
     -712,
     198,
     -1,
     {place_game, 0},
     {place_sites, 0},
     {place_sites, 303},
     {place_sites, 404},
     {place_anims, 24672},
     499,
     76,
     26,
     4},
    {"neighbouring markers",
     {place_plots, 70},
     1u,
     {-1, 0},
     {-1, 0},
     17u,
     {place_anims, 0},
     0,
     -1,
     1,
     21u,
     4,
     4,
     {place_defs, 0},
     {place_plots, 0},
     65530u,
     65530u,
     63351u,
     65535u,
     13124u,
     64205u,
     65535u,
     65535u,
     65535u,
     257u,
     29u,
     33u,
     51u,
     201u,
     65537u,
     1u,
     2u,
     2u,
     59u,
     72u,
     0x00000000u,
     221u,
     1u,
     4294967295u,
     92u,
     0u,
     4294967295u,
     4294967295u,
     4294901762u,
     131071u,
     45u,
     {-1, 0},
     255u,
     65537u,
     65538u,
     65537u,
     -938886,
     71,
     339,
     -712,
     198,
     -1,
     {place_game, 0},
     {place_sites, 0},
     {place_sites, 303},
     {place_sites, 404},
     {-1, 0},
     575,
     15,
     30,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PlaceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PlaceChange place_changes[] = {
    {place_plots, 78, 0xfc},    {place_plots, 78, 0xff},    {place_plots, 79, 0xff},
    {place_plots, 78, 0xff},    {place_plots, 79, 0xff},    {place_plots, 77, 0x11},
    {place_plots, 78, 0x01},    {place_plots, 80, 0x00},    {place_plots, 81, 0x00},
    {place_plots, 92, 0xfe},    {place_plots, 94, 0x00},    {place_plots, 95, 0x01},
    {place_plots, 134, 0xfe},   {place_plots, 136, 0x01},   {place_plots, 137, 0x00},
    {place_plots, 139, 0xf7},   {place_plots, 148, 0xfe},   {place_plots, 153, 0xf7},
    {place_plots, 77, 0x11},    {place_plots, 78, 0x01},    {place_plots, 79, 0x00},
    {place_plots, 80, 0x00},    {place_plots, 81, 0x00},    {place_plots, 83, 0xf2},
    {place_plots, 92, 0xfe},    {place_plots, 94, 0x00},    {place_plots, 95, 0x01},
    {place_plots, 134, 0xfe},   {place_plots, 136, 0x01},   {place_plots, 137, 0x00},
    {place_plots, 139, 0xf7},   {place_plots, 148, 0xfe},   {place_plots, 153, 0xf7},
    {place_sites, 303, 0x01},   {place_sites, 304, 0x01},   {place_sites, 305, 0x00},
    {place_sites, 306, 0x01},   {place_sites, 307, 0x00},   {place_sites, 308, 0xff},
    {place_sites, 309, 0xff},   {place_sites, 310, 0xff},   {place_sites, 311, 0xff},
    {place_sites, 312, 0xff},   {place_sites, 313, 0xff},   {place_sites, 314, 0xff},
    {place_sites, 315, 0xff},   {place_sites, 316, 0xff},   {place_sites, 317, 0xff},
    {place_sites, 318, 0xff},   {place_sites, 319, 0xff},   {place_sites, 320, 0xff},
    {place_sites, 321, 0xff},   {place_sites, 322, 0xff},   {place_sites, 323, 0xff},
    {place_sites, 324, 0xff},   {place_sites, 325, 0xff},   {place_sites, 326, 0xff},
    {place_sites, 327, 0xff},   {place_sites, 328, 0xff},   {place_sites, 329, 0xff},
    {place_sites, 330, 0xff},   {place_sites, 331, 0xff},   {place_sites, 332, 0xff},
    {place_sites, 333, 0xff},   {place_sites, 334, 0xff},   {place_sites, 335, 0xff},
    {place_sites, 336, 0xff},   {place_sites, 337, 0xff},   {place_sites, 338, 0xff},
    {place_sites, 339, 0xff},   {place_sites, 340, 0xff},   {place_sites, 341, 0xff},
    {place_sites, 342, 0xff},   {place_sites, 343, 0xff},   {place_sites, 344, 0xff},
    {place_sites, 345, 0xff},   {place_sites, 346, 0xff},   {place_sites, 347, 0xff},
    {place_sites, 348, 0xff},   {place_sites, 349, 0xff},   {place_sites, 350, 0xff},
    {place_sites, 351, 0xff},   {place_sites, 352, 0xff},   {place_sites, 353, 0xff},
    {place_sites, 354, 0xff},   {place_sites, 355, 0xff},   {place_sites, 356, 0xff},
    {place_sites, 357, 0xff},   {place_sites, 358, 0xff},   {place_sites, 359, 0xff},
    {place_sites, 360, 0xff},   {place_sites, 361, 0xff},   {place_sites, 362, 0xff},
    {place_sites, 363, 0xff},   {place_sites, 364, 0xff},   {place_sites, 365, 0xff},
    {place_sites, 366, 0xff},   {place_sites, 367, 0xff},   {place_sites, 368, 0xff},
    {place_sites, 369, 0xff},   {place_sites, 370, 0xff},   {place_sites, 371, 0xff},
    {place_sites, 372, 0xff},   {place_sites, 373, 0xff},   {place_sites, 374, 0xff},
    {place_sites, 375, 0xff},   {place_sites, 376, 0xff},   {place_sites, 377, 0xff},
    {place_sites, 378, 0xff},   {place_sites, 379, 0xff},   {place_sites, 380, 0xff},
    {place_sites, 381, 0xff},   {place_sites, 382, 0xff},   {place_sites, 383, 0xff},
    {place_sites, 384, 0xff},   {place_sites, 385, 0xff},   {place_sites, 386, 0xff},
    {place_sites, 387, 0xff},   {place_sites, 388, 0xff},   {place_sites, 389, 0xff},
    {place_sites, 390, 0xff},   {place_sites, 391, 0xff},   {place_sites, 392, 0xff},
    {place_sites, 393, 0xff},   {place_sites, 394, 0xff},   {place_sites, 395, 0xff},
    {place_sites, 396, 0xff},   {place_sites, 397, 0xff},   {place_sites, 398, 0xff},
    {place_sites, 399, 0xff},   {place_sites, 400, 0xff},   {place_sites, 401, 0xff},
    {place_sites, 402, 0xff},   {place_sites, 403, 0xff},   {place_plots, 77, 0x11},
    {place_plots, 78, 0x01},    {place_plots, 79, 0x00},    {place_plots, 80, 0x00},
    {place_plots, 81, 0x00},    {place_plots, 83, 0xf2},    {place_plots, 92, 0xfe},
    {place_plots, 94, 0x00},    {place_plots, 95, 0x01},    {place_plots, 134, 0xfe},
    {place_plots, 136, 0x01},   {place_plots, 137, 0x00},   {place_plots, 139, 0xf7},
    {place_plots, 148, 0xfe},   {place_plots, 153, 0xf7},   {place_game, 106108, 0x01},
    {place_game, 106116, 0x02}, {place_plots, 77, 0x11},    {place_plots, 78, 0x01},
    {place_plots, 79, 0x00},    {place_plots, 80, 0x01},    {place_plots, 81, 0x00},
    {place_plots, 134, 0xfe},   {place_plots, 136, 0x01},   {place_plots, 137, 0x00},
    {place_plots, 139, 0xf7},   {place_anims, 2, 0x01},     {place_anims, 3, 0x00},
    {place_anims, 96, 0x00},    {place_anims, 100, 0x00},   {place_anims, 101, 0x79},
    {place_anims, 102, 0x02},   {place_anims, 103, 0x38},   {place_anims, 104, 0x00},
    {place_anims, 105, 0x00},   {place_anims, 106, 0x18},   {place_anims, 107, 0x00},
    {place_anims, 108, 0x00},   {place_anims, 109, 0x00},   {place_anims, 110, 0x7e},
    {place_anims, 111, 0x00},   {place_anims, 112, 0x00},   {place_anims, 113, 0x00},
    {place_anims, 114, 0x20},   {place_anims, 115, 0x00},   {place_anims, 128, 0x00},
    {place_anims, 129, 0x00},   {place_anims, 130, 0x00},   {place_anims, 131, 0x00},
    {place_anims, 132, 0x00},   {place_anims, 133, 0x00},   {place_anims, 134, 0x00},
    {place_anims, 135, 0x00},   {place_anims, 136, 0x01},   {place_anims, 137, 0x00},
    {place_anims, 138, 0x01},   {place_anims, 139, 0x00},   {place_anims, 140, 0x01},
    {place_anims, 141, 0x00},   {place_anims, 142, 0x00},   {place_anims, 143, 0x00},
    {place_anims, 156, 0x00},   {place_anims, 157, 0x00},   {place_anims, 158, 0x00},
    {place_anims, 159, 0x00},   {place_anims, 160, 0x00},   {place_anims, 161, 0x00},
    {place_anims, 162, 0x00},   {place_anims, 163, 0x00},   {place_anims, 173, 0x00},
    {place_anims, 174, 0x00},   {place_anims, 175, 0x00},   {place_anims, 176, 0x00},
    {place_anims, 185, 0x00},   {place_anims, 186, 0x00},   {place_anims, 187, 0x00},
    {place_anims, 188, 0x00},   {place_anims, 189, 0x8c},   {place_anims, 194, 0xff},
    {place_anims, 195, 0xff},   {place_model, 373, 0x7b},   {place_model, 374, 0x02},
    {place_model, 375, 0x38},   {place_game, 106108, 0x01}, {place_game, 106116, 0x02},
    {place_plots, 77, 0x11},    {place_plots, 78, 0x01},    {place_plots, 79, 0x00},
    {place_plots, 80, 0x01},    {place_plots, 81, 0x00},    {place_plots, 92, 0xfe},
    {place_plots, 94, 0x00},    {place_plots, 95, 0x01},    {place_plots, 134, 0xfe},
    {place_plots, 136, 0x01},   {place_plots, 137, 0x00},   {place_plots, 139, 0xf7},
    {place_plots, 148, 0xfe},   {place_plots, 153, 0xf7},   {place_anims, 2, 0x01},
    {place_anims, 3, 0x00},     {place_anims, 96, 0x00},    {place_anims, 100, 0x00},
    {place_anims, 101, 0x79},   {place_anims, 102, 0x02},   {place_anims, 103, 0x38},
    {place_anims, 104, 0x7a},   {place_anims, 105, 0xac},   {place_anims, 106, 0xf1},
    {place_anims, 107, 0xff},   {place_anims, 108, 0x47},   {place_anims, 109, 0x00},
    {place_anims, 110, 0x00},   {place_anims, 111, 0x00},   {place_anims, 112, 0x53},
    {place_anims, 113, 0x01},   {place_anims, 114, 0x00},   {place_anims, 115, 0x00},
    {place_anims, 128, 0x38},   {place_anims, 129, 0xfd},   {place_anims, 130, 0xc6},
    {place_anims, 131, 0x00},   {place_anims, 132, 0xff},   {place_anims, 133, 0xff},
    {place_anims, 134, 0x00},   {place_anims, 135, 0x00},   {place_anims, 136, 0x01},
    {place_anims, 137, 0x00},   {place_anims, 138, 0x01},   {place_anims, 139, 0x00},
    {place_anims, 140, 0x01},   {place_anims, 141, 0x00},   {place_anims, 142, 0x00},
    {place_anims, 143, 0x00},   {place_anims, 156, 0x00},   {place_anims, 157, 0x00},
    {place_anims, 158, 0x00},   {place_anims, 159, 0x00},   {place_anims, 160, 0x00},
    {place_anims, 161, 0x00},   {place_anims, 162, 0x00},   {place_anims, 163, 0x00},
    {place_anims, 173, 0x00},   {place_anims, 174, 0x00},   {place_anims, 175, 0x00},
    {place_anims, 176, 0x00},   {place_anims, 185, 0x00},   {place_anims, 186, 0x00},
    {place_anims, 187, 0x00},   {place_anims, 188, 0x00},   {place_anims, 189, 0xfc},
    {place_anims, 194, 0xff},   {place_anims, 195, 0xff},   {place_model, 373, 0x7b},
    {place_model, 374, 0x02},   {place_model, 375, 0x38},   {place_game, 106108, 0x01},
    {place_game, 106116, 0x02}, {place_plots, 77, 0x11},    {place_plots, 78, 0x01},
    {place_plots, 79, 0x00},    {place_plots, 80, 0x01},    {place_plots, 81, 0x00},
    {place_anims, 2, 0x01},     {place_anims, 3, 0x00},     {place_anims, 96, 0x00},
    {place_anims, 100, 0x00},   {place_anims, 101, 0x79},   {place_anims, 102, 0x02},
    {place_anims, 103, 0x38},   {place_anims, 104, 0x00},   {place_anims, 105, 0x00},
    {place_anims, 106, 0x10},   {place_anims, 107, 0x00},   {place_anims, 108, 0x00},
    {place_anims, 109, 0x00},   {place_anims, 110, 0x28},   {place_anims, 111, 0x00},
    {place_anims, 112, 0x00},   {place_anims, 113, 0x00},   {place_anims, 114, 0x18},
    {place_anims, 115, 0x00},   {place_anims, 128, 0x00},   {place_anims, 129, 0x00},
    {place_anims, 130, 0x00},   {place_anims, 131, 0x00},   {place_anims, 132, 0x00},
    {place_anims, 133, 0x00},   {place_anims, 134, 0x00},   {place_anims, 135, 0x00},
    {place_anims, 136, 0x01},   {place_anims, 137, 0x00},   {place_anims, 138, 0x01},
    {place_anims, 139, 0x00},   {place_anims, 140, 0x01},   {place_anims, 141, 0x00},
    {place_anims, 142, 0x00},   {place_anims, 143, 0x00},   {place_anims, 156, 0x00},
    {place_anims, 157, 0x00},   {place_anims, 158, 0x00},   {place_anims, 159, 0x00},
    {place_anims, 160, 0x00},   {place_anims, 161, 0x00},   {place_anims, 162, 0x00},
    {place_anims, 163, 0x00},   {place_anims, 173, 0x00},   {place_anims, 174, 0x00},
    {place_anims, 175, 0x00},   {place_anims, 176, 0x00},   {place_anims, 185, 0x00},
    {place_anims, 186, 0x00},   {place_anims, 187, 0x00},   {place_anims, 188, 0x00},
    {place_anims, 189, 0xac},   {place_anims, 194, 0xff},   {place_anims, 195, 0xff},
    {place_model, 373, 0x7b},   {place_model, 374, 0x02},   {place_model, 375, 0x38},
    {place_game, 106108, 0x01}, {place_game, 106116, 0x02}, {place_plots, 77, 0x11},
    {place_plots, 78, 0x01},    {place_plots, 79, 0x00},    {place_plots, 80, 0x01},
    {place_plots, 81, 0x00},    {place_anims, 2, 0x01},     {place_anims, 3, 0x00},
    {place_anims, 96, 0x00},    {place_anims, 100, 0x00},   {place_anims, 101, 0x79},
    {place_anims, 102, 0x02},   {place_anims, 103, 0x38},   {place_anims, 104, 0x00},
    {place_anims, 105, 0x00},   {place_anims, 106, 0x18},   {place_anims, 107, 0x00},
    {place_anims, 108, 0x00},   {place_anims, 109, 0x00},   {place_anims, 110, 0x4e},
    {place_anims, 111, 0x00},   {place_anims, 112, 0x00},   {place_anims, 113, 0x00},
    {place_anims, 114, 0x18},   {place_anims, 115, 0x00},   {place_anims, 128, 0x00},
    {place_anims, 129, 0x00},   {place_anims, 130, 0x00},   {place_anims, 131, 0x00},
    {place_anims, 132, 0x00},   {place_anims, 133, 0x00},   {place_anims, 134, 0x00},
    {place_anims, 135, 0x00},   {place_anims, 136, 0x01},   {place_anims, 137, 0x00},
    {place_anims, 138, 0x01},   {place_anims, 139, 0x00},   {place_anims, 140, 0x01},
    {place_anims, 141, 0x00},   {place_anims, 142, 0x00},   {place_anims, 143, 0x00},
    {place_anims, 156, 0x00},   {place_anims, 157, 0x00},   {place_anims, 158, 0x00},
    {place_anims, 159, 0x00},   {place_anims, 160, 0x00},   {place_anims, 161, 0x00},
    {place_anims, 162, 0x00},   {place_anims, 163, 0x00},   {place_anims, 173, 0x00},
    {place_anims, 174, 0x00},   {place_anims, 175, 0x00},   {place_anims, 176, 0x00},
    {place_anims, 185, 0x00},   {place_anims, 186, 0x00},   {place_anims, 187, 0x00},
    {place_anims, 188, 0x00},   {place_anims, 189, 0x9c},   {place_anims, 194, 0xff},
    {place_anims, 195, 0xff},   {place_model, 373, 0x7b},   {place_model, 374, 0x02},
    {place_model, 375, 0x38},   {place_game, 106108, 0x01}, {place_game, 106116, 0x02},
    {place_plots, 77, 0x11},    {place_plots, 78, 0x01},    {place_plots, 79, 0x00},
    {place_plots, 80, 0x01},    {place_plots, 81, 0x00},    {place_plots, 92, 0xfe},
    {place_plots, 94, 0x00},    {place_plots, 95, 0x01},    {place_plots, 106, 0xfe},
    {place_plots, 108, 0x00},   {place_plots, 109, 0x02},   {place_plots, 111, 0xf7},
    {place_plots, 134, 0xfe},   {place_plots, 136, 0x01},   {place_plots, 137, 0x00},
    {place_plots, 139, 0xf7},   {place_plots, 148, 0xfe},   {place_plots, 153, 0xf7},
    {place_plots, 162, 0xfe},   {place_plots, 164, 0x01},   {place_plots, 165, 0x02},
    {place_plots, 167, 0xf7},   {place_anims, 2, 0x01},     {place_anims, 3, 0x00},
    {place_anims, 96, 0x00},    {place_anims, 100, 0x00},   {place_anims, 101, 0x79},
    {place_anims, 102, 0x02},   {place_anims, 103, 0x38},   {place_anims, 104, 0x00},
    {place_anims, 105, 0x00},   {place_anims, 106, 0x28},   {place_anims, 107, 0x00},
    {place_anims, 108, 0x00},   {place_anims, 109, 0x00},   {place_anims, 110, 0xe4},
    {place_anims, 111, 0x00},   {place_anims, 112, 0x00},   {place_anims, 113, 0x00},
    {place_anims, 114, 0x20},   {place_anims, 115, 0x00},   {place_anims, 128, 0x00},
    {place_anims, 129, 0x00},   {place_anims, 130, 0x00},   {place_anims, 131, 0x00},
    {place_anims, 132, 0x00},   {place_anims, 133, 0x00},   {place_anims, 134, 0x00},
    {place_anims, 135, 0x00},   {place_anims, 136, 0x01},   {place_anims, 137, 0x00},
    {place_anims, 138, 0x01},   {place_anims, 139, 0x00},   {place_anims, 140, 0x01},
    {place_anims, 141, 0x00},   {place_anims, 142, 0x00},   {place_anims, 143, 0x00},
    {place_anims, 156, 0x00},   {place_anims, 157, 0x00},   {place_anims, 158, 0x00},
    {place_anims, 159, 0x00},   {place_anims, 160, 0x00},   {place_anims, 161, 0x00},
    {place_anims, 162, 0x00},   {place_anims, 163, 0x00},   {place_anims, 173, 0x00},
    {place_anims, 174, 0x00},   {place_anims, 175, 0x00},   {place_anims, 176, 0x00},
    {place_anims, 185, 0x00},   {place_anims, 186, 0x00},   {place_anims, 187, 0x00},
    {place_anims, 188, 0x00},   {place_anims, 189, 0xcc},   {place_anims, 194, 0xff},
    {place_anims, 195, 0xff},   {place_model, 373, 0x7b},   {place_model, 374, 0x02},
    {place_model, 375, 0x38},   {place_game, 106108, 0x01}, {place_game, 106109, 0x01},
    {place_game, 106116, 0xff}, {place_game, 106117, 0xff}, {place_game, 106118, 0xff},
    {place_game, 106119, 0xff}, {place_plots, 77, 0x11},    {place_plots, 78, 0x01},
    {place_plots, 79, 0x00},    {place_plots, 80, 0x01},    {place_plots, 81, 0x01},
    {place_plots, 92, 0xfe},    {place_plots, 94, 0x00},    {place_plots, 95, 0x01},
    {place_plots, 134, 0xfe},   {place_plots, 136, 0x01},   {place_plots, 137, 0x00},
    {place_plots, 139, 0xf7},   {place_plots, 148, 0xfe},   {place_plots, 153, 0xf7},
    {place_anims, 2, 0x01},     {place_anims, 3, 0x01},     {place_anims, 24672, 0x00},
    {place_anims, 24673, 0x00}, {place_anims, 24676, 0x00}, {place_anims, 24677, 0x79},
    {place_anims, 24678, 0x02}, {place_anims, 24679, 0x38}, {place_anims, 24680, 0x00},
    {place_anims, 24681, 0x00}, {place_anims, 24682, 0x20}, {place_anims, 24683, 0x00},
    {place_anims, 24684, 0x00}, {place_anims, 24685, 0x00}, {place_anims, 24686, 0xc9},
    {place_anims, 24687, 0x00}, {place_anims, 24688, 0x00}, {place_anims, 24689, 0x00},
    {place_anims, 24690, 0x20}, {place_anims, 24691, 0x00}, {place_anims, 24704, 0x00},
    {place_anims, 24705, 0x00}, {place_anims, 24706, 0x00}, {place_anims, 24707, 0x00},
    {place_anims, 24708, 0x00}, {place_anims, 24709, 0x00}, {place_anims, 24710, 0x00},
    {place_anims, 24711, 0x00}, {place_anims, 24712, 0x01}, {place_anims, 24713, 0x00},
    {place_anims, 24714, 0x01}, {place_anims, 24715, 0x00}, {place_anims, 24716, 0x01},
    {place_anims, 24717, 0x00}, {place_anims, 24718, 0x00}, {place_anims, 24719, 0x00},
    {place_anims, 24732, 0x00}, {place_anims, 24733, 0x00}, {place_anims, 24734, 0x00},
    {place_anims, 24735, 0x00}, {place_anims, 24736, 0x00}, {place_anims, 24737, 0x00},
    {place_anims, 24738, 0x00}, {place_anims, 24739, 0x00}, {place_anims, 24749, 0x00},
    {place_anims, 24750, 0x00}, {place_anims, 24751, 0x00}, {place_anims, 24752, 0x00},
    {place_anims, 24761, 0x00}, {place_anims, 24762, 0x00}, {place_anims, 24763, 0x00},
    {place_anims, 24764, 0x00}, {place_anims, 24765, 0x84}, {place_model, 373, 0x7b},
    {place_model, 374, 0x02},   {place_model, 375, 0x38},   {place_plots, 77, 0x11},
    {place_plots, 78, 0x01},    {place_plots, 79, 0x00},    {place_plots, 80, 0x00},
    {place_plots, 81, 0x00},    {place_plots, 83, 0xf2},    {place_plots, 92, 0xfe},
    {place_plots, 94, 0x00},    {place_plots, 95, 0x01},    {place_plots, 134, 0xfe},
    {place_plots, 136, 0x01},   {place_plots, 137, 0x00},   {place_plots, 139, 0xf7},
    {place_plots, 148, 0xfe},   {place_plots, 153, 0xf7},
};

enum PlaceCalled : uint8_t {
    place_calls_stamp,
    place_calls_release,
    place_calls_create,
    place_calls_reserve,
    place_calls_bind
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PlaceCall {
    PlaceCalled called{};
    uint8_t argument_count{};
    PlaceRef arguments[5]{};
    PlaceRef result{};
};

inline constexpr PlaceCall place_calls[] = {
    {place_calls_stamp, 2, {{-1, 65537}, {-1, 65537}}, {-1, 0}},
    {place_calls_stamp, 2, {{-1, 65537}, {-1, 65537}}, {-1, 0}},
    {place_calls_stamp, 2, {{-1, 65537}, {-1, 65537}}, {-1, 0}},
    {place_calls_stamp, 2, {{-1, 65537}, {-1, 131074}}, {-1, 0}},
    {place_calls_stamp, 2, {{-1, 65537}, {-1, 131074}}, {-1, 0}},
    {place_calls_stamp, 2, {{-1, 65537}, {-1, 131074}}, {-1, 0}},
    {place_calls_create, 2, {{-1, 59}, {-1, 72}}, {place_model, 0}},
    {place_calls_reserve, 1, {{-1, 32}}, {place_bounds, 0}},
    {place_calls_bind,
     5,
     {{place_bounds, 0}, {-1, 21}, {-1, 1172343}, {-1, 14483456}, {-1, 4}},
     {place_bounds, 0}},
    {place_calls_stamp, 2, {{-1, 65537}, {-1, 131073}}, {-1, 0}},
    {place_calls_create, 2, {{-1, 59}, {-1, 72}}, {place_model, 0}},
    {place_calls_reserve, 1, {{-1, 32}}, {place_bounds, 0}},
    {place_calls_bind,
     5,
     {{place_bounds, 0}, {-1, 21}, {-1, 1482910}, {-1, 14483456}, {-1, 5}},
     {place_bounds, 0}},
    {place_calls_stamp, 2, {{-1, 65537}, {-1, 131074}}, {-1, 0}},
    {place_calls_create, 2, {{-1, 59}, {-1, 72}}, {place_model, 0}},
    {place_calls_reserve, 1, {{-1, 32}}, {place_bounds, 0}},
    {place_calls_bind,
     5,
     {{place_bounds, 0}, {-1, 21}, {-1, 524288}, {-1, 14483456}, {-1, 2}},
     {place_bounds, 0}},
    {place_calls_stamp, 2, {{-1, 65537}, {-1, 65536}}, {-1, 0}},
    {place_calls_create, 2, {{-1, 59}, {-1, 72}}, {place_model, 0}},
    {place_calls_reserve, 1, {{-1, 32}}, {place_bounds, 0}},
    {place_calls_bind,
     5,
     {{place_bounds, 0}, {-1, 21}, {-1, 741455}, {-1, 14483456}, {-1, 2}},
     {place_bounds, 0}},
    {place_calls_stamp, 2, {{-1, 65537}, {-1, 65537}}, {-1, 0}},
    {place_calls_create, 2, {{-1, 59}, {-1, 72}}, {place_model, 0}},
    {place_calls_reserve, 1, {{-1, 32}}, {place_bounds, 0}},
    {place_calls_bind,
     5,
     {{place_bounds, 0}, {-1, 21}, {-1, 1890347}, {-1, 14483456}, {-1, 7}},
     {place_bounds, 0}},
    {place_calls_stamp, 2, {{-1, 65537}, {-1, 131075}}, {-1, 0}},
    {place_calls_create, 2, {{-1, 59}, {-1, 72}}, {place_model, 0}},
    {place_calls_reserve, 1, {{-1, 32}}, {place_bounds, 0}},
    {place_calls_bind,
     5,
     {{place_bounds, 0}, {-1, 21}, {-1, 1482910}, {-1, 14483456}, {-1, 5}},
     {place_bounds, 0}},
    {place_calls_stamp, 2, {{-1, 65537}, {-1, 131074}}, {-1, 0}},
    {place_calls_stamp, 2, {{-1, 65537}, {-1, 131074}}, {-1, 0}},
};
// End of reference cases mhsmjvyygx.

/// Exposes a fixture or array as a byte buffer.
template <class T>
std::span<std::byte> bytes(T& value) {
    return std::as_writable_bytes(std::span{&value, 1});
}

/// Builds the expected state by changing only the recorded bytes.
template <class Row, class Change, class... Buffers>
void apply_changes(const Row& row, const Change& changes, Buffers&... buffers) {
    std::array<std::span<std::byte>, sizeof...(buffers)> storage{bytes(buffers)...};
    for (const auto& change : std::span{changes}.subspan(row.first_change, row.change_count)) {
        const auto buffer = static_cast<std::size_t>(change.buffer);
        OA_CHECK(buffer < storage.size());
        if (buffer >= storage.size())
            continue;
        OA_CHECK(change.offset < storage[buffer].size());
        if (change.offset < storage[buffer].size())
            storage[buffer][change.offset] = std::byte{change.value};
    }
}

/// Fills a packed array, including bytes that the operation must leave alone.
template <class T>
void fill(T& value, uint8_t byte) {
    const auto buffer = bytes(value);
    std::fill(buffer.begin(), buffer.end(), std::byte{byte});
}

/// Writes the two bytes shared by slot numbers and backwards offsets.
void set_slot(map::MapPlot& plot, uint16_t slot) {
    plot.back_z = static_cast<uint8_t>(slot);
    plot.back_x = static_cast<uint8_t>(slot >> 8);
}

/// Splits a packed tile into its stored coordinates.
movement::PathTile tile(uint32_t pair) {
    return {static_cast<uint16_t>(pair), static_cast<uint16_t>(pair >> 16)};
}

constexpr oa_ref32 effect_token = 83;
constexpr oa_ref32 model_token = 84;
constexpr oa_ref32 bounds_token = 85;
constexpr std::size_t bounds_offset = 372;

/// Supplies only storage owned by the match and the attached model service.
struct State {
    KingdomsGame game{};
    std::array<map::MapPlot, 16> plots{};
    std::array<KingdomsFeature, 2> defs{};
    std::array<FeatureAnimation, 514> anims{};
    std::array<movement::PathShoreSample, 4> sites{};
    std::array<std::byte, 384> model{};

    /// Checks all the mutable bytes and the definitions.
    void check(const State& expected) const {
        OA_CHECK(std::memcmp(&game, &expected.game, sizeof game) == 0);
        OA_CHECK(std::memcmp(&plots, &expected.plots, sizeof plots) == 0);
        OA_CHECK(std::memcmp(&defs, &expected.defs, sizeof defs) == 0);
        OA_CHECK(std::memcmp(&anims, &expected.anims, sizeof anims) == 0);
        OA_CHECK(std::memcmp(&sites, &expected.sites, sizeof sites) == 0);
        OA_CHECK(model == expected.model);
    }

    /// Writes the common map dimensions, corner heights and footprint.
    template <class Row>
    void terrain(const Row& row) {
        game.map_tiles_x = row.game_width;
        game.map_tiles_y = row.game_height;
        game.feature_defs = 2;
        game.plot_memory = 3;
        plots[5].height = row.plots_h5;
        plots[6].height = row.plots_h6;
        plots[9].height = row.plots_h9;
        plots[10].height = row.plots_h10;
        set_slot(plots[10], row.plots_back);
        defs[1].footprint_x = row.defs_sx;
        defs[1].footprint_z = row.defs_sz;
    }

    /// Loads the anchor and the cell one row and column beyond it.
    template <class Row>
    void lookup(const Row& row) {
        terrain(row);
        plots[5].feature = row.plots_index;
        plots[10].feature = row.plots_continuation;
    }

    /// Seeds the three list heads and each pair of links.
    template <class Row>
    void pool(const Row& row) {
        game.feature_anim = 4;
        game.feature_index = row.game_active;
        game.feature_slot = row.game_settled;
        game.feature_extra = static_cast<uint32_t>(row.game_free);
        fill(anims, 0xa7);
        const std::array links{row.anims_first, row.anims_second, row.anims_third};
        for (std::size_t i = 0; i < links.size(); ++i) {
            anims[i].next = static_cast<int16_t>(links[i]);
            anims[i].prev = static_cast<int16_t>(links[i] >> 16);
        }
        anims[1].model = row.anims_model;
        anims[1].effect = row.anims_effect.buffer < 0
                              ? static_cast<oa_ref32>(row.anims_effect.offset)
                              : effect_token;
        anims[1].allow = row.anims_allow;
        anims[257].next = static_cast<int16_t>(row.anims_deep);
        anims[257].prev = static_cast<int16_t>(row.anims_deep >> 16);
        anims[257].model = row.anims_owner;
        anims[257].effect = row.anims_attachment;
        anims[513].next = static_cast<int16_t>(row.anims_last);
        anims[513].prev = static_cast<int16_t>(row.anims_last >> 16);
    }

    /// Supplies a shared match to the placement and removal cases.
    template <class Row>
    FeatureObjects prepare(const Row& row, FeatureObjectHooks hooks) {
        fill(plots, 0xff);
        terrain(row);
        pool(row);
        game.feature_unit = row.game_unit;
        plots[5].feature = row.plots_tile;
        plots[5].marks = row.plots_marks;
        set_slot(plots[5], row.plots_slot);
        plots[6].feature = row.plots_east;
        plots[6].marks = row.plots_east_marks;
        plots[7].feature = row.plots_beyond_x;
        plots[13].feature = row.plots_beyond_z;
        plots[9].feature = row.plots_south;
        plots[10].feature = row.plots_far;
        defs[0].footprint_x = static_cast<uint16_t>(row.defs_old_size);
        defs[0].footprint_z = static_cast<uint16_t>(row.defs_old_size >> 16);
        defs[0].flags = row.defs_old_flags;
        defs[1].model = row.defs_model;
        defs[1].palette = row.defs_palette;
        defs[1].sacred_site = std::bit_cast<float>(row.defs_sacred);
        defs[1].height = row.defs_height;
        defs[1].flags = row.defs_flags;
        fill(sites, 3);
        sites[0].tile = tile(row.sites_site0);
        sites[1].tile = tile(row.sites_site1);
        sites[2].tile = tile(row.sites_site2);
        const auto count =
            static_cast<std::size_t>(row.end.offset - row.begin.offset) / sizeof(sites[0]);
        return {game, plots, defs, anims, sites, count, hooks};
    }
};

/// Checks both optional outputs, including sentinel bytes on a miss.
void check_lookup() {
    for (const auto& row : locate_cases) {
        auto state = std::make_unique<State>();
        state->lookup(row);
        auto expected = std::make_unique<State>(*state);
        map::CellPoint point{row.point_x, row.point_y, row.point_z};
        uint32_t anchor = row.cell_tile;
        uint32_t extent = 0xcdcdcdcd;
        auto wanted_anchor = anchor;
        auto wanted_extent = extent;
        auto wanted_point = point;
        apply_changes(
            row,
            locate_changes,
            expected->game,
            expected->plots,
            expected->defs,
            wanted_point,
            wanted_anchor,
            wanted_extent
        );
        const auto index = sim_feature_at_point(
            state->game,
            state->plots,
            state->defs,
            point,
            row.anchor.buffer == locate_cell ? &anchor : nullptr,
            row.extent.buffer == locate_size ? &extent : nullptr
        );
        OA_CHECK(index == row.result);
        OA_CHECK(anchor == wanted_anchor);
        OA_CHECK(extent == wanted_extent);
        OA_CHECK(std::memcmp(&point, &wanted_point, sizeof point) == 0);
        state->check(*expected);
    }
}

/// Checks ground interpolation, edges and the signed half-cell arithmetic.
void check_centre() {
    for (const auto& row : centre_cases) {
        auto state = std::make_unique<State>();
        state->lookup(row);
        auto expected = std::make_unique<State>(*state);
        auto anchor = row.cell_tile;
        map::CellPoint wanted{};
        fill(wanted, 0xc3);
        apply_changes(
            row, centre_changes, expected->game, expected->plots, expected->defs, anchor, wanted
        );
        const auto index =
            static_cast<std::size_t>(row.definition.offset) / sizeof(KingdomsFeature);
        const auto point =
            sim_feature_centre(state->game, state->plots, row.cell_tile, state->defs[index]);
        OA_CHECK(row.result.buffer == centre_point && row.result.offset == 0);
        OA_CHECK(std::memcmp(&point, &wanted, sizeof point) == 0);
        OA_CHECK(anchor == row.cell_tile);
        state->check(*expected);
    }
}

/// Checks every cleared and preserved field and all links.
void check_take() {
    for (const auto& row : take_cases) {
        auto state = std::make_unique<State>();
        state->pool(row);
        auto expected = std::make_unique<State>(*state);
        apply_changes(row, take_changes, expected->game, expected->anims);
        FeatureObjects objects{state->game, state->plots, state->defs, state->anims};
        OA_CHECK(sim_take_feature_slot(objects) == row.result);
        state->check(*expected);
    }
}

/// Matches service calls in order, rejecting extra calls.
template <class Call>
struct Log {
    std::span<const Call> pending{};

    /// Advances by one call and checks its identity and argument count.
    const Call& take(uint8_t operation, uint8_t count) {
        if (pending.empty()) {
            OA_CHECK(false);
            static constexpr Call missing{};
            return missing;
        }
        const auto& call = pending.front();
        pending = pending.subspan(1);
        OA_CHECK(call.called == operation);
        OA_CHECK(call.argument_count == count);
        return call;
    }
};

/// Checks releases before movement cost changes, even for a picture with a slot.
void check_remove() {
    for (const auto& row : remove_cases) {
        auto state = std::make_unique<State>();
        Log<RemoveCall> log{std::span{remove_calls}.subspan(row.first_call, row.call_count)};
        FeatureObjectHooks hooks{&log};
        hooks.stamp = [](void* ctx, uint32_t cell, uint32_t footprint) {
            const auto& call = static_cast<Log<RemoveCall>*>(ctx)->take(remove_calls_stamp, 2);
            OA_CHECK(cell == call.arguments[0].offset);
            OA_CHECK(footprint == call.arguments[1].offset);
        };
        hooks.release_model = [](void* ctx, oa_ref32 model) {
            const auto& call = static_cast<Log<RemoveCall>*>(ctx)->take(remove_calls_release, 1);
            OA_CHECK(model == call.arguments[0].offset);
        };
        hooks.release_effect = [](void* ctx, oa_ref32 effect, int32_t free_memory) {
            const auto& call = static_cast<Log<RemoveCall>*>(ctx)->take(remove_calls_destroy, 2);
            OA_CHECK(effect == effect_token && call.arguments[0].buffer == remove_object);
            OA_CHECK(free_memory == call.arguments[1].offset);
        };
        auto objects = state->prepare(row, hooks);
        auto expected = std::make_unique<State>(*state);
        apply_changes(
            row,
            remove_changes,
            expected->game,
            expected->plots,
            expected->defs,
            expected->anims,
            expected->sites
        );
        auto* target =
            &state->plots[static_cast<std::size_t>(row.target.offset) / sizeof(map::MapPlot)];
        // An off-map cell is missing just like the empty terrain entry.
        if (std::string_view(row.name) == "empty")
            OA_CHECK(net_test_feature_cell(objects, nullptr, row.force) == row.result);
        OA_CHECK(net_test_feature_cell(objects, target, row.force) == row.result);
        OA_CHECK(log.pending.empty());
        OA_CHECK(objects.site_count == 3);
        state->check(*expected);
    }
}

/// Stores bound references in the model owner's own memory.
struct Models {
    Log<PlaceCall> log;
    State& state;

    /// Returns the services used while placing a model.
    FeatureObjectHooks hooks() {
        FeatureObjectHooks services{this};
        services.stamp = [](void* ctx, uint32_t cell, uint32_t footprint) {
            const auto& call = static_cast<Models*>(ctx)->log.take(place_calls_stamp, 2);
            OA_CHECK(cell == call.arguments[0].offset);
            OA_CHECK(footprint == call.arguments[1].offset);
        };
        services.create_model = [](void* ctx, oa_ref32 model, oa_ref32 palette) {
            const auto& call = static_cast<Models*>(ctx)->log.take(place_calls_create, 2);
            OA_CHECK(model == call.arguments[0].offset);
            OA_CHECK(palette == call.arguments[1].offset);
            OA_CHECK(call.result.buffer == place_model);
            return model_token;
        };
        services.bind_bounds = [](void* ctx, oa_ref32 model, const FeatureBounds& bounds) {
            auto& owner = *static_cast<Models*>(ctx);
            OA_CHECK(model == model_token);
            const auto& reserve = owner.log.take(place_calls_reserve, 1);
            OA_CHECK(reserve.arguments[0].offset == 32);
            OA_CHECK(reserve.result.buffer == place_bounds);
            const auto& call = owner.log.take(place_calls_bind, 5);
            OA_CHECK(call.arguments[0].buffer == place_bounds);
            OA_CHECK(call.arguments[1].offset == bounds.unit);
            OA_CHECK(call.arguments[2].offset == bounds.radius);
            OA_CHECK(call.arguments[3].offset == bounds.height);
            OA_CHECK(call.arguments[4].offset == bounds.range);
            OA_CHECK(call.result.buffer == place_bounds);
            std::memcpy(
                owner.state.model.data() + bounds_offset, &bounds_token, sizeof bounds_token
            );
        };
        return services;
    }
};

/// Checks placement calls, full buffers and partial removals on failure.
void check_place() {
    for (const auto& row : place_cases) {
        auto state = std::make_unique<State>();
        Models models{{std::span{place_calls}.subspan(row.first_call, row.call_count)}, *state};
        auto objects = state->prepare(row, models.hooks());
        auto expected = std::make_unique<State>(*state);
        const map::CellPoint point{row.point_x, row.point_y, row.point_z};
        const core::battle::AxisAngles angles{row.angles_xy, row.angles_xz, row.angles_yz};
        auto wanted_point = point;
        auto wanted_angles = angles;
        apply_changes(
            row,
            place_changes,
            expected->game,
            expected->plots,
            expected->defs,
            expected->anims,
            expected->sites,
            wanted_point,
            wanted_angles,
            expected->model
        );
        FeatureAnimation* result = nullptr;
        if (row.result.buffer == place_anims) {
            const auto slot =
                static_cast<std::size_t>(row.result.offset) / sizeof(FeatureAnimation);
            result = &state->anims[slot];
            // The model and its bounds are references into different buffers.
            // Compare them using the same tokens as the model owner.
            oa_ref32 attached{};
            std::memcpy(&attached, expected->model.data() + bounds_offset, sizeof attached);
            OA_CHECK(attached != 0 && expected->anims[slot].model != 0);
            OA_CHECK(attached != expected->anims[slot].model);
            std::memcpy(expected->model.data() + bounds_offset, &bounds_token, sizeof bounds_token);
            expected->anims[slot].model = model_token;
        } else {
            OA_CHECK(row.result.buffer == -1 && row.result.offset == 0);
        }
        auto* target =
            &state->plots[static_cast<std::size_t>(row.target.offset) / sizeof(map::MapPlot)];
#ifndef _WIN32
        if (expected->sites[3].live == 1) {
            feature_tests::expect_abort([&] {
                objects.sites = objects.sites.first(objects.site_count);
                (void)net_place_map_object(
                    objects,
                    target,
                    row.index,
                    row.position.buffer == place_point ? &point : nullptr,
                    row.rotation.buffer == place_angles ? &angles : nullptr,
                    row.metal
                );
            });
        }
#endif
        auto* actual = net_place_map_object(
            objects,
            target,
            row.index,
            row.position.buffer == place_point ? &point : nullptr,
            row.rotation.buffer == place_angles ? &angles : nullptr,
            row.metal
        );
        OA_CHECK(actual == result);
        OA_CHECK(models.log.pending.empty());
        OA_CHECK(objects.site_count == (expected->sites[3].live == 1 ? 4u : 3u));
        OA_CHECK(std::memcmp(&point, &wanted_point, sizeof point) == 0);
        OA_CHECK(std::memcmp(&angles, &wanted_angles, sizeof angles) == 0);
        state->check(*expected);
    }
}

// Reference cases, generated: set tpjyqmjmqg, 18 cases. Do not edit by hand.
enum RemainsBuffer : int8_t {
    remains_game,
    remains_unit,
    remains_type,
    remains_defs,
    remains_grid,
    remains_slot
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RemainsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RemainsCase {
    const char* name{};
    RemainsRef source{};
    int32_t level{};
    int32_t effect{};
    int32_t stone{};
    int32_t ice{};
    RemainsRef game_features{};
    uint8_t game_sea{};
    int32_t game_width{};
    int32_t game_depth{};
    RemainsRef game_plots{};
    RemainsRef unit_definition{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int16_t unit_cx{};
    int16_t unit_cz{};
    uint16_t unit_bank{};
    uint16_t unit_heading{};
    uint16_t unit_pitch{};
    uint8_t unit_seat{};
    uint16_t type_corpse{};
    uint16_t type_stone{};
    uint16_t type_ice{};
    int16_t type_dx{};
    int16_t type_dz{};
    uint32_t type_flags{};
    uint16_t defs_next{};
    uint16_t defs_later{};
    uint32_t defs_duration{};
    uint32_t defs_second{};
    uint32_t defs_third{};
    uint32_t defs_fourth{};
    uint8_t grid_height{};
    uint16_t slot_id{};
    int32_t slot_vy{};
    int32_t slot_vz{};
    int32_t slot_timer{};
    int32_t slot_sink{};
    RemainsRef match{};
    /// Index into remains_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into remains_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RemainsCase remains_cases[] = {
    {"normal",
     {remains_unit, 0},
     1,
     1,
     0,
     0,
     {remains_defs, 0},
     18u,
     4,
     4,
     {remains_grid, 0},
     {remains_type, 0},
     1048576,
     458752,
     1048576,
     2,
     1,
     35000u,
     40000u,
     17000u,
     3u,
     0u,
     2u,
     3u,
     -1,
     1,
     0u,
     1u,
     2u,
     1337u,
     0u,
     853u,
     9001u,
     19u,
     0u,
     77,
     39,
     0,
     0,
     {remains_game, 0},
     0,
     2,
     0,
     2},
    {"stone before ice",
     {remains_unit, 0},
     1,
     1,
     1,
     1,
     {remains_defs, 0},
     18u,
     4,
     4,
     {remains_grid, 0},
     {remains_type, 0},
     1048576,
     458752,
     1048576,
     2,
     1,
     35000u,
     40000u,
     17000u,
     3u,
     0u,
     2u,
     3u,
     -1,
     1,
     0u,
     1u,
     2u,
     1337u,
     0u,
     853u,
     9001u,
     19u,
     2u,
     77,
     39,
     0,
     0,
     {remains_game, 0},
     2,
     2,
     2,
     2},
    {"frozen",
     {remains_unit, 0},
     1,
     1,
     0,
     1,
     {remains_defs, 0},
     18u,
     4,
     4,
     {remains_grid, 0},
     {remains_type, 0},
     1048576,
     458752,
     1048576,
     2,
     1,
     35000u,
     40000u,
     17000u,
     3u,
     0u,
     2u,
     3u,
     -1,
     1,
     0u,
     1u,
     2u,
     1337u,
     0u,
     853u,
     9001u,
     19u,
     3u,
     77,
     39,
     0,
     0,
     {remains_game, 0},
     4,
     2,
     4,
     2},
    {"no effect",
     {remains_unit, 0},
     1,
     0,
     0,
     0,
     {remains_defs, 0},
     18u,
     4,
     4,
     {remains_grid, 0},
     {remains_type, 0},
     1048576,
     458752,
     1048576,
     2,
     1,
     35000u,
     40000u,
     17000u,
     3u,
     0u,
     2u,
     3u,
     -1,
     1,
     0u,
     1u,
     2u,
     1337u,
     0u,
     853u,
     9001u,
     19u,
     0u,
     77,
     39,
     0,
     0,
     {remains_game, 0},
     6,
     2,
     6,
     1},
    {"second level",
     {remains_unit, 0},
     2,
     1,
     0,
     0,
     {remains_defs, 0},
     18u,
     4,
     4,
     {remains_grid, 0},
     {remains_type, 0},
     1048576,
     458752,
     1048576,
     2,
     1,
     35000u,
     40000u,
     17000u,
     3u,
     0u,
     2u,
     3u,
     -1,
     1,
     0u,
     1u,
     2u,
     1337u,
     0u,
     853u,
     9001u,
     19u,
     1u,
     77,
     39,
     0,
     0,
     {remains_game, 0},
     8,
     0,
     7,
     2},
    {"third level",
     {remains_unit, 0},
     3,
     1,
     0,
     0,
     {remains_defs, 0},
     18u,
     4,
     4,
     {remains_grid, 0},
     {remains_type, 0},
     1048576,
     458752,
     1048576,
     2,
     1,
     35000u,
     40000u,
     17000u,
     3u,
     0u,
     2u,
     3u,
     -1,
     1,
     0u,
     1u,
     2u,
     1337u,
     0u,
     853u,
     9001u,
     19u,
     2u,
     77,
     39,
     0,
     0,
     {remains_game, 0},
     8,
     2,
     9,
     2},
    {"chain ends",
     {remains_unit, 0},
     3,
     1,
     0,
     0,
     {remains_defs, 0},
     18u,
     4,
     4,
     {remains_grid, 0},
     {remains_type, 0},
     1048576,
     458752,
     1048576,
     2,
     1,
     35000u,
     40000u,
     17000u,
     3u,
     0u,
     2u,
     3u,
     -1,
     1,
     0u,
     1u,
     65530u,
     1337u,
     0u,
     853u,
     9001u,
     19u,
     0u,
     77,
     39,
     0,
     0,
     {remains_game, 0},
     10,
     0,
     11,
     0},
    {"no corpse",
     {remains_unit, 0},
     1,
     1,
     0,
     0,
     {remains_defs, 0},
     18u,
     4,
     4,
     {remains_grid, 0},
     {remains_type, 0},
     1048576,
     458752,
     1048576,
     2,
     1,
     35000u,
     40000u,
     17000u,
     3u,
     65535u,
     2u,
     3u,
     -1,
     1,
     0u,
     1u,
     2u,
     1337u,
     0u,
     853u,
     9001u,
     19u,
     0u,
     77,
     39,
     0,
     0,
     {remains_game, 0},
     10,
     0,
     11,
     0},
    {"missing link",
     {remains_unit, 0},
     2,
     1,
     0,
     0,
     {remains_defs, 0},
     18u,
     4,
     4,
     {remains_grid, 0},
     {remains_type, 0},
     1048576,
     458752,
     1048576,
     2,
     1,
     35000u,
     40000u,
     17000u,
     3u,
     65530u,
     2u,
     3u,
     -1,
     1,
     0u,
     1u,
     2u,
     1337u,
     0u,
     853u,
     9001u,
     19u,
     0u,
     77,
     39,
     0,
     0,
     {remains_game, 0},
     10,
     0,
     11,
     0},
    {"off map",
     {remains_unit, 0},
     1,
     1,
     0,
     0,
     {remains_defs, 0},
     18u,
     4,
     4,
     {remains_grid, 0},
     {remains_type, 0},
     1048576,
     458752,
     1048576,
     2,
     1,
     35000u,
     40000u,
     17000u,
     3u,
     0u,
     2u,
     3u,
     -3,
     1,
     0u,
     1u,
     2u,
     1337u,
     0u,
     853u,
     9001u,
     19u,
     0u,
     77,
     39,
     0,
     0,
     {remains_game, 0},
     10,
     0,
     11,
     0},
    {"off depth",
     {remains_unit, 0},
     1,
     1,
     0,
     0,
     {remains_defs, 0},
     18u,
     4,
     4,
     {remains_grid, 0},
     {remains_type, 0},
     1048576,
     458752,
     1048576,
     2,
     1,
     35000u,
     40000u,
     17000u,
     3u,
     0u,
     2u,
     3u,
     -1,
     3,
     0u,
     1u,
     2u,
     1337u,
     0u,
     853u,
     9001u,
     19u,
     0u,
     77,
     39,
     0,
     0,
     {remains_game, 0},
     10,
     0,
     11,
     0},
    {"water line",
     {remains_unit, 0},
     1,
     1,
     0,
     0,
     {remains_defs, 0},
     18u,
     4,
     4,
     {remains_grid, 0},
     {remains_type, 0},
     1048576,
     458752,
     1048576,
     2,
     1,
     35000u,
     40000u,
     17000u,
     3u,
     0u,
     2u,
     3u,
     -1,
     1,
     0u,
     1u,
     2u,
     1337u,
     0u,
     853u,
     9001u,
     18u,
     0u,
     77,
     39,
     0,
     0,
     {remains_game, 0},
     10,
     5,
     11,
     1},
    {"drowned stone",
     {remains_unit, 0},
     1,
     1,
     1,
     0,
     {remains_defs, 0},
     18u,
     4,
     4,
     {remains_grid, 0},
     {remains_type, 0},
     1048576,
     458752,
     1048576,
     2,
     1,
     35000u,
     40000u,
     17000u,
     3u,
     0u,
     2u,
     3u,
     -1,
     1,
     0u,
     1u,
     2u,
     1337u,
     0u,
     853u,
     9001u,
     17u,
     2u,
     77,
     39,
     0,
     0,
     {remains_game, 0},
     15,
     5,
     12,
     1},
    {"feature trait",
     {remains_unit, 0},
     1,
     1,
     0,
     0,
     {remains_defs, 0},
     18u,
     4,
     4,
     {remains_grid, 0},
     {remains_type, 0},
     1048576,
     458752,
     1048576,
     2,
     1,
     35000u,
     40000u,
     17000u,
     3u,
     0u,
     2u,
     3u,
     -1,
     1,
     16777216u,
     1u,
     2u,
     1337u,
     0u,
     853u,
     9001u,
     1u,
     0u,
     77,
     39,
     0,
     0,
     {remains_game, 0},
     20,
     0,
     13,
     1},
    {"no model",
     {remains_unit, 0},
     1,
     1,
     0,
     0,
     {remains_defs, 0},
     18u,
     4,
     4,
     {remains_grid, 0},
     {remains_type, 0},
     1048576,
     458752,
     1048576,
     2,
     1,
     35000u,
     40000u,
     17000u,
     3u,
     0u,
     2u,
     3u,
     -1,
     1,
     0u,
     1u,
     2u,
     1337u,
     0u,
     853u,
     9001u,
     19u,
     0u,
     77,
     39,
     0,
     0,
     {remains_game, 0},
     20,
     0,
     14,
     2},
    {"no wet model",
     {remains_unit, 0},
     1,
     1,
     0,
     0,
     {remains_defs, 0},
     18u,
     4,
     4,
     {remains_grid, 0},
     {remains_type, 0},
     1048576,
     458752,
     1048576,
     2,
     1,
     35000u,
     40000u,
     17000u,
     3u,
     0u,
     2u,
     3u,
     -1,
     1,
     0u,
     1u,
     2u,
     1337u,
     0u,
     853u,
     9001u,
     16u,
     0u,
     77,
     39,
     0,
     0,
     {remains_game, 0},
     20,
     0,
     16,
     2},
    {"zero level",
     {remains_unit, 0},
     0,
     1,
     0,
     0,
     {remains_defs, 0},
     18u,
     4,
     4,
     {remains_grid, 0},
     {remains_type, 0},
     1048576,
     458752,
     1048576,
     2,
     1,
     35000u,
     40000u,
     17000u,
     3u,
     0u,
     2u,
     3u,
     -1,
     1,
     0u,
     1u,
     2u,
     1337u,
     0u,
     853u,
     9001u,
     19u,
     0u,
     77,
     39,
     0,
     0,
     {remains_game, 0},
     20,
     2,
     18,
     2},
    {"low bytes",
     {remains_unit, 0},
     -1,
     256,
     256,
     512,
     {remains_defs, 0},
     18u,
     4,
     4,
     {remains_grid, 0},
     {remains_type, 0},
     1048576,
     458752,
     1048576,
     2,
     1,
     35000u,
     40000u,
     17000u,
     3u,
     0u,
     2u,
     3u,
     1,
     -1,
     0u,
     1u,
     2u,
     1337u,
     0u,
     853u,
     9001u,
     19u,
     0u,
     77,
     39,
     0,
     0,
     {remains_game, 0},
     22,
     2,
     20,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RemainsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RemainsChange remains_changes[] = {
    {remains_slot, 60, 0x39}, {remains_slot, 61, 0x05}, {remains_slot, 60, 0x55},
    {remains_slot, 61, 0x03}, {remains_slot, 60, 0x29}, {remains_slot, 61, 0x23},
    {remains_slot, 60, 0x39}, {remains_slot, 61, 0x05}, {remains_slot, 60, 0x55},
    {remains_slot, 61, 0x03}, {remains_slot, 24, 0x34}, {remains_slot, 25, 0xd3},
    {remains_slot, 26, 0xff}, {remains_slot, 27, 0xff}, {remains_slot, 28, 0x00},
    {remains_slot, 24, 0x34}, {remains_slot, 25, 0xd3}, {remains_slot, 26, 0xff},
    {remains_slot, 27, 0xff}, {remains_slot, 28, 0x00}, {remains_slot, 60, 0x39},
    {remains_slot, 61, 0x05}, {remains_slot, 60, 0x39}, {remains_slot, 61, 0x05},
};

enum RemainsCalled : uint8_t { remains_calls_place, remains_calls_column };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RemainsCall {
    RemainsCalled called{};
    uint8_t argument_count{};
    RemainsRef arguments[5]{};
    RemainsRef result{};
};

inline constexpr RemainsCall remains_calls[] = {
    {remains_calls_place,
     5,
     {{remains_grid, 126},
      {-1, 1364262912},
      {remains_unit, 104},
      {remains_unit, 124},
      {remains_game, 3}},
     {remains_slot, 0}},
    {remains_calls_column, 4, {{remains_unit, 104}, {-1, 15}, {-1, 900}, {-1, 9}}, {-1, 0}},
    {remains_calls_place,
     5,
     {{remains_grid, 126},
      {-1, 1364262914},
      {remains_unit, 104},
      {remains_unit, 124},
      {remains_game, 3}},
     {remains_slot, 0}},
    {remains_calls_column, 4, {{remains_unit, 104}, {-1, 15}, {-1, 900}, {-1, 9}}, {-1, 0}},
    {remains_calls_place,
     5,
     {{remains_grid, 126},
      {-1, 1364262915},
      {remains_unit, 104},
      {remains_unit, 124},
      {remains_game, 3}},
     {remains_slot, 0}},
    {remains_calls_column, 4, {{remains_unit, 104}, {-1, 15}, {-1, 900}, {-1, 9}}, {-1, 0}},
    {remains_calls_place,
     5,
     {{remains_grid, 126},
      {-1, 1364262912},
      {remains_unit, 104},
      {remains_unit, 124},
      {remains_game, 3}},
     {remains_slot, 0}},
    {remains_calls_place,
     5,
     {{remains_grid, 126},
      {remains_game, 61441},
      {remains_unit, 104},
      {remains_unit, 124},
      {remains_game, 3}},
     {remains_slot, 0}},
    {remains_calls_column, 4, {{remains_unit, 104}, {-1, 15}, {-1, 900}, {-1, 9}}, {-1, 0}},
    {remains_calls_place,
     5,
     {{remains_grid, 126},
      {remains_game, 61442},
      {remains_unit, 104},
      {remains_unit, 124},
      {remains_game, 3}},
     {remains_slot, 0}},
    {remains_calls_column, 4, {{remains_unit, 104}, {-1, 15}, {-1, 900}, {-1, 9}}, {-1, 0}},
    {remains_calls_place,
     5,
     {{remains_grid, 126}, {-1, 1364262912}, {remains_unit, 104}, {remains_unit, 124}, {-1, 3}},
     {remains_slot, 0}},
    {remains_calls_place,
     5,
     {{remains_grid, 126}, {-1, 1364262914}, {remains_unit, 104}, {remains_unit, 124}, {-1, 3}},
     {remains_slot, 0}},
    {remains_calls_place,
     5,
     {{remains_grid, 126}, {-1, 1364262912}, {remains_unit, 104}, {remains_unit, 124}, {-1, 3}},
     {remains_slot, 0}},
    {remains_calls_place,
     5,
     {{remains_grid, 126},
      {-1, 1364262912},
      {remains_unit, 104},
      {remains_unit, 124},
      {remains_game, 3}},
     {-1, 0}},
    {remains_calls_column, 4, {{remains_unit, 104}, {-1, 15}, {-1, 900}, {-1, 9}}, {-1, 0}},
    {remains_calls_place,
     5,
     {{remains_grid, 126}, {-1, 1364262912}, {remains_unit, 104}, {remains_unit, 124}, {-1, 3}},
     {-1, 0}},
    {remains_calls_column, 4, {{remains_unit, 104}, {-1, 15}, {-1, 900}, {-1, 9}}, {-1, 0}},
    {remains_calls_place,
     5,
     {{remains_grid, 126},
      {-1, 1364262912},
      {remains_unit, 104},
      {remains_unit, 124},
      {remains_game, 3}},
     {remains_slot, 0}},
    {remains_calls_column, 4, {{remains_unit, 104}, {-1, 15}, {-1, 900}, {-1, 9}}, {-1, 0}},
    {remains_calls_place,
     5,
     {{remains_grid, 42},
      {-1, 1364262912},
      {remains_unit, 104},
      {remains_unit, 124},
      {remains_game, 3}},
     {remains_slot, 0}},
    {remains_calls_column, 4, {{remains_unit, 104}, {-1, 15}, {-1, 900}, {-1, 9}}, {-1, 0}},
};
// End of reference cases tpjyqmjmqg.

void check_remains() {
    // Low words of the recorded placement arguments in call order.
    constexpr std::array<uint16_t, 13> choices{0, 2, 3, 0, 1, 2, 0, 2, 0, 0, 0, 0, 0};
    size_t used = 0;
    for (const auto& c : remains_cases) {
        auto game = std::make_unique<KingdomsGame>();
        game->map_tiles_x = c.game_width;
        game->map_tiles_y = c.game_depth;
        game->sea_level = c.game_sea;
        game->feature_extra = 0;
        game->feature_index = game->feature_slot = -1;
        KingdomsUnit unit{};
        unit.pos_x = c.unit_x;
        unit.pos_y = c.unit_y;
        unit.pos_z = c.unit_z;
        unit.cell[0] = c.unit_cx;
        unit.cell[1] = c.unit_cz;
        unit.bank = c.unit_bank;
        unit.heading = c.unit_heading;
        unit.pitch = c.unit_pitch;
        unit.seat_byte = c.unit_seat;
        KingdomsUnitDef kind{};
        kind.corpse = c.type_corpse;
        kind.stone = c.type_stone;
        kind.frozen = c.type_ice;
        kind.corpse_adjust_x = c.type_dx;
        kind.corpse_adjust_z = c.type_dz;
        kind.trait_flags = c.type_flags;
        std::array<map::MapPlot, 16> plots{};
        for (auto& plot : plots)
            plot.feature = map::feature_none;
        plots[5].height = c.grid_height;
        std::array<KingdomsFeature, 4> defs{};
        for (auto& def : defs)
            def.footprint_x = def.footprint_z = 1;
        defs[0].dead_feature = c.defs_next;
        defs[1].dead_feature = c.defs_later;
        defs[0].decompose_time = c.defs_duration;
        defs[1].decompose_time = c.defs_second;
        defs[2].decompose_time = c.defs_third;
        defs[3].decompose_time = c.defs_fourth;
        FeatureAnimation slot{};
        slot.next = slot.prev = -1;
        slot.velocity_y = c.slot_vy;
        slot.velocity_z = c.slot_vz;
        FeatureAnimation expected = slot;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& delta = remains_changes[c.first_change + i];
            OA_CHECK(delta.buffer == remains_slot);
            reinterpret_cast<uint8_t*>(&expected)[delta.offset] = delta.value;
        }
        const auto* call = c.call_count ? &remains_calls[c.first_call] : nullptr;
        if (call && call->result.buffer != remains_slot)
            for (auto& def : defs)
                def.flags |= OA_KINGDOMS_FEATURE_PICTURE;

        struct Trace {
            uint32_t stamps{}, models{}, bounds{};
        } trace;

        FeatureObjects objects{*game, plots, defs, {&slot, 1}};
        objects.hooks.context = &trace;
        objects.hooks.stamp = [](void* context, uint32_t, uint32_t) {
            ++static_cast<Trace*>(context)->stamps;
        };
        objects.hooks.create_model = [](void* context, oa_ref32, oa_ref32) {
            return ++static_cast<Trace*>(context)->models;
        };
        objects.hooks.bind_bounds = [](void* context, oa_ref32, const FeatureBounds&) {
            ++static_cast<Trace*>(context)->bounds;
        };
        sim_place_unit_remains(
            objects,
            unit,
            kind,
            c.level,
            c.effect,
            static_cast<uint8_t>(c.stone),
            static_cast<uint8_t>(c.ice)
        );
        OA_CHECK(trace.stamps == (call ? 1u : 0u));
        OA_CHECK(trace.models == (call && call->result.buffer == remains_slot ? 1u : 0u));
        OA_CHECK(trace.bounds == trace.models);
        if (!call)
            continue;
        OA_CHECK(call->called == remains_calls_place && call->arguments[0].buffer == remains_grid);
        const auto& plot =
            plots.at(static_cast<size_t>(call->arguments[0].offset) / sizeof(map::MapPlot));
        OA_CHECK(plot.feature == choices.at(used++));
        OA_CHECK(plot.metal == static_cast<uint8_t>(call->arguments[4].offset));
        if (call->result.buffer != remains_slot)
            continue;
        OA_CHECK(slot.definition == plot.feature);
        OA_CHECK(slot.pos_x == c.unit_x && slot.pos_y == c.unit_y && slot.pos_z == c.unit_z);
        OA_CHECK(
            static_cast<uint16_t>(slot.angle_xy) == c.unit_bank &&
            static_cast<uint16_t>(slot.angle_xz) == c.unit_heading &&
            static_cast<uint16_t>(slot.angle_yz) == c.unit_pitch
        );
        OA_CHECK(slot.velocity_y == expected.velocity_y && slot.velocity_z == expected.velocity_z);
        OA_CHECK(
            slot.sink_ticks == expected.sink_ticks && slot.decompose_time == expected.decompose_time
        );
    }
    OA_CHECK(used == choices.size());
}

} // namespace

int main() {
    check_lookup();
    check_centre();
    check_take();
    check_remove();
    check_remains();
    check_place();
    return oa::test::check_exit_status();
}
