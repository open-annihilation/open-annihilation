// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Wave output, sample lifetime and match sounds requested by unit scripts.

#include "oa/kingdoms/audio/sound.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstring>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms::audio::sound;
using oa::audio::Mixer;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsMatchSettings;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;

// Reference cases, generated: set jzgtvnqkpg, 7 cases. Do not edit by hand.
enum VoicesBuffer : int8_t { voices_mixer };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VoicesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct VoicesCase {
    const char* name{};
    VoicesRef device{};
    int32_t mixer_limit{};
    int32_t mixer_count{};
    int32_t result{};
};

inline constexpr VoicesCase voices_cases[] = {
    {"muted", {voices_mixer, 0}, 0, 0, 0},
    {"free", {voices_mixer, 0}, 8, 1, 7},
    {"one left", {voices_mixer, 0}, 32, 31, 1},
    {"full", {voices_mixer, 0}, 8, 8, 0},
    {"lowered limit", {voices_mixer, 0}, 2, 9, 0},
    {"signed wrap", {voices_mixer, 0}, (-2147483647 - 1), 1, 2147483647},
    {"signed high bit", {voices_mixer, 0}, 2147483647, -1, 0},
};
// End of reference cases jzgtvnqkpg.

// Reference cases, generated: set vqmxpxqtxk, 3 cases. Do not edit by hand.
enum ReleaseBuffer : int8_t { release_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseCase {
    uint32_t sample{};
    uint32_t game_device{};
    ReleaseRef match{};
    /// Index into release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseCase release_cases[] = {
    {3u, 93u, {release_game, 0}, 0, 1},
    {0u, 93u, {release_game, 0}, 1, 1},
    {1u, 93u, {release_game, 0}, 2, 1},
};

enum ReleaseCalled : uint8_t { release_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseCall {
    ReleaseCalled called{};
    uint8_t argument_count{};
    ReleaseRef arguments[2]{};
    ReleaseRef result{};
};

inline constexpr ReleaseCall release_calls[] = {
    {release_calls_release, 2, {{-1, 93}, {-1, 3}}, {-1, 0}},
    {release_calls_release, 2, {{-1, 93}, {-1, 0}}, {-1, 0}},
    {release_calls_release, 2, {{-1, 93}, {-1, 1}}, {-1, 0}},
};

// End of reference cases vqmxpxqtxk.
// Reference cases, generated: set hzmwysgstp, 4 cases. Do not edit by hand.
enum WaveBuffer : int8_t { wave_device };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WaveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WaveCase {
    WaveRef self{};
    uint32_t enumerate{};
    uint32_t read_level{};
    /// Index into wave_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wave_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WaveCase wave_cases[] = {
    {{wave_device, 0}, 131088u, 131104u, 0, 8, 0, 3},
    {{wave_device, 0}, 131088u, 131104u, 8, 8, 3, 1},
    {{wave_device, 0}, 131088u, 131104u, 16, 8, 4, 2},
    {{wave_device, 0}, 131088u, 131104u, 24, 8, 6, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WaveChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WaveChange wave_changes[] = {
    {wave_device, 4, 0x03},  {wave_device, 5, 0x00},  {wave_device, 6, 0x00},
    {wave_device, 7, 0x00},  {wave_device, 8, 0xcd},  {wave_device, 9, 0x8a},
    {wave_device, 10, 0x00}, {wave_device, 11, 0x00}, {wave_device, 4, 0x00},
    {wave_device, 5, 0x00},  {wave_device, 6, 0x00},  {wave_device, 7, 0x00},
    {wave_device, 8, 0xff},  {wave_device, 9, 0xff},  {wave_device, 10, 0xff},
    {wave_device, 11, 0xff}, {wave_device, 4, 0x01},  {wave_device, 5, 0x00},
    {wave_device, 6, 0x00},  {wave_device, 7, 0x00},  {wave_device, 8, 0xff},
    {wave_device, 9, 0xff},  {wave_device, 10, 0xff}, {wave_device, 11, 0xff},
    {wave_device, 4, 0x01},  {wave_device, 5, 0x00},  {wave_device, 6, 0x00},
    {wave_device, 7, 0x00},  {wave_device, 8, 0xcd},  {wave_device, 9, 0x8a},
    {wave_device, 10, 0x00}, {wave_device, 11, 0x00},
};

enum WaveCalled : uint8_t { wave_calls_count, wave_calls_volume };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WaveCall {
    WaveCalled called{};
    uint8_t argument_count{};
    WaveRef arguments[2]{};
    WaveRef result{};
};

inline constexpr WaveCall wave_calls[] = {
    {wave_calls_count, 0, {}, {-1, 3}},
    {wave_calls_volume, 2, {{-1, 0}, {-2, 0}}, {-1, 1}},
    {wave_calls_volume, 2, {{-1, 1}, {-2, 0}}, {-1, 0}},
    {wave_calls_count, 0, {}, {-1, 0}},
    {wave_calls_count, 0, {}, {-1, 1}},
    {wave_calls_volume, 2, {{-1, 0}, {-2, 0}}, {-1, 1}},
    {wave_calls_count, 0, {}, {-1, 1}},
    {wave_calls_volume, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
};

// End of reference cases hzmwysgstp.
// Reference cases, generated: set yqtqzmpvzz, 1 case. Do not edit by hand.
enum StartupBuffer : int8_t { startup_device };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StartupRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StartupCase {
    StartupRef self{};
    uint32_t enumerate{};
    uint32_t read_level{};
    StartupRef result{};
    /// Index into startup_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into startup_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StartupCase startup_cases[] = {
    {{startup_device, 0}, 131088u, 131104u, {startup_device, 0}, 0, 684, 0, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StartupChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StartupChange startup_changes[] = {
    {startup_device, 0, 0x00},    {startup_device, 1, 0x00},    {startup_device, 2, 0x00},
    {startup_device, 3, 0x00},    {startup_device, 4, 0x03},    {startup_device, 5, 0x00},
    {startup_device, 6, 0x00},    {startup_device, 7, 0x00},    {startup_device, 8, 0xcd},
    {startup_device, 9, 0x8a},    {startup_device, 10, 0x00},   {startup_device, 11, 0x00},
    {startup_device, 16, 0x08},   {startup_device, 17, 0x00},   {startup_device, 18, 0x00},
    {startup_device, 19, 0x00},   {startup_device, 20, 0x00},   {startup_device, 21, 0x00},
    {startup_device, 22, 0x00},   {startup_device, 23, 0x00},   {startup_device, 24, 0x01},
    {startup_device, 25, 0x00},   {startup_device, 26, 0x00},   {startup_device, 27, 0x00},
    {startup_device, 40, 0x00},   {startup_device, 41, 0x00},   {startup_device, 42, 0x00},
    {startup_device, 43, 0x00},   {startup_device, 44, 0x00},   {startup_device, 45, 0x00},
    {startup_device, 46, 0x00},   {startup_device, 47, 0x00},   {startup_device, 48, 0x00},
    {startup_device, 49, 0x00},   {startup_device, 50, 0x00},   {startup_device, 51, 0x00},
    {startup_device, 52, 0x04},   {startup_device, 53, 0x00},   {startup_device, 54, 0x00},
    {startup_device, 55, 0x00},   {startup_device, 56, 0x00},   {startup_device, 57, 0x00},
    {startup_device, 58, 0x00},   {startup_device, 59, 0x00},   {startup_device, 60, 0x00},
    {startup_device, 61, 0x00},   {startup_device, 62, 0x00},   {startup_device, 63, 0x00},
    {startup_device, 64, 0x00},   {startup_device, 65, 0x00},   {startup_device, 66, 0x00},
    {startup_device, 67, 0x00},   {startup_device, 68, 0x00},   {startup_device, 69, 0x00},
    {startup_device, 70, 0x00},   {startup_device, 71, 0x00},   {startup_device, 72, 0x04},
    {startup_device, 73, 0x00},   {startup_device, 74, 0x00},   {startup_device, 75, 0x00},
    {startup_device, 76, 0x00},   {startup_device, 77, 0x00},   {startup_device, 78, 0x00},
    {startup_device, 79, 0x00},   {startup_device, 80, 0x00},   {startup_device, 81, 0x00},
    {startup_device, 82, 0x00},   {startup_device, 83, 0x00},   {startup_device, 84, 0x00},
    {startup_device, 85, 0x00},   {startup_device, 86, 0x00},   {startup_device, 87, 0x00},
    {startup_device, 88, 0x00},   {startup_device, 89, 0x00},   {startup_device, 90, 0x00},
    {startup_device, 91, 0x00},   {startup_device, 92, 0x04},   {startup_device, 93, 0x00},
    {startup_device, 94, 0x00},   {startup_device, 95, 0x00},   {startup_device, 96, 0x00},
    {startup_device, 97, 0x00},   {startup_device, 98, 0x00},   {startup_device, 99, 0x00},
    {startup_device, 100, 0x00},  {startup_device, 101, 0x00},  {startup_device, 102, 0x00},
    {startup_device, 103, 0x00},  {startup_device, 104, 0x00},  {startup_device, 105, 0x00},
    {startup_device, 106, 0x00},  {startup_device, 107, 0x00},  {startup_device, 108, 0x00},
    {startup_device, 109, 0x00},  {startup_device, 110, 0x00},  {startup_device, 111, 0x00},
    {startup_device, 112, 0x04},  {startup_device, 113, 0x00},  {startup_device, 114, 0x00},
    {startup_device, 115, 0x00},  {startup_device, 116, 0x00},  {startup_device, 117, 0x00},
    {startup_device, 118, 0x00},  {startup_device, 119, 0x00},  {startup_device, 120, 0x00},
    {startup_device, 121, 0x00},  {startup_device, 122, 0x00},  {startup_device, 123, 0x00},
    {startup_device, 124, 0x00},  {startup_device, 125, 0x00},  {startup_device, 126, 0x00},
    {startup_device, 127, 0x00},  {startup_device, 128, 0x00},  {startup_device, 129, 0x00},
    {startup_device, 130, 0x00},  {startup_device, 131, 0x00},  {startup_device, 132, 0x04},
    {startup_device, 133, 0x00},  {startup_device, 134, 0x00},  {startup_device, 135, 0x00},
    {startup_device, 136, 0x00},  {startup_device, 137, 0x00},  {startup_device, 138, 0x00},
    {startup_device, 139, 0x00},  {startup_device, 140, 0x00},  {startup_device, 141, 0x00},
    {startup_device, 142, 0x00},  {startup_device, 143, 0x00},  {startup_device, 144, 0x00},
    {startup_device, 145, 0x00},  {startup_device, 146, 0x00},  {startup_device, 147, 0x00},
    {startup_device, 148, 0x00},  {startup_device, 149, 0x00},  {startup_device, 150, 0x00},
    {startup_device, 151, 0x00},  {startup_device, 152, 0x04},  {startup_device, 153, 0x00},
    {startup_device, 154, 0x00},  {startup_device, 155, 0x00},  {startup_device, 156, 0x00},
    {startup_device, 157, 0x00},  {startup_device, 158, 0x00},  {startup_device, 159, 0x00},
    {startup_device, 160, 0x00},  {startup_device, 161, 0x00},  {startup_device, 162, 0x00},
    {startup_device, 163, 0x00},  {startup_device, 164, 0x00},  {startup_device, 165, 0x00},
    {startup_device, 166, 0x00},  {startup_device, 167, 0x00},  {startup_device, 168, 0x00},
    {startup_device, 169, 0x00},  {startup_device, 170, 0x00},  {startup_device, 171, 0x00},
    {startup_device, 172, 0x04},  {startup_device, 173, 0x00},  {startup_device, 174, 0x00},
    {startup_device, 175, 0x00},  {startup_device, 176, 0x00},  {startup_device, 177, 0x00},
    {startup_device, 178, 0x00},  {startup_device, 179, 0x00},  {startup_device, 180, 0x00},
    {startup_device, 181, 0x00},  {startup_device, 182, 0x00},  {startup_device, 183, 0x00},
    {startup_device, 184, 0x00},  {startup_device, 185, 0x00},  {startup_device, 186, 0x00},
    {startup_device, 187, 0x00},  {startup_device, 188, 0x00},  {startup_device, 189, 0x00},
    {startup_device, 190, 0x00},  {startup_device, 191, 0x00},  {startup_device, 192, 0x04},
    {startup_device, 193, 0x00},  {startup_device, 194, 0x00},  {startup_device, 195, 0x00},
    {startup_device, 196, 0x00},  {startup_device, 197, 0x00},  {startup_device, 198, 0x00},
    {startup_device, 199, 0x00},  {startup_device, 200, 0x00},  {startup_device, 201, 0x00},
    {startup_device, 202, 0x00},  {startup_device, 203, 0x00},  {startup_device, 204, 0x00},
    {startup_device, 205, 0x00},  {startup_device, 206, 0x00},  {startup_device, 207, 0x00},
    {startup_device, 208, 0x00},  {startup_device, 209, 0x00},  {startup_device, 210, 0x00},
    {startup_device, 211, 0x00},  {startup_device, 212, 0x04},  {startup_device, 213, 0x00},
    {startup_device, 214, 0x00},  {startup_device, 215, 0x00},  {startup_device, 216, 0x00},
    {startup_device, 217, 0x00},  {startup_device, 218, 0x00},  {startup_device, 219, 0x00},
    {startup_device, 220, 0x00},  {startup_device, 221, 0x00},  {startup_device, 222, 0x00},
    {startup_device, 223, 0x00},  {startup_device, 224, 0x00},  {startup_device, 225, 0x00},
    {startup_device, 226, 0x00},  {startup_device, 227, 0x00},  {startup_device, 228, 0x00},
    {startup_device, 229, 0x00},  {startup_device, 230, 0x00},  {startup_device, 231, 0x00},
    {startup_device, 232, 0x04},  {startup_device, 233, 0x00},  {startup_device, 234, 0x00},
    {startup_device, 235, 0x00},  {startup_device, 236, 0x00},  {startup_device, 237, 0x00},
    {startup_device, 238, 0x00},  {startup_device, 239, 0x00},  {startup_device, 240, 0x00},
    {startup_device, 241, 0x00},  {startup_device, 242, 0x00},  {startup_device, 243, 0x00},
    {startup_device, 244, 0x00},  {startup_device, 245, 0x00},  {startup_device, 246, 0x00},
    {startup_device, 247, 0x00},  {startup_device, 248, 0x00},  {startup_device, 249, 0x00},
    {startup_device, 250, 0x00},  {startup_device, 251, 0x00},  {startup_device, 252, 0x04},
    {startup_device, 253, 0x00},  {startup_device, 254, 0x00},  {startup_device, 255, 0x00},
    {startup_device, 256, 0x00},  {startup_device, 257, 0x00},  {startup_device, 258, 0x00},
    {startup_device, 259, 0x00},  {startup_device, 260, 0x00},  {startup_device, 261, 0x00},
    {startup_device, 262, 0x00},  {startup_device, 263, 0x00},  {startup_device, 264, 0x00},
    {startup_device, 265, 0x00},  {startup_device, 266, 0x00},  {startup_device, 267, 0x00},
    {startup_device, 268, 0x00},  {startup_device, 269, 0x00},  {startup_device, 270, 0x00},
    {startup_device, 271, 0x00},  {startup_device, 272, 0x04},  {startup_device, 273, 0x00},
    {startup_device, 274, 0x00},  {startup_device, 275, 0x00},  {startup_device, 276, 0x00},
    {startup_device, 277, 0x00},  {startup_device, 278, 0x00},  {startup_device, 279, 0x00},
    {startup_device, 280, 0x00},  {startup_device, 281, 0x00},  {startup_device, 282, 0x00},
    {startup_device, 283, 0x00},  {startup_device, 284, 0x00},  {startup_device, 285, 0x00},
    {startup_device, 286, 0x00},  {startup_device, 287, 0x00},  {startup_device, 288, 0x00},
    {startup_device, 289, 0x00},  {startup_device, 290, 0x00},  {startup_device, 291, 0x00},
    {startup_device, 292, 0x04},  {startup_device, 293, 0x00},  {startup_device, 294, 0x00},
    {startup_device, 295, 0x00},  {startup_device, 296, 0x00},  {startup_device, 297, 0x00},
    {startup_device, 298, 0x00},  {startup_device, 299, 0x00},  {startup_device, 300, 0x00},
    {startup_device, 301, 0x00},  {startup_device, 302, 0x00},  {startup_device, 303, 0x00},
    {startup_device, 304, 0x00},  {startup_device, 305, 0x00},  {startup_device, 306, 0x00},
    {startup_device, 307, 0x00},  {startup_device, 308, 0x00},  {startup_device, 309, 0x00},
    {startup_device, 310, 0x00},  {startup_device, 311, 0x00},  {startup_device, 312, 0x04},
    {startup_device, 313, 0x00},  {startup_device, 314, 0x00},  {startup_device, 315, 0x00},
    {startup_device, 316, 0x00},  {startup_device, 317, 0x00},  {startup_device, 318, 0x00},
    {startup_device, 319, 0x00},  {startup_device, 320, 0x00},  {startup_device, 321, 0x00},
    {startup_device, 322, 0x00},  {startup_device, 323, 0x00},  {startup_device, 324, 0x00},
    {startup_device, 325, 0x00},  {startup_device, 326, 0x00},  {startup_device, 327, 0x00},
    {startup_device, 328, 0x00},  {startup_device, 329, 0x00},  {startup_device, 330, 0x00},
    {startup_device, 331, 0x00},  {startup_device, 332, 0x04},  {startup_device, 333, 0x00},
    {startup_device, 334, 0x00},  {startup_device, 335, 0x00},  {startup_device, 336, 0x00},
    {startup_device, 337, 0x00},  {startup_device, 338, 0x00},  {startup_device, 339, 0x00},
    {startup_device, 340, 0x00},  {startup_device, 341, 0x00},  {startup_device, 342, 0x00},
    {startup_device, 343, 0x00},  {startup_device, 344, 0x00},  {startup_device, 345, 0x00},
    {startup_device, 346, 0x00},  {startup_device, 347, 0x00},  {startup_device, 348, 0x00},
    {startup_device, 349, 0x00},  {startup_device, 350, 0x00},  {startup_device, 351, 0x00},
    {startup_device, 352, 0x04},  {startup_device, 353, 0x00},  {startup_device, 354, 0x00},
    {startup_device, 355, 0x00},  {startup_device, 356, 0x00},  {startup_device, 357, 0x00},
    {startup_device, 358, 0x00},  {startup_device, 359, 0x00},  {startup_device, 360, 0x00},
    {startup_device, 361, 0x00},  {startup_device, 362, 0x00},  {startup_device, 363, 0x00},
    {startup_device, 364, 0x00},  {startup_device, 365, 0x00},  {startup_device, 366, 0x00},
    {startup_device, 367, 0x00},  {startup_device, 368, 0x00},  {startup_device, 369, 0x00},
    {startup_device, 370, 0x00},  {startup_device, 371, 0x00},  {startup_device, 372, 0x04},
    {startup_device, 373, 0x00},  {startup_device, 374, 0x00},  {startup_device, 375, 0x00},
    {startup_device, 376, 0x00},  {startup_device, 377, 0x00},  {startup_device, 378, 0x00},
    {startup_device, 379, 0x00},  {startup_device, 380, 0x00},  {startup_device, 381, 0x00},
    {startup_device, 382, 0x00},  {startup_device, 383, 0x00},  {startup_device, 384, 0x00},
    {startup_device, 385, 0x00},  {startup_device, 386, 0x00},  {startup_device, 387, 0x00},
    {startup_device, 388, 0x00},  {startup_device, 389, 0x00},  {startup_device, 390, 0x00},
    {startup_device, 391, 0x00},  {startup_device, 392, 0x04},  {startup_device, 393, 0x00},
    {startup_device, 394, 0x00},  {startup_device, 395, 0x00},  {startup_device, 396, 0x00},
    {startup_device, 397, 0x00},  {startup_device, 398, 0x00},  {startup_device, 399, 0x00},
    {startup_device, 400, 0x00},  {startup_device, 401, 0x00},  {startup_device, 402, 0x00},
    {startup_device, 403, 0x00},  {startup_device, 404, 0x00},  {startup_device, 405, 0x00},
    {startup_device, 406, 0x00},  {startup_device, 407, 0x00},  {startup_device, 408, 0x00},
    {startup_device, 409, 0x00},  {startup_device, 410, 0x00},  {startup_device, 411, 0x00},
    {startup_device, 412, 0x04},  {startup_device, 413, 0x00},  {startup_device, 414, 0x00},
    {startup_device, 415, 0x00},  {startup_device, 416, 0x00},  {startup_device, 417, 0x00},
    {startup_device, 418, 0x00},  {startup_device, 419, 0x00},  {startup_device, 420, 0x00},
    {startup_device, 421, 0x00},  {startup_device, 422, 0x00},  {startup_device, 423, 0x00},
    {startup_device, 424, 0x00},  {startup_device, 425, 0x00},  {startup_device, 426, 0x00},
    {startup_device, 427, 0x00},  {startup_device, 428, 0x00},  {startup_device, 429, 0x00},
    {startup_device, 430, 0x00},  {startup_device, 431, 0x00},  {startup_device, 432, 0x04},
    {startup_device, 433, 0x00},  {startup_device, 434, 0x00},  {startup_device, 435, 0x00},
    {startup_device, 436, 0x00},  {startup_device, 437, 0x00},  {startup_device, 438, 0x00},
    {startup_device, 439, 0x00},  {startup_device, 440, 0x00},  {startup_device, 441, 0x00},
    {startup_device, 442, 0x00},  {startup_device, 443, 0x00},  {startup_device, 444, 0x00},
    {startup_device, 445, 0x00},  {startup_device, 446, 0x00},  {startup_device, 447, 0x00},
    {startup_device, 448, 0x00},  {startup_device, 449, 0x00},  {startup_device, 450, 0x00},
    {startup_device, 451, 0x00},  {startup_device, 452, 0x04},  {startup_device, 453, 0x00},
    {startup_device, 454, 0x00},  {startup_device, 455, 0x00},  {startup_device, 456, 0x00},
    {startup_device, 457, 0x00},  {startup_device, 458, 0x00},  {startup_device, 459, 0x00},
    {startup_device, 460, 0x00},  {startup_device, 461, 0x00},  {startup_device, 462, 0x00},
    {startup_device, 463, 0x00},  {startup_device, 464, 0x00},  {startup_device, 465, 0x00},
    {startup_device, 466, 0x00},  {startup_device, 467, 0x00},  {startup_device, 468, 0x00},
    {startup_device, 469, 0x00},  {startup_device, 470, 0x00},  {startup_device, 471, 0x00},
    {startup_device, 472, 0x04},  {startup_device, 473, 0x00},  {startup_device, 474, 0x00},
    {startup_device, 475, 0x00},  {startup_device, 476, 0x00},  {startup_device, 477, 0x00},
    {startup_device, 478, 0x00},  {startup_device, 479, 0x00},  {startup_device, 480, 0x00},
    {startup_device, 481, 0x00},  {startup_device, 482, 0x00},  {startup_device, 483, 0x00},
    {startup_device, 484, 0x00},  {startup_device, 485, 0x00},  {startup_device, 486, 0x00},
    {startup_device, 487, 0x00},  {startup_device, 488, 0x00},  {startup_device, 489, 0x00},
    {startup_device, 490, 0x00},  {startup_device, 491, 0x00},  {startup_device, 492, 0x04},
    {startup_device, 493, 0x00},  {startup_device, 494, 0x00},  {startup_device, 495, 0x00},
    {startup_device, 496, 0x00},  {startup_device, 497, 0x00},  {startup_device, 498, 0x00},
    {startup_device, 499, 0x00},  {startup_device, 500, 0x00},  {startup_device, 501, 0x00},
    {startup_device, 502, 0x00},  {startup_device, 503, 0x00},  {startup_device, 504, 0x00},
    {startup_device, 505, 0x00},  {startup_device, 506, 0x00},  {startup_device, 507, 0x00},
    {startup_device, 508, 0x00},  {startup_device, 509, 0x00},  {startup_device, 510, 0x00},
    {startup_device, 511, 0x00},  {startup_device, 512, 0x04},  {startup_device, 513, 0x00},
    {startup_device, 514, 0x00},  {startup_device, 515, 0x00},  {startup_device, 516, 0x00},
    {startup_device, 517, 0x00},  {startup_device, 518, 0x00},  {startup_device, 519, 0x00},
    {startup_device, 520, 0x00},  {startup_device, 521, 0x00},  {startup_device, 522, 0x00},
    {startup_device, 523, 0x00},  {startup_device, 524, 0x00},  {startup_device, 525, 0x00},
    {startup_device, 526, 0x00},  {startup_device, 527, 0x00},  {startup_device, 528, 0x00},
    {startup_device, 529, 0x00},  {startup_device, 530, 0x00},  {startup_device, 531, 0x00},
    {startup_device, 532, 0x04},  {startup_device, 533, 0x00},  {startup_device, 534, 0x00},
    {startup_device, 535, 0x00},  {startup_device, 536, 0x00},  {startup_device, 537, 0x00},
    {startup_device, 538, 0x00},  {startup_device, 539, 0x00},  {startup_device, 540, 0x00},
    {startup_device, 541, 0x00},  {startup_device, 542, 0x00},  {startup_device, 543, 0x00},
    {startup_device, 544, 0x00},  {startup_device, 545, 0x00},  {startup_device, 546, 0x00},
    {startup_device, 547, 0x00},  {startup_device, 548, 0x00},  {startup_device, 549, 0x00},
    {startup_device, 550, 0x00},  {startup_device, 551, 0x00},  {startup_device, 552, 0x04},
    {startup_device, 553, 0x00},  {startup_device, 554, 0x00},  {startup_device, 555, 0x00},
    {startup_device, 556, 0x00},  {startup_device, 557, 0x00},  {startup_device, 558, 0x00},
    {startup_device, 559, 0x00},  {startup_device, 560, 0x00},  {startup_device, 561, 0x00},
    {startup_device, 562, 0x00},  {startup_device, 563, 0x00},  {startup_device, 564, 0x00},
    {startup_device, 565, 0x00},  {startup_device, 566, 0x00},  {startup_device, 567, 0x00},
    {startup_device, 568, 0x00},  {startup_device, 569, 0x00},  {startup_device, 570, 0x00},
    {startup_device, 571, 0x00},  {startup_device, 572, 0x04},  {startup_device, 573, 0x00},
    {startup_device, 574, 0x00},  {startup_device, 575, 0x00},  {startup_device, 576, 0x00},
    {startup_device, 577, 0x00},  {startup_device, 578, 0x00},  {startup_device, 579, 0x00},
    {startup_device, 580, 0x00},  {startup_device, 581, 0x00},  {startup_device, 582, 0x00},
    {startup_device, 583, 0x00},  {startup_device, 584, 0x00},  {startup_device, 585, 0x00},
    {startup_device, 586, 0x00},  {startup_device, 587, 0x00},  {startup_device, 588, 0x00},
    {startup_device, 589, 0x00},  {startup_device, 590, 0x00},  {startup_device, 591, 0x00},
    {startup_device, 592, 0x04},  {startup_device, 593, 0x00},  {startup_device, 594, 0x00},
    {startup_device, 595, 0x00},  {startup_device, 596, 0x00},  {startup_device, 597, 0x00},
    {startup_device, 598, 0x00},  {startup_device, 599, 0x00},  {startup_device, 600, 0x00},
    {startup_device, 601, 0x00},  {startup_device, 602, 0x00},  {startup_device, 603, 0x00},
    {startup_device, 604, 0x00},  {startup_device, 605, 0x00},  {startup_device, 606, 0x00},
    {startup_device, 607, 0x00},  {startup_device, 608, 0x00},  {startup_device, 609, 0x00},
    {startup_device, 610, 0x00},  {startup_device, 611, 0x00},  {startup_device, 612, 0x04},
    {startup_device, 613, 0x00},  {startup_device, 614, 0x00},  {startup_device, 615, 0x00},
    {startup_device, 616, 0x00},  {startup_device, 617, 0x00},  {startup_device, 618, 0x00},
    {startup_device, 619, 0x00},  {startup_device, 620, 0x00},  {startup_device, 621, 0x00},
    {startup_device, 622, 0x00},  {startup_device, 623, 0x00},  {startup_device, 624, 0x00},
    {startup_device, 625, 0x00},  {startup_device, 626, 0x00},  {startup_device, 627, 0x00},
    {startup_device, 628, 0x00},  {startup_device, 629, 0x00},  {startup_device, 630, 0x00},
    {startup_device, 631, 0x00},  {startup_device, 632, 0x04},  {startup_device, 633, 0x00},
    {startup_device, 634, 0x00},  {startup_device, 635, 0x00},  {startup_device, 636, 0x00},
    {startup_device, 637, 0x00},  {startup_device, 638, 0x00},  {startup_device, 639, 0x00},
    {startup_device, 640, 0x00},  {startup_device, 641, 0x00},  {startup_device, 642, 0x00},
    {startup_device, 643, 0x00},  {startup_device, 644, 0x00},  {startup_device, 645, 0x00},
    {startup_device, 646, 0x00},  {startup_device, 647, 0x00},  {startup_device, 648, 0x00},
    {startup_device, 649, 0x00},  {startup_device, 650, 0x00},  {startup_device, 651, 0x00},
    {startup_device, 652, 0x04},  {startup_device, 653, 0x00},  {startup_device, 654, 0x00},
    {startup_device, 655, 0x00},  {startup_device, 656, 0x00},  {startup_device, 657, 0x00},
    {startup_device, 658, 0x00},  {startup_device, 659, 0x00},  {startup_device, 660, 0x00},
    {startup_device, 661, 0x00},  {startup_device, 662, 0x00},  {startup_device, 663, 0x00},
    {startup_device, 664, 0x00},  {startup_device, 665, 0x00},  {startup_device, 666, 0x00},
    {startup_device, 667, 0x00},  {startup_device, 668, 0x00},  {startup_device, 669, 0x00},
    {startup_device, 670, 0x00},  {startup_device, 671, 0x00},  {startup_device, 672, 0x04},
    {startup_device, 673, 0x00},  {startup_device, 674, 0x00},  {startup_device, 675, 0x00},
    {startup_device, 676, 0x00},  {startup_device, 677, 0x00},  {startup_device, 678, 0x00},
    {startup_device, 679, 0x00},  {startup_device, 680, 0x00},  {startup_device, 681, 0x00},
    {startup_device, 682, 0x00},  {startup_device, 683, 0x00},  {startup_device, 684, 0x00},
    {startup_device, 685, 0x00},  {startup_device, 686, 0x00},  {startup_device, 687, 0x00},
    {startup_device, 688, 0xff},  {startup_device, 689, 0xff},  {startup_device, 690, 0xff},
    {startup_device, 691, 0xff},  {startup_device, 692, 0x00},  {startup_device, 693, 0x00},
    {startup_device, 694, 0x00},  {startup_device, 695, 0x00},  {startup_device, 9064, 0x00},
    {startup_device, 9065, 0x00}, {startup_device, 9066, 0x00}, {startup_device, 9067, 0x00},
};

enum StartupCalled : uint8_t { startup_calls_count, startup_calls_volume, startup_calls_limit };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StartupCall {
    StartupCalled called{};
    uint8_t argument_count{};
    StartupRef arguments[2]{};
    StartupRef result{};
};

inline constexpr StartupCall startup_calls[] = {
    {startup_calls_count, 0, {}, {-1, 3}},
    {startup_calls_volume, 2, {{-1, 0}, {-2, 0}}, {-1, 1}},
    {startup_calls_volume, 2, {{-1, 1}, {-2, 0}}, {-1, 0}},
    {startup_calls_limit, 2, {{startup_device, 0}, {-1, 8}}, {-1, 0}},
};

// End of reference cases yqtqzmpvzz.
// Reference cases, generated: set wzywwryhjv, 11 cases. Do not edit by hand.
enum WorldBuffer : int8_t { world_game, world_root, world_gate };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WorldRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WorldCase {
    int32_t index{};
    int32_t priority{};
    uint32_t repeat{};
    int32_t volume{};
    uint32_t game_device{};
    uint32_t game_first{};
    uint32_t game_sample{};
    uint32_t game_other{};
    uint32_t game_last{};
    WorldRef root_gate{};
    WorldRef root_settings{};
    int32_t gate_armed{};
    uint8_t gate_mark{};
    WorldRef match{};
    WorldRef owner{};
    uint8_t failed{};
    int32_t result{};
    /// Index into world_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WorldCase world_cases[] = {
    {2,
     -9,
     258u,
     73,
     93u,
     101u,
     334u,
     456u,
     998u,
     {world_gate, 0},
     {-1, 0},
     256,
     128u,
     {world_game, 0},
     {world_root, 0},
     0u,
     1,
     0,
     1},
    {65535,
     -9,
     258u,
     73,
     93u,
     101u,
     334u,
     456u,
     998u,
     {world_gate, 0},
     {-1, 0},
     256,
     128u,
     {world_game, 0},
     {world_root, 0},
     0u,
     0,
     1,
     0},
    {0,
     -9,
     258u,
     73,
     93u,
     101u,
     334u,
     456u,
     998u,
     {world_gate, 0},
     {-1, 0},
     256,
     128u,
     {world_game, 0},
     {world_root, 0},
     0u,
     1,
     1,
     1},
    {1023,
     -9,
     258u,
     73,
     93u,
     101u,
     334u,
     456u,
     998u,
     {world_gate, 0},
     {-1, 0},
     256,
     128u,
     {world_game, 0},
     {world_root, 0},
     0u,
     1,
     2,
     1},
    {2,
     -9,
     258u,
     73,
     93u,
     101u,
     334u,
     456u,
     998u,
     {world_gate, 0},
     {-1, 0},
     0,
     128u,
     {world_game, 0},
     {world_root, 0},
     0u,
     0,
     3,
     0},
    {2,
     -9,
     258u,
     73,
     93u,
     101u,
     334u,
     456u,
     998u,
     {world_gate, 0},
     {-1, 0},
     256,
     0u,
     {world_game, 0},
     {world_root, 0},
     0u,
     0,
     3,
     0},
    {2,
     -9,
     258u,
     73,
     93u,
     101u,
     334u,
     456u,
     998u,
     {world_gate, 0},
     {-1, 0},
     256,
     128u,
     {world_game, 0},
     {world_root, 0},
     128u,
     0,
     3,
     0},
    {2,
     -9,
     256u,
     73,
     93u,
     101u,
     334u,
     456u,
     998u,
     {world_gate, 0},
     {-1, 0},
     256,
     128u,
     {world_game, 0},
     {world_root, 0},
     0u,
     1,
     3,
     1},
    {2,
     -9,
     258u,
     73,
     93u,
     101u,
     334u,
     456u,
     998u,
     {world_gate, 0},
     {-1, 0},
     256,
     128u,
     {world_game, 0},
     {world_root, 0},
     0u,
     0,
     4,
     1},
    {3,
     4,
     1u,
     127,
     93u,
     101u,
     334u,
     456u,
     998u,
     {world_gate, 0},
     {-1, 0},
     256,
     128u,
     {world_game, 0},
     {world_root, 0},
     0u,
     1,
     5,
     1},
    {2,
     -9,
     258u,
     73,
     93u,
     101u,
     0u,
     456u,
     998u,
     {world_gate, 0},
     {-1, 0},
     256,
     128u,
     {world_game, 0},
     {world_root, 0},
     0u,
     0,
     6,
     1},
};

enum WorldCalled : uint8_t { world_calls_play };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WorldCall {
    WorldCalled called{};
    uint8_t argument_count{};
    WorldRef arguments[6]{};
    WorldRef result{};
};

inline constexpr WorldCall world_calls[] = {
    {world_calls_play,
     6,
     {{-1, 93}, {-1, 334}, {-1, 73}, {-1, 4294967287}, {-1, 64}, {-1, 258}},
     {-1, 1}},
    {world_calls_play,
     6,
     {{-1, 93}, {-1, 101}, {-1, 73}, {-1, 4294967287}, {-1, 64}, {-1, 258}},
     {-1, 1}},
    {world_calls_play,
     6,
     {{-1, 93}, {-1, 998}, {-1, 73}, {-1, 4294967287}, {-1, 64}, {-1, 258}},
     {-1, 1}},
    {world_calls_play,
     6,
     {{-1, 93}, {-1, 334}, {-1, 73}, {-1, 4294967287}, {-1, 64}, {-1, 256}},
     {-1, 1}},
    {world_calls_play,
     6,
     {{-1, 93}, {-1, 334}, {-1, 73}, {-1, 4294967287}, {-1, 64}, {-1, 258}},
     {-1, 0}},
    {world_calls_play, 6, {{-1, 93}, {-1, 456}, {-1, 127}, {-1, 4}, {-1, 64}, {-1, 1}}, {-1, 1}},
    {world_calls_play,
     6,
     {{-1, 93}, {-1, 0}, {-1, 73}, {-1, 4294967287}, {-1, 64}, {-1, 258}},
     {-1, 0}},
};

// End of reference cases wzywwryhjv.
// Reference cases, generated: set hktptkvnjv, 5 cases. Do not edit by hand.
enum NamedBuffer : int8_t { named_game, named_root, named_gate, named_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NamedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NamedCase {
    NamedRef key{};
    int32_t priority{};
    uint32_t repeat{};
    int32_t volume{};
    uint32_t game_device{};
    uint32_t game_first{};
    uint32_t game_sample{};
    uint32_t game_other{};
    uint32_t game_last{};
    NamedRef root_gate{};
    NamedRef root_settings{};
    int32_t gate_armed{};
    uint8_t gate_mark{};
    uint8_t text_key[3]{};
    NamedRef match{};
    NamedRef owner{};
    uint8_t failed{};
    int32_t result{};
    /// Index into named_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr NamedCase named_cases[] = {
    {{named_text, 0},
     -9,
     258u,
     73,
     93u,
     101u,
     334u,
     456u,
     998u,
     {named_gate, 0},
     {-1, 0},
     256,
     128u,
     {97u, 98u, 99u},
     {named_game, 0},
     {named_root, 0},
     0u,
     1,
     0,
     2},
    {{named_text, 0},
     -9,
     258u,
     73,
     93u,
     101u,
     334u,
     456u,
     998u,
     {named_gate, 0},
     {-1, 0},
     256,
     128u,
     {97u, 98u, 99u},
     {named_game, 0},
     {named_root, 0},
     0u,
     1,
     2,
     3},
    {{named_text, 0},
     -9,
     258u,
     73,
     93u,
     101u,
     334u,
     456u,
     998u,
     {named_gate, 0},
     {-1, 0},
     256,
     128u,
     {97u, 98u, 99u},
     {named_game, 0},
     {named_root, 0},
     0u,
     1,
     5,
     3},
    {{named_text, 0},
     -9,
     258u,
     73,
     93u,
     101u,
     334u,
     456u,
     998u,
     {named_gate, 0},
     {-1, 0},
     256,
     128u,
     {97u, 98u, 99u},
     {named_game, 0},
     {named_root, 0},
     1u,
     0,
     8,
     1},
    {{named_text, 0},
     -9,
     258u,
     73,
     93u,
     101u,
     334u,
     456u,
     998u,
     {named_gate, 0},
     {-1, 0},
     0,
     128u,
     {97u, 98u, 99u},
     {named_game, 0},
     {named_root, 0},
     0u,
     0,
     9,
     2},
};

enum NamedCalled : uint8_t { named_calls_find, named_calls_register_name, named_calls_play };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NamedCall {
    NamedCalled called{};
    uint8_t argument_count{};
    NamedRef arguments[6]{};
    NamedRef result{};
};

inline constexpr NamedCall named_calls[] = {
    {named_calls_find, 1, {{named_text, 0}}, {-1, 2}},
    {named_calls_play,
     6,
     {{-1, 93}, {-1, 334}, {-1, 73}, {-1, 4294967287}, {-1, 64}, {-1, 258}},
     {-1, 1}},
    {named_calls_find, 1, {{named_text, 0}}, {-1, 65535}},
    {named_calls_register_name, 2, {{-1, 0}, {named_text, 0}}, {-1, 3}},
    {named_calls_play,
     6,
     {{-1, 93}, {-1, 456}, {-1, 73}, {-1, 4294967287}, {-1, 64}, {-1, 258}},
     {-1, 1}},
    {named_calls_find, 1, {{named_text, 0}}, {-1, 65535}},
    {named_calls_register_name, 2, {{-1, 0}, {named_text, 0}}, {-1, 0}},
    {named_calls_play,
     6,
     {{-1, 93}, {-1, 101}, {-1, 73}, {-1, 4294967287}, {-1, 64}, {-1, 258}},
     {-1, 1}},
    {named_calls_find, 1, {{named_text, 0}}, {-1, 0}},
    {named_calls_find, 1, {{named_text, 0}}, {-1, 65535}},
    {named_calls_register_name, 2, {{-1, 0}, {named_text, 0}}, {-1, 3}},
};

// End of reference cases hktptkvnjv.
// Reference cases, generated: set twwksqvptm, 17 cases. Do not edit by hand.
enum UnitSoundBuffer : int8_t {
    unit_sound_script,
    unit_sound_link,
    unit_sound_unit,
    unit_sound_game,
    unit_sound_mixer,
    unit_sound_ids,
    unit_sound_root,
    unit_sound_gate,
    unit_sound_settings,
    unit_sound_grid,
    unit_sound_text
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UnitSoundRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UnitSoundCase {
    UnitSoundRef self{};
    UnitSoundRef key{};
    uint32_t flags{};
    UnitSoundRef script_owner{};
    UnitSoundRef link_unit{};
    uint16_t unit_slot{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint8_t game_seat{};
    int32_t game_pitch{};
    int32_t game_rows{};
    UnitSoundRef game_ids{};
    int32_t game_used{};
    UnitSoundRef game_device{};
    uint32_t game_sample{};
    int32_t game_width{};
    int32_t game_height{};
    UnitSoundRef game_sight{};
    int32_t mixer_limit{};
    int32_t mixer_count{};
    uint16_t ids_slots[3]{};
    UnitSoundRef root_gate{};
    UnitSoundRef root_settings{};
    int32_t gate_armed{};
    uint8_t gate_mark{};
    uint16_t grid_near{};
    uint16_t grid_far{};
    uint8_t text_key[3]{};
    UnitSoundRef match{};
    UnitSoundRef owner{};
    uint8_t failed{};
    int32_t result{};
    /// Index into unit_sound_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr UnitSoundCase unit_sound_cases[] = {
    {{unit_sound_script, 0},
     {unit_sound_text, 0},
     0u,
     {unit_sound_link, 0},
     {unit_sound_unit, 0},
     501u,
     3211264,
     2097152,
     4456448,
     3u,
     8,
     8,
     {unit_sound_ids, 0},
     2,
     {unit_sound_mixer, 0},
     61u,
     4,
     4,
     {unit_sound_grid, 0},
     8,
     7,
     {5u, 501u, 3u},
     {unit_sound_gate, 0},
     {unit_sound_settings, 0},
     1,
     1u,
     8u,
     8u,
     {97u, 98u, 99u},
     {unit_sound_game, 0},
     {unit_sound_root, 0},
     0u,
     0,
     0,
     4},
    {{unit_sound_script, 0},
     {unit_sound_text, 0},
     1u,
     {unit_sound_link, 0},
     {unit_sound_unit, 0},
     501u,
     3211264,
     2097152,
     4456448,
     3u,
     8,
     8,
     {unit_sound_ids, 0},
     2,
     {unit_sound_mixer, 0},
     61u,
     4,
     4,
     {unit_sound_grid, 0},
     8,
     7,
     {5u, 501u, 3u},
     {unit_sound_gate, 0},
     {unit_sound_settings, 0},
     1,
     1u,
     8u,
     8u,
     {97u, 98u, 99u},
     {unit_sound_game, 0},
     {unit_sound_root, 0},
     0u,
     0,
     4,
     4},
    {{unit_sound_script, 0},
     {unit_sound_text, 0},
     1u,
     {unit_sound_link, 0},
     {unit_sound_unit, 0},
     501u,
     3211264,
     2097152,
     4456448,
     3u,
     8,
     8,
     {unit_sound_ids, 0},
     1,
     {unit_sound_mixer, 0},
     61u,
     4,
     4,
     {unit_sound_grid, 0},
     8,
     7,
     {5u, 501u, 3u},
     {unit_sound_gate, 0},
     {unit_sound_settings, 0},
     1,
     1u,
     8u,
     8u,
     {97u, 98u, 99u},
     {unit_sound_game, 0},
     {unit_sound_root, 0},
     0u,
     0,
     8,
     1},
    {{unit_sound_script, 0},
     {unit_sound_text, 0},
     0u,
     {unit_sound_link, 0},
     {unit_sound_unit, 0},
     501u,
     3211264,
     2097152,
     4456448,
     3u,
     8,
     8,
     {unit_sound_ids, 0},
     -1,
     {unit_sound_mixer, 0},
     61u,
     4,
     4,
     {unit_sound_grid, 0},
     8,
     7,
     {5u, 501u, 3u},
     {unit_sound_gate, 0},
     {unit_sound_settings, 0},
     1,
     1u,
     8u,
     8u,
     {97u, 98u, 99u},
     {unit_sound_game, 0},
     {unit_sound_root, 0},
     0u,
     0,
     9,
     1},
    {{unit_sound_script, 0},
     {unit_sound_text, 0},
     1u,
     {unit_sound_link, 0},
     {unit_sound_unit, 0},
     501u,
     3211264,
     2097152,
     4456448,
     3u,
     8,
     8,
     {unit_sound_ids, 0},
     2,
     {unit_sound_mixer, 0},
     61u,
     4,
     4,
     {unit_sound_grid, 0},
     8,
     8,
     {5u, 501u, 3u},
     {unit_sound_gate, 0},
     {unit_sound_settings, 0},
     1,
     1u,
     8u,
     8u,
     {97u, 98u, 99u},
     {unit_sound_game, 0},
     {unit_sound_root, 0},
     0u,
     0,
     10,
     1},
    {{unit_sound_script, 0},
     {unit_sound_text, 0},
     0u,
     {unit_sound_link, 0},
     {unit_sound_unit, 0},
     501u,
     3211264,
     2097152,
     4456448,
     3u,
     8,
     8,
     {unit_sound_ids, 0},
     2,
     {unit_sound_mixer, 0},
     61u,
     4,
     4,
     {unit_sound_grid, 0},
     8,
     9,
     {5u, 501u, 3u},
     {unit_sound_gate, 0},
     {unit_sound_settings, 0},
     1,
     1u,
     8u,
     8u,
     {97u, 98u, 99u},
     {unit_sound_game, 0},
     {unit_sound_root, 0},
     0u,
     0,
     11,
     1},
    {{unit_sound_script, 0},
     {unit_sound_text, 0},
     0u,
     {unit_sound_link, 0},
     {unit_sound_unit, 0},
     501u,
     3211264,
     2097152,
     4456448,
     3u,
     8,
     8,
     {unit_sound_ids, 0},
     2,
     {unit_sound_mixer, 0},
     61u,
     4,
     4,
     {unit_sound_grid, 0},
     8,
     7,
     {5u, 501u, 3u},
     {unit_sound_gate, 0},
     {unit_sound_settings, 0},
     1,
     1u,
     8u,
     8u,
     {97u, 98u, 99u},
     {unit_sound_game, 0},
     {unit_sound_root, 0},
     0u,
     0,
     12,
     1},
    {{unit_sound_script, 0},
     {unit_sound_text, 0},
     2u,
     {unit_sound_link, 0},
     {unit_sound_unit, 0},
     501u,
     3211264,
     2097152,
     4456448,
     3u,
     8,
     8,
     {unit_sound_ids, 0},
     0,
     {unit_sound_mixer, 0},
     61u,
     4,
     4,
     {unit_sound_grid, 0},
     8,
     8,
     {5u, 501u, 3u},
     {unit_sound_gate, 0},
     {unit_sound_settings, 0},
     1,
     1u,
     8u,
     8u,
     {97u, 98u, 99u},
     {unit_sound_game, 0},
     {unit_sound_root, 0},
     0u,
     0,
     13,
     4},
    {{unit_sound_script, 0},
     {unit_sound_text, 0},
     2u,
     {unit_sound_link, 0},
     {unit_sound_unit, 0},
     501u,
     3211264,
     2097152,
     4456448,
     3u,
     8,
     8,
     {unit_sound_ids, 0},
     2,
     {unit_sound_mixer, 0},
     61u,
     4,
     4,
     {unit_sound_grid, 0},
     8,
     7,
     {5u, 501u, 3u},
     {unit_sound_gate, 0},
     {unit_sound_settings, 0},
     1,
     1u,
     8u,
     8u,
     {97u, 98u, 99u},
     {unit_sound_game, 0},
     {unit_sound_root, 0},
     0u,
     0,
     17,
     1},
    {{unit_sound_script, 0},
     {unit_sound_text, 0},
     62u,
     {unit_sound_link, 0},
     {unit_sound_unit, 0},
     501u,
     1114112,
     2097152,
     2883584,
     3u,
     8,
     8,
     {unit_sound_ids, 0},
     0,
     {unit_sound_mixer, 0},
     61u,
     4,
     4,
     {unit_sound_grid, 0},
     8,
     9,
     {5u, 501u, 3u},
     {unit_sound_gate, 0},
     {unit_sound_settings, 0},
     1,
     1u,
     8u,
     8u,
     {97u, 98u, 99u},
     {unit_sound_game, 0},
     {unit_sound_root, 0},
     0u,
     0,
     18,
     4},
    {{unit_sound_script, 0},
     {unit_sound_text, 0},
     6u,
     {unit_sound_link, 0},
     {unit_sound_unit, 0},
     501u,
     3211264,
     2097152,
     4456448,
     3u,
     8,
     8,
     {unit_sound_ids, 0},
     2,
     {unit_sound_mixer, 0},
     61u,
     4,
     4,
     {unit_sound_grid, 0},
     8,
     7,
     {5u, 501u, 3u},
     {unit_sound_gate, 0},
     {unit_sound_settings, 0},
     1,
     1u,
     8u,
     8u,
     {97u, 98u, 99u},
     {unit_sound_game, 0},
     {unit_sound_root, 0},
     0u,
     0,
     22,
     1},
    {{unit_sound_script, 0},
     {unit_sound_text, 0},
     7u,
     {-1, 0},
     {unit_sound_unit, 0},
     501u,
     3211264,
     2097152,
     4456448,
     3u,
     8,
     8,
     {unit_sound_ids, 0},
     2,
     {unit_sound_mixer, 0},
     61u,
     4,
     4,
     {unit_sound_grid, 0},
     8,
     7,
     {5u, 501u, 3u},
     {unit_sound_gate, 0},
     {unit_sound_settings, 0},
     1,
     1u,
     8u,
     8u,
     {97u, 98u, 99u},
     {unit_sound_game, 0},
     {unit_sound_root, 0},
     0u,
     0,
     23,
     2},
    {{unit_sound_script, 0},
     {unit_sound_text, 0},
     39u,
     {-1, 0},
     {unit_sound_unit, 0},
     501u,
     3211264,
     2097152,
     4456448,
     3u,
     8,
     8,
     {unit_sound_ids, 0},
     2,
     {unit_sound_mixer, 0},
     61u,
     4,
     4,
     {unit_sound_grid, 0},
     8,
     7,
     {5u, 501u, 3u},
     {unit_sound_gate, 0},
     {unit_sound_settings, 0},
     1,
     1u,
     8u,
     8u,
     {97u, 98u, 99u},
     {unit_sound_game, 0},
     {unit_sound_root, 0},
     0u,
     0,
     25,
     2},
    {{unit_sound_script, 0},
     {unit_sound_text, 0},
     4294967295u,
     {-1, 0},
     {unit_sound_unit, 0},
     501u,
     3211264,
     2097152,
     4456448,
     3u,
     8,
     8,
     {unit_sound_ids, 0},
     2,
     {unit_sound_mixer, 0},
     61u,
     4,
     4,
     {unit_sound_grid, 0},
     8,
     7,
     {5u, 501u, 3u},
     {unit_sound_gate, 0},
     {unit_sound_settings, 0},
     1,
     1u,
     8u,
     8u,
     {97u, 98u, 99u},
     {unit_sound_game, 0},
     {unit_sound_root, 0},
     0u,
     0,
     27,
     2},
    {{unit_sound_script, 0},
     {unit_sound_text, 0},
     8135u,
     {-1, 0},
     {unit_sound_unit, 0},
     501u,
     3211264,
     2097152,
     4456448,
     3u,
     8,
     8,
     {unit_sound_ids, 0},
     2,
     {unit_sound_mixer, 0},
     61u,
     4,
     4,
     {unit_sound_grid, 0},
     8,
     7,
     {5u, 501u, 3u},
     {unit_sound_gate, 0},
     {unit_sound_settings, 0},
     1,
     1u,
     8u,
     8u,
     {97u, 98u, 99u},
     {unit_sound_game, 0},
     {unit_sound_root, 0},
     0u,
     0,
     29,
     2},
    {{unit_sound_script, 0},
     {unit_sound_text, 0},
     4u,
     {unit_sound_link, 0},
     {unit_sound_unit, 0},
     501u,
     3211264,
     2097152,
     4456448,
     3u,
     8,
     8,
     {unit_sound_ids, 0},
     2,
     {unit_sound_mixer, 0},
     61u,
     4,
     4,
     {unit_sound_grid, 0},
     8,
     7,
     {5u, 501u, 3u},
     {unit_sound_gate, 0},
     {unit_sound_settings, 0},
     1,
     1u,
     8u,
     8u,
     {97u, 98u, 99u},
     {unit_sound_game, 0},
     {unit_sound_root, 0},
     0u,
     0,
     31,
     4},
    {{unit_sound_script, 0},
     {unit_sound_text, 0},
     1u,
     {unit_sound_link, 0},
     {unit_sound_unit, 0},
     501u,
     3211264,
     2097152,
     4456448,
     3u,
     8,
     8,
     {unit_sound_ids, 0},
     2,
     {unit_sound_mixer, 0},
     61u,
     4,
     4,
     {unit_sound_grid, 0},
     (-2147483647 - 1),
     1,
     {5u, 501u, 3u},
     {unit_sound_gate, 0},
     {unit_sound_settings, 0},
     1,
     1u,
     8u,
     8u,
     {97u, 98u, 99u},
     {unit_sound_game, 0},
     {unit_sound_root, 0},
     0u,
     0,
     35,
     4},
};

enum UnitSoundCalled : uint8_t {
    unit_sound_calls_sees,
    unit_sound_calls_find,
    unit_sound_calls_cell,
    unit_sound_calls_play
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UnitSoundCall {
    UnitSoundCalled called{};
    uint8_t argument_count{};
    UnitSoundRef arguments[6]{};
    UnitSoundRef result{};
};

inline constexpr UnitSoundCall unit_sound_calls[] = {
    {unit_sound_calls_sees, 2, {{unit_sound_game, 10036}, {unit_sound_unit, 0}}, {-1, 1}},
    {unit_sound_calls_find, 1, {{unit_sound_text, 0}}, {-1, 2}},
    {unit_sound_calls_cell, 2, {{-1, 3}, {-1, 4}}, {-1, 1}},
    {unit_sound_calls_play,
     6,
     {{unit_sound_mixer, 0}, {-1, 61}, {-1, 64}, {-1, 0}, {-1, 81}, {-1, 0}},
     {-1, 1}},
    {unit_sound_calls_sees, 2, {{unit_sound_game, 10036}, {unit_sound_unit, 0}}, {-1, 1}},
    {unit_sound_calls_find, 1, {{unit_sound_text, 0}}, {-1, 2}},
    {unit_sound_calls_cell, 2, {{-1, 3}, {-1, 4}}, {-1, 1}},
    {unit_sound_calls_play,
     6,
     {{unit_sound_mixer, 0}, {-1, 61}, {-1, 64}, {-1, 1}, {-1, 81}, {-1, 0}},
     {-1, 1}},
    {unit_sound_calls_sees, 2, {{unit_sound_game, 10036}, {unit_sound_unit, 0}}, {-1, 1}},
    {unit_sound_calls_sees, 2, {{unit_sound_game, 10036}, {unit_sound_unit, 0}}, {-1, 1}},
    {unit_sound_calls_sees, 2, {{unit_sound_game, 10036}, {unit_sound_unit, 0}}, {-1, 1}},
    {unit_sound_calls_sees, 2, {{unit_sound_game, 10036}, {unit_sound_unit, 0}}, {-1, 1}},
    {unit_sound_calls_sees, 2, {{unit_sound_game, 10036}, {unit_sound_unit, 0}}, {-1, 0}},
    {unit_sound_calls_sees, 2, {{unit_sound_game, 10036}, {unit_sound_unit, 0}}, {-1, 1}},
    {unit_sound_calls_find, 1, {{unit_sound_text, 0}}, {-1, 2}},
    {unit_sound_calls_cell, 2, {{-1, 3}, {-1, 4}}, {-1, 1}},
    {unit_sound_calls_play,
     6,
     {{unit_sound_mixer, 0}, {-1, 61}, {-1, 64}, {-1, 2}, {-1, 81}, {-1, 0}},
     {-1, 1}},
    {unit_sound_calls_sees, 2, {{unit_sound_game, 10036}, {unit_sound_unit, 0}}, {-1, 0}},
    {unit_sound_calls_sees, 2, {{unit_sound_game, 10036}, {unit_sound_unit, 0}}, {-1, 1}},
    {unit_sound_calls_find, 1, {{unit_sound_text, 0}}, {-1, 2}},
    {unit_sound_calls_cell, 2, {{-1, 1}, {-1, 2}}, {-1, 1}},
    {unit_sound_calls_play,
     6,
     {{unit_sound_mixer, 0}, {-1, 61}, {-1, 127}, {-1, 6}, {-1, 49}, {-1, 0}},
     {-1, 1}},
    {unit_sound_calls_sees, 2, {{unit_sound_game, 10036}, {unit_sound_unit, 0}}, {-1, 0}},
    {unit_sound_calls_find, 1, {{unit_sound_text, 0}}, {-1, 2}},
    {unit_sound_calls_play,
     6,
     {{unit_sound_mixer, 0}, {-1, 61}, {-1, 127}, {-1, 7}, {-1, 64}, {-1, 0}},
     {-1, 1}},
    {unit_sound_calls_find, 1, {{unit_sound_text, 0}}, {-1, 2}},
    {unit_sound_calls_play,
     6,
     {{unit_sound_mixer, 0}, {-1, 61}, {-1, 127}, {-1, 7}, {-1, 64}, {-1, 1}},
     {-1, 1}},
    {unit_sound_calls_find, 1, {{unit_sound_text, 0}}, {-1, 2}},
    {unit_sound_calls_play,
     6,
     {{unit_sound_mixer, 0}, {-1, 61}, {-1, 127}, {-1, 7}, {-1, 64}, {-1, 134217473}},
     {-1, 1}},
    {unit_sound_calls_find, 1, {{unit_sound_text, 0}}, {-1, 2}},
    {unit_sound_calls_play,
     6,
     {{unit_sound_mixer, 0}, {-1, 61}, {-1, 127}, {-1, 7}, {-1, 64}, {-1, 0}},
     {-1, 1}},
    {unit_sound_calls_sees, 2, {{unit_sound_game, 10036}, {unit_sound_unit, 0}}, {-1, 1}},
    {unit_sound_calls_find, 1, {{unit_sound_text, 0}}, {-1, 2}},
    {unit_sound_calls_cell, 2, {{-1, 3}, {-1, 4}}, {-1, 1}},
    {unit_sound_calls_play,
     6,
     {{unit_sound_mixer, 0}, {-1, 61}, {-1, 64}, {-1, 4}, {-1, 81}, {-1, 0}},
     {-1, 1}},
    {unit_sound_calls_sees, 2, {{unit_sound_game, 10036}, {unit_sound_unit, 0}}, {-1, 1}},
    {unit_sound_calls_find, 1, {{unit_sound_text, 0}}, {-1, 2}},
    {unit_sound_calls_cell, 2, {{-1, 3}, {-1, 4}}, {-1, 1}},
    {unit_sound_calls_play,
     6,
     {{unit_sound_mixer, 0}, {-1, 61}, {-1, 64}, {-1, 1}, {-1, 81}, {-1, 0}},
     {-1, 1}},
};
// End of reference cases twwksqvptm.

/// Checks the order of device operations and returns each supplied reply.
template <class Call>
struct Output {
    std::span<const Call> calls;
    WaveDevice& device;
    int32_t outputs{};

    static int32_t count(void* context) {
        auto& self = *static_cast<Output*>(context);
        OA_CHECK(!self.calls.empty());
        if (self.calls.empty())
            return 0;
        const auto call = self.calls.front();
        self.calls = self.calls.subspan(1);
        OA_CHECK(call.argument_count == 0);
        self.outputs = static_cast<int32_t>(call.result.offset);
        return self.outputs;
    }

    static bool read_volume(void* context, int32_t index, uint32_t* packed) {
        auto& self = *static_cast<Output*>(context);
        OA_CHECK(self.device.output_count == self.outputs);
        OA_CHECK(!self.calls.empty());
        if (self.calls.empty())
            return false;
        const auto call = self.calls.front();
        self.calls = self.calls.subspan(1);
        OA_CHECK(call.argument_count == 2);
        OA_CHECK(call.arguments[0].offset == index);
        OA_CHECK(call.arguments[1].buffer == -2);
        *packed = 0x56788acd;
        return call.result.offset == 0;
    }
};

/// Compares the entire device, including every byte kept from before the call.
template <class Case, class Call, class Change>
void check_device(const Case& row, const Call* calls, const Change* changes) {
    WaveDevice device{};
    std::array<uint8_t, sizeof(WaveDevice)> bytes{};
    bytes.fill(0xa5);
    std::memcpy(&device, bytes.data(), bytes.size());
    Output<Call> output{{calls + row.first_call, row.call_count}, device};
    Mixer mixer{};
    mixer.sink.context = &output;
    mixer.sink.wave_out_count = Output<Call>::count;
    mixer.sink.get_wave_out_volume = Output<Call>::read_volume;
    if constexpr (std::is_same_v<Case, StartupCase>) {
        mixer.voice_count = 12;
        mixer.voice_serial = 55;
        for (auto& voice : mixer.voices)
            voice = {45, 31, 1, 9};
        WaveDevice* result = audio_init_wave_device(device, mixer);
        OA_CHECK(row.result.buffer == row.self.buffer && row.result.offset == 0);
        OA_CHECK(result == &device);
        OA_CHECK(output.calls.size() == 1);
        if (!output.calls.empty()) {
            const auto& call = output.calls.front();
            OA_CHECK(call.called == startup_calls_limit);
            OA_CHECK(call.arguments[0].buffer == row.self.buffer);
            OA_CHECK(mixer.voice_limit == call.arguments[1].offset);
        }
        OA_CHECK(mixer.voice_count == 0);
        OA_CHECK(mixer.voice_serial == 1);
        OA_CHECK(std::size(mixer.voices) == 32);
        for (const auto& voice : mixer.voices) {
            OA_CHECK(voice.buffer == 0 && voice.stamp == 0);
            OA_CHECK(voice.repeating == 0 && voice.priority == 4);
        }
    } else {
        audio_wave_out_device_count(device, mixer);
        OA_CHECK(output.calls.empty());
    }
    for (const auto& change : std::span(changes + row.first_change, row.change_count)) {
        OA_CHECK(change.buffer == row.self.buffer);
        bytes.at(change.offset) = change.value;
    }
    OA_CHECK(std::memcmp(&device, bytes.data(), bytes.size()) == 0);
    OA_CHECK(device.output_count == mixer.wave_out_count);
    OA_CHECK(device.saved_volume == mixer.saved_wave_out_volume);
}

/// Stops and releases the selected sample's copy only.
void check_release(const ReleaseCase& row) {
    const auto& call = release_calls[row.first_call];
    OA_CHECK(row.call_count == 1 && call.called == release_calls_release);
    OA_CHECK(call.arguments[0].offset == row.game_device);
    Mixer mixer{};
    WaveDevice device{};
    std::vector<uint32_t> events;
    mixer.sink.context = &events;
    mixer.sink.stop = [](void* context, uint32_t buffer) {
        static_cast<std::vector<uint32_t>*>(context)->push_back(buffer);
    };
    mixer.sink.release_buffer = [](void* context, uint32_t buffer) {
        static_cast<std::vector<uint32_t>*>(context)->push_back(buffer + 100);
    };
    for (uint32_t i = 0; i < 3; ++i) {
        mixer.samples[i].in_use = true;
        mixer.samples[i].buffers[0] = i + 1;
        mixer.voices[i].buffer = i + 1;
        mixer.voices[i].repeating = 1;
    }
    mixer.voice_count = 3;
    device.startup_failed = 1;
    audio_free_sample_record(device, mixer, row.sample);
    OA_CHECK(events.empty() && mixer.voice_count == 3);
    device.startup_failed = 0;
    audio_free_sample_record(device, mixer, row.sample);
    const auto sample = static_cast<uint32_t>(call.arguments[1].offset);
    if (sample == 0) {
        OA_CHECK(events.empty() && mixer.voice_count == 3);
    } else {
        OA_CHECK((events == std::vector<uint32_t>{sample, sample + 100}));
        OA_CHECK(mixer.voice_count == 2);
        OA_CHECK(mixer.voices[sample - 1].buffer == 0);
        OA_CHECK(!mixer.samples[sample - 1].in_use);
    }
}

/// Checks the requests at the registry, sight and playback boundaries.
template <class Call>
struct Requests {
    std::span<const Call> calls;
    const KingdomsGame& game;
    const KingdomsUnit* unit{};
    std::string key{};

    Call next() {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        const Call call = calls.front();
        calls = calls.subspan(1);
        return call;
    }

    static int32_t find(void* context, const char* name) {
        auto& self = *static_cast<Requests*>(context);
        const auto call = self.next();
        OA_CHECK(call.argument_count == 1);
        OA_CHECK(self.key == name);
        if constexpr (std::is_same_v<Call, NamedCall>) {
            OA_CHECK(call.called == named_calls_find && call.arguments[0].buffer == named_text);
        } else {
            OA_CHECK(
                call.called == unit_sound_calls_find && call.arguments[0].buffer == unit_sound_text
            );
        }
        return static_cast<int32_t>(call.result.offset);
    }

    static int32_t register_name(void* context, const char* name) {
        auto& self = *static_cast<Requests*>(context);
        const auto call = self.next();
        OA_CHECK(call.called == named_calls_register_name);
        OA_CHECK(call.arguments[0].offset == 0 && call.arguments[1].buffer == named_text);
        OA_CHECK(self.key == name);
        return static_cast<int32_t>(call.result.offset);
    }

    static int32_t sees(void* context, const KingdomsPlayer& player, const KingdomsUnit& unit) {
        auto& self = *static_cast<Requests*>(context);
        const auto call = self.next();
        OA_CHECK(call.called == unit_sound_calls_sees);
        OA_CHECK(call.arguments[0].buffer == unit_sound_game);
        OA_CHECK(
            reinterpret_cast<const uint8_t*>(&player) ==
            reinterpret_cast<const uint8_t*>(&self.game) + call.arguments[0].offset
        );
        OA_CHECK(call.arguments[1].buffer == unit_sound_unit && self.unit == &unit);
        return static_cast<int32_t>(call.result.offset);
    }

    static int32_t play(
        void* context,
        uint32_t sample,
        int32_t volume,
        int32_t priority,
        int32_t pan,
        uint8_t repeat
    ) {
        auto& self = *static_cast<Requests*>(context);
        const auto call = self.next();
        OA_CHECK(call.argument_count == 6);
        if constexpr (std::is_same_v<Call, UnitSoundCall>) {
            OA_CHECK(call.called == unit_sound_calls_play);
            OA_CHECK(call.arguments[0].buffer == unit_sound_mixer);
        } else {
            OA_CHECK(call.arguments[0].offset == self.game.mission_object);
        }
        OA_CHECK(call.arguments[1].offset == sample);
        OA_CHECK(call.arguments[2].offset == volume);
        OA_CHECK(call.arguments[3].offset == static_cast<uint32_t>(priority));
        OA_CHECK(call.arguments[4].offset == pan);
        OA_CHECK(static_cast<uint8_t>(call.arguments[5].offset) == repeat);
        return static_cast<int32_t>(call.result.offset);
    }
};

/// Builds the registry and device inputs for a direct or named request.
template <class Case, class Call>
void check_world(const Case& row, const Call* calls) {
    auto game = std::make_unique<KingdomsGame>();
    game->mission_object = row.game_device;
    game->sound_handle[0] = row.game_first;
    game->sound_handle[2] = row.game_sample;
    game->sound_handle[3] = row.game_other;
    game->sound_handle[1023] = row.game_last;
    Requests<Call> requests{{calls + row.first_call, row.call_count}, *game};
    PlaybackHooks hooks{};
    hooks.context = &requests;
    hooks.play_sample = Requests<Call>::play;
    const KingdomsMatchSettings settings{};
    const SoundGate gate{row.gate_armed, row.gate_mark};
    const PlaybackState state{row.failed};
    const SoundPlayback playback{*game, settings, gate, state, {}, {}, nullptr, nullptr, hooks};
    if constexpr (std::is_same_v<Case, NamedCase>) {
        hooks.find_sound = Requests<Call>::find;
        hooks.register_sound = Requests<Call>::register_name;
        requests.key = "abc";
        const std::string key(std::begin(row.text_key), std::end(row.text_key));
        OA_CHECK(
            audio_play_named_sound(playback, key.c_str(), row.priority, row.repeat, row.volume) ==
            row.result
        );
    } else {
        OA_CHECK(
            audio_play_world_sound(playback, row.index, row.priority, row.repeat, row.volume) ==
            row.result
        );
    }
    OA_CHECK(requests.calls.empty());
}

/// Gives the real plot lookup a map ending at the requested cell.
void check_script(const UnitSoundCase& row) {
    auto game = std::make_unique<KingdomsGame>();
    game->periodic_seat = row.game_seat;
    game->players[row.game_seat].los_pitch = row.game_pitch;
    game->players[row.game_seat].los_rows = row.game_rows;
    game->hot_index = row.game_used;
    game->sound_handle[2] = row.game_sample;
    KingdomsUnit unit{};
    unit.slot_index = row.unit_slot;
    unit.pos_x = row.unit_x;
    unit.pos_y = row.unit_y;
    unit.pos_z = row.unit_z;
    Mixer mixer{};
    mixer.voice_limit = row.mixer_limit;
    mixer.voice_count = row.mixer_count;
    std::array<uint16_t, 64> grid{};
    grid[0] = row.grid_near;
    grid[9] = row.grid_far;
    std::vector<UnitSoundCall> calls;
    std::vector<oa::kingdoms::sim::map::MapPlot> plots;
    for (auto call : std::span(unit_sound_calls + row.first_call, row.call_count)) {
        if (call.called == unit_sound_calls_cell) {
            game->map_tiles_x = static_cast<int32_t>(call.arguments[0].offset + 1);
            game->map_tiles_y = static_cast<int32_t>(call.arguments[1].offset + 1);
            plots.resize(static_cast<size_t>(game->map_tiles_x * game->map_tiles_y));
        } else {
            calls.push_back(call);
        }
    }
    using ScriptRequests = Requests<UnitSoundCall>;
    ScriptRequests requests{calls, *game, &unit, "abc"};
    PlaybackHooks hooks{};
    hooks.context = &requests;
    hooks.find_sound = ScriptRequests::find;
    hooks.play_sample = ScriptRequests::play;
    const KingdomsMatchSettings settings{};
    const SoundGate gate{row.gate_armed, row.gate_mark};
    const PlaybackState state{row.failed};
    const SoundPlayback playback{
        *game,
        settings,
        gate,
        state,
        {row.game_width, row.game_height},
        plots,
        grid.data(),
        nullptr,
        hooks
    };
    const UnitSoundHooks sight{&requests, ScriptRequests::sees};
    const KingdomsUnit* source = row.script_owner.buffer == unit_sound_link ? &unit : nullptr;
    const std::string key(std::begin(row.text_key), std::end(row.text_key));
    OA_CHECK(
        audio_play_positional_sound(
            playback, source, key.c_str(), row.flags, row.ids_slots, mixer, sight
        ) == row.result
    );
    OA_CHECK(requests.calls.empty());
}

#ifndef _WIN32
/// Verifies that an unusable table or missing operation stops at the named boundary.
template <class Action>
void check_stop(const char* name, Action action) {
    std::FILE* message = std::tmpfile();
    OA_CHECK(message != nullptr);
    if (!message)
        return;
    const pid_t child = fork();
    if (child == 0) {
        std::signal(SIGABRT, [](int signal) { _exit(signal); });
        if (dup2(fileno(message), STDERR_FILENO) != -1)
            action();
        _exit(0);
    }
    OA_CHECK(child > 0);
    if (child > 0) {
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == SIGABRT);
        std::rewind(message);
        char text[256]{};
        OA_CHECK(std::fgets(text, sizeof text, message) != nullptr);
        OA_CHECK(std::strstr(text, name) != nullptr);
    }
    std::fclose(message);
}

void check_boundaries() {
    Mixer mixer{};
    WaveDevice device{};
    check_stop("wave_out_count", [&] { audio_wave_out_device_count(device, mixer); });
    mixer.sink.wave_out_count = [](void*) { return 0; };
    audio_wave_out_device_count(device, mixer);
    OA_CHECK(device.saved_volume == 0xffffffffu);
    mixer.sink.wave_out_count = [](void*) { return 1; };
    check_stop("get_wave_out_volume", [&] { audio_wave_out_device_count(device, mixer); });
    auto game = std::make_unique<KingdomsGame>();
    const KingdomsMatchSettings settings{};
    const SoundGate gate{1, 1};
    const PlaybackState state{};
    PlaybackHooks hooks{};
    const SoundPlayback playback{*game, settings, gate, state, {}, {}, nullptr, nullptr, hooks};
    check_stop("sound table index", [&] {
        (void)audio_play_world_sound(playback, 1024, 1, 0, 54);
    });
    check_stop("play_sample", [&] { (void)audio_play_world_sound(playback, 0, 1, 0, 54); });
    check_stop("sound name", [&] { (void)audio_play_named_sound(playback, nullptr, 1, 0, 54); });
    check_stop("find_sound", [&] { (void)audio_play_named_sound(playback, "abc", 1, 0, 54); });
    hooks.find_sound = [](void*, const char*) { return 65535; };
    check_stop("register_sound", [&] { (void)audio_play_named_sound(playback, "abc", 1, 0, 54); });
    const KingdomsUnit unit{};
    check_stop("sound unit", [&] {
        (void)audio_play_positional_sound(playback, nullptr, "abc", 0, {}, mixer, {});
    });
    game->periodic_seat = 10;
    check_stop("unit_in_sight", [&] {
        (void)audio_play_positional_sound(playback, &unit, "abc", 0, {}, mixer, {});
    });
    game->periodic_seat = 11;
    check_stop("periodic seat", [&] {
        (void)audio_play_positional_sound(playback, &unit, "abc", 0, {}, mixer, {});
    });
}
#endif

} // namespace

int main() {
#ifndef _WIN32
    check_boundaries();
#endif
    auto mixer = std::make_unique<Mixer>();
    for (const auto& row : voices_cases) {
        oa::audio::mixer_set_voice_limit(*mixer, row.mixer_limit);
        mixer->voice_count = row.mixer_count;
        OA_CHECK(audio_available_voices(*mixer) == row.result);
    }
    for (const auto& row : release_cases)
        check_release(row);
    for (const auto& row : wave_cases)
        check_device(row, wave_calls, wave_changes);
    for (const auto& row : startup_cases)
        check_device(row, startup_calls, startup_changes);
    for (const auto& row : world_cases)
        check_world(row, world_calls);
    for (const auto& row : named_cases)
        check_world(row, named_calls);
    for (const auto& row : unit_sound_cases)
        check_script(row);
    return oa::test::check_exit_status();
}
