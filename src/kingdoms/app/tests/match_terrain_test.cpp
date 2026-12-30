// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_radar.hpp"

#include "oa/base/rand15.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace oa::kingdoms;
namespace tnt = oa::formats::tnt;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/app/tests/cases/match_terrain_test.txt"};

enum TerrainStartBuffer : int8_t { terrain_start_game, terrain_start_mission, terrain_start_tnt, terrain_start_tiles, terrain_start_cells, terrain_start_data, terrain_start_atlas, terrain_start_plots, terrain_start_mapped, terrain_start_features, terrain_start_outside, terrain_start_buckets, terrain_start_altitudes, terrain_start_sort, terrain_start_indices, terrain_start_counts, terrain_start_small, terrain_start_large, terrain_start_random, terrain_start_rows, terrain_start_animations, terrain_start_unit, terrain_start_shroud };

struct TerrainStartCase {
    oa::test::Ref game_scenario{};
    uint32_t game_resume{};
    oa::test::Ref game_features{};
    uint32_t game_types{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    uint8_t mission_path{};
    uint8_t mission_kingdom{};
    int32_t mission_minimum{};
    int32_t mission_maximum{};
    /// Bit pattern.
    uint32_t mission_tide{};
    int32_t mission_lava{};
    oa::test::Ref mission_features{};
    int32_t mission_count{};
    uint8_t tnt_feature_name{};
    uint32_t tnt_header[13]{};
    uint8_t tnt_heights[324]{};
    uint16_t tnt_features[324]{};
    uint32_t tnt_names[81]{};
    uint8_t tnt_columns[81]{};
    uint8_t tnt_rows[81]{};
    uint8_t tnt_small[14]{};
    uint8_t tnt_large[20]{};
    uint8_t features_name{};
    uint16_t features_width{};
    uint16_t features_depth{};
    uint32_t features_flags{};
    uint32_t random_state{};
    uint8_t rows_name{};
    int32_t rows_x{};
    int32_t rows_z{};
    oa::test::Ref world{};
    uint32_t sites{};
    uint32_t end{};
    int32_t pending{};
    uint32_t phase0{};
    uint32_t phase1{};
    uint32_t phase2{};
    uint32_t phase3{};
    uint32_t phase4{};
    uint32_t phase5{};
    uint32_t phase6{};
    uint32_t phase7{};
    uint32_t phase8{};
    uint32_t phase9{};
    uint32_t phase10{};
    uint32_t phase11{};
    uint32_t phase12{};
    uint32_t phase13{};
    uint32_t phase14{};
    uint32_t phase15{};
    uint32_t phase16{};
    uint32_t phase17{};
    uint32_t phase18{};
    uint32_t phase19{};
    uint32_t phase20{};
    uint32_t phase21{};
    uint32_t phase22{};
    uint32_t phase23{};
    uint32_t phase24{};
    uint32_t phase25{};
    uint32_t phase26{};
    uint32_t phase27{};
    uint32_t phase28{};
    uint32_t phase29{};
    uint32_t phase30{};
    uint32_t phase31{};
    uint32_t phase32{};
    uint32_t phase33{};
    uint32_t phase34{};
    uint32_t phase35{};
    uint32_t phase36{};
    uint32_t phase37{};
    uint32_t phase38{};
    uint32_t phase39{};
    uint32_t phase40{};
    uint32_t phase41{};
    uint32_t phase42{};
    uint32_t phase43{};
    uint32_t phase44{};
    uint32_t phase45{};
    uint32_t phase46{};
    uint32_t phase47{};
    uint32_t phase48{};
    uint32_t phase49{};
    uint32_t phase50{};
    uint32_t phase51{};
    uint32_t phase52{};
    uint32_t phase53{};
    uint32_t phase54{};
    uint32_t phase55{};
    uint32_t phase56{};
    uint32_t phase57{};
    uint32_t phase58{};
    uint32_t phase59{};
    uint32_t phase60{};
    uint32_t phase61{};
    uint32_t phase62{};
    uint32_t phase63{};
    uint32_t phase64{};
    uint32_t phase65{};
    uint32_t phase66{};
    uint32_t phase67{};
    uint32_t phase68{};
    uint32_t phase69{};
    uint32_t phase70{};
    uint32_t phase71{};
    uint32_t phase72{};
    uint32_t phase73{};
    uint32_t phase74{};
    uint32_t phase75{};
    uint32_t phase76{};
    uint32_t phase77{};
    uint32_t phase78{};
    uint32_t phase79{};
    uint32_t phase80{};
    uint32_t phase81{};
    uint32_t phase82{};
    uint32_t phase83{};
    uint32_t phase84{};
    uint32_t phase85{};
    uint32_t phase86{};
    uint32_t phase87{};
    uint32_t phase88{};
    uint32_t phase89{};
    uint32_t phase90{};
    uint32_t phase91{};
    uint32_t phase92{};
    uint32_t phase93{};
    uint32_t phase94{};
    uint32_t phase95{};
    uint32_t phase96{};
    uint32_t phase97{};
    uint32_t phase98{};
    uint32_t phase99{};
    uint32_t phase100{};
    uint32_t phase101{};
    uint32_t phase102{};
    uint32_t phase103{};
    uint32_t phase104{};
    uint32_t phase105{};
    uint32_t phase106{};
    uint32_t phase107{};
    uint32_t phase108{};
    uint32_t phase109{};
    uint32_t phase110{};
    uint32_t phase111{};
    uint32_t phase112{};
    uint32_t phase113{};
    uint32_t phase114{};
    uint32_t phase115{};
    uint32_t phase116{};
    uint32_t phase117{};
    uint32_t phase118{};
    uint32_t phase119{};
    uint32_t phase120{};
    uint32_t phase121{};
    uint32_t phase122{};
    uint32_t phase123{};
    uint32_t phase124{};
    uint32_t phase125{};
    uint32_t phase126{};
    uint32_t phase127{};
    uint32_t phase128{};
    uint32_t phase129{};
    uint32_t phase130{};
    uint32_t phase131{};
    uint32_t phase132{};
    uint32_t phase133{};
    uint32_t phase134{};
    uint32_t phase135{};
    uint32_t phase136{};
    uint32_t phase137{};
    uint32_t phase138{};
    uint32_t phase139{};
    uint32_t phase140{};
    uint32_t phase141{};
    uint32_t phase142{};
    uint32_t phase143{};
    uint32_t phase144{};
    uint32_t phase145{};
    uint32_t phase146{};
    uint32_t phase147{};
    uint32_t phase148{};
    uint32_t phase149{};
    uint32_t phase150{};
    uint32_t phase151{};
    uint32_t phase152{};
    uint32_t phase153{};
    uint32_t phase154{};
    uint32_t phase155{};
    uint32_t phase156{};
    uint32_t phase157{};
    uint32_t phase158{};
    uint32_t phase159{};
    uint32_t phase160{};
    uint32_t phase161{};
    uint32_t phase162{};
    uint32_t phase163{};
    uint32_t phase164{};
    uint32_t phase165{};
    uint32_t phase166{};
    uint32_t phase167{};
    uint32_t phase168{};
    uint32_t phase169{};
    uint32_t phase170{};
    uint32_t rate0{};
    uint32_t rate1{};
    uint32_t rate2{};
    uint32_t rate3{};
    uint32_t rate4{};
    uint32_t rate5{};
    uint32_t rate6{};
    uint32_t rate7{};
    uint32_t rate8{};
    uint32_t rate9{};
    uint32_t rate10{};
    uint32_t rate11{};
    uint32_t rate12{};
    uint32_t rate13{};
    uint32_t rate14{};
    uint32_t rate15{};
    uint32_t rate16{};
    uint32_t rate17{};
    uint32_t rate18{};
    uint32_t rate19{};
    uint32_t rate20{};
    uint32_t rate21{};
    uint32_t rate22{};
    uint32_t rate23{};
    uint32_t rate24{};
    uint32_t rate25{};
    uint32_t rate26{};
    uint32_t rate27{};
    uint32_t rate28{};
    uint32_t rate29{};
    uint32_t rate30{};
    uint32_t rate31{};
    uint32_t rate32{};
    uint32_t rate33{};
    uint32_t rate34{};
    uint32_t rate35{};
    uint32_t rate36{};
    uint32_t rate37{};
    uint32_t rate38{};
    uint32_t rate39{};
    uint32_t rate40{};
    uint32_t rate41{};
    uint32_t rate42{};
    uint32_t rate43{};
    uint32_t rate44{};
    uint32_t rate45{};
    uint32_t rate46{};
    uint32_t rate47{};
    uint32_t rate48{};
    uint32_t rate49{};
    uint32_t rate50{};
    uint32_t rate51{};
    uint32_t rate52{};
    uint32_t rate53{};
    uint32_t rate54{};
    uint32_t rate55{};
    uint32_t rate56{};
    uint32_t rate57{};
    uint32_t rate58{};
    uint32_t rate59{};
    uint32_t rate60{};
    uint32_t rate61{};
    uint32_t rate62{};
    uint32_t rate63{};
    uint32_t rate64{};
    uint32_t rate65{};
    uint32_t rate66{};
    uint32_t rate67{};
    uint32_t rate68{};
    uint32_t rate69{};
    uint32_t rate70{};
    uint32_t rate71{};
    uint32_t rate72{};
    uint32_t rate73{};
    uint32_t rate74{};
    uint32_t rate75{};
    uint32_t rate76{};
    uint32_t rate77{};
    uint32_t rate78{};
    uint32_t rate79{};
    uint32_t rate80{};
    uint32_t rate81{};
    uint32_t rate82{};
    uint32_t rate83{};
    uint32_t rate84{};
    uint32_t rate85{};
    uint32_t rate86{};
    uint32_t rate87{};
    uint32_t rate88{};
    uint32_t rate89{};
    uint32_t rate90{};
    uint32_t rate91{};
    uint32_t rate92{};
    uint32_t rate93{};
    uint32_t rate94{};
    uint32_t rate95{};
    uint32_t rate96{};
    uint32_t rate97{};
    uint32_t rate98{};
    uint32_t rate99{};
    uint32_t rate100{};
    uint32_t rate101{};
    uint32_t rate102{};
    uint32_t rate103{};
    uint32_t rate104{};
    uint32_t rate105{};
    uint32_t rate106{};
    uint32_t rate107{};
    uint32_t rate108{};
    uint32_t rate109{};
    uint32_t rate110{};
    uint32_t rate111{};
    uint32_t rate112{};
    uint32_t rate113{};
    uint32_t rate114{};
    uint32_t rate115{};
    uint32_t rate116{};
    uint32_t rate117{};
    uint32_t rate118{};
    uint32_t rate119{};
    uint32_t rate120{};
    uint32_t rate121{};
    uint32_t rate122{};
    uint32_t rate123{};
    uint32_t rate124{};
    uint32_t rate125{};
    uint32_t rate126{};
    uint32_t rate127{};
    uint32_t rate128{};
    uint32_t rate129{};
    uint32_t rate130{};
    uint32_t rate131{};
    uint32_t rate132{};
    uint32_t rate133{};
    uint32_t rate134{};
    uint32_t rate135{};
    uint32_t rate136{};
    uint32_t rate137{};
    uint32_t rate138{};
    uint32_t rate139{};
    uint32_t rate140{};
    uint32_t rate141{};
    uint32_t rate142{};
    uint32_t rate143{};
    uint32_t rate144{};
    uint32_t rate145{};
    uint32_t rate146{};
    uint32_t rate147{};
    uint32_t rate148{};
    uint32_t rate149{};
    uint32_t rate150{};
    uint32_t rate151{};
    uint32_t rate152{};
    uint32_t rate153{};
    uint32_t rate154{};
    uint32_t rate155{};
    uint32_t rate156{};
    uint32_t rate157{};
    uint32_t rate158{};
    uint32_t rate159{};
    uint32_t rate160{};
    uint32_t rate161{};
    uint32_t rate162{};
    uint32_t rate163{};
    uint32_t rate164{};
    uint32_t rate165{};
    uint32_t rate166{};
    uint32_t rate167{};
    uint32_t rate168{};
    uint32_t rate169{};
    uint32_t rate170{};
    oa::test::Ref active{};
    bool sites_written{};
    uint32_t sites_after{};
    bool end_written{};
    uint32_t end_after{};
    bool pending_written{};
    int32_t pending_after{};
    bool phase0_written{};
    uint32_t phase0_after{};
    bool phase1_written{};
    uint32_t phase1_after{};
    bool phase2_written{};
    uint32_t phase2_after{};
    bool phase3_written{};
    uint32_t phase3_after{};
    bool phase4_written{};
    uint32_t phase4_after{};
    bool phase5_written{};
    uint32_t phase5_after{};
    bool phase6_written{};
    uint32_t phase6_after{};
    bool phase7_written{};
    uint32_t phase7_after{};
    bool phase8_written{};
    uint32_t phase8_after{};
    bool phase9_written{};
    uint32_t phase9_after{};
    bool phase10_written{};
    uint32_t phase10_after{};
    bool phase11_written{};
    uint32_t phase11_after{};
    bool phase12_written{};
    uint32_t phase12_after{};
    bool phase13_written{};
    uint32_t phase13_after{};
    bool phase14_written{};
    uint32_t phase14_after{};
    bool phase15_written{};
    uint32_t phase15_after{};
    bool phase16_written{};
    uint32_t phase16_after{};
    bool phase17_written{};
    uint32_t phase17_after{};
    bool phase18_written{};
    uint32_t phase18_after{};
    bool phase19_written{};
    uint32_t phase19_after{};
    bool phase20_written{};
    uint32_t phase20_after{};
    bool phase21_written{};
    uint32_t phase21_after{};
    bool phase22_written{};
    uint32_t phase22_after{};
    bool phase23_written{};
    uint32_t phase23_after{};
    bool phase24_written{};
    uint32_t phase24_after{};
    bool phase25_written{};
    uint32_t phase25_after{};
    bool phase26_written{};
    uint32_t phase26_after{};
    bool phase27_written{};
    uint32_t phase27_after{};
    bool phase28_written{};
    uint32_t phase28_after{};
    bool phase29_written{};
    uint32_t phase29_after{};
    bool phase30_written{};
    uint32_t phase30_after{};
    bool phase31_written{};
    uint32_t phase31_after{};
    bool phase32_written{};
    uint32_t phase32_after{};
    bool phase33_written{};
    uint32_t phase33_after{};
    bool phase34_written{};
    uint32_t phase34_after{};
    bool phase35_written{};
    uint32_t phase35_after{};
    bool phase36_written{};
    uint32_t phase36_after{};
    bool phase37_written{};
    uint32_t phase37_after{};
    bool phase38_written{};
    uint32_t phase38_after{};
    bool phase39_written{};
    uint32_t phase39_after{};
    bool phase40_written{};
    uint32_t phase40_after{};
    bool phase41_written{};
    uint32_t phase41_after{};
    bool phase42_written{};
    uint32_t phase42_after{};
    bool phase43_written{};
    uint32_t phase43_after{};
    bool phase44_written{};
    uint32_t phase44_after{};
    bool phase45_written{};
    uint32_t phase45_after{};
    bool phase46_written{};
    uint32_t phase46_after{};
    bool phase47_written{};
    uint32_t phase47_after{};
    bool phase48_written{};
    uint32_t phase48_after{};
    bool phase49_written{};
    uint32_t phase49_after{};
    bool phase50_written{};
    uint32_t phase50_after{};
    bool phase51_written{};
    uint32_t phase51_after{};
    bool phase52_written{};
    uint32_t phase52_after{};
    bool phase53_written{};
    uint32_t phase53_after{};
    bool phase54_written{};
    uint32_t phase54_after{};
    bool phase55_written{};
    uint32_t phase55_after{};
    bool phase56_written{};
    uint32_t phase56_after{};
    bool phase57_written{};
    uint32_t phase57_after{};
    bool phase58_written{};
    uint32_t phase58_after{};
    bool phase59_written{};
    uint32_t phase59_after{};
    bool phase60_written{};
    uint32_t phase60_after{};
    bool phase61_written{};
    uint32_t phase61_after{};
    bool phase62_written{};
    uint32_t phase62_after{};
    bool phase63_written{};
    uint32_t phase63_after{};
    bool phase64_written{};
    uint32_t phase64_after{};
    bool phase65_written{};
    uint32_t phase65_after{};
    bool phase66_written{};
    uint32_t phase66_after{};
    bool phase67_written{};
    uint32_t phase67_after{};
    bool phase68_written{};
    uint32_t phase68_after{};
    bool phase69_written{};
    uint32_t phase69_after{};
    bool phase70_written{};
    uint32_t phase70_after{};
    bool phase71_written{};
    uint32_t phase71_after{};
    bool phase72_written{};
    uint32_t phase72_after{};
    bool phase73_written{};
    uint32_t phase73_after{};
    bool phase74_written{};
    uint32_t phase74_after{};
    bool phase75_written{};
    uint32_t phase75_after{};
    bool phase76_written{};
    uint32_t phase76_after{};
    bool phase77_written{};
    uint32_t phase77_after{};
    bool phase78_written{};
    uint32_t phase78_after{};
    bool phase79_written{};
    uint32_t phase79_after{};
    bool phase80_written{};
    uint32_t phase80_after{};
    bool phase81_written{};
    uint32_t phase81_after{};
    bool phase82_written{};
    uint32_t phase82_after{};
    bool phase83_written{};
    uint32_t phase83_after{};
    bool phase84_written{};
    uint32_t phase84_after{};
    bool phase85_written{};
    uint32_t phase85_after{};
    bool phase86_written{};
    uint32_t phase86_after{};
    bool phase87_written{};
    uint32_t phase87_after{};
    bool phase88_written{};
    uint32_t phase88_after{};
    bool phase89_written{};
    uint32_t phase89_after{};
    bool phase90_written{};
    uint32_t phase90_after{};
    bool phase91_written{};
    uint32_t phase91_after{};
    bool phase92_written{};
    uint32_t phase92_after{};
    bool phase93_written{};
    uint32_t phase93_after{};
    bool phase94_written{};
    uint32_t phase94_after{};
    bool phase95_written{};
    uint32_t phase95_after{};
    bool phase96_written{};
    uint32_t phase96_after{};
    bool phase97_written{};
    uint32_t phase97_after{};
    bool phase98_written{};
    uint32_t phase98_after{};
    bool phase99_written{};
    uint32_t phase99_after{};
    bool phase100_written{};
    uint32_t phase100_after{};
    bool phase101_written{};
    uint32_t phase101_after{};
    bool phase102_written{};
    uint32_t phase102_after{};
    bool phase103_written{};
    uint32_t phase103_after{};
    bool phase104_written{};
    uint32_t phase104_after{};
    bool phase105_written{};
    uint32_t phase105_after{};
    bool phase106_written{};
    uint32_t phase106_after{};
    bool phase107_written{};
    uint32_t phase107_after{};
    bool phase108_written{};
    uint32_t phase108_after{};
    bool phase109_written{};
    uint32_t phase109_after{};
    bool phase110_written{};
    uint32_t phase110_after{};
    bool phase111_written{};
    uint32_t phase111_after{};
    bool phase112_written{};
    uint32_t phase112_after{};
    bool phase113_written{};
    uint32_t phase113_after{};
    bool phase114_written{};
    uint32_t phase114_after{};
    bool phase115_written{};
    uint32_t phase115_after{};
    bool phase116_written{};
    uint32_t phase116_after{};
    bool phase117_written{};
    uint32_t phase117_after{};
    bool phase118_written{};
    uint32_t phase118_after{};
    bool phase119_written{};
    uint32_t phase119_after{};
    bool phase120_written{};
    uint32_t phase120_after{};
    bool phase121_written{};
    uint32_t phase121_after{};
    bool phase122_written{};
    uint32_t phase122_after{};
    bool phase123_written{};
    uint32_t phase123_after{};
    bool phase124_written{};
    uint32_t phase124_after{};
    bool phase125_written{};
    uint32_t phase125_after{};
    bool phase126_written{};
    uint32_t phase126_after{};
    bool phase127_written{};
    uint32_t phase127_after{};
    bool phase128_written{};
    uint32_t phase128_after{};
    bool phase129_written{};
    uint32_t phase129_after{};
    bool phase130_written{};
    uint32_t phase130_after{};
    bool phase131_written{};
    uint32_t phase131_after{};
    bool phase132_written{};
    uint32_t phase132_after{};
    bool phase133_written{};
    uint32_t phase133_after{};
    bool phase134_written{};
    uint32_t phase134_after{};
    bool phase135_written{};
    uint32_t phase135_after{};
    bool phase136_written{};
    uint32_t phase136_after{};
    bool phase137_written{};
    uint32_t phase137_after{};
    bool phase138_written{};
    uint32_t phase138_after{};
    bool phase139_written{};
    uint32_t phase139_after{};
    bool phase140_written{};
    uint32_t phase140_after{};
    bool phase141_written{};
    uint32_t phase141_after{};
    bool phase142_written{};
    uint32_t phase142_after{};
    bool phase143_written{};
    uint32_t phase143_after{};
    bool phase144_written{};
    uint32_t phase144_after{};
    bool phase145_written{};
    uint32_t phase145_after{};
    bool phase146_written{};
    uint32_t phase146_after{};
    bool phase147_written{};
    uint32_t phase147_after{};
    bool phase148_written{};
    uint32_t phase148_after{};
    bool phase149_written{};
    uint32_t phase149_after{};
    bool phase150_written{};
    uint32_t phase150_after{};
    bool phase151_written{};
    uint32_t phase151_after{};
    bool phase152_written{};
    uint32_t phase152_after{};
    bool phase153_written{};
    uint32_t phase153_after{};
    bool phase154_written{};
    uint32_t phase154_after{};
    bool phase155_written{};
    uint32_t phase155_after{};
    bool phase156_written{};
    uint32_t phase156_after{};
    bool phase157_written{};
    uint32_t phase157_after{};
    bool phase158_written{};
    uint32_t phase158_after{};
    bool phase159_written{};
    uint32_t phase159_after{};
    bool phase160_written{};
    uint32_t phase160_after{};
    bool phase161_written{};
    uint32_t phase161_after{};
    bool phase162_written{};
    uint32_t phase162_after{};
    bool phase163_written{};
    uint32_t phase163_after{};
    bool phase164_written{};
    uint32_t phase164_after{};
    bool phase165_written{};
    uint32_t phase165_after{};
    bool phase166_written{};
    uint32_t phase166_after{};
    bool phase167_written{};
    uint32_t phase167_after{};
    bool phase168_written{};
    uint32_t phase168_after{};
    bool phase169_written{};
    uint32_t phase169_after{};
    bool phase170_written{};
    uint32_t phase170_after{};
    bool rate0_written{};
    uint32_t rate0_after{};
    bool rate1_written{};
    uint32_t rate1_after{};
    bool rate2_written{};
    uint32_t rate2_after{};
    bool rate3_written{};
    uint32_t rate3_after{};
    bool rate4_written{};
    uint32_t rate4_after{};
    bool rate5_written{};
    uint32_t rate5_after{};
    bool rate6_written{};
    uint32_t rate6_after{};
    bool rate7_written{};
    uint32_t rate7_after{};
    bool rate8_written{};
    uint32_t rate8_after{};
    bool rate9_written{};
    uint32_t rate9_after{};
    bool rate10_written{};
    uint32_t rate10_after{};
    bool rate11_written{};
    uint32_t rate11_after{};
    bool rate12_written{};
    uint32_t rate12_after{};
    bool rate13_written{};
    uint32_t rate13_after{};
    bool rate14_written{};
    uint32_t rate14_after{};
    bool rate15_written{};
    uint32_t rate15_after{};
    bool rate16_written{};
    uint32_t rate16_after{};
    bool rate17_written{};
    uint32_t rate17_after{};
    bool rate18_written{};
    uint32_t rate18_after{};
    bool rate19_written{};
    uint32_t rate19_after{};
    bool rate20_written{};
    uint32_t rate20_after{};
    bool rate21_written{};
    uint32_t rate21_after{};
    bool rate22_written{};
    uint32_t rate22_after{};
    bool rate23_written{};
    uint32_t rate23_after{};
    bool rate24_written{};
    uint32_t rate24_after{};
    bool rate25_written{};
    uint32_t rate25_after{};
    bool rate26_written{};
    uint32_t rate26_after{};
    bool rate27_written{};
    uint32_t rate27_after{};
    bool rate28_written{};
    uint32_t rate28_after{};
    bool rate29_written{};
    uint32_t rate29_after{};
    bool rate30_written{};
    uint32_t rate30_after{};
    bool rate31_written{};
    uint32_t rate31_after{};
    bool rate32_written{};
    uint32_t rate32_after{};
    bool rate33_written{};
    uint32_t rate33_after{};
    bool rate34_written{};
    uint32_t rate34_after{};
    bool rate35_written{};
    uint32_t rate35_after{};
    bool rate36_written{};
    uint32_t rate36_after{};
    bool rate37_written{};
    uint32_t rate37_after{};
    bool rate38_written{};
    uint32_t rate38_after{};
    bool rate39_written{};
    uint32_t rate39_after{};
    bool rate40_written{};
    uint32_t rate40_after{};
    bool rate41_written{};
    uint32_t rate41_after{};
    bool rate42_written{};
    uint32_t rate42_after{};
    bool rate43_written{};
    uint32_t rate43_after{};
    bool rate44_written{};
    uint32_t rate44_after{};
    bool rate45_written{};
    uint32_t rate45_after{};
    bool rate46_written{};
    uint32_t rate46_after{};
    bool rate47_written{};
    uint32_t rate47_after{};
    bool rate48_written{};
    uint32_t rate48_after{};
    bool rate49_written{};
    uint32_t rate49_after{};
    bool rate50_written{};
    uint32_t rate50_after{};
    bool rate51_written{};
    uint32_t rate51_after{};
    bool rate52_written{};
    uint32_t rate52_after{};
    bool rate53_written{};
    uint32_t rate53_after{};
    bool rate54_written{};
    uint32_t rate54_after{};
    bool rate55_written{};
    uint32_t rate55_after{};
    bool rate56_written{};
    uint32_t rate56_after{};
    bool rate57_written{};
    uint32_t rate57_after{};
    bool rate58_written{};
    uint32_t rate58_after{};
    bool rate59_written{};
    uint32_t rate59_after{};
    bool rate60_written{};
    uint32_t rate60_after{};
    bool rate61_written{};
    uint32_t rate61_after{};
    bool rate62_written{};
    uint32_t rate62_after{};
    bool rate63_written{};
    uint32_t rate63_after{};
    bool rate64_written{};
    uint32_t rate64_after{};
    bool rate65_written{};
    uint32_t rate65_after{};
    bool rate66_written{};
    uint32_t rate66_after{};
    bool rate67_written{};
    uint32_t rate67_after{};
    bool rate68_written{};
    uint32_t rate68_after{};
    bool rate69_written{};
    uint32_t rate69_after{};
    bool rate70_written{};
    uint32_t rate70_after{};
    bool rate71_written{};
    uint32_t rate71_after{};
    bool rate72_written{};
    uint32_t rate72_after{};
    bool rate73_written{};
    uint32_t rate73_after{};
    bool rate74_written{};
    uint32_t rate74_after{};
    bool rate75_written{};
    uint32_t rate75_after{};
    bool rate76_written{};
    uint32_t rate76_after{};
    bool rate77_written{};
    uint32_t rate77_after{};
    bool rate78_written{};
    uint32_t rate78_after{};
    bool rate79_written{};
    uint32_t rate79_after{};
    bool rate80_written{};
    uint32_t rate80_after{};
    bool rate81_written{};
    uint32_t rate81_after{};
    bool rate82_written{};
    uint32_t rate82_after{};
    bool rate83_written{};
    uint32_t rate83_after{};
    bool rate84_written{};
    uint32_t rate84_after{};
    bool rate85_written{};
    uint32_t rate85_after{};
    bool rate86_written{};
    uint32_t rate86_after{};
    bool rate87_written{};
    uint32_t rate87_after{};
    bool rate88_written{};
    uint32_t rate88_after{};
    bool rate89_written{};
    uint32_t rate89_after{};
    bool rate90_written{};
    uint32_t rate90_after{};
    bool rate91_written{};
    uint32_t rate91_after{};
    bool rate92_written{};
    uint32_t rate92_after{};
    bool rate93_written{};
    uint32_t rate93_after{};
    bool rate94_written{};
    uint32_t rate94_after{};
    bool rate95_written{};
    uint32_t rate95_after{};
    bool rate96_written{};
    uint32_t rate96_after{};
    bool rate97_written{};
    uint32_t rate97_after{};
    bool rate98_written{};
    uint32_t rate98_after{};
    bool rate99_written{};
    uint32_t rate99_after{};
    bool rate100_written{};
    uint32_t rate100_after{};
    bool rate101_written{};
    uint32_t rate101_after{};
    bool rate102_written{};
    uint32_t rate102_after{};
    bool rate103_written{};
    uint32_t rate103_after{};
    bool rate104_written{};
    uint32_t rate104_after{};
    bool rate105_written{};
    uint32_t rate105_after{};
    bool rate106_written{};
    uint32_t rate106_after{};
    bool rate107_written{};
    uint32_t rate107_after{};
    bool rate108_written{};
    uint32_t rate108_after{};
    bool rate109_written{};
    uint32_t rate109_after{};
    bool rate110_written{};
    uint32_t rate110_after{};
    bool rate111_written{};
    uint32_t rate111_after{};
    bool rate112_written{};
    uint32_t rate112_after{};
    bool rate113_written{};
    uint32_t rate113_after{};
    bool rate114_written{};
    uint32_t rate114_after{};
    bool rate115_written{};
    uint32_t rate115_after{};
    bool rate116_written{};
    uint32_t rate116_after{};
    bool rate117_written{};
    uint32_t rate117_after{};
    bool rate118_written{};
    uint32_t rate118_after{};
    bool rate119_written{};
    uint32_t rate119_after{};
    bool rate120_written{};
    uint32_t rate120_after{};
    bool rate121_written{};
    uint32_t rate121_after{};
    bool rate122_written{};
    uint32_t rate122_after{};
    bool rate123_written{};
    uint32_t rate123_after{};
    bool rate124_written{};
    uint32_t rate124_after{};
    bool rate125_written{};
    uint32_t rate125_after{};
    bool rate126_written{};
    uint32_t rate126_after{};
    bool rate127_written{};
    uint32_t rate127_after{};
    bool rate128_written{};
    uint32_t rate128_after{};
    bool rate129_written{};
    uint32_t rate129_after{};
    bool rate130_written{};
    uint32_t rate130_after{};
    bool rate131_written{};
    uint32_t rate131_after{};
    bool rate132_written{};
    uint32_t rate132_after{};
    bool rate133_written{};
    uint32_t rate133_after{};
    bool rate134_written{};
    uint32_t rate134_after{};
    bool rate135_written{};
    uint32_t rate135_after{};
    bool rate136_written{};
    uint32_t rate136_after{};
    bool rate137_written{};
    uint32_t rate137_after{};
    bool rate138_written{};
    uint32_t rate138_after{};
    bool rate139_written{};
    uint32_t rate139_after{};
    bool rate140_written{};
    uint32_t rate140_after{};
    bool rate141_written{};
    uint32_t rate141_after{};
    bool rate142_written{};
    uint32_t rate142_after{};
    bool rate143_written{};
    uint32_t rate143_after{};
    bool rate144_written{};
    uint32_t rate144_after{};
    bool rate145_written{};
    uint32_t rate145_after{};
    bool rate146_written{};
    uint32_t rate146_after{};
    bool rate147_written{};
    uint32_t rate147_after{};
    bool rate148_written{};
    uint32_t rate148_after{};
    bool rate149_written{};
    uint32_t rate149_after{};
    bool rate150_written{};
    uint32_t rate150_after{};
    bool rate151_written{};
    uint32_t rate151_after{};
    bool rate152_written{};
    uint32_t rate152_after{};
    bool rate153_written{};
    uint32_t rate153_after{};
    bool rate154_written{};
    uint32_t rate154_after{};
    bool rate155_written{};
    uint32_t rate155_after{};
    bool rate156_written{};
    uint32_t rate156_after{};
    bool rate157_written{};
    uint32_t rate157_after{};
    bool rate158_written{};
    uint32_t rate158_after{};
    bool rate159_written{};
    uint32_t rate159_after{};
    bool rate160_written{};
    uint32_t rate160_after{};
    bool rate161_written{};
    uint32_t rate161_after{};
    bool rate162_written{};
    uint32_t rate162_after{};
    bool rate163_written{};
    uint32_t rate163_after{};
    bool rate164_written{};
    uint32_t rate164_after{};
    bool rate165_written{};
    uint32_t rate165_after{};
    bool rate166_written{};
    uint32_t rate166_after{};
    bool rate167_written{};
    uint32_t rate167_after{};
    bool rate168_written{};
    uint32_t rate168_after{};
    bool rate169_written{};
    uint32_t rate169_after{};
    bool rate170_written{};
    uint32_t rate170_after{};
    /// Index into terrain_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into terrain_start_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TerrainStartCalled : uint8_t { terrain_start_calls_read, terrain_start_calls_allocate, terrain_start_calls_reserve, terrain_start_calls_palette, terrain_start_calls_colour, terrain_start_calls_terrain, terrain_start_calls_release, terrain_start_calls_drop, terrain_start_calls_table, terrain_start_calls_stamp, terrain_start_calls_state, terrain_start_calls_feature, terrain_start_calls_shade, terrain_start_calls_blue, terrain_start_calls_alpha, terrain_start_calls_definition };

inline const auto& terrain_start_cases = reference_file.cases<TerrainStartCase, 4>("terrain_start");
inline const auto& terrain_start_changes = reference_file.changes<9096>("terrain_start");
inline const auto& terrain_start_calls = reference_file.calls<TerrainStartCalled, 2, 1501>("terrain_start");

// clang-format on

template <class T>
auto bytes(T& object) {
    return std::as_writable_bytes(std::span{&object, 1});
}

/// Apply the changes to a copy of the starting bytes, so unchanged bytes are checked too.
void apply(const TerrainStartCase& c, TerrainStartBuffer buffer, std::span<std::byte> expected) {
    for (const auto& item :
         std::span{terrain_start_changes}.subspan(c.first_change, c.change_count)) {
        if (item.buffer == buffer) {
            OA_CHECK(item.offset < expected.size());
            if (item.offset < expected.size())
                expected[item.offset] = static_cast<std::byte>(item.value);
        }
    }
}

void check_bytes(
    const TerrainStartCase& c,
    TerrainStartBuffer buffer,
    std::span<const std::byte> actual,
    std::byte fill = {}
) {
    std::vector<std::byte> expected(actual.size(), fill);
    apply(c, buffer, expected);
    const auto mismatch = std::mismatch(expected.begin(), expected.end(), actual.begin());
    if (mismatch.first != expected.end()) {
        std::fprintf(
            stderr,
            "terrain case %u, buffer %d byte %td, expected %u, got %u\n",
            c.first_call,
            static_cast<int>(buffer),
            mismatch.first - expected.begin(),
            static_cast<unsigned>(*mismatch.first),
            static_cast<unsigned>(*mismatch.second)
        );
        OA_CHECK(false);
    }
}

struct Replay {
    const TerrainStartCase& c;
    KingdomsGame game{};
    sim::scenario::mission_state::Mission mission{};
    std::array<uint8_t, 2048> file{};
    std::vector<sim::map::MapPlot> plots{};
    std::vector<uint16_t> sight{};
    app::MatchTerrain output{plots, sight};
    sim::visibility::SightQueue queue{};
    app::MatchRadar radar{};
    std::array<app::TerrainPicture, 2> pictures{};
    std::array<std::size_t, 2> picture_bytes{};
    std::size_t graphic_bytes{};
    std::size_t cell_bytes{};
    sim::features::FeatureTable table{game};
    sim::features::FeatureObjects objects{game};
    data::defs_features::FeatureFiles files{};
    data::defs_features::FeatureTable scenery{};
    app::MapFeatures features{files, scenery, {}, table, objects};
    std::vector<TerrainStartCalled> events{};
    std::vector<std::array<uint32_t, 2>> stamps{};

    static Replay& get(void* p) { return *static_cast<Replay*>(p); }

    /// Rebuild the file, including the independent texture coordinate grids.
    void prepare() {
        game.mission = 1;
        game.mission_script = c.game_resume;
        game.feature_defs = 1;
        game.feature_def_count = static_cast<int32_t>(c.game_types);
        game.map_x = std::bit_cast<float>(c.game_view_x);
        game.map_y = std::bit_cast<float>(c.game_view_y);
        mission.strings[1][0] = static_cast<char>(c.mission_path);
        mission.kingdom[0] = static_cast<char>(c.mission_kingdom);
        mission.min_wind = c.mission_minimum;
        mission.max_wind = c.mission_maximum;
        mission.tidal_strength = std::bit_cast<float>(c.mission_tide);
        mission.lava_world = c.mission_lava;
        mission.features = 1;
        mission.feature_count = static_cast<uint32_t>(c.mission_count);
        const auto& header = c.tnt_header;
        std::memcpy(file.data(), header, sizeof header);
        std::memcpy(file.data() + header[4], c.tnt_heights, sizeof c.tnt_heights);
        std::memcpy(file.data() + header[5], c.tnt_features, sizeof c.tnt_features);
        file[header[6] + tnt::layout::feature_name_offset] = c.tnt_feature_name;
        std::memcpy(file.data() + header[8], c.tnt_names, sizeof c.tnt_names);
        std::memcpy(file.data() + header[9], c.tnt_columns, sizeof c.tnt_columns);
        std::memcpy(file.data() + header[10], c.tnt_rows, sizeof c.tnt_rows);
        if (header[11])
            std::memcpy(file.data() + header[11], c.tnt_small, sizeof c.tnt_small);
        if (header[12])
            std::memcpy(file.data() + header[12], c.tnt_large, sizeof c.tnt_large);
        plots.resize(header[1] * header[2]);
        auto memory = std::as_writable_bytes(std::span{plots});
        std::fill(memory.begin(), memory.end(), std::byte{0x55});
        sight.resize(plots.size() / 4, 0x5555);
        queue.count = c.pending;
    }

    static std::span<const uint8_t> read(void* p, const char* path) {
        auto& r = get(p);
        r.events.push_back(terrain_start_calls_read);
        OA_CHECK(path == r.mission.strings[1]);
        OA_CHECK(r.game.map_load_percent == 1);
        return r.file;
    }

    static void release(void* p, std::span<const uint8_t> file) {
        auto& r = get(p);
        r.events.push_back(terrain_start_calls_release);
        OA_CHECK(r.file.data() == file.data());
        OA_CHECK(r.game.plot_load_percent == 90);
    }

    static oa_ref32 palette(void* p, const char* name) {
        auto& r = get(p);
        r.events.push_back(terrain_start_calls_palette);
        OA_CHECK(name == r.mission.kingdom);
        OA_CHECK(r.game.map_load_percent == 95);
        return 42;
    }

    static oa_ref32 grey(void* p, const char* name) {
        auto& r = get(p);
        r.events.push_back(terrain_start_calls_colour);
        OA_CHECK(name == r.mission.kingdom);
        return 43;
    }

    static void sections(
        void* p,
        const KingdomsTerrainLoad& load,
        std::span<const KingdomsGraphicCell> tiles,
        std::span<const tnt::TileAttr> cells,
        KingdomsTerrainTileSet& set,
        std::span<KingdomsTerrainTexel> texels
    ) {
        auto& r = get(p);
        r.events.push_back(terrain_start_calls_terrain);
        OA_CHECK(r.game.map_load_percent == 100);
        OA_CHECK(load.version == r.c.tnt_header[0]);
        OA_CHECK(load.width == static_cast<int32_t>(r.c.tnt_header[1]));
        OA_CHECK(load.height == static_cast<int32_t>(r.c.tnt_header[2]));
        OA_CHECK(load.sea_level == r.c.tnt_header[3]);
        OA_CHECK(load.feature_count == static_cast<int32_t>(r.c.tnt_header[7]));
        OA_CHECK(load.feature_index_limit == tnt::value::kingdoms_feature_index_limit);
        OA_CHECK(
            load.feature_names && load.graphic_cells && load.owns_attributes && load.attributes
        );
        OA_CHECK((load.minimap != 0) == (r.c.tnt_header[11] != 0));
        OA_CHECK((load.full_screen_radar != 0) == (r.c.tnt_header[12] != 0));
        OA_CHECK(texels.size() == tiles.size());
        OA_CHECK(&set == &r.output.tile_set);
        check_bytes(r.c, terrain_start_tiles, std::as_bytes(tiles));
        r.graphic_bytes = tiles.size_bytes();
        check_bytes(r.c, terrain_start_cells, std::as_bytes(cells));
        r.cell_bytes = cells.size_bytes();
    }

    template <TerrainStartCalled Kind, oa_ref32 Result>
    static oa_ref32 colour(void* p, const char* name) {
        auto& r = get(p);
        r.events.push_back(Kind);
        OA_CHECK(std::string{r.mission.kingdom} + "_features" == name);
        OA_CHECK(r.game.terrain_load_percent == 100);
        OA_CHECK(r.game.plot_load_percent == 20);
        OA_CHECK(r.objects.plots.size_bytes() == r.plots.size() * sizeof(sim::map::MapPlot));
        for (const auto& plot : r.objects.plots) {
            OA_CHECK(!plot.ground_unit && !plot.air_unit && plot.marks == 0x4000);
            OA_CHECK(plot.feature == sim::map::feature_none);
        }
        return Result;
    }

    static uint32_t open_picture(void* p, const char* name) {
        auto& r = get(p);
        r.events.push_back(terrain_start_calls_definition);
        OA_CHECK(static_cast<uint8_t>(name[0]) == r.c.tnt_feature_name && !name[1]);
        return 0;
    }

    static app::TerrainPicture
    allocate(void* p, const char* name, uint32_t width, uint32_t height) {
        auto& r = get(p);
        const bool big = std::string_view{name} == "TED GENERATED BIG PIC";
        OA_CHECK(big || std::string_view{name} == "TED GENERATED PIC");
        const auto index = big ? 1u : 0u;
        r.picture_bytes[index] = sizeof(present::core::Picture) + width * height;
        return r.pictures[index] = r.radar.allocate(name, width, height);
    }

    static void stamp(void* p, uint32_t cell, uint32_t footprint) {
        auto& r = get(p);
        r.events.push_back(terrain_start_calls_stamp);
        r.stamps.push_back({cell, footprint});
    }

    static int texture(void* p, void* device, int32_t argument) {
        OA_CHECK(device == p);
        OA_CHECK(argument == sim::visibility::shroud_query_arg);
        auto& r = get(p);
        r.events.push_back(terrain_start_calls_table);
        OA_CHECK(r.queue.count == 0);
        OA_CHECK(r.game.plot_load_percent == 95);
        OA_CHECK(r.game.sort_unit_list && r.game.sort_indices && r.game.sort_line_count);
        return 0;
    }

    /// Check allocation sizes, event order and the exact footprints stamped.
    void check_calls() const {
        std::array<std::size_t, terrain_start_shroud + 1> sizes{};
        OA_CHECK(output.shroud.picture != nullptr);
        sizes[terrain_start_shroud] = sizeof(sim::visibility::ShroudPicture);
        sizes[terrain_start_unit] = sizeof features.feature_unit;
        sizes[terrain_start_animations] = objects.animations.size_bytes();
        sizes[terrain_start_tiles] = graphic_bytes;
        sizes[terrain_start_cells] = cell_bytes;
        sizes[terrain_start_data] = std::span{output.texels}.size_bytes();
        sizes[terrain_start_atlas] = sizeof output.tile_set;
        sizes[terrain_start_plots] = std::span{plots}.size_bytes();
        sizes[terrain_start_mapped] = std::span{sight}.size_bytes();
        sizes[terrain_start_outside] = sizeof output.outside;
        sizes[terrain_start_buckets] = std::span{output.buckets}.size_bytes();
        sizes[terrain_start_altitudes] = std::span{output.heights}.size_bytes();
        sizes[terrain_start_sort] = std::span{output.sort_units}.size_bytes();
        sizes[terrain_start_indices] = std::span{output.sort_indices}.size_bytes();
        sizes[terrain_start_counts] = std::span{output.sort_counts}.size_bytes();
        sizes[terrain_start_small] = picture_bytes[0];
        sizes[terrain_start_large] = picture_bytes[1];
        std::vector<TerrainStartCalled> expected;
        std::vector<std::array<uint32_t, 2>> footprints;
        for (const auto& call :
             std::span{terrain_start_calls}.subspan(c.first_call, c.call_count)) {
            if (call.called == terrain_start_calls_allocate ||
                call.called == terrain_start_calls_reserve) {
                const auto length = call.arguments[call.argument_count - 1].offset;
                OA_CHECK(
                    sizes[static_cast<std::size_t>(call.result.buffer)] ==
                    static_cast<std::size_t>(length)
                );
            } else if (
                call.called != terrain_start_calls_drop &&
                call.called != terrain_start_calls_feature &&
                call.called != terrain_start_calls_state
            ) {
                expected.push_back(call.called);
                if (call.called == terrain_start_calls_stamp)
                    footprints.push_back(
                        {static_cast<uint32_t>(call.arguments[0].offset),
                         static_cast<uint32_t>(call.arguments[1].offset)}
                    );
            }
        }
        OA_CHECK(events == expected);
        OA_CHECK(stamps == footprints);
    }

    void check_picture(TerrainStartBuffer buffer, std::size_t index) const {
        const auto plane = pictures[index];
        if (!plane.picture)
            return;
        const auto& setup = radar.setup();
        OA_CHECK(&setup.picture(setup.display.context, plane.slot) == plane.picture);
        std::vector<std::byte> expected(picture_bytes[index]);
        apply(c, buffer, expected);
        present::core::Picture picture{};
        std::memcpy(&picture, expected.data(), sizeof picture);
        OA_CHECK(picture.data != 0);
        const auto access = radar.access();
        picture.data = plane.picture->data;
        OA_CHECK(
            access.resolve(access.context, picture.data) ==
            reinterpret_cast<uint8_t*>(plane.picture + 1)
        );
        std::memcpy(expected.data(), &picture, sizeof picture);
        OA_CHECK(std::memcmp(plane.picture, expected.data(), expected.size()) == 0);
    }

    /// Match every sampled phase and rate before drawing any water.
    void check_waves() const {
        const uint32_t phases[] = {
            c.phase0_after,   c.phase1_after,   c.phase2_after,   c.phase3_after,
            c.phase4_after,   c.phase5_after,   c.phase6_after,   c.phase7_after,
            c.phase8_after,   c.phase9_after,   c.phase10_after,  c.phase11_after,
            c.phase12_after,  c.phase13_after,  c.phase14_after,  c.phase15_after,
            c.phase16_after,  c.phase17_after,  c.phase18_after,  c.phase19_after,
            c.phase20_after,  c.phase21_after,  c.phase22_after,  c.phase23_after,
            c.phase24_after,  c.phase25_after,  c.phase26_after,  c.phase27_after,
            c.phase28_after,  c.phase29_after,  c.phase30_after,  c.phase31_after,
            c.phase32_after,  c.phase33_after,  c.phase34_after,  c.phase35_after,
            c.phase36_after,  c.phase37_after,  c.phase38_after,  c.phase39_after,
            c.phase40_after,  c.phase41_after,  c.phase42_after,  c.phase43_after,
            c.phase44_after,  c.phase45_after,  c.phase46_after,  c.phase47_after,
            c.phase48_after,  c.phase49_after,  c.phase50_after,  c.phase51_after,
            c.phase52_after,  c.phase53_after,  c.phase54_after,  c.phase55_after,
            c.phase56_after,  c.phase57_after,  c.phase58_after,  c.phase59_after,
            c.phase60_after,  c.phase61_after,  c.phase62_after,  c.phase63_after,
            c.phase64_after,  c.phase65_after,  c.phase66_after,  c.phase67_after,
            c.phase68_after,  c.phase69_after,  c.phase70_after,  c.phase71_after,
            c.phase72_after,  c.phase73_after,  c.phase74_after,  c.phase75_after,
            c.phase76_after,  c.phase77_after,  c.phase78_after,  c.phase79_after,
            c.phase80_after,  c.phase81_after,  c.phase82_after,  c.phase83_after,
            c.phase84_after,  c.phase85_after,  c.phase86_after,  c.phase87_after,
            c.phase88_after,  c.phase89_after,  c.phase90_after,  c.phase91_after,
            c.phase92_after,  c.phase93_after,  c.phase94_after,  c.phase95_after,
            c.phase96_after,  c.phase97_after,  c.phase98_after,  c.phase99_after,
            c.phase100_after, c.phase101_after, c.phase102_after, c.phase103_after,
            c.phase104_after, c.phase105_after, c.phase106_after, c.phase107_after,
            c.phase108_after, c.phase109_after, c.phase110_after, c.phase111_after,
            c.phase112_after, c.phase113_after, c.phase114_after, c.phase115_after,
            c.phase116_after, c.phase117_after, c.phase118_after, c.phase119_after,
            c.phase120_after, c.phase121_after, c.phase122_after, c.phase123_after,
            c.phase124_after, c.phase125_after, c.phase126_after, c.phase127_after,
            c.phase128_after, c.phase129_after, c.phase130_after, c.phase131_after,
            c.phase132_after, c.phase133_after, c.phase134_after, c.phase135_after,
            c.phase136_after, c.phase137_after, c.phase138_after, c.phase139_after,
            c.phase140_after, c.phase141_after, c.phase142_after, c.phase143_after,
            c.phase144_after, c.phase145_after, c.phase146_after, c.phase147_after,
            c.phase148_after, c.phase149_after, c.phase150_after, c.phase151_after,
            c.phase152_after, c.phase153_after, c.phase154_after, c.phase155_after,
            c.phase156_after, c.phase157_after, c.phase158_after, c.phase159_after,
            c.phase160_after, c.phase161_after, c.phase162_after, c.phase163_after,
            c.phase164_after, c.phase165_after, c.phase166_after, c.phase167_after,
            c.phase168_after, c.phase169_after, c.phase170_after
        };
        const uint32_t rates[] = {
            c.rate0_after,   c.rate1_after,   c.rate2_after,   c.rate3_after,   c.rate4_after,
            c.rate5_after,   c.rate6_after,   c.rate7_after,   c.rate8_after,   c.rate9_after,
            c.rate10_after,  c.rate11_after,  c.rate12_after,  c.rate13_after,  c.rate14_after,
            c.rate15_after,  c.rate16_after,  c.rate17_after,  c.rate18_after,  c.rate19_after,
            c.rate20_after,  c.rate21_after,  c.rate22_after,  c.rate23_after,  c.rate24_after,
            c.rate25_after,  c.rate26_after,  c.rate27_after,  c.rate28_after,  c.rate29_after,
            c.rate30_after,  c.rate31_after,  c.rate32_after,  c.rate33_after,  c.rate34_after,
            c.rate35_after,  c.rate36_after,  c.rate37_after,  c.rate38_after,  c.rate39_after,
            c.rate40_after,  c.rate41_after,  c.rate42_after,  c.rate43_after,  c.rate44_after,
            c.rate45_after,  c.rate46_after,  c.rate47_after,  c.rate48_after,  c.rate49_after,
            c.rate50_after,  c.rate51_after,  c.rate52_after,  c.rate53_after,  c.rate54_after,
            c.rate55_after,  c.rate56_after,  c.rate57_after,  c.rate58_after,  c.rate59_after,
            c.rate60_after,  c.rate61_after,  c.rate62_after,  c.rate63_after,  c.rate64_after,
            c.rate65_after,  c.rate66_after,  c.rate67_after,  c.rate68_after,  c.rate69_after,
            c.rate70_after,  c.rate71_after,  c.rate72_after,  c.rate73_after,  c.rate74_after,
            c.rate75_after,  c.rate76_after,  c.rate77_after,  c.rate78_after,  c.rate79_after,
            c.rate80_after,  c.rate81_after,  c.rate82_after,  c.rate83_after,  c.rate84_after,
            c.rate85_after,  c.rate86_after,  c.rate87_after,  c.rate88_after,  c.rate89_after,
            c.rate90_after,  c.rate91_after,  c.rate92_after,  c.rate93_after,  c.rate94_after,
            c.rate95_after,  c.rate96_after,  c.rate97_after,  c.rate98_after,  c.rate99_after,
            c.rate100_after, c.rate101_after, c.rate102_after, c.rate103_after, c.rate104_after,
            c.rate105_after, c.rate106_after, c.rate107_after, c.rate108_after, c.rate109_after,
            c.rate110_after, c.rate111_after, c.rate112_after, c.rate113_after, c.rate114_after,
            c.rate115_after, c.rate116_after, c.rate117_after, c.rate118_after, c.rate119_after,
            c.rate120_after, c.rate121_after, c.rate122_after, c.rate123_after, c.rate124_after,
            c.rate125_after, c.rate126_after, c.rate127_after, c.rate128_after, c.rate129_after,
            c.rate130_after, c.rate131_after, c.rate132_after, c.rate133_after, c.rate134_after,
            c.rate135_after, c.rate136_after, c.rate137_after, c.rate138_after, c.rate139_after,
            c.rate140_after, c.rate141_after, c.rate142_after, c.rate143_after, c.rate144_after,
            c.rate145_after, c.rate146_after, c.rate147_after, c.rate148_after, c.rate149_after,
            c.rate150_after, c.rate151_after, c.rate152_after, c.rate153_after, c.rate154_after,
            c.rate155_after, c.rate156_after, c.rate157_after, c.rate158_after, c.rate159_after,
            c.rate160_after, c.rate161_after, c.rate162_after, c.rate163_after, c.rate164_after,
            c.rate165_after, c.rate166_after, c.rate167_after, c.rate168_after, c.rate169_after,
            c.rate170_after
        };
        static_assert(std::size(phases) == app::terrain_wave_count);
        static_assert(std::size(rates) == app::terrain_wave_count);
        for (std::size_t i = 0; i < app::terrain_wave_count; ++i) {
            OA_CHECK(std::bit_cast<uint32_t>(output.wave_phases[i]) == phases[i]);
            OA_CHECK(std::bit_cast<uint32_t>(output.wave_rates[i]) == rates[i]);
        }
    }

    void run() {
        prepare();
        KingdomsGame expected = game;
        const std::string name(1, static_cast<char>(c.features_name));
        const auto text =
            "[" + name + "]{filename=" + name + ";footprintx=" + std::to_string(c.features_width) +
            ";footprintz=" + std::to_string(c.features_depth) + ";randomorientation=" +
            ((c.features_flags & OA_KINGDOMS_FEATURE_RANDOM_ORIENTATION) ? "1" : "0") + ";}";
        auto& document = files.documents.emplace_back();
        OA_CHECK(
            oa::formats::tdf::parse_text(
                document.get(), text.c_str(), static_cast<uint32_t>(text.size()), false, nullptr
            )
        );
        const data::defs_features::FeatureHost host{.user = this, .open_picture = open_picture};
        features.sources.host = &host;
        sim::features::MissionFeature row{};
        row.name[0] = static_cast<char>(c.rows_name);
        row.x = c.rows_x;
        row.z = c.rows_z;
        objects.site_count = c.end - c.sites;
        objects.hooks.context = this;
        objects.hooks.stamp = stamp;
        uint32_t state = c.random_state;
        const app::TerrainLoadHooks hooks{
            this,
            read,
            release,
            palette,
            grey,
            sections,
            allocate,
            radar.access(),
            {this,
             colour<terrain_start_calls_palette, 44>,
             colour<terrain_start_calls_shade, 45>,
             colour<terrain_start_calls_blue, 46>,
             colour<terrain_start_calls_alpha, 47>},
            {.context = this,
             .manager = [](void* context) { return context; },
             .lock =
                 [](void* context, void* manager) {
                     OA_CHECK(context == manager);
                     return context;
                 },
             .unlock = [](void* context, void* manager) { OA_CHECK(context == manager); },
             .query = texture,
             .side_index = [](void*, oa_ref32) -> uint8_t { return 0; }}
        };
        OA_CHECK(
            app::load_match_terrain(mission, {&row, 1}, features, queue, state, output, hooks)
        );
        check_calls();
        check_waves();
        OA_CHECK(objects.site_count + c.sites == c.end_after);
        OA_CHECK(queue.count == c.pending_after);
        OA_CHECK(objects.plots.data() == plots.data());
        std::array<uint32_t, 6> random{};
        random.back() = c.random_state;
        apply(c, terrain_start_random, bytes(random));
        OA_CHECK(state == random.back());
        apply(c, terrain_start_game, bytes(expected));
        // Each independent array is addressed by its first slot. The outside bucket
        // is immediately after the grid in the byte offsets carried by units.
        expected.feature_anim = expected.feature_anim ? 1u : 0u;
        expected.feature_unit = expected.feature_unit ? 1u : 0u;
        expected.sort_unit_list = expected.sort_unit_list ? 1u : 0u;
        expected.sort_indices = expected.sort_indices ? 1u : 0u;
        expected.sort_line_count = expected.sort_line_count ? 1u : 0u;
        expected.minimap = expected.minimap ? pictures[0].slot : 0u;
        expected.full_screen_radar = expected.full_screen_radar ? pictures[1].slot : 0u;
        expected.sight_grid = expected.sight_grid ? 1u : 0u;
        expected.terrain_tile_set = expected.terrain_tile_set ? 1u : 0u;
        expected.terrain_texels = expected.terrain_texels ? 1u : 0u;
        expected.plot_memory = expected.plot_memory ? 1u : 0u;
        expected.height_bytes = expected.height_bytes ? 1u : 0u;
        expected.unit_grid = expected.unit_grid ? 1u : 0u;
        expected.altitude_limit =
            expected.altitude_limit
                ? static_cast<int32_t>(expected.unit_grid_count * sizeof(sim::map::GridCell))
                : 0;
        OA_CHECK(std::memcmp(&game, &expected, sizeof game) == 0);
        check_bytes(c, terrain_start_atlas, bytes(output.tile_set));
        check_bytes(c, terrain_start_plots, std::as_bytes(std::span{plots}), std::byte{0x55});
        check_bytes(c, terrain_start_mapped, std::as_bytes(std::span{sight}), std::byte{0x55});
        check_bytes(c, terrain_start_outside, bytes(output.outside));
        check_bytes(c, terrain_start_buckets, std::as_bytes(std::span{output.buckets}));
        check_bytes(c, terrain_start_altitudes, std::as_bytes(std::span{output.heights}));
        check_picture(terrain_start_small, 0);
        check_picture(terrain_start_large, 1);
    }
};

/// Seed 7's water waves start at this state and finish at this state.
void check_wave_stream() {
    constexpr uint32_t seed = 7;
    constexpr uint32_t first_wave = 0x003d7aaeu;
    constexpr uint32_t last_wave = 0x5f890a5du;
    constexpr int draws = static_cast<int>(app::terrain_wave_count) * 2;
    uint32_t state = seed;
    oa::base::rand15::rand15_step(&state);
    OA_CHECK(state == first_wave);

    uint32_t replay = seed;
    for (int step = 0; step < draws; ++step)
        oa::base::rand15::rand15_step(&replay);
    OA_CHECK(replay == last_wave);

    std::vector<sim::map::MapPlot> plots;
    std::vector<uint16_t> sight;
    app::MatchTerrain output{plots, sight};
    uint32_t waves = seed;
    app::initialize_terrain_waves(output, waves);
    OA_CHECK(waves == replay);
}
} // namespace

int main() {
    check_wave_stream();
    for (const auto& item : terrain_start_cases)
        Replay{item}.run();
    return oa::test::check_exit_status();
}
