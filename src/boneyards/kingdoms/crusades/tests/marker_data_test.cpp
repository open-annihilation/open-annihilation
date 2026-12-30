// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The fire cadence, the small map's busiest contests and the colours of
// clipped markers against recorded cases.
#include "oa/base/rand15.hpp"
#include "oa/boneyards/kingdoms_crusades.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace recorded {

// clang-format off
namespace {
inline constexpr oa::test::ReferenceCases reference_file{"src/boneyards/kingdoms/crusades/tests/cases/marker_data_test.txt"};
} // namespace

enum FireStepBuffer : int8_t { fire_step_source, fire_step_parcel, fire_step_random_stream };

struct FireStepCase {
    const char* name{};
    oa::test::Ref bag{};
    uint32_t append{};
    uint32_t random_stream_seed{};
    /// Index into fire_step_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fire_step_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FireStepCalled : uint8_t { fire_step_calls_reset, fire_step_calls_set_text, fire_step_calls_text_field, fire_step_calls_number_field, fire_step_calls_compare, fire_step_calls_thread_data, fire_step_calls_parcel, fire_step_calls_section, fire_step_calls_parts, fire_step_calls_append_parcel };

inline const auto& fire_step_cases = reference_file.cases<FireStepCase, 2>("fire_step");
inline const auto& fire_step_changes = reference_file.changes<10>("fire_step");
inline const auto& fire_step_calls = reference_file.calls<FireStepCalled, 5, 66>("fire_step");

enum MiniFiresBuffer : int8_t { mini_fires_list, mini_fires_territories, mini_fires_state, mini_fires_result, mini_fires_answer, mini_fires_pairs };

struct MiniFiresCase {
    const char* name{};
    oa::test::Ref text{};
    uint16_t answer_bytes_sent[20]{};
    oa::test::Ref list_first{};
    oa::test::Ref list_end{};
    oa::test::Ref console{};
    /// Index into mini_fires_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mini_fires_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MiniFiresCalled : uint8_t { mini_fires_calls_new_pairs, mini_fires_calls_release, mini_fires_calls_scale };

inline const auto& mini_fires_cases = reference_file.cases<MiniFiresCase, 4>("mini_fires");
inline const auto& mini_fires_changes = reference_file.changes<13>("mini_fires");
inline const auto& mini_fires_calls = reference_file.calls<MiniFiresCalled, 1, 33>("mini_fires");

enum MarkerColourBuffer : int8_t { marker_colour_state, marker_colour_input_frame, marker_colour_clip, marker_colour_palette, marker_colour_temporary, marker_colour_pixels, marker_colour_device, marker_colour_left, marker_colour_right, marker_colour_bottom };

struct MarkerColourCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref picture{};
    oa::test::Ref bounds{};
    uint16_t input_frame_width{};
    uint16_t input_frame_height{};
    int16_t input_frame_origin_x{};
    int16_t input_frame_origin_y{};
    int32_t clip_edges[4]{};
    uint8_t palette_colours[16]{};
    uint8_t pixels_indices[16]{};
    /// Index into marker_colour_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into marker_colour_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MarkerColourCalled : uint8_t { marker_colour_calls_frame, marker_colour_calls_colours, marker_colour_calls_dimensions, marker_colour_calls_create, marker_colour_calls_clear, marker_colour_calls_draw, marker_colour_calls_renderer, marker_colour_calls_begin, marker_colour_calls_end_draw, marker_colour_calls_upload, marker_colour_calls_destroy };

inline const auto& marker_colour_cases = reference_file.cases<MarkerColourCase, 3>("marker_colour");
inline const auto& marker_colour_changes = reference_file.changes<31>("marker_colour");
inline const auto& marker_colour_calls = reference_file.calls<MarkerColourCalled, 5, 81>("marker_colour");

// clang-format on

} // namespace recorded

namespace {

using namespace oa::boneyards::kingdoms_crusades;
using namespace recorded;

/// Checks the step chosen at the first parcel, including the highest draw.
void check_fire_step() {
    const auto folder = oa::test::make_scratch_directory("oa-crusades-fire");
    const auto file = folder / "Darien.def";
    std::ofstream(file, std::ios::binary)
        << "{[DarienMap<S:command=world_attribs><I:parcels=1>]}"
           "{[DarienMap<S:command=parcel><S:name=Hill><I:chatareaid=7>]}";
    for (const auto& item : fire_step_cases) {
        oa::base::rand15::rand15_seed(item.random_stream_seed);
        const auto parsed = load_darien_definition(file.string());
        OA_CHECK(parsed.ok && parsed.map.territories.size() == 1);
        if (parsed.map.territories.size() != 1)
            continue;
        const auto first = fire_step_changes + item.first_change;
        const auto last = first + item.change_count;
        const auto step = std::find_if(first, last, [](const auto& change) {
            constexpr uint32_t step_byte = 86;
            return change.buffer == fire_step_parcel && change.offset == step_byte;
        });
        OA_CHECK(step != last && parsed.map.territories.front().fire_step == step->value);
    }
    std::filesystem::remove_all(folder);
}

/// Checks that every update replaces the list. The two longest have a tie
/// across fifth, with 19 and 16 active territories respectively.
void check_mini_fires() {
    CrusadesData data{};
    for (const auto& item : mini_fires_cases) {
        data.map.territories.resize(std::size(item.answer_bytes_sent));
        std::string info;
        for (const uint16_t pair : item.answer_bytes_sent) {
            info.push_back(static_cast<char>(pair & 255));
            info.push_back(static_cast<char>(pair >> 8));
        }
        OA_CHECK(apply_answer(&data, {"terr_activity", {{"info", info}}}));
        // Each recorded slot started at 255. Every filled slot has exactly
        // one changed byte, even for the first territory.
        std::vector<int32_t> indices;
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const auto& change = mini_fires_changes[item.first_change + i];
            OA_CHECK(change.buffer == mini_fires_result && change.offset == i * sizeof(int32_t));
            indices.push_back(change.value);
        }
        OA_CHECK(data.map.mini_fires == indices);
    }
}

/// Joins the recorded 16-column halves and checks the whole marker,
/// including clear pixels and both edges of the visible rectangle.
void check_marker_colour() {
    for (const auto& item : marker_colour_cases) {
        const auto& edges = item.clip_edges;
        const MarkerClip clip{edges[0], edges[1], edges[2], edges[3]};
        const CrestSheet::Frame frame{
            item.input_frame_width,
            item.input_frame_height,
            item.input_frame_origin_x,
            item.input_frame_origin_y,
            {std::begin(item.pixels_indices), std::end(item.pixels_indices)}
        };
        uint8_t palette[256][3]{};
        for (std::size_t i = 0; i < std::size(item.palette_colours) / 4; ++i)
            std::copy_n(item.palette_colours + i * 4, 3, palette[i]);
        ColourPicture picture{32, 32, std::vector<uint16_t>(32 * 32)};
        gui_compose_temp_surface(&picture, frame, palette, 0, 0, 16, clip);

        std::vector<uint16_t> expected(32 * 32);
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const auto& change = marker_colour_changes[item.first_change + i];
            OA_CHECK(change.buffer == marker_colour_left || change.buffer == marker_colour_right);
            const uint32_t pixel = change.offset / 2;
            const uint32_t x = pixel % 16 + (change.buffer == marker_colour_left ? 0u : 16u);
            const uint32_t y = pixel / 16;
            expected.at(y * 32 + x) |=
                static_cast<uint16_t>(change.value << (8 * (change.offset % 2)));
        }
        OA_CHECK(picture.pixels == expected);
    }
}

} // namespace

int main() {
    check_fire_step();
    check_mini_fires();
    check_marker_colour();
    return oa::test::check_exit_status();
}
