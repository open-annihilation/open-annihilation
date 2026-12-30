// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/shot.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstring>
#include <memory>

namespace {
using namespace oa::kingdoms;
namespace model = present::model;
namespace core = present::core;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/model/tests/cases/shot_test.txt"
};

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

struct ProjectShotCase {
    oa::test::Ref arg_world{};
    oa::test::Ref arg_node{};
    oa::test::Ref arg_angles{};
    oa::test::Ref arg_palette{};
    oa::test::Ref game_rotated{};
    oa::test::Ref game_screen{};
    int32_t game_camera[2]{};
    uint32_t game_surface{};
    int32_t world_pos[3]{};
    int16_t angles_turn[3]{};
    uint32_t palette_colour{};
    int32_t node_count{};
    int32_t node_faces{};
    int32_t node_selection{};
    oa::test::Ref node_points{};
    oa::test::Ref node_materials{};
    int32_t points_xyz[12]{};
    uint32_t materials_colour{};
    uint32_t materials_size{};
    oa::test::Ref materials_order{};
    uint32_t materials_flags{};
    uint32_t materials_next{};
    oa::test::Ref materials_indices{};
    uint32_t materials_image{};
    uint32_t materials_kind{};
    uint16_t indices_order[4]{};
    uint32_t device_table{};
    oa::test::Ref active{};
    /// Index into project_shot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into project_shot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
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

using ProjectShotCall = oa::test::Call<ProjectShotCalled, 9>;

inline const auto& project_shot_cases = reference_file.cases<ProjectShotCase, 4>("project_shot");
inline const auto& project_shot_changes = reference_file.changes<118>("project_shot");
inline const auto& project_shot_calls =
    reference_file.calls<ProjectShotCalled, 9, 49>("project_shot");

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
