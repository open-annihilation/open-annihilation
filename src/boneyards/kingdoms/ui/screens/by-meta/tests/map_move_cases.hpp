// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the map window, its keys, its flash and its tint do, one recorded case
// after another.
#pragma once

#include "oa/test/reference_cases.hpp"

#include <cstdint>

namespace oa::test::map_move {

// clang-format off
inline constexpr oa::test::ReferenceCases map_move_cases_file{"src/boneyards/kingdoms/ui/screens/by-meta/tests/cases/map_move_cases.txt"};

enum PanViewBuffer : int8_t { pan_view_console, pan_view_border, pan_view_grid, pan_view_controls, pan_view_desk };

struct PanViewCase {
    const char* name{};
    oa::test::Ref object{};
    oa::test::Ref console_grid{};
    uint32_t console_map_width{};
    uint32_t console_map_height{};
    uint32_t console_small_width{};
    uint32_t console_small_height{};
    uint32_t console_view_width{};
    uint32_t console_view_height{};
    uint32_t console_view_x{};
    uint32_t console_view_y{};
    uint32_t console_keep_tint{};
    uint8_t console_red{};
    uint8_t console_green{};
    uint8_t console_blue{};
    uint32_t console_changes_left{};
    uint32_t console_wait{};
    /// Bit pattern.
    uint32_t console_speed{};
    oa::test::Ref console_border{};
    oa::test::Ref console_regions[8]{};
    oa::test::Ref desk_under_pointer{};
    oa::test::Ref shown{};
    oa::test::Ref desktop{};
    /// Index into pan_view_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pan_view_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PanViewCalled : uint8_t { pan_view_calls_visible, pan_view_calls_redraw, pan_view_calls_move_border };

inline const auto& pan_view_cases = map_move_cases_file.cases<PanViewCase, 79>("pan_view");
inline const auto& pan_view_changes = map_move_cases_file.changes<377>("pan_view");
inline const auto& pan_view_calls = map_move_cases_file.calls<PanViewCalled, 3, 215>("pan_view");


enum StepFlashBuffer : int8_t { step_flash_console, step_flash_border, step_flash_grid, step_flash_controls, step_flash_desk };

struct StepFlashCase {
    const char* name{};
    oa::test::Ref object{};
    oa::test::Ref console_grid{};
    uint32_t console_map_width{};
    uint32_t console_map_height{};
    uint32_t console_small_width{};
    uint32_t console_small_height{};
    uint32_t console_view_width{};
    uint32_t console_view_height{};
    uint32_t console_view_x{};
    uint32_t console_view_y{};
    uint32_t console_keep_tint{};
    uint8_t console_red{};
    uint8_t console_green{};
    uint8_t console_blue{};
    uint32_t console_changes_left{};
    uint32_t console_wait{};
    /// Bit pattern.
    uint32_t console_speed{};
    oa::test::Ref console_border{};
    oa::test::Ref console_regions[8]{};
    oa::test::Ref desk_under_pointer{};
    oa::test::Ref shown{};
    oa::test::Ref desktop{};
    /// Index into step_flash_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into step_flash_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StepFlashCalled : uint8_t { step_flash_calls_visible, step_flash_calls_redraw, step_flash_calls_move_border };

inline const auto& step_flash_cases = map_move_cases_file.cases<StepFlashCase, 70>("step_flash");
inline const auto& step_flash_changes = map_move_cases_file.changes<114>("step_flash");
inline const auto& step_flash_calls = map_move_cases_file.calls<StepFlashCalled, 2, 78>("step_flash");


enum MapKeyBuffer : int8_t { map_key_console, map_key_border, map_key_grid, map_key_event, map_key_territory, map_key_list };

struct MapKeyCase {
    const char* name{};
    oa::test::Ref object{};
    oa::test::Ref key{};
    oa::test::Ref console_grid{};
    uint32_t console_map_width{};
    uint32_t console_map_height{};
    uint32_t console_small_width{};
    uint32_t console_small_height{};
    uint32_t console_view_width{};
    uint32_t console_view_height{};
    uint32_t console_view_x{};
    uint32_t console_view_y{};
    uint32_t console_keep_tint{};
    uint8_t console_red{};
    uint8_t console_green{};
    uint8_t console_blue{};
    uint32_t console_changes_left{};
    uint32_t console_wait{};
    /// Bit pattern.
    uint32_t console_speed{};
    oa::test::Ref console_border{};
    int32_t console_selected{};
    uint32_t event_code{};
    uint32_t territory_fire_x{};
    uint32_t territory_fire_y{};
    oa::test::Ref list_territories[4]{};
    oa::test::Ref shown{};
    oa::test::Ref map{};
    uint32_t result{};
    /// Index into map_key_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into map_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MapKeyCalled : uint8_t { map_key_calls_redraw, map_key_calls_move_border, map_key_calls_aim };

inline const auto& map_key_cases = map_move_cases_file.cases<MapKeyCase, 84>("map_key");
inline const auto& map_key_changes = map_move_cases_file.changes<47>("map_key");
inline const auto& map_key_calls = map_move_cases_file.calls<MapKeyCalled, 3, 88>("map_key");


enum TintTerritoryBuffer : int8_t { tint_territory_console, tint_territory_territory, tint_territory_list, tint_territory_rows, tint_territory_pixels, tint_territory_window };

struct TintTerritoryCase {
    const char* name{};
    oa::test::Ref object{};
    uint32_t territory_index{};
    oa::test::Ref console_rows{};
    uint32_t console_map_width{};
    uint32_t console_map_height{};
    uint32_t console_view_width{};
    uint32_t console_view_height{};
    uint32_t console_view_x{};
    uint32_t console_view_y{};
    uint8_t console_red{};
    uint8_t console_green{};
    uint8_t console_blue{};
    uint32_t console_tile_width{};
    uint32_t console_tile_height{};
    oa::test::Ref console_tile{};
    uint32_t territory_fire_x{};
    uint32_t territory_fire_y{};
    oa::test::Ref list_territories{};
    oa::test::Ref rows_refs[14]{};
    oa::test::Ref map{};
    uint8_t result{};
    /// Index into tint_territory_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& tint_territory_cases = map_move_cases_file.cases<TintTerritoryCase, 8>("tint_territory");
inline const auto& tint_territory_changes = map_move_cases_file.changes<240>("tint_territory");


enum TintBelowBuffer : int8_t { tint_below_console, tint_below_territory, tint_below_list, tint_below_rows, tint_below_pixels, tint_below_window };

struct TintBelowCase {
    const char* name{};
    oa::test::Ref object{};
    uint32_t territory_index{};
    oa::test::Ref console_rows{};
    uint32_t console_map_width{};
    uint32_t console_map_height{};
    uint32_t console_view_width{};
    uint32_t console_view_height{};
    uint32_t console_view_x{};
    uint32_t console_view_y{};
    uint8_t console_red{};
    uint8_t console_green{};
    uint8_t console_blue{};
    uint32_t console_tile_width{};
    uint32_t console_tile_height{};
    oa::test::Ref console_tile{};
    uint32_t territory_fire_x{};
    uint32_t territory_fire_y{};
    oa::test::Ref list_territories{};
    oa::test::Ref rows_refs[205]{};
    oa::test::Ref map{};
    uint8_t result{};
    /// Index into tint_below_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& tint_below_cases = map_move_cases_file.cases<TintBelowCase, 2>("tint_below");
inline const auto& tint_below_changes = map_move_cases_file.changes<8>("tint_below");

// clang-format on

} // namespace oa::test::map_move
