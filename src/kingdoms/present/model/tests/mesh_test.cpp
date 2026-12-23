// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/mesh.hpp"
#include "oa/formats/objects3d.hpp"
#include "oa/kingdoms/present/scene/frame.hpp"
#include "oa/kingdoms/present/scene/render_profile.hpp"
#include "oa/test/check.hpp"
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
// Reference cases, generated: set kjjvqkkpjt, 11 cases. Do not edit by hand.
enum CompositeMeshBuffer : int8_t { composite_mesh_model, composite_mesh_node, composite_mesh_face, composite_mesh_indices, composite_mesh_points, composite_mesh_unit, composite_mesh_kind, composite_mesh_game, composite_mesh_settings, composite_mesh_options, composite_mesh_picture, composite_mesh_colour, composite_mesh_depth, composite_mesh_source, composite_mesh_samples, composite_mesh_display, composite_mesh_lut, composite_mesh_cache, composite_mesh_doubled, composite_mesh_combined, composite_mesh_heights, composite_mesh_blend };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CompositeMeshRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CompositeMeshCase {
    const char* name{};
    CompositeMeshRef cache_ref{};
    CompositeMeshRef picture_ref{};
    CompositeMeshRef model_ref{};
    uint32_t seat{};
    uint32_t lighting{};
    uint32_t layer{};
    int32_t model_pieces{};
    CompositeMeshRef model_unit_link{};
    uint8_t model_body_scale{};
    uint8_t model_shadow_scale{};
    CompositeMeshRef model_node_link{};
    CompositeMeshRef model_private_points{};
    uint16_t model_flags{};
    int32_t node_vertices{};
    int32_t node_faces{};
    int32_t node_selection{};
    CompositeMeshRef node_face_link{};
    int32_t face_colour{};
    int32_t face_corners{};
    CompositeMeshRef face_indices{};
    CompositeMeshRef face_texture{};
    uint32_t face_flags{};
    uint16_t indices_order[4]{};
    int32_t points_xyz[12]{};
    CompositeMeshRef unit_kind{};
    uint32_t unit_flags{};
    uint32_t kind_flags{};
    CompositeMeshRef settings_options{};
    uint8_t options_antialias{};
    uint16_t picture_dimensions[2]{};
    int16_t picture_origin[2]{};
    uint8_t picture_key{};
    CompositeMeshRef picture_data{};
    CompositeMeshRef picture_aux{};
    uint16_t source_width{};
    uint16_t source_height{};
    CompositeMeshRef source_data{};
    uint8_t samples_texels[16]{};
    CompositeMeshRef display_lookup{};
    uint32_t display_key{};
    CompositeMeshRef display_alpha{};
    uint8_t lut_flat{};
    uint8_t lut_bright{};
    uint8_t lut_dark{};
    CompositeMeshRef cache_image{};
    CompositeMeshRef doubled_data{};
    CompositeMeshRef doubled_aux{};
    CompositeMeshRef active{};
    CompositeMeshRef world{};
    CompositeMeshRef environment{};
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
inline constexpr CompositeMeshCase composite_mesh_cases[] = {
    {"solid", {composite_mesh_cache, 0}, {composite_mesh_picture, 0}, {composite_mesh_model, 0}, 0u, 0u, 1u, 1, {composite_mesh_unit, 0}, 1u, 1u, {composite_mesh_node, 0}, {composite_mesh_points, 0}, 11u, 4, 1, -1, {composite_mesh_face, 0}, 71, 4, {composite_mesh_indices, 0}, {composite_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-131072, 65536, 65536, 65536, 65536, 65536, 65536, 65536, -131072, -131072, 65536, -131072}, {composite_mesh_kind, 0}, 33554432u, 0u, {composite_mesh_options, 0}, 1u, {8u, 8u}, {4, 4}, 9u, {composite_mesh_colour, 0}, {composite_mesh_depth, 0}, 4u, 4u, {composite_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {composite_mesh_lut, 0}, 3u, {composite_mesh_blend, 0}, 103u, 103u, 103u, {composite_mesh_doubled, 0}, {composite_mesh_combined, 0}, {composite_mesh_heights, 0}, {composite_mesh_display, 0}, {composite_mesh_game, 0}, {composite_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 0, 98},
    {"texture", {composite_mesh_cache, 0}, {composite_mesh_picture, 0}, {composite_mesh_model, 0}, 0u, 0u, 1u, 1, {composite_mesh_unit, 0}, 1u, 1u, {composite_mesh_node, 0}, {composite_mesh_points, 0}, 11u, 4, 1, -1, {composite_mesh_face, 0}, 71, 4, {composite_mesh_indices, 0}, {composite_mesh_source, 0}, 0u, {0u, 1u, 2u, 3u}, {-131072, 65536, 65536, 65536, 65536, 65536, 65536, 65536, -131072, -131072, 65536, -131072}, {composite_mesh_kind, 0}, 33554432u, 0u, {composite_mesh_options, 0}, 1u, {8u, 7u}, {4, 4}, 9u, {composite_mesh_colour, 0}, {composite_mesh_depth, 0}, 4u, 4u, {composite_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {composite_mesh_lut, 0}, 3u, {composite_mesh_blend, 0}, 103u, 103u, 103u, {composite_mesh_doubled, 0}, {composite_mesh_combined, 0}, {composite_mesh_heights, 0}, {composite_mesh_display, 0}, {composite_mesh_game, 0}, {composite_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 98, 89},
    {"invisible", {composite_mesh_cache, 0}, {composite_mesh_picture, 0}, {composite_mesh_model, 0}, 0u, 0u, 1u, 1, {composite_mesh_unit, 0}, 1u, 1u, {composite_mesh_node, 0}, {composite_mesh_points, 0}, 10u, 4, 1, -1, {composite_mesh_face, 0}, 71, 4, {composite_mesh_indices, 0}, {composite_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-131072, 65536, 65536, 65536, 65536, 65536, 65536, 65536, -131072, -131072, 65536, -131072}, {composite_mesh_kind, 0}, 33554432u, 0u, {composite_mesh_options, 0}, 1u, {8u, 7u}, {4, 4}, 9u, {composite_mesh_colour, 0}, {composite_mesh_depth, 0}, 4u, 4u, {composite_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {composite_mesh_lut, 0}, 3u, {composite_mesh_blend, 0}, 103u, 103u, 103u, {composite_mesh_doubled, 0}, {composite_mesh_combined, 0}, {composite_mesh_heights, 0}, {composite_mesh_display, 0}, {composite_mesh_game, 0}, {composite_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 187, 5},
    {"no shadow", {composite_mesh_cache, 0}, {composite_mesh_picture, 0}, {composite_mesh_model, 0}, 0u, 0u, 1u, 1, {composite_mesh_unit, 0}, 1u, 1u, {composite_mesh_node, 0}, {composite_mesh_points, 0}, 3u, 4, 1, -1, {composite_mesh_face, 0}, 71, 4, {composite_mesh_indices, 0}, {composite_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-131072, 65536, 65536, 65536, 65536, 65536, 65536, 65536, -131072, -131072, 65536, -131072}, {composite_mesh_kind, 0}, 33554432u, 0u, {composite_mesh_options, 0}, 1u, {8u, 8u}, {4, 4}, 9u, {composite_mesh_colour, 0}, {composite_mesh_depth, 0}, 4u, 4u, {composite_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {composite_mesh_lut, 0}, 3u, {composite_mesh_blend, 0}, 103u, 103u, 103u, {composite_mesh_doubled, 0}, {composite_mesh_combined, 0}, {composite_mesh_heights, 0}, {composite_mesh_display, 0}, {composite_mesh_game, 0}, {composite_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 192, 98},
    {"half", {composite_mesh_cache, 0}, {composite_mesh_picture, 0}, {composite_mesh_model, 0}, 0u, 0u, 1u, 1, {composite_mesh_unit, 0}, 2u, 2u, {composite_mesh_node, 0}, {composite_mesh_points, 0}, 11u, 4, 1, -1, {composite_mesh_face, 0}, 71, 4, {composite_mesh_indices, 0}, {composite_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-131072, 65536, 65536, 65536, 65536, 65536, 65536, 65536, -131072, -131072, 65536, -131072}, {composite_mesh_kind, 0}, 33554432u, 0u, {composite_mesh_options, 0}, 1u, {8u, 8u}, {4, 4}, 9u, {composite_mesh_colour, 0}, {composite_mesh_depth, 0}, 4u, 4u, {composite_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {composite_mesh_lut, 0}, 3u, {composite_mesh_blend, 0}, 103u, 103u, 103u, {composite_mesh_doubled, 0}, {composite_mesh_combined, 0}, {composite_mesh_heights, 0}, {composite_mesh_display, 0}, {composite_mesh_game, 0}, {composite_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 290, 23},
    {"selection", {composite_mesh_cache, 0}, {composite_mesh_picture, 0}, {composite_mesh_model, 0}, 0u, 0u, 1u, 1, {composite_mesh_unit, 0}, 1u, 1u, {composite_mesh_node, 0}, {composite_mesh_points, 0}, 11u, 4, 1, 0, {composite_mesh_face, 0}, 71, 4, {composite_mesh_indices, 0}, {composite_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-131072, 65536, 65536, 65536, 65536, 65536, 65536, 65536, -131072, -131072, 65536, -131072}, {composite_mesh_kind, 0}, 33554432u, 0u, {composite_mesh_options, 0}, 1u, {8u, 7u}, {4, 4}, 9u, {composite_mesh_colour, 0}, {composite_mesh_depth, 0}, 4u, 4u, {composite_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {composite_mesh_lut, 0}, 3u, {composite_mesh_blend, 0}, 103u, 103u, 103u, {composite_mesh_doubled, 0}, {composite_mesh_combined, 0}, {composite_mesh_heights, 0}, {composite_mesh_display, 0}, {composite_mesh_game, 0}, {composite_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 313, 5},
    {"low", {composite_mesh_cache, 0}, {composite_mesh_picture, 0}, {composite_mesh_model, 0}, 0u, 0u, 1u, 1, {composite_mesh_unit, 0}, 1u, 1u, {composite_mesh_node, 0}, {composite_mesh_points, 0}, 11u, 4, 1, -1, {composite_mesh_face, 0}, 71, 4, {composite_mesh_indices, 0}, {composite_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-131072, 65536, 65536, 65536, 65536, 65536, 65536, 65536, -131072, -131072, 65536, -131072}, {composite_mesh_kind, 0}, 33554432u, 0u, {composite_mesh_options, 0}, 1u, {8u, 8u}, {4, 4}, 9u, {composite_mesh_colour, 0}, {composite_mesh_depth, 0}, 4u, 4u, {composite_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {composite_mesh_lut, 0}, 3u, {composite_mesh_blend, 0}, 103u, 103u, 103u, {composite_mesh_doubled, 0}, {composite_mesh_combined, 0}, {composite_mesh_heights, 0}, {composite_mesh_display, 0}, {composite_mesh_game, 0}, {composite_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 318, 98},
    {"high", {composite_mesh_cache, 0}, {composite_mesh_picture, 0}, {composite_mesh_model, 0}, 0u, 0u, 1u, 1, {composite_mesh_unit, 0}, 1u, 1u, {composite_mesh_node, 0}, {composite_mesh_points, 0}, 11u, 4, 1, -1, {composite_mesh_face, 0}, 71, 4, {composite_mesh_indices, 0}, {composite_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-131072, 65536, 65536, 65536, 65536, 65536, 65536, 65536, -131072, -131072, 65536, -131072}, {composite_mesh_kind, 0}, 33554432u, 1073741824u, {composite_mesh_options, 0}, 1u, {8u, 8u}, {4, 4}, 9u, {composite_mesh_colour, 0}, {composite_mesh_depth, 0}, 4u, 4u, {composite_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {composite_mesh_lut, 0}, 3u, {composite_mesh_blend, 0}, 103u, 103u, 103u, {composite_mesh_doubled, 0}, {composite_mesh_combined, 0}, {composite_mesh_heights, 0}, {composite_mesh_display, 0}, {composite_mesh_game, 0}, {composite_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 416, 98},
    {"second drawn", {composite_mesh_cache, 0}, {composite_mesh_picture, 0}, {composite_mesh_model, 0}, 0u, 0u, 0u, 1, {composite_mesh_unit, 0}, 1u, 1u, {composite_mesh_node, 0}, {composite_mesh_points, 0}, 1u, 4, 1, -1, {composite_mesh_face, 0}, 71, 4, {composite_mesh_indices, 0}, {composite_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-131072, 65536, 65536, 65536, 65536, 65536, 65536, 65536, -131072, -131072, 65536, -131072}, {composite_mesh_kind, 0}, 33554432u, 0u, {composite_mesh_options, 0}, 1u, {8u, 8u}, {4, 4}, 9u, {composite_mesh_colour, 0}, {composite_mesh_depth, 0}, 4u, 4u, {composite_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {composite_mesh_lut, 0}, 3u, {composite_mesh_blend, 0}, 103u, 103u, 103u, {composite_mesh_doubled, 0}, {composite_mesh_combined, 0}, {composite_mesh_heights, 0}, {composite_mesh_display, 0}, {composite_mesh_game, 0}, {composite_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 514, 18},
    {"shade row", {composite_mesh_cache, 0}, {composite_mesh_picture, 0}, {composite_mesh_model, 0}, 0u, 1u, 1u, 1, {composite_mesh_unit, 0}, 1u, 1u, {composite_mesh_node, 0}, {composite_mesh_points, 0}, 11u, 4, 1, -1, {composite_mesh_face, 0}, 71, 4, {composite_mesh_indices, 0}, {composite_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-131072, 65536, 65536, 65536, 65536, 65536, 65536, 65536, -131072, -131072, 65536, -131072}, {composite_mesh_kind, 0}, 33554432u, 0u, {composite_mesh_options, 0}, 1u, {8u, 8u}, {4, 4}, 9u, {composite_mesh_colour, 0}, {composite_mesh_depth, 0}, 4u, 4u, {composite_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {composite_mesh_lut, 0}, 3u, {composite_mesh_blend, 0}, 237u, 83u, 29u, {composite_mesh_doubled, 0}, {composite_mesh_combined, 0}, {composite_mesh_heights, 0}, {composite_mesh_display, 0}, {composite_mesh_game, 0}, {composite_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 532, 98},
    {"directional", {composite_mesh_cache, 0}, {composite_mesh_picture, 0}, {composite_mesh_model, 0}, 0u, 1u, 1u, 1, {composite_mesh_unit, 0}, 1u, 1u, {composite_mesh_node, 0}, {composite_mesh_points, 0}, 15u, 4, 1, -1, {composite_mesh_face, 0}, 71, 4, {composite_mesh_indices, 0}, {composite_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-131072, 65536, 65536, 65536, 65536, 65536, 65536, 65536, -131072, -131072, 65536, -131072}, {composite_mesh_kind, 0}, 33554432u, 0u, {composite_mesh_options, 0}, 1u, {8u, 7u}, {4, 4}, 9u, {composite_mesh_colour, 0}, {composite_mesh_depth, 0}, 4u, 4u, {composite_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {composite_mesh_lut, 0}, 3u, {composite_mesh_blend, 0}, 237u, 83u, 29u, {composite_mesh_doubled, 0}, {composite_mesh_combined, 0}, {composite_mesh_heights, 0}, {composite_mesh_display, 0}, {composite_mesh_game, 0}, {composite_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 630, 98},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CompositeMeshChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CompositeMeshChange composite_mesh_changes[] = {
    {composite_mesh_colour, 18, 0x1f},
    {composite_mesh_colour, 19, 0x1f},
    {composite_mesh_colour, 20, 0x1f},
    {composite_mesh_colour, 26, 0x1f},
    {composite_mesh_colour, 27, 0x1f},
    {composite_mesh_colour, 28, 0x1f},
    {composite_mesh_colour, 34, 0x1f},
    {composite_mesh_colour, 35, 0x1f},
    {composite_mesh_colour, 36, 0x1f},
    {composite_mesh_colour, 42, 0x1f},
    {composite_mesh_colour, 43, 0x1f},
    {composite_mesh_colour, 44, 0x1f},
    {composite_mesh_depth, 26, 0x33},
    {composite_mesh_depth, 27, 0x33},
    {composite_mesh_depth, 28, 0x33},
    {composite_mesh_depth, 34, 0x33},
    {composite_mesh_depth, 35, 0x33},
    {composite_mesh_depth, 36, 0x33},
    {composite_mesh_depth, 42, 0x33},
    {composite_mesh_depth, 43, 0x33},
    {composite_mesh_depth, 44, 0x33},
    {composite_mesh_doubled, 0, 0x10},
    {composite_mesh_doubled, 2, 0x10},
    {composite_mesh_doubled, 4, 0x08},
    {composite_mesh_doubled, 6, 0x08},
    {composite_mesh_doubled, 8, 0x09},
    {composite_mesh_combined, 84, 0x47},
    {composite_mesh_combined, 85, 0x47},
    {composite_mesh_combined, 86, 0x47},
    {composite_mesh_combined, 87, 0x47},
    {composite_mesh_combined, 88, 0x47},
    {composite_mesh_combined, 89, 0x47},
    {composite_mesh_combined, 100, 0x47},
    {composite_mesh_combined, 101, 0x47},
    {composite_mesh_combined, 102, 0x47},
    {composite_mesh_combined, 103, 0x47},
    {composite_mesh_combined, 104, 0x47},
    {composite_mesh_combined, 105, 0x47},
    {composite_mesh_combined, 116, 0x47},
    {composite_mesh_combined, 117, 0x47},
    {composite_mesh_combined, 118, 0x47},
    {composite_mesh_combined, 119, 0x47},
    {composite_mesh_combined, 120, 0x47},
    {composite_mesh_combined, 121, 0x47},
    {composite_mesh_combined, 132, 0x47},
    {composite_mesh_combined, 133, 0x47},
    {composite_mesh_combined, 134, 0x47},
    {composite_mesh_combined, 135, 0x47},
    {composite_mesh_combined, 136, 0x47},
    {composite_mesh_combined, 137, 0x47},
    {composite_mesh_combined, 148, 0x47},
    {composite_mesh_combined, 149, 0x47},
    {composite_mesh_combined, 150, 0x47},
    {composite_mesh_combined, 151, 0x47},
    {composite_mesh_combined, 152, 0x47},
    {composite_mesh_combined, 153, 0x47},
    {composite_mesh_combined, 164, 0x47},
    {composite_mesh_combined, 165, 0x47},
    {composite_mesh_combined, 166, 0x47},
    {composite_mesh_combined, 167, 0x47},
    {composite_mesh_combined, 168, 0x47},
    {composite_mesh_combined, 169, 0x47},
    {composite_mesh_heights, 84, 0x33},
    {composite_mesh_heights, 85, 0x33},
    {composite_mesh_heights, 86, 0x33},
    {composite_mesh_heights, 87, 0x33},
    {composite_mesh_heights, 88, 0x33},
    {composite_mesh_heights, 89, 0x33},
    {composite_mesh_heights, 100, 0x33},
    {composite_mesh_heights, 101, 0x33},
    {composite_mesh_heights, 102, 0x33},
    {composite_mesh_heights, 103, 0x33},
    {composite_mesh_heights, 104, 0x33},
    {composite_mesh_heights, 105, 0x33},
    {composite_mesh_heights, 116, 0x33},
    {composite_mesh_heights, 117, 0x33},
    {composite_mesh_heights, 118, 0x33},
    {composite_mesh_heights, 119, 0x33},
    {composite_mesh_heights, 120, 0x33},
    {composite_mesh_heights, 121, 0x33},
    {composite_mesh_heights, 132, 0x33},
    {composite_mesh_heights, 133, 0x33},
    {composite_mesh_heights, 134, 0x33},
    {composite_mesh_heights, 135, 0x33},
    {composite_mesh_heights, 136, 0x33},
    {composite_mesh_heights, 137, 0x33},
    {composite_mesh_heights, 148, 0x33},
    {composite_mesh_heights, 149, 0x33},
    {composite_mesh_heights, 150, 0x33},
    {composite_mesh_heights, 151, 0x33},
    {composite_mesh_heights, 152, 0x33},
    {composite_mesh_heights, 153, 0x33},
    {composite_mesh_heights, 164, 0x33},
    {composite_mesh_heights, 165, 0x33},
    {composite_mesh_heights, 166, 0x33},
    {composite_mesh_heights, 167, 0x33},
    {composite_mesh_heights, 168, 0x33},
    {composite_mesh_heights, 169, 0x33},
    {composite_mesh_colour, 18, 0x1f},
    {composite_mesh_colour, 19, 0x1f},
    {composite_mesh_colour, 20, 0x04},
    {composite_mesh_colour, 26, 0x1f},
    {composite_mesh_colour, 27, 0x1f},
    {composite_mesh_colour, 28, 0x1f},
    {composite_mesh_colour, 34, 0x1f},
    {composite_mesh_colour, 35, 0x1f},
    {composite_mesh_colour, 36, 0x1f},
    {composite_mesh_colour, 42, 0x1f},
    {composite_mesh_colour, 43, 0x1f},
    {composite_mesh_colour, 44, 0x1f},
    {composite_mesh_depth, 26, 0x33},
    {composite_mesh_depth, 27, 0x33},
    {composite_mesh_depth, 34, 0x33},
    {composite_mesh_depth, 35, 0x33},
    {composite_mesh_depth, 36, 0x33},
    {composite_mesh_depth, 42, 0x33},
    {composite_mesh_depth, 43, 0x33},
    {composite_mesh_depth, 44, 0x33},
    {composite_mesh_doubled, 0, 0x10},
    {composite_mesh_doubled, 2, 0x0e},
    {composite_mesh_doubled, 4, 0x08},
    {composite_mesh_doubled, 6, 0x08},
    {composite_mesh_doubled, 8, 0x09},
    {composite_mesh_combined, 84, 0x01},
    {composite_mesh_combined, 85, 0x01},
    {composite_mesh_combined, 86, 0x02},
    {composite_mesh_combined, 87, 0x02},
    {composite_mesh_combined, 89, 0x04},
    {composite_mesh_combined, 100, 0x01},
    {composite_mesh_combined, 101, 0x01},
    {composite_mesh_combined, 102, 0x02},
    {composite_mesh_combined, 103, 0x02},
    {composite_mesh_combined, 105, 0x04},
    {composite_mesh_combined, 116, 0x05},
    {composite_mesh_combined, 117, 0x05},
    {composite_mesh_combined, 118, 0x06},
    {composite_mesh_combined, 119, 0x06},
    {composite_mesh_combined, 120, 0x07},
    {composite_mesh_combined, 121, 0x08},
    {composite_mesh_combined, 132, 0x05},
    {composite_mesh_combined, 133, 0x05},
    {composite_mesh_combined, 134, 0x06},
    {composite_mesh_combined, 135, 0x06},
    {composite_mesh_combined, 136, 0x07},
    {composite_mesh_combined, 137, 0x08},
    {composite_mesh_combined, 150, 0x0a},
    {composite_mesh_combined, 151, 0x0a},
    {composite_mesh_combined, 152, 0x0b},
    {composite_mesh_combined, 153, 0x0c},
    {composite_mesh_combined, 164, 0x0d},
    {composite_mesh_combined, 165, 0x0d},
    {composite_mesh_combined, 166, 0x0e},
    {composite_mesh_combined, 167, 0x0e},
    {composite_mesh_combined, 168, 0x0f},
    {composite_mesh_combined, 169, 0x10},
    {composite_mesh_heights, 84, 0x33},
    {composite_mesh_heights, 85, 0x33},
    {composite_mesh_heights, 86, 0x33},
    {composite_mesh_heights, 87, 0x33},
    {composite_mesh_heights, 89, 0x33},
    {composite_mesh_heights, 100, 0x33},
    {composite_mesh_heights, 101, 0x33},
    {composite_mesh_heights, 102, 0x33},
    {composite_mesh_heights, 103, 0x33},
    {composite_mesh_heights, 105, 0x33},
    {composite_mesh_heights, 116, 0x33},
    {composite_mesh_heights, 117, 0x33},
    {composite_mesh_heights, 118, 0x33},
    {composite_mesh_heights, 119, 0x33},
    {composite_mesh_heights, 120, 0x33},
    {composite_mesh_heights, 121, 0x33},
    {composite_mesh_heights, 132, 0x33},
    {composite_mesh_heights, 133, 0x33},
    {composite_mesh_heights, 134, 0x33},
    {composite_mesh_heights, 135, 0x33},
    {composite_mesh_heights, 136, 0x33},
    {composite_mesh_heights, 137, 0x33},
    {composite_mesh_heights, 150, 0x33},
    {composite_mesh_heights, 151, 0x33},
    {composite_mesh_heights, 152, 0x33},
    {composite_mesh_heights, 153, 0x33},
    {composite_mesh_heights, 164, 0x33},
    {composite_mesh_heights, 165, 0x33},
    {composite_mesh_heights, 166, 0x33},
    {composite_mesh_heights, 167, 0x33},
    {composite_mesh_heights, 168, 0x33},
    {composite_mesh_heights, 169, 0x33},
    {composite_mesh_doubled, 0, 0x10},
    {composite_mesh_doubled, 2, 0x0e},
    {composite_mesh_doubled, 4, 0x08},
    {composite_mesh_doubled, 6, 0x08},
    {composite_mesh_doubled, 8, 0x09},
    {composite_mesh_colour, 18, 0x1f},
    {composite_mesh_colour, 19, 0x1f},
    {composite_mesh_colour, 20, 0x1f},
    {composite_mesh_colour, 26, 0x1f},
    {composite_mesh_colour, 27, 0x1f},
    {composite_mesh_colour, 28, 0x1f},
    {composite_mesh_colour, 34, 0x1f},
    {composite_mesh_colour, 35, 0x1f},
    {composite_mesh_colour, 36, 0x1f},
    {composite_mesh_colour, 42, 0x1f},
    {composite_mesh_colour, 43, 0x1f},
    {composite_mesh_colour, 44, 0x1f},
    {composite_mesh_depth, 26, 0x33},
    {composite_mesh_depth, 27, 0x33},
    {composite_mesh_depth, 28, 0x33},
    {composite_mesh_depth, 34, 0x33},
    {composite_mesh_depth, 35, 0x33},
    {composite_mesh_depth, 36, 0x33},
    {composite_mesh_depth, 42, 0x33},
    {composite_mesh_depth, 43, 0x33},
    {composite_mesh_depth, 44, 0x33},
    {composite_mesh_doubled, 0, 0x10},
    {composite_mesh_doubled, 2, 0x10},
    {composite_mesh_doubled, 4, 0x08},
    {composite_mesh_doubled, 6, 0x08},
    {composite_mesh_doubled, 8, 0x09},
    {composite_mesh_combined, 84, 0x47},
    {composite_mesh_combined, 85, 0x47},
    {composite_mesh_combined, 86, 0x47},
    {composite_mesh_combined, 87, 0x47},
    {composite_mesh_combined, 88, 0x47},
    {composite_mesh_combined, 89, 0x47},
    {composite_mesh_combined, 100, 0x47},
    {composite_mesh_combined, 101, 0x47},
    {composite_mesh_combined, 102, 0x47},
    {composite_mesh_combined, 103, 0x47},
    {composite_mesh_combined, 104, 0x47},
    {composite_mesh_combined, 105, 0x47},
    {composite_mesh_combined, 116, 0x47},
    {composite_mesh_combined, 117, 0x47},
    {composite_mesh_combined, 118, 0x47},
    {composite_mesh_combined, 119, 0x47},
    {composite_mesh_combined, 120, 0x47},
    {composite_mesh_combined, 121, 0x47},
    {composite_mesh_combined, 132, 0x47},
    {composite_mesh_combined, 133, 0x47},
    {composite_mesh_combined, 134, 0x47},
    {composite_mesh_combined, 135, 0x47},
    {composite_mesh_combined, 136, 0x47},
    {composite_mesh_combined, 137, 0x47},
    {composite_mesh_combined, 148, 0x47},
    {composite_mesh_combined, 149, 0x47},
    {composite_mesh_combined, 150, 0x47},
    {composite_mesh_combined, 151, 0x47},
    {composite_mesh_combined, 152, 0x47},
    {composite_mesh_combined, 153, 0x47},
    {composite_mesh_combined, 164, 0x47},
    {composite_mesh_combined, 165, 0x47},
    {composite_mesh_combined, 166, 0x47},
    {composite_mesh_combined, 167, 0x47},
    {composite_mesh_combined, 168, 0x47},
    {composite_mesh_combined, 169, 0x47},
    {composite_mesh_heights, 84, 0x33},
    {composite_mesh_heights, 85, 0x33},
    {composite_mesh_heights, 86, 0x33},
    {composite_mesh_heights, 87, 0x33},
    {composite_mesh_heights, 88, 0x33},
    {composite_mesh_heights, 89, 0x33},
    {composite_mesh_heights, 100, 0x33},
    {composite_mesh_heights, 101, 0x33},
    {composite_mesh_heights, 102, 0x33},
    {composite_mesh_heights, 103, 0x33},
    {composite_mesh_heights, 104, 0x33},
    {composite_mesh_heights, 105, 0x33},
    {composite_mesh_heights, 116, 0x33},
    {composite_mesh_heights, 117, 0x33},
    {composite_mesh_heights, 118, 0x33},
    {composite_mesh_heights, 119, 0x33},
    {composite_mesh_heights, 120, 0x33},
    {composite_mesh_heights, 121, 0x33},
    {composite_mesh_heights, 132, 0x33},
    {composite_mesh_heights, 133, 0x33},
    {composite_mesh_heights, 134, 0x33},
    {composite_mesh_heights, 135, 0x33},
    {composite_mesh_heights, 136, 0x33},
    {composite_mesh_heights, 137, 0x33},
    {composite_mesh_heights, 148, 0x33},
    {composite_mesh_heights, 149, 0x33},
    {composite_mesh_heights, 150, 0x33},
    {composite_mesh_heights, 151, 0x33},
    {composite_mesh_heights, 152, 0x33},
    {composite_mesh_heights, 153, 0x33},
    {composite_mesh_heights, 164, 0x33},
    {composite_mesh_heights, 165, 0x33},
    {composite_mesh_heights, 166, 0x33},
    {composite_mesh_heights, 167, 0x33},
    {composite_mesh_heights, 168, 0x33},
    {composite_mesh_heights, 169, 0x33},
    {composite_mesh_colour, 27, 0x1f},
    {composite_mesh_colour, 28, 0x47},
    {composite_mesh_colour, 35, 0x1f},
    {composite_mesh_colour, 36, 0x47},
    {composite_mesh_depth, 35, 0x33},
    {composite_mesh_depth, 36, 0x33},
    {composite_mesh_doubled, 0, 0x10},
    {composite_mesh_doubled, 2, 0x10},
    {composite_mesh_doubled, 4, 0x08},
    {composite_mesh_doubled, 6, 0x08},
    {composite_mesh_doubled, 8, 0x09},
    {composite_mesh_combined, 118, 0x47},
    {composite_mesh_combined, 119, 0x47},
    {composite_mesh_combined, 120, 0x47},
    {composite_mesh_combined, 134, 0x47},
    {composite_mesh_combined, 135, 0x47},
    {composite_mesh_combined, 136, 0x47},
    {composite_mesh_heights, 118, 0x33},
    {composite_mesh_heights, 119, 0x33},
    {composite_mesh_heights, 120, 0x33},
    {composite_mesh_heights, 134, 0x33},
    {composite_mesh_heights, 135, 0x33},
    {composite_mesh_heights, 136, 0x33},
    {composite_mesh_doubled, 0, 0x10},
    {composite_mesh_doubled, 2, 0x0e},
    {composite_mesh_doubled, 4, 0x08},
    {composite_mesh_doubled, 6, 0x08},
    {composite_mesh_doubled, 8, 0x09},
    {composite_mesh_colour, 18, 0x1f},
    {composite_mesh_colour, 19, 0x1f},
    {composite_mesh_colour, 20, 0x1f},
    {composite_mesh_colour, 26, 0x1f},
    {composite_mesh_colour, 27, 0x1f},
    {composite_mesh_colour, 28, 0x1f},
    {composite_mesh_colour, 34, 0x1f},
    {composite_mesh_colour, 35, 0x1f},
    {composite_mesh_colour, 36, 0x1f},
    {composite_mesh_colour, 42, 0x1f},
    {composite_mesh_colour, 43, 0x1f},
    {composite_mesh_colour, 44, 0x1f},
    {composite_mesh_depth, 26, 0x33},
    {composite_mesh_depth, 27, 0x33},
    {composite_mesh_depth, 28, 0x33},
    {composite_mesh_depth, 34, 0x33},
    {composite_mesh_depth, 35, 0x33},
    {composite_mesh_depth, 36, 0x33},
    {composite_mesh_depth, 42, 0x33},
    {composite_mesh_depth, 43, 0x33},
    {composite_mesh_depth, 44, 0x33},
    {composite_mesh_doubled, 0, 0x10},
    {composite_mesh_doubled, 2, 0x10},
    {composite_mesh_doubled, 4, 0x08},
    {composite_mesh_doubled, 6, 0x08},
    {composite_mesh_doubled, 8, 0x09},
    {composite_mesh_combined, 84, 0x47},
    {composite_mesh_combined, 85, 0x47},
    {composite_mesh_combined, 86, 0x47},
    {composite_mesh_combined, 87, 0x47},
    {composite_mesh_combined, 88, 0x47},
    {composite_mesh_combined, 89, 0x47},
    {composite_mesh_combined, 100, 0x47},
    {composite_mesh_combined, 101, 0x47},
    {composite_mesh_combined, 102, 0x47},
    {composite_mesh_combined, 103, 0x47},
    {composite_mesh_combined, 104, 0x47},
    {composite_mesh_combined, 105, 0x47},
    {composite_mesh_combined, 116, 0x47},
    {composite_mesh_combined, 117, 0x47},
    {composite_mesh_combined, 118, 0x47},
    {composite_mesh_combined, 119, 0x47},
    {composite_mesh_combined, 120, 0x47},
    {composite_mesh_combined, 121, 0x47},
    {composite_mesh_combined, 132, 0x47},
    {composite_mesh_combined, 133, 0x47},
    {composite_mesh_combined, 134, 0x47},
    {composite_mesh_combined, 135, 0x47},
    {composite_mesh_combined, 136, 0x47},
    {composite_mesh_combined, 137, 0x47},
    {composite_mesh_combined, 148, 0x47},
    {composite_mesh_combined, 149, 0x47},
    {composite_mesh_combined, 150, 0x47},
    {composite_mesh_combined, 151, 0x47},
    {composite_mesh_combined, 152, 0x47},
    {composite_mesh_combined, 153, 0x47},
    {composite_mesh_combined, 164, 0x47},
    {composite_mesh_combined, 165, 0x47},
    {composite_mesh_combined, 166, 0x47},
    {composite_mesh_combined, 167, 0x47},
    {composite_mesh_combined, 168, 0x47},
    {composite_mesh_combined, 169, 0x47},
    {composite_mesh_heights, 84, 0x33},
    {composite_mesh_heights, 85, 0x33},
    {composite_mesh_heights, 86, 0x33},
    {composite_mesh_heights, 87, 0x33},
    {composite_mesh_heights, 88, 0x33},
    {composite_mesh_heights, 89, 0x33},
    {composite_mesh_heights, 100, 0x33},
    {composite_mesh_heights, 101, 0x33},
    {composite_mesh_heights, 102, 0x33},
    {composite_mesh_heights, 103, 0x33},
    {composite_mesh_heights, 104, 0x33},
    {composite_mesh_heights, 105, 0x33},
    {composite_mesh_heights, 116, 0x33},
    {composite_mesh_heights, 117, 0x33},
    {composite_mesh_heights, 118, 0x33},
    {composite_mesh_heights, 119, 0x33},
    {composite_mesh_heights, 120, 0x33},
    {composite_mesh_heights, 121, 0x33},
    {composite_mesh_heights, 132, 0x33},
    {composite_mesh_heights, 133, 0x33},
    {composite_mesh_heights, 134, 0x33},
    {composite_mesh_heights, 135, 0x33},
    {composite_mesh_heights, 136, 0x33},
    {composite_mesh_heights, 137, 0x33},
    {composite_mesh_heights, 148, 0x33},
    {composite_mesh_heights, 149, 0x33},
    {composite_mesh_heights, 150, 0x33},
    {composite_mesh_heights, 151, 0x33},
    {composite_mesh_heights, 152, 0x33},
    {composite_mesh_heights, 153, 0x33},
    {composite_mesh_heights, 164, 0x33},
    {composite_mesh_heights, 165, 0x33},
    {composite_mesh_heights, 166, 0x33},
    {composite_mesh_heights, 167, 0x33},
    {composite_mesh_heights, 168, 0x33},
    {composite_mesh_heights, 169, 0x33},
    {composite_mesh_colour, 18, 0x1f},
    {composite_mesh_colour, 19, 0x1f},
    {composite_mesh_colour, 20, 0x1f},
    {composite_mesh_colour, 26, 0x1f},
    {composite_mesh_colour, 27, 0x1f},
    {composite_mesh_colour, 28, 0x1f},
    {composite_mesh_colour, 34, 0x1f},
    {composite_mesh_colour, 35, 0x1f},
    {composite_mesh_colour, 36, 0x1f},
    {composite_mesh_colour, 42, 0x1f},
    {composite_mesh_colour, 43, 0x1f},
    {composite_mesh_colour, 44, 0x1f},
    {composite_mesh_depth, 26, 0x7e},
    {composite_mesh_depth, 27, 0x7e},
    {composite_mesh_depth, 28, 0x7e},
    {composite_mesh_depth, 34, 0x7e},
    {composite_mesh_depth, 35, 0x7e},
    {composite_mesh_depth, 36, 0x7e},
    {composite_mesh_depth, 42, 0x7e},
    {composite_mesh_depth, 43, 0x7e},
    {composite_mesh_depth, 44, 0x7e},
    {composite_mesh_doubled, 0, 0x10},
    {composite_mesh_doubled, 2, 0x10},
    {composite_mesh_doubled, 4, 0x08},
    {composite_mesh_doubled, 6, 0x08},
    {composite_mesh_doubled, 8, 0x09},
    {composite_mesh_combined, 84, 0x47},
    {composite_mesh_combined, 85, 0x47},
    {composite_mesh_combined, 86, 0x47},
    {composite_mesh_combined, 87, 0x47},
    {composite_mesh_combined, 88, 0x47},
    {composite_mesh_combined, 89, 0x47},
    {composite_mesh_combined, 100, 0x47},
    {composite_mesh_combined, 101, 0x47},
    {composite_mesh_combined, 102, 0x47},
    {composite_mesh_combined, 103, 0x47},
    {composite_mesh_combined, 104, 0x47},
    {composite_mesh_combined, 105, 0x47},
    {composite_mesh_combined, 116, 0x47},
    {composite_mesh_combined, 117, 0x47},
    {composite_mesh_combined, 118, 0x47},
    {composite_mesh_combined, 119, 0x47},
    {composite_mesh_combined, 120, 0x47},
    {composite_mesh_combined, 121, 0x47},
    {composite_mesh_combined, 132, 0x47},
    {composite_mesh_combined, 133, 0x47},
    {composite_mesh_combined, 134, 0x47},
    {composite_mesh_combined, 135, 0x47},
    {composite_mesh_combined, 136, 0x47},
    {composite_mesh_combined, 137, 0x47},
    {composite_mesh_combined, 148, 0x47},
    {composite_mesh_combined, 149, 0x47},
    {composite_mesh_combined, 150, 0x47},
    {composite_mesh_combined, 151, 0x47},
    {composite_mesh_combined, 152, 0x47},
    {composite_mesh_combined, 153, 0x47},
    {composite_mesh_combined, 164, 0x47},
    {composite_mesh_combined, 165, 0x47},
    {composite_mesh_combined, 166, 0x47},
    {composite_mesh_combined, 167, 0x47},
    {composite_mesh_combined, 168, 0x47},
    {composite_mesh_combined, 169, 0x47},
    {composite_mesh_heights, 84, 0x7e},
    {composite_mesh_heights, 85, 0x7e},
    {composite_mesh_heights, 86, 0x7e},
    {composite_mesh_heights, 87, 0x7e},
    {composite_mesh_heights, 88, 0x7e},
    {composite_mesh_heights, 89, 0x7e},
    {composite_mesh_heights, 100, 0x7e},
    {composite_mesh_heights, 101, 0x7e},
    {composite_mesh_heights, 102, 0x7e},
    {composite_mesh_heights, 103, 0x7e},
    {composite_mesh_heights, 104, 0x7e},
    {composite_mesh_heights, 105, 0x7e},
    {composite_mesh_heights, 116, 0x7e},
    {composite_mesh_heights, 117, 0x7e},
    {composite_mesh_heights, 118, 0x7e},
    {composite_mesh_heights, 119, 0x7e},
    {composite_mesh_heights, 120, 0x7e},
    {composite_mesh_heights, 121, 0x7e},
    {composite_mesh_heights, 132, 0x7e},
    {composite_mesh_heights, 133, 0x7e},
    {composite_mesh_heights, 134, 0x7e},
    {composite_mesh_heights, 135, 0x7e},
    {composite_mesh_heights, 136, 0x7e},
    {composite_mesh_heights, 137, 0x7e},
    {composite_mesh_heights, 148, 0x7e},
    {composite_mesh_heights, 149, 0x7e},
    {composite_mesh_heights, 150, 0x7e},
    {composite_mesh_heights, 151, 0x7e},
    {composite_mesh_heights, 152, 0x7e},
    {composite_mesh_heights, 153, 0x7e},
    {composite_mesh_heights, 164, 0x7e},
    {composite_mesh_heights, 165, 0x7e},
    {composite_mesh_heights, 166, 0x7e},
    {composite_mesh_heights, 167, 0x7e},
    {composite_mesh_heights, 168, 0x7e},
    {composite_mesh_heights, 169, 0x7e},
    {composite_mesh_colour, 26, 0x47},
    {composite_mesh_colour, 27, 0x47},
    {composite_mesh_colour, 28, 0x47},
    {composite_mesh_colour, 34, 0x47},
    {composite_mesh_colour, 35, 0x47},
    {composite_mesh_colour, 36, 0x47},
    {composite_mesh_colour, 42, 0x47},
    {composite_mesh_colour, 43, 0x47},
    {composite_mesh_colour, 44, 0x47},
    {composite_mesh_depth, 26, 0x33},
    {composite_mesh_depth, 27, 0x33},
    {composite_mesh_depth, 28, 0x33},
    {composite_mesh_depth, 34, 0x33},
    {composite_mesh_depth, 35, 0x33},
    {composite_mesh_depth, 36, 0x33},
    {composite_mesh_depth, 42, 0x33},
    {composite_mesh_depth, 43, 0x33},
    {composite_mesh_depth, 44, 0x33},
    {composite_mesh_colour, 18, 0x1f},
    {composite_mesh_colour, 19, 0x1f},
    {composite_mesh_colour, 20, 0x1f},
    {composite_mesh_colour, 26, 0x1f},
    {composite_mesh_colour, 27, 0x1f},
    {composite_mesh_colour, 28, 0x1f},
    {composite_mesh_colour, 34, 0x1f},
    {composite_mesh_colour, 35, 0x1f},
    {composite_mesh_colour, 36, 0x1f},
    {composite_mesh_colour, 42, 0x1f},
    {composite_mesh_colour, 43, 0x1f},
    {composite_mesh_colour, 44, 0x1f},
    {composite_mesh_depth, 26, 0x33},
    {composite_mesh_depth, 27, 0x33},
    {composite_mesh_depth, 28, 0x33},
    {composite_mesh_depth, 34, 0x33},
    {composite_mesh_depth, 35, 0x33},
    {composite_mesh_depth, 36, 0x33},
    {composite_mesh_depth, 42, 0x33},
    {composite_mesh_depth, 43, 0x33},
    {composite_mesh_depth, 44, 0x33},
    {composite_mesh_doubled, 0, 0x10},
    {composite_mesh_doubled, 2, 0x10},
    {composite_mesh_doubled, 4, 0x08},
    {composite_mesh_doubled, 6, 0x08},
    {composite_mesh_doubled, 8, 0x09},
    {composite_mesh_combined, 84, 0xed},
    {composite_mesh_combined, 85, 0xed},
    {composite_mesh_combined, 86, 0xed},
    {composite_mesh_combined, 87, 0xed},
    {composite_mesh_combined, 88, 0xed},
    {composite_mesh_combined, 89, 0xed},
    {composite_mesh_combined, 100, 0xed},
    {composite_mesh_combined, 101, 0xed},
    {composite_mesh_combined, 102, 0xed},
    {composite_mesh_combined, 103, 0xed},
    {composite_mesh_combined, 104, 0xed},
    {composite_mesh_combined, 105, 0xed},
    {composite_mesh_combined, 116, 0xed},
    {composite_mesh_combined, 117, 0xed},
    {composite_mesh_combined, 118, 0xed},
    {composite_mesh_combined, 119, 0xed},
    {composite_mesh_combined, 120, 0xed},
    {composite_mesh_combined, 121, 0xed},
    {composite_mesh_combined, 132, 0xed},
    {composite_mesh_combined, 133, 0xed},
    {composite_mesh_combined, 134, 0xed},
    {composite_mesh_combined, 135, 0xed},
    {composite_mesh_combined, 136, 0xed},
    {composite_mesh_combined, 137, 0xed},
    {composite_mesh_combined, 148, 0xed},
    {composite_mesh_combined, 149, 0xed},
    {composite_mesh_combined, 150, 0xed},
    {composite_mesh_combined, 151, 0xed},
    {composite_mesh_combined, 152, 0xed},
    {composite_mesh_combined, 153, 0xed},
    {composite_mesh_combined, 164, 0xed},
    {composite_mesh_combined, 165, 0xed},
    {composite_mesh_combined, 166, 0xed},
    {composite_mesh_combined, 167, 0xed},
    {composite_mesh_combined, 168, 0xed},
    {composite_mesh_combined, 169, 0xed},
    {composite_mesh_heights, 84, 0x33},
    {composite_mesh_heights, 85, 0x33},
    {composite_mesh_heights, 86, 0x33},
    {composite_mesh_heights, 87, 0x33},
    {composite_mesh_heights, 88, 0x33},
    {composite_mesh_heights, 89, 0x33},
    {composite_mesh_heights, 100, 0x33},
    {composite_mesh_heights, 101, 0x33},
    {composite_mesh_heights, 102, 0x33},
    {composite_mesh_heights, 103, 0x33},
    {composite_mesh_heights, 104, 0x33},
    {composite_mesh_heights, 105, 0x33},
    {composite_mesh_heights, 116, 0x33},
    {composite_mesh_heights, 117, 0x33},
    {composite_mesh_heights, 118, 0x33},
    {composite_mesh_heights, 119, 0x33},
    {composite_mesh_heights, 120, 0x33},
    {composite_mesh_heights, 121, 0x33},
    {composite_mesh_heights, 132, 0x33},
    {composite_mesh_heights, 133, 0x33},
    {composite_mesh_heights, 134, 0x33},
    {composite_mesh_heights, 135, 0x33},
    {composite_mesh_heights, 136, 0x33},
    {composite_mesh_heights, 137, 0x33},
    {composite_mesh_heights, 148, 0x33},
    {composite_mesh_heights, 149, 0x33},
    {composite_mesh_heights, 150, 0x33},
    {composite_mesh_heights, 151, 0x33},
    {composite_mesh_heights, 152, 0x33},
    {composite_mesh_heights, 153, 0x33},
    {composite_mesh_heights, 164, 0x33},
    {composite_mesh_heights, 165, 0x33},
    {composite_mesh_heights, 166, 0x33},
    {composite_mesh_heights, 167, 0x33},
    {composite_mesh_heights, 168, 0x33},
    {composite_mesh_heights, 169, 0x33},
    {composite_mesh_colour, 18, 0x1f},
    {composite_mesh_colour, 19, 0x1f},
    {composite_mesh_colour, 20, 0x1f},
    {composite_mesh_colour, 26, 0x1f},
    {composite_mesh_colour, 27, 0x1f},
    {composite_mesh_colour, 28, 0x1f},
    {composite_mesh_colour, 34, 0x1f},
    {composite_mesh_colour, 35, 0x1f},
    {composite_mesh_colour, 36, 0x1f},
    {composite_mesh_colour, 42, 0x1f},
    {composite_mesh_colour, 43, 0x1f},
    {composite_mesh_colour, 44, 0x1f},
    {composite_mesh_depth, 26, 0x33},
    {composite_mesh_depth, 27, 0x33},
    {composite_mesh_depth, 28, 0x33},
    {composite_mesh_depth, 34, 0x33},
    {composite_mesh_depth, 35, 0x33},
    {composite_mesh_depth, 36, 0x33},
    {composite_mesh_depth, 42, 0x33},
    {composite_mesh_depth, 43, 0x33},
    {composite_mesh_depth, 44, 0x33},
    {composite_mesh_doubled, 0, 0x10},
    {composite_mesh_doubled, 2, 0x0e},
    {composite_mesh_doubled, 4, 0x08},
    {composite_mesh_doubled, 6, 0x08},
    {composite_mesh_doubled, 8, 0x09},
    {composite_mesh_combined, 84, 0x53},
    {composite_mesh_combined, 85, 0x53},
    {composite_mesh_combined, 86, 0x53},
    {composite_mesh_combined, 87, 0x53},
    {composite_mesh_combined, 88, 0x53},
    {composite_mesh_combined, 89, 0x53},
    {composite_mesh_combined, 100, 0x53},
    {composite_mesh_combined, 101, 0x53},
    {composite_mesh_combined, 102, 0x53},
    {composite_mesh_combined, 103, 0x53},
    {composite_mesh_combined, 104, 0x53},
    {composite_mesh_combined, 105, 0x53},
    {composite_mesh_combined, 116, 0x53},
    {composite_mesh_combined, 117, 0x53},
    {composite_mesh_combined, 118, 0x53},
    {composite_mesh_combined, 119, 0x53},
    {composite_mesh_combined, 120, 0x53},
    {composite_mesh_combined, 121, 0x53},
    {composite_mesh_combined, 132, 0x53},
    {composite_mesh_combined, 133, 0x53},
    {composite_mesh_combined, 134, 0x53},
    {composite_mesh_combined, 135, 0x53},
    {composite_mesh_combined, 136, 0x53},
    {composite_mesh_combined, 137, 0x53},
    {composite_mesh_combined, 148, 0x53},
    {composite_mesh_combined, 149, 0x53},
    {composite_mesh_combined, 150, 0x53},
    {composite_mesh_combined, 151, 0x53},
    {composite_mesh_combined, 152, 0x53},
    {composite_mesh_combined, 153, 0x53},
    {composite_mesh_combined, 164, 0x53},
    {composite_mesh_combined, 165, 0x53},
    {composite_mesh_combined, 166, 0x53},
    {composite_mesh_combined, 167, 0x53},
    {composite_mesh_combined, 168, 0x53},
    {composite_mesh_combined, 169, 0x53},
    {composite_mesh_heights, 84, 0x33},
    {composite_mesh_heights, 85, 0x33},
    {composite_mesh_heights, 86, 0x33},
    {composite_mesh_heights, 87, 0x33},
    {composite_mesh_heights, 88, 0x33},
    {composite_mesh_heights, 89, 0x33},
    {composite_mesh_heights, 100, 0x33},
    {composite_mesh_heights, 101, 0x33},
    {composite_mesh_heights, 102, 0x33},
    {composite_mesh_heights, 103, 0x33},
    {composite_mesh_heights, 104, 0x33},
    {composite_mesh_heights, 105, 0x33},
    {composite_mesh_heights, 116, 0x33},
    {composite_mesh_heights, 117, 0x33},
    {composite_mesh_heights, 118, 0x33},
    {composite_mesh_heights, 119, 0x33},
    {composite_mesh_heights, 120, 0x33},
    {composite_mesh_heights, 121, 0x33},
    {composite_mesh_heights, 132, 0x33},
    {composite_mesh_heights, 133, 0x33},
    {composite_mesh_heights, 134, 0x33},
    {composite_mesh_heights, 135, 0x33},
    {composite_mesh_heights, 136, 0x33},
    {composite_mesh_heights, 137, 0x33},
    {composite_mesh_heights, 148, 0x33},
    {composite_mesh_heights, 149, 0x33},
    {composite_mesh_heights, 150, 0x33},
    {composite_mesh_heights, 151, 0x33},
    {composite_mesh_heights, 152, 0x33},
    {composite_mesh_heights, 153, 0x33},
    {composite_mesh_heights, 164, 0x33},
    {composite_mesh_heights, 165, 0x33},
    {composite_mesh_heights, 166, 0x33},
    {composite_mesh_heights, 167, 0x33},
    {composite_mesh_heights, 168, 0x33},
    {composite_mesh_heights, 169, 0x33},
};
// End of reference cases kjjvqkkpjt.

// Reference cases, generated: set wgnygryvyp, 14 cases. Do not edit by hand.
enum BodyMeshBuffer : int8_t { body_mesh_model, body_mesh_node, body_mesh_face, body_mesh_indices, body_mesh_points, body_mesh_unit, body_mesh_kind, body_mesh_game, body_mesh_settings, body_mesh_options, body_mesh_picture, body_mesh_colour, body_mesh_depth, body_mesh_source, body_mesh_samples, body_mesh_display, body_mesh_lut };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BodyMeshRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BodyMeshCase {
    const char* name{};
    BodyMeshRef picture_ref{};
    BodyMeshRef model_ref{};
    uint32_t seat{};
    uint32_t lighting{};
    uint32_t layer{};
    int32_t model_pieces{};
    BodyMeshRef model_unit_link{};
    uint8_t model_body_scale{};
    uint8_t model_shadow_scale{};
    BodyMeshRef model_node_link{};
    BodyMeshRef model_private_points{};
    uint16_t model_flags{};
    int32_t node_vertices{};
    int32_t node_faces{};
    int32_t node_selection{};
    BodyMeshRef node_face_link{};
    int32_t face_colour{};
    int32_t face_corners{};
    BodyMeshRef face_indices{};
    BodyMeshRef face_texture{};
    uint32_t face_flags{};
    uint16_t indices_order[4]{};
    int32_t points_xyz[12]{};
    BodyMeshRef unit_kind{};
    uint32_t unit_flags{};
    uint32_t kind_flags{};
    BodyMeshRef settings_options{};
    uint16_t picture_dimensions[2]{};
    int16_t picture_origin[2]{};
    uint8_t picture_key{};
    BodyMeshRef picture_data{};
    BodyMeshRef picture_aux{};
    uint16_t source_width{};
    uint16_t source_height{};
    BodyMeshRef source_data{};
    uint8_t samples_texels[16]{};
    BodyMeshRef display_lookup{};
    uint32_t display_key{};
    uint8_t lut_flat{};
    uint8_t lut_bright{};
    uint8_t lut_dark{};
    BodyMeshRef active{};
    BodyMeshRef world{};
    BodyMeshRef environment{};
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
inline constexpr BodyMeshCase body_mesh_cases[] = {
    {"solid", {body_mesh_picture, 0}, {body_mesh_model, 0}, 0u, 0u, 1u, 1, {body_mesh_unit, 0}, 1u, 1u, {body_mesh_node, 0}, {body_mesh_points, 0}, 11u, 4, 1, -1, {body_mesh_face, 0}, 71, 4, {body_mesh_indices, 0}, {body_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {body_mesh_kind, 0}, 0u, 0u, {body_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {body_mesh_colour, 0}, {body_mesh_depth, 0}, 4u, 4u, {body_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {body_mesh_lut, 0}, 3u, 103u, 103u, 103u, {body_mesh_display, 0}, {body_mesh_game, 0}, {body_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 0, 50},
    {"texture", {body_mesh_picture, 0}, {body_mesh_model, 0}, 0u, 0u, 1u, 1, {body_mesh_unit, 0}, 1u, 1u, {body_mesh_node, 0}, {body_mesh_points, 0}, 11u, 4, 1, -1, {body_mesh_face, 0}, 71, 4, {body_mesh_indices, 0}, {body_mesh_source, 0}, 0u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {body_mesh_kind, 0}, 0u, 0u, {body_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {body_mesh_colour, 0}, {body_mesh_depth, 0}, 4u, 4u, {body_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {body_mesh_lut, 0}, 3u, 103u, 103u, 103u, {body_mesh_display, 0}, {body_mesh_game, 0}, {body_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 50, 42},
    {"invisible", {body_mesh_picture, 0}, {body_mesh_model, 0}, 0u, 0u, 1u, 1, {body_mesh_unit, 0}, 1u, 1u, {body_mesh_node, 0}, {body_mesh_points, 0}, 10u, 4, 1, -1, {body_mesh_face, 0}, 71, 4, {body_mesh_indices, 0}, {body_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {body_mesh_kind, 0}, 0u, 0u, {body_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {body_mesh_colour, 0}, {body_mesh_depth, 0}, 4u, 4u, {body_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {body_mesh_lut, 0}, 3u, 103u, 103u, 103u, {body_mesh_display, 0}, {body_mesh_game, 0}, {body_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 92, 0},
    {"second layer", {body_mesh_picture, 0}, {body_mesh_model, 0}, 0u, 0u, 1u, 1, {body_mesh_unit, 0}, 1u, 1u, {body_mesh_node, 0}, {body_mesh_points, 0}, 9u, 4, 1, -1, {body_mesh_face, 0}, 71, 4, {body_mesh_indices, 0}, {body_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {body_mesh_kind, 0}, 0u, 0u, {body_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {body_mesh_colour, 0}, {body_mesh_depth, 0}, 4u, 4u, {body_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {body_mesh_lut, 0}, 3u, 103u, 103u, 103u, {body_mesh_display, 0}, {body_mesh_game, 0}, {body_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 92, 0},
    {"no shadow", {body_mesh_picture, 0}, {body_mesh_model, 0}, 0u, 0u, 1u, 1, {body_mesh_unit, 0}, 1u, 1u, {body_mesh_node, 0}, {body_mesh_points, 0}, 3u, 4, 1, -1, {body_mesh_face, 0}, 71, 4, {body_mesh_indices, 0}, {body_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {body_mesh_kind, 0}, 0u, 0u, {body_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {body_mesh_colour, 0}, {body_mesh_depth, 0}, 4u, 4u, {body_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {body_mesh_lut, 0}, 3u, 103u, 103u, 103u, {body_mesh_display, 0}, {body_mesh_game, 0}, {body_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 92, 50},
    {"half", {body_mesh_picture, 0}, {body_mesh_model, 0}, 0u, 0u, 1u, 1, {body_mesh_unit, 0}, 2u, 2u, {body_mesh_node, 0}, {body_mesh_points, 0}, 11u, 4, 1, -1, {body_mesh_face, 0}, 71, 4, {body_mesh_indices, 0}, {body_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {body_mesh_kind, 0}, 0u, 0u, {body_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {body_mesh_colour, 0}, {body_mesh_depth, 0}, 4u, 4u, {body_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {body_mesh_lut, 0}, 3u, 103u, 103u, 103u, {body_mesh_display, 0}, {body_mesh_game, 0}, {body_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 142, 8},
    {"third", {body_mesh_picture, 0}, {body_mesh_model, 0}, 0u, 0u, 1u, 1, {body_mesh_unit, 0}, 3u, 3u, {body_mesh_node, 0}, {body_mesh_points, 0}, 11u, 4, 1, -1, {body_mesh_face, 0}, 71, 4, {body_mesh_indices, 0}, {body_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {body_mesh_kind, 0}, 0u, 0u, {body_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {body_mesh_colour, 0}, {body_mesh_depth, 0}, 4u, 4u, {body_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {body_mesh_lut, 0}, 3u, 103u, 103u, 103u, {body_mesh_display, 0}, {body_mesh_game, 0}, {body_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 150, 2},
    {"reverse", {body_mesh_picture, 0}, {body_mesh_model, 0}, 0u, 0u, 1u, 1, {body_mesh_unit, 0}, 1u, 1u, {body_mesh_node, 0}, {body_mesh_points, 0}, 11u, 4, 1, -1, {body_mesh_face, 0}, 71, 4, {body_mesh_indices, 0}, {body_mesh_source, 0}, 1u, {3u, 2u, 1u, 0u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {body_mesh_kind, 0}, 0u, 0u, {body_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {body_mesh_colour, 0}, {body_mesh_depth, 0}, 4u, 4u, {body_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {body_mesh_lut, 0}, 3u, 103u, 103u, 103u, {body_mesh_display, 0}, {body_mesh_game, 0}, {body_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 152, 0},
    {"selection", {body_mesh_picture, 0}, {body_mesh_model, 0}, 0u, 0u, 1u, 1, {body_mesh_unit, 0}, 1u, 1u, {body_mesh_node, 0}, {body_mesh_points, 0}, 11u, 4, 1, 0, {body_mesh_face, 0}, 71, 4, {body_mesh_indices, 0}, {body_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {body_mesh_kind, 0}, 0u, 0u, {body_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {body_mesh_colour, 0}, {body_mesh_depth, 0}, 4u, 4u, {body_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {body_mesh_lut, 0}, 3u, 103u, 103u, 103u, {body_mesh_display, 0}, {body_mesh_game, 0}, {body_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 152, 0},
    {"low", {body_mesh_picture, 0}, {body_mesh_model, 0}, 0u, 0u, 1u, 1, {body_mesh_unit, 0}, 1u, 1u, {body_mesh_node, 0}, {body_mesh_points, 0}, 11u, 4, 1, -1, {body_mesh_face, 0}, 71, 4, {body_mesh_indices, 0}, {body_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, -131072, 131072, 131072, -131072, 131072, 131072, -131072, -196608, -196608, -131072, -196608}, {body_mesh_kind, 0}, 0u, 0u, {body_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {body_mesh_colour, 0}, {body_mesh_depth, 0}, 4u, 4u, {body_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {body_mesh_lut, 0}, 3u, 103u, 103u, 103u, {body_mesh_display, 0}, {body_mesh_game, 0}, {body_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 152, 50},
    {"high", {body_mesh_picture, 0}, {body_mesh_model, 0}, 0u, 0u, 1u, 1, {body_mesh_unit, 0}, 1u, 1u, {body_mesh_node, 0}, {body_mesh_points, 0}, 11u, 4, 1, -1, {body_mesh_face, 0}, 71, 4, {body_mesh_indices, 0}, {body_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {body_mesh_kind, 0}, 0u, 1073741824u, {body_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {body_mesh_colour, 0}, {body_mesh_depth, 0}, 4u, 4u, {body_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {body_mesh_lut, 0}, 3u, 103u, 103u, 103u, {body_mesh_display, 0}, {body_mesh_game, 0}, {body_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 202, 50},
    {"second drawn", {body_mesh_picture, 0}, {body_mesh_model, 0}, 0u, 0u, 0u, 1, {body_mesh_unit, 0}, 1u, 1u, {body_mesh_node, 0}, {body_mesh_points, 0}, 1u, 4, 1, -1, {body_mesh_face, 0}, 71, 4, {body_mesh_indices, 0}, {body_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {body_mesh_kind, 0}, 0u, 0u, {body_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {body_mesh_colour, 0}, {body_mesh_depth, 0}, 4u, 4u, {body_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {body_mesh_lut, 0}, 3u, 103u, 103u, 103u, {body_mesh_display, 0}, {body_mesh_game, 0}, {body_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 252, 50},
    {"shade row", {body_mesh_picture, 0}, {body_mesh_model, 0}, 0u, 1u, 1u, 1, {body_mesh_unit, 0}, 1u, 1u, {body_mesh_node, 0}, {body_mesh_points, 0}, 11u, 4, 1, -1, {body_mesh_face, 0}, 71, 4, {body_mesh_indices, 0}, {body_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {body_mesh_kind, 0}, 0u, 0u, {body_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {body_mesh_colour, 0}, {body_mesh_depth, 0}, 4u, 4u, {body_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {body_mesh_lut, 0}, 3u, 237u, 83u, 29u, {body_mesh_display, 0}, {body_mesh_game, 0}, {body_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 302, 50},
    {"directional", {body_mesh_picture, 0}, {body_mesh_model, 0}, 0u, 1u, 1u, 1, {body_mesh_unit, 0}, 1u, 1u, {body_mesh_node, 0}, {body_mesh_points, 0}, 15u, 4, 1, -1, {body_mesh_face, 0}, 71, 4, {body_mesh_indices, 0}, {body_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {body_mesh_kind, 0}, 0u, 0u, {body_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {body_mesh_colour, 0}, {body_mesh_depth, 0}, 4u, 4u, {body_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {body_mesh_lut, 0}, 3u, 237u, 83u, 29u, {body_mesh_display, 0}, {body_mesh_game, 0}, {body_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 352, 50},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BodyMeshChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BodyMeshChange body_mesh_changes[] = {
    {body_mesh_colour, 11, 0x47},
    {body_mesh_colour, 12, 0x47},
    {body_mesh_colour, 13, 0x47},
    {body_mesh_colour, 14, 0x47},
    {body_mesh_colour, 15, 0x47},
    {body_mesh_colour, 21, 0x47},
    {body_mesh_colour, 22, 0x47},
    {body_mesh_colour, 23, 0x47},
    {body_mesh_colour, 24, 0x47},
    {body_mesh_colour, 25, 0x47},
    {body_mesh_colour, 31, 0x47},
    {body_mesh_colour, 32, 0x47},
    {body_mesh_colour, 33, 0x47},
    {body_mesh_colour, 34, 0x47},
    {body_mesh_colour, 35, 0x47},
    {body_mesh_colour, 41, 0x47},
    {body_mesh_colour, 42, 0x47},
    {body_mesh_colour, 43, 0x47},
    {body_mesh_colour, 44, 0x47},
    {body_mesh_colour, 45, 0x47},
    {body_mesh_colour, 51, 0x47},
    {body_mesh_colour, 52, 0x47},
    {body_mesh_colour, 53, 0x47},
    {body_mesh_colour, 54, 0x47},
    {body_mesh_colour, 55, 0x47},
    {body_mesh_depth, 11, 0x36},
    {body_mesh_depth, 12, 0x36},
    {body_mesh_depth, 13, 0x36},
    {body_mesh_depth, 14, 0x36},
    {body_mesh_depth, 15, 0x36},
    {body_mesh_depth, 21, 0x36},
    {body_mesh_depth, 22, 0x36},
    {body_mesh_depth, 23, 0x36},
    {body_mesh_depth, 24, 0x36},
    {body_mesh_depth, 25, 0x36},
    {body_mesh_depth, 31, 0x36},
    {body_mesh_depth, 32, 0x36},
    {body_mesh_depth, 33, 0x36},
    {body_mesh_depth, 34, 0x36},
    {body_mesh_depth, 35, 0x36},
    {body_mesh_depth, 41, 0x36},
    {body_mesh_depth, 42, 0x36},
    {body_mesh_depth, 43, 0x36},
    {body_mesh_depth, 44, 0x36},
    {body_mesh_depth, 45, 0x36},
    {body_mesh_depth, 51, 0x36},
    {body_mesh_depth, 52, 0x36},
    {body_mesh_depth, 53, 0x36},
    {body_mesh_depth, 54, 0x36},
    {body_mesh_depth, 55, 0x36},
    {body_mesh_colour, 11, 0x01},
    {body_mesh_colour, 12, 0x01},
    {body_mesh_colour, 13, 0x02},
    {body_mesh_colour, 15, 0x04},
    {body_mesh_colour, 21, 0x01},
    {body_mesh_colour, 22, 0x01},
    {body_mesh_colour, 23, 0x02},
    {body_mesh_colour, 25, 0x04},
    {body_mesh_colour, 31, 0x05},
    {body_mesh_colour, 32, 0x05},
    {body_mesh_colour, 33, 0x06},
    {body_mesh_colour, 34, 0x07},
    {body_mesh_colour, 35, 0x08},
    {body_mesh_colour, 43, 0x0a},
    {body_mesh_colour, 44, 0x0b},
    {body_mesh_colour, 45, 0x0c},
    {body_mesh_colour, 51, 0x0d},
    {body_mesh_colour, 52, 0x0d},
    {body_mesh_colour, 53, 0x0e},
    {body_mesh_colour, 54, 0x0f},
    {body_mesh_colour, 55, 0x10},
    {body_mesh_depth, 11, 0x36},
    {body_mesh_depth, 12, 0x36},
    {body_mesh_depth, 13, 0x36},
    {body_mesh_depth, 15, 0x36},
    {body_mesh_depth, 21, 0x36},
    {body_mesh_depth, 22, 0x36},
    {body_mesh_depth, 23, 0x36},
    {body_mesh_depth, 25, 0x36},
    {body_mesh_depth, 31, 0x36},
    {body_mesh_depth, 32, 0x36},
    {body_mesh_depth, 33, 0x36},
    {body_mesh_depth, 34, 0x36},
    {body_mesh_depth, 35, 0x36},
    {body_mesh_depth, 43, 0x36},
    {body_mesh_depth, 44, 0x36},
    {body_mesh_depth, 45, 0x36},
    {body_mesh_depth, 51, 0x36},
    {body_mesh_depth, 52, 0x36},
    {body_mesh_depth, 53, 0x36},
    {body_mesh_depth, 54, 0x36},
    {body_mesh_depth, 55, 0x36},
    {body_mesh_colour, 11, 0x47},
    {body_mesh_colour, 12, 0x47},
    {body_mesh_colour, 13, 0x47},
    {body_mesh_colour, 14, 0x47},
    {body_mesh_colour, 15, 0x47},
    {body_mesh_colour, 21, 0x47},
    {body_mesh_colour, 22, 0x47},
    {body_mesh_colour, 23, 0x47},
    {body_mesh_colour, 24, 0x47},
    {body_mesh_colour, 25, 0x47},
    {body_mesh_colour, 31, 0x47},
    {body_mesh_colour, 32, 0x47},
    {body_mesh_colour, 33, 0x47},
    {body_mesh_colour, 34, 0x47},
    {body_mesh_colour, 35, 0x47},
    {body_mesh_colour, 41, 0x47},
    {body_mesh_colour, 42, 0x47},
    {body_mesh_colour, 43, 0x47},
    {body_mesh_colour, 44, 0x47},
    {body_mesh_colour, 45, 0x47},
    {body_mesh_colour, 51, 0x47},
    {body_mesh_colour, 52, 0x47},
    {body_mesh_colour, 53, 0x47},
    {body_mesh_colour, 54, 0x47},
    {body_mesh_colour, 55, 0x47},
    {body_mesh_depth, 11, 0x36},
    {body_mesh_depth, 12, 0x36},
    {body_mesh_depth, 13, 0x36},
    {body_mesh_depth, 14, 0x36},
    {body_mesh_depth, 15, 0x36},
    {body_mesh_depth, 21, 0x36},
    {body_mesh_depth, 22, 0x36},
    {body_mesh_depth, 23, 0x36},
    {body_mesh_depth, 24, 0x36},
    {body_mesh_depth, 25, 0x36},
    {body_mesh_depth, 31, 0x36},
    {body_mesh_depth, 32, 0x36},
    {body_mesh_depth, 33, 0x36},
    {body_mesh_depth, 34, 0x36},
    {body_mesh_depth, 35, 0x36},
    {body_mesh_depth, 41, 0x36},
    {body_mesh_depth, 42, 0x36},
    {body_mesh_depth, 43, 0x36},
    {body_mesh_depth, 44, 0x36},
    {body_mesh_depth, 45, 0x36},
    {body_mesh_depth, 51, 0x36},
    {body_mesh_depth, 52, 0x36},
    {body_mesh_depth, 53, 0x36},
    {body_mesh_depth, 54, 0x36},
    {body_mesh_depth, 55, 0x36},
    {body_mesh_colour, 33, 0x47},
    {body_mesh_colour, 34, 0x47},
    {body_mesh_colour, 43, 0x47},
    {body_mesh_colour, 44, 0x47},
    {body_mesh_depth, 33, 0x36},
    {body_mesh_depth, 34, 0x36},
    {body_mesh_depth, 43, 0x36},
    {body_mesh_depth, 44, 0x36},
    {body_mesh_colour, 43, 0x47},
    {body_mesh_depth, 43, 0x36},
    {body_mesh_colour, 41, 0x47},
    {body_mesh_colour, 42, 0x47},
    {body_mesh_colour, 43, 0x47},
    {body_mesh_colour, 44, 0x47},
    {body_mesh_colour, 45, 0x47},
    {body_mesh_colour, 51, 0x47},
    {body_mesh_colour, 52, 0x47},
    {body_mesh_colour, 53, 0x47},
    {body_mesh_colour, 54, 0x47},
    {body_mesh_colour, 55, 0x47},
    {body_mesh_colour, 61, 0x47},
    {body_mesh_colour, 62, 0x47},
    {body_mesh_colour, 63, 0x47},
    {body_mesh_colour, 64, 0x47},
    {body_mesh_colour, 65, 0x47},
    {body_mesh_colour, 71, 0x47},
    {body_mesh_colour, 72, 0x47},
    {body_mesh_colour, 73, 0x47},
    {body_mesh_colour, 74, 0x47},
    {body_mesh_colour, 75, 0x47},
    {body_mesh_colour, 81, 0x47},
    {body_mesh_colour, 82, 0x47},
    {body_mesh_colour, 83, 0x47},
    {body_mesh_colour, 84, 0x47},
    {body_mesh_colour, 85, 0x47},
    {body_mesh_depth, 41, 0x30},
    {body_mesh_depth, 42, 0x30},
    {body_mesh_depth, 43, 0x30},
    {body_mesh_depth, 44, 0x30},
    {body_mesh_depth, 45, 0x30},
    {body_mesh_depth, 51, 0x30},
    {body_mesh_depth, 52, 0x30},
    {body_mesh_depth, 53, 0x30},
    {body_mesh_depth, 54, 0x30},
    {body_mesh_depth, 55, 0x30},
    {body_mesh_depth, 61, 0x30},
    {body_mesh_depth, 62, 0x30},
    {body_mesh_depth, 63, 0x30},
    {body_mesh_depth, 64, 0x30},
    {body_mesh_depth, 65, 0x30},
    {body_mesh_depth, 71, 0x30},
    {body_mesh_depth, 72, 0x30},
    {body_mesh_depth, 73, 0x30},
    {body_mesh_depth, 74, 0x30},
    {body_mesh_depth, 75, 0x30},
    {body_mesh_depth, 81, 0x30},
    {body_mesh_depth, 82, 0x30},
    {body_mesh_depth, 83, 0x30},
    {body_mesh_depth, 84, 0x30},
    {body_mesh_depth, 85, 0x30},
    {body_mesh_colour, 11, 0x47},
    {body_mesh_colour, 12, 0x47},
    {body_mesh_colour, 13, 0x47},
    {body_mesh_colour, 14, 0x47},
    {body_mesh_colour, 15, 0x47},
    {body_mesh_colour, 21, 0x47},
    {body_mesh_colour, 22, 0x47},
    {body_mesh_colour, 23, 0x47},
    {body_mesh_colour, 24, 0x47},
    {body_mesh_colour, 25, 0x47},
    {body_mesh_colour, 31, 0x47},
    {body_mesh_colour, 32, 0x47},
    {body_mesh_colour, 33, 0x47},
    {body_mesh_colour, 34, 0x47},
    {body_mesh_colour, 35, 0x47},
    {body_mesh_colour, 41, 0x47},
    {body_mesh_colour, 42, 0x47},
    {body_mesh_colour, 43, 0x47},
    {body_mesh_colour, 44, 0x47},
    {body_mesh_colour, 45, 0x47},
    {body_mesh_colour, 51, 0x47},
    {body_mesh_colour, 52, 0x47},
    {body_mesh_colour, 53, 0x47},
    {body_mesh_colour, 54, 0x47},
    {body_mesh_colour, 55, 0x47},
    {body_mesh_depth, 11, 0x81},
    {body_mesh_depth, 12, 0x81},
    {body_mesh_depth, 13, 0x81},
    {body_mesh_depth, 14, 0x81},
    {body_mesh_depth, 15, 0x81},
    {body_mesh_depth, 21, 0x81},
    {body_mesh_depth, 22, 0x81},
    {body_mesh_depth, 23, 0x81},
    {body_mesh_depth, 24, 0x81},
    {body_mesh_depth, 25, 0x81},
    {body_mesh_depth, 31, 0x81},
    {body_mesh_depth, 32, 0x81},
    {body_mesh_depth, 33, 0x81},
    {body_mesh_depth, 34, 0x81},
    {body_mesh_depth, 35, 0x81},
    {body_mesh_depth, 41, 0x81},
    {body_mesh_depth, 42, 0x81},
    {body_mesh_depth, 43, 0x81},
    {body_mesh_depth, 44, 0x81},
    {body_mesh_depth, 45, 0x81},
    {body_mesh_depth, 51, 0x81},
    {body_mesh_depth, 52, 0x81},
    {body_mesh_depth, 53, 0x81},
    {body_mesh_depth, 54, 0x81},
    {body_mesh_depth, 55, 0x81},
    {body_mesh_colour, 11, 0x47},
    {body_mesh_colour, 12, 0x47},
    {body_mesh_colour, 13, 0x47},
    {body_mesh_colour, 14, 0x47},
    {body_mesh_colour, 15, 0x47},
    {body_mesh_colour, 21, 0x47},
    {body_mesh_colour, 22, 0x47},
    {body_mesh_colour, 23, 0x47},
    {body_mesh_colour, 24, 0x47},
    {body_mesh_colour, 25, 0x47},
    {body_mesh_colour, 31, 0x47},
    {body_mesh_colour, 32, 0x47},
    {body_mesh_colour, 33, 0x47},
    {body_mesh_colour, 34, 0x47},
    {body_mesh_colour, 35, 0x47},
    {body_mesh_colour, 41, 0x47},
    {body_mesh_colour, 42, 0x47},
    {body_mesh_colour, 43, 0x47},
    {body_mesh_colour, 44, 0x47},
    {body_mesh_colour, 45, 0x47},
    {body_mesh_colour, 51, 0x47},
    {body_mesh_colour, 52, 0x47},
    {body_mesh_colour, 53, 0x47},
    {body_mesh_colour, 54, 0x47},
    {body_mesh_colour, 55, 0x47},
    {body_mesh_depth, 11, 0x36},
    {body_mesh_depth, 12, 0x36},
    {body_mesh_depth, 13, 0x36},
    {body_mesh_depth, 14, 0x36},
    {body_mesh_depth, 15, 0x36},
    {body_mesh_depth, 21, 0x36},
    {body_mesh_depth, 22, 0x36},
    {body_mesh_depth, 23, 0x36},
    {body_mesh_depth, 24, 0x36},
    {body_mesh_depth, 25, 0x36},
    {body_mesh_depth, 31, 0x36},
    {body_mesh_depth, 32, 0x36},
    {body_mesh_depth, 33, 0x36},
    {body_mesh_depth, 34, 0x36},
    {body_mesh_depth, 35, 0x36},
    {body_mesh_depth, 41, 0x36},
    {body_mesh_depth, 42, 0x36},
    {body_mesh_depth, 43, 0x36},
    {body_mesh_depth, 44, 0x36},
    {body_mesh_depth, 45, 0x36},
    {body_mesh_depth, 51, 0x36},
    {body_mesh_depth, 52, 0x36},
    {body_mesh_depth, 53, 0x36},
    {body_mesh_depth, 54, 0x36},
    {body_mesh_depth, 55, 0x36},
    {body_mesh_colour, 11, 0xed},
    {body_mesh_colour, 12, 0xed},
    {body_mesh_colour, 13, 0xed},
    {body_mesh_colour, 14, 0xed},
    {body_mesh_colour, 15, 0xed},
    {body_mesh_colour, 21, 0xed},
    {body_mesh_colour, 22, 0xed},
    {body_mesh_colour, 23, 0xed},
    {body_mesh_colour, 24, 0xed},
    {body_mesh_colour, 25, 0xed},
    {body_mesh_colour, 31, 0xed},
    {body_mesh_colour, 32, 0xed},
    {body_mesh_colour, 33, 0xed},
    {body_mesh_colour, 34, 0xed},
    {body_mesh_colour, 35, 0xed},
    {body_mesh_colour, 41, 0xed},
    {body_mesh_colour, 42, 0xed},
    {body_mesh_colour, 43, 0xed},
    {body_mesh_colour, 44, 0xed},
    {body_mesh_colour, 45, 0xed},
    {body_mesh_colour, 51, 0xed},
    {body_mesh_colour, 52, 0xed},
    {body_mesh_colour, 53, 0xed},
    {body_mesh_colour, 54, 0xed},
    {body_mesh_colour, 55, 0xed},
    {body_mesh_depth, 11, 0x36},
    {body_mesh_depth, 12, 0x36},
    {body_mesh_depth, 13, 0x36},
    {body_mesh_depth, 14, 0x36},
    {body_mesh_depth, 15, 0x36},
    {body_mesh_depth, 21, 0x36},
    {body_mesh_depth, 22, 0x36},
    {body_mesh_depth, 23, 0x36},
    {body_mesh_depth, 24, 0x36},
    {body_mesh_depth, 25, 0x36},
    {body_mesh_depth, 31, 0x36},
    {body_mesh_depth, 32, 0x36},
    {body_mesh_depth, 33, 0x36},
    {body_mesh_depth, 34, 0x36},
    {body_mesh_depth, 35, 0x36},
    {body_mesh_depth, 41, 0x36},
    {body_mesh_depth, 42, 0x36},
    {body_mesh_depth, 43, 0x36},
    {body_mesh_depth, 44, 0x36},
    {body_mesh_depth, 45, 0x36},
    {body_mesh_depth, 51, 0x36},
    {body_mesh_depth, 52, 0x36},
    {body_mesh_depth, 53, 0x36},
    {body_mesh_depth, 54, 0x36},
    {body_mesh_depth, 55, 0x36},
    {body_mesh_colour, 11, 0x53},
    {body_mesh_colour, 12, 0x53},
    {body_mesh_colour, 13, 0x53},
    {body_mesh_colour, 14, 0x53},
    {body_mesh_colour, 15, 0x53},
    {body_mesh_colour, 21, 0x53},
    {body_mesh_colour, 22, 0x53},
    {body_mesh_colour, 23, 0x53},
    {body_mesh_colour, 24, 0x53},
    {body_mesh_colour, 25, 0x53},
    {body_mesh_colour, 31, 0x53},
    {body_mesh_colour, 32, 0x53},
    {body_mesh_colour, 33, 0x53},
    {body_mesh_colour, 34, 0x53},
    {body_mesh_colour, 35, 0x53},
    {body_mesh_colour, 41, 0x53},
    {body_mesh_colour, 42, 0x53},
    {body_mesh_colour, 43, 0x53},
    {body_mesh_colour, 44, 0x53},
    {body_mesh_colour, 45, 0x53},
    {body_mesh_colour, 51, 0x53},
    {body_mesh_colour, 52, 0x53},
    {body_mesh_colour, 53, 0x53},
    {body_mesh_colour, 54, 0x53},
    {body_mesh_colour, 55, 0x53},
    {body_mesh_depth, 11, 0x36},
    {body_mesh_depth, 12, 0x36},
    {body_mesh_depth, 13, 0x36},
    {body_mesh_depth, 14, 0x36},
    {body_mesh_depth, 15, 0x36},
    {body_mesh_depth, 21, 0x36},
    {body_mesh_depth, 22, 0x36},
    {body_mesh_depth, 23, 0x36},
    {body_mesh_depth, 24, 0x36},
    {body_mesh_depth, 25, 0x36},
    {body_mesh_depth, 31, 0x36},
    {body_mesh_depth, 32, 0x36},
    {body_mesh_depth, 33, 0x36},
    {body_mesh_depth, 34, 0x36},
    {body_mesh_depth, 35, 0x36},
    {body_mesh_depth, 41, 0x36},
    {body_mesh_depth, 42, 0x36},
    {body_mesh_depth, 43, 0x36},
    {body_mesh_depth, 44, 0x36},
    {body_mesh_depth, 45, 0x36},
    {body_mesh_depth, 51, 0x36},
    {body_mesh_depth, 52, 0x36},
    {body_mesh_depth, 53, 0x36},
    {body_mesh_depth, 54, 0x36},
    {body_mesh_depth, 55, 0x36},
};
// End of reference cases wgnygryvyp.
// Reference cases, generated: set kktgqtjhgm, 14 cases. Do not edit by hand.
enum ShadowMeshBuffer : int8_t { shadow_mesh_model, shadow_mesh_node, shadow_mesh_face, shadow_mesh_indices, shadow_mesh_points, shadow_mesh_unit, shadow_mesh_kind, shadow_mesh_game, shadow_mesh_settings, shadow_mesh_options, shadow_mesh_picture, shadow_mesh_colour, shadow_mesh_depth, shadow_mesh_source, shadow_mesh_samples, shadow_mesh_display, shadow_mesh_lut };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShadowMeshRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ShadowMeshCase {
    const char* name{};
    ShadowMeshRef picture_ref{};
    ShadowMeshRef model_ref{};
    int32_t model_pieces{};
    ShadowMeshRef model_unit_link{};
    uint8_t model_body_scale{};
    uint8_t model_shadow_scale{};
    ShadowMeshRef model_node_link{};
    ShadowMeshRef model_private_points{};
    uint16_t model_flags{};
    int32_t node_vertices{};
    int32_t node_faces{};
    int32_t node_selection{};
    ShadowMeshRef node_face_link{};
    int32_t face_colour{};
    int32_t face_corners{};
    ShadowMeshRef face_indices{};
    ShadowMeshRef face_texture{};
    uint32_t face_flags{};
    uint16_t indices_order[4]{};
    int32_t points_xyz[12]{};
    ShadowMeshRef unit_kind{};
    uint32_t unit_flags{};
    uint32_t kind_flags{};
    ShadowMeshRef settings_options{};
    uint16_t picture_dimensions[2]{};
    int16_t picture_origin[2]{};
    uint8_t picture_key{};
    ShadowMeshRef picture_data{};
    ShadowMeshRef picture_aux{};
    uint16_t source_width{};
    uint16_t source_height{};
    ShadowMeshRef source_data{};
    uint8_t samples_texels[16]{};
    ShadowMeshRef display_lookup{};
    uint32_t display_key{};
    uint8_t lut_flat{};
    uint8_t lut_bright{};
    uint8_t lut_dark{};
    ShadowMeshRef active{};
    ShadowMeshRef world{};
    ShadowMeshRef environment{};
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
inline constexpr ShadowMeshCase shadow_mesh_cases[] = {
    {"solid", {shadow_mesh_picture, 0}, {shadow_mesh_model, 0}, 1, {shadow_mesh_unit, 0}, 1u, 1u, {shadow_mesh_node, 0}, {shadow_mesh_points, 0}, 11u, 4, 1, -1, {shadow_mesh_face, 0}, 71, 4, {shadow_mesh_indices, 0}, {shadow_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {shadow_mesh_kind, 0}, 0u, 0u, {shadow_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {shadow_mesh_colour, 0}, {shadow_mesh_depth, 0}, 4u, 4u, {shadow_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {shadow_mesh_lut, 0}, 3u, 103u, 103u, 103u, {shadow_mesh_display, 0}, {shadow_mesh_game, 0}, {shadow_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 0, 25},
    {"texture", {shadow_mesh_picture, 0}, {shadow_mesh_model, 0}, 1, {shadow_mesh_unit, 0}, 1u, 1u, {shadow_mesh_node, 0}, {shadow_mesh_points, 0}, 11u, 4, 1, -1, {shadow_mesh_face, 0}, 71, 4, {shadow_mesh_indices, 0}, {shadow_mesh_source, 0}, 0u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {shadow_mesh_kind, 0}, 0u, 0u, {shadow_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {shadow_mesh_colour, 0}, {shadow_mesh_depth, 0}, 4u, 4u, {shadow_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {shadow_mesh_lut, 0}, 3u, 103u, 103u, 103u, {shadow_mesh_display, 0}, {shadow_mesh_game, 0}, {shadow_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 25, 21},
    {"invisible", {shadow_mesh_picture, 0}, {shadow_mesh_model, 0}, 1, {shadow_mesh_unit, 0}, 1u, 1u, {shadow_mesh_node, 0}, {shadow_mesh_points, 0}, 10u, 4, 1, -1, {shadow_mesh_face, 0}, 71, 4, {shadow_mesh_indices, 0}, {shadow_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {shadow_mesh_kind, 0}, 0u, 0u, {shadow_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {shadow_mesh_colour, 0}, {shadow_mesh_depth, 0}, 4u, 4u, {shadow_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {shadow_mesh_lut, 0}, 3u, 103u, 103u, 103u, {shadow_mesh_display, 0}, {shadow_mesh_game, 0}, {shadow_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 46, 0},
    {"second layer", {shadow_mesh_picture, 0}, {shadow_mesh_model, 0}, 1, {shadow_mesh_unit, 0}, 1u, 1u, {shadow_mesh_node, 0}, {shadow_mesh_points, 0}, 9u, 4, 1, -1, {shadow_mesh_face, 0}, 71, 4, {shadow_mesh_indices, 0}, {shadow_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {shadow_mesh_kind, 0}, 0u, 0u, {shadow_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {shadow_mesh_colour, 0}, {shadow_mesh_depth, 0}, 4u, 4u, {shadow_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {shadow_mesh_lut, 0}, 3u, 103u, 103u, 103u, {shadow_mesh_display, 0}, {shadow_mesh_game, 0}, {shadow_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 46, 0},
    {"no shadow", {shadow_mesh_picture, 0}, {shadow_mesh_model, 0}, 1, {shadow_mesh_unit, 0}, 1u, 1u, {shadow_mesh_node, 0}, {shadow_mesh_points, 0}, 3u, 4, 1, -1, {shadow_mesh_face, 0}, 71, 4, {shadow_mesh_indices, 0}, {shadow_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {shadow_mesh_kind, 0}, 0u, 0u, {shadow_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {shadow_mesh_colour, 0}, {shadow_mesh_depth, 0}, 4u, 4u, {shadow_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {shadow_mesh_lut, 0}, 3u, 103u, 103u, 103u, {shadow_mesh_display, 0}, {shadow_mesh_game, 0}, {shadow_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 46, 0},
    {"half", {shadow_mesh_picture, 0}, {shadow_mesh_model, 0}, 1, {shadow_mesh_unit, 0}, 2u, 2u, {shadow_mesh_node, 0}, {shadow_mesh_points, 0}, 11u, 4, 1, -1, {shadow_mesh_face, 0}, 71, 4, {shadow_mesh_indices, 0}, {shadow_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {shadow_mesh_kind, 0}, 0u, 0u, {shadow_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {shadow_mesh_colour, 0}, {shadow_mesh_depth, 0}, 4u, 4u, {shadow_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {shadow_mesh_lut, 0}, 3u, 103u, 103u, 103u, {shadow_mesh_display, 0}, {shadow_mesh_game, 0}, {shadow_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 46, 4},
    {"third", {shadow_mesh_picture, 0}, {shadow_mesh_model, 0}, 1, {shadow_mesh_unit, 0}, 3u, 3u, {shadow_mesh_node, 0}, {shadow_mesh_points, 0}, 11u, 4, 1, -1, {shadow_mesh_face, 0}, 71, 4, {shadow_mesh_indices, 0}, {shadow_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {shadow_mesh_kind, 0}, 0u, 0u, {shadow_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {shadow_mesh_colour, 0}, {shadow_mesh_depth, 0}, 4u, 4u, {shadow_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {shadow_mesh_lut, 0}, 3u, 103u, 103u, 103u, {shadow_mesh_display, 0}, {shadow_mesh_game, 0}, {shadow_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 50, 1},
    {"reverse", {shadow_mesh_picture, 0}, {shadow_mesh_model, 0}, 1, {shadow_mesh_unit, 0}, 1u, 1u, {shadow_mesh_node, 0}, {shadow_mesh_points, 0}, 11u, 4, 1, -1, {shadow_mesh_face, 0}, 71, 4, {shadow_mesh_indices, 0}, {shadow_mesh_source, 0}, 1u, {3u, 2u, 1u, 0u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {shadow_mesh_kind, 0}, 0u, 0u, {shadow_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {shadow_mesh_colour, 0}, {shadow_mesh_depth, 0}, 4u, 4u, {shadow_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {shadow_mesh_lut, 0}, 3u, 103u, 103u, 103u, {shadow_mesh_display, 0}, {shadow_mesh_game, 0}, {shadow_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 51, 0},
    {"selection", {shadow_mesh_picture, 0}, {shadow_mesh_model, 0}, 1, {shadow_mesh_unit, 0}, 1u, 1u, {shadow_mesh_node, 0}, {shadow_mesh_points, 0}, 11u, 4, 1, 0, {shadow_mesh_face, 0}, 71, 4, {shadow_mesh_indices, 0}, {shadow_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {shadow_mesh_kind, 0}, 0u, 0u, {shadow_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {shadow_mesh_colour, 0}, {shadow_mesh_depth, 0}, 4u, 4u, {shadow_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {shadow_mesh_lut, 0}, 3u, 103u, 103u, 103u, {shadow_mesh_display, 0}, {shadow_mesh_game, 0}, {shadow_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 51, 0},
    {"low", {shadow_mesh_picture, 0}, {shadow_mesh_model, 0}, 1, {shadow_mesh_unit, 0}, 1u, 1u, {shadow_mesh_node, 0}, {shadow_mesh_points, 0}, 11u, 4, 1, -1, {shadow_mesh_face, 0}, 71, 4, {shadow_mesh_indices, 0}, {shadow_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, -131072, 131072, 131072, -131072, 131072, 131072, -131072, -196608, -196608, -131072, -196608}, {shadow_mesh_kind, 0}, 0u, 0u, {shadow_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {shadow_mesh_colour, 0}, {shadow_mesh_depth, 0}, 4u, 4u, {shadow_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {shadow_mesh_lut, 0}, 3u, 103u, 103u, 103u, {shadow_mesh_display, 0}, {shadow_mesh_game, 0}, {shadow_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 51, 25},
    {"high", {shadow_mesh_picture, 0}, {shadow_mesh_model, 0}, 1, {shadow_mesh_unit, 0}, 1u, 1u, {shadow_mesh_node, 0}, {shadow_mesh_points, 0}, 11u, 4, 1, -1, {shadow_mesh_face, 0}, 71, 4, {shadow_mesh_indices, 0}, {shadow_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {shadow_mesh_kind, 0}, 0u, 1073741824u, {shadow_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {shadow_mesh_colour, 0}, {shadow_mesh_depth, 0}, 4u, 4u, {shadow_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {shadow_mesh_lut, 0}, 3u, 103u, 103u, 103u, {shadow_mesh_display, 0}, {shadow_mesh_game, 0}, {shadow_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 76, 25},
    {"second drawn", {shadow_mesh_picture, 0}, {shadow_mesh_model, 0}, 1, {shadow_mesh_unit, 0}, 1u, 1u, {shadow_mesh_node, 0}, {shadow_mesh_points, 0}, 1u, 4, 1, -1, {shadow_mesh_face, 0}, 71, 4, {shadow_mesh_indices, 0}, {shadow_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {shadow_mesh_kind, 0}, 0u, 0u, {shadow_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {shadow_mesh_colour, 0}, {shadow_mesh_depth, 0}, 4u, 4u, {shadow_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {shadow_mesh_lut, 0}, 3u, 103u, 103u, 103u, {shadow_mesh_display, 0}, {shadow_mesh_game, 0}, {shadow_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 101, 0},
    {"shade row", {shadow_mesh_picture, 0}, {shadow_mesh_model, 0}, 1, {shadow_mesh_unit, 0}, 1u, 1u, {shadow_mesh_node, 0}, {shadow_mesh_points, 0}, 11u, 4, 1, -1, {shadow_mesh_face, 0}, 71, 4, {shadow_mesh_indices, 0}, {shadow_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {shadow_mesh_kind, 0}, 0u, 0u, {shadow_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {shadow_mesh_colour, 0}, {shadow_mesh_depth, 0}, 4u, 4u, {shadow_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {shadow_mesh_lut, 0}, 3u, 237u, 83u, 29u, {shadow_mesh_display, 0}, {shadow_mesh_game, 0}, {shadow_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 101, 25},
    {"directional", {shadow_mesh_picture, 0}, {shadow_mesh_model, 0}, 1, {shadow_mesh_unit, 0}, 1u, 1u, {shadow_mesh_node, 0}, {shadow_mesh_points, 0}, 15u, 4, 1, -1, {shadow_mesh_face, 0}, 71, 4, {shadow_mesh_indices, 0}, {shadow_mesh_source, 0}, 1u, {0u, 1u, 2u, 3u}, {-196608, 262144, 131072, 131072, 262144, 131072, 131072, 262144, -196608, -196608, 262144, -196608}, {shadow_mesh_kind, 0}, 0u, 0u, {shadow_mesh_options, 0}, {10u, 10u}, {4, 5}, 9u, {shadow_mesh_colour, 0}, {shadow_mesh_depth, 0}, 4u, 4u, {shadow_mesh_samples, 0}, {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 3u, 10u, 11u, 12u, 13u, 14u, 15u, 16u}, {shadow_mesh_lut, 0}, 3u, 237u, 83u, 29u, {shadow_mesh_display, 0}, {shadow_mesh_game, 0}, {shadow_mesh_settings, 0}, 0, 1065353216, 0, 3, 17, false, 0, false, 0, false, 0, false, 0, false, 0, 126, 25},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShadowMeshChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ShadowMeshChange shadow_mesh_changes[] = {
    {shadow_mesh_colour, 22, 0x00},
    {shadow_mesh_colour, 23, 0x00},
    {shadow_mesh_colour, 24, 0x00},
    {shadow_mesh_colour, 25, 0x00},
    {shadow_mesh_colour, 26, 0x00},
    {shadow_mesh_colour, 32, 0x00},
    {shadow_mesh_colour, 33, 0x00},
    {shadow_mesh_colour, 34, 0x00},
    {shadow_mesh_colour, 35, 0x00},
    {shadow_mesh_colour, 36, 0x00},
    {shadow_mesh_colour, 42, 0x00},
    {shadow_mesh_colour, 43, 0x00},
    {shadow_mesh_colour, 44, 0x00},
    {shadow_mesh_colour, 45, 0x00},
    {shadow_mesh_colour, 46, 0x00},
    {shadow_mesh_colour, 52, 0x00},
    {shadow_mesh_colour, 53, 0x00},
    {shadow_mesh_colour, 54, 0x00},
    {shadow_mesh_colour, 55, 0x00},
    {shadow_mesh_colour, 56, 0x00},
    {shadow_mesh_colour, 62, 0x00},
    {shadow_mesh_colour, 63, 0x00},
    {shadow_mesh_colour, 64, 0x00},
    {shadow_mesh_colour, 65, 0x00},
    {shadow_mesh_colour, 66, 0x00},
    {shadow_mesh_colour, 22, 0x00},
    {shadow_mesh_colour, 23, 0x00},
    {shadow_mesh_colour, 24, 0x00},
    {shadow_mesh_colour, 26, 0x00},
    {shadow_mesh_colour, 32, 0x00},
    {shadow_mesh_colour, 33, 0x00},
    {shadow_mesh_colour, 34, 0x00},
    {shadow_mesh_colour, 36, 0x00},
    {shadow_mesh_colour, 42, 0x00},
    {shadow_mesh_colour, 43, 0x00},
    {shadow_mesh_colour, 44, 0x00},
    {shadow_mesh_colour, 45, 0x00},
    {shadow_mesh_colour, 46, 0x00},
    {shadow_mesh_colour, 54, 0x00},
    {shadow_mesh_colour, 55, 0x00},
    {shadow_mesh_colour, 56, 0x00},
    {shadow_mesh_colour, 62, 0x00},
    {shadow_mesh_colour, 63, 0x00},
    {shadow_mesh_colour, 64, 0x00},
    {shadow_mesh_colour, 65, 0x00},
    {shadow_mesh_colour, 66, 0x00},
    {shadow_mesh_colour, 43, 0x00},
    {shadow_mesh_colour, 44, 0x00},
    {shadow_mesh_colour, 53, 0x00},
    {shadow_mesh_colour, 54, 0x00},
    {shadow_mesh_colour, 44, 0x00},
    {shadow_mesh_colour, 40, 0x00},
    {shadow_mesh_colour, 41, 0x00},
    {shadow_mesh_colour, 42, 0x00},
    {shadow_mesh_colour, 43, 0x00},
    {shadow_mesh_colour, 44, 0x00},
    {shadow_mesh_colour, 50, 0x00},
    {shadow_mesh_colour, 51, 0x00},
    {shadow_mesh_colour, 52, 0x00},
    {shadow_mesh_colour, 53, 0x00},
    {shadow_mesh_colour, 54, 0x00},
    {shadow_mesh_colour, 60, 0x00},
    {shadow_mesh_colour, 61, 0x00},
    {shadow_mesh_colour, 62, 0x00},
    {shadow_mesh_colour, 63, 0x00},
    {shadow_mesh_colour, 64, 0x00},
    {shadow_mesh_colour, 70, 0x00},
    {shadow_mesh_colour, 71, 0x00},
    {shadow_mesh_colour, 72, 0x00},
    {shadow_mesh_colour, 73, 0x00},
    {shadow_mesh_colour, 74, 0x00},
    {shadow_mesh_colour, 80, 0x00},
    {shadow_mesh_colour, 81, 0x00},
    {shadow_mesh_colour, 82, 0x00},
    {shadow_mesh_colour, 83, 0x00},
    {shadow_mesh_colour, 84, 0x00},
    {shadow_mesh_colour, 22, 0x00},
    {shadow_mesh_colour, 23, 0x00},
    {shadow_mesh_colour, 24, 0x00},
    {shadow_mesh_colour, 25, 0x00},
    {shadow_mesh_colour, 26, 0x00},
    {shadow_mesh_colour, 32, 0x00},
    {shadow_mesh_colour, 33, 0x00},
    {shadow_mesh_colour, 34, 0x00},
    {shadow_mesh_colour, 35, 0x00},
    {shadow_mesh_colour, 36, 0x00},
    {shadow_mesh_colour, 42, 0x00},
    {shadow_mesh_colour, 43, 0x00},
    {shadow_mesh_colour, 44, 0x00},
    {shadow_mesh_colour, 45, 0x00},
    {shadow_mesh_colour, 46, 0x00},
    {shadow_mesh_colour, 52, 0x00},
    {shadow_mesh_colour, 53, 0x00},
    {shadow_mesh_colour, 54, 0x00},
    {shadow_mesh_colour, 55, 0x00},
    {shadow_mesh_colour, 56, 0x00},
    {shadow_mesh_colour, 62, 0x00},
    {shadow_mesh_colour, 63, 0x00},
    {shadow_mesh_colour, 64, 0x00},
    {shadow_mesh_colour, 65, 0x00},
    {shadow_mesh_colour, 66, 0x00},
    {shadow_mesh_colour, 22, 0x00},
    {shadow_mesh_colour, 23, 0x00},
    {shadow_mesh_colour, 24, 0x00},
    {shadow_mesh_colour, 25, 0x00},
    {shadow_mesh_colour, 26, 0x00},
    {shadow_mesh_colour, 32, 0x00},
    {shadow_mesh_colour, 33, 0x00},
    {shadow_mesh_colour, 34, 0x00},
    {shadow_mesh_colour, 35, 0x00},
    {shadow_mesh_colour, 36, 0x00},
    {shadow_mesh_colour, 42, 0x00},
    {shadow_mesh_colour, 43, 0x00},
    {shadow_mesh_colour, 44, 0x00},
    {shadow_mesh_colour, 45, 0x00},
    {shadow_mesh_colour, 46, 0x00},
    {shadow_mesh_colour, 52, 0x00},
    {shadow_mesh_colour, 53, 0x00},
    {shadow_mesh_colour, 54, 0x00},
    {shadow_mesh_colour, 55, 0x00},
    {shadow_mesh_colour, 56, 0x00},
    {shadow_mesh_colour, 62, 0x00},
    {shadow_mesh_colour, 63, 0x00},
    {shadow_mesh_colour, 64, 0x00},
    {shadow_mesh_colour, 65, 0x00},
    {shadow_mesh_colour, 66, 0x00},
    {shadow_mesh_colour, 22, 0x00},
    {shadow_mesh_colour, 23, 0x00},
    {shadow_mesh_colour, 24, 0x00},
    {shadow_mesh_colour, 25, 0x00},
    {shadow_mesh_colour, 26, 0x00},
    {shadow_mesh_colour, 32, 0x00},
    {shadow_mesh_colour, 33, 0x00},
    {shadow_mesh_colour, 34, 0x00},
    {shadow_mesh_colour, 35, 0x00},
    {shadow_mesh_colour, 36, 0x00},
    {shadow_mesh_colour, 42, 0x00},
    {shadow_mesh_colour, 43, 0x00},
    {shadow_mesh_colour, 44, 0x00},
    {shadow_mesh_colour, 45, 0x00},
    {shadow_mesh_colour, 46, 0x00},
    {shadow_mesh_colour, 52, 0x00},
    {shadow_mesh_colour, 53, 0x00},
    {shadow_mesh_colour, 54, 0x00},
    {shadow_mesh_colour, 55, 0x00},
    {shadow_mesh_colour, 56, 0x00},
    {shadow_mesh_colour, 62, 0x00},
    {shadow_mesh_colour, 63, 0x00},
    {shadow_mesh_colour, 64, 0x00},
    {shadow_mesh_colour, 65, 0x00},
    {shadow_mesh_colour, 66, 0x00},
};
// End of reference cases kktgqtjhgm.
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
// Reference cases, generated: set nrjpnnvhkz, 17 cases. Do not edit by hand.
enum ReduceDepthBuffer : int8_t { reduce_depth_source, reduce_depth_target, reduce_depth_inplane, reduce_depth_outplane };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReduceDepthRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ReduceDepthCase {
    const char* name{};
    ReduceDepthRef source_ref{};
    ReduceDepthRef target_ref{};
    uint16_t source_width{};
    uint16_t source_height{};
    uint8_t source_key{};
    ReduceDepthRef source_data{};
    ReduceDepthRef source_aux{};
    uint16_t target_width{};
    uint16_t target_height{};
    uint8_t target_key{};
    ReduceDepthRef target_data{};
    ReduceDepthRef target_aux{};
    uint8_t inplane_data[32]{};
    uint8_t outplane_data[8]{};
    /// Index into reduce_depth_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ReduceDepthCase reduce_depth_cases[] = {
    {"key mask 0", {reduce_depth_source, 0}, {reduce_depth_target, 0}, 8u, 4u, 9u, {reduce_depth_inplane, 0}, {reduce_depth_inplane, 0}, 4u, 2u, 7u, {reduce_depth_outplane, 0}, {reduce_depth_outplane, 0}, {9u, 9u, 2u, 9u, 9u, 9u, 9u, 9u, 9u, 9u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, 0, 8},
    {"key mask 1", {reduce_depth_source, 0}, {reduce_depth_target, 0}, 8u, 4u, 9u, {reduce_depth_inplane, 0}, {reduce_depth_inplane, 0}, 4u, 2u, 7u, {reduce_depth_outplane, 0}, {reduce_depth_outplane, 0}, {1u, 9u, 2u, 9u, 9u, 9u, 9u, 9u, 9u, 9u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, 8, 8},
    {"key mask 2", {reduce_depth_source, 0}, {reduce_depth_target, 0}, 8u, 4u, 9u, {reduce_depth_inplane, 0}, {reduce_depth_inplane, 0}, 4u, 2u, 7u, {reduce_depth_outplane, 0}, {reduce_depth_outplane, 0}, {9u, 2u, 2u, 9u, 9u, 9u, 9u, 9u, 9u, 9u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, 16, 8},
    {"key mask 3", {reduce_depth_source, 0}, {reduce_depth_target, 0}, 8u, 4u, 9u, {reduce_depth_inplane, 0}, {reduce_depth_inplane, 0}, 4u, 2u, 7u, {reduce_depth_outplane, 0}, {reduce_depth_outplane, 0}, {1u, 2u, 2u, 9u, 9u, 9u, 9u, 9u, 9u, 9u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, 24, 8},
    {"key mask 4", {reduce_depth_source, 0}, {reduce_depth_target, 0}, 8u, 4u, 9u, {reduce_depth_inplane, 0}, {reduce_depth_inplane, 0}, 4u, 2u, 7u, {reduce_depth_outplane, 0}, {reduce_depth_outplane, 0}, {9u, 9u, 2u, 9u, 9u, 9u, 9u, 9u, 3u, 9u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, 32, 8},
    {"key mask 5", {reduce_depth_source, 0}, {reduce_depth_target, 0}, 8u, 4u, 9u, {reduce_depth_inplane, 0}, {reduce_depth_inplane, 0}, 4u, 2u, 7u, {reduce_depth_outplane, 0}, {reduce_depth_outplane, 0}, {1u, 9u, 2u, 9u, 9u, 9u, 9u, 9u, 3u, 9u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, 40, 8},
    {"key mask 6", {reduce_depth_source, 0}, {reduce_depth_target, 0}, 8u, 4u, 9u, {reduce_depth_inplane, 0}, {reduce_depth_inplane, 0}, 4u, 2u, 7u, {reduce_depth_outplane, 0}, {reduce_depth_outplane, 0}, {9u, 2u, 2u, 9u, 9u, 9u, 9u, 9u, 3u, 9u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, 48, 8},
    {"key mask 7", {reduce_depth_source, 0}, {reduce_depth_target, 0}, 8u, 4u, 9u, {reduce_depth_inplane, 0}, {reduce_depth_inplane, 0}, 4u, 2u, 7u, {reduce_depth_outplane, 0}, {reduce_depth_outplane, 0}, {1u, 2u, 2u, 9u, 9u, 9u, 9u, 9u, 3u, 9u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, 56, 8},
    {"key mask 8", {reduce_depth_source, 0}, {reduce_depth_target, 0}, 8u, 4u, 9u, {reduce_depth_inplane, 0}, {reduce_depth_inplane, 0}, 4u, 2u, 7u, {reduce_depth_outplane, 0}, {reduce_depth_outplane, 0}, {9u, 9u, 2u, 9u, 9u, 9u, 9u, 9u, 9u, 4u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, 64, 8},
    {"key mask 9", {reduce_depth_source, 0}, {reduce_depth_target, 0}, 8u, 4u, 9u, {reduce_depth_inplane, 0}, {reduce_depth_inplane, 0}, 4u, 2u, 7u, {reduce_depth_outplane, 0}, {reduce_depth_outplane, 0}, {1u, 9u, 2u, 9u, 9u, 9u, 9u, 9u, 9u, 4u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, 72, 8},
    {"key mask 10", {reduce_depth_source, 0}, {reduce_depth_target, 0}, 8u, 4u, 9u, {reduce_depth_inplane, 0}, {reduce_depth_inplane, 0}, 4u, 2u, 7u, {reduce_depth_outplane, 0}, {reduce_depth_outplane, 0}, {9u, 2u, 2u, 9u, 9u, 9u, 9u, 9u, 9u, 4u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, 80, 8},
    {"key mask 11", {reduce_depth_source, 0}, {reduce_depth_target, 0}, 8u, 4u, 9u, {reduce_depth_inplane, 0}, {reduce_depth_inplane, 0}, 4u, 2u, 7u, {reduce_depth_outplane, 0}, {reduce_depth_outplane, 0}, {1u, 2u, 2u, 9u, 9u, 9u, 9u, 9u, 9u, 4u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, 88, 8},
    {"key mask 12", {reduce_depth_source, 0}, {reduce_depth_target, 0}, 8u, 4u, 9u, {reduce_depth_inplane, 0}, {reduce_depth_inplane, 0}, 4u, 2u, 7u, {reduce_depth_outplane, 0}, {reduce_depth_outplane, 0}, {9u, 9u, 2u, 9u, 9u, 9u, 9u, 9u, 3u, 4u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, 96, 8},
    {"key mask 13", {reduce_depth_source, 0}, {reduce_depth_target, 0}, 8u, 4u, 9u, {reduce_depth_inplane, 0}, {reduce_depth_inplane, 0}, 4u, 2u, 7u, {reduce_depth_outplane, 0}, {reduce_depth_outplane, 0}, {1u, 9u, 2u, 9u, 9u, 9u, 9u, 9u, 3u, 4u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, 104, 8},
    {"key mask 14", {reduce_depth_source, 0}, {reduce_depth_target, 0}, 8u, 4u, 9u, {reduce_depth_inplane, 0}, {reduce_depth_inplane, 0}, 4u, 2u, 7u, {reduce_depth_outplane, 0}, {reduce_depth_outplane, 0}, {9u, 2u, 2u, 9u, 9u, 9u, 9u, 9u, 3u, 4u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, 112, 8},
    {"key mask 15", {reduce_depth_source, 0}, {reduce_depth_target, 0}, 8u, 4u, 9u, {reduce_depth_inplane, 0}, {reduce_depth_inplane, 0}, 4u, 2u, 7u, {reduce_depth_outplane, 0}, {reduce_depth_outplane, 0}, {1u, 2u, 2u, 9u, 9u, 9u, 9u, 9u, 3u, 4u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, 120, 8},
    {"no depth", {reduce_depth_source, 0}, {reduce_depth_target, 0}, 8u, 4u, 9u, {reduce_depth_inplane, 0}, {reduce_depth_inplane, 0}, 4u, 2u, 7u, {reduce_depth_outplane, 0}, {-1, 0}, {9u, 9u, 2u, 9u, 9u, 9u, 9u, 9u, 9u, 9u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, 128, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReduceDepthChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ReduceDepthChange reduce_depth_changes[] = {
    {reduce_depth_outplane, 0, 0x09},
    {reduce_depth_outplane, 1, 0x02},
    {reduce_depth_outplane, 2, 0x09},
    {reduce_depth_outplane, 3, 0x09},
    {reduce_depth_outplane, 4, 0x00},
    {reduce_depth_outplane, 5, 0x02},
    {reduce_depth_outplane, 6, 0x04},
    {reduce_depth_outplane, 7, 0x06},
    {reduce_depth_outplane, 0, 0x01},
    {reduce_depth_outplane, 1, 0x02},
    {reduce_depth_outplane, 2, 0x09},
    {reduce_depth_outplane, 3, 0x09},
    {reduce_depth_outplane, 4, 0x00},
    {reduce_depth_outplane, 5, 0x02},
    {reduce_depth_outplane, 6, 0x04},
    {reduce_depth_outplane, 7, 0x06},
    {reduce_depth_outplane, 0, 0x09},
    {reduce_depth_outplane, 1, 0x02},
    {reduce_depth_outplane, 2, 0x09},
    {reduce_depth_outplane, 3, 0x09},
    {reduce_depth_outplane, 4, 0x00},
    {reduce_depth_outplane, 5, 0x02},
    {reduce_depth_outplane, 6, 0x04},
    {reduce_depth_outplane, 7, 0x06},
    {reduce_depth_outplane, 0, 0x01},
    {reduce_depth_outplane, 1, 0x02},
    {reduce_depth_outplane, 2, 0x09},
    {reduce_depth_outplane, 3, 0x09},
    {reduce_depth_outplane, 4, 0x00},
    {reduce_depth_outplane, 5, 0x02},
    {reduce_depth_outplane, 6, 0x04},
    {reduce_depth_outplane, 7, 0x06},
    {reduce_depth_outplane, 0, 0x09},
    {reduce_depth_outplane, 1, 0x02},
    {reduce_depth_outplane, 2, 0x09},
    {reduce_depth_outplane, 3, 0x09},
    {reduce_depth_outplane, 4, 0x00},
    {reduce_depth_outplane, 5, 0x02},
    {reduce_depth_outplane, 6, 0x04},
    {reduce_depth_outplane, 7, 0x06},
    {reduce_depth_outplane, 0, 0x01},
    {reduce_depth_outplane, 1, 0x02},
    {reduce_depth_outplane, 2, 0x09},
    {reduce_depth_outplane, 3, 0x09},
    {reduce_depth_outplane, 4, 0x00},
    {reduce_depth_outplane, 5, 0x02},
    {reduce_depth_outplane, 6, 0x04},
    {reduce_depth_outplane, 7, 0x06},
    {reduce_depth_outplane, 0, 0x09},
    {reduce_depth_outplane, 1, 0x02},
    {reduce_depth_outplane, 2, 0x09},
    {reduce_depth_outplane, 3, 0x09},
    {reduce_depth_outplane, 4, 0x00},
    {reduce_depth_outplane, 5, 0x02},
    {reduce_depth_outplane, 6, 0x04},
    {reduce_depth_outplane, 7, 0x06},
    {reduce_depth_outplane, 0, 0x01},
    {reduce_depth_outplane, 1, 0x02},
    {reduce_depth_outplane, 2, 0x09},
    {reduce_depth_outplane, 3, 0x09},
    {reduce_depth_outplane, 4, 0x00},
    {reduce_depth_outplane, 5, 0x02},
    {reduce_depth_outplane, 6, 0x04},
    {reduce_depth_outplane, 7, 0x06},
    {reduce_depth_outplane, 0, 0x09},
    {reduce_depth_outplane, 1, 0x02},
    {reduce_depth_outplane, 2, 0x09},
    {reduce_depth_outplane, 3, 0x09},
    {reduce_depth_outplane, 4, 0x00},
    {reduce_depth_outplane, 5, 0x02},
    {reduce_depth_outplane, 6, 0x04},
    {reduce_depth_outplane, 7, 0x06},
    {reduce_depth_outplane, 0, 0x01},
    {reduce_depth_outplane, 1, 0x02},
    {reduce_depth_outplane, 2, 0x09},
    {reduce_depth_outplane, 3, 0x09},
    {reduce_depth_outplane, 4, 0x00},
    {reduce_depth_outplane, 5, 0x02},
    {reduce_depth_outplane, 6, 0x04},
    {reduce_depth_outplane, 7, 0x06},
    {reduce_depth_outplane, 0, 0x09},
    {reduce_depth_outplane, 1, 0x02},
    {reduce_depth_outplane, 2, 0x09},
    {reduce_depth_outplane, 3, 0x09},
    {reduce_depth_outplane, 4, 0x00},
    {reduce_depth_outplane, 5, 0x02},
    {reduce_depth_outplane, 6, 0x04},
    {reduce_depth_outplane, 7, 0x06},
    {reduce_depth_outplane, 0, 0x01},
    {reduce_depth_outplane, 1, 0x02},
    {reduce_depth_outplane, 2, 0x09},
    {reduce_depth_outplane, 3, 0x09},
    {reduce_depth_outplane, 4, 0x00},
    {reduce_depth_outplane, 5, 0x02},
    {reduce_depth_outplane, 6, 0x04},
    {reduce_depth_outplane, 7, 0x06},
    {reduce_depth_outplane, 0, 0x09},
    {reduce_depth_outplane, 1, 0x02},
    {reduce_depth_outplane, 2, 0x09},
    {reduce_depth_outplane, 3, 0x09},
    {reduce_depth_outplane, 4, 0x00},
    {reduce_depth_outplane, 5, 0x02},
    {reduce_depth_outplane, 6, 0x04},
    {reduce_depth_outplane, 7, 0x06},
    {reduce_depth_outplane, 0, 0x01},
    {reduce_depth_outplane, 1, 0x02},
    {reduce_depth_outplane, 2, 0x09},
    {reduce_depth_outplane, 3, 0x09},
    {reduce_depth_outplane, 4, 0x00},
    {reduce_depth_outplane, 5, 0x02},
    {reduce_depth_outplane, 6, 0x04},
    {reduce_depth_outplane, 7, 0x06},
    {reduce_depth_outplane, 0, 0x09},
    {reduce_depth_outplane, 1, 0x02},
    {reduce_depth_outplane, 2, 0x09},
    {reduce_depth_outplane, 3, 0x09},
    {reduce_depth_outplane, 4, 0x00},
    {reduce_depth_outplane, 5, 0x02},
    {reduce_depth_outplane, 6, 0x04},
    {reduce_depth_outplane, 7, 0x06},
    {reduce_depth_outplane, 0, 0x01},
    {reduce_depth_outplane, 1, 0x02},
    {reduce_depth_outplane, 2, 0x09},
    {reduce_depth_outplane, 3, 0x09},
    {reduce_depth_outplane, 4, 0x00},
    {reduce_depth_outplane, 5, 0x02},
    {reduce_depth_outplane, 6, 0x04},
    {reduce_depth_outplane, 7, 0x06},
};
// End of reference cases nrjpnnvhkz.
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
