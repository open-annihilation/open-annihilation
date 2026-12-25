// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Installed Adventure panels, their child controls and the chapter boundaries.
#include "oa/kingdoms/ui/screens_campaign.hpp"

#include "oa/kingdoms/ui/screens_campaign/briefing.hpp"
#include "oa/kingdoms/ui/ingame_menus/battle_menus.hpp"
#include "../src/controls.hpp"
#include "oa/test/check.hpp"
#include <fstream>
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>
#include <random>

namespace {
using namespace oa::kingdoms::ui::screens_campaign;
using oa::kingdoms::oa_ref32;
namespace frontend = oa::kingdoms::ui::frontend;

// Reference cases, generated: set jssxjmvnwh, 5 cases. Do not edit by hand.
enum OpenBookBuffer : int8_t {
    open_book_panel,
    open_book_picture,
    open_book_methods,
    open_book_frames,
    open_book_layer,
    open_book_gaf,
    open_book_sequence,
    open_book_button,
    open_book_word
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenBookRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OpenBookCase {
    const char* name{};
    OpenBookRef self{};
    int32_t mode{};
    uint8_t panel_pending{};
    int32_t panel_stored{};
    OpenBookRef picture_methods{};
    OpenBookRef picture_frames{};
    uint32_t methods_set{};
    OpenBookRef frames_first{};
    /// Index into open_book_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_book_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OpenBookCase open_book_cases[] = {
    {"initial", {open_book_panel, 0}, 0, 0u, -1, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0, 8, 0, 3},
    {"return", {open_book_panel, 0}, 1, 0u, 0, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 8, 5, 3, 3},
    {"picture0",
     {open_book_panel, 0},
     0,
     0u,
     -1,
     {open_book_methods, 0},
     {open_book_frames, 0},
     11743504u,
     {open_book_layer, 0},
     13,
     8,
     6,
     13},
    {"picture1",
     {open_book_panel, 0},
     1,
     0u,
     -1,
     {open_book_methods, 0},
     {open_book_frames, 0},
     11743504u,
     {open_book_layer, 0},
     21,
     8,
     19,
     16},
    {"missing-button",
     {open_book_panel, 0},
     1,
     0u,
     -1,
     {open_book_methods, 0},
     {open_book_frames, 0},
     11743504u,
     {open_book_layer, 0},
     29,
     8,
     35,
     14},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OpenBookChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr OpenBookChange open_book_changes[] = {
    {open_book_panel, 0, 0x10},   {open_book_panel, 1, 0x99},   {open_book_panel, 2, 0xa8},
    {open_book_panel, 153, 0x01}, {open_book_panel, 154, 0x00}, {open_book_panel, 155, 0x00},
    {open_book_panel, 156, 0x00}, {open_book_panel, 157, 0x00}, {open_book_panel, 0, 0x10},
    {open_book_panel, 1, 0x99},   {open_book_panel, 2, 0xa8},   {open_book_panel, 153, 0x01},
    {open_book_panel, 154, 0x01}, {open_book_panel, 0, 0x10},   {open_book_panel, 1, 0x99},
    {open_book_panel, 2, 0xa8},   {open_book_panel, 153, 0x01}, {open_book_panel, 154, 0x00},
    {open_book_panel, 155, 0x00}, {open_book_panel, 156, 0x00}, {open_book_panel, 157, 0x00},
    {open_book_panel, 0, 0x10},   {open_book_panel, 1, 0x99},   {open_book_panel, 2, 0xa8},
    {open_book_panel, 153, 0x01}, {open_book_panel, 154, 0x01}, {open_book_panel, 155, 0x00},
    {open_book_panel, 156, 0x00}, {open_book_panel, 157, 0x00}, {open_book_panel, 0, 0x10},
    {open_book_panel, 1, 0x99},   {open_book_panel, 2, 0xa8},   {open_book_panel, 153, 0x01},
    {open_book_panel, 154, 0x01}, {open_book_panel, 155, 0x00}, {open_book_panel, 156, 0x00},
    {open_book_panel, 157, 0x00},
};

enum OpenBookCalled : uint8_t {
    open_book_calls_open,
    open_book_calls_find,
    open_book_calls_multiple,
    open_book_calls_begin,
    open_book_calls_bind,
    open_book_calls_parts,
    open_book_calls_count,
    open_book_calls_resize,
    open_book_calls_set,
    open_book_calls_free,
    open_book_calls_end,
    open_book_calls_lookup,
    open_book_calls_help
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenBookCall {
    OpenBookCalled called{};
    uint8_t argument_count{};
    OpenBookRef arguments[5]{};
    OpenBookRef result{};
};

inline constexpr OpenBookCall open_book_calls[] = {
    {open_book_calls_open, 3, {{open_book_panel, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {open_book_calls_find, 3, {{open_book_panel, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {open_book_calls_multiple, 1, {{-3, 0}}, {-1, 0}},
    {open_book_calls_open, 3, {{open_book_panel, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {open_book_calls_find, 3, {{open_book_panel, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {open_book_calls_multiple, 1, {{-3, 0}}, {-1, 0}},
    {open_book_calls_open, 3, {{open_book_panel, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {open_book_calls_find, 3, {{open_book_panel, 0}, {-3, 0}, {-3, 0}}, {open_book_picture, 0}},
    {open_book_calls_begin, 1, {{-1, 0}}, {-1, 0}},
    {open_book_calls_bind, 1, {{-1, 0}}, {-1, 0}},
    {open_book_calls_parts, 5, {{open_book_layer, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {open_book_calls_count,
     4,
     {{open_book_sequence, 0}, {open_book_gaf, 0}, {open_book_sequence, 0}, {-1, 0}},
     {-1, 52}},
    {open_book_calls_resize, 2, {{open_book_picture, 0}, {-1, 52}}, {-1, 0}},
    {open_book_calls_set,
     5,
     {{open_book_picture, 0}, {open_book_gaf, 0}, {open_book_sequence, 0}, {-1, 0}, {-1, 9}},
     {-1, 0}},
    {open_book_calls_free, 1, {{open_book_gaf, 0}}, {-1, 0}},
    {open_book_calls_free, 1, {{open_book_sequence, 0}}, {-1, 0}},
    {open_book_calls_begin, 1, {{open_book_picture, 0}}, {-1, 0}},
    {open_book_calls_end, 1, {{-1, 0}}, {-1, 0}},
    {open_book_calls_multiple, 1, {{-3, 0}}, {-1, 0}},
    {open_book_calls_open, 3, {{open_book_panel, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {open_book_calls_find, 3, {{open_book_panel, 0}, {-3, 0}, {-3, 0}}, {open_book_picture, 0}},
    {open_book_calls_begin, 1, {{-1, 0}}, {-1, 0}},
    {open_book_calls_bind, 1, {{-1, 0}}, {-1, 0}},
    {open_book_calls_parts, 5, {{open_book_layer, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {open_book_calls_count,
     4,
     {{open_book_sequence, 0}, {open_book_gaf, 0}, {open_book_sequence, 0}, {-1, 0}},
     {-1, 52}},
    {open_book_calls_resize, 2, {{open_book_picture, 0}, {-1, 52}}, {-1, 0}},
    {open_book_calls_set,
     5,
     {{open_book_picture, 0}, {open_book_gaf, 0}, {open_book_sequence, 0}, {-1, 0}, {-1, 9}},
     {-1, 0}},
    {open_book_calls_free, 1, {{open_book_gaf, 0}}, {-1, 0}},
    {open_book_calls_free, 1, {{open_book_sequence, 0}}, {-1, 0}},
    {open_book_calls_begin, 1, {{open_book_picture, 0}}, {-1, 0}},
    {open_book_calls_end, 1, {{-1, 0}}, {-1, 0}},
    {open_book_calls_multiple, 1, {{-3, 0}}, {-1, 1}},
    {open_book_calls_find, 3, {{open_book_panel, 0}, {-3, 0}, {-3, 0}}, {open_book_button, 0}},
    {open_book_calls_lookup, 1, {{-3, 0}}, {open_book_word, 0}},
    {open_book_calls_help, 2, {{open_book_button, 0}, {open_book_word, 0}}, {-1, 0}},
    {open_book_calls_open, 3, {{open_book_panel, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {open_book_calls_find, 3, {{open_book_panel, 0}, {-3, 0}, {-3, 0}}, {open_book_picture, 0}},
    {open_book_calls_begin, 1, {{-1, 0}}, {-1, 0}},
    {open_book_calls_bind, 1, {{-1, 0}}, {-1, 0}},
    {open_book_calls_parts, 5, {{open_book_layer, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {open_book_calls_count,
     4,
     {{open_book_sequence, 0}, {open_book_gaf, 0}, {open_book_sequence, 0}, {-1, 0}},
     {-1, 52}},
    {open_book_calls_resize, 2, {{open_book_picture, 0}, {-1, 52}}, {-1, 0}},
    {open_book_calls_set,
     5,
     {{open_book_picture, 0}, {open_book_gaf, 0}, {open_book_sequence, 0}, {-1, 0}, {-1, 9}},
     {-1, 0}},
    {open_book_calls_free, 1, {{open_book_gaf, 0}}, {-1, 0}},
    {open_book_calls_free, 1, {{open_book_sequence, 0}}, {-1, 0}},
    {open_book_calls_begin, 1, {{open_book_picture, 0}}, {-1, 0}},
    {open_book_calls_end, 1, {{-1, 0}}, {-1, 0}},
    {open_book_calls_multiple, 1, {{-3, 0}}, {-1, 1}},
    {open_book_calls_find, 3, {{open_book_panel, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
};

// End of reference cases jssxjmvnwh.
// Reference cases, generated: set jyvrpgmmhs, 4 cases. Do not edit by hand.
enum BookButtonsBuffer : int8_t {
    book_buttons_dialog,
    book_buttons_event,
    book_buttons_button,
    book_buttons_label,
    book_buttons_table,
    book_buttons_ada,
    book_buttons_realm,
    book_buttons_mission,
    book_buttons_other,
    book_buttons_pair,
    book_buttons_popup,
    book_buttons_shelf,
    book_buttons_head,
    book_buttons_first,
    book_buttons_last,
    book_buttons_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BookButtonsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BookButtonsCase {
    const char* name{};
    BookButtonsRef self{};
    BookButtonsRef click{};
    int32_t event_kind{};
    BookButtonsRef event_choice{};
    BookButtonsRef pair_player{};
    BookButtonsRef pair_campaign{};
    uint32_t shelf_count{};
    BookButtonsRef shelf_current{};
    BookButtonsRef first_name{};
    int32_t game_phase{};
    BookButtonsRef active{};
    BookButtonsRef books{};
    BookButtonsRef account{};
    uint32_t length{};
    uint32_t capacity{};
    uint32_t empty{};
    bool length_written{};
    uint32_t length_after{};
    /// Index into book_buttons_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into book_buttons_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BookButtonsCase book_buttons_cases[] = {
    {"PreviousPage",
     {book_buttons_dialog, 0},
     {book_buttons_event, 0},
     2,
     {-1, 0},
     {book_buttons_ada, 0},
     {book_buttons_realm, 0},
     2u,
     {book_buttons_first, 0},
     {book_buttons_mission, 0},
     1,
     {book_buttons_game, 0},
     {book_buttons_shelf, 0},
     {book_buttons_ada, 0},
     3u,
     3u,
     4294967295u,
     false,
     0,
     0,
     0,
     0,
     1},
    {"NextPage",
     {book_buttons_dialog, 0},
     {book_buttons_event, 0},
     2,
     {-1, 0},
     {book_buttons_ada, 0},
     {book_buttons_realm, 0},
     2u,
     {book_buttons_first, 0},
     {book_buttons_mission, 0},
     1,
     {book_buttons_game, 0},
     {book_buttons_shelf, 0},
     {book_buttons_ada, 0},
     3u,
     3u,
     4294967295u,
     false,
     0,
     0,
     1,
     1,
     2},
    {"NextPage",
     {book_buttons_dialog, 0},
     {book_buttons_event, 0},
     2,
     {-1, 0},
     {book_buttons_ada, 0},
     {book_buttons_realm, 0},
     2u,
     {book_buttons_last, 0},
     {book_buttons_mission, 0},
     1,
     {book_buttons_game, 0},
     {book_buttons_shelf, 0},
     {book_buttons_ada, 0},
     3u,
     3u,
     4294967295u,
     false,
     0,
     1,
     0,
     3,
     1},
    {"PreviousPage",
     {book_buttons_dialog, 0},
     {book_buttons_event, 0},
     2,
     {-1, 0},
     {book_buttons_ada, 0},
     {book_buttons_realm, 0},
     2u,
     {book_buttons_last, 0},
     {book_buttons_mission, 0},
     1,
     {book_buttons_game, 0},
     {book_buttons_shelf, 0},
     {book_buttons_ada, 0},
     3u,
     3u,
     4294967295u,
     false,
     0,
     1,
     1,
     4,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BookButtonsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BookButtonsChange book_buttons_changes[] = {
    {book_buttons_shelf, 37, 0x20},
    {book_buttons_shelf, 37, 0x1f},
};

enum BookButtonsCalled : uint8_t {
    book_buttons_calls_chapter,
    book_buttons_calls_refresh,
    book_buttons_calls_load,
    book_buttons_calls_multiple,
    book_buttons_calls_allocate,
    book_buttons_calls_choose,
    book_buttons_calls_make,
    book_buttons_calls_menu,
    book_buttons_calls_saved,
    book_buttons_calls_single,
    book_buttons_calls_key,
    book_buttons_calls_display,
    book_buttons_calls_prepare,
    book_buttons_calls_arm,
    book_buttons_calls_campaign,
    book_buttons_calls_map,
    book_buttons_calls_setup,
    book_buttons_calls_start,
    book_buttons_calls_phase,
    book_buttons_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BookButtonsCall {
    BookButtonsCalled called{};
    uint8_t argument_count{};
    BookButtonsRef arguments[1]{};
    BookButtonsRef result{};
};

inline constexpr BookButtonsCall book_buttons_calls[] = {
    {book_buttons_calls_refresh, 1, {{book_buttons_dialog, 0}}, {-1, 0}},
    {book_buttons_calls_chapter, 1, {{book_buttons_dialog, 0}}, {-1, 0}},
    {book_buttons_calls_refresh, 1, {{book_buttons_dialog, 0}}, {-1, 0}},
    {book_buttons_calls_refresh, 1, {{book_buttons_dialog, 0}}, {-1, 0}},
    {book_buttons_calls_chapter, 1, {{book_buttons_dialog, 0}}, {-1, 0}},
    {book_buttons_calls_refresh, 1, {{book_buttons_dialog, 0}}, {-1, 0}},
};
// End of reference cases jyvrpgmmhs.

// Reference cases, generated: set rjtzpwmnms, 11 cases. Do not edit by hand.
enum ChapterPictureBuffer : int8_t {
    chapter_picture_panel,
    chapter_picture_shelf,
    chapter_picture_mission,
    chapter_picture_picture,
    chapter_picture_number,
    chapter_picture_title,
    chapter_picture_methods,
    chapter_picture_game,
    chapter_picture_scenario,
    chapter_picture_key,
    chapter_picture_translation,
    chapter_picture_suffix
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChapterPictureRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ChapterPictureCase {
    const char* name{};
    ChapterPictureRef self{};
    int32_t mission_page{};
    ChapterPictureRef mission_key{};
    int32_t picture_frames{};
    ChapterPictureRef number_methods{};
    ChapterPictureRef title_methods{};
    ChapterPictureRef game_mission{};
    ChapterPictureRef active{};
    uint8_t balance{};
    /// Index into chapter_picture_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ChapterPictureCase chapter_picture_cases[] = {
    {"book",
     {chapter_picture_panel, 0},
     0,
     {chapter_picture_key, 0},
     80,
     {chapter_picture_methods, 0},
     {chapter_picture_methods, 0},
     {chapter_picture_scenario, 0},
     {chapter_picture_game, 0},
     0u,
     0,
     18},
    {"book2",
     {chapter_picture_panel, 0},
     1,
     {chapter_picture_key, 0},
     80,
     {chapter_picture_methods, 0},
     {chapter_picture_methods, 0},
     {chapter_picture_scenario, 0},
     {chapter_picture_game, 0},
     1u,
     18,
     19},
    {"iron",
     {chapter_picture_panel, 0},
     0,
     {chapter_picture_key, 0},
     80,
     {chapter_picture_methods, 0},
     {chapter_picture_methods, 0},
     {chapter_picture_scenario, 0},
     {chapter_picture_game, 0},
     0u,
     37,
     14},
    {"iron2",
     {chapter_picture_panel, 0},
     1,
     {chapter_picture_key, 0},
     80,
     {chapter_picture_methods, 0},
     {chapter_picture_methods, 0},
     {chapter_picture_scenario, 0},
     {chapter_picture_game, 0},
     1u,
     51,
     15},
    {"book-short",
     {chapter_picture_panel, 0},
     0,
     {chapter_picture_key, 0},
     1,
     {chapter_picture_methods, 0},
     {chapter_picture_methods, 0},
     {chapter_picture_scenario, 0},
     {chapter_picture_game, 0},
     0u,
     66,
     18},
    {"iron-short",
     {chapter_picture_panel, 0},
     0,
     {chapter_picture_key, 0},
     50,
     {chapter_picture_methods, 0},
     {chapter_picture_methods, 0},
     {chapter_picture_scenario, 0},
     {chapter_picture_game, 0},
     1u,
     84,
     15},
    {"other",
     {chapter_picture_panel, 0},
     0,
     {chapter_picture_key, 0},
     50,
     {chapter_picture_methods, 0},
     {chapter_picture_methods, 0},
     {chapter_picture_scenario, 0},
     {chapter_picture_game, 0},
     0u,
     99,
     18},
    {"other-short",
     {chapter_picture_panel, 0},
     0,
     {chapter_picture_key, 0},
     49,
     {chapter_picture_methods, 0},
     {chapter_picture_methods, 0},
     {chapter_picture_scenario, 0},
     {chapter_picture_game, 0},
     1u,
     117,
     19},
    {"iron-alt",
     {chapter_picture_panel, 0},
     0,
     {chapter_picture_key, 0},
     51,
     {chapter_picture_methods, 0},
     {chapter_picture_methods, 0},
     {chapter_picture_scenario, 0},
     {chapter_picture_game, 0},
     0u,
     136,
     16},
    {"book-twelve",
     {chapter_picture_panel, 0},
     11,
     {chapter_picture_key, 0},
     80,
     {chapter_picture_methods, 0},
     {chapter_picture_methods, 0},
     {chapter_picture_scenario, 0},
     {chapter_picture_game, 0},
     1u,
     152,
     19},
    {"iron-twelve",
     {chapter_picture_panel, 0},
     11,
     {chapter_picture_key, 0},
     61,
     {chapter_picture_methods, 0},
     {chapter_picture_methods, 0},
     {chapter_picture_scenario, 0},
     {chapter_picture_game, 0},
     0u,
     171,
     14},
};

enum ChapterPictureCalled : uint8_t {
    chapter_picture_calls_book,
    chapter_picture_calls_chapter,
    chapter_picture_calls_find,
    chapter_picture_calls_match,
    chapter_picture_calls_display,
    chapter_picture_calls_caption,
    chapter_picture_calls_selection,
    chapter_picture_calls_bind,
    chapter_picture_calls_name,
    chapter_picture_calls_lookup
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ChapterPictureCall {
    ChapterPictureCalled called{};
    uint8_t argument_count{};
    ChapterPictureRef arguments[3]{};
    ChapterPictureRef result{};
};

inline constexpr ChapterPictureCall chapter_picture_calls[] = {
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_chapter, 1, {{chapter_picture_shelf, 0}}, {chapter_picture_mission, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-1, 0}},
     {chapter_picture_number, 0}},
    {chapter_picture_calls_caption, 3, {{chapter_picture_number, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 1}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 1}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_picture, 0}},
    {chapter_picture_calls_display, 2, {{chapter_picture_picture, 0}, {-1, 1}}, {-1, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_title, 0}},
    {chapter_picture_calls_selection, 0, {}, {chapter_picture_mission, 0}},
    {chapter_picture_calls_bind,
     2,
     {{chapter_picture_scenario, 0}, {chapter_picture_key, 0}},
     {-1, 0}},
    {chapter_picture_calls_name, 1, {{chapter_picture_scenario, 0}}, {chapter_picture_key, 0}},
    {chapter_picture_calls_lookup, 1, {{chapter_picture_key, 0}}, {chapter_picture_translation, 0}},
    {chapter_picture_calls_caption,
     3,
     {{chapter_picture_title, 0}, {chapter_picture_translation, 0}, {-1, 21}},
     {-1, 0}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_chapter, 1, {{chapter_picture_shelf, 0}}, {chapter_picture_mission, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-1, 0}},
     {chapter_picture_number, 0}},
    {chapter_picture_calls_caption, 3, {{chapter_picture_number, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 1}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 1}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_picture, 0}},
    {chapter_picture_calls_display, 2, {{chapter_picture_picture, 0}, {-1, 2}}, {-1, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_title, 0}},
    {chapter_picture_calls_selection, 0, {}, {chapter_picture_mission, 0}},
    {chapter_picture_calls_bind,
     2,
     {{chapter_picture_scenario, 0}, {chapter_picture_key, 0}},
     {-1, 0}},
    {chapter_picture_calls_name, 1, {{chapter_picture_scenario, 0}}, {chapter_picture_key, 0}},
    {chapter_picture_calls_lookup, 1, {{chapter_picture_key, 0}}, {chapter_picture_translation, 0}},
    {chapter_picture_calls_lookup, 1, {{-3, 0}}, {chapter_picture_suffix, 0}},
    {chapter_picture_calls_caption, 3, {{chapter_picture_title, 0}, {-2, 0}, {-1, 21}}, {-1, 0}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_chapter, 1, {{chapter_picture_shelf, 0}}, {chapter_picture_mission, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-1, 0}},
     {chapter_picture_number, 0}},
    {chapter_picture_calls_caption, 3, {{chapter_picture_number, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_picture, 0}},
    {chapter_picture_calls_display, 2, {{chapter_picture_picture, 0}, {-1, 50}}, {-1, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_title, 0}},
    {chapter_picture_calls_selection, 0, {}, {chapter_picture_mission, 0}},
    {chapter_picture_calls_bind,
     2,
     {{chapter_picture_scenario, 0}, {chapter_picture_key, 0}},
     {-1, 0}},
    {chapter_picture_calls_name, 1, {{chapter_picture_scenario, 0}}, {chapter_picture_key, 0}},
    {chapter_picture_calls_lookup, 1, {{chapter_picture_key, 0}}, {chapter_picture_translation, 0}},
    {chapter_picture_calls_caption,
     3,
     {{chapter_picture_title, 0}, {chapter_picture_translation, 0}, {-1, 21}},
     {-1, 0}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_chapter, 1, {{chapter_picture_shelf, 0}}, {chapter_picture_mission, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-1, 0}},
     {chapter_picture_number, 0}},
    {chapter_picture_calls_caption, 3, {{chapter_picture_number, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_picture, 0}},
    {chapter_picture_calls_display, 2, {{chapter_picture_picture, 0}, {-1, 51}}, {-1, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_title, 0}},
    {chapter_picture_calls_selection, 0, {}, {chapter_picture_mission, 0}},
    {chapter_picture_calls_bind,
     2,
     {{chapter_picture_scenario, 0}, {chapter_picture_key, 0}},
     {-1, 0}},
    {chapter_picture_calls_name, 1, {{chapter_picture_scenario, 0}}, {chapter_picture_key, 0}},
    {chapter_picture_calls_lookup, 1, {{chapter_picture_key, 0}}, {chapter_picture_translation, 0}},
    {chapter_picture_calls_lookup, 1, {{-3, 0}}, {chapter_picture_suffix, 0}},
    {chapter_picture_calls_caption, 3, {{chapter_picture_title, 0}, {-2, 0}, {-1, 21}}, {-1, 0}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_chapter, 1, {{chapter_picture_shelf, 0}}, {chapter_picture_mission, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-1, 0}},
     {chapter_picture_number, 0}},
    {chapter_picture_calls_caption, 3, {{chapter_picture_number, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 1}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 1}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_picture, 0}},
    {chapter_picture_calls_display, 2, {{chapter_picture_picture, 0}, {-1, 0}}, {-1, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_title, 0}},
    {chapter_picture_calls_selection, 0, {}, {chapter_picture_mission, 0}},
    {chapter_picture_calls_bind,
     2,
     {{chapter_picture_scenario, 0}, {chapter_picture_key, 0}},
     {-1, 0}},
    {chapter_picture_calls_name, 1, {{chapter_picture_scenario, 0}}, {chapter_picture_key, 0}},
    {chapter_picture_calls_lookup, 1, {{chapter_picture_key, 0}}, {chapter_picture_translation, 0}},
    {chapter_picture_calls_caption,
     3,
     {{chapter_picture_title, 0}, {chapter_picture_translation, 0}, {-1, 21}},
     {-1, 0}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_chapter, 1, {{chapter_picture_shelf, 0}}, {chapter_picture_mission, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-1, 0}},
     {chapter_picture_number, 0}},
    {chapter_picture_calls_caption, 3, {{chapter_picture_number, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_picture, 0}},
    {chapter_picture_calls_display, 2, {{chapter_picture_picture, 0}, {-1, 0}}, {-1, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_title, 0}},
    {chapter_picture_calls_selection, 0, {}, {chapter_picture_mission, 0}},
    {chapter_picture_calls_bind,
     2,
     {{chapter_picture_scenario, 0}, {chapter_picture_key, 0}},
     {-1, 0}},
    {chapter_picture_calls_name, 1, {{chapter_picture_scenario, 0}}, {chapter_picture_key, 0}},
    {chapter_picture_calls_lookup, 1, {{chapter_picture_key, 0}}, {chapter_picture_translation, 0}},
    {chapter_picture_calls_lookup, 1, {{-3, 0}}, {chapter_picture_suffix, 0}},
    {chapter_picture_calls_caption, 3, {{chapter_picture_title, 0}, {-2, 0}, {-1, 21}}, {-1, 0}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_chapter, 1, {{chapter_picture_shelf, 0}}, {chapter_picture_mission, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-1, 0}},
     {chapter_picture_number, 0}},
    {chapter_picture_calls_caption, 3, {{chapter_picture_number, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 1}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 1}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 1}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_picture, 0}},
    {chapter_picture_calls_display, 2, {{chapter_picture_picture, 0}, {-1, 49}}, {-1, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_title, 0}},
    {chapter_picture_calls_selection, 0, {}, {chapter_picture_mission, 0}},
    {chapter_picture_calls_bind,
     2,
     {{chapter_picture_scenario, 0}, {chapter_picture_key, 0}},
     {-1, 0}},
    {chapter_picture_calls_name, 1, {{chapter_picture_scenario, 0}}, {chapter_picture_key, 0}},
    {chapter_picture_calls_lookup, 1, {{chapter_picture_key, 0}}, {chapter_picture_translation, 0}},
    {chapter_picture_calls_caption,
     3,
     {{chapter_picture_title, 0}, {chapter_picture_translation, 0}, {-1, 21}},
     {-1, 0}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_chapter, 1, {{chapter_picture_shelf, 0}}, {chapter_picture_mission, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-1, 0}},
     {chapter_picture_number, 0}},
    {chapter_picture_calls_caption, 3, {{chapter_picture_number, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 1}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 1}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 1}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_picture, 0}},
    {chapter_picture_calls_display, 2, {{chapter_picture_picture, 0}, {-1, 0}}, {-1, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_title, 0}},
    {chapter_picture_calls_selection, 0, {}, {chapter_picture_mission, 0}},
    {chapter_picture_calls_bind,
     2,
     {{chapter_picture_scenario, 0}, {chapter_picture_key, 0}},
     {-1, 0}},
    {chapter_picture_calls_name, 1, {{chapter_picture_scenario, 0}}, {chapter_picture_key, 0}},
    {chapter_picture_calls_lookup, 1, {{chapter_picture_key, 0}}, {chapter_picture_translation, 0}},
    {chapter_picture_calls_lookup, 1, {{-3, 0}}, {chapter_picture_suffix, 0}},
    {chapter_picture_calls_caption, 3, {{chapter_picture_title, 0}, {-2, 0}, {-1, 21}}, {-1, 0}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_chapter, 1, {{chapter_picture_shelf, 0}}, {chapter_picture_mission, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-1, 0}},
     {chapter_picture_number, 0}},
    {chapter_picture_calls_caption, 3, {{chapter_picture_number, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 1}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_picture, 0}},
    {chapter_picture_calls_display, 2, {{chapter_picture_picture, 0}, {-1, 50}}, {-1, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_title, 0}},
    {chapter_picture_calls_selection, 0, {}, {chapter_picture_mission, 0}},
    {chapter_picture_calls_bind,
     2,
     {{chapter_picture_scenario, 0}, {chapter_picture_key, 0}},
     {-1, 0}},
    {chapter_picture_calls_name, 1, {{chapter_picture_scenario, 0}}, {chapter_picture_key, 0}},
    {chapter_picture_calls_lookup, 1, {{chapter_picture_key, 0}}, {chapter_picture_translation, 0}},
    {chapter_picture_calls_caption,
     3,
     {{chapter_picture_title, 0}, {chapter_picture_translation, 0}, {-1, 21}},
     {-1, 0}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_chapter, 1, {{chapter_picture_shelf, 0}}, {chapter_picture_mission, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-1, 0}},
     {chapter_picture_number, 0}},
    {chapter_picture_calls_caption, 3, {{chapter_picture_number, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 1}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 1}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_picture, 0}},
    {chapter_picture_calls_display, 2, {{chapter_picture_picture, 0}, {-1, 12}}, {-1, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_title, 0}},
    {chapter_picture_calls_selection, 0, {}, {chapter_picture_mission, 0}},
    {chapter_picture_calls_bind,
     2,
     {{chapter_picture_scenario, 0}, {chapter_picture_key, 0}},
     {-1, 0}},
    {chapter_picture_calls_name, 1, {{chapter_picture_scenario, 0}}, {chapter_picture_key, 0}},
    {chapter_picture_calls_lookup, 1, {{chapter_picture_key, 0}}, {chapter_picture_translation, 0}},
    {chapter_picture_calls_lookup, 1, {{-3, 0}}, {chapter_picture_suffix, 0}},
    {chapter_picture_calls_caption, 3, {{chapter_picture_title, 0}, {-2, 0}, {-1, 21}}, {-1, 0}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_chapter, 1, {{chapter_picture_shelf, 0}}, {chapter_picture_mission, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-1, 0}},
     {chapter_picture_number, 0}},
    {chapter_picture_calls_caption, 3, {{chapter_picture_number, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {chapter_picture_calls_book, 0, {}, {chapter_picture_shelf, 0}},
    {chapter_picture_calls_match, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_picture, 0}},
    {chapter_picture_calls_display, 2, {{chapter_picture_picture, 0}, {-1, 0}}, {-1, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_title, 0}},
    {chapter_picture_calls_selection, 0, {}, {chapter_picture_mission, 0}},
    {chapter_picture_calls_bind,
     2,
     {{chapter_picture_scenario, 0}, {chapter_picture_key, 0}},
     {-1, 0}},
    {chapter_picture_calls_name, 1, {{chapter_picture_scenario, 0}}, {chapter_picture_key, 0}},
    {chapter_picture_calls_lookup, 1, {{chapter_picture_key, 0}}, {chapter_picture_translation, 0}},
    {chapter_picture_calls_caption,
     3,
     {{chapter_picture_title, 0}, {chapter_picture_translation, 0}, {-1, 21}},
     {-1, 0}},
};
// End of reference cases rjtzpwmnms.

/// Finds a control by its installed name, failing a missing binding.
Widget& control(Widget& root, std::string_view name) {
    auto* found = find_control(root, name);
    OA_CHECK(found != nullptr);
    if (!found)
        throw std::runtime_error(std::string(name));
    return *found;
}

/// Reads the caption that will be drawn.
std::string shown(Widget& root, std::string_view name) {
    const auto& widget = control(root, name);
    return widget.texts.at(static_cast<size_t>(widget.state)).text.text;
}

/// Checks each chapter's number, picture and title in order, including short sequences.
void chapter_pictures(const std::filesystem::path& folder, const oa::AssetStore& store) {
    struct Captions {
        std::string_view number;
        std::string_view title;
    };

    // The two caption arguments in each case, in the same order as the calls below.
    constexpr Captions captions[] = {
        {"1", "Title"},
        {"2", "Title (Crusades Balance)"},
        {"1", "Title"},
        {"2", "Title (Crusades Balance)"},
        {"1", "Title"},
        {"1", "Title (Crusades Balance)"},
        {"1", "Title"},
        {"1", "Title (Crusades Balance)"},
        {"1", "Title"},
        {"12", "Title (Crusades Balance)"},
        {"12", "Title"},
    };
    static_assert(std::size(captions) == std::size(chapter_picture_cases));
    auto match = std::make_unique<oa::kingdoms::KingdomsGame>();
    Adventure game(store, *match);
    game.open(folder);
    for (size_t i = 0; i < std::size(chapter_picture_cases); ++i) {
        const auto& c = chapter_picture_cases[i];
        const auto name = std::string_view(c.name);
        const auto file = name.starts_with("other")  ? "Unknown.tdf"
                          : name == "iron-alt"       ? "IPalt.tdf"
                          : name.starts_with("iron") ? "The Iron Plague.tdf"
                                                     : "Book of Darien.tdf";
        auto book = game.book;
        auto& picture = control(book, "ChapterImage");
        picture.state_count = c.picture_frames;
        auto label = [&](const char* id) -> auto& {
            auto& item = control(book, id);
            return item.texts.at(static_cast<size_t>(item.state));
        };
        auto& number = label("ChapterNumber");
        auto& title = label("ChapterText");
        number.alignment = title.alignment = -1;
        tdf_load_campaign_chapter(
            book, file, c.mission_page, "Title", c.balance ? "Crusades Balance" : ""
        );

        const auto calls = std::span{chapter_picture_calls}.subspan(c.first_call, c.call_count);
        constexpr ChapterPictureBuffer targets[] = {
            chapter_picture_number, chapter_picture_picture, chapter_picture_title
        };
        size_t finds = 0;
        size_t writes = 0;
        for (const auto& call : calls) {
            if (call.called == chapter_picture_calls_find) {
                OA_CHECK(call.arguments[0].buffer == chapter_picture_panel);
                OA_CHECK(finds < std::size(targets) && call.result.buffer == targets[finds]);
                ++finds;
            } else if (call.called == chapter_picture_calls_display) {
                OA_CHECK(writes == 1 && finds == 2);
                OA_CHECK(call.arguments[0].buffer == chapter_picture_picture);
                OA_CHECK(picture.frames.at(0).frame == call.arguments[1].offset);
                ++writes;
            } else if (call.called == chapter_picture_calls_caption) {
                OA_CHECK(writes == 0 || writes == 2);
                OA_CHECK(finds == writes + 1);
                OA_CHECK(
                    writes < std::size(targets) && call.arguments[0].buffer == targets[writes]
                );
                const auto& text = writes == 0 ? number : title;
                const auto expected = writes == 0 ? captions[i].number : captions[i].title;
                OA_CHECK(text.text.text == expected);
                OA_CHECK(text.text.length == static_cast<int32_t>(expected.size()));
                OA_CHECK(text.alignment == call.arguments[2].offset);
                ++writes;
            }
        }
        OA_CHECK(finds == 3 && writes == 3);
    }
}

/// A partial installation has no playable expansion, even with its campaign table.
void partial_install(const std::filesystem::path& folder, const oa::AssetStore& store) {
    oa::AssetStore partial(folder);
    for (const auto& path : store.mount_paths())
        if (path.filename() != "IPMissions.hpi")
            partial.mount(path);
    auto match_game = std::make_unique<oa::kingdoms::KingdomsGame>();
    Adventure game(partial, *match_game);
    game.open(folder);
    OA_CHECK(game.problem.empty());
    game.key('a');
    game.click("IronPlague", true);
    OA_CHECK(game.screen == Screen::choice && !game.choice.iron);
    game.click("OK");
    OA_CHECK(game.screen == Screen::book && game.mission() == "takmission01_mt");
}

/// Enter the book's explicit unlock on the same keyboard path as an ordinary key.
void unlock(Adventure& game) {
    for (char key : std::string_view("wasabi"))
        game.key(key);
}

void check_buttons(Adventure& game, int previous, int next) {
    OA_CHECK(game.screen == Screen::book);
    OA_CHECK(control(game.root, "PreviousPage").state == previous);
    OA_CHECK(control(game.root, "NextPage").state == next);
    OA_CHECK(control(game.book, "PreviousPage").state == previous);
    OA_CHECK(control(game.book, "NextPage").state == next);
}

// Reference cases, generated: set yvxwkrmsrq, 6 cases. Do not edit by hand.
enum PageLimitsBuffer : int8_t {
    page_limits_screen,
    page_limits_prev,
    page_limits_next,
    page_limits_book,
    page_limits_head,
    page_limits_first,
    page_limits_other,
    page_limits_made
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PageLimitsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PageLimitsCase {
    const char* name{};
    PageLimitsRef self{};
    uint8_t screen_pending{};
    uint32_t screen_mode{};
    uint32_t prev_state{};
    uint32_t next_state{};
    PageLimitsRef book_chars{};
    PageLimitsRef book_head{};
    PageLimitsRef book_current{};
    int32_t book_total{};
    PageLimitsRef head_nxt{};
    PageLimitsRef first_nxt{};
    int32_t first_mission{};
    PageLimitsRef other_nxt{};
    int32_t other_mission{};
    uint32_t gate{};
    bool gate_written{};
    uint32_t gate_after{};
    /// Index into page_limits_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PageLimitsCase page_limits_cases[] = {
    {"fresh",
     {page_limits_screen, 0},
     0u,
     0u,
     2u,
     2u,
     {-1, 0},
     {page_limits_head, 0},
     {page_limits_first, 0},
     0,
     {page_limits_first, 0},
     {page_limits_other, 0},
     0,
     {page_limits_first, 0},
     1,
     1u,
     false,
     0,
     0,
     10},
    {"earned",
     {page_limits_screen, 0},
     0u,
     0u,
     0u,
     2u,
     {-1, 0},
     {page_limits_head, 0},
     {page_limits_other, 0},
     1,
     {page_limits_first, 0},
     {page_limits_other, 0},
     0,
     {page_limits_first, 0},
     1,
     1u,
     false,
     0,
     10,
     10},
    {"back",
     {page_limits_screen, 0},
     0u,
     0u,
     2u,
     0u,
     {-1, 0},
     {page_limits_head, 0},
     {page_limits_first, 0},
     1,
     {page_limits_first, 0},
     {page_limits_other, 0},
     0,
     {page_limits_first, 0},
     1,
     1u,
     false,
     0,
     20,
     10},
    {"again",
     {page_limits_screen, 0},
     0u,
     0u,
     0u,
     2u,
     {-1, 0},
     {page_limits_head, 0},
     {page_limits_other, 0},
     1,
     {page_limits_first, 0},
     {page_limits_other, 0},
     0,
     {page_limits_first, 0},
     1,
     1u,
     false,
     0,
     30,
     10},
    {"unlocked",
     {page_limits_screen, 0},
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     {page_limits_head, 0},
     {page_limits_first, 0},
     25,
     {page_limits_first, 0},
     {page_limits_other, 0},
     0,
     {page_limits_first, 0},
     1,
     1u,
     false,
     0,
     40,
     9},
    {"last",
     {page_limits_screen, 0},
     0u,
     0u,
     2u,
     2u,
     {-1, 0},
     {page_limits_head, 0},
     {page_limits_other, 0},
     25,
     {page_limits_first, 0},
     {page_limits_other, 0},
     0,
     {page_limits_head, 0},
     24,
     1u,
     false,
     0,
     49,
     8},
};

enum PageLimitsCalled : uint8_t {
    page_limits_calls_book_of,
    page_limits_calls_profile_ok,
    page_limits_calls_find_control,
    page_limits_calls_set_state,
    page_limits_calls_allocate,
    page_limits_calls_lookup_line,
    page_limits_calls_show_profile,
    page_limits_calls_open_saved,
    page_limits_calls_begin_fill,
    page_limits_calls_fill_line,
    page_limits_calls_open_filled,
    page_limits_calls_end_fill,
    page_limits_calls_clear_local,
    page_limits_calls_copy_text
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PageLimitsCall {
    PageLimitsCalled called{};
    uint8_t argument_count{};
    PageLimitsRef arguments[3]{};
    PageLimitsRef result{};
};

inline constexpr PageLimitsCall page_limits_calls[] = {
    {page_limits_calls_find_control,
     3,
     {{page_limits_screen, 0}, {-3, 0}, {-1, 0}},
     {page_limits_prev, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_set_state, 2, {{page_limits_prev, 0}, {-1, 0}}, {-1, 0}},
    {page_limits_calls_find_control,
     3,
     {{page_limits_screen, 0}, {-3, 0}, {-1, 0}},
     {page_limits_next, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_set_state, 2, {{page_limits_next, 0}, {-1, 0}}, {-1, 0}},
    {page_limits_calls_find_control,
     3,
     {{page_limits_screen, 0}, {-3, 0}, {-1, 0}},
     {page_limits_prev, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_set_state, 2, {{page_limits_prev, 0}, {-1, 2}}, {-1, 0}},
    {page_limits_calls_find_control,
     3,
     {{page_limits_screen, 0}, {-3, 0}, {-1, 0}},
     {page_limits_next, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_set_state, 2, {{page_limits_next, 0}, {-1, 0}}, {-1, 0}},
    {page_limits_calls_find_control,
     3,
     {{page_limits_screen, 0}, {-3, 0}, {-1, 0}},
     {page_limits_prev, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_set_state, 2, {{page_limits_prev, 0}, {-1, 0}}, {-1, 0}},
    {page_limits_calls_find_control,
     3,
     {{page_limits_screen, 0}, {-3, 0}, {-1, 0}},
     {page_limits_next, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_set_state, 2, {{page_limits_next, 0}, {-1, 2}}, {-1, 0}},
    {page_limits_calls_find_control,
     3,
     {{page_limits_screen, 0}, {-3, 0}, {-1, 0}},
     {page_limits_prev, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_set_state, 2, {{page_limits_prev, 0}, {-1, 2}}, {-1, 0}},
    {page_limits_calls_find_control,
     3,
     {{page_limits_screen, 0}, {-3, 0}, {-1, 0}},
     {page_limits_next, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_set_state, 2, {{page_limits_next, 0}, {-1, 0}}, {-1, 0}},
    {page_limits_calls_find_control,
     3,
     {{page_limits_screen, 0}, {-3, 0}, {-1, 0}},
     {page_limits_prev, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_find_control,
     3,
     {{page_limits_screen, 0}, {-3, 0}, {-1, 0}},
     {page_limits_next, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_set_state, 2, {{page_limits_next, 0}, {-1, 2}}, {-1, 0}},
    {page_limits_calls_find_control,
     3,
     {{page_limits_screen, 0}, {-3, 0}, {-1, 0}},
     {page_limits_prev, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_find_control,
     3,
     {{page_limits_screen, 0}, {-3, 0}, {-1, 0}},
     {page_limits_next, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_book_of, 1, {{-3, 0}}, {page_limits_book, 0}},
    {page_limits_calls_set_state, 2, {{page_limits_next, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases yvxwkrmsrq.

/// Checks the installed buttons against the writes for the same position and saved mark.
void recorded_buttons(Adventure& game, const PageLimitsCase& entry) {
    int previous = static_cast<int>(entry.prev_state);
    int next = static_cast<int>(entry.next_state);
    int finds = 0;
    for (auto& call : std::span(page_limits_calls).subspan(entry.first_call, entry.call_count)) {
        if (call.called == page_limits_calls_find_control) {
            OA_CHECK(call.result.buffer == (finds == 0 ? page_limits_prev : page_limits_next));
            ++finds;
        } else if (call.called == page_limits_calls_set_state) {
            OA_CHECK(
                call.arguments[0].buffer == (finds == 1 ? page_limits_prev : page_limits_next)
            );
            auto& state = call.arguments[0].buffer == page_limits_prev ? previous : next;
            state = static_cast<int>(call.arguments[1].offset);
        } else {
            OA_CHECK(
                call.called == page_limits_calls_book_of && call.result.buffer == page_limits_book
            );
        }
    }
    OA_CHECK(finds == 2);
    check_buttons(game, previous, next);
}

/// A fresh profile has no earned page. Only the complete word unlocks its successors.
void fresh_book(const std::filesystem::path& folder, const oa::AssetStore& store) {
    auto match = std::make_unique<oa::kingdoms::KingdomsGame>();
    Adventure game(store, *match);
    game.open(folder);
    game.key('a');
    game.click("OK");
    recorded_buttons(game, page_limits_cases[0]);
    game.click("PreviousPage");
    game.click("NextPage");
    constexpr int32_t right = 0x4000004f, left = 0x40000050;
    game.key(right);
    OA_CHECK(game.mission() == "takmission01_mt");
    game.key(left);
    OA_CHECK(game.mission() == "takmission01_mt");
    game.key(13);
    OA_CHECK(game.screen == Screen::loading && match->mission == 1);
    game.back();
    check_buttons(game, 0, 0);
    game.open(folder);
    OA_CHECK(game.screen == Screen::book);
    check_buttons(game, 0, 0);
    for (char key : std::string_view("wasabxwasab"))
        game.key(key);
    check_buttons(game, 0, 0);
    game.key('i');
    check_buttons(game, 0, 2);
    game.click("NextPage");
    check_buttons(game, 2, 2);
    game.click("ChangeUser");
    game.click("Cancel");
    check_buttons(game, 2, 2);
    OA_CHECK(game.mission() == "takmission02_mt");
    game.click("ChangeUser");
    game.key('b');
    game.click("OK");
    OA_CHECK(shown(game.root, "BookName") == "b");
    check_buttons(game, 0, 0);
    game.key(27);
    OA_CHECK(game.screen == Screen::menu);
    game.open(folder);
    OA_CHECK(game.screen == Screen::choice);
}

/// Remembers the last chapter on accepting the same player and campaign again.
void last_page(const std::filesystem::path& folder, const oa::AssetStore& store) {
    auto match_game = std::make_unique<oa::kingdoms::KingdomsGame>();
    Adventure game(store, *match_game);
    game.open(folder);
    game.key('a');
    game.click("IronPlague", true);
    check_buttons(game, 0, 0);
    unlock(game);
    recorded_buttons(game, page_limits_cases[4]);
    std::string current;
    for (int turn = 0; turn < 64; ++turn) {
        current = game.mission();
        game.click("NextPage");
        if (game.mission() == current)
            break;
    }
    OA_CHECK(current == "takx25_dh" && game.mission() == current);
    recorded_buttons(game, page_limits_cases[5]);
    game.click("PreviousPage");
    check_buttons(game, 2, 2);
    game.click("NextPage");
    check_buttons(game, 2, 0);
    game.click("ChangeUser");
    game.click("OK");
    OA_CHECK(game.screen == Screen::book && game.mission() == current);
    check_buttons(game, 2, 0);
    game.open(folder);
    OA_CHECK(game.mission() == current);
    check_buttons(game, 2, 0);
}

/// Incomplete pictures and captions must not change other states of a book.
void incomplete_book(const std::filesystem::path& folder, const oa::AssetStore& store) {
    auto match_game = std::make_unique<oa::kingdoms::KingdomsGame>();
    Adventure game(store, *match_game);
    game.open(folder);
    for (auto& item : game.book.children) {
        if (item.name.text == "ChapterImage") {
            item.frames.clear();
            item.state = 0;
        }
        if (item.name.text == "ChapterText") {
            item.state = 1;
            item.texts.resize(1);
            item.texts.front().text = {4, "Kept"};
        }
    }
    frontend::BookScreen panel{};
    ui_open_book_of_darien(panel, game.book, 0, 0, {});
    game.key('a');
    game.click("OK");
    unlock(game);
    game.click("NextPage");
    OA_CHECK(game.mission() == "takmission02_mt");
    for (const auto& item : game.root.children) {
        if (item.name.text == "ChapterImage")
            OA_CHECK(item.frames.empty());
        if (item.name.text == "ChapterText")
            OA_CHECK(item.texts.size() == 1 && item.texts.front().text.text == "Kept");
    }
}

/// Lists the folders there are. Opening a book makes one for a new name.
void profiles_on_disk(const oa::AssetStore& store) {
    auto temp = std::filesystem::temp_directory_path() /
                ("oa-book-" + std::to_string(std::random_device{}()));
    if (!std::filesystem::create_directory(temp)) {
        OA_CHECK(false);
        return;
    }
    OA_CHECK(std::filesystem::create_directories(temp / "SavedGames" / "Zara"));
    auto match_game = std::make_unique<oa::kingdoms::KingdomsGame>();
    Adventure game(store, *match_game);
    game.open(temp);
    OA_CHECK(game.choice.profiles == std::vector<std::string>{"Zara"});
    game.click("PlayerEditName");
    game.key('.');
    OA_CHECK(game.choice.player == ".");
    game.click("OK");
    OA_CHECK(game.screen == Screen::choice && game.mission().empty());
    OA_CHECK(game.choice.player == ".");
    OA_CHECK(game.choice.profiles == std::vector<std::string>{"Zara"});
    game.open(temp);
    OA_CHECK(game.choice.profiles == std::vector<std::string>{"Zara"});
    game.click("PlayerName0", true);
    OA_CHECK(game.screen == Screen::book && game.choice.player == "Zara");
    game.click("ChangeUser");
    game.click("PlayerEditName");
    for (const char letter : std::string_view("mia "))
        game.key(letter);
    OA_CHECK(!std::filesystem::exists(temp / "SavedGames" / "mia"));
    game.click("OK");
    OA_CHECK(game.screen == Screen::book && game.player() == "mia");
    OA_CHECK(std::filesystem::is_directory(temp / "SavedGames" / "mia"));
    OA_CHECK((game.choice.profiles == std::vector<std::string>{"Mia", "Zara"}));
    game.click("ChangeUser");
    OA_CHECK((game.choice.profiles == std::vector<std::string>{"Mia", "Zara"}));
    game.click("PlayerName0", true);
    OA_CHECK(game.screen == Screen::book && game.player() == "Mia");
    game.click("ChangeUser");
    OA_CHECK((game.choice.profiles == std::vector<std::string>{"Mia", "Zara"}));
    game.open(temp);
    OA_CHECK((game.choice.profiles == std::vector<std::string>{"Mia", "Zara"}));
    std::filesystem::remove_all(temp);
}

/// Checks the book's state, with and without a chapter picture.
void opening(const Widget& book) {
    for (const auto& c : open_book_cases) {
        frontend::BookScreen panel{};
        panel.pending = c.panel_pending;
        panel.mode = c.panel_stored;
        auto expected = panel;
        for (auto change : std::span(open_book_changes).subspan(c.first_change, c.change_count)) {
            // The first word selects the panel class. The native panel has no stored method table.
            if (change.offset >= sizeof(oa_ref32))
                reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        auto root = book;
        const auto calls = std::span{open_book_calls}.subspan(c.first_call, c.call_count);
        OA_CHECK(calls.front().called == open_book_calls_open);
        OA_CHECK(calls.front().arguments[2].offset == 1);
        OA_CHECK(calls[1].called == open_book_calls_find);
        const bool image = calls[1].result.buffer == open_book_picture;
        const bool help = calls.back().called == open_book_calls_help;
        const bool missing = calls.back().called == open_book_calls_find;
        if (!image)
            std::erase_if(root.children, [](const Widget& item) {
                return item.name.text == "ChapterImage";
            });
        if (help) {
            OA_CHECK(calls[calls.size() - 4].called == open_book_calls_multiple);
            OA_CHECK(calls[calls.size() - 4].result.offset == 1);
            OA_CHECK(calls[calls.size() - 3].result.buffer == open_book_button);
            OA_CHECK(calls[calls.size() - 2].called == open_book_calls_lookup);
            OA_CHECK(calls.back().arguments[1].buffer == open_book_word);
        } else if (missing) {
            OA_CHECK(calls[calls.size() - 2].called == open_book_calls_multiple);
            OA_CHECK(calls[calls.size() - 2].result.offset == 1);
            OA_CHECK(calls.back().result.buffer == -1 && calls.back().result.offset == 0);
            // A name match on a non-button fails the button lookup.
            control(root, "ChangeUser").kind = oa::formats::gui::Kind::static_widget;
        } else
            OA_CHECK(
                calls.back().called == open_book_calls_multiple && !calls.back().result.offset
            );
        const auto count = image ? static_cast<int32_t>(calls[5].result.offset) : 0;
        ui_open_book_of_darien(panel, root, c.mode, count, (help || missing) ? "New user" : "");
        OA_CHECK(std::memcmp(&panel, &expected, sizeof panel) == 0);
        OA_CHECK(
            control(root, "ChangeUser").help.text.text == (help ? "New user" : "Change User Name")
        );
        if (image) {
            const auto& picture = control(root, "ChapterImage");
            OA_CHECK(calls[5].called == open_book_calls_count);
            OA_CHECK(calls[6].called == open_book_calls_resize);
            OA_CHECK(picture.state_count == calls[6].arguments[1].offset);
            OA_CHECK(calls[7].called == open_book_calls_set);
            OA_CHECK(picture.state == 0 && picture.frames.size() == 1);
            OA_CHECK(picture.frames.front().gaf.text == "story1.gaf");
            OA_CHECK(picture.frames.front().sequence.text == "Story1");
            OA_CHECK(picture.frames.front().frame == calls[7].arguments[3].offset);
            OA_CHECK(picture.frames.front().flag == calls[7].arguments[4].offset);
            // With no sequence, the named file alone cannot supply a new picture.
            auto incomplete = book;
            auto& image_field = control(incomplete, "ChapterImage");
            image_field.state_count = 2;
            image_field.frames.resize(2);
            auto& frame = image_field.frames.at(static_cast<size_t>(image_field.state));
            frame.sequence.text.clear();
            ui_open_book_of_darien(panel, incomplete, c.mode, count, "");
            OA_CHECK(image_field.frames.size() == 2 && image_field.state_count == 2);
        }
    }
}

/// Checks the exact chapter and refresh notifications on a two-page book.
void page_buttons() {
    using namespace frontend::profiles;
    for (const auto& c : book_buttons_cases) {
        struct Journal {
            std::string_view name{};
            oa::kingdoms::KingdomsWindow button{};
            std::vector<BookButtonsCalled> calls{};
        } journal{c.name};

        BookHooks hooks{};
        hooks.windows.context = hooks.load.context = &journal;
        hooks.windows.window = [](void* ctx, oa_ref32) -> oa::kingdoms::KingdomsWindow& {
            return static_cast<Journal*>(ctx)->button;
        };
        hooks.windows.named = [](void* ctx, const oa::kingdoms::KingdomsWindow&, const char* name) {
            return static_cast<Journal*>(ctx)->name == name;
        };
        hooks.load.show_chapter = [](void* ctx, reader::BookWindow*) {
            static_cast<Journal*>(ctx)->calls.push_back(book_buttons_calls_chapter);
        };
        hooks.load.refresh_window = [](void* ctx, reader::BookWindow*) {
            static_cast<Journal*>(ctx)->calls.push_back(book_buttons_calls_refresh);
        };
        BookNode volume{};
        volume.book.count = c.shelf_count;
        volume.book.current = c.shelf_current.buffer == book_buttons_first ? 1 : 2;
        std::array<MissionNode, 3> pages{};
        pages[0].links = {1, 2};
        pages[1].links = {2, 0};
        pages[2].links = {0, 1};
        oa::kingdoms::KingdomsWindow screen{};
        reader::BookWindow window{};
        PlayerProfile profile{};
        oa::kingdoms::KingdomsGame game{};
        game.match_phase = c.game_phase;
        const auto start = volume.book.current;
        ui_handle_campaign_book_clicks(
            screen,
            window,
            profile,
            game,
            {{static_cast<uint32_t>(c.event_kind), 1}, 0},
            {{&volume, 1}, pages},
            hooks
        );
        OA_CHECK(journal.calls.size() == c.call_count);
        for (size_t i = 0; i < c.call_count && i < journal.calls.size(); ++i)
            OA_CHECK(journal.calls[i] == book_buttons_calls[c.first_call + i].called);
        if (c.change_count)
            OA_CHECK(
                volume.book.current ==
                (book_buttons_changes[c.first_change].value == 0x20 ? 2u : 1u)
            );
        else
            OA_CHECK(volume.book.current == start);
    }
}

/// Reads a screen as it arrived, before the dialog replaces its templates.
Widget read(const oa::AssetStore& store, const char* file) {
    auto data = store.read(file);
    const auto decoded = oa::formats::gui::parse(std::string(data.bytes.begin(), data.bytes.end()));
    OA_CHECK(decoded.ok() && decoded.value->roots.size() == 1);
    return decoded.value->roots.at(0);
}

/// Runs a loose installation in isolation so a single missing or corrupt file can be observed.
void damaged_install(const std::filesystem::path& home, const oa::AssetStore& store) {
    const auto folder = home / "partial";
    auto copy = [&](const char* file) {
        auto data = store.read(file);
        const auto dest = folder / file;
        std::filesystem::create_directories(dest.parent_path());
        std::ofstream(dest, std::ios::binary)
            .write(
                reinterpret_cast<const char*>(data.bytes.data()),
                static_cast<std::streamsize>(data.bytes.size())
            );
    };
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    const auto book = folder / "guis/bod.gui";
    std::filesystem::create_directories(book.parent_path());
    std::ofstream(book) << "incomplete";
    {
        oa::AssetStore assets(folder);
        Adventure bad(assets, *game);
        bad.open(home);
        OA_CHECK(bad.problem == "Cannot open guis/bod.gui");
    }
    for (auto file :
         {"guis/bod.gui",
          "guis/playercampaigndialogue.gui",
          "guis/loadscreen.gui",
          "guis/briefing.gui",
          "guis/gameinformation.gui",
          "guis/gameinfobriefing.gui",
          "camps/the iron plague.tdf",
          "missions/takx01_dh.ota",
          "missions/takmission01_mt.ota"})
        copy(file);
    // The only book need not be Darien. Its file, including the suffix, is its label.
    const auto extra = folder / "camps/campaign 01.tdf";
    const auto iron = folder / "camps/the iron plague.tdf";
    std::filesystem::rename(iron, extra);
    {
        oa::AssetStore assets(folder);
        Adventure single(assets, *game);
        single.open(home);
        OA_CHECK(single.problem.empty());
        OA_CHECK(control(single.root, "CampaignList").item_count == 1);
        single.key('q');
        single.key(0x40000051);
        single.click("OK");
        OA_CHECK(single.file() == "campaign 01.tdf" && single.mission() == "takx01_dh");
    }
    std::filesystem::rename(extra, iron);
    auto damaged = store.read("guis/bod.gui");
    std::string without_picture(damaged.bytes.begin(), damaged.bytes.end());
    // Two complete panels are valid GUI data, but cannot identify a single book.
    {
        const auto pair = without_picture + "\n" + without_picture;
        auto panels = oa::formats::gui::parse(pair);
        OA_CHECK(panels.ok() && panels.value->roots.size() == 2);
        std::ofstream(book, std::ios::binary) << pair;
        oa::AssetStore assets(folder);
        Adventure ambiguous(assets, *game);
        ambiguous.open(home);
        OA_CHECK(ambiguous.problem == "Cannot open guis/bod.gui");
    }
    without_picture.replace(without_picture.find("ChapterImage"), 12, "MissingImage");
    without_picture.replace(without_picture.find("ChapterText"), 11, "MissingText");
    std::ofstream(book, std::ios::binary) << without_picture;
    const auto table = folder / "camps/book of darien.tdf";
    std::ofstream(table) << "[INFO]{Name=Empty;}";
    {
        oa::AssetStore assets(folder);
        Adventure empty(assets, *game);
        empty.open(home);
        OA_CHECK(empty.problem.empty());
        OA_CHECK(!control(empty.root, "IronPlague").enabled);
        empty.key('a');
        empty.click("OK");
        OA_CHECK(empty.problem == "No chapters in camps/book of darien.tdf");
    }
    // Each fault of a table is named in the original's words, and the chooser stays open.
    for (const auto& [text, fault] : std::initializer_list<std::pair<const char*, const char*>>{
             {"[MISSION0\r\n\t{\r\n\tmissionfile=a.ota;\r\n\t}\r\n",
              "Sub-record - closing ']' not found - name = 'root'"},
             {"[MISSION0]\r\n\tmissionfile=a.ota;\r\n\t}\r\n",
              "Sub-record - opening '{' not found - name = 'root'"},
             {"This is not a table of missions.\r\n", "Data field - '=' not found - name = 'root'"},
             {"[MISSION0]\r\n\t{\r\n\tmissionfile=a.ota\r\n\t}\r\n",
              "Data field - ';' not found - name = 'MISSION0'"},
             {"[MISSION0]\r\n\t{", "End of file - nextblock not zero - name = 'MISSION0'"},
         }) {
        std::ofstream(table, std::ios::binary) << text;
        oa::AssetStore assets(folder);
        Adventure broken(assets, *game);
        broken.open(home);
        broken.key('a');
        broken.click("OK");
        OA_CHECK(
            broken.problem == std::string("Parse error in .TDF File! ") + fault +
                                  " from file camps\\book of darien.TDF"
        );
        OA_CHECK(broken.screen == Screen::choice);
    }
    copy("camps/book of darien.tdf");
    {
        oa::AssetStore assets(folder);
        Adventure plain(assets, *game);
        plain.open(home);
        // A button with the label's name must keep its own caption.
        auto& other = control(plain.book, "BookName");
        other.kind = oa::formats::gui::Kind::button;
        other.texts.at(1).text.text = "Menu";
        plain.key('b');
        plain.click("OK");
        OA_CHECK(plain.screen == Screen::book && !find_control(plain.root, "ChapterImage"));
        OA_CHECK(!find_control(plain.root, "ChapterText"));
        OA_CHECK(shown(plain.root, "ChapterNumber") == "1");
        OA_CHECK(control(plain.root, "BookName").texts.at(1).text.text == "Menu");
    }
    copy("guis/bod.gui");
    // With two books but no combined panel, the installed player dialog is still usable.
    copy("guis/playerdialogue.gui");
    std::filesystem::remove(folder / "guis/playercampaigndialogue.gui");
    {
        oa::AssetStore assets(folder);
        Adventure fallback(assets, *game);
        fallback.open(home);
        OA_CHECK(fallback.problem.empty() && fallback.screen == Screen::choice);
        OA_CHECK(find_control(fallback.root, "PlayerEditName"));
        fallback.key('a');
        fallback.click("OK");
        OA_CHECK(fallback.screen == Screen::book && fallback.mission() == "takmission01_mt");
    }
    copy("guis/playercampaigndialogue.gui");
    {
        // Reopening the same book after removing chapters must retire a stale page.
        oa::AssetStore assets(folder);
        Adventure shortened(assets, *game);
        shortened.open(home);
        shortened.key('b');
        shortened.click("OK");
        unlock(shortened);
        shortened.click("NextPage");
        OA_CHECK(shortened.mission() == "takmission02_mt");
        std::ofstream(table) << "[MISSION0]\n{\nmissionname=takmission01_mt;\n}\n";
        shortened.open(home);
        OA_CHECK(shortened.problem.empty() && shortened.screen == Screen::book);
        OA_CHECK(shortened.mission() == "takmission01_mt");
        check_buttons(shortened, 0, 0);
    }
    {
        std::ofstream(table) << "[MISSION0]\n{\nmissionname=;\n}\n";
        oa::AssetStore assets(folder);
        Adventure unnamed(assets, *game);
        unnamed.open(home);
        unnamed.key('c');
        unnamed.click("OK");
        OA_CHECK(unnamed.mission().empty());
        unnamed.click("Play");
        OA_CHECK(unnamed.screen == Screen::book && unnamed.problem.empty());
    }
    copy("camps/book of darien.tdf");
    const auto orders = folder / "missions/takmission01_mt.txt";
    std::ofstream(orders) << "Orders";
    const auto map = folder / "missions/takmission01_mt.ota";
    std::ofstream(map) << "[broken";
    {
        oa::AssetStore assets(folder);
        Adventure broken(assets, *game);
        broken.open(home);
        broken.key('b');
        broken.click("OK");
        broken.click("Play");
        OA_CHECK(broken.problem == "Cannot read map for takmission01_mt");
    }
    copy("missions/takmission01_mt.ota");
    constexpr uint32_t limit = 16777216;
    for (uint32_t length : {limit, limit + 1}) {
        std::filesystem::resize_file(orders, length);
        oa::AssetStore assets(folder);
        Adventure loaded(assets, *game);
        loaded.open(home);
        loaded.key('c');
        loaded.click("OK");
        loaded.click("Play");
        OA_CHECK(loaded.problem.empty() && loaded.screen == Screen::loading);
        std::string text;
        auto wrap = [](void* target, const Widget&, std::string& line) {
            *static_cast<std::string*>(target) = line;
        };
        loaded.brief(true, wrap, &text);
        OA_CHECK(loaded.screen == Screen::information && game->pause_bit == 1);
        OA_CHECK(
            text == (length == limit ? "Orders"
                                     : "WARNING: This mission does not have any briefing text!!!\n")
        );
        loaded.back();
        OA_CHECK(loaded.screen == Screen::loading && game->pause_bit == 0);
        loaded.brief(false, wrap, &text);
        OA_CHECK(game->pause_bit == 1);
    }
    OA_CHECK(game->pause_bit == 0);
    const auto label = folder / "guis/briefing.gui";
    auto panel = store.read("guis/briefing.gui");
    std::string document(panel.bytes.begin(), panel.bytes.end());
    document.replace(document.find("Line2"), 5, "Other");
    std::ofstream(label, std::ios::binary) << document;
    oa::AssetStore assets(folder);
    Adventure missing(assets, *game);
    missing.open(home);
    missing.key('d');
    missing.click("OK");
    missing.click("Play");
    missing.brief(false, [](void*, const Widget&, std::string&) {}, nullptr);
    OA_CHECK(missing.problem == "Missing briefing line" && game->pause_bit == 0);
}

/// Writes the progress file of a player.
void write_progress(const std::filesystem::path& file, const char* mission, int won) {
    namespace bank = oa::data::save_bank;
    namespace persist = oa::kingdoms::data::persist;
    std::filesystem::create_directories(file.parent_path());
    bank::Bank summary{};
    OA_CHECK(bank::bank_reset(&summary));
    OA_CHECK(!bank::bank_open_account(&summary, "Summary"));
    OA_CHECK(bank::bank_set_text(&summary, "Mission", mission));
    OA_CHECK(bank::bank_set_int(&summary, "Victory", won));
    bank::ByteImage bytes{};
    OA_CHECK(
        bank::bank_write_image(
            &summary, "Kingdoms Saved Game v1", false, &bytes, persist::bank_layout
        )
    );
    std::ofstream(file, std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes.data), bytes.size);
    bank::byte_image_free(&bytes);
    bank::bank_destroy(&summary);
}

/// The players of the game's installation stand beside the engine's own. A player in
/// both has the chapter of the file that is further on, and neither file is written.
void installed_players(const std::filesystem::path& home, const oa::AssetStore& store) {
    namespace fs = std::filesystem;
    const fs::path installation = home / "installation";
    const fs::path theirs = installation / "SavedGames";
    const fs::path own = home / "own" / "Saves";
    const auto contents = [](const fs::path& file) {
        std::ifstream in(file, std::ios::binary);
        return std::string{std::istreambuf_iterator<char>(in), {}};
    };

    struct Both {
        const char* name;
        const char* ours;
        int ours_won;
        const char* installed;
        int installed_won;
        const char* chapter;
        int32_t mark;
    };

    const Both players[] = {
        {"Ada", nullptr, 0, "takmission05_dh", 1, "5", 4},
        {"Bea", "takmission02_mt", 1, "takmission05_dh", 1, "5", 4},
        {"Cid", "takmission05_dh", 1, "takmission02_mt", 1, "5", 4},
        {"Dan", "takmission05_dh", 0, "takmission05_dh", 1, "5", 4},
        {"Eli", "takmission05_dh", 0, "takmission02_mt", 1, "4", 4},
    };
    for (const auto& player : players) {
        if (player.ours)
            write_progress(own / player.name / "highwater.tak", player.ours, player.ours_won);
        write_progress(
            theirs / player.name / "highwater.tak", player.installed, player.installed_won
        );
    }
    fs::create_directories(theirs / "berta");
    const BookOptions options{.language = "english", .saves = own};
    for (const auto& player : players) {
        auto match = std::make_unique<oa::kingdoms::KingdomsGame>();
        Adventure game(store, *match);
        const auto before = contents(theirs / player.name / "highwater.tak");
        const auto ours = contents(own / player.name / "highwater.tak");
        game.open(installation, options);
        OA_CHECK(
            (game.choice.profiles ==
             std::vector<std::string>{"Ada", "Bea", "Berta", "Cid", "Dan", "Eli"})
        );
        for (const char letter : std::string_view(player.name))
            game.key(letter);
        game.click("OK");
        OA_CHECK(game.screen == Screen::book && game.problem.empty());
        OA_CHECK(shown(game.root, "ChapterNumber") == player.chapter);
        OA_CHECK(game.mark() == player.mark);
        OA_CHECK(fs::is_directory(own / player.name));
        OA_CHECK(contents(theirs / player.name / "highwater.tak") == before);
        OA_CHECK(contents(own / player.name / "highwater.tak") == ours);
    }
    // Deleting a player leaves the installation alone, and the same name starts afresh.
    auto match = std::make_unique<oa::kingdoms::KingdomsGame>();
    Adventure game(store, *match);
    game.open(installation, options);
    game.click("PlayerName1", true);
    OA_CHECK(shown(game.root, "ChapterNumber") == "5" && game.player() == "Bea");
    game.click("ChangeUser");
    game.click("Delete");
    game.answer_delete(true);
    const std::vector<std::string> left{"Ada", "Berta", "Cid", "Dan", "Eli"};
    OA_CHECK(game.choice.profiles == left && game.choice.player.empty());
    OA_CHECK(!fs::exists(own / "Bea") && fs::exists(own / ".removed-1" / "Bea" / "highwater.tak"));
    OA_CHECK(fs::exists(theirs / "Bea" / "highwater.tak"));
    game.open(installation, options);
    OA_CHECK(game.choice.profiles == left);
    game.click("ChangeUser");
    game.click("PlayerEditName");
    for (const char letter : std::string_view("Bea"))
        game.key(letter);
    game.click("OK");
    OA_CHECK(game.screen == Screen::book && shown(game.root, "ChapterNumber") == "1");
    OA_CHECK(game.mark() == 0);
}

/// Opens actual saved-game summaries, including a loss that stops one chapter earlier.
void saved_chapters(const std::filesystem::path& home, const oa::AssetStore& store) {
    const auto chapters = home / "chapters";
    for (int won : {0, 1}) {
        write_progress(chapters / "SavedGames" / "Ada" / "highwater.tak", "takmission02_mt", won);
        auto match = std::make_unique<oa::kingdoms::KingdomsGame>();
        Adventure game(store, *match);
        game.open(chapters);
        game.click("PlayerName0", true);
        OA_CHECK(game.screen == Screen::book);
        OA_CHECK(match->mission == 0);
        OA_CHECK(game.mission() == (won ? "takmission02_mt" : "takmission01_mt"));
        OA_CHECK(shown(game.root, "BookName") == "Ada");
        if (won)
            recorded_buttons(game, page_limits_cases[1]);
        else
            check_buttons(game, 0, 2);
        game.open(chapters);
        OA_CHECK(game.screen == Screen::book);
        OA_CHECK(shown(game.root, "ChapterNumber") == (won ? "2" : "1"));
        OA_CHECK(shown(game.root, "BookName") == "Ada");
        if (!won) {
            check_buttons(game, 0, 2);
            game.click("NextPage");
        }
        check_buttons(game, 2, 0);
        game.click("NextPage");
        OA_CHECK(game.mission() == "takmission02_mt");
        game.click("PreviousPage");
        recorded_buttons(game, page_limits_cases[2]);
        game.click("NextPage");
        recorded_buttons(game, page_limits_cases[3]);
        game.click("NextPage");
        game.click("Play");
        OA_CHECK(match->mission == 2);
        OA_CHECK(game.launch_file() == "book of darien.tdf");
        OA_CHECK(game.screen == Screen::loading);
        game.brief(false, [](void*, const Widget&, std::string&) {}, nullptr);
        OA_CHECK(game.screen == Screen::briefing);
        OA_CHECK(shown(game.root, "Line0") == "Chapter 2");
        OA_CHECK(shown(game.root, "Line1") == shown(game.book, "ChapterText"));
    }
}

/// The opening choice reads both favourites. No keeps the saved player and Yes sets it aside.
void favorites(const std::filesystem::path& home, const oa::AssetStore& store) {
    const auto folder = home / "favorites";
    std::filesystem::create_directories(folder / "SavedGames" / "Ada");
    for (auto language : {std::string_view("english"), std::string_view("french")}) {
        std::filesystem::create_directories(folder / "SavedGames" / "Zoe");
        auto match = std::make_unique<oa::kingdoms::KingdomsGame>();
        Adventure game(store, *match);
        game.open(folder, {std::string(language), false, false, "Zoe", "The Iron Plague"});
        OA_CHECK(game.screen == Screen::choice && game.choice.iron && game.choice.player == "Zoe");
        OA_CHECK(control(game.root, "PlayerList").selection == 1);
        OA_CHECK(control(game.root, "CampaignList").selection == 1);
        game.click("Delete");
        const auto* prompt = language == "english"
                                 ? "Are you sure you want to delete the player 'Zoe'?"
                                 : "D\xe9sirez-vous vraiment supprimer le h\xe9ros 'Zoe' ?";
        OA_CHECK(game.choice.confirmation == prompt);
        game.answer_delete(false);
        OA_CHECK(game.choice.confirmation.empty() && game.choice.player == "Zoe");
        OA_CHECK(std::filesystem::is_directory(folder / "SavedGames" / "Zoe"));
        game.click("OK");
        OA_CHECK(game.mission() == "takx01_dh");
        check_buttons(game, 0, 0);
        OA_CHECK(shown(game.root, "BookName") == "Zoe");
        game.open(folder, {"english", false, false, "Ada", "Book of Darien"});
        OA_CHECK(shown(game.root, "BookName") == "Zoe" && game.mission() == "takx01_dh");
        game.click("ChangeUser");
        OA_CHECK(game.choice.player == "Zoe" && game.choice.iron);
        game.click("Delete");
        game.answer_delete(true);
        OA_CHECK(game.choice.profiles == std::vector<std::string>{"Ada"});
        OA_CHECK(!std::filesystem::exists(folder / "SavedGames" / "Zoe"));
    }
}

/// Follow the installed chapters by file even when many books share their mission names.
void added_books(const std::filesystem::path& home, const oa::AssetStore& store) {
    const auto folder = home / "added";
    const auto camps = folder / "camps";
    std::filesystem::create_directories(camps);
    const auto table = store.read("camps/book of darien.tdf");
    auto match = std::make_unique<oa::kingdoms::KingdomsGame>();
    const auto add = [&](const std::string& name) {
        std::ofstream(camps / name, std::ios::binary)
            .write(
                reinterpret_cast<const char*>(table.bytes.data()),
                static_cast<std::streamsize>(table.bytes.size())
            );
    };
    const auto install = [&] {
        oa::AssetStore assets(folder);
        for (const auto& path : store.mount_paths())
            assets.mount(path);
        return assets;
    };
    const auto report = [](Adventure& game) {
        auto& list = control(game.root, "CampaignList");
        auto& bar = control(list, "slider");
        std::printf(
            "Selected %s, slider %s, thumb y=%d, visible rows %d-%d:",
            game.choice.file.c_str(),
            bar.enabled ? "enabled" : "disabled",
            control(bar, "sbutton").y,
            list.first_row,
            list.last_row
        );
        for (int i = list.first_row; i <= list.last_row; ++i) {
            const auto& row = game.choice.campaigns.at(static_cast<size_t>(i));
            std::printf(" [%s]", shown(game.root, row.control).c_str());
        }
        std::puts("");
    };
    add(".hidden.tdf");
    add("Campaign 01.tdf");
    {
        auto assets = install();
        Adventure game(assets, *match);
        game.open(folder);
        report(game);
        OA_CHECK(control(game.root, "CampaignList").item_count == 4);
        OA_CHECK(game.choice.campaign_index("ipalt.tdf") == -1);
        OA_CHECK(game.choice.campaign_index(".hidden.tdf") == 0);
        if (game.choice.campaign_index(".hidden.tdf") == 0) {
            OA_CHECK(shown(game.root, "CampaignName0") == ".hidden.tdf");
            OA_CHECK(control(game.root, "CampaignName0").y < control(game.root, "BookOfDarien").y);
            game.key('j');
            game.click("CampaignName0", true);
            OA_CHECK(game.file() == ".hidden.tdf" && game.mission() == "takmission01_mt");
        }
        game.open(folder, {.suppress_expansion = true, .favorite_campaign = "campaign 01.tdf"});
        OA_CHECK(game.screen == Screen::choice);
        report(game);
        OA_CHECK(game.choice.campaign_index("campaign 01.tdf") == -1);
        OA_CHECK(game.choice.campaign_index(".hidden.tdf") == -1);
        OA_CHECK(game.choice.file == "book of darien.tdf");
        OA_CHECK(control(game.book, "ChangeUser").help.text.text == "Change User Name");
        game.key('j');
        game.click("OK");
        OA_CHECK(game.file() == "book of darien.tdf");
    }
    std::filesystem::remove(camps / ".hidden.tdf");
    for (int index = 2; index <= 12; ++index)
        add(std::string("Campaign ") + (index < 10 ? "0" : "") + std::to_string(index) + ".tdf");
    {
        auto assets = install();
        Adventure game(assets, *match);
        game.open(folder);
        report(game);
        auto& list = control(game.root, "CampaignList");
        OA_CHECK(list.item_count == 14 && list.first_row == 0 && list.last_row == 4);
        OA_CHECK(shown(game.root, "BookOfDarien") == "Book of Darien");
        OA_CHECK(shown(game.root, "CampaignName4") == "campaign 04.tdf");
        OA_CHECK(control(control(list, "slider"), "sbutton").y == 224);
        using Action = ListPointer::Action;
        const auto bar = [&](Action action, int y) {
            OA_CHECK(game.lists.handle(game.root, game.choice, game.rows, action, 494, y));
        };
        for (int y : {311, 311, 311, 311, 214, 288, 250}) {
            bar(Action::press, y);
            bar(Action::release, y);
        }
        bar(Action::press, 230);
        bar(Action::move, 530);
        bar(Action::release, 530);
        report(game);
        auto& scrolled = control(game.root, "CampaignList");
        OA_CHECK(scrolled.first_row == 3 && scrolled.last_row == 7 && scrolled.selection == 0);
        OA_CHECK(shown(game.root, "CampaignName3") == "campaign 03.tdf");
        OA_CHECK(shown(game.root, "CampaignName7") == "campaign 07.tdf");
        OA_CHECK(control(control(scrolled, "slider"), "sbutton").y == 241);
        // Scrolling keeps the selected book but gives the list the next arrow key.
        game.key(0x40000051);
        report(game);
        OA_CHECK(game.choice.file == "campaign 01.tdf");
        OA_CHECK(control(game.root, "CampaignList").first_row == 1);
    }
    for (int index = 13; index <= 38; ++index)
        add("Campaign " + std::to_string(index) + ".tdf");
    auto assets = install();
    Adventure game(assets, *match);
    game.open(folder, {.favorite_campaign = "CAMPAIGN 37.TDF"});
    report(game);
    auto& list = control(game.root, "CampaignList");
    OA_CHECK(list.item_count == 40 && list.selection == 37);
    OA_CHECK(list.last_row - list.first_row == 4 && list.last_row >= 37);
    OA_CHECK(control(list, "slider").enabled);
    if (list.item_count != 40)
        return;
    game.key('j');
    game.key(0x40000051);
    OA_CHECK(game.choice.file == "campaign 37.tdf");
    game.click("OK");
    OA_CHECK(game.file() == "campaign 37.tdf" && game.page() == 1);
    game.click("ChangeUser");
    OA_CHECK(control(game.root, "CampaignList").selection == 37);
    game.click("CampaignName37");
    game.key(0x40000051);
    OA_CHECK(game.choice.file == "campaign 37.tdf");
    constexpr int32_t tab_key = 9;
    game.key(tab_key);
    game.key(0x40000051);
    game.click("OK");
    OA_CHECK(game.file() == "campaign 38.tdf" && !game.choice.iron);
    game.resume_page("CAMPAIGN 01.TDF", 2);
    OA_CHECK(game.file() == "campaign 01.tdf" && game.mission() == "takmission02_mt");
    OA_CHECK(!game.playable());
    game.click("ChangeUser");
    OA_CHECK(shown(game.root, "CampaignName1") == "campaign 01.tdf");
    game.click("CampaignName1");
    game.key(tab_key);
    for (int i = 1; i <= 38; ++i) {
        const auto label =
            std::string("campaign ") + (i < 10 ? "0" : "") + std::to_string(i) + ".tdf";
        OA_CHECK(shown(game.root, "CampaignName" + std::to_string(i)) == label);
        OA_CHECK(control(game.root, "CampaignList").selection == i);
        game.key(0x40000051);
    }
    report(game);
    OA_CHECK(control(game.root, "CampaignList").first_row == 35);
    OA_CHECK(shown(game.root, "IronPlague") == "The Iron Plague");
    constexpr int32_t home_key = 0x4000004a, end_key = 0x4000004d;
    game.key(home_key);
    report(game);
    OA_CHECK(game.choice.file == "book of darien.tdf");
    OA_CHECK(control(game.root, "CampaignList").first_row == 0);
    game.key(end_key);
    report(game);
    OA_CHECK(game.choice.iron && control(game.root, "CampaignList").last_row == 39);
    game.click("IronPlague", true);
    OA_CHECK(game.choice.iron && game.mission() == "takx01_dh");
}

/// Checks table discovery, suppression, selection rejection and localized labels.
void catalogue(const std::filesystem::path& home, const oa::AssetStore& store) {
    auto match = std::make_unique<oa::kingdoms::KingdomsGame>();
    Adventure hidden(store, *match);
    hidden.open(home, {"french", true, true});
    OA_CHECK(control(hidden.book, "ChangeUser").help.text.text == "Change User Name");
    OA_CHECK(!control(hidden.root, "IronPlague").enabled);
    hidden.key('a');
    hidden.click("IronPlague", true);
    OA_CHECK(hidden.screen == Screen::choice);
    hidden.click("OK");
    OA_CHECK(
        shown(hidden.root, "ChapterText") ==
        "Les portes de l'enfer s'entrouvrent (Crusades Balance)"
    );
    hidden.click("ChangeUser");
    OA_CHECK(hidden.screen == Screen::choice && hidden.choice.player == "a");
    hidden.click("Cancel");
    OA_CHECK(hidden.screen == Screen::book);
    oa::AssetStore base(home);
    for (const auto& path : store.mount_paths())
        if (path.filename() != "IPData.hpi" && path.filename() != "V3Rocket.hpi")
            base.mount(path);
    Adventure single(base, *match);
    single.open(home);
    OA_CHECK(single.problem.empty());
    OA_CHECK(!control(single.root, "IronPlague").enabled);
    OA_CHECK(control(single.book, "ChangeUser").help.text.text == "Change User Name");
    single.key('b');
    single.click("BookOfDarien", true);
    OA_CHECK(single.mission() == "takmission01_mt");
}

/// Checks the map stage and every player row before a match takes over.
void load_screen(Widget& root) {
    OA_CHECK(root.name.text == "LoadScreen" && root.children.size() == 26);
    OA_CHECK(shown(root, "LoadMap") == "All Hell Broken Loose");
    OA_CHECK(shown(root, "LoadText") == "Map:  100%");
    OA_CHECK(shown(root, "Percent") == "8%");
    OA_CHECK(control(root, "MainProgress").value == 8);
    OA_CHECK(control(root, "MainProgress").range == 100);
    OA_CHECK(!control(root, "Background").frames.empty());
    OA_CHECK(!control(root, "AnimatedControl").frames.empty());
    for (int i = 0; i < 7; ++i) {
        const auto suffix = std::to_string(i);
        for (const auto* field : {"PlayerName", "PlayerPercent"}) {
            OA_CHECK(!control(root, field + suffix).enabled);
            OA_CHECK(shown(root, field + suffix).empty());
        }
        const auto& bar = control(root, "PlayerProgress" + suffix);
        OA_CHECK(!bar.enabled && bar.value == 0);
    }
}

/// Follows the installed journal and dismisses each layer back to the active game.
void walk(const std::filesystem::path& home, const oa::AssetStore& store) {
    auto match = std::make_unique<oa::kingdoms::KingdomsGame>();
    Adventure game(store, *match);
    game.open(home);
    OA_CHECK(game.problem.empty() && game.screen == Screen::choice);
    opening(read(store, "guis/bod.gui"));
    game.click("Cancel");
    OA_CHECK(game.screen == Screen::menu);
    game.open(home);
    game.key('a');
    game.click("OK");
    OA_CHECK(game.screen == Screen::book && game.mission() == "takmission01_mt");
    OA_CHECK(game.book.children.size() == 14);
    OA_CHECK(shown(game.book, "BookOf") == "Book of");
    OA_CHECK(shown(game.book, "BookName") == "a");
    OA_CHECK(shown(game.book, "C") == "C" && shown(game.book, "Hapter") == "HAPTER");
    OA_CHECK(shown(game.book, "ChapterNumber") == "1");
    OA_CHECK(shown(game.book, "ChapterText") == "All Hell Broken Loose");
    OA_CHECK(shown(game.book, "HelpText") == "Tooltip");
    OA_CHECK(control(game.book, "ChangeUser").help.text.text == "Change User Name/Campaign");
    OA_CHECK(control(game.book, "ChapterImage").frames.at(0).frame == 1);
    unlock(game);
    check_buttons(game, 0, 2);
    game.click("PreviousPage");
    OA_CHECK(game.mission() == "takmission01_mt");
    game.click("NextPage");
    OA_CHECK(game.mission() == "takmission02_mt");
    OA_CHECK(shown(game.root, "ChapterNumber") == "2");
    OA_CHECK(control(game.root, "ChapterImage").frames.at(0).frame == 2);
    check_buttons(game, 2, 2);
    game.click("PreviousPage");
    OA_CHECK(game.mission() == "takmission01_mt");
    game.click("ChangeUser");
    OA_CHECK(game.screen == Screen::choice);
    game.click("IronPlague", true);
    OA_CHECK(game.screen == Screen::book && game.mission() == "takx01_dh");
    OA_CHECK(control(game.root, "ChapterImage").frames.at(0).frame == 50);
    OA_CHECK(shown(game.root, "ChapterText") == "Blood and Gold");
    game.click("ChangeUser");
    game.click("Cancel");
    OA_CHECK(game.screen == Screen::book && game.mission() == "takx01_dh");
    game.click("ChangeUser");
    game.click("BookOfDarien", true);
    game.click("LoadGame");
    OA_CHECK(game.screen == Screen::saves && game.problem.empty());
    game.click("Cancel");
    game.click("Play");
    OA_CHECK(game.screen == Screen::loading);
    load_screen(game.root);
    int wraps = 0;
    auto wrap = [](void* context, const Widget& label, std::string& text) {
        ++*static_cast<int*>(context);
        OA_CHECK(label.width > 0 && !label.font.name.text.empty());
        OA_CHECK(
            text == "\x95 Go north and find the town of Abiad.\r\n"
                    "\x95 Get Emen to the well on the East side of town.\r\n"
                    "\x95 Protect Emen at all costs."
        );
        text = "One\nTwo\nThree\nFour\nFive\nSix\nSeven\nEight\nNine\nTen";
    };
    match->pause_bit = 4;
    game.brief(false, wrap, &wraps);
    OA_CHECK(wraps == 1 && game.screen == Screen::briefing);
    OA_CHECK(match->pause_bit == 5);
    OA_CHECK(game.root.x == 1 && game.root.y == 46);
    OA_CHECK(shown(game.root, "Static0") == "Paused");
    OA_CHECK(shown(game.root, "Line0") == "Chapter 1");
    OA_CHECK(shown(game.root, "Line1") == "All Hell Broken Loose");
    int number = 2;
    for (auto word : {"One", "Two", "Three", "Four", "Five", "Six", "Seven", "Eight", "Nine"})
        OA_CHECK(shown(game.root, "Line" + std::to_string(number++)) == word);
    game.brief(true, wrap, &wraps);
    OA_CHECK(wraps == 2 && game.screen == Screen::information);
    auto* list = info_list(game.root);
    OA_CHECK(list && list->first_row == 0 && game.rows.hide_selection == 1);
    OA_CHECK(control(game.root, "PanelPlacementGuide").children.at(0).x == 101);
    OA_CHECK(control(game.root, "PanelPlacementGuide").children.at(0).y == 166);
    OA_CHECK(shown(*list, "BriefingText") == "One");
    game.click("decbutton");
    OA_CHECK(list->first_row == 1);
    game.click("incbutton");
    OA_CHECK(list->first_row == 0);
    game.key(0x40000051);
    OA_CHECK(list->first_row == 1);
    game.key(0x40000052);
    OA_CHECK(list->first_row == 0);
    game.key(0x40000051);
    game.click("Briefing");
    OA_CHECK(info_list(game.root)->first_row == 0 && wraps == 3);
    game.key(0x40000051);
    game.click("Briefing");
    OA_CHECK(info_list(game.root)->first_row == 0 && wraps == 4);
    OA_CHECK(control(game.root, "PanelPlacementGuide").children.size() == 1);
    auto& radio = control(control(game.root, "GroupBox0"), "Briefing");
    radio.kind = oa::formats::gui::Kind::static_widget;
    game.click("Briefing");
    OA_CHECK(wraps == 4 && game.screen == Screen::information);
    game.click("Ok");
    OA_CHECK(game.screen == Screen::briefing && match->pause_bit == 5);
    game.brief(true, wrap, &wraps);
    OA_CHECK(info_list(game.root)->first_row == 0 && wraps == 5);
    OA_CHECK(control(game.root, "PanelPlacementGuide").children.size() == 1);
    game.back();
    game.back();
    OA_CHECK(game.screen == Screen::loading && match->pause_bit == 4);
    match->pause_bit = 5;
    game.brief(false, wrap, &wraps);
    game.back();
    OA_CHECK(match->pause_bit == 4);
    match->pause_bit = 5;
    game.back();
    OA_CHECK(game.screen == Screen::book && game.mission() == "takmission01_mt");
    game.click("Play");
    OA_CHECK(game.screen == Screen::loading);
    load_screen(game.root);
    game.back();
    game.click("Previous");
    OA_CHECK(game.screen == Screen::menu && match->pause_bit == 5);
}
} // namespace

int main() {
    page_buttons();
    const auto folder = oa::test::require_kingdoms_game_directory("the campaign screens");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    const auto home = std::filesystem::temp_directory_path() /
                      ("oa-campaign-" + std::to_string(std::random_device{}()));
    if (!std::filesystem::create_directory(home)) {
        OA_CHECK(false);
        return oa::test::check_exit_status();
    }
    walk(home, store);
    chapter_pictures(home, store);
    partial_install(home, store);
    fresh_book(home, store);
    favorites(home, store);
    last_page(home, store);
    profiles_on_disk(store);
    incomplete_book(home, store);
    catalogue(home, store);
    added_books(home, store);
    damaged_install(home, store);
    saved_chapters(home, store);
    installed_players(home, store);
    std::ifstream atlas(folder / atlas_page);
    const std::string text{std::istreambuf_iterator<char>(atlas), {}};
    OA_CHECK(text.find("<TITLE>Total Annihilation: Kingdoms</TITLE>") != std::string::npos);
    OA_CHECK(text.find("index2.html") != std::string::npos);
    std::filesystem::remove_all(home);
    return oa::test::check_exit_status();
}
