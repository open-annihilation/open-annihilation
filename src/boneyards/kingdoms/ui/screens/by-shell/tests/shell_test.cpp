// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The War Room's update, login and registration consoles. Without game data: the rows of
// each list and how a long line is broken, the update pass and its bar, a
// login the test answers, and the registration consoles over a browser the
// test plays. With game data, on the game's multiplayer screens: every control
// of the consoles, the typed name and masked password, the server list, the
// saved name, the registration page's address and code, and the form.

#include "oa/boneyards/kingdoms_ui_screens_by_shell.hpp"

#include "oa/boneyards/screens/registration.hpp"
#include "oa/boneyards/war_room_stage.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/kingdoms/ui/screens_multiplayer.hpp"
#include "oa/platform/files.hpp"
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
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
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
namespace language = oa::kingdoms::ui::language;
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

/// The servers the test's service lists, and the one it has selected.
struct Servers {
    Rows listed{"CorePrime (Alpha)"};
    std::string selected{"CorePrime (Alpha)"};
};

Servers servers;

void list_servers(void*, void (*entry)(void*, const char*), void* context) {
    for (const std::string& location : servers.listed)
        entry(context, location.c_str());
}

const char* current_server(void*) {
    return servers.selected.c_str();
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
        // The fill is as clear as the brush: the empty part of the bar has no sample.
        OA_CHECK(
            bar.alpha.size() == bar.samples.size() &&
            std::ranges::all_of(bar.alpha, [](uint8_t opacity) {
                return opacity == shell::kProgressBrush[3];
            })
        );
        // The bar is full from the moment the last line comes, and not before.
        const auto rows = texts(list_of(dialogue, "UpdateStatus"));
        OA_CHECK(!rows.empty());
        const bool last_line = !rows.empty() && rows.back() == "Update sequence complete";
        OA_CHECK(last_line == (now == 166));
        OA_CHECK(last_line == (frame >= 45));
        filled = now;
        // The list is drawn again with each rise of the bar, showing its newest row.
        const auto list = list_of(dialogue, "UpdateStatus");
        OA_CHECK(list.revision != revision && list.follows);
        revision = list.revision;
    }
    const auto verified = texts(list_of(dialogue, "UpdateStatus"));
    OA_CHECK(verified.size() == 8);
    if (verified.size() == 8) {
        OA_CHECK(verified[1] == "boneyards.hpi: begin verify (file size: 460225)");
        OA_CHECK(verified[6] == "meta.hpi: begin verify (file size: 2105720)");
    }
    dialogue.step();
    OA_CHECK(dialogue.screen() == shell::kLoginScreen);
    OA_CHECK(dialogue.pictures().empty());
    OA_CHECK(
        (texts(list_of(dialogue, "Status")) == Rows{
                                                   "Welcome to the Boneyards.",
                                                   "If this is your first time",
                                                   "here, press the Register",
                                                   "button at the upper right",
                                                   "corner to register."
                                               })
    );
    OA_CHECK(texts(list_of(dialogue, "ServerList")) == Rows{"CorePrime (Alpha)"});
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
    // Each says why it is grey.
    const auto help = [&](std::string_view name) {
        return panel::find(root, name)->help.text.text;
    };
    OA_CHECK(help("GuestLogin") == shell::kNoGuestsHelp);
    OA_CHECK(help("Okay") == shell::kMissingHelp);
    // An empty password cannot log in.
    type_in(root, "Username", "oa_check");
    OA_CHECK(!dialogue.refresh(root, files) && panel::find(root, "Okay")->state == 0);
    dialogue.press(root, "Okay");
    OA_CHECK(asked.logins == 0);
    type_in(root, "Password", "secret");
    OA_CHECK(dialogue.refresh(root, files) && panel::find(root, "Okay")->state == 2);
    OA_CHECK(help("Okay") != shell::kMissingHelp);
    constexpr std::size_t prompt = std::size(shell::kFirstVisitPrompt);
    dialogue.press(root, "Okay");
    OA_CHECK(asked.logins == 1);
    OA_CHECK(asked.name == "oa_check" && asked.password == "secret");
    OA_CHECK(asked.server == "CorePrime (Alpha)");
    // The longest name an account has fits its entry and is sent whole.
    OA_CHECK(dialogue.text_limit("Username") == 16 && dialogue.text_limit("Password") == 15);
    {
        ShellDialogue longest;
        reach_login(longest, "");
        Widget console = login_panel();
        longest.opened(console, files);
        type_in(console, "Username", "Sixteen--letters");
        type_in(console, "Password", "secret");
        OA_CHECK(longest.refresh(console, files));
        longest.press(console, "Okay");
        OA_CHECK(asked.logins == 2 && asked.name == "Sixteen--letters");
    }
    asked.logins = 1;
    OA_CHECK(logging_in(dialogue, files));
    // While the login is on its way Okay is greyed, and a press waits.
    OA_CHECK(dialogue.refresh(root, files) && panel::find(root, "Okay")->state == 0);
    OA_CHECK(help("Okay") == shell::kBusyHelp);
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
    // Register opens its console while a login is on its way, and the login goes on.
    dialogue.press(root, "Register");
    OA_CHECK(dialogue.screen() == shell::kRegisterDeckScreen);
    dialogue.dismiss();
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
                                                "Register button at the",
                                                "upper right corner to",
                                                "register."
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

/// The server list: the session's own servers, the selected one chosen when
/// the console opens and the first without one, and the login goes to the
/// row the player chose.
void check_servers(const oa::AssetStore& files) {
    asked = {};
    const Rows both{"CorePrime (Alpha)", "Spare Yard"};
    const auto log_in = [&](ShellDialogue& dialogue) {
        Widget root = login_panel();
        dialogue.opened(root, files);
        type_in(root, "Password", "secret");
        dialogue.press(root, "Okay");
        return asked.server;
    };
    Widget panel = login_panel();
    for (const char* selected : {"", "Spare Yard"}) {
        servers = {both, selected};
        ShellDialogue dialogue;
        reach_login(dialogue, "oa_check");
        OA_CHECK(texts(list_of(dialogue, "ServerList")) == both);
        const int32_t opened = *selected != '\0' ? 1 : 0;
        OA_CHECK(list_of(dialogue, "ServerList").selected == opened);
        OA_CHECK(log_in(dialogue) == both[static_cast<std::size_t>(opened)]);
        dialogue.login_ended();
        // The player chooses the other one.
        uint32_t revision = list_of(dialogue, "ServerList").revision;
        dialogue.choose(panel, "ServerList", 1 - opened);
        OA_CHECK(list_of(dialogue, "ServerList").selected == 1 - opened);
        OA_CHECK(list_of(dialogue, "ServerList").revision != revision);
        // Neither another list nor a row past the end changes the choice.
        dialogue.choose(panel, "Status", opened);
        dialogue.choose(panel, "ServerList", 2);
        dialogue.choose(panel, "ServerList", -1);
        OA_CHECK(list_of(dialogue, "ServerList").selected == 1 - opened);
        OA_CHECK(log_in(dialogue) == both[static_cast<std::size_t>(1 - opened)]);
        // A login on its way keeps its server, and the list is drawn so again.
        revision = list_of(dialogue, "ServerList").revision;
        dialogue.choose(panel, "ServerList", opened);
        OA_CHECK(list_of(dialogue, "ServerList").selected == 1 - opened);
        OA_CHECK(list_of(dialogue, "ServerList").revision != revision);
    }
    // The server that answers sends its own list, whose names the next login takes.
    servers = {both, "Spare Yard"};
    ShellDialogue renamed;
    reach_login(renamed, "oa_check");
    OA_CHECK(log_in(renamed) == "Spare Yard");
    servers = {{"Alpha", "Spare", "Third"}, "Spare"};
    renamed.login_report(kWrongPassword);
    renamed.login_ended();
    OA_CHECK((texts(list_of(renamed, "ServerList")) == Rows{"Alpha", "Spare", "Third"}));
    OA_CHECK(list_of(renamed, "ServerList").selected == 1 && log_in(renamed) == "Spare");
    // Without a server nothing is chosen.
    servers = {{}, ""};
    ShellDialogue none;
    reach_login(none, "oa_check");
    OA_CHECK(texts(list_of(none, "ServerList")).empty());
    OA_CHECK(list_of(none, "ServerList").selected == -1 && log_in(none).empty());
    servers = {};
}

// clang-format off
// Reference cases, generated: set gtpqzmxpwj, 1 case. Do not edit by hand.
enum OpenRegisterConsoleBuffer : int8_t { open_register_console_console, open_register_console_username, open_register_console_password, open_register_console_key, open_register_console_email, open_register_console_status, open_register_console_okay, open_register_console_cancel, open_register_console_shade, open_register_console_shade_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenRegisterConsoleRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OpenRegisterConsoleCase {
    const char* name{};
    OpenRegisterConsoleRef self{};
    OpenRegisterConsoleRef shade_table{};
    uint32_t shade_table_picture{};
    uint32_t current{};
    OpenRegisterConsoleRef result{};
    bool current_written{};
    uint32_t current_after{};
    /// Index into open_register_console_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_register_console_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OpenRegisterConsoleCase open_register_console_cases[] = {
    {"opened", {open_register_console_console, 0}, {open_register_console_shade_table, 0}, 15252240u, 0u, {open_register_console_console, 0}, true, 939528192u, 0, 23, 0, 26},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OpenRegisterConsoleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OpenRegisterConsoleChange open_register_console_changes[] = {
    {open_register_console_console, 0, 0x10},
    {open_register_console_console, 1, 0x8b},
    {open_register_console_console, 2, 0xb4},
    {open_register_console_console, 162, 0x1e},
    {open_register_console_console, 164, 0x38},
    {open_register_console_console, 166, 0x1c},
    {open_register_console_console, 168, 0x38},
    {open_register_console_console, 170, 0x12},
    {open_register_console_console, 172, 0x38},
    {open_register_console_console, 174, 0x18},
    {open_register_console_console, 176, 0x38},
    {open_register_console_console, 178, 0x14},
    {open_register_console_console, 180, 0x38},
    {open_register_console_console, 182, 0x16},
    {open_register_console_console, 184, 0x38},
    {open_register_console_console, 186, 0x1a},
    {open_register_console_console, 188, 0x38},
    {open_register_console_console, 190, 0x20},
    {open_register_console_console, 192, 0x38},
    {open_register_console_console, 193, 0x07},
    {open_register_console_password, 189, 0x01},
    {open_register_console_email, 189, 0x01},
    {open_register_console_status, 150, 0x01},
};
enum OpenRegisterConsoleCalled : uint8_t { open_register_console_calls_load_panel, open_register_console_calls_find_control, open_register_console_calls_set_text_limit, open_register_console_calls_set_face, open_register_console_calls_focus, open_register_console_calls_add_status_line, open_register_console_calls_allocate, open_register_console_calls_make_shade, open_register_console_calls_view_height, open_register_console_calls_view_width, open_register_console_calls_place_shade, open_register_console_calls_shade_picture, open_register_console_calls_make_brush };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenRegisterConsoleCall {
    OpenRegisterConsoleCalled called{};
    uint8_t argument_count{};
    OpenRegisterConsoleRef arguments[8]{};
    OpenRegisterConsoleRef result{};
};
inline constexpr OpenRegisterConsoleCall open_register_console_calls[] = {
    {open_register_console_calls_load_panel, 5, {{open_register_console_console, 0}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {open_register_console_calls_find_control, 3, {{open_register_console_console, 0}, {-3, 0}, {-1, 0}}, {open_register_console_username, 0}},
    {open_register_console_calls_set_text_limit, 2, {{open_register_console_username, 0}, {-1, 14}}, {-1, 0}},
    {open_register_console_calls_find_control, 3, {{open_register_console_console, 0}, {-3, 0}, {-1, 0}}, {open_register_console_password, 0}},
    {open_register_console_calls_set_text_limit, 2, {{open_register_console_password, 0}, {-1, 15}}, {-1, 0}},
    {open_register_console_calls_find_control, 3, {{open_register_console_console, 0}, {-3, 0}, {-1, 0}}, {open_register_console_key, 0}},
    {open_register_console_calls_set_text_limit, 2, {{open_register_console_key, 0}, {-1, 32}}, {-1, 0}},
    {open_register_console_calls_find_control, 3, {{open_register_console_console, 0}, {-3, 0}, {-1, 0}}, {open_register_console_email, 0}},
    {open_register_console_calls_set_text_limit, 2, {{open_register_console_email, 0}, {-1, 63}}, {-1, 0}},
    {open_register_console_calls_find_control, 3, {{open_register_console_console, 0}, {-3, 0}, {-1, 0}}, {open_register_console_status, 0}},
    {open_register_console_calls_find_control, 3, {{open_register_console_console, 0}, {-3, 0}, {-1, 0}}, {open_register_console_okay, 0}},
    {open_register_console_calls_set_face, 2, {{open_register_console_okay, 0}, {-1, 0}}, {-1, 0}},
    {open_register_console_calls_find_control, 3, {{open_register_console_console, 0}, {-3, 0}, {-1, 0}}, {open_register_console_cancel, 0}},
    {open_register_console_calls_focus, 2, {{open_register_console_username, 0}, {open_register_console_username, 0}}, {-1, 0}},
    {open_register_console_calls_add_status_line, 1, {{-3, 0}}, {-1, 0}},
    {open_register_console_calls_add_status_line, 1, {{-3, 0}}, {-1, 0}},
    {open_register_console_calls_add_status_line, 1, {{-3, 0}}, {-1, 0}},
    {open_register_console_calls_add_status_line, 1, {{-3, 0}}, {-1, 0}},
    {open_register_console_calls_add_status_line, 1, {{-3, 0}}, {-1, 0}},
    {open_register_console_calls_allocate, 1, {{-1, 121}}, {open_register_console_shade, 0}},
    {open_register_console_calls_make_shade, 1, {{open_register_console_shade, 0}}, {open_register_console_shade, 0}},
    {open_register_console_calls_view_height, 1, {{open_register_console_shade, 0}}, {-1, 480}},
    {open_register_console_calls_view_width, 1, {{open_register_console_shade, 0}}, {-1, 640}},
    {open_register_console_calls_place_shade, 8, {{open_register_console_shade, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 640}, {-1, 480}, {open_register_console_console, 0}, {-1, 0}}, {-1, 0}},
    {open_register_console_calls_shade_picture, 5, {{open_register_console_shade, 0}, {-3, 0}, {-3, 0}, {-1, 0}, {-1, 18}}, {-1, 0}},
    {open_register_console_calls_make_brush, 4, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 128}}, {-1, 7}},
};
// End of reference cases gtpqzmxpwj.
// Reference cases, generated: set xgqmvyrrmw, 10 cases. Do not edit by hand.
enum GateRegisterOkayBuffer : int8_t { gate_register_okay_console, gate_register_okay_username, gate_register_okay_password, gate_register_okay_key, gate_register_okay_email, gate_register_okay_username_letters, gate_register_okay_password_letters, gate_register_okay_key_letters, gate_register_okay_email_letters, gate_register_okay_okay };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GateRegisterOkayRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GateRegisterOkayCase {
    const char* name{};
    GateRegisterOkayRef self{};
    uint8_t console_shown{};
    GateRegisterOkayRef console_okay{};
    GateRegisterOkayRef console_username{};
    GateRegisterOkayRef console_email{};
    GateRegisterOkayRef console_password{};
    GateRegisterOkayRef console_key{};
    uint8_t console_sending{};
    GateRegisterOkayRef username_username_text{};
    uint32_t username_username_length{};
    uint32_t username_username_room{};
    GateRegisterOkayRef password_password_text{};
    uint32_t password_password_length{};
    uint32_t password_password_room{};
    GateRegisterOkayRef key_key_text{};
    uint32_t key_key_length{};
    uint32_t key_key_room{};
    GateRegisterOkayRef email_email_text{};
    uint32_t email_email_length{};
    uint32_t email_email_room{};
    int32_t okay_face{};
    int32_t okay_face_count{};
    /// Index into gate_register_okay_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr GateRegisterOkayCase gate_register_okay_cases[] = {
    {"case 0", {gate_register_okay_console, 0}, 1u, {gate_register_okay_okay, 0}, {gate_register_okay_username, 0}, {gate_register_okay_email, 0}, {gate_register_okay_password, 0}, {gate_register_okay_key, 0}, 0u, {gate_register_okay_username_letters, 1}, 1u, 31u, {gate_register_okay_password_letters, 1}, 1u, 31u, {gate_register_okay_key_letters, 1}, 1u, 31u, {gate_register_okay_email_letters, 1}, 1u, 31u, 0, 3, 0, 1},
    {"case 1", {gate_register_okay_console, 0}, 1u, {gate_register_okay_okay, 0}, {gate_register_okay_username, 0}, {gate_register_okay_email, 0}, {gate_register_okay_password, 0}, {gate_register_okay_key, 0}, 0u, {gate_register_okay_username_letters, 1}, 1u, 31u, {gate_register_okay_password_letters, 1}, 1u, 31u, {gate_register_okay_key_letters, 1}, 1u, 31u, {gate_register_okay_email_letters, 1}, 1u, 31u, 2, 3, 1, 0},
    {"case 2", {gate_register_okay_console, 0}, 1u, {gate_register_okay_okay, 0}, {gate_register_okay_username, 0}, {gate_register_okay_email, 0}, {gate_register_okay_password, 0}, {gate_register_okay_key, 0}, 1u, {gate_register_okay_username_letters, 1}, 1u, 31u, {gate_register_okay_password_letters, 1}, 1u, 31u, {gate_register_okay_key_letters, 1}, 1u, 31u, {gate_register_okay_email_letters, 1}, 1u, 31u, 0, 3, 1, 0},
    {"nothing", {gate_register_okay_console, 0}, 1u, {gate_register_okay_okay, 0}, {gate_register_okay_username, 0}, {gate_register_okay_email, 0}, {gate_register_okay_password, 0}, {gate_register_okay_key, 0}, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, 0, 3, 1, 0},
    {"no name", {gate_register_okay_console, 0}, 1u, {gate_register_okay_okay, 0}, {gate_register_okay_username, 0}, {gate_register_okay_email, 0}, {gate_register_okay_password, 0}, {gate_register_okay_key, 0}, 0u, {-1, 0}, 0u, 0u, {gate_register_okay_password_letters, 1}, 1u, 31u, {gate_register_okay_key_letters, 1}, 1u, 31u, {gate_register_okay_email_letters, 1}, 1u, 31u, 0, 3, 1, 0},
    {"no name, okay raised", {gate_register_okay_console, 0}, 1u, {gate_register_okay_okay, 0}, {gate_register_okay_username, 0}, {gate_register_okay_email, 0}, {gate_register_okay_password, 0}, {gate_register_okay_key, 0}, 0u, {-1, 0}, 0u, 0u, {gate_register_okay_password_letters, 1}, 1u, 31u, {gate_register_okay_key_letters, 1}, 1u, 31u, {gate_register_okay_email_letters, 1}, 1u, 31u, 2, 3, 1, 1},
    {"case 6", {gate_register_okay_console, 0}, 1u, {gate_register_okay_okay, 0}, {gate_register_okay_username, 0}, {gate_register_okay_email, 0}, {gate_register_okay_password, 0}, {gate_register_okay_key, 0}, 0u, {gate_register_okay_username_letters, 1}, 1u, 31u, {-1, 0}, 0u, 0u, {gate_register_okay_key_letters, 1}, 1u, 31u, {gate_register_okay_email_letters, 1}, 1u, 31u, 0, 3, 2, 0},
    {"case 7", {gate_register_okay_console, 0}, 1u, {gate_register_okay_okay, 0}, {gate_register_okay_username, 0}, {gate_register_okay_email, 0}, {gate_register_okay_password, 0}, {gate_register_okay_key, 0}, 0u, {gate_register_okay_username_letters, 1}, 1u, 31u, {-1, 0}, 0u, 0u, {gate_register_okay_key_letters, 1}, 1u, 31u, {gate_register_okay_email_letters, 1}, 1u, 31u, 2, 3, 2, 1},
    {"case 8", {gate_register_okay_console, 0}, 1u, {gate_register_okay_okay, 0}, {gate_register_okay_username, 0}, {gate_register_okay_email, 0}, {gate_register_okay_password, 0}, {gate_register_okay_key, 0}, 0u, {gate_register_okay_username_letters, 1}, 1u, 31u, {gate_register_okay_password_letters, 1}, 1u, 31u, {gate_register_okay_key_letters, 1}, 1u, 31u, {-1, 0}, 0u, 0u, 0, 3, 3, 0},
    {"case 9", {gate_register_okay_console, 0}, 1u, {gate_register_okay_okay, 0}, {gate_register_okay_username, 0}, {gate_register_okay_email, 0}, {gate_register_okay_password, 0}, {gate_register_okay_key, 0}, 0u, {gate_register_okay_username_letters, 1}, 1u, 31u, {gate_register_okay_password_letters, 1}, 1u, 31u, {gate_register_okay_key_letters, 1}, 1u, 31u, {-1, 0}, 0u, 0u, 2, 3, 3, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GateRegisterOkayChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr GateRegisterOkayChange gate_register_okay_changes[] = {
    {gate_register_okay_okay, 60, 0x02},
    {gate_register_okay_okay, 60, 0x00},
    {gate_register_okay_okay, 60, 0x00},
    {gate_register_okay_okay, 60, 0x00},
};
// End of reference cases xgqmvyrrmw.
// Reference cases, generated: set zrsxmkznmn, 3 cases. Do not edit by hand.
enum PressRegisterButtonBuffer : int8_t { press_register_button_console, press_register_button_username, press_register_button_password, press_register_button_key, press_register_button_email, press_register_button_username_letters, press_register_button_password_letters, press_register_button_key_letters, press_register_button_email_letters, press_register_button_okay, press_register_button_cancel, press_register_button_press, press_register_button_session };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PressRegisterButtonRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PressRegisterButtonCase {
    PressRegisterButtonRef self{};
    PressRegisterButtonRef message{};
    uint8_t console_shown{};
    PressRegisterButtonRef console_cancel{};
    PressRegisterButtonRef console_okay{};
    PressRegisterButtonRef console_username{};
    PressRegisterButtonRef console_email{};
    PressRegisterButtonRef console_password{};
    PressRegisterButtonRef console_key{};
    uint8_t console_sending{};
    PressRegisterButtonRef username_username_text{};
    uint32_t username_username_length{};
    uint32_t username_username_room{};
    PressRegisterButtonRef password_password_text{};
    uint32_t password_password_length{};
    uint32_t password_password_room{};
    PressRegisterButtonRef key_key_text{};
    uint32_t key_key_length{};
    uint32_t key_key_room{};
    PressRegisterButtonRef email_email_text{};
    uint32_t email_email_length{};
    uint32_t email_email_room{};
    int32_t okay_face{};
    int32_t okay_face_count{};
    PressRegisterButtonRef press_control{};
    PressRegisterButtonRef session_at{};
    uint32_t copy_text_at{};
    bool copy_text_at_written{};
    uint32_t copy_text_at_after{};
    /// Index into press_register_button_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into press_register_button_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PressRegisterButtonCase press_register_button_cases[] = {
    {{press_register_button_console, 0}, {press_register_button_press, 0}, 1u, {press_register_button_cancel, 0}, {press_register_button_okay, 0}, {press_register_button_username, 0}, {press_register_button_email, 0}, {press_register_button_password, 0}, {press_register_button_key, 0}, 0u, {press_register_button_username_letters, 1}, 1u, 31u, {press_register_button_password_letters, 1}, 1u, 31u, {press_register_button_key_letters, 1}, 1u, 31u, {press_register_button_email_letters, 1}, 1u, 31u, 2, 3, {press_register_button_okay, 0}, {press_register_button_session, 0}, 15252240u, false, 0, 0, 2, 0, 5},
    {{press_register_button_console, 0}, {press_register_button_press, 0}, 1u, {press_register_button_cancel, 0}, {press_register_button_okay, 0}, {press_register_button_username, 0}, {press_register_button_email, 0}, {press_register_button_password, 0}, {press_register_button_key, 0}, 0u, {press_register_button_username_letters, 1}, 1u, 31u, {press_register_button_password_letters, 1}, 1u, 31u, {press_register_button_key_letters, 1}, 1u, 31u, {press_register_button_email_letters, 1}, 1u, 31u, 0, 3, {press_register_button_okay, 0}, {press_register_button_session, 0}, 15252240u, false, 0, 2, 0, 5, 0},
    {{press_register_button_console, 0}, {press_register_button_press, 0}, 1u, {press_register_button_cancel, 0}, {press_register_button_okay, 0}, {press_register_button_username, 0}, {press_register_button_email, 0}, {press_register_button_password, 0}, {press_register_button_key, 0}, 0u, {press_register_button_username_letters, 1}, 1u, 31u, {press_register_button_password_letters, 1}, 1u, 31u, {press_register_button_key_letters, 1}, 1u, 31u, {press_register_button_email_letters, 1}, 1u, 31u, 2, 3, {press_register_button_cancel, 0}, {press_register_button_session, 0}, 15252240u, false, 0, 2, 1, 5, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PressRegisterButtonChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PressRegisterButtonChange press_register_button_changes[] = {
    {press_register_button_console, 199, 0x01},
    {press_register_button_okay, 60, 0x00},
    {press_register_button_console, 23, 0x01},
};
enum PressRegisterButtonCalled : uint8_t { press_register_button_calls_add_status_line, press_register_button_calls_copy_text, press_register_button_calls_assign_text, press_register_button_calls_send_request, press_register_button_calls_allocate };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PressRegisterButtonCall {
    PressRegisterButtonCalled called{};
    uint8_t argument_count{};
    PressRegisterButtonRef arguments[6]{};
    PressRegisterButtonRef result{};
};
inline constexpr PressRegisterButtonCall press_register_button_calls[] = {
    {press_register_button_calls_add_status_line, 1, {{-3, 0}}, {-1, 0}},
    {press_register_button_calls_copy_text, 3, {{press_register_button_session, 117}, {press_register_button_username_letters, 1}, {-1, 16}}, {-1, 0}},
    {press_register_button_calls_copy_text, 3, {{press_register_button_session, 133}, {press_register_button_password_letters, 1}, {-1, 16}}, {-1, 0}},
    {press_register_button_calls_assign_text, 3, {{-2, 0}, {press_register_button_key_letters, 1}, {-1, 1}}, {-1, 0}},
    {press_register_button_calls_send_request, 6, {{-3, 0}, {press_register_button_session, 117}, {press_register_button_email_letters, 1}, {press_register_button_session, 133}, {press_register_button_key_letters, 1}, {-3, 0}}, {-1, 0}},
    {press_register_button_calls_add_status_line, 1, {{-3, 0}}, {-1, 0}},
    {press_register_button_calls_allocate, 1, {{-1, 351}}, {-1, 0}},
};
// End of reference cases zrsxmkznmn.
// clang-format on

constexpr std::string_view kPage = "https://register.coreprime.net";
constexpr std::string_view kPageHost = "register.coreprime.net";

/// The browser the test plays: whether there is one, and what it was asked to open.
struct Browser {
    static inline bool there{};
    static inline Rows opened{};

    explicit Browser(bool available) {
        there = available;
        opened.clear();
        screens::registration_set_web_entry(
            {[] { return there; },
             [](const char* address) {
                 opened.emplace_back(address);
                 return true;
             }}
        );
    }

    Browser(const Browser&) = delete;
    Browser& operator=(const Browser&) = delete;

    ~Browser() { screens::registration_set_web_entry({}); }
};

/// The panel a dialogue gives for its registration console.
Widget given_panel(const ShellDialogue& dialogue) {
    const auto read = oa::formats::gui::parse(dialogue.layout());
    OA_CHECK(read.ok() && read.value->roots.size() == 1);
    if (!read.ok() || read.value->roots.empty())
        return Widget{};
    Widget root = read.value->roots.front();
    panel::flatten(root);
    return root;
}

/// The words of a control.
std::string words(Widget& root, std::string_view name) {
    const Widget* w = panel::find(root, name);
    OA_CHECK(w != nullptr);
    const auto state = w != nullptr ? static_cast<std::size_t>(w->state) : 0;
    return w != nullptr && state < w->texts.size() ? w->texts[state].text.text : std::string{};
}

/// Opens a dialogue on its registration form, filled when `fill` says so.
Widget reach_form(ShellDialogue& dialogue, const oa::AssetStore& files, bool fill) {
    dialogue.open(&fake_service, 1, "");
    for (int32_t frame = 0; frame < screens::kUpdatePassFrames; ++frame)
        dialogue.step();
    Widget login = login_panel();
    dialogue.press(login, "Register");
    dialogue.press(login, "InGame");
    OA_CHECK(dialogue.screen() == shell::kRegisterFormScreen);
    Widget form = given_panel(dialogue);
    dialogue.opened(form, files);
    if (fill) {
        type_in(form, "Username", "oa_check");
        type_in(form, "Password", "secret");
        type_in(form, "Email", "check@example.org");
        OA_CHECK(dialogue.refresh(form, files));
    }
    return form;
}

/// The web console: the page's address and code, Okay opens the page, and
/// Cancel and Escape go back. BetaLoginUX alone offers the form.
void check_web_console(const oa::AssetStore& files) {
    const Browser browser(true);
    for (const int32_t beta : {0, 1}) {
        ShellDialogue dialogue;
        dialogue.open(&fake_service, beta, "oa_check");
        for (int32_t frame = 0; frame < screens::kUpdatePassFrames; ++frame)
            dialogue.step();
        OA_CHECK(dialogue.layout().empty());
        const Rows login_rows = texts(list_of(dialogue, "Status"));
        Widget login = login_panel();
        dialogue.press(login, "Register");
        OA_CHECK(dialogue.screen() == shell::kRegisterScreen);
        // The login console waits under it; the others are gone.
        OA_CHECK(dialogue.holds(shell::kLoginScreen) && dialogue.holds(shell::kRegisterScreen));
        OA_CHECK(!dialogue.holds(shell::kRegisterFormScreen));
        OA_CHECK(!dialogue.holds(shell::kRegisterDeckScreen) && dialogue.holds("bywarconsole"));
        OA_CHECK(dialogue.lists().empty());
        Widget web = given_panel(dialogue);
        OA_CHECK(words(web, "Address").empty());
        dialogue.opened(web, files);
        OA_CHECK(words(web, "Address") == kPageHost);
        OA_CHECK(panel::find(web, "Okay")->help.text.text == "Open this page in your browser");
        OA_CHECK(!dialogue.refresh(web, files) && panel::find(web, "Okay")->state == 2);
        for (const char* part : {"InGame", "InGameEdge", "InGameFace", "InGameLabel"})
            OA_CHECK((panel::find(web, part)->width > 0) == (beta != 0));
        // The code covers its control in the console's two colours.
        const auto pictures = dialogue.pictures();
        OA_CHECK(pictures.size() == 1 && pictures[0].control == "QR");
        OA_CHECK(pictures[0].width == 99 && pictures[0].height == 99);
        OA_CHECK(pictures[0].samples.size() == 99 * 99);
        const uint16_t light = oa::kingdoms::present::palette::pack_sample(236, 222, 190);
        const uint16_t dark = oa::kingdoms::present::palette::pack_sample(36, 28, 16);
        const auto lights = std::ranges::count(pictures[0].samples, light);
        const auto darks = std::ranges::count(pictures[0].samples, dark);
        OA_CHECK(lights + darks == 99 * 99 && darks > 99 * 99 / 5 && light != dark);
        dialogue.press(web, "Okay");
        OA_CHECK(Browser::opened == Rows{std::string(kPage)});
        OA_CHECK(dialogue.screen() == shell::kRegisterScreen);
        Browser::opened.clear();
        dialogue.press(web, "InGame");
        OA_CHECK(
            dialogue.screen() == (beta != 0 ? shell::kRegisterFormScreen : shell::kRegisterScreen)
        );
        OA_CHECK(dialogue.pictures().empty() == (beta != 0));
        dialogue.press(web, "Cancel");
        OA_CHECK(dialogue.screen() == shell::kLoginScreen && !dialogue.leaves());
        OA_CHECK(texts(list_of(dialogue, "Status")) == login_rows);
        OA_CHECK(dialogue.pictures().empty() && !dialogue.holds(shell::kRegisterScreen));
        // Escape does the same, and from the login console it leaves.
        dialogue.press(login, "Register");
        dialogue.dismiss();
        OA_CHECK(dialogue.screen() == shell::kLoginScreen && !dialogue.leaves());
        dialogue.press(login, "Register");
        dialogue.close();
        OA_CHECK(dialogue.screen().empty() && !dialogue.holds(shell::kLoginScreen));
        OA_CHECK(dialogue.layout().empty());
        OA_CHECK(Browser::opened.empty());
    }
}

/// A machine without a browser gets the console without the button for one.
void check_deck_console(const oa::AssetStore& files) {
    const Browser browser(false);
    ShellDialogue dialogue;
    dialogue.open(&fake_service, 1, "");
    for (int32_t frame = 0; frame < screens::kUpdatePassFrames; ++frame)
        dialogue.step();
    Widget login = login_panel();
    dialogue.press(login, "Register");
    OA_CHECK(dialogue.screen() == shell::kRegisterDeckScreen);
    Widget deck = given_panel(dialogue);
    dialogue.opened(deck, files);
    OA_CHECK(words(deck, "Address") == kPageHost);
    OA_CHECK(panel::find(deck, "Okay") == nullptr && panel::find(deck, "InGame") == nullptr);
    OA_CHECK(dialogue.pictures().size() == 1);
    dialogue.press(deck, "Okay");
    OA_CHECK(Browser::opened.empty() && dialogue.screen() == shell::kRegisterDeckScreen);
    dialogue.press(deck, "Cancel");
    OA_CHECK(dialogue.screen() == shell::kLoginScreen);
}

/// The form opens as the recorded console does: the entries' limits, Okay
/// greyed and its first lines. The key of the disc is the one entry left out.
void check_recorded_form_start(const oa::AssetStore& files) {
    const Browser browser(true);
    for (const OpenRegisterConsoleCase& c : open_register_console_cases) {
        ShellDialogue dialogue;
        Widget form = reach_form(dialogue, files, false);
        std::size_t lines = 0;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = open_register_console_calls[c.first_call + i];
            lines += call.called == open_register_console_calls_add_status_line;
            if (call.called == open_register_console_calls_set_face)
                OA_CHECK(call.arguments[1].offset == panel::find(form, "Okay")->state);
            if (call.called != open_register_console_calls_set_text_limit)
                continue;
            const auto limit = static_cast<std::size_t>(call.arguments[1].offset);
            switch (call.arguments[0].buffer) {
            case open_register_console_username:
                OA_CHECK(dialogue.text_limit("Username") == limit);
                break;
            case open_register_console_password:
                OA_CHECK(dialogue.text_limit("Password") == limit);
                break;
            case open_register_console_email:
                OA_CHECK(dialogue.text_limit("Email") == limit);
                break;
            default:
                OA_CHECK(call.arguments[0].buffer == open_register_console_key);
            }
        }
        OA_CHECK(lines == texts(list_of(dialogue, "Status")).size());
    }
}

/// Okay is raised and greyed as the recorded console's is, from what the
/// entries hold. The recorded console waits for the key of the disc too, which
/// no case leaves out alone.
void check_recorded_form_okay(const oa::AssetStore& files) {
    const Browser browser(true);
    int checked = 0;
    for (const GateRegisterOkayCase& c : gate_register_okay_cases) {
        // A form is answered at once here, so none is ever on its way.
        if (c.console_sending != 0)
            continue;
        ShellDialogue dialogue;
        Widget form = reach_form(dialogue, files, false);
        type_in(form, "Username", c.username_username_length != 0 ? "a" : "");
        type_in(form, "Password", c.password_password_length != 0 ? "a" : "");
        type_in(form, "Email", c.email_email_length != 0 ? "a" : "");
        panel::find(form, "Okay")->state = c.okay_face;
        int32_t face = c.okay_face;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = gate_register_okay_changes[c.first_change + i];
            if (change.buffer == gate_register_okay_okay)
                face = change.value;
        }
        OA_CHECK(dialogue.refresh(form, files) == (c.change_count != 0));
        OA_CHECK(panel::find(form, "Okay")->state == face);
        ++checked;
    }
    OA_CHECK(checked == 9);
}

/// Okay sends as the recorded console does: its line comes first, a greyed
/// Okay sends nothing, and Cancel closes the console.
void check_recorded_form_presses(const oa::AssetStore& files) {
    const Browser browser(true);
    int sent = 0, waited = 0, cancelled = 0;
    for (const PressRegisterButtonCase& c : press_register_button_cases) {
        ShellDialogue dialogue;
        Widget form = reach_form(dialogue, files, c.okay_face != 0);
        const std::size_t seen = texts(list_of(dialogue, "Status")).size();
        const bool okay = c.press_control.buffer == press_register_button_okay;
        dialogue.press(form, okay ? "Okay" : "Cancel");
        const Rows added = since(dialogue, seen);
        // The console's mark that it closes.
        constexpr uint32_t closed_mark = 23;
        bool closes = false;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = press_register_button_changes[c.first_change + i];
            closes = closes || (change.buffer == press_register_button_console &&
                                change.offset == closed_mark && change.value != 0);
        }
        OA_CHECK((dialogue.screen() == shell::kLoginScreen) == closes);
        bool sends = false;
        for (uint32_t i = 0; i < c.call_count; ++i)
            sends = sends || press_register_button_calls[c.first_call + i].called ==
                                 press_register_button_calls_send_request;
        if (!okay) {
            ++cancelled;
        } else if (sends) {
            OA_CHECK(!added.empty() && added.front() == "Submitting Registration");
            ++sent;
        } else {
            OA_CHECK(added.empty());
            ++waited;
        }
    }
    OA_CHECK(sent == 1 && waited == 1 && cancelled == 1);
}

/// The form: what is wrong with it is said, a good one gets the answer that
/// the server takes no registrations from the game, and it can be sent again.
void check_form(const oa::AssetStore& files) {
    const Browser browser(true);
    ShellDialogue dialogue;
    Widget form = reach_form(dialogue, files, false);
    OA_CHECK(
        (texts(list_of(dialogue, "Status")) == Rows{
                                                   "Register here for the",
                                                   "Boneyards. If you've already",
                                                   "registered for TA97 you",
                                                   "may register with the same",
                                                   "username and password."
                                               })
    );
    OA_CHECK(list_of(dialogue, "Status").follows && dialogue.lists().size() == 1);
    OA_CHECK(dialogue.masked("Password") && !dialogue.masked("Email"));
    OA_CHECK(dialogue.text_limit("Okay") == 0);
    // Without the installed form there is no note to show.
    OA_CHECK(words(form, "Privacy").empty());
    // The web console is gone and the login console waits.
    OA_CHECK(!dialogue.holds(shell::kRegisterScreen) && dialogue.holds(shell::kLoginScreen));

    struct Case {
        const char *name, *password, *email;
        Rows rows;
    };

    const Rows answer = {
        "Submitting Registration",
        "  Request",
        "This server does not take",
        "registrations from the game",
        "  yet.",
        "Please use the web page.",
        "register.coreprime.net"
    };
    const Rows short_name = {"Choose a name of 3 to 14", "  characters."};
    const Case cases[] = {
        {"ab", "secret", "check@example.org", short_name},
        {"abcdefghijklmno", "secret", "check@example.org", short_name},
        {"   ", "secret", "check@example.org", {"Enter a name."}},
        {"oa_check",
         "it's",
         "check@example.org",
         {"A password cannot contain an", "  apostrophe."}},
        {"oa_check", "secret", "check.example.org", {"Enter an e-mail address."}},
        {"oa_check", "secret", "check@example.org", answer},
        {"abcdefghijklmn", "secret", "check@example.org", answer},
    };
    for (const Case& c : cases) {
        type_in(form, "Username", c.name);
        type_in(form, "Password", c.password);
        type_in(form, "Email", c.email);
        (void)dialogue.refresh(form, files);
        OA_CHECK(panel::find(form, "Okay")->state == 2);
        const std::size_t seen = texts(list_of(dialogue, "Status")).size();
        const uint32_t revision = list_of(dialogue, "Status").revision;
        dialogue.press(form, "Okay");
        const Rows added = since(dialogue, seen);
        if (added != c.rows)
            for (const auto& row : added)
                std::fprintf(stderr, "%s: %s\n", c.name, row.c_str());
        OA_CHECK(added == c.rows);
        OA_CHECK(list_of(dialogue, "Status").revision != revision);
        // Okay can be pressed again.
        (void)dialogue.refresh(form, files);
        OA_CHECK(panel::find(form, "Okay")->state == 2);
        OA_CHECK(dialogue.screen() == shell::kRegisterFormScreen);
    }
    OA_CHECK(Browser::opened.empty());
    dialogue.dismiss();
    OA_CHECK(dialogue.screen() == shell::kLoginScreen && !dialogue.leaves());
    // The form opens anew.
    Widget again = reach_form(dialogue, files, false);
    OA_CHECK(texts(list_of(dialogue, "Status")).size() == std::size(shell::kRegisterPrompt));
    // Without BetaLoginUX no press opens it.
    ShellDialogue plain;
    reach_login(plain, "");
    plain.press(again, "Register");
    plain.press(again, "InGame");
    OA_CHECK(plain.screen() == shell::kRegisterScreen);
}

/// The registration panels name what the installed game has, ask for no key of
/// the disc, and place no two texts at one spot.
void check_registration_panels(const oa::AssetStore* installed) {
    const oa::boneyards::BoneyardsService* service = &fake_service;
    for (const std::string_view screen :
         {shell::kRegisterScreen, shell::kRegisterDeckScreen, shell::kRegisterFormScreen}) {
        const Browser browser(screen != shell::kRegisterDeckScreen);
        ShellDialogue dialogue;
        dialogue.open(service, 1, "");
        for (int32_t frame = 0; frame < screens::kUpdatePassFrames; ++frame)
            dialogue.step();
        Widget login = login_panel();
        dialogue.press(login, "Register");
        if (screen == shell::kRegisterFormScreen)
            dialogue.press(login, "InGame");
        OA_CHECK(dialogue.screen() == screen);
        const Widget root = given_panel(dialogue);
        OA_CHECK(root.x == 79 && root.y == 70 && root.width == 486 && root.height == 344);
        OA_CHECK(dialogue.layout().find("CD Key") == std::string_view::npos);
        std::vector<std::pair<int32_t, int32_t>> places;
        std::vector<Widget> all = root.children;
        all.push_back(root);
        for (const Widget& w : all) {
            OA_CHECK(w.name.text != "CDKey");
            if (w.kind == Kind::static_widget && !w.texts.empty() &&
                !w.texts[static_cast<std::size_t>(w.state)].text.text.empty()) {
                OA_CHECK(!w.font.name.text.empty());
                OA_CHECK(std::ranges::find(places, std::pair{w.x, w.y}) == places.end());
                places.emplace_back(w.x, w.y);
            }
            if (installed == nullptr)
                continue;
            const auto there = [&](const char* folder, const std::string& file) {
                const bool found = file.empty() || file == "Default" ||
                                   installed->read_if_present(folder + file).has_value();
                if (!found)
                    std::fprintf(stderr, "not installed: %s%s\n", folder, file.c_str());
                OA_CHECK(found);
            };
            there("fonts/", w.font.name.text);
            for (const auto& frame : w.frames)
                there("anims/", frame.gaf.text);
            for (const auto& sound : w.sounds)
                there("sounds/", sound.name.text);
        }
        OA_CHECK(places.size() >= 4);
    }
}

/// What the consoles tell the screens about their entries and pages.
void check_edges(const oa::AssetStore& files) {
    ShellDialogue dialogue;
    OA_CHECK(dialogue.masked("Password") && !dialogue.masked("Username"));
    OA_CHECK(dialogue.text_limit("Username") == 16 && dialogue.text_limit("Password") == 15);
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
    OA_CHECK(stage.rows("ServerList") == Rows{"CorePrime (Alpha)"});
    OA_CHECK(
        (stage.rows("Status") == Rows{
                                     "Welcome to the Boneyards.",
                                     "Enter your username and",
                                     "password, or press the",
                                     "Register button at the",
                                     "upper right corner to",
                                     "register."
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
    // Register opens its console, which goes back to what was typed.
    stage.click("Register");
    OA_CHECK(stage.on(shell::kRegisterDeckScreen) && asked.logins == 0);
    stage.click("Cancel");
    OA_CHECK(stage.on(shell::kLoginScreen) && stage.typed("Password") == "zebras");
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
    done.screens.type("abcdefghijklmnopq");
    (void)done.screens.update();
    OA_CHECK(done.typed("Username").size() == 16);
    done.click("Password");
    done.screens.type("secret");
    (void)done.screens.update();
    done.click("Okay");
    OA_CHECK(asked.logins == 3 && asked.name.size() == 16);
    last.login_granted();
    last.close();
    done.step(1);
    // With nothing under the consoles, the screens go back to the update console.
    OA_CHECK(done.on(shell::kUpdateScreen));

    // A click on a row of the server list chooses the server Okay logs in to.
    servers.listed = {"CorePrime (Alpha)", "Spare Yard"};
    ShellDialogue spare;
    spare.open(&fake_service, 0, "oa_check");
    Stage picked(files, spare);
    picked.step(screens::kUpdatePassFrames);
    OA_CHECK(picked.rows("ServerList") == servers.listed);
    OA_CHECK(list_of(spare, "ServerList").selected == 0);
    picked.click(picked.row("ServerList", 1));
    OA_CHECK(list_of(spare, "ServerList").selected == 1);
    picked.click("Password");
    picked.screens.type("secret");
    (void)picked.screens.update();
    picked.click("Okay");
    OA_CHECK(asked.logins == 4 && asked.server == "Spare Yard");
    servers = {};
}

/// Checks that the help line of the console in front shows its words whole.
void check_help_fits(Stage& stage, oa::AssetStore& files) {
    const Widget& line = stage.at("HelpText");
    const auto measure = stage.settings(files).text_width;
    const std::string words = stage.text("HelpText");
    const int32_t width = measure(line.font.name.text.c_str(), words);
    if (width <= 0 || width > line.width)
        std::fprintf(stderr, "\"%s\" is %d wide in %d\n", words.c_str(), width, line.width);
    OA_CHECK(width > 0 && width <= line.width);
}

/// The help line of the login console's grey controls: Guest Login, its words
/// and its press say that there are no guests, and Okay says what it waits
/// for, also when that changes under a resting pointer.
void check_login_help(oa::AssetStore& files) {
    asked = {};
    ShellDialogue dialogue;
    dialogue.open(&fake_service, 0, "oa_check");
    Stage stage(files, dialogue);
    stage.step(screens::kUpdatePassFrames);
    const auto point_at = [&](std::string_view name) {
        const room::Point place = stage.centre(name);
        stage.screens.hover(place.x, place.y);
        return stage.text("HelpText");
    };
    OA_CHECK(stage.text("Static0") == "Guest Login");
    OA_CHECK(point_at("GuestLogin") == shell::kNoGuestsHelp);
    check_help_fits(stage, files);
    OA_CHECK(point_at("Username").empty());
    OA_CHECK(point_at("Static0") == shell::kNoGuestsHelp);
    OA_CHECK(point_at("Username").empty());
    stage.click("GuestLogin");
    OA_CHECK(stage.text("HelpText") == shell::kNoGuestsHelp);
    OA_CHECK(stage.at("GuestLogin").state == 0);

    OA_CHECK(point_at("Okay") == shell::kMissingHelp);
    check_help_fits(stage, files);
    stage.click("Password");
    stage.screens.type("secret");
    (void)point_at("Okay");
    (void)stage.screens.update();
    OA_CHECK(stage.text("HelpText") == "OK");
    stage.click("Okay");
    OA_CHECK(asked.logins == 1);
    (void)stage.screens.update();
    OA_CHECK(stage.text("HelpText") == shell::kBusyHelp);
    check_help_fits(stage, files);
    dialogue.login_ended();
    (void)stage.screens.update();
    OA_CHECK(stage.text("HelpText") == "OK");
    // The way back from the registration console keeps the lines.
    stage.click("Register");
    stage.click("Cancel");
    OA_CHECK(stage.on(shell::kLoginScreen) && point_at("Okay") == "OK");
}

/// Checks that a list of the console in front shows its words whole: every row
/// is there and ends before the list's scroll bar begins.
void check_rows_beside_bar(
    Stage& stage, oa::AssetStore& files, std::string_view list, std::size_t rows = 0
) {
    const Widget& box = stage.at(list);
    // The control that follows a list is its scroll bar.
    const auto controls = stage.screens.controls();
    const std::size_t next = stage.place(list) + 1;
    const int32_t bar = next < controls.size() ? controls[next].x : 0;
    OA_CHECK(bar > box.x && controls[next].name.text == "slider");
    if (rows)
        OA_CHECK(stage.rows(list).size() == rows);
    const auto measure = stage.settings(files).text_width;
    for (const Widget& cell : box.children) {
        if (cell.enabled == 0 || cell.texts.empty() || cell.texts.front().text.text.empty())
            continue;
        const std::string& text = cell.texts.front().text.text;
        const int32_t width = measure(cell.font.name.text.c_str(), text);
        if (width <= 0 || cell.x + width > bar)
            std::fprintf(
                stderr,
                "\"%s\" is %d wide from %d, the bar at %d\n",
                text.c_str(),
                width,
                cell.x,
                bar
            );
        OA_CHECK(cell.x >= box.x && width > 0 && cell.x + width <= bar);
    }
}

/// The login console's welcome and server in each language the game installs:
/// the welcome names the button for registering as the button's own help line
/// does, and no word goes under a scroll bar.
void check_login_words(oa::AssetStore& files) {
    // Read the sizes from the mounted archives, including the Crusades data.
    Rows expected_updates{"Checking for updates..."};
    const auto paths = files.mount_paths();
    constexpr const char* archives[] = {
        "boneyards.hpi", "boneyards2.hpi", "Jersey.hpi", "V2Rocket.hpi", "V3Rocket.hpi", "meta.hpi"
    };
    for (const std::string name : archives) {
        const auto found = std::ranges::find_if(paths, [&](const auto& path) {
            const auto file = oa::platform::path_to_utf8(path.filename());
            return oa::same_archive_file_name(file, name);
        });
        OA_CHECK(found != paths.end());
        if (found != paths.end()) {
            const auto bytes = std::filesystem::file_size(*found);
            expected_updates.push_back(
                name + ": begin verify (file size: " + std::to_string(bytes) + ")"
            );
        }
    }
    expected_updates.emplace_back("Update sequence complete");
    for (const char* word : {"english", "german", "french", "italian", "spanish"}) {
        language::bind_word(word);
        for (const char* name : {"", "oa_check"}) {
            ShellDialogue dialogue;
            dialogue.open(&fake_service, 0, name);
            Stage stage(files, dialogue);
            // The update console's last frame shows all its lines, each before the bar.
            stage.step(screens::kUpdatePassFrames - 1);
            OA_CHECK(stage.on(shell::kUpdateScreen));
            const auto visible = stage.rows("UpdateStatus");
            OA_CHECK(!visible.empty() && visible.back() == "Update sequence complete");
            check_rows_beside_bar(stage, files, "UpdateStatus");
            // Those above the list's first row are there too, and as narrow.
            const auto measure = stage.settings(files).text_width;
            std::string updates;
            for (const Widget& cell : stage.at("UpdateStatus").children) {
                if (cell.texts.empty() || cell.texts.front().text.text.empty())
                    continue;
                const std::string& row = cell.texts.front().text.text;
                OA_CHECK(cell.font.name.text == "times new roman (100).gaf");
                OA_CHECK(measure(cell.font.name.text.c_str(), row) <= 151);
                updates += row + ' ';
            }
            OA_CHECK(texts(list_of(dialogue, "UpdateStatus")) == expected_updates);
            for (const std::string& line : expected_updates)
                OA_CHECK(updates.find(line + ' ') != std::string::npos);
            stage.step(1);
            OA_CHECK(stage.on(shell::kLoginScreen));
            const room::Point button = stage.centre("Register");
            stage.screens.hover(button.x, button.y);
            const std::string called = stage.text("HelpText");
            std::string welcome;
            for (const std::string& row : stage.rows("Status"))
                welcome += row + ' ';
            OA_CHECK(!called.empty());
            OA_CHECK(
                welcome.find("press the " + called + " button at the upper") != std::string::npos
            );
            check_rows_beside_bar(
                stage, files, "Status", texts(list_of(dialogue, "Status")).size()
            );
            check_rows_beside_bar(stage, files, "ServerList", 1);
        }
    }
    language::bind_word("english");
}

/// A control a player finds on a registration console, as
/// flow/design/design.json and flow/specs/navigation.json place it.
struct Placed {
    const char* name{};
    int32_t x{}, y{}, width{}, height{};
};

/// Checks that a console stands in the middle of the screen and has the controls named,
/// each at its place on the console, whose own corner is at 79,70 in its file.
void check_places(const Stage& stage, std::span<const Placed> places) {
    const Widget& console = stage.screens.panels().back();
    OA_CHECK(console.x == (640 - console.width) / 2 && console.y == (480 - console.height) / 2);
    for (const Placed& p : places) {
        const Widget& w = stage.at(p.name);
        const bool there = w.x - console.x == p.x - 79 && w.y - console.y == p.y - 70 &&
                           w.width == p.width && w.height == p.height;
        if (!there)
            std::fprintf(stderr, "%s at %d,%d %dx%d\n", p.name, w.x, w.y, w.width, w.height);
        OA_CHECK(there);
    }
}

/// Opens the registration console from the login console on the screens.
void open_registration(Stage& stage) {
    stage.step(screens::kUpdatePassFrames);
    stage.click("Username");
    stage.screens.type("oa_typed");
    (void)stage.screens.update();
    stage.click("Register");
}

/// Checks that every caption of the console in front is shown whole.
void check_captions_fit(Stage& stage, oa::AssetStore& files) {
    const auto measure = stage.settings(files).text_width;
    OA_CHECK(measure != nullptr);
    if (!measure)
        return;
    int measured = 0;
    for (const Widget& w : stage.screens.controls()) {
        constexpr int32_t wraps = 16;
        const auto state = static_cast<std::size_t>(w.state);
        if (w.kind != Kind::static_widget || state >= w.texts.size() ||
            (w.texts[state].alignment & wraps) != 0 || w.texts[state].text.text.empty())
            continue;
        const std::string& text = w.texts[state].text.text;
        const int32_t width = measure(w.font.name.text.c_str(), text);
        if (width <= 0 || width > w.width)
            std::fprintf(stderr, "\"%s\" is %d wide in %d\n", text.c_str(), width, w.width);
        OA_CHECK(width > 0 && width <= w.width);
        ++measured;
    }
    OA_CHECK(measured >= 4);
}

/// The web console and the one without a browser on the screens: every
/// control, the help line, and the way back to what was typed.
void check_web_console_on_screens(oa::AssetStore& files) {
    constexpr Placed web[] = {
        {"Cancel", 123, 351, 39, 51},
        {"Okay", 484, 351, 39, 51},
        {"HelpText", 204, 381, 236, 31},
        {"Title", 131, 104, 186, 20},
        {"Address", 131, 140, 156, 20},
        {"QR", 367, 212, 99, 99},
    };
    constexpr Placed in_game[] = {{"InGame", 319, 336, 160, 16}};
    for (const int32_t beta : {0, 1}) {
        const Browser browser(true);
        ShellDialogue dialogue;
        dialogue.open(&fake_service, beta, "");
        Stage stage(files, dialogue);
        open_registration(stage);
        OA_CHECK(stage.on(shell::kRegisterScreen));
        const auto names = stage.names();
        OA_CHECK(names.size() == 18);
        check_places(stage, web);
        if (beta != 0)
            check_places(stage, in_game);
        OA_CHECK(stage.text("Address") == kPageHost && stage.text("Title") == "ENLIST ON THE WEB");
        OA_CHECK(!stage.screens.takes_text());
        check_captions_fit(stage, files);
        // The controls that are only looked at stay on the console.
        for (std::size_t index = 0; index < names.size(); ++index) {
            if (names[index] == "Okay" || names[index] == "Cancel" ||
                (names[index] == "InGame" && beta != 0))
                continue;
            (void)stage.screens.activate(index);
            (void)stage.screens.update();
            OA_CHECK(stage.on(shell::kRegisterScreen));
        }
        OA_CHECK(Browser::opened.empty());
        const room::Point okay = stage.centre("Okay");
        stage.screens.hover(okay.x, okay.y);
        OA_CHECK(stage.text("HelpText") == "Open this page in your browser");
        stage.click("Okay");
        OA_CHECK(Browser::opened == Rows{std::string(kPage)} && stage.on(shell::kRegisterScreen));
        stage.key(room::kEnter);
        OA_CHECK(Browser::opened.size() == 2 && stage.on(shell::kRegisterScreen));
        // The form's button answers where it is drawn, and nothing does without it.
        stage.click(room::Point{399, 344});
        OA_CHECK(stage.on(beta != 0 ? shell::kRegisterFormScreen : shell::kRegisterScreen));
        stage.click("Cancel");
        OA_CHECK(stage.on(shell::kLoginScreen) && stage.typed("Username") == "oa_typed");
        OA_CHECK(stage.rows("Status").size() == std::size(shell::kFirstVisitPrompt));
        OA_CHECK(stage.rows("ServerList") == Rows{"CorePrime (Alpha)"});
        stage.click("Register");
        stage.key(kEscape);
        OA_CHECK(stage.on(shell::kLoginScreen) && stage.typed("Username") == "oa_typed");
        stage.key(kEscape);
        OA_CHECK(stage.on(kSelectGame));
    }

    const Browser browser(false);
    ShellDialogue dialogue;
    dialogue.open(&fake_service, 1, "");
    Stage stage(files, dialogue);
    open_registration(stage);
    OA_CHECK(stage.on(shell::kRegisterDeckScreen));
    const auto names = stage.names();
    OA_CHECK(names.size() == 13);
    OA_CHECK(std::ranges::find(names, "Okay") == names.end());
    OA_CHECK(std::ranges::find(names, "InGame") == names.end());
    OA_CHECK(stage.text("Address") == kPageHost);
    check_captions_fit(stage, files);
    stage.key(room::kEnter);
    stage.click(room::Point{503, 376});
    OA_CHECK(stage.on(shell::kRegisterDeckScreen) && Browser::opened.empty());
    stage.click("Cancel");
    OA_CHECK(stage.on(shell::kLoginScreen) && stage.typed("Username") == "oa_typed");
}

/// The words the installed form shows at a place.
std::string installed_words(const oa::AssetStore& files, int32_t x, int32_t y) {
    const auto bytes = files.read("guis/byregisterconsole.gui").bytes;
    const auto read =
        oa::formats::gui::parse({reinterpret_cast<const char*>(bytes.data()), bytes.size()});
    OA_CHECK(read.ok());
    if (read.ok())
        for (const Widget& w : read.value->roots.front().children)
            if (w.kind == Kind::static_widget && w.x == x && w.y == y)
                return w.texts.front().text.text;
    return {};
}

/// The form on the screens: every control, typing by key, the masked password,
/// the entries' limits, what its list says, and the way back.
void check_form_on_screens(oa::AssetStore& files) {
    constexpr Placed form[] = {
        {"Cancel", 123, 351, 39, 51},
        {"Okay", 484, 351, 39, 51},
        {"HelpText", 204, 381, 236, 31},
        {"Username", 135, 136, 140, 20},
        {"Password", 135, 212, 140, 20},
        {"Email", 135, 288, 140, 20},
        {"Status", 322, 212, 199, 94},
        {"slider", 495, 212, 26, 94},
        {"Privacy", 160, 312, 323, 74},
    };
    const Browser browser(true);
    ShellDialogue dialogue;
    dialogue.open(&fake_service, 1, "");
    Stage stage(files, dialogue);
    open_registration(stage);
    stage.click("InGame");
    OA_CHECK(stage.on(shell::kRegisterFormScreen));
    check_places(stage, form);
    check_captions_fit(stage, files);
    const auto names = stage.names();
    OA_CHECK(names.size() == 16 && std::ranges::find(names, "CDKey") == names.end());
    OA_CHECK(stage.rows("Status").size() == std::size(shell::kRegisterPrompt));
    // The installed form's note is shown, read from the player's own file.
    const std::string note = installed_words(files, 160, 312);
    OA_CHECK(!note.empty() && stage.text("Privacy") == note);
    // Each label is read in the player's language, and the disc's key has none.
    for (const char* label : {"NameLabel", "PasswordLabel", "EmailLabel", "StatusLabel"})
        OA_CHECK(!stage.text(label).empty() && !stage.text(label).starts_with("BY"));
    OA_CHECK(stage.at("Okay").state == 0);
    // Typing goes to the first entry, as the recorded console's focus does.
    const auto fill = [&](const char* entry, std::string_view text) {
        stage.click(entry);
        while (!stage.typed(entry).empty())
            stage.key(kBackspace);
        for (const char letter : text)
            stage.key(letter);
    };
    stage.key('o');
    OA_CHECK(stage.typed("Username") == "o");
    fill("Username", "oa_check_is_too_long");
    OA_CHECK(stage.typed("Username") == "oa_check_is_to");
    fill("Password", "secretsecretsecret");
    OA_CHECK(stage.typed("Password").size() == 15);
    fill("Password", "secret");
    const std::string secret = stage.shown("Password");
    fill("Password", "zebras");
    OA_CHECK(secret == "******" && stage.shown("Password") == secret);
    OA_CHECK(stage.at("Okay").state == 0);
    fill("Email", std::string(70, 'e'));
    OA_CHECK(stage.typed("Email").size() == 63 && stage.at("Okay").state == 2);
    // The recorded console lets its password and e-mail address slide in their
    // boxes. An entry gives all its letters and the caret to the drawing, which does that.
    constexpr uint32_t slides_mark = 189;
    int sliding = 0;
    for (const auto& change : open_register_console_changes) {
        if (change.offset != slides_mark || change.value == 0)
            continue;
        OA_CHECK(
            change.buffer == open_register_console_email ||
            change.buffer == open_register_console_password
        );
        const char* entry = change.buffer == open_register_console_email ? "Email" : "Password";
        const std::string kept = stage.typed(entry);
        fill(entry, std::string(70, 'w'));
        const std::size_t letters = stage.typed(entry).size();
        const Widget& box = stage.at(entry);
        OA_CHECK(box.kind == oa::formats::gui::Kind::single_edit);
        OA_CHECK(letters > 0 && stage.shown(entry).size() == letters);
        OA_CHECK(stage.screens.caret_in(box) == letters);
        fill(entry, kept);
        ++sliding;
    }
    OA_CHECK(sliding == 2);
    const std::size_t seen = texts(list_of(dialogue, "Status")).size();
    stage.click("Okay");
    OA_CHECK((since(dialogue, seen) == Rows{"Enter an e-mail address."}));
    fill("Email", "check@example.org");
    OA_CHECK(stage.shown("Email") == "check@example.org");
    // The controls that are only looked at stay on the form.
    for (std::size_t index = 0; index < names.size(); ++index) {
        if (names[index] == "Okay" || names[index] == "Cancel")
            continue;
        (void)stage.screens.activate(index);
        (void)stage.screens.update();
        OA_CHECK(stage.on(shell::kRegisterFormScreen));
    }
    // Enter presses Okay. The newest rows of the answer are in view.
    stage.click("Email");
    stage.key(room::kEnter);
    const Rows status = stage.rows("Status");
    OA_CHECK(!status.empty() && status.back() == kPageHost);
    OA_CHECK(stage.on(shell::kRegisterFormScreen) && Browser::opened.empty());
    // Cancel skips the web console and finds the login console as it was.
    stage.click("Cancel");
    OA_CHECK(stage.on(shell::kLoginScreen) && stage.typed("Username") == "oa_typed");
    OA_CHECK(stage.rows("Status").size() == std::size(shell::kFirstVisitPrompt));
    OA_CHECK(asked.logins == 0);
}

} // namespace

int main(int argc, char** argv) {
    fake_service.login = fake_login;
    fake_service.cancel_login = fake_cancel;
    fake_service.list_servers = list_servers;
    fake_service.current_server = current_server;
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
            check_servers(files);
            check_edges(files);
            check_web_console(files);
            check_deck_console(files);
            check_recorded_form_start(files);
            check_recorded_form_okay(files);
            check_recorded_form_presses(files);
            check_form(files);
            check_registration_panels(nullptr);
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
    check_login_words(store);
    check_login_help(store);
    asked = {};
    check_web_console_on_screens(store);
    check_form_on_screens(store);
    check_registration_panels(&store);
    return oa::test::check_exit_status();
}
