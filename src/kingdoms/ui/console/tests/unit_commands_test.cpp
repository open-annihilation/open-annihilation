// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/console/unit_commands.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/defs_misc.hpp"
#include "oa/kingdoms/ui/console/commands.hpp"
#include "oa/kingdoms/ui/hud/unit_card.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace {

namespace ui = oa::kingdoms::ui::console;
namespace misc = oa::kingdoms::data::defs_misc;
namespace fs = std::filesystem;

// clang-format off
// Reference cases, generated: set ryynkqkwrq, 1 case. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UnitTableRef {
    int8_t buffer{};
    int64_t offset{};
};
struct UnitTableCase {
    /// Index into unit_table_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr UnitTableCase unit_table_cases[] = {
    {0, 45},
};
enum UnitTableCalled : uint8_t { unit_table_calls_command, unit_table_calls_keys };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UnitTableCall {
    UnitTableCalled called{};
    uint8_t argument_count{};
    UnitTableRef arguments[3]{};
    UnitTableRef result{};
};
inline constexpr UnitTableCall unit_table_calls[] = {
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 16}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {unit_table_calls_command, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {unit_table_calls_keys, 0, {}, {-1, 0}},
};
// End of reference cases ryynkqkwrq.
// Reference cases, generated: set yqsqthnmph, 10 cases. Do not edit by hand.
enum UnitKeysBuffer : int8_t { unit_keys_source, unit_keys_file_text, unit_keys_missing, unit_keys_found, unit_keys_key_entry };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UnitKeysRef {
    int8_t buffer{};
    int64_t offset{};
};
struct UnitKeysCase {
    uint8_t source_loose{};
    uint8_t source_mounted{};
    uint8_t source_length{};
    uint16_t source_bits{};
    uint8_t source_letter{};
    int32_t last_code{};
    /// Index into unit_keys_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr UnitKeysCase unit_keys_cases[] = {
    {0u, 0u, 6u, 0u, 0u, -1, 0, 6},
    {0u, 1u, 6u, 0u, 0u, -1, 6, 7},
    {0u, 2u, 6u, 0u, 0u, -1, 13, 13},
    {2u, 2u, 6u, 31u, 0u, -1, 26, 19},
    {1u, 2u, 6u, 33u, 97u, -1, 45, 30},
    {2u, 2u, 6u, 38u, 98u, -1, 75, 31},
    {2u, 0u, 6u, 63u, 99u, -1, 106, 43},
    {2u, 2u, 6u, 0u, 100u, -1, 149, 19},
    {1u, 1u, 6u, 1u, 101u, -1, 168, 16},
    {0u, 2u, 6u, 32u, 102u, -1, 184, 17},
};
enum UnitKeysCalled : uint8_t { unit_keys_calls_clear_keys, unit_keys_calls_begin_file, unit_keys_calls_open_loose, unit_keys_calls_seek, unit_keys_calls_size, unit_keys_calls_acquire, unit_keys_calls_read, unit_keys_calls_close, unit_keys_calls_parse, unit_keys_calls_section, unit_keys_calls_release, unit_keys_calls_path, unit_keys_calls_game_data, unit_keys_calls_command_text, unit_keys_calls_end_key, unit_keys_calls_find_key, unit_keys_calls_insert, unit_keys_calls_assign, unit_keys_calls_finish };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UnitKeysCall {
    UnitKeysCalled called{};
    uint8_t argument_count{};
    UnitKeysRef arguments[5]{};
    UnitKeysRef result{};
};
inline constexpr UnitKeysCall unit_keys_calls[] = {
    {unit_keys_calls_clear_keys, 1, {{-3, 0}}, {-1, 0}},
    {unit_keys_calls_begin_file, 1, {{-2, 0}}, {-1, 0}},
    {unit_keys_calls_open_loose, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_game_data, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {unit_keys_calls_finish, 1, {{-2, 0}}, {-1, 0}},
    {unit_keys_calls_clear_keys, 1, {{-3, 0}}, {-1, 0}},
    {unit_keys_calls_begin_file, 1, {{-2, 0}}, {-1, 0}},
    {unit_keys_calls_open_loose, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_game_data, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {unit_keys_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_finish, 1, {{-2, 0}}, {-1, 0}},
    {unit_keys_calls_clear_keys, 1, {{-3, 0}}, {-1, 0}},
    {unit_keys_calls_begin_file, 1, {{-2, 0}}, {-1, 0}},
    {unit_keys_calls_open_loose, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_game_data, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {unit_keys_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_finish, 1, {{-2, 0}}, {-1, 0}},
    {unit_keys_calls_clear_keys, 1, {{-3, 0}}, {-1, 0}},
    {unit_keys_calls_begin_file, 1, {{-2, 0}}, {-1, 0}},
    {unit_keys_calls_open_loose, 2, {{-3, 0}, {-3, 0}}, {-1, 2}},
    {unit_keys_calls_seek, 3, {{-1, 2}, {-1, 0}, {-1, 2}}, {-1, 0}},
    {unit_keys_calls_size, 1, {{-1, 2}}, {-1, 8}},
    {unit_keys_calls_seek, 3, {{-1, 2}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unit_keys_calls_acquire, 1, {{-1, 9}}, {unit_keys_file_text, 0}},
    {unit_keys_calls_read, 4, {{unit_keys_file_text, 0}, {-1, 1}, {-1, 8}, {-1, 2}}, {-1, 8}},
    {unit_keys_calls_close, 1, {{-1, 2}}, {-1, 0}},
    {unit_keys_calls_parse, 5, {{-2, 0}, {unit_keys_file_text, 0}, {-1, 8}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_release, 1, {{unit_keys_file_text, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_finish, 1, {{-2, 0}}, {-1, 0}},
    {unit_keys_calls_clear_keys, 1, {{-3, 0}}, {-1, 0}},
    {unit_keys_calls_begin_file, 1, {{-2, 0}}, {-1, 0}},
    {unit_keys_calls_open_loose, 2, {{-3, 0}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_seek, 3, {{-1, 1}, {-1, 0}, {-1, 2}}, {-1, 0}},
    {unit_keys_calls_size, 1, {{-1, 1}}, {-1, 8}},
    {unit_keys_calls_seek, 3, {{-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unit_keys_calls_acquire, 1, {{-1, 9}}, {unit_keys_file_text, 0}},
    {unit_keys_calls_read, 4, {{unit_keys_file_text, 0}, {-1, 1}, {-1, 8}, {-1, 1}}, {-1, 8}},
    {unit_keys_calls_close, 1, {{-1, 1}}, {-1, 0}},
    {unit_keys_calls_parse, 5, {{-2, 0}, {unit_keys_file_text, 0}, {-1, 8}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_release, 1, {{unit_keys_file_text, 0}}, {-1, 0}},
    {unit_keys_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_game_data, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {unit_keys_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_end_key, 2, {{-3, 0}, {-2, 0}}, {unit_keys_missing, 0}},
    {unit_keys_calls_find_key, 3, {{-3, 0}, {-2, 0}, {-3, 0}}, {unit_keys_found, 0}},
    {unit_keys_calls_insert, 2, {{-3, 0}, {-3, 0}}, {unit_keys_key_entry, 0}},
    {unit_keys_calls_assign, 2, {{unit_keys_key_entry, 0}, {-2, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_end_key, 2, {{-3, 0}, {-2, 0}}, {unit_keys_missing, 0}},
    {unit_keys_calls_find_key, 3, {{-3, 0}, {-2, 0}, {-3, 0}}, {unit_keys_found, 0}},
    {unit_keys_calls_insert, 2, {{-3, 0}, {-3, 0}}, {unit_keys_key_entry, 0}},
    {unit_keys_calls_assign, 2, {{unit_keys_key_entry, 0}, {-2, 0}}, {-1, 0}},
    {unit_keys_calls_finish, 1, {{-2, 0}}, {-1, 0}},
    {unit_keys_calls_clear_keys, 1, {{-3, 0}}, {-1, 0}},
    {unit_keys_calls_begin_file, 1, {{-2, 0}}, {-1, 0}},
    {unit_keys_calls_open_loose, 2, {{-3, 0}, {-3, 0}}, {-1, 2}},
    {unit_keys_calls_seek, 3, {{-1, 2}, {-1, 0}, {-1, 2}}, {-1, 0}},
    {unit_keys_calls_size, 1, {{-1, 2}}, {-1, 8}},
    {unit_keys_calls_seek, 3, {{-1, 2}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unit_keys_calls_acquire, 1, {{-1, 9}}, {unit_keys_file_text, 0}},
    {unit_keys_calls_read, 4, {{unit_keys_file_text, 0}, {-1, 1}, {-1, 8}, {-1, 2}}, {-1, 8}},
    {unit_keys_calls_close, 1, {{-1, 2}}, {-1, 0}},
    {unit_keys_calls_parse, 5, {{-2, 0}, {unit_keys_file_text, 0}, {-1, 8}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_release, 1, {{unit_keys_file_text, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_end_key, 2, {{-3, 0}, {-2, 0}}, {unit_keys_missing, 0}},
    {unit_keys_calls_find_key, 3, {{-3, 0}, {-2, 0}, {-3, 0}}, {unit_keys_found, 0}},
    {unit_keys_calls_insert, 2, {{-3, 0}, {-3, 0}}, {unit_keys_key_entry, 0}},
    {unit_keys_calls_assign, 2, {{unit_keys_key_entry, 0}, {-2, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_end_key, 2, {{-3, 0}, {-2, 0}}, {unit_keys_missing, 0}},
    {unit_keys_calls_find_key, 3, {{-3, 0}, {-2, 0}, {-3, 0}}, {unit_keys_found, 0}},
    {unit_keys_calls_insert, 2, {{-3, 0}, {-3, 0}}, {unit_keys_key_entry, 0}},
    {unit_keys_calls_assign, 2, {{unit_keys_key_entry, 0}, {-2, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_end_key, 2, {{-3, 0}, {-2, 0}}, {unit_keys_missing, 0}},
    {unit_keys_calls_find_key, 3, {{-3, 0}, {-2, 0}, {-3, 0}}, {unit_keys_found, 0}},
    {unit_keys_calls_insert, 2, {{-3, 0}, {-3, 0}}, {unit_keys_key_entry, 0}},
    {unit_keys_calls_assign, 2, {{unit_keys_key_entry, 0}, {-2, 0}}, {-1, 0}},
    {unit_keys_calls_finish, 1, {{-2, 0}}, {-1, 0}},
    {unit_keys_calls_clear_keys, 1, {{-3, 0}}, {-1, 0}},
    {unit_keys_calls_begin_file, 1, {{-2, 0}}, {-1, 0}},
    {unit_keys_calls_open_loose, 2, {{-3, 0}, {-3, 0}}, {-1, 2}},
    {unit_keys_calls_seek, 3, {{-1, 2}, {-1, 0}, {-1, 2}}, {-1, 0}},
    {unit_keys_calls_size, 1, {{-1, 2}}, {-1, 8}},
    {unit_keys_calls_seek, 3, {{-1, 2}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unit_keys_calls_acquire, 1, {{-1, 9}}, {unit_keys_file_text, 0}},
    {unit_keys_calls_read, 4, {{unit_keys_file_text, 0}, {-1, 1}, {-1, 8}, {-1, 2}}, {-1, 8}},
    {unit_keys_calls_close, 1, {{-1, 2}}, {-1, 0}},
    {unit_keys_calls_parse, 5, {{-2, 0}, {unit_keys_file_text, 0}, {-1, 8}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_release, 1, {{unit_keys_file_text, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_end_key, 2, {{-3, 0}, {-2, 0}}, {unit_keys_missing, 0}},
    {unit_keys_calls_find_key, 3, {{-3, 0}, {-2, 0}, {-3, 0}}, {unit_keys_found, 0}},
    {unit_keys_calls_insert, 2, {{-3, 0}, {-3, 0}}, {unit_keys_key_entry, 0}},
    {unit_keys_calls_assign, 2, {{unit_keys_key_entry, 0}, {-2, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_end_key, 2, {{-3, 0}, {-2, 0}}, {unit_keys_missing, 0}},
    {unit_keys_calls_find_key, 3, {{-3, 0}, {-2, 0}, {-3, 0}}, {unit_keys_found, 0}},
    {unit_keys_calls_insert, 2, {{-3, 0}, {-3, 0}}, {unit_keys_key_entry, 0}},
    {unit_keys_calls_assign, 2, {{unit_keys_key_entry, 0}, {-2, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_end_key, 2, {{-3, 0}, {-2, 0}}, {unit_keys_missing, 0}},
    {unit_keys_calls_find_key, 3, {{-3, 0}, {-2, 0}, {-3, 0}}, {unit_keys_found, 0}},
    {unit_keys_calls_insert, 2, {{-3, 0}, {-3, 0}}, {unit_keys_key_entry, 0}},
    {unit_keys_calls_assign, 2, {{unit_keys_key_entry, 0}, {-2, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_end_key, 2, {{-3, 0}, {-2, 0}}, {unit_keys_missing, 0}},
    {unit_keys_calls_find_key, 3, {{-3, 0}, {-2, 0}, {-3, 0}}, {unit_keys_found, 0}},
    {unit_keys_calls_insert, 2, {{-3, 0}, {-3, 0}}, {unit_keys_key_entry, 0}},
    {unit_keys_calls_assign, 2, {{unit_keys_key_entry, 0}, {-2, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_end_key, 2, {{-3, 0}, {-2, 0}}, {unit_keys_missing, 0}},
    {unit_keys_calls_find_key, 3, {{-3, 0}, {-2, 0}, {-3, 0}}, {unit_keys_found, 0}},
    {unit_keys_calls_insert, 2, {{-3, 0}, {-3, 0}}, {unit_keys_key_entry, 0}},
    {unit_keys_calls_assign, 2, {{unit_keys_key_entry, 0}, {-2, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_end_key, 2, {{-3, 0}, {-2, 0}}, {unit_keys_missing, 0}},
    {unit_keys_calls_find_key, 3, {{-3, 0}, {-2, 0}, {-3, 0}}, {unit_keys_found, 0}},
    {unit_keys_calls_insert, 2, {{-3, 0}, {-3, 0}}, {unit_keys_key_entry, 0}},
    {unit_keys_calls_assign, 2, {{unit_keys_key_entry, 0}, {-2, 0}}, {-1, 0}},
    {unit_keys_calls_finish, 1, {{-2, 0}}, {-1, 0}},
    {unit_keys_calls_clear_keys, 1, {{-3, 0}}, {-1, 0}},
    {unit_keys_calls_begin_file, 1, {{-2, 0}}, {-1, 0}},
    {unit_keys_calls_open_loose, 2, {{-3, 0}, {-3, 0}}, {-1, 2}},
    {unit_keys_calls_seek, 3, {{-1, 2}, {-1, 0}, {-1, 2}}, {-1, 0}},
    {unit_keys_calls_size, 1, {{-1, 2}}, {-1, 8}},
    {unit_keys_calls_seek, 3, {{-1, 2}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unit_keys_calls_acquire, 1, {{-1, 9}}, {unit_keys_file_text, 0}},
    {unit_keys_calls_read, 4, {{unit_keys_file_text, 0}, {-1, 1}, {-1, 8}, {-1, 2}}, {-1, 8}},
    {unit_keys_calls_close, 1, {{-1, 2}}, {-1, 0}},
    {unit_keys_calls_parse, 5, {{-2, 0}, {unit_keys_file_text, 0}, {-1, 8}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_release, 1, {{unit_keys_file_text, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_finish, 1, {{-2, 0}}, {-1, 0}},
    {unit_keys_calls_clear_keys, 1, {{-3, 0}}, {-1, 0}},
    {unit_keys_calls_begin_file, 1, {{-2, 0}}, {-1, 0}},
    {unit_keys_calls_open_loose, 2, {{-3, 0}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_seek, 3, {{-1, 1}, {-1, 0}, {-1, 2}}, {-1, 0}},
    {unit_keys_calls_size, 1, {{-1, 1}}, {-1, 8}},
    {unit_keys_calls_seek, 3, {{-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unit_keys_calls_acquire, 1, {{-1, 9}}, {unit_keys_file_text, 0}},
    {unit_keys_calls_read, 4, {{unit_keys_file_text, 0}, {-1, 1}, {-1, 8}, {-1, 1}}, {-1, 8}},
    {unit_keys_calls_close, 1, {{-1, 1}}, {-1, 0}},
    {unit_keys_calls_parse, 5, {{-2, 0}, {unit_keys_file_text, 0}, {-1, 8}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_release, 1, {{unit_keys_file_text, 0}}, {-1, 0}},
    {unit_keys_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_game_data, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {unit_keys_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_finish, 1, {{-2, 0}}, {-1, 0}},
    {unit_keys_calls_clear_keys, 1, {{-3, 0}}, {-1, 0}},
    {unit_keys_calls_begin_file, 1, {{-2, 0}}, {-1, 0}},
    {unit_keys_calls_open_loose, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_game_data, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {unit_keys_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 0}},
    {unit_keys_calls_command_text, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 500}, {-3, 0}}, {-1, 1}},
    {unit_keys_calls_end_key, 2, {{-3, 0}, {-2, 0}}, {unit_keys_missing, 0}},
    {unit_keys_calls_find_key, 3, {{-3, 0}, {-2, 0}, {-3, 0}}, {unit_keys_found, 0}},
    {unit_keys_calls_insert, 2, {{-3, 0}, {-3, 0}}, {unit_keys_key_entry, 0}},
    {unit_keys_calls_assign, 2, {{unit_keys_key_entry, 0}, {-2, 0}}, {-1, 0}},
    {unit_keys_calls_finish, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases yqsqthnmph.
// Reference cases, generated: set rqnxyyrpvr, 9 cases. Do not edit by hand.
enum BoundKeyBuffer : int8_t { bound_key_missing, bound_key_found, bound_key_binding, bound_key_text, bound_key_work };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BoundKeyRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BoundKeyCase {
    const char* name{};
    int32_t code{};
    uint32_t found_slot{};
    BoundKeyRef binding_data{};
    uint32_t binding_length{};
    uint32_t binding_room{};
    uint8_t text_chars[36]{};
    /// Index into bound_key_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bound_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BoundKeyCase bound_key_cases[] = {
    {"missing", -1, 0u, {bound_key_text, 1}, 0u, 63u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0, 0, 0, 2},
    {"one", 97, 1u, {bound_key_text, 1}, 16u, 63u, {85u, 110u, 105u, 116u, 67u, 111u, 109u, 109u, 97u, 110u, 100u, 32u, 77u, 111u, 118u, 101u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0, 0, 2, 4},
    {"two", 353, 1u, {bound_key_text, 1}, 33u, 63u, {85u, 110u, 105u, 116u, 67u, 111u, 109u, 109u, 97u, 110u, 100u, 32u, 77u, 111u, 118u, 101u, 44u, 85u, 110u, 105u, 116u, 67u, 111u, 109u, 109u, 97u, 110u, 100u, 32u, 83u, 116u, 111u, 112u, 0u, 0u, 0u}, 0, 48, 6, 9},
    {"duplicate", 161, 1u, {bound_key_text, 1}, 27u, 63u, {85u, 110u, 105u, 116u, 67u, 111u, 109u, 109u, 97u, 110u, 100u, 32u, 65u, 44u, 85u, 110u, 105u, 116u, 67u, 111u, 109u, 109u, 97u, 110u, 100u, 32u, 65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 48, 39, 15, 9},
    {"three", 407, 1u, {bound_key_text, 1}, 5u, 63u, {65u, 44u, 66u, 44u, 67u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 87, 5, 24, 12},
    {"space", 115, 1u, {bound_key_text, 1}, 8u, 63u, {65u, 44u, 32u, 66u, 32u, 32u, 44u, 67u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 92, 11, 36, 12},
    {"empty", 145, 1u, {bound_key_text, 1}, 6u, 63u, {44u, 65u, 44u, 44u, 66u, 44u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 103, 4, 48, 14},
    {"commas", 146, 1u, {bound_key_text, 1}, 2u, 63u, {44u, 44u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 107, 0, 62, 8},
    {"quoted", 396, 1u, {bound_key_text, 1}, 9u, 63u, {65u, 32u, 34u, 120u, 44u, 121u, 34u, 44u, 67u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 107, 13, 70, 12},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BoundKeyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BoundKeyChange bound_key_changes[] = {
    {bound_key_work, 1, 0x55},
    {bound_key_work, 2, 0x6e},
    {bound_key_work, 3, 0x69},
    {bound_key_work, 4, 0x74},
    {bound_key_work, 5, 0x43},
    {bound_key_work, 6, 0x6f},
    {bound_key_work, 7, 0x6d},
    {bound_key_work, 8, 0x6d},
    {bound_key_work, 9, 0x61},
    {bound_key_work, 10, 0x6e},
    {bound_key_work, 11, 0x64},
    {bound_key_work, 12, 0x20},
    {bound_key_work, 13, 0x4d},
    {bound_key_work, 14, 0x6f},
    {bound_key_work, 15, 0x76},
    {bound_key_work, 16, 0x65},
    {bound_key_work, 97, 0x55},
    {bound_key_work, 98, 0x6e},
    {bound_key_work, 99, 0x69},
    {bound_key_work, 100, 0x74},
    {bound_key_work, 101, 0x43},
    {bound_key_work, 102, 0x6f},
    {bound_key_work, 103, 0x6d},
    {bound_key_work, 104, 0x6d},
    {bound_key_work, 105, 0x61},
    {bound_key_work, 106, 0x6e},
    {bound_key_work, 107, 0x64},
    {bound_key_work, 108, 0x20},
    {bound_key_work, 109, 0x53},
    {bound_key_work, 110, 0x74},
    {bound_key_work, 111, 0x6f},
    {bound_key_work, 112, 0x70},
    {bound_key_work, 114, 0x55},
    {bound_key_work, 115, 0x6e},
    {bound_key_work, 116, 0x69},
    {bound_key_work, 117, 0x74},
    {bound_key_work, 118, 0x43},
    {bound_key_work, 119, 0x6f},
    {bound_key_work, 120, 0x6d},
    {bound_key_work, 121, 0x6d},
    {bound_key_work, 122, 0x61},
    {bound_key_work, 123, 0x6e},
    {bound_key_work, 124, 0x64},
    {bound_key_work, 125, 0x20},
    {bound_key_work, 126, 0x53},
    {bound_key_work, 127, 0x74},
    {bound_key_work, 128, 0x6f},
    {bound_key_work, 129, 0x70},
    {bound_key_work, 1, 0x55},
    {bound_key_work, 2, 0x6e},
    {bound_key_work, 3, 0x69},
    {bound_key_work, 4, 0x74},
    {bound_key_work, 5, 0x43},
    {bound_key_work, 6, 0x6f},
    {bound_key_work, 7, 0x6d},
    {bound_key_work, 8, 0x6d},
    {bound_key_work, 9, 0x61},
    {bound_key_work, 10, 0x6e},
    {bound_key_work, 11, 0x64},
    {bound_key_work, 12, 0x20},
    {bound_key_work, 13, 0x41},
    {bound_key_work, 97, 0x55},
    {bound_key_work, 98, 0x6e},
    {bound_key_work, 99, 0x69},
    {bound_key_work, 100, 0x74},
    {bound_key_work, 101, 0x43},
    {bound_key_work, 102, 0x6f},
    {bound_key_work, 103, 0x6d},
    {bound_key_work, 104, 0x6d},
    {bound_key_work, 105, 0x61},
    {bound_key_work, 106, 0x6e},
    {bound_key_work, 107, 0x64},
    {bound_key_work, 108, 0x20},
    {bound_key_work, 109, 0x41},
    {bound_key_work, 111, 0x55},
    {bound_key_work, 112, 0x6e},
    {bound_key_work, 113, 0x69},
    {bound_key_work, 114, 0x74},
    {bound_key_work, 115, 0x43},
    {bound_key_work, 116, 0x6f},
    {bound_key_work, 117, 0x6d},
    {bound_key_work, 118, 0x6d},
    {bound_key_work, 119, 0x61},
    {bound_key_work, 120, 0x6e},
    {bound_key_work, 121, 0x64},
    {bound_key_work, 122, 0x20},
    {bound_key_work, 123, 0x41},
    {bound_key_work, 1, 0x41},
    {bound_key_work, 97, 0x43},
    {bound_key_work, 99, 0x43},
    {bound_key_work, 101, 0x43},
    {bound_key_work, 193, 0x42},
    {bound_key_work, 1, 0x41},
    {bound_key_work, 97, 0x43},
    {bound_key_work, 99, 0x20},
    {bound_key_work, 100, 0x20},
    {bound_key_work, 101, 0x2c},
    {bound_key_work, 102, 0x43},
    {bound_key_work, 104, 0x43},
    {bound_key_work, 193, 0x20},
    {bound_key_work, 194, 0x42},
    {bound_key_work, 195, 0x20},
    {bound_key_work, 196, 0x20},
    {bound_key_work, 2, 0x2c},
    {bound_key_work, 5, 0x2c},
    {bound_key_work, 97, 0x41},
    {bound_key_work, 193, 0x42},
    {bound_key_work, 1, 0x41},
    {bound_key_work, 2, 0x20},
    {bound_key_work, 3, 0x22},
    {bound_key_work, 4, 0x78},
    {bound_key_work, 97, 0x43},
    {bound_key_work, 99, 0x2c},
    {bound_key_work, 100, 0x43},
    {bound_key_work, 102, 0x79},
    {bound_key_work, 103, 0x22},
    {bound_key_work, 104, 0x2c},
    {bound_key_work, 105, 0x43},
    {bound_key_work, 193, 0x79},
    {bound_key_work, 194, 0x22},
};
enum BoundKeyCalled : uint8_t { bound_key_calls_last, bound_key_calls_lookup, bound_key_calls_get, bound_key_calls_allocate, bound_key_calls_release, bound_key_calls_execute };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BoundKeyCall {
    BoundKeyCalled called{};
    uint8_t argument_count{};
    BoundKeyRef arguments[3]{};
    BoundKeyRef result{};
};
inline constexpr BoundKeyCall bound_key_calls[] = {
    {bound_key_calls_last, 2, {{-3, 0}, {-2, 0}}, {bound_key_missing, 0}},
    {bound_key_calls_lookup, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {bound_key_found, 0}},
    {bound_key_calls_last, 2, {{-3, 0}, {-2, 0}}, {bound_key_missing, 0}},
    {bound_key_calls_lookup, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {bound_key_found, 0}},
    {bound_key_calls_get, 2, {{-3, 0}, {-2, 0}}, {bound_key_binding, 0}},
    {bound_key_calls_execute, 2, {{bound_key_text, 1}, {-1, 0}}, {-1, 0}},
    {bound_key_calls_last, 2, {{-3, 0}, {-2, 0}}, {bound_key_missing, 0}},
    {bound_key_calls_lookup, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {bound_key_found, 0}},
    {bound_key_calls_get, 2, {{-3, 0}, {-2, 0}}, {bound_key_binding, 0}},
    {bound_key_calls_allocate, 1, {{-1, 33}}, {bound_key_work, 0}},
    {bound_key_calls_execute, 2, {{bound_key_work, 1}, {-1, 0}}, {-1, 0}},
    {bound_key_calls_allocate, 1, {{-1, 65}}, {bound_key_work, 96}},
    {bound_key_calls_release, 1, {{bound_key_work, 0}}, {-1, 0}},
    {bound_key_calls_execute, 2, {{bound_key_work, 97}, {-1, 0}}, {-1, 0}},
    {bound_key_calls_release, 1, {{bound_key_work, 96}}, {-1, 0}},
    {bound_key_calls_last, 2, {{-3, 0}, {-2, 0}}, {bound_key_missing, 0}},
    {bound_key_calls_lookup, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {bound_key_found, 0}},
    {bound_key_calls_get, 2, {{-3, 0}, {-2, 0}}, {bound_key_binding, 0}},
    {bound_key_calls_allocate, 1, {{-1, 33}}, {bound_key_work, 0}},
    {bound_key_calls_execute, 2, {{bound_key_work, 1}, {-1, 0}}, {-1, 0}},
    {bound_key_calls_allocate, 1, {{-1, 33}}, {bound_key_work, 96}},
    {bound_key_calls_release, 1, {{bound_key_work, 0}}, {-1, 0}},
    {bound_key_calls_execute, 2, {{bound_key_work, 97}, {-1, 0}}, {-1, 0}},
    {bound_key_calls_release, 1, {{bound_key_work, 96}}, {-1, 0}},
    {bound_key_calls_last, 2, {{-3, 0}, {-2, 0}}, {bound_key_missing, 0}},
    {bound_key_calls_lookup, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {bound_key_found, 0}},
    {bound_key_calls_get, 2, {{-3, 0}, {-2, 0}}, {bound_key_binding, 0}},
    {bound_key_calls_allocate, 1, {{-1, 33}}, {bound_key_work, 0}},
    {bound_key_calls_execute, 2, {{bound_key_work, 1}, {-1, 0}}, {-1, 0}},
    {bound_key_calls_allocate, 1, {{-1, 33}}, {bound_key_work, 96}},
    {bound_key_calls_release, 1, {{bound_key_work, 0}}, {-1, 0}},
    {bound_key_calls_allocate, 1, {{-1, 33}}, {bound_key_work, 192}},
    {bound_key_calls_execute, 2, {{bound_key_work, 193}, {-1, 0}}, {-1, 0}},
    {bound_key_calls_release, 1, {{bound_key_work, 192}}, {-1, 0}},
    {bound_key_calls_execute, 2, {{bound_key_work, 97}, {-1, 0}}, {-1, 0}},
    {bound_key_calls_release, 1, {{bound_key_work, 96}}, {-1, 0}},
    {bound_key_calls_last, 2, {{-3, 0}, {-2, 0}}, {bound_key_missing, 0}},
    {bound_key_calls_lookup, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {bound_key_found, 0}},
    {bound_key_calls_get, 2, {{-3, 0}, {-2, 0}}, {bound_key_binding, 0}},
    {bound_key_calls_allocate, 1, {{-1, 33}}, {bound_key_work, 0}},
    {bound_key_calls_execute, 2, {{bound_key_work, 1}, {-1, 0}}, {-1, 0}},
    {bound_key_calls_allocate, 1, {{-1, 33}}, {bound_key_work, 96}},
    {bound_key_calls_release, 1, {{bound_key_work, 0}}, {-1, 0}},
    {bound_key_calls_allocate, 1, {{-1, 33}}, {bound_key_work, 192}},
    {bound_key_calls_execute, 2, {{bound_key_work, 193}, {-1, 0}}, {-1, 0}},
    {bound_key_calls_release, 1, {{bound_key_work, 192}}, {-1, 0}},
    {bound_key_calls_execute, 2, {{bound_key_work, 97}, {-1, 0}}, {-1, 0}},
    {bound_key_calls_release, 1, {{bound_key_work, 96}}, {-1, 0}},
    {bound_key_calls_last, 2, {{-3, 0}, {-2, 0}}, {bound_key_missing, 0}},
    {bound_key_calls_lookup, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {bound_key_found, 0}},
    {bound_key_calls_get, 2, {{-3, 0}, {-2, 0}}, {bound_key_binding, 0}},
    {bound_key_calls_execute, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {bound_key_calls_allocate, 1, {{-1, 33}}, {bound_key_work, 0}},
    {bound_key_calls_allocate, 1, {{-1, 33}}, {bound_key_work, 96}},
    {bound_key_calls_execute, 2, {{bound_key_work, 97}, {-1, 0}}, {-1, 0}},
    {bound_key_calls_release, 1, {{bound_key_work, 96}}, {-1, 0}},
    {bound_key_calls_execute, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {bound_key_calls_allocate, 1, {{-1, 33}}, {bound_key_work, 192}},
    {bound_key_calls_execute, 2, {{bound_key_work, 193}, {-1, 0}}, {-1, 0}},
    {bound_key_calls_release, 1, {{bound_key_work, 192}}, {-1, 0}},
    {bound_key_calls_execute, 2, {{bound_key_work, 1}, {-1, 0}}, {-1, 0}},
    {bound_key_calls_release, 1, {{bound_key_work, 0}}, {-1, 0}},
    {bound_key_calls_last, 2, {{-3, 0}, {-2, 0}}, {bound_key_missing, 0}},
    {bound_key_calls_lookup, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {bound_key_found, 0}},
    {bound_key_calls_get, 2, {{-3, 0}, {-2, 0}}, {bound_key_binding, 0}},
    {bound_key_calls_execute, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {bound_key_calls_allocate, 1, {{-1, 33}}, {bound_key_work, 0}},
    {bound_key_calls_execute, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {bound_key_calls_execute, 2, {{bound_key_work, 1}, {-1, 0}}, {-1, 0}},
    {bound_key_calls_release, 1, {{bound_key_work, 0}}, {-1, 0}},
    {bound_key_calls_last, 2, {{-3, 0}, {-2, 0}}, {bound_key_missing, 0}},
    {bound_key_calls_lookup, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {bound_key_found, 0}},
    {bound_key_calls_get, 2, {{-3, 0}, {-2, 0}}, {bound_key_binding, 0}},
    {bound_key_calls_allocate, 1, {{-1, 33}}, {bound_key_work, 0}},
    {bound_key_calls_execute, 2, {{bound_key_work, 1}, {-1, 0}}, {-1, 0}},
    {bound_key_calls_allocate, 1, {{-1, 33}}, {bound_key_work, 96}},
    {bound_key_calls_release, 1, {{bound_key_work, 0}}, {-1, 0}},
    {bound_key_calls_allocate, 1, {{-1, 33}}, {bound_key_work, 192}},
    {bound_key_calls_execute, 2, {{bound_key_work, 193}, {-1, 0}}, {-1, 0}},
    {bound_key_calls_release, 1, {{bound_key_work, 192}}, {-1, 0}},
    {bound_key_calls_execute, 2, {{bound_key_work, 97}, {-1, 0}}, {-1, 0}},
    {bound_key_calls_release, 1, {{bound_key_work, 96}}, {-1, 0}},
};
// End of reference cases rqnxyyrpvr.
// Reference cases, generated: set sqnzgtzvpj, 7 cases. Do not edit by hand.
enum EffectiveCheatsBuffer : int8_t { effective_cheats_game, effective_cheats_settings, effective_cheats_mission };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EffectiveCheatsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct EffectiveCheatsCase {
    const char* name{};
    EffectiveCheatsRef rules{};
    EffectiveCheatsRef game_mission{};
    uint8_t settings_enabled{};
    int32_t mission_kind{};
    EffectiveCheatsRef match{};
    uint8_t result{};
};
inline constexpr EffectiveCheatsCase effective_cheats_cases[] = {
    {"absent", {effective_cheats_settings, 0}, {-1, 0}, 1u, 0, {effective_cheats_game, 0}, 0u},
    {"campaign", {effective_cheats_settings, 0}, {effective_cheats_mission, 0}, 1u, 1, {effective_cheats_game, 0}, 0u},
    {"zero", {effective_cheats_settings, 0}, {effective_cheats_mission, 0}, 1u, 0, {effective_cheats_game, 0}, 1u},
    {"off", {effective_cheats_settings, 0}, {effective_cheats_mission, 0}, 0u, 2, {effective_cheats_game, 0}, 0u},
    {"on", {effective_cheats_settings, 0}, {effective_cheats_mission, 0}, 1u, 2, {effective_cheats_game, 0}, 1u},
    {"third", {effective_cheats_settings, 0}, {effective_cheats_mission, 0}, 1u, 3, {effective_cheats_game, 0}, 1u},
    {"full", {effective_cheats_settings, 0}, {effective_cheats_mission, 0}, 1u, 257, {effective_cheats_game, 0}, 1u},
};
// End of reference cases sqnzgtzvpj.
// Reference cases, generated: set shnmmthxzk, 2 cases. Do not edit by hand.
enum AllCommandBuffer : int8_t { all_command_match, all_command_pool, all_command_tokens };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AllCommandRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AllCommandCase {
    const char* name{};
    AllCommandRef line{};
    uint8_t match_seat{};
    AllCommandRef match_begin{};
    AllCommandRef match_last{};
    uint8_t match_mode{};
    uint32_t match_commands{};
    uint32_t pool_flags{};
    int32_t tokens_count{};
    AllCommandRef game{};
    /// Index into all_command_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into all_command_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AllCommandCase all_command_cases[] = {
    {"live", {all_command_tokens, 0}, 0u, {all_command_pool, 0}, {all_command_pool, 0}, 2u, 71u, 16777248u, 1, {all_command_match, 0}, 0, 3, 0, 1},
    {"not-selectable", {all_command_tokens, 0}, 0u, {all_command_pool, 0}, {all_command_pool, 0}, 2u, 71u, 16777216u, 1, {all_command_match, 0}, 3, 2, 1, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AllCommandChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AllCommandChange all_command_changes[] = {
    {all_command_match, 95788, 0x01},
    {all_command_match, 95795, 0x07},
    {all_command_pool, 304, 0x30},
    {all_command_match, 95788, 0x01},
    {all_command_match, 95795, 0x07},
};
enum AllCommandCalled : uint8_t { all_command_calls_refresh };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AllCommandCall {
    AllCommandCalled called{};
    uint8_t argument_count{};
    AllCommandRef arguments[1]{};
    AllCommandRef result{};
};
inline constexpr AllCommandCall all_command_calls[] = {
    {all_command_calls_refresh, 0, {}, {-1, 0}},
    {all_command_calls_refresh, 0, {}, {-1, 0}},
};
// End of reference cases shnmmthxzk.
// Reference cases, generated: set ksgvjznjkk, 2 cases. Do not edit by hand.
enum DesktopSummaryBuffer : int8_t { desktop_summary_panel };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DesktopSummaryRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DesktopSummaryCase {
    const char* name{};
    int32_t panel_count{};
    DesktopSummaryRef result{};
    /// Index into desktop_summary_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DesktopSummaryCase desktop_summary_cases[] = {
    {"none", 0, {desktop_summary_panel, 206}, 0, 4},
    {"group", 37, {desktop_summary_panel, 206}, 4, 4},
};
enum DesktopSummaryCalled : uint8_t { desktop_summary_calls_enter, desktop_summary_calls_find, desktop_summary_calls_cast, desktop_summary_calls_leave };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DesktopSummaryCall {
    DesktopSummaryCalled called{};
    uint8_t argument_count{};
    DesktopSummaryRef arguments[5]{};
    DesktopSummaryRef result{};
};
inline constexpr DesktopSummaryCall desktop_summary_calls[] = {
    {desktop_summary_calls_enter, 1, {{-2, 0}}, {-1, 0}},
    {desktop_summary_calls_find, 2, {{-3, 0}, {-3, 0}}, {desktop_summary_panel, 0}},
    {desktop_summary_calls_cast, 5, {{desktop_summary_panel, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {desktop_summary_panel, 0}},
    {desktop_summary_calls_leave, 1, {{-2, 0}}, {-1, 0}},
    {desktop_summary_calls_enter, 1, {{-2, 0}}, {-1, 0}},
    {desktop_summary_calls_find, 2, {{-3, 0}, {-3, 0}}, {desktop_summary_panel, 0}},
    {desktop_summary_calls_cast, 5, {{desktop_summary_panel, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {desktop_summary_panel, 0}},
    {desktop_summary_calls_leave, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases ksgvjznjkk.
// Reference cases, generated: set knqxvprykj, 6 cases. Do not edit by hand.
enum ApplyCommandBuffer : int8_t { apply_command_panel, apply_command_tokens, apply_command_word };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ApplyCommandRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ApplyCommandCase {
    const char* name{};
    ApplyCommandRef line{};
    int32_t panel_count{};
    ApplyCommandRef tokens_command{};
    int32_t tokens_count{};
    uint8_t word_chars[12]{};
    /// Index into apply_command_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ApplyCommandCase apply_command_cases[] = {
    {"empty", {apply_command_tokens, 0}, 1, {apply_command_word, 0}, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0, 0},
    {"no-argument", {apply_command_tokens, 0}, 1, {apply_command_word, 0}, 1, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0, 0},
    {"attack", {apply_command_tokens, 0}, 1, {apply_command_word, 0}, 2, {65u, 116u, 116u, 97u, 99u, 107u, 0u, 0u, 0u, 0u, 0u, 0u}, 0, 7},
    {"mixed-case", {apply_command_tokens, 0}, 1, {apply_command_word, 0}, 2, {109u, 79u, 118u, 69u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 7, 7},
    {"extra-token", {apply_command_tokens, 0}, 1, {apply_command_word, 0}, 3, {71u, 117u, 97u, 114u, 100u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 14, 7},
    {"unknown", {apply_command_tokens, 0}, 1, {apply_command_word, 0}, 2, {110u, 111u, 110u, 115u, 101u, 110u, 115u, 101u, 0u, 0u, 0u, 0u}, 21, 7},
};
enum ApplyCommandCalled : uint8_t { apply_command_calls_enter, apply_command_calls_find, apply_command_calls_cast, apply_command_calls_leave, apply_command_calls_copy, apply_command_calls_click, apply_command_calls_drop };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ApplyCommandCall {
    ApplyCommandCalled called{};
    uint8_t argument_count{};
    ApplyCommandRef arguments[5]{};
    ApplyCommandRef result{};
};
inline constexpr ApplyCommandCall apply_command_calls[] = {
    {apply_command_calls_enter, 1, {{-2, 0}}, {-1, 0}},
    {apply_command_calls_find, 2, {{-3, 0}, {-3, 0}}, {apply_command_panel, 0}},
    {apply_command_calls_cast, 5, {{apply_command_panel, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {apply_command_panel, 0}},
    {apply_command_calls_leave, 1, {{-2, 0}}, {-1, 0}},
    {apply_command_calls_copy, 2, {{-2, 0}, {apply_command_panel, 206}}, {-1, 0}},
    {apply_command_calls_click, 2, {{-2, 0}, {apply_command_word, 0}}, {-1, 0}},
    {apply_command_calls_drop, 1, {{-2, 0}}, {-1, 0}},
    {apply_command_calls_enter, 1, {{-2, 0}}, {-1, 0}},
    {apply_command_calls_find, 2, {{-3, 0}, {-3, 0}}, {apply_command_panel, 0}},
    {apply_command_calls_cast, 5, {{apply_command_panel, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {apply_command_panel, 0}},
    {apply_command_calls_leave, 1, {{-2, 0}}, {-1, 0}},
    {apply_command_calls_copy, 2, {{-2, 0}, {apply_command_panel, 206}}, {-1, 0}},
    {apply_command_calls_click, 2, {{-2, 0}, {apply_command_word, 0}}, {-1, 0}},
    {apply_command_calls_drop, 1, {{-2, 0}}, {-1, 0}},
    {apply_command_calls_enter, 1, {{-2, 0}}, {-1, 0}},
    {apply_command_calls_find, 2, {{-3, 0}, {-3, 0}}, {apply_command_panel, 0}},
    {apply_command_calls_cast, 5, {{apply_command_panel, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {apply_command_panel, 0}},
    {apply_command_calls_leave, 1, {{-2, 0}}, {-1, 0}},
    {apply_command_calls_copy, 2, {{-2, 0}, {apply_command_panel, 206}}, {-1, 0}},
    {apply_command_calls_click, 2, {{-2, 0}, {apply_command_word, 0}}, {-1, 0}},
    {apply_command_calls_drop, 1, {{-2, 0}}, {-1, 0}},
    {apply_command_calls_enter, 1, {{-2, 0}}, {-1, 0}},
    {apply_command_calls_find, 2, {{-3, 0}, {-3, 0}}, {apply_command_panel, 0}},
    {apply_command_calls_cast, 5, {{apply_command_panel, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {apply_command_panel, 0}},
    {apply_command_calls_leave, 1, {{-2, 0}}, {-1, 0}},
    {apply_command_calls_copy, 2, {{-2, 0}, {apply_command_panel, 206}}, {-1, 0}},
    {apply_command_calls_click, 2, {{-2, 0}, {apply_command_word, 0}}, {-1, 0}},
    {apply_command_calls_drop, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases knqxvprykj.
// Reference cases, generated: set knwkxkjgmh, 4 cases. Do not edit by hand.
enum SelectUnitsBuffer : int8_t { select_units_tokens };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectUnitsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SelectUnitsCase {
    const char* name{};
    SelectUnitsRef line{};
    int32_t tokens_count{};
    /// Index into select_units_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SelectUnitsCase select_units_cases[] = {
    {"0 tokens", {select_units_tokens, 0}, 0, 0, 1},
    {"1 tokens", {select_units_tokens, 0}, 1, 1, 1},
    {"2 tokens", {select_units_tokens, 0}, 2, 2, 1},
    {"3 tokens", {select_units_tokens, 0}, 3, 3, 1},
};
enum SelectUnitsCalled : uint8_t { select_units_calls_mask };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectUnitsCall {
    SelectUnitsCalled called{};
    uint8_t argument_count{};
    SelectUnitsRef arguments[3]{};
    SelectUnitsRef result{};
};
inline constexpr SelectUnitsCall select_units_calls[] = {
    {select_units_calls_mask, 3, {{select_units_tokens, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {select_units_calls_mask, 3, {{select_units_tokens, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {select_units_calls_mask, 3, {{select_units_tokens, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {select_units_calls_mask, 3, {{select_units_tokens, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases knwkxkjgmh.

// Reference cases, generated: set wjjxtnkjxt, 4 cases. Do not edit by hand.
enum SelectUnitsAddBuffer : int8_t { select_units_add_tokens };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectUnitsAddRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SelectUnitsAddCase {
    const char* name{};
    SelectUnitsAddRef line{};
    int32_t tokens_count{};
    /// Index into select_units_add_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SelectUnitsAddCase select_units_add_cases[] = {
    {"0 tokens", {select_units_add_tokens, 0}, 0, 0, 1},
    {"1 tokens", {select_units_add_tokens, 0}, 1, 1, 1},
    {"2 tokens", {select_units_add_tokens, 0}, 2, 2, 1},
    {"3 tokens", {select_units_add_tokens, 0}, 3, 3, 1},
};
enum SelectUnitsAddCalled : uint8_t { select_units_add_calls_mask };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectUnitsAddCall {
    SelectUnitsAddCalled called{};
    uint8_t argument_count{};
    SelectUnitsAddRef arguments[3]{};
    SelectUnitsAddRef result{};
};
inline constexpr SelectUnitsAddCall select_units_add_calls[] = {
    {select_units_add_calls_mask, 3, {{select_units_add_tokens, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {select_units_add_calls_mask, 3, {{select_units_add_tokens, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {select_units_add_calls_mask, 3, {{select_units_add_tokens, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {select_units_add_calls_mask, 3, {{select_units_add_tokens, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
};
// End of reference cases wjjxtnkjxt.

// Reference cases, generated: set qvxwrjnmvx, 4 cases. Do not edit by hand.
enum SelectUnitsOnScreenBuffer : int8_t { select_units_on_screen_tokens };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectUnitsOnScreenRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SelectUnitsOnScreenCase {
    const char* name{};
    SelectUnitsOnScreenRef line{};
    int32_t tokens_count{};
    /// Index into select_units_on_screen_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SelectUnitsOnScreenCase select_units_on_screen_cases[] = {
    {"0 tokens", {select_units_on_screen_tokens, 0}, 0, 0, 1},
    {"1 tokens", {select_units_on_screen_tokens, 0}, 1, 1, 1},
    {"2 tokens", {select_units_on_screen_tokens, 0}, 2, 2, 1},
    {"3 tokens", {select_units_on_screen_tokens, 0}, 3, 3, 1},
};
enum SelectUnitsOnScreenCalled : uint8_t { select_units_on_screen_calls_mask, select_units_on_screen_calls_visible };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectUnitsOnScreenCall {
    SelectUnitsOnScreenCalled called{};
    uint8_t argument_count{};
    SelectUnitsOnScreenRef arguments[3]{};
    SelectUnitsOnScreenRef result{};
};
inline constexpr SelectUnitsOnScreenCall select_units_on_screen_calls[] = {
    {select_units_on_screen_calls_visible, 1, {{-1, 0}}, {-1, 0}},
    {select_units_on_screen_calls_visible, 1, {{-1, 0}}, {-1, 0}},
    {select_units_on_screen_calls_mask, 3, {{select_units_on_screen_tokens, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {select_units_on_screen_calls_mask, 3, {{select_units_on_screen_tokens, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases qvxwrjnmvx.

// Reference cases, generated: set wngtyzqzjw, 4 cases. Do not edit by hand.
enum SelectUnitsOnScreenAddBuffer : int8_t { select_units_on_screen_add_tokens };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectUnitsOnScreenAddRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SelectUnitsOnScreenAddCase {
    const char* name{};
    SelectUnitsOnScreenAddRef line{};
    int32_t tokens_count{};
    /// Index into select_units_on_screen_add_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SelectUnitsOnScreenAddCase select_units_on_screen_add_cases[] = {
    {"0 tokens", {select_units_on_screen_add_tokens, 0}, 0, 0, 1},
    {"1 tokens", {select_units_on_screen_add_tokens, 0}, 1, 1, 1},
    {"2 tokens", {select_units_on_screen_add_tokens, 0}, 2, 2, 1},
    {"3 tokens", {select_units_on_screen_add_tokens, 0}, 3, 3, 1},
};
enum SelectUnitsOnScreenAddCalled : uint8_t { select_units_on_screen_add_calls_mask, select_units_on_screen_add_calls_visible };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectUnitsOnScreenAddCall {
    SelectUnitsOnScreenAddCalled called{};
    uint8_t argument_count{};
    SelectUnitsOnScreenAddRef arguments[3]{};
    SelectUnitsOnScreenAddRef result{};
};
inline constexpr SelectUnitsOnScreenAddCall select_units_on_screen_add_calls[] = {
    {select_units_on_screen_add_calls_visible, 1, {{-1, 1}}, {-1, 0}},
    {select_units_on_screen_add_calls_visible, 1, {{-1, 1}}, {-1, 0}},
    {select_units_on_screen_add_calls_mask, 3, {{select_units_on_screen_add_tokens, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {select_units_on_screen_add_calls_mask, 3, {{select_units_on_screen_add_tokens, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
};
// End of reference cases wngtyzqzjw.

// Reference cases, generated: set whwzkvksgg, 2 cases. Do not edit by hand.
enum AllSelectedTypesBuffer : int8_t { all_selected_types_tokens };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AllSelectedTypesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AllSelectedTypesCase {
    const char* name{};
    AllSelectedTypesRef line{};
    int32_t tokens_count{};
    /// Index into all_selected_types_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AllSelectedTypesCase all_selected_types_cases[] = {
    {"0 tokens", {all_selected_types_tokens, 0}, 0, 0, 1},
    {"2 tokens", {all_selected_types_tokens, 0}, 2, 1, 1},
};
enum AllSelectedTypesCalled : uint8_t { all_selected_types_calls_matching };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AllSelectedTypesCall {
    AllSelectedTypesCalled called{};
    uint8_t argument_count{};
    AllSelectedTypesRef arguments[1]{};
    AllSelectedTypesRef result{};
};
inline constexpr AllSelectedTypesCall all_selected_types_calls[] = {
    {all_selected_types_calls_matching, 1, {{-1, 0}}, {-1, 0}},
    {all_selected_types_calls_matching, 1, {{-1, 0}}, {-1, 0}},
};
// End of reference cases whwzkvksgg.

// Reference cases, generated: set mqntxztyvk, 2 cases. Do not edit by hand.
enum VisibleSelectedTypesBuffer : int8_t { visible_selected_types_tokens };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VisibleSelectedTypesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct VisibleSelectedTypesCase {
    const char* name{};
    VisibleSelectedTypesRef line{};
    int32_t tokens_count{};
    /// Index into visible_selected_types_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr VisibleSelectedTypesCase visible_selected_types_cases[] = {
    {"0 tokens", {visible_selected_types_tokens, 0}, 0, 0, 1},
    {"2 tokens", {visible_selected_types_tokens, 0}, 2, 1, 1},
};
enum VisibleSelectedTypesCalled : uint8_t { visible_selected_types_calls_matching };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct VisibleSelectedTypesCall {
    VisibleSelectedTypesCalled called{};
    uint8_t argument_count{};
    VisibleSelectedTypesRef arguments[1]{};
    VisibleSelectedTypesRef result{};
};
inline constexpr VisibleSelectedTypesCall visible_selected_types_calls[] = {
    {visible_selected_types_calls_matching, 1, {{-1, 1}}, {-1, 0}},
    {visible_selected_types_calls_matching, 1, {{-1, 1}}, {-1, 0}},
};
// End of reference cases mqntxztyvk.

// Reference cases, generated: set xgtnmhykyq, 6 cases. Do not edit by hand.
enum ClearChatBuffer : int8_t { clear_chat_game, clear_chat_tokens };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearChatRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ClearChatCase {
    ClearChatRef line{};
    uint16_t game_write{};
    uint16_t game_read{};
    int32_t tokens_count{};
    ClearChatRef world{};
    /// Index into clear_chat_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ClearChatCase clear_chat_cases[] = {
    {{clear_chat_tokens, 0}, 0u, 0u, 0, {clear_chat_game, 0}, 0, 0},
    {{clear_chat_tokens, 0}, 0u, 29u, 1, {clear_chat_game, 0}, 0, 1},
    {{clear_chat_tokens, 0}, 29u, 0u, 2, {clear_chat_game, 0}, 1, 1},
    {{clear_chat_tokens, 0}, 8u, 18u, 0, {clear_chat_game, 0}, 2, 2},
    {{clear_chat_tokens, 0}, 21u, 21u, 1, {clear_chat_game, 0}, 4, 2},
    {{clear_chat_tokens, 0}, 65535u, 256u, 2, {clear_chat_game, 0}, 6, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearChatChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ClearChatChange clear_chat_changes[] = {
    {clear_chat_game, 12396, 0x00},
    {clear_chat_game, 12394, 0x00},
    {clear_chat_game, 12394, 0x00},
    {clear_chat_game, 12396, 0x00},
    {clear_chat_game, 12394, 0x00},
    {clear_chat_game, 12396, 0x00},
    {clear_chat_game, 12394, 0x00},
    {clear_chat_game, 12395, 0x00},
    {clear_chat_game, 12397, 0x00},
};
// End of reference cases xgtnmhykyq.

// Reference cases, generated: set kjmwsjzrzh, 4 cases. Do not edit by hand.
enum ToggleDamageBarsBuffer : int8_t { toggle_damage_bars_tokens, toggle_damage_bars_root, toggle_damage_bars_view };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ToggleDamageBarsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ToggleDamageBarsCase {
    ToggleDamageBarsRef line{};
    int32_t tokens_count{};
    ToggleDamageBarsRef root_visual{};
    uint8_t view_bars{};
    ToggleDamageBarsRef settings{};
    /// Index into toggle_damage_bars_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ToggleDamageBarsCase toggle_damage_bars_cases[] = {
    {{toggle_damage_bars_tokens, 0}, 0, {toggle_damage_bars_view, 0}, 0u, {toggle_damage_bars_root, 0}, 0, 1},
    {{toggle_damage_bars_tokens, 0}, 1, {toggle_damage_bars_view, 0}, 1u, {toggle_damage_bars_root, 0}, 1, 1},
    {{toggle_damage_bars_tokens, 0}, 2, {toggle_damage_bars_view, 0}, 2u, {toggle_damage_bars_root, 0}, 2, 1},
    {{toggle_damage_bars_tokens, 0}, 0, {toggle_damage_bars_view, 0}, 255u, {toggle_damage_bars_root, 0}, 3, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ToggleDamageBarsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ToggleDamageBarsChange toggle_damage_bars_changes[] = {
    {toggle_damage_bars_view, 13, 0x01},
    {toggle_damage_bars_view, 13, 0x00},
    {toggle_damage_bars_view, 13, 0x00},
    {toggle_damage_bars_view, 13, 0x00},
};
// End of reference cases kjmwsjzrzh.

// clang-format on

struct Files {
    fs::path root;

    Files() {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        root = fs::temp_directory_path() / ("oa-unit-keys-" + std::to_string(stamp));
        OA_CHECK(fs::create_directory(root));
        OA_CHECK(fs::create_directory(root / "GameData"));
    }

    ~Files() {
        std::error_code error;
        fs::remove_all(root, error);
    }

    void put(const char* path, const std::string& text) const {
        std::ofstream file(root / path, std::ios::binary);
        file << text;
        OA_CHECK(file.good());
    }
};

void check_registration(const oa::AssetStore& store) {
    std::array<ui::CommandBinding, 44> rows{};
    std::array<ui::CommandHandler, 43> handlers{};
    ui::CommandTable table{ui::unit_command_names(), handlers, rows};
    ui::UnitKeys keys{};
    ui::register_unit_commands(table, keys, store);
    const auto& c = unit_table_cases[0];
    const auto calls = std::span{unit_table_calls}.subspan(c.first_call, c.call_count);
    OA_CHECK(calls.size() == 45 && calls.back().called == unit_table_calls_keys);
    OA_CHECK(table.names.size() == 44 && table.count == 44);
    OA_CHECK(ui::unit_handler_count == 43 && ui::unit_command_count == 44);
    if (table.count != 44 || table.names.size() != 44)
        return;
    constexpr unsigned order[]{24, 28, 42, 3,  43, 36, 39, 40, 41, 37, 38, 34, 35, 30, 23,
                               22, 32, 33, 31, 29, 26, 17, 16, 18, 19, 27, 44, 4,  5,  25,
                               9,  10, 7,  8,  11, 12, 13, 6,  20, 2,  14, 15, 1,  21};
    for (size_t i = 0; i < 44; ++i) {
        const auto index = order[i] - 1;
        const auto& call = calls[index];
        OA_CHECK(call.called == unit_table_calls_command && call.argument_count == 3);
        OA_CHECK(call.arguments[0].buffer == -3 && call.arguments[1].buffer == -3);
        OA_CHECK(rows[i].name == order[i]);
        OA_CHECK(rows[i].mask == call.arguments[2].offset);
        OA_CHECK(rows[i].handler == (index < 32 ? index + 1 : index));
    }
    OA_CHECK(std::string_view(table.names[0]) == "UnitCommand");
    OA_CHECK(std::string_view(table.names[31]) == "Facing");
    OA_CHECK(std::string_view(table.names[32]) == "FacingQueue");
    OA_CHECK(std::string_view(table.names[33]) == "DebugToggleMovie");
    OA_CHECK(std::string_view(table.names[43]) == "PasteUnitFromClipboard");
    OA_CHECK(keys.count == 1 && keys.find(97) == "UnitCommand Move");
    for (auto& row : rows)
        row.mask = 0;
    ui::register_unit_commands(table, keys, store);
    OA_CHECK(table.count == 44 && rows[0].mask == 16 && rows[2].mask == 4);
}

void check_other_commands(const oa::AssetStore& store) {
    std::array<const char*, 46> names{"Previous", "unitcommand"};
    const auto catalogue = ui::unit_command_names();
    std::copy(catalogue.begin(), catalogue.end(), names.begin() + 2);
    std::array<ui::CommandHandler, 45> handlers{};
    std::array<ui::CommandBinding, 46> rows{};
    ui::CommandTable table{names, handlers, rows};
    constexpr ui::CommandBinding prior[]{{1, 1, 8}, {2, 2, 2}, {}, {1, 2, 1}};
    ui::console_register_command_list(table, prior);
    OA_CHECK(table.count == 2 && rows[0].mask == 8);
    ui::UnitKeys keys{};
    ui::register_unit_commands(table, keys, store, 3, 3);
    OA_CHECK(table.count == 46);
    OA_CHECK(rows[43].name == 3 && rows[43].handler == 3 && rows[43].mask == 16);
    OA_CHECK(rows[44].name == 2 && rows[44].handler == 2 && rows[44].mask == 2);
    OA_CHECK(rows[45].name == 23 && rows[45].handler == 23 && rows[45].mask == 16);
    ui::console_register_command(table, {1, 2, 7});
    const auto earlier =
        std::find_if(rows.begin(), rows.end(), [](auto& row) { return row.name == 1; });
    OA_CHECK(earlier != rows.end() && earlier->handler == 2 && earlier->mask == 7);
}

void write_commands(const Files& files, const UnitKeysCase& c, uint8_t source, const char* path) {
    if (!source)
        return;
    std::string text = source == 1 ? "[OTHER]{" : "[CUSTOMKEYS]{";
    for (unsigned i = 0; i < c.source_length; ++i) {
        if (!(c.source_bits & (1u << i)))
            continue;
        text += "LOWER_";
        text += static_cast<char>('A' + i);
        text += "=";
        if (c.source_letter)
            text += static_cast<char>(c.source_letter);
        text += ";";
    }
    files.put(path, text + "}");
}

void compare(const UnitKeysCase& c) {
    Files files;
    write_commands(files, c, c.source_loose, "Keys.TDF");
    write_commands(files, c, c.source_mounted, "GameData/keys.tdf");
    oa::AssetStore store(files.root);
    ui::UnitKeys keys{};
    keys.rows[0].code = 501;
    keys.count = 1;
    ui::tdf_load_keys(keys, store);
    OA_CHECK(keys.find(501).empty());
    const auto calls = std::span{unit_keys_calls}.subspan(c.first_call, c.call_count);
    OA_CHECK(calls.front().called == unit_keys_calls_clear_keys);
    OA_CHECK(calls.back().called == unit_keys_calls_finish);
    int32_t code = 96;
    size_t assigned = 0;
    for (const auto& call : calls) {
        if (call.called == unit_keys_calls_command_text) {
            OA_CHECK(call.arguments[3].offset == 500);
            ++code;
        }
        if (call.called == unit_keys_calls_assign) {
            OA_CHECK(assigned < keys.count && keys.rows[assigned].code == code);
            OA_CHECK(keys.find(code) == std::string(1, static_cast<char>(c.source_letter)));
            ++assigned;
        }
    }
    OA_CHECK(keys.count == assigned);
}

void check_selection() {
    Files files;
    files.put("Keys.tdf", "[CUSTOMKEYS]{}");
    files.put("GameData/keys.tdf", "[CUSTOMKEYS]{UPPER_A=TogglePause;}");
    ui::UnitKeys keys{};
    ui::tdf_load_keys(keys, oa::AssetStore(files.root));
    OA_CHECK(keys.count == 0);
    files.put(
        "Keys.tdf",
        "[CUSTOMKEYS]{XCHAR_A6=FacingQueue;XCHAR_FF=Facing;LOWER_A=" + std::string(520, 'a') + ";}"
    );
    ui::tdf_load_keys(keys, oa::AssetStore(files.root));
    OA_CHECK(keys.count == 4 && keys.find(65).empty());
    OA_CHECK(keys.find(166) == "FacingQueue" && keys.find(167) == "FacingQueue");
    OA_CHECK(keys.find(255) == "Facing");
    OA_CHECK(keys.find(97) == std::string(499, 'a'));
    files.put("Keys.tdf", "[OTHER]{}");
    ui::tdf_load_keys(keys, oa::AssetStore(files.root));
    OA_CHECK(keys.count == 1 && keys.find(65) == "TogglePause" && keys.find(97).empty());
    misc::KeyCommands schema;
    OA_CHECK(misc::read_key_commands({}, &schema));
    std::string all = "[CUSTOMKEYS]{";
    for (const auto& binding : schema.bindings) {
        all += binding.name;
        all += "=MoveToNextUnit;";
    }
    files.put("Keys.tdf", all + "}");
    ui::tdf_load_keys(keys, oa::AssetStore(files.root));
    OA_CHECK(keys.count == 335 && keys.rows.size() == 335);
    for (size_t i = 1; i < keys.count; ++i)
        OA_CHECK(keys.rows[i - 1].code < keys.rows[i].code);
    for (const auto& binding : schema.bindings)
        OA_CHECK(keys.find(binding.code) == "MoveToNextUnit");
}

using Words = std::vector<std::string>;
using Commands = std::vector<Words>;

Words words(const ui::CommandLine& line) {
    Words result;
    for (int32_t i = 0; i < line.tokens.count; ++i)
        result.emplace_back(ui::console_get_token(line, i, ""));
    return result;
}

void compare(const BoundKeyCase& c) {
    auto keys = std::make_unique<ui::UnitKeys>();
    keys->count = c.found_slot;
    keys->rows[0].code = c.code;
    std::memcpy(keys->rows[0].command, c.text_chars, sizeof c.text_chars);

    // Each temporary string has its own slot. Reconstruct the arguments in call order.
    std::array<char, 512> work{};
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = bound_key_changes[c.first_change + i];
        OA_CHECK(change.buffer == bound_key_work);
        work.at(change.offset) = static_cast<char>(change.value);
    }
    Commands expected;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = bound_key_calls[c.first_call + i];
        if (call.called != bound_key_calls_execute)
            continue;
        OA_CHECK(call.arguments[1].offset == 0);
        const auto arg = call.arguments[0];
        const char* text = "";
        if (arg.buffer == bound_key_text)
            text = keys->rows[0].command;
        else if (arg.buffer == bound_key_work)
            text = &work.at(static_cast<size_t>(arg.offset));
        else
            OA_CHECK(arg.buffer == -3);
        ui::CommandLine line{};
        ui::console_tokenize_line(line, text);
        expected.push_back(words(line));
    }

    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    oa::kingdoms::KingdomsMatchSettings settings{};
    ui::CommandContext state{*game};
    state.match = &settings;
    state.developer = 1;
    state.previous[0] = 'Z';
    Commands actual;
    state.hooks.context = &actual;
    // The switch is read once for every command, even when the line is empty.
    state.hooks.cheats = [](void* context, const oa::kingdoms::KingdomsMatchSettings&) -> uint8_t {
        static_cast<Commands*>(context)->emplace_back();
        return 0;
    };
    const ui::CommandHandler handlers[]{[](ui::CommandContext& ctx, const ui::CommandLine& line) {
        static_cast<Commands*>(ctx.hooks.context)->back() = words(line);
    }};
    state.table.handlers = handlers;
    ui::console_set_fallback_handler(state.table, 1, 16);
    ui::console_exec_key_binding(state, *keys, c.code);
    OA_CHECK(actual == expected);
    OA_CHECK(std::string_view(state.previous) == "Z");
}

void compare(const EffectiveCheatsCase& c) {
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    game->mission = c.game_mission.buffer == effective_cheats_mission ? 1 : 0;
    oa::kingdoms::KingdomsMatchSettings settings{};
    settings.allow_cheating = c.settings_enabled;
    const oa::kingdoms::sim::core::units::MissionHeader header{c.mission_kind};
    OA_CHECK(ui::console_effective_cheats(*game, settings, header) == c.result);
}

namespace hud = oa::kingdoms::ui::hud;

/// Follow each recorded dispatch through the mask reader or the visible-unit walk.
template <class Cases, class Calls, class Kind>
void check_filters(
    const Cases& cases, const Calls& calls, Kind mask_call, ui::CommandHandler select
) {
    namespace walk = oa::kingdoms::sim::core::walk;
    for (const auto& c : cases) {
        auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
        std::array<oa::kingdoms::KingdomsUnit, 2> pool{};
        game->unit_array_begin = 1;
        game->unit_array_end = 313;
        pool[0].flags = 0x1000010;
        pool[1].flags = 0x1000020;
        game->hot_index = 1;
        const uint16_t visible[]{1};
        hud::Desktop desktop{*game, pool, visible};
        walk::WalkHooks hooks{};
        hooks.context = pool.data();
        hooks.record_at =
            [](void* base, walk::RecordKind kind, oa::kingdoms::oa_ref32 ref) -> void* {
            OA_CHECK(kind == walk::RecordKind::unit_position);
            OA_CHECK(ref == 1 || ref == 313);
            return static_cast<oa::kingdoms::KingdomsUnit*>(base) + (ref == 313);
        };
        desktop.walk = &hooks;
        int refreshes = 0;
        desktop.hooks.context = &refreshes;
        desktop.hooks.refresh_selection = [](void* context) { ++*static_cast<int*>(context); };
        ui::CommandLine line{};
        line.tokens.count = c.tokens_count;
        ui::CommandContext state{*game};
        state.desktop = &desktop;

        struct Filter {
            const void* source{};
            int count{};
            int add{};
            int shown{};
        } filter;

        auto& h = state.unit_filters;
        h.context = &filter;
        h.token_count = [](void* context, const void* source) {
            static_cast<Filter*>(context)->source = source;
            return static_cast<const ui::CommandLine*>(source)->tokens.count;
        };
        h.token_word = [](void*, const void*, int32_t, const void* fallback) {
            return static_cast<const char*>(fallback);
        };
        h.has_operator = h.is_definition = h.is_category = [](void*, const char*) { return 0; };
        h.apply_mask = [](void* context, const ui::UnitMask&, int32_t add, int32_t shown) {
            auto& result = *static_cast<Filter*>(context);
            ++result.count;
            result.add = add;
            result.shown = shown;
        };
        select(state, line);
        OA_CHECK(c.call_count == 1);
        const auto& call = calls[c.first_call];
        if (call.called == mask_call) {
            OA_CHECK(call.argument_count == 3);
            OA_CHECK(filter.count == 1 && refreshes == 0);
            OA_CHECK(filter.source == &line && call.arguments[0].buffer == c.line.buffer);
            OA_CHECK(call.arguments[0].offset == c.line.offset);
            OA_CHECK(filter.add == call.arguments[1].offset);
            OA_CHECK(filter.shown == call.arguments[2].offset);
        } else {
            OA_CHECK(call.argument_count == 1);
            OA_CHECK(filter.count == 0 && refreshes == 1);
            OA_CHECK(((pool[0].flags & 16) != 0) == (call.arguments[0].offset != 0));
            OA_CHECK((pool[1].flags & 16) != 0);
        }
    }
}

/// The first unit is selected. Only one of the two matching peers is visible.
template <class Cases, class Calls>
void check_matching_types(const Cases& cases, const Calls& calls, ui::CommandHandler select) {
    for (const auto& c : cases) {
        auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
        std::array<oa::kingdoms::KingdomsUnit, 4> units{};
        game->players[0].units_begin = 0;
        game->players[0].units_end = 3;
        for (uint16_t i = 0; i < units.size(); ++i) {
            units[i].flags = 0x1000020;
            units[i].slot_index = i;
            units[i].type_index = 511;
        }
        units[0].flags |= 16;
        units[3].type_index = 31;
        const uint16_t visible[]{1, 3};
        game->hot_index = 2;
        hud::Desktop desktop{*game, units, visible};
        desktop.seat_slots = true;
        int refreshes = 0;
        desktop.hooks.context = &refreshes;
        desktop.hooks.refresh_selection = [](void* context) { ++*static_cast<int*>(context); };
        ui::CommandContext state{*game};
        state.desktop = &desktop;
        ui::CommandLine line{};
        line.tokens.count = c.tokens_count;
        select(state, line);
        OA_CHECK(c.call_count == 1 && refreshes == 1);
        const auto& call = calls[c.first_call];
        OA_CHECK(call.argument_count == 1);
        OA_CHECK((units[0].flags & 16) != 0);
        OA_CHECK((units[1].flags & 16) != 0);
        OA_CHECK(((units[2].flags & 16) != 0) == (call.arguments[0].offset == 0));
        OA_CHECK((units[3].flags & 16) == 0);
    }
}

void compare(const ClearChatCase& c) {
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    game->ring_write = c.game_write;
    game->ring_read = c.game_read;
    auto expected = std::make_unique<oa::kingdoms::KingdomsGame>(*game);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = clear_chat_changes[c.first_change + i];
        OA_CHECK(change.buffer == clear_chat_game);
        reinterpret_cast<uint8_t*>(expected.get())[change.offset] = change.value;
    }
    ui::CommandContext state{*game};
    ui::CommandLine line{};
    line.tokens.count = c.tokens_count;
    ui::console_clear_chat(state, line);
    OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof(*game)) == 0);
}

void compare(const ToggleDamageBarsCase& c) {
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    oa::kingdoms::ui::frontend::messages::VisualSettings visual{};
    visual.damage_bars = c.view_bars;
    auto expected = visual;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = toggle_damage_bars_changes[c.first_change + i];
        OA_CHECK(change.buffer == toggle_damage_bars_view);
        reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
    }
    ui::CommandContext state{*game};
    state.visual = &visual;
    ui::CommandLine line{};
    line.tokens.count = c.tokens_count;
    ui::console_toggle_damage_bars(state, line);
    OA_CHECK(std::memcmp(&visual, &expected, sizeof(visual)) == 0);
}

void compare(const AllCommandCase& c) {
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    game->local_seat = c.match_seat;
    game->order_mode = c.match_mode;
    game->command_flags = c.match_commands;
    game->unit_array_begin = 1;
    game->unit_array_end = 1;
    auto& seat = game->players[game->local_seat];
    seat.units_begin = 1 + static_cast<uint32_t>(c.match_begin.offset);
    seat.units_end = 1 + static_cast<uint32_t>(c.match_last.offset);
    oa::kingdoms::KingdomsUnit unit{};
    unit.flags = c.pool_flags;
    auto expected = std::make_unique<oa::kingdoms::KingdomsGame>(*game);
    auto expected_unit = unit;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = all_command_changes[c.first_change + i];
        OA_CHECK(change.buffer == all_command_match || change.buffer == all_command_pool);
        auto* bytes = change.buffer == all_command_match
                          ? reinterpret_cast<uint8_t*>(expected.get())
                          : reinterpret_cast<uint8_t*>(&expected_unit);
        bytes[change.offset] = change.value;
    }

    std::vector<AllCommandCalled> calls;
    hud::Desktop desktop{*game, std::span(&unit, 1)};
    desktop.hooks.context = &calls;
    desktop.hooks.refresh_selection = [](void* p) {
        static_cast<std::vector<AllCommandCalled>*>(p)->push_back(all_command_calls_refresh);
    };
    ui::CommandContext state{*game};
    state.desktop = &desktop;
    ui::CommandLine line{};
    line.tokens.count = c.tokens_count;
    ui::console_select_all_units(state, line);
    OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof(*game)) == 0);
    OA_CHECK(std::memcmp(&unit, &expected_unit, sizeof(unit)) == 0);
    OA_CHECK(calls.size() == c.call_count);
    for (uint32_t i = 0; i < c.call_count; ++i)
        OA_CHECK(calls.at(i) == all_command_calls[c.first_call + i].called);
}

/// A desktop with a unit menu and three distinct named buttons.
struct ShortcutMenu {
    hud::SelectionDesktop selection{};
    hud::CommandUi controls{};
    std::array<oa::kingdoms::KingdomsWindow, 4> windows{};
    std::array<std::string, 4> names{"UnitMenu", "ATTACK", "MOVE", "GUARD"};
    std::array<uint32_t, 4> children{101, 102, 103, 104};
    std::vector<DesktopSummaryCalled> calls;
    std::vector<int32_t> messages;
    std::string button;

    static ShortcutMenu& from(void* p) { return *static_cast<ShortcutMenu*>(p); }

    ShortcutMenu() {
        selection.panel.children_begin = 4;
        selection.panel.children_end = 8;
        windows[0].children_begin = 8;
        windows[0].children_end = 20;
        for (uint32_t i = 0; i < windows.size(); ++i)
            windows[i].name = i + 1;
        controls.context = this;
        controls.lock = [](void* p) -> uint32_t {
            from(p).calls.push_back(desktop_summary_calls_enter);
            return 1;
        };
        controls.desktop = [](void* p) {
            auto& menu = from(p);
            menu.calls.push_back(desktop_summary_calls_find);
            menu.calls.push_back(desktop_summary_calls_cast);
            return &menu.selection.panel;
        };
        controls.unlock = [](void* p) { from(p).calls.push_back(desktop_summary_calls_leave); };
        controls.store.context = this;
        controls.store.bytes = [](void* p, uint32_t ref) {
            auto& menu = from(p);
            if (ref >= 101)
                return reinterpret_cast<uint8_t*>(&menu.windows.at(ref - 101));
            return reinterpret_cast<uint8_t*>(&menu.children.at(ref / 4 - 1));
        };
        controls.store.reference_of = [](void* p, const void* target) -> uint32_t {
            auto& menu = from(p);
            for (uint32_t i = 0; i < menu.windows.size(); ++i)
                if (&menu.windows[i] == target)
                    return menu.children[i];
            OA_CHECK(false);
            return 0;
        };
        controls.store.name_text = [](void* p, uint32_t ref) {
            return from(p).names.at(ref - 1).data();
        };
        controls.hooks.context = this;
        controls.hooks.handle = [](void* p,
                                   uint32_t ref,
                                   int32_t code,
                                   const oa::kingdoms::ui::gui::WindowMessage* message) {
            auto& menu = from(p);
            OA_CHECK(code == message->code);
            menu.messages.push_back(code);
            menu.button = menu.names.at(ref - 101);
            return false;
        };
    }
};

void compare(const DesktopSummaryCase& c) {
    ShortcutMenu menu;
    menu.selection.commands.count = static_cast<uint32_t>(c.panel_count);
    const auto& result = hud::ui_hud_query_desktop_page(menu.controls, menu.selection);
    OA_CHECK(c.result.buffer == desktop_summary_panel);
    OA_CHECK(c.result.offset == static_cast<int64_t>(offsetof(hud::SelectionDesktop, commands)));
    OA_CHECK(&result == &menu.selection.commands);
    OA_CHECK(result.count == static_cast<uint32_t>(c.panel_count));
    OA_CHECK(menu.calls.size() == c.call_count);
    for (uint32_t i = 0; i < c.call_count; ++i)
        OA_CHECK(menu.calls.at(i) == desktop_summary_calls[c.first_call + i].called);
}

void compare(const ApplyCommandCase& c) {
    ShortcutMenu menu;
    menu.selection.commands.count = static_cast<uint32_t>(c.panel_count);
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    ui::CommandContext state{*game};
    state.selection = &menu.selection;
    state.command_ui = &menu.controls;
    ui::CommandLine line{};
    line.tokens.count = c.tokens_count;
    line.tokens.words[1] = 1;
    std::memcpy(line.tokens.text, c.word_chars, sizeof c.word_chars);
    ui::console_apply_unit_command(state, line);

    std::vector<DesktopSummaryCalled> expected;
    std::string button;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = apply_command_calls[c.first_call + i];
        switch (call.called) {
        case apply_command_calls_enter:
            expected.push_back(desktop_summary_calls_enter);
            break;
        case apply_command_calls_find:
            expected.push_back(desktop_summary_calls_find);
            break;
        case apply_command_calls_cast:
            expected.push_back(desktop_summary_calls_cast);
            break;
        case apply_command_calls_leave:
            expected.push_back(desktop_summary_calls_leave);
            break;
        case apply_command_calls_copy:
            OA_CHECK(call.arguments[1].buffer == apply_command_panel);
            OA_CHECK(
                call.arguments[1].offset ==
                static_cast<int64_t>(offsetof(hud::SelectionDesktop, commands))
            );
            break;
        case apply_command_calls_click: {
            OA_CHECK(call.arguments[1].buffer == apply_command_word);
            OA_CHECK(call.arguments[1].offset == 0);
            // Looking up the shortcut takes the lock again.
            for (const auto action :
                 {desktop_summary_calls_enter,
                  desktop_summary_calls_find,
                  desktop_summary_calls_cast,
                  desktop_summary_calls_leave})
                expected.push_back(action);
            std::string name = line.tokens.text;
            for (auto& ch : name)
                if (ch >= 'a' && ch <= 'z')
                    ch = static_cast<char>(ch - 'a' + 'A');
            if (std::find(menu.names.begin(), menu.names.end(), name) != menu.names.end())
                button = name;
            break;
        }
        case apply_command_calls_drop:
            break;
        }
    }
    OA_CHECK(menu.calls == expected);
    OA_CHECK(menu.button == button);
    if (button.empty())
        OA_CHECK(menu.messages.empty());
    else
        OA_CHECK((menu.messages == std::vector<int32_t>{513, 514}));
}

void installed() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("unit command keys"));
    store.discover(oa::kingdoms_discovery_plan());
    ui::UnitKeys keys{};
    ui::tdf_load_keys(keys, store);
    OA_CHECK(keys.count == 152);
    OA_CHECK(keys.find(97) == "UnitCommand Attack");
    OA_CHECK(keys.find(305) == "SelectAllUnits");
    OA_CHECK(keys.find(317) == "SelectUnits Monarch, TrackUnit");
    OA_CHECK(keys.find(280).empty());
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv)) {
        installed();
    } else {
        Files files;
        files.put("Keys.tdf", "[CUSTOMKEYS]{LOWER_A=UnitCommand Move;}");
        oa::AssetStore store(files.root);
        check_registration(store);
        check_other_commands(store);
        check_selection();
        for (const auto& c : clear_chat_cases)
            compare(c);
        for (const auto& c : toggle_damage_bars_cases)
            compare(c);
        check_matching_types(
            all_selected_types_cases,
            all_selected_types_calls,
            ui::console_select_all_units_selected_type
        );
        check_matching_types(
            visible_selected_types_cases,
            visible_selected_types_calls,
            ui::console_select_units_on_screen_selected_type
        );
        check_filters(
            select_units_cases,
            select_units_calls,
            select_units_calls_mask,
            ui::console_select_units
        );
        check_filters(
            select_units_add_cases,
            select_units_add_calls,
            select_units_add_calls_mask,
            ui::console_select_units_add
        );
        check_filters(
            select_units_on_screen_cases,
            select_units_on_screen_calls,
            select_units_on_screen_calls_mask,
            ui::console_select_units_on_screen
        );
        check_filters(
            select_units_on_screen_add_cases,
            select_units_on_screen_add_calls,
            select_units_on_screen_add_calls_mask,
            ui::console_select_units_on_screen_add
        );
        for (const auto& c : all_command_cases)
            compare(c);
        for (const auto& c : desktop_summary_cases)
            compare(c);
        for (const auto& c : apply_command_cases)
            compare(c);
        for (const auto& c : bound_key_cases)
            compare(c);
        for (const auto& c : effective_cheats_cases)
            compare(c);
        for (const auto& c : unit_keys_cases)
            compare(c);
    }
    return oa::test::check_exit_status();
}
