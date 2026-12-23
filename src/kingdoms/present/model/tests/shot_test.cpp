// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/shot.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstring>
#include <memory>

namespace {
using namespace oa::kingdoms;
namespace model = present::model;
namespace core = present::core;

// Reference cases, generated: set gtjyqswzyn, 4 cases. Do not edit by hand.
enum ProjectShotBuffer : int8_t {
    project_shot_game,
    project_shot_world,
    project_shot_angles,
    project_shot_palette,
    project_shot_node,
    project_shot_points,
    project_shot_rotated,
    project_shot_screen,
    project_shot_materials,
    project_shot_indices,
    project_shot_holder,
    project_shot_device
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProjectShotRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ProjectShotCase {
    ProjectShotRef arg_world{};
    ProjectShotRef arg_node{};
    ProjectShotRef arg_angles{};
    ProjectShotRef arg_palette{};
    ProjectShotRef game_rotated{};
    ProjectShotRef game_screen{};
    int32_t game_camera[2]{};
    uint32_t game_surface{};
    int32_t world_pos[3]{};
    int16_t angles_turn[3]{};
    uint32_t palette_colour{};
    int32_t node_count{};
    int32_t node_faces{};
    int32_t node_selection{};
    ProjectShotRef node_points{};
    ProjectShotRef node_materials{};
    int32_t points_xyz[12]{};
    uint32_t materials_colour{};
    uint32_t materials_size{};
    ProjectShotRef materials_order{};
    uint32_t materials_flags{};
    uint32_t materials_next{};
    ProjectShotRef materials_indices{};
    uint32_t materials_image{};
    uint32_t materials_kind{};
    uint16_t indices_order[4]{};
    uint32_t device_table{};
    ProjectShotRef active{};
    /// Index into project_shot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into project_shot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ProjectShotCase project_shot_cases[] = {
    {{project_shot_world, 0},
     {project_shot_node, 0},
     {project_shot_angles, 0},
     {project_shot_palette, 0},
     {project_shot_rotated, 0},
     {project_shot_screen, 0},
     {30, 40},
     73u,
     {3342336, 1114112, 4784128},
     {0, 0, 0},
     342u,
     4,
     2,
     -1,
     {project_shot_points, 0},
     {project_shot_materials, 0},
     {-131074, 131072, -65536, 131072, 0, -65536, 131072, 65536, 65536, -131072, 0, 65536},
     27u,
     4u,
     {project_shot_indices, 0},
     1u,
     4u,
     {project_shot_indices, 0},
     92u,
     0u,
     {1u, 3u, 2u, 0u},
     12727312u,
     {project_shot_game, 0},
     0,
     25,
     0,
     12},
    {{project_shot_world, 0},
     {project_shot_node, 0},
     {project_shot_angles, 0},
     {project_shot_palette, 0},
     {project_shot_rotated, 0},
     {project_shot_screen, 0},
     {4, 1},
     73u,
     {65539, -22221, 313212},
     {0, 16384, 0},
     343u,
     4,
     2,
     0,
     {project_shot_points, 0},
     {project_shot_materials, 0},
     {-131074, 131072, -65536, 131072, 0, -65536, 131072, 65536, 65536, -131072, 0, 65536},
     27u,
     4u,
     {project_shot_indices, 0},
     1u,
     4u,
     {project_shot_indices, 0},
     92u,
     2u,
     {1u, 3u, 2u, 0u},
     12727312u,
     {project_shot_game, 0},
     25,
     24,
     12,
     12},
    {{project_shot_world, 0},
     {project_shot_node, 0},
     {project_shot_angles, 0},
     {project_shot_palette, 0},
     {project_shot_rotated, 0},
     {project_shot_screen, 0},
     {5, 6},
     73u,
     {-12345, 42139, 500000},
     {234, -2031, 523},
     344u,
     4,
     2,
     -1,
     {project_shot_points, 0},
     {project_shot_materials, 0},
     {-131074, 131072, -65536, 131072, 0, -65536, 131072, 65536, 65536, -131072, 0, 65536},
     27u,
     4u,
     {project_shot_indices, 0},
     1u,
     4u,
     {project_shot_indices, 0},
     92u,
     2u,
     {1u, 3u, 2u, 0u},
     12727312u,
     {project_shot_game, 0},
     49,
     45,
     24,
     13},
    {{project_shot_world, 0},
     {project_shot_node, 0},
     {project_shot_angles, 0},
     {project_shot_palette, 0},
     {project_shot_rotated, 0},
     {project_shot_screen, 0},
     {32767, -5},
     73u,
     {2147483350, 1, -512},
     {16384, -16384, 0},
     345u,
     4,
     2,
     -1,
     {project_shot_points, 0},
     {project_shot_materials, 0},
     {-131074, 131072, -65536, 131072, 0, -65536, 131072, 65536, 65536, -131072, 0, 65536},
     27u,
     4u,
     {project_shot_indices, 0},
     1u,
     4u,
     {project_shot_indices, 0},
     92u,
     0u,
     {1u, 3u, 2u, 0u},
     12727312u,
     {project_shot_game, 0},
     94,
     24,
     37,
     12},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ProjectShotChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ProjectShotChange project_shot_changes[] = {
    {project_shot_game, 95261, 0x02}, {project_shot_game, 95265, 0x02},
    {project_shot_game, 95269, 0x02}, {project_shot_rotated, 0, 0xfe},
    {project_shot_rotated, 1, 0xff},  {project_shot_rotated, 2, 0xfd},
    {project_shot_rotated, 3, 0xff},  {project_shot_rotated, 6, 0x02},
    {project_shot_rotated, 10, 0xff}, {project_shot_rotated, 11, 0xff},
    {project_shot_rotated, 14, 0x02}, {project_shot_rotated, 22, 0xff},
    {project_shot_rotated, 23, 0xff}, {project_shot_rotated, 26, 0x02},
    {project_shot_rotated, 30, 0x01}, {project_shot_rotated, 34, 0x01},
    {project_shot_rotated, 38, 0xfe}, {project_shot_rotated, 39, 0xff},
    {project_shot_rotated, 46, 0x01}, {project_shot_screen, 4, 0x02},
    {project_shot_screen, 8, 0x05},   {project_shot_screen, 12, 0x03},
    {project_shot_screen, 16, 0x05},  {project_shot_screen, 24, 0x01},
    {project_shot_screen, 28, 0x01},  {project_shot_game, 95261, 0x02},
    {project_shot_game, 95265, 0x02}, {project_shot_game, 95269, 0x02},
    {project_shot_rotated, 2, 0x01},  {project_shot_rotated, 6, 0x02},
    {project_shot_rotated, 8, 0xfe},  {project_shot_rotated, 9, 0xff},
    {project_shot_rotated, 10, 0xfd}, {project_shot_rotated, 11, 0xff},
    {project_shot_rotated, 14, 0x01}, {project_shot_rotated, 22, 0x02},
    {project_shot_rotated, 26, 0xff}, {project_shot_rotated, 27, 0xff},
    {project_shot_rotated, 30, 0x01}, {project_shot_rotated, 34, 0x02},
    {project_shot_rotated, 38, 0xff}, {project_shot_rotated, 39, 0xff},
    {project_shot_rotated, 46, 0xfe}, {project_shot_rotated, 47, 0xff},
    {project_shot_screen, 0, 0x02},   {project_shot_screen, 4, 0x04},
    {project_shot_screen, 8, 0x02},   {project_shot_screen, 12, 0x01},
    {project_shot_screen, 28, 0x05},  {project_shot_game, 95261, 0x02},
    {project_shot_game, 95265, 0x02}, {project_shot_game, 95269, 0x02},
    {project_shot_rotated, 0, 0xe9},  {project_shot_rotated, 1, 0xd1},
    {project_shot_rotated, 2, 0xfd},  {project_shot_rotated, 3, 0xff},
    {project_shot_rotated, 4, 0x97},  {project_shot_rotated, 6, 0x02},
    {project_shot_rotated, 8, 0x07},  {project_shot_rotated, 9, 0x83},
    {project_shot_rotated, 10, 0xff}, {project_shot_rotated, 11, 0xff},
    {project_shot_rotated, 12, 0xd6}, {project_shot_rotated, 13, 0xc4},
    {project_shot_rotated, 14, 0x01}, {project_shot_rotated, 16, 0x4d},
    {project_shot_rotated, 17, 0x18}, {project_shot_rotated, 20, 0xad},
    {project_shot_rotated, 21, 0xa2}, {project_shot_rotated, 22, 0xfe},
    {project_shot_rotated, 23, 0xff}, {project_shot_rotated, 24, 0xa1},
    {project_shot_rotated, 25, 0x24}, {project_shot_rotated, 26, 0x02},
    {project_shot_rotated, 28, 0x41}, {project_shot_rotated, 29, 0xfe},
    {project_shot_rotated, 32, 0x11}, {project_shot_rotated, 33, 0xa6},
    {project_shot_rotated, 36, 0x2a}, {project_shot_rotated, 37, 0x3b},
    {project_shot_rotated, 38, 0xfe}, {project_shot_rotated, 39, 0xff},
    {project_shot_rotated, 40, 0xb3}, {project_shot_rotated, 41, 0xe7},
    {project_shot_rotated, 42, 0xff}, {project_shot_rotated, 43, 0xff},
    {project_shot_rotated, 44, 0x53}, {project_shot_rotated, 45, 0x5d},
    {project_shot_rotated, 46, 0x01}, {project_shot_screen, 4, 0x01},
    {project_shot_screen, 8, 0x04},   {project_shot_screen, 12, 0x02},
    {project_shot_screen, 16, 0x04},  {project_shot_screen, 24, 0x01},
    {project_shot_game, 95261, 0x02}, {project_shot_game, 95265, 0x02},
    {project_shot_game, 95269, 0x02}, {project_shot_rotated, 2, 0xff},
    {project_shot_rotated, 3, 0xff},  {project_shot_rotated, 4, 0xfe},
    {project_shot_rotated, 5, 0xff},  {project_shot_rotated, 6, 0xfd},
    {project_shot_rotated, 7, 0xff},  {project_shot_rotated, 10, 0x02},
    {project_shot_rotated, 14, 0xff}, {project_shot_rotated, 15, 0xff},
    {project_shot_rotated, 18, 0x02}, {project_shot_rotated, 26, 0x01},
    {project_shot_rotated, 30, 0x02}, {project_shot_rotated, 34, 0x01},
    {project_shot_rotated, 38, 0x01}, {project_shot_rotated, 42, 0xfe},
    {project_shot_rotated, 43, 0xff}, {project_shot_screen, 4, 0x02},
    {project_shot_screen, 12, 0x01},  {project_shot_screen, 16, 0x02},
    {project_shot_screen, 24, 0x02},  {project_shot_screen, 28, 0x03},
};

enum ProjectShotCalled : uint8_t {
    project_shot_calls_holder,
    project_shot_calls_enter,
    project_shot_calls_clear,
    project_shot_calls_current,
    project_shot_calls_textured,
    project_shot_calls_solid,
    project_shot_calls_mode,
    project_shot_calls_palette,
    project_shot_calls_texture,
    project_shot_calls_quad,
    project_shot_calls_leave
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ProjectShotCall {
    ProjectShotCalled called{};
    uint8_t argument_count{};
    ProjectShotRef arguments[9]{};
    ProjectShotRef result{};
};

inline constexpr ProjectShotCall project_shot_calls[] = {
    {project_shot_calls_holder, 0, {}, {project_shot_holder, 0}},
    {project_shot_calls_enter, 1, {{project_shot_holder, 0}}, {project_shot_device, 0}},
    {project_shot_calls_clear, 2, {{project_shot_game, 95260}, {-1, 9}}, {-1, 0}},
    {project_shot_calls_solid,
     8,
     {{project_shot_game, 95260}, {-2, 0}, {-1, 4}, {-1, 27}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {project_shot_calls_textured,
     9,
     {{project_shot_game, 95260},
      {-1, 92},
      {-2, 0},
      {-1, 0},
      {-1, 4},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {project_shot_calls_mode, 2, {{project_shot_device, 0}, {-1, 4}}, {-1, 0}},
    {project_shot_calls_mode, 2, {{project_shot_device, 0}, {-1, 8}}, {-1, 0}},
    {project_shot_calls_palette, 3, {{project_shot_device, 0}, {-1, 73}, {-1, 342}}, {-1, 0}},
    {project_shot_calls_texture, 2, {{project_shot_device, 0}, {-1, 73}}, {-1, 0}},
    {project_shot_calls_quad, 3, {{project_shot_device, 0}, {-1, 73}, {-2, 0}}, {-1, 0}},
    {project_shot_calls_holder, 0, {}, {project_shot_holder, 0}},
    {project_shot_calls_leave, 1, {{project_shot_holder, 0}}, {-1, 0}},
    {project_shot_calls_holder, 0, {}, {project_shot_holder, 0}},
    {project_shot_calls_enter, 1, {{project_shot_holder, 0}}, {project_shot_device, 0}},
    {project_shot_calls_clear, 2, {{project_shot_game, 95260}, {-1, 9}}, {-1, 0}},
    {project_shot_calls_current, 1, {{project_shot_materials, 48}}, {-1, 234}},
    {project_shot_calls_textured,
     9,
     {{project_shot_game, 95260},
      {-1, 234},
      {-2, 0},
      {-1, 0},
      {-1, 4},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {project_shot_calls_mode, 2, {{project_shot_device, 0}, {-1, 4}}, {-1, 0}},
    {project_shot_calls_mode, 2, {{project_shot_device, 0}, {-1, 8}}, {-1, 0}},
    {project_shot_calls_palette, 3, {{project_shot_device, 0}, {-1, 73}, {-1, 343}}, {-1, 0}},
    {project_shot_calls_texture, 2, {{project_shot_device, 0}, {-1, 73}}, {-1, 0}},
    {project_shot_calls_quad, 3, {{project_shot_device, 0}, {-1, 73}, {-2, 0}}, {-1, 0}},
    {project_shot_calls_holder, 0, {}, {project_shot_holder, 0}},
    {project_shot_calls_leave, 1, {{project_shot_holder, 0}}, {-1, 0}},
    {project_shot_calls_holder, 0, {}, {project_shot_holder, 0}},
    {project_shot_calls_enter, 1, {{project_shot_holder, 0}}, {project_shot_device, 0}},
    {project_shot_calls_clear, 2, {{project_shot_game, 95260}, {-1, 9}}, {-1, 0}},
    {project_shot_calls_solid,
     8,
     {{project_shot_game, 95260}, {-2, 0}, {-1, 4}, {-1, 27}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {project_shot_calls_current, 1, {{project_shot_materials, 48}}, {-1, 234}},
    {project_shot_calls_textured,
     9,
     {{project_shot_game, 95260},
      {-1, 234},
      {-2, 0},
      {-1, 0},
      {-1, 4},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {project_shot_calls_mode, 2, {{project_shot_device, 0}, {-1, 4}}, {-1, 0}},
    {project_shot_calls_mode, 2, {{project_shot_device, 0}, {-1, 8}}, {-1, 0}},
    {project_shot_calls_palette, 3, {{project_shot_device, 0}, {-1, 73}, {-1, 344}}, {-1, 0}},
    {project_shot_calls_texture, 2, {{project_shot_device, 0}, {-1, 73}}, {-1, 0}},
    {project_shot_calls_quad, 3, {{project_shot_device, 0}, {-1, 73}, {-2, 0}}, {-1, 0}},
    {project_shot_calls_holder, 0, {}, {project_shot_holder, 0}},
    {project_shot_calls_leave, 1, {{project_shot_holder, 0}}, {-1, 0}},
    {project_shot_calls_holder, 0, {}, {project_shot_holder, 0}},
    {project_shot_calls_enter, 1, {{project_shot_holder, 0}}, {project_shot_device, 0}},
    {project_shot_calls_clear, 2, {{project_shot_game, 95260}, {-1, 9}}, {-1, 0}},
    {project_shot_calls_solid,
     8,
     {{project_shot_game, 95260}, {-2, 0}, {-1, 4}, {-1, 27}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {project_shot_calls_textured,
     9,
     {{project_shot_game, 95260},
      {-1, 92},
      {-2, 0},
      {-1, 0},
      {-1, 4},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {project_shot_calls_mode, 2, {{project_shot_device, 0}, {-1, 4}}, {-1, 0}},
    {project_shot_calls_mode, 2, {{project_shot_device, 0}, {-1, 8}}, {-1, 0}},
    {project_shot_calls_palette, 3, {{project_shot_device, 0}, {-1, 73}, {-1, 345}}, {-1, 0}},
    {project_shot_calls_texture, 2, {{project_shot_device, 0}, {-1, 73}}, {-1, 0}},
    {project_shot_calls_quad, 3, {{project_shot_device, 0}, {-1, 73}, {-2, 0}}, {-1, 0}},
    {project_shot_calls_holder, 0, {}, {project_shot_holder, 0}},
    {project_shot_calls_leave, 1, {{project_shot_holder, 0}}, {-1, 0}},
};
// End of reference cases gtjyqswzyn.

/// Coordinates from the recorded vertex stream at the quad call.
constexpr std::array<float, 6> quads[] = {
    {18.0f, 23.0f, 23.0f, 26.0f, 0.01953125f, 0.01171875f},
    {-4.0f, 1.0f, -2.0f, 6.0f, 0.0078125f, 0.01953125f},
    {-8.0f, 0.0f, -4.0f, 2.0f, 0.015625f, 0.0078125f},
    {-1.0f, 2.0f, 1.0f, 5.0f, 0.0078125f, 0.01171875f},
};

struct Scene {
    const ProjectShotCase& row;
    size_t index{};
    uint32_t cursor{};
    KingdomsDrawHolder holder{};
    model::ShotPicture picture{};
    std::array<uint8_t, 48> rotated{};
    std::array<uint8_t, 32> projected{};
    std::array<uint8_t, 12> shape{};

    const ProjectShotCall& next(ProjectShotCalled kind) {
        OA_CHECK(cursor < row.call_count);
        const auto& call = project_shot_calls[row.first_call + cursor++];
        OA_CHECK(call.called == kind);
        return call;
    }

    static Scene& scene(void* context) { return *static_cast<Scene*>(context); }

    void check_points(std::span<const core::PicturePoint> points) {
        OA_CHECK(points.size() == std::size(row.indices_order));
        for (size_t i = 0; i < points.size(); ++i)
            OA_CHECK(!std::memcmp(&points[i], projected.data() + row.indices_order[i] * 8, 8));
    }

    model::ShotDisplay display() {
        model::ShotDisplay d{};
        d.context = this;
        d.draw.context = this;
        d.draw.holder = [](void* c) -> KingdomsDrawHolder& {
            auto& s = scene(c);
            OA_CHECK(s.next(project_shot_calls_holder).result.buffer == project_shot_holder);
            return s.holder;
        };
        d.draw.acquire = [](void* c, KingdomsDrawHolder& h) -> oa_ref32 {
            auto& s = scene(c);
            OA_CHECK(&s.holder == &h);
            return static_cast<oa_ref32>(s.next(project_shot_calls_enter).result.buffer);
        };
        d.clear = [](void* c, core::PictureSurface& target, uint8_t colour) {
            auto& s = scene(c);
            const auto& call = s.next(project_shot_calls_clear);
            OA_CHECK(&s.picture.surface == &target);
            OA_CHECK(target.width == 256 && target.height == 256 && target.pitch == 256);
            OA_CHECK(call.arguments[1].offset == colour);
        };
        d.current = [](void* c, const KingdomsFeatureCursor& cursor) {
            auto& s = scene(c);
            OA_CHECK(cursor.frame == s.row.materials_image);
            return static_cast<oa_ref32>(s.next(project_shot_calls_current).result.offset);
        };
        d.solid = [](void* c,
                     const core::PictureSurface& target,
                     std::span<const core::PicturePoint> points,
                     uint8_t colour) {
            auto& s = scene(c);
            const auto& call = s.next(project_shot_calls_solid);
            OA_CHECK(&target == &s.picture.surface);
            OA_CHECK(
                call.arguments[2].offset == int64_t(points.size()) &&
                call.arguments[3].offset == colour
            );
            s.check_points(points);
        };
        d.textured = [](void* c,
                        const core::PictureSurface& target,
                        std::span<const core::PicturePoint> points,
                        oa_ref32 image) {
            auto& s = scene(c);
            const auto& call = s.next(project_shot_calls_textured);
            OA_CHECK(&target == &s.picture.surface);
            OA_CHECK(
                call.arguments[4].offset == int64_t(points.size()) &&
                call.arguments[1].offset == image
            );
            s.check_points(points);
        };
        d.draw.set_state = [](void* c, oa_ref32 backend, int state) {
            const auto& call = scene(c).next(project_shot_calls_mode);
            OA_CHECK(backend == project_shot_device && call.arguments[1].offset == state);
        };
        d.palette = [](void* c, oa_ref32 texture, oa_ref32 palette) {
            const auto& call = scene(c).next(project_shot_calls_palette);
            OA_CHECK(call.arguments[1].offset == texture && call.arguments[2].offset == palette);
        };
        d.changed = [](void* c, oa_ref32 texture) {
            OA_CHECK(scene(c).next(project_shot_calls_texture).arguments[1].offset == texture);
        };
        d.draw.blit_sprite =
            [](void* c, oa_ref32 backend, oa_ref32 texture, const core::HandlerQuad& quad) {
                auto& s = scene(c);
                OA_CHECK(backend == project_shot_device);
                OA_CHECK(s.next(project_shot_calls_quad).arguments[1].offset == texture);
                const auto& q = quads[s.index];
                OA_CHECK(quad[0].x == q[0] && quad[0].y == q[1]);
                OA_CHECK(quad[2].x == q[2] && quad[2].y == q[3]);
                OA_CHECK(quad[2].u == q[4] && quad[2].v == q[5]);
                for (const auto& vertex : quad)
                    OA_CHECK(vertex.colour == 0xffffffffu && vertex.rhw == 1 && vertex.z == 0);
            };
        d.draw.leave = [](void* c, KingdomsDrawHolder& h) {
            auto& s = scene(c);
            OA_CHECK(&s.holder == &h);
            OA_CHECK(s.next(project_shot_calls_leave).arguments[0].buffer == project_shot_holder);
        };
        return d;
    }

    void run() {
        for (size_t i = 0; i < row.change_count; ++i) {
            const auto& change = project_shot_changes[row.first_change + i];
            if (change.buffer == project_shot_rotated)
                rotated.at(change.offset) = change.value;
            else if (change.buffer == project_shot_screen)
                projected.at(change.offset) = change.value;
            else {
                OA_CHECK(change.buffer == project_shot_game);
                shape.at(change.offset - 95260) = change.value;
            }
        }
        auto game = std::make_unique<KingdomsGame>();
        game->view_x = row.game_camera[0];
        game->view_y = row.game_camera[1];
        model::LoadedGeometry geometry{};
        geometry.root = 4;
        auto add = [&](const auto& data) {
            const auto offset = geometry.bytes.size();
            geometry.bytes.resize(offset + sizeof(data));
            std::memcpy(geometry.bytes.data() + offset, &data, sizeof(data));
            return static_cast<oa_ref32>(geometry.root + offset);
        };
        KingdomsModelNode node{};
        add(node);
        node.vertex_count = row.node_count;
        node.face_count = row.node_faces;
        node.selection_face = row.node_selection;
        node.vertices = add(row.points_xyz);
        KingdomsModelFace faces[2]{};
        faces[0].vertex_indices = faces[1].vertex_indices = add(row.indices_order);
        faces[0].index_count = row.materials_size;
        faces[0].flags = row.materials_flags;
        faces[0].colour_index = row.materials_colour;
        faces[1].index_count = row.materials_next;
        faces[1].texture.source.name_or_picture = row.materials_image;
        faces[1].flags = row.materials_kind;
        node.faces = add(faces);
        std::memcpy(geometry.bytes.data(), &node, sizeof(node));
        picture.texture = row.game_surface;
        const auto& pos = row.world_pos;
        const auto& turn = row.angles_turn;
        model::render_project_shot(
            *game,
            {pos[0], pos[1], pos[2]},
            geometry,
            {turn[0], turn[1], turn[2]},
            row.palette_colour,
            picture,
            display()
        );
        OA_CHECK(cursor == row.call_count);
        OA_CHECK(!std::memcmp(&picture.surface, shape.data(), shape.size()));
        OA_CHECK(!std::memcmp(picture.rotated.data(), rotated.data(), rotated.size()));
        OA_CHECK(!std::memcmp(picture.projected.data(), projected.data(), projected.size()));
    }
};
} // namespace

int main() {
    for (size_t i = 0; i < std::size(project_shot_cases); ++i)
        Scene{project_shot_cases[i], i}.run();
    return oa::test::check_exit_status();
}
