// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check texture emitter creation and copying, packed colours and strided pictures.
#include "oa/kingdoms/present/effects/render_effects_03.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <span>

namespace {

using namespace oa::kingdoms;
namespace effects = oa::kingdoms::present::effects;

// Reference cases, generated: set kyhmnxnygq, 3 cases. Do not edit by hand.
enum BaseCopyBuffer : int8_t { base_copy_out, base_copy_input };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BaseCopyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BaseCopyCase {
    BaseCopyRef destination{};
    BaseCopyRef source{};
    uint8_t input_name[32]{};
    int32_t input_x{};
    int32_t input_y{};
    int32_t input_rate{};
    int32_t input_countdown{};
    BaseCopyRef result{};
    /// Index into base_copy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BaseCopyCase base_copy_cases[] = {
    {{base_copy_out, 0},
     {base_copy_input, 0},
     {98u,  117u, 114u, 115u, 116u, 0u,   108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     {base_copy_out, 0},
     0,
     26},
    {{base_copy_out, 0},
     {base_copy_input, 0},
     {0u,   108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     {base_copy_out, 0},
     26,
     21},
    {{base_copy_out, 0},
     {base_copy_input, 0},
     {66u, 66u, 66u, 66u, 66u, 66u, 66u, 66u, 66u, 66u, 66u, 66u, 66u, 66u, 66u, 66u,
      66u, 66u, 66u, 66u, 66u, 66u, 66u, 66u, 66u, 66u, 66u, 66u, 66u, 66u, 66u, 66u},
     0,
     1985281792,
     29,
     -7,
     {base_copy_out, 0},
     47,
     52},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BaseCopyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BaseCopyChange base_copy_changes[] = {
    {base_copy_out, 0, 0xf8},  {base_copy_out, 1, 0x2b},  {base_copy_out, 2, 0x5f},
    {base_copy_out, 3, 0x00},  {base_copy_out, 4, 0x62},  {base_copy_out, 5, 0x75},
    {base_copy_out, 6, 0x72},  {base_copy_out, 7, 0x73},  {base_copy_out, 8, 0x74},
    {base_copy_out, 9, 0x00},  {base_copy_out, 36, 0xff}, {base_copy_out, 37, 0xd7},
    {base_copy_out, 38, 0xe8}, {base_copy_out, 39, 0xff}, {base_copy_out, 40, 0x00},
    {base_copy_out, 41, 0xff}, {base_copy_out, 42, 0x54}, {base_copy_out, 43, 0x76},
    {base_copy_out, 44, 0x1d}, {base_copy_out, 45, 0x00}, {base_copy_out, 46, 0x00},
    {base_copy_out, 47, 0x00}, {base_copy_out, 48, 0x00}, {base_copy_out, 49, 0x00},
    {base_copy_out, 50, 0x00}, {base_copy_out, 51, 0x00}, {base_copy_out, 0, 0xf8},
    {base_copy_out, 1, 0x2b},  {base_copy_out, 2, 0x5f},  {base_copy_out, 3, 0x00},
    {base_copy_out, 4, 0x00},  {base_copy_out, 36, 0xff}, {base_copy_out, 37, 0xd7},
    {base_copy_out, 38, 0xe8}, {base_copy_out, 39, 0xff}, {base_copy_out, 40, 0x00},
    {base_copy_out, 41, 0xff}, {base_copy_out, 42, 0x54}, {base_copy_out, 43, 0x76},
    {base_copy_out, 44, 0x1d}, {base_copy_out, 45, 0x00}, {base_copy_out, 46, 0x00},
    {base_copy_out, 47, 0x00}, {base_copy_out, 48, 0x00}, {base_copy_out, 49, 0x00},
    {base_copy_out, 50, 0x00}, {base_copy_out, 51, 0x00}, {base_copy_out, 0, 0xf8},
    {base_copy_out, 1, 0x2b},  {base_copy_out, 2, 0x5f},  {base_copy_out, 3, 0x00},
    {base_copy_out, 4, 0x42},  {base_copy_out, 5, 0x42},  {base_copy_out, 6, 0x42},
    {base_copy_out, 7, 0x42},  {base_copy_out, 8, 0x42},  {base_copy_out, 9, 0x42},
    {base_copy_out, 10, 0x42}, {base_copy_out, 11, 0x42}, {base_copy_out, 12, 0x42},
    {base_copy_out, 13, 0x42}, {base_copy_out, 14, 0x42}, {base_copy_out, 15, 0x42},
    {base_copy_out, 16, 0x42}, {base_copy_out, 17, 0x42}, {base_copy_out, 18, 0x42},
    {base_copy_out, 19, 0x42}, {base_copy_out, 20, 0x42}, {base_copy_out, 21, 0x42},
    {base_copy_out, 22, 0x42}, {base_copy_out, 23, 0x42}, {base_copy_out, 24, 0x42},
    {base_copy_out, 25, 0x42}, {base_copy_out, 26, 0x42}, {base_copy_out, 27, 0x42},
    {base_copy_out, 28, 0x42}, {base_copy_out, 29, 0x42}, {base_copy_out, 30, 0x42},
    {base_copy_out, 31, 0x42}, {base_copy_out, 32, 0x42}, {base_copy_out, 33, 0x42},
    {base_copy_out, 34, 0x42}, {base_copy_out, 35, 0x42}, {base_copy_out, 36, 0x00},
    {base_copy_out, 37, 0x00}, {base_copy_out, 38, 0x00}, {base_copy_out, 39, 0x00},
    {base_copy_out, 40, 0x00}, {base_copy_out, 41, 0xff}, {base_copy_out, 42, 0x54},
    {base_copy_out, 43, 0x76}, {base_copy_out, 44, 0x1d}, {base_copy_out, 45, 0x00},
    {base_copy_out, 46, 0x00}, {base_copy_out, 47, 0x00}, {base_copy_out, 48, 0x00},
    {base_copy_out, 49, 0x00}, {base_copy_out, 50, 0x00}, {base_copy_out, 51, 0x00},
};

// End of reference cases kyhmnxnygq.
// Reference cases, generated: set prgyntkttv, 3 cases. Do not edit by hand.
enum ColoursBuffer : int8_t { colours_texture };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ColoursRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ColoursCase {
    ColoursRef effect{};
    int32_t texture_intensity{};
    uint32_t texture_palette[256]{};
    /// Index into colours_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ColoursCase colours_cases[] = {
    {{colours_texture, 0},
     4351,
     {683129967u,  3337565728u, 1697034193u, 56502658u,   2710938419u, 1070406884u, 3724842645u,
      2084311110u, 443779575u,  3098215336u, 1457683801u, 4112119562u, 2471588027u, 831056492u,
      3485492253u, 1844960718u, 204429183u,  2858864944u, 1218333409u, 3872769170u, 2232237635u,
      591706100u,  3246141861u, 1605610326u, 4260046087u, 2619514552u, 978983017u,  3633418778u,
      1992887243u, 352355708u,  3006791469u, 1366259934u, 4020695695u, 2380164160u, 739632625u,
      3394068386u, 1753536851u, 113005316u,  2767441077u, 1126909542u, 3781345303u, 2140813768u,
      500282233u,  3154717994u, 1514186459u, 4168622220u, 2528090685u, 887559150u,  3541994911u,
      1901463376u, 260931841u,  2915367602u, 1274836067u, 3929271828u, 2288740293u, 648208758u,
      3302644519u, 1662112984u, 21581449u,   2676017210u, 1035485675u, 3689921436u, 2049389901u,
      408858366u,  3063294127u, 1422762592u, 4077198353u, 2436666818u, 796135283u,  3450571044u,
      1810039509u, 169507974u,  2823943735u, 1183412200u, 3837847961u, 2197316426u, 556784891u,
      3211220652u, 1570689117u, 4225124878u, 2584593343u, 944061808u,  3598497569u, 1957966034u,
      317434499u,  2971870260u, 1331338725u, 3985774486u, 2345242951u, 704711416u,  3359147177u,
      1718615642u, 78084107u,   2732519868u, 1091988333u, 3746424094u, 2105892559u, 465361024u,
      3119796785u, 1479265250u, 4133701011u, 2493169476u, 852637941u,  3507073702u, 1866542167u,
      226010632u,  2880446393u, 1239914858u, 3894350619u, 2253819084u, 613287549u,  3267723310u,
      1627191775u, 4281627536u, 2641096001u, 1000564466u, 3655000227u, 2014468692u, 373937157u,
      3028372918u, 1387841383u, 4042277144u, 2401745609u, 761214074u,  3415649835u, 1775118300u,
      134586765u,  2789022526u, 1148490991u, 3802926752u, 2162395217u, 521863682u,  3176299443u,
      1535767908u, 4190203669u, 2549672134u, 909140599u,  3563576360u, 1923044825u, 282513290u,
      2936949051u, 1296417516u, 3950853277u, 2310321742u, 669790207u,  3324225968u, 1683694433u,
      43162898u,   2697598659u, 1057067124u, 3711502885u, 2070971350u, 430439815u,  3084875576u,
      1444344041u, 4098779802u, 2458248267u, 817716732u,  3472152493u, 1831620958u, 191089423u,
      2845525184u, 1204993649u, 3859429410u, 2218897875u, 578366340u,  3232802101u, 1592270566u,
      4246706327u, 2606174792u, 965643257u,  3620079018u, 1979547483u, 339015948u,  2993451709u,
      1352920174u, 4007355935u, 2366824400u, 726292865u,  3380728626u, 1740197091u, 99665556u,
      2754101317u, 1113569782u, 3768005543u, 2127474008u, 486942473u,  3141378234u, 1500846699u,
      4155282460u, 2514750925u, 874219390u,  3528655151u, 1888123616u, 247592081u,  2902027842u,
      1261496307u, 3915932068u, 2275400533u, 634868998u,  3289304759u, 1648773224u, 8241689u,
      2662677450u, 1022145915u, 3676581676u, 2036050141u, 395518606u,  3049954367u, 1409422832u,
      4063858593u, 2423327058u, 782795523u,  3437231284u, 1796699749u, 156168214u,  2810603975u,
      1170072440u, 3824508201u, 2183976666u, 543445131u,  3197880892u, 1557349357u, 4211785118u,
      2571253583u, 930722048u,  3585157809u, 1944626274u, 304094739u,  2958530500u, 1317998965u,
      3972434726u, 2331903191u, 691371656u,  3345807417u, 1705275882u, 64744347u,   2719180108u,
      1078648573u, 3733084334u, 2092552799u, 452021264u,  3106457025u, 1465925490u, 4120361251u,
      2479829716u, 839298181u,  3493733942u, 1853202407u, 212670872u,  2867106633u, 1226575098u,
      3881010859u, 2240479324u, 599947789u,  3254383550u},
     0,
     509},
    {{colours_texture, 0},
     -515,
     {683129967u,  3337565728u, 1697034193u, 56502658u,   2710938419u, 1070406884u, 3724842645u,
      2084311110u, 443779575u,  3098215336u, 1457683801u, 4112119562u, 2471588027u, 831056492u,
      3485492253u, 1844960718u, 204429183u,  2858864944u, 1218333409u, 3872769170u, 2232237635u,
      591706100u,  3246141861u, 1605610326u, 4260046087u, 2619514552u, 978983017u,  3633418778u,
      1992887243u, 352355708u,  3006791469u, 1366259934u, 4020695695u, 2380164160u, 739632625u,
      3394068386u, 1753536851u, 113005316u,  2767441077u, 1126909542u, 3781345303u, 2140813768u,
      500282233u,  3154717994u, 1514186459u, 4168622220u, 2528090685u, 887559150u,  3541994911u,
      1901463376u, 260931841u,  2915367602u, 1274836067u, 3929271828u, 2288740293u, 648208758u,
      3302644519u, 1662112984u, 21581449u,   2676017210u, 1035485675u, 3689921436u, 2049389901u,
      408858366u,  3063294127u, 1422762592u, 4077198353u, 2436666818u, 796135283u,  3450571044u,
      1810039509u, 169507974u,  2823943735u, 1183412200u, 3837847961u, 2197316426u, 556784891u,
      3211220652u, 1570689117u, 4225124878u, 2584593343u, 944061808u,  3598497569u, 1957966034u,
      317434499u,  2971870260u, 1331338725u, 3985774486u, 2345242951u, 704711416u,  3359147177u,
      1718615642u, 78084107u,   2732519868u, 1091988333u, 3746424094u, 2105892559u, 465361024u,
      3119796785u, 1479265250u, 4133701011u, 2493169476u, 852637941u,  3507073702u, 1866542167u,
      226010632u,  2880446393u, 1239914858u, 3894350619u, 2253819084u, 613287549u,  3267723310u,
      1627191775u, 4281627536u, 2641096001u, 1000564466u, 3655000227u, 2014468692u, 373937157u,
      3028372918u, 1387841383u, 4042277144u, 2401745609u, 761214074u,  3415649835u, 1775118300u,
      134586765u,  2789022526u, 1148490991u, 3802926752u, 2162395217u, 521863682u,  3176299443u,
      1535767908u, 4190203669u, 2549672134u, 909140599u,  3563576360u, 1923044825u, 282513290u,
      2936949051u, 1296417516u, 3950853277u, 2310321742u, 669790207u,  3324225968u, 1683694433u,
      43162898u,   2697598659u, 1057067124u, 3711502885u, 2070971350u, 430439815u,  3084875576u,
      1444344041u, 4098779802u, 2458248267u, 817716732u,  3472152493u, 1831620958u, 191089423u,
      2845525184u, 1204993649u, 3859429410u, 2218897875u, 578366340u,  3232802101u, 1592270566u,
      4246706327u, 2606174792u, 965643257u,  3620079018u, 1979547483u, 339015948u,  2993451709u,
      1352920174u, 4007355935u, 2366824400u, 726292865u,  3380728626u, 1740197091u, 99665556u,
      2754101317u, 1113569782u, 3768005543u, 2127474008u, 486942473u,  3141378234u, 1500846699u,
      4155282460u, 2514750925u, 874219390u,  3528655151u, 1888123616u, 247592081u,  2902027842u,
      1261496307u, 3915932068u, 2275400533u, 634868998u,  3289304759u, 1648773224u, 8241689u,
      2662677450u, 1022145915u, 3676581676u, 2036050141u, 395518606u,  3049954367u, 1409422832u,
      4063858593u, 2423327058u, 782795523u,  3437231284u, 1796699749u, 156168214u,  2810603975u,
      1170072440u, 3824508201u, 2183976666u, 543445131u,  3197880892u, 1557349357u, 4211785118u,
      2571253583u, 930722048u,  3585157809u, 1944626274u, 304094739u,  2958530500u, 1317998965u,
      3972434726u, 2331903191u, 691371656u,  3345807417u, 1705275882u, 64744347u,   2719180108u,
      1078648573u, 3733084334u, 2092552799u, 452021264u,  3106457025u, 1465925490u, 4120361251u,
      2479829716u, 839298181u,  3493733942u, 1853202407u, 212670872u,  2867106633u, 1226575098u,
      3881010859u, 2240479324u, 599947789u,  3254383550u},
     509,
     509},
    {{colours_texture, 0},
     256,
     {683129967u,  3337565728u, 1697034193u, 56502658u,   2710938419u, 1070406884u, 3724842645u,
      2084311110u, 443779575u,  3098215336u, 1457683801u, 4112119562u, 2471588027u, 831056492u,
      3485492253u, 1844960718u, 204429183u,  2858864944u, 1218333409u, 3872769170u, 2232237635u,
      591706100u,  3246141861u, 1605610326u, 4260046087u, 2619514552u, 978983017u,  3633418778u,
      1992887243u, 352355708u,  3006791469u, 1366259934u, 4020695695u, 2380164160u, 739632625u,
      3394068386u, 1753536851u, 113005316u,  2767441077u, 1126909542u, 3781345303u, 2140813768u,
      500282233u,  3154717994u, 1514186459u, 4168622220u, 2528090685u, 887559150u,  3541994911u,
      1901463376u, 260931841u,  2915367602u, 1274836067u, 3929271828u, 2288740293u, 648208758u,
      3302644519u, 1662112984u, 21581449u,   2676017210u, 1035485675u, 3689921436u, 2049389901u,
      408858366u,  3063294127u, 1422762592u, 4077198353u, 2436666818u, 796135283u,  3450571044u,
      1810039509u, 169507974u,  2823943735u, 1183412200u, 3837847961u, 2197316426u, 556784891u,
      3211220652u, 1570689117u, 4225124878u, 2584593343u, 944061808u,  3598497569u, 1957966034u,
      317434499u,  2971870260u, 1331338725u, 3985774486u, 2345242951u, 704711416u,  3359147177u,
      1718615642u, 78084107u,   2732519868u, 1091988333u, 3746424094u, 2105892559u, 465361024u,
      3119796785u, 1479265250u, 4133701011u, 2493169476u, 852637941u,  3507073702u, 1866542167u,
      226010632u,  2880446393u, 1239914858u, 3894350619u, 2253819084u, 613287549u,  3267723310u,
      1627191775u, 4281627536u, 2641096001u, 1000564466u, 3655000227u, 2014468692u, 373937157u,
      3028372918u, 1387841383u, 4042277144u, 2401745609u, 761214074u,  3415649835u, 1775118300u,
      134586765u,  2789022526u, 1148490991u, 3802926752u, 2162395217u, 521863682u,  3176299443u,
      1535767908u, 4190203669u, 2549672134u, 909140599u,  3563576360u, 1923044825u, 282513290u,
      2936949051u, 1296417516u, 3950853277u, 2310321742u, 669790207u,  3324225968u, 1683694433u,
      43162898u,   2697598659u, 1057067124u, 3711502885u, 2070971350u, 430439815u,  3084875576u,
      1444344041u, 4098779802u, 2458248267u, 817716732u,  3472152493u, 1831620958u, 191089423u,
      2845525184u, 1204993649u, 3859429410u, 2218897875u, 578366340u,  3232802101u, 1592270566u,
      4246706327u, 2606174792u, 965643257u,  3620079018u, 1979547483u, 339015948u,  2993451709u,
      1352920174u, 4007355935u, 2366824400u, 726292865u,  3380728626u, 1740197091u, 99665556u,
      2754101317u, 1113569782u, 3768005543u, 2127474008u, 486942473u,  3141378234u, 1500846699u,
      4155282460u, 2514750925u, 874219390u,  3528655151u, 1888123616u, 247592081u,  2902027842u,
      1261496307u, 3915932068u, 2275400533u, 634868998u,  3289304759u, 1648773224u, 8241689u,
      2662677450u, 1022145915u, 3676581676u, 2036050141u, 395518606u,  3049954367u, 1409422832u,
      4063858593u, 2423327058u, 782795523u,  3437231284u, 1796699749u, 156168214u,  2810603975u,
      1170072440u, 3824508201u, 2183976666u, 543445131u,  3197880892u, 1557349357u, 4211785118u,
      2571253583u, 930722048u,  3585157809u, 1944626274u, 304094739u,  2958530500u, 1317998965u,
      3972434726u, 2331903191u, 691371656u,  3345807417u, 1705275882u, 64744347u,   2719180108u,
      1078648573u, 3733084334u, 2092552799u, 452021264u,  3106457025u, 1465925490u, 4120361251u,
      2479829716u, 839298181u,  3493733942u, 1853202407u, 212670872u,  2867106633u, 1226575098u,
      3881010859u, 2240479324u, 599947789u,  3254383550u},
     1018,
     509},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ColoursChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ColoursChange colours_changes[] = {
    {colours_texture, 1086, 0xbb}, {colours_texture, 1087, 0x06}, {colours_texture, 1088, 0x3e},
    {colours_texture, 1089, 0x02}, {colours_texture, 1090, 0xa2}, {colours_texture, 1091, 0x1d},
    {colours_texture, 1092, 0x25}, {colours_texture, 1093, 0x28}, {colours_texture, 1094, 0xa9},
    {colours_texture, 1095, 0x33}, {colours_texture, 1096, 0x1c}, {colours_texture, 1097, 0x4e},
    {colours_texture, 1098, 0x90}, {colours_texture, 1099, 0x59}, {colours_texture, 1100, 0x13},
    {colours_texture, 1101, 0x64}, {colours_texture, 1102, 0x87}, {colours_texture, 1103, 0x7f},
    {colours_texture, 1104, 0x0a}, {colours_texture, 1105, 0x8a}, {colours_texture, 1106, 0x7e},
    {colours_texture, 1107, 0x95}, {colours_texture, 1108, 0xf1}, {colours_texture, 1109, 0xa0},
    {colours_texture, 1110, 0x75}, {colours_texture, 1111, 0xbb}, {colours_texture, 1112, 0xe8},
    {colours_texture, 1113, 0xc6}, {colours_texture, 1114, 0x6c}, {colours_texture, 1115, 0xd1},
    {colours_texture, 1116, 0xdf}, {colours_texture, 1117, 0xec}, {colours_texture, 1118, 0x52},
    {colours_texture, 1119, 0xf7}, {colours_texture, 1120, 0xd6}, {colours_texture, 1121, 0x03},
    {colours_texture, 1122, 0x49}, {colours_texture, 1123, 0x1e}, {colours_texture, 1124, 0xcd},
    {colours_texture, 1125, 0x29}, {colours_texture, 1126, 0x30}, {colours_texture, 1127, 0x34},
    {colours_texture, 1128, 0xb4}, {colours_texture, 1129, 0x4f}, {colours_texture, 1130, 0x37},
    {colours_texture, 1131, 0x5a}, {colours_texture, 1132, 0xab}, {colours_texture, 1133, 0x65},
    {colours_texture, 1134, 0x2e}, {colours_texture, 1135, 0x70}, {colours_texture, 1136, 0x92},
    {colours_texture, 1137, 0x8b}, {colours_texture, 1138, 0x15}, {colours_texture, 1139, 0x96},
    {colours_texture, 1140, 0x99}, {colours_texture, 1141, 0xa1}, {colours_texture, 1142, 0x0c},
    {colours_texture, 1143, 0xbc}, {colours_texture, 1144, 0x80}, {colours_texture, 1145, 0xc7},
    {colours_texture, 1146, 0xf3}, {colours_texture, 1147, 0xd2}, {colours_texture, 1148, 0x76},
    {colours_texture, 1149, 0xed}, {colours_texture, 1150, 0xfa}, {colours_texture, 1151, 0xf8},
    {colours_texture, 1152, 0x6d}, {colours_texture, 1153, 0x04}, {colours_texture, 1154, 0xe1},
    {colours_texture, 1155, 0x1f}, {colours_texture, 1156, 0x54}, {colours_texture, 1157, 0x2a},
    {colours_texture, 1158, 0xd8}, {colours_texture, 1159, 0x35}, {colours_texture, 1160, 0x5b},
    {colours_texture, 1161, 0x40}, {colours_texture, 1162, 0xcf}, {colours_texture, 1163, 0x5b},
    {colours_texture, 1164, 0x42}, {colours_texture, 1165, 0x66}, {colours_texture, 1166, 0xc6},
    {colours_texture, 1167, 0x71}, {colours_texture, 1168, 0x39}, {colours_texture, 1169, 0x8c},
    {colours_texture, 1170, 0xbd}, {colours_texture, 1171, 0x97}, {colours_texture, 1172, 0x20},
    {colours_texture, 1173, 0xa2}, {colours_texture, 1174, 0xa4}, {colours_texture, 1175, 0xbd},
    {colours_texture, 1176, 0x27}, {colours_texture, 1177, 0xc8}, {colours_texture, 1178, 0x9a},
    {colours_texture, 1179, 0xd3}, {colours_texture, 1180, 0x1e}, {colours_texture, 1181, 0xee},
    {colours_texture, 1182, 0x81}, {colours_texture, 1183, 0xf9}, {colours_texture, 1184, 0x05},
    {colours_texture, 1185, 0x05}, {colours_texture, 1186, 0x88}, {colours_texture, 1187, 0x10},
    {colours_texture, 1188, 0xfc}, {colours_texture, 1189, 0x2b}, {colours_texture, 1190, 0x7f},
    {colours_texture, 1191, 0x36}, {colours_texture, 1192, 0xe3}, {colours_texture, 1193, 0x41},
    {colours_texture, 1194, 0x66}, {colours_texture, 1195, 0x5c}, {colours_texture, 1196, 0xea},
    {colours_texture, 1197, 0x67}, {colours_texture, 1198, 0x5d}, {colours_texture, 1199, 0x72},
    {colours_texture, 1200, 0xd1}, {colours_texture, 1201, 0x8d}, {colours_texture, 1202, 0x44},
    {colours_texture, 1203, 0x98}, {colours_texture, 1204, 0xc8}, {colours_texture, 1205, 0xa3},
    {colours_texture, 1206, 0x4b}, {colours_texture, 1207, 0xbe}, {colours_texture, 1208, 0xbe},
    {colours_texture, 1209, 0xc9}, {colours_texture, 1210, 0x32}, {colours_texture, 1211, 0xd4},
    {colours_texture, 1213, 0xef}, {colours_texture, 1214, 0x29}, {colours_texture, 1215, 0xfa},
    {colours_texture, 1216, 0xac}, {colours_texture, 1217, 0x06}, {colours_texture, 1218, 0x10},
    {colours_texture, 1219, 0x11}, {colours_texture, 1220, 0x93}, {colours_texture, 1221, 0x2c},
    {colours_texture, 1222, 0x07}, {colours_texture, 1223, 0x37}, {colours_texture, 1224, 0x8a},
    {colours_texture, 1225, 0x42}, {colours_texture, 1226, 0x0e}, {colours_texture, 1227, 0x5d},
    {colours_texture, 1228, 0x71}, {colours_texture, 1229, 0x68}, {colours_texture, 1230, 0xf5},
    {colours_texture, 1231, 0x73}, {colours_texture, 1232, 0x68}, {colours_texture, 1233, 0x8e},
    {colours_texture, 1234, 0xec}, {colours_texture, 1235, 0x99}, {colours_texture, 1236, 0x6f},
    {colours_texture, 1237, 0xa4}, {colours_texture, 1238, 0xd2}, {colours_texture, 1239, 0xbf},
    {colours_texture, 1240, 0x56}, {colours_texture, 1241, 0xca}, {colours_texture, 1242, 0xd9},
    {colours_texture, 1243, 0xd5}, {colours_texture, 1244, 0x4d}, {colours_texture, 1245, 0xe0},
    {colours_texture, 1246, 0xc0}, {colours_texture, 1247, 0xfb}, {colours_texture, 1248, 0x34},
    {colours_texture, 1249, 0x07}, {colours_texture, 1250, 0xb7}, {colours_texture, 1251, 0x12},
    {colours_texture, 1252, 0x3b}, {colours_texture, 1253, 0x2d}, {colours_texture, 1254, 0xae},
    {colours_texture, 1255, 0x38}, {colours_texture, 1256, 0x22}, {colours_texture, 1257, 0x43},
    {colours_texture, 1258, 0x95}, {colours_texture, 1259, 0x5e}, {colours_texture, 1260, 0x19},
    {colours_texture, 1261, 0x69}, {colours_texture, 1262, 0x9c}, {colours_texture, 1263, 0x74},
    {colours_texture, 1264, 0x00}, {colours_texture, 1265, 0x8f}, {colours_texture, 1266, 0x83},
    {colours_texture, 1267, 0x9a}, {colours_texture, 1268, 0xf6}, {colours_texture, 1270, 0x7a},
    {colours_texture, 1271, 0xb0}, {colours_texture, 1272, 0xfd}, {colours_texture, 1273, 0xcb},
    {colours_texture, 1274, 0x61}, {colours_texture, 1275, 0xd6}, {colours_texture, 1276, 0xe4},
    {colours_texture, 1277, 0xe1}, {colours_texture, 1278, 0x58}, {colours_texture, 1279, 0xfc},
    {colours_texture, 1280, 0xdb}, {colours_texture, 1281, 0x08}, {colours_texture, 1282, 0x5f},
    {colours_texture, 1283, 0x13}, {colours_texture, 1284, 0xc2}, {colours_texture, 1285, 0x2e},
    {colours_texture, 1286, 0x46}, {colours_texture, 1287, 0x39}, {colours_texture, 1288, 0xb9},
    {colours_texture, 1289, 0x44}, {colours_texture, 1290, 0x3d}, {colours_texture, 1291, 0x5f},
    {colours_texture, 1292, 0xb0}, {colours_texture, 1293, 0x6a}, {colours_texture, 1294, 0x24},
    {colours_texture, 1295, 0x75}, {colours_texture, 1296, 0xa7}, {colours_texture, 1297, 0x80},
    {colours_texture, 1298, 0x1b}, {colours_texture, 1299, 0x9b}, {colours_texture, 1300, 0x9e},
    {colours_texture, 1301, 0xa6}, {colours_texture, 1302, 0x11}, {colours_texture, 1303, 0xb1},
    {colours_texture, 1304, 0x85}, {colours_texture, 1305, 0xcc}, {colours_texture, 1306, 0x08},
    {colours_texture, 1307, 0xd7}, {colours_texture, 1308, 0x8c}, {colours_texture, 1309, 0xe2},
    {colours_texture, 1310, 0xff}, {colours_texture, 1311, 0xfd}, {colours_texture, 1312, 0x73},
    {colours_texture, 1313, 0x09}, {colours_texture, 1314, 0xe6}, {colours_texture, 1315, 0x14},
    {colours_texture, 1316, 0x6a}, {colours_texture, 1317, 0x2f}, {colours_texture, 1318, 0xed},
    {colours_texture, 1319, 0x3a}, {colours_texture, 1320, 0x51}, {colours_texture, 1321, 0x45},
    {colours_texture, 1322, 0xd4}, {colours_texture, 1323, 0x50}, {colours_texture, 1324, 0x48},
    {colours_texture, 1325, 0x6b}, {colours_texture, 1326, 0xcb}, {colours_texture, 1327, 0x76},
    {colours_texture, 1328, 0x4f}, {colours_texture, 1329, 0x81}, {colours_texture, 1330, 0xb2},
    {colours_texture, 1331, 0x9c}, {colours_texture, 1332, 0x35}, {colours_texture, 1333, 0xa7},
    {colours_texture, 1334, 0xa9}, {colours_texture, 1335, 0xb2}, {colours_texture, 1336, 0x2c},
    {colours_texture, 1337, 0xcd}, {colours_texture, 1338, 0xa0}, {colours_texture, 1339, 0xd8},
    {colours_texture, 1340, 0x13}, {colours_texture, 1341, 0xe3}, {colours_texture, 1342, 0x97},
    {colours_texture, 1343, 0xfe}, {colours_texture, 1344, 0x0a}, {colours_texture, 1345, 0x0a},
    {colours_texture, 1346, 0x8e}, {colours_texture, 1347, 0x15}, {colours_texture, 1348, 0x01},
    {colours_texture, 1349, 0x20}, {colours_texture, 1350, 0x75}, {colours_texture, 1351, 0x3b},
    {colours_texture, 1352, 0xf8}, {colours_texture, 1353, 0x46}, {colours_texture, 1354, 0x6c},
    {colours_texture, 1355, 0x51}, {colours_texture, 1356, 0xef}, {colours_texture, 1357, 0x6c},
    {colours_texture, 1358, 0x63}, {colours_texture, 1359, 0x77}, {colours_texture, 1360, 0xd6},
    {colours_texture, 1361, 0x82}, {colours_texture, 1362, 0x59}, {colours_texture, 1363, 0x9d},
    {colours_texture, 1364, 0xcd}, {colours_texture, 1365, 0xa8}, {colours_texture, 1366, 0x40},
    {colours_texture, 1367, 0xb3}, {colours_texture, 1368, 0xc4}, {colours_texture, 1369, 0xce},
    {colours_texture, 1370, 0x37}, {colours_texture, 1371, 0xd9}, {colours_texture, 1372, 0xbb},
    {colours_texture, 1373, 0xe4}, {colours_texture, 1374, 0x2e}, {colours_texture, 1375, 0xff},
    {colours_texture, 1376, 0xa2}, {colours_texture, 1377, 0x0b}, {colours_texture, 1378, 0x25},
    {colours_texture, 1379, 0x16}, {colours_texture, 1380, 0x99}, {colours_texture, 1381, 0x21},
    {colours_texture, 1382, 0x1c}, {colours_texture, 1383, 0x3c}, {colours_texture, 1384, 0x90},
    {colours_texture, 1385, 0x47}, {colours_texture, 1386, 0x03}, {colours_texture, 1387, 0x52},
    {colours_texture, 1388, 0x87}, {colours_texture, 1389, 0x6d}, {colours_texture, 1390, 0xfa},
    {colours_texture, 1391, 0x78}, {colours_texture, 1392, 0x7d}, {colours_texture, 1393, 0x83},
    {colours_texture, 1394, 0xf1}, {colours_texture, 1395, 0x9e}, {colours_texture, 1396, 0x64},
    {colours_texture, 1397, 0xa9}, {colours_texture, 1398, 0xe8}, {colours_texture, 1399, 0xb4},
    {colours_texture, 1400, 0x5b}, {colours_texture, 1401, 0xcf}, {colours_texture, 1402, 0xdf},
    {colours_texture, 1403, 0xda}, {colours_texture, 1404, 0x52}, {colours_texture, 1405, 0xe5},
    {colours_texture, 1406, 0xc6}, {colours_texture, 1407, 0xf0}, {colours_texture, 1408, 0x49},
    {colours_texture, 1409, 0x0c}, {colours_texture, 1410, 0xbd}, {colours_texture, 1411, 0x17},
    {colours_texture, 1412, 0x30}, {colours_texture, 1413, 0x22}, {colours_texture, 1414, 0xb4},
    {colours_texture, 1415, 0x3d}, {colours_texture, 1416, 0x27}, {colours_texture, 1417, 0x48},
    {colours_texture, 1418, 0xab}, {colours_texture, 1419, 0x53}, {colours_texture, 1420, 0x1e},
    {colours_texture, 1421, 0x6e}, {colours_texture, 1422, 0x91}, {colours_texture, 1423, 0x79},
    {colours_texture, 1424, 0x15}, {colours_texture, 1425, 0x84}, {colours_texture, 1426, 0x88},
    {colours_texture, 1427, 0x9f}, {colours_texture, 1428, 0x0c}, {colours_texture, 1429, 0xaa},
    {colours_texture, 1430, 0x7f}, {colours_texture, 1431, 0xb5}, {colours_texture, 1432, 0xf3},
    {colours_texture, 1433, 0xc0}, {colours_texture, 1434, 0x76}, {colours_texture, 1435, 0xdb},
    {colours_texture, 1436, 0xea}, {colours_texture, 1437, 0xe6}, {colours_texture, 1438, 0x6d},
    {colours_texture, 1439, 0xf1}, {colours_texture, 1440, 0xd1}, {colours_texture, 1441, 0x0d},
    {colours_texture, 1442, 0x54}, {colours_texture, 1443, 0x18}, {colours_texture, 1444, 0xd8},
    {colours_texture, 1445, 0x23}, {colours_texture, 1446, 0x4b}, {colours_texture, 1447, 0x3e},
    {colours_texture, 1448, 0xcf}, {colours_texture, 1449, 0x49}, {colours_texture, 1450, 0x42},
    {colours_texture, 1451, 0x54}, {colours_texture, 1452, 0xb5}, {colours_texture, 1453, 0x6f},
    {colours_texture, 1454, 0x39}, {colours_texture, 1455, 0x7a}, {colours_texture, 1456, 0xac},
    {colours_texture, 1457, 0x85}, {colours_texture, 1458, 0x20}, {colours_texture, 1459, 0x90},
    {colours_texture, 1460, 0xa3}, {colours_texture, 1461, 0xab}, {colours_texture, 1462, 0x17},
    {colours_texture, 1463, 0xb6}, {colours_texture, 1464, 0x9a}, {colours_texture, 1465, 0xc1},
    {colours_texture, 1466, 0x0e}, {colours_texture, 1467, 0xdc}, {colours_texture, 1468, 0x81},
    {colours_texture, 1469, 0xe7}, {colours_texture, 1470, 0x05}, {colours_texture, 1471, 0xf2},
    {colours_texture, 1472, 0x78}, {colours_texture, 1473, 0x0e}, {colours_texture, 1474, 0xfc},
    {colours_texture, 1475, 0x19}, {colours_texture, 1476, 0x6f}, {colours_texture, 1477, 0x24},
    {colours_texture, 1478, 0xe3}, {colours_texture, 1479, 0x3f}, {colours_texture, 1480, 0x66},
    {colours_texture, 1481, 0x4a}, {colours_texture, 1482, 0xd9}, {colours_texture, 1483, 0x55},
    {colours_texture, 1484, 0x5d}, {colours_texture, 1485, 0x60}, {colours_texture, 1486, 0xc0},
    {colours_texture, 1487, 0x7b}, {colours_texture, 1488, 0x44}, {colours_texture, 1489, 0x86},
    {colours_texture, 1490, 0xc7}, {colours_texture, 1491, 0x91}, {colours_texture, 1492, 0x3b},
    {colours_texture, 1493, 0xac}, {colours_texture, 1494, 0xbe}, {colours_texture, 1495, 0xb7},
    {colours_texture, 1496, 0x22}, {colours_texture, 1497, 0xc2}, {colours_texture, 1499, 0xdd},
    {colours_texture, 1500, 0x29}, {colours_texture, 1501, 0xe8}, {colours_texture, 1502, 0x9c},
    {colours_texture, 1503, 0xf3}, {colours_texture, 1504, 0x10}, {colours_texture, 1505, 0x0f},
    {colours_texture, 1506, 0x83}, {colours_texture, 1507, 0x1a}, {colours_texture, 1508, 0x07},
    {colours_texture, 1509, 0x25}, {colours_texture, 1510, 0x8a}, {colours_texture, 1511, 0x30},
    {colours_texture, 1512, 0xfd}, {colours_texture, 1513, 0x4b}, {colours_texture, 1514, 0x71},
    {colours_texture, 1515, 0x56}, {colours_texture, 1516, 0xf4}, {colours_texture, 1517, 0x61},
    {colours_texture, 1518, 0x68}, {colours_texture, 1519, 0x7c}, {colours_texture, 1520, 0xeb},
    {colours_texture, 1521, 0x87}, {colours_texture, 1522, 0x5f}, {colours_texture, 1523, 0x92},
    {colours_texture, 1524, 0xd2}, {colours_texture, 1525, 0xad}, {colours_texture, 1526, 0x56},
    {colours_texture, 1527, 0xb8}, {colours_texture, 1528, 0xc9}, {colours_texture, 1529, 0xc3},
    {colours_texture, 1530, 0x4d}, {colours_texture, 1531, 0xde}, {colours_texture, 1532, 0xb0},
    {colours_texture, 1533, 0xe9}, {colours_texture, 1534, 0x34}, {colours_texture, 1535, 0xf4},
    {colours_texture, 1536, 0xb7}, {colours_texture, 1537, 0x00}, {colours_texture, 1538, 0x2b},
    {colours_texture, 1539, 0x1b}, {colours_texture, 1540, 0xae}, {colours_texture, 1541, 0x26},
    {colours_texture, 1542, 0x12}, {colours_texture, 1543, 0x31}, {colours_texture, 1544, 0x95},
    {colours_texture, 1545, 0x4c}, {colours_texture, 1546, 0x18}, {colours_texture, 1547, 0x57},
    {colours_texture, 1548, 0x8c}, {colours_texture, 1549, 0x62}, {colours_texture, 1550, 0x0f},
    {colours_texture, 1551, 0x7d}, {colours_texture, 1552, 0x73}, {colours_texture, 1553, 0x88},
    {colours_texture, 1554, 0xf6}, {colours_texture, 1555, 0x93}, {colours_texture, 1556, 0x7a},
    {colours_texture, 1557, 0xae}, {colours_texture, 1558, 0xed}, {colours_texture, 1559, 0xb9},
    {colours_texture, 1560, 0x61}, {colours_texture, 1561, 0xc4}, {colours_texture, 1562, 0xd4},
    {colours_texture, 1563, 0xdf}, {colours_texture, 1564, 0x58}, {colours_texture, 1565, 0xea},
    {colours_texture, 1566, 0xdb}, {colours_texture, 1567, 0xf5}, {colours_texture, 1568, 0x4f},
    {colours_texture, 1569, 0x01}, {colours_texture, 1570, 0xc2}, {colours_texture, 1571, 0x1c},
    {colours_texture, 1572, 0x36}, {colours_texture, 1573, 0x27}, {colours_texture, 1574, 0xb9},
    {colours_texture, 1575, 0x32}, {colours_texture, 1576, 0x3c}, {colours_texture, 1577, 0x4d},
    {colours_texture, 1578, 0xa0}, {colours_texture, 1579, 0x58}, {colours_texture, 1580, 0x23},
    {colours_texture, 1581, 0x63}, {colours_texture, 1582, 0x97}, {colours_texture, 1583, 0x7e},
    {colours_texture, 1584, 0x1a}, {colours_texture, 1585, 0x89}, {colours_texture, 1586, 0x9e},
    {colours_texture, 1587, 0x94}, {colours_texture, 1588, 0x01}, {colours_texture, 1589, 0xaf},
    {colours_texture, 1590, 0x85}, {colours_texture, 1591, 0xba}, {colours_texture, 1592, 0x08},
    {colours_texture, 1593, 0xc5}, {colours_texture, 1594, 0x7c}, {colours_texture, 1595, 0xd0},
    {colours_texture, 1596, 0xff}, {colours_texture, 1597, 0xeb}, {colours_texture, 1086, 0xbb},
    {colours_texture, 1087, 0x06}, {colours_texture, 1088, 0x3e}, {colours_texture, 1089, 0xa2},
    {colours_texture, 1090, 0xa2}, {colours_texture, 1091, 0x5d}, {colours_texture, 1092, 0x25},
    {colours_texture, 1093, 0x08}, {colours_texture, 1094, 0xa9}, {colours_texture, 1095, 0xa3},
    {colours_texture, 1096, 0x1c}, {colours_texture, 1097, 0x5e}, {colours_texture, 1098, 0x90},
    {colours_texture, 1099, 0x09}, {colours_texture, 1100, 0x13}, {colours_texture, 1101, 0xa4},
    {colours_texture, 1102, 0x87}, {colours_texture, 1103, 0x5f}, {colours_texture, 1104, 0x0a},
    {colours_texture, 1105, 0x0a}, {colours_texture, 1106, 0x7e}, {colours_texture, 1108, 0xf1},
    {colours_texture, 1109, 0x50}, {colours_texture, 1110, 0x75}, {colours_texture, 1111, 0x0b},
    {colours_texture, 1112, 0xe8}, {colours_texture, 1113, 0xa6}, {colours_texture, 1114, 0x6c},
    {colours_texture, 1115, 0x51}, {colours_texture, 1116, 0xdf}, {colours_texture, 1117, 0x0c},
    {colours_texture, 1118, 0x52}, {colours_texture, 1119, 0xb7}, {colours_texture, 1120, 0xd6},
    {colours_texture, 1121, 0x53}, {colours_texture, 1122, 0x49}, {colours_texture, 1123, 0x0e},
    {colours_texture, 1124, 0xcd}, {colours_texture, 1125, 0xb9}, {colours_texture, 1126, 0x30},
    {colours_texture, 1127, 0x54}, {colours_texture, 1128, 0xb4}, {colours_texture, 1129, 0x0f},
    {colours_texture, 1130, 0x37}, {colours_texture, 1131, 0xba}, {colours_texture, 1132, 0xab},
    {colours_texture, 1133, 0x55}, {colours_texture, 1134, 0x2e}, {colours_texture, 1135, 0x00},
    {colours_texture, 1136, 0x92}, {colours_texture, 1137, 0xbb}, {colours_texture, 1138, 0x15},
    {colours_texture, 1139, 0x56}, {colours_texture, 1140, 0x99}, {colours_texture, 1141, 0x01},
    {colours_texture, 1142, 0x0c}, {colours_texture, 1143, 0xbc}, {colours_texture, 1144, 0x80},
    {colours_texture, 1145, 0x57}, {colours_texture, 1146, 0xf3}, {colours_texture, 1147, 0x02},
    {colours_texture, 1148, 0x76}, {colours_texture, 1149, 0xbd}, {colours_texture, 1150, 0xfa},
    {colours_texture, 1151, 0x68}, {colours_texture, 1152, 0x6d}, {colours_texture, 1153, 0x04},
    {colours_texture, 1154, 0xe1}, {colours_texture, 1155, 0xbf}, {colours_texture, 1156, 0x54},
    {colours_texture, 1157, 0x6a}, {colours_texture, 1158, 0xd8}, {colours_texture, 1159, 0x05},
    {colours_texture, 1160, 0x5b}, {colours_texture, 1161, 0xb0}, {colours_texture, 1162, 0xcf},
    {colours_texture, 1163, 0x6b}, {colours_texture, 1164, 0x42}, {colours_texture, 1165, 0x06},
    {colours_texture, 1166, 0xc6}, {colours_texture, 1167, 0xb1}, {colours_texture, 1168, 0x39},
    {colours_texture, 1169, 0x6c}, {colours_texture, 1170, 0xbd}, {colours_texture, 1171, 0x07},
    {colours_texture, 1172, 0x20}, {colours_texture, 1173, 0xb2}, {colours_texture, 1174, 0xa4},
    {colours_texture, 1175, 0x6d}, {colours_texture, 1176, 0x27}, {colours_texture, 1177, 0x08},
    {colours_texture, 1178, 0x9a}, {colours_texture, 1179, 0xb3}, {colours_texture, 1180, 0x1e},
    {colours_texture, 1181, 0x6e}, {colours_texture, 1182, 0x81}, {colours_texture, 1183, 0x19},
    {colours_texture, 1184, 0x05}, {colours_texture, 1185, 0xb5}, {colours_texture, 1186, 0x88},
    {colours_texture, 1187, 0x60}, {colours_texture, 1188, 0xfc}, {colours_texture, 1189, 0x1b},
    {colours_texture, 1190, 0x7f}, {colours_texture, 1191, 0xb6}, {colours_texture, 1192, 0xe3},
    {colours_texture, 1193, 0x61}, {colours_texture, 1194, 0x66}, {colours_texture, 1195, 0x1c},
    {colours_texture, 1196, 0xea}, {colours_texture, 1197, 0xb7}, {colours_texture, 1198, 0x5d},
    {colours_texture, 1199, 0x62}, {colours_texture, 1200, 0xd1}, {colours_texture, 1201, 0x1d},
    {colours_texture, 1202, 0x44}, {colours_texture, 1203, 0xb8}, {colours_texture, 1204, 0xc8},
    {colours_texture, 1205, 0x63}, {colours_texture, 1206, 0x4b}, {colours_texture, 1207, 0x1e},
    {colours_texture, 1208, 0xbe}, {colours_texture, 1209, 0xb9}, {colours_texture, 1210, 0x32},
    {colours_texture, 1211, 0x64}, {colours_texture, 1213, 0x1f}, {colours_texture, 1214, 0x29},
    {colours_texture, 1215, 0xca}, {colours_texture, 1216, 0xac}, {colours_texture, 1217, 0x66},
    {colours_texture, 1218, 0x10}, {colours_texture, 1219, 0x11}, {colours_texture, 1220, 0x93},
    {colours_texture, 1221, 0xcc}, {colours_texture, 1222, 0x07}, {colours_texture, 1223, 0x67},
    {colours_texture, 1224, 0x8a}, {colours_texture, 1225, 0x12}, {colours_texture, 1226, 0x0e},
    {colours_texture, 1227, 0xcd}, {colours_texture, 1228, 0x71}, {colours_texture, 1229, 0x68},
    {colours_texture, 1230, 0xf5}, {colours_texture, 1231, 0x13}, {colours_texture, 1232, 0x68},
    {colours_texture, 1233, 0xce}, {colours_texture, 1234, 0xec}, {colours_texture, 1235, 0x69},
    {colours_texture, 1236, 0x6f}, {colours_texture, 1237, 0x14}, {colours_texture, 1238, 0xd2},
    {colours_texture, 1239, 0xcf}, {colours_texture, 1240, 0x56}, {colours_texture, 1241, 0x6a},
    {colours_texture, 1242, 0xd9}, {colours_texture, 1243, 0x15}, {colours_texture, 1244, 0x4d},
    {colours_texture, 1245, 0xc0}, {colours_texture, 1246, 0xc0}, {colours_texture, 1247, 0x7b},
    {colours_texture, 1248, 0x34}, {colours_texture, 1249, 0x17}, {colours_texture, 1250, 0xb7},
    {colours_texture, 1251, 0xc2}, {colours_texture, 1252, 0x3b}, {colours_texture, 1253, 0x7d},
    {colours_texture, 1254, 0xae}, {colours_texture, 1255, 0x18}, {colours_texture, 1256, 0x22},
    {colours_texture, 1257, 0xc3}, {colours_texture, 1258, 0x95}, {colours_texture, 1259, 0x7e},
    {colours_texture, 1260, 0x19}, {colours_texture, 1261, 0x19}, {colours_texture, 1262, 0x9c},
    {colours_texture, 1263, 0xc4}, {colours_texture, 1264, 0x00}, {colours_texture, 1265, 0x7f},
    {colours_texture, 1266, 0x83}, {colours_texture, 1267, 0x1a}, {colours_texture, 1268, 0xf6},
    {colours_texture, 1269, 0xc5}, {colours_texture, 1270, 0x7a}, {colours_texture, 1271, 0x70},
    {colours_texture, 1272, 0xfd}, {colours_texture, 1273, 0x1b}, {colours_texture, 1274, 0x61},
    {colours_texture, 1275, 0xc6}, {colours_texture, 1276, 0xe4}, {colours_texture, 1277, 0x71},
    {colours_texture, 1278, 0x58}, {colours_texture, 1279, 0x2c}, {colours_texture, 1280, 0xdb},
    {colours_texture, 1281, 0xc8}, {colours_texture, 1282, 0x5f}, {colours_texture, 1283, 0x73},
    {colours_texture, 1284, 0xc2}, {colours_texture, 1285, 0x2e}, {colours_texture, 1286, 0x46},
    {colours_texture, 1287, 0xc9}, {colours_texture, 1288, 0xb9}, {colours_texture, 1289, 0x74},
    {colours_texture, 1290, 0x3d}, {colours_texture, 1291, 0x2f}, {colours_texture, 1292, 0xb0},
    {colours_texture, 1293, 0xca}, {colours_texture, 1294, 0x24}, {colours_texture, 1295, 0x75},
    {colours_texture, 1296, 0xa7}, {colours_texture, 1297, 0x20}, {colours_texture, 1298, 0x1b},
    {colours_texture, 1299, 0xcb}, {colours_texture, 1300, 0x9e}, {colours_texture, 1301, 0x76},
    {colours_texture, 1302, 0x11}, {colours_texture, 1303, 0x21}, {colours_texture, 1304, 0x85},
    {colours_texture, 1305, 0xcc}, {colours_texture, 1306, 0x08}, {colours_texture, 1307, 0x77},
    {colours_texture, 1308, 0x8c}, {colours_texture, 1309, 0x22}, {colours_texture, 1310, 0xff},
    {colours_texture, 1311, 0xdd}, {colours_texture, 1312, 0x73}, {colours_texture, 1313, 0x79},
    {colours_texture, 1314, 0xe6}, {colours_texture, 1315, 0x24}, {colours_texture, 1316, 0x6a},
    {colours_texture, 1317, 0xdf}, {colours_texture, 1318, 0xed}, {colours_texture, 1319, 0x7a},
    {colours_texture, 1320, 0x51}, {colours_texture, 1321, 0x25}, {colours_texture, 1322, 0xd4},
    {colours_texture, 1323, 0xd0}, {colours_texture, 1324, 0x48}, {colours_texture, 1325, 0x7b},
    {colours_texture, 1326, 0xcb}, {colours_texture, 1327, 0x26}, {colours_texture, 1328, 0x4f},
    {colours_texture, 1329, 0xd1}, {colours_texture, 1330, 0xb2}, {colours_texture, 1331, 0x7c},
    {colours_texture, 1332, 0x35}, {colours_texture, 1333, 0x27}, {colours_texture, 1334, 0xa9},
    {colours_texture, 1335, 0xd2}, {colours_texture, 1336, 0x2c}, {colours_texture, 1337, 0x7d},
    {colours_texture, 1338, 0xa0}, {colours_texture, 1339, 0x28}, {colours_texture, 1340, 0x13},
    {colours_texture, 1341, 0xd3}, {colours_texture, 1342, 0x97}, {colours_texture, 1343, 0x8e},
    {colours_texture, 1344, 0x0a}, {colours_texture, 1345, 0x2a}, {colours_texture, 1346, 0x8e},
    {colours_texture, 1347, 0xd5}, {colours_texture, 1348, 0x01}, {colours_texture, 1349, 0x80},
    {colours_texture, 1350, 0x75}, {colours_texture, 1351, 0x2b}, {colours_texture, 1352, 0xf8},
    {colours_texture, 1353, 0xd6}, {colours_texture, 1354, 0x6c}, {colours_texture, 1355, 0x81},
    {colours_texture, 1356, 0xef}, {colours_texture, 1357, 0x2c}, {colours_texture, 1358, 0x63},
    {colours_texture, 1359, 0xd7}, {colours_texture, 1360, 0xd6}, {colours_texture, 1361, 0x82},
    {colours_texture, 1362, 0x59}, {colours_texture, 1363, 0x2d}, {colours_texture, 1364, 0xcd},
    {colours_texture, 1365, 0xd8}, {colours_texture, 1366, 0x40}, {colours_texture, 1367, 0x83},
    {colours_texture, 1368, 0xc4}, {colours_texture, 1369, 0x2e}, {colours_texture, 1370, 0x37},
    {colours_texture, 1371, 0xd9}, {colours_texture, 1372, 0xbb}, {colours_texture, 1373, 0x84},
    {colours_texture, 1374, 0x2e}, {colours_texture, 1375, 0x3f}, {colours_texture, 1376, 0xa2},
    {colours_texture, 1377, 0xdb}, {colours_texture, 1378, 0x25}, {colours_texture, 1379, 0x86},
    {colours_texture, 1380, 0x99}, {colours_texture, 1381, 0x31}, {colours_texture, 1382, 0x1c},
    {colours_texture, 1383, 0xdc}, {colours_texture, 1384, 0x90}, {colours_texture, 1385, 0x87},
    {colours_texture, 1386, 0x03}, {colours_texture, 1387, 0x32}, {colours_texture, 1388, 0x87},
    {colours_texture, 1389, 0xdd}, {colours_texture, 1390, 0xfa}, {colours_texture, 1391, 0x88},
    {colours_texture, 1392, 0x7d}, {colours_texture, 1393, 0x33}, {colours_texture, 1394, 0xf1},
    {colours_texture, 1395, 0xde}, {colours_texture, 1396, 0x64}, {colours_texture, 1397, 0x89},
    {colours_texture, 1398, 0xe8}, {colours_texture, 1399, 0x34}, {colours_texture, 1400, 0x5b},
    {colours_texture, 1401, 0xdf}, {colours_texture, 1402, 0xdf}, {colours_texture, 1403, 0x8a},
    {colours_texture, 1404, 0x52}, {colours_texture, 1405, 0x35}, {colours_texture, 1406, 0xc6},
    {colours_texture, 1407, 0xe0}, {colours_texture, 1408, 0x49}, {colours_texture, 1409, 0x8c},
    {colours_texture, 1410, 0xbd}, {colours_texture, 1411, 0x37}, {colours_texture, 1412, 0x30},
    {colours_texture, 1413, 0xe2}, {colours_texture, 1414, 0xb4}, {colours_texture, 1415, 0x8d},
    {colours_texture, 1416, 0x27}, {colours_texture, 1417, 0x38}, {colours_texture, 1418, 0xab},
    {colours_texture, 1419, 0xe3}, {colours_texture, 1420, 0x1e}, {colours_texture, 1421, 0x8e},
    {colours_texture, 1422, 0x91}, {colours_texture, 1423, 0x39}, {colours_texture, 1424, 0x15},
    {colours_texture, 1425, 0xe4}, {colours_texture, 1426, 0x88}, {colours_texture, 1427, 0x8f},
    {colours_texture, 1428, 0x0c}, {colours_texture, 1429, 0x3a}, {colours_texture, 1430, 0x7f},
    {colours_texture, 1431, 0xe5}, {colours_texture, 1432, 0xf3}, {colours_texture, 1433, 0x80},
    {colours_texture, 1434, 0x76}, {colours_texture, 1435, 0x3b}, {colours_texture, 1436, 0xea},
    {colours_texture, 1437, 0xe6}, {colours_texture, 1438, 0x6d}, {colours_texture, 1439, 0x91},
    {colours_texture, 1440, 0xd1}, {colours_texture, 1441, 0x3d}, {colours_texture, 1442, 0x54},
    {colours_texture, 1443, 0xe8}, {colours_texture, 1444, 0xd8}, {colours_texture, 1445, 0x93},
    {colours_texture, 1446, 0x4b}, {colours_texture, 1447, 0x3e}, {colours_texture, 1448, 0xcf},
    {colours_texture, 1449, 0xe9}, {colours_texture, 1450, 0x42}, {colours_texture, 1451, 0x94},
    {colours_texture, 1452, 0xb5}, {colours_texture, 1453, 0x3f}, {colours_texture, 1454, 0x39},
    {colours_texture, 1455, 0xea}, {colours_texture, 1456, 0xac}, {colours_texture, 1457, 0x95},
    {colours_texture, 1458, 0x20}, {colours_texture, 1459, 0x30}, {colours_texture, 1460, 0xa3},
    {colours_texture, 1461, 0xeb}, {colours_texture, 1462, 0x17}, {colours_texture, 1463, 0x96},
    {colours_texture, 1464, 0x9a}, {colours_texture, 1465, 0x31}, {colours_texture, 1466, 0x0e},
    {colours_texture, 1467, 0xec}, {colours_texture, 1468, 0x81}, {colours_texture, 1469, 0x97},
    {colours_texture, 1470, 0x05}, {colours_texture, 1471, 0x42}, {colours_texture, 1472, 0x78},
    {colours_texture, 1473, 0xee}, {colours_texture, 1474, 0xfc}, {colours_texture, 1475, 0x99},
    {colours_texture, 1476, 0x6f}, {colours_texture, 1477, 0x44}, {colours_texture, 1478, 0xe3},
    {colours_texture, 1479, 0xef}, {colours_texture, 1480, 0x66}, {colours_texture, 1481, 0x9a},
    {colours_texture, 1482, 0xd9}, {colours_texture, 1483, 0x45}, {colours_texture, 1484, 0x5d},
    {colours_texture, 1485, 0xe0}, {colours_texture, 1486, 0xc0}, {colours_texture, 1487, 0x9b},
    {colours_texture, 1488, 0x44}, {colours_texture, 1489, 0x46}, {colours_texture, 1490, 0xc7},
    {colours_texture, 1491, 0xe1}, {colours_texture, 1492, 0x3b}, {colours_texture, 1493, 0x9c},
    {colours_texture, 1494, 0xbe}, {colours_texture, 1495, 0x47}, {colours_texture, 1496, 0x22},
    {colours_texture, 1497, 0xe2}, {colours_texture, 1499, 0x9d}, {colours_texture, 1500, 0x29},
    {colours_texture, 1501, 0x48}, {colours_texture, 1502, 0x9c}, {colours_texture, 1503, 0xf3},
    {colours_texture, 1504, 0x10}, {colours_texture, 1505, 0x9f}, {colours_texture, 1506, 0x83},
    {colours_texture, 1507, 0x4a}, {colours_texture, 1508, 0x07}, {colours_texture, 1509, 0xf5},
    {colours_texture, 1510, 0x8a}, {colours_texture, 1511, 0x90}, {colours_texture, 1512, 0xfd},
    {colours_texture, 1513, 0x4b}, {colours_texture, 1514, 0x71}, {colours_texture, 1515, 0xf6},
    {colours_texture, 1516, 0xf4}, {colours_texture, 1517, 0x91}, {colours_texture, 1518, 0x68},
    {colours_texture, 1519, 0x4c}, {colours_texture, 1520, 0xeb}, {colours_texture, 1521, 0xf7},
    {colours_texture, 1522, 0x5f}, {colours_texture, 1523, 0x92}, {colours_texture, 1524, 0xd2},
    {colours_texture, 1525, 0x4d}, {colours_texture, 1526, 0x56}, {colours_texture, 1527, 0xf8},
    {colours_texture, 1528, 0xc9}, {colours_texture, 1529, 0x93}, {colours_texture, 1530, 0x4d},
    {colours_texture, 1531, 0x4e}, {colours_texture, 1532, 0xb0}, {colours_texture, 1533, 0xf9},
    {colours_texture, 1534, 0x34}, {colours_texture, 1535, 0xa4}, {colours_texture, 1536, 0xb7},
    {colours_texture, 1537, 0x40}, {colours_texture, 1538, 0x2b}, {colours_texture, 1539, 0xfb},
    {colours_texture, 1540, 0xae}, {colours_texture, 1541, 0xa6}, {colours_texture, 1542, 0x12},
    {colours_texture, 1543, 0x41}, {colours_texture, 1544, 0x95}, {colours_texture, 1545, 0xfc},
    {colours_texture, 1546, 0x18}, {colours_texture, 1547, 0xa7}, {colours_texture, 1548, 0x8c},
    {colours_texture, 1549, 0x42}, {colours_texture, 1550, 0x0f}, {colours_texture, 1551, 0xfd},
    {colours_texture, 1552, 0x73}, {colours_texture, 1553, 0xa8}, {colours_texture, 1554, 0xf6},
    {colours_texture, 1555, 0x43}, {colours_texture, 1556, 0x7a}, {colours_texture, 1557, 0xfe},
    {colours_texture, 1558, 0xed}, {colours_texture, 1559, 0xa9}, {colours_texture, 1560, 0x61},
    {colours_texture, 1561, 0x44}, {colours_texture, 1562, 0xd4}, {colours_texture, 1563, 0xff},
    {colours_texture, 1564, 0x58}, {colours_texture, 1565, 0xaa}, {colours_texture, 1566, 0xdb},
    {colours_texture, 1567, 0x55}, {colours_texture, 1568, 0x4f}, {colours_texture, 1569, 0xf1},
    {colours_texture, 1570, 0xc2}, {colours_texture, 1571, 0xac}, {colours_texture, 1572, 0x36},
    {colours_texture, 1573, 0x57}, {colours_texture, 1574, 0xb9}, {colours_texture, 1575, 0xf2},
    {colours_texture, 1576, 0x3c}, {colours_texture, 1577, 0xad}, {colours_texture, 1578, 0xa0},
    {colours_texture, 1579, 0x58}, {colours_texture, 1580, 0x23}, {colours_texture, 1581, 0xf3},
    {colours_texture, 1582, 0x97}, {colours_texture, 1583, 0xae}, {colours_texture, 1584, 0x1a},
    {colours_texture, 1585, 0x59}, {colours_texture, 1586, 0x9e}, {colours_texture, 1587, 0xf4},
    {colours_texture, 1588, 0x01}, {colours_texture, 1589, 0xaf}, {colours_texture, 1590, 0x85},
    {colours_texture, 1591, 0x5a}, {colours_texture, 1592, 0x08}, {colours_texture, 1593, 0xf5},
    {colours_texture, 1594, 0x7c}, {colours_texture, 1595, 0xa0}, {colours_texture, 1596, 0xff},
    {colours_texture, 1597, 0x5b}, {colours_texture, 1086, 0xbb}, {colours_texture, 1087, 0x06},
    {colours_texture, 1088, 0x3e}, {colours_texture, 1089, 0xf2}, {colours_texture, 1090, 0xa2},
    {colours_texture, 1091, 0xfd}, {colours_texture, 1092, 0x25}, {colours_texture, 1093, 0xf8},
    {colours_texture, 1094, 0xa9}, {colours_texture, 1095, 0xf3}, {colours_texture, 1096, 0x1c},
    {colours_texture, 1097, 0xfe}, {colours_texture, 1098, 0x90}, {colours_texture, 1099, 0xf9},
    {colours_texture, 1100, 0x13}, {colours_texture, 1101, 0xf4}, {colours_texture, 1102, 0x87},
    {colours_texture, 1103, 0xff}, {colours_texture, 1104, 0x0a}, {colours_texture, 1105, 0xfa},
    {colours_texture, 1106, 0x7e}, {colours_texture, 1107, 0xf5}, {colours_texture, 1108, 0xf1},
    {colours_texture, 1109, 0xf0}, {colours_texture, 1110, 0x75}, {colours_texture, 1111, 0xfb},
    {colours_texture, 1112, 0xe8}, {colours_texture, 1113, 0xf6}, {colours_texture, 1114, 0x6c},
    {colours_texture, 1115, 0xf1}, {colours_texture, 1116, 0xdf}, {colours_texture, 1117, 0xfc},
    {colours_texture, 1118, 0x52}, {colours_texture, 1119, 0xf7}, {colours_texture, 1120, 0xd6},
    {colours_texture, 1121, 0xe3}, {colours_texture, 1122, 0x49}, {colours_texture, 1123, 0xee},
    {colours_texture, 1124, 0xcd}, {colours_texture, 1125, 0xe9}, {colours_texture, 1126, 0x30},
    {colours_texture, 1127, 0xe4}, {colours_texture, 1128, 0xb4}, {colours_texture, 1129, 0xef},
    {colours_texture, 1130, 0x37}, {colours_texture, 1131, 0xea}, {colours_texture, 1132, 0xab},
    {colours_texture, 1133, 0xe5}, {colours_texture, 1134, 0x2e}, {colours_texture, 1135, 0xe0},
    {colours_texture, 1136, 0x92}, {colours_texture, 1137, 0xeb}, {colours_texture, 1138, 0x15},
    {colours_texture, 1139, 0xe6}, {colours_texture, 1140, 0x99}, {colours_texture, 1141, 0xe1},
    {colours_texture, 1142, 0x0c}, {colours_texture, 1143, 0xec}, {colours_texture, 1144, 0x80},
    {colours_texture, 1145, 0xe7}, {colours_texture, 1146, 0xf3}, {colours_texture, 1147, 0xe2},
    {colours_texture, 1148, 0x76}, {colours_texture, 1149, 0xed}, {colours_texture, 1150, 0xfa},
    {colours_texture, 1151, 0xe8}, {colours_texture, 1152, 0x6d}, {colours_texture, 1153, 0xd4},
    {colours_texture, 1154, 0xe1}, {colours_texture, 1155, 0xdf}, {colours_texture, 1156, 0x54},
    {colours_texture, 1157, 0xda}, {colours_texture, 1158, 0xd8}, {colours_texture, 1159, 0xd5},
    {colours_texture, 1160, 0x5b}, {colours_texture, 1161, 0xd0}, {colours_texture, 1162, 0xcf},
    {colours_texture, 1163, 0xdb}, {colours_texture, 1164, 0x42}, {colours_texture, 1165, 0xd6},
    {colours_texture, 1166, 0xc6}, {colours_texture, 1167, 0xd1}, {colours_texture, 1168, 0x39},
    {colours_texture, 1169, 0xdc}, {colours_texture, 1170, 0xbd}, {colours_texture, 1171, 0xd7},
    {colours_texture, 1172, 0x20}, {colours_texture, 1173, 0xd2}, {colours_texture, 1174, 0xa4},
    {colours_texture, 1175, 0xdd}, {colours_texture, 1176, 0x27}, {colours_texture, 1177, 0xd8},
    {colours_texture, 1178, 0x9a}, {colours_texture, 1179, 0xd3}, {colours_texture, 1180, 0x1e},
    {colours_texture, 1181, 0xde}, {colours_texture, 1182, 0x81}, {colours_texture, 1183, 0xd9},
    {colours_texture, 1184, 0x05}, {colours_texture, 1185, 0xc5}, {colours_texture, 1186, 0x88},
    {colours_texture, 1187, 0xc0}, {colours_texture, 1188, 0xfc}, {colours_texture, 1189, 0xcb},
    {colours_texture, 1190, 0x7f}, {colours_texture, 1191, 0xc6}, {colours_texture, 1192, 0xe3},
    {colours_texture, 1193, 0xc1}, {colours_texture, 1194, 0x66}, {colours_texture, 1195, 0xcc},
    {colours_texture, 1196, 0xea}, {colours_texture, 1197, 0xc7}, {colours_texture, 1198, 0x5d},
    {colours_texture, 1199, 0xc2}, {colours_texture, 1200, 0xd1}, {colours_texture, 1201, 0xcd},
    {colours_texture, 1202, 0x44}, {colours_texture, 1203, 0xc8}, {colours_texture, 1204, 0xc8},
    {colours_texture, 1205, 0xc3}, {colours_texture, 1206, 0x4b}, {colours_texture, 1207, 0xce},
    {colours_texture, 1208, 0xbe}, {colours_texture, 1209, 0xc9}, {colours_texture, 1210, 0x32},
    {colours_texture, 1211, 0xc4}, {colours_texture, 1213, 0xcf}, {colours_texture, 1214, 0x29},
    {colours_texture, 1215, 0xca}, {colours_texture, 1216, 0xac}, {colours_texture, 1217, 0xb6},
    {colours_texture, 1218, 0x10}, {colours_texture, 1219, 0xb1}, {colours_texture, 1220, 0x93},
    {colours_texture, 1221, 0xbc}, {colours_texture, 1222, 0x07}, {colours_texture, 1223, 0xb7},
    {colours_texture, 1224, 0x8a}, {colours_texture, 1225, 0xb2}, {colours_texture, 1226, 0x0e},
    {colours_texture, 1227, 0xbd}, {colours_texture, 1228, 0x71}, {colours_texture, 1229, 0xb8},
    {colours_texture, 1230, 0xf5}, {colours_texture, 1231, 0xb3}, {colours_texture, 1232, 0x68},
    {colours_texture, 1233, 0xbe}, {colours_texture, 1234, 0xec}, {colours_texture, 1235, 0xb9},
    {colours_texture, 1236, 0x6f}, {colours_texture, 1237, 0xb4}, {colours_texture, 1238, 0xd2},
    {colours_texture, 1239, 0xbf}, {colours_texture, 1240, 0x56}, {colours_texture, 1241, 0xba},
    {colours_texture, 1242, 0xd9}, {colours_texture, 1243, 0xb5}, {colours_texture, 1244, 0x4d},
    {colours_texture, 1245, 0xb0}, {colours_texture, 1246, 0xc0}, {colours_texture, 1247, 0xbb},
    {colours_texture, 1248, 0x34}, {colours_texture, 1249, 0xa7}, {colours_texture, 1250, 0xb7},
    {colours_texture, 1251, 0xa2}, {colours_texture, 1252, 0x3b}, {colours_texture, 1253, 0xad},
    {colours_texture, 1254, 0xae}, {colours_texture, 1255, 0xa8}, {colours_texture, 1256, 0x22},
    {colours_texture, 1257, 0xa3}, {colours_texture, 1258, 0x95}, {colours_texture, 1259, 0xae},
    {colours_texture, 1260, 0x19}, {colours_texture, 1261, 0xa9}, {colours_texture, 1262, 0x9c},
    {colours_texture, 1263, 0xa4}, {colours_texture, 1264, 0x00}, {colours_texture, 1265, 0xaf},
    {colours_texture, 1266, 0x83}, {colours_texture, 1267, 0xaa}, {colours_texture, 1268, 0xf6},
    {colours_texture, 1270, 0x7a}, {colours_texture, 1271, 0xa0}, {colours_texture, 1272, 0xfd},
    {colours_texture, 1273, 0xab}, {colours_texture, 1274, 0x61}, {colours_texture, 1275, 0xa6},
    {colours_texture, 1276, 0xe4}, {colours_texture, 1277, 0xa1}, {colours_texture, 1278, 0x58},
    {colours_texture, 1279, 0xac}, {colours_texture, 1280, 0xdb}, {colours_texture, 1281, 0x98},
    {colours_texture, 1282, 0x5f}, {colours_texture, 1283, 0x93}, {colours_texture, 1284, 0xc2},
    {colours_texture, 1285, 0x9e}, {colours_texture, 1286, 0x46}, {colours_texture, 1287, 0x99},
    {colours_texture, 1288, 0xb9}, {colours_texture, 1289, 0x94}, {colours_texture, 1290, 0x3d},
    {colours_texture, 1291, 0x9f}, {colours_texture, 1292, 0xb0}, {colours_texture, 1293, 0x9a},
    {colours_texture, 1294, 0x24}, {colours_texture, 1295, 0x95}, {colours_texture, 1296, 0xa7},
    {colours_texture, 1297, 0x90}, {colours_texture, 1298, 0x1b}, {colours_texture, 1299, 0x9b},
    {colours_texture, 1300, 0x9e}, {colours_texture, 1301, 0x96}, {colours_texture, 1302, 0x11},
    {colours_texture, 1303, 0x91}, {colours_texture, 1304, 0x85}, {colours_texture, 1305, 0x9c},
    {colours_texture, 1306, 0x08}, {colours_texture, 1307, 0x97}, {colours_texture, 1308, 0x8c},
    {colours_texture, 1309, 0x92}, {colours_texture, 1310, 0xff}, {colours_texture, 1311, 0x9d},
    {colours_texture, 1312, 0x73}, {colours_texture, 1313, 0x89}, {colours_texture, 1314, 0xe6},
    {colours_texture, 1315, 0x84}, {colours_texture, 1316, 0x6a}, {colours_texture, 1317, 0x8f},
    {colours_texture, 1318, 0xed}, {colours_texture, 1319, 0x8a}, {colours_texture, 1320, 0x51},
    {colours_texture, 1321, 0x85}, {colours_texture, 1322, 0xd4}, {colours_texture, 1323, 0x80},
    {colours_texture, 1324, 0x48}, {colours_texture, 1325, 0x8b}, {colours_texture, 1326, 0xcb},
    {colours_texture, 1327, 0x86}, {colours_texture, 1328, 0x4f}, {colours_texture, 1329, 0x81},
    {colours_texture, 1330, 0xb2}, {colours_texture, 1331, 0x8c}, {colours_texture, 1332, 0x35},
    {colours_texture, 1333, 0x87}, {colours_texture, 1334, 0xa9}, {colours_texture, 1335, 0x82},
    {colours_texture, 1336, 0x2c}, {colours_texture, 1337, 0x8d}, {colours_texture, 1338, 0xa0},
    {colours_texture, 1339, 0x88}, {colours_texture, 1340, 0x13}, {colours_texture, 1341, 0x83},
    {colours_texture, 1342, 0x97}, {colours_texture, 1343, 0x8e}, {colours_texture, 1344, 0x0a},
    {colours_texture, 1345, 0x7a}, {colours_texture, 1346, 0x8e}, {colours_texture, 1347, 0x75},
    {colours_texture, 1348, 0x01}, {colours_texture, 1349, 0x70}, {colours_texture, 1350, 0x75},
    {colours_texture, 1351, 0x7b}, {colours_texture, 1352, 0xf8}, {colours_texture, 1353, 0x76},
    {colours_texture, 1354, 0x6c}, {colours_texture, 1355, 0x71}, {colours_texture, 1356, 0xef},
    {colours_texture, 1357, 0x7c}, {colours_texture, 1358, 0x63}, {colours_texture, 1359, 0x77},
    {colours_texture, 1360, 0xd6}, {colours_texture, 1361, 0x72}, {colours_texture, 1362, 0x59},
    {colours_texture, 1363, 0x7d}, {colours_texture, 1364, 0xcd}, {colours_texture, 1365, 0x78},
    {colours_texture, 1366, 0x40}, {colours_texture, 1367, 0x73}, {colours_texture, 1368, 0xc4},
    {colours_texture, 1369, 0x7e}, {colours_texture, 1370, 0x37}, {colours_texture, 1371, 0x79},
    {colours_texture, 1372, 0xbb}, {colours_texture, 1373, 0x74}, {colours_texture, 1374, 0x2e},
    {colours_texture, 1375, 0x7f}, {colours_texture, 1376, 0xa2}, {colours_texture, 1377, 0x6b},
    {colours_texture, 1378, 0x25}, {colours_texture, 1379, 0x66}, {colours_texture, 1380, 0x99},
    {colours_texture, 1381, 0x61}, {colours_texture, 1382, 0x1c}, {colours_texture, 1383, 0x6c},
    {colours_texture, 1384, 0x90}, {colours_texture, 1385, 0x67}, {colours_texture, 1386, 0x03},
    {colours_texture, 1387, 0x62}, {colours_texture, 1388, 0x87}, {colours_texture, 1389, 0x6d},
    {colours_texture, 1390, 0xfa}, {colours_texture, 1391, 0x68}, {colours_texture, 1392, 0x7d},
    {colours_texture, 1393, 0x63}, {colours_texture, 1394, 0xf1}, {colours_texture, 1395, 0x6e},
    {colours_texture, 1396, 0x64}, {colours_texture, 1397, 0x69}, {colours_texture, 1398, 0xe8},
    {colours_texture, 1399, 0x64}, {colours_texture, 1400, 0x5b}, {colours_texture, 1401, 0x6f},
    {colours_texture, 1402, 0xdf}, {colours_texture, 1403, 0x6a}, {colours_texture, 1404, 0x52},
    {colours_texture, 1405, 0x65}, {colours_texture, 1406, 0xc6}, {colours_texture, 1407, 0x60},
    {colours_texture, 1408, 0x49}, {colours_texture, 1409, 0x5c}, {colours_texture, 1410, 0xbd},
    {colours_texture, 1411, 0x57}, {colours_texture, 1412, 0x30}, {colours_texture, 1413, 0x52},
    {colours_texture, 1414, 0xb4}, {colours_texture, 1415, 0x5d}, {colours_texture, 1416, 0x27},
    {colours_texture, 1417, 0x58}, {colours_texture, 1418, 0xab}, {colours_texture, 1419, 0x53},
    {colours_texture, 1420, 0x1e}, {colours_texture, 1421, 0x5e}, {colours_texture, 1422, 0x91},
    {colours_texture, 1423, 0x59}, {colours_texture, 1424, 0x15}, {colours_texture, 1425, 0x54},
    {colours_texture, 1426, 0x88}, {colours_texture, 1427, 0x5f}, {colours_texture, 1428, 0x0c},
    {colours_texture, 1429, 0x5a}, {colours_texture, 1430, 0x7f}, {colours_texture, 1431, 0x55},
    {colours_texture, 1432, 0xf3}, {colours_texture, 1433, 0x50}, {colours_texture, 1434, 0x76},
    {colours_texture, 1435, 0x5b}, {colours_texture, 1436, 0xea}, {colours_texture, 1437, 0x56},
    {colours_texture, 1438, 0x6d}, {colours_texture, 1439, 0x51}, {colours_texture, 1440, 0xd1},
    {colours_texture, 1441, 0x4d}, {colours_texture, 1442, 0x54}, {colours_texture, 1443, 0x48},
    {colours_texture, 1444, 0xd8}, {colours_texture, 1445, 0x43}, {colours_texture, 1446, 0x4b},
    {colours_texture, 1447, 0x4e}, {colours_texture, 1448, 0xcf}, {colours_texture, 1449, 0x49},
    {colours_texture, 1450, 0x42}, {colours_texture, 1451, 0x44}, {colours_texture, 1452, 0xb5},
    {colours_texture, 1453, 0x4f}, {colours_texture, 1454, 0x39}, {colours_texture, 1455, 0x4a},
    {colours_texture, 1456, 0xac}, {colours_texture, 1457, 0x45}, {colours_texture, 1458, 0x20},
    {colours_texture, 1459, 0x40}, {colours_texture, 1460, 0xa3}, {colours_texture, 1461, 0x4b},
    {colours_texture, 1462, 0x17}, {colours_texture, 1463, 0x46}, {colours_texture, 1464, 0x9a},
    {colours_texture, 1465, 0x41}, {colours_texture, 1466, 0x0e}, {colours_texture, 1467, 0x4c},
    {colours_texture, 1468, 0x81}, {colours_texture, 1469, 0x47}, {colours_texture, 1470, 0x05},
    {colours_texture, 1471, 0x42}, {colours_texture, 1472, 0x78}, {colours_texture, 1473, 0x3e},
    {colours_texture, 1474, 0xfc}, {colours_texture, 1475, 0x39}, {colours_texture, 1476, 0x6f},
    {colours_texture, 1477, 0x34}, {colours_texture, 1478, 0xe3}, {colours_texture, 1479, 0x3f},
    {colours_texture, 1480, 0x66}, {colours_texture, 1481, 0x3a}, {colours_texture, 1482, 0xd9},
    {colours_texture, 1483, 0x35}, {colours_texture, 1484, 0x5d}, {colours_texture, 1485, 0x30},
    {colours_texture, 1486, 0xc0}, {colours_texture, 1487, 0x3b}, {colours_texture, 1488, 0x44},
    {colours_texture, 1489, 0x36}, {colours_texture, 1490, 0xc7}, {colours_texture, 1491, 0x31},
    {colours_texture, 1492, 0x3b}, {colours_texture, 1493, 0x3c}, {colours_texture, 1494, 0xbe},
    {colours_texture, 1495, 0x37}, {colours_texture, 1496, 0x22}, {colours_texture, 1497, 0x32},
    {colours_texture, 1499, 0x3d}, {colours_texture, 1500, 0x29}, {colours_texture, 1501, 0x38},
    {colours_texture, 1502, 0x9c}, {colours_texture, 1503, 0x33}, {colours_texture, 1504, 0x10},
    {colours_texture, 1505, 0x2f}, {colours_texture, 1506, 0x83}, {colours_texture, 1507, 0x2a},
    {colours_texture, 1508, 0x07}, {colours_texture, 1509, 0x25}, {colours_texture, 1510, 0x8a},
    {colours_texture, 1511, 0x20}, {colours_texture, 1512, 0xfd}, {colours_texture, 1513, 0x2b},
    {colours_texture, 1514, 0x71}, {colours_texture, 1515, 0x26}, {colours_texture, 1516, 0xf4},
    {colours_texture, 1517, 0x21}, {colours_texture, 1518, 0x68}, {colours_texture, 1519, 0x2c},
    {colours_texture, 1520, 0xeb}, {colours_texture, 1521, 0x27}, {colours_texture, 1522, 0x5f},
    {colours_texture, 1523, 0x22}, {colours_texture, 1524, 0xd2}, {colours_texture, 1525, 0x2d},
    {colours_texture, 1526, 0x56}, {colours_texture, 1527, 0x28}, {colours_texture, 1528, 0xc9},
    {colours_texture, 1529, 0x23}, {colours_texture, 1530, 0x4d}, {colours_texture, 1531, 0x2e},
    {colours_texture, 1532, 0xb0}, {colours_texture, 1533, 0x29}, {colours_texture, 1534, 0x34},
    {colours_texture, 1535, 0x24}, {colours_texture, 1536, 0xb7}, {colours_texture, 1537, 0x10},
    {colours_texture, 1538, 0x2b}, {colours_texture, 1539, 0x1b}, {colours_texture, 1540, 0xae},
    {colours_texture, 1541, 0x16}, {colours_texture, 1542, 0x12}, {colours_texture, 1543, 0x11},
    {colours_texture, 1544, 0x95}, {colours_texture, 1545, 0x1c}, {colours_texture, 1546, 0x18},
    {colours_texture, 1547, 0x17}, {colours_texture, 1548, 0x8c}, {colours_texture, 1549, 0x12},
    {colours_texture, 1550, 0x0f}, {colours_texture, 1551, 0x1d}, {colours_texture, 1552, 0x73},
    {colours_texture, 1553, 0x18}, {colours_texture, 1554, 0xf6}, {colours_texture, 1555, 0x13},
    {colours_texture, 1556, 0x7a}, {colours_texture, 1557, 0x1e}, {colours_texture, 1558, 0xed},
    {colours_texture, 1559, 0x19}, {colours_texture, 1560, 0x61}, {colours_texture, 1561, 0x14},
    {colours_texture, 1562, 0xd4}, {colours_texture, 1563, 0x1f}, {colours_texture, 1564, 0x58},
    {colours_texture, 1565, 0x1a}, {colours_texture, 1566, 0xdb}, {colours_texture, 1567, 0x15},
    {colours_texture, 1568, 0x4f}, {colours_texture, 1569, 0x01}, {colours_texture, 1570, 0xc2},
    {colours_texture, 1571, 0x0c}, {colours_texture, 1572, 0x36}, {colours_texture, 1573, 0x07},
    {colours_texture, 1574, 0xb9}, {colours_texture, 1575, 0x02}, {colours_texture, 1576, 0x3c},
    {colours_texture, 1577, 0x0d}, {colours_texture, 1578, 0xa0}, {colours_texture, 1579, 0x08},
    {colours_texture, 1580, 0x23}, {colours_texture, 1581, 0x03}, {colours_texture, 1582, 0x97},
    {colours_texture, 1583, 0x0e}, {colours_texture, 1584, 0x1a}, {colours_texture, 1585, 0x09},
    {colours_texture, 1586, 0x9e}, {colours_texture, 1587, 0x04}, {colours_texture, 1588, 0x01},
    {colours_texture, 1589, 0x0f}, {colours_texture, 1590, 0x85}, {colours_texture, 1591, 0x0a},
    {colours_texture, 1592, 0x08}, {colours_texture, 1593, 0x05}, {colours_texture, 1594, 0x7c},
    {colours_texture, 1595, 0x00}, {colours_texture, 1596, 0xff}, {colours_texture, 1597, 0x0b},
};

// End of reference cases prgyntkttv.
// Reference cases, generated: set mptnxqjqqq, 2 cases. Do not edit by hand.
enum LineCopyBuffer : int8_t { line_copy_out, line_copy_input };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LineCopyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LineCopyCase {
    LineCopyRef destination{};
    uint32_t owner{};
    LineCopyRef source{};
    uint8_t input_name[32]{};
    int32_t input_x{};
    int32_t input_y{};
    int32_t input_rate{};
    int32_t input_countdown{};
    int32_t input_x1{};
    int32_t input_y1{};
    uint8_t input_fade{};
    LineCopyRef result{};
    /// Index into line_copy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr LineCopyCase line_copy_cases[] = {
    {{line_copy_out, 0},
     1985229328u,
     {line_copy_input, 0},
     {108u, 105u, 110u, 101u, 32u,  108u, 105u, 103u, 104u, 116u, 110u,
      105u, 110u, 103u, 0u,   108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     -64,
     977,
     1u,
     {line_copy_out, 0},
     0,
     48},
    {{line_copy_out, 0},
     0u,
     {line_copy_input, 0},
     {98u,  101u, 97u,  109u, 0u,   108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     91,
     -120,
     0u,
     {line_copy_out, 0},
     48,
     38},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LineCopyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LineCopyChange line_copy_changes[] = {
    {line_copy_out, 0, 0x2c},  {line_copy_out, 1, 0x2c},  {line_copy_out, 2, 0x5f},
    {line_copy_out, 3, 0x00},  {line_copy_out, 4, 0x6c},  {line_copy_out, 5, 0x69},
    {line_copy_out, 6, 0x6e},  {line_copy_out, 7, 0x65},  {line_copy_out, 8, 0x20},
    {line_copy_out, 9, 0x6c},  {line_copy_out, 10, 0x69}, {line_copy_out, 11, 0x67},
    {line_copy_out, 12, 0x68}, {line_copy_out, 13, 0x74}, {line_copy_out, 14, 0x6e},
    {line_copy_out, 15, 0x69}, {line_copy_out, 16, 0x6e}, {line_copy_out, 17, 0x67},
    {line_copy_out, 18, 0x00}, {line_copy_out, 36, 0xff}, {line_copy_out, 37, 0xd7},
    {line_copy_out, 38, 0xe8}, {line_copy_out, 39, 0xff}, {line_copy_out, 40, 0x00},
    {line_copy_out, 41, 0xff}, {line_copy_out, 42, 0x54}, {line_copy_out, 43, 0x76},
    {line_copy_out, 44, 0x1d}, {line_copy_out, 45, 0x00}, {line_copy_out, 46, 0x00},
    {line_copy_out, 47, 0x00}, {line_copy_out, 48, 0x00}, {line_copy_out, 49, 0x00},
    {line_copy_out, 50, 0x00}, {line_copy_out, 51, 0x00}, {line_copy_out, 52, 0xc0},
    {line_copy_out, 53, 0xff}, {line_copy_out, 54, 0xff}, {line_copy_out, 55, 0xff},
    {line_copy_out, 56, 0xd1}, {line_copy_out, 57, 0x03}, {line_copy_out, 58, 0x00},
    {line_copy_out, 59, 0x00}, {line_copy_out, 60, 0x01}, {line_copy_out, 61, 0x10},
    {line_copy_out, 62, 0x32}, {line_copy_out, 63, 0x54}, {line_copy_out, 64, 0x76},
    {line_copy_out, 0, 0x2c},  {line_copy_out, 1, 0x2c},  {line_copy_out, 2, 0x5f},
    {line_copy_out, 3, 0x00},  {line_copy_out, 4, 0x62},  {line_copy_out, 5, 0x65},
    {line_copy_out, 6, 0x61},  {line_copy_out, 7, 0x6d},  {line_copy_out, 8, 0x00},
    {line_copy_out, 36, 0xff}, {line_copy_out, 37, 0xd7}, {line_copy_out, 38, 0xe8},
    {line_copy_out, 39, 0xff}, {line_copy_out, 40, 0x00}, {line_copy_out, 41, 0xff},
    {line_copy_out, 42, 0x54}, {line_copy_out, 43, 0x76}, {line_copy_out, 44, 0x1d},
    {line_copy_out, 45, 0x00}, {line_copy_out, 46, 0x00}, {line_copy_out, 47, 0x00},
    {line_copy_out, 48, 0x00}, {line_copy_out, 49, 0x00}, {line_copy_out, 50, 0x00},
    {line_copy_out, 51, 0x00}, {line_copy_out, 52, 0x5b}, {line_copy_out, 53, 0x00},
    {line_copy_out, 54, 0x00}, {line_copy_out, 55, 0x00}, {line_copy_out, 56, 0x88},
    {line_copy_out, 57, 0xff}, {line_copy_out, 58, 0xff}, {line_copy_out, 59, 0xff},
    {line_copy_out, 60, 0x00}, {line_copy_out, 61, 0x00}, {line_copy_out, 62, 0x00},
    {line_copy_out, 63, 0x00}, {line_copy_out, 64, 0x00},
};

// End of reference cases mptnxqjqqq.
// Reference cases, generated: set jgvtmtzvvj, 20 cases. Do not edit by hand.
enum MakeEmitterBuffer : int8_t { make_emitter_out, make_emitter_input, make_emitter_label };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MakeEmitterRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MakeEmitterCase {
    uint32_t owner{};
    MakeEmitterRef type_name{};
    MakeEmitterRef source{};
    uint8_t input_name[32]{};
    int32_t input_x{};
    int32_t input_y{};
    int32_t input_rate{};
    int32_t input_countdown{};
    uint8_t label_text[16]{};
    MakeEmitterRef result{};
    /// Index into make_emitter_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into make_emitter_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MakeEmitterCase make_emitter_cases[] = {
    {1985229328u,
     {make_emitter_label, 0},
     {-1, 0},
     {99u,  111u, 112u, 121u, 0u,   108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     {98u, 117u, 114u, 115u, 116u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {make_emitter_out, 0},
     0,
     4,
     0,
     1},
    {1985229328u,
     {make_emitter_label, 0},
     {-1, 0},
     {99u,  111u, 112u, 121u, 0u,   108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     {98u, 117u, 114u, 115u, 116u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {-1, 0},
     4,
     0,
     1,
     1},
    {1985229328u,
     {make_emitter_label, 0},
     {-1, 0},
     {99u,  111u, 112u, 121u, 0u,   108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     {108u, 105u, 110u, 101u, 32u, 108u, 105u, 103u, 104u, 116u, 110u, 105u, 110u, 103u, 0u, 0u},
     {make_emitter_out, 0},
     4,
     8,
     2,
     1},
    {1985229328u,
     {make_emitter_label, 0},
     {-1, 0},
     {99u,  111u, 112u, 121u, 0u,   108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     {108u, 105u, 110u, 101u, 32u, 108u, 105u, 103u, 104u, 116u, 110u, 105u, 110u, 103u, 0u, 0u},
     {-1, 0},
     12,
     0,
     3,
     1},
    {1985229328u,
     {make_emitter_label, 0},
     {-1, 0},
     {99u,  111u, 112u, 121u, 0u,   108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     {115u, 112u, 114u, 97u, 121u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {make_emitter_out, 0},
     12,
     4,
     4,
     1},
    {1985229328u,
     {make_emitter_label, 0},
     {-1, 0},
     {99u,  111u, 112u, 121u, 0u,   108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     {115u, 112u, 114u, 97u, 121u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {-1, 0},
     16,
     0,
     5,
     1},
    {1985229328u,
     {make_emitter_label, 0},
     {-1, 0},
     {99u,  111u, 112u, 121u, 0u,   108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     {66u, 117u, 114u, 115u, 116u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {-1, 0},
     16,
     0,
     6,
     0},
    {1985229328u,
     {make_emitter_label, 0},
     {-1, 0},
     {99u,  111u, 112u, 121u, 0u,   108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     {115u, 112u, 114u, 97u, 121u, 32u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {-1, 0},
     16,
     0,
     6,
     0},
    {1985229328u,
     {make_emitter_label, 0},
     {-1, 0},
     {99u,  111u, 112u, 121u, 0u,   108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     {108u, 105u, 110u, 101u, 32u, 108u, 105u, 103u, 104u, 116u, 110u, 105u, 110u, 0u, 0u, 0u},
     {-1, 0},
     16,
     0,
     6,
     0},
    {1985229328u,
     {make_emitter_label, 0},
     {-1, 0},
     {99u,  111u, 112u, 121u, 0u,   108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {-1, 0},
     16,
     0,
     6,
     0},
    {1985229328u,
     {make_emitter_label, 0},
     {make_emitter_input, 0},
     {99u,  111u, 112u, 121u, 0u,   108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     {98u, 117u, 114u, 115u, 116u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {make_emitter_out, 0},
     16,
     25,
     6,
     1},
    {1985229328u,
     {make_emitter_label, 0},
     {make_emitter_input, 0},
     {99u,  111u, 112u, 121u, 0u,   108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     {98u, 117u, 114u, 115u, 116u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {-1, 0},
     41,
     0,
     7,
     1},
    {1985229328u,
     {make_emitter_label, 0},
     {make_emitter_input, 0},
     {99u,  111u, 112u, 121u, 0u,   108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     {108u, 105u, 110u, 101u, 32u, 108u, 105u, 103u, 104u, 116u, 110u, 105u, 110u, 103u, 0u, 0u},
     {make_emitter_out, 0},
     41,
     38,
     8,
     1},
    {1985229328u,
     {make_emitter_label, 0},
     {make_emitter_input, 0},
     {99u,  111u, 112u, 121u, 0u,   108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     {108u, 105u, 110u, 101u, 32u, 108u, 105u, 103u, 104u, 116u, 110u, 105u, 110u, 103u, 0u, 0u},
     {-1, 0},
     79,
     0,
     9,
     1},
    {1985229328u,
     {make_emitter_label, 0},
     {make_emitter_input, 0},
     {99u,  111u, 112u, 121u, 0u,   108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     {115u, 112u, 114u, 97u, 121u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {make_emitter_out, 0},
     79,
     41,
     10,
     1},
    {1985229328u,
     {make_emitter_label, 0},
     {make_emitter_input, 0},
     {99u,  111u, 112u, 121u, 0u,   108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     {115u, 112u, 114u, 97u, 121u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {-1, 0},
     120,
     0,
     11,
     1},
    {1985229328u,
     {make_emitter_label, 0},
     {make_emitter_input, 0},
     {99u,  111u, 112u, 121u, 0u,   108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     {66u, 117u, 114u, 115u, 116u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {-1, 0},
     120,
     0,
     12,
     0},
    {1985229328u,
     {make_emitter_label, 0},
     {make_emitter_input, 0},
     {99u,  111u, 112u, 121u, 0u,   108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     {115u, 112u, 114u, 97u, 121u, 32u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {-1, 0},
     120,
     0,
     12,
     0},
    {1985229328u,
     {make_emitter_label, 0},
     {make_emitter_input, 0},
     {99u,  111u, 112u, 121u, 0u,   108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     {108u, 105u, 110u, 101u, 32u, 108u, 105u, 103u, 104u, 116u, 110u, 105u, 110u, 0u, 0u, 0u},
     {-1, 0},
     120,
     0,
     12,
     0},
    {1985229328u,
     {make_emitter_label, 0},
     {make_emitter_input, 0},
     {99u,  111u, 112u, 121u, 0u,   108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {-1, 0},
     120,
     0,
     12,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MakeEmitterChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MakeEmitterChange make_emitter_changes[] = {
    {make_emitter_out, 0, 0x40},  {make_emitter_out, 1, 0x2c},  {make_emitter_out, 2, 0x5f},
    {make_emitter_out, 3, 0x00},  {make_emitter_out, 0, 0x2c},  {make_emitter_out, 1, 0x2c},
    {make_emitter_out, 2, 0x5f},  {make_emitter_out, 3, 0x00},  {make_emitter_out, 61, 0x10},
    {make_emitter_out, 62, 0x32}, {make_emitter_out, 63, 0x54}, {make_emitter_out, 64, 0x76},
    {make_emitter_out, 0, 0x0c},  {make_emitter_out, 1, 0x2c},  {make_emitter_out, 2, 0x5f},
    {make_emitter_out, 3, 0x00},  {make_emitter_out, 0, 0x40},  {make_emitter_out, 1, 0x2c},
    {make_emitter_out, 2, 0x5f},  {make_emitter_out, 3, 0x00},  {make_emitter_out, 4, 0x63},
    {make_emitter_out, 5, 0x6f},  {make_emitter_out, 6, 0x70},  {make_emitter_out, 7, 0x79},
    {make_emitter_out, 8, 0x00},  {make_emitter_out, 36, 0xff}, {make_emitter_out, 37, 0xd7},
    {make_emitter_out, 38, 0xe8}, {make_emitter_out, 39, 0xff}, {make_emitter_out, 40, 0x00},
    {make_emitter_out, 41, 0xff}, {make_emitter_out, 42, 0x54}, {make_emitter_out, 43, 0x76},
    {make_emitter_out, 44, 0x1d}, {make_emitter_out, 45, 0x00}, {make_emitter_out, 46, 0x00},
    {make_emitter_out, 47, 0x00}, {make_emitter_out, 48, 0x00}, {make_emitter_out, 49, 0x00},
    {make_emitter_out, 50, 0x00}, {make_emitter_out, 51, 0x00}, {make_emitter_out, 0, 0x2c},
    {make_emitter_out, 1, 0x2c},  {make_emitter_out, 2, 0x5f},  {make_emitter_out, 3, 0x00},
    {make_emitter_out, 4, 0x63},  {make_emitter_out, 5, 0x6f},  {make_emitter_out, 6, 0x70},
    {make_emitter_out, 7, 0x79},  {make_emitter_out, 8, 0x00},  {make_emitter_out, 36, 0xff},
    {make_emitter_out, 37, 0xd7}, {make_emitter_out, 38, 0xe8}, {make_emitter_out, 39, 0xff},
    {make_emitter_out, 40, 0x00}, {make_emitter_out, 41, 0xff}, {make_emitter_out, 42, 0x54},
    {make_emitter_out, 43, 0x76}, {make_emitter_out, 44, 0x1d}, {make_emitter_out, 45, 0x00},
    {make_emitter_out, 46, 0x00}, {make_emitter_out, 47, 0x00}, {make_emitter_out, 48, 0x00},
    {make_emitter_out, 49, 0x00}, {make_emitter_out, 50, 0x00}, {make_emitter_out, 51, 0x00},
    {make_emitter_out, 52, 0x6c}, {make_emitter_out, 53, 0x6c}, {make_emitter_out, 54, 0x6c},
    {make_emitter_out, 55, 0x6c}, {make_emitter_out, 56, 0x6c}, {make_emitter_out, 57, 0x6c},
    {make_emitter_out, 58, 0x6c}, {make_emitter_out, 59, 0x6c}, {make_emitter_out, 60, 0x6c},
    {make_emitter_out, 61, 0x10}, {make_emitter_out, 62, 0x32}, {make_emitter_out, 63, 0x54},
    {make_emitter_out, 64, 0x76}, {make_emitter_out, 0, 0x0c},  {make_emitter_out, 1, 0x2c},
    {make_emitter_out, 2, 0x5f},  {make_emitter_out, 3, 0x00},  {make_emitter_out, 4, 0x63},
    {make_emitter_out, 5, 0x6f},  {make_emitter_out, 6, 0x70},  {make_emitter_out, 7, 0x79},
    {make_emitter_out, 8, 0x00},  {make_emitter_out, 36, 0xff}, {make_emitter_out, 37, 0xd7},
    {make_emitter_out, 38, 0xe8}, {make_emitter_out, 39, 0xff}, {make_emitter_out, 40, 0x00},
    {make_emitter_out, 41, 0xff}, {make_emitter_out, 42, 0x54}, {make_emitter_out, 43, 0x76},
    {make_emitter_out, 44, 0x1d}, {make_emitter_out, 45, 0x00}, {make_emitter_out, 46, 0x00},
    {make_emitter_out, 47, 0x00}, {make_emitter_out, 48, 0x00}, {make_emitter_out, 49, 0x00},
    {make_emitter_out, 50, 0x00}, {make_emitter_out, 51, 0x00}, {make_emitter_out, 52, 0x6c},
    {make_emitter_out, 53, 0x6c}, {make_emitter_out, 54, 0x6c}, {make_emitter_out, 55, 0x6c},
    {make_emitter_out, 56, 0x6c}, {make_emitter_out, 57, 0x6c}, {make_emitter_out, 58, 0x6c},
    {make_emitter_out, 59, 0x6c}, {make_emitter_out, 60, 0x6c}, {make_emitter_out, 61, 0x6c},
    {make_emitter_out, 62, 0x6c}, {make_emitter_out, 63, 0x6c}, {make_emitter_out, 64, 0x6c},
    {make_emitter_out, 65, 0x6c}, {make_emitter_out, 66, 0x6c}, {make_emitter_out, 67, 0x6c},
};

enum MakeEmitterCalled : uint8_t { make_emitter_calls_allocate };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MakeEmitterCall {
    MakeEmitterCalled called{};
    uint8_t argument_count{};
    MakeEmitterRef arguments[1]{};
    MakeEmitterRef result{};
};

inline constexpr MakeEmitterCall make_emitter_calls[] = {
    {make_emitter_calls_allocate, 1, {{-1, 52}}, {make_emitter_out, 0}},
    {make_emitter_calls_allocate, 1, {{-1, 52}}, {-1, 0}},
    {make_emitter_calls_allocate, 1, {{-1, 65}}, {make_emitter_out, 0}},
    {make_emitter_calls_allocate, 1, {{-1, 65}}, {-1, 0}},
    {make_emitter_calls_allocate, 1, {{-1, 68}}, {make_emitter_out, 0}},
    {make_emitter_calls_allocate, 1, {{-1, 68}}, {-1, 0}},
    {make_emitter_calls_allocate, 1, {{-1, 52}}, {make_emitter_out, 0}},
    {make_emitter_calls_allocate, 1, {{-1, 52}}, {-1, 0}},
    {make_emitter_calls_allocate, 1, {{-1, 65}}, {make_emitter_out, 0}},
    {make_emitter_calls_allocate, 1, {{-1, 65}}, {-1, 0}},
    {make_emitter_calls_allocate, 1, {{-1, 68}}, {make_emitter_out, 0}},
    {make_emitter_calls_allocate, 1, {{-1, 68}}, {-1, 0}},
};

// End of reference cases jgvtmtzvvj.
// Reference cases, generated: set zywpnrvxmk, 9 cases. Do not edit by hand.
enum PictureBuffer : int8_t { picture_texture, picture_memory };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PictureRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PictureCase {
    PictureRef effect{};
    int32_t texture_width{};
    int32_t texture_height{};
    uint32_t texture_stride{};
    uint16_t texture_first{};
    uint16_t texture_second{};
    uint16_t texture_middle{};
    uint16_t texture_last{};
    PictureRef texture_indices{};
    PictureRef texture_pixels{};
    uint8_t memory_indices[12]{};
    /// Index into picture_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PictureCase picture_cases[] = {
    {{picture_texture, 0},
     3,
     3,
     5u,
     6032u,
     35534u,
     12884u,
     65244u,
     {picture_memory, 1},
     {picture_memory, 17},
     {0u, 255u, 128u, 1u, 255u, 0u, 1u, 128u, 0u, 255u, 1u, 128u},
     0,
     18},
    {{picture_texture, 0},
     4,
     2,
     2u,
     6032u,
     35534u,
     12884u,
     65244u,
     {picture_memory, 1},
     {picture_memory, 21},
     {0u, 255u, 128u, 1u, 255u, 0u, 1u, 128u, 0u, 255u, 1u, 128u},
     18,
     12},
    {{picture_texture, 0},
     2,
     2,
     4294967293u,
     6032u,
     35534u,
     12884u,
     65244u,
     {picture_memory, 1},
     {picture_memory, 35},
     {0u, 255u, 128u, 1u, 255u, 0u, 1u, 128u, 0u, 255u, 1u, 128u},
     30,
     8},
    {{picture_texture, 0},
     2,
     2,
     2147483652u,
     6032u,
     35534u,
     12884u,
     65244u,
     {picture_memory, 1},
     {picture_memory, 17},
     {0u, 255u, 128u, 1u, 255u, 0u, 1u, 128u, 0u, 255u, 1u, 128u},
     38,
     8},
    {{picture_texture, 0},
     1,
     1,
     1u,
     6032u,
     35534u,
     12884u,
     65244u,
     {picture_memory, 1},
     {picture_memory, 23},
     {0u, 255u, 128u, 1u, 255u, 0u, 1u, 128u, 0u, 255u, 1u, 128u},
     46,
     2},
    {{picture_texture, 0},
     -2,
     3,
     4u,
     6032u,
     35534u,
     12884u,
     65244u,
     {picture_memory, 1},
     {picture_memory, 19},
     {0u, 255u, 128u, 1u, 255u, 0u, 1u, 128u, 0u, 255u, 1u, 128u},
     48,
     0},
    {{picture_texture, 0},
     3,
     -1,
     4u,
     6032u,
     35534u,
     12884u,
     65244u,
     {picture_memory, 1},
     {picture_memory, 17},
     {0u, 255u, 128u, 1u, 255u, 0u, 1u, 128u, 0u, 255u, 1u, 128u},
     48,
     0},
    {{picture_texture, 0},
     0,
     1,
     1u,
     6032u,
     35534u,
     12884u,
     65244u,
     {picture_memory, 1},
     {picture_memory, 17},
     {0u, 255u, 128u, 1u, 255u, 0u, 1u, 128u, 0u, 255u, 1u, 128u},
     48,
     0},
    {{picture_texture, 0},
     3,
     0,
     3u,
     6032u,
     35534u,
     12884u,
     65244u,
     {picture_memory, 1},
     {picture_memory, 17},
     {0u, 255u, 128u, 1u, 255u, 0u, 1u, 128u, 0u, 255u, 1u, 128u},
     48,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PictureChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PictureChange picture_changes[] = {
    {picture_memory, 17, 0x90}, {picture_memory, 18, 0x17}, {picture_memory, 19, 0xdc},
    {picture_memory, 20, 0xfe}, {picture_memory, 21, 0x54}, {picture_memory, 22, 0x32},
    {picture_memory, 27, 0xce}, {picture_memory, 28, 0x8a}, {picture_memory, 29, 0xdc},
    {picture_memory, 30, 0xfe}, {picture_memory, 31, 0x90}, {picture_memory, 32, 0x17},
    {picture_memory, 37, 0xce}, {picture_memory, 38, 0x8a}, {picture_memory, 39, 0x54},
    {picture_memory, 40, 0x32}, {picture_memory, 41, 0x90}, {picture_memory, 42, 0x17},
    {picture_memory, 21, 0x90}, {picture_memory, 22, 0x17}, {picture_memory, 23, 0xdc},
    {picture_memory, 24, 0xfe}, {picture_memory, 25, 0xdc}, {picture_memory, 26, 0xfe},
    {picture_memory, 27, 0x90}, {picture_memory, 28, 0x17}, {picture_memory, 29, 0xce},
    {picture_memory, 30, 0x8a}, {picture_memory, 31, 0x54}, {picture_memory, 32, 0x32},
    {picture_memory, 29, 0x54}, {picture_memory, 30, 0x32}, {picture_memory, 31, 0xce},
    {picture_memory, 32, 0x8a}, {picture_memory, 35, 0x90}, {picture_memory, 36, 0x17},
    {picture_memory, 37, 0xdc}, {picture_memory, 38, 0xfe}, {picture_memory, 17, 0x90},
    {picture_memory, 18, 0x17}, {picture_memory, 19, 0xdc}, {picture_memory, 20, 0xfe},
    {picture_memory, 25, 0x54}, {picture_memory, 26, 0x32}, {picture_memory, 27, 0xce},
    {picture_memory, 28, 0x8a}, {picture_memory, 23, 0x90}, {picture_memory, 24, 0x17},
};

// End of reference cases zywpnrvxmk.
// Reference cases, generated: set vzxwxnrwyj, 1 case. Do not edit by hand.
enum SprayCopyBuffer : int8_t { spray_copy_out, spray_copy_input };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SprayCopyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SprayCopyCase {
    SprayCopyRef destination{};
    SprayCopyRef source{};
    uint8_t input_name[32]{};
    int32_t input_x{};
    int32_t input_y{};
    int32_t input_rate{};
    int32_t input_countdown{};
    int32_t input_dx_min{};
    int32_t input_dx_max{};
    int32_t input_dy_min{};
    int32_t input_dy_max{};
    SprayCopyRef result{};
    /// Index into spray_copy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SprayCopyCase spray_copy_cases[] = {
    {{spray_copy_out, 0},
     {spray_copy_input, 0},
     {115u, 112u, 114u, 97u,  121u, 0u,   108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u,
      108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u, 108u},
     -1517569,
     1985281792,
     29,
     -7,
     -65536,
     337,
     -72,
     2147483647,
     {spray_copy_out, 0},
     0,
     42},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SprayCopyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SprayCopyChange spray_copy_changes[] = {
    {spray_copy_out, 0, 0x0c},  {spray_copy_out, 1, 0x2c},  {spray_copy_out, 2, 0x5f},
    {spray_copy_out, 3, 0x00},  {spray_copy_out, 4, 0x73},  {spray_copy_out, 5, 0x70},
    {spray_copy_out, 6, 0x72},  {spray_copy_out, 7, 0x61},  {spray_copy_out, 8, 0x79},
    {spray_copy_out, 9, 0x00},  {spray_copy_out, 36, 0xff}, {spray_copy_out, 37, 0xd7},
    {spray_copy_out, 38, 0xe8}, {spray_copy_out, 39, 0xff}, {spray_copy_out, 40, 0x00},
    {spray_copy_out, 41, 0xff}, {spray_copy_out, 42, 0x54}, {spray_copy_out, 43, 0x76},
    {spray_copy_out, 44, 0x1d}, {spray_copy_out, 45, 0x00}, {spray_copy_out, 46, 0x00},
    {spray_copy_out, 47, 0x00}, {spray_copy_out, 48, 0x00}, {spray_copy_out, 49, 0x00},
    {spray_copy_out, 50, 0x00}, {spray_copy_out, 51, 0x00}, {spray_copy_out, 52, 0x00},
    {spray_copy_out, 53, 0x00}, {spray_copy_out, 54, 0xff}, {spray_copy_out, 55, 0xff},
    {spray_copy_out, 56, 0x51}, {spray_copy_out, 57, 0x01}, {spray_copy_out, 58, 0x00},
    {spray_copy_out, 59, 0x00}, {spray_copy_out, 60, 0xb8}, {spray_copy_out, 61, 0xff},
    {spray_copy_out, 62, 0xff}, {spray_copy_out, 63, 0xff}, {spray_copy_out, 64, 0xff},
    {spray_copy_out, 65, 0xff}, {spray_copy_out, 66, 0xff}, {spray_copy_out, 67, 0x7f},
};
// End of reference cases vzxwxnrwyj.

/// Applies all changed bytes to a copy of the initial state, leaving padding intact.
template <class Buffer, class Case, class Change>
Buffer expected_bytes(Buffer before, const Case& row, const Change* changes, int8_t buffer) {
    auto bytes = std::as_writable_bytes(std::span(&before, 1));
    for (const auto& change : std::span(changes + row.first_change, row.change_count)) {
        OA_CHECK(change.buffer == buffer);
        OA_CHECK(change.offset < bytes.size());
        if (change.offset < bytes.size())
            bytes[change.offset] = static_cast<std::byte>(change.value);
    }
    return before;
}

/// Reads the opaque operation table identity selected for one emitter.
template <class Case, class Change>
uint32_t table_of(const Case& row, const Change* changes, int8_t buffer) {
    auto bytes = expected_bytes(std::array<uint8_t, 68>{}, row, changes, buffer);
    uint32_t table{};
    std::memcpy(&table, bytes.data(), sizeof table);
    return table;
}

/// Maps the four distinct operation tables to local slots in base, burst, lightning, spray order.
void resolve_table(void* record) {
    const uint32_t tables[] = {
        table_of(base_copy_cases[0], base_copy_changes, base_copy_out),
        table_of(make_emitter_cases[0], make_emitter_changes, make_emitter_out),
        table_of(make_emitter_cases[2], make_emitter_changes, make_emitter_out),
        table_of(make_emitter_cases[4], make_emitter_changes, make_emitter_out),
    };
    uint32_t table{};
    std::memcpy(&table, record, sizeof table);
    const auto found = std::find(std::begin(tables), std::end(tables), table);
    OA_CHECK(found != std::end(tables));
    const uint32_t slot = static_cast<uint32_t>(found - std::begin(tables)) + 1;
    std::memcpy(record, &slot, sizeof slot);
}

/// Sets up the shared fields, including a running countdown and nonzero padding.
template <class Emitter, class Case>
Emitter settings(const Case& row) {
    Emitter source;
    std::memset(&source, 0x6c, sizeof source);
    std::memcpy(source.name, row.input_name, sizeof source.name);
    source.x = row.input_x;
    source.y = row.input_y;
    source.update_rate = row.input_rate;
    source.update_rate_copy = row.input_countdown;
    return source;
}

/// Checks every byte of the destination and that the source stays intact.
template <class Emitter, class Case, class Change, class Copy>
void check_copy(const Emitter& source, const Case& row, const Change* changes, Copy copy) {
    Emitter destination;
    std::memset(&destination, 0xa5, sizeof destination);
    const Emitter original = source;
    auto expected = expected_bytes(destination, row, changes, row.destination.buffer);
    resolve_table(&expected);
    OA_CHECK(row.result.buffer == row.destination.buffer);
    OA_CHECK(row.result.offset == 0);
    OA_CHECK(copy(destination, source) == &destination);
    OA_CHECK(std::memcmp(&destination, &expected, sizeof destination) == 0);
    OA_CHECK(std::memcmp(&source, &original, sizeof source) == 0);
}

/// Checks the name terminator, update countdown, speed ranges, endpoints, fade and owner.
void check_copies() {
    for (const auto& row : base_copy_cases) {
        const auto source = settings<KingdomsEmitterBurst>(row);
        check_copy(
            source,
            row,
            base_copy_changes,
            effects::render_copy_texture_emitter<KingdomsEmitterBurst>
        );
    }
    for (const auto& row : spray_copy_cases) {
        auto source = settings<KingdomsEmitterSpray>(row);
        source.dx_min = row.input_dx_min;
        source.dx_max = row.input_dx_max;
        source.dy_min = row.input_dy_min;
        source.dy_max = row.input_dy_max;
        check_copy(
            source, row, spray_copy_changes, effects::ParticleTextureSprayEmitter::construct
        );
    }
    for (const auto& row : line_copy_cases) {
        auto source = settings<KingdomsEmitterLightning>(row);
        source.x1 = row.input_x1;
        source.y1 = row.input_y1;
        source.fade = row.input_fade;
        check_copy(source, row, line_copy_changes, [&](auto& destination, const auto& input) {
            return effects::ParticleTextureLineLightningEmitter::construct(
                destination, row.owner, input
            );
        });
    }
}

/// Gives each allocation exactly the requested space or one byte too little.
template <class Emitter>
void check_factory(const MakeEmitterCase& row, std::size_t available) {
    const auto source = settings<Emitter>(row);
    const auto original = source;
    std::array<std::byte, 68> bytes;
    bytes.fill(std::byte{0xa5});
    auto expected = expected_bytes(bytes, row, make_emitter_changes, make_emitter_out);
    const bool success = row.result.buffer == make_emitter_out;
    if (success)
        resolve_table(expected.data());
    std::span storage(bytes.data(), available);
    const auto* name = reinterpret_cast<const char*>(row.label_text);
    const auto* input = row.source.buffer == make_emitter_input ? &source : nullptr;
    void* result = effects::render_make_texture_emitter(storage, row.owner, name, input);
    OA_CHECK(row.result.offset == 0);
    OA_CHECK(result == (success ? bytes.data() : nullptr));
    OA_CHECK(storage.size() == (success ? 0 : available));
    OA_CHECK(storage.data() == bytes.data() + (success ? available : 0));
    OA_CHECK(bytes == expected);
    OA_CHECK(std::memcmp(&source, &original, sizeof source) == 0);
}

/// Checks both fresh and copied emitters, including failure and unknown names.
void check_make_emitter() {
    for (const auto& row : make_emitter_cases) {
        if (!row.call_count) {
            check_factory<KingdomsEmitterBurst>(row, 68);
            continue;
        }
        OA_CHECK(row.call_count == 1);
        const auto& call = make_emitter_calls[row.first_call];
        OA_CHECK(call.called == make_emitter_calls_allocate);
        OA_CHECK(call.argument_count == 1);
        OA_CHECK(call.arguments[0].buffer == -1);
        OA_CHECK(call.result.buffer == row.result.buffer);
        OA_CHECK(call.result.offset == row.result.offset);
        const auto size = static_cast<std::size_t>(call.arguments[0].offset);
        const auto available = call.result.buffer == make_emitter_out ? size : size - 1;
        switch (size) {
        case 52:
            check_factory<KingdomsEmitterBurst>(row, available);
            break;
        case 65:
            check_factory<KingdomsEmitterLightning>(row, available);
            break;
        case 68:
            check_factory<KingdomsEmitterSpray>(row, available);
            break;
        default:
            OA_CHECK(false);
        }
    }
}

/// Checks every colour and the bytes on both sides of the table.
void check_colours() {
    for (const auto& row : colours_cases) {
        KingdomsEffect effect;
        std::memset(&effect, 0xa5, sizeof effect);
        effect.start_intensity = row.texture_intensity;
        std::memcpy(effect.palette, row.texture_palette, sizeof effect.palette);
        const auto expected = expected_bytes(effect, row, colours_changes, colours_texture);
        effects::pack_colours(&effect);
        OA_CHECK(std::memcmp(&effect, &expected, sizeof effect) == 0);
    }
}

/// Checks consecutive source indices, row pitch, overlap and empty pictures.
void check_pictures() {
    for (const auto& row : picture_cases) {
        KingdomsEffect effect{};
        effect.width = row.texture_width;
        effect.height = row.texture_height;
        effect.surface = row.texture_stride;
        effect.packed[0] = row.texture_first;
        effect.packed[1] = row.texture_second;
        effect.packed[128] = row.texture_middle;
        effect.packed[255] = row.texture_last;
        OA_CHECK(row.texture_indices.buffer == picture_memory);
        OA_CHECK(row.texture_pixels.buffer == picture_memory);
        effect.tail_b = static_cast<uint32_t>(row.texture_indices.offset);
        effect.tail_c = static_cast<uint32_t>(row.texture_pixels.offset);
        std::array<uint8_t, 64> memory;
        memory.fill(0xa5);
        std::memcpy(memory.data() + effect.tail_b, row.memory_indices, sizeof row.memory_indices);
        const auto expected = expected_bytes(memory, row, picture_changes, picture_memory);
        effects::render_expand_effect_picture(effect, memory);
        OA_CHECK(memory == expected);
    }
}

} // namespace

int main() {
    OA_CHECK(effects::not_implemented_render_effects_03().empty());
    check_copies();
    check_make_emitter();
    check_colours();
    check_pictures();
    return oa::test::check_exit_status();
}
