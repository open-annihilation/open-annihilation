// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The order object and the queue on a unit, checked against cases recorded
// from the original game.

#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/flying_goal.hpp"
#include "oa/kingdoms/sim/movement/goals.hpp"
#include "oa/kingdoms/sim/orders/nearby_units.hpp"
#include "oa/kingdoms/sim/orders/order_choice.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

namespace orders = oa::kingdoms::sim::orders;
using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
using oa::kingdoms::sim::features::FeatureAnimation;
using oa::kingdoms::sim::map::MapPlot;
using orders::GoalStore;
using orders::KingdomsOrder;
using orders::OrderQueueEnv;
using orders::OrderStore;
using orders::SavedOrder;
using orders::ScriptKind;
using oa::kingdoms::oa_ref32;

// clang-format off
// Reference cases, generated: set qjyzhvvvjj, 43 cases. Do not edit by hand.
enum FeatureLowByteMarkBuffer : int8_t { feature_low_byte_mark_plots, feature_low_byte_mark_feature_defs, feature_low_byte_mark_anims, feature_low_byte_mark_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FeatureLowByteMarkRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FeatureLowByteMarkCase {
    const char* name{};
    FeatureLowByteMarkRef plot{};
    uint16_t plots_p0_feature{};
    uint16_t plots_p0_back{};
    uint16_t plots_p0_marks{};
    uint16_t plots_p1_feature{};
    uint16_t plots_p1_back{};
    uint16_t plots_p1_marks{};
    uint16_t plots_p2_feature{};
    uint16_t plots_p2_back{};
    uint16_t plots_p2_marks{};
    uint16_t plots_p3_feature{};
    uint16_t plots_p3_back{};
    uint16_t plots_p3_marks{};
    uint16_t plots_p4_feature{};
    uint16_t plots_p4_back{};
    uint16_t plots_p4_marks{};
    uint16_t plots_p5_feature{};
    uint16_t plots_p5_back{};
    uint16_t plots_p5_marks{};
    uint16_t plots_p6_feature{};
    uint16_t plots_p6_back{};
    uint16_t plots_p6_marks{};
    uint16_t plots_p7_feature{};
    uint16_t plots_p7_back{};
    uint16_t plots_p7_marks{};
    uint16_t plots_p8_feature{};
    uint16_t plots_p8_back{};
    uint16_t plots_p8_marks{};
    uint16_t plots_p9_feature{};
    uint16_t plots_p9_back{};
    uint16_t plots_p9_marks{};
    uint16_t plots_p10_feature{};
    uint16_t plots_p10_back{};
    uint16_t plots_p10_marks{};
    uint16_t plots_p11_feature{};
    uint16_t plots_p11_back{};
    uint16_t plots_p11_marks{};
    uint16_t plots_p12_feature{};
    uint16_t plots_p12_back{};
    uint16_t plots_p12_marks{};
    uint32_t feature_defs_flags{};
    uint8_t anims_allow{};
    uint32_t game_tiles_x{};
    int32_t game_feature_count{};
    FeatureLowByteMarkRef game_feature_defs{};
    FeatureLowByteMarkRef game_anims{};
    FeatureLowByteMarkRef game_pointer{};
    uint8_t result{};
};
inline constexpr FeatureLowByteMarkCase feature_low_byte_mark_cases[] = {
    {"seed 1000", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65535u, 258u, 41475u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 258u, 0u, 2799450738u, 181u, 2u, 3, {-1, 939527808}, {-1, 939504192}, {feature_low_byte_mark_game, 0}, 1u},
    {"seed 1001", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 258u, 21708u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65533u, 513u, 0u, 2324347901u, 76u, 2u, 65536, {-1, 918557888}, {-1, 939479712}, {feature_low_byte_mark_game, 0}, 0u},
    {"seed 1002", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 65534u, 512u, 53551u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65530u, 770u, 2048u, 0u, 224u, 4u, 0, {-1, 918558848}, {-1, 939455040}, {feature_low_byte_mark_game, 0}, 0u},
    {"seed 1003", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 257u, 2048u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 768u, 2048u, 2048u, 67u, 4u, 1, {-1, 918557568}, {-1, 939504288}, {feature_low_byte_mark_game, 0}, 0u},
    {"seed 1004", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 19442u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 513u, 2048u, 2112u, 144u, 3u, 0, {-1, 939528128}, {-1, 939479712}, {feature_low_byte_mark_game, 0}, 0u},
    {"seed 1005", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 770u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65533u, 770u, 35794u, 6208u, 50u, 3u, 1, {-1, 918557888}, {-1, 939455040}, {feature_low_byte_mark_game, 0}, 0u},
    {"seed 1008", {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 513u, 2048u, 3u, 256u, 20850u, 6208u, 164u, 4u, 1, {-1, 939527488}, {-1, 939504384}, {feature_low_byte_mark_game, 0}, 0u},
    {"seed 1009", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 512u, 48371u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 514u, 0u, 2814750338u, 57u, 4u, 1, {-1, 939528128}, {-1, 939479616}, {feature_low_byte_mark_game, 0}, 0u},
    {"seed 1010", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 256u, 10042u, 65535u, 256u, 58196u, 2112u, 27u, 4u, 65536, {-1, 918557248}, {-1, 939504384}, {feature_low_byte_mark_game, 0}, 0u},
    {"seed 1013", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65530u, 1u, 0u, 0u, 0u, 0u, 0u, 512u, 36577u, 629347277u, 66u, 2u, 6, {feature_low_byte_mark_feature_defs, 0}, {-1, 939479808}, {feature_low_byte_mark_game, 0}, 0u},
    {"seed 1017", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 0u, 9589u, 2627394997u, 176u, 4u, 65536, {-1, 939527168}, {-1, 939504192}, {feature_low_byte_mark_game, 0}, 0u},
    {"seed 1019", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65530u, 2u, 51150u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 257u, 2048u, 2112u, 81u, 4u, 6, {-1, 939527808}, {-1, 939504288}, {feature_low_byte_mark_game, 0}, 1u},
    {"seed 1026", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 42404u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 513u, 0u, 774906398u, 171u, 2u, 1, {feature_low_byte_mark_feature_defs, 0}, {-1, 939479712}, {feature_low_byte_mark_game, 0}, 0u},
    {"seed 1027", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 514u, 26628u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 768u, 0u, 6208u, 151u, 3u, 65536, {-1, 939527808}, {-1, 939479616}, {feature_low_byte_mark_game, 0}, 1u},
    {"seed 1040", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 513u, 2048u, 0u, 0u, 0u, 0u, 0u, 0u, 65535u, 258u, 2048u, 3902864749u, 165u, 1u, 6, {-1, 918557248}, {-1, 939504192}, {feature_low_byte_mark_game, 0}, 0u},
    {"seed 1072", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65529u, 769u, 63616u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 514u, 0u, 3036911395u, 177u, 1u, 6, {-1, 939528128}, {-1, 939479616}, {feature_low_byte_mark_game, 0}, 0u},
    {"seed 1082", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65529u, 768u, 2048u, 0u, 0u, 0u, 65534u, 512u, 12998u, 3370248951u, 18u, 2u, 65536, {-1, 918559168}, {-1, 939455232}, {feature_low_byte_mark_game, 0}, 1u},
    {"seed 1084", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 5u, 770u, 10286u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 514u, 0u, 4023505191u, 117u, 2u, 6, {-1, 939526848}, {-1, 939455040}, {feature_low_byte_mark_game, 0}, 0u},
    {"seed 1089", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65529u, 0u, 0u, 65534u, 256u, 36332u, 4160u, 198u, 4u, 0, {-1, 918559168}, {feature_low_byte_mark_anims, 0}, {feature_low_byte_mark_game, 0}, 1u},
    {"seed 1098", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 4u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65530u, 514u, 0u, 64u, 3u, 1u, 65536, {-1, 918558848}, {-1, 939479616}, {feature_low_byte_mark_game, 0}, 0u},
    {"seed 1106", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 10740u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 513u, 2048u, 3232858352u, 75u, 4u, 6, {-1, 939527808}, {feature_low_byte_mark_anims, 0}, {feature_low_byte_mark_game, 0}, 0u},
    {"seed 1107", {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65529u, 256u, 2048u, 0u, 0u, 0u, 65534u, 512u, 0u, 0u, 127u, 1u, 0, {-1, 918559168}, {-1, 939504384}, {feature_low_byte_mark_game, 0}, 0u},
    {"seed 1109", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 5u, 513u, 41757u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 770u, 0u, 3973153496u, 133u, 2u, 65536, {-1, 939526848}, {-1, 939479712}, {feature_low_byte_mark_game, 0}, 1u},
    {"continued to count 1 allow 0", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 513u, 65535u, 65534u, 256u, 0u, 4294967295u, 0u, 3u, 1, {-1, 939528128}, {-1, 939479712}, {feature_low_byte_mark_game, 0}, 1u},
    {"continued to count 1 allow 255", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 513u, 65535u, 65534u, 256u, 0u, 4294967295u, 255u, 3u, 1, {-1, 939528128}, {-1, 939479712}, {feature_low_byte_mark_game, 0}, 1u},
    {"continued to count 3 allow 0", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 513u, 65535u, 65534u, 256u, 0u, 4294967295u, 0u, 3u, 3, {-1, 939527488}, {-1, 939479712}, {feature_low_byte_mark_game, 0}, 1u},
    {"continued to count 3 allow 255", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 513u, 65535u, 65534u, 256u, 0u, 4294967295u, 255u, 3u, 3, {-1, 939527488}, {-1, 939479712}, {feature_low_byte_mark_game, 0}, 1u},
    {"continued to count 6 allow 0", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 6u, 513u, 65535u, 65534u, 256u, 0u, 4294967295u, 0u, 3u, 6, {-1, 939526528}, {-1, 939479712}, {feature_low_byte_mark_game, 0}, 1u},
    {"continued to count 6 allow 255", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 6u, 513u, 65535u, 65534u, 256u, 0u, 4294967295u, 255u, 3u, 6, {-1, 939526528}, {-1, 939479712}, {feature_low_byte_mark_game, 0}, 1u},
    {"feature 65529 marks 0", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65529u, 258u, 0u, 4294967295u, 0u, 2u, 65536, {-1, 918559168}, {-1, 939504192}, {feature_low_byte_mark_game, 0}, 1u},
    {"feature 65529 marks 65535", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65529u, 258u, 65535u, 4294967295u, 0u, 2u, 65536, {-1, 918559168}, {-1, 939504192}, {feature_low_byte_mark_game, 0}, 0u},
    {"feature 65530 marks 0", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65530u, 258u, 0u, 4294967295u, 0u, 2u, 65536, {-1, 918558848}, {-1, 939504192}, {feature_low_byte_mark_game, 0}, 0u},
    {"feature 65530 marks 65535", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65530u, 258u, 65535u, 4294967295u, 0u, 2u, 65536, {-1, 918558848}, {-1, 939504192}, {feature_low_byte_mark_game, 0}, 0u},
    {"feature 65531 marks 0", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65531u, 258u, 0u, 4294967295u, 0u, 2u, 65536, {-1, 918558528}, {-1, 939504192}, {feature_low_byte_mark_game, 0}, 0u},
    {"feature 65531 marks 65535", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65531u, 258u, 65535u, 4294967295u, 0u, 2u, 65536, {-1, 918558528}, {-1, 939504192}, {feature_low_byte_mark_game, 0}, 0u},
    {"feature 65533 marks 0", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65533u, 258u, 0u, 4294967295u, 0u, 2u, 65536, {-1, 918557888}, {-1, 939504192}, {feature_low_byte_mark_game, 0}, 0u},
    {"feature 65533 marks 65535", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65533u, 258u, 65535u, 4294967295u, 0u, 2u, 65536, {-1, 918557888}, {-1, 939504192}, {feature_low_byte_mark_game, 0}, 0u},
    {"allow 31", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 2048u, 6208u, 31u, 4u, 8, {-1, 939528128}, {feature_low_byte_mark_anims, 0}, {feature_low_byte_mark_game, 0}, 1u},
    {"allow 15", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 2048u, 6208u, 15u, 4u, 8, {-1, 939528128}, {feature_low_byte_mark_anims, 0}, {feature_low_byte_mark_game, 0}, 0u},
    {"allow 16", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 2048u, 6208u, 16u, 4u, 8, {-1, 939528128}, {feature_low_byte_mark_anims, 0}, {feature_low_byte_mark_game, 0}, 1u},
    {"allow 64", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 2048u, 6208u, 64u, 4u, 8, {-1, 939528128}, {feature_low_byte_mark_anims, 0}, {feature_low_byte_mark_game, 0}, 0u},
    {"allow 32", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 2048u, 6208u, 32u, 4u, 8, {-1, 939528128}, {feature_low_byte_mark_anims, 0}, {feature_low_byte_mark_game, 0}, 0u},
    {"allow 63", {feature_low_byte_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 2048u, 6208u, 63u, 4u, 8, {-1, 939528128}, {feature_low_byte_mark_anims, 0}, {feature_low_byte_mark_game, 0}, 1u},
};
// End of reference cases qjyzhvvvjj.
// clang-format on

// clang-format off
// Reference cases, generated: set mprpvzvwjn, 41 cases. Do not edit by hand.
enum FeatureWideMarkBuffer : int8_t { feature_wide_mark_plots, feature_wide_mark_feature_defs, feature_wide_mark_anims, feature_wide_mark_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FeatureWideMarkRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FeatureWideMarkCase {
    const char* name{};
    FeatureWideMarkRef plot{};
    uint16_t plots_p0_feature{};
    uint16_t plots_p0_back{};
    uint16_t plots_p0_marks{};
    uint16_t plots_p1_feature{};
    uint16_t plots_p1_back{};
    uint16_t plots_p1_marks{};
    uint16_t plots_p2_feature{};
    uint16_t plots_p2_back{};
    uint16_t plots_p2_marks{};
    uint16_t plots_p3_feature{};
    uint16_t plots_p3_back{};
    uint16_t plots_p3_marks{};
    uint16_t plots_p4_feature{};
    uint16_t plots_p4_back{};
    uint16_t plots_p4_marks{};
    uint16_t plots_p5_feature{};
    uint16_t plots_p5_back{};
    uint16_t plots_p5_marks{};
    uint16_t plots_p6_feature{};
    uint16_t plots_p6_back{};
    uint16_t plots_p6_marks{};
    uint16_t plots_p7_feature{};
    uint16_t plots_p7_back{};
    uint16_t plots_p7_marks{};
    uint16_t plots_p8_feature{};
    uint16_t plots_p8_back{};
    uint16_t plots_p8_marks{};
    uint16_t plots_p9_feature{};
    uint16_t plots_p9_back{};
    uint16_t plots_p9_marks{};
    uint16_t plots_p10_feature{};
    uint16_t plots_p10_back{};
    uint16_t plots_p10_marks{};
    uint16_t plots_p11_feature{};
    uint16_t plots_p11_back{};
    uint16_t plots_p11_marks{};
    uint16_t plots_p12_feature{};
    uint16_t plots_p12_back{};
    uint16_t plots_p12_marks{};
    uint32_t feature_defs_flags{};
    uint8_t anims_allow{};
    uint32_t game_tiles_x{};
    int32_t game_feature_count{};
    FeatureWideMarkRef game_feature_defs{};
    FeatureWideMarkRef game_anims{};
    FeatureWideMarkRef game_pointer{};
    uint8_t result{};
};
inline constexpr FeatureWideMarkCase feature_wide_mark_cases[] = {
    {"seed 101000", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 5u, 0u, 1542u, 4096u, 239u, 2u, 0, {-1, 939526848}, {feature_wide_mark_anims, 0}, {feature_wide_mark_game, 0}, 0u},
    {"seed 101001", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 5u, 256u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 514u, 63862u, 6208u, 182u, 1u, 6, {-1, 939527488}, {-1, 939479616}, {feature_wide_mark_game, 0}, 0u},
    {"seed 101002", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 4u, 256u, 2048u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65535u, 258u, 0u, 3956446793u, 32u, 4u, 65536, {-1, 918557248}, {-1, 939504192}, {feature_wide_mark_game, 0}, 0u},
    {"seed 101003", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 769u, 16886u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 1u, 2048u, 2805811167u, 142u, 3u, 6, {-1, 918557568}, {-1, 939455136}, {feature_wide_mark_game, 0}, 0u},
    {"seed 101004", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 257u, 2048u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 514u, 0u, 236434545u, 173u, 3u, 65536, {-1, 939528128}, {-1, 939479616}, {feature_wide_mark_game, 0}, 1u},
    {"seed 101006", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 258u, 52553u, 0u, 0u, 0u, 65530u, 2u, 12329u, 436819958u, 187u, 1u, 6, {-1, 918558848}, {-1, 939528768}, {feature_wide_mark_game, 0}, 0u},
    {"seed 101008", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65529u, 256u, 3781u, 65534u, 256u, 2048u, 3563470443u, 57u, 4u, 6, {-1, 918559168}, {-1, 939504384}, {feature_wide_mark_game, 0}, 1u},
    {"seed 101009", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 256u, 2048u, 0u, 0u, 0u, 0u, 0u, 0u, 65530u, 768u, 7931u, 0u, 237u, 2u, 3, {-1, 918558848}, {-1, 939455232}, {feature_wide_mark_game, 0}, 0u},
    {"seed 101010", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 257u, 27970u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 770u, 26884u, 0u, 17u, 3u, 0, {-1, 939527808}, {-1, 939455040}, {feature_wide_mark_game, 0}, 0u},
    {"seed 101012", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 257u, 0u, 0u, 0u, 0u, 65534u, 512u, 24736u, 1553345180u, 185u, 1u, 6, {-1, 918557568}, {-1, 939504288}, {feature_wide_mark_game, 0}, 0u},
    {"seed 101014", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 768u, 51253u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65535u, 769u, 47976u, 6208u, 156u, 3u, 3, {-1, 918557248}, {-1, 939455136}, {feature_wide_mark_game, 0}, 0u},
    {"seed 101020", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 769u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65533u, 2u, 7576u, 4160u, 102u, 3u, 65536, {-1, 918557888}, {-1, 939528768}, {feature_wide_mark_game, 0}, 0u},
    {"seed 101022", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 1u, 2048u, 2u, 256u, 0u, 2577475999u, 121u, 1u, 3, {-1, 939527808}, {-1, 939504384}, {feature_wide_mark_game, 0}, 0u},
    {"seed 101029", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 513u, 0u, 3u, 256u, 39448u, 6144u, 116u, 4u, 65536, {-1, 939527488}, {-1, 939504384}, {feature_wide_mark_game, 0}, 1u},
    {"seed 101041", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 5u, 257u, 2048u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65533u, 2u, 1451u, 6208u, 58u, 2u, 0, {-1, 918557888}, {-1, 939528768}, {feature_wide_mark_game, 0}, 0u},
    {"seed 101042", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65529u, 512u, 17149u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 258u, 308u, 3618528324u, 0u, 2u, 65536, {feature_wide_mark_feature_defs, 0}, {-1, 939504192}, {feature_wide_mark_game, 0}, 1u},
    {"seed 101068", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 768u, 25040u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 769u, 2048u, 3891214177u, 46u, 1u, 65536, {-1, 939527488}, {-1, 939455232}, {feature_wide_mark_game, 0}, 1u},
    {"seed 101076", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65533u, 257u, 42301u, 0u, 0u, 0u, 0u, 0u, 0u, 5u, 1u, 0u, 2418109389u, 61u, 3u, 6, {-1, 939526848}, {-1, 939528864}, {feature_wide_mark_game, 0}, 0u},
    {"seed 101094", {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 0u, 42929u, 0u, 0u, 0u, 5u, 2u, 0u, 809306597u, 69u, 1u, 65536, {-1, 939526848}, {-1, 939528768}, {feature_wide_mark_game, 0}, 0u},
    {"seed 101105", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 256u, 2048u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 769u, 38988u, 2792659956u, 173u, 4u, 65536, {feature_wide_mark_feature_defs, 0}, {-1, 939455136}, {feature_wide_mark_game, 0}, 0u},
    {"seed 101112", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65530u, 1u, 43889u, 0u, 0u, 0u, 65534u, 257u, 0u, 2483886176u, 78u, 1u, 6, {-1, 918558848}, {-1, 939528864}, {feature_wide_mark_game, 0}, 0u},
    {"continued to count 1 allow 0", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 513u, 65535u, 65534u, 256u, 0u, 4294967295u, 0u, 3u, 1, {-1, 939528128}, {-1, 939479712}, {feature_wide_mark_game, 0}, 1u},
    {"continued to count 1 allow 255", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 513u, 65535u, 65534u, 256u, 0u, 4294967295u, 255u, 3u, 1, {-1, 939528128}, {-1, 939479712}, {feature_wide_mark_game, 0}, 1u},
    {"continued to count 3 allow 0", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 513u, 65535u, 65534u, 256u, 0u, 4294967295u, 0u, 3u, 3, {-1, 939527488}, {-1, 939479712}, {feature_wide_mark_game, 0}, 1u},
    {"continued to count 3 allow 255", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 513u, 65535u, 65534u, 256u, 0u, 4294967295u, 255u, 3u, 3, {-1, 939527488}, {-1, 939479712}, {feature_wide_mark_game, 0}, 1u},
    {"continued to count 6 allow 0", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 6u, 513u, 65535u, 65534u, 256u, 0u, 4294967295u, 0u, 3u, 6, {-1, 939526528}, {-1, 939479712}, {feature_wide_mark_game, 0}, 1u},
    {"continued to count 6 allow 255", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 6u, 513u, 65535u, 65534u, 256u, 0u, 4294967295u, 255u, 3u, 6, {-1, 939526528}, {-1, 939479712}, {feature_wide_mark_game, 0}, 1u},
    {"feature 65529 marks 0", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65529u, 258u, 0u, 4294967295u, 0u, 2u, 65536, {-1, 918559168}, {-1, 939504192}, {feature_wide_mark_game, 0}, 1u},
    {"feature 65529 marks 65535", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65529u, 258u, 65535u, 4294967295u, 0u, 2u, 65536, {-1, 918559168}, {-1, 939504192}, {feature_wide_mark_game, 0}, 0u},
    {"feature 65530 marks 0", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65530u, 258u, 0u, 4294967295u, 0u, 2u, 65536, {-1, 918558848}, {-1, 939504192}, {feature_wide_mark_game, 0}, 0u},
    {"feature 65530 marks 65535", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65530u, 258u, 65535u, 4294967295u, 0u, 2u, 65536, {-1, 918558848}, {-1, 939504192}, {feature_wide_mark_game, 0}, 0u},
    {"feature 65531 marks 0", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65531u, 258u, 0u, 4294967295u, 0u, 2u, 65536, {-1, 918558528}, {-1, 939504192}, {feature_wide_mark_game, 0}, 0u},
    {"feature 65531 marks 65535", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65531u, 258u, 65535u, 4294967295u, 0u, 2u, 65536, {-1, 918558528}, {-1, 939504192}, {feature_wide_mark_game, 0}, 0u},
    {"feature 65533 marks 0", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65533u, 258u, 0u, 4294967295u, 0u, 2u, 65536, {-1, 918557888}, {-1, 939504192}, {feature_wide_mark_game, 0}, 0u},
    {"feature 65533 marks 65535", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65533u, 258u, 65535u, 4294967295u, 0u, 2u, 65536, {-1, 918557888}, {-1, 939504192}, {feature_wide_mark_game, 0}, 0u},
    {"allow 31", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 2048u, 6208u, 31u, 4u, 8, {-1, 939528128}, {feature_wide_mark_anims, 0}, {feature_wide_mark_game, 0}, 0u},
    {"allow 15", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 2048u, 6208u, 15u, 4u, 8, {-1, 939528128}, {feature_wide_mark_anims, 0}, {feature_wide_mark_game, 0}, 0u},
    {"allow 16", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 2048u, 6208u, 16u, 4u, 8, {-1, 939528128}, {feature_wide_mark_anims, 0}, {feature_wide_mark_game, 0}, 0u},
    {"allow 64", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 2048u, 6208u, 64u, 4u, 8, {-1, 939528128}, {feature_wide_mark_anims, 0}, {feature_wide_mark_game, 0}, 1u},
    {"allow 32", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 2048u, 6208u, 32u, 4u, 8, {-1, 939528128}, {feature_wide_mark_anims, 0}, {feature_wide_mark_game, 0}, 0u},
    {"allow 63", {feature_wide_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 2048u, 6208u, 63u, 4u, 8, {-1, 939528128}, {feature_wide_mark_anims, 0}, {feature_wide_mark_game, 0}, 0u},
};
// End of reference cases mprpvzvwjn.
// clang-format on

// clang-format off
// Reference cases, generated: set pprrsvnjpq, 47 cases. Do not edit by hand.
enum FeatureFlightMarkBuffer : int8_t { feature_flight_mark_plots, feature_flight_mark_feature_defs, feature_flight_mark_anims, feature_flight_mark_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FeatureFlightMarkRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FeatureFlightMarkCase {
    const char* name{};
    FeatureFlightMarkRef plot{};
    uint16_t plots_p0_feature{};
    uint16_t plots_p0_back{};
    uint16_t plots_p0_marks{};
    uint16_t plots_p1_feature{};
    uint16_t plots_p1_back{};
    uint16_t plots_p1_marks{};
    uint16_t plots_p2_feature{};
    uint16_t plots_p2_back{};
    uint16_t plots_p2_marks{};
    uint16_t plots_p3_feature{};
    uint16_t plots_p3_back{};
    uint16_t plots_p3_marks{};
    uint16_t plots_p4_feature{};
    uint16_t plots_p4_back{};
    uint16_t plots_p4_marks{};
    uint16_t plots_p5_feature{};
    uint16_t plots_p5_back{};
    uint16_t plots_p5_marks{};
    uint16_t plots_p6_feature{};
    uint16_t plots_p6_back{};
    uint16_t plots_p6_marks{};
    uint16_t plots_p7_feature{};
    uint16_t plots_p7_back{};
    uint16_t plots_p7_marks{};
    uint16_t plots_p8_feature{};
    uint16_t plots_p8_back{};
    uint16_t plots_p8_marks{};
    uint16_t plots_p9_feature{};
    uint16_t plots_p9_back{};
    uint16_t plots_p9_marks{};
    uint16_t plots_p10_feature{};
    uint16_t plots_p10_back{};
    uint16_t plots_p10_marks{};
    uint16_t plots_p11_feature{};
    uint16_t plots_p11_back{};
    uint16_t plots_p11_marks{};
    uint16_t plots_p12_feature{};
    uint16_t plots_p12_back{};
    uint16_t plots_p12_marks{};
    uint32_t feature_defs_flags{};
    uint8_t anims_allow{};
    uint32_t game_tiles_x{};
    int32_t game_feature_count{};
    FeatureFlightMarkRef game_feature_defs{};
    FeatureFlightMarkRef game_anims{};
    FeatureFlightMarkRef game_pointer{};
    uint8_t result{};
};
inline constexpr FeatureFlightMarkCase feature_flight_mark_cases[] = {
    {"seed 201000", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 65530u, 769u, 14562u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 770u, 2048u, 4160u, 18u, 4u, 1, {-1, 918558848}, {-1, 939455136}, {feature_flight_mark_game, 0}, 0u},
    {"seed 201001", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65529u, 256u, 2048u, 0u, 0u, 0u, 0u, 0u, 0u, 65529u, 768u, 27677u, 6144u, 117u, 1u, 6, {-1, 918559168}, {-1, 939455232}, {feature_flight_mark_game, 0}, 0u},
    {"seed 201002", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 46208u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65530u, 514u, 2048u, 64u, 190u, 2u, 6, {-1, 918558848}, {-1, 939479616}, {feature_flight_mark_game, 0}, 0u},
    {"seed 201003", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65530u, 514u, 31290u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 514u, 2048u, 1747239416u, 145u, 3u, 65536, {-1, 939527808}, {-1, 939479616}, {feature_flight_mark_game, 0}, 0u},
    {"seed 201004", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 5u, 514u, 2048u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 769u, 0u, 632839843u, 50u, 2u, 6, {-1, 939526848}, {-1, 939479616}, {feature_flight_mark_game, 0}, 1u},
    {"seed 201008", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 1u, 62579u, 0u, 0u, 0u, 0u, 0u, 0u, 65529u, 258u, 34083u, 6144u, 253u, 1u, 6, {-1, 918559168}, {-1, 939504192}, {feature_flight_mark_game, 0}, 0u},
    {"seed 201009", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 62566u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 768u, 2048u, 6208u, 16u, 4u, 65536, {-1, 939528128}, {feature_flight_mark_anims, 0}, {feature_flight_mark_game, 0}, 1u},
    {"seed 201012", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65530u, 769u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 258u, 0u, 226947428u, 140u, 2u, 3, {-1, 918558848}, {-1, 939455136}, {feature_flight_mark_game, 0}, 0u},
    {"seed 201014", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 512u, 0u, 4u, 256u, 0u, 0u, 149u, 3u, 65536, {-1, 939527168}, {-1, 939504384}, {feature_flight_mark_game, 0}, 0u},
    {"seed 201016", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65530u, 0u, 37400u, 0u, 0u, 0u, 65535u, 2u, 11674u, 1976670775u, 71u, 1u, 6, {-1, 918557248}, {-1, 939528768}, {feature_flight_mark_game, 0}, 0u},
    {"seed 201020", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 2u, 26843u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65533u, 258u, 15114u, 2112u, 208u, 2u, 65536, {-1, 918557888}, {-1, 939504192}, {feature_flight_mark_game, 0}, 0u},
    {"seed 201025", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 768u, 55868u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 769u, 2048u, 2112u, 248u, 3u, 6, {feature_flight_mark_feature_defs, 0}, {-1, 939455136}, {feature_flight_mark_game, 0}, 1u},
    {"seed 201037", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65529u, 256u, 52475u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 258u, 2048u, 2095950216u, 203u, 4u, 6, {-1, 939527488}, {-1, 939504192}, {feature_flight_mark_game, 0}, 0u},
    {"seed 201038", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 5u, 2u, 35447u, 65535u, 1u, 0u, 3236436042u, 165u, 1u, 1, {-1, 918557248}, {-1, 939528864}, {feature_flight_mark_game, 0}, 0u},
    {"seed 201044", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 514u, 36168u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 768u, 56449u, 2721593205u, 52u, 4u, 3, {-1, 939527488}, {-1, 939479616}, {feature_flight_mark_game, 0}, 0u},
    {"seed 201048", {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65535u, 770u, 0u, 6144u, 253u, 2u, 65536, {-1, 918557248}, {-1, 939455040}, {feature_flight_mark_game, 0}, 0u},
    {"seed 201049", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65530u, 2u, 18184u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 258u, 64860u, 6208u, 232u, 3u, 3, {-1, 939527488}, {-1, 939504192}, {feature_flight_mark_game, 0}, 0u},
    {"seed 201052", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 5u, 512u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65533u, 768u, 0u, 64u, 198u, 3u, 0, {-1, 918557888}, {-1, 939455232}, {feature_flight_mark_game, 0}, 0u},
    {"seed 201054", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65535u, 514u, 2048u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 769u, 46800u, 6208u, 215u, 1u, 6, {-1, 939528128}, {-1, 939455136}, {feature_flight_mark_game, 0}, 1u},
    {"seed 201063", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65529u, 0u, 22874u, 6144u, 64u, 3u, 65536, {-1, 918559168}, {feature_flight_mark_anims, 0}, {feature_flight_mark_game, 0}, 0u},
    {"seed 201068", {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65535u, 257u, 38669u, 0u, 0u, 0u, 0u, 0u, 0u, 65534u, 258u, 56809u, 736172629u, 206u, 1u, 65536, {-1, 918557248}, {-1, 939504288}, {feature_flight_mark_game, 0}, 0u},
    {"seed 201074", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 5u, 512u, 2048u, 65534u, 256u, 2048u, 1296610209u, 247u, 4u, 1, {-1, 939526848}, {-1, 939479808}, {feature_flight_mark_game, 0}, 0u},
    {"seed 201089", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 5029u, 3057211720u, 204u, 1u, 3, {-1, 939528128}, {feature_flight_mark_anims, 0}, {feature_flight_mark_game, 0}, 1u},
    {"seed 201106", {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 4u, 257u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 769u, 1302u, 6144u, 101u, 4u, 3, {-1, 939527488}, {-1, 939455136}, {feature_flight_mark_game, 0}, 0u},
    {"seed 201107", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 768u, 2013u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 513u, 40002u, 6208u, 13u, 3u, 1, {-1, 939528128}, {-1, 939479712}, {feature_flight_mark_game, 0}, 0u},
    {"seed 201115", {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65535u, 258u, 16104u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 257u, 2048u, 6208u, 148u, 2u, 65536, {-1, 939528128}, {-1, 939504288}, {feature_flight_mark_game, 0}, 0u},
    {"seed 201118", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 5u, 0u, 180u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65530u, 769u, 0u, 440801867u, 135u, 1u, 3, {-1, 918558848}, {-1, 939455136}, {feature_flight_mark_game, 0}, 0u},
    {"continued to count 1 allow 0", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 513u, 65535u, 65534u, 256u, 0u, 4294967295u, 0u, 3u, 1, {-1, 939528128}, {-1, 939479712}, {feature_flight_mark_game, 0}, 1u},
    {"continued to count 1 allow 255", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 513u, 65535u, 65534u, 256u, 0u, 4294967295u, 255u, 3u, 1, {-1, 939528128}, {-1, 939479712}, {feature_flight_mark_game, 0}, 1u},
    {"continued to count 3 allow 0", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 513u, 65535u, 65534u, 256u, 0u, 4294967295u, 0u, 3u, 3, {-1, 939527488}, {-1, 939479712}, {feature_flight_mark_game, 0}, 1u},
    {"continued to count 3 allow 255", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 513u, 65535u, 65534u, 256u, 0u, 4294967295u, 255u, 3u, 3, {-1, 939527488}, {-1, 939479712}, {feature_flight_mark_game, 0}, 1u},
    {"continued to count 6 allow 0", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 6u, 513u, 65535u, 65534u, 256u, 0u, 4294967295u, 0u, 3u, 6, {-1, 939526528}, {-1, 939479712}, {feature_flight_mark_game, 0}, 1u},
    {"continued to count 6 allow 255", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 6u, 513u, 65535u, 65534u, 256u, 0u, 4294967295u, 255u, 3u, 6, {-1, 939526528}, {-1, 939479712}, {feature_flight_mark_game, 0}, 1u},
    {"feature 65529 marks 0", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65529u, 258u, 0u, 4294967295u, 0u, 2u, 65536, {-1, 918559168}, {-1, 939504192}, {feature_flight_mark_game, 0}, 1u},
    {"feature 65529 marks 65535", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65529u, 258u, 65535u, 4294967295u, 0u, 2u, 65536, {-1, 918559168}, {-1, 939504192}, {feature_flight_mark_game, 0}, 0u},
    {"feature 65530 marks 0", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65530u, 258u, 0u, 4294967295u, 0u, 2u, 65536, {-1, 918558848}, {-1, 939504192}, {feature_flight_mark_game, 0}, 0u},
    {"feature 65530 marks 65535", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65530u, 258u, 65535u, 4294967295u, 0u, 2u, 65536, {-1, 918558848}, {-1, 939504192}, {feature_flight_mark_game, 0}, 0u},
    {"feature 65531 marks 0", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65531u, 258u, 0u, 4294967295u, 0u, 2u, 65536, {-1, 918558528}, {-1, 939504192}, {feature_flight_mark_game, 0}, 0u},
    {"feature 65531 marks 65535", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65531u, 258u, 65535u, 4294967295u, 0u, 2u, 65536, {-1, 918558528}, {-1, 939504192}, {feature_flight_mark_game, 0}, 0u},
    {"feature 65533 marks 0", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65533u, 258u, 0u, 4294967295u, 0u, 2u, 65536, {-1, 918557888}, {-1, 939504192}, {feature_flight_mark_game, 0}, 0u},
    {"feature 65533 marks 65535", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65533u, 258u, 65535u, 4294967295u, 0u, 2u, 65536, {-1, 918557888}, {-1, 939504192}, {feature_flight_mark_game, 0}, 0u},
    {"allow 31", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 2048u, 6208u, 31u, 4u, 8, {-1, 939528128}, {feature_flight_mark_anims, 0}, {feature_flight_mark_game, 0}, 0u},
    {"allow 15", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 2048u, 6208u, 15u, 4u, 8, {-1, 939528128}, {feature_flight_mark_anims, 0}, {feature_flight_mark_game, 0}, 0u},
    {"allow 16", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 2048u, 6208u, 16u, 4u, 8, {-1, 939528128}, {feature_flight_mark_anims, 0}, {feature_flight_mark_game, 0}, 0u},
    {"allow 64", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 2048u, 6208u, 64u, 4u, 8, {-1, 939528128}, {feature_flight_mark_anims, 0}, {feature_flight_mark_game, 0}, 0u},
    {"allow 32", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 2048u, 6208u, 32u, 4u, 8, {-1, 939528128}, {feature_flight_mark_anims, 0}, {feature_flight_mark_game, 0}, 1u},
    {"allow 63", {feature_flight_mark_plots, 168}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 2048u, 6208u, 63u, 4u, 8, {-1, 939528128}, {feature_flight_mark_anims, 0}, {feature_flight_mark_game, 0}, 1u},
};
// End of reference cases pprrsvnjpq.
// clang-format on

// clang-format off
// Reference cases, generated: set hpymrjkxqm, 2 cases. Do not edit by hand.
enum OrderSetKindBuffer : int8_t { order_set_kind_units, order_set_kind_orders, order_set_kind_game, order_set_kind_players, order_set_kind_defs, order_set_kind_kinds, order_set_kind_motion, order_set_kind_points, order_set_kind_goal_object, order_set_kind_goals, order_set_kind_scripts, order_set_kind_names, order_set_kind_choices };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OrderSetKindRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OrderSetKindCase {
    const char* name{};
    OrderSetKindRef order{};
    uint32_t kind{};
    uint16_t units_u0_slot{};
    OrderSetKindRef units_u0_motion{};
    OrderSetKindRef units_u0_node{};
    OrderSetKindRef units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    OrderSetKindRef units_u0_def{};
    OrderSetKindRef units_u0_seat{};
    OrderSetKindRef units_u0_script{};
    OrderSetKindRef units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    OrderSetKindRef units_u1_motion{};
    OrderSetKindRef units_u1_node{};
    OrderSetKindRef units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    OrderSetKindRef units_u1_def{};
    OrderSetKindRef units_u1_seat{};
    OrderSetKindRef units_u1_script{};
    OrderSetKindRef units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    OrderSetKindRef orders_o1_bound{};
    OrderSetKindRef orders_o1_target{};
    OrderSetKindRef orders_o1_link_next{};
    OrderSetKindRef orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    OrderSetKindRef orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    OrderSetKindRef orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    OrderSetKindRef orders_o2_bound{};
    OrderSetKindRef orders_o2_target{};
    OrderSetKindRef orders_o2_link_next{};
    OrderSetKindRef orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    OrderSetKindRef orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    OrderSetKindRef orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    OrderSetKindRef orders_o3_bound{};
    OrderSetKindRef orders_o3_target{};
    OrderSetKindRef orders_o3_link_next{};
    OrderSetKindRef orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    OrderSetKindRef orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    OrderSetKindRef orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    OrderSetKindRef orders_o4_bound{};
    OrderSetKindRef orders_o4_target{};
    OrderSetKindRef orders_o4_link_next{};
    OrderSetKindRef orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    OrderSetKindRef orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    OrderSetKindRef orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    OrderSetKindRef orders_o5_bound{};
    OrderSetKindRef orders_o5_target{};
    OrderSetKindRef orders_o5_link_next{};
    OrderSetKindRef orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    OrderSetKindRef orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    OrderSetKindRef orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    OrderSetKindRef orders_o6_bound{};
    OrderSetKindRef orders_o6_target{};
    OrderSetKindRef orders_o6_link_next{};
    OrderSetKindRef orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    OrderSetKindRef orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    OrderSetKindRef orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    OrderSetKindRef orders_o7_bound{};
    OrderSetKindRef orders_o7_target{};
    OrderSetKindRef orders_o7_link_next{};
    OrderSetKindRef orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    OrderSetKindRef orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    OrderSetKindRef orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    OrderSetKindRef orders_o8_bound{};
    OrderSetKindRef orders_o8_target{};
    OrderSetKindRef orders_o8_link_next{};
    OrderSetKindRef orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    OrderSetKindRef orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    OrderSetKindRef orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    OrderSetKindRef orders_o9_bound{};
    OrderSetKindRef orders_o9_target{};
    OrderSetKindRef orders_o9_link_next{};
    OrderSetKindRef orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    OrderSetKindRef orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    OrderSetKindRef orders_o9_tail_b{};
    OrderSetKindRef game_unit_begin{};
    OrderSetKindRef game_unit_end{};
    int32_t game_def_count{};
    OrderSetKindRef game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    OrderSetKindRef motion_m0_object{};
    OrderSetKindRef motion_m1_object{};
    OrderSetKindRef motion_m0_goal{};
    OrderSetKindRef motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    OrderSetKindRef goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    OrderSetKindRef game_pointer{};
    OrderSetKindRef kind_table{};
    OrderSetKindRef kind_table_end{};
    /// Index into order_set_kind_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr OrderSetKindCase order_set_kind_cases[] = {
    {"seed 1000003", {order_set_kind_orders, 342}, 4139330561u, 1u, {order_set_kind_motion, 0}, {order_set_kind_orders, 228}, {order_set_kind_orders, 114}, {2062699453, 1127988639, -1518289733}, {order_set_kind_defs, 1352}, {order_set_kind_players, 0}, {order_set_kind_scripts, 0}, {order_set_kind_orders, 132}, 3u, 171u, 134736600u, 258u, {order_set_kind_motion, 64}, {-1, 0}, {-1, 0}, {1036036079, 244792657, -829403089}, {order_set_kind_defs, 3380}, {order_set_kind_players, 256}, {order_set_kind_scripts, 8}, {order_set_kind_orders, 360}, 65u, 6u, 2684603554u, 7u, 38u, 2408412217u, 4379452u, {order_set_kind_units, 0}, {order_set_kind_units, 0}, {-1, 0}, {order_set_kind_orders, 114}, {22532576, 7933446, 10868695}, 1087630664u, 2451869013u, {1917566674, -1213300902, 1894083704, 1881824109, 1404780302, -1090109117}, {0, 1713142215, -843495435}, 8402576u, 1606177135u, 0u, {-1, 0}, 1739239239u, {-1, 0}, 0u, 160u, 1484661384u, 432717629u, {order_set_kind_units, 0}, {-1, 0}, {-1, 0}, {order_set_kind_orders, 228}, {27874841, 1213675, 29949661}, 2330279964u, 2117926031u, {-738138247, -719600946, 84466063, -652221197, -1783410605, 143703663}, {5, 547612036, -562415059}, 8388848u, 3584014657u, 0u, {-1, 0}, 1950780250u, {-1, 0}, 7u, 221u, 2351774048u, 1261236386u, {-1, 0}, {order_set_kind_units, 312}, {-1, 0}, {order_set_kind_orders, 342}, {16919688, 8168120, 5019683}, 2446013615u, 478891776u, {-670711019, 1821194214, -2075932386, 1366196846, -1522311905, 318478223}, {4, -991539737, -1508916726}, 8519809u, 1673511436u, 0u, {-1, 0}, 3829395859u, {-1, 0}, 41u, 153u, 2948141928u, 928966082u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1757620719, -1306464978, 1596598124}, 1664285551u, 3082792256u, {15074603, -937188278, 704510463, 1317536094, -1696651281, -1166153922}, {-706827757, 319128061, -998998944}, 888367644u, 1873288772u, 3765806836u, {-1, 0}, 3251280001u, {-1, 0}, 108u, 104u, 1830515436u, 1805163183u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1634050025, -2122186235, -107307420}, 3768525487u, 2643646858u, {316449211, 1536940814, 1069245715, 809287551, 1571987030, -1049398230}, {1362762225, 1384263315, -44506533}, 3278743698u, 3112543757u, 2781091151u, {-1, 0}, 3402709465u, {-1, 0}, 172u, 245u, 156904166u, 3437187141u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-64256274, 305533493, -563373139}, 248760674u, 2282348861u, {837647978, 1512988218, -1396470002, 2036732543, -568569205, -571601651}, {-1782856086, 1135143665, -2144709430}, 2631746547u, 2697203170u, 242480798u, {-1, 0}, 1688327950u, {-1, 0}, 238u, 115u, 1271713013u, 2551365212u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {888303536, 1502492018, 2066179746}, 1772013115u, 2590387319u, {-1561029661, 563453767, -572786343, -52327423, 1633197201, 731528052}, {-228250418, -1469832912, -1543187151}, 3942622816u, 3628500569u, 423223807u, {-1, 0}, 2244246780u, {-1, 0}, 241u, 220u, 1283840276u, 54753831u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-319674204, -1791396169, -971594944}, 1571546527u, 35305331u, {-898933719, -1674856674, -1278718662, -142257747, -341102123, 1068184765}, {2125184067, 760791698, -1806066953}, 1205995508u, 3834383162u, 3632545839u, {-1, 0}, 1085310351u, {-1, 0}, 111u, 29u, 2729656061u, 1760785707u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-862661120, -1664395158, 252318377}, 3871184070u, 3498746964u, {67939540, -1554323457, 185236877, -742128176, 1018929551, 1506204810}, {-928224895, -166657361, 517322797}, 2480526437u, 2213624111u, 1044767717u, {-1, 0}, 3306773977u, {-1, 0}, {order_set_kind_units, 0}, {-1, 939528816}, 1, {order_set_kind_defs, 0}, 1354202305u, 1u, 3995508943u, 1u, 1u, 358560378u, 1u, {2, 1}, 49753u, 2433840562u, {1, 3}, 7638u, 2171562435u, {2, 3}, 47184u, 2441097180u, {1, 1}, 41059u, 3575306452u, {1, 4}, 64882u, 1997043596u, {4, 1}, 2427u, 3139522217u, 4812746u, 54417u, 4812746u, 33792u, 4812746u, 8430224u, 4812746u, 8390321u, 4812746u, 8390176u, 4812746u, 8433680u, 4812746u, 8397457u, 4812746u, 8451217u, {order_set_kind_motion, 256}, {order_set_kind_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_set_kind_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_set_kind_game, 0}, {order_set_kind_kinds, 0}, {-1, 939642056}, 0, 4},
    {"seed 1000025", {order_set_kind_orders, 114}, 2669969158u, 257u, {-1, 0}, {order_set_kind_orders, 114}, {order_set_kind_orders, 456}, {2101191252, -408970481, -1959764112}, {order_set_kind_defs, 676}, {order_set_kind_players, 0}, {order_set_kind_scripts, 0}, {order_set_kind_orders, 360}, 122u, 225u, 2281979977u, 258u, {-1, 0}, {-1, 0}, {-1, 0}, {-1526062275, -858553621, 760817964}, {order_set_kind_defs, 2704}, {order_set_kind_players, 256}, {order_set_kind_scripts, 8}, {order_set_kind_orders, 474}, 229u, 223u, 1627884486u, 4u, 146u, 3594096321u, 466762579u, {order_set_kind_units, 0}, {-1, 0}, {-1, 0}, {order_set_kind_orders, 114}, {28305359, 23567795, 11072397}, 760558737u, 4079845170u, {-978764873, -1188367912, 86100048, -1185866011, -885815357, -1027801370}, {2, -199167410, -1488869318}, 8421937u, 3358437204u, 0u, {order_set_kind_orders, 228}, 3307546455u, {-1, 0}, 6u, 98u, 2855028272u, 2141241317u, {order_set_kind_units, 0}, {-1, 0}, {-1, 0}, {order_set_kind_orders, 228}, {13788342, 20229212, 7155250}, 2808150999u, 3142761626u, {1961940410, -1498156615, -938278245, -1605967397, -204848315, -805999596}, {1, -785585755, -820667767}, 8392897u, 873628846u, 0u, {order_set_kind_orders, 342}, 4100565837u, {-1, 0}, 0u, 167u, 624895684u, 4246159509u, {order_set_kind_units, 0}, {order_set_kind_units, 0}, {-1, 0}, {order_set_kind_orders, 342}, {4283476, 8403424, 32501431}, 88627939u, 3432218825u, {768945932, -1901491754, 1307694591, -1634745000, -1564852470, 1312471367}, {4, -33631454, -724919025}, 57584u, 1941178279u, 0u, {-1, 0}, 2605932263u, {-1, 0}, 0u, 157u, 2199663009u, 2686596567u, {order_set_kind_units, 0}, {order_set_kind_units, 312}, {-1, 0}, {order_set_kind_orders, 456}, {2594669, -155524519, 17658069}, 2482144150u, 3011799190u, {-331330435, 1547455962, 1701545017, -1468434641, 1426479169, 1606999942}, {0, 1853760168, -280657891}, 8581232u, 1987907336u, 0u, {-1, 0}, 605092870u, {-1, 0}, 6u, 169u, 1008889492u, 1340234670u, {-1, 0}, {-1, 0}, {-1, 0}, {order_set_kind_orders, 570}, {3422657, 22001157, 21692256}, 3758285675u, 831813340u, {1455064603, -918208057, 1322237529, -1717790277, 1607754030, -1379347946}, {1, 1041627849, -1461725297}, 8438928u, 1559169236u, 0u, {-1, 0}, 55514094u, {-1, 0}, 93u, 160u, 34552236u, 1113828625u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-806139695, 2077118213, -134712238}, 3610989963u, 214368910u, {2118134885, 39485923, 515887824, 2018620642, -1753767164, 32850799}, {-1702493245, 87529788, 874259636}, 2715116241u, 3160917718u, 3541677448u, {-1, 0}, 1353723100u, {-1, 0}, 105u, 242u, 1547732372u, 3535167053u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {914468018, 1642744345, 1032239085}, 2216110160u, 1119748894u, {-647115664, 2090630177, -1877176307, 1102778723, 1367045544, -972872785}, {-324747244, -529976665, 25921177}, 1514887317u, 442885913u, 1985224474u, {-1, 0}, 1129553377u, {-1, 0}, 86u, 110u, 3777132607u, 1788619405u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {376590347, -770647950, -356424867}, 335454472u, 1009229319u, {855910260, 1253403809, 50780433, -592038557, 1498502574, 259074012}, {1524429113, 1536023492, -28287874}, 1310930097u, 1041571211u, 690116729u, {-1, 0}, 662987919u, {-1, 0}, 165u, 104u, 133687687u, 2720655460u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {2072107318, 1413486021, -1981068903}, 4225443669u, 2030621037u, {126705439, 565431336, 1592452691, 1177579299, 827421673, -89664609}, {441601365, 752898441, -50512191}, 1065572659u, 3221716801u, 3523632758u, {-1, 0}, 551207122u, {-1, 0}, {order_set_kind_units, 0}, {-1, 939528816}, 5, {order_set_kind_defs, 0}, 2375820505u, 1u, 3049456737u, 0u, 1u, 2894761521u, 1u, {4, 1}, 14821u, 1423360631u, {4, 2}, 41826u, 3256992843u, {3, 2}, 50291u, 2917816779u, {1, 2}, 4260u, 1134529494u, {2, 1}, 24142u, 3575246518u, {2, 4}, 45360u, 881282498u, 4812746u, 189104u, 4812746u, 8533121u, 4812746u, 8446657u, 4812746u, 8405121u, 4812746u, 8447537u, 4812746u, 8394401u, 4812746u, 40977u, 4812746u, 33792u, {order_set_kind_motion, 256}, {order_set_kind_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_set_kind_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_set_kind_game, 0}, {order_set_kind_kinds, 0}, {-1, 939642056}, 4, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OrderSetKindChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OrderSetKindChange order_set_kind_changes[] = {
    {order_set_kind_orders, 346, 0x01},
    {order_set_kind_orders, 432, 0x00},
    {order_set_kind_orders, 433, 0x80},
    {order_set_kind_orders, 434, 0x00},
    {order_set_kind_orders, 118, 0x06},
    {order_set_kind_orders, 204, 0x11},
    {order_set_kind_orders, 205, 0xa2},
    {order_set_kind_orders, 206, 0x00},
};
// End of reference cases hpymrjkxqm.
// clang-format on

// clang-format off
// Reference cases, generated: set kkhzkghwzq, 4 cases. Do not edit by hand.
enum OrderUnlinkAndDestroyBuffer : int8_t { order_unlink_and_destroy_units, order_unlink_and_destroy_orders, order_unlink_and_destroy_game, order_unlink_and_destroy_players, order_unlink_and_destroy_defs, order_unlink_and_destroy_kinds, order_unlink_and_destroy_motion, order_unlink_and_destroy_points, order_unlink_and_destroy_goal_object, order_unlink_and_destroy_goals, order_unlink_and_destroy_scripts, order_unlink_and_destroy_names, order_unlink_and_destroy_choices };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OrderUnlinkAndDestroyRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OrderUnlinkAndDestroyCase {
    const char* name{};
    OrderUnlinkAndDestroyRef unit{};
    OrderUnlinkAndDestroyRef order{};
    uint16_t units_u0_slot{};
    OrderUnlinkAndDestroyRef units_u0_motion{};
    OrderUnlinkAndDestroyRef units_u0_node{};
    OrderUnlinkAndDestroyRef units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    OrderUnlinkAndDestroyRef units_u0_def{};
    OrderUnlinkAndDestroyRef units_u0_seat{};
    OrderUnlinkAndDestroyRef units_u0_script{};
    OrderUnlinkAndDestroyRef units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    OrderUnlinkAndDestroyRef units_u1_motion{};
    OrderUnlinkAndDestroyRef units_u1_node{};
    OrderUnlinkAndDestroyRef units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    OrderUnlinkAndDestroyRef units_u1_def{};
    OrderUnlinkAndDestroyRef units_u1_seat{};
    OrderUnlinkAndDestroyRef units_u1_script{};
    OrderUnlinkAndDestroyRef units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    OrderUnlinkAndDestroyRef orders_o1_bound{};
    OrderUnlinkAndDestroyRef orders_o1_target{};
    OrderUnlinkAndDestroyRef orders_o1_link_next{};
    OrderUnlinkAndDestroyRef orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    OrderUnlinkAndDestroyRef orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    OrderUnlinkAndDestroyRef orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    OrderUnlinkAndDestroyRef orders_o2_bound{};
    OrderUnlinkAndDestroyRef orders_o2_target{};
    OrderUnlinkAndDestroyRef orders_o2_link_next{};
    OrderUnlinkAndDestroyRef orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    OrderUnlinkAndDestroyRef orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    OrderUnlinkAndDestroyRef orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    OrderUnlinkAndDestroyRef orders_o3_bound{};
    OrderUnlinkAndDestroyRef orders_o3_target{};
    OrderUnlinkAndDestroyRef orders_o3_link_next{};
    OrderUnlinkAndDestroyRef orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    OrderUnlinkAndDestroyRef orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    OrderUnlinkAndDestroyRef orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    OrderUnlinkAndDestroyRef orders_o4_bound{};
    OrderUnlinkAndDestroyRef orders_o4_target{};
    OrderUnlinkAndDestroyRef orders_o4_link_next{};
    OrderUnlinkAndDestroyRef orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    OrderUnlinkAndDestroyRef orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    OrderUnlinkAndDestroyRef orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    OrderUnlinkAndDestroyRef orders_o5_bound{};
    OrderUnlinkAndDestroyRef orders_o5_target{};
    OrderUnlinkAndDestroyRef orders_o5_link_next{};
    OrderUnlinkAndDestroyRef orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    OrderUnlinkAndDestroyRef orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    OrderUnlinkAndDestroyRef orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    OrderUnlinkAndDestroyRef orders_o6_bound{};
    OrderUnlinkAndDestroyRef orders_o6_target{};
    OrderUnlinkAndDestroyRef orders_o6_link_next{};
    OrderUnlinkAndDestroyRef orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    OrderUnlinkAndDestroyRef orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    OrderUnlinkAndDestroyRef orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    OrderUnlinkAndDestroyRef orders_o7_bound{};
    OrderUnlinkAndDestroyRef orders_o7_target{};
    OrderUnlinkAndDestroyRef orders_o7_link_next{};
    OrderUnlinkAndDestroyRef orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    OrderUnlinkAndDestroyRef orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    OrderUnlinkAndDestroyRef orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    OrderUnlinkAndDestroyRef orders_o8_bound{};
    OrderUnlinkAndDestroyRef orders_o8_target{};
    OrderUnlinkAndDestroyRef orders_o8_link_next{};
    OrderUnlinkAndDestroyRef orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    OrderUnlinkAndDestroyRef orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    OrderUnlinkAndDestroyRef orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    OrderUnlinkAndDestroyRef orders_o9_bound{};
    OrderUnlinkAndDestroyRef orders_o9_target{};
    OrderUnlinkAndDestroyRef orders_o9_link_next{};
    OrderUnlinkAndDestroyRef orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    OrderUnlinkAndDestroyRef orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    OrderUnlinkAndDestroyRef orders_o9_tail_b{};
    OrderUnlinkAndDestroyRef game_unit_begin{};
    OrderUnlinkAndDestroyRef game_unit_end{};
    int32_t game_def_count{};
    OrderUnlinkAndDestroyRef game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    OrderUnlinkAndDestroyRef motion_m0_object{};
    OrderUnlinkAndDestroyRef motion_m1_object{};
    OrderUnlinkAndDestroyRef motion_m0_goal{};
    OrderUnlinkAndDestroyRef motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    OrderUnlinkAndDestroyRef goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    OrderUnlinkAndDestroyRef game_pointer{};
    OrderUnlinkAndDestroyRef kind_table{};
    OrderUnlinkAndDestroyRef kind_table_end{};
    /// Index into order_unlink_and_destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into order_unlink_and_destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OrderUnlinkAndDestroyCase order_unlink_and_destroy_cases[] = {
    {"seed 2000006", {order_unlink_and_destroy_units, 0}, {order_unlink_and_destroy_orders, 228}, 1u, {-1, 0}, {order_unlink_and_destroy_orders, 114}, {-1, 0}, {2075393726, -1998344948, 1426597389}, {order_unlink_and_destroy_defs, 2028}, {order_unlink_and_destroy_players, 0}, {order_unlink_and_destroy_scripts, 0}, {-1, 0}, 159u, 67u, 822865280u, 258u, {order_unlink_and_destroy_motion, 64}, {-1, 0}, {-1, 0}, {-1295088901, 816555475, -970122053}, {order_unlink_and_destroy_defs, 1352}, {order_unlink_and_destroy_players, 256}, {order_unlink_and_destroy_scripts, 8}, {-1, 0}, 128u, 130u, 4043626731u, 4u, 112u, 694290373u, 1522577994u, {order_unlink_and_destroy_units, 0}, {-1, 0}, {-1, 0}, {order_unlink_and_destroy_orders, 114}, {12186224, 10245534, 24286316}, 879068107u, 126392677u, {-2145233449, -1719483397, -28990555, 202764573, -185136954, -1474853871}, {3, -1842197158, -1464503722}, 37889u, 910053059u, 0u, {-1, 0}, 53245744u, {-1, 0}, 2u, 245u, 1792383013u, 3824389423u, {-1, 0}, {-1, 0}, {-1, 0}, {order_unlink_and_destroy_orders, 228}, {5509920, 396295274, 25020839}, 3213017747u, 499842587u, {54418687, -593834673, 593401110, -830893848, 1895380378, -1627289249}, {2, 1679254604, -1689608093}, 8410816u, 1920181459u, 0u, {-1, 0}, 3687920455u, {-1, 0}, 1u, 150u, 1308120485u, 2933266019u, {-1, 0}, {-1, 0}, {-1, 0}, {order_unlink_and_destroy_orders, 342}, {30989476, 180658, 874352716}, 1151220614u, 4265210961u, {-691718904, 2095426170, -50635953, 1707925574, -1051736028, 824300577}, {1, -606326777, -431807543}, 135248u, 3397099103u, 0u, {-1, 0}, 2410967655u, {-1, 0}, 177u, 169u, 4289018199u, 1232164624u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {301972985, 777860601, -1800904568}, 2409412180u, 865166623u, {-110896570, -952094413, -308280960, 1604230728, 111989763, 431208629}, {-1174351097, -1402206761, -1240955844}, 2003154971u, 3434200360u, 2576143586u, {-1, 0}, 1627535402u, {-1, 0}, 9u, 28u, 2875414591u, 3439319469u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-830067896, 1980430687, 218149935}, 1798202445u, 1398105182u, {67480977, -2024965110, 826877420, -1419686442, -643671077, -906550185}, {-2100850743, 351034518, 1889842697}, 718881371u, 1356218706u, 2272651436u, {-1, 0}, 1986971164u, {-1, 0}, 10u, 173u, 1687654483u, 1160435901u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-644643901, -1801629194, -355313081}, 2462563274u, 3530025909u, {-851780707, 1601120153, -938012489, 1782403927, -894583556, -613265723}, {-939633264, -1530513930, 761290122}, 4243640994u, 842588144u, 287287667u, {-1, 0}, 1644615179u, {-1, 0}, 104u, 99u, 3515734467u, 1006903225u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1100965952, 1047592811, 304904965}, 886972867u, 3961589680u, {2000306747, -790983387, -1363943718, 2021030318, 1598006255, -1023352946}, {-958460618, -935194678, -1092982281}, 2407198885u, 4238948946u, 2810307523u, {-1, 0}, 3837790687u, {-1, 0}, 98u, 208u, 2896759702u, 917119515u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {801511055, 1340571780, 1092399263}, 921196568u, 2156108621u, {-1901980232, 1320879602, -290517776, -384801176, 1585415238, 1880454301}, {240238622, -65962537, -1495960510}, 66797036u, 3969349167u, 1207990214u, {-1, 0}, 2582250490u, {-1, 0}, 48u, 91u, 1666911630u, 1605587867u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1916467685, -1916247144, -1226880027}, 2883273396u, 2990132530u, {-127477923, 1931584891, -1236127428, -20125242, 494346172, 782040956}, {-1625825435, -74256872, 1818630960}, 1326045872u, 4288934783u, 3091603641u, {-1, 0}, 4134988977u, {-1, 0}, {order_unlink_and_destroy_units, 0}, {-1, 939528816}, 0, {order_unlink_and_destroy_defs, 0}, 3557814693u, 1u, 415818138u, 2u, 1u, 1232899077u, 2u, {1, 3}, 21322u, 3346288411u, {1, 1}, 56479u, 3355778587u, {3, 1}, 51681u, 1102319522u, {1, 3}, 14145u, 2110778157u, {1, 1}, 24815u, 391476443u, {2, 3}, 59700u, 2537379486u, 4812746u, 8409729u, 4812746u, 8443505u, 4812746u, 17425u, 4812746u, 8402656u, 4812746u, 8394240u, 4812746u, 29825u, 4812746u, 1024u, 4812746u, 17056u, {order_unlink_and_destroy_motion, 256}, {order_unlink_and_destroy_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_unlink_and_destroy_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_unlink_and_destroy_game, 0}, {order_unlink_and_destroy_kinds, 0}, {-1, 939642056}, 0, 0, 0, 0},
    {"seed 2000007", {order_unlink_and_destroy_units, 0}, {order_unlink_and_destroy_orders, 228}, 257u, {order_unlink_and_destroy_motion, 0}, {order_unlink_and_destroy_orders, 114}, {-1, 0}, {-1954619350, -1207240329, 61421125}, {order_unlink_and_destroy_defs, 3380}, {order_unlink_and_destroy_players, 0}, {order_unlink_and_destroy_scripts, 0}, {order_unlink_and_destroy_orders, 360}, 234u, 96u, 3775578620u, 2u, {-1, 0}, {-1, 0}, {-1, 0}, {1103719105, -21041751, 1114659244}, {order_unlink_and_destroy_defs, 0}, {order_unlink_and_destroy_players, 256}, {order_unlink_and_destroy_scripts, 8}, {-1, 0}, 196u, 153u, 1627676007u, 7u, 99u, 2670113949u, 2131966119u, {order_unlink_and_destroy_units, 0}, {-1, 0}, {-1, 0}, {order_unlink_and_destroy_orders, 114}, {25975944, 33289111, 1755200}, 4098407017u, 2209912459u, {-1134659105, 533835213, 1735067609, -174807503, 1258579352, 827837987}, {2, -872429683, 1388429130}, 30224u, 3462224458u, 0u, {order_unlink_and_destroy_orders, 228}, 3348181184u, {-1, 0}, 7u, 17u, 459433857u, 2782913864u, {order_unlink_and_destroy_units, 0}, {-1, 0}, {-1, 0}, {order_unlink_and_destroy_orders, 228}, {30665287, 32577365, 334823561}, 3479918107u, 279248175u, {1865027407, -155386386, 1226843310, -82998028, 418782749, -1114659993}, {0, 1669844548, -743477501}, 8393888u, 2550501932u, 0u, {-1, 0}, 1648420492u, {-1, 0}, 2u, 23u, 2197747336u, 3654601599u, {-1, 0}, {order_unlink_and_destroy_units, 0}, {-1, 0}, {order_unlink_and_destroy_orders, 342}, {26344277, -280113555, 1816067}, 1646634862u, 264867146u, {-226845382, -1704183980, -1940808713, 1523296352, -684699677, 121917477}, {1, -607850644, -2097101960}, 8410657u, 788248160u, 0u, {-1, 0}, 1589957915u, {-1, 0}, 196u, 240u, 2126317244u, 322427049u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-328000584, 1871698810, 150663242}, 2290154835u, 1919946246u, {95292446, 1100508936, -1018138700, 444044295, -166260740, -352844536}, {-1586006876, -1281771019, 273428326}, 565449590u, 3632976379u, 3557549185u, {-1, 0}, 3152644428u, {-1, 0}, 172u, 18u, 3045682830u, 2470754018u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1232702994, 1875524563, 1052360427}, 637505913u, 768313521u, {-949134017, -174333926, -1165722090, -1651363307, -1580269475, 2035586911}, {-1671474560, -1209902745, 1695950592}, 2671282331u, 1264475726u, 2456559269u, {-1, 0}, 648968537u, {-1, 0}, 251u, 4u, 98666866u, 2905977269u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {2069928628, 1861483343, 584606658}, 4205225682u, 3789737068u, {-1249043653, -878413426, -702094524, 1132636675, -828707550, -186485987}, {-357546499, -1543697478, 1405293855}, 494753871u, 2028506581u, 1125201660u, {-1, 0}, 3692955515u, {-1, 0}, 99u, 251u, 2203935038u, 3224135395u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-755747845, -974893442, -916544245}, 2718348660u, 3786009376u, {1165831558, -109174304, -1794779295, -757730763, -16782340, 1938632124}, {291639937, 896628760, 1413271809}, 227432431u, 688479894u, 1504207003u, {-1, 0}, 3806225030u, {-1, 0}, 225u, 243u, 2893162667u, 3313549080u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1642523895, 863357845, -891093930}, 946252450u, 1264655195u, {1766040734, -1478679370, 1782007667, -638212609, -1006364646, -1477965639}, {2031092486, 1466894462, 2054355598}, 2168859647u, 3271873923u, 1864872569u, {-1, 0}, 3027437421u, {-1, 0}, 98u, 183u, 1133994398u, 1530544076u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-2068478963, -1296827145, 1753364033}, 3876204004u, 4100549471u, {-111272930, 1634070384, 1308338069, 405436721, -1232985001, -1289808077}, {1859298863, 2029797284, 504415264}, 3557567018u, 2019627854u, 454506250u, {-1, 0}, 1127692241u, {-1, 0}, {order_unlink_and_destroy_units, 0}, {-1, 939528816}, 0, {order_unlink_and_destroy_defs, 0}, 2706372779u, 1u, 1756716287u, 1u, 1u, 1738916258u, 2u, {3, 2}, 21398u, 766255914u, {1, 3}, 37475u, 2081873735u, {1, 3}, 37656u, 1647415057u, {1, 2}, 18076u, 3030362718u, {3, 4}, 16443u, 2248136702u, {1, 4}, 663u, 2680121494u, 4812746u, 26321u, 4812746u, 8413712u, 4812746u, 12288u, 4812746u, 54449u, 4812746u, 50752u, 4812746u, 14065u, 4812746u, 8451201u, 4812746u, 8425600u, {order_unlink_and_destroy_motion, 256}, {order_unlink_and_destroy_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_unlink_and_destroy_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_unlink_and_destroy_game, 0}, {order_unlink_and_destroy_kinds, 0}, {-1, 939642056}, 0, 10, 0, 1},
    {"seed 2000012", {order_unlink_and_destroy_units, 0}, {order_unlink_and_destroy_orders, 114}, 1u, {order_unlink_and_destroy_motion, 0}, {order_unlink_and_destroy_orders, 114}, {-1, 0}, {-360882499, 1961956200, -2061812506}, {order_unlink_and_destroy_defs, 676}, {order_unlink_and_destroy_players, 0}, {order_unlink_and_destroy_scripts, 0}, {order_unlink_and_destroy_orders, 360}, 196u, 60u, 2566947232u, 258u, {-1, 0}, {-1, 0}, {-1, 0}, {227972554, 987296253, -1206963634}, {order_unlink_and_destroy_defs, 2028}, {order_unlink_and_destroy_players, 256}, {order_unlink_and_destroy_scripts, 8}, {order_unlink_and_destroy_orders, 246}, 106u, 147u, 1628038132u, 6u, 211u, 2460334820u, 2597612378u, {order_unlink_and_destroy_units, 0}, {-1, 0}, {-1, 0}, {order_unlink_and_destroy_orders, 114}, {11368508, 25982564, 4740110}, 2409026074u, 4016219888u, {-870080786, 1077814065, 256926397, 1677698302, 2070267534, -1254584876}, {5, 747552194, -1645835399}, 8397457u, 2142206269u, 0u, {order_unlink_and_destroy_orders, 228}, 2174402137u, {-1, 0}, 6u, 114u, 1860444224u, 3077485492u, {order_unlink_and_destroy_units, 0}, {order_unlink_and_destroy_units, 312}, {-1, 0}, {order_unlink_and_destroy_orders, 228}, {-1653133929, 30697696, 14764837}, 4195250847u, 3219955345u, {-1410614962, 1149301455, 33475523, -933349504, -613930441, 469369120}, {5, -2123255696, 1484952111}, 38592u, 3196068197u, 0u, {-1, 0}, 4013382227u, {-1, 0}, 2u, 140u, 4167058472u, 3964335960u, {-1, 0}, {order_unlink_and_destroy_units, 0}, {-1, 0}, {order_unlink_and_destroy_orders, 342}, {98438386, 26828163, 26718368}, 1672746337u, 3255892045u, {2118119137, -7181040, -197741304, 1885547555, -1458594608, 136544986}, {0, -145302185, -1283895799}, 8405233u, 3436248522u, 0u, {-1, 0}, 3193134014u, {-1, 0}, 91u, 253u, 3074021585u, 139749056u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {352891974, 1938736454, -806598027}, 2465983908u, 111958627u, {837807859, 1242363275, 1124205941, 1983393987, 1949135539, -1793814962}, {-1619736544, -932599784, 1345323789}, 1516302213u, 3047024109u, 757624541u, {-1, 0}, 1049102884u, {-1, 0}, 130u, 213u, 1297170121u, 999119405u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1981875351, -2133985744, -8990827}, 4127974967u, 3546622321u, {-1087538988, 382331183, 1450149881, 1955488401, -1554005729, 889034881}, {2052232599, 887905543, 1456518785}, 1075209889u, 344070336u, 2765902509u, {-1, 0}, 4290074825u, {-1, 0}, 127u, 155u, 3879247464u, 1783195218u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1763465357, -1547994923, 1486253605}, 1057101068u, 3386298493u, {1760971697, -1853401775, 511987751, 77575815, -1146430560, -83111377}, {-1467997304, 853527536, -1080792544}, 1759386184u, 3648962531u, 3738815714u, {-1, 0}, 268048192u, {-1, 0}, 233u, 109u, 2403355774u, 1597385785u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-862360255, -954824967, -285471043}, 2321071144u, 644065798u, {927674743, 2111488357, -1690828706, -45992665, -952659372, -1696852566}, {356674142, 1496927514, 1675403191}, 4117427170u, 3385469769u, 415952408u, {-1, 0}, 3828375324u, {-1, 0}, 85u, 131u, 230694154u, 3259637114u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1119441784, 1914995843, -1272566023}, 1323300517u, 2976570016u, {-1377085345, 452705999, -915446882, -2037738736, 1240978916, -634747807}, {-562378894, 1410089784, 1359908013}, 2482434272u, 4038071477u, 3070196070u, {-1, 0}, 1671505007u, {-1, 0}, 217u, 140u, 1729063831u, 3317963657u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1877605709, 1481185523, 297791064}, 1659343906u, 2618302067u, {1679295004, -282216943, 1679353382, 1667191624, -1342902861, 2047870674}, {595922263, -942005184, -383854391}, 1929107594u, 884544415u, 3482707898u, {-1, 0}, 523329387u, {-1, 0}, {order_unlink_and_destroy_units, 0}, {-1, 939528816}, 0, {order_unlink_and_destroy_defs, 0}, 2112040u, 1u, 906775493u, 1u, 1u, 72696453u, 2u, {1, 3}, 39533u, 749937767u, {2, 3}, 47845u, 901049622u, {2, 3}, 25392u, 2314928827u, {2, 2}, 27012u, 1352576377u, {4, 4}, 48316u, 2294193493u, {2, 1}, 9861u, 859779761u, 4812746u, 62080u, 4812746u, 58384u, 4812746u, 24721u, 4812746u, 63200u, 4812746u, 8406160u, 4812746u, 20608u, 4812746u, 8389296u, 4812746u, 45681u, {order_unlink_and_destroy_motion, 256}, {order_unlink_and_destroy_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_unlink_and_destroy_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_unlink_and_destroy_game, 0}, {order_unlink_and_destroy_kinds, 0}, {-1, 939642056}, 10, 7, 1, 2},
    {"seed 2000018", {order_unlink_and_destroy_units, 0}, {order_unlink_and_destroy_orders, 114}, 257u, {order_unlink_and_destroy_motion, 0}, {order_unlink_and_destroy_orders, 114}, {-1, 0}, {-593929253, 195708266, 602126793}, {order_unlink_and_destroy_defs, 0}, {order_unlink_and_destroy_players, 0}, {order_unlink_and_destroy_scripts, 0}, {order_unlink_and_destroy_orders, 246}, 32u, 255u, 2299120154u, 2u, {order_unlink_and_destroy_motion, 64}, {-1, 0}, {-1, 0}, {-1469854141, -455928746, 1298888762}, {order_unlink_and_destroy_defs, 0}, {order_unlink_and_destroy_players, 256}, {order_unlink_and_destroy_scripts, 8}, {-1, 0}, 207u, 139u, 3087951594u, 2u, 96u, 4031643481u, 3145329098u, {order_unlink_and_destroy_units, 0}, {order_unlink_and_destroy_units, 0}, {-1, 0}, {order_unlink_and_destroy_orders, 114}, {31844737, 14222086, 19188503}, 959141220u, 595093575u, {-530354017, 1080697671, -2074416762, -199040173, -1588446825, 712375879}, {3, -2030971927, 756619343}, 5793u, 3496157408u, 0u, {-1, 0}, 999301439u, {-1, 0}, 0u, 220u, 398655920u, 2304389960u, {-1, 0}, {order_unlink_and_destroy_units, 0}, {order_unlink_and_destroy_orders, 132}, {order_unlink_and_destroy_orders, 228}, {19741632, 23159343, 8418261}, 971912584u, 347475655u, {2025720432, -2013624440, 913730989, -2085242420, -1526181174, 1165617442}, {0, 983644243, -1463712186}, 16896u, 1646125985u, 0u, {-1, 0}, 324812341u, {-1, 0}, 207u, 193u, 567193346u, 1912354741u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {374827568, -1724653384, 1102501738}, 4028662311u, 3974516917u, {-118711699, 528545821, 283661276, 1223167029, 1690278082, 1666576689}, {1929662088, -1603055710, -110491839}, 2311916416u, 1058989086u, 2419584976u, {-1, 0}, 3564568566u, {-1, 0}, 114u, 178u, 3339230574u, 1073991868u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {2023619446, 966281583, 637769621}, 3402801229u, 1169337120u, {167954987, 1001910920, 2033491739, -1339636624, 2109142180, -949582955}, {-175035393, -851783032, 2048442013}, 3568183160u, 409257048u, 2636054991u, {-1, 0}, 3657250012u, {-1, 0}, 143u, 188u, 2945259239u, 2809133487u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1394378178, -1221581296, -843218231}, 3245808475u, 1636901109u, {-193207182, -1773543160, -411159620, 4047928, -1343646523, 861812189}, {1230506703, 1211635503, 292002401}, 2807211508u, 2389171266u, 3357241365u, {-1, 0}, 1697243193u, {-1, 0}, 110u, 161u, 4287327055u, 3468330494u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1587828092, 1434210393, 831841186}, 301883154u, 2576495004u, {731518924, 1159187677, 755655163, 1200823617, -1554070308, 57302782}, {1577250340, 2064357159, 872483280}, 2992335597u, 1070729390u, 2788757101u, {-1, 0}, 2036948855u, {-1, 0}, 180u, 37u, 342702766u, 3559703922u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-589904557, -1947710771, -729491147}, 3152642660u, 4279087478u, {1833560327, 1565329235, 1229203840, 1123924218, 1236452203, 707451652}, {1476794241, -1002887750, -246633891}, 3839898526u, 2967722039u, 3075401061u, {-1, 0}, 397173268u, {-1, 0}, 131u, 102u, 472032162u, 1116616361u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {254919684, -1046829988, 926725204}, 2541417839u, 4080615684u, {-1205060216, -868652410, -867001230, 1682890780, -1310016646, 909414200}, {1571309297, -71318262, 1624118309}, 3944105216u, 1434243003u, 1576203838u, {-1, 0}, 1704182564u, {-1, 0}, 63u, 179u, 1441017382u, 3559932150u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1509110465, -892686444, 2016698632}, 1991670594u, 2182255117u, {-633856348, -462243822, -580610838, -1329098282, 492004776, 1294857787}, {-1900603890, -492116331, 1903897737}, 2309675388u, 2183346174u, 2135701392u, {-1, 0}, 3463914159u, {-1, 0}, {order_unlink_and_destroy_units, 0}, {-1, 939528816}, 5, {order_unlink_and_destroy_defs, 0}, 3396252909u, 1u, 4468861u, 3u, 1u, 333545975u, 1u, {2, 2}, 42772u, 1479635736u, {4, 3}, 14454u, 2641955629u, {2, 3}, 53039u, 3466629615u, {4, 4}, 26835u, 1817443573u, {2, 1}, 42649u, 644579729u, {4, 4}, 29092u, 1635673352u, 4812746u, 5216u, 4812746u, 25120u, 4812746u, 172688u, 4812746u, 8437888u, 4812746u, 8406656u, 4812746u, 25265u, 4812746u, 8389249u, 4812746u, 8519856u, {order_unlink_and_destroy_motion, 256}, {order_unlink_and_destroy_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_unlink_and_destroy_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_unlink_and_destroy_game, 0}, {order_unlink_and_destroy_kinds, 0}, {-1, 939642056}, 17, 14, 3, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OrderUnlinkAndDestroyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OrderUnlinkAndDestroyChange order_unlink_and_destroy_changes[] = {
    {order_unlink_and_destroy_orders, 216, 0x00},
    {order_unlink_and_destroy_orders, 217, 0x00},
    {order_unlink_and_destroy_orders, 219, 0x00},
    {order_unlink_and_destroy_orders, 228, 0x14},
    {order_unlink_and_destroy_orders, 229, 0x28},
    {order_unlink_and_destroy_orders, 230, 0x5f},
    {order_unlink_and_destroy_orders, 246, 0xf4},
    {order_unlink_and_destroy_orders, 247, 0x31},
    {order_unlink_and_destroy_orders, 248, 0x5f},
    {order_unlink_and_destroy_orders, 319, 0x94},
    {order_unlink_and_destroy_units, 96, 0xe4},
    {order_unlink_and_destroy_orders, 114, 0x14},
    {order_unlink_and_destroy_orders, 115, 0x28},
    {order_unlink_and_destroy_orders, 116, 0x5f},
    {order_unlink_and_destroy_orders, 132, 0xf4},
    {order_unlink_and_destroy_orders, 133, 0x31},
    {order_unlink_and_destroy_orders, 134, 0x5f},
    {order_unlink_and_destroy_units, 96, 0x00},
    {order_unlink_and_destroy_units, 97, 0x00},
    {order_unlink_and_destroy_units, 99, 0x00},
    {order_unlink_and_destroy_orders, 114, 0x14},
    {order_unlink_and_destroy_orders, 115, 0x28},
    {order_unlink_and_destroy_orders, 116, 0x5f},
    {order_unlink_and_destroy_orders, 132, 0xf4},
    {order_unlink_and_destroy_orders, 133, 0x31},
    {order_unlink_and_destroy_orders, 134, 0x5f},
    {order_unlink_and_destroy_orders, 137, 0x00},
    {order_unlink_and_destroy_orders, 139, 0x00},
    {order_unlink_and_destroy_orders, 254, 0x00},
    {order_unlink_and_destroy_orders, 255, 0x00},
    {order_unlink_and_destroy_orders, 257, 0x00},
};
enum OrderUnlinkAndDestroyCalled : uint8_t { order_unlink_and_destroy_calls_alloc, order_unlink_and_destroy_calls_free, order_unlink_and_destroy_calls_signal, order_unlink_and_destroy_calls_drop, order_unlink_and_destroy_calls_choose, order_unlink_and_destroy_calls_weapon, order_unlink_and_destroy_calls_nearby, order_unlink_and_destroy_calls_circle, order_unlink_and_destroy_calls_ring, order_unlink_and_destroy_calls_rect, order_unlink_and_destroy_calls_replace, order_unlink_and_destroy_calls_piece, order_unlink_and_destroy_calls_handler, order_unlink_and_destroy_calls_release, order_unlink_and_destroy_calls_find, order_unlink_and_destroy_calls_start, order_unlink_and_destroy_calls_send, order_unlink_and_destroy_calls_activity_start, order_unlink_and_destroy_calls_activity_walk, order_unlink_and_destroy_calls_activity_send, order_unlink_and_destroy_calls_kind_name };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OrderUnlinkAndDestroyCall {
    OrderUnlinkAndDestroyCalled called{};
    uint8_t argument_count{};
    OrderUnlinkAndDestroyRef arguments[2]{};
    OrderUnlinkAndDestroyRef result{};
};
inline constexpr OrderUnlinkAndDestroyCall order_unlink_and_destroy_calls[] = {
    {order_unlink_and_destroy_calls_free, 1, {{order_unlink_and_destroy_orders, 228}}, {-1, 0}},
    {order_unlink_and_destroy_calls_signal, 2, {{order_unlink_and_destroy_units, 0}, {-1, 3}}, {-1, 0}},
    {order_unlink_and_destroy_calls_free, 1, {{order_unlink_and_destroy_orders, 114}}, {-1, 0}},
    {order_unlink_and_destroy_calls_signal, 2, {{order_unlink_and_destroy_units, 0}, {-1, 3}}, {-1, 0}},
    {order_unlink_and_destroy_calls_free, 1, {{order_unlink_and_destroy_orders, 114}}, {-1, 0}},
};
// End of reference cases kkhzkghwzq.
// clang-format on

// clang-format off
// Reference cases, generated: set xrzwkmjpjy, 3 cases. Do not edit by hand.
enum OrderMoveToQueueTailBuffer : int8_t { order_move_to_queue_tail_units, order_move_to_queue_tail_orders, order_move_to_queue_tail_game, order_move_to_queue_tail_players, order_move_to_queue_tail_defs, order_move_to_queue_tail_kinds, order_move_to_queue_tail_motion, order_move_to_queue_tail_points, order_move_to_queue_tail_goal_object, order_move_to_queue_tail_goals, order_move_to_queue_tail_scripts, order_move_to_queue_tail_names, order_move_to_queue_tail_choices };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OrderMoveToQueueTailRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OrderMoveToQueueTailCase {
    const char* name{};
    OrderMoveToQueueTailRef unit{};
    OrderMoveToQueueTailRef order{};
    uint16_t units_u0_slot{};
    OrderMoveToQueueTailRef units_u0_motion{};
    OrderMoveToQueueTailRef units_u0_node{};
    OrderMoveToQueueTailRef units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    OrderMoveToQueueTailRef units_u0_def{};
    OrderMoveToQueueTailRef units_u0_seat{};
    OrderMoveToQueueTailRef units_u0_script{};
    OrderMoveToQueueTailRef units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    OrderMoveToQueueTailRef units_u1_motion{};
    OrderMoveToQueueTailRef units_u1_node{};
    OrderMoveToQueueTailRef units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    OrderMoveToQueueTailRef units_u1_def{};
    OrderMoveToQueueTailRef units_u1_seat{};
    OrderMoveToQueueTailRef units_u1_script{};
    OrderMoveToQueueTailRef units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    OrderMoveToQueueTailRef orders_o1_bound{};
    OrderMoveToQueueTailRef orders_o1_target{};
    OrderMoveToQueueTailRef orders_o1_link_next{};
    OrderMoveToQueueTailRef orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    OrderMoveToQueueTailRef orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    OrderMoveToQueueTailRef orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    OrderMoveToQueueTailRef orders_o2_bound{};
    OrderMoveToQueueTailRef orders_o2_target{};
    OrderMoveToQueueTailRef orders_o2_link_next{};
    OrderMoveToQueueTailRef orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    OrderMoveToQueueTailRef orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    OrderMoveToQueueTailRef orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    OrderMoveToQueueTailRef orders_o3_bound{};
    OrderMoveToQueueTailRef orders_o3_target{};
    OrderMoveToQueueTailRef orders_o3_link_next{};
    OrderMoveToQueueTailRef orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    OrderMoveToQueueTailRef orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    OrderMoveToQueueTailRef orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    OrderMoveToQueueTailRef orders_o4_bound{};
    OrderMoveToQueueTailRef orders_o4_target{};
    OrderMoveToQueueTailRef orders_o4_link_next{};
    OrderMoveToQueueTailRef orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    OrderMoveToQueueTailRef orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    OrderMoveToQueueTailRef orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    OrderMoveToQueueTailRef orders_o5_bound{};
    OrderMoveToQueueTailRef orders_o5_target{};
    OrderMoveToQueueTailRef orders_o5_link_next{};
    OrderMoveToQueueTailRef orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    OrderMoveToQueueTailRef orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    OrderMoveToQueueTailRef orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    OrderMoveToQueueTailRef orders_o6_bound{};
    OrderMoveToQueueTailRef orders_o6_target{};
    OrderMoveToQueueTailRef orders_o6_link_next{};
    OrderMoveToQueueTailRef orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    OrderMoveToQueueTailRef orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    OrderMoveToQueueTailRef orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    OrderMoveToQueueTailRef orders_o7_bound{};
    OrderMoveToQueueTailRef orders_o7_target{};
    OrderMoveToQueueTailRef orders_o7_link_next{};
    OrderMoveToQueueTailRef orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    OrderMoveToQueueTailRef orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    OrderMoveToQueueTailRef orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    OrderMoveToQueueTailRef orders_o8_bound{};
    OrderMoveToQueueTailRef orders_o8_target{};
    OrderMoveToQueueTailRef orders_o8_link_next{};
    OrderMoveToQueueTailRef orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    OrderMoveToQueueTailRef orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    OrderMoveToQueueTailRef orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    OrderMoveToQueueTailRef orders_o9_bound{};
    OrderMoveToQueueTailRef orders_o9_target{};
    OrderMoveToQueueTailRef orders_o9_link_next{};
    OrderMoveToQueueTailRef orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    OrderMoveToQueueTailRef orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    OrderMoveToQueueTailRef orders_o9_tail_b{};
    OrderMoveToQueueTailRef game_unit_begin{};
    OrderMoveToQueueTailRef game_unit_end{};
    int32_t game_def_count{};
    OrderMoveToQueueTailRef game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    OrderMoveToQueueTailRef motion_m0_object{};
    OrderMoveToQueueTailRef motion_m1_object{};
    OrderMoveToQueueTailRef motion_m0_goal{};
    OrderMoveToQueueTailRef motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    OrderMoveToQueueTailRef goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    OrderMoveToQueueTailRef game_pointer{};
    OrderMoveToQueueTailRef kind_table{};
    OrderMoveToQueueTailRef kind_table_end{};
    /// Index into order_move_to_queue_tail_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr OrderMoveToQueueTailCase order_move_to_queue_tail_cases[] = {
    {"seed 3000009", {order_move_to_queue_tail_units, 0}, {-1, 0}, 1u, {-1, 0}, {-1, 0}, {order_move_to_queue_tail_orders, 114}, {1723422125, -845764917, 817268716}, {order_move_to_queue_tail_defs, 2028}, {order_move_to_queue_tail_players, 0}, {order_move_to_queue_tail_scripts, 0}, {order_move_to_queue_tail_orders, 474}, 113u, 118u, 957072030u, 258u, {order_move_to_queue_tail_motion, 64}, {-1, 0}, {-1, 0}, {1165802759, -1990543031, 269301872}, {order_move_to_queue_tail_defs, 676}, {order_move_to_queue_tail_players, 256}, {order_move_to_queue_tail_scripts, 8}, {order_move_to_queue_tail_orders, 360}, 199u, 1u, 3372345318u, 2u, 180u, 3860192553u, 3953323411u, {order_move_to_queue_tail_units, 0}, {-1, 0}, {-1, 0}, {order_move_to_queue_tail_orders, 114}, {1086644, 18263330, 27896481}, 1623486207u, 1315239474u, {-990309885, 832121535, -1927881768, -1680610002, 683515061, -29010656}, {2, 1459065890, 704857467}, 32897u, 1599152573u, 0u, {order_move_to_queue_tail_orders, 228}, 397491662u, {-1, 0}, 3u, 173u, 2240410073u, 3454749762u, {order_move_to_queue_tail_units, 0}, {-1, 0}, {-1, 0}, {order_move_to_queue_tail_orders, 228}, {23402112, 17153754, 20141348}, 3357021623u, 2675739872u, {-755893872, 1437753681, 714210877, -1080244650, -845895075, 1127997554}, {0, -1438758169, 254931350}, 131825u, 1608818710u, 0u, {order_move_to_queue_tail_orders, 342}, 3072768325u, {-1, 0}, 0u, 53u, 3150137957u, 2206197602u, {order_move_to_queue_tail_units, 0}, {order_move_to_queue_tail_units, 312}, {-1, 0}, {order_move_to_queue_tail_orders, 342}, {7356769, 23481441, 2980126}, 229481473u, 2073133559u, {1044889632, 238535457, 1008769288, -818913400, 1558610152, 327357493}, {5, -1926433240, 1859519580}, 8565808u, 2869979532u, 0u, {-1, 0}, 1645668636u, {-1, 0}, 2u, 101u, 149578916u, 3417200057u, {-1, 0}, {order_move_to_queue_tail_units, 0}, {-1, 0}, {order_move_to_queue_tail_orders, 456}, {25033105, 19853399, 8917051}, 3877799132u, 1083358976u, {-115072103, -676291726, 1594464957, -408969518, -1660990736, -1047563232}, {1, -1133278842, 1697041351}, 8437984u, 1963269427u, 0u, {-1, 0}, 46258722u, {-1, 0}, 84u, 69u, 3385872648u, 3184996080u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1495882868, 643514823, -2112661450}, 3416816444u, 1564258875u, {-1542633658, -1873434700, -1329231547, 1011359699, -906075830, -1087154303}, {1839247712, 169678950, -1960832722}, 2847350828u, 4225914965u, 2919015425u, {-1, 0}, 384798559u, {-1, 0}, 125u, 233u, 956580934u, 2149010560u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1500016675, -1158985419, -1434608973}, 1012216550u, 3678290850u, {2047560423, 2040777420, 531831953, -134131039, -1728681237, -523294722}, {-2111022810, 672868834, -372334255}, 2172087235u, 3991438660u, 1431242596u, {-1, 0}, 30960405u, {-1, 0}, 72u, 93u, 3798481612u, 1124647636u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {824148189, -510899265, 2005428098}, 343629310u, 2270224796u, {-150558323, 1691617878, 1447668665, 82444006, 1569803516, -170907237}, {-326824790, -283300254, 284699210}, 2745004754u, 3038884369u, 4011435936u, {-1, 0}, 2790555798u, {-1, 0}, 21u, 194u, 1354318019u, 1820495603u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1765606403, -31794365, 187684538}, 3471124102u, 747610140u, {-922368230, 1295073993, -933077027, -257000399, -635422971, 1155519941}, {1921152054, -1131287372, -1578980649}, 1673404907u, 1474385770u, 3699971180u, {-1, 0}, 1050248878u, {-1, 0}, 136u, 34u, 2264948735u, 318818688u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1277779864, -1667767595, 2036540627}, 2731544527u, 3323884859u, {530267527, 2102907858, 1654118596, -1469213597, 1189010291, 732840139}, {-1789037808, 1557315439, 1825834224}, 1694771317u, 3780507248u, 2900422173u, {-1, 0}, 2504115980u, {-1, 0}, {order_move_to_queue_tail_units, 0}, {-1, 939528816}, 2, {order_move_to_queue_tail_defs, 0}, 931350057u, 1u, 1313354232u, 2u, 1u, 3175565390u, 2u, {1, 3}, 14586u, 3717918537u, {3, 3}, 52226u, 570390341u, {2, 3}, 16827u, 4115265274u, {3, 3}, 24165u, 3477860732u, {4, 2}, 25740u, 95727632u, {3, 4}, 64057u, 3804955745u, 4812746u, 8438912u, 4812746u, 24576u, 4812746u, 156257u, 4812746u, 8441985u, 4812746u, 8396896u, 4812746u, 8406560u, 4812746u, 8421472u, 4812746u, 177168u, {order_move_to_queue_tail_motion, 256}, {order_move_to_queue_tail_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_move_to_queue_tail_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_move_to_queue_tail_game, 0}, {order_move_to_queue_tail_kinds, 0}, {-1, 939642056}, 0, 0},
    {"seed 3000010", {order_move_to_queue_tail_units, 0}, {order_move_to_queue_tail_orders, 228}, 257u, {order_move_to_queue_tail_motion, 0}, {order_move_to_queue_tail_orders, 114}, {-1, 0}, {-1711676440, 353539178, -1268710651}, {order_move_to_queue_tail_defs, 3380}, {order_move_to_queue_tail_players, 0}, {order_move_to_queue_tail_scripts, 0}, {order_move_to_queue_tail_orders, 588}, 50u, 62u, 3238865409u, 258u, {order_move_to_queue_tail_motion, 64}, {-1, 0}, {-1, 0}, {-1302630862, 741703292, -55750751}, {order_move_to_queue_tail_defs, 2028}, {order_move_to_queue_tail_players, 256}, {order_move_to_queue_tail_scripts, 8}, {order_move_to_queue_tail_orders, 246}, 238u, 51u, 3490635823u, 7u, 99u, 911394621u, 3088522437u, {order_move_to_queue_tail_units, 0}, {order_move_to_queue_tail_units, 0}, {-1, 0}, {order_move_to_queue_tail_orders, 114}, {8453087, 1039647, 30934968}, 2907710983u, 2609040175u, {-1643249188, -1736411642, 1583307238, 421243319, -377320575, -1498674952}, {5, 406205241, 343866929}, 8439361u, 720988434u, 0u, {order_move_to_queue_tail_orders, 228}, 4240340255u, {-1, 0}, 7u, 132u, 1920828976u, 2513390223u, {order_move_to_queue_tail_units, 0}, {order_move_to_queue_tail_units, 312}, {-1, 0}, {order_move_to_queue_tail_orders, 228}, {-1269608726, 21738087, 6396187}, 2192317218u, 952312582u, {-925210697, 28602753, 2131156515, 1017078786, -738800211, 1110341900}, {5, -2122140839, 718728461}, 8446064u, 3817408380u, 0u, {order_move_to_queue_tail_orders, 456}, 2948218671u, {-1, 0}, 7u, 118u, 2578228584u, 2906496682u, {-1, 0}, {order_move_to_queue_tail_units, 0}, {order_move_to_queue_tail_orders, 132}, {order_move_to_queue_tail_orders, 342}, {6543120, 140510218, 14470491}, 109217120u, 2482725015u, {47584003, -697010088, 1989527559, 1027389037, -707186379, -1945964150}, {5, 801858424, 925636586}, 8430656u, 1389900054u, 0u, {-1, 0}, 3416372747u, {-1, 0}, 0u, 65u, 4266238033u, 2184645426u, {order_move_to_queue_tail_units, 0}, {order_move_to_queue_tail_units, 0}, {order_move_to_queue_tail_orders, 360}, {order_move_to_queue_tail_orders, 456}, {25701669, 30342025, 23599222}, 3190262189u, 2907949732u, {1424176199, 2131911474, 1576233864, 550243049, -1816248831, -608652290}, {3, -1111711804, -423291866}, 14016u, 2212222571u, 0u, {-1, 0}, 3687814880u, {-1, 0}, 3u, 94u, 1046840225u, 1277505995u, {-1, 0}, {order_move_to_queue_tail_units, 0}, {order_move_to_queue_tail_orders, 474}, {order_move_to_queue_tail_orders, 570}, {16512777, 10296085, 23680566}, 254826353u, 3188770398u, {2108814163, 950920574, 72255647, 2130527249, 429845230, 1554667887}, {4, -1458219482, 2044947982}, 9969u, 2467080236u, 0u, {-1, 0}, 3341569576u, {-1, 0}, 115u, 119u, 1163068709u, 2600553502u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-489128257, 1290989368, 866718194}, 595361305u, 996016262u, {-1835460351, -2037032323, -1769505136, 1409090938, -1726634317, -1782982126}, {1904369807, -1881123194, 589977566}, 1407567350u, 2150988603u, 3306397394u, {-1, 0}, 1878602614u, {-1, 0}, 29u, 234u, 1814049213u, 685978230u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1692962528, -749060967, 233015645}, 3855282201u, 3271045725u, {1389228164, 2004736938, 1293371502, 658609667, -1514249053, 1282160374}, {-1662982577, -2063495877, 544234088}, 1284813110u, 2364641679u, 1724248847u, {-1, 0}, 3425408253u, {-1, 0}, 71u, 79u, 1617475214u, 2710632338u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1396698179, 2018293784, 112605279}, 4127893665u, 3234200814u, {-1806144766, -1103850402, -1151925727, 963836584, -1562444069, -575558791}, {-218030634, -942865173, -1923432669}, 2372468220u, 3358697079u, 1662531848u, {-1, 0}, 3810027924u, {-1, 0}, 161u, 23u, 3781698374u, 1158850822u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {377373439, 437809167, -1758799261}, 1086150224u, 2761117195u, {1729846498, -1671147903, -1556549829, 1696979668, 295274635, 832037167}, {2080282934, -1277581798, 1682839415}, 1924407495u, 591120817u, 464867927u, {-1, 0}, 2382544808u, {-1, 0}, {order_move_to_queue_tail_units, 0}, {-1, 939528816}, 3, {order_move_to_queue_tail_defs, 0}, 1010513673u, 1u, 1281178510u, 2u, 1u, 2153433306u, 1u, {4, 4}, 61053u, 4051528506u, {3, 1}, 9535u, 1134010373u, {1, 3}, 18496u, 3006511964u, {4, 2}, 25149u, 4250353390u, {1, 4}, 53909u, 1193125403u, {2, 4}, 19524u, 909851451u, 4812746u, 8418944u, 4812746u, 143888u, 4812746u, 34432u, 4812746u, 8405664u, 4812746u, 5312u, 4812746u, 20689u, 4812746u, 4288u, 4812746u, 8430080u, {order_move_to_queue_tail_motion, 256}, {order_move_to_queue_tail_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_move_to_queue_tail_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_move_to_queue_tail_game, 0}, {order_move_to_queue_tail_kinds, 0}, {-1, 939642056}, 0, 8},
    {"seed 3000027", {order_move_to_queue_tail_units, 0}, {order_move_to_queue_tail_orders, 114}, 1u, {order_move_to_queue_tail_motion, 0}, {order_move_to_queue_tail_orders, 114}, {-1, 0}, {1305182424, -2017241040, 1952506898}, {order_move_to_queue_tail_defs, 676}, {order_move_to_queue_tail_players, 0}, {order_move_to_queue_tail_scripts, 0}, {-1, 0}, 52u, 237u, 3104181646u, 258u, {order_move_to_queue_tail_motion, 64}, {-1, 0}, {-1, 0}, {2084192476, -1340439732, -300081707}, {order_move_to_queue_tail_defs, 1352}, {order_move_to_queue_tail_players, 256}, {order_move_to_queue_tail_scripts, 8}, {order_move_to_queue_tail_orders, 360}, 58u, 130u, 2835656309u, 1u, 115u, 771753745u, 4070849632u, {order_move_to_queue_tail_units, 0}, {-1, 0}, {-1, 0}, {order_move_to_queue_tail_orders, 114}, {7664135, 6888885, 15508971}, 1586354131u, 1787787496u, {936738305, -1699261589, 1805347782, -627655081, -1495840807, -1952163537}, {3, -2033867236, 1925307647}, 8393296u, 1859602770u, 0u, {order_move_to_queue_tail_orders, 228}, 2018778924u, {-1, 0}, 4u, 108u, 354966636u, 3390567612u, {order_move_to_queue_tail_units, 0}, {-1, 0}, {-1, 0}, {order_move_to_queue_tail_orders, 228}, {14240199, 16668648, 23401901}, 337840661u, 3646129157u, {-1816302228, -66142492, 1368869549, -1600884916, -2101164110, -1666596952}, {0, 1186664778, -1227218077}, 29744u, 2107779600u, 0u, {-1, 0}, 619117152u, {-1, 0}, 1u, 224u, 3227641801u, 1871169895u, {-1, 0}, {order_move_to_queue_tail_units, 312}, {-1, 0}, {order_move_to_queue_tail_orders, 342}, {23562480, 2016660, 20904225}, 1424217980u, 4018425658u, {-1442529941, -2003717025, 2103140626, 1046223982, 132239942, -2004312366}, {1, 1056866330, 827022308}, 8396817u, 1023452024u, 0u, {-1, 0}, 77155887u, {-1, 0}, 142u, 214u, 4045087127u, 806939491u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-2082003207, -2143381051, 868489350}, 2856623468u, 80294552u, {1910397301, -454810195, 1785136421, -759174972, -615997961, -701159412}, {363242326, -129206864, -1447848083}, 2962555522u, 141301472u, 3703186616u, {-1, 0}, 2642443630u, {-1, 0}, 120u, 198u, 1334532294u, 3068320623u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1550252200, -318465231, -1305345024}, 2768098937u, 3631076704u, {989684736, 1507379454, 1478638397, -134805633, -200969581, 280021176}, {1029587211, 1519660340, 963286797}, 451632072u, 1138623265u, 4109778300u, {-1, 0}, 1483554512u, {-1, 0}, 107u, 130u, 2211314468u, 2844117872u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {227779493, 1157682582, -1443531857}, 4153580943u, 541514846u, {-2107550024, -1099538813, -1050243504, 87836358, 830260916, -1662493119}, {1931907057, -104387267, -1871650131}, 142971743u, 3878415144u, 3550111727u, {-1, 0}, 1939784668u, {-1, 0}, 238u, 19u, 1007433599u, 3868380110u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1115804507, 1706781422, 338918717}, 151584279u, 3481844530u, {-985890843, 316647973, 351552744, 289952092, 1998078285, -1727396747}, {-383918505, 137752764, 1919376909}, 2909858078u, 3124582359u, 137382196u, {-1, 0}, 600833631u, {-1, 0}, 253u, 231u, 2104791214u, 54904030u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1072333039, -1860536918, 709105117}, 3070481890u, 2051118237u, {1385172596, 948591803, 280863637, 1025863602, -1967153989, 1546700239}, {-710281493, -2048358031, 203063634}, 3660383754u, 660804860u, 4201281090u, {-1, 0}, 552595059u, {-1, 0}, 131u, 101u, 2886671818u, 3111729201u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1368766158, 248293480, -469937016}, 1692563454u, 1772748016u, {-1865602421, -2045355803, -330231200, 229890222, -1570612131, -724001399}, {710023581, 1162881165, 1215610125}, 628829703u, 1472603418u, 4290820520u, {-1, 0}, 4132206482u, {-1, 0}, {order_move_to_queue_tail_units, 0}, {-1, 939528816}, 5, {order_move_to_queue_tail_defs, 0}, 3644281394u, 1u, 1869887489u, 0u, 1u, 712231701u, 3u, {3, 2}, 59387u, 825823549u, {2, 2}, 50115u, 3645772849u, {4, 4}, 47595u, 568511306u, {1, 1}, 25574u, 907935643u, {2, 2}, 10068u, 1384773246u, {2, 4}, 11989u, 1512202461u, 4812746u, 50304u, 4812746u, 54913u, 4812746u, 8409713u, 4812746u, 58481u, 4812746u, 8426496u, 4812746u, 29328u, 4812746u, 12849u, 4812746u, 168673u, {order_move_to_queue_tail_motion, 256}, {order_move_to_queue_tail_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_move_to_queue_tail_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_move_to_queue_tail_game, 0}, {order_move_to_queue_tail_kinds, 0}, {-1, 939642056}, 8, 7},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OrderMoveToQueueTailChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OrderMoveToQueueTailChange order_move_to_queue_tail_changes[] = {
    {order_move_to_queue_tail_orders, 216, 0xc8},
    {order_move_to_queue_tail_orders, 217, 0x14},
    {order_move_to_queue_tail_orders, 330, 0x00},
    {order_move_to_queue_tail_orders, 331, 0x00},
    {order_move_to_queue_tail_orders, 333, 0x00},
    {order_move_to_queue_tail_orders, 558, 0xe4},
    {order_move_to_queue_tail_orders, 559, 0x13},
    {order_move_to_queue_tail_orders, 561, 0x38},
    {order_move_to_queue_tail_units, 96, 0xe4},
    {order_move_to_queue_tail_orders, 216, 0x00},
    {order_move_to_queue_tail_orders, 217, 0x00},
    {order_move_to_queue_tail_orders, 219, 0x00},
    {order_move_to_queue_tail_orders, 330, 0x72},
    {order_move_to_queue_tail_orders, 331, 0x13},
    {order_move_to_queue_tail_orders, 333, 0x38},
};
// End of reference cases xrzwkmjpjy.
// clang-format on

// clang-format off
// Reference cases, generated: set rtkxvghvqv, 6 cases. Do not edit by hand.
enum OrderInsertInQueueBuffer : int8_t { order_insert_in_queue_units, order_insert_in_queue_orders, order_insert_in_queue_game, order_insert_in_queue_players, order_insert_in_queue_defs, order_insert_in_queue_kinds, order_insert_in_queue_motion, order_insert_in_queue_points, order_insert_in_queue_goal_object, order_insert_in_queue_goals, order_insert_in_queue_scripts, order_insert_in_queue_names, order_insert_in_queue_choices };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OrderInsertInQueueRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OrderInsertInQueueCase {
    const char* name{};
    OrderInsertInQueueRef unit{};
    OrderInsertInQueueRef order{};
    OrderInsertInQueueRef before{};
    uint16_t units_u0_slot{};
    OrderInsertInQueueRef units_u0_motion{};
    OrderInsertInQueueRef units_u0_node{};
    OrderInsertInQueueRef units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    OrderInsertInQueueRef units_u0_def{};
    OrderInsertInQueueRef units_u0_seat{};
    OrderInsertInQueueRef units_u0_script{};
    OrderInsertInQueueRef units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    OrderInsertInQueueRef units_u1_motion{};
    OrderInsertInQueueRef units_u1_node{};
    OrderInsertInQueueRef units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    OrderInsertInQueueRef units_u1_def{};
    OrderInsertInQueueRef units_u1_seat{};
    OrderInsertInQueueRef units_u1_script{};
    OrderInsertInQueueRef units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    OrderInsertInQueueRef orders_o1_bound{};
    OrderInsertInQueueRef orders_o1_target{};
    OrderInsertInQueueRef orders_o1_link_next{};
    OrderInsertInQueueRef orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    OrderInsertInQueueRef orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    OrderInsertInQueueRef orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    OrderInsertInQueueRef orders_o2_bound{};
    OrderInsertInQueueRef orders_o2_target{};
    OrderInsertInQueueRef orders_o2_link_next{};
    OrderInsertInQueueRef orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    OrderInsertInQueueRef orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    OrderInsertInQueueRef orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    OrderInsertInQueueRef orders_o3_bound{};
    OrderInsertInQueueRef orders_o3_target{};
    OrderInsertInQueueRef orders_o3_link_next{};
    OrderInsertInQueueRef orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    OrderInsertInQueueRef orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    OrderInsertInQueueRef orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    OrderInsertInQueueRef orders_o4_bound{};
    OrderInsertInQueueRef orders_o4_target{};
    OrderInsertInQueueRef orders_o4_link_next{};
    OrderInsertInQueueRef orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    OrderInsertInQueueRef orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    OrderInsertInQueueRef orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    OrderInsertInQueueRef orders_o5_bound{};
    OrderInsertInQueueRef orders_o5_target{};
    OrderInsertInQueueRef orders_o5_link_next{};
    OrderInsertInQueueRef orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    OrderInsertInQueueRef orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    OrderInsertInQueueRef orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    OrderInsertInQueueRef orders_o6_bound{};
    OrderInsertInQueueRef orders_o6_target{};
    OrderInsertInQueueRef orders_o6_link_next{};
    OrderInsertInQueueRef orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    OrderInsertInQueueRef orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    OrderInsertInQueueRef orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    OrderInsertInQueueRef orders_o7_bound{};
    OrderInsertInQueueRef orders_o7_target{};
    OrderInsertInQueueRef orders_o7_link_next{};
    OrderInsertInQueueRef orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    OrderInsertInQueueRef orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    OrderInsertInQueueRef orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    OrderInsertInQueueRef orders_o8_bound{};
    OrderInsertInQueueRef orders_o8_target{};
    OrderInsertInQueueRef orders_o8_link_next{};
    OrderInsertInQueueRef orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    OrderInsertInQueueRef orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    OrderInsertInQueueRef orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    OrderInsertInQueueRef orders_o9_bound{};
    OrderInsertInQueueRef orders_o9_target{};
    OrderInsertInQueueRef orders_o9_link_next{};
    OrderInsertInQueueRef orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    OrderInsertInQueueRef orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    OrderInsertInQueueRef orders_o9_tail_b{};
    OrderInsertInQueueRef game_unit_begin{};
    OrderInsertInQueueRef game_unit_end{};
    int32_t game_def_count{};
    OrderInsertInQueueRef game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    OrderInsertInQueueRef motion_m0_object{};
    OrderInsertInQueueRef motion_m1_object{};
    OrderInsertInQueueRef motion_m0_goal{};
    OrderInsertInQueueRef motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    OrderInsertInQueueRef goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    OrderInsertInQueueRef game_pointer{};
    OrderInsertInQueueRef kind_table{};
    OrderInsertInQueueRef kind_table_end{};
    /// Index into order_insert_in_queue_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into order_insert_in_queue_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OrderInsertInQueueCase order_insert_in_queue_cases[] = {
    {"seed 4000012", {order_insert_in_queue_units, 0}, {order_insert_in_queue_orders, 456}, {-1, 0}, 1u, {-1, 0}, {order_insert_in_queue_orders, 342}, {order_insert_in_queue_orders, 228}, {1226440555, -1470093775, 946625570}, {order_insert_in_queue_defs, 1352}, {order_insert_in_queue_players, 0}, {order_insert_in_queue_scripts, 0}, {-1, 0}, 75u, 65u, 2298857103u, 258u, {order_insert_in_queue_motion, 64}, {-1, 0}, {-1, 0}, {997394472, 347244403, -809210115}, {order_insert_in_queue_defs, 0}, {order_insert_in_queue_players, 256}, {order_insert_in_queue_scripts, 8}, {order_insert_in_queue_orders, 132}, 213u, 78u, 3238178210u, 5u, 173u, 1277629185u, 1722540130u, {-1, 0}, {order_insert_in_queue_units, 312}, {-1, 0}, {order_insert_in_queue_orders, 114}, {9891785, 12765036, 32705354}, 1883642415u, 3547846254u, {519722195, -664550781, -1504861734, 1554773185, 1682669272, 2040469776}, {0, -496575107, 15028921}, 8442592u, 1193566116u, 0u, {-1, 0}, 1455915084u, {-1, 0}, 3u, 76u, 1547465944u, 2253188265u, {order_insert_in_queue_units, 0}, {-1, 0}, {-1, 0}, {order_insert_in_queue_orders, 228}, {12397461, 7990199, 517077526}, 334917951u, 1743652151u, {1314809075, -624363533, 1122519272, 895012690, -1159612309, 813649213}, {5, 1131070570, 1729542841}, 168113u, 537123971u, 0u, {-1, 0}, 702658570u, {-1, 0}, 2u, 21u, 2083163065u, 2263490551u, {order_insert_in_queue_units, 0}, {-1, 0}, {-1, 0}, {order_insert_in_queue_orders, 342}, {20235925, 30893500, 2097881}, 4017720916u, 148848813u, {-107443768, -56734056, -1662528514, -1248053518, 1527743795, -559961081}, {4, 2034517306, -846412629}, 17089u, 2567898595u, 0u, {-1, 0}, 1339588218u, {-1, 0}, 2u, 211u, 1004318797u, 394105415u, {-1, 0}, {-1, 0}, {-1, 0}, {order_insert_in_queue_orders, 456}, {3016289, 2048154726, 23799596}, 2317944755u, 4047071580u, {1581411829, 1818510699, 2112075503, 1827945840, -2146217091, -1511240157}, {1, -1874146291, -257288728}, 8573057u, 3200559774u, 0u, {-1, 0}, 1501074933u, {-1, 0}, 89u, 43u, 1316110182u, 977374857u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {2038809441, -52825803, -1659291382}, 4248610518u, 1428952709u, {677868059, 44716073, 1564859326, 545225799, 822643772, 829199131}, {-1023676132, 668844400, 1635934121}, 1687828690u, 1401768786u, 2785653249u, {-1, 0}, 2574425733u, {-1, 0}, 84u, 149u, 3493027874u, 987281689u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1836420252, 1077231607, 515780178}, 3052699368u, 2131041404u, {1305785625, -1249317662, -1433672216, 283594899, -1537412919, 1929146507}, {1631629661, -1710327832, -895946831}, 985277638u, 3128533303u, 1170195736u, {-1, 0}, 512747862u, {-1, 0}, 4u, 99u, 956241788u, 2551166196u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1129221060, -723445305, 216647499}, 3021411371u, 2228859682u, {-452401668, -816562745, 1433653137, -1128348687, -52763727, -1254166777}, {1931040360, 1666919106, -965848669}, 2266809934u, 3849600292u, 952174028u, {-1, 0}, 392804336u, {-1, 0}, 91u, 15u, 790910586u, 411293039u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {669944696, 650114872, -749995628}, 593287848u, 3107541804u, {-120599870, 862374697, -1435477208, -2085322782, -2058419962, -929987183}, {-61281920, -864305228, -903795662}, 457467841u, 1614647295u, 3917669598u, {-1, 0}, 372683794u, {-1, 0}, 72u, 111u, 211897823u, 2253214994u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1324388411, -1039411586, -1605564004}, 783265091u, 3153311936u, {1368393749, 1120046044, 1687765504, -671749652, 868470152, 70254225}, {-2075537777, 244742179, -203594326}, 2993244638u, 4043983511u, 3007717851u, {-1, 0}, 2563913413u, {-1, 0}, {order_insert_in_queue_units, 0}, {-1, 939528816}, 6, {order_insert_in_queue_defs, 0}, 2736289335u, 1u, 2043452260u, 1u, 0u, 1275332176u, 2u, {4, 3}, 4235u, 1426220759u, {1, 2}, 42211u, 772699896u, {1, 4}, 13356u, 2613482876u, {1, 2}, 53374u, 2237690641u, {1, 4}, 24943u, 145202172u, {4, 2}, 27614u, 469705066u, 4812746u, 8393872u, 4812746u, 29360u, 4812746u, 165505u, 4812746u, 26113u, 4812746u, 58896u, 4812746u, 8521217u, 4812746u, 8413393u, 4812746u, 8442576u, {order_insert_in_queue_motion, 256}, {order_insert_in_queue_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_insert_in_queue_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_insert_in_queue_game, 0}, {order_insert_in_queue_kinds, 0}, {-1, 939642056}, 0, 5, 0, 0},
    {"seed 4000013", {order_insert_in_queue_units, 0}, {order_insert_in_queue_orders, 570}, {-1, 0}, 1u, {order_insert_in_queue_motion, 0}, {order_insert_in_queue_orders, 342}, {order_insert_in_queue_orders, 228}, {-587015511, 1285589442, -293337394}, {order_insert_in_queue_defs, 1352}, {order_insert_in_queue_players, 0}, {order_insert_in_queue_scripts, 0}, {order_insert_in_queue_orders, 474}, 188u, 141u, 4043516494u, 258u, {order_insert_in_queue_motion, 64}, {-1, 0}, {-1, 0}, {1101573969, -602535056, -1300710324}, {order_insert_in_queue_defs, 0}, {order_insert_in_queue_players, 256}, {order_insert_in_queue_scripts, 8}, {order_insert_in_queue_orders, 246}, 171u, 146u, 3774974136u, 0u, 181u, 1234454224u, 3900877013u, {-1, 0}, {order_insert_in_queue_units, 312}, {-1, 0}, {order_insert_in_queue_orders, 114}, {4006772, 6003462, 7462121}, 184378559u, 1798317770u, {-1832683778, 2139477744, 1848459261, -208823916, 1465385131, -1092343123}, {5, 1971378601, -1207168877}, 8574480u, 3264081472u, 0u, {-1, 0}, 2550132130u, {-1, 0}, 6u, 44u, 3459953825u, 2373813876u, {order_insert_in_queue_units, 0}, {order_insert_in_queue_units, 312}, {order_insert_in_queue_orders, 132}, {order_insert_in_queue_orders, 228}, {22161690, 3773924, 2373879}, 1258677146u, 430824449u, {-409464841, 716506180, -846861798, 1746197849, -2075192250, -1103428731}, {0, -655843117, 1386640362}, 8569953u, 3327216977u, 0u, {-1, 0}, 278417196u, {-1, 0}, 6u, 226u, 4145496356u, 4181875039u, {order_insert_in_queue_units, 0}, {-1, 0}, {-1, 0}, {order_insert_in_queue_orders, 342}, {18405060, 8701068, 18950550}, 1122761279u, 2284624329u, {2040740899, -624085712, -250975323, 866920154, 1502646593, 1017775933}, {1, 1955114819, 1300169107}, 8442001u, 1320594876u, 0u, {-1, 0}, 4214056892u, {-1, 0}, 0u, 189u, 1626999397u, 392293758u, {-1, 0}, {order_insert_in_queue_units, 0}, {-1, 0}, {order_insert_in_queue_orders, 456}, {15081430, 1959522950, 33407283}, 1515465318u, 1007171754u, {1488044452, 1881885990, 679460289, 658093666, 793390488, 903480420}, {1, -1610928835, -1312624013}, 21009u, 380748400u, 0u, {-1, 0}, 4043666671u, {-1, 0}, 2u, 220u, 2254168937u, 3169398896u, {-1, 0}, {-1, 0}, {-1, 0}, {order_insert_in_queue_orders, 570}, {18330039, 1839181, 23849135}, 2182405184u, 705085774u, {-1212124295, -1940981138, 862023183, -894391617, 587435212, 31364513}, {4, 697374917, 1539181985}, 29728u, 593615725u, 0u, {-1, 0}, 427989515u, {-1, 0}, 212u, 80u, 3712007928u, 2573512023u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1794691792, 1686354272, 1717151319}, 16682206u, 4257327596u, {-680132654, 2038364469, 1834567993, -877188154, -147822463, -1104771151}, {-1262318599, 1376189895, 980760600}, 867738307u, 3690657619u, 654995131u, {-1, 0}, 830095733u, {-1, 0}, 63u, 219u, 1524332767u, 2379269599u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {939950634, -533366933, -1780600601}, 731765190u, 2215600916u, {1708602210, -186817185, 1453557220, -436352117, -853787539, 413572485}, {-1445111346, 1584893756, 1570457204}, 2683193118u, 3065528216u, 2552725661u, {-1, 0}, 1857455207u, {-1, 0}, 58u, 39u, 2520042191u, 3804791385u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1560758248, 176668229, 1420000418}, 1574110745u, 2669095601u, {845661617, -1864262663, -800871178, 511376664, 2061656948, -418120078}, {-2090618468, 1599679924, 656246947}, 1463670599u, 1467839501u, 3328816787u, {-1, 0}, 3889067790u, {-1, 0}, 185u, 63u, 857329238u, 1353870559u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1206269141, -1360946891, 623480086}, 2246290739u, 4176680753u, {-658883237, 2100512947, -1870563711, 1953512585, 264604249, 1867536094}, {-721475717, 840675603, -1022913809}, 437723650u, 884258825u, 3574395827u, {-1, 0}, 606894030u, {-1, 0}, {order_insert_in_queue_units, 0}, {-1, 939528816}, 3, {order_insert_in_queue_defs, 0}, 2821612131u, 1u, 2111337144u, 0u, 1u, 3768395171u, 1u, {1, 4}, 63639u, 3238367575u, {2, 3}, 42029u, 2280245637u, {4, 2}, 35157u, 1592438521u, {1, 4}, 8184u, 1298474323u, {2, 3}, 36376u, 261056300u, {4, 4}, 20690u, 291128765u, 4812746u, 8443025u, 4812746u, 8394256u, 4812746u, 8544912u, 4812746u, 8445953u, 4812746u, 8393265u, 4812746u, 8409217u, 4812746u, 8389729u, 4812746u, 46609u, {order_insert_in_queue_motion, 256}, {order_insert_in_queue_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_insert_in_queue_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_insert_in_queue_game, 0}, {order_insert_in_queue_kinds, 0}, {-1, 939642056}, 5, 6, 0, 1},
    {"seed 4000015", {order_insert_in_queue_units, 0}, {order_insert_in_queue_orders, 228}, {-1, 0}, 1u, {order_insert_in_queue_motion, 0}, {-1, 0}, {order_insert_in_queue_orders, 114}, {532423272, -438526576, -1145408953}, {order_insert_in_queue_defs, 2704}, {order_insert_in_queue_players, 0}, {order_insert_in_queue_scripts, 0}, {-1, 0}, 124u, 34u, 2164459593u, 258u, {order_insert_in_queue_motion, 64}, {-1, 0}, {-1, 0}, {-732621079, -1484146675, -2122163863}, {order_insert_in_queue_defs, 1352}, {order_insert_in_queue_players, 256}, {order_insert_in_queue_scripts, 8}, {-1, 0}, 95u, 249u, 1342284639u, 4u, 217u, 101539564u, 398559364u, {order_insert_in_queue_units, 0}, {-1, 0}, {-1, 0}, {order_insert_in_queue_orders, 114}, {20173366, 31096800, 17707367}, 3817933894u, 2167145482u, {872800092, 1915555275, -1592490975, 59187657, 275787990, -617248893}, {3, -162656934, -883981400}, 151697u, 1948047659u, 0u, {-1, 0}, 134223959u, {-1, 0}, 7u, 62u, 84579949u, 2938416206u, {-1, 0}, {-1, 0}, {-1, 0}, {order_insert_in_queue_orders, 228}, {-1387640904, 17914851, 5056269}, 1463864579u, 2465317907u, {-468855702, -1902649750, -569492441, 684772514, 433460224, -1315353397}, {3, -266644265, -893465737}, 8417393u, 892284941u, 0u, {-1, 0}, 3069299418u, {-1, 0}, 88u, 130u, 2904058199u, 2791960718u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1753748750, 790258470, 212648377}, 133092724u, 1967604052u, {819753890, 1806037558, 1770536999, 1344179393, -1319408574, 1186662219}, {-333645790, 269005934, -701787476}, 733369075u, 3705668327u, 1261247385u, {-1, 0}, 3818371446u, {-1, 0}, 106u, 39u, 663750926u, 4035612822u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-241681766, 799751711, 1165475659}, 3780003460u, 440703787u, {-1391048485, -441564803, -1648426979, -902871389, 2107493406, 1205054513}, {2028418683, 1529558159, -1964802030}, 2799046946u, 4206757947u, 1285015815u, {-1, 0}, 56166492u, {-1, 0}, 213u, 168u, 2165102652u, 1533145625u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1048645240, -156222513, -922892725}, 1990677617u, 420378309u, {755046638, -846781472, 379442365, 760116664, -1663464252, 90838756}, {-1319103777, -733035774, -1979832395}, 3961292561u, 3811423406u, 3803418674u, {-1, 0}, 2248578408u, {-1, 0}, 157u, 186u, 1930349675u, 4210875498u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1329870482, -78358151, 2131978692}, 1465383665u, 2839040085u, {-983132084, -611484645, -171252324, -2040589024, -73413379, 1108202077}, {-259538498, 514898214, 991674476}, 567958791u, 623611770u, 3428337176u, {-1, 0}, 1476374261u, {-1, 0}, 69u, 244u, 1246277455u, 2878174079u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1179606962, 446686418, 650063312}, 2746009106u, 1455288069u, {-2131071029, 1835941898, 142935325, -1392979762, 1791507582, -977366659}, {-441029611, 783276527, 1742223334}, 1169959412u, 3504078613u, 1209538985u, {-1, 0}, 781097951u, {-1, 0}, 133u, 215u, 3595480351u, 2118439369u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1808661783, 1501664032, 391216274}, 547831443u, 701667337u, {547563872, -194085049, 1263981060, -1277867153, 1303142483, -177573760}, {-734033251, -1997849269, 117929898}, 3619301683u, 3239841757u, 1544977006u, {-1, 0}, 4163210147u, {-1, 0}, 107u, 25u, 3229112605u, 2686978736u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1900733457, -1797960597, -1772197337}, 944657130u, 2961053571u, {591894084, -530534685, 1110061981, -1888770159, -2002341379, -1916868463}, {1160837159, 481464989, -1832671155}, 512036520u, 1431990528u, 1949690653u, {-1, 0}, 3818117494u, {-1, 0}, {order_insert_in_queue_units, 0}, {-1, 939528816}, 3, {order_insert_in_queue_defs, 0}, 1115223596u, 1u, 468497836u, 1u, 1u, 1670412278u, 3u, {1, 4}, 17876u, 3233720673u, {3, 1}, 56527u, 3346767092u, {3, 2}, 40897u, 371109415u, {3, 4}, 18149u, 2829489071u, {4, 1}, 59578u, 2370010365u, {4, 4}, 54419u, 252065890u, 4812746u, 8422528u, 4812746u, 8397953u, 4812746u, 33968u, 4812746u, 40992u, 4812746u, 8450721u, 4812746u, 8426720u, 4812746u, 58496u, 4812746u, 54304u, {order_insert_in_queue_motion, 256}, {order_insert_in_queue_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_insert_in_queue_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_insert_in_queue_game, 0}, {order_insert_in_queue_kinds, 0}, {-1, 939642056}, 11, 5, 1, 0},
    {"seed 4000017", {order_insert_in_queue_units, 0}, {order_insert_in_queue_orders, 456}, {order_insert_in_queue_orders, 342}, 1u, {order_insert_in_queue_motion, 0}, {order_insert_in_queue_orders, 114}, {-1, 0}, {-712644576, 2025476192, 1686072923}, {order_insert_in_queue_defs, 676}, {order_insert_in_queue_players, 0}, {order_insert_in_queue_scripts, 0}, {-1, 0}, 153u, 47u, 1359014498u, 2u, {-1, 0}, {-1, 0}, {-1, 0}, {-869529798, -710456641, -1561973721}, {order_insert_in_queue_defs, 1352}, {order_insert_in_queue_players, 256}, {order_insert_in_queue_scripts, 8}, {order_insert_in_queue_orders, 474}, 1u, 24u, 1090653988u, 1u, 102u, 3500652017u, 3844692317u, {order_insert_in_queue_units, 0}, {order_insert_in_queue_units, 312}, {-1, 0}, {order_insert_in_queue_orders, 114}, {10404472, 613309899, -212274182}, 1239377993u, 1041587810u, {787727694, -1658854909, 1252648748, -1077420726, -910602019, -1745706868}, {1, -1740351147, 2125524130}, 8401456u, 546880257u, 0u, {order_insert_in_queue_orders, 342}, 3370688349u, {-1, 0}, 6u, 5u, 1238641753u, 1203397876u, {-1, 0}, {-1, 0}, {-1, 0}, {order_insert_in_queue_orders, 228}, {818863, 4300318, 7059239}, 3775021904u, 2221599588u, {-104400121, -228130092, 1435300490, -1335411740, -1268146871, 2145332105}, {4, -2073084676, 501296516}, 33824u, 2841175525u, 0u, {-1, 0}, 157810167u, {-1, 0}, 7u, 218u, 687258596u, 247644161u, {order_insert_in_queue_units, 0}, {-1, 0}, {-1, 0}, {order_insert_in_queue_orders, 342}, {-1265856197, 32816765, -381054999}, 3459036627u, 1246349976u, {272929205, -868458228, 1134944578, 238423556, 824956447, 921333387}, {2, 2057213509, -1566953554}, 8394289u, 3387395966u, 0u, {-1, 0}, 956447802u, {-1, 0}, 5u, 55u, 128683264u, 3078452901u, {-1, 0}, {order_insert_in_queue_units, 312}, {order_insert_in_queue_orders, 132}, {order_insert_in_queue_orders, 456}, {30805686, 15528766, 1356410}, 818521415u, 2286528919u, {303690346, -1497355200, -901267100, 2130727537, -595111402, -294344716}, {3, 1228331580, -598510716}, 61489u, 796004130u, 0u, {-1, 0}, 3159979337u, {-1, 0}, 233u, 193u, 1393721461u, 1620582043u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {170043646, -1198150816, -1295245796}, 285169147u, 2991150011u, {-1611560156, 2084491694, 1734547403, -1227565626, -1578336784, -467717639}, {1176636873, -184619388, 216086643}, 1443298564u, 3177251639u, 1039276852u, {-1, 0}, 2885692350u, {-1, 0}, 165u, 127u, 103163529u, 2619054514u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {177760932, -28196606, 139306362}, 548788843u, 3840279927u, {-1386865357, -1325858005, -2095495227, -673713003, 32327383, -1882604596}, {-1363372780, -1075877765, 148112243}, 2684273390u, 3016165087u, 814032241u, {-1, 0}, 289580004u, {-1, 0}, 27u, 37u, 3145348156u, 1111790210u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-763106424, 1369780817, 167927142}, 1954089873u, 4100662164u, {-1826318184, 113543395, 1825358575, 1723485255, -916078562, 1570843917}, {2014744749, -361770964, 488725305}, 4270482266u, 4006494058u, 223220891u, {-1, 0}, 880770517u, {-1, 0}, 215u, 99u, 1465023394u, 484491665u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1634820872, -282659728, 79001636}, 3716420220u, 2797342393u, {-905143156, 1782265858, -1437291137, -1064238398, -101751194, -1319751145}, {-1786127811, 1997243930, -19891650}, 3278871637u, 742498503u, 326160779u, {-1, 0}, 561451083u, {-1, 0}, 116u, 125u, 3662512888u, 675563985u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1900473170, 700241336, -763753571}, 4063600953u, 2219238448u, {1088012880, 1793867065, 1143347228, 1671342670, 1815156101, -1632384411}, {404499162, 899918681, 1507708061}, 3918367738u, 1185814499u, 236227722u, {-1, 0}, 1865804360u, {-1, 0}, {order_insert_in_queue_units, 0}, {-1, 939528816}, 1, {order_insert_in_queue_defs, 0}, 469886496u, 1u, 524738379u, 1u, 1u, 4135137550u, 0u, {2, 4}, 27536u, 3679173986u, {4, 1}, 46955u, 2028447223u, {4, 1}, 48593u, 613886045u, {4, 3}, 50682u, 2276156477u, {3, 4}, 61740u, 760687644u, {2, 2}, 24558u, 3009744143u, 4812746u, 4768u, 4812746u, 8422400u, 4812746u, 18081u, 4812746u, 8548368u, 4812746u, 50736u, 4812746u, 1712u, 4812746u, 8401648u, 4812746u, 8401648u, {order_insert_in_queue_motion, 256}, {order_insert_in_queue_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_insert_in_queue_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_insert_in_queue_game, 0}, {order_insert_in_queue_kinds, 0}, {-1, 939642056}, 16, 6, 1, 0},
    {"seed 4000019", {order_insert_in_queue_units, 0}, {-1, 0}, {-1, 0}, 1u, {order_insert_in_queue_motion, 0}, {order_insert_in_queue_orders, 114}, {-1, 0}, {-1947864625, -1906479359, 1410762047}, {order_insert_in_queue_defs, 676}, {order_insert_in_queue_players, 0}, {order_insert_in_queue_scripts, 0}, {order_insert_in_queue_orders, 474}, 236u, 36u, 3238407556u, 2u, {-1, 0}, {-1, 0}, {-1, 0}, {-2044803886, -1911432816, 290710305}, {order_insert_in_queue_defs, 0}, {order_insert_in_queue_players, 256}, {order_insert_in_queue_scripts, 8}, {order_insert_in_queue_orders, 360}, 118u, 64u, 1628020882u, 2u, 195u, 2306860040u, 3391422487u, {order_insert_in_queue_units, 0}, {order_insert_in_queue_units, 312}, {-1, 0}, {order_insert_in_queue_orders, 114}, {19108128, 22891402, 30887274}, 633385679u, 1085287267u, {-28223443, 2143732327, 1455703522, 292892958, 1568930837, 1646849973}, {0, -451106109, 2027597505}, 36928u, 396293178u, 0u, {-1, 0}, 3928213110u, {-1, 0}, 4u, 1u, 1674338781u, 285307622u, {-1, 0}, {order_insert_in_queue_units, 0}, {-1, 0}, {order_insert_in_queue_orders, 228}, {1481417080, 2534148, 28887609}, 1384973382u, 2998015428u, {-245934623, 1719958164, -754499169, 1570978981, 2093463166, -888251334}, {2, 947075152, -1336153492}, 8556545u, 1358079618u, 0u, {-1, 0}, 2155771635u, {-1, 0}, 2u, 109u, 4269331444u, 1690984277u, {-1, 0}, {order_insert_in_queue_units, 312}, {order_insert_in_queue_orders, 132}, {order_insert_in_queue_orders, 342}, {30428998, 12938551, 10577514}, 174583324u, 52866062u, {38268157, 81678641, 301653997, 183240494, -885405846, -1991561600}, {1, -1939436829, -94221378}, 8557744u, 1938791654u, 0u, {-1, 0}, 2188411151u, {-1, 0}, 0u, 8u, 1127601293u, 3441755071u, {-1, 0}, {order_insert_in_queue_units, 0}, {order_insert_in_queue_orders, 246}, {order_insert_in_queue_orders, 456}, {16115863, 24496451, 26930808}, 3534047282u, 264604035u, {1615030745, -1569610811, 1461735649, -88632929, 403361405, 2037161343}, {0, -1997540238, -1169135870}, 8582672u, 1756896382u, 0u, {-1, 0}, 231396677u, {-1, 0}, 7u, 112u, 4136512033u, 1250454340u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1141252556, -2015569077, -1979508943}, 4098698019u, 1946490199u, {56385024, -1692445810, 1555811353, -2111361499, -1684797612, 1957681035}, {1166074916, 2039307366, -1841342042}, 1484718403u, 2997915752u, 3070609142u, {-1, 0}, 4105904763u, {-1, 0}, 33u, 153u, 291517727u, 4021813566u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {476670161, 521756008, -1573084814}, 4098733339u, 523270636u, {296996010, 1827778457, 2035728408, -1947760910, 470193838, 347408679}, {128437775, 850163388, 856602785}, 1732755244u, 2230098141u, 3910227942u, {-1, 0}, 3193123856u, {-1, 0}, 120u, 50u, 3341875450u, 3721742669u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-345590445, -2074755819, 1293392174}, 2020786391u, 762195075u, {-147249284, -1458627465, 448462807, -314076265, -107283027, 1674500602}, {-1496746558, -2040574278, -1634789698}, 4148558546u, 1273775485u, 2872254300u, {-1, 0}, 3553074480u, {-1, 0}, 0u, 248u, 304599276u, 4018059985u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1018453667, 1533855603, -1277554446}, 3376491024u, 1818811953u, {-2106164954, -419336593, -1823372759, -527720637, -15374158, 308492243}, {-407576961, -216332286, -780459793}, 431346140u, 3528328059u, 1443637003u, {-1, 0}, 2403918301u, {-1, 0}, 228u, 67u, 1277792301u, 3148736603u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-763893240, -907456525, -486760200}, 2861623977u, 1333245995u, {-1239284142, 737122790, -1028291473, 892597011, 560423387, 1724942805}, {-1968679392, -1913727786, -1175203092}, 3060290651u, 546189162u, 1224779451u, {-1, 0}, 3878347344u, {-1, 0}, {order_insert_in_queue_units, 0}, {-1, 939528816}, 4, {order_insert_in_queue_defs, 0}, 1272104117u, 1u, 4103110189u, 2u, 1u, 1133604128u, 1u, {3, 3}, 41631u, 2828934522u, {3, 4}, 14445u, 531537583u, {3, 1}, 49939u, 1510357189u, {1, 2}, 53472u, 2454587471u, {1, 4}, 57156u, 3435539087u, {1, 1}, 61281u, 1074993097u, 4812746u, 42113u, 4812746u, 8433681u, 4812746u, 1713u, 4812746u, 8439313u, 4812746u, 54512u, 4812746u, 8540801u, 4812746u, 184961u, 4812746u, 8393873u, {order_insert_in_queue_motion, 256}, {order_insert_in_queue_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_insert_in_queue_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_insert_in_queue_game, 0}, {order_insert_in_queue_kinds, 0}, {-1, 939642056}, 22, 0, 1, 0},
    {"seed 4000020", {order_insert_in_queue_units, 0}, {order_insert_in_queue_orders, 456}, {-1, 0}, 257u, {-1, 0}, {order_insert_in_queue_orders, 114}, {-1, 0}, {329833126, 394249688, 391312762}, {order_insert_in_queue_defs, 1352}, {order_insert_in_queue_players, 0}, {order_insert_in_queue_scripts, 0}, {order_insert_in_queue_orders, 474}, 208u, 104u, 2299413036u, 258u, {order_insert_in_queue_motion, 64}, {-1, 0}, {-1, 0}, {1631034206, -639738768, 1482358360}, {order_insert_in_queue_defs, 0}, {order_insert_in_queue_players, 256}, {order_insert_in_queue_scripts, 8}, {order_insert_in_queue_orders, 360}, 207u, 147u, 2298603662u, 5u, 174u, 3708886781u, 655815386u, {order_insert_in_queue_units, 0}, {-1, 0}, {-1, 0}, {order_insert_in_queue_orders, 114}, {26676845, -1421383472, 7909655}, 2321987266u, 3412446013u, {843584956, 789460387, -553775426, -99490710, 352592804, -1083340644}, {5, -432598880, -2143206255}, 8398576u, 1439849125u, 0u, {order_insert_in_queue_orders, 228}, 3461892390u, {-1, 0}, 3u, 138u, 3712150140u, 2174756216u, {order_insert_in_queue_units, 0}, {order_insert_in_queue_units, 312}, {-1, 0}, {order_insert_in_queue_orders, 228}, {16554586, 5697523, 17114370}, 1953726312u, 1750083143u, {-7933589, 349943422, 547138036, 32249733, -528337045, 1804570588}, {4, -1339669766, 2002707974}, 737u, 1935516613u, 0u, {-1, 0}, 596208311u, {-1, 0}, 3u, 207u, 3320835276u, 918056471u, {-1, 0}, {order_insert_in_queue_units, 312}, {order_insert_in_queue_orders, 246}, {order_insert_in_queue_orders, 342}, {17002971, 13913831, 32963593}, 1269463266u, 2456907161u, {1199594872, -910158193, -1457261593, 1018196296, 1639213188, 2016887830}, {2, -670199722, 720097269}, 8421521u, 2434597200u, 0u, {-1, 0}, 399777963u, {-1, 0}, 3u, 177u, 330572884u, 1893930667u, {-1, 0}, {order_insert_in_queue_units, 0}, {-1, 0}, {order_insert_in_queue_orders, 456}, {-600256073, 1830462521, 2032355}, 3574912026u, 3177302513u, {262852638, -527539318, -1290171563, -870438932, 345493565, 1016130005}, {0, 1139669216, 1656837528}, 17537u, 492236899u, 0u, {-1, 0}, 2818885646u, {-1, 0}, 47u, 161u, 1128061184u, 3683259598u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1151299417, -2014271555, -202470914}, 2029668950u, 128107342u, {-1498498613, 1131135232, 1378895877, 1026061885, 1310078602, -1876856887}, {114963845, 1295778736, 1678165941}, 586612845u, 2644697872u, 4191223280u, {-1, 0}, 733959719u, {-1, 0}, 218u, 103u, 569233022u, 2624196495u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1860937986, 1656190983, 994837852}, 3340553551u, 2283094197u, {545121844, 199107913, 563821746, -2019120844, 41946868, 1754227771}, {83919327, -1302985982, 888748345}, 1746668054u, 3263785369u, 419296964u, {-1, 0}, 1652662038u, {-1, 0}, 71u, 85u, 54620226u, 2221799974u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1577964018, 1649385099, -1572307260}, 528853388u, 4231783958u, {-1613386966, 2091855922, -812740186, -1427001317, 44126754, 876989520}, {876534871, 423442989, 1902143281}, 3444131762u, 1381095629u, 1078051145u, {-1, 0}, 1970500317u, {-1, 0}, 105u, 214u, 685643365u, 2823466732u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1333613767, 1499267221, -793486734}, 616351343u, 845050551u, {2098559699, -1683944076, -67772909, 1187274504, 1770130138, 871532662}, {1030969352, -1740892911, 1230582686}, 2322744683u, 2570568836u, 1430912695u, {-1, 0}, 964318456u, {-1, 0}, 74u, 106u, 3040228788u, 59835124u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1514008947, 1718586426, 1794670094}, 3255312082u, 4220909915u, {-748037244, -348332408, 1834039614, 78470309, 1208798233, -528539874}, {1879508176, -2093686946, 54359313}, 511670302u, 3739538592u, 3396216216u, {-1, 0}, 3581508662u, {-1, 0}, {order_insert_in_queue_units, 0}, {-1, 939528816}, 3, {order_insert_in_queue_defs, 0}, 3113146853u, 1u, 1466155095u, 2u, 1u, 3607918716u, 2u, {1, 1}, 53784u, 1484348381u, {4, 4}, 46789u, 2634571666u, {2, 1}, 14808u, 4255953076u, {3, 2}, 25564u, 2432879179u, {2, 4}, 64552u, 3209218038u, {3, 3}, 41542u, 76053348u, 4812746u, 61457u, 4812746u, 9265u, 4812746u, 8446128u, 4812746u, 8446593u, 4812746u, 8446976u, 4812746u, 21632u, 4812746u, 8394368u, 4812746u, 8422545u, {order_insert_in_queue_motion, 256}, {order_insert_in_queue_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_insert_in_queue_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_insert_in_queue_game, 0}, {order_insert_in_queue_kinds, 0}, {-1, 939642056}, 22, 5, 1, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OrderInsertInQueueChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OrderInsertInQueueChange order_insert_in_queue_changes[] = {
    {order_insert_in_queue_orders, 330, 0xc8},
    {order_insert_in_queue_orders, 331, 0x14},
    {order_insert_in_queue_orders, 333, 0x38},
    {order_insert_in_queue_orders, 471, 0x10},
    {order_insert_in_queue_orders, 473, 0x38},
    {order_insert_in_queue_orders, 570, 0x14},
    {order_insert_in_queue_orders, 571, 0x28},
    {order_insert_in_queue_orders, 572, 0x5f},
    {order_insert_in_queue_orders, 588, 0xf4},
    {order_insert_in_queue_orders, 589, 0x31},
    {order_insert_in_queue_orders, 590, 0x5f},
    {order_insert_in_queue_units, 96, 0xe4},
    {order_insert_in_queue_units, 97, 0x13},
    {order_insert_in_queue_units, 99, 0x38},
    {order_insert_in_queue_orders, 243, 0x10},
    {order_insert_in_queue_orders, 245, 0x38},
    {order_insert_in_queue_orders, 216, 0xc8},
    {order_insert_in_queue_orders, 471, 0x10},
    {order_insert_in_queue_orders, 473, 0x38},
    {order_insert_in_queue_orders, 558, 0x56},
    {order_insert_in_queue_orders, 559, 0x14},
    {order_insert_in_queue_orders, 561, 0x38},
    {order_insert_in_queue_orders, 330, 0xc8},
    {order_insert_in_queue_orders, 331, 0x14},
    {order_insert_in_queue_orders, 333, 0x38},
    {order_insert_in_queue_orders, 471, 0x10},
    {order_insert_in_queue_orders, 473, 0x38},
};
enum OrderInsertInQueueCalled : uint8_t { order_insert_in_queue_calls_alloc, order_insert_in_queue_calls_free, order_insert_in_queue_calls_signal, order_insert_in_queue_calls_drop, order_insert_in_queue_calls_choose, order_insert_in_queue_calls_weapon, order_insert_in_queue_calls_nearby, order_insert_in_queue_calls_circle, order_insert_in_queue_calls_ring, order_insert_in_queue_calls_rect, order_insert_in_queue_calls_replace, order_insert_in_queue_calls_piece, order_insert_in_queue_calls_handler, order_insert_in_queue_calls_release, order_insert_in_queue_calls_find, order_insert_in_queue_calls_start, order_insert_in_queue_calls_send, order_insert_in_queue_calls_activity_start, order_insert_in_queue_calls_activity_walk, order_insert_in_queue_calls_activity_send, order_insert_in_queue_calls_kind_name };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OrderInsertInQueueCall {
    OrderInsertInQueueCalled called{};
    uint8_t argument_count{};
    OrderInsertInQueueRef arguments[1]{};
    OrderInsertInQueueRef result{};
};
inline constexpr OrderInsertInQueueCall order_insert_in_queue_calls[] = {
    {order_insert_in_queue_calls_free, 1, {{order_insert_in_queue_orders, 570}}, {-1, 0}},
};
// End of reference cases rtkxvghvqv.
// clang-format on

// clang-format off
// Reference cases, generated: set pjkpwqrrxm, 5 cases. Do not edit by hand.
enum OrderQueueAtHeadBuffer : int8_t { order_queue_at_head_units, order_queue_at_head_orders, order_queue_at_head_game, order_queue_at_head_players, order_queue_at_head_defs, order_queue_at_head_kinds, order_queue_at_head_motion, order_queue_at_head_points, order_queue_at_head_goal_object, order_queue_at_head_goals, order_queue_at_head_scripts, order_queue_at_head_names, order_queue_at_head_choices };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OrderQueueAtHeadRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OrderQueueAtHeadCase {
    const char* name{};
    OrderQueueAtHeadRef unit{};
    OrderQueueAtHeadRef order{};
    uint16_t units_u0_slot{};
    OrderQueueAtHeadRef units_u0_motion{};
    OrderQueueAtHeadRef units_u0_node{};
    OrderQueueAtHeadRef units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    OrderQueueAtHeadRef units_u0_def{};
    OrderQueueAtHeadRef units_u0_seat{};
    OrderQueueAtHeadRef units_u0_script{};
    OrderQueueAtHeadRef units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    OrderQueueAtHeadRef units_u1_motion{};
    OrderQueueAtHeadRef units_u1_node{};
    OrderQueueAtHeadRef units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    OrderQueueAtHeadRef units_u1_def{};
    OrderQueueAtHeadRef units_u1_seat{};
    OrderQueueAtHeadRef units_u1_script{};
    OrderQueueAtHeadRef units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    OrderQueueAtHeadRef orders_o1_bound{};
    OrderQueueAtHeadRef orders_o1_target{};
    OrderQueueAtHeadRef orders_o1_link_next{};
    OrderQueueAtHeadRef orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    OrderQueueAtHeadRef orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    OrderQueueAtHeadRef orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    OrderQueueAtHeadRef orders_o2_bound{};
    OrderQueueAtHeadRef orders_o2_target{};
    OrderQueueAtHeadRef orders_o2_link_next{};
    OrderQueueAtHeadRef orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    OrderQueueAtHeadRef orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    OrderQueueAtHeadRef orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    OrderQueueAtHeadRef orders_o3_bound{};
    OrderQueueAtHeadRef orders_o3_target{};
    OrderQueueAtHeadRef orders_o3_link_next{};
    OrderQueueAtHeadRef orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    OrderQueueAtHeadRef orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    OrderQueueAtHeadRef orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    OrderQueueAtHeadRef orders_o4_bound{};
    OrderQueueAtHeadRef orders_o4_target{};
    OrderQueueAtHeadRef orders_o4_link_next{};
    OrderQueueAtHeadRef orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    OrderQueueAtHeadRef orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    OrderQueueAtHeadRef orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    OrderQueueAtHeadRef orders_o5_bound{};
    OrderQueueAtHeadRef orders_o5_target{};
    OrderQueueAtHeadRef orders_o5_link_next{};
    OrderQueueAtHeadRef orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    OrderQueueAtHeadRef orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    OrderQueueAtHeadRef orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    OrderQueueAtHeadRef orders_o6_bound{};
    OrderQueueAtHeadRef orders_o6_target{};
    OrderQueueAtHeadRef orders_o6_link_next{};
    OrderQueueAtHeadRef orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    OrderQueueAtHeadRef orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    OrderQueueAtHeadRef orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    OrderQueueAtHeadRef orders_o7_bound{};
    OrderQueueAtHeadRef orders_o7_target{};
    OrderQueueAtHeadRef orders_o7_link_next{};
    OrderQueueAtHeadRef orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    OrderQueueAtHeadRef orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    OrderQueueAtHeadRef orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    OrderQueueAtHeadRef orders_o8_bound{};
    OrderQueueAtHeadRef orders_o8_target{};
    OrderQueueAtHeadRef orders_o8_link_next{};
    OrderQueueAtHeadRef orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    OrderQueueAtHeadRef orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    OrderQueueAtHeadRef orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    OrderQueueAtHeadRef orders_o9_bound{};
    OrderQueueAtHeadRef orders_o9_target{};
    OrderQueueAtHeadRef orders_o9_link_next{};
    OrderQueueAtHeadRef orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    OrderQueueAtHeadRef orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    OrderQueueAtHeadRef orders_o9_tail_b{};
    OrderQueueAtHeadRef game_unit_begin{};
    OrderQueueAtHeadRef game_unit_end{};
    int32_t game_def_count{};
    OrderQueueAtHeadRef game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    OrderQueueAtHeadRef motion_m0_object{};
    OrderQueueAtHeadRef motion_m1_object{};
    OrderQueueAtHeadRef motion_m0_goal{};
    OrderQueueAtHeadRef motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    OrderQueueAtHeadRef goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    OrderQueueAtHeadRef game_pointer{};
    OrderQueueAtHeadRef kind_table{};
    OrderQueueAtHeadRef kind_table_end{};
    /// Index into order_queue_at_head_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into order_queue_at_head_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OrderQueueAtHeadCase order_queue_at_head_cases[] = {
    {"seed 5000015", {order_queue_at_head_units, 0}, {order_queue_at_head_orders, 456}, 257u, {order_queue_at_head_motion, 0}, {order_queue_at_head_orders, 342}, {order_queue_at_head_orders, 114}, {1562491744, 603735686, -826887920}, {order_queue_at_head_defs, 2704}, {order_queue_at_head_players, 0}, {order_queue_at_head_scripts, 0}, {order_queue_at_head_orders, 246}, 216u, 110u, 3104053031u, 2u, {order_queue_at_head_motion, 64}, {-1, 0}, {-1, 0}, {641916450, -850215743, -1013914332}, {order_queue_at_head_defs, 2704}, {order_queue_at_head_players, 256}, {order_queue_at_head_scripts, 8}, {-1, 0}, 200u, 180u, 4177548570u, 2u, 212u, 297164420u, 2528675093u, {order_queue_at_head_units, 0}, {order_queue_at_head_units, 0}, {-1, 0}, {order_queue_at_head_orders, 114}, {-1354215006, 16168674, 30999690}, 2581633342u, 3525613565u, {1538909584, -2039409483, 941309446, -1532892021, -1087847821, 1270401472}, {4, 219899398, 1521044363}, 8541825u, 3147172570u, 0u, {order_queue_at_head_orders, 228}, 593723452u, {-1, 0}, 0u, 88u, 3618697097u, 2189213643u, {order_queue_at_head_units, 0}, {order_queue_at_head_units, 0}, {order_queue_at_head_orders, 132}, {order_queue_at_head_orders, 228}, {21506777, -1753904900, 20549752}, 42212915u, 2835737810u, {-2023000771, -799499589, -1560478532, -1878580439, -131786216, 933282507}, {1, 1678293805, 516518395}, 143488u, 3193204259u, 0u, {-1, 0}, 1100147339u, {-1, 0}, 5u, 190u, 1226959596u, 4227730128u, {order_queue_at_head_units, 0}, {-1, 0}, {-1, 0}, {order_queue_at_head_orders, 342}, {14502557, 280004, 7002168}, 3311877526u, 2020111228u, {-1224816737, -1347484743, -1260876043, 97120950, 1216004185, 508355649}, {3, -1846435363, 478164024}, 8394321u, 4181481054u, 0u, {-1, 0}, 218258181u, {-1, 0}, 5u, 32u, 1676261848u, 3465061843u, {-1, 0}, {-1, 0}, {-1, 0}, {order_queue_at_head_orders, 456}, {2014222, 14830404, 9964297}, 3555763141u, 914645025u, {-360468159, 164642196, -1036653051, -2124722657, -75263949, -1187829039}, {5, 669565699, -828431321}, 62560u, 3093640098u, 0u, {-1, 0}, 3695110634u, {-1, 0}, 240u, 253u, 3454244797u, 1570336471u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {2016766006, 1934333775, 904692830}, 159763277u, 2909426779u, {466203339, -1618459549, 2005504961, -71059943, 756728761, -657000209}, {-22513078, -842459654, 28469857}, 3543396318u, 2009559034u, 3711188518u, {-1, 0}, 82491550u, {-1, 0}, 34u, 185u, 807256200u, 2308707662u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1838139988, 207947510, 1003062731}, 1701637651u, 3983588036u, {-1088373296, -1144530371, 1351292381, 1948595301, -2020189423, -763367413}, {-1548861260, 480663656, 583877661}, 3281684090u, 4192499152u, 2627174815u, {-1, 0}, 4163808877u, {-1, 0}, 28u, 205u, 3507240940u, 2294482452u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-398479212, -611659838, -869592677}, 1830614135u, 2178931326u, {680837622, -1511952957, -2089782257, 868977687, 190901075, -681932138}, {1191787474, 1847211659, 832773934}, 446183341u, 2447289083u, 3569156059u, {-1, 0}, 598799736u, {-1, 0}, 23u, 215u, 1441433035u, 2939095842u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-2027492121, 234755834, 721886250}, 3636802827u, 3001625881u, {2114097468, -1467620626, -1881327422, 812185760, -1058992930, -835899389}, {1837229749, 2075831774, -298966754}, 1806923544u, 2942223280u, 2453142692u, {-1, 0}, 3653895381u, {-1, 0}, 221u, 198u, 498439893u, 1115901218u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1338248849, 215972570, -1827854312}, 4157100287u, 1194200212u, {1361393290, 158704496, 509887069, 1406828554, 2024013063, -413086138}, {732320594, -666888908, -2043023193}, 3179600529u, 4228634298u, 1564897108u, {-1, 0}, 2235057986u, {-1, 0}, {order_queue_at_head_units, 0}, {-1, 939528816}, 3, {order_queue_at_head_defs, 0}, 380838425u, 1u, 4232230317u, 2u, 1u, 280287043u, 2u, {1, 2}, 47052u, 3250765773u, {4, 3}, 20202u, 1288628270u, {1, 4}, 36150u, 2910946687u, {4, 2}, 24468u, 2390371551u, {2, 3}, 384u, 2783018991u, {4, 1}, 50446u, 514145989u, 4812746u, 8406161u, 4812746u, 8433u, 4812746u, 5200u, 4812746u, 8389760u, 4812746u, 8405009u, 4812746u, 8413713u, 4812746u, 8409264u, 4812746u, 45712u, {order_queue_at_head_motion, 256}, {order_queue_at_head_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_queue_at_head_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_queue_at_head_game, 0}, {order_queue_at_head_kinds, 0}, {-1, 939642056}, 0, 6, 0, 1},
    {"seed 5000016", {order_queue_at_head_units, 0}, {order_queue_at_head_orders, 456}, 257u, {order_queue_at_head_motion, 0}, {order_queue_at_head_orders, 228}, {-1, 0}, {857261155, 1493337225, 1005037632}, {order_queue_at_head_defs, 2028}, {order_queue_at_head_players, 0}, {order_queue_at_head_scripts, 0}, {-1, 0}, 203u, 154u, 3087640965u, 258u, {order_queue_at_head_motion, 64}, {-1, 0}, {-1, 0}, {-1020400694, -1262090016, -828607571}, {order_queue_at_head_defs, 2028}, {order_queue_at_head_players, 256}, {order_queue_at_head_scripts, 8}, {order_queue_at_head_orders, 474}, 128u, 10u, 956712848u, 0u, 129u, 4062105273u, 1391890685u, {-1, 0}, {-1, 0}, {-1, 0}, {order_queue_at_head_orders, 114}, {16979675, 1736978, 22258931}, 1124629261u, 3243661849u, {1220189555, 2039148505, -1437965887, 674524664, 351066269, 1880675106}, {4, 36034321, -1607285454}, 54896u, 477739044u, 0u, {-1, 0}, 1155047130u, {-1, 0}, 4u, 73u, 838571648u, 643650997u, {order_queue_at_head_units, 0}, {order_queue_at_head_units, 312}, {-1, 0}, {order_queue_at_head_orders, 228}, {-1269405198, 12236913, 2186297}, 1667287722u, 1015234992u, {-1038608726, -647237812, 885365933, 1834983333, 1271230192, 628662877}, {0, -67013432, -2120504060}, 46129u, 2698571451u, 0u, {order_queue_at_head_orders, 342}, 485873596u, {-1, 0}, 3u, 3u, 688659684u, 4169792556u, {order_queue_at_head_units, 0}, {order_queue_at_head_units, 312}, {order_queue_at_head_orders, 246}, {order_queue_at_head_orders, 342}, {3182544, 33242737, 27419328}, 3242875493u, 3402716070u, {-199647884, 827894607, -1575324745, 1643140513, 63717475, -204679709}, {3, 383485480, -1513614905}, 8447185u, 3962392958u, 0u, {-1, 0}, 2253716895u, {-1, 0}, 0u, 116u, 2622072276u, 3063759885u, {-1, 0}, {order_queue_at_head_units, 312}, {order_queue_at_head_orders, 360}, {order_queue_at_head_orders, 456}, {22042817, 6479068, 227905042}, 916821785u, 211309178u, {-600493263, 808906008, 1596383634, -511122664, 1083711565, -693771611}, {3, 1868141685, -416003746}, 8418417u, 449364137u, 0u, {-1, 0}, 1499584807u, {-1, 0}, 253u, 197u, 1396700399u, 434767358u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1944634324, 433894845, 1644237576}, 1281774648u, 1522794056u, {-2074643091, 900129296, -713667934, -1738370349, -1926599121, -586013352}, {-1366009596, -1825722338, -2132659287}, 343501986u, 72039124u, 18931932u, {-1, 0}, 3126240865u, {-1, 0}, 172u, 0u, 3946575500u, 682472281u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1176329082, 1128256931, -1997093466}, 1476894055u, 3738058482u, {991837498, 1805217702, -1948508528, 164448375, -1195574570, -618459771}, {-387061428, -313772434, 465155694}, 2214099540u, 451231149u, 390636453u, {-1, 0}, 1690060123u, {-1, 0}, 80u, 219u, 2727346408u, 4079445102u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-352330533, 1039284553, 566206628}, 1623327825u, 693025493u, {1016651327, -860184688, 1985140404, -1140040138, -828751949, -1527809115}, {954479464, 1873078700, -1598878620}, 3871503259u, 3197747107u, 2766076341u, {-1, 0}, 115666017u, {-1, 0}, 117u, 62u, 2328630928u, 198984063u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-40898490, 1935737125, 1005885543}, 3086856059u, 1078657074u, {703025812, -1258038642, 69060935, 463178877, 680998807, 47424517}, {-1137386836, -884446564, 90880945}, 294315359u, 3909442095u, 173275887u, {-1, 0}, 3570019688u, {-1, 0}, 187u, 53u, 3826670469u, 3283839734u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1918520580, 1151389657, -165416972}, 4034423130u, 1463396755u, {594864726, 2045828201, 767846327, -2023214354, -1484522252, -608235590}, {1933705566, 1582482858, -636002823}, 77906061u, 168883255u, 2253771260u, {-1, 0}, 2971907817u, {-1, 0}, {order_queue_at_head_units, 0}, {-1, 939528816}, 5, {order_queue_at_head_defs, 0}, 325678217u, 1u, 1300452931u, 3u, 1u, 2378242025u, 2u, {3, 4}, 37137u, 1219522199u, {2, 2}, 28356u, 1223800645u, {4, 3}, 31612u, 324878311u, {1, 4}, 15753u, 2988985843u, {2, 3}, 49209u, 73412237u, {2, 3}, 61533u, 2888708371u, 4812746u, 8421377u, 4812746u, 8427153u, 4812746u, 61456u, 4812746u, 1632u, 4812746u, 8442368u, 4812746u, 9872u, 4812746u, 42161u, 4812746u, 42144u, {order_queue_at_head_motion, 256}, {order_queue_at_head_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_queue_at_head_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_queue_at_head_game, 0}, {order_queue_at_head_kinds, 0}, {-1, 939642056}, 6, 13, 1, 1},
    {"seed 5000017", {order_queue_at_head_units, 0}, {order_queue_at_head_orders, 456}, 1u, {order_queue_at_head_motion, 0}, {order_queue_at_head_orders, 114}, {-1, 0}, {-1983573553, 1415602705, 1550822912}, {order_queue_at_head_defs, 676}, {order_queue_at_head_players, 0}, {order_queue_at_head_scripts, 0}, {order_queue_at_head_orders, 474}, 167u, 140u, 2416952969u, 2u, {order_queue_at_head_motion, 64}, {-1, 0}, {-1, 0}, {1586130575, 2016109410, -1667104415}, {order_queue_at_head_defs, 0}, {order_queue_at_head_players, 256}, {order_queue_at_head_scripts, 8}, {-1, 0}, 34u, 197u, 688048755u, 1u, 60u, 367157069u, 2675038536u, {order_queue_at_head_units, 0}, {order_queue_at_head_units, 0}, {-1, 0}, {order_queue_at_head_orders, 114}, {32336973, 24386672, 351028}, 4130293437u, 3253064161u, {14699949, 602458599, 1616028973, -1441466986, -1604069531, -1955832222}, {0, -1709679836, -1091641126}, 42144u, 2470792307u, 0u, {order_queue_at_head_orders, 228}, 1672287190u, {-1, 0}, 1u, 235u, 1676318073u, 435705593u, {order_queue_at_head_units, 0}, {-1, 0}, {-1, 0}, {order_queue_at_head_orders, 228}, {13442274, 345661, 3045284}, 3018218201u, 1863685735u, {1727662571, -551011576, -781995348, 1106921431, 689228215, -1267972762}, {2, -1363045261, 364441812}, 8443041u, 18875271u, 0u, {order_queue_at_head_orders, 342}, 726435535u, {-1, 0}, 4u, 197u, 2017517389u, 377527737u, {order_queue_at_head_units, 0}, {-1, 0}, {-1, 0}, {order_queue_at_head_orders, 342}, {21404189, 15564081, 14945845}, 2387849140u, 2400132774u, {-140054101, 467872034, -1506959775, -1445517647, -316332527, 1963163298}, {3, 1156027839, 2086009975}, 8439504u, 1515431775u, 0u, {-1, 0}, 4189212771u, {-1, 0}, 2u, 235u, 3961676700u, 2858927412u, {-1, 0}, {order_queue_at_head_units, 0}, {order_queue_at_head_orders, 132}, {order_queue_at_head_orders, 456}, {16435092, -964362518, 28530560}, 3751266393u, 4110653943u, {1100638153, -1593086344, 1413811034, 1357383789, 1834324863, 947486882}, {0, 1307030143, -827721013}, 8430673u, 3992559363u, 0u, {-1, 0}, 489394671u, {-1, 0}, 5u, 166u, 1913683070u, 3463435409u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1421855985, 152123007, -737741936}, 1156195306u, 310056833u, {1642788676, -548442011, 423284804, 628902525, 709112036, 658784200}, {-1223647914, 872148587, -1998354576}, 4189230518u, 3414427316u, 554090685u, {-1, 0}, 3677526677u, {-1, 0}, 5u, 210u, 1655737307u, 179410430u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {969373401, 882612151, -1949842271}, 422083592u, 3280444636u, {865902226, -1449175019, 287765051, 593446123, -1282777014, 266907371}, {1552793041, -1916083958, -325913057}, 4168657367u, 1158009270u, 425634767u, {-1, 0}, 1220712028u, {-1, 0}, 88u, 200u, 3683923731u, 4089007272u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1616374146, 831816045, -1768470639}, 2999864515u, 294927464u, {1429707748, 1864519905, -2098057794, 804539804, 1857309023, 342132880}, {732925771, -1835610264, 604418165}, 3003467601u, 1711423078u, 403914401u, {-1, 0}, 2267220226u, {-1, 0}, 99u, 23u, 2051461062u, 3564477753u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1652337456, 339526876, 407327599}, 3077801274u, 1027636432u, {1771491869, -915385065, -1182250178, -1391084951, 1363836901, -932395138}, {1088866527, -1504583679, -799004663}, 2035103129u, 540096166u, 3663417172u, {-1, 0}, 3313714956u, {-1, 0}, 29u, 100u, 3394501067u, 405974206u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-116652052, 1204214164, 41347630}, 962327383u, 2702649647u, {-1032876554, 1241241566, 1392625054, 502544551, -957206729, -511354595}, {511530382, 760558312, -368665876}, 305909345u, 353151194u, 2195895025u, {-1, 0}, 1126427983u, {-1, 0}, {order_queue_at_head_units, 0}, {-1, 939528816}, 6, {order_queue_at_head_defs, 0}, 2086477018u, 1u, 873090232u, 1u, 1u, 933019762u, 1u, {3, 3}, 28249u, 1573396699u, {1, 4}, 6265u, 1674392731u, {3, 1}, 19491u, 3703232771u, {2, 4}, 10815u, 2133825474u, {4, 3}, 19192u, 2503853897u, {2, 3}, 3474u, 879726538u, 4812746u, 8417856u, 4812746u, 61664u, 4812746u, 8409265u, 4812746u, 8446481u, 4812746u, 144385u, 4812746u, 12352u, 4812746u, 8406032u, 4812746u, 8393952u, {order_queue_at_head_motion, 256}, {order_queue_at_head_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_queue_at_head_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_queue_at_head_game, 0}, {order_queue_at_head_kinds, 0}, {-1, 939642056}, 19, 7, 2, 0},
    {"seed 5000021", {order_queue_at_head_units, 0}, {order_queue_at_head_orders, 342}, 1u, {order_queue_at_head_motion, 0}, {order_queue_at_head_orders, 114}, {order_queue_at_head_orders, 228}, {1554047087, 1426663193, 1286455916}, {order_queue_at_head_defs, 2704}, {order_queue_at_head_players, 0}, {order_queue_at_head_scripts, 0}, {order_queue_at_head_orders, 132}, 60u, 12u, 1896647299u, 2u, {order_queue_at_head_motion, 64}, {-1, 0}, {-1, 0}, {542055566, -1207365311, -569444751}, {order_queue_at_head_defs, 3380}, {order_queue_at_head_players, 256}, {order_queue_at_head_scripts, 8}, {-1, 0}, 241u, 81u, 3506746389u, 2u, 23u, 4216953152u, 3327021688u, {order_queue_at_head_units, 0}, {order_queue_at_head_units, 0}, {-1, 0}, {order_queue_at_head_orders, 114}, {533773210, 16224685, 13913161}, 2209129647u, 4027623763u, {1114489358, -1079796712, 1212136200, 1417834567, 1272528194, -497540038}, {5, -757036492, -1217718521}, 8397952u, 2561229297u, 0u, {-1, 0}, 2725252858u, {-1, 0}, 4u, 203u, 1055386073u, 3091328661u, {order_queue_at_head_units, 0}, {-1, 0}, {-1, 0}, {order_queue_at_head_orders, 228}, {25456890, 4899288, -1468189692}, 3511409722u, 4082492124u, {-1362694597, 322388187, -1633159955, 1735850736, -1120109980, 2087487708}, {1, -322472957, 1252372768}, 8528480u, 1063510181u, 0u, {-1, 0}, 765149918u, {-1, 0}, 1u, 202u, 4124017276u, 3045611390u, {-1, 0}, {-1, 0}, {-1, 0}, {order_queue_at_head_orders, 342}, {21207373, 881469033, 11325124}, 1551906822u, 731540742u, {-1586930309, -771130600, 1344974861, -1018597352, 1141559581, -620314839}, {2, 1571149717, 230130686}, 8558160u, 3651504415u, 0u, {-1, 0}, 2018375388u, {-1, 0}, 106u, 145u, 886749647u, 529428478u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1672929786, 1320794498, 1219587462}, 3308421062u, 3549802179u, {-1343078075, 478726056, -1949993130, -2133123615, -1886468590, -1093067980}, {709191819, 1843212033, -812644097}, 528382136u, 3712680204u, 271657113u, {-1, 0}, 2439009032u, {-1, 0}, 136u, 193u, 4026223901u, 1296918545u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-374849802, 547860589, 65346616}, 2888551721u, 1683913262u, {-932832317, 1758574540, -1691679784, -1855999888, -1922959144, -47276731}, {-29136186, -261649877, 629128698}, 2329020378u, 2400025358u, 771345464u, {-1, 0}, 2611349223u, {-1, 0}, 26u, 74u, 3726919426u, 2386665568u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-202222202, -1860440633, 2026637654}, 3308257541u, 1728623149u, {1491631083, -1523371007, -1243754792, -1931488325, -1548118769, -1306554909}, {937052786, -1408069064, 887639890}, 2638228403u, 2666984104u, 1423543769u, {-1, 0}, 3375460968u, {-1, 0}, 22u, 249u, 1316184034u, 2490280325u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1788546154, 1776252353, 1803933746}, 3237871123u, 2563477516u, {-1283012535, 997489870, 693187000, -475990165, 1425068141, -1856522893}, {-1731905681, -80623845, -1182132046}, 2836961916u, 4039093687u, 2753603923u, {-1, 0}, 2421730070u, {-1, 0}, 235u, 26u, 654615515u, 3700217572u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1939944372, -281300409, -1223638722}, 1239253509u, 3392571307u, {1119794058, 221807693, -1416333259, -1228175876, 150519302, -130661670}, {1036928876, 1364460125, -219770734}, 1047322088u, 534802176u, 1376560640u, {-1, 0}, 525625766u, {-1, 0}, 86u, 237u, 2092578825u, 1289469780u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1561688908, -1108554702, -1455857945}, 3730443573u, 1616952235u, {-1784028159, -1944354251, 2012667771, 790939543, 1293546492, 531563439}, {76092418, -417224762, -1460090006}, 2200938400u, 2359825901u, 1286319623u, {-1, 0}, 335611122u, {-1, 0}, {order_queue_at_head_units, 0}, {-1, 939528816}, 1, {order_queue_at_head_defs, 0}, 991358515u, 1u, 4290865294u, 2u, 1u, 1069195888u, 2u, {2, 2}, 37733u, 359032522u, {3, 4}, 17155u, 1957979549u, {1, 1}, 14533u, 3856249241u, {3, 4}, 17u, 3888345999u, {3, 4}, 27389u, 2525292902u, {1, 1}, 37134u, 1338913456u, 4812746u, 12336u, 4812746u, 8438289u, 4812746u, 8414720u, 4812746u, 8393856u, 4812746u, 169104u, 4812746u, 8410256u, 4812746u, 8553601u, 4812746u, 8397009u, {order_queue_at_head_motion, 256}, {order_queue_at_head_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_queue_at_head_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_queue_at_head_game, 0}, {order_queue_at_head_kinds, 0}, {-1, 939642056}, 26, 8, 2, 0},
    {"seed 5000034", {order_queue_at_head_units, 0}, {-1, 0}, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-662144173, 732718306, 1094621242}, {order_queue_at_head_defs, 1352}, {order_queue_at_head_players, 0}, {order_queue_at_head_scripts, 0}, {-1, 0}, 125u, 192u, 3238617411u, 2u, {order_queue_at_head_motion, 64}, {-1, 0}, {-1, 0}, {1335964898, 1318408188, 171783529}, {order_queue_at_head_defs, 3380}, {order_queue_at_head_players, 256}, {order_queue_at_head_scripts, 8}, {-1, 0}, 111u, 225u, 1761764194u, 5u, 32u, 2765037397u, 2744517671u, {-1, 0}, {-1, 0}, {-1, 0}, {order_queue_at_head_orders, 114}, {13627968, 7083664, 31752897}, 3373604455u, 836807275u, {-1323901027, 910956303, 555222649, 456254674, -757245977, 2081486103}, {4, -911951731, -2011968201}, 57409u, 182814768u, 0u, {-1, 0}, 3348721121u, {-1, 0}, 219u, 29u, 2685473979u, 3527445240u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1595767401, -95180193, 1813624755}, 118530628u, 2019383016u, {-2105029976, 25960289, -831540111, 617646113, -1891439701, -1798589264}, {-1444579746, -487060247, -1882261957}, 1883138399u, 531574133u, 3124756181u, {-1, 0}, 4182440135u, {-1, 0}, 46u, 97u, 268423351u, 1220543011u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1477216833, -505605501, 841432037}, 2116409416u, 1622925598u, {-1885485806, -791916755, 2081535129, 450136792, -92918529, -1026313621}, {659524772, 230137577, 858978908}, 3813720160u, 2429223950u, 4179441995u, {-1, 0}, 2562374769u, {-1, 0}, 139u, 246u, 4027886120u, 3479341184u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1344942233, -786797787, 330180186}, 1002746088u, 384116356u, {-192279458, 355683614, -293152362, -2093716788, -1009757510, -110511783}, {102576504, -1501672127, -1793257494}, 2833966810u, 1913275522u, 1775837231u, {-1, 0}, 4131405537u, {-1, 0}, 207u, 155u, 710685124u, 553130294u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1476908025, -311625115, 908856789}, 1162360286u, 1032409287u, {-442049809, -509634606, 2145260128, 266066313, -374162308, 2039549730}, {1457061912, -1382197803, -472301946}, 1161432258u, 2431360243u, 2378441833u, {-1, 0}, 543758701u, {-1, 0}, 47u, 84u, 1695984718u, 2742662177u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {709231935, -1227646545, 2032496860}, 820900643u, 1605589127u, {-1596458986, -1518868356, 1467010112, -1847227204, 774999077, -384738273}, {-1865844842, 2034694635, 1761775638}, 1527381846u, 4169312711u, 452590682u, {-1, 0}, 2334618243u, {-1, 0}, 56u, 194u, 2980503635u, 3627705893u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {187631386, -1840616068, 592827214}, 3199706576u, 196975126u, {-1491088567, -1867625934, 1693253126, -1633406576, 173115067, 1784251640}, {34839291, 1490323965, -192746488}, 2306124201u, 2490463913u, 3995432091u, {-1, 0}, 1450224832u, {-1, 0}, 180u, 19u, 3898113615u, 363617639u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1579073159, -1341303200, 1122646784}, 3033334117u, 2295646645u, {766396868, 1984023151, -1366445879, 168234211, -1728561938, 1943263452}, {298044344, 2116748194, -709436115}, 3430694564u, 1052505456u, 1118796346u, {-1, 0}, 283505934u, {-1, 0}, 172u, 242u, 2143134074u, 3116503763u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-2003178241, 365730300, 1486359077}, 1649172395u, 3733988759u, {-1636321210, 1184289753, 22677583, 1244316838, 1165996761, -675438037}, {484870455, 1975645495, 662773764}, 1941281092u, 3543291978u, 2672942775u, {-1, 0}, 879424116u, {-1, 0}, {order_queue_at_head_units, 0}, {-1, 939528816}, 3, {order_queue_at_head_defs, 0}, 4040965487u, 1u, 2894172498u, 2u, 1u, 1608325391u, 1u, {3, 2}, 48332u, 1668049233u, {3, 1}, 12805u, 46867516u, {1, 4}, 27115u, 2036690446u, {4, 1}, 32991u, 1742538614u, {3, 2}, 59740u, 2146518231u, {3, 1}, 12823u, 2690061027u, 4812746u, 9216u, 4812746u, 42657u, 4812746u, 16401u, 4812746u, 164865u, 4812746u, 8434400u, 4812746u, 53264u, 4812746u, 189057u, 4812746u, 22160u, {order_queue_at_head_motion, 256}, {order_queue_at_head_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_queue_at_head_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_queue_at_head_game, 0}, {order_queue_at_head_kinds, 0}, {-1, 939642056}, 34, 0, 2, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OrderQueueAtHeadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OrderQueueAtHeadChange order_queue_at_head_changes[] = {
    {order_queue_at_head_orders, 456, 0x14},
    {order_queue_at_head_orders, 457, 0x28},
    {order_queue_at_head_orders, 458, 0x5f},
    {order_queue_at_head_orders, 474, 0xf4},
    {order_queue_at_head_orders, 475, 0x31},
    {order_queue_at_head_orders, 476, 0x5f},
    {order_queue_at_head_units, 508, 0x68},
    {order_queue_at_head_orders, 456, 0x14},
    {order_queue_at_head_orders, 457, 0x28},
    {order_queue_at_head_orders, 458, 0x5f},
    {order_queue_at_head_orders, 474, 0xf4},
    {order_queue_at_head_orders, 475, 0x31},
    {order_queue_at_head_orders, 476, 0x5f},
    {order_queue_at_head_orders, 478, 0x00},
    {order_queue_at_head_orders, 479, 0x00},
    {order_queue_at_head_orders, 481, 0x00},
    {order_queue_at_head_orders, 482, 0x00},
    {order_queue_at_head_orders, 483, 0x00},
    {order_queue_at_head_orders, 485, 0x00},
    {order_queue_at_head_units, 96, 0xc8},
    {order_queue_at_head_units, 97, 0x14},
    {order_queue_at_head_orders, 471, 0x10},
    {order_queue_at_head_orders, 473, 0x38},
    {order_queue_at_head_orders, 558, 0x72},
    {order_queue_at_head_orders, 559, 0x13},
    {order_queue_at_head_orders, 561, 0x38},
    {order_queue_at_head_units, 100, 0x56},
    {order_queue_at_head_units, 101, 0x14},
    {order_queue_at_head_orders, 357, 0x10},
    {order_queue_at_head_orders, 359, 0x38},
    {order_queue_at_head_orders, 433, 0xb6},
    {order_queue_at_head_orders, 444, 0xe4},
    {order_queue_at_head_orders, 445, 0x13},
    {order_queue_at_head_orders, 447, 0x38},
};
enum OrderQueueAtHeadCalled : uint8_t { order_queue_at_head_calls_alloc, order_queue_at_head_calls_free, order_queue_at_head_calls_signal, order_queue_at_head_calls_drop, order_queue_at_head_calls_choose, order_queue_at_head_calls_weapon, order_queue_at_head_calls_nearby, order_queue_at_head_calls_circle, order_queue_at_head_calls_ring, order_queue_at_head_calls_rect, order_queue_at_head_calls_replace, order_queue_at_head_calls_piece, order_queue_at_head_calls_handler, order_queue_at_head_calls_release, order_queue_at_head_calls_find, order_queue_at_head_calls_start, order_queue_at_head_calls_send, order_queue_at_head_calls_activity_start, order_queue_at_head_calls_activity_walk, order_queue_at_head_calls_activity_send, order_queue_at_head_calls_kind_name };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OrderQueueAtHeadCall {
    OrderQueueAtHeadCalled called{};
    uint8_t argument_count{};
    OrderQueueAtHeadRef arguments[1]{};
    OrderQueueAtHeadRef result{};
};
inline constexpr OrderQueueAtHeadCall order_queue_at_head_calls[] = {
    {order_queue_at_head_calls_free, 1, {{order_queue_at_head_orders, 456}}, {-1, 0}},
    {order_queue_at_head_calls_free, 1, {{order_queue_at_head_orders, 456}}, {-1, 0}},
};
// End of reference cases pjkpwqrrxm.
// clang-format on

// clang-format off
// Reference cases, generated: set kmxysyjmqz, 4 cases. Do not edit by hand.
enum OrderQueueFrontOrDropBuffer : int8_t { order_queue_front_or_drop_units, order_queue_front_or_drop_orders, order_queue_front_or_drop_game, order_queue_front_or_drop_players, order_queue_front_or_drop_defs, order_queue_front_or_drop_kinds, order_queue_front_or_drop_motion, order_queue_front_or_drop_points, order_queue_front_or_drop_goal_object, order_queue_front_or_drop_goals, order_queue_front_or_drop_scripts, order_queue_front_or_drop_names, order_queue_front_or_drop_choices };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OrderQueueFrontOrDropRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OrderQueueFrontOrDropCase {
    const char* name{};
    OrderQueueFrontOrDropRef unit{};
    OrderQueueFrontOrDropRef order{};
    uint16_t units_u0_slot{};
    OrderQueueFrontOrDropRef units_u0_motion{};
    OrderQueueFrontOrDropRef units_u0_node{};
    OrderQueueFrontOrDropRef units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    OrderQueueFrontOrDropRef units_u0_def{};
    OrderQueueFrontOrDropRef units_u0_seat{};
    OrderQueueFrontOrDropRef units_u0_script{};
    OrderQueueFrontOrDropRef units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    OrderQueueFrontOrDropRef units_u1_motion{};
    OrderQueueFrontOrDropRef units_u1_node{};
    OrderQueueFrontOrDropRef units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    OrderQueueFrontOrDropRef units_u1_def{};
    OrderQueueFrontOrDropRef units_u1_seat{};
    OrderQueueFrontOrDropRef units_u1_script{};
    OrderQueueFrontOrDropRef units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    OrderQueueFrontOrDropRef orders_o1_bound{};
    OrderQueueFrontOrDropRef orders_o1_target{};
    OrderQueueFrontOrDropRef orders_o1_link_next{};
    OrderQueueFrontOrDropRef orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    OrderQueueFrontOrDropRef orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    OrderQueueFrontOrDropRef orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    OrderQueueFrontOrDropRef orders_o2_bound{};
    OrderQueueFrontOrDropRef orders_o2_target{};
    OrderQueueFrontOrDropRef orders_o2_link_next{};
    OrderQueueFrontOrDropRef orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    OrderQueueFrontOrDropRef orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    OrderQueueFrontOrDropRef orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    OrderQueueFrontOrDropRef orders_o3_bound{};
    OrderQueueFrontOrDropRef orders_o3_target{};
    OrderQueueFrontOrDropRef orders_o3_link_next{};
    OrderQueueFrontOrDropRef orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    OrderQueueFrontOrDropRef orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    OrderQueueFrontOrDropRef orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    OrderQueueFrontOrDropRef orders_o4_bound{};
    OrderQueueFrontOrDropRef orders_o4_target{};
    OrderQueueFrontOrDropRef orders_o4_link_next{};
    OrderQueueFrontOrDropRef orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    OrderQueueFrontOrDropRef orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    OrderQueueFrontOrDropRef orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    OrderQueueFrontOrDropRef orders_o5_bound{};
    OrderQueueFrontOrDropRef orders_o5_target{};
    OrderQueueFrontOrDropRef orders_o5_link_next{};
    OrderQueueFrontOrDropRef orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    OrderQueueFrontOrDropRef orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    OrderQueueFrontOrDropRef orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    OrderQueueFrontOrDropRef orders_o6_bound{};
    OrderQueueFrontOrDropRef orders_o6_target{};
    OrderQueueFrontOrDropRef orders_o6_link_next{};
    OrderQueueFrontOrDropRef orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    OrderQueueFrontOrDropRef orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    OrderQueueFrontOrDropRef orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    OrderQueueFrontOrDropRef orders_o7_bound{};
    OrderQueueFrontOrDropRef orders_o7_target{};
    OrderQueueFrontOrDropRef orders_o7_link_next{};
    OrderQueueFrontOrDropRef orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    OrderQueueFrontOrDropRef orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    OrderQueueFrontOrDropRef orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    OrderQueueFrontOrDropRef orders_o8_bound{};
    OrderQueueFrontOrDropRef orders_o8_target{};
    OrderQueueFrontOrDropRef orders_o8_link_next{};
    OrderQueueFrontOrDropRef orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    OrderQueueFrontOrDropRef orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    OrderQueueFrontOrDropRef orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    OrderQueueFrontOrDropRef orders_o9_bound{};
    OrderQueueFrontOrDropRef orders_o9_target{};
    OrderQueueFrontOrDropRef orders_o9_link_next{};
    OrderQueueFrontOrDropRef orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    OrderQueueFrontOrDropRef orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    OrderQueueFrontOrDropRef orders_o9_tail_b{};
    OrderQueueFrontOrDropRef game_unit_begin{};
    OrderQueueFrontOrDropRef game_unit_end{};
    int32_t game_def_count{};
    OrderQueueFrontOrDropRef game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    OrderQueueFrontOrDropRef motion_m0_object{};
    OrderQueueFrontOrDropRef motion_m1_object{};
    OrderQueueFrontOrDropRef motion_m0_goal{};
    OrderQueueFrontOrDropRef motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    OrderQueueFrontOrDropRef goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    OrderQueueFrontOrDropRef game_pointer{};
    OrderQueueFrontOrDropRef kind_table{};
    OrderQueueFrontOrDropRef kind_table_end{};
    /// Index into order_queue_front_or_drop_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into order_queue_front_or_drop_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OrderQueueFrontOrDropCase order_queue_front_or_drop_cases[] = {
    {"seed 6000018", {order_queue_front_or_drop_units, 0}, {order_queue_front_or_drop_orders, 570}, 1u, {-1, 0}, {order_queue_front_or_drop_orders, 228}, {order_queue_front_or_drop_orders, 114}, {1506589771, 116577865, -616508716}, {order_queue_front_or_drop_defs, 3380}, {order_queue_front_or_drop_players, 0}, {order_queue_front_or_drop_scripts, 0}, {order_queue_front_or_drop_orders, 246}, 30u, 220u, 3775226396u, 2u, {-1, 0}, {-1, 0}, {-1, 0}, {-1725384558, 1231900271, -189064737}, {order_queue_front_or_drop_defs, 3380}, {order_queue_front_or_drop_players, 256}, {order_queue_front_or_drop_scripts, 8}, {order_queue_front_or_drop_orders, 474}, 231u, 119u, 2969814582u, 1u, 237u, 565478280u, 2306274920u, {order_queue_front_or_drop_units, 0}, {order_queue_front_or_drop_units, 0}, {-1, 0}, {order_queue_front_or_drop_orders, 114}, {5162728, 16658363, 20814653}, 3811552520u, 3344592815u, {-547973640, -1327762804, 533245161, 1088729507, 214426539, -420641358}, {5, 196605787, 1589728085}, 8577024u, 2622143822u, 0u, {-1, 0}, 3078623071u, {-1, 0}, 2u, 9u, 507443769u, 3997608551u, {order_queue_front_or_drop_units, 0}, {order_queue_front_or_drop_units, 0}, {order_queue_front_or_drop_orders, 132}, {order_queue_front_or_drop_orders, 228}, {25370877, 19961484, 26875605}, 3057203045u, 2322480879u, {-70451466, -430730465, 305600999, -797201118, 505955949, -900182273}, {2, -1151606136, 643473581}, 8388800u, 475288482u, 0u, {order_queue_front_or_drop_orders, 342}, 1378569970u, {-1, 0}, 2u, 11u, 286727648u, 2815406679u, {order_queue_front_or_drop_units, 0}, {order_queue_front_or_drop_units, 312}, {-1, 0}, {order_queue_front_or_drop_orders, 342}, {3538040, 25093488, 1253195018}, 2944142307u, 3994017923u, {1374599180, 1526731803, 1776829338, 1392335287, -1061982446, 125718266}, {0, -1287923678, -809469027}, 8438336u, 2058768711u, 0u, {order_queue_front_or_drop_orders, 456}, 2739128328u, {-1, 0}, 2u, 143u, 1016174640u, 4251721945u, {order_queue_front_or_drop_units, 0}, {order_queue_front_or_drop_units, 312}, {order_queue_front_or_drop_orders, 360}, {order_queue_front_or_drop_orders, 456}, {8425105, -243875667, 3218878}, 284451341u, 168036023u, {-796469218, 2066130524, 1380140266, 1629301029, 1124371481, -2105577958}, {4, -18581841, 1980004439}, 8419024u, 461236462u, 0u, {-1, 0}, 1785659422u, {-1, 0}, 2u, 117u, 1656292765u, 56235928u, {-1, 0}, {-1, 0}, {-1, 0}, {order_queue_front_or_drop_orders, 570}, {7550645, 5874608, 3742840}, 3906955027u, 2208146605u, {-703858167, -2145690836, -2069136141, -1919400887, 657850081, -2049195979}, {1, 1207218495, -340524266}, 8273u, 1279890793u, 0u, {-1, 0}, 2725628283u, {-1, 0}, 240u, 3u, 2750546051u, 2678079282u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1870638799, -832458718, -187429360}, 3620775931u, 2799397868u, {-1082701345, -1612915239, -2003303766, -1855070388, 2047675342, -1243584268}, {-1490541077, -784887807, 1170445018}, 3296848854u, 3331437131u, 3956141767u, {-1, 0}, 2494667885u, {-1, 0}, 147u, 146u, 1841133062u, 2898731192u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1389403856, 1616737525, 381010196}, 2088099263u, 1065981342u, {-1435487389, 798795981, -365960081, -1025251074, 1081251584, 1086412649}, {799280543, 1826678804, 1302875205}, 3224962293u, 4099752038u, 3596904334u, {-1, 0}, 136630852u, {-1, 0}, 50u, 86u, 4215621685u, 440132500u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1352448336, 823232554, 42847264}, 3661341988u, 2104573707u, {144587299, 882738190, 127714816, 1959640174, -1421630450, 662926863}, {1628759918, 1121086418, -89281338}, 2845581532u, 2641458687u, 3390525208u, {-1, 0}, 1568637602u, {-1, 0}, 215u, 22u, 2993596152u, 2961383840u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1113470107, 493865309, 1825010847}, 3368968981u, 2436163875u, {-1912509877, -901569009, 2127607950, 1374208430, 1920568640, 971258280}, {1694351040, -1214300910, 1469576332}, 2311201263u, 1913341200u, 1333805252u, {-1, 0}, 3028582920u, {-1, 0}, {order_queue_front_or_drop_units, 0}, {-1, 939528816}, 1, {order_queue_front_or_drop_defs, 0}, 1834794615u, 1u, 3254014940u, 3u, 1u, 3373529089u, 2u, {2, 2}, 176u, 1952702984u, {3, 1}, 38069u, 1996991779u, {3, 2}, 519u, 3385738998u, {1, 1}, 34420u, 384346504u, {3, 3}, 56145u, 741170914u, {4, 4}, 29628u, 187929824u, 4812746u, 54801u, 4812746u, 12352u, 4812746u, 61536u, 4812746u, 13457u, 4812746u, 8393745u, 4812746u, 8406624u, 4812746u, 8393728u, 4812746u, 8406672u, {order_queue_front_or_drop_motion, 256}, {order_queue_front_or_drop_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_queue_front_or_drop_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_queue_front_or_drop_game, 0}, {order_queue_front_or_drop_kinds, 0}, {-1, 939642056}, 0, 6, 0, 1},
    {"seed 6000020", {order_queue_front_or_drop_units, 0}, {order_queue_front_or_drop_orders, 228}, 257u, {-1, 0}, {-1, 0}, {order_queue_front_or_drop_orders, 114}, {122499629, -2146396279, -824303143}, {order_queue_front_or_drop_defs, 3380}, {order_queue_front_or_drop_players, 0}, {order_queue_front_or_drop_scripts, 0}, {order_queue_front_or_drop_orders, 132}, 30u, 120u, 1073821471u, 258u, {-1, 0}, {-1, 0}, {-1, 0}, {-75455959, 393956523, -1557370788}, {order_queue_front_or_drop_defs, 3380}, {order_queue_front_or_drop_players, 256}, {order_queue_front_or_drop_scripts, 8}, {-1, 0}, 47u, 11u, 1225123259u, 1u, 12u, 1520689344u, 4056793215u, {order_queue_front_or_drop_units, 0}, {order_queue_front_or_drop_units, 0}, {-1, 0}, {order_queue_front_or_drop_orders, 114}, {11027248, 17841321, 2186154}, 1822283936u, 650108900u, {1965365733, 354652105, -7788252, -1894430158, -332383621, -2070227132}, {3, 1863801850, 157507598}, 181329u, 471124886u, 0u, {-1, 0}, 699362693u, {-1, 0}, 6u, 190u, 3123241576u, 1792793176u, {-1, 0}, {-1, 0}, {-1, 0}, {order_queue_front_or_drop_orders, 228}, {9409244, 13794461, 28212660}, 2006806768u, 3923810833u, {-1359335616, -1990654999, -1918199781, 194739887, -308593272, -815436995}, {0, 681877097, -699033475}, 151760u, 3897603821u, 0u, {-1, 0}, 790650059u, {-1, 0}, 190u, 76u, 2946990340u, 2942498343u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-982798220, -540520186, 1761052082}, 2423307218u, 1717416631u, {-781423374, -1028500501, -1860073972, -1645573764, 1416137950, -73487673}, {-166860508, 771807920, -1618033797}, 3151073771u, 3027900093u, 588542091u, {-1, 0}, 229476137u, {-1, 0}, 45u, 4u, 2768198892u, 2738721021u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {895825388, -389579776, -274166845}, 616694219u, 4220593526u, {953079753, -1530438510, -1510843336, 550521666, 515632222, 87270662}, {1140384815, -1327998543, -970281850}, 3841887803u, 2449956935u, 3220723520u, {-1, 0}, 387036360u, {-1, 0}, 140u, 218u, 1398926911u, 3126924524u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-2023241006, -1182069684, -664868371}, 2836013276u, 1328225492u, {-1165960436, -1648331652, -88602949, -1215534580, 1668487722, 117251089}, {177388398, -501880911, -2103512896}, 3428650723u, 3718929475u, 1382849810u, {-1, 0}, 4162388821u, {-1, 0}, 236u, 39u, 3540581952u, 1423154208u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-844726549, 1293477142, 1727771819}, 498421532u, 1048851415u, {-1490060632, 1194429493, -1604978002, -16346898, -1905030653, 423700186}, {-1898611977, 284871794, 1742844360}, 1791737252u, 2996392059u, 2321152560u, {-1, 0}, 384546655u, {-1, 0}, 191u, 50u, 3326869325u, 2380427292u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1076646804, -2120785629, -606746438}, 982876859u, 3533069466u, {967250712, -1555324486, 955107972, -1239662310, -102965595, 587316097}, {-1706842471, 1015991281, 1541650473}, 2956412186u, 1242628944u, 622721997u, {-1, 0}, 3605448991u, {-1, 0}, 93u, 248u, 1566632768u, 1091675076u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-666224784, 1244363874, -1857881967}, 71780505u, 1205327955u, {660677021, 1761773236, 56054174, -973586260, 1884908826, -491094265}, {100924650, 1246659717, -1055697750}, 3679349833u, 3459228266u, 1983714363u, {-1, 0}, 1140445862u, {-1, 0}, 112u, 19u, 2879631805u, 1864077719u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1207525533, 380868694, -762037302}, 3896997564u, 3566095220u, {-1577552636, 1145894824, -1920285580, 1971449910, 996518741, 1340524050}, {1941798272, 1571775302, -1992782075}, 2211712585u, 1102628775u, 1892510497u, {-1, 0}, 1754110805u, {-1, 0}, {order_queue_front_or_drop_units, 0}, {-1, 939528816}, 5, {order_queue_front_or_drop_defs, 0}, 256661248u, 1u, 2469885676u, 1u, 1u, 3967579160u, 2u, {1, 1}, 13297u, 1024977287u, {1, 4}, 33929u, 532668943u, {2, 3}, 40045u, 1485117940u, {4, 1}, 18047u, 3377354094u, {4, 4}, 64918u, 2220436408u, {1, 1}, 39654u, 91262459u, 4812746u, 8390144u, 4812746u, 8417297u, 4812746u, 8451200u, 4812746u, 8442097u, 4812746u, 34448u, 4812746u, 176880u, 4812746u, 30336u, 4812746u, 8447009u, {order_queue_front_or_drop_motion, 256}, {order_queue_front_or_drop_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_queue_front_or_drop_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_queue_front_or_drop_game, 0}, {order_queue_front_or_drop_kinds, 0}, {-1, 939642056}, 6, 5, 1, 0},
    {"seed 6000028", {order_queue_front_or_drop_units, 0}, {-1, 0}, 1u, {order_queue_front_or_drop_motion, 0}, {order_queue_front_or_drop_orders, 114}, {-1, 0}, {1552062568, -25400753, 360958325}, {order_queue_front_or_drop_defs, 3380}, {order_queue_front_or_drop_players, 0}, {order_queue_front_or_drop_scripts, 0}, {-1, 0}, 189u, 179u, 2970264820u, 258u, {order_queue_front_or_drop_motion, 64}, {-1, 0}, {-1, 0}, {1926152154, 58721600, 1713938004}, {order_queue_front_or_drop_defs, 3380}, {order_queue_front_or_drop_players, 256}, {order_queue_front_or_drop_scripts, 8}, {-1, 0}, 130u, 19u, 2701143163u, 6u, 169u, 115218917u, 2042214804u, {order_queue_front_or_drop_units, 0}, {-1, 0}, {-1, 0}, {order_queue_front_or_drop_orders, 114}, {10541403, 18195927, 1471584285}, 303706791u, 3717326976u, {-256737088, -1242512843, 460368174, -990335356, -199195632, 1895579233}, {5, -963624278, 376036552}, 8422448u, 1698501523u, 0u, {-1, 0}, 783095476u, {-1, 0}, 5u, 137u, 3221891236u, 650899209u, {-1, 0}, {-1, 0}, {-1, 0}, {order_queue_front_or_drop_orders, 228}, {23239255, 25835667, 33271795}, 232666977u, 2910596600u, {816057017, -1885521344, 846261098, -861265820, -1669700905, -734154201}, {1, 639564822, -904635432}, 8394369u, 3270139079u, 0u, {-1, 0}, 2804807614u, {-1, 0}, 174u, 14u, 1119605662u, 566882490u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-469150219, 407226222, -1247629190}, 2518529068u, 865904736u, {1955569192, 1846635565, 822694151, 2115907315, -1010667149, 812033829}, {1959582180, 301329820, 612453471}, 2891968922u, 536841516u, 622148129u, {-1, 0}, 3363453481u, {-1, 0}, 118u, 203u, 2202885151u, 823895928u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-77318718, -967496020, 328430316}, 3289861483u, 2600291702u, {1495338815, 1612495068, 401549503, -1376876125, -411030002, -1435338002}, {1087817561, -1618426969, 2020633465}, 3606138678u, 501868317u, 4236440u, {-1, 0}, 2393272529u, {-1, 0}, 111u, 224u, 3837525689u, 4143903471u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1019466110, -1687522552, 1952983085}, 1557898235u, 1010705033u, {-176117378, -179553271, 728336527, 1433719763, 785669844, 81724979}, {1731957727, -1118873953, -1542506639}, 516421153u, 3765920288u, 2321539865u, {-1, 0}, 2980313319u, {-1, 0}, 184u, 251u, 2859128255u, 3950311409u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-992523340, -1717931548, 594926807}, 2231461024u, 2603826474u, {1851158337, -729952930, -686732011, 683793356, 1689391120, -256873912}, {1121681972, 1631482938, 1486167846}, 2504388958u, 1185593801u, 601993472u, {-1, 0}, 2918631392u, {-1, 0}, 197u, 147u, 151742064u, 3715090130u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1828252408, 1164154555, -1054260927}, 3374558689u, 795190894u, {-290628358, -478809597, -75354183, 1893679331, -2136015678, -1176176519}, {-74274164, 1991032909, 973599999}, 1469489363u, 4061963189u, 2871795840u, {-1, 0}, 3367687390u, {-1, 0}, 14u, 43u, 1856248346u, 1359131081u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-532031276, -1321887011, 1336493738}, 2298124180u, 2600937616u, {-1128799014, 1169956172, 78263942, 220209371, 777243782, -1347957881}, {-1942545044, -1664090495, 14814926}, 1715872819u, 4207066931u, 162905473u, {-1, 0}, 2126353123u, {-1, 0}, 243u, 85u, 3501089441u, 2209601372u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-765635088, 1687050657, 1493164540}, 1019625500u, 1819473342u, {1784723292, -303420871, -1123642481, -2120236364, 1088861264, 1542656934}, {159261637, 1843023238, -1455855149}, 74068370u, 156387198u, 1980322720u, {-1, 0}, 3553807966u, {-1, 0}, {order_queue_front_or_drop_units, 0}, {-1, 939528816}, 0, {order_queue_front_or_drop_defs, 0}, 2962306151u, 0u, 336645400u, 0u, 1u, 3500479139u, 2u, {1, 3}, 34601u, 752365755u, {2, 1}, 12281u, 2744685532u, {1, 4}, 64532u, 3829007060u, {1, 1}, 12922u, 2696457932u, {2, 2}, 46945u, 3678752922u, {2, 4}, 63620u, 4172154634u, 4812746u, 189953u, 4812746u, 8393344u, 4812746u, 8396945u, 4812746u, 8433680u, 4812746u, 8409616u, 4812746u, 42513u, 4812746u, 8393888u, 4812746u, 8392832u, {order_queue_front_or_drop_motion, 256}, {order_queue_front_or_drop_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_queue_front_or_drop_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_queue_front_or_drop_game, 0}, {order_queue_front_or_drop_kinds, 0}, {-1, 939642056}, 11, 0, 1, 0},
    {"seed 6000035", {order_queue_front_or_drop_units, 0}, {order_queue_front_or_drop_orders, 570}, 257u, {-1, 0}, {order_queue_front_or_drop_orders, 114}, {order_queue_front_or_drop_orders, 228}, {-1986802956, -378838830, 727527210}, {order_queue_front_or_drop_defs, 0}, {order_queue_front_or_drop_players, 0}, {order_queue_front_or_drop_scripts, 0}, {order_queue_front_or_drop_orders, 474}, 49u, 20u, 554528331u, 258u, {order_queue_front_or_drop_motion, 64}, {-1, 0}, {-1, 0}, {2070684230, 464987988, 350668730}, {order_queue_front_or_drop_defs, 2704}, {order_queue_front_or_drop_players, 256}, {order_queue_front_or_drop_scripts, 8}, {-1, 0}, 124u, 253u, 3640787638u, 2u, 111u, 974009997u, 1730344098u, {order_queue_front_or_drop_units, 0}, {-1, 0}, {-1, 0}, {order_queue_front_or_drop_orders, 114}, {31354561, 940716, 5842998}, 3424749817u, 1524898470u, {-274302530, 849647414, -1476205065, 1664322185, 1580651704, 278088680}, {5, -2125157472, -1875601488}, 8406257u, 431739310u, 0u, {order_queue_front_or_drop_orders, 342}, 306851145u, {-1, 0}, 3u, 66u, 2736765588u, 3722921648u, {order_queue_front_or_drop_units, 0}, {-1, 0}, {-1, 0}, {order_queue_front_or_drop_orders, 228}, {-808969257, 27551304, 15921764}, 980984795u, 4000927642u, {919070655, -1942211001, 1416541341, -581441149, 747941808, -1791192287}, {1, 889765400, 2076066013}, 168161u, 983175074u, 0u, {-1, 0}, 379596981u, {-1, 0}, 0u, 157u, 151206317u, 2833987636u, {order_queue_front_or_drop_units, 0}, {-1, 0}, {-1, 0}, {order_queue_front_or_drop_orders, 342}, {18225708, 26651431, 12994923}, 191529390u, 817032225u, {-873878022, 881117425, 516782524, -1901164191, -1345170784, 1430400003}, {2, 1616559173, -846007764}, 16929u, 4008358120u, 0u, {order_queue_front_or_drop_orders, 456}, 2785705715u, {-1, 0}, 1u, 120u, 1069366973u, 2503525322u, {order_queue_front_or_drop_units, 0}, {order_queue_front_or_drop_units, 0}, {-1, 0}, {order_queue_front_or_drop_orders, 456}, {21874593, 5218337, 17139092}, 2159769439u, 609021591u, {-1974199976, 647799047, -448851079, -313120015, 688635989, 1898467957}, {2, -626099575, -1441440074}, 8410289u, 3996502567u, 0u, {-1, 0}, 3109106303u, {-1, 0}, 0u, 213u, 2455954008u, 186199244u, {-1, 0}, {-1, 0}, {-1, 0}, {order_queue_front_or_drop_orders, 570}, {8128472, 18871984, 32686167}, 1578337723u, 4198150089u, {1471733032, -811425818, 396110057, -1029081975, 1799122997, 1114568616}, {3, 2009675271, 1882599139}, 8427216u, 1877422099u, 0u, {-1, 0}, 3041364161u, {-1, 0}, 235u, 17u, 3562509843u, 4096347769u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1629884874, -1057027867, 496286356}, 3523838231u, 2806583362u, {761482914, -766331943, 18081901, -3098078, -100318360, 526721500}, {-796823021, 648987442, 668432022}, 3921645716u, 1846457602u, 2910553077u, {-1, 0}, 2108482455u, {-1, 0}, 120u, 87u, 298271818u, 3498141005u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {2034225273, -450458175, -1488435634}, 1606148174u, 1442055031u, {1724628730, 864696432, -469482382, -36932393, 428016380, 1112243282}, {-1780187918, 1429997615, 1393149011}, 468820946u, 3740628727u, 1969124002u, {-1, 0}, 3662121927u, {-1, 0}, 88u, 197u, 4120303277u, 3341762700u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-924568205, -2029766506, 46787389}, 3395602858u, 962961474u, {551123060, -181924737, 1616204716, -1909038788, 2737844, 655623083}, {1262957435, 136886287, -100424453}, 1561130261u, 3060313218u, 3706655422u, {-1, 0}, 3919671714u, {-1, 0}, 104u, 33u, 3507173517u, 1967305600u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1164370233, -1318043975, 1649408170}, 906245863u, 2882101227u, {-2034531887, 649758897, -2109800569, -469230240, 321501426, -1563772983}, {1917736912, -1372226870, 753628668}, 147738134u, 3767614608u, 661175601u, {-1, 0}, 689844118u, {-1, 0}, {order_queue_front_or_drop_units, 0}, {-1, 939528816}, 2, {order_queue_front_or_drop_defs, 0}, 3823947287u, 1u, 2143543810u, 1u, 1u, 1824601647u, 3u, {1, 3}, 35534u, 177903245u, {3, 3}, 50741u, 2647875060u, {4, 4}, 24508u, 1558777584u, {4, 3}, 61715u, 1454998381u, {2, 4}, 58586u, 2281697410u, {3, 3}, 38966u, 4105291227u, 4812746u, 8417281u, 4812746u, 8422544u, 4812746u, 17425u, 4812746u, 8413824u, 4812746u, 42736u, 4812746u, 57473u, 4812746u, 5121u, 4812746u, 140432u, {order_queue_front_or_drop_motion, 256}, {order_queue_front_or_drop_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_queue_front_or_drop_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_queue_front_or_drop_game, 0}, {order_queue_front_or_drop_kinds, 0}, {-1, 939642056}, 11, 6, 1, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OrderQueueFrontOrDropChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OrderQueueFrontOrDropChange order_queue_front_or_drop_changes[] = {
    {order_queue_front_or_drop_orders, 570, 0x14},
    {order_queue_front_or_drop_orders, 571, 0x28},
    {order_queue_front_or_drop_orders, 572, 0x5f},
    {order_queue_front_or_drop_orders, 588, 0xf4},
    {order_queue_front_or_drop_orders, 589, 0x31},
    {order_queue_front_or_drop_orders, 590, 0x5f},
    {order_queue_front_or_drop_orders, 216, 0xe4},
    {order_queue_front_or_drop_orders, 217, 0x13},
    {order_queue_front_or_drop_orders, 219, 0x38},
    {order_queue_front_or_drop_orders, 243, 0x10},
    {order_queue_front_or_drop_orders, 245, 0x38},
    {order_queue_front_or_drop_orders, 570, 0x14},
    {order_queue_front_or_drop_orders, 571, 0x28},
    {order_queue_front_or_drop_orders, 572, 0x5f},
    {order_queue_front_or_drop_orders, 588, 0xf4},
    {order_queue_front_or_drop_orders, 589, 0x31},
    {order_queue_front_or_drop_orders, 590, 0x5f},
};
enum OrderQueueFrontOrDropCalled : uint8_t { order_queue_front_or_drop_calls_alloc, order_queue_front_or_drop_calls_free, order_queue_front_or_drop_calls_signal, order_queue_front_or_drop_calls_drop, order_queue_front_or_drop_calls_choose, order_queue_front_or_drop_calls_weapon, order_queue_front_or_drop_calls_nearby, order_queue_front_or_drop_calls_circle, order_queue_front_or_drop_calls_ring, order_queue_front_or_drop_calls_rect, order_queue_front_or_drop_calls_replace, order_queue_front_or_drop_calls_piece, order_queue_front_or_drop_calls_handler, order_queue_front_or_drop_calls_release, order_queue_front_or_drop_calls_find, order_queue_front_or_drop_calls_start, order_queue_front_or_drop_calls_send, order_queue_front_or_drop_calls_activity_start, order_queue_front_or_drop_calls_activity_walk, order_queue_front_or_drop_calls_activity_send, order_queue_front_or_drop_calls_kind_name };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OrderQueueFrontOrDropCall {
    OrderQueueFrontOrDropCalled called{};
    uint8_t argument_count{};
    OrderQueueFrontOrDropRef arguments[1]{};
    OrderQueueFrontOrDropRef result{};
};
inline constexpr OrderQueueFrontOrDropCall order_queue_front_or_drop_calls[] = {
    {order_queue_front_or_drop_calls_free, 1, {{order_queue_front_or_drop_orders, 570}}, {-1, 0}},
    {order_queue_front_or_drop_calls_free, 1, {{order_queue_front_or_drop_orders, 570}}, {-1, 0}},
};
// End of reference cases kmxysyjmqz.
// clang-format on

// clang-format off
// Reference cases, generated: set kxjhstmvxw, 3 cases. Do not edit by hand.
enum OrderQueueInterruptBuffer : int8_t { order_queue_interrupt_units, order_queue_interrupt_orders, order_queue_interrupt_game, order_queue_interrupt_players, order_queue_interrupt_defs, order_queue_interrupt_kinds, order_queue_interrupt_motion, order_queue_interrupt_points, order_queue_interrupt_goal_object, order_queue_interrupt_goals, order_queue_interrupt_scripts, order_queue_interrupt_names, order_queue_interrupt_choices };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OrderQueueInterruptRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OrderQueueInterruptCase {
    const char* name{};
    OrderQueueInterruptRef unit{};
    OrderQueueInterruptRef order{};
    uint16_t units_u0_slot{};
    OrderQueueInterruptRef units_u0_motion{};
    OrderQueueInterruptRef units_u0_node{};
    OrderQueueInterruptRef units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    OrderQueueInterruptRef units_u0_def{};
    OrderQueueInterruptRef units_u0_seat{};
    OrderQueueInterruptRef units_u0_script{};
    OrderQueueInterruptRef units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    OrderQueueInterruptRef units_u1_motion{};
    OrderQueueInterruptRef units_u1_node{};
    OrderQueueInterruptRef units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    OrderQueueInterruptRef units_u1_def{};
    OrderQueueInterruptRef units_u1_seat{};
    OrderQueueInterruptRef units_u1_script{};
    OrderQueueInterruptRef units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    OrderQueueInterruptRef orders_o1_bound{};
    OrderQueueInterruptRef orders_o1_target{};
    OrderQueueInterruptRef orders_o1_link_next{};
    OrderQueueInterruptRef orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    OrderQueueInterruptRef orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    OrderQueueInterruptRef orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    OrderQueueInterruptRef orders_o2_bound{};
    OrderQueueInterruptRef orders_o2_target{};
    OrderQueueInterruptRef orders_o2_link_next{};
    OrderQueueInterruptRef orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    OrderQueueInterruptRef orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    OrderQueueInterruptRef orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    OrderQueueInterruptRef orders_o3_bound{};
    OrderQueueInterruptRef orders_o3_target{};
    OrderQueueInterruptRef orders_o3_link_next{};
    OrderQueueInterruptRef orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    OrderQueueInterruptRef orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    OrderQueueInterruptRef orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    OrderQueueInterruptRef orders_o4_bound{};
    OrderQueueInterruptRef orders_o4_target{};
    OrderQueueInterruptRef orders_o4_link_next{};
    OrderQueueInterruptRef orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    OrderQueueInterruptRef orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    OrderQueueInterruptRef orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    OrderQueueInterruptRef orders_o5_bound{};
    OrderQueueInterruptRef orders_o5_target{};
    OrderQueueInterruptRef orders_o5_link_next{};
    OrderQueueInterruptRef orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    OrderQueueInterruptRef orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    OrderQueueInterruptRef orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    OrderQueueInterruptRef orders_o6_bound{};
    OrderQueueInterruptRef orders_o6_target{};
    OrderQueueInterruptRef orders_o6_link_next{};
    OrderQueueInterruptRef orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    OrderQueueInterruptRef orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    OrderQueueInterruptRef orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    OrderQueueInterruptRef orders_o7_bound{};
    OrderQueueInterruptRef orders_o7_target{};
    OrderQueueInterruptRef orders_o7_link_next{};
    OrderQueueInterruptRef orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    OrderQueueInterruptRef orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    OrderQueueInterruptRef orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    OrderQueueInterruptRef orders_o8_bound{};
    OrderQueueInterruptRef orders_o8_target{};
    OrderQueueInterruptRef orders_o8_link_next{};
    OrderQueueInterruptRef orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    OrderQueueInterruptRef orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    OrderQueueInterruptRef orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    OrderQueueInterruptRef orders_o9_bound{};
    OrderQueueInterruptRef orders_o9_target{};
    OrderQueueInterruptRef orders_o9_link_next{};
    OrderQueueInterruptRef orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    OrderQueueInterruptRef orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    OrderQueueInterruptRef orders_o9_tail_b{};
    OrderQueueInterruptRef game_unit_begin{};
    OrderQueueInterruptRef game_unit_end{};
    int32_t game_def_count{};
    OrderQueueInterruptRef game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    OrderQueueInterruptRef motion_m0_object{};
    OrderQueueInterruptRef motion_m1_object{};
    OrderQueueInterruptRef motion_m0_goal{};
    OrderQueueInterruptRef motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    OrderQueueInterruptRef goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    OrderQueueInterruptRef game_pointer{};
    OrderQueueInterruptRef kind_table{};
    OrderQueueInterruptRef kind_table_end{};
    /// Index into order_queue_interrupt_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into order_queue_interrupt_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OrderQueueInterruptCase order_queue_interrupt_cases[] = {
    {"seed 7000023", {order_queue_interrupt_units, 0}, {order_queue_interrupt_orders, 228}, 1u, {order_queue_interrupt_motion, 0}, {order_queue_interrupt_orders, 114}, {-1, 0}, {1109043465, -263466988, -1016351952}, {order_queue_interrupt_defs, 0}, {order_queue_interrupt_players, 0}, {order_queue_interrupt_scripts, 0}, {order_queue_interrupt_orders, 246}, 91u, 189u, 3641224968u, 258u, {order_queue_interrupt_motion, 64}, {-1, 0}, {-1, 0}, {-1055570456, 1554405052, 1480731908}, {order_queue_interrupt_defs, 676}, {order_queue_interrupt_players, 256}, {order_queue_interrupt_scripts, 8}, {-1, 0}, 99u, 13u, 1208279732u, 4u, 186u, 4035563688u, 2567571750u, {order_queue_interrupt_units, 0}, {-1, 0}, {-1, 0}, {order_queue_interrupt_orders, 114}, {31307344, 20125222, 21499429}, 356900907u, 2170177003u, {-183541224, 818002302, -98489431, 903406691, 63343081, -1920740844}, {4, 743501777, 82851716}, 26112u, 3086919302u, 0u, {-1, 0}, 115651889u, {-1, 0}, 6u, 233u, 3328810212u, 1264166366u, {-1, 0}, {order_queue_interrupt_units, 0}, {-1, 0}, {order_queue_interrupt_orders, 228}, {7590325, 1081441, 19483566}, 1706020016u, 453629740u, {476363930, -184511167, 313529397, 383859182, 172015872, 1585040944}, {5, -1870894641, -1242207539}, 5361u, 3658049335u, 0u, {-1, 0}, 722498624u, {-1, 0}, 246u, 128u, 2772269340u, 1237417587u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1477803020, 85688318, 913693452}, 798469446u, 2648640377u, {-357388031, 785065544, 172124777, -1495116754, 1620812221, -2127726965}, {-797167659, -447608874, 280638786}, 2488899371u, 1898457813u, 4196707692u, {-1, 0}, 2661961640u, {-1, 0}, 231u, 116u, 1136136502u, 1916849881u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {417380756, -174722595, 1046541642}, 972882158u, 2784038878u, {89863867, 302024925, 1618871120, -1566689254, -701231020, -739642581}, {1544575053, -1272730655, -358448498}, 3834700055u, 4009612430u, 3656116664u, {-1, 0}, 1061929238u, {-1, 0}, 226u, 234u, 869320015u, 1147088531u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1875979019, 481977357, 1464233488}, 3389016338u, 2809100515u, {1175758746, -1911139383, -914002370, -334422017, 842897672, -1568151226}, {-1437608783, 1273120637, 1655781787}, 4123856922u, 2919302237u, 1607893016u, {-1, 0}, 1970092466u, {-1, 0}, 127u, 84u, 3730342113u, 115097507u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1540621865, -1186988097, -1613781061}, 203863751u, 2235124920u, {963462927, -1609492759, -616397201, -93628760, -2021801961, -795293016}, {-260544626, 1840439434, 97825595}, 3854616226u, 1603009832u, 636701407u, {-1, 0}, 3652787691u, {-1, 0}, 201u, 183u, 3255925824u, 1589140236u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-286798368, -64811027, 637714754}, 3145561271u, 2828555778u, {-380591378, 1554944360, 1593381641, -275143195, -1081579881, -671008646}, {516880477, -111005857, 767275643}, 627773345u, 3615404078u, 773153523u, {-1, 0}, 3408083222u, {-1, 0}, 214u, 49u, 3449544136u, 1920097785u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {6374143, 803760864, 1950027002}, 2704048936u, 410708492u, {-497919311, -1987975085, 636588246, -360693949, 1080891159, -1283503024}, {72959082, -1235856896, -19141269}, 3987691216u, 3923769386u, 3448560551u, {-1, 0}, 2314865595u, {-1, 0}, 93u, 14u, 3550077450u, 348285222u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1698054005, -104788679, -726769590}, 205696825u, 1829887627u, {-1898829685, -1280933846, 400412315, 1876019740, -2065806347, -105289339}, {1170070497, 653333665, -2000427789}, 2145527165u, 1392411579u, 3552443679u, {-1, 0}, 4024125712u, {-1, 0}, {order_queue_interrupt_units, 0}, {-1, 939528816}, 2, {order_queue_interrupt_defs, 0}, 4205657401u, 1u, 1222411761u, 0u, 1u, 2992038524u, 2u, {3, 1}, 8019u, 2905865072u, {3, 1}, 48216u, 2110467030u, {4, 2}, 57954u, 2530868284u, {2, 4}, 22243u, 360375445u, {3, 4}, 53336u, 1651071921u, {4, 3}, 63469u, 3655350181u, 4812746u, 46736u, 4812746u, 49664u, 4812746u, 163969u, 4812746u, 32800u, 4812746u, 8437760u, 4812746u, 50704u, 4812746u, 8421920u, 4812746u, 38401u, {order_queue_interrupt_motion, 256}, {order_queue_interrupt_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_queue_interrupt_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_queue_interrupt_game, 0}, {order_queue_interrupt_kinds, 0}, {-1, 939642056}, 0, 11, 0, 1},
    {"seed 7000031", {order_queue_interrupt_units, 0}, {order_queue_interrupt_orders, 342}, 1u, {-1, 0}, {order_queue_interrupt_orders, 114}, {-1, 0}, {-1836687674, 1921580873, -1050880295}, {order_queue_interrupt_defs, 0}, {order_queue_interrupt_players, 0}, {order_queue_interrupt_scripts, 0}, {order_queue_interrupt_orders, 246}, 21u, 105u, 1895973052u, 2u, {order_queue_interrupt_motion, 64}, {-1, 0}, {-1, 0}, {1450062717, -1875200803, 311395885}, {order_queue_interrupt_defs, 2704}, {order_queue_interrupt_players, 256}, {order_queue_interrupt_scripts, 8}, {-1, 0}, 210u, 31u, 2835694644u, 3u, 143u, 2150331500u, 981378205u, {order_queue_interrupt_units, 0}, {order_queue_interrupt_units, 0}, {-1, 0}, {order_queue_interrupt_orders, 114}, {2119415, -1906463341, 775316}, 1828384888u, 1816709442u, {-646525518, 416364434, -95520541, -1626191094, 404710995, 1853553433}, {5, -1528338954, 1131002522}, 53345u, 3026910956u, 0u, {order_queue_interrupt_orders, 228}, 2639687127u, {-1, 0}, 5u, 88u, 1417249133u, 4007033767u, {order_queue_interrupt_units, 0}, {order_queue_interrupt_units, 0}, {order_queue_interrupt_orders, 132}, {order_queue_interrupt_orders, 228}, {21621662, 2591841, 20839644}, 4108754223u, 3475947342u, {2692749, 2112641489, 739661306, 864400238, 955122394, -300749184}, {3, 1601649887, -1518561911}, 25217u, 2622611631u, 0u, {-1, 0}, 2832089389u, {-1, 0}, 6u, 233u, 2655451384u, 1785369238u, {-1, 0}, {-1, 0}, {-1, 0}, {order_queue_interrupt_orders, 342}, {15028321, 4350663, 15340739}, 542047362u, 67546829u, {-365714846, 1368000253, 1004561591, -643465588, -1192463498, -422072617}, {1, 645279860, -278869688}, 63200u, 1569170797u, 0u, {-1, 0}, 2355130104u, {-1, 0}, 134u, 88u, 3388198839u, 2964029717u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-777950351, 1697224662, -1380123681}, 1780962620u, 2425502460u, {779612762, -676883772, -1709242533, 612310529, 810870302, 1048148725}, {903716518, 1193978338, 1355480521}, 3775435888u, 2203802579u, 3959994275u, {-1, 0}, 2775183741u, {-1, 0}, 30u, 13u, 1085199080u, 3296751025u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-269284246, 1103061493, 498299285}, 62710517u, 1671671172u, {-730335443, 2027556580, 433380999, -1031041243, -561929006, -1452692929}, {435061032, -256418707, 2086981616}, 1456282269u, 1179044370u, 2140960656u, {-1, 0}, 3702516679u, {-1, 0}, 172u, 92u, 1252516226u, 1684579305u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1923270531, 1610934250, 1673718614}, 3954095170u, 2583408881u, {324601699, 1159375257, 354005037, 1083979203, 44231921, -1197437297}, {-2024375081, 1364962961, -1246099851}, 1542407471u, 3658837450u, 2184107420u, {-1, 0}, 1261585298u, {-1, 0}, 114u, 53u, 1462397442u, 1462682071u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1838722557, 2093026350, -170347764}, 2492537040u, 1189290421u, {2020051775, -1459234721, 1405622872, 1088778553, 914812248, -1902214898}, {-1991072655, 1715583359, 2090879176}, 3264688276u, 3023173654u, 3982281839u, {-1, 0}, 4008957671u, {-1, 0}, 240u, 223u, 3037110947u, 1259123530u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1909859064, 78020540, -1587357548}, 3027537964u, 3897647508u, {1209267973, -392510468, -1404671410, 1090307049, -927958391, 1002837593}, {-660336321, 184046526, 293465305}, 808833002u, 2966530766u, 881666378u, {-1, 0}, 2770342552u, {-1, 0}, 1u, 92u, 1276477905u, 2043946758u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1537714716, 1919668398, 129795761}, 2050444676u, 3816230055u, {1587435286, 468154408, 1755466105, 270683743, 1691998155, -1707899973}, {-1563015751, 642466217, -2118740906}, 884196552u, 3380001149u, 3581664369u, {-1, 0}, 1883294315u, {-1, 0}, {order_queue_interrupt_units, 0}, {-1, 939528816}, 2, {order_queue_interrupt_defs, 0}, 2096831115u, 1u, 3438056389u, 1u, 1u, 2393628423u, 0u, {2, 1}, 4882u, 1545859554u, {3, 3}, 2338u, 1068543630u, {1, 2}, 65526u, 1901057494u, {3, 1}, 29615u, 3957011659u, {3, 2}, 30843u, 235692369u, {2, 3}, 29195u, 1729897607u, 4812746u, 8447056u, 4812746u, 8405137u, 4812746u, 21153u, 4812746u, 8405233u, 4812746u, 41105u, 4812746u, 38545u, 4812746u, 8426672u, 4812746u, 8561168u, {order_queue_interrupt_motion, 256}, {order_queue_interrupt_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_queue_interrupt_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_queue_interrupt_game, 0}, {order_queue_interrupt_kinds, 0}, {-1, 939642056}, 11, 8, 1, 0},
    {"seed 7000038", {order_queue_interrupt_units, 0}, {-1, 0}, 1u, {order_queue_interrupt_motion, 0}, {order_queue_interrupt_orders, 228}, {-1, 0}, {-1763533085, 1659704316, -758348523}, {order_queue_interrupt_defs, 2704}, {order_queue_interrupt_players, 0}, {order_queue_interrupt_scripts, 0}, {-1, 0}, 5u, 183u, 3372453420u, 2u, {order_queue_interrupt_motion, 64}, {-1, 0}, {-1, 0}, {-1760078610, -857739445, 400846288}, {order_queue_interrupt_defs, 676}, {order_queue_interrupt_players, 256}, {order_queue_interrupt_scripts, 8}, {order_queue_interrupt_orders, 588}, 237u, 36u, 554052678u, 0u, 80u, 3127984736u, 3583796414u, {-1, 0}, {-1, 0}, {-1, 0}, {order_queue_interrupt_orders, 114}, {19995611, 24468867, 23293837}, 4040509004u, 1535222274u, {-1745131102, -1557803931, 1334134545, 193298658, -928368402, 2034260373}, {2, -1218204917, -2108167350}, 8390257u, 3053185049u, 0u, {-1, 0}, 3622641861u, {-1, 0}, 3u, 124u, 1654497716u, 63592067u, {order_queue_interrupt_units, 0}, {-1, 0}, {-1, 0}, {order_queue_interrupt_orders, 228}, {32015669, 27693745, 127893}, 9740652u, 60034352u, {-998520567, 369902372, 1400442384, 635297517, 1577454669, 1853067978}, {1, -2092367500, -811743193}, 8418817u, 4159838419u, 0u, {order_queue_interrupt_orders, 342}, 703362631u, {-1, 0}, 7u, 3u, 643970897u, 1904510455u, {order_queue_interrupt_units, 0}, {-1, 0}, {-1, 0}, {order_queue_interrupt_orders, 342}, {21868306, 2279127, 18798923}, 2592202096u, 2229154055u, {488701816, 1529888255, -848198472, 1094300459, -1665009627, -614190809}, {5, -2100346114, 948322678}, 8442976u, 898749603u, 0u, {-1, 0}, 4021540609u, {-1, 0}, 1u, 226u, 1033743208u, 2531609938u, {-1, 0}, {-1, 0}, {-1, 0}, {order_queue_interrupt_orders, 456}, {6485848, 978764, 11779910}, 4183255867u, 2452628803u, {1167708143, -253351299, -2137291383, -177115620, -823997723, 1618609786}, {2, 1327886765, -753595003}, 1585u, 1608433196u, 0u, {-1, 0}, 2339651073u, {-1, 0}, 0u, 85u, 23245913u, 2866694669u, {-1, 0}, {order_queue_interrupt_units, 312}, {-1, 0}, {order_queue_interrupt_orders, 570}, {8569536, 12368369, -2143662880}, 4251135571u, 2374583015u, {527167917, 1251098946, 1442448383, -1523003747, 562900456, 37589488}, {1, 1049932465, -1332077360}, 50768u, 1493174968u, 0u, {-1, 0}, 1387525363u, {-1, 0}, 143u, 26u, 1660352040u, 977710609u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {521913267, -1965059931, 1638569152}, 1432561273u, 70241103u, {1435297900, -660567636, -80166490, -2105379808, 1287935555, 126287333}, {-545517832, -1966664567, 1654002914}, 2706020359u, 3138004322u, 191188113u, {-1, 0}, 4228939946u, {-1, 0}, 168u, 171u, 817215364u, 1324081254u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1845500853, -1012454194, -505346575}, 3937922718u, 4225794220u, {-1789141098, 998535298, 119087944, 1299606768, -1645364220, 1741164402}, {-1561726911, 13785105, 836494041}, 4254885689u, 1578405636u, 830043966u, {-1, 0}, 3964249809u, {-1, 0}, 152u, 182u, 1726094360u, 2302729128u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-729299726, -1356083906, 117483896}, 1474014607u, 1864485882u, {-1651852683, -1840538121, -548098899, 316936301, -1915290823, 76529217}, {-1682236510, -517218459, -1037995322}, 1665227706u, 1324469121u, 2277234785u, {-1, 0}, 1783054714u, {-1, 0}, 142u, 102u, 4020651382u, 3323611314u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1854253492, -1378104883, 1218606140}, 3264942830u, 3088503597u, {739967124, -851610480, 373812647, -1784908898, 1712878409, 1717406033}, {965713834, -2060588937, 1010931878}, 3858677388u, 2009847035u, 2814572657u, {-1, 0}, 3780650743u, {-1, 0}, {order_queue_interrupt_units, 0}, {-1, 939528816}, 2, {order_queue_interrupt_defs, 0}, 1042621787u, 1u, 2216456119u, 2u, 1u, 2856349903u, 2u, {4, 4}, 39962u, 794926723u, {1, 1}, 11778u, 1439659425u, {1, 4}, 11393u, 3935066886u, {2, 4}, 926u, 3151708488u, {2, 3}, 49832u, 3374077146u, {2, 3}, 46236u, 1579858099u, 4812746u, 8437888u, 4812746u, 9233u, 4812746u, 33361u, 4812746u, 8413249u, 4812746u, 8442368u, 4812746u, 8437761u, 4812746u, 8409216u, 4812746u, 8398033u, {order_queue_interrupt_motion, 256}, {order_queue_interrupt_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_queue_interrupt_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_queue_interrupt_game, 0}, {order_queue_interrupt_kinds, 0}, {-1, 939642056}, 19, 0, 1, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OrderQueueInterruptChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OrderQueueInterruptChange order_queue_interrupt_changes[] = {
    {order_queue_interrupt_units, 196, 0x00},
    {order_queue_interrupt_units, 197, 0x00},
    {order_queue_interrupt_units, 199, 0x00},
    {order_queue_interrupt_orders, 228, 0x14},
    {order_queue_interrupt_orders, 229, 0x28},
    {order_queue_interrupt_orders, 230, 0x5f},
    {order_queue_interrupt_orders, 246, 0xf4},
    {order_queue_interrupt_orders, 247, 0x31},
    {order_queue_interrupt_orders, 248, 0x5f},
    {order_queue_interrupt_orders, 251, 0x00},
    {order_queue_interrupt_orders, 253, 0x00},
    {order_queue_interrupt_orders, 205, 0xc0},
    {order_queue_interrupt_orders, 216, 0x56},
    {order_queue_interrupt_orders, 217, 0x14},
    {order_queue_interrupt_orders, 357, 0x10},
    {order_queue_interrupt_orders, 359, 0x38},
    {order_queue_interrupt_orders, 444, 0xe4},
    {order_queue_interrupt_orders, 445, 0x13},
    {order_queue_interrupt_orders, 447, 0x38},
};
enum OrderQueueInterruptCalled : uint8_t { order_queue_interrupt_calls_alloc, order_queue_interrupt_calls_free, order_queue_interrupt_calls_signal, order_queue_interrupt_calls_drop, order_queue_interrupt_calls_choose, order_queue_interrupt_calls_weapon, order_queue_interrupt_calls_nearby, order_queue_interrupt_calls_circle, order_queue_interrupt_calls_ring, order_queue_interrupt_calls_rect, order_queue_interrupt_calls_replace, order_queue_interrupt_calls_piece, order_queue_interrupt_calls_handler, order_queue_interrupt_calls_release, order_queue_interrupt_calls_find, order_queue_interrupt_calls_start, order_queue_interrupt_calls_send, order_queue_interrupt_calls_activity_start, order_queue_interrupt_calls_activity_walk, order_queue_interrupt_calls_activity_send, order_queue_interrupt_calls_kind_name };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OrderQueueInterruptCall {
    OrderQueueInterruptCalled called{};
    uint8_t argument_count{};
    OrderQueueInterruptRef arguments[1]{};
    OrderQueueInterruptRef result{};
};
inline constexpr OrderQueueInterruptCall order_queue_interrupt_calls[] = {
    {order_queue_interrupt_calls_free, 1, {{order_queue_interrupt_orders, 228}}, {-1, 0}},
};
// End of reference cases kxjhstmvxw.
// clang-format on

// clang-format off
// Reference cases, generated: set zjgkqjskkk, 3 cases. Do not edit by hand.
enum OrderConstructBuffer : int8_t { order_construct_units, order_construct_orders, order_construct_game, order_construct_players, order_construct_defs, order_construct_kinds, order_construct_motion, order_construct_points, order_construct_goal_object, order_construct_goals, order_construct_scripts, order_construct_names, order_construct_choices };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OrderConstructRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OrderConstructCase {
    const char* name{};
    OrderConstructRef order{};
    uint32_t kind{};
    OrderConstructRef link{};
    OrderConstructRef position{};
    uint32_t count{};
    uint32_t extra{};
    uint32_t limit{};
    int32_t span0{};
    int32_t span1{};
    int32_t span2{};
    int32_t span3{};
    int32_t span4{};
    int32_t span5{};
    uint16_t units_u0_slot{};
    OrderConstructRef units_u0_motion{};
    OrderConstructRef units_u0_node{};
    OrderConstructRef units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    OrderConstructRef units_u0_def{};
    OrderConstructRef units_u0_seat{};
    OrderConstructRef units_u0_script{};
    OrderConstructRef units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    OrderConstructRef units_u1_motion{};
    OrderConstructRef units_u1_node{};
    OrderConstructRef units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    OrderConstructRef units_u1_def{};
    OrderConstructRef units_u1_seat{};
    OrderConstructRef units_u1_script{};
    OrderConstructRef units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    OrderConstructRef orders_o1_bound{};
    OrderConstructRef orders_o1_target{};
    OrderConstructRef orders_o1_link_next{};
    OrderConstructRef orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    OrderConstructRef orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    OrderConstructRef orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    OrderConstructRef orders_o2_bound{};
    OrderConstructRef orders_o2_target{};
    OrderConstructRef orders_o2_link_next{};
    OrderConstructRef orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    OrderConstructRef orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    OrderConstructRef orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    OrderConstructRef orders_o3_bound{};
    OrderConstructRef orders_o3_target{};
    OrderConstructRef orders_o3_link_next{};
    OrderConstructRef orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    OrderConstructRef orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    OrderConstructRef orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    OrderConstructRef orders_o4_bound{};
    OrderConstructRef orders_o4_target{};
    OrderConstructRef orders_o4_link_next{};
    OrderConstructRef orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    OrderConstructRef orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    OrderConstructRef orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    OrderConstructRef orders_o5_bound{};
    OrderConstructRef orders_o5_target{};
    OrderConstructRef orders_o5_link_next{};
    OrderConstructRef orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    OrderConstructRef orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    OrderConstructRef orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    OrderConstructRef orders_o6_bound{};
    OrderConstructRef orders_o6_target{};
    OrderConstructRef orders_o6_link_next{};
    OrderConstructRef orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    OrderConstructRef orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    OrderConstructRef orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    OrderConstructRef orders_o7_bound{};
    OrderConstructRef orders_o7_target{};
    OrderConstructRef orders_o7_link_next{};
    OrderConstructRef orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    OrderConstructRef orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    OrderConstructRef orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    OrderConstructRef orders_o8_bound{};
    OrderConstructRef orders_o8_target{};
    OrderConstructRef orders_o8_link_next{};
    OrderConstructRef orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    OrderConstructRef orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    OrderConstructRef orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    OrderConstructRef orders_o9_bound{};
    OrderConstructRef orders_o9_target{};
    OrderConstructRef orders_o9_link_next{};
    OrderConstructRef orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    OrderConstructRef orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    OrderConstructRef orders_o9_tail_b{};
    OrderConstructRef game_unit_begin{};
    OrderConstructRef game_unit_end{};
    int32_t game_def_count{};
    OrderConstructRef game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    OrderConstructRef motion_m0_object{};
    OrderConstructRef motion_m1_object{};
    OrderConstructRef motion_m0_goal{};
    OrderConstructRef motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    OrderConstructRef goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    OrderConstructRef game_pointer{};
    OrderConstructRef kind_table{};
    OrderConstructRef kind_table_end{};
    /// Index into order_construct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr OrderConstructCase order_construct_cases[] = {
    {"seed 8000024", {order_construct_orders, 342}, 2652795397u, {order_construct_units, 312}, {order_construct_points, 0}, 1918839489u, 2012178690u, 3273910469u, 1, 880109665, 863619430, 2, 2, 1404055447, 1u, {order_construct_motion, 0}, {-1, 0}, {-1, 0}, {-1003446345, 788831956, 655775707}, {order_construct_defs, 2028}, {order_construct_players, 0}, {order_construct_scripts, 0}, {-1, 0}, 93u, 241u, 1628409606u, 258u, {order_construct_motion, 64}, {-1, 0}, {-1, 0}, {442002877, -367587574, 1967068369}, {order_construct_defs, 676}, {order_construct_players, 256}, {order_construct_scripts, 8}, {-1, 0}, 230u, 241u, 2969650200u, 4u, 81u, 2840269005u, 2701146534u, {-1, 0}, {-1, 0}, {-1, 0}, {order_construct_orders, 114}, {33073004, 26630016, 24184218}, 3048614915u, 1996027672u, {1801691573, -168505857, -450338662, -833497881, 1835310753, 682163929}, {0, 817978643, 1996825826}, 8429792u, 2569834150u, 0u, {-1, 0}, 401674650u, {-1, 0}, 6u, 244u, 1865557992u, 1377907629u, {-1, 0}, {-1, 0}, {-1, 0}, {order_construct_orders, 228}, {18608877, 13285294, 32905688}, 1620447878u, 4195811141u, {-1707607302, -931561074, -246445846, 168546467, 1945017644, -1457329111}, {2, -1581920607, 341684401}, 193040u, 680517092u, 0u, {-1, 0}, 3042294749u, {-1, 0}, 196u, 33u, 2715724275u, 3908994019u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {685575138, -1115625102, -1250828923}, 1457940037u, 3758088466u, {1483452284, -1660744066, 1700442904, 1410136580, -1563431966, -1446837413}, {-56035729, -1362522883, 1973029270}, 2712841090u, 1821420931u, 1564398451u, {-1, 0}, 1833888699u, {-1, 0}, 71u, 242u, 1386448890u, 1774586964u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1579690446, 958844154, -142186394}, 1809584451u, 3614749337u, {1708258122, 749423702, -518752762, -1790657428, 1542364168, -2053840929}, {-745984536, 817793202, -725633882}, 1732760531u, 981619949u, 1944473762u, {-1, 0}, 2277230395u, {-1, 0}, 53u, 85u, 2968301697u, 4184669215u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1156922776, -1951282517, -293959431}, 1406869035u, 869442212u, {-1757135481, 242117213, -1483681233, 125367397, 662653823, 201933463}, {-1355962374, 1636804723, 78758995}, 3142382478u, 2191065872u, 4254146509u, {-1, 0}, 326291417u, {-1, 0}, 61u, 182u, 147628309u, 19374882u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1563470307, 1234260293, 344052665}, 4029316226u, 1224083647u, {-1244387921, 492470015, 36913181, 740980133, 826440106, -1332226895}, {171698065, -1342807467, 337806059}, 3414678100u, 694486130u, 3029012583u, {-1, 0}, 108330916u, {-1, 0}, 228u, 249u, 3096868501u, 3201915735u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {600686670, -481429460, -717056248}, 1943621625u, 518922154u, {2122126791, 1148645125, -1420396018, -421099355, -910927652, 391170283}, {-940026259, 1804045847, -756988523}, 2954923836u, 2569839679u, 3099795370u, {-1, 0}, 3186652177u, {-1, 0}, 168u, 219u, 833583467u, 248296298u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1936304006, -1262596746, -553202626}, 3600867518u, 2623535429u, {228226878, 751781504, 1207678319, 463467844, 1138228287, 911737079}, {-23494316, 417310637, 1768179384}, 3621124673u, 2065706991u, 2774786209u, {-1, 0}, 4152504154u, {-1, 0}, 174u, 211u, 1982344368u, 75282575u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-19974631, 428825087, -1532439481}, 2049769911u, 2573868026u, {-1733039888, 1344200422, -209110041, 1245938237, 2055461087, 849295987}, {1878467579, -91700769, -1260830650}, 115870702u, 4113353892u, 4223084024u, {-1, 0}, 4262290940u, {-1, 0}, {order_construct_units, 0}, {-1, 939528816}, 5, {order_construct_defs, 0}, 1777650333u, 1u, 3569793327u, 1u, 0u, 2755498334u, 1u, {1, 1}, 56849u, 3571257589u, {3, 2}, 35280u, 3359201312u, {1, 1}, 38939u, 1962576295u, {4, 4}, 54348u, 1638747058u, {4, 2}, 63256u, 2367134549u, {4, 2}, 48293u, 684621939u, 4812746u, 8561377u, 4812746u, 21184u, 4812746u, 53265u, 4812746u, 8397904u, 4812746u, 49664u, 4812746u, 38513u, 4812746u, 49281u, 4812746u, 8394384u, {order_construct_motion, 256}, {order_construct_motion, 320}, {-1, 0}, {-1, 0}, {1035738467, 2081713931, -816084527}, {0, 0, 0}, {0, 0, 0}, {order_construct_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_construct_game, 0}, {order_construct_kinds, 0}, {-1, 939642056}, 0, 97},
    {"seed 8000025", {order_construct_orders, 456}, 648787717u, {order_construct_units, 312}, {-1, 0}, 405573253u, 3060868379u, 3365110322u, 2, 1725119828, -2, 779998765, 1263074763, 2103125261, 1u, {order_construct_motion, 0}, {order_construct_orders, 114}, {-1, 0}, {531730040, -508710489, -1531562229}, {order_construct_defs, 2704}, {order_construct_players, 0}, {order_construct_scripts, 0}, {order_construct_orders, 246}, 213u, 45u, 4178003731u, 258u, {order_construct_motion, 64}, {-1, 0}, {-1, 0}, {505836263, -551181926, 164386353}, {order_construct_defs, 2704}, {order_construct_players, 256}, {order_construct_scripts, 8}, {order_construct_orders, 360}, 105u, 186u, 3104460210u, 3u, 246u, 2007410677u, 3360857465u, {order_construct_units, 0}, {order_construct_units, 312}, {-1, 0}, {order_construct_orders, 114}, {195127, 20684355, 6599637}, 150138122u, 4280513475u, {-1171245394, 542159708, -245489567, -1626258488, 1516967932, 705035638}, {3, -2029463491, 501870970}, 45745u, 2887028486u, 0u, {-1, 0}, 2206101116u, {-1, 0}, 1u, 111u, 1132139057u, 110180109u, {-1, 0}, {order_construct_units, 0}, {-1, 0}, {order_construct_orders, 228}, {29398571, 27024579, 28053385}, 1905518199u, 2801605625u, {-1245372872, -700403175, -1065504488, -1114649385, -961227395, -546294416}, {3, -1542514798, -1722554004}, 8417329u, 958814055u, 0u, {-1, 0}, 2324897474u, {-1, 0}, 0u, 122u, 1589969733u, 723394097u, {-1, 0}, {order_construct_units, 312}, {order_construct_orders, 132}, {order_construct_orders, 342}, {11205221, 18254661, 27180703}, 2875840729u, 2653203680u, {2091749052, 1647798305, 1767045304, -17198886, 1353999307, 1163974669}, {5, 1867789457, -787845582}, 25296u, 1391723429u, 0u, {-1, 0}, 2191103557u, {-1, 0}, 47u, 110u, 232692831u, 351763925u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1829130733, 1078471758, -34071698}, 740368548u, 243348350u, {892470825, -887847278, 589006161, 629153193, -527370029, 248907222}, {66649824, -1732579662, 1760906372}, 3989842678u, 4183640209u, 1504138870u, {-1, 0}, 3729799042u, {-1, 0}, 146u, 154u, 644401900u, 3651140534u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-70504318, -967474196, -1288755208}, 2916191760u, 510378809u, {-1483286561, -791927735, -589241589, -792884693, 1591967799, -229924891}, {-1218930434, 749097341, 934921497}, 3964055572u, 1925286902u, 877801225u, {-1, 0}, 1205194192u, {-1, 0}, 7u, 75u, 3738479187u, 943922204u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {601263740, -1321756304, 19838972}, 771415700u, 3005535616u, {453830666, 1202752140, -1966793092, 140236249, 788093321, -1127803187}, {-1647468158, 373512956, -562009550}, 2869836273u, 3929395913u, 1576502559u, {-1, 0}, 131220757u, {-1, 0}, 13u, 233u, 3748529509u, 3885496836u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {37337999, -1673501621, -1981756977}, 2348111299u, 149522885u, {66556045, -852539458, -1630912750, -64330938, -1206020217, 1464020177}, {1778098717, -1430678303, -1667570029}, 3377737815u, 2759854328u, 376708311u, {-1, 0}, 674787872u, {-1, 0}, 222u, 107u, 899982551u, 2264702280u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1075352670, 15949707, 188959562}, 661483967u, 2717939538u, {832980423, -624562104, -44791826, -662219142, 2068440222, -1130698477}, {-693649361, -85665602, 1603674279}, 3956482470u, 1930652917u, 3476403667u, {-1, 0}, 1215482772u, {-1, 0}, 148u, 41u, 204814621u, 3385810518u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1655989716, 802998451, 1872005398}, 678494189u, 3324363083u, {-1080076307, -113674532, 733034637, -1733081731, -208719085, -1471781563}, {-114290318, -1730432163, 951903397}, 556449937u, 1579376045u, 2269776806u, {-1, 0}, 32227225u, {-1, 0}, {order_construct_units, 0}, {-1, 939528816}, 0, {order_construct_defs, 0}, 1175579975u, 1u, 4179982019u, 3u, 1u, 88276701u, 1u, {2, 2}, 43144u, 162988465u, {1, 2}, 38415u, 846078128u, {3, 4}, 55021u, 602482203u, {4, 3}, 63706u, 1371145094u, {3, 3}, 19135u, 4053424975u, {2, 1}, 4598u, 1180851827u, 4812746u, 8720u, 4812746u, 8549505u, 4812746u, 8389264u, 4812746u, 38065u, 4812746u, 8426209u, 4812746u, 8388801u, 4812746u, 8439393u, 4812746u, 8393233u, {order_construct_motion, 256}, {order_construct_motion, 320}, {-1, 0}, {-1, 0}, {1833390458, 1784810254, 1266159471}, {0, 0, 0}, {0, 0, 0}, {order_construct_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_construct_game, 0}, {order_construct_kinds, 0}, {-1, 939642056}, 97, 91},
    {"seed 8000029", {order_construct_orders, 570}, 2899385859u, {order_construct_units, 0}, {-1, 0}, 852208119u, 3109563309u, 966222555u, 2012153796, 371497794, -1, -771425594, 0, -2, 257u, {-1, 0}, {-1, 0}, {order_construct_orders, 114}, {-1397715219, 281246523, -1960789559}, {order_construct_defs, 676}, {order_construct_players, 0}, {order_construct_scripts, 0}, {-1, 0}, 176u, 143u, 2013669490u, 2u, {-1, 0}, {-1, 0}, {-1, 0}, {-1206538591, -1242529695, 442671487}, {order_construct_defs, 2028}, {order_construct_players, 256}, {order_construct_scripts, 8}, {order_construct_orders, 474}, 249u, 15u, 3641085731u, 3u, 13u, 1496008501u, 142231025u, {order_construct_units, 0}, {-1, 0}, {-1, 0}, {order_construct_orders, 114}, {11313090, -1242116161, 12247578}, 2519640662u, 804075364u, {-1455452316, 1119306413, -155956132, -1732146269, -1627238311, 1948926333}, {3, 731412139, -1930590803}, 148129u, 3248583798u, 0u, {-1, 0}, 181911489u, {-1, 0}, 1u, 159u, 3948741832u, 860374056u, {-1, 0}, {-1, 0}, {-1, 0}, {order_construct_orders, 228}, {31361785, 14427980, 13540508}, 1568055730u, 2706638674u, {376743469, -728127019, -708028028, -2124273222, 1324644752, -117098733}, {0, 1561482858, -331567835}, 8389825u, 3733024287u, 0u, {-1, 0}, 2602303614u, {-1, 0}, 0u, 110u, 2689819784u, 1418338187u, {-1, 0}, {-1, 0}, {-1, 0}, {order_construct_orders, 342}, {20761884, 29942753, 2957764}, 2554713470u, 2141881707u, {-805720088, -1164013654, 102021631, -1270268886, -364213172, -1012308979}, {5, -1759986675, -1816996767}, 8422960u, 1633537044u, 0u, {-1, 0}, 3275435803u, {-1, 0}, 4u, 3u, 3188978809u, 3540152981u, {-1, 0}, {order_construct_units, 312}, {-1, 0}, {order_construct_orders, 456}, {6162150, 15200692, 4029660}, 1942773431u, 4215444986u, {-1773297276, 1843079162, 765988456, -1597631718, 906570568, 2137292280}, {1, 922118907, -1903717681}, 53408u, 956755509u, 0u, {-1, 0}, 2093463285u, {-1, 0}, 45u, 142u, 893052365u, 1508724876u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1939241166, 763148245, -884012842}, 1626235516u, 949432748u, {184090973, 1887711924, 747369085, 172693759, 1137526517, -1990066948}, {1765464035, 1259564544, -54734775}, 2953683315u, 2153492258u, 1112353373u, {-1, 0}, 131711518u, {-1, 0}, 179u, 36u, 1673239162u, 242127360u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1508998903, -1277486624, -871808013}, 1788700872u, 923101770u, {-742356244, -1859117086, -884029948, 1648867235, 46146234, -730112047}, {1336222257, -1752330304, -389676102}, 1050389410u, 907412725u, 663955857u, {-1, 0}, 377762017u, {-1, 0}, 13u, 148u, 2035938477u, 3192036907u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1568052712, 1991349165, -599381969}, 825972046u, 700819559u, {99206755, -1718442287, 1683287765, -934776750, 235420947, 1021403398}, {150242726, -1874773690, 1516108978}, 1555170487u, 2562309637u, 1079017113u, {-1, 0}, 3219935832u, {-1, 0}, 235u, 146u, 2358989459u, 1071742743u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {275871190, -406913837, 1018468577}, 1521813909u, 2340249238u, {895375073, 264449312, 646191731, 479148630, -2089455308, -2026957763}, {-793224247, -1545350391, -372152632}, 1678282188u, 3281507732u, 495741382u, {-1, 0}, 2250822172u, {-1, 0}, 9u, 189u, 2638422697u, 3688479330u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {2116290856, 523215784, -2147477851}, 3628731951u, 2826698728u, {659820875, 182017365, 252596332, 1702227789, -887602333, -1375987207}, {-156828264, 195611474, 1251132499}, 1359808191u, 3397997586u, 3781682935u, {-1, 0}, 2862091595u, {-1, 0}, {order_construct_units, 0}, {-1, 939528816}, 6, {order_construct_defs, 0}, 1207521278u, 1u, 2434423906u, 2u, 1u, 3431847396u, 2u, {2, 3}, 58717u, 2954670460u, {4, 4}, 35751u, 910554588u, {1, 2}, 58002u, 1647193671u, {3, 4}, 12500u, 3542620507u, {4, 2}, 33934u, 1842551985u, {2, 1}, 35402u, 3153725623u, 4812746u, 8433760u, 4812746u, 45744u, 4812746u, 32785u, 4812746u, 8443521u, 4812746u, 42624u, 4812746u, 8406033u, 4812746u, 5137u, 4812746u, 8406160u, {order_construct_motion, 256}, {order_construct_motion, 320}, {-1, 0}, {-1, 0}, {-1113267627, 472123106, 66657118}, {0, 0, 0}, {0, 0, 0}, {order_construct_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_construct_game, 0}, {order_construct_kinds, 0}, {-1, 939642056}, 188, 91},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OrderConstructChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OrderConstructChange order_construct_changes[] = {
    {order_construct_units, 508, 0x68},
    {order_construct_units, 509, 0x14},
    {order_construct_units, 511, 0x38},
    {order_construct_orders, 342, 0x14},
    {order_construct_orders, 343, 0x28},
    {order_construct_orders, 344, 0x5f},
    {order_construct_orders, 346, 0x05},
    {order_construct_orders, 347, 0x00},
    {order_construct_orders, 348, 0x00},
    {order_construct_orders, 349, 0x00},
    {order_construct_orders, 350, 0x00},
    {order_construct_orders, 351, 0x00},
    {order_construct_orders, 352, 0xff},
    {order_construct_orders, 353, 0xff},
    {order_construct_orders, 354, 0xff},
    {order_construct_orders, 355, 0xff},
    {order_construct_orders, 360, 0xf4},
    {order_construct_orders, 361, 0x31},
    {order_construct_orders, 362, 0x5f},
    {order_construct_orders, 364, 0x38},
    {order_construct_orders, 365, 0x11},
    {order_construct_orders, 367, 0x38},
    {order_construct_orders, 372, 0x56},
    {order_construct_orders, 373, 0x14},
    {order_construct_orders, 375, 0x38},
    {order_construct_orders, 376, 0x63},
    {order_construct_orders, 377, 0x1d},
    {order_construct_orders, 378, 0xbc},
    {order_construct_orders, 379, 0x3d},
    {order_construct_orders, 380, 0x0b},
    {order_construct_orders, 381, 0x6f},
    {order_construct_orders, 382, 0x14},
    {order_construct_orders, 383, 0x7c},
    {order_construct_orders, 384, 0xd1},
    {order_construct_orders, 385, 0x89},
    {order_construct_orders, 386, 0x5b},
    {order_construct_orders, 387, 0xcf},
    {order_construct_orders, 388, 0x00},
    {order_construct_orders, 389, 0x00},
    {order_construct_orders, 390, 0x00},
    {order_construct_orders, 391, 0x00},
    {order_construct_orders, 392, 0x00},
    {order_construct_orders, 393, 0x00},
    {order_construct_orders, 394, 0x00},
    {order_construct_orders, 395, 0x00},
    {order_construct_orders, 396, 0x01},
    {order_construct_orders, 397, 0x00},
    {order_construct_orders, 398, 0x00},
    {order_construct_orders, 399, 0x00},
    {order_construct_orders, 400, 0x61},
    {order_construct_orders, 401, 0x68},
    {order_construct_orders, 402, 0x75},
    {order_construct_orders, 403, 0x34},
    {order_construct_orders, 404, 0x66},
    {order_construct_orders, 405, 0xc9},
    {order_construct_orders, 406, 0x79},
    {order_construct_orders, 407, 0x33},
    {order_construct_orders, 408, 0x02},
    {order_construct_orders, 409, 0x00},
    {order_construct_orders, 410, 0x00},
    {order_construct_orders, 411, 0x00},
    {order_construct_orders, 412, 0x02},
    {order_construct_orders, 413, 0x00},
    {order_construct_orders, 414, 0x00},
    {order_construct_orders, 415, 0x00},
    {order_construct_orders, 416, 0x97},
    {order_construct_orders, 417, 0x2f},
    {order_construct_orders, 418, 0xb0},
    {order_construct_orders, 419, 0x53},
    {order_construct_orders, 420, 0xc1},
    {order_construct_orders, 421, 0x2a},
    {order_construct_orders, 422, 0x5f},
    {order_construct_orders, 423, 0x72},
    {order_construct_orders, 424, 0x02},
    {order_construct_orders, 425, 0x69},
    {order_construct_orders, 426, 0xef},
    {order_construct_orders, 427, 0x77},
    {order_construct_orders, 428, 0xc5},
    {order_construct_orders, 429, 0xe8},
    {order_construct_orders, 430, 0x23},
    {order_construct_orders, 431, 0xc3},
    {order_construct_orders, 432, 0x71},
    {order_construct_orders, 433, 0x96},
    {order_construct_orders, 434, 0x00},
    {order_construct_orders, 435, 0x00},
    {order_construct_orders, 436, 0x9d},
    {order_construct_orders, 437, 0xca},
    {order_construct_orders, 438, 0xf4},
    {order_construct_orders, 439, 0x69},
    {order_construct_orders, 440, 0x00},
    {order_construct_orders, 441, 0x00},
    {order_construct_orders, 442, 0x00},
    {order_construct_orders, 443, 0x00},
    {order_construct_orders, 448, 0x00},
    {order_construct_orders, 449, 0x00},
    {order_construct_orders, 450, 0x00},
    {order_construct_orders, 451, 0x00},
    {order_construct_orders, 456, 0x14},
    {order_construct_orders, 457, 0x28},
    {order_construct_orders, 458, 0x5f},
    {order_construct_orders, 460, 0x05},
    {order_construct_orders, 461, 0x00},
    {order_construct_orders, 462, 0x00},
    {order_construct_orders, 463, 0x00},
    {order_construct_orders, 464, 0x00},
    {order_construct_orders, 465, 0x00},
    {order_construct_orders, 466, 0xff},
    {order_construct_orders, 467, 0xff},
    {order_construct_orders, 468, 0xff},
    {order_construct_orders, 469, 0xff},
    {order_construct_orders, 474, 0xf4},
    {order_construct_orders, 475, 0x31},
    {order_construct_orders, 476, 0x5f},
    {order_construct_orders, 486, 0xc8},
    {order_construct_orders, 487, 0x14},
    {order_construct_orders, 489, 0x38},
    {order_construct_orders, 490, 0x00},
    {order_construct_orders, 491, 0x00},
    {order_construct_orders, 492, 0x00},
    {order_construct_orders, 493, 0x00},
    {order_construct_orders, 494, 0x00},
    {order_construct_orders, 495, 0x00},
    {order_construct_orders, 496, 0x00},
    {order_construct_orders, 497, 0x00},
    {order_construct_orders, 498, 0x00},
    {order_construct_orders, 499, 0x00},
    {order_construct_orders, 500, 0x00},
    {order_construct_orders, 501, 0x00},
    {order_construct_orders, 502, 0x00},
    {order_construct_orders, 503, 0x00},
    {order_construct_orders, 504, 0x00},
    {order_construct_orders, 505, 0x00},
    {order_construct_orders, 506, 0x00},
    {order_construct_orders, 507, 0x00},
    {order_construct_orders, 508, 0x00},
    {order_construct_orders, 509, 0x00},
    {order_construct_orders, 510, 0x02},
    {order_construct_orders, 511, 0x00},
    {order_construct_orders, 512, 0x00},
    {order_construct_orders, 513, 0x00},
    {order_construct_orders, 514, 0x54},
    {order_construct_orders, 515, 0x3d},
    {order_construct_orders, 516, 0xd3},
    {order_construct_orders, 517, 0x66},
    {order_construct_orders, 518, 0xfe},
    {order_construct_orders, 519, 0xff},
    {order_construct_orders, 520, 0xff},
    {order_construct_orders, 521, 0xff},
    {order_construct_orders, 522, 0x2d},
    {order_construct_orders, 523, 0xd6},
    {order_construct_orders, 524, 0x7d},
    {order_construct_orders, 525, 0x2e},
    {order_construct_orders, 526, 0xcb},
    {order_construct_orders, 527, 0xfd},
    {order_construct_orders, 528, 0x48},
    {order_construct_orders, 529, 0x4b},
    {order_construct_orders, 530, 0x0d},
    {order_construct_orders, 531, 0x25},
    {order_construct_orders, 532, 0x5b},
    {order_construct_orders, 533, 0x7d},
    {order_construct_orders, 534, 0x85},
    {order_construct_orders, 535, 0x8e},
    {order_construct_orders, 536, 0x2c},
    {order_construct_orders, 537, 0x18},
    {order_construct_orders, 538, 0x1b},
    {order_construct_orders, 539, 0x25},
    {order_construct_orders, 540, 0x71},
    {order_construct_orders, 541, 0xb6},
    {order_construct_orders, 542, 0x32},
    {order_construct_orders, 543, 0x82},
    {order_construct_orders, 544, 0x93},
    {order_construct_orders, 545, 0xc8},
    {order_construct_orders, 546, 0xc1},
    {order_construct_orders, 547, 0x00},
    {order_construct_orders, 548, 0x80},
    {order_construct_orders, 549, 0x00},
    {order_construct_orders, 550, 0x47},
    {order_construct_orders, 551, 0xed},
    {order_construct_orders, 552, 0x11},
    {order_construct_orders, 553, 0x46},
    {order_construct_orders, 554, 0x00},
    {order_construct_orders, 555, 0x00},
    {order_construct_orders, 556, 0x00},
    {order_construct_orders, 557, 0x00},
    {order_construct_orders, 562, 0x00},
    {order_construct_orders, 563, 0x00},
    {order_construct_orders, 564, 0x00},
    {order_construct_orders, 565, 0x00},
    {order_construct_orders, 570, 0x14},
    {order_construct_orders, 571, 0x28},
    {order_construct_orders, 572, 0x5f},
    {order_construct_orders, 574, 0x03},
    {order_construct_orders, 575, 0x00},
    {order_construct_orders, 576, 0x00},
    {order_construct_orders, 577, 0x00},
    {order_construct_orders, 578, 0x00},
    {order_construct_orders, 579, 0x00},
    {order_construct_orders, 580, 0xff},
    {order_construct_orders, 581, 0xff},
    {order_construct_orders, 582, 0xff},
    {order_construct_orders, 583, 0xff},
    {order_construct_orders, 588, 0xf4},
    {order_construct_orders, 589, 0x31},
    {order_construct_orders, 590, 0x5f},
    {order_construct_orders, 600, 0x3a},
    {order_construct_orders, 601, 0x15},
    {order_construct_orders, 603, 0x38},
    {order_construct_orders, 604, 0x00},
    {order_construct_orders, 605, 0x00},
    {order_construct_orders, 606, 0x00},
    {order_construct_orders, 607, 0x00},
    {order_construct_orders, 608, 0x00},
    {order_construct_orders, 609, 0x00},
    {order_construct_orders, 610, 0x00},
    {order_construct_orders, 611, 0x00},
    {order_construct_orders, 612, 0x00},
    {order_construct_orders, 613, 0x00},
    {order_construct_orders, 614, 0x00},
    {order_construct_orders, 615, 0x00},
    {order_construct_orders, 616, 0x00},
    {order_construct_orders, 617, 0x00},
    {order_construct_orders, 618, 0x00},
    {order_construct_orders, 619, 0x00},
    {order_construct_orders, 620, 0x00},
    {order_construct_orders, 621, 0x00},
    {order_construct_orders, 622, 0x00},
    {order_construct_orders, 623, 0x00},
    {order_construct_orders, 624, 0xc6},
    {order_construct_orders, 625, 0xfa},
    {order_construct_orders, 626, 0x04},
    {order_construct_orders, 627, 0xd2},
    {order_construct_orders, 628, 0x42},
    {order_construct_orders, 629, 0x9b},
    {order_construct_orders, 630, 0x24},
    {order_construct_orders, 631, 0x16},
    {order_construct_orders, 632, 0xfe},
    {order_construct_orders, 633, 0xff},
    {order_construct_orders, 634, 0xff},
    {order_construct_orders, 635, 0xff},
    {order_construct_orders, 636, 0xc4},
    {order_construct_orders, 637, 0x07},
    {order_construct_orders, 638, 0xef},
    {order_construct_orders, 639, 0x77},
    {order_construct_orders, 640, 0x00},
    {order_construct_orders, 641, 0x00},
    {order_construct_orders, 642, 0x00},
    {order_construct_orders, 643, 0x00},
    {order_construct_orders, 644, 0xff},
    {order_construct_orders, 645, 0xff},
    {order_construct_orders, 646, 0xff},
    {order_construct_orders, 647, 0xff},
    {order_construct_orders, 648, 0xf7},
    {order_construct_orders, 649, 0xa9},
    {order_construct_orders, 650, 0xcb},
    {order_construct_orders, 651, 0x32},
    {order_construct_orders, 652, 0xad},
    {order_construct_orders, 653, 0x2b},
    {order_construct_orders, 654, 0x58},
    {order_construct_orders, 655, 0xb9},
    {order_construct_orders, 656, 0xdb},
    {order_construct_orders, 657, 0x62},
    {order_construct_orders, 658, 0x97},
    {order_construct_orders, 659, 0x39},
    {order_construct_orders, 660, 0x81},
    {order_construct_orders, 661, 0xd0},
    {order_construct_orders, 662, 0x80},
    {order_construct_orders, 663, 0x00},
    {order_construct_orders, 664, 0xfe},
    {order_construct_orders, 665, 0x4f},
    {order_construct_orders, 666, 0xf9},
    {order_construct_orders, 667, 0x47},
    {order_construct_orders, 668, 0x00},
    {order_construct_orders, 669, 0x00},
    {order_construct_orders, 670, 0x00},
    {order_construct_orders, 671, 0x00},
    {order_construct_orders, 676, 0x00},
    {order_construct_orders, 677, 0x00},
    {order_construct_orders, 678, 0x00},
    {order_construct_orders, 679, 0x00},
};
// End of reference cases zjgkqjskkk.
// clang-format on

// clang-format off
// Reference cases, generated: set yxzrkgjzgz, 6 cases. Do not edit by hand.
enum OrderEnsureParkedBuffer : int8_t { order_ensure_parked_units, order_ensure_parked_orders, order_ensure_parked_game, order_ensure_parked_players, order_ensure_parked_defs, order_ensure_parked_kinds, order_ensure_parked_motion, order_ensure_parked_points, order_ensure_parked_goal_object, order_ensure_parked_goals, order_ensure_parked_scripts, order_ensure_parked_names, order_ensure_parked_choices };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OrderEnsureParkedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OrderEnsureParkedCase {
    const char* name{};
    OrderEnsureParkedRef unit{};
    OrderEnsureParkedRef order{};
    uint16_t units_u0_slot{};
    OrderEnsureParkedRef units_u0_motion{};
    OrderEnsureParkedRef units_u0_node{};
    OrderEnsureParkedRef units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    OrderEnsureParkedRef units_u0_def{};
    OrderEnsureParkedRef units_u0_seat{};
    OrderEnsureParkedRef units_u0_script{};
    OrderEnsureParkedRef units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    OrderEnsureParkedRef units_u1_motion{};
    OrderEnsureParkedRef units_u1_node{};
    OrderEnsureParkedRef units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    OrderEnsureParkedRef units_u1_def{};
    OrderEnsureParkedRef units_u1_seat{};
    OrderEnsureParkedRef units_u1_script{};
    OrderEnsureParkedRef units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    OrderEnsureParkedRef orders_o1_bound{};
    OrderEnsureParkedRef orders_o1_target{};
    OrderEnsureParkedRef orders_o1_link_next{};
    OrderEnsureParkedRef orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    OrderEnsureParkedRef orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    OrderEnsureParkedRef orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    OrderEnsureParkedRef orders_o2_bound{};
    OrderEnsureParkedRef orders_o2_target{};
    OrderEnsureParkedRef orders_o2_link_next{};
    OrderEnsureParkedRef orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    OrderEnsureParkedRef orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    OrderEnsureParkedRef orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    OrderEnsureParkedRef orders_o3_bound{};
    OrderEnsureParkedRef orders_o3_target{};
    OrderEnsureParkedRef orders_o3_link_next{};
    OrderEnsureParkedRef orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    OrderEnsureParkedRef orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    OrderEnsureParkedRef orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    OrderEnsureParkedRef orders_o4_bound{};
    OrderEnsureParkedRef orders_o4_target{};
    OrderEnsureParkedRef orders_o4_link_next{};
    OrderEnsureParkedRef orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    OrderEnsureParkedRef orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    OrderEnsureParkedRef orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    OrderEnsureParkedRef orders_o5_bound{};
    OrderEnsureParkedRef orders_o5_target{};
    OrderEnsureParkedRef orders_o5_link_next{};
    OrderEnsureParkedRef orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    OrderEnsureParkedRef orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    OrderEnsureParkedRef orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    OrderEnsureParkedRef orders_o6_bound{};
    OrderEnsureParkedRef orders_o6_target{};
    OrderEnsureParkedRef orders_o6_link_next{};
    OrderEnsureParkedRef orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    OrderEnsureParkedRef orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    OrderEnsureParkedRef orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    OrderEnsureParkedRef orders_o7_bound{};
    OrderEnsureParkedRef orders_o7_target{};
    OrderEnsureParkedRef orders_o7_link_next{};
    OrderEnsureParkedRef orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    OrderEnsureParkedRef orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    OrderEnsureParkedRef orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    OrderEnsureParkedRef orders_o8_bound{};
    OrderEnsureParkedRef orders_o8_target{};
    OrderEnsureParkedRef orders_o8_link_next{};
    OrderEnsureParkedRef orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    OrderEnsureParkedRef orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    OrderEnsureParkedRef orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    OrderEnsureParkedRef orders_o9_bound{};
    OrderEnsureParkedRef orders_o9_target{};
    OrderEnsureParkedRef orders_o9_link_next{};
    OrderEnsureParkedRef orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    OrderEnsureParkedRef orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    OrderEnsureParkedRef orders_o9_tail_b{};
    OrderEnsureParkedRef game_unit_begin{};
    OrderEnsureParkedRef game_unit_end{};
    int32_t game_def_count{};
    OrderEnsureParkedRef game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    OrderEnsureParkedRef motion_m0_object{};
    OrderEnsureParkedRef motion_m1_object{};
    OrderEnsureParkedRef motion_m0_goal{};
    OrderEnsureParkedRef motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    OrderEnsureParkedRef goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    OrderEnsureParkedRef game_pointer{};
    OrderEnsureParkedRef kind_table{};
    OrderEnsureParkedRef kind_table_end{};
    /// Index into order_ensure_parked_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into order_ensure_parked_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OrderEnsureParkedCase order_ensure_parked_cases[] = {
    {"seed 9000027", {order_ensure_parked_units, 0}, {order_ensure_parked_orders, 342}, 1u, {order_ensure_parked_motion, 0}, {order_ensure_parked_orders, 228}, {order_ensure_parked_orders, 114}, {1292852509, 1933141803, -1537658779}, {order_ensure_parked_defs, 676}, {order_ensure_parked_players, 0}, {order_ensure_parked_scripts, 0}, {order_ensure_parked_orders, 588}, 24u, 5u, 2969736414u, 2u, {order_ensure_parked_motion, 64}, {-1, 0}, {-1, 0}, {1258515711, -183539311, 529921135}, {order_ensure_parked_defs, 676}, {order_ensure_parked_players, 256}, {order_ensure_parked_scripts, 8}, {-1, 0}, 96u, 193u, 1343054267u, 5u, 73u, 3579247573u, 1336919777u, {order_ensure_parked_units, 0}, {-1, 0}, {-1, 0}, {order_ensure_parked_orders, 114}, {-1574957985, 9267834, 5737683}, 1792558021u, 918192181u, {-1321304565, -1592061964, -598204602, 698786654, 1148103352, -1241143644}, {4, -2068195950, 2138216567}, 8562273u, 238958565u, 0u, {-1, 0}, 3499918084u, {-1, 0}, 6u, 240u, 193415713u, 3131585282u, {order_ensure_parked_units, 0}, {-1, 0}, {-1, 0}, {order_ensure_parked_orders, 228}, {28138903, -763084857, 13634937}, 3183336598u, 3284987809u, {-1725630691, -13776066, -1894831237, 644855595, -1042459986, 446450218}, {4, 1034028302, -579040657}, 49809u, 1797092908u, 0u, {order_ensure_parked_orders, 456}, 2127170752u, {-1, 0}, 3u, 158u, 2036665065u, 3745044503u, {-1, 0}, {-1, 0}, {-1, 0}, {order_ensure_parked_orders, 342}, {6415540, 26535531, 3859150}, 2373041575u, 3798276197u, {1817871089, -1131208045, -1058738029, -2145303832, -1476473834, -1308994008}, {5, 963250959, 2037462602}, 8413776u, 1187922629u, 0u, {-1, 0}, 1547834446u, {-1, 0}, 5u, 203u, 3304367064u, 1098299453u, {order_ensure_parked_units, 0}, {-1, 0}, {-1, 0}, {order_ensure_parked_orders, 456}, {19435762, 24304359, 4024491}, 136550879u, 403754547u, {990082520, -491536508, 1026412933, 1690006379, 1343542784, -1874665942}, {3, -543190983, -1634961323}, 49744u, 1161046084u, 0u, {-1, 0}, 3349529370u, {-1, 0}, 7u, 46u, 521451132u, 2998214833u, {-1, 0}, {order_ensure_parked_units, 0}, {-1, 0}, {order_ensure_parked_orders, 570}, {200805919, 22863701, 2779452}, 2685509290u, 3948314184u, {-1217205017, -1222554736, 1412666265, -296437863, 1817367178, -160253717}, {4, -1069508498, -1159001912}, 8438289u, 1788245181u, 0u, {-1, 0}, 607211805u, {-1, 0}, 155u, 116u, 1904174148u, 587398495u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-376618389, 2042647531, 68963477}, 1012654098u, 1265207294u, {156843157, -138742288, -1987014862, -1767448023, 379522136, 362450322}, {-1053483194, 962603816, -1130131350}, 460869789u, 1008008488u, 3582210800u, {-1, 0}, 681146557u, {-1, 0}, 58u, 51u, 2022491156u, 3788027507u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {399709168, -1073213978, -148829508}, 413847911u, 306451620u, {-1966389940, -1372308515, 12476474, 1536264870, 845842244, 851768997}, {772805901, -1165637131, 1960209704}, 2534736817u, 3674486784u, 3699824194u, {-1, 0}, 3483122117u, {-1, 0}, 119u, 185u, 950479299u, 1853605516u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1008470279, 447579271, -308608327}, 876670911u, 525629412u, {-1530963664, -1128881796, 2075898672, -1234498018, 582753418, -2071162980}, {-1163943613, -1739905768, 1642280684}, 3773307667u, 2462797846u, 3790889522u, {-1, 0}, 3689974155u, {-1, 0}, 139u, 139u, 1184847536u, 627642900u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-497442399, 466663543, -1760191208}, 2993121059u, 2397447202u, {103441267, 46197873, -157894378, 389632076, -1691806636, -1915037659}, {219970058, -906879068, -891449785}, 431958637u, 1655469716u, 1672385995u, {-1, 0}, 2481063232u, {-1, 0}, {order_ensure_parked_units, 0}, {-1, 939528816}, 2, {order_ensure_parked_defs, 0}, 975480373u, 1u, 105238773u, 1u, 1u, 2950565967u, 2u, {2, 4}, 5923u, 3610186276u, {3, 1}, 20500u, 2097032506u, {4, 3}, 41054u, 1220572909u, {4, 2}, 57666u, 940701586u, {3, 1}, 8101u, 2599044201u, {3, 3}, 10788u, 2162920301u, 4812746u, 139280u, 4812746u, 8541185u, 4812746u, 8388753u, 4812746u, 49297u, 4812746u, 58880u, 4812746u, 8447729u, 4812746u, 8450688u, 4812746u, 165377u, {order_ensure_parked_motion, 256}, {order_ensure_parked_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_ensure_parked_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_ensure_parked_game, 0}, {order_ensure_parked_kinds, 0}, {-1, 939642056}, 0, 0, 0, 0},
    {"seed 9000028", {order_ensure_parked_units, 0}, {order_ensure_parked_orders, 114}, 1u, {order_ensure_parked_motion, 0}, {-1, 0}, {order_ensure_parked_orders, 114}, {716072019, 581607265, 1503035266}, {order_ensure_parked_defs, 3380}, {order_ensure_parked_players, 0}, {order_ensure_parked_scripts, 0}, {order_ensure_parked_orders, 132}, 12u, 21u, 822939639u, 258u, {-1, 0}, {-1, 0}, {-1, 0}, {-1405138237, -377092496, 4868180}, {order_ensure_parked_defs, 0}, {order_ensure_parked_players, 256}, {order_ensure_parked_scripts, 8}, {-1, 0}, 217u, 210u, 420005362u, 6u, 228u, 2037147084u, 1332116454u, {order_ensure_parked_units, 0}, {order_ensure_parked_units, 0}, {-1, 0}, {order_ensure_parked_orders, 114}, {1307858, 22964272, 13128599}, 36061290u, 2403846815u, {-1265229003, 1860686573, 66924208, 1665452293, -1226403113, -214675031}, {1, -1055610435, -800631252}, 8562369u, 2971099465u, 0u, {-1, 0}, 4210267414u, {-1, 0}, 4u, 193u, 983064236u, 419251976u, {-1, 0}, {-1, 0}, {-1, 0}, {order_ensure_parked_orders, 228}, {22677794, 15715396, 19011257}, 3425830803u, 348397459u, {1911600392, -1923001696, 1100293754, 1310232119, -1542030632, 48537790}, {5, -592660066, 947181169}, 8405664u, 2446094484u, 0u, {-1, 0}, 3825274907u, {-1, 0}, 159u, 176u, 1447127956u, 491329453u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-936794605, 1637659814, 369748834}, 1204970704u, 1648644084u, {-1662124279, 1117069167, -831949389, -80486820, -1610884576, 1934272415}, {-795616221, -907354968, -577951881}, 1427931910u, 1794643640u, 1842050895u, {-1, 0}, 1735413022u, {-1, 0}, 151u, 12u, 4094380951u, 843399243u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-742276915, -1864716031, 430226940}, 1299457233u, 4095894758u, {-1352536167, -1061004080, -530893060, 1444561534, -723245100, 1406104763}, {374409463, -558786224, 1592138813}, 828351277u, 1651922864u, 3095428592u, {-1, 0}, 1358621583u, {-1, 0}, 10u, 223u, 732010990u, 186048928u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {863226897, 348709961, 7982409}, 63882625u, 3031404542u, {-279066730, -1572166559, 773398338, -1277530374, 1051684600, -1116672192}, {-1282449780, 1400940227, -1404811121}, 2414018181u, 3597985052u, 272584343u, {-1, 0}, 3294076481u, {-1, 0}, 78u, 223u, 3818580715u, 1715299464u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1624491490, 361837321, 1307661521}, 2315496420u, 278257467u, {-986727742, 2089524441, -318254735, -233396667, -48451478, 153713058}, {-440893652, -1578317246, 741757968}, 808504842u, 398640306u, 2780872728u, {-1, 0}, 95437273u, {-1, 0}, 156u, 102u, 1269227384u, 2575006940u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {720400940, -1307971914, 1949450873}, 3016946855u, 1166680708u, {982445897, 193995706, -217322135, 1517800826, -658289066, -1875702638}, {-980960254, 1929069857, 1370646990}, 2382321387u, 2204281402u, 311796776u, {-1, 0}, 1678644000u, {-1, 0}, 181u, 239u, 3914914740u, 3085596355u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-545316582, 1356065332, -1623530690}, 2834632848u, 1443211651u, {-2055029959, -1906590933, -555069132, 224391442, -1664819924, -347435748}, {-406626968, 28143807, 1491217186}, 2907363777u, 941809144u, 270559990u, {-1, 0}, 2997497193u, {-1, 0}, 170u, 100u, 3156980963u, 2621540024u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1045221011, 1413568220, -1379411023}, 2156645833u, 3747658576u, {-917424651, 303276610, -1390281585, -994382025, -1294716743, -1398648360}, {901607444, -330824533, 2004830821}, 1481050876u, 2583828592u, 4169329206u, {-1, 0}, 491479636u, {-1, 0}, {order_ensure_parked_units, 0}, {-1, 939528816}, 0, {order_ensure_parked_defs, 0}, 2558103495u, 1u, 1022895902u, 1u, 1u, 3621569953u, 0u, {3, 3}, 27964u, 2725281973u, {2, 1}, 27682u, 3158709382u, {3, 4}, 10949u, 4245772008u, {2, 4}, 53512u, 3700767781u, {4, 2}, 26603u, 2501950098u, {2, 2}, 3546u, 699657792u, 4812746u, 8446193u, 4812746u, 8208u, 4812746u, 8397841u, 4812746u, 37457u, 4812746u, 34016u, 4812746u, 8430113u, 4812746u, 8434688u, 4812746u, 8438432u, {order_ensure_parked_motion, 256}, {order_ensure_parked_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_ensure_parked_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_ensure_parked_game, 0}, {order_ensure_parked_kinds, 0}, {-1, 939642056}, 0, 97, 0, 1},
    {"seed 9000029", {order_ensure_parked_units, 0}, {order_ensure_parked_orders, 114}, 1u, {order_ensure_parked_motion, 0}, {order_ensure_parked_orders, 114}, {-1, 0}, {372854782, -954952771, -117426036}, {order_ensure_parked_defs, 2704}, {order_ensure_parked_players, 0}, {order_ensure_parked_scripts, 0}, {-1, 0}, 155u, 141u, 420446781u, 258u, {order_ensure_parked_motion, 64}, {-1, 0}, {-1, 0}, {757132165, 978986509, -1377005248}, {order_ensure_parked_defs, 0}, {order_ensure_parked_players, 256}, {order_ensure_parked_scripts, 8}, {-1, 0}, 13u, 211u, 2281785444u, 5u, 148u, 2637298048u, 3795105920u, {order_ensure_parked_units, 0}, {-1, 0}, {-1, 0}, {order_ensure_parked_orders, 114}, {14589962, 17524968, 31439396}, 1977500761u, 401761427u, {929369411, 1332339333, 336992313, 893068689, 1621919733, -98982820}, {1, 1165563299, -1637511451}, 8394257u, 308577951u, 0u, {-1, 0}, 3562266436u, {-1, 0}, 1u, 106u, 971748041u, 3119273810u, {-1, 0}, {-1, 0}, {-1, 0}, {order_ensure_parked_orders, 228}, {30416628, 6298713, 29823460}, 32288137u, 535114567u, {-2009301087, -20720411, 263843722, 2069783406, 1363994135, 2084731600}, {4, -252449989, 1057846225}, 8418848u, 288583188u, 0u, {-1, 0}, 3805011436u, {-1, 0}, 22u, 138u, 4084455274u, 3125061381u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-98166089, 392964079, -509588793}, 4158851547u, 1306293335u, {-1450685828, -1204495873, 1114515258, 1470999486, -1181138765, -1604163852}, {2066646506, -639527869, -2040938729}, 2262564490u, 3629286383u, 2378946808u, {-1, 0}, 742445522u, {-1, 0}, 15u, 170u, 2445956626u, 3121023318u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1049722048, 807926980, 945584251}, 1564162450u, 2066085462u, {2013642881, -1029336597, 1669463367, -653305549, 1997350087, -1591735123}, {-1240833513, -1286137517, 1607957709}, 3114146218u, 801635103u, 3291093741u, {-1, 0}, 1770574742u, {-1, 0}, 11u, 164u, 3312027030u, 1320996891u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1128567492, -225234166, 179640083}, 2729657400u, 2360345954u, {261910252, -898345396, 1459827794, 10813014, 1923108289, 403855853}, {919985978, 728362435, -857648181}, 898650215u, 3423165065u, 207170949u, {-1, 0}, 349878097u, {-1, 0}, 105u, 12u, 3329452458u, 3280600361u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {2042152159, 1161928078, -1459832778}, 3233193643u, 2132612186u, {1867606193, 178936786, 2077711482, -1689067882, -795892714, -1515998192}, {-1223004800, -1343747467, 2054773222}, 2046007748u, 1403553921u, 363442813u, {-1, 0}, 1596355150u, {-1, 0}, 217u, 76u, 2606509152u, 3302244872u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-566629374, -1803393506, -797405698}, 4179791549u, 3059360295u, {-1312170456, -878706962, -1140409041, 533624638, -200135958, -1733723155}, {1296335079, 1985595179, -1725133099}, 372473710u, 1108276129u, 321465884u, {-1, 0}, 3954972745u, {-1, 0}, 115u, 94u, 428682591u, 955579084u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1376258650, 992943259, -818018203}, 3362210044u, 795003072u, {-1188787107, 1028143434, 1984817978, -1368188081, 1850287490, 366042942}, {-119110523, 649078654, 1772174449}, 2345162662u, 2795909176u, 1954614632u, {-1, 0}, 4037597246u, {-1, 0}, 201u, 100u, 2857097174u, 3332279886u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-37750459, 1350326734, -1275364884}, 1142187631u, 3555041891u, {-1835546793, 635395913, 150278674, -61346199, 851647012, 1634856455}, {-896193601, -1816300146, -1667642872}, 516654180u, 2795592615u, 929715437u, {-1, 0}, 3272509654u, {-1, 0}, {order_ensure_parked_units, 0}, {-1, 939528816}, 6, {order_ensure_parked_defs, 0}, 1489522612u, 0u, 2085012182u, 1u, 0u, 178962685u, 2u, {2, 2}, 32568u, 68975943u, {4, 2}, 45837u, 2128947021u, {1, 1}, 3993u, 729179911u, {4, 4}, 14721u, 2348685636u, {4, 2}, 31499u, 403613107u, {3, 4}, 20802u, 192675794u, 4812746u, 46272u, 4812746u, 57344u, 4812746u, 45569u, 4812746u, 29185u, 4812746u, 54272u, 4812746u, 8784u, 4812746u, 8388608u, 4812746u, 33809u, {order_ensure_parked_motion, 256}, {order_ensure_parked_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_ensure_parked_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_ensure_parked_game, 0}, {order_ensure_parked_kinds, 0}, {-1, 939642056}, 97, 92, 1, 2},
    {"seed 9000040", {order_ensure_parked_units, 0}, {order_ensure_parked_orders, 456}, 257u, {-1, 0}, {order_ensure_parked_orders, 342}, {order_ensure_parked_orders, 228}, {-1569379322, -112717700, -1816504769}, {order_ensure_parked_defs, 3380}, {order_ensure_parked_players, 0}, {order_ensure_parked_scripts, 0}, {order_ensure_parked_orders, 360}, 163u, 202u, 2684552120u, 258u, {order_ensure_parked_motion, 64}, {-1, 0}, {-1, 0}, {-1111329519, -1620723583, 650386395}, {order_ensure_parked_defs, 0}, {order_ensure_parked_players, 256}, {order_ensure_parked_scripts, 8}, {order_ensure_parked_orders, 246}, 111u, 48u, 2970486045u, 0u, 60u, 2511648889u, 1438711270u, {-1, 0}, {order_ensure_parked_units, 0}, {-1, 0}, {order_ensure_parked_orders, 114}, {1426739802, 432883, 33137275}, 2859292704u, 742541844u, {-987764204, 871608698, -28925676, 1726132454, 791903161, 1221265659}, {5, -14620769, -1715619658}, 8557185u, 2193966632u, 0u, {-1, 0}, 1779054120u, {-1, 0}, 2u, 15u, 942800097u, 4061542871u, {order_ensure_parked_units, 0}, {order_ensure_parked_units, 312}, {-1, 0}, {order_ensure_parked_orders, 228}, {14140843, 28222302, 22458141}, 543653023u, 829134789u, {837932940, 1795822476, 101409041, 789050533, -470502932, -857183736}, {4, 718696365, 55851964}, 181249u, 952815767u, 0u, {order_ensure_parked_orders, 456}, 970473115u, {-1, 0}, 6u, 233u, 1881070552u, 3353084776u, {order_ensure_parked_units, 0}, {order_ensure_parked_units, 0}, {order_ensure_parked_orders, 132}, {order_ensure_parked_orders, 342}, {-14377167, -1614444884, 24622722}, 1707676729u, 2928469086u, {1927321341, 1742723746, 233916423, -1161366113, -355347707, -963481347}, {3, 1372565593, 1599911131}, 46640u, 798289694u, 0u, {-1, 0}, 4237931141u, {-1, 0}, 1u, 65u, 1463422193u, 3256931267u, {order_ensure_parked_units, 0}, {-1, 0}, {-1, 0}, {order_ensure_parked_orders, 456}, {14906658, 12996085, 26661124}, 1753892295u, 644091422u, {1398023277, 753147809, 1293774089, -147089481, 1013686129, -1086943533}, {3, -1808128082, -918653207}, 8582672u, 3809030432u, 0u, {-1, 0}, 1619469686u, {-1, 0}, 5u, 147u, 1791181964u, 1208643845u, {-1, 0}, {-1, 0}, {-1, 0}, {order_ensure_parked_orders, 570}, {-13767287, 5475019, 13926361}, 2771613302u, 3024593544u, {1120326371, -1950012562, -71861382, -1881271338, -113617532, -1025833887}, {2, -1272559786, -446980304}, 20640u, 1662959911u, 0u, {-1, 0}, 3698715642u, {-1, 0}, 186u, 246u, 815018614u, 1838123643u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {81012603, -2024019034, -1077575535}, 4112730170u, 413958952u, {-1846464820, 825651160, 1701783166, -1246465170, 1089240770, 700412504}, {964044258, 1149860839, 356543933}, 101710086u, 3704092593u, 1678316425u, {-1, 0}, 2306475541u, {-1, 0}, 233u, 231u, 2697257323u, 2715450623u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {653824125, -1441633594, 236057859}, 645932603u, 1789768728u, {1509268463, -1148593205, -1628467757, -2047961767, -1074380389, -1889118887}, {-60317601, 98879817, 91833039}, 2302033855u, 2533286719u, 431876115u, {-1, 0}, 860132300u, {-1, 0}, 18u, 233u, 1976092219u, 3439167292u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-10674415, -883083122, -439018584}, 2460428280u, 3176891988u, {2143122204, -368188013, -2125826228, 1003586365, 2104687142, 1693666461}, {-1585598579, -2062762837, 1101228295}, 3169875846u, 4062002758u, 4017045804u, {-1, 0}, 3994194857u, {-1, 0}, 218u, 58u, 3869800491u, 3691049821u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1894940824, 1022200856, 548904783}, 3097283296u, 433822208u, {971917037, -683650828, 1988719931, 1575558316, -1310141998, -779467941}, {-1513317685, -467021407, 497961807}, 1279255724u, 2783814617u, 591915346u, {-1, 0}, 332729060u, {-1, 0}, {order_ensure_parked_units, 0}, {-1, 939528816}, 2, {order_ensure_parked_defs, 0}, 1034188616u, 1u, 3073264710u, 1u, 1u, 819115798u, 2u, {3, 4}, 27012u, 2688075214u, {2, 3}, 4918u, 4143620723u, {4, 1}, 25356u, 261403171u, {1, 4}, 46440u, 3454231651u, {1, 4}, 21695u, 940803198u, {2, 2}, 6411u, 3377612795u, 4812746u, 8447121u, 4812746u, 16897u, 4812746u, 8450048u, 4812746u, 8406673u, 4812746u, 8413200u, 4812746u, 18064u, 4812746u, 8414209u, 4812746u, 8446609u, {order_ensure_parked_motion, 256}, {order_ensure_parked_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_ensure_parked_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_ensure_parked_game, 0}, {order_ensure_parked_kinds, 0}, {-1, 939642056}, 189, 96, 3, 1},
    {"seed 9000042", {order_ensure_parked_units, 0}, {order_ensure_parked_orders, 114}, 1u, {order_ensure_parked_motion, 0}, {-1, 0}, {-1, 0}, {2024745976, 668780304, 1491962223}, {order_ensure_parked_defs, 2028}, {order_ensure_parked_players, 0}, {order_ensure_parked_scripts, 0}, {-1, 0}, 162u, 23u, 671417807u, 2u, {order_ensure_parked_motion, 64}, {-1, 0}, {-1, 0}, {155473449, -207107383, 1428363638}, {order_ensure_parked_defs, 1352}, {order_ensure_parked_players, 256}, {order_ensure_parked_scripts, 8}, {order_ensure_parked_orders, 132}, 32u, 172u, 17046821u, 5u, 77u, 2401958257u, 3499269907u, {-1, 0}, {order_ensure_parked_units, 312}, {-1, 0}, {order_ensure_parked_orders, 114}, {4667007, 11462279, 904592630}, 620048460u, 3714242418u, {1981170228, 1950563996, 1636195796, -307392118, -1409075516, -1851677047}, {3, 1679950373, -1464814890}, 8556737u, 4234932144u, 0u, {-1, 0}, 2988982462u, {-1, 0}, 155u, 175u, 58056930u, 1381373334u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1938349724, 1663646825, -802948773}, 1309742399u, 4201557988u, {-573227635, 921745247, 594783506, -1930884806, 336454781, -1195370564}, {-53567929, -808758972, 429126933}, 2166208301u, 3371800305u, 3202267042u, {-1, 0}, 1836234071u, {-1, 0}, 219u, 142u, 2773262563u, 457953579u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1287565852, -984444126, 1910869913}, 3268361682u, 2346222184u, {-382977054, -1537616502, 1140032830, 1507839508, -1547772582, 2057407312}, {851343381, 1244168107, -25520667}, 873075526u, 3124749975u, 2605291969u, {-1, 0}, 2790019801u, {-1, 0}, 146u, 198u, 1337469379u, 445512931u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {120062731, -295340721, 1499074569}, 1883015460u, 3256306856u, {1539929161, -582110263, 228617267, 82282528, 1235069169, 1828528304}, {-712778651, 1877624610, -959676411}, 2404214531u, 1443875957u, 1604734229u, {-1, 0}, 1452303607u, {-1, 0}, 240u, 34u, 4207089176u, 2550864152u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1641745140, 271309966, 486474547}, 1874506399u, 79725323u, {-2137210309, 61760662, 681878024, 542798650, -1449295708, 682131552}, {741808754, 543065102, -348606399}, 1529689593u, 1340017968u, 1632770956u, {-1, 0}, 1716705597u, {-1, 0}, 103u, 93u, 803136528u, 2563713662u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-845528194, 994963716, 684410354}, 1322360008u, 3562860524u, {2106076348, 2079164115, -1379407288, 1096188911, -1269939142, -437358178}, {1349069424, -775615357, 2063581577}, 3675962670u, 458773841u, 800966824u, {-1, 0}, 1136196732u, {-1, 0}, 135u, 33u, 4140506489u, 971673259u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1875151924, 906760629, 862428840}, 3605864657u, 739249386u, {-1675223124, -1515865883, 1167795865, 139121053, 491932801, -863331616}, {1695315051, -1683139381, 397518449}, 1284337166u, 3369536424u, 501346393u, {-1, 0}, 1588786220u, {-1, 0}, 215u, 86u, 510433698u, 642481870u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {2076302055, 1396592521, -1020559570}, 890486889u, 4005960230u, {-1646571513, 211990186, 344762801, -1226578708, -2051130445, 466034743}, {133580087, 625512831, -611699892}, 563890717u, 3005771826u, 417577477u, {-1, 0}, 2613483348u, {-1, 0}, 130u, 143u, 3105462763u, 3467846617u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-205356771, -540054195, 2126273470}, 1287113275u, 200206499u, {161912862, -1912365876, 1322656289, -656758168, 1063942339, 2117484474}, {-2115680230, 874877257, 1200798639}, 202188892u, 2312726335u, 48521632u, {-1, 0}, 1423245256u, {-1, 0}, {order_ensure_parked_units, 0}, {-1, 939528816}, 4, {order_ensure_parked_defs, 0}, 4096674680u, 1u, 3951149370u, 2u, 1u, 3452893369u, 1u, {4, 2}, 34625u, 1239673717u, {1, 4}, 7470u, 1957262655u, {1, 1}, 61309u, 2168600645u, {3, 2}, 52097u, 273328380u, {2, 3}, 45490u, 2000986142u, {1, 1}, 50003u, 1660089985u, 4812746u, 50208u, 4812746u, 8425601u, 4812746u, 33921u, 4812746u, 45072u, 4812746u, 8390160u, 4812746u, 8422545u, 4812746u, 57440u, 4812746u, 8426112u, {order_ensure_parked_motion, 256}, {order_ensure_parked_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_ensure_parked_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_ensure_parked_game, 0}, {order_ensure_parked_kinds, 0}, {-1, 939642056}, 285, 97, 4, 1},
    {"seed 9000055", {order_ensure_parked_units, 0}, {order_ensure_parked_orders, 228}, 1u, {-1, 0}, {order_ensure_parked_orders, 114}, {-1, 0}, {-1323416063, 1108674350, -1125745514}, {order_ensure_parked_defs, 1352}, {order_ensure_parked_players, 0}, {order_ensure_parked_scripts, 0}, {order_ensure_parked_orders, 132}, 97u, 35u, 688318223u, 2u, {-1, 0}, {-1, 0}, {-1, 0}, {1928968325, -120687535, -20078317}, {order_ensure_parked_defs, 1352}, {order_ensure_parked_players, 256}, {order_ensure_parked_scripts, 8}, {order_ensure_parked_orders, 246}, 211u, 204u, 2164419392u, 5u, 214u, 1636968157u, 2356370203u, {order_ensure_parked_units, 0}, {order_ensure_parked_units, 0}, {-1, 0}, {order_ensure_parked_orders, 114}, {16872060, 10858233, 9808201}, 978959695u, 3019582807u, {476408223, -1685260364, -1439378391, 646734417, -234557070, -377853049}, {2, 358423350, 1900774731}, 8409840u, 3664538664u, 0u, {-1, 0}, 2864823388u, {-1, 0}, 1u, 226u, 2928265705u, 1630053393u, {-1, 0}, {order_ensure_parked_units, 312}, {-1, 0}, {order_ensure_parked_orders, 228}, {32407392, 9266525, 5861269}, 3043321752u, 727384371u, {617993517, 1350006965, 1397843877, -1961167209, 1825042963, -1036078735}, {3, -107174979, -796025784}, 8393856u, 764459738u, 0u, {-1, 0}, 1672941663u, {-1, 0}, 126u, 201u, 2681770775u, 989629578u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-958480708, 808448312, 253383100}, 3767768682u, 3649927141u, {-1723045891, -1547015772, 825050555, -1428731978, 102068838, -1553649910}, {-703994552, -1095593192, 1995262832}, 803713681u, 4010424107u, 2484041820u, {-1, 0}, 463240734u, {-1, 0}, 17u, 224u, 2777684011u, 1949321025u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-405570419, -2146333396, -2025919690}, 291030362u, 931378627u, {1715822238, 2135552757, 1677278654, -845861703, 1749364664, 2080073025}, {-46492696, 1203719467, 1834303206}, 2612719586u, 245322977u, 1684265696u, {-1, 0}, 4173691551u, {-1, 0}, 212u, 233u, 1940126990u, 2353355503u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1005746941, -518638091, -759676415}, 2247745757u, 2241960364u, {1679564326, 483202186, 1977450276, -1660168904, 305691438, -1226111616}, {490126093, -2135377178, 1801589652}, 184575132u, 4126084597u, 2657442941u, {-1, 0}, 2293643144u, {-1, 0}, 203u, 101u, 3147079434u, 650947888u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-566991835, 78463709, 840966246}, 4088632688u, 2728880702u, {-1276038130, 996632694, 458337026, -401703078, -616515160, 1120808402}, {1777460072, -435815066, 1821059058}, 114891464u, 2508261640u, 548026456u, {-1, 0}, 2474670728u, {-1, 0}, 224u, 181u, 2886103814u, 783729813u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {849866599, 640053378, -285288519}, 3040107037u, 4035658214u, {-1907459555, 1622321659, -2076724067, 639734831, -2144620067, 874328181}, {-798427396, 408233287, 592378905}, 1702489503u, 1099833018u, 3380276566u, {-1, 0}, 249331966u, {-1, 0}, 127u, 201u, 2080254226u, 1700461052u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1992949006, 1684745978, 926525984}, 1305004254u, 3468129367u, {663555433, 1110286681, 920236314, 530898311, 110857773, -1667455550}, {213441488, -275196399, 1577786172}, 2432447690u, 3670704376u, 3496835026u, {-1, 0}, 2893421497u, {-1, 0}, 25u, 56u, 4049599636u, 3613525426u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1834337624, 1781226311, 691324710}, 2346427918u, 475605475u, {365952881, -1374362047, 1766275791, 1305290176, -941654470, 723348726}, {1459493207, 792904733, -1880448931}, 2815219725u, 2774641419u, 2417025643u, {-1, 0}, 132467941u, {-1, 0}, {order_ensure_parked_units, 0}, {-1, 939528816}, 4, {order_ensure_parked_defs, 0}, 3075220644u, 1u, 20312016u, 2u, 1u, 1528580987u, 1u, {4, 2}, 36706u, 2619017730u, {1, 2}, 30161u, 2420140829u, {4, 2}, 63777u, 3836943784u, {2, 3}, 3692u, 3937765462u, {2, 4}, 54982u, 1669165643u, {4, 4}, 425u, 1591665006u, 4812746u, 37377u, 4812746u, 18048u, 4812746u, 22017u, 4812746u, 54353u, 4812746u, 49680u, 4812746u, 8443457u, 4812746u, 53872u, 4812746u, 8397329u, {order_ensure_parked_motion, 256}, {order_ensure_parked_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_ensure_parked_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_ensure_parked_game, 0}, {order_ensure_parked_kinds, 0}, {-1, 939642056}, 382, 1, 5, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OrderEnsureParkedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OrderEnsureParkedChange order_ensure_parked_changes[] = {
    {order_ensure_parked_units, 96, 0x56},
    {order_ensure_parked_units, 97, 0x14},
    {order_ensure_parked_units, 99, 0x38},
    {order_ensure_parked_orders, 205, 0xe6},
    {order_ensure_parked_orders, 342, 0x14},
    {order_ensure_parked_orders, 343, 0x28},
    {order_ensure_parked_orders, 344, 0x5f},
    {order_ensure_parked_orders, 346, 0x06},
    {order_ensure_parked_orders, 347, 0x00},
    {order_ensure_parked_orders, 348, 0x00},
    {order_ensure_parked_orders, 349, 0x00},
    {order_ensure_parked_orders, 350, 0x00},
    {order_ensure_parked_orders, 351, 0x00},
    {order_ensure_parked_orders, 352, 0xff},
    {order_ensure_parked_orders, 353, 0xff},
    {order_ensure_parked_orders, 354, 0xff},
    {order_ensure_parked_orders, 355, 0xff},
    {order_ensure_parked_orders, 357, 0x10},
    {order_ensure_parked_orders, 359, 0x38},
    {order_ensure_parked_orders, 360, 0xf4},
    {order_ensure_parked_orders, 361, 0x31},
    {order_ensure_parked_orders, 362, 0x5f},
    {order_ensure_parked_orders, 372, 0x56},
    {order_ensure_parked_orders, 373, 0x14},
    {order_ensure_parked_orders, 375, 0x38},
    {order_ensure_parked_orders, 376, 0x53},
    {order_ensure_parked_orders, 377, 0x64},
    {order_ensure_parked_orders, 378, 0xae},
    {order_ensure_parked_orders, 379, 0x2a},
    {order_ensure_parked_orders, 380, 0x61},
    {order_ensure_parked_orders, 381, 0x9f},
    {order_ensure_parked_orders, 382, 0xaa},
    {order_ensure_parked_orders, 383, 0x22},
    {order_ensure_parked_orders, 384, 0x82},
    {order_ensure_parked_orders, 385, 0x7f},
    {order_ensure_parked_orders, 386, 0x96},
    {order_ensure_parked_orders, 387, 0x59},
    {order_ensure_parked_orders, 388, 0x00},
    {order_ensure_parked_orders, 389, 0x00},
    {order_ensure_parked_orders, 390, 0x00},
    {order_ensure_parked_orders, 391, 0x00},
    {order_ensure_parked_orders, 392, 0x00},
    {order_ensure_parked_orders, 393, 0x00},
    {order_ensure_parked_orders, 394, 0x00},
    {order_ensure_parked_orders, 395, 0x00},
    {order_ensure_parked_orders, 396, 0x00},
    {order_ensure_parked_orders, 397, 0x00},
    {order_ensure_parked_orders, 398, 0x00},
    {order_ensure_parked_orders, 399, 0x00},
    {order_ensure_parked_orders, 400, 0x00},
    {order_ensure_parked_orders, 401, 0x00},
    {order_ensure_parked_orders, 402, 0x00},
    {order_ensure_parked_orders, 403, 0x00},
    {order_ensure_parked_orders, 404, 0x00},
    {order_ensure_parked_orders, 405, 0x00},
    {order_ensure_parked_orders, 406, 0x00},
    {order_ensure_parked_orders, 407, 0x00},
    {order_ensure_parked_orders, 408, 0x00},
    {order_ensure_parked_orders, 409, 0x00},
    {order_ensure_parked_orders, 410, 0x00},
    {order_ensure_parked_orders, 411, 0x00},
    {order_ensure_parked_orders, 412, 0x00},
    {order_ensure_parked_orders, 413, 0x00},
    {order_ensure_parked_orders, 414, 0x00},
    {order_ensure_parked_orders, 415, 0x00},
    {order_ensure_parked_orders, 416, 0x00},
    {order_ensure_parked_orders, 417, 0x00},
    {order_ensure_parked_orders, 418, 0x00},
    {order_ensure_parked_orders, 419, 0x00},
    {order_ensure_parked_orders, 420, 0x00},
    {order_ensure_parked_orders, 421, 0x00},
    {order_ensure_parked_orders, 422, 0x00},
    {order_ensure_parked_orders, 423, 0x00},
    {order_ensure_parked_orders, 424, 0x00},
    {order_ensure_parked_orders, 425, 0x00},
    {order_ensure_parked_orders, 426, 0x00},
    {order_ensure_parked_orders, 427, 0x00},
    {order_ensure_parked_orders, 428, 0x00},
    {order_ensure_parked_orders, 429, 0x00},
    {order_ensure_parked_orders, 430, 0x00},
    {order_ensure_parked_orders, 431, 0x00},
    {order_ensure_parked_orders, 432, 0x00},
    {order_ensure_parked_orders, 433, 0xb4},
    {order_ensure_parked_orders, 434, 0x80},
    {order_ensure_parked_orders, 435, 0x00},
    {order_ensure_parked_orders, 436, 0xc7},
    {order_ensure_parked_orders, 437, 0x8f},
    {order_ensure_parked_orders, 438, 0x79},
    {order_ensure_parked_orders, 439, 0x98},
    {order_ensure_parked_orders, 440, 0x00},
    {order_ensure_parked_orders, 441, 0x00},
    {order_ensure_parked_orders, 442, 0x00},
    {order_ensure_parked_orders, 443, 0x00},
    {order_ensure_parked_orders, 448, 0x00},
    {order_ensure_parked_orders, 449, 0x00},
    {order_ensure_parked_orders, 450, 0x00},
    {order_ensure_parked_orders, 451, 0x00},
    {order_ensure_parked_orders, 205, 0x56},
    {order_ensure_parked_orders, 342, 0x14},
    {order_ensure_parked_orders, 343, 0x28},
    {order_ensure_parked_orders, 344, 0x5f},
    {order_ensure_parked_orders, 346, 0x05},
    {order_ensure_parked_orders, 347, 0x00},
    {order_ensure_parked_orders, 348, 0x00},
    {order_ensure_parked_orders, 349, 0x00},
    {order_ensure_parked_orders, 350, 0x00},
    {order_ensure_parked_orders, 351, 0x00},
    {order_ensure_parked_orders, 352, 0xff},
    {order_ensure_parked_orders, 353, 0xff},
    {order_ensure_parked_orders, 354, 0xff},
    {order_ensure_parked_orders, 355, 0xff},
    {order_ensure_parked_orders, 360, 0xf4},
    {order_ensure_parked_orders, 361, 0x31},
    {order_ensure_parked_orders, 362, 0x5f},
    {order_ensure_parked_orders, 372, 0x56},
    {order_ensure_parked_orders, 373, 0x14},
    {order_ensure_parked_orders, 375, 0x38},
    {order_ensure_parked_orders, 376, 0xfe},
    {order_ensure_parked_orders, 377, 0x4f},
    {order_ensure_parked_orders, 378, 0x39},
    {order_ensure_parked_orders, 379, 0x16},
    {order_ensure_parked_orders, 380, 0xbd},
    {order_ensure_parked_orders, 381, 0x93},
    {order_ensure_parked_orders, 382, 0x14},
    {order_ensure_parked_orders, 383, 0xc7},
    {order_ensure_parked_orders, 384, 0x8c},
    {order_ensure_parked_orders, 385, 0x38},
    {order_ensure_parked_orders, 386, 0x00},
    {order_ensure_parked_orders, 387, 0xf9},
    {order_ensure_parked_orders, 388, 0x00},
    {order_ensure_parked_orders, 389, 0x00},
    {order_ensure_parked_orders, 390, 0x00},
    {order_ensure_parked_orders, 391, 0x00},
    {order_ensure_parked_orders, 392, 0x00},
    {order_ensure_parked_orders, 393, 0x00},
    {order_ensure_parked_orders, 394, 0x00},
    {order_ensure_parked_orders, 395, 0x00},
    {order_ensure_parked_orders, 396, 0x00},
    {order_ensure_parked_orders, 397, 0x00},
    {order_ensure_parked_orders, 398, 0x00},
    {order_ensure_parked_orders, 399, 0x00},
    {order_ensure_parked_orders, 400, 0x00},
    {order_ensure_parked_orders, 401, 0x00},
    {order_ensure_parked_orders, 402, 0x00},
    {order_ensure_parked_orders, 403, 0x00},
    {order_ensure_parked_orders, 404, 0x00},
    {order_ensure_parked_orders, 405, 0x00},
    {order_ensure_parked_orders, 406, 0x00},
    {order_ensure_parked_orders, 407, 0x00},
    {order_ensure_parked_orders, 408, 0x00},
    {order_ensure_parked_orders, 409, 0x00},
    {order_ensure_parked_orders, 410, 0x00},
    {order_ensure_parked_orders, 411, 0x00},
    {order_ensure_parked_orders, 412, 0x00},
    {order_ensure_parked_orders, 413, 0x00},
    {order_ensure_parked_orders, 414, 0x00},
    {order_ensure_parked_orders, 415, 0x00},
    {order_ensure_parked_orders, 416, 0x00},
    {order_ensure_parked_orders, 417, 0x00},
    {order_ensure_parked_orders, 418, 0x00},
    {order_ensure_parked_orders, 419, 0x00},
    {order_ensure_parked_orders, 420, 0x00},
    {order_ensure_parked_orders, 421, 0x00},
    {order_ensure_parked_orders, 422, 0x00},
    {order_ensure_parked_orders, 423, 0x00},
    {order_ensure_parked_orders, 424, 0x00},
    {order_ensure_parked_orders, 425, 0x00},
    {order_ensure_parked_orders, 426, 0x00},
    {order_ensure_parked_orders, 427, 0x00},
    {order_ensure_parked_orders, 428, 0x00},
    {order_ensure_parked_orders, 429, 0x00},
    {order_ensure_parked_orders, 430, 0x00},
    {order_ensure_parked_orders, 431, 0x00},
    {order_ensure_parked_orders, 432, 0x50},
    {order_ensure_parked_orders, 433, 0x20},
    {order_ensure_parked_orders, 434, 0x00},
    {order_ensure_parked_orders, 435, 0x00},
    {order_ensure_parked_orders, 436, 0xb4},
    {order_ensure_parked_orders, 437, 0x4f},
    {order_ensure_parked_orders, 438, 0xc8},
    {order_ensure_parked_orders, 439, 0x58},
    {order_ensure_parked_orders, 440, 0x00},
    {order_ensure_parked_orders, 441, 0x00},
    {order_ensure_parked_orders, 442, 0x00},
    {order_ensure_parked_orders, 443, 0x00},
    {order_ensure_parked_orders, 448, 0x00},
    {order_ensure_parked_orders, 449, 0x00},
    {order_ensure_parked_orders, 450, 0x00},
    {order_ensure_parked_orders, 451, 0x00},
    {order_ensure_parked_orders, 444, 0xac},
    {order_ensure_parked_orders, 445, 0x15},
    {order_ensure_parked_orders, 447, 0x38},
    {order_ensure_parked_orders, 684, 0x14},
    {order_ensure_parked_orders, 685, 0x28},
    {order_ensure_parked_orders, 686, 0x5f},
    {order_ensure_parked_orders, 688, 0x01},
    {order_ensure_parked_orders, 689, 0x00},
    {order_ensure_parked_orders, 690, 0x00},
    {order_ensure_parked_orders, 691, 0x00},
    {order_ensure_parked_orders, 692, 0x00},
    {order_ensure_parked_orders, 693, 0x00},
    {order_ensure_parked_orders, 694, 0xff},
    {order_ensure_parked_orders, 695, 0xff},
    {order_ensure_parked_orders, 696, 0xff},
    {order_ensure_parked_orders, 697, 0xff},
    {order_ensure_parked_orders, 699, 0x10},
    {order_ensure_parked_orders, 701, 0x38},
    {order_ensure_parked_orders, 702, 0xf4},
    {order_ensure_parked_orders, 703, 0x31},
    {order_ensure_parked_orders, 704, 0x5f},
    {order_ensure_parked_orders, 714, 0xac},
    {order_ensure_parked_orders, 715, 0x15},
    {order_ensure_parked_orders, 717, 0x38},
    {order_ensure_parked_orders, 718, 0x06},
    {order_ensure_parked_orders, 719, 0x2c},
    {order_ensure_parked_orders, 720, 0x75},
    {order_ensure_parked_orders, 721, 0xa2},
    {order_ensure_parked_orders, 722, 0x7c},
    {order_ensure_parked_orders, 723, 0x10},
    {order_ensure_parked_orders, 724, 0x48},
    {order_ensure_parked_orders, 725, 0xf9},
    {order_ensure_parked_orders, 726, 0x3f},
    {order_ensure_parked_orders, 727, 0x56},
    {order_ensure_parked_orders, 728, 0xba},
    {order_ensure_parked_orders, 729, 0x93},
    {order_ensure_parked_orders, 730, 0x00},
    {order_ensure_parked_orders, 731, 0x00},
    {order_ensure_parked_orders, 732, 0x00},
    {order_ensure_parked_orders, 733, 0x00},
    {order_ensure_parked_orders, 734, 0x00},
    {order_ensure_parked_orders, 735, 0x00},
    {order_ensure_parked_orders, 736, 0x00},
    {order_ensure_parked_orders, 737, 0x00},
    {order_ensure_parked_orders, 738, 0x00},
    {order_ensure_parked_orders, 739, 0x00},
    {order_ensure_parked_orders, 740, 0x00},
    {order_ensure_parked_orders, 741, 0x00},
    {order_ensure_parked_orders, 742, 0x00},
    {order_ensure_parked_orders, 743, 0x00},
    {order_ensure_parked_orders, 744, 0x00},
    {order_ensure_parked_orders, 745, 0x00},
    {order_ensure_parked_orders, 746, 0x00},
    {order_ensure_parked_orders, 747, 0x00},
    {order_ensure_parked_orders, 748, 0x00},
    {order_ensure_parked_orders, 749, 0x00},
    {order_ensure_parked_orders, 750, 0x00},
    {order_ensure_parked_orders, 751, 0x00},
    {order_ensure_parked_orders, 752, 0x00},
    {order_ensure_parked_orders, 753, 0x00},
    {order_ensure_parked_orders, 754, 0x00},
    {order_ensure_parked_orders, 755, 0x00},
    {order_ensure_parked_orders, 756, 0x00},
    {order_ensure_parked_orders, 757, 0x00},
    {order_ensure_parked_orders, 758, 0x00},
    {order_ensure_parked_orders, 759, 0x00},
    {order_ensure_parked_orders, 760, 0x00},
    {order_ensure_parked_orders, 761, 0x00},
    {order_ensure_parked_orders, 762, 0x00},
    {order_ensure_parked_orders, 763, 0x00},
    {order_ensure_parked_orders, 764, 0x00},
    {order_ensure_parked_orders, 765, 0x00},
    {order_ensure_parked_orders, 766, 0x00},
    {order_ensure_parked_orders, 767, 0x00},
    {order_ensure_parked_orders, 768, 0x00},
    {order_ensure_parked_orders, 769, 0x00},
    {order_ensure_parked_orders, 770, 0x00},
    {order_ensure_parked_orders, 771, 0x00},
    {order_ensure_parked_orders, 772, 0x00},
    {order_ensure_parked_orders, 773, 0x00},
    {order_ensure_parked_orders, 774, 0x01},
    {order_ensure_parked_orders, 775, 0x40},
    {order_ensure_parked_orders, 776, 0x00},
    {order_ensure_parked_orders, 777, 0x00},
    {order_ensure_parked_orders, 778, 0x48},
    {order_ensure_parked_orders, 779, 0x77},
    {order_ensure_parked_orders, 780, 0xa4},
    {order_ensure_parked_orders, 781, 0x3d},
    {order_ensure_parked_orders, 782, 0x00},
    {order_ensure_parked_orders, 783, 0x00},
    {order_ensure_parked_orders, 784, 0x00},
    {order_ensure_parked_orders, 785, 0x00},
    {order_ensure_parked_orders, 790, 0x00},
    {order_ensure_parked_orders, 791, 0x00},
    {order_ensure_parked_orders, 792, 0x00},
    {order_ensure_parked_orders, 793, 0x00},
    {order_ensure_parked_units, 96, 0xe4},
    {order_ensure_parked_units, 97, 0x13},
    {order_ensure_parked_units, 99, 0x38},
    {order_ensure_parked_orders, 205, 0xd0},
    {order_ensure_parked_orders, 228, 0x14},
    {order_ensure_parked_orders, 229, 0x28},
    {order_ensure_parked_orders, 230, 0x5f},
    {order_ensure_parked_orders, 232, 0x05},
    {order_ensure_parked_orders, 233, 0x00},
    {order_ensure_parked_orders, 234, 0x00},
    {order_ensure_parked_orders, 235, 0x00},
    {order_ensure_parked_orders, 236, 0x00},
    {order_ensure_parked_orders, 237, 0x00},
    {order_ensure_parked_orders, 238, 0xff},
    {order_ensure_parked_orders, 239, 0xff},
    {order_ensure_parked_orders, 240, 0xff},
    {order_ensure_parked_orders, 241, 0xff},
    {order_ensure_parked_orders, 243, 0x10},
    {order_ensure_parked_orders, 245, 0x38},
    {order_ensure_parked_orders, 246, 0xf4},
    {order_ensure_parked_orders, 247, 0x31},
    {order_ensure_parked_orders, 248, 0x5f},
    {order_ensure_parked_orders, 258, 0xe4},
    {order_ensure_parked_orders, 259, 0x13},
    {order_ensure_parked_orders, 261, 0x38},
    {order_ensure_parked_orders, 262, 0xf8},
    {order_ensure_parked_orders, 263, 0x2b},
    {order_ensure_parked_orders, 264, 0xaf},
    {order_ensure_parked_orders, 265, 0x78},
    {order_ensure_parked_orders, 266, 0x10},
    {order_ensure_parked_orders, 267, 0xc7},
    {order_ensure_parked_orders, 268, 0xdc},
    {order_ensure_parked_orders, 269, 0x27},
    {order_ensure_parked_orders, 270, 0x6f},
    {order_ensure_parked_orders, 271, 0x89},
    {order_ensure_parked_orders, 272, 0xed},
    {order_ensure_parked_orders, 273, 0x58},
    {order_ensure_parked_orders, 274, 0x00},
    {order_ensure_parked_orders, 275, 0x00},
    {order_ensure_parked_orders, 276, 0x00},
    {order_ensure_parked_orders, 277, 0x00},
    {order_ensure_parked_orders, 278, 0x00},
    {order_ensure_parked_orders, 279, 0x00},
    {order_ensure_parked_orders, 280, 0x00},
    {order_ensure_parked_orders, 281, 0x00},
    {order_ensure_parked_orders, 282, 0x00},
    {order_ensure_parked_orders, 283, 0x00},
    {order_ensure_parked_orders, 284, 0x00},
    {order_ensure_parked_orders, 285, 0x00},
    {order_ensure_parked_orders, 286, 0x00},
    {order_ensure_parked_orders, 287, 0x00},
    {order_ensure_parked_orders, 288, 0x00},
    {order_ensure_parked_orders, 289, 0x00},
    {order_ensure_parked_orders, 290, 0x00},
    {order_ensure_parked_orders, 291, 0x00},
    {order_ensure_parked_orders, 292, 0x00},
    {order_ensure_parked_orders, 293, 0x00},
    {order_ensure_parked_orders, 294, 0x00},
    {order_ensure_parked_orders, 295, 0x00},
    {order_ensure_parked_orders, 296, 0x00},
    {order_ensure_parked_orders, 297, 0x00},
    {order_ensure_parked_orders, 298, 0x00},
    {order_ensure_parked_orders, 299, 0x00},
    {order_ensure_parked_orders, 300, 0x00},
    {order_ensure_parked_orders, 301, 0x00},
    {order_ensure_parked_orders, 302, 0x00},
    {order_ensure_parked_orders, 303, 0x00},
    {order_ensure_parked_orders, 304, 0x00},
    {order_ensure_parked_orders, 305, 0x00},
    {order_ensure_parked_orders, 306, 0x00},
    {order_ensure_parked_orders, 307, 0x00},
    {order_ensure_parked_orders, 308, 0x00},
    {order_ensure_parked_orders, 309, 0x00},
    {order_ensure_parked_orders, 310, 0x00},
    {order_ensure_parked_orders, 311, 0x00},
    {order_ensure_parked_orders, 312, 0x00},
    {order_ensure_parked_orders, 313, 0x00},
    {order_ensure_parked_orders, 314, 0x00},
    {order_ensure_parked_orders, 315, 0x00},
    {order_ensure_parked_orders, 316, 0x00},
    {order_ensure_parked_orders, 317, 0x00},
    {order_ensure_parked_orders, 318, 0x91},
    {order_ensure_parked_orders, 319, 0x84},
    {order_ensure_parked_orders, 320, 0x80},
    {order_ensure_parked_orders, 321, 0x00},
    {order_ensure_parked_orders, 322, 0x78},
    {order_ensure_parked_orders, 323, 0x4b},
    {order_ensure_parked_orders, 324, 0x2e},
    {order_ensure_parked_orders, 325, 0xf4},
    {order_ensure_parked_orders, 326, 0x00},
    {order_ensure_parked_orders, 327, 0x00},
    {order_ensure_parked_orders, 328, 0x00},
    {order_ensure_parked_orders, 329, 0x00},
    {order_ensure_parked_orders, 334, 0x00},
    {order_ensure_parked_orders, 335, 0x00},
    {order_ensure_parked_orders, 336, 0x00},
    {order_ensure_parked_orders, 337, 0x00},
    {order_ensure_parked_orders, 319, 0x54},
};
enum OrderEnsureParkedCalled : uint8_t { order_ensure_parked_calls_alloc, order_ensure_parked_calls_free, order_ensure_parked_calls_signal, order_ensure_parked_calls_drop, order_ensure_parked_calls_choose, order_ensure_parked_calls_weapon, order_ensure_parked_calls_nearby, order_ensure_parked_calls_circle, order_ensure_parked_calls_ring, order_ensure_parked_calls_rect, order_ensure_parked_calls_replace, order_ensure_parked_calls_piece, order_ensure_parked_calls_handler, order_ensure_parked_calls_release, order_ensure_parked_calls_find, order_ensure_parked_calls_start, order_ensure_parked_calls_send, order_ensure_parked_calls_activity_start, order_ensure_parked_calls_activity_walk, order_ensure_parked_calls_activity_send, order_ensure_parked_calls_kind_name };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OrderEnsureParkedCall {
    OrderEnsureParkedCalled called{};
    uint8_t argument_count{};
    OrderEnsureParkedRef arguments[1]{};
    OrderEnsureParkedRef result{};
};
inline constexpr OrderEnsureParkedCall order_ensure_parked_calls[] = {
    {order_ensure_parked_calls_alloc, 1, {{-1, 114}}, {order_ensure_parked_orders, 342}},
    {order_ensure_parked_calls_alloc, 1, {{-1, 114}}, {order_ensure_parked_orders, 342}},
    {order_ensure_parked_calls_free, 1, {{order_ensure_parked_orders, 342}}, {-1, 0}},
    {order_ensure_parked_calls_alloc, 1, {{-1, 114}}, {order_ensure_parked_orders, 684}},
    {order_ensure_parked_calls_alloc, 1, {{-1, 114}}, {order_ensure_parked_orders, 228}},
};
// End of reference cases yxzrkgjzgz.
// clang-format on

// clang-format off
// Reference cases, generated: set mgptrwgrjt, 5 cases. Do not edit by hand.
enum OrderIssueBuiltBuffer : int8_t { order_issue_built_units, order_issue_built_orders, order_issue_built_game, order_issue_built_players, order_issue_built_defs, order_issue_built_kinds, order_issue_built_motion, order_issue_built_points, order_issue_built_goal_object, order_issue_built_goals, order_issue_built_scripts, order_issue_built_names, order_issue_built_choices };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OrderIssueBuiltRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OrderIssueBuiltCase {
    const char* name{};
    uint32_t kind{};
    uint32_t drop_gate{};
    OrderIssueBuiltRef unit{};
    OrderIssueBuiltRef link{};
    OrderIssueBuiltRef position{};
    uint32_t count{};
    uint32_t extra{};
    uint32_t queue_mode{};
    uint32_t rectangle{};
    OrderIssueBuiltRef span_from{};
    OrderIssueBuiltRef span_to{};
    uint16_t units_u0_slot{};
    OrderIssueBuiltRef units_u0_motion{};
    OrderIssueBuiltRef units_u0_node{};
    OrderIssueBuiltRef units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    OrderIssueBuiltRef units_u0_def{};
    OrderIssueBuiltRef units_u0_seat{};
    OrderIssueBuiltRef units_u0_script{};
    OrderIssueBuiltRef units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    OrderIssueBuiltRef units_u1_motion{};
    OrderIssueBuiltRef units_u1_node{};
    OrderIssueBuiltRef units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    OrderIssueBuiltRef units_u1_def{};
    OrderIssueBuiltRef units_u1_seat{};
    OrderIssueBuiltRef units_u1_script{};
    OrderIssueBuiltRef units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    OrderIssueBuiltRef orders_o1_bound{};
    OrderIssueBuiltRef orders_o1_target{};
    OrderIssueBuiltRef orders_o1_link_next{};
    OrderIssueBuiltRef orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    OrderIssueBuiltRef orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    OrderIssueBuiltRef orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    OrderIssueBuiltRef orders_o2_bound{};
    OrderIssueBuiltRef orders_o2_target{};
    OrderIssueBuiltRef orders_o2_link_next{};
    OrderIssueBuiltRef orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    OrderIssueBuiltRef orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    OrderIssueBuiltRef orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    OrderIssueBuiltRef orders_o3_bound{};
    OrderIssueBuiltRef orders_o3_target{};
    OrderIssueBuiltRef orders_o3_link_next{};
    OrderIssueBuiltRef orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    OrderIssueBuiltRef orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    OrderIssueBuiltRef orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    OrderIssueBuiltRef orders_o4_bound{};
    OrderIssueBuiltRef orders_o4_target{};
    OrderIssueBuiltRef orders_o4_link_next{};
    OrderIssueBuiltRef orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    OrderIssueBuiltRef orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    OrderIssueBuiltRef orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    OrderIssueBuiltRef orders_o5_bound{};
    OrderIssueBuiltRef orders_o5_target{};
    OrderIssueBuiltRef orders_o5_link_next{};
    OrderIssueBuiltRef orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    OrderIssueBuiltRef orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    OrderIssueBuiltRef orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    OrderIssueBuiltRef orders_o6_bound{};
    OrderIssueBuiltRef orders_o6_target{};
    OrderIssueBuiltRef orders_o6_link_next{};
    OrderIssueBuiltRef orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    OrderIssueBuiltRef orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    OrderIssueBuiltRef orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    OrderIssueBuiltRef orders_o7_bound{};
    OrderIssueBuiltRef orders_o7_target{};
    OrderIssueBuiltRef orders_o7_link_next{};
    OrderIssueBuiltRef orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    OrderIssueBuiltRef orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    OrderIssueBuiltRef orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    OrderIssueBuiltRef orders_o8_bound{};
    OrderIssueBuiltRef orders_o8_target{};
    OrderIssueBuiltRef orders_o8_link_next{};
    OrderIssueBuiltRef orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    OrderIssueBuiltRef orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    OrderIssueBuiltRef orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    OrderIssueBuiltRef orders_o9_bound{};
    OrderIssueBuiltRef orders_o9_target{};
    OrderIssueBuiltRef orders_o9_link_next{};
    OrderIssueBuiltRef orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    OrderIssueBuiltRef orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    OrderIssueBuiltRef orders_o9_tail_b{};
    OrderIssueBuiltRef game_unit_begin{};
    OrderIssueBuiltRef game_unit_end{};
    int32_t game_def_count{};
    OrderIssueBuiltRef game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    OrderIssueBuiltRef motion_m0_object{};
    OrderIssueBuiltRef motion_m1_object{};
    OrderIssueBuiltRef motion_m0_goal{};
    OrderIssueBuiltRef motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    OrderIssueBuiltRef goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    OrderIssueBuiltRef game_pointer{};
    OrderIssueBuiltRef kind_table{};
    OrderIssueBuiltRef kind_table_end{};
    /// Index into order_issue_built_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into order_issue_built_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OrderIssueBuiltCase order_issue_built_cases[] = {
    {"seed 10000031", 1868891906u, 1u, {order_issue_built_units, 0}, {-1, 0}, {order_issue_built_points, 0}, 2u, 2083813683u, 0u, 1328572629u, {-1, 0}, {order_issue_built_points, 32}, 257u, {order_issue_built_motion, 0}, {order_issue_built_orders, 114}, {-1, 0}, {1029077951, -1239566513, 511619477}, {order_issue_built_defs, 676}, {order_issue_built_players, 0}, {order_issue_built_scripts, 0}, {-1, 0}, 4u, 124u, 1090954033u, 258u, {-1, 0}, {-1, 0}, {-1, 0}, {-638566835, 419945329, -1353137435}, {order_issue_built_defs, 3380}, {order_issue_built_players, 256}, {order_issue_built_scripts, 8}, {-1, 0}, 240u, 15u, 1628260966u, 1u, 21u, 3443668508u, 4223633500u, {order_issue_built_units, 0}, {-1, 0}, {-1, 0}, {order_issue_built_orders, 114}, {583271, 29475946, 28266456}, 2630679226u, 1894569367u, {-1583982664, 122495752, -962453154, -742546598, -1660107119, -1107137602}, {0, -1669624789, 1378730068}, 8426657u, 1633638335u, 0u, {-1, 0}, 4273389323u, {-1, 0}, 1u, 94u, 969857400u, 3201607944u, {-1, 0}, {-1, 0}, {-1, 0}, {order_issue_built_orders, 228}, {25879239, 15273549, 20253671}, 258773163u, 844004599u, {1204593151, -1382668090, 2035633313, -924738335, -1798968641, 466735286}, {1, -146599959, 1098052214}, 8421600u, 2527462393u, 0u, {-1, 0}, 2381847093u, {-1, 0}, 152u, 225u, 3568749206u, 2976219364u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {777587544, -378301215, -435102762}, 1344719107u, 2849725824u, {-1894995435, 1401872754, 2075931362, 1105301074, 1968520871, -2101916921}, {287589228, -1334282552, 1787042456}, 3543834643u, 1613296239u, 2998961917u, {-1, 0}, 3790703026u, {-1, 0}, 241u, 183u, 462509956u, 492317108u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {364516835, -1211264416, -1246526304}, 1641750611u, 3220772315u, {889541690, 1875453083, 538331126, -168393790, -1806372443, 1181402677}, {-887012093, -1817457501, -1379602884}, 812495261u, 1301546226u, 1817078935u, {-1, 0}, 2588365657u, {-1, 0}, 175u, 183u, 764805262u, 1567719405u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {588264395, -2008977761, 399070870}, 2657782651u, 800330713u, {337887998, -470111040, 2050755025, -1681072622, 31284405, -482436208}, {970782070, 1228848943, 1169758210}, 2979266718u, 24957949u, 4217696764u, {-1, 0}, 3459459441u, {-1, 0}, 31u, 213u, 1536586416u, 768029264u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1171806890, -1624965104, -607850525}, 2167223071u, 3465992120u, {-1738904440, 1823198157, -1348581980, -2106314735, -1967892630, 192675718}, {-437535325, -642972404, 1486588106}, 433675627u, 2096148081u, 1323951918u, {-1, 0}, 865065768u, {-1, 0}, 253u, 236u, 460093151u, 592206980u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1286761046, 1055031190, 1392534750}, 2901076339u, 3378168753u, {-1262891065, 627852679, 373464649, -185070324, 1583809440, 2088290697}, {-864895347, -272025380, -762754539}, 2193189360u, 1600190547u, 1295889574u, {-1, 0}, 2391287602u, {-1, 0}, 165u, 26u, 202058060u, 1299261053u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1583933154, 337932472, -598439551}, 3790956883u, 3610953916u, {1267530474, 1324073154, -394203941, 1449475222, -821622323, -370580334}, {1779663823, 1462219194, -2096855182}, 1857232487u, 2726355928u, 1636575237u, {-1, 0}, 1964225059u, {-1, 0}, 136u, 182u, 2353992271u, 2933812428u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {196898959, 806852985, -1541159867}, 1237993488u, 432097012u, {316936475, -2011163016, -687525137, 1514512931, 775360835, 1342045900}, {-190522082, -1880983235, -663579969}, 3464741389u, 1854215404u, 1325838048u, {-1, 0}, 3246821933u, {-1, 0}, {order_issue_built_units, 0}, {-1, 939528816}, 6, {order_issue_built_defs, 0}, 756401962u, 1u, 1483893106u, 3u, 0u, 1677165651u, 1u, {2, 2}, 21075u, 4240969805u, {4, 3}, 20902u, 4241229377u, {4, 2}, 15583u, 3553873047u, {2, 4}, 56384u, 1201431789u, {4, 3}, 14077u, 1521219850u, {3, 3}, 34906u, 1873116804u, 4812746u, 8450145u, 4812746u, 8404992u, 4812746u, 8389761u, 4812746u, 8417409u, 4812746u, 8418385u, 4812746u, 8429696u, 4812746u, 144u, 4812746u, 29313u, {order_issue_built_motion, 256}, {order_issue_built_motion, 320}, {-1, 0}, {-1, 0}, {1046086808, -1477557124, -2090890676}, {-2, 14754625, -1604258518}, {-1, 664240307, 1497467866}, {order_issue_built_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_issue_built_game, 0}, {order_issue_built_kinds, 0}, {-1, 939642056}, 0, 0, 0, 0},
    {"seed 10000032", 2938359815u, 1u, {order_issue_built_units, 0}, {order_issue_built_units, 312}, {order_issue_built_points, 0}, 4u, 2314849066u, 0u, 3303930249u, {order_issue_built_points, 16}, {order_issue_built_points, 32}, 1u, {order_issue_built_motion, 0}, {-1, 0}, {-1, 0}, {-1805527698, 2000945928, 327838682}, {order_issue_built_defs, 1352}, {order_issue_built_players, 0}, {order_issue_built_scripts, 0}, {-1, 0}, 13u, 43u, 2701644740u, 2u, {-1, 0}, {-1, 0}, {-1, 0}, {-1761884955, 579168534, 2069509733}, {order_issue_built_defs, 2704}, {order_issue_built_players, 256}, {order_issue_built_scripts, 8}, {-1, 0}, 33u, 227u, 1359473412u, 3u, 137u, 3144763913u, 3560702323u, {-1, 0}, {-1, 0}, {-1, 0}, {order_issue_built_orders, 114}, {21633668, 21575061, 1726738235}, 2057098525u, 3890193730u, {2106225625, 1306004993, -820442707, 733415899, -1693606083, 900678216}, {1, -582824425, 344843959}, 208u, 3297443329u, 0u, {-1, 0}, 4061718308u, {-1, 0}, 148u, 97u, 1716828520u, 3728866132u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1001753631, -856372806, -306722757}, 2191846915u, 4092901265u, {-976091310, 574143502, -2104116078, -1778703311, -556602001, -325658928}, {-2788554, 1740695055, 455494255}, 2668865562u, 2818785106u, 852102246u, {-1, 0}, 462966117u, {-1, 0}, 159u, 50u, 4204843574u, 4230621925u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1750327906, -1746590287, 1496358680}, 279245905u, 1274870662u, {1158048192, -1879337409, 1522343041, -595246345, -274166822, 614802131}, {-1625336020, -895002639, 729128061}, 2276749312u, 1060827034u, 1006256446u, {-1, 0}, 141206224u, {-1, 0}, 200u, 4u, 1443549854u, 2273018610u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {328373600, 1726482975, -1831804790}, 1459428010u, 1085026238u, {1848258419, 1397688497, -109624771, 925744645, -1656319981, -1478614639}, {510278791, 1722089274, -784617221}, 1135930953u, 298422167u, 659853002u, {-1, 0}, 1732191244u, {-1, 0}, 179u, 89u, 1587448608u, 1889752957u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1406382395, -1687372831, -1912397623}, 2840907076u, 796324474u, {-704604634, 1547877572, 1889344521, -1332288153, -344171462, 2141103271}, {-901237406, 1348890896, 1455683698}, 276315668u, 3773566185u, 1330812529u, {-1, 0}, 2920001375u, {-1, 0}, 79u, 233u, 1274061369u, 2839679394u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-2051889351, -68674061, -225035560}, 2355701758u, 3124806933u, {-22759196, 1589218104, -1811339721, -1455664048, 1434383595, -140905894}, {-209190701, -2116994470, 1977551863}, 9803079u, 4120422265u, 3481866114u, {-1, 0}, 559820670u, {-1, 0}, 230u, 25u, 2396545097u, 3639682305u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1987976713, 39058966, -810476770}, 1988559767u, 1212200269u, {-2083619559, -1044242737, -1049868414, 2048412364, 461348588, -51430115}, {1927186395, -426545175, -424722018}, 3708574928u, 2220393723u, 204635544u, {-1, 0}, 866834264u, {-1, 0}, 248u, 169u, 3779301692u, 4293871950u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-837367923, -905252034, 432166920}, 179133513u, 2241968059u, {-645444592, 816830034, -2032427168, 1405835931, 731708471, 928153978}, {-2000442812, 1289864353, -87159301}, 1432320035u, 4046709966u, 954605947u, {-1, 0}, 1710152959u, {-1, 0}, 39u, 219u, 1521005539u, 3595191465u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1161450246, -469237301, 1645439411}, 3951348225u, 710852355u, {1248500316, 1023659852, -643315175, 1014740747, 432323206, 1544782924}, {-1076342239, 102315279, 933261107}, 1921273872u, 3896747571u, 204768849u, {-1, 0}, 52686318u, {-1, 0}, {order_issue_built_units, 0}, {-1, 939528816}, 3, {order_issue_built_defs, 0}, 4106727192u, 1u, 430138338u, 2u, 1u, 4260483672u, 2u, {2, 1}, 56556u, 820805925u, {1, 4}, 64676u, 203212661u, {3, 2}, 63349u, 2807053194u, {4, 1}, 31196u, 4065312998u, {2, 3}, 32254u, 2127822122u, {2, 3}, 50936u, 2674216342u, 4812746u, 17424u, 4812746u, 8439520u, 4812746u, 36864u, 4812746u, 8549025u, 4812746u, 193744u, 4812746u, 8552545u, 4812746u, 8577761u, 4812746u, 8434880u, {order_issue_built_motion, 256}, {order_issue_built_motion, 320}, {-1, 0}, {-1, 0}, {-1185327892, -346604338, -1794003063}, {429902858, 1189276527, 2}, {21101811, -2, 392542457}, {order_issue_built_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_issue_built_game, 0}, {order_issue_built_kinds, 0}, {-1, 939642056}, 0, 91, 0, 2},
    {"seed 10000037", 1646205187u, 1u, {order_issue_built_units, 0}, {-1, 0}, {order_issue_built_points, 0}, 4u, 3558483877u, 0u, 2228032311u, {order_issue_built_points, 16}, {order_issue_built_points, 32}, 257u, {order_issue_built_motion, 0}, {order_issue_built_orders, 114}, {-1, 0}, {1614584051, -1754092254, -1744370327}, {order_issue_built_defs, 2704}, {order_issue_built_players, 0}, {order_issue_built_scripts, 0}, {-1, 0}, 213u, 250u, 151859178u, 2u, {-1, 0}, {-1, 0}, {-1, 0}, {-698173928, -1801502904, 498522259}, {order_issue_built_defs, 676}, {order_issue_built_players, 256}, {order_issue_built_scripts, 8}, {order_issue_built_orders, 132}, 64u, 53u, 420111962u, 3u, 56u, 767283689u, 2807930730u, {order_issue_built_units, 0}, {order_issue_built_units, 312}, {-1, 0}, {order_issue_built_orders, 114}, {17496710, 13096182, 10762925}, 3180204501u, 2300923887u, {1003442147, -1805936198, 184150924, -964265656, 1010880127, -1805079624}, {3, -1738892517, -1408610713}, 17408u, 294475407u, 0u, {order_issue_built_orders, 228}, 3502345985u, {-1, 0}, 3u, 107u, 2456402485u, 12999906u, {order_issue_built_units, 0}, {-1, 0}, {-1, 0}, {order_issue_built_orders, 228}, {16452928, 2060579, 14535056}, 287470367u, 3077974879u, {832813169, -1826955321, -727110282, -772461739, -412511654, 1903534507}, {5, 1445118983, -622442090}, 34544u, 2877620851u, 0u, {order_issue_built_orders, 342}, 1923585366u, {-1, 0}, 4u, 130u, 3713359713u, 2711192543u, {order_issue_built_units, 0}, {-1, 0}, {-1, 0}, {order_issue_built_orders, 342}, {20007343, 33095329, 2033946}, 498132100u, 623699604u, {-2043054325, -1278201977, 1915881079, 1835212329, -631171526, -329029815}, {0, 1853554721, -1046756130}, 21136u, 479636598u, 0u, {order_issue_built_orders, 456}, 3927513018u, {-1, 0}, 0u, 180u, 656986017u, 3846875501u, {order_issue_built_units, 0}, {-1, 0}, {-1, 0}, {order_issue_built_orders, 456}, {18502784, 15702079, 25333371}, 3331998285u, 1420231076u, {652781133, 1979905277, 993351379, -1409238364, -774338866, -517607538}, {2, 2129342104, 2084324228}, 8422624u, 2193092225u, 0u, {-1, 0}, 2476332914u, {-1, 0}, 3u, 186u, 310869665u, 1463771466u, {-1, 0}, {-1, 0}, {-1, 0}, {order_issue_built_orders, 570}, {3598392, -1583438834, 18501432}, 3195336470u, 844287229u, {308705915, 2013784335, 569325596, 460830250, 1541578387, 238005227}, {4, -968745632, 941993335}, 8549616u, 2412159911u, 0u, {-1, 0}, 771727806u, {-1, 0}, 255u, 13u, 4014544400u, 2095409781u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-455084384, 1534365445, -1742928977}, 896994555u, 1239996271u, {866566989, -1842494486, 1614958210, 466703147, 120673745, -1662582380}, {-429768642, 1658795660, 97543659}, 617425661u, 3016461492u, 2314264282u, {-1, 0}, 3612421679u, {-1, 0}, 197u, 120u, 1820514362u, 3342204152u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1844630797, -583091676, 1161681977}, 703262692u, 4141672463u, {276464065, 1209187808, -361171753, 1756346982, 1669695351, -1106585982}, {2139519247, -1537217828, 2039254430}, 4023912865u, 862422071u, 3217145127u, {-1, 0}, 2227583925u, {-1, 0}, 205u, 34u, 1154570252u, 2513245028u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1013932492, -627526145, 1220628076}, 1083384746u, 3089648377u, {-1617855998, -1426247894, -334136218, 816457962, -1017310191, 1514117950}, {-2108031534, 27232067, -544972552}, 552759189u, 3441417141u, 4215632033u, {-1, 0}, 4286462761u, {-1, 0}, 164u, 67u, 2207215092u, 2819262316u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-469231361, 99018228, -229039528}, 341533553u, 2124059147u, {-1213765466, 214120991, 463279167, -1706049806, -542584966, 247097209}, {150580275, -1836743924, 2120637886}, 266939798u, 1629810651u, 1730266932u, {-1, 0}, 2804576823u, {-1, 0}, {order_issue_built_units, 0}, {-1, 939528816}, 4, {order_issue_built_defs, 0}, 3110362029u, 1u, 3107360592u, 1u, 0u, 411477259u, 2u, {1, 3}, 5868u, 1221836824u, {4, 4}, 36502u, 3728090235u, {4, 4}, 62664u, 2153143402u, {2, 4}, 54841u, 1670372375u, {2, 1}, 42977u, 3666140231u, {2, 3}, 36100u, 2589472483u, 4812746u, 8402577u, 4812746u, 156304u, 4812746u, 8537712u, 4812746u, 8438417u, 4812746u, 8442385u, 4812746u, 8394257u, 4812746u, 8451089u, 4812746u, 8446641u, {order_issue_built_motion, 256}, {order_issue_built_motion, 320}, {-1, 0}, {-1, 0}, {75618811, -932552028, 65714139}, {-1, -383854376, -1}, {509698046, 128475879, -947605308}, {order_issue_built_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_issue_built_game, 0}, {order_issue_built_kinds, 0}, {-1, 939642056}, 91, 98, 2, 1},
    {"seed 10000039", 2248386820u, 1u, {order_issue_built_units, 0}, {-1, 0}, {order_issue_built_points, 0}, 5u, 2605837425u, 0u, 1125040095u, {order_issue_built_points, 16}, {order_issue_built_points, 32}, 1u, {order_issue_built_motion, 0}, {-1, 0}, {-1, 0}, {-859841488, -805227988, 1054730446}, {order_issue_built_defs, 1352}, {order_issue_built_players, 0}, {order_issue_built_scripts, 0}, {order_issue_built_orders, 132}, 121u, 92u, 3373035480u, 2u, {order_issue_built_motion, 64}, {-1, 0}, {-1, 0}, {1494294369, 626868735, 557715086}, {order_issue_built_defs, 2028}, {order_issue_built_players, 256}, {order_issue_built_scripts, 8}, {-1, 0}, 209u, 16u, 2433600515u, 2u, 249u, 3957080876u, 344976562u, {-1, 0}, {order_issue_built_units, 0}, {-1, 0}, {order_issue_built_orders, 114}, {17232954, 18456566, 23891293}, 3071171950u, 3906454751u, {432649177, -639499264, -1255448943, 31140941, -301632796, 1264815048}, {3, 1612583623, -359473308}, 8451249u, 3352724444u, 0u, {-1, 0}, 3792439626u, {-1, 0}, 32u, 46u, 3028525738u, 3657882337u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {705016780, 334742450, 456358000}, 4086632366u, 511456606u, {-2111791211, -1415800580, 686002973, 176412157, 2008412547, -113549983}, {-1066290838, 1036894916, 926220750}, 1990050632u, 274735730u, 2447598789u, {-1, 0}, 1376580984u, {-1, 0}, 9u, 33u, 3114671573u, 965516219u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-175213050, 1385947009, 68586932}, 1638697956u, 3940418060u, {2037219107, 128448647, -295960740, -1481193724, -1785107121, -1104479305}, {-892270535, -1860311150, -1877369403}, 3616337589u, 18290840u, 2726910682u, {-1, 0}, 3013187667u, {-1, 0}, 90u, 61u, 198223974u, 3310388744u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1739355328, -810284262, -1808080303}, 3328469833u, 715175727u, {-1259575123, 113466993, -861645289, -1967902300, -1667871900, -358165831}, {785167073, -1433855095, -1225289259}, 3715065299u, 192330265u, 1519088739u, {-1, 0}, 3035021920u, {-1, 0}, 149u, 134u, 2451896387u, 2831107189u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1175013837, -1993665291, -1660033841}, 320246949u, 4056471780u, {-1336828850, -119821854, 823282993, 1849588747, -1772693932, -552438950}, {-1101658330, -1460799585, -706900336}, 3858247287u, 3873534956u, 3675153378u, {-1, 0}, 4181140283u, {-1, 0}, 243u, 160u, 1019069940u, 73660757u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {308673233, 181273998, -2054441327}, 2556692637u, 931340518u, {543616009, 1091694010, -394989879, -1072465921, 1937035689, -1049549783}, {1534766259, -747261083, -969073463}, 3508915579u, 2044313342u, 2395825757u, {-1, 0}, 1658600606u, {-1, 0}, 25u, 55u, 3217770552u, 256395422u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-852820525, -1064679429, -2032591903}, 285757267u, 78006114u, {1158039975, 175052926, -982174450, 424433764, -632112700, 539332945}, {-739183978, 2045303975, 771604153}, 3748701740u, 3172810038u, 1304821003u, {-1, 0}, 3203949337u, {-1, 0}, 212u, 133u, 2807546502u, 3219295653u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {614271822, 996523828, 485251029}, 1421944606u, 1954103023u, {658116765, -1072053463, -135299593, 308521535, -2085925875, -1350977000}, {-1620822363, 799266269, -166480527}, 2533847247u, 1523262528u, 4129576769u, {-1, 0}, 3846532551u, {-1, 0}, 153u, 84u, 863982949u, 3818956812u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {579549404, -142354284, 515032412}, 2234887248u, 659109359u, {1064204213, -1030930343, 978122330, 880502585, 1259406743, 534370438}, {-1108846942, 1354099388, 1369544173}, 10258435u, 2718480749u, 294468639u, {-1, 0}, 2011063320u, {-1, 0}, {order_issue_built_units, 0}, {-1, 939528816}, 5, {order_issue_built_defs, 0}, 3053162197u, 1u, 378481584u, 1u, 0u, 869292569u, 1u, {3, 3}, 62871u, 721398864u, {2, 1}, 10328u, 3802355238u, {4, 3}, 44374u, 3359524689u, {2, 1}, 47462u, 1825108466u, {2, 2}, 53412u, 1569258358u, {3, 1}, 35281u, 1055087442u, 4812746u, 46592u, 4812746u, 8422416u, 4812746u, 34432u, 4812746u, 42001u, 4812746u, 4689u, 4812746u, 45617u, 4812746u, 8549377u, 4812746u, 8406656u, {order_issue_built_motion, 256}, {order_issue_built_motion, 320}, {-1, 0}, {-1, 0}, {-1376313063, 1934662547, 1685830594}, {1103322832, 1, 2}, {0, 658541350, 1}, {order_issue_built_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_issue_built_game, 0}, {order_issue_built_kinds, 0}, {-1, 939642056}, 189, 96, 3, 1},
    {"seed 10000049", 1126144005u, 0u, {order_issue_built_units, 0}, {-1, 0}, {order_issue_built_points, 0}, 1u, 2211491083u, 1u, 0u, {-1, 0}, {order_issue_built_points, 32}, 257u, {-1, 0}, {order_issue_built_orders, 228}, {order_issue_built_orders, 114}, {549819299, -997792357, 512014753}, {order_issue_built_defs, 676}, {order_issue_built_players, 0}, {order_issue_built_scripts, 0}, {order_issue_built_orders, 474}, 107u, 44u, 688243956u, 2u, {order_issue_built_motion, 64}, {-1, 0}, {-1, 0}, {1873661770, 517499240, 1834578642}, {order_issue_built_defs, 676}, {order_issue_built_players, 256}, {order_issue_built_scripts, 8}, {-1, 0}, 220u, 211u, 3103939029u, 6u, 110u, 443967872u, 1065764419u, {order_issue_built_units, 0}, {-1, 0}, {-1, 0}, {order_issue_built_orders, 114}, {17755156, 33553386, 20135632}, 805829828u, 1014790763u, {-719766125, -1479558138, 1504038913, -1760183373, 739949506, 389679123}, {1, 953975673, -1093856480}, 8565488u, 2181588237u, 0u, {order_issue_built_orders, 342}, 1536805241u, {-1, 0}, 4u, 206u, 1860246636u, 3774603674u, {order_issue_built_units, 0}, {-1, 0}, {-1, 0}, {order_issue_built_orders, 228}, {24581317, 7187000, 15408760}, 1078096218u, 3276798894u, {-1149332525, 1234972017, 1249838696, -50842351, -1323864132, -1057425332}, {2, -480463346, -969616192}, 41040u, 1529181141u, 0u, {-1, 0}, 1588233786u, {-1, 0}, 5u, 200u, 502144565u, 456832323u, {order_issue_built_units, 0}, {-1, 0}, {-1, 0}, {order_issue_built_orders, 342}, {980581, 10148322, 11163785}, 3632399868u, 2676290978u, {656806522, 1213020430, 50158008, -1869895939, 1859841591, 1352589465}, {3, 1707485234, -1194905070}, 63056u, 1096087434u, 0u, {-1, 0}, 723440472u, {-1, 0}, 1u, 55u, 838242609u, 2579536827u, {-1, 0}, {order_issue_built_units, 0}, {-1, 0}, {order_issue_built_orders, 456}, {-744663250, 26563241, 10661984}, 4242620959u, 1090240910u, {562667659, -1501461849, 1282412653, -2117108429, -1555272985, -335339505}, {0, -710961445, -807908775}, 8528400u, 4259487037u, 0u, {-1, 0}, 1726491135u, {-1, 0}, 137u, 187u, 398777143u, 418238886u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-101623414, -1966182998, -1474638601}, 3238974101u, 1892915291u, {2026360663, -1535076383, 2044819263, -1211028676, -999641465, -1493512934}, {342336630, -36989886, 1731325827}, 49675907u, 429769265u, 2595088732u, {-1, 0}, 3611896191u, {-1, 0}, 204u, 8u, 631005146u, 1653495241u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1361896558, 2038863106, -805924175}, 2847354945u, 3092890718u, {-1701133609, -1698155177, 271710118, -161400764, -61616400, 876350198}, {422615207, 1319881493, -823693615}, 1150727855u, 3659591246u, 985725690u, {-1, 0}, 2523573909u, {-1, 0}, 105u, 245u, 3638803500u, 1135286399u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {876211597, 948002921, -2063265841}, 3143846801u, 2419151289u, {-87835654, 975903140, 2062094411, 1156307803, -812369925, 1678056078}, {767794596, -1869520513, 728054560}, 204396832u, 912057861u, 4179524139u, {-1, 0}, 4248510918u, {-1, 0}, 167u, 134u, 2324218898u, 3545460727u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1796719745, -479066878, -644839029}, 3700438715u, 2459977880u, {-304894623, -1752700258, 811065716, 1129967176, -1400180480, -1476689163}, {588017095, 2016381245, -1476011367}, 2038994290u, 268106945u, 1547463408u, {-1, 0}, 4246882913u, {-1, 0}, 150u, 139u, 2085787600u, 4223176708u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-558563368, 1756639391, 978542156}, 1657022113u, 605995145u, {2113687374, 1990942148, -1083589907, -1900052457, -1458129303, -2068932348}, {-1505203549, -929580403, -955864914}, 1350522183u, 3760909740u, 242835203u, {-1, 0}, 2528941103u, {-1, 0}, {order_issue_built_units, 0}, {-1, 939528816}, 6, {order_issue_built_defs, 0}, 502660791u, 1u, 1373056881u, 2u, 1u, 2538641200u, 3u, {2, 4}, 39009u, 862742667u, {3, 2}, 621u, 1549277792u, {4, 1}, 60691u, 2618597848u, {1, 1}, 6889u, 2265935081u, {4, 4}, 6616u, 3989475628u, {1, 1}, 17446u, 1004748602u, 4812746u, 8389632u, 4812746u, 8418497u, 4812746u, 8418944u, 4812746u, 8451633u, 4812746u, 42496u, 4812746u, 139777u, 4812746u, 37056u, 4812746u, 8392721u, {order_issue_built_motion, 256}, {order_issue_built_motion, 320}, {-1, 0}, {-1, 0}, {-782150022, -1906106867, 1509675868}, {-1284045990, -1, -2}, {-2, 369300225, -2}, {order_issue_built_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_issue_built_game, 0}, {order_issue_built_kinds, 0}, {-1, 939642056}, 285, 104, 4, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OrderIssueBuiltChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OrderIssueBuiltChange order_issue_built_changes[] = {
    {order_issue_built_orders, 228, 0x14},
    {order_issue_built_orders, 229, 0x28},
    {order_issue_built_orders, 230, 0x5f},
    {order_issue_built_orders, 232, 0x07},
    {order_issue_built_orders, 233, 0x00},
    {order_issue_built_orders, 234, 0x00},
    {order_issue_built_orders, 235, 0x00},
    {order_issue_built_orders, 236, 0x00},
    {order_issue_built_orders, 237, 0x00},
    {order_issue_built_orders, 238, 0xff},
    {order_issue_built_orders, 239, 0xff},
    {order_issue_built_orders, 240, 0xff},
    {order_issue_built_orders, 241, 0xff},
    {order_issue_built_orders, 246, 0xf4},
    {order_issue_built_orders, 247, 0x31},
    {order_issue_built_orders, 248, 0x5f},
    {order_issue_built_orders, 258, 0xe4},
    {order_issue_built_orders, 259, 0x13},
    {order_issue_built_orders, 261, 0x38},
    {order_issue_built_orders, 262, 0xec},
    {order_issue_built_orders, 263, 0x54},
    {order_issue_built_orders, 264, 0x59},
    {order_issue_built_orders, 265, 0xb9},
    {order_issue_built_orders, 266, 0xce},
    {order_issue_built_orders, 267, 0x3c},
    {order_issue_built_orders, 268, 0x57},
    {order_issue_built_orders, 269, 0xeb},
    {order_issue_built_orders, 270, 0x89},
    {order_issue_built_orders, 271, 0xaf},
    {order_issue_built_orders, 272, 0x11},
    {order_issue_built_orders, 273, 0x95},
    {order_issue_built_orders, 274, 0x00},
    {order_issue_built_orders, 275, 0x00},
    {order_issue_built_orders, 276, 0x00},
    {order_issue_built_orders, 277, 0x00},
    {order_issue_built_orders, 278, 0x00},
    {order_issue_built_orders, 279, 0x00},
    {order_issue_built_orders, 280, 0x00},
    {order_issue_built_orders, 281, 0x00},
    {order_issue_built_orders, 282, 0xf3},
    {order_issue_built_orders, 283, 0xfc},
    {order_issue_built_orders, 284, 0x41},
    {order_issue_built_orders, 285, 0x01},
    {order_issue_built_orders, 286, 0x6f},
    {order_issue_built_orders, 287, 0xeb},
    {order_issue_built_orders, 288, 0xe2},
    {order_issue_built_orders, 289, 0x46},
    {order_issue_built_orders, 290, 0x02},
    {order_issue_built_orders, 291, 0x00},
    {order_issue_built_orders, 292, 0x00},
    {order_issue_built_orders, 293, 0x00},
    {order_issue_built_orders, 294, 0x0a},
    {order_issue_built_orders, 295, 0xcc},
    {order_issue_built_orders, 296, 0x9f},
    {order_issue_built_orders, 297, 0x19},
    {order_issue_built_orders, 298, 0xfe},
    {order_issue_built_orders, 299, 0xff},
    {order_issue_built_orders, 300, 0xff},
    {order_issue_built_orders, 301, 0xff},
    {order_issue_built_orders, 302, 0xf9},
    {order_issue_built_orders, 303, 0xb8},
    {order_issue_built_orders, 304, 0x65},
    {order_issue_built_orders, 305, 0x17},
    {order_issue_built_orders, 306, 0x04},
    {order_issue_built_orders, 307, 0x00},
    {order_issue_built_orders, 308, 0x00},
    {order_issue_built_orders, 309, 0x00},
    {order_issue_built_orders, 310, 0x2a},
    {order_issue_built_orders, 311, 0xcb},
    {order_issue_built_orders, 312, 0xf9},
    {order_issue_built_orders, 313, 0x89},
    {order_issue_built_orders, 314, 0x00},
    {order_issue_built_orders, 315, 0x00},
    {order_issue_built_orders, 316, 0x00},
    {order_issue_built_orders, 317, 0x00},
    {order_issue_built_orders, 318, 0xc1},
    {order_issue_built_orders, 319, 0xb4},
    {order_issue_built_orders, 320, 0x80},
    {order_issue_built_orders, 321, 0x00},
    {order_issue_built_orders, 322, 0x18},
    {order_issue_built_orders, 323, 0xaf},
    {order_issue_built_orders, 324, 0xc7},
    {order_issue_built_orders, 325, 0xf4},
    {order_issue_built_orders, 326, 0x00},
    {order_issue_built_orders, 327, 0x00},
    {order_issue_built_orders, 328, 0x00},
    {order_issue_built_orders, 329, 0x00},
    {order_issue_built_orders, 334, 0x00},
    {order_issue_built_orders, 335, 0x00},
    {order_issue_built_orders, 336, 0x00},
    {order_issue_built_orders, 337, 0x00},
    {order_issue_built_orders, 433, 0x42},
    {order_issue_built_orders, 444, 0xac},
    {order_issue_built_orders, 445, 0x15},
    {order_issue_built_orders, 684, 0x14},
    {order_issue_built_orders, 685, 0x28},
    {order_issue_built_orders, 686, 0x5f},
    {order_issue_built_orders, 688, 0x03},
    {order_issue_built_orders, 689, 0x00},
    {order_issue_built_orders, 690, 0x00},
    {order_issue_built_orders, 691, 0x00},
    {order_issue_built_orders, 692, 0x00},
    {order_issue_built_orders, 693, 0x00},
    {order_issue_built_orders, 694, 0xff},
    {order_issue_built_orders, 695, 0xff},
    {order_issue_built_orders, 696, 0xff},
    {order_issue_built_orders, 697, 0xff},
    {order_issue_built_orders, 699, 0x10},
    {order_issue_built_orders, 701, 0x38},
    {order_issue_built_orders, 702, 0xf4},
    {order_issue_built_orders, 703, 0x31},
    {order_issue_built_orders, 704, 0x5f},
    {order_issue_built_orders, 714, 0xac},
    {order_issue_built_orders, 715, 0x15},
    {order_issue_built_orders, 717, 0x38},
    {order_issue_built_orders, 718, 0xfb},
    {order_issue_built_orders, 719, 0xd9},
    {order_issue_built_orders, 720, 0x81},
    {order_issue_built_orders, 721, 0x04},
    {order_issue_built_orders, 722, 0xa4},
    {order_issue_built_orders, 723, 0x62},
    {order_issue_built_orders, 724, 0x6a},
    {order_issue_built_orders, 725, 0xc8},
    {order_issue_built_orders, 726, 0xdb},
    {order_issue_built_orders, 727, 0xb7},
    {order_issue_built_orders, 728, 0xea},
    {order_issue_built_orders, 729, 0x03},
    {order_issue_built_orders, 730, 0x00},
    {order_issue_built_orders, 731, 0x00},
    {order_issue_built_orders, 732, 0x00},
    {order_issue_built_orders, 733, 0x00},
    {order_issue_built_orders, 734, 0x00},
    {order_issue_built_orders, 735, 0x00},
    {order_issue_built_orders, 736, 0x00},
    {order_issue_built_orders, 737, 0x00},
    {order_issue_built_orders, 738, 0xff},
    {order_issue_built_orders, 739, 0xff},
    {order_issue_built_orders, 740, 0xff},
    {order_issue_built_orders, 741, 0xff},
    {order_issue_built_orders, 742, 0xd8},
    {order_issue_built_orders, 743, 0xd8},
    {order_issue_built_orders, 744, 0x1e},
    {order_issue_built_orders, 745, 0xe9},
    {order_issue_built_orders, 746, 0xc4},
    {order_issue_built_orders, 747, 0xb0},
    {order_issue_built_orders, 748, 0x84},
    {order_issue_built_orders, 749, 0xc7},
    {order_issue_built_orders, 750, 0xfe},
    {order_issue_built_orders, 751, 0x5f},
    {order_issue_built_orders, 752, 0x61},
    {order_issue_built_orders, 753, 0x1e},
    {order_issue_built_orders, 754, 0xe7},
    {order_issue_built_orders, 755, 0x62},
    {order_issue_built_orders, 756, 0xa8},
    {order_issue_built_orders, 758, 0xff},
    {order_issue_built_orders, 759, 0xff},
    {order_issue_built_orders, 760, 0xff},
    {order_issue_built_orders, 761, 0xff},
    {order_issue_built_orders, 762, 0x04},
    {order_issue_built_orders, 763, 0x00},
    {order_issue_built_orders, 764, 0x00},
    {order_issue_built_orders, 765, 0x00},
    {order_issue_built_orders, 766, 0xa5},
    {order_issue_built_orders, 767, 0x27},
    {order_issue_built_orders, 768, 0x1a},
    {order_issue_built_orders, 769, 0xd4},
    {order_issue_built_orders, 770, 0x00},
    {order_issue_built_orders, 771, 0x00},
    {order_issue_built_orders, 772, 0x00},
    {order_issue_built_orders, 773, 0x00},
    {order_issue_built_orders, 774, 0x91},
    {order_issue_built_orders, 775, 0xd0},
    {order_issue_built_orders, 776, 0x80},
    {order_issue_built_orders, 777, 0x00},
    {order_issue_built_orders, 778, 0xad},
    {order_issue_built_orders, 779, 0x5b},
    {order_issue_built_orders, 780, 0x64},
    {order_issue_built_orders, 781, 0xb9},
    {order_issue_built_orders, 782, 0x00},
    {order_issue_built_orders, 783, 0x00},
    {order_issue_built_orders, 784, 0x00},
    {order_issue_built_orders, 785, 0x00},
    {order_issue_built_orders, 786, 0xc8},
    {order_issue_built_orders, 787, 0x14},
    {order_issue_built_orders, 789, 0x38},
    {order_issue_built_orders, 790, 0x00},
    {order_issue_built_orders, 791, 0x00},
    {order_issue_built_orders, 792, 0x00},
    {order_issue_built_orders, 793, 0x00},
    {order_issue_built_units, 96, 0xe4},
    {order_issue_built_units, 97, 0x13},
    {order_issue_built_units, 99, 0x38},
    {order_issue_built_orders, 228, 0x14},
    {order_issue_built_orders, 229, 0x28},
    {order_issue_built_orders, 230, 0x5f},
    {order_issue_built_orders, 232, 0x04},
    {order_issue_built_orders, 233, 0x00},
    {order_issue_built_orders, 234, 0x00},
    {order_issue_built_orders, 235, 0x00},
    {order_issue_built_orders, 236, 0x00},
    {order_issue_built_orders, 237, 0x00},
    {order_issue_built_orders, 238, 0xff},
    {order_issue_built_orders, 239, 0xff},
    {order_issue_built_orders, 240, 0xff},
    {order_issue_built_orders, 241, 0xff},
    {order_issue_built_orders, 243, 0x10},
    {order_issue_built_orders, 245, 0x38},
    {order_issue_built_orders, 246, 0xf4},
    {order_issue_built_orders, 247, 0x31},
    {order_issue_built_orders, 248, 0x5f},
    {order_issue_built_orders, 258, 0xe4},
    {order_issue_built_orders, 259, 0x13},
    {order_issue_built_orders, 261, 0x38},
    {order_issue_built_orders, 262, 0x19},
    {order_issue_built_orders, 263, 0x21},
    {order_issue_built_orders, 264, 0xf7},
    {order_issue_built_orders, 265, 0xad},
    {order_issue_built_orders, 266, 0x93},
    {order_issue_built_orders, 267, 0x9b},
    {order_issue_built_orders, 268, 0x50},
    {order_issue_built_orders, 269, 0x73},
    {order_issue_built_orders, 270, 0xc2},
    {order_issue_built_orders, 271, 0xbb},
    {order_issue_built_orders, 272, 0x7b},
    {order_issue_built_orders, 273, 0x64},
    {order_issue_built_orders, 274, 0x00},
    {order_issue_built_orders, 275, 0x00},
    {order_issue_built_orders, 276, 0x00},
    {order_issue_built_orders, 277, 0x00},
    {order_issue_built_orders, 278, 0x00},
    {order_issue_built_orders, 279, 0x00},
    {order_issue_built_orders, 280, 0x00},
    {order_issue_built_orders, 281, 0x00},
    {order_issue_built_orders, 282, 0x00},
    {order_issue_built_orders, 283, 0x00},
    {order_issue_built_orders, 284, 0x00},
    {order_issue_built_orders, 285, 0x00},
    {order_issue_built_orders, 286, 0x01},
    {order_issue_built_orders, 287, 0x00},
    {order_issue_built_orders, 288, 0x00},
    {order_issue_built_orders, 289, 0x00},
    {order_issue_built_orders, 290, 0x01},
    {order_issue_built_orders, 291, 0x00},
    {order_issue_built_orders, 292, 0x00},
    {order_issue_built_orders, 293, 0x00},
    {order_issue_built_orders, 294, 0xd0},
    {order_issue_built_orders, 295, 0x5e},
    {order_issue_built_orders, 296, 0xc3},
    {order_issue_built_orders, 297, 0x41},
    {order_issue_built_orders, 298, 0x26},
    {order_issue_built_orders, 299, 0x8b},
    {order_issue_built_orders, 300, 0x40},
    {order_issue_built_orders, 301, 0x27},
    {order_issue_built_orders, 302, 0x02},
    {order_issue_built_orders, 303, 0x00},
    {order_issue_built_orders, 304, 0x00},
    {order_issue_built_orders, 305, 0x00},
    {order_issue_built_orders, 306, 0x05},
    {order_issue_built_orders, 307, 0x00},
    {order_issue_built_orders, 308, 0x00},
    {order_issue_built_orders, 309, 0x00},
    {order_issue_built_orders, 310, 0x71},
    {order_issue_built_orders, 311, 0xec},
    {order_issue_built_orders, 312, 0x51},
    {order_issue_built_orders, 313, 0x9b},
    {order_issue_built_orders, 314, 0x00},
    {order_issue_built_orders, 315, 0x00},
    {order_issue_built_orders, 316, 0x00},
    {order_issue_built_orders, 317, 0x00},
    {order_issue_built_orders, 318, 0x51},
    {order_issue_built_orders, 319, 0x10},
    {order_issue_built_orders, 320, 0x80},
    {order_issue_built_orders, 321, 0x00},
    {order_issue_built_orders, 322, 0xd5},
    {order_issue_built_orders, 323, 0x8e},
    {order_issue_built_orders, 324, 0xfb},
    {order_issue_built_orders, 325, 0xb5},
    {order_issue_built_orders, 326, 0x00},
    {order_issue_built_orders, 327, 0x00},
    {order_issue_built_orders, 328, 0x00},
    {order_issue_built_orders, 329, 0x00},
    {order_issue_built_orders, 334, 0x00},
    {order_issue_built_orders, 335, 0x00},
    {order_issue_built_orders, 336, 0x00},
    {order_issue_built_orders, 337, 0x00},
    {order_issue_built_units, 100, 0x3a},
    {order_issue_built_units, 101, 0x15},
    {order_issue_built_units, 276, 0x63},
    {order_issue_built_orders, 119, 0x00},
    {order_issue_built_orders, 120, 0x00},
    {order_issue_built_orders, 121, 0x00},
    {order_issue_built_orders, 122, 0x00},
    {order_issue_built_orders, 123, 0x00},
    {order_issue_built_orders, 570, 0x14},
    {order_issue_built_orders, 571, 0x28},
    {order_issue_built_orders, 572, 0x5f},
    {order_issue_built_orders, 574, 0x05},
    {order_issue_built_orders, 575, 0x00},
    {order_issue_built_orders, 576, 0x00},
    {order_issue_built_orders, 577, 0x00},
    {order_issue_built_orders, 578, 0x00},
    {order_issue_built_orders, 579, 0x00},
    {order_issue_built_orders, 580, 0xff},
    {order_issue_built_orders, 581, 0xff},
    {order_issue_built_orders, 582, 0xff},
    {order_issue_built_orders, 583, 0xff},
    {order_issue_built_orders, 585, 0x10},
    {order_issue_built_orders, 587, 0x38},
    {order_issue_built_orders, 588, 0xf4},
    {order_issue_built_orders, 589, 0x31},
    {order_issue_built_orders, 590, 0x5f},
    {order_issue_built_orders, 600, 0x3a},
    {order_issue_built_orders, 601, 0x15},
    {order_issue_built_orders, 603, 0x38},
    {order_issue_built_orders, 604, 0x7a},
    {order_issue_built_orders, 605, 0x56},
    {order_issue_built_orders, 606, 0x61},
    {order_issue_built_orders, 607, 0xd1},
    {order_issue_built_orders, 608, 0x0d},
    {order_issue_built_orders, 609, 0x1e},
    {order_issue_built_orders, 610, 0x63},
    {order_issue_built_orders, 611, 0x8e},
    {order_issue_built_orders, 612, 0x5c},
    {order_issue_built_orders, 613, 0xd3},
    {order_issue_built_orders, 614, 0xfb},
    {order_issue_built_orders, 615, 0x59},
    {order_issue_built_orders, 616, 0x00},
    {order_issue_built_orders, 617, 0x00},
    {order_issue_built_orders, 618, 0x00},
    {order_issue_built_orders, 619, 0x00},
    {order_issue_built_orders, 620, 0x00},
    {order_issue_built_orders, 621, 0x00},
    {order_issue_built_orders, 622, 0x00},
    {order_issue_built_orders, 623, 0x00},
    {order_issue_built_orders, 624, 0x00},
    {order_issue_built_orders, 625, 0x00},
    {order_issue_built_orders, 626, 0x00},
    {order_issue_built_orders, 627, 0x00},
    {order_issue_built_orders, 628, 0x00},
    {order_issue_built_orders, 629, 0x00},
    {order_issue_built_orders, 630, 0x00},
    {order_issue_built_orders, 631, 0x00},
    {order_issue_built_orders, 632, 0x00},
    {order_issue_built_orders, 633, 0x00},
    {order_issue_built_orders, 634, 0x00},
    {order_issue_built_orders, 635, 0x00},
    {order_issue_built_orders, 636, 0x00},
    {order_issue_built_orders, 637, 0x00},
    {order_issue_built_orders, 638, 0x00},
    {order_issue_built_orders, 639, 0x00},
    {order_issue_built_orders, 640, 0x00},
    {order_issue_built_orders, 641, 0x00},
    {order_issue_built_orders, 642, 0x00},
    {order_issue_built_orders, 643, 0x00},
    {order_issue_built_orders, 644, 0x00},
    {order_issue_built_orders, 645, 0x00},
    {order_issue_built_orders, 646, 0x00},
    {order_issue_built_orders, 647, 0x00},
    {order_issue_built_orders, 648, 0x01},
    {order_issue_built_orders, 649, 0x00},
    {order_issue_built_orders, 650, 0x00},
    {order_issue_built_orders, 651, 0x00},
    {order_issue_built_orders, 652, 0x0b},
    {order_issue_built_orders, 653, 0xad},
    {order_issue_built_orders, 654, 0xd0},
    {order_issue_built_orders, 655, 0x83},
    {order_issue_built_orders, 656, 0x00},
    {order_issue_built_orders, 657, 0x00},
    {order_issue_built_orders, 658, 0x00},
    {order_issue_built_orders, 659, 0x00},
    {order_issue_built_orders, 660, 0x01},
    {order_issue_built_orders, 661, 0x20},
    {order_issue_built_orders, 662, 0x02},
    {order_issue_built_orders, 663, 0x00},
    {order_issue_built_orders, 664, 0xb7},
    {order_issue_built_orders, 665, 0xfe},
    {order_issue_built_orders, 666, 0xf5},
    {order_issue_built_orders, 667, 0x1d},
    {order_issue_built_orders, 668, 0x00},
    {order_issue_built_orders, 669, 0x00},
    {order_issue_built_orders, 670, 0x00},
    {order_issue_built_orders, 671, 0x00},
    {order_issue_built_orders, 672, 0x72},
    {order_issue_built_orders, 673, 0x13},
    {order_issue_built_orders, 675, 0x38},
    {order_issue_built_orders, 676, 0x00},
    {order_issue_built_orders, 677, 0x00},
    {order_issue_built_orders, 678, 0x00},
    {order_issue_built_orders, 679, 0x00},
};
enum OrderIssueBuiltCalled : uint8_t { order_issue_built_calls_alloc, order_issue_built_calls_free, order_issue_built_calls_signal, order_issue_built_calls_drop, order_issue_built_calls_choose, order_issue_built_calls_weapon, order_issue_built_calls_nearby, order_issue_built_calls_circle, order_issue_built_calls_ring, order_issue_built_calls_rect, order_issue_built_calls_replace, order_issue_built_calls_piece, order_issue_built_calls_handler, order_issue_built_calls_release, order_issue_built_calls_find, order_issue_built_calls_start, order_issue_built_calls_send, order_issue_built_calls_activity_start, order_issue_built_calls_activity_walk, order_issue_built_calls_activity_send, order_issue_built_calls_kind_name };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OrderIssueBuiltCall {
    OrderIssueBuiltCalled called{};
    uint8_t argument_count{};
    OrderIssueBuiltRef arguments[4]{};
    OrderIssueBuiltRef result{};
};
inline constexpr OrderIssueBuiltCall order_issue_built_calls[] = {
    {order_issue_built_calls_alloc, 1, {{-1, 114}}, {order_issue_built_orders, 228}},
    {order_issue_built_calls_free, 1, {{order_issue_built_orders, 228}}, {-1, 0}},
    {order_issue_built_calls_alloc, 1, {{-1, 114}}, {order_issue_built_orders, 684}},
    {order_issue_built_calls_alloc, 1, {{-1, 114}}, {order_issue_built_orders, 228}},
    {order_issue_built_calls_alloc, 1, {{-1, 114}}, {order_issue_built_orders, 570}},
    {order_issue_built_calls_drop, 2, {{order_issue_built_units, 0}, {-1, 0}}, {-1, 0}},
    {order_issue_built_calls_activity_start, 4, {{order_issue_built_scripts, 0}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {order_issue_built_calls_activity_send, 3, {{-1, 1373056881}, {-2, 0}, {-1, 4}}, {-1, 0}},
};
// End of reference cases mgptrwgrjt.
// clang-format on

// clang-format off
// Reference cases, generated: set vqnrzxgxmx, 22 cases. Do not edit by hand.
enum SimIssuePickupBuffer : int8_t { sim_issue_pickup_units, sim_issue_pickup_orders, sim_issue_pickup_game, sim_issue_pickup_players, sim_issue_pickup_defs, sim_issue_pickup_kinds, sim_issue_pickup_motion, sim_issue_pickup_points, sim_issue_pickup_goal_object, sim_issue_pickup_goals, sim_issue_pickup_scripts, sim_issue_pickup_names, sim_issue_pickup_choices };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SimIssuePickupRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SimIssuePickupCase {
    const char* name{};
    uint32_t kind{};
    uint32_t search{};
    uint32_t queue_mode{};
    SimIssuePickupRef unit{};
    SimIssuePickupRef target{};
    SimIssuePickupRef position{};
    uint32_t type_index{};
    uint32_t extra{};
    uint32_t keep{};
    uint32_t footprint{};
    uint16_t units_u0_slot{};
    SimIssuePickupRef units_u0_motion{};
    SimIssuePickupRef units_u0_node{};
    SimIssuePickupRef units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    SimIssuePickupRef units_u0_def{};
    SimIssuePickupRef units_u0_seat{};
    SimIssuePickupRef units_u0_script{};
    SimIssuePickupRef units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    SimIssuePickupRef units_u1_motion{};
    SimIssuePickupRef units_u1_node{};
    SimIssuePickupRef units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    SimIssuePickupRef units_u1_def{};
    SimIssuePickupRef units_u1_seat{};
    SimIssuePickupRef units_u1_script{};
    SimIssuePickupRef units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    SimIssuePickupRef orders_o1_bound{};
    SimIssuePickupRef orders_o1_target{};
    SimIssuePickupRef orders_o1_link_next{};
    SimIssuePickupRef orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    SimIssuePickupRef orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    SimIssuePickupRef orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    SimIssuePickupRef orders_o2_bound{};
    SimIssuePickupRef orders_o2_target{};
    SimIssuePickupRef orders_o2_link_next{};
    SimIssuePickupRef orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    SimIssuePickupRef orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    SimIssuePickupRef orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    SimIssuePickupRef orders_o3_bound{};
    SimIssuePickupRef orders_o3_target{};
    SimIssuePickupRef orders_o3_link_next{};
    SimIssuePickupRef orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    SimIssuePickupRef orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    SimIssuePickupRef orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    SimIssuePickupRef orders_o4_bound{};
    SimIssuePickupRef orders_o4_target{};
    SimIssuePickupRef orders_o4_link_next{};
    SimIssuePickupRef orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    SimIssuePickupRef orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    SimIssuePickupRef orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    SimIssuePickupRef orders_o5_bound{};
    SimIssuePickupRef orders_o5_target{};
    SimIssuePickupRef orders_o5_link_next{};
    SimIssuePickupRef orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    SimIssuePickupRef orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    SimIssuePickupRef orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    SimIssuePickupRef orders_o6_bound{};
    SimIssuePickupRef orders_o6_target{};
    SimIssuePickupRef orders_o6_link_next{};
    SimIssuePickupRef orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    SimIssuePickupRef orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    SimIssuePickupRef orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    SimIssuePickupRef orders_o7_bound{};
    SimIssuePickupRef orders_o7_target{};
    SimIssuePickupRef orders_o7_link_next{};
    SimIssuePickupRef orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    SimIssuePickupRef orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    SimIssuePickupRef orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    SimIssuePickupRef orders_o8_bound{};
    SimIssuePickupRef orders_o8_target{};
    SimIssuePickupRef orders_o8_link_next{};
    SimIssuePickupRef orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    SimIssuePickupRef orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    SimIssuePickupRef orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    SimIssuePickupRef orders_o9_bound{};
    SimIssuePickupRef orders_o9_target{};
    SimIssuePickupRef orders_o9_link_next{};
    SimIssuePickupRef orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    SimIssuePickupRef orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    SimIssuePickupRef orders_o9_tail_b{};
    SimIssuePickupRef game_unit_begin{};
    SimIssuePickupRef game_unit_end{};
    int32_t game_def_count{};
    SimIssuePickupRef game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    SimIssuePickupRef motion_m0_object{};
    SimIssuePickupRef motion_m1_object{};
    SimIssuePickupRef motion_m0_goal{};
    SimIssuePickupRef motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    SimIssuePickupRef goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    SimIssuePickupRef game_pointer{};
    SimIssuePickupRef kind_table{};
    SimIssuePickupRef kind_table_end{};
    uint8_t result{};
    /// Index into sim_issue_pickup_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sim_issue_pickup_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SimIssuePickupCase sim_issue_pickup_cases[] = {
    {"seed 11000036", 3473287685u, 0u, 0u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 312}, {sim_issue_pickup_points, 0}, 3u, 2173169858u, 0u, 0u, 1u, {sim_issue_pickup_motion, 0}, {-1, 0}, {-1, 0}, {314636574, -1316699633, 291760973}, {sim_issue_pickup_defs, 1352}, {sim_issue_pickup_players, 0}, {sim_issue_pickup_scripts, 0}, {-1, 0}, 171u, 83u, 151185481u, 2u, {sim_issue_pickup_motion, 64}, {-1, 0}, {-1, 0}, {1080142343, -787520905, -1787689417}, {sim_issue_pickup_defs, 3380}, {sim_issue_pickup_players, 256}, {sim_issue_pickup_scripts, 8}, {sim_issue_pickup_orders, 132}, 237u, 165u, 3507424519u, 5u, 196u, 1158244569u, 1784538832u, {-1, 0}, {sim_issue_pickup_units, 312}, {-1, 0}, {sim_issue_pickup_orders, 114}, {24296877, 15347500, 33236947}, 3127304339u, 2833434249u, {-163558256, 93609049, 1308119446, -1097008109, 47128348, -995025206}, {4, -42341437, -1069771869}, 164449u, 1216633652u, 0u, {-1, 0}, 3216368229u, {-1, 0}, 154u, 147u, 3688341006u, 719260325u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1158536352, 760601039, 1541549529}, 3581500501u, 545515180u, {-694200217, -1880657042, 1356527307, -831412086, -1754123654, -157399452}, {-200675091, -2003662585, -269304290}, 3189072582u, 1543034848u, 1637489442u, {-1, 0}, 2100756989u, {-1, 0}, 89u, 150u, 57374710u, 3743786684u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {363887589, 1129711331, -221330458}, 2096152927u, 4290344306u, {-201530663, -1688644534, -1948657438, -1468149632, 1607921526, -986340566}, {1531685826, -397645893, -203585242}, 500458266u, 2807698401u, 1106145074u, {-1, 0}, 218451958u, {-1, 0}, 235u, 69u, 306096878u, 721560255u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-2048174155, 212698971, 881956472}, 3448520631u, 86354890u, {-1144336540, -1495142249, -2036809426, 1226080368, -95980707, -1850216405}, {-1712957006, 148253594, 2030347336}, 1547141966u, 664582465u, 2787959419u, {-1, 0}, 1980790282u, {-1, 0}, 34u, 56u, 2694415202u, 2386880536u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {2075907803, 762739467, -1594217984}, 1391543165u, 692394098u, {-1020741705, 1847170648, -964313583, 1504932082, -1039642716, -1268129510}, {-2129247521, 1627212121, -216548366}, 2304164102u, 2142445085u, 2456204421u, {-1, 0}, 3660638526u, {-1, 0}, 21u, 75u, 422416317u, 3012886992u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1716390119, 1292227214, 500780452}, 3117884882u, 4039387108u, {-215276808, 2046378242, 1794905134, -414342574, 872329713, 1574732081}, {1923235404, -1742783527, -1813993205}, 1592837899u, 2216756323u, 822866069u, {-1, 0}, 2889323577u, {-1, 0}, 65u, 228u, 2675536853u, 2440225236u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1682499952, 1438412195, -654027449}, 641666737u, 985720293u, {-369717829, 813679355, -868738165, 644520399, -549769306, -482743583}, {315695027, 365658912, -799437033}, 3604539018u, 2335289934u, 310227634u, {-1, 0}, 559920199u, {-1, 0}, 44u, 214u, 1077078036u, 3141318412u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1770447454, 208531396, -2093754674}, 3299290459u, 8906365u, {1968124793, -148174903, 1839196192, -2081444403, -1131353562, -1688526004}, {426329717, 89664102, 42575852}, 4176717334u, 169157070u, 1807379928u, {-1, 0}, 3861816792u, {-1, 0}, 210u, 238u, 3700124267u, 2299265928u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {652075510, -963707801, 960498726}, 543086788u, 2474805639u, {-1796009186, 612737686, -1976404643, 1471108401, 472669461, 1717070994}, {310982551, -1157465878, 2012683845}, 331448090u, 3093692523u, 1962989470u, {-1, 0}, 2442603655u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 939528816}, 0, {sim_issue_pickup_defs, 0}, 3948809546u, 1u, 2425471416u, 1u, 1u, 1948075104u, 2u, {1, 1}, 9205u, 1320447784u, {1, 2}, 3061u, 714041359u, {3, 1}, 38292u, 441538656u, {1, 2}, 55478u, 299577338u, {3, 3}, 55721u, 3713589467u, {4, 1}, 19687u, 1754200256u, 4812746u, 8410833u, 4812746u, 36865u, 4812746u, 8418849u, 4812746u, 8396800u, 4812746u, 8402529u, 4812746u, 8405696u, 4812746u, 8393745u, 4812746u, 8431200u, {sim_issue_pickup_motion, 256}, {sim_issue_pickup_motion, 320}, {-1, 0}, {-1, 0}, {-397834386, -870232900, 1398895239}, {0, 0, 0}, {0, 0, 0}, {sim_issue_pickup_goal_object, 16}, 4812748u, 5u, 201u, 3u, 0u, 0u, {sim_issue_pickup_game, 0}, {sim_issue_pickup_kinds, 0}, {-1, 939642056}, 0u, 0, 200, 0, 5},
    {"seed 11000043", 1331087877u, 515331113u, 1u, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_points, 0}, 4u, 2996947398u, 0u, 0u, 257u, {-1, 0}, {-1, 0}, {-1, 0}, {41545265, -934941650, -842871026}, {sim_issue_pickup_defs, 2028}, {sim_issue_pickup_players, 0}, {sim_issue_pickup_scripts, 0}, {-1, 0}, 161u, 133u, 3775915171u, 2u, {sim_issue_pickup_motion, 64}, {-1, 0}, {-1, 0}, {1550637182, 722207279, -1031846165}, {sim_issue_pickup_defs, 0}, {sim_issue_pickup_players, 256}, {sim_issue_pickup_scripts, 8}, {-1, 0}, 101u, 178u, 1896651659u, 4u, 160u, 2461812465u, 1445417858u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 114}, {32297610, 31241069, 13767317}, 1357793357u, 2769499006u, {-1393636672, -1016532101, 2113422072, -1052213941, 315506011, 2042874569}, {0, 1953382567, 858074586}, 62513u, 201905115u, 0u, {-1, 0}, 3624182946u, {-1, 0}, 148u, 72u, 1977391536u, 1001894501u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1922426776, 45520331, -772004788}, 4223946806u, 1234678327u, {1173403199, 903383844, -1287702982, -353123322, -602215713, -1452800609}, {-1834115278, 137510263, -1140609639}, 4289577313u, 3082393217u, 676819605u, {-1, 0}, 112427895u, {-1, 0}, 57u, 17u, 314385772u, 1947153124u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-668171667, 1145163261, -1036766398}, 3486940396u, 154428905u, {883548813, 401643729, -1715605980, -1420361960, -502436606, -1173598124}, {819970743, -643721069, -1128123254}, 2956082627u, 114222790u, 2564764269u, {-1, 0}, 2898725284u, {-1, 0}, 253u, 81u, 3680137431u, 1029411991u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1226621677, -110656557, 715197693}, 1827374370u, 2511776677u, {1485263684, -283194285, -469609415, 2116111387, -1545404790, 2051789555}, {44297689, -1677281035, 673157721}, 2429497619u, 2873108165u, 1552085033u, {-1, 0}, 1383988266u, {-1, 0}, 22u, 135u, 3001500936u, 311127371u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1687918182, -592218991, -167723615}, 3609805339u, 304212078u, {-894713608, -467161630, 585580751, -1792642128, 828087576, 502214884}, {-2054525251, -1008142093, 1109927816}, 2650380388u, 1885121758u, 1562696093u, {-1, 0}, 83118166u, {-1, 0}, 137u, 98u, 3547951770u, 1482935791u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {437886208, 512275036, 279310749}, 2086067222u, 1566421116u, {-2128937099, 7483887, -1884181560, -472505556, -775573931, -437733870}, {-1770291353, -882141652, -1939401317}, 3025935569u, 3473064306u, 1924503140u, {-1, 0}, 3478633816u, {-1, 0}, 230u, 140u, 3949861819u, 724867415u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1143304616, -1473343152, 982590994}, 3560853083u, 2740008065u, {1038850625, -1697628400, 997998761, -565306691, -1104203247, 1439365831}, {1490153038, -971275134, 1744332583}, 143320969u, 3674626868u, 477803396u, {-1, 0}, 189318817u, {-1, 0}, 143u, 71u, 1217075943u, 1361710732u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {260790481, -155706951, 1147612350}, 2682729606u, 1468977053u, {1104690371, -1907391613, -1178317028, 886912751, -770481649, 1946778086}, {1032264700, 31876224, 1672889691}, 3367201397u, 441354731u, 2768373266u, {-1, 0}, 1573300914u, {-1, 0}, 186u, 131u, 1222992768u, 1983326346u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-136183239, 1124746379, 2029980038}, 2688493889u, 3891417738u, {432787259, 1707047565, -683843398, 510245071, 125420183, -632513214}, {1971048368, -1657473226, 2039803199}, 1650236390u, 3575926198u, 3469138975u, {-1, 0}, 3185828125u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 939528816}, 0, {sim_issue_pickup_defs, 0}, 2305762563u, 1u, 1549508949u, 2u, 1u, 2160160679u, 2u, {4, 4}, 12504u, 193920669u, {1, 2}, 16024u, 3777911642u, {3, 1}, 47173u, 3082827372u, {1, 4}, 61721u, 1893673118u, {4, 4}, 6203u, 1226856097u, {1, 2}, 43800u, 1742458019u, 4812746u, 36992u, 4812746u, 8425584u, 4812746u, 165505u, 4812746u, 8406673u, 4812746u, 62128u, 4812746u, 168129u, 4812746u, 38449u, 4812746u, 8414913u, {sim_issue_pickup_motion, 256}, {sim_issue_pickup_motion, 320}, {-1, 0}, {-1, 0}, {-199646321, -848538405, -1189743840}, {0, 0, 0}, {0, 0, 0}, {sim_issue_pickup_goal_object, 16}, 4812748u, 200u, 201u, 1u, 0u, 0u, {sim_issue_pickup_game, 0}, {sim_issue_pickup_kinds, 0}, {-1, 939642056}, 0u, 200, 96, 5, 3},
    {"seed 11000047", 3680630785u, 37437113u, 0u, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_points, 0}, 4u, 1470185192u, 1806936841u, 0u, 1u, {sim_issue_pickup_motion, 0}, {-1, 0}, {-1, 0}, {-1502131985, -1573166054, 430975878}, {sim_issue_pickup_defs, 1352}, {sim_issue_pickup_players, 0}, {sim_issue_pickup_scripts, 0}, {-1, 0}, 76u, 119u, 3640672401u, 258u, {-1, 0}, {-1, 0}, {-1, 0}, {-2042080400, 149207299, 1733708481}, {sim_issue_pickup_defs, 2704}, {sim_issue_pickup_players, 256}, {sim_issue_pickup_scripts, 8}, {sim_issue_pickup_orders, 132}, 38u, 215u, 2952888438u, 5u, 80u, 2866351397u, 3838360505u, {-1, 0}, {sim_issue_pickup_units, 312}, {-1, 0}, {sim_issue_pickup_orders, 114}, {13942443, 15994195, 7163741}, 2787170278u, 659912840u, {-2134660630, 1244459445, 1465732280, 663505021, 2129942716, 1234693101}, {2, -1835157307, -1792783641}, 14001u, 3900291549u, 0u, {-1, 0}, 923580924u, {-1, 0}, 254u, 102u, 513483007u, 706431517u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {675397009, -511582360, -1745159778}, 3521307322u, 990472288u, {-693563614, 518759428, 654915345, 1015671652, 1028135254, -231077241}, {-566438542, -691777445, -986916420}, 2641731729u, 93655138u, 1421440622u, {-1, 0}, 887480788u, {-1, 0}, 219u, 11u, 1185508643u, 178924549u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1434461808, 2029246454, 1135593712}, 3968016552u, 2589653123u, {1813364454, -1561627838, 1558836579, 720448609, -522424257, -1246802670}, {-576110188, 1189924985, 1083203336}, 626928816u, 4190357076u, 2687098064u, {-1, 0}, 3988893737u, {-1, 0}, 171u, 204u, 2632269603u, 1529419459u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1205341531, -2011528670, -745836627}, 1907131090u, 3743479561u, {-101233975, 90321246, 712232890, 588278136, -372198777, 260408743}, {1494646239, 1125582761, -542327464}, 1223995963u, 147067170u, 3605175826u, {-1, 0}, 556993730u, {-1, 0}, 119u, 19u, 427916195u, 3897891833u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {778687468, -1767938778, 1028169563}, 4208912714u, 3640716433u, {1455912408, -1208412890, 1055813256, -1797392905, 1711478790, -1518826905}, {850542557, -595785127, -604730238}, 117039024u, 2633492439u, 1638649329u, {-1, 0}, 447340187u, {-1, 0}, 230u, 191u, 4177312560u, 2630554461u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {716787117, 1653696843, -1195508617}, 3780174382u, 1606338596u, {1375429721, -1820653887, -2016887536, -1657515643, -140789017, -1742452220}, {1039963254, 1093827119, -1065074796}, 2846169551u, 1493396641u, 2793245610u, {-1, 0}, 4128294382u, {-1, 0}, 184u, 34u, 1070718362u, 2284939979u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {140728223, 813718583, 1540527924}, 800482926u, 2348887475u, {-1621871512, 587081732, 405120155, 979684032, -995102562, 1832490432}, {-1346962944, 1848544539, 1312549245}, 1369329175u, 2478875929u, 1796936616u, {-1, 0}, 615314687u, {-1, 0}, 38u, 121u, 3092051071u, 4272153822u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-986391166, -1911362880, -1172639803}, 463846068u, 849278317u, {1784106484, -19395584, 341181996, 1190027461, -735694210, 1599509002}, {803538081, 1633484857, -367898092}, 2856371644u, 3960767527u, 4003141519u, {-1, 0}, 20743930u, {-1, 0}, 107u, 212u, 1487905027u, 1031634884u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1036818874, 1904596571, -1567314820}, 3565013457u, 3317444914u, {818958111, 524665670, 1116162768, -796985090, -481896818, 192299749}, {-1501893264, -2126085158, 1988133828}, 3120441272u, 3693756092u, 3829635842u, {-1, 0}, 1934721779u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 939528816}, 1, {sim_issue_pickup_defs, 0}, 1538293556u, 1u, 725861385u, 1u, 1u, 520385931u, 2u, {2, 2}, 3680u, 2803824497u, {3, 2}, 5430u, 2838271735u, {4, 2}, 29291u, 3859415272u, {1, 3}, 13300u, 2398132322u, {3, 1}, 49666u, 2672591564u, {1, 2}, 52800u, 1357343292u, 4812746u, 12944u, 4812746u, 705u, 4812746u, 29329u, 4812746u, 8447617u, 4812746u, 8438481u, 4812746u, 8548865u, 4812746u, 189584u, 4812746u, 20512u, {sim_issue_pickup_motion, 256}, {sim_issue_pickup_motion, 320}, {-1, 0}, {-1, 0}, {36728194, -8035838, 728004576}, {0, 0, 0}, {0, 0, 0}, {sim_issue_pickup_goal_object, 16}, 4812748u, 200u, 201u, 5u, 0u, 0u, {sim_issue_pickup_game, 0}, {sim_issue_pickup_kinds, 0}, {-1, 939642056}, 0u, 296, 96, 8, 3},
    {"seed 11000055", 3887658243u, 0u, 0u, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_points, 0}, 4u, 3578603296u, 0u, 0u, 257u, {sim_issue_pickup_motion, 0}, {sim_issue_pickup_orders, 228}, {sim_issue_pickup_orders, 114}, {835809988, -290038528, -2015379733}, {sim_issue_pickup_defs, 0}, {sim_issue_pickup_players, 0}, {sim_issue_pickup_scripts, 0}, {sim_issue_pickup_orders, 246}, 89u, 11u, 150995385u, 2u, {sim_issue_pickup_motion, 64}, {-1, 0}, {-1, 0}, {1991658006, 1097754732, 1467901}, {sim_issue_pickup_defs, 2028}, {sim_issue_pickup_players, 256}, {sim_issue_pickup_scripts, 8}, {sim_issue_pickup_orders, 360}, 221u, 167u, 2164493077u, 1u, 204u, 3608415436u, 2268681930u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 114}, {26788743, 31698343, 31346107}, 4278674767u, 1719607192u, {872937118, -1872876172, -337611252, 1091639068, 497449541, -1892100750}, {3, -912818314, -380885750}, 140400u, 1304817774u, 0u, {-1, 0}, 2327935178u, {-1, 0}, 0u, 133u, 1270661605u, 2743143557u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_orders, 228}, {26675293, 1082926, 26080547}, 2439444975u, 2235360898u, {611968244, 67795047, 735117668, 1951209434, 7449761, -1990763469}, {5, -1429351392, 426925188}, 8405585u, 1466120968u, 0u, {-1, 0}, 809910825u, {-1, 0}, 5u, 90u, 4241785712u, 4226044111u, {-1, 0}, {sim_issue_pickup_units, 312}, {-1, 0}, {sim_issue_pickup_orders, 342}, {23867916, 32307070, 13121284}, 1932881424u, 1518603u, {1464985280, 447984516, -190596795, -220182400, -2047436168, -2121296476}, {1, -427779225, 1215050673}, 57904u, 3933137566u, 0u, {-1, 0}, 3499823360u, {-1, 0}, 75u, 2u, 3683346591u, 1703061939u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {640609481, -1925082286, 1515852839}, 50458952u, 2553615452u, {1836034403, -1875694334, 1207037611, 1051903129, -1575278935, 520281102}, {-723191889, 137848391, 2063692600}, 4188891371u, 3266606291u, 3387451972u, {-1, 0}, 1353812628u, {-1, 0}, 197u, 11u, 2210476686u, 394569862u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-804188084, -1325022912, 747994902}, 3985124109u, 4124446809u, {-864527017, 1032391038, -2004999539, -908380198, 1260661002, 245681928}, {2146767338, 1691344590, 2111601125}, 2935271989u, 787727340u, 2269347275u, {-1, 0}, 4155989878u, {-1, 0}, 26u, 206u, 1414322222u, 644255434u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {4790197, 1967881130, 1576591381}, 2125889000u, 2423228621u, {1337267894, 1092067559, 342382114, -886097932, -1746566500, -780912217}, {-1637965209, 140413614, -126885045}, 2228660296u, 1781503047u, 2353019540u, {-1, 0}, 3914144957u, {-1, 0}, 208u, 9u, 160477675u, 3927316893u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {227544303, -1917798455, -227371059}, 2984744584u, 635458931u, {-964003756, -1181274604, -689600514, -1521161581, 953435280, -1199207725}, {841099708, -1784163082, -2011345366}, 450610694u, 561895019u, 3987705299u, {-1, 0}, 2661914873u, {-1, 0}, 98u, 81u, 2975656386u, 2700296688u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-781609130, -1813515145, -1068664157}, 2352777423u, 3112807933u, {184497958, 1869325387, 1740373754, 351464392, 2029137581, -1714055170}, {1315049227, -1150582, 171574725}, 450007044u, 1385478605u, 1879185531u, {-1, 0}, 1386307165u, {-1, 0}, 232u, 239u, 3451496143u, 3580327327u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1095075541, -1032544934, 1780564757}, 171672756u, 789185954u, {-1737474595, 1722914104, -691971757, 1082372966, -352163279, 1858550643}, {-1131746489, -575861386, -58876521}, 3055817840u, 2716584581u, 3487292888u, {-1, 0}, 946895592u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 939528816}, 6, {sim_issue_pickup_defs, 0}, 64375401u, 1u, 3051254388u, 2u, 1u, 1714693781u, 2u, {1, 4}, 56873u, 3191343910u, {3, 3}, 23037u, 1059267734u, {2, 2}, 46666u, 3492884060u, {2, 2}, 33607u, 3914812328u, {4, 2}, 21167u, 3295373702u, {4, 3}, 49924u, 3965849956u, 4812746u, 36912u, 4812746u, 8406033u, 4812746u, 32864u, 4812746u, 8389152u, 4812746u, 8393952u, 4812746u, 57856u, 4812746u, 8413313u, 4812746u, 8402049u, {sim_issue_pickup_motion, 256}, {sim_issue_pickup_motion, 320}, {-1, 0}, {-1, 0}, {1775164835, -1049305815, 27129123}, {0, 0, 0}, {0, 0, 0}, {sim_issue_pickup_goal_object, 16}, 4812748u, 200u, 201u, 1u, 0u, 0u, {sim_issue_pickup_game, 0}, {sim_issue_pickup_kinds, 0}, {-1, 939642056}, 0u, 392, 98, 11, 4},
    {"seed 11000057", 3153288963u, 0u, 0u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 312}, {sim_issue_pickup_points, 0}, 1u, 90372797u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 114}, {-736266523, 586980133, -2104222007}, {sim_issue_pickup_defs, 2028}, {sim_issue_pickup_players, 0}, {sim_issue_pickup_scripts, 0}, {-1, 0}, 110u, 26u, 3489744842u, 2u, {-1, 0}, {-1, 0}, {-1, 0}, {-1643681912, 742228115, 433749508}, {sim_issue_pickup_defs, 676}, {sim_issue_pickup_players, 256}, {sim_issue_pickup_scripts, 8}, {sim_issue_pickup_orders, 246}, 161u, 207u, 3774967112u, 6u, 110u, 2762647533u, 4206397190u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 312}, {-1, 0}, {sim_issue_pickup_orders, 114}, {20472247, 1751719552, 32235171}, 3497394916u, 360436945u, {-1814452479, 1073956669, 880450223, -2100924872, -1356300616, -1088752089}, {0, 815062685, -1012773634}, 8582368u, 2512610962u, 0u, {-1, 0}, 3678017882u, {-1, 0}, 5u, 30u, 1171424556u, 3147742517u, {-1, 0}, {sim_issue_pickup_units, 312}, {sim_issue_pickup_orders, 132}, {sim_issue_pickup_orders, 228}, {24490932, 26675910, 116847}, 1422299113u, 575030260u, {-1389466648, 1782064097, -1497191261, -1719659512, -81106808, 1901936949}, {2, -2097681179, -1845159600}, 8400929u, 1081411828u, 0u, {-1, 0}, 3423924321u, {-1, 0}, 66u, 89u, 4029084515u, 3877244038u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {2010736547, 1049128085, 1346401816}, 2397598329u, 2487572330u, {-341241858, -2138836875, 791202131, -162203630, 1132927897, -1099360381}, {229507367, 2094693282, 1181379797}, 1978264717u, 1198882449u, 4232213122u, {-1, 0}, 4032764651u, {-1, 0}, 42u, 174u, 3352870274u, 3715769206u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1149153156, -1604481061, 628753928}, 3537743477u, 2239005308u, {-1302719295, -393488224, -529679217, -1468884655, -1874830499, -27430968}, {657229146, 1198804409, 379736536}, 3484847380u, 3700703710u, 3243956905u, {-1, 0}, 3690545774u, {-1, 0}, 52u, 50u, 3602879536u, 2735293356u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-454278062, -526352831, 40703829}, 2960852438u, 3371441014u, {952445403, 574546852, 923372705, -718777841, 844262107, -1641046337}, {-755941341, -1537280391, 682396945}, 2563818326u, 2549228139u, 2757385524u, {-1, 0}, 275379082u, {-1, 0}, 70u, 4u, 582631642u, 1049068746u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {231398245, -2106829066, 518047567}, 3341659435u, 597064079u, {2019169372, 1625337780, -673926433, 1885417752, -1644077799, 31907528}, {-1647720137, 956306240, 1449775220}, 3767250599u, 1052738824u, 230859495u, {-1, 0}, 1783868200u, {-1, 0}, 211u, 239u, 3651812829u, 1546356853u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1987911161, 1838117926, -495631933}, 65902661u, 2890491607u, {-1830087330, -128646466, 1482635615, 1373919813, -1891732109, 1939243739}, {-629418851, -1108559415, 1885608131}, 2633772765u, 1037552526u, 1349210749u, {-1, 0}, 2126054031u, {-1, 0}, 155u, 10u, 1228802255u, 2362586972u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1929143744, 926370245, 536829570}, 1908667957u, 4021249879u, {1811241045, -552821398, -660693894, 1764419506, -1907681572, 2123166228}, {-116503533, 554352373, -1404004737}, 1836715824u, 3206493886u, 1624477978u, {-1, 0}, 1290523682u, {-1, 0}, 181u, 129u, 3744275760u, 3991883221u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1897394145, 295533354, 1643441814}, 2028748837u, 3992687217u, {1762281675, 578035842, 1793213872, 1759430618, -1264703800, 2024063883}, {-93343807, -43611830, -1514917171}, 1583211611u, 3087553328u, 4289678055u, {-1, 0}, 3364328030u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 939528816}, 5, {sim_issue_pickup_defs, 0}, 1193906468u, 0u, 2823315803u, 2u, 1u, 156491691u, 2u, {1, 4}, 36330u, 645290488u, {2, 3}, 61414u, 1638219888u, {4, 1}, 63510u, 1615225604u, {2, 1}, 1826u, 4053254683u, {1, 4}, 55197u, 234530200u, {4, 2}, 62133u, 1369812207u, 4812746u, 8529040u, 4812746u, 8393248u, 4812746u, 1040u, 4812746u, 8429696u, 4812746u, 8394240u, 4812746u, 45152u, 4812746u, 8434865u, 4812746u, 8568833u, {sim_issue_pickup_motion, 256}, {sim_issue_pickup_motion, 320}, {-1, 0}, {-1, 0}, {-2049180387, -1250155519, 243237663}, {0, 0, 0}, {0, 0, 0}, {sim_issue_pickup_goal_object, 16}, 4812748u, 200u, 3u, 2u, 0u, 0u, {sim_issue_pickup_game, 0}, {sim_issue_pickup_kinds, 0}, {-1, 939642056}, 0u, 490, 187, 15, 8},
    {"seed 11000058", 926701831u, 3081157893u, 1u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 312}, {-1, 0}, 5u, 3012003526u, 0u, 0u, 257u, {sim_issue_pickup_motion, 0}, {sim_issue_pickup_orders, 228}, {-1, 0}, {536334770, 1576896786, 1999130845}, {sim_issue_pickup_defs, 0}, {sim_issue_pickup_players, 0}, {sim_issue_pickup_scripts, 0}, {sim_issue_pickup_orders, 246}, 33u, 113u, 419686184u, 2u, {sim_issue_pickup_motion, 64}, {-1, 0}, {-1, 0}, {1127427115, -260198032, -1943938695}, {sim_issue_pickup_defs, 2704}, {sim_issue_pickup_players, 256}, {sim_issue_pickup_scripts, 8}, {sim_issue_pickup_orders, 474}, 228u, 35u, 3104607085u, 1u, 209u, 636722177u, 2550231096u, {-1, 0}, {sim_issue_pickup_units, 312}, {-1, 0}, {sim_issue_pickup_orders, 114}, {33545720, 952286791, 26650553}, 3401848289u, 1199188605u, {1149560711, -688317411, 1512182432, 381013499, 1314239934, -459067345}, {4, 1959320329, -1701816451}, 8410624u, 3836491760u, 0u, {-1, 0}, 672325113u, {-1, 0}, 7u, 95u, 1205579597u, 1953553620u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_orders, 228}, {2339038, 3300568, 29483359}, 1653316602u, 795783936u, {-656982169, -666640454, -718470560, -649714992, -1097226338, -953255989}, {0, 670433480, 436278495}, 8450768u, 1472695166u, 0u, {-1, 0}, 1940594026u, {-1, 0}, 2u, 121u, 4154372744u, 406040525u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 342}, {-1777544660, 127399881, 9245473}, 1249473069u, 3818972755u, {305513766, -121938514, -220966647, 1717363475, -1109311604, -670129660}, {3, -505956158, -818837755}, 8537153u, 2284427239u, 0u, {-1, 0}, 3765467949u, {-1, 0}, 1u, 25u, 3428371993u, 1726176790u, {-1, 0}, {sim_issue_pickup_units, 312}, {sim_issue_pickup_orders, 132}, {sim_issue_pickup_orders, 456}, {11829687, 10504463, 30698170}, 52493435u, 2304628652u, {1184989560, -1487274529, -2069339026, -1936068612, -1650401617, 1222299445}, {3, -1177159841, -520319808}, 8532528u, 4052037555u, 0u, {-1, 0}, 3659519178u, {-1, 0}, 216u, 224u, 4151694940u, 4201668835u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1004732789, 578559731, -1779963294}, 2111330519u, 2928866678u, {-139075480, 1017148212, 1780195511, -542852719, 1514210970, 685572531}, {-1785750266, -1547523023, 1054479731}, 4076675689u, 2159349521u, 196135162u, {-1, 0}, 1197454349u, {-1, 0}, 162u, 195u, 1514105268u, 1447031856u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1081233940, 1278555764, -1249664471}, 4179278730u, 1662925663u, {717530565, 1912014235, -1178498535, -1730206376, -218663134, -1636557749}, {-1571609579, 485296349, 52966118}, 2884303836u, 1722888980u, 1520565469u, {-1, 0}, 3262621248u, {-1, 0}, 255u, 52u, 2539131924u, 780206553u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-637602300, -521091333, -36403348}, 3391033328u, 1472354816u, {-1932993439, 2144489379, -220159312, 812444811, 306615509, -615070757}, {1721363437, 661169663, 1228725908}, 2401815427u, 1564800335u, 3192120217u, {-1, 0}, 2217013921u, {-1, 0}, 185u, 167u, 1621645330u, 519017767u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1697342274, 556260227, -1867709528}, 735798084u, 2982925117u, {-1104229493, -1934844764, -130386888, 1629012902, 1424743696, -965698508}, {1798876975, -1519159199, -2053597538}, 2116598363u, 1159607210u, 3993858559u, {-1, 0}, 1180994854u, {-1, 0}, 6u, 132u, 794223016u, 2668665657u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {42491202, 757277586, 1668915322}, 3115299809u, 3047503112u, {1938009546, -1050201033, -606519513, 2072610329, 572191804, -281803726}, {-1711534453, 495006013, 1333203246}, 117602151u, 1949876624u, 3981706549u, {-1, 0}, 3550538316u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 939528816}, 5, {sim_issue_pickup_defs, 0}, 3620188446u, 1u, 1545380579u, 2u, 0u, 2999850766u, 2u, {4, 2}, 14226u, 1976699961u, {1, 4}, 55362u, 1660368060u, {2, 3}, 41534u, 3610049434u, {1, 1}, 12111u, 3407134816u, {1, 2}, 4817u, 406039211u, {1, 2}, 4982u, 736754944u, 4812746u, 33296u, 4812746u, 29185u, 4812746u, 8525345u, 4812746u, 13840u, 4812746u, 8421393u, 4812746u, 592u, 4812746u, 30320u, 4812746u, 4113u, {sim_issue_pickup_motion, 256}, {sim_issue_pickup_motion, 320}, {-1, 0}, {-1, 0}, {1290461, -1650275878, 29483359}, {0, 0, 0}, {0, 0, 0}, {sim_issue_pickup_goal_object, 16}, 4812748u, 200u, 201u, 5u, 0u, 0u, {sim_issue_pickup_game, 0}, {sim_issue_pickup_kinds, 0}, {-1, 939642056}, 0u, 677, 106, 23, 4},
    {"seed 11000065", 2379955975u, 4083380087u, 0u, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_points, 0}, 0u, 4105041287u, 0u, 0u, 1u, {sim_issue_pickup_motion, 0}, {sim_issue_pickup_orders, 228}, {sim_issue_pickup_orders, 342}, {-1186009748, -125256515, 217189746}, {sim_issue_pickup_defs, 2704}, {sim_issue_pickup_players, 0}, {sim_issue_pickup_scripts, 0}, {-1, 0}, 226u, 58u, 3909844912u, 2u, {-1, 0}, {-1, 0}, {-1, 0}, {-1894297810, -1197132105, -804722610}, {sim_issue_pickup_defs, 1352}, {sim_issue_pickup_players, 256}, {sim_issue_pickup_scripts, 8}, {sim_issue_pickup_orders, 588}, 134u, 0u, 2550815617u, 0u, 188u, 1492098629u, 3485618516u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 114}, {-439066297, 5936921, 22173650}, 157477158u, 3699794853u, {246132828, 1822526860, -15449212, -1677984010, 1619841124, -1434089052}, {0, -1054173973, -448783568}, 8414273u, 1605635114u, 0u, {-1, 0}, 404047218u, {-1, 0}, 7u, 28u, 948349917u, 1381161283u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 228}, {12464624, -24186558, 28574173}, 2150652538u, 3834947429u, {2139083897, 1004955297, 292919864, -462704895, -1594671292, 610289129}, {5, 888051176, 741293793}, 8392720u, 24657907u, 0u, {-1, 0}, 3595422384u, {-1, 0}, 1u, 18u, 813744917u, 883727332u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 342}, {25921868, 20720037, 30520708}, 612669268u, 2074591235u, {-144974896, 135407040, -638947019, 1851769011, 1601476983, 1192883226}, {1, 690004049, -1736882620}, 8541328u, 2633004414u, 0u, {sim_issue_pickup_orders, 456}, 3651171953u, {-1, 0}, 0u, 231u, 916776020u, 4024457569u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 312}, {-1, 0}, {sim_issue_pickup_orders, 456}, {33002968, 23804959, 22023165}, 2686125130u, 3537282147u, {-855495026, -1834551801, -1063242060, 145515631, 1640863, 74831946}, {4, 781222065, -296664654}, 8532641u, 2480772387u, 0u, {-1, 0}, 239425151u, {-1, 0}, 4u, 52u, 1907105636u, 3126603460u, {-1, 0}, {sim_issue_pickup_units, 312}, {sim_issue_pickup_orders, 474}, {sim_issue_pickup_orders, 570}, {20798676, 13237012, 12904638}, 2619044199u, 3033196540u, {-292065498, 1829141887, -141538997, 697537783, 983988049, 2110358423}, {2, 1829706691, 1083220984}, 45153u, 2326579744u, 0u, {-1, 0}, 1861269844u, {-1, 0}, 93u, 117u, 1535873054u, 411099034u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1828739651, -1354160761, -188117221}, 1618689102u, 4188866903u, {1216309140, 893063058, -840574154, -1494798697, 629673645, -1343607581}, {-1531903272, 430069005, 863522060}, 1642323040u, 1469447095u, 4102985478u, {-1, 0}, 3953574417u, {-1, 0}, 131u, 134u, 1281820276u, 965989408u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {568934603, 938779219, -731061748}, 1300596058u, 1492763245u, {1983780055, 540114469, -246488513, -1943305253, 1984111507, 1410866155}, {-1144038535, 1152005641, 1326051516}, 1389842003u, 3635611773u, 2384617667u, {-1, 0}, 2239126046u, {-1, 0}, 132u, 189u, 1364198576u, 1761846835u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1518546191, -612417184, 1496859113}, 1907123211u, 1484925245u, {-1458210289, -859325051, 1435961342, 410727434, -1582094953, 1697990135}, {2096342386, 65129180, 1844488097}, 1502863171u, 1829659070u, 2248660322u, {-1, 0}, 3923693015u, {-1, 0}, 69u, 160u, 3595465886u, 57321200u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1591400342, -2128271938, -1748231785}, 2334166760u, 3309678934u, {512120001, 1474152206, 145908368, -655860512, -1108173286, 671385922}, {-1665257644, 1942289470, 1680476671}, 2276103637u, 1998304509u, 822514655u, {-1, 0}, 2363313729u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 939528816}, 4, {sim_issue_pickup_defs, 0}, 1790280810u, 1u, 1171905139u, 2u, 1u, 2879990853u, 2u, {3, 2}, 57855u, 1243128309u, {1, 2}, 27069u, 1960248432u, {1, 3}, 34008u, 3043796128u, {3, 3}, 16261u, 982876812u, {3, 1}, 48320u, 2837363623u, {2, 3}, 56868u, 1658361266u, 4812746u, 8560801u, 4812746u, 8446993u, 4812746u, 8393296u, 4812746u, 176705u, 4812746u, 8193u, 4812746u, 37056u, 4812746u, 148993u, 4812746u, 8569872u, {sim_issue_pickup_motion, 256}, {sim_issue_pickup_motion, 320}, {-1, 0}, {-1, 0}, {13513201, -69258243, 29622750}, {0, 0, 0}, {0, 0, 0}, {sim_issue_pickup_goal_object, 16}, 4812748u, 200u, 201u, 0u, 0u, 0u, {sim_issue_pickup_game, 0}, {sim_issue_pickup_kinds, 0}, {-1, 939642056}, 0u, 783, 91, 27, 4},
    {"seed 11000067", 2916224262u, 1122556075u, 0u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, 5u, 4153885134u, 2027288181u, 0u, 1u, {sim_issue_pickup_motion, 0}, {sim_issue_pickup_orders, 114}, {-1, 0}, {2101335863, 2096623547, -1592186789}, {sim_issue_pickup_defs, 0}, {sim_issue_pickup_players, 0}, {sim_issue_pickup_scripts, 0}, {sim_issue_pickup_orders, 246}, 225u, 136u, 2567799980u, 258u, {sim_issue_pickup_motion, 64}, {-1, 0}, {-1, 0}, {-814542066, 255997287, 1949352848}, {sim_issue_pickup_defs, 2028}, {sim_issue_pickup_players, 256}, {sim_issue_pickup_scripts, 8}, {-1, 0}, 79u, 246u, 1896187830u, 7u, 126u, 1429907497u, 130469556u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_orders, 114}, {22654302, 16393873, 17698919}, 3153600886u, 1157721405u, {2088359086, -1687499560, -1664869984, -504177320, -244740364, -698696881}, {0, -986947249, 1773214829}, 8435217u, 574181288u, 0u, {sim_issue_pickup_orders, 228}, 1917125518u, {-1, 0}, 5u, 240u, 2265950049u, 261893330u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 0}, {sim_issue_pickup_orders, 132}, {sim_issue_pickup_orders, 228}, {16689283, 19459230, 15575559}, 2405256537u, 4164532834u, {566634200, 1186455190, 298665124, -1838507768, -399193075, 1193266743}, {5, 1488965891, -245110324}, 53953u, 737480842u, 0u, {sim_issue_pickup_orders, 342}, 3043400568u, {-1, 0}, 6u, 11u, 3122783073u, 1341507813u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 342}, {15999645, 27687364, 18256773}, 2161902414u, 369992084u, {-439262741, -194984259, 2052394022, -1578788850, 1315864316, -1215923548}, {1, 227693598, -1524153002}, 53392u, 3558386824u, 0u, {-1, 0}, 4038084044u, {-1, 0}, 1u, 21u, 361396588u, 240456605u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 456}, {24389773, 2641458, 7722454}, 454402697u, 1205760075u, {-1287798624, 1846633396, 245338727, 1722977742, -698245333, 1427452105}, {1, -401915579, -2074637356}, 8392704u, 339261137u, 0u, {-1, 0}, 1588618144u, {-1, 0}, 12u, 226u, 987368151u, 194655735u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-373645371, -233947548, -1919536091}, 692356140u, 2179613004u, {-239661043, 1700889366, -177317001, -32232809, 328733108, 612218115}, {-915533363, 1637955750, -1878088580}, 3567370684u, 2119223575u, 2301710190u, {-1, 0}, 3142008576u, {-1, 0}, 51u, 226u, 3724594091u, 701286961u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1579352844, -166848139, -1858805947}, 1364410187u, 3790784214u, {-1675423230, 839289683, -1895840187, -1327696226, -269806919, 976418951}, {-1050187562, -1547017240, 425038419}, 3370867804u, 3480301676u, 3336855186u, {-1, 0}, 3958454569u, {-1, 0}, 35u, 252u, 2575849906u, 3312733517u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-681267389, 319893157, -294179545}, 1907020046u, 1525390763u, {42191236, 232652797, -161293460, 216969355, -2063072396, 700381479}, {634793770, -430900909, -702130130}, 3109110111u, 3190281634u, 3605351051u, {-1, 0}, 2302066545u, {-1, 0}, 189u, 65u, 2693942826u, 3283626657u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {459363127, 301129012, 14384094}, 2612071886u, 4212820362u, {-279441537, 944020644, -774283060, 1171479468, -92318945, 327932209}, {2098487687, -709108811, 2003351219}, 1449274348u, 1894510083u, 2824510038u, {-1, 0}, 2568281118u, {-1, 0}, 245u, 176u, 4190521433u, 694384607u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1265748365, 978158899, -677402490}, 1935688161u, 282580399u, {-1507175586, 1685932734, 1752656203, 781662052, -956188551, -237834306}, {680152108, 1089497547, -185808177}, 3675692725u, 281501813u, 1711176753u, {-1, 0}, 3849922733u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 939528816}, 2, {sim_issue_pickup_defs, 0}, 214306861u, 1u, 141222761u, 1u, 1u, 2399768633u, 2u, {1, 3}, 11018u, 483604862u, {2, 2}, 55298u, 287900380u, {4, 2}, 30530u, 116988724u, {2, 2}, 1348u, 2139087016u, {4, 1}, 23929u, 3650863366u, {3, 1}, 2322u, 207508598u, 4812746u, 8426016u, 4812746u, 8388608u, 4812746u, 8405008u, 4812746u, 29376u, 4812746u, 8800u, 4812746u, 46609u, 4812746u, 8426224u, 4812746u, 34496u, {sim_issue_pickup_motion, 256}, {sim_issue_pickup_motion, 320}, {-1, 0}, {-1, 0}, {14205004, -879153769, 17915205}, {0, 0, 0}, {0, 0, 0}, {sim_issue_pickup_goal_object, 16}, 4812748u, 200u, 201u, 7u, 0u, 0u, {sim_issue_pickup_game, 0}, {sim_issue_pickup_kinds, 0}, {-1, 939642056}, 0u, 874, 0, 31, 0},
    {"seed 11005041", 578504709u, 3471990565u, 0u, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_points, 0}, 1u, 3416139615u, 0u, 0u, 257u, {sim_issue_pickup_motion, 0}, {sim_issue_pickup_orders, 114}, {sim_issue_pickup_orders, 456}, {1425903341, 1093391325, 1365090517}, {sim_issue_pickup_defs, 1352}, {sim_issue_pickup_players, 0}, {sim_issue_pickup_scripts, 0}, {sim_issue_pickup_orders, 132}, 196u, 150u, 688081291u, 258u, {sim_issue_pickup_motion, 64}, {-1, 0}, {-1, 0}, {1517859268, -1002247324, -1125459565}, {sim_issue_pickup_defs, 2028}, {sim_issue_pickup_players, 256}, {sim_issue_pickup_scripts, 8}, {sim_issue_pickup_orders, 588}, 33u, 99u, 2299170174u, 5u, 124u, 344590496u, 3864686479u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_orders, 114}, {4045265, 18421190, 3333164}, 3712104223u, 4019372847u, {1226334804, -284500131, 684032141, -2108035065, 930122571, -450432857}, {2, 765699048, 1645178855}, 8438480u, 478005657u, 0u, {-1, 0}, 211410174u, {-1, 0}, 7u, 148u, 1314281789u, 726567783u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 228}, {13699016, 20595601, 18428636}, 2191075357u, 1421976016u, {2139726861, 705433769, -1422528507, -1281488513, 613143751, -1670356466}, {4, 1641759485, 957882847}, 13952u, 726549749u, 0u, {-1, 0}, 2579642045u, {-1, 0}, 4u, 101u, 296951316u, 1011172012u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 342}, {6465366, 25960654, 12950302}, 4277323685u, 1723900006u, {726104320, 1216642387, 585213508, -754153648, 1060270787, 1546609846}, {4, 500275731, -51493350}, 8426624u, 848828881u, 0u, {-1, 0}, 98959616u, {-1, 0}, 4u, 5u, 1215021452u, 990997889u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 456}, {27974078, -1802581072, 19367705}, 2643692283u, 1969164093u, {61098305, -620122905, 1009929741, -880194956, -1171203593, -2134685840}, {4, 1233407929, -837615744}, 8540241u, 2642189482u, 0u, {-1, 0}, 3553796126u, {-1, 0}, 0u, 120u, 1111730001u, 3818527909u, {-1, 0}, {sim_issue_pickup_units, 312}, {-1, 0}, {sim_issue_pickup_orders, 570}, {5867237, 17019210, 2513292}, 477390383u, 2257059991u, {1439619226, 1432756596, -1202334768, 1205176871, 615726223, 662527710}, {5, -1973483103, 101228180}, 8426065u, 3739192029u, 0u, {-1, 0}, 3741556479u, {-1, 0}, 118u, 39u, 781235081u, 617640153u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1940124220, -1318392562, 1973433867}, 525113563u, 111173872u, {1567805519, -400732750, 1959690631, 993545464, 1716379851, -1865854527}, {-455820391, 122940170, 1012946035}, 3945516932u, 3384531913u, 3935762344u, {-1, 0}, 3088998073u, {-1, 0}, 253u, 2u, 2757658988u, 3675605365u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {893508968, -747136546, 700806904}, 1683790805u, 334383238u, {-2061346087, 22716741, -80259972, 648235168, -1185251301, -1033174441}, {-434644057, -1325033514, 2081788681}, 15618643u, 2653861665u, 1369234372u, {-1, 0}, 2523129974u, {-1, 0}, 192u, 31u, 130832157u, 685342922u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {14244330, 1466273560, 911832891}, 259880932u, 2444575652u, {33175492, -1487921947, 1028734691, 1260857093, 1463667750, 966136890}, {-1724637198, 1132462199, 844560304}, 2024848864u, 2392704678u, 4285181378u, {-1, 0}, 4035292619u, {-1, 0}, 245u, 186u, 949350578u, 1459457427u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {247224500, 821679681, 1276090489}, 1595676889u, 1559072154u, {1183440277, -632086008, 2086526241, 952780157, 2094953647, -80577334}, {566736255, 980412331, 365328422}, 2191031719u, 683130129u, 1034658299u, {-1, 0}, 2064139025u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 939528816}, 5, {sim_issue_pickup_defs, 0}, 2833896442u, 1u, 2306386189u, 2u, 1u, 2085261367u, 1u, {3, 1}, 27084u, 3888153905u, {4, 4}, 61372u, 4110166586u, {1, 4}, 25627u, 3020472874u, {1, 2}, 55555u, 27920318u, {2, 2}, 28552u, 1813557110u, {4, 3}, 27792u, 3814551346u, 4812746u, 186096u, 4812746u, 8520321u, 4812746u, 25153u, 4812746u, 32769u, 4812746u, 41681u, 4812746u, 8410625u, 4812746u, 8426128u, 4812746u, 12864u, {sim_issue_pickup_motion, 256}, {sim_issue_pickup_motion, 320}, {-1, 0}, {-1, 0}, {2996689, 713343573, 4381740}, {0, 0, 0}, {0, 0, 0}, {sim_issue_pickup_goal_object, 16}, 4812748u, 200u, 201u, 1u, 0u, 0u, {sim_issue_pickup_game, 0}, {sim_issue_pickup_kinds, 0}, {-1, 939642056}, 1u, 874, 14, 31, 1},
    {"seed 11005042", 3896546306u, 3568237505u, 0u, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_points, 0}, 2u, 2985889549u, 0u, 0u, 257u, {-1, 0}, {sim_issue_pickup_orders, 114}, {-1, 0}, {-1720485852, 948429055, 1469330643}, {sim_issue_pickup_defs, 2704}, {sim_issue_pickup_players, 0}, {sim_issue_pickup_scripts, 0}, {-1, 0}, 182u, 82u, 3373228763u, 2u, {sim_issue_pickup_motion, 64}, {-1, 0}, {-1, 0}, {-519379874, 229517662, -667668836}, {sim_issue_pickup_defs, 676}, {sim_issue_pickup_players, 256}, {sim_issue_pickup_scripts, 8}, {-1, 0}, 97u, 108u, 822955067u, 2u, 132u, 2729495120u, 3299369485u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 114}, {2179688, 7062801, 9322005}, 1674177883u, 2453073706u, {-1247637341, 291957880, 1373162380, 1568969944, 752982455, -449200676}, {5, -540381334, -691295911}, 8438913u, 2372519952u, 0u, {-1, 0}, 957994629u, {-1, 0}, 6u, 120u, 3132529453u, 1404745478u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 228}, {13731670, 13684194, 505688}, 3029272086u, 3723520560u, {-965325045, -42848064, -702037035, -436999269, -2003288901, 1860992188}, {3, 2118326054, -2007173163}, 50240u, 2467506214u, 0u, {-1, 0}, 887486093u, {-1, 0}, 91u, 186u, 2380475148u, 4174984941u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {513524751, -1520896190, -844252710}, 676222641u, 2979592285u, {2096295316, 156228532, -1256360024, 1726427612, -1690122254, -1272962132}, {-1159034042, -1681527193, -416632573}, 2421930310u, 152196383u, 897780775u, {-1, 0}, 3573482148u, {-1, 0}, 209u, 80u, 3442661595u, 1394051631u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-401253434, 786101360, 2060273434}, 2548281261u, 2698619494u, {657536300, 855771430, 922285717, 761401984, -1988721095, 1870714561}, {-566148659, 963364049, 2143895817}, 2866877789u, 2165628536u, 1101115829u, {-1, 0}, 2238866878u, {-1, 0}, 220u, 47u, 2064624970u, 1517545785u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-842037005, -1494276613, 140312243}, 1724939190u, 1568105413u, {-1862470910, -586531380, -858922443, 1642345584, 170049381, -469237310}, {1647724698, -812712952, 301037039}, 3604857705u, 3098169873u, 2951309253u, {-1, 0}, 3777056749u, {-1, 0}, 227u, 155u, 1656721584u, 2240988260u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {2128312203, 359263326, 883244495}, 4035845217u, 1397135840u, {-1893604739, -559062390, 763323764, -69126628, 2038024493, 1272277347}, {970340863, 601716715, 690650651}, 3150741647u, 1349769537u, 1076261228u, {-1, 0}, 1333623625u, {-1, 0}, 35u, 121u, 2611302272u, 2030011370u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1731038517, 132401230, 1398024248}, 473637169u, 2075826911u, {885832527, -687580867, -665242964, 1066760426, -2121898642, -396624741}, {1859270815, 301482911, 687752218}, 4023644324u, 2837459111u, 1235509405u, {-1, 0}, 1933830790u, {-1, 0}, 111u, 210u, 1430475045u, 3550100566u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {369524126, -284165692, 383339071}, 3427273712u, 1811660811u, {1823446838, 1466571346, -1876273150, -1100691593, -137579918, 1373279443}, {1801345811, -1481569619, 1517933119}, 1744717344u, 1215833629u, 3687819328u, {-1, 0}, 4130364227u, {-1, 0}, 15u, 71u, 2042395768u, 810806081u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-364489124, 825558362, -1570783435}, 3802106057u, 1666351178u, {1478550791, -729493593, -479122689, 66819304, 1572022075, 333392305}, {734472805, 536234272, 211184489}, 4271790356u, 2183445130u, 3150706224u, {-1, 0}, 1690239606u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 939528816}, 1, {sim_issue_pickup_defs, 0}, 3411804747u, 1u, 2040575614u, 1u, 1u, 844290219u, 1u, {4, 3}, 22673u, 1102449928u, {3, 2}, 63763u, 487973947u, {3, 2}, 12886u, 1902904285u, {1, 2}, 13986u, 2853006734u, {4, 1}, 5920u, 2759127245u, {1, 4}, 38941u, 2235675029u, 4812746u, 28673u, 4812746u, 8396849u, 4812746u, 13824u, 4812746u, 8438400u, 4812746u, 61568u, 4812746u, 8427072u, 4812746u, 8434304u, 4812746u, 41616u, {sim_issue_pickup_motion, 256}, {sim_issue_pickup_motion, 320}, {-1, 0}, {-1, 0}, {3228265, 993881120, 10370581}, {0, 0, 0}, {0, 0, 0}, {sim_issue_pickup_goal_object, 16}, 4812748u, 200u, 201u, 4u, 0u, 0u, {sim_issue_pickup_game, 0}, {sim_issue_pickup_kinds, 0}, {-1, 939642056}, 0u, 888, 96, 32, 3},
    {"seed 11005050", 1507067650u, 2045094955u, 0u, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_points, 0}, 5u, 3528658150u, 0u, 0u, 257u, {-1, 0}, {sim_issue_pickup_orders, 228}, {sim_issue_pickup_orders, 114}, {2145874392, -1436868618, -49094748}, {sim_issue_pickup_defs, 2028}, {sim_issue_pickup_players, 0}, {sim_issue_pickup_scripts, 0}, {-1, 0}, 187u, 172u, 4178150904u, 258u, {sim_issue_pickup_motion, 64}, {-1, 0}, {-1, 0}, {-1627166891, -1898026367, 843252614}, {sim_issue_pickup_defs, 3380}, {sim_issue_pickup_players, 256}, {sim_issue_pickup_scripts, 8}, {sim_issue_pickup_orders, 474}, 169u, 70u, 2416054198u, 5u, 201u, 2249575653u, 3467597635u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 114}, {1819480903, 8409052, 30948579}, 454905097u, 3845832375u, {-278069279, 1653346953, -76210681, 1309645309, 456952773, -1026969081}, {1, -726782441, 1022628481}, 186033u, 861369967u, 0u, {-1, 0}, 1858464994u, {-1, 0}, 2u, 219u, 3041713669u, 4278272291u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 228}, {31553922, 8156396, 10489281}, 857902197u, 925874499u, {-1057976000, -1983382100, -1204120523, -1120637941, 639082097, 1860388669}, {3, -1767951506, 1856743927}, 49809u, 3037002170u, 0u, {sim_issue_pickup_orders, 342}, 1816541379u, {-1, 0}, 5u, 15u, 221605753u, 3146890710u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 342}, {32573064, 2077586090, 30757754}, 3130007927u, 1768774440u, {-2096136276, -207358991, 913258239, -962106809, 1444702640, -1100316539}, {2, -1848574133, 1224921783}, 8409265u, 1891194257u, 0u, {sim_issue_pickup_orders, 456}, 459295252u, {-1, 0}, 4u, 254u, 3020974629u, 2479245167u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 312}, {-1, 0}, {sim_issue_pickup_orders, 456}, {12998532, 32053378, 17102722}, 2842104696u, 705620348u, {318984044, 657502587, 317126516, 1292517232, 1449359938, 475003959}, {5, 38027514, -1053556937}, 17137u, 681077050u, 0u, {-1, 0}, 2455258949u, {-1, 0}, 4u, 252u, 429135277u, 4279680991u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 570}, {3636391, 17990439, 4625902}, 51997107u, 3956066852u, {595992416, -316176907, -1363391463, -1060073658, -163783526, -665132051}, {2, 118569598, 730046577}, 20561u, 1556708792u, 0u, {-1, 0}, 481740007u, {-1, 0}, 136u, 23u, 4058801171u, 3500764708u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1356825298, -1338523504, 1285125314}, 572636546u, 2813271562u, {-912131171, 748043892, -2143178536, 2097648981, 2047025891, -709430196}, {1825655731, -247061152, -2001875659}, 275104688u, 2858508441u, 1211266976u, {-1, 0}, 3725126819u, {-1, 0}, 205u, 225u, 2410696457u, 1282713601u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-135760933, -872510126, 1355599736}, 3981891273u, 3329379534u, {1922215003, -1004395209, -1877726251, -1195463390, -834556337, -1970388245}, {414413762, -1347806137, 1752416406}, 473963622u, 3864437632u, 1995565299u, {-1, 0}, 907677060u, {-1, 0}, 113u, 200u, 3947368296u, 3188342138u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-855296856, 428879200, -1682420546}, 3621220489u, 17809706u, {-596293025, -756250432, 1029803642, -1720201843, 2014175278, 1157629802}, {-129903076, -1832592131, 573862480}, 599435663u, 2816813962u, 1343828672u, {-1, 0}, 3193976288u, {-1, 0}, 78u, 34u, 3249271969u, 1489956094u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {796697750, -970386111, 1957275425}, 1241073639u, 1102543813u, {2000558306, 811752595, 99625995, 240699987, -179922278, -458425456}, {395679, -410736219, 615919453}, 3403809171u, 3503602587u, 3008950600u, {-1, 0}, 54876656u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 939528816}, 6, {sim_issue_pickup_defs, 0}, 3325338996u, 1u, 4142769175u, 1u, 1u, 3576210949u, 1u, {3, 2}, 41836u, 4242847953u, {2, 4}, 33658u, 878433476u, {1, 1}, 5177u, 761969300u, {2, 1}, 58841u, 108900400u, {3, 1}, 41119u, 3903589026u, {3, 2}, 4631u, 4057377665u, 4812746u, 26113u, 4812746u, 8569360u, 4812746u, 8434193u, 4812746u, 50176u, 4812746u, 8393328u, 4812746u, 46592u, 4812746u, 9281u, 4812746u, 8394369u, {sim_issue_pickup_motion, 256}, {sim_issue_pickup_motion, 320}, {-1, 0}, {-1, 0}, {30505345, -382306763, 11537858}, {0, 0, 0}, {0, 0, 0}, {sim_issue_pickup_goal_object, 16}, 4812748u, 200u, 201u, 7u, 0u, 0u, {sim_issue_pickup_game, 0}, {sim_issue_pickup_kinds, 0}, {-1, 939642056}, 0u, 984, 98, 35, 3},
    {"seed 11005058", 1784796677u, 2253572685u, 0u, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_points, 0}, 5u, 540500346u, 867212289u, 0u, 257u, {-1, 0}, {sim_issue_pickup_orders, 114}, {-1, 0}, {2086037272, -1508714750, 1655686683}, {sim_issue_pickup_defs, 676}, {sim_issue_pickup_players, 0}, {sim_issue_pickup_scripts, 0}, {sim_issue_pickup_orders, 588}, 221u, 153u, 17499515u, 2u, {sim_issue_pickup_motion, 64}, {-1, 0}, {-1, 0}, {1141203454, -278894205, -1470140981}, {sim_issue_pickup_defs, 0}, {sim_issue_pickup_players, 256}, {sim_issue_pickup_scripts, 8}, {sim_issue_pickup_orders, 132}, 106u, 237u, 285280856u, 6u, 41u, 3182364628u, 4158686910u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 312}, {-1, 0}, {sim_issue_pickup_orders, 114}, {22186010, 28129878, 22544112}, 2132123492u, 1406556696u, {-1976050670, 1191263688, 2008661780, 1262024729, -750407036, -944438834}, {4, -838224623, -304692796}, 13393u, 2985706086u, 0u, {sim_issue_pickup_orders, 228}, 1324181979u, {-1, 0}, 5u, 254u, 1635310992u, 597098069u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 228}, {7067392, 5783569, 6693417}, 1321099328u, 3564241531u, {328737989, -149854235, -1504122765, -779325736, -692101485, -1865866107}, {3, -1133411200, 282696944}, 8398385u, 2194099692u, 0u, {-1, 0}, 69595761u, {-1, 0}, 4u, 176u, 2942800136u, 4120447625u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_orders, 342}, {26470725, 1811927306, 20079606}, 3124494368u, 2101066428u, {1206636234, -127882317, 1338055224, -62676197, -1942985109, -1621785419}, {0, -278719237, 846885541}, 8549104u, 1599983127u, 0u, {-1, 0}, 896857688u, {-1, 0}, 6u, 203u, 3702742256u, 1384492004u, {-1, 0}, {sim_issue_pickup_units, 0}, {sim_issue_pickup_orders, 360}, {sim_issue_pickup_orders, 456}, {631188160, 25942791, 15296031}, 3791467786u, 2899739172u, {-287985203, 1164675803, -1305548637, -2006099714, 1294180775, 469563564}, {4, 1800695650, 833870846}, 189584u, 3838032019u, 0u, {-1, 0}, 3924016667u, {-1, 0}, 7u, 30u, 159009633u, 1121920554u, {-1, 0}, {sim_issue_pickup_units, 0}, {sim_issue_pickup_orders, 474}, {sim_issue_pickup_orders, 570}, {22548522, 24371792, 16783193}, 1631546612u, 412417572u, {1834454028, 102633095, 1042227552, -1671773351, 1107405153, -1835275241}, {1, 1745404815, 2136632787}, 8421569u, 1442311499u, 0u, {-1, 0}, 2743465444u, {-1, 0}, 180u, 161u, 3736933059u, 3763133073u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {415638750, 1475138800, 1663368041}, 1971129581u, 1224217917u, {28152402, -820576383, 205269426, -1471181865, 2141040365, -2108878227}, {538243021, 5191259, 906004025}, 4264631834u, 1672752259u, 581160369u, {-1, 0}, 967690075u, {-1, 0}, 248u, 250u, 2408481377u, 2811444608u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1001853007, -294990162, 1079376721}, 415972622u, 2452788699u, {-776264065, 468124773, -1777278000, -952206779, 112005566, 936050067}, {1735236687, 1214697885, -655217065}, 975739307u, 178276741u, 1905123821u, {-1, 0}, 2075443605u, {-1, 0}, 150u, 61u, 3750193480u, 1734374399u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1256933744, 1533954770, -725861688}, 793212026u, 4173514590u, {-1526481398, -1970243061, 1073366147, -1708525066, 133825757, -1420727603}, {1192866025, 1368499467, -1020393997}, 1906107227u, 1393115552u, 479394814u, {-1, 0}, 1045322504u, {-1, 0}, 127u, 157u, 583708248u, 2536713944u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1344101844, -1890803681, 1923545784}, 331621440u, 2126615334u, {-670311436, -841727090, -250508580, -922274343, -667139353, 1550962743}, {-1466473844, -601957105, -262609712}, 1955644561u, 3965223056u, 1964320789u, {-1, 0}, 3538674654u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 939528816}, 5, {sim_issue_pickup_defs, 0}, 880621766u, 1u, 2279140913u, 3u, 1u, 3216429109u, 1u, {2, 1}, 25365u, 3552059213u, {4, 3}, 40799u, 965786992u, {4, 2}, 46305u, 2336805135u, {4, 3}, 13448u, 3577864809u, {4, 3}, 28232u, 3805631730u, {2, 4}, 27374u, 2565597998u, 4812746u, 8439505u, 4812746u, 46801u, 4812746u, 8532097u, 4812746u, 8442081u, 4812746u, 8532993u, 4812746u, 12801u, 4812746u, 8388785u, 4812746u, 9857u, {sim_issue_pickup_motion, 256}, {sim_issue_pickup_motion, 320}, {-1, 0}, {-1, 0}, {8115967, -1356138176, 7741994}, {0, 0, 0}, {0, 0, 0}, {sim_issue_pickup_goal_object, 16}, 4812748u, 200u, 201u, 3u, 0u, 0u, {sim_issue_pickup_game, 0}, {sim_issue_pickup_kinds, 0}, {-1, 939642056}, 0u, 1082, 111, 38, 8},
    {"seed 11005060", 4150785025u, 2188301323u, 1u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 312}, {sim_issue_pickup_points, 0}, 2u, 1514372434u, 1719684343u, 2115453049u, 257u, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 114}, {1201749179, 1727789216, 605126327}, {sim_issue_pickup_defs, 1352}, {sim_issue_pickup_players, 0}, {sim_issue_pickup_scripts, 0}, {-1, 0}, 19u, 16u, 1476891473u, 2u, {sim_issue_pickup_motion, 64}, {-1, 0}, {-1, 0}, {2136162836, -181863908, -1492456951}, {sim_issue_pickup_defs, 1352}, {sim_issue_pickup_players, 256}, {sim_issue_pickup_scripts, 8}, {-1, 0}, 33u, 99u, 2969567324u, 2u, 146u, 2238011500u, 3816383514u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 114}, {14714655, 8547717, 8676316}, 3796298083u, 3526904854u, {-1394157397, -1987843822, 1620818690, -393875681, -106786772, -548406753}, {1, -1645248276, -743115595}, 145056u, 563802539u, 0u, {sim_issue_pickup_orders, 228}, 2321179132u, {-1, 0}, 4u, 176u, 252987437u, 1143263109u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 228}, {13661040, 16873618, 9496156}, 1478525401u, 1265319764u, {-1129018476, -1794788457, 1302267820, 3207737, -796099262, -1146730288}, {4, -900895565, -1665346402}, 8578721u, 2438890910u, 0u, {-1, 0}, 2084685928u, {-1, 0}, 6u, 41u, 3535696988u, 2592273092u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 342}, {31044706, -453478610, 894490768}, 3860543889u, 2751625637u, {-1914491906, -82875984, -787138772, -1981737388, -833373215, -1663620682}, {4, 1730068179, -1470869359}, 8541936u, 2493083038u, 0u, {-1, 0}, 2624901227u, {-1, 0}, 235u, 59u, 1906182299u, 2703960957u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1289339583, -447936520, -201948927}, 1493216682u, 3658266096u, {-622795127, 333745, -56639544, 1739715867, 2068155346, -1916110995}, {-1479448258, -735353627, -1371238530}, 3401663947u, 2909981207u, 1916424687u, {-1, 0}, 955388012u, {-1, 0}, 115u, 33u, 4272948804u, 828888696u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1094793684, -1458186447, 1837901768}, 3353296178u, 794086606u, {1869062824, -43054831, -1779842601, 398299390, 300042191, 2053825282}, {-413355801, 1498243239, 1583790955}, 2826461742u, 595850800u, 4127115986u, {-1, 0}, 3090615424u, {-1, 0}, 51u, 17u, 2893184006u, 2645258783u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1896507765, -1195770951, 2115867550}, 1101561993u, 1720222453u, {-1407899042, 579023057, -675323587, 1216561873, 1006052637, 902413399}, {1244197814, -543348039, 596429916}, 4209326783u, 3958143142u, 4226404762u, {-1, 0}, 4203011991u, {-1, 0}, 172u, 125u, 2463149736u, 1740130410u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1206724304, -2052997654, -242730908}, 639412198u, 4008176726u, {2127141344, -213754790, -1579071490, -1429820079, -1829048825, 678910682}, {-1499262260, 1537533585, 698482794}, 1547821853u, 1684804236u, 562156498u, {-1, 0}, 1686657999u, {-1, 0}, 215u, 218u, 3813047072u, 2825898769u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1890955639, 368932218, -786468173}, 3597185015u, 2975066556u, {1088814670, 446986968, 706294983, -1665432985, 1914017692, -601322993}, {1615371227, 357272066, -445318937}, 929865651u, 936317502u, 1688184762u, {-1, 0}, 2642239054u, {-1, 0}, 148u, 31u, 330891324u, 1148036483u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-345374643, -954381700, -1542629387}, 3498959116u, 4180065306u, {-99057080, -1603331232, 593782465, 1480471295, 1381114927, -869390396}, {302175823, 1370052458, 331445192}, 2327170964u, 1538101463u, 3747054988u, {-1, 0}, 3542375839u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 939528816}, 3, {sim_issue_pickup_defs, 0}, 152330190u, 1u, 3913633065u, 2u, 1u, 1775419924u, 0u, {1, 4}, 323u, 60490076u, {1, 4}, 5301u, 429901289u, {4, 1}, 11240u, 3416577u, {1, 3}, 55735u, 947440337u, {2, 2}, 22529u, 1957999898u, {1, 4}, 33771u, 1346293820u, 4812746u, 33296u, 4812746u, 8451089u, 4812746u, 128u, 4812746u, 8208u, 4812746u, 8406144u, 4812746u, 8430737u, 4812746u, 8421536u, 4812746u, 46720u, {sim_issue_pickup_motion, 256}, {sim_issue_pickup_motion, 320}, {-1, 0}, {-1, 0}, {-1174098229, -731447931, 1897747886}, {0, 0, 0}, {0, 0, 0}, {sim_issue_pickup_goal_object, 16}, 4812748u, 1u, 201u, 1u, 0u, 0u, {sim_issue_pickup_game, 0}, {sim_issue_pickup_kinds, 0}, {-1, 939642056}, 0u, 1193, 185, 46, 6},
    {"seed 11005061", 3617189890u, 2649323205u, 1u, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_points, 0}, 1u, 2284407949u, 3999443059u, 0u, 1u, {sim_issue_pickup_motion, 0}, {sim_issue_pickup_orders, 114}, {-1, 0}, {-1065642535, -354583655, -262057842}, {sim_issue_pickup_defs, 1352}, {sim_issue_pickup_players, 0}, {sim_issue_pickup_scripts, 0}, {-1, 0}, 69u, 34u, 2164500153u, 258u, {sim_issue_pickup_motion, 64}, {-1, 0}, {-1, 0}, {1786075695, -416576425, 1116063719}, {sim_issue_pickup_defs, 676}, {sim_issue_pickup_players, 256}, {sim_issue_pickup_scripts, 8}, {sim_issue_pickup_orders, 474}, 74u, 232u, 1896490125u, 6u, 245u, 647469081u, 1729005747u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 312}, {-1, 0}, {sim_issue_pickup_orders, 114}, {31132379, 10317784, 13073051}, 122210905u, 3732885080u, {-1052842558, -1387017439, 1388815994, 1730026174, 762878938, -25468997}, {3, -1804473519, -1972870052}, 8405633u, 2287568836u, 0u, {sim_issue_pickup_orders, 228}, 2894735636u, {-1, 0}, 2u, 53u, 1699713076u, 2120903122u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 228}, {2514635, 30965029, 3445753}, 1351050372u, 1054927727u, {1378766729, -532975962, 806543985, -406683713, -1366507771, 351040979}, {0, 1949106921, 1517900529}, 8394400u, 1209628070u, 0u, {sim_issue_pickup_orders, 456}, 3005044976u, {-1, 0}, 1u, 141u, 146539625u, 2384293457u, {-1, 0}, {sim_issue_pickup_units, 312}, {sim_issue_pickup_orders, 132}, {sim_issue_pickup_orders, 342}, {11887066, 28892437, -568297267}, 4128225905u, 695386353u, {1559744679, 2056198422, -1407242816, 2101750643, -1121256569, -1458094102}, {3, -485477096, 1406910433}, 8401584u, 2662614972u, 0u, {-1, 0}, 3728367421u, {-1, 0}, 3u, 153u, 3990750045u, 2601207077u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 312}, {sim_issue_pickup_orders, 360}, {sim_issue_pickup_orders, 456}, {24290275, 25928640, 16802180}, 831048140u, 1050341140u, {208898984, -573566901, 620424007, 1272235598, -1330604096, -347071900}, {0, 862232536, -1285145225}, 8389745u, 692109174u, 0u, {-1, 0}, 3949093889u, {-1, 0}, 6u, 143u, 2975497432u, 652817658u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 570}, {19970556, 19854067, 20313424}, 2958100327u, 2265466905u, {1332661404, 1230896034, 856807030, 842875321, -615531716, -1456633816}, {0, -1262604677, 1600106147}, 8447520u, 1222004953u, 0u, {-1, 0}, 3681224287u, {-1, 0}, 82u, 153u, 2720002989u, 3508915864u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1982441091, 499456031, 1712474364}, 3468046394u, 513800226u, {-756886257, -2144512786, 2090907510, 595986545, -1283227755, 1380418573}, {-100083538, -1028625376, 699759866}, 1130725903u, 2544330813u, 784226509u, {-1, 0}, 1364642270u, {-1, 0}, 232u, 132u, 3246886351u, 938528720u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-279854475, 889075386, -1224148370}, 2699601868u, 910083396u, {1011905519, 2006767065, 1238886922, 642316385, 299654307, -750370457}, {1983854226, -1924472220, -238594553}, 2079378180u, 815739852u, 171822943u, {-1, 0}, 3373834292u, {-1, 0}, 219u, 141u, 1047540760u, 647373889u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1580147570, -227969938, 1082104220}, 3670296442u, 391046031u, {-1395416048, -764883144, -1166346977, 2146797843, 338051448, 1563214076}, {1666674373, 1602140610, -2137980479}, 3045540661u, 3789059429u, 31521087u, {-1, 0}, 3324370396u, {-1, 0}, 115u, 237u, 3702086671u, 305149179u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-2126214356, 335635644, 709486103}, 3354044178u, 4062018646u, {-278544067, -1089791716, 1496716808, -451140205, 1415634372, -1260962008}, {896581777, -2126761440, -394395108}, 797922882u, 1839851713u, 1183708089u, {-1, 0}, 3887028036u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 939528816}, 1, {sim_issue_pickup_defs, 0}, 590568179u, 1u, 3467348550u, 1u, 1u, 1290639134u, 0u, {4, 4}, 60787u, 1070279481u, {2, 4}, 9108u, 1610517732u, {2, 4}, 37104u, 1865180830u, {4, 2}, 41946u, 1092791916u, {1, 2}, 43364u, 833945695u, {3, 3}, 38734u, 3156073450u, 4812746u, 8394369u, 4812746u, 8393233u, 4812746u, 8450785u, 4812746u, 8389232u, 4812746u, 33297u, 4812746u, 25600u, 4812746u, 8390193u, 4812746u, 41489u, {sim_issue_pickup_motion, 256}, {sim_issue_pickup_motion, 320}, {-1, 0}, {-1, 0}, {3563211, 1876656953, 4494329}, {0, 0, 0}, {0, 0, 0}, {sim_issue_pickup_goal_object, 16}, 4812748u, 200u, 201u, 4u, 0u, 0u, {sim_issue_pickup_game, 0}, {sim_issue_pickup_kinds, 0}, {-1, 939642056}, 0u, 1378, 0, 52, 0},
    {"seed 11007040", 466635268u, 1697008515u, 0u, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_points, 0}, 3u, 3127869609u, 0u, 3927714991u, 1u, {sim_issue_pickup_motion, 0}, {sim_issue_pickup_orders, 114}, {-1, 0}, {-143479326, -82236379, 220302859}, {sim_issue_pickup_defs, 2028}, {sim_issue_pickup_players, 0}, {sim_issue_pickup_scripts, 0}, {sim_issue_pickup_orders, 474}, 26u, 163u, 2819273308u, 2u, {-1, 0}, {-1, 0}, {-1, 0}, {-1230382614, 1057962784, -721308235}, {sim_issue_pickup_defs, 1352}, {sim_issue_pickup_players, 256}, {sim_issue_pickup_scripts, 8}, {sim_issue_pickup_orders, 360}, 199u, 151u, 420449537u, 4u, 30u, 1785347297u, 2469874010u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 114}, {21041987, 2316096, 26829522}, 1715817379u, 689490779u, {1040572194, 970614674, -802439738, 1442246639, -1990052182, 961888081}, {4, -1896812680, -253003753}, 8397441u, 3397625110u, 0u, {sim_issue_pickup_orders, 342}, 2047244998u, {-1, 0}, 0u, 117u, 2722706412u, 44207988u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_orders, 228}, {32747749, 17784423, 22975128}, 3953210454u, 1750715043u, {1891485317, -976399149, -2051576712, 1865635044, -1336602541, 1504728828}, {1, -1225234399, -998330817}, 8426113u, 495522492u, 0u, {-1, 0}, 3289327411u, {-1, 0}, 1u, 76u, 1655254660u, 2822793850u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 312}, {-1, 0}, {sim_issue_pickup_orders, 342}, {25844452, 30589282, 14295074}, 3542257141u, 3507616731u, {590836014, 1866998599, 255732791, -1649572853, -2001559235, 1312326039}, {4, 2012020094, -534093121}, 8406177u, 1668944049u, 0u, {-1, 0}, 216539367u, {-1, 0}, 4u, 122u, 799524605u, 946988323u, {-1, 0}, {sim_issue_pickup_units, 0}, {sim_issue_pickup_orders, 246}, {sim_issue_pickup_orders, 456}, {30417133, 12519051, 6460536}, 3803671102u, 4058322182u, {1006266404, -1457211333, -94690710, 1557365057, -1282584388, 717312593}, {4, 1225426575, 582362658}, 46705u, 3136849023u, 0u, {-1, 0}, 3834714564u, {-1, 0}, 154u, 165u, 1230222250u, 3690687257u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1704598261, -28206217, 1792844008}, 653930120u, 105446589u, {573921810, -1482912887, -346312929, 1236797475, 1597359069, 244064058}, {537405551, -2051111091, -4804314}, 467589135u, 3677639776u, 1723329340u, {-1, 0}, 3788831828u, {-1, 0}, 27u, 49u, 2210910703u, 1186705234u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1500457402, 928957782, 293218092}, 3865981315u, 731280428u, {1197691397, -1990232556, -1809482086, 1160924993, -1751692116, -1101232627}, {-46458589, 1576661932, 302255914}, 4022459802u, 1512833987u, 2429932489u, {-1, 0}, 2133865855u, {-1, 0}, 176u, 58u, 1697140222u, 4267756821u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {528597108, -698014253, 691071804}, 3199816695u, 205048596u, {-1106086247, -387649063, -1390232458, -1356061408, 1519266916, 2136907589}, {981158622, 926206606, 1657727548}, 1320127224u, 1105884416u, 3859031557u, {-1, 0}, 978475911u, {-1, 0}, 214u, 50u, 2490951495u, 2593661679u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1182022701, -3250571, 1394286933}, 3506619245u, 2760629402u, {1007063510, 699989960, -25331224, 2034923592, -30470583, -484305158}, {-1638021500, -148378238, 1482863081}, 3316469254u, 3789209136u, 1971340030u, {-1, 0}, 3324526129u, {-1, 0}, 6u, 182u, 1470738877u, 1381633842u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1681169260, 477460672, -557248586}, 415872265u, 3816342941u, {-2102913160, -2001880005, -630016402, 458831377, -1896213668, 1588549524}, {1072446202, -1361579325, 1098443268}, 3677407000u, 3114760401u, 2165506671u, {-1, 0}, 3398224576u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 939528816}, 3, {sim_issue_pickup_defs, 0}, 3949228898u, 1u, 1578770513u, 2u, 1u, 2409669983u, 0u, {3, 4}, 58559u, 4201255834u, {3, 1}, 41426u, 1763157972u, {1, 4}, 52765u, 3040051476u, {2, 4}, 46858u, 3303034829u, {4, 4}, 16346u, 1537653636u, {4, 1}, 33017u, 3855709812u, 4812746u, 8413841u, 4812746u, 8392736u, 4812746u, 8393729u, 4812746u, 8443409u, 4812746u, 164353u, 4812746u, 13953u, 4812746u, 132240u, 4812746u, 169488u, {sim_issue_pickup_motion, 256}, {sim_issue_pickup_motion, 320}, {-1, 0}, {-1, 0}, {24117248, 2010708043, 26738687}, {0, 0, 0}, {0, 0, 0}, {sim_issue_pickup_goal_object, 16}, 4812748u, 200u, 201u, 2u, 0u, 0u, {sim_issue_pickup_game, 0}, {sim_issue_pickup_kinds, 0}, {-1, 939642056}, 0u, 1378, 96, 52, 3},
    {"seed 11007045", 100277507u, 229760027u, 0u, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_points, 0}, 0u, 2247389476u, 0u, 759528869u, 257u, {sim_issue_pickup_motion, 0}, {sim_issue_pickup_orders, 114}, {-1, 0}, {-846938196, 341000212, -160548420}, {sim_issue_pickup_defs, 0}, {sim_issue_pickup_players, 0}, {sim_issue_pickup_scripts, 0}, {sim_issue_pickup_orders, 246}, 178u, 90u, 554289950u, 258u, {sim_issue_pickup_motion, 64}, {-1, 0}, {-1, 0}, {206949856, 148600212, -1420750176}, {sim_issue_pickup_defs, 0}, {sim_issue_pickup_players, 256}, {sim_issue_pickup_scripts, 8}, {sim_issue_pickup_orders, 474}, 201u, 60u, 688508767u, 2u, 13u, 255395364u, 3494881946u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 312}, {-1, 0}, {sim_issue_pickup_orders, 114}, {29927419, -1710534398, 11921172}, 2815678063u, 2127906016u, {527226692, 889627974, -731076687, 1406031996, -2131552356, -1575209700}, {5, -1891169036, -1242642280}, 8736u, 2824001949u, 0u, {sim_issue_pickup_orders, 228}, 2671838605u, {-1, 0}, 3u, 32u, 1226776508u, 4160344970u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_orders, 228}, {13711416, 19682215, 10291257}, 2485445900u, 405358734u, {371888722, -931202014, -391361473, 1146620394, -372768680, -777133159}, {4, 1940411565, 1585761875}, 8417904u, 2430532461u, 0u, {-1, 0}, 3118262836u, {-1, 0}, 0u, 142u, 189591800u, 1059385457u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 342}, {33057828, 10835251, 27525463}, 1127967264u, 3784367871u, {-1280886568, -1019329978, 1705408605, -14930837, 683627843, -2130846392}, {4, -2126002098, 1904785737}, 8446001u, 3944328042u, 0u, {-1, 0}, 283381328u, {-1, 0}, 2u, 15u, 1696496996u, 4243042205u, {-1, 0}, {sim_issue_pickup_units, 312}, {sim_issue_pickup_orders, 132}, {sim_issue_pickup_orders, 456}, {2425413, 4633732, 7005682}, 1217708016u, 842062053u, {211935763, 747689506, -54187000, 1908676074, -1671649642, 423770353}, {1, 1207175217, 414917192}, 8426001u, 283703954u, 0u, {-1, 0}, 4176286895u, {-1, 0}, 1u, 48u, 3392015417u, 2123109453u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 570}, {12017172, 507051, 15535542}, 3285392003u, 2967892610u, {-1468549383, -1950381043, 1039938386, -917242439, 1786011563, -777477621}, {5, 687417472, -1328750348}, 8430641u, 3169503822u, 0u, {-1, 0}, 1372351359u, {-1, 0}, 111u, 149u, 1104848321u, 3107152240u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1992062014, -12399549, 2140478438}, 1105135570u, 2240282432u, {932678807, 111476021, -1186977996, 158975239, 184451211, -2028064132}, {1801701460, 1598123360, 793237206}, 1714618136u, 65904112u, 3123412729u, {-1, 0}, 1802679395u, {-1, 0}, 28u, 94u, 716475611u, 3738802380u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1439542188, -139254288, -224337226}, 809299053u, 462572565u, {268986045, -2027498862, -203212504, 201857579, -421344211, 1400979550}, {182259451, -884648902, 1502003131}, 1078102243u, 981658060u, 2429556785u, {-1, 0}, 3910683290u, {-1, 0}, 95u, 24u, 537791233u, 3433377142u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1215358867, -992536686, -494021504}, 1537403214u, 3622726507u, {1256440682, 1667096461, -852596549, 119020615, -1768996881, 1596853654}, {1292687832, 281143971, -1624895159}, 4243383822u, 1703925016u, 2059389774u, {-1, 0}, 4179566085u, {-1, 0}, 42u, 220u, 4060719693u, 793597005u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1028809551, 1447870866, 27407117}, 3216354668u, 1226646624u, {1606092712, -695395857, -1012357673, 894952862, -177443604, 1724629524}, {-811538608, -1172615083, -769485827}, 2347960755u, 2993063665u, 900358669u, {-1, 0}, 1150558712u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 939528816}, 0, {sim_issue_pickup_defs, 0}, 11663335u, 1u, 3173467850u, 2u, 1u, 403208954u, 2u, {3, 2}, 9611u, 4256242545u, {1, 1}, 61726u, 3449393698u, {2, 3}, 55442u, 1546992839u, {1, 4}, 33000u, 3244354175u, {3, 4}, 50369u, 23797074u, {4, 4}, 49307u, 918415282u, 4812746u, 512u, 4812746u, 8413712u, 4812746u, 8401520u, 4812746u, 135280u, 4812746u, 8405233u, 4812746u, 8192u, 4812746u, 16560u, 4812746u, 8536705u, {sim_issue_pickup_motion, 256}, {sim_issue_pickup_motion, 320}, {-1, 0}, {-1, 0}, {14567568, 1151181814, 6815744}, {0, 0, 0}, {0, 0, 0}, {sim_issue_pickup_goal_object, 16}, 4812748u, 200u, 201u, 7u, 0u, 0u, {sim_issue_pickup_game, 0}, {sim_issue_pickup_kinds, 0}, {-1, 939642056}, 0u, 1474, 96, 55, 3},
    {"seed 11007048", 3678109184u, 0u, 0u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 312}, {sim_issue_pickup_points, 0}, 5u, 3122214453u, 0u, 2769144623u, 1u, {sim_issue_pickup_motion, 0}, {-1, 0}, {-1, 0}, {1617404993, 152439030, -920833358}, {sim_issue_pickup_defs, 3380}, {sim_issue_pickup_players, 0}, {sim_issue_pickup_scripts, 0}, {-1, 0}, 179u, 225u, 2701752581u, 258u, {sim_issue_pickup_motion, 64}, {-1, 0}, {-1, 0}, {-1835852150, -653860021, -1465926020}, {sim_issue_pickup_defs, 0}, {sim_issue_pickup_players, 256}, {sim_issue_pickup_scripts, 8}, {sim_issue_pickup_orders, 132}, 214u, 237u, 554405518u, 0u, 163u, 1011620332u, 1363741908u, {-1, 0}, {sim_issue_pickup_units, 312}, {-1, 0}, {sim_issue_pickup_orders, 114}, {32327432, 5596045, 4550598}, 4011040912u, 4215033616u, {688961951, -95709362, -1663012609, -855316096, 1454174938, -703790463}, {5, 1988755188, 1673269695}, 8562224u, 2455561619u, 0u, {-1, 0}, 3544112740u, {-1, 0}, 58u, 84u, 2080967873u, 4021371689u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1028921507, 1984223203, 2074146399}, 3356473770u, 3630571735u, {-1813703735, 35212263, 1204974837, 550951475, -1987561317, 1576592662}, {1780134619, -1267182693, 2137456478}, 2971700248u, 3034076521u, 1892704307u, {-1, 0}, 3859936600u, {-1, 0}, 165u, 171u, 3296644089u, 3174910553u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1699058654, 821473309, 945360775}, 747997491u, 734485162u, {-757258621, -1214067419, 784686822, 639783210, -320617975, 16229208}, {1728576470, -1747744024, 928107599}, 3588050755u, 4204214905u, 2799339061u, {-1, 0}, 899152475u, {-1, 0}, 149u, 13u, 1542388057u, 477559899u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1136506619, 1496376628, -144787425}, 737431057u, 3841056330u, {942066454, -909439692, -1512638142, 623772573, 1323824979, -1313593867}, {-1806077584, -191716053, -1497025744}, 348479297u, 1518942775u, 3291709136u, {-1, 0}, 3603713956u, {-1, 0}, 56u, 121u, 4181511616u, 1880837570u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {767763315, 2080477957, -2109500779}, 4063762749u, 3538417650u, {-1355964866, -2120197845, -634719927, 74578504, 1545870676, 777036019}, {1939171156, 814650763, -1513155052}, 2797275090u, 241547954u, 2672255819u, {-1, 0}, 384393564u, {-1, 0}, 157u, 42u, 364076980u, 3069833814u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1629636625, 740834335, 1590882442}, 414559627u, 228063785u, {-1467561152, 1278248279, -808245158, -237003786, 1451888230, -6390427}, {912943868, 495926182, -1517593157}, 162991621u, 3867975166u, 3546254215u, {-1, 0}, 1740646544u, {-1, 0}, 217u, 124u, 192511310u, 3200601062u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-527857798, -592230807, 1002026646}, 2684712003u, 3744428965u, {438479368, -1559086439, 1819049881, -1870994282, 1373642402, 347766968}, {-786825426, 829768272, -1092692177}, 3814433650u, 1904260584u, 2156742838u, {-1, 0}, 451416859u, {-1, 0}, 158u, 133u, 917517943u, 1067910984u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {914584847, 1551211230, 183207017}, 917877274u, 2652962369u, {-1124382699, 1791614921, 1999256945, 537174867, 968734180, 1865367268}, {-1769166531, 1992955368, -1164511821}, 3761525699u, 600627781u, 2818631399u, {-1, 0}, 794283433u, {-1, 0}, 216u, 220u, 3848044514u, 1050762482u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1294083123, 1026268415, -1740689659}, 3324611754u, 2775540u, {697004990, -1200711616, 129176467, -571904237, -245000746, 942797593}, {-871836112, 253302711, -1877751488}, 3461088893u, 2666768060u, 2930648686u, {-1, 0}, 639219903u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 939528816}, 6, {sim_issue_pickup_defs, 0}, 1511070395u, 1u, 2472197665u, 3u, 1u, 1275730027u, 2u, {3, 1}, 181u, 4024992488u, {1, 4}, 64643u, 2942362047u, {1, 4}, 16261u, 1893381253u, {2, 3}, 51264u, 791902370u, {4, 4}, 16826u, 4113677010u, {4, 3}, 63655u, 4200909769u, 4812746u, 8417936u, 4812746u, 41120u, 4812746u, 28800u, 4812746u, 9360u, 4812746u, 8397969u, 4812746u, 62192u, 4812746u, 29872u, 4812746u, 8413296u, {sim_issue_pickup_motion, 256}, {sim_issue_pickup_motion, 320}, {-1, 0}, {-1, 0}, {774167303, 499668229, -92854127}, {0, 0, 0}, {0, 0, 0}, {sim_issue_pickup_goal_object, 16}, 4812748u, 200u, 201u, 2u, 0u, 0u, {sim_issue_pickup_game, 0}, {sim_issue_pickup_kinds, 0}, {-1, 939642056}, 0u, 1570, 0, 58, 0},
    {"seed 11007050", 2228464642u, 3614310667u, 0u, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_points, 0}, 0u, 391343749u, 2444989039u, 2637590805u, 257u, {sim_issue_pickup_motion, 0}, {sim_issue_pickup_orders, 342}, {sim_issue_pickup_orders, 114}, {-776279404, 300789984, 1506639896}, {sim_issue_pickup_defs, 3380}, {sim_issue_pickup_players, 0}, {sim_issue_pickup_scripts, 0}, {-1, 0}, 214u, 212u, 1225059410u, 2u, {sim_issue_pickup_motion, 64}, {-1, 0}, {-1, 0}, {110175256, 1616156465, -1528102040}, {sim_issue_pickup_defs, 676}, {sim_issue_pickup_players, 256}, {sim_issue_pickup_scripts, 8}, {-1, 0}, 224u, 93u, 1091009151u, 4u, 88u, 4224287908u, 2700165194u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 114}, {1365602, 21745101, 15010583}, 26216740u, 371566270u, {-55259353, -816599953, -518246144, -2135142050, 1483019957, -1396001172}, {5, -1178547312, -1226710295}, 159825u, 4110357177u, 0u, {sim_issue_pickup_orders, 456}, 3283027021u, {-1, 0}, 5u, 50u, 828481756u, 2855677443u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 228}, {-2061149333, 20581226, 5745068}, 430772477u, 3455011236u, {-1079991575, -733530633, 1841323499, -1445145483, 1495258716, -648744586}, {5, -1998447955, -1119080010}, 25697u, 233910088u, 0u, {-1, 0}, 723473348u, {-1, 0}, 2u, 177u, 2299106069u, 3591305954u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 342}, {29075525, 30579284, 1244504747}, 829362039u, 3232850391u, {2113209810, 1957316053, -1106280323, -1912543011, -260363440, 926767832}, {3, -1289715359, -1030558713}, 12864u, 3940411042u, 0u, {-1, 0}, 2537044326u, {-1, 0}, 5u, 166u, 586419712u, 3317673178u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 456}, {1500084329, 13534732, 23718654}, 1548737309u, 1118386667u, {-686223615, 701750237, 128058281, -1120466942, -623139527, 1642500839}, {4, -2089598334, -1890740877}, 8557248u, 1341894980u, 0u, {-1, 0}, 62298125u, {-1, 0}, 6u, 110u, 662117149u, 1183841271u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 570}, {14073954, 838943, -426363112}, 785498978u, 3238825916u, {1335877601, 941039568, -1505544474, -747814007, 412589799, -2111151358}, {1, -1134828022, -742256985}, 8409632u, 3230901053u, 0u, {-1, 0}, 712995239u, {-1, 0}, 228u, 103u, 2625317035u, 3567826844u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1993244527, -1654883328, 1230166190}, 1520771117u, 717164765u, {-599898769, -2031727642, -1127274165, 1697305272, -792433210, -219353992}, {-2095537431, 2147278891, -1664627913}, 3514967303u, 829652310u, 2246825338u, {-1, 0}, 400142808u, {-1, 0}, 9u, 210u, 2741377848u, 1612991544u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-574347831, 1993869207, -1284420414}, 3351345014u, 3436691393u, {1591724182, 1583756656, -2117641324, 1007171342, 1741989178, -1660941085}, {253261581, 1052977617, 618504589}, 2372236955u, 1433857856u, 2605435631u, {-1, 0}, 2698848100u, {-1, 0}, 252u, 113u, 3000673826u, 634138765u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-664408829, -579714111, 877593028}, 1519031327u, 153580411u, {239369023, -1520914834, -1573653852, 1350864503, -401877870, -1046321634}, {559805806, 1644111958, 440463276}, 4044939958u, 1149556273u, 370260752u, {-1, 0}, 252108425u, {-1, 0}, 162u, 122u, 2435309494u, 821326110u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1680482517, 639797613, -1762832470}, 3692696806u, 1314254597u, {-2062291649, -298164795, 366432132, 2026996599, 1599578664, -917765247}, {1857873151, -1236484050, -412354998}, 2919082491u, 10122970u, 2254646970u, {-1, 0}, 2503471968u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 939528816}, 1, {sim_issue_pickup_defs, 0}, 3941471223u, 1u, 2522983114u, 2u, 1u, 3818858008u, 2u, {2, 1}, 54437u, 3973616502u, {3, 3}, 48239u, 134767635u, {2, 1}, 29526u, 3471128316u, {3, 4}, 56719u, 2049827993u, {4, 4}, 6188u, 3662766422u, {1, 3}, 3655u, 1499803923u, 4812746u, 8390209u, 4812746u, 8437760u, 4812746u, 4736u, 4812746u, 58897u, 4812746u, 8435329u, 4812746u, 189072u, 4812746u, 8425616u, 4812746u, 54417u, {sim_issue_pickup_motion, 256}, {sim_issue_pickup_motion, 320}, {-1, 0}, {-1, 0}, {30932991, -413839224, 1243086847}, {0, 0, 0}, {0, 0, 0}, {sim_issue_pickup_goal_object, 16}, 4812748u, 200u, 201u, 3u, 0u, 0u, {sim_issue_pickup_game, 0}, {sim_issue_pickup_kinds, 0}, {-1, 939642056}, 0u, 1570, 0, 58, 0},
    {"seed 11007052", 2753040389u, 2107443501u, 0u, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_points, 0}, 0u, 3978632642u, 0u, 2681203861u, 1u, {-1, 0}, {sim_issue_pickup_orders, 114}, {-1, 0}, {-879610830, 798123448, 126865770}, {sim_issue_pickup_defs, 676}, {sim_issue_pickup_players, 0}, {sim_issue_pickup_scripts, 0}, {sim_issue_pickup_orders, 246}, 166u, 250u, 1225072948u, 2u, {sim_issue_pickup_motion, 64}, {-1, 0}, {-1, 0}, {-1004106690, -1584817362, -814851752}, {sim_issue_pickup_defs, 1352}, {sim_issue_pickup_players, 256}, {sim_issue_pickup_scripts, 8}, {sim_issue_pickup_orders, 360}, 22u, 154u, 3640782436u, 5u, 202u, 331925360u, 1878957699u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 114}, {9343064, 14357515, 4457612}, 1462451846u, 797391259u, {-567048735, 2138154598, 1008022712, -892516647, 551333266, 414733189}, {1, 1593110918, -665948828}, 8393777u, 1166861924u, 0u, {sim_issue_pickup_orders, 228}, 4047589956u, {-1, 0}, 4u, 248u, 282602641u, 3154280694u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_orders, 228}, {1713104362, 26707190, 5823427}, 1229317899u, 1094403833u, {359281515, 870852584, -709709790, -178221351, 1941982212, 845075876}, {3, -321637447, 1053293544}, 8451217u, 1587476069u, 0u, {sim_issue_pickup_orders, 342}, 2316361676u, {-1, 0}, 4u, 49u, 3361858860u, 1817163468u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 312}, {-1, 0}, {sim_issue_pickup_orders, 342}, {30798587, 5020462, 17358533}, 4263795061u, 3562192368u, {-25985850, -1399492013, 1497199804, 50029129, -1191389424, 1640367615}, {3, -796774122, 1119351430}, 62033u, 3369860366u, 0u, {-1, 0}, 1479979219u, {-1, 0}, 7u, 139u, 50971753u, 1260113099u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 456}, {13289215, 26297271, 15982395}, 2499449385u, 289800118u, {2027844879, 2038827056, -1467295120, -1957637678, -1137576569, -760493017}, {2, 569616715, -813266970}, 16945u, 3430968654u, 0u, {-1, 0}, 3826284186u, {-1, 0}, 231u, 86u, 653609958u, 2125482082u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-2143665092, -553014238, -1153518108}, 3720505221u, 3076746396u, {-2065646236, -87888766, 1292704331, 650485833, -883561265, -1354055031}, {342407556, 1751072040, 1890918517}, 1137094440u, 1381983001u, 2042600679u, {-1, 0}, 3460564790u, {-1, 0}, 135u, 48u, 2721693238u, 706325993u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-348863141, 7081492, -1267263837}, 2194203570u, 1231253837u, {-837640216, 538309375, 1459742362, 293666067, -898508222, -704268002}, {1173321773, -138729896, -42101792}, 2939631712u, 1331205085u, 4181767372u, {-1, 0}, 351348512u, {-1, 0}, 106u, 53u, 672583315u, 3378387025u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1087607323, 1619886387, -975526490}, 3165359921u, 1693776759u, {-1999195654, -2083385522, -2058460109, 1892432439, 115253170, 1883116006}, {-229403641, -1699366482, -1651670354}, 2530401282u, 1728950219u, 2355130513u, {-1, 0}, 3425707176u, {-1, 0}, 186u, 167u, 4167443570u, 2716285638u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1857754439, -1905632592, 1656438254}, 2782466765u, 2006896813u, {485485416, -774771063, 1813490089, -1116052936, -694268314, -184371153}, {-488231764, -922460747, 350830956}, 2757705422u, 861748909u, 93473225u, {-1, 0}, 3653418012u, {-1, 0}, 188u, 64u, 2035245797u, 929203692u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1673922973, -62053319, 1099899868}, 459986406u, 2064684205u, {1495600527, -368662171, -630667024, -1381793749, 1769427448, -364241956}, {-1895290940, -169040452, 1245296433}, 3878322846u, 1482308962u, 3778552249u, {-1, 0}, 1155601662u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 939528816}, 5, {sim_issue_pickup_defs, 0}, 2912776240u, 1u, 98548933u, 1u, 1u, 1648843078u, 3u, {3, 3}, 18621u, 2761188305u, {2, 3}, 27813u, 4067493419u, {4, 2}, 43970u, 2508362442u, {3, 2}, 9525u, 1086993404u, {2, 2}, 57880u, 1543867791u, {2, 4}, 7700u, 2545019612u, 4812746u, 50337u, 4812746u, 53248u, 4812746u, 8414225u, 4812746u, 8396976u, 4812746u, 54289u, 4812746u, 57985u, 4812746u, 9872u, 4812746u, 8418320u, {sim_issue_pickup_motion, 256}, {sim_issue_pickup_motion, 320}, {-1, 0}, {-1, 0}, {8388608, -953066116, 7864320}, {0, 0, 0}, {0, 0, 0}, {sim_issue_pickup_goal_object, 16}, 4812748u, 200u, 201u, 7u, 0u, 0u, {sim_issue_pickup_game, 0}, {sim_issue_pickup_kinds, 0}, {-1, 939642056}, 0u, 1570, 99, 58, 3},
    {"seed 11007055", 344593156u, 2110064041u, 1u, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_points, 0}, 4u, 2750410334u, 0u, 2646303199u, 257u, {sim_issue_pickup_motion, 0}, {sim_issue_pickup_orders, 228}, {sim_issue_pickup_orders, 114}, {-1658219359, 1476496543, 1540969110}, {sim_issue_pickup_defs, 3380}, {sim_issue_pickup_players, 0}, {sim_issue_pickup_scripts, 0}, {-1, 0}, 167u, 207u, 3774959097u, 258u, {sim_issue_pickup_motion, 64}, {-1, 0}, {-1, 0}, {847600068, -1374734758, 1347294520}, {sim_issue_pickup_defs, 1352}, {sim_issue_pickup_players, 256}, {sim_issue_pickup_scripts, 8}, {sim_issue_pickup_orders, 588}, 103u, 149u, 3238162126u, 2u, 150u, 1955523844u, 2364083187u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 114}, {-1966860221, 5128497, 20141815}, 688979073u, 3868737505u, {-840334029, 1421666580, -94390597, -1651323105, 1247340999, -1151046505}, {2, -934100008, -1793527220}, 180832u, 2842499028u, 0u, {-1, 0}, 2036716031u, {-1, 0}, 6u, 53u, 1094137092u, 1432584045u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 312}, {-1, 0}, {sim_issue_pickup_orders, 228}, {24811574, 248711233, 19332631}, 2765164189u, 627011484u, {-583142774, 251454652, -552690519, -1611864476, 1730976116, 1951272405}, {3, 1867062422, -677075557}, 8414736u, 2184679812u, 0u, {sim_issue_pickup_orders, 342}, 1893865831u, {-1, 0}, 4u, 23u, 662700577u, 3746187745u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 342}, {27498072, 26370510, 3182253}, 1112103487u, 1222597048u, {-555154996, 617556516, -252537151, -411689644, -1085446022, 1510345275}, {3, 1990758598, -222547618}, 41137u, 1570437831u, 0u, {sim_issue_pickup_orders, 456}, 1518432102u, {-1, 0}, 3u, 8u, 521902748u, 3846568954u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 312}, {sim_issue_pickup_orders, 246}, {sim_issue_pickup_orders, 456}, {20633994, 2960588, 29224647}, 3588177117u, 2060728863u, {1331904084, 1033693696, -1152649298, 1920269137, 1321932318, -1391410342}, {1, -761213769, -1375769428}, 22193u, 3613395812u, 0u, {-1, 0}, 395373602u, {-1, 0}, 3u, 72u, 4102178833u, 226946289u, {-1, 0}, {sim_issue_pickup_units, 312}, {sim_issue_pickup_orders, 474}, {sim_issue_pickup_orders, 570}, {14748844, 24549509, 28035325}, 2280109231u, 1598025430u, {-28669148, 1256573651, -2075807092, 1888574278, 617570810, -688327230}, {0, 540183029, 1351499539}, 8421377u, 1687899953u, 0u, {-1, 0}, 2731563119u, {-1, 0}, 59u, 115u, 222881720u, 641860487u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1603746978, -1201097537, 1897888704}, 1384229523u, 2645349946u, {-367451025, 469813125, -1694705059, 928524870, 1880005262, -927043839}, {-1365772178, 1658324163, 709552515}, 2553083390u, 3572883543u, 1998172456u, {-1, 0}, 1722722166u, {-1, 0}, 150u, 124u, 2296316562u, 2032381012u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1718851072, -1925157722, -1706461876}, 687163580u, 3182658029u, {2085003882, -1451394161, -945845847, -469963396, -1271326475, 1943642022}, {1166182832, -2111504726, -1547191790}, 3292518992u, 3519903914u, 2782461702u, {-1, 0}, 4248052058u, {-1, 0}, 117u, 120u, 3590958944u, 2673741010u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-2042096208, 456437295, 1355817911}, 3229341028u, 3761637871u, {7656490, -993332462, -810076538, 94086293, 1345240625, 2062771557}, {-576321782, -1246856055, 1037259606}, 2693704138u, 3276648753u, 3625900804u, {-1, 0}, 1823804891u, {-1, 0}, 220u, 118u, 491271697u, 1791582548u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1701083515, -1558108256, 2105142538}, 1539908006u, 2152076632u, {525054446, 1203695605, -767534987, -258208110, 1484828821, -1663775652}, {-1363767149, -398649631, 381903281}, 609936811u, 1696105052u, 3744736853u, {-1, 0}, 606854890u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 939528816}, 2, {sim_issue_pickup_defs, 0}, 285071401u, 1u, 4236819560u, 2u, 1u, 324659961u, 0u, {4, 4}, 38545u, 4007486138u, {2, 2}, 35365u, 2974563354u, {3, 4}, 48219u, 2960930478u, {4, 1}, 4368u, 697222131u, {3, 3}, 19155u, 2281697534u, {4, 1}, 17093u, 2806653698u, 4812746u, 8426017u, 4812746u, 8414801u, 4812746u, 8401040u, 4812746u, 8414769u, 4812746u, 30337u, 4812746u, 8413696u, 4812746u, 8442993u, 4812746u, 5808u, {sim_issue_pickup_motion, 256}, {sim_issue_pickup_motion, 320}, {-1, 0}, {-1, 0}, {25690112, 1470023813, 3145727}, {0, 0, 0}, {0, 0, 0}, {sim_issue_pickup_goal_object, 16}, 4812748u, 200u, 201u, 4u, 0u, 0u, {sim_issue_pickup_game, 0}, {sim_issue_pickup_kinds, 0}, {-1, 939642056}, 0u, 1669, 121, 61, 6},
    {"seed 11007057", 683388932u, 4003987673u, 1u, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_points, 0}, 4u, 1387481441u, 0u, 2367001877u, 1u, {-1, 0}, {sim_issue_pickup_orders, 114}, {-1, 0}, {-939454272, -1456087988, 1161230162}, {sim_issue_pickup_defs, 1352}, {sim_issue_pickup_players, 0}, {sim_issue_pickup_scripts, 0}, {-1, 0}, 232u, 99u, 151128657u, 2u, {sim_issue_pickup_motion, 64}, {-1, 0}, {-1, 0}, {-1067683269, -1921149962, -546651497}, {sim_issue_pickup_defs, 676}, {sim_issue_pickup_players, 256}, {sim_issue_pickup_scripts, 8}, {sim_issue_pickup_orders, 132}, 94u, 42u, 956622218u, 6u, 169u, 3251327588u, 3682038599u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 312}, {-1, 0}, {sim_issue_pickup_orders, 114}, {1577420499, 10412740, 22818848}, 1606065148u, 2489757278u, {1946460040, 424174130, -1261748715, -1305016911, 44077777, 263057196}, {2, -1873584577, -1995653803}, 21184u, 1219327632u, 0u, {sim_issue_pickup_orders, 228}, 698331215u, {-1, 0}, 4u, 207u, 705044525u, 779948716u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 228}, {1776877658, 311831, 28124924}, 3074892501u, 816365627u, {1029257708, 1458712350, 1898787926, 592736037, 2023987165, 1096707281}, {5, 1144194236, -1338619090}, 18017u, 2793334196u, 0u, {-1, 0}, 599999184u, {-1, 0}, 4u, 100u, 3203886736u, 932030274u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 342}, {-651425161, 20645771, 21681561}, 876797061u, 2509973228u, {-644016209, 376539515, -863920044, -371139023, -1225366686, 702143439}, {1, -609139877, -2003760010}, 8423121u, 3639004842u, 0u, {-1, 0}, 658655315u, {-1, 0}, 75u, 100u, 3560199415u, 2348412898u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1991993568, 1867236179, -216747869}, 3306989123u, 1799961481u, {-885027019, 1644132729, 1423170609, -974612229, 134603648, 985829114}, {144872948, 429598650, -790136692}, 3240757655u, 2198706939u, 974043282u, {-1, 0}, 1317883292u, {-1, 0}, 99u, 209u, 3803716782u, 3298306872u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-32099545, 908799198, 631793094}, 184981646u, 3673269285u, {551227647, 442425917, 87885585, 506579518, -910874331, -22654259}, {-1425867022, 1866749724, 1364401199}, 1745505732u, 401178301u, 1072076514u, {-1, 0}, 1248767903u, {-1, 0}, 113u, 200u, 232450617u, 1126280343u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1596092914, 848598656, -1461972254}, 2055779298u, 4067194520u, {-346664921, 184987982, 2026693881, 1847946448, -1268863761, 1504509390}, {79595076, 1522262943, -3534949}, 2032083047u, 1063408430u, 3589446669u, {-1, 0}, 1209833908u, {-1, 0}, 1u, 83u, 854160712u, 2488211048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1496872951, -1357447510, 1756585899}, 1803681544u, 3631903288u, {1369054694, 1459374677, 694563918, 304084121, 2098788671, 635055136}, {1805491695, -601739745, -1512972529}, 1480487671u, 1518068007u, 3988607752u, {-1, 0}, 3159518246u, {-1, 0}, 109u, 157u, 3801573736u, 4176984085u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-245964273, -1879735292, -774476674}, 2540562450u, 1738021253u, {-239472143, 1064398962, 1050157421, 1812339415, 1154024025, -188738792}, {583950697, 847639832, 150000235}, 1158339989u, 3384159209u, 2510994444u, {-1, 0}, 2269183545u, {-1, 0}, 58u, 179u, 1088096441u, 407581631u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1180600191, 1083402489, -1677223457}, 2293597793u, 927920637u, {-950694427, -1412709199, -1192481025, -1689658202, -1149971000, 410345710}, {964141466, 1708417080, -743338255}, 2945722118u, 1173005628u, 954769114u, {-1, 0}, 1296737059u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 939528816}, 5, {sim_issue_pickup_defs, 0}, 1478235629u, 1u, 449570363u, 2u, 1u, 3826925221u, 2u, {2, 1}, 35593u, 3658950402u, {4, 4}, 8829u, 3832461316u, {1, 3}, 15139u, 592731261u, {3, 1}, 7866u, 2875419361u, {3, 2}, 23402u, 1294643049u, {2, 3}, 63486u, 3242497690u, 4812746u, 58448u, 4812746u, 8433664u, 4812746u, 45185u, 4812746u, 8427248u, 4812746u, 41472u, 4812746u, 8430176u, 4812746u, 4657u, 4812746u, 9936u, {sim_issue_pickup_motion, 256}, {sim_issue_pickup_motion, 320}, {-1, 0}, {-1, 0}, {1775239167, 1799198306, 28835839}, {0, 0, 0}, {0, 0, 0}, {sim_issue_pickup_goal_object, 16}, 4812748u, 200u, 201u, 3u, 0u, 0u, {sim_issue_pickup_game, 0}, {sim_issue_pickup_kinds, 0}, {-1, 939642056}, 0u, 1790, 104, 67, 5},
    {"seed 11007067", 3921876487u, 3708808311u, 1u, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_points, 0}, 5u, 1442224890u, 0u, 485568075u, 1u, {-1, 0}, {sim_issue_pickup_orders, 114}, {-1, 0}, {593777352, -1902261098, -689048271}, {sim_issue_pickup_defs, 0}, {sim_issue_pickup_players, 0}, {sim_issue_pickup_scripts, 0}, {sim_issue_pickup_orders, 474}, 78u, 40u, 2164478369u, 258u, {sim_issue_pickup_motion, 64}, {-1, 0}, {-1, 0}, {1858243408, -893778940, -849157575}, {sim_issue_pickup_defs, 3380}, {sim_issue_pickup_players, 256}, {sim_issue_pickup_scripts, 8}, {sim_issue_pickup_orders, 132}, 166u, 254u, 2031085300u, 1u, 104u, 3094767940u, 3733778121u, {sim_issue_pickup_units, 0}, {sim_issue_pickup_units, 312}, {-1, 0}, {sim_issue_pickup_orders, 114}, {7567702, 8652591, 18974419}, 2165832742u, 2901634703u, {-444650018, 408508988, 1355199955, 1240353613, -1871525170, -330914501}, {3, 556402116, 1405359277}, 21665u, 4093146422u, 0u, {sim_issue_pickup_orders, 342}, 1451735225u, {-1, 0}, 4u, 168u, 4110557988u, 2646182263u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 228}, {16399702, 10291599, 14379128}, 3092724562u, 3096956236u, {1727256499, -1666019439, 1700392721, 1338477260, 1834280419, -856203273}, {5, 229770924, -510417921}, 8225u, 1795206942u, 0u, {-1, 0}, 2726911375u, {-1, 0}, 7u, 189u, 2819420928u, 4227444404u, {sim_issue_pickup_units, 0}, {-1, 0}, {-1, 0}, {sim_issue_pickup_orders, 342}, {29985219, 13304463, 20896518}, 3839691177u, 4176044285u, {1243871814, -1743831405, -2072949027, 419281160, 1413558822, 851226532}, {2, -1993131901, 709287378}, 16544u, 1871318083u, 0u, {-1, 0}, 3998028546u, {-1, 0}, 6u, 8u, 1686829376u, 1342076593u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 0}, {sim_issue_pickup_orders, 456}, {26191950, 19382712, 778865070}, 1417401922u, 4173570683u, {488375197, 814893162, 1249484805, -1319184359, 568617943, 1061514904}, {5, -411371423, -1230631142}, 8446640u, 949950010u, 0u, {-1, 0}, 2438945238u, {-1, 0}, 202u, 131u, 1027226734u, 743434133u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-954673493, 1685508589, 1999566792}, 2468595523u, 2461107814u, {-304087976, 1489656626, 1714310756, 1404152629, -1137691746, -231311009}, {-1632797199, 326888056, -1464897246}, 2548653703u, 990245883u, 706804102u, {-1, 0}, 2534687438u, {-1, 0}, 104u, 16u, 498194376u, 3461368300u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {718856474, -376637817, -1663465463}, 382149189u, 2742065986u, {-1291261298, 1702283746, 890253095, 778976509, -674436955, 299226345}, {-1034123027, 996223213, -773030477}, 2501665118u, 1069684069u, 3502240146u, {-1, 0}, 4281957460u, {-1, 0}, 173u, 119u, 1679214998u, 430880644u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {613700939, 1771120885, -579176206}, 3739896256u, 1838302985u, {-1960983632, 1578146469, -439903001, -583692662, -260315144, 470849274}, {-684334531, 87852804, 777384106}, 2556422602u, 3384144985u, 2430801670u, {-1, 0}, 2994106087u, {-1, 0}, 114u, 27u, 3046280638u, 1619184172u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {19762991, -1446060501, 863724270}, 3153535709u, 2855865451u, {-47112303, 111759088, -1046712277, -1128281337, -29477656, 751189913}, {-1919407517, -1839870167, 1571792081}, 2408569131u, 3791318206u, 834872200u, {-1, 0}, 3824362353u, {-1, 0}, 95u, 48u, 1723050865u, 1752027519u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1710664802, -1088176189, -743649682}, 105136286u, 1152332053u, {-214578637, 67268170, 1890213711, 1396178734, 916406695, 198316210}, {1900740176, -23213296, -1207765745}, 852471198u, 687720992u, 2794052988u, {-1, 0}, 971271695u, {-1, 0}, {sim_issue_pickup_units, 0}, {-1, 939528816}, 5, {sim_issue_pickup_defs, 0}, 23927695u, 1u, 3461862586u, 3u, 1u, 3073648223u, 1u, {1, 2}, 39048u, 1275341728u, {1, 3}, 34369u, 990876679u, {2, 3}, 2202u, 1885165138u, {3, 1}, 616u, 4286948360u, {3, 2}, 34987u, 2945620148u, {3, 4}, 30022u, 1707790128u, 4812746u, 8430081u, 4812746u, 34480u, 4812746u, 12801u, 4812746u, 4785u, 4812746u, 38625u, 4812746u, 57984u, 4812746u, 61584u, 4812746u, 8443409u, {sim_issue_pickup_motion, 256}, {sim_issue_pickup_motion, 320}, {-1, 0}, {-1, 0}, {28835840, 1997510086, 20971519}, {0, 0, 0}, {0, 0, 0}, {sim_issue_pickup_goal_object, 16}, 4812748u, 200u, 201u, 4u, 0u, 0u, {sim_issue_pickup_game, 0}, {sim_issue_pickup_kinds, 0}, {-1, 939642056}, 0u, 1894, 101, 72, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SimIssuePickupChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SimIssuePickupChange sim_issue_pickup_changes[] = {
    {sim_issue_pickup_units, 96, 0xe4},
    {sim_issue_pickup_units, 97, 0x13},
    {sim_issue_pickup_units, 99, 0x38},
    {sim_issue_pickup_units, 408, 0x56},
    {sim_issue_pickup_units, 409, 0x14},
    {sim_issue_pickup_units, 411, 0x38},
    {sim_issue_pickup_units, 508, 0xf6},
    {sim_issue_pickup_orders, 228, 0x14},
    {sim_issue_pickup_orders, 229, 0x28},
    {sim_issue_pickup_orders, 230, 0x5f},
    {sim_issue_pickup_orders, 232, 0x05},
    {sim_issue_pickup_orders, 233, 0x00},
    {sim_issue_pickup_orders, 234, 0x00},
    {sim_issue_pickup_orders, 235, 0x00},
    {sim_issue_pickup_orders, 236, 0x00},
    {sim_issue_pickup_orders, 237, 0x00},
    {sim_issue_pickup_orders, 238, 0xff},
    {sim_issue_pickup_orders, 239, 0xff},
    {sim_issue_pickup_orders, 240, 0xff},
    {sim_issue_pickup_orders, 241, 0xff},
    {sim_issue_pickup_orders, 243, 0x10},
    {sim_issue_pickup_orders, 245, 0x38},
    {sim_issue_pickup_orders, 246, 0xf4},
    {sim_issue_pickup_orders, 247, 0x31},
    {sim_issue_pickup_orders, 248, 0x5f},
    {sim_issue_pickup_orders, 250, 0x38},
    {sim_issue_pickup_orders, 251, 0x11},
    {sim_issue_pickup_orders, 253, 0x38},
    {sim_issue_pickup_orders, 254, 0x84},
    {sim_issue_pickup_orders, 255, 0x13},
    {sim_issue_pickup_orders, 257, 0x38},
    {sim_issue_pickup_orders, 258, 0xe4},
    {sim_issue_pickup_orders, 259, 0x13},
    {sim_issue_pickup_orders, 261, 0x38},
    {sim_issue_pickup_orders, 262, 0x6e},
    {sim_issue_pickup_orders, 263, 0x87},
    {sim_issue_pickup_orders, 264, 0x49},
    {sim_issue_pickup_orders, 265, 0xe8},
    {sim_issue_pickup_orders, 266, 0xbc},
    {sim_issue_pickup_orders, 267, 0x4c},
    {sim_issue_pickup_orders, 268, 0x21},
    {sim_issue_pickup_orders, 269, 0xcc},
    {sim_issue_pickup_orders, 270, 0x87},
    {sim_issue_pickup_orders, 271, 0x72},
    {sim_issue_pickup_orders, 272, 0x61},
    {sim_issue_pickup_orders, 273, 0x53},
    {sim_issue_pickup_orders, 274, 0x00},
    {sim_issue_pickup_orders, 275, 0x00},
    {sim_issue_pickup_orders, 276, 0x00},
    {sim_issue_pickup_orders, 277, 0x00},
    {sim_issue_pickup_orders, 278, 0x00},
    {sim_issue_pickup_orders, 279, 0x00},
    {sim_issue_pickup_orders, 280, 0x00},
    {sim_issue_pickup_orders, 281, 0x00},
    {sim_issue_pickup_orders, 282, 0x00},
    {sim_issue_pickup_orders, 283, 0x00},
    {sim_issue_pickup_orders, 284, 0x00},
    {sim_issue_pickup_orders, 285, 0x00},
    {sim_issue_pickup_orders, 286, 0x00},
    {sim_issue_pickup_orders, 287, 0x00},
    {sim_issue_pickup_orders, 288, 0x00},
    {sim_issue_pickup_orders, 289, 0x00},
    {sim_issue_pickup_orders, 290, 0x00},
    {sim_issue_pickup_orders, 291, 0x00},
    {sim_issue_pickup_orders, 292, 0x00},
    {sim_issue_pickup_orders, 293, 0x00},
    {sim_issue_pickup_orders, 294, 0x00},
    {sim_issue_pickup_orders, 295, 0x00},
    {sim_issue_pickup_orders, 296, 0x00},
    {sim_issue_pickup_orders, 297, 0x00},
    {sim_issue_pickup_orders, 298, 0x00},
    {sim_issue_pickup_orders, 299, 0x00},
    {sim_issue_pickup_orders, 300, 0x00},
    {sim_issue_pickup_orders, 301, 0x00},
    {sim_issue_pickup_orders, 302, 0x00},
    {sim_issue_pickup_orders, 303, 0x00},
    {sim_issue_pickup_orders, 304, 0x00},
    {sim_issue_pickup_orders, 305, 0x00},
    {sim_issue_pickup_orders, 306, 0x03},
    {sim_issue_pickup_orders, 307, 0x00},
    {sim_issue_pickup_orders, 308, 0x00},
    {sim_issue_pickup_orders, 309, 0x00},
    {sim_issue_pickup_orders, 310, 0xc2},
    {sim_issue_pickup_orders, 311, 0xf0},
    {sim_issue_pickup_orders, 312, 0x87},
    {sim_issue_pickup_orders, 313, 0x81},
    {sim_issue_pickup_orders, 314, 0x00},
    {sim_issue_pickup_orders, 315, 0x00},
    {sim_issue_pickup_orders, 316, 0x00},
    {sim_issue_pickup_orders, 317, 0x00},
    {sim_issue_pickup_orders, 318, 0xc1},
    {sim_issue_pickup_orders, 319, 0x52},
    {sim_issue_pickup_orders, 320, 0x80},
    {sim_issue_pickup_orders, 321, 0x00},
    {sim_issue_pickup_orders, 322, 0x4a},
    {sim_issue_pickup_orders, 323, 0x0d},
    {sim_issue_pickup_orders, 324, 0x5e},
    {sim_issue_pickup_orders, 325, 0xeb},
    {sim_issue_pickup_orders, 326, 0x00},
    {sim_issue_pickup_orders, 327, 0x00},
    {sim_issue_pickup_orders, 328, 0x00},
    {sim_issue_pickup_orders, 329, 0x00},
    {sim_issue_pickup_orders, 334, 0x00},
    {sim_issue_pickup_orders, 335, 0x00},
    {sim_issue_pickup_orders, 336, 0x00},
    {sim_issue_pickup_orders, 337, 0x00},
    {sim_issue_pickup_orders, 342, 0x14},
    {sim_issue_pickup_orders, 343, 0x28},
    {sim_issue_pickup_orders, 344, 0x5f},
    {sim_issue_pickup_orders, 346, 0x03},
    {sim_issue_pickup_orders, 347, 0x00},
    {sim_issue_pickup_orders, 348, 0x00},
    {sim_issue_pickup_orders, 349, 0x00},
    {sim_issue_pickup_orders, 350, 0x00},
    {sim_issue_pickup_orders, 351, 0x00},
    {sim_issue_pickup_orders, 352, 0xff},
    {sim_issue_pickup_orders, 353, 0xff},
    {sim_issue_pickup_orders, 354, 0xff},
    {sim_issue_pickup_orders, 355, 0xff},
    {sim_issue_pickup_orders, 356, 0x38},
    {sim_issue_pickup_orders, 357, 0x11},
    {sim_issue_pickup_orders, 359, 0x38},
    {sim_issue_pickup_orders, 360, 0xf4},
    {sim_issue_pickup_orders, 361, 0x31},
    {sim_issue_pickup_orders, 362, 0x5f},
    {sim_issue_pickup_orders, 372, 0x56},
    {sim_issue_pickup_orders, 373, 0x14},
    {sim_issue_pickup_orders, 375, 0x38},
    {sim_issue_pickup_orders, 376, 0x00},
    {sim_issue_pickup_orders, 377, 0x00},
    {sim_issue_pickup_orders, 378, 0x00},
    {sim_issue_pickup_orders, 379, 0x00},
    {sim_issue_pickup_orders, 380, 0x00},
    {sim_issue_pickup_orders, 381, 0x00},
    {sim_issue_pickup_orders, 382, 0x00},
    {sim_issue_pickup_orders, 383, 0x00},
    {sim_issue_pickup_orders, 384, 0x00},
    {sim_issue_pickup_orders, 385, 0x00},
    {sim_issue_pickup_orders, 386, 0x00},
    {sim_issue_pickup_orders, 387, 0x00},
    {sim_issue_pickup_orders, 388, 0x00},
    {sim_issue_pickup_orders, 389, 0x00},
    {sim_issue_pickup_orders, 390, 0x00},
    {sim_issue_pickup_orders, 391, 0x00},
    {sim_issue_pickup_orders, 392, 0x00},
    {sim_issue_pickup_orders, 393, 0x00},
    {sim_issue_pickup_orders, 394, 0x00},
    {sim_issue_pickup_orders, 395, 0x00},
    {sim_issue_pickup_orders, 396, 0x00},
    {sim_issue_pickup_orders, 397, 0x00},
    {sim_issue_pickup_orders, 398, 0x00},
    {sim_issue_pickup_orders, 399, 0x00},
    {sim_issue_pickup_orders, 400, 0x00},
    {sim_issue_pickup_orders, 401, 0x00},
    {sim_issue_pickup_orders, 402, 0x00},
    {sim_issue_pickup_orders, 403, 0x00},
    {sim_issue_pickup_orders, 404, 0x00},
    {sim_issue_pickup_orders, 405, 0x00},
    {sim_issue_pickup_orders, 406, 0x00},
    {sim_issue_pickup_orders, 407, 0x00},
    {sim_issue_pickup_orders, 408, 0x00},
    {sim_issue_pickup_orders, 409, 0x00},
    {sim_issue_pickup_orders, 410, 0x00},
    {sim_issue_pickup_orders, 411, 0x00},
    {sim_issue_pickup_orders, 412, 0x00},
    {sim_issue_pickup_orders, 413, 0x00},
    {sim_issue_pickup_orders, 414, 0x00},
    {sim_issue_pickup_orders, 415, 0x00},
    {sim_issue_pickup_orders, 416, 0x00},
    {sim_issue_pickup_orders, 417, 0x00},
    {sim_issue_pickup_orders, 418, 0x00},
    {sim_issue_pickup_orders, 419, 0x00},
    {sim_issue_pickup_orders, 420, 0x00},
    {sim_issue_pickup_orders, 421, 0x00},
    {sim_issue_pickup_orders, 422, 0x00},
    {sim_issue_pickup_orders, 423, 0x00},
    {sim_issue_pickup_orders, 424, 0x00},
    {sim_issue_pickup_orders, 425, 0x00},
    {sim_issue_pickup_orders, 426, 0x00},
    {sim_issue_pickup_orders, 427, 0x00},
    {sim_issue_pickup_orders, 428, 0x00},
    {sim_issue_pickup_orders, 429, 0x00},
    {sim_issue_pickup_orders, 430, 0x00},
    {sim_issue_pickup_orders, 431, 0x00},
    {sim_issue_pickup_orders, 432, 0x01},
    {sim_issue_pickup_orders, 433, 0x30},
    {sim_issue_pickup_orders, 434, 0x80},
    {sim_issue_pickup_orders, 435, 0x00},
    {sim_issue_pickup_orders, 436, 0x4a},
    {sim_issue_pickup_orders, 437, 0x0d},
    {sim_issue_pickup_orders, 438, 0x5e},
    {sim_issue_pickup_orders, 439, 0xeb},
    {sim_issue_pickup_orders, 440, 0x00},
    {sim_issue_pickup_orders, 441, 0x00},
    {sim_issue_pickup_orders, 442, 0x00},
    {sim_issue_pickup_orders, 443, 0x00},
    {sim_issue_pickup_orders, 448, 0x00},
    {sim_issue_pickup_orders, 449, 0x00},
    {sim_issue_pickup_orders, 450, 0x00},
    {sim_issue_pickup_orders, 451, 0x00},
    {sim_issue_pickup_units, 100, 0xe4},
    {sim_issue_pickup_units, 101, 0x13},
    {sim_issue_pickup_units, 103, 0x38},
    {sim_issue_pickup_orders, 228, 0x14},
    {sim_issue_pickup_orders, 229, 0x28},
    {sim_issue_pickup_orders, 230, 0x5f},
    {sim_issue_pickup_orders, 232, 0x05},
    {sim_issue_pickup_orders, 233, 0x00},
    {sim_issue_pickup_orders, 234, 0x00},
    {sim_issue_pickup_orders, 235, 0x00},
    {sim_issue_pickup_orders, 236, 0x00},
    {sim_issue_pickup_orders, 237, 0x00},
    {sim_issue_pickup_orders, 238, 0xff},
    {sim_issue_pickup_orders, 239, 0xff},
    {sim_issue_pickup_orders, 240, 0xff},
    {sim_issue_pickup_orders, 241, 0xff},
    {sim_issue_pickup_orders, 243, 0x10},
    {sim_issue_pickup_orders, 245, 0x38},
    {sim_issue_pickup_orders, 246, 0xf4},
    {sim_issue_pickup_orders, 247, 0x31},
    {sim_issue_pickup_orders, 248, 0x5f},
    {sim_issue_pickup_orders, 258, 0xe4},
    {sim_issue_pickup_orders, 259, 0x13},
    {sim_issue_pickup_orders, 261, 0x38},
    {sim_issue_pickup_orders, 262, 0x8f},
    {sim_issue_pickup_orders, 263, 0xa3},
    {sim_issue_pickup_orders, 264, 0x19},
    {sim_issue_pickup_orders, 265, 0xf4},
    {sim_issue_pickup_orders, 266, 0xdb},
    {sim_issue_pickup_orders, 267, 0x54},
    {sim_issue_pickup_orders, 268, 0x6c},
    {sim_issue_pickup_orders, 269, 0xcd},
    {sim_issue_pickup_orders, 270, 0x20},
    {sim_issue_pickup_orders, 271, 0xf3},
    {sim_issue_pickup_orders, 272, 0x15},
    {sim_issue_pickup_orders, 273, 0xb9},
    {sim_issue_pickup_orders, 274, 0x00},
    {sim_issue_pickup_orders, 275, 0x00},
    {sim_issue_pickup_orders, 276, 0x00},
    {sim_issue_pickup_orders, 277, 0x00},
    {sim_issue_pickup_orders, 278, 0x00},
    {sim_issue_pickup_orders, 279, 0x00},
    {sim_issue_pickup_orders, 280, 0x00},
    {sim_issue_pickup_orders, 281, 0x00},
    {sim_issue_pickup_orders, 282, 0x00},
    {sim_issue_pickup_orders, 283, 0x00},
    {sim_issue_pickup_orders, 284, 0x00},
    {sim_issue_pickup_orders, 285, 0x00},
    {sim_issue_pickup_orders, 286, 0x00},
    {sim_issue_pickup_orders, 287, 0x00},
    {sim_issue_pickup_orders, 288, 0x00},
    {sim_issue_pickup_orders, 289, 0x00},
    {sim_issue_pickup_orders, 290, 0x00},
    {sim_issue_pickup_orders, 291, 0x00},
    {sim_issue_pickup_orders, 292, 0x00},
    {sim_issue_pickup_orders, 293, 0x00},
    {sim_issue_pickup_orders, 294, 0x00},
    {sim_issue_pickup_orders, 295, 0x00},
    {sim_issue_pickup_orders, 296, 0x00},
    {sim_issue_pickup_orders, 297, 0x00},
    {sim_issue_pickup_orders, 298, 0x00},
    {sim_issue_pickup_orders, 299, 0x00},
    {sim_issue_pickup_orders, 300, 0x00},
    {sim_issue_pickup_orders, 301, 0x00},
    {sim_issue_pickup_orders, 302, 0x00},
    {sim_issue_pickup_orders, 303, 0x00},
    {sim_issue_pickup_orders, 304, 0x00},
    {sim_issue_pickup_orders, 305, 0x00},
    {sim_issue_pickup_orders, 306, 0x04},
    {sim_issue_pickup_orders, 307, 0x00},
    {sim_issue_pickup_orders, 308, 0x00},
    {sim_issue_pickup_orders, 309, 0x00},
    {sim_issue_pickup_orders, 310, 0xc6},
    {sim_issue_pickup_orders, 311, 0xc9},
    {sim_issue_pickup_orders, 312, 0xa1},
    {sim_issue_pickup_orders, 313, 0xb2},
    {sim_issue_pickup_orders, 314, 0x00},
    {sim_issue_pickup_orders, 315, 0x00},
    {sim_issue_pickup_orders, 316, 0x00},
    {sim_issue_pickup_orders, 317, 0x00},
    {sim_issue_pickup_orders, 318, 0xc1},
    {sim_issue_pickup_orders, 319, 0x90},
    {sim_issue_pickup_orders, 320, 0x02},
    {sim_issue_pickup_orders, 321, 0x00},
    {sim_issue_pickup_orders, 322, 0x03},
    {sim_issue_pickup_orders, 323, 0x25},
    {sim_issue_pickup_orders, 324, 0x6f},
    {sim_issue_pickup_orders, 325, 0x89},
    {sim_issue_pickup_orders, 326, 0x00},
    {sim_issue_pickup_orders, 327, 0x00},
    {sim_issue_pickup_orders, 328, 0x00},
    {sim_issue_pickup_orders, 329, 0x00},
    {sim_issue_pickup_orders, 334, 0x00},
    {sim_issue_pickup_orders, 335, 0x00},
    {sim_issue_pickup_orders, 336, 0x00},
    {sim_issue_pickup_orders, 337, 0x00},
    {sim_issue_pickup_units, 96, 0xe4},
    {sim_issue_pickup_units, 97, 0x13},
    {sim_issue_pickup_units, 99, 0x38},
    {sim_issue_pickup_orders, 228, 0x14},
    {sim_issue_pickup_orders, 229, 0x28},
    {sim_issue_pickup_orders, 230, 0x5f},
    {sim_issue_pickup_orders, 232, 0x01},
    {sim_issue_pickup_orders, 233, 0x00},
    {sim_issue_pickup_orders, 234, 0x00},
    {sim_issue_pickup_orders, 235, 0x00},
    {sim_issue_pickup_orders, 236, 0x00},
    {sim_issue_pickup_orders, 237, 0x00},
    {sim_issue_pickup_orders, 238, 0xff},
    {sim_issue_pickup_orders, 239, 0xff},
    {sim_issue_pickup_orders, 240, 0xff},
    {sim_issue_pickup_orders, 241, 0xff},
    {sim_issue_pickup_orders, 243, 0x10},
    {sim_issue_pickup_orders, 245, 0x38},
    {sim_issue_pickup_orders, 246, 0xf4},
    {sim_issue_pickup_orders, 247, 0x31},
    {sim_issue_pickup_orders, 248, 0x5f},
    {sim_issue_pickup_orders, 258, 0xe4},
    {sim_issue_pickup_orders, 259, 0x13},
    {sim_issue_pickup_orders, 261, 0x38},
    {sim_issue_pickup_orders, 262, 0x82},
    {sim_issue_pickup_orders, 263, 0x6d},
    {sim_issue_pickup_orders, 264, 0x30},
    {sim_issue_pickup_orders, 265, 0x02},
    {sim_issue_pickup_orders, 266, 0x02},
    {sim_issue_pickup_orders, 267, 0x62},
    {sim_issue_pickup_orders, 268, 0x85},
    {sim_issue_pickup_orders, 269, 0xff},
    {sim_issue_pickup_orders, 270, 0xe0},
    {sim_issue_pickup_orders, 271, 0x77},
    {sim_issue_pickup_orders, 272, 0x64},
    {sim_issue_pickup_orders, 273, 0x2b},
    {sim_issue_pickup_orders, 274, 0x00},
    {sim_issue_pickup_orders, 275, 0x00},
    {sim_issue_pickup_orders, 276, 0x00},
    {sim_issue_pickup_orders, 277, 0x00},
    {sim_issue_pickup_orders, 278, 0x00},
    {sim_issue_pickup_orders, 279, 0x00},
    {sim_issue_pickup_orders, 280, 0x00},
    {sim_issue_pickup_orders, 281, 0x00},
    {sim_issue_pickup_orders, 282, 0x00},
    {sim_issue_pickup_orders, 283, 0x00},
    {sim_issue_pickup_orders, 284, 0x00},
    {sim_issue_pickup_orders, 285, 0x00},
    {sim_issue_pickup_orders, 286, 0x00},
    {sim_issue_pickup_orders, 287, 0x00},
    {sim_issue_pickup_orders, 288, 0x00},
    {sim_issue_pickup_orders, 289, 0x00},
    {sim_issue_pickup_orders, 290, 0x00},
    {sim_issue_pickup_orders, 291, 0x00},
    {sim_issue_pickup_orders, 292, 0x00},
    {sim_issue_pickup_orders, 293, 0x00},
    {sim_issue_pickup_orders, 294, 0x00},
    {sim_issue_pickup_orders, 295, 0x00},
    {sim_issue_pickup_orders, 296, 0x00},
    {sim_issue_pickup_orders, 297, 0x00},
    {sim_issue_pickup_orders, 298, 0x00},
    {sim_issue_pickup_orders, 299, 0x00},
    {sim_issue_pickup_orders, 300, 0x00},
    {sim_issue_pickup_orders, 301, 0x00},
    {sim_issue_pickup_orders, 302, 0x00},
    {sim_issue_pickup_orders, 303, 0x00},
    {sim_issue_pickup_orders, 304, 0x00},
    {sim_issue_pickup_orders, 305, 0x00},
    {sim_issue_pickup_orders, 306, 0x04},
    {sim_issue_pickup_orders, 307, 0x00},
    {sim_issue_pickup_orders, 308, 0x00},
    {sim_issue_pickup_orders, 309, 0x00},
    {sim_issue_pickup_orders, 310, 0xe8},
    {sim_issue_pickup_orders, 311, 0x3e},
    {sim_issue_pickup_orders, 312, 0xa1},
    {sim_issue_pickup_orders, 313, 0x57},
    {sim_issue_pickup_orders, 314, 0x00},
    {sim_issue_pickup_orders, 315, 0x00},
    {sim_issue_pickup_orders, 316, 0x00},
    {sim_issue_pickup_orders, 317, 0x00},
    {sim_issue_pickup_orders, 318, 0xc1},
    {sim_issue_pickup_orders, 319, 0x10},
    {sim_issue_pickup_orders, 320, 0x00},
    {sim_issue_pickup_orders, 321, 0x00},
    {sim_issue_pickup_orders, 322, 0x34},
    {sim_issue_pickup_orders, 323, 0x7f},
    {sim_issue_pickup_orders, 324, 0xb0},
    {sim_issue_pickup_orders, 325, 0x5b},
    {sim_issue_pickup_orders, 326, 0x00},
    {sim_issue_pickup_orders, 327, 0x00},
    {sim_issue_pickup_orders, 328, 0x00},
    {sim_issue_pickup_orders, 329, 0x00},
    {sim_issue_pickup_orders, 334, 0x00},
    {sim_issue_pickup_orders, 335, 0x00},
    {sim_issue_pickup_orders, 336, 0x00},
    {sim_issue_pickup_orders, 337, 0x00},
    {sim_issue_pickup_units, 96, 0xc8},
    {sim_issue_pickup_units, 97, 0x14},
    {sim_issue_pickup_orders, 456, 0x14},
    {sim_issue_pickup_orders, 457, 0x28},
    {sim_issue_pickup_orders, 458, 0x5f},
    {sim_issue_pickup_orders, 460, 0x03},
    {sim_issue_pickup_orders, 461, 0x00},
    {sim_issue_pickup_orders, 462, 0x00},
    {sim_issue_pickup_orders, 463, 0x00},
    {sim_issue_pickup_orders, 464, 0x00},
    {sim_issue_pickup_orders, 465, 0x00},
    {sim_issue_pickup_orders, 466, 0xff},
    {sim_issue_pickup_orders, 467, 0xff},
    {sim_issue_pickup_orders, 468, 0xff},
    {sim_issue_pickup_orders, 469, 0xff},
    {sim_issue_pickup_orders, 471, 0x10},
    {sim_issue_pickup_orders, 473, 0x38},
    {sim_issue_pickup_orders, 474, 0xf4},
    {sim_issue_pickup_orders, 475, 0x31},
    {sim_issue_pickup_orders, 476, 0x5f},
    {sim_issue_pickup_orders, 486, 0xc8},
    {sim_issue_pickup_orders, 487, 0x14},
    {sim_issue_pickup_orders, 489, 0x38},
    {sim_issue_pickup_orders, 490, 0xa3},
    {sim_issue_pickup_orders, 491, 0xdd},
    {sim_issue_pickup_orders, 492, 0xce},
    {sim_issue_pickup_orders, 493, 0x69},
    {sim_issue_pickup_orders, 494, 0x29},
    {sim_issue_pickup_orders, 495, 0xdd},
    {sim_issue_pickup_orders, 496, 0x74},
    {sim_issue_pickup_orders, 497, 0xc1},
    {sim_issue_pickup_orders, 498, 0x23},
    {sim_issue_pickup_orders, 499, 0xf5},
    {sim_issue_pickup_orders, 500, 0x9d},
    {sim_issue_pickup_orders, 501, 0x01},
    {sim_issue_pickup_orders, 502, 0x00},
    {sim_issue_pickup_orders, 503, 0x00},
    {sim_issue_pickup_orders, 504, 0x00},
    {sim_issue_pickup_orders, 505, 0x00},
    {sim_issue_pickup_orders, 506, 0x00},
    {sim_issue_pickup_orders, 507, 0x00},
    {sim_issue_pickup_orders, 508, 0x00},
    {sim_issue_pickup_orders, 509, 0x00},
    {sim_issue_pickup_orders, 510, 0x00},
    {sim_issue_pickup_orders, 511, 0x00},
    {sim_issue_pickup_orders, 512, 0x00},
    {sim_issue_pickup_orders, 513, 0x00},
    {sim_issue_pickup_orders, 514, 0x00},
    {sim_issue_pickup_orders, 515, 0x00},
    {sim_issue_pickup_orders, 516, 0x00},
    {sim_issue_pickup_orders, 517, 0x00},
    {sim_issue_pickup_orders, 518, 0x00},
    {sim_issue_pickup_orders, 519, 0x00},
    {sim_issue_pickup_orders, 520, 0x00},
    {sim_issue_pickup_orders, 521, 0x00},
    {sim_issue_pickup_orders, 522, 0x00},
    {sim_issue_pickup_orders, 523, 0x00},
    {sim_issue_pickup_orders, 524, 0x00},
    {sim_issue_pickup_orders, 525, 0x00},
    {sim_issue_pickup_orders, 526, 0x00},
    {sim_issue_pickup_orders, 527, 0x00},
    {sim_issue_pickup_orders, 528, 0x00},
    {sim_issue_pickup_orders, 529, 0x00},
    {sim_issue_pickup_orders, 530, 0x00},
    {sim_issue_pickup_orders, 531, 0x00},
    {sim_issue_pickup_orders, 532, 0x00},
    {sim_issue_pickup_orders, 533, 0x00},
    {sim_issue_pickup_orders, 534, 0x04},
    {sim_issue_pickup_orders, 535, 0x00},
    {sim_issue_pickup_orders, 536, 0x00},
    {sim_issue_pickup_orders, 537, 0x00},
    {sim_issue_pickup_orders, 538, 0x20},
    {sim_issue_pickup_orders, 539, 0x27},
    {sim_issue_pickup_orders, 540, 0x4d},
    {sim_issue_pickup_orders, 541, 0xd5},
    {sim_issue_pickup_orders, 542, 0x00},
    {sim_issue_pickup_orders, 543, 0x00},
    {sim_issue_pickup_orders, 544, 0x00},
    {sim_issue_pickup_orders, 545, 0x00},
    {sim_issue_pickup_orders, 546, 0x21},
    {sim_issue_pickup_orders, 547, 0x00},
    {sim_issue_pickup_orders, 548, 0x80},
    {sim_issue_pickup_orders, 549, 0x00},
    {sim_issue_pickup_orders, 550, 0x69},
    {sim_issue_pickup_orders, 551, 0x4a},
    {sim_issue_pickup_orders, 552, 0xd6},
    {sim_issue_pickup_orders, 553, 0x03},
    {sim_issue_pickup_orders, 554, 0x00},
    {sim_issue_pickup_orders, 555, 0x00},
    {sim_issue_pickup_orders, 556, 0x00},
    {sim_issue_pickup_orders, 557, 0x00},
    {sim_issue_pickup_orders, 558, 0xe4},
    {sim_issue_pickup_orders, 559, 0x13},
    {sim_issue_pickup_orders, 561, 0x38},
    {sim_issue_pickup_orders, 562, 0x00},
    {sim_issue_pickup_orders, 563, 0x00},
    {sim_issue_pickup_orders, 564, 0x00},
    {sim_issue_pickup_orders, 565, 0x00},
    {sim_issue_pickup_units, 408, 0xc8},
    {sim_issue_pickup_units, 409, 0x14},
    {sim_issue_pickup_units, 411, 0x38},
    {sim_issue_pickup_orders, 342, 0x14},
    {sim_issue_pickup_orders, 343, 0x28},
    {sim_issue_pickup_orders, 344, 0x5f},
    {sim_issue_pickup_orders, 346, 0x03},
    {sim_issue_pickup_orders, 347, 0x00},
    {sim_issue_pickup_orders, 348, 0x00},
    {sim_issue_pickup_orders, 349, 0x00},
    {sim_issue_pickup_orders, 350, 0x00},
    {sim_issue_pickup_orders, 351, 0x00},
    {sim_issue_pickup_orders, 352, 0xff},
    {sim_issue_pickup_orders, 353, 0xff},
    {sim_issue_pickup_orders, 354, 0xff},
    {sim_issue_pickup_orders, 355, 0xff},
    {sim_issue_pickup_orders, 360, 0xf4},
    {sim_issue_pickup_orders, 361, 0x31},
    {sim_issue_pickup_orders, 362, 0x5f},
    {sim_issue_pickup_orders, 372, 0x56},
    {sim_issue_pickup_orders, 373, 0x14},
    {sim_issue_pickup_orders, 375, 0x38},
    {sim_issue_pickup_orders, 376, 0x1d},
    {sim_issue_pickup_orders, 377, 0xfd},
    {sim_issue_pickup_orders, 378, 0xdb},
    {sim_issue_pickup_orders, 379, 0x85},
    {sim_issue_pickup_orders, 380, 0x01},
    {sim_issue_pickup_orders, 381, 0x24},
    {sim_issue_pickup_orders, 382, 0x7c},
    {sim_issue_pickup_orders, 383, 0xb5},
    {sim_issue_pickup_orders, 384, 0x1f},
    {sim_issue_pickup_orders, 385, 0x83},
    {sim_issue_pickup_orders, 386, 0x7f},
    {sim_issue_pickup_orders, 387, 0x0e},
    {sim_issue_pickup_orders, 388, 0x00},
    {sim_issue_pickup_orders, 389, 0x00},
    {sim_issue_pickup_orders, 390, 0x00},
    {sim_issue_pickup_orders, 391, 0x00},
    {sim_issue_pickup_orders, 392, 0x00},
    {sim_issue_pickup_orders, 393, 0x00},
    {sim_issue_pickup_orders, 394, 0x00},
    {sim_issue_pickup_orders, 395, 0x00},
    {sim_issue_pickup_orders, 396, 0x00},
    {sim_issue_pickup_orders, 397, 0x00},
    {sim_issue_pickup_orders, 398, 0x00},
    {sim_issue_pickup_orders, 399, 0x00},
    {sim_issue_pickup_orders, 400, 0x00},
    {sim_issue_pickup_orders, 401, 0x00},
    {sim_issue_pickup_orders, 402, 0x00},
    {sim_issue_pickup_orders, 403, 0x00},
    {sim_issue_pickup_orders, 404, 0x00},
    {sim_issue_pickup_orders, 405, 0x00},
    {sim_issue_pickup_orders, 406, 0x00},
    {sim_issue_pickup_orders, 407, 0x00},
    {sim_issue_pickup_orders, 408, 0x00},
    {sim_issue_pickup_orders, 409, 0x00},
    {sim_issue_pickup_orders, 410, 0x00},
    {sim_issue_pickup_orders, 411, 0x00},
    {sim_issue_pickup_orders, 412, 0x00},
    {sim_issue_pickup_orders, 413, 0x00},
    {sim_issue_pickup_orders, 414, 0x00},
    {sim_issue_pickup_orders, 415, 0x00},
    {sim_issue_pickup_orders, 416, 0x00},
    {sim_issue_pickup_orders, 417, 0x00},
    {sim_issue_pickup_orders, 418, 0x00},
    {sim_issue_pickup_orders, 419, 0x00},
    {sim_issue_pickup_orders, 420, 0x01},
    {sim_issue_pickup_orders, 421, 0x00},
    {sim_issue_pickup_orders, 422, 0x00},
    {sim_issue_pickup_orders, 423, 0x00},
    {sim_issue_pickup_orders, 424, 0xbd},
    {sim_issue_pickup_orders, 425, 0xfa},
    {sim_issue_pickup_orders, 426, 0x62},
    {sim_issue_pickup_orders, 427, 0x05},
    {sim_issue_pickup_orders, 428, 0x00},
    {sim_issue_pickup_orders, 429, 0x00},
    {sim_issue_pickup_orders, 430, 0x00},
    {sim_issue_pickup_orders, 431, 0x00},
    {sim_issue_pickup_orders, 432, 0x81},
    {sim_issue_pickup_orders, 433, 0xa0},
    {sim_issue_pickup_orders, 434, 0x80},
    {sim_issue_pickup_orders, 435, 0x00},
    {sim_issue_pickup_orders, 436, 0x24},
    {sim_issue_pickup_orders, 437, 0x91},
    {sim_issue_pickup_orders, 438, 0x29},
    {sim_issue_pickup_orders, 440, 0x00},
    {sim_issue_pickup_orders, 441, 0x00},
    {sim_issue_pickup_orders, 442, 0x00},
    {sim_issue_pickup_orders, 443, 0x00},
    {sim_issue_pickup_orders, 448, 0x00},
    {sim_issue_pickup_orders, 449, 0x00},
    {sim_issue_pickup_orders, 450, 0x00},
    {sim_issue_pickup_orders, 451, 0x00},
    {sim_issue_pickup_orders, 456, 0x14},
    {sim_issue_pickup_orders, 457, 0x28},
    {sim_issue_pickup_orders, 458, 0x5f},
    {sim_issue_pickup_orders, 460, 0x02},
    {sim_issue_pickup_orders, 461, 0x00},
    {sim_issue_pickup_orders, 462, 0x00},
    {sim_issue_pickup_orders, 463, 0x00},
    {sim_issue_pickup_orders, 464, 0x00},
    {sim_issue_pickup_orders, 465, 0x00},
    {sim_issue_pickup_orders, 466, 0xff},
    {sim_issue_pickup_orders, 467, 0xff},
    {sim_issue_pickup_orders, 468, 0xff},
    {sim_issue_pickup_orders, 469, 0xff},
    {sim_issue_pickup_orders, 470, 0x38},
    {sim_issue_pickup_orders, 471, 0x11},
    {sim_issue_pickup_orders, 473, 0x38},
    {sim_issue_pickup_orders, 474, 0xf4},
    {sim_issue_pickup_orders, 475, 0x31},
    {sim_issue_pickup_orders, 476, 0x5f},
    {sim_issue_pickup_orders, 486, 0xc8},
    {sim_issue_pickup_orders, 487, 0x14},
    {sim_issue_pickup_orders, 489, 0x38},
    {sim_issue_pickup_orders, 490, 0x00},
    {sim_issue_pickup_orders, 491, 0x00},
    {sim_issue_pickup_orders, 492, 0x00},
    {sim_issue_pickup_orders, 493, 0x00},
    {sim_issue_pickup_orders, 494, 0x00},
    {sim_issue_pickup_orders, 495, 0x00},
    {sim_issue_pickup_orders, 496, 0x00},
    {sim_issue_pickup_orders, 497, 0x00},
    {sim_issue_pickup_orders, 498, 0x00},
    {sim_issue_pickup_orders, 499, 0x00},
    {sim_issue_pickup_orders, 500, 0x00},
    {sim_issue_pickup_orders, 501, 0x00},
    {sim_issue_pickup_orders, 502, 0x00},
    {sim_issue_pickup_orders, 503, 0x00},
    {sim_issue_pickup_orders, 504, 0x00},
    {sim_issue_pickup_orders, 505, 0x00},
    {sim_issue_pickup_orders, 506, 0x00},
    {sim_issue_pickup_orders, 507, 0x00},
    {sim_issue_pickup_orders, 508, 0x00},
    {sim_issue_pickup_orders, 509, 0x00},
    {sim_issue_pickup_orders, 510, 0x00},
    {sim_issue_pickup_orders, 511, 0x00},
    {sim_issue_pickup_orders, 512, 0x00},
    {sim_issue_pickup_orders, 513, 0x00},
    {sim_issue_pickup_orders, 514, 0x00},
    {sim_issue_pickup_orders, 515, 0x00},
    {sim_issue_pickup_orders, 516, 0x00},
    {sim_issue_pickup_orders, 517, 0x00},
    {sim_issue_pickup_orders, 518, 0x00},
    {sim_issue_pickup_orders, 519, 0x00},
    {sim_issue_pickup_orders, 520, 0x00},
    {sim_issue_pickup_orders, 521, 0x00},
    {sim_issue_pickup_orders, 522, 0x00},
    {sim_issue_pickup_orders, 523, 0x00},
    {sim_issue_pickup_orders, 524, 0x00},
    {sim_issue_pickup_orders, 525, 0x00},
    {sim_issue_pickup_orders, 526, 0x00},
    {sim_issue_pickup_orders, 527, 0x00},
    {sim_issue_pickup_orders, 528, 0x00},
    {sim_issue_pickup_orders, 529, 0x00},
    {sim_issue_pickup_orders, 530, 0x00},
    {sim_issue_pickup_orders, 531, 0x00},
    {sim_issue_pickup_orders, 532, 0x00},
    {sim_issue_pickup_orders, 533, 0x00},
    {sim_issue_pickup_orders, 534, 0x00},
    {sim_issue_pickup_orders, 535, 0x00},
    {sim_issue_pickup_orders, 536, 0x00},
    {sim_issue_pickup_orders, 537, 0x00},
    {sim_issue_pickup_orders, 538, 0x00},
    {sim_issue_pickup_orders, 539, 0x00},
    {sim_issue_pickup_orders, 540, 0x00},
    {sim_issue_pickup_orders, 541, 0x00},
    {sim_issue_pickup_orders, 542, 0x00},
    {sim_issue_pickup_orders, 543, 0x00},
    {sim_issue_pickup_orders, 544, 0x00},
    {sim_issue_pickup_orders, 545, 0x00},
    {sim_issue_pickup_orders, 546, 0x11},
    {sim_issue_pickup_orders, 547, 0x10},
    {sim_issue_pickup_orders, 548, 0x00},
    {sim_issue_pickup_orders, 549, 0x00},
    {sim_issue_pickup_orders, 550, 0x24},
    {sim_issue_pickup_orders, 551, 0x91},
    {sim_issue_pickup_orders, 552, 0x29},
    {sim_issue_pickup_orders, 553, 0x47},
    {sim_issue_pickup_orders, 554, 0x00},
    {sim_issue_pickup_orders, 555, 0x00},
    {sim_issue_pickup_orders, 556, 0x00},
    {sim_issue_pickup_orders, 557, 0x00},
    {sim_issue_pickup_orders, 562, 0x00},
    {sim_issue_pickup_orders, 563, 0x00},
    {sim_issue_pickup_orders, 564, 0x00},
    {sim_issue_pickup_orders, 565, 0x00},
    {sim_issue_pickup_units, 96, 0x3a},
    {sim_issue_pickup_units, 97, 0x15},
    {sim_issue_pickup_units, 196, 0x00},
    {sim_issue_pickup_units, 197, 0x00},
    {sim_issue_pickup_units, 199, 0x00},
    {sim_issue_pickup_orders, 228, 0x14},
    {sim_issue_pickup_orders, 229, 0x28},
    {sim_issue_pickup_orders, 230, 0x5f},
    {sim_issue_pickup_orders, 246, 0xf4},
    {sim_issue_pickup_orders, 247, 0x31},
    {sim_issue_pickup_orders, 248, 0x5f},
    {sim_issue_pickup_orders, 251, 0x00},
    {sim_issue_pickup_orders, 253, 0x00},
    {sim_issue_pickup_orders, 570, 0x14},
    {sim_issue_pickup_orders, 571, 0x28},
    {sim_issue_pickup_orders, 572, 0x5f},
    {sim_issue_pickup_orders, 574, 0x07},
    {sim_issue_pickup_orders, 575, 0x00},
    {sim_issue_pickup_orders, 576, 0x00},
    {sim_issue_pickup_orders, 577, 0x00},
    {sim_issue_pickup_orders, 578, 0x00},
    {sim_issue_pickup_orders, 579, 0x00},
    {sim_issue_pickup_orders, 580, 0xff},
    {sim_issue_pickup_orders, 581, 0xff},
    {sim_issue_pickup_orders, 582, 0xff},
    {sim_issue_pickup_orders, 583, 0xff},
    {sim_issue_pickup_orders, 585, 0x10},
    {sim_issue_pickup_orders, 587, 0x38},
    {sim_issue_pickup_orders, 588, 0xf4},
    {sim_issue_pickup_orders, 589, 0x31},
    {sim_issue_pickup_orders, 590, 0x5f},
    {sim_issue_pickup_orders, 600, 0x3a},
    {sim_issue_pickup_orders, 601, 0x15},
    {sim_issue_pickup_orders, 603, 0x38},
    {sim_issue_pickup_orders, 604, 0x00},
    {sim_issue_pickup_orders, 605, 0x00},
    {sim_issue_pickup_orders, 606, 0x00},
    {sim_issue_pickup_orders, 607, 0x00},
    {sim_issue_pickup_orders, 608, 0x00},
    {sim_issue_pickup_orders, 609, 0x00},
    {sim_issue_pickup_orders, 610, 0x00},
    {sim_issue_pickup_orders, 611, 0x00},
    {sim_issue_pickup_orders, 612, 0x00},
    {sim_issue_pickup_orders, 613, 0x00},
    {sim_issue_pickup_orders, 614, 0x00},
    {sim_issue_pickup_orders, 615, 0x00},
    {sim_issue_pickup_orders, 616, 0x00},
    {sim_issue_pickup_orders, 617, 0x00},
    {sim_issue_pickup_orders, 618, 0x00},
    {sim_issue_pickup_orders, 619, 0x00},
    {sim_issue_pickup_orders, 620, 0x00},
    {sim_issue_pickup_orders, 621, 0x00},
    {sim_issue_pickup_orders, 622, 0x00},
    {sim_issue_pickup_orders, 623, 0x00},
    {sim_issue_pickup_orders, 624, 0x00},
    {sim_issue_pickup_orders, 625, 0x00},
    {sim_issue_pickup_orders, 626, 0x00},
    {sim_issue_pickup_orders, 627, 0x00},
    {sim_issue_pickup_orders, 628, 0x00},
    {sim_issue_pickup_orders, 629, 0x00},
    {sim_issue_pickup_orders, 630, 0x00},
    {sim_issue_pickup_orders, 631, 0x00},
    {sim_issue_pickup_orders, 632, 0x00},
    {sim_issue_pickup_orders, 633, 0x00},
    {sim_issue_pickup_orders, 634, 0x00},
    {sim_issue_pickup_orders, 635, 0x00},
    {sim_issue_pickup_orders, 636, 0x00},
    {sim_issue_pickup_orders, 637, 0x00},
    {sim_issue_pickup_orders, 638, 0x00},
    {sim_issue_pickup_orders, 639, 0x00},
    {sim_issue_pickup_orders, 640, 0x00},
    {sim_issue_pickup_orders, 641, 0x00},
    {sim_issue_pickup_orders, 642, 0x00},
    {sim_issue_pickup_orders, 643, 0x00},
    {sim_issue_pickup_orders, 644, 0x00},
    {sim_issue_pickup_orders, 645, 0x00},
    {sim_issue_pickup_orders, 646, 0x00},
    {sim_issue_pickup_orders, 647, 0x00},
    {sim_issue_pickup_orders, 648, 0x05},
    {sim_issue_pickup_orders, 649, 0x00},
    {sim_issue_pickup_orders, 650, 0x00},
    {sim_issue_pickup_orders, 651, 0x00},
    {sim_issue_pickup_orders, 652, 0xc6},
    {sim_issue_pickup_orders, 653, 0x86},
    {sim_issue_pickup_orders, 654, 0x87},
    {sim_issue_pickup_orders, 655, 0xb3},
    {sim_issue_pickup_orders, 656, 0x00},
    {sim_issue_pickup_orders, 657, 0x00},
    {sim_issue_pickup_orders, 658, 0x00},
    {sim_issue_pickup_orders, 659, 0x00},
    {sim_issue_pickup_orders, 660, 0x11},
    {sim_issue_pickup_orders, 661, 0x10},
    {sim_issue_pickup_orders, 662, 0x00},
    {sim_issue_pickup_orders, 663, 0x00},
    {sim_issue_pickup_orders, 664, 0x1e},
    {sim_issue_pickup_orders, 665, 0xb1},
    {sim_issue_pickup_orders, 666, 0xc7},
    {sim_issue_pickup_orders, 667, 0xd7},
    {sim_issue_pickup_orders, 668, 0x00},
    {sim_issue_pickup_orders, 669, 0x00},
    {sim_issue_pickup_orders, 670, 0x00},
    {sim_issue_pickup_orders, 671, 0x00},
    {sim_issue_pickup_orders, 676, 0x00},
    {sim_issue_pickup_orders, 677, 0x00},
    {sim_issue_pickup_orders, 678, 0x00},
    {sim_issue_pickup_orders, 679, 0x00},
    {sim_issue_pickup_orders, 684, 0x14},
    {sim_issue_pickup_orders, 685, 0x28},
    {sim_issue_pickup_orders, 686, 0x5f},
    {sim_issue_pickup_orders, 688, 0x07},
    {sim_issue_pickup_orders, 689, 0x00},
    {sim_issue_pickup_orders, 690, 0x00},
    {sim_issue_pickup_orders, 691, 0x00},
    {sim_issue_pickup_orders, 692, 0x00},
    {sim_issue_pickup_orders, 693, 0x00},
    {sim_issue_pickup_orders, 694, 0xff},
    {sim_issue_pickup_orders, 695, 0xff},
    {sim_issue_pickup_orders, 696, 0xff},
    {sim_issue_pickup_orders, 697, 0xff},
    {sim_issue_pickup_orders, 702, 0xf4},
    {sim_issue_pickup_orders, 703, 0x31},
    {sim_issue_pickup_orders, 704, 0x5f},
    {sim_issue_pickup_orders, 714, 0xac},
    {sim_issue_pickup_orders, 715, 0x15},
    {sim_issue_pickup_orders, 717, 0x38},
    {sim_issue_pickup_orders, 718, 0xf1},
    {sim_issue_pickup_orders, 719, 0x31},
    {sim_issue_pickup_orders, 720, 0xce},
    {sim_issue_pickup_orders, 721, 0x00},
    {sim_issue_pickup_orders, 722, 0xfd},
    {sim_issue_pickup_orders, 723, 0x33},
    {sim_issue_pickup_orders, 724, 0xdf},
    {sim_issue_pickup_orders, 725, 0xfb},
    {sim_issue_pickup_orders, 726, 0xde},
    {sim_issue_pickup_orders, 727, 0x01},
    {sim_issue_pickup_orders, 728, 0xc4},
    {sim_issue_pickup_orders, 729, 0x01},
    {sim_issue_pickup_orders, 730, 0x00},
    {sim_issue_pickup_orders, 731, 0x00},
    {sim_issue_pickup_orders, 732, 0x00},
    {sim_issue_pickup_orders, 733, 0x00},
    {sim_issue_pickup_orders, 734, 0x00},
    {sim_issue_pickup_orders, 735, 0x00},
    {sim_issue_pickup_orders, 736, 0x00},
    {sim_issue_pickup_orders, 737, 0x00},
    {sim_issue_pickup_orders, 738, 0x00},
    {sim_issue_pickup_orders, 739, 0x00},
    {sim_issue_pickup_orders, 740, 0x00},
    {sim_issue_pickup_orders, 741, 0x00},
    {sim_issue_pickup_orders, 742, 0x00},
    {sim_issue_pickup_orders, 743, 0x00},
    {sim_issue_pickup_orders, 744, 0x00},
    {sim_issue_pickup_orders, 745, 0x00},
    {sim_issue_pickup_orders, 746, 0x00},
    {sim_issue_pickup_orders, 747, 0x00},
    {sim_issue_pickup_orders, 748, 0x00},
    {sim_issue_pickup_orders, 749, 0x00},
    {sim_issue_pickup_orders, 750, 0x00},
    {sim_issue_pickup_orders, 751, 0x00},
    {sim_issue_pickup_orders, 752, 0x00},
    {sim_issue_pickup_orders, 753, 0x00},
    {sim_issue_pickup_orders, 754, 0x00},
    {sim_issue_pickup_orders, 755, 0x00},
    {sim_issue_pickup_orders, 756, 0x00},
    {sim_issue_pickup_orders, 757, 0x00},
    {sim_issue_pickup_orders, 758, 0x00},
    {sim_issue_pickup_orders, 759, 0x00},
    {sim_issue_pickup_orders, 760, 0x00},
    {sim_issue_pickup_orders, 761, 0x00},
    {sim_issue_pickup_orders, 762, 0x00},
    {sim_issue_pickup_orders, 763, 0x00},
    {sim_issue_pickup_orders, 764, 0x00},
    {sim_issue_pickup_orders, 765, 0x00},
    {sim_issue_pickup_orders, 766, 0x87},
    {sim_issue_pickup_orders, 767, 0xf5},
    {sim_issue_pickup_orders, 768, 0xad},
    {sim_issue_pickup_orders, 769, 0xf4},
    {sim_issue_pickup_orders, 770, 0x00},
    {sim_issue_pickup_orders, 771, 0x00},
    {sim_issue_pickup_orders, 772, 0x00},
    {sim_issue_pickup_orders, 773, 0x00},
    {sim_issue_pickup_orders, 774, 0x11},
    {sim_issue_pickup_orders, 775, 0xc4},
    {sim_issue_pickup_orders, 776, 0x82},
    {sim_issue_pickup_orders, 777, 0x00},
    {sim_issue_pickup_orders, 778, 0x6a},
    {sim_issue_pickup_orders, 779, 0x84},
    {sim_issue_pickup_orders, 780, 0xb5},
    {sim_issue_pickup_orders, 781, 0x6a},
    {sim_issue_pickup_orders, 782, 0x00},
    {sim_issue_pickup_orders, 783, 0x00},
    {sim_issue_pickup_orders, 784, 0x00},
    {sim_issue_pickup_orders, 785, 0x00},
    {sim_issue_pickup_orders, 790, 0x00},
    {sim_issue_pickup_orders, 791, 0x00},
    {sim_issue_pickup_orders, 792, 0x00},
    {sim_issue_pickup_orders, 793, 0x00},
    {sim_issue_pickup_units, 96, 0x00},
    {sim_issue_pickup_units, 97, 0x00},
    {sim_issue_pickup_units, 99, 0x00},
    {sim_issue_pickup_units, 196, 0x00},
    {sim_issue_pickup_units, 197, 0x00},
    {sim_issue_pickup_units, 199, 0x00},
    {sim_issue_pickup_orders, 114, 0x14},
    {sim_issue_pickup_orders, 115, 0x28},
    {sim_issue_pickup_orders, 116, 0x5f},
    {sim_issue_pickup_orders, 132, 0xf4},
    {sim_issue_pickup_orders, 133, 0x31},
    {sim_issue_pickup_orders, 134, 0x5f},
    {sim_issue_pickup_orders, 137, 0x00},
    {sim_issue_pickup_orders, 139, 0x00},
    {sim_issue_pickup_orders, 216, 0x56},
    {sim_issue_pickup_orders, 217, 0x14},
    {sim_issue_pickup_orders, 219, 0x38},
    {sim_issue_pickup_orders, 342, 0x14},
    {sim_issue_pickup_orders, 343, 0x28},
    {sim_issue_pickup_orders, 344, 0x5f},
    {sim_issue_pickup_orders, 346, 0x02},
    {sim_issue_pickup_orders, 347, 0x00},
    {sim_issue_pickup_orders, 348, 0x00},
    {sim_issue_pickup_orders, 349, 0x00},
    {sim_issue_pickup_orders, 350, 0x00},
    {sim_issue_pickup_orders, 351, 0x00},
    {sim_issue_pickup_orders, 352, 0xff},
    {sim_issue_pickup_orders, 353, 0xff},
    {sim_issue_pickup_orders, 354, 0xff},
    {sim_issue_pickup_orders, 355, 0xff},
    {sim_issue_pickup_orders, 357, 0x10},
    {sim_issue_pickup_orders, 359, 0x38},
    {sim_issue_pickup_orders, 360, 0xf4},
    {sim_issue_pickup_orders, 361, 0x31},
    {sim_issue_pickup_orders, 362, 0x5f},
    {sim_issue_pickup_orders, 372, 0x56},
    {sim_issue_pickup_orders, 373, 0x14},
    {sim_issue_pickup_orders, 375, 0x38},
    {sim_issue_pickup_orders, 376, 0x69},
    {sim_issue_pickup_orders, 377, 0x42},
    {sim_issue_pickup_orders, 378, 0x31},
    {sim_issue_pickup_orders, 379, 0x00},
    {sim_issue_pickup_orders, 380, 0x20},
    {sim_issue_pickup_orders, 381, 0x6c},
    {sim_issue_pickup_orders, 382, 0x3d},
    {sim_issue_pickup_orders, 383, 0x3b},
    {sim_issue_pickup_orders, 384, 0x15},
    {sim_issue_pickup_orders, 385, 0x3e},
    {sim_issue_pickup_orders, 386, 0x9e},
    {sim_issue_pickup_orders, 387, 0x00},
    {sim_issue_pickup_orders, 388, 0x00},
    {sim_issue_pickup_orders, 389, 0x00},
    {sim_issue_pickup_orders, 390, 0x00},
    {sim_issue_pickup_orders, 391, 0x00},
    {sim_issue_pickup_orders, 392, 0x00},
    {sim_issue_pickup_orders, 393, 0x00},
    {sim_issue_pickup_orders, 394, 0x00},
    {sim_issue_pickup_orders, 395, 0x00},
    {sim_issue_pickup_orders, 396, 0x00},
    {sim_issue_pickup_orders, 397, 0x00},
    {sim_issue_pickup_orders, 398, 0x00},
    {sim_issue_pickup_orders, 399, 0x00},
    {sim_issue_pickup_orders, 400, 0x00},
    {sim_issue_pickup_orders, 401, 0x00},
    {sim_issue_pickup_orders, 402, 0x00},
    {sim_issue_pickup_orders, 403, 0x00},
    {sim_issue_pickup_orders, 404, 0x00},
    {sim_issue_pickup_orders, 405, 0x00},
    {sim_issue_pickup_orders, 406, 0x00},
    {sim_issue_pickup_orders, 407, 0x00},
    {sim_issue_pickup_orders, 408, 0x00},
    {sim_issue_pickup_orders, 409, 0x00},
    {sim_issue_pickup_orders, 410, 0x00},
    {sim_issue_pickup_orders, 411, 0x00},
    {sim_issue_pickup_orders, 412, 0x00},
    {sim_issue_pickup_orders, 413, 0x00},
    {sim_issue_pickup_orders, 414, 0x00},
    {sim_issue_pickup_orders, 415, 0x00},
    {sim_issue_pickup_orders, 416, 0x00},
    {sim_issue_pickup_orders, 417, 0x00},
    {sim_issue_pickup_orders, 418, 0x00},
    {sim_issue_pickup_orders, 419, 0x00},
    {sim_issue_pickup_orders, 420, 0x02},
    {sim_issue_pickup_orders, 421, 0x00},
    {sim_issue_pickup_orders, 422, 0x00},
    {sim_issue_pickup_orders, 423, 0x00},
    {sim_issue_pickup_orders, 424, 0x0d},
    {sim_issue_pickup_orders, 425, 0x0f},
    {sim_issue_pickup_orders, 426, 0xf9},
    {sim_issue_pickup_orders, 427, 0xb1},
    {sim_issue_pickup_orders, 428, 0x00},
    {sim_issue_pickup_orders, 429, 0x00},
    {sim_issue_pickup_orders, 430, 0x00},
    {sim_issue_pickup_orders, 431, 0x00},
    {sim_issue_pickup_orders, 432, 0x01},
    {sim_issue_pickup_orders, 433, 0x34},
    {sim_issue_pickup_orders, 434, 0x00},
    {sim_issue_pickup_orders, 435, 0x00},
    {sim_issue_pickup_orders, 436, 0x4b},
    {sim_issue_pickup_orders, 437, 0x02},
    {sim_issue_pickup_orders, 438, 0x5c},
    {sim_issue_pickup_orders, 439, 0xcb},
    {sim_issue_pickup_orders, 440, 0x00},
    {sim_issue_pickup_orders, 441, 0x00},
    {sim_issue_pickup_orders, 442, 0x00},
    {sim_issue_pickup_orders, 443, 0x00},
    {sim_issue_pickup_orders, 448, 0x00},
    {sim_issue_pickup_orders, 449, 0x00},
    {sim_issue_pickup_orders, 450, 0x00},
    {sim_issue_pickup_orders, 451, 0x00},
    {sim_issue_pickup_orders, 433, 0x40},
    {sim_issue_pickup_orders, 444, 0xac},
    {sim_issue_pickup_orders, 445, 0x15},
    {sim_issue_pickup_orders, 684, 0x14},
    {sim_issue_pickup_orders, 685, 0x28},
    {sim_issue_pickup_orders, 686, 0x5f},
    {sim_issue_pickup_orders, 688, 0x02},
    {sim_issue_pickup_orders, 689, 0x00},
    {sim_issue_pickup_orders, 690, 0x00},
    {sim_issue_pickup_orders, 691, 0x00},
    {sim_issue_pickup_orders, 692, 0x00},
    {sim_issue_pickup_orders, 693, 0x00},
    {sim_issue_pickup_orders, 694, 0xff},
    {sim_issue_pickup_orders, 695, 0xff},
    {sim_issue_pickup_orders, 696, 0xff},
    {sim_issue_pickup_orders, 697, 0xff},
    {sim_issue_pickup_orders, 699, 0x10},
    {sim_issue_pickup_orders, 701, 0x38},
    {sim_issue_pickup_orders, 702, 0xf4},
    {sim_issue_pickup_orders, 703, 0x31},
    {sim_issue_pickup_orders, 704, 0x5f},
    {sim_issue_pickup_orders, 714, 0xac},
    {sim_issue_pickup_orders, 715, 0x15},
    {sim_issue_pickup_orders, 717, 0x38},
    {sim_issue_pickup_orders, 718, 0x81},
    {sim_issue_pickup_orders, 719, 0x79},
    {sim_issue_pickup_orders, 720, 0xd1},
    {sim_issue_pickup_orders, 721, 0x01},
    {sim_issue_pickup_orders, 722, 0x35},
    {sim_issue_pickup_orders, 723, 0x76},
    {sim_issue_pickup_orders, 724, 0x36},
    {sim_issue_pickup_orders, 725, 0xe9},
    {sim_issue_pickup_orders, 727, 0x0d},
    {sim_issue_pickup_orders, 728, 0xb0},
    {sim_issue_pickup_orders, 729, 0x00},
    {sim_issue_pickup_orders, 730, 0x00},
    {sim_issue_pickup_orders, 731, 0x00},
    {sim_issue_pickup_orders, 732, 0x00},
    {sim_issue_pickup_orders, 733, 0x00},
    {sim_issue_pickup_orders, 734, 0x00},
    {sim_issue_pickup_orders, 735, 0x00},
    {sim_issue_pickup_orders, 736, 0x00},
    {sim_issue_pickup_orders, 737, 0x00},
    {sim_issue_pickup_orders, 738, 0x00},
    {sim_issue_pickup_orders, 739, 0x00},
    {sim_issue_pickup_orders, 740, 0x00},
    {sim_issue_pickup_orders, 741, 0x00},
    {sim_issue_pickup_orders, 742, 0x00},
    {sim_issue_pickup_orders, 743, 0x00},
    {sim_issue_pickup_orders, 744, 0x00},
    {sim_issue_pickup_orders, 745, 0x00},
    {sim_issue_pickup_orders, 746, 0x00},
    {sim_issue_pickup_orders, 747, 0x00},
    {sim_issue_pickup_orders, 748, 0x00},
    {sim_issue_pickup_orders, 749, 0x00},
    {sim_issue_pickup_orders, 750, 0x00},
    {sim_issue_pickup_orders, 751, 0x00},
    {sim_issue_pickup_orders, 752, 0x00},
    {sim_issue_pickup_orders, 753, 0x00},
    {sim_issue_pickup_orders, 754, 0x00},
    {sim_issue_pickup_orders, 755, 0x00},
    {sim_issue_pickup_orders, 756, 0x00},
    {sim_issue_pickup_orders, 757, 0x00},
    {sim_issue_pickup_orders, 758, 0x00},
    {sim_issue_pickup_orders, 759, 0x00},
    {sim_issue_pickup_orders, 760, 0x00},
    {sim_issue_pickup_orders, 761, 0x00},
    {sim_issue_pickup_orders, 762, 0x05},
    {sim_issue_pickup_orders, 763, 0x00},
    {sim_issue_pickup_orders, 764, 0x00},
    {sim_issue_pickup_orders, 765, 0x00},
    {sim_issue_pickup_orders, 766, 0xe6},
    {sim_issue_pickup_orders, 767, 0x0c},
    {sim_issue_pickup_orders, 768, 0x53},
    {sim_issue_pickup_orders, 769, 0xd2},
    {sim_issue_pickup_orders, 770, 0x00},
    {sim_issue_pickup_orders, 771, 0x00},
    {sim_issue_pickup_orders, 772, 0x00},
    {sim_issue_pickup_orders, 773, 0x00},
    {sim_issue_pickup_orders, 774, 0x11},
    {sim_issue_pickup_orders, 775, 0xb0},
    {sim_issue_pickup_orders, 776, 0x80},
    {sim_issue_pickup_orders, 777, 0x00},
    {sim_issue_pickup_orders, 778, 0x74},
    {sim_issue_pickup_orders, 779, 0xa5},
    {sim_issue_pickup_orders, 780, 0x34},
    {sim_issue_pickup_orders, 781, 0xc6},
    {sim_issue_pickup_orders, 782, 0x00},
    {sim_issue_pickup_orders, 783, 0x00},
    {sim_issue_pickup_orders, 784, 0x00},
    {sim_issue_pickup_orders, 785, 0x00},
    {sim_issue_pickup_orders, 786, 0xc8},
    {sim_issue_pickup_orders, 787, 0x14},
    {sim_issue_pickup_orders, 789, 0x38},
    {sim_issue_pickup_orders, 790, 0x00},
    {sim_issue_pickup_orders, 791, 0x00},
    {sim_issue_pickup_orders, 792, 0x00},
    {sim_issue_pickup_orders, 793, 0x00},
    {sim_issue_pickup_units, 96, 0x00},
    {sim_issue_pickup_units, 97, 0x00},
    {sim_issue_pickup_units, 99, 0x00},
    {sim_issue_pickup_units, 508, 0x00},
    {sim_issue_pickup_units, 509, 0x00},
    {sim_issue_pickup_units, 511, 0x00},
    {sim_issue_pickup_orders, 114, 0x14},
    {sim_issue_pickup_orders, 115, 0x28},
    {sim_issue_pickup_orders, 116, 0x5f},
    {sim_issue_pickup_orders, 132, 0xf4},
    {sim_issue_pickup_orders, 133, 0x31},
    {sim_issue_pickup_orders, 134, 0x5f},
    {sim_issue_pickup_orders, 136, 0x00},
    {sim_issue_pickup_orders, 137, 0x00},
    {sim_issue_pickup_orders, 139, 0x00},
    {sim_issue_pickup_orders, 228, 0x14},
    {sim_issue_pickup_orders, 229, 0x28},
    {sim_issue_pickup_orders, 230, 0x5f},
    {sim_issue_pickup_orders, 246, 0xf4},
    {sim_issue_pickup_orders, 247, 0x31},
    {sim_issue_pickup_orders, 248, 0x5f},
    {sim_issue_pickup_orders, 684, 0x14},
    {sim_issue_pickup_orders, 685, 0x28},
    {sim_issue_pickup_orders, 686, 0x5f},
    {sim_issue_pickup_orders, 688, 0x05},
    {sim_issue_pickup_orders, 689, 0x00},
    {sim_issue_pickup_orders, 690, 0x00},
    {sim_issue_pickup_orders, 691, 0x00},
    {sim_issue_pickup_orders, 692, 0x00},
    {sim_issue_pickup_orders, 693, 0x00},
    {sim_issue_pickup_orders, 694, 0xff},
    {sim_issue_pickup_orders, 695, 0xff},
    {sim_issue_pickup_orders, 696, 0xff},
    {sim_issue_pickup_orders, 697, 0xff},
    {sim_issue_pickup_orders, 702, 0xf4},
    {sim_issue_pickup_orders, 703, 0x31},
    {sim_issue_pickup_orders, 704, 0x5f},
    {sim_issue_pickup_orders, 714, 0xac},
    {sim_issue_pickup_orders, 715, 0x15},
    {sim_issue_pickup_orders, 717, 0x38},
    {sim_issue_pickup_orders, 718, 0xff},
    {sim_issue_pickup_orders, 719, 0xd6},
    {sim_issue_pickup_orders, 720, 0x7b},
    {sim_issue_pickup_orders, 721, 0x00},
    {sim_issue_pickup_orders, 722, 0x40},
    {sim_issue_pickup_orders, 723, 0xf9},
    {sim_issue_pickup_orders, 724, 0x2a},
    {sim_issue_pickup_orders, 725, 0xaf},
    {sim_issue_pickup_orders, 726, 0x2a},
    {sim_issue_pickup_orders, 727, 0x22},
    {sim_issue_pickup_orders, 728, 0x76},
    {sim_issue_pickup_orders, 729, 0x00},
    {sim_issue_pickup_orders, 730, 0x00},
    {sim_issue_pickup_orders, 731, 0x00},
    {sim_issue_pickup_orders, 732, 0x00},
    {sim_issue_pickup_orders, 733, 0x00},
    {sim_issue_pickup_orders, 734, 0x00},
    {sim_issue_pickup_orders, 735, 0x00},
    {sim_issue_pickup_orders, 736, 0x00},
    {sim_issue_pickup_orders, 737, 0x00},
    {sim_issue_pickup_orders, 738, 0x00},
    {sim_issue_pickup_orders, 739, 0x00},
    {sim_issue_pickup_orders, 740, 0x00},
    {sim_issue_pickup_orders, 741, 0x00},
    {sim_issue_pickup_orders, 742, 0x00},
    {sim_issue_pickup_orders, 743, 0x00},
    {sim_issue_pickup_orders, 744, 0x00},
    {sim_issue_pickup_orders, 745, 0x00},
    {sim_issue_pickup_orders, 746, 0x00},
    {sim_issue_pickup_orders, 747, 0x00},
    {sim_issue_pickup_orders, 748, 0x00},
    {sim_issue_pickup_orders, 749, 0x00},
    {sim_issue_pickup_orders, 750, 0x00},
    {sim_issue_pickup_orders, 751, 0x00},
    {sim_issue_pickup_orders, 752, 0x00},
    {sim_issue_pickup_orders, 753, 0x00},
    {sim_issue_pickup_orders, 754, 0x00},
    {sim_issue_pickup_orders, 755, 0x00},
    {sim_issue_pickup_orders, 756, 0x00},
    {sim_issue_pickup_orders, 757, 0x00},
    {sim_issue_pickup_orders, 758, 0x00},
    {sim_issue_pickup_orders, 759, 0x00},
    {sim_issue_pickup_orders, 760, 0x00},
    {sim_issue_pickup_orders, 761, 0x00},
    {sim_issue_pickup_orders, 762, 0x05},
    {sim_issue_pickup_orders, 763, 0x00},
    {sim_issue_pickup_orders, 764, 0x00},
    {sim_issue_pickup_orders, 765, 0x00},
    {sim_issue_pickup_orders, 766, 0x7a},
    {sim_issue_pickup_orders, 767, 0x61},
    {sim_issue_pickup_orders, 768, 0x37},
    {sim_issue_pickup_orders, 769, 0x20},
    {sim_issue_pickup_orders, 770, 0x00},
    {sim_issue_pickup_orders, 771, 0x00},
    {sim_issue_pickup_orders, 773, 0x00},
    {sim_issue_pickup_orders, 774, 0x01},
    {sim_issue_pickup_orders, 775, 0x30},
    {sim_issue_pickup_orders, 776, 0x00},
    {sim_issue_pickup_orders, 777, 0x00},
    {sim_issue_pickup_orders, 778, 0xc6},
    {sim_issue_pickup_orders, 779, 0x38},
    {sim_issue_pickup_orders, 780, 0x7d},
    {sim_issue_pickup_orders, 781, 0x34},
    {sim_issue_pickup_orders, 782, 0x00},
    {sim_issue_pickup_orders, 783, 0x00},
    {sim_issue_pickup_orders, 784, 0x00},
    {sim_issue_pickup_orders, 785, 0x00},
    {sim_issue_pickup_orders, 790, 0x00},
    {sim_issue_pickup_orders, 791, 0x00},
    {sim_issue_pickup_orders, 792, 0x00},
    {sim_issue_pickup_orders, 793, 0x00},
    {sim_issue_pickup_units, 96, 0xc8},
    {sim_issue_pickup_units, 97, 0x14},
    {sim_issue_pickup_units, 99, 0x38},
    {sim_issue_pickup_orders, 456, 0x14},
    {sim_issue_pickup_orders, 457, 0x28},
    {sim_issue_pickup_orders, 458, 0x5f},
    {sim_issue_pickup_orders, 460, 0x01},
    {sim_issue_pickup_orders, 461, 0x00},
    {sim_issue_pickup_orders, 462, 0x00},
    {sim_issue_pickup_orders, 463, 0x00},
    {sim_issue_pickup_orders, 464, 0x00},
    {sim_issue_pickup_orders, 465, 0x00},
    {sim_issue_pickup_orders, 466, 0xff},
    {sim_issue_pickup_orders, 467, 0xff},
    {sim_issue_pickup_orders, 468, 0xff},
    {sim_issue_pickup_orders, 469, 0xff},
    {sim_issue_pickup_orders, 471, 0x10},
    {sim_issue_pickup_orders, 473, 0x38},
    {sim_issue_pickup_orders, 474, 0xf4},
    {sim_issue_pickup_orders, 475, 0x31},
    {sim_issue_pickup_orders, 476, 0x5f},
    {sim_issue_pickup_orders, 486, 0xc8},
    {sim_issue_pickup_orders, 487, 0x14},
    {sim_issue_pickup_orders, 489, 0x38},
    {sim_issue_pickup_orders, 490, 0xcb},
    {sim_issue_pickup_orders, 491, 0xae},
    {sim_issue_pickup_orders, 492, 0x04},
    {sim_issue_pickup_orders, 493, 0xba},
    {sim_issue_pickup_orders, 494, 0x85},
    {sim_issue_pickup_orders, 495, 0xfd},
    {sim_issue_pickup_orders, 496, 0x66},
    {sim_issue_pickup_orders, 497, 0xd4},
    {sim_issue_pickup_orders, 498, 0xae},
    {sim_issue_pickup_orders, 499, 0x55},
    {sim_issue_pickup_orders, 500, 0x1d},
    {sim_issue_pickup_orders, 501, 0x71},
    {sim_issue_pickup_orders, 502, 0x00},
    {sim_issue_pickup_orders, 503, 0x00},
    {sim_issue_pickup_orders, 505, 0x00},
    {sim_issue_pickup_orders, 506, 0x00},
    {sim_issue_pickup_orders, 507, 0x00},
    {sim_issue_pickup_orders, 508, 0x00},
    {sim_issue_pickup_orders, 509, 0x00},
    {sim_issue_pickup_orders, 510, 0x00},
    {sim_issue_pickup_orders, 511, 0x00},
    {sim_issue_pickup_orders, 512, 0x00},
    {sim_issue_pickup_orders, 513, 0x00},
    {sim_issue_pickup_orders, 514, 0x00},
    {sim_issue_pickup_orders, 515, 0x00},
    {sim_issue_pickup_orders, 516, 0x00},
    {sim_issue_pickup_orders, 518, 0x00},
    {sim_issue_pickup_orders, 519, 0x00},
    {sim_issue_pickup_orders, 520, 0x00},
    {sim_issue_pickup_orders, 521, 0x00},
    {sim_issue_pickup_orders, 522, 0x00},
    {sim_issue_pickup_orders, 523, 0x00},
    {sim_issue_pickup_orders, 524, 0x00},
    {sim_issue_pickup_orders, 525, 0x00},
    {sim_issue_pickup_orders, 526, 0x00},
    {sim_issue_pickup_orders, 527, 0x00},
    {sim_issue_pickup_orders, 528, 0x00},
    {sim_issue_pickup_orders, 529, 0x00},
    {sim_issue_pickup_orders, 530, 0x00},
    {sim_issue_pickup_orders, 531, 0x00},
    {sim_issue_pickup_orders, 532, 0x00},
    {sim_issue_pickup_orders, 533, 0x00},
    {sim_issue_pickup_orders, 534, 0x02},
    {sim_issue_pickup_orders, 535, 0x00},
    {sim_issue_pickup_orders, 536, 0x00},
    {sim_issue_pickup_orders, 537, 0x00},
    {sim_issue_pickup_orders, 538, 0x52},
    {sim_issue_pickup_orders, 539, 0x7d},
    {sim_issue_pickup_orders, 540, 0x43},
    {sim_issue_pickup_orders, 541, 0x5a},
    {sim_issue_pickup_orders, 542, 0x00},
    {sim_issue_pickup_orders, 543, 0x00},
    {sim_issue_pickup_orders, 544, 0x00},
    {sim_issue_pickup_orders, 545, 0x00},
    {sim_issue_pickup_orders, 546, 0x11},
    {sim_issue_pickup_orders, 547, 0xf4},
    {sim_issue_pickup_orders, 548, 0x80},
    {sim_issue_pickup_orders, 549, 0x00},
    {sim_issue_pickup_orders, 550, 0xce},
    {sim_issue_pickup_orders, 551, 0x5f},
    {sim_issue_pickup_orders, 552, 0x14},
    {sim_issue_pickup_orders, 553, 0x09},
    {sim_issue_pickup_orders, 554, 0x00},
    {sim_issue_pickup_orders, 555, 0x00},
    {sim_issue_pickup_orders, 556, 0x00},
    {sim_issue_pickup_orders, 557, 0x00},
    {sim_issue_pickup_orders, 562, 0x00},
    {sim_issue_pickup_orders, 563, 0x00},
    {sim_issue_pickup_orders, 564, 0x00},
    {sim_issue_pickup_orders, 565, 0x00},
    {sim_issue_pickup_orders, 570, 0x14},
    {sim_issue_pickup_orders, 571, 0x28},
    {sim_issue_pickup_orders, 572, 0x5f},
    {sim_issue_pickup_orders, 574, 0x01},
    {sim_issue_pickup_orders, 575, 0x00},
    {sim_issue_pickup_orders, 576, 0x00},
    {sim_issue_pickup_orders, 577, 0x00},
    {sim_issue_pickup_orders, 578, 0x00},
    {sim_issue_pickup_orders, 579, 0x00},
    {sim_issue_pickup_orders, 580, 0xff},
    {sim_issue_pickup_orders, 581, 0xff},
    {sim_issue_pickup_orders, 582, 0xff},
    {sim_issue_pickup_orders, 583, 0xff},
    {sim_issue_pickup_orders, 588, 0xf4},
    {sim_issue_pickup_orders, 589, 0x31},
    {sim_issue_pickup_orders, 590, 0x5f},
    {sim_issue_pickup_orders, 600, 0x3a},
    {sim_issue_pickup_orders, 601, 0x15},
    {sim_issue_pickup_orders, 603, 0x38},
    {sim_issue_pickup_orders, 604, 0x00},
    {sim_issue_pickup_orders, 605, 0x00},
    {sim_issue_pickup_orders, 606, 0x00},
    {sim_issue_pickup_orders, 607, 0x00},
    {sim_issue_pickup_orders, 608, 0x00},
    {sim_issue_pickup_orders, 609, 0x00},
    {sim_issue_pickup_orders, 610, 0x00},
    {sim_issue_pickup_orders, 611, 0x00},
    {sim_issue_pickup_orders, 612, 0x00},
    {sim_issue_pickup_orders, 613, 0x00},
    {sim_issue_pickup_orders, 614, 0x00},
    {sim_issue_pickup_orders, 615, 0x00},
    {sim_issue_pickup_orders, 616, 0x00},
    {sim_issue_pickup_orders, 617, 0x00},
    {sim_issue_pickup_orders, 618, 0x00},
    {sim_issue_pickup_orders, 619, 0x00},
    {sim_issue_pickup_orders, 620, 0x00},
    {sim_issue_pickup_orders, 621, 0x00},
    {sim_issue_pickup_orders, 622, 0x00},
    {sim_issue_pickup_orders, 623, 0x00},
    {sim_issue_pickup_orders, 624, 0x00},
    {sim_issue_pickup_orders, 625, 0x00},
    {sim_issue_pickup_orders, 626, 0x00},
    {sim_issue_pickup_orders, 627, 0x00},
    {sim_issue_pickup_orders, 628, 0x00},
    {sim_issue_pickup_orders, 629, 0x00},
    {sim_issue_pickup_orders, 630, 0x00},
    {sim_issue_pickup_orders, 631, 0x00},
    {sim_issue_pickup_orders, 632, 0x00},
    {sim_issue_pickup_orders, 633, 0x00},
    {sim_issue_pickup_orders, 634, 0x00},
    {sim_issue_pickup_orders, 635, 0x00},
    {sim_issue_pickup_orders, 636, 0x00},
    {sim_issue_pickup_orders, 637, 0x00},
    {sim_issue_pickup_orders, 638, 0x00},
    {sim_issue_pickup_orders, 639, 0x00},
    {sim_issue_pickup_orders, 640, 0x00},
    {sim_issue_pickup_orders, 641, 0x00},
    {sim_issue_pickup_orders, 642, 0x00},
    {sim_issue_pickup_orders, 643, 0x00},
    {sim_issue_pickup_orders, 644, 0x00},
    {sim_issue_pickup_orders, 645, 0x00},
    {sim_issue_pickup_orders, 646, 0x00},
    {sim_issue_pickup_orders, 647, 0x00},
    {sim_issue_pickup_orders, 648, 0x00},
    {sim_issue_pickup_orders, 649, 0x00},
    {sim_issue_pickup_orders, 650, 0x00},
    {sim_issue_pickup_orders, 651, 0x00},
    {sim_issue_pickup_orders, 652, 0x00},
    {sim_issue_pickup_orders, 653, 0x00},
    {sim_issue_pickup_orders, 654, 0x00},
    {sim_issue_pickup_orders, 655, 0x00},
    {sim_issue_pickup_orders, 656, 0x00},
    {sim_issue_pickup_orders, 657, 0x00},
    {sim_issue_pickup_orders, 658, 0x00},
    {sim_issue_pickup_orders, 659, 0x00},
    {sim_issue_pickup_orders, 660, 0x11},
    {sim_issue_pickup_orders, 661, 0xf0},
    {sim_issue_pickup_orders, 662, 0x80},
    {sim_issue_pickup_orders, 663, 0x00},
    {sim_issue_pickup_orders, 664, 0xce},
    {sim_issue_pickup_orders, 665, 0x5f},
    {sim_issue_pickup_orders, 666, 0x14},
    {sim_issue_pickup_orders, 667, 0x09},
    {sim_issue_pickup_orders, 668, 0x00},
    {sim_issue_pickup_orders, 669, 0x00},
    {sim_issue_pickup_orders, 670, 0x00},
    {sim_issue_pickup_orders, 671, 0x00},
    {sim_issue_pickup_orders, 676, 0x00},
    {sim_issue_pickup_orders, 677, 0x00},
    {sim_issue_pickup_orders, 678, 0x00},
    {sim_issue_pickup_orders, 679, 0x00},
    {sim_issue_pickup_units, 100, 0x3a},
    {sim_issue_pickup_units, 101, 0x15},
    {sim_issue_pickup_units, 103, 0x38},
    {sim_issue_pickup_orders, 570, 0x14},
    {sim_issue_pickup_orders, 571, 0x28},
    {sim_issue_pickup_orders, 572, 0x5f},
    {sim_issue_pickup_orders, 574, 0x04},
    {sim_issue_pickup_orders, 575, 0x00},
    {sim_issue_pickup_orders, 576, 0x00},
    {sim_issue_pickup_orders, 577, 0x00},
    {sim_issue_pickup_orders, 578, 0x00},
    {sim_issue_pickup_orders, 579, 0x00},
    {sim_issue_pickup_orders, 580, 0xff},
    {sim_issue_pickup_orders, 581, 0xff},
    {sim_issue_pickup_orders, 582, 0xff},
    {sim_issue_pickup_orders, 583, 0xff},
    {sim_issue_pickup_orders, 585, 0x10},
    {sim_issue_pickup_orders, 587, 0x38},
    {sim_issue_pickup_orders, 588, 0xf4},
    {sim_issue_pickup_orders, 589, 0x31},
    {sim_issue_pickup_orders, 590, 0x5f},
    {sim_issue_pickup_orders, 600, 0x3a},
    {sim_issue_pickup_orders, 601, 0x15},
    {sim_issue_pickup_orders, 603, 0x38},
    {sim_issue_pickup_orders, 604, 0x00},
    {sim_issue_pickup_orders, 605, 0x00},
    {sim_issue_pickup_orders, 606, 0x70},
    {sim_issue_pickup_orders, 607, 0x01},
    {sim_issue_pickup_orders, 608, 0x4b},
    {sim_issue_pickup_orders, 609, 0xf8},
    {sim_issue_pickup_orders, 610, 0xd8},
    {sim_issue_pickup_orders, 611, 0x77},
    {sim_issue_pickup_orders, 612, 0xff},
    {sim_issue_pickup_orders, 613, 0xff},
    {sim_issue_pickup_orders, 614, 0x97},
    {sim_issue_pickup_orders, 615, 0x01},
    {sim_issue_pickup_orders, 616, 0x00},
    {sim_issue_pickup_orders, 617, 0x00},
    {sim_issue_pickup_orders, 618, 0x00},
    {sim_issue_pickup_orders, 619, 0x00},
    {sim_issue_pickup_orders, 620, 0x00},
    {sim_issue_pickup_orders, 621, 0x00},
    {sim_issue_pickup_orders, 622, 0x00},
    {sim_issue_pickup_orders, 623, 0x00},
    {sim_issue_pickup_orders, 624, 0x00},
    {sim_issue_pickup_orders, 625, 0x00},
    {sim_issue_pickup_orders, 626, 0x00},
    {sim_issue_pickup_orders, 627, 0x00},
    {sim_issue_pickup_orders, 628, 0x00},
    {sim_issue_pickup_orders, 629, 0x00},
    {sim_issue_pickup_orders, 630, 0x00},
    {sim_issue_pickup_orders, 631, 0x00},
    {sim_issue_pickup_orders, 632, 0x00},
    {sim_issue_pickup_orders, 633, 0x00},
    {sim_issue_pickup_orders, 634, 0x00},
    {sim_issue_pickup_orders, 635, 0x00},
    {sim_issue_pickup_orders, 636, 0x00},
    {sim_issue_pickup_orders, 637, 0x00},
    {sim_issue_pickup_orders, 638, 0x00},
    {sim_issue_pickup_orders, 639, 0x00},
    {sim_issue_pickup_orders, 640, 0x00},
    {sim_issue_pickup_orders, 641, 0x00},
    {sim_issue_pickup_orders, 642, 0x00},
    {sim_issue_pickup_orders, 643, 0x00},
    {sim_issue_pickup_orders, 644, 0x00},
    {sim_issue_pickup_orders, 645, 0x00},
    {sim_issue_pickup_orders, 646, 0x00},
    {sim_issue_pickup_orders, 647, 0x00},
    {sim_issue_pickup_orders, 648, 0x03},
    {sim_issue_pickup_orders, 649, 0x00},
    {sim_issue_pickup_orders, 650, 0x00},
    {sim_issue_pickup_orders, 651, 0x00},
    {sim_issue_pickup_orders, 652, 0xa9},
    {sim_issue_pickup_orders, 653, 0x80},
    {sim_issue_pickup_orders, 654, 0x6f},
    {sim_issue_pickup_orders, 655, 0xba},
    {sim_issue_pickup_orders, 656, 0x00},
    {sim_issue_pickup_orders, 657, 0x00},
    {sim_issue_pickup_orders, 658, 0x00},
    {sim_issue_pickup_orders, 659, 0x00},
    {sim_issue_pickup_orders, 660, 0x01},
    {sim_issue_pickup_orders, 661, 0x80},
    {sim_issue_pickup_orders, 662, 0x02},
    {sim_issue_pickup_orders, 663, 0x00},
    {sim_issue_pickup_orders, 664, 0x62},
    {sim_issue_pickup_orders, 665, 0x73},
    {sim_issue_pickup_orders, 666, 0x64},
    {sim_issue_pickup_orders, 667, 0xeb},
    {sim_issue_pickup_orders, 668, 0x00},
    {sim_issue_pickup_orders, 669, 0x00},
    {sim_issue_pickup_orders, 670, 0x00},
    {sim_issue_pickup_orders, 671, 0x00},
    {sim_issue_pickup_orders, 676, 0x00},
    {sim_issue_pickup_orders, 677, 0x00},
    {sim_issue_pickup_orders, 678, 0x00},
    {sim_issue_pickup_orders, 679, 0x00},
    {sim_issue_pickup_units, 100, 0xac},
    {sim_issue_pickup_units, 101, 0x15},
    {sim_issue_pickup_units, 103, 0x38},
    {sim_issue_pickup_orders, 684, 0x14},
    {sim_issue_pickup_orders, 685, 0x28},
    {sim_issue_pickup_orders, 686, 0x5f},
    {sim_issue_pickup_orders, 688, 0x03},
    {sim_issue_pickup_orders, 689, 0x00},
    {sim_issue_pickup_orders, 690, 0x00},
    {sim_issue_pickup_orders, 691, 0x00},
    {sim_issue_pickup_orders, 692, 0x00},
    {sim_issue_pickup_orders, 693, 0x00},
    {sim_issue_pickup_orders, 694, 0xff},
    {sim_issue_pickup_orders, 695, 0xff},
    {sim_issue_pickup_orders, 696, 0xff},
    {sim_issue_pickup_orders, 697, 0xff},
    {sim_issue_pickup_orders, 699, 0x10},
    {sim_issue_pickup_orders, 701, 0x38},
    {sim_issue_pickup_orders, 702, 0xf4},
    {sim_issue_pickup_orders, 703, 0x31},
    {sim_issue_pickup_orders, 704, 0x5f},
    {sim_issue_pickup_orders, 714, 0xac},
    {sim_issue_pickup_orders, 715, 0x15},
    {sim_issue_pickup_orders, 717, 0x38},
    {sim_issue_pickup_orders, 718, 0x90},
    {sim_issue_pickup_orders, 719, 0x48},
    {sim_issue_pickup_orders, 720, 0xde},
    {sim_issue_pickup_orders, 721, 0x00},
    {sim_issue_pickup_orders, 722, 0xf6},
    {sim_issue_pickup_orders, 723, 0xa3},
    {sim_issue_pickup_orders, 724, 0x9d},
    {sim_issue_pickup_orders, 725, 0x44},
    {sim_issue_pickup_orders, 726, 0x00},
    {sim_issue_pickup_orders, 727, 0x00},
    {sim_issue_pickup_orders, 728, 0x68},
    {sim_issue_pickup_orders, 729, 0x00},
    {sim_issue_pickup_orders, 730, 0x00},
    {sim_issue_pickup_orders, 731, 0x00},
    {sim_issue_pickup_orders, 732, 0x00},
    {sim_issue_pickup_orders, 733, 0x00},
    {sim_issue_pickup_orders, 734, 0x00},
    {sim_issue_pickup_orders, 735, 0x00},
    {sim_issue_pickup_orders, 736, 0x00},
    {sim_issue_pickup_orders, 737, 0x00},
    {sim_issue_pickup_orders, 738, 0x00},
    {sim_issue_pickup_orders, 739, 0x00},
    {sim_issue_pickup_orders, 740, 0x00},
    {sim_issue_pickup_orders, 741, 0x00},
    {sim_issue_pickup_orders, 742, 0x00},
    {sim_issue_pickup_orders, 743, 0x00},
    {sim_issue_pickup_orders, 744, 0x00},
    {sim_issue_pickup_orders, 745, 0x00},
    {sim_issue_pickup_orders, 746, 0x00},
    {sim_issue_pickup_orders, 747, 0x00},
    {sim_issue_pickup_orders, 748, 0x00},
    {sim_issue_pickup_orders, 749, 0x00},
    {sim_issue_pickup_orders, 750, 0x00},
    {sim_issue_pickup_orders, 751, 0x00},
    {sim_issue_pickup_orders, 752, 0x00},
    {sim_issue_pickup_orders, 753, 0x00},
    {sim_issue_pickup_orders, 754, 0x00},
    {sim_issue_pickup_orders, 755, 0x00},
    {sim_issue_pickup_orders, 756, 0x00},
    {sim_issue_pickup_orders, 757, 0x00},
    {sim_issue_pickup_orders, 758, 0x00},
    {sim_issue_pickup_orders, 759, 0x00},
    {sim_issue_pickup_orders, 760, 0x00},
    {sim_issue_pickup_orders, 761, 0x00},
    {sim_issue_pickup_orders, 762, 0x00},
    {sim_issue_pickup_orders, 763, 0x00},
    {sim_issue_pickup_orders, 764, 0x00},
    {sim_issue_pickup_orders, 765, 0x00},
    {sim_issue_pickup_orders, 766, 0x24},
    {sim_issue_pickup_orders, 767, 0x71},
    {sim_issue_pickup_orders, 768, 0xf4},
    {sim_issue_pickup_orders, 769, 0x85},
    {sim_issue_pickup_orders, 770, 0x00},
    {sim_issue_pickup_orders, 771, 0x00},
    {sim_issue_pickup_orders, 772, 0x00},
    {sim_issue_pickup_orders, 773, 0x00},
    {sim_issue_pickup_orders, 774, 0x71},
    {sim_issue_pickup_orders, 775, 0x10},
    {sim_issue_pickup_orders, 776, 0x02},
    {sim_issue_pickup_orders, 777, 0x00},
    {sim_issue_pickup_orders, 778, 0xe7},
    {sim_issue_pickup_orders, 779, 0xf7},
    {sim_issue_pickup_orders, 780, 0xb1},
    {sim_issue_pickup_orders, 781, 0x00},
    {sim_issue_pickup_orders, 782, 0x00},
    {sim_issue_pickup_orders, 783, 0x00},
    {sim_issue_pickup_orders, 784, 0x00},
    {sim_issue_pickup_orders, 785, 0x00},
    {sim_issue_pickup_orders, 790, 0x00},
    {sim_issue_pickup_orders, 791, 0x00},
    {sim_issue_pickup_orders, 792, 0x00},
    {sim_issue_pickup_orders, 793, 0x00},
    {sim_issue_pickup_orders, 205, 0x04},
    {sim_issue_pickup_orders, 216, 0x3a},
    {sim_issue_pickup_orders, 217, 0x15},
    {sim_issue_pickup_orders, 570, 0x14},
    {sim_issue_pickup_orders, 571, 0x28},
    {sim_issue_pickup_orders, 572, 0x5f},
    {sim_issue_pickup_orders, 574, 0x05},
    {sim_issue_pickup_orders, 575, 0x00},
    {sim_issue_pickup_orders, 576, 0x00},
    {sim_issue_pickup_orders, 577, 0x00},
    {sim_issue_pickup_orders, 578, 0x00},
    {sim_issue_pickup_orders, 579, 0x00},
    {sim_issue_pickup_orders, 580, 0xff},
    {sim_issue_pickup_orders, 581, 0xff},
    {sim_issue_pickup_orders, 582, 0xff},
    {sim_issue_pickup_orders, 583, 0xff},
    {sim_issue_pickup_orders, 585, 0x10},
    {sim_issue_pickup_orders, 587, 0x38},
    {sim_issue_pickup_orders, 588, 0xf4},
    {sim_issue_pickup_orders, 589, 0x31},
    {sim_issue_pickup_orders, 590, 0x5f},
    {sim_issue_pickup_orders, 600, 0x3a},
    {sim_issue_pickup_orders, 601, 0x15},
    {sim_issue_pickup_orders, 603, 0x38},
    {sim_issue_pickup_orders, 604, 0x00},
    {sim_issue_pickup_orders, 605, 0x00},
    {sim_issue_pickup_orders, 606, 0x80},
    {sim_issue_pickup_orders, 607, 0x00},
    {sim_issue_pickup_orders, 608, 0x7c},
    {sim_issue_pickup_orders, 609, 0x5d},
    {sim_issue_pickup_orders, 610, 0x31},
    {sim_issue_pickup_orders, 611, 0xc7},
    {sim_issue_pickup_orders, 612, 0x00},
    {sim_issue_pickup_orders, 613, 0x00},
    {sim_issue_pickup_orders, 614, 0x78},
    {sim_issue_pickup_orders, 615, 0x00},
    {sim_issue_pickup_orders, 616, 0x00},
    {sim_issue_pickup_orders, 617, 0x00},
    {sim_issue_pickup_orders, 618, 0x00},
    {sim_issue_pickup_orders, 619, 0x00},
    {sim_issue_pickup_orders, 620, 0x00},
    {sim_issue_pickup_orders, 621, 0x00},
    {sim_issue_pickup_orders, 622, 0x00},
    {sim_issue_pickup_orders, 623, 0x00},
    {sim_issue_pickup_orders, 624, 0x00},
    {sim_issue_pickup_orders, 625, 0x00},
    {sim_issue_pickup_orders, 626, 0x00},
    {sim_issue_pickup_orders, 627, 0x00},
    {sim_issue_pickup_orders, 628, 0x00},
    {sim_issue_pickup_orders, 629, 0x00},
    {sim_issue_pickup_orders, 630, 0x00},
    {sim_issue_pickup_orders, 631, 0x00},
    {sim_issue_pickup_orders, 632, 0x00},
    {sim_issue_pickup_orders, 633, 0x00},
    {sim_issue_pickup_orders, 634, 0x00},
    {sim_issue_pickup_orders, 635, 0x00},
    {sim_issue_pickup_orders, 636, 0x00},
    {sim_issue_pickup_orders, 637, 0x00},
    {sim_issue_pickup_orders, 638, 0x00},
    {sim_issue_pickup_orders, 639, 0x00},
    {sim_issue_pickup_orders, 640, 0x00},
    {sim_issue_pickup_orders, 641, 0x00},
    {sim_issue_pickup_orders, 642, 0x00},
    {sim_issue_pickup_orders, 643, 0x00},
    {sim_issue_pickup_orders, 644, 0x00},
    {sim_issue_pickup_orders, 645, 0x00},
    {sim_issue_pickup_orders, 646, 0x00},
    {sim_issue_pickup_orders, 647, 0x00},
    {sim_issue_pickup_orders, 648, 0x00},
    {sim_issue_pickup_orders, 649, 0x00},
    {sim_issue_pickup_orders, 650, 0x00},
    {sim_issue_pickup_orders, 651, 0x00},
    {sim_issue_pickup_orders, 652, 0xc2},
    {sim_issue_pickup_orders, 653, 0x1d},
    {sim_issue_pickup_orders, 654, 0x25},
    {sim_issue_pickup_orders, 655, 0xed},
    {sim_issue_pickup_orders, 656, 0x00},
    {sim_issue_pickup_orders, 657, 0x00},
    {sim_issue_pickup_orders, 658, 0x00},
    {sim_issue_pickup_orders, 659, 0x00},
    {sim_issue_pickup_orders, 660, 0x81},
    {sim_issue_pickup_orders, 661, 0xf0},
    {sim_issue_pickup_orders, 662, 0x00},
    {sim_issue_pickup_orders, 663, 0x00},
    {sim_issue_pickup_orders, 664, 0x30},
    {sim_issue_pickup_orders, 665, 0x70},
    {sim_issue_pickup_orders, 666, 0x9d},
    {sim_issue_pickup_orders, 667, 0xad},
    {sim_issue_pickup_orders, 668, 0x00},
    {sim_issue_pickup_orders, 669, 0x00},
    {sim_issue_pickup_orders, 670, 0x00},
    {sim_issue_pickup_orders, 671, 0x00},
    {sim_issue_pickup_orders, 672, 0xe4},
    {sim_issue_pickup_orders, 673, 0x13},
    {sim_issue_pickup_orders, 675, 0x38},
    {sim_issue_pickup_orders, 676, 0x00},
    {sim_issue_pickup_orders, 677, 0x00},
    {sim_issue_pickup_orders, 678, 0x00},
    {sim_issue_pickup_orders, 679, 0x00},
    {sim_issue_pickup_units, 96, 0xac},
    {sim_issue_pickup_units, 97, 0x15},
    {sim_issue_pickup_orders, 228, 0x14},
    {sim_issue_pickup_orders, 229, 0x28},
    {sim_issue_pickup_orders, 230, 0x5f},
    {sim_issue_pickup_orders, 246, 0xf4},
    {sim_issue_pickup_orders, 247, 0x31},
    {sim_issue_pickup_orders, 248, 0x5f},
    {sim_issue_pickup_orders, 250, 0x00},
    {sim_issue_pickup_orders, 251, 0x00},
    {sim_issue_pickup_orders, 253, 0x00},
    {sim_issue_pickup_orders, 330, 0xc8},
    {sim_issue_pickup_orders, 342, 0x14},
    {sim_issue_pickup_orders, 343, 0x28},
    {sim_issue_pickup_orders, 344, 0x5f},
    {sim_issue_pickup_orders, 360, 0xf4},
    {sim_issue_pickup_orders, 361, 0x31},
    {sim_issue_pickup_orders, 362, 0x5f},
    {sim_issue_pickup_orders, 461, 0x00},
    {sim_issue_pickup_orders, 462, 0x00},
    {sim_issue_pickup_orders, 463, 0x00},
    {sim_issue_pickup_orders, 464, 0x00},
    {sim_issue_pickup_orders, 465, 0x00},
    {sim_issue_pickup_orders, 482, 0x00},
    {sim_issue_pickup_orders, 483, 0x00},
    {sim_issue_pickup_orders, 485, 0x00},
    {sim_issue_pickup_orders, 684, 0x14},
    {sim_issue_pickup_orders, 685, 0x28},
    {sim_issue_pickup_orders, 686, 0x5f},
    {sim_issue_pickup_orders, 688, 0x04},
    {sim_issue_pickup_orders, 689, 0x00},
    {sim_issue_pickup_orders, 690, 0x00},
    {sim_issue_pickup_orders, 691, 0x00},
    {sim_issue_pickup_orders, 692, 0x00},
    {sim_issue_pickup_orders, 693, 0x00},
    {sim_issue_pickup_orders, 694, 0xff},
    {sim_issue_pickup_orders, 695, 0xff},
    {sim_issue_pickup_orders, 696, 0xff},
    {sim_issue_pickup_orders, 697, 0xff},
    {sim_issue_pickup_orders, 699, 0x10},
    {sim_issue_pickup_orders, 701, 0x38},
    {sim_issue_pickup_orders, 702, 0xf4},
    {sim_issue_pickup_orders, 703, 0x31},
    {sim_issue_pickup_orders, 704, 0x5f},
    {sim_issue_pickup_orders, 714, 0xac},
    {sim_issue_pickup_orders, 715, 0x15},
    {sim_issue_pickup_orders, 717, 0x38},
    {sim_issue_pickup_orders, 718, 0x00},
    {sim_issue_pickup_orders, 719, 0x00},
    {sim_issue_pickup_orders, 720, 0x88},
    {sim_issue_pickup_orders, 721, 0x01},
    {sim_issue_pickup_orders, 722, 0x85},
    {sim_issue_pickup_orders, 723, 0xc8},
    {sim_issue_pickup_orders, 724, 0x9e},
    {sim_issue_pickup_orders, 725, 0x57},
    {sim_issue_pickup_orders, 726, 0xff},
    {sim_issue_pickup_orders, 727, 0xff},
    {sim_issue_pickup_orders, 728, 0x2f},
    {sim_issue_pickup_orders, 729, 0x00},
    {sim_issue_pickup_orders, 730, 0x00},
    {sim_issue_pickup_orders, 731, 0x00},
    {sim_issue_pickup_orders, 732, 0x00},
    {sim_issue_pickup_orders, 733, 0x00},
    {sim_issue_pickup_orders, 734, 0x00},
    {sim_issue_pickup_orders, 735, 0x00},
    {sim_issue_pickup_orders, 736, 0x00},
    {sim_issue_pickup_orders, 737, 0x00},
    {sim_issue_pickup_orders, 738, 0x00},
    {sim_issue_pickup_orders, 739, 0x00},
    {sim_issue_pickup_orders, 740, 0x00},
    {sim_issue_pickup_orders, 741, 0x00},
    {sim_issue_pickup_orders, 742, 0x00},
    {sim_issue_pickup_orders, 743, 0x00},
    {sim_issue_pickup_orders, 745, 0x00},
    {sim_issue_pickup_orders, 746, 0x00},
    {sim_issue_pickup_orders, 747, 0x00},
    {sim_issue_pickup_orders, 748, 0x00},
    {sim_issue_pickup_orders, 749, 0x00},
    {sim_issue_pickup_orders, 750, 0x00},
    {sim_issue_pickup_orders, 751, 0x00},
    {sim_issue_pickup_orders, 752, 0x00},
    {sim_issue_pickup_orders, 753, 0x00},
    {sim_issue_pickup_orders, 754, 0x00},
    {sim_issue_pickup_orders, 755, 0x00},
    {sim_issue_pickup_orders, 756, 0x00},
    {sim_issue_pickup_orders, 757, 0x00},
    {sim_issue_pickup_orders, 758, 0x00},
    {sim_issue_pickup_orders, 759, 0x00},
    {sim_issue_pickup_orders, 760, 0x00},
    {sim_issue_pickup_orders, 761, 0x00},
    {sim_issue_pickup_orders, 762, 0x04},
    {sim_issue_pickup_orders, 763, 0x00},
    {sim_issue_pickup_orders, 764, 0x00},
    {sim_issue_pickup_orders, 765, 0x00},
    {sim_issue_pickup_orders, 766, 0x5e},
    {sim_issue_pickup_orders, 767, 0xee},
    {sim_issue_pickup_orders, 768, 0xef},
    {sim_issue_pickup_orders, 769, 0xa3},
    {sim_issue_pickup_orders, 770, 0x00},
    {sim_issue_pickup_orders, 771, 0x00},
    {sim_issue_pickup_orders, 772, 0x00},
    {sim_issue_pickup_orders, 773, 0x00},
    {sim_issue_pickup_orders, 774, 0x81},
    {sim_issue_pickup_orders, 775, 0x74},
    {sim_issue_pickup_orders, 776, 0x00},
    {sim_issue_pickup_orders, 777, 0x00},
    {sim_issue_pickup_orders, 778, 0x29},
    {sim_issue_pickup_orders, 779, 0xd8},
    {sim_issue_pickup_orders, 780, 0xfd},
    {sim_issue_pickup_orders, 781, 0x10},
    {sim_issue_pickup_orders, 782, 0x00},
    {sim_issue_pickup_orders, 783, 0x00},
    {sim_issue_pickup_orders, 784, 0x00},
    {sim_issue_pickup_orders, 785, 0x00},
    {sim_issue_pickup_orders, 786, 0xc8},
    {sim_issue_pickup_orders, 787, 0x14},
    {sim_issue_pickup_orders, 789, 0x38},
    {sim_issue_pickup_orders, 790, 0x00},
    {sim_issue_pickup_orders, 791, 0x00},
    {sim_issue_pickup_orders, 792, 0x00},
    {sim_issue_pickup_orders, 793, 0x00},
    {sim_issue_pickup_units, 96, 0xc8},
    {sim_issue_pickup_units, 97, 0x14},
    {sim_issue_pickup_units, 276, 0xe0},
    {sim_issue_pickup_orders, 119, 0x00},
    {sim_issue_pickup_orders, 120, 0x00},
    {sim_issue_pickup_orders, 121, 0x00},
    {sim_issue_pickup_orders, 122, 0x00},
    {sim_issue_pickup_orders, 123, 0x00},
    {sim_issue_pickup_orders, 456, 0x14},
    {sim_issue_pickup_orders, 457, 0x28},
    {sim_issue_pickup_orders, 458, 0x5f},
    {sim_issue_pickup_orders, 460, 0x04},
    {sim_issue_pickup_orders, 461, 0x00},
    {sim_issue_pickup_orders, 462, 0x00},
    {sim_issue_pickup_orders, 463, 0x00},
    {sim_issue_pickup_orders, 464, 0x00},
    {sim_issue_pickup_orders, 465, 0x00},
    {sim_issue_pickup_orders, 466, 0xff},
    {sim_issue_pickup_orders, 467, 0xff},
    {sim_issue_pickup_orders, 468, 0xff},
    {sim_issue_pickup_orders, 469, 0xff},
    {sim_issue_pickup_orders, 471, 0x10},
    {sim_issue_pickup_orders, 473, 0x38},
    {sim_issue_pickup_orders, 474, 0xf4},
    {sim_issue_pickup_orders, 475, 0x31},
    {sim_issue_pickup_orders, 476, 0x5f},
    {sim_issue_pickup_orders, 486, 0xc8},
    {sim_issue_pickup_orders, 487, 0x14},
    {sim_issue_pickup_orders, 489, 0x38},
    {sim_issue_pickup_orders, 490, 0xff},
    {sim_issue_pickup_orders, 491, 0xff},
    {sim_issue_pickup_orders, 492, 0xcf},
    {sim_issue_pickup_orders, 493, 0x69},
    {sim_issue_pickup_orders, 494, 0x62},
    {sim_issue_pickup_orders, 495, 0x96},
    {sim_issue_pickup_orders, 496, 0x3d},
    {sim_issue_pickup_orders, 497, 0x6b},
    {sim_issue_pickup_orders, 498, 0xff},
    {sim_issue_pickup_orders, 499, 0xff},
    {sim_issue_pickup_orders, 500, 0xb7},
    {sim_issue_pickup_orders, 501, 0x01},
    {sim_issue_pickup_orders, 502, 0x00},
    {sim_issue_pickup_orders, 503, 0x00},
    {sim_issue_pickup_orders, 504, 0x00},
    {sim_issue_pickup_orders, 505, 0x00},
    {sim_issue_pickup_orders, 506, 0x00},
    {sim_issue_pickup_orders, 507, 0x00},
    {sim_issue_pickup_orders, 508, 0x00},
    {sim_issue_pickup_orders, 509, 0x00},
    {sim_issue_pickup_orders, 510, 0x00},
    {sim_issue_pickup_orders, 511, 0x00},
    {sim_issue_pickup_orders, 512, 0x00},
    {sim_issue_pickup_orders, 513, 0x00},
    {sim_issue_pickup_orders, 514, 0x00},
    {sim_issue_pickup_orders, 515, 0x00},
    {sim_issue_pickup_orders, 516, 0x00},
    {sim_issue_pickup_orders, 517, 0x00},
    {sim_issue_pickup_orders, 518, 0x00},
    {sim_issue_pickup_orders, 519, 0x00},
    {sim_issue_pickup_orders, 520, 0x00},
    {sim_issue_pickup_orders, 521, 0x00},
    {sim_issue_pickup_orders, 522, 0x00},
    {sim_issue_pickup_orders, 523, 0x00},
    {sim_issue_pickup_orders, 524, 0x00},
    {sim_issue_pickup_orders, 525, 0x00},
    {sim_issue_pickup_orders, 526, 0x00},
    {sim_issue_pickup_orders, 527, 0x00},
    {sim_issue_pickup_orders, 528, 0x00},
    {sim_issue_pickup_orders, 529, 0x00},
    {sim_issue_pickup_orders, 530, 0x00},
    {sim_issue_pickup_orders, 531, 0x00},
    {sim_issue_pickup_orders, 532, 0x00},
    {sim_issue_pickup_orders, 533, 0x00},
    {sim_issue_pickup_orders, 534, 0x04},
    {sim_issue_pickup_orders, 535, 0x00},
    {sim_issue_pickup_orders, 536, 0x00},
    {sim_issue_pickup_orders, 537, 0x00},
    {sim_issue_pickup_orders, 538, 0x61},
    {sim_issue_pickup_orders, 539, 0x49},
    {sim_issue_pickup_orders, 540, 0xb3},
    {sim_issue_pickup_orders, 541, 0x52},
    {sim_issue_pickup_orders, 542, 0x00},
    {sim_issue_pickup_orders, 543, 0x00},
    {sim_issue_pickup_orders, 544, 0x00},
    {sim_issue_pickup_orders, 545, 0x00},
    {sim_issue_pickup_orders, 546, 0x01},
    {sim_issue_pickup_orders, 547, 0xa0},
    {sim_issue_pickup_orders, 548, 0x00},
    {sim_issue_pickup_orders, 549, 0x00},
    {sim_issue_pickup_orders, 550, 0xed},
    {sim_issue_pickup_orders, 551, 0x15},
    {sim_issue_pickup_orders, 552, 0x1c},
    {sim_issue_pickup_orders, 553, 0x58},
    {sim_issue_pickup_orders, 554, 0x00},
    {sim_issue_pickup_orders, 555, 0x00},
    {sim_issue_pickup_orders, 556, 0x00},
    {sim_issue_pickup_orders, 557, 0x00},
    {sim_issue_pickup_orders, 558, 0x72},
    {sim_issue_pickup_orders, 559, 0x13},
    {sim_issue_pickup_orders, 561, 0x38},
    {sim_issue_pickup_orders, 562, 0x00},
    {sim_issue_pickup_orders, 563, 0x00},
    {sim_issue_pickup_orders, 564, 0x00},
    {sim_issue_pickup_orders, 565, 0x00},
    {sim_issue_pickup_orders, 216, 0x00},
    {sim_issue_pickup_orders, 217, 0x00},
    {sim_issue_pickup_orders, 219, 0x00},
    {sim_issue_pickup_orders, 342, 0x14},
    {sim_issue_pickup_orders, 343, 0x28},
    {sim_issue_pickup_orders, 344, 0x5f},
    {sim_issue_pickup_orders, 360, 0xf4},
    {sim_issue_pickup_orders, 361, 0x31},
    {sim_issue_pickup_orders, 362, 0x5f},
    {sim_issue_pickup_orders, 433, 0xc0},
    {sim_issue_pickup_orders, 570, 0x14},
    {sim_issue_pickup_orders, 571, 0x28},
    {sim_issue_pickup_orders, 572, 0x5f},
    {sim_issue_pickup_orders, 574, 0x07},
    {sim_issue_pickup_orders, 575, 0x00},
    {sim_issue_pickup_orders, 576, 0x00},
    {sim_issue_pickup_orders, 577, 0x00},
    {sim_issue_pickup_orders, 578, 0x00},
    {sim_issue_pickup_orders, 579, 0x00},
    {sim_issue_pickup_orders, 580, 0xff},
    {sim_issue_pickup_orders, 581, 0xff},
    {sim_issue_pickup_orders, 582, 0xff},
    {sim_issue_pickup_orders, 583, 0xff},
    {sim_issue_pickup_orders, 588, 0xf4},
    {sim_issue_pickup_orders, 589, 0x31},
    {sim_issue_pickup_orders, 590, 0x5f},
    {sim_issue_pickup_orders, 600, 0x3a},
    {sim_issue_pickup_orders, 601, 0x15},
    {sim_issue_pickup_orders, 603, 0x38},
    {sim_issue_pickup_orders, 604, 0x00},
    {sim_issue_pickup_orders, 605, 0x00},
    {sim_issue_pickup_orders, 606, 0xb8},
    {sim_issue_pickup_orders, 607, 0x01},
    {sim_issue_pickup_orders, 608, 0xc6},
    {sim_issue_pickup_orders, 609, 0x95},
    {sim_issue_pickup_orders, 610, 0x0f},
    {sim_issue_pickup_orders, 611, 0x77},
    {sim_issue_pickup_orders, 612, 0xff},
    {sim_issue_pickup_orders, 613, 0xff},
    {sim_issue_pickup_orders, 614, 0x3f},
    {sim_issue_pickup_orders, 615, 0x01},
    {sim_issue_pickup_orders, 616, 0x00},
    {sim_issue_pickup_orders, 617, 0x00},
    {sim_issue_pickup_orders, 618, 0x00},
    {sim_issue_pickup_orders, 619, 0x00},
    {sim_issue_pickup_orders, 620, 0x00},
    {sim_issue_pickup_orders, 621, 0x00},
    {sim_issue_pickup_orders, 622, 0x00},
    {sim_issue_pickup_orders, 623, 0x00},
    {sim_issue_pickup_orders, 624, 0x00},
    {sim_issue_pickup_orders, 625, 0x00},
    {sim_issue_pickup_orders, 626, 0x00},
    {sim_issue_pickup_orders, 627, 0x00},
    {sim_issue_pickup_orders, 628, 0x00},
    {sim_issue_pickup_orders, 629, 0x00},
    {sim_issue_pickup_orders, 630, 0x00},
    {sim_issue_pickup_orders, 631, 0x00},
    {sim_issue_pickup_orders, 632, 0x00},
    {sim_issue_pickup_orders, 633, 0x00},
    {sim_issue_pickup_orders, 634, 0x00},
    {sim_issue_pickup_orders, 635, 0x00},
    {sim_issue_pickup_orders, 636, 0x00},
    {sim_issue_pickup_orders, 637, 0x00},
    {sim_issue_pickup_orders, 638, 0x00},
    {sim_issue_pickup_orders, 639, 0x00},
    {sim_issue_pickup_orders, 640, 0x00},
    {sim_issue_pickup_orders, 641, 0x00},
    {sim_issue_pickup_orders, 642, 0x00},
    {sim_issue_pickup_orders, 643, 0x00},
    {sim_issue_pickup_orders, 644, 0x00},
    {sim_issue_pickup_orders, 645, 0x00},
    {sim_issue_pickup_orders, 646, 0x00},
    {sim_issue_pickup_orders, 647, 0x00},
    {sim_issue_pickup_orders, 648, 0x05},
    {sim_issue_pickup_orders, 649, 0x00},
    {sim_issue_pickup_orders, 650, 0x00},
    {sim_issue_pickup_orders, 651, 0x00},
    {sim_issue_pickup_orders, 652, 0xfa},
    {sim_issue_pickup_orders, 653, 0x9a},
    {sim_issue_pickup_orders, 654, 0xf6},
    {sim_issue_pickup_orders, 655, 0x55},
    {sim_issue_pickup_orders, 656, 0x00},
    {sim_issue_pickup_orders, 657, 0x00},
    {sim_issue_pickup_orders, 658, 0x00},
    {sim_issue_pickup_orders, 659, 0x00},
    {sim_issue_pickup_orders, 660, 0x11},
    {sim_issue_pickup_orders, 661, 0xd4},
    {sim_issue_pickup_orders, 662, 0x80},
    {sim_issue_pickup_orders, 663, 0x00},
    {sim_issue_pickup_orders, 664, 0x8f},
    {sim_issue_pickup_orders, 665, 0x1b},
    {sim_issue_pickup_orders, 666, 0x6d},
    {sim_issue_pickup_orders, 667, 0x01},
    {sim_issue_pickup_orders, 668, 0x00},
    {sim_issue_pickup_orders, 669, 0x00},
    {sim_issue_pickup_orders, 670, 0x00},
    {sim_issue_pickup_orders, 671, 0x00},
    {sim_issue_pickup_orders, 676, 0x00},
    {sim_issue_pickup_orders, 677, 0x00},
    {sim_issue_pickup_orders, 678, 0x00},
    {sim_issue_pickup_orders, 679, 0x00},
};
enum SimIssuePickupCalled : uint8_t { sim_issue_pickup_calls_alloc, sim_issue_pickup_calls_free, sim_issue_pickup_calls_signal, sim_issue_pickup_calls_drop, sim_issue_pickup_calls_choose, sim_issue_pickup_calls_weapon, sim_issue_pickup_calls_nearby, sim_issue_pickup_calls_circle, sim_issue_pickup_calls_ring, sim_issue_pickup_calls_rect, sim_issue_pickup_calls_replace, sim_issue_pickup_calls_piece, sim_issue_pickup_calls_handler, sim_issue_pickup_calls_release, sim_issue_pickup_calls_find, sim_issue_pickup_calls_start, sim_issue_pickup_calls_send, sim_issue_pickup_calls_activity_start, sim_issue_pickup_calls_activity_walk, sim_issue_pickup_calls_activity_send, sim_issue_pickup_calls_kind_name };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SimIssuePickupCall {
    SimIssuePickupCalled called{};
    uint8_t argument_count{};
    SimIssuePickupRef arguments[4]{};
    SimIssuePickupRef result{};
};
inline constexpr SimIssuePickupCall sim_issue_pickup_calls[] = {
    {sim_issue_pickup_calls_alloc, 1, {{-1, 114}}, {sim_issue_pickup_orders, 228}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 2}},
    {sim_issue_pickup_calls_alloc, 1, {{-1, 114}}, {sim_issue_pickup_orders, 342}},
    {sim_issue_pickup_calls_drop, 2, {{sim_issue_pickup_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_issue_pickup_calls_alloc, 1, {{-1, 114}}, {sim_issue_pickup_orders, 228}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 1}},
    {sim_issue_pickup_calls_alloc, 1, {{-1, 114}}, {sim_issue_pickup_orders, 228}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 1}},
    {sim_issue_pickup_calls_alloc, 1, {{-1, 114}}, {sim_issue_pickup_orders, 456}},
    {sim_issue_pickup_calls_drop, 2, {{sim_issue_pickup_units, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 1}},
    {sim_issue_pickup_calls_alloc, 1, {{-1, 114}}, {sim_issue_pickup_orders, 342}},
    {sim_issue_pickup_calls_drop, 2, {{sim_issue_pickup_units, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_pickup_calls_free, 1, {{sim_issue_pickup_orders, 342}}, {-1, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 1}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 2}},
    {sim_issue_pickup_calls_alloc, 1, {{-1, 114}}, {sim_issue_pickup_orders, 456}},
    {sim_issue_pickup_calls_drop, 2, {{sim_issue_pickup_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_issue_pickup_calls_alloc, 1, {{-1, 114}}, {sim_issue_pickup_orders, 570}},
    {sim_issue_pickup_calls_free, 1, {{sim_issue_pickup_orders, 228}}, {-1, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 1}},
    {sim_issue_pickup_calls_alloc, 1, {{-1, 114}}, {sim_issue_pickup_orders, 684}},
    {sim_issue_pickup_calls_free, 1, {{sim_issue_pickup_orders, 684}}, {-1, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 1}},
    {sim_issue_pickup_calls_free, 1, {{sim_issue_pickup_orders, 114}}, {-1, 0}},
    {sim_issue_pickup_calls_alloc, 1, {{-1, 114}}, {sim_issue_pickup_orders, 342}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 1}},
    {sim_issue_pickup_calls_alloc, 1, {{-1, 114}}, {sim_issue_pickup_orders, 684}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 1}},
    {sim_issue_pickup_calls_alloc, 1, {{-1, 114}}, {sim_issue_pickup_orders, 684}},
    {sim_issue_pickup_calls_signal, 2, {{sim_issue_pickup_units, 0}, {-1, 3}}, {-1, 0}},
    {sim_issue_pickup_calls_free, 1, {{sim_issue_pickup_orders, 114}}, {-1, 0}},
    {sim_issue_pickup_calls_signal, 2, {{sim_issue_pickup_units, 0}, {-1, 3}}, {-1, 0}},
    {sim_issue_pickup_calls_free, 1, {{sim_issue_pickup_orders, 228}}, {-1, 0}},
    {sim_issue_pickup_calls_free, 1, {{sim_issue_pickup_orders, 684}}, {-1, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 1}},
    {sim_issue_pickup_calls_alloc, 1, {{-1, 114}}, {sim_issue_pickup_orders, 456}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 2}},
    {sim_issue_pickup_calls_alloc, 1, {{-1, 114}}, {sim_issue_pickup_orders, 570}},
    {sim_issue_pickup_calls_drop, 2, {{sim_issue_pickup_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_issue_pickup_calls_free, 1, {{sim_issue_pickup_orders, 570}}, {-1, 0}},
    {sim_issue_pickup_calls_alloc, 1, {{-1, 114}}, {sim_issue_pickup_orders, 570}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 1}},
    {sim_issue_pickup_calls_alloc, 1, {{-1, 114}}, {sim_issue_pickup_orders, 684}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 1}},
    {sim_issue_pickup_calls_alloc, 1, {{-1, 114}}, {sim_issue_pickup_orders, 570}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 1}},
    {sim_issue_pickup_calls_free, 1, {{sim_issue_pickup_orders, 342}}, {-1, 0}},
    {sim_issue_pickup_calls_alloc, 1, {{-1, 114}}, {sim_issue_pickup_orders, 684}},
    {sim_issue_pickup_calls_signal, 2, {{sim_issue_pickup_units, 0}, {-1, 3}}, {-1, 0}},
    {sim_issue_pickup_calls_free, 1, {{sim_issue_pickup_orders, 228}}, {-1, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 1}},
    {sim_issue_pickup_calls_alloc, 1, {{-1, 114}}, {sim_issue_pickup_orders, 456}},
    {sim_issue_pickup_calls_activity_start, 4, {{sim_issue_pickup_scripts, 0}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {sim_issue_pickup_calls_activity_send, 3, {{-1, 449570363}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 1}},
    {sim_issue_pickup_calls_free, 1, {{sim_issue_pickup_orders, 342}}, {-1, 0}},
    {sim_issue_pickup_calls_alloc, 1, {{-1, 114}}, {sim_issue_pickup_orders, 570}},
    {sim_issue_pickup_calls_free, 1, {{sim_issue_pickup_orders, 570}}, {-1, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 0}},
    {sim_issue_pickup_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {sim_issue_pickup_names, 1}},
};
// End of reference cases vqnrzxgxmx.
// clang-format on

// clang-format off
// Reference cases, generated: set rgqspvgpyx, 12 cases. Do not edit by hand.
enum SimQueueChosenOrderBuffer : int8_t { sim_queue_chosen_order_units, sim_queue_chosen_order_orders, sim_queue_chosen_order_game, sim_queue_chosen_order_players, sim_queue_chosen_order_defs, sim_queue_chosen_order_kinds, sim_queue_chosen_order_motion, sim_queue_chosen_order_points, sim_queue_chosen_order_goal_object, sim_queue_chosen_order_goals, sim_queue_chosen_order_scripts, sim_queue_chosen_order_names, sim_queue_chosen_order_choices };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SimQueueChosenOrderRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SimQueueChosenOrderCase {
    const char* name{};
    SimQueueChosenOrderRef unit{};
    SimQueueChosenOrderRef other{};
    uint32_t engage{};
    SimQueueChosenOrderRef position{};
    uint32_t counted{};
    uint32_t force{};
    uint16_t units_u0_slot{};
    SimQueueChosenOrderRef units_u0_motion{};
    SimQueueChosenOrderRef units_u0_node{};
    SimQueueChosenOrderRef units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    SimQueueChosenOrderRef units_u0_def{};
    SimQueueChosenOrderRef units_u0_seat{};
    SimQueueChosenOrderRef units_u0_script{};
    SimQueueChosenOrderRef units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    SimQueueChosenOrderRef units_u1_motion{};
    SimQueueChosenOrderRef units_u1_node{};
    SimQueueChosenOrderRef units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    SimQueueChosenOrderRef units_u1_def{};
    SimQueueChosenOrderRef units_u1_seat{};
    SimQueueChosenOrderRef units_u1_script{};
    SimQueueChosenOrderRef units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    SimQueueChosenOrderRef orders_o1_bound{};
    SimQueueChosenOrderRef orders_o1_target{};
    SimQueueChosenOrderRef orders_o1_link_next{};
    SimQueueChosenOrderRef orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    SimQueueChosenOrderRef orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    SimQueueChosenOrderRef orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    SimQueueChosenOrderRef orders_o2_bound{};
    SimQueueChosenOrderRef orders_o2_target{};
    SimQueueChosenOrderRef orders_o2_link_next{};
    SimQueueChosenOrderRef orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    SimQueueChosenOrderRef orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    SimQueueChosenOrderRef orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    SimQueueChosenOrderRef orders_o3_bound{};
    SimQueueChosenOrderRef orders_o3_target{};
    SimQueueChosenOrderRef orders_o3_link_next{};
    SimQueueChosenOrderRef orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    SimQueueChosenOrderRef orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    SimQueueChosenOrderRef orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    SimQueueChosenOrderRef orders_o4_bound{};
    SimQueueChosenOrderRef orders_o4_target{};
    SimQueueChosenOrderRef orders_o4_link_next{};
    SimQueueChosenOrderRef orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    SimQueueChosenOrderRef orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    SimQueueChosenOrderRef orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    SimQueueChosenOrderRef orders_o5_bound{};
    SimQueueChosenOrderRef orders_o5_target{};
    SimQueueChosenOrderRef orders_o5_link_next{};
    SimQueueChosenOrderRef orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    SimQueueChosenOrderRef orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    SimQueueChosenOrderRef orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    SimQueueChosenOrderRef orders_o6_bound{};
    SimQueueChosenOrderRef orders_o6_target{};
    SimQueueChosenOrderRef orders_o6_link_next{};
    SimQueueChosenOrderRef orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    SimQueueChosenOrderRef orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    SimQueueChosenOrderRef orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    SimQueueChosenOrderRef orders_o7_bound{};
    SimQueueChosenOrderRef orders_o7_target{};
    SimQueueChosenOrderRef orders_o7_link_next{};
    SimQueueChosenOrderRef orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    SimQueueChosenOrderRef orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    SimQueueChosenOrderRef orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    SimQueueChosenOrderRef orders_o8_bound{};
    SimQueueChosenOrderRef orders_o8_target{};
    SimQueueChosenOrderRef orders_o8_link_next{};
    SimQueueChosenOrderRef orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    SimQueueChosenOrderRef orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    SimQueueChosenOrderRef orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    SimQueueChosenOrderRef orders_o9_bound{};
    SimQueueChosenOrderRef orders_o9_target{};
    SimQueueChosenOrderRef orders_o9_link_next{};
    SimQueueChosenOrderRef orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    SimQueueChosenOrderRef orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    SimQueueChosenOrderRef orders_o9_tail_b{};
    SimQueueChosenOrderRef game_unit_begin{};
    SimQueueChosenOrderRef game_unit_end{};
    int32_t game_def_count{};
    SimQueueChosenOrderRef game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    SimQueueChosenOrderRef motion_m0_object{};
    SimQueueChosenOrderRef motion_m1_object{};
    SimQueueChosenOrderRef motion_m0_goal{};
    SimQueueChosenOrderRef motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    SimQueueChosenOrderRef goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    SimQueueChosenOrderRef game_pointer{};
    SimQueueChosenOrderRef kind_table{};
    SimQueueChosenOrderRef kind_table_end{};
    uint32_t result{};
    /// Index into sim_queue_chosen_order_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sim_queue_chosen_order_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SimQueueChosenOrderCase sim_queue_chosen_order_cases[] = {
    {"seed 12000037", {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, 0u, {sim_queue_chosen_order_points, 0}, 0u, 0u, 257u, {sim_queue_chosen_order_motion, 0}, {sim_queue_chosen_order_orders, 228}, {-1, 0}, {1375118626, 788944619, 1588839622}, {sim_queue_chosen_order_defs, 3380}, {sim_queue_chosen_order_players, 0}, {sim_queue_chosen_order_scripts, 0}, {-1, 0}, 250u, 182u, 3507177470u, 2u, {sim_queue_chosen_order_motion, 64}, {-1, 0}, {-1, 0}, {-2041973733, -1584150594, -169276788}, {sim_queue_chosen_order_defs, 1352}, {sim_queue_chosen_order_players, 256}, {sim_queue_chosen_order_scripts, 8}, {sim_queue_chosen_order_orders, 360}, 95u, 62u, 554403273u, 7u, 174u, 1538942909u, 4277423995u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 114}, {9497567, 12971452, 29134906}, 898846127u, 3640063036u, {-933259388, 1867403443, 240394751, -954524278, 837547071, -1561705815}, {2, 253626475, 208855842}, 8447489u, 2740854828u, 0u, {-1, 0}, 2351555489u, {-1, 0}, 4u, 122u, 3314382565u, 23448239u, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, {-1, 0}, {sim_queue_chosen_order_orders, 228}, {14657726, 2597840, 19375024}, 2552764856u, 4176859863u, {390947712, -593822242, -418450034, 240780145, -2001434357, 724131297}, {5, 793912858, 431696274}, 8430608u, 866394329u, 0u, {-1, 0}, 1079262150u, {-1, 0}, 0u, 36u, 4085606504u, 2408112878u, {-1, 0}, {sim_queue_chosen_order_units, 312}, {sim_queue_chosen_order_orders, 246}, {sim_queue_chosen_order_orders, 342}, {423315, 10664960, 31594573}, 172373200u, 1465255294u, {1757961922, 18204170, -2091940128, 31742473, -570239941, 339425625}, {3, 1593862996, 523406913}, 8431280u, 3751246677u, 0u, {-1, 0}, 793093707u, {-1, 0}, 161u, 128u, 2953904540u, 2491152429u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-2068078638, 527772210, -61484469}, 2240723429u, 83109692u, {-2106654315, 703563739, -75112079, -1294485980, -965635699, 2085174797}, {715049705, -1951272440, 199603952}, 440853965u, 421261554u, 2276846960u, {-1, 0}, 2036727773u, {-1, 0}, 210u, 243u, 421584386u, 1593012530u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {711983704, 1834614757, 101425239}, 841896887u, 4081138939u, {1327031316, 550762233, -1617705441, 224060247, 1999983151, 1936412279}, {1309788037, -1429552555, -1568441931}, 2063749775u, 455536358u, 431226619u, {-1, 0}, 2885227629u, {-1, 0}, 55u, 65u, 1964141028u, 1039158163u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1530655854, -1820495767, -1820748559}, 2635818050u, 3287862763u, {-1828857367, 299715625, -1285672795, -601888256, 178302799, -161391221}, {1742356227, 661892318, 266399978}, 776649364u, 1511572760u, 365391077u, {-1, 0}, 4079856072u, {-1, 0}, 130u, 232u, 760822612u, 1279555565u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1785765743, 1244854207, -1939429763}, 1301049097u, 3452487903u, {1320883318, -1433563156, 1970292948, -248239423, -102093289, 960139363}, {233732856, -1802342496, -173645453}, 143371095u, 3251618119u, 83921716u, {-1, 0}, 2561024487u, {-1, 0}, 234u, 71u, 1605377898u, 3623049668u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {633041793, 849722084, 987134744}, 1125464450u, 1619294608u, {427280171, -741856350, 20717436, -660071243, -1125845910, 1868369566}, {526095097, -845935845, -769728160}, 3362662745u, 2783244443u, 1158029664u, {-1, 0}, 2758172501u, {-1, 0}, 243u, 150u, 1441110688u, 814536440u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-534513167, 2091866527, 1677899889}, 1386004247u, 1790544040u, {775424702, -1030456279, -281137535, 1999463734, -1426925933, -197583133}, {726120241, 1772012993, -1779362030}, 1433575419u, 3610405661u, 3496034453u, {-1, 0}, 4127197484u, {-1, 0}, {sim_queue_chosen_order_units, 0}, {-1, 939528816}, 2, {sim_queue_chosen_order_defs, 0}, 3671752694u, 0u, 2733315353u, 1u, 1u, 60691713u, 2u, {2, 2}, 22936u, 3874809438u, {2, 2}, 52207u, 3950976800u, {1, 4}, 2565u, 3675110299u, {3, 3}, 2277u, 3295250570u, {2, 1}, 24625u, 1351621648u, {2, 2}, 53160u, 848977753u, 4812746u, 9217u, 4812746u, 8397456u, 4812746u, 8525392u, 4812746u, 156688u, 4812746u, 45201u, 4812746u, 33953u, 4812746u, 8389201u, 4812746u, 8389120u, {sim_queue_chosen_order_motion, 256}, {sim_queue_chosen_order_motion, 320}, {-1, 0}, {-1, 0}, {-760111267, -904678928, 965743398}, {0, 0, 0}, {0, 0, 0}, {sim_queue_chosen_order_goal_object, 16}, 4812748u, 0u, 0u, 0u, 2u, 1u, {sim_queue_chosen_order_game, 0}, {sim_queue_chosen_order_kinds, 0}, {-1, 939642056}, 1u, 0, 91, 0, 3},
    {"seed 12000038", {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, 0u, {-1, 0}, 7u, 1584634873u, 257u, {-1, 0}, {-1, 0}, {-1, 0}, {-762107377, 1300278566, 1554802612}, {sim_queue_chosen_order_defs, 3380}, {sim_queue_chosen_order_players, 0}, {sim_queue_chosen_order_scripts, 0}, {-1, 0}, 139u, 184u, 1628367363u, 2u, {sim_queue_chosen_order_motion, 64}, {-1, 0}, {-1, 0}, {-1983658418, -800741461, -223458413}, {sim_queue_chosen_order_defs, 2028}, {sim_queue_chosen_order_players, 256}, {sim_queue_chosen_order_scripts, 8}, {-1, 0}, 196u, 146u, 1895968357u, 7u, 140u, 1542532841u, 3148484127u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 114}, {3044360, 32872689, 32269573}, 206267275u, 1736196438u, {92809565, 349350028, 2040661453, 443322688, -2132903646, -1330002625}, {0, -1515129878, -1032835188}, 8406208u, 623507661u, 0u, {-1, 0}, 1547366261u, {-1, 0}, 6u, 240u, 4102146489u, 2070373154u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 228}, {25516636, 22136991, 4583118}, 680092488u, 2565621304u, {356682637, -1034798316, 590333964, -1612020101, 731233481, 496405295}, {2, -898830234, -664579946}, 62560u, 2571284794u, 0u, {-1, 0}, 601311112u, {-1, 0}, 61u, 223u, 1818726923u, 1525751320u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1601598113, -1251910608, 1107655459}, 1095557107u, 2364049386u, {514110944, -1962488724, 65519625, -2026560838, 1328288363, 1631817659}, {103291841, -1353247671, -165919130}, 2764544206u, 2886735617u, 1895591769u, {-1, 0}, 1609632658u, {-1, 0}, 179u, 238u, 449016389u, 3858163712u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {640187163, 2816126, -1148720532}, 2676189225u, 2722110506u, {-1721461304, 1886360806, -594434433, -476546992, 2127809849, -370589981}, {143787737, 1097424221, 849072060}, 652290890u, 1921334094u, 1753130680u, {-1, 0}, 697754988u, {-1, 0}, 209u, 224u, 3911258737u, 2793778950u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {2143924276, 1882033843, -24492146}, 2030062291u, 2065190206u, {625555521, 1247950145, -1786218588, -185861798, -203461638, -895176214}, {-811455642, -753177055, 1698510990}, 2277485208u, 796847662u, 2781985043u, {-1, 0}, 3431046442u, {-1, 0}, 184u, 91u, 2041858018u, 3628570502u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {2086607229, 1903046245, 553145012}, 2138454915u, 3100047232u, {-1594992645, 674323603, 2009371906, 1240486320, 990411315, -1114766700}, {-968150214, -1515698516, 47157842}, 3761301520u, 1533036457u, 557613571u, {-1, 0}, 2666261789u, {-1, 0}, 153u, 231u, 417449084u, 765779243u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1983718219, -1731107263, 926586349}, 3580355310u, 243070995u, {-1096497876, -433351764, 529885667, -410827177, 1719000979, 1836972880}, {-1863984837, 1402419098, 434210856}, 880219930u, 68400720u, 703097020u, {-1, 0}, 3137381027u, {-1, 0}, 41u, 136u, 547972564u, 2389678205u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-782180499, -1691459765, 1210446376}, 980527640u, 3915849121u, {1353982408, 1160002126, -1881213832, 2070562512, 1169931784, 2100183445}, {378263675, -585803367, -1293020214}, 1652169633u, 13324262u, 1338037469u, {-1, 0}, 4264595568u, {-1, 0}, 143u, 6u, 2037856370u, 1365237390u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-79219991, -1101426460, 82808326}, 1355392689u, 3890815870u, {-1286154979, 1465744647, -415117735, 265986716, 715711576, -228845975}, {1655753217, 99231961, 1590967425}, 4056577091u, 1460352930u, 236094717u, {-1, 0}, 2402057435u, {-1, 0}, {sim_queue_chosen_order_units, 0}, {-1, 939528816}, 6, {sim_queue_chosen_order_defs, 0}, 515523672u, 1u, 88310944u, 0u, 1u, 3970293151u, 1u, {4, 2}, 59205u, 3050624148u, {3, 4}, 36891u, 1803655712u, {4, 2}, 62852u, 2350396781u, {2, 4}, 8391u, 3485967072u, {2, 4}, 59708u, 3484827637u, {4, 1}, 43697u, 4062164915u, 4812746u, 38017u, 4812746u, 8581328u, 4812746u, 8430304u, 4812746u, 8443521u, 4812746u, 8447601u, 4812746u, 8442368u, 4812746u, 8392832u, 4812746u, 8521345u, {sim_queue_chosen_order_motion, 256}, {sim_queue_chosen_order_motion, 320}, {-1, 0}, {-1, 0}, {1105073733, -506982898, -515997878}, {0, 0, 0}, {0, 0, 0}, {sim_queue_chosen_order_goal_object, 16}, 4812748u, 0u, 0u, 0u, 2u, 3u, {sim_queue_chosen_order_game, 0}, {sim_queue_chosen_order_kinds, 0}, {-1, 939642056}, 1u, 91, 91, 3, 3},
    {"seed 12000039", {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, 0u, {-1, 0}, 7u, 3669808075u, 257u, {sim_queue_chosen_order_motion, 0}, {sim_queue_chosen_order_orders, 342}, {sim_queue_chosen_order_orders, 456}, {-1934194096, -496488082, 1828055756}, {sim_queue_chosen_order_defs, 2704}, {sim_queue_chosen_order_players, 0}, {sim_queue_chosen_order_scripts, 0}, {sim_queue_chosen_order_orders, 360}, 189u, 220u, 3775516262u, 258u, {sim_queue_chosen_order_motion, 64}, {-1, 0}, {-1, 0}, {-1317046244, -1847184542, -1497281465}, {sim_queue_chosen_order_defs, 3380}, {sim_queue_chosen_order_players, 256}, {sim_queue_chosen_order_scripts, 8}, {sim_queue_chosen_order_orders, 474}, 64u, 140u, 1359028797u, 3u, 35u, 3032153868u, 2151308929u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 114}, {32981710, 27148737, 15895209}, 996041274u, 338849654u, {1649209496, 2007914583, 674768549, -1317107021, 1697877575, -1952980102}, {4, -981097897, 1210068144}, 148993u, 4009023909u, 0u, {-1, 0}, 3452447717u, {-1, 0}, 7u, 86u, 1737600840u, 493373684u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 228}, {11223794, -2090606007, 8371087}, 126462376u, 1697295926u, {761445952, 804970933, 172192307, -459201007, -871390688, 826048165}, {1, -464349198, 1664948260}, 194096u, 88789475u, 0u, {-1, 0}, 2980402520u, {-1, 0}, 6u, 68u, 1628578129u, 2184866413u, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 342}, {6711614, 25539913, 13254355}, 201523891u, 3875522489u, {-552206563, 2117829542, -945302367, -1689342664, -1814510644, -8272484}, {3, 1239758580, 138669129}, 8397344u, 335666505u, 0u, {-1, 0}, 3669342525u, {-1, 0}, 4u, 159u, 2173453992u, 578372294u, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, {-1, 0}, {sim_queue_chosen_order_orders, 456}, {16534796, 1464905, 511645}, 317731911u, 2606960923u, {-784221477, 625971990, 847915136, -2066187539, -80315697, -1180721160}, {0, -1143126225, 1949137107}, 8574016u, 1740844183u, 0u, {-1, 0}, 1214806623u, {-1, 0}, 4u, 131u, 2365167516u, 2135628795u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 570}, {967753, 4506415, 30514255}, 3283260531u, 3064668493u, {-2099254900, -2111530725, 838451864, 1022496749, -587350998, 73530198}, {5, 448792495, 1552464917}, 656u, 2554682938u, 0u, {-1, 0}, 1136851099u, {-1, 0}, 11u, 6u, 3043292004u, 1241823968u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1984060876, -2105301743, 840842785}, 1318518092u, 3067711411u, {1658464420, -568732893, 1808130749, 634849268, 1612007776, -300117380}, {-164190475, 2146101153, 1086591982}, 2509235442u, 1260625722u, 542943320u, {-1, 0}, 531213459u, {-1, 0}, 78u, 42u, 1124358637u, 3473548241u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-445084855, 1982593377, 704405922}, 482745222u, 694173693u, {-43081998, -123077398, 565129584, 933954736, -1332163858, -1855021172}, {293136035, -1203990827, 354516710}, 1699336344u, 3020233109u, 4056019918u, {-1, 0}, 951244370u, {-1, 0}, 174u, 242u, 558546972u, 1348922296u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {790891312, 1711922737, -466236906}, 4086542605u, 871901524u, {-326830691, 886766662, 18035727, -1781653754, -1812957647, 1005915626}, {-750249714, -580938118, -578226190}, 2913738601u, 3865321833u, 728709613u, {-1, 0}, 1175258948u, {-1, 0}, 246u, 116u, 2339933512u, 3236545568u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-170214698, -226141866, 1817773473}, 3511515447u, 3005179458u, {-1523172215, 910333594, -156402030, 1990023053, 1375710939, 548865513}, {-1052575636, 1470750251, -503477315}, 1103789304u, 3304718738u, 499678518u, {-1, 0}, 1605907489u, {-1, 0}, {sim_queue_chosen_order_units, 0}, {-1, 939528816}, 2, {sim_queue_chosen_order_defs, 0}, 3756136280u, 1u, 1489191856u, 1u, 1u, 325814551u, 2u, {4, 2}, 63264u, 727866963u, {4, 3}, 50953u, 1284879734u, {2, 4}, 20755u, 1895185998u, {2, 2}, 33904u, 74092881u, {2, 3}, 21529u, 1571857590u, {2, 4}, 32501u, 1655129704u, 4812746u, 173200u, 4812746u, 8438368u, 4812746u, 42144u, 4812746u, 8429569u, 4812746u, 8433665u, 4812746u, 41984u, 4812746u, 8581761u, 4812746u, 8437905u, {sim_queue_chosen_order_motion, 256}, {sim_queue_chosen_order_motion, 320}, {-1, 0}, {-1, 0}, {-1152018240, 33423398, -22103109}, {0, 0, 0}, {0, 0, 0}, {sim_queue_chosen_order_goal_object, 16}, 4812748u, 0u, 0u, 0u, 3u, 3u, {sim_queue_chosen_order_game, 0}, {sim_queue_chosen_order_kinds, 0}, {-1, 939642056}, 1u, 182, 193, 6, 6},
    {"seed 12000040", {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, 4229044173u, {sim_queue_chosen_order_points, 0}, 7u, 0u, 257u, {-1, 0}, {sim_queue_chosen_order_orders, 114}, {sim_queue_chosen_order_orders, 342}, {-1624833370, -1861460225, 1084604758}, {sim_queue_chosen_order_defs, 676}, {sim_queue_chosen_order_players, 0}, {sim_queue_chosen_order_scripts, 0}, {sim_queue_chosen_order_orders, 588}, 137u, 111u, 1628391579u, 2u, {-1, 0}, {-1, 0}, {-1, 0}, {1683586495, 909750600, 33986880}, {sim_queue_chosen_order_defs, 676}, {sim_queue_chosen_order_players, 256}, {sim_queue_chosen_order_scripts, 8}, {-1, 0}, 151u, 129u, 3507112650u, 3u, 55u, 3055354821u, 3671651925u, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 114}, {11999951, 1605436797, 33173820}, 516463042u, 3018537082u, {1214665480, -1025158293, 2039014095, -537447225, 345425520, 1196207068}, {1, -2065433430, -1783700687}, 8393841u, 620623525u, 0u, {sim_queue_chosen_order_orders, 228}, 3742002577u, {-1, 0}, 0u, 116u, 1595974240u, 653540692u, {sim_queue_chosen_order_units, 0}, {-1, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 228}, {20580086, 15981456, -1331555297}, 3054513391u, 3258920969u, {-1543618346, 393351588, -40772633, 457591473, -1877969767, 1323327704}, {1, 357465884, -1893737718}, 8423057u, 3629636099u, 0u, {sim_queue_chosen_order_orders, 456}, 1105386120u, {-1, 0}, 6u, 253u, 1928500769u, 652370298u, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_orders, 132}, {sim_queue_chosen_order_orders, 342}, {18953354, 13709573, 17127201}, 1917856313u, 2515601394u, {351056853, -799276706, 1586152901, -1065435812, -311173002, -1093635640}, {2, -277172711, -310133787}, 165072u, 2537365663u, 0u, {-1, 0}, 1458960392u, {-1, 0}, 0u, 146u, 1735642212u, 3240058937u, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_orders, 360}, {sim_queue_chosen_order_orders, 456}, {31266618, 2126981, 3592556}, 3484687137u, 3604198505u, {-1417261946, 549522477, 701578607, -1041788815, 1323079973, 1660071161}, {1, -1806040726, 1519534449}, 25793u, 2564241898u, 0u, {-1, 0}, 2191689215u, {-1, 0}, 0u, 69u, 4055609905u, 2018486381u, {-1, 0}, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_orders, 474}, {sim_queue_chosen_order_orders, 570}, {30837694, 7003154, 10411622}, 1793746903u, 3825340223u, {424805485, 1647220930, -1746498695, -1749512291, 1327954872, -1704476272}, {0, -695913488, 1872394797}, 33280u, 2143743056u, 0u, {-1, 0}, 3957003190u, {-1, 0}, 249u, 170u, 3041432913u, 1539191456u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {547747573, 1360535752, -182435000}, 1416527980u, 134941181u, {1336357255, -1687737140, -1590893101, -1891239912, 949675867, -364439293}, {629722032, -1557894097, -91032417}, 606705023u, 3326720444u, 3736494435u, {-1, 0}, 1104874990u, {-1, 0}, 125u, 196u, 950995481u, 3831798543u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1750249171, -1936387383, -146239409}, 1298226959u, 3062957487u, {1387362589, -808575660, -2131232858, -1100866489, 1085986034, 1589093856}, {-344593339, -1991147429, -1844633034}, 4281654131u, 4010517150u, 4032678258u, {-1, 0}, 1728451755u, {-1, 0}, 34u, 27u, 3819610814u, 1213862208u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1144036185, -1138127244, 823023719}, 3126487462u, 448041009u, {-1628669592, 703545480, -29741417, -956629245, -1170169266, 1865391114}, {159177213, -635098276, -1768158309}, 3926093292u, 1886087251u, 2973883011u, {-1, 0}, 3358461675u, {-1, 0}, 82u, 24u, 2901747570u, 192351391u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1233673139, 490374002, -406298920}, 1853240049u, 2904595013u, {1935985489, -1411558250, 683479569, -720266578, 784406540, -1244445844}, {1785404371, 725521467, -829910009}, 1561025123u, 4272097600u, 1860408869u, {-1, 0}, 2562735862u, {-1, 0}, {sim_queue_chosen_order_units, 0}, {-1, 939528816}, 6, {sim_queue_chosen_order_defs, 0}, 2908672760u, 1u, 3776603420u, 2u, 1u, 330034728u, 2u, {3, 3}, 59010u, 2746612479u, {2, 2}, 32755u, 3517488649u, {3, 3}, 17419u, 169600158u, {3, 2}, 63273u, 2961046848u, {2, 4}, 18238u, 4186525392u, {3, 3}, 5659u, 234808841u, 4812746u, 37376u, 4812746u, 54320u, 4812746u, 8413377u, 4812746u, 8521360u, 4812746u, 8425505u, 4812746u, 8431168u, 4812746u, 8401553u, 4812746u, 8434705u, {sim_queue_chosen_order_motion, 256}, {sim_queue_chosen_order_motion, 320}, {-1, 0}, {-1, 0}, {878548617, 1460816943, -865873948}, {0, 0, 0}, {0, 0, 0}, {sim_queue_chosen_order_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 6u, {sim_queue_chosen_order_game, 0}, {sim_queue_chosen_order_kinds, 0}, {-1, 939642056}, 0u, 375, 0, 12, 1},
    {"seed 12000043", {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, 0u, {-1, 0}, 7u, 3560674367u, 257u, {sim_queue_chosen_order_motion, 0}, {sim_queue_chosen_order_orders, 114}, {-1, 0}, {-1971939549, 1254733354, -40514132}, {sim_queue_chosen_order_defs, 1352}, {sim_queue_chosen_order_players, 0}, {sim_queue_chosen_order_scripts, 0}, {sim_queue_chosen_order_orders, 132}, 75u, 13u, 1896637768u, 2u, {sim_queue_chosen_order_motion, 64}, {-1, 0}, {-1, 0}, {-1320141743, 1838325948, 153269182}, {sim_queue_chosen_order_defs, 2704}, {sim_queue_chosen_order_players, 256}, {sim_queue_chosen_order_scripts, 8}, {-1, 0}, 121u, 167u, 1762117348u, 3u, 111u, 3112033056u, 1093328878u, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 114}, {30591783, 5292603, 1579689296}, 180554289u, 455532947u, {629711161, 73180206, -1946377214, -253649860, -1347826577, 1386776797}, {4, 1823518549, 1377586424}, 8390161u, 2664497399u, 0u, {sim_queue_chosen_order_orders, 228}, 1731743120u, {-1, 0}, 1u, 173u, 4118044580u, 2929523812u, {sim_queue_chosen_order_units, 0}, {-1, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 228}, {21956064, 18665495, 204527942}, 4095363978u, 268563167u, {-451232846, -462332, -692561448, 1843778617, 993095304, -890447112}, {5, -256758169, 447483864}, 8389649u, 1336825823u, 0u, {-1, 0}, 803953621u, {-1, 0}, 7u, 235u, 484267508u, 2048529959u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 342}, {-1170499747, 1410432, 17655267}, 3280132179u, 2308339447u, {-1369563341, -625904625, 1915563255, 566706926, -87678397, -280625788}, {4, -803863054, 94501222}, 40992u, 2212943439u, 0u, {-1, 0}, 2093760984u, {-1, 0}, 215u, 207u, 2534481339u, 543349480u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {482544023, -1010091377, 936087682}, 4272275343u, 1675304837u, {89935248, 288323335, 104002784, 1299566167, 1666569480, -412907598}, {1696859000, 1277512317, 1211728328}, 2014774472u, 2303154543u, 792429338u, {-1, 0}, 3024452214u, {-1, 0}, 147u, 180u, 474750476u, 1849157770u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-134561223, 1477118215, 475350994}, 558165285u, 551713269u, {-1807667845, -1943231476, 218637082, 604475983, 529347688, -1727171096}, {-1044535248, -473309235, -567121547}, 4035747739u, 210111140u, 2005886445u, {-1, 0}, 4251158260u, {-1, 0}, 106u, 246u, 1627514017u, 4012418827u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-2097223921, -1644550144, -944583715}, 1206760345u, 3259203990u, {-61731474, 34464177, 2034780972, 1972606074, -460969612, 348097952}, {1148459909, 664787175, 1290371686}, 3893033652u, 1557660250u, 3472813683u, {-1, 0}, 1965062795u, {-1, 0}, 211u, 100u, 3178149962u, 647914073u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1334587053, -2124194913, -1475797897}, 4218457908u, 3092854175u, {1136248746, 316406668, -656152967, 566106511, -1283550776, 1236503563}, {1047327314, -1527076255, -949443078}, 2837843505u, 1961054817u, 3410025462u, {-1, 0}, 3622833865u, {-1, 0}, 125u, 90u, 3521677548u, 3730340438u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-213350081, -1349773048, -1190337378}, 2524576881u, 2533792202u, {-1010794123, -1373153086, -489131523, 1880315470, 1099562819, -1303007725}, {-177309992, 1293421378, -1031945670}, 1030577095u, 1420552557u, 424536174u, {-1, 0}, 743388046u, {-1, 0}, 177u, 140u, 2787378447u, 4131078125u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1457768754, -679885652, 308959258}, 1951375726u, 2351303359u, {-481800985, -1336940499, -469254264, 1830844435, 644286786, 782923333}, {1816013044, -1925222172, 123465685}, 781132325u, 2478247744u, 968489871u, {-1, 0}, 3754624395u, {-1, 0}, {sim_queue_chosen_order_units, 0}, {-1, 939528816}, 0, {sim_queue_chosen_order_defs, 0}, 4079108721u, 1u, 3109526111u, 1u, 0u, 163784051u, 1u, {3, 2}, 3392u, 3234007909u, {3, 3}, 49869u, 805188267u, {2, 1}, 21600u, 3540833020u, {2, 4}, 9155u, 3404086551u, {1, 1}, 33995u, 3891742810u, {1, 4}, 38374u, 3916368135u, 4812746u, 32945u, 4812746u, 672u, 4812746u, 62609u, 4812746u, 53888u, 4812746u, 8447105u, 4812746u, 25680u, 4812746u, 165008u, 4812746u, 57521u, {sim_queue_chosen_order_motion, 256}, {sim_queue_chosen_order_motion, 320}, {-1, 0}, {-1, 0}, {-1228293319, -1267358162, 381462710}, {0, 0, 0}, {0, 0, 0}, {sim_queue_chosen_order_goal_object, 16}, 4812748u, 0u, 0u, 0u, 1u, 4u, {sim_queue_chosen_order_game, 0}, {sim_queue_chosen_order_kinds, 0}, {-1, 939642056}, 1u, 375, 206, 13, 6},
    {"seed 12000047", {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 0}, 0u, {sim_queue_chosen_order_points, 0}, 0u, 0u, 1u, {sim_queue_chosen_order_motion, 0}, {sim_queue_chosen_order_orders, 228}, {-1, 0}, {1514664833, 583512794, 1192200724}, {sim_queue_chosen_order_defs, 0}, {sim_queue_chosen_order_players, 0}, {sim_queue_chosen_order_scripts, 0}, {-1, 0}, 96u, 211u, 2164484220u, 2u, {sim_queue_chosen_order_motion, 64}, {-1, 0}, {-1, 0}, {398307844, -1638842950, -2061367191}, {sim_queue_chosen_order_defs, 1352}, {sim_queue_chosen_order_players, 256}, {sim_queue_chosen_order_scripts, 8}, {sim_queue_chosen_order_orders, 132}, 142u, 210u, 4043328865u, 4u, 98u, 3302689372u, 395037204u, {-1, 0}, {sim_queue_chosen_order_units, 312}, {-1, 0}, {sim_queue_chosen_order_orders, 114}, {-594259148, 5400713, -610675203}, 3320228014u, 245332535u, {-622546501, -693301870, -1796098627, -359737506, 1019536108, -1279301984}, {3, 300037615, -1130351040}, 1264u, 1076283933u, 0u, {-1, 0}, 3049386831u, {-1, 0}, 7u, 110u, 2004840464u, 3067275564u, {sim_queue_chosen_order_units, 0}, {-1, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 228}, {32303904, 23134221, 18175715}, 664860999u, 696821091u, {-1715493423, -843851469, 1680452953, 1641420440, -1012030374, -1812125975}, {3, 141614413, 1761075329}, 54448u, 936373766u, 0u, {-1, 0}, 2347117345u, {-1, 0}, 0u, 123u, 907496192u, 832304025u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 342}, {11279093, 29317776, 11657888}, 1360502322u, 4175455258u, {2013829963, 123212187, -1476061458, 1371710402, -1293499649, 1033626563}, {2, 570505774, -1378096884}, 8398417u, 4273533216u, 0u, {-1, 0}, 4077694126u, {-1, 0}, 97u, 253u, 2484430417u, 590618110u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1309000997, 579145963, -1818352569}, 3049985612u, 928859245u, {1707465509, 176397013, 1123664153, 562123508, 1881486459, 65919726}, {-1363636106, 712493965, -1278852146}, 206076977u, 2047207190u, 437242053u, {-1, 0}, 2180264078u, {-1, 0}, 252u, 94u, 1571966540u, 2600684113u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1150583339, 1323778077, 2054348431}, 365356446u, 3890046372u, {642892304, -597004743, -1542595825, -219503719, 1973668469, -1858016157}, {357927589, 607022085, -596008302}, 3982050919u, 1999458573u, 2090823403u, {-1, 0}, 3104476938u, {-1, 0}, 159u, 24u, 1063681198u, 4002111031u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {754085553, 1168882243, 1855694194}, 1552475496u, 1151167034u, {-762215369, -1594510660, -1025178547, 805190171, -15145243, -1690118169}, {-160124872, 1845723169, -554546334}, 1683379469u, 1879305398u, 3207620092u, {-1, 0}, 3262659419u, {-1, 0}, 146u, 49u, 826559666u, 2727889851u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-704596020, -539778640, -681870334}, 2746707343u, 2396257036u, {-940410507, -1823523205, -460528805, 1678793256, -2047287870, 1448775330}, {-162045499, 1469469362, 634115602}, 3191769942u, 2245780348u, 3476548454u, {-1, 0}, 2034072363u, {-1, 0}, 231u, 2u, 109556248u, 3898443066u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1202176423, 1308406702, -1431645398}, 3912401645u, 2491462938u, {-967494293, 2146748407, 104913458, -1110179183, -1925073390, -873016909}, {701993779, -1383971957, 1536786226}, 4221543597u, 3997853224u, 4083800719u, {-1, 0}, 3476262131u, {-1, 0}, 5u, 248u, 4019484972u, 1988683764u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {616303407, 518947235, 361389838}, 2468198235u, 2603512224u, {-162447731, -509722643, -367913124, -1212045536, -409390862, -245033455}, {658827138, -852774568, -618825768}, 3375360075u, 2968836440u, 1344690775u, {-1, 0}, 4143057857u, {-1, 0}, {sim_queue_chosen_order_units, 0}, {-1, 939528816}, 4, {sim_queue_chosen_order_defs, 0}, 650471514u, 1u, 4108882766u, 1u, 1u, 1148856843u, 2u, {3, 4}, 8300u, 642914390u, {4, 3}, 42130u, 1667046492u, {4, 1}, 41726u, 2784601136u, {2, 2}, 54012u, 2419258679u, {4, 3}, 5240u, 2717736325u, {2, 4}, 30021u, 3457776758u, 4812746u, 57409u, 4812746u, 8425472u, 4812746u, 21632u, 4812746u, 5120u, 4812746u, 20544u, 4812746u, 8443393u, 4812746u, 8439312u, 4812746u, 8443024u, {sim_queue_chosen_order_motion, 256}, {sim_queue_chosen_order_motion, 320}, {-1, 0}, {-1, 0}, {-1410201243, -1325048502, 1328419740}, {0, 0, 0}, {0, 0, 0}, {sim_queue_chosen_order_goal_object, 16}, 4812748u, 0u, 0u, 0u, 7u, 5u, {sim_queue_chosen_order_game, 0}, {sim_queue_chosen_order_kinds, 0}, {-1, 939642056}, 0u, 581, 0, 19, 0},
    {"seed 12000048", {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, 334751751u, {sim_queue_chosen_order_points, 0}, 0u, 1810469093u, 257u, {sim_queue_chosen_order_motion, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 114}, {-288523901, 2119833309, -1397441731}, {sim_queue_chosen_order_defs, 1352}, {sim_queue_chosen_order_players, 0}, {sim_queue_chosen_order_scripts, 0}, {sim_queue_chosen_order_orders, 246}, 131u, 226u, 3506694648u, 2u, {-1, 0}, {-1, 0}, {-1, 0}, {1377347476, -1683318591, -555135080}, {sim_queue_chosen_order_defs, 676}, {sim_queue_chosen_order_players, 256}, {sim_queue_chosen_order_scripts, 8}, {sim_queue_chosen_order_orders, 132}, 79u, 163u, 4178414766u, 0u, 19u, 2645590197u, 962783972u, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, {-1, 0}, {sim_queue_chosen_order_orders, 114}, {25374122, 4283422, 23262218}, 3400028163u, 3584187063u, {1080708205, 890960734, 609272486, -1131968476, -35196347, 1449538002}, {0, -1718909642, -863304288}, 8528977u, 3710168424u, 0u, {-1, 0}, 1505275052u, {-1, 0}, 1u, 87u, 961216768u, 1947114261u, {-1, 0}, {sim_queue_chosen_order_units, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 228}, {33193896, 14932372, 15078415}, 3684309052u, 2334612018u, {1816422978, -1064893884, 960353859, -45416295, 911583381, -340889610}, {4, 473467596, -1589607428}, 8402433u, 3324344325u, 0u, {-1, 0}, 1301839479u, {-1, 0}, 241u, 79u, 17699873u, 2998987108u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1382804690, -775496086, 1266218639}, 3767449403u, 4216344047u, {-1353234503, -1280784055, -88720087, -1619822688, -1050221821, -1109967488}, {377816787, 2109244028, -753818521}, 339460745u, 3778036540u, 3282126199u, {-1, 0}, 2331365104u, {-1, 0}, 197u, 113u, 1262510824u, 2763353510u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {691310054, -1450564126, 1274313817}, 1268314790u, 3964604480u, {-962200829, 1097948097, 723555941, 74021107, 1167500360, -1293781977}, {1891346580, -1332977088, -1538525086}, 3015536097u, 3727236801u, 1138312985u, {-1, 0}, 208667140u, {-1, 0}, 156u, 85u, 3339507045u, 3920309525u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {221292849, 449192570, 262712062}, 1142658853u, 3910838042u, {47088934, -1624265101, 920558435, 1407434490, -1549701020, 941318386}, {-727427856, -1720383923, 237758707}, 360946761u, 2807785164u, 3151159981u, {-1, 0}, 392240302u, {-1, 0}, 84u, 71u, 828304408u, 2003752118u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {317721354, 1639520898, 533071158}, 863369798u, 194180952u, {-96312988, 2075783219, -230035604, 992288638, -2120683397, 1835805104}, {-485364163, 68291478, -377631258}, 1223005510u, 3018335328u, 1542161810u, {-1, 0}, 1080285182u, {-1, 0}, 176u, 85u, 1933733974u, 2489151666u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1932435319, -1194996233, 773751818}, 761844709u, 3583600015u, {-600319365, -932343513, 861981795, 2004589493, -2052452397, 1313976987}, {2019507674, 1667397416, -1653908341}, 699578678u, 2887551484u, 2571238093u, {-1, 0}, 1696149985u, {-1, 0}, 19u, 83u, 1945529281u, 1867285574u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {121851684, -1168574825, 901963410}, 2886048474u, 4102323157u, {69346154, 1235692269, 866209424, 1411069577, 1804333676, -1391892113}, {-2067929379, 883754798, 492383306}, 585004130u, 1712982827u, 3364907540u, {-1, 0}, 2139330397u, {-1, 0}, 201u, 114u, 1192048575u, 3735965442u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-24211451, -1119162878, -237955417}, 3015080837u, 3826932006u, {1223104921, -782638573, 1315268446, -1286335175, 261526976, 2029097399}, {304991828, -687575225, 125363217}, 1688466540u, 1608603163u, 3512966602u, {-1, 0}, 4186642503u, {-1, 0}, {sim_queue_chosen_order_units, 0}, {-1, 939528816}, 5, {sim_queue_chosen_order_defs, 0}, 1773755402u, 0u, 454319552u, 1u, 1u, 2735458058u, 2u, {2, 4}, 24341u, 2797057311u, {2, 1}, 36006u, 3820350580u, {1, 1}, 8113u, 1355640838u, {4, 3}, 18137u, 1450730157u, {2, 4}, 12351u, 857023604u, {3, 1}, 49559u, 1583904996u, 4812746u, 8417440u, 4812746u, 25745u, 4812746u, 8410865u, 4812746u, 8417297u, 4812746u, 8410320u, 4812746u, 8848u, 4812746u, 8451217u, 4812746u, 8450097u, {sim_queue_chosen_order_motion, 256}, {sim_queue_chosen_order_motion, 320}, {-1, 0}, {-1, 0}, {2129378334, 610758122, -225220121}, {0, 0, 0}, {0, 0, 0}, {sim_queue_chosen_order_goal_object, 16}, 4812748u, 0u, 0u, 0u, 3u, 2u, {sim_queue_chosen_order_game, 0}, {sim_queue_chosen_order_kinds, 0}, {-1, 939642056}, 1u, 581, 182, 19, 6},
    {"seed 12000049", {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, 53267895u, {sim_queue_chosen_order_points, 0}, 7u, 0u, 257u, {sim_queue_chosen_order_motion, 0}, {sim_queue_chosen_order_orders, 228}, {-1, 0}, {-1846688841, 452843578, -1633431513}, {sim_queue_chosen_order_defs, 0}, {sim_queue_chosen_order_players, 0}, {sim_queue_chosen_order_scripts, 0}, {sim_queue_chosen_order_orders, 132}, 168u, 160u, 4043557707u, 258u, {sim_queue_chosen_order_motion, 64}, {-1, 0}, {-1, 0}, {1560630272, 119592834, -1480346582}, {sim_queue_chosen_order_defs, 676}, {sim_queue_chosen_order_players, 256}, {sim_queue_chosen_order_scripts, 8}, {-1, 0}, 231u, 121u, 822108373u, 3u, 70u, 3570413041u, 4239035844u, {-1, 0}, {sim_queue_chosen_order_units, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 114}, {16290909, 18379971, 12867568}, 3814905925u, 3039734384u, {1819529792, -784272643, 754555698, -328905891, -455609702, 1242776792}, {2, -949008836, -625808152}, 8405137u, 3341310573u, 0u, {-1, 0}, 1087772607u, {-1, 0}, 7u, 49u, 805098985u, 494667307u, {sim_queue_chosen_order_units, 0}, {-1, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 228}, {25586956, 22470513, 29182365}, 989742922u, 2969089633u, {1621912091, 1342234988, -913987526, -321382117, 278581798, 286842473}, {5, 1675208416, -1212931806}, 8414368u, 3574171040u, 0u, {-1, 0}, 1375934654u, {-1, 0}, 6u, 195u, 1131534877u, 2121959044u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 342}, {27313865, 656317, 853499}, 3161523362u, 4477136u, {-1046697441, -818712976, -44376370, 1995111535, 92672860, 978576874}, {3, 1654809553, -170736867}, 8553569u, 1348440135u, 0u, {-1, 0}, 3904048364u, {-1, 0}, 49u, 128u, 3647167018u, 4142801945u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {2144254159, -1305044956, 1198997277}, 2987206071u, 3250721706u, {-178955183, -2060110594, 1458978891, 1091733940, 346305894, -752930782}, {-1770635441, 1650526080, 280362952}, 1188668846u, 1072156568u, 75579090u, {-1, 0}, 1211531423u, {-1, 0}, 45u, 95u, 3939643853u, 831729848u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1492683718, 2038566842, 920593280}, 2269515831u, 3982131319u, {399762813, 82995363, 1965270608, 1021145636, -1045506456, 1998102777}, {66166330, 921567745, 593851286}, 803821245u, 2732617826u, 828417172u, {-1, 0}, 2612329421u, {-1, 0}, 203u, 52u, 318307802u, 2771702811u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-918367296, -194391555, 76860438}, 1071518013u, 1119893473u, {-1011185121, -841134333, -476135747, -1117153351, 2084634294, 290971869}, {1154152731, 1725630735, -123226958}, 3356460778u, 579439331u, 1768522281u, {-1, 0}, 2092783967u, {-1, 0}, 20u, 211u, 519666140u, 161400477u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-118699685, 1496624824, 1352323561}, 1582916602u, 920995785u, {1570320423, 136335561, 1159154549, 592319593, -643050104, -1068890971}, {-1694335606, 1121562035, -1701759356}, 880606244u, 3573355224u, 2724403435u, {-1, 0}, 4005368532u, {-1, 0}, 71u, 43u, 2150839886u, 967451475u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-976237613, -1442642775, -1738637918}, 2863193271u, 2532499752u, {-1876489181, 1170852530, -278320291, -1973475876, -1300838546, 972912195}, {1906239225, 91462521, -1249079657}, 2945575864u, 3459447723u, 3116216840u, {-1, 0}, 4033481526u, {-1, 0}, 176u, 36u, 626999566u, 1654788497u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {848567033, -2002312804, -33133290}, 1194470468u, 1441730105u, {824635789, 234088134, 1414059059, -1759708716, 216646951, -1108680927}, {668928230, 515300199, 2123458762}, 579346638u, 4105143110u, 2620351877u, {-1, 0}, 1667253386u, {-1, 0}, {sim_queue_chosen_order_units, 0}, {-1, 939528816}, 0, {sim_queue_chosen_order_defs, 0}, 2347473210u, 1u, 2974431927u, 1u, 1u, 23608148u, 0u, {1, 1}, 62482u, 3327505141u, {2, 2}, 33316u, 2525986058u, {2, 3}, 15434u, 3697092766u, {1, 1}, 16413u, 3398340687u, {3, 1}, 9205u, 1562299706u, {2, 3}, 6593u, 1989985795u, 4812746u, 46593u, 4812746u, 29329u, 4812746u, 34465u, 4812746u, 46096u, 4812746u, 185409u, 4812746u, 8447040u, 4812746u, 12896u, 4812746u, 38416u, {sim_queue_chosen_order_motion, 256}, {sim_queue_chosen_order_motion, 320}, {-1, 0}, {-1, 0}, {-972115989, 1837827154, -1389815662}, {0, 0, 0}, {0, 0, 0}, {sim_queue_chosen_order_goal_object, 16}, 4812748u, 0u, 0u, 0u, 1u, 0u, {sim_queue_chosen_order_game, 0}, {sim_queue_chosen_order_kinds, 0}, {-1, 939642056}, 1u, 763, 110, 25, 4},
    {"seed 12000065", {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, 0u, {-1, 0}, 0u, 0u, 1u, {sim_queue_chosen_order_motion, 0}, {sim_queue_chosen_order_orders, 114}, {-1, 0}, {218894419, 1874906576, -1188811955}, {sim_queue_chosen_order_defs, 3380}, {sim_queue_chosen_order_players, 0}, {sim_queue_chosen_order_scripts, 0}, {sim_queue_chosen_order_orders, 588}, 145u, 217u, 553740261u, 2u, {sim_queue_chosen_order_motion, 64}, {-1, 0}, {-1, 0}, {249947579, -133607726, -339762853}, {sim_queue_chosen_order_defs, 3380}, {sim_queue_chosen_order_players, 256}, {sim_queue_chosen_order_scripts, 8}, {sim_queue_chosen_order_orders, 246}, 120u, 131u, 151070212u, 6u, 172u, 2356644868u, 3273207133u, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, {-1, 0}, {sim_queue_chosen_order_orders, 114}, {28013758, -231468207, 28204311}, 6594505u, 3760404199u, {1494034072, 1175803543, 1950342772, 1909598220, -1364853051, 1054316827}, {3, 2097055118, 632120969}, 8406225u, 2430233482u, 0u, {sim_queue_chosen_order_orders, 228}, 1757671103u, {-1, 0}, 6u, 209u, 957364349u, 4260325682u, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, {sim_queue_chosen_order_orders, 132}, {sim_queue_chosen_order_orders, 228}, {26787584, 23572448, 27374794}, 3414919238u, 3940660711u, {1476018921, -347420038, -222315400, -1557699872, -1609306371, 1682449275}, {0, -1484554070, 625198913}, 8450576u, 354851394u, 0u, {sim_queue_chosen_order_orders, 342}, 196712405u, {-1, 0}, 6u, 111u, 3552507476u, 2750557548u, {sim_queue_chosen_order_units, 0}, {-1, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 342}, {20479166, 22128090, 28807554}, 4087355401u, 3834203001u, {1898429642, 1365855541, 1630927634, 346903321, 1728816062, 2096179712}, {0, -780923283, 1200177169}, 8430672u, 2435994734u, 0u, {sim_queue_chosen_order_orders, 456}, 2889928593u, {-1, 0}, 5u, 36u, 3129497829u, 2197857743u, {sim_queue_chosen_order_units, 0}, {-1, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 456}, {25605701, 27641827, 24316369}, 3887030325u, 2123463105u, {1686590389, 1355230573, 405810392, -1462803539, -739844112, 184788092}, {2, 294894450, -1186674292}, 8414832u, 1285062825u, 0u, {-1, 0}, 3443282703u, {-1, 0}, 6u, 64u, 2495684917u, 2887577990u, {-1, 0}, {sim_queue_chosen_order_units, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 570}, {1335447373, 14217098, 10173575}, 3952294322u, 402834400u, {1336055871, -2012496947, 289336052, 1080136772, 801934128, 1810913477}, {1, -2108134016, 1928160500}, 62049u, 943227226u, 0u, {-1, 0}, 711556915u, {-1, 0}, 213u, 106u, 2438006921u, 3092145545u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-351239882, -1645106931, -1294208571}, 1350943028u, 4240808389u, {-1335961253, 96735425, 2085754575, -269035318, -1457531619, 607634595}, {1222284466, 1406659348, 2014492046}, 4207884607u, 2700226219u, 1103149880u, {-1, 0}, 2186648843u, {-1, 0}, 209u, 216u, 4006407867u, 275599862u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-265660609, -479157895, 480288790}, 485420199u, 3996643162u, {1749577780, -1349082765, 212298063, -799946616, -1051248344, -399022031}, {-1558700151, -1111191459, -701771526}, 715922144u, 2549714200u, 1828788373u, {-1, 0}, 2355129372u, {-1, 0}, 77u, 210u, 966473818u, 2358949202u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1675390710, 777414507, -1244286730}, 2057655155u, 3382720982u, {499731963, -1162817600, -899984668, -1594368505, 1037393948, -1425820137}, {1709581847, -2051652059, -483732708}, 2422798520u, 1619550183u, 98943485u, {-1, 0}, 111009040u, {-1, 0}, 111u, 238u, 3054289719u, 3811357762u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1052959600, 927634727, -668549680}, 4228643294u, 3846140038u, {1859721009, -874695442, -984052850, 1359811290, -1718401711, -702897043}, {-796925466, -1541026009, -1511712473}, 3741233831u, 501254322u, 2452559849u, {-1, 0}, 1788084096u, {-1, 0}, {sim_queue_chosen_order_units, 0}, {-1, 939528816}, 1, {sim_queue_chosen_order_defs, 0}, 4279787637u, 1u, 2947131222u, 3u, 1u, 3654532132u, 2u, {1, 2}, 12343u, 1689914095u, {2, 4}, 11033u, 4258080828u, {2, 2}, 24510u, 1301040888u, {2, 2}, 11281u, 4243953163u, {4, 3}, 15921u, 1642839746u, {4, 4}, 18131u, 2763524702u, 4812746u, 21121u, 4812746u, 13840u, 4812746u, 8545473u, 4812746u, 8417888u, 4812746u, 8442928u, 4812746u, 8426001u, 4812746u, 45297u, 4812746u, 8209u, {sim_queue_chosen_order_motion, 256}, {sim_queue_chosen_order_motion, 320}, {-1, 0}, {-1, 0}, {-599589394, -65995215, -1727834982}, {0, 0, 0}, {0, 0, 0}, {sim_queue_chosen_order_goal_object, 16}, 4812748u, 0u, 0u, 0u, 1u, 0u, {sim_queue_chosen_order_game, 0}, {sim_queue_chosen_order_kinds, 0}, {-1, 939642056}, 0u, 873, 0, 29, 0},
    {"seed 12000070", {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, 0u, {sim_queue_chosen_order_points, 0}, 0u, 0u, 257u, {-1, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 114}, {1450415744, -1328341263, -1297630825}, {sim_queue_chosen_order_defs, 676}, {sim_queue_chosen_order_players, 0}, {sim_queue_chosen_order_scripts, 0}, {-1, 0}, 42u, 26u, 1896399931u, 2u, {-1, 0}, {-1, 0}, {-1, 0}, {1705469556, -1537344832, 2075860738}, {sim_queue_chosen_order_defs, 3380}, {sim_queue_chosen_order_players, 256}, {sim_queue_chosen_order_scripts, 8}, {sim_queue_chosen_order_orders, 246}, 64u, 147u, 822363733u, 3u, 203u, 2185089721u, 893353806u, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, {-1, 0}, {sim_queue_chosen_order_orders, 114}, {12450766, 22482932, -1096128560}, 3092496888u, 3455621134u, {31447346, -1513788018, 115449652, -1779977385, 304165041, -1294573590}, {1, 239220817, 1615831637}, 8536753u, 1339958049u, 0u, {-1, 0}, 4243757436u, {-1, 0}, 5u, 118u, 2091109877u, 2796584987u, {-1, 0}, {sim_queue_chosen_order_units, 312}, {sim_queue_chosen_order_orders, 132}, {sim_queue_chosen_order_orders, 228}, {17776681, 2404953, 30537649}, 1567854386u, 3190748792u, {2094597896, -616756332, 867786963, -339546302, 1937014455, 1761541158}, {1, -543194033, -841479356}, 8406672u, 1322220611u, 0u, {-1, 0}, 2309935328u, {-1, 0}, 206u, 254u, 4257133286u, 1471055351u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1695869343, -53885940, 1296884520}, 4095278140u, 2558408595u, {-1895603595, -1963210317, -1971856651, 1409355329, -856981499, 562344048}, {1188535573, 467243599, 463255143}, 659687727u, 2827786388u, 1214164539u, {-1, 0}, 782867991u, {-1, 0}, 226u, 110u, 174479238u, 3527937645u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1556270513, -1410412971, 917421991}, 3391082058u, 1225024385u, {1810892379, 206646022, 252578910, 506513564, -481678675, 1709501922}, {-213719026, 1714199247, 1540689621}, 3153439122u, 3594137809u, 2485862625u, {-1, 0}, 2060763578u, {-1, 0}, 171u, 159u, 2399327226u, 2059588036u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1068660377, 1565305609, -846197505}, 1308546552u, 2138199384u, {-1896826572, -1558655425, -516875952, -2123074563, -294560904, 1725499159}, {-2126297782, -727431585, -778140312}, 658717649u, 1193165421u, 1697062212u, {-1, 0}, 1467227747u, {-1, 0}, 223u, 223u, 2764354885u, 2146271763u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {979320132, 1661838431, 658758684}, 3301850620u, 1833317572u, {-805125045, -1711808050, -603163127, 191009423, 2136513750, -191939497}, {1941925749, 1415678973, -958580942}, 1733534415u, 1917002250u, 3595520107u, {-1, 0}, 3607416458u, {-1, 0}, 224u, 78u, 677296825u, 506806941u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {2058456174, 749819888, -811217353}, 3120674246u, 463421658u, {-2096408040, -514987588, -751650911, 1025277186, -449777700, -508992359}, {1786667652, 1677231091, 56466480}, 2879606781u, 2311935155u, 1212122846u, {-1, 0}, 2758233900u, {-1, 0}, 77u, 38u, 1668980312u, 646006272u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-966171360, -1284564858, 1602348953}, 221000224u, 3865478420u, {-297283402, -1636677282, 1013300402, -175861717, -1749434741, -1384556193}, {1275966646, -1443219813, 168624367}, 3892709639u, 234442516u, 2808118841u, {-1, 0}, 3158722346u, {-1, 0}, 27u, 88u, 953071394u, 729450199u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {262880231, 1915362828, 211507673}, 2477329193u, 3946986415u, {717634356, 1505325412, -2060673170, -823405106, 1042002695, 1192595578}, {1448080407, -1318760879, 222503622}, 1247878955u, 1494038217u, 89738563u, {-1, 0}, 3000392795u, {-1, 0}, {sim_queue_chosen_order_units, 0}, {-1, 939528816}, 0, {sim_queue_chosen_order_defs, 0}, 3997736913u, 1u, 357811102u, 3u, 1u, 1275446665u, 1u, {4, 3}, 29346u, 1646749107u, {4, 4}, 3934u, 2081937646u, {2, 4}, 24908u, 361541191u, {4, 2}, 20089u, 3535774088u, {4, 2}, 56825u, 153920984u, {1, 1}, 44790u, 1495035470u, 4812746u, 8565281u, 4812746u, 8417809u, 4812746u, 8553616u, 4812746u, 8549889u, 4812746u, 8450721u, 4812746u, 50689u, 4812746u, 41168u, 4812746u, 8447488u, {sim_queue_chosen_order_motion, 256}, {sim_queue_chosen_order_motion, 320}, {-1, 0}, {-1, 0}, {-618763135, -951664890, 73965045}, {0, 0, 0}, {0, 0, 0}, {sim_queue_chosen_order_goal_object, 16}, 4812748u, 0u, 0u, 0u, 2u, 4u, {sim_queue_chosen_order_game, 0}, {sim_queue_chosen_order_kinds, 0}, {-1, 939642056}, 0u, 873, 0, 29, 0},
    {"seed 12000071", {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, 2573047197u, {sim_queue_chosen_order_points, 0}, 0u, 3615735851u, 257u, {sim_queue_chosen_order_motion, 0}, {-1, 0}, {-1, 0}, {1269931010, 2114839386, -1900114103}, {sim_queue_chosen_order_defs, 0}, {sim_queue_chosen_order_players, 0}, {sim_queue_chosen_order_scripts, 0}, {-1, 0}, 115u, 103u, 3238568465u, 2u, {sim_queue_chosen_order_motion, 64}, {-1, 0}, {-1, 0}, {1937487200, -1088338197, 1752289205}, {sim_queue_chosen_order_defs, 2704}, {sim_queue_chosen_order_players, 256}, {sim_queue_chosen_order_scripts, 8}, {-1, 0}, 32u, 24u, 3774973504u, 1u, 247u, 169110028u, 1843436902u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 114}, {-477752444, 5404127, 26545104}, 2329982135u, 313871116u, {-1052358106, 139676359, 1081659906, 489643230, 539498244, 2077772384}, {0, 943425313, 1395649166}, 8438417u, 3609226354u, 0u, {-1, 0}, 2405852549u, {-1, 0}, 145u, 238u, 1539291121u, 91876209u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {988624954, 548204335, 342057195}, 2008655444u, 756283981u, {420749152, -973991524, 2147196412, -2067308514, 1884691452, -703492248}, {409169494, -1063582526, -1604219741}, 2940284793u, 3748073454u, 3988833475u, {-1, 0}, 1581454223u, {-1, 0}, 86u, 20u, 1000995420u, 2561506701u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-729545117, -582892377, 1602199533}, 1020222508u, 1042040489u, {1877902445, 1393295452, -1275407809, -569009471, -990117753, -646669103}, {389918054, -256460306, -689557685}, 1927782220u, 2697307819u, 2517194947u, {-1, 0}, 524136235u, {-1, 0}, 167u, 104u, 2896363830u, 1546734068u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-722363117, 220355066, -2051382156}, 4020542766u, 4230809326u, {-1024591274, -918055899, 1134956868, -1336614429, -1585812169, 2000916601}, {-1394939585, -833402399, 1250455702}, 3620260283u, 285611588u, 2853243843u, {-1, 0}, 3863797911u, {-1, 0}, 184u, 63u, 2217759939u, 1537606007u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-358794541, -181863888, -1480626201}, 37155334u, 1388174237u, {-804265926, -1390513666, 118590894, -500266628, 1394806652, 1801344346}, {-1621233248, 206947220, 818162023}, 150659571u, 3427916209u, 462930498u, {-1, 0}, 2552333837u, {-1, 0}, 221u, 151u, 2865319182u, 4000406522u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1690392285, -1925125168, -1754342803}, 3360216060u, 2496685575u, {-1710650385, -973867787, -691265245, 266691255, -708198738, -1583481952}, {-1009291692, -308096486, 1272509610}, 4244529036u, 3606529387u, 4112347782u, {-1, 0}, 855538464u, {-1, 0}, 77u, 36u, 1695823422u, 2577628471u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {918102165, 1205514688, 766877457}, 1420425082u, 580307321u, {-1937047547, 2112953920, -1726014756, 852514878, 52895349, -36696543}, {2124305739, 853181776, 744896872}, 2183320941u, 3379313770u, 2462726234u, {-1, 0}, 1843611130u, {-1, 0}, 212u, 135u, 1472144315u, 3402322367u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1084171807, 801755695, -1542773303}, 3607025552u, 2375476054u, {1853718184, -190066180, 1544994934, 118492474, -799112639, 46328586}, {-1412227141, -861442423, 264083570}, 717439819u, 401228254u, 2783209718u, {-1, 0}, 934096363u, {-1, 0}, 131u, 99u, 1405738236u, 1654354487u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1754325127, -461331943, -390285960}, 3160589393u, 2046448261u, {1190625616, 1835441662, 1710837970, -1283075261, 878395669, -750769655}, {372064297, 2066733213, -2017777437}, 3057651632u, 1098701067u, 2447855749u, {-1, 0}, 84828862u, {-1, 0}, {sim_queue_chosen_order_units, 0}, {-1, 939528816}, 0, {sim_queue_chosen_order_defs, 0}, 3354959142u, 1u, 2315185290u, 0u, 1u, 3515688618u, 1u, {4, 3}, 9864u, 3730037958u, {1, 3}, 51545u, 307429027u, {1, 1}, 59321u, 137971323u, {4, 4}, 17375u, 2483419796u, {2, 1}, 23504u, 783863678u, {3, 1}, 41476u, 3767193987u, 4812746u, 8422001u, 4812746u, 29185u, 4812746u, 62993u, 4812746u, 8421600u, 4812746u, 59025u, 4812746u, 8398577u, 4812746u, 25728u, 4812746u, 26145u, {sim_queue_chosen_order_motion, 256}, {sim_queue_chosen_order_motion, 320}, {-1, 0}, {-1, 0}, {1718353740, 701235757, -1732826167}, {0, 0, 0}, {0, 0, 0}, {sim_queue_chosen_order_goal_object, 16}, 4812748u, 0u, 0u, 0u, 2u, 0u, {sim_queue_chosen_order_game, 0}, {sim_queue_chosen_order_kinds, 0}, {-1, 939642056}, 0u, 873, 0, 29, 2},
    {"seed 12000081", {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, 0u, {sim_queue_chosen_order_points, 0}, 7u, 0u, 257u, {sim_queue_chosen_order_motion, 0}, {sim_queue_chosen_order_orders, 228}, {sim_queue_chosen_order_orders, 114}, {-2133598943, -1786276902, -1738480476}, {sim_queue_chosen_order_defs, 2704}, {sim_queue_chosen_order_players, 0}, {sim_queue_chosen_order_scripts, 0}, {sim_queue_chosen_order_orders, 360}, 243u, 119u, 4043638726u, 2u, {sim_queue_chosen_order_motion, 64}, {-1, 0}, {-1, 0}, {-1156921144, -1604025887, 995065965}, {sim_queue_chosen_order_defs, 0}, {sim_queue_chosen_order_players, 256}, {sim_queue_chosen_order_scripts, 8}, {sim_queue_chosen_order_orders, 246}, 46u, 45u, 2433019293u, 1u, 12u, 3904310997u, 617653825u, {sim_queue_chosen_order_units, 0}, {-1, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 114}, {23407229, 457784332, 1041210736}, 2040434592u, 2771495221u, {-1828755714, -1171020754, 410414549, 1817723219, -365920726, 1532810960}, {3, 68360220, -2063214316}, 8554209u, 3706451347u, 0u, {sim_queue_chosen_order_orders, 342}, 3915469663u, {-1, 0}, 7u, 173u, 689282436u, 3457108502u, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, {-1, 0}, {sim_queue_chosen_order_orders, 228}, {2048713908, 8424358, 13296877}, 1938972822u, 3482801558u, {-2120915068, -2116298762, -1618467100, -238452082, -224630270, -2074171284}, {5, 533281594, 761432781}, 34512u, 1893414901u, 0u, {-1, 0}, 3533045767u, {-1, 0}, 1u, 167u, 39189093u, 506583435u, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 342}, {7765386, 7704871, 12701619}, 697978112u, 1735777981u, {1222643052, 1626902666, 802477630, 393927255, -902589009, -1471998868}, {1, -1432131515, 853465488}, 131232u, 3050430821u, 0u, {-1, 0}, 3059595003u, {-1, 0}, 0u, 104u, 2912341941u, 4167755045u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_queue_chosen_order_orders, 456}, {21390627, 24148476, 17498116}, 1346119809u, 1889542391u, {-480137304, 67917986, 1813232366, 1921031785, 1224496943, -2128407997}, {2, -736857632, 522437236}, 8405120u, 2090650148u, 0u, {-1, 0}, 1591681480u, {-1, 0}, 50u, 246u, 1141729336u, 3360262941u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-597645688, -561407792, 1609444665}, 3546366909u, 2579847414u, {1772860155, -512787167, -677375292, 1793589048, 890634936, 1567521560}, {-743738914, 260902358, 1757725549}, 3851058201u, 3945278141u, 562056642u, {-1, 0}, 792404510u, {-1, 0}, 226u, 108u, 2848720402u, 147062837u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1868665132, -170078538, -313708845}, 1517959576u, 3027226812u, {-2122938496, 1632847651, 1062427896, -851270306, -1530127126, -847730942}, {-360058354, 1304646954, -878258759}, 858675985u, 4056736215u, 3543192236u, {-1, 0}, 3854824926u, {-1, 0}, 34u, 59u, 481377042u, 1103083931u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1729943933, 2052320228, -490576365}, 1846178675u, 753167201u, {-1869910267, 1344112560, -40562843, -750146951, 651810362, -1613914475}, {-1342555174, -123667238, 4335527}, 3530185340u, 3180809006u, 3399912375u, {-1, 0}, 1641852351u, {-1, 0}, 202u, 32u, 512223590u, 2529185491u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {2086029982, 364893084, 373861178}, 1725087501u, 391378196u, {1473870956, 1926023302, -1873555352, -1584788057, -403887432, 368801605}, {426685260, 804113711, 1598334827}, 3198023007u, 116702660u, 3099777314u, {-1, 0}, 2671506161u, {-1, 0}, 35u, 73u, 764960936u, 270761390u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1924739387, -950610486, -1608713059}, 3462866970u, 1206634664u, {-517722825, -186838602, -1953193309, -405183197, -1529777347, -597402970}, {-1322871042, 483755842, 730839772}, 1180615286u, 1545200318u, 1770799545u, {-1, 0}, 3604561380u, {-1, 0}, {sim_queue_chosen_order_units, 0}, {-1, 939528816}, 3, {sim_queue_chosen_order_defs, 0}, 2202080081u, 1u, 3607832897u, 1u, 1u, 1881211377u, 1u, {3, 4}, 31523u, 1409168958u, {4, 4}, 37155u, 3711308232u, {4, 3}, 45966u, 1095693802u, {2, 2}, 14048u, 634654885u, {4, 3}, 8374u, 2433819245u, {3, 3}, 33554u, 3431370799u, 4812746u, 58448u, 4812746u, 42624u, 4812746u, 8422033u, 4812746u, 167984u, 4812746u, 8434400u, 4812746u, 38417u, 4812746u, 188944u, 4812746u, 50384u, {sim_queue_chosen_order_motion, 256}, {sim_queue_chosen_order_motion, 320}, {-1, 0}, {-1, 0}, {-1033617910, -250689576, 391100258}, {0, 0, 0}, {0, 0, 0}, {sim_queue_chosen_order_goal_object, 16}, 4812748u, 0u, 0u, 0u, 7u, 2u, {sim_queue_chosen_order_game, 0}, {sim_queue_chosen_order_kinds, 0}, {-1, 939642056}, 1u, 873, 192, 31, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SimQueueChosenOrderChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SimQueueChosenOrderChange sim_queue_chosen_order_changes[] = {
    {sim_queue_chosen_order_orders, 456, 0x14},
    {sim_queue_chosen_order_orders, 457, 0x28},
    {sim_queue_chosen_order_orders, 458, 0x5f},
    {sim_queue_chosen_order_orders, 460, 0x02},
    {sim_queue_chosen_order_orders, 461, 0x00},
    {sim_queue_chosen_order_orders, 462, 0x00},
    {sim_queue_chosen_order_orders, 463, 0x00},
    {sim_queue_chosen_order_orders, 464, 0x00},
    {sim_queue_chosen_order_orders, 465, 0x00},
    {sim_queue_chosen_order_orders, 466, 0xff},
    {sim_queue_chosen_order_orders, 467, 0xff},
    {sim_queue_chosen_order_orders, 468, 0xff},
    {sim_queue_chosen_order_orders, 469, 0xff},
    {sim_queue_chosen_order_orders, 474, 0xf4},
    {sim_queue_chosen_order_orders, 475, 0x31},
    {sim_queue_chosen_order_orders, 476, 0x5f},
    {sim_queue_chosen_order_orders, 486, 0xc8},
    {sim_queue_chosen_order_orders, 487, 0x14},
    {sim_queue_chosen_order_orders, 489, 0x38},
    {sim_queue_chosen_order_orders, 490, 0x00},
    {sim_queue_chosen_order_orders, 491, 0x00},
    {sim_queue_chosen_order_orders, 492, 0x00},
    {sim_queue_chosen_order_orders, 493, 0x00},
    {sim_queue_chosen_order_orders, 494, 0x00},
    {sim_queue_chosen_order_orders, 495, 0x00},
    {sim_queue_chosen_order_orders, 496, 0x00},
    {sim_queue_chosen_order_orders, 497, 0x00},
    {sim_queue_chosen_order_orders, 498, 0x00},
    {sim_queue_chosen_order_orders, 499, 0x00},
    {sim_queue_chosen_order_orders, 500, 0x00},
    {sim_queue_chosen_order_orders, 501, 0x00},
    {sim_queue_chosen_order_orders, 502, 0x00},
    {sim_queue_chosen_order_orders, 503, 0x00},
    {sim_queue_chosen_order_orders, 504, 0x00},
    {sim_queue_chosen_order_orders, 505, 0x00},
    {sim_queue_chosen_order_orders, 506, 0x00},
    {sim_queue_chosen_order_orders, 507, 0x00},
    {sim_queue_chosen_order_orders, 508, 0x00},
    {sim_queue_chosen_order_orders, 509, 0x00},
    {sim_queue_chosen_order_orders, 510, 0x00},
    {sim_queue_chosen_order_orders, 511, 0x00},
    {sim_queue_chosen_order_orders, 512, 0x00},
    {sim_queue_chosen_order_orders, 513, 0x00},
    {sim_queue_chosen_order_orders, 514, 0x00},
    {sim_queue_chosen_order_orders, 515, 0x00},
    {sim_queue_chosen_order_orders, 516, 0x00},
    {sim_queue_chosen_order_orders, 517, 0x00},
    {sim_queue_chosen_order_orders, 518, 0x00},
    {sim_queue_chosen_order_orders, 519, 0x00},
    {sim_queue_chosen_order_orders, 520, 0x00},
    {sim_queue_chosen_order_orders, 521, 0x00},
    {sim_queue_chosen_order_orders, 522, 0x00},
    {sim_queue_chosen_order_orders, 523, 0x00},
    {sim_queue_chosen_order_orders, 524, 0x00},
    {sim_queue_chosen_order_orders, 525, 0x00},
    {sim_queue_chosen_order_orders, 526, 0x00},
    {sim_queue_chosen_order_orders, 527, 0x00},
    {sim_queue_chosen_order_orders, 528, 0x00},
    {sim_queue_chosen_order_orders, 529, 0x00},
    {sim_queue_chosen_order_orders, 530, 0x00},
    {sim_queue_chosen_order_orders, 531, 0x00},
    {sim_queue_chosen_order_orders, 532, 0x00},
    {sim_queue_chosen_order_orders, 533, 0x00},
    {sim_queue_chosen_order_orders, 534, 0x00},
    {sim_queue_chosen_order_orders, 535, 0x00},
    {sim_queue_chosen_order_orders, 536, 0x00},
    {sim_queue_chosen_order_orders, 537, 0x00},
    {sim_queue_chosen_order_orders, 538, 0x00},
    {sim_queue_chosen_order_orders, 539, 0x00},
    {sim_queue_chosen_order_orders, 540, 0x00},
    {sim_queue_chosen_order_orders, 541, 0x00},
    {sim_queue_chosen_order_orders, 542, 0x00},
    {sim_queue_chosen_order_orders, 543, 0x00},
    {sim_queue_chosen_order_orders, 544, 0x00},
    {sim_queue_chosen_order_orders, 545, 0x00},
    {sim_queue_chosen_order_orders, 546, 0x50},
    {sim_queue_chosen_order_orders, 547, 0x12},
    {sim_queue_chosen_order_orders, 548, 0x82},
    {sim_queue_chosen_order_orders, 549, 0x00},
    {sim_queue_chosen_order_orders, 550, 0xf6},
    {sim_queue_chosen_order_orders, 551, 0x7f},
    {sim_queue_chosen_order_orders, 552, 0xda},
    {sim_queue_chosen_order_orders, 553, 0xda},
    {sim_queue_chosen_order_orders, 554, 0x00},
    {sim_queue_chosen_order_orders, 555, 0x00},
    {sim_queue_chosen_order_orders, 556, 0x00},
    {sim_queue_chosen_order_orders, 557, 0x00},
    {sim_queue_chosen_order_orders, 562, 0x00},
    {sim_queue_chosen_order_orders, 563, 0x00},
    {sim_queue_chosen_order_orders, 564, 0x00},
    {sim_queue_chosen_order_orders, 565, 0x00},
    {sim_queue_chosen_order_orders, 342, 0x14},
    {sim_queue_chosen_order_orders, 343, 0x28},
    {sim_queue_chosen_order_orders, 344, 0x5f},
    {sim_queue_chosen_order_orders, 346, 0x02},
    {sim_queue_chosen_order_orders, 347, 0x00},
    {sim_queue_chosen_order_orders, 348, 0x00},
    {sim_queue_chosen_order_orders, 349, 0x00},
    {sim_queue_chosen_order_orders, 350, 0x00},
    {sim_queue_chosen_order_orders, 351, 0x00},
    {sim_queue_chosen_order_orders, 352, 0xff},
    {sim_queue_chosen_order_orders, 353, 0xff},
    {sim_queue_chosen_order_orders, 354, 0xff},
    {sim_queue_chosen_order_orders, 355, 0xff},
    {sim_queue_chosen_order_orders, 360, 0xf4},
    {sim_queue_chosen_order_orders, 361, 0x31},
    {sim_queue_chosen_order_orders, 362, 0x5f},
    {sim_queue_chosen_order_orders, 372, 0x56},
    {sim_queue_chosen_order_orders, 373, 0x14},
    {sim_queue_chosen_order_orders, 375, 0x38},
    {sim_queue_chosen_order_orders, 376, 0x00},
    {sim_queue_chosen_order_orders, 377, 0x00},
    {sim_queue_chosen_order_orders, 378, 0x00},
    {sim_queue_chosen_order_orders, 379, 0x00},
    {sim_queue_chosen_order_orders, 380, 0x00},
    {sim_queue_chosen_order_orders, 381, 0x00},
    {sim_queue_chosen_order_orders, 382, 0x00},
    {sim_queue_chosen_order_orders, 383, 0x00},
    {sim_queue_chosen_order_orders, 384, 0x00},
    {sim_queue_chosen_order_orders, 385, 0x00},
    {sim_queue_chosen_order_orders, 386, 0x00},
    {sim_queue_chosen_order_orders, 387, 0x00},
    {sim_queue_chosen_order_orders, 388, 0x00},
    {sim_queue_chosen_order_orders, 389, 0x00},
    {sim_queue_chosen_order_orders, 390, 0x00},
    {sim_queue_chosen_order_orders, 391, 0x00},
    {sim_queue_chosen_order_orders, 392, 0x00},
    {sim_queue_chosen_order_orders, 393, 0x00},
    {sim_queue_chosen_order_orders, 394, 0x00},
    {sim_queue_chosen_order_orders, 395, 0x00},
    {sim_queue_chosen_order_orders, 396, 0x00},
    {sim_queue_chosen_order_orders, 397, 0x00},
    {sim_queue_chosen_order_orders, 398, 0x00},
    {sim_queue_chosen_order_orders, 399, 0x00},
    {sim_queue_chosen_order_orders, 400, 0x00},
    {sim_queue_chosen_order_orders, 401, 0x00},
    {sim_queue_chosen_order_orders, 402, 0x00},
    {sim_queue_chosen_order_orders, 403, 0x00},
    {sim_queue_chosen_order_orders, 404, 0x00},
    {sim_queue_chosen_order_orders, 405, 0x00},
    {sim_queue_chosen_order_orders, 406, 0x00},
    {sim_queue_chosen_order_orders, 407, 0x00},
    {sim_queue_chosen_order_orders, 408, 0x00},
    {sim_queue_chosen_order_orders, 409, 0x00},
    {sim_queue_chosen_order_orders, 410, 0x00},
    {sim_queue_chosen_order_orders, 411, 0x00},
    {sim_queue_chosen_order_orders, 412, 0x00},
    {sim_queue_chosen_order_orders, 413, 0x00},
    {sim_queue_chosen_order_orders, 414, 0x00},
    {sim_queue_chosen_order_orders, 415, 0x00},
    {sim_queue_chosen_order_orders, 416, 0x00},
    {sim_queue_chosen_order_orders, 417, 0x00},
    {sim_queue_chosen_order_orders, 418, 0x00},
    {sim_queue_chosen_order_orders, 419, 0x00},
    {sim_queue_chosen_order_orders, 420, 0x00},
    {sim_queue_chosen_order_orders, 421, 0x00},
    {sim_queue_chosen_order_orders, 422, 0x00},
    {sim_queue_chosen_order_orders, 423, 0x00},
    {sim_queue_chosen_order_orders, 424, 0x01},
    {sim_queue_chosen_order_orders, 425, 0x00},
    {sim_queue_chosen_order_orders, 426, 0x00},
    {sim_queue_chosen_order_orders, 427, 0x00},
    {sim_queue_chosen_order_orders, 428, 0x00},
    {sim_queue_chosen_order_orders, 429, 0x00},
    {sim_queue_chosen_order_orders, 430, 0x00},
    {sim_queue_chosen_order_orders, 431, 0x00},
    {sim_queue_chosen_order_orders, 432, 0xe0},
    {sim_queue_chosen_order_orders, 433, 0xa2},
    {sim_queue_chosen_order_orders, 434, 0x80},
    {sim_queue_chosen_order_orders, 435, 0x00},
    {sim_queue_chosen_order_orders, 436, 0x58},
    {sim_queue_chosen_order_orders, 437, 0x44},
    {sim_queue_chosen_order_orders, 438, 0xba},
    {sim_queue_chosen_order_orders, 439, 0x1e},
    {sim_queue_chosen_order_orders, 440, 0x00},
    {sim_queue_chosen_order_orders, 441, 0x00},
    {sim_queue_chosen_order_orders, 442, 0x00},
    {sim_queue_chosen_order_orders, 443, 0x00},
    {sim_queue_chosen_order_orders, 448, 0x00},
    {sim_queue_chosen_order_orders, 449, 0x00},
    {sim_queue_chosen_order_orders, 450, 0x00},
    {sim_queue_chosen_order_orders, 451, 0x00},
    {sim_queue_chosen_order_units, 276, 0xb5},
    {sim_queue_chosen_order_orders, 444, 0x1e},
    {sim_queue_chosen_order_orders, 445, 0x16},
    {sim_queue_chosen_order_orders, 447, 0x38},
    {sim_queue_chosen_order_orders, 684, 0x14},
    {sim_queue_chosen_order_orders, 685, 0x28},
    {sim_queue_chosen_order_orders, 686, 0x5f},
    {sim_queue_chosen_order_orders, 688, 0x03},
    {sim_queue_chosen_order_orders, 689, 0x00},
    {sim_queue_chosen_order_orders, 690, 0x00},
    {sim_queue_chosen_order_orders, 691, 0x00},
    {sim_queue_chosen_order_orders, 692, 0x00},
    {sim_queue_chosen_order_orders, 693, 0x00},
    {sim_queue_chosen_order_orders, 694, 0xff},
    {sim_queue_chosen_order_orders, 695, 0xff},
    {sim_queue_chosen_order_orders, 696, 0xff},
    {sim_queue_chosen_order_orders, 697, 0xff},
    {sim_queue_chosen_order_orders, 699, 0x10},
    {sim_queue_chosen_order_orders, 701, 0x38},
    {sim_queue_chosen_order_orders, 702, 0xf4},
    {sim_queue_chosen_order_orders, 703, 0x31},
    {sim_queue_chosen_order_orders, 704, 0x5f},
    {sim_queue_chosen_order_orders, 714, 0xac},
    {sim_queue_chosen_order_orders, 715, 0x15},
    {sim_queue_chosen_order_orders, 717, 0x38},
    {sim_queue_chosen_order_orders, 718, 0x50},
    {sim_queue_chosen_order_orders, 719, 0x8a},
    {sim_queue_chosen_order_orders, 720, 0xb6},
    {sim_queue_chosen_order_orders, 721, 0x8c},
    {sim_queue_chosen_order_orders, 722, 0x6e},
    {sim_queue_chosen_order_orders, 723, 0x31},
    {sim_queue_chosen_order_orders, 724, 0x68},
    {sim_queue_chosen_order_orders, 725, 0xe2},
    {sim_queue_chosen_order_orders, 726, 0xcc},
    {sim_queue_chosen_order_orders, 727, 0xea},
    {sim_queue_chosen_order_orders, 728, 0xf5},
    {sim_queue_chosen_order_orders, 729, 0x6c},
    {sim_queue_chosen_order_orders, 730, 0x00},
    {sim_queue_chosen_order_orders, 731, 0x00},
    {sim_queue_chosen_order_orders, 732, 0x00},
    {sim_queue_chosen_order_orders, 733, 0x00},
    {sim_queue_chosen_order_orders, 734, 0x00},
    {sim_queue_chosen_order_orders, 735, 0x00},
    {sim_queue_chosen_order_orders, 736, 0x00},
    {sim_queue_chosen_order_orders, 737, 0x00},
    {sim_queue_chosen_order_orders, 738, 0x00},
    {sim_queue_chosen_order_orders, 739, 0x00},
    {sim_queue_chosen_order_orders, 740, 0x00},
    {sim_queue_chosen_order_orders, 741, 0x00},
    {sim_queue_chosen_order_orders, 742, 0x00},
    {sim_queue_chosen_order_orders, 743, 0x00},
    {sim_queue_chosen_order_orders, 744, 0x00},
    {sim_queue_chosen_order_orders, 745, 0x00},
    {sim_queue_chosen_order_orders, 746, 0x00},
    {sim_queue_chosen_order_orders, 747, 0x00},
    {sim_queue_chosen_order_orders, 748, 0x00},
    {sim_queue_chosen_order_orders, 749, 0x00},
    {sim_queue_chosen_order_orders, 750, 0x00},
    {sim_queue_chosen_order_orders, 751, 0x00},
    {sim_queue_chosen_order_orders, 752, 0x00},
    {sim_queue_chosen_order_orders, 753, 0x00},
    {sim_queue_chosen_order_orders, 754, 0x00},
    {sim_queue_chosen_order_orders, 755, 0x00},
    {sim_queue_chosen_order_orders, 756, 0x00},
    {sim_queue_chosen_order_orders, 757, 0x00},
    {sim_queue_chosen_order_orders, 758, 0x00},
    {sim_queue_chosen_order_orders, 759, 0x00},
    {sim_queue_chosen_order_orders, 760, 0x00},
    {sim_queue_chosen_order_orders, 761, 0x00},
    {sim_queue_chosen_order_orders, 762, 0x00},
    {sim_queue_chosen_order_orders, 763, 0x00},
    {sim_queue_chosen_order_orders, 764, 0x00},
    {sim_queue_chosen_order_orders, 765, 0x00},
    {sim_queue_chosen_order_orders, 766, 0x00},
    {sim_queue_chosen_order_orders, 767, 0x00},
    {sim_queue_chosen_order_orders, 768, 0x00},
    {sim_queue_chosen_order_orders, 769, 0x00},
    {sim_queue_chosen_order_orders, 770, 0x00},
    {sim_queue_chosen_order_orders, 771, 0x00},
    {sim_queue_chosen_order_orders, 772, 0x00},
    {sim_queue_chosen_order_orders, 773, 0x00},
    {sim_queue_chosen_order_orders, 774, 0x01},
    {sim_queue_chosen_order_orders, 775, 0xa0},
    {sim_queue_chosen_order_orders, 776, 0x80},
    {sim_queue_chosen_order_orders, 777, 0x00},
    {sim_queue_chosen_order_orders, 778, 0x58},
    {sim_queue_chosen_order_orders, 779, 0x17},
    {sim_queue_chosen_order_orders, 780, 0xe2},
    {sim_queue_chosen_order_orders, 781, 0xdf},
    {sim_queue_chosen_order_orders, 782, 0x00},
    {sim_queue_chosen_order_orders, 783, 0x00},
    {sim_queue_chosen_order_orders, 784, 0x00},
    {sim_queue_chosen_order_orders, 785, 0x00},
    {sim_queue_chosen_order_orders, 790, 0x00},
    {sim_queue_chosen_order_orders, 791, 0x00},
    {sim_queue_chosen_order_orders, 792, 0x00},
    {sim_queue_chosen_order_orders, 793, 0x00},
    {sim_queue_chosen_order_orders, 798, 0x14},
    {sim_queue_chosen_order_orders, 799, 0x28},
    {sim_queue_chosen_order_orders, 800, 0x5f},
    {sim_queue_chosen_order_orders, 802, 0x03},
    {sim_queue_chosen_order_orders, 803, 0x00},
    {sim_queue_chosen_order_orders, 804, 0x00},
    {sim_queue_chosen_order_orders, 805, 0x00},
    {sim_queue_chosen_order_orders, 806, 0x00},
    {sim_queue_chosen_order_orders, 807, 0x00},
    {sim_queue_chosen_order_orders, 808, 0xff},
    {sim_queue_chosen_order_orders, 809, 0xff},
    {sim_queue_chosen_order_orders, 810, 0xff},
    {sim_queue_chosen_order_orders, 811, 0xff},
    {sim_queue_chosen_order_orders, 813, 0x10},
    {sim_queue_chosen_order_orders, 815, 0x38},
    {sim_queue_chosen_order_orders, 816, 0xf4},
    {sim_queue_chosen_order_orders, 817, 0x31},
    {sim_queue_chosen_order_orders, 818, 0x5f},
    {sim_queue_chosen_order_orders, 828, 0x1e},
    {sim_queue_chosen_order_orders, 829, 0x16},
    {sim_queue_chosen_order_orders, 831, 0x38},
    {sim_queue_chosen_order_orders, 832, 0x00},
    {sim_queue_chosen_order_orders, 833, 0x00},
    {sim_queue_chosen_order_orders, 834, 0x00},
    {sim_queue_chosen_order_orders, 835, 0x00},
    {sim_queue_chosen_order_orders, 836, 0x00},
    {sim_queue_chosen_order_orders, 837, 0x00},
    {sim_queue_chosen_order_orders, 838, 0x00},
    {sim_queue_chosen_order_orders, 839, 0x00},
    {sim_queue_chosen_order_orders, 840, 0x00},
    {sim_queue_chosen_order_orders, 841, 0x00},
    {sim_queue_chosen_order_orders, 842, 0x00},
    {sim_queue_chosen_order_orders, 843, 0x00},
    {sim_queue_chosen_order_orders, 844, 0xb6},
    {sim_queue_chosen_order_orders, 845, 0x8c},
    {sim_queue_chosen_order_orders, 846, 0xf5},
    {sim_queue_chosen_order_orders, 847, 0x6c},
    {sim_queue_chosen_order_orders, 848, 0x00},
    {sim_queue_chosen_order_orders, 849, 0x00},
    {sim_queue_chosen_order_orders, 850, 0x00},
    {sim_queue_chosen_order_orders, 851, 0x00},
    {sim_queue_chosen_order_orders, 852, 0x00},
    {sim_queue_chosen_order_orders, 853, 0x00},
    {sim_queue_chosen_order_orders, 854, 0x00},
    {sim_queue_chosen_order_orders, 855, 0x00},
    {sim_queue_chosen_order_orders, 856, 0x00},
    {sim_queue_chosen_order_orders, 857, 0x00},
    {sim_queue_chosen_order_orders, 858, 0x00},
    {sim_queue_chosen_order_orders, 859, 0x00},
    {sim_queue_chosen_order_orders, 860, 0x00},
    {sim_queue_chosen_order_orders, 861, 0x00},
    {sim_queue_chosen_order_orders, 862, 0x00},
    {sim_queue_chosen_order_orders, 863, 0x00},
    {sim_queue_chosen_order_orders, 864, 0x00},
    {sim_queue_chosen_order_orders, 865, 0x00},
    {sim_queue_chosen_order_orders, 866, 0x00},
    {sim_queue_chosen_order_orders, 867, 0x00},
    {sim_queue_chosen_order_orders, 868, 0x00},
    {sim_queue_chosen_order_orders, 869, 0x00},
    {sim_queue_chosen_order_orders, 870, 0x00},
    {sim_queue_chosen_order_orders, 871, 0x00},
    {sim_queue_chosen_order_orders, 872, 0x00},
    {sim_queue_chosen_order_orders, 873, 0x00},
    {sim_queue_chosen_order_orders, 874, 0x00},
    {sim_queue_chosen_order_orders, 875, 0x00},
    {sim_queue_chosen_order_orders, 876, 0x00},
    {sim_queue_chosen_order_orders, 877, 0x00},
    {sim_queue_chosen_order_orders, 878, 0x00},
    {sim_queue_chosen_order_orders, 879, 0x00},
    {sim_queue_chosen_order_orders, 880, 0x01},
    {sim_queue_chosen_order_orders, 881, 0x00},
    {sim_queue_chosen_order_orders, 882, 0x00},
    {sim_queue_chosen_order_orders, 883, 0x00},
    {sim_queue_chosen_order_orders, 884, 0x19},
    {sim_queue_chosen_order_orders, 885, 0x54},
    {sim_queue_chosen_order_orders, 886, 0x00},
    {sim_queue_chosen_order_orders, 887, 0x00},
    {sim_queue_chosen_order_orders, 888, 0x01},
    {sim_queue_chosen_order_orders, 889, 0xa0},
    {sim_queue_chosen_order_orders, 890, 0x80},
    {sim_queue_chosen_order_orders, 891, 0x00},
    {sim_queue_chosen_order_orders, 892, 0x58},
    {sim_queue_chosen_order_orders, 893, 0x17},
    {sim_queue_chosen_order_orders, 894, 0xe2},
    {sim_queue_chosen_order_orders, 895, 0xdf},
    {sim_queue_chosen_order_orders, 896, 0x00},
    {sim_queue_chosen_order_orders, 897, 0x00},
    {sim_queue_chosen_order_orders, 898, 0x00},
    {sim_queue_chosen_order_orders, 899, 0x00},
    {sim_queue_chosen_order_orders, 900, 0xac},
    {sim_queue_chosen_order_orders, 901, 0x15},
    {sim_queue_chosen_order_orders, 903, 0x38},
    {sim_queue_chosen_order_orders, 904, 0x00},
    {sim_queue_chosen_order_orders, 905, 0x00},
    {sim_queue_chosen_order_orders, 906, 0x00},
    {sim_queue_chosen_order_orders, 907, 0x00},
    {sim_queue_chosen_order_units, 96, 0x3a},
    {sim_queue_chosen_order_units, 97, 0x15},
    {sim_queue_chosen_order_units, 276, 0x43},
    {sim_queue_chosen_order_units, 508, 0x4c},
    {sim_queue_chosen_order_units, 509, 0x15},
    {sim_queue_chosen_order_units, 511, 0x38},
    {sim_queue_chosen_order_orders, 119, 0x00},
    {sim_queue_chosen_order_orders, 120, 0x00},
    {sim_queue_chosen_order_orders, 121, 0x00},
    {sim_queue_chosen_order_orders, 122, 0x00},
    {sim_queue_chosen_order_orders, 123, 0x00},
    {sim_queue_chosen_order_orders, 456, 0x14},
    {sim_queue_chosen_order_orders, 457, 0x28},
    {sim_queue_chosen_order_orders, 458, 0x5f},
    {sim_queue_chosen_order_orders, 460, 0x04},
    {sim_queue_chosen_order_orders, 461, 0x00},
    {sim_queue_chosen_order_orders, 462, 0x00},
    {sim_queue_chosen_order_orders, 463, 0x00},
    {sim_queue_chosen_order_orders, 464, 0x00},
    {sim_queue_chosen_order_orders, 465, 0x00},
    {sim_queue_chosen_order_orders, 466, 0xff},
    {sim_queue_chosen_order_orders, 467, 0xff},
    {sim_queue_chosen_order_orders, 468, 0xff},
    {sim_queue_chosen_order_orders, 469, 0xff},
    {sim_queue_chosen_order_orders, 471, 0x10},
    {sim_queue_chosen_order_orders, 473, 0x38},
    {sim_queue_chosen_order_orders, 474, 0xf4},
    {sim_queue_chosen_order_orders, 475, 0x31},
    {sim_queue_chosen_order_orders, 476, 0x5f},
    {sim_queue_chosen_order_orders, 486, 0xc8},
    {sim_queue_chosen_order_orders, 487, 0x14},
    {sim_queue_chosen_order_orders, 489, 0x38},
    {sim_queue_chosen_order_orders, 490, 0x23},
    {sim_queue_chosen_order_orders, 491, 0x97},
    {sim_queue_chosen_order_orders, 492, 0x76},
    {sim_queue_chosen_order_orders, 493, 0x8a},
    {sim_queue_chosen_order_orders, 494, 0x2a},
    {sim_queue_chosen_order_orders, 495, 0xb6},
    {sim_queue_chosen_order_orders, 496, 0xc9},
    {sim_queue_chosen_order_orders, 497, 0x4a},
    {sim_queue_chosen_order_orders, 498, 0xac},
    {sim_queue_chosen_order_orders, 499, 0xcd},
    {sim_queue_chosen_order_orders, 500, 0x95},
    {sim_queue_chosen_order_orders, 501, 0xfd},
    {sim_queue_chosen_order_orders, 502, 0x00},
    {sim_queue_chosen_order_orders, 503, 0x00},
    {sim_queue_chosen_order_orders, 504, 0x00},
    {sim_queue_chosen_order_orders, 505, 0x00},
    {sim_queue_chosen_order_orders, 506, 0x00},
    {sim_queue_chosen_order_orders, 507, 0x00},
    {sim_queue_chosen_order_orders, 508, 0x00},
    {sim_queue_chosen_order_orders, 509, 0x00},
    {sim_queue_chosen_order_orders, 510, 0x00},
    {sim_queue_chosen_order_orders, 511, 0x00},
    {sim_queue_chosen_order_orders, 512, 0x00},
    {sim_queue_chosen_order_orders, 513, 0x00},
    {sim_queue_chosen_order_orders, 514, 0x00},
    {sim_queue_chosen_order_orders, 515, 0x00},
    {sim_queue_chosen_order_orders, 516, 0x00},
    {sim_queue_chosen_order_orders, 517, 0x00},
    {sim_queue_chosen_order_orders, 518, 0x00},
    {sim_queue_chosen_order_orders, 519, 0x00},
    {sim_queue_chosen_order_orders, 520, 0x00},
    {sim_queue_chosen_order_orders, 521, 0x00},
    {sim_queue_chosen_order_orders, 522, 0x00},
    {sim_queue_chosen_order_orders, 523, 0x00},
    {sim_queue_chosen_order_orders, 524, 0x00},
    {sim_queue_chosen_order_orders, 525, 0x00},
    {sim_queue_chosen_order_orders, 526, 0x00},
    {sim_queue_chosen_order_orders, 527, 0x00},
    {sim_queue_chosen_order_orders, 528, 0x00},
    {sim_queue_chosen_order_orders, 529, 0x00},
    {sim_queue_chosen_order_orders, 530, 0x00},
    {sim_queue_chosen_order_orders, 531, 0x00},
    {sim_queue_chosen_order_orders, 532, 0x00},
    {sim_queue_chosen_order_orders, 533, 0x00},
    {sim_queue_chosen_order_orders, 534, 0x00},
    {sim_queue_chosen_order_orders, 535, 0x00},
    {sim_queue_chosen_order_orders, 536, 0x00},
    {sim_queue_chosen_order_orders, 537, 0x00},
    {sim_queue_chosen_order_orders, 538, 0x00},
    {sim_queue_chosen_order_orders, 539, 0x00},
    {sim_queue_chosen_order_orders, 540, 0x00},
    {sim_queue_chosen_order_orders, 541, 0x00},
    {sim_queue_chosen_order_orders, 542, 0x00},
    {sim_queue_chosen_order_orders, 543, 0x00},
    {sim_queue_chosen_order_orders, 544, 0x00},
    {sim_queue_chosen_order_orders, 545, 0x00},
    {sim_queue_chosen_order_orders, 546, 0x81},
    {sim_queue_chosen_order_orders, 547, 0xe4},
    {sim_queue_chosen_order_orders, 548, 0x80},
    {sim_queue_chosen_order_orders, 549, 0x00},
    {sim_queue_chosen_order_orders, 550, 0x71},
    {sim_queue_chosen_order_orders, 551, 0x42},
    {sim_queue_chosen_order_orders, 552, 0x22},
    {sim_queue_chosen_order_orders, 553, 0xf3},
    {sim_queue_chosen_order_orders, 554, 0x00},
    {sim_queue_chosen_order_orders, 555, 0x00},
    {sim_queue_chosen_order_orders, 556, 0x00},
    {sim_queue_chosen_order_orders, 557, 0x00},
    {sim_queue_chosen_order_orders, 558, 0x72},
    {sim_queue_chosen_order_orders, 559, 0x13},
    {sim_queue_chosen_order_orders, 561, 0x38},
    {sim_queue_chosen_order_orders, 562, 0x00},
    {sim_queue_chosen_order_orders, 563, 0x00},
    {sim_queue_chosen_order_orders, 564, 0x00},
    {sim_queue_chosen_order_orders, 565, 0x00},
    {sim_queue_chosen_order_orders, 570, 0x14},
    {sim_queue_chosen_order_orders, 571, 0x28},
    {sim_queue_chosen_order_orders, 572, 0x5f},
    {sim_queue_chosen_order_orders, 574, 0x01},
    {sim_queue_chosen_order_orders, 575, 0x00},
    {sim_queue_chosen_order_orders, 576, 0x00},
    {sim_queue_chosen_order_orders, 577, 0x00},
    {sim_queue_chosen_order_orders, 578, 0x00},
    {sim_queue_chosen_order_orders, 579, 0x00},
    {sim_queue_chosen_order_orders, 580, 0xff},
    {sim_queue_chosen_order_orders, 581, 0xff},
    {sim_queue_chosen_order_orders, 582, 0xff},
    {sim_queue_chosen_order_orders, 583, 0xff},
    {sim_queue_chosen_order_orders, 585, 0x10},
    {sim_queue_chosen_order_orders, 587, 0x38},
    {sim_queue_chosen_order_orders, 588, 0xf4},
    {sim_queue_chosen_order_orders, 589, 0x31},
    {sim_queue_chosen_order_orders, 590, 0x5f},
    {sim_queue_chosen_order_orders, 592, 0x38},
    {sim_queue_chosen_order_orders, 593, 0x11},
    {sim_queue_chosen_order_orders, 595, 0x38},
    {sim_queue_chosen_order_orders, 600, 0x3a},
    {sim_queue_chosen_order_orders, 601, 0x15},
    {sim_queue_chosen_order_orders, 603, 0x38},
    {sim_queue_chosen_order_orders, 604, 0x00},
    {sim_queue_chosen_order_orders, 605, 0x00},
    {sim_queue_chosen_order_orders, 606, 0x00},
    {sim_queue_chosen_order_orders, 607, 0x00},
    {sim_queue_chosen_order_orders, 608, 0x00},
    {sim_queue_chosen_order_orders, 609, 0x00},
    {sim_queue_chosen_order_orders, 610, 0x00},
    {sim_queue_chosen_order_orders, 611, 0x00},
    {sim_queue_chosen_order_orders, 612, 0x00},
    {sim_queue_chosen_order_orders, 613, 0x00},
    {sim_queue_chosen_order_orders, 614, 0x00},
    {sim_queue_chosen_order_orders, 615, 0x00},
    {sim_queue_chosen_order_orders, 616, 0x76},
    {sim_queue_chosen_order_orders, 617, 0x8a},
    {sim_queue_chosen_order_orders, 618, 0x95},
    {sim_queue_chosen_order_orders, 619, 0xfd},
    {sim_queue_chosen_order_orders, 620, 0x00},
    {sim_queue_chosen_order_orders, 621, 0x00},
    {sim_queue_chosen_order_orders, 622, 0x00},
    {sim_queue_chosen_order_orders, 623, 0x00},
    {sim_queue_chosen_order_orders, 624, 0x00},
    {sim_queue_chosen_order_orders, 625, 0x00},
    {sim_queue_chosen_order_orders, 626, 0x00},
    {sim_queue_chosen_order_orders, 627, 0x00},
    {sim_queue_chosen_order_orders, 628, 0x00},
    {sim_queue_chosen_order_orders, 629, 0x00},
    {sim_queue_chosen_order_orders, 630, 0x00},
    {sim_queue_chosen_order_orders, 631, 0x00},
    {sim_queue_chosen_order_orders, 632, 0x00},
    {sim_queue_chosen_order_orders, 633, 0x00},
    {sim_queue_chosen_order_orders, 634, 0x00},
    {sim_queue_chosen_order_orders, 635, 0x00},
    {sim_queue_chosen_order_orders, 636, 0x00},
    {sim_queue_chosen_order_orders, 637, 0x00},
    {sim_queue_chosen_order_orders, 638, 0x00},
    {sim_queue_chosen_order_orders, 639, 0x00},
    {sim_queue_chosen_order_orders, 640, 0x00},
    {sim_queue_chosen_order_orders, 641, 0x00},
    {sim_queue_chosen_order_orders, 642, 0x00},
    {sim_queue_chosen_order_orders, 643, 0x00},
    {sim_queue_chosen_order_orders, 644, 0x00},
    {sim_queue_chosen_order_orders, 645, 0x00},
    {sim_queue_chosen_order_orders, 646, 0x00},
    {sim_queue_chosen_order_orders, 647, 0x00},
    {sim_queue_chosen_order_orders, 648, 0x00},
    {sim_queue_chosen_order_orders, 649, 0x00},
    {sim_queue_chosen_order_orders, 650, 0x00},
    {sim_queue_chosen_order_orders, 651, 0x00},
    {sim_queue_chosen_order_orders, 652, 0x01},
    {sim_queue_chosen_order_orders, 653, 0x00},
    {sim_queue_chosen_order_orders, 654, 0x00},
    {sim_queue_chosen_order_orders, 655, 0x00},
    {sim_queue_chosen_order_orders, 656, 0x60},
    {sim_queue_chosen_order_orders, 657, 0x54},
    {sim_queue_chosen_order_orders, 658, 0x00},
    {sim_queue_chosen_order_orders, 659, 0x00},
    {sim_queue_chosen_order_orders, 660, 0xa0},
    {sim_queue_chosen_order_orders, 661, 0x22},
    {sim_queue_chosen_order_orders, 662, 0x00},
    {sim_queue_chosen_order_orders, 663, 0x00},
    {sim_queue_chosen_order_orders, 664, 0x71},
    {sim_queue_chosen_order_orders, 665, 0x42},
    {sim_queue_chosen_order_orders, 666, 0x22},
    {sim_queue_chosen_order_orders, 667, 0xf3},
    {sim_queue_chosen_order_orders, 668, 0x00},
    {sim_queue_chosen_order_orders, 669, 0x00},
    {sim_queue_chosen_order_orders, 670, 0x00},
    {sim_queue_chosen_order_orders, 671, 0x00},
    {sim_queue_chosen_order_orders, 672, 0xc8},
    {sim_queue_chosen_order_orders, 673, 0x14},
    {sim_queue_chosen_order_orders, 675, 0x38},
    {sim_queue_chosen_order_orders, 676, 0x00},
    {sim_queue_chosen_order_orders, 677, 0x00},
    {sim_queue_chosen_order_orders, 678, 0x00},
    {sim_queue_chosen_order_orders, 679, 0x00},
    {sim_queue_chosen_order_orders, 342, 0x14},
    {sim_queue_chosen_order_orders, 343, 0x28},
    {sim_queue_chosen_order_orders, 344, 0x5f},
    {sim_queue_chosen_order_orders, 346, 0x02},
    {sim_queue_chosen_order_orders, 347, 0x00},
    {sim_queue_chosen_order_orders, 348, 0x00},
    {sim_queue_chosen_order_orders, 349, 0x00},
    {sim_queue_chosen_order_orders, 350, 0x00},
    {sim_queue_chosen_order_orders, 351, 0x00},
    {sim_queue_chosen_order_orders, 352, 0xff},
    {sim_queue_chosen_order_orders, 353, 0xff},
    {sim_queue_chosen_order_orders, 354, 0xff},
    {sim_queue_chosen_order_orders, 355, 0xff},
    {sim_queue_chosen_order_orders, 360, 0xf4},
    {sim_queue_chosen_order_orders, 361, 0x31},
    {sim_queue_chosen_order_orders, 362, 0x5f},
    {sim_queue_chosen_order_orders, 372, 0x56},
    {sim_queue_chosen_order_orders, 373, 0x14},
    {sim_queue_chosen_order_orders, 375, 0x38},
    {sim_queue_chosen_order_orders, 376, 0x1e},
    {sim_queue_chosen_order_orders, 377, 0xbc},
    {sim_queue_chosen_order_orders, 378, 0xeb},
    {sim_queue_chosen_order_orders, 379, 0x7e},
    {sim_queue_chosen_order_orders, 380, 0xea},
    {sim_queue_chosen_order_orders, 381, 0x6d},
    {sim_queue_chosen_order_orders, 382, 0x67},
    {sim_queue_chosen_order_orders, 383, 0x24},
    {sim_queue_chosen_order_orders, 384, 0xe7},
    {sim_queue_chosen_order_orders, 385, 0x69},
    {sim_queue_chosen_order_orders, 386, 0x93},
    {sim_queue_chosen_order_orders, 387, 0xf2},
    {sim_queue_chosen_order_orders, 388, 0x00},
    {sim_queue_chosen_order_orders, 389, 0x00},
    {sim_queue_chosen_order_orders, 390, 0x00},
    {sim_queue_chosen_order_orders, 391, 0x00},
    {sim_queue_chosen_order_orders, 392, 0x00},
    {sim_queue_chosen_order_orders, 393, 0x00},
    {sim_queue_chosen_order_orders, 394, 0x00},
    {sim_queue_chosen_order_orders, 395, 0x00},
    {sim_queue_chosen_order_orders, 396, 0x00},
    {sim_queue_chosen_order_orders, 397, 0x00},
    {sim_queue_chosen_order_orders, 398, 0x00},
    {sim_queue_chosen_order_orders, 399, 0x00},
    {sim_queue_chosen_order_orders, 400, 0x00},
    {sim_queue_chosen_order_orders, 401, 0x00},
    {sim_queue_chosen_order_orders, 402, 0x00},
    {sim_queue_chosen_order_orders, 403, 0x00},
    {sim_queue_chosen_order_orders, 404, 0x00},
    {sim_queue_chosen_order_orders, 405, 0x00},
    {sim_queue_chosen_order_orders, 406, 0x00},
    {sim_queue_chosen_order_orders, 407, 0x00},
    {sim_queue_chosen_order_orders, 408, 0x00},
    {sim_queue_chosen_order_orders, 409, 0x00},
    {sim_queue_chosen_order_orders, 410, 0x00},
    {sim_queue_chosen_order_orders, 411, 0x00},
    {sim_queue_chosen_order_orders, 412, 0x00},
    {sim_queue_chosen_order_orders, 413, 0x00},
    {sim_queue_chosen_order_orders, 414, 0x00},
    {sim_queue_chosen_order_orders, 415, 0x00},
    {sim_queue_chosen_order_orders, 416, 0x00},
    {sim_queue_chosen_order_orders, 417, 0x00},
    {sim_queue_chosen_order_orders, 418, 0x00},
    {sim_queue_chosen_order_orders, 419, 0x00},
    {sim_queue_chosen_order_orders, 420, 0x00},
    {sim_queue_chosen_order_orders, 421, 0x00},
    {sim_queue_chosen_order_orders, 422, 0x00},
    {sim_queue_chosen_order_orders, 423, 0x00},
    {sim_queue_chosen_order_orders, 424, 0x01},
    {sim_queue_chosen_order_orders, 425, 0x00},
    {sim_queue_chosen_order_orders, 426, 0x00},
    {sim_queue_chosen_order_orders, 427, 0x00},
    {sim_queue_chosen_order_orders, 428, 0x00},
    {sim_queue_chosen_order_orders, 429, 0x00},
    {sim_queue_chosen_order_orders, 430, 0x00},
    {sim_queue_chosen_order_orders, 431, 0x00},
    {sim_queue_chosen_order_orders, 432, 0xf1},
    {sim_queue_chosen_order_orders, 433, 0x54},
    {sim_queue_chosen_order_orders, 434, 0x80},
    {sim_queue_chosen_order_orders, 435, 0x00},
    {sim_queue_chosen_order_orders, 436, 0x0a},
    {sim_queue_chosen_order_orders, 437, 0x5c},
    {sim_queue_chosen_order_orders, 438, 0xb9},
    {sim_queue_chosen_order_orders, 439, 0x69},
    {sim_queue_chosen_order_orders, 440, 0x00},
    {sim_queue_chosen_order_orders, 441, 0x00},
    {sim_queue_chosen_order_orders, 442, 0x00},
    {sim_queue_chosen_order_orders, 443, 0x00},
    {sim_queue_chosen_order_orders, 448, 0x00},
    {sim_queue_chosen_order_orders, 449, 0x00},
    {sim_queue_chosen_order_orders, 450, 0x00},
    {sim_queue_chosen_order_orders, 451, 0x00},
    {sim_queue_chosen_order_orders, 456, 0x14},
    {sim_queue_chosen_order_orders, 457, 0x28},
    {sim_queue_chosen_order_orders, 458, 0x5f},
    {sim_queue_chosen_order_orders, 460, 0x03},
    {sim_queue_chosen_order_orders, 461, 0x00},
    {sim_queue_chosen_order_orders, 462, 0x00},
    {sim_queue_chosen_order_orders, 463, 0x00},
    {sim_queue_chosen_order_orders, 464, 0x00},
    {sim_queue_chosen_order_orders, 465, 0x00},
    {sim_queue_chosen_order_orders, 466, 0xff},
    {sim_queue_chosen_order_orders, 467, 0xff},
    {sim_queue_chosen_order_orders, 468, 0xff},
    {sim_queue_chosen_order_orders, 469, 0xff},
    {sim_queue_chosen_order_orders, 474, 0xf4},
    {sim_queue_chosen_order_orders, 475, 0x31},
    {sim_queue_chosen_order_orders, 476, 0x5f},
    {sim_queue_chosen_order_orders, 486, 0xc8},
    {sim_queue_chosen_order_orders, 487, 0x14},
    {sim_queue_chosen_order_orders, 489, 0x38},
    {sim_queue_chosen_order_orders, 490, 0x00},
    {sim_queue_chosen_order_orders, 491, 0x00},
    {sim_queue_chosen_order_orders, 492, 0x00},
    {sim_queue_chosen_order_orders, 493, 0x00},
    {sim_queue_chosen_order_orders, 494, 0x00},
    {sim_queue_chosen_order_orders, 495, 0x00},
    {sim_queue_chosen_order_orders, 496, 0x00},
    {sim_queue_chosen_order_orders, 497, 0x00},
    {sim_queue_chosen_order_orders, 498, 0x00},
    {sim_queue_chosen_order_orders, 499, 0x00},
    {sim_queue_chosen_order_orders, 500, 0x00},
    {sim_queue_chosen_order_orders, 501, 0x00},
    {sim_queue_chosen_order_orders, 502, 0xeb},
    {sim_queue_chosen_order_orders, 503, 0x7e},
    {sim_queue_chosen_order_orders, 504, 0x93},
    {sim_queue_chosen_order_orders, 505, 0xf2},
    {sim_queue_chosen_order_orders, 506, 0x00},
    {sim_queue_chosen_order_orders, 507, 0x00},
    {sim_queue_chosen_order_orders, 508, 0x00},
    {sim_queue_chosen_order_orders, 509, 0x00},
    {sim_queue_chosen_order_orders, 510, 0x00},
    {sim_queue_chosen_order_orders, 511, 0x00},
    {sim_queue_chosen_order_orders, 512, 0x00},
    {sim_queue_chosen_order_orders, 513, 0x00},
    {sim_queue_chosen_order_orders, 514, 0x00},
    {sim_queue_chosen_order_orders, 515, 0x00},
    {sim_queue_chosen_order_orders, 516, 0x00},
    {sim_queue_chosen_order_orders, 517, 0x00},
    {sim_queue_chosen_order_orders, 518, 0x00},
    {sim_queue_chosen_order_orders, 519, 0x00},
    {sim_queue_chosen_order_orders, 520, 0x00},
    {sim_queue_chosen_order_orders, 521, 0x00},
    {sim_queue_chosen_order_orders, 522, 0x00},
    {sim_queue_chosen_order_orders, 523, 0x00},
    {sim_queue_chosen_order_orders, 524, 0x00},
    {sim_queue_chosen_order_orders, 525, 0x00},
    {sim_queue_chosen_order_orders, 526, 0x00},
    {sim_queue_chosen_order_orders, 527, 0x00},
    {sim_queue_chosen_order_orders, 528, 0x00},
    {sim_queue_chosen_order_orders, 529, 0x00},
    {sim_queue_chosen_order_orders, 530, 0x00},
    {sim_queue_chosen_order_orders, 531, 0x00},
    {sim_queue_chosen_order_orders, 532, 0x00},
    {sim_queue_chosen_order_orders, 533, 0x00},
    {sim_queue_chosen_order_orders, 534, 0x00},
    {sim_queue_chosen_order_orders, 535, 0x00},
    {sim_queue_chosen_order_orders, 536, 0x00},
    {sim_queue_chosen_order_orders, 537, 0x00},
    {sim_queue_chosen_order_orders, 538, 0x00},
    {sim_queue_chosen_order_orders, 539, 0x00},
    {sim_queue_chosen_order_orders, 540, 0x00},
    {sim_queue_chosen_order_orders, 541, 0x00},
    {sim_queue_chosen_order_orders, 542, 0xb1},
    {sim_queue_chosen_order_orders, 543, 0x1f},
    {sim_queue_chosen_order_orders, 544, 0x00},
    {sim_queue_chosen_order_orders, 545, 0x00},
    {sim_queue_chosen_order_orders, 546, 0x11},
    {sim_queue_chosen_order_orders, 547, 0x70},
    {sim_queue_chosen_order_orders, 548, 0x80},
    {sim_queue_chosen_order_orders, 549, 0x00},
    {sim_queue_chosen_order_orders, 550, 0x0a},
    {sim_queue_chosen_order_orders, 551, 0x5c},
    {sim_queue_chosen_order_orders, 552, 0xb9},
    {sim_queue_chosen_order_orders, 553, 0x69},
    {sim_queue_chosen_order_orders, 554, 0x00},
    {sim_queue_chosen_order_orders, 555, 0x00},
    {sim_queue_chosen_order_orders, 556, 0x00},
    {sim_queue_chosen_order_orders, 557, 0x00},
    {sim_queue_chosen_order_orders, 562, 0x00},
    {sim_queue_chosen_order_orders, 563, 0x00},
    {sim_queue_chosen_order_orders, 564, 0x00},
    {sim_queue_chosen_order_orders, 565, 0x00},
    {sim_queue_chosen_order_units, 96, 0xc8},
    {sim_queue_chosen_order_units, 97, 0x14},
    {sim_queue_chosen_order_units, 276, 0xa0},
    {sim_queue_chosen_order_units, 508, 0xda},
    {sim_queue_chosen_order_units, 509, 0x14},
    {sim_queue_chosen_order_units, 511, 0x38},
    {sim_queue_chosen_order_orders, 233, 0x00},
    {sim_queue_chosen_order_orders, 234, 0x00},
    {sim_queue_chosen_order_orders, 235, 0x00},
    {sim_queue_chosen_order_orders, 236, 0x00},
    {sim_queue_chosen_order_orders, 237, 0x00},
    {sim_queue_chosen_order_orders, 456, 0x14},
    {sim_queue_chosen_order_orders, 457, 0x28},
    {sim_queue_chosen_order_orders, 458, 0x5f},
    {sim_queue_chosen_order_orders, 460, 0x01},
    {sim_queue_chosen_order_orders, 461, 0x00},
    {sim_queue_chosen_order_orders, 462, 0x00},
    {sim_queue_chosen_order_orders, 463, 0x00},
    {sim_queue_chosen_order_orders, 464, 0x00},
    {sim_queue_chosen_order_orders, 465, 0x00},
    {sim_queue_chosen_order_orders, 466, 0xff},
    {sim_queue_chosen_order_orders, 467, 0xff},
    {sim_queue_chosen_order_orders, 468, 0xff},
    {sim_queue_chosen_order_orders, 469, 0xff},
    {sim_queue_chosen_order_orders, 471, 0x10},
    {sim_queue_chosen_order_orders, 473, 0x38},
    {sim_queue_chosen_order_orders, 474, 0xf4},
    {sim_queue_chosen_order_orders, 475, 0x31},
    {sim_queue_chosen_order_orders, 476, 0x5f},
    {sim_queue_chosen_order_orders, 478, 0x38},
    {sim_queue_chosen_order_orders, 479, 0x11},
    {sim_queue_chosen_order_orders, 481, 0x38},
    {sim_queue_chosen_order_orders, 486, 0xc8},
    {sim_queue_chosen_order_orders, 487, 0x14},
    {sim_queue_chosen_order_orders, 489, 0x38},
    {sim_queue_chosen_order_orders, 490, 0x00},
    {sim_queue_chosen_order_orders, 491, 0x00},
    {sim_queue_chosen_order_orders, 492, 0x00},
    {sim_queue_chosen_order_orders, 493, 0x00},
    {sim_queue_chosen_order_orders, 494, 0x00},
    {sim_queue_chosen_order_orders, 495, 0x00},
    {sim_queue_chosen_order_orders, 496, 0x00},
    {sim_queue_chosen_order_orders, 497, 0x00},
    {sim_queue_chosen_order_orders, 498, 0x00},
    {sim_queue_chosen_order_orders, 499, 0x00},
    {sim_queue_chosen_order_orders, 500, 0x00},
    {sim_queue_chosen_order_orders, 501, 0x00},
    {sim_queue_chosen_order_orders, 502, 0x00},
    {sim_queue_chosen_order_orders, 503, 0x00},
    {sim_queue_chosen_order_orders, 504, 0x00},
    {sim_queue_chosen_order_orders, 505, 0x00},
    {sim_queue_chosen_order_orders, 506, 0x00},
    {sim_queue_chosen_order_orders, 507, 0x00},
    {sim_queue_chosen_order_orders, 508, 0x00},
    {sim_queue_chosen_order_orders, 509, 0x00},
    {sim_queue_chosen_order_orders, 510, 0x00},
    {sim_queue_chosen_order_orders, 511, 0x00},
    {sim_queue_chosen_order_orders, 512, 0x00},
    {sim_queue_chosen_order_orders, 513, 0x00},
    {sim_queue_chosen_order_orders, 514, 0x00},
    {sim_queue_chosen_order_orders, 515, 0x00},
    {sim_queue_chosen_order_orders, 516, 0x00},
    {sim_queue_chosen_order_orders, 517, 0x00},
    {sim_queue_chosen_order_orders, 518, 0x00},
    {sim_queue_chosen_order_orders, 519, 0x00},
    {sim_queue_chosen_order_orders, 520, 0x00},
    {sim_queue_chosen_order_orders, 521, 0x00},
    {sim_queue_chosen_order_orders, 522, 0x00},
    {sim_queue_chosen_order_orders, 523, 0x00},
    {sim_queue_chosen_order_orders, 524, 0x00},
    {sim_queue_chosen_order_orders, 525, 0x00},
    {sim_queue_chosen_order_orders, 526, 0x00},
    {sim_queue_chosen_order_orders, 527, 0x00},
    {sim_queue_chosen_order_orders, 528, 0x00},
    {sim_queue_chosen_order_orders, 529, 0x00},
    {sim_queue_chosen_order_orders, 530, 0x00},
    {sim_queue_chosen_order_orders, 531, 0x00},
    {sim_queue_chosen_order_orders, 532, 0x00},
    {sim_queue_chosen_order_orders, 533, 0x00},
    {sim_queue_chosen_order_orders, 534, 0x00},
    {sim_queue_chosen_order_orders, 535, 0x00},
    {sim_queue_chosen_order_orders, 536, 0x00},
    {sim_queue_chosen_order_orders, 537, 0x00},
    {sim_queue_chosen_order_orders, 538, 0x01},
    {sim_queue_chosen_order_orders, 539, 0x00},
    {sim_queue_chosen_order_orders, 540, 0x00},
    {sim_queue_chosen_order_orders, 541, 0x00},
    {sim_queue_chosen_order_orders, 542, 0x00},
    {sim_queue_chosen_order_orders, 543, 0x00},
    {sim_queue_chosen_order_orders, 544, 0x00},
    {sim_queue_chosen_order_orders, 545, 0x00},
    {sim_queue_chosen_order_orders, 546, 0x91},
    {sim_queue_chosen_order_orders, 547, 0x72},
    {sim_queue_chosen_order_orders, 548, 0x00},
    {sim_queue_chosen_order_orders, 549, 0x00},
    {sim_queue_chosen_order_orders, 550, 0x3a},
    {sim_queue_chosen_order_orders, 551, 0x99},
    {sim_queue_chosen_order_orders, 552, 0xeb},
    {sim_queue_chosen_order_orders, 553, 0x8b},
    {sim_queue_chosen_order_orders, 554, 0x00},
    {sim_queue_chosen_order_orders, 555, 0x00},
    {sim_queue_chosen_order_orders, 556, 0x00},
    {sim_queue_chosen_order_orders, 557, 0x00},
    {sim_queue_chosen_order_orders, 558, 0xe4},
    {sim_queue_chosen_order_orders, 559, 0x13},
    {sim_queue_chosen_order_orders, 561, 0x38},
    {sim_queue_chosen_order_orders, 562, 0x00},
    {sim_queue_chosen_order_orders, 563, 0x00},
    {sim_queue_chosen_order_orders, 564, 0x00},
    {sim_queue_chosen_order_orders, 565, 0x00},
    {sim_queue_chosen_order_orders, 330, 0xac},
    {sim_queue_chosen_order_orders, 331, 0x15},
    {sim_queue_chosen_order_orders, 333, 0x38},
    {sim_queue_chosen_order_orders, 570, 0x14},
    {sim_queue_chosen_order_orders, 571, 0x28},
    {sim_queue_chosen_order_orders, 572, 0x5f},
    {sim_queue_chosen_order_orders, 574, 0x02},
    {sim_queue_chosen_order_orders, 575, 0x00},
    {sim_queue_chosen_order_orders, 576, 0x00},
    {sim_queue_chosen_order_orders, 577, 0x00},
    {sim_queue_chosen_order_orders, 578, 0x00},
    {sim_queue_chosen_order_orders, 579, 0x00},
    {sim_queue_chosen_order_orders, 580, 0xff},
    {sim_queue_chosen_order_orders, 581, 0xff},
    {sim_queue_chosen_order_orders, 582, 0xff},
    {sim_queue_chosen_order_orders, 583, 0xff},
    {sim_queue_chosen_order_orders, 585, 0x10},
    {sim_queue_chosen_order_orders, 587, 0x38},
    {sim_queue_chosen_order_orders, 588, 0xf4},
    {sim_queue_chosen_order_orders, 589, 0x31},
    {sim_queue_chosen_order_orders, 590, 0x5f},
    {sim_queue_chosen_order_orders, 600, 0x3a},
    {sim_queue_chosen_order_orders, 601, 0x15},
    {sim_queue_chosen_order_orders, 603, 0x38},
    {sim_queue_chosen_order_orders, 604, 0x0a},
    {sim_queue_chosen_order_orders, 605, 0x3e},
    {sim_queue_chosen_order_orders, 606, 0x64},
    {sim_queue_chosen_order_orders, 607, 0xc2},
    {sim_queue_chosen_order_orders, 608, 0xd8},
    {sim_queue_chosen_order_orders, 609, 0xc7},
    {sim_queue_chosen_order_orders, 610, 0x0e},
    {sim_queue_chosen_order_orders, 611, 0xf1},
    {sim_queue_chosen_order_orders, 612, 0x62},
    {sim_queue_chosen_order_orders, 613, 0xb7},
    {sim_queue_chosen_order_orders, 614, 0x4f},
    {sim_queue_chosen_order_orders, 615, 0x17},
    {sim_queue_chosen_order_orders, 616, 0x00},
    {sim_queue_chosen_order_orders, 617, 0x00},
    {sim_queue_chosen_order_orders, 618, 0x00},
    {sim_queue_chosen_order_orders, 619, 0x00},
    {sim_queue_chosen_order_orders, 620, 0x00},
    {sim_queue_chosen_order_orders, 621, 0x00},
    {sim_queue_chosen_order_orders, 622, 0x00},
    {sim_queue_chosen_order_orders, 623, 0x00},
    {sim_queue_chosen_order_orders, 624, 0x00},
    {sim_queue_chosen_order_orders, 625, 0x00},
    {sim_queue_chosen_order_orders, 626, 0x00},
    {sim_queue_chosen_order_orders, 627, 0x00},
    {sim_queue_chosen_order_orders, 628, 0x00},
    {sim_queue_chosen_order_orders, 629, 0x00},
    {sim_queue_chosen_order_orders, 630, 0x00},
    {sim_queue_chosen_order_orders, 631, 0x00},
    {sim_queue_chosen_order_orders, 632, 0x00},
    {sim_queue_chosen_order_orders, 633, 0x00},
    {sim_queue_chosen_order_orders, 634, 0x00},
    {sim_queue_chosen_order_orders, 635, 0x00},
    {sim_queue_chosen_order_orders, 636, 0x00},
    {sim_queue_chosen_order_orders, 637, 0x00},
    {sim_queue_chosen_order_orders, 638, 0x00},
    {sim_queue_chosen_order_orders, 639, 0x00},
    {sim_queue_chosen_order_orders, 640, 0x00},
    {sim_queue_chosen_order_orders, 641, 0x00},
    {sim_queue_chosen_order_orders, 642, 0x00},
    {sim_queue_chosen_order_orders, 643, 0x00},
    {sim_queue_chosen_order_orders, 644, 0x00},
    {sim_queue_chosen_order_orders, 645, 0x00},
    {sim_queue_chosen_order_orders, 646, 0x00},
    {sim_queue_chosen_order_orders, 647, 0x00},
    {sim_queue_chosen_order_orders, 648, 0x00},
    {sim_queue_chosen_order_orders, 649, 0x00},
    {sim_queue_chosen_order_orders, 650, 0x00},
    {sim_queue_chosen_order_orders, 651, 0x00},
    {sim_queue_chosen_order_orders, 652, 0x01},
    {sim_queue_chosen_order_orders, 653, 0x00},
    {sim_queue_chosen_order_orders, 654, 0x00},
    {sim_queue_chosen_order_orders, 655, 0x00},
    {sim_queue_chosen_order_orders, 656, 0x00},
    {sim_queue_chosen_order_orders, 657, 0x00},
    {sim_queue_chosen_order_orders, 658, 0x00},
    {sim_queue_chosen_order_orders, 659, 0x00},
    {sim_queue_chosen_order_orders, 660, 0x91},
    {sim_queue_chosen_order_orders, 661, 0x80},
    {sim_queue_chosen_order_orders, 662, 0x80},
    {sim_queue_chosen_order_orders, 663, 0x00},
    {sim_queue_chosen_order_orders, 664, 0x51},
    {sim_queue_chosen_order_orders, 665, 0x13},
    {sim_queue_chosen_order_orders, 666, 0x41},
    {sim_queue_chosen_order_orders, 667, 0x83},
    {sim_queue_chosen_order_orders, 668, 0x00},
    {sim_queue_chosen_order_orders, 669, 0x00},
    {sim_queue_chosen_order_orders, 670, 0x00},
    {sim_queue_chosen_order_orders, 671, 0x00},
    {sim_queue_chosen_order_orders, 676, 0x00},
    {sim_queue_chosen_order_orders, 677, 0x00},
    {sim_queue_chosen_order_orders, 678, 0x00},
    {sim_queue_chosen_order_orders, 679, 0x00},
    {sim_queue_chosen_order_orders, 684, 0x14},
    {sim_queue_chosen_order_orders, 685, 0x28},
    {sim_queue_chosen_order_orders, 686, 0x5f},
    {sim_queue_chosen_order_orders, 688, 0x07},
    {sim_queue_chosen_order_orders, 689, 0x00},
    {sim_queue_chosen_order_orders, 690, 0x00},
    {sim_queue_chosen_order_orders, 691, 0x00},
    {sim_queue_chosen_order_orders, 692, 0x00},
    {sim_queue_chosen_order_orders, 693, 0x00},
    {sim_queue_chosen_order_orders, 694, 0xff},
    {sim_queue_chosen_order_orders, 695, 0xff},
    {sim_queue_chosen_order_orders, 696, 0xff},
    {sim_queue_chosen_order_orders, 697, 0xff},
    {sim_queue_chosen_order_orders, 699, 0x10},
    {sim_queue_chosen_order_orders, 701, 0x38},
    {sim_queue_chosen_order_orders, 702, 0xf4},
    {sim_queue_chosen_order_orders, 703, 0x31},
    {sim_queue_chosen_order_orders, 704, 0x5f},
    {sim_queue_chosen_order_orders, 714, 0xac},
    {sim_queue_chosen_order_orders, 715, 0x15},
    {sim_queue_chosen_order_orders, 717, 0x38},
    {sim_queue_chosen_order_orders, 718, 0x00},
    {sim_queue_chosen_order_orders, 719, 0x00},
    {sim_queue_chosen_order_orders, 720, 0x00},
    {sim_queue_chosen_order_orders, 721, 0x00},
    {sim_queue_chosen_order_orders, 722, 0x00},
    {sim_queue_chosen_order_orders, 723, 0x00},
    {sim_queue_chosen_order_orders, 724, 0x00},
    {sim_queue_chosen_order_orders, 725, 0x00},
    {sim_queue_chosen_order_orders, 726, 0x00},
    {sim_queue_chosen_order_orders, 727, 0x00},
    {sim_queue_chosen_order_orders, 728, 0x00},
    {sim_queue_chosen_order_orders, 729, 0x00},
    {sim_queue_chosen_order_orders, 730, 0x64},
    {sim_queue_chosen_order_orders, 731, 0xc2},
    {sim_queue_chosen_order_orders, 732, 0x4f},
    {sim_queue_chosen_order_orders, 733, 0x17},
    {sim_queue_chosen_order_orders, 734, 0x00},
    {sim_queue_chosen_order_orders, 735, 0x00},
    {sim_queue_chosen_order_orders, 736, 0x00},
    {sim_queue_chosen_order_orders, 737, 0x00},
    {sim_queue_chosen_order_orders, 738, 0x00},
    {sim_queue_chosen_order_orders, 739, 0x00},
    {sim_queue_chosen_order_orders, 740, 0x00},
    {sim_queue_chosen_order_orders, 741, 0x00},
    {sim_queue_chosen_order_orders, 742, 0x00},
    {sim_queue_chosen_order_orders, 743, 0x00},
    {sim_queue_chosen_order_orders, 744, 0x00},
    {sim_queue_chosen_order_orders, 745, 0x00},
    {sim_queue_chosen_order_orders, 746, 0x00},
    {sim_queue_chosen_order_orders, 747, 0x00},
    {sim_queue_chosen_order_orders, 748, 0x00},
    {sim_queue_chosen_order_orders, 749, 0x00},
    {sim_queue_chosen_order_orders, 750, 0x00},
    {sim_queue_chosen_order_orders, 751, 0x00},
    {sim_queue_chosen_order_orders, 752, 0x00},
    {sim_queue_chosen_order_orders, 753, 0x00},
    {sim_queue_chosen_order_orders, 754, 0x00},
    {sim_queue_chosen_order_orders, 755, 0x00},
    {sim_queue_chosen_order_orders, 756, 0x00},
    {sim_queue_chosen_order_orders, 757, 0x00},
    {sim_queue_chosen_order_orders, 758, 0x00},
    {sim_queue_chosen_order_orders, 759, 0x00},
    {sim_queue_chosen_order_orders, 760, 0x00},
    {sim_queue_chosen_order_orders, 761, 0x00},
    {sim_queue_chosen_order_orders, 762, 0x00},
    {sim_queue_chosen_order_orders, 763, 0x00},
    {sim_queue_chosen_order_orders, 764, 0x00},
    {sim_queue_chosen_order_orders, 765, 0x00},
    {sim_queue_chosen_order_orders, 766, 0x01},
    {sim_queue_chosen_order_orders, 767, 0x00},
    {sim_queue_chosen_order_orders, 768, 0x00},
    {sim_queue_chosen_order_orders, 769, 0x00},
    {sim_queue_chosen_order_orders, 770, 0xb6},
    {sim_queue_chosen_order_orders, 771, 0x20},
    {sim_queue_chosen_order_orders, 772, 0x00},
    {sim_queue_chosen_order_orders, 773, 0x00},
    {sim_queue_chosen_order_orders, 774, 0xd0},
    {sim_queue_chosen_order_orders, 775, 0xc0},
    {sim_queue_chosen_order_orders, 776, 0x00},
    {sim_queue_chosen_order_orders, 777, 0x00},
    {sim_queue_chosen_order_orders, 778, 0x51},
    {sim_queue_chosen_order_orders, 779, 0x13},
    {sim_queue_chosen_order_orders, 780, 0x41},
    {sim_queue_chosen_order_orders, 781, 0x83},
    {sim_queue_chosen_order_orders, 782, 0x00},
    {sim_queue_chosen_order_orders, 783, 0x00},
    {sim_queue_chosen_order_orders, 784, 0x00},
    {sim_queue_chosen_order_orders, 785, 0x00},
    {sim_queue_chosen_order_orders, 786, 0x3a},
    {sim_queue_chosen_order_orders, 787, 0x15},
    {sim_queue_chosen_order_orders, 789, 0x38},
    {sim_queue_chosen_order_orders, 790, 0x00},
    {sim_queue_chosen_order_orders, 791, 0x00},
    {sim_queue_chosen_order_orders, 792, 0x00},
    {sim_queue_chosen_order_orders, 793, 0x00},
};
enum SimQueueChosenOrderCalled : uint8_t { sim_queue_chosen_order_calls_alloc, sim_queue_chosen_order_calls_free, sim_queue_chosen_order_calls_signal, sim_queue_chosen_order_calls_drop, sim_queue_chosen_order_calls_choose, sim_queue_chosen_order_calls_weapon, sim_queue_chosen_order_calls_nearby, sim_queue_chosen_order_calls_circle, sim_queue_chosen_order_calls_ring, sim_queue_chosen_order_calls_rect, sim_queue_chosen_order_calls_replace, sim_queue_chosen_order_calls_piece, sim_queue_chosen_order_calls_handler, sim_queue_chosen_order_calls_release, sim_queue_chosen_order_calls_find, sim_queue_chosen_order_calls_start, sim_queue_chosen_order_calls_send, sim_queue_chosen_order_calls_activity_start, sim_queue_chosen_order_calls_activity_walk, sim_queue_chosen_order_calls_activity_send, sim_queue_chosen_order_calls_kind_name };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SimQueueChosenOrderCall {
    SimQueueChosenOrderCalled called{};
    uint8_t argument_count{};
    SimQueueChosenOrderRef arguments[6]{};
    SimQueueChosenOrderRef result{};
};
inline constexpr SimQueueChosenOrderCall sim_queue_chosen_order_calls[] = {
    {sim_queue_chosen_order_calls_choose, 6, {{-2, 0}, {-1, 3}, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, {-1, 0}, {-1, 0}}, {sim_queue_chosen_order_choices, 0}},
    {sim_queue_chosen_order_calls_alloc, 1, {{-1, 114}}, {sim_queue_chosen_order_orders, 456}},
    {sim_queue_chosen_order_calls_free, 1, {{sim_queue_chosen_order_orders, 456}}, {-1, 0}},
    {sim_queue_chosen_order_calls_choose, 6, {{-2, 0}, {-1, 3}, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, {-1, 0}, {-1, 0}}, {sim_queue_chosen_order_choices, 0}},
    {sim_queue_chosen_order_calls_alloc, 1, {{-1, 114}}, {sim_queue_chosen_order_orders, 342}},
    {sim_queue_chosen_order_calls_free, 1, {{sim_queue_chosen_order_orders, 342}}, {-1, 0}},
    {sim_queue_chosen_order_calls_choose, 6, {{-2, 0}, {-1, 3}, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, {-1, 0}, {-1, 0}}, {sim_queue_chosen_order_choices, 0}},
    {sim_queue_chosen_order_calls_choose, 6, {{-2, 0}, {-1, 2}, {sim_queue_chosen_order_units, 0}, {-1, 0}, {sim_queue_chosen_order_units, 104}, {-1, 0}}, {sim_queue_chosen_order_choices, 1}},
    {sim_queue_chosen_order_calls_alloc, 1, {{-1, 114}}, {sim_queue_chosen_order_orders, 684}},
    {sim_queue_chosen_order_calls_alloc, 1, {{-1, 114}}, {sim_queue_chosen_order_orders, 798}},
    {sim_queue_chosen_order_calls_activity_start, 4, {{sim_queue_chosen_order_scripts, 0}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {sim_queue_chosen_order_calls_activity_send, 3, {{-1, 1489191856}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {sim_queue_chosen_order_calls_choose, 6, {{-2, 0}, {-1, 3}, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, {-1, 0}, {-1, 0}}, {sim_queue_chosen_order_choices, 0}},
    {sim_queue_chosen_order_calls_choose, 6, {{-2, 0}, {-1, 3}, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, {-1, 0}, {-1, 0}}, {sim_queue_chosen_order_choices, 0}},
    {sim_queue_chosen_order_calls_choose, 6, {{-2, 0}, {-1, 2}, {sim_queue_chosen_order_units, 0}, {-1, 0}, {sim_queue_chosen_order_units, 104}, {-1, 0}}, {sim_queue_chosen_order_choices, 1}},
    {sim_queue_chosen_order_calls_alloc, 1, {{-1, 114}}, {sim_queue_chosen_order_orders, 456}},
    {sim_queue_chosen_order_calls_activity_start, 4, {{sim_queue_chosen_order_scripts, 0}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {sim_queue_chosen_order_calls_activity_send, 3, {{-1, 3109526111}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {sim_queue_chosen_order_calls_alloc, 1, {{-1, 114}}, {sim_queue_chosen_order_orders, 570}},
    {sim_queue_chosen_order_calls_choose, 6, {{-2, 0}, {-1, 3}, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, {-1, 0}, {-1, 0}}, {sim_queue_chosen_order_choices, 0}},
    {sim_queue_chosen_order_calls_choose, 6, {{-2, 0}, {-1, 2}, {sim_queue_chosen_order_units, 0}, {-1, 0}, {sim_queue_chosen_order_units, 104}, {-1, 0}}, {sim_queue_chosen_order_choices, 1}},
    {sim_queue_chosen_order_calls_alloc, 1, {{-1, 114}}, {sim_queue_chosen_order_orders, 342}},
    {sim_queue_chosen_order_calls_free, 1, {{sim_queue_chosen_order_orders, 342}}, {-1, 0}},
    {sim_queue_chosen_order_calls_alloc, 1, {{-1, 114}}, {sim_queue_chosen_order_orders, 456}},
    {sim_queue_chosen_order_calls_free, 1, {{sim_queue_chosen_order_orders, 456}}, {-1, 0}},
    {sim_queue_chosen_order_calls_choose, 6, {{-2, 0}, {-1, 3}, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, {-1, 0}, {-1, 0}}, {sim_queue_chosen_order_choices, 0}},
    {sim_queue_chosen_order_calls_alloc, 1, {{-1, 114}}, {sim_queue_chosen_order_orders, 456}},
    {sim_queue_chosen_order_calls_activity_start, 4, {{sim_queue_chosen_order_scripts, 0}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {sim_queue_chosen_order_calls_activity_send, 3, {{-1, 2974431927}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {sim_queue_chosen_order_calls_choose, 6, {{-2, 0}, {-1, 3}, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, {-1, 0}, {-1, 0}}, {sim_queue_chosen_order_choices, 0}},
    {sim_queue_chosen_order_calls_choose, 6, {{-2, 0}, {-1, 2}, {sim_queue_chosen_order_units, 0}, {-1, 0}, {sim_queue_chosen_order_units, 104}, {-1, 0}}, {sim_queue_chosen_order_choices, 1}},
    {sim_queue_chosen_order_calls_choose, 6, {{-2, 0}, {-1, 3}, {sim_queue_chosen_order_units, 0}, {sim_queue_chosen_order_units, 312}, {-1, 0}, {-1, 0}}, {sim_queue_chosen_order_choices, 0}},
    {sim_queue_chosen_order_calls_choose, 6, {{-2, 0}, {-1, 2}, {sim_queue_chosen_order_units, 0}, {-1, 0}, {sim_queue_chosen_order_units, 104}, {-1, 0}}, {sim_queue_chosen_order_choices, 1}},
    {sim_queue_chosen_order_calls_alloc, 1, {{-1, 114}}, {sim_queue_chosen_order_orders, 570}},
    {sim_queue_chosen_order_calls_alloc, 1, {{-1, 114}}, {sim_queue_chosen_order_orders, 684}},
};
// End of reference cases rgqspvgpyx.
// clang-format on

// clang-format off
// Reference cases, generated: set tpwkwvstgg, 2 cases. Do not edit by hand.
enum OrderPickNearbyBuilderBuffer : int8_t { order_pick_nearby_builder_units, order_pick_nearby_builder_orders, order_pick_nearby_builder_game, order_pick_nearby_builder_players, order_pick_nearby_builder_defs, order_pick_nearby_builder_kinds, order_pick_nearby_builder_motion, order_pick_nearby_builder_points, order_pick_nearby_builder_goal_object, order_pick_nearby_builder_goals, order_pick_nearby_builder_scripts, order_pick_nearby_builder_names, order_pick_nearby_builder_choices };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OrderPickNearbyBuilderRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OrderPickNearbyBuilderCase {
    const char* name{};
    OrderPickNearbyBuilderRef unit{};
    uint16_t units_u0_slot{};
    OrderPickNearbyBuilderRef units_u0_motion{};
    OrderPickNearbyBuilderRef units_u0_node{};
    OrderPickNearbyBuilderRef units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    OrderPickNearbyBuilderRef units_u0_def{};
    OrderPickNearbyBuilderRef units_u0_seat{};
    OrderPickNearbyBuilderRef units_u0_script{};
    OrderPickNearbyBuilderRef units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    OrderPickNearbyBuilderRef units_u1_motion{};
    OrderPickNearbyBuilderRef units_u1_node{};
    OrderPickNearbyBuilderRef units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    OrderPickNearbyBuilderRef units_u1_def{};
    OrderPickNearbyBuilderRef units_u1_seat{};
    OrderPickNearbyBuilderRef units_u1_script{};
    OrderPickNearbyBuilderRef units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    OrderPickNearbyBuilderRef orders_o1_bound{};
    OrderPickNearbyBuilderRef orders_o1_target{};
    OrderPickNearbyBuilderRef orders_o1_link_next{};
    OrderPickNearbyBuilderRef orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    OrderPickNearbyBuilderRef orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    OrderPickNearbyBuilderRef orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    OrderPickNearbyBuilderRef orders_o2_bound{};
    OrderPickNearbyBuilderRef orders_o2_target{};
    OrderPickNearbyBuilderRef orders_o2_link_next{};
    OrderPickNearbyBuilderRef orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    OrderPickNearbyBuilderRef orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    OrderPickNearbyBuilderRef orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    OrderPickNearbyBuilderRef orders_o3_bound{};
    OrderPickNearbyBuilderRef orders_o3_target{};
    OrderPickNearbyBuilderRef orders_o3_link_next{};
    OrderPickNearbyBuilderRef orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    OrderPickNearbyBuilderRef orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    OrderPickNearbyBuilderRef orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    OrderPickNearbyBuilderRef orders_o4_bound{};
    OrderPickNearbyBuilderRef orders_o4_target{};
    OrderPickNearbyBuilderRef orders_o4_link_next{};
    OrderPickNearbyBuilderRef orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    OrderPickNearbyBuilderRef orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    OrderPickNearbyBuilderRef orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    OrderPickNearbyBuilderRef orders_o5_bound{};
    OrderPickNearbyBuilderRef orders_o5_target{};
    OrderPickNearbyBuilderRef orders_o5_link_next{};
    OrderPickNearbyBuilderRef orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    OrderPickNearbyBuilderRef orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    OrderPickNearbyBuilderRef orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    OrderPickNearbyBuilderRef orders_o6_bound{};
    OrderPickNearbyBuilderRef orders_o6_target{};
    OrderPickNearbyBuilderRef orders_o6_link_next{};
    OrderPickNearbyBuilderRef orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    OrderPickNearbyBuilderRef orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    OrderPickNearbyBuilderRef orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    OrderPickNearbyBuilderRef orders_o7_bound{};
    OrderPickNearbyBuilderRef orders_o7_target{};
    OrderPickNearbyBuilderRef orders_o7_link_next{};
    OrderPickNearbyBuilderRef orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    OrderPickNearbyBuilderRef orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    OrderPickNearbyBuilderRef orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    OrderPickNearbyBuilderRef orders_o8_bound{};
    OrderPickNearbyBuilderRef orders_o8_target{};
    OrderPickNearbyBuilderRef orders_o8_link_next{};
    OrderPickNearbyBuilderRef orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    OrderPickNearbyBuilderRef orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    OrderPickNearbyBuilderRef orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    OrderPickNearbyBuilderRef orders_o9_bound{};
    OrderPickNearbyBuilderRef orders_o9_target{};
    OrderPickNearbyBuilderRef orders_o9_link_next{};
    OrderPickNearbyBuilderRef orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    OrderPickNearbyBuilderRef orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    OrderPickNearbyBuilderRef orders_o9_tail_b{};
    OrderPickNearbyBuilderRef game_unit_begin{};
    OrderPickNearbyBuilderRef game_unit_end{};
    int32_t game_def_count{};
    OrderPickNearbyBuilderRef game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    OrderPickNearbyBuilderRef motion_m0_object{};
    OrderPickNearbyBuilderRef motion_m1_object{};
    OrderPickNearbyBuilderRef motion_m0_goal{};
    OrderPickNearbyBuilderRef motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    OrderPickNearbyBuilderRef goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    OrderPickNearbyBuilderRef game_pointer{};
    OrderPickNearbyBuilderRef kind_table{};
    OrderPickNearbyBuilderRef kind_table_end{};
    uint32_t result{};
    /// Index into order_pick_nearby_builder_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OrderPickNearbyBuilderCase order_pick_nearby_builder_cases[] = {
    {"seed 14000045", {order_pick_nearby_builder_units, 0}, 257u, {order_pick_nearby_builder_motion, 0}, {-1, 0}, {order_pick_nearby_builder_orders, 228}, {502556335, -1256715809, 810928654}, {order_pick_nearby_builder_defs, 2704}, {order_pick_nearby_builder_players, 0}, {order_pick_nearby_builder_scripts, 0}, {-1, 0}, 212u, 206u, 1359585927u, 258u, {-1, 0}, {-1, 0}, {-1, 0}, {381219365, 393649467, 1591899443}, {order_pick_nearby_builder_defs, 676}, {order_pick_nearby_builder_players, 256}, {order_pick_nearby_builder_scripts, 8}, {order_pick_nearby_builder_orders, 360}, 86u, 17u, 1342486522u, 4u, 174u, 2429726228u, 1729748764u, {-1, 0}, {-1, 0}, {-1, 0}, {order_pick_nearby_builder_orders, 114}, {16420782, 18272989, 21865356}, 645513522u, 3584970173u, {-1624926831, -1620850662, 713006698, -270211885, 480841964, -400197258}, {5, 1672840998, -1183514802}, 41984u, 910931824u, 0u, {-1, 0}, 1410823010u, {-1, 0}, 6u, 176u, 2398050761u, 3742854944u, {order_pick_nearby_builder_units, 0}, {-1, 0}, {-1, 0}, {order_pick_nearby_builder_orders, 228}, {1011608, 22358192, 4390643}, 458181949u, 2952404329u, {1723736834, -115834931, 718615325, 443317638, 776084072, -857034481}, {4, -533035924, -1503864105}, 8562384u, 3429289197u, 0u, {-1, 0}, 2862064656u, {-1, 0}, 5u, 127u, 1842583164u, 4238288818u, {-1, 0}, {order_pick_nearby_builder_units, 312}, {-1, 0}, {order_pick_nearby_builder_orders, 342}, {17801066, 9175407, 21746768}, 2167480016u, 4286757637u, {-1263820300, -767723906, -492599065, -463796680, 387238582, 1175191415}, {1, -820948971, 1197723932}, 45104u, 3678472381u, 0u, {-1, 0}, 2961991510u, {-1, 0}, 225u, 60u, 1972312447u, 1119287247u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {363095272, -1105451276, 1653983541}, 2916325740u, 19969139u, {-530240980, -516841668, -2011644745, 1850506608, -576471647, -386998806}, {1495469091, 743014000, 1936230867}, 671729594u, 254768997u, 3652671236u, {-1, 0}, 1504582479u, {-1, 0}, 172u, 78u, 2850892128u, 2498023168u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1382155838, 1175691920, 2054606256}, 3688044112u, 2586841436u, {-1688176783, 609069942, -1253613817, -1974101292, 418368563, -867021721}, {1040400264, 1739619665, 1800880860}, 3801933850u, 2355981685u, 431517460u, {-1, 0}, 2667987481u, {-1, 0}, 219u, 192u, 1828237479u, 660723697u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1369383170, 39305217, -1331414934}, 3263501438u, 1633053467u, {715062561, 1382961212, -1789256440, 160807125, 1869067730, -1570070852}, {-971920862, -1712856440, -747840973}, 1299798758u, 2727384948u, 3216483883u, {-1, 0}, 623808978u, {-1, 0}, 88u, 45u, 440691893u, 1837264092u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {589719248, 276706542, 177237119}, 3840831984u, 1893529496u, {736072047, -407785642, -1724135141, -486278153, 332917993, 656261708}, {1976938790, -1110242530, 1252265350}, 2843847052u, 180133204u, 3151784511u, {-1, 0}, 3857301298u, {-1, 0}, 149u, 34u, 1255571721u, 3289014834u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-2118081388, 1059039645, -1885209109}, 3011803461u, 2838766963u, {-1630526338, -777354383, -1185377805, -944624576, -982006019, -2002289399}, {-2016690230, -161317453, -2091095431}, 3430605680u, 2457977914u, 3940349465u, {-1, 0}, 4158811862u, {-1, 0}, 138u, 145u, 1343328446u, 583685661u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1764852025, 2076654578, 195002478}, 2312472903u, 659804697u, {-16036175, 1299815999, -1451856544, -7225683, -1060426897, 292924988}, {855503045, 273137751, -504898991}, 1326651367u, 2417214224u, 3863433768u, {-1, 0}, 2353582345u, {-1, 0}, {order_pick_nearby_builder_units, 0}, {-1, 939528816}, 4, {order_pick_nearby_builder_defs, 0}, 2930120900u, 1u, 205652436u, 3u, 1u, 1468252426u, 2u, {1, 3}, 21921u, 3689958843u, {1, 2}, 22251u, 3460900514u, {4, 3}, 33846u, 564132689u, {4, 2}, 55335u, 1772779040u, {4, 4}, 57315u, 2281045807u, {2, 3}, 58176u, 3932894911u, 4812746u, 8524353u, 4812746u, 8413792u, 4812746u, 8414224u, 4812746u, 164496u, 4812746u, 61568u, 4812746u, 1536u, 4812746u, 8409217u, 4812746u, 61489u, {order_pick_nearby_builder_motion, 256}, {order_pick_nearby_builder_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_pick_nearby_builder_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_pick_nearby_builder_game, 0}, {order_pick_nearby_builder_kinds, 0}, {-1, 939642056}, 0u, 0, 0},
    {"seed 14000053", {order_pick_nearby_builder_units, 0}, 257u, {-1, 0}, {order_pick_nearby_builder_orders, 114}, {-1, 0}, {1009471232, -324544187, -429841726}, {order_pick_nearby_builder_defs, 1352}, {order_pick_nearby_builder_players, 0}, {order_pick_nearby_builder_scripts, 0}, {order_pick_nearby_builder_orders, 132}, 4u, 131u, 1225354214u, 2u, {order_pick_nearby_builder_motion, 64}, {-1, 0}, {-1, 0}, {-1182594328, -1022183833, 773688712}, {order_pick_nearby_builder_defs, 0}, {order_pick_nearby_builder_players, 256}, {order_pick_nearby_builder_scripts, 8}, {-1, 0}, 26u, 11u, 4161761204u, 5u, 184u, 3745202465u, 1425026860u, {order_pick_nearby_builder_units, 0}, {order_pick_nearby_builder_units, 0}, {-1, 0}, {order_pick_nearby_builder_orders, 114}, {2954631, 2489586, 19466483}, 3330217400u, 3184065628u, {-366574883, 1977271171, -1728307306, 2060750897, -225816744, -683454488}, {1, -547044596, -1482067634}, 8406080u, 3136902579u, 0u, {-1, 0}, 2577452820u, {-1, 0}, 1u, 98u, 3356619553u, 952691513u, {-1, 0}, {-1, 0}, {-1, 0}, {order_pick_nearby_builder_orders, 228}, {6512084, 2053960368, 9194385}, 2993897614u, 2520734303u, {-740026299, 1300141651, 1763936425, 518140658, 1329040172, 1947784357}, {5, 645676249, -1659975318}, 50193u, 3288018308u, 0u, {-1, 0}, 1865689729u, {-1, 0}, 91u, 62u, 2500844914u, 3130322530u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-867236850, -1256939703, -112710953}, 2118397726u, 2404764525u, {-248086959, -512465713, -799279847, 1911082693, 1849360765, -863999849}, {-204479586, -130503616, 1537968536}, 2039154260u, 829478004u, 1412853995u, {-1, 0}, 3745571390u, {-1, 0}, 29u, 203u, 887709898u, 116767474u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-2065701177, 2027971140, -508306928}, 3301145192u, 3662404175u, {-2125516018, -2097753159, 1220157657, -1736321111, -320834317, -1380787124}, {828362097, -692017111, -1149710165}, 2362565565u, 2758108718u, 481619390u, {-1, 0}, 2708392671u, {-1, 0}, 101u, 200u, 1784592635u, 359746875u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1508878000, 175896173, -495195402}, 2072627684u, 337149822u, {1694622245, 1911078503, -1565932587, -1061750468, -306206604, 244687276}, {-290462852, 1254959516, 270864899}, 4274015505u, 455131808u, 1844224090u, {-1, 0}, 3306424713u, {-1, 0}, 251u, 246u, 3749923063u, 1696826521u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1549441439, -499025035, 1758986658}, 1969409876u, 3179510544u, {-1899798944, 1156231175, 1335981874, 1235744177, 1428179225, -596925416}, {-1242104340, 589451753, 1257761190}, 1336752807u, 4157371835u, 1444809158u, {-1, 0}, 1945553141u, {-1, 0}, 161u, 12u, 1529885451u, 4152281539u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-426679584, -1821509818, -1658777340}, 1597513220u, 3287203704u, {-1808328072, -1736697532, 1908803886, -1399735617, -486212388, -277409549}, {-1605910873, -1510090578, -1008014182}, 1363515238u, 2525884658u, 988230619u, {-1, 0}, 1327206197u, {-1, 0}, 43u, 148u, 3076166051u, 1220469140u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {84496786, -933509137, -1536587716}, 950408171u, 2713378374u, {-1271001953, -1072226455, 1556085780, -996631350, 926375434, 1110998609}, {-205689432, -1627384020, 559866398}, 1589038736u, 1811229026u, 368627662u, {-1, 0}, 2350919694u, {-1, 0}, 222u, 184u, 3688615241u, 3961860720u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {118095845, 643641471, -1979671914}, 3004223967u, 2353515530u, {-854561847, -850635683, -1086513026, 2104447239, 2125508256, 133691730}, {-479894852, -1452646011, 1309464104}, 1308505548u, 3820617103u, 1560675051u, {-1, 0}, 910075014u, {-1, 0}, {order_pick_nearby_builder_units, 0}, {-1, 939528816}, 2, {order_pick_nearby_builder_defs, 0}, 3156227862u, 1u, 309975581u, 2u, 1u, 2805467814u, 1u, {3, 4}, 42550u, 1811917712u, {1, 4}, 32071u, 4094253815u, {2, 4}, 30265u, 383172311u, {2, 1}, 23500u, 3311891389u, {1, 3}, 5460u, 2326325013u, {4, 3}, 45516u, 1145118189u, 4812746u, 8418881u, 4812746u, 1665u, 4812746u, 8427008u, 4812746u, 8435328u, 4812746u, 8413824u, 4812746u, 8405520u, 4812746u, 8413392u, 4812746u, 34433u, {order_pick_nearby_builder_motion, 256}, {order_pick_nearby_builder_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_pick_nearby_builder_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_pick_nearby_builder_game, 0}, {order_pick_nearby_builder_kinds, 0}, {-1, 939642056}, 0u, 0, 2},
};
enum OrderPickNearbyBuilderCalled : uint8_t { order_pick_nearby_builder_calls_alloc, order_pick_nearby_builder_calls_free, order_pick_nearby_builder_calls_signal, order_pick_nearby_builder_calls_drop, order_pick_nearby_builder_calls_choose, order_pick_nearby_builder_calls_weapon, order_pick_nearby_builder_calls_nearby, order_pick_nearby_builder_calls_circle, order_pick_nearby_builder_calls_ring, order_pick_nearby_builder_calls_rect, order_pick_nearby_builder_calls_replace, order_pick_nearby_builder_calls_piece, order_pick_nearby_builder_calls_handler, order_pick_nearby_builder_calls_release, order_pick_nearby_builder_calls_find, order_pick_nearby_builder_calls_start, order_pick_nearby_builder_calls_send, order_pick_nearby_builder_calls_activity_start, order_pick_nearby_builder_calls_activity_walk, order_pick_nearby_builder_calls_activity_send, order_pick_nearby_builder_calls_kind_name };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OrderPickNearbyBuilderCall {
    OrderPickNearbyBuilderCalled called{};
    uint8_t argument_count{};
    OrderPickNearbyBuilderRef arguments[3]{};
    OrderPickNearbyBuilderRef result{};
};
inline constexpr OrderPickNearbyBuilderCall order_pick_nearby_builder_calls[] = {
    {order_pick_nearby_builder_calls_weapon, 1, {{order_pick_nearby_builder_units, 0}}, {-1, 2}},
    {order_pick_nearby_builder_calls_nearby, 3, {{order_pick_nearby_builder_units, 0}, {-1, 2}, {-1, 0}}, {-1, 0}},
};
// End of reference cases tpwkwvstgg.
// clang-format on

// clang-format off
// Reference cases, generated: set hhwtwxvpmw, 2 cases. Do not edit by hand.
enum OrderAttachCircleBuffer : int8_t { order_attach_circle_units, order_attach_circle_orders, order_attach_circle_game, order_attach_circle_players, order_attach_circle_defs, order_attach_circle_kinds, order_attach_circle_motion, order_attach_circle_points, order_attach_circle_goal_object, order_attach_circle_goals, order_attach_circle_scripts, order_attach_circle_names, order_attach_circle_choices };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OrderAttachCircleRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OrderAttachCircleCase {
    const char* name{};
    OrderAttachCircleRef order{};
    OrderAttachCircleRef position{};
    uint32_t extra{};
    uint16_t units_u0_slot{};
    OrderAttachCircleRef units_u0_motion{};
    OrderAttachCircleRef units_u0_node{};
    OrderAttachCircleRef units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    OrderAttachCircleRef units_u0_def{};
    OrderAttachCircleRef units_u0_seat{};
    OrderAttachCircleRef units_u0_script{};
    OrderAttachCircleRef units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    OrderAttachCircleRef units_u1_motion{};
    OrderAttachCircleRef units_u1_node{};
    OrderAttachCircleRef units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    OrderAttachCircleRef units_u1_def{};
    OrderAttachCircleRef units_u1_seat{};
    OrderAttachCircleRef units_u1_script{};
    OrderAttachCircleRef units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    OrderAttachCircleRef orders_o1_bound{};
    OrderAttachCircleRef orders_o1_target{};
    OrderAttachCircleRef orders_o1_link_next{};
    OrderAttachCircleRef orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    OrderAttachCircleRef orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    OrderAttachCircleRef orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    OrderAttachCircleRef orders_o2_bound{};
    OrderAttachCircleRef orders_o2_target{};
    OrderAttachCircleRef orders_o2_link_next{};
    OrderAttachCircleRef orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    OrderAttachCircleRef orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    OrderAttachCircleRef orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    OrderAttachCircleRef orders_o3_bound{};
    OrderAttachCircleRef orders_o3_target{};
    OrderAttachCircleRef orders_o3_link_next{};
    OrderAttachCircleRef orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    OrderAttachCircleRef orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    OrderAttachCircleRef orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    OrderAttachCircleRef orders_o4_bound{};
    OrderAttachCircleRef orders_o4_target{};
    OrderAttachCircleRef orders_o4_link_next{};
    OrderAttachCircleRef orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    OrderAttachCircleRef orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    OrderAttachCircleRef orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    OrderAttachCircleRef orders_o5_bound{};
    OrderAttachCircleRef orders_o5_target{};
    OrderAttachCircleRef orders_o5_link_next{};
    OrderAttachCircleRef orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    OrderAttachCircleRef orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    OrderAttachCircleRef orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    OrderAttachCircleRef orders_o6_bound{};
    OrderAttachCircleRef orders_o6_target{};
    OrderAttachCircleRef orders_o6_link_next{};
    OrderAttachCircleRef orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    OrderAttachCircleRef orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    OrderAttachCircleRef orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    OrderAttachCircleRef orders_o7_bound{};
    OrderAttachCircleRef orders_o7_target{};
    OrderAttachCircleRef orders_o7_link_next{};
    OrderAttachCircleRef orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    OrderAttachCircleRef orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    OrderAttachCircleRef orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    OrderAttachCircleRef orders_o8_bound{};
    OrderAttachCircleRef orders_o8_target{};
    OrderAttachCircleRef orders_o8_link_next{};
    OrderAttachCircleRef orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    OrderAttachCircleRef orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    OrderAttachCircleRef orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    OrderAttachCircleRef orders_o9_bound{};
    OrderAttachCircleRef orders_o9_target{};
    OrderAttachCircleRef orders_o9_link_next{};
    OrderAttachCircleRef orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    OrderAttachCircleRef orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    OrderAttachCircleRef orders_o9_tail_b{};
    OrderAttachCircleRef game_unit_begin{};
    OrderAttachCircleRef game_unit_end{};
    int32_t game_def_count{};
    OrderAttachCircleRef game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    OrderAttachCircleRef motion_m0_object{};
    OrderAttachCircleRef motion_m1_object{};
    OrderAttachCircleRef motion_m0_goal{};
    OrderAttachCircleRef motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    OrderAttachCircleRef goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    OrderAttachCircleRef game_pointer{};
    OrderAttachCircleRef kind_table{};
    OrderAttachCircleRef kind_table_end{};
    /// Index into order_attach_circle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OrderAttachCircleCase order_attach_circle_cases[] = {
    {"seed 15000045", {order_attach_circle_orders, 114}, {order_attach_circle_points, 0}, 4125123274u, 1u, {order_attach_circle_motion, 0}, {-1, 0}, {-1, 0}, {-2105055593, -1528592867, 1344916909}, {order_attach_circle_defs, 3380}, {order_attach_circle_players, 0}, {order_attach_circle_scripts, 0}, {-1, 0}, 166u, 180u, 3103861334u, 2u, {-1, 0}, {-1, 0}, {-1, 0}, {1595816311, -1641924465, -12241194}, {order_attach_circle_defs, 3380}, {order_attach_circle_players, 256}, {order_attach_circle_scripts, 8}, {-1, 0}, 56u, 67u, 3506735428u, 6u, 75u, 2804314784u, 1194509691u, {order_attach_circle_units, 0}, {-1, 0}, {-1, 0}, {order_attach_circle_orders, 114}, {23051, 16648751, 23275878}, 770462537u, 1461793259u, {1385252293, 1058194161, -1898513481, 1705402247, 1686895916, 2128635867}, {0, 305147849, -286686835}, 8426177u, 2793950785u, 0u, {-1, 0}, 1195836865u, {-1, 0}, 201u, 70u, 897140005u, 2791346859u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {847298193, -1895625928, 585891146}, 4111527563u, 4043220875u, {-1510644724, 669578870, 501446213, 374740432, 1231260518, 971356993}, {1597398247, 32776434, 950952679}, 1789782878u, 789468957u, 1482504331u, {-1, 0}, 382255757u, {-1, 0}, 225u, 69u, 174391257u, 644691926u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1839119299, -432959346, 1344760158}, 479333592u, 4230834652u, {1942940599, 2041823627, 836143114, -98519999, 2041880757, 1508686564}, {414968380, -629718910, 2122592145}, 2511877994u, 4193445568u, 8142581u, {-1, 0}, 1945729444u, {-1, 0}, 130u, 225u, 839008971u, 825811750u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-2032499576, 523639309, 1384993526}, 3803069823u, 2235052063u, {-464936510, -566184262, -630862639, 470055150, -265822942, 2079360131}, {125499219, 1804060923, -1048258729}, 917325536u, 1347433176u, 2540184189u, {-1, 0}, 4158567982u, {-1, 0}, 195u, 84u, 3583250972u, 2904590103u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {92604214, 152118631, -1710775143}, 3154299315u, 1135590921u, {968246270, -923363238, 1682399524, -2078865483, -120378011, 847755418}, {1997000784, 750734358, 1652572040}, 3411061552u, 418267467u, 3358485544u, {-1, 0}, 2965811549u, {-1, 0}, 75u, 251u, 1384442320u, 946819055u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-473291802, 1365292957, -1242186028}, 1204340643u, 3098382237u, {580603250, 764425704, 1317613502, 77961761, 1272830961, -455870560}, {-556733229, -1441315914, 240513606}, 3014665032u, 1291217956u, 2938584893u, {-1, 0}, 1356321021u, {-1, 0}, 185u, 180u, 1707566282u, 2727505093u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {241029952, 847553050, 2117181017}, 4071197732u, 2793462770u, {36070573, 415751540, -1907575616, 37989866, -2010901323, 1558482028}, {1615081944, 697769479, -2136670548}, 4049556372u, 2123767362u, 379460941u, {-1, 0}, 1942826262u, {-1, 0}, 1u, 46u, 2613915154u, 4292957109u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1734653630, -942488953, 1875887494}, 2023131417u, 2668250531u, {544702972, -649768232, 282263991, 1818157413, -1104071972, -1791679543}, {416249487, 901995904, -1877138023}, 2708334094u, 2821272536u, 1142745809u, {-1, 0}, 4052903986u, {-1, 0}, 120u, 162u, 4002527930u, 3776208249u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1037192356, -57137561, -222039059}, 461153266u, 1867917843u, {-392692679, -183885423, -1775011667, -571333634, -1472706504, -2032399289}, {-305589683, 1067082797, 283134434}, 576496780u, 1868726954u, 3654056721u, {-1, 0}, 2204137606u, {-1, 0}, {order_attach_circle_units, 0}, {-1, 939528816}, 6, {order_attach_circle_defs, 0}, 3866358394u, 1u, 2202113682u, 2u, 1u, 2892910420u, 1u, {3, 2}, 31785u, 3575336790u, {3, 3}, 5286u, 2793540186u, {1, 3}, 40708u, 4176657413u, {3, 1}, 15409u, 2198715908u, {1, 3}, 43918u, 3920686792u, {3, 1}, 17862u, 3944214480u, 4812746u, 8417297u, 4812746u, 8410641u, 4812746u, 45201u, 4812746u, 26240u, 4812746u, 8400913u, 4812746u, 1680u, 4812746u, 8413889u, 4812746u, 36993u, {order_attach_circle_motion, 256}, {order_attach_circle_motion, 320}, {-1, 0}, {-1, 0}, {257147166, -1720226202, -473361573}, {0, 0, 0}, {0, 0, 0}, {order_attach_circle_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_attach_circle_game, 0}, {order_attach_circle_kinds, 0}, {-1, 939642056}, 0, 1},
    {"seed 15000048", {order_attach_circle_orders, 570}, {order_attach_circle_points, 0}, 2502734662u, 1u, {order_attach_circle_motion, 0}, {order_attach_circle_orders, 114}, {order_attach_circle_orders, 228}, {1008446354, 1682975718, 1152890224}, {order_attach_circle_defs, 2704}, {order_attach_circle_players, 0}, {order_attach_circle_scripts, 0}, {order_attach_circle_orders, 246}, 192u, 8u, 554558148u, 258u, {order_attach_circle_motion, 64}, {-1, 0}, {-1, 0}, {-1989413610, 249598130, -2110978071}, {order_attach_circle_defs, 3380}, {order_attach_circle_players, 256}, {order_attach_circle_scripts, 8}, {order_attach_circle_orders, 132}, 167u, 183u, 1896656362u, 2u, 245u, 2551805504u, 1828505706u, {order_attach_circle_units, 0}, {order_attach_circle_units, 312}, {-1, 0}, {order_attach_circle_orders, 114}, {26132042, 12270371, 13200677}, 378757843u, 602851671u, {-1571892587, 2073402875, -847666130, -964754736, -494458494, -245751431}, {3, 720347830, 161001642}, 4832u, 2255162347u, 0u, {order_attach_circle_orders, 342}, 97850464u, {-1, 0}, 0u, 108u, 1421639328u, 3060429204u, {order_attach_circle_units, 0}, {order_attach_circle_units, 0}, {-1, 0}, {order_attach_circle_orders, 228}, {1473529431, -1861295786, 2355970}, 2530056251u, 2627186974u, {1010617540, 287825110, -1123002232, 1981903496, 1450936496, -891356218}, {1, -1043683842, 1003538372}, 169040u, 3878483225u, 0u, {-1, 0}, 1215484446u, {-1, 0}, 2u, 193u, 3879059309u, 1272895265u, {order_attach_circle_units, 0}, {-1, 0}, {-1, 0}, {order_attach_circle_orders, 342}, {10409882, 2348368, 10895364}, 3704565487u, 457744038u, {454494184, -2035992131, 331589620, -2137024214, 82247191, -1079377115}, {0, 2117020608, -239359221}, 8430752u, 1626514498u, 0u, {-1, 0}, 3139776927u, {-1, 0}, 1u, 158u, 1272652213u, 3528924769u, {-1, 0}, {-1, 0}, {-1, 0}, {order_attach_circle_orders, 456}, {1186744, 423582, 8344348}, 1936197922u, 1002598532u, {-812939315, 1362982644, 59943333, -2107474890, 1904181828, -1478551233}, {3, 494352864, -1289495451}, 5744u, 2162203968u, 0u, {-1, 0}, 4199696484u, {-1, 0}, 2u, 41u, 1375316989u, 4098444860u, {order_attach_circle_units, 0}, {-1, 0}, {-1, 0}, {order_attach_circle_orders, 570}, {16703485, 26996063, 30965179}, 2252597740u, 2495389235u, {-400208818, 1949908888, 713611741, 132071812, 303659027, -1636051618}, {4, 849667687, 1667398451}, 8430097u, 2248707315u, 0u, {-1, 0}, 1698840632u, {-1, 0}, 112u, 194u, 1075980184u, 2666896368u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1661326443, -392950415, 1316562028}, 879145942u, 2711378392u, {2119097835, 462294354, -1633671104, -291186924, -57947177, 1004293327}, {-84195251, -307849420, -683599340}, 1954538165u, 2366231169u, 1550617741u, {-1, 0}, 1918108691u, {-1, 0}, 120u, 245u, 2307001740u, 3461274421u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1339669119, 1784504458, 264517164}, 2839521068u, 3868930529u, {-1806866446, 785665739, 1185076461, -1680857934, 2005092657, -905336317}, {377422151, 1017436140, 1836686528}, 2195178928u, 912189568u, 2191342023u, {-1, 0}, 2434574773u, {-1, 0}, 160u, 15u, 70178528u, 10848953u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1884505536, 74608754, 100580556}, 2660100639u, 1510827256u, {617736593, 630942048, 1583278683, -508775951, -2050495176, 1954213896}, {1694974869, 599851215, 2026161475}, 3992353749u, 1930795251u, 3245901366u, {-1, 0}, 3866883017u, {-1, 0}, 200u, 12u, 3588679291u, 739893007u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-385963373, -2009703195, 921795376}, 729385115u, 1463177326u, {977272979, 1881000698, -518052549, -1297040633, 533804047, 323607623}, {820260039, 451828057, -379115813}, 3123986597u, 1983893269u, 1954035611u, {-1, 0}, 602322206u, {-1, 0}, {order_attach_circle_units, 0}, {-1, 939528816}, 3, {order_attach_circle_defs, 0}, 1763844362u, 1u, 2890822959u, 1u, 0u, 4149748013u, 2u, {2, 1}, 52919u, 2630019827u, {1, 3}, 56826u, 2603955675u, {4, 1}, 6815u, 2867787729u, {3, 4}, 20539u, 3912097254u, {2, 4}, 37478u, 104805459u, {4, 4}, 43913u, 732564337u, 4812746u, 656u, 4812746u, 8398352u, 4812746u, 16913u, 4812746u, 62976u, 4812746u, 53376u, 4812746u, 5648u, 4812746u, 173185u, 4812746u, 8402160u, {order_attach_circle_motion, 256}, {order_attach_circle_motion, 320}, {-1, 0}, {-1, 0}, {-1635766035, -1960425277, 100610652}, {0, 0, 0}, {0, 0, 0}, {order_attach_circle_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_attach_circle_game, 0}, {order_attach_circle_kinds, 0}, {-1, 939642056}, 1, 3},
};
enum OrderAttachCircleCalled : uint8_t { order_attach_circle_calls_alloc, order_attach_circle_calls_free, order_attach_circle_calls_signal, order_attach_circle_calls_drop, order_attach_circle_calls_choose, order_attach_circle_calls_weapon, order_attach_circle_calls_nearby, order_attach_circle_calls_circle, order_attach_circle_calls_ring, order_attach_circle_calls_rect, order_attach_circle_calls_replace, order_attach_circle_calls_piece, order_attach_circle_calls_handler, order_attach_circle_calls_release, order_attach_circle_calls_find, order_attach_circle_calls_start, order_attach_circle_calls_send, order_attach_circle_calls_activity_start, order_attach_circle_calls_activity_walk, order_attach_circle_calls_activity_send, order_attach_circle_calls_kind_name };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OrderAttachCircleCall {
    OrderAttachCircleCalled called{};
    uint8_t argument_count{};
    OrderAttachCircleRef arguments[5]{};
    OrderAttachCircleRef result{};
};
inline constexpr OrderAttachCircleCall order_attach_circle_calls[] = {
    {order_attach_circle_calls_replace, 2, {{order_attach_circle_orders, 114}, {-1, 0}}, {-1, 0}},
    {order_attach_circle_calls_alloc, 1, {{-1, 20}}, {order_attach_circle_goals, 0}},
    {order_attach_circle_calls_circle, 5, {{order_attach_circle_goals, 0}, {order_attach_circle_orders, 570}, {-1, 2659201261}, {-1, 100610652}, {-1, 2502734662}}, {order_attach_circle_goals, 0}},
    {order_attach_circle_calls_replace, 2, {{order_attach_circle_orders, 570}, {order_attach_circle_goals, 0}}, {-1, 0}},
};
// End of reference cases hhwtwxvpmw.
// clang-format on

// clang-format off
// Reference cases, generated: set vkmnpqkpyv, 2 cases. Do not edit by hand.
enum OrderAttachRingBuffer : int8_t { order_attach_ring_units, order_attach_ring_orders, order_attach_ring_game, order_attach_ring_players, order_attach_ring_defs, order_attach_ring_kinds, order_attach_ring_motion, order_attach_ring_points, order_attach_ring_goal_object, order_attach_ring_goals, order_attach_ring_scripts, order_attach_ring_names, order_attach_ring_choices };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OrderAttachRingRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OrderAttachRingCase {
    const char* name{};
    OrderAttachRingRef order{};
    OrderAttachRingRef position{};
    uint32_t radius{};
    uint32_t extra{};
    uint16_t units_u0_slot{};
    OrderAttachRingRef units_u0_motion{};
    OrderAttachRingRef units_u0_node{};
    OrderAttachRingRef units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    OrderAttachRingRef units_u0_def{};
    OrderAttachRingRef units_u0_seat{};
    OrderAttachRingRef units_u0_script{};
    OrderAttachRingRef units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    OrderAttachRingRef units_u1_motion{};
    OrderAttachRingRef units_u1_node{};
    OrderAttachRingRef units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    OrderAttachRingRef units_u1_def{};
    OrderAttachRingRef units_u1_seat{};
    OrderAttachRingRef units_u1_script{};
    OrderAttachRingRef units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    OrderAttachRingRef orders_o1_bound{};
    OrderAttachRingRef orders_o1_target{};
    OrderAttachRingRef orders_o1_link_next{};
    OrderAttachRingRef orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    OrderAttachRingRef orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    OrderAttachRingRef orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    OrderAttachRingRef orders_o2_bound{};
    OrderAttachRingRef orders_o2_target{};
    OrderAttachRingRef orders_o2_link_next{};
    OrderAttachRingRef orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    OrderAttachRingRef orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    OrderAttachRingRef orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    OrderAttachRingRef orders_o3_bound{};
    OrderAttachRingRef orders_o3_target{};
    OrderAttachRingRef orders_o3_link_next{};
    OrderAttachRingRef orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    OrderAttachRingRef orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    OrderAttachRingRef orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    OrderAttachRingRef orders_o4_bound{};
    OrderAttachRingRef orders_o4_target{};
    OrderAttachRingRef orders_o4_link_next{};
    OrderAttachRingRef orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    OrderAttachRingRef orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    OrderAttachRingRef orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    OrderAttachRingRef orders_o5_bound{};
    OrderAttachRingRef orders_o5_target{};
    OrderAttachRingRef orders_o5_link_next{};
    OrderAttachRingRef orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    OrderAttachRingRef orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    OrderAttachRingRef orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    OrderAttachRingRef orders_o6_bound{};
    OrderAttachRingRef orders_o6_target{};
    OrderAttachRingRef orders_o6_link_next{};
    OrderAttachRingRef orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    OrderAttachRingRef orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    OrderAttachRingRef orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    OrderAttachRingRef orders_o7_bound{};
    OrderAttachRingRef orders_o7_target{};
    OrderAttachRingRef orders_o7_link_next{};
    OrderAttachRingRef orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    OrderAttachRingRef orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    OrderAttachRingRef orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    OrderAttachRingRef orders_o8_bound{};
    OrderAttachRingRef orders_o8_target{};
    OrderAttachRingRef orders_o8_link_next{};
    OrderAttachRingRef orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    OrderAttachRingRef orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    OrderAttachRingRef orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    OrderAttachRingRef orders_o9_bound{};
    OrderAttachRingRef orders_o9_target{};
    OrderAttachRingRef orders_o9_link_next{};
    OrderAttachRingRef orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    OrderAttachRingRef orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    OrderAttachRingRef orders_o9_tail_b{};
    OrderAttachRingRef game_unit_begin{};
    OrderAttachRingRef game_unit_end{};
    int32_t game_def_count{};
    OrderAttachRingRef game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    OrderAttachRingRef motion_m0_object{};
    OrderAttachRingRef motion_m1_object{};
    OrderAttachRingRef motion_m0_goal{};
    OrderAttachRingRef motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    OrderAttachRingRef goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    OrderAttachRingRef game_pointer{};
    OrderAttachRingRef kind_table{};
    OrderAttachRingRef kind_table_end{};
    /// Index into order_attach_ring_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OrderAttachRingCase order_attach_ring_cases[] = {
    {"seed 16000049", {order_attach_ring_orders, 228}, {order_attach_ring_points, 0}, 1400856281u, 2887807979u, 257u, {order_attach_ring_motion, 0}, {-1, 0}, {order_attach_ring_orders, 114}, {-683356272, -1737756245, 763539972}, {order_attach_ring_defs, 3380}, {order_attach_ring_players, 0}, {order_attach_ring_scripts, 0}, {order_attach_ring_orders, 132}, 87u, 225u, 1493854920u, 258u, {order_attach_ring_motion, 64}, {-1, 0}, {-1, 0}, {490283124, 532685071, 1742230303}, {order_attach_ring_defs, 0}, {order_attach_ring_players, 256}, {order_attach_ring_scripts, 8}, {-1, 0}, 213u, 49u, 3640919197u, 2u, 146u, 2331390121u, 3498438104u, {order_attach_ring_units, 0}, {order_attach_ring_units, 0}, {-1, 0}, {order_attach_ring_orders, 114}, {16531569, -1795424357, 10635944}, 3154395579u, 2991869922u, {1319785718, -2103030932, 850804649, 1563411464, 276581695, -1566057582}, {4, 99079566, 362491525}, 156320u, 1514960185u, 0u, {-1, 0}, 1233966796u, {-1, 0}, 7u, 72u, 640186201u, 816014458u, {order_attach_ring_units, 0}, {-1, 0}, {-1, 0}, {order_attach_ring_orders, 228}, {5155071, 28191194, -757085941}, 1411981940u, 2090128039u, {1053325607, 209501169, -78112656, -224727237, 1086769189, -1585005500}, {3, 796785910, -1936858009}, 36993u, 738291590u, 0u, {-1, 0}, 1069826238u, {-1, 0}, 120u, 135u, 22873311u, 2567975868u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1939373551, -124658595, -1604737072}, 14572961u, 2787711636u, {704699657, 94199545, 1711739608, 265702966, 67980030, 118052535}, {-1775522984, -1956936200, -2021918390}, 4060768515u, 1516274774u, 396772675u, {-1, 0}, 1053233732u, {-1, 0}, 99u, 189u, 3140301963u, 2855735541u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1293617345, -1402673472, 656616798}, 328290138u, 1966628487u, {-1543979117, 895104854, 94969678, -296140370, 200323480, -1514909607}, {-665610426, -35962501, 729357217}, 162188103u, 1216505830u, 2343182073u, {-1, 0}, 3336438435u, {-1, 0}, 38u, 247u, 1338280176u, 92673085u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {658186269, 606900641, 1963310861}, 2657857951u, 3814495187u, {1442816832, -1821801749, -979182255, 1595865333, -2147285419, -101511151}, {-438386487, -2059912342, -923635136}, 1375474365u, 2798696040u, 3013616294u, {-1, 0}, 1231262428u, {-1, 0}, 64u, 40u, 2305405855u, 1549504082u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1616196646, 485293810, -445836789}, 2728813117u, 3000982765u, {1897454028, 772601692, -1409103153, 1580293154, -1022232072, 2046720527}, {1632103248, 429460870, 1024713682}, 1817833382u, 1678633328u, 4250089921u, {-1, 0}, 3607218804u, {-1, 0}, 51u, 20u, 423964972u, 1400716572u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1862674707, -291005407, -1185553232}, 3183422577u, 1578446153u, {-1942855049, -807359639, -1959713841, 1180309771, -1441526410, 1558302155}, {-833916025, -1488736038, -95709514}, 2604617208u, 579789752u, 566887492u, {-1, 0}, 1226057797u, {-1, 0}, 43u, 185u, 947464887u, 3101114400u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1253990761, 1425229344, -1159962789}, 399761344u, 3914781557u, {1412773833, -1421755569, 422231611, -1823289107, -525492982, 848454924}, {-1203201867, -1064055206, -1841132490}, 3141637972u, 3166774177u, 2384244891u, {-1, 0}, 435441436u, {-1, 0}, 247u, 187u, 1114576887u, 2997178463u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {226049288, 1910318308, 2105018052}, 3384261268u, 3795949862u, {-37551340, 697857348, -1054065316, -1770758657, -1531064230, -932872415}, {-1750273855, 1060001659, 1307115259}, 348212192u, 2316825342u, 4249424794u, {-1, 0}, 947764455u, {-1, 0}, {order_attach_ring_units, 0}, {-1, 939528816}, 5, {order_attach_ring_defs, 0}, 3540947520u, 1u, 3865216361u, 0u, 1u, 3159643057u, 2u, {2, 1}, 36726u, 4067392672u, {4, 3}, 56581u, 837630292u, {3, 3}, 14510u, 3084813912u, {1, 3}, 54890u, 2631017225u, {1, 3}, 20242u, 3919720423u, {2, 3}, 46152u, 3390670925u, 4812746u, 8389777u, 4812746u, 54800u, 4812746u, 8561168u, 4812746u, 8425489u, 4812746u, 8405648u, 4812746u, 8800u, 4812746u, 8414385u, 4812746u, 46096u, {order_attach_ring_motion, 256}, {order_attach_ring_motion, 320}, {-1, 0}, {-1, 0}, {-1553172823, -1701753131, -633513616}, {0, 0, 0}, {0, 0, 0}, {order_attach_ring_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_attach_ring_game, 0}, {order_attach_ring_kinds, 0}, {-1, 939642056}, 0, 1},
    {"seed 16000056", {order_attach_ring_orders, 456}, {order_attach_ring_points, 0}, 988021426u, 3975275147u, 257u, {order_attach_ring_motion, 0}, {order_attach_ring_orders, 114}, {order_attach_ring_orders, 456}, {1679067074, 1769671476, 195848314}, {order_attach_ring_defs, 3380}, {order_attach_ring_players, 0}, {order_attach_ring_scripts, 0}, {order_attach_ring_orders, 474}, 170u, 78u, 2701886065u, 2u, {order_attach_ring_motion, 64}, {-1, 0}, {-1, 0}, {1504924556, 1268484045, 1462072828}, {order_attach_ring_defs, 2028}, {order_attach_ring_players, 256}, {order_attach_ring_scripts, 8}, {order_attach_ring_orders, 588}, 70u, 182u, 1091543334u, 5u, 163u, 1183945348u, 3974919206u, {order_attach_ring_units, 0}, {-1, 0}, {-1, 0}, {order_attach_ring_orders, 114}, {28757578, 12161686, 15578993}, 2023965976u, 269086232u, {-1802115235, 666124066, -1437217206, 1611429636, 863800882, -169250161}, {3, -1909779373, 2021737059}, 17057u, 1875573076u, 0u, {order_attach_ring_orders, 228}, 753681828u, {-1, 0}, 3u, 99u, 2194184053u, 2498335654u, {order_attach_ring_units, 0}, {-1, 0}, {-1, 0}, {order_attach_ring_orders, 228}, {110011304, 20524525, 26123341}, 3633437110u, 2538235077u, {-1584952148, 1381412869, 245110766, 5483038, -686144938, 1967747646}, {5, 1846439102, -794406094}, 8442896u, 375720717u, 0u, {order_attach_ring_orders, 342}, 1469768047u, {-1, 0}, 4u, 106u, 2102909596u, 1183803932u, {order_attach_ring_units, 0}, {order_attach_ring_units, 0}, {-1, 0}, {order_attach_ring_orders, 342}, {29969118, 13249751, 20476722}, 1553169213u, 1298962983u, {455783251, -446805101, -1448375003, -639146654, -1674787033, -1647538909}, {3, 958745490, -1698745191}, 8417889u, 1568688858u, 0u, {-1, 0}, 3485414999u, {-1, 0}, 1u, 169u, 3587089517u, 690740494u, {order_attach_ring_units, 0}, {order_attach_ring_units, 0}, {order_attach_ring_orders, 360}, {order_attach_ring_orders, 456}, {32591037, 24371823, -627277779}, 431597889u, 3198320169u, {-578554406, -1004245882, 2133165020, 613607955, 1137076635, 1348244161}, {1, -1430852970, -1956233756}, 8577697u, 3965105648u, 0u, {-1, 0}, 1744680964u, {-1, 0}, 3u, 227u, 1429919500u, 4105768067u, {-1, 0}, {order_attach_ring_units, 312}, {-1, 0}, {order_attach_ring_orders, 570}, {29992436, 19239351, 30550383}, 1972461144u, 2501140437u, {-1020205854, 708160948, 1877945557, -993201137, 334109705, 1560908732}, {1, 1390633336, -414990882}, 8421600u, 138315274u, 0u, {-1, 0}, 3339379925u, {-1, 0}, 30u, 34u, 4228947062u, 475749529u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1899976483, -525081808, 106956314}, 3536579627u, 1184213516u, {-1990316250, -605821413, 1127900395, -79207368, -271739688, -142478317}, {-377625902, -237600671, 445423884}, 1526836506u, 3136918315u, 2601147333u, {-1, 0}, 3726699644u, {-1, 0}, 203u, 96u, 4093317523u, 2834175895u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {696553913, -842112928, 965636257}, 81741548u, 1817488717u, {-967620653, 2072469607, 1727184866, 282201029, 1694163216, 600265468}, {-91328464, -1518000908, 577710937}, 663319483u, 909967300u, 2436976614u, {-1, 0}, 2936513720u, {-1, 0}, 112u, 39u, 3044937592u, 3870790448u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1897745832, -846061684, 1108922141}, 613621472u, 2930283943u, {1067015817, -1656299251, 1837848190, -271176100, 1772802322, 1117360662}, {1807099163, 1303855281, 294092353}, 933957030u, 2514695049u, 2178884160u, {-1, 0}, 3614769643u, {-1, 0}, 175u, 52u, 767511412u, 1592035996u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {962250151, 1546436432, -1289909037}, 1383751568u, 679623124u, {-1733734648, -1739922900, 1173292363, 226544360, -1889152954, -1731439376}, {1478092537, -65509414, -326587701}, 3286725187u, 2555352596u, 992561426u, {-1, 0}, 1399522039u, {-1, 0}, {order_attach_ring_units, 0}, {-1, 939528816}, 2, {order_attach_ring_defs, 0}, 792380867u, 1u, 1535132422u, 2u, 1u, 116558428u, 1u, {3, 1}, 33852u, 2694648192u, {1, 3}, 34876u, 245695724u, {1, 4}, 16893u, 2475247210u, {3, 1}, 15720u, 2643824780u, {3, 4}, 28363u, 3571251729u, {3, 4}, 51245u, 250761426u, 4812746u, 29760u, 4812746u, 12928u, 4812746u, 8548993u, 4812746u, 8447105u, 4812746u, 8433664u, 4812746u, 9872u, 4812746u, 8414833u, 4812746u, 8426177u, {order_attach_ring_motion, 256}, {order_attach_ring_motion, 320}, {-1, 0}, {-1, 0}, {-315254300, -1624249632, 738763001}, {0, 0, 0}, {0, 0, 0}, {order_attach_ring_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_attach_ring_game, 0}, {order_attach_ring_kinds, 0}, {-1, 939642056}, 1, 3},
};
enum OrderAttachRingCalled : uint8_t { order_attach_ring_calls_alloc, order_attach_ring_calls_free, order_attach_ring_calls_signal, order_attach_ring_calls_drop, order_attach_ring_calls_choose, order_attach_ring_calls_weapon, order_attach_ring_calls_nearby, order_attach_ring_calls_circle, order_attach_ring_calls_ring, order_attach_ring_calls_rect, order_attach_ring_calls_replace, order_attach_ring_calls_piece, order_attach_ring_calls_handler, order_attach_ring_calls_release, order_attach_ring_calls_find, order_attach_ring_calls_start, order_attach_ring_calls_send, order_attach_ring_calls_activity_start, order_attach_ring_calls_activity_walk, order_attach_ring_calls_activity_send, order_attach_ring_calls_kind_name };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OrderAttachRingCall {
    OrderAttachRingCalled called{};
    uint8_t argument_count{};
    OrderAttachRingRef arguments[6]{};
    OrderAttachRingRef result{};
};
inline constexpr OrderAttachRingCall order_attach_ring_calls[] = {
    {order_attach_ring_calls_replace, 2, {{order_attach_ring_orders, 228}, {-1, 0}}, {-1, 0}},
    {order_attach_ring_calls_alloc, 1, {{-1, 24}}, {order_attach_ring_goals, 0}},
    {order_attach_ring_calls_ring, 6, {{order_attach_ring_goals, 0}, {order_attach_ring_orders, 456}, {-1, 3979712996}, {-1, 738763001}, {-1, 988021426}, {-1, 3975275147}}, {order_attach_ring_goals, 0}},
    {order_attach_ring_calls_replace, 2, {{order_attach_ring_orders, 456}, {order_attach_ring_goals, 0}}, {-1, 0}},
};
// End of reference cases vkmnpqkpyv.
// clang-format on

// clang-format off
// Reference cases, generated: set rkrwsxzkjy, 2 cases. Do not edit by hand.
enum OrderAttachRectBuffer : int8_t { order_attach_rect_units, order_attach_rect_orders, order_attach_rect_game, order_attach_rect_players, order_attach_rect_defs, order_attach_rect_kinds, order_attach_rect_motion, order_attach_rect_points, order_attach_rect_goal_object, order_attach_rect_goals, order_attach_rect_scripts, order_attach_rect_names, order_attach_rect_choices };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OrderAttachRectRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OrderAttachRectCase {
    const char* name{};
    OrderAttachRectRef order{};
    uint32_t first{};
    uint32_t second{};
    uint16_t units_u0_slot{};
    OrderAttachRectRef units_u0_motion{};
    OrderAttachRectRef units_u0_node{};
    OrderAttachRectRef units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    OrderAttachRectRef units_u0_def{};
    OrderAttachRectRef units_u0_seat{};
    OrderAttachRectRef units_u0_script{};
    OrderAttachRectRef units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    OrderAttachRectRef units_u1_motion{};
    OrderAttachRectRef units_u1_node{};
    OrderAttachRectRef units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    OrderAttachRectRef units_u1_def{};
    OrderAttachRectRef units_u1_seat{};
    OrderAttachRectRef units_u1_script{};
    OrderAttachRectRef units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    OrderAttachRectRef orders_o1_bound{};
    OrderAttachRectRef orders_o1_target{};
    OrderAttachRectRef orders_o1_link_next{};
    OrderAttachRectRef orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    OrderAttachRectRef orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    OrderAttachRectRef orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    OrderAttachRectRef orders_o2_bound{};
    OrderAttachRectRef orders_o2_target{};
    OrderAttachRectRef orders_o2_link_next{};
    OrderAttachRectRef orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    OrderAttachRectRef orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    OrderAttachRectRef orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    OrderAttachRectRef orders_o3_bound{};
    OrderAttachRectRef orders_o3_target{};
    OrderAttachRectRef orders_o3_link_next{};
    OrderAttachRectRef orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    OrderAttachRectRef orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    OrderAttachRectRef orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    OrderAttachRectRef orders_o4_bound{};
    OrderAttachRectRef orders_o4_target{};
    OrderAttachRectRef orders_o4_link_next{};
    OrderAttachRectRef orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    OrderAttachRectRef orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    OrderAttachRectRef orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    OrderAttachRectRef orders_o5_bound{};
    OrderAttachRectRef orders_o5_target{};
    OrderAttachRectRef orders_o5_link_next{};
    OrderAttachRectRef orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    OrderAttachRectRef orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    OrderAttachRectRef orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    OrderAttachRectRef orders_o6_bound{};
    OrderAttachRectRef orders_o6_target{};
    OrderAttachRectRef orders_o6_link_next{};
    OrderAttachRectRef orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    OrderAttachRectRef orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    OrderAttachRectRef orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    OrderAttachRectRef orders_o7_bound{};
    OrderAttachRectRef orders_o7_target{};
    OrderAttachRectRef orders_o7_link_next{};
    OrderAttachRectRef orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    OrderAttachRectRef orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    OrderAttachRectRef orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    OrderAttachRectRef orders_o8_bound{};
    OrderAttachRectRef orders_o8_target{};
    OrderAttachRectRef orders_o8_link_next{};
    OrderAttachRectRef orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    OrderAttachRectRef orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    OrderAttachRectRef orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    OrderAttachRectRef orders_o9_bound{};
    OrderAttachRectRef orders_o9_target{};
    OrderAttachRectRef orders_o9_link_next{};
    OrderAttachRectRef orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    OrderAttachRectRef orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    OrderAttachRectRef orders_o9_tail_b{};
    OrderAttachRectRef game_unit_begin{};
    OrderAttachRectRef game_unit_end{};
    int32_t game_def_count{};
    OrderAttachRectRef game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    OrderAttachRectRef motion_m0_object{};
    OrderAttachRectRef motion_m1_object{};
    OrderAttachRectRef motion_m0_goal{};
    OrderAttachRectRef motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    OrderAttachRectRef goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    OrderAttachRectRef game_pointer{};
    OrderAttachRectRef kind_table{};
    OrderAttachRectRef kind_table_end{};
    /// Index into order_attach_rect_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OrderAttachRectCase order_attach_rect_cases[] = {
    {"seed 17000056", {order_attach_rect_orders, 228}, 2657465936u, 1029432039u, 1u, {order_attach_rect_motion, 0}, {-1, 0}, {order_attach_rect_orders, 228}, {804216769, 1190438026, -1630258504}, {order_attach_rect_defs, 3380}, {order_attach_rect_players, 0}, {order_attach_rect_scripts, 0}, {-1, 0}, 66u, 230u, 420440729u, 258u, {order_attach_rect_motion, 64}, {-1, 0}, {-1, 0}, {1491641899, -913184867, 1495636140}, {order_attach_rect_defs, 0}, {order_attach_rect_players, 256}, {order_attach_rect_scripts, 8}, {-1, 0}, 235u, 21u, 553881238u, 2u, 20u, 2991898272u, 2509578336u, {-1, 0}, {-1, 0}, {-1, 0}, {order_attach_rect_orders, 114}, {1255960, 777047869, 9201123}, 3313130299u, 1303575189u, {1323970373, 1800655428, 846201833, 1940547343, -700936726, 925920040}, {2, -1068671429, 449541182}, 8406032u, 4069450338u, 0u, {-1, 0}, 4136899939u, {-1, 0}, 1u, 135u, 1653587233u, 810623284u, {order_attach_rect_units, 0}, {-1, 0}, {-1, 0}, {order_attach_rect_orders, 228}, {303307, 32513518, -1294098158}, 3640897485u, 867266480u, {-693406989, -1503879255, -2137191715, 420609534, -211027063, 256453892}, {2, -2096350728, -2108405823}, 143473u, 1296325206u, 0u, {-1, 0}, 131191665u, {-1, 0}, 6u, 130u, 2923561448u, 563735669u, {-1, 0}, {-1, 0}, {-1, 0}, {order_attach_rect_orders, 342}, {27786724, 26989579, 19780314}, 4239374273u, 1084608426u, {-749825214, 637315569, -1466375280, 700286277, -1145548753, -2046757167}, {2, -1305269, -705939767}, 8442929u, 2045393475u, 0u, {-1, 0}, 3941263186u, {-1, 0}, 252u, 90u, 3313180068u, 2134251171u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {27730450, 1497828576, -1548664531}, 4177541127u, 1041516519u, {1811377907, 1124135175, -114832009, 296520531, -1743532752, -687734614}, {1979084545, -1160482230, -1489491836}, 3879193488u, 3606926066u, 3905337539u, {-1, 0}, 3288736428u, {-1, 0}, 37u, 148u, 399143934u, 1862695844u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1373120451, -248903923, -2001468696}, 365548828u, 3257014153u, {-1698853920, 1408392704, 511185209, -1749492266, 206119223, 630551808}, {-309124134, -1259552018, -1164737930}, 2440676376u, 2527628357u, 1663931765u, {-1, 0}, 3790138164u, {-1, 0}, 19u, 132u, 2524544305u, 2185181726u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-890905440, 1598908184, -2039625937}, 4019139851u, 753164828u, {-1269695569, -273704547, -1894068813, 53746245, -1880902373, -782917925}, {861355036, 1313740982, 642473306}, 4058468074u, 528112663u, 3421133579u, {-1, 0}, 2447643278u, {-1, 0}, 212u, 142u, 3365106698u, 1683916643u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {585439866, -1259778225, 1025300527}, 1697910595u, 2136979597u, {-2121938454, 799679350, 324928532, -1472113990, -1059314287, -911551642}, {-351466971, 58224417, -585808497}, 3241637117u, 3669009929u, 5097233u, {-1, 0}, 2908279686u, {-1, 0}, 82u, 7u, 1120070289u, 3985141369u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-392104678, 913968507, -1921022799}, 3235566309u, 3393309542u, {-1769788176, -1866990914, -1813928818, 1232523766, -96251374, -1876289454}, {-1222243966, -1260903511, -1526324193}, 1362849661u, 2790192119u, 2117456399u, {-1, 0}, 1258182293u, {-1, 0}, 227u, 80u, 3031398400u, 776335159u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-406087130, 91036737, 2051574099}, 121192610u, 3398431156u, {-1550575896, 141152204, 60471172, -131482863, 640969268, -987410899}, {-251931651, -637345441, 1124141867}, 787421497u, 1958978685u, 164400955u, {-1, 0}, 2640299758u, {-1, 0}, {order_attach_rect_units, 0}, {-1, 939528816}, 6, {order_attach_rect_defs, 0}, 844850622u, 1u, 2687857445u, 2u, 1u, 3227042228u, 2u, {1, 4}, 61082u, 3584794083u, {2, 1}, 57488u, 1708805947u, {4, 4}, 37430u, 3936028610u, {1, 2}, 53919u, 3980255848u, {4, 1}, 16770u, 3451750311u, {3, 2}, 24430u, 886385595u, 4812746u, 32880u, 4812746u, 8388657u, 4812746u, 24721u, 4812746u, 38417u, 4812746u, 8393232u, 4812746u, 159888u, 4812746u, 30224u, 4812746u, 8550000u, {order_attach_rect_motion, 256}, {order_attach_rect_motion, 320}, {-1, 0}, {-1, 0}, {1012102673, 12489849, -1811254975}, {0, 0, 0}, {0, 0, 0}, {order_attach_rect_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_attach_rect_game, 0}, {order_attach_rect_kinds, 0}, {-1, 939642056}, 0, 1},
    {"seed 17000064", {order_attach_rect_orders, 114}, 3182229740u, 1956405044u, 257u, {-1, 0}, {-1, 0}, {-1, 0}, {193410940, 1081145544, -1303168772}, {order_attach_rect_defs, 2704}, {order_attach_rect_players, 0}, {order_attach_rect_scripts, 0}, {order_attach_rect_orders, 132}, 13u, 155u, 2969937997u, 258u, {order_attach_rect_motion, 64}, {-1, 0}, {-1, 0}, {-721959136, -1368787959, -1912925219}, {order_attach_rect_defs, 3380}, {order_attach_rect_players, 256}, {order_attach_rect_scripts, 8}, {-1, 0}, 122u, 254u, 1493172354u, 5u, 238u, 220673196u, 2649419733u, {order_attach_rect_units, 0}, {order_attach_rect_units, 0}, {-1, 0}, {order_attach_rect_orders, 114}, {17606778, 14766464, -2110220735}, 2398042393u, 1346998815u, {591536218, -1906103234, -1753767860, 213659539, -1601213004, -369054168}, {0, -1212915171, 1158423334}, 61648u, 3656583191u, 0u, {-1, 0}, 2798074255u, {-1, 0}, 255u, 140u, 2419698690u, 311321886u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {462719752, -733216718, -586733321}, 992168859u, 407917779u, {1267567478, -1501169945, 326779819, 988728236, -1862502847, -658542021}, {-369548889, 1954107233, -281185077}, 1965209401u, 1534418363u, 3901423258u, {-1, 0}, 1550140406u, {-1, 0}, 155u, 64u, 1792074802u, 3162864697u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1934156472, -1931119657, 1903153560}, 3771601654u, 1888007294u, {-1494243107, 762316231, -1797875901, -2115739684, 1239711923, -408746742}, {1732433899, -1974825036, -1406128342}, 2473739200u, 3125798629u, 2499792940u, {-1, 0}, 2981530993u, {-1, 0}, 221u, 213u, 1871729593u, 3641665546u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1245154387, -871612397, -976338796}, 3057912122u, 3674801131u, {-1778920335, -2143176083, 1451523211, -71602143, 576472382, -176039901}, {507392833, -761687510, -79107388}, 605233228u, 1128958049u, 1519552770u, {-1, 0}, 2112575419u, {-1, 0}, 149u, 81u, 893461973u, 780806184u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {443326479, 1137565721, 102318142}, 3989598481u, 505576486u, {1702103637, 1676005642, -514113304, -1585017557, 1952019066, 416674129}, {2031077358, -1078286857, -1954398507}, 1195894745u, 3425688295u, 3642165918u, {-1, 0}, 819855676u, {-1, 0}, 64u, 87u, 2352034233u, 3939423226u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {645988322, 384354524, -241521787}, 966879216u, 3199387327u, {718267437, 521129480, 1058607247, -1139327125, 615784534, -1217875671}, {-1997148049, -369530509, 1580861464}, 4162451204u, 433822584u, 1008822882u, {-1, 0}, 1019836500u, {-1, 0}, 21u, 250u, 330608506u, 1294870199u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1226257621, 1580360013, 1365426240}, 607279701u, 2153869513u, {1635318101, -1273058820, 1157772524, 1885933891, 443175939, 1302958774}, {-2146253719, -881947418, 1153069695}, 1413969829u, 3972191612u, 2077017866u, {-1, 0}, 2257790236u, {-1, 0}, 132u, 249u, 3166747041u, 3580708667u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-859232706, -371403495, 478566502}, 651462595u, 1941644917u, {-104582097, -1753441681, -2111932777, -715477295, -1869013839, -756825098}, {-113802824, 688923192, -2018400525}, 3734796228u, 1560224054u, 2750289434u, {-1, 0}, 1149351692u, {-1, 0}, 188u, 247u, 2629580887u, 1835820044u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-597750854, -1742540562, 30748113}, 696558374u, 31950614u, {-777859820, -2013189228, 51140749, -1951781661, 150164728, 803265550}, {-1203650050, -1883866655, 1371884836}, 4099380116u, 3263627334u, 1937109281u, {-1, 0}, 1734821545u, {-1, 0}, {order_attach_rect_units, 0}, {-1, 939528816}, 6, {order_attach_rect_defs, 0}, 3105039259u, 1u, 168561261u, 1u, 0u, 1605690654u, 2u, {2, 1}, 460u, 2717898293u, {4, 2}, 39744u, 3915435252u, {3, 1}, 2830u, 1295603138u, {1, 1}, 17003u, 660912497u, {3, 3}, 30775u, 817362772u, {2, 1}, 2536u, 2467682119u, 4812746u, 140001u, 4812746u, 13937u, 4812746u, 8533633u, 4812746u, 8390321u, 4812746u, 57937u, 4812746u, 8566337u, 4812746u, 29825u, 4812746u, 8426624u, {order_attach_rect_motion, 256}, {order_attach_rect_motion, 320}, {-1, 0}, {-1, 0}, {-1156432644, 1832228346, 786300383}, {0, 0, 0}, {0, 0, 0}, {order_attach_rect_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_attach_rect_game, 0}, {order_attach_rect_kinds, 0}, {-1, 939642056}, 1, 3},
};
enum OrderAttachRectCalled : uint8_t { order_attach_rect_calls_alloc, order_attach_rect_calls_free, order_attach_rect_calls_signal, order_attach_rect_calls_drop, order_attach_rect_calls_choose, order_attach_rect_calls_weapon, order_attach_rect_calls_nearby, order_attach_rect_calls_circle, order_attach_rect_calls_ring, order_attach_rect_calls_rect, order_attach_rect_calls_replace, order_attach_rect_calls_piece, order_attach_rect_calls_handler, order_attach_rect_calls_release, order_attach_rect_calls_find, order_attach_rect_calls_start, order_attach_rect_calls_send, order_attach_rect_calls_activity_start, order_attach_rect_calls_activity_walk, order_attach_rect_calls_activity_send, order_attach_rect_calls_kind_name };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OrderAttachRectCall {
    OrderAttachRectCalled called{};
    uint8_t argument_count{};
    OrderAttachRectRef arguments[4]{};
    OrderAttachRectRef result{};
};
inline constexpr OrderAttachRectCall order_attach_rect_calls[] = {
    {order_attach_rect_calls_replace, 2, {{order_attach_rect_orders, 228}, {-1, 0}}, {-1, 0}},
    {order_attach_rect_calls_alloc, 1, {{-1, 24}}, {order_attach_rect_goals, 0}},
    {order_attach_rect_calls_rect, 4, {{order_attach_rect_goals, 0}, {order_attach_rect_orders, 114}, {-1, 3182229740}, {-1, 1956405044}}, {order_attach_rect_goals, 0}},
    {order_attach_rect_calls_replace, 2, {{order_attach_rect_orders, 114}, {order_attach_rect_goals, 0}}, {-1, 0}},
};
// End of reference cases rkrwsxzkjy.
// clang-format on

// clang-format off
// Reference cases, generated: set rngpsjkmth, 1 case. Do not edit by hand.
enum SimScriptStartBuildingBuffer : int8_t { sim_script_start_building_units, sim_script_start_building_orders, sim_script_start_building_game, sim_script_start_building_players, sim_script_start_building_defs, sim_script_start_building_kinds, sim_script_start_building_motion, sim_script_start_building_points, sim_script_start_building_goal_object, sim_script_start_building_goals, sim_script_start_building_scripts, sim_script_start_building_names, sim_script_start_building_choices };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SimScriptStartBuildingRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SimScriptStartBuildingCase {
    const char* name{};
    SimScriptStartBuildingRef unit{};
    SimScriptStartBuildingRef order{};
    uint32_t word{};
    uint16_t units_u0_slot{};
    SimScriptStartBuildingRef units_u0_motion{};
    SimScriptStartBuildingRef units_u0_node{};
    SimScriptStartBuildingRef units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    SimScriptStartBuildingRef units_u0_def{};
    SimScriptStartBuildingRef units_u0_seat{};
    SimScriptStartBuildingRef units_u0_script{};
    SimScriptStartBuildingRef units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    SimScriptStartBuildingRef units_u1_motion{};
    SimScriptStartBuildingRef units_u1_node{};
    SimScriptStartBuildingRef units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    SimScriptStartBuildingRef units_u1_def{};
    SimScriptStartBuildingRef units_u1_seat{};
    SimScriptStartBuildingRef units_u1_script{};
    SimScriptStartBuildingRef units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    SimScriptStartBuildingRef orders_o1_bound{};
    SimScriptStartBuildingRef orders_o1_target{};
    SimScriptStartBuildingRef orders_o1_link_next{};
    SimScriptStartBuildingRef orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    SimScriptStartBuildingRef orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    SimScriptStartBuildingRef orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    SimScriptStartBuildingRef orders_o2_bound{};
    SimScriptStartBuildingRef orders_o2_target{};
    SimScriptStartBuildingRef orders_o2_link_next{};
    SimScriptStartBuildingRef orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    SimScriptStartBuildingRef orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    SimScriptStartBuildingRef orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    SimScriptStartBuildingRef orders_o3_bound{};
    SimScriptStartBuildingRef orders_o3_target{};
    SimScriptStartBuildingRef orders_o3_link_next{};
    SimScriptStartBuildingRef orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    SimScriptStartBuildingRef orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    SimScriptStartBuildingRef orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    SimScriptStartBuildingRef orders_o4_bound{};
    SimScriptStartBuildingRef orders_o4_target{};
    SimScriptStartBuildingRef orders_o4_link_next{};
    SimScriptStartBuildingRef orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    SimScriptStartBuildingRef orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    SimScriptStartBuildingRef orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    SimScriptStartBuildingRef orders_o5_bound{};
    SimScriptStartBuildingRef orders_o5_target{};
    SimScriptStartBuildingRef orders_o5_link_next{};
    SimScriptStartBuildingRef orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    SimScriptStartBuildingRef orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    SimScriptStartBuildingRef orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    SimScriptStartBuildingRef orders_o6_bound{};
    SimScriptStartBuildingRef orders_o6_target{};
    SimScriptStartBuildingRef orders_o6_link_next{};
    SimScriptStartBuildingRef orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    SimScriptStartBuildingRef orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    SimScriptStartBuildingRef orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    SimScriptStartBuildingRef orders_o7_bound{};
    SimScriptStartBuildingRef orders_o7_target{};
    SimScriptStartBuildingRef orders_o7_link_next{};
    SimScriptStartBuildingRef orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    SimScriptStartBuildingRef orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    SimScriptStartBuildingRef orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    SimScriptStartBuildingRef orders_o8_bound{};
    SimScriptStartBuildingRef orders_o8_target{};
    SimScriptStartBuildingRef orders_o8_link_next{};
    SimScriptStartBuildingRef orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    SimScriptStartBuildingRef orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    SimScriptStartBuildingRef orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    SimScriptStartBuildingRef orders_o9_bound{};
    SimScriptStartBuildingRef orders_o9_target{};
    SimScriptStartBuildingRef orders_o9_link_next{};
    SimScriptStartBuildingRef orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    SimScriptStartBuildingRef orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    SimScriptStartBuildingRef orders_o9_tail_b{};
    SimScriptStartBuildingRef game_unit_begin{};
    SimScriptStartBuildingRef game_unit_end{};
    int32_t game_def_count{};
    SimScriptStartBuildingRef game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    SimScriptStartBuildingRef motion_m0_object{};
    SimScriptStartBuildingRef motion_m1_object{};
    SimScriptStartBuildingRef motion_m0_goal{};
    SimScriptStartBuildingRef motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    SimScriptStartBuildingRef goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    SimScriptStartBuildingRef game_pointer{};
    SimScriptStartBuildingRef kind_table{};
    SimScriptStartBuildingRef kind_table_end{};
    /// Index into sim_script_start_building_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sim_script_start_building_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SimScriptStartBuildingCase sim_script_start_building_cases[] = {
    {"seed 19000067", {sim_script_start_building_units, 0}, {sim_script_start_building_orders, 114}, 42995u, 257u, {sim_script_start_building_motion, 0}, {-1, 0}, {-1, 0}, {-1314240261, -299908991, -671966394}, {sim_script_start_building_defs, 676}, {sim_script_start_building_players, 0}, {sim_script_start_building_scripts, 0}, {-1, 0}, 185u, 102u, 1896507976u, 258u, {sim_script_start_building_motion, 64}, {-1, 0}, {-1, 0}, {1806001320, 556851504, -1614214949}, {sim_script_start_building_defs, 1352}, {sim_script_start_building_players, 256}, {sim_script_start_building_scripts, 8}, {-1, 0}, 21u, 176u, 3641336888u, 6u, 1u, 4231760437u, 584121835u, {-1, 0}, {-1, 0}, {-1, 0}, {sim_script_start_building_orders, 114}, {29597345, 1478755, 6296067}, 4130425211u, 1020696692u, {349543576, 1335830619, -132661455, -238910999, -1644047402, 722697355}, {4, 1856430480, -536632422}, 38112u, 2043956726u, 0u, {-1, 0}, 4248063395u, {-1, 0}, 58u, 205u, 3989461653u, 1972212473u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1032385296, 1589034565, -1498085958}, 3326775771u, 440846211u, {-1804722728, -1384910734, -1127817140, 2032489803, -1576547027, 803889020}, {-457686338, 1896967657, -920644513}, 3201933514u, 3537113322u, 1239837006u, {-1, 0}, 489852425u, {-1, 0}, 112u, 150u, 2193595909u, 1587532282u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {817411818, -354853160, -515508871}, 2729814796u, 3981458470u, {-1337614132, -1881637214, -2122077660, 1814911143, 537050203, -2034953089}, {-1553585630, -1570144429, 1038642130}, 584335611u, 4087727710u, 648699593u, {-1, 0}, 3273279088u, {-1, 0}, 218u, 221u, 471455079u, 4027703709u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1214699020, -968559425, 1119101462}, 405187789u, 2052204626u, {-732526530, -1351083946, 572736399, 152166, 60317537, 117116987}, {-76281115, 1060792785, 839805681}, 357998201u, 362970005u, 13511005u, {-1, 0}, 2035850831u, {-1, 0}, 231u, 165u, 917830224u, 2519432015u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-786556370, 1495380835, -2030994331}, 2261554107u, 2210710822u, {2002852438, -782895069, -1536930197, -1735512225, -237380531, -2142030395}, {999764144, 1839894640, -885687326}, 3983028486u, 2186809570u, 2294679744u, {-1, 0}, 1914415567u, {-1, 0}, 158u, 114u, 3897687057u, 765806840u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {335240709, 2135130392, -479177816}, 3382821482u, 3430131996u, {-1822506188, 741651368, -226738296, -1003639666, 1178000976, 577668462}, {-1432044049, -1640943869, -1041018997}, 2823621322u, 731743808u, 4058822314u, {-1, 0}, 2147574774u, {-1, 0}, 233u, 7u, 83957631u, 3660739976u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {82101993, 453817941, 889996918}, 93964919u, 2788276124u, {-2003992483, 675397598, -386633629, -1174650625, 227850702, -821319784}, {-991447324, 1969148121, 1206994971}, 2964452130u, 1416330568u, 1133409673u, {-1, 0}, 719155670u, {-1, 0}, 5u, 89u, 1456888851u, 937043353u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {508475789, -426714254, 1109546029}, 475660222u, 1449911113u, {1784160072, 1603557776, 1080052643, 1804986889, 205556995, -1577280109}, {2073195060, -1890979042, -1805182229}, 2423418806u, 1830612980u, 3969967909u, {-1, 0}, 4173586407u, {-1, 0}, 120u, 231u, 4149759914u, 721645436u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1686811318, 1767805092, -771494623}, 1532282034u, 3147714355u, {1031460847, -1754824276, -1928039771, 1801106341, -1729123470, -574985230}, {-2008542832, -986660595, 2133917477}, 2052687535u, 453263049u, 125256775u, {-1, 0}, 268805304u, {-1, 0}, {sim_script_start_building_units, 0}, {-1, 939528816}, 1, {sim_script_start_building_defs, 0}, 31807650u, 1u, 1111426056u, 2u, 1u, 2344996605u, 1u, {2, 2}, 47389u, 1901365744u, {2, 4}, 6906u, 637774254u, {1, 1}, 13964u, 3451118454u, {1, 2}, 40046u, 2784835069u, {4, 1}, 24039u, 3000994005u, {2, 2}, 4422u, 2129542777u, 4812746u, 26128u, 4812746u, 8434705u, 4812746u, 8578113u, 4812746u, 22193u, 4812746u, 61585u, 4812746u, 181281u, 4812746u, 8430225u, 4812746u, 8422033u, {sim_script_start_building_motion, 256}, {sim_script_start_building_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {sim_script_start_building_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {sim_script_start_building_game, 0}, {sim_script_start_building_kinds, 0}, {-1, 939642056}, 0, 1, 0, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SimScriptStartBuildingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SimScriptStartBuildingChange sim_script_start_building_changes[] = {
    {sim_script_start_building_orders, 206, 0x20},
};
enum SimScriptStartBuildingCalled : uint8_t { sim_script_start_building_calls_alloc, sim_script_start_building_calls_free, sim_script_start_building_calls_signal, sim_script_start_building_calls_drop, sim_script_start_building_calls_choose, sim_script_start_building_calls_weapon, sim_script_start_building_calls_nearby, sim_script_start_building_calls_circle, sim_script_start_building_calls_ring, sim_script_start_building_calls_rect, sim_script_start_building_calls_replace, sim_script_start_building_calls_piece, sim_script_start_building_calls_handler, sim_script_start_building_calls_release, sim_script_start_building_calls_find, sim_script_start_building_calls_start, sim_script_start_building_calls_send, sim_script_start_building_calls_activity_start, sim_script_start_building_calls_activity_walk, sim_script_start_building_calls_activity_send, sim_script_start_building_calls_kind_name };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SimScriptStartBuildingCall {
    SimScriptStartBuildingCalled called{};
    uint8_t argument_count{};
    SimScriptStartBuildingRef arguments[9]{};
    SimScriptStartBuildingRef result{};
};
inline constexpr SimScriptStartBuildingCall sim_script_start_building_calls[] = {
    {sim_script_start_building_calls_find, 2, {{sim_script_start_building_scripts, 0}, {-3, 0}}, {-1, 3374085754}},
    {sim_script_start_building_calls_start, 9, {{sim_script_start_building_scripts, 0}, {-1, 3374085754}, {-1, 0}, {-1, 0}, {-1, 2}, {-1, 42995}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_script_start_building_calls_send, 7, {{sim_script_start_building_units, 0}, {-1, 3374085754}, {-1, 2}, {-1, 42995}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases rngpsjkmth.
// clang-format on

// clang-format off
// Reference cases, generated: set kjrswmpgsy, 3 cases. Do not edit by hand.
enum OrderDestroyBuffer : int8_t { order_destroy_units, order_destroy_orders, order_destroy_game, order_destroy_players, order_destroy_defs, order_destroy_kinds, order_destroy_motion, order_destroy_points, order_destroy_goal_object, order_destroy_goals, order_destroy_scripts, order_destroy_names, order_destroy_choices };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OrderDestroyRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OrderDestroyCase {
    const char* name{};
    OrderDestroyRef order{};
    uint16_t units_u0_slot{};
    OrderDestroyRef units_u0_motion{};
    OrderDestroyRef units_u0_node{};
    OrderDestroyRef units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    OrderDestroyRef units_u0_def{};
    OrderDestroyRef units_u0_seat{};
    OrderDestroyRef units_u0_script{};
    OrderDestroyRef units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    OrderDestroyRef units_u1_motion{};
    OrderDestroyRef units_u1_node{};
    OrderDestroyRef units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    OrderDestroyRef units_u1_def{};
    OrderDestroyRef units_u1_seat{};
    OrderDestroyRef units_u1_script{};
    OrderDestroyRef units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    OrderDestroyRef orders_o1_bound{};
    OrderDestroyRef orders_o1_target{};
    OrderDestroyRef orders_o1_link_next{};
    OrderDestroyRef orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    OrderDestroyRef orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    OrderDestroyRef orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    OrderDestroyRef orders_o2_bound{};
    OrderDestroyRef orders_o2_target{};
    OrderDestroyRef orders_o2_link_next{};
    OrderDestroyRef orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    OrderDestroyRef orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    OrderDestroyRef orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    OrderDestroyRef orders_o3_bound{};
    OrderDestroyRef orders_o3_target{};
    OrderDestroyRef orders_o3_link_next{};
    OrderDestroyRef orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    OrderDestroyRef orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    OrderDestroyRef orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    OrderDestroyRef orders_o4_bound{};
    OrderDestroyRef orders_o4_target{};
    OrderDestroyRef orders_o4_link_next{};
    OrderDestroyRef orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    OrderDestroyRef orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    OrderDestroyRef orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    OrderDestroyRef orders_o5_bound{};
    OrderDestroyRef orders_o5_target{};
    OrderDestroyRef orders_o5_link_next{};
    OrderDestroyRef orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    OrderDestroyRef orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    OrderDestroyRef orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    OrderDestroyRef orders_o6_bound{};
    OrderDestroyRef orders_o6_target{};
    OrderDestroyRef orders_o6_link_next{};
    OrderDestroyRef orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    OrderDestroyRef orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    OrderDestroyRef orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    OrderDestroyRef orders_o7_bound{};
    OrderDestroyRef orders_o7_target{};
    OrderDestroyRef orders_o7_link_next{};
    OrderDestroyRef orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    OrderDestroyRef orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    OrderDestroyRef orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    OrderDestroyRef orders_o8_bound{};
    OrderDestroyRef orders_o8_target{};
    OrderDestroyRef orders_o8_link_next{};
    OrderDestroyRef orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    OrderDestroyRef orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    OrderDestroyRef orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    OrderDestroyRef orders_o9_bound{};
    OrderDestroyRef orders_o9_target{};
    OrderDestroyRef orders_o9_link_next{};
    OrderDestroyRef orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    OrderDestroyRef orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    OrderDestroyRef orders_o9_tail_b{};
    OrderDestroyRef game_unit_begin{};
    OrderDestroyRef game_unit_end{};
    int32_t game_def_count{};
    OrderDestroyRef game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    OrderDestroyRef motion_m0_object{};
    OrderDestroyRef motion_m1_object{};
    OrderDestroyRef motion_m0_goal{};
    OrderDestroyRef motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    OrderDestroyRef goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    OrderDestroyRef game_pointer{};
    OrderDestroyRef kind_table{};
    OrderDestroyRef kind_table_end{};
    /// Index into order_destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into order_destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OrderDestroyCase order_destroy_cases[] = {
    {"seed 23000069", {order_destroy_orders, 228}, 257u, {order_destroy_motion, 0}, {order_destroy_orders, 228}, {order_destroy_orders, 114}, {-1212591283, 667355397, 438207670}, {order_destroy_defs, 0}, {order_destroy_players, 0}, {order_destroy_scripts, 0}, {order_destroy_orders, 474}, 57u, 82u, 3372516678u, 258u, {order_destroy_motion, 64}, {-1, 0}, {-1, 0}, {-2027042013, -142658329, 764960470}, {order_destroy_defs, 676}, {order_destroy_players, 256}, {order_destroy_scripts, 8}, {order_destroy_orders, 246}, 232u, 26u, 688818472u, 1u, 185u, 2282680204u, 3927436051u, {order_destroy_units, 0}, {-1, 0}, {-1, 0}, {order_destroy_orders, 114}, {20788581, 22212865, 1146176193}, 3978546277u, 21749874u, {-705280816, -1327167834, 369629566, -1310871987, -2037021529, -164721849}, {4, -2085148378, -1259825265}, 177377u, 4218776717u, 0u, {order_destroy_orders, 342}, 2323126303u, {-1, 0}, 5u, 4u, 2781481059u, 2081233474u, {order_destroy_units, 0}, {order_destroy_units, 312}, {-1, 0}, {order_destroy_orders, 228}, {-1658127505, 5011041, 32136171}, 2514422896u, 4269276504u, {977488758, 916061920, 570077698, -2132544961, 707379405, 1413305205}, {4, -269612112, -40139908}, 62528u, 2788032674u, 30583u, {-1, 0}, 2708735071u, {order_destroy_goal_object, 0}, 7u, 21u, 1001213812u, 3660795125u, {order_destroy_units, 0}, {order_destroy_units, 0}, {-1, 0}, {order_destroy_orders, 342}, {27909040, 10456828, 30969562}, 595821635u, 846361862u, {-427563377, -803520666, 1224947517, -747333329, 1249540583, -1382681660}, {2, 272726548, -545302731}, 8540881u, 1286834920u, 0u, {-1, 0}, 2151421951u, {-1, 0}, 4u, 237u, 1688789769u, 1644057231u, {-1, 0}, {order_destroy_units, 0}, {order_destroy_orders, 360}, {order_destroy_orders, 456}, {1154622772, 19357673, 1105687}, 2845346110u, 2942155073u, {382155291, -1056933383, 165208614, -1508297240, -1809136902, 1120500928}, {4, 892989666, 1871911792}, 46272u, 3840719051u, 0u, {-1, 0}, 222938897u, {-1, 0}, 58u, 75u, 4232630528u, 729605300u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1252906849, -126851231, 1729861839}, 2488019726u, 881954968u, {-690951943, -1304817954, -1881713938, -723606197, 244280176, -1614656896}, {81139945, 1050688140, 130377972}, 4054585017u, 2132395524u, 3170228456u, {-1, 0}, 4210276508u, {-1, 0}, 236u, 133u, 3595931393u, 2433091515u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1876469539, 480488733, 1225198141}, 2690596285u, 3137304425u, {-698494624, -498267048, 990091995, 1128464407, 1266665303, -1053119171}, {120957203, -253390056, 307296571}, 2743365504u, 3774574586u, 763971192u, {-1, 0}, 2911821755u, {-1, 0}, 103u, 37u, 4170740174u, 580426078u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {131821927, 1459820060, -1915677828}, 1483100355u, 3719382652u, {1521034403, -1181610979, -97791307, -1881447445, -1754778312, -1474247105}, {-1408714804, -455328716, 134954681}, 2488861623u, 836275616u, 771698518u, {-1, 0}, 3399803100u, {-1, 0}, 227u, 54u, 3688205575u, 618553245u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {178030955, -310037805, 808554684}, 1189356623u, 2413365849u, {2094915344, 549989743, -1981930371, -412747659, 1426455616, -1153652282}, {-292837820, -768735291, 1208187758}, 3401298937u, 610107131u, 4224269434u, {-1, 0}, 1417959801u, {-1, 0}, 44u, 58u, 398780827u, 3557708000u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-598105399, -400674839, -1853867496}, 1319984729u, 1235718570u, {-909967357, -1851414366, -1299274310, -1593638298, -390333727, 1796584274}, {1921785933, 641374959, -644920356}, 779003750u, 2864799431u, 2720413483u, {-1, 0}, 4239379466u, {-1, 0}, {order_destroy_units, 0}, {-1, 939528816}, 2, {order_destroy_defs, 0}, 2496381327u, 1u, 3047585036u, 1u, 1u, 3193663977u, 2u, {4, 2}, 16678u, 3701539482u, {4, 4}, 63650u, 2405884492u, {4, 1}, 50865u, 3635396799u, {3, 2}, 2401u, 2354050746u, {4, 4}, 61810u, 1462054597u, {2, 3}, 44388u, 2365086017u, 4812746u, 63104u, 4812746u, 8562288u, 4812746u, 54432u, 4812746u, 8545921u, 4812746u, 8443009u, 4812746u, 53760u, 4812746u, 53809u, 4812746u, 8423137u, {order_destroy_motion, 256}, {order_destroy_motion, 320}, {-1, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_destroy_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_destroy_game, 0}, {order_destroy_kinds, 0}, {-1, 939642056}, 0, 15, 0, 3},
    {"seed 23000085", {order_destroy_orders, 342}, 257u, {order_destroy_motion, 0}, {order_destroy_orders, 114}, {order_destroy_orders, 456}, {2086354410, 1730704185, 1084462174}, {order_destroy_defs, 0}, {order_destroy_players, 0}, {order_destroy_scripts, 0}, {order_destroy_orders, 246}, 85u, 191u, 1090629290u, 258u, {order_destroy_motion, 64}, {-1, 0}, {-1, 0}, {1711631444, -1166099469, -853720301}, {order_destroy_defs, 2704}, {order_destroy_players, 256}, {order_destroy_scripts, 8}, {order_destroy_orders, 588}, 175u, 46u, 1493994775u, 7u, 218u, 1561687057u, 2172311256u, {order_destroy_units, 0}, {order_destroy_units, 312}, {-1, 0}, {order_destroy_orders, 114}, {-299111421, 15325389, 5673062}, 382621635u, 1526555352u, {577054955, 1752785335, -843329136, 1186513108, -1964007643, 1483437984}, {5, -784672666, -855772451}, 4672u, 4267678706u, 0u, {order_destroy_orders, 228}, 2837082402u, {-1, 0}, 7u, 158u, 4086481541u, 3549207462u, {order_destroy_units, 0}, {order_destroy_units, 0}, {-1, 0}, {order_destroy_orders, 228}, {9384797, 25921366, 21361026}, 3216399872u, 4206551899u, {2095830611, -1038672605, 400478906, 2092399550, -337725026, -1589536024}, {4, -2010132489, 1274279167}, 8439393u, 2310944674u, 0u, {order_destroy_orders, 342}, 2785038567u, {-1, 0}, 5u, 126u, 3756954698u, 2711457241u, {order_destroy_units, 0}, {-1, 0}, {-1, 0}, {order_destroy_orders, 342}, {28864472, 1858780, 32586874}, 1175081021u, 2377331035u, {-1734560137, -1005028706, -1573898149, 39473670, 1263302507, 1905246939}, {3, 1577135412, 257264647}, 2119361u, 2003411619u, 0u, {-1, 0}, 612467869u, {order_destroy_goal_object, 0}, 0u, 165u, 2965104456u, 1175121155u, {order_destroy_units, 0}, {order_destroy_units, 312}, {order_destroy_orders, 132}, {order_destroy_orders, 456}, {11236426, 17766302, -942318309}, 3803672352u, 3846076841u, {1801640236, 951017711, 1123007606, 424017414, 1982383556, -1130487028}, {1, -857549564, 1577179781}, 148609u, 2779666473u, 0u, {-1, 0}, 3150094588u, {-1, 0}, 5u, 118u, 1201726581u, 1055085986u, {-1, 0}, {order_destroy_units, 312}, {order_destroy_orders, 474}, {order_destroy_orders, 570}, {28850102, 33368728, 8146850}, 641329406u, 2145552589u, {-241382992, 2113225029, 1852636875, -955702223, -1839084746, -873691115}, {4, -1822784313, -1149066778}, 53265u, 295051501u, 0u, {-1, 0}, 1693888296u, {-1, 0}, 239u, 140u, 4111621774u, 1723595791u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1048052434, -93723229, 492912493}, 1797048139u, 2370701457u, {-941762209, -499719260, -166859739, 983848385, -1281780689, -1566924671}, {668304196, 1611946970, -2038258739}, 2375433392u, 167980976u, 2438336778u, {-1, 0}, 1033399953u, {-1, 0}, 52u, 87u, 2823552144u, 753629436u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1030748614, -2000927411, 44649895}, 1219149065u, 4269392652u, {85729280, -1567592114, 998573394, -20049819, -1533579644, 1639878343}, {-1130305420, -1805046589, -1881959589}, 1252605287u, 3451426629u, 895173965u, {-1, 0}, 3819683124u, {-1, 0}, 114u, 52u, 3059476879u, 2787634042u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {844651806, 109821315, 1447511774}, 1829235600u, 2663503594u, {662984804, 1033456160, -1888138866, -287846612, -243609067, -868428119}, {-1949145475, 615062419, -55281730}, 976379263u, 1110258577u, 1874024062u, {-1, 0}, 2867727552u, {-1, 0}, 27u, 226u, 1934726147u, 2079017355u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1235106854, 1296948811, 639394857}, 4189797829u, 1585023556u, {-1995012516, 1652063474, -785954271, 873313296, -747544649, -394281612}, {-436772580, 860379958, 1040081665}, 3260629518u, 2835748674u, 371340309u, {-1, 0}, 1152857317u, {-1, 0}, {order_destroy_units, 0}, {-1, 939528816}, 1, {order_destroy_defs, 0}, 2391148978u, 0u, 2936698236u, 3u, 0u, 4085861131u, 2u, {3, 3}, 21166u, 2279639455u, {3, 1}, 14197u, 3356861311u, {1, 4}, 1773u, 1530254423u, {2, 4}, 63073u, 3413122795u, {1, 3}, 27978u, 1466511854u, {4, 2}, 5913u, 1222352996u, 4812746u, 8549008u, 4812746u, 30273u, 4812746u, 16528u, 4812746u, 8410113u, 4812746u, 8393233u, 4812746u, 8446192u, 4812746u, 8429792u, 4812746u, 8421984u, {order_destroy_motion, 256}, {order_destroy_motion, 320}, {order_destroy_goal_object, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_destroy_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_destroy_game, 0}, {order_destroy_kinds, 0}, {-1, 939642056}, 15, 7, 3, 3},
    {"seed 23000095", {order_destroy_orders, 114}, 1u, {-1, 0}, {order_destroy_orders, 342}, {order_destroy_orders, 228}, {340241872, -565806866, 976074787}, {order_destroy_defs, 2028}, {order_destroy_players, 0}, {order_destroy_scripts, 0}, {-1, 0}, 169u, 69u, 970015u, 2u, {order_destroy_motion, 64}, {-1, 0}, {-1, 0}, {-865407221, -1594671602, 560017271}, {order_destroy_defs, 1352}, {order_destroy_players, 256}, {order_destroy_scripts, 8}, {-1, 0}, 223u, 37u, 1224862787u, 1u, 244u, 2433470440u, 4129409523u, {order_destroy_units, 0}, {-1, 0}, {-1, 0}, {order_destroy_orders, 114}, {17598842, 23783492, 14837639}, 1230296006u, 3064148048u, {-981313404, 1556178541, 1905472267, -373733710, -326916443, -1833034930}, {3, 585651905, 775698937}, 2155120u, 2266309498u, 0u, {-1, 0}, 1278487079u, {order_destroy_goal_object, 0}, 5u, 151u, 4103711276u, 4200420032u, {order_destroy_units, 0}, {-1, 0}, {-1, 0}, {order_destroy_orders, 228}, {32510741, 13314695, 22070137}, 309691774u, 4187526771u, {-2121860904, -1926814378, 1480057744, 754157554, -575613068, 748203963}, {4, -95936978, -935723032}, 132160u, 2175570553u, 0u, {-1, 0}, 1872022152u, {-1, 0}, 3u, 88u, 2211456436u, 1807361767u, {order_destroy_units, 0}, {-1, 0}, {-1, 0}, {order_destroy_orders, 342}, {24364004, 33361454, 15512121}, 3691166468u, 3878529045u, {399180098, -1953747757, -857788200, 1916834554, 1675869269, -1723082175}, {0, 1028199917, -513541897}, 8431329u, 2732866962u, 0u, {-1, 0}, 2409334809u, {-1, 0}, 0u, 18u, 3142316265u, 1871231552u, {-1, 0}, {-1, 0}, {-1, 0}, {order_destroy_orders, 456}, {2048572202, 8118890, 28018529}, 3076722922u, 2058973429u, {-1067930010, 1729401132, 1394351412, -941336503, -783902241, 1305633985}, {2, 1389395211, -212384301}, 9345u, 2718951530u, 0u, {-1, 0}, 3209853579u, {-1, 0}, 225u, 227u, 170677660u, 2473406387u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-437138626, 1314573269, -215193371}, 3090024541u, 1570180399u, {979686902, -1147996421, 1290891261, 1087443002, 941247345, 1610492587}, {-808716226, -1455396008, 558633197}, 3379415525u, 2054908013u, 4188977430u, {-1, 0}, 4278297680u, {-1, 0}, 53u, 159u, 2315020687u, 2642212553u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {1998533755, -1550611757, -1946553001}, 523939902u, 1855439008u, {1190328257, 424780612, -1977643304, 55759994, 1651157524, -768736896}, {1373575535, -324623658, 661892008}, 316069835u, 3453331548u, 1662816851u, {-1, 0}, 3683112440u, {-1, 0}, 228u, 42u, 3492047992u, 3905099533u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-830688868, 1370270427, 1510128800}, 3208771339u, 3048877243u, {-175398643, -1260225832, -1936070780, -1118910032, -345535988, 1592190207}, {-850264669, -1369866511, -1318791054}, 1731929511u, 1920419936u, 4095458941u, {-1, 0}, 4183797111u, {-1, 0}, 239u, 141u, 2804532927u, 1613971776u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {192146669, -1423932198, -859260441}, 2775758781u, 2200478111u, {1954170962, -1821193302, -1963312247, 2095371468, 702142898, 1327335525}, {1010547405, 656789756, 981062209}, 101693817u, 3577535689u, 2585700603u, {-1, 0}, 2939944987u, {-1, 0}, 4u, 156u, 2629649754u, 3067475313u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {117569740, 991231168, 890863174}, 1088935662u, 4252186003u, {-471722477, -2061175069, 1693186303, 1702278565, -880032572, -781142803}, {977507451, 1364644797, -284691571}, 1069366774u, 2557841175u, 460849244u, {-1, 0}, 1963077957u, {-1, 0}, {order_destroy_units, 0}, {-1, 939528816}, 4, {order_destroy_defs, 0}, 1311901758u, 1u, 1801214762u, 2u, 0u, 1533253277u, 2u, {2, 3}, 60099u, 531917541u, {4, 2}, 41168u, 1086681801u, {4, 2}, 20611u, 2803984719u, {3, 1}, 37716u, 927841109u, {1, 4}, 9867u, 3113035031u, {4, 3}, 50913u, 1613178862u, 4812746u, 8425600u, 4812746u, 24576u, 4812746u, 24608u, 4812746u, 8426128u, 4812746u, 4705u, 4812746u, 8438289u, 4812746u, 8422529u, 4812746u, 8704u, {order_destroy_motion, 256}, {order_destroy_motion, 320}, {order_destroy_goal_object, 0}, {-1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {order_destroy_goal_object, 16}, 4812748u, 0u, 0u, 0u, 0u, 0u, {order_destroy_game, 0}, {order_destroy_kinds, 0}, {-1, 939642056}, 22, 7, 6, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OrderDestroyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OrderDestroyChange order_destroy_changes[] = {
    {order_destroy_units, 508, 0x00},
    {order_destroy_units, 509, 0x00},
    {order_destroy_units, 511, 0x00},
    {order_destroy_orders, 228, 0x14},
    {order_destroy_orders, 229, 0x28},
    {order_destroy_orders, 230, 0x5f},
    {order_destroy_orders, 246, 0xf4},
    {order_destroy_orders, 247, 0x31},
    {order_destroy_orders, 248, 0x5f},
    {order_destroy_orders, 250, 0x00},
    {order_destroy_orders, 251, 0x00},
    {order_destroy_orders, 253, 0x00},
    {order_destroy_orders, 339, 0x00},
    {order_destroy_orders, 340, 0x00},
    {order_destroy_orders, 341, 0x00},
    {order_destroy_orders, 342, 0x14},
    {order_destroy_orders, 343, 0x28},
    {order_destroy_orders, 344, 0x5f},
    {order_destroy_orders, 360, 0xf4},
    {order_destroy_orders, 361, 0x31},
    {order_destroy_orders, 362, 0x5f},
    {order_destroy_orders, 434, 0x00},
    {order_destroy_orders, 114, 0x14},
    {order_destroy_orders, 115, 0x28},
    {order_destroy_orders, 116, 0x5f},
    {order_destroy_orders, 132, 0xf4},
    {order_destroy_orders, 133, 0x31},
    {order_destroy_orders, 134, 0x5f},
    {order_destroy_orders, 206, 0x00},
};
enum OrderDestroyCalled : uint8_t { order_destroy_calls_alloc, order_destroy_calls_free, order_destroy_calls_signal, order_destroy_calls_drop, order_destroy_calls_choose, order_destroy_calls_weapon, order_destroy_calls_nearby, order_destroy_calls_circle, order_destroy_calls_ring, order_destroy_calls_rect, order_destroy_calls_replace, order_destroy_calls_piece, order_destroy_calls_handler, order_destroy_calls_release, order_destroy_calls_find, order_destroy_calls_start, order_destroy_calls_send, order_destroy_calls_activity_start, order_destroy_calls_activity_walk, order_destroy_calls_activity_send, order_destroy_calls_kind_name };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OrderDestroyCall {
    OrderDestroyCalled called{};
    uint8_t argument_count{};
    OrderDestroyRef arguments[3]{};
    OrderDestroyRef result{};
};
inline constexpr OrderDestroyCall order_destroy_calls[] = {
    {order_destroy_calls_piece, 1, {{-1, 30583}}, {-1, 0}},
    {order_destroy_calls_handler, 3, {{order_destroy_units, 0}, {order_destroy_orders, 228}, {-1, 2}}, {-1, 0}},
    {order_destroy_calls_release, 2, {{order_destroy_goal_object, 0}, {-1, 1}}, {-1, 0}},
    {order_destroy_calls_handler, 3, {{order_destroy_units, 0}, {order_destroy_orders, 342}, {-1, 2}}, {-1, 0}},
    {order_destroy_calls_replace, 2, {{order_destroy_orders, 342}, {-1, 0}}, {-1, 0}},
    {order_destroy_calls_signal, 2, {{order_destroy_units, 0}, {-1, 3}}, {-1, 0}},
};
// End of reference cases kjrswmpgsy.
// clang-format on

// ---- Where the recorded cases kept their buffers ------------------------------------------
//
// The cases name memory as a buffer and an offset. A changed word that holds a pointer is
// recorded as its bytes, so the test places each buffer where the recording placed it: the
// first at the start below, each next one after the last, rounded up past a gap.

constexpr uint32_t recorded_first_buffer = 0x38001000u;

constexpr uint32_t recorded_step(uint32_t size) {
    return (size + 0x10fu) & ~0xffu;
}

/// The world's buffers, in the order the cases name them.
enum Buffer : int8_t {
    b_units,
    b_orders,
    b_game,
    b_players,
    b_defs,
    b_kinds,
    b_motion,
    b_position,
    b_goal_object,
    b_goals,
    b_scripts,
    b_names,
    b_choices,
    buffer_count
};

constexpr int unit_count = 2;
constexpr int slot_count = 10;
constexpr int def_count = 6;
constexpr int kind_count = 8;
constexpr uint32_t unit_bytes = 0x138u;
constexpr uint32_t def_bytes = 0x2a4u;
constexpr uint32_t player_bytes = 0x100u;

constexpr uint32_t buffer_sizes[buffer_count] = {
    unit_count * unit_bytes,
    slot_count * orders::order_bytes,
    0x1a000u,
    0x200u,
    def_count * def_bytes,
    kind_count * 0x19u,
    0x200u,
    0x30u,
    0x20u,
    0x40u,
    0x10u,
    4u,
    4u,
};

struct Places {
    uint32_t at[buffer_count]{};

    constexpr Places() {
        uint32_t next = recorded_first_buffer;
        for (int i = 0; i < buffer_count; ++i) {
            at[i] = next;
            next += recorded_step(buffer_sizes[i]);
        }
    }
};

constexpr Places places{};

/// The program's own image, where an argument is not read.
constexpr uint32_t image_start = 0x400000u;
constexpr uint32_t image_end = image_start + 2560000u;

struct Ref {
    int8_t buffer{};
    int64_t offset{};
};

bool operator==(const Ref& a, const Ref& b) {
    return a.buffer == b.buffer && a.offset == b.offset;
}

template <typename R>
Ref ref_of(const R& r) {
    return Ref{r.buffer, r.offset};
}

uint32_t address_of(const Ref& r) {
    if (r.buffer == -1) {
        return static_cast<uint32_t>(r.offset);
    }
    if (r.buffer < 0 || r.buffer >= buffer_count) {
        std::printf("unexpected reference buffer %d\n", r.buffer);
        OA_CHECK(false);
        return 0;
    }
    return places.at[r.buffer] + static_cast<uint32_t>(r.offset);
}

/// A plain value as the recording states it: a buffer and offset when it falls in one.
Ref value_ref(uint32_t value) {
    for (int i = 0; i < buffer_count; ++i) {
        if (value >= places.at[i] && value < places.at[i] + buffer_sizes[i]) {
            return Ref{static_cast<int8_t>(i), value - places.at[i]};
        }
    }
    if (value > 0xffffu && value >= image_start && value < image_end) {
        return Ref{-3, 0};
    }
    return Ref{-1, value};
}

uint32_t slot_from(const Ref& r, uint32_t link_offset = 0) {
    if (r.buffer == -1 && r.offset == 0) {
        return 0;
    }
    OA_CHECK(r.buffer == b_orders);
    return static_cast<uint32_t>((r.offset - link_offset) / orders::order_bytes);
}

uint32_t slot_address(uint32_t slot, uint32_t link_offset = 0) {
    return slot == 0 ? 0u : places.at[b_orders] + slot * orders::order_bytes + link_offset;
}

int unit_index(const Ref& r) {
    if (r.buffer == -1 && r.offset == 0) {
        return -1;
    }
    OA_CHECK(r.buffer == b_units);
    return static_cast<int>(r.offset / unit_bytes);
}

// ---- The engine's world, built from one case -----------------------------------------------

/// The goal token the world gives the goal object a case names.
constexpr uint32_t goal_object_token = 1u;

enum Called : int {
    c_alloc,
    c_free,
    c_signal,
    c_drop,
    c_choose,
    c_weapon,
    c_nearby,
    c_circle,
    c_ring,
    c_rect,
    c_replace,
    c_piece,
    c_handler,
    c_release,
    c_find,
    c_start,
    c_send,
    c_activity_start,
    c_activity_walk,
    c_activity_send,
    c_kind_name,
};

struct Logged {
    int called{};
    int count{};
    Ref arguments[10]{};
};

struct World {
    std::unique_ptr<KingdomsGame> game{std::make_unique<KingdomsGame>()};
    KingdomsUnit units[unit_count]{};
    KingdomsPlayer players[unit_count]{};
    KingdomsUnitDef defs[def_count]{};
    ScriptKind kinds[kind_count]{};
    KingdomsOrder orders[slot_count]{};
    uint8_t in_use[slot_count]{};
    OrderStore store{};
    uint8_t goal_bytes[4 * orders::goal_slot_bytes]{};
    uint8_t goal_in_use[4]{};
    GoalStore goals{};
    oa::kingdoms::sim::orders::IssueOrderHooks activity{};
    oa::kingdoms::sim::orders::OrderChoiceHooks choice{};
    oa::kingdoms::sim::orders::OrderChoiceView view{};
    KingdomsUnitDef choice_def{};
    oa::kingdoms::sim::orders::NearbyHooks nearby{};
    KingdomsUnitDef nearby_def{};
    KingdomsWeapon weapon{};
    oa::kingdoms::sim::orders::NearbyUnitList gathered{};
    uint32_t random_state = 1;
    OrderQueueEnv env{};
    uint32_t motion_goal[unit_count]{};
    uint8_t names[3]{};
    uint8_t choices[2]{};
    uint32_t weapon_result{};
    int32_t find_result{};
    const KingdomsUnit* nearby_unit{};
    const KingdomsUnit* seen_target{};
    int weapon_range_calls{};
    Logged log[24]{};
    int log_count{};

    void add(int called, std::initializer_list<Ref> arguments) {
        if (log_count < 24) {
            Logged& entry = log[log_count];
            entry.called = called;
            entry.count = static_cast<int>(arguments.size());
            int i = 0;
            for (const Ref& r : arguments) {
                if (i < 10) {
                    entry.arguments[i++] = r;
                }
            }
        }
        ++log_count;
    }

    Ref unit_ref(const KingdomsUnit* unit) const {
        if (unit == nullptr) {
            return Ref{-1, 0};
        }
        return Ref{b_units, static_cast<int64_t>(unit - units) * unit_bytes};
    }

    Ref order_ref(const KingdomsOrder& order) const {
        return Ref{b_orders, static_cast<int64_t>(&order - orders) * orders::order_bytes};
    }

    int index_of(const KingdomsUnit& unit) const { return static_cast<int>(&unit - units); }
};

World* g_world = nullptr;

Ref num(int64_t value) {
    return value_ref(static_cast<uint32_t>(value));
}

void bind_hooks(World& w) {
    auto& h = w.env.hooks;
    h.context = &w;
    h.player_from_ref = [](void*, oa_ref32 seat) -> KingdomsPlayer* {
        return &g_world->players[(seat - places.at[b_players]) / player_bytes];
    };
    h.unit_definition = [](void*, oa_ref32 def) -> const KingdomsUnitDef* {
        return &g_world->defs[(def - places.at[b_defs]) / def_bytes];
    };
    h.script_at = [](void*, uint8_t kind) -> const ScriptKind* {
        OA_CHECK(kind < kind_count);
        return &g_world->kinds[kind % kind_count];
    };
    h.kind_for_name = [](void*, const char* name) -> uint8_t {
        g_world->add(c_kind_name, {Ref{-2, 0}, Ref{-3, 0}});
        if (std::strcmp(name, "GROUND_PICKUP") == 0) {
            return g_world->names[0];
        }
        if (std::strcmp(name, "VTOL_PICKUP") == 0) {
            return g_world->names[1];
        }
        OA_CHECK(std::strcmp(name, "Move_Seek_Pickup") == 0);
        return g_world->names[2];
    };
    h.replace_goal = [](void*, KingdomsOrder& order, uint32_t goal) {
        const Ref given =
            goal == 0 ? Ref{-1, 0} : Ref{b_goals, (goal - 1) * orders::goal_slot_bytes};
        g_world->add(c_replace, {g_world->order_ref(order), given});
    };
    h.motion_goal = [](void*, const KingdomsUnit& unit) -> uint32_t {
        return g_world->motion_goal[g_world->index_of(unit)];
    };
    h.release_goal = [](void*, uint32_t goal, int32_t flag) {
        const Ref given = goal == goal_object_token ? Ref{b_goal_object, 0} : value_ref(goal);
        g_world->add(c_release, {given, num(flag)});
    };
    h.release_piece = [](void*, uint32_t piece) { g_world->add(c_piece, {num(piece)}); };
    h.script_piece = [](void*, uint32_t, KingdomsUnit* bound, KingdomsOrder& order, int32_t code) {
        g_world->add(c_handler, {g_world->unit_ref(bound), g_world->order_ref(order), num(code)});
    };
    h.signal_effect = [](void*, KingdomsUnit& unit, int32_t code) {
        g_world->add(c_signal, {g_world->unit_ref(&unit), num(code)});
    };
    h.drop_marked_orders = [](void*, KingdomsUnit& unit, int32_t flag) {
        g_world->add(c_drop, {g_world->unit_ref(&unit), num(flag)});
    };
    h.make_circle =
        [](void*, uint32_t storage, KingdomsOrder& order, int32_t x, int32_t z, uint32_t extra) {
            g_world->add(
                c_circle,
                {Ref{b_goals, (storage - 1) * orders::goal_slot_bytes},
                 g_world->order_ref(order),
                 num(x),
                 num(z),
                 num(extra)}
            );
            return storage;
        };
    h.make_ring = [](void*,
                     uint32_t storage,
                     KingdomsOrder& order,
                     int32_t x,
                     int32_t z,
                     uint32_t radius,
                     uint32_t extra) {
        g_world->add(
            c_ring,
            {Ref{b_goals, (storage - 1) * orders::goal_slot_bytes},
             g_world->order_ref(order),
             num(x),
             num(z),
             num(radius),
             num(extra)}
        );
        return storage;
    };
    h.make_rect =
        [](void*, uint32_t storage, KingdomsOrder& order, uint32_t first, uint32_t second) {
            g_world->add(
                c_rect,
                {Ref{b_goals, (storage - 1) * orders::goal_slot_bytes},
                 g_world->order_ref(order),
                 num(first),
                 num(second)}
            );
            return storage;
        };
    h.find_script = [](void*, KingdomsUnit& unit, const char* name) -> int32_t {
        OA_CHECK(std::strcmp(name, "StartBuilding") == 0);
        g_world->add(c_find, {value_ref(unit.script), Ref{-3, 0}});
        return g_world->find_result;
    };
    h.start_script = [](void*,
                        KingdomsUnit& unit,
                        int32_t index,
                        int32_t a,
                        int32_t b,
                        int32_t c,
                        int32_t d,
                        int32_t e,
                        int32_t f,
                        int32_t g) {
        g_world->add(
            c_start,
            {value_ref(unit.script),
             num(index),
             num(a),
             num(b),
             num(c),
             num(d),
             num(e),
             num(f),
             num(g)}
        );
    };
    h.send_script_call = [](void*,
                            uint32_t unit,
                            int32_t index,
                            int32_t a,
                            int32_t b,
                            int32_t c,
                            int32_t d,
                            int32_t e) {
        g_world->add(c_send, {value_ref(unit), num(index), num(a), num(b), num(c), num(d), num(e)});
    };
    h.weapon_slot = [](void*, KingdomsUnit& unit) -> uint32_t {
        g_world->add(c_weapon, {g_world->unit_ref(&unit)});
        return g_world->weapon_result;
    };

    // The activity change runs in the engine; the calls it makes are the program's.
    auto& a = w.activity;
    a.context = &w;
    a.start_script = [](void*, oa_ref32 script, const char*, int32_t zero, int32_t one) {
        g_world->add(c_activity_start, {value_ref(script), Ref{-3, 0}, num(zero), num(one)});
    };
    a.walk_callbacks = [](void*, KingdomsUnit& unit, int32_t code) {
        g_world->add(c_activity_walk, {g_world->unit_ref(&unit), num(code)});
    };
    a.send_notice = [](void*, uint32_t destination, const orders::ActivityNotice&) {
        g_world->add(c_activity_send, {num(destination), Ref{-2, 0}, num(4)});
    };
    a.player_from_ref = h.player_from_ref;

    // The order choice runs in the engine. Its definition makes the attack choice
    // the unarmed kamikaze and the maneuver the ground move, so each reaches its
    // script lookup, which answers what the case's program call answered.
    auto& c = w.choice;
    c.context = &w;
    w.choice_def.capability_flags = OA_KINGDOMS_CAP_WEAPON1 | OA_KINGDOMS_CAP_CAN_MOVE;
    w.choice_def.trait_flags = OA_KINGDOMS_TRAIT_KAMIKAZE;
    c.definition_of = [](void*, const KingdomsUnit&) -> const KingdomsUnitDef* {
        return &g_world->choice_def;
    };
    c.seat_of = [](void*, const KingdomsUnit& unit) -> KingdomsPlayer* {
        g_world->seen_target = &unit;
        return &g_world->players[g_world->index_of(unit)];
    };
    c.script_index = [](void*, const char* name) -> uint8_t {
        if (std::strcmp(name, "ATTACK_KAMIKAZE") == 0) {
            g_world->add(
                c_choose,
                {Ref{-2, 0},
                 num(3),
                 g_world->unit_ref(&g_world->units[0]),
                 g_world->unit_ref(g_world->seen_target),
                 num(0),
                 num(0)}
            );
            return g_world->choices[0];
        }
        OA_CHECK(std::strcmp(name, "MOVE_GROUND") == 0);
        g_world->add(
            c_choose,
            {Ref{-2, 0},
             num(2),
             g_world->unit_ref(&g_world->units[0]),
             num(0),
             Ref{b_units, 0x68},
             num(0)}
        );
        return g_world->choices[1];
    };

    // The nearby pick runs in the engine. With no seat pictures it gathers no
    // unit and picks none, as the case's program call answered; the weapon range
    // is asked twice when the pick does not use it.
    auto& n = w.nearby;
    n.context = &w;
    n.unit_definition = [](void*, const KingdomsUnit& unit) -> const KingdomsUnitDef* {
        g_world->nearby_unit = &unit;
        return &g_world->nearby_def;
    };
    n.defined_weapon = [](void*, const KingdomsUnitDef&, int32_t slot) -> const KingdomsWeapon* {
        g_world->add(c_nearby, {g_world->unit_ref(g_world->nearby_unit), num(slot), num(0)});
        return &g_world->weapon;
    };
    n.behavior_extra = [](void*, const KingdomsWeapon&) -> uint8_t { return 0; };
    n.unit_owner = [](void*, const KingdomsUnit& unit) -> KingdomsPlayer* {
        return &g_world->players[g_world->index_of(unit)];
    };
    n.weapon_range = [](void*, const KingdomsUnit&, uint32_t) -> int32_t {
        ++g_world->weapon_range_calls;
        return 5;
    };

    auto& e = w.env;
    e.game = w.game.get();
    e.units = w.units;
    e.unit_count = unit_count;
    e.unit_defs = w.defs;
    e.orders = &w.store;
    e.goals = &w.goals;
    e.activity_hooks = &w.activity;
    e.choice_hooks = &w.choice;
    e.choice_view = &w.view;
    e.nearby_hooks = &w.nearby;
    e.gathered = &w.gathered;
    e.random_state = &w.random_state;
}

/// The bytes of the units and orders buffers as the case gave them to the program.
struct Image {
    uint8_t units[unit_count * unit_bytes]{};
    uint8_t orders[slot_count * orders::order_bytes]{};
};

template <typename T>
void put(uint8_t* bytes, uint32_t offset, T value) {
    std::memcpy(bytes + offset, &value, sizeof value);
}

uint32_t engine_goal(const Ref& r) {
    if (r.buffer == b_goal_object && r.offset == 0) {
        return goal_object_token;
    }
    return address_of(r);
}

/// Builds the engine world and the program's starting image from one case.
template <typename C>
void load(World& w, const C& c, Image& image, uint32_t used) {
    bind_hooks(w);
    KingdomsGame& game = *w.game;
    game.unit_array_begin = places.at[b_units];
    game.unit_array_end = places.at[b_units] + unit_count * unit_bytes;
    game.unit_def_count = c.game_def_count;
    game.sim_tick = c.game_tick;
    const auto unit_fields = [&](int i,
                                 uint16_t slot,
                                 const auto& motion,
                                 const auto& node,
                                 const auto& flagged,
                                 const int32_t* pos,
                                 const auto& def,
                                 const auto& seat,
                                 const auto& script,
                                 const auto& callbacks,
                                 uint8_t activity,
                                 uint8_t script_bits,
                                 uint32_t flags) {
        KingdomsUnit& u = w.units[i];
        u.slot_index = slot;
        u.motion = address_of(ref_of(motion));
        u.node_list = slot_from(ref_of(node));
        u.flagged_node_list = slot_from(ref_of(flagged));
        u.pos_x = pos[0];
        u.pos_y = pos[1];
        u.pos_z = pos[2];
        u.def = address_of(ref_of(def));
        u.seat = address_of(ref_of(seat));
        u.script = address_of(ref_of(script));
        u.callback_list = slot_from(ref_of(callbacks), 0x12);
        u.activity = activity;
        u.script_bits = script_bits;
        u.flags = flags;
        uint8_t* b = image.units + i * unit_bytes;
        put(b, 2, slot);
        put(b, 8, address_of(ref_of(motion)));
        put(b, 0x60, address_of(ref_of(node)));
        put(b, 0x64, address_of(ref_of(flagged)));
        std::memcpy(b + 0x68, pos, 12);
        put(b, 0xb4, address_of(ref_of(def)));
        put(b, 0xb8, address_of(ref_of(seat)));
        put(b, 0xbc, address_of(ref_of(script)));
        put(b, 0xc4, address_of(ref_of(callbacks)));
        b[0x114] = activity;
        b[0x12f] = script_bits;
        put(b, 0x130, flags);
    };
    unit_fields(
        0,
        c.units_u0_slot,
        c.units_u0_motion,
        c.units_u0_node,
        c.units_u0_flagged,
        c.units_u0_pos,
        c.units_u0_def,
        c.units_u0_seat,
        c.units_u0_script,
        c.units_u0_callbacks,
        c.units_u0_activity,
        c.units_u0_script_bits,
        c.units_u0_flags
    );
    unit_fields(
        1,
        c.units_u1_slot,
        c.units_u1_motion,
        c.units_u1_node,
        c.units_u1_flagged,
        c.units_u1_pos,
        c.units_u1_def,
        c.units_u1_seat,
        c.units_u1_script,
        c.units_u1_callbacks,
        c.units_u1_activity,
        c.units_u1_script_bits,
        c.units_u1_flags
    );
    w.players[0].occupied = c.players_p0_occupied;
    w.players[0].directplay_id = c.players_p0_id;
    w.players[0].status = c.players_p0_status;
    w.players[1].occupied = c.players_p1_occupied;
    w.players[1].directplay_id = c.players_p1_id;
    w.players[1].status = c.players_p1_status;
    const auto def_fields = [&](int i, const int16_t* footprint, uint16_t leash, uint32_t trait) {
        w.defs[i].footprint_x = footprint[0];
        w.defs[i].footprint_z = footprint[1];
        w.defs[i].maneuver_leash = leash;
        w.defs[i].trait_flags = trait;
    };
    def_fields(0, c.defs_d0_footprint, c.defs_d0_leash, c.defs_d0_trait);
    def_fields(1, c.defs_d1_footprint, c.defs_d1_leash, c.defs_d1_trait);
    def_fields(2, c.defs_d2_footprint, c.defs_d2_leash, c.defs_d2_trait);
    def_fields(3, c.defs_d3_footprint, c.defs_d3_leash, c.defs_d3_trait);
    def_fields(4, c.defs_d4_footprint, c.defs_d4_leash, c.defs_d4_trait);
    def_fields(5, c.defs_d5_footprint, c.defs_d5_leash, c.defs_d5_trait);
    const uint32_t handlers[kind_count] = {
        c.kinds_k0_handler,
        c.kinds_k1_handler,
        c.kinds_k2_handler,
        c.kinds_k3_handler,
        c.kinds_k4_handler,
        c.kinds_k5_handler,
        c.kinds_k6_handler,
        c.kinds_k7_handler
    };
    const uint32_t marks[kind_count] = {
        c.kinds_k0_marks,
        c.kinds_k1_marks,
        c.kinds_k2_marks,
        c.kinds_k3_marks,
        c.kinds_k4_marks,
        c.kinds_k5_marks,
        c.kinds_k6_marks,
        c.kinds_k7_marks
    };
    for (int k = 0; k < kind_count; ++k) {
        w.kinds[k].handler = handlers[k];
        w.kinds[k].marks = marks[k];
    }
    const auto order_fields = [&](int s,
                                  uint8_t kind,
                                  uint8_t state,
                                  uint32_t pieces,
                                  uint32_t wake,
                                  const auto& bound,
                                  const auto& target,
                                  const auto& link_next,
                                  const auto& self,
                                  const int32_t* pos,
                                  uint32_t mark,
                                  uint32_t carried,
                                  const int32_t* spans,
                                  const int32_t* words,
                                  uint32_t order_marks,
                                  uint32_t opened,
                                  uint32_t link_pad,
                                  const auto& next,
                                  uint32_t tail_a,
                                  const auto& tail_b) {
        KingdomsOrder& o = w.orders[s];
        o = KingdomsOrder{};
        o.kind = kind;
        o.state = state;
        o.pieces = pieces;
        o.wake_tick = wake;
        o.bound = address_of(ref_of(bound));
        o.target = address_of(ref_of(target));
        o.link_next = slot_from(ref_of(link_next), 0x12);
        o.self = slot_from(ref_of(self));
        o.pos_x = pos[0];
        o.pos_y = pos[1];
        o.pos_z = pos[2];
        o.mark_x = static_cast<int16_t>(mark);
        o.mark_z = static_cast<int16_t>(mark >> 16);
        o.carried_pair = carried;
        o.span_a = spans[0];
        o.span_b = spans[1];
        o.span_c = spans[2];
        o.span_d = spans[3];
        o.span_e = spans[4];
        o.span_f = spans[5];
        o.count = words[0];
        o.extra = words[1];
        o.limit = words[2];
        o.marks = order_marks;
        o.opened_tick = opened;
        o.link_pad = link_pad;
        o.next = slot_from(ref_of(next));
        o.tail_a = tail_a;
        o.tail_b = engine_goal(ref_of(tail_b));
        uint8_t* b = image.orders + s * orders::order_bytes;
        b[4] = kind;
        b[5] = state;
        put(b, 6, pieces);
        put(b, 0xa, wake);
        put(b, 0xe, address_of(ref_of(bound)));
        put(b, 0x16, address_of(ref_of(target)));
        put(b, 0x1a, address_of(ref_of(link_next)));
        put(b, 0x1e, address_of(ref_of(self)));
        std::memcpy(b + 0x22, pos, 12);
        put(b, 0x2e, mark);
        put(b, 0x32, carried);
        std::memcpy(b + 0x36, spans, 24);
        std::memcpy(b + 0x4e, words, 12);
        put(b, 0x5a, order_marks);
        put(b, 0x5e, opened);
        put(b, 0x62, link_pad);
        put(b, 0x66, address_of(ref_of(next)));
        put(b, 0x6a, tail_a);
        put(b, 0x6e, address_of(ref_of(tail_b)));
    };
#define OA_ORDER_FIELDS(n)                                                                         \
    order_fields(                                                                                  \
        n,                                                                                         \
        c.orders_o##n##_kind,                                                                      \
        c.orders_o##n##_state,                                                                     \
        c.orders_o##n##_pieces,                                                                    \
        c.orders_o##n##_wake,                                                                      \
        c.orders_o##n##_bound,                                                                     \
        c.orders_o##n##_target,                                                                    \
        c.orders_o##n##_link_next,                                                                 \
        c.orders_o##n##_self,                                                                      \
        c.orders_o##n##_pos,                                                                       \
        c.orders_o##n##_mark,                                                                      \
        c.orders_o##n##_carried,                                                                   \
        c.orders_o##n##_spans,                                                                     \
        c.orders_o##n##_words,                                                                     \
        c.orders_o##n##_marks,                                                                     \
        c.orders_o##n##_opened,                                                                    \
        c.orders_o##n##_link_pad,                                                                  \
        c.orders_o##n##_next,                                                                      \
        c.orders_o##n##_tail_a,                                                                    \
        c.orders_o##n##_tail_b                                                                     \
    )
    OA_ORDER_FIELDS(1);
    OA_ORDER_FIELDS(2);
    OA_ORDER_FIELDS(3);
    OA_ORDER_FIELDS(4);
    OA_ORDER_FIELDS(5);
    OA_ORDER_FIELDS(6);
    OA_ORDER_FIELDS(7);
    OA_ORDER_FIELDS(8);
    OA_ORDER_FIELDS(9);
#undef OA_ORDER_FIELDS
    for (int s = 0; s < slot_count; ++s) {
        w.in_use[s] = (s >= 1 && static_cast<uint32_t>(s) < used) ? 1 : 0;
    }
    w.store = OrderStore{w.orders, w.in_use, slot_count, used - 1};
    w.goals = GoalStore{w.goal_bytes, w.goal_in_use, 4, 3};
    std::memset(w.goal_bytes, 0xee, sizeof w.goal_bytes);
    for (int i = 0; i < unit_count; ++i) {
        w.motion_goal[i] = 0;
    }
    w.motion_goal[0] = engine_goal(ref_of(c.motion_m0_goal));
    w.motion_goal[1] = engine_goal(ref_of(c.motion_m1_goal));
    for (int s = 1; s < slot_count; ++s) {
        if (w.orders[s].tail_b == goal_object_token) {
            w.goal_in_use[0] = 1;
        }
    }
    w.names[0] = c.names_ground;
    w.names[1] = c.names_vtol;
    w.names[2] = c.names_seek;
    w.choices[0] = c.choices_attack;
    w.choices[1] = c.choices_move;
}

/// The units and orders buffers as the engine left them, in the program's form.
void engine_image(const World& w, const Image& before, Image& out) {
    out = before;
    for (int i = 0; i < unit_count; ++i) {
        const KingdomsUnit& u = w.units[i];
        uint8_t* b = out.units + i * unit_bytes;
        put(b, 2, u.slot_index);
        put(b, 8, u.motion);
        put(b, 0x60, slot_address(u.node_list));
        put(b, 0x64, slot_address(u.flagged_node_list));
        put(b, 0x68, u.pos_x);
        put(b, 0x6c, u.pos_y);
        put(b, 0x70, u.pos_z);
        put(b, 0xb4, u.def);
        put(b, 0xb8, u.seat);
        put(b, 0xbc, u.script);
        put(b, 0xc4, slot_address(u.callback_list, 0x12));
        b[0x114] = u.activity;
        b[0x12f] = u.script_bits;
        put(b, 0x130, u.flags);
    }
    for (int s = 1; s < slot_count; ++s) {
        const KingdomsOrder& o = w.orders[s];
        uint8_t* b = out.orders + s * orders::order_bytes;
        b[4] = o.kind;
        b[5] = o.state;
        put(b, 6, o.pieces);
        put(b, 0xa, o.wake_tick);
        put(b, 0xe, o.bound);
        put(b, 0x16, o.target);
        put(b, 0x1a, slot_address(o.link_next, 0x12));
        put(b, 0x1e, slot_address(o.self));
        put(b, 0x22, o.pos_x);
        put(b, 0x26, o.pos_y);
        put(b, 0x2a, o.pos_z);
        put(b, 0x2e, o.mark_x);
        put(b, 0x30, o.mark_z);
        put(b, 0x32, o.carried_pair);
        put(b, 0x36, o.span_a);
        put(b, 0x3a, o.span_b);
        put(b, 0x3e, o.span_c);
        put(b, 0x42, o.span_d);
        put(b, 0x46, o.span_e);
        put(b, 0x4a, o.span_f);
        put(b, 0x4e, o.count);
        put(b, 0x52, o.extra);
        put(b, 0x56, o.limit);
        put(b, 0x5a, o.marks);
        put(b, 0x5e, o.opened_tick);
        put(b, 0x62, o.link_pad);
        put(b, 0x66, slot_address(o.next));
        put(b, 0x6a, o.tail_a);
        put(b, 0x6e, o.tail_b == goal_object_token ? places.at[b_goal_object] : o.tail_b);
    }
}

/// Words of an order that name the program's own code (its method table and its
/// callback method); the engine's order does not keep them.
bool code_word(uint32_t offset) {
    const uint32_t within = offset % orders::order_bytes;
    return within < 4 || (within >= 0x12 && within < 0x16);
}

struct Outcome {
    const char* routine{};
    const char* name{};
    bool failed{};
};

void note(Outcome& outcome, bool ok, const char* what) {
    if (!ok && !outcome.failed) {
        std::printf("%s, %s: %s differs from the program\n", outcome.routine, outcome.name, what);
        outcome.failed = true;
    }
    OA_CHECK(ok);
}

/// Checks the buffers, the stores and the calls against one recorded case.
template <typename Change, typename Call>
void check_case(
    Outcome& outcome,
    const World& w,
    const Image& before,
    uint32_t used,
    const Change* changes,
    uint32_t first_change,
    uint32_t change_count,
    const Call* calls,
    uint32_t first_call,
    uint32_t call_count,
    const uint8_t* goal_before
) {
    Image expected = before;
    bool other_buffer = false;
    for (uint32_t i = first_change; i < first_change + change_count; ++i) {
        const Change& row = changes[i];
        if (row.buffer == b_units) {
            expected.units[row.offset] = row.value;
        } else if (row.buffer == b_orders) {
            expected.orders[row.offset] = row.value;
        } else {
            other_buffer = true;
        }
    }
    note(outcome, !other_buffer, "a buffer besides the units and orders");
    Image engine{};
    engine_image(w, before, engine);
    for (uint32_t offset = 0; offset < sizeof engine.orders; ++offset) {
        if (code_word(offset)) {
            engine.orders[offset] = expected.orders[offset];
        }
    }
    note(
        outcome, std::memcmp(engine.units, expected.units, sizeof engine.units) == 0, "a unit byte"
    );
    note(
        outcome,
        std::memcmp(engine.orders, expected.orders, sizeof engine.orders) == 0,
        "an order byte"
    );
    // Order and goal slots: what the program took and freed.
    uint8_t live[slot_count]{};
    for (uint32_t s = 1; s < used && s < slot_count; ++s) {
        live[s] = 1;
    }
    uint8_t goal_live[4]{};
    std::memcpy(goal_live, goal_before, sizeof goal_live);
    int logged = 0;
    bool calls_match = true;
    for (uint32_t i = first_call; i < first_call + call_count; ++i) {
        const Call& call = calls[i];
        const int called = static_cast<int>(call.called);
        if (called == c_alloc) {
            const Ref result = ref_of(call.result);
            if (result.buffer == b_orders) {
                live[result.offset / orders::order_bytes] = 1;
            } else if (result.buffer == b_goals) {
                const auto slot = static_cast<uint32_t>(result.offset / orders::goal_slot_bytes);
                goal_live[slot] = 1;
                // The goal store clears as many bytes as the program asked for.
                const auto size = static_cast<uint32_t>(call.arguments[0].offset);
                const uint8_t* bytes = w.goal_bytes + slot * orders::goal_slot_bytes;
                bool cleared = size <= orders::goal_slot_bytes;
                for (uint32_t k = 0; cleared && k < orders::goal_slot_bytes; ++k) {
                    cleared = bytes[k] == (k < size ? 0 : 0xee);
                }
                note(outcome, cleared, "the goal's size");
            }
            continue;
        }
        if (called == c_free) {
            const Ref freed = ref_of(call.arguments[0]);
            OA_CHECK(freed.buffer == b_orders);
            live[freed.offset / orders::order_bytes] = 0;
            continue;
        }
        if (called == c_release) {
            goal_live[0] = 0;
        }
        if (logged >= w.log_count || logged >= 24) {
            calls_match = false;
            break;
        }
        const Logged& mine = w.log[logged++];
        if (mine.called != called || mine.count != call.argument_count) {
            std::printf(
                "call %d: engine %d with %d, program %d with %d\n",
                logged - 1,
                mine.called,
                mine.count,
                called,
                call.argument_count
            );
            calls_match = false;
            break;
        }
        for (int a = 0; a < mine.count; ++a) {
            if (!(mine.arguments[a] == ref_of(call.arguments[a]))) {
                std::printf(
                    "call %d argument %d: engine %d:%lld, program %d:%lld\n",
                    logged - 1,
                    a,
                    mine.arguments[a].buffer,
                    static_cast<long long>(mine.arguments[a].offset),
                    call.arguments[a].buffer,
                    static_cast<long long>(call.arguments[a].offset)
                );
                calls_match = false;
            }
        }
    }
    note(outcome, calls_match && logged == w.log_count, "the calls");
    note(outcome, std::memcmp(live, w.in_use, sizeof live) == 0, "the order slots in use");
    note(
        outcome,
        std::memcmp(goal_live, w.goal_in_use, sizeof goal_live) == 0,
        "the goal slots in use"
    );
}

/// No calls recorded for a routine: an empty list.
struct NoCall {
    int called{};
    uint8_t argument_count{};
    Ref arguments[1]{};
    Ref result{};
};

/// No byte changes recorded for a routine: an empty list.
struct NoChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

/// Slots 1 up to the last one that names itself hold live orders.
template <typename C>
uint32_t used_of(const C& c) {
    const bool named[slot_count] = {
        false,
        c.orders_o1_self.buffer != -1,
        c.orders_o2_self.buffer != -1,
        c.orders_o3_self.buffer != -1,
        c.orders_o4_self.buffer != -1,
        c.orders_o5_self.buffer != -1,
        c.orders_o6_self.buffer != -1,
        c.orders_o7_self.buffer != -1,
        c.orders_o8_self.buffer != -1,
        c.orders_o9_self.buffer != -1
    };
    uint32_t used = 1;
    for (uint32_t s = 1; s < slot_count; ++s) {
        if (named[s]) {
            used = s + 1;
        }
    }
    return used;
}

KingdomsOrder* order_or_null(World& w, const Ref& r) {
    const uint32_t slot = slot_from(r);
    return slot == 0 ? nullptr : &w.orders[slot];
}

KingdomsUnit* unit_or_null(World& w, const Ref& r) {
    const int index = unit_index(r);
    return index < 0 ? nullptr : &w.units[index];
}

/// The case's three points buffer words a reference names, or null.
template <typename C>
const int32_t* point_or_null(const Ref& r, const C& c) {
    if (r.buffer == -1 && r.offset == 0) {
        return nullptr;
    }
    OA_CHECK(r.buffer == b_position);
    if (r.offset == 0x10) {
        return c.points_from;
    }
    if (r.offset == 0x20) {
        return c.points_to;
    }
    return c.points_at;
}

/// What the case's stubbed calls answered, for the engine's fakes to answer.
template <typename Call>
void answers(World& w, const Call* calls, uint32_t first, uint32_t count) {
    for (uint32_t i = first; i < first + count; ++i) {
        const int called = static_cast<int>(calls[i].called);
        if (called == c_find) {
            w.find_result = static_cast<int32_t>(address_of(ref_of(calls[i].result)));
        } else if (called == c_weapon) {
            w.weapon_result = address_of(ref_of(calls[i].result));
        }
    }
}

void check_order_set_kind() {
    int differing = 0;
    for (const auto& c : order_set_kind_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_set_kind", c.name};
        orders::order_set_kind(
            w.orders[slot_from(ref_of(c.order))], static_cast<uint8_t>(c.kind), w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            order_set_kind_changes,
            c.first_change,
            c.change_count,
            static_cast<const NoCall*>(nullptr),
            0u,
            0u,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_set_kind: %d case(s) differ\n", differing);
}

void check_order_unlink_and_destroy() {
    int differing = 0;
    for (const auto& c : order_unlink_and_destroy_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_unlink_and_destroy_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_unlink_and_destroy", c.name};
        orders::order_unlink_and_destroy(
            w.units[unit_index(ref_of(c.unit))], w.orders[slot_from(ref_of(c.order))], w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            order_unlink_and_destroy_changes,
            c.first_change,
            c.change_count,
            order_unlink_and_destroy_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_unlink_and_destroy: %d case(s) differ\n", differing);
}

void check_order_move_to_queue_tail() {
    int differing = 0;
    for (const auto& c : order_move_to_queue_tail_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_move_to_queue_tail", c.name};
        orders::order_move_to_queue_tail(
            w.units[unit_index(ref_of(c.unit))], order_or_null(w, ref_of(c.order)), w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            order_move_to_queue_tail_changes,
            c.first_change,
            c.change_count,
            static_cast<const NoCall*>(nullptr),
            0u,
            0u,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_move_to_queue_tail: %d case(s) differ\n", differing);
}

void check_order_insert_in_queue() {
    int differing = 0;
    for (const auto& c : order_insert_in_queue_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_insert_in_queue_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_insert_in_queue", c.name};
        orders::order_insert_in_queue(
            w.units[unit_index(ref_of(c.unit))],
            order_or_null(w, ref_of(c.order)),
            order_or_null(w, ref_of(c.before)),
            w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            order_insert_in_queue_changes,
            c.first_change,
            c.change_count,
            order_insert_in_queue_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_insert_in_queue: %d case(s) differ\n", differing);
}

void check_order_queue_at_head() {
    int differing = 0;
    for (const auto& c : order_queue_at_head_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_queue_at_head_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_queue_at_head", c.name};
        orders::order_queue_at_head(
            w.units[unit_index(ref_of(c.unit))], order_or_null(w, ref_of(c.order)), w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            order_queue_at_head_changes,
            c.first_change,
            c.change_count,
            order_queue_at_head_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_queue_at_head: %d case(s) differ\n", differing);
}

void check_order_queue_front_or_drop() {
    int differing = 0;
    for (const auto& c : order_queue_front_or_drop_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_queue_front_or_drop_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_queue_front_or_drop", c.name};
        orders::order_queue_front_or_drop(
            w.units[unit_index(ref_of(c.unit))], order_or_null(w, ref_of(c.order)), w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            order_queue_front_or_drop_changes,
            c.first_change,
            c.change_count,
            order_queue_front_or_drop_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_queue_front_or_drop: %d case(s) differ\n", differing);
}

void check_order_queue_interrupt() {
    int differing = 0;
    for (const auto& c : order_queue_interrupt_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_queue_interrupt_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_queue_interrupt", c.name};
        orders::order_queue_interrupt(
            w.units[unit_index(ref_of(c.unit))], order_or_null(w, ref_of(c.order)), w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            order_queue_interrupt_changes,
            c.first_change,
            c.change_count,
            order_queue_interrupt_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_queue_interrupt: %d case(s) differ\n", differing);
}

// clang-format off
// Reference cases, generated: set wpgrxvpwhv, 11 cases. Do not edit by hand.
enum MakeUnitLinkBuffer : int8_t { make_unit_link_link, make_unit_link_unit };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MakeUnitLinkRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MakeUnitLinkCase {
    MakeUnitLinkRef self{};
    MakeUnitLinkRef actor{};
    uint32_t extra{};
    MakeUnitLinkRef link_target{};
    MakeUnitLinkRef link_next{};
    uint32_t link_object{};
    MakeUnitLinkRef unit_list{};
    uint32_t unit_flags{};
    MakeUnitLinkRef result{};
    /// Index into make_unit_link_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr MakeUnitLinkCase make_unit_link_cases[] = {
    {{make_unit_link_link, 0}, {-1, 0}, 0u, {-1, 13}, {-1, 17}, 19u, {-1, 5}, 0u, {make_unit_link_link, 0}, 0, 6},
    {{make_unit_link_link, 0}, {make_unit_link_unit, 0}, 2147549183u, {-1, 13}, {-1, 17}, 19u, {-1, 5}, 0u, {make_unit_link_link, 0}, 6, 8},
    {{make_unit_link_link, 0}, {make_unit_link_unit, 0}, 0u, {-1, 13}, {-1, 17}, 19u, {-1, 0}, 16777216u, {make_unit_link_link, 0}, 14, 10},
    {{make_unit_link_link, 0}, {make_unit_link_unit, 0}, 2147549183u, {-1, 13}, {-1, 17}, 19u, {-1, 5}, 16781312u, {make_unit_link_link, 0}, 24, 8},
    {{make_unit_link_link, 0}, {make_unit_link_unit, 0}, 0u, {-1, 13}, {-1, 17}, 19u, {-1, 5}, 16777217u, {make_unit_link_link, 0}, 32, 11},
    {{make_unit_link_link, 0}, {make_unit_link_unit, 0}, 2147549183u, {-1, 13}, {-1, 17}, 19u, {-1, 5}, 4096u, {make_unit_link_link, 0}, 43, 8},
    {{make_unit_link_link, 0}, {make_unit_link_unit, 0}, 0u, {-1, 13}, {-1, 17}, 19u, {-1, 5}, 4294967295u, {make_unit_link_link, 0}, 51, 6},
    {{make_unit_link_link, 0}, {make_unit_link_unit, 0}, 2147549183u, {-1, 13}, {-1, 17}, 19u, {-1, 5}, 2147483648u, {make_unit_link_link, 0}, 57, 8},
    {{make_unit_link_link, 0}, {make_unit_link_unit, 0}, 0u, {-1, 13}, {-1, 17}, 19u, {-1, 5}, 16779264u, {make_unit_link_link, 0}, 65, 11},
    {{make_unit_link_link, 0}, {make_unit_link_unit, 0}, 2147549183u, {-1, 13}, {-1, 17}, 19u, {-1, 5}, 1u, {make_unit_link_link, 0}, 76, 8},
    {{make_unit_link_link, 0}, {make_unit_link_unit, 0}, 0u, {-1, 13}, {-1, 17}, 19u, {-1, 5}, 2147483649u, {make_unit_link_link, 0}, 84, 6},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MakeUnitLinkChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MakeUnitLinkChange make_unit_link_changes[] = {
    {make_unit_link_link, 0, 0xf4},
    {make_unit_link_link, 1, 0x31},
    {make_unit_link_link, 2, 0x5f},
    {make_unit_link_link, 4, 0x00},
    {make_unit_link_link, 8, 0x00},
    {make_unit_link_link, 12, 0x00},
    {make_unit_link_link, 0, 0xf4},
    {make_unit_link_link, 1, 0x31},
    {make_unit_link_link, 2, 0x5f},
    {make_unit_link_link, 4, 0x00},
    {make_unit_link_link, 8, 0x00},
    {make_unit_link_link, 12, 0xff},
    {make_unit_link_link, 13, 0xff},
    {make_unit_link_link, 15, 0x80},
    {make_unit_link_link, 0, 0xf4},
    {make_unit_link_link, 1, 0x31},
    {make_unit_link_link, 2, 0x5f},
    {make_unit_link_link, 4, 0x00},
    {make_unit_link_link, 5, 0x11},
    {make_unit_link_link, 7, 0x38},
    {make_unit_link_link, 8, 0x00},
    {make_unit_link_link, 12, 0x00},
    {make_unit_link_unit, 197, 0x10},
    {make_unit_link_unit, 199, 0x38},
    {make_unit_link_link, 0, 0xf4},
    {make_unit_link_link, 1, 0x31},
    {make_unit_link_link, 2, 0x5f},
    {make_unit_link_link, 4, 0x00},
    {make_unit_link_link, 8, 0x00},
    {make_unit_link_link, 12, 0xff},
    {make_unit_link_link, 13, 0xff},
    {make_unit_link_link, 15, 0x80},
    {make_unit_link_link, 0, 0xf4},
    {make_unit_link_link, 1, 0x31},
    {make_unit_link_link, 2, 0x5f},
    {make_unit_link_link, 4, 0x00},
    {make_unit_link_link, 5, 0x11},
    {make_unit_link_link, 7, 0x38},
    {make_unit_link_link, 8, 0x05},
    {make_unit_link_link, 12, 0x00},
    {make_unit_link_unit, 196, 0x00},
    {make_unit_link_unit, 197, 0x10},
    {make_unit_link_unit, 199, 0x38},
    {make_unit_link_link, 0, 0xf4},
    {make_unit_link_link, 1, 0x31},
    {make_unit_link_link, 2, 0x5f},
    {make_unit_link_link, 4, 0x00},
    {make_unit_link_link, 8, 0x00},
    {make_unit_link_link, 12, 0xff},
    {make_unit_link_link, 13, 0xff},
    {make_unit_link_link, 15, 0x80},
    {make_unit_link_link, 0, 0xf4},
    {make_unit_link_link, 1, 0x31},
    {make_unit_link_link, 2, 0x5f},
    {make_unit_link_link, 4, 0x00},
    {make_unit_link_link, 8, 0x00},
    {make_unit_link_link, 12, 0x00},
    {make_unit_link_link, 0, 0xf4},
    {make_unit_link_link, 1, 0x31},
    {make_unit_link_link, 2, 0x5f},
    {make_unit_link_link, 4, 0x00},
    {make_unit_link_link, 8, 0x00},
    {make_unit_link_link, 12, 0xff},
    {make_unit_link_link, 13, 0xff},
    {make_unit_link_link, 15, 0x80},
    {make_unit_link_link, 0, 0xf4},
    {make_unit_link_link, 1, 0x31},
    {make_unit_link_link, 2, 0x5f},
    {make_unit_link_link, 4, 0x00},
    {make_unit_link_link, 5, 0x11},
    {make_unit_link_link, 7, 0x38},
    {make_unit_link_link, 8, 0x05},
    {make_unit_link_link, 12, 0x00},
    {make_unit_link_unit, 196, 0x00},
    {make_unit_link_unit, 197, 0x10},
    {make_unit_link_unit, 199, 0x38},
    {make_unit_link_link, 0, 0xf4},
    {make_unit_link_link, 1, 0x31},
    {make_unit_link_link, 2, 0x5f},
    {make_unit_link_link, 4, 0x00},
    {make_unit_link_link, 8, 0x00},
    {make_unit_link_link, 12, 0xff},
    {make_unit_link_link, 13, 0xff},
    {make_unit_link_link, 15, 0x80},
    {make_unit_link_link, 0, 0xf4},
    {make_unit_link_link, 1, 0x31},
    {make_unit_link_link, 2, 0x5f},
    {make_unit_link_link, 4, 0x00},
    {make_unit_link_link, 8, 0x00},
    {make_unit_link_link, 12, 0x00},
};
// End of reference cases wpgrxvpwhv.

// Reference cases, generated: set pmxpqwtrvm, 11 cases. Do not edit by hand.
enum AttachUnitLinkBuffer : int8_t { attach_unit_link_link, attach_unit_link_unit };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AttachUnitLinkRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AttachUnitLinkCase {
    AttachUnitLinkRef self{};
    AttachUnitLinkRef actor{};
    AttachUnitLinkRef link_target{};
    AttachUnitLinkRef link_next{};
    uint32_t link_object{};
    AttachUnitLinkRef unit_list{};
    uint32_t unit_flags{};
    /// Index into attach_unit_link_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr AttachUnitLinkCase attach_unit_link_cases[] = {
    {{attach_unit_link_link, 0}, {-1, 0}, {-1, 13}, {-1, 17}, 19u, {-1, 5}, 0u, 0, 2},
    {{attach_unit_link_link, 0}, {attach_unit_link_unit, 0}, {-1, 13}, {-1, 17}, 19u, {-1, 5}, 0u, 2, 2},
    {{attach_unit_link_link, 0}, {attach_unit_link_unit, 0}, {-1, 13}, {-1, 17}, 19u, {-1, 0}, 16777216u, 4, 6},
    {{attach_unit_link_link, 0}, {attach_unit_link_unit, 0}, {-1, 13}, {-1, 17}, 19u, {-1, 5}, 16781312u, 10, 2},
    {{attach_unit_link_link, 0}, {attach_unit_link_unit, 0}, {-1, 13}, {-1, 17}, 19u, {-1, 5}, 16777217u, 12, 7},
    {{attach_unit_link_link, 0}, {attach_unit_link_unit, 0}, {-1, 13}, {-1, 17}, 19u, {-1, 5}, 4096u, 19, 2},
    {{attach_unit_link_link, 0}, {attach_unit_link_unit, 0}, {-1, 13}, {-1, 17}, 19u, {-1, 5}, 4294967295u, 21, 2},
    {{attach_unit_link_link, 0}, {attach_unit_link_unit, 0}, {-1, 13}, {-1, 17}, 19u, {-1, 5}, 2147483648u, 23, 2},
    {{attach_unit_link_link, 0}, {attach_unit_link_unit, 0}, {-1, 13}, {-1, 17}, 19u, {-1, 5}, 16779264u, 25, 7},
    {{attach_unit_link_link, 0}, {attach_unit_link_unit, 0}, {-1, 13}, {-1, 17}, 19u, {-1, 5}, 1u, 32, 2},
    {{attach_unit_link_link, 0}, {attach_unit_link_unit, 0}, {-1, 13}, {-1, 17}, 19u, {-1, 5}, 2147483649u, 34, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AttachUnitLinkChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AttachUnitLinkChange attach_unit_link_changes[] = {
    {attach_unit_link_link, 4, 0x00},
    {attach_unit_link_link, 8, 0x00},
    {attach_unit_link_link, 4, 0x00},
    {attach_unit_link_link, 8, 0x00},
    {attach_unit_link_link, 4, 0x00},
    {attach_unit_link_link, 5, 0x11},
    {attach_unit_link_link, 7, 0x38},
    {attach_unit_link_link, 8, 0x00},
    {attach_unit_link_unit, 197, 0x10},
    {attach_unit_link_unit, 199, 0x38},
    {attach_unit_link_link, 4, 0x00},
    {attach_unit_link_link, 8, 0x00},
    {attach_unit_link_link, 4, 0x00},
    {attach_unit_link_link, 5, 0x11},
    {attach_unit_link_link, 7, 0x38},
    {attach_unit_link_link, 8, 0x05},
    {attach_unit_link_unit, 196, 0x00},
    {attach_unit_link_unit, 197, 0x10},
    {attach_unit_link_unit, 199, 0x38},
    {attach_unit_link_link, 4, 0x00},
    {attach_unit_link_link, 8, 0x00},
    {attach_unit_link_link, 4, 0x00},
    {attach_unit_link_link, 8, 0x00},
    {attach_unit_link_link, 4, 0x00},
    {attach_unit_link_link, 8, 0x00},
    {attach_unit_link_link, 4, 0x00},
    {attach_unit_link_link, 5, 0x11},
    {attach_unit_link_link, 7, 0x38},
    {attach_unit_link_link, 8, 0x05},
    {attach_unit_link_unit, 196, 0x00},
    {attach_unit_link_unit, 197, 0x10},
    {attach_unit_link_unit, 199, 0x38},
    {attach_unit_link_link, 4, 0x00},
    {attach_unit_link_link, 8, 0x00},
    {attach_unit_link_link, 4, 0x00},
    {attach_unit_link_link, 8, 0x00},
};
// End of reference cases pmxpqwtrvm.
// clang-format on

template <class Case, class Change>
void check_unit_link(const Case& item, const Change* changes) {
    using oa::kingdoms::sim::movement::AirborneLink;
    constexpr auto self = recorded_first_buffer;
    constexpr auto target = self + recorded_step(sizeof(AirborneLink));
    KingdomsUnit unit{};
    unit.flags = item.unit_flags;
    unit.callback_list = static_cast<uint32_t>(item.unit_list.offset);
    AirborneLink link{
        0,
        static_cast<uint32_t>(item.link_target.offset),
        static_cast<uint32_t>(item.link_next.offset),
        item.link_object
    };
    auto after_link = link;
    auto after_unit = unit;
    for (auto i = item.first_change; i != item.first_change + item.change_count; ++i) {
        const auto& change = changes[i];
        if (change.buffer == item.self.buffer) {
            OA_CHECK(change.offset < sizeof link);
            if (change.offset < sizeof link)
                reinterpret_cast<unsigned char*>(&after_link)[change.offset] = change.value;
        } else {
            OA_CHECK(change.buffer == item.actor.buffer && change.offset < sizeof unit);
            if (change.offset < sizeof unit)
                reinterpret_cast<unsigned char*>(&after_unit)[change.offset] = change.value;
        }
    }
    auto* actor = item.actor.buffer < 0 ? nullptr : &unit;
    if constexpr (requires { item.extra; }) {
        OA_CHECK(item.result.buffer == item.self.buffer && item.result.offset == 0);
        OA_CHECK(&orders::make_unit_link(link, self, actor, target, item.extra) == &link);
        // The reference method table corresponds to the base callback.
        after_link.head = 0;
    } else {
        orders::boneyards_link_object_by_flags(link, self, actor, target);
    }
    OA_CHECK(std::memcmp(&link, &after_link, sizeof link) == 0);
    OA_CHECK(std::memcmp(&unit, &after_unit, sizeof unit) == 0);
}

void check_order_construct() {
    for (const auto& item : make_unit_link_cases)
        check_unit_link(item, make_unit_link_changes);
    for (const auto& item : attach_unit_link_cases)
        check_unit_link(item, attach_unit_link_changes);

    int differing = 0;
    for (const auto& c : order_construct_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_construct", c.name};
        const uint32_t slot = slot_from(ref_of(c.order));
        w.in_use[slot] = 1;
        ++used;
        orders::order_construct(
            w.orders[slot],
            static_cast<uint8_t>(c.kind),
            unit_or_null(w, ref_of(c.link)),
            point_or_null(ref_of(c.position), c),
            static_cast<int32_t>(c.count),
            static_cast<int32_t>(c.extra),
            static_cast<int32_t>(c.limit),
            c.span0,
            c.span1,
            c.span2,
            c.span3,
            c.span4,
            c.span5,
            w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            order_construct_changes,
            c.first_change,
            c.change_count,
            static_cast<const NoCall*>(nullptr),
            0u,
            0u,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_construct: %d case(s) differ\n", differing);
}

void check_order_ensure_parked() {
    int differing = 0;
    for (const auto& c : order_ensure_parked_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_ensure_parked_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_ensure_parked", c.name};
        orders::order_ensure_parked(
            w.units[unit_index(ref_of(c.unit))], w.orders[slot_from(ref_of(c.order))], w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            order_ensure_parked_changes,
            c.first_change,
            c.change_count,
            order_ensure_parked_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_ensure_parked: %d case(s) differ\n", differing);
}

void check_order_issue_built() {
    int differing = 0;
    for (const auto& c : order_issue_built_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_issue_built_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_issue_built", c.name};
        orders::order_issue_built(
            static_cast<uint8_t>(c.kind),
            static_cast<int32_t>(c.drop_gate),
            w.units[unit_index(ref_of(c.unit))],
            unit_or_null(w, ref_of(c.link)),
            point_or_null(ref_of(c.position), c),
            static_cast<int32_t>(c.count),
            static_cast<int32_t>(c.extra),
            static_cast<int32_t>(c.queue_mode),
            static_cast<int32_t>(c.rectangle),
            point_or_null(ref_of(c.span_from), c),
            point_or_null(ref_of(c.span_to), c),
            w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            order_issue_built_changes,
            c.first_change,
            c.change_count,
            order_issue_built_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_issue_built: %d case(s) differ\n", differing);
}

void check_sim_issue_pickup() {
    int differing = 0;
    for (const auto& c : sim_issue_pickup_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, sim_issue_pickup_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"sim_issue_pickup", c.name};
        const int32_t got = orders::sim_issue_pickup(
            static_cast<uint8_t>(c.kind),
            static_cast<int32_t>(c.search),
            static_cast<int32_t>(c.queue_mode),
            w.units[unit_index(ref_of(c.unit))],
            unit_or_null(w, ref_of(c.target)),
            point_or_null(ref_of(c.position), c),
            static_cast<int32_t>(c.type_index),
            static_cast<int32_t>(c.extra),
            static_cast<int32_t>(c.keep),
            static_cast<int32_t>(c.footprint),
            w.env
        );
        note(outcome, static_cast<uint8_t>(got) == c.result, "the result");
        check_case(
            outcome,
            w,
            before,
            used,
            sim_issue_pickup_changes,
            c.first_change,
            c.change_count,
            sim_issue_pickup_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("sim_issue_pickup: %d case(s) differ\n", differing);
}

void check_sim_queue_chosen_order() {
    int differing = 0;
    for (const auto& c : sim_queue_chosen_order_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, sim_queue_chosen_order_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"sim_queue_chosen_order", c.name};
        const int32_t got = orders::sim_queue_chosen_order(
            w.units[unit_index(ref_of(c.unit))],
            w.units[unit_index(ref_of(c.other))],
            static_cast<int32_t>(c.engage),
            point_or_null(ref_of(c.position), c),
            static_cast<int32_t>(c.counted),
            static_cast<int32_t>(c.force),
            w.env
        );
        note(outcome, static_cast<uint32_t>(got) == c.result, "the result");
        check_case(
            outcome,
            w,
            before,
            used,
            sim_queue_chosen_order_changes,
            c.first_change,
            c.change_count,
            sim_queue_chosen_order_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("sim_queue_chosen_order: %d case(s) differ\n", differing);
}

void check_order_pick_nearby_builder() {
    int differing = 0;
    for (const auto& c : order_pick_nearby_builder_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_pick_nearby_builder_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_pick_nearby_builder", c.name};
        const uint32_t got =
            orders::order_pick_nearby_builder(w.units[unit_index(ref_of(c.unit))], w.env);
        note(outcome, got == c.result, "the result");
        int picks = 0;
        for (int i = 0; i < w.log_count && i < 24; ++i) {
            picks += w.log[i].called == c_nearby ? 1 : 0;
        }
        note(outcome, w.weapon_range_calls == 2 * picks, "the weapon range asked");
        check_case(
            outcome,
            w,
            before,
            used,
            static_cast<const NoChange*>(nullptr),
            0u,
            0u,
            order_pick_nearby_builder_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_pick_nearby_builder: %d case(s) differ\n", differing);
}

void check_order_attach_circle() {
    int differing = 0;
    for (const auto& c : order_attach_circle_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_attach_circle_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_attach_circle", c.name};
        orders::order_attach_circle(
            w.orders[slot_from(ref_of(c.order))],
            point_or_null(ref_of(c.position), c),
            c.extra,
            w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            static_cast<const NoChange*>(nullptr),
            0u,
            0u,
            order_attach_circle_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_attach_circle: %d case(s) differ\n", differing);
}

void check_order_attach_ring() {
    int differing = 0;
    for (const auto& c : order_attach_ring_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_attach_ring_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_attach_ring", c.name};
        orders::order_attach_ring(
            w.orders[slot_from(ref_of(c.order))],
            point_or_null(ref_of(c.position), c),
            c.radius,
            c.extra,
            w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            static_cast<const NoChange*>(nullptr),
            0u,
            0u,
            order_attach_ring_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_attach_ring: %d case(s) differ\n", differing);
}

void check_order_attach_rect() {
    int differing = 0;
    for (const auto& c : order_attach_rect_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_attach_rect_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_attach_rect", c.name};
        orders::order_attach_rect(w.orders[slot_from(ref_of(c.order))], c.first, c.second, w.env);
        check_case(
            outcome,
            w,
            before,
            used,
            static_cast<const NoChange*>(nullptr),
            0u,
            0u,
            order_attach_rect_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_attach_rect: %d case(s) differ\n", differing);
}

void check_sim_script_start_building() {
    int differing = 0;
    for (const auto& c : sim_script_start_building_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, sim_script_start_building_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"sim_script_start_building", c.name};
        orders::sim_script_start_building(
            w.units[unit_index(ref_of(c.unit))],
            w.orders[slot_from(ref_of(c.order))],
            static_cast<uint16_t>(c.word),
            w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            sim_script_start_building_changes,
            c.first_change,
            c.change_count,
            sim_script_start_building_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("sim_script_start_building: %d case(s) differ\n", differing);
}

void check_order_destroy() {
    int differing = 0;
    for (const auto& c : order_destroy_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_destroy_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_destroy", c.name};
        orders::order_destroy(w.orders[slot_from(ref_of(c.order))], w.env);
        check_case(
            outcome,
            w,
            before,
            used,
            order_destroy_changes,
            c.first_change,
            c.change_count,
            order_destroy_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_destroy: %d case(s) differ\n", differing);
}

// ---- The three feature tests ------------------------------------------------------------

constexpr uint32_t feature_buffer_sizes[4] = {13u * 14u, 0x140u, 0x60u, 0x1a000u};

constexpr uint32_t feature_place(int index) {
    uint32_t at = recorded_first_buffer;
    for (int i = 0; i < index; ++i) {
        at += recorded_step(feature_buffer_sizes[i]);
    }
    return at;
}

struct FeatureWorld {
    std::unique_ptr<KingdomsFeature[]> defs{std::make_unique<KingdomsFeature[]>(0x10000)};
    std::unique_ptr<FeatureAnimation[]> anims{std::make_unique<FeatureAnimation[]>(0x400)};
    std::unique_ptr<KingdomsGame> game{std::make_unique<KingdomsGame>()};
    MapPlot plots[13]{};
};

template <typename C, typename R>
int32_t run_feature(
    FeatureWorld& w,
    const C& c,
    int32_t (*routine)(
        const MapPlot*, const KingdomsGame&, const KingdomsFeature*, const FeatureAnimation*
    ),
    R
) {
    const uint16_t features[13] = {
        c.plots_p0_feature,
        c.plots_p1_feature,
        c.plots_p2_feature,
        c.plots_p3_feature,
        c.plots_p4_feature,
        c.plots_p5_feature,
        c.plots_p6_feature,
        c.plots_p7_feature,
        c.plots_p8_feature,
        c.plots_p9_feature,
        c.plots_p10_feature,
        c.plots_p11_feature,
        c.plots_p12_feature
    };
    const uint16_t backs[13] = {
        c.plots_p0_back,
        c.plots_p1_back,
        c.plots_p2_back,
        c.plots_p3_back,
        c.plots_p4_back,
        c.plots_p5_back,
        c.plots_p6_back,
        c.plots_p7_back,
        c.plots_p8_back,
        c.plots_p9_back,
        c.plots_p10_back,
        c.plots_p11_back,
        c.plots_p12_back
    };
    const uint16_t marks[13] = {
        c.plots_p0_marks,
        c.plots_p1_marks,
        c.plots_p2_marks,
        c.plots_p3_marks,
        c.plots_p4_marks,
        c.plots_p5_marks,
        c.plots_p6_marks,
        c.plots_p7_marks,
        c.plots_p8_marks,
        c.plots_p9_marks,
        c.plots_p10_marks,
        c.plots_p11_marks,
        c.plots_p12_marks
    };
    for (int i = 0; i < 13; ++i) {
        w.plots[i] = MapPlot{};
        w.plots[i].feature = features[i];
        w.plots[i].back_z = static_cast<uint8_t>(backs[i]);
        w.plots[i].back_x = static_cast<uint8_t>(backs[i] >> 8);
        w.plots[i].marks = marks[i];
    }
    // The case placed the one definition and the one animation the routine reads
    // at the start of their buffers; the tables' bases say which index each is.
    const auto table_base = [](const R& r) {
        return r.buffer == -1 ? static_cast<uint32_t>(r.offset)
                              : feature_place(r.buffer) + static_cast<uint32_t>(r.offset);
    };
    const uint32_t def_index = (feature_place(1) - table_base(c.game_feature_defs)) / 0x140u;
    const uint32_t anim_index = (feature_place(2) - table_base(c.game_anims)) / 0x60u;
    OA_CHECK(def_index < 0x10000u && anim_index < 0x400u);
    w.defs[def_index % 0x10000u].flags = c.feature_defs_flags;
    w.anims[anim_index % 0x400u].allow = c.anims_allow;
    w.game->map_tiles_x = static_cast<decltype(w.game->map_tiles_x)>(c.game_tiles_x);
    w.game->feature_def_count = c.game_feature_count;
    const MapPlot* plot = c.plot.buffer == -1 ? nullptr : &w.plots[12];
    const int32_t got = routine(plot, *w.game, w.defs.get(), w.anims.get());
    w.defs[def_index % 0x10000u].flags = 0;
    w.anims[anim_index % 0x400u].allow = 0;
    return got;
}

void check_features() {
    FeatureWorld w;
    int failed = 0;
    for (const auto& c : feature_low_byte_mark_cases) {
        const int32_t got = run_feature(w, c, orders::feature_low_byte_mark, c.plot);
        failed += got != c.result ? 1 : 0;
        OA_CHECK(got == c.result);
    }
    for (const auto& c : feature_wide_mark_cases) {
        const int32_t got = run_feature(w, c, orders::feature_wide_mark, c.plot);
        failed += got != c.result ? 1 : 0;
        OA_CHECK(got == c.result);
    }
    for (const auto& c : feature_flight_mark_cases) {
        const int32_t got = run_feature(w, c, orders::feature_flight_mark, c.plot);
        failed += got != c.result ? 1 : 0;
        OA_CHECK(got == c.result);
    }
    std::printf("feature cases differing: %d\n", failed);
}

// ---- Layout, stores and the ends of the program ---------------------------------------------

void check_layout() {
    OA_CHECK(orders::order_queue_not_implemented.size() == 4);
    OA_CHECK(sizeof(KingdomsOrder) == 0x72);
    OA_CHECK(offsetof(KingdomsOrder, kind) == 0x4);
    OA_CHECK(offsetof(KingdomsOrder, wake_tick) == 0xa);
    OA_CHECK(offsetof(KingdomsOrder, bound) == 0xe);
    OA_CHECK(offsetof(KingdomsOrder, target) == 0x16);
    OA_CHECK(offsetof(KingdomsOrder, link_next) == 0x1a);
    OA_CHECK(offsetof(KingdomsOrder, self) == 0x1e);
    OA_CHECK(offsetof(KingdomsOrder, pos_x) == 0x22);
    OA_CHECK(offsetof(KingdomsOrder, mark_x) == 0x2e);
    OA_CHECK(offsetof(KingdomsOrder, span_a) == 0x36);
    OA_CHECK(offsetof(KingdomsOrder, count) == 0x4e);
    OA_CHECK(offsetof(KingdomsOrder, marks) == 0x5a);
    OA_CHECK(offsetof(KingdomsOrder, next) == 0x66);
    OA_CHECK(offsetof(KingdomsOrder, tail_b) == 0x6e);
    OA_CHECK(sizeof(ScriptKind) == 0x19);
    OA_CHECK(offsetof(ScriptKind, handler) == 0x4);
    OA_CHECK(offsetof(ScriptKind, marks) == 0x11);
    OA_CHECK(sizeof(SavedOrder) == 0x52);
    OA_CHECK(offsetof(SavedOrder, kind) == 0x8);
    OA_CHECK(offsetof(SavedOrder, tail_a) == 0x4e);
    OA_CHECK(orders::goal_slot_bytes == 0x38);
}

/// Orders made and destroyed, many more than the store holds, reuse its slots.
void check_store_reuse() {
    World w;
    g_world = &w;
    Image image{};
    load(w, order_queue_at_head_cases[0], image, 2);
    w.players[0].occupied = 1;
    w.players[0].status = 1;
    w.units[0].flags = OA_KINGDOMS_UNIT_ALIVE;
    w.units[0].node_list = 0;
    w.units[0].flagged_node_list = 0;
    w.units[0].activity = 0;
    w.units[0].script_bits = 0;
    w.kinds[1].marks = 0;
    for (int s = 1; s < slot_count; ++s) {
        w.in_use[s] = 0;
    }
    w.store.capacity = 4;
    w.store.cursor = 0;
    const int32_t at[3] = {1, 2, 3};
    for (int round = 0; round < 40; ++round) {
        orders::order_issue_built(
            1, 1, w.units[0], nullptr, at, 0, 0, 1, 0, nullptr, nullptr, w.env
        );
        OA_CHECK(w.units[0].node_list != 0);
        KingdomsOrder& queued = w.orders[w.units[0].node_list];
        orders::order_unlink_and_destroy(w.units[0], queued, w.env);
        w.log_count = 0;
    }
    int live = 0;
    for (int s = 0; s < slot_count; ++s) {
        live += w.in_use[s];
    }
    OA_CHECK(live == 0);
    OA_CHECK(w.units[0].node_list == 0);
}

#ifndef _WIN32
void expect_program_end(const char* expected, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_fds[1], STDERR_FILENO) != -1) {
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            call();
        }
        _exit(0);
    }
    close(pipe_fds[1]);
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0) {
            break;
        }
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    if (std::strcmp(buffer, expected) != 0) {
        std::printf("program end: wanted \"%s\", got \"%s\"\n", expected, buffer);
    }
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

World& fresh_world() {
    static World w;
    g_world = &w;
    Image image{};
    load(w, order_queue_at_head_cases[0], image, 2);
    return w;
}

void end_unset_script() {
    World& w = fresh_world();
    w.env.hooks.script_at = nullptr;
    w.in_use[3] = 1;
    orders::order_construct(w.orders[3], 1, nullptr, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, 0, w.env);
}

void end_full_orders() {
    World& w = fresh_world();
    w.store.capacity = 2;
    w.in_use[1] = 1;
    orders::order_issue_built(
        1, 1, w.units[0], nullptr, nullptr, 0, 0, 1, 0, nullptr, nullptr, w.env
    );
}

void end_full_goals() {
    World& w = fresh_world();
    w.goals.slot_count = 1;
    w.goal_in_use[0] = 1;
    w.orders[1].bound = places.at[b_units];
    w.defs[(w.units[0].def - places.at[b_defs]) / def_bytes].trait_flags = 0;
    const int32_t at[3] = {1, 2, 3};
    orders::order_attach_circle(w.orders[1], at, 1, w.env);
}

void end_bad_goal_token() {
    World& w = fresh_world();
    orders::goal_store_release(w.goals, 3);
}

void end_missing_seat() {
    World& w = fresh_world();
    w.env.hooks.player_from_ref = [](void*, oa_ref32) -> KingdomsPlayer* { return nullptr; };
    orders::order_insert_in_queue(w.units[0], &w.orders[1], nullptr, w.env);
}

void end_pickup_target() {
    World& w = fresh_world();
    w.names[0] = 5;
    w.units[0].node_list = 0;
    orders::sim_issue_pickup(5, 0, 1, w.units[0], nullptr, nullptr, 0, 0, 0, 0, w.env);
}

void end_saved_order() {
    World& w = fresh_world();
    (void)orders::sim_parse_build_script(w.orders[1], nullptr, nullptr, nullptr, w.env);
}

void end_saved_type() {
    World& w = fresh_world();
    (void)orders::sim_lookup_unit_type_name(nullptr, 0, w.env);
}

void end_saved_type_write() {
    World& w = fresh_world();
    orders::sim_save_unit_type_name(nullptr, 0, w.env);
}

void end_saved_order_write() {
    World& w = fresh_world();
    (void)orders::sim_lookup_build_script(w.orders[1], w.units[0], nullptr, nullptr, w.env);
}

/// A queue owner that accepts orders: its seat is taken and in play, and it is
/// alive and not held.
World& accepting_world() {
    World& w = fresh_world();
    w.players[0].occupied = 1;
    w.players[0].status = 1;
    w.units[0].flags = OA_KINGDOMS_UNIT_ALIVE;
    w.units[0].node_list = 0;
    w.units[0].flagged_node_list = 0;
    for (int s = 0; s < slot_count; ++s) {
        w.orders[s] = KingdomsOrder{};
    }
    return w;
}

void end_no_activity_table() {
    World& w = accepting_world();
    w.env.activity_hooks = nullptr;
    w.units[0].node_list = 2;
    w.units[0].activity = 8;
    w.orders[2].kind = 1;
    w.orders[1].kind = 1;
    orders::order_insert_in_queue(w.units[0], &w.orders[1], &w.orders[2], w.env);
}

void end_list_past_store() {
    World& w = accepting_world();
    w.store.capacity = 5;
    w.units[0].node_list = 5;
    w.orders[1].kind = 1;
    orders::order_insert_in_queue(w.units[0], &w.orders[1], nullptr, w.env);
}

void end_store_without_orders() {
    World& w = accepting_world();
    w.store.orders = nullptr;
    orders::order_issue_built(
        1, 1, w.units[0], nullptr, nullptr, 0, 0, 1, 0, nullptr, nullptr, w.env
    );
}

void end_free_slot_zero() {
    World& w = accepting_world();
    w.in_use[0] = 1;
    orders::order_queue_at_head(w.units[0], &w.orders[0], w.env);
}

void end_free_past_capacity() {
    World& w = accepting_world();
    w.store.capacity = 5;
    w.in_use[5] = 1;
    orders::order_queue_at_head(w.units[0], &w.orders[5], w.env);
}

void end_goal_store_without_bytes() {
    World& w = fresh_world();
    w.goals.bytes = nullptr;
    w.orders[1].bound = places.at[b_units];
    w.defs[(w.units[0].def - places.at[b_defs]) / def_bytes].trait_flags = 0;
    const int32_t at[3] = {1, 2, 3};
    orders::order_attach_circle(w.orders[1], at, 1, w.env);
}

void end_goal_token_zero() {
    World& w = fresh_world();
    orders::goal_store_release(w.goals, 0);
}
#endif

/// A store whose only free slot is the one it handed out last gives that slot.
void check_last_free_slot() {
    World w;
    g_world = &w;
    Image image{};
    load(w, order_queue_at_head_cases[0], image, 2);
    w.players[0].occupied = 1;
    w.players[0].status = 1;
    w.units[0].flags = OA_KINGDOMS_UNIT_ALIVE;
    w.units[0].node_list = 0;
    w.units[0].flagged_node_list = 0;
    w.kinds[1].marks = 0;
    w.store.capacity = 4;
    w.store.cursor = 2;
    w.in_use[1] = 1;
    w.in_use[2] = 0;
    w.in_use[3] = 1;
    orders::order_issue_built(
        1, 1, w.units[0], nullptr, nullptr, 0, 0, 1, 0, nullptr, nullptr, w.env
    );
    OA_CHECK(w.in_use[2] == 1);
    OA_CHECK(w.units[0].node_list == 2);
    w.goals.cursor = 1;
    w.goal_in_use[0] = 1;
    w.goal_in_use[1] = 0;
    w.goal_in_use[2] = 1;
    w.goal_in_use[3] = 1;
    w.orders[2].bound = places.at[b_units];
    w.defs[(w.units[0].def - places.at[b_defs]) / def_bytes].trait_flags = 0;
    const int32_t at[3] = {1, 2, 3};
    w.log_count = 0;
    orders::order_attach_circle(w.orders[2], at, 1, w.env);
    OA_CHECK(w.goal_in_use[1] == 1);
    OA_CHECK(w.log_count == 2 && w.log[1].called == c_replace);
    OA_CHECK(w.log[1].arguments[1] == (Ref{b_goals, orders::goal_slot_bytes}));
}

/// The last goal slot is given back like any other.
void check_goal_release() {
    World w;
    g_world = &w;
    Image image{};
    load(w, order_queue_at_head_cases[0], image, 2);
    w.goal_in_use[3] = 1;
    orders::goal_store_release(w.goals, 4);
    OA_CHECK(w.goal_in_use[3] == 0);
}

// clang-format off
// Reference cases, generated: set tpjpthgtjg, 2 cases. Do not edit by hand.
enum ClearCallbacksBuffer : int8_t { clear_callbacks_actor, clear_callbacks_node };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearCallbacksRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ClearCallbacksCase {
    const char* name{};
    ClearCallbacksRef unit{};
    ClearCallbacksRef actor_head{};
    /// Index into clear_callbacks_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into clear_callbacks_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ClearCallbacksCase clear_callbacks_cases[] = {
    {"empty", {clear_callbacks_actor, 0}, {-1, 0}, 0, 0, 0, 0},
    {"linked", {clear_callbacks_actor, 0}, {clear_callbacks_node, 0}, 0, 2, 0, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearCallbacksChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ClearCallbacksChange clear_callbacks_changes[] = {
    {clear_callbacks_actor, 197, 0x00},
    {clear_callbacks_actor, 199, 0x00},
};
enum ClearCallbacksCalled : uint8_t { clear_callbacks_calls_notify };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ClearCallbacksCall {
    ClearCallbacksCalled called{};
    uint8_t argument_count{};
    ClearCallbacksRef arguments[1]{};
    ClearCallbacksRef result{};
};
inline constexpr ClearCallbacksCall clear_callbacks_calls[] = {
    {clear_callbacks_calls_notify, 1, {{clear_callbacks_node, 0}}, {-1, 0}},
};
// End of reference cases tpjpthgtjg.
// clang-format on

// clang-format off
// Reference cases, generated: set npssxprxgs, 7 cases. Do not edit by hand.
enum WorkerTargetBuffer : int8_t { worker_target_builder, worker_target_head, worker_target_extra, worker_target_other };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WorkerTargetRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WorkerTargetCase {
    const char* name{};
    WorkerTargetRef unit{};
    WorkerTargetRef builder_first{};
    WorkerTargetRef head_target{};
    WorkerTargetRef head_next{};
    WorkerTargetRef extra_target{};
    WorkerTargetRef result{};
};
inline constexpr WorkerTargetCase worker_target_cases[] = {
    {"0", {-1, 0}, {-1, 0}, {-1, 0}, {worker_target_extra, 0}, {worker_target_other, 0}, {-1, 0}},
    {"1", {worker_target_builder, 0}, {-1, 0}, {-1, 0}, {worker_target_extra, 0}, {worker_target_other, 0}, {-1, 0}},
    {"2", {worker_target_builder, 0}, {worker_target_head, 0}, {-1, 0}, {worker_target_extra, 0}, {worker_target_other, 0}, {-1, 0}},
    {"3", {worker_target_builder, 0}, {worker_target_head, 0}, {worker_target_builder, 0}, {worker_target_extra, 0}, {worker_target_other, 0}, {worker_target_builder, 0}},
    {"4", {worker_target_builder, 0}, {worker_target_head, 0}, {worker_target_other, 0}, {worker_target_extra, 0}, {worker_target_other, 0}, {worker_target_other, 0}},
    {"5", {worker_target_builder, 0}, {-1, 0}, {worker_target_builder, 0}, {worker_target_extra, 0}, {worker_target_other, 0}, {-1, 0}},
    {"6", {-1, 0}, {worker_target_head, 0}, {worker_target_builder, 0}, {worker_target_extra, 0}, {worker_target_other, 0}, {-1, 0}},
};
// End of reference cases npssxprxgs.

// Reference cases, generated: set mwwmwgwjxk, 7 cases. Do not edit by hand.
enum OrderEventBuffer : int8_t { order_event_order };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OrderEventRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OrderEventCase {
    const char* name{};
    OrderEventRef self{};
    uint32_t event{};
    uint32_t order_marks{};
    /// Index into order_event_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr OrderEventCase order_event_cases[] = {
    {"0", {order_event_order, 0}, 8u, 0u, 0, 1},
    {"1", {order_event_order, 0}, 8u, 1u, 1, 1},
    {"2", {order_event_order, 0}, 8u, 8u, 2, 0},
    {"3", {order_event_order, 0}, 8u, 4294967295u, 2, 0},
    {"4", {order_event_order, 0}, 0u, 305419896u, 2, 0},
    {"5", {order_event_order, 0}, 2147483648u, 0u, 2, 1},
    {"6", {order_event_order, 0}, 2147418352u, 64u, 3, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OrderEventChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OrderEventChange order_event_changes[] = {
    {order_event_order, 106, 0x08},
    {order_event_order, 106, 0x09},
    {order_event_order, 109, 0x80},
    {order_event_order, 106, 0xf0},
    {order_event_order, 108, 0xff},
    {order_event_order, 109, 0x7f},
};
// End of reference cases mwwmwgwjxk.
// clang-format on

// clang-format off
// Reference cases, generated: set yqrqhrztwn, 8 cases. Do not edit by hand.
enum ClearBuildingBuffer : int8_t { clear_building_builder, clear_building_order };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearBuildingRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ClearBuildingCase {
    const char* name{};
    ClearBuildingRef unit{};
    ClearBuildingRef piece{};
    uint32_t order_marks{};
    /// Index into clear_building_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ClearBuildingCase clear_building_cases[] = {
    {"0", {-1, 0}, {clear_building_order, 0}, 0u, 0, 0},
    {"1", {clear_building_builder, 0}, {clear_building_order, 0}, 2097152u, 0, 1},
    {"2", {-1, 0}, {clear_building_order, 0}, 2097152u, 1, 1},
    {"3", {clear_building_builder, 0}, {clear_building_order, 0}, 4294967295u, 2, 1},
    {"4", {-1, 0}, {clear_building_order, 0}, 4292870143u, 3, 0},
    {"5", {clear_building_builder, 0}, {clear_building_order, 0}, 2241622u, 3, 1},
    {"6", {-1, 0}, {clear_building_order, 0}, 2097151u, 4, 0},
    {"7", {clear_building_builder, 0}, {clear_building_order, 0}, 4194304u, 4, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearBuildingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ClearBuildingChange clear_building_changes[] = {
    {clear_building_order, 92, 0x00},
    {clear_building_order, 92, 0x00},
    {clear_building_order, 92, 0xdf},
    {clear_building_order, 92, 0x02},
};
// End of reference cases yqrqhrztwn.
// clang-format on

void check_building_marks() {
    for (const auto& row : clear_building_cases) {
        KingdomsOrder order{};
        order.marks = row.order_marks;
        auto expected = order;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = clear_building_changes[row.first_change + i];
            OA_CHECK(change.buffer == clear_building_order);
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        orders::sim_clear_building(order);
        OA_CHECK(std::memcmp(&order, &expected, sizeof order) == 0);
    }
}

void check_worker_targets() {
    static KingdomsGame game{};
    game.unit_array_begin = 1;
    for (const auto& row : worker_target_cases) {
        KingdomsUnit units[2]{};
        orders::KingdomsOrder nodes[3]{};
        uint8_t usage[3]{};
        orders::OrderStore store{nodes, usage, 3};
        OrderQueueEnv queue{};
        queue.game = &game;
        queue.units = units;
        queue.unit_count = 2;
        queue.orders = &store;
        const auto target = [&](WorkerTargetRef ref) -> uint32_t {
            if (ref.buffer == worker_target_builder)
                return game.unit_array_begin;
            if (ref.buffer == worker_target_other)
                return game.unit_array_begin + sizeof(KingdomsUnit);
            return 0;
        };
        units[0].node_list = row.builder_first.buffer == worker_target_head ? 1u : 0u;
        nodes[1].target = target(row.head_target);
        nodes[1].next = row.head_next.buffer == worker_target_extra ? 2u : 0u;
        nodes[2].target = target(row.extra_target);
        const auto* worker = row.unit.buffer == worker_target_builder ? units : nullptr;
        const auto* expected = row.result.buffer == worker_target_other     ? &units[1]
                               : row.result.buffer == worker_target_builder ? &units[0]
                                                                            : nullptr;
        OA_CHECK(orders::sim_worker_target(queue, worker) == expected);
    }
}

void check_order_events() {
    for (const auto& row : order_event_cases) {
        orders::KingdomsOrder order{};
        order.tail_a = row.order_marks;
        auto expected = order;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = order_event_changes[row.first_change + i];
            OA_CHECK(change.buffer == order_event_order);
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        orders::sim_or_child_flag(&order, row.event);
        OA_CHECK(std::memcmp(&order, &expected, sizeof order) == 0);
    }
}

void check_departure(const ClearCallbacksCase& row, oa_ref32 slot) {
    static KingdomsGame game{};
    game.unit_array_begin = 1;
    KingdomsUnit unit{};
    // The target word alternates between aligned and unaligned slots.
    alignas(uint32_t) orders::KingdomsOrder nodes[3]{};
    uint8_t usage[3]{};
    orders::OrderStore store{nodes, usage, 3};
    orders::OrderQueueEnv queue{};
    queue.game = &game;
    queue.units = &unit;
    queue.unit_count = 1;
    queue.orders = &store;
    if (row.actor_head.buffer == clear_callbacks_node) {
        unit.callback_list = slot;
        nodes[slot].target = game.unit_array_begin;
        nodes[slot].self = 1;
    }
    uint32_t notified{};
    queue.hooks.context = &notified;
    orders::sim_clear_unit_callbacks(queue, unit, [](void* data, oa_ref32 order, int32_t code) {
        OA_CHECK(code == 8 && order == 1);
        ++*static_cast<uint32_t*>(data);
    });
    OA_CHECK(notified == row.call_count);
    if (row.call_count)
        OA_CHECK(clear_callbacks_calls[row.first_call].arguments[0].buffer == clear_callbacks_node);
    OA_CHECK(!unit.callback_list && !nodes[slot].target);
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& c = clear_callbacks_changes[row.first_change + i];
        OA_CHECK(c.buffer == clear_callbacks_actor);
        OA_CHECK(reinterpret_cast<const uint8_t*>(&unit)[c.offset] == c.value);
    }
}

// clang-format off
// Reference cases, generated: set ttxhtxytvp, 7 cases. Do not edit by hand.
enum ReplaceGoalBuffer : int8_t { replace_goal_order, replace_goal_builder, replace_goal_block, replace_goal_path, replace_goal_previous, replace_goal_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReplaceGoalRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ReplaceGoalCase {
    const char* name{};
    ReplaceGoalRef self{};
    uint32_t goal{};
    ReplaceGoalRef order_unit{};
    uint32_t order_flags{};
    ReplaceGoalRef order_prior{};
    ReplaceGoalRef builder_motion{};
    ReplaceGoalRef block_navigator{};
    ReplaceGoalRef path_methods{};
    ReplaceGoalRef previous_functions{};
    /// Index into replace_goal_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into replace_goal_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ReplaceGoalCase replace_goal_cases[] = {
    {"empty", {replace_goal_order, 0}, 0u, {replace_goal_builder, 0}, 4294967295u, {-1, 0}, {replace_goal_block, 0}, {replace_goal_path, 0}, {replace_goal_table, 0}, {replace_goal_table, 0}, 0, 0, 0, 1},
    {"first", {replace_goal_order, 0}, 7u, {replace_goal_builder, 0}, 4294967295u, {-1, 0}, {replace_goal_block, 0}, {replace_goal_path, 0}, {replace_goal_table, 0}, {replace_goal_table, 0}, 0, 2, 1, 1},
    {"replace", {replace_goal_order, 0}, 2u, {replace_goal_builder, 0}, 305419896u, {replace_goal_previous, 0}, {replace_goal_block, 0}, {replace_goal_path, 0}, {replace_goal_table, 0}, {replace_goal_table, 0}, 2, 4, 2, 3},
    {"detach", {replace_goal_order, 0}, 0u, {replace_goal_builder, 0}, 14080u, {replace_goal_previous, 0}, {replace_goal_block, 0}, {replace_goal_path, 0}, {replace_goal_table, 0}, {replace_goal_table, 0}, 6, 2, 5, 3},
    {"no motion", {replace_goal_order, 0}, 1u, {replace_goal_builder, 0}, 2415933184u, {replace_goal_previous, 0}, {-1, 0}, {replace_goal_path, 0}, {replace_goal_table, 0}, {replace_goal_table, 0}, 8, 0, 8, 0},
    {"no navigator", {replace_goal_order, 0}, 3u, {replace_goal_builder, 0}, 14080u, {-1, 0}, {replace_goal_block, 0}, {-1, 0}, {replace_goal_table, 0}, {replace_goal_table, 0}, 8, 2, 8, 0},
    {"clean", {replace_goal_order, 0}, 5u, {replace_goal_builder, 0}, 0u, {-1, 0}, {replace_goal_block, 0}, {replace_goal_path, 0}, {replace_goal_table, 0}, {replace_goal_table, 0}, 10, 1, 8, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReplaceGoalChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ReplaceGoalChange replace_goal_changes[] = {
    {replace_goal_order, 107, 0xc8},
    {replace_goal_order, 110, 0x07},
    {replace_goal_order, 107, 0x40},
    {replace_goal_order, 110, 0x02},
    {replace_goal_order, 111, 0x00},
    {replace_goal_order, 113, 0x00},
    {replace_goal_order, 111, 0x00},
    {replace_goal_order, 113, 0x00},
    {replace_goal_order, 107, 0x00},
    {replace_goal_order, 110, 0x03},
    {replace_goal_order, 110, 0x05},
};
enum ReplaceGoalCalled : uint8_t { replace_goal_calls_release, replace_goal_calls_set_goal };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReplaceGoalCall {
    ReplaceGoalCalled called{};
    uint8_t argument_count{};
    ReplaceGoalRef arguments[2]{};
    ReplaceGoalRef result{};
};
inline constexpr ReplaceGoalCall replace_goal_calls[] = {
    {replace_goal_calls_set_goal, 2, {{replace_goal_path, 0}, {-1, 0}}, {-1, 0}},
    {replace_goal_calls_set_goal, 2, {{replace_goal_path, 0}, {-1, 7}}, {-1, 0}},
    {replace_goal_calls_set_goal, 2, {{replace_goal_path, 0}, {-1, 0}}, {-1, 0}},
    {replace_goal_calls_release, 2, {{replace_goal_previous, 0}, {-1, 1}}, {-1, 0}},
    {replace_goal_calls_set_goal, 2, {{replace_goal_path, 0}, {-1, 2}}, {-1, 0}},
    {replace_goal_calls_set_goal, 2, {{replace_goal_path, 0}, {-1, 0}}, {-1, 0}},
    {replace_goal_calls_release, 2, {{replace_goal_previous, 0}, {-1, 1}}, {-1, 0}},
    {replace_goal_calls_set_goal, 2, {{replace_goal_path, 0}, {-1, 0}}, {-1, 0}},
    {replace_goal_calls_set_goal, 2, {{replace_goal_path, 0}, {-1, 5}}, {-1, 0}},
};
// End of reference cases ttxhtxytvp.

// clang-format on

struct GoalEvents {
    uint32_t next{};
    uint32_t end{};
    oa_ref32 navigator{};

    void check(ReplaceGoalCalled call, int8_t object, uint32_t word) {
        OA_CHECK(next < end);
        if (next >= end)
            return;
        const auto& expected = replace_goal_calls[next++];
        OA_CHECK(expected.called == call);
        OA_CHECK(expected.arguments[0].buffer == object);
        OA_CHECK(expected.arguments[1].offset == word);
    }
};

void check_goal_changes() {
    for (const auto& row : replace_goal_cases) {
        KingdomsGame game{};
        game.unit_array_begin = 1;
        KingdomsUnit unit{};
        unit.motion = row.builder_motion.buffer == replace_goal_block ? 1u : 0u;
        KingdomsOrder order{};
        order.bound = game.unit_array_begin;
        order.tail_a = row.order_flags;
        const bool prior = row.order_prior.buffer == replace_goal_previous;
        order.tail_b = prior ? 1u : 0u;
        uint8_t used = static_cast<uint8_t>(order.tail_b);
        GoalStore store{nullptr, &used, 1};
        GoalEvents events{
            row.first_call,
            row.first_call + row.call_count,
            row.block_navigator.buffer == replace_goal_path ? 1u : 0u
        };
        OrderQueueEnv env{};
        env.game = &game;
        env.units = &unit;
        env.unit_count = 1;
        env.goals = &store;
        env.hooks.context = &events;
        env.hooks.navigator_of = [](void* context, oa_ref32 motion) {
            OA_CHECK(motion == 1);
            return static_cast<GoalEvents*>(context)->navigator;
        };
        env.hooks.bind_goal = [](void* context, oa_ref32 path, uint32_t goal) {
            OA_CHECK(path == 1);
            static_cast<GoalEvents*>(context)->check(
                replace_goal_calls_set_goal, replace_goal_path, goal
            );
        };
        env.hooks.release_goal = [](void* context, uint32_t goal, int32_t flag) {
            OA_CHECK(goal == 1);
            static_cast<GoalEvents*>(context)->check(
                replace_goal_calls_release, replace_goal_previous, static_cast<uint32_t>(flag)
            );
        };
        auto expected = order;
        // Normalize the previous object's pointer to its slot when retained.
        if (prior && row.call_count)
            expected.tail_b = 0;
        auto* bytes = reinterpret_cast<uint8_t*>(&expected);
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& delta = replace_goal_changes[row.first_change + i];
            OA_CHECK(delta.buffer == replace_goal_order);
            bytes[delta.offset] = delta.value;
        }
        orders::sim_replace_bound_object(order, row.goal, env);
        OA_CHECK(std::memcmp(&order, &expected, sizeof order) == 0);
        OA_CHECK(events.next == events.end);
        OA_CHECK(used == (prior && !row.call_count));
    }
}

// clang-format off
// Reference cases, generated: set hwzjrszhjz, 5 cases. Do not edit by hand.
enum MarkPathBuffer : int8_t { mark_path_goal, mark_path_order };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MarkPathRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MarkPathCase {
    const char* name{};
    MarkPathRef self{};
    uint32_t bits{};
    MarkPathRef goal_child{};
    uint32_t order_marks{};
    /// Index into mark_path_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr MarkPathCase mark_path_cases[] = {
    {"0", {mark_path_goal, 0}, 1024u, {-1, 0}, 32u, 0, 0},
    {"1", {mark_path_goal, 0}, 256u, {mark_path_order, 0}, 0u, 0, 1},
    {"2", {mark_path_goal, 0}, 1024u, {mark_path_order, 0}, 257u, 1, 1},
    {"3", {mark_path_goal, 0}, 4275878552u, {mark_path_order, 0}, 305419896u, 2, 4},
    {"4", {mark_path_goal, 0}, 0u, {mark_path_order, 0}, 256u, 6, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MarkPathChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MarkPathChange mark_path_changes[] = {
    {mark_path_order, 107, 0x01},
    {mark_path_order, 107, 0x05},
    {mark_path_order, 106, 0xf8},
    {mark_path_order, 107, 0xfe},
    {mark_path_order, 108, 0xfc},
    {mark_path_order, 109, 0xfe},
};
// End of reference cases hwzjrszhjz.

// clang-format on

void check_goal_marks() {
    for (const auto& row : mark_path_cases) {
        KingdomsOrder order{};
        order.tail_a = row.order_marks;
        auto expected = order;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& delta = mark_path_changes[row.first_change + i];
            OA_CHECK(delta.buffer == mark_path_order);
            reinterpret_cast<uint8_t*>(&expected)[delta.offset] = delta.value;
        }
        orders::sim_or_child_flag(
            row.goal_child.buffer == mark_path_order ? &order : nullptr, row.bits
        );
        OA_CHECK(std::memcmp(&order, &expected, sizeof order) == 0);
    }
}

} // namespace

int main() {
    check_building_marks();
    check_worker_targets();
    check_order_events();
    check_goal_marks();
    check_goal_changes();
    for (const auto& row : clear_callbacks_cases) {
        check_departure(row, 1);
        check_departure(row, 2);
    }
    check_layout();
    check_features();
    check_order_set_kind();
    check_order_unlink_and_destroy();
    check_order_move_to_queue_tail();
    check_order_insert_in_queue();
    check_order_queue_at_head();
    check_order_queue_front_or_drop();
    check_order_queue_interrupt();
    check_order_construct();
    check_order_ensure_parked();
    check_order_issue_built();
    check_sim_issue_pickup();
    check_sim_queue_chosen_order();
    check_order_pick_nearby_builder();
    check_order_attach_circle();
    check_order_attach_ring();
    check_order_attach_rect();
    check_sim_script_start_building();
    check_order_destroy();
    check_store_reuse();
    check_goal_release();
    check_last_free_slot();
#ifndef _WIN32
    expect_program_end("not implemented: script_at\n", end_unset_script);
    expect_program_end("list full: order\n", end_full_orders);
    expect_program_end("list full: goal\n", end_full_goals);
    expect_program_end("order queue: bad goal token\n", end_bad_goal_token);
    expect_program_end("not implemented: unit seat\n", end_missing_seat);
    expect_program_end("not implemented: pickup target\n", end_pickup_target);
    expect_program_end("not implemented: sim_parse_build_script\n", end_saved_order);
    expect_program_end("not implemented: sim_lookup_unit_type_name\n", end_saved_type);
    expect_program_end("not implemented: sim_save_unit_type_name\n", end_saved_type_write);
    expect_program_end("not implemented: sim_lookup_build_script\n", end_saved_order_write);
    expect_program_end("not implemented: activity_hooks\n", end_no_activity_table);
    expect_program_end("not implemented: order link\n", end_list_past_store);
    expect_program_end("list full: order\n", end_store_without_orders);
    expect_program_end("order queue: bad order slot\n", end_free_slot_zero);
    expect_program_end("order queue: bad order slot\n", end_free_past_capacity);
    expect_program_end("list full: goal\n", end_goal_store_without_bytes);
    expect_program_end("order queue: bad goal token\n", end_goal_token_zero);
#endif
    return oa::test::check_exit_status();
}
