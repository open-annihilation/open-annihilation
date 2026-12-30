// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Recorded cases of the Crusades' answers, the map's fill and the crests.
#pragma once

#include "oa/test/reference_cases.hpp"

#include <cstdint>
#include <string_view>

// clang-format off

inline constexpr oa::test::ReferenceCases crusades_cases_file{"src/boneyards/kingdoms/crusades/tests/cases/crusades_cases.txt"};

enum ActivityBytesBuffer : int8_t { activity_bytes_list_bytes, activity_bytes_territories, activity_bytes_answer };

struct ActivityBytesCase {
    const char* name{};
    oa::test::Ref text{};
    oa::test::Ref list_bytes_refs[5]{};
    uint32_t territories_t0_owner{};
    int32_t territories_t0_side{};
    uint8_t territories_t0_count{};
    /// Bit pattern.
    uint32_t territories_t0_scale{};
    uint32_t territories_t1_owner{};
    int32_t territories_t1_side{};
    uint8_t territories_t1_count{};
    /// Bit pattern.
    uint32_t territories_t1_scale{};
    uint32_t territories_t2_owner{};
    int32_t territories_t2_side{};
    uint8_t territories_t2_count{};
    /// Bit pattern.
    uint32_t territories_t2_scale{};
    uint32_t territories_t3_owner{};
    int32_t territories_t3_side{};
    uint8_t territories_t3_count{};
    /// Bit pattern.
    uint32_t territories_t3_scale{};
    uint32_t territories_t4_owner{};
    int32_t territories_t4_side{};
    uint8_t territories_t4_count{};
    /// Bit pattern.
    uint32_t territories_t4_scale{};
    oa::test::Ref list_first{};
    oa::test::Ref list_end{};
    /// Index into activity_bytes_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& activity_bytes_cases = crusades_cases_file.cases<ActivityBytesCase, 4>("activity_bytes");
inline const auto& activity_bytes_changes = crusades_cases_file.changes<41>("activity_bytes");


enum ContestLineBuffer : int8_t { contest_line_console_bytes, contest_line_dialog_bytes, contest_line_list_bytes, contest_line_territories, contest_line_label, contest_line_methods_bytes, contest_line_bag_bytes };

struct ContestLineCase {
    const char* name{};
    uint32_t command{};
    oa::test::Ref bag{};
    oa::test::Ref console_bytes_label_f9{};
    oa::test::Ref console_bytes_label_fd{};
    oa::test::Ref console_bytes_label_101{};
    oa::test::Ref console_bytes_label_105{};
    oa::test::Ref console_bytes_label_109{};
    oa::test::Ref console_bytes_label_10d{};
    oa::test::Ref console_bytes_label_111{};
    int32_t console_bytes_selected{};
    oa::test::Ref console_bytes_dialog{};
    oa::test::Ref dialog_bytes_fields{};
    oa::test::Ref list_bytes_refs{};
    uint32_t territories_t0_id{};
    uint32_t territories_t0_forming{};
    uint32_t territories_t0_in_progress{};
    uint32_t territories_t0_chatting{};
    uint32_t territories_t0_minutes{};
    oa::test::Ref label_methods{};
    oa::test::Ref methods_bytes_set_text{};
    oa::test::Ref console{};
    oa::test::Ref list_first{};
    oa::test::Ref list_end{};
    uint32_t dialogs_open{};
    bool dialogs_open_written{};
    uint32_t dialogs_open_after{};
    /// Index into contest_line_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into contest_line_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ContestLineCalled : uint8_t { contest_line_calls_read_number, contest_line_calls_read_text, contest_line_calls_set_label, contest_line_calls_substring, contest_line_calls_assign_text, contest_line_calls_set_field, contest_line_calls_first_field };

inline const auto& contest_line_cases = crusades_cases_file.cases<ContestLineCase, 14>("contest_line");
inline const auto& contest_line_changes = crusades_cases_file.changes<112>("contest_line");
inline const auto& contest_line_calls = crusades_cases_file.calls<ContestLineCalled, 4, 224>("contest_line");


enum ContestDurationBuffer : int8_t { contest_duration_console_bytes, contest_duration_dialog_bytes, contest_duration_list_bytes, contest_duration_territories, contest_duration_label, contest_duration_methods_bytes, contest_duration_bag_bytes, contest_duration_text_bytes };

struct ContestDurationCase {
    const char* name{};
    uint32_t command{};
    oa::test::Ref bag{};
    oa::test::Ref console_bytes_label_f9{};
    oa::test::Ref console_bytes_label_fd{};
    oa::test::Ref console_bytes_label_101{};
    oa::test::Ref console_bytes_label_105{};
    oa::test::Ref console_bytes_label_109{};
    oa::test::Ref console_bytes_label_10d{};
    oa::test::Ref console_bytes_label_111{};
    int32_t console_bytes_selected{};
    oa::test::Ref console_bytes_dialog{};
    oa::test::Ref dialog_bytes_fields{};
    oa::test::Ref list_bytes_refs{};
    uint32_t territories_t0_id{};
    uint32_t territories_t0_forming{};
    uint32_t territories_t0_in_progress{};
    uint32_t territories_t0_chatting{};
    uint32_t territories_t0_minutes{};
    oa::test::Ref label_methods{};
    oa::test::Ref methods_bytes_set_text{};
    oa::test::Ref console{};
    oa::test::Ref list_first{};
    oa::test::Ref list_end{};
    uint32_t dialogs_open{};
    bool dialogs_open_written{};
    uint32_t dialogs_open_after{};
    /// Index into contest_duration_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into contest_duration_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ContestDurationCalled : uint8_t { contest_duration_calls_read_number, contest_duration_calls_read_text, contest_duration_calls_set_label, contest_duration_calls_substring, contest_duration_calls_set_field, contest_duration_calls_first_field, contest_duration_calls_grow_text, contest_duration_calls_tidy_text };

inline const auto& contest_duration_cases = crusades_cases_file.cases<ContestDurationCase, 14>("contest_duration");
inline const auto& contest_duration_changes = crusades_cases_file.changes<532>("contest_duration");
inline const auto& contest_duration_calls = crusades_cases_file.calls<ContestDurationCalled, 3, 182>("contest_duration");


enum CrestCharactersBuffer : int8_t { crest_characters_list_bytes, crest_characters_territories, crest_characters_answer };

struct CrestCharactersCase {
    const char* name{};
    int32_t start{};
    oa::test::Ref text{};
    oa::test::Ref list_bytes_refs[6]{};
    int8_t territories_t0_kind{};
    int32_t territories_t0_icon{};
    int32_t territories_t0_icon_colour{};
    int32_t territories_t0_shape{};
    int32_t territories_t0_primary{};
    int32_t territories_t0_secondary{};
    int8_t territories_t1_kind{};
    int32_t territories_t1_icon{};
    int32_t territories_t1_icon_colour{};
    int32_t territories_t1_shape{};
    int32_t territories_t1_primary{};
    int32_t territories_t1_secondary{};
    int8_t territories_t2_kind{};
    int32_t territories_t2_icon{};
    int32_t territories_t2_icon_colour{};
    int32_t territories_t2_shape{};
    int32_t territories_t2_primary{};
    int32_t territories_t2_secondary{};
    int8_t territories_t3_kind{};
    int32_t territories_t3_icon{};
    int32_t territories_t3_icon_colour{};
    int32_t territories_t3_shape{};
    int32_t territories_t3_primary{};
    int32_t territories_t3_secondary{};
    int8_t territories_t4_kind{};
    int32_t territories_t4_icon{};
    int32_t territories_t4_icon_colour{};
    int32_t territories_t4_shape{};
    int32_t territories_t4_primary{};
    int32_t territories_t4_secondary{};
    int8_t territories_t5_kind{};
    int32_t territories_t5_icon{};
    int32_t territories_t5_icon_colour{};
    int32_t territories_t5_shape{};
    int32_t territories_t5_primary{};
    int32_t territories_t5_secondary{};
    oa::test::Ref list_first{};
    oa::test::Ref list_end{};
    /// Index into crest_characters_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& crest_characters_cases = crusades_cases_file.cases<CrestCharactersCase, 4>("crest_characters");
inline const auto& crest_characters_changes = crusades_cases_file.changes<103>("crest_characters");


enum CrestLayerBuffer : int8_t { crest_layer_area, crest_layer_frame, crest_layer_surface, crest_layer_pixels, crest_layer_palette };

struct CrestLayerCase {
    const char* name{};
    uint32_t sequence{};
    int32_t colour{};
    oa::test::Ref area_at{};
    int32_t pitch{};
    uint32_t clip{};
    int32_t up{};
    uint16_t frame_width{};
    uint16_t frame_height{};
    int16_t frame_origin_x{};
    int16_t frame_origin_y{};
    uint32_t surface_pitch{};
    oa::test::Ref surface_pixels{};
    uint8_t pixels_indexes[48]{};
    /// Index into crest_layer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into crest_layer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CrestLayerCalled : uint8_t { crest_layer_calls_frame_of, crest_layer_calls_palette_of, crest_layer_calls_surface_size, crest_layer_calls_new_surface, crest_layer_calls_clear_surface, crest_layer_calls_draw_frame, crest_layer_calls_free_surface };

inline const auto& crest_layer_cases = crusades_cases_file.cases<CrestLayerCase, 6>("crest_layer");
inline const auto& crest_layer_changes = crusades_cases_file.changes<380>("crest_layer");
inline const auto& crest_layer_calls = crusades_cases_file.calls<CrestLayerCalled, 5, 42>("crest_layer");


enum FillTerritoryBuffer : int8_t { fill_territory_console_bytes, fill_territory_row_refs, fill_territory_pixels, fill_territory_companion_words, fill_territory_picture, fill_territory_index_bytes };

struct FillTerritoryCase {
    const char* name{};
    oa::test::Ref console_at{};
    uint32_t x{};
    uint32_t y{};
    uint32_t index{};
    oa::test::Ref picture_at{};
    oa::test::Ref console_bytes_companion{};
    uint32_t console_bytes_width{};
    uint32_t console_bytes_height{};
    oa::test::Ref console_bytes_rows{};
    oa::test::Ref row_refs_refs[6]{};
    uint16_t pixels_words[48]{};
    uint16_t companion_words_words[16]{};
    uint32_t picture_pitch{};
    uint32_t picture_colours[256]{};
    oa::test::Ref picture_indexes{};
    uint32_t result{};
    /// Index into fill_territory_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& fill_territory_cases = crusades_cases_file.cases<FillTerritoryCase, 12>("fill_territory");
inline const auto& fill_territory_changes = crusades_cases_file.changes<526>("fill_territory");


enum MapRacesBuffer : int8_t { map_races_console_bytes, map_races_dialog_bytes, map_races_list_bytes, map_races_territories, map_races_letters, map_races_heap_bytes, map_races_bag_bytes };

struct MapRacesCase {
    const char* name{};
    uint32_t command{};
    oa::test::Ref bag{};
    int32_t console_bytes_selected{};
    oa::test::Ref console_bytes_dialog{};
    oa::test::Ref dialog_bytes_fields{};
    oa::test::Ref list_bytes_refs{};
    uint32_t territories_t0_id{};
    uint32_t territories_t0_owner{};
    oa::test::Ref console{};
    oa::test::Ref list_first{};
    oa::test::Ref list_end{};
    uint32_t dialogs_open{};
    bool dialogs_open_written{};
    uint32_t dialogs_open_after{};
    /// Index into map_races_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into map_races_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MapRacesCalled : uint8_t { map_races_calls_read_number, map_races_calls_read_text, map_races_calls_free_memory, map_races_calls_show_map, map_races_calls_new_memory, map_races_calls_set_field, map_races_calls_first_field };

inline const auto& map_races_cases = crusades_cases_file.cases<MapRacesCase, 14>("map_races");
inline const auto& map_races_changes = crusades_cases_file.changes<550>("map_races");
inline const auto& map_races_calls = crusades_cases_file.calls<MapRacesCalled, 3, 271>("map_races");


enum MomentumLineBuffer : int8_t { momentum_line_console_bytes, momentum_line_dialog_bytes, momentum_line_list_bytes, momentum_line_territories, momentum_line_letters, momentum_line_heap_bytes, momentum_line_bag_bytes };

struct MomentumLineCase {
    const char* name{};
    uint32_t command{};
    oa::test::Ref bag{};
    oa::test::Ref console_bytes_dialog{};
    oa::test::Ref dialog_bytes_fields{};
    oa::test::Ref list_bytes_refs{};
    uint32_t territories_t0_id{};
    oa::test::Ref console{};
    oa::test::Ref list_first{};
    oa::test::Ref list_end{};
    uint32_t dialogs_open{};
    bool dialogs_open_written{};
    uint32_t dialogs_open_after{};
    /// Index into momentum_line_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into momentum_line_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MomentumLineCalled : uint8_t { momentum_line_calls_read_number, momentum_line_calls_read_text, momentum_line_calls_free_memory, momentum_line_calls_new_memory, momentum_line_calls_set_field, momentum_line_calls_first_field };

inline const auto& momentum_line_cases = crusades_cases_file.cases<MomentumLineCase, 11>("momentum_line");
inline const auto& momentum_line_changes = crusades_cases_file.changes<320>("momentum_line");
inline const auto& momentum_line_calls = crusades_cases_file.calls<MomentumLineCalled, 3, 349>("momentum_line");


enum WarEventBuffer : int8_t { war_event_type_text, war_event_console_bytes, war_event_list_bytes, war_event_territories, war_event_name_text, war_event_top_text, war_event_options, war_event_heap_bytes, war_event_bag_bytes };

struct WarEventCase {
    const char* name{};
    oa::test::Ref type{};
    oa::test::Ref bag{};
    oa::test::Ref list_bytes_refs[2]{};
    oa::test::Ref territories_t0_name{};
    uint32_t territories_t0_id{};
    oa::test::Ref territories_t1_name{};
    uint32_t territories_t1_id{};
    uint8_t options_tell{};
    oa::test::Ref console{};
    oa::test::Ref list_first{};
    oa::test::Ref list_end{};
    uint32_t war{};
    oa::test::Ref options_at{};
    bool war_written{};
    uint32_t war_after{};
    /// Index into war_event_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into war_event_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WarEventCalled : uint8_t { war_event_calls_read_number, war_event_calls_read_signed, war_event_calls_read_text, war_event_calls_free_memory, war_event_calls_new_memory, war_event_calls_tell_player, war_event_calls_show_box };

inline const auto& war_event_cases = crusades_cases_file.cases<WarEventCase, 10>("war_event");
inline const auto& war_event_changes = crusades_cases_file.changes<604>("war_event");
inline const auto& war_event_calls = crusades_cases_file.calls<WarEventCalled, 7, 63>("war_event");


enum ContestedLandBuffer : int8_t { contested_land_console_bytes, contested_land_lands, contested_land_list };

struct ContestedLandCase {
    const char* name{};
    oa::test::Ref console{};
    uint32_t from{};
    uint32_t lands_owner0{};
    uint8_t lands_battles0{};
    uint32_t lands_owner1{};
    uint8_t lands_battles1{};
    uint32_t lands_owner2{};
    uint8_t lands_battles2{};
    uint32_t lands_owner3{};
    uint8_t lands_battles3{};
    uint32_t lands_owner4{};
    uint8_t lands_battles4{};
    uint32_t lands_owner5{};
    uint8_t lands_battles5{};
    oa::test::Ref list_rows[6]{};
    oa::test::Ref first{};
    oa::test::Ref last{};
    /// Index into contested_land_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ContestedLandCalled : uint8_t { contested_land_calls_choose };

inline const auto& contested_land_cases = crusades_cases_file.cases<ContestedLandCase, 36>("contested_land");
inline const auto& contested_land_calls = crusades_cases_file.calls<ContestedLandCalled, 1, 34>("contested_land");


/// What each contest_line case set its last label to: the text was on the caller's stack.
inline constexpr const char* contest_line_texts[] = {
    "0d 0h 1m Contested",
    "0d 0h 59m Contested",
    "0d 1h 0m Contested",
    "0d 1h 1m Contested",
    "0d 23h 59m Contested",
    "1d 0h 0m Contested",
    "1d 0h 1m Contested",
    "1d 1h 1m Contested",
    "2d 0h 0m Contested",
    "6d 23h 59m Contested",
    "694d 10h 40m Contested",
    "1491308d 2h 7m Contested",
    "1491308d 2h 8m Contested",
    "2982616d 4h 15m Contested",
};

/// The activity text each activity_bytes case was given.
inline constexpr std::string_view activity_bytes_texts[] = {
    {"\x31\xff\x12\x80\xf0\x01\x00\x00\x6f\x7f", 10},
    {"\x21\x40\x92\xc8", 4},
    {"\x21\x40", 2},
    {"\x81\xfe", 2},
};

/// The crests text each crest_characters case was given.
inline constexpr std::string_view crest_characters_texts[] = {
    {"\x31\x32\x33\x34\x35\x36\x37\x30\x30\x41\x31\x42\x32\x43\x33\x31\x30\x30\x30\x30\x30\x30\x30\x30\x30\x3f\x33\x3e\x34\x3d\x35\x32", 32},
    {"\x31\x32\x33\x34\x35\x36\x37\x30\x30\x31\x32\x33", 12},
    {"\x31\x31\x31\x31\x31\x31\x31\x31\x32\x32\x32\x32\x32\x32\x32\x32\x30\x34\x31\x35\x33\x36\x32\x30\x31\x46\x30\x45\x39\x3a\x37\x31", 32},
    {"\x39\x39\x39\x39\x39\x39\x39\x39\x30\x37\x31\x38\x32\x39\x33\x31", 16},
};

/// The event type each war_event case was given.
inline constexpr std::string_view war_event_types[] = {
    {"\x45\x4f\x57\x5f\x54\x45\x52\x52\x4f\x52", 10},
    {"\x45\x4f\x57\x5f\x48\x4f\x4e\x4f\x52", 9},
    {"\x42\x4f\x57", 3},
    {"\x65\x6f\x77\x5f\x68\x6f\x6e\x6f\x72", 9},
    {"\x45\x4f\x57\x5f\x54\x45\x52\x52\x4f\x52", 10},
    {"\x45\x4f\x57", 3},
    {"\x54\x43", 2},
    {"\x54\x43", 2},
    {"\x54\x43", 2},
    {"\x54\x43", 2},
};

/// The side each war_event case was given for the holder of top honors.
inline constexpr int32_t war_event_sides[] = {0, 0, 0, 0, 0, 0, 1, 2, 0, 3};

// clang-format on
