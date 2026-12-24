// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "campaign_restore.hpp"
#include "campaign_save.hpp"
#include "saved_units.hpp"
#include "oa/kingdoms/sim/combat/hits.hpp"
#include "oa/data/mission_bind.hpp"
#include "oa/app/shell/script_save.hpp"
#include "oa/formats/cob.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/script/machine.hpp"
#include "oa/kingdoms/ui/ingame_menus/battle_menus.hpp"
#include "oa/sim/script_vm.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms;
namespace vm = oa::sim::script_vm;
namespace sb = oa::data::save_bank;
namespace scenario = sim::scenario;
namespace persist = data::persist;
using Mission = scenario::mission_state::Mission;

// clang-format off
// Reference cases, generated: set xmzzssgjzr, 3 cases. Do not edit by hand.
enum CampaignNameIfLoadedBuffer : int8_t { campaign_name_if_loaded_mission };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CampaignNameIfLoadedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CampaignNameIfLoadedCase {
    CampaignNameIfLoadedRef self{};
    uint8_t mission_name[8]{};
    CampaignNameIfLoadedRef result{};
};
inline constexpr CampaignNameIfLoadedCase campaign_name_if_loaded_cases[] = {
    {{campaign_name_if_loaded_mission, 0}, {0u, 65u, 0u, 0u, 0u, 0u, 0u, 0u}, {-1, 0}},
    {{campaign_name_if_loaded_mission, 0}, {65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {campaign_name_if_loaded_mission, 4}},
    {{campaign_name_if_loaded_mission, 0}, {68u, 97u, 114u, 105u, 101u, 110u, 0u, 0u}, {campaign_name_if_loaded_mission, 4}},
};
// End of reference cases xmzzssgjzr.
// Reference cases, generated: set hqggjgmqmk, 8 cases. Do not edit by hand.
enum SummaryBuffer : int8_t { summary_game, summary_mission, summary_owner, summary_settings, summary_info, summary_text, summary_path, summary_description, summary_id, summary_controller };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SummaryRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SummaryCase {
    const char* name{};
    SummaryRef path_ref{};
    SummaryRef description_ref{};
    SummaryRef id_ref{};
    SummaryRef game_date{};
    SummaryRef game_time{};
    SummaryRef game_mission{};
    SummaryRef game_player{};
    int16_t game_players{};
    int32_t game_mode{};
    uint8_t game_victory{};
    int32_t game_tick{};
    uint8_t game_status{};
    SummaryRef game_last_info{};
    uint8_t game_last_status{};
    int32_t mission_kind{};
    SummaryRef owner_settings{};
    int32_t settings_maxunits{};
    int32_t settings_death{};
    uint8_t settings_location{};
    uint8_t settings_sight{};
    uint8_t settings_mapping{};
    uint8_t info_side{};
    SummaryRef controller_table{};
    uint32_t controller_save{};
    SummaryRef active{};
    SummaryRef world{};
    SummaryRef options{};
    int32_t result{};
    /// Index into summary_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SummaryCase summary_cases[] = {
    {"between", {summary_path, 0}, {summary_description, 0}, {-1, 71}, {summary_text, 0}, {summary_text, 16}, {summary_mission, 0}, {summary_info, 0}, 4, 0, 4u, 910, 0u, {-1, 0}, 0u, 2, {summary_settings, 0}, 437, 13, 6u, 2u, 5u, 7u, {-1, 0}, 0u, {summary_controller, 0}, {summary_game, 0}, {summary_owner, 0}, 1, 0, 22},
    {"match", {summary_path, 0}, {summary_description, 0}, {-1, 72}, {summary_text, 0}, {summary_text, 16}, {summary_mission, 0}, {summary_info, 0}, 4, 3, 4u, 910, 1u, {-1, 0}, 0u, 2, {summary_settings, 0}, 437, 13, 6u, 2u, 5u, 7u, {-1, 12215824}, 0u, {summary_controller, 0}, {summary_game, 0}, {summary_owner, 0}, 1, 22, 40},
    {"chapter_between", {summary_path, 0}, {summary_description, 0}, {-1, 73}, {summary_text, 0}, {summary_text, 16}, {summary_mission, 0}, {summary_info, 0}, 3, 0, 0u, 720, 0u, {-1, 0}, 0u, 1, {summary_settings, 0}, 437, 13, 6u, 2u, 5u, 0u, {-1, 0}, 0u, {summary_controller, 0}, {summary_game, 0}, {summary_owner, 0}, 1, 62, 18},
    {"chapter_match", {summary_path, 0}, {summary_description, 0}, {-1, 74}, {summary_text, 0}, {summary_text, 16}, {summary_mission, 0}, {summary_info, 0}, 3, 3, 0u, 900, 1u, {-1, 0}, 0u, 1, {summary_settings, 0}, 437, 13, 6u, 2u, 5u, 0u, {-1, 12215824}, 0u, {summary_controller, 0}, {summary_game, 0}, {summary_owner, 0}, 1, 80, 32},
    {"plain", {summary_path, 0}, {-1, 0}, {-1, 75}, {summary_text, 0}, {summary_text, 16}, {summary_mission, 0}, {summary_info, 0}, 3, 3, 0u, 900, 1u, {-1, 0}, 0u, 1, {summary_settings, 0}, 437, 13, 6u, 2u, 5u, 0u, {-1, 14595344}, 0u, {summary_controller, 0}, {summary_game, 0}, {summary_owner, 0}, 1, 112, 30},
    {"scenario", {summary_path, 0}, {summary_description, 0}, {-1, 76}, {summary_text, 0}, {summary_text, 16}, {summary_mission, 0}, {summary_info, 0}, 4, 3, 4u, 910, 1u, {-1, 0}, 0u, 2, {summary_settings, 0}, 437, 13, 6u, 2u, 5u, 6u, {-1, 15399696}, 0u, {summary_controller, 0}, {summary_game, 0}, {summary_owner, 0}, 1, 142, 35},
    {"inactive", {summary_path, 0}, {summary_description, 0}, {-1, 77}, {summary_text, 0}, {summary_text, 16}, {summary_mission, 0}, {summary_info, 0}, 4, 3, 4u, 910, 0u, {-1, 0}, 0u, 2, {summary_settings, 0}, 437, 13, 6u, 2u, 5u, 7u, {-1, 12215824}, 0u, {summary_controller, 0}, {summary_game, 0}, {summary_owner, 0}, 1, 177, 38},
    {"last_seat", {summary_path, 0}, {summary_description, 0}, {-1, 78}, {summary_text, 0}, {summary_text, 16}, {summary_mission, 0}, {summary_info, 0}, 4, 3, 4u, 910, 0u, {summary_info, 0}, 1u, 2, {summary_settings, 0}, 437, 13, 6u, 2u, 5u, 7u, {-1, 12215824}, 0u, {summary_controller, 0}, {summary_game, 0}, {summary_owner, 0}, 1, 215, 40},
};
enum SummaryCalled : uint8_t { summary_calls_reset, summary_calls_account, summary_calls_number, summary_calls_text, summary_calls_advance, summary_calls_write, summary_calls_radar, summary_calls_map, summary_calls_image, summary_calls_seek, summary_calls_append, summary_calls_release, summary_calls_balance, summary_calls_controller, summary_calls_part0, summary_calls_part1, summary_calls_part2, summary_calls_part3, summary_calls_part4, summary_calls_part5, summary_calls_part6 };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SummaryCall {
    SummaryCalled called{};
    uint8_t argument_count{};
    SummaryRef arguments[5]{};
    SummaryRef result{};
};
inline constexpr SummaryCall summary_calls[] = {
    {summary_calls_reset, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_account, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 437}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 4}}, {-1, 1}},
    {summary_calls_advance, 1, {{summary_mission, 0}}, {-1, 0}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 2588}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 2588}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_game, 13976}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 4}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 2}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 13}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 6}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 5}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 2}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_description, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 71}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 910}}, {-1, 1}},
    {summary_calls_write, 5, {{-2, 0}, {summary_path, 0}, {-3, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {summary_calls_reset, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_account, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 437}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 4}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 2588}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 2588}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_game, 13976}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 4}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 2}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 13}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 6}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 5}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 2}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_description, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 72}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 910}}, {-1, 1}},
    {summary_calls_radar, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {summary_calls_map, 0, {}, {summary_game, 0}},
    {summary_calls_image, 3, {{summary_game, 0}, {-2, 0}, {-2, 0}}, {summary_text, 0}},
    {summary_calls_seek, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {summary_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {summary_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {summary_calls_append, 3, {{-2, 0}, {summary_text, 0}, {-1, 30}}, {-1, 0}},
    {summary_calls_release, 1, {{summary_text, 0}}, {-1, 0}},
    {summary_calls_part0, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part1, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part2, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part3, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part4, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part5, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part6, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {summary_calls_controller, 2, {{summary_controller, 0}, {-2, 0}}, {-1, 0}},
    {summary_calls_balance, 0, {}, {-1, 1}},
    {summary_calls_account, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {summary_calls_account, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {summary_calls_write, 5, {{-2, 0}, {summary_path, 0}, {-3, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {summary_calls_reset, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_account, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 437}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 4}}, {-1, 1}},
    {summary_calls_advance, 1, {{summary_mission, 0}}, {-1, 0}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 2588}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 2588}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_game, 12408}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 3}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_description, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 73}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 720}}, {-1, 1}},
    {summary_calls_write, 5, {{-2, 0}, {summary_path, 0}, {-3, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {summary_calls_reset, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_account, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 437}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 4}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 2588}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 2588}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_game, 12408}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 3}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_description, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 74}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 900}}, {-1, 1}},
    {summary_calls_radar, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {summary_calls_map, 0, {}, {summary_game, 0}},
    {summary_calls_image, 3, {{summary_game, 0}, {-2, 0}, {-2, 0}}, {summary_text, 0}},
    {summary_calls_seek, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {summary_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {summary_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {summary_calls_append, 3, {{-2, 0}, {summary_text, 0}, {-1, 30}}, {-1, 0}},
    {summary_calls_release, 1, {{summary_text, 0}}, {-1, 0}},
    {summary_calls_part0, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part1, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part2, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part3, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part4, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part5, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part6, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {summary_calls_controller, 2, {{summary_controller, 0}, {-2, 0}}, {-1, 0}},
    {summary_calls_balance, 0, {}, {-1, 0}},
    {summary_calls_write, 5, {{-2, 0}, {summary_path, 0}, {-3, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {summary_calls_reset, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_account, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 437}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 4}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 2588}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 2588}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_game, 12408}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 3}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 75}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 900}}, {-1, 1}},
    {summary_calls_radar, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {summary_calls_map, 0, {}, {summary_game, 0}},
    {summary_calls_image, 3, {{summary_game, 0}, {-2, 0}, {-2, 0}}, {summary_text, 0}},
    {summary_calls_seek, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {summary_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {summary_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {summary_calls_append, 3, {{-2, 0}, {summary_text, 0}, {-1, 30}}, {-1, 0}},
    {summary_calls_release, 1, {{summary_text, 0}}, {-1, 0}},
    {summary_calls_part0, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part1, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part2, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part3, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part4, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part5, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part6, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {summary_calls_balance, 0, {}, {-1, 0}},
    {summary_calls_write, 5, {{-2, 0}, {summary_path, 0}, {-3, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {summary_calls_reset, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_account, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 437}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 4}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 2588}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 2588}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_game, 13752}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 4}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 2}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 13}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 6}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 5}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 2}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_description, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 76}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 910}}, {-1, 1}},
    {summary_calls_radar, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {summary_calls_map, 0, {}, {summary_game, 0}},
    {summary_calls_image, 3, {{summary_game, 0}, {-2, 0}, {-2, 0}}, {summary_text, 0}},
    {summary_calls_seek, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {summary_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {summary_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {summary_calls_append, 3, {{-2, 0}, {summary_text, 0}, {-1, 30}}, {-1, 0}},
    {summary_calls_release, 1, {{summary_text, 0}}, {-1, 0}},
    {summary_calls_part0, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part1, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part2, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part3, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part4, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part5, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part6, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {summary_calls_balance, 0, {}, {-1, 0}},
    {summary_calls_write, 5, {{-2, 0}, {summary_path, 0}, {-3, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {summary_calls_reset, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_account, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 437}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 4}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 2588}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 2588}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_game, 13976}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 4}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 2}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 13}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 6}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 5}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 2}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_description, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 77}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 910}}, {-1, 1}},
    {summary_calls_radar, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {summary_calls_map, 0, {}, {summary_game, 0}},
    {summary_calls_image, 3, {{summary_game, 0}, {-2, 0}, {-2, 0}}, {summary_text, 0}},
    {summary_calls_seek, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {summary_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {summary_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {summary_calls_append, 3, {{-2, 0}, {summary_text, 0}, {-1, 30}}, {-1, 0}},
    {summary_calls_release, 1, {{summary_text, 0}}, {-1, 0}},
    {summary_calls_part0, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part1, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part2, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part3, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part4, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part5, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part6, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {summary_calls_controller, 2, {{summary_controller, 0}, {-2, 0}}, {-1, 0}},
    {summary_calls_balance, 0, {}, {-1, 1}},
    {summary_calls_account, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {summary_calls_write, 5, {{-2, 0}, {summary_path, 0}, {-3, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {summary_calls_reset, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_account, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 437}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 4}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 2588}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_mission, 2588}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_game, 13976}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 4}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 2}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 13}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 6}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 5}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 2}}, {-1, 1}},
    {summary_calls_text, 3, {{-2, 0}, {-3, 0}, {summary_description, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 78}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 910}}, {-1, 1}},
    {summary_calls_radar, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {summary_calls_map, 0, {}, {summary_game, 0}},
    {summary_calls_image, 3, {{summary_game, 0}, {-2, 0}, {-2, 0}}, {summary_text, 0}},
    {summary_calls_seek, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {summary_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {summary_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {summary_calls_append, 3, {{-2, 0}, {summary_text, 0}, {-1, 30}}, {-1, 0}},
    {summary_calls_release, 1, {{summary_text, 0}}, {-1, 0}},
    {summary_calls_part0, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part1, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part2, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part3, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part4, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part5, 1, {{-2, 0}}, {-1, 0}},
    {summary_calls_part6, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {summary_calls_controller, 2, {{summary_controller, 0}, {-2, 0}}, {-1, 0}},
    {summary_calls_balance, 0, {}, {-1, 1}},
    {summary_calls_account, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {summary_calls_account, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {summary_calls_number, 3, {{-2, 0}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {summary_calls_write, 5, {{-2, 0}, {summary_path, 0}, {-3, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
};
// End of reference cases hqggjgmqmk.
// clang-format on

void check_names() {
    for (const auto& sample : campaign_name_if_loaded_cases) {
        Mission mission{};
        std::memcpy(mission.campaign_name, sample.mission_name, sizeof sample.mission_name);
        const auto* name = oa::data::mission_bind::campaign_name_if_loaded(&mission);
        if (sample.result.buffer == campaign_name_if_loaded_mission)
            OA_CHECK(name == mission.campaign_name);
        else
            OA_CHECK(name == nullptr);
    }
}

struct Script {
    oa::formats::cob::CobProgram program{};
    std::optional<vm::Vm> running;

    void prepare(uint32_t token) {
        program.file_hash = token;
        program.header.static_variable_count = 1;
        program.entry_points = {0};
        program.code = {
            vm::opcode::push_constant,
            1000,
            vm::opcode::sleep,
            vm::opcode::push_constant,
            42,
            vm::opcode::pop_static,
            0,
            vm::opcode::push_constant,
            0,
            vm::opcode::return_
        };
    }

    void start(vm::Vm& machine) {
        OA_CHECK(machine.set_static(0, 73));
        for (int i = 0; i < 16; ++i)
            OA_CHECK(machine.start(0).ok());
        OA_CHECK(machine.tick(0).ok());
        OA_CHECK(machine.context(15).sleep_remaining > 0);
    }

    void write(sb::Bank& bank, uint32_t token) {
        prepare(token);
        running.emplace(
            vm::Program{program.code, program.entry_points, 1, 0},
            sim::script::machine::profile(30, {})
        );
        start(*running);
        OA_CHECK(
            oa::app::shell::write_script_state(
                bank, *running, program, {sim::script::machine::thread_count}
            )
        );
    }

    void resume_script(sb::Bank& bank) {
        OA_CHECK(sb::bank_blob_size(&bank) == 2636);
        vm::Vm resumed(
            vm::Program{program.code, program.entry_points, 1, 0},
            sim::script::machine::profile(30, {})
        );
        constexpr oa::sim::script_state::MachineLayout layout{16};
        // A wrong program or thread layout must leave the destination unchanged.
        ++program.file_hash;
        OA_CHECK(!oa::app::shell::read_script_state(bank, resumed, program, layout));
        OA_CHECK(!oa::app::shell::saved_script_fits(bank, resumed, program, layout));
        --program.file_hash;
        OA_CHECK(!oa::app::shell::read_script_state(bank, resumed, program, {8}));
        // Asking whether it fits restores nothing.
        OA_CHECK(oa::app::shell::saved_script_fits(bank, resumed, program, layout));
        OA_CHECK(resumed.static_value(0) == 0);
        OA_CHECK(oa::app::shell::read_script_state(bank, resumed, program, layout));
        compare(*running, resumed);
    }

    void compare(vm::Vm& live, vm::Vm& resumed) {
        OA_CHECK(resumed.static_value(0) == 73);
        OA_CHECK(resumed.context(15).sleep_remaining == live.context(15).sleep_remaining);
        for (int step = 0; step < 40; ++step) {
            OA_CHECK(live.tick(1).ok());
            OA_CHECK(resumed.tick(1).ok());
            const auto uninterrupted = live.export_state(program.file_hash);
            const auto loaded = resumed.export_state(program.file_hash);
            OA_CHECK(uninterrupted.ok() && loaded.ok());
            OA_CHECK(uninterrupted.state == loaded.state);
        }
        OA_CHECK(resumed.static_value(0) == 42);
    }
};

// Both early Darien saves have this unused third thread in MapScriptData.
void check_stopped_thread() {
    Script script;
    script.prepare(0x81bdc4c0);
    const auto& program = script.program;
    const auto profile = sim::script::machine::profile(30, {});
    vm::Vm machine(vm::Program{program.code, program.entry_points, 1, 0}, profile);
    auto saved = machine.export_state(program.file_hash);
    OA_CHECK(saved.ok());
    if (!saved.ok())
        return;
    auto& state = *saved.state;
    auto& third = state.contexts[2];
    third.execution_state = 0;
    third.program_counter = 3;
    third.stack_pointer = 268578820;
    OA_CHECK(!machine.import_state(state));
    OA_CHECK(machine.export_state(program.file_hash).state == saved.state);
    // The same pointer in a live context must still fail before changing the machine.
    third.execution_state = 0x01000000;
    state.active_context_count = 1;
    OA_CHECK(machine.import_state(state).has_value());
    OA_CHECK(machine.active_count() == 0);
    OA_CHECK(machine.context(2).stack_pointer == 268578820);
    for (int i = 0; i < 3; ++i)
        OA_CHECK(machine.start(0).ok());
    OA_CHECK(machine.context(2).stack_pointer == -1);
    OA_CHECK(machine.tick(0).ok());
    OA_CHECK(machine.context(2).sleep_remaining > 0);
}

/// A match pool with a worker followed by its carrier and the unit credited for it.
struct ChapterUnits {
    KingdomsUnit units[4]{};
    KingdomsUnitDef types[2]{};
    sim::script::UnitScriptSlot slots[4]{};
    sim::script::UnitScripts scripts{};
    sim::core::units::UnitEnv pool{};
    sim::movement::Motion motion{};
    sim::orders::OrderQueueEnv queue{};
    sim::orders::KingdomsOrder nodes[4]{};
    uint8_t occupied[4]{};
    sim::orders::OrderStore orders{nodes, occupied, 4};
    std::array<sim::ai::squads::SquadTable, 1> tables{};
    app::UnitSession session{pool, queue, tables, scripts};
    persist::UnitSaveHooks owners{app::unit_save_hooks(session)};
    unsigned placed{};
    int carried{};

    ChapterUnits(KingdomsGame& game, oa::formats::cob::CobProgram& image) {
        game.unit_array_begin = 1;
        game.unit_array_end = 937;
        game.players[0].squads = 1;
        std::memcpy(types[1].unitname, "Scout", 6);
        types[1].script = 1;
        scripts.slots = slots;
        scripts.images = {&image, 1};
        scripts.definitions = types;
        pool.game = &game;
        pool.units = units;
        pool.unit_count = 4;
        pool.defs = types;
        pool.def_count = 2;
        pool.motion.blocks = &motion;
        pool.motion.capacity = 1;
        pool.calls.context = this;
        queue.game = &game;
        queue.units = units;
        queue.unit_count = 4;
        queue.unit_defs = types;
        queue.orders = &orders;
        queue.hooks.context = this;
        queue.hooks.script_name = [](void*, uint8_t kind) { return kind == 3 ? "Patrol" : "Move"; };
        queue.hooks.kind_for_name = [](void*, const char* name) {
            return static_cast<uint8_t>(std::strcmp(name, "Patrol") == 0 ? 3 : 2);
        };
        queue.hooks.saved_unit = [](void* owner, uint32_t word, sb::Bank& bank) {
            auto& state = *static_cast<ChapterUnits*>(owner);
            return app::sim_eval_unit_expr(state.session, static_cast<uint16_t>(word), bank);
        };
        session.type = [](void*, const char* name) -> uint16_t {
            OA_CHECK(std::strcmp(name, "Scout") == 0);
            return 1;
        };
        session.place = [](sim::core::units::UnitEnv& env,
                           uint32_t seat,
                           uint32_t type,
                           int32_t,
                           int32_t,
                           int32_t,
                           int32_t,
                           uint32_t,
                           uint32_t slot,
                           int32_t,
                           int32_t) {
            auto& state = *static_cast<ChapterUnits*>(env.calls.context);
            ++state.placed;
            OA_CHECK(seat == 0 && type == 1);
            return &state.create(slot);
        };
        pool.calls.assign_squad = [](void*, KingdomsUnit& actor, int32_t index) {
            actor.squad_index = static_cast<uint32_t>(index);
        };
        pool.calls.send_carry_link =
            [](void* owner, KingdomsUnit& child, int32_t parent, int32_t piece, int32_t, int32_t) {
                auto& state = *static_cast<ChapterUnits*>(owner);
                OA_CHECK(child.slot_index == 1 && parent == 625 && piece == -2);
                OA_CHECK((state.units[2].flags & OA_KINGDOMS_UNIT_ALIVE) == 0x01000000u);
                child.carrier = static_cast<oa_ref32>(parent);
                ++state.carried;
            };
    }

    KingdomsUnit& create(uint32_t slot) {
        auto& actor = units[slot];
        actor.slot_index = static_cast<uint16_t>(slot);
        actor.flags = 0x01000000u;
        actor.seat = 1;
        actor.def = 1;
        if (slot == 1) {
            actor.motion = 1;
            actor.script = 2;
            const auto& image = scripts.images[0];
            slots[1].owner.emplace(
                "Scout",
                vm::Vm(
                    vm::Program{image.code, image.entry_points, 1, 0},
                    sim::script::machine::profile(30, {})
                )
            );
        }
        return actor;
    }

    void prepare(Script& program) {
        program.prepare(818);
        auto& actor = create(1);
        create(2);
        create(3);
        program.start(slots[1].owner->machine);
        actor.carrier = 625;
        actor.credit_unit = 4;
        actor.attach_piece = -2;
        actor.health = 247;
        actor.mana_current = 9.25f;
        actor.squad_index = 2;
        sim::combat::WeaponTarget target{};
        target.unit_or_x = -37;
        target.marker_or_z = 0x8000;
        std::memcpy(actor.weapons[2].block_after_weapon, &target, sizeof target);
        motion.along = -1234;
        motion.due = 941;
        for (int i = 0; i < 8; ++i)
            tables[0][2].values[i] = 11 + i;
        tables[0][2].formation = 1;
        actor.node_list = 1;
        actor.flagged_node_list = 3;
        for (unsigned i = 1; i <= 3; ++i) {
            auto& node = sim::orders::order_store_take(queue);
            node.bound = 313;
            node.kind = i == 3 ? 3 : 2;
            node.pos_x = static_cast<int32_t>(300 * i);
        }
        nodes[1].next = 2;
        nodes[1].target = 937;
        nodes[3].marks = 0x20000;
    }
};

struct Save {
    KingdomsGame game{};
    KingdomsMatchSettings settings{};
    Mission mission{};
    KingdomsPlayerInfo info{};
    KingdomsPlayerPool pool{};
    scenario::ActiveMapScript active{};
    std::vector<uint8_t> file;
    std::span<const SummaryCall> calls;
    int advances{};
    int captures{};
    int conditions{};
    int scripts{};
    Script map_script;
    Script unit_script;
    std::unique_ptr<ChapterUnits> original;
    ChapterUnits* restored{};
    int ends_read{};
    int feature_opens{};
    int feature_closes{};

    void read_chapter(sb::Bank& bank, const persist::PlayerScoreHooks& scores) {
        auto destination = std::make_unique<KingdomsGame>();
        destination->map_tiles_x = 2;
        destination->map_tiles_y = 1;
        destination->sight_grid = 41;
        std::array<sim::map::MapPlot, 2> plots{};
        std::array<uint8_t, 1> packed{}, grid{};
        sim::features::FeatureObjects objects{*destination, plots};
        uint32_t random{};
        uint8_t progress{};
        sim::features::FeatureEvents events{objects, random};
        sim::features::FeatureTable table{*destination, {}, this};
        sim::features::FeatureRestore definitions{
            table,
            progress,
            {},
            {},
            {},
            {},
            [](void* context) { ++static_cast<Save*>(context)->feature_opens; },
            [](void* context) { ++static_cast<Save*>(context)->feature_closes; }
        };
        sim::map::ViewShiftHooks camera{};
        camera.place_view = [](void*, KingdomsGame& world, int32_t x, int32_t z, int32_t) {
            world.view_x = x;
            world.view_y = z;
        };
        auto loaded = std::make_unique<ChapterUnits>(*destination, unit_script.program);
        restored = loaded.get();
        OA_CHECK(sb::bank_open_account(&bank, "Units"));
        OA_CHECK(sb::bank_get_int(&bank, "Version", 0) == 44);
        OA_CHECK(sb::bank_get_int(&bank, "Number of Units", 0) == 3);
        OA_CHECK(sb::bank_open_blob_id(&bank, 0));
        persist::SavedUnit stored{};
        OA_CHECK(sb::bank_blob_read(&bank, &stored, sizeof stored) == 235);
        OA_CHECK(std::memcmp(stored.unitname, "Scout", 6) == 0);
        OA_CHECK(oa::base::bytes::load_le16(stored.health) == 247);
        OA_CHECK(oa::base::bytes::load_le32(stored.squad_values[7]) == 18);
        OA_CHECK(oa::base::bytes::load_le32(stored.weapons[2].reload_state) == 0x8000ffdbu);
        OA_CHECK(oa::base::bytes::load_le16(stored.carrier) == 2);
        OA_CHECK(oa::base::bytes::load_le16(stored.credit_unit) == 3);
        scenario::mission_end::EndState end{};
        end.lists.victory_count = 1;
        end.lists.victory[0] = 17;
        scenario::mission_end::EndHooks hooks{};
        hooks.context = this;
        hooks.load = [](void* context, oa_ref32 id, sb::Bank&) {
            auto& save = *static_cast<Save*>(context);
            OA_CHECK(save.restored->placed == 3 && save.feature_closes == 1 && id == 17);
            ++save.ends_read;
        };
        KingdomsMatchSettings rules{};
        pool = {};
        app::SessionRestore load{
            events,
            definitions,
            packed,
            {41, grid},
            end,
            mission.header,
            hooks,
            scores,
            camera,
            loaded->owners,
            rules
        };
        OA_CHECK(app::campaign_load_session_state(bank, load) == 1);
        OA_CHECK(rules.unit_modulus == 437);
        OA_CHECK(destination->sim_tick == 900 && destination->players[0].score == 126);
        OA_CHECK(pool.level == 15.5f);
        OA_CHECK(destination->view_x == 108 && destination->view_y == 209);
        OA_CHECK(grid[0] == 0x87 && plots[0].metal == 5 && plots[1].metal == 9);
        OA_CHECK(feature_opens == 1 && feature_closes == 1);
        OA_CHECK(loaded->placed == 3 && loaded->carried == 1 && ends_read == 1);
        auto& actor = loaded->units[1];
        OA_CHECK(actor.health == 247 && actor.mana_current == 9.25f);
        OA_CHECK(actor.carrier == 625 && actor.credit_unit == 4);
        OA_CHECK(loaded->motion.along == -1234 && loaded->motion.due == 941);
        OA_CHECK(loaded->tables[0][2].values[7] == 18);
        OA_CHECK(loaded->tables[0][2].occupied == 1);
        auto target = sim::combat::read_target(actor.weapons[2]);
        OA_CHECK(target.unit_or_x == -37 && target.marker_or_z == 0x8000);
        OA_CHECK(actor.node_list == 1 && actor.flagged_node_list == 3);
        OA_CHECK(loaded->nodes[1].next == 2 && loaded->nodes[2].next == 0);
        OA_CHECK(loaded->nodes[1].target == 937 && loaded->units[3].callback_list == 1);
        OA_CHECK(loaded->nodes[2].pos_x == 600 && loaded->nodes[3].kind == 3);
        OA_CHECK(loaded->slots[1].owner.has_value());
        if (loaded->slots[1].owner)
            unit_script.compare(original->slots[1].owner->machine, loaded->slots[1].owner->machine);
        restored = nullptr;
    }

    int occurrences(SummaryCalled called) const {
        return static_cast<int>(
            std::count_if(calls.begin(), calls.end(), [called](const SummaryCall& call) {
                return call.called == called;
            })
        );
    }

    static bool write(void* context, const char* path, const uint8_t* bytes, size_t size) {
        auto& save = *static_cast<Save*>(context);
        OA_CHECK(save.file.empty());
        OA_CHECK(std::string_view(path) == "SavedGames\\Walk\\chapter.tak");
        save.file.assign(bytes, bytes + size);
        return true;
    }

    static bool read(void* context, const char* path, sb::ByteImage* out) {
        const auto& bytes = static_cast<Save*>(context)->file;
        OA_CHECK(std::string_view(path) == "SavedGames\\Walk\\chapter.tak");
        return sb::byte_image_assign(out, bytes.data(), static_cast<uint32_t>(bytes.size()));
    }

    void check_catalogue() {
        constexpr char name[] = "chapter.tak";
        std::array<uint8_t, 256> bytes{};
        std::memcpy(bytes.data() + 1, name, sizeof name);
        persist::SavedMissionText text{1, bytes, 1 + sizeof name};
        KingdomsStringObject file_name{};
        file_name.characters = 2;
        file_name.length = sizeof name - 1;
        file_name.capacity = sizeof name - 1;
        persist::SavedMissionRecord row{};
        persist::MissionSummaryHooks hooks{};
        hooks.context = this;
        hooks.open_summary = [](void* context, const char* path) {
            return ui::ingame_menus::ui_read_saved_game_header(path, {context, read});
        };
        persist::save_read_campaign_mission(row, text, file_name, "Walk", hooks);
        const auto value = [&](KingdomsStringObject field) -> std::string_view {
            const auto offset = field.characters - text.first;
            if (offset >= text.used || field.length >= text.used - offset)
                return {};
            return {reinterpret_cast<const char*>(bytes.data() + offset), field.length};
        };
        OA_CHECK(value(row.filename) == name);
        OA_CHECK(value(row.campaign) == "Book");
        OA_CHECK(value(row.mission) == (advances ? "Next" : "Map"));
    }

    static std::unique_ptr<uint8_t[]>
    capture(void* context, ui::hud::Radar&, uint32_t& width, uint32_t& height) {
        ++static_cast<Save*>(context)->captures;
        width = 5;
        height = 3;
        auto pixels = std::make_unique<uint8_t[]>(30);
        for (uint8_t i = 0; i < 30; ++i)
            pixels[i] = i;
        return pixels;
    }

    static void advance(void* context, Mission& selected) {
        ++static_cast<Save*>(context)->advances;
        std::memcpy(selected.campaign_name, "Other", 6);
        std::memcpy(selected.mission_name, "Next", 5);
    }

    void check_bank(const SummaryCase& sample, const persist::PlayerScoreHooks& scores) {
        check_catalogue();
        OA_CHECK(std::string_view(persist::savegame_description) == "Kingdoms Saved Game v1");
        auto saved =
            persist::save_open_kingdoms_saved_game("SavedGames\\Walk\\chapter.tak", {this, read});
        OA_CHECK(saved != nullptr);
        if (!saved)
            return;
        auto& bank = *saved;
        OA_CHECK(sb::bank_open_account(&bank, "Summary"));
        const auto& account = bank.accounts->items[0];
        OA_CHECK(std::string_view(account.name) == "Summary");
        // The bank packs each field type in a separate run, preserving order within it.
        const auto stop = std::find_if(calls.begin(), calls.end(), [](const SummaryCall& call) {
            return call.called == summary_calls_radar;
        });
        const auto numbers =
            static_cast<int32_t>(std::count_if(calls.begin(), stop, [](const SummaryCall& call) {
                return call.called == summary_calls_number;
            }));
        int32_t integer = 0, string = numbers;
        int32_t radar_bytes = 0;
        bool summary = true;
        for (const auto& call : calls) {
            if (call.called == summary_calls_append)
                radar_bytes += static_cast<int32_t>(call.arguments[2].offset);
            if (call.called == summary_calls_radar)
                summary = false;
            if (!summary ||
                (call.called != summary_calls_number && call.called != summary_calls_text))
                continue;
            const auto field = call.called == summary_calls_number ? integer++ : string++;
            OA_CHECK(field < account.field_count);
            if (field >= account.field_count)
                break;
            const auto& value = account.fields[field];
            if (call.called == summary_calls_number) {
                OA_CHECK(value.type == sb::BankFieldType::integer);
                OA_CHECK(value.integer == call.arguments[2].offset);
            } else {
                OA_CHECK(value.type == sb::BankFieldType::text);
            }
        }
        OA_CHECK(integer == numbers && string == account.field_count);
        const auto text = [&](const char* key) {
            return std::string_view(sb::bank_get_text(&bank, key, ""));
        };
        const auto number = [&](const char* key) { return sb::bank_get_int(&bank, key, -1); };
        OA_CHECK(number("BUILD DATE: Day") == 0);
        OA_CHECK(number("BUILD TIME: Time") == 0);
        OA_CHECK(number("maxunits") == 437);
        OA_CHECK(text("Campaign") == "Book");
        const auto* mission_name = advances ? "Next" : "Map";
        OA_CHECK(text("Mission") == mission_name && text("Map") == mission_name);
        OA_CHECK(text("Side") == "Side name");
        OA_CHECK(number("Players") == sample.game_players);
        OA_CHECK(number("Gametype") == sample.mission_kind);
        OA_CHECK(number("CommanderDeath") == (sample.mission_kind == 2 ? 13 : -1));
        OA_CHECK(number("Location") == (sample.mission_kind == 2 ? 6 : -1));
        OA_CHECK(number("Mapping") == (sample.mission_kind == 2 ? 5 : -1));
        OA_CHECK(number("LineOfSight") == (sample.mission_kind == 2 ? 2 : -1));
        OA_CHECK(number("BetweenMissions") == (advances ? 1 : -1));
        OA_CHECK(number("Victory") == (advances ? (sample.game_victory ? 1 : 0) : -1));
        OA_CHECK(text("Description") == (sample.description_ref.buffer < 0 ? "" : "Saved"));
        OA_CHECK(number("Game ID") == sample.id_ref.offset);
        OA_CHECK(number("Game Time") == sample.game_tick);
        if (captures) {
            OA_CHECK(sb::bank_open_blob_name(&bank, "Radar Image"));
            OA_CHECK(sb::bank_blob_size(&bank) == radar_bytes);
            std::array<uint8_t, 38> image{};
            OA_CHECK(sb::bank_blob_read(&bank, image.data(), 38) == 38);
            OA_CHECK(image[0] == 5 && image[4] == 3);
            for (uint8_t i = 0; i < 30; ++i)
                OA_CHECK(image[8 + i] == i);
            for (const char* key : {"Camera", "Players", "Mapping", "Features", "PlayerFeatures"})
                OA_CHECK(sb::bank_open_account(&bank, key));
            if (original)
                read_chapter(bank, scores);
            else
                OA_CHECK(!sb::bank_open_account(&bank, "Units"));
            OA_CHECK(sb::bank_open_account(&bank, "Trigger0") == (scripts == 1));
            if (scripts)
                OA_CHECK(number("PosX") == 23);
            OA_CHECK(sb::bank_open_account(&bank, "MapScript") == (scripts == 1));
            if (scripts) {
                scenario::map_script::MapScriptHolder loaded_script{};
                scenario::map_script::MapScriptHooks reader{};
                reader.context = this;
                reader.load_pieces =
                    [](void* context, scenario::map_script::MapScript&, sb::Bank* source) {
                        static_cast<Save*>(context)->map_script.resume_script(*source);
                    };
                scenario::map_script::sim_load_map_script(loaded_script, &bank, reader);
                OA_CHECK(loaded_script.loaded == 1);
                OA_CHECK(loaded_script.script.trigger_count == 1);
                OA_CHECK(loaded_script.script.trigger_filled[0] == 1);
                OA_CHECK(loaded_script.script.triggers[0].origin_x == 23);
            }
            const bool balance =
                std::any_of(calls.begin(), calls.end(), [](const SummaryCall& call) {
                    return call.called == summary_calls_balance && call.result.offset != 0;
                });
            OA_CHECK(sb::bank_open_account(&bank, "UnitBalance") == balance);
            if (balance)
                OA_CHECK(number("V3Units") == 1);
            const bool creon = occurrences(summary_calls_account) == (balance ? 3 : 2);
            OA_CHECK(sb::bank_open_account(&bank, "CreonUnits") == creon);
            if (creon)
                OA_CHECK(number("CreonUnits") == 1);
        } else {
            OA_CHECK(bank.accounts->count == 1);
            OA_CHECK(account.blob_count == 0);
        }
    }

    void run(const SummaryCase& sample) {
        calls = std::span<const SummaryCall>(summary_calls)
                    .subspan(sample.first_call, sample.call_count);
        game.match_phase = sample.game_mode;
        game.link_flags = sample.game_victory;
        game.player_count = static_cast<uint16_t>(sample.game_players);
        game.sim_tick = static_cast<uint32_t>(sample.game_tick);
        game.build_date = 1;
        game.build_time = 2;
        game.players[0].status = sample.game_status;
        game.players[9].status = sample.game_last_status;
        info.side = sample.info_side;
        std::memcpy(game.sides[info.side].name, "Side name", 10);
        settings.unit_modulus = sample.settings_maxunits;
        settings.monarch_death = sample.settings_death;
        settings.mapping_on = sample.settings_mapping;
        settings.los_on = sample.settings_sight;
        settings.random_start_locations = sample.settings_location;
        mission.header.kind = sample.mission_kind;
        std::memcpy(mission.campaign_name, "Book", 5);
        std::memcpy(mission.mission_name, "Map", 4);
        game.map_tiles_x = 2;
        game.map_tiles_y = 1;
        game.sight_grid = 41;
        std::array<uint8_t, 1> grid{0x87};
        std::array<uint8_t, 1> packed{};
        std::array<sim::map::MapPlot, 2> plots{};
        for (auto& plot : plots)
            plot.feature = OA_KINGDOMS_NO_FEATURE;
        sim::features::FeatureObjects terrain{game, plots};
        std::array<KingdomsUnit, 2> units{};
        persist::UnitSaveHooks unit_hooks{};
        if (std::string_view(sample.name) == "chapter_match") {
            original = std::make_unique<ChapterUnits>(game, unit_script.program);
            game.view_x = 108;
            game.view_y = 209;
            game.players[0].score = 126;
            pool.level = 15.5f;
            plots[0].metal = 5;
            plots[1].metal = 9;
            original->prepare(unit_script);
        }
        persist::PlayerScoreHooks scores{};
        scores.context = this;
        scores.info = [](void* context, oa_ref32) -> KingdomsPlayerInfo& {
            return static_cast<Save*>(context)->info;
        };
        scores.pool = [](void* context, oa_ref32) -> KingdomsPlayerPool& {
            return static_cast<Save*>(context)->pool;
        };
        scores.mission_kind = [](void* context, oa_ref32) {
            return static_cast<Save*>(context)->mission.header.kind;
        };
        scores.team = [](void*, const KingdomsPlayer&) -> uint8_t { return 3; };
        scenario::mission_end::EndState end{};
        end.lists.victory_count = 1;
        end.lists.victory[0] = 17;
        scenario::mission_end::EndHooks hooks{};
        hooks.context = this;
        hooks.save = [](void* context, oa_ref32 id, sb::Bank& bank) {
            ++static_cast<Save*>(context)->conditions;
            OA_CHECK(id == 17);
            OA_CHECK(
                std::string_view(bank.accounts->items[bank.accounts->open].name) == "PlayerFeatures"
            );
        };
        using Kind = scenario::MapScriptKind;
        const std::string_view label(sample.name);
        active.kind = label == "scenario" ? Kind::scenario
                      : label == "plain"  ? Kind::plain
                                          : Kind::cob;
        active.holder.script.trigger_count = 1;
        active.holder.script.trigger_filled[0] = 1;
        active.holder.script.triggers[0].origin_x = 23;
        scenario::map_script::MapScriptHooks script_hooks{};
        script_hooks.context = this;
        script_hooks.save_pieces = [](void* context,
                                      scenario::map_script::MapScript& script,
                                      sb::Bank* bank) {
            auto& save = *static_cast<Save*>(context);
            OA_CHECK(&script == &save.active.holder.script);
            OA_CHECK(
                std::string_view(bank->accounts->items[bank->accounts->open].name) == "MapScript"
            );
            save.map_script.write(*bank, 777);
            ++save.scripts;
        };
        std::unique_ptr<ui::hud::Radar> radar;
        app::SessionSave match{
            mission,
            settings,
            terrain,
            {},
            packed,
            {41, grid},
            original ? std::span<const KingdomsUnit>(original->units)
                     : std::span<const KingdomsUnit>(units),
            original ? original->owners : unit_hooks,
            scores,
            end,
            hooks,
            active,
            script_hooks,
            radar,
            label == "match" || label == "inactive" || label == "last_seat",
            this,
            [](void*, oa_ref32 ref) { return ref == 1 ? "Day" : "Time"; },
            advance,
            capture
        };
        const auto* description = sample.description_ref.buffer < 0 ? nullptr : "Saved";
        const bool written = app::sim_write_scenario_summary(
            match,
            "SavedGames\\Walk\\chapter.tak",
            description,
            static_cast<int32_t>(sample.id_ref.offset),
            {this, write}
        );
        OA_CHECK(written == (sample.result != 0));
        OA_CHECK(advances == occurrences(summary_calls_advance));
        OA_CHECK(captures == occurrences(summary_calls_image));
        OA_CHECK(scripts == occurrences(summary_calls_controller));
        OA_CHECK(conditions == (sample.mission_kind == 1 ? occurrences(summary_calls_part6) : 0));
        check_bank(sample, scores);
    }
};
} // namespace

int main() {
    check_names();
    check_stopped_thread();
    for (const auto& sample : summary_cases)
        std::make_unique<Save>()->run(sample);
    return oa::test::check_exit_status();
}
