// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Dialog routines: message boxes, the watch prompt, game information, option
// clicks, the load screen, and opening a saved game.

#include "oa/kingdoms/ui/frontend.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <new>

// clang-format off
namespace {
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/ui/frontend/tests/cases/dialogs_test.txt"};
} // namespace

enum BuildLoadBuffer : int8_t { build_load_screen, build_load_lock, build_load_bar, build_load_animated };

struct BuildLoadCase {
    const char* name{};
    oa::test::Ref screen_ref{};
    uint32_t bar_limit{};
    int32_t animated_left{};
    int32_t animated_top{};
    oa::test::Ref result{};
    /// Index into build_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into build_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BuildLoadCalled : uint8_t { build_load_calls_open_screen, build_load_calls_reset_movie, build_load_calls_text_begin, build_load_calls_text_bind, build_load_calls_seal, build_load_calls_find, build_load_calls_text_pop, build_load_calls_hide, build_load_calls_finish, build_load_calls_overflow, build_load_calls_grow, build_load_calls_append, build_load_calls_flag, build_load_calls_release, build_load_calls_set_progress, build_load_calls_place, build_load_calls_open_movie, build_load_calls_length };
using BuildLoadCall = oa::test::Call<BuildLoadCalled, 5>;

inline const auto& build_load_cases = reference_file.cases<BuildLoadCase, 4>("build_load");
inline const auto& build_load_changes = reference_file.changes<14>("build_load");
inline const auto& build_load_calls = reference_file.calls<BuildLoadCalled, 5, 389>("build_load");


enum ConstructMessageBoxBuffer : int8_t { construct_message_box_box, construct_message_box_text };

struct ConstructMessageBoxCase {
    const char* name{};
    oa::test::Ref box_ref{};
    oa::test::Ref text_ref{};
    int32_t kind{};
    int32_t callback{};
    oa::test::Ref result{};
    /// Index into construct_message_box_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into construct_message_box_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ConstructMessageBoxCalled : uint8_t { construct_message_box_calls_prepare, construct_message_box_calls_fill };
using ConstructMessageBoxCall = oa::test::Call<ConstructMessageBoxCalled, 4>;

inline const auto& construct_message_box_cases = reference_file.cases<ConstructMessageBoxCase, 2>("construct_message_box");
inline const auto& construct_message_box_changes = reference_file.changes<18>("construct_message_box");
inline const auto& construct_message_box_calls = reference_file.calls<ConstructMessageBoxCalled, 4, 4>("construct_message_box");


enum CloseGameInformationBuffer : int8_t { close_game_information_box, close_game_information_query, close_game_information_match };

struct CloseGameInformationCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref box_query{};
    uint8_t box_clear_pause{};
    uint16_t match_pause{};
    oa::test::Ref match_slot{};
    uint8_t info_open{};
    bool info_open_written{};
    uint8_t info_open_after{};
    /// Index into close_game_information_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into close_game_information_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CloseGameInformationCalled : uint8_t { close_game_information_calls_release, close_game_information_calls_free, close_game_information_calls_tear_down };

inline const auto& close_game_information_cases = reference_file.cases<CloseGameInformationCase, 2>("close_game_information");
inline const auto& close_game_information_changes = reference_file.changes<7>("close_game_information");
inline const auto& close_game_information_calls = reference_file.calls<CloseGameInformationCalled, 1, 4>("close_game_information");


enum ApplyInterfaceBuffer : int8_t { apply_interface_menu, apply_interface_event, apply_interface_widget, apply_interface_settings, apply_interface_slider, apply_interface_caption, apply_interface_caption_table, apply_interface_menu_table, apply_interface_settings_table, apply_interface_off_label };

struct ApplyInterfaceCase {
    const char* name{};
    oa::test::Ref menu_ref{};
    oa::test::Ref event_ref{};
    oa::test::Ref menu_methods{};
    oa::test::Ref menu_settings{};
    oa::test::Ref menu_speed_slider{};
    oa::test::Ref menu_scroll_slider{};
    oa::test::Ref menu_delay_slider{};
    oa::test::Ref menu_lines_slider{};
    oa::test::Ref menu_speed_caption{};
    oa::test::Ref menu_scroll_caption{};
    oa::test::Ref menu_delay_caption{};
    oa::test::Ref menu_lines_caption{};
    oa::test::Ref event_widget{};
    oa::test::Ref settings_methods{};
    uint8_t settings_show_chat{};
    uint8_t settings_use_interface{};
    int32_t settings_text_delay{};
    int32_t settings_text_lines{};
    int32_t settings_scroll{};
    int32_t settings_speed{};
    int32_t slider_index{};
    oa::test::Ref caption_methods{};
    /// Index into apply_interface_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into apply_interface_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ApplyInterfaceCalled : uint8_t { apply_interface_calls_named, apply_interface_calls_send_speed, apply_interface_calls_lookup, apply_interface_calls_caption, apply_interface_calls_restore, apply_interface_calls_refresh };
using ApplyInterfaceCall = oa::test::Call<ApplyInterfaceCalled, 3>;

inline const auto& apply_interface_cases = reference_file.cases<ApplyInterfaceCase, 12>("apply_interface");
inline const auto& apply_interface_changes = reference_file.changes<7>("apply_interface");
inline const auto& apply_interface_calls = reference_file.calls<ApplyInterfaceCalled, 3, 66>("apply_interface");


enum CloseLoadScreenBuffer : int8_t { close_load_screen_screen, close_load_screen_upper_line, close_load_screen_lower_line };

struct CloseLoadScreenCase {
    const char* name{};
    oa::test::Ref screen_ref{};
    oa::test::Ref screen_lower{};
    uint32_t screen_lower_length{};
    uint32_t screen_lower_capacity{};
    oa::test::Ref screen_upper{};
    uint32_t screen_upper_length{};
    uint32_t screen_upper_capacity{};
    /// Index into close_load_screen_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into close_load_screen_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CloseLoadScreenCalled : uint8_t { close_load_screen_calls_show, close_load_screen_calls_close_movie, close_load_screen_calls_free, close_load_screen_calls_buttons };

inline const auto& close_load_screen_cases = reference_file.cases<CloseLoadScreenCase, 3>("close_load_screen");
inline const auto& close_load_screen_changes = reference_file.changes<28>("close_load_screen");
inline const auto& close_load_screen_calls = reference_file.calls<CloseLoadScreenCalled, 1, 12>("close_load_screen");


enum CloseMessageBoxBuffer : int8_t { close_message_box_box, close_message_box_owned, close_message_box_lock, close_message_box_match };

struct CloseMessageBoxCase {
    const char* name{};
    oa::test::Ref box_ref{};
    uint8_t box_keep_draw{};
    oa::test::Ref box_owned{};
    int32_t match_phase{};
    oa::test::Ref match_slot{};
    /// Index into close_message_box_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into close_message_box_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CloseMessageBoxCalled : uint8_t { close_message_box_calls_begin, close_message_box_calls_bind, close_message_box_calls_clear_draw, close_message_box_calls_set_draw, close_message_box_calls_release, close_message_box_calls_free, close_message_box_calls_find_window, close_message_box_calls_hide, close_message_box_calls_pop, close_message_box_calls_tear_down };

inline const auto& close_message_box_cases = reference_file.cases<CloseMessageBoxCase, 3>("close_message_box");
inline const auto& close_message_box_changes = reference_file.changes<9>("close_message_box");
inline const auto& close_message_box_calls = reference_file.calls<CloseMessageBoxCalled, 2, 34>("close_message_box");


enum MessageBoxResultBuffer : int8_t { message_box_result_box, message_box_result_event, message_box_result_ok_button, message_box_result_cancel_button, message_box_result_yes_button, message_box_result_no_button, message_box_result_ok_label, message_box_result_cancel_label, message_box_result_yes_label, message_box_result_no_label };

struct MessageBoxResultCase {
    const char* name{};
    oa::test::Ref box_ref{};
    oa::test::Ref event_ref{};
    uint8_t box_close{};
    uint32_t box_callback{};
    uint32_t event_code{};
    uint32_t result{};
    /// Index into message_box_result_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into message_box_result_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MessageBoxResultCalled : uint8_t { message_box_result_calls_take_key, message_box_result_calls_find, message_box_result_calls_lookup, message_box_result_calls_answer };
using MessageBoxResultCall = oa::test::Call<MessageBoxResultCalled, 3>;

inline const auto& message_box_result_cases = reference_file.cases<MessageBoxResultCase, 16>("message_box_result");
inline const auto& message_box_result_changes = reference_file.changes<12>("message_box_result");
inline const auto& message_box_result_calls = reference_file.calls<MessageBoxResultCalled, 3, 147>("message_box_result");


enum PresentMovieFrameBuffer : int8_t { present_movie_frame_screen };

struct PresentMovieFrameCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t screen_frames{};
    uint32_t result{};
    /// Index into present_movie_frame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PresentMovieFrameCalled : uint8_t { present_movie_frame_calls_step_screen, present_movie_frame_calls_step_movie, present_movie_frame_calls_percent, present_movie_frame_calls_show };
using PresentMovieFrameCall = oa::test::Call<PresentMovieFrameCalled, 2>;

inline const auto& present_movie_frame_cases = reference_file.cases<PresentMovieFrameCase, 8>("present_movie_frame");
inline const auto& present_movie_frame_calls = reference_file.calls<PresentMovieFrameCalled, 2, 30>("present_movie_frame");




enum ApplyMusicBuffer : int8_t { apply_music_menu, apply_music_event, apply_music_slider, apply_music_settings, apply_music_caption, apply_music_caption_table, apply_music_menu_table, apply_music_settings_table };

struct ApplyMusicCase {
    const char* name{};
    oa::test::Ref menu_ref{};
    oa::test::Ref event_ref{};
    oa::test::Ref menu_methods{};
    oa::test::Ref menu_settings{};
    oa::test::Ref menu_caption{};
    /// Bit pattern.
    uint32_t menu_scale{};
    /// Bit pattern.
    uint32_t menu_divisor{};
    oa::test::Ref event_widget{};
    int32_t slider_index{};
    oa::test::Ref settings_methods{};
    uint8_t settings_music_on{};
    oa::test::Ref caption_methods{};
    /// Index into apply_music_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ApplyMusicCalled : uint8_t { apply_music_calls_named, apply_music_calls_send_enabled, apply_music_calls_send_volume, apply_music_calls_caption, apply_music_calls_restore, apply_music_calls_refresh };
using ApplyMusicCall = oa::test::Call<ApplyMusicCalled, 2>;

inline const auto& apply_music_cases = reference_file.cases<ApplyMusicCase, 5>("apply_music");
inline const auto& apply_music_calls = reference_file.calls<ApplyMusicCalled, 2, 21>("apply_music");


enum SwitchPageBuffer : int8_t { switch_page_box, switch_page_event, switch_page_widget, switch_page_slots, switch_page_old_page, switch_page_created };

struct SwitchPageCase {
    const char* name{};
    oa::test::Ref box_ref{};
    oa::test::Ref event_ref{};
    uint8_t box_close{};
    oa::test::Ref box_page{};
    oa::test::Ref event_widget{};
    oa::test::Ref widget_methods{};
    uint8_t old_page_close{};
    /// Index into switch_page_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into switch_page_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SwitchPageCalled : uint8_t { switch_page_calls_named, switch_page_calls_alloc, switch_page_calls_briefing, switch_page_calls_settings, switch_page_calls_keys, switch_page_calls_radio };
using SwitchPageCall = oa::test::Call<SwitchPageCalled, 2>;

inline const auto& switch_page_cases = reference_file.cases<SwitchPageCase, 6>("switch_page");
inline const auto& switch_page_changes = reference_file.changes<8>("switch_page");
inline const auto& switch_page_calls = reference_file.calls<SwitchPageCalled, 2, 26>("switch_page");


enum ShowPlaceholdersBuffer : int8_t { show_placeholders_version_fmt, show_placeholders_map_fmt, show_placeholders_fantasy, show_placeholders_box };

struct ShowPlaceholdersCase {
    const char* name{};
    /// Index into show_placeholders_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ShowPlaceholdersCalled : uint8_t { show_placeholders_calls_lookup, show_placeholders_calls_alloc, show_placeholders_calls_construct };
using ShowPlaceholdersCall = oa::test::Call<ShowPlaceholdersCalled, 4>;

inline const auto& show_placeholders_cases = reference_file.cases<ShowPlaceholdersCase, 2>("show_placeholders");
inline const auto& show_placeholders_calls = reference_file.calls<ShowPlaceholdersCalled, 4, 22>("show_placeholders");


enum FillProgressBuffer : int8_t { fill_progress_screen, fill_progress_game, fill_progress_details, fill_progress_percent_widget, fill_progress_table };

struct FillProgressCase {
    const char* name{};
    oa::test::Ref screen_ref{};
    uint32_t game_mission{};
    uint32_t game_present{};
    uint8_t game_status{};
    oa::test::Ref game_info{};
    uint8_t game_progress{};
    uint8_t details_mark{};
    oa::test::Ref percent_widget_methods{};
    oa::test::Ref match_slot{};
    /// Index into fill_progress_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fill_progress_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FillProgressCalled : uint8_t { fill_progress_calls_kind, fill_progress_calls_find, fill_progress_calls_overflow, fill_progress_calls_grow, fill_progress_calls_append, fill_progress_calls_flag, fill_progress_calls_release, fill_progress_calls_caption, fill_progress_calls_assign };
using FillProgressCall = oa::test::Call<FillProgressCalled, 3>;

inline const auto& fill_progress_cases = reference_file.cases<FillProgressCase, 5>("fill_progress");
inline const auto& fill_progress_changes = reference_file.changes<1>("fill_progress");
inline const auto& fill_progress_calls = reference_file.calls<FillProgressCalled, 3, 16>("fill_progress");


enum SendRejectBuffer : int8_t { send_reject_box, send_reject_event, send_reject_widget };

struct SendRejectCase {
    const char* name{};
    oa::test::Ref box_ref{};
    oa::test::Ref event_ref{};
    uint8_t box_close{};
    uint32_t box_selected{};
    oa::test::Ref event_widget{};
    /// Index into send_reject_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into send_reject_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SendRejectCalled : uint8_t { send_reject_calls_named, send_reject_calls_send };
using SendRejectCall = oa::test::Call<SendRejectCalled, 2>;

inline const auto& send_reject_cases = reference_file.cases<SendRejectCase, 2>("send_reject");
inline const auto& send_reject_changes = reference_file.changes<1>("send_reject");
inline const auto& send_reject_calls = reference_file.calls<SendRejectCalled, 2, 3>("send_reject");


enum OpenSavedBuffer : int8_t { open_saved_screen, open_saved_game, open_saved_source, open_saved_slot, open_saved_read_name, open_saved_composed, open_saved_lock, open_saved_menu_store, open_saved_box_store, open_saved_notice_text, open_saved_options, open_saved_rules, open_saved_mission, open_saved_book, open_saved_book_title, open_saved_campaign };

struct OpenSavedCase {
    const char* name{};
    oa::test::Ref screen_ref{};
    oa::test::Ref screen_name_source{};
    oa::test::Ref screen_name_slot{};
    int32_t game_phase{};
    uint32_t game_script{};
    uint16_t game_link{};
    oa::test::Ref options_rules{};
    oa::test::Ref book_name{};
    oa::test::Ref match_slot{};
    oa::test::Ref preferences{};
    uint32_t result{};
    /// Index into open_saved_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_saved_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OpenSavedCalled : uint8_t { open_saved_calls_text_begin, open_saved_calls_text_bind, open_saved_calls_text_pop, open_saved_calls_read_name, open_saved_calls_compose, open_saved_calls_load_script, open_saved_calls_note, open_saved_calls_abandon, open_saved_calls_report, open_saved_calls_alloc, open_saved_calls_open_screen, open_saved_calls_choose, open_saved_calls_lookup, open_saved_calls_construct, open_saved_calls_section, open_saved_calls_kind, open_saved_calls_iron, open_saved_calls_key, open_saved_calls_number, open_saved_calls_text, open_saved_calls_exists, open_saved_calls_max_units, open_saved_calls_find, open_saved_calls_cast, open_saved_calls_close_battle, open_saved_calls_prepare, open_saved_calls_campaign, open_saved_calls_ready, open_saved_calls_files, open_saved_calls_book, open_saved_calls_select_book, open_saved_calls_drop_script, open_saved_calls_release };
using OpenSavedCall = oa::test::Call<OpenSavedCalled, 5>;

inline const auto& open_saved_cases = reference_file.cases<OpenSavedCase, 7>("open_saved");
inline const auto& open_saved_changes = reference_file.changes<90>("open_saved");
inline const auto& open_saved_calls = reference_file.calls<OpenSavedCalled, 5, 171>("open_saved");


enum ApplySoundBuffer : int8_t { apply_sound_menu, apply_sound_event, apply_sound_widget, apply_sound_slider, apply_sound_settings, apply_sound_caption, apply_sound_caption_table, apply_sound_menu_table, apply_sound_settings_table };

struct ApplySoundCase {
    const char* name{};
    oa::test::Ref menu_ref{};
    oa::test::Ref event_ref{};
    oa::test::Ref menu_methods{};
    oa::test::Ref menu_settings{};
    oa::test::Ref menu_volume{};
    oa::test::Ref menu_caption{};
    /// Bit pattern.
    uint32_t menu_scale{};
    /// Bit pattern.
    uint32_t menu_divisor{};
    oa::test::Ref event_widget{};
    int32_t slider_index{};
    oa::test::Ref settings_methods{};
    uint8_t settings_sound_on{};
    uint8_t settings_unit_sounds{};
    oa::test::Ref caption_methods{};
    /// Index into apply_sound_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into apply_sound_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ApplySoundCalled : uint8_t { apply_sound_calls_named, apply_sound_calls_send_volume, apply_sound_calls_caption, apply_sound_calls_restore, apply_sound_calls_refresh };
using ApplySoundCall = oa::test::Call<ApplySoundCalled, 2>;

inline const auto& apply_sound_cases = reference_file.cases<ApplySoundCase, 7>("apply_sound");
inline const auto& apply_sound_changes = reference_file.changes<4>("apply_sound");
inline const auto& apply_sound_calls = reference_file.calls<ApplySoundCalled, 2, 27>("apply_sound");


enum SetStatusBuffer : int8_t { set_status_screen, set_status_percent_widget, set_status_caption_table, set_status_label, set_status_game, set_status_waiting };

struct SetStatusCase {
    const char* name{};
    oa::test::Ref screen_ref{};
    oa::test::Ref percent_widget_methods{};
    oa::test::Ref match_slot{};
    /// Index into set_status_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SetStatusCalled : uint8_t { set_status_calls_find, set_status_calls_percent, set_status_calls_flag, set_status_calls_fill, set_status_calls_caption, set_status_calls_kind, set_status_calls_waiting_name, set_status_calls_lookup };
using SetStatusCall = oa::test::Call<SetStatusCalled, 3>;

inline const auto& set_status_cases = reference_file.cases<SetStatusCase, 3>("set_status");
inline const auto& set_status_calls = reference_file.calls<SetStatusCalled, 3, 32>("set_status");


enum ConstructWatchGameBuffer : int8_t { construct_watch_game_box, construct_watch_game_label };

struct ConstructWatchGameCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t mode{};
    uint8_t watch_open{};
    oa::test::Ref result{};
    bool watch_open_written{};
    uint8_t watch_open_after{};
    /// Index into construct_watch_game_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into construct_watch_game_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ConstructWatchGameCalled : uint8_t { construct_watch_game_calls_prepare, construct_watch_game_calls_lookup, construct_watch_game_calls_fill };
using ConstructWatchGameCall = oa::test::Call<ConstructWatchGameCalled, 4>;

inline const auto& construct_watch_game_cases = reference_file.cases<ConstructWatchGameCase, 2>("construct_watch_game");
inline const auto& construct_watch_game_changes = reference_file.changes<6>("construct_watch_game");
inline const auto& construct_watch_game_calls = reference_file.calls<ConstructWatchGameCalled, 4, 6>("construct_watch_game");


// clang-format on

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::frontend;

constexpr int k_hit_cap = 256;
constexpr int k_hit_text = 1024;
constexpr int k_control_cap = 16;
constexpr oa_ref32 k_event_ref = 1;
constexpr oa_ref32 k_old_page = 2;

/// The byte in front of the characters is the share count the line release reads.
struct SharePrefix {
    uint8_t share = 0;
    char text[8]{};
};

static_assert(offsetof(SharePrefix, text) == 1, "the share byte sits in front of the text");

struct Hit {
    const char* hook = nullptr;
    int64_t n[5]{};
    int argc = 0;
    char text[k_hit_text]{};
};

Hit g_hits[k_hit_cap];
Hit g_dummy;
int g_hit_count = 0;

const char* g_map_format = "%s";
char g_ok[8] = "O";
char g_cancel[8] = "C";
char g_yes[8] = "Y";
char g_no[8] = "N";
char g_unit_label[80]{};
const char* g_match = "";
const char* g_mission_text = "";
int g_class = 0;
int g_take = 0;
int g_kind = 0;
int g_percent = 0;
int g_exists = 0;
int g_has_key = 0;
int g_script = 0;
int g_files = 0;
const char* g_campaign_text = "";
bool g_load_map_on = false;
bool g_percent_on = false;
const char* g_map_label = nullptr;
int g_window = 0;
bool g_buttons = false;
bool g_null_yes = false;
bool g_return_rows = false;
bool g_load_text_on = false;
bool g_multi_on = false;
bool g_battle = false;
KingdomsProgress* g_bar = nullptr;
int g_bar_once = 0;

KingdomsWindow g_names[9]{};
KingdomsWindow g_perc[8]{};
KingdomsProgress g_progs[8]{};
KingdomsWindow g_button{};
KingdomsWindow g_load_text{};
KingdomsWindow g_percent_widget{};
KingdomsWindow g_load_map{};
KingdomsWindow g_multi{};
KingdomsWindow g_window_widget{};
KingdomsWindow g_battle_widget{};
KingdomsWindow g_click{};
KingdomsWindow* g_controls[k_control_cap]{};
messages::InterfaceSettings* g_interface = nullptr;
messages::MusicSettings* g_music = nullptr;
messages::SoundSettings* g_sound = nullptr;
SharePrefix* g_string_at[4]{};
uint8_t g_mark = 0;
bool g_row_percent = false;
KingdomsWindow* g_animated = nullptr;
KingdomsMoviePlayer* g_movie = nullptr;
int g_movie_length = 0;
int g_open_movie = 0;
const OpenSavedCase* g_saved = nullptr;
uint32_t g_saved_call = 0;
bool g_short_label = false;
screens::HelpPrefix* g_briefing = nullptr;
InformationPage* g_details = nullptr;
// Blocks the owner store gives for boxes, menus, dialogues and pages. The
// string blocks keep their own small references (1 to 3).
constexpr oa_ref32 k_first_block = 0x1000;
std::map<oa_ref32, std::unique_ptr<uint8_t[]>> g_blocks;
oa_ref32 g_next_block = k_first_block;
KingdomsMesgBox* g_watch_box = nullptr;
oa_ref32 g_calls_at_begin = 0;
bool g_saw_begin = false;
const char* g_waiting = nullptr;
TextLock g_lock{};
BookRef g_book{};
int g_source = 0;
int g_slot = 0;

void copy_hit(char* dest, int room, const char* text) {
    if (text == nullptr) {
        dest[0] = '\0';
        return;
    }
    std::snprintf(dest, static_cast<size_t>(room), "%s", text);
}

Hit& note(const char* hook) {
    if (g_hit_count >= k_hit_cap)
        return g_dummy;
    Hit& hit = g_hits[g_hit_count++];
    hit = Hit{};
    hit.hook = hook;
    return hit;
}

void clear_log() {
    g_hit_count = 0;
    g_map_format = "%s";

    g_dummy = Hit{};
    g_match = "";
    g_mission_text = "";
    g_class = 0;
    g_take = 0;
    g_kind = 0;
    g_percent = 0;
    g_exists = 0;
    g_has_key = 0;
    g_script = 0;
    g_files = 0;
    g_campaign_text = "";
    g_load_map_on = false;
    g_percent_on = false;
    g_map_label = nullptr;
    g_window = 0;
    g_buttons = false;
    g_null_yes = false;
    g_return_rows = false;
    g_load_text_on = false;
    g_multi_on = false;
    g_battle = false;
    g_bar = nullptr;
    g_bar_once = 0;
    g_interface = nullptr;
    g_music = nullptr;
    g_sound = nullptr;

    g_watch_box = nullptr;
    g_calls_at_begin = 0;
    g_saw_begin = false;
    g_waiting = nullptr;
    for (KingdomsWindow*& slot : g_controls)
        slot = nullptr;
    g_mark = 1;
    g_row_percent = false;
    g_animated = nullptr;
    g_movie = nullptr;
    g_movie_length = 0;
    g_open_movie = 0;
    g_saved = nullptr;
    g_saved_call = 0;
    g_short_label = false;
    for (auto& slot : g_string_at)
        slot = nullptr;
    copy_hit(g_ok, static_cast<int>(sizeof g_ok), "O");
    copy_hit(g_cancel, static_cast<int>(sizeof g_cancel), "C");
    copy_hit(g_yes, static_cast<int>(sizeof g_yes), "Y");
    copy_hit(g_no, static_cast<int>(sizeof g_no), "N");
    for (KingdomsWindow& widget : g_names)
        widget = KingdomsWindow{};
    for (KingdomsWindow& widget : g_perc)
        widget = KingdomsWindow{};
    for (KingdomsProgress& widget : g_progs)
        widget = KingdomsProgress{};
    g_button = KingdomsWindow{};
    g_load_text = KingdomsWindow{};
    g_percent_widget = KingdomsWindow{};
    g_load_map = KingdomsWindow{};
    g_multi = KingdomsWindow{};
    g_window_widget = KingdomsWindow{};
    g_battle_widget = KingdomsWindow{};
    g_click = KingdomsWindow{};
    g_book.name = "";
}

int count_hook(const char* hook) {
    int count = 0;
    for (int i = 0; i < g_hit_count; ++i)
        if (std::strcmp(g_hits[i].hook, hook) == 0)
            ++count;
    return count;
}

const Hit* nth_hook(const char* hook, int index) {
    for (int i = 0; i < g_hit_count; ++i) {
        if (std::strcmp(g_hits[i].hook, hook) != 0)
            continue;
        if (index == 0)
            return &g_hits[i];
        --index;
    }
    return nullptr;
}

bool same(const char* left, const char* right) {
    if (left == nullptr || right == nullptr)
        return left == right;
    return std::strcmp(left, right) == 0;
}

// The method word is the three stored bytes, lowest first. A missing middle byte stayed 0.
template <class Change>
oa_ref32 calls_word(const Change* changes, uint32_t first) {
    const Change& low = changes[first];
    const Change& mid = changes[first + 1];
    const Change& high = changes[first + 2];
    OA_CHECK(low.offset == 0);
    OA_CHECK(mid.offset == 1);
    OA_CHECK(high.offset == 2);
    return static_cast<oa_ref32>(low.value) | (static_cast<oa_ref32>(mid.value) << 8) |
           (static_cast<oa_ref32>(high.value) << 16);
}

oa_ref32 menu_calls(const OpenSavedCase& item) {
    oa_ref32 word = 0;
    bool low = false;
    bool high = false;
    for (uint32_t i = 0; i < item.change_count; ++i) {
        const oa::test::Change& change = open_saved_changes[item.first_change + i];
        if (change.buffer != open_saved_menu_store)
            continue;
        if (change.offset == 0) {
            word |= change.value;
            low = true;
        } else if (change.offset == 1) {
            word |= static_cast<oa_ref32>(change.value) << 8;
        } else if (change.offset == 2) {
            word |= static_cast<oa_ref32>(change.value) << 16;
            high = true;
        }
    }
    OA_CHECK(low);
    OA_CHECK(high);
    return word;
}

template <typename Call, typename Kind>
int recorded(const Call* calls, uint32_t first, uint32_t count, Kind kind) {
    int found = 0;
    for (uint32_t i = 0; i < count; ++i)
        if (calls[first + i].called == kind)
            ++found;
    return found;
}

template <typename Call>
void expect_plains(const char* hook, int nth, const Call& call, int first_arg) {
    const Hit* hit = nth_hook(hook, nth);
    OA_CHECK(hit != nullptr);
    if (hit == nullptr)
        return;
    int slot = 0;
    for (int i = first_arg; i < call.argument_count; ++i) {
        if (call.arguments[i].buffer != -1)
            continue;
        OA_CHECK(slot < hit->argc);
        if (slot < hit->argc)
            OA_CHECK(hit->n[slot] == call.arguments[i].offset);
        ++slot;
    }
}

int row_index(const char* name) {
    const char* digit = name;
    while (*digit != '\0' && (*digit < '0' || *digit > '9'))
        ++digit;
    if (*digit == '\0')
        return -1;
    int value = 0;
    while (*digit >= '0' && *digit <= '9') {
        value = value * 10 + (*digit - '0');
        ++digit;
    }
    return value;
}

KingdomsWindow& h_control(void*, oa_ref32 ref) {
    if (ref < static_cast<oa_ref32>(k_control_cap) && g_controls[ref] != nullptr)
        return *g_controls[ref];
    return g_click;
}

messages::InterfaceSettings& h_interface_of(void*, oa_ref32) {
    return *g_interface;
}

messages::MusicSettings& h_music_of(void*, oa_ref32) {
    return *g_music;
}

messages::SoundSettings& h_sound_of(void*, oa_ref32) {
    return *g_sound;
}

oa_ref32 h_allocate(void*, uint32_t bytes) {
    Hit& hit = note("alloc");
    hit.n[0] = bytes;
    hit.argc = 1;
    const oa_ref32 block = g_next_block++;
    g_blocks[block] = std::make_unique<uint8_t[]>(bytes);
    return block;
}

void release_block(oa_ref32 block) {
    OA_CHECK(g_blocks.erase(block) == 1);
}

void release_block_at(const void* bytes) {
    for (auto at = g_blocks.begin(); at != g_blocks.end(); ++at) {
        if (at->second.get() == bytes) {
            g_blocks.erase(at);
            return;
        }
    }
    OA_CHECK(bytes == nullptr);
}

template <class Record>
Record* block_as(oa_ref32 block) {
    const auto at = g_blocks.find(block);
    OA_CHECK(at != g_blocks.end());
    return at == g_blocks.end() ? nullptr : reinterpret_cast<Record*>(at->second.get());
}

uint8_t* h_string_bytes(void*, oa_ref32 block) {
    if (block >= k_first_block)
        return block_as<uint8_t>(block);
    OA_CHECK(block > 0 && block < 4 && g_string_at[block] != nullptr);
    return &g_string_at[block]->share;
}

void h_string_release(void*, oa_ref32 block) {
    if (block >= k_first_block) {
        release_block(block);
        return;
    }
    OA_CHECK(block > 0 && block < 4 && g_string_at[block] != nullptr);
    delete g_string_at[block];
    g_string_at[block] = nullptr;
}

void release_pages() {
    release_block_at(g_briefing);
    release_block_at(g_details);
    g_briefing = nullptr;
    g_details = nullptr;
}

void h_prepare(void*, KingdomsMesgBox*, int32_t a, int32_t b, int32_t c) {
    Hit& hit = note("prepare");
    hit.n[0] = a;
    hit.n[1] = b;
    hit.n[2] = c;
    hit.argc = 3;
}

void h_fill(
    void*, KingdomsMesgBox* box, const char* text, int32_t kind, void (*on_result)(int32_t)
) {
    OA_CHECK(box != nullptr);
    if (box != nullptr) {
        OA_CHECK(box->answer == 0);
        box->answer = on_result != nullptr ? 1u : 0u;
    }
    Hit& hit = note("fill");
    hit.n[0] = kind;
    hit.n[1] = on_result != nullptr ? 1 : 0;
    hit.argc = 2;
    copy_hit(hit.text, k_hit_text, text);
}

void h_tear(void*, void*) {
    note("tear");
}

void h_open_screen(void*, void*, const char* file, int32_t flag) {
    Hit& hit = note("open screen");
    hit.n[0] = flag;
    hit.argc = 1;
    copy_hit(hit.text, k_hit_text, file);
}

void h_destroy(void*, void*) {
    note("destroy");
}

void h_discard_window(void*, KingdomsWindow*, int32_t) {
    note("discard window");
}

uint8_t h_take(void*, KingdomsMesgBox*, const messages::ControlClick*) {
    note("take");
    return static_cast<uint8_t>(g_take);
}

KingdomsWindow* h_find(void*, void*, const char* name, const char*) {
    Hit& hit = note("find");
    copy_hit(hit.text, k_hit_text, name);
    if (name == nullptr)
        return nullptr;
    if (same(name, "MainProgress")) {
        if (g_bar != nullptr && g_bar_once == 0) {
            g_bar_once = 1;
            return &g_bar->window;
        }
        return nullptr;
    }
    if (same(name, "AnimatedControl"))
        return g_animated;
    if (g_row_percent && same(name, "PlayerPercent0"))
        return &g_perc[0];
    if (g_return_rows && std::strncmp(name, "Player", 6) == 0) {
        const int row = row_index(name);
        if (row < 0 || row > 8)
            return nullptr;
        if (std::strncmp(name, "PlayerName", 10) == 0)
            return &g_names[row];
        if (row >= 8)
            return nullptr;
        if (std::strncmp(name, "PlayerPercent", 13) == 0)
            return &g_perc[row];
        if (std::strncmp(name, "PlayerProgress", 14) == 0)
            return &g_progs[row].window;
    }
    if (g_load_text_on && same(name, "LoadText"))
        return &g_load_text;
    if (g_percent_on && same(name, "Percent"))
        return &g_percent_widget;
    if (g_load_map_on && same(name, "LoadMap"))
        return &g_load_map;
    if (g_multi_on && same(name, "Multiplayer"))
        return &g_multi;
    if (g_buttons) {
        if (same(name, "Yes"))
            return g_null_yes ? nullptr : &g_button;
        if (same(name, "Ok") || same(name, "Cancel") || same(name, "No"))
            return &g_button;
    }
    return nullptr;
}

uint8_t h_named(void*, KingdomsWindow*, const char* name) {
    Hit& hit = note("named");
    copy_hit(hit.text, k_hit_text, name);
    return same(name, g_match) ? 1 : 0;
}

uint8_t h_class(void*, KingdomsWindow*, const char*) {
    note("class");
    return static_cast<uint8_t>(g_class);
}

KingdomsWindow* h_window(void*, const char* name, const char*) {
    Hit& hit = note("window");
    copy_hit(hit.text, k_hit_text, name);
    if (same(name, "OKCancel") && g_window == 1)
        return &g_window_widget;
    if (same(name, "YesNo") && g_window == 2)
        return &g_window_widget;
    if (same(name, "BattleMenu") && g_battle)
        return &g_battle_widget;
    return nullptr;
}

const char* h_lookup(void*, const char* key) {
    Hit& hit = note("lookup");
    copy_hit(hit.text, k_hit_text, key);
    if (same(key, "NOT_A_COMPATIBLE_VERSION"))
        return "%s:%i:%s:%i";
    if (same(key, "YOU_DO_NOT_HAVE_THIS_MAP"))
        return g_map_format;
    if (same(key, "INGRIDS_FANTASY_STRING"))
        return "Ingrid";
    if (same(key, "MESG_BOX_OK"))
        return g_ok;
    if (same(key, "MESG_BOX_CANCEL"))
        return g_cancel;
    if (same(key, "MESG_BOX_YES"))
        return g_yes;
    if (same(key, "MESG_BOX_NO"))
        return g_no;
    if (same(key, "IN-GAME_CHAT_OFF"))
        return "OFF";
    if (same(key, "SAVED_GAME_CURRUPT"))
        return "corrupt";
    if (same(key, "LOAD_TEXTURES"))
        return "Textures";
    if (same(key, "DOWNLOAD_MAP"))
        return "Download";
    if (g_short_label && (same(key, "LOAD_UNITLIST") || same(key, "UNIT_LIST_WAIT")))
        return "Label";
    if (same(key, "LOAD_UNITLIST"))
        return g_unit_label;
    if (same(key, "DO_YOU_WANT_TO_WATCH_GAME"))
        return "Watch the game";
    if (same(key, "WATCH_MODE"))
        return "Watch mode";
    if (same(key, "NEED_EXPANSION_TO_PLAY"))
        return "expansion";
    if (same(key, "MAPLABEL"))
        return g_map_label != nullptr ? g_map_label : "";
    return key == nullptr ? "" : key;
}

void h_caption(void*, KingdomsWindow*, const char* text, int32_t flag) {
    Hit& hit = note("caption");
    hit.n[0] = flag;
    hit.argc = 1;
    copy_hit(hit.text, k_hit_text, text);
}

void h_progress(void*, KingdomsWindow*, int32_t value) {
    Hit& hit = note("progress");
    hit.n[0] = value;
    hit.argc = 1;
}

void h_place(void*, KingdomsWindow*, int32_t left, int32_t top, int32_t wide, int32_t high) {
    Hit& hit = note("place");
    hit.n[0] = left;
    hit.n[1] = top;
    hit.n[2] = wide;
    hit.n[3] = high;
    hit.argc = 4;
}

TextLock* h_text(void*) {
    note("begin");
    // The base box has taken over by the first text lock.
    if (g_watch_box != nullptr && !g_saw_begin) {
        g_calls_at_begin = g_watch_box->window.calls;
        g_saw_begin = true;
    }
    return &g_lock;
}

TextLock* h_bind(void*, TextLock* lock) {
    note("bind");
    return lock;
}

void h_pop(void*, TextLock*) {
    note("pop");
}

void h_clear(void*, TextLock*) {
    note("clear");
}

void h_set_draw(void*, TextLock*) {
    note("set");
}

void h_seal(void*, TextLock*) {
    note("seal");
}

void h_hide(void*) {
    note("hide");
}

void h_show(void*) {
    note("show");
}

void h_release_owned(void*, oa_ref32) {
    note("release");
}

void h_release_query(void*, oa_ref32) {
    note("query");
}

void h_buttons(void*, LoadScreen*) {
    note("buttons");
}

void h_reset_movie(void*, KingdomsMoviePlayer* movie) {
    g_movie = movie;
    note("reset movie");
}

int32_t
h_open_movie(void*, KingdomsMoviePlayer* movie, const char* path, int32_t left, int32_t top) {
    OA_CHECK(movie == g_movie);
    OA_CHECK(same(path, "Movies\\Gui\\Loadscreen.bik"));
    OA_CHECK(left == g_animated->left && top == g_animated->top);
    note("open movie");
    return g_open_movie;
}

int32_t h_movie_length(void*, KingdomsMoviePlayer* movie) {
    OA_CHECK(movie == g_movie);
    note("length");
    return g_movie_length;
}

void h_close_movie(void*, KingdomsMoviePlayer*) {
    note("close movie");
}

void h_step_screen(void*, LoadScreen*) {
    note("step screen");
}

void h_step_movie(void*, KingdomsMoviePlayer*) {
    note("step movie");
}

void h_show_frame(void*, KingdomsMoviePlayer*, int32_t frame) {
    Hit& hit = note("show frame");
    hit.n[0] = frame;
    hit.argc = 1;
}

int32_t h_load_percent(void*) {
    note("percent");
    return g_percent;
}

void h_finish(void*, int32_t value) {
    Hit& hit = note("finish");
    hit.n[0] = value;
    hit.argc = 1;
}

const char* h_map_key(void*) {
    return g_map_label != nullptr ? "MAPLABEL" : "MAP";
}

int32_t h_mission_kind(void*, uint32_t mission) {
    Hit& hit = note("kind");
    hit.n[0] = mission;
    hit.argc = 1;
    return g_kind;
}

const char* h_waiting(void*) {
    return g_waiting;
}

void h_send_reject(void*, uint32_t selected, int32_t code) {
    Hit& hit = note("send");
    hit.n[0] = selected;
    hit.n[1] = code;
    hit.argc = 2;
}

void h_send_speed(void*, messages::InterfaceSettings*, int32_t index, int32_t flag) {
    Hit& hit = note("send speed");
    hit.n[0] = index;
    hit.n[1] = flag;
    hit.argc = 2;
}

void h_music_enabled(void*, messages::MusicSettings*, int32_t enabled) {
    Hit& hit = note("music enabled");
    hit.n[0] = enabled;
    hit.argc = 1;
}

void h_music_volume(void*, messages::MusicSettings*, int32_t scaled) {
    Hit& hit = note("music volume");
    hit.n[0] = scaled;
    hit.argc = 1;
}

void h_sound_volume(void*, messages::SoundSettings*, int32_t scaled) {
    Hit& hit = note("sound volume");
    hit.n[0] = scaled;
    hit.argc = 1;
}

oa_ref32 h_briefing(void*, screens::HelpPrefix* page, GameInformation*) {
    note("briefing");
    release_block_at(g_briefing);
    g_briefing = page;
    g_controls[8] = &page->window;
    return 8;
}

oa_ref32 h_settings_page(void*, InformationPage* page, GameInformation*) {
    note("settings");
    release_block_at(g_details);
    g_details = page;
    g_controls[8] = &page->panel.window;
    return 8;
}

oa_ref32 h_keys(void*, InformationPage* page, GameInformation*) {
    note("keys");
    release_block_at(g_details);
    g_details = page;
    g_controls[8] = &page->panel.window;
    return 8;
}

const char* h_read_saved(void*, void*) {
    return "read";
}

const char* h_compose(void*, void*, const char*) {
    return "slot";
}

uint32_t h_load_script(void*, const char*) {
    note("load script");
    return static_cast<uint32_t>(g_script);
}

void h_release_script(void*, uint32_t) {
    note("release script");
}

int32_t h_open_section(void*, uint32_t, const char*) {
    note("section");
    return 1;
}

int32_t h_read_number(void*, uint32_t, const char*, int32_t fallback) {
    if (g_saved) {
        while (g_saved_call < g_saved->call_count) {
            const auto& call = open_saved_calls[g_saved->first_call + g_saved_call++];
            if (call.called == open_saved_calls_number) {
                OA_CHECK(call.arguments[2].offset == fallback);
                return static_cast<int32_t>(call.result.offset);
            }
        }
        OA_CHECK(false);
    }
    return fallback;
}

const char* h_read_text(void*, uint32_t, const char* key, int32_t) {
    if (same(key, "Mission"))
        return g_mission_text;
    if (same(key, "Campaign"))
        return g_campaign_text;
    return "";
}

int32_t h_has_key(void*, uint32_t, const char* key) {
    if (g_saved)
        return same(key, "maxunits");
    note("has key");
    return g_has_key;
}

void h_set_campaign(void*, uint32_t, const char*) {
    note("campaign");
}

int32_t h_mission_ready(void*, uint32_t) {
    return 1;
}

int32_t h_mission_exists(void*, uint32_t, const char* name) {
    Hit& hit = note("exists");
    copy_hit(hit.text, k_hit_text, name);
    return g_exists;
}

uint8_t h_count_files(void*) {
    return static_cast<uint8_t>(g_files);
}

uint8_t h_iron(void*) {
    return 0;
}

void h_prepare_campaign(void*) {
    note("prepare campaign");
}

BookRef* h_book(void*) {
    return &g_book;
}

void h_select_book(void*, const char* profile, const char*) {
    Hit& hit = note("select book");
    copy_hit(hit.text, k_hit_text, profile);
}

void h_max_units(void*, int32_t value) {
    note("max units").n[0] = value;
}

void h_close_battle(void*) {
    note("close battle");
}

void h_choose(void*, FrontMenu*) {
    note("choose");
}

void h_abandon(void*) {
    note("abandon");
}

void h_report(void*, int32_t value) {
    Hit& hit = note("report");
    hit.n[0] = value;
    hit.argc = 1;
}

void h_note(void*) {
    note("note");
}

void h_watch_answer(int32_t code) {
    Hit& hit = note("watch answer");
    hit.n[0] = code;
    hit.argc = 1;
}

void h_answer(int32_t code) {
    Hit& hit = note("answer");
    hit.n[0] = code;
    hit.argc = 1;
}

void h_invoke_answer(void*, oa_ref32, int32_t code) {
    Hit& hit = note("answer");
    hit.n[0] = code;
    hit.argc = 1;
}

void h_restore_interface(void*, messages::InterfaceSettings*) {
    note("restore interface");
}

void h_refresh_interface(void*, InterfaceMenu*) {
    note("refresh interface");
}

void h_restore_music(void*, messages::MusicSettings*) {
    note("restore music");
}

void h_refresh_music(void*, MusicMenu*) {
    note("refresh music");
}

void h_restore_sound(void*, messages::SoundSettings*) {
    note("restore sound");
}

void h_refresh_sound(void*, SoundMenu*) {
    note("refresh sound");
}

DialogHooks hooks() {
    DialogHooks bound;
    bound.control = h_control;
    bound.interface_of = h_interface_of;
    bound.music_of = h_music_of;
    bound.sound_of = h_sound_of;
    bound.strings.bytes = h_string_bytes;
    bound.strings.release = h_string_release;
    bound.strings.allocate = h_allocate;
    bound.message_calls = calls_word(construct_message_box_changes, 0);
    bound.watch_calls = calls_word(construct_watch_game_changes, 0);
    bound.info_calls = calls_word(close_game_information_changes, 0);
    bound.load_calls = calls_word(build_load_changes, 0);
    bound.front_calls = menu_calls(open_saved_cases[0]);
    bound.load_mark = [](void*, oa_ref32 ref) {
        OA_CHECK(ref == 31);
        return g_mark;
    };
    bound.prepare_box = h_prepare;
    bound.fill_box = h_fill;
    bound.tear_down = h_tear;
    bound.open_screen = h_open_screen;
    bound.destroy_node = h_destroy;
    bound.discard_window = h_discard_window;
    bound.forward_key = h_take;
    bound.find_widget = h_find;
    bound.widget_named = h_named;
    bound.widget_class = h_class;
    bound.find_window = h_window;
    bound.lookup = h_lookup;
    bound.set_caption = h_caption;
    bound.set_progress = h_progress;
    bound.place_bar = h_place;
    bound.text_object = h_text;
    bound.bind_text = h_bind;
    bound.pop_text = h_pop;
    bound.clear_draw = h_clear;
    bound.set_draw = h_set_draw;
    bound.seal_text = h_seal;
    bound.hide_cursor = h_hide;
    bound.show_cursor = h_show;
    bound.release_owned = h_release_owned;
    bound.release_query = h_release_query;
    bound.release_buttons = h_buttons;
    bound.reset_movie = h_reset_movie;
    bound.open_movie = h_open_movie;
    bound.movie_length = h_movie_length;
    bound.close_movie = h_close_movie;
    bound.step_screen = h_step_screen;
    bound.step_movie = h_step_movie;
    bound.show_frame = h_show_frame;
    bound.load_percent = h_load_percent;
    bound.finish_load_setup = h_finish;
    bound.map_key = h_map_key;
    bound.mission_kind = h_mission_kind;
    bound.waiting_name = h_waiting;
    bound.send_reject = h_send_reject;
    bound.send_speed = h_send_speed;

    bound.send_music_enabled = h_music_enabled;
    bound.send_music_volume = h_music_volume;
    bound.send_sound_volume = h_sound_volume;
    bound.restore_interface = h_restore_interface;
    bound.refresh_interface = h_refresh_interface;
    bound.restore_music = h_restore_music;
    bound.refresh_music = h_refresh_music;
    bound.restore_sound = h_restore_sound;
    bound.refresh_sound = h_refresh_sound;
    bound.open_briefing = h_briefing;
    bound.open_settings = h_settings_page;
    bound.open_keys = h_keys;
    bound.invoke_answer = h_invoke_answer;
    bound.read_saved_name = h_read_saved;
    bound.compose_saved_name = h_compose;
    bound.load_script = h_load_script;
    bound.release_script = h_release_script;
    bound.open_section = h_open_section;
    bound.read_number = h_read_number;
    bound.read_text = h_read_text;
    bound.has_key = h_has_key;
    bound.set_campaign = h_set_campaign;
    bound.mission_ready = h_mission_ready;
    bound.mission_exists = h_mission_exists;
    bound.count_campaign_files = h_count_files;
    bound.has_iron_plague = h_iron;
    bound.prepare_campaign = h_prepare_campaign;
    bound.current_book = h_book;
    bound.select_book = h_select_book;
    bound.apply_max_units = h_max_units;
    bound.close_battle_window = h_close_battle;
    bound.choose_skirmish = h_choose;
    bound.abandon_load = h_abandon;
    bound.report_load = h_report;
    bound.note_skirmish = h_note;
    bound.watch_answer = h_watch_answer;
    return bound;
}

std::unique_ptr<KingdomsGame> fresh_game() {
    return std::make_unique<KingdomsGame>();
}

void init_unit_label() {
    for (int i = 0; i < 70; ++i)
        g_unit_label[i] = 'U';
    g_unit_label[70] = '\0';
}

void check_construct() {
    for (const ConstructMessageBoxCase& item : construct_message_box_cases) {
        clear_log();
        KingdomsMesgBox box{};
        box.plain = 7;
        box.owned = 9;
        void (*callback)(int32_t) = item.callback == 0 ? nullptr : h_answer;
        KingdomsMesgBox* made = ui_construct_message_box(box, "line", item.kind, callback, hooks());
        OA_CHECK(made == &box);
        OA_CHECK(box.plain == 0);
        OA_CHECK(box.owned == 0);
        OA_CHECK(box.window.calls == calls_word(construct_message_box_changes, item.first_change));
        OA_CHECK(box.answer == (callback != nullptr ? 1u : 0u));
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const ConstructMessageBoxCall& call = construct_message_box_calls[item.first_call + i];
            if (call.called == construct_message_box_calls_prepare)
                expect_plains("prepare", 0, call, 1);
        }
        const Hit* fill = nth_hook("fill", 0);
        OA_CHECK(fill != nullptr);
        if (fill != nullptr) {
            OA_CHECK(fill->n[0] == item.kind);
            OA_CHECK(fill->n[1] == (callback != nullptr ? 1 : 0));
        }
    }
}

void check_close_message() {
    for (const CloseMessageBoxCase& item : close_message_box_cases) {
        clear_log();
        auto game = fresh_game();
        KingdomsMesgBox box{};
        box.keep_draw = item.box_keep_draw;
        if (item.box_owned.buffer != -1)
            box.owned = 1;
        game->match_phase = item.match_phase;
        ui_close_message_box(box, *game, hooks());
        OA_CHECK(box.window.calls == calls_word(close_message_box_changes, item.first_change));
        OA_CHECK(
            count_hook("clear") == recorded(
                                       close_message_box_calls,
                                       item.first_call,
                                       item.call_count,
                                       close_message_box_calls_clear_draw
                                   )
        );
        OA_CHECK(
            count_hook("set") == recorded(
                                     close_message_box_calls,
                                     item.first_call,
                                     item.call_count,
                                     close_message_box_calls_set_draw
                                 )
        );
        OA_CHECK(
            count_hook("hide") == recorded(
                                      close_message_box_calls,
                                      item.first_call,
                                      item.call_count,
                                      close_message_box_calls_hide
                                  )
        );
        OA_CHECK(
            count_hook("pop") == recorded(
                                     close_message_box_calls,
                                     item.first_call,
                                     item.call_count,
                                     close_message_box_calls_pop
                                 )
        );
        OA_CHECK(
            count_hook("tear") == recorded(
                                      close_message_box_calls,
                                      item.first_call,
                                      item.call_count,
                                      close_message_box_calls_tear_down
                                  )
        );
        OA_CHECK(
            count_hook("begin") == recorded(
                                       close_message_box_calls,
                                       item.first_call,
                                       item.call_count,
                                       close_message_box_calls_begin
                                   )
        );
        OA_CHECK(
            count_hook("release") == recorded(
                                         close_message_box_calls,
                                         item.first_call,
                                         item.call_count,
                                         close_message_box_calls_release
                                     )
        );
    }
    clear_log();
    auto game = fresh_game();
    game->match_phase = close_message_box_cases[0].match_phase;
    g_window = 1;
    KingdomsMesgBox box{};
    ui_close_message_box(box, *game, hooks());
    OA_CHECK(count_hook("hide") == 0);
    OA_CHECK(count_hook("window") == 2);
}

void check_message_result() {
    for (const MessageBoxResultCase& item : message_box_result_cases) {
        clear_log();
        g_buttons = true;
        g_null_yes = same(item.name, "yes missing");
        if (same(item.name, "wide cancel"))
            g_cancel[0] = 'c';
        if (same(item.name, "negative ok"))
            g_ok[0] = 'o';
        if (same(item.name, "first lower"))
            g_yes[0] = 'A';
        if (same(item.name, "last lower"))
            g_yes[0] = 'Z';
        if (same(item.name, "label stays lower"))
            copy_hit(g_yes, static_cast<int>(sizeof g_yes), "y");
        if (same(item.name, "no overwrites yes")) {
            copy_hit(g_ok, static_cast<int>(sizeof g_ok), "Y");
            copy_hit(g_cancel, static_cast<int>(sizeof g_cancel), "Y");
            copy_hit(g_yes, static_cast<int>(sizeof g_yes), "Y");
            copy_hit(g_no, static_cast<int>(sizeof g_no), "Y");
        }
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const MessageBoxResultCall& call = message_box_result_calls[item.first_call + i];
            if (call.called == message_box_result_calls_take_key && call.result.buffer == -1)
                g_take = static_cast<int>(call.result.offset);
        }
        KingdomsMesgBox box{};
        if (item.box_callback != 0)
            box.answer = 1;
        messages::ControlClick event{};
        event.source = item.event_code;
        const int32_t got = ui_message_box_result(box, event, hooks());
        OA_CHECK(static_cast<uint32_t>(got) == (item.result & 0xffu));
        uint8_t expect_close = item.box_close;
        if (item.change_count > 0)
            expect_close = message_box_result_changes[item.first_change].value;
        OA_CHECK(box.window.close == expect_close);
        int answers = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const MessageBoxResultCall& call = message_box_result_calls[item.first_call + i];
            if (call.called != message_box_result_calls_answer)
                continue;
            expect_plains("answer", answers, call, 0);
            ++answers;
        }
        OA_CHECK(count_hook("answer") == answers);
        OA_CHECK(
            count_hook("take") == recorded(
                                      message_box_result_calls,
                                      item.first_call,
                                      item.call_count,
                                      message_box_result_calls_take_key
                                  )
        );
    }
    clear_log();
    KingdomsMesgBox box{};
    box.enter.characters = 2;
    box.enter.length = 2;
    box.hold = 1;
    SharePrefix enter{0, "Ok"};
    g_string_at[1] = &enter;
    g_buttons = true;
    auto owner = hooks();
    owner.press_child = [](void*, KingdomsWindow* child) {
        OA_CHECK(child == &g_button);
        note("press");
    };
    OA_CHECK(ui_message_box_result(box, {0, 13}, owner) == 1);
    OA_CHECK(count_hook("press") == 1);
    const Hit* found = nth_hook("find", 0);
    OA_CHECK(found && same(found->text, "Ok"));
    OA_CHECK(count_hook("take") == 0);
    OA_CHECK(count_hook("lookup") == 0);
}

void check_placeholders() {
    for (const ShowPlaceholdersCase& item : show_placeholders_cases) {
        clear_log();
        const bool full = same(item.name, "full line");
        if (full)
            g_map_format = "%1023s";
        PlaceholderBoxes made{};
        ui_show_placeholder_messages(made, hooks());
        OA_CHECK(made.count == 4);
        const char* paragraph =
            "Line 1 of stuff\nLine 2 of stuff\n Line 3\nLine 4\nA new line\nAnother line for tiny "
            "fonts.";
        char padded[1024];
        std::memset(padded, ' ', 1003);
        std::memcpy(padded + 1003, "Fortress of the King", 21);
        const char* texts[] = {
            "1.0:4:2.0:7",
            full ? padded : "Fortress of the King",
            paragraph,
            "Ingrid",
        };
        OA_CHECK(count_hook("fill") == 4);
        for (int i = 0; i < 4; ++i) {
            const Hit* fill = nth_hook("fill", i);
            OA_CHECK(fill != nullptr);
            if (fill == nullptr)
                continue;
            OA_CHECK(fill->n[0] == 1);
            OA_CHECK(fill->n[1] == 0);
            OA_CHECK(same(fill->text, texts[i]));
        }
        int prepares = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const ShowPlaceholdersCall& call = show_placeholders_calls[item.first_call + i];
            if (call.called != show_placeholders_calls_construct)
                continue;
            OA_CHECK(call.arguments[2].buffer == -1);
            OA_CHECK(call.arguments[2].offset == 1);
            ++prepares;
        }
        OA_CHECK(prepares == 4);
        for (int i = 0; i < made.count; ++i)
            release_block(made.boxes[i]);
    }
}

void check_info() {
    for (const CloseGameInformationCase& item : close_game_information_cases) {
        clear_log();
        auto game = fresh_game();
        GameInformation info{};
        info.clear_pause = item.box_clear_pause;
        game->pause_bit = item.match_pause;
        uint8_t open_flag = 1;
        if (item.box_query.buffer != -1)
            info.query = 1;
        ui_close_game_information(info, *game, open_flag, hooks());
        OA_CHECK(open_flag == item.info_open_after);
        OA_CHECK(
            info.window.calls == calls_word(close_game_information_changes, item.first_change)
        );
        OA_CHECK(
            count_hook("tear") == recorded(
                                      close_game_information_calls,
                                      item.first_call,
                                      item.call_count,
                                      close_game_information_calls_tear_down
                                  )
        );
        OA_CHECK(
            count_hook("query") == recorded(
                                       close_game_information_calls,
                                       item.first_call,
                                       item.call_count,
                                       close_game_information_calls_release
                                   )
        );
        bool saw_pause = false;
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const oa::test::Change& change = close_game_information_changes[item.first_change + i];
            if (change.buffer != close_game_information_match)
                continue;
            OA_CHECK(static_cast<uint8_t>(game->pause_bit) == change.value);
            saw_pause = true;
        }
        if (!saw_pause)
            OA_CHECK(game->pause_bit == item.match_pause);
    }
}

const char* page_widget(const char* name) {
    if (same(name, "briefing") || same(name, "radio rejects"))
        return "Briefing";
    if (same(name, "settings"))
        return "GameSettings";
    if (same(name, "keys"))
        return "KeyBindings";
    if (same(name, "ok"))
        return "Ok";
    return "Absent";
}

void check_page() {
    for (const SwitchPageCase& item : switch_page_cases) {
        clear_log();
        g_match = page_widget(item.name);
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const SwitchPageCall& call = switch_page_calls[item.first_call + i];
            if (call.called == switch_page_calls_radio && call.result.buffer == -1)
                g_class = static_cast<int>(call.result.offset);
        }
        GameInformation info{};
        KingdomsWindow old_page{};
        KingdomsWindow widget{};
        info.page = k_old_page;
        g_controls[k_old_page] = &old_page;
        g_controls[k_event_ref] = &widget;
        messages::ControlClick event{};
        event.source = k_event_ref;
        ui_switch_game_information_page(info, event, hooks());
        OA_CHECK(
            count_hook("named") ==
            recorded(switch_page_calls, item.first_call, item.call_count, switch_page_calls_named)
        );
        const bool replaced =
            recorded(
                switch_page_calls, item.first_call, item.call_count, switch_page_calls_briefing
            ) +
                recorded(
                    switch_page_calls, item.first_call, item.call_count, switch_page_calls_settings
                ) +
                recorded(
                    switch_page_calls, item.first_call, item.call_count, switch_page_calls_keys
                ) >
            0;
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const oa::test::Change& change = switch_page_changes[item.first_change + i];
            if (change.offset != 23)
                continue;
            if (change.buffer == switch_page_old_page)
                OA_CHECK(old_page.close == change.value);
            if (change.buffer == switch_page_box)
                OA_CHECK(info.window.close == change.value);
        }
        OA_CHECK(
            count_hook("briefing") ==
            recorded(
                switch_page_calls, item.first_call, item.call_count, switch_page_calls_briefing
            )
        );
        OA_CHECK(
            count_hook("settings") ==
            recorded(
                switch_page_calls, item.first_call, item.call_count, switch_page_calls_settings
            )
        );
        OA_CHECK(
            count_hook("keys") ==
            recorded(switch_page_calls, item.first_call, item.call_count, switch_page_calls_keys)
        );
        if (!replaced) {
            OA_CHECK(info.page == k_old_page);
            if (item.change_count == 0)
                OA_CHECK(old_page.close == item.old_page_close);
        } else {
            OA_CHECK(info.page != 0);
            OA_CHECK(info.page != k_old_page);
        }
        release_pages();
    }
}

void check_watch() {
    for (const ConstructWatchGameCase& item : construct_watch_game_cases) {
        clear_log();
        WatchPrompt prompt{};
        prompt.box.plain = 7;
        uint8_t open_flag = 0;
        WatchPrompt* made =
            ui_construct_watch_game(prompt, static_cast<uint8_t>(item.mode), open_flag, hooks());
        OA_CHECK(made == &prompt);
        OA_CHECK(open_flag == item.watch_open_after);
        OA_CHECK(prompt.box.plain == 0);
        OA_CHECK(
            prompt.box.window.calls == calls_word(construct_watch_game_changes, item.first_change)
        );
        OA_CHECK(prompt.box.answer != 0);
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const ConstructWatchGameCall& call = construct_watch_game_calls[item.first_call + i];
            if (call.called == construct_watch_game_calls_prepare)
                expect_plains("prepare", 0, call, 1);
            if (call.called == construct_watch_game_calls_fill) {
                const Hit* fill = nth_hook("fill", 0);
                OA_CHECK(fill != nullptr);
                if (fill != nullptr) {
                    OA_CHECK(fill->n[0] == call.arguments[2].offset);
                    OA_CHECK(fill->n[1] == 1);
                }
            }
        }
    }
}

void check_reject_send() {
    for (const SendRejectCase& item : send_reject_cases) {
        clear_log();
        g_match = same(item.name, "reject") ? "Reject" : "Other";
        RejectPlayer reject{};
        reject.selected = item.box_selected;
        KingdomsWindow widget{};
        g_controls[k_event_ref] = &widget;
        messages::ControlClick event{};
        event.source = k_event_ref;
        ui_send_reject(reject, event, hooks());
        int sends = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const SendRejectCall& call = send_reject_calls[item.first_call + i];
            if (call.called != send_reject_calls_send)
                continue;
            expect_plains("send", sends, call, 0);
            ++sends;
        }
        OA_CHECK(count_hook("send") == sends);
        if (item.change_count > 0)
            OA_CHECK(reject.window.close == send_reject_changes[item.first_change].value);
        else
            OA_CHECK(reject.window.close == item.box_close);
    }
}

const char* interface_widget(const char* name) {
    if (same(name, "speed zero") || same(name, "speed negative"))
        return "GameSpeed";
    if (same(name, "scroll"))
        return "ScrollSpeed";
    if (same(name, "delay"))
        return "TextDelay";
    if (same(name, "lines off") || same(name, "lines on"))
        return "TextLines";
    if (same(name, "chat off") || same(name, "chat on"))
        return "ShowChat";
    if (same(name, "interface off") || same(name, "interface on"))
        return "Interface";
    if (same(name, "defaults"))
        return "SetDefaults";
    return "Absent";
}

const char* interface_caption(const char* name) {
    if (same(name, "speed zero"))
        return "0";
    if (same(name, "speed negative"))
        return "-10";
    if (same(name, "scroll"))
        return "7";
    if (same(name, "delay") || same(name, "lines on"))
        return "9";
    if (same(name, "lines off"))
        return "OFF";
    return nullptr;
}

void check_interface() {
    for (const ApplyInterfaceCase& item : apply_interface_cases) {
        clear_log();
        g_match = interface_widget(item.name);
        InterfaceMenu menu{};
        messages::InterfaceSettings settings{};
        KingdomsSlider speed{};
        KingdomsSlider scroll{};
        KingdomsSlider delay{};
        KingdomsSlider lines{};
        KingdomsWindow caption{};
        KingdomsWindow widget{};
        speed.value = item.slider_index;
        scroll.value = item.slider_index;
        delay.value = item.slider_index;
        lines.value = item.slider_index;
        g_controls[k_event_ref] = &widget;
        g_controls[2] = &speed.window;
        g_controls[3] = &scroll.window;
        g_controls[4] = &delay.window;
        g_controls[5] = &lines.window;
        g_controls[6] = &caption;
        menu.game_speed = 2;
        menu.scroll_speed = 3;
        menu.text_delay = 4;
        menu.text_lines = 5;
        menu.game_speed_value = 6;
        menu.scroll_speed_value = 6;
        menu.text_delay_value = 6;
        menu.text_lines_value = 6;
        g_interface = &settings;
        menu.options = 7;
        if (item.menu_settings.buffer != -1) {
            settings.chat_level = item.settings_show_chat;
            settings.use_left_click = item.settings_use_interface;
            settings.text_scroll_time = item.settings_text_delay;
            settings.max_text_lines = item.settings_text_lines;
            settings.scroll_speed = item.settings_scroll;
            settings.game_speed = item.settings_speed;
        }
        messages::ControlClick event{};
        event.source = k_event_ref;
        ui_apply_interface_options(menu, event, hooks());
        OA_CHECK(
            count_hook("named") ==
            recorded(
                apply_interface_calls, item.first_call, item.call_count, apply_interface_calls_named
            )
        );
        int speeds = 0;

        for (uint32_t i = 0; i < item.call_count; ++i) {
            const ApplyInterfaceCall& call = apply_interface_calls[item.first_call + i];
            if (call.called == apply_interface_calls_send_speed)
                expect_plains("send speed", speeds++, call, 1);
        }
        OA_CHECK(count_hook("send speed") == speeds);

        OA_CHECK(
            count_hook("restore interface") == recorded(
                                                   apply_interface_calls,
                                                   item.first_call,
                                                   item.call_count,
                                                   apply_interface_calls_restore
                                               )
        );
        OA_CHECK(
            count_hook("refresh interface") == recorded(
                                                   apply_interface_calls,
                                                   item.first_call,
                                                   item.call_count,
                                                   apply_interface_calls_refresh
                                               )
        );
        const char* caption_text = interface_caption(item.name);
        if (caption_text != nullptr) {
            const Hit* cap = nth_hook("caption", 0);
            OA_CHECK(cap != nullptr);
            if (cap != nullptr) {
                OA_CHECK(cap->n[0] == 0);
                OA_CHECK(same(cap->text, caption_text));
            }
        }
        if (item.change_count == 1 && item.menu_settings.buffer != -1) {
            const uint8_t value = apply_interface_changes[item.first_change].value;
            if (same(item.name, "scroll"))
                OA_CHECK(settings.scroll_speed == value);
            if (same(item.name, "delay"))
                OA_CHECK(settings.text_scroll_time == value);
            if (same(item.name, "lines on"))
                OA_CHECK(settings.max_text_lines == value);
            if (same(item.name, "chat off") || same(item.name, "chat on"))
                OA_CHECK(settings.chat_level == value);
            if (same(item.name, "interface off") || same(item.name, "interface on"))
                OA_CHECK(settings.use_left_click == value);
        }
    }
}

float bits_to_float(uint32_t bits) {
    float value = 0;
    static_assert(sizeof value == sizeof bits, "float is four bytes");
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

void check_music() {
    for (const ApplyMusicCase& item : apply_music_cases) {
        clear_log();
        if (std::strncmp(item.name, "volume", 6) == 0)
            g_match = "MusicVolume";
        else if (std::strncmp(item.name, "enabled", 7) == 0)
            g_match = "MusicOn";
        else
            g_match = "SetDefaults";
        MusicMenu menu{};
        messages::MusicSettings settings{};
        KingdomsSlider slider{};
        KingdomsWindow caption{};
        slider.value = item.slider_index;
        settings.enabled = item.settings_music_on;
        g_music = &settings;
        menu.options = 7;
        menu.scale = bits_to_float(item.menu_scale);
        menu.divisor = bits_to_float(item.menu_divisor);
        g_controls[2] = &slider.window;
        g_controls[3] = &caption;
        menu.caption = 3;
        messages::ControlClick event{};
        event.source = 2;
        ui_apply_music_options(menu, event, hooks());
        OA_CHECK(
            count_hook("named") ==
            recorded(apply_music_calls, item.first_call, item.call_count, apply_music_calls_named)
        );
        int enabled = 0;
        int volume = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const ApplyMusicCall& call = apply_music_calls[item.first_call + i];
            if (call.called == apply_music_calls_send_enabled)
                expect_plains("music enabled", enabled++, call, 1);
            if (call.called == apply_music_calls_send_volume)
                expect_plains("music volume", volume++, call, 1);
        }
        OA_CHECK(count_hook("music enabled") == enabled);
        OA_CHECK(count_hook("music volume") == volume);
        OA_CHECK(
            count_hook("restore music") ==
            recorded(apply_music_calls, item.first_call, item.call_count, apply_music_calls_restore)
        );
        OA_CHECK(
            count_hook("refresh music") ==
            recorded(apply_music_calls, item.first_call, item.call_count, apply_music_calls_refresh)
        );
        if (volume > 0) {
            const Hit* cap = nth_hook("caption", 0);
            OA_CHECK(cap != nullptr);
            if (cap != nullptr) {
                OA_CHECK(cap->n[0] == 0);
                OA_CHECK(same(cap->text, "10"));
            }
        }
    }
}

void check_sound() {
    for (const ApplySoundCase& item : apply_sound_cases) {
        clear_log();
        if (std::strncmp(item.name, "volume", 6) == 0)
            g_match = "SoundVolume";
        else if (std::strncmp(item.name, "sound", 5) == 0)
            g_match = "SoundOn";
        else if (std::strncmp(item.name, "units", 5) == 0)
            g_match = "UnitSounds";
        else
            g_match = "SetDefaults";
        SoundMenu menu{};
        messages::SoundSettings settings{};
        KingdomsSlider volume{};
        KingdomsWindow caption{};
        KingdomsWindow event_widget{};
        volume.value = item.slider_index;
        settings.sound_mode = item.settings_sound_on;
        settings.speech_fx = item.settings_unit_sounds;
        g_sound = &settings;
        menu.options = 7;
        g_controls[2] = &volume.window;
        g_controls[3] = &caption;
        g_controls[k_event_ref] = &event_widget;
        menu.volume = 2;
        menu.volume_value = 3;
        menu.loudness = bits_to_float(item.menu_scale);
        menu.loudness_span = bits_to_float(item.menu_divisor);
        messages::ControlClick event{};
        event.source = k_event_ref;
        ui_apply_sound_options(menu, event, hooks());
        int sends = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const ApplySoundCall& call = apply_sound_calls[item.first_call + i];
            if (call.called == apply_sound_calls_send_volume)
                expect_plains("sound volume", sends++, call, 1);
        }
        OA_CHECK(count_hook("sound volume") == sends);
        OA_CHECK(
            count_hook("restore sound") ==
            recorded(apply_sound_calls, item.first_call, item.call_count, apply_sound_calls_restore)
        );
        OA_CHECK(
            count_hook("refresh sound") ==
            recorded(apply_sound_calls, item.first_call, item.call_count, apply_sound_calls_refresh)
        );
        if (sends > 0) {
            const Hit* cap = nth_hook("caption", 0);
            OA_CHECK(cap != nullptr);
            if (cap != nullptr) {
                OA_CHECK(cap->n[0] == 0);
                OA_CHECK(same(cap->text, "10"));
            }
        }
        if (item.change_count == 1) {
            const uint8_t value = apply_sound_changes[item.first_change].value;
            if (same(item.name, "sound on") || same(item.name, "sound off"))
                OA_CHECK(settings.sound_mode == value);
            if (same(item.name, "units on") || same(item.name, "units off"))
                OA_CHECK(settings.speech_fx == value);
        }
    }
}

void arm_rows() {
    g_return_rows = true;
    for (KingdomsWindow& widget : g_names) {
        widget = KingdomsWindow{};
        widget.enabled = 1;
    }
    for (KingdomsWindow& widget : g_perc) {
        widget = KingdomsWindow{};
        widget.enabled = 1;
    }
    for (KingdomsProgress& widget : g_progs) {
        widget = KingdomsProgress{};
        widget.window.enabled = 1;
    }
}

void check_build() {
    for (const BuildLoadCase& item : build_load_cases) {
        clear_log();
        arm_rows();
        KingdomsProgress bar{};
        if (same(item.name, "main bar"))
            g_bar = &bar;
        LoadScreen screen{};
        KingdomsWindow animated{};
        animated.left = item.animated_left;
        animated.top = item.animated_top;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const auto& call = build_load_calls[item.first_call + i];
            if (call.called == build_load_calls_open_movie) {
                g_animated = &animated;
                g_open_movie = static_cast<int>(call.result.offset);
            }
            if (call.called == build_load_calls_length)
                g_movie_length = static_cast<int>(call.result.offset);
        }
        screen.movie_frames = 7;
        LoadScreen* made = ui_build_load_screen(screen, hooks());
        OA_CHECK(made == &screen);
        OA_CHECK(count_hook("reset movie") == 1);
        OA_CHECK(g_movie == &screen.movie);
        OA_CHECK(
            count_hook("open movie") ==
            recorded(
                build_load_calls, item.first_call, item.call_count, build_load_calls_open_movie
            )
        );
        OA_CHECK(
            count_hook("length") ==
            recorded(build_load_calls, item.first_call, item.call_count, build_load_calls_length)
        );
        OA_CHECK(screen.movie_frames == g_movie_length);
        OA_CHECK(count_hook("hide") == 1);
        OA_CHECK(count_hook("pop") == 1);
        OA_CHECK(screen.window.calls == calls_word(build_load_changes, item.first_change));
        int names = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const BuildLoadCall& call = build_load_calls[item.first_call + i];
            if (call.called == build_load_calls_grow && call.arguments[1].buffer == -1 &&
                call.arguments[1].offset == 10)
                ++names;
            if (call.called == build_load_calls_place)
                expect_plains("place", 0, call, 1);
            if (call.called == build_load_calls_set_progress)
                expect_plains("progress", 0, call, 1);
            if (call.called == build_load_calls_finish)
                expect_plains("finish", 0, call, 0);
            if (call.called == build_load_calls_open_screen)
                expect_plains("open screen", 0, call, 0);
        }
        int found_names = 0;
        bool saw_eight = false;
        for (int i = 0; i < g_hit_count; ++i) {
            if (!same(g_hits[i].hook, "find"))
                continue;
            if (std::strncmp(g_hits[i].text, "PlayerName", 10) != 0)
                continue;
            ++found_names;
            if (same(g_hits[i].text, "PlayerName8"))
                saw_eight = true;
        }
        OA_CHECK(found_names == names);
        OA_CHECK(!saw_eight);
        for (int row = 0; row < 8; ++row) {
            OA_CHECK(g_names[row].enabled == 0);
            OA_CHECK(g_perc[row].enabled == 0);
            OA_CHECK(g_progs[row].window.enabled == 0);
        }
        OA_CHECK(g_names[8].enabled == 1);
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const oa::test::Change& change = build_load_changes[item.first_change + i];
            if (change.buffer == build_load_bar)
                OA_CHECK(bar.range == change.value);
        }
        const Hit* opened = nth_hook("open screen", 0);
        OA_CHECK(opened != nullptr);
        if (opened != nullptr)
            OA_CHECK(same(opened->text, "LoadScreen.gui"));
        OA_CHECK(count_hook("caption") == 0);
    }
    clear_log();
    arm_rows();
    char label[160];
    for (int i = 0; i < 159; ++i)
        label[i] = 'M';
    label[159] = '\0';
    g_load_map_on = true;
    g_map_label = label;
    LoadScreen screen{};
    ui_build_load_screen(screen, hooks());
    const Hit* cap = nth_hook("caption", 0);
    OA_CHECK(cap != nullptr);
    if (cap != nullptr) {
        OA_CHECK(cap->n[0] == 2);
        OA_CHECK(std::strlen(cap->text) == 127);
    }
}

int32_t kind_of(const char* name) {
    for (const FillProgressCase& item : fill_progress_cases) {
        if (!same(item.name, name))
            continue;
        const FillProgressCall& call = fill_progress_calls[item.first_call];
        if (call.result.buffer == -1)
            return static_cast<int32_t>(call.result.offset);
    }
    return 0;
}

void check_progress() {
    for (const FillProgressCase& item : fill_progress_cases) {
        clear_log();
        auto game = fresh_game();
        game->mission = item.game_mission;
        auto& last = game->players[9];
        last.occupied = item.game_present;
        last.status = item.game_status;
        last.player_info = 31;
        last.load_state = item.game_progress;
        g_mark = item.details_mark;
        g_row_percent = true;
        g_perc[0].enabled = 0;
        const FillProgressCall& call = fill_progress_calls[item.first_call];
        if (call.result.buffer == -1)
            g_kind = static_cast<int32_t>(call.result.offset);
        LoadScreen screen{};
        ui_fill_player_progress(screen, *game, hooks());
        OA_CHECK(count_hook("kind") == 1);
        const Hit* kind = nth_hook("kind", 0);
        OA_CHECK(kind != nullptr);
        if (kind != nullptr && call.arguments[0].buffer == -1)
            OA_CHECK(kind->n[0] == call.arguments[0].offset);
        OA_CHECK(
            count_hook("find") ==
            recorded(
                fill_progress_calls, item.first_call, item.call_count, fill_progress_calls_find
            )
        );
        OA_CHECK(
            count_hook("caption") ==
            recorded(
                fill_progress_calls, item.first_call, item.call_count, fill_progress_calls_caption
            )
        );
        OA_CHECK(
            g_perc[0].enabled ==
            (item.change_count ? fill_progress_changes[item.first_change].value : 0)
        );
        if (item.change_count) {
            const Hit* hit = nth_hook("caption", 0);
            OA_CHECK(hit && same(hit->text, "37%") && hit->n[0] == 2);
        }
    }
    clear_log();
    arm_rows();
    for (KingdomsWindow& widget : g_names)
        widget.enabled = 0;
    auto game = fresh_game();
    g_kind = kind_of("empty seats");
    for (int seat = 0; seat < 9; ++seat) {
        game->players[seat].occupied = 1;
        game->players[seat].status = 3;
        game->players[seat].player_info = 31;
        game->players[seat].load_state = static_cast<uint8_t>(seat);
    }
    LoadScreen screen{};
    ui_fill_player_progress(screen, *game, hooks());
    int shown = 0;
    for (const KingdomsWindow& widget : g_names)
        if (widget.enabled != 0)
            ++shown;
    OA_CHECK(shown == 8);
    OA_CHECK(g_names[8].enabled == 0);
    OA_CHECK(count_hook("progress") == 8);
    OA_CHECK(g_progs[0].range == 0x65);
    bool saw_percent = false;
    for (int i = 0; i < g_hit_count; ++i) {
        if (!same(g_hits[i].hook, "caption") || !same(g_hits[i].text, "0%"))
            continue;
        OA_CHECK(g_hits[i].n[0] == 2);
        saw_percent = true;
    }
    OA_CHECK(saw_percent);

    clear_log();
    arm_rows();
    for (KingdomsWindow& widget : g_names)
        widget.enabled = 0;
    game = fresh_game();
    g_kind = kind_of("empty seats");
    game->players[10].occupied = 1;
    game->players[10].status = 3;
    ui_fill_player_progress(screen, *game, hooks());
    shown = 0;
    for (const KingdomsWindow& widget : g_names)
        if (widget.enabled != 0)
            ++shown;
    OA_CHECK(shown == 0);

    clear_log();
    arm_rows();
    for (KingdomsWindow& widget : g_names)
        widget.enabled = 0;
    game = fresh_game();
    g_kind = kind_of("empty seats");
    game->players[0].occupied = 1;
    game->players[0].status = 0;
    game->players[1].occupied = 0;
    game->players[1].status = 3;
    ui_fill_player_progress(screen, *game, hooks());
    shown = 0;
    for (const KingdomsWindow& widget : g_names)
        if (widget.enabled != 0)
            ++shown;
    OA_CHECK(shown == 0);
    OA_CHECK(count_hook("caption") == 0);
}

void check_status_case(const SetStatusCase& item) {
    clear_log();
    auto game = fresh_game();
    g_kind = kind_of("not multiplayer");
    for (uint32_t i = 0; i < item.call_count; ++i) {
        const SetStatusCall& call = set_status_calls[item.first_call + i];
        if (call.called == set_status_calls_kind) {
            g_kind = static_cast<int>(call.result.offset);
            g_load_text_on = g_multi_on = g_short_label = true;
        }
        if (call.called == set_status_calls_waiting_name &&
            call.result.buffer == set_status_waiting)
            g_waiting = "Ada";
        if (call.called == set_status_calls_percent && call.result.buffer == -1)
            g_percent = static_cast<int>(call.result.offset);
    }
    LoadScreen screen{};
    LoadStageMarks stages{};
    ui_set_load_status(screen, *game, stages, hooks());
    int captions = 0;
    for (uint32_t i = 0; i < item.call_count; ++i) {
        const auto& call = set_status_calls[item.first_call + i];
        if (call.called == set_status_calls_caption) {
            expect_plains("caption", captions, call, 2);
            const auto* got = nth_hook("caption", captions);
            OA_CHECK(
                got && same(
                           got->text,
                           captions == 0 ? "Label"
                           : g_waiting   ? "Label Ada"
                                         : ""
                       )
            );
            ++captions;
        }
    }
    OA_CHECK(count_hook("caption") == captions);
    const char* names[] = {"LoadText", "Percent", "MainProgress", "Multiplayer"};
    OA_CHECK(count_hook("find") == 4);
    for (int i = 0; i < 4; ++i) {
        const Hit* hit = nth_hook("find", i);
        OA_CHECK(hit != nullptr);
        if (hit != nullptr)
            OA_CHECK(same(hit->text, names[i]));
    }
    OA_CHECK(count_hook("percent") == 1);
}

void check_status_caption(const char* expect) {
    const Hit* cap = nth_hook("caption", 0);
    OA_CHECK(cap != nullptr);
    if (cap != nullptr)
        OA_CHECK(same(cap->text, expect));
}

void check_status() {
    for (const auto& item : set_status_cases)
        check_status_case(item);
    clear_log();
    g_load_text_on = true;
    g_kind = kind_of("not multiplayer");
    auto game = fresh_game();
    LoadStageMarks stages{};
    stages.textures = 1;
    LoadScreen screen{};
    ui_set_load_status(screen, *game, stages, hooks());
    check_status_caption("Textures:  1%");

    clear_log();
    g_load_text_on = true;
    g_kind = kind_of("not multiplayer");
    game = fresh_game();
    game->start_percent = 5;
    stages = LoadStageMarks{};
    ui_set_load_status(screen, *game, stages, hooks());
    check_status_caption("Download:  5%");

    clear_log();
    g_load_text_on = true;
    g_kind = kind_of("not multiplayer");
    game = fresh_game();
    stages = LoadStageMarks{};
    ui_set_load_status(screen, *game, stages, hooks());
    char trimmed[64];
    std::memcpy(trimmed, g_unit_label, 63);
    trimmed[63] = '\0';
    check_status_caption(trimmed);

    clear_log();
    g_multi_on = true;
    g_kind = kind_of("empty seats");
    game = fresh_game();
    std::snprintf(game->players[0].name, OA_KINGDOMS_PLAYER_NAME_BYTES, "Ada");
    game->local_seat = 0;
    ui_set_load_status(screen, *game, stages, hooks());
    check_status_caption("Ada");
    const Hit* ada = nth_hook("caption", 0);
    OA_CHECK(ada != nullptr);
    if (ada != nullptr)
        OA_CHECK(ada->n[0] == 0);

    clear_log();
    g_multi_on = true;
    g_kind = kind_of("empty seats");
    game = fresh_game();
    game->local_seat = 11;
    ui_set_load_status(screen, *game, stages, hooks());
    check_status_caption("");

    clear_log();
    g_multi_on = true;
    g_kind = kind_of("not multiplayer");
    game = fresh_game();
    stages = LoadStageMarks{};
    ui_set_load_status(screen, *game, stages, hooks());
    const Hit* empty = nth_hook("caption", 0);
    OA_CHECK(empty != nullptr);
    OA_CHECK(count_hook("caption") == 1);
    if (empty != nullptr) {
        OA_CHECK(empty->n[0] == 0);
        OA_CHECK(same(empty->text, ""));
    }

    clear_log();
    g_load_text_on = true;
    g_multi_on = true;
    g_kind = kind_of("empty seats");
    g_waiting = "Ada";
    game = fresh_game();
    stages = LoadStageMarks{};
    ui_set_load_status(screen, *game, stages, hooks());
    const Hit* wait = nth_hook("caption", 1);
    OA_CHECK(wait != nullptr);
    if (wait != nullptr) {
        OA_CHECK(same(wait->text, "UNIT_LIST_WAIT Ada"));
        OA_CHECK(wait->n[0] == 0);
    }

    clear_log();
    g_load_text_on = true;
    g_multi_on = true;
    g_kind = kind_of("empty seats");
    game = fresh_game();
    stages = LoadStageMarks{};
    ui_set_load_status(screen, *game, stages, hooks());
    const Hit* blank = nth_hook("caption", 1);
    OA_CHECK(blank != nullptr);
    if (blank != nullptr)
        OA_CHECK(same(blank->text, ""));

    clear_log();
    g_percent_on = true;
    g_percent = 7;
    g_kind = kind_of("not multiplayer");
    game = fresh_game();
    stages = LoadStageMarks{};
    ui_set_load_status(screen, *game, stages, hooks());
    const Hit* percent_cap = nth_hook("caption", 0);
    OA_CHECK(percent_cap != nullptr);
    if (percent_cap != nullptr) {
        OA_CHECK(percent_cap->n[0] == 2);
        OA_CHECK(same(percent_cap->text, "7%"));
    }

    clear_log();
    g_load_text_on = true;
    g_multi_on = true;
    g_kind = kind_of("empty seats");
    char waiting[50];
    for (int i = 0; i < 49; ++i)
        waiting[i] = 'W';
    waiting[49] = '\0';
    g_waiting = waiting;
    game = fresh_game();
    stages = LoadStageMarks{};
    ui_set_load_status(screen, *game, stages, hooks());
    const Hit* full = nth_hook("caption", 1);
    OA_CHECK(full != nullptr);
    if (full != nullptr) {
        char expect[64];
        std::snprintf(expect, sizeof expect, "UNIT_LIST_WAIT ");
        for (int i = 0; i < 48; ++i)
            expect[15 + i] = 'W';
        expect[63] = '\0';
        OA_CHECK(std::strlen(full->text) == 63);
        OA_CHECK(same(full->text, expect));
    }
}

void check_movie() {
    for (const PresentMovieFrameCase& item : present_movie_frame_cases) {
        clear_log();
        LoadScreen screen{};
        screen.movie_frames = static_cast<int32_t>(item.screen_frames);
        int shows = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const PresentMovieFrameCall& call = present_movie_frame_calls[item.first_call + i];
            if (call.called == present_movie_frame_calls_percent && call.result.buffer == -1)
                g_percent = static_cast<int>(call.result.offset);
            if (call.called == present_movie_frame_calls_show)
                ++shows;
        }
        const int32_t got = ui_present_load_movie_frame(screen, hooks());
        OA_CHECK(static_cast<uint32_t>(got) == item.result);
        OA_CHECK(count_hook("show frame") == shows);
        OA_CHECK(count_hook("step screen") == 1);
        OA_CHECK(count_hook("step movie") == 1);
        int seen = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const PresentMovieFrameCall& call = present_movie_frame_calls[item.first_call + i];
            if (call.called != present_movie_frame_calls_show)
                continue;
            expect_plains("show frame", seen, call, 0);
            ++seen;
        }
    }
}

uint8_t shares_of(const char* name, bool upper) {
    if (same(name, "both locked"))
        return 0x00;
    if (same(name, "decrement"))
        return upper ? 0x02 : 0xff;
    return 0;
}

SharePrefix* attach_line(KingdomsStringObject& line, oa_ref32 ref, uint8_t share) {
    auto* block = new SharePrefix;
    block->share = share;
    block->text[0] = 'x';
    g_string_at[ref] = block;
    line.characters = ref + 1;
    return block;
}

void check_load_close() {
    for (const CloseLoadScreenCase& item : close_load_screen_cases) {
        clear_log();
        LoadScreen screen{};
        SharePrefix* lower = nullptr;
        SharePrefix* upper = nullptr;
        if (item.screen_lower.buffer != -1)
            lower = attach_line(screen.lower, 1, shares_of(item.name, false));
        if (item.screen_upper.buffer != -1)
            upper = attach_line(screen.upper, 2, shares_of(item.name, true));
        screen.lower.length = item.screen_lower_length;
        screen.lower.capacity = item.screen_lower_capacity;
        screen.upper.length = item.screen_upper_length;
        screen.upper.capacity = item.screen_upper_capacity;
        ui_close_load_screen(screen, hooks());
        OA_CHECK(screen.window.calls == calls_word(close_load_screen_changes, item.first_change));
        OA_CHECK(screen.lower.characters == 0);
        OA_CHECK(screen.upper.characters == 0);
        OA_CHECK(screen.lower.length == 0);
        OA_CHECK(screen.lower.capacity == 0);
        OA_CHECK(screen.upper.length == 0);
        OA_CHECK(screen.upper.capacity == 0);
        OA_CHECK(
            count_hook("show") == recorded(
                                      close_load_screen_calls,
                                      item.first_call,
                                      item.call_count,
                                      close_load_screen_calls_show
                                  )
        );
        OA_CHECK(
            count_hook("close movie") == recorded(
                                             close_load_screen_calls,
                                             item.first_call,
                                             item.call_count,
                                             close_load_screen_calls_close_movie
                                         )
        );
        OA_CHECK(
            count_hook("buttons") == recorded(
                                         close_load_screen_calls,
                                         item.first_call,
                                         item.call_count,
                                         close_load_screen_calls_buttons
                                     )
        );
        auto gone = [](uint8_t shares) { return shares == 0 || shares == 0xff; };
        if (lower != nullptr) {
            if (gone(shares_of(item.name, false)))
                OA_CHECK(g_string_at[1] == nullptr);
            else {
                OA_CHECK(g_string_at[1] == lower);
                delete lower;
            }
        }
        if (upper != nullptr) {
            if (gone(shares_of(item.name, true)))
                OA_CHECK(g_string_at[2] == nullptr);
            else {
                OA_CHECK(g_string_at[2] == upper);
                for (uint32_t i = 0; i < item.change_count; ++i) {
                    const oa::test::Change& change =
                        close_load_screen_changes[item.first_change + i];
                    if (change.buffer == close_load_screen_upper_line)
                        OA_CHECK(upper->share == change.value);
                }
                delete upper;
            }
        }
    }
    clear_log();
    LoadScreen screen{};
    attach_line(screen.lower, 1, 0);
    ui_close_load_screen(screen, hooks());
    OA_CHECK(g_string_at[1] == nullptr);
    LoadScreen plain{};
    OA_CHECK(plain.lower.capacity == 0);
}

void saved_image(const OpenSavedCase& item, char* path, int room, int* link) {
    path[0] = '\0';
    *link = -1;
    int filled = 0;
    int64_t previous = -2;
    bool run = false;
    for (uint32_t i = 0; i < item.change_count; ++i) {
        const oa::test::Change& change = open_saved_changes[item.first_change + i];
        if (change.buffer != open_saved_game)
            continue;
        if (!run) {
            run = true;
            previous = static_cast<int64_t>(change.offset) - 1;
        }
        if (static_cast<int64_t>(change.offset) == previous + 1) {
            if (filled + 1 < room)
                path[filled++] = static_cast<char>(change.value);
            previous = change.offset;
        } else {
            *link = change.value;
        }
    }
    path[filled] = '\0';
}

void release_output(const SavedGameOutput& output) {
    if (output.menu != 0)
        release_block(output.menu);
    if (output.notice != 0)
        release_block(output.notice);
}

void check_saved_case(const OpenSavedCase& item) {
    clear_log();
    auto game = fresh_game();
    game->match_phase = item.game_phase;
    game->mission_script = item.game_script;
    game->link_flags = item.game_link;
    for (uint32_t i = 0; i < item.call_count; ++i) {
        const OpenSavedCall& call = open_saved_calls[item.first_call + i];
        if (call.called == open_saved_calls_load_script && call.result.buffer == -1)
            g_script = static_cast<int>(call.result.offset);
    }
    char path[k_saved_path_bytes]{};
    char image[k_saved_path_bytes]{};
    int link = -1;
    if (same(item.name, "same book") || same(item.name, "changed book") ||
        same(item.name, "expansion units")) {
        const bool expansion = same(item.name, "expansion units");
        g_kind = expansion ? 2 : 1;
        g_has_key = expansion;
        g_campaign_text = "Hill";
        g_mission_text = "Hill";
        g_book.name = same(item.name, "same book") ? "hILL" : "Hills";
        g_files = 1;
        g_exists = 1;
        MatchOptions rules{};
        SavedGameOutput result{};
        SavedGameInput source{"save", &g_source, &g_slot};
        const auto opened =
            ui_open_main_menu(*game, source, path, rules, "profile", result, hooks());
        OA_CHECK(static_cast<uint32_t>(opened) == item.result);
        OA_CHECK(
            count_hook("select book") ==
            recorded(
                open_saved_calls, item.first_call, item.call_count, open_saved_calls_select_book
            )
        );
        OA_CHECK(
            count_hook("release script") ==
            recorded(
                open_saved_calls, item.first_call, item.call_count, open_saved_calls_drop_script
            )
        );
        OA_CHECK(
            count_hook("section") ==
            recorded(open_saved_calls, item.first_call, item.call_count, open_saved_calls_section)
        );
        OA_CHECK(game->mission_script == item.result);
        OA_CHECK(game->link_flags == (expansion ? 2 : 3));
        OA_CHECK(result.menu == 0);
        OA_CHECK((result.notice != 0) == expansion);
        if (result.notice != 0)
            release_block(result.notice);
        return;
    }
    if (item.result != 0) {
        g_saved = &item;
        g_kind = 2;
        g_mission_text = "Hill";
        g_exists = 1;
    } else
        saved_image(item, image, k_saved_path_bytes, &link);
    MatchOptions options{};
    SavedGameOutput output{};
    SavedGameInput input{"save", &g_source, &g_slot};
    const int32_t got = ui_open_main_menu(*game, input, path, options, "profile", output, hooks());
    OA_CHECK(static_cast<uint32_t>(got) == item.result);
    if (g_saved) {
        const bool first = same(item.name, "saved rules");
        OA_CHECK(same(path, "save\\slot"));
        OA_CHECK(game->link_flags == 3 && game->mission_script == 1);
        OA_CHECK(game->player_count == (first ? 7 : 5));
        OA_CHECK(options.side == (first ? 2 : 1));
        OA_CHECK(options.monarch_death == (first ? 3 : 1));
        OA_CHECK(options.random_start_locations == (first ? 0 : 1));
        OA_CHECK(options.los_on == (first ? 1 : 0));
        OA_CHECK(options.mapping_on == (first ? 1 : 0));
        const auto* limit = nth_hook("max units", 0);
        OA_CHECK(limit && limit->n[0] == (first ? 123 : 125));
        OA_CHECK(
            count_hook("kind") ==
            recorded(open_saved_calls, item.first_call, item.call_count, open_saved_calls_kind)
        );
        OA_CHECK(output.notice == 0 && output.menu == 0);
        return;
    }
    OA_CHECK(same(path, image));
    OA_CHECK(link >= 0);
    OA_CHECK(static_cast<uint8_t>(game->link_flags) == static_cast<uint8_t>(link));
    OA_CHECK(game->mission_script == 0);
    OA_CHECK(
        count_hook("note") ==
        recorded(open_saved_calls, item.first_call, item.call_count, open_saved_calls_note)
    );
    OA_CHECK(output.menu != 0);
    if (output.menu != 0)
        OA_CHECK(block_as<FrontMenu>(output.menu)->window.calls == menu_calls(item));
    OA_CHECK(output.notice != 0);
    int reports = 0;
    int opens = 0;
    for (uint32_t i = 0; i < item.call_count; ++i) {
        const OpenSavedCall& call = open_saved_calls[item.first_call + i];
        if (call.called == open_saved_calls_report)
            expect_plains("report", reports++, call, 0);
        if (call.called == open_saved_calls_open_screen)
            expect_plains("open screen", opens++, call, 0);
        if (call.called == open_saved_calls_construct) {
            const Hit* fill = nth_hook("fill", 0);
            OA_CHECK(fill != nullptr);
            if (fill != nullptr && call.arguments[2].buffer == -1)
                OA_CHECK(fill->n[0] == call.arguments[2].offset);
        }
    }
    const Hit* opened = nth_hook("open screen", 0);
    OA_CHECK(opened != nullptr);
    if (opened != nullptr)
        OA_CHECK(same(opened->text, "MainMenu1.gui"));
    release_output(output);
}

int32_t open_saved_drive(KingdomsGame& game, const char* mission, int exists, bool battle) {
    clear_log();
    g_script = 1;
    g_mission_text = mission;
    g_exists = exists;
    g_kind = 0;
    g_has_key = 0;
    g_battle = battle;
    g_battle_widget = KingdomsWindow{};
    game.match_phase = 0;
    game.mission_script = 0;
    game.link_flags = 0;
    char path[k_saved_path_bytes]{};
    MatchOptions options{};
    SavedGameOutput output{};
    SavedGameInput input{"save", &g_source, &g_slot};
    const int32_t got = ui_open_main_menu(game, input, path, options, "profile", output, hooks());
    release_output(output);
    return got;
}

void open_ready(KingdomsGame& game, int kind, int files) {
    clear_log();
    g_script = 1;
    g_kind = kind;
    g_files = files;
    g_campaign_text = "Hill";
    g_mission_text = "Hill";
    g_exists = 1;
    g_has_key = 0;
    g_book.name = "";
    game.match_phase = 0;
    game.mission_script = 0;
    game.link_flags = 0;
}

void check_saved() {
    OA_CHECK(k_saved_path_bytes == 256);
    for (const OpenSavedCase& item : open_saved_cases)
        check_saved_case(item);
    const uint32_t failed = open_saved_cases[0].result;
    auto game = fresh_game();
    const int32_t missing = open_saved_drive(*game, "", 0, false);
    OA_CHECK(static_cast<uint32_t>(missing) == failed);
    OA_CHECK(count_hook("exists") == 0);
    OA_CHECK(game->mission_script == 0);

    game = fresh_game();
    const int32_t letter = open_saved_drive(*game, "a", 0, false);
    OA_CHECK(static_cast<uint32_t>(letter) == failed);
    OA_CHECK(count_hook("exists") == 1);
    const Hit* exists = nth_hook("exists", 0);
    OA_CHECK(exists != nullptr);
    if (exists != nullptr)
        OA_CHECK(same(exists->text, "a"));

    game = fresh_game();
    const int32_t opened = open_saved_drive(*game, "Hill", 1, false);
    OA_CHECK(opened == 1);
    OA_CHECK(count_hook("destroy") == 0);
    OA_CHECK(count_hook("discard window") == 0);
    const Hit* report = nth_hook("report", 0);
    OA_CHECK(report != nullptr);
    if (report != nullptr)
        OA_CHECK(report->n[0] == 1);

    game = fresh_game();
    const int32_t battle = open_saved_drive(*game, "Hill", 1, true);
    OA_CHECK(battle == 1);
    OA_CHECK(count_hook("destroy") == 1);
    OA_CHECK(count_hook("discard window") == 1);

    game = fresh_game();
    open_ready(*game, 1, 1);
    char path[k_saved_path_bytes]{};
    MatchOptions options{};
    SavedGameOutput output{};
    SavedGameInput input{"save", &g_source, &g_slot};
    const int32_t campaign =
        ui_open_main_menu(*game, input, path, options, "profile", output, hooks());
    OA_CHECK(campaign == 1);
    OA_CHECK(count_hook("max units") == 0);
    const Hit* book = nth_hook("select book", 0);
    OA_CHECK(book != nullptr);
    if (book != nullptr)
        OA_CHECK(same(book->text, "profile"));
    release_output(output);

    game = fresh_game();
    open_ready(*game, 1, 0);
    g_has_key = 1;
    output = SavedGameOutput{};
    const int32_t limited =
        ui_open_main_menu(*game, input, path, options, "profile", output, hooks());
    OA_CHECK(limited == 1);
    OA_CHECK(count_hook("max units") == 1);
    release_output(output);

    game = fresh_game();
    open_ready(*game, 2, 0);
    output = SavedGameOutput{};
    options = MatchOptions{};
    const int32_t skirmish =
        ui_open_main_menu(*game, input, path, options, "profile", output, hooks());
    OA_CHECK(skirmish == 1);
    OA_CHECK(options.mapping_on == 1);
    OA_CHECK(options.random_start_locations == 1);
    OA_CHECK(options.los_on == 1);
    OA_CHECK(count_hook("max units") == 0);
    release_output(output);

    game = fresh_game();
    open_ready(*game, 1, 0);
    g_campaign_text = "IPalt.tdf";
    output = SavedGameOutput{};
    const int32_t alt = ui_open_main_menu(*game, input, path, options, "profile", output, hooks());
    OA_CHECK(static_cast<uint32_t>(alt) == failed);
    OA_CHECK(count_hook("prepare campaign") == 0);
    release_output(output);

    game = fresh_game();
    open_ready(*game, 1, 0);
    g_campaign_text = "the iron plague.tdf";
    output = SavedGameOutput{};
    const int32_t plague =
        ui_open_main_menu(*game, input, path, options, "profile", output, hooks());
    OA_CHECK(static_cast<uint32_t>(plague) == failed);
    OA_CHECK(count_hook("prepare campaign") == 0);
    release_output(output);
}

} // namespace

void check_dialogs() {
    init_unit_label();
    check_construct();
    check_close_message();
    check_message_result();
    check_placeholders();
    check_info();
    check_page();
    check_watch();
    check_reject_send();
    check_interface();
    check_music();
    check_sound();
    check_build();
    check_load_close();
    check_progress();
    check_status();
    check_movie();
    check_saved();
}
