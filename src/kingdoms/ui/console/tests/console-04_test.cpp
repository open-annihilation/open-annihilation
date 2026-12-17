// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Console token storage, command lookup, scripts and command effects.
#include "oa/kingdoms/ui/console/commands.hpp"
#include "oa/kingdoms/ui/console/message_ring.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"
#include "oa/ui/services/commands.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>
#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::console;
namespace settings = oa::kingdoms::ui::frontend::messages;
namespace records = oa::kingdoms::netgame::records;

// clang-format off
// Reference cases, generated: set rnjkrhtssz, 3 cases. Do not edit by hand.
enum ClearChatBuffer : int8_t { clear_chat_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearChatRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ClearChatCase {
    uint16_t game_write{};
    uint16_t game_read{};
    ClearChatRef match_ref{};
    /// Index into clear_chat_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ClearChatCase clear_chat_cases[] = {
    {23u, 12u, {clear_chat_game, 0}, 0, 2},
    {259u, 517u, {clear_chat_game, 0}, 2, 4},
    {0u, 0u, {clear_chat_game, 0}, 6, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearChatChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ClearChatChange clear_chat_changes[] = {
    {clear_chat_game, 12394, 0x00},
    {clear_chat_game, 12396, 0x00},
    {clear_chat_game, 12394, 0x00},
    {clear_chat_game, 12395, 0x00},
    {clear_chat_game, 12396, 0x00},
    {clear_chat_game, 12397, 0x00},
};
// End of reference cases rnjkrhtssz.
// Reference cases, generated: set gqyhmmmvpk, 10 cases. Do not edit by hand.
enum ChatLineBuffer : int8_t { chat_line_game, chat_line_prefs, chat_line_options, chat_line_source };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChatLineRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ChatLineCase {
    const char* name{};
    ChatLineRef text{};
    uint8_t channel{};
    uint16_t extra{};
    uint8_t sender{};
    uint16_t game_write{};
    uint16_t game_read{};
    uint8_t game_local{};
    uint32_t game_tick{};
    int32_t game_phase{};
    ChatLineRef prefs_interface_ref{};
    int32_t options_lines{};
    uint8_t source_first{};
    ChatLineRef match_ref{};
    ChatLineRef settings_ref{};
    ChatLineRef copy_proc{};
    /// Index into chat_line_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into chat_line_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ChatLineCase chat_line_cases[] = {
    {"null", {-1, 0}, 58u, 34609u, 8u, 4u, 2u, 3u, 2309689908u, 3, {chat_line_options, 0}, 5, 0u, {chat_line_game, 0}, {chat_line_prefs, 0}, {-1, 198656}, 0, 0, 0, 0},
    {"empty", {chat_line_source, 0}, 58u, 34609u, 8u, 4u, 2u, 3u, 2309689908u, 3, {chat_line_options, 0}, 5, 0u, {chat_line_game, 0}, {chat_line_prefs, 0}, {-1, 198656}, 0, 0, 0, 0},
    {"disabled", {chat_line_source, 0}, 58u, 34609u, 8u, 4u, 2u, 3u, 2309689908u, 3, {chat_line_options, 0}, 0, 100u, {chat_line_game, 0}, {chat_line_prefs, 0}, {-1, 198656}, 0, 0, 0, 0},
    {"hi", {chat_line_source, 0}, 58u, 34609u, 8u, 4u, 2u, 3u, 2309689908u, 3, {chat_line_options, 0}, 5, 104u, {chat_line_game, 0}, {chat_line_prefs, 0}, {-1, 198656}, 0, 12, 0, 2},
    {"self", {chat_line_source, 0}, 58u, 34609u, 3u, 4u, 2u, 3u, 2309689908u, 2, {chat_line_options, 0}, 5, 115u, {chat_line_game, 0}, {chat_line_prefs, 0}, {-1, 198656}, 12, 14, 2, 6},
    {"system", {chat_line_source, 0}, 58u, 34609u, 10u, 29u, 0u, 3u, 2309689908u, 1, {chat_line_options, 0}, 5, 115u, {chat_line_game, 0}, {chat_line_prefs, 0}, {-1, 198656}, 26, 17, 8, 7},
    {"last read", {chat_line_source, 0}, 255u, 34609u, 2u, 28u, 29u, 3u, 2309689908u, 4, {chat_line_options, 0}, -1, 108u, {chat_line_game, 0}, {chat_line_prefs, 0}, {-1, 198656}, 43, 20, 15, 8},
    {"wrap", {chat_line_source, 0}, 0u, 34609u, 9u, 29u, 1u, 3u, 2309689908u, 3, {chat_line_options, 0}, 5, 119u, {chat_line_game, 0}, {chat_line_prefs, 0}, {-1, 198656}, 63, 14, 23, 2},
    {"xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx", {chat_line_source, 0}, 58u, 34609u, 255u, 4u, 2u, 3u, 2309689908u, 0, {chat_line_options, 0}, 5, 120u, {chat_line_game, 0}, {chat_line_prefs, 0}, {-1, 198656}, 77, 307, 25, 8},
    {"hi", {chat_line_source, 0}, 243u, 0u, 0u, 0u, 1u, 4u, 0u, 3, {chat_line_options, 0}, 5, 104u, {chat_line_game, 0}, {chat_line_prefs, 0}, {-1, 198656}, 384, 13, 33, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ChatLineChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ChatLineChange chat_line_changes[] = {
    {chat_line_game, 1260, 0x68},
    {chat_line_game, 1261, 0x69},
    {chat_line_game, 1262, 0x00},
    {chat_line_game, 1558, 0x34},
    {chat_line_game, 1559, 0x12},
    {chat_line_game, 1560, 0xab},
    {chat_line_game, 1561, 0x89},
    {chat_line_game, 1562, 0x31},
    {chat_line_game, 1563, 0x87},
    {chat_line_game, 1564, 0x08},
    {chat_line_game, 1565, 0xaa},
    {chat_line_game, 12394, 0x05},
    {chat_line_game, 1260, 0x73},
    {chat_line_game, 1261, 0x65},
    {chat_line_game, 1262, 0x6c},
    {chat_line_game, 1263, 0x66},
    {chat_line_game, 1264, 0x00},
    {chat_line_game, 1558, 0x34},
    {chat_line_game, 1559, 0x12},
    {chat_line_game, 1560, 0xab},
    {chat_line_game, 1561, 0x89},
    {chat_line_game, 1562, 0x31},
    {chat_line_game, 1563, 0x87},
    {chat_line_game, 1564, 0x03},
    {chat_line_game, 1565, 0xaa},
    {chat_line_game, 12394, 0x05},
    {chat_line_game, 8910, 0x73},
    {chat_line_game, 8911, 0x79},
    {chat_line_game, 8912, 0x73},
    {chat_line_game, 8913, 0x74},
    {chat_line_game, 8914, 0x65},
    {chat_line_game, 8915, 0x6d},
    {chat_line_game, 8916, 0x00},
    {chat_line_game, 9208, 0x34},
    {chat_line_game, 9209, 0x12},
    {chat_line_game, 9210, 0xab},
    {chat_line_game, 9211, 0x89},
    {chat_line_game, 9212, 0x31},
    {chat_line_game, 9213, 0x87},
    {chat_line_game, 9214, 0x0a},
    {chat_line_game, 9215, 0xaa},
    {chat_line_game, 12394, 0x00},
    {chat_line_game, 12396, 0x01},
    {chat_line_game, 8604, 0x6c},
    {chat_line_game, 8605, 0x61},
    {chat_line_game, 8606, 0x73},
    {chat_line_game, 8607, 0x74},
    {chat_line_game, 8608, 0x20},
    {chat_line_game, 8609, 0x72},
    {chat_line_game, 8610, 0x65},
    {chat_line_game, 8611, 0x61},
    {chat_line_game, 8612, 0x64},
    {chat_line_game, 8613, 0x00},
    {chat_line_game, 8902, 0x34},
    {chat_line_game, 8903, 0x12},
    {chat_line_game, 8904, 0xab},
    {chat_line_game, 8905, 0x89},
    {chat_line_game, 8906, 0x31},
    {chat_line_game, 8907, 0x87},
    {chat_line_game, 8908, 0x02},
    {chat_line_game, 8909, 0xaf},
    {chat_line_game, 12394, 0x1d},
    {chat_line_game, 12396, 0x00},
    {chat_line_game, 8910, 0x77},
    {chat_line_game, 8911, 0x72},
    {chat_line_game, 8912, 0x61},
    {chat_line_game, 8913, 0x70},
    {chat_line_game, 8914, 0x00},
    {chat_line_game, 9208, 0x34},
    {chat_line_game, 9209, 0x12},
    {chat_line_game, 9210, 0xab},
    {chat_line_game, 9211, 0x89},
    {chat_line_game, 9212, 0x31},
    {chat_line_game, 9213, 0x87},
    {chat_line_game, 9214, 0x09},
    {chat_line_game, 9215, 0xa0},
    {chat_line_game, 12394, 0x00},
    {chat_line_game, 1260, 0x78},
    {chat_line_game, 1261, 0x78},
    {chat_line_game, 1262, 0x78},
    {chat_line_game, 1263, 0x78},
    {chat_line_game, 1264, 0x78},
    {chat_line_game, 1265, 0x78},
    {chat_line_game, 1266, 0x78},
    {chat_line_game, 1267, 0x78},
    {chat_line_game, 1268, 0x78},
    {chat_line_game, 1269, 0x78},
    {chat_line_game, 1270, 0x78},
    {chat_line_game, 1271, 0x78},
    {chat_line_game, 1272, 0x78},
    {chat_line_game, 1273, 0x78},
    {chat_line_game, 1274, 0x78},
    {chat_line_game, 1275, 0x78},
    {chat_line_game, 1276, 0x78},
    {chat_line_game, 1277, 0x78},
    {chat_line_game, 1278, 0x78},
    {chat_line_game, 1279, 0x78},
    {chat_line_game, 1280, 0x78},
    {chat_line_game, 1281, 0x78},
    {chat_line_game, 1282, 0x78},
    {chat_line_game, 1283, 0x78},
    {chat_line_game, 1284, 0x78},
    {chat_line_game, 1285, 0x78},
    {chat_line_game, 1286, 0x78},
    {chat_line_game, 1287, 0x78},
    {chat_line_game, 1288, 0x78},
    {chat_line_game, 1289, 0x78},
    {chat_line_game, 1290, 0x78},
    {chat_line_game, 1291, 0x78},
    {chat_line_game, 1292, 0x78},
    {chat_line_game, 1293, 0x78},
    {chat_line_game, 1294, 0x78},
    {chat_line_game, 1295, 0x78},
    {chat_line_game, 1296, 0x78},
    {chat_line_game, 1297, 0x78},
    {chat_line_game, 1298, 0x78},
    {chat_line_game, 1299, 0x78},
    {chat_line_game, 1300, 0x78},
    {chat_line_game, 1301, 0x78},
    {chat_line_game, 1302, 0x78},
    {chat_line_game, 1303, 0x78},
    {chat_line_game, 1304, 0x78},
    {chat_line_game, 1305, 0x78},
    {chat_line_game, 1306, 0x78},
    {chat_line_game, 1307, 0x78},
    {chat_line_game, 1308, 0x78},
    {chat_line_game, 1309, 0x78},
    {chat_line_game, 1310, 0x78},
    {chat_line_game, 1311, 0x78},
    {chat_line_game, 1312, 0x78},
    {chat_line_game, 1313, 0x78},
    {chat_line_game, 1314, 0x78},
    {chat_line_game, 1315, 0x78},
    {chat_line_game, 1316, 0x78},
    {chat_line_game, 1317, 0x78},
    {chat_line_game, 1318, 0x78},
    {chat_line_game, 1319, 0x78},
    {chat_line_game, 1320, 0x78},
    {chat_line_game, 1321, 0x78},
    {chat_line_game, 1322, 0x78},
    {chat_line_game, 1323, 0x78},
    {chat_line_game, 1324, 0x78},
    {chat_line_game, 1325, 0x78},
    {chat_line_game, 1326, 0x78},
    {chat_line_game, 1327, 0x78},
    {chat_line_game, 1328, 0x78},
    {chat_line_game, 1329, 0x78},
    {chat_line_game, 1330, 0x78},
    {chat_line_game, 1331, 0x78},
    {chat_line_game, 1332, 0x78},
    {chat_line_game, 1333, 0x78},
    {chat_line_game, 1334, 0x78},
    {chat_line_game, 1335, 0x78},
    {chat_line_game, 1336, 0x78},
    {chat_line_game, 1337, 0x78},
    {chat_line_game, 1338, 0x78},
    {chat_line_game, 1339, 0x78},
    {chat_line_game, 1340, 0x78},
    {chat_line_game, 1341, 0x78},
    {chat_line_game, 1342, 0x78},
    {chat_line_game, 1343, 0x78},
    {chat_line_game, 1344, 0x78},
    {chat_line_game, 1345, 0x78},
    {chat_line_game, 1346, 0x78},
    {chat_line_game, 1347, 0x78},
    {chat_line_game, 1348, 0x78},
    {chat_line_game, 1349, 0x78},
    {chat_line_game, 1350, 0x78},
    {chat_line_game, 1351, 0x78},
    {chat_line_game, 1352, 0x78},
    {chat_line_game, 1353, 0x78},
    {chat_line_game, 1354, 0x78},
    {chat_line_game, 1355, 0x78},
    {chat_line_game, 1356, 0x78},
    {chat_line_game, 1357, 0x78},
    {chat_line_game, 1358, 0x78},
    {chat_line_game, 1359, 0x78},
    {chat_line_game, 1360, 0x78},
    {chat_line_game, 1361, 0x78},
    {chat_line_game, 1362, 0x78},
    {chat_line_game, 1363, 0x78},
    {chat_line_game, 1364, 0x78},
    {chat_line_game, 1365, 0x78},
    {chat_line_game, 1366, 0x78},
    {chat_line_game, 1367, 0x78},
    {chat_line_game, 1368, 0x78},
    {chat_line_game, 1369, 0x78},
    {chat_line_game, 1370, 0x78},
    {chat_line_game, 1371, 0x78},
    {chat_line_game, 1372, 0x78},
    {chat_line_game, 1373, 0x78},
    {chat_line_game, 1374, 0x78},
    {chat_line_game, 1375, 0x78},
    {chat_line_game, 1376, 0x78},
    {chat_line_game, 1377, 0x78},
    {chat_line_game, 1378, 0x78},
    {chat_line_game, 1379, 0x78},
    {chat_line_game, 1380, 0x78},
    {chat_line_game, 1381, 0x78},
    {chat_line_game, 1382, 0x78},
    {chat_line_game, 1383, 0x78},
    {chat_line_game, 1384, 0x78},
    {chat_line_game, 1385, 0x78},
    {chat_line_game, 1386, 0x78},
    {chat_line_game, 1387, 0x78},
    {chat_line_game, 1388, 0x78},
    {chat_line_game, 1389, 0x78},
    {chat_line_game, 1390, 0x78},
    {chat_line_game, 1391, 0x78},
    {chat_line_game, 1392, 0x78},
    {chat_line_game, 1393, 0x78},
    {chat_line_game, 1394, 0x78},
    {chat_line_game, 1395, 0x78},
    {chat_line_game, 1396, 0x78},
    {chat_line_game, 1397, 0x78},
    {chat_line_game, 1398, 0x78},
    {chat_line_game, 1399, 0x78},
    {chat_line_game, 1400, 0x78},
    {chat_line_game, 1401, 0x78},
    {chat_line_game, 1402, 0x78},
    {chat_line_game, 1403, 0x78},
    {chat_line_game, 1404, 0x78},
    {chat_line_game, 1405, 0x78},
    {chat_line_game, 1406, 0x78},
    {chat_line_game, 1407, 0x78},
    {chat_line_game, 1408, 0x78},
    {chat_line_game, 1409, 0x78},
    {chat_line_game, 1410, 0x78},
    {chat_line_game, 1411, 0x78},
    {chat_line_game, 1412, 0x78},
    {chat_line_game, 1413, 0x78},
    {chat_line_game, 1414, 0x78},
    {chat_line_game, 1415, 0x78},
    {chat_line_game, 1416, 0x78},
    {chat_line_game, 1417, 0x78},
    {chat_line_game, 1418, 0x78},
    {chat_line_game, 1419, 0x78},
    {chat_line_game, 1420, 0x78},
    {chat_line_game, 1421, 0x78},
    {chat_line_game, 1422, 0x78},
    {chat_line_game, 1423, 0x78},
    {chat_line_game, 1424, 0x78},
    {chat_line_game, 1425, 0x78},
    {chat_line_game, 1426, 0x78},
    {chat_line_game, 1427, 0x78},
    {chat_line_game, 1428, 0x78},
    {chat_line_game, 1429, 0x78},
    {chat_line_game, 1430, 0x78},
    {chat_line_game, 1431, 0x78},
    {chat_line_game, 1432, 0x78},
    {chat_line_game, 1433, 0x78},
    {chat_line_game, 1434, 0x78},
    {chat_line_game, 1435, 0x78},
    {chat_line_game, 1436, 0x78},
    {chat_line_game, 1437, 0x78},
    {chat_line_game, 1438, 0x78},
    {chat_line_game, 1439, 0x78},
    {chat_line_game, 1440, 0x78},
    {chat_line_game, 1441, 0x78},
    {chat_line_game, 1442, 0x78},
    {chat_line_game, 1443, 0x78},
    {chat_line_game, 1444, 0x78},
    {chat_line_game, 1445, 0x78},
    {chat_line_game, 1446, 0x78},
    {chat_line_game, 1447, 0x78},
    {chat_line_game, 1448, 0x78},
    {chat_line_game, 1449, 0x78},
    {chat_line_game, 1450, 0x78},
    {chat_line_game, 1451, 0x78},
    {chat_line_game, 1452, 0x78},
    {chat_line_game, 1453, 0x78},
    {chat_line_game, 1454, 0x78},
    {chat_line_game, 1455, 0x78},
    {chat_line_game, 1456, 0x78},
    {chat_line_game, 1457, 0x78},
    {chat_line_game, 1458, 0x78},
    {chat_line_game, 1459, 0x78},
    {chat_line_game, 1460, 0x78},
    {chat_line_game, 1461, 0x78},
    {chat_line_game, 1462, 0x78},
    {chat_line_game, 1463, 0x78},
    {chat_line_game, 1464, 0x78},
    {chat_line_game, 1465, 0x78},
    {chat_line_game, 1466, 0x78},
    {chat_line_game, 1467, 0x78},
    {chat_line_game, 1468, 0x78},
    {chat_line_game, 1469, 0x78},
    {chat_line_game, 1470, 0x78},
    {chat_line_game, 1471, 0x78},
    {chat_line_game, 1472, 0x78},
    {chat_line_game, 1473, 0x78},
    {chat_line_game, 1474, 0x78},
    {chat_line_game, 1475, 0x78},
    {chat_line_game, 1476, 0x78},
    {chat_line_game, 1477, 0x78},
    {chat_line_game, 1478, 0x78},
    {chat_line_game, 1479, 0x78},
    {chat_line_game, 1480, 0x78},
    {chat_line_game, 1481, 0x78},
    {chat_line_game, 1482, 0x78},
    {chat_line_game, 1483, 0x78},
    {chat_line_game, 1484, 0x78},
    {chat_line_game, 1485, 0x78},
    {chat_line_game, 1486, 0x78},
    {chat_line_game, 1487, 0x78},
    {chat_line_game, 1488, 0x78},
    {chat_line_game, 1489, 0x78},
    {chat_line_game, 1490, 0x78},
    {chat_line_game, 1491, 0x78},
    {chat_line_game, 1492, 0x78},
    {chat_line_game, 1493, 0x78},
    {chat_line_game, 1494, 0x78},
    {chat_line_game, 1495, 0x78},
    {chat_line_game, 1496, 0x78},
    {chat_line_game, 1497, 0x78},
    {chat_line_game, 1498, 0x78},
    {chat_line_game, 1499, 0x78},
    {chat_line_game, 1500, 0x78},
    {chat_line_game, 1501, 0x78},
    {chat_line_game, 1502, 0x78},
    {chat_line_game, 1503, 0x78},
    {chat_line_game, 1504, 0x78},
    {chat_line_game, 1505, 0x78},
    {chat_line_game, 1506, 0x78},
    {chat_line_game, 1507, 0x78},
    {chat_line_game, 1508, 0x78},
    {chat_line_game, 1509, 0x78},
    {chat_line_game, 1510, 0x78},
    {chat_line_game, 1511, 0x78},
    {chat_line_game, 1512, 0x78},
    {chat_line_game, 1513, 0x78},
    {chat_line_game, 1514, 0x78},
    {chat_line_game, 1515, 0x78},
    {chat_line_game, 1516, 0x78},
    {chat_line_game, 1517, 0x78},
    {chat_line_game, 1518, 0x78},
    {chat_line_game, 1519, 0x78},
    {chat_line_game, 1520, 0x78},
    {chat_line_game, 1521, 0x78},
    {chat_line_game, 1522, 0x78},
    {chat_line_game, 1523, 0x78},
    {chat_line_game, 1524, 0x78},
    {chat_line_game, 1525, 0x78},
    {chat_line_game, 1526, 0x78},
    {chat_line_game, 1527, 0x78},
    {chat_line_game, 1528, 0x78},
    {chat_line_game, 1529, 0x78},
    {chat_line_game, 1530, 0x78},
    {chat_line_game, 1531, 0x78},
    {chat_line_game, 1532, 0x78},
    {chat_line_game, 1533, 0x78},
    {chat_line_game, 1534, 0x78},
    {chat_line_game, 1535, 0x78},
    {chat_line_game, 1536, 0x78},
    {chat_line_game, 1537, 0x78},
    {chat_line_game, 1538, 0x78},
    {chat_line_game, 1539, 0x78},
    {chat_line_game, 1540, 0x78},
    {chat_line_game, 1541, 0x78},
    {chat_line_game, 1542, 0x78},
    {chat_line_game, 1543, 0x78},
    {chat_line_game, 1544, 0x78},
    {chat_line_game, 1545, 0x78},
    {chat_line_game, 1546, 0x78},
    {chat_line_game, 1547, 0x78},
    {chat_line_game, 1548, 0x78},
    {chat_line_game, 1549, 0x78},
    {chat_line_game, 1550, 0x78},
    {chat_line_game, 1551, 0x78},
    {chat_line_game, 1552, 0x78},
    {chat_line_game, 1553, 0x78},
    {chat_line_game, 1554, 0x78},
    {chat_line_game, 1555, 0x78},
    {chat_line_game, 1556, 0x78},
    {chat_line_game, 1557, 0x00},
    {chat_line_game, 1558, 0x34},
    {chat_line_game, 1559, 0x12},
    {chat_line_game, 1560, 0xab},
    {chat_line_game, 1561, 0x89},
    {chat_line_game, 1562, 0x31},
    {chat_line_game, 1563, 0x87},
    {chat_line_game, 1564, 0xff},
    {chat_line_game, 1565, 0xaa},
    {chat_line_game, 12394, 0x05},
    {chat_line_game, 36, 0x68},
    {chat_line_game, 37, 0x69},
    {chat_line_game, 38, 0x00},
    {chat_line_game, 334, 0x00},
    {chat_line_game, 335, 0x00},
    {chat_line_game, 336, 0x00},
    {chat_line_game, 337, 0x00},
    {chat_line_game, 338, 0x00},
    {chat_line_game, 339, 0x00},
    {chat_line_game, 340, 0x00},
    {chat_line_game, 341, 0xa3},
    {chat_line_game, 12394, 0x01},
    {chat_line_game, 12396, 0x02},
};
enum ChatLineCalled : uint8_t { chat_line_calls_copy, chat_line_calls_sound, chat_line_calls_lock, chat_line_calls_enter, chat_line_calls_find, chat_line_calls_present, chat_line_calls_leave };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ChatLineCall {
    ChatLineCalled called{};
    uint8_t argument_count{};
    ChatLineRef arguments[4]{};
    ChatLineRef result{};
};
inline constexpr ChatLineCall chat_line_calls[] = {
    {chat_line_calls_copy, 3, {{chat_line_game, 1260}, {chat_line_source, 0}, {-1, 298}}, {-1, 0}},
    {chat_line_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {chat_line_calls_copy, 3, {{chat_line_game, 1260}, {chat_line_source, 0}, {-1, 298}}, {-1, 0}},
    {chat_line_calls_lock, 0, {}, {-1, 91}},
    {chat_line_calls_enter, 1, {{-1, 91}}, {-1, 0}},
    {chat_line_calls_find, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {chat_line_calls_lock, 0, {}, {-1, 91}},
    {chat_line_calls_leave, 1, {{-1, 91}}, {-1, 0}},
    {chat_line_calls_copy, 3, {{chat_line_game, 8910}, {chat_line_source, 0}, {-1, 298}}, {-1, 0}},
    {chat_line_calls_lock, 0, {}, {-1, 91}},
    {chat_line_calls_enter, 1, {{-1, 91}}, {-1, 0}},
    {chat_line_calls_find, 2, {{-3, 0}, {-3, 0}}, {-1, 135}},
    {chat_line_calls_present, 3, {{-1, 135}, {chat_line_source, 0}, {-1, 10}}, {-1, 0}},
    {chat_line_calls_lock, 0, {}, {-1, 91}},
    {chat_line_calls_leave, 1, {{-1, 91}}, {-1, 0}},
    {chat_line_calls_copy, 3, {{chat_line_game, 8604}, {chat_line_source, 0}, {-1, 298}}, {-1, 0}},
    {chat_line_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {chat_line_calls_lock, 0, {}, {-1, 91}},
    {chat_line_calls_enter, 1, {{-1, 91}}, {-1, 0}},
    {chat_line_calls_find, 2, {{-3, 0}, {-3, 0}}, {-1, 136}},
    {chat_line_calls_present, 3, {{-1, 136}, {chat_line_source, 0}, {-1, 2}}, {-1, 0}},
    {chat_line_calls_lock, 0, {}, {-1, 91}},
    {chat_line_calls_leave, 1, {{-1, 91}}, {-1, 0}},
    {chat_line_calls_copy, 3, {{chat_line_game, 8910}, {chat_line_source, 0}, {-1, 298}}, {-1, 0}},
    {chat_line_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {chat_line_calls_copy, 3, {{chat_line_game, 1260}, {chat_line_source, 0}, {-1, 298}}, {-1, 0}},
    {chat_line_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {chat_line_calls_lock, 0, {}, {-1, 91}},
    {chat_line_calls_enter, 1, {{-1, 91}}, {-1, 0}},
    {chat_line_calls_find, 2, {{-3, 0}, {-3, 0}}, {-1, 212}},
    {chat_line_calls_present, 3, {{-1, 212}, {chat_line_source, 0}, {-1, 255}}, {-1, 0}},
    {chat_line_calls_lock, 0, {}, {-1, 91}},
    {chat_line_calls_leave, 1, {{-1, 91}}, {-1, 0}},
    {chat_line_calls_copy, 3, {{chat_line_game, 36}, {chat_line_source, 0}, {-1, 298}}, {-1, 0}},
    {chat_line_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
};
// End of reference cases gqyhmmmvpk.
// Reference cases, generated: set jjprymtxyx, 7 cases. Do not edit by hand.
enum VisitsBuffer : int8_t { visits_line, visits_game, visits_defs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VisitsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct VisitsCase {
    const char* name{};
    VisitsRef input{};
    VisitsRef line_words[5]{};
    int32_t line_count{};
    int32_t game_count{};
    VisitsRef game_types{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_y{};
    int32_t game_edge{};
    int32_t defs_right{};
    int32_t defs_left{};
    int32_t defs_tail{};
    int32_t defs_third{};
    VisitsRef match_ref{};
    /// Index into visits_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr VisitsCase visits_cases[] = {
    {"abc 9", {visits_line, 0}, {{visits_line, 512}, {visits_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 4, {visits_defs, 0}, 2097152, 55, 1048576, 80, 1048576, -1048576, 2097152, 0, {visits_game, 0}, 0, 9},
    {"abc 1", {visits_line, 0}, {{visits_line, 512}, {visits_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 4, {visits_defs, 0}, 2097152, 55, 1048576, 81, 1048576, -1048576, 2097152, 0, {visits_game, 0}, 9, 9},
    {"abc 10", {visits_line, 0}, {{visits_line, 512}, {visits_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 4, {visits_defs, 0}, 0, 55, 1048576, 64, 1048576, -1048576, 2097152, 0, {visits_game, 0}, 18, 4},
    {"abc 265", {visits_line, 0}, {{visits_line, 512}, {visits_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 4, {visits_defs, 0}, -1048576, 55, 1048576, 200, 1048576, -1048576, 2097152, 0, {visits_game, 0}, 22, 9},
    {"foo 1", {visits_line, 0}, {{visits_line, 512}, {visits_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 4, {visits_defs, 0}, 0, 55, 1048576, 100, 1048576, -1048576, 2097152, 0, {visits_game, 0}, 31, 4},
    {"abc", {visits_line, 0}, {{visits_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 4, {visits_defs, 0}, 0, 55, 1048576, 48, 1048575, -1048576, 2097152, 0, {visits_game, 0}, 35, 9},
    {"abc 5", {visits_line, 0}, {{visits_line, 512}, {visits_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 4, {visits_defs, 0}, 2097152, 55, 1048576, 80, 1048576, -524287, 2097152, 0, {visits_game, 0}, 44, 9},
};
enum VisitsCalled : uint8_t { visits_calls_height, visits_calls_place, visits_calls_open_file, visits_calls_match };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct VisitsCall {
    VisitsCalled called{};
    uint8_t argument_count{};
    VisitsRef arguments[10]{};
    VisitsRef result{};
};
inline constexpr VisitsCall visits_calls[] = {
    {visits_calls_match, 2, {{visits_defs, 708}, {visits_line, 512}}, {-1, 1}},
    {visits_calls_height, 2, {{visits_defs, 676}, {-1, 65538}}, {-1, 3}},
    {visits_calls_place, 10, {{-1, 9}, {-1, 1}, {-2, 0}, {-1, 196608}, {-1, 1048576}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {visits_calls_match, 2, {{visits_defs, 1384}, {visits_line, 512}}, {-1, 1}},
    {visits_calls_height, 2, {{visits_defs, 1352}, {-1, 720907}}, {-1, 3}},
    {visits_calls_place, 10, {{-1, 9}, {-1, 2}, {-1, 11534336}, {-1, 196608}, {-1, 11534336}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {visits_calls_match, 2, {{visits_defs, 2060}, {visits_line, 512}}, {-1, 1}},
    {visits_calls_height, 2, {{visits_defs, 2028}, {-1, 1376266}}, {-1, 3}},
    {visits_calls_place, 10, {{-1, 9}, {-1, 3}, {-1, 10485760}, {-1, 196608}, {-1, 22020096}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {visits_calls_match, 2, {{visits_defs, 708}, {visits_line, 512}}, {-1, 1}},
    {visits_calls_height, 2, {{visits_defs, 676}, {-1, 65538}}, {-1, 3}},
    {visits_calls_place, 10, {{-1, 1}, {-1, 1}, {-2, 0}, {-1, 196608}, {-1, 1048576}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {visits_calls_match, 2, {{visits_defs, 1384}, {visits_line, 512}}, {-1, 1}},
    {visits_calls_height, 2, {{visits_defs, 1352}, {-1, 65542}}, {-1, 3}},
    {visits_calls_place, 10, {{-1, 1}, {-1, 2}, {-3, 0}, {-1, 196608}, {-1, 1048576}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {visits_calls_match, 2, {{visits_defs, 2060}, {visits_line, 512}}, {-1, 1}},
    {visits_calls_height, 2, {{visits_defs, 2028}, {-1, 720906}}, {-1, 3}},
    {visits_calls_place, 10, {{-1, 1}, {-1, 3}, {-1, 10485760}, {-1, 196608}, {-1, 11534336}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {visits_calls_match, 2, {{visits_defs, 708}, {visits_line, 512}}, {-1, 1}},
    {visits_calls_match, 2, {{visits_defs, 1384}, {visits_line, 512}}, {-1, 1}},
    {visits_calls_match, 2, {{visits_defs, 2060}, {visits_line, 512}}, {-1, 1}},
    {visits_calls_open_file, 1, {{-2, 0}}, {-1, 0}},
    {visits_calls_match, 2, {{visits_defs, 708}, {visits_line, 512}}, {-1, 1}},
    {visits_calls_height, 2, {{visits_defs, 676}, {-1, 131071}}, {-1, 3}},
    {visits_calls_place, 10, {{-1, 265}, {-1, 1}, {-1, 4293918720}, {-1, 196608}, {-1, 1048576}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {visits_calls_match, 2, {{visits_defs, 1384}, {visits_line, 512}}, {-1, 1}},
    {visits_calls_height, 2, {{visits_defs, 1352}, {-1, 65539}}, {-1, 3}},
    {visits_calls_place, 10, {{-1, 265}, {-1, 2}, {-1, 3145728}, {-1, 196608}, {-1, 1048576}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {visits_calls_match, 2, {{visits_defs, 2060}, {visits_line, 512}}, {-1, 1}},
    {visits_calls_height, 2, {{visits_defs, 2028}, {-1, 65543}}, {-1, 3}},
    {visits_calls_place, 10, {{-1, 265}, {-1, 3}, {-1, 7340032}, {-1, 196608}, {-1, 1048576}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {visits_calls_match, 2, {{visits_defs, 708}, {visits_line, 512}}, {-1, 0}},
    {visits_calls_match, 2, {{visits_defs, 1384}, {visits_line, 512}}, {-1, 0}},
    {visits_calls_match, 2, {{visits_defs, 2060}, {visits_line, 512}}, {-1, 0}},
    {visits_calls_open_file, 1, {{-2, 0}}, {-1, 0}},
    {visits_calls_match, 2, {{visits_defs, 708}, {visits_line, 512}}, {-1, 1}},
    {visits_calls_height, 2, {{visits_defs, 676}, {-1, 65536}}, {-1, 3}},
    {visits_calls_place, 10, {{-1, 0}, {-1, 1}, {-1, 0}, {-1, 196608}, {-1, 1048576}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {visits_calls_match, 2, {{visits_defs, 1384}, {visits_line, 512}}, {-1, 1}},
    {visits_calls_height, 2, {{visits_defs, 1352}, {-1, 65540}}, {-1, 3}},
    {visits_calls_place, 10, {{-1, 0}, {-1, 2}, {-3, 0}, {-1, 196608}, {-1, 1048576}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {visits_calls_match, 2, {{visits_defs, 2060}, {visits_line, 512}}, {-1, 1}},
    {visits_calls_height, 2, {{visits_defs, 2028}, {-1, 720906}}, {-1, 3}},
    {visits_calls_place, 10, {{-1, 0}, {-1, 3}, {-1, 10485760}, {-1, 196608}, {-1, 11534336}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {visits_calls_match, 2, {{visits_defs, 708}, {visits_line, 512}}, {-1, 1}},
    {visits_calls_height, 2, {{visits_defs, 676}, {-1, 65538}}, {-1, 3}},
    {visits_calls_place, 10, {{-1, 5}, {-1, 1}, {-2, 0}, {-1, 196608}, {-1, 1048576}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {visits_calls_match, 2, {{visits_defs, 1384}, {visits_line, 512}}, {-1, 1}},
    {visits_calls_height, 2, {{visits_defs, 1352}, {-1, 720906}}, {-1, 3}},
    {visits_calls_place, 10, {{-1, 5}, {-1, 2}, {-1, 10485760}, {-1, 196608}, {-1, 11534336}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {visits_calls_match, 2, {{visits_defs, 2060}, {visits_line, 512}}, {-1, 1}},
    {visits_calls_height, 2, {{visits_defs, 2028}, {-1, 1376266}}, {-1, 3}},
    {visits_calls_place, 10, {{-1, 5}, {-1, 3}, {-1, 10485760}, {-1, 196608}, {-1, 22020096}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases jjprymtxyx.
// Reference cases, generated: set wwrjrjvynh, 3 cases. Do not edit by hand.
enum AnnouncementsBuffer : int8_t { announcements_line, announcements_selected, announcements_seat, announcements_names };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AnnouncementsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AnnouncementsCase {
    const char* name{};
    AnnouncementsRef input{};
    AnnouncementsRef line_words[5]{};
    int32_t line_count{};
    AnnouncementsRef selected_units[2]{};
    uint16_t selected_first{};
    uint16_t selected_second{};
    AnnouncementsRef selected_owner{};
    AnnouncementsRef selected_another{};
    uint32_t seat_id{};
    /// Index into announcements_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into announcements_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AnnouncementsCase announcements_cases[] = {
    {"name", {announcements_line, 0}, {{announcements_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {{announcements_selected, 16}, {announcements_selected, 328}}, 1u, 2u, {announcements_seat, 0}, {announcements_seat, 0}, 87u, 0, 0, 0, 6},
    {"name Sea Hawk", {announcements_line, 0}, {{announcements_line, 512}, {announcements_line, 517}, {announcements_line, 521}, {-1, 0}, {-1, 0}}, 3, {{announcements_selected, 16}, {announcements_selected, 328}}, 1u, 2u, {announcements_seat, 0}, {announcements_seat, 0}, 87u, 0, 16, 6, 6},
    {"name abc def ghi", {announcements_line, 0}, {{announcements_line, 512}, {announcements_line, 517}, {announcements_line, 521}, {announcements_line, 525}, {-1, 0}}, 4, {{announcements_selected, 16}, {announcements_selected, 328}}, 1u, 2u, {announcements_seat, 0}, {announcements_seat, 0}, 87u, 16, 22, 12, 6},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AnnouncementsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AnnouncementsChange announcements_changes[] = {
    {announcements_names, 0, 0x53},
    {announcements_names, 1, 0x65},
    {announcements_names, 2, 0x61},
    {announcements_names, 3, 0x20},
    {announcements_names, 4, 0x48},
    {announcements_names, 5, 0x61},
    {announcements_names, 6, 0x77},
    {announcements_names, 7, 0x6b},
    {announcements_names, 32, 0x53},
    {announcements_names, 33, 0x65},
    {announcements_names, 34, 0x61},
    {announcements_names, 35, 0x20},
    {announcements_names, 36, 0x48},
    {announcements_names, 37, 0x61},
    {announcements_names, 38, 0x77},
    {announcements_names, 39, 0x6b},
    {announcements_names, 0, 0x61},
    {announcements_names, 1, 0x62},
    {announcements_names, 2, 0x63},
    {announcements_names, 3, 0x20},
    {announcements_names, 4, 0x64},
    {announcements_names, 5, 0x65},
    {announcements_names, 6, 0x66},
    {announcements_names, 7, 0x20},
    {announcements_names, 8, 0x67},
    {announcements_names, 9, 0x68},
    {announcements_names, 10, 0x69},
    {announcements_names, 32, 0x61},
    {announcements_names, 33, 0x62},
    {announcements_names, 34, 0x63},
    {announcements_names, 35, 0x20},
    {announcements_names, 36, 0x64},
    {announcements_names, 37, 0x65},
    {announcements_names, 38, 0x66},
    {announcements_names, 39, 0x20},
    {announcements_names, 40, 0x67},
    {announcements_names, 41, 0x68},
    {announcements_names, 42, 0x69},
};
enum AnnouncementsCalled : uint8_t { announcements_calls_collect, announcements_calls_allocate, announcements_calls_release, announcements_calls_broadcast };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AnnouncementsCall {
    AnnouncementsCalled called{};
    uint8_t argument_count{};
    AnnouncementsRef arguments[3]{};
    AnnouncementsRef result{};
};
inline constexpr AnnouncementsCall announcements_calls[] = {
    {announcements_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {announcements_calls_allocate, 2, {{-3, 0}, {-1, 1}}, {announcements_names, 0}},
    {announcements_calls_broadcast, 3, {{-1, 87}, {-2, 0}, {-1, 35}}, {-1, 1}},
    {announcements_calls_allocate, 2, {{-3, 0}, {-1, 1}}, {announcements_names, 32}},
    {announcements_calls_broadcast, 3, {{-1, 87}, {-2, 0}, {-1, 35}}, {-1, 1}},
    {announcements_calls_release, 1, {{announcements_selected, 0}}, {-1, 0}},
    {announcements_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {announcements_calls_allocate, 2, {{-3, 0}, {-1, 9}}, {announcements_names, 0}},
    {announcements_calls_broadcast, 3, {{-1, 87}, {-2, 0}, {-1, 35}}, {-1, 1}},
    {announcements_calls_allocate, 2, {{-3, 0}, {-1, 9}}, {announcements_names, 32}},
    {announcements_calls_broadcast, 3, {{-1, 87}, {-2, 0}, {-1, 35}}, {-1, 1}},
    {announcements_calls_release, 1, {{announcements_selected, 0}}, {-1, 0}},
    {announcements_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {announcements_calls_allocate, 2, {{-3, 0}, {-1, 12}}, {announcements_names, 0}},
    {announcements_calls_broadcast, 3, {{-1, 87}, {-2, 0}, {-1, 35}}, {-1, 1}},
    {announcements_calls_allocate, 2, {{-3, 0}, {-1, 12}}, {announcements_names, 32}},
    {announcements_calls_broadcast, 3, {{-1, 87}, {-2, 0}, {-1, 35}}, {-1, 1}},
    {announcements_calls_release, 1, {{announcements_selected, 0}}, {-1, 0}},
};
// End of reference cases wwrjrjvynh.
// Reference cases, generated: set yktshttpjr, 4 cases. Do not edit by hand.
enum AiLimitBuffer : int8_t { ai_limit_line, ai_limit_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AiLimitRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AiLimitCase {
    const char* name{};
    AiLimitRef input{};
    AiLimitRef line_words[5]{};
    int32_t line_count{};
    int32_t game_start{};
    int32_t game_squad{};
    uint8_t game_kind{};
    int32_t game_last{};
    int32_t game_last_group{};
    uint8_t game_last_kind{};
    int32_t game_middle{};
    int32_t game_middle_group{};
    uint8_t game_middle_kind{};
    AiLimitRef match_ref{};
    int32_t enabled{};
    bool enabled_written{};
    int32_t enabled_after{};
    /// Index into ai_limit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AiLimitCase ai_limit_cases[] = {
    {"set name -3.25", {ai_limit_line, 0}, {{ai_limit_line, 512}, {ai_limit_line, 516}, {ai_limit_line, 521}, {-1, 0}, {-1, 0}}, 3, 1, 0, 2u, 1, 77, 2u, 1, 5, 1u, {ai_limit_game, 0}, 1, false, 0, 0, 3},
    {"set", {ai_limit_line, 0}, {{ai_limit_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 1, 0, 2u, 1, 77, 2u, 1, 5, 1u, {ai_limit_game, 0}, 0, false, 0, 3, 0},
    {"set name 2", {ai_limit_line, 0}, {{ai_limit_line, 512}, {ai_limit_line, 516}, {ai_limit_line, 521}, {-1, 0}, {-1, 0}}, 3, 1, 0, 2u, 1, 77, 2u, 1, 5, 1u, {ai_limit_game, 0}, 1, false, 0, 3, 3},
    {"set name", {ai_limit_line, 0}, {{ai_limit_line, 512}, {ai_limit_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 1, 20, 2u, 0, 0, 0u, 0, 0, 0u, {ai_limit_game, 0}, 1, false, 0, 6, 2},
};
enum AiLimitCalled : uint8_t { ai_limit_calls_parse, ai_limit_calls_apply };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AiLimitCall {
    AiLimitCalled called{};
    uint8_t argument_count{};
    AiLimitRef arguments[4]{};
    AiLimitRef result{};
};
inline constexpr AiLimitCall ai_limit_calls[] = {
    {ai_limit_calls_parse, 3, {{-2, 0}, {ai_limit_line, 516}, {-2, 0}}, {-1, 0}},
    {ai_limit_calls_apply, 4, {{-1, 0}, {-2, 0}, {-1, 4294967293}, {-1, 1}}, {-1, 0}},
    {ai_limit_calls_apply, 4, {{-1, 9}, {-2, 0}, {-1, 4294967293}, {-1, 1}}, {-1, 0}},
    {ai_limit_calls_parse, 3, {{-2, 0}, {ai_limit_line, 516}, {-2, 0}}, {-1, 0}},
    {ai_limit_calls_apply, 4, {{-1, 0}, {-2, 0}, {-1, 2}, {-1, 1}}, {-1, 0}},
    {ai_limit_calls_apply, 4, {{-1, 9}, {-2, 0}, {-1, 2}, {-1, 1}}, {-1, 0}},
    {ai_limit_calls_parse, 3, {{-2, 0}, {ai_limit_line, 516}, {-2, 0}}, {-1, 0}},
    {ai_limit_calls_apply, 4, {{-1, 0}, {-2, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases yktshttpjr.

// Reference cases, generated: set hmqjhshwkv, 1 case. Do not edit by hand.
enum InitialWeightBuffer : int8_t { initial_weight_line, initial_weight_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InitialWeightRef {
    int8_t buffer{};
    int64_t offset{};
};
struct InitialWeightCase {
    const char* name{};
    InitialWeightRef command{};
    InitialWeightRef line_words[3]{};
    int32_t line_count{};
    int32_t game_start{};
    int32_t game_squad{};
    uint8_t game_kind{};
    int32_t game_middle{};
    int32_t game_middle_group{};
    uint8_t game_middle_kind{};
    int32_t game_last{};
    int32_t game_last_group{};
    uint8_t game_last_kind{};
    InitialWeightRef match_ref{};
    /// Index into initial_weight_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr InitialWeightCase initial_weight_cases[] = {
    {"weight TARCASTL 42", {initial_weight_line, 0}, {{initial_weight_line, 512}, {initial_weight_line, 519}, {initial_weight_line, 528}}, 3, 0, 0, 0u, 1, 2, 2u, 0, 0, 0u, {initial_weight_game, 0}, 0, 2},
};
enum InitialWeightCalled : uint8_t { initial_weight_calls_parse, initial_weight_calls_apply };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct InitialWeightCall {
    InitialWeightCalled called{};
    uint8_t argument_count{};
    InitialWeightRef arguments[4]{};
    InitialWeightRef result{};
};
inline constexpr InitialWeightCall initial_weight_calls[] = {
    {initial_weight_calls_parse, 3, {{-2, 0}, {initial_weight_line, 519}, {-2, 0}}, {-1, 0}},
    {initial_weight_calls_apply, 4, {{-1, 1}, {-2, 0}, {-1, 1109917696}, {-1, 1}}, {-1, 0}},
};
// End of reference cases hmqjhshwkv.

// Reference cases, generated: set rvqrkqmgkp, 1 case. Do not edit by hand.
enum InitialLimitBuffer : int8_t { initial_limit_line, initial_limit_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InitialLimitRef {
    int8_t buffer{};
    int64_t offset{};
};
struct InitialLimitCase {
    const char* name{};
    InitialLimitRef command{};
    InitialLimitRef line_words[3]{};
    int32_t line_count{};
    int32_t game_start{};
    int32_t game_squad{};
    uint8_t game_kind{};
    int32_t game_middle{};
    int32_t game_middle_group{};
    uint8_t game_middle_kind{};
    int32_t game_last{};
    int32_t game_last_group{};
    uint8_t game_last_kind{};
    InitialLimitRef match_ref{};
    /// Index into initial_limit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr InitialLimitCase initial_limit_cases[] = {
    {"limit TARCASTL 3", {initial_limit_line, 0}, {{initial_limit_line, 512}, {initial_limit_line, 518}, {initial_limit_line, 527}}, 3, 0, 0, 0u, 1, 2, 2u, 0, 0, 0u, {initial_limit_game, 0}, 0, 2},
};
enum InitialLimitCalled : uint8_t { initial_limit_calls_parse, initial_limit_calls_apply };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct InitialLimitCall {
    InitialLimitCalled called{};
    uint8_t argument_count{};
    InitialLimitRef arguments[4]{};
    InitialLimitRef result{};
};
inline constexpr InitialLimitCall initial_limit_calls[] = {
    {initial_limit_calls_parse, 3, {{-2, 0}, {initial_limit_line, 518}, {-2, 0}}, {-1, 0}},
    {initial_limit_calls_apply, 4, {{-1, 1}, {-2, 0}, {-1, 3}, {-1, 1}}, {-1, 0}},
};
// End of reference cases rvqrkqmgkp.
// Reference cases, generated: set ttqwvjygnp, 4 cases. Do not edit by hand.
enum AiWeightBuffer : int8_t { ai_weight_line, ai_weight_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AiWeightRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AiWeightCase {
    const char* name{};
    AiWeightRef input{};
    AiWeightRef line_words[5]{};
    int32_t line_count{};
    int32_t game_start{};
    int32_t game_squad{};
    uint8_t game_kind{};
    int32_t game_last{};
    int32_t game_last_group{};
    uint8_t game_last_kind{};
    int32_t game_middle{};
    int32_t game_middle_group{};
    uint8_t game_middle_kind{};
    AiWeightRef match_ref{};
    int32_t enabled{};
    bool enabled_written{};
    int32_t enabled_after{};
    /// Index into ai_weight_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AiWeightCase ai_weight_cases[] = {
    {"set name -3.25", {ai_weight_line, 0}, {{ai_weight_line, 512}, {ai_weight_line, 516}, {ai_weight_line, 521}, {-1, 0}, {-1, 0}}, 3, 1, 0, 2u, 1, 77, 2u, 1, 5, 1u, {ai_weight_game, 0}, 1, false, 0, 0, 3},
    {"set", {ai_weight_line, 0}, {{ai_weight_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 1, 0, 2u, 1, 77, 2u, 1, 5, 1u, {ai_weight_game, 0}, 0, false, 0, 3, 0},
    {"set name 2", {ai_weight_line, 0}, {{ai_weight_line, 512}, {ai_weight_line, 516}, {ai_weight_line, 521}, {-1, 0}, {-1, 0}}, 3, 1, 0, 2u, 1, 77, 2u, 1, 5, 1u, {ai_weight_game, 0}, 1, false, 0, 3, 3},
    {"set name", {ai_weight_line, 0}, {{ai_weight_line, 512}, {ai_weight_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 1, 20, 2u, 0, 0, 0u, 0, 0, 0u, {ai_weight_game, 0}, 1, false, 0, 6, 2},
};
enum AiWeightCalled : uint8_t { ai_weight_calls_parse, ai_weight_calls_apply };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AiWeightCall {
    AiWeightCalled called{};
    uint8_t argument_count{};
    AiWeightRef arguments[4]{};
    AiWeightRef result{};
};
inline constexpr AiWeightCall ai_weight_calls[] = {
    {ai_weight_calls_parse, 3, {{-2, 0}, {ai_weight_line, 516}, {-2, 0}}, {-1, 0}},
    {ai_weight_calls_apply, 4, {{-1, 1}, {-2, 0}, {-1, 3226468352}, {-1, 1}}, {-1, 0}},
    {ai_weight_calls_apply, 4, {{-1, 9}, {-2, 0}, {-1, 3226468352}, {-1, 1}}, {-1, 0}},
    {ai_weight_calls_parse, 3, {{-2, 0}, {ai_weight_line, 516}, {-2, 0}}, {-1, 0}},
    {ai_weight_calls_apply, 4, {{-1, 1}, {-2, 0}, {-1, 1073741824}, {-1, 1}}, {-1, 0}},
    {ai_weight_calls_apply, 4, {{-1, 9}, {-2, 0}, {-1, 1073741824}, {-1, 1}}, {-1, 0}},
    {ai_weight_calls_parse, 3, {{-2, 0}, {ai_weight_line, 516}, {-2, 0}}, {-1, 0}},
    {ai_weight_calls_apply, 4, {{-1, 0}, {-2, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases ttqwvjygnp.
// Reference cases, generated: set gvmwkzxwnv, 7 cases. Do not edit by hand.
enum AltBuffer : int8_t { alt_line, alt_root, alt_prefs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AltRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AltCase {
    const char* name{};
    AltRef input{};
    AltRef line_words[5]{};
    int32_t line_count{};
    AltRef root_settings{};
    AltRef prefs_table{};
    uint8_t prefs_flag{};
    AltRef options{};
    /// Index into alt_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into alt_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AltCase alt_cases[] = {
    {"alt", {alt_line, 0}, {{alt_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {alt_prefs, 0}, {alt_prefs, 16}, 0u, {alt_root, 0}, 0, 1, 0, 1},
    {"alt", {alt_line, 0}, {{alt_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {alt_prefs, 0}, {alt_prefs, 16}, 1u, {alt_root, 0}, 1, 1, 1, 1},
    {"alt 0", {alt_line, 0}, {{alt_line, 512}, {alt_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {alt_prefs, 0}, {alt_prefs, 16}, 0u, {alt_root, 0}, 2, 1, 2, 1},
    {"alt 1", {alt_line, 0}, {{alt_line, 512}, {alt_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {alt_prefs, 0}, {alt_prefs, 16}, 1u, {alt_root, 0}, 3, 1, 3, 1},
    {"alt 1", {alt_line, 0}, {{alt_line, 512}, {alt_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {alt_prefs, 0}, {alt_prefs, 16}, 0u, {alt_root, 0}, 4, 0, 4, 1},
    {"alt 0", {alt_line, 0}, {{alt_line, 512}, {alt_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {alt_prefs, 0}, {alt_prefs, 16}, 1u, {alt_root, 0}, 4, 0, 5, 1},
    {"alt 2 3", {alt_line, 0}, {{alt_line, 512}, {alt_line, 516}, {alt_line, 518}, {-1, 0}, {-1, 0}}, 3, {alt_prefs, 0}, {alt_prefs, 16}, 1u, {alt_root, 0}, 4, 1, 6, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AltChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AltChange alt_changes[] = {
    {alt_prefs, 6, 0x01},
    {alt_prefs, 6, 0x00},
    {alt_prefs, 6, 0x01},
    {alt_prefs, 6, 0x00},
    {alt_prefs, 6, 0x00},
};
enum AltCalled : uint8_t { alt_calls_apply };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AltCall {
    AltCalled called{};
    uint8_t argument_count{};
    AltRef arguments[3]{};
    AltRef result{};
};
inline constexpr AltCall alt_calls[] = {
    {alt_calls_apply, 3, {{alt_prefs, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {alt_calls_apply, 3, {{alt_prefs, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {alt_calls_apply, 3, {{alt_prefs, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {alt_calls_apply, 3, {{alt_prefs, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {alt_calls_apply, 3, {{alt_prefs, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {alt_calls_apply, 3, {{alt_prefs, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {alt_calls_apply, 3, {{alt_prefs, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases gvmwkzxwnv.
// Reference cases, generated: set gssgrnwxmx, 4 cases. Do not edit by hand.
enum BindBuffer : int8_t { bind_rows, bind_source, bind_storage };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BindRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BindCase {
    const char* name{};
    BindRef key{};
    int32_t handler{};
    int32_t mask{};
    BindRef rows_key{};
    BindRef rows_handler{};
    int32_t rows_mask{};
    BindRef begin{};
    BindRef end{};
    /// Index into bind_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bind_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BindCase bind_cases[] = {
    {"Alpha", {bind_source, 0}, 8, 99, {bind_rows, 48}, {-1, 15}, 19, {bind_rows, 0}, {bind_rows, 12}, 0, 2, 0, 2},
    {"alpha", {bind_source, 0}, 8, 99, {bind_rows, 48}, {-1, 15}, 19, {bind_rows, 0}, {bind_rows, 12}, 2, 2, 2, 3},
    {"Ab", {bind_source, 0}, 8, 99, {bind_rows, 48}, {-1, 15}, 19, {bind_rows, 0}, {bind_rows, 12}, 4, 2, 5, 3},
    {"Beta", {bind_source, 0}, 8, 99, {bind_rows, 48}, {-1, 15}, 19, {bind_rows, 0}, {bind_rows, 12}, 6, 2, 8, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BindChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BindChange bind_changes[] = {
    {bind_rows, 4, 0x08},
    {bind_rows, 8, 0x63},
    {bind_rows, 4, 0x08},
    {bind_rows, 8, 0x63},
    {bind_rows, 4, 0x08},
    {bind_rows, 8, 0x63},
    {bind_rows, 16, 0x08},
    {bind_rows, 20, 0x63},
};
enum BindCalled : uint8_t { bind_calls_allocate, bind_calls_insert, bind_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BindCall {
    BindCalled called{};
    uint8_t argument_count{};
    BindRef arguments[3]{};
    BindRef result{};
};
inline constexpr BindCall bind_calls[] = {
    {bind_calls_allocate, 1, {{-1, 10}}, {bind_storage, 0}},
    {bind_calls_release, 1, {{bind_storage, 0}}, {-1, 0}},
    {bind_calls_allocate, 1, {{-1, 10}}, {bind_storage, 0}},
    {bind_calls_insert, 3, {{bind_rows, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {bind_calls_release, 1, {{bind_storage, 0}}, {-1, 0}},
    {bind_calls_allocate, 1, {{-1, 7}}, {bind_storage, 0}},
    {bind_calls_insert, 3, {{bind_rows, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {bind_calls_release, 1, {{bind_storage, 0}}, {-1, 0}},
    {bind_calls_allocate, 1, {{-1, 9}}, {bind_storage, 0}},
    {bind_calls_insert, 3, {{bind_rows, 12}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {bind_calls_release, 1, {{bind_storage, 0}}, {-1, 0}},
};
// End of reference cases gssgrnwxmx.
// Reference cases, generated: set hhrtrvwzrg, 2 cases. Do not edit by hand.
enum ClearBuffer : int8_t { clear_line };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ClearCase {
    const char* name{};
    ClearRef input{};
    ClearRef line_words[5]{};
    int32_t line_count{};
    /// Index into clear_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ClearCase clear_cases[] = {
    {"abc def", {clear_line, 0}, {{clear_line, 512}, {clear_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0, 1},
    {"case 1", {clear_line, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 0, 1, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ClearChange clear_changes[] = {
    {clear_line, 640, 0x00},
};
// End of reference cases hhrtrvwzrg.
// Reference cases, generated: set vsszpnzqmv, 6 cases. Do not edit by hand.
enum ColorKeyBuffer : int8_t { color_key_line };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ColorKeyRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ColorKeyCase {
    const char* name{};
    ColorKeyRef input{};
    ColorKeyRef line_words[5]{};
    int32_t line_count{};
    uint8_t enabled{};
    bool enabled_written{};
    uint8_t enabled_after{};
    /// Index into color_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ColorKeyCase color_key_cases[] = {
    {"set", {color_key_line, 0}, {{color_key_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 9u, true, 0u, 0, 0},
    {"set", {color_key_line, 0}, {{color_key_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 0u, true, 1u, 0, 0},
    {"set OfF", {color_key_line, 0}, {{color_key_line, 512}, {color_key_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 9u, true, 0u, 0, 0},
    {"set on", {color_key_line, 0}, {{color_key_line, 512}, {color_key_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 9u, true, 1u, 0, 0},
    {"set x", {color_key_line, 0}, {{color_key_line, 512}, {color_key_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 9u, false, 0, 0, 1},
    {"set on off", {color_key_line, 0}, {{color_key_line, 512}, {color_key_line, 516}, {color_key_line, 519}, {-1, 0}, {-1, 0}}, 3, 9u, true, 1u, 1, 0},
};
enum ColorKeyCalled : uint8_t { color_key_calls_chat };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ColorKeyCall {
    ColorKeyCalled called{};
    uint8_t argument_count{};
    ColorKeyRef arguments[4]{};
    ColorKeyRef result{};
};
inline constexpr ColorKeyCall color_key_calls[] = {
    {color_key_calls_chat, 4, {{-3, 0}, {-1, 2}, {-1, 0}, {-1, 10}}, {-1, 0}},
};
// End of reference cases vsszpnzqmv.
// Reference cases, generated: set pxnpqxssrx, 4 cases. Do not edit by hand.
enum CompressionBuffer : int8_t { compression_line, compression_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CompressionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CompressionCase {
    const char* name{};
    CompressionRef input{};
    CompressionRef line_words[5]{};
    int32_t line_count{};
    uint8_t game_flags{};
    int32_t game_off{};
    CompressionRef match_ref{};
    /// Index into compression_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into compression_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CompressionCase compression_cases[] = {
    {"compress", {compression_line, 0}, {{compression_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 0u, 0, {compression_game, 0}, 0, 0, 0, 0},
    {"compress", {compression_line, 0}, {{compression_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 2u, 1, {compression_game, 0}, 0, 0, 0, 0},
    {"compress", {compression_line, 0}, {{compression_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 1u, 0, {compression_game, 0}, 0, 1, 0, 1},
    {"compress", {compression_line, 0}, {{compression_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 3u, 8, {compression_game, 0}, 1, 1, 1, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CompressionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CompressionChange compression_changes[] = {
    {compression_game, 97248, 0x01},
    {compression_game, 97248, 0x00},
};
enum CompressionCalled : uint8_t { compression_calls_chat };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CompressionCall {
    CompressionCalled called{};
    uint8_t argument_count{};
    CompressionRef arguments[4]{};
    CompressionRef result{};
};
inline constexpr CompressionCall compression_calls[] = {
    {compression_calls_chat, 4, {{-2, 0}, {-1, 2}, {-1, 0}, {-1, 10}}, {-1, 0}},
    {compression_calls_chat, 4, {{-2, 0}, {-1, 2}, {-1, 0}, {-1, 10}}, {-1, 0}},
};
// End of reference cases pxnpqxssrx.
// Reference cases, generated: set kqqmnwrxjg, 5 cases. Do not edit by hand.
enum ContourBuffer : int8_t { contour_line };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ContourRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ContourCase {
    const char* name{};
    ContourRef input{};
    ContourRef line_words[5]{};
    int32_t line_count{};
    int32_t first{};
    int32_t second{};
    bool first_written{};
    int32_t first_after{};
    bool second_written{};
    int32_t second_after{};
};
inline constexpr ContourCase contour_cases[] = {
    {"contour", {contour_line, 0}, {{contour_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 13, 13, true, 0, true, 192},
    {"contour -1.127 3.912", {contour_line, 0}, {{contour_line, 512}, {contour_line, 520}, {contour_line, 527}, {-1, 0}, {-1, 0}}, 3, 13, 13, true, -288, true, 1001},
    {"contour -0.001 16777217", {contour_line, 0}, {{contour_line, 512}, {contour_line, 520}, {contour_line, 527}, {-1, 0}, {-1, 0}}, 3, 13, 13, true, 0, true, 256},
    {"contour 0.75 -2.5", {contour_line, 0}, {{contour_line, 512}, {contour_line, 520}, {contour_line, 525}, {-1, 0}, {-1, 0}}, 3, 13, 13, true, 192, true, -640},
    {"contour 0.75 -2.5", {contour_line, 0}, {{contour_line, 512}, {contour_line, 520}, {contour_line, 525}, {-1, 0}, {-1, 0}}, 3, 192, -640, false, 0, false, 0},
};
// End of reference cases kqqmnwrxjg.
// Reference cases, generated: set ywphyjpjvn, 4 cases. Do not edit by hand.
enum DebugBuffer : int8_t { debug_line, debug_root, debug_prefs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DebugRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DebugCase {
    const char* name{};
    DebugRef input{};
    DebugRef line_words[5]{};
    int32_t line_count{};
    DebugRef root_settings{};
    uint8_t prefs_developer{};
    uint8_t prefs_breaks{};
    DebugRef options{};
};
inline constexpr DebugCase debug_cases[] = {
    {"break", {debug_line, 0}, {{debug_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {debug_prefs, 0}, 0u, 1u, {debug_root, 0}},
    {"break", {debug_line, 0}, {{debug_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {debug_prefs, 0}, 1u, 0u, {debug_root, 0}},
    {"break 4", {debug_line, 0}, {{debug_line, 512}, {debug_line, 518}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {debug_prefs, 0}, 1u, 1u, {debug_root, 0}},
    {"break -1", {debug_line, 0}, {{debug_line, 512}, {debug_line, 518}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {debug_prefs, 0}, 1u, 1u, {debug_root, 0}},
};
// End of reference cases ywphyjpjvn.
// Reference cases, generated: set xygkknypvk, 6 cases. Do not edit by hand.
enum DecimalBuffer : int8_t { decimal_line };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DecimalRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DecimalCase {
    const char* name{};
    DecimalRef input{};
    int32_t index{};
    /// Bit pattern.
    uint32_t fallback{};
    DecimalRef line_words[5]{};
    int32_t line_count{};
    /// The 80-bit result's low 64 bits.
    uint64_t result_low{};
    /// Its sign and exponent.
    uint16_t result_high{};
};
inline constexpr DecimalCase decimal_cases[] = {
    {"a -12.25", {decimal_line, 0}, 1, 0xbf400000u, {{decimal_line, 512}, {decimal_line, 514}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0xc400000000000000ull, 49154u},
    {"xyz", {decimal_line, 0}, 0, 0xbf400000u, {{decimal_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 0x0000000000000000ull, 0u},
    {"2 3", {decimal_line, 0}, -1, 0xbf400000u, {{decimal_line, 512}, {decimal_line, 514}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0xc000000000000000ull, 49150u},
    {"4", {decimal_line, 0}, 1, 0xbf400000u, {{decimal_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 0xc000000000000000ull, 49150u},
    {"7", {decimal_line, 0}, 2, 0xbf400000u, {{decimal_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 0xc000000000000000ull, 49150u},
    {"2 73.5e1", {decimal_line, 0}, 1, 0xbf400000u, {{decimal_line, 512}, {decimal_line, 514}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0xb7c0000000000000ull, 16392u},
};
// End of reference cases xygkknypvk.
// Reference cases, generated: set gkgwhqkkvw, 6 cases. Do not edit by hand.
enum DirectoryBuffer : int8_t { directory_line, directory_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DirectoryRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DirectoryCase {
    const char* name{};
    DirectoryRef input{};
    DirectoryRef line_words[5]{};
    int32_t line_count{};
    DirectoryRef match_ref{};
    /// Index into directory_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr DirectoryCase directory_cases[] = {
    {"film", {directory_line, 0}, {{directory_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {directory_game, 0}, 0, 0},
    {"film abc", {directory_line, 0}, {{directory_line, 512}, {directory_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {directory_game, 0}, 0, 4},
    {"film dir//", {directory_line, 0}, {{directory_line, 512}, {directory_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {directory_game, 0}, 4, 5},
    {"film dir\\", {directory_line, 0}, {{directory_line, 512}, {directory_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {directory_game, 0}, 9, 4},
    {"film /", {directory_line, 0}, {{directory_line, 512}, {directory_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {directory_game, 0}, 13, 1},
    {"film xyz/ more", {directory_line, 0}, {{directory_line, 512}, {directory_line, 517}, {directory_line, 522}, {-1, 0}, {-1, 0}}, 3, {directory_game, 0}, 14, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DirectoryChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DirectoryChange directory_changes[] = {
    {directory_game, 97288, 0x61},
    {directory_game, 97289, 0x62},
    {directory_game, 97290, 0x63},
    {directory_game, 97812, 0x01},
    {directory_game, 97288, 0x64},
    {directory_game, 97289, 0x69},
    {directory_game, 97290, 0x72},
    {directory_game, 97291, 0x2f},
    {directory_game, 97812, 0x01},
    {directory_game, 97288, 0x64},
    {directory_game, 97289, 0x69},
    {directory_game, 97290, 0x72},
    {directory_game, 97812, 0x01},
    {directory_game, 97812, 0x01},
    {directory_game, 97288, 0x78},
    {directory_game, 97289, 0x79},
    {directory_game, 97290, 0x7a},
    {directory_game, 97812, 0x01},
};
// End of reference cases gkgwhqkkvw.
// Reference cases, generated: set mgyspzrkwh, 8 cases. Do not edit by hand.
enum DispatchBuffer : int8_t { dispatch_line, dispatch_rows, dispatch_storage };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DispatchRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DispatchCase {
    const char* name{};
    DispatchRef input{};
    int32_t mask{};
    DispatchRef line_words[5]{};
    int32_t line_count{};
    DispatchRef rows_key{};
    int32_t rows_mask{};
    DispatchRef begin{};
    DispatchRef end{};
    uint32_t classes{};
    uint32_t result{};
    bool classes_written{};
    uint32_t classes_after{};
    /// Index into dispatch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DispatchCase dispatch_cases[] = {
    {"case 0", {dispatch_line, 0}, 31, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 0, {dispatch_rows, 48}, 19, {dispatch_rows, 0}, {dispatch_rows, 12}, 12u, 0u, false, 0, 0, 0},
    {"aLpHa x", {dispatch_line, 0}, 1, {{dispatch_line, 512}, {dispatch_line, 518}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {dispatch_rows, 48}, 19, {dispatch_rows, 0}, {dispatch_rows, 12}, 12u, 19u, false, 0, 0, 3},
    {"Alpha", {dispatch_line, 0}, 4, {{dispatch_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {dispatch_rows, 48}, 19, {dispatch_rows, 0}, {dispatch_rows, 12}, 12u, 12u, false, 0, 3, 3},
    {"Alpha", {dispatch_line, 0}, 8, {{dispatch_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {dispatch_rows, 48}, 19, {dispatch_rows, 0}, {dispatch_rows, 12}, 12u, 12u, false, 0, 6, 3},
    {"a", {dispatch_line, 0}, 4, {{dispatch_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {dispatch_rows, 48}, 19, {dispatch_rows, 0}, {dispatch_rows, 12}, 12u, 12u, false, 0, 9, 3},
    {"z", {dispatch_line, 0}, 4, {{dispatch_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {dispatch_rows, 48}, 19, {dispatch_rows, 0}, {dispatch_rows, 12}, 12u, 12u, false, 0, 12, 3},
    {"other", {dispatch_line, 0}, 1, {{dispatch_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {dispatch_rows, 48}, 19, {dispatch_rows, 0}, {dispatch_rows, 12}, 12u, 0u, false, 0, 15, 2},
    {"Alpha", {dispatch_line, 0}, 0, {{dispatch_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {dispatch_rows, 48}, 19, {dispatch_rows, 0}, {dispatch_rows, 12}, 12u, 0u, false, 0, 17, 2},
};
enum DispatchCalled : uint8_t { dispatch_calls_allocate, dispatch_calls_action, dispatch_calls_other, dispatch_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DispatchCall {
    DispatchCalled called{};
    uint8_t argument_count{};
    DispatchRef arguments[1]{};
    DispatchRef result{};
};
inline constexpr DispatchCall dispatch_calls[] = {
    {dispatch_calls_allocate, 1, {{-1, 10}}, {dispatch_storage, 0}},
    {dispatch_calls_action, 1, {{dispatch_line, 0}}, {-1, 0}},
    {dispatch_calls_release, 1, {{dispatch_storage, 0}}, {-1, 0}},
    {dispatch_calls_allocate, 1, {{-1, 10}}, {dispatch_storage, 0}},
    {dispatch_calls_other, 1, {{dispatch_line, 0}}, {-1, 0}},
    {dispatch_calls_release, 1, {{dispatch_storage, 0}}, {-1, 0}},
    {dispatch_calls_allocate, 1, {{-1, 10}}, {dispatch_storage, 0}},
    {dispatch_calls_other, 1, {{dispatch_line, 0}}, {-1, 0}},
    {dispatch_calls_release, 1, {{dispatch_storage, 0}}, {-1, 0}},
    {dispatch_calls_allocate, 1, {{-1, 6}}, {dispatch_storage, 0}},
    {dispatch_calls_other, 1, {{dispatch_line, 0}}, {-1, 0}},
    {dispatch_calls_release, 1, {{dispatch_storage, 0}}, {-1, 0}},
    {dispatch_calls_allocate, 1, {{-1, 6}}, {dispatch_storage, 0}},
    {dispatch_calls_other, 1, {{dispatch_line, 0}}, {-1, 0}},
    {dispatch_calls_release, 1, {{dispatch_storage, 0}}, {-1, 0}},
    {dispatch_calls_allocate, 1, {{-1, 10}}, {dispatch_storage, 0}},
    {dispatch_calls_release, 1, {{dispatch_storage, 0}}, {-1, 0}},
    {dispatch_calls_allocate, 1, {{-1, 10}}, {dispatch_storage, 0}},
    {dispatch_calls_release, 1, {{dispatch_storage, 0}}, {-1, 0}},
};
// End of reference cases mgyspzrkwh.
// Reference cases, generated: set yqrzzzjjwh, 5 cases. Do not edit by hand.
enum DropBuffer : int8_t { drop_line };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DropRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DropCase {
    const char* name{};
    DropRef input{};
    int32_t skip{};
    DropRef line_words[5]{};
    int32_t line_count{};
    /// Index into drop_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr DropCase drop_cases[] = {
    {"a b c", {drop_line, 0}, -1, {{drop_line, 512}, {drop_line, 514}, {drop_line, 516}, {-1, 0}, {-1, 0}}, 3, 0, 1},
    {"a b c", {drop_line, 0}, 0, {{drop_line, 512}, {drop_line, 514}, {drop_line, 516}, {-1, 0}, {-1, 0}}, 3, 1, 1},
    {"a b c", {drop_line, 0}, 1, {{drop_line, 512}, {drop_line, 514}, {drop_line, 516}, {-1, 0}, {-1, 0}}, 3, 2, 1},
    {"a b c", {drop_line, 0}, 2, {{drop_line, 512}, {drop_line, 514}, {drop_line, 516}, {-1, 0}, {-1, 0}}, 3, 3, 1},
    {"a b c", {drop_line, 0}, 3, {{drop_line, 512}, {drop_line, 514}, {drop_line, 516}, {-1, 0}, {-1, 0}}, 3, 4, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DropChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DropChange drop_changes[] = {
    {drop_line, 640, 0x00},
    {drop_line, 640, 0x00},
    {drop_line, 640, 0x00},
    {drop_line, 640, 0x00},
    {drop_line, 640, 0x00},
};
// End of reference cases yqrzzzjjwh.
// Reference cases, generated: set wqtgzqwzwx, 4 cases. Do not edit by hand.
enum EdgeBuffer : int8_t { edge_line, edge_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EdgeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct EdgeCase {
    const char* name{};
    EdgeRef input{};
    EdgeRef line_words[5]{};
    int32_t line_count{};
    int32_t game_width{};
    int32_t game_height{};
    EdgeRef match_ref{};
    /// Index into edge_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr EdgeCase edge_cases[] = {
    {"edge", {edge_line, 0}, {{edge_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, (-2147483647 - 1), 2147483647, {edge_game, 0}, 0, 8},
    {"edge 3", {edge_line, 0}, {{edge_line, 512}, {edge_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, (-2147483647 - 1), 2147483647, {edge_game, 0}, 8, 8},
    {"edge -1 -2", {edge_line, 0}, {{edge_line, 512}, {edge_line, 517}, {edge_line, 520}, {-1, 0}, {-1, 0}}, 3, (-2147483647 - 1), 2147483647, {edge_game, 0}, 16, 4},
    {"edge 0 0", {edge_line, 0}, {{edge_line, 512}, {edge_line, 517}, {edge_line, 519}, {-1, 0}, {-1, 0}}, 3, (-2147483647 - 1), 2147483647, {edge_game, 0}, 20, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EdgeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr EdgeChange edge_changes[] = {
    {edge_game, 106128, 0xe0},
    {edge_game, 106129, 0xff},
    {edge_game, 106130, 0xff},
    {edge_game, 106131, 0x7f},
    {edge_game, 106132, 0x7f},
    {edge_game, 106133, 0xff},
    {edge_game, 106134, 0xff},
    {edge_game, 106135, 0x7f},
    {edge_game, 106128, 0xfd},
    {edge_game, 106129, 0xff},
    {edge_game, 106130, 0xff},
    {edge_game, 106131, 0x7f},
    {edge_game, 106132, 0x7f},
    {edge_game, 106133, 0xff},
    {edge_game, 106134, 0xff},
    {edge_game, 106135, 0x7f},
    {edge_game, 106128, 0x01},
    {edge_game, 106131, 0x80},
    {edge_game, 106132, 0x01},
    {edge_game, 106135, 0x80},
    {edge_game, 106131, 0x80},
    {edge_game, 106132, 0xff},
    {edge_game, 106133, 0xff},
    {edge_game, 106134, 0xff},
    {edge_game, 106135, 0x7f},
};
// End of reference cases wqtgzqwzwx.
// Reference cases, generated: set sgrphgyjkj, 1 case. Do not edit by hand.
enum EndWordBuffer : int8_t { end_word_line };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EndWordRef {
    int8_t buffer{};
    int64_t offset{};
};
struct EndWordCase {
    EndWordRef input{};
    int32_t index{};
    EndWordRef fallback{};
    EndWordRef line_words[5]{};
    int32_t line_count{};
    EndWordRef result{};
};
inline constexpr EndWordCase end_word_cases[] = {
    {{end_word_line, 0}, 0, {end_word_line, 600}, {{end_word_line, 639}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {end_word_line, 639}},
};
// End of reference cases sgrphgyjkj.
// Reference cases, generated: set myjvzghqks, 8 cases. Do not edit by hand.
enum ErrorRateBuffer : int8_t { error_rate_line, error_rate_root, error_rate_prefs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ErrorRateRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ErrorRateCase {
    const char* name{};
    ErrorRateRef input{};
    ErrorRateRef line_words[5]{};
    int32_t line_count{};
    ErrorRateRef root_settings{};
    ErrorRateRef options{};
    /// Index into error_rate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ErrorRateCase error_rate_cases[] = {
    {"error", {error_rate_line, 0}, {{error_rate_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {error_rate_prefs, 0}, {error_rate_root, 0}, 0, 0},
    {"error -2", {error_rate_line, 0}, {{error_rate_line, 512}, {error_rate_line, 518}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {error_rate_prefs, 0}, {error_rate_root, 0}, 0, 1},
    {"error 0", {error_rate_line, 0}, {{error_rate_line, 512}, {error_rate_line, 518}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {error_rate_prefs, 0}, {error_rate_root, 0}, 1, 1},
    {"error 1", {error_rate_line, 0}, {{error_rate_line, 512}, {error_rate_line, 518}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {error_rate_prefs, 0}, {error_rate_root, 0}, 2, 1},
    {"error 99", {error_rate_line, 0}, {{error_rate_line, 512}, {error_rate_line, 518}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {error_rate_prefs, 0}, {error_rate_root, 0}, 3, 1},
    {"error 100", {error_rate_line, 0}, {{error_rate_line, 512}, {error_rate_line, 518}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {error_rate_prefs, 0}, {error_rate_root, 0}, 4, 1},
    {"error 101", {error_rate_line, 0}, {{error_rate_line, 512}, {error_rate_line, 518}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {error_rate_prefs, 0}, {error_rate_root, 0}, 5, 1},
    {"error 7 3", {error_rate_line, 0}, {{error_rate_line, 512}, {error_rate_line, 518}, {error_rate_line, 520}, {-1, 0}, {-1, 0}}, 3, {error_rate_prefs, 0}, {error_rate_root, 0}, 6, 0},
};
enum ErrorRateCalled : uint8_t { error_rate_calls_clamp_error };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ErrorRateCall {
    ErrorRateCalled called{};
    uint8_t argument_count{};
    ErrorRateRef arguments[2]{};
    ErrorRateRef result{};
};
inline constexpr ErrorRateCall error_rate_calls[] = {
    {error_rate_calls_clamp_error, 2, {{error_rate_prefs, 0}, {-1, 0}}, {-1, 0}},
    {error_rate_calls_clamp_error, 2, {{error_rate_prefs, 0}, {-1, 0}}, {-1, 0}},
    {error_rate_calls_clamp_error, 2, {{error_rate_prefs, 0}, {-1, 1}}, {-1, 0}},
    {error_rate_calls_clamp_error, 2, {{error_rate_prefs, 0}, {-1, 99}}, {-1, 0}},
    {error_rate_calls_clamp_error, 2, {{error_rate_prefs, 0}, {-1, 100}}, {-1, 0}},
    {error_rate_calls_clamp_error, 2, {{error_rate_prefs, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases myjvzghqks.
// Reference cases, generated: set jnwrtkpzzg, 3 cases. Do not edit by hand.
enum ExpandBuffer : int8_t { expand_line, expand_outer };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ExpandRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ExpandCase {
    const char* name{};
    ExpandRef input{};
    ExpandRef caller{};
    ExpandRef line_words[5]{};
    int32_t line_count{};
    ExpandRef outer_words[5]{};
    int32_t outer_count{};
    /// Index into expand_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ExpandCase expand_cases[] = {
    {"case 0", {expand_line, 0}, {expand_outer, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 0, {{expand_outer, 512}, {expand_outer, 517}, {expand_outer, 520}, {-1, 0}, {-1, 0}}, 3, 0, 0},
    {"a %0 %1 %2 %3", {expand_line, 0}, {expand_outer, 0}, {{expand_line, 512}, {expand_line, 514}, {expand_line, 517}, {expand_line, 520}, {expand_line, 523}}, 5, {{expand_outer, 512}, {expand_outer, 517}, {expand_outer, 520}, {-1, 0}, {-1, 0}}, 3, 0, 4},
    {"% %x %-1 %1z %55", {expand_line, 0}, {expand_outer, 0}, {{expand_line, 512}, {expand_line, 514}, {expand_line, 517}, {expand_line, 521}, {expand_line, 525}}, 5, {{expand_outer, 512}, {expand_outer, 517}, {expand_outer, 520}, {-1, 0}, {-1, 0}}, 3, 4, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ExpandChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ExpandChange expand_changes[] = {
    {expand_line, 4, 0x00},
    {expand_line, 5, 0x15},
    {expand_line, 9, 0x15},
    {expand_line, 13, 0x15},
    {expand_line, 1, 0x15},
    {expand_line, 4, 0x00},
    {expand_line, 5, 0x15},
    {expand_line, 12, 0x05},
    {expand_line, 13, 0x15},
};
// End of reference cases jnwrtkpzzg.
// Reference cases, generated: set rtskxvwrsn, 2 cases. Do not edit by hand.
struct FallbackCase {
    uint32_t handler{};
    uint32_t mask{};
    uint32_t callback{};
    uint32_t classes{};
    bool callback_written{};
    uint32_t callback_after{};
    bool classes_written{};
    uint32_t classes_after{};
};
inline constexpr FallbackCase fallback_cases[] = {
    {7u, 91u, 9u, 3u, true, 7u, true, 91u},
    {0u, 0u, 9u, 3u, true, 0u, true, 0u},
};
// End of reference cases rtskxvwrsn.
// Reference cases, generated: set wmzwspkqkw, 2 cases. Do not edit by hand.
enum FaultBuffer : int8_t { fault_line, fault_root, fault_prefs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FaultRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FaultCase {
    const char* name{};
    FaultRef input{};
    FaultRef line_words[5]{};
    int32_t line_count{};
    FaultRef root_settings{};
    uint8_t prefs_developer{};
    uint8_t prefs_breaks{};
    FaultRef options{};
    /// Index into fault_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FaultCase fault_cases[] = {
    {"break", {fault_line, 0}, {{fault_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {fault_prefs, 0}, 1u, 1u, {fault_root, 0}, 0, 5},
    {"break 0", {fault_line, 0}, {{fault_line, 512}, {fault_line, 518}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {fault_prefs, 0}, 1u, 1u, {fault_root, 0}, 5, 5},
};
enum FaultCalled : uint8_t { fault_calls_value, fault_calls_trap };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FaultCall {
    FaultCalled called{};
    uint8_t argument_count{};
    FaultRef arguments[3]{};
    FaultRef result{};
};
inline constexpr FaultCall fault_calls[] = {
    {fault_calls_value, 3, {{fault_line, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {fault_calls_value, 3, {{fault_line, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {fault_calls_value, 3, {{fault_line, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {fault_calls_value, 3, {{fault_line, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {fault_calls_trap, 0, {}, {-1, 0}},
    {fault_calls_value, 3, {{fault_line, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {fault_calls_value, 3, {{fault_line, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {fault_calls_value, 3, {{fault_line, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {fault_calls_value, 3, {{fault_line, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {fault_calls_trap, 0, {}, {-1, 0}},
};
// End of reference cases wmzwspkqkw.
// Reference cases, generated: set jyxxxmpzsz, 10 cases. Do not edit by hand.
enum GiveBuffer : int8_t { give_line, give_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GiveRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GiveCase {
    const char* name{};
    GiveRef input{};
    GiveRef line_words[5]{};
    int32_t line_count{};
    int32_t game_present{};
    uint8_t game_status{};
    uint8_t game_seat{};
    GiveRef match_ref{};
    /// Index into give_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr GiveCase give_cases[] = {
    {"give 9 2.25", {give_line, 0}, {{give_line, 512}, {give_line, 517}, {give_line, 519}, {-1, 0}, {-1, 0}}, 3, 1, 1u, 9u, {give_game, 0}, 0, 1},
    {"give 9 2.25", {give_line, 0}, {{give_line, 512}, {give_line, 517}, {give_line, 519}, {-1, 0}, {-1, 0}}, 3, 1, 2u, 9u, {give_game, 0}, 1, 1},
    {"give 265 2.25", {give_line, 0}, {{give_line, 512}, {give_line, 517}, {give_line, 521}, {-1, 0}, {-1, 0}}, 3, 1, 3u, 9u, {give_game, 0}, 2, 1},
    {"give 9 2.25", {give_line, 0}, {{give_line, 512}, {give_line, 517}, {give_line, 519}, {-1, 0}, {-1, 0}}, 3, 1, 4u, 9u, {give_game, 0}, 3, 0},
    {"give 9 2.25", {give_line, 0}, {{give_line, 512}, {give_line, 517}, {give_line, 519}, {-1, 0}, {-1, 0}}, 3, 1, 0u, 9u, {give_game, 0}, 3, 0},
    {"give 9 2.25", {give_line, 0}, {{give_line, 512}, {give_line, 517}, {give_line, 519}, {-1, 0}, {-1, 0}}, 3, 0, 2u, 9u, {give_game, 0}, 3, 0},
    {"give 9 2.25", {give_line, 0}, {{give_line, 512}, {give_line, 517}, {give_line, 519}, {-1, 0}, {-1, 0}}, 3, 1, 2u, 10u, {give_game, 0}, 3, 0},
    {"give 10 2.25", {give_line, 0}, {{give_line, 512}, {give_line, 517}, {give_line, 520}, {-1, 0}, {-1, 0}}, 3, 1, 2u, 9u, {give_game, 0}, 3, 0},
    {"give -1 2.25", {give_line, 0}, {{give_line, 512}, {give_line, 517}, {give_line, 520}, {-1, 0}, {-1, 0}}, 3, 1, 2u, 9u, {give_game, 0}, 3, 0},
    {"give 9", {give_line, 0}, {{give_line, 512}, {give_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0, 0u, 0u, {give_game, 0}, 3, 0},
};
enum GiveCalled : uint8_t { give_calls_transfer };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GiveCall {
    GiveCalled called{};
    uint8_t argument_count{};
    GiveRef arguments[3]{};
    GiveRef result{};
};
inline constexpr GiveCall give_calls[] = {
    {give_calls_transfer, 3, {{give_game, 9220}, {give_game, 11668}, {-1, 1074790400}}, {-1, 0}},
    {give_calls_transfer, 3, {{give_game, 9220}, {give_game, 11668}, {-1, 1074790400}}, {-1, 0}},
    {give_calls_transfer, 3, {{give_game, 9220}, {give_game, 11668}, {-1, 1074790400}}, {-1, 0}},
};
// End of reference cases jyxxxmpzsz.
// Reference cases, generated: set hvhvnkxgxt, 5 cases. Do not edit by hand.
enum HistoryBuffer : int8_t { history_root, history_prefs, history_source };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HistoryRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HistoryCase {
    const char* name{};
    HistoryRef start{};
    int32_t save{};
    HistoryRef root_debug{};
    uint8_t prefs_enabled{};
    HistoryRef options{};
    uint32_t result{};
    /// Index into history_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr HistoryCase history_cases[] = {
    {"echo", {history_source, 0}, 1, {history_prefs, 0}, 0u, {history_root, 0}, 5u, 0, 3},
    {"echo", {history_source, 0}, 0, {history_prefs, 0}, 1u, {history_root, 0}, 5u, 3, 3},
    {"echo", {history_source, 0}, 1, {history_prefs, 0}, 1u, {history_root, 0}, 5u, 6, 5},
    {"debugrepeatlast", {history_source, 0}, 1, {history_prefs, 0}, 1u, {history_root, 0}, 5u, 11, 4},
    {"echo xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx", {history_source, 0}, 1, {history_prefs, 0}, 1u, {history_root, 0}, 5u, 15, 5},
};
enum HistoryCalled : uint8_t { history_calls_split_text, history_calls_cmp_text, history_calls_save_text, history_calls_cheats, history_calls_dispatch };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HistoryCall {
    HistoryCalled called{};
    uint8_t argument_count{};
    HistoryRef arguments[3]{};
    HistoryRef result{};
};
inline constexpr HistoryCall history_calls[] = {
    {history_calls_split_text, 3, {{-2, 0}, {history_source, 0}, {-1, 0}}, {-1, 0}},
    {history_calls_cheats, 1, {{-1, 0}}, {-1, 0}},
    {history_calls_dispatch, 2, {{-2, 0}, {-1, 17}}, {-1, 5}},
    {history_calls_split_text, 3, {{-2, 0}, {history_source, 0}, {-1, 0}}, {-1, 0}},
    {history_calls_cheats, 1, {{-1, 0}}, {-1, 0}},
    {history_calls_dispatch, 2, {{-2, 0}, {-1, 23}}, {-1, 5}},
    {history_calls_cmp_text, 2, {{history_source, 0}, {-3, 0}}, {-1, 1}},
    {history_calls_save_text, 3, {{-3, 0}, {history_source, 0}, {-1, 200}}, {-1, 0}},
    {history_calls_split_text, 3, {{-2, 0}, {history_source, 0}, {-1, 0}}, {-1, 0}},
    {history_calls_cheats, 1, {{-1, 0}}, {-1, 0}},
    {history_calls_dispatch, 2, {{-2, 0}, {-1, 23}}, {-1, 5}},
    {history_calls_cmp_text, 2, {{history_source, 0}, {-3, 0}}, {-1, 0}},
    {history_calls_split_text, 3, {{-2, 0}, {history_source, 0}, {-1, 0}}, {-1, 0}},
    {history_calls_cheats, 1, {{-1, 0}}, {-1, 0}},
    {history_calls_dispatch, 2, {{-2, 0}, {-1, 23}}, {-1, 5}},
    {history_calls_cmp_text, 2, {{history_source, 0}, {-3, 0}}, {-1, 1}},
    {history_calls_save_text, 3, {{-3, 0}, {history_source, 0}, {-1, 200}}, {-1, 0}},
    {history_calls_split_text, 3, {{-2, 0}, {history_source, 0}, {-1, 0}}, {-1, 0}},
    {history_calls_cheats, 1, {{-1, 0}}, {-1, 0}},
    {history_calls_dispatch, 2, {{-2, 0}, {-1, 23}}, {-1, 5}},
};
// End of reference cases hvhvnkxgxt.
// Reference cases, generated: set qkxqjkgyrz, 5 cases. Do not edit by hand.
enum IgnoreBuffer : int8_t { ignore_line, ignore_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IgnoreRef {
    int8_t buffer{};
    int64_t offset{};
};
struct IgnoreCase {
    const char* name{};
    IgnoreRef input{};
    IgnoreRef line_words[5]{};
    int32_t line_count{};
    IgnoreRef match_ref{};
    /// Index into ignore_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr IgnoreCase ignore_cases[] = {
    {"ignore", {ignore_line, 0}, {{ignore_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {ignore_game, 0}, 0, 0},
    {"i nEtwork units GUI Profile", {ignore_line, 0}, {{ignore_line, 512}, {ignore_line, 514}, {ignore_line, 522}, {ignore_line, 528}, {ignore_line, 532}}, 5, {ignore_game, 0}, 0, 4},
    {"i Units units", {ignore_line, 0}, {{ignore_line, 512}, {ignore_line, 514}, {ignore_line, 520}, {-1, 0}, {-1, 0}}, 3, {ignore_game, 0}, 4, 0},
    {"i Unknown", {ignore_line, 0}, {{ignore_line, 512}, {ignore_line, 514}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {ignore_game, 0}, 4, 0},
    {"i Network UnitScripts RenderUnits Search", {ignore_line, 0}, {{ignore_line, 512}, {ignore_line, 514}, {ignore_line, 522}, {ignore_line, 534}, {ignore_line, 546}}, 5, {ignore_game, 0}, 4, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct IgnoreChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr IgnoreChange ignore_changes[] = {
    {ignore_game, 105600, 0x01},
    {ignore_game, 105604, 0x01},
    {ignore_game, 105716, 0x01},
    {ignore_game, 105768, 0x01},
    {ignore_game, 105600, 0x01},
    {ignore_game, 105640, 0x01},
    {ignore_game, 105692, 0x01},
    {ignore_game, 105704, 0x01},
};
// End of reference cases qkxqjkgyrz.
// Reference cases, generated: set tqpjsrpgwm, 3 cases. Do not edit by hand.
enum IncludeScriptBuffer : int8_t { include_script_line, include_script_game, include_script_source };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IncludeScriptRef {
    int8_t buffer{};
    int64_t offset{};
};
struct IncludeScriptCase {
    const char* name{};
    IncludeScriptRef input{};
    IncludeScriptRef line_words[5]{};
    int32_t line_count{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_y{};
    IncludeScriptRef match_ref{};
    /// Index into include_script_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr IncludeScriptCase include_script_cases[] = {
    {"foo 1", {include_script_line, 0}, {{include_script_line, 512}, {include_script_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 19, 22, 21, {include_script_game, 0}, 0, 1},
    {"foo 1", {include_script_line, 0}, {{include_script_line, 512}, {include_script_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 19, 22, 21, {include_script_game, 0}, 1, 3},
    {"foo 1", {include_script_line, 0}, {{include_script_line, 512}, {include_script_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 19, 22, 21, {include_script_game, 0}, 4, 5},
};
enum IncludeScriptCalled : uint8_t { include_script_calls_open_file, include_script_calls_read_file, include_script_calls_execute, include_script_calls_release, include_script_calls_close_file };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct IncludeScriptCall {
    IncludeScriptCalled called{};
    uint8_t argument_count{};
    IncludeScriptRef arguments[4]{};
    IncludeScriptRef result{};
};
inline constexpr IncludeScriptCall include_script_calls[] = {
    {include_script_calls_open_file, 1, {{-2, 0}}, {-1, 0}},
    {include_script_calls_open_file, 1, {{-2, 0}}, {-1, 7}},
    {include_script_calls_read_file, 3, {{-2, 0}, {-1, 7}, {-2, 0}}, {-1, 0}},
    {include_script_calls_close_file, 1, {{-1, 7}}, {-1, 0}},
    {include_script_calls_open_file, 1, {{-2, 0}}, {-1, 7}},
    {include_script_calls_read_file, 3, {{-2, 0}, {-1, 7}, {-2, 0}}, {include_script_source, 0}},
    {include_script_calls_execute, 4, {{include_script_source, 0}, {-1, 4}, {include_script_line, 0}, {-1, 4294967295}}, {-1, 0}},
    {include_script_calls_release, 1, {{include_script_source, 0}}, {-1, 0}},
    {include_script_calls_close_file, 1, {{-1, 7}}, {-1, 0}},
};
// End of reference cases tqpjsrpgwm.
// Reference cases, generated: set rvqvtsrhxw, 6 cases. Do not edit by hand.
enum IntegerBuffer : int8_t { integer_line };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IntegerRef {
    int8_t buffer{};
    int64_t offset{};
};
struct IntegerCase {
    const char* name{};
    IntegerRef input{};
    int32_t index{};
    int32_t fallback{};
    IntegerRef line_words[5]{};
    int32_t line_count{};
    int32_t result{};
};
inline constexpr IntegerCase integer_cases[] = {
    {"a -12.25", {integer_line, 0}, 1, -89, {{integer_line, 512}, {integer_line, 514}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, -12},
    {"xyz", {integer_line, 0}, 0, -89, {{integer_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 0},
    {"2 3", {integer_line, 0}, -1, -89, {{integer_line, 512}, {integer_line, 514}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, -89},
    {"4", {integer_line, 0}, 1, -89, {{integer_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, -89},
    {"7", {integer_line, 0}, 2, -89, {{integer_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, -89},
    {"2 73.5e1", {integer_line, 0}, 1, -89, {{integer_line, 512}, {integer_line, 514}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 73},
};
// End of reference cases rvqvtsrhxw.
// Reference cases, generated: set nknrsxgpjp, 8 cases. Do not edit by hand.
enum IntervalBuffer : int8_t { interval_line };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IntervalRef {
    int8_t buffer{};
    int64_t offset{};
};
struct IntervalCase {
    const char* name{};
    IntervalRef input{};
    IntervalRef line_words[5]{};
    int32_t line_count{};
    /// Bit pattern.
    uint32_t interval{};
    bool interval_written{};
    uint32_t interval_after{};
};
inline constexpr IntervalCase interval_cases[] = {
    {"max", {interval_line, 0}, {{interval_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 0x3f000000u, true, 0xbf000000u},
    {"max 4", {interval_line, 0}, {{interval_line, 512}, {interval_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x3f000000u, true, 0x3e800000u},
    {"max 15", {interval_line, 0}, {{interval_line, 512}, {interval_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x3f000000u, true, 0x3d888889u},
    {"max -7", {interval_line, 0}, {{interval_line, 512}, {interval_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x3f000000u, true, 0xbd888889u},
    {"max 0", {interval_line, 0}, {{interval_line, 512}, {interval_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x3f000000u, true, 0xbd888889u},
    {"max 1", {interval_line, 0}, {{interval_line, 512}, {interval_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x3f000000u, true, 0x3f800000u},
    {"max 7 9", {interval_line, 0}, {{interval_line, 512}, {interval_line, 516}, {interval_line, 518}, {-1, 0}, {-1, 0}}, 3, 0x3f000000u, true, 0xbf000000u},
    {"max 16777217", {interval_line, 0}, {{interval_line, 512}, {interval_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x3f000000u, true, 0x337fffffu},
};
// End of reference cases nknrsxgpjp.
// Reference cases, generated: set rstnjvvxpy, 8 cases. Do not edit by hand.
enum KennyBuffer : int8_t { kenny_line, kenny_root, kenny_prefs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct KennyRef {
    int8_t buffer{};
    int64_t offset{};
};
struct KennyCase {
    const char* name{};
    KennyRef input{};
    KennyRef line_words[5]{};
    int32_t line_count{};
    KennyRef root_settings{};
    int32_t prefs_level{};
    KennyRef options{};
    /// Index into kenny_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr KennyCase kenny_cases[] = {
    {"k", {kenny_line, 0}, {{kenny_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {kenny_prefs, 0}, 0, {kenny_root, 0}, 0, 1},
    {"k", {kenny_line, 0}, {{kenny_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {kenny_prefs, 0}, 27, {kenny_root, 0}, 1, 1},
    {"k 0", {kenny_line, 0}, {{kenny_line, 512}, {kenny_line, 514}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {kenny_prefs, 0}, 15, {kenny_root, 0}, 2, 1},
    {"k -7", {kenny_line, 0}, {{kenny_line, 512}, {kenny_line, 514}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {kenny_prefs, 0}, 3, {kenny_root, 0}, 3, 1},
    {"k 100", {kenny_line, 0}, {{kenny_line, 512}, {kenny_line, 514}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {kenny_prefs, 0}, 0, {kenny_root, 0}, 4, 1},
    {"k 101", {kenny_line, 0}, {{kenny_line, 512}, {kenny_line, 514}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {kenny_prefs, 0}, 42, {kenny_root, 0}, 5, 1},
    {"k 102", {kenny_line, 0}, {{kenny_line, 512}, {kenny_line, 514}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {kenny_prefs, 0}, 0, {kenny_root, 0}, 6, 1},
    {"k 7 9", {kenny_line, 0}, {{kenny_line, 512}, {kenny_line, 514}, {kenny_line, 516}, {-1, 0}, {-1, 0}}, 3, {kenny_prefs, 0}, 8, {kenny_root, 0}, 7, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct KennyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr KennyChange kenny_changes[] = {
    {kenny_prefs, 29, 0x65},
    {kenny_prefs, 29, 0x00},
    {kenny_prefs, 29, 0x00},
    {kenny_prefs, 29, 0x00},
    {kenny_prefs, 29, 0x64},
    {kenny_prefs, 29, 0x65},
    {kenny_prefs, 29, 0x65},
    {kenny_prefs, 29, 0x07},
};
// End of reference cases rstnjvvxpy.
// Reference cases, generated: set qmgxmryvrp, 25 cases. Do not edit by hand.
enum KeyBuffer : int8_t { key_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct KeyRef {
    int8_t buffer{};
    int64_t offset{};
};
struct KeyCase {
    const char* name{};
    uint8_t game_mode{};
    KeyRef match_ref{};
    /// Index into key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr KeyCase key_cases[] = {
    {"27", 1u, {key_game, 0}, 0, 3},
    {"27", 2u, {key_game, 0}, 3, 2},
    {"0", 0u, {key_game, 0}, 5, 1},
    {"7", 0u, {key_game, 0}, 6, 1},
    {"8", 0u, {key_game, 0}, 7, 2},
    {"9", 0u, {key_game, 0}, 9, 2},
    {"10", 0u, {key_game, 0}, 11, 1},
    {"13", 0u, {key_game, 0}, 12, 2},
    {"26", 0u, {key_game, 0}, 14, 1},
    {"27", 0u, {key_game, 0}, 15, 2},
    {"32", 0u, {key_game, 0}, 17, 1},
    {"33", 0u, {key_game, 0}, 18, 2},
    {"126", 0u, {key_game, 0}, 20, 2},
    {"127", 0u, {key_game, 0}, 22, 1},
    {"144", 0u, {key_game, 0}, 23, 1},
    {"145", 0u, {key_game, 0}, 24, 2},
    {"146", 0u, {key_game, 0}, 26, 2},
    {"147", 0u, {key_game, 0}, 28, 1},
    {"160", 0u, {key_game, 0}, 29, 1},
    {"161", 0u, {key_game, 0}, 30, 2},
    {"396", 0u, {key_game, 0}, 32, 2},
    {"397", 0u, {key_game, 0}, 34, 1},
    {"406", 0u, {key_game, 0}, 35, 1},
    {"407", 0u, {key_game, 0}, 36, 2},
    {"408", 0u, {key_game, 0}, 38, 1},
};
enum KeyCalled : uint8_t { key_calls_pop, key_calls_show, key_calls_clear, key_calls_refresh, key_calls_cancel, key_calls_bind };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct KeyCall {
    KeyCalled called{};
    uint8_t argument_count{};
    KeyRef arguments[1]{};
    KeyRef result{};
};
inline constexpr KeyCall key_calls[] = {
    {key_calls_pop, 0, {}, {-1, 27}},
    {key_calls_clear, 0, {}, {-1, 0}},
    {key_calls_refresh, 0, {}, {-1, 0}},
    {key_calls_pop, 0, {}, {-1, 27}},
    {key_calls_cancel, 0, {}, {-1, 0}},
    {key_calls_pop, 0, {}, {-1, 0}},
    {key_calls_pop, 0, {}, {-1, 7}},
    {key_calls_pop, 0, {}, {-1, 8}},
    {key_calls_bind, 1, {{-1, 8}}, {-1, 0}},
    {key_calls_pop, 0, {}, {-1, 9}},
    {key_calls_bind, 1, {{-1, 9}}, {-1, 0}},
    {key_calls_pop, 0, {}, {-1, 10}},
    {key_calls_pop, 0, {}, {-1, 13}},
    {key_calls_show, 1, {{-1, 0}}, {-1, 0}},
    {key_calls_pop, 0, {}, {-1, 26}},
    {key_calls_pop, 0, {}, {-1, 27}},
    {key_calls_cancel, 0, {}, {-1, 0}},
    {key_calls_pop, 0, {}, {-1, 32}},
    {key_calls_pop, 0, {}, {-1, 33}},
    {key_calls_bind, 1, {{-1, 33}}, {-1, 0}},
    {key_calls_pop, 0, {}, {-1, 126}},
    {key_calls_bind, 1, {{-1, 126}}, {-1, 0}},
    {key_calls_pop, 0, {}, {-1, 127}},
    {key_calls_pop, 0, {}, {-1, 144}},
    {key_calls_pop, 0, {}, {-1, 145}},
    {key_calls_bind, 1, {{-1, 145}}, {-1, 0}},
    {key_calls_pop, 0, {}, {-1, 146}},
    {key_calls_bind, 1, {{-1, 146}}, {-1, 0}},
    {key_calls_pop, 0, {}, {-1, 147}},
    {key_calls_pop, 0, {}, {-1, 160}},
    {key_calls_pop, 0, {}, {-1, 161}},
    {key_calls_bind, 1, {{-1, 161}}, {-1, 0}},
    {key_calls_pop, 0, {}, {-1, 396}},
    {key_calls_bind, 1, {{-1, 396}}, {-1, 0}},
    {key_calls_pop, 0, {}, {-1, 397}},
    {key_calls_pop, 0, {}, {-1, 406}},
    {key_calls_pop, 0, {}, {-1, 407}},
    {key_calls_bind, 1, {{-1, 407}}, {-1, 0}},
    {key_calls_pop, 0, {}, {-1, 408}},
};
// End of reference cases qmgxmryvrp.
// Reference cases, generated: set vkkqjkxxgr, 3 cases. Do not edit by hand.
enum EscapeKeyBuffer : int8_t { escape_key_game, escape_key_unit };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EscapeKeyRef {
    int8_t buffer{};
    int64_t offset{};
};
struct EscapeKeyCase {
    const char* name{};
    uint8_t game_mode{};
    uint32_t game_model{};
    uint32_t game_flags{};
    EscapeKeyRef game_first{};
    EscapeKeyRef game_last{};
    uint32_t unit_flags{};
    EscapeKeyRef match_ref{};
    /// Index into escape_key_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into escape_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr EscapeKeyCase escape_key_cases[] = {
    {"mode 1", 1u, 305419896u, 2780219352u, {escape_key_unit, 0}, {escape_key_unit, 0}, 16777424u, {escape_key_game, 0}, 0, 1, 0, 8},
    {"mode 2", 2u, 305419896u, 2780219352u, {escape_key_unit, 0}, {escape_key_unit, 0}, 16777424u, {escape_key_game, 0}, 1, 6, 8, 2},
    {"mode 0", 0u, 305419896u, 2780219352u, {escape_key_unit, 0}, {escape_key_unit, 0}, 16777424u, {escape_key_game, 0}, 7, 6, 10, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EscapeKeyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr EscapeKeyChange escape_key_changes[] = {
    {escape_key_unit, 304, 0x00},
    {escape_key_game, 95788, 0x01},
    {escape_key_game, 95791, 0x00},
    {escape_key_game, 95792, 0x00},
    {escape_key_game, 95793, 0x00},
    {escape_key_game, 95794, 0x00},
    {escape_key_game, 95795, 0x98},
    {escape_key_game, 95788, 0x01},
    {escape_key_game, 95791, 0x00},
    {escape_key_game, 95792, 0x00},
    {escape_key_game, 95793, 0x00},
    {escape_key_game, 95794, 0x00},
    {escape_key_game, 95795, 0x98},
};
enum EscapeKeyCalled : uint8_t { escape_key_calls_pop, escape_key_calls_lock, escape_key_calls_enter, escape_key_calls_leave, escape_key_calls_find, escape_key_calls_cast_panel, escape_key_calls_reset, escape_key_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EscapeKeyCall {
    EscapeKeyCalled called{};
    uint8_t argument_count{};
    EscapeKeyRef arguments[5]{};
    EscapeKeyRef result{};
};
inline constexpr EscapeKeyCall escape_key_calls[] = {
    {escape_key_calls_pop, 0, {}, {-1, 27}},
    {escape_key_calls_lock, 0, {}, {-1, 37}},
    {escape_key_calls_enter, 1, {{-1, 37}}, {-1, 0}},
    {escape_key_calls_find, 2, {{-3, 0}, {-3, 0}}, {-1, 45}},
    {escape_key_calls_cast_panel, 5, {{-1, 45}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 45}},
    {escape_key_calls_reset, 1, {{-1, 45}}, {-1, 0}},
    {escape_key_calls_lock, 0, {}, {-1, 37}},
    {escape_key_calls_leave, 1, {{-1, 37}}, {-1, 0}},
    {escape_key_calls_pop, 0, {}, {-1, 27}},
    {escape_key_calls_release, 1, {{-1, 305419896}}, {-1, 0}},
    {escape_key_calls_pop, 0, {}, {-1, 27}},
    {escape_key_calls_release, 1, {{-1, 305419896}}, {-1, 0}},
};
// End of reference cases vkkqjkxxgr.
// Reference cases, generated: set xxkxpmxxhx, 9 cases. Do not edit by hand.
enum LockStepBuffer : int8_t { lock_step_line };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LockStepRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LockStepCase {
    const char* name{};
    LockStepRef input{};
    LockStepRef line_words[5]{};
    int32_t line_count{};
    uint8_t locked{};
    int32_t step{};
    bool locked_written{};
    uint8_t locked_after{};
    bool step_written{};
    int32_t step_after{};
};
inline constexpr LockStepCase lock_step_cases[] = {
    {"lock", {lock_step_line, 0}, {{lock_step_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 1u, 13, true, 0u, false, 0},
    {"lock", {lock_step_line, 0}, {{lock_step_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 0u, 13, true, 1u, false, 0},
    {"lock -1", {lock_step_line, 0}, {{lock_step_line, 512}, {lock_step_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 1u, 13, false, 0, true, 1},
    {"lock 0", {lock_step_line, 0}, {{lock_step_line, 512}, {lock_step_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 1u, 13, false, 0, true, 1},
    {"lock 1", {lock_step_line, 0}, {{lock_step_line, 512}, {lock_step_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 1u, 13, false, 0, true, 1},
    {"lock 2", {lock_step_line, 0}, {{lock_step_line, 512}, {lock_step_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 1u, 13, false, 0, true, 2},
    {"lock 5", {lock_step_line, 0}, {{lock_step_line, 512}, {lock_step_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 1u, 13, false, 0, true, 5},
    {"lock 6", {lock_step_line, 0}, {{lock_step_line, 512}, {lock_step_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 1u, 13, false, 0, true, 5},
    {"lock 3 5", {lock_step_line, 0}, {{lock_step_line, 512}, {lock_step_line, 517}, {lock_step_line, 519}, {-1, 0}, {-1, 0}}, 3, 1u, 13, false, 0, true, 3},
};
// End of reference cases xxkxpmxxhx.
// Reference cases, generated: set xgwyssjgmm, 4 cases. Do not edit by hand.
enum MaximumBuffer : int8_t { maximum_line };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MaximumRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MaximumCase {
    const char* name{};
    MaximumRef input{};
    MaximumRef line_words[5]{};
    int32_t line_count{};
    int32_t maximum{};
    bool maximum_written{};
    int32_t maximum_after{};
};
inline constexpr MaximumCase maximum_cases[] = {
    {"vet", {maximum_line, 0}, {{maximum_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 13, false, 0},
    {"vet -7", {maximum_line, 0}, {{maximum_line, 512}, {maximum_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 13, true, -7},
    {"vet 3 4", {maximum_line, 0}, {{maximum_line, 512}, {maximum_line, 516}, {maximum_line, 518}, {-1, 0}, {-1, 0}}, 3, 13, true, 3},
    {"vet 2147483648", {maximum_line, 0}, {{maximum_line, 512}, {maximum_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 13, true, (-2147483647 - 1)},
};
// End of reference cases xgwyssjgmm.
// Reference cases, generated: set zjjkrrzyjs, 5 cases. Do not edit by hand.
enum MinimumBuffer : int8_t { minimum_line };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MinimumRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MinimumCase {
    const char* name{};
    MinimumRef input{};
    MinimumRef line_words[5]{};
    int32_t line_count{};
    /// Bit pattern.
    uint32_t minimum{};
    bool minimum_written{};
    uint32_t minimum_after{};
};
inline constexpr MinimumCase minimum_cases[] = {
    {"fps", {minimum_line, 0}, {{minimum_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 0x41500000u, true, 0x40a00000u},
    {"fps -7.75", {minimum_line, 0}, {{minimum_line, 512}, {minimum_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x41500000u, true, 0xc0e00000u},
    {"fps 0", {minimum_line, 0}, {{minimum_line, 512}, {minimum_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x41500000u, true, 0x00000000u},
    {"fps 9 4", {minimum_line, 0}, {{minimum_line, 512}, {minimum_line, 516}, {minimum_line, 518}, {-1, 0}, {-1, 0}}, 3, 0x41500000u, true, 0x40a00000u},
    {"fps 16777219", {minimum_line, 0}, {{minimum_line, 512}, {minimum_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x41500000u, true, 0x4b800002u},
};
// End of reference cases zjjkrrzyjs.
// Reference cases, generated: set zhymzjvsxp, 5 cases. Do not edit by hand.
enum MoveBuffer : int8_t { move_line, move_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MoveRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MoveCase {
    const char* name{};
    MoveRef input{};
    MoveRef line_words[5]{};
    int32_t line_count{};
    int32_t game_x{};
    int32_t game_y{};
    MoveRef match_ref{};
    /// Index into move_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr MoveCase move_cases[] = {
    {"mOvE 1 -3", {move_line, 0}, {{move_line, 512}, {move_line, 517}, {move_line, 519}, {-1, 0}, {-1, 0}}, 3, 2147483647, (-2147483647 - 1), {move_game, 0}, 0, 4},
    {"move", {move_line, 0}, {{move_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 2147483647, (-2147483647 - 1), {move_game, 0}, 4, 0},
    {"move 3", {move_line, 0}, {{move_line, 512}, {move_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 2147483647, (-2147483647 - 1), {move_game, 0}, 4, 2},
    {"stay 3 4", {move_line, 0}, {{move_line, 512}, {move_line, 517}, {move_line, 519}, {-1, 0}, {-1, 0}}, 3, 2147483647, (-2147483647 - 1), {move_game, 0}, 6, 0},
    {"move 4096 1", {move_line, 0}, {{move_line, 512}, {move_line, 517}, {move_line, 522}, {-1, 0}, {-1, 0}}, 3, 2147483647, (-2147483647 - 1), {move_game, 0}, 6, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MoveChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MoveChange move_changes[] = {
    {move_game, 95766, 0x0f},
    {move_game, 95767, 0x80},
    {move_game, 95774, 0xd0},
    {move_game, 95775, 0x7f},
    {move_game, 95766, 0x2f},
    {move_game, 95767, 0x80},
    {move_game, 95774, 0x10},
};
// End of reference cases zhymzjvsxp.
// Reference cases, generated: set jrsjszjwyp, 4 cases. Do not edit by hand.
enum MultiplierBuffer : int8_t { multiplier_line };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MultiplierRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MultiplierCase {
    const char* name{};
    MultiplierRef input{};
    MultiplierRef line_words[5]{};
    int32_t line_count{};
    /// Bit pattern.
    uint32_t multiplier{};
    bool multiplier_written{};
    uint32_t multiplier_after{};
};
inline constexpr MultiplierCase multiplier_cases[] = {
    {"vet", {multiplier_line, 0}, {{multiplier_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 0x41500000u, false, 0},
    {"vet -2.375", {multiplier_line, 0}, {{multiplier_line, 512}, {multiplier_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x41500000u, true, 0xc0180000u},
    {"vet 3 4", {multiplier_line, 0}, {{multiplier_line, 512}, {multiplier_line, 516}, {multiplier_line, 518}, {-1, 0}, {-1, 0}}, 3, 0x41500000u, true, 0x40400000u},
    {"vet 0.1", {multiplier_line, 0}, {{multiplier_line, 512}, {multiplier_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x41500000u, true, 0x3dcccccdu},
};
// End of reference cases jrsjszjwyp.
// Reference cases, generated: set swnqsgsrns, 3 cases. Do not edit by hand.
enum NameUnitBuffer : int8_t { name_unit_line, name_unit_selected };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NameUnitRef {
    int8_t buffer{};
    int64_t offset{};
};
struct NameUnitCase {
    const char* name{};
    NameUnitRef input{};
    NameUnitRef line_words[5]{};
    int32_t line_count{};
    NameUnitRef selected_units[2]{};
    /// Index into name_unit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr NameUnitCase name_unit_cases[] = {
    {"name", {name_unit_line, 0}, {{name_unit_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {{name_unit_selected, 16}, {name_unit_selected, 24}}, 0, 4},
    {"name Sea Hawk", {name_unit_line, 0}, {{name_unit_line, 512}, {name_unit_line, 517}, {name_unit_line, 521}, {-1, 0}, {-1, 0}}, 3, {{name_unit_selected, 16}, {name_unit_selected, 24}}, 4, 4},
    {"name abc def ghi", {name_unit_line, 0}, {{name_unit_line, 512}, {name_unit_line, 517}, {name_unit_line, 521}, {name_unit_line, 525}, {-1, 0}}, 4, {{name_unit_selected, 16}, {name_unit_selected, 24}}, 8, 4},
};
enum NameUnitCalled : uint8_t { name_unit_calls_collect, name_unit_calls_send, name_unit_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NameUnitCall {
    NameUnitCalled called{};
    uint8_t argument_count{};
    NameUnitRef arguments[3]{};
    NameUnitRef result{};
};
inline constexpr NameUnitCall name_unit_calls[] = {
    {name_unit_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {name_unit_calls_send, 3, {{name_unit_selected, 16}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {name_unit_calls_send, 3, {{name_unit_selected, 24}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {name_unit_calls_release, 1, {{name_unit_selected, 0}}, {-1, 0}},
    {name_unit_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {name_unit_calls_send, 3, {{name_unit_selected, 16}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {name_unit_calls_send, 3, {{name_unit_selected, 24}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {name_unit_calls_release, 1, {{name_unit_selected, 0}}, {-1, 0}},
    {name_unit_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {name_unit_calls_send, 3, {{name_unit_selected, 16}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {name_unit_calls_send, 3, {{name_unit_selected, 24}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {name_unit_calls_release, 1, {{name_unit_selected, 0}}, {-1, 0}},
};
// End of reference cases swnqsgsrns.
// Reference cases, generated: set wxgszkknpm, 7 cases. Do not edit by hand.
enum PlacementBuffer : int8_t { placement_line, placement_game, placement_defs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlacementRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PlacementCase {
    const char* name{};
    PlacementRef input{};
    PlacementRef line_words[5]{};
    int32_t line_count{};
    int32_t game_count{};
    PlacementRef game_types{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_y{};
    int32_t game_edge{};
    int32_t defs_right{};
    int32_t defs_left{};
    int32_t defs_tail{};
    int32_t defs_third{};
    PlacementRef match_ref{};
    /// Index into placement_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PlacementCase placement_cases[] = {
    {"abc 9", {placement_line, 0}, {{placement_line, 512}, {placement_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 4, {placement_defs, 0}, 2097152, 55, 1048576, 80, 1048576, -1048576, 2097152, 0, {placement_game, 0}, 0, 6},
    {"abc 1", {placement_line, 0}, {{placement_line, 512}, {placement_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 4, {placement_defs, 0}, 2097152, 55, 1048576, 81, 1048576, -1048576, 2097152, 0, {placement_game, 0}, 6, 6},
    {"abc 10", {placement_line, 0}, {{placement_line, 512}, {placement_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 4, {placement_defs, 0}, 0, 55, 1048576, 64, 1048576, -1048576, 2097152, 0, {placement_game, 0}, 12, 1},
    {"abc 265", {placement_line, 0}, {{placement_line, 512}, {placement_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 4, {placement_defs, 0}, -1048576, 55, 1048576, 200, 1048576, -1048576, 2097152, 0, {placement_game, 0}, 13, 6},
    {"foo 1", {placement_line, 0}, {{placement_line, 512}, {placement_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 4, {placement_defs, 0}, 0, 55, 1048576, 100, 1048576, -1048576, 2097152, 0, {placement_game, 0}, 19, 1},
    {"abc", {placement_line, 0}, {{placement_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 4, {placement_defs, 0}, 0, 55, 1048576, 48, 1048575, -1048576, 2097152, 0, {placement_game, 0}, 20, 6},
    {"abc 5", {placement_line, 0}, {{placement_line, 512}, {placement_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 4, {placement_defs, 0}, 2097152, 55, 1048576, 80, 1048576, -524287, 2097152, 0, {placement_game, 0}, 26, 6},
};
enum PlacementCalled : uint8_t { placement_calls_height, placement_calls_place, placement_calls_open_file };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PlacementCall {
    PlacementCalled called{};
    uint8_t argument_count{};
    PlacementRef arguments[10]{};
    PlacementRef result{};
};
inline constexpr PlacementCall placement_calls[] = {
    {placement_calls_height, 2, {{placement_defs, 676}, {-1, 65538}}, {-1, 3}},
    {placement_calls_place, 10, {{-1, 9}, {-1, 1}, {-2, 0}, {-1, 196608}, {-1, 1048576}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {placement_calls_height, 2, {{placement_defs, 1352}, {-1, 720907}}, {-1, 3}},
    {placement_calls_place, 10, {{-1, 9}, {-1, 2}, {-1, 11534336}, {-1, 196608}, {-1, 11534336}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {placement_calls_height, 2, {{placement_defs, 2028}, {-1, 1376266}}, {-1, 3}},
    {placement_calls_place, 10, {{-1, 9}, {-1, 3}, {-1, 10485760}, {-1, 196608}, {-1, 22020096}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {placement_calls_height, 2, {{placement_defs, 676}, {-1, 65538}}, {-1, 3}},
    {placement_calls_place, 10, {{-1, 1}, {-1, 1}, {-2, 0}, {-1, 196608}, {-1, 1048576}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {placement_calls_height, 2, {{placement_defs, 1352}, {-1, 65542}}, {-1, 3}},
    {placement_calls_place, 10, {{-1, 1}, {-1, 2}, {-3, 0}, {-1, 196608}, {-1, 1048576}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {placement_calls_height, 2, {{placement_defs, 2028}, {-1, 720906}}, {-1, 3}},
    {placement_calls_place, 10, {{-1, 1}, {-1, 3}, {-1, 10485760}, {-1, 196608}, {-1, 11534336}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {placement_calls_open_file, 1, {{-2, 0}}, {-1, 0}},
    {placement_calls_height, 2, {{placement_defs, 676}, {-1, 131071}}, {-1, 3}},
    {placement_calls_place, 10, {{-1, 265}, {-1, 1}, {-1, 4293918720}, {-1, 196608}, {-1, 1048576}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {placement_calls_height, 2, {{placement_defs, 1352}, {-1, 65539}}, {-1, 3}},
    {placement_calls_place, 10, {{-1, 265}, {-1, 2}, {-1, 3145728}, {-1, 196608}, {-1, 1048576}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {placement_calls_height, 2, {{placement_defs, 2028}, {-1, 65543}}, {-1, 3}},
    {placement_calls_place, 10, {{-1, 265}, {-1, 3}, {-1, 7340032}, {-1, 196608}, {-1, 1048576}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {placement_calls_open_file, 1, {{-2, 0}}, {-1, 0}},
    {placement_calls_height, 2, {{placement_defs, 676}, {-1, 65536}}, {-1, 3}},
    {placement_calls_place, 10, {{-1, 0}, {-1, 1}, {-1, 0}, {-1, 196608}, {-1, 1048576}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {placement_calls_height, 2, {{placement_defs, 1352}, {-1, 65540}}, {-1, 3}},
    {placement_calls_place, 10, {{-1, 0}, {-1, 2}, {-3, 0}, {-1, 196608}, {-1, 1048576}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {placement_calls_height, 2, {{placement_defs, 2028}, {-1, 720906}}, {-1, 3}},
    {placement_calls_place, 10, {{-1, 0}, {-1, 3}, {-1, 10485760}, {-1, 196608}, {-1, 11534336}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {placement_calls_height, 2, {{placement_defs, 676}, {-1, 65538}}, {-1, 3}},
    {placement_calls_place, 10, {{-1, 5}, {-1, 1}, {-2, 0}, {-1, 196608}, {-1, 1048576}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {placement_calls_height, 2, {{placement_defs, 1352}, {-1, 720906}}, {-1, 3}},
    {placement_calls_place, 10, {{-1, 5}, {-1, 2}, {-1, 10485760}, {-1, 196608}, {-1, 11534336}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {placement_calls_height, 2, {{placement_defs, 2028}, {-1, 1376266}}, {-1, 3}},
    {placement_calls_place, 10, {{-1, 5}, {-1, 3}, {-1, 10485760}, {-1, 196608}, {-1, 22020096}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases wxgszkknpm.
// Reference cases, generated: set wwjsqtvtyt, 6 cases. Do not edit by hand.
enum ProfileBuffer : int8_t { profile_line, profile_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProfileRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ProfileCase {
    const char* name{};
    ProfileRef input{};
    ProfileRef line_words[5]{};
    int32_t line_count{};
    int32_t game_marks{};
    int32_t game_samples{};
    int32_t game_index{};
    ProfileRef match_ref{};
    /// Index into profile_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ProfileCase profile_cases[] = {
    {"profile", {profile_line, 0}, {{profile_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 0, 33, 42, {profile_game, 0}, 0, 1},
    {"profile", {profile_line, 0}, {{profile_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 9, 33, 42, {profile_game, 0}, 1, 1},
    {"p 0", {profile_line, 0}, {{profile_line, 512}, {profile_line, 514}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 3, 33, 42, {profile_game, 0}, 2, 1},
    {"p 1", {profile_line, 0}, {{profile_line, 512}, {profile_line, 514}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 3, 33, 42, {profile_game, 0}, 3, 6},
    {"p -4", {profile_line, 0}, {{profile_line, 512}, {profile_line, 514}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 2, 33, 42, {profile_game, 0}, 9, 1},
    {"p 23 55", {profile_line, 0}, {{profile_line, 512}, {profile_line, 514}, {profile_line, 517}, {-1, 0}, {-1, 0}}, 3, 0, 33, 42, {profile_game, 0}, 10, 6},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ProfileChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ProfileChange profile_changes[] = {
    {profile_game, 105584, 0x01},
    {profile_game, 105584, 0x00},
    {profile_game, 105584, 0x00},
    {profile_game, 105584, 0x01},
    {profile_game, 105592, 0x01},
    {profile_game, 105596, 0xff},
    {profile_game, 105597, 0xff},
    {profile_game, 105598, 0xff},
    {profile_game, 105599, 0xff},
    {profile_game, 105584, 0x00},
    {profile_game, 105584, 0x01},
    {profile_game, 105592, 0x17},
    {profile_game, 105596, 0xff},
    {profile_game, 105597, 0xff},
    {profile_game, 105598, 0xff},
    {profile_game, 105599, 0xff},
};
// End of reference cases wwjsqtvtyt.
// Reference cases, generated: set jgsgrqqgzh, 2 cases. Do not edit by hand.
enum RegisterListBuffer : int8_t { register_list_rows };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RegisterListRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RegisterListCase {
    RegisterListRef input{};
    RegisterListRef rows_first{};
    int32_t rows_start{};
    int32_t rows_left{};
    RegisterListRef rows_second{};
    int32_t rows_finish{};
    int32_t rows_right{};
    /// Index into register_list_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RegisterListCase register_list_cases[] = {
    {{register_list_rows, 0}, {-1, 0}, 0, 0, {-1, 0}, 0, 0, 0, 0},
    {{register_list_rows, 0}, {register_list_rows, 48}, 13, 9, {register_list_rows, 54}, 15, 5, 0, 2},
};
enum RegisterListCalled : uint8_t { register_list_calls_bind };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RegisterListCall {
    RegisterListCalled called{};
    uint8_t argument_count{};
    RegisterListRef arguments[3]{};
    RegisterListRef result{};
};
inline constexpr RegisterListCall register_list_calls[] = {
    {register_list_calls_bind, 3, {{register_list_rows, 48}, {-1, 13}, {-1, 9}}, {-1, 0}},
    {register_list_calls_bind, 3, {{register_list_rows, 54}, {-1, 15}, {-1, 5}}, {-1, 0}},
};
// End of reference cases jgsgrqqgzh.
// Reference cases, generated: set prwtxypjmt, 3 cases. Do not edit by hand.
struct ResetCase {
    uint32_t ecx{};
    uint8_t flag{};
    uint32_t begin{};
    uint32_t end{};
    uint32_t capacity{};
    bool flag_written{};
    uint8_t flag_after{};
    bool begin_written{};
    uint32_t begin_after{};
    bool end_written{};
    uint32_t end_after{};
    bool capacity_written{};
    uint32_t capacity_after{};
};
inline constexpr ResetCase reset_cases[] = {
    {0u, 7u, 96u, 120u, 144u, true, 0u, true, 0u, true, 0u, true, 0u},
    {3238015795u, 7u, 96u, 120u, 144u, true, 193u, true, 0u, true, 0u, true, 0u},
    {2181038080u, 130u, 0u, 0u, 0u, false, 0, false, 0, false, 0, false, 0},
};
// End of reference cases prwtxypjmt.
// Reference cases, generated: set xjvwrqjwkm, 6 cases. Do not edit by hand.
enum ScriptBuffer : int8_t { script_source, script_outer };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScriptRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ScriptCase {
    const char* name{};
    ScriptRef start{};
    int32_t length{};
    ScriptRef params{};
    int32_t mask{};
    ScriptRef outer_words[5]{};
    int32_t outer_count{};
    uint32_t result{};
    /// Index into script_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ScriptCase script_cases[] = {
    {"case 0", {script_source, 0}, 0, {script_outer, 0}, 11, {{script_outer, 512}, {script_outer, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0u, 0, 0},
    {"\n\n", {script_source, 0}, 2, {script_outer, 0}, 11, {{script_outer, 512}, {script_outer, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0u, 0, 0},
    {"//only", {script_source, 0}, 6, {script_outer, 0}, 11, {{script_outer, 512}, {script_outer, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0u, 0, 0},
    {"  #nothing\n%1 3\n//a\nnext 7", {script_source, 0}, 26, {script_outer, 0}, 11, {{script_outer, 512}, {script_outer, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 3u, 0, 2},
    {"/a", {script_source, 0}, 2, {script_outer, 0}, 11, {{script_outer, 512}, {script_outer, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 1u, 2, 1},
    {"%0 %1\n%1\n%2", {script_source, 0}, 11, {script_outer, 0}, 11, {{script_outer, 512}, {script_outer, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 11u, 3, 3},
};
enum ScriptCalled : uint8_t { script_calls_dispatch };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ScriptCall {
    ScriptCalled called{};
    uint8_t argument_count{};
    ScriptRef arguments[2]{};
    ScriptRef result{};
};
inline constexpr ScriptCall script_calls[] = {
    {script_calls_dispatch, 2, {{-2, 0}, {-1, 11}}, {-1, 1}},
    {script_calls_dispatch, 2, {{-2, 0}, {-1, 11}}, {-1, 2}},
    {script_calls_dispatch, 2, {{-2, 0}, {-1, 11}}, {-1, 1}},
    {script_calls_dispatch, 2, {{-2, 0}, {-1, 11}}, {-1, 1}},
    {script_calls_dispatch, 2, {{-2, 0}, {-1, 11}}, {-1, 2}},
    {script_calls_dispatch, 2, {{-2, 0}, {-1, 11}}, {-1, 8}},
};
// End of reference cases xjvwrqjwkm.
// Reference cases, generated: set xsrtjmhnwh, 5 cases. Do not edit by hand.
enum ScrollValueBuffer : int8_t { scroll_value_line, scroll_value_root, scroll_value_prefs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScrollValueRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ScrollValueCase {
    const char* name{};
    ScrollValueRef input{};
    ScrollValueRef line_words[5]{};
    int32_t line_count{};
    ScrollValueRef root_settings{};
    ScrollValueRef options{};
    /// Index into scroll_value_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ScrollValueCase scroll_value_cases[] = {
    {"speed", {scroll_value_line, 0}, {{scroll_value_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {scroll_value_prefs, 0}, {scroll_value_root, 0}, 0, 1},
    {"speed -12", {scroll_value_line, 0}, {{scroll_value_line, 512}, {scroll_value_line, 518}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {scroll_value_prefs, 0}, {scroll_value_root, 0}, 1, 1},
    {"speed 3 9", {scroll_value_line, 0}, {{scroll_value_line, 512}, {scroll_value_line, 518}, {scroll_value_line, 520}, {-1, 0}, {-1, 0}}, 3, {scroll_value_prefs, 0}, {scroll_value_root, 0}, 2, 1},
    {"speed 64", {scroll_value_line, 0}, {{scroll_value_line, 512}, {scroll_value_line, 518}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {scroll_value_prefs, 0}, {scroll_value_root, 0}, 3, 1},
    {"speed 65", {scroll_value_line, 0}, {{scroll_value_line, 512}, {scroll_value_line, 518}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {scroll_value_prefs, 0}, {scroll_value_root, 0}, 4, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ScrollValueChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ScrollValueChange scroll_value_changes[] = {
    {scroll_value_prefs, 16, 0x01},
    {scroll_value_prefs, 16, 0x01},
    {scroll_value_prefs, 16, 0x03},
    {scroll_value_prefs, 16, 0x40},
    {scroll_value_prefs, 16, 0x40},
};
// End of reference cases xsrtjmhnwh.
// Reference cases, generated: set vmryvwyhvh, 7 cases. Do not edit by hand.
enum ShareLimitBuffer : int8_t { share_limit_line };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShareLimitRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ShareLimitCase {
    const char* name{};
    ShareLimitRef input{};
    ShareLimitRef line_words[5]{};
    int32_t line_count{};
    /// Bit pattern.
    uint32_t share_limit{};
    bool share_limit_written{};
    uint32_t share_limit_after{};
};
inline constexpr ShareLimitCase share_limit_cases[] = {
    {"mana", {share_limit_line, 0}, {{share_limit_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 0x41500000u, false, 0},
    {"mana 0", {share_limit_line, 0}, {{share_limit_line, 512}, {share_limit_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x41500000u, true, 0x00000000u},
    {"mana 1", {share_limit_line, 0}, {{share_limit_line, 512}, {share_limit_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x41500000u, true, 0x3f800000u},
    {"mana 1.00000001", {share_limit_line, 0}, {{share_limit_line, 512}, {share_limit_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x41500000u, false, 0},
    {"mana -0.00001", {share_limit_line, 0}, {{share_limit_line, 512}, {share_limit_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x41500000u, false, 0},
    {"mana 0.125", {share_limit_line, 0}, {{share_limit_line, 512}, {share_limit_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x41500000u, true, 0x3e000000u},
    {"mana 0.9 8", {share_limit_line, 0}, {{share_limit_line, 512}, {share_limit_line, 517}, {share_limit_line, 521}, {-1, 0}, {-1, 0}}, 3, 0x41500000u, true, 0x3f666666u},
};
// End of reference cases vmryvwyhvh.
// Reference cases, generated: set gmvhmwtjnz, 7 cases. Do not edit by hand.
enum SharePctBuffer : int8_t { share_pct_line };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SharePctRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SharePctCase {
    const char* name{};
    SharePctRef input{};
    SharePctRef line_words[5]{};
    int32_t line_count{};
    /// Bit pattern.
    uint32_t share_pct{};
    bool share_pct_written{};
    uint32_t share_pct_after{};
};
inline constexpr SharePctCase share_pct_cases[] = {
    {"mana", {share_pct_line, 0}, {{share_pct_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 0x41500000u, false, 0},
    {"mana 0", {share_pct_line, 0}, {{share_pct_line, 512}, {share_pct_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x41500000u, true, 0x00000000u},
    {"mana 1", {share_pct_line, 0}, {{share_pct_line, 512}, {share_pct_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x41500000u, true, 0x3f800000u},
    {"mana 1.00000001", {share_pct_line, 0}, {{share_pct_line, 512}, {share_pct_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x41500000u, false, 0},
    {"mana -0.00001", {share_pct_line, 0}, {{share_pct_line, 512}, {share_pct_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x41500000u, false, 0},
    {"mana 0.125", {share_pct_line, 0}, {{share_pct_line, 512}, {share_pct_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x41500000u, true, 0x3e000000u},
    {"mana 0.9 8", {share_pct_line, 0}, {{share_pct_line, 512}, {share_pct_line, 517}, {share_pct_line, 521}, {-1, 0}, {-1, 0}}, 3, 0x41500000u, true, 0x3f666666u},
};
// End of reference cases gmvhmwtjnz.
// Reference cases, generated: set pjsnmysxmk, 3 cases. Do not edit by hand.
enum SpawnBuffer : int8_t { spawn_line, spawn_game, spawn_source };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SpawnRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SpawnCase {
    const char* name{};
    SpawnRef input{};
    SpawnRef line_words[5]{};
    int32_t line_count{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_y{};
    SpawnRef match_ref{};
    /// Index into spawn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SpawnCase spawn_cases[] = {
    {"foo 1", {spawn_line, 0}, {{spawn_line, 512}, {spawn_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 19, 22, 21, {spawn_game, 0}, 0, 1},
    {"foo 1", {spawn_line, 0}, {{spawn_line, 512}, {spawn_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 19, 22, 21, {spawn_game, 0}, 1, 3},
    {"foo 1", {spawn_line, 0}, {{spawn_line, 512}, {spawn_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 19, 22, 21, {spawn_game, 0}, 4, 5},
};
enum SpawnCalled : uint8_t { spawn_calls_open_file, spawn_calls_read_file, spawn_calls_execute, spawn_calls_release, spawn_calls_close_file };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SpawnCall {
    SpawnCalled called{};
    uint8_t argument_count{};
    SpawnRef arguments[4]{};
    SpawnRef result{};
};
inline constexpr SpawnCall spawn_calls[] = {
    {spawn_calls_open_file, 1, {{-2, 0}}, {-1, 0}},
    {spawn_calls_open_file, 1, {{-2, 0}}, {-1, 7}},
    {spawn_calls_read_file, 3, {{-2, 0}, {-1, 7}, {-2, 0}}, {-1, 0}},
    {spawn_calls_close_file, 1, {{-1, 7}}, {-1, 0}},
    {spawn_calls_open_file, 1, {{-2, 0}}, {-1, 7}},
    {spawn_calls_read_file, 3, {{-2, 0}, {-1, 7}, {-2, 0}}, {spawn_source, 0}},
    {spawn_calls_execute, 4, {{spawn_source, 0}, {-1, 4}, {spawn_line, 0}, {-1, 4294967295}}, {-1, 0}},
    {spawn_calls_release, 1, {{spawn_source, 0}}, {-1, 0}},
    {spawn_calls_close_file, 1, {{-1, 7}}, {-1, 0}},
};
// End of reference cases pjsnmysxmk.
// Reference cases, generated: set stwppwszyw, 5 cases. Do not edit by hand.
enum SpeedBuffer : int8_t { speed_line, speed_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SpeedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SpeedCase {
    const char* name{};
    SpeedRef input{};
    SpeedRef line_words[5]{};
    int32_t line_count{};
    SpeedRef match_ref{};
    /// Index into speed_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr SpeedCase speed_cases[] = {
    {"film", {speed_line, 0}, {{speed_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {speed_game, 0}, 0, 0},
    {"film 0", {speed_line, 0}, {{speed_line, 512}, {speed_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {speed_game, 0}, 0, 0},
    {"film 1", {speed_line, 0}, {{speed_line, 512}, {speed_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {speed_game, 0}, 0, 2},
    {"film -1", {speed_line, 0}, {{speed_line, 512}, {speed_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {speed_game, 0}, 2, 0},
    {"film 30 60", {speed_line, 0}, {{speed_line, 512}, {speed_line, 517}, {speed_line, 520}, {-1, 0}, {-1, 0}}, 3, {speed_game, 0}, 2, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SpeedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SpeedChange speed_changes[] = {
    {speed_game, 97804, 0x01},
    {speed_game, 97816, 0x01},
    {speed_game, 97804, 0x1e},
    {speed_game, 97816, 0x01},
};
// End of reference cases stwppwszyw.
// Reference cases, generated: set vnmwxqkxgq, 10 cases. Do not edit by hand.
enum SplitBuffer : int8_t { split_line, split_source };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SplitRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SplitCase {
    const char* name{};
    SplitRef input{};
    SplitRef start{};
    SplitRef end{};
    SplitRef line_words[5]{};
    int32_t line_count{};
    /// Index into split_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr SplitCase split_cases[] = {
    {"case 0", {split_line, 0}, {split_source, 0}, {-1, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 17, 0, 1},
    {" a\tb\rc\nd\fe\u000bf", {split_line, 0}, {split_source, 0}, {-1, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 17, 1, 24},
    {"x# ignored", {split_line, 0}, {split_source, 0}, {-1, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 17, 25, 4},
    {"#foo", {split_line, 0}, {split_source, 0}, {-1, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 17, 29, 1},
    {"a bc", {split_line, 0}, {split_source, 0}, {split_source, 2}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 17, 30, 4},
    {"  ", {split_line, 0}, {split_source, 0}, {split_source, 1}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 17, 34, 1},
    {"one two", {split_line, 0}, {split_source, 0}, {split_source, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 17, 35, 1},
    {"t t t t t t t t t t t t t t t t t t t t t t t t t", {split_line, 0}, {split_source, 0}, {-1, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 17, 36, 100},
    {"zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz", {split_line, 0}, {split_source, 0}, {-1, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 17, 136, 129},
    {"a b#c", {split_line, 0}, {split_source, 0}, {-1, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 17, 265, 8},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SplitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SplitChange split_changes[] = {
    {split_line, 640, 0x00},
    {split_line, 1, 0x12},
    {split_line, 3, 0x38},
    {split_line, 4, 0x02},
    {split_line, 5, 0x12},
    {split_line, 7, 0x38},
    {split_line, 8, 0x04},
    {split_line, 9, 0x12},
    {split_line, 11, 0x38},
    {split_line, 12, 0x06},
    {split_line, 13, 0x12},
    {split_line, 15, 0x38},
    {split_line, 16, 0x08},
    {split_line, 17, 0x12},
    {split_line, 19, 0x38},
    {split_line, 20, 0x0a},
    {split_line, 21, 0x12},
    {split_line, 23, 0x38},
    {split_line, 512, 0x61},
    {split_line, 514, 0x62},
    {split_line, 516, 0x63},
    {split_line, 518, 0x64},
    {split_line, 520, 0x65},
    {split_line, 522, 0x66},
    {split_line, 640, 0x06},
    {split_line, 1, 0x12},
    {split_line, 3, 0x38},
    {split_line, 512, 0x78},
    {split_line, 640, 0x01},
    {split_line, 640, 0x00},
    {split_line, 1, 0x12},
    {split_line, 3, 0x38},
    {split_line, 512, 0x61},
    {split_line, 640, 0x01},
    {split_line, 640, 0x00},
    {split_line, 640, 0x00},
    {split_line, 1, 0x12},
    {split_line, 3, 0x38},
    {split_line, 4, 0x02},
    {split_line, 5, 0x12},
    {split_line, 7, 0x38},
    {split_line, 8, 0x04},
    {split_line, 9, 0x12},
    {split_line, 11, 0x38},
    {split_line, 12, 0x06},
    {split_line, 13, 0x12},
    {split_line, 15, 0x38},
    {split_line, 16, 0x08},
    {split_line, 17, 0x12},
    {split_line, 19, 0x38},
    {split_line, 20, 0x0a},
    {split_line, 21, 0x12},
    {split_line, 23, 0x38},
    {split_line, 24, 0x0c},
    {split_line, 25, 0x12},
    {split_line, 27, 0x38},
    {split_line, 28, 0x0e},
    {split_line, 29, 0x12},
    {split_line, 31, 0x38},
    {split_line, 32, 0x10},
    {split_line, 33, 0x12},
    {split_line, 35, 0x38},
    {split_line, 36, 0x12},
    {split_line, 37, 0x12},
    {split_line, 39, 0x38},
    {split_line, 40, 0x14},
    {split_line, 41, 0x12},
    {split_line, 43, 0x38},
    {split_line, 44, 0x16},
    {split_line, 45, 0x12},
    {split_line, 47, 0x38},
    {split_line, 48, 0x18},
    {split_line, 49, 0x12},
    {split_line, 51, 0x38},
    {split_line, 52, 0x1a},
    {split_line, 53, 0x12},
    {split_line, 55, 0x38},
    {split_line, 56, 0x1c},
    {split_line, 57, 0x12},
    {split_line, 59, 0x38},
    {split_line, 60, 0x1e},
    {split_line, 61, 0x12},
    {split_line, 63, 0x38},
    {split_line, 64, 0x20},
    {split_line, 65, 0x12},
    {split_line, 67, 0x38},
    {split_line, 68, 0x22},
    {split_line, 69, 0x12},
    {split_line, 71, 0x38},
    {split_line, 72, 0x24},
    {split_line, 73, 0x12},
    {split_line, 75, 0x38},
    {split_line, 76, 0x26},
    {split_line, 77, 0x12},
    {split_line, 79, 0x38},
    {split_line, 80, 0x28},
    {split_line, 81, 0x12},
    {split_line, 83, 0x38},
    {split_line, 84, 0x2a},
    {split_line, 85, 0x12},
    {split_line, 87, 0x38},
    {split_line, 88, 0x2c},
    {split_line, 89, 0x12},
    {split_line, 91, 0x38},
    {split_line, 92, 0x2e},
    {split_line, 93, 0x12},
    {split_line, 95, 0x38},
    {split_line, 96, 0x30},
    {split_line, 97, 0x12},
    {split_line, 99, 0x38},
    {split_line, 512, 0x74},
    {split_line, 514, 0x74},
    {split_line, 516, 0x74},
    {split_line, 518, 0x74},
    {split_line, 520, 0x74},
    {split_line, 522, 0x74},
    {split_line, 524, 0x74},
    {split_line, 526, 0x74},
    {split_line, 528, 0x74},
    {split_line, 530, 0x74},
    {split_line, 532, 0x74},
    {split_line, 534, 0x74},
    {split_line, 536, 0x74},
    {split_line, 538, 0x74},
    {split_line, 540, 0x74},
    {split_line, 542, 0x74},
    {split_line, 544, 0x74},
    {split_line, 546, 0x74},
    {split_line, 548, 0x74},
    {split_line, 550, 0x74},
    {split_line, 552, 0x74},
    {split_line, 554, 0x74},
    {split_line, 556, 0x74},
    {split_line, 558, 0x74},
    {split_line, 560, 0x74},
    {split_line, 640, 0x19},
    {split_line, 1, 0x12},
    {split_line, 3, 0x38},
    {split_line, 512, 0x7a},
    {split_line, 513, 0x7a},
    {split_line, 514, 0x7a},
    {split_line, 515, 0x7a},
    {split_line, 516, 0x7a},
    {split_line, 517, 0x7a},
    {split_line, 518, 0x7a},
    {split_line, 519, 0x7a},
    {split_line, 520, 0x7a},
    {split_line, 521, 0x7a},
    {split_line, 522, 0x7a},
    {split_line, 523, 0x7a},
    {split_line, 524, 0x7a},
    {split_line, 525, 0x7a},
    {split_line, 526, 0x7a},
    {split_line, 527, 0x7a},
    {split_line, 528, 0x7a},
    {split_line, 529, 0x7a},
    {split_line, 530, 0x7a},
    {split_line, 531, 0x7a},
    {split_line, 532, 0x7a},
    {split_line, 533, 0x7a},
    {split_line, 534, 0x7a},
    {split_line, 535, 0x7a},
    {split_line, 536, 0x7a},
    {split_line, 537, 0x7a},
    {split_line, 538, 0x7a},
    {split_line, 539, 0x7a},
    {split_line, 540, 0x7a},
    {split_line, 541, 0x7a},
    {split_line, 542, 0x7a},
    {split_line, 543, 0x7a},
    {split_line, 544, 0x7a},
    {split_line, 545, 0x7a},
    {split_line, 546, 0x7a},
    {split_line, 547, 0x7a},
    {split_line, 548, 0x7a},
    {split_line, 549, 0x7a},
    {split_line, 550, 0x7a},
    {split_line, 551, 0x7a},
    {split_line, 552, 0x7a},
    {split_line, 553, 0x7a},
    {split_line, 554, 0x7a},
    {split_line, 555, 0x7a},
    {split_line, 556, 0x7a},
    {split_line, 557, 0x7a},
    {split_line, 558, 0x7a},
    {split_line, 559, 0x7a},
    {split_line, 560, 0x7a},
    {split_line, 561, 0x7a},
    {split_line, 562, 0x7a},
    {split_line, 563, 0x7a},
    {split_line, 564, 0x7a},
    {split_line, 565, 0x7a},
    {split_line, 566, 0x7a},
    {split_line, 567, 0x7a},
    {split_line, 568, 0x7a},
    {split_line, 569, 0x7a},
    {split_line, 570, 0x7a},
    {split_line, 571, 0x7a},
    {split_line, 572, 0x7a},
    {split_line, 573, 0x7a},
    {split_line, 574, 0x7a},
    {split_line, 575, 0x7a},
    {split_line, 576, 0x7a},
    {split_line, 577, 0x7a},
    {split_line, 578, 0x7a},
    {split_line, 579, 0x7a},
    {split_line, 580, 0x7a},
    {split_line, 581, 0x7a},
    {split_line, 582, 0x7a},
    {split_line, 583, 0x7a},
    {split_line, 584, 0x7a},
    {split_line, 585, 0x7a},
    {split_line, 586, 0x7a},
    {split_line, 587, 0x7a},
    {split_line, 588, 0x7a},
    {split_line, 589, 0x7a},
    {split_line, 590, 0x7a},
    {split_line, 591, 0x7a},
    {split_line, 592, 0x7a},
    {split_line, 593, 0x7a},
    {split_line, 594, 0x7a},
    {split_line, 595, 0x7a},
    {split_line, 596, 0x7a},
    {split_line, 597, 0x7a},
    {split_line, 598, 0x7a},
    {split_line, 599, 0x7a},
    {split_line, 600, 0x7a},
    {split_line, 601, 0x7a},
    {split_line, 602, 0x7a},
    {split_line, 603, 0x7a},
    {split_line, 604, 0x7a},
    {split_line, 605, 0x7a},
    {split_line, 606, 0x7a},
    {split_line, 607, 0x7a},
    {split_line, 608, 0x7a},
    {split_line, 609, 0x7a},
    {split_line, 610, 0x7a},
    {split_line, 611, 0x7a},
    {split_line, 612, 0x7a},
    {split_line, 613, 0x7a},
    {split_line, 614, 0x7a},
    {split_line, 615, 0x7a},
    {split_line, 616, 0x7a},
    {split_line, 617, 0x7a},
    {split_line, 618, 0x7a},
    {split_line, 619, 0x7a},
    {split_line, 620, 0x7a},
    {split_line, 621, 0x7a},
    {split_line, 622, 0x7a},
    {split_line, 623, 0x7a},
    {split_line, 624, 0x7a},
    {split_line, 625, 0x7a},
    {split_line, 626, 0x7a},
    {split_line, 627, 0x7a},
    {split_line, 628, 0x7a},
    {split_line, 629, 0x7a},
    {split_line, 630, 0x7a},
    {split_line, 631, 0x7a},
    {split_line, 632, 0x7a},
    {split_line, 633, 0x7a},
    {split_line, 634, 0x7a},
    {split_line, 635, 0x7a},
    {split_line, 636, 0x7a},
    {split_line, 637, 0x7a},
    {split_line, 640, 0x01},
    {split_line, 1, 0x12},
    {split_line, 3, 0x38},
    {split_line, 4, 0x02},
    {split_line, 5, 0x12},
    {split_line, 7, 0x38},
    {split_line, 512, 0x61},
    {split_line, 514, 0x62},
    {split_line, 640, 0x02},
};
// End of reference cases vnmwxqkxgq.
// Reference cases, generated: set sgpqrhvgkk, 6 cases. Do not edit by hand.
enum StatsBuffer : int8_t { stats_line };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StatsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct StatsCase {
    const char* name{};
    StatsRef input{};
    StatsRef line_words[5]{};
    int32_t line_count{};
    uint8_t enabled{};
    bool enabled_written{};
    uint8_t enabled_after{};
    /// Index into stats_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr StatsCase stats_cases[] = {
    {"set", {stats_line, 0}, {{stats_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 9u, true, 0u, 0, 0},
    {"set", {stats_line, 0}, {{stats_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 0u, true, 1u, 0, 0},
    {"set OfF", {stats_line, 0}, {{stats_line, 512}, {stats_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 9u, true, 0u, 0, 0},
    {"set on", {stats_line, 0}, {{stats_line, 512}, {stats_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 9u, true, 1u, 0, 0},
    {"set x", {stats_line, 0}, {{stats_line, 512}, {stats_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 9u, false, 0, 0, 1},
    {"set on off", {stats_line, 0}, {{stats_line, 512}, {stats_line, 516}, {stats_line, 519}, {-1, 0}, {-1, 0}}, 3, 9u, true, 1u, 1, 0},
};
enum StatsCalled : uint8_t { stats_calls_chat };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StatsCall {
    StatsCalled called{};
    uint8_t argument_count{};
    StatsRef arguments[4]{};
    StatsRef result{};
};
inline constexpr StatsCall stats_calls[] = {
    {stats_calls_chat, 4, {{-3, 0}, {-1, 2}, {-1, 0}, {-1, 10}}, {-1, 0}},
};
// End of reference cases sgpqrhvgkk.
// Reference cases, generated: set xkgxqtyjqk, 5 cases. Do not edit by hand.
enum TargetBuffer : int8_t { target_line };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TargetRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TargetCase {
    const char* name{};
    TargetRef input{};
    TargetRef line_words[5]{};
    int32_t line_count{};
    /// Bit pattern.
    uint32_t target{};
    bool target_written{};
    uint32_t target_after{};
};
inline constexpr TargetCase target_cases[] = {
    {"fps", {target_line, 0}, {{target_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 0x41500000u, true, 0x42340000u},
    {"fps -7.75", {target_line, 0}, {{target_line, 512}, {target_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x41500000u, true, 0xc0e00000u},
    {"fps 0", {target_line, 0}, {{target_line, 512}, {target_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x41500000u, true, 0x00000000u},
    {"fps 9 4", {target_line, 0}, {{target_line, 512}, {target_line, 516}, {target_line, 518}, {-1, 0}, {-1, 0}}, 3, 0x41500000u, true, 0x42340000u},
    {"fps 16777219", {target_line, 0}, {{target_line, 512}, {target_line, 516}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x41500000u, true, 0x4b800002u},
};
// End of reference cases xkgxqtyjqk.
// Reference cases, generated: set rvqrrzmghp, 6 cases. Do not edit by hand.
enum TypedBuffer : int8_t { typed_root, typed_prefs, typed_source };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TypedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TypedCase {
    const char* name{};
    TypedRef start{};
    int32_t save{};
    TypedRef root_debug{};
    uint8_t prefs_enabled{};
    TypedRef options{};
    uint32_t result{};
    /// Index into typed_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr TypedCase typed_cases[] = {
    {"echo", {typed_source, 0}, 0, {typed_prefs, 0}, 0u, {typed_root, 0}, 5u, 0, 2},
    {"other", {typed_source, 0}, 0, {typed_prefs, 0}, 0u, {typed_root, 0}, 5u, 2, 2},
    {"case 2", {-1, 0}, 0, {typed_prefs, 0}, 0u, {typed_root, 0}, 0u, 4, 0},
    {"case 3", {-1, 0}, 0, {typed_prefs, 0}, 1u, {typed_root, 0}, 5u, 4, 2},
    {"DebugRepeatLast", {typed_source, 0}, 0, {typed_prefs, 0}, 1u, {typed_root, 0}, 5u, 6, 2},
    {"last", {typed_source, 0}, 0, {typed_prefs, 0}, 1u, {typed_root, 0}, 5u, 8, 2},
};
enum TypedCalled : uint8_t { typed_calls_cheats, typed_calls_dispatch };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TypedCall {
    TypedCalled called{};
    uint8_t argument_count{};
    TypedRef arguments[2]{};
    TypedRef result{};
};
inline constexpr TypedCall typed_calls[] = {
    {typed_calls_cheats, 1, {{-1, 0}}, {-1, 0}},
    {typed_calls_dispatch, 2, {{-2, 0}, {-1, 17}}, {-1, 5}},
    {typed_calls_cheats, 1, {{-1, 0}}, {-1, 1}},
    {typed_calls_dispatch, 2, {{-2, 0}, {-1, 19}}, {-1, 5}},
    {typed_calls_cheats, 1, {{-1, 0}}, {-1, 0}},
    {typed_calls_dispatch, 2, {{-2, 0}, {-1, 23}}, {-1, 5}},
    {typed_calls_cheats, 1, {{-1, 0}}, {-1, 1}},
    {typed_calls_dispatch, 2, {{-2, 0}, {-1, 23}}, {-1, 5}},
    {typed_calls_cheats, 1, {{-1, 0}}, {-1, 0}},
    {typed_calls_dispatch, 2, {{-2, 0}, {-1, 23}}, {-1, 5}},
};
// End of reference cases rvqrrzmghp.
// Reference cases, generated: set trxpsqmmvv, 4 cases. Do not edit by hand.
enum ViewDefaultBuffer : int8_t { view_default_line, view_default_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ViewDefaultRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ViewDefaultCase {
    const char* name{};
    ViewDefaultRef input{};
    ViewDefaultRef line_words[5]{};
    int32_t line_count{};
    uint8_t game_start{};
    int32_t game_occupied{};
    uint8_t game_status{};
    int32_t game_extra{};
    uint8_t game_extra_status{};
    ViewDefaultRef match_ref{};
    /// Index into view_default_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ViewDefaultCase view_default_cases[] = {
    {"view", {view_default_line, 0}, {{view_default_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 7u, 1, 1u, 1, 2u, {view_default_game, 0}, 0, 1},
    {"view 10", {view_default_line, 0}, {{view_default_line, 512}, {view_default_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 7u, 1, 1u, 1, 2u, {view_default_game, 0}, 1, 0},
    {"view 0", {view_default_line, 0}, {{view_default_line, 512}, {view_default_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 7u, 1, 1u, 1, 2u, {view_default_game, 0}, 1, 1},
    {"view 1", {view_default_line, 0}, {{view_default_line, 512}, {view_default_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 7u, 1, 1u, 1, 2u, {view_default_game, 0}, 2, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ViewDefaultChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ViewDefaultChange view_default_changes[] = {
    {view_default_game, 12399, 0x00},
    {view_default_game, 12399, 0x00},
};
// End of reference cases trxpsqmmvv.
// Reference cases, generated: set szythsqvgv, 9 cases. Do not edit by hand.
enum ViewSeatBuffer : int8_t { view_seat_line, view_seat_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ViewSeatRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ViewSeatCase {
    const char* name{};
    ViewSeatRef input{};
    ViewSeatRef line_words[5]{};
    int32_t line_count{};
    int32_t game_present{};
    uint8_t game_status{};
    uint8_t game_seat{};
    ViewSeatRef match_ref{};
    /// Index into view_seat_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ViewSeatCase view_seat_cases[] = {
    {"view 9", {view_seat_line, 0}, {{view_seat_line, 512}, {view_seat_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 1, 1u, 9u, {view_seat_game, 0}, 0, 1},
    {"view 9", {view_seat_line, 0}, {{view_seat_line, 512}, {view_seat_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 1, 2u, 9u, {view_seat_game, 0}, 1, 1},
    {"view 265", {view_seat_line, 0}, {{view_seat_line, 512}, {view_seat_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 1, 3u, 9u, {view_seat_game, 0}, 2, 1},
    {"view 9", {view_seat_line, 0}, {{view_seat_line, 512}, {view_seat_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 1, 4u, 9u, {view_seat_game, 0}, 3, 0},
    {"view 9", {view_seat_line, 0}, {{view_seat_line, 512}, {view_seat_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 1, 0u, 9u, {view_seat_game, 0}, 3, 0},
    {"view 9", {view_seat_line, 0}, {{view_seat_line, 512}, {view_seat_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0, 2u, 9u, {view_seat_game, 0}, 3, 0},
    {"view 9", {view_seat_line, 0}, {{view_seat_line, 512}, {view_seat_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 1, 2u, 10u, {view_seat_game, 0}, 3, 0},
    {"view 10", {view_seat_line, 0}, {{view_seat_line, 512}, {view_seat_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 1, 2u, 9u, {view_seat_game, 0}, 3, 0},
    {"view -1", {view_seat_line, 0}, {{view_seat_line, 512}, {view_seat_line, 517}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 1, 2u, 9u, {view_seat_game, 0}, 3, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ViewSeatChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ViewSeatChange view_seat_changes[] = {
    {view_seat_game, 12399, 0x09},
    {view_seat_game, 12399, 0x09},
    {view_seat_game, 12399, 0x09},
};
// End of reference cases szythsqvgv.
// Reference cases, generated: set xxmqxvwpks, 6 cases. Do not edit by hand.
enum WaterBuffer : int8_t { water_line };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WaterRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WaterCase {
    const char* name{};
    WaterRef input{};
    WaterRef line_words[5]{};
    int32_t line_count{};
    /// Bit pattern.
    uint64_t frequency{};
    int32_t amplitude{};
    uint8_t enabled{};
    bool frequency_written{};
    uint64_t frequency_after{};
    bool amplitude_written{};
    int32_t amplitude_after{};
    bool enabled_written{};
    uint8_t enabled_after{};
};
inline constexpr WaterCase water_cases[] = {
    {"water", {water_line, 0}, {{water_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, 0x402a000000000000ull, 13, 0u, false, 0, false, 0, true, 1u},
    {"water Freq", {water_line, 0}, {{water_line, 512}, {water_line, 518}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0x402a000000000000ull, 13, 0u, false, 0, false, 0, false, 0},
    {"water freq 0.125", {water_line, 0}, {{water_line, 512}, {water_line, 518}, {water_line, 523}, {-1, 0}, {-1, 0}}, 3, 0x402a000000000000ull, 13, 0u, true, 0x3fc0000000000000ull, false, 0, false, 0},
    {"water AMP -7", {water_line, 0}, {{water_line, 512}, {water_line, 518}, {water_line, 522}, {-1, 0}, {-1, 0}}, 3, 0x402a000000000000ull, 13, 0u, false, 0, true, -7, false, 0},
    {"water xxx 5", {water_line, 0}, {{water_line, 512}, {water_line, 518}, {water_line, 522}, {-1, 0}, {-1, 0}}, 3, 0x402a000000000000ull, 13, 0u, false, 0, false, 0, false, 0},
    {"water Freq 0.123456789 4", {water_line, 0}, {{water_line, 512}, {water_line, 518}, {water_line, 523}, {water_line, 535}, {-1, 0}}, 4, 0x402a000000000000ull, 13, 0u, true, 0x3fbf9add3739635full, false, 0, false, 0},
};
// End of reference cases xxmqxvwpks.
// Reference cases, generated: set jwswmrpxkn, 11 cases. Do not edit by hand.
enum WeightsBuffer : int8_t { weights_line, weights_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WeightsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WeightsCase {
    const char* name{};
    WeightsRef input{};
    WeightsRef line_words[5]{};
    int32_t line_count{};
    int32_t game_present{};
    uint8_t game_status{};
    uint8_t game_seat{};
    WeightsRef match_ref{};
    /// Index into weights_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr WeightsCase weights_cases[] = {
    {"print 9 abc", {weights_line, 0}, {{weights_line, 512}, {weights_line, 518}, {weights_line, 520}, {-1, 0}, {-1, 0}}, 3, 1, 1u, 9u, {weights_game, 0}, 0, 3},
    {"print 9 abc", {weights_line, 0}, {{weights_line, 512}, {weights_line, 518}, {weights_line, 520}, {-1, 0}, {-1, 0}}, 3, 1, 2u, 9u, {weights_game, 0}, 3, 3},
    {"print 265 abc", {weights_line, 0}, {{weights_line, 512}, {weights_line, 518}, {weights_line, 522}, {-1, 0}, {-1, 0}}, 3, 1, 3u, 9u, {weights_game, 0}, 6, 3},
    {"print 9 abc", {weights_line, 0}, {{weights_line, 512}, {weights_line, 518}, {weights_line, 520}, {-1, 0}, {-1, 0}}, 3, 1, 4u, 9u, {weights_game, 0}, 9, 0},
    {"print 9 abc", {weights_line, 0}, {{weights_line, 512}, {weights_line, 518}, {weights_line, 520}, {-1, 0}, {-1, 0}}, 3, 1, 0u, 9u, {weights_game, 0}, 9, 0},
    {"print 9 abc", {weights_line, 0}, {{weights_line, 512}, {weights_line, 518}, {weights_line, 520}, {-1, 0}, {-1, 0}}, 3, 0, 2u, 9u, {weights_game, 0}, 9, 0},
    {"print 9 abc", {weights_line, 0}, {{weights_line, 512}, {weights_line, 518}, {weights_line, 520}, {-1, 0}, {-1, 0}}, 3, 1, 2u, 10u, {weights_game, 0}, 9, 0},
    {"print 10 abc", {weights_line, 0}, {{weights_line, 512}, {weights_line, 518}, {weights_line, 521}, {-1, 0}, {-1, 0}}, 3, 1, 2u, 9u, {weights_game, 0}, 9, 0},
    {"print -1 abc", {weights_line, 0}, {{weights_line, 512}, {weights_line, 518}, {weights_line, 521}, {-1, 0}, {-1, 0}}, 3, 1, 2u, 9u, {weights_game, 0}, 9, 0},
    {"print 9", {weights_line, 0}, {{weights_line, 512}, {weights_line, 518}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, 0, 0u, 0u, {weights_game, 0}, 9, 0},
    {"print 9 nofile", {weights_line, 0}, {{weights_line, 512}, {weights_line, 518}, {weights_line, 520}, {-1, 0}, {-1, 0}}, 3, 1, 2u, 0u, {weights_game, 0}, 9, 1},
};
enum WeightsCalled : uint8_t { weights_calls_open_file, weights_calls_log_weights, weights_calls_close_file };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WeightsCall {
    WeightsCalled called{};
    uint8_t argument_count{};
    WeightsRef arguments[2]{};
    WeightsRef result{};
};
inline constexpr WeightsCall weights_calls[] = {
    {weights_calls_open_file, 2, {{weights_line, 520}, {-3, 0}}, {-1, 7}},
    {weights_calls_log_weights, 2, {{-1, 9}, {-1, 7}}, {-1, 0}},
    {weights_calls_close_file, 1, {{-1, 7}}, {-1, 0}},
    {weights_calls_open_file, 2, {{weights_line, 520}, {-3, 0}}, {-1, 7}},
    {weights_calls_log_weights, 2, {{-1, 9}, {-1, 7}}, {-1, 0}},
    {weights_calls_close_file, 1, {{-1, 7}}, {-1, 0}},
    {weights_calls_open_file, 2, {{weights_line, 522}, {-3, 0}}, {-1, 7}},
    {weights_calls_log_weights, 2, {{-1, 265}, {-1, 7}}, {-1, 0}},
    {weights_calls_close_file, 1, {{-1, 7}}, {-1, 0}},
    {weights_calls_open_file, 2, {{weights_line, 520}, {-3, 0}}, {-1, 0}},
};
// End of reference cases jwswmrpxkn.
// Reference cases, generated: set qmwsrgjzpm, 6 cases. Do not edit by hand.
enum WordBuffer : int8_t { word_line };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WordRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WordCase {
    const char* name{};
    WordRef input{};
    int32_t index{};
    WordRef fallback{};
    WordRef line_words[5]{};
    int32_t line_count{};
    WordRef result{};
};
inline constexpr WordCase word_cases[] = {
    {"a -12.25", {word_line, 0}, 1, {word_line, 600}, {{word_line, 512}, {word_line, 514}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {word_line, 514}},
    {"xyz", {word_line, 0}, 0, {word_line, 600}, {{word_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {word_line, 512}},
    {"2 3", {word_line, 0}, -1, {word_line, 600}, {{word_line, 512}, {word_line, 514}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {word_line, 600}},
    {"4", {word_line, 0}, 1, {word_line, 600}, {{word_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {word_line, 600}},
    {"7", {word_line, 0}, 2, {word_line, 600}, {{word_line, 512}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1, {word_line, 600}},
    {"2 73.5e1", {word_line, 0}, 1, {word_line, 600}, {{word_line, 512}, {word_line, 514}, {-1, 0}, {-1, 0}, {-1, 0}}, 2, {word_line, 514}},
};
// End of reference cases qmwsrgjzpm.
// clang-format on

/// Replays the changed bytes on a copy and checks every byte, including untouched fields.
template <class Record, class Case, class Change>
void check_changes(
    Record before, const Record& after, const Case& c, const Change& changes, int buffer
) {
    auto* data = reinterpret_cast<unsigned char*>(&before);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        auto change = changes[c.first_change + i];
        OA_CHECK(change.buffer == buffer);
        OA_CHECK(change.offset < sizeof(Record));
        if (change.offset < sizeof(Record))
            data[change.offset] = change.value;
    }
    OA_CHECK(std::memcmp(&before, &after, sizeof(Record)) == 0);
}

CommandLine parse(const char* text) {
    CommandLine line{};
    console_tokenize_line(line, text);
    return line;
}

CommandLine input(const auto& c) {
    auto line = parse(c.line_count ? c.name : "");
    OA_CHECK(line.tokens.count == c.line_count);
    for (int32_t i = 0; i < c.line_count; ++i) {
        OA_CHECK(c.line_words[i].offset == 511 + line.tokens.words[i]);
    }
    return line;
}

/// Places each word in its fixture buffer for the byte comparison.
TokenRecord fixture_words(const CommandLine& line) {
    TokenRecord record = line.tokens;
    constexpr uint32_t local_text = 0x38001200, outer_text = 0x38001500;
    for (int32_t i = 0; i < record.count; ++i) {
        const char* word = console_get_token(line, i, nullptr);
        record.words[i] = line.caller && record.words[i] > 128
                              ? outer_text + static_cast<uint32_t>(word - line.caller->tokens.text)
                              : local_text + static_cast<uint32_t>(word - line.tokens.text);
    }
    return record;
}

void check_tokens() {
    for (const auto& c : clear_cases) {
        auto line = input(c);
        auto before = line.tokens;
        console_clear_tokens(line);
        check_changes(before, line.tokens, c, clear_changes, clear_line);
    }
    for (const auto& c : drop_cases) {
        auto line = input(c);
        auto before = line.tokens;
        console_drop_tokens(line, c.skip);
        check_changes(before, line.tokens, c, drop_changes, drop_line);
    }
    for (const auto& c : end_word_cases) {
        CommandLine line{};
        line.tokens.count = c.line_count;
        line.tokens.words[0] = static_cast<oa_ref32>(c.line_words[0].offset - 511);
        OA_CHECK(
            console_get_token(line, c.index, line.tokens.text + (c.fallback.offset - 512)) ==
            line.tokens.text + (c.result.offset - 512)
        );
    }
    for (const auto& c : word_cases) {
        const auto line = input(c);
        OA_CHECK(
            console_get_token(line, c.index, line.tokens.text + (c.fallback.offset - 512)) ==
            line.tokens.text + (c.result.offset - 512)
        );
    }
    for (const auto& c : integer_cases)
        OA_CHECK(console_get_token_int(input(c), c.index, c.fallback) == c.result);
    for (const auto& c : decimal_cases) {
        const double value =
            console_get_token_float(input(c), c.index, std::bit_cast<float>(c.fallback));
        const double expected =
            std::ldexp(static_cast<double>(c.result_low), (c.result_high & 32767) - 16383 - 63);
        OA_CHECK(value == ((c.result_high & 32768) ? -expected : expected));
    }
    for (const auto& c : split_cases) {
        CommandLine line{};
        line.tokens.count = c.line_count;
        auto before = line.tokens;
        const char* text = &c == split_cases ? "" : c.name;
        console_tokenize_line(
            line, text, c.end.buffer == split_source ? text + c.end.offset : nullptr
        );
        check_changes(before, fixture_words(line), c, split_changes, split_line);
    }
    namespace services = ::oa::ui::services;
    // The shared helper uses a negative sentinel for words that stay in place.
    OA_CHECK(services::token_argument_index("a", 3) == -1);
    OA_CHECK(services::token_argument_index("%3", 3) == -1);
    services::TokenLine no_caller{};
    services::token_line_parse(&no_caller, "%0", nullptr);
    services::token_line_expand_arguments(&no_caller, nullptr);
    OA_CHECK(no_caller.count == 1 && std::string_view(no_caller.tokens[0]) == "%0");
    const auto caller = parse("test xy z");
    services::TokenLine shared_caller{};
    services::token_line_parse(&shared_caller, "test xy z", nullptr);
    for (const auto& c : expand_cases) {
        auto line = input(c);
        const auto before = fixture_words(line);
        console_substitute_percent_args(line, caller);
        check_changes(before, fixture_words(line), c, expand_changes, expand_line);
        services::TokenLine shared{};
        services::token_line_parse(&shared, c.line_count ? c.name : "", nullptr);
        services::token_line_expand_arguments(&shared, &shared_caller);
        OA_CHECK(shared.count == c.line_count);
        for (int32_t i = 0; i < shared.count; ++i)
            OA_CHECK(std::string_view(shared.tokens[i]) == console_get_token(line, i, ""));
    }
    // A smaller pointer array still leaves the caller's next slot untouched.
    for (const auto& c : split_cases) {
        const char* words[3]{};
        char text[128]{};
        const char* source = &c == split_cases ? "" : c.name;
        const auto count = services::split_token_line(
            std::span(words).first<2>(),
            text,
            source,
            c.end.buffer == split_source ? source + c.end.offset : nullptr
        );
        uint32_t total = 0;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            auto change = split_changes[c.first_change + i];
            if (change.offset == 640)
                total = change.value;
        }
        OA_CHECK(count == static_cast<int32_t>(std::min(2u, total)));
        OA_CHECK(words[2] == nullptr);
    }
}

struct Log {
    std::vector<std::string> commands{};
    std::vector<int64_t> values{};
    std::vector<uint32_t> seats{};
    std::vector<uint32_t> flags{};
    std::string text{};
    uint32_t off{};
    int32_t key{};
    int32_t file{};
    bool readable{};
    KingdomsUnit* selected[2]{};
};

Log& log_of(void* context) {
    return *static_cast<Log*>(context);
}

void action(CommandContext& state, const CommandLine& line) {
    auto& log = log_of(state.hooks.context);
    log.commands.emplace_back(console_get_token(line, 0, ""));
    state.game.point_y = 916;
    state.game.point_x = 45;
    state.game.point_z = -12;
}

void other(CommandContext& state, const CommandLine&) {
    log_of(state.hooks.context).commands.emplace_back("fallback");
}

struct Fixture {
    std::unique_ptr<KingdomsGame> storage = std::make_unique<KingdomsGame>();
    KingdomsGame& game = *storage;
    CommandContext state{game};
    Log log{};
    settings::VisualSettings visual{};
    settings::InterfaceSettings interface_options{};
    settings::ExtraGameSettings extra{};
    KingdomsMatchSettings match{};
    CommandBinding rows[12]{};
    CommandHandler handlers[2]{action, other};

    Fixture() {
        state.visual = &visual;
        state.interface_options = &interface_options;
        state.extra = &extra;
        state.match = &match;
        state.table.rows = rows;
        state.table.handlers = handlers;
        auto& h = state.hooks;
        h.context = &log;
        h.film_directory = [](void* p, KingdomsGame&) { log_of(p).flags.push_back(1); };
        h.film_speed = [](void* p, KingdomsGame&) { log_of(p).flags.push_back(2); };
        h.stored_only = [](void* p, const KingdomsGame&) { return log_of(p).off; };
        h.set_stored_only = [](void* p, KingdomsGame&, uint32_t value) { log_of(p).off = value; };
        h.apply = [](void* p, settings::InterfaceSettings& options, int32_t a, int32_t b) {
            log_of(p).values = {options.use_default_alt, a, b};
        };
        h.send_error = [](void* p, settings::ExtraGameSettings& options, int32_t value) {
            options.carried_value = value;
            log_of(p).values.push_back(value);
        };
        h.fault = [](void* p, DebugFault kind, uint32_t size) {
            log_of(p).values = {static_cast<int>(kind), size};
        };
        h.parse_mask = [](void* p, UnitMask& mask, const char* text) -> int32_t {
            log_of(p).text = text;
            for (auto word : mask.word)
                OA_CHECK(word == 0);
            mask.word[0] = 64;
            return 1;
        };
        h.weight = [](void* p, int32_t seat, const UnitMask& mask, float value, int32_t single) {
            auto& l = log_of(p);
            OA_CHECK(mask.word[0] == 64);
            l.seats.push_back(seat);
            l.values.push_back(std::bit_cast<uint32_t>(value));
            l.flags.push_back(single);
        };
        h.limit = [](void* p, int32_t seat, const UnitMask& mask, int32_t value, int32_t single) {
            auto& l = log_of(p);
            OA_CHECK(mask.word[0] == 64);
            l.seats.push_back(seat);
            l.values.push_back(static_cast<uint32_t>(value));
            l.flags.push_back(single);
        };
    }
};

#ifndef _WIN32
/// A reference past the supplied catalogue must stop before it calls a different command.
void expect_stop(auto operation) {
    const auto child = fork();
    if (!child) {
        std::signal(SIGABRT, [](int signal) { _exit(signal); });
        operation();
        _exit(0);
    }
    OA_CHECK(child > 0);
    if (child > 0) {
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == SIGABRT);
    }
}
#endif

void check_table() {
#ifndef _WIN32
    Fixture invalid;
    const char* catalog[] = {"Alpha", "Beta"};
    invalid.state.table.names = std::span(catalog).first<1>();
    invalid.state.table.handlers = std::span(invalid.handlers).first<1>();
    expect_stop([&] { console_register_command(invalid.state.table, {2, 1, 1}); });
    console_register_command(invalid.state.table, {1, 2, 1});
    expect_stop([&] { (void)console_dispatch_command(invalid.state, parse("Alpha"), 1); });
    expect_stop([&] {
        auto line = parse("test");
        console_drop_tokens(line, 2);
    });
#endif
    for (const auto& c : reset_cases) {
        Fixture f;
        f.state.table.count = (c.end - c.begin) / 12;
        f.state.table.flag = c.flag;
        console_reset_command_table(f.state.table, static_cast<uint8_t>(c.ecx >> 24));
        OA_CHECK(
            f.state.table.count ==
            ((c.end_written ? c.end_after : c.end) - (c.begin_written ? c.begin_after : c.begin)) /
                12
        );
        OA_CHECK(f.state.table.flag == (c.flag_written ? c.flag_after : c.flag));
    }
    for (const auto& c : fallback_cases) {
        CommandTable table{};
        table.fallback = c.callback;
        table.fallback_mask = c.classes;
        console_set_fallback_handler(table, c.handler, c.mask);
        OA_CHECK(table.fallback == c.callback_after);
        OA_CHECK(table.fallback_mask == c.classes_after);
    }
    for (const auto& c : bind_cases) {
        Fixture f;
        const char* names[] = {"Alpha", c.name};
        auto& table = f.state.table;
        table.names = names;
        f.rows[0] = {
            1, static_cast<uint32_t>(c.rows_handler.offset), static_cast<uint32_t>(c.rows_mask)
        };
        table.count = 1;
        console_register_command(
            table, {2, static_cast<uint32_t>(c.handler), static_cast<uint32_t>(c.mask)}
        );
        const auto& call = bind_calls[c.first_call + 1];
        const bool inserted = call.called == bind_calls_insert;
        const size_t pos = inserted ? static_cast<size_t>(call.arguments[0].offset) / 12 : 0;
        OA_CHECK(table.count == (inserted ? 2u : 1u));
        OA_CHECK(f.rows[pos].name == (inserted ? 2u : 1u));
        if (inserted)
            OA_CHECK(
                f.rows[1 - pos].name == 1 && f.rows[1 - pos].handler == 15 &&
                f.rows[1 - pos].mask == 19
            );
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto change = bind_changes[c.first_change + i];
            OA_CHECK(change.offset / 12 == pos);
            OA_CHECK(reinterpret_cast<const unsigned char*>(f.rows)[change.offset] == change.value);
        }
    }
    for (const auto& c : register_list_cases) {
        Fixture f;
        const char* names[] = {"Alpha", "Beta"};
        auto& table = f.state.table;
        table.names = names;
        const CommandBinding list[] = {
            {c.rows_first.offset ? 1u : 0u,
             static_cast<uint32_t>(c.rows_start),
             static_cast<uint32_t>(c.rows_left)},
            {2, static_cast<uint32_t>(c.rows_finish), static_cast<uint32_t>(c.rows_right)},
            {},
            {1, 6, 22}
        };
        console_register_command_list(table, list);
        OA_CHECK(table.count == c.call_count);
        for (size_t i = 0; i < c.call_count; ++i) {
            const auto& call = register_list_calls[c.first_call + i];
            OA_CHECK(call.arguments[0].offset == (f.rows[i].name == 1 ? 48 : 54));
            OA_CHECK(f.rows[i].handler == call.arguments[1].offset);
            OA_CHECK(f.rows[i].mask == call.arguments[2].offset);
        }
    }
    for (const auto& c : dispatch_cases) {
        Fixture f;
        const char* names[] = {"Alpha"};
        auto& table = f.state.table;
        table.names = names;
        console_register_command(table, {1, 1, static_cast<uint32_t>(c.rows_mask)});
        console_set_fallback_handler(table, 2, c.classes);
        OA_CHECK(console_dispatch_command(f.state, input(c), c.mask) == c.result);
        std::vector<std::string> expected;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto type = dispatch_calls[c.first_call + i].called;
            if (type == dispatch_calls_action)
                expected.emplace_back(std::string(c.name).substr(0, std::string(c.name).find(' ')));
            if (type == dispatch_calls_other)
                expected.emplace_back("fallback");
        }
        OA_CHECK(f.log.commands == expected);
    }
}

void check_scripts() {
    for (const auto& c : script_cases) {
        Fixture f;
        const char* names[] = {"abc", "next", "/a", "test", "%2"};
        auto& table = f.state.table;
        table.names = names;
        const auto caller = parse("test abc");
        const auto text = std::string_view(c.name, c.length);
        const bool multi = text.starts_with("%0");
        console_register_command(table, {1, 1, multi ? 2u : 1u});
        console_register_command(table, {2, 1, 2});
        console_register_command(table, {3, 1, 1});
        console_register_command(table, {4, 1, 1});
        console_register_command(table, {5, 1, 8});
        console_set_fallback_handler(table, 2, 8);
        OA_CHECK(console_exec_script(f.state, text, caller, c.mask) == c.result);
        OA_CHECK(f.log.commands.size() == c.call_count);
        for (uint32_t i = 0; i < c.call_count && i < f.log.commands.size(); ++i) {
            const auto& call = script_calls[c.first_call + i];
            const auto& name = f.log.commands[i];
            const auto found = std::find(std::begin(names), std::end(names), name);
            OA_CHECK(found != std::end(names));
            for (size_t j = 0; j < table.count; ++j)
                if (name == names[f.rows[j].name - 1])
                    OA_CHECK(f.rows[j].mask == call.result.offset);
        }
    }
    for (const auto& c : history_cases) {
        Fixture f;
        f.state.developer = c.prefs_enabled;
        f.state.hooks.cheats = [](void*, const KingdomsMatchSettings&) -> uint8_t { return 0; };
        const char* names[] = {"echo", "DebugRepeatLast"};
        f.state.table.names = names;
        console_register_command(f.state.table, {1, 1, 5});
        console_register_command(f.state.table, {2, 1, 5});
        std::memcpy(f.state.previous, "last", 5);
        OA_CHECK(console_exec_typed_line(f.state, c.name, c.save) == c.result);
        std::string_view saved = "last";
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = history_calls[c.first_call + i];
            if (call.called == history_calls_save_text) {
                OA_CHECK(call.arguments[1].buffer == history_source);
                saved = std::string_view(c.name).substr(0, call.arguments[2].offset - 1);
            }
        }
        OA_CHECK(saved == f.state.previous);
    }
    for (const auto& c : typed_cases) {
        Fixture f;
        f.state.developer = c.prefs_enabled;
        f.state.hooks.cheats = [](void* p, const KingdomsMatchSettings&) -> uint8_t {
            return static_cast<uint8_t>(log_of(p).key);
        };
        const char* names[] = {"echo", "other", "last", "DebugRepeatLast"};
        f.state.table.names = names;
        for (uint32_t i = 1; i <= 4; ++i)
            console_register_command(f.state.table, {i, 1, 5});
        std::memcpy(f.state.previous, "last", 5);
        const auto* text = c.start.buffer == typed_source ? c.name : nullptr;
        if (c.call_count)
            f.log.key = static_cast<int32_t>(typed_calls[c.first_call].result.offset);
        OA_CHECK(console_exec_typed_line(f.state, text, c.save) == c.result);
        OA_CHECK(f.log.commands.size() == (c.call_count ? 1u : 0u));
        if (!c.call_count)
            continue;
        const auto mask = typed_calls[c.first_call + 1].arguments[1].offset;
        for (uint32_t bit : {1u, 2u, 4u, 8u, 16u, 32u}) {
            for (auto& row : f.rows)
                row.mask = bit;
            OA_CHECK(console_exec_typed_line(f.state, text, c.save) == (mask & bit));
        }
    }
}

template <typename Case, typename Call>
void check_include(const Case& c, const Call& calls, CommandHandler routine) {
    Fixture f;
    f.game.point_x = c.game_x;
    f.game.point_z = c.game_z;
    f.game.point_y = c.game_y;
    auto& h = f.state.hooks;
    f.log.file = static_cast<int32_t>(calls[c.first_call].result.offset);
    f.log.readable = c.call_count > 1 && calls[c.first_call + 1].result.buffer >= 0;
    h.open = [](void* p, const char* path) -> oa_ref32 {
        auto& l = log_of(p);
        l.text = path;
        l.values.push_back(1);
        return l.file;
    };
    h.read = [](void* p, const char* path, oa_ref32 file) -> std::string_view {
        auto& l = log_of(p);
        OA_CHECK(l.text == path);
        l.values.push_back(file);
        return l.readable ? "test" : "";
    };
    h.close = [](void* p, oa_ref32 file) { log_of(p).values.push_back(file); };
    const char* names[] = {"test"};
    f.state.table.names = names;
    console_register_command(f.state.table, {1, 1, 0x80000000u});
    routine(f.state, input(c));
    OA_CHECK(f.log.text == "debugdat\\foo.txt");
    OA_CHECK(f.log.values.size() == (f.log.file ? 3u : 1u));
    if (f.log.file) {
        OA_CHECK(f.log.values[1] == calls[c.first_call + 1].arguments[1].offset);
        OA_CHECK(f.log.values[2] == calls[c.first_call + c.call_count - 1].arguments[0].offset);
    }
    OA_CHECK(f.log.commands.size() == (f.log.readable ? 1u : 0u));
    OA_CHECK(
        f.game.point_x == c.game_x && f.game.point_y == c.game_y && f.game.point_z == c.game_z
    );
}

/// The full sequence includes the wildcard comparisons. The other sequence
/// checks the effects when the game resolves the pattern itself.
struct PlacementTrace {
    std::span<const VisitsCall> visits;
    std::span<const PlacementCall> effects;
    std::span<const KingdomsUnitDef> defs;
    const CommandLine& line;
    std::string_view pattern;
    float storage{};

    VisitsCall next(VisitsCalled kind) {
        OA_CHECK(!visits.empty());
        if (visits.empty())
            return {};
        const auto call = visits.front();
        visits = visits.subspan(1);
        OA_CHECK(call.called == kind);
        if (call.called != kind)
            return {};
        if (kind != visits_calls_match) {
            OA_CHECK(!effects.empty());
            if (effects.empty())
                return call;
            const auto& effect = effects.front();
            effects = effects.subspan(1);
            OA_CHECK(
                (kind == visits_calls_height && effect.called == placement_calls_height) ||
                (kind == visits_calls_place && effect.called == placement_calls_place) ||
                (kind == visits_calls_open_file && effect.called == placement_calls_open_file)
            );
            OA_CHECK(effect.argument_count == call.argument_count);
            for (uint8_t i = 0; i < effect.argument_count; ++i) {
                OA_CHECK(effect.arguments[i].buffer == call.arguments[i].buffer);
                OA_CHECK(effect.arguments[i].offset == call.arguments[i].offset);
            }
            OA_CHECK(effect.result.offset == call.result.offset);
        }
        return call;
    }
};

void check_placement() {
    static_assert(std::size(visits_cases) == std::size(placement_cases));
    for (size_t index = 0; index < std::size(placement_cases); ++index) {
        const auto& c = placement_cases[index];
        const auto& v = visits_cases[index];
        OA_CHECK(std::string_view(v.name) == c.name);
        const auto line = input(c);
        Fixture f;
        KingdomsUnitDef defs[4]{};
        PlacementTrace trace{
            std::span(visits_calls).subspan(v.first_call, v.call_count),
            std::span(placement_calls).subspan(c.first_call, c.call_count),
            defs,
            line,
            std::string_view(c.name).substr(0, std::string_view(c.name).find(' '))
        };
        for (int i = 1; i < 4; ++i) {
            std::memcpy(defs[i].unitname, "abc", 4);
            defs[i].trait_flags = OA_KINGDOMS_TRAIT_ACCEPTED;
            defs[i].total_allowed = 0xffffffffu;
            defs[i].mogrium_storage = 1;
        }
        defs[1].extent_max_x = c.defs_right;
        defs[2].extent_min_x = c.defs_left;
        defs[2].extent_max_x = c.defs_tail;
        defs[3].extent_min_x = c.defs_third;
        f.game.point_x = c.game_x;
        f.game.point_z = c.game_z;
        f.game.point_y = c.game_y;
        f.game.screen_div_x = c.game_edge;
        f.game.unit_def_count = c.game_count;
        sim::core::units::UnitEnv env{};
        env.game = &f.game;
        env.defs = defs;
        env.def_count = 4;
        // Give only the requested seat a slot for each matching definition.
        KingdomsUnit slots[4]{};
        KingdomsPlayerPool pool{};
        sim::combat::ShotEnv shots{};
        sim::visibility::SightHooks sight{};
        uint32_t draw = 1, seed = 1, grid = 0;
        if (trace.effects.front().called == placement_calls_height) {
            const auto owner = static_cast<uint8_t>(trace.effects[1].arguments[0].offset);
            auto& seat = f.game.players[owner];
            f.game.units_per_player = 3;
            seat.units_begin = 1;
            seat.units_end = 3;
            seat.units_live = 1;
            seat.float_object = 1;
            for (uint16_t slot = 1; slot <= 3; ++slot) {
                slots[slot].seat = owner + 1u;
                slots[slot].seat_byte = owner;
                slots[slot].slot_index = slot;
            }
            env.units = slots;
            env.unit_count = 4;
            env.pools = &pool;
            env.pool_count = 1;
            env.slot_seed = &seed;
            env.draw_state = &draw;
            env.sight = &sight;
            env.shots = &shots;
            shots.definitions.items = defs;
            shots.definitions.count = 4;
            shots.calls.run_script = [](void*,
                                        oa::kingdoms::oa_ref32 script,
                                        const char*,
                                        int32_t,
                                        int32_t,
                                        int32_t,
                                        int32_t,
                                        int32_t,
                                        int32_t,
                                        int32_t) { OA_CHECK(script == 0); };
            env.calls.clear_weapon_words = [](void*, KingdomsUnit&, int32_t) {};
            env.calls.ready_weapon_slot = env.calls.clear_weapon_words;
            env.calls.assign_squad = env.calls.clear_weapon_words;
            env.calls.bind_script = [](void*, KingdomsUnit&) {};
            env.calls.send_unit_spawn = [](void*, KingdomsUnit&) {};
            env.calls.mission_placed = [](void*, KingdomsGame&, KingdomsUnit&) {};
            env.calls.send_build_complete = [](void*, KingdomsUnit&, KingdomsUnit&) {};
            env.footprint.context = &grid;
            env.footprint.grid_link = [](void* p, KingdomsUnit&) {
                return static_cast<uint32_t*>(p);
            };
            env.footprint.note_motion_tick = [](void*, oa::kingdoms::oa_ref32, uint32_t) {};
            env.footprint.retarget_grid_link = [](void*, KingdomsUnit&, uint32_t) {};
            env.footprint.stamp_class_grids = [](void*, KingdomsUnit&) {};
        }
        f.state.units = &env;
        env.calls.context = &trace;
        env.calls.notify_placed = [](void* p, KingdomsUnit& unit) {
            auto& log = *static_cast<PlacementTrace*>(p);
            const auto call = log.next(visits_calls_place);
            OA_CHECK(unit.seat_byte == static_cast<uint8_t>(call.arguments[0].offset));
            OA_CHECK(unit.type_index == call.arguments[1].offset);
            if (call.arguments[2].buffer == -1)
                OA_CHECK(static_cast<uint32_t>(unit.pos_x) == call.arguments[2].offset);
            OA_CHECK(unit.pos_y == call.arguments[3].offset);
            OA_CHECK(unit.pos_z == call.arguments[4].offset);
            OA_CHECK((unit.build_remaining == 0) == (call.arguments[5].offset != 0));
            constexpr uint32_t low_flags = 3;
            OA_CHECK((unit.flags & low_flags) == call.arguments[6].offset);
            log.storage += static_cast<float>(call.arguments[9].offset);
        };
        f.state.hooks.context = &trace;
        f.state.hooks.matches = [](void* p, const char* name, const char* pattern) -> int32_t {
            auto& log = *static_cast<PlacementTrace*>(p);
            const auto call = log.next(visits_calls_match);
            const auto names = std::as_bytes(log.defs);
            const auto tokens = std::as_bytes(std::span(&log.line.tokens, 1));
            OA_CHECK(call.arguments[0].buffer == visits_defs);
            OA_CHECK(call.arguments[1].buffer == visits_line);
            OA_CHECK(static_cast<const void*>(name) == names.data() + call.arguments[0].offset);
            OA_CHECK(static_cast<const void*>(pattern) == tokens.data() + call.arguments[1].offset);
            OA_CHECK(std::string_view(name) == "abc");
            OA_CHECK(std::string_view(pattern) == log.pattern);
            return static_cast<int32_t>(call.result.offset);
        };
        f.state.hooks.open = [](void* p, const char* path) -> oa_ref32 {
            auto& log = *static_cast<PlacementTrace*>(p);
            const auto call = log.next(visits_calls_open_file);
            OA_CHECK(
                std::string_view(path) ==
                (log.pattern == "abc" ? "debugdat\\abc.txt" : "debugdat\\foo.txt")
            );
            return static_cast<oa_ref32>(call.result.offset);
        };
        f.state.heights.context = &trace;
        f.state.heights.footprint_height =
            [](void* p, const KingdomsUnitDef* def, uint32_t origin) -> uint8_t {
            auto& log = *static_cast<PlacementTrace*>(p);
            const auto call = log.next(visits_calls_height);
            OA_CHECK(call.arguments[0].buffer == visits_defs);
            OA_CHECK(
                static_cast<const void*>(def) ==
                std::as_bytes(log.defs).data() + call.arguments[0].offset
            );
            OA_CHECK(origin == call.arguments[1].offset);
            return static_cast<uint8_t>(call.result.offset);
        };
        console_spawn_or_run_debugdat(f.state, line);
        OA_CHECK(trace.visits.empty() && trace.effects.empty());
        OA_CHECK(pool.level == trace.storage);
        OA_CHECK(
            f.game.point_x == c.game_x && f.game.point_z == c.game_z && f.game.point_y == c.game_y
        );
    }
}

void check_display() {
    for (const auto& c : target_cases) {
        Fixture f;
        f.state.render_target = std::bit_cast<float>(c.target);
        console_set_render_target(f.state, input(c));
        OA_CHECK(
            std::bit_cast<uint32_t>(f.state.render_target) ==
            (c.target_written ? c.target_after : c.target)
        );
    }
    for (const auto& c : minimum_cases) {
        Fixture f;
        f.state.render_min = std::bit_cast<float>(c.minimum);
        console_set_render_min(f.state, input(c));
        OA_CHECK(
            std::bit_cast<uint32_t>(f.state.render_min) ==
            (c.minimum_written ? c.minimum_after : c.minimum)
        );
    }
    for (const auto& c : interval_cases) {
        Fixture f;
        f.state.frame_interval = std::bit_cast<float>(c.interval);
        console_set_max_fps(f.state, input(c));
        OA_CHECK(
            std::bit_cast<uint32_t>(f.state.frame_interval) ==
            (c.interval_written ? c.interval_after : c.interval)
        );
    }
    for (const auto& c : multiplier_cases) {
        Fixture f;
        f.state.vet_mul = std::bit_cast<float>(c.multiplier);
        console_set_vet_mul(f.state, input(c));
        OA_CHECK(
            std::bit_cast<uint32_t>(f.state.vet_mul) ==
            (c.multiplier_written ? c.multiplier_after : c.multiplier)
        );
    }
    for (const auto& c : share_limit_cases) {
        Fixture f;
        f.state.share_limit = std::bit_cast<float>(c.share_limit);
        console_set_share_mana_limit(f.state, input(c));
        OA_CHECK(
            std::bit_cast<uint32_t>(f.state.share_limit) ==
            (c.share_limit_written ? c.share_limit_after : c.share_limit)
        );
    }
    for (const auto& c : share_pct_cases) {
        Fixture f;
        f.state.share_pct = std::bit_cast<float>(c.share_pct);
        console_set_share_mana_pct(f.state, input(c));
        OA_CHECK(
            std::bit_cast<uint32_t>(f.state.share_pct) ==
            (c.share_pct_written ? c.share_pct_after : c.share_pct)
        );
    }
    for (const auto& c : maximum_cases) {
        Fixture f;
        f.state.vet_max = c.maximum;
        console_set_vet_max(f.state, input(c));
        OA_CHECK(f.state.vet_max == (c.maximum_written ? c.maximum_after : c.maximum));
    }
    for (const auto& c : water_cases) {
        Fixture f;
        f.state.water = c.enabled;
        f.state.amplitude = c.amplitude;
        f.state.frequency = std::bit_cast<double>(c.frequency);
        console_set_wacky_water(f.state, input(c));
        OA_CHECK(f.state.water == (c.enabled_written ? c.enabled_after : c.enabled));
        OA_CHECK(f.state.amplitude == (c.amplitude_written ? c.amplitude_after : c.amplitude));
        OA_CHECK(
            std::bit_cast<uint64_t>(f.state.frequency) ==
            (c.frequency_written ? c.frequency_after : c.frequency)
        );
    }
    for (const auto& c : contour_cases) {
        Fixture f;
        f.state.contour_first = c.first;
        f.state.contour_second = c.second;
        console_set_contour(f.state, input(c));
        OA_CHECK(
            f.state.contour_first == (c.first_written ? c.first_after : c.first) &&
            f.state.contour_second == (c.second_written ? c.second_after : c.second)
        );
    }
    for (const auto& c : lock_step_cases) {
        Fixture f;
        f.state.locked = c.locked;
        f.state.step = c.step;
        console_set_lock_updates(f.state, input(c));
        OA_CHECK(f.state.locked == (c.locked_written ? c.locked_after : c.locked));
        OA_CHECK(f.state.step == (c.step_written ? c.step_after : c.step));
    }
    for (const auto& c : kenny_cases) {
        Fixture f;
        f.visual.unit_redraw_pct = c.prefs_level;
        const auto before = f.visual;
        console_set_kenny(f.state, input(c));
        check_changes(before, f.visual, c, kenny_changes, kenny_prefs);
    }
    for (const auto& c : alt_cases) {
        Fixture f;
        f.interface_options.use_default_alt = c.prefs_flag;
        const auto before = f.interface_options;
        console_set_switch_alt(f.state, input(c));
        check_changes(before, f.interface_options, c, alt_changes, alt_prefs);
        const auto& call = alt_calls[c.first_call];
        OA_CHECK(
            f.log.values.size() == 3 && f.log.values[0] == f.interface_options.use_default_alt &&
            f.log.values[1] == call.arguments[1].offset &&
            f.log.values[2] == call.arguments[2].offset
        );
    }
    for (const auto& c : scroll_value_cases) {
        Fixture f;
        const auto before = f.interface_options;
        console_set_scroll_speed(f.state, input(c));
        check_changes(before, f.interface_options, c, scroll_value_changes, scroll_value_prefs);
    }
    for (const auto& c : error_rate_cases) {
        Fixture f;
        console_send_error(f.state, input(c));
        OA_CHECK(f.log.values.size() == c.call_count);
        if (c.call_count)
            OA_CHECK(f.extra.carried_value == error_rate_calls[c.first_call].arguments[1].offset);
    }
    for (const auto& c : debug_cases) {
        Fixture f;
        f.state.developer = c.prefs_developer;
        f.state.breaks = c.prefs_breaks;
        console_debug_break(f.state, input(c));
        OA_CHECK(f.log.values.empty());
    }
    for (const auto& c : fault_cases) {
        Fixture f;
        f.state.developer = c.prefs_developer;
        f.state.breaks = c.prefs_breaks;
        console_debug_break(f.state, input(c));
        OA_CHECK(
            fault_calls[c.first_call + c.call_count - 1].called == fault_calls_trap &&
            f.log.values.size() == 2 &&
            f.log.values[0] == static_cast<int>(DebugFault::breakpoint) && f.log.values[1] == 0
        );
    }
    // Both memory diagnostics keep requesting blocks. Check the first request at the hook.
    const auto check_request = [](const char* text, DebugFault kind) {
        Fixture f;
        f.state.developer = 1;
        f.state.breaks = 1;
        console_debug_break(f.state, parse(text));
        OA_CHECK(
            f.log.values.size() == 2 && f.log.values[0] == static_cast<int>(kind) &&
            f.log.values[1] == 33554432
        );
    };
    check_request("break 1", DebugFault::allocation);
    check_request("break 2", DebugFault::named_allocation);
}

struct ChatTrace {
    std::span<const ChatLineCall> calls;
    std::string_view text;
    const KingdomsGame& expected;
    const KingdomsGame& game;

    ChatLineCall next(ChatLineCalled kind) {
        OA_CHECK(std::memcmp(&game, &expected, sizeof(game)) == 0);
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        const auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }
};

void check_chat() {
    namespace sound = oa::kingdoms::audio::sound;
    namespace battle = oa::kingdoms::ui::hud;
    for (const auto& c : clear_chat_cases) {
        Fixture f;
        std::memset(static_cast<void*>(&f.game), 0xa5, sizeof(f.game));
        f.game.ring_write = c.game_write;
        f.game.ring_read = c.game_read;
        const auto before = std::make_unique<KingdomsGame>(f.game);
        clear_message_ring(f.game);
        check_changes(*before, f.game, c, clear_chat_changes, clear_chat_game);
    }
    for (const auto& c : chat_line_cases) {
        Fixture f;
        auto& game = f.game;
        std::memset(static_cast<void*>(&game), 0xa5, sizeof(game));
        game.ring_write = c.game_write;
        game.ring_read = c.game_read;
        game.local_seat = c.game_local;
        game.sim_tick = c.game_tick;
        game.match_phase = c.game_phase;
        f.interface_options.max_text_lines = c.options_lines;
        auto expected = std::make_unique<KingdomsGame>(game);
        for (const auto& change :
             std::span(chat_line_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == chat_line_game && change.offset < sizeof(game));
            reinterpret_cast<unsigned char*>(expected.get())[change.offset] = change.value;
        }
        auto calls = std::span(chat_line_calls).subspan(c.first_call, c.call_count);
        const char* text = c.source_first ? c.name : "";
        if (!calls.empty()) {
            const auto& copy = calls.front();
            OA_CHECK(copy.called == chat_line_calls_copy);
            OA_CHECK(copy.arguments[0].buffer == chat_line_game);
            OA_CHECK(
                copy.arguments[1].buffer == c.text.buffer &&
                copy.arguments[1].offset == c.text.offset
            );
            OA_CHECK(copy.arguments[2].offset == 298);
            OA_CHECK(
                static_cast<const void*>(game.messages[c.game_write].text) ==
                std::as_bytes(std::span(&game, 1)).data() + copy.arguments[0].offset
            );
            calls = calls.subspan(1);
        }
        ChatTrace trace{calls, text, *expected, game};
        sound::SoundGate gate{1, 1};
        sound::PlaybackState playback_state{};
        sound::PlaybackHooks audio_hooks{};
        audio_hooks.context = &trace;
        audio_hooks.find_sound = [](void*, const char* name) -> int32_t {
            OA_CHECK(std::string_view(name) == "MessageArrived");
            return 0;
        };
        audio_hooks.play_sample =
            [](
                void* p, uint32_t sample, int32_t volume, int32_t priority, int32_t, uint8_t repeat
            ) -> int32_t {
            auto& log = *static_cast<ChatTrace*>(p);
            const auto call = log.next(chat_line_calls_sound);
            OA_CHECK(sample == log.game.sound_handle[0]);
            OA_CHECK(
                priority == call.arguments[1].offset && repeat == call.arguments[2].offset &&
                volume == call.arguments[3].offset
            );
            return 1;
        };
        const sound::SoundPlayback playback{
            game, f.match, gate, playback_state, {}, {}, nullptr, nullptr, audio_hooks
        };
        f.state.playback = &playback;
        battle::Desktop desktop{game};
        f.state.desktop = &desktop;
        auto& hooks = desktop.hooks;
        hooks.context = &trace;
        hooks.gui_lock = [](void* p) {
            return static_cast<oa_ref32>(
                static_cast<ChatTrace*>(p)->next(chat_line_calls_lock).result.offset
            );
        };
        hooks.enter = [](void* p, oa_ref32 lock) {
            OA_CHECK(
                static_cast<ChatTrace*>(p)->next(chat_line_calls_enter).arguments[0].offset == lock
            );
        };
        hooks.find_panel = [](void* p, const char* name, const char* kind) {
            OA_CHECK(std::string_view(name) == "BattleMenu" && std::string_view(kind) == "Panel");
            const auto call = static_cast<ChatTrace*>(p)->next(chat_line_calls_find);
            return battle::DesktopPanel{static_cast<oa_ref32>(call.result.offset), false};
        };
        f.state.hooks.context = &trace;
        f.state.hooks.present_chat = [](void* p, oa_ref32 panel, const char* line, int32_t sender) {
            auto& log = *static_cast<ChatTrace*>(p);
            const auto call = log.next(chat_line_calls_present);
            OA_CHECK(panel == call.arguments[0].offset && sender == call.arguments[2].offset);
            OA_CHECK(call.arguments[1].buffer == chat_line_source && call.arguments[1].offset == 0);
            OA_CHECK(line == log.text.data() && line == log.text);
        };
        hooks.leave = [](void* p, oa_ref32 lock) {
            OA_CHECK(
                static_cast<ChatTrace*>(p)->next(chat_line_calls_leave).arguments[0].offset == lock
            );
        };
        net_handle_chat(
            f.state,
            c.text.buffer == chat_line_source ? text : nullptr,
            c.channel,
            c.extra,
            c.sender
        );
        OA_CHECK(trace.calls.empty());
        OA_CHECK(std::memcmp(expected.get(), &game, sizeof(game)) == 0);
    }
}

void check_notice(const KingdomsGame& game, const auto& c, const auto& calls) {
    OA_CHECK(game.ring_write == c.call_count);
    if (c.call_count) {
        const auto& call = calls[c.first_call];
        const auto& message = game.messages[0];
        OA_CHECK(message.tag == call.arguments[1].offset);
        OA_CHECK(message.code == call.arguments[2].offset);
        OA_CHECK(message.seat == call.arguments[3].offset);
    }
}

void check_switches() {
    for (const auto& c : stats_cases) {
        Fixture f;
        f.interface_options.max_text_lines = 5;
        f.game.match_phase = 3;
        f.state.stats = c.enabled;
        console_set_stats(f.state, input(c));
        OA_CHECK(f.state.stats == (c.enabled_written ? c.enabled_after : c.enabled));
        check_notice(f.game, c, stats_calls);
        if (c.call_count)
            OA_CHECK(
                std::string_view(f.game.messages[0].text) ==
                "Unknown argument.  Try \"on\" or \"off\""
            );
    }
    for (const auto& c : color_key_cases) {
        Fixture f;
        f.interface_options.max_text_lines = 5;
        f.game.match_phase = 3;
        f.state.no_color_key = c.enabled;
        console_set_no_unit_color_key(f.state, input(c));
        OA_CHECK(f.state.no_color_key == (c.enabled_written ? c.enabled_after : c.enabled));
        check_notice(f.game, c, color_key_calls);
    }
    for (const auto& c : compression_cases) {
        Fixture f;
        f.interface_options.max_text_lines = 5;
        f.game.match_phase = 3;
        f.game.send_enable = c.game_flags;
        f.log.off = c.game_off;
        console_toggle_compression(f.state, input(c));
        check_notice(f.game, c, compression_calls);
        if (c.change_count)
            OA_CHECK(f.log.off == compression_changes[c.first_change].value);
        else
            OA_CHECK(f.log.off == static_cast<uint32_t>(c.game_off));
        if (c.call_count) {
            constexpr std::string_view messages[]{
                "Ok.  Outgoing packet compression turned OFF",
                "Ok.  Outgoing packet compression turned ON"
            };
            OA_CHECK(messages[c.first_call] == f.game.messages[0].text);
        }
    }
}

void set_seat(KingdomsGame& game, const auto& c) {
    auto& p = game.players[9];
    p.occupied = c.game_present;
    p.status = c.game_status;
    p.index = c.game_seat;
}

void check_match() {
    for (const auto& c : edge_cases) {
        Fixture f;
        f.game.map_pixels_x = c.game_width;
        f.game.map_pixels_y = c.game_height;
        const auto before = f.game;
        console_set_edge(f.state, input(c));
        check_changes(before, f.game, c, edge_changes, edge_game);
    }
    for (const auto& c : move_cases) {
        Fixture f;
        f.game.point_x = c.game_x;
        f.game.point_y = c.game_y;
        const auto before = f.game;
        console_move_point(f.state, input(c));
        check_changes(before, f.game, c, move_changes, move_game);
    }
    for (const auto& c : profile_cases) {
        Fixture f;
        auto& timer = f.game.phase_timer;
        timer.phase_marks = c.game_marks;
        timer.sample_count = c.game_samples;
        timer.sample_index = c.game_index;
        const auto before = f.game;
        console_set_profile(f.state, input(c));
        check_changes(before, f.game, c, profile_changes, profile_game);
    }
    for (const auto& c : ignore_cases) {
        Fixture f;
        console_toggle_profile_ignore(f.state, input(c));
        check_changes(KingdomsGame{}, f.game, c, ignore_changes, ignore_game);
    }
    for (const auto& c : view_default_cases) {
        Fixture f;
        f.game.periodic_seat = c.game_start;
        f.game.players[0].occupied = c.game_occupied;
        f.game.players[0].status = c.game_status;
        f.game.players[10].occupied = c.game_extra;
        f.game.players[10].status = c.game_extra_status;
        const auto before = f.game;
        console_set_view_seat(f.state, input(c));
        check_changes(before, f.game, c, view_default_changes, view_default_game);
    }
    for (const auto& c : view_seat_cases) {
        Fixture f;
        set_seat(f.game, c);
        const auto before = f.game;
        console_set_view_seat(f.state, input(c));
        check_changes(before, f.game, c, view_seat_changes, view_seat_game);
    }
    for (const auto& c : directory_cases) {
        Fixture f;
        console_set_film_directory(f.state, input(c));
        auto expected = c;
        if (c.change_count) {
            const auto flag = directory_changes[c.first_change + --expected.change_count];
            OA_CHECK(f.log.flags.size() == 1 && f.log.flags[0] == flag.value);
        } else
            OA_CHECK(f.log.flags.empty());
        check_changes(KingdomsGame{}, f.game, expected, directory_changes, directory_game);
    }
    for (const auto& c : speed_cases) {
        Fixture f;
        console_set_film_speed(f.state, input(c));
        auto expected = c;
        if (c.change_count) {
            const auto flag = speed_changes[c.first_change + --expected.change_count];
            OA_CHECK(f.log.flags.size() == flag.value && f.log.flags[0] == 2);
        } else
            OA_CHECK(f.log.flags.empty());
        check_changes(KingdomsGame{}, f.game, expected, speed_changes, speed_game);
    }
    for (const auto& c : give_cases) {
        Fixture f;
        set_seat(f.game, c);
        KingdomsPlayerPool pools[10]{};
        f.state.pools = pools;
        f.game.players[0].float_object = 1;
        f.game.players[9].float_object = 10;
        pools[0].level = 5;
        pools[9].cap = 10;
        f.state.sharing.context = &f.log;
        f.state.sharing.net_send_shared_resource =
            [](void* p, uint8_t from, uint8_t to, float value, uint8_t) {
                log_of(p).values = {from, to, std::bit_cast<uint32_t>(value)};
            };
        console_give_mana(f.state, input(c));
        if (c.call_count) {
            const auto& call = give_calls[c.first_call];
            OA_CHECK(call.arguments[0].offset == offsetof(KingdomsGame, players[0]));
            OA_CHECK(call.arguments[1].offset == offsetof(KingdomsGame, players[9]));
            const auto bits = call.arguments[2].offset;
            OA_CHECK(std::bit_cast<uint32_t>(float(pools[0].requested)) == bits);
            if (c.game_status == 3)
                OA_CHECK(f.log.values.size() == 3 && f.log.values[2] == bits);
            else
                OA_CHECK(std::bit_cast<uint32_t>(float(pools[9].level)) == bits);
        } else
            OA_CHECK(pools[0].requested == 0);
    }
}

void check_ai(const auto& c, const auto& calls, CommandHandler routine) {
    Fixture f;
    // A profile can start with a directive before it selects a plan.
    if constexpr (requires { c.enabled; })
        f.state.plan_matches = c.enabled;
    auto* seats = f.game.players;
    seats[0].occupied = c.game_start;
    seats[0].squad_group = c.game_squad;
    seats[0].status = c.game_kind;
    seats[1].occupied = c.game_middle;
    seats[1].squad_group = c.game_middle_group;
    seats[1].status = c.game_middle_kind;
    seats[9].occupied = c.game_last;
    seats[9].squad_group = c.game_last_group;
    seats[9].status = c.game_last_kind;
    seats[10].occupied = 1;
    seats[10].squad_group = 42;
    seats[10].status = 2;
    const auto line = input(c);
    routine(f.state, line);
    if (!c.call_count) {
        OA_CHECK(f.log.text.empty() && f.log.seats.empty());
        return;
    }
    OA_CHECK(f.log.text == line.tokens.text + (calls[c.first_call].arguments[1].offset - 512));
    OA_CHECK(f.log.seats.size() + 1 == c.call_count);
    for (size_t i = 0; i < f.log.seats.size() && i + 1 < c.call_count; ++i) {
        const auto& call = calls[c.first_call + 1 + i];
        OA_CHECK(f.log.seats[i] == call.arguments[0].offset);
        OA_CHECK(f.log.values[i] == call.arguments[2].offset);
        OA_CHECK(f.log.flags[i] == call.arguments[3].offset);
    }
}

void check_names() {
    static_assert(std::size(name_unit_cases) == std::size(announcements_cases));
    for (size_t index = 0; index < std::size(name_unit_cases); ++index) {
        const auto& c = name_unit_cases[index];
        const auto& a = announcements_cases[index];
        OA_CHECK(std::string_view(c.name) == a.name);
        Fixture f;
        KingdomsUnit units[2]{};
        records::GivenName names[2]{};
        records::RecordSession session{f.game};
        f.game.send_enable = 1;
        auto& sender = f.game.players[0];
        sender.occupied = 1;
        sender.status = 1;
        sender.directplay_id = a.seat_id;
        auto& recipient = f.game.players[1];
        recipient.occupied = 1;
        recipient.status = 3;
        recipient.directplay_id = 101;

        struct Delivery {
            uint32_t from;
            uint32_t to;
            std::vector<uint8_t> bytes;
        };

        std::vector<Delivery> sent;
        session.relay = true;
        session.hooks.context = &sent;
        session.hooks.directed =
            [](void* p, uint32_t from, uint32_t to, std::span<const uint8_t> bytes) {
                static_cast<std::vector<Delivery>*>(p)->push_back(
                    {from, to, {bytes.begin(), bytes.end()}}
                );
                return 1u;
            };
        f.state.session = &session;
        f.state.names = names;
        units[0].slot_index = a.selected_first;
        units[1].slot_index = a.selected_second;
        for (uint16_t i = 0; i < 2; ++i) {
            units[i].seat = 1;
            f.log.selected[i] = &units[i];
        }
        f.state.hooks.selected = [](void* p) -> std::span<KingdomsUnit* const> {
            return log_of(p).selected;
        };
        console_name_unit(f.state, input(c));
        std::array<char, 64> stored{};
        for (uint32_t change = 0; change < a.change_count; ++change) {
            const auto& byte = announcements_changes[a.first_change + change];
            OA_CHECK(byte.buffer == announcements_names);
            stored[byte.offset] = static_cast<char>(byte.value);
        }
        size_t announced = 0;
        for (uint32_t i = 0; i < 2; ++i) {
            const auto& call = name_unit_calls[c.first_call + i + 1];
            OA_CHECK(
                call.called == name_unit_calls_send &&
                call.arguments[0].offset == c.selected_units[i].offset
            );
            const auto& allocation = announcements_calls[a.first_call + 1 + 2 * i];
            OA_CHECK(allocation.called == announcements_calls_allocate);
            OA_CHECK(names[i].length == allocation.arguments[1].offset);
            const char* text = stored.data() + allocation.result.offset;
            OA_CHECK(std::memcmp(names[i].text, text, 32) == 0);
            const auto& broadcast = announcements_calls[a.first_call + 2 + 2 * i];
            OA_CHECK(broadcast.called == announcements_calls_broadcast);
            if (call.arguments[2].offset)
                ++announced;
            OA_CHECK(i < sent.size());
            if (i >= sent.size())
                continue;
            const auto& message = sent[i];
            OA_CHECK(message.from == broadcast.arguments[0].offset && message.to == 101);
            OA_CHECK(message.bytes.size() == static_cast<size_t>(broadcast.arguments[2].offset));
            records::NameRecord expected{};
            expected.type = 0x0a;
            expected.slot[0] = static_cast<uint8_t>(i + 1);
            std::memcpy(expected.text, text, 32);
            OA_CHECK(
                message.bytes.size() == sizeof expected &&
                std::memcmp(message.bytes.data(), &expected, sizeof expected) == 0
            );
        }
        OA_CHECK(sent.size() == announced);
    }
}

void check_weights() {
    namespace fs = std::filesystem;
    const auto folder = oa::test::make_scratch_directory("console-weights");
    const auto original = fs::current_path();
    fs::current_path(folder);
    fs::create_directory("nofile");
    for (const auto& c : weights_cases) {
        Fixture f;
        set_seat(f.game, c);
        f.state.hooks.write_weights = [](void* p, int32_t index, std::ostream& out) {
            log_of(p).values.push_back(index);
            out << index;
        };
        console_print_weights(f.state, input(c));
        if (c.call_count > 1) {
            const auto& call = weights_calls[c.first_call + 1];
            OA_CHECK(f.log.values.size() == 1 && f.log.values[0] == call.arguments[0].offset);
            int32_t value{};
            std::ifstream("abc") >> value;
            OA_CHECK(value == call.arguments[0].offset);
            fs::remove("abc");
        } else
            OA_CHECK(f.log.values.empty() && !fs::exists("abc"));
    }
    fs::current_path(original);
    fs::remove_all(folder);
}

/// Checks the lock and panel services in order alongside the key dispatch.
struct EscapeTrace {
    Log& keys;
    std::span<const EscapeKeyCall> calls;
    uint32_t expected_flags{};

    EscapeKeyCall next(EscapeKeyCalled kind) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        const auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }
};

void check_escape(Fixture& f, const EscapeKeyCase& c) {
    namespace battle = oa::kingdoms::ui::hud;
    battle::Desktop desktop{f.game};
    f.state.desktop = &desktop;
    desktop.order_object = c.game_model;
    OA_CHECK(f.game.order_mode == c.game_mode);
    f.game.command_flags = c.game_flags;
    OA_CHECK(c.game_first.buffer == escape_key_unit && c.game_first.offset == 0);
    OA_CHECK(c.game_last.buffer == escape_key_unit && c.game_last.offset == 0);
    f.game.unit_array_begin = 1;
    f.game.unit_array_end = 1;
    static KingdomsUnit selected{};
    selected = {};
    selected.flags = c.unit_flags;

    KingdomsUnit expected_unit = selected;
    auto expected_game = std::make_unique<KingdomsGame>(f.game);
    auto expected_model = c.game_model;
    // The desktop owns the model reference separately from the match.
    constexpr size_t model = offsetof(KingdomsGame, block_after_order_def);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto change = escape_key_changes[c.first_change + i];
        const auto pos = change.offset;
        if (change.buffer == escape_key_unit)
            reinterpret_cast<unsigned char*>(&expected_unit)[pos] = change.value;
        else if (pos >= model && pos < model + sizeof(expected_model))
            reinterpret_cast<unsigned char*>(&expected_model)[pos - model] = change.value;
        else
            reinterpret_cast<unsigned char*>(expected_game.get())[pos] = change.value;
    }
    EscapeTrace trace{
        f.log, std::span(escape_key_calls).subspan(c.first_call, c.call_count), expected_unit.flags
    };
    const auto pop = trace.next(escape_key_calls_pop);
    OA_CHECK(pop.result.offset == f.log.key);

    auto& hooks = desktop.hooks;
    hooks.context = &trace;
    static Log* first_visit;
    first_visit = &f.log;
    hooks.record_at = [](oa_ref32 ref) -> void* {
        OA_CHECK(ref == 1);
        if (first_visit) {
            first_visit->values.push_back(key_calls_clear);
            first_visit = nullptr;
        }
        return &selected;
    };
    hooks.gui_lock = [](void* p) {
        auto& log = *static_cast<EscapeTrace*>(p);
        OA_CHECK(selected.flags == log.expected_flags);
        return static_cast<oa_ref32>(log.next(escape_key_calls_lock).result.offset);
    };
    hooks.enter = [](void* p, oa_ref32 lock) {
        auto& log = *static_cast<EscapeTrace*>(p);
        OA_CHECK(log.next(escape_key_calls_enter).arguments[0].offset == lock);
    };
    hooks.find_panel = [](void* p, const char* name, const char* kind) {
        auto& log = *static_cast<EscapeTrace*>(p);
        log.keys.values.push_back(key_calls_refresh);
        OA_CHECK(std::string_view(name) == "InGameDesktop" && std::string_view(kind) == "Panel");
        const auto found = log.next(escape_key_calls_find);
        const auto panel = log.next(escape_key_calls_cast_panel);
        OA_CHECK(panel.arguments[0].offset == found.result.offset);
        return battle::DesktopPanel{
            static_cast<oa_ref32>(found.result.offset), panel.result.offset != 0
        };
    };
    hooks.reset_panel = [](void* p, oa_ref32 panel) {
        auto& log = *static_cast<EscapeTrace*>(p);
        OA_CHECK(log.next(escape_key_calls_reset).arguments[0].offset == panel);
    };
    hooks.leave = [](void* p, oa_ref32 lock) {
        auto& log = *static_cast<EscapeTrace*>(p);
        OA_CHECK(log.next(escape_key_calls_leave).arguments[0].offset == lock);
    };
    hooks.release_order = [](void* p, oa_ref32 object) {
        auto& log = *static_cast<EscapeTrace*>(p);
        log.keys.values.push_back(key_calls_cancel);
        OA_CHECK(log.next(escape_key_calls_release).arguments[0].offset == object);
    };
    console_dispatch_key(f.state);
    first_visit = nullptr;
    OA_CHECK(trace.calls.empty());
    OA_CHECK(selected.flags == expected_unit.flags);
    OA_CHECK(std::memcmp(&selected, &expected_unit, sizeof(selected)) == 0);
    OA_CHECK(f.game.order_mode == expected_game->order_mode);
    OA_CHECK(f.game.command_flags == expected_game->command_flags);
    OA_CHECK(desktop.order_object == expected_model);
    OA_CHECK(std::memcmp(&f.game, expected_game.get(), sizeof(f.game)) == 0);
}

void check_keys() {
    auto escapes = std::span<const EscapeKeyCase>(escape_key_cases);
    for (const auto& c : key_cases) {
        Fixture f;
        f.game.order_mode = c.game_mode;
        f.log.key = static_cast<int32_t>(key_calls[c.first_call].result.offset);
        auto& h = f.state.hooks;
        h.pop_key = [](void* p) {
            auto& l = log_of(p);
            l.values.push_back(key_calls_pop);
            return l.key;
        };
        h.show_dialog = [](void* p, KingdomsGame&) { log_of(p).values.push_back(key_calls_show); };
        h.run_binding = [](void* p, int32_t code) {
            log_of(p).values.push_back(key_calls_bind);
            log_of(p).key = code;
        };
        if (f.log.key == 27 && !escapes.empty()) {
            check_escape(f, escapes.front());
            escapes = escapes.subspan(1);
        } else
            console_dispatch_key(f.state);
        OA_CHECK(c.call_count == f.log.values.size());
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = key_calls[c.first_call + i];
            OA_CHECK(i < f.log.values.size() && f.log.values[i] == call.called);
            if (call.called == key_calls_bind)
                OA_CHECK(f.log.key == call.arguments[0].offset);
        }
    }
    OA_CHECK(escapes.empty());
}
} // namespace

int main() {
    check_tokens();
    check_table();
    check_scripts();
    for (const auto& c : include_script_cases)
        check_include(c, include_script_calls, console_include_debugdat);
    for (const auto& c : spawn_cases)
        check_include(c, spawn_calls, console_spawn_or_run_debugdat);
    check_placement();
    check_display();
    check_chat();
    check_switches();
    check_match();
    for (const auto& c : initial_weight_cases)
        check_ai(c, initial_weight_calls, console_set_ai_weight);
    for (const auto& c : initial_limit_cases)
        check_ai(c, initial_limit_calls, console_set_ai_limit);
    for (const auto& c : ai_weight_cases)
        check_ai(c, ai_weight_calls, console_set_ai_weight);
    for (const auto& c : ai_limit_cases)
        check_ai(c, ai_limit_calls, console_set_ai_limit);
    check_names();
    check_weights();
    check_keys();
    return oa::test::check_exit_status();
}
