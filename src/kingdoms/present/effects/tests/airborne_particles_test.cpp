// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Particle motion, list order, renderer operations, palette keys and the intensity grid.
#include "oa/kingdoms/present/effects.hpp"
#include "oa/base/rand15.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <new>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present::effects;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/effects/tests/cases/airborne_particles_test.txt"
};

enum BurstBuffer : int8_t { burst_em, burst_nodes, burst_point, burst_seq, burst_game };

struct BurstCase {
    oa::test::Ref em_ref{};
    uint32_t count{};
    oa::test::Ref point_ref{};
    oa::test::Ref seq_ref{};
    int32_t landing{};
    int32_t period{};
    oa::test::Ref em_head{};
    uint32_t em_cap{};
    oa::test::Ref nodes_links[2]{};
    int32_t point_xyz[3]{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint16_t seq_ticks{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    oa::test::Ref world{};
    /// Index into burst_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into burst_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BurstCalled : uint8_t { burst_calls_node };

inline const auto& burst_cases = reference_file.cases<BurstCase, 4>("burst");
inline const auto& burst_changes = reference_file.changes<92>("burst");
inline const auto& burst_calls = reference_file.calls<BurstCalled, 1, 3>("burst");

enum ConstructCalled : uint8_t {
    construct_calls_holder,
    construct_calls_lock,
    construct_calls_unlock,
    construct_calls_create,
    construct_calls_release,
    construct_calls_upload,
    construct_calls_refresh,
    construct_calls_drop,
    construct_calls_state,
    construct_calls_points,
    construct_calls_allocate
};

enum DestroyBuffer : int8_t {
    destroy_device,
    destroy_effect,
    destroy_nodes,
    destroy_list,
    destroy_objects
};

struct DestroyCase {
    oa::test::Ref effect_ref{};
    oa::test::Ref device_table{};
    uint32_t effect_width{};
    uint32_t effect_height{};
    uint32_t effect_sw{};
    uint32_t effect_sh{};
    uint32_t effect_cap{};
    int32_t effect_start{};
    int32_t effect_fade{};
    uint8_t effect_rise{};
    oa::test::Ref effect_first{};
    oa::test::Ref effect_last{};
    oa::test::Ref effect_limit{};
    uint32_t effect_texture{};
    uint32_t effect_handle{};
    oa::test::Ref effect_grid{};
    oa::test::Ref effect_pixels{};
    oa::test::Ref effect_head{};
    uint32_t effect_count{};
    uint32_t effect_cursor{};
    oa::test::Ref nodes_links[2]{};
    oa::test::Ref nodes_back[2]{};
    oa::test::Ref list_elements[3]{};
    oa::test::Ref objects_smoke{};
    oa::test::Ref objects_splash{};
    /// Index into destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DestroyCalled : uint8_t {
    destroy_calls_holder,
    destroy_calls_lock,
    destroy_calls_unlock,
    destroy_calls_create,
    destroy_calls_release,
    destroy_calls_upload,
    destroy_calls_refresh,
    destroy_calls_drop,
    destroy_calls_state,
    destroy_calls_points,
    destroy_calls_free,
    destroy_calls_erase,
    destroy_calls_destroy
};

inline const auto& destroy_cases = reference_file.cases<DestroyCase, 3>("destroy");
inline const auto& destroy_changes = reference_file.changes<28>("destroy");
inline const auto& destroy_calls = reference_file.calls<DestroyCalled, 2, 39>("destroy");

enum DiffuseBuffer : int8_t {
    diffuse_device,
    diffuse_effect,
    diffuse_nodes,
    diffuse_cells,
    diffuse_list
};

struct DiffuseCase {
    oa::test::Ref effect_ref{};
    uint8_t refill{};
    oa::test::Ref device_table{};
    uint32_t effect_width{};
    uint32_t effect_height{};
    uint32_t effect_sw{};
    uint32_t effect_sh{};
    uint32_t effect_cap{};
    int32_t effect_start{};
    int32_t effect_fade{};
    uint8_t effect_rise{};
    oa::test::Ref effect_first{};
    oa::test::Ref effect_last{};
    oa::test::Ref effect_limit{};
    uint32_t effect_texture{};
    uint32_t effect_handle{};
    oa::test::Ref effect_grid{};
    oa::test::Ref effect_pixels{};
    oa::test::Ref effect_head{};
    uint32_t effect_count{};
    uint32_t effect_cursor{};
    oa::test::Ref nodes_links0[2]{};
    oa::test::Ref nodes_links1[2]{};
    oa::test::Ref nodes_links2[2]{};
    oa::test::Ref nodes_links3[2]{};
    oa::test::Ref nodes_links4[2]{};
    oa::test::Ref nodes_links5[2]{};
    oa::test::Ref nodes_links6[2]{};
    int32_t nodes_point1[6]{};
    int32_t nodes_point2[6]{};
    int32_t nodes_point3[6]{};
    int32_t nodes_point4[6]{};
    int32_t nodes_point5[6]{};
    int32_t nodes_point6[6]{};
    uint8_t cells_grid[30]{};
    oa::test::Ref list_emitters[2]{};
    oa::test::Ref list_tables[2]{};
    uint8_t result{};
    /// Index into diffuse_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into diffuse_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DiffuseCalled : uint8_t {
    diffuse_calls_holder,
    diffuse_calls_lock,
    diffuse_calls_unlock,
    diffuse_calls_create,
    diffuse_calls_release,
    diffuse_calls_upload,
    diffuse_calls_refresh,
    diffuse_calls_drop,
    diffuse_calls_state,
    diffuse_calls_points,
    diffuse_calls_allocate,
    diffuse_calls_erase,
    diffuse_calls_due,
    diffuse_calls_emit
};

inline const auto& diffuse_cases = reference_file.cases<DiffuseCase, 8>("diffuse");
inline const auto& diffuse_changes = reference_file.changes<142>("diffuse");
inline const auto& diffuse_calls = reference_file.calls<DiffuseCalled, 2, 56>("diffuse");

enum DuplicateBuffer : int8_t {
    duplicate_device,
    duplicate_effect,
    duplicate_nodes,
    duplicate_source,
    duplicate_cells,
    duplicate_samples,
    duplicate_refs
};

struct DuplicateCase {
    oa::test::Ref effect_ref{};
    oa::test::Ref source_ref{};
    oa::test::Ref device_table{};
    oa::test::Ref nodes_links[2]{};
    int32_t source_layout[10]{};
    uint16_t source_flags{};
    oa::test::Ref source_begin{};
    oa::test::Ref source_end{};
    uint32_t source_red{};
    uint32_t source_blue{};
    uint16_t source_light{};
    uint16_t source_dark{};
    oa::test::Ref refs_item{};
    oa::test::Ref result{};
    /// Index into duplicate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into duplicate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DuplicateCalled : uint8_t {
    duplicate_calls_holder,
    duplicate_calls_lock,
    duplicate_calls_unlock,
    duplicate_calls_create,
    duplicate_calls_release,
    duplicate_calls_upload,
    duplicate_calls_refresh,
    duplicate_calls_drop,
    duplicate_calls_state,
    duplicate_calls_points,
    duplicate_calls_allocate,
    duplicate_calls_name,
    duplicate_calls_clone,
    duplicate_calls_erase
};

inline const auto& duplicate_cases = reference_file.cases<DuplicateCase, 3>("duplicate");
inline const auto& duplicate_changes = reference_file.changes<255>("duplicate");
inline const auto& duplicate_calls = reference_file.calls<DuplicateCalled, 6, 45>("duplicate");

enum GravityBuffer : int8_t { gravity_p, gravity_seq, gravity_game };

struct GravityCase {
    const char* name{};
    oa::test::Ref p_ref{};
    int32_t p_xyz[3]{};
    int32_t p_speed[3]{};
    uint16_t p_ticks{};
    oa::test::Ref p_link{};
    uint32_t p_landing{};
    uint32_t p_due{};
    int32_t p_period{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint16_t seq_ticks{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    oa::test::Ref world{};
    uint32_t smoker{};
    uint8_t result{};
    bool smoker_written{};
    uint32_t smoker_after{};
    /// Index into gravity_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into gravity_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GravityCalled : uint8_t { gravity_calls_smoke, gravity_calls_land };

inline const auto& gravity_cases = reference_file.cases<GravityCase, 7>("gravity");
inline const auto& gravity_changes = reference_file.changes<53>("gravity");
inline const auto& gravity_calls = reference_file.calls<GravityCalled, 6, 5>("gravity");

enum HailBuffer : int8_t { hail_p, hail_point, hail_speed, hail_seq, hail_game };

struct HailCase {
    oa::test::Ref p_ref{};
    oa::test::Ref point_ref{};
    oa::test::Ref speed_ref{};
    oa::test::Ref seq_ref{};
    int32_t landing{};
    int32_t interval{};
    int32_t point_xyz[3]{};
    int32_t speed_xyz[3]{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint16_t seq_ticks{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    oa::test::Ref world{};
    oa::test::Ref result{};
    /// Index into hail_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& hail_cases = reference_file.cases<HailCase, 3>("hail");
inline const auto& hail_changes = reference_file.changes<131>("hail");

enum KeysCalled : uint8_t {
    keys_calls_holder,
    keys_calls_lock,
    keys_calls_unlock,
    keys_calls_create,
    keys_calls_release,
    keys_calls_upload,
    keys_calls_refresh,
    keys_calls_drop,
    keys_calls_state,
    keys_calls_points,
    keys_calls_value
};

enum LineBuffer : int8_t { line_em, line_out, line_effect, line_cells };

struct LineCase {
    oa::test::Ref em_ref{};
    oa::test::Ref out_ref{};
    uint32_t em_x{};
    uint32_t em_y{};
    uint32_t em_x_end{};
    uint32_t em_y_end{};
    uint8_t em_fade{};
    oa::test::Ref em_owner{};
    uint32_t effect_width{};
    uint32_t effect_height{};
    int32_t effect_start{};
    oa::test::Ref effect_grid{};
    /// Index into line_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into line_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LineCalled : uint8_t { line_calls_draw };

inline const auto& line_cases = reference_file.cases<LineCase, 7>("line");
inline const auto& line_changes = reference_file.changes<156>("line");
inline const auto& line_calls = reference_file.calls<LineCalled, 1, 151>("line");

enum MidpointBuffer : int8_t { midpoint_em, midpoint_effect, midpoint_cells };

struct MidpointCase {
    oa::test::Ref em_ref{};
    int32_t x{};
    int32_t y{};
    int32_t intensity{};
    int32_t end_x{};
    int32_t end_y{};
    int32_t far_value{};
    int32_t depth{};
    uint32_t em_x{};
    uint32_t em_y{};
    uint32_t em_x_end{};
    uint32_t em_y_end{};
    uint8_t em_fade{};
    oa::test::Ref em_owner{};
    uint32_t effect_width{};
    uint32_t effect_height{};
    int32_t effect_start{};
    oa::test::Ref effect_grid{};
    /// Index into midpoint_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into midpoint_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MidpointCalled : uint8_t { midpoint_calls_draw };

inline const auto& midpoint_cases = reference_file.cases<MidpointCase, 12>("midpoint");
inline const auto& midpoint_changes = reference_file.changes<17>("midpoint");
inline const auto& midpoint_calls = reference_file.calls<MidpointCalled, 1, 31>("midpoint");

enum PuffBuffer : int8_t { puff_objects };

struct PuffCase {
    oa::test::Ref objects_smoke{};
    oa::test::Ref objects_splash{};
    oa::test::Ref smoke{};
    uint8_t result{};
    /// Index into puff_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PuffCalled : uint8_t { puff_calls_step };

using PuffCall = oa::test::Call<PuffCalled, 1>;

inline const auto& puff_cases = reference_file.cases<PuffCase, 2>("puff");
inline const auto& puff_calls = reference_file.calls<PuffCalled, 1, 2>("puff");

enum ReleaseBuffer : int8_t { release_device, release_palette };

struct ReleaseCase {
    oa::test::Ref palette_ref{};
    oa::test::Ref device_table{};
    uint32_t palette_handle{};
    /// Index into release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReleaseCalled : uint8_t {
    release_calls_holder,
    release_calls_lock,
    release_calls_unlock,
    release_calls_create,
    release_calls_release,
    release_calls_upload,
    release_calls_refresh,
    release_calls_drop,
    release_calls_state,
    release_calls_points
};

inline const auto& release_cases = reference_file.cases<ReleaseCase, 2>("release");
inline const auto& release_calls = reference_file.calls<ReleaseCalled, 2, 5>("release");

enum SampleBuffer : int8_t { sample_em, sample_out };

struct SampleCase {
    oa::test::Ref em_ref{};
    oa::test::Ref out_ref{};
    int32_t em_xy[2]{};
    int32_t em_ranges[4]{};
    /// Index into sample_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sample_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SampleCalled : uint8_t { sample_calls_draw };

inline const auto& sample_cases = reference_file.cases<SampleCase, 5>("sample");
inline const auto& sample_changes = reference_file.changes<80>("sample");
inline const auto& sample_calls = reference_file.calls<SampleCalled, 1, 10>("sample");

enum SplashBuffer : int8_t { splash_device, splash_em, splash_nodes, splash_vertices, splash_game };

struct SplashCase {
    oa::test::Ref em_ref{};
    oa::test::Ref device_table{};
    oa::test::Ref em_head{};
    oa::test::Ref em_vertices{};
    oa::test::Ref nodes_link0{};
    oa::test::Ref nodes_link1{};
    oa::test::Ref nodes_link2{};
    oa::test::Ref nodes_prev0{};
    oa::test::Ref nodes_prev1{};
    oa::test::Ref nodes_prev2{};
    int32_t nodes_depth{};
    uint32_t nodes_colour{};
    int32_t nodes_other_depth{};
    uint32_t nodes_other_colour{};
    int32_t nodes_first[3]{};
    int32_t nodes_second[3]{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    oa::test::Ref world{};
    /// Index into splash_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into splash_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SplashCalled : uint8_t {
    splash_calls_holder,
    splash_calls_lock,
    splash_calls_unlock,
    splash_calls_create,
    splash_calls_release,
    splash_calls_upload,
    splash_calls_refresh,
    splash_calls_drop,
    splash_calls_state,
    splash_calls_points
};

inline const auto& splash_cases = reference_file.cases<SplashCase, 4>("splash");
inline const auto& splash_changes = reference_file.changes<105>("splash");
inline const auto& splash_calls = reference_file.calls<SplashCalled, 4, 20>("splash");

enum SprayBuffer : int8_t { spray_device, spray_em, spray_nodes, spray_vertices, spray_game };

struct SprayCase {
    oa::test::Ref em_ref{};
    oa::test::Ref device_table{};
    oa::test::Ref em_head{};
    oa::test::Ref em_vertices{};
    oa::test::Ref nodes_link0{};
    oa::test::Ref nodes_link1{};
    oa::test::Ref nodes_link2{};
    oa::test::Ref nodes_prev0{};
    oa::test::Ref nodes_prev1{};
    oa::test::Ref nodes_prev2{};
    int32_t nodes_depth{};
    uint32_t nodes_colour{};
    int32_t nodes_other_depth{};
    uint32_t nodes_other_colour{};
    int32_t nodes_first[3]{};
    int32_t nodes_second[3]{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    oa::test::Ref world{};
    /// Index into spray_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into spray_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SprayCalled : uint8_t {
    spray_calls_holder,
    spray_calls_lock,
    spray_calls_unlock,
    spray_calls_create,
    spray_calls_release,
    spray_calls_upload,
    spray_calls_refresh,
    spray_calls_drop,
    spray_calls_state,
    spray_calls_points
};

inline const auto& spray_cases = reference_file.cases<SprayCase, 4>("spray");
inline const auto& spray_changes = reference_file.changes<105>("spray");
inline const auto& spray_calls = reference_file.calls<SprayCalled, 4, 20>("spray");

enum VelocityBuffer : int8_t { velocity_p };

struct VelocityCase {
    oa::test::Ref p_ref{};
    int32_t p_words[9]{};
    uint8_t result{};
    /// Index into velocity_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& velocity_cases = reference_file.cases<VelocityCase, 4>("velocity");
inline const auto& velocity_changes = reference_file.changes<58>("velocity");

enum CopyEmittersBuffer : int8_t {
    copy_emitters_device,
    copy_emitters_effect,
    copy_emitters_nodes,
    copy_emitters_source,
    copy_emitters_cells,
    copy_emitters_samples,
    copy_emitters_refs,
    copy_emitters_line,
    copy_emitters_spray,
    copy_emitters_temp,
    copy_emitters_burst
};

struct CopyEmittersCase {
    oa::test::Ref effect_ref{};
    oa::test::Ref source_ref{};
    oa::test::Ref device_table{};
    oa::test::Ref nodes_links[2]{};
    int32_t source_layout[10]{};
    uint16_t source_flags{};
    oa::test::Ref source_begin{};
    oa::test::Ref source_end{};
    uint32_t source_red{};
    uint32_t source_blue{};
    uint16_t source_light{};
    uint16_t source_dark{};
    oa::test::Ref refs_items[3]{};
    uint8_t refs_line[65]{};
    uint8_t refs_spray[68]{};
    uint8_t refs_burst[52]{};
    oa::test::Ref result{};
    /// Index into copy_emitters_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into copy_emitters_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CopyEmittersCalled : uint8_t {
    copy_emitters_calls_holder,
    copy_emitters_calls_lock,
    copy_emitters_calls_unlock,
    copy_emitters_calls_create,
    copy_emitters_calls_release,
    copy_emitters_calls_upload,
    copy_emitters_calls_refresh,
    copy_emitters_calls_drop,
    copy_emitters_calls_state,
    copy_emitters_calls_points,
    copy_emitters_calls_allocate,
    copy_emitters_calls_name,
    copy_emitters_calls_erase
};

inline const auto& copy_emitters_cases = reference_file.cases<CopyEmittersCase, 3>("copy_emitters");
inline const auto& copy_emitters_changes = reference_file.changes<361>("copy_emitters");
inline const auto& copy_emitters_calls =
    reference_file.calls<CopyEmittersCalled, 6, 59>("copy_emitters");

enum MixedRefillBuffer : int8_t {
    mixed_refill_device,
    mixed_refill_effect,
    mixed_refill_nodes,
    mixed_refill_source,
    mixed_refill_cells,
    mixed_refill_samples,
    mixed_refill_refs,
    mixed_refill_line,
    mixed_refill_spray,
    mixed_refill_stream
};

struct MixedRefillCase {
    oa::test::Ref effect_ref{};
    uint8_t refill{};
    oa::test::Ref device_table{};
    int32_t effect_cap{};
    oa::test::Ref refs_items[2]{};
    uint32_t stream_seed{};
    uint8_t result{};
    /// Index into mixed_refill_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mixed_refill_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MixedRefillCalled : uint8_t {
    mixed_refill_calls_holder,
    mixed_refill_calls_lock,
    mixed_refill_calls_unlock,
    mixed_refill_calls_create,
    mixed_refill_calls_release,
    mixed_refill_calls_upload,
    mixed_refill_calls_refresh,
    mixed_refill_calls_drop,
    mixed_refill_calls_state,
    mixed_refill_calls_points,
    mixed_refill_calls_allocate,
    mixed_refill_calls_erase,
    mixed_refill_calls_stream
};

inline const auto& mixed_refill_cases = reference_file.cases<MixedRefillCase, 2>("mixed_refill");
inline const auto& mixed_refill_changes = reference_file.changes<59>("mixed_refill");
inline const auto& mixed_refill_calls =
    reference_file.calls<MixedRefillCalled, 2, 18>("mixed_refill");

enum JoinedBuffer : int8_t { joined_device, joined_em, joined_nodes, joined_vertices, joined_game };

struct JoinedCase {
    oa::test::Ref em_ref{};
    oa::test::Ref device_table{};
    oa::test::Ref em_head{};
    oa::test::Ref em_vertices{};
    oa::test::Ref nodes_link0{};
    oa::test::Ref nodes_link1{};
    oa::test::Ref nodes_link2{};
    oa::test::Ref nodes_prev0{};
    oa::test::Ref nodes_prev1{};
    oa::test::Ref nodes_prev2{};
    int32_t nodes_depth{};
    uint32_t nodes_colour{};
    int32_t nodes_other_depth{};
    uint32_t nodes_other_colour{};
    int32_t nodes_first[3]{};
    int32_t nodes_second[3]{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    oa::test::Ref world{};
    /// Index into joined_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into joined_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum JoinedCalled : uint8_t {
    joined_calls_holder,
    joined_calls_lock,
    joined_calls_unlock,
    joined_calls_create,
    joined_calls_release,
    joined_calls_upload,
    joined_calls_refresh,
    joined_calls_drop,
    joined_calls_state,
    joined_calls_points
};

inline const auto& joined_cases = reference_file.cases<JoinedCase, 1>("joined");
inline const auto& joined_changes = reference_file.changes<62>("joined");
inline const auto& joined_calls = reference_file.calls<JoinedCalled, 4, 6>("joined");

/// Builds the expected bytes by applying just the changes for this buffer.
template <class Case, class Change, class T>
void check_bytes(const Case& c, const Change& changes, int buffer, T before, const T& after) {
    auto bytes = std::as_writable_bytes(std::span<T>(&before, 1));
    for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& change = changes[i];
        if (change.buffer != buffer)
            continue;
        OA_CHECK(change.offset < bytes.size());
        if (change.offset < bytes.size())
            bytes[change.offset] = std::byte(change.value);
    }
    if (std::memcmp(&before, &after, sizeof(T)) != 0) {
        auto actual = std::as_bytes(std::span<const T>(&after, 1));
        const size_t index =
            std::mismatch(bytes.begin(), bytes.end(), actual.begin()).first - bytes.begin();
        std::fprintf(
            stderr,
            "buffer %d case starting at change %u, byte %zu: expected %u, got %u\n",
            buffer,
            c.first_change,
            index,
            unsigned(bytes[index]),
            unsigned(actual[index])
        );
        OA_CHECK(false);
    }
}

/// Fills even the fields the call must leave alone.
template <class T>
T filled(uint8_t value) {
    std::array<uint8_t, sizeof(T)> bytes;
    bytes.fill(value);
    return std::bit_cast<T>(bytes);
}

/// Recreates the small fixture slots. Large buffers supply their own base.
template <class Ref>
oa_ref32 slot(Ref ref) {
    constexpr oa_ref32 first = 0x38001000, stride = 256;
    return (ref.buffer < 0 ? 0u : first + stride * uint32_t(ref.buffer)) + uint32_t(ref.offset);
}

/// Makes the sequence shared by the motion and animation cases.
template <class Case>
oa::formats::gaf::Sequence picture(const Case& c) {
    oa::formats::gaf::Sequence sequence{};
    sequence.repeat_flags = c.seq_repeat;
    sequence.frames.resize(c.seq_frames);
    sequence.frames.front().duration = c.seq_ticks;
    return sequence;
}

/// Reads a world point from a case.
CellPoint position(const int32_t* p) {
    return {p[0], p[1], p[2]};
}

void check_motion() {
    for (const auto& c : velocity_cases) {
        CircleParticle p{
            position(c.p_words),
            position(c.p_words + 3),
            uint32_t(c.p_words[6]),
            c.p_words[7],
            c.p_words[8]
        };
        const auto before = p;
        OA_CHECK(int(render_add_particle_velocity(p)) == c.result);
        check_bytes(c, velocity_changes, velocity_p, before, p);
    }
    for (const auto& c : hail_cases) {
        KingdomsGame game{};
        game.sim_tick = c.game_tick;
        auto frames = picture(c);
        auto p = filled<HailParticle>(0xa5);
        const auto before = p;
        OA_CHECK(
            &render_init_particle_animation(
                p,
                position(c.point_xyz),
                position(c.speed_xyz),
                {slot(c.seq_ref), &frames},
                c.landing,
                c.interval,
                game
            ) == &p
        );
        check_bytes(c, hail_changes, hail_p, before, p);
    }
}

struct SmokeEvent {
    CellPoint point{};
    std::vector<uint32_t> args{};
};

void check_gravity() {
    for (const auto& c : gravity_cases) {
        KingdomsGame game{};
        game.gravity = c.game_gravity;
        game.sim_tick = c.game_tick;
        auto frames = picture(c);
        HailParticle p{
            position(c.p_xyz), position(c.p_speed), {}, int32_t(c.p_landing), c.p_due, c.p_period
        };
        p.animation.remaining = c.p_ticks;
        p.animation.sequence = slot(c.p_link);
        const auto before = p;
        SprayState state{};
        state.smoke = c.smoker;
        // A distinct picture per explosion class identifies the landing the manager received.
        ExplosionClasses classes{};
        classes.count = 64;
        classes.rows = std::make_unique<KingdomsExplosionClass[]>(64);
        auto& choices = classes.sequences[4];
        choices = std::make_unique<oa_ref32[]>(64);
        for (uint32_t i = 0; i < 64; ++i) {
            classes.rows[i] = {0, 1, 4 + 4 * i};
            choices[i] = i + 1;
        }
        uint32_t random{};
        WorldEffects world{game, classes, random};
        world.pictures.context = &frames;
        world.pictures.sequence = [](void* user, oa_ref32) -> const oa::formats::gaf::Sequence& {
            return *static_cast<const oa::formats::gaf::Sequence*>(user);
        };
        auto storage = std::make_unique<EffectStorage>();
        storage->pool_base = 100;
        render_create_effect_manager(world, std::move(storage));
        SmokeEvent event{};
        ParticleHooks hooks{};
        hooks.context = &event;
        hooks.smoke = [](void* user,
                         oa_ref32 emitter,
                         uint32_t count,
                         const CellPoint& point,
                         int32_t period,
                         uint8_t kind,
                         uint8_t steam) {
            auto& e = *static_cast<SmokeEvent*>(user);
            OA_CHECK(e.args.empty());
            e.point = point;
            e.args = {emitter, count, 0, uint32_t(period), kind, steam};
        };
        OA_CHECK(int(render_step_particle_gravity(p, world, {}, frames, state, hooks)) == c.result);
        check_bytes(c, gravity_changes, gravity_p, before, p);
        const auto& pool = world.manager->pool;
        const auto* call_record = c.call_count ? &gravity_calls[c.first_call] : nullptr;
        if (call_record && call_record->called == gravity_calls_land) {
            OA_CHECK(event.args.empty());
            OA_CHECK(call_record->argument_count == 3);
            OA_CHECK(call_record->arguments[0].buffer == gravity_p);
            OA_CHECK(call_record->arguments[0].offset == 0);
            if (int32_t(call_record->arguments[1].offset) == -1) {
                OA_CHECK(int32_t(call_record->arguments[2].offset) == -1);
                OA_CHECK(pool.effects.active == 0);
                OA_CHECK(pool.free_head == 100);
                continue;
            }
            OA_CHECK(pool.effects.active == 100);
            const auto& impact = pool.effects.nodes[0];
            OA_CHECK(impact.next == 0);
            OA_CHECK(impact.position.x == p.position.x);
            OA_CHECK(impact.position.y == p.position.y);
            OA_CHECK(impact.position.z == p.position.z);
            OA_CHECK(impact.cursor.sequence == call_record->arguments[1].offset + 1);
            OA_CHECK((impact.timed != 0) == (int32_t(call_record->arguments[2].offset) >= 0));
            continue;
        }
        OA_CHECK(pool.effects.active == 0);
        OA_CHECK(event.args.empty() == (c.call_count == 0));
        if (call_record) {
            const auto& call = *call_record;
            OA_CHECK(call.called == gravity_calls_smoke);
            OA_CHECK(event.point.x == p.position.x);
            OA_CHECK(event.point.y == p.position.y);
            OA_CHECK(event.point.z == p.position.z);
            OA_CHECK(call.argument_count == event.args.size());
            for (size_t i = 0; i < event.args.size(); ++i)
                OA_CHECK(event.args[i] == call.arguments[i].offset);
        }
    }
}

/// Hail without a trail must not draw from the battle's random stream for smoke.
void check_hail_smoke() {
    constexpr uint32_t start = 12;
    constexpr uint32_t ticks = 10;
    for (const int32_t interval : {-1, 5}) {
        KingdomsGame game{};
        game.sim_tick = start;
        oa::formats::gaf::Sequence frames{};
        frames.frames.resize(1);
        ParticleEmitter emitter{0, 0, 0, 0, 4};
        std::array<ParticleNode<HailParticle>, 2> nodes{};
        ParticleRange<HailParticle> store{0, nodes, 0};
        render_spawn_velocity_burst(
            emitter, store, uint32_t(nodes.size()), {}, {1, &frames}, -1, interval, game
        );
        OA_CHECK(emitter.count == nodes.size());
        ExplosionClasses classes{};
        uint32_t random{};
        WorldEffects world{game, classes, random};
        const SprayState state{};
        uint32_t puffs = 0;
        ParticleHooks hooks{};
        hooks.context = &puffs;
        hooks.smoke =
            [](void* user, oa_ref32, uint32_t count, const CellPoint&, int32_t, uint8_t, uint8_t) {
                *static_cast<uint32_t*>(user) += count;
            };
        for (uint32_t tick = 0; tick < ticks; ++tick) {
            game.sim_tick = start + tick;
            for (auto& node : nodes)
                OA_CHECK(
                    render_step_particle_gravity(node.particle, world, {}, frames, state, hooks)
                );
        }
        OA_CHECK(puffs == (interval < 0 ? 0u : 4u));
    }
}

template <class T, class Case, class Change, class Call>
void check_spawn(const Case& c, const Change& changes, const Call& calls) {
    auto frames = picture(c);
    const ParticleSequence sequence{slot(c.seq_ref), &frames};
    ParticleEmitter emitter{0, 0, slot(c.em_head), 0, c.em_cap};
    std::array<ParticleNode<T>, 3> nodes{};
    nodes[0].next = slot(c.nodes_links[0]);
    nodes[0].previous = slot(c.nodes_links[1]);
    const auto old_nodes = nodes;
    const auto old_emitter = emitter;
    ParticleRange<T> store{emitter.head, nodes, 1};
    KingdomsGame game{};
    game.sim_tick = c.game_tick;
    render_spawn_velocity_burst(
        emitter, store, c.count, position(c.point_xyz), sequence, c.landing, c.period, game
    );
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = calls[c.first_call + i];
        OA_CHECK(call.arguments[0].offset == int64_t(sizeof(nodes[0])));
        OA_CHECK(call.result.offset == int64_t((i + 1) * sizeof(nodes[0])));
    }
    check_bytes(c, changes, c.em_ref.buffer, old_emitter, emitter);
    check_bytes(c, changes, c.em_head.buffer, old_nodes, nodes);
    OA_CHECK(store.used == 1 + c.call_count);
}

void check_emitters() {
    for (const auto& c : burst_cases)
        check_spawn<HailParticle>(c, burst_changes, burst_calls);
    for (const auto& c : puff_cases) {
        SprayState state{};
        state.smoke = slot(c.smoke);
        ParticleHooks hooks{};
        auto call = puff_calls[c.first_call];
        hooks.context = &call;
        hooks.step = [](void* user, oa_ref32 ref) {
            const auto& step = *static_cast<PuffCall*>(user);
            OA_CHECK(slot(step.arguments[0]) == ref);
            return uint8_t(step.result.offset);
        };
        OA_CHECK(int(render_step_smoke_emitter(state, hooks)) == c.result);
    }
}

/// Checks the supplied draws and the exact position left in the shared stream.
template <class Case, class Calls>
void check_draws(const Case& c, const Calls& calls) {
    uint32_t seed = 1;
    for (uint32_t i = 0; i < c.call_count; ++i)
        OA_CHECK(oa::base::rand15::rand15_step(&seed) == calls[c.first_call + i].result.offset);
    OA_CHECK(oa::base::rand15::rand15() == oa::base::rand15::rand15_step(&seed));
}

void check_lightning() {
    for (const auto& c : sample_cases) {
        oa::base::rand15::rand15_seed(1);
        KingdomsEmitterSpray em{};
        em.x = c.em_xy[0];
        em.y = c.em_xy[1];
        em.dx_min = c.em_ranges[0];
        em.dx_max = c.em_ranges[1];
        em.dy_min = c.em_ranges[2];
        em.dy_max = c.em_ranges[3];
        auto p = filled<GridParticle>(0xa5);
        const auto before = p;
        render_sample_two_ranges(em, p);
        check_bytes(c, sample_changes, sample_out, before, p);
        check_draws(c, sample_calls);
    }
    for (const auto& c : midpoint_cases) {
        oa::base::rand15::rand15_seed(1);
        KingdomsEffect effect{};
        effect.width = int32_t(c.effect_width);
        effect.height = int32_t(c.effect_height);
        std::array<uint8_t, 56> grid{};
        const auto before = grid;
        render_displace_midpoint_grid(
            effect, grid, c.x, c.y, c.intensity, c.end_x, c.end_y, c.far_value, c.depth
        );
        check_bytes(c, midpoint_changes, midpoint_cells, before, grid);
        check_draws(c, midpoint_calls);
    }
    for (const auto& c : line_cases) {
        oa::base::rand15::rand15_seed(1);
        KingdomsEffect effect{};
        effect.width = int32_t(c.effect_width);
        effect.height = int32_t(c.effect_height);
        effect.start_intensity = c.effect_start;
        KingdomsEmitterLightning em{};
        em.x = int32_t(c.em_x);
        em.y = int32_t(c.em_y);
        em.x1 = int32_t(c.em_x_end);
        em.y1 = int32_t(c.em_y_end);
        em.fade = c.em_fade;
        auto p = filled<GridParticle>(0xa5);
        auto grid = filled<std::array<uint8_t, 320>>(8);
        const auto before = grid;
        const auto old_particle = p;
        render_stamp_effect_line(em, effect, grid, p);
        check_bytes(c, line_changes, line_cells, before, grid);
        check_bytes(c, line_changes, line_out, old_particle, p);
        check_draws(c, line_calls);
    }
}

/// Compares device operations in order, omitting the owner's internal lookups.
struct Device {
    struct Event {
        int operation{};
        std::vector<uint32_t> args{};
        uint32_t result{};
    };

    std::vector<Event> expected{};
    size_t index{};
    const KingdomsEffect* owner{};
    const TerrainVertex* vertices{};
    /// How many points the last batch drew, and where the draw said each is,
    /// for a draw that is told to say.
    size_t drawn{};
    std::vector<CellPoint> places{};
    bool placing{};
    const EffectStore* store{};

    template <class Case, class Calls>
    Device(const Case& c, const Calls& calls, const KingdomsEffect* effect = nullptr)
        : owner(effect) {
        for (uint32_t i = c.first_call; i < c.first_call + c.call_count; ++i) {
            const auto& call = calls[i];
            const int op = call.called;
            if (op == release_calls_holder)
                continue;
            Event event{op, {}, uint32_t(call.result.offset)};
            if (op <= release_calls_points) {
                for (size_t j = 1; j < call.argument_count; ++j) {
                    const auto arg = call.arguments[j];
                    if (arg.buffer < 0)
                        event.args.push_back(uint32_t(arg.offset));
                }
            } else {
                using Kind = decltype(call.called);
                if constexpr (
                    std::is_same_v<Kind, KeysCalled> || std::is_same_v<Kind, ConstructCalled>
                )
                    continue;
                if constexpr (
                    std::is_same_v<Kind, DuplicateCalled> ||
                    std::is_same_v<Kind, CopyEmittersCalled> ||
                    std::is_same_v<Kind, MixedRefillCalled>
                )
                    continue;
                if constexpr (std::is_same_v<Kind, DestroyCalled>) {
                    if (op != destroy_calls_destroy)
                        continue;
                    event.args = {slot(call.arguments[0]), slot(call.arguments[1])};
                }
                if constexpr (std::is_same_v<Kind, DiffuseCalled>) {
                    if (op != diffuse_calls_due)
                        continue;
                    event.args = {slot(call.arguments[0])};
                }
            }
            expected.push_back(event);
        }
    }

    static Device& get(void* user) { return *static_cast<Device*>(user); }

    uint32_t take(int op, std::vector<uint32_t> args = {}) {
        OA_CHECK(index < expected.size());
        if (index >= expected.size())
            std::exit(oa::test::check_exit_status());
        const auto& e = expected[index++];
        OA_CHECK(e.operation == op);
        OA_CHECK(e.args == args);
        return e.result;
    }

    ParticleHooks hooks() {
        ParticleHooks h{};
        h.context = this;
        h.destroy = [](void* user, oa_ref32 emitter, uint32_t flag) {
            get(user).take(destroy_calls_destroy, {emitter, flag});
        };
        h.due = [](void* user, oa_ref32 emitter, int32_t, int32_t&) {
            return uint8_t(get(user).take(diffuse_calls_due, {emitter}));
        };
        auto& p = h.picture;
        p.context = this;
        p.lock = [](void* user) { get(user).take(release_calls_lock); };
        p.unlock = [](void* user) { get(user).take(release_calls_unlock); };
        p.create_palette = [](void* user, const KingdomsEffect& effect) {
            auto& d = get(user);
            OA_CHECK(d.owner == &effect);
            return d.take(release_calls_create);
        };
        p.release_palette = [](void* user, KingdomsEffect& effect) {
            auto& d = get(user);
            OA_CHECK(d.owner == &effect && effect.palette_handle != 0);
            d.take(release_calls_release);
        };
        p.upload = [](void* user,
                      int32_t kind,
                      int32_t width,
                      int32_t height,
                      const uint16_t* pixels,
                      uint32_t flags,
                      oa_ref32 palette) {
            auto& d = get(user);
            OA_CHECK(d.store->pixels.get() == pixels);
            OA_CHECK(palette == 0);
            return d.take(
                release_calls_upload, {uint32_t(kind), uint32_t(width), uint32_t(height), flags}
            );
        };
        p.release = [](void* user, oa_ref32& handle) {
            auto& d = get(user);
            OA_CHECK(handle == d.owner->tail_a);
            d.take(release_calls_drop);
        };
        p.refresh = [](void* user, oa_ref32 handle) {
            get(user).take(release_calls_refresh, {handle});
        };
        p.state = [](void* user, int32_t mode, int32_t value) {
            get(user).take(release_calls_state, {uint32_t(mode), uint32_t(value)});
        };
        p.fan = [](void* user, int32_t kind, std::span<const TerrainVertex> batch) {
            auto& d = get(user);
            OA_CHECK(batch.data() == d.vertices);
            // Every place is told before the batch is drawn.
            if (d.placing)
                OA_CHECK(d.places.size() == batch.size());
            d.drawn = batch.size();
            d.take(release_calls_points, {uint32_t(kind), uint32_t(batch.size())});
        };
        return h;
    }

    void check() const { OA_CHECK(index == expected.size()); }
};

template <class T, class Case, class Calls, class Changes>
void check_points(const Case& c, const Calls& calls, const Changes& changes) {
    Device device(c, calls);
    const auto point_slot = [&](auto ref) {
        const auto offset = slot(ref) - slot(c.em_head);
        OA_CHECK(offset % sizeof(ParticleNode<T>) == 0);
        return static_cast<oa_ref32>(offset / sizeof(ParticleNode<T>) + 1);
    };
    ParticleChain emitter{};
    emitter.sentinel = point_slot(c.em_head);
    std::array<ParticleNode<T>, 3> nodes{};
    nodes[0].next = point_slot(c.nodes_link0);
    nodes[1].next = point_slot(c.nodes_link1);
    nodes[2].next = point_slot(c.nodes_link2);
    nodes[0].previous = point_slot(c.nodes_prev0);
    nodes[1].previous = point_slot(c.nodes_prev1);
    nodes[2].previous = point_slot(c.nodes_prev2);

    ParticleStore<T> store{nodes, 0, 3};
    auto vertices = filled<std::array<TerrainVertex, 2>>(0xab);
    device.vertices = vertices.data();
    auto hooks = device.hooks();
    for (size_t i = 0; i < 2; ++i) {
        auto& p = nodes[i + 1].particle;
        p.depth = i ? c.nodes_other_depth : c.nodes_depth;
        p.colour = i ? c.nodes_other_colour : c.nodes_colour;
        p.position = position(i ? c.nodes_second : c.nodes_first);
    }
    KingdomsGame game{};
    game.view_x = c.game_view[0];
    game.view_y = c.game_view[1];
    oa::Rect32 clip{c.game_clip[0], c.game_clip[1], c.game_clip[2], c.game_clip[3]};
    const auto old_vertices = vertices;
    const auto old_nodes = nodes;
    device.placing = true;
    const PointPlaces places{&device, [](void* user, const CellPoint& place) {
                                 Device::get(user).places.push_back(place);
                             }};
    if constexpr (std::is_same_v<T, SprayParticle>) {
        render_draw_spray_particles(emitter, store, vertices, game, clip, hooks.picture, places);
    } else {
        render_draw_visible_particles(emitter, store, vertices, game, clip, hooks.picture, places);
    }
    check_bytes(c, changes, c.em_head.buffer, old_nodes, nodes);
    check_bytes(c, changes, c.em_vertices.buffer, old_vertices, vertices);
    device.check();
    // A place for each point of the batch the program drew: the place of the
    // particle the program projected to that vertex, in the order of the list.
    OA_CHECK(device.places.size() == device.drawn);
    size_t told = 0;
    for (auto ref = nodes[emitter.sentinel - 1].next; ref != emitter.sentinel;
         ref = nodes[ref - 1].next) {
        const auto& particle = nodes[ref - 1].particle;
        if (told == device.places.size())
            break;
        if (vertices[told].x != static_cast<float>(particle.screen_x) ||
            vertices[told].y != static_cast<float>(particle.screen_y))
            continue;
        const CellPoint at = particle.position;
        const auto& place = device.places[told++];
        OA_CHECK(place.x == at.x && place.y == at.y && place.z == at.z);
    }
    OA_CHECK(told == device.places.size());
}

/// Draws a ring filled by the spray emitter without rebuilding its links or colours.
// The step's result for each drop comes from its height: a drop above the
// ground keeps falling and one on the ground lands. The sea sits above every
// drop, so a landing leaves no spot.
// clang-format off
enum SprayWalkBuffer : int8_t { spray_walk_em, spray_walk_nodes };

struct SprayWalkCase {
    oa::test::Ref em_ref{};
    oa::test::Ref em_head{};
    uint32_t em_count{};
    oa::test::Ref nodes_links0[2]{};
    oa::test::Ref nodes_links1[2]{};
    oa::test::Ref nodes_links2[2]{};
    oa::test::Ref nodes_links3[2]{};
    uint32_t free_head{};
    uint8_t result{};
    bool free_head_written{};
    uint32_t free_head_after{};
    /// Index into spray_walk_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into spray_walk_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SprayWalkCalled : uint8_t { spray_walk_calls_step };

inline const auto& spray_walk_cases = reference_file.cases<SprayWalkCase, 5>("spray_walk");
inline const auto& spray_walk_changes = reference_file.changes<25>("spray_walk");
inline const auto& spray_walk_calls = reference_file.calls<SprayWalkCalled, 1, 12>("spray_walk");

// clang-format on

/// Reads the word a case's node buffer holds at the offset after the call.
/// The recorder places the node buffer on a 256-byte boundary, so the low byte
/// of a link names the node's offset; a word whose upper bytes became zero is a
/// plain number.
uint32_t walked_word(const SprayWalkCase& c, uint32_t offset, uint32_t before) {
    uint32_t word = before;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = spray_walk_changes[c.first_change + i];
        if (change.buffer != spray_walk_nodes || change.offset / 4 != offset / 4)
            continue;
        const auto shift = 8 * (change.offset % 4);
        word = (word & ~(0xffu << shift)) | (uint32_t(change.value) << shift);
    }
    return word;
}

void check_spray_walk(const SprayWalkCase& c) {
    constexpr uint32_t node_bytes = sizeof(ParticleNode<SprayParticle>);
    constexpr oa_ref32 outside = 0;
    constexpr int32_t falling = 100 << 16;
    constexpr uint32_t pointer_mark = 0x100;
    OA_CHECK(node_bytes == 48);
    std::array<ParticleNode<SprayParticle>, 4> nodes{};
    std::array<ParticleVertex, 3> buffer{};
    std::array<uint32_t, 3> palette{};
    SprayStore store{{nodes}, buffer, palette};
    SprayEmitter emitter{};
    const auto slot = [](const oa::test::Ref& ref) {
        return static_cast<oa_ref32>(ref.offset / node_bytes + 1);
    };
    emitter.list.sentinel = slot(c.em_head);
    emitter.list.count = c.em_count;
    emitter.list.cap = 3;
    const oa::test::Ref* links[] = {c.nodes_links0, c.nodes_links1, c.nodes_links2, c.nodes_links3};
    for (uint32_t i = 0; i < nodes.size(); ++i) {
        if (links[i][0].buffer == spray_walk_nodes) {
            nodes[i].next = slot(links[i][0]);
            nodes[i].previous = slot(links[i][1]);
        }
    }
    OA_CHECK(c.free_head == 99);
    store.drops.free_head = outside;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = spray_walk_calls[c.first_call + i];
        OA_CHECK(
            call.called == spray_walk_calls_step && call.arguments[0].buffer == spray_walk_nodes
        );
        const auto index = static_cast<uint32_t>(call.arguments[0].offset / node_bytes);
        OA_CHECK(
            static_cast<size_t>(call.arguments[0].offset % node_bytes) ==
            offsetof(ParticleNode<SprayParticle>, particle)
        );
        nodes[index].particle.position.y = (call.result.offset & 0xff) ? falling : 0;
    }
    KingdomsGame game{};
    game.map_tiles_x = 2;
    game.map_tiles_y = 2;
    game.gravity = 1;
    game.sea_level = 255;
    oa::kingdoms::sim::map::MapPlot plots[4]{};
    for (auto& plot : plots)
        plot.height = 9;
    ParticleNode<SplashParticle> spot_nodes[2]{};
    ParticleStore<SplashParticle> spots{spot_nodes};
    ParticleChain splashes{};
    splashes.cap = 1;
    spot_nodes[0].next = spot_nodes[0].previous = 1;
    const auto before = nodes;
    const bool live = render_step_spray_freelist(emitter, store, game, plots, splashes, spots);
    OA_CHECK(live == (c.result != 0));
    OA_CHECK(splashes.count == 0);
    uint32_t count = c.em_count;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = spray_walk_changes[c.first_change + i];
        if (change.buffer == spray_walk_em) {
            OA_CHECK(change.offset == offsetof(ParticleChain, count));
            count = change.value;
        }
    }
    OA_CHECK(emitter.list.count == count);
    // Every drop was stepped once: the drop's fall speed grew by the gravity.
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto index = static_cast<size_t>(
            spray_walk_calls[c.first_call + i].arguments[0].offset / node_bytes
        );
        OA_CHECK(nodes[index].particle.velocity.y == before[index].particle.velocity.y - 1);
    }
    const auto expected = [&](uint32_t offset, oa_ref32 initial) {
        const uint32_t word = walked_word(c, offset, pointer_mark | (initial - 1) * node_bytes);
        if (word & ~0xffu)
            return static_cast<oa_ref32>((word & 0xff) / node_bytes + 1);
        OA_CHECK(word == c.free_head);
        return outside;
    };
    for (uint32_t i = 0; i < nodes.size(); ++i) {
        if (!before[i].next)
            continue;
        OA_CHECK(nodes[i].next == expected(i * node_bytes, before[i].next));
        OA_CHECK(nodes[i].previous == expected(i * node_bytes + 4, before[i].previous));
    }
    const oa_ref32 head = c.free_head_written
                              ? static_cast<oa_ref32>((c.free_head_after & 0xff) / node_bytes + 1)
                              : outside;
    OA_CHECK(store.drops.free_head == head);
}

void check_spawned_spray() {
    std::array<ParticleNode<SprayParticle>, 4> nodes{};
    std::array<ParticleVertex, 3> buffer{};
    std::array<uint32_t, 3> palette{};
    const uint32_t colours[] = {0xff113399, 0xffae3567, 0xffeeddcc};
    SprayStore store{{nodes}, buffer, palette};
    SprayEmitter emitter{};
    emitter.construct(store, 3, colours);
    uint32_t seed = 123456;
    render_emit_on_random_heading(emitter, store, seed, 2, {305419896, -65793, 77});
    OA_CHECK(emitter.list.count == 2 && emitter.list.sentinel == 1);
    const auto before = nodes;
    KingdomsGame game{};
    const auto& draw = joined_cases[0];
    Device device(draw, joined_calls);
    const auto initial = filled<std::array<TerrainVertex, 2>>(0xab);
    auto vertices = initial;
    device.vertices = vertices.data();
    render_draw_spray_particles(
        emitter.list,
        store.drops,
        vertices,
        game,
        {-10000, -10000, 10000, 10000},
        device.hooks().picture
    );
    device.check();
    check_bytes(draw, joined_changes, joined_nodes, before, nodes);
    check_bytes(draw, joined_changes, joined_vertices, initial, vertices);
    OA_CHECK(nodes[0].next == 2 && nodes[0].previous == 3);
    OA_CHECK(nodes[1].next == 3 && nodes[1].previous == 1);
    OA_CHECK(nodes[2].next == 1 && nodes[2].previous == 2);
    emitter.destroy(store);
    OA_CHECK(store.drops.free_head == 1 && emitter.list.count == 0);
}

void check_palette() {
    for (const auto& c : release_cases) {
        KingdomsEffect effect{};
        effect.palette_handle = c.palette_handle;
        Device d(c, release_calls, &effect);
        render_release_effect_texture(effect, d.hooks().picture);
        OA_CHECK(effect.palette_handle == c.palette_handle);
        d.check();
    }
}

using GridNode = ParticleNode<GridParticle>;

template <class Case>
KingdomsEffect copy_source(const Case& c) {
    KingdomsEffect source{};
    const auto* a = c.source_layout;
    source.name = uint32_t(a[0]);
    source.width = a[1];
    source.height = a[2];
    source.surface = uint32_t(a[3]);
    source.pitch = uint32_t(a[4]);
    source.anchor_x = a[5];
    source.anchor_y = a[6];
    source.max_particles = a[7];
    source.start_intensity = a[8];
    source.fade_speed = a[9];
    source.rise = uint8_t(c.source_flags);
    source.translucent = uint8_t(c.source_flags >> 8);
    source.palette[0] = c.source_red;
    source.palette[255] = c.source_blue;
    source.packed[0] = c.source_light;
    source.packed[255] = c.source_dark;
    source.emitters_begin = slot(c.source_begin);
    source.emitters_end = slot(c.source_end);
    return source;
}

/// Carry the copied pair, links and grid from the first refill to the second.
void check_mixed_refill(
    KingdomsEffect& effect, EffectStore& store, std::array<GridNode, 3>& nodes
) {
    std::array<uint8_t, 320> grid{};
    for (const auto& c : mixed_refill_cases) {
        Device device(c, mixed_refill_calls, &effect);
        auto hooks = device.hooks();
        hooks.due = [](void*, oa_ref32, int32_t rate, int32_t& countdown) {
            if (--countdown > 0)
                return uint8_t{0};
            countdown = rate;
            return uint8_t{1};
        };
        effect.max_particles = c.effect_cap;
        const auto before = effect;
        const auto links = nodes;
        const auto cells = grid;
        const auto line = store.records[0].storage;
        const auto spray = store.records[1].storage;
        oa::base::rand15::rand15_seed(c.stream_seed);
        OA_CHECK(int(render_diffuse_particle_grid(effect, store, c.refill, hooks)) == c.result);
        device.check();
        std::copy_n(store.grid.get(), grid.size(), grid.begin());
        check_bytes(c, mixed_refill_changes, mixed_refill_effect, before, effect);
        check_bytes(c, mixed_refill_changes, mixed_refill_nodes, links, nodes);
        check_bytes(c, mixed_refill_changes, mixed_refill_cells, cells, grid);
        check_bytes(c, mixed_refill_changes, mixed_refill_line, line, store.records[0].storage);
        check_bytes(c, mixed_refill_changes, mixed_refill_spray, spray, store.records[1].storage);
        uint32_t seed = c.stream_seed;
        for (uint32_t i = c.first_call; i < c.first_call + c.call_count; ++i)
            if (mixed_refill_calls[i].called == mixed_refill_calls_stream)
                oa::base::rand15::rand15_step(&seed);
        OA_CHECK(oa::base::rand15::rand15() == oa::base::rand15::rand15_step(&seed));
    }
}

/// Bind a fixture's operation table to the corresponding local emitter type.
template <class Emitter>
void set_emitter(
    TextureEmitterSlot& slot, const uint8_t (&bytes)[sizeof(Emitter)], TextureOperations type
) {
    auto* emitter = new (slot.storage.data()) Emitter;
    std::memcpy(emitter, bytes, sizeof(Emitter));
    emitter->operations = static_cast<oa_ref32>(type);
}

/// Compare every copied byte, including name padding and the lightning owner.
void check_emitter(const CopyEmittersCase& c, int buffer, const TextureEmitterSlot& record) {
    auto bytes = record.storage;
    TextureOperations type{};
    std::memcpy(&type, bytes.data(), sizeof type);
    const auto* table = type == TextureOperations::lightning ? c.refs_line
                        : type == TextureOperations::spray   ? c.refs_spray
                        : type == TextureOperations::burst   ? c.refs_burst
                                                             : nullptr;
    OA_CHECK(table != nullptr);
    if (table)
        std::memcpy(bytes.data(), table, sizeof type);
    check_bytes(c, copy_emitters_changes, buffer, filled<decltype(bytes)>(0xab), bytes);
}

/// Copy an unknown name, three emitters, or the pair used by the refill cases.
void check_copied_emitters(const CopyEmittersCase& c) {
    const auto source = copy_source(c);
    const size_t count = (source.emitters_end - source.emitters_begin) / sizeof(oa_ref32);
    EffectStore original{}, store{};
    original.self = 0x38001900;
    original.name = "Flame";
    original.first_emitter = 100;
    original.emitters = std::make_unique<oa_ref32[]>(count);
    std::array<TextureEmitterSlot, 3> input{}, output{};
    original.records = input;
    set_emitter<KingdomsEmitterSpray>(input[0], c.refs_spray, TextureOperations::spray);
    set_emitter<KingdomsEmitterLightning>(input[1], c.refs_line, TextureOperations::lightning);
    set_emitter<KingdomsEmitterBurst>(input[2], c.refs_burst, TextureOperations::burst);
    // Source records start at offsets 32, 128 and 224 in the fixture.
    for (size_t i = 0; i < count; ++i) {
        const auto index = (uint32_t(c.refs_items[i].offset) - 32) / 96;
        original.emitters[i] = original.first_emitter + index * uint32_t(sizeof(oa_ref32));
    }
    const auto saved = input;
    std::array<GridNode, 3> nodes{};
    store.particles = {0x38001800, nodes};
    store.self = slot(c.effect_ref);
    store.name_ref = 67;
    store.grid_ref = 0x38002000;
    store.pixels_ref = 0x38002200;
    constexpr oa_ref32 refs_base = 0x38002300;
    constexpr size_t destination = 300;
    store.emitters_ref = refs_base + destination;
    store.first_emitter = 200;
    store.records = std::span(output).first(count);
    for (auto& record : output)
        record.storage.fill(std::byte{0xab});
    KingdomsEffect effect{};
    Device device(c, copy_emitters_calls, &effect);
    device.store = &store;
    OA_CHECK(&render_copy_effect(effect, store, source, original, device.hooks()) == &effect);
    device.check();
    OA_CHECK(std::memcmp(saved.data(), input.data(), sizeof input) == 0);
    check_bytes(c, copy_emitters_changes, copy_emitters_effect, KingdomsEffect{}, effect);
    check_bytes(c, copy_emitters_changes, copy_emitters_nodes, GridNode{}, nodes[0]);

    // Translate the destination owner's tokens back to the fixture's allocation slots.
    constexpr std::array<oa_ref32, 3> allocations{0x38002500, 0x38002600, 0x38002800};
    constexpr std::array buffers{copy_emitters_line, copy_emitters_spray, copy_emitters_burst};
    std::array<oa_ref32, destination / sizeof(oa_ref32) + 4> before{};
    constexpr size_t first = destination / sizeof(oa_ref32);
    if (count == 1)
        before[first] = 0xffffffff;
    auto refs = before;
    for (size_t i = 0; i < count; ++i) {
        const auto ref = store.emitters[i];
        const auto offset = ref - store.first_emitter;
        const auto index = offset / sizeof(oa_ref32);
        OA_CHECK(!ref || (offset % sizeof(oa_ref32) == 0 && index < count));
        refs[first + i] = index < count ? allocations[index] : ref;
        if (count > 1)
            check_emitter(c, buffers[i], output[i]);
    }
    check_bytes(c, copy_emitters_changes, copy_emitters_refs, before, refs);
    if (count == 2) {
        for (auto& record : input)
            record.storage.fill(std::byte{});
        check_mixed_refill(effect, store, nodes);
    }
}

void check_copy() {
    for (const auto& c : duplicate_cases) {
        KingdomsEffect effect{}, source{};
        source = copy_source(c);
        EffectStore store{}, original{};
        original.self = 0x38001900;
        if (source.name)
            original.name = "Flame";
        original.emitters = std::make_unique<oa_ref32[]>(1);
        original.emitters[0] = slot(c.refs_item);
        std::array<TextureEmitterSlot, 1> input{}, output{};
        original.first_emitter = original.emitters[0];
        original.records = input;
        store.first_emitter = 124;
        store.records = output;
        std::span<std::byte> storage = input[0].storage;
        const KingdomsEmitterBurst burst{0, "burst", 19, 28, 17, 5};
        OA_CHECK(render_make_texture_emitter(storage, original.self, burst.name, &burst));

        std::array<GridNode, 1> nodes{};
        store.particles = {0x38001800, nodes};
        store.name_ref = 67;
        store.emitters_ref = 0x38002204;
        store.grid_ref = 0x38002000;
        store.pixels_ref = 0x38002100;
        Device d(c, duplicate_calls, &effect);
        d.store = &store;
        OA_CHECK(&render_copy_effect(effect, store, source, original, d.hooks()) == &effect);
        d.check();
        check_bytes(c, duplicate_changes, duplicate_effect, KingdomsEffect{}, effect);
        check_bytes(c, duplicate_changes, duplicate_nodes, GridNode{}, nodes[0]);
        OA_CHECK(store.name == original.name);
        if (source.name)
            OA_CHECK(store.name.data() != original.name.data());
        std::array<uint8_t, 20> grid{};
        std::array<uint16_t, 12> samples{};
        std::copy_n(store.grid.get(), 20, grid.begin());
        std::copy_n(store.pixels.get(), 12, samples.begin());
        check_bytes(c, duplicate_changes, duplicate_cells, filled<decltype(grid)>(0x55), grid);
        check_bytes(
            c, duplicate_changes, duplicate_samples, filled<decltype(samples)>(0x55), samples
        );
        std::array<oa_ref32, 4> refs{slot(c.refs_item)};
        const auto before = refs;
        if (store.emitters) {
            refs[1] = store.emitters[0];
            KingdomsEmitterBurst copy{};
            std::memcpy(&copy, output[0].storage.data(), sizeof copy);
            OA_CHECK(copy.operations == 2 && std::strcmp(copy.name, "burst") == 0);
            OA_CHECK(copy.x == 19 && copy.y == 28 && copy.update_rate == 17);
        }
        check_bytes(c, duplicate_changes, duplicate_refs, before, refs);
    }
}

template <class Case>
KingdomsEffect texture(const Case& c) {
    KingdomsEffect effect{};
    effect.width = int32_t(c.effect_width);
    effect.height = int32_t(c.effect_height);
    effect.max_particles = int32_t(c.effect_cap);
    effect.start_intensity = c.effect_start;
    effect.fade_speed = c.effect_fade;
    effect.rise = c.effect_rise;
    effect.emitters_begin = slot(c.effect_first);
    effect.emitters_end = slot(c.effect_last);
    effect.emitters_cap = slot(c.effect_limit);
    effect.palette_handle = c.effect_texture;
    effect.tail_a = c.effect_handle;
    effect.tail_b = slot(c.effect_grid);
    effect.tail_c = slot(c.effect_pixels);
    effect.list_head = 0x38001800;
    effect.tail_d = c.effect_count;
    effect.tail_e = c.effect_cursor;
    return effect;
}

template <class Ref>
void link(GridNode& node, const Ref* pair) {
    node.next = pair[0].buffer < 0 ? 0 : 0x38001800 + uint32_t(pair[0].offset);
    node.previous = pair[1].buffer < 0 ? 0 : 0x38001800 + uint32_t(pair[1].offset);
}

void check_destroy() {
    for (const auto& c : destroy_cases) {
        auto effect = texture(c);
        EffectStore store{};
        std::array<GridNode, 2> nodes{};
        std::array<oa_ref32, 2> free{};
        store.particles = {effect.list_head, nodes, 1 + c.effect_count, free};
        link(nodes[0], c.nodes_links);
        link(nodes[1], c.nodes_back);
        if (c.effect_count) {
            effect.name = 65;
            store.name = "Flame";
            store.emitters = std::make_unique<oa_ref32[]>(3);
            for (size_t i = 0; i < std::size(c.list_elements); ++i)
                store.emitters[i] = slot(c.list_elements[i]);
            store.grid = std::make_unique<uint8_t[]>(1);
            store.pixels = std::make_unique<uint16_t[]>(1);
        }
        const auto before = effect;
        const auto old_nodes = nodes;
        Device d(c, destroy_calls, &effect);
        render_destroy_effect(effect, store, d.hooks());
        d.check();
        check_bytes(c, destroy_changes, destroy_effect, before, effect);
        check_bytes(c, destroy_changes, destroy_nodes, old_nodes, nodes);
        OA_CHECK(!store.grid && !store.pixels && !store.emitters && store.name.empty());
        OA_CHECK(store.particles.available == 1 + c.effect_count);
        OA_CHECK(free[c.effect_count] == before.list_head);
    }
}

void check_diffusion() {
    for (const auto& c : diffuse_cases) {
        auto effect = texture(c);
        EffectStore store{};
        std::array<GridNode, 10> nodes{};
        std::array<oa_ref32, 10> free{};
        store.particles = {effect.list_head, nodes, 1 + c.effect_count, free};
        link(nodes[0], c.nodes_links0);
        link(nodes[1], c.nodes_links1);
        link(nodes[2], c.nodes_links2);
        link(nodes[3], c.nodes_links3);
        link(nodes[4], c.nodes_links4);
        link(nodes[5], c.nodes_links5);
        link(nodes[6], c.nodes_links6);
        nodes[1].particle = std::bit_cast<GridParticle>(c.nodes_point1);
        nodes[2].particle = std::bit_cast<GridParticle>(c.nodes_point2);
        nodes[3].particle = std::bit_cast<GridParticle>(c.nodes_point3);
        nodes[4].particle = std::bit_cast<GridParticle>(c.nodes_point4);
        nodes[5].particle = std::bit_cast<GridParticle>(c.nodes_point5);
        nodes[6].particle = std::bit_cast<GridParticle>(c.nodes_point6);
        store.emitters = std::make_unique<oa_ref32[]>(2);
        store.emitters[0] = slot(c.list_emitters[0]);
        store.emitters[1] = slot(c.list_emitters[1]);
        std::array<TextureEmitterSlot, 2> records{};
        store.first_emitter = store.emitters[0];
        store.records = records;
        for (auto& record : records) {
            std::span<std::byte> storage = record.storage;
            const KingdomsEmitterSpray spray{0, "spray", 515, 767, 1, 0, 10, 10, 20, 20};
            OA_CHECK(render_make_texture_emitter(storage, store.self, spray.name, &spray));
        }
        store.grid = std::make_unique<uint8_t[]>(30);
        auto grid = std::to_array(c.cells_grid);
        std::copy(grid.begin(), grid.end(), store.grid.get());
        const auto before = effect;
        const auto old_nodes = nodes;
        const auto old_grid = grid;
        Device d(c, diffuse_calls, &effect);
        OA_CHECK(int(render_diffuse_particle_grid(effect, store, c.refill, d.hooks())) == c.result);
        d.check();
        std::copy_n(store.grid.get(), 30, grid.begin());
        check_bytes(c, diffuse_changes, diffuse_effect, before, effect);
        check_bytes(c, diffuse_changes, diffuse_nodes, old_nodes, nodes);
        check_bytes(c, diffuse_changes, diffuse_cells, old_grid, grid);
        uint32_t released = 0;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = diffuse_calls[c.first_call + i];
            if (call.called == diffuse_calls_erase) {
                OA_CHECK(free[released++] == before.list_head + call.arguments[0].offset);
            }
        }
        OA_CHECK(released == store.particles.available);
    }
}

void check_limits() {
    for (const auto ref : {101u, 104u}) {
        oa::test::expect_abort_with("texture emitter references", [ref] {
            KingdomsEffect effect{};
            effect.list_head = 256;
            effect.max_particles = 1;
            effect.emitters_begin = 64;
            effect.emitters_end = 68;
            EffectStore store{};
            std::array<GridNode, 1> storage{};
            storage[0].next = storage[0].previous = 256;
            store.particles = {256, storage, 1};
            std::array<TextureEmitterSlot, 1> slots{};
            store.records = slots;
            store.first_emitter = 100;
            store.emitters = std::make_unique<oa_ref32[]>(1);
            store.emitters[0] = ref;
            static_cast<void>(render_diffuse_particle_grid(effect, store, 1, {}));
        });
    }
    oa::test::expect_abort_with("texture emitters", [] {
        KingdomsEffect effect{}, source{};
        source.emitters_begin = 64;
        source.emitters_end = 68;
        EffectStore store{};
        std::array<GridNode, 1> storage{};
        store.particles = {256, storage};
        Device d(duplicate_cases[0], duplicate_calls, &effect);
        render_copy_effect(effect, store, source, {}, d.hooks());
    });
    oa::test::expect_abort_with("free grid nodes", [] {
        KingdomsEffect effect{};
        effect.list_head = 256;
        std::array<GridNode, 1> storage{};
        storage[0].next = storage[0].previous = 256;
        EffectStore store{};
        store.particles = {256, storage, 1};
        render_destroy_effect(effect, store, {});
    });
    // Only slot two can reach the empty draw buffer. Reject either invalid link first.
    for (const auto link : {0u, 2u, 3u}) {
        oa::test::expect_abort_with(link == 2 ? "point vertices" : "particle links", [link] {
            KingdomsGame game{};
            std::array<ParticleNode<SplashParticle>, 2> points{};
            points[0].next = link;
            points[1].next = 1;
            ParticleStore<SplashParticle> store{points};
            ParticleChain screen{0, 0, 1, 1, 1};
            oa::kingdoms::present::core::PictureHooks hooks{};
            hooks.lock = [](void*) {};
            render_draw_visible_particles(screen, store, {}, game, {}, hooks);
        });
    }
}
} // namespace

int main() {
    check_limits();
    check_motion();
    check_gravity();
    check_hail_smoke();
    check_emitters();
    check_lightning();
    for (const auto& c : spray_cases)
        check_points<SprayParticle>(c, spray_calls, spray_changes);
    for (const auto& c : splash_cases)
        check_points<SplashParticle>(c, splash_calls, splash_changes);
    check_spawned_spray();
    for (const auto& c : spray_walk_cases)
        check_spray_walk(c);
    check_palette();
    check_copy();
    for (const auto& c : copy_emitters_cases)
        check_copied_emitters(c);
    check_destroy();
    check_diffusion();
    return oa::test::check_exit_status();
}
