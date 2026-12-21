// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The War Room's update and login consoles. Without game data: the rows of
// each list and how a long line is broken, the update pass and its bar, and a
// login the test answers. With game data, on the game's multiplayer screens:
// every control of both consoles, the typed name and masked password, the
// server list and the saved name.

#include "oa/boneyards/kingdoms_ui_screens_by_shell.hpp"

#include "oa/boneyards/war_room_stage.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/screens_multiplayer.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

using oa::boneyards::kingdoms_ui_screens_by_shell::ShellDialogue;
using oa::formats::gui::Kind;
using oa::formats::gui::Widget;
namespace shell = oa::boneyards::kingdoms_ui_screens_by_shell;
namespace screens = oa::boneyards::screens;
namespace mp = oa::kingdoms::ui::screens_multiplayer;
namespace room = oa::boneyards::war_room_stage;
namespace panel = oa::kingdoms::ui::gui::panel;
using Rows = std::vector<std::string>;

constexpr int32_t kEscape = 27, kBackspace = 8;
constexpr std::string_view kSelectGame = "selectgame";
constexpr const char* kWrongPassword = screens::kWrongPasswordStatus;

/// What the test's service was asked to log in with.
struct Asked {
    std::string name;
    std::string password;
    std::string server;
    int logins{};
    int cancels{};
};

Asked asked;

oa::boneyards::ServiceResult fake_login(void*, const oa::boneyards::LoginRequest* request) {
    ++asked.logins;
    asked.name = request->user_name != nullptr ? request->user_name : "";
    asked.password = request->password != nullptr ? request->password : "";
    asked.server = request->server_name != nullptr ? request->server_name : "";
    return oa::boneyards::ServiceResult::pending;
}

void fake_cancel(void*) {
    ++asked.cancels;
}

oa::boneyards::BoneyardsService fake_service{};

/// The rows one line takes.
Rows broken(std::string_view line) {
    Rows rows;
    shell::append_list_rows(line, rows);
    return rows;
}

// clang-format off
// Reference cases, generated: set ygkqgsxvhz, 10 cases. Do not edit by hand.
enum ListRowsBuffer : int8_t { list_rows_text_bytes, list_rows_list_bytes, list_rows_first, list_rows_second, list_rows_third, list_rows_row };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ListRowsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ListRowsCase {
    const char* name{};
    ListRowsRef text{};
    uint32_t limit{};
    uint32_t room{};
    uint32_t indent{};
    ListRowsRef list{};
    uint32_t keep_place{};
    uint32_t colour{};
    uint32_t font{};
    uint8_t text_bytes_line[160]{};
    /// Index into list_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into list_rows_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ListRowsCase list_rows_cases[] = {
    {"line 0", {list_rows_text_bytes, 0}, 30u, 256u, 2u, {list_rows_list_bytes, 0}, 1u, 0u, 0u, {65u, 32u, 115u, 104u, 111u, 114u, 116u, 32u, 108u, 105u, 110u, 101u, 32u, 102u, 111u, 114u, 32u, 111u, 110u, 101u, 32u, 114u, 111u, 119u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0, 24, 0, 9},
    {"line 1", {list_rows_text_bytes, 0}, 30u, 256u, 2u, {list_rows_list_bytes, 0}, 1u, 0u, 0u, {49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 32u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 32u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 48u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 24, 30, 9, 9},
    {"line 2", {list_rows_text_bytes, 0}, 30u, 256u, 2u, {list_rows_list_bytes, 0}, 1u, 0u, 0u, {49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 32u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 32u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 48u, 49u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 54, 18, 18, 12},
    {"line 3", {list_rows_text_bytes, 0}, 30u, 256u, 2u, {list_rows_list_bytes, 0}, 1u, 0u, 0u, {73u, 102u, 32u, 121u, 111u, 117u, 32u, 97u, 114u, 101u, 32u, 97u, 32u, 114u, 101u, 103u, 105u, 115u, 116u, 101u, 114u, 101u, 100u, 32u, 117u, 115u, 101u, 114u, 44u, 32u, 99u, 104u, 101u, 99u, 107u, 32u, 85u, 115u, 101u, 114u, 110u, 97u, 109u, 101u, 32u, 97u, 110u, 100u, 47u, 111u, 114u, 32u, 80u, 97u, 115u, 115u, 119u, 111u, 114u, 100u, 32u, 102u, 111u, 114u, 32u, 101u, 114u, 114u, 111u, 114u, 115u, 46u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 72, 27, 30, 15},
    {"line 4", {list_rows_text_bytes, 0}, 30u, 256u, 2u, {list_rows_list_bytes, 0}, 1u, 0u, 0u, {79u, 116u, 104u, 101u, 114u, 119u, 105u, 115u, 101u, 44u, 32u, 112u, 114u, 101u, 115u, 115u, 32u, 116u, 104u, 101u, 32u, 114u, 101u, 103u, 105u, 115u, 116u, 101u, 114u, 32u, 98u, 117u, 116u, 116u, 111u, 110u, 32u, 116u, 111u, 32u, 114u, 101u, 103u, 105u, 115u, 116u, 101u, 114u, 46u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 99, 28, 45, 12},
    {"line 5", {list_rows_text_bytes, 0}, 30u, 256u, 2u, {list_rows_list_bytes, 0}, 1u, 0u, 0u, {84u, 104u, 101u, 32u, 112u, 97u, 115u, 115u, 119u, 111u, 114u, 100u, 32u, 121u, 111u, 117u, 32u, 112u, 114u, 111u, 118u, 105u, 100u, 101u, 100u, 32u, 119u, 97u, 115u, 32u, 110u, 111u, 116u, 32u, 99u, 111u, 114u, 114u, 101u, 99u, 116u, 32u, 102u, 111u, 114u, 32u, 116u, 104u, 101u, 32u, 117u, 115u, 101u, 114u, 110u, 97u, 109u, 101u, 46u, 32u, 32u, 67u, 104u, 101u, 99u, 107u, 32u, 116u, 104u, 101u, 32u, 118u, 97u, 108u, 117u, 101u, 115u, 32u, 97u, 110u, 100u, 32u, 116u, 114u, 121u, 32u, 97u, 103u, 97u, 105u, 110u, 46u, 32u, 70u, 111u, 114u, 103u, 111u, 116u, 32u, 105u, 116u, 63u, 32u, 82u, 101u, 115u, 101u, 116u, 32u, 105u, 116u, 32u, 97u, 116u, 32u, 99u, 111u, 114u, 101u, 112u, 114u, 105u, 109u, 101u, 46u, 110u, 101u, 116u, 47u, 102u, 111u, 114u, 103u, 111u, 116u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 127, 30, 57, 21},
    {"line 6", {list_rows_text_bytes, 0}, 30u, 256u, 2u, {list_rows_list_bytes, 0}, 1u, 0u, 0u, {97u, 98u, 99u, 100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u, 109u, 110u, 111u, 112u, 113u, 114u, 115u, 116u, 117u, 118u, 119u, 120u, 121u, 122u, 97u, 98u, 99u, 100u, 101u, 102u, 103u, 104u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 157, 28, 78, 12},
    {"line 7", {list_rows_text_bytes, 0}, 30u, 256u, 2u, {list_rows_list_bytes, 0}, 1u, 0u, 0u, {67u, 104u, 101u, 99u, 107u, 105u, 110u, 103u, 32u, 116u, 104u, 101u, 32u, 68u, 97u, 114u, 105u, 101u, 110u, 32u, 67u, 114u, 117u, 115u, 97u, 100u, 101u, 115u, 32u, 100u, 97u, 116u, 97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 185, 27, 90, 12},
    {"line 8", {list_rows_text_bytes, 0}, 30u, 256u, 2u, {list_rows_list_bytes, 0}, 1u, 0u, 0u, {67u, 58u, 92u, 71u, 97u, 109u, 101u, 115u, 92u, 75u, 105u, 110u, 103u, 100u, 111u, 109u, 115u, 92u, 83u, 97u, 118u, 101u, 100u, 71u, 97u, 109u, 101u, 115u, 92u, 79u, 110u, 108u, 105u, 110u, 101u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 212, 27, 102, 12},
    {"line 9", {list_rows_text_bytes, 0}, 30u, 256u, 2u, {list_rows_list_bytes, 0}, 1u, 0u, 0u, {89u, 111u, 117u, 32u, 109u, 117u, 115u, 116u, 32u, 101u, 110u, 116u, 101u, 114u, 32u, 97u, 32u, 112u, 97u, 115u, 115u, 119u, 111u, 114u, 100u, 32u, 102u, 111u, 114u, 32u, 114u, 101u, 103u, 105u, 115u, 116u, 101u, 114u, 101u, 100u, 32u, 108u, 111u, 103u, 105u, 110u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 239, 28, 114, 12},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ListRowsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ListRowsChange list_rows_changes[] = {
    {list_rows_third, 0, 0x41},
    {list_rows_third, 1, 0x20},
    {list_rows_third, 2, 0x73},
    {list_rows_third, 3, 0x68},
    {list_rows_third, 4, 0x6f},
    {list_rows_third, 5, 0x72},
    {list_rows_third, 6, 0x74},
    {list_rows_third, 7, 0x20},
    {list_rows_third, 8, 0x6c},
    {list_rows_third, 9, 0x69},
    {list_rows_third, 10, 0x6e},
    {list_rows_third, 11, 0x65},
    {list_rows_third, 12, 0x20},
    {list_rows_third, 13, 0x66},
    {list_rows_third, 14, 0x6f},
    {list_rows_third, 15, 0x72},
    {list_rows_third, 16, 0x20},
    {list_rows_third, 17, 0x6f},
    {list_rows_third, 18, 0x6e},
    {list_rows_third, 19, 0x65},
    {list_rows_third, 20, 0x20},
    {list_rows_third, 21, 0x72},
    {list_rows_third, 22, 0x6f},
    {list_rows_third, 23, 0x77},
    {list_rows_third, 0, 0x31},
    {list_rows_third, 1, 0x32},
    {list_rows_third, 2, 0x33},
    {list_rows_third, 3, 0x34},
    {list_rows_third, 4, 0x35},
    {list_rows_third, 5, 0x36},
    {list_rows_third, 6, 0x37},
    {list_rows_third, 7, 0x38},
    {list_rows_third, 8, 0x39},
    {list_rows_third, 9, 0x20},
    {list_rows_third, 10, 0x31},
    {list_rows_third, 11, 0x32},
    {list_rows_third, 12, 0x33},
    {list_rows_third, 13, 0x34},
    {list_rows_third, 14, 0x35},
    {list_rows_third, 15, 0x36},
    {list_rows_third, 16, 0x37},
    {list_rows_third, 17, 0x38},
    {list_rows_third, 18, 0x39},
    {list_rows_third, 19, 0x20},
    {list_rows_third, 20, 0x31},
    {list_rows_third, 21, 0x32},
    {list_rows_third, 22, 0x33},
    {list_rows_third, 23, 0x34},
    {list_rows_third, 24, 0x35},
    {list_rows_third, 25, 0x36},
    {list_rows_third, 26, 0x37},
    {list_rows_third, 27, 0x38},
    {list_rows_third, 28, 0x39},
    {list_rows_third, 29, 0x30},
    {list_rows_third, 0, 0x20},
    {list_rows_third, 1, 0x20},
    {list_rows_third, 2, 0x31},
    {list_rows_third, 3, 0x32},
    {list_rows_third, 4, 0x33},
    {list_rows_third, 5, 0x34},
    {list_rows_third, 6, 0x35},
    {list_rows_third, 7, 0x36},
    {list_rows_third, 8, 0x37},
    {list_rows_third, 9, 0x38},
    {list_rows_third, 10, 0x39},
    {list_rows_third, 11, 0x30},
    {list_rows_third, 12, 0x31},
    {list_rows_third, 14, 0x35},
    {list_rows_third, 15, 0x36},
    {list_rows_third, 16, 0x37},
    {list_rows_third, 17, 0x38},
    {list_rows_third, 18, 0x39},
    {list_rows_third, 0, 0x20},
    {list_rows_third, 1, 0x20},
    {list_rows_third, 2, 0x50},
    {list_rows_third, 3, 0x61},
    {list_rows_third, 4, 0x73},
    {list_rows_third, 5, 0x73},
    {list_rows_third, 6, 0x77},
    {list_rows_third, 7, 0x6f},
    {list_rows_third, 8, 0x72},
    {list_rows_third, 9, 0x64},
    {list_rows_third, 10, 0x20},
    {list_rows_third, 11, 0x66},
    {list_rows_third, 12, 0x6f},
    {list_rows_third, 13, 0x72},
    {list_rows_third, 14, 0x20},
    {list_rows_third, 15, 0x65},
    {list_rows_third, 16, 0x72},
    {list_rows_third, 17, 0x72},
    {list_rows_third, 18, 0x6f},
    {list_rows_third, 19, 0x72},
    {list_rows_third, 20, 0x73},
    {list_rows_third, 21, 0x2e},
    {list_rows_third, 24, 0x75},
    {list_rows_third, 25, 0x73},
    {list_rows_third, 26, 0x65},
    {list_rows_third, 27, 0x72},
    {list_rows_third, 28, 0x2c},
    {list_rows_third, 0, 0x20},
    {list_rows_third, 1, 0x20},
    {list_rows_third, 2, 0x62},
    {list_rows_third, 3, 0x75},
    {list_rows_third, 4, 0x74},
    {list_rows_third, 5, 0x74},
    {list_rows_third, 6, 0x6f},
    {list_rows_third, 7, 0x6e},
    {list_rows_third, 8, 0x20},
    {list_rows_third, 9, 0x74},
    {list_rows_third, 10, 0x6f},
    {list_rows_third, 11, 0x20},
    {list_rows_third, 12, 0x72},
    {list_rows_third, 13, 0x65},
    {list_rows_third, 14, 0x67},
    {list_rows_third, 15, 0x69},
    {list_rows_third, 16, 0x73},
    {list_rows_third, 17, 0x74},
    {list_rows_third, 18, 0x65},
    {list_rows_third, 19, 0x72},
    {list_rows_third, 20, 0x2e},
    {list_rows_third, 22, 0x65},
    {list_rows_third, 23, 0x67},
    {list_rows_third, 24, 0x69},
    {list_rows_third, 25, 0x73},
    {list_rows_third, 26, 0x74},
    {list_rows_third, 27, 0x65},
    {list_rows_third, 28, 0x72},
    {list_rows_third, 0, 0x20},
    {list_rows_third, 1, 0x20},
    {list_rows_third, 2, 0x63},
    {list_rows_third, 3, 0x6f},
    {list_rows_third, 4, 0x72},
    {list_rows_third, 5, 0x65},
    {list_rows_third, 6, 0x70},
    {list_rows_third, 7, 0x72},
    {list_rows_third, 8, 0x69},
    {list_rows_third, 9, 0x6d},
    {list_rows_third, 10, 0x65},
    {list_rows_third, 11, 0x2e},
    {list_rows_third, 12, 0x6e},
    {list_rows_third, 13, 0x65},
    {list_rows_third, 14, 0x74},
    {list_rows_third, 15, 0x2f},
    {list_rows_third, 16, 0x66},
    {list_rows_third, 17, 0x6f},
    {list_rows_third, 18, 0x72},
    {list_rows_third, 19, 0x67},
    {list_rows_third, 20, 0x6f},
    {list_rows_third, 21, 0x74},
    {list_rows_third, 23, 0x65},
    {list_rows_third, 24, 0x74},
    {list_rows_third, 25, 0x20},
    {list_rows_third, 26, 0x69},
    {list_rows_third, 27, 0x74},
    {list_rows_third, 28, 0x20},
    {list_rows_third, 29, 0x61},
    {list_rows_third, 30, 0x74},
    {list_rows_third, 0, 0x20},
    {list_rows_third, 1, 0x20},
    {list_rows_third, 2, 0x64},
    {list_rows_third, 3, 0x65},
    {list_rows_third, 4, 0x66},
    {list_rows_third, 5, 0x67},
    {list_rows_third, 6, 0x68},
    {list_rows_third, 8, 0x69},
    {list_rows_third, 9, 0x6a},
    {list_rows_third, 10, 0x6b},
    {list_rows_third, 11, 0x6c},
    {list_rows_third, 12, 0x6d},
    {list_rows_third, 13, 0x6e},
    {list_rows_third, 14, 0x6f},
    {list_rows_third, 15, 0x70},
    {list_rows_third, 16, 0x71},
    {list_rows_third, 17, 0x72},
    {list_rows_third, 18, 0x73},
    {list_rows_third, 19, 0x74},
    {list_rows_third, 20, 0x75},
    {list_rows_third, 21, 0x76},
    {list_rows_third, 22, 0x77},
    {list_rows_third, 23, 0x78},
    {list_rows_third, 24, 0x79},
    {list_rows_third, 25, 0x7a},
    {list_rows_third, 26, 0x61},
    {list_rows_third, 27, 0x62},
    {list_rows_third, 28, 0x63},
    {list_rows_third, 0, 0x20},
    {list_rows_third, 1, 0x20},
    {list_rows_third, 2, 0x64},
    {list_rows_third, 3, 0x61},
    {list_rows_third, 4, 0x74},
    {list_rows_third, 5, 0x61},
    {list_rows_third, 7, 0x67},
    {list_rows_third, 8, 0x20},
    {list_rows_third, 9, 0x74},
    {list_rows_third, 10, 0x68},
    {list_rows_third, 11, 0x65},
    {list_rows_third, 12, 0x20},
    {list_rows_third, 13, 0x44},
    {list_rows_third, 14, 0x61},
    {list_rows_third, 15, 0x72},
    {list_rows_third, 16, 0x69},
    {list_rows_third, 17, 0x65},
    {list_rows_third, 18, 0x6e},
    {list_rows_third, 19, 0x20},
    {list_rows_third, 20, 0x43},
    {list_rows_third, 21, 0x72},
    {list_rows_third, 22, 0x75},
    {list_rows_third, 23, 0x73},
    {list_rows_third, 24, 0x61},
    {list_rows_third, 25, 0x64},
    {list_rows_third, 26, 0x65},
    {list_rows_third, 27, 0x73},
    {list_rows_third, 0, 0x20},
    {list_rows_third, 1, 0x20},
    {list_rows_third, 2, 0x5c},
    {list_rows_third, 3, 0x4f},
    {list_rows_third, 4, 0x6e},
    {list_rows_third, 5, 0x6c},
    {list_rows_third, 6, 0x69},
    {list_rows_third, 7, 0x6e},
    {list_rows_third, 8, 0x65},
    {list_rows_third, 10, 0x69},
    {list_rows_third, 11, 0x6e},
    {list_rows_third, 12, 0x67},
    {list_rows_third, 13, 0x64},
    {list_rows_third, 14, 0x6f},
    {list_rows_third, 15, 0x6d},
    {list_rows_third, 16, 0x73},
    {list_rows_third, 17, 0x5c},
    {list_rows_third, 18, 0x53},
    {list_rows_third, 19, 0x61},
    {list_rows_third, 20, 0x76},
    {list_rows_third, 21, 0x65},
    {list_rows_third, 22, 0x64},
    {list_rows_third, 23, 0x47},
    {list_rows_third, 24, 0x61},
    {list_rows_third, 25, 0x6d},
    {list_rows_third, 26, 0x65},
    {list_rows_third, 27, 0x73},
    {list_rows_third, 0, 0x20},
    {list_rows_third, 1, 0x20},
    {list_rows_third, 2, 0x72},
    {list_rows_third, 3, 0x65},
    {list_rows_third, 4, 0x67},
    {list_rows_third, 5, 0x69},
    {list_rows_third, 6, 0x73},
    {list_rows_third, 7, 0x74},
    {list_rows_third, 8, 0x65},
    {list_rows_third, 9, 0x72},
    {list_rows_third, 10, 0x65},
    {list_rows_third, 11, 0x64},
    {list_rows_third, 12, 0x20},
    {list_rows_third, 13, 0x6c},
    {list_rows_third, 14, 0x6f},
    {list_rows_third, 15, 0x67},
    {list_rows_third, 16, 0x69},
    {list_rows_third, 17, 0x6e},
    {list_rows_third, 18, 0x73},
    {list_rows_third, 20, 0x73},
    {list_rows_third, 21, 0x77},
    {list_rows_third, 22, 0x6f},
    {list_rows_third, 23, 0x72},
    {list_rows_third, 24, 0x64},
    {list_rows_third, 25, 0x20},
    {list_rows_third, 26, 0x66},
    {list_rows_third, 27, 0x6f},
    {list_rows_third, 28, 0x72},
};
enum ListRowsCalled : uint8_t { list_rows_calls_allocate, list_rows_calls_release, list_rows_calls_add_row, list_rows_calls_name_row };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ListRowsCall {
    ListRowsCalled called{};
    uint8_t argument_count{};
    ListRowsRef arguments[6]{};
    ListRowsRef result{};
};
inline constexpr ListRowsCall list_rows_calls[] = {
    {list_rows_calls_allocate, 1, {{-1, 256}}, {list_rows_first, 0}},
    {list_rows_calls_allocate, 1, {{-1, 256}}, {list_rows_second, 0}},
    {list_rows_calls_allocate, 1, {{-1, 34}}, {list_rows_third, 0}},
    {list_rows_calls_allocate, 1, {{-1, 254}}, {list_rows_row, 0}},
    {list_rows_calls_add_row, 6, {{list_rows_row, 0}, {list_rows_third, 0}, {list_rows_list_bytes, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {list_rows_row, 0}},
    {list_rows_calls_name_row, 2, {{list_rows_row, 0}, {-3, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_first, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_third, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_second, 0}}, {-1, 0}},
    {list_rows_calls_allocate, 1, {{-1, 256}}, {list_rows_first, 0}},
    {list_rows_calls_allocate, 1, {{-1, 256}}, {list_rows_second, 0}},
    {list_rows_calls_allocate, 1, {{-1, 34}}, {list_rows_third, 0}},
    {list_rows_calls_allocate, 1, {{-1, 254}}, {list_rows_row, 0}},
    {list_rows_calls_add_row, 6, {{list_rows_row, 0}, {list_rows_third, 0}, {list_rows_list_bytes, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {list_rows_row, 0}},
    {list_rows_calls_name_row, 2, {{list_rows_row, 0}, {-3, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_first, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_third, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_second, 0}}, {-1, 0}},
    {list_rows_calls_allocate, 1, {{-1, 256}}, {list_rows_first, 0}},
    {list_rows_calls_allocate, 1, {{-1, 256}}, {list_rows_second, 0}},
    {list_rows_calls_allocate, 1, {{-1, 34}}, {list_rows_third, 0}},
    {list_rows_calls_allocate, 1, {{-1, 254}}, {list_rows_row, 0}},
    {list_rows_calls_add_row, 6, {{list_rows_row, 0}, {list_rows_third, 0}, {list_rows_list_bytes, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {list_rows_row, 0}},
    {list_rows_calls_name_row, 2, {{list_rows_row, 0}, {-3, 0}}, {-1, 0}},
    {list_rows_calls_allocate, 1, {{-1, 254}}, {list_rows_row, 0}},
    {list_rows_calls_add_row, 6, {{list_rows_row, 0}, {list_rows_third, 0}, {list_rows_list_bytes, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {list_rows_row, 0}},
    {list_rows_calls_name_row, 2, {{list_rows_row, 0}, {-3, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_first, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_third, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_second, 0}}, {-1, 0}},
    {list_rows_calls_allocate, 1, {{-1, 256}}, {list_rows_first, 0}},
    {list_rows_calls_allocate, 1, {{-1, 256}}, {list_rows_second, 0}},
    {list_rows_calls_allocate, 1, {{-1, 34}}, {list_rows_third, 0}},
    {list_rows_calls_allocate, 1, {{-1, 254}}, {list_rows_row, 0}},
    {list_rows_calls_add_row, 6, {{list_rows_row, 0}, {list_rows_third, 0}, {list_rows_list_bytes, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {list_rows_row, 0}},
    {list_rows_calls_name_row, 2, {{list_rows_row, 0}, {-3, 0}}, {-1, 0}},
    {list_rows_calls_allocate, 1, {{-1, 254}}, {list_rows_row, 0}},
    {list_rows_calls_add_row, 6, {{list_rows_row, 0}, {list_rows_third, 0}, {list_rows_list_bytes, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {list_rows_row, 0}},
    {list_rows_calls_name_row, 2, {{list_rows_row, 0}, {-3, 0}}, {-1, 0}},
    {list_rows_calls_allocate, 1, {{-1, 254}}, {list_rows_row, 0}},
    {list_rows_calls_add_row, 6, {{list_rows_row, 0}, {list_rows_third, 0}, {list_rows_list_bytes, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {list_rows_row, 0}},
    {list_rows_calls_name_row, 2, {{list_rows_row, 0}, {-3, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_first, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_third, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_second, 0}}, {-1, 0}},
    {list_rows_calls_allocate, 1, {{-1, 256}}, {list_rows_first, 0}},
    {list_rows_calls_allocate, 1, {{-1, 256}}, {list_rows_second, 0}},
    {list_rows_calls_allocate, 1, {{-1, 34}}, {list_rows_third, 0}},
    {list_rows_calls_allocate, 1, {{-1, 254}}, {list_rows_row, 0}},
    {list_rows_calls_add_row, 6, {{list_rows_row, 0}, {list_rows_third, 0}, {list_rows_list_bytes, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {list_rows_row, 0}},
    {list_rows_calls_name_row, 2, {{list_rows_row, 0}, {-3, 0}}, {-1, 0}},
    {list_rows_calls_allocate, 1, {{-1, 254}}, {list_rows_row, 0}},
    {list_rows_calls_add_row, 6, {{list_rows_row, 0}, {list_rows_third, 0}, {list_rows_list_bytes, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {list_rows_row, 0}},
    {list_rows_calls_name_row, 2, {{list_rows_row, 0}, {-3, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_first, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_third, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_second, 0}}, {-1, 0}},
    {list_rows_calls_allocate, 1, {{-1, 256}}, {list_rows_first, 0}},
    {list_rows_calls_allocate, 1, {{-1, 256}}, {list_rows_second, 0}},
    {list_rows_calls_allocate, 1, {{-1, 34}}, {list_rows_third, 0}},
    {list_rows_calls_allocate, 1, {{-1, 254}}, {list_rows_row, 0}},
    {list_rows_calls_add_row, 6, {{list_rows_row, 0}, {list_rows_third, 0}, {list_rows_list_bytes, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {list_rows_row, 0}},
    {list_rows_calls_name_row, 2, {{list_rows_row, 0}, {-3, 0}}, {-1, 0}},
    {list_rows_calls_allocate, 1, {{-1, 254}}, {list_rows_row, 0}},
    {list_rows_calls_add_row, 6, {{list_rows_row, 0}, {list_rows_third, 0}, {list_rows_list_bytes, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {list_rows_row, 0}},
    {list_rows_calls_name_row, 2, {{list_rows_row, 0}, {-3, 0}}, {-1, 0}},
    {list_rows_calls_allocate, 1, {{-1, 254}}, {list_rows_row, 0}},
    {list_rows_calls_add_row, 6, {{list_rows_row, 0}, {list_rows_third, 0}, {list_rows_list_bytes, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {list_rows_row, 0}},
    {list_rows_calls_name_row, 2, {{list_rows_row, 0}, {-3, 0}}, {-1, 0}},
    {list_rows_calls_allocate, 1, {{-1, 254}}, {list_rows_row, 0}},
    {list_rows_calls_add_row, 6, {{list_rows_row, 0}, {list_rows_third, 0}, {list_rows_list_bytes, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {list_rows_row, 0}},
    {list_rows_calls_name_row, 2, {{list_rows_row, 0}, {-3, 0}}, {-1, 0}},
    {list_rows_calls_allocate, 1, {{-1, 254}}, {list_rows_row, 0}},
    {list_rows_calls_add_row, 6, {{list_rows_row, 0}, {list_rows_third, 0}, {list_rows_list_bytes, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {list_rows_row, 0}},
    {list_rows_calls_name_row, 2, {{list_rows_row, 0}, {-3, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_first, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_third, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_second, 0}}, {-1, 0}},
    {list_rows_calls_allocate, 1, {{-1, 256}}, {list_rows_first, 0}},
    {list_rows_calls_allocate, 1, {{-1, 256}}, {list_rows_second, 0}},
    {list_rows_calls_allocate, 1, {{-1, 34}}, {list_rows_third, 0}},
    {list_rows_calls_allocate, 1, {{-1, 254}}, {list_rows_row, 0}},
    {list_rows_calls_add_row, 6, {{list_rows_row, 0}, {list_rows_third, 0}, {list_rows_list_bytes, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {list_rows_row, 0}},
    {list_rows_calls_name_row, 2, {{list_rows_row, 0}, {-3, 0}}, {-1, 0}},
    {list_rows_calls_allocate, 1, {{-1, 254}}, {list_rows_row, 0}},
    {list_rows_calls_add_row, 6, {{list_rows_row, 0}, {list_rows_third, 0}, {list_rows_list_bytes, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {list_rows_row, 0}},
    {list_rows_calls_name_row, 2, {{list_rows_row, 0}, {-3, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_first, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_third, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_second, 0}}, {-1, 0}},
    {list_rows_calls_allocate, 1, {{-1, 256}}, {list_rows_first, 0}},
    {list_rows_calls_allocate, 1, {{-1, 256}}, {list_rows_second, 0}},
    {list_rows_calls_allocate, 1, {{-1, 34}}, {list_rows_third, 0}},
    {list_rows_calls_allocate, 1, {{-1, 254}}, {list_rows_row, 0}},
    {list_rows_calls_add_row, 6, {{list_rows_row, 0}, {list_rows_third, 0}, {list_rows_list_bytes, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {list_rows_row, 0}},
    {list_rows_calls_name_row, 2, {{list_rows_row, 0}, {-3, 0}}, {-1, 0}},
    {list_rows_calls_allocate, 1, {{-1, 254}}, {list_rows_row, 0}},
    {list_rows_calls_add_row, 6, {{list_rows_row, 0}, {list_rows_third, 0}, {list_rows_list_bytes, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {list_rows_row, 0}},
    {list_rows_calls_name_row, 2, {{list_rows_row, 0}, {-3, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_first, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_third, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_second, 0}}, {-1, 0}},
    {list_rows_calls_allocate, 1, {{-1, 256}}, {list_rows_first, 0}},
    {list_rows_calls_allocate, 1, {{-1, 256}}, {list_rows_second, 0}},
    {list_rows_calls_allocate, 1, {{-1, 34}}, {list_rows_third, 0}},
    {list_rows_calls_allocate, 1, {{-1, 254}}, {list_rows_row, 0}},
    {list_rows_calls_add_row, 6, {{list_rows_row, 0}, {list_rows_third, 0}, {list_rows_list_bytes, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {list_rows_row, 0}},
    {list_rows_calls_name_row, 2, {{list_rows_row, 0}, {-3, 0}}, {-1, 0}},
    {list_rows_calls_allocate, 1, {{-1, 254}}, {list_rows_row, 0}},
    {list_rows_calls_add_row, 6, {{list_rows_row, 0}, {list_rows_third, 0}, {list_rows_list_bytes, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {list_rows_row, 0}},
    {list_rows_calls_name_row, 2, {{list_rows_row, 0}, {-3, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_first, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_third, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_second, 0}}, {-1, 0}},
    {list_rows_calls_allocate, 1, {{-1, 256}}, {list_rows_first, 0}},
    {list_rows_calls_allocate, 1, {{-1, 256}}, {list_rows_second, 0}},
    {list_rows_calls_allocate, 1, {{-1, 34}}, {list_rows_third, 0}},
    {list_rows_calls_allocate, 1, {{-1, 254}}, {list_rows_row, 0}},
    {list_rows_calls_add_row, 6, {{list_rows_row, 0}, {list_rows_third, 0}, {list_rows_list_bytes, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {list_rows_row, 0}},
    {list_rows_calls_name_row, 2, {{list_rows_row, 0}, {-3, 0}}, {-1, 0}},
    {list_rows_calls_allocate, 1, {{-1, 254}}, {list_rows_row, 0}},
    {list_rows_calls_add_row, 6, {{list_rows_row, 0}, {list_rows_third, 0}, {list_rows_list_bytes, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {list_rows_row, 0}},
    {list_rows_calls_name_row, 2, {{list_rows_row, 0}, {-3, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_first, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_third, 0}}, {-1, 0}},
    {list_rows_calls_release, 1, {{list_rows_second, 0}}, {-1, 0}},
};
// End of reference cases ygkqgsxvhz.
// clang-format on

/// Each recorded line gives as many rows as Kingdoms' own list adds, the last with the same text.
void check_recorded_rows() {
    for (const ListRowsCase& c : list_rows_cases) {
        std::array<char, 40> last{};
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const ListRowsChange& change = list_rows_changes[c.first_change + i];
            if (change.buffer == list_rows_third)
                last.at(change.offset) = static_cast<char>(change.value);
        }
        std::size_t added = 0;
        for (uint32_t i = 0; i < c.call_count; ++i)
            added += list_rows_calls[c.first_call + i].called == list_rows_calls_add_row;
        const Rows rows = broken(reinterpret_cast<const char*>(c.text_bytes_line));
        OA_CHECK(c.limit == shell::kListRowCharacters);
        OA_CHECK(rows.size() == added);
        OA_CHECK(!rows.empty() && rows.back() == last.data());
    }
}

/// The rows Kingdoms' own status lists give ten lines. The rows of the sixth
/// are the ones a refused password shows.
void check_list_rows() {
    struct Case {
        const char* line;
        Rows rows;
    };

    const Case cases[] = {
        {"Permission Granted", {"Permission Granted"}},
        {"123456789 123456789 1234567890", {"123456789 123456789 1234567890"}},
        {"123456789 123456789 12345678901", {"123456789 123456789", "  12345678901"}},
        {"If you are a registered user, check Username and/or Password for errors.",
         {"If you are a registered user,", "  check Username and/or", "  Password for errors."}},
        {"Otherwise, press the register button to register.",
         {"Otherwise, press the register", "  button to register."}},
        {"The password you provided was not correct for the username.  Check the values and try "
         "again. Forgot it? Reset it at coreprime.net/forgot",
         {"The password you provided was",
          "  not correct for the username.",
          "  Check the values and try",
          "  again. Forgot it? Reset it at",
          "  coreprime.net/forgot"}},
        {"abcdefghijklmnopqrstuvwxyzabcdefgh", {"abcdefghijklmnopqrstuvwxyzabc", "  defgh"}},
        {"Checking the Darien Crusades data", {"Checking the Darien Crusades", "  data"}},
        {"C:\\Games\\Kingdoms\\SavedGames\\Online",
         {"C:\\Games\\Kingdoms\\SavedGames", "  \\Online"}},
        {"You must enter a password for registered logins",
         {"You must enter a password for", "  registered logins"}}
    };
    for (const Case& c : cases)
        OA_CHECK(broken(c.line) == c.rows);
    OA_CHECK(broken("").empty());
}

/// The words of a list's rows.
Rows texts(const mp::DialogueList& list) {
    Rows found;
    for (const mp::DialogueRow& row : list.rows)
        found.push_back(row.text);
    return found;
}

/// The list a dialogue gives for a control; an empty one when it gives none.
mp::DialogueList list_of(const ShellDialogue& dialogue, std::string_view control) {
    for (const mp::DialogueList& list : dialogue.lists())
        if (list.control == control)
            return list;
    return {};
}

// clang-format off
// Reference cases, generated: set zpytrgxnhn, 1 case. Do not edit by hand.
enum BoneyardsUpdateLoginConsoleBuffer : int8_t { boneyards_update_login_console_object };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BoneyardsUpdateLoginConsoleRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BoneyardsUpdateLoginConsoleCase {
    const char* name{};
    BoneyardsUpdateLoginConsoleRef self{};
};
inline constexpr BoneyardsUpdateLoginConsoleCase boneyards_update_login_console_cases[] = {
    {"idle", {boneyards_update_login_console_object, 0}},
};
// End of reference cases zpytrgxnhn.
// clang-format on

/// The consoles' recorded starting state: the update console shows, idle,
/// before its first frame.
void check_recorded_start() {
    for (const BoneyardsUpdateLoginConsoleCase& c : boneyards_update_login_console_cases) {
        OA_CHECK(c.self.buffer == boneyards_update_login_console_object && c.self.offset == 0);
        ShellDialogue dialogue;
        dialogue.open(&fake_service, 0, "");
        OA_CHECK(dialogue.screen() == shell::kUpdateScreen);
        OA_CHECK(!dialogue.leaves());
        OA_CHECK(texts(list_of(dialogue, "UpdateStatus")).size() == 1);
    }
}

/// The columns of the bar's middle row in the given sample.
int32_t columns_in(const mp::DialoguePicture& bar, uint16_t sample) {
    const auto middle = bar.samples.subspan(
        static_cast<std::size_t>(bar.height / 2 * bar.width), static_cast<std::size_t>(bar.width)
    );
    return static_cast<int32_t>(std::ranges::count(middle, sample));
}

/// The progress bar: the toolkit fills it from the left across its whole
/// height, value over range of its width, in the brush's colour.
void check_progress_fill() {
    const uint16_t blue = oa::kingdoms::present::palette::pack_sample(13, 14, 240);
    Widget bar;
    bar.width = shell::kProgressWidth;
    bar.height = shell::kProgressHeight;
    const auto [red, green, blue_part, opacity] = shell::kProgressBrush;
    const panel::Brush brush{red, green, blue_part, opacity};
    const auto half = panel::progress_fill(bar, 500, 1000, brush, mp::dialogue_clear_sample);
    OA_CHECK(half.size() == static_cast<std::size_t>(bar.width * bar.height));
    for (int32_t row = 0; row < bar.height; ++row)
        for (int32_t column = 0; column < bar.width; ++column)
            OA_CHECK(
                half[static_cast<std::size_t>(row * bar.width + column)] ==
                (column < 83 ? blue : mp::dialogue_clear_sample)
            );
    const auto empty = panel::progress_fill(bar, 0, 1000, brush, mp::dialogue_clear_sample);
    OA_CHECK(std::ranges::all_of(empty, [](uint16_t s) { return s == mp::dialogue_clear_sample; }));
    const auto full = panel::progress_fill(bar, 1000, 1000, brush, mp::dialogue_clear_sample);
    OA_CHECK(std::ranges::all_of(full, [&](uint16_t s) { return s == blue; }));
}

/// The update console: the pass fills its lines and its bar, then the login
/// console opens.
void check_update_pass() {
    const uint16_t blue = oa::kingdoms::present::palette::pack_sample(13, 14, 240);
    ShellDialogue dialogue;
    OA_CHECK(dialogue.screen().empty() && dialogue.lists().empty() && dialogue.pictures().empty());
    dialogue.open(&fake_service, 0, "");
    OA_CHECK(dialogue.screen() == shell::kUpdateScreen);
    OA_CHECK(texts(list_of(dialogue, "UpdateStatus")) == Rows{"Checking for updates..."});
    OA_CHECK(dialogue.pictures().size() == 1);
    OA_CHECK(dialogue.pictures()[0].control == "ProgressBar");
    OA_CHECK(columns_in(dialogue.pictures()[0], blue) == 0);
    int32_t filled = 0;
    uint32_t revision = list_of(dialogue, "UpdateStatus").revision;
    for (int32_t frame = 1; frame < screens::kUpdatePassFrames; ++frame) {
        dialogue.step();
        OA_CHECK(dialogue.screen() == shell::kUpdateScreen);
        const auto& bar = dialogue.pictures()[0];
        OA_CHECK(bar.width == shell::kProgressWidth && bar.height == shell::kProgressHeight);
        const int32_t now = columns_in(bar, blue);
        OA_CHECK(now >= filled);
        OA_CHECK(
            now == frame * screens::kUpdatePassFillFull / screens::kUpdatePassFrames *
                       shell::kProgressWidth / screens::kUpdatePassFillFull
        );
        filled = now;
        // The list is drawn again with each rise of the bar, showing its newest row.
        const auto list = list_of(dialogue, "UpdateStatus");
        OA_CHECK(list.revision != revision && list.follows);
        revision = list.revision;
    }
    OA_CHECK(
        (texts(list_of(dialogue, "UpdateStatus")) == Rows{
                                                         "Checking for updates...",
                                                         "Contacting update server",
                                                         "Checking boneyards.hpi",
                                                         "Checking boneyards2.hpi",
                                                         "Checking the Darien Crusades",
                                                         "  data",
                                                         "Checking the Crusades battles",
                                                         "Checking the Crusades map",
                                                         "Update sequence complete"
                                                     })
    );
    dialogue.step();
    OA_CHECK(dialogue.screen() == shell::kLoginScreen);
    OA_CHECK(dialogue.pictures().empty());
    OA_CHECK(
        (texts(list_of(dialogue, "Status")) == Rows{
                                                   "Welcome to the Boneyards.",
                                                   "If this is your first time",
                                                   "here, press the ",
                                                   "button at the upper right",
                                                   "corner to register."
                                               })
    );
    OA_CHECK(texts(list_of(dialogue, "ServerList")) == Rows{shell::kMasterServerLabel});
    OA_CHECK(list_of(dialogue, "ServerList").selected == 0);
    // The login console stays as it is.
    dialogue.step();
    OA_CHECK(dialogue.screen() == shell::kLoginScreen);
}

/// A login console's controls as a panel built by hand.
Widget login_panel() {
    Widget root;
    for (const char* name : {"Username", "Password", "Okay", "Cancel", "Register", "GuestLogin"}) {
        Widget& w = root.children.emplace_back();
        w.name.text = name;
        w.kind = name == std::string_view("Username") || name == std::string_view("Password")
                     ? Kind::edit_box
                     : Kind::button;
        w.state = 2;
    }
    return root;
}

/// Tells whether a login is on its way: with both entries typed, Okay is
/// greyed only then.
bool logging_in(ShellDialogue& dialogue, const oa::AssetStore& files) {
    Widget root = login_panel();
    for (const char* entry : {"Username", "Password"}) {
        Widget* w = panel::find(root, entry);
        w->edit_text = {6, "oa_any"};
    }
    (void)dialogue.refresh(root, files);
    return panel::find(root, "Okay")->state == 0;
}

void type_in(Widget& root, std::string_view entry, std::string_view text) {
    Widget* w = panel::find(root, entry);
    OA_CHECK(w != nullptr);
    if (w != nullptr)
        w->edit_text = {static_cast<int32_t>(text.size()), std::string(text)};
}

/// Opens a dialogue on its login console.
void reach_login(ShellDialogue& dialogue, const char* saved_name) {
    dialogue.open(&fake_service, 0, saved_name);
    for (int32_t frame = 0; frame < screens::kUpdatePassFrames; ++frame)
        dialogue.step();
    OA_CHECK(dialogue.screen() == shell::kLoginScreen);
}

/// The rows of the status list after the first `seen`.
Rows since(const ShellDialogue& dialogue, std::size_t seen) {
    const Rows all = texts(list_of(dialogue, "Status"));
    return {all.begin() + static_cast<std::ptrdiff_t>(std::min(seen, all.size())), all.end()};
}

/// The login console: Okay waits for a name and a password, logs in with
/// them, a refusal says why, and the dossier closes the consoles.
void check_login(const oa::AssetStore& files) {
    asked = {};
    ShellDialogue dialogue;
    reach_login(dialogue, "");
    Widget root = login_panel();
    dialogue.opened(root, files);
    OA_CHECK(panel::typed(root, "Username").empty());
    OA_CHECK(panel::find(root, "GuestLogin")->state == 0);
    OA_CHECK(panel::find(root, "Okay")->state == 0);
    OA_CHECK(!dialogue.refresh(root, files));
    // An empty password cannot log in.
    type_in(root, "Username", "oa_check");
    OA_CHECK(!dialogue.refresh(root, files) && panel::find(root, "Okay")->state == 0);
    dialogue.press(root, "Okay");
    OA_CHECK(asked.logins == 0);
    type_in(root, "Password", "secret");
    OA_CHECK(dialogue.refresh(root, files) && panel::find(root, "Okay")->state == 2);
    constexpr std::size_t prompt = std::size(shell::kFirstVisitPrompt);
    dialogue.press(root, "Okay");
    OA_CHECK(asked.logins == 1);
    OA_CHECK(asked.name == "oa_check" && asked.password == "secret");
    // The login goes to the entry the server list selects.
    OA_CHECK(asked.server.empty());
    OA_CHECK(logging_in(dialogue, files));
    // While the login is on its way Okay is greyed, and a press waits.
    OA_CHECK(dialogue.refresh(root, files) && panel::find(root, "Okay")->state == 0);
    dialogue.press(root, "Okay");
    OA_CHECK(asked.logins == 1);
    dialogue.login_report(screens::kLoginContactText);
    dialogue.login_report(screens::kLoginClearanceText);
    dialogue.login_report(kWrongPassword);
    dialogue.login_ended();
    OA_CHECK(!logging_in(dialogue, files));
    OA_CHECK(
        (since(dialogue, prompt) == Rows{
                                        "Searching for a Server",
                                        "Server System Found...",
                                        "Requesting Permission",
                                        "PERMISSION DENIED",
                                        "If you are a registered user,",
                                        "  check Username and/or",
                                        "  Password for errors.",
                                        "Otherwise, press the register",
                                        "  button to register.",
                                        "The password you provided was",
                                        "  not correct for the username.",
                                        "  Check the values and try",
                                        "  again. Forgot it? Reset it at",
                                        "  coreprime.net/forgot"
                                    })
    );
    OA_CHECK(dialogue.screen() == shell::kLoginScreen);
    // The player tries again and is let in.
    OA_CHECK(dialogue.refresh(root, files) && panel::find(root, "Okay")->state == 2);
    const std::size_t refused = texts(list_of(dialogue, "Status")).size();
    type_in(root, "Password", "zebras");
    dialogue.press(root, "Okay");
    OA_CHECK(asked.logins == 2 && asked.password == "zebras");
    // Register opens nothing until the registration console is given to the login.
    dialogue.press(root, "Register");
    OA_CHECK(dialogue.screen() == shell::kLoginScreen && logging_in(dialogue, files));
    dialogue.login_report(screens::kLoginContactText);
    dialogue.login_report(screens::kLoginClearanceText);
    dialogue.login_granted();
    OA_CHECK(
        (since(dialogue, refused) == Rows{
                                         "Searching for a Server",
                                         "Server System Found...",
                                         "Requesting Permission",
                                         "Permission Granted"
                                     })
    );
    dialogue.close();
    OA_CHECK(dialogue.screen().empty() && dialogue.lists().empty());
    OA_CHECK(!dialogue.holds(shell::kLoginScreen) && dialogue.holds("bywarconsole"));
    OA_CHECK(!dialogue.leaves());
    OA_CHECK(asked.cancels == 0);

    // A login remembered from before opens with the other prompt and its name.
    ShellDialogue again;
    reach_login(again, "oa_check");
    OA_CHECK(
        (texts(list_of(again, "Status")) == Rows{
                                                "Welcome to the Boneyards.",
                                                "Enter your username and",
                                                "password, or press the",
                                                "button at the upper right",
                                                "corner to register."
                                            })
    );
    Widget second = login_panel();
    again.opened(second, files);
    OA_CHECK(panel::typed(second, "Username") == "oa_check");
    OA_CHECK(panel::find(second, "Username")->edit_text.length == 8);
    // A server that cannot be reached says so without a refusal.
    type_in(second, "Password", "secret");
    again.press(second, "Okay");
    again.login_report("Server Not responding");
    again.login_ended();
    OA_CHECK(texts(list_of(again, "Status")).back() == "Server Not responding");
    OA_CHECK(texts(list_of(again, "Status")).size() == std::size(shell::kReturningPrompt) + 2);
    // Cancel while a login is on its way gives it up and leaves, once.
    again.press(second, "Okay");
    OA_CHECK(logging_in(again, files));
    again.press(second, "Cancel");
    OA_CHECK(asked.cancels == 1);
    OA_CHECK(again.screen().empty() && again.leaves() && !again.leaves());

    // A service that refuses at once says so.
    oa::boneyards::BoneyardsService refusing = fake_service;
    refusing.login = [](void*, const oa::boneyards::LoginRequest*) {
        return oa::boneyards::ServiceResult::failed;
    };
    ShellDialogue closed;
    closed.open(&refusing, 0, "oa_check");
    for (int32_t frame = 0; frame < screens::kUpdatePassFrames; ++frame)
        closed.step();
    Widget third = login_panel();
    closed.opened(third, files);
    type_in(third, "Password", "secret");
    closed.press(third, "Okay");
    OA_CHECK(!logging_in(closed, files));
    OA_CHECK(
        (since(closed, std::size(shell::kReturningPrompt)) ==
         Rows{"Searching for a Server", "Server Not responding"})
    );
    // Escape leaves as Cancel does.
    closed.dismiss();
    OA_CHECK(closed.screen().empty() && closed.leaves());
}

/// What one login leaves behind does not reach the next: a refusal's lines,
/// a leave, and the console's lines are each the visit's own.
void check_logins_apart(const oa::AssetStore& files) {
    asked = {};
    ShellDialogue dialogue;
    reach_login(dialogue, "oa_check");
    Widget root = login_panel();
    dialogue.opened(root, files);
    type_in(root, "Password", "secret");
    // A login given up while the server checks the account is not refused
    // by the next login's failure.
    dialogue.press(root, "Okay");
    dialogue.login_report(screens::kLoginContactText);
    dialogue.login_report(screens::kLoginClearanceText);
    dialogue.login_ended();
    std::size_t seen = texts(list_of(dialogue, "Status")).size();
    dialogue.press(root, "Okay");
    dialogue.login_report("Server Not responding");
    dialogue.login_ended();
    OA_CHECK((since(dialogue, seen) == Rows{"Searching for a Server", "Server Not responding"}));
    // A refusal is told once, and a later line after it alone.
    dialogue.press(root, "Okay");
    dialogue.login_report(screens::kLoginClearanceText);
    dialogue.login_report("Account locked");
    seen = texts(list_of(dialogue, "Status")).size();
    dialogue.login_report("Try later");
    OA_CHECK((since(dialogue, seen) == Rows{"Try later"}));
    // Each line of a report is a row of its own, and the screens see that
    // the list changed.
    uint32_t revision = list_of(dialogue, "Status").revision;
    seen = texts(list_of(dialogue, "Status")).size();
    dialogue.login_report("first\nsecond");
    OA_CHECK((since(dialogue, seen) == Rows{"first", "second"}));
    OA_CHECK(list_of(dialogue, "Status").revision != revision);
    revision = list_of(dialogue, "Status").revision;
    dialogue.login_granted();
    OA_CHECK(list_of(dialogue, "Status").revision != revision);
    // Opening again shows only the prompt.
    reach_login(dialogue, "oa_check");
    OA_CHECK(texts(list_of(dialogue, "Status")).size() == std::size(shell::kReturningPrompt));
    // A leave is told once and not after the next opening, and the consoles
    // take no line after it.
    dialogue.dismiss();
    OA_CHECK(dialogue.lists().empty());
    dialogue.login_report("Server Not responding");
    dialogue.login_granted();
    OA_CHECK(dialogue.lists().empty() && dialogue.screen().empty());
    reach_login(dialogue, "oa_check");
    OA_CHECK(!dialogue.leaves());
    dialogue.close();
    OA_CHECK(dialogue.lists().empty() && dialogue.screen().empty());
}

/// What the consoles tell the screens about their entries and pages.
void check_edges(const oa::AssetStore& files) {
    ShellDialogue dialogue;
    OA_CHECK(dialogue.masked("Password") && !dialogue.masked("Username"));
    OA_CHECK(dialogue.text_limit("Username") == 15 && dialogue.text_limit("Password") == 15);
    OA_CHECK(dialogue.text_limit("Okay") == 0);
    OA_CHECK(dialogue.take_notice().text.empty());
    OA_CHECK(dialogue.scroll().slider.empty() && dialogue.scroll().last == 0);
    dialogue.scroll_to(3);
    dialogue.agree();
    OA_CHECK(dialogue.holds(shell::kUpdateScreen) && !dialogue.holds(shell::kLoginScreen));
    // Nothing happens before a console shows, nor a press on the update console.
    Widget root = login_panel();
    dialogue.press(root, "Cancel");
    dialogue.dismiss();
    OA_CHECK(!dialogue.leaves());
    dialogue.opened(root, files);
    OA_CHECK(panel::find(root, "Okay")->state == 2);
    dialogue.open(&fake_service, 1, "");
    dialogue.press(root, "Cancel");
    OA_CHECK(dialogue.screen() == shell::kUpdateScreen && !dialogue.leaves());
    // The update console has no Okay of its own to grey.
    OA_CHECK(!dialogue.refresh(root, files) && panel::find(root, "Okay")->state == 2);
    dialogue.login_report(nullptr);
    dialogue.close();
    OA_CHECK(dialogue.screen().empty());
    // Opening again starts the pass over.
    dialogue.open(&fake_service, 1, "oa_check");
    OA_CHECK(dialogue.screen() == shell::kUpdateScreen);
    OA_CHECK(texts(list_of(dialogue, "UpdateStatus")).size() == 1);
    dialogue.close();
    OA_CHECK(dialogue.screen().empty() && !dialogue.leaves());
    // Without a service Okay sends nothing.
    asked = {};
    ShellDialogue lonely;
    lonely.open(nullptr, 0, "oa_check");
    for (int32_t frame = 0; frame < screens::kUpdatePassFrames; ++frame)
        lonely.step();
    Widget panel_alone = login_panel();
    lonely.opened(panel_alone, files);
    type_in(panel_alone, "Password", "secret");
    lonely.press(panel_alone, "Okay");
    OA_CHECK(asked.logins == 0 && !logging_in(lonely, files));
}

/// The consoles on the War Room tests' stage, with the dialogue played each
/// frame as the War Room session plays it.
struct Stage : public room::Stage {
    Stage(oa::AssetStore& files, ShellDialogue& shown)
        : room::Stage(files, shown, [&shown](uint32_t) { shown.step(); }) {}

    [[nodiscard]] std::string shown(std::string_view entry) const {
        return screens.shown_text(at(entry));
    }

    /// The names of the controls of the screen in front, in order.
    [[nodiscard]] std::vector<std::string> names() const {
        std::vector<std::string> found;
        for (const Widget& w : screens.controls())
            found.push_back(w.name.text);
        return found;
    }
};

/// The update console on the screens: its bar where the console places it,
/// its list filling, and every control but Cancel staying on it, as
/// flow/specs/navigation.json has it.
void check_update_console(oa::AssetStore& files) {
    ShellDialogue dialogue;
    dialogue.open(&fake_service, 0, "");
    Stage stage(files, dialogue);
    const Widget& bar = stage.at("ProgressBar");
    OA_CHECK(bar.kind == Kind::progress);
    OA_CHECK(bar.width == shell::kProgressWidth && bar.height == shell::kProgressHeight);
    stage.step(1);
    OA_CHECK(stage.rows("UpdateStatus") == Rows{"Checking for updates..."});
    stage.step(20);
    OA_CHECK(stage.rows("UpdateStatus").size() > 1);
    const auto names = stage.names();
    OA_CHECK(names.size() == 9);
    for (std::size_t index = 0; index < names.size(); ++index) {
        if (names[index] == "Cancel")
            continue;
        (void)stage.screens.activate(index);
        (void)stage.screens.update();
        OA_CHECK(stage.on(shell::kUpdateScreen));
    }
    // Cancel goes back to the game's choice of connection.
    (void)stage.screens.activate(stage.place("Cancel"));
    (void)stage.screens.update();
    OA_CHECK(stage.on(kSelectGame));
    // Escape does the same.
    ShellDialogue other;
    other.open(&fake_service, 0, "");
    Stage escaped(files, other);
    escaped.key(kEscape);
    OA_CHECK(escaped.on(kSelectGame));
}

/// The login console on the screens: the saved name, the server list, the
/// masked password, every control, the refusal's rows and Cancel.
void check_login_console(oa::AssetStore& files) {
    asked = {};
    ShellDialogue dialogue;
    dialogue.open(&fake_service, 0, "oa_check");
    Stage stage(files, dialogue);
    stage.step(screens::kUpdatePassFrames);
    OA_CHECK(stage.on(shell::kLoginScreen));
    const auto names = stage.names();
    OA_CHECK(names.size() == 22);
    OA_CHECK(stage.typed("Username") == "oa_check");
    OA_CHECK(stage.at("GuestLogin").state == 0);
    OA_CHECK(stage.at("Okay").state == 0);
    OA_CHECK(stage.rows("ServerList") == Rows{shell::kMasterServerLabel});
    OA_CHECK(
        (stage.rows("Status") == Rows{
                                     "Welcome to the Boneyards.",
                                     "Enter your username and",
                                     "password, or press the",
                                     "button at the upper right",
                                     "corner to register."
                                 })
    );
    // The password shows asterisks, the same for two of one length.
    stage.click("Password");
    OA_CHECK(stage.screens.takes_text());
    stage.screens.type("secret");
    (void)stage.screens.update();
    OA_CHECK(stage.typed("Password") == "secret");
    const std::string secret = stage.shown("Password");
    OA_CHECK(secret == "******");
    OA_CHECK(stage.shown("Username") == "oa_check");
    OA_CHECK(stage.at("Okay").state == 2);
    for (int i = 0; i < 6; ++i)
        stage.key(kBackspace);
    OA_CHECK(stage.typed("Password").empty());
    OA_CHECK(stage.at("Okay").state == 0);
    stage.screens.type("zebras");
    (void)stage.screens.update();
    OA_CHECK(stage.typed("Password") == "zebras" && stage.shown("Password") == secret);

    // Every control but Okay, Register and Cancel stays on the console and sends nothing.
    for (std::size_t index = 0; index < names.size(); ++index) {
        if (names[index] == "Okay" || names[index] == "Register" || names[index] == "Cancel")
            continue;
        (void)stage.screens.activate(index);
        (void)stage.screens.update();
        OA_CHECK(stage.on(shell::kLoginScreen));
    }
    OA_CHECK(asked.logins == 0);
    stage.click("Register");
    OA_CHECK(stage.on(shell::kLoginScreen) && asked.logins == 0);
    // Okay logs in with what was typed, once.
    stage.click("Okay");
    OA_CHECK(asked.logins == 1 && asked.name == "oa_check" && asked.password == "zebras");
    OA_CHECK(stage.at("Okay").state == 0);
    stage.click("Okay");
    OA_CHECK(asked.logins == 1);
    // The refusal's rows end the status list, the newest in view.
    dialogue.login_report(screens::kLoginContactText);
    dialogue.login_report(screens::kLoginClearanceText);
    dialogue.login_report(kWrongPassword);
    dialogue.login_ended();
    stage.step(1);
    const Rows status = stage.rows("Status");
    OA_CHECK(!status.empty() && status.back() == "  coreprime.net/forgot");
    OA_CHECK(stage.at("Okay").state == 2);
    // Cancel leaves the War Room.
    stage.click("Cancel");
    OA_CHECK(stage.on(kSelectGame));
    OA_CHECK(asked.cancels == 0);

    // Escape while a login is on its way gives it up.
    ShellDialogue other;
    other.open(&fake_service, 0, "oa_check");
    Stage escaped(files, other);
    escaped.step(screens::kUpdatePassFrames);
    escaped.click("Password");
    escaped.screens.type("secret");
    (void)escaped.screens.update();
    escaped.click("Okay");
    OA_CHECK(asked.logins == 2 && escaped.at("Okay").state == 0);
    escaped.key(kEscape);
    OA_CHECK(asked.cancels == 1);
    OA_CHECK(escaped.on(kSelectGame));

    // The dossier closes the login console.
    ShellDialogue last;
    last.open(&fake_service, 0, "oa_check");
    Stage done(files, last);
    done.step(screens::kUpdatePassFrames);
    // An entry takes no more than a name's characters.
    done.click("Username");
    done.screens.type("abcdefghijklmnop");
    (void)done.screens.update();
    OA_CHECK(done.typed("Username").size() == 15);
    done.click("Password");
    done.screens.type("secret");
    (void)done.screens.update();
    done.click("Okay");
    OA_CHECK(asked.logins == 3 && asked.name.size() == 15);
    last.login_granted();
    last.close();
    done.step(1);
    // With nothing under the consoles, the screens go back to the update console.
    OA_CHECK(done.on(shell::kUpdateScreen));
}

} // namespace

int main(int argc, char** argv) {
    fake_service.login = fake_login;
    fake_service.cancel_login = fake_cancel;
    const bool data = argc > 1 && std::string_view(argv[1]) == "--data";
    if (!data) {
        const auto home = oa::test::make_scratch_directory("oa-by-shell");
        {
            const oa::AssetStore files(home);
            check_list_rows();
            check_recorded_rows();
            check_recorded_start();
            check_progress_fill();
            check_update_pass();
            check_login(files);
            check_logins_apart(files);
            check_edges(files);
        }
        std::error_code ignored;
        std::filesystem::remove_all(home, ignored);
        return oa::test::check_exit_status();
    }
    const auto folder = oa::test::require_kingdoms_game_directory("the War Room consoles");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    check_update_console(store);
    check_login_console(store);
    return oa::test::check_exit_status();
}
