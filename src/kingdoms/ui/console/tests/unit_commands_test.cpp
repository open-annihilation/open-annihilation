// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/console/unit_commands.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/defs_misc.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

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
        for (const auto& c : unit_keys_cases)
            compare(c);
    }
    return oa::test::check_exit_status();
}
