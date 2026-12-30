// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/mesh.hpp"
#include "oa/formats/objects3d.hpp"
#include "oa/kingdoms/present/scene/frame.hpp"
#include "oa/kingdoms/present/scene/render_profile.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/scene_card.hpp"

#include <array>
#include <bit>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present;
using namespace oa::kingdoms::present::model;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/present/model/tests/cases/mesh_test.txt"};

enum CompositeMeshBuffer : int8_t { composite_mesh_model, composite_mesh_node, composite_mesh_face, composite_mesh_indices, composite_mesh_points, composite_mesh_unit, composite_mesh_kind, composite_mesh_game, composite_mesh_settings, composite_mesh_options, composite_mesh_picture, composite_mesh_colour, composite_mesh_depth, composite_mesh_source, composite_mesh_samples, composite_mesh_display, composite_mesh_lut, composite_mesh_cache, composite_mesh_doubled, composite_mesh_combined, composite_mesh_heights, composite_mesh_blend };

struct CompositeMeshCase {
    const char* name{};
    oa::test::Ref cache_ref{};
    oa::test::Ref picture_ref{};
    oa::test::Ref model_ref{};
    uint32_t seat{};
    uint32_t lighting{};
    uint32_t layer{};
    int32_t model_pieces{};
    oa::test::Ref model_unit_link{};
    uint8_t model_body_scale{};
    uint8_t model_shadow_scale{};
    oa::test::Ref model_node_link{};
    oa::test::Ref model_private_points{};
    uint16_t model_flags{};
    int32_t node_vertices{};
    int32_t node_faces{};
    int32_t node_selection{};
    oa::test::Ref node_face_link{};
    int32_t face_colour{};
    int32_t face_corners{};
    oa::test::Ref face_indices{};
    oa::test::Ref face_texture{};
    uint32_t face_flags{};
    uint16_t indices_order[4]{};
    int32_t points_xyz[12]{};
    oa::test::Ref unit_kind{};
    uint32_t unit_flags{};
    uint32_t kind_flags{};
    oa::test::Ref settings_options{};
    uint8_t options_antialias{};
    uint16_t picture_dimensions[2]{};
    int16_t picture_origin[2]{};
    uint8_t picture_key{};
    oa::test::Ref picture_data{};
    oa::test::Ref picture_aux{};
    uint16_t source_width{};
    uint16_t source_height{};
    oa::test::Ref source_data{};
    uint8_t samples_texels[16]{};
    oa::test::Ref display_lookup{};
    uint32_t display_key{};
    oa::test::Ref display_alpha{};
    uint8_t lut_flat{};
    uint8_t lut_bright{};
    uint8_t lut_dark{};
    oa::test::Ref cache_image{};
    oa::test::Ref doubled_data{};
    oa::test::Ref doubled_aux{};
    oa::test::Ref active{};
    oa::test::Ref world{};
    oa::test::Ref environment{};
    int32_t sun_x{};
    int32_t sun_y{};
    int32_t sun_z{};
    int32_t ambient{};
    int32_t diffuse{};
    bool sun_x_written{};
    int32_t sun_x_after{};
    bool sun_y_written{};
    int32_t sun_y_after{};
    bool sun_z_written{};
    int32_t sun_z_after{};
    bool ambient_written{};
    int32_t ambient_after{};
    bool diffuse_written{};
    int32_t diffuse_after{};
    /// Index into composite_mesh_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& composite_mesh_cases = reference_file.cases<CompositeMeshCase, 11>("composite_mesh");
inline const auto& composite_mesh_changes = reference_file.changes<728>("composite_mesh");


enum BodyMeshBuffer : int8_t { body_mesh_model, body_mesh_node, body_mesh_face, body_mesh_indices, body_mesh_points, body_mesh_unit, body_mesh_kind, body_mesh_game, body_mesh_settings, body_mesh_options, body_mesh_picture, body_mesh_colour, body_mesh_depth, body_mesh_source, body_mesh_samples, body_mesh_display, body_mesh_lut };

struct BodyMeshCase {
    const char* name{};
    oa::test::Ref picture_ref{};
    oa::test::Ref model_ref{};
    uint32_t seat{};
    uint32_t lighting{};
    uint32_t layer{};
    int32_t model_pieces{};
    oa::test::Ref model_unit_link{};
    uint8_t model_body_scale{};
    uint8_t model_shadow_scale{};
    oa::test::Ref model_node_link{};
    oa::test::Ref model_private_points{};
    uint16_t model_flags{};
    int32_t node_vertices{};
    int32_t node_faces{};
    int32_t node_selection{};
    oa::test::Ref node_face_link{};
    int32_t face_colour{};
    int32_t face_corners{};
    oa::test::Ref face_indices{};
    oa::test::Ref face_texture{};
    uint32_t face_flags{};
    uint16_t indices_order[4]{};
    int32_t points_xyz[12]{};
    oa::test::Ref unit_kind{};
    uint32_t unit_flags{};
    uint32_t kind_flags{};
    oa::test::Ref settings_options{};
    uint16_t picture_dimensions[2]{};
    int16_t picture_origin[2]{};
    uint8_t picture_key{};
    oa::test::Ref picture_data{};
    oa::test::Ref picture_aux{};
    uint16_t source_width{};
    uint16_t source_height{};
    oa::test::Ref source_data{};
    uint8_t samples_texels[16]{};
    oa::test::Ref display_lookup{};
    uint32_t display_key{};
    uint8_t lut_flat{};
    uint8_t lut_bright{};
    uint8_t lut_dark{};
    oa::test::Ref active{};
    oa::test::Ref world{};
    oa::test::Ref environment{};
    int32_t sun_x{};
    int32_t sun_y{};
    int32_t sun_z{};
    int32_t ambient{};
    int32_t diffuse{};
    bool sun_x_written{};
    int32_t sun_x_after{};
    bool sun_y_written{};
    int32_t sun_y_after{};
    bool sun_z_written{};
    int32_t sun_z_after{};
    bool ambient_written{};
    int32_t ambient_after{};
    bool diffuse_written{};
    int32_t diffuse_after{};
    /// Index into body_mesh_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& body_mesh_cases = reference_file.cases<BodyMeshCase, 14>("body_mesh");
inline const auto& body_mesh_changes = reference_file.changes<402>("body_mesh");

enum ShadowMeshBuffer : int8_t { shadow_mesh_model, shadow_mesh_node, shadow_mesh_face, shadow_mesh_indices, shadow_mesh_points, shadow_mesh_unit, shadow_mesh_kind, shadow_mesh_game, shadow_mesh_settings, shadow_mesh_options, shadow_mesh_picture, shadow_mesh_colour, shadow_mesh_depth, shadow_mesh_source, shadow_mesh_samples, shadow_mesh_display, shadow_mesh_lut };

struct ShadowMeshCase {
    const char* name{};
    oa::test::Ref picture_ref{};
    oa::test::Ref model_ref{};
    int32_t model_pieces{};
    oa::test::Ref model_unit_link{};
    uint8_t model_body_scale{};
    uint8_t model_shadow_scale{};
    oa::test::Ref model_node_link{};
    oa::test::Ref model_private_points{};
    uint16_t model_flags{};
    int32_t node_vertices{};
    int32_t node_faces{};
    int32_t node_selection{};
    oa::test::Ref node_face_link{};
    int32_t face_colour{};
    int32_t face_corners{};
    oa::test::Ref face_indices{};
    oa::test::Ref face_texture{};
    uint32_t face_flags{};
    uint16_t indices_order[4]{};
    int32_t points_xyz[12]{};
    oa::test::Ref unit_kind{};
    uint32_t unit_flags{};
    uint32_t kind_flags{};
    oa::test::Ref settings_options{};
    uint16_t picture_dimensions[2]{};
    int16_t picture_origin[2]{};
    uint8_t picture_key{};
    oa::test::Ref picture_data{};
    oa::test::Ref picture_aux{};
    uint16_t source_width{};
    uint16_t source_height{};
    oa::test::Ref source_data{};
    uint8_t samples_texels[16]{};
    oa::test::Ref display_lookup{};
    uint32_t display_key{};
    uint8_t lut_flat{};
    uint8_t lut_bright{};
    uint8_t lut_dark{};
    oa::test::Ref active{};
    oa::test::Ref world{};
    oa::test::Ref environment{};
    int32_t sun_x{};
    int32_t sun_y{};
    int32_t sun_z{};
    int32_t ambient{};
    int32_t diffuse{};
    bool sun_x_written{};
    int32_t sun_x_after{};
    bool sun_y_written{};
    int32_t sun_y_after{};
    bool sun_z_written{};
    int32_t sun_z_after{};
    bool ambient_written{};
    int32_t ambient_after{};
    bool diffuse_written{};
    int32_t diffuse_after{};
    /// Index into shadow_mesh_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& shadow_mesh_cases = reference_file.cases<ShadowMeshCase, 14>("shadow_mesh");
inline const auto& shadow_mesh_changes = reference_file.changes<151>("shadow_mesh");

// clang-format on

/// Owns the picture planes for a single draw.
struct Planes {
    std::array<uint8_t, 100> colour{}, depth{};
    std::array<uint8_t, 16> samples{};
    core::Picture source{}, doubled{};
    std::array<uint8_t, 512> workspace{};

    /// Name the two fixed planes of the doubled picture.
    static oa_ref32 refer(void* ptr, const void* address) {
        const auto& p = *static_cast<Planes*>(ptr);
        if (address == p.workspace.data())
            return 4;
        OA_CHECK(address == p.workspace.data() + 256);
        return 5;
    }

    /// Resolves the output, depth and texture links.
    static uint8_t* resolve(void* ptr, oa_ref32 slot) {
        auto& p = *static_cast<Planes*>(ptr);
        if (slot == 4 || slot == 5)
            return p.workspace.data() + (slot - 4) * 256;
        OA_CHECK(slot >= 1 && slot <= 3);
        return slot == 1 ? p.colour.data() : slot == 2 ? p.depth.data() : p.samples.data();
    }

    /// Returns the only bound texture.
    static core::Picture texture(void* ptr, oa_ref32 link, uint16_t frame) {
        OA_CHECK(link == 1 && frame == 0);
        return static_cast<Planes*>(ptr)->source;
    }
};

/// Gives a palette whose red names the index, so a shown colour tells which one it was.
struct NamedColours {
    std::array<uint8_t, 1024> palette{};
    oa::present::ColourTables tables{};
    oa::present::GameRenderProfile rules{};

    /// @param shades the shade rows of a lit model
    /// @param policy its light and the texture key
    NamedColours(std::span<const uint8_t> shades, const oa::present::ModelPolicy& policy) {
        for (size_t i = 0; i < 256; ++i)
            palette[i * 4] = static_cast<uint8_t>(i);
        tables.palette = palette;
        tables.shade = shades;
        rules.context = this;
        rules.colours = [](void* context, oa::present::PictureUse use, uint8_t) {
            OA_CHECK(use == oa::present::PictureUse::unit);
            return static_cast<NamedColours*>(context)->tables;
        };
        rules.model = policy;
    }

    NamedColours(const NamedColours&) = delete;
    NamedColours& operator=(const NamedColours&) = delete;
    ~NamedColours() = default;
};

/// A map pixel in a posed point's units.
constexpr int32_t map_pixel = 65536;

/// A card for models drawn in the colours of NamedColours.
struct ModelCard : oa::test::SceneCard {
    static constexpr int32_t side = 64;
    /// The pixel a model stands on, across and down.
    static constexpr int32_t stand = side / 2;
    /// A colour none of the palette's.
    static constexpr oa::test::CardColour ground{0, 0, 255};

    ModelCard() : SceneCard(side, side) {}

    /// Draws a recorded model.
    void draw(scene::KingdomsFrame& frame, const oa::present::GameRenderProfile& rules) {
        fit(frame);
        // The models stand clear of the water.
        constexpr int32_t dry = -100;
        frame.view.sea_level = dry;
        auto read = inputs(frame, rules);
        read.sprites.view.keeps_fractions = true;
        SceneCard::draw(read, ground);
    }

    /// Returns the index a pixel shows, counted from where the model stands;
    /// none where nothing was drawn.
    [[nodiscard]] std::optional<uint8_t> index_at(int32_t x, int32_t y) const {
        const auto shown = at(stand + x, stand + y);
        if (shown == ground)
            return std::nullopt;
        OA_CHECK(shown[1] == 0 && shown[2] == 0);
        return shown[0];
    }
};

/// The card draws a recorded model of one face as the game does: the pixels
/// of the case's picture, each in its colour.
void check_card(const BodyMeshCase& c, const ModelMesh& model) {
    namespace objects3d = oa::formats::objects3d;
    // The decoded model the packed one stands for: only the counts and the
    // corners' numbers are read from it.
    objects3d::Model decoded;
    auto& object = decoded.objects.emplace_back();
    object.vertices.resize(static_cast<size_t>(c.node_vertices));
    auto& face = object.primitives.emplace_back();
    face.vertex_indices.assign(c.indices_order, c.indices_order + c.face_corners);
    face.texture_name = "texture";
    oa::formats::gaf::Sequence film{};
    auto& cel = film.frames.emplace_back();
    cel.width = c.source_width;
    cel.height = c.source_height;
    cel.pixels.assign(c.samples_texels, c.samples_texels + c.source_width * c.source_height);
    ModelCache cache;
    cache.textures.push_back(&film);
    auto& tree = cache.models.emplace(model.geometry.root, model.geometry).first->second;
    tree.source = {std::make_shared<const objects3d::Model>(decoded), {{0}}};
    prepare_mesh_model(cache, tree.root);

    scene::KingdomsFrame frame;
    pose_mesh(model.state, tree, frame.mesh_pieces, frame.points.emplace_back());
    scene::MeshRequest request{};
    request.model = &tree.mesh.model;
    request.lit = c.lighting != 0;
    request.shows_cached = c.layer != 0;
    request.shows_moving = c.layer == 0;
    request.position = {ModelCard::stand * map_pixel, 0, ModelCard::stand * map_pixel};
    OA_CHECK(scene::record_mesh(frame, request, 0) == 0);
    OA_CHECK(frame.mesh_pieces.size() == 1);
    OA_CHECK(frame.mesh_pieces.front().points.size() == 4);
    const auto points = frame.mesh_pieces.front().points;
    for (size_t i = 0; i < points.size(); ++i) {
        const auto* xyz = c.points_xyz + 3 * i;
        OA_CHECK(points[i].x == xyz[0] && points[i].y == xyz[1] && points[i].z == xyz[2]);
    }

    const NamedColours colours(model.shades, [&] {
        auto policy = model.policy;
        policy.texture_key = model.key;
        return policy;
    }());
    ModelCard card;
    card.draw(frame, colours.rules);

    const int32_t width = c.picture_dimensions[0];
    const int32_t height = c.picture_dimensions[1];
    std::vector<std::optional<uint8_t>> wanted(static_cast<size_t>(width) * height);
    std::optional<uint8_t> last;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = body_mesh_changes[c.first_change + i];
        if (change.buffer == body_mesh_colour)
            wanted.at(change.offset) = last = change.value;
    }
    if (c.model_body_scale > 1) {
        // The game draws this model's picture smaller and enlarges it. The
        // card draws it at the frame's size, in the same one colour.
        int drawn = 0;
        for (int32_t y = 0; y < height; ++y)
            for (int32_t x = 0; x < width; ++x)
                if (const auto shown = card.index_at(x - width / 2, y - height / 2)) {
                    ++drawn;
                    OA_CHECK(shown == last);
                }
        OA_CHECK(drawn > 0);
        return;
    }
    for (int32_t y = 0; y < height; ++y)
        for (int32_t x = 0; x < width; ++x)
            OA_CHECK(
                card.index_at(x - c.picture_origin[0], y - c.picture_origin[1]) ==
                wanted[static_cast<size_t>(y) * width + x]
            );
}

/// A running texture stands still on a kept piece and runs on a moving one,
/// a team's shows the team, and stone or ice covers all of them.
void check_shown_pictures() {
    namespace shared = oa::present::scene;
    // Square faces beside each other, one for each kind of picture.
    constexpr int32_t square = 8;
    constexpr int faces_shown = 4;
    const auto decoded = std::make_shared<oa::formats::objects3d::Model>();
    auto& object = decoded->objects.emplace_back();
    std::vector<shared::FixedPoint> posed;
    for (int i = 0; i < faces_shown; ++i) {
        auto& face = object.primitives.emplace_back();
        face.texture_name = "face" + std::to_string(i);
        constexpr int32_t corners[][2]{{0, 0}, {square, 0}, {square, square}, {0, square}};
        for (const auto& [x, y] : corners) {
            face.vertex_indices.push_back(static_cast<uint16_t>(posed.size()));
            posed.push_back({(i * square + x) * map_pixel, 0, -y * map_pixel});
            object.vertices.push_back({-posed.back().x, 0, -posed.back().z});
        }
    }
    constexpr uint8_t samples[]{20, 21, 22, 23};
    shared::FacePicture pictures[4]{};
    for (size_t i = 0; i < std::size(pictures); ++i)
        pictures[i] = {&samples[i], 1, 1};
    const oa::formats::gaf::Sequence film{};
    const oa::sim::sprite_animation::Cursor cursor{1, 0, 0, &film};
    const shared::MeshFace faces[]{
        {0, shared::face_animated, 0, nullptr, std::span(pictures).first(3), &cursor},
        {1, shared::face_animated | shared::face_team, 0, nullptr, std::span(pictures).first(3)},
        {2, shared::face_colored, 30},
        // One picture is every team's, though the face is marked as a team's.
        {3, shared::face_team, 0, &pictures[0]}
    };
    const shared::MeshObject objects[]{{faces, false}};
    const shared::MeshModel model{decoded.get(), decoded, objects};
    const std::array<uint8_t, 8192> shades{};
    const NamedColours colours(shades, scene::model_policy({}));
    ModelCard card;
    const auto shown = [&](bool cached, const shared::FacePicture* cover) {
        scene::KingdomsFrame frame;
        const auto& points = frame.points.emplace_back(posed);
        frame.mesh_pieces.push_back(
            {0,
             static_cast<uint8_t>(shared::piece_visible | (cached ? shared::piece_cached : 0)),
             points}
        );
        scene::MeshRequest request{};
        request.model = &model;
        request.team = 2;
        request.cover = cover;
        request.position = {ModelCard::stand * map_pixel, 0, ModelCard::stand * map_pixel};
        scene::record_mesh(frame, request, 0);
        card.draw(frame, colours.rules);
        std::vector<int> indices;
        for (int i = 0; i < faces_shown; ++i)
            indices.push_back(card.index_at(i * square + square / 2, square / 2).value_or(0));
        return indices;
    };
    OA_CHECK((shown(true, nullptr) == std::vector<int>{20, 22, 30, 20}));
    OA_CHECK((shown(false, nullptr) == std::vector<int>{21, 22, 30, 20}));
    OA_CHECK((shown(true, &pictures[3]) == std::vector<int>{23, 23, 23, 23}));
    OA_CHECK((shown(false, &pictures[3]) == std::vector<int>{23, 23, 23, 23}));
}

/// Checks the complete picture and depth planes, including all untouched pixels.
template <class Case, class Change>
void check_mesh(const Case& c, const Change* changes, int colour, int depth) {
    ModelState state{};
    state.object.piece_count = c.model_pieces;
    state.object.first_surface.detail_divisor = c.model_body_scale;
    state.object.shadow.detail_divisor = c.model_shadow_scale;
    const auto loaded = std::make_unique<LoadedGeometry>();
    auto& tree = *loaded;
    tree.root = 4;
    KingdomsModelNode node{};
    node.vertex_count = c.node_vertices;
    node.face_count = c.node_faces;
    node.selection_face = c.node_selection;
    node.faces = tree.root + sizeof(node);
    KingdomsModelFace face{};
    face.colour_index = c.face_colour;
    face.index_count = c.face_corners;
    face.vertex_indices = node.faces + sizeof(face);
    face.texture.source.name_or_picture = 1;
    face.flags = c.face_flags;
    tree.bytes.resize(sizeof(node) + sizeof(face) + sizeof(c.indices_order));
    auto* bytes = tree.bytes.data();
    std::memcpy(bytes, &node, sizeof(node));
    std::memcpy(bytes + sizeof(node), &face, sizeof(face));
    std::memcpy(bytes + sizeof(node) + sizeof(face), c.indices_order, sizeof(c.indices_order));
    auto& piece = state.pieces.emplace_back();
    piece.model = tree.root;
    piece.flags = c.model_flags;
    piece.vertices = 1;
    state.points[1] = std::make_unique<KingdomsPoint[]>(4);
    std::memcpy(state.points[1].get(), c.points_xyz, sizeof(c.points_xyz));
    Planes planes{};
    planes.colour.fill(9);
    std::memcpy(planes.samples.data(), c.samples_texels, sizeof(c.samples_texels));
    planes.source.width = c.source_width;
    planes.source.height = c.source_height;
    planes.source.data = 3;
    core::Picture target{
        c.picture_dimensions[0],
        c.picture_dimensions[1],
        c.picture_origin[0],
        c.picture_origin[1],
        c.picture_key
    };
    target.data = 1;
    target.aux = 2;
    core::PictureAccess access{&planes, Planes::resolve, Planes::refer};
    std::array<uint8_t, 8192> shades{};
    shades.fill(0x67);
    shades[3911] = c.lut_flat;
    shades[5191] = c.lut_bright;
    shades[839] = c.lut_dark;
    scene::ModelLight light{
        {std::bit_cast<float>(c.sun_x),
         std::bit_cast<float>(c.sun_y),
         std::bit_cast<float>(c.sun_z)},
        c.ambient,
        c.diffuse
    };
    ModelMesh model{
        ModelView{state},
        tree,
        access,
        c.kind_flags,
        0,
        static_cast<uint8_t>(c.display_key),
        scene::model_policy(light),
        shades,
        &planes,
        Planes::texture
    };
    std::array<uint8_t, 65536> alpha{};
    if constexpr (std::is_same_v<Case, CompositeMeshCase>) {
        alpha.fill(31);
        planes.doubled.data = 1;
        planes.doubled.aux = 257;
        std::fill_n(planes.workspace.data(), 256, 9);
        model.double_size = c.options_antialias && (c.unit_flags & OA_KINGDOMS_UNIT_STRUCTURE);
        model.composite = &planes.doubled;
        model.workspace = planes.workspace;
        model.alpha = alpha;
    }
    auto wanted = planes;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto change = changes[c.first_change + i];
        if constexpr (std::is_same_v<Case, CompositeMeshCase>) {
            if (change.buffer == composite_mesh_doubled) {
                OA_CHECK(change.offset < sizeof(wanted.doubled));
                reinterpret_cast<uint8_t*>(&wanted.doubled)[change.offset] = change.value;
                continue;
            }
            if (change.buffer == composite_mesh_combined ||
                change.buffer == composite_mesh_heights) {
                const auto start = change.buffer == composite_mesh_combined ? 0 : 256;
                wanted.workspace.at(start + change.offset) = change.value;
                continue;
            }
        }
        OA_CHECK(change.buffer == colour || change.buffer == depth);
        (change.buffer == colour ? wanted.colour : wanted.depth).at(change.offset) = change.value;
    }
    if constexpr (!std::is_same_v<Case, ShadowMeshCase>) {
        if constexpr (std::is_same_v<Case, BodyMeshCase>)
            check_card(c, model);
        ui_hud_build_overlay_mesh(target, model, c.lighting != 0, c.layer != 0);
    } else
        ui_hud_project_overlay_point(target, model);
    OA_CHECK(std::memcmp(&planes.doubled, &wanted.doubled, sizeof(planes.doubled)) == 0);
    OA_CHECK(planes.workspace == wanted.workspace);
    OA_CHECK(planes.colour == wanted.colour);
    OA_CHECK(planes.depth == wanted.depth);
}

// clang-format off
enum ReduceDepthBuffer : int8_t { reduce_depth_source, reduce_depth_target, reduce_depth_inplane, reduce_depth_outplane };

struct ReduceDepthCase {
    const char* name{};
    oa::test::Ref source_ref{};
    oa::test::Ref target_ref{};
    uint16_t source_width{};
    uint16_t source_height{};
    uint8_t source_key{};
    oa::test::Ref source_data{};
    oa::test::Ref source_aux{};
    uint16_t target_width{};
    uint16_t target_height{};
    uint8_t target_key{};
    oa::test::Ref target_data{};
    oa::test::Ref target_aux{};
    uint8_t inplane_data[32]{};
    uint8_t outplane_data[8]{};
    /// Index into reduce_depth_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& reduce_depth_cases = reference_file.cases<ReduceDepthCase, 17>("reduce_depth");
inline const auto& reduce_depth_changes = reference_file.changes<128>("reduce_depth");

// clang-format on

/// Checks the chosen sample and stride of each reduced depth row.
void check_sparse_depth() {
    for (auto c : reduce_depth_cases) {
        const core::PictureAccess pixels{&c, [](void* ptr, core::PictureReference ref) {
                                             auto& test = *static_cast<ReduceDepthCase*>(ptr);
                                             return ref == reduce_depth_inplane
                                                        ? test.inplane_data
                                                        : test.outplane_data;
                                         }};
        core::Picture source{c.source_width, c.source_height};
        core::Picture target{c.target_width, c.target_height};
        source.aux = reduce_depth_inplane;
        target.aux = c.target_aux.buffer == reduce_depth_outplane ? reduce_depth_outplane : 0;
        auto expected = std::to_array(c.outplane_data);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto change = reduce_depth_changes[c.first_change + i];
            OA_CHECK(change.buffer == reduce_depth_outplane);
            expected.at(change.offset) = change.value;
        }
        render_copy_sparse_depth(source, target, pixels);
        OA_CHECK(std::to_array(c.outplane_data) == expected);
    }
}

} // namespace

int main() {
    check_sparse_depth();
    check_shown_pictures();
    for (const auto& c : composite_mesh_cases)
        check_mesh(c, composite_mesh_changes, composite_mesh_colour, composite_mesh_depth);
    for (const auto& c : body_mesh_cases)
        check_mesh(c, body_mesh_changes, body_mesh_colour, body_mesh_depth);
    for (const auto& c : shadow_mesh_cases)
        check_mesh(c, shadow_mesh_changes, shadow_mesh_colour, shadow_mesh_depth);
    return oa::test::check_exit_status();
}
