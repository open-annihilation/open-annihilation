// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle controls, dialog lifetimes, setting labels and save previews.
#include "battle_fixture.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui;
using namespace oa::kingdoms::ui::ingame_menus;
using namespace std::string_view_literals;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/ingame-menus/tests/cases/battle_menus_test.txt"
};

enum CloseF2Buffer : int8_t { close_f2_menu };

struct CloseF2Case {
    uint8_t menu_enabled{};
    /// Index into close_f2_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into close_f2_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CloseF2Called : uint8_t { close_f2_calls_find };

inline const auto& close_f2_cases = reference_file.cases<CloseF2Case, 3>("close_f2");
inline const auto& close_f2_changes = reference_file.changes<2>("close_f2");
inline const auto& close_f2_calls = reference_file.calls<CloseF2Called, 1, 3>("close_f2");

enum ControlBuffer : int8_t { control_object };

struct ControlCase {
    oa::test::Ref self{};
    uint8_t opened{};
    oa::test::Ref result{};
    bool opened_written{};
    uint8_t opened_after{};
    /// Index into control_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into control_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ControlCalled : uint8_t { control_calls_dialog, control_calls_bind };

inline const auto& control_cases = reference_file.cases<ControlCase, 1>("control");
inline const auto& control_changes = reference_file.changes<3>("control");
inline const auto& control_calls = reference_file.calls<ControlCalled, 5, 2>("control");

enum DestroyF2Buffer : int8_t { destroy_f2_object };

struct DestroyF2Case {
    oa::test::Ref self{};
    uint32_t object_child{};
    uint8_t opened{};
    bool opened_written{};
    uint8_t opened_after{};
    /// Index into destroy_f2_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into destroy_f2_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DestroyF2Called : uint8_t {
    destroy_f2_calls_finish,
    destroy_f2_calls_release,
    destroy_f2_calls_close
};

inline const auto& destroy_f2_cases = reference_file.cases<DestroyF2Case, 2>("destroy_f2");
inline const auto& destroy_f2_changes = reference_file.changes<6>("destroy_f2");
inline const auto& destroy_f2_calls = reference_file.calls<DestroyF2Called, 1, 4>("destroy_f2");

enum DiplomacyBuffer : int8_t { diplomacy_object };

struct DiplomacyCase {
    oa::test::Ref self{};
    oa::test::Ref result{};
    /// Index into diplomacy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into diplomacy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DiplomacyCalled : uint8_t {
    diplomacy_calls_dialog,
    diplomacy_calls_take,
    diplomacy_calls_query,
    diplomacy_calls_bind
};

inline const auto& diplomacy_cases = reference_file.cases<DiplomacyCase, 2>("diplomacy");
inline const auto& diplomacy_changes = reference_file.changes<7>("diplomacy");
inline const auto& diplomacy_calls = reference_file.calls<DiplomacyCalled, 5, 7>("diplomacy");

enum FindF2Buffer : int8_t { find_f2_menu };

struct FindF2Case {
    oa::test::Ref result{};
    /// Index into find_f2_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FindF2Called : uint8_t {
    find_f2_calls_lock,
    find_f2_calls_enter,
    find_f2_calls_find,
    find_f2_calls_cast,
    find_f2_calls_leave
};

inline const auto& find_f2_cases = reference_file.cases<FindF2Case, 3>("find_f2");
inline const auto& find_f2_calls = reference_file.calls<FindF2Called, 5, 18>("find_f2");

enum GameInfoBuffer : int8_t {
    game_info_dialog,
    game_info_game,
    game_info_mission,
    game_info_root,
    game_info_options,
    game_info_control,
    game_info_other
};

struct GameInfoCase {
    const char* name{};
    uint32_t eax{};
    uint32_t dialog_query{};
    uint32_t dialog_page{};
    uint8_t dialog_clear{};
    oa::test::Ref game_mission{};
    uint32_t game_phase{};
    uint16_t game_pause{};
    uint32_t mission_kind{};
    uint32_t mission_brief{};
    oa::test::Ref root_options{};
    uint8_t options_disabled{};
    uint32_t control_state{};
    uint32_t control_count{};
    uint32_t other_state{};
    uint32_t other_count{};
    oa::test::Ref game_ref{};
    oa::test::Ref root_ref{};
    uint8_t opened{};
    oa::test::Ref result{};
    bool opened_written{};
    uint8_t opened_after{};
    /// Index into game_info_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into game_info_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GameInfoCalled : uint8_t {
    game_info_calls_allocate,
    game_info_calls_construct,
    game_info_calls_query,
    game_info_calls_center,
    game_info_calls_prepare,
    game_info_calls_briefing,
    game_info_calls_settings,
    game_info_calls_find
};

inline const auto& game_info_cases = reference_file.cases<GameInfoCase, 10>("game_info");
inline const auto& game_info_changes = reference_file.changes<39>("game_info");
inline const auto& game_info_calls = reference_file.calls<GameInfoCalled, 5, 71>("game_info");

enum HideF2Buffer : int8_t { hide_f2_menu };

struct HideF2Case {
    uint8_t menu_enabled{};
    /// Index into hide_f2_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HideF2Called : uint8_t { hide_f2_calls_find, hide_f2_calls_hide };

inline const auto& hide_f2_cases = reference_file.cases<HideF2Case, 3>("hide_f2");
inline const auto& hide_f2_calls = reference_file.calls<HideF2Called, 1, 5>("hide_f2");

enum LeaveBuffer : int8_t { leave_object, leave_game };

struct LeaveCase {
    oa::test::Ref self{};
    uint32_t game_mission{};
    oa::test::Ref game_ref{};
    oa::test::Ref result{};
    /// Index into leave_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into leave_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LeaveCalled : uint8_t {
    leave_calls_construct,
    leave_calls_load,
    leave_calls_mode,
    leave_calls_take,
    leave_calls_query
};

inline const auto& leave_cases = reference_file.cases<LeaveCase, 3>("leave");
inline const auto& leave_changes = reference_file.changes<11>("leave");
inline const auto& leave_calls = reference_file.calls<LeaveCalled, 5, 14>("leave");

enum OpenF2Buffer : int8_t {
    open_f2_dialog,
    open_f2_game,
    open_f2_player,
    open_f2_mission,
    open_f2_control
};

struct OpenF2Case {
    const char* name{};
    uint32_t eax{};
    uint32_t dialog_query{};
    oa::test::Ref game_mission{};
    uint8_t game_seat{};
    uint32_t game_occupied{};
    oa::test::Ref game_player{};
    uint8_t player_host{};
    uint32_t mission_kind{};
    uint32_t control_state{};
    uint32_t control_count{};
    oa::test::Ref game_ref{};
    uint8_t opened{};
    uint32_t blocked{};
    oa::test::Ref result{};
    bool opened_written{};
    uint8_t opened_after{};
    /// Index into open_f2_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_f2_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OpenF2Called : uint8_t {
    open_f2_calls_allocate,
    open_f2_calls_construct,
    open_f2_calls_load,
    open_f2_calls_find,
    open_f2_calls_clear,
    open_f2_calls_query
};

inline const auto& open_f2_cases = reference_file.cases<OpenF2Case, 11>("open_f2");
inline const auto& open_f2_changes = reference_file.changes<12>("open_f2");
inline const auto& open_f2_calls = reference_file.calls<OpenF2Called, 5, 58>("open_f2");

enum PauseClickBuffer : int8_t {
    pause_click_dialog,
    pause_click_click,
    pause_click_button,
    pause_click_caption
};

struct PauseClickCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref event{};
    oa::test::Ref click_source{};
    oa::test::Ref button_caption{};
    /// Index into pause_click_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pause_click_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PauseClickCalled : uint8_t {
    pause_click_calls_allocate,
    pause_click_calls_control,
    pause_click_calls_diplomacy,
    pause_click_calls_save,
    pause_click_calls_options,
    pause_click_calls_information,
    pause_click_calls_exit,
    pause_click_calls_resume
};

inline const auto& pause_click_cases = reference_file.cases<PauseClickCase, 11>("pause_click");
inline const auto& pause_click_changes = reference_file.changes<1>("pause_click");
inline const auto& pause_click_calls = reference_file.calls<PauseClickCalled, 1, 13>("pause_click");

enum SaveClickBuffer : int8_t {
    save_click_dialog,
    save_click_listbox,
    save_click_files,
    save_click_event,
    save_click_button,
    save_click_title,
    save_click_edit,
    save_click_buffer,
    save_click_temporary,
    save_click_notice
};

struct SaveClickCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref notification{};
    oa::test::Ref dialog_list{};
    oa::test::Ref dialog_names{};
    oa::test::Ref dialog_edit{};
    uint8_t dialog_loading{};
    int32_t listbox_count{};
    int32_t listbox_selection{};
    int32_t event_kind{};
    oa::test::Ref event_source{};
    oa::test::Ref edit_text{};
    uint32_t edit_length{};
    /// Index into save_click_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into save_click_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveClickCalled : uint8_t {
    save_click_calls_erase,
    save_click_calls_refresh,
    save_click_calls_labels,
    save_click_calls_radar,
    save_click_calls_open,
    save_click_calls_allocate,
    save_click_calls_lookup,
    save_click_calls_message,
    save_click_calls_ensure,
    save_click_calls_select,
    save_click_calls_copy,
    save_click_calls_check,
    save_click_calls_write,
    save_click_calls_set_edit,
    save_click_calls_reserve,
    save_click_calls_release
};

inline const auto& save_click_cases = reference_file.cases<SaveClickCase, 18>("save_click");
inline const auto& save_click_changes = reference_file.changes<10>("save_click");
inline const auto& save_click_calls = reference_file.calls<SaveClickCalled, 5, 44>("save_click");

enum SaveDestroyBuffer : int8_t { save_destroy_dialog };

struct SaveDestroyCase {
    oa::test::Ref self{};
    oa::test::Ref dialog_names{};
    oa::test::Ref dialog_query{};
    /// Index into save_destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into save_destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveDestroyCalled : uint8_t {
    save_destroy_calls_free_names,
    save_destroy_calls_detach,
    save_destroy_calls_release,
    save_destroy_calls_finish,
    save_destroy_calls_dispose,
    save_destroy_calls_destroy
};

inline const auto& save_destroy_cases = reference_file.cases<SaveDestroyCase, 4>("save_destroy");
inline const auto& save_destroy_changes = reference_file.changes<24>("save_destroy");
inline const auto& save_destroy_calls =
    reference_file.calls<SaveDestroyCalled, 1, 18>("save_destroy");

enum SaveHeaderBuffer : int8_t { save_header_filename, save_header_bank };

struct SaveHeaderCase {
    const char* name{};
    oa::test::Ref path{};
    oa::test::Ref result{};
    /// Index into save_header_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into save_header_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveHeaderCalled : uint8_t {
    save_header_calls_allocate,
    save_header_calls_read,
    save_header_calls_open,
    save_header_calls_close,
    save_header_calls_release
};

inline const auto& save_header_cases = reference_file.cases<SaveHeaderCase, 3>("save_header");
inline const auto& save_header_changes = reference_file.changes<12>("save_header");
inline const auto& save_header_calls = reference_file.calls<SaveHeaderCalled, 4, 10>("save_header");

enum SaveListBuffer : int8_t {
    save_list_dialog,
    save_list_model,
    save_list_game,
    save_list_mission,
    save_list_campaign
};

struct SaveListCase {
    oa::test::Ref self{};
    int32_t mode{};
    uint32_t dialog_names{};
    uint32_t dialog_position{};
    uint32_t dialog_held{};
    int32_t game_phase{};
    oa::test::Ref game_mission{};
    int32_t mission_kind{};
    oa::test::Ref game_pointer{};
    oa::test::Ref book{};
    oa::test::Ref result{};
    /// Index into save_list_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into save_list_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveListCalled : uint8_t {
    save_list_calls_build,
    save_list_calls_stream,
    save_list_calls_init,
    save_list_calls_prepare,
    save_list_calls_load,
    save_list_calls_find,
    save_list_calls_write,
    save_list_calls_selected,
    save_list_calls_normal,
    save_list_calls_refresh,
    save_list_calls_allocate,
    save_list_calls_desktop
};

inline const auto& save_list_cases = reference_file.cases<SaveListCase, 3>("save_list");
inline const auto& save_list_changes = reference_file.changes<110>("save_list");
inline const auto& save_list_calls = reference_file.calls<SaveListCalled, 5, 50>("save_list");

enum SaveRadarBuffer : int8_t {
    save_radar_dialog,
    save_radar_listbox,
    save_radar_files,
    save_radar_view,
    save_radar_bank,
    save_radar_accounts,
    save_radar_items,
    save_radar_blobs,
    save_radar_source,
    save_radar_pixels
};

struct SaveRadarCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref dialog_list{};
    oa::test::Ref dialog_names{};
    oa::test::Ref dialog_radar{};
    int32_t listbox_count{};
    int32_t listbox_selection{};
    /// Index into save_radar_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into save_radar_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveRadarCalled : uint8_t {
    save_radar_calls_read,
    save_radar_calls_number,
    save_radar_calls_close,
    save_radar_calls_release,
    save_radar_calls_blob,
    save_radar_calls_seek,
    save_radar_calls_allocate,
    save_radar_calls_lock,
    save_radar_calls_acquire,
    save_radar_calls_picture,
    save_radar_calls_attach,
    save_radar_calls_state,
    save_radar_calls_drop,
    save_radar_calls_unlock
};

inline const auto& save_radar_cases = reference_file.cases<SaveRadarCase, 4>("save_radar");
inline const auto& save_radar_changes = reference_file.changes<13>("save_radar");
inline const auto& save_radar_calls = reference_file.calls<SaveRadarCalled, 5, 23>("save_radar");

enum SaveRefreshBuffer : int8_t { save_refresh_dialog };

struct SaveRefreshCase {
    oa::test::Ref self{};
    /// Index into save_refresh_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveRefreshCalled : uint8_t {
    save_refresh_calls_populate,
    save_refresh_calls_labels,
    save_refresh_calls_radar
};

inline const auto& save_refresh_cases = reference_file.cases<SaveRefreshCase, 1>("save_refresh");
inline const auto& save_refresh_calls =
    reference_file.calls<SaveRefreshCalled, 1, 3>("save_refresh");

enum SaveRowBuffer : int8_t {
    save_row_dialog,
    save_row_listbox,
    save_row_files,
    save_row_bank,
    save_row_side,
    save_row_map,
    save_row_clock,
    save_row_table,
    save_row_side_text,
    save_row_map_text
};

struct SaveRowCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref dialog_list{};
    oa::test::Ref dialog_names{};
    oa::test::Ref dialog_side{};
    oa::test::Ref dialog_map{};
    oa::test::Ref dialog_clock{};
    int32_t listbox_count{};
    int32_t listbox_selection{};
    /// Index into save_row_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveRowCalled : uint8_t {
    save_row_calls_read,
    save_row_calls_number,
    save_row_calls_close,
    save_row_calls_release,
    save_row_calls_caption,
    save_row_calls_text
};

inline const auto& save_row_cases = reference_file.cases<SaveRowCase, 10>("save_row");
inline const auto& save_row_calls = reference_file.calls<SaveRowCalled, 3, 76>("save_row");

enum SettingRowBuffer : int8_t {
    setting_row_page,
    setting_row_index,
    setting_row_stream,
    setting_row_methods,
    setting_row_row,
    setting_row_attribute,
    setting_row_setting,
    setting_row_label,
    setting_row_value
};

struct SettingRowCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref title{};
    oa::test::Ref text{};
    oa::test::Ref page_table{};
    uint8_t page_status{};
    oa::test::Ref page_stream{};
    oa::test::Ref stream_methods{};
    oa::test::Ref attribute_methods{};
    oa::test::Ref setting_methods{};
    oa::test::Ref result{};
    /// Index into setting_row_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SettingRowCalled : uint8_t {
    setting_row_calls_seek,
    setting_row_calls_read,
    setting_row_calls_find,
    setting_row_calls_caption
};

inline const auto& setting_row_cases = reference_file.cases<SettingRowCase, 3>("setting_row");
inline const auto& setting_row_calls = reference_file.calls<SettingRowCalled, 5, 16>("setting_row");

enum SettingsBuffer : int8_t {
    settings_page,
    settings_dialog,
    settings_game,
    settings_mission,
    settings_root,
    settings_options,
    settings_guide,
    settings_pattern,
    settings_list,
    settings_dictionary,
    settings_pairs,
    settings_labels
};

struct SettingsCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref owner{};
    oa::test::Ref game_mission{};
    uint32_t mission_kind{};
    oa::test::Ref root_options{};
    int32_t options_death{};
    int32_t options_modulus{};
    uint8_t options_random{};
    uint8_t options_los{};
    uint8_t options_mapping{};
    int32_t guide_left{};
    int32_t guide_top{};
    oa::test::Ref game_ref{};
    oa::test::Ref root_ref{};
    oa::test::Ref dictionary_ref{};
    oa::test::Ref result{};
    /// Index into settings_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into settings_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SettingsCalled : uint8_t {
    settings_calls_load,
    settings_calls_stream,
    settings_calls_attach,
    settings_calls_buffer,
    settings_calls_init,
    settings_calls_find,
    settings_calls_parent,
    settings_calls_move,
    settings_calls_write,
    settings_calls_clear,
    settings_calls_row,
    settings_calls_insert,
    settings_calls_select
};

inline const auto& settings_cases = reference_file.cases<SettingsCase, 4>("settings");
inline const auto& settings_changes = reference_file.changes<8>("settings");
inline const auto& settings_calls = reference_file.calls<SettingsCalled, 5, 94>("settings");

enum ShowF2Buffer : int8_t { show_f2_menu };

struct ShowF2Case {
    uint8_t menu_enabled{};
    /// Index into show_f2_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ShowF2Called : uint8_t { show_f2_calls_find, show_f2_calls_show };

inline const auto& show_f2_cases = reference_file.cases<ShowF2Case, 3>("show_f2");
inline const auto& show_f2_calls = reference_file.calls<ShowF2Called, 1, 5>("show_f2");

enum VisibleF2Buffer : int8_t { visible_f2_menu, visible_f2_owner };

struct VisibleF2Case {
    uint8_t menu_enabled{};
    oa::test::Ref menu_parent{};
    uint8_t owner_shown{};
    uint8_t result{};
    /// Index into visible_f2_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum VisibleF2Called : uint8_t { visible_f2_calls_find };

inline const auto& visible_f2_cases = reference_file.cases<VisibleF2Case, 7>("visible_f2");
inline const auto& visible_f2_calls = reference_file.calls<VisibleF2Called, 1, 7>("visible_f2");

/// Reads the calls belonging to one case.
template <class Case, class Call, size_t N>
auto calls(const Case& c, const Call (&all)[N]) {
    return std::span<const Call>(all).subspan(c.first_call, c.call_count);
}

/// Reads just the changed bytes of a case.
template <class Case, class Change, size_t N>
auto changes(const Case& c, const Change (&all)[N]) {
    return std::span<const Change>(all).subspan(c.first_change, c.change_count);
}

/// Applies the changed bytes to a copy of the initial fields.
template <class Record, class Changes>
Record after(Record before, Changes patch, int buffer = 0) {
    auto bytes = std::as_writable_bytes(std::span(&before, 1));
    for (auto entry : patch)
        if (entry.buffer == buffer) {
            OA_CHECK(entry.offset < bytes.size());
            if (entry.offset < bytes.size())
                bytes[entry.offset] = std::byte{entry.value};
        }
    return before;
}

/// Compares the four desktop options in their call order.
void check_hold(const Fixture& f, const auto& call) {
    OA_CHECK(f.holds.size() == 1);
    if (f.holds.empty())
        return;
    for (size_t i = 0; i < 4; ++i)
        OA_CHECK(f.holds[0][i] == call.arguments[i + 1].offset);
}

void check_dialogs() {
    for (const auto& c : diplomacy_cases) {
        Fixture f;
        Diplomacy d{};
        auto expected = after(d, changes(c, diplomacy_changes));
        const auto sequence = calls(c, diplomacy_calls);
        f.fail_size = sequence[1].result.offset ? 0 : 8;
        OA_CHECK(&ui_open_diplomacy(d, f.menus) == &d);
        OA_CHECK(f.paths.front() == "guis\\Diplomacy.gui" && f.bound == 1);
        OA_CHECK(d.held == expected.held && d.dialog.help.window.calls == 44);
        OA_CHECK(d.dialog.count_when_open == sequence[0].arguments[2].offset);
        OA_CHECK(d.dialog.place_when_open == sequence[0].arguments[3].offset);
        OA_CHECK(d.dialog.dismiss_on_close == sequence[0].arguments[4].offset);
        OA_CHECK(f.sizes.front() == sequence[1].arguments[0].offset);
        if (d.held)
            check_hold(f, sequence[2]);
        else
            OA_CHECK(f.holds.empty());
    }
    for (const auto& c : control_cases) {
        Fixture f;
        ControlDialog d{};
        const auto expected = after(d, changes(c, control_changes));
        f.dialogs.multiplayer_calls = expected.dialog.help.window.calls;
        f.menus.control_open = c.opened;
        OA_CHECK(&ui_open_multiplayer_control(d, f.menus) == &d);
        OA_CHECK(f.menus.control_open == c.opened_after && f.bound == 1);
        OA_CHECK(f.paths.front() == "guis\\MultiPlayerControl.gui");
        OA_CHECK(
            d.dialog.help.window.calls == expected.dialog.help.window.calls &&
            calls(c, control_calls).back().called == control_calls_bind
        );
    }
    for (const auto& c : leave_cases) {
        Fixture f;
        const auto sequence = calls(c, leave_calls);
        f.kind = static_cast<int32_t>(sequence[1].result.offset);
        f.game->mission = c.game_mission;
        f.fail_size = sequence[3].result.offset ? 0 : 8;
        const auto expected = after(f.menu, changes(c, leave_changes));
        OA_CHECK(&ui_open_exit_menu(f.menu, f.menus) == &f.menu);
        OA_CHECK(
            f.paths.front() ==
            (f.kind == 3 ? "guis\\MultiPlayerExitMenu.gui" : "guis\\SinglePlayerExitMenu.gui")
        );
        OA_CHECK(f.menu.held == expected.held && f.menu.dialog.help.window.calls == 45);
        OA_CHECK(
            f.menu.dialog.count_when_open == 1 && f.menu.dialog.dismiss_on_close == 1 &&
            f.menu.dialog.place_when_open == 1
        );
        if (expected.held)
            check_hold(f, sequence.back());
        else
            OA_CHECK(f.holds.empty());
    }
}

void check_find() {
    for (const auto& c : find_f2_cases) {
        Fixture f;
        auto sequence = calls(c, find_f2_calls);
        f.found = sequence[2].result.buffer == find_f2_menu;
        f.correct = sequence[3].result.buffer == find_f2_menu;
        OA_CHECK(
            ui_open_f2_dialog(f.menus) == (c.result.buffer == find_f2_menu ? &f.menu : nullptr)
        );
        OA_CHECK((f.events == std::vector<std::string>{"enter", "find", "leave"}) && f.locks == 0);
    }
    for (const auto& c : visible_f2_cases) {
        Fixture f;
        f.found = calls(c, visible_f2_calls).front().result.buffer >= 0;
        f.menu.dialog.help.window.enabled = c.menu_enabled;
        if (c.menu_parent.buffer == visible_f2_owner) {
            f.menu.dialog.help.window.parent = 18;
            f.guide.enabled = c.owner_shown;
        }
        OA_CHECK(ui_f2_menu_enabled(f.menus) == c.result);
    }
    for (const auto& c : hide_f2_cases) {
        Fixture f;
        f.found = calls(c, hide_f2_calls).front().result.buffer >= 0;
        f.menu.dialog.count_when_open = 1;
        f.menu.dialog.help.window.enabled = c.menu_enabled;
        ui_hide_f2_menu(f.menus);
        OA_CHECK(f.menu.dialog.help.window.enabled == 0);
        OA_CHECK(
            f.counts.open_dialogs == -c.menu_enabled && f.counts.counted_dialogs == -c.menu_enabled
        );
    }
    for (const auto& c : show_f2_cases) {
        Fixture f;
        f.found = calls(c, show_f2_calls).front().result.buffer >= 0;
        f.menu.dialog.count_when_open = 1;
        f.menu.dialog.help.window.enabled = c.menu_enabled;
        ui_show_f2_menu(f.menus);
        OA_CHECK(f.menu.dialog.help.window.enabled == static_cast<uint8_t>(f.found));
        OA_CHECK(
            f.counts.open_dialogs == (f.found && !c.menu_enabled) &&
            f.counts.counted_dialogs == f.counts.open_dialogs
        );
    }
    for (const auto& c : close_f2_cases) {
        Fixture f;
        f.found = calls(c, close_f2_calls).front().result.buffer >= 0;
        const auto expected = after(f.menu, changes(c, close_f2_changes));
        ui_close_f2_menu(f.menus);
        OA_CHECK(f.menu.dialog.help.window.close == expected.dialog.help.window.close);
    }
    for (const auto& c : destroy_f2_cases) {
        Fixture f;
        const auto expected = after(f.menu, changes(c, destroy_f2_changes));
        f.menus.f2_calls = expected.dialog.help.window.calls;
        f.menu.held = c.object_child;
        f.menus.f2_open = c.opened;
        ui_destroy_f2_menu(f.menu, f.menus);
        OA_CHECK(f.menus.f2_open == c.opened_after && f.events.back() == "destroy");
        OA_CHECK(f.events.size() == calls(c, destroy_f2_calls).size());
        if (c.object_child) {
            OA_CHECK((f.events == std::vector<std::string>{"detach", "free", "destroy"}));
            OA_CHECK(f.released[0] == c.object_child && f.released[1] == c.object_child);
        }
    }
}

void check_battle() {
    for (const auto& c : open_f2_cases) {
        Fixture f;
        f.kind = static_cast<int32_t>(c.mission_kind);
        f.game->local_seat = c.game_seat;
        auto& seat = f.game->players[c.game_seat];
        seat.occupied = c.game_occupied;
        seat.player_info = 26;
        f.player.host = c.player_host;
        f.control.state_count = static_cast<int32_t>(c.control_count);
        f.control.state_index = static_cast<int32_t>(c.control_state);
        f.menus.restrict_control = c.blocked;
        f.menus.f2_open = c.opened;
        f.menu.held = c.dialog_query;
        f.hold_block = 101;
        f.query_result = 101;
        const auto patch = changes(c, open_f2_changes);
        const auto expected = after(f.menu, patch, open_f2_dialog);
        const auto state = after(f.control, patch, open_f2_control).state_index;
        std::vector<uint32_t> sizes;
        for (const auto& call : calls(c, open_f2_calls)) {
            if (call.called == open_f2_calls_allocate) {
                sizes.push_back(static_cast<uint32_t>(call.arguments[0].offset));
                if (call.result.buffer < 0 && call.result.offset == 0)
                    f.fail_size = sizes.back();
            }
            if (call.called == open_f2_calls_find)
                f.button_present = call.result.buffer >= 0;
        }
        const auto result = ui_open_f2_menu(f.menus);
        OA_CHECK(f.sizes == sizes && f.control.state_index == state);
        OA_CHECK(f.menus.f2_open == (c.opened_written ? c.opened_after : c.opened));
        if (c.result.buffer < 0) {
            OA_CHECK(result == c.result.offset && f.paths.empty() && f.cancelled == 0);
            continue;
        }
        OA_CHECK(result == 300 && f.cancelled == 1);
        const auto& d = f.object<BattleMenu>(result);
        OA_CHECK(d.held == expected.held && d.dialog.help.window.calls == 42);
        OA_CHECK(
            d.dialog.count_when_open == 1 && d.dialog.place_when_open == 1 &&
            d.dialog.dismiss_on_close == 1
        );
        const char* paths[] = {
            "",
            "guis\\F2MenuSinglePlayer.gui",
            "guis\\F2MenuSkirmish.gui",
            "guis\\F2MenuMultiPlayer.gui"
        };
        if (c.mission_kind < 4)
            OA_CHECK(f.paths.size() == 1 && f.paths.front() == paths[c.mission_kind]);
        else
            OA_CHECK(f.paths.empty());
        if (d.held)
            check_hold(f, calls(c, open_f2_calls).back());
    }
    for (const auto& c : pause_click_cases) {
        Fixture f;
        f.names[17] = c.name;
        auto sequence = calls(c, pause_click_calls);
        if (!sequence.empty() && sequence.front().called == pause_click_calls_allocate &&
            !sequence.front().result.offset)
            f.fail_size = static_cast<uint32_t>(sequence.front().arguments[0].offset);
        ui_bind_pause_menu(f.menu, {1, 17}, f.menus);
        OA_CHECK(
            f.menu.dialog.help.window.close ==
            after(BattleMenu{}, changes(c, pause_click_changes)).dialog.help.window.close
        );
        if (sequence.empty()) {
            OA_CHECK(f.sizes.empty() && f.resumed == 0 && f.chooser == -1);
            continue;
        }
        if (sequence.front().called == pause_click_calls_allocate)
            OA_CHECK(!f.sizes.empty() && f.sizes.front() == sequence.front().arguments[0].offset);
        switch (sequence.back().called) {
        case pause_click_calls_control:
            OA_CHECK(f.menus.control_open == 1);
            break;
        case pause_click_calls_diplomacy:
            OA_CHECK(f.bound == 1 && f.paths.front() == "guis\\Diplomacy.gui");
            break;
        case pause_click_calls_save:
            OA_CHECK(f.chooser == sequence.back().arguments[0].offset);
            break;
        case pause_click_calls_options:
            OA_CHECK(f.menus.options_saved == 6);
            break;
        case pause_click_calls_information:
            OA_CHECK(f.menus.info_open == 1);
            break;
        case pause_click_calls_exit:
            OA_CHECK(f.paths.front() == "guis\\MultiPlayerExitMenu.gui");
            break;
        case pause_click_calls_resume:
            OA_CHECK(f.resumed == 1);
            break;
        case pause_click_calls_allocate:
            OA_CHECK(f.paths.empty());
            break;
        }
    }
}

/// A host that shows these boxes itself is asked for them, and none opens here.
void check_host_boxes() {
    for (const auto& [name, hook] :
         {std::pair{"GameInfo", &MenuHooks::open_information},
          {"Diplomacy", &MenuHooks::open_diplomacy},
          {"Control", &MenuHooks::open_control}}) {
        Fixture f;
        f.names[17] = name;
        f.hooks.*hook = [](void* owner) { ++static_cast<Fixture*>(owner)->opened; };
        ui_bind_pause_menu(f.menu, {1, 17}, f.menus);
        OA_CHECK(f.opened == 1);
        OA_CHECK(!f.menus.info_open && !f.menus.control_open && f.sizes.empty());
        OA_CHECK(!f.menu.dialog.help.window.close);
    }
}

void check_information() {
    for (const auto& c : game_info_cases) {
        Fixture f;
        f.kind = static_cast<int32_t>(c.mission_kind);
        f.game->match_phase = static_cast<int32_t>(c.game_phase);
        f.game->pause_bit = c.game_pause;
        f.briefing = c.mission_brief;
        f.rules.disable_map_script = c.options_disabled;
        f.info.clear_pause = c.dialog_clear;
        f.info.page = c.dialog_page;
        f.info.query = c.dialog_query;
        f.menus.info_open = c.opened;
        f.hold_block = 101;
        f.query_result = 101;
        std::vector<uint32_t> sizes;
        int centers = 0, radios = 0;
        for (const auto& call : calls(c, game_info_calls)) {
            if (call.called == game_info_calls_allocate) {
                sizes.push_back(static_cast<uint32_t>(call.arguments[0].offset));
                if (call.result.buffer < 0 && !call.result.offset)
                    f.fail_size = sizes.back();
            }
            if (call.called == game_info_calls_center)
                ++centers;
            if (call.called == game_info_calls_find)
                ++radios;
        }
        auto& first = radios == 1 ? f.brief : f.settings;
        first.state_index = static_cast<int32_t>(c.control_state);
        first.state_count = static_cast<int32_t>(c.control_count);
        const auto patch = changes(c, game_info_changes);
        const auto expected = after(f.info, patch, game_info_dialog);
        const auto state = after(first, patch, game_info_control).state_index;
        const auto other = after(f.brief, patch, game_info_other).state_index;
        const auto pause = after(*f.game, patch, game_info_game).pause_bit;
        const auto ref = ui_open_game_information(f.menus);
        OA_CHECK(f.sizes == sizes && f.game->pause_bit == pause);
        OA_CHECK(f.menus.info_open == (c.opened_written ? c.opened_after : c.opened));
        if (c.result.buffer < 0) {
            OA_CHECK(ref == c.result.offset && f.paths.empty());
            continue;
        }
        OA_CHECK(ref == 300 && f.paths.front() == "guis\\GameInformation.gui");
        const auto& actual = f.object<frontend::GameInformation>(ref);
        OA_CHECK(actual.window.calls == 47 && actual.query == expected.query);
        OA_CHECK(actual.page == expected.page && actual.clear_pause == expected.clear_pause);
        OA_CHECK(first.state_index == state);
        if (radios == 2)
            OA_CHECK(f.brief.state_index == other);
        OA_CHECK(f.moves == centers + 1);
        OA_CHECK(f.bound == (radios == 1 && expected.page != 0));
        for (const auto& call : calls(c, game_info_calls))
            if (call.called == game_info_calls_query)
                check_hold(f, call);
    }
}

void check_settings() {
    constexpr const char* labels[] = {
        "Fixed",
        "Forest",
        "Line of Sight:",
        "Map Revealed:",
        "Map:",
        "Max Units:",
        "Monarch Expendable:",
        "No",
        "Off",
        "On",
        "Random",
        "Start Locations:",
        "Yes"
    };
    constexpr const char* units[] = {"500", "-2147483648", "2147483647", "0"};
    size_t index = 0;
    for (const auto& c : settings_cases) {
        Fixture f;
        f.kind = static_cast<int32_t>(c.mission_kind);
        f.list.item_count = 3;
        f.rules.monarch_death = c.options_death;
        f.rules.unit_modulus = c.options_modulus;
        f.rules.random_start_locations = c.options_random;
        f.rules.los_on = c.options_los;
        f.rules.mapping_on = c.options_mapping;
        f.guide.left = c.guide_left;
        f.guide.top = c.guide_top;
        // Without a briefing, opening Game Information must show this same
        // mission's settings immediately, including the multiplayer-only rows.
        Fixture shell;
        shell.kind = f.kind;
        shell.rules = f.rules;
        shell.briefing = 0;
        OA_CHECK(ui_open_game_information(shell.menus) == 300);
        OA_CHECK(shell.paths.size() == 2 && shell.paths.back() == "guis\\GameSettings.gui");
        OA_CHECK(shell.bound == 0);
        const auto patch = changes(c, settings_changes);
        const auto expected = after(f.list, patch, settings_list);
        const auto pattern = after(f.pattern, patch, settings_pattern);
        OA_CHECK(&ui_bind_game_settings(f.page, f.info, f.menus) == &f.page);
        OA_CHECK(f.detached_page == 27 && f.guide_child == 27 && f.guide.children_end == 44);
        OA_CHECK(f.page.panel.window.calls == 43 && f.paths.front() == "guis\\GameSettings.gui");
        OA_CHECK(
            f.page.panel.window.parent == 18 && f.page.panel.window.left == 17 &&
            f.page.panel.window.top == 23
        );
        OA_CHECK(
            f.pattern.close == pattern.close && f.list.hide_selection == expected.hide_selection
        );
        size_t column = 0;
        for (const auto& call : calls(c, settings_calls)) {
            if (call.called == settings_calls_load)
                OA_CHECK(f.held_cursors == static_cast<int>(call.arguments[2].offset));
            if (call.called == settings_calls_row) {
                for (size_t i = 1; i <= 2; ++i) {
                    auto arg = call.arguments[i];
                    const char* text =
                        arg.buffer == settings_labels ? labels[arg.offset / 32] : units[index];
                    OA_CHECK(column < f.captions.size() && f.captions[column].text == text);
                    OA_CHECK(column < shell.captions.size() && shell.captions[column].text == text);
                    ++column;
                }
            }
            if (call.called == settings_calls_select)
                OA_CHECK(f.list.selection == call.arguments[1].offset);
        }
        OA_CHECK(
            column == f.captions.size() && f.list.item_count == static_cast<int32_t>(column / 2)
        );
        OA_CHECK(shell.captions.size() == column && shell.list.item_count == f.list.item_count);
        ++index;
    }
    for (const auto& c : setting_row_cases) {
        Fixture f;
        auto& stream = f.menus.setting_rows;
        stream.str("row");
        stream.seekg(2);
        if (c.page_status)
            stream.setstate(c.page_status == 2 ? std::ios::failbit : std::ios::badbit);
        const auto sequence = calls(c, setting_row_calls);
        OA_CHECK(&ui_read_setting_row(f.menus, "Map:", "Forest") == &f.row);
        OA_CHECK(
            f.positions.size() == 1 &&
            f.positions.front() == (sequence.front().called == setting_row_calls_seek ? 0 : 2)
        );
        OA_CHECK(f.captions.size() == 2);
        OA_CHECK(
            f.captions[0].target == &f.left && f.captions[0].text == "Map:" &&
            f.captions[0].style == sequence[sequence.size() - 2].arguments[2].offset
        );
        OA_CHECK(
            f.captions[1].target == &f.right && f.captions[1].text == "Forest" &&
            f.captions[1].style == sequence.back().arguments[2].offset
        );
    }
}

void check_chooser() {
    for (const auto& c : save_list_cases) {
        Fixture f;
        f.names[10] = "GameNameTemplate";
        f.names[11] = "GameList";
        f.save = {};
        f.save.names = c.dialog_names;
        f.save.row_position = c.dialog_position;
        f.save.held = c.dialog_held;
        f.game->match_phase = c.game_phase;
        f.kind = c.mission_kind;
        f.menus.campaign = c.book.buffer >= 0 ? "War" : nullptr;
        f.hold_block = 81;
        f.query_result = 82;
        if (c.mode == 2)
            f.fail_size = 8;
        const auto expected = after(f.pattern, changes(c, save_list_changes), save_list_model);
        const auto dialog = after(f.save, changes(c, save_list_changes), save_list_dialog);
        std::memset(f.save.folder, 0x41, sizeof f.save.folder);
        f.menus.save_calls = dialog.dialog.help.window.calls;
        auto& d = ui_prepare_save_load_list(f.save, c.mode, f.menus);
        OA_CHECK(f.first_name == dialog.names);
        const auto build = calls(c, save_list_calls).front();
        OA_CHECK(d.dialog.count_when_open == build.arguments[1].offset);
        OA_CHECK(d.dialog.place_when_open == build.arguments[2].offset);
        OA_CHECK(d.dialog.dismiss_on_close == build.arguments[3].offset);
        OA_CHECK(
            &d == &f.save && d.dialog.help.window.calls == dialog.dialog.help.window.calls &&
            d.row_position == dialog.row_position
        );
        OA_CHECK(f.pattern.close == expected.close && f.filled == 1 && d.loading == dialog.loading);
        OA_CHECK(std::memcmp(d.folder, dialog.folder, sizeof d.folder) == 0);
        OA_CHECK(f.paths.front() == (c.mode == 1 ? "guis\\LoadGame.gui" : "guis\\SaveGame.gui"));
        OA_CHECK(
            d.list == dialog.list && d.side == dialog.side && d.map == dialog.map &&
            d.time == dialog.time && d.radar == dialog.radar && d.edit == dialog.edit
        );
        OA_CHECK(d.held == dialog.held && f.sizes.size() == (c.game_phase == 3));
        OA_CHECK(f.colours.size() == 2);
        for (const auto& call : calls(c, save_list_calls)) {
            if (call.called == save_list_calls_desktop)
                check_hold(f, call);
            if (call.called == save_list_calls_selected || call.called == save_list_calls_normal) {
                const auto colour = f.colours.at(call.called == save_list_calls_selected ? 0 : 1);
                OA_CHECK(
                    colour.red == call.arguments[1].offset &&
                    colour.green == call.arguments[2].offset
                );
                OA_CHECK(
                    colour.blue == call.arguments[3].offset &&
                    colour.alpha == call.arguments[4].offset
                );
            }
        }
    }
    for (const auto& c : save_destroy_cases) {
        Fixture f;
        f.save.names = static_cast<oa_ref32>(c.dialog_names.offset);
        f.save.held = static_cast<oa_ref32>(c.dialog_query.offset);
        const auto fields = after(f.save, changes(c, save_destroy_changes));
        f.menus.save_calls = fields.dialog.help.window.calls;
        f.menus.save_rows << "prior";
        f.save.destroy(f.menus);
        std::vector<oa_ref32> expected;
        for (const auto& call : calls(c, save_destroy_calls))
            if (call.called == save_destroy_calls_free_names ||
                call.called == save_destroy_calls_detach ||
                call.called == save_destroy_calls_release)
                expected.push_back(static_cast<oa_ref32>(call.arguments[0].offset));
        OA_CHECK(
            f.released == expected && f.menus.save_rows.str().empty() &&
            f.events.back() == "destroy"
        );
    }
    for (const auto& c : save_refresh_cases) {
        Fixture f;
        f.list.item_count = 2;
        f.list.selection = 1;
        f.make_save(30, 1);
        ui_refresh_save_load_list(f.save, f.menus);
        std::vector<std::string> expected;
        for (const auto& step : calls(c, save_refresh_calls)) {
            if (step.called == save_refresh_calls_populate)
                expected.push_back("fill");
            else if (step.called == save_refresh_calls_labels)
                expected.insert(expected.end(), {"read", "caption", "caption", "caption"});
            else if (step.called == save_refresh_calls_radar)
                expected.push_back("read");
        }
        OA_CHECK(f.events == expected && f.radar.state_index == 0);
    }
}

void check_summary() {
    for (const auto& c : save_header_cases) {
        Fixture f;
        const auto sequence = calls(c, save_header_calls);
        bank::BankAccounts accounts{};
        bank::Bank initial{&accounts};
        bank::bank_init(&initial);
        const auto slot =
            after(uint32_t{0xffffffff}, changes(c, save_header_changes), save_header_bank);
        OA_CHECK((initial.accounts == nullptr) == (slot == 0));
        if (sequence[1].result.offset)
            f.make_save(30, 0, sequence.back().result.offset != 0);
        auto b = ui_read_saved_game_header("SavedGames\\Harbor.tak", f.menus.files);
        OA_CHECK(static_cast<bool>(b) == (c.result.buffer == save_header_bank));
        OA_CHECK(f.reads.size() == 1 && f.reads[0] == "SavedGames\\Harbor.tak");
        if (b) {
            OA_CHECK(b->accounts && b->accounts->count == 1 && b->accounts->open == 0);
            OA_CHECK(
                bank::bank_get_int(b.get(), "Game Time", -1) ==
                (sequence.back().result.offset ? 30 : -1)
            );
        }
    }
    Fixture wrong;
    wrong.make_save(30, 0, true, "Other game");
    OA_CHECK(!ui_read_saved_game_header("Wrong.tak", wrong.menus.files));
    constexpr const char* clocks[] = {
        "",
        "",
        "01:00:00",
        "00:59:59",
        "100:43:09",
        "-1:-2:-2",
        "00:00:00",
        "00:00:01",
        "00:00:59",
        "00:01:00"
    };
    size_t i = 0;
    for (const auto& c : save_row_cases) {
        Fixture f;
        f.list.item_count = c.listbox_count;
        f.list.selection = c.listbox_selection;
        const auto sequence = calls(c, save_row_calls);
        for (const auto& call : sequence)
            if (call.called == save_row_calls_number)
                f.make_save(static_cast<int32_t>(call.result.offset), 0);
        ui_format_saved_game_row(f.save, f.menus);
        size_t written = 0;
        for (const auto& call : sequence)
            if (call.called == save_row_calls_caption) {
                auto& caption = f.captions.at(written++);
                const auto id = call.arguments[0].buffer;
                OA_CHECK(
                    caption.target == (id == save_row_side  ? &f.side
                                       : id == save_row_map ? &f.map
                                                            : &f.clock)
                );
                OA_CHECK(caption.style == call.arguments[2].offset);
                OA_CHECK(
                    caption.text == (!c.listbox_count      ? ""
                                     : id == save_row_side ? "Veruna"
                                     : id == save_row_map  ? "Vale"
                                                           : clocks[i])
                );
            }
        OA_CHECK(written == f.captions.size());
        OA_CHECK(f.reads.size() == (c.listbox_count != 0));
        if (c.listbox_count)
            OA_CHECK(
                f.reads.front() ==
                (c.listbox_selection == 0 ? "SavedGames\\Old.tak" : "SavedGames\\Harbor.tak")
            );
        ++i;
    }
}

void check_radar() {
    for (const auto& c : save_radar_cases) {
        Fixture f;
        f.list.item_count = c.listbox_count;
        f.list.selection = c.listbox_selection;
        const auto sequence = calls(c, save_radar_calls);
        int32_t state = 2;
        for (const auto& call : sequence) {
            if (call.called == save_radar_calls_number)
                f.make_save(0, static_cast<int32_t>(call.result.offset));
            if (call.called == save_radar_calls_state)
                state = static_cast<int32_t>(call.arguments[1].offset);
        }
        ui_format_between_missions(f.save, f.menus);
        OA_CHECK(
            f.radar.state_index == state && f.locks == 0 && f.reads.size() == (c.listbox_count != 0)
        );
        if (state == 1) {
            OA_CHECK(f.frames[1] == 79 && f.frames[0] == -1);
            OA_CHECK(f.sizes.size() == 1 && f.sizes[0] == 12 && f.pixels.size() == 12);
            OA_CHECK(f.released.size() == 1 && f.released[0] == 300);
            OA_CHECK(f.added == std::vector<int32_t>{79} && f.dropped == f.added);
            for (const auto& change : changes(c, save_radar_changes))
                if (change.buffer == save_radar_pixels)
                    OA_CHECK(f.pixels.at(change.offset) == change.value);
        } else
            OA_CHECK(f.sizes.empty() && f.added.empty());
    }
    Fixture missing;
    missing.list.item_count = 1;
    missing.omit_numbers = true;
    missing.make_save(0, 0);
    ui_format_saved_game_row(missing.save, missing.menus);
    OA_CHECK(missing.captions.back().text == "00:00:00");
    ui_format_between_missions(missing.save, missing.menus);
    OA_CHECK(missing.radar.state_index == 1 && missing.pixels.size() == 12);
    for (uint32_t count : {3u, 7u, 19u, 20u}) {
        Fixture truncated;
        truncated.list.item_count = 1;
        truncated.radar_bytes = count;
        if (count == 20)
            truncated.radar_width = 0;
        truncated.make_save(0, 0);
        ui_format_between_missions(truncated.save, truncated.menus);
        OA_CHECK(truncated.sizes.empty() && truncated.radar.state_index == 2);
    }
    Fixture f;
    f.list.item_count = 1;
    f.make_save(0, 0, true, "Kingdoms Saved Game v1", true);
    ui_format_between_missions(f.save, f.menus);
    OA_CHECK(f.sizes.empty() && f.radar.state_index == 2);
}

void check_clicks() {
    for (const auto& c : save_click_cases) {
        Fixture f;
        f.names[17] = c.name;
        f.list.item_count = c.listbox_count;
        f.list.selection = c.listbox_selection;
        f.save.loading = c.dialog_loading;
        f.empty_stem = c.name == "GameList"sv && !c.dialog_loading && c.event_kind == 1;
        if (c.dialog_names.buffer < 0)
            f.save.names = 0;
        f.proposed = c.edit_length == 3 ? "A?B" : c.edit_length == 5 ? "Fleet" : "";
        if (c.edit_length == 520)
            f.proposed.assign(c.edit_length, 'A');
        f.records[39] = f.proposed.data();
        f.edit.text.characters = 39;
        f.edit.text.length = c.edit_length;
        const auto sequence = calls(c, save_click_calls);
        const auto patch = changes(c, save_click_changes);
        const auto expected = after(f.save, patch, save_click_dialog);
        int opens = 0, previews = 0;
        for (const auto& call : sequence) {
            if (call.called == save_click_calls_open) {
                ++opens;
                f.load_ok = call.result.offset != 0;
            }
            if (call.called == save_click_calls_labels || call.called == save_click_calls_radar)
                ++previews;
        }
        ui_commit_save_name(f.save, {static_cast<uint32_t>(c.event_kind), 17}, f.menus);
        OA_CHECK(
            f.save.dialog.help.window.close == expected.dialog.help.window.close &&
            f.opened == opens
        );
        OA_CHECK(f.reads.size() == static_cast<size_t>(opens + previews + 2 * f.filled));
        if (opens)
            OA_CHECK(f.events.back() == "open");
        std::string stem;
        for (const auto& change : patch)
            if (change.buffer == save_click_temporary)
                stem += static_cast<char>(change.value);
        OA_CHECK(f.copied == stem);
        for (const auto& call : sequence) {
            if (call.called == save_click_calls_erase)
                OA_CHECK(f.erased == "SavedGames\\Harbor.tak");
            if (call.called == save_click_calls_refresh)
                OA_CHECK(f.filled == 1);
            if (call.called == save_click_calls_message)
                OA_CHECK(
                    f.message ==
                    (c.edit_length ? "ENTER_VALID_FILENAME" : "YOU_MUST_ENTER_A_GAME_NAME")
                );
            if (call.called == save_click_calls_ensure)
                OA_CHECK(f.folder == "SavedGames");
            if (call.called == save_click_calls_copy &&
                call.arguments[1].buffer == save_click_buffer)
                OA_CHECK(f.checked == f.proposed.substr(0, call.arguments[2].offset - 1));
            if (call.called == save_click_calls_write)
                OA_CHECK(f.saved == "SavedGames\\Fleet.tak");
            if (call.called == save_click_calls_set_edit)
                OA_CHECK(f.edit.text.length == call.arguments[3].offset && f.list_queries == 4);
        }
        if (sequence.empty())
            OA_CHECK(
                f.filled == 0 && f.events.empty() && f.erased.empty() && f.message.empty() &&
                f.saved.empty()
            );
    }
}
} // namespace

int main() {
    check_dialogs();
    check_find();
    check_battle();
    check_information();
    check_host_boxes();
    check_settings();
    check_chooser();
    check_summary();
    check_radar();
    check_clicks();
    return oa::test::check_exit_status();
}
