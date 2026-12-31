// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// World sprites, explosion and energy lifetimes, order previews and ring drawing.
#include "effect_releases.hpp"
#include "oa/kingdoms/present/effects.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/ui/range_rings.hpp"

#include <algorithm>
#include <bit>
#include <cstring>
#include <new>
#include <vector>

namespace {
using namespace effect_releases;
using namespace oa::kingdoms;
using namespace oa::kingdoms::present::effects;
using oa::formats::gaf::Sequence;
using oa::formats::gaf::Frame;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/effects/tests/cases/world_effects_test.txt"
};

enum AdvanceBuffer : int8_t { advance_nodes, advance_seq };

struct AdvanceCase {
    oa::test::Ref nodes_first{};
    oa::test::Ref nodes_last{};
    oa::test::Ref nodes_second{};
    oa::test::Ref nodes_prev{};
    oa::test::Ref nodes_end{};
    oa::test::Ref nodes_back{};
    oa::test::Ref nodes_a{};
    oa::test::Ref nodes_b{};
    uint16_t nodes_time{};
    uint16_t nodes_frame{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    oa::test::Ref head{};
    uint32_t count{};
    bool count_written{};
    uint32_t count_after{};
    /// Index into advance_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into advance_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AdvanceCalled : uint8_t { advance_calls_release };

inline const auto& advance_cases = reference_file.cases<AdvanceCase, 5>("advance");
inline const auto& advance_changes = reference_file.changes<17>("advance");
inline const auto& advance_calls = reference_file.calls<AdvanceCalled, 1, 4>("advance");

enum BurstBuffer : int8_t {
    burst_emitter,
    burst_nodes,
    burst_stream,
    burst_seq,
    burst_unit,
    burst_model,
    burst_defs,
    burst_side,
    burst_alternate
};

struct BurstCase {
    oa::test::Ref model_ref{};
    uint32_t direction{};
    oa::test::Ref sequence{};
    oa::test::Ref emitter_head{};
    uint32_t emitter_live{};
    uint32_t emitter_capacity{};
    oa::test::Ref emitter_owner{};
    int32_t emitter_radius{};
    int32_t emitter_span{};
    oa::test::Ref nodes_first{};
    oa::test::Ref nodes_last{};
    oa::test::Ref nodes_next{};
    oa::test::Ref nodes_after{};
    oa::test::Ref nodes_more{};
    oa::test::Ref nodes_tailnext{};
    oa::test::Ref nodes_tailprev{};
    uint32_t stream_seed{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    int32_t unit_height{};
    oa::test::Ref unit_definition{};
    oa::test::Ref model_emitter{};
    oa::test::Ref model_unit{};
    oa::test::Ref defs_side{};
    oa::test::Ref side_sparkle{};
    uint16_t alternate_frames{};
    uint16_t alternate_repeat{};
    uint32_t alternate_picture{};
    uint16_t alternate_duration{};
    uint16_t alternate_second{};
    oa::test::Ref free_nodes{};
    /// Index into burst_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into burst_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BurstCalled : uint8_t { burst_calls_thread };

inline const auto& burst_cases = reference_file.cases<BurstCase, 4>("burst");
inline const auto& burst_changes = reference_file.changes<57>("burst");
inline const auto& burst_calls = reference_file.calls<BurstCalled, 1, 4>("burst");

enum ChooseBuffer : int8_t { choose_table, choose_items, choose_stream };

struct ChooseCase {
    int32_t index{};
    oa::test::Ref table_name_a{};
    int32_t table_count_a{};
    oa::test::Ref table_array_a{};
    oa::test::Ref table_name_b{};
    int32_t table_count_b{};
    oa::test::Ref table_array_b{};
    uint32_t items_ids[4]{};
    uint32_t stream_seed{};
    oa::test::Ref classes{};
    oa::test::Ref result{};
    /// Index into choose_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into choose_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ChooseCalled : uint8_t { choose_calls_thread };

inline const auto& choose_cases = reference_file.cases<ChooseCase, 8>("choose");
inline const auto& choose_changes = reference_file.changes<32>("choose");
inline const auto& choose_calls = reference_file.calls<ChooseCalled, 1, 8>("choose");

enum CirclesBuffer : int8_t {
    circles_order,
    circles_unit,
    circles_defs,
    circles_blast,
    circles_game
};

struct CirclesCase {
    uint32_t view{};
    oa::test::Ref order_ref{};
    oa::test::Ref order_owner{};
    oa::test::Ref unit_definition{};
    uint32_t unit_motion{};
    uint8_t unit_activity{};
    int16_t defs_cloak{};
    uint32_t defs_flags{};
    oa::test::Ref defs_explode{};
    uint16_t defs_reach{};
    int16_t defs_sight{};
    uint16_t blast_area{};
    uint32_t game_tick{};
    uint8_t game_sea{};
    oa::test::Ref world{};
    /// Index into circles_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CirclesCalled : uint8_t { circles_calls_circle };

inline const auto& circles_cases = reference_file.cases<CirclesCase, 3>("circles");
inline const auto& circles_calls = reference_file.calls<CirclesCalled, 6, 9>("circles");

enum CreateBuffer : int8_t { create_pool };

struct CreateCase {
    oa::test::Ref pool_active{};
    oa::test::Ref pool_free_head{};
    oa::test::Ref pool_next{};
    oa::test::Ref manager{};
    /// Index into create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CreateCalled : uint8_t { create_calls_allocate, create_calls_init };

inline const auto& create_cases = reference_file.cases<CreateCase, 2>("create");
inline const auto& create_calls = reference_file.calls<CreateCalled, 1, 3>("create");

enum DrawBuffer : int8_t { draw_nodes, draw_list };

struct DrawCase {
    oa::test::Ref list_ref{};
    oa::test::Ref nodes_first{};
    oa::test::Ref nodes_last{};
    oa::test::Ref nodes_second{};
    oa::test::Ref nodes_prev{};
    oa::test::Ref nodes_end{};
    oa::test::Ref nodes_back{};
    oa::test::Ref list_head{};
    uint32_t list_count{};
    /// Index into draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DrawCalled : uint8_t {
    draw_calls_holder,
    draw_calls_acquire,
    draw_calls_leave,
    draw_calls_sprite
};

inline const auto& draw_cases = reference_file.cases<DrawCase, 2>("draw");
inline const auto& draw_calls = reference_file.calls<DrawCalled, 1, 10>("draw");

enum EnergyBuffer : int8_t { energy_particle, energy_seq };

struct EnergyCase {
    oa::test::Ref particle_ref{};
    int32_t particle_y{};
    int32_t particle_step{};
    int32_t particle_limit{};
    oa::test::Ref particle_sequence{};
    uint16_t particle_time{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    uint8_t result{};
    /// Index into energy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& energy_cases = reference_file.cases<EnergyCase, 8>("energy");
inline const auto& energy_changes = reference_file.changes<14>("energy");

enum ExpireBuffer : int8_t { expire_pool, expire_seq, expire_game };

struct ExpireCase {
    oa::test::Ref pool_ref{};
    oa::test::Ref pool_active{};
    oa::test::Ref pool_free_head{};
    uint32_t pool_start0{};
    int32_t pool_light0{};
    uint8_t pool_timed0{};
    oa::test::Ref pool_link0{};
    oa::test::Ref pool_seq0{};
    uint16_t pool_frame0{};
    uint32_t pool_start1{};
    int32_t pool_light1{};
    uint8_t pool_timed1{};
    oa::test::Ref pool_link1{};
    oa::test::Ref pool_seq1{};
    uint16_t pool_frame1{};
    uint32_t pool_start2{};
    int32_t pool_light2{};
    uint8_t pool_timed2{};
    oa::test::Ref pool_link2{};
    oa::test::Ref pool_seq2{};
    uint16_t pool_frame2{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    uint32_t game_tick{};
    uint8_t game_sea{};
    oa::test::Ref world{};
    /// Index into expire_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into expire_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ExpireCalled : uint8_t { expire_calls_settle };

inline const auto& expire_cases = reference_file.cases<ExpireCase, 7>("expire");
inline const auto& expire_changes = reference_file.changes<43>("expire");
inline const auto& expire_calls = reference_file.calls<ExpireCalled, 1, 7>("expire");

enum ForwardBuffer : int8_t {
    forward_pool,
    forward_point,
    forward_table,
    forward_items,
    forward_seq,
    forward_stream,
    forward_game
};

struct ForwardCase {
    oa::test::Ref point_ref{};
    int32_t kind{};
    int32_t light{};
    oa::test::Ref pool_free_head{};
    oa::test::Ref pool_next{};
    uint8_t pool_timed{};
    uint32_t pool_sequence{};
    uint16_t pool_frame{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    oa::test::Ref table_name_a{};
    int32_t table_count_a{};
    oa::test::Ref table_array_a{};
    oa::test::Ref table_name_b{};
    int32_t table_count_b{};
    oa::test::Ref table_array_b{};
    oa::test::Ref items_ids{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    uint32_t stream_seed{};
    uint32_t game_tick{};
    uint8_t game_sea{};
    oa::test::Ref world{};
    oa::test::Ref classes{};
    oa::test::Ref manager{};
    /// Index into forward_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into forward_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ForwardCalled : uint8_t { forward_calls_thread, forward_calls_smoke };

inline const auto& forward_cases = reference_file.cases<ForwardCase, 2>("forward");
inline const auto& forward_changes = reference_file.changes<50>("forward");
inline const auto& forward_calls = reference_file.calls<ForwardCalled, 4, 3>("forward");

enum HeadingsBuffer : int8_t {
    headings_emitter,
    headings_nodes,
    headings_stream,
    headings_seq,
    headings_unit,
    headings_model,
    headings_defs,
    headings_side,
    headings_alternate
};

struct HeadingsCase {
    oa::test::Ref emitter_ref{};
    uint32_t amount{};
    oa::test::Ref sequence{};
    uint32_t direction{};
    oa::test::Ref emitter_head{};
    uint32_t emitter_live{};
    uint32_t emitter_capacity{};
    oa::test::Ref emitter_owner{};
    int32_t emitter_radius{};
    int32_t emitter_span{};
    oa::test::Ref nodes_first{};
    oa::test::Ref nodes_last{};
    oa::test::Ref nodes_next{};
    oa::test::Ref nodes_after{};
    oa::test::Ref nodes_more{};
    oa::test::Ref nodes_tailnext{};
    oa::test::Ref nodes_tailprev{};
    uint32_t stream_seed{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    int32_t unit_height{};
    oa::test::Ref unit_definition{};
    oa::test::Ref model_emitter{};
    oa::test::Ref model_unit{};
    oa::test::Ref defs_side{};
    oa::test::Ref side_sparkle{};
    uint16_t alternate_frames{};
    uint16_t alternate_repeat{};
    uint32_t alternate_picture{};
    uint16_t alternate_duration{};
    uint16_t alternate_second{};
    oa::test::Ref free_nodes{};
    /// Index into headings_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into headings_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HeadingsCalled : uint8_t { headings_calls_thread };

inline const auto& headings_cases = reference_file.cases<HeadingsCase, 8>("headings");
inline const auto& headings_changes = reference_file.changes<205>("headings");
inline const auto& headings_calls = reference_file.calls<HeadingsCalled, 1, 16>("headings");

enum LeaveBuffer : int8_t { leave_nodes, leave_seq };

struct LeaveCase {
    oa::test::Ref nodes_first{};
    oa::test::Ref nodes_last{};
    oa::test::Ref nodes_second{};
    oa::test::Ref nodes_prev{};
    oa::test::Ref nodes_end{};
    oa::test::Ref nodes_back{};
    oa::test::Ref nodes_a{};
    oa::test::Ref nodes_b{};
    uint16_t nodes_time{};
    uint16_t nodes_frame{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    oa::test::Ref head{};
    uint32_t count{};
    bool count_written{};
    uint32_t count_after{};
    /// Index into leave_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into leave_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LeaveCalled : uint8_t { leave_calls_release };

inline const auto& leave_cases = reference_file.cases<LeaveCase, 2>("leave");
inline const auto& leave_changes = reference_file.changes<3>("leave");
inline const auto& leave_calls = reference_file.calls<LeaveCalled, 1, 2>("leave");

enum LoadingBuffer : int8_t { loading_nodes, loading_seq };

struct LoadingCase {
    oa::test::Ref nodes_first{};
    oa::test::Ref nodes_last{};
    oa::test::Ref nodes_second{};
    oa::test::Ref nodes_prev{};
    oa::test::Ref nodes_end{};
    oa::test::Ref nodes_back{};
    oa::test::Ref nodes_a{};
    oa::test::Ref nodes_b{};
    uint16_t nodes_time{};
    uint16_t nodes_frame{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    oa::test::Ref head{};
    uint32_t count{};
    bool count_written{};
    uint32_t count_after{};
    /// Index into loading_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into loading_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadingCalled : uint8_t { loading_calls_release };

inline const auto& loading_cases = reference_file.cases<LoadingCase, 2>("loading");
inline const auto& loading_changes = reference_file.changes<3>("loading");
inline const auto& loading_calls = reference_file.calls<LoadingCalled, 1, 2>("loading");

enum PiecesBuffer : int8_t {
    pieces_orders,
    pieces_kinds,
    pieces_unit,
    pieces_defs,
    pieces_game,
    pieces_prefs,
    pieces_frame
};

struct PiecesCase {
    oa::test::Ref unit_ref{};
    uint32_t mask{};
    oa::test::Ref frame_ref{};
    uint32_t style{};
    int32_t extra{};
    oa::test::Ref orders_next{};
    uint8_t orders_kind{};
    uint8_t orders_other{};
    int32_t orders_a{};
    int32_t orders_b{};
    int32_t orders_type{};
    uint32_t orders_target{};
    int32_t orders_x{};
    uint32_t kinds_bits{};
    uint32_t kinds_other{};
    oa::test::Ref unit_orders{};
    oa::test::Ref unit_definition{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint32_t game_toggle{};
    oa::test::Ref game_rows{};
    oa::test::Ref prefs_flags{};
    uint8_t prefs_left{};
    uint8_t prefs_right{};
    int32_t frame_x{};
    int32_t frame_z{};
    oa::test::Ref world{};
    oa::test::Ref settings{};
    oa::test::Ref scripts{};
    /// Index into pieces_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PiecesCalled : uint8_t {
    pieces_calls_lookup,
    pieces_calls_visible,
    pieces_calls_path,
    pieces_calls_target,
    pieces_calls_weapon,
    pieces_calls_circles,
    pieces_calls_labels
};

using PiecesCall = oa::test::Call<PiecesCalled, 4>;

inline const auto& pieces_cases = reference_file.cases<PiecesCase, 8>("pieces");
inline const auto& pieces_calls = reference_file.calls<PiecesCalled, 4, 117>("pieces");

enum PlaysBuffer : int8_t { plays_plays, plays_slots, plays_seq, plays_game, plays_other };

struct PlaysCase {
    oa::test::Ref plays_a{};
    oa::test::Ref plays_b{};
    oa::test::Ref slots_one{};
    oa::test::Ref slots_two{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    int32_t game_count{};
    oa::test::Ref game_list{};
    uint16_t other_frames{};
    uint16_t other_repeat{};
    uint32_t other_picture{};
    uint16_t other_duration{};
    uint16_t other_second{};
    oa::test::Ref world{};
    /// Index into plays_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& plays_cases = reference_file.cases<PlaysCase, 4>("plays");
inline const auto& plays_changes = reference_file.changes<6>("plays");

enum PlayvisitsBuffer : int8_t {
    playvisits_plays,
    playvisits_slots,
    playvisits_seq,
    playvisits_game,
    playvisits_other
};

struct PlayvisitsCase {
    oa::test::Ref plays_a{};
    oa::test::Ref plays_b{};
    oa::test::Ref slots_one{};
    oa::test::Ref slots_two{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    int32_t game_count{};
    oa::test::Ref game_list{};
    uint16_t other_frames{};
    uint16_t other_repeat{};
    uint32_t other_picture{};
    uint16_t other_duration{};
    uint16_t other_second{};
    oa::test::Ref world{};
    /// Index into playvisits_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PlayvisitsCalled : uint8_t { playvisits_calls_tick };

inline const auto& playvisits_cases = reference_file.cases<PlayvisitsCase, 4>("playvisits");
inline const auto& playvisits_calls = reference_file.calls<PlayvisitsCalled, 1, 3>("playvisits");

enum PreviewBuffer : int8_t {
    preview_order,
    preview_point,
    preview_rows,
    preview_model,
    preview_side,
    preview_text,
    preview_game,
    preview_owner
};

struct PreviewCase {
    uint32_t view{};
    oa::test::Ref order_ref{};
    oa::test::Ref point_ref{};
    uint32_t style{};
    uint16_t order_type{};
    oa::test::Ref order_target{};
    oa::test::Ref order_object{};
    int32_t order_x{};
    int32_t order_y{};
    int32_t order_z{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    oa::test::Ref rows_model{};
    oa::test::Ref rows_side{};
    uint16_t rows_angle{};
    int32_t rows_left{};
    int32_t rows_bottom{};
    int32_t rows_near_z{};
    int32_t rows_right{};
    int32_t rows_far_z{};
    oa::test::Ref rows_name{};
    uint32_t rows_length{};
    oa::test::Ref model_emitter{};
    oa::test::Ref model_unit{};
    oa::test::Ref side_sparkle{};
    uint8_t text_letter{};
    uint8_t text_refs{};
    uint8_t text_pad{};
    oa::test::Ref game_rows{};
    oa::test::Ref world{};
    uint16_t type_after{};
    uint32_t definition{};
    uint32_t script_machine{};
    int16_t health{};
    uint32_t flags{};
    uint16_t heading{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    bool type_after_written{};
    uint16_t type_after_after{};
    bool definition_written{};
    uint32_t definition_after{};
    bool script_machine_written{};
    uint32_t script_machine_after{};
    bool health_written{};
    int16_t health_after{};
    bool flags_written{};
    uint32_t flags_after{};
    bool heading_written{};
    uint16_t heading_after{};
    bool x_written{};
    int32_t x_after{};
    bool y_written{};
    int32_t y_after{};
    bool z_written{};
    int32_t z_after{};
    /// Index into preview_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into preview_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PreviewCalled : uint8_t {
    preview_calls_copy,
    preview_calls_visible,
    preview_calls_prepare,
    preview_calls_load,
    preview_calls_extent,
    preview_calls_allocate,
    preview_calls_paint
};

using PreviewCall = oa::test::Call<PreviewCalled, 2>;

inline const auto& preview_cases = reference_file.cases<PreviewCase, 10>("preview");
inline const auto& preview_changes = reference_file.changes<107>("preview");
inline const auto& preview_calls = reference_file.calls<PreviewCalled, 2, 40>("preview");

enum RingBuffer : int8_t {
    ring_unit,
    ring_model,
    ring_defs,
    ring_seq,
    ring_point,
    ring_frame,
    ring_device,
    ring_game,
    ring_extra
};

struct RingCase {
    oa::test::Ref unit_ref{};
    oa::test::Ref frame_ref{};
    oa::test::Ref point_ref{};
    oa::test::Ref unit_definition{};
    oa::test::Ref unit_object{};
    int32_t model_radius{};
    oa::test::Ref model_sequence{};
    oa::test::Ref defs_range{};
    int32_t defs_size0{};
    int32_t defs_size1{};
    int32_t defs_size2{};
    /// Bit pattern.
    uint32_t defs_edge0{};
    /// Bit pattern.
    uint32_t defs_edge1{};
    /// Bit pattern.
    uint32_t defs_edge2{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    int32_t frame_x{};
    int32_t frame_z{};
    oa::test::Ref device_table{};
    oa::test::Ref game_joy{};
    oa::test::Ref game_armor{};
    oa::test::Ref game_attack{};
    int32_t game_clip[4]{};
    int32_t extra_size{};
    /// Bit pattern.
    uint32_t extra_edge{};
    oa::test::Ref world{};
    /// Index into ring_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ring_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RingCalled : uint8_t {
    ring_calls_holder,
    ring_calls_acquire,
    ring_calls_first,
    ring_calls_second,
    ring_calls_blit,
    ring_calls_leave
};

inline const auto& ring_cases = reference_file.cases<RingCase, 9>("ring");
inline const auto& ring_changes = reference_file.changes<28>("ring");
inline const auto& ring_calls = reference_file.calls<RingCalled, 6, 665>("ring");

enum SpawnBuffer : int8_t {
    spawn_pool,
    spawn_point,
    spawn_table,
    spawn_items,
    spawn_seq,
    spawn_stream,
    spawn_game
};

struct SpawnCase {
    oa::test::Ref pool_ref{};
    oa::test::Ref point_ref{};
    int32_t kind{};
    int32_t light{};
    oa::test::Ref pool_free_head{};
    oa::test::Ref pool_next{};
    uint8_t pool_timed{};
    uint32_t pool_sequence{};
    uint16_t pool_frame{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    oa::test::Ref table_name_a{};
    int32_t table_count_a{};
    oa::test::Ref table_array_a{};
    oa::test::Ref table_name_b{};
    int32_t table_count_b{};
    oa::test::Ref table_array_b{};
    oa::test::Ref items_ids{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    uint32_t stream_seed{};
    uint32_t game_tick{};
    uint8_t game_sea{};
    oa::test::Ref world{};
    oa::test::Ref classes{};
    oa::test::Ref manager{};
    /// Index into spawn_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into spawn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SpawnCalled : uint8_t { spawn_calls_thread, spawn_calls_smoke };

inline const auto& spawn_cases = reference_file.cases<SpawnCase, 6>("spawn");
inline const auto& spawn_changes = reference_file.changes<83>("spawn");
inline const auto& spawn_calls = reference_file.calls<SpawnCalled, 4, 3>("spawn");

enum StartBuffer : int8_t { start_pool, start_cache };

struct StartCase {
    oa::test::Ref pool_ref{};
    uint32_t pool_first_slot{};
    uint32_t pool_last_slot{};
    uint32_t pool_first_word{};
    uint32_t pool_last_word{};
    uint32_t pool_last_link{};
    uint32_t pool_active{};
    uint32_t pool_cache[4]{};
    uint32_t cache_owner{};
    oa::test::Ref result{};
    /// Index into start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into start_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StartCalled : uint8_t { start_calls_allocate };

inline const auto& start_cases = reference_file.cases<StartCase, 1>("start");
inline const auto& start_changes = reference_file.changes<918>("start");
inline const auto& start_calls = reference_file.calls<StartCalled, 2, 1>("start");

enum TakeBuffer : int8_t { take_pool };

struct TakeCase {
    oa::test::Ref pool_ref{};
    oa::test::Ref pool_active{};
    oa::test::Ref pool_free_head{};
    oa::test::Ref pool_next{};
    oa::test::Ref result{};
    /// Index into take_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& take_cases = reference_file.cases<TakeCase, 3>("take");
inline const auto& take_changes = reference_file.changes<7>("take");

enum UnloadBuffer : int8_t { unload_table, unload_names, unload_arrays };

struct UnloadCase {
    oa::test::Ref table_name_a{};
    int32_t table_count_a{};
    oa::test::Ref table_array_a{};
    oa::test::Ref table_name_b{};
    int32_t table_count_b{};
    oa::test::Ref table_array_b{};
    oa::test::Ref classes{};
    int32_t count{};
    bool count_written{};
    int32_t count_after{};
    /// Index into unload_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum UnloadCalled : uint8_t { unload_calls_release };

inline const auto& unload_cases = reference_file.cases<UnloadCase, 4>("unload");
inline const auto& unload_calls = reference_file.calls<UnloadCalled, 1, 11>("unload");

enum VelocityBuffer : int8_t { velocity_particle, velocity_unit, velocity_point, velocity_seq };

struct VelocityCase {
    oa::test::Ref particle_ref{};
    oa::test::Ref unit_ref{};
    oa::test::Ref point_ref{};
    int32_t speed{};
    int32_t span{};
    oa::test::Ref seq_ref{};
    uint8_t flag{};
    int32_t particle_y{};
    int32_t particle_step{};
    int32_t particle_limit{};
    oa::test::Ref particle_sequence{};
    uint16_t particle_time{};
    int32_t unit_height{};
    oa::test::Ref unit_definition{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    oa::test::Ref result{};
    /// Index into velocity_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& velocity_cases = reference_file.cases<VelocityCase, 4>("velocity");
inline const auto& velocity_changes = reference_file.changes<67>("velocity");

/// Buffer tokens in a case start at a common base, with a gap between records.
struct Buffers {
    std::vector<uint32_t> base{};

    explicit Buffers(std::initializer_list<uint32_t> sizes) {
        uint32_t next = 0x38001000;
        for (auto bytes : sizes) {
            base.push_back(next);
            next += (bytes + 271u) & ~255u;
        }
    }

    uint32_t operator()(auto ref) const {
        return (ref.buffer < 0 ? 0u : base.at(size_t(ref.buffer))) + uint32_t(ref.offset);
    }
};

/// Compare the entire record including unchanged fields.
template <class T>
void check_record(
    const auto& c, const auto& changes, int buffer, T before, const T& after, uint32_t start = 0
) {
    auto* bytes = reinterpret_cast<uint8_t*>(&before);
    for (auto i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto change = changes[i];
        if (change.buffer == buffer) {
            OA_CHECK(change.offset >= start && change.offset - start < sizeof(T));
            if (change.offset - start < sizeof(T))
                bytes[change.offset - start] = change.value;
        }
    }
    if (std::memcmp(&after, &before, sizeof(T)) != 0) {
        const auto* result = reinterpret_cast<const uint8_t*>(&after);
        for (size_t i = 0; i < sizeof(T); ++i) {
            if (result[i] == bytes[i])
                continue;
            std::fprintf(
                stderr,
                "buffer %d byte %zu got %u expected %u\n",
                buffer,
                i,
                unsigned(result[i]),
                unsigned(bytes[i])
            );
            OA_CHECK(result[i] == bytes[i]);
            break;
        }
    }
}

struct Drawing;

struct Pictures {

    uint32_t first{};
    Sequence sprite{};
    uint32_t second{};
    Sequence other{};
    std::vector<uint32_t> seen{};
    Drawing* drawing{};

    PictureHooks hooks() {
        return {this, [](void* context, oa_ref32 id) -> const Sequence& {
                    auto& p = *static_cast<Pictures*>(context);
                    p.seen.push_back(id);
                    OA_CHECK(id == p.first || id == p.second);
                    return id == p.first ? p.sprite : p.other;
                }};
    }
};

Sequence sequence(uint16_t frames, uint16_t repeat, uint16_t first, uint16_t next) {
    Sequence result{};
    result.frames.resize(frames);
    result.repeat_flags = repeat;
    result.frames[0].duration = first;
    result.frames[1].duration = next;
    return result;
}

Pictures pictures(const auto& c, uint32_t token) {
    return {token, sequence(c.seq_frames, c.seq_repeat, c.seq_duration, c.seq_second)};
}

enum AppendPictureBuffer : int8_t {
    append_picture_nodes,
    append_picture_seq,
    append_picture_origin
};

struct AppendPictureCase {
    oa::test::Ref point{};
    oa::test::Ref art{};
    oa::test::Ref nodes_first{};
    oa::test::Ref nodes_last{};
    oa::test::Ref nodes_second{};
    oa::test::Ref nodes_prev{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    int32_t origin_pos[3]{};
    oa::test::Ref head{};
    uint32_t count{};
    bool count_written{};
    uint32_t count_after{};
    /// Index into append_picture_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into append_picture_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AppendPictureCalled : uint8_t { append_picture_calls_allocate };

inline const auto& append_picture_cases =
    reference_file.cases<AppendPictureCase, 6>("append_picture");
inline const auto& append_picture_changes = reference_file.changes<72>("append_picture");
inline const auto& append_picture_calls =
    reference_file.calls<AppendPictureCalled, 1, 4>("append_picture");

void check_append_picture() {
    const Buffers b{96, 56, 12};
    for (const auto& c : append_picture_cases) {
        auto pics = pictures(c, b.base[append_picture_seq]);
        std::array<SpriteNode, 3> nodes{};
        nodes[0].next = b(c.nodes_first);
        nodes[0].previous = b(c.nodes_last);
        nodes[1].next = b(c.nodes_second);
        nodes[1].previous = b(c.nodes_prev);
        const auto before = nodes;
        std::array<oa_ref32, 2> spare{};
        if (c.call_count) {
            const auto& allocation = append_picture_calls[c.first_call];
            OA_CHECK(c.call_count == 1 && allocation.called == append_picture_calls_allocate);
            OA_CHECK(allocation.arguments[0].offset == sizeof(SpriteNode));
            spare[0] = b(allocation.result);
        }
        WorldSprites list{
            {b.base[append_picture_nodes], nodes}, b(c.head), c.count, spare, c.call_count
        };
        render_append_world_sprite(
            list, {c.origin_pos[0], c.origin_pos[1], c.origin_pos[2]}, b(c.art), pics.hooks()
        );
        check_record(c, append_picture_changes, append_picture_nodes, before, nodes);
        OA_CHECK(list.count == (c.count_written ? c.count_after : c.count));
        OA_CHECK(list.returned == 0 && pics.seen.size() == c.call_count);
        if (c.call_count) {
            render_clear_effects_on_leave(list);
            OA_CHECK(list.count == 0 && list.returned == c.count + 1);
            OA_CHECK(spare[list.returned - 1] == b(append_picture_calls[c.first_call].result));
        }
    }
}

void check_list(const auto& cases, const auto& changes, const auto& calls, auto run) {
    const Buffers b{96, 56};
    for (const auto& c : cases) {
        auto pics = pictures(c, b.base[1]);
        std::array<SpriteNode, 3> nodes{};
        nodes[0].next = b(c.nodes_first);
        nodes[0].previous = b(c.nodes_last);
        nodes[1].next = b(c.nodes_second);
        nodes[1].previous = b(c.nodes_prev);
        nodes[2].next = b(c.nodes_end);
        nodes[2].previous = b(c.nodes_back);
        nodes[1].sprite.cursor.sequence = b(c.nodes_a);
        nodes[2].sprite.cursor.sequence = b(c.nodes_b);
        nodes[1].sprite.cursor.remaining = c.nodes_time;
        nodes[2].sprite.cursor.frame = c.nodes_frame;
        const auto before = nodes;
        std::array<oa_ref32, 2> released{};
        WorldSprites list{{b.base[0], nodes}, b(c.head), c.count, released};
        run(list, pics.hooks());
        check_record(c, changes, 0, before, nodes);
        OA_CHECK(list.count == (c.count_written ? c.count_after : c.count));
        OA_CHECK(list.returned == c.call_count);
        for (size_t i = 0; i < c.call_count; ++i)
            OA_CHECK(released[i] == b(calls[c.first_call + i].arguments[0]));
    }
}

/// Check the changed cursors and the sequence visits in separate runs.
void check_plays(const auto& cases, bool separate = false) {
    const Buffers b{24, 8, 56, 95744, 56};
    for (const auto& c : cases) {
        KingdomsGame game{};
        game.anim_play_count = c.game_count;
        game.anim_play_list = b(c.game_list);
        auto pics = pictures(c, b.base[plays_seq]);
        pics.second = b.base[plays_other];
        pics.other = sequence(c.other_frames, c.other_repeat, c.other_duration, c.other_second);
        std::array<KingdomsFeatureCursor, 2> cursors{};
        cursors[0].sequence = b(c.plays_a);
        cursors[1].sequence = b(c.plays_b);
        const auto before = cursors;
        const oa_ref32 slots[] = {b(c.slots_one), b(c.slots_two)};

        struct Storage {
            oa_ref32 first;
            std::array<KingdomsFeatureCursor, 2>& entries;
        } storage{b.base[plays_plays], cursors};

        EffectRecords<KingdomsFeatureCursor> access{b.base[plays_plays], cursors};
        if (separate) {
            access.context = &storage;
            access.records = {};
            access.resolve = [](void* context, oa_ref32 link) -> KingdomsFeatureCursor& {
                const auto& table = *static_cast<Storage*>(context);
                return table.entries.at((link - table.first) / sizeof(KingdomsFeatureCursor));
            };
        }
        render_tick_anim_plays(game, {b.base[plays_slots], slots}, access, pics.hooks());
        if constexpr (requires { c.first_change; }) {
            check_record(c, plays_changes, plays_plays, before, cursors);
        } else {
            const auto visits = std::span(playvisits_calls).subspan(c.first_call, c.call_count);
            OA_CHECK(pics.seen.size() == visits.size());
            for (size_t i = 0; i < visits.size() && i < pics.seen.size(); ++i) {
                const auto cursor = visits[i].arguments[0];
                OA_CHECK(cursor.buffer == playvisits_plays);
                const auto offset = static_cast<size_t>(cursor.offset);
                OA_CHECK(offset % sizeof(KingdomsFeatureCursor) == 0);
                OA_CHECK(
                    pics.seen[i] == before.at(offset / sizeof(KingdomsFeatureCursor)).sequence
                );
            }
        }
        OA_CHECK(game.anim_play_count == c.game_count);
    }
}

// clang-format off
enum WorldNodesBuffer : int8_t { world_nodes_game, world_nodes_state, world_nodes_settings, world_nodes_los, world_nodes_grid, world_nodes_sentinel, world_nodes_a, world_nodes_b, world_nodes_c, world_nodes_frames };

struct WorldNodesCase {
    const char* name{};
    int32_t game_left{};
    int32_t game_top{};
    int32_t game_width{};
    int32_t game_height{};
    uint8_t game_viewer{};
    oa::test::Ref game_los{};
    uint32_t game_pitch{};
    uint32_t game_rows{};
    oa::test::Ref game_grid{};
    oa::test::Ref state_option{};
    uint8_t settings_fog{};
    uint8_t los_cells[16]{};
    uint16_t grid_words[16]{};
    oa::test::Ref sentinel_first{};
    oa::test::Ref a_next{};
    int32_t a_position[3]{};
    uint16_t a_frame{};
    oa::test::Ref a_sequence{};
    oa::test::Ref b_next{};
    int32_t b_position[3]{};
    uint16_t b_frame{};
    oa::test::Ref b_sequence{};
    oa::test::Ref c_next{};
    int32_t c_position[3]{};
    uint16_t c_frame{};
    oa::test::Ref c_sequence{};
    uint32_t frames_first{};
    uint32_t frames_second{};
    uint32_t frames_third{};
    oa::test::Ref match{};
    oa::test::Ref session{};
    oa::test::Ref head{};
    /// Index into world_nodes_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WorldNodesCalled : uint8_t { world_nodes_calls_draw };
using WorldNodesCall = oa::test::Call<WorldNodesCalled, 6>;

inline const auto& world_nodes_cases = reference_file.cases<WorldNodesCase, 22>("world_nodes");
inline const auto& world_nodes_calls = reference_file.calls<WorldNodesCalled, 6, 22>("world_nodes");

// clang-format on

// clang-format off
enum BehindBuffer : int8_t { behind_device, behind_holder, behind_game, behind_emitter_data, behind_head, behind_a, behind_b, behind_c, behind_unit, behind_other, behind_frames };

struct BehindCase {
    const char* name{};
    oa::test::Ref emitter{};
    int32_t game_left{};
    int32_t game_top{};
    oa::test::Ref emitter_data_head{};
    oa::test::Ref head_first{};
    oa::test::Ref a_next{};
    oa::test::Ref a_owner{};
    int32_t a_offset[3]{};
    uint16_t a_frame{};
    oa::test::Ref a_seq{};
    oa::test::Ref b_next{};
    oa::test::Ref b_owner{};
    int32_t b_offset[3]{};
    uint16_t b_frame{};
    oa::test::Ref b_seq{};
    oa::test::Ref c_next{};
    oa::test::Ref c_owner{};
    int32_t c_offset[3]{};
    uint16_t c_frame{};
    oa::test::Ref c_seq{};
    int32_t unit_pos[3]{};
    int32_t other_pos[3]{};
    uint32_t frames_first{};
    uint32_t frames_second{};
    uint32_t frames_third{};
    oa::test::Ref match{};
    /// Index into behind_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BehindCalled : uint8_t { behind_calls_holder, behind_calls_enter, behind_calls_leave, behind_calls_draw };

inline const auto& behind_cases = reference_file.cases<BehindCase, 16>("behind");
inline const auto& behind_calls = reference_file.calls<BehindCalled, 6, 81>("behind");

enum InfrontBuffer : int8_t { infront_device, infront_holder, infront_game, infront_emitter_data, infront_head, infront_a, infront_b, infront_c, infront_unit, infront_other, infront_frames };

struct InfrontCase {
    const char* name{};
    oa::test::Ref emitter{};
    int32_t game_left{};
    int32_t game_top{};
    oa::test::Ref emitter_data_head{};
    oa::test::Ref head_first{};
    oa::test::Ref a_next{};
    oa::test::Ref a_owner{};
    int32_t a_offset[3]{};
    uint16_t a_frame{};
    oa::test::Ref a_seq{};
    oa::test::Ref b_next{};
    oa::test::Ref b_owner{};
    int32_t b_offset[3]{};
    uint16_t b_frame{};
    oa::test::Ref b_seq{};
    oa::test::Ref c_next{};
    oa::test::Ref c_owner{};
    int32_t c_offset[3]{};
    uint16_t c_frame{};
    oa::test::Ref c_seq{};
    int32_t unit_pos[3]{};
    int32_t other_pos[3]{};
    uint32_t frames_first{};
    uint32_t frames_second{};
    uint32_t frames_third{};
    oa::test::Ref match{};
    /// Index into infront_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum InfrontCalled : uint8_t { infront_calls_holder, infront_calls_enter, infront_calls_leave, infront_calls_draw };

inline const auto& infront_cases = reference_file.cases<InfrontCase, 16>("infront");
inline const auto& infront_calls = reference_file.calls<InfrontCalled, 6, 84>("infront");

// clang-format on

/// Compares every submitted frame and its complete draw arguments in list order.
template <class Call, auto Draw>
struct FrameLog {
    Sequence images{};
    uint32_t ids[3]{};
    std::span<const Call> calls{};

    static const Sequence& sequence(void* context, oa_ref32 id) {
        OA_CHECK(id == 1);
        return static_cast<FrameLog*>(context)->images;
    }

    static void draw(
        void* context,
        const oa::formats::gaf::Frame* frame,
        int32_t x,
        int32_t y,
        uint8_t blend,
        int32_t tint,
        uint32_t alpha
    ) {
        auto& trace = *static_cast<FrameLog*>(context);
        OA_CHECK(!trace.calls.empty());
        if (trace.calls.empty())
            return;
        const auto& call = trace.calls.front();
        trace.calls = trace.calls.subspan(1);
        const auto id = frame ? trace.ids[frame - trace.images.frames.data()] : 0;
        OA_CHECK(call.called == Draw && call.argument_count == 6);
        OA_CHECK(call.arguments[0].offset == id);
        OA_CHECK(static_cast<int32_t>(call.arguments[1].offset) == x);
        OA_CHECK(static_cast<int32_t>(call.arguments[2].offset) == y);
        OA_CHECK(call.arguments[3].offset == blend);
        OA_CHECK(call.arguments[4].offset == tint);
        OA_CHECK(call.arguments[5].offset == alpha);
    }
};

using VisibleFrames = FrameLog<WorldNodesCall, world_nodes_calls_draw>;

template <class Log, auto Holder, auto Enter, auto Leave>
struct EnergyDevice {
    Log* log{};
    KingdomsDrawHolder holder{};

    void check(auto kind) {
        OA_CHECK(!log->calls.empty());
        if (log->calls.empty())
            return;
        OA_CHECK(log->calls.front().called == kind);
        log->calls = log->calls.subspan(1);
    }

    oa::kingdoms::present::core::HandlerDrawHooks hooks() {
        oa::kingdoms::present::core::HandlerDrawHooks draw{};
        draw.context = this;
        draw.holder = [](void* p) -> KingdomsDrawHolder& {
            auto& self = *static_cast<EnergyDevice*>(p);
            self.check(Holder);
            return self.holder;
        };
        draw.acquire = [](void* p, KingdomsDrawHolder& h) {
            static_cast<EnergyDevice*>(p)->check(Enter);
            ++h.use_count;
            return oa_ref32{1};
        };
        draw.leave = [](void* p, KingdomsDrawHolder& h) {
            static_cast<EnergyDevice*>(p)->check(Leave);
            --h.use_count;
        };
        return draw;
    }
};

template <auto Draw, auto Holder, auto Enter, auto Leave, class Call, size_t N>
void check_energy_pass(const auto& cases, const Call (&calls)[N], auto submit) {
    using Trace = FrameLog<Call, Draw>;
    for (const auto& row : cases) {
        KingdomsGame game{};
        game.view_x = row.game_left;
        game.view_y = row.game_top;
        Trace log{
            {},
            {row.frames_first, row.frames_second, row.frames_third},
            std::span{calls}.subspan(row.first_call, row.call_count)
        };
        log.images.frames.resize(3);
        EnergyDevice<Trace, Holder, Enter, Leave> device{&log};
        KingdomsUnit units[2]{};
        const auto position = [](auto& unit, const auto& coords) {
            unit.pos_x = coords[0];
            unit.pos_y = coords[1];
            unit.pos_z = coords[2];
        };
        position(units[0], row.unit_pos);
        position(units[1], row.other_pos);
        EnergyEmitter emitter{};
        emitter.head = 1;
        EnergyNode nodes[4]{};
        const auto link = [&](auto ref) {
            return static_cast<oa_ref32>(
                1 + (ref.buffer - row.emitter_data_head.buffer) * sizeof(EnergyNode)
            );
        };
        nodes[0].next = link(row.head_first);
        const auto put =
            [&](
                EnergyNode& node, auto next, auto owner, const auto& off, uint16_t frame, auto seq
            ) {
                node.next = link(next);
                auto& p = node.particle;
                p.owner = owner.buffer == row.a_owner.buffer ? 1 : 1 + sizeof(KingdomsUnit);
                p.position = {off[0], off[1], off[2]};
                p.cursor.frame = frame;
                p.cursor.sequence = seq.buffer < 0 ? 0 : 1;
            };
        put(nodes[1], row.a_next, row.a_owner, row.a_offset, row.a_frame, row.a_seq);
        put(nodes[2], row.b_next, row.b_owner, row.b_offset, row.b_frame, row.b_seq);
        put(nodes[3], row.c_next, row.c_owner, row.c_offset, row.c_frame, row.c_seq);
        uint32_t random = 0;
        EnergyStore store{{1, nodes}, 0, {1, units}, random, {&log, Trace::sequence, Trace::draw}};
        submit(emitter, store, game, device.hooks());
        OA_CHECK(log.calls.empty());
        OA_CHECK(device.holder.use_count == 0);
    }
}

enum DebrisViewBuffer : int8_t {
    debris_view_game,
    debris_view_state,
    debris_view_settings,
    debris_view_los,
    debris_view_grid,
    debris_view_pool,
    debris_view_a,
    debris_view_b
};

struct DebrisViewCase {
    const char* name{};
    oa::test::Ref manager{};
    int32_t game_left{};
    int32_t game_top{};
    int32_t game_width{};
    int32_t game_height{};
    uint8_t game_viewer{};
    oa::test::Ref game_los{};
    uint32_t game_pitch{};
    uint32_t game_rows{};
    oa::test::Ref game_grid{};
    oa::test::Ref state_option{};
    uint8_t settings_fog{};
    uint8_t los_cells[16]{};
    uint16_t grid_words[16]{};
    oa::test::Ref pool_first{};
    oa::test::Ref pool_middle{};
    oa::test::Ref pool_last{};
    int32_t pool_position[3]{};
    int16_t pool_bank{};
    int16_t pool_heading{};
    int16_t pool_pitch{};
    uint32_t pool_type{};
    oa::test::Ref pool_model{};
    uint8_t pool_seat{};
    int32_t a_position[3]{};
    oa::test::Ref a_piece{};
    uint32_t a_type{};
    uint32_t a_seat{};
    uint32_t a_count{};
    uint32_t a_dirty{};
    oa::test::Ref a_owner{};
    oa::test::Ref a_root{};
    int16_t a_pitch{};
    int16_t a_heading{};
    int16_t a_bank{};
    uint16_t a_stamp{};
    uint32_t a_flags{};
    int32_t b_position[3]{};
    oa::test::Ref b_piece{};
    uint32_t b_type{};
    uint32_t b_seat{};
    uint32_t b_count{};
    uint32_t b_dirty{};
    oa::test::Ref b_owner{};
    oa::test::Ref b_root{};
    int16_t b_pitch{};
    int16_t b_heading{};
    int16_t b_bank{};
    uint16_t b_stamp{};
    uint32_t b_flags{};
    oa::test::Ref match{};
    oa::test::Ref session{};
    /// Index into debris_view_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into debris_view_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DebrisViewCalled : uint8_t { debris_view_calls_paint };

inline const auto& debris_view_cases = reference_file.cases<DebrisViewCase, 22>("debris_view");
inline const auto& debris_view_changes = reference_file.changes<440>("debris_view");
inline const auto& debris_view_calls = reference_file.calls<DebrisViewCalled, 1, 20>("debris_view");

using sim::script::calls::FlyingBlock;

/// World sprites and model previews read the same viewport and coverage.
struct EffectView {
    KingdomsGame game{};
    KingdomsMatchSettings settings{};
    sim::visibility::SightBuffers sight{};
    std::array<uint16_t, 16> words{};
    std::array<uint8_t, 16> bytes{};

    explicit EffectView(const auto& row) {
        game.periodic_seat = row.game_viewer;
        game.view_x = row.game_left;
        game.view_y = row.game_top;
        game.map_x = std::bit_cast<float>(row.game_width);
        game.map_y = std::bit_cast<float>(row.game_height);
        auto& player = game.players[row.game_viewer];
        player.los_pitch = row.game_pitch;
        player.los_rows = row.game_rows;
        settings.los_on = row.settings_fog;
        words = std::to_array(row.grid_words);
        bytes = std::to_array(row.los_cells);
        sight.grid = words.data();
        sight.los[row.game_viewer] = bytes.data();
    }
};

/// Positions and angles seen by the model draw, in call order.
struct PreviewSample {
    int32_t x{}, y{}, z{};
    uint16_t bank{}, heading{}, pitch{};
};

constexpr PreviewSample samples[] = {
    {1048576, 0, 1048576, 33536, 432, 65445},      {2637824, 196608, 2719744, 33537, 433, 65444},
    {2637824, 196608, 2719744, 33537, 433, 65444}, {1048576, 0, 1048576, 33536, 432, 65445},
    {1048576, 0, 1048576, 33536, 432, 65445},      {2637824, 196608, 2719744, 33537, 433, 65444},
    {2637824, 196608, 2719744, 33537, 433, 65444}, {1048576, 0, 1048576, 33536, 432, 65445},
    {1048576, 0, 1048576, 33536, 432, 65445},      {2162688, 983040, 2555904, 33537, 433, 65444},
    {1048576, 0, 1048576, 33536, 432, 65445},      {2637824, 196608, 2719744, 33537, 433, 65444},
    {2637824, 196608, 2719744, 33537, 433, 65444}, {1048576, 0, 1048576, 33536, 432, 65445},
    {1048576, 0, 1048576, 33536, 432, 65445},      {2637824, 196608, 2719744, 33537, 433, 65444},
    {2637824, 196608, 2719744, 33537, 433, 65444}, {1048576, 0, 1048576, 33536, 432, 65445},
    {1048576, 0, 1048576, 33536, 432, 65445},      {2162688, 983040, 2555904, 33537, 433, 65444},
};

struct FlyingModels {
    const Buffers& buffers;
    EffectStorage& storage;
    size_t next{};
    const size_t end{};

    static void paint(void* context, const KingdomsUnit& unit, FlyingBlock& block) {
        auto& self = *static_cast<FlyingModels*>(context);
        OA_CHECK(self.next < self.end);
        if (self.next >= self.end)
            return;
        const auto& call = debris_view_calls[self.next];
        OA_CHECK(call.called == debris_view_calls_paint && call.argument_count == 1);
        OA_CHECK(&self.storage.flying_block(unit.script_machine) == &block);
        OA_CHECK(&unit == &self.storage.pool.preview);
        OA_CHECK(block.machine.unit == self.buffers(call.arguments[0]));
        const auto& sample = samples[self.next++];
        OA_CHECK(unit.pos_x == sample.x && unit.pos_y == sample.y && unit.pos_z == sample.z);
        OA_CHECK(
            unit.bank == sample.bank && unit.heading == sample.heading && unit.pitch == sample.pitch
        );
        OA_CHECK(
            unit.def == block.request.definition && unit.seat_byte == uint8_t(block.request.seat)
        );
        OA_CHECK(
            unit.script_machine == self.storage.cache_base + block.request.piece -
                                       offsetof(FlyingBlock, root) + offsetof(FlyingBlock, machine)
        );
    }
};

void check_flying_models() {
    const Buffers b{
        106392, 12, 24, 16, 32, sizeof(EffectPool), sizeof(FlyingBlock), sizeof(FlyingBlock)
    };
    for (const auto& row : debris_view_cases) {
        EffectView view(row);
        EffectStorage storage{};
        storage.pool_base = b(row.manager);
        storage.cache_base = b.base.at(debris_view_a) - sizeof(storage.cache.first);
        auto& pool = render_init_effect_pool(storage);
        auto distance = [&](oa::test::Ref ref) -> oa_ref32 {
            return b(ref) ? b(ref) - storage.cache_base : 0;
        };
        pool.slots[0] = distance(row.pool_first);
        pool.slots[51] = distance(row.pool_middle);
        pool.slots[99] = distance(row.pool_last);
        auto& unit = pool.preview;
        unit.pos_x = row.pool_position[0];
        unit.pos_y = row.pool_position[1];
        unit.pos_z = row.pool_position[2];
        unit.bank = uint16_t(row.pool_bank);
        unit.heading = uint16_t(row.pool_heading);
        unit.pitch = uint16_t(row.pool_pitch);
        unit.def = row.pool_type;
        unit.script_machine = b(row.pool_model);
        unit.seat_byte = row.pool_seat;
        auto put = [&](int id,
                       const int32_t* pos,
                       oa::test::Ref piece,
                       uint32_t type,
                       uint32_t seat,
                       uint32_t count,
                       uint32_t dirty,
                       oa::test::Ref owner,
                       oa::test::Ref root,
                       int16_t pitch,
                       int16_t heading,
                       int16_t bank,
                       uint16_t stamp,
                       uint32_t flags) -> FlyingBlock& {
            const auto offset = b.base.at(size_t(id)) - b.base.at(debris_view_a);
            auto& block = *new (storage.cache.remaining.data() + offset) FlyingBlock{};
            block.request.position = {pos[0], pos[1], pos[2]};
            block.request.piece = distance(piece);
            block.request.definition = type;
            block.request.seat = seat;
            block.machine.draw_count = count;
            block.machine.transform_dirty = dirty;
            block.machine.unit = b(owner);
            block.machine.root_piece = distance(root);
            block.root.pitch = pitch;
            block.root.heading = heading;
            block.root.bank = bank;
            block.root.transform_stamp = stamp;
            block.root.flags = uint16_t(flags);
            return block;
        };
        auto& a =
            put(debris_view_a,
                row.a_position,
                row.a_piece,
                row.a_type,
                row.a_seat,
                row.a_count,
                row.a_dirty,
                row.a_owner,
                row.a_root,
                row.a_pitch,
                row.a_heading,
                row.a_bank,
                row.a_stamp,
                row.a_flags);
        const auto before_a = a;
        auto& piece_b =
            put(debris_view_b,
                row.b_position,
                row.b_piece,
                row.b_type,
                row.b_seat,
                row.b_count,
                row.b_dirty,
                row.b_owner,
                row.b_root,
                row.b_pitch,
                row.b_heading,
                row.b_bank,
                row.b_stamp,
                row.b_flags);
        const auto before_b = piece_b;
        const auto before = pool;
        FlyingModels calls{b, storage, row.first_call, row.first_call + row.call_count};
        render_draw_flying_pieces(
            storage, view.game, view.settings, view.sight, {&calls, FlyingModels::paint}
        );
        OA_CHECK(calls.next == calls.end);
        check_record(row, debris_view_changes, debris_view_pool, before, pool);
        check_record(row, debris_view_changes, debris_view_a, before_a, a);
        check_record(row, debris_view_changes, debris_view_b, before_b, piece_b);
    }
}

void check_visible_sprites() {
    for (const auto& row : world_nodes_cases) {
        EffectView view(row);
        constexpr oa_ref32 base = 1;
        const auto link = [](oa::test::Ref ref) -> oa_ref32 {
            OA_CHECK(ref.buffer >= world_nodes_sentinel && ref.buffer <= world_nodes_c);
            return base +
                   static_cast<oa_ref32>(ref.buffer - world_nodes_sentinel) * sizeof(SpriteNode);
        };
        SpriteNode nodes[4]{};
        nodes[0].next = link(row.sentinel_first);
        const auto put = [&](size_t i,
                             oa::test::Ref next,
                             const int32_t* p,
                             uint16_t frame,
                             oa::test::Ref images) {
            auto& node = nodes[i];
            node.next = link(next);
            node.sprite.position = {p[0], p[1], p[2]};
            node.sprite.cursor.frame = frame;
            node.sprite.cursor.sequence = images.buffer == world_nodes_frames ? 1 : 0;
        };
        put(1, row.a_next, row.a_position, row.a_frame, row.a_sequence);
        put(2, row.b_next, row.b_position, row.b_frame, row.b_sequence);
        put(3, row.c_next, row.c_position, row.c_frame, row.c_sequence);
        VisibleFrames trace{
            {},
            {row.frames_first, row.frames_second, row.frames_third},
            std::span{world_nodes_calls}.subspan(row.first_call, row.call_count)
        };
        trace.images.frames.resize(3);
        gui_draw_visible_effect_nodes(
            {{base, nodes}, base},
            view.game,
            view.settings,
            view.sight,
            {&trace, VisibleFrames::sequence, VisibleFrames::draw}
        );
        OA_CHECK(trace.calls.empty());
    }
}

void check_sprites() {
    check_visible_sprites();
    check_energy_pass<
        behind_calls_draw,
        behind_calls_holder,
        behind_calls_enter,
        behind_calls_leave>(behind_cases, behind_calls, render_draw_energy_behind);
    check_energy_pass<
        infront_calls_draw,
        infront_calls_holder,
        infront_calls_enter,
        infront_calls_leave>(infront_cases, infront_calls, render_draw_energy_in_front);
    check_flying_models();
    check_list(loading_cases, loading_changes, loading_calls, [](WorldSprites& l, PictureHooks) {
        render_clear_effects_while_loading(l);
    });
    check_list(leave_cases, leave_changes, leave_calls, [](WorldSprites& l, PictureHooks) {
        render_clear_effects_on_leave(l);
    });
    check_list(advance_cases, advance_changes, advance_calls, render_advance_effect_nodes);
    check_plays(plays_cases);
    check_plays(playvisits_cases);
    check_plays(plays_cases, true);
    check_plays(playvisits_cases, true);
}

void check_pool() {
    const Buffers b{11836, 100000};
    for (const auto& c : start_cases) {
        EffectStorage s{};
        s.pool_base = b(c.pool_ref);
        s.cache_base = b(start_calls[c.first_call].result);
        s.pool.effects.active = c.pool_active;
        s.pool.effects.nodes[299].next = c.pool_last_link;
        s.pool.slots[0] = c.pool_first_slot;
        s.pool.slots[99] = c.pool_last_slot;
        s.pool.preview.type_index = uint16_t(c.pool_first_word);
        s.pool.preview.flag_tail = c.pool_last_word;
        s.pool.capacity = static_cast<int32_t>(c.pool_cache[0]);
        s.pool.storage = c.pool_cache[1];
        s.pool.cursor = static_cast<int32_t>(c.pool_cache[2]);
        s.pool.held = c.pool_cache[3];
        const auto before = s.pool;
        s.cache.first.owner = c.cache_owner;
        const auto cache = s.cache;
        auto& pool = render_init_effect_pool(s);
        OA_CHECK(&pool == &s.pool);
        OA_CHECK(pool.free_head == b(c.result));
        OA_CHECK(static_cast<uint32_t>(pool.capacity) == b(start_calls[c.first_call].arguments[1]));
        check_record(c, start_changes, start_pool, before, pool);
        check_record(c, start_changes, start_cache, cache, s.cache);
    }
    for (const auto& c : take_cases) {
        EffectStorage s{};
        s.pool_base = b(c.pool_ref);
        s.pool.free_head = b(c.pool_free_head);
        s.pool.effects.active = b(c.pool_active);
        s.pool.effects.nodes[0].next = b(c.pool_next);
        const auto before = s.pool;
        OA_CHECK(render_pop_effect_freelist(s) == b(c.result));
        check_record(c, take_changes, take_pool, before, s.pool);
    }
}

ExplosionClasses make_classes() {
    return {2, std::make_unique<KingdomsExplosionClass[]>(2)};
}

void check_classes() {
    const Buffers b{24, 16, 24};
    auto choices = make_classes();
    auto& items = choices.sequences[b.base[choose_items]];
    items = std::make_unique<oa_ref32[]>(4);
    for (const auto& c : choose_cases) {
        std::copy_n(c.items_ids, 4, items.get());
        choices.rows[0] = {b(c.table_name_a), c.table_count_a, b(c.table_array_a)};
        choices.rows[1] = {b(c.table_name_b), c.table_count_b, b(c.table_array_b)};
        auto random = c.stream_seed;
        OA_CHECK(render_random_explosion_sequence(choices, c.index, random) == b(c.result));
        check_record(c, choose_changes, choose_stream, c.stream_seed, random, 20);
        OA_CHECK(c.call_count == 1 && choose_calls[c.first_call].result.buffer == choose_stream);
    }
    const Buffers store{24, 16, 16};
    for (const auto& c : unload_cases) {
        auto classes = store(c.classes) ? make_classes() : ExplosionClasses{};
        classes.count = c.count;
        ReleaseTrace trace{};
        trace.pointers[4] = classes.rows.get();
        trace.ids[4] = store(c.classes);
        if (c.count > 0) {
            for (uint32_t i = 0; i < 2; ++i) {
                const auto name = store.base[unload_names] + 8 * i;
                const auto array = store.base[unload_arrays] + 8 * i;
                auto& text = classes.names[name];
                auto& ids = classes.sequences[array];
                text = std::make_unique<char[]>(8);
                ids = std::make_unique<oa_ref32[]>(2);
                trace.pointers[i] = text.get();
                trace.ids[i] = name;
                trace.pointers[i + 2] = ids.get();
                trace.ids[i + 2] = array;
            }
            classes.rows[0] = {store(c.table_name_a), c.table_count_a, store(c.table_array_a)};
            classes.rows[1] = {store(c.table_name_b), c.table_count_b, store(c.table_array_b)};
        }
        releases = &trace;
        render_free_explosion_classes(classes);
        releases = nullptr;
        OA_CHECK(trace.used == c.call_count);
        for (size_t i = 0; i < trace.used && i < c.call_count; ++i)
            OA_CHECK(trace.released[i] == store(unload_calls[c.first_call + i].arguments[0]));
        OA_CHECK(!classes.rows && classes.names.empty() && classes.sequences.empty());
        OA_CHECK(classes.count == c.count_after);
    }
}

void check_lifetime() {
    KingdomsGame game{};
    ExplosionClasses classes{};
    uint32_t random{};
    const Buffers b{11836};
    for (const auto& c : create_cases) {
        WorldEffects world{game, classes, random};
        const auto& allocation = create_calls[c.first_call];
        OA_CHECK(sizeof(EffectPool) == b(allocation.arguments[0]));
        std::unique_ptr<EffectStorage> storage{};
        if (b(allocation.result)) {
            storage = std::make_unique<EffectStorage>();
            storage->pool_base = b(allocation.result);
            storage->cache_base = 55;
        }
        render_create_effect_manager(world, std::move(storage));
        OA_CHECK(bool(world.manager) == (c.call_count == 2));
        if (world.manager)
            OA_CHECK(world.manager->pool.free_head == b(create_calls[c.first_call + 1].result));
    }
}

void check_spawn(const auto& cases, const auto& changes, const auto& calls, auto spawn) {
    const Buffers b{11836, 12, 24, 16, 56, 24, 106496};
    for (const auto& c : cases) {
        KingdomsGame game{};
        game.sim_tick = c.game_tick;
        game.sea_level = c.game_sea;
        auto random = c.stream_seed;
        auto classes = make_classes();
        classes.rows[1] = {0, c.table_count_b, b(c.table_array_b)};
        auto& items = classes.sequences[b.base[3]];
        items = std::make_unique<oa_ref32[]>(1);
        items[0] = b(c.items_ids);
        auto pics = pictures(c, b.base[4]);
        WorldEffects world{game, classes, random, pics.hooks()};
        world.manager = std::make_unique<EffectStorage>();
        world.manager->pool_base = b(c.manager);
        auto& pool = world.manager->pool;
        pool.free_head = b(c.pool_free_head);
        pool.effects.nodes[0].next = b(c.pool_next);
        pool.effects.nodes[0].timed = c.pool_timed;
        pool.effects.nodes[0].cursor.sequence = c.pool_sequence;
        pool.effects.nodes[0].cursor.frame = c.pool_frame;
        const auto before = pool;
        const CellPoint point{c.point_x, c.point_y, c.point_z};

        struct Column {
            const CellPoint* point{};
            int32_t size{}, duration{}, layer{};
            uint32_t count{};
        } column{};

        world.hooks.context = &column;
        world.hooks.column =
            [](void* p, const CellPoint& pos, int32_t size, int32_t duration, int32_t layer) {
                auto& out = *static_cast<Column*>(p);
                out = {&pos, size, duration, layer, out.count + 1};
            };
        spawn(world, point, c.kind, c.light);
        check_record(c, changes, 0, before, pool);
        check_record(c, changes, 5, c.stream_seed, random, 20);
        OA_CHECK(pics.seen.size() + column.count == c.call_count);
        if (column.count) {
            const auto& call = calls[c.first_call + c.call_count - 1];
            OA_CHECK(column.point == &point && call.argument_count == 4);
            OA_CHECK(column.size == call.arguments[1].offset);
            OA_CHECK(column.duration == call.arguments[2].offset);
            OA_CHECK(column.layer == call.arguments[3].offset);
        }
    }
}

void check_expiration() {
    const Buffers b{11836, 56, 106496};
    for (const auto& c : expire_cases) {
        KingdomsGame game{};
        game.sim_tick = c.game_tick;
        auto pics = pictures(c, b.base[expire_seq]);
        uint32_t random{};
        ExplosionClasses classes{};
        WorldEffects world{game, classes, random, pics.hooks()};
        EffectStorage s{};
        s.pool_base = b(c.pool_ref);
        s.pool.effects.active = b(c.pool_active);
        s.pool.free_head = b(c.pool_free_head);
        auto setup = [&](WorldEffect& n,
                         uint32_t start,
                         int32_t light,
                         uint8_t timed,
                         oa::test::Ref link,
                         oa::test::Ref seq,
                         uint16_t frame) {
            n.start = start;
            n.light = light;
            n.timed = timed;
            n.next = b(link);
            n.cursor.sequence = b(seq);
            n.cursor.frame = frame;
        };
        setup(
            s.pool.effects.nodes[0],
            c.pool_start0,
            c.pool_light0,
            c.pool_timed0,
            c.pool_link0,
            c.pool_seq0,
            c.pool_frame0
        );
        setup(
            s.pool.effects.nodes[1],
            c.pool_start1,
            c.pool_light1,
            c.pool_timed1,
            c.pool_link1,
            c.pool_seq1,
            c.pool_frame1
        );
        setup(
            s.pool.effects.nodes[2],
            c.pool_start2,
            c.pool_light2,
            c.pool_timed2,
            c.pool_link2,
            c.pool_seq2,
            c.pool_frame2
        );
        const auto before = s.pool;
        std::vector<EffectPool*> visits;
        world.hooks.context = &visits;
        world.hooks.settle = [](void* p, EffectPool& pool) {
            static_cast<std::vector<EffectPool*>*>(p)->push_back(&pool);
        };
        render_expire_effect_nodes(s, world);
        OA_CHECK(visits.size() == c.call_count && visits.front() == &s.pool);
        OA_CHECK(b(expire_calls[c.first_call].arguments[0]) == s.pool_base);
        check_record(c, expire_changes, expire_pool, before, s.pool);
    }
}

void check_velocity() {
    const Buffers b{36, 312, 12, 56};
    for (const auto& c : velocity_cases) {
        auto pics = pictures(c, b(c.seq_ref));
        KingdomsUnit owner{};
        owner.pos_y = c.unit_height;
        uint32_t random{};
        EnergyStore store{{}, 0, {b(c.unit_ref), {&owner, 1}}, random, pics.hooks()};
        EnergyParticle particle{};
        const auto before = particle;
        const CellPoint point{c.point_x, c.point_y, c.point_z};
        auto& result = render_init_particle_velocity(
            particle, store, b(c.unit_ref), point, c.speed, c.span, b(c.seq_ref), c.flag
        );
        OA_CHECK(&result == &particle && b(c.result) == b(c.particle_ref));
        check_record(c, velocity_changes, velocity_particle, before, particle);
    }
    const Buffers step{36, 56};
    for (const auto& c : energy_cases) {
        EnergyParticle particle{};
        particle.position.y = c.particle_y;
        particle.step = c.particle_step;
        particle.limit = c.particle_limit;
        particle.cursor.sequence = step(c.particle_sequence);
        particle.cursor.remaining = c.particle_time;
        const auto before = particle;
        auto pics = pictures(c, step.base[energy_seq]);
        OA_CHECK(
            static_cast<uint8_t>(render_step_build_energy_frame(particle, pics.hooks())) == c.result
        );
        check_record(c, energy_changes, energy_particle, before, particle);
    }
}

void check_particles(const auto& cases, const auto& changes, const auto& calls) {
    const Buffers b{32, 220, 24, 56, 312, 460, 676, 224, 56};
    for (const auto& c : cases) {
        auto pics = pictures(c, b.base[3]);
        pics.second = b.base[8];
        pics.other = sequence(
            c.alternate_frames, c.alternate_repeat, c.alternate_duration, c.alternate_second
        );
        KingdomsUnit owner{};
        owner.pos_y = c.unit_height;
        owner.def = b(c.unit_definition);
        auto random = c.stream_seed;
        std::array<EnergyNode, 5> nodes{};
        nodes[0].next = b(c.nodes_first);
        nodes[0].previous = b(c.nodes_last);
        nodes[1].next = b(c.nodes_next);
        nodes[2].next = b(c.nodes_after);
        nodes[3].next = b(c.nodes_more);
        nodes[4].next = b(c.nodes_tailnext);
        nodes[4].previous = b(c.nodes_tailprev);
        const auto before = nodes;
        EnergyStore store{
            {b.base[1], nodes}, b(c.free_nodes), {b.base[4], {&owner, 1}}, random, pics.hooks()
        };
        EnergyEmitter emitter{
            0,
            0,
            b(c.emitter_head),
            c.emitter_live,
            c.emitter_capacity,
            b(c.emitter_owner),
            c.emitter_radius,
            c.emitter_span
        };
        const auto initial = emitter;
        if constexpr (requires { c.amount; }) {
            render_spawn_particles_on_headings(
                emitter, store, c.amount, b(c.sequence), uint8_t(c.direction)
            );
        } else {
            KingdomsModelObject model{};
            model.unit = b(c.model_unit);
            model.build_emitter = b(c.model_emitter);
            KingdomsUnitDef row{};
            row.side = b(c.defs_side);
            KingdomsSide side{};
            side.build_sparkle = b(c.side_sparkle);
            render_emit_side_particle_burst(
                model,
                {b.base[0], {&emitter, 1}},
                store,
                {b.base[6], {&row, 1}},
                {b.base[7], {&side, 1}},
                uint8_t(c.direction),
                b(c.sequence)
            );
        }
        check_record(c, changes, 0, initial, emitter);
        check_record(c, changes, 1, before, nodes);
        check_record(c, changes, 2, c.stream_seed, random, 20);
        OA_CHECK(pics.seen.size() * 2 == c.call_count);
        for (uint32_t i = 0; i < c.call_count; ++i)
            OA_CHECK(b(calls[c.first_call + i].result) == b.base[2]);
    }
}

/// A drawing backend shared by the list and ring checks.
struct Drawing {
    KingdomsDrawHolder holder{};
    std::vector<int> order{};

    std::vector<std::array<int32_t, 5>> frames{};
    std::vector<const SmokeSprite*> smoke{};
    const Frame* picture{};
    oa_ref32 backend{};

    EffectDrawHooks hooks() {
        EffectDrawHooks h{};
        h.context = this;
        h.device.context = this;
        h.device.holder = [](void* p) -> KingdomsDrawHolder& {
            auto& d = *static_cast<Drawing*>(p);
            d.order.push_back(1);
            return d.holder;
        };
        h.device.acquire = [](void* p, KingdomsDrawHolder& target) {
            auto& d = *static_cast<Drawing*>(p);
            OA_CHECK(&target == &d.holder && target.use_count == 0);
            target.flag = 1;
            target.use_count = 1;
            d.order.push_back(2);
            return d.backend;
        };
        h.device.leave = [](void* p, KingdomsDrawHolder& target) {
            auto& d = *static_cast<Drawing*>(p);
            OA_CHECK(&target == &d.holder && target.use_count == 1);
            target.flag = 0;
            target.use_count = 0;
            d.order.push_back(3);
        };
        h.smoke = [](void* p, const SmokeSprite& sprite) {
            auto& d = *static_cast<Drawing*>(p);
            d.smoke.push_back(&sprite);
            d.order.push_back(4);
        };
        h.source = [](void* p, oa_ref32 id, int32_t mode) {
            auto& d = *static_cast<Drawing*>(p);
            OA_CHECK(id == d.backend);
            d.order.push_back(mode);
        };
        h.destination = [](void* p, oa_ref32 id, int32_t mode) {
            auto& d = *static_cast<Drawing*>(p);
            OA_CHECK(id == d.backend);
            d.order.push_back(mode);
        };
        return h;
    }
};

void check_draw() {
    const Buffers b{114, 16};
    for (const auto& c : draw_cases) {
        SmokeNode nodes[3]{};
        nodes[0].next = b(c.nodes_first);
        nodes[0].previous = b(c.nodes_last);
        nodes[1].next = b(c.nodes_second);
        nodes[1].previous = b(c.nodes_prev);
        nodes[2].next = b(c.nodes_end);
        nodes[2].previous = b(c.nodes_back);
        SmokeList list{0, 0, b(c.list_head), c.list_count};
        Drawing d{};
        d.backend = 751;
        render_draw_effect_list(list, {b.base[draw_nodes], nodes}, d.hooks());
        OA_CHECK(d.order.size() == c.call_count);
        size_t i = 0;
        for (const auto& call : std::span(draw_calls).subspan(c.first_call, c.call_count)) {
            if (i < d.order.size())
                OA_CHECK(d.order[i] == int(call.called) + 1);
            ++i;
        }
        OA_CHECK(d.smoke.size() == c.list_count);
        if (d.smoke.size() == 2) {
            OA_CHECK(d.smoke[0] == &nodes[1].sprite);
            OA_CHECK(d.smoke[1] == &nodes[2].sprite);
        }
        OA_CHECK(!d.holder.use_count);
    }
}

void check_ring() {
    const Buffers b{312, 460, 676, 56, 12, 52, 128, 106496, 20};
    for (const auto& c : ring_cases) {
        KingdomsGame game{};
        game.fx_radiance02 = b(c.game_joy);
        game.fx_radiance03 = b(c.game_armor);
        game.fx_radiance04 = b(c.game_attack);
        KingdomsUnit unit{};
        unit.def = b(c.unit_definition);
        unit.script_machine = b(c.unit_object);
        KingdomsModelObject model{};
        model.ring_radius = c.model_radius;
        model.ring.sequence = b(c.model_sequence);
        const auto before = model;
        KingdomsUnitDef row{};
        row.show_range = b(c.defs_range);
        row.adjust_joy.radius = c.defs_size0;
        row.adjust_joy.edge_effectiveness = std::bit_cast<float>(c.defs_edge0);
        row.adjust_armor.radius = c.defs_size1;
        row.adjust_armor.edge_effectiveness = std::bit_cast<float>(c.defs_edge1);
        row.adjust_attack.radius = c.defs_size2;
        row.adjust_attack.edge_effectiveness = std::bit_cast<float>(c.defs_edge2);
        auto pics = pictures(c, b.base[ring_seq]);
        Drawing d{};
        d.picture = c.extra_size ? nullptr : &pics.sprite.frames[0];
        d.backend = b(c.device_table);
        PieceScene scene{game};
        scene.definitions = {b.base[ring_defs], {&row, 1}};
        scene.models = {b.base[ring_model], {&model, 1}};
        KingdomsAdjust extra{};
        extra.radius = c.extra_size;
        extra.edge_effectiveness = std::bit_cast<float>(c.extra_edge);
        scene.other_ranges = {b.base[ring_extra], {&extra, 1}};
        scene.clip = {c.game_clip[0], c.game_clip[1], c.game_clip[2], c.game_clip[3]};
        pics.drawing = &d;
        scene.pictures = pics.hooks();
        scene.pictures.draw = [](void* p,
                                 const Frame* picture,
                                 int32_t x,
                                 int32_t y,
                                 uint8_t a,
                                 int32_t tint,
                                 uint32_t alpha) {
            auto& drawing = *static_cast<Pictures*>(p)->drawing;
            OA_CHECK(drawing.picture == picture);
            drawing.frames.push_back({x, y, a, tint, int32_t(alpha)});
            drawing.order.push_back(5);
        };
        scene.draw = d.hooks();
        unit.pos_x = c.point_x;
        unit.pos_y = c.point_y;
        unit.pos_z = c.point_z;
        const OrderFrame origin{{}, c.frame_x, c.frame_z};
        if (c.extra_size || c.model_radius == 33)
            render_draw_effect_pieces(scene, unit, 0, origin, 0, 1);
        else
            render_draw_sprite_ring(scene, unit, origin, {c.point_x, c.point_y, c.point_z});
        check_record(c, ring_changes, ring_model, before, model);
        OA_CHECK(d.order.size() == c.call_count);
        size_t i = 0, frame = 0;
        for (const auto& call : std::span(ring_calls).subspan(c.first_call, c.call_count)) {
            int op = int(call.called) + 1;
            if (call.called == ring_calls_first || call.called == ring_calls_second) {
                op = int(call.arguments[1].offset);
            } else if (call.called == ring_calls_blit) {
                op = 5;
                OA_CHECK(b(call.arguments[0]) == (c.extra_size ? 0 : c.seq_picture));
                if (frame < d.frames.size()) {
                    for (size_t j = 0; j < 5; ++j)
                        OA_CHECK(uint32_t(d.frames[frame][j]) == b(call.arguments[j + 1]));
                }
                ++frame;
            } else if (call.called == ring_calls_leave)
                op = 3;
            if (i < d.order.size())
                OA_CHECK(d.order[i] == op);
            ++i;
        }
        OA_CHECK(frame == d.frames.size());
        OA_CHECK(!d.holder.use_count);
    }
}

struct PreviewTrace {
    const Buffers& b;
    const PreviewCase& c;
    PieceScene& scene;
    size_t used{};
    size_t probes{};

    PreviewCall next(PreviewCalled kind) {
        if (used >= c.call_count) {
            OA_CHECK(false);
            return {};
        }
        const auto call = preview_calls[c.first_call + used++];
        OA_CHECK(call.called == kind);
        return call;
    }

    static PreviewTrace& get(void* p) { return *static_cast<PreviewTrace*>(p); }
};

void check_preview() {
    const Buffers b{114, 12, 1352, 460, 224, 64, 95744, 312};
    for (const auto& c : preview_cases) {
        KingdomsGame game{};
        game.unit_defs = b(c.game_rows);
        PieceScene scene{game};
        std::array<KingdomsUnitDef, 2> rows{};
        auto& row = rows[1];
        row.model = b(c.rows_model);
        row.side = b(c.rows_side);
        row.orientation = c.rows_angle;
        row.extent_min_x = c.rows_left;
        row.extent_min_y = c.rows_bottom;
        row.extent_min_z = c.rows_near_z;
        row.extent_max_x = c.rows_right;
        row.extent_max_z = c.rows_far_z;
        row.object_name = b(c.rows_name);
        row.object_name_length = c.rows_length;
        KingdomsOrder order{};
        order.count = c.order_type;
        order.target = b(c.order_target);
        order.link_pad = b(c.order_object);
        order.pos_x = c.order_x;
        order.pos_y = c.order_y;
        order.pos_z = c.order_z;
        CellPoint point{c.point_x, c.point_y, c.point_z};
        std::array<char, 64> text{char(c.text_refs), char(c.text_letter), 0, char(c.text_pad)};
        const auto before_text = text;
        const auto before_rows = rows;
        const auto before_order = order;
        const auto before_point = point;
        KingdomsModelObject model{};
        model.unit = b(c.model_unit);
        model.build_emitter = b(c.model_emitter);
        const auto before_model = model;
        scene.definitions = {game.unit_defs, rows};
        scene.models = {b.base[preview_model], {&model, 1}};
        scene.preview_ref = b.base[preview_owner];
        scene.preview.health = c.health;
        scene.preview.def = c.definition;
        scene.preview.script_machine = c.script_machine;
        scene.names = {b.base[preview_text], std::span(text).first(37), 4};
        PreviewTrace trace{b, c, scene};
        scene.outline.context = &trace;
        scene.outline.visible = [](void* p, const CellPoint& v) {
            auto& t = PreviewTrace::get(p);
            if (!t.probes++)
                OA_CHECK(v.x == -2147483643 && v.y == -85 && v.z == 18);
            else
                OA_CHECK(v.x == -2147483396 && v.y == -85 && v.z == 94);
            return int32_t(t.next(preview_calls_visible).result.offset);
        };
        auto& hooks = scene.hooks;
        hooks.context = &trace;
        hooks.prepare = [](void* p) { PreviewTrace::get(p).next(preview_calls_prepare); };
        hooks.load = [](void* p, const char* name) {
            auto& t = PreviewTrace::get(p);
            if (t.c.text_refs == 2) {
                const auto copy = t.next(preview_calls_copy);
                OA_CHECK(t.scene.names.used == 4 + t.b(copy.arguments[0]));
            }
            const auto call = t.next(preview_calls_load);
            if (call.arguments[0].buffer == preview_text) {
                OA_CHECK(name == t.scene.names.bytes.data() + call.arguments[0].offset);
                OA_CHECK(std::string_view(name) == "B");
            } else {
                OA_CHECK(name == t.scene.definitions.records[1].unitname);
            }
            return t.b(call.result);
        };
        hooks.extent = [](void* p, oa_ref32 id) {
            auto& t = PreviewTrace::get(p);
            const auto call = t.next(preview_calls_extent);
            OA_CHECK(id == t.b(call.arguments[0]));
            return int32_t(call.result.offset);
        };
        hooks.allocate = [](void* p, oa_ref32 id, oa_ref32 palette) {
            auto& t = PreviewTrace::get(p);
            const auto call = t.next(preview_calls_allocate);
            OA_CHECK(id == t.b(call.arguments[0]) && palette == t.b(call.arguments[1]));
            return t.b(call.result);
        };
        hooks.paint = [](void* p, KingdomsUnit& u) {
            auto& t = PreviewTrace::get(p);
            t.next(preview_calls_paint);
            OA_CHECK(&u == &t.scene.preview);
            OA_CHECK(u.type_index == t.c.type_after_after && u.flags == t.c.flags_after);
            OA_CHECK(u.heading == t.c.heading_after);
            OA_CHECK(u.pos_x == t.c.x_after && u.pos_y == t.c.y_after && u.pos_z == t.c.z_after);
            OA_CHECK(
                u.def - t.scene.definitions.base == t.c.definition_after - t.b.base[preview_rows]
            );
            OA_CHECK(
                u.script_machine - t.scene.models.base ==
                t.c.script_machine_after - t.b.base[preview_model]
            );
            OA_CHECK(u.health == t.c.health_after);
        };
        render_spawn_unit_effect(scene, order, point);
        OA_CHECK(trace.used == c.call_count);
        check_record(c, preview_changes, preview_order, before_order, order);
        check_record(c, preview_changes, preview_point, before_point, point);
        check_record(c, preview_changes, preview_rows, before_rows, rows);
        check_record(c, preview_changes, preview_text, before_text, text);
        check_record(c, preview_changes, preview_model, before_model, model);
        OA_CHECK(scene.preview.health == (c.health_written ? c.health_after : c.health));
        OA_CHECK(scene.preview.def == (c.definition_written ? c.definition_after : c.definition));
        OA_CHECK(
            scene.preview.script_machine ==
            (c.script_machine_written ? c.script_machine_after : c.script_machine)
        );
    }
}

struct PieceTrace {
    const PiecesCase& c;
    const OrderFrame& frame;
    const KingdomsOrder* orders{};
    size_t used{};

    PiecesCall next(PiecesCalled kind) {
        if (used >= c.call_count) {
            OA_CHECK(false);
            return {};
        }
        const auto call = pieces_calls[c.first_call + used++];
        OA_CHECK(call.called == kind);
        return call;
    }

    static PieceTrace& get(void* p) { return *static_cast<PieceTrace*>(p); }

    void draw(
        PiecesCalled kind,
        const OrderFrame& view,
        KingdomsOrder& order,
        CellPoint& point,
        uint32_t style
    ) {
        const auto call = next(kind);
        OA_CHECK(&view == &frame && style == uint32_t(call.arguments[3].offset));
        OA_CHECK(&order == orders + call.arguments[1].offset / 114);
        if (&order == orders)
            OA_CHECK(point.x == 42 && point.y == -5 && point.z == 97);
        else if (c.orders_type)
            OA_CHECK(point.x == 431 && point.y == 0 && point.z == 0);
        else if (c.mask == 2)
            OA_CHECK(point.x == 101 && point.y == 202 && point.z == 303);
        else
            OA_CHECK(point.x == 103 && point.y == 204 && point.z == 305);
        if (kind == pieces_calls_path)
            point = {101, 202, 303};
        if (kind == pieces_calls_target)
            point = {102, 203, 304};
        if (kind == pieces_calls_weapon)
            point = {103, 204, 305};
    }
};

void check_pieces() {
    const Buffers b{228, 75, 312, 1352, 95744, 14, 52};
    for (const auto& c : pieces_cases) {
        KingdomsGame game{};
        game.unit_defs = b(c.game_rows);
        PieceScene scene{game};
        KingdomsUnit unit{};
        unit.node_list = b(c.unit_orders);
        unit.def = b(c.unit_definition);
        unit.pos_x = c.unit_x;
        unit.pos_y = c.unit_y;
        unit.pos_z = c.unit_z;
        KingdomsUnitDef rows[2]{};
        KingdomsOrder orders[2]{};
        orders[0].next = b(c.orders_next);
        orders[0].kind = c.orders_kind;
        orders[0].count = c.orders_type;
        orders[0].target = c.orders_target;
        orders[0].pos_x = c.orders_x;
        orders[0].span_a = c.orders_a;
        orders[0].span_d = c.orders_b;
        orders[1].kind = c.orders_other;
        scene.definitions = {b.base[pieces_defs], rows};
        scene.orders = {b.base[pieces_orders], orders};
        scene.show_ranges = c.game_toggle;
        scene.display_ranges = c.prefs_left;
        scene.display_details = c.prefs_right;
        OrderFrame frame{{}, c.frame_x, c.frame_z};
        PieceTrace trace{c, frame, orders};
        scene.outline.context = &trace;
        scene.outline.visible = [](void* p, const CellPoint& point) {
            auto& t = PieceTrace::get(p);
            auto call = t.next(pieces_calls_visible);
            OA_CHECK(point.x == (t.c.orders_type ? 431 : call.arguments[0].offset == 54 ? 20 : 50));
            return int32_t(call.result.offset);
        };
        auto& h = scene.hooks;
        h.context = &trace;
        h.flags = [](void* p, uint8_t kind) {
            auto& t = PieceTrace::get(p);
            const auto call = t.next(pieces_calls_lookup);
            const auto source = call.arguments[0];
            OA_CHECK(source.buffer == pieces_orders);
            const auto offset = static_cast<size_t>(source.offset);
            OA_CHECK(offset % sizeof(KingdomsOrder) == offsetof(KingdomsOrder, kind));
            const std::array supplied{t.c.orders_kind, t.c.orders_other};
            OA_CHECK(kind == supplied.at(offset / sizeof(KingdomsOrder)));
            OA_CHECK(call.result.buffer == pieces_kinds);
            const auto record = static_cast<size_t>(call.result.offset);
            OA_CHECK(record == size_t(kind) * sizeof(sim::orders::ScriptKind));
            const std::array masks{0u, t.c.kinds_bits, t.c.kinds_other};
            return masks.at(record / sizeof(sim::orders::ScriptKind));
        };
        h.path = [](void* p, const OrderFrame& f, KingdomsOrder& o, CellPoint& v, uint32_t s) {
            PieceTrace::get(p).draw(pieces_calls_path, f, o, v, s);
        };
        h.target = [](void* p, const OrderFrame& f, KingdomsOrder& o, CellPoint& v, uint32_t s) {
            PieceTrace::get(p).draw(pieces_calls_target, f, o, v, s);
        };
        h.weapon = [](void* p, const OrderFrame& f, KingdomsOrder& o, CellPoint& v, uint32_t s) {
            PieceTrace::get(p).draw(pieces_calls_weapon, f, o, v, s);
        };
        h.circles = [](void* p, const OrderFrame& f, const KingdomsOrder& o) {
            auto& t = PieceTrace::get(p);
            const auto call = t.next(pieces_calls_circles);
            OA_CHECK(&f == &t.frame && &o == t.orders + call.arguments[1].offset / 114);
        };
        h.labels = [](void* p, const OrderFrame& f, const KingdomsUnit& u) {
            auto& t = PieceTrace::get(p);
            t.next(pieces_calls_labels);
            OA_CHECK(&f == &t.frame && u.pos_x == t.c.unit_x);
        };
        render_draw_effect_pieces(scene, unit, c.mask, frame, c.style, c.extra);
        OA_CHECK(trace.used == c.call_count);
    }
}

void check_ranges() {
    namespace rings = oa::ui::range_rings;
    using W = rings::Width;
    rings::Layout layout{};
    layout.weapon_area = {138, W::unsigned_16};
    layout.min_cloak = {554, W::signed_16};
    layout.sight = {550, W::signed_16};
    layout.kamikaze = {566, W::unsigned_16};
    layout.definition_flags = {608, W::unsigned_32};
    layout.kamikaze_mask = 0x10000000;
    layout.explode_as = {438, W::unsigned_32};
    layout.state_flags = {276, W::byte};
    layout.cloaked_mask = 4;
    layout.movement = {8, W::unsigned_32};
    layout.palette_range = 1;
    const uint8_t palette[] = {255, 0};
    for (const auto& c : circles_cases) {
        KingdomsUnit unit{};
        unit.motion = c.unit_motion;
        unit.activity = c.unit_activity;
        KingdomsUnitDef row{};
        row.sight_distance = c.defs_sight;
        row.min_cloak_distance = c.defs_cloak;
        row.kamikaze_distance = c.defs_reach;
        row.trait_flags = c.defs_flags;
        row.explode_as = 1;
        KingdomsWeapon blast{};
        blast.area_of_effect = c.blast_area;
        size_t index = 0;
        rings::draw_in_play(
            &unit,
            &row,
            layout,
            [&](uint32_t id) {
                OA_CHECK(id == 1);
                return &blast;
            },
            {},
            c.game_tick,
            palette,
            2,
            [&](const rings::Circle& circle) {
                if (index >= c.call_count) {
                    OA_CHECK(false);
                    return;
                }
                const auto& call = circles_calls[c.first_call + index++];
                OA_CHECK(circle.radius == uint32_t(call.arguments[2].offset));
                OA_CHECK(!circle.direct);
                OA_CHECK(circle.color != uint32_t(call.arguments[3].offset));
            }
        );
        OA_CHECK(index == c.call_count);
    }
}

// clang-format off
enum EnergyWalkBuffer : int8_t { energy_walk_chain, energy_walk_nodes };

struct EnergyWalkCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref chain_head{};
    uint32_t chain_live{};
    oa::test::Ref nodes_first{};
    oa::test::Ref nodes_last{};
    oa::test::Ref nodes_next1{};
    oa::test::Ref nodes_prev1{};
    int32_t nodes_y1{};
    int32_t nodes_step1{};
    int32_t nodes_limit1{};
    oa::test::Ref nodes_next2{};
    oa::test::Ref nodes_prev2{};
    int32_t nodes_y2{};
    int32_t nodes_step2{};
    int32_t nodes_limit2{};
    oa::test::Ref free{};
    uint8_t result{};
    /// Index into energy_walk_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& energy_walk_cases = reference_file.cases<EnergyWalkCase, 13>("energy_walk");
inline const auto& energy_walk_changes = reference_file.changes<38>("energy_walk");

// clang-format on

// clang-format off
enum ReleaseEnergyBuffer : int8_t { release_energy_chain, release_energy_nodes };

struct ReleaseEnergyCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t flags{};
    oa::test::Ref chain_head{};
    uint32_t chain_live{};
    oa::test::Ref nodes_first{};
    oa::test::Ref nodes_last{};
    oa::test::Ref nodes_next1{};
    oa::test::Ref nodes_prev1{};
    int32_t nodes_y1{};
    int32_t nodes_step1{};
    int32_t nodes_limit1{};
    oa::test::Ref nodes_next2{};
    oa::test::Ref nodes_prev2{};
    int32_t nodes_y2{};
    int32_t nodes_step2{};
    int32_t nodes_limit2{};
    oa::test::Ref free{};
    oa::test::Ref result{};
    /// Index into release_energy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_energy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReleaseEnergyCalled : uint8_t { release_energy_calls_dispose };

inline const auto& release_energy_cases = reference_file.cases<ReleaseEnergyCase, 13>("release_energy");
inline const auto& release_energy_changes = reference_file.changes<114>("release_energy");
inline const auto& release_energy_calls = reference_file.calls<ReleaseEnergyCalled, 1, 6>("release_energy");

// clang-format on

template <class Case, class Changes, class Buffer, class Run>
void check_energy_list(const Case& row, const Changes& changes, Buffer node_buffer, Run run) {
    constexpr oa_ref32 base = sizeof(EnergyNode);
    std::array<EnergyNode, 4> nodes{};
    auto offset = [](auto ref) { return static_cast<oa_ref32>(ref.offset); };
    nodes[0].next = offset(row.nodes_first);
    nodes[0].previous = offset(row.nodes_last);
    nodes[1] = {
        offset(row.nodes_next1),
        offset(row.nodes_prev1),
        {0, {0, row.nodes_y1, 0}, row.nodes_step1, row.nodes_limit1, {}}
    };
    nodes[2] = {
        offset(row.nodes_next2),
        offset(row.nodes_prev2),
        {0, {0, row.nodes_y2, 0}, row.nodes_step2, row.nodes_limit2, {}}
    };
    EnergyEmitter emitter{};
    emitter.head = offset(row.chain_head);
    emitter.live = row.chain_live;
    auto expected = nodes;
    auto final = emitter;
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = changes[row.first_change + i];
        auto* dest = change.buffer == node_buffer ? reinterpret_cast<uint8_t*>(expected.data())
                                                  : reinterpret_cast<uint8_t*>(&final);
        dest[change.offset] = change.value;
    }
    for (size_t i = 0; i < 3; ++i) {
        nodes[i].next += base;
        nodes[i].previous += base;
    }
    emitter.head += base;
    uint32_t random{};
    EnergyStore store{{base, nodes}, base + offset(row.free), {}, random, {}};
    run(emitter, store, final);
    if (emitter.head)
        emitter.head -= base;
    for (size_t i = 0; i < 3; ++i) {
        nodes[i].next -= base;
        nodes[i].previous -= base;
    }
    OA_CHECK(std::memcmp(&emitter, &final, sizeof(emitter)) == 0);
    OA_CHECK(std::memcmp(nodes.data(), expected.data(), sizeof(nodes)) == 0);
}

void check_energy_release() {
    for (const auto& row : release_energy_cases) {
        check_energy_list(
            row,
            release_energy_changes,
            release_energy_nodes,
            [&](auto& emitter, auto& store, auto& final) {
                // The method table becomes the base emitter's table on release.
                // Translate its identity to the slot supplied by the model owner.
                constexpr oa_ref32 inactive = 77;
                OA_CHECK(final.methods != 0);
                final.methods = inactive;
                const auto head = emitter.head;
                const auto release = render_release_build_energy(
                    emitter, store, static_cast<uint8_t>(row.flags), inactive
                );
                OA_CHECK(store.free_head == head);
                OA_CHECK(row.result.buffer == release_energy_chain && row.result.offset == 0);
                OA_CHECK(row.call_count == (release ? 1u : 0u));
                if (row.call_count) {
                    const auto& call = release_energy_calls[row.first_call];
                    OA_CHECK(call.called == release_energy_calls_dispose);
                    OA_CHECK(
                        call.arguments[0].buffer == release_energy_chain &&
                        call.arguments[0].offset == 0
                    );
                }
            }
        );
    }
}

void check_energy_walk() {
    // The free head is a global in the recorded cases.
    constexpr oa_ref32 free_after[] = {132, 132, 132, 44, 132, 44, 132, 44, 132, 88, 44, 88, 132};
    static_assert(std::size(free_after) == oa::test::row_count<decltype(energy_walk_cases)>);
    constexpr oa_ref32 base = sizeof(EnergyNode);
    for (const auto& row : energy_walk_cases) {
        check_energy_list(
            row,
            energy_walk_changes,
            energy_walk_nodes,
            [&](auto& emitter, auto& store, const auto&) {
                OA_CHECK(render_step_build_energy_freelist(emitter, store) == (row.result != 0));
                OA_CHECK(store.free_head == base + free_after[&row - energy_walk_cases]);
            }
        );
    }
}

/// A tinted picture keeps each sample's alpha and strongest channel, in the
/// hue asked for. Black, and a paletted frame, change nothing.
void tinted_sparkles() {
    using oa::formats::gaf::PixelFormat;
    const auto one = [](PixelFormat format, uint16_t sample) {
        oa::formats::gaf::Sequence sequence{};
        auto& frame = sequence.frames.emplace_back();
        frame.width = frame.height = 1;
        frame.pixel_format = format;
        frame.pixels = {static_cast<uint8_t>(sample), static_cast<uint8_t>(sample >> 8)};
        return sequence;
    };
    const auto tint = [&](PixelFormat format, uint16_t sample, uint32_t colour) {
        const auto made = tinted_sequence(one(format, sample), colour);
        const auto& bytes = made.frames.front().pixels;
        return bytes[0] | (bytes[1] << 8);
    };
    OA_CHECK(tint(PixelFormat::argb4444, 0x72c4, 0xff8000) == 0x7c60);
    OA_CHECK(tint(PixelFormat::argb1555, 0x83e0, 0x0000ff) == 0x801f);
    OA_CHECK(tint(PixelFormat::argb4444, 0x72c4, 0) == 0x72c4);
    OA_CHECK(tint(PixelFormat::index8, 0x72c4, 0xff8000) == 0x72c4);
}
} // namespace

int main() {
    tinted_sparkles();
    check_energy_release();
    check_energy_walk();
    check_append_picture();
    check_sprites();
    check_pool();
    check_classes();
    check_lifetime();
    check_spawn(
        spawn_cases,
        spawn_changes,
        spawn_calls,
        [](WorldEffects& w, const CellPoint& p, int32_t k, int32_t l) {
            render_spawn_world_effect(*w.manager, w, p, k, l);
        }
    );
    check_spawn(forward_cases, forward_changes, forward_calls, render_forward_spawn_effect);
    check_expiration();
    check_velocity();
    check_particles(headings_cases, headings_changes, headings_calls);
    check_particles(burst_cases, burst_changes, burst_calls);
    check_draw();
    check_preview();
    check_ring();
    check_pieces();
    check_ranges();
    return oa::test::check_exit_status();
}
