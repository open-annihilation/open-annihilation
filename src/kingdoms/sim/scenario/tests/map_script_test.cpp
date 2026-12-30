// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Triggers, start placement and mission commands of the map script.

#include "oa/kingdoms/sim/scenario.hpp"

#include "oa/base/rand15.hpp"
#include "oa/kingdoms/sim/orders/order_choice.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <optional>
#include <span>

namespace {

namespace script = oa::kingdoms::sim::scenario::map_script;

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsMatchSettings;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsPlayerInfo;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using script::CommandWords;
using script::MapScript;
using script::MapScriptHolder;
using script::MapScriptHooks;
namespace sim = oa::kingdoms::sim;
namespace bank = oa::data::save_bank;
using sim::map::CellPoint;
using script::ScriptValue;
using script::TriggerRect;

static_assert(sizeof(KingdomsPlayerInfo::side) == 1);
static_assert(sizeof(KingdomsPlayerInfo::colour) == 1);

constexpr uint32_t k_alive = 0x01000000u;
constexpr uint32_t k_armed = 0x80000000u;
constexpr int32_t k_snap_height = 9 << 16;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/scenario/tests/cases/map_script_test.txt"
};

enum ContainsBuffer : int8_t { contains_rect, contains_unit };

struct ContainsCase {
    oa::test::Ref rect_ref{};
    oa::test::Ref unit_ref{};
    int16_t rect_x{};
    int16_t rect_z{};
    int16_t rect_fx{};
    int16_t rect_fz{};
    int32_t rect_radius{};
    int16_t unit_x{};
    int16_t unit_z{};
    uint8_t result{};
};

inline const auto& contains_cases = reference_file.cases<ContainsCase, 4>("contains");

enum CreateScriptBuffer : int8_t {
    create_script_holder,
    create_script_script,
    create_script_registry
};

struct CreateScriptCase {
    oa::test::Ref holder_ref{};
    oa::test::Ref registry_ptr{};
    oa::test::Ref result{};
    /// Index into create_script_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CreateScriptCalled : uint8_t {
    create_script_calls_allocate,
    create_script_calls_init,
    create_script_calls_attach
};

inline const auto& create_script_cases = reference_file.cases<CreateScriptCase, 1>("create_script");
inline const auto& create_script_calls =
    reference_file.calls<CreateScriptCalled, 2, 3>("create_script");

enum CreatedBuffer : int8_t { created_script, created_unit };

struct CreatedCase {
    oa::test::Ref script_ref{};
    oa::test::Ref unit_ref{};
    oa::test::Ref script_last{};
    int32_t script_count{};
    uint16_t unit_slot{};
    uint8_t unit_seat{};
    uint32_t unit_remaining{};
    uint32_t unit_flags{};
    /// Index into created_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into created_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CreatedCalled : uint8_t { created_calls_invoke };

inline const auto& created_cases = reference_file.cases<CreatedCase, 6>("created");
inline const auto& created_changes = reference_file.changes<3>("created");
inline const auto& created_calls = reference_file.calls<CreatedCalled, 9, 3>("created");

enum ShakeBuffer : int8_t { shake_script, shake_line, shake_args };

struct ShakeCase {
    oa::test::Ref script_ref{};
    oa::test::Ref line_ref{};
    uint32_t argc{};
    oa::test::Ref args_ref{};
    oa::test::Ref script_last{};
    int32_t script_count{};
    uint32_t args_strength{};
    uint32_t args_duration{};
    uint32_t result{};
    /// Index into shake_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ShakeCalled : uint8_t { shake_calls_blend };

inline const auto& shake_cases = reference_file.cases<ShakeCase, 1>("shake");
inline const auto& shake_calls = reference_file.calls<ShakeCalled, 2, 1>("shake");

enum CueBuffer : int8_t { cue_sound, cue_game };

struct CueCase {
    oa::test::Ref sound_ref{};
    uint32_t kind{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into cue_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CueCalled : uint8_t { cue_calls_play };

inline const auto& cue_cases = reference_file.cases<CueCase, 1>("cue");
inline const auto& cue_calls = reference_file.calls<CueCalled, 4, 1>("cue");

enum DestroyedBuffer : int8_t { destroyed_holder, destroyed_unit, destroyed_script };

struct DestroyedCase {
    oa::test::Ref holder_ref{};
    oa::test::Ref unit_ref{};
    uint8_t holder_loaded{};
    oa::test::Ref holder_script{};
    uint16_t unit_slot{};
    uint8_t unit_seat{};
    uint32_t unit_remaining{};
    uint32_t unit_flags{};
    oa::test::Ref script_last{};
    int32_t script_count{};
    /// Index into destroyed_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DestroyedCalled : uint8_t { destroyed_calls_invoke };

inline const auto& destroyed_cases = reference_file.cases<DestroyedCase, 1>("destroyed");
inline const auto& destroyed_calls = reference_file.calls<DestroyedCalled, 9, 1>("destroyed");

enum LoadScriptBuffer : int8_t { load_script_holder, load_script_bank, load_script_script };

struct LoadScriptCase {
    oa::test::Ref holder_ref{};
    oa::test::Ref bank_ref{};
    uint8_t holder_loaded{};
    oa::test::Ref holder_script{};
    oa::test::Ref script_last{};
    int32_t script_count{};
    /// Index into load_script_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_script_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadScriptCalled : uint8_t {
    load_script_calls_account,
    load_script_calls_blob,
    load_script_calls_pieces,
    load_script_calls_triggers
};

inline const auto& load_script_cases = reference_file.cases<LoadScriptCase, 1>("load_script");
inline const auto& load_script_changes = reference_file.changes<1>("load_script");
inline const auto& load_script_calls = reference_file.calls<LoadScriptCalled, 2, 4>("load_script");

enum LoadSlotsBuffer : int8_t { load_slots_script, load_slots_bank, load_slots_rect };

struct LoadSlotsCase {
    oa::test::Ref script_ref{};
    oa::test::Ref bank_ref{};
    oa::test::Ref script_last{};
    int32_t script_count{};
    int16_t rect_x{};
    int16_t rect_z{};
    int16_t rect_fx{};
    int16_t rect_fz{};
    int32_t rect_radius{};
    /// Index into load_slots_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_slots_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadSlotsCalled : uint8_t {
    load_slots_calls_account,
    load_slots_calls_alloc,
    load_slots_calls_load
};

inline const auto& load_slots_cases = reference_file.cases<LoadSlotsCase, 1>("load_slots");
inline const auto& load_slots_changes = reference_file.changes<1>("load_slots");
inline const auto& load_slots_calls = reference_file.calls<LoadSlotsCalled, 2, 18>("load_slots");

enum MapStartBuffer : int8_t { map_start_holder, map_start_script, map_start_game };

struct MapStartCase {
    oa::test::Ref holder_ref{};
    uint8_t holder_loaded{};
    oa::test::Ref holder_script{};
    oa::test::Ref script_last{};
    int32_t script_count{};
    uint8_t game_roster{};
    oa::test::Ref game_info{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    uint8_t game_index{};
    int32_t game_width{};
    int32_t game_height{};
    oa::test::Ref match{};
    /// Index into map_start_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MapStartCalled : uint8_t {
    map_start_calls_invoke,
    map_start_calls_marker,
    map_start_calls_view
};

inline const auto& map_start_cases = reference_file.cases<MapStartCase, 1>("map_start");
inline const auto& map_start_calls = reference_file.calls<MapStartCalled, 9, 3>("map_start");

enum MissionBuffer : int8_t {
    mission_script,
    mission_line,
    mission_args,
    mission_game,
    mission_units,
    mission_definition
};

struct MissionCase {
    const char* name{};
    oa::test::Ref script_ref{};
    oa::test::Ref line_ref{};
    uint32_t argc{};
    oa::test::Ref args_ref{};
    oa::test::Ref script_last{};
    int32_t script_count{};
    uint32_t args_id{};
    uint32_t args_percent{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t units_flags{};
    uint32_t units_mana{};
    oa::test::Ref units_def{};
    uint32_t definition_maximum{};
    oa::test::Ref match{};
    uint32_t result{};
    /// Index into mission_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& mission_cases = reference_file.cases<MissionCase, 14>("mission");
inline const auto& mission_changes = reference_file.changes<27>("mission");

enum PlayerStartBuffer : int8_t { player_start_game, player_start_info };

struct PlayerStartCase {
    uint32_t player{};
    uint32_t number{};
    uint8_t game_roster{};
    oa::test::Ref game_info{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    uint8_t game_index{};
    int32_t game_width{};
    int32_t game_height{};
    uint8_t info_side{};
    oa::test::Ref match{};
    /// Index into player_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into player_start_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PlayerStartCalled : uint8_t {
    player_start_calls_marker,
    player_start_calls_type,
    player_start_calls_place,
    player_start_calls_view
};

inline const auto& player_start_cases = reference_file.cases<PlayerStartCase, 3>("player_start");
inline const auto& player_start_changes = reference_file.changes<3>("player_start");
inline const auto& player_start_calls =
    reference_file.calls<PlayerStartCalled, 10, 12>("player_start");

enum PrepareBuffer : int8_t { prepare_script, prepare_title };

struct PrepareCase {
    oa::test::Ref script_ref{};
    oa::test::Ref title_ref{};
    oa::test::Ref result{};
    /// Index into prepare_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PrepareCalled : uint8_t { prepare_calls_init };

inline const auto& prepare_cases = reference_file.cases<PrepareCase, 1>("prepare");
inline const auto& prepare_calls = reference_file.calls<PrepareCalled, 2, 1>("prepare");

enum RadiusBuffer : int8_t { radius_rect };

struct RadiusCase {
    oa::test::Ref rect_ref{};
    uint32_t origin{};
    uint32_t other{};
    int16_t rect_x{};
    int16_t rect_z{};
    int16_t rect_fx{};
    int16_t rect_fz{};
    int32_t rect_radius{};
    /// Index into radius_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& radius_cases = reference_file.cases<RadiusCase, 1>("radius");
inline const auto& radius_changes = reference_file.changes<7>("radius");

enum ReadRectBuffer : int8_t { read_rect_rect, read_rect_bank };

struct ReadRectCase {
    oa::test::Ref rect_ref{};
    oa::test::Ref bank_ref{};
    int16_t rect_x{};
    int16_t rect_z{};
    int16_t rect_fx{};
    int16_t rect_fz{};
    int32_t rect_radius{};
    oa::test::Ref result{};
    /// Index into read_rect_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_rect_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReadRectCalled : uint8_t { read_rect_calls_read };

inline const auto& read_rect_cases = reference_file.cases<ReadRectCase, 1>("read_rect");
inline const auto& read_rect_changes = reference_file.changes<7>("read_rect");
inline const auto& read_rect_calls = reference_file.calls<ReadRectCalled, 3, 5>("read_rect");

enum RectangleBuffer : int8_t { rectangle_rect };

struct RectangleCase {
    oa::test::Ref rect_ref{};
    uint32_t origin{};
    uint32_t other{};
    int16_t rect_x{};
    int16_t rect_z{};
    int16_t rect_fx{};
    int16_t rect_fz{};
    int32_t rect_radius{};
    /// Index into rectangle_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& rectangle_cases = reference_file.cases<RectangleCase, 1>("rectangle");
inline const auto& rectangle_changes = reference_file.changes<8>("rectangle");

enum SaveScriptBuffer : int8_t { save_script_holder, save_script_bank, save_script_script };

struct SaveScriptCase {
    oa::test::Ref holder_ref{};
    oa::test::Ref bank_ref{};
    uint8_t holder_loaded{};
    oa::test::Ref holder_script{};
    oa::test::Ref script_last{};
    int32_t script_count{};
    /// Index into save_script_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveScriptCalled : uint8_t {
    save_script_calls_account,
    save_script_calls_blob,
    save_script_calls_pieces,
    save_script_calls_triggers
};

inline const auto& save_script_cases = reference_file.cases<SaveScriptCase, 1>("save_script");
inline const auto& save_script_calls = reference_file.calls<SaveScriptCalled, 2, 4>("save_script");

enum SaveSlotsBuffer : int8_t { save_slots_script, save_slots_bank, save_slots_rect };

struct SaveSlotsCase {
    oa::test::Ref script_ref{};
    oa::test::Ref bank_ref{};
    oa::test::Ref script_last{};
    int32_t script_count{};
    int16_t rect_x{};
    int16_t rect_z{};
    int16_t rect_fx{};
    int16_t rect_fz{};
    int32_t rect_radius{};
    /// Index into save_slots_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveSlotsCalled : uint8_t { save_slots_calls_account, save_slots_calls_store };

inline const auto& save_slots_cases = reference_file.cases<SaveSlotsCase, 1>("save_slots");
inline const auto& save_slots_calls = reference_file.calls<SaveSlotsCalled, 2, 2>("save_slots");

enum ScatterBuffer : int8_t { scatter_holder, scatter_game, scatter_info };

struct ScatterCase {
    oa::test::Ref holder_ref{};
    uint8_t holder_loaded{};
    oa::test::Ref holder_script{};
    uint8_t game_roster{};
    oa::test::Ref game_info{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    uint8_t game_index{};
    int32_t game_width{};
    int32_t game_height{};
    uint8_t info_side{};
    oa::test::Ref match{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into scatter_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ScatterCalled : uint8_t {
    scatter_calls_kind,
    scatter_calls_marker,
    scatter_calls_type,
    scatter_calls_place,
    scatter_calls_view,
    scatter_calls_finish
};

inline const auto& scatter_cases = reference_file.cases<ScatterCase, 6>("scatter");
inline const auto& scatter_calls = reference_file.calls<ScatterCalled, 10, 36>("scatter");

enum WriteRectBuffer : int8_t { write_rect_rect, write_rect_bank };

struct WriteRectCase {
    oa::test::Ref rect_ref{};
    oa::test::Ref bank_ref{};
    int16_t rect_x{};
    int16_t rect_z{};
    int16_t rect_fx{};
    int16_t rect_fz{};
    int32_t rect_radius{};
    /// Index into write_rect_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WriteRectCalled : uint8_t { write_rect_calls_write };

inline const auto& write_rect_cases = reference_file.cases<WriteRectCase, 1>("write_rect");
inline const auto& write_rect_calls = reference_file.calls<WriteRectCalled, 3, 5>("write_rect");

struct Invoke {
    char name[24]{};
    int32_t prefix_a{};
    int32_t prefix_b{};
    int32_t prefix_c{};
    int32_t arg0{};
    int32_t arg1{};
    int32_t arg2{};
    int32_t arg3{};
};

struct PlaceCall {
    uint32_t player{};
    uint32_t type_id{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    int32_t mark_a{};
    uint32_t mark_b{};
    uint32_t mark_c{};
    int32_t mark_d{};
    int32_t mark_e{};
};

struct MarkerRow {
    int32_t index{};
    CellPoint point;
};

struct Rig {
    sim::core::units::MissionHeader mission{};
    sim::core::units::UnitEnv env{};
    sim::core::pool::DeathHooks deaths{};
    sim::map::CellHeightHooks heights{};
    sim::visibility::SightBuffers buffers{};
    sim::visibility::SightHooks sight{};
    sim::visibility::SightQueue sight_queue{};
    sim::orders::OrderQueueEnv queue{};
    sim::orders::OrderChoiceHooks choice{};
    sim::orders::OrderChoiceView view{};
    std::optional<sim::orders::OrderTextHooks> text{};
    int64_t expected_commander_offset = -1;
    int redirect_at_marker = -1;
    uint32_t seed = 1;
    std::span<const int32_t> draws{};
    std::size_t drawn{};
    char find_name[32]{};
    uint8_t roster_at_lookup{};
    MapScriptHooks hooks{};
    KingdomsGame* game = nullptr;
    KingdomsPlayerInfo info[11]{};
    KingdomsPlayer* seat = nullptr;
    bool null_seat = false;
    bool null_def = false;
    bool have_def = false;
    bool place_null = false;
    bool store_through_slot = false;
    bool trace_view = false;
    KingdomsUnitDef def{};
    KingdomsUnit placed{};
    int marker_hit = 0;
    int marker_calls = 0;
    int32_t marker_indexes[12]{};
    CellPoint marker_point{};
    MarkerRow marker_rows[8]{};
    int marker_rows_n = 0;
    int view_calls = 0;
    int32_t view_x = 0;
    int32_t view_y = 0;
    int32_t view_z = 0;
    script::ViewOrigin view_origin{};
    int place_count = 0;
    PlaceCall places[12]{};
    int invoke_count = 0;
    Invoke invokes[8]{};
    int finish_calls = 0;
    int32_t finish_a = 0;
    int32_t finish_b = 0;
    int refresh_calls = 0;
    uint8_t expected_mapping{};
    uint8_t expected_los{};
    int gap_calls = 0;
    int32_t gap = 0;
    int sound_calls = 0;
    int32_t sound_kind = 0;
    int32_t sound_zero = -1;
    int32_t sound_volume = 0;
    char sound_name[32]{};
    int kill_calls = 0;
    int find_calls = 0;
    int snap_calls = 0;
    int choose_calls = 0;
    uint8_t script_byte = 0;
    int issue_calls = 0;
    int parse_calls = 0;
    char order_text[32]{};
    int type_calls = 0;
    uint32_t type_value = 0x11;
    char type_name[32]{};
    int open_calls = 0;
    int32_t open_mode = -1;
    char open_name[32]{};
    int transfer_calls = 0;
    char transfer_token[32]{};
    void* transfer_slot = nullptr;
    int32_t transfer_extra = -1;
    int32_t stored_bits = 0;
    int close_calls = 0;
    int blend_calls = 0;
    int32_t blend_first = 0;
    int32_t blend_frames = 0;
    int convert_calls = 0;
    uint32_t convert_result = 0;
    int32_t convert_zero = -1;
    KingdomsUnit* last_sight_unit{};
    int piece_saves = 0;
    int piece_loads = 0;
    int init_calls = 0;
    char init_title[32]{};
    MapScript* init_script = nullptr;
    int alloc_calls = 0;
    void* alloc_registry = nullptr;
    MapScript* alloc_script = nullptr;
    const char* token_end = nullptr;
    int prepared_count = 0;
    const char* prepared[4]{};

    Rig() { bind(); }

    void bind();
};

Rig* rig_of(void* context) {
    return static_cast<Rig*>(context);
}

// The scenario test supplies the linked match operations. The bank and
// trigger distance run against their usual implementations.
Rig* active = nullptr;

void note_init(void* context, MapScript& map, const char* title) {
    Rig* rig = rig_of(context);
    ++rig->init_calls;
    rig->init_script = &map;
    std::snprintf(rig->init_title, sizeof rig->init_title, "%s", title);
}

void note_alloc(void* context, MapScript& map, void* registry) {
    Rig* rig = rig_of(context);
    ++rig->alloc_calls;
    rig->alloc_script = &map;
    rig->alloc_registry = registry;
}

void invoke_script(
    void* context,
    MapScript& /*map*/,
    const char* name,
    int32_t prefix_a,
    int32_t prefix_b,
    int32_t prefix_c,
    int32_t arg0,
    int32_t arg1,
    int32_t arg2,
    int32_t arg3
) {
    Rig* rig = rig_of(context);
    if (rig->invoke_count < 8) {
        Invoke& row = rig->invokes[rig->invoke_count];
        std::snprintf(row.name, sizeof row.name, "%s", name);
        row.prefix_a = prefix_a;
        row.prefix_b = prefix_b;
        row.prefix_c = prefix_c;
        row.arg0 = arg0;
        row.arg1 = arg1;
        row.arg2 = arg2;
        row.arg3 = arg3;
    }
    ++rig->invoke_count;
}

void check_piece_blob(bank::Bank* account) {
    const auto* accounts = account->accounts;
    OA_CHECK(accounts->open == 0);
    if (accounts->open != 0)
        return;
    const auto& section = accounts->items[0];
    OA_CHECK(std::strcmp(section.name, "MapScript") == 0);
    OA_CHECK(section.open_blob == 0);
    if (section.open_blob == 0)
        OA_CHECK(std::strcmp(section.blobs[0].name, "MapScriptData") == 0);
}

void save_pieces(void* context, MapScript&, bank::Bank* account) {
    auto& rig = *rig_of(context);
    ++rig.piece_saves;
    check_piece_blob(account);
    OA_CHECK(account->accounts->count == 1);
    const uint8_t piece = 73;
    OA_CHECK(bank_blob_write(account, &piece, 1) == 1);
}

void load_pieces(void* context, MapScript& map, bank::Bank* account) {
    auto& rig = *rig_of(context);
    ++rig.piece_loads;
    check_piece_blob(account);
    OA_CHECK(map.trigger_count == 3);
    uint8_t piece{};
    OA_CHECK(bank_blob_read(account, &piece, 1) == 1);
    OA_CHECK(piece == 73);
}

int32_t note_marker(void* context, const KingdomsGame& /*game*/, CellPoint& point, int32_t index) {
    Rig* rig = rig_of(context);
    if (rig->marker_calls < 12)
        rig->marker_indexes[rig->marker_calls] = index;
    ++rig->marker_calls;
    if (rig->redirect_at_marker >= 0)
        rig->game->players[rig->redirect_at_marker].player_info = 11;
    for (int i = 0; i < rig->marker_rows_n; ++i) {
        if (rig->marker_rows[i].index == index) {
            point = rig->marker_rows[i].point;
            return 1;
        }
    }
    if (rig->marker_hit == 0)
        return 0;
    point = rig->marker_point;
    return rig->marker_hit;
}

void set_view(void* context, int32_t x, int32_t y, int32_t z, script::ViewOrigin origin) {
    Rig* rig = rig_of(context);
    ++rig->view_calls;
    rig->view_x = x;
    rig->view_y = y;
    rig->view_z = z;
    rig->view_origin = origin;
    if (rig->trace_view)
        std::fprintf(stderr, "VIEW\n");
}

KingdomsPlayer* unit_seat(void* context, const KingdomsUnit& /*unit*/) {
    Rig* rig = rig_of(context);
    if (rig->null_seat)
        return nullptr;
    return rig->seat;
}

const KingdomsUnitDef* unit_def(void* context, const KingdomsUnit& /*unit*/) {
    Rig* rig = rig_of(context);
    if (rig->null_def)
        return nullptr;
    return &rig->def;
}

const KingdomsPlayerInfo* player_info(void* context, const KingdomsPlayer& player) {
    Rig* rig = rig_of(context);
    const uint32_t ref = player.player_info;
    if (ref == 0 || ref > 11)
        return nullptr;
    return &rig->info[ref - 1];
}

uint32_t type_id(void* context, const char* name) {
    Rig* rig = rig_of(context);
    ++rig->type_calls;
    if (rig->expected_commander_offset >= 0) {
        const auto bytes = std::as_bytes(std::span{rig->game, 1});
        OA_CHECK(static_cast<const void*>(name) == bytes.data() + rig->expected_commander_offset);
    }
    if (rig->game != nullptr)
        rig->roster_at_lookup = rig->game->players[rig->game->local_seat].roster_flag;
    if (name == nullptr)
        rig->type_name[0] = '\0';
    else
        std::snprintf(rig->type_name, sizeof rig->type_name, "%s", name);
    return rig->type_value;
}

const KingdomsUnitDef* find_def(void* context, const char* name) {
    Rig* rig = rig_of(context);
    ++rig->find_calls;
    std::snprintf(rig->find_name, sizeof rig->find_name, "%s", name);
    if (!rig->have_def)
        return nullptr;
    return &rig->def;
}

} // namespace

namespace oa::base::rand15 {
int32_t rand15_step(uint32_t* seed) {
    OA_CHECK(seed == &active->seed);
    const auto index = active->drawn++;
    OA_CHECK(index < active->draws.size());
    return index < active->draws.size() ? active->draws[index] : 0;
}
} // namespace oa::base::rand15

namespace oa::kingdoms::sim::core::units {
KingdomsUnit* sim_place_unit(
    UnitEnv& env,
    uint32_t player,
    uint32_t type,
    int32_t x,
    int32_t y,
    int32_t z,
    int32_t mark_a,
    uint32_t mark_b,
    uint32_t mark_c,
    int32_t mark_d,
    int32_t mark_e
) {
    Rig* rig = active;
    OA_CHECK(&env == &rig->env);
    if (rig->place_count < 12) {
        PlaceCall& row = rig->places[rig->place_count];
        row.player = player;
        row.type_id = type;
        row.x = x;
        row.y = y;
        row.z = z;
        row.mark_a = mark_a;
        row.mark_b = mark_b;
        row.mark_c = mark_c;
        row.mark_d = mark_d;
        row.mark_e = mark_e;
    }
    ++rig->place_count;
    if (rig->place_null)
        return nullptr;
    return &rig->placed;
}

} // namespace oa::kingdoms::sim::core::units

namespace {
void show_start_error(void* /*context*/, const char* text) {
    std::fprintf(stderr, "%s\n", text);
}

int32_t sound_gap(void* context, const KingdomsGame& /*game*/) {
    Rig* rig = rig_of(context);
    ++rig->gap_calls;
    return rig->gap;
}

void play_named_sound(void* context, const char* name, int32_t kind, int32_t zero, int32_t volume) {
    Rig* rig = rig_of(context);
    ++rig->sound_calls;
    rig->sound_kind = kind;
    rig->sound_zero = zero;
    rig->sound_volume = volume;
    if (name == nullptr)
        rig->sound_name[0] = '\0';
    else
        std::snprintf(rig->sound_name, sizeof rig->sound_name, "%s", name);
}

} // namespace

namespace oa::kingdoms::sim::map {
void map_snap_immobile_to_cell(
    const KingdomsUnitDef& def, int32_t& x, int32_t& y, int32_t& z, const CellHeightHooks& heights
) {
    OA_CHECK(&heights == &active->heights && &def == &active->def);
    ++active->snap_calls;
    if (def.bmcode == 0) {
        OA_CHECK(x == 0x380000 && z == 0x600000);
        y = k_snap_height;
    }
}
} // namespace oa::kingdoms::sim::map

namespace oa::kingdoms::sim::core::pool {
void sim_kill_units_on_playing_seats(units::UnitEnv& env, const DeathHooks& hooks) {
    OA_CHECK(&env == &active->env && &hooks == &active->deaths);
    ++active->kill_calls;
}
} // namespace oa::kingdoms::sim::core::pool

namespace oa::kingdoms::sim::visibility {
void refill_sight(
    KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    KingdomsUnit* first,
    KingdomsUnit* last,
    const SightBuffers& buffers,
    SightQueue& queue,
    const SightHooks& hooks
) {
    OA_CHECK(&game == active->game);
    OA_CHECK(settings.mapping_on == active->expected_mapping);
    OA_CHECK(settings.los_on == active->expected_los);
    OA_CHECK(first == active->env.units && last == active->last_sight_unit);
    OA_CHECK(
        &buffers == &active->buffers && &queue == &active->sight_queue && &hooks == &active->sight
    );
    ++active->refresh_calls;
}
} // namespace oa::kingdoms::sim::visibility

namespace oa::kingdoms::sim::orders {
void sim_parse_order_text(
    const OrderTextHooks& hooks,
    KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    std::span<const int16_t> ids,
    const char* text,
    const PlacedUnits& placed,
    int32_t scale
) noexcept {
    OA_CHECK(&hooks == active->hooks.order_text && &unit == active->env.units + 1);
    OA_CHECK(&def == &active->def && scale == 16);
    OA_CHECK(
        placed.count == 0 && placed.rows.empty() && placed.units.empty() && placed.names.empty()
    );
    OA_CHECK(ids.size() == def.build_list_a);
    if (!ids.empty())
        OA_CHECK(ids[0] == 7);
    ++active->parse_calls;
    std::snprintf(active->order_text, sizeof active->order_text, "%s", text);
}

uint8_t sim_choose_order_script(
    const OrderChoiceHooks& hooks,
    const KingdomsGame& game,
    const OrderChoiceView& view,
    uint8_t assist,
    uint32_t command,
    KingdomsUnit& unit,
    KingdomsUnit* target,
    const OrderPoint* point,
    uint32_t skip
) noexcept {
    OA_CHECK(&hooks == &active->choice && &game == active->game && &view == &active->view);
    OA_CHECK(assist == 0 && command == 3);
    OA_CHECK(&unit == active->env.units + 1 && target == active->env.units + 2);
    OA_CHECK(point == nullptr && skip == 0);
    ++active->choose_calls;
    return active->script_byte;
}

void order_issue_built(
    uint8_t mark,
    int32_t drop,
    KingdomsUnit& attacker,
    KingdomsUnit* target,
    const int32_t* position,
    int32_t count,
    int32_t extra,
    int32_t mode,
    int32_t rectangle,
    const int32_t* from,
    const int32_t* to,
    OrderQueueEnv& env
) noexcept {
    OA_CHECK(&env == &active->queue);
    OA_CHECK(mark == 9 && drop == 1);
    OA_CHECK(&attacker == active->env.units + 1 && target == active->env.units + 2);
    OA_CHECK(position == nullptr && count == 0 && extra == 0 && mode == 0);
    OA_CHECK(rectangle == 0 && from == nullptr && to == nullptr);
    ++active->issue_calls;
}
} // namespace oa::kingdoms::sim::orders

namespace {
void open_value(void* context, ScriptValue& /*value*/, int32_t mode, const char* name) {
    Rig* rig = rig_of(context);
    ++rig->open_calls;
    rig->open_mode = mode;
    if (name == nullptr)
        rig->open_name[0] = '\0';
    else
        std::snprintf(rig->open_name, sizeof rig->open_name, "%s", name);
}

void transfer_value(
    void* context, ScriptValue& /*value*/, const char* token, void* slot, int32_t extra
) {
    Rig* rig = rig_of(context);
    ++rig->transfer_calls;
    std::snprintf(rig->transfer_token, sizeof rig->transfer_token, "%s", token);
    rig->transfer_slot = slot;
    rig->transfer_extra = extra;
    if (rig->store_through_slot && slot != nullptr)
        *static_cast<int32_t*>(slot) = rig->stored_bits;
}

void close_value(void* context, ScriptValue& /*value*/) {
    ++rig_of(context)->close_calls;
}

void blend_view(void* context, int32_t first, int32_t frames) {
    Rig* rig = rig_of(context);
    ++rig->blend_calls;
    rig->blend_first = first;
    rig->blend_frames = frames;
}

uint32_t
convert_unit(void* context, KingdomsUnit& /*unit*/, KingdomsPlayer& /*seat*/, int32_t zero) {
    Rig* rig = rig_of(context);
    ++rig->convert_calls;
    rig->convert_zero = zero;
    return rig->convert_result;
}

void finish_starts(void* context, int32_t first, int32_t second) {
    Rig* rig = rig_of(context);
    ++rig->finish_calls;
    rig->finish_a = first;
    rig->finish_b = second;
}

void tokenize(void* context, CommandWords& words, const char* line, const char* end) {
    Rig* rig = rig_of(context);
    OA_CHECK(line != nullptr && words.count == 0);
    OA_CHECK(words.words.size() == 128);
    rig->token_end = end;
    words.count = rig->prepared_count;
    for (int32_t i = 0; i < rig->prepared_count && i < script::command_word_limit; ++i)
        words.words[static_cast<std::size_t>(i)] = rig->prepared[i];
}

void Rig::bind() {
    active = this;
    hooks.context = this;
    hooks.units = &env;
    env.mission = &mission;
    env.slot_seed = &seed;
    env.sight = &sight;
    env.sight_queue = &sight_queue;
    hooks.sight_buffers = &buffers;
    hooks.deaths = &deaths;
    hooks.heights = &heights;
    hooks.queue = &queue;
    queue.choice_hooks = &choice;
    queue.choice_view = &view;
    hooks.mission_scale = 16;
    hooks.init_script = note_init;
    hooks.alloc_script_state = note_alloc;
    hooks.invoke = invoke_script;
    hooks.save_pieces = save_pieces;
    hooks.load_pieces = load_pieces;
    hooks.marker_point = note_marker;
    hooks.set_view = set_view;
    hooks.unit_seat = unit_seat;
    hooks.unit_def = unit_def;
    hooks.player_info = player_info;
    hooks.type_id = type_id;
    hooks.find_def = find_def;
    hooks.show_start_error = show_start_error;
    hooks.sound_gap = sound_gap;
    hooks.play_named_sound = play_named_sound;
    hooks.open_value = open_value;
    hooks.transfer_value = transfer_value;
    hooks.close_value = close_value;
    hooks.blend_view = blend_view;
    hooks.convert_unit = convert_unit;
    hooks.finish_starts = finish_starts;
    hooks.tokenize = tokenize;
}

KingdomsGame& fresh(Rig& rig) {
    static KingdomsGame game;
    game = {};
    rig.game = &game;
    for (uint32_t i = 0; i < 11; ++i)
        game.players[i].player_info = i + 1;
    rig.env.game = &game;
    rig.queue.game = &game;
    rig.text.emplace(sim::orders::OrderTextHooks{rig.choice, game, rig.view});
    rig.hooks.order_text = &*rig.text;
    std::snprintf(game.sides[0].commander, sizeof game.sides[0].commander, "Lord");
    return game;
}

void words(Rig& rig, const char* first, const char* second = nullptr) {
    rig.prepared[0] = first;
    rig.prepared_count = 1;
    if (second != nullptr) {
        rig.prepared[1] = second;
        rig.prepared_count = 2;
    }
}

void occupy(KingdomsPlayer& player, uint8_t status, uint8_t index, uint8_t roster) {
    player.occupied = 1;
    player.status = status;
    player.index = index;
    player.roster_flag = roster;
}

void add_marker(Rig& rig, int32_t index, int32_t x, int32_t z) {
    MarkerRow& row = rig.marker_rows[rig.marker_rows_n++];
    row.index = index;
    row.point.x = x;
    row.point.z = z;
}

uint32_t float_bits(float value) {
    return std::bit_cast<uint32_t>(value);
}

float float_from(uint32_t bits) {
    return std::bit_cast<float>(bits);
}

void expect_marks(const PlaceCall& row) {
    OA_CHECK(row.mark_a == 1);
    OA_CHECK(row.mark_b == 1);
    OA_CHECK(row.mark_c == 0);
    OA_CHECK(row.mark_d == 0);
    OA_CHECK(row.mark_e == 1);
}

void child_missing_start() {
    Rig rig;
    rig.trace_view = true;
    KingdomsGame game{};
    script::sim_place_player_start(game, 0, 7, rig.hooks);
}

void child_missing_player_info() {
    Rig rig;
    auto& game = fresh(rig);
    rig.marker_hit = 1;
    game.players[0].player_info = 0;
    script::sim_place_player_start(game, 0, 1, rig.hooks);
}

void child_short_build_list() {
    Rig rig;
    auto& game = fresh(rig);
    occupy(game.players[0], 1, 0, 0);
    rig.seat = &game.players[0];
    rig.def.build_list_a = 2;
    const int16_t first[] = {7};
    const std::span<const int16_t> lists[] = {first};
    rig.hooks.build_lists = lists;
    MapScript map{};
    KingdomsUnit units[2]{};
    units[1].flags = k_alive;
    words(rig, "SetMission");
    uint32_t args[] = {1};
    int32_t count = 1;
    (void)script::sim_exec_mission_command(map, game, units, "SetMission", count, args, rig.hooks);
}

void child_side_index() {
    Rig rig;
    auto& game = fresh(rig);
    rig.marker_hit = 1;
    rig.info[0].side = 16;
    game.local_seat = 1;
    script::sim_place_player_start(game, 0, 1, rig.hooks);
}

void child_local_seat() {
    Rig rig;
    KingdomsGame game{};
    game.local_seat = 11;
    MapScriptHolder holder{};
    script::sim_script_map_start(holder, game, rig.hooks);
}

void child_trigger_list() {
    Rig rig;
    KingdomsGame game{};
    rig.game = &game;
    MapScript map{};
    words(rig, "SetTrigger");
    int32_t argc = 5;
    uint32_t argv[5] = {16, 0, 0, 0, 0};
    KingdomsUnit units[1]{};
    const uint32_t result =
        script::sim_exec_mission_command(map, game, units, "SetTrigger", argc, argv, rig.hooks);
    OA_CHECK(result == 0);
}

void child_unit_definition() {
    Rig rig;
    KingdomsGame game{};
    rig.game = &game;
    rig.null_def = true;
    KingdomsUnit units[2]{};
    units[1].flags = k_alive;
    MapScript map{};
    words(rig, "SetAttribute", "HealthPercentage");
    int32_t argc = 2;
    uint32_t argv[2] = {1, 50};
    const uint32_t result =
        script::sim_exec_mission_command(map, game, units, "SetAttribute", argc, argv, rig.hooks);
    OA_CHECK(result == 0);
}

template <typename Case>
TriggerRect initial_rect(const Case& c) {
    return {c.rect_x, c.rect_z, c.rect_fx, c.rect_fz, c.rect_radius};
}

template <typename Record, typename Case, typename Change>
void check_changes(
    const Record& before, const Record& after, const Case& c, const Change* changes
) {
    auto expected = std::bit_cast<std::array<uint8_t, sizeof(Record)>>(before);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = changes[c.first_change + i];
        OA_CHECK(change.offset < expected.size());
        if (change.offset < expected.size())
            expected[change.offset] = change.value;
    }
    OA_CHECK(std::memcmp(expected.data(), &after, expected.size()) == 0);
}

void check_stored_triggers() {
    for (const auto& c : rectangle_cases) {
        auto actual = initial_rect(c);
        script::store_trigger_rectangle(actual, c.origin, c.other);
        check_changes(initial_rect(c), actual, c, rectangle_changes);
    }
    for (const auto& c : radius_cases) {
        auto actual = initial_rect(c);
        script::store_trigger_radius(actual, c.origin, static_cast<int32_t>(c.other));
        check_changes(initial_rect(c), actual, c, radius_changes);
    }
    TriggerRect rect{};
    rect.radius = 9;
    script::store_trigger_rectangle(rect, 0x00020001u, 0xfffe0004u);
    OA_CHECK(rect.origin_x == 1);
    OA_CHECK(rect.origin_z == 2);
    OA_CHECK(rect.far_x == 4);
    OA_CHECK(rect.far_z == -2);
    OA_CHECK(rect.radius == 0);

    rect.far_x = 17476;
    rect.far_z = 13107;
    script::store_trigger_radius(rect, 0xfffe0003u, 0x19);
    OA_CHECK(rect.origin_x == 3);
    OA_CHECK(rect.origin_z == -2);
    OA_CHECK(rect.far_x == 17476);
    OA_CHECK(rect.far_z == 13107);
    OA_CHECK(rect.radius == 0x19);

    rect.far_x = 3;
    rect.far_z = 4;
    script::store_trigger_radius(rect, 0x80010002u, -1);
    OA_CHECK(rect.origin_x == 2);
    OA_CHECK(rect.origin_z == -32767);
    OA_CHECK(rect.far_x == 3);
    OA_CHECK(rect.far_z == 4);
    OA_CHECK(rect.radius == -1);
}

void check_trigger_geometry() {
    TriggerRect rect{};
    rect.origin_x = -2;
    rect.origin_z = -2;
    rect.far_x = 1;
    rect.far_z = 1;
    for (const auto& c : contains_cases) {
        KingdomsUnit u{};
        u.cell[0] = c.unit_x;
        u.cell[1] = c.unit_z;
        OA_CHECK(
            script::unit_in_trigger({c.rect_x, c.rect_z, c.rect_fx, c.rect_fz, c.rect_radius}, u) ==
            (c.result != 0)
        );
    }
    KingdomsUnit unit{};
    unit.cell[0] = -2;
    unit.cell[1] = -2;
    OA_CHECK(script::unit_in_trigger(rect, unit));
    unit.cell[0] = 1;
    unit.cell[1] = 1;
    OA_CHECK(script::unit_in_trigger(rect, unit));
    unit.cell[0] = -3;
    OA_CHECK(!script::unit_in_trigger(rect, unit));
    unit.cell[0] = 1;
    unit.cell[1] = 2;
    OA_CHECK(!script::unit_in_trigger(rect, unit));
    unit.cell[1] = 1;
    unit.cell[0] = 2;
    OA_CHECK(!script::unit_in_trigger(rect, unit));

    rect = {};
    rect.radius = 5;
    unit.cell[0] = 4;
    unit.cell[1] = 4;
    OA_CHECK(script::unit_in_trigger(rect, unit));
    rect.radius = 4;
    unit.cell[0] = 4;
    unit.cell[1] = 0;
    OA_CHECK(script::unit_in_trigger(rect, unit));
    rect.radius = 3;
    OA_CHECK(!script::unit_in_trigger(rect, unit));
    rect.origin_x = 1;
    rect.origin_z = 2;
    rect.radius = 4;
    unit.cell[0] = 5;
    unit.cell[1] = 3;
    OA_CHECK(script::unit_in_trigger(rect, unit));
}

void check_trigger_bytes() {
    bank::Bank account{};
    OA_CHECK(bank_reset(&account));
    OA_CHECK(!bank_open_account(&account, "Trigger5"));
    const char* keys[] = {"PosX", "PosZ", "FarCornerX", "FarCornerZ", "Radius"};
    for (const auto& c : read_rect_cases) {
        auto actual = initial_rect(c);
        OA_CHECK(&script::sim_load_trigger_rect(actual, &account) == &actual);
        check_changes(initial_rect(c), actual, c, read_rect_changes);
        const int32_t fields[] = {
            actual.origin_x, actual.origin_z, actual.far_x, actual.far_z, actual.radius
        };
        for (uint32_t i = 0; i < c.call_count; ++i)
            OA_CHECK(fields[i] == read_rect_calls[c.first_call + i].arguments[2].offset);
    }
    for (const auto& c : write_rect_cases) {
        script::sim_save_trigger_rect(initial_rect(c), &account);
        const auto& section = account.accounts->items[0];
        OA_CHECK(section.field_count == 5);
        for (uint32_t i = 0; i < c.call_count; ++i) {
            if (i < static_cast<uint32_t>(section.field_count))
                OA_CHECK(std::strcmp(section.fields[i].name, keys[i]) == 0);
            OA_CHECK(
                static_cast<uint32_t>(bank_get_int(&account, keys[i], 777)) ==
                write_rect_calls[c.first_call + i].arguments[2].offset
            );
        }
    }
    OA_CHECK(bank_set_int(&account, "PosX", 65538));
    OA_CHECK(bank_set_int(&account, "Radius", 0x12345678));
    TriggerRect loaded{};
    script::sim_load_trigger_rect(loaded, &account);
    OA_CHECK(loaded.origin_x == 2 && loaded.origin_z == 9);
    OA_CHECK(loaded.far_x == 45 && loaded.far_z == -30 && loaded.radius == 0x12345678);
    MapScript triggers{};
    triggers.trigger_filled[0] = 1;
    triggers.trigger_count = 1;
    triggers.triggers[0] = loaded;
    script::sim_save_map_triggers(triggers, &account);
    OA_CHECK(bank_open_account(&account, "Trigger0"));
    OA_CHECK(bank_get_int(&account, "Radius", 0) == 0x12345678);
    bank_destroy(&account);
}

void check_create_and_prepare() {
    Rig rig;
    MapScript map{};
    map.trigger_count = 4;
    map.trigger_filled[3] = 1;
    map.triggers[3].radius = 5;
    const auto& prep = prepare_cases[0];
    OA_CHECK(&script::prepare_map_script(map, "Other", rig.hooks) == &map);
    OA_CHECK(rig.init_calls == static_cast<int>(prep.call_count));
    OA_CHECK(
        rig.init_script == &map &&
        prepare_calls[prep.first_call].arguments[1].buffer == prepare_title
    );
    OA_CHECK(rig.init_calls == 1);
    OA_CHECK(std::strcmp(rig.init_title, "Other") == 0);
    OA_CHECK(rig.init_script == &map);
    OA_CHECK(map.trigger_count == 0);
    OA_CHECK(map.trigger_filled[3] == 0);
    OA_CHECK(map.triggers[3].radius == 0);

    MapScriptHolder holder{};
    holder.loaded = 1;
    int registry = 0;
    const auto& create = create_script_cases[0];
    OA_CHECK(&script::sim_create_map_script(holder, &registry, rig.hooks) == &holder);
    // The holder provides the storage for the first call.
    OA_CHECK(
        rig.init_calls + rig.alloc_calls - static_cast<int>(prep.call_count) ==
        static_cast<int>(create.call_count) - 1
    );
    OA_CHECK(
        create_script_calls[create.first_call + 2].arguments[1].buffer == create_script_registry &&
        rig.alloc_registry == &registry
    );
    OA_CHECK(holder.loaded == 0);
    OA_CHECK(rig.init_calls == 2);
    OA_CHECK(std::strcmp(rig.init_title, "Map Script") == 0);
    OA_CHECK(rig.alloc_calls == 1);
    OA_CHECK(rig.alloc_registry == &registry);
    OA_CHECK(rig.alloc_script == &holder.script);
}

void check_script_io() {
    Rig rig;
    bank::Bank account{};
    OA_CHECK(bank_reset(&account));
    MapScriptHolder holder{};
    holder.script.trigger_count = 3;
    script::sim_load_map_script(holder, &account, rig.hooks);
    OA_CHECK(holder.loaded == 1 && rig.piece_loads == 0);
    OA_CHECK(account.accounts->count == 1 && account.accounts->items[0].blob_count == 0);
    if (account.accounts->count != 1) {
        bank_destroy(&account);
        return;
    }
    script::sim_load_map_script(holder, &account, rig.hooks);
    OA_CHECK(rig.piece_loads == 0 && holder.script.trigger_count == 3);
    OA_CHECK(account.accounts->items[0].blob_count == 1);

    OA_CHECK(bank_reset(&account));
    const auto& saved = save_script_cases[0];
    holder.loaded = saved.holder_loaded;
    holder.script.trigger_count = save_slots_cases[0].script_count;
    holder.script.trigger_filled[15] = 1;
    holder.script.triggers[15] = initial_rect(save_slots_cases[0]);
    script::sim_save_map_script(holder, &account, rig.hooks);
    OA_CHECK(rig.piece_saves == 1 && rig.piece_loads == 0);
    // The piece writer saw the section and blob before any trigger account existed.
    for (uint32_t i = 0; i < saved.call_count; ++i) {
        const auto& call = save_script_calls[saved.first_call + i];
        if (call.called == save_script_calls_pieces)
            OA_CHECK(rig.piece_saves == 1 && account.accounts->items[0].blob_count == 1);
        if (call.called == save_script_calls_triggers)
            OA_CHECK(account.accounts->open == 1);
    }
    OA_CHECK(account.accounts->count == 2 && account.accounts->open == 1);
    if (account.accounts->count != 2 || account.accounts->open != 1) {
        bank_destroy(&account);
        return;
    }
    const auto& slots = save_slots_cases[0];
    for (uint32_t i = 0; i < slots.call_count; ++i) {
        if (save_slots_calls[slots.first_call + i].called == save_slots_calls_account)
            OA_CHECK(bank_open_account(&account, "Trigger15"));
        else
            OA_CHECK(account.accounts->items[account.accounts->open].field_count == 5);
    }
    OA_CHECK(bank_get_int(&account, "PosX", 0) == -5);
    OA_CHECK(bank_get_int(&account, "PosZ", 0) == 9);
    OA_CHECK(bank_get_int(&account, "FarCornerX", 0) == 45);
    OA_CHECK(bank_get_int(&account, "FarCornerZ", 0) == -30);
    OA_CHECK(bank_get_int(&account, "Radius", 0) == 0x12345678);
    OA_CHECK(bank_open_account(&account, "MapScript"));
    OA_CHECK(bank_open_blob_name(&account, "MapScriptData"));
    OA_CHECK(bank_blob_size(&account) == 1);
    bank_blob_seek(&account, 0);
    const auto& loaded = load_script_cases[0];
    MapScriptHolder out{};
    out.loaded = loaded.holder_loaded;
    out.script.trigger_count = load_slots_cases[0].script_count;
    out.script.trigger_filled[2] = 1;
    out.script.triggers[2].radius = 128;
    script::sim_load_map_script(out, &account, rig.hooks);
    OA_CHECK(out.loaded == load_script_changes[loaded.first_change].value);
    OA_CHECK(rig.piece_loads == 1);
    for (uint32_t i = 0; i < loaded.call_count; ++i) {
        const auto& call = load_script_calls[loaded.first_call + i];
        if (call.called == load_script_calls_pieces)
            OA_CHECK(rig.piece_loads == 1);
        if (call.called == load_script_calls_triggers)
            OA_CHECK(account.accounts->open == 1 && out.script.trigger_filled[15] == 1);
    }
    OA_CHECK(
        out.script.trigger_count == load_slots_changes[0].value &&
        out.script.trigger_filled[15] == 1
    );
    OA_CHECK(out.script.trigger_count == 1);
    for (int i = 0; i < 16; ++i) {
        const auto& opened = load_slots_calls[i];
        if (opened.result.offset != 0)
            OA_CHECK(out.script.trigger_filled[i] == 1);
        else if (i != 2)
            OA_CHECK(out.script.trigger_filled[i] == 0);
    }
    OA_CHECK(out.script.trigger_filled[2] == 1 && out.script.triggers[2].radius == 128);
    OA_CHECK(
        std::memcmp(&out.script.triggers[15], &holder.script.triggers[15], sizeof(TriggerRect)) == 0
    );
    OA_CHECK(account.accounts->count == 17 && account.accounts->open == 1);
    for (int i = 0; i < 15 && i + 2 < account.accounts->count; ++i) {
        char expected[16]{};
        std::snprintf(expected, sizeof expected, "Trigger%d", i);
        OA_CHECK(std::strcmp(account.accounts->items[i + 2].name, expected) == 0);
    }
    bank_destroy(&account);
}

template <typename Call>
void check_invoke(const Invoke& actual, const Call& expected) {
    const int32_t values[] = {
        actual.prefix_a,
        actual.prefix_b,
        actual.prefix_c,
        actual.arg0,
        actual.arg1,
        actual.arg2,
        actual.arg3
    };
    for (std::size_t i = 0; i < 7; ++i)
        OA_CHECK(values[i] == expected.arguments[i + 2].offset);
}

void check_destroyed_and_start() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    MapScriptHolder holder{};
    holder.loaded = 1;
    KingdomsUnit unit{};
    unit.slot_index = destroyed_cases[0].unit_slot;
    script::sim_script_unit_destroyed(holder, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 1);
    check_invoke(rig.invokes[0], destroyed_calls[destroyed_cases[0].first_call]);
    OA_CHECK(std::strcmp(rig.invokes[0].name, "UnitDestroyed") == 0);
    OA_CHECK(rig.invokes[0].prefix_a == 0);
    OA_CHECK(rig.invokes[0].prefix_b == 1);
    OA_CHECK(rig.invokes[0].prefix_c == 1);
    OA_CHECK(rig.invokes[0].arg0 == 9);
    OA_CHECK(rig.invokes[0].arg1 == 0 && rig.invokes[0].arg2 == 0 && rig.invokes[0].arg3 == 0);

    rig.invoke_count = 0;
    script::sim_script_map_start(holder, game, rig.hooks);
    OA_CHECK(rig.invoke_count == 0);
    OA_CHECK(rig.view_calls == 0);

    holder.loaded = 0;
    game.local_seat = 10;
    game.players[10].roster_flag = map_start_cases[0].game_roster;
    script::sim_script_map_start(holder, game, rig.hooks);
    OA_CHECK(rig.invoke_count == 1);
    check_invoke(rig.invokes[0], map_start_calls[map_start_cases[0].first_call]);
    OA_CHECK(rig.marker_indexes[0] == map_start_calls[1].arguments[2].offset);
    OA_CHECK(std::strcmp(rig.invokes[0].name, "Start") == 0);
    OA_CHECK(rig.invokes[0].prefix_c == 1);
    OA_CHECK(rig.invokes[0].arg0 == 4);
    OA_CHECK(rig.view_calls == 1);
    OA_CHECK(rig.view_x == 0 && rig.view_y == 0 && rig.view_z == 0);
    OA_CHECK(rig.view_origin == script::ViewOrigin::map_corner);

    rig.marker_hit = 0x100;
    rig.marker_point.x = 10 << 16;
    rig.marker_point.z = 4 << 16;
    game.map_x = std::bit_cast<float>(int32_t{5});
    game.map_y = std::bit_cast<float>(int32_t{-3});
    rig.invoke_count = 0;
    rig.view_calls = 0;
    script::sim_script_map_start(holder, game, rig.hooks);
    OA_CHECK(rig.view_calls == 1);
    OA_CHECK(rig.view_x == 8);
    OA_CHECK(rig.view_y == 5);
    OA_CHECK(rig.view_z == 0);

    rig.marker_point.x = static_cast<int32_t>(0xffff0000u);
    rig.marker_point.z = 0;
    game.map_x = std::bit_cast<float>(int32_t{0});
    game.map_y = std::bit_cast<float>(int32_t{0});
    script::sim_script_map_start(holder, game, rig.hooks);
    OA_CHECK(rig.view_x == -1);
    OA_CHECK(rig.view_y == 0);
    OA_CHECK(rig.view_origin == script::ViewOrigin::start);
}

void check_one_start() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    rig.marker_hit = 0x100;
    rig.marker_point.x = 10 << 16;
    rig.marker_point.z = 4 << 16;
    rig.info[2].side = 15;
    rig.type_value = 0x22;
    rig.placed.slot_index = 3;
    std::snprintf(game.sides[15].commander, sizeof game.sides[15].commander, "Ada");
    game.local_seat = 2;
    game.map_x = std::bit_cast<float>(int32_t{0});
    game.map_y = std::bit_cast<float>(int32_t{0});
    script::sim_place_player_start(game, 2, 0x105, rig.hooks);
    OA_CHECK(rig.marker_calls == 1);
    OA_CHECK(rig.marker_indexes[0] == 0x105);
    OA_CHECK(game.players[2].roster_flag == 0x05);
    OA_CHECK(rig.place_count == 1);
    OA_CHECK(rig.places[0].player == 2);
    OA_CHECK(rig.places[0].type_id == 0x22);
    OA_CHECK(rig.places[0].x == 10 << 16);
    OA_CHECK(rig.places[0].z == 4 << 16);
    expect_marks(rig.places[0]);
    OA_CHECK(std::strcmp(rig.type_name, "Ada") == 0);
    OA_CHECK(rig.view_calls == 1);
    OA_CHECK(rig.view_x == 10 && rig.view_y == 4 && rig.view_z == 0);

    rig.view_calls = 0;
    game.local_seat = 10;
    script::sim_place_player_start(game, 2, 4, rig.hooks);
    OA_CHECK(rig.view_calls == 0);
    OA_CHECK(game.players[2].roster_flag == 4);
    OA_CHECK(std::strcmp(rig.type_name, "Ada") == 0);

    for (const auto& c : player_start_cases) {
        rig.info[c.player].side = c.info_side;
        rig.expected_commander_offset = player_start_calls[c.first_call + 1].arguments[0].offset;
        rig.type_calls = 0;
        game.local_seat = static_cast<uint8_t>(c.player);
        game.players[c.player].roster_flag = c.game_roster;
        rig.place_count = 0;
        script::sim_place_player_start(
            game, static_cast<int32_t>(c.player), static_cast<int32_t>(c.number), rig.hooks
        );
        OA_CHECK(rig.type_calls == 1 && rig.place_count == 1);
        OA_CHECK(rig.roster_at_lookup == 7);
        OA_CHECK(game.players[c.player].roster_flag == player_start_changes[c.first_change].value);
        const auto& placed = player_start_calls[c.first_call + 2];
        OA_CHECK(
            rig.places[0].type_id == placed.arguments[1].offset &&
            rig.places[0].x == placed.arguments[2].offset &&
            rig.places[0].z == placed.arguments[4].offset
        );
        OA_CHECK(
            rig.view_x == player_start_calls[c.first_call + 3].arguments[0].offset &&
            rig.view_y == 4
        );
    }
}

void check_current_player_info() {
    for (const bool multiplayer : {false, true}) {
        Rig rig;
        auto& game = fresh(rig);
        game.local_seat = 0;
        occupy(game.players[2], 1, 6, 5);
        rig.info[2].side = 1;
        rig.info[10].side = 15;
        rig.redirect_at_marker = 2;
        rig.marker_hit = 1;
        rig.expected_commander_offset = 15804;
        std::snprintf(game.sides[15].commander, sizeof game.sides[15].commander, "Ada");
        if (multiplayer) {
            rig.mission.kind = 3;
            KingdomsMatchSettings settings{};
            MapScriptHolder holder{};
            uint32_t state = 1;
            script::place_match_starts(holder, game, settings, state, rig.hooks);
        } else {
            script::sim_place_player_start(game, 2, 5, rig.hooks);
        }
        OA_CHECK(rig.marker_calls == 1 && rig.type_calls == 1);
        OA_CHECK(std::strcmp(rig.type_name, "Ada") == 0);
        OA_CHECK(rig.place_count == 1);
        OA_CHECK(rig.places[0].player == (multiplayer ? 6u : 2u));
    }
}

void check_match_kinds() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    KingdomsMatchSettings settings{};
    MapScriptHolder holder{};
    uint32_t state = 1;
    occupy(game.players[0], 1, 0, 0);
    rig.mission.kind = 1;
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    rig.mission.kind = 4;
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(rig.place_count == 0);
    OA_CHECK(rig.finish_calls == 0);
    OA_CHECK(state == 1);

    holder.loaded = 1;
    rig.mission.kind = 2;
    rig.marker_hit = 1;
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(rig.place_count == 0);
    OA_CHECK(rig.marker_calls == 0);
    OA_CHECK(rig.finish_calls == 0);
}

void check_multiplayer_view() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    KingdomsMatchSettings settings{};
    settings.mapping_on = 1;
    settings.los_on = 1;
    MapScriptHolder holder{};
    uint32_t state = 1;
    game.local_seat = 0;
    game.map_x = std::bit_cast<float>(int32_t{5});
    game.map_y = std::bit_cast<float>(int32_t{-3});
    game.map_pixels_x = 170;
    game.map_pixels_y = 170;
    rig.mission.kind = 3;
    rig.type_value = 0x31;
    occupy(game.players[1], 1, 7, 4);
    occupy(game.players[2], 2, 8, 5);
    occupy(game.players[3], 1, 1, 6);
    rig.info[3].flags_hi = 1;
    occupy(game.players[5], 2, 3, 7);
    rig.info[5].flags_hi = 2;
    occupy(game.players[9], 2, 2, 8);
    occupy(game.players[10], 1, 6, 4);
    add_marker(rig, 4, 10 << 16, 4 << 16);
    add_marker(rig, 5, 30 << 16, 9 << 16);
    add_marker(rig, 7, 1 << 16, 1 << 16);
    add_marker(rig, 8, 2 << 16, 2 << 16);
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(rig.place_count == 4);
    OA_CHECK(rig.places[0].player == 7);
    OA_CHECK(rig.places[1].player == 8);
    OA_CHECK(rig.places[2].player == 3);
    OA_CHECK(rig.places[3].player == 2);
    expect_marks(rig.places[0]);
    OA_CHECK(rig.places[0].type_id == 0x31);
    OA_CHECK(std::strcmp(rig.type_name, "Lord") == 0);
    OA_CHECK(rig.view_calls == 1);
    OA_CHECK(rig.view_x == 8);
    OA_CHECK(rig.view_y == 5);
    OA_CHECK(rig.view_z == 0);
    OA_CHECK(settings.mapping_on == 1);
    OA_CHECK(settings.los_on == 1);
    OA_CHECK(rig.refresh_calls == 0);
    OA_CHECK(rig.finish_calls == 1);
    OA_CHECK(rig.finish_a == 6 && rig.finish_b == 3);
    OA_CHECK(state == 1);
}

void check_scattered_start() {
    for (const auto& c : scatter_cases) {
        Rig rig;
        KingdomsGame& game = fresh(rig);
        KingdomsMatchSettings settings{};
        settings.mapping_on = 1;
        settings.los_on = 1;
        MapScriptHolder holder{};
        uint32_t state = c.seed;
        game.local_seat = 0;
        game.map_pixels_x = c.game_width;
        game.map_pixels_y = c.game_height;
        rig.mission.kind = 3;
        rig.type_value = 34;
        rig.info[0].side = c.info_side;
        rig.expected_commander_offset = scatter_calls[c.first_call + 2].arguments[0].offset;
        occupy(game.players[0], c.game_status, c.game_index, c.game_roster);
        script::place_match_starts(holder, game, settings, state, rig.hooks);
        OA_CHECK(rig.place_count == 1);
        OA_CHECK(rig.type_calls == 1);
        OA_CHECK(rig.places[0].player == 6);
        const auto& placed = scatter_calls[c.first_call + 3];
        OA_CHECK(rig.places[0].x == placed.arguments[2].offset);
        OA_CHECK(rig.places[0].y == 0);
        OA_CHECK(rig.places[0].z == placed.arguments[4].offset);
        OA_CHECK(state == c.seed_after);
        const auto& view = scatter_calls[c.first_call + 4];
        OA_CHECK(rig.view_x == view.arguments[0].offset);
        OA_CHECK(rig.view_y == view.arguments[1].offset);
        OA_CHECK(rig.finish_a == 6 && rig.finish_b == 3);
    }
}

void check_open_local() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    KingdomsMatchSettings settings{};
    settings.mapping_on = 1;
    settings.los_on = 1;
    MapScriptHolder holder{};
    uint32_t state = 1;
    game.local_seat = 0;
    game.map_x = std::bit_cast<float>(int32_t{5});
    game.map_y = std::bit_cast<float>(int32_t{-3});
    KingdomsUnit live[2]{};
    rig.env.units = live;
    rig.env.unit_count = 2;
    rig.last_sight_unit = &live[1];
    rig.info[0].flags_hi = 1;
    rig.mission.kind = 3;
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(settings.mapping_on == 0);
    OA_CHECK(settings.los_on == 0);
    OA_CHECK(rig.refresh_calls == 1);
    rig.env.unit_count = 1;
    rig.last_sight_unit = &live[0];
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    rig.env.unit_count = 0;
    rig.env.units = nullptr;
    rig.last_sight_unit = nullptr;
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(rig.refresh_calls == 3);
    OA_CHECK(rig.view_x == 2);
    OA_CHECK(rig.view_y == -1);
    OA_CHECK(rig.view_origin == script::ViewOrigin::half_window);
    OA_CHECK(rig.view_z == 0);
    OA_CHECK(rig.finish_calls == 3);

    settings.mapping_on = 1;
    settings.los_on = 1;
    rig.info[0].flags_hi = 0;
    rig.refresh_calls = 0;
    rig.view_calls = 0;
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(settings.mapping_on == 1);
    OA_CHECK(rig.refresh_calls == 0);
    OA_CHECK(rig.view_x == -2);
    OA_CHECK(rig.view_y == 1);
    OA_CHECK(rig.view_origin == script::ViewOrigin::start);
}

void check_skirmish_order() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    KingdomsMatchSettings settings{};
    MapScriptHolder holder{};
    uint32_t state = 1;
    game.local_seat = 10;
    rig.mission.kind = 2;
    rig.marker_hit = 1;
    occupy(game.players[0], 1, 4, 0);
    occupy(game.players[2], 3, 5, 0);
    occupy(game.players[3], 4, 1, 0);
    occupy(game.players[4], 1, 10, 0);
    occupy(game.players[9], 2, 9, 0);
    occupy(game.players[10], 1, 6, 0);
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(rig.marker_calls == 3);
    OA_CHECK(rig.marker_indexes[0] == 0);
    OA_CHECK(rig.marker_indexes[1] == 1);
    OA_CHECK(rig.marker_indexes[2] == 2);
    OA_CHECK(rig.place_count == 3);
    OA_CHECK(rig.places[0].player == 0);
    OA_CHECK(rig.places[1].player == 2);
    OA_CHECK(rig.places[2].player == 9);
    OA_CHECK(game.players[0].roster_flag == 0);
    OA_CHECK(game.players[2].roster_flag == 1);
    OA_CHECK(game.players[9].roster_flag == 2);
    OA_CHECK(rig.finish_calls == 0);
    OA_CHECK(rig.drawn == 0);
}

void check_shuffle(std::initializer_list<int32_t> draws, std::initializer_list<int32_t> starts) {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    KingdomsMatchSettings settings{};
    settings.random_start_locations = 7;
    MapScriptHolder holder{};
    uint32_t state = 1;
    game.local_seat = 10;
    rig.mission.kind = 2;
    rig.marker_hit = 1;
    rig.draws = draws;
    occupy(game.players[10], 1, 6, 0);
    for (std::size_t i = 0; i < starts.size(); ++i)
        occupy(game.players[i], 1, static_cast<uint8_t>(i), 99);
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(rig.drawn == draws.size());
    OA_CHECK(rig.place_count == static_cast<int>(starts.size()));
    OA_CHECK(rig.marker_calls == rig.place_count && state == 1);
    std::size_t seat = 0;
    for (const int32_t number : starts) {
        OA_CHECK(rig.marker_indexes[seat] == number);
        OA_CHECK(game.players[seat].roster_flag == number);
        OA_CHECK(rig.places[seat].player == seat);
        ++seat;
    }
}

void check_skirmish_shuffle() {
    check_shuffle({0}, {});
    check_shuffle({16384}, {0});
    check_shuffle({16383}, {0, 1});
    check_shuffle({16384, 0}, {1, 0});
    check_shuffle({0, 0}, {2, 0, 1});
    check_shuffle({1, 1}, {1, 2, 0});
    check_shuffle({41, 18467}, {1, 2, 0});
    check_shuffle({6334, 26500, 19169}, {2, 0, 3, 1});
    check_shuffle(
        {41, 18467, 6334, 26500, 19169, 15724, 11478, 29358, 26962}, {4, 3, 0, 2, 6, 7, 8, 9, 5, 1}
    );
}

KingdomsUnit finished_unit() {
    KingdomsUnit unit{};
    unit.flags = k_alive;
    unit.slot_index = 9;
    unit.seat_byte = 6;
    return unit;
}

void check_unit_created() {
    for (const auto& c : created_cases) {
        Rig observed;
        MapScript script_state{};
        KingdomsUnit initial{};
        initial.slot_index = c.unit_slot;
        initial.flags = c.unit_flags;
        initial.seat_byte = c.unit_seat;
        initial.build_remaining = float_from(c.unit_remaining);
        auto actual = initial;
        script::sim_script_unit_created(script_state, actual, observed.hooks);
        check_changes(initial, actual, c, created_changes);
        OA_CHECK(observed.invoke_count == static_cast<int>(c.call_count));
        if (c.call_count != 0)
            check_invoke(observed.invokes[0], created_calls[c.first_call]);
    }
    Rig rig;
    MapScript map{};
    KingdomsUnit unit = finished_unit();
    unit.flags = 0;
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 0);

    unit = finished_unit();
    unit.flags = k_alive | 0x1000u;
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 0);

    unit = finished_unit();
    unit.build_remaining = 1.0f;
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 0);

    unit.build_remaining = float_from(0x7f800000u);
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 0);

    unit.build_remaining = float_from(0x80000000u);
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 1);
    OA_CHECK(std::strcmp(rig.invokes[0].name, "UnitCreated") == 0);
    OA_CHECK(rig.invokes[0].prefix_a == 0);
    OA_CHECK(rig.invokes[0].prefix_b == 1);
    OA_CHECK(rig.invokes[0].prefix_c == 2);
    OA_CHECK(rig.invokes[0].arg0 == 9);
    OA_CHECK(rig.invokes[0].arg1 == 6);
    OA_CHECK(rig.invokes[0].arg2 == 0 && rig.invokes[0].arg3 == 0);
    OA_CHECK((unit.trigger_bits & k_armed) != 0);

    rig.invoke_count = 0;
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 0);

    unit = finished_unit();
    unit.build_remaining = float_from(0x7fc00000u);
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 1);

    unit = finished_unit();
    map.trigger_count = 1;
    map.trigger_filled[2] = 1;
    map.triggers[2].far_x = 10;
    map.triggers[2].far_z = 10;
    unit.cell[0] = 1;
    unit.cell[1] = 1;
    rig.invoke_count = 0;
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 2);
    OA_CHECK(std::strcmp(rig.invokes[1].name, "TriggerHit") == 0);
    OA_CHECK(rig.invokes[1].prefix_a == 0 && rig.invokes[1].prefix_b == 1);
    OA_CHECK(rig.invokes[1].prefix_c == 3);
    OA_CHECK(rig.invokes[1].arg0 == 2);
    OA_CHECK(rig.invokes[1].arg1 == 9);
    OA_CHECK(rig.invokes[1].arg2 == 6);
    OA_CHECK(rig.invokes[1].arg3 == 0);

    unit = finished_unit();
    map = {};
    map.trigger_count = 1;
    map.trigger_filled[15] = 1;
    map.triggers[15].far_x = 3;
    map.triggers[15].far_z = 3;
    rig.invoke_count = 0;
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 2);
    OA_CHECK(rig.invokes[1].arg0 == 15);
    OA_CHECK(unit.trigger_bits == 0x80008000u);
    unit = finished_unit();
    map.trigger_filled[0] = 1;
    rig.invoke_count = 0;
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 2 && rig.invokes[1].arg0 == 0);
    OA_CHECK(unit.trigger_bits == 0x80000001u);
}

void check_cue() {
    Rig rig;
    KingdomsGame game{};
    OA_CHECK(script::play_mission_cue(game, "Horn", 0, rig.hooks) == 0);
    OA_CHECK(rig.sound_calls == 0);
    OA_CHECK(rig.gap_calls == 1);

    rig.gap_calls = 0;
    OA_CHECK(script::play_mission_cue(game, "Horn", 1, rig.hooks) == 0);
    OA_CHECK(rig.sound_calls == 0);

    rig.gap = 4;
    OA_CHECK(script::play_mission_cue(game, "Horn", 1, rig.hooks) == 0);
    OA_CHECK(rig.sound_calls == 1);
    OA_CHECK(rig.sound_kind == 1);
    OA_CHECK(rig.sound_zero == 0);
    OA_CHECK(rig.sound_volume == 0x7f);
    OA_CHECK(std::strcmp(rig.sound_name, "Horn") == 0);

    rig.gap = 0;
    rig.gap_calls = 0;
    rig.sound_calls = 0;
    OA_CHECK(script::play_mission_cue(game, "Horn", 2, rig.hooks) == 0);
    OA_CHECK(rig.gap_calls == 0);
    OA_CHECK(rig.sound_calls == 1);
    OA_CHECK(rig.sound_kind == 2);

    rig.gap_calls = 0;
    rig.sound_calls = 0;
    OA_CHECK(script::play_mission_cue(game, "Horn", 4, rig.hooks) == 0);
    OA_CHECK(rig.gap_calls == 0);
    OA_CHECK(rig.sound_kind == 4);
    for (const auto& c : cue_cases) {
        rig.sound_calls = 0;
        OA_CHECK(
            script::play_mission_cue(game, "Horn", static_cast<int32_t>(c.kind), rig.hooks) ==
            c.result
        );
        OA_CHECK(rig.sound_calls == static_cast<int>(c.call_count));
        const auto& call = cue_calls[c.first_call];
        OA_CHECK(
            rig.sound_kind == call.arguments[1].offset &&
            rig.sound_zero == call.arguments[2].offset &&
            rig.sound_volume == call.arguments[3].offset
        );
    }
    OA_CHECK(rig.sound_volume == 0x7f);

    rig.sound_calls = 0;
    rig.gap_calls = 0;
    OA_CHECK(script::play_mission_cue(game, "Horn", 8, rig.hooks) == 0);
    OA_CHECK(rig.sound_calls == 0);
    OA_CHECK(rig.gap_calls == 1);
}

uint32_t run_command(
    Rig& rig,
    MapScript& map,
    KingdomsGame& game,
    std::span<KingdomsUnit> units,
    const char* line,
    int32_t& argc,
    uint32_t* argv
) {
    rig.env.units = units.data();
    rig.env.unit_count = static_cast<int32_t>(units.size());
    return script::sim_exec_mission_command(map, game, units, line, argc, argv, rig.hooks);
}

void check_create_command() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    MapScript map{};
    KingdomsUnit units[1]{};
    int32_t argc = 1;
    words(rig, "Create", "Knight");
    OA_CHECK(run_command(rig, map, game, units, "Create", argc, nullptr) == 0);
    OA_CHECK(rig.find_calls == 0);

    game.local_seat = 4;
    game.players[4].index = 9;
    rig.have_def = true;
    rig.def.id = 0xab;
    rig.def.footprint_x = 1;
    rig.def.footprint_z = 1;
    rig.def.bmcode = 1;
    rig.placed.slot_index = 42;
    argc = 2;
    uint32_t argv2[3] = {2, 0, 7};
    words(rig, "Create", "Knight");
    rig.prepared[2] = "extra";
    rig.prepared_count = 3;
    OA_CHECK(run_command(rig, map, game, units, "Create Knight extra", argc, argv2) == 42);
    OA_CHECK(std::strcmp(rig.find_name, "Knight") == 0);
    OA_CHECK(rig.places[0].player == 4);
    OA_CHECK(rig.places[0].type_id == 0xab);
    OA_CHECK(rig.places[0].x == 0x280000);
    OA_CHECK(rig.places[0].y == 0);
    OA_CHECK(rig.places[0].z == 0x80000);
    expect_marks(rig.places[0]);
    OA_CHECK(rig.snap_calls == 1);
    OA_CHECK(rig.token_end == nullptr);

    rig.def.bmcode = 0;
    rig.def.footprint_z = 2;
    argc = 3;
    uint32_t argv3[3] = {0x105, 3, 5};
    rig.place_count = 0;
    words(rig, "create", "Knight");
    OA_CHECK(run_command(rig, map, game, units, "create", argc, argv3) == 42);
    OA_CHECK(rig.places[0].player == 5);
    OA_CHECK(rig.places[0].x == 0x380000);
    OA_CHECK(rig.places[0].y == k_snap_height);
    OA_CHECK(rig.places[0].z == 0x600000);

    // A unit that moves gets no height of its own. It is handed the building's.
    rig.def.bmcode = 1;
    rig.place_count = 0;
    words(rig, "create", "Knight");
    OA_CHECK(run_command(rig, map, game, units, "create", argc, argv3) == 42);
    OA_CHECK(rig.places[0].y == k_snap_height);
    OA_CHECK(map.create_height == k_snap_height);
    rig.def.bmcode = 0;
    rig.place_count = 1;

    words(rig, "CREATE", "Knight");
    rig.have_def = false;
    argc = 3;
    OA_CHECK(run_command(rig, map, game, units, "CREATE", argc, argv3) == 0);
    OA_CHECK(rig.find_calls == 4);
    rig.have_def = true;
    rig.place_null = true;
    OA_CHECK(run_command(rig, map, game, units, "CREATE Knight", argc, argv3) == 0);
    OA_CHECK(rig.place_count == 2);

    words(rig, "Creatf", "Knight");
    rig.have_def = true;
    OA_CHECK(run_command(rig, map, game, units, "Creatf", argc, argv3) == 0);
}

void check_kill_and_mission() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    MapScript map{};
    KingdomsUnit units[3]{};
    int32_t argc = 0;
    words(rig, "Kill");
    OA_CHECK(run_command(rig, map, game, units, "Kill", argc, nullptr) == 0);
    OA_CHECK(rig.kill_calls == 1);

    words(rig, "SetMission");
    argc = 2;
    uint32_t argv[1] = {1};
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    OA_CHECK(rig.parse_calls == 0);
    argc = 1;
    argv[0] = 0;
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    units[1].flags = k_alive;
    argv[0] = 1;
    units[1].flags = 0;
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    units[1].flags = k_alive | 0x1000u;
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    units[1].flags = k_alive;
    rig.null_seat = true;
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    rig.null_seat = false;
    rig.seat = &game.players[0];
    occupy(game.players[0], 3, 0, 0);
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    OA_CHECK(rig.parse_calls == 0);
    game.players[0].status = 1;
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    OA_CHECK(rig.parse_calls == 1);
    OA_CHECK(std::strcmp(rig.order_text, "XYZ") == 0);
    const int16_t build[] = {7};
    const std::span<const int16_t> lists[] = {build};
    rig.hooks.build_lists = lists;
    rig.def.build_list_a = 1;
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    OA_CHECK(rig.parse_calls == 2);
    const char* stop{};
    rig.hooks.order_text = nullptr;
    rig.hooks.missing_command = &stop;
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    OA_CHECK(stop && std::strcmp(stop, "sim_parse_order_text") == 0);
    OA_CHECK(rig.parse_calls == 2);
}

void check_attack_and_values() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    MapScript map{};
    KingdomsUnit units[3]{};
    units[1].flags = k_alive;
    units[2].flags = k_alive;
    rig.seat = &game.players[0];
    occupy(game.players[0], 1, 0, 0);
    rig.script_byte = 9;
    int32_t argc = 2;
    uint32_t argv[2] = {1, 2};
    words(rig, "Attack");
    argc = 1;
    OA_CHECK(run_command(rig, map, game, units, "Attack", argc, argv) == 0);
    argc = 2;
    argv[1] = 0;
    OA_CHECK(run_command(rig, map, game, units, "Attack", argc, argv) == 0);
    argv[1] = 2;
    units[2].flags = 0;
    OA_CHECK(run_command(rig, map, game, units, "Attack", argc, argv) == 0);
    OA_CHECK(rig.choose_calls == 0);
    units[2].flags = k_alive;
    OA_CHECK(run_command(rig, map, game, units, "Attack", argc, argv) == 0);
    OA_CHECK(rig.choose_calls == 1);
    OA_CHECK(rig.issue_calls == 1);

    rig.script_byte = 0;
    rig.issue_calls = 0;
    OA_CHECK(run_command(rig, map, game, units, "Attack", argc, argv) == 0);
    OA_CHECK(rig.issue_calls == 0);

    units[1].flags = k_alive | 0x1000u;
    rig.choose_calls = 0;
    OA_CHECK(run_command(rig, map, game, units, "Attack", argc, argv) == 0);
    OA_CHECK(rig.choose_calls == 0);
    units[1].flags = k_alive;
    units[2].flags = k_alive | 0x1000u;
    OA_CHECK(run_command(rig, map, game, units, "Attack", argc, argv) == 0);
    OA_CHECK(rig.choose_calls == 0);
    units[2].flags = k_alive;
    game.players[0].status = 3;
    OA_CHECK(run_command(rig, map, game, units, "Attack", argc, argv) == 0);
    OA_CHECK(rig.choose_calls == 0);

    words(rig, "WriteValue", "Gold");
    argc = 1;
    argv[0] = 40;
    OA_CHECK(run_command(rig, map, game, units, "WriteValue", argc, argv) == 0);
    OA_CHECK(rig.open_mode == 0);
    OA_CHECK(std::strcmp(rig.open_name, "Mission Scripts") == 0);
    OA_CHECK(std::strcmp(rig.transfer_token, "Gold") == 0);
    OA_CHECK(rig.transfer_slot == argv);
    OA_CHECK(rig.transfer_extra == 0);
    OA_CHECK(rig.close_calls == 1);

    words(rig, "ReadValue", "Gold");
    rig.store_through_slot = true;
    rig.stored_bits = 0x12345678;
    argc = 1;
    argv[0] = 40;
    OA_CHECK(run_command(rig, map, game, units, "ReadValue", argc, argv) == 0x12345678u);
    OA_CHECK(rig.open_mode == 1);
    OA_CHECK(rig.transfer_extra == 40);
    OA_CHECK(std::strcmp(rig.transfer_token, "Gold") == 0);
    OA_CHECK(rig.transfer_slot == &argc && rig.close_calls == 2 && rig.transfer_calls == 2);
    OA_CHECK(argc == 0x12345678);
    argc = 0;
    OA_CHECK(run_command(rig, map, game, units, "ReadValue Gold", argc, nullptr) == 0x12345678u);
    OA_CHECK(rig.transfer_extra == 0);
}

void check_trigger_commands() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    MapScript map{};
    KingdomsUnit units[3]{};
    map.trigger_count = 16;
    int32_t argc = 5;
    uint32_t argv[5] = {0, 1, 2, 3, 4};
    words(rig, "SetTrigger");
    OA_CHECK(run_command(rig, map, game, units, "SetTrigger", argc, argv) == 0);
    OA_CHECK(map.trigger_filled[0] == 0);

    map.trigger_count = 0;
    map.trigger_filled[2] = 1;
    argv[0] = 2;
    OA_CHECK(run_command(rig, map, game, units, "SetTrigger", argc, argv) == 0);
    OA_CHECK(map.trigger_count == 0);

    map.triggers[1].far_x = 17476;
    map.triggers[1].far_z = 13107;
    argc = 4;
    argv[0] = 1;
    argv[1] = 3;
    argv[2] = static_cast<uint32_t>(int32_t{-2});
    argv[3] = 0x19;
    OA_CHECK(run_command(rig, map, game, units, "SetTrigger", argc, argv) == 1);
    OA_CHECK(map.triggers[1].origin_x == 3);
    OA_CHECK(map.triggers[1].origin_z == -2);
    OA_CHECK(map.triggers[1].far_x == 17476);
    OA_CHECK(map.triggers[1].far_z == 13107);
    OA_CHECK(map.triggers[1].radius == 0x19);
    OA_CHECK(map.trigger_count == 1);

    map.triggers[0].radius = 99;
    argc = 5;
    argv[0] = 0;
    argv[1] = 1;
    argv[2] = 2;
    argv[3] = 4;
    argv[4] = 0xfffe;
    OA_CHECK(run_command(rig, map, game, units, "SetTrigger", argc, argv) == 0);
    OA_CHECK(map.triggers[0].origin_x == 1);
    OA_CHECK(map.triggers[0].origin_z == 2);
    OA_CHECK(map.triggers[0].far_x == 4);
    OA_CHECK(map.triggers[0].far_z == -2);
    OA_CHECK(map.triggers[0].radius == 0);
    OA_CHECK(map.trigger_filled[0] == 1);
    OA_CHECK(map.trigger_count == 2);

    map.trigger_filled[3] = 1;
    map.trigger_count = 4;
    units[0].flags = 0;
    units[0].trigger_bits = 1u << 3;
    units[1].flags = k_alive;
    units[1].trigger_bits = 1u << 3;
    units[2].flags = k_alive;
    units[2].trigger_bits = 1u << 1;
    words(rig, "RemoveTrigger");
    argc = 1;
    argv[0] = 3;
    OA_CHECK(run_command(rig, map, game, units, "RemoveTrigger", argc, argv) == 0);
    OA_CHECK(map.trigger_filled[3] == 0);
    OA_CHECK(map.trigger_count == 3);
    OA_CHECK(units[0].trigger_bits == (1u << 3));
    OA_CHECK(units[1].trigger_bits == 0);
    OA_CHECK(units[2].trigger_bits == (1u << 1));

    argv[0] = 3;
    OA_CHECK(run_command(rig, map, game, units, "RemoveTrigger", argc, argv) == 0);
    OA_CHECK(map.trigger_count == 3);
    argv[0] = 0;
    OA_CHECK(run_command(rig, map, game, units, "RemoveTrigger", argc, argv) == 0);
    OA_CHECK(map.trigger_filled[0] == 0 && map.trigger_count == 2);
}

void check_type_capture_shake() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    MapScript map{};
    KingdomsUnit units[2]{};
    int32_t argc = 1;
    uint32_t argv[2] = {0, 0};
    words(rig, "GetUtype", "Knight");
    rig.type_value = 0x10001;
    OA_CHECK(run_command(rig, map, game, units, "GetUtype", argc, argv) == 1);
    rig.type_value = 0x10000;
    OA_CHECK(run_command(rig, map, game, units, "GetUtype", argc, argv) == 0);
    rig.type_value = 0xffff;
    OA_CHECK(run_command(rig, map, game, units, "GetUtype", argc, argv) == 0xffff);
    OA_CHECK(std::strcmp(rig.type_name, "Knight") == 0);
    words(rig, "GetUtype");
    rig.type_value = 0;
    OA_CHECK(run_command(rig, map, game, units, "GetUtype", argc, argv) == 0);
    OA_CHECK(std::strcmp(rig.type_name, "") == 0);

    units[1].flags = k_alive;
    words(rig, "Capture");
    argc = 2;
    argv[0] = 1;
    argv[0] = 0;
    OA_CHECK(run_command(rig, map, game, units, "Capture", argc, argv) == 0);
    argv[0] = 1;
    units[1].flags = 0;
    OA_CHECK(run_command(rig, map, game, units, "Capture", argc, argv) == 0);
    units[1].flags = k_alive;
    OA_CHECK(run_command(rig, map, game, units, "Capture", argc, argv) == 0);
    occupy(game.players[10], 1, 0, 0);
    rig.convert_result = 0x1234abcdu;
    argv[1] = 10;
    OA_CHECK(run_command(rig, map, game, units, "Capture", argc, argv) == 0);
    OA_CHECK(rig.convert_calls == 0);
    argv[1] = 5;
    occupy(game.players[5], 3, 0, 0);
    game.players[5].unit_limit = 0;
    game.players[5].units_built = 1;
    OA_CHECK(run_command(rig, map, game, units, "Capture", argc, argv) == 0);
    game.players[5].units_built = 0;
    rig.info[5].flags_hi = 1;
    OA_CHECK(run_command(rig, map, game, units, "Capture", argc, argv) == 0);
    OA_CHECK(rig.convert_calls == 0);
    rig.info[5].flags_hi = 0;
    rig.convert_result = 0x1234abcdu;
    OA_CHECK(run_command(rig, map, game, units, "Capture", argc, argv) == 0xabcdu);
    OA_CHECK(rig.convert_calls == 1);
    OA_CHECK(rig.convert_zero == 0);

    words(rig, "ScreenShake");
    for (const auto& c : shake_cases) {
        argc = static_cast<int32_t>(c.argc);
        argv[0] = c.args_strength;
        argv[1] = c.args_duration;
        OA_CHECK(run_command(rig, map, game, units, "ScreenShake", argc, argv) == c.result);
        const auto& call = shake_calls[c.first_call];
        OA_CHECK(
            rig.blend_first == call.arguments[0].offset &&
            rig.blend_frames == call.arguments[1].offset
        );
    }
    const int32_t samples[][2] = {
        {1000, 30},
        {-1000, -30},
        {0, 0},
        {33, 0},
        {34, 1},
        {50, 1},
        {100000000, -1294967},
        {-100000000, 1294967},
        {-1, 0},
    };
    for (const auto& sample : samples) {
        argv[0] = 0x222;
        argv[1] = static_cast<uint32_t>(sample[0]);
        OA_CHECK(run_command(rig, map, game, units, "ScreenShake", argc, argv) == 0);
        OA_CHECK(rig.blend_first == 0x222);
        OA_CHECK(rig.blend_frames == sample[1]);
    }

    words(rig, "Dance");
    OA_CHECK(run_command(rig, map, game, units, "Dance", argc, argv) == 0);
    OA_CHECK(rig.kill_calls == 0);
}

void check_attributes() {
    for (const auto& c : mission_cases) {
        Rig observed;
        KingdomsGame& match = fresh(observed);
        MapScript script_state{};
        std::array<KingdomsUnit, 2> before{};
        before[1].flags = c.units_flags;
        before[1].mana_max = float_from(c.units_mana);
        observed.def.max_damage = c.definition_maximum;
        auto actual = before;
        int32_t count = static_cast<int32_t>(c.argc);
        uint32_t values[] = {c.args_id, c.args_percent};
        const bool health = std::strcmp(c.name, "SetAttribute HealthPercentage") == 0;
        words(observed, "SetAttribute", health ? "HealthPercentage" : "ManaPercentage");
        OA_CHECK(
            run_command(observed, script_state, match, actual, c.name, count, values) == c.result
        );
        check_changes(before, actual, c, mission_changes);
    }
    Rig rig;
    KingdomsGame& game = fresh(rig);
    MapScript map{};
    KingdomsUnit units[2]{};
    units[1].flags = k_alive | 0x1000u;
    units[1].health = 0;
    rig.def.max_damage = 300;
    int32_t argc = 2;
    uint32_t argv[2] = {1, 50};
    words(rig, "SetAttribute", "HealthPercentage");
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(units[1].health == 150);
    argv[0] = 0;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute HealthPercentage", argc, argv) == 0);
    argv[0] = 1;

    rig.prepared_count = 3;
    rig.prepared[2] = "more";
    units[1].health = 77;
    OA_CHECK(
        run_command(rig, map, game, units, "SetAttribute HealthPercentage more", argc, argv) == 0
    );
    OA_CHECK(units[1].health == 77);
    words(rig, "SetAttribute", "HealthPercentage");
    // Keep a live sentinel just past the match range.
    OA_CHECK(
        run_command(
            rig, map, game, std::span{units}.first(1), "SetAttribute HealthPercentage", argc, argv
        ) == 0
    );
    OA_CHECK(units[1].health == 77);
    rig.def.max_damage = 60000;
    argv[1] = 50000;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute HealthPercentage", argc, argv) == 0);
    OA_CHECK(static_cast<uint16_t>(units[1].health) == 0xc380);
    rig.def.max_damage = 0x10000;
    argv[1] = 0x10000;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(units[1].health == 0);

    words(rig, "SetAttribute", "healthpercentage");
    rig.prepared_count = 1;
    units[1].health = 7;
    argv[1] = 50;
    rig.def.max_damage = 300;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(units[1].health == 7);

    words(rig, "SetAttribute", "ManaPercentage");
    units[1].mana_max = 200.0f;
    units[1].mana_current = 1.0f;
    argv[1] = 50;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(float_bits(units[1].mana_current) == 0x42c80000u);

    units[1].mana_max = 50.0f;
    argv[1] = 200;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(units[1].mana_current == 50.0f);

    units[1].mana_max = float_from(0x7fc00000u);
    units[1].mana_current = 3.0f;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(float_bits(units[1].mana_current) == 0x7fc00000u);

    words(rig, "SetAttribute", "AttackPercentage");
    argv[1] = 80;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(float_bits(units[1].attack_scale) == 0x3f4cccccu);
    argv[1] = 100;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(float_bits(units[1].attack_scale) == 0x3f800000u);

    words(rig, "SetAttribute", "ArmorPercentage");
    argv[1] = static_cast<uint32_t>(int32_t{-50});
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(float_bits(units[1].armor_scale) == 0xbf000000u);

    words(rig, "SetAttribute", "SpeedPercentage");
    units[1].health = 4;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(units[1].health == 4);

    units[1].flags = 0;
    words(rig, "SetAttribute", "HealthPercentage");
    argc = 2;
    argv[1] = 50;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(units[1].health == 4);

    argc = 1;
    units[1].flags = k_alive;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(units[1].health == 4);
}

// clang-format off
enum MissionValueBuffer : int8_t { mission_value_game, mission_value_units, mission_value_settings, mission_value_info, mission_value_root, mission_value_mission };

struct MissionValueCase {
    const char* name{};
    int32_t selector{};
    uint32_t first{};
    uint16_t game_limit{};
    uint32_t game_word{};
    oa::test::Ref game_info{};
    int16_t game_per_seat{};
    uint32_t game_alive{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    oa::test::Ref game_mission{};
    int32_t game_width{};
    int32_t game_height{};
    uint32_t game_tick{};
    uint16_t units_kind{};
    int16_t units_x{};
    int16_t units_z{};
    uint8_t units_seat{};
    uint32_t units_flags{};
    uint8_t settings_los{};
    uint8_t settings_mapping{};
    uint8_t info_side{};
    oa::test::Ref root_settings{};
    oa::test::Ref match{};
    oa::test::Ref owner{};
    uint32_t result{};
    /// Index into mission_value_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MissionValueCalled : uint8_t { mission_value_calls_marker };
using MissionValueCall = oa::test::Call<MissionValueCalled, 3>;

inline const auto& mission_value_cases = reference_file.cases<MissionValueCase, 40>("mission_value");
inline const auto& mission_value_calls = reference_file.calls<MissionValueCalled, 3, 4>("mission_value");

// clang-format on

void check_mission_values() {
    struct Query {
        KingdomsPlayerInfo info{};
        std::span<const MissionValueCall> calls{};
    };

    for (const auto& c : mission_value_cases) {
        KingdomsGame game{};
        KingdomsMatchSettings settings{};
        KingdomsUnit units[2]{};
        game.sim_tick = c.game_tick;
        game.units_per_player = c.game_per_seat;
        game.alive_count = c.game_alive;
        game.map_tiles_x = c.game_width;
        game.map_tiles_y = c.game_height;
        game.players[1].unit_limit = c.game_limit;
        game.players[1].score = c.game_word;
        game.players[1].player_info = 1;
        settings.los_on = c.settings_los;
        settings.mapping_on = c.settings_mapping;
        units[1].type_index = c.units_kind;
        units[1].seat_byte = c.units_seat;
        units[1].cell[0] = c.units_x;
        units[1].cell[1] = c.units_z;
        units[1].flags = c.units_flags;
        Query query{};
        query.info.side = c.info_side;
        query.calls = std::span{mission_value_calls}.subspan(c.first_call, c.call_count);
        MapScriptHooks hooks{};
        hooks.context = &query;
        hooks.player_info = [](void* context,
                               const KingdomsPlayer& seat) -> const KingdomsPlayerInfo* {
            OA_CHECK(seat.player_info == 1);
            return &static_cast<Query*>(context)->info;
        };
        hooks.marker_point =
            [](void* context, const KingdomsGame&, CellPoint& point, int32_t index) {
                auto& calls = static_cast<Query*>(context)->calls;
                OA_CHECK(!calls.empty());
                if (calls.empty())
                    std::abort();
                const auto& call = calls.front();
                calls = calls.subspan(1);
                OA_CHECK(call.called == mission_value_calls_marker);
                OA_CHECK(call.arguments[2].offset == index);
                point = {static_cast<int32_t>(0xfeed0000u), 0, 0x12340000};
                return static_cast<int32_t>(call.result.offset);
            };
        OA_CHECK(
            script::cob_get_mission_value(
                game, settings, units, c.selector, static_cast<int32_t>(c.first), hooks
            ) == c.result
        );
        OA_CHECK(query.calls.empty());
    }
}

// clang-format off
enum MissionSetBuffer : int8_t { mission_set_game, mission_set_settings, mission_set_root, mission_set_lists };

struct MissionSetCase {
    const char* name{};
    int32_t selector{};
    int32_t value{};
    uint32_t game_word{};
    uint8_t game_send{};
    oa::test::Ref game_end{};
    uint8_t settings_los{};
    uint8_t settings_mapping{};
    oa::test::Ref root_settings{};
    uint32_t lists_enabled{};
    uint32_t lists_scripted{};
    uint32_t lists_win{};
    oa::test::Ref match{};
    oa::test::Ref owner{};
    /// Index into mission_set_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mission_set_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MissionSetCalled : uint8_t { mission_set_calls_refill };

inline const auto& mission_set_cases = reference_file.cases<MissionSetCase, 12>("mission_set");
inline const auto& mission_set_changes = reference_file.changes<37>("mission_set");
inline const auto& mission_set_calls = reference_file.calls<MissionSetCalled, 1, 4>("mission_set");

// clang-format on

void check_mission_writes() {
    for (const auto& c : mission_set_cases) {
        Rig rig;
        auto& game = fresh(rig);
        game.players[0].score = c.game_word;
        game.send_enable = c.game_send;
        game.mission_end = 1;
        KingdomsMatchSettings settings{};
        settings.los_on = c.settings_los;
        settings.mapping_on = c.settings_mapping;
        sim::scenario::mission_end::EndLists lists{};
        lists.enabled = c.lists_enabled;
        lists.scripted = c.lists_scripted;
        lists.win = c.lists_win;
        auto expected_game = game;
        auto expected_settings = settings;
        auto expected_lists = lists;
        for (const auto& change :
             std::span{mission_set_changes}.subspan(c.first_change, c.change_count)) {
            std::span<std::byte> bytes;
            switch (change.buffer) {
            case mission_set_game:
                bytes = std::as_writable_bytes(std::span{&expected_game, 1});
                break;
            case mission_set_settings:
                bytes = std::as_writable_bytes(std::span{&expected_settings, 1});
                break;
            case mission_set_lists:
                bytes = std::as_writable_bytes(std::span{&expected_lists, 1});
                break;
            default:
                std::abort();
            }
            bytes[change.offset] = std::byte{change.value};
        }

        rig.expected_los = expected_settings.los_on;
        rig.expected_mapping = expected_settings.mapping_on;
        KingdomsUnit units[2]{};
        rig.env.units = units;
        rig.env.unit_count = 2;
        rig.last_sight_unit = &units[1];
        script::cob_set_mission_value(game, settings, lists, c.selector, c.value, rig.hooks);
        OA_CHECK(std::memcmp(&game, &expected_game, sizeof game) == 0);
        OA_CHECK(std::memcmp(&settings, &expected_settings, sizeof settings) == 0);
        OA_CHECK(std::memcmp(&lists, &expected_lists, sizeof lists) == 0);
        OA_CHECK(rig.refresh_calls == static_cast<int>(c.call_count));
        for (const auto& call : std::span{mission_set_calls}.subspan(c.first_call, c.call_count))
            OA_CHECK(call.called == mission_set_calls_refill && call.argument_count == 0);
    }
}

void check_map_script_bodies() {
    check_mission_writes();
    check_mission_values();
    check_stored_triggers();
    check_trigger_geometry();
    check_trigger_bytes();
    check_create_and_prepare();
    check_script_io();
    check_destroyed_and_start();
    check_one_start();
    check_current_player_info();
    check_match_kinds();
    check_multiplayer_view();
    check_scattered_start();
    check_open_local();
    check_skirmish_order();
    check_skirmish_shuffle();
    check_unit_created();
    check_cue();
    check_create_command();
    check_kill_and_mission();
    check_attack_and_values();
    check_trigger_commands();
    check_type_capture_shake();
    check_attributes();
    const auto end = oa::test::run_apart(child_missing_start);
    OA_CHECK(end.ending == oa::test::Ending::exited && end.code == 1);
    OA_CHECK(end.text == "Error: Could not find start position number 7 on the map!\n");
    oa::test::expect_not_implemented("player info", child_missing_player_info);
    oa::test::expect_not_implemented("build list", child_short_build_list);
    oa::test::expect_not_implemented("side index", child_side_index);
    oa::test::expect_not_implemented("local seat", child_local_seat);
    oa::test::expect_not_implemented("trigger list", child_trigger_list);
    oa::test::expect_not_implemented("unit definition", child_unit_definition);
}

} // namespace

void check_map_script() {
    check_map_script_bodies();
}
