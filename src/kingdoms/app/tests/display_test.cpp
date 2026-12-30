// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_display.hpp"
#include "match_radar.hpp"
#include "terrain.hpp"
#include "oa/app/shell/battle_renderer.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/kingdoms/present/effects/world_effects.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <memory>
#include <span>
#include <sstream>
#include <utility>
#include <vector>

namespace {
// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/app/tests/cases/display_test.txt"};

enum HealthTextureBuffer : int8_t { health_texture_device, health_texture_game, health_texture_pixels, health_texture_frames };

struct HealthTextureCase {
    const char* name{};
    /// Bit pattern.
    uint32_t game_scale{};
    uint32_t game_texture{};
    oa::test::Ref match{};
    /// Index into health_texture_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into health_texture_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HealthTextureCalled : uint8_t { health_texture_calls_holder, health_texture_calls_acquire, health_texture_calls_release, health_texture_calls_pass, health_texture_calls_state, health_texture_calls_indexed, health_texture_calls_size, health_texture_calls_upload, health_texture_calls_key, health_texture_calls_palette, health_texture_calls_buffer, health_texture_calls_surface, health_texture_calls_taf, health_texture_calls_gaf, health_texture_calls_sequence, health_texture_calls_weapon, health_texture_calls_dimensions, health_texture_calls_files, health_texture_calls_release_buffer };

inline const auto& health_texture_cases = reference_file.cases<HealthTextureCase, 1>("health_texture");
inline const auto& health_texture_changes = reference_file.changes<6338>("health_texture");
inline const auto& health_texture_calls = reference_file.calls<HealthTextureCalled, 7, 84>("health_texture");

enum PlayfieldContainsBuffer : int8_t { playfield_contains_rect };

struct PlayfieldContainsCase {
    const char* name{};
    oa::test::Ref box{};
    int32_t x{};
    int32_t y{};
    int32_t rect_left{};
    int32_t rect_top{};
    int32_t rect_right{};
    int32_t rect_bottom{};
    int32_t result{};
};

inline const auto& playfield_contains_cases = reference_file.cases<PlayfieldContainsCase, 10>("playfield_contains");

// clang-format on

// clang-format off
enum DisplayTakeBuffer : int8_t { display_take_holder };

struct DisplayTakeCase {
    oa::test::Ref self{};
    int32_t holder_flag{};
    int32_t holder_uses{};
    uint32_t holder_device{};
    uint32_t critical{};
    uint32_t result{};
    bool critical_written{};
    uint32_t critical_after{};
    /// Index into display_take_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into display_take_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DisplayTakeCalled : uint8_t { display_take_calls_mutex };

inline const auto& display_take_cases = reference_file.cases<DisplayTakeCase, 7>("display_take");
inline const auto& display_take_changes = reference_file.changes<15>("display_take");
inline const auto& display_take_calls = reference_file.calls<DisplayTakeCalled, 1, 7>("display_take");

enum DisplayDropBuffer : int8_t { display_drop_holder };

struct DisplayDropCase {
    oa::test::Ref self{};
    int32_t holder_flag{};
    int32_t holder_uses{};
    uint32_t holder_device{};
    uint32_t critical{};
    bool critical_written{};
    uint32_t critical_after{};
    /// Index into display_drop_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into display_drop_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DisplayDropCalled : uint8_t { display_drop_calls_mutex };

inline const auto& display_drop_cases = reference_file.cases<DisplayDropCase, 7>("display_drop");
inline const auto& display_drop_changes = reference_file.changes<17>("display_drop");
inline const auto& display_drop_calls = reference_file.calls<DisplayDropCalled, 1, 7>("display_drop");

enum FrameDragBuffer : int8_t { frame_drag_drag };

struct FrameDragCase {
    oa::test::Ref drag_ref{};
    int32_t drag_x{};
    int32_t drag_y{};
    int32_t drag_end_x{};
    int32_t drag_end_y{};
    uint8_t drag_down{};
    /// Index into frame_drag_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FrameDragCalled : uint8_t { frame_drag_calls_solid, frame_drag_calls_line };

inline const auto& frame_drag_cases = reference_file.cases<FrameDragCase, 4>("frame_drag");
inline const auto& frame_drag_calls = reference_file.calls<FrameDragCalled, 5, 6>("frame_drag");

enum UploadFrameBuffer : int8_t { upload_frame_game, upload_frame_config, upload_frame_device, upload_frame_table, upload_frame_file, upload_frame_source, upload_frame_loaded, upload_frame_frames, upload_frame_pixels, upload_frame_temporary, upload_frame_textures, upload_frame_archive, upload_frame_sequence };

struct UploadFrameCase {
    oa::test::Ref picture{};
    oa::test::Ref game_settings{};
    oa::test::Ref game_temporary{};
    int32_t config_memory{};
    oa::test::Ref device_dispatch{};
    uint16_t source_count{};
    oa::test::Ref source_sequence{};
    uint16_t loaded_frame_count{};
    oa::test::Ref loaded_frame0{};
    uint16_t loaded_duration0{};
    oa::test::Ref loaded_frame1{};
    uint16_t loaded_duration1{};
    oa::test::Ref loaded_frame2{};
    uint16_t loaded_duration2{};
    uint16_t frames_width0{};
    uint16_t frames_height0{};
    oa::test::Ref frames_pixels0{};
    uint16_t frames_width1{};
    uint16_t frames_height1{};
    oa::test::Ref frames_pixels1{};
    uint16_t frames_width2{};
    uint16_t frames_height2{};
    oa::test::Ref frames_pixels2{};
    uint8_t pixels_bytes_in[32]{};
    uint16_t sequence_output{};
    oa::test::Ref world{};
    oa::test::Ref result{};
    /// Index into upload_frame_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into upload_frame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum UploadFrameCalled : uint8_t { upload_frame_calls_hold, upload_frame_calls_renderer, upload_frame_calls_supports, upload_frame_calls_open, upload_frame_calls_size, upload_frame_calls_texture, upload_frame_calls_surface, upload_frame_calls_allocate, upload_frame_calls_free, upload_frame_calls_release };

inline const auto& upload_frame_cases = reference_file.cases<UploadFrameCase, 8>("upload_frame");
inline const auto& upload_frame_changes = reference_file.changes<290>("upload_frame");
inline const auto& upload_frame_calls = reference_file.calls<UploadFrameCalled, 7, 96>("upload_frame");

enum LayerTextureBuffer : int8_t { layer_texture_device, layer_texture_holder, layer_texture_layer };

struct LayerTextureCase {
    const char* name{};
    oa::test::Ref owner{};
    uint32_t palette{};
    uint32_t mode{};
    uint32_t layer_handle{};
    int32_t layer_width{};
    int32_t layer_height{};
    int32_t layer_uploaded_width{};
    int32_t layer_uploaded_height{};
    uint32_t layer_pixels{};
    uint32_t layer_uploaded_pixels{};
    uint32_t layer_uploaded_palette{};
    /// Index into layer_texture_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into layer_texture_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LayerTextureCalled : uint8_t { layer_texture_calls_holder, layer_texture_calls_enter, layer_texture_calls_leave, layer_texture_calls_bind, layer_texture_calls_touch, layer_texture_calls_ramp, layer_texture_calls_drop };

inline const auto& layer_texture_cases = reference_file.cases<LayerTextureCase, 16>("layer_texture");
inline const auto& layer_texture_changes = reference_file.changes<16>("layer_texture");
inline const auto& layer_texture_calls = reference_file.calls<LayerTextureCalled, 6, 89>("layer_texture");

// clang-format on

void check_model_layers() {
    using namespace oa::kingdoms;
    for (const auto& c : layer_texture_cases) {
        app::MatchRadar pictures;
        app::MatchSoftware screen(24, 24, pictures.access());
        KingdomsModelLayer layer{};
        layer.texture_width = c.layer_width;
        layer.texture_height = c.layer_height;
        layer.pixels = c.layer_pixels;
        layer.uploaded_width = c.layer_uploaded_width;
        layer.uploaded_height = c.layer_uploaded_height;
        layer.uploaded_pixels = c.layer_uploaded_pixels;
        layer.uploaded_palette = c.layer_uploaded_palette;
        if (c.layer_handle) {
            layer.resource = screen.backend.bind_surface(
                6,
                layer.uploaded_width,
                layer.uploaded_height,
                layer.uploaded_pixels,
                layer.uploaded_palette
            );
            OA_CHECK(layer.resource == c.layer_handle);
        }
        auto expected = std::bit_cast<std::array<uint8_t, sizeof(layer)>>(layer);
        for (const auto& change :
             std::span{layer_texture_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == layer_texture_layer);
            expected.at(change.offset) = change.value;
        }
        const auto calls = std::span{layer_texture_calls}.subspan(c.first_call, c.call_count);
        OA_CHECK(
            calls[0].called == layer_texture_calls_holder &&
            calls[1].called == layer_texture_calls_enter
        );
        OA_CHECK(
            calls[calls.size() - 2].called == layer_texture_calls_holder &&
            calls.back().called == layer_texture_calls_leave
        );
        static_cast<void>(screen.acquire());
        const auto changes = screen.counts.changed;
        screen.bind_model_layer(layer, c.palette, static_cast<uint8_t>(c.mode));
        OA_CHECK(screen.holder.use_count == 1 && screen.holder.flag == 1);
        OA_CHECK(std::bit_cast<decltype(expected)>(layer) == expected);
        OA_CHECK(screen.counts.textures == 1);
        const auto& texture = screen.texture(layer.resource);
        OA_CHECK(texture.owns_pixels == 0);
        int touched = 0;
        for (const auto& call : calls.subspan(2, calls.size() - 4)) {
            const auto* args = call.arguments;
            OA_CHECK(args[0].buffer == layer_texture_device);
            switch (call.called) {
            case layer_texture_calls_touch:
                ++touched;
                OA_CHECK(layer.resource == args[1].offset);
                break;
            case layer_texture_calls_ramp:
                OA_CHECK(layer.resource == args[1].offset && texture.palette == args[2].offset);
                break;
            case layer_texture_calls_drop:
                OA_CHECK(
                    args[1].buffer == layer_texture_layer &&
                    args[1].offset == offsetof(KingdomsModelLayer, resource)
                );
                break;
            case layer_texture_calls_bind:
                OA_CHECK(
                    texture.format == args[1].offset && texture.width == args[2].offset &&
                    texture.height == args[3].offset
                );
                OA_CHECK((texture.indices ? texture.indices : texture.samples) == args[4].offset);
                OA_CHECK(texture.palette == args[5].offset && layer.resource == call.result.offset);
                break;
            default:
                OA_CHECK(false);
            }
        }
        OA_CHECK(screen.counts.changed == changes + touched);
        screen.leave();
        auto handle = layer.resource;
        screen.backend.release_surface(handle);
        OA_CHECK(!handle && !screen.counts.textures && !screen.counts.bytes);
    }
}

// clang-format off
enum IndexedSceneBuffer : int8_t { indexed_scene_device, indexed_scene_holder, indexed_scene_frame, indexed_scene_binding };

struct IndexedSceneCase {
    const char* name{};
    oa::test::Ref pic{};
    int32_t x{};
    int32_t y{};
    int32_t shadow{};
    int32_t fade{};
    int32_t alpha{};
    uint16_t frame_w{};
    uint16_t frame_h{};
    int16_t frame_dx{};
    int16_t frame_dy{};
    uint8_t frame_encoding{};
    uint8_t frame_count{};
    uint8_t frame_mode{};
    oa::test::Ref frame_binding{};
    oa::test::Ref frame_list{};
    uint32_t binding_handle{};
    int32_t binding_w{};
    int32_t binding_h{};
    oa::test::Ref binding_source{};
    /// Index into indexed_scene_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum IndexedSceneCalled : uint8_t { indexed_scene_calls_holder, indexed_scene_calls_enter, indexed_scene_calls_state, indexed_scene_calls_leave, indexed_scene_calls_sprite };

inline const auto& indexed_scene_cases = reference_file.cases<IndexedSceneCase, 3>("indexed_scene");
inline const auto& indexed_scene_calls = reference_file.calls<IndexedSceneCalled, 3, 21>("indexed_scene");

// clang-format on

/// The covered black, hole and covered key share one compressed row.
oa::formats::gaf::Frame indexed_frame(const IndexedSceneCase& c) {
    oa::formats::gaf::Frame cel{};
    cel.width = c.frame_w;
    cel.height = c.frame_h;
    cel.origin_x = c.frame_dx;
    cel.origin_y = c.frame_dy;
    cel.pixel_format = oa::formats::gaf::PixelFormat::index8_rows;
    cel.transparency_index = 1;
    cel.pixels = {0, 1, 1, 2, 1, 1, 2, 0};
    cel.coverage = {1, 0, 1, 1, 0, 0, 1, 1};
    return cel;
}

/// A profile that colours every picture by one ramp.
struct TestColours {
    std::array<uint16_t, 256> ramp{};
    std::array<uint8_t, 1024> palette{};
    oa::present::GameRenderProfile rules{};

    TestColours() {
        ramp[1] = 0x4210;
        ramp[2] = 0x7fff;
        for (std::size_t i = 0; i < ramp.size(); ++i) {
            const auto shown = oa::kingdoms::present::scene::widen_sample(ramp[i]);
            std::copy(shown.begin(), shown.end(), palette.begin() + static_cast<int>(i * 4));
        }
        rules.context = this;
        rules.colours = [](void* context, oa::present::PictureUse, uint8_t) {
            oa::present::ColourTables tables{};
            tables.palette = static_cast<TestColours*>(context)->palette;
            return tables;
        };
    }

    TestColours(const TestColours&) = delete;
    TestColours& operator=(const TestColours&) = delete;
};

/// The view's one square as a terrain source over the display's own texture.
struct TestGround {
    oa::kingdoms::app::MatchSoftware& display;
    const oa::kingdoms::ui::hud::BattleView& view;
    oa::kingdoms::present::scene::TerrainBinding binding{};
    oa::present::scene::TerrainSource source{};

    TestGround(
        oa::kingdoms::app::MatchSoftware& screen,
        const oa::kingdoms::ui::hud::BattleView& shown,
        oa::present::GameRenderProfile& rules
    )
        : display(screen), view(shown) {
        binding.squares = view.texels;
        binding.columns = binding.rows = 1;
        binding.sections = 1;
        binding.context = this;
        binding.section = [](void* context, uint32_t section) -> const uint8_t* {
            const auto& self = *static_cast<const TestGround*>(context);
            const auto& access = self.display.backend.hooks.pixels;
            return access.resolve(
                access.context, self.display.texture(self.view.tiles[section].texture).indices
            );
        };
        oa::kingdoms::present::scene::bind_terrain_source(source, binding);
        source.picture_side = 32;
        rules.terrain = &source;
    }

    TestGround(const TestGround&) = delete;
    TestGround& operator=(const TestGround&) = delete;
};

/// Check the recorded scene submission and the coverage of its decoded material.
void check_indexed_scene() {
    using namespace oa::kingdoms;
    namespace scene = present::scene;
    using oa::present::PictureUse;
    using oa::present::scene::DrawKind;
    const TestColours colours;
    const auto& ramp = colours.ramp;
    for (const auto& c : indexed_scene_cases) {
        app::MatchRadar pictures;
        auto cel = indexed_frame(c);
        app::MatchSoftware screen(12, 8, pictures.access());
        screen.profile = &colours.rules;
        const auto& picture = screen.bind_indexed(cel, PictureUse::effect);
        OA_CHECK(picture.encoding == c.frame_encoding);
        OA_CHECK(&screen.bind_indexed(cel, {}) == &picture);
        OA_CHECK(screen.counts.textures == 1);
        const auto& binding = screen.animations.at(&cel).binding;
        OA_CHECK(binding.width == c.binding_w && binding.height == c.binding_h);
        OA_CHECK(binding.handle == c.binding_handle && !binding.source);
        screen.record.sample_key = 0x2222;
        // The same picture as one of the effects both games draw: the shared
        // effect draws append it.
        scene::SpriteRequest effect{
            {c.x, c.y}, static_cast<uint8_t>(c.shadow), c.fade, static_cast<uint32_t>(c.alpha), 0
        };
        effect.effect = true;
        screen.begin_picture(true);
        screen.draw_animation(cel, effect);
        const auto shared_draws = screen.world.draws;
        const auto shared_sprites = screen.world.sprites;
        screen.begin_picture(true);
        screen.draw_animation(
            cel,
            {{c.x, c.y}, static_cast<uint8_t>(c.shadow), c.fade, static_cast<uint32_t>(c.alpha), 0}
        );
        OA_CHECK(screen.record.sample_key == 0x2222);
        const auto calls = std::span{indexed_scene_calls}.subspan(c.first_call, c.call_count);
        OA_CHECK(
            calls.size() == 7 && calls[0].called == indexed_scene_calls_holder &&
            calls[1].called == indexed_scene_calls_enter &&
            calls[2].called == indexed_scene_calls_state &&
            calls[3].called == indexed_scene_calls_state &&
            calls[4].called == indexed_scene_calls_sprite &&
            calls[5].called == indexed_scene_calls_holder &&
            calls[6].called == indexed_scene_calls_leave
        );
        OA_CHECK(!screen.holder.use_count && !screen.holder.flag);
        OA_CHECK(screen.world.draws.size() == 1 && screen.world.sprites.size() == 1);
        if (screen.world.draws.size() != 1 || screen.world.sprites.size() != 1)
            continue;
        const auto state = calls[3].arguments[1].offset;
        const auto& sprite = screen.world.sprites.front();
        OA_CHECK(scene::leaf_of(sprite).bound == &picture);
        OA_CHECK(binding.handle == calls[4].arguments[1].offset);
        OA_CHECK((screen.record.key_enabled != 0) == (calls[2].arguments[1].offset == 8));
        OA_CHECK(
            screen.world.draws.front().kind ==
            (state == 5 ? DrawKind::blended_sprite : DrawKind::sprite)
        );
        OA_CHECK(sprite.terrain_decal == (state != 4));
        OA_CHECK(sprite.opacity.has_value() == (state == 6));
        OA_CHECK(!sprite.opacity || *sprite.opacity == c.alpha);
        OA_CHECK(sprite.place.x == c.x && sprite.place.y == c.y);
        OA_CHECK(sprite.use == PictureUse::effect && !sprite.packed && sprite.frame);
        if (sprite.frame)
            OA_CHECK(
                sprite.frame->pixels == cel.pixels && sprite.frame->coverage == cel.coverage &&
                sprite.frame->origin_x == c.frame_dx && sprite.frame->origin_y == c.frame_dy
            );
        // What the program's states say of the picture, the shared draw wrote too.
        OA_CHECK(shared_draws.size() == 1 && shared_sprites.size() == 1);
        if (shared_draws.size() == 1 && shared_sprites.size() == 1) {
            const auto& shared = shared_sprites.front();
            OA_CHECK(
                shared_draws.front().kind ==
                (state == 5 ? DrawKind::blended_sprite : DrawKind::sprite)
            );
            OA_CHECK(shared.terrain_decal == (state != 4));
            OA_CHECK(shared.opacity.has_value() == (state == 6));
            OA_CHECK(!shared.opacity || *shared.opacity == c.alpha);
            OA_CHECK(shared.place.x == c.x && shared.place.y == c.y);
            OA_CHECK(shared.use == PictureUse::effect && !shared.packed);
            OA_CHECK(shared.frame == sprite.frame && shared.key == sprite.key);
            OA_CHECK(shared.world_position && sprite.world_position);
            if (shared.world_position && sprite.world_position)
                OA_CHECK(
                    shared.world_position->x == sprite.world_position->x &&
                    shared.world_position->y == sprite.world_position->y &&
                    shared.world_position->z == sprite.world_position->z
                );
        }
        std::fill_n(screen.frame.pixels(), screen.frame.pixel_count(), uint16_t{0x2222});
        scene::replay_draws(screen.world, 0, 1, screen.backend, screen.device_pictures());
        OA_CHECK(screen.record.sample_key == 0x2222);
        if (state == 4) {
            const auto* start = screen.frame.pixels() + (c.y - c.frame_dy) * screen.frame.stride() +
                                c.x - c.frame_dx;
            OA_CHECK(
                start[0] == ramp[0] && start[1] == 0x2222 && start[2] == ramp[1] &&
                start[3] == ramp[2]
            );
            oa::formats::gaf::Frame composite{};
            composite.layers = {cel, cel};
            composite.layer_count = 2;
            composite.layers.back().special_render_flag = 1;
            screen.begin_picture(true);
            screen.draw_animation(composite, {{c.x, c.y}, 0, 0, 0, 0}, PictureUse::effect);
            const auto& draws = screen.world.draws;
            const auto& sprites = screen.world.sprites;
            OA_CHECK(draws.size() == composite.layer_count && sprites.size() == draws.size());
            if (sprites.size() != composite.layer_count)
                continue;
            // Only the keyed body rises with the camera. The special layer
            // stays blended into the ground in its original draw order.
            OA_CHECK(!sprites.front().terrain_decal && sprites.back().terrain_decal);
            OA_CHECK(sprites.front().place.y == c.y);
            OA_CHECK(sprites.front().world_position && sprites.front().world_position->y == 0);
            OA_CHECK(
                draws.front().kind == DrawKind::sprite &&
                draws.back().kind == DrawKind::blended_sprite
            );
            OA_CHECK(sprites.front().key != sprites.back().key);
            OA_CHECK(!screen.holder.use_count && !screen.holder.flag);
            // A tree's fading body and the flames on it stand as it does, and
            // its shadow lies on the ground at its foot.
            constexpr int32_t elevation = 24;
            const present::scene::SpriteRequest body{
                .at = {c.x, c.y}, .elevation = elevation, .attached = true, .scenery = true
            };
            auto flame = body, fading = body, shadow = body, dark_shadow = body;
            flame.shadow = 1;
            fading.fade = 1;
            fading.alpha = 100;
            shadow.shadow = 1;
            shadow.lies = dark_shadow.lies = true;
            for (const auto& request : {body, flame, fading, shadow, dark_shadow}) {
                screen.begin_picture(true);
                screen.draw_animation(indexed_frame(c), request, PictureUse::feature);
                OA_CHECK(screen.world.sprites.size() == 1);
                if (screen.world.sprites.size() != 1)
                    continue;
                const auto& drawn = screen.world.sprites.front();
                OA_CHECK(drawn.grounded && drawn.terrain_decal == request.lies);
                OA_CHECK(drawn.world_position && drawn.world_position->y >> 16 == elevation);
            }
        }
    }
}

/// The sign beside a chat message covers the battlefield with its black too.
/// A zero word of the frame is a hole, so the black in it carries bit 15.
void check_message_logo() {
    using namespace oa::kingdoms;
    const TestColours colours;
    app::MatchRadar pictures;
    app::MatchSoftware screen(8, 4, pictures.access());
    screen.profile = &colours.rules;

    struct Sign {
        app::MatchSoftware& screen;
        oa::formats::gaf::Frame cel{};
        KingdomsPlayerInfo info{};
    } sign{screen};

    sign.cel.width = 3;
    sign.cel.height = 1;
    sign.cel.pixels = {0, 2, 0};
    sign.cel.coverage = {1, 1, 0};

    ui::hud::LogoHooks hooks{};
    hooks.context = &sign;
    hooks.info = [](void* context, oa_ref32) -> const KingdomsPlayerInfo& {
        return static_cast<Sign*>(context)->info;
    };
    hooks.frame = [](void* context, oa_ref32, int32_t) -> const present::core::Picture* {
        auto& shown = *static_cast<Sign*>(context);
        return &shown.screen.bind_indexed(shown.cel, oa::present::PictureUse::logo);
    };
    hooks.texture = [](void* context, oa_ref32) {
        const auto& shown = *static_cast<Sign*>(context);
        return shown.screen.animations.at(&shown.cel).binding.handle;
    };
    hooks.mode = [](void*, oa_ref32, int32_t) {};

    constexpr uint16_t before = 0x2222, colour = 0x7fff;
    std::fill_n(screen.frame.pixels(), screen.frame.pixel_count(), before);
    screen.record.sample_key = before;
    const auto game = std::make_unique<KingdomsGame>();
    const auto seat = std::make_unique<KingdomsPlayer>();
    screen.draw_message_logo(*game, *seat, 2, 1, hooks);
    OA_CHECK(screen.record.sample_key == before);
    const auto* row = screen.frame.pixels() + screen.frame.stride() + 2;
    OA_CHECK(row[0] != 0 && (row[0] & colour) == 0);
    OA_CHECK((row[1] & colour) == colour);
    OA_CHECK(row[2] == before);
}

/// A cell of the fog whose left and right edges have a weight each.
oa::kingdoms::present::core::HandlerQuad
shroud_cell(int32_t x, int32_t y, int32_t width, int32_t height, uint32_t left, uint32_t right) {
    const auto x0 = static_cast<float>(x);
    const auto y0 = static_cast<float>(y);
    const auto x1 = static_cast<float>(x + width);
    const auto y1 = static_cast<float>(y + height);
    return {{
        {x0, y0, 0, 1, left, 0, 0, 0},
        {x1, y0, 0, 1, right, 0, 0, 0},
        {x1, y1, 0, 1, right, 0, 0, 0},
        {x0, y1, 0, 1, left, 0, 0, 0},
    }};
}

/// A picture that stands before its owner is recorded at its height, over the
/// ground, by the front pass alone.
void check_standing(
    oa::kingdoms::app::MatchSoftware& display, oa::kingdoms::ui::hud::BattleView& view
) {
    using namespace oa::kingdoms;
    const auto& c = indexed_scene_cases[0];
    oa::formats::gaf::Sequence sequence{};
    sequence.frames.push_back(indexed_frame(c));
    TestColours colours;
    display.profile = &colours.rules;
    display.backend.fast_fill = true;
    display.begin_picture(true);
    sim::map::map_draw_terrain(
        view.game,
        view.plots,
        view.texels,
        view.tiles,
        view.wave_a,
        view.wave_b,
        view.waves,
        view.terrain_x,
        view.terrain_y,
        view.terrain
    );
    // A single construction sparkle in front of its owner. The two passes
    // share the list, and only the front pass should submit the picture.
    namespace fx = present::effects;
    fx::EnergyEmitter emitter{};
    emitter.head = 1;
    fx::EnergyNode nodes[2]{};
    nodes[0].next = 1 + sizeof(fx::EnergyNode);
    nodes[1].next = 1;
    nodes[1].particle.owner = 1;
    nodes[1].particle.cursor.sequence = 1;
    nodes[1].particle.position = {0, 2 << 16, 1 << 16};
    KingdomsUnit units[1]{};
    units[0].pos_x = 5 << 16;
    units[0].pos_y = 6 << 16;
    units[0].pos_z = 6 << 16;

    struct Pictures {
        app::MatchSoftware& display;
        const oa::formats::gaf::Sequence& frames;
    } pictures{display, sequence};

    uint32_t random{};
    fx::EnergyStore store{{1, nodes}, 0, {1, units}, random, {}};
    store.pictures.context = &pictures;
    store.pictures.sequence = [](void* ctx, oa_ref32 ref) -> const oa::formats::gaf::Sequence& {
        OA_CHECK(ref == 1);
        return static_cast<Pictures*>(ctx)->frames;
    };
    store.pictures.standing =
        [](void* ctx, const oa::formats::gaf::Frame* frame, int32_t x, int32_t y, int32_t height) {
            auto& target = *static_cast<Pictures*>(ctx);
            target.display.draw_animation(
                *frame, {.at = {x, y}, .elevation = height}, oa::present::PictureUse::effect
            );
        };
    fx::render_draw_energy_behind(emitter, store, view.game, display.drawing());
    OA_CHECK(!display.world.ground.empty() && display.world.draws.empty());
    fx::render_draw_energy_in_front(emitter, store, view.game, display.drawing());
    OA_CHECK(display.world.draws.size() == 1 && display.world.sprites.size() == 1);
    if (display.world.sprites.size() != 1)
        return;
    const auto& body = display.world.sprites.back();
    OA_CHECK(!body.terrain_decal && body.place.y == c.y);
    OA_CHECK(body.world_position && body.world_position->y >> 16 == 8);
    display.recording = false;
    display.profile = nullptr;
}

/// The display's own drawing of a walk: each draw reaches it in its turn,
/// although the walk is recorded.
void check_walk(
    oa::kingdoms::app::MatchSoftware& display, oa::kingdoms::ui::hud::BattleView& view
) {
    using namespace oa::kingdoms;
    using present::scene::QuadList;
    const auto pixels = display.backend.hooks.pixels;
    const auto& h = view.hooks;
    const auto device = h.acquire(h.context, h.holder(h.context));
    auto* const frame = display.frame.pixels();
    const auto at = [&](int32_t x, int32_t y) { return frame[y * display.frame.stride() + x]; };
    const TestColours colours;
    display.profile = &colours.rules;

    const auto begin = [&] {
        std::fill_n(frame, display.frame.pixel_count(), uint16_t{0x2222});
        display.begin_picture(false);
        h.clip(h.context, device, {0, 0, 36, 32});
    };

    // A model's texels are written again for the next model once it is drawn.
    std::array<uint8_t, 4> plane{1, 1, 1, 1};
    const auto refer = [&](const void* at) { return pixels.refer(pixels.context, at); };
    auto layer =
        display.backend.bind_surface(1, 2, 2, refer(plane.data()), refer(colours.ramp.data()));
    const auto corners = [](float x, float y) {
        return present::core::HandlerQuad{{
            {x, y, 0, 1, 0xffffffffu, 0, 0, 0},
            {x + 2, y, 0, 1, 0xffffffffu, 0, 1, 0},
            {x + 2, y + 2, 0, 1, 0xffffffffu, 0, 1, 1},
            {x, y + 2, 0, 1, 0xffffffffu, 0, 0, 1},
        }};
    };
    begin();
    display.backend.set_state(4);
    display.submit(layer, corners(4, 4));
    plane.fill(2);
    display.backend.track_bytes(display.texture(layer));
    display.submit(layer, corners(8, 4));
    h.reset(h.context, device);
    OA_CHECK(at(4, 4) == 0x4210 && at(5, 5) == 0x4210);
    OA_CHECK(at(8, 4) == 0x7fff && at(9, 5) == 0x7fff);

    // Words written on the display lie over the pictures drawn before them and
    // under those drawn after.
    oa::formats::gaf::Frame cel{};
    cel.width = cel.height = 2;
    cel.pixels = {1, 1, 1, 1};
    cel.coverage = {1, 1, 1, 1};
    constexpr uint16_t ink = 0x1357;
    begin();
    display.draw_animation(cel, {.at = {4, 4}}, oa::present::PictureUse::effect);
    display.replay();
    frame[4 * display.frame.stride() + 5] = ink;
    frame[5 * display.frame.stride() + 5] = ink;
    display.draw_animation(cel, {.at = {5, 5}});
    h.reset(h.context, device);
    OA_CHECK(at(4, 4) == 0x4210 && at(5, 4) == ink);
    OA_CHECK(at(5, 5) == 0x4210 && at(6, 6) == 0x4210);

    // The pointer's band lies over the fog, and a cell beside it is shaded.
    begin();
    display.backend.set_state(6);
    display.submit(0, shroud_cell(4, 4, 16, 16, 0x80000000u, 0x80000000u), QuadList::shroud);
    const auto band = app::selection_drawing(view);
    const std::array<present::core::HandlerVertex, 2> line{
        {{0, 10, 0, 1, 0xffffffffu, 0, 0, 0}, {30, 10, 0, 1, 0xffffffffu, 0, 0, 0}}
    };
    constexpr uint32_t pairs = 2;
    band.lines(band.context, device, pairs, line);
    h.reset(h.context, device);
    OA_CHECK(at(2, 10) == 0xffff && at(10, 10) == 0xffff);
    OA_CHECK(at(2, 11) == 0x2222);
    OA_CHECK((at(10, 11) & 0x7fff) < 0x2222);

    // Ground spots lie under the next picture. A drop drawn after it stays visible.
    // The red and the covering grey are the colours at Kaf's Pit on tick 296.
    constexpr uint32_t blood = 0xffff0000u;
    const std::array<present::core::HandlerVertex, 2> spots{
        {{6, 9, 0, 1, blood, 0, 0, 0}, {7, 9, 0, 1, blood, 0, 0, 0}}
    };
    const std::array<present::core::HandlerVertex, 1> drop{{{8, 9, 0, 1, blood, 0, 0, 0}}};
    constexpr int32_t points = 1;
    display.begin_picture(true);
    h.clip(h.context, device, {0, 0, 36, 32});
    const auto draw = display.drawing();
    draw.lines(draw.context, device, points, spots);
    display.draw_animation(cel, {.at = {7, 9}}, oa::present::PictureUse::effect);
    draw.lines(draw.context, device, points, drop);
    draw.lines(draw.context, device, pairs, line);
    OA_CHECK(at(7, 9) == 0 && at(10, 10) == 0);
    OA_CHECK(display.world.squares.size() == 3 && display.world.lines.size() == 1);
    h.reset(h.context, device);
    app::GroundPicture picture{};
    std::ostringstream report;
    display.present(picture, view, report);
    OA_CHECK(at(6, 9) == 0xfc00 && at(7, 9) == 0x4210 && at(8, 9) == 0xfc00);
    display.for_card = false;

    // Without a walk a draw reaches the display at once.
    display.backend.set_state(4);
    display.submit(layer, corners(20, 20));
    OA_CHECK(at(20, 20) == 0x7fff);
    display.backend.release_surface(layer);
    display.profile = nullptr;
    h.release(h.context, h.holder(h.context));
}

enum EffectSurfacesBuffer : int8_t {
    effect_surfaces_match,
    effect_surfaces_holder,
    effect_surfaces_device,
    effect_surfaces_table,
    effect_surfaces_tiles,
    effect_surfaces_pixel,
    effect_surfaces_bars,
    effect_surfaces_frames
};

struct EffectSurfacesCase {
    const char* name{};
    oa::test::Ref game{};
    /// Index into effect_surfaces_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into effect_surfaces_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EffectSurfacesCalled : uint8_t {
    effect_surfaces_calls_holder,
    effect_surfaces_calls_acquire,
    effect_surfaces_calls_leave,
    effect_surfaces_calls_query,
    effect_surfaces_calls_state,
    effect_surfaces_calls_key,
    effect_surfaces_calls_extra,
    effect_surfaces_calls_solid,
    effect_surfaces_calls_indexed,
    effect_surfaces_calls_palette,
    effect_surfaces_calls_allocate,
    effect_surfaces_calls_free,
    effect_surfaces_calls_atlas,
    effect_surfaces_calls_indexed_atlas,
    effect_surfaces_calls_find,
    effect_surfaces_calls_jpeg,
    effect_surfaces_calls_extent,
    effect_surfaces_calls_scan
};

inline const auto& effect_surfaces_cases =
    reference_file.cases<EffectSurfacesCase, 1>("effect_surfaces");
inline const auto& effect_surfaces_changes = reference_file.changes<2>("effect_surfaces");
inline const auto& effect_surfaces_calls =
    reference_file.calls<EffectSurfacesCalled, 7, 83>("effect_surfaces");

/// Check the two effect uploads before the health strip reuses the device.
void check_effect_surfaces() {
    using namespace oa::kingdoms;
    for (const auto& row : effect_surfaces_cases) {
        auto game = std::make_unique<KingdomsGame>();
        app::MatchRadar pictures;
        const auto access = pictures.access();
        {
            app::MatchSoftware screen(64, 64, access);
            screen.load_effect_textures(*game);
            OA_CHECK(screen.counts.textures == 2);
            OA_CHECK(screen.holder.use_count == 0);
            const oa_ref32 handles[]{game->fx_black_texture, game->fx_white_texture};
            OA_CHECK(handles[0] && handles[1] && handles[0] != handles[1]);
            // The first upload sees opaque black. The last contents are the white upload.
            std::array<uint8_t, 2> last{};
            for (const auto& change :
                 std::span{effect_surfaces_changes}.subspan(row.first_change, row.change_count)) {
                OA_CHECK(change.buffer == effect_surfaces_pixel);
                last.at(change.offset) = change.value;
            }
            const uint16_t samples[]{0x8000, std::bit_cast<uint16_t>(last)};
            size_t count = 0;
            for (const auto& call :
                 std::span{effect_surfaces_calls}.subspan(row.first_call, row.call_count)) {
                if (call.called != effect_surfaces_calls_solid ||
                    call.arguments[4].buffer != effect_surfaces_pixel)
                    continue;
                OA_CHECK(count < 2);
                if (count >= 2)
                    break;
                const auto& texture = screen.texture(handles[count]);
                OA_CHECK(texture.format == call.arguments[1].offset);
                OA_CHECK(texture.width == call.arguments[2].offset);
                OA_CHECK(texture.height == call.arguments[3].offset);
                OA_CHECK(texture.owns_pixels == 1);
                OA_CHECK(texture.palette == call.arguments[6].offset);
                uint16_t sample{};
                std::memcpy(
                    &sample, access.resolve(access.context, texture.samples), sizeof sample
                );
                OA_CHECK(sample == samples[count]);
                ++count;
            }
            OA_CHECK(count == 2);
        }
        OA_CHECK(game->fx_black_texture == 0 && game->fx_white_texture == 0);
    }
}

/// Compare the complete plate image and scale before and after a second binding.
void check_health_texture() {
    using namespace oa::kingdoms;
    for (const auto& c : health_texture_cases) {
        app::MatchRadar pictures;
        app::MatchSoftware screen(64, 64, pictures.access());
        ui::hud::BattleFrameDisplay display{};
        screen.bind_health(display);
        // The sheet of every step, and each step's plate on its own.
        constexpr int32_t made = 1 + 31;
        const auto first = display.bar_texture;
        const auto& texture = screen.texture(first);
        const auto calls = std::span{health_texture_calls}.subspan(c.first_call, c.call_count);
        const auto upload = std::find_if(calls.rbegin(), calls.rend(), [](const auto& call) {
            return call.called == health_texture_calls_upload;
        });
        OA_CHECK(upload != calls.rend());
        if (upload == calls.rend())
            continue;
        OA_CHECK(texture.format == upload->arguments[1].offset);
        OA_CHECK(texture.width == upload->arguments[2].offset);
        OA_CHECK(texture.height == upload->arguments[3].offset);
        const auto count = size_t(texture.width) * texture.height * sizeof(uint16_t);
        std::vector<uint8_t> pixels(count);
        std::array<uint8_t, sizeof(float)> scale{};
        constexpr uint32_t scale_offset = 95312;
        for (const auto& change :
             std::span{health_texture_changes}.subspan(c.first_change, c.change_count)) {
            if (change.buffer == health_texture_pixels)
                pixels.at(change.offset) = change.value;
            if (change.buffer == health_texture_game && change.offset - scale_offset < scale.size())
                scale[change.offset - scale_offset] = change.value;
        }
        const auto access = pictures.access();
        OA_CHECK(
            std::memcmp(pixels.data(), access.resolve(access.context, texture.samples), count) == 0
        );
        OA_CHECK(display.bar_scale == std::bit_cast<float>(scale));
        display = {};
        screen.bind_health(display);
        OA_CHECK(display.bar_texture == first && screen.counts.textures == made);
        OA_CHECK(display.bar_scale == std::bit_cast<float>(scale));
    }
}

void check_uploads() {
    using namespace oa::kingdoms;
    for (const auto& c : upload_frame_cases) {
        app::MatchRadar pictures;
        oa::formats::gaf::Sequence sequence{};
        auto& frame = sequence.frames.emplace_back();
        frame.width = c.frames_width0;
        frame.height = c.frames_height0;
        frame.pixels.assign(c.pixels_bytes_in, c.pixels_bytes_in + frame.width * frame.height * 2);
        app::MatchSoftware screen(24, 24, pictures.access());
        const auto calls = std::span{upload_frame_calls}.subspan(c.first_call, c.call_count);
        const auto& mode = calls[2];
        const auto& allocation = calls[5];
        const auto& upload = calls[6];
        OA_CHECK(mode.called == upload_frame_calls_supports);
        OA_CHECK(allocation.called == upload_frame_calls_texture);
        OA_CHECK(upload.called == upload_frame_calls_surface);
        present::core::PictureTexture expected{};
        auto bytes = std::as_writable_bytes(std::span{&expected, 1});
        OA_CHECK(static_cast<int64_t>(bytes.size()) == allocation.arguments[0].offset);
        std::array<uint8_t, 32> scratch{};
        present::core::Picture header{};
        auto fields = std::as_writable_bytes(std::span{&header, 1});
        for (const auto& change :
             std::span{upload_frame_changes}.subspan(c.first_change, c.change_count)) {
            if (change.buffer == upload_frame_textures)
                bytes[change.offset] = std::byte{change.value};
            if (change.buffer == upload_frame_temporary)
                scratch[change.offset] = change.value;
            if (change.buffer == upload_frame_frames)
                fields[change.offset] = std::byte{change.value};
        }
        screen.upload_animation(sequence, mode.result.offset != 0);
        const auto& loaded = screen.animations.at(&frame);
        OA_CHECK(std::memcmp(&loaded.binding, &expected, sizeof expected) == 0);
        OA_CHECK(loaded.picture.encoding == header.encoding);
        OA_CHECK(loaded.picture.after_child_draw_mode != 0);
        OA_CHECK(
            std::equal(screen.upload_pixels.begin(), screen.upload_pixels.end(), scratch.begin())
        );
        const auto& texture = screen.texture(loaded.binding.handle);
        OA_CHECK(texture.format == upload.arguments[1].offset);
        OA_CHECK(texture.width == upload.arguments[2].offset);
        OA_CHECK(texture.height == upload.arguments[3].offset);
        OA_CHECK(texture.palette == upload.arguments[6].offset);
        screen.upload_animation(sequence, mode.result.offset != 0);
        OA_CHECK(screen.counts.textures == 1);
        if (!mode.result.offset)
            screen.draw_animation(frame, {.at = {3, 4}});
        OA_CHECK(screen.holder.use_count == 0 && !screen.holder.flag);
    }
}

void check_holder(oa::kingdoms::app::MatchSoftware& display) {
    auto check = [&](const auto& c, const auto& changes, const auto& calls, auto id) {
        oa::kingdoms::KingdomsDrawHolder expected{c.holder_flag, c.holder_uses, c.holder_device};
        display.holder = expected;
        auto bytes = std::as_writable_bytes(std::span{&expected, 1});
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = changes[c.first_change + i];
            OA_CHECK(change.buffer == c.self.buffer);
            bytes[change.offset] = std::byte{change.value};
        }
        OA_CHECK(c.call_count == 1 && calls[c.first_call].called == id);
        if constexpr (requires { c.result; }) {
            const auto device = display.acquire();
            OA_CHECK(device == c.result);
            display.access.unlock();
        } else {
            display.access.lock();
            display.leave();
        }
        OA_CHECK(display.holder.flag == expected.flag);
        OA_CHECK(display.holder.use_count == expected.use_count);
        OA_CHECK(display.holder.backend == expected.backend);
    };
    for (const auto& c : display_take_cases)
        check(c, display_take_changes, display_take_calls, display_take_calls_mutex);
    for (const auto& c : display_drop_cases)
        check(c, display_drop_changes, display_drop_calls, display_drop_calls_mutex);
}

/// What the card is handed for a frame: the recorded battlefield, the map
/// under it, the camera and the sizes. Its picture shows through the samples
/// of 0 inside the battlefield once something reads the whole frame.
void check_card_view(
    oa::kingdoms::app::MatchSoftware& display, oa::kingdoms::ui::hud::BattleView& view
) {
    using namespace oa::kingdoms;

    struct Card {
        app::MatchSoftware& display;
        app::CardView view{};
        app::CardStop stop{};
        int reads{};
    } card{display};

    app::GroundPicture picture{};
    picture.match = 7;
    picture.card.context = &card;
    picture.card.name = "test card";
    picture.card.draw = [](void* context, const app::CardView& shown, app::CardCounts& counts) {
        auto& self = *static_cast<Card*>(context);
        self.view = shown;
        OA_CHECK(shown.frame == &self.display.world);
        const auto* ground = shown.profile ? shown.profile->terrain : nullptr;
        OA_CHECK(ground != nullptr);
        if (ground != nullptr) {
            const auto* square = ground->indices(ground->context, 0);
            OA_CHECK(square[0] == 1 && square[1] == 2);
        }
        counts.sprites = 3;
        return app::CardResult{self.stop, "a call"};
    };
    picture.card.read_back = [](void* context, std::span<uint32_t> pixels) {
        auto& self = *static_cast<Card*>(context);
        ++self.reads;
        std::ranges::fill(pixels, 0xffff0000u);
        return true;
    };
    TestColours colours;
    const TestGround land(display, view, colours.rules);
    display.profile = &colours.rules;
    display.begin_picture(true);
    // A black blend over two samples of the battlefield, one of them drawn already.
    constexpr uint16_t lit = 0x801f;
    auto* const frame = display.frame.pixels();
    const auto stride = display.frame.stride();
    frame[4 * stride + 3] = lit;
    display.shade({2, 4, 2, 1, {}, 204});
    OA_CHECK(frame[4 * stride + 2] == 0 && frame[4 * stride + 3] == 0x8006);
    auto& game = view.game;
    using Extent = decltype(game.map_x);
    const auto map_x = std::exchange(game.map_x, std::bit_cast<Extent>(int32_t{20}));
    const auto map_y = std::exchange(game.map_y, std::bit_cast<Extent>(int32_t{10}));
    game.view_x = 4;
    game.view_y = 6;

    std::ostringstream report;
    OA_CHECK(display.draw_on_card(picture, game, &report).stop == app::CardStop::none);
    OA_CHECK(card.view.match == 7);
    OA_CHECK(card.view.width == 36 && card.view.height == 32);
    OA_CHECK(card.view.view_width == 20 && card.view.view_height == 10);
    OA_CHECK(card.view.camera_x == 4 && card.view.camera_y == 6);
    OA_CHECK(report.str().find("Renderer: full-3d (test card)\n") != std::string::npos);
    OA_CHECK(report.str().find("Card scene: 36x32, ") != std::string::npos);
    OA_CHECK(report.str().find(" 3 sprites,") != std::string::npos);
    OA_CHECK(picture.shown && picture.shown->card_width == 20 && picture.shown->card_height == 10);

    OA_CHECK(picture.shown->shades.size() == 1);
    constexpr uint16_t ink = 0x1357;
    frame[stride + 1] = ink;
    picture.settle(display.frame);
    OA_CHECK(frame[0] == 0xfc00 && frame[stride + 1] == ink && frame[9 * stride + 19] == 0xfc00);
    OA_CHECK(frame[20] == 0 && frame[10 * stride] == 0);
    // The card's full red, a fifth of it left under the blend.
    OA_CHECK(frame[4 * stride + 2] == 0x9800 && frame[4 * stride + 3] == 0x8006);
    OA_CHECK(frame[4 * stride + 1] == 0xfc00 && frame[4 * stride + 4] == 0xfc00);
    // The frame holds the whole battle now, so nothing is read twice.
    picture.settle(display.frame);
    OA_CHECK(card.reads == 1);

    // A turned view's picture is handed over in memory, or left on the card
    // for the table that drew it to give.
    const oa::app::BattleRendererChoice choice{};
    picture.choice = &choice;
    picture.turned.drawn = true;
    picture.turned.pixels.resize(200);
    OA_CHECK(display.draw_on_card(picture, game, nullptr).stop == app::CardStop::none);
    OA_CHECK(card.view.kept == nullptr && card.view.drawn.data() == picture.turned.pixels.data());
    picture.turned.counts.on_card = true;
    OA_CHECK(display.draw_on_card(picture, game, nullptr).stop == app::CardStop::none);
    OA_CHECK(card.view.kept == &choice.live && card.view.drawn.empty());
    picture.turned = {};

    // A failed call says why, and draws nothing in the report.
    card.stop = app::CardStop::call;
    std::ostringstream failed;
    const auto result = display.draw_on_card(picture, game, &failed);
    OA_CHECK(result.stop == app::CardStop::call && result.reason == "a call");
    OA_CHECK(failed.str().empty());

    game.map_x = map_x;
    game.map_y = map_y;
    display.recording = false;
    display.for_card = false;
    display.profile = nullptr;
}

/// A battlefield with nothing recorded shows the frame as it was drawn. A
/// negative origin is refused out loud.
void check_open_camera(
    oa::kingdoms::app::MatchSoftware& display, oa::kingdoms::ui::hud::BattleView& view
) {
    using namespace oa::kingdoms;

    display.recording = false;
    present::scene::clear_frame(display.world);
    std::fill_n(display.frame.pixels(), display.frame.pixel_count(), uint16_t{});
    display.frame.set_clip(0, 0, display.frame.width(), display.frame.height());
    view.game.view_x = 0;
    view.game.view_y = 0;
    sim::map::map_draw_terrain(
        view.game,
        view.plots,
        view.texels,
        view.tiles,
        view.wave_a,
        view.wave_b,
        view.waves,
        view.terrain_x,
        view.terrain_y,
        view.terrain
    );
    OA_CHECK(display.world.ground.empty());
    OA_CHECK(display.world.draws.empty());
    const std::vector<uint16_t> before(
        display.frame.pixels(), display.frame.pixels() + display.frame.pixel_count()
    );
    OA_CHECK(std::ranges::any_of(before, [](uint16_t sample) { return sample != 0; }));
    app::GroundPicture picture{};
    std::ostringstream report;
    display.present(picture, view, report);
    OA_CHECK(report.str() == "Mixed shroud cells: 0.\n");
    OA_CHECK(std::ranges::equal(before, std::span(display.frame.pixels(), before.size())));
    OA_CHECK(picture.pixels.size() == before.size());

    oa::test::expect_not_implemented("battle camera", [&] {
        view.game.view_x = -1;
        std::ostringstream ignored;
        display.present(picture, view, ignored);
    });
}
} // namespace

int main() {
    check_model_layers();
    check_effect_surfaces();
    check_health_texture();
    check_uploads();
    check_indexed_scene();
    check_message_logo();
    using namespace oa::kingdoms;
    app::MatchRadar radar;
    auto pixels = radar.access();
    app::MatchSoftware display(36, 32, pixels);
    std::array<uint8_t, 32 * 32> indices{};
    indices.fill(1);
    indices[1] = 2;
    indices.back() = 3;
    std::array<uint16_t, 256> ramp{};
    ramp[1] = 0x1234;
    ramp[2] = 0x3210;
    ramp[3] = 0x4321;
    auto handle = display.backend.track_create(
        1,
        32,
        32,
        pixels.refer(pixels.context, indices.data()),
        0,
        pixels.refer(pixels.context, ramp.data())
    );
    OA_CHECK(handle != 0);
    indices.fill(0);
    std::array<KingdomsTerrainTile, 1> tiles{{{0, 0, 0, 32, 32, handle}}};
    std::vector<sim::map::MapPlot> plots(4);
    std::vector<uint16_t> sight(1);
    app::MatchTerrain map{plots, sight};
    map.texels.resize(1);
    map.sort_units.resize(1);
    map.sort_indices.resize(1);
    map.sort_counts.resize(1);
    auto game = std::make_unique<KingdomsGame>();
    game->map_x = std::bit_cast<float>(int32_t{32});
    game->map_y = std::bit_cast<float>(int32_t{32});
    game->map_tiles_x = 2;
    game->map_tiles_y = 2;
    game->sort_columns = 1;
    game->sort_rows = 1;
    game->sort_unit_list = 1;
    ui::hud::BattleView view{*game};
    std::array<uint16_t, 1> ids{9};
    display.bind_input(view);
    display.bind_view(view, map, tiles, ids, {2, 0, 33, 31});
    OA_CHECK(view.hot_ids.data() == ids.data() && view.rows.units.data() == map.sort_units.data());
    OA_CHECK(view.rows.heads.data() == map.sort_indices.data());
    OA_CHECK(view.rows.counts.data() == map.sort_counts.data());
    OA_CHECK(view.sight.words.data() == sight.data());
    OA_CHECK(view.sight.frame.origin_x == 2 && view.sight.frame.origin_y == 0);
    OA_CHECK(view.wave_a.data() == map.wave_rates.data());
    OA_CHECK(view.wave_b.data() == map.wave_phases.data());
    const auto& h = view.hooks;
    const auto holder = h.holder(h.context);
    const auto device = h.acquire(h.context, holder);
    OA_CHECK(holder == 1 && device == 1);
    h.clip(h.context, device, {3, 0, 34, 32});
    view.waves.detail = 1;
    sim::map::map_draw_terrain(
        *game,
        view.plots,
        view.texels,
        view.tiles,
        view.wave_a,
        view.wave_b,
        view.waves,
        view.terrain_x,
        view.terrain_y,
        view.terrain
    );
    OA_CHECK(display.holder.use_count == 1 && display.holder.flag == 1);
    OA_CHECK(display.frame.pixels()[2] == 0);
    OA_CHECK(display.frame.pixels()[3] == 0x3210);
    OA_CHECK(display.frame.pixels()[4] == 0x1234);
    OA_CHECK(display.frame.pixels()[31 * 36 + 33] == 0x4321);
    OA_CHECK(display.frame.pixels()[31 * 36 + 34] == 0);
    h.pass(h.context, device, 9);
    h.state(h.context, device, 8);
    OA_CHECK(display.record.index_key == 9 && display.record.key_enabled != 0);
    h.reset(h.context, device);
    OA_CHECK(display.frame.clip_left() == 0 && display.frame.clip_right() == 36);
    ui::hud::Radar panel{};
    panel.blink.panel = {5, 5, 4, 4, 5, 5, 4, 4, 4, 4, 0, 0, 4, 4, 6, 6, 1, 1};
    std::array<uint8_t, 16> base{};
    std::array<uint8_t, 16> markers{};
    base.fill(2);
    markers.fill(9);
    markers.back() = 3;
    auto layer = [&](const auto& plane) {
        return display.backend.bind_surface(
            1,
            4,
            4,
            pixels.refer(pixels.context, plane.data()),
            pixels.refer(pixels.context, ramp.data())
        );
    };
    panel.mapped_texture = layer(base);
    panel.final_texture = layer(markers);
    display.bind_radar(view, panel);
    OA_CHECK(&h.cursor(h.context) == &panel);
    h.frame(h.context, h.cursor(h.context));
    OA_CHECK(display.counts.textures == 3);
    OA_CHECK(display.holder.use_count == 1 && display.holder.flag == 1);
    OA_CHECK(display.frame.pixels()[4 * 36 + 4] == 0x8842);
    OA_CHECK(display.frame.pixels()[5 * 36 + 5] == 0x3210);
    OA_CHECK(display.frame.pixels()[8 * 36 + 8] == 0x4321);
    OA_CHECK(display.frame.pixels()[6 * 36 + 6] == 0xffe0);
    OA_CHECK(display.frame.pixels()[10 * 36 + 10] == 0x1234);
    const auto band = app::selection_drawing(view);
    for (const auto& row : playfield_contains_cases) {
        const present::core::PictureRect box{
            row.rect_left, row.rect_top, row.rect_right, row.rect_bottom
        };
        OA_CHECK(band.inside(band.context, box, row.x, row.y) == row.result);
    }
    OA_CHECK(band.acquire(band.context) == device);
    OA_CHECK(display.holder.use_count == 2);
    OA_CHECK(&band.radar(band.context).map == &panel);
    OA_CHECK(band.radar(band.context).scaled == 0);
    panel.expanded = 1;
    OA_CHECK(band.radar(band.context).scaled == 1);
    band.release(band.context);
    OA_CHECK(display.holder.use_count == 1);
    auto mapped = panel.mapped_texture;
    auto final = panel.final_texture;
    display.backend.release_surface(mapped);
    display.backend.release_surface(final);
    panel.mapped_texture = mapped;
    panel.final_texture = final;
    OA_CHECK(panel.mapped_texture == 0 && panel.final_texture == 0);
    // The rectangle arguments live on the reference stack. These are their logged bytes.
    using namespace present::core;
    constexpr PictureRect boxes[] = {{5, 7, 11, 13}, {28, 22, 34, 28}, {-2, 0, 4, 6}};
    size_t box = 0;
    std::array<uint16_t, 36 * 32> actual{};
    auto* frame = display.frame.pixels();
    for (const auto& c : frame_drag_cases) {
        display.drag = {{c.drag_x, c.drag_y}, {c.drag_end_x, c.drag_end_y}, {}, c.drag_down};
        std::fill_n(frame, actual.size(), 0);
        const auto textures = display.counts.textures;
        h.input(h.context, game->input_block);
        OA_CHECK(display.holder.use_count == 1 && display.holder.flag == 1);
        OA_CHECK(textures == display.counts.textures);
        std::copy_n(frame, actual.size(), actual.begin());
        std::fill_n(frame, actual.size(), 0);
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = frame_drag_calls[c.first_call + i];
            const auto* args = call.arguments;
            if (call.called == frame_drag_calls_solid) {
                ui_hud_draw_cell_quad(
                    display.drawing(), boxes[box++], static_cast<uint32_t>(args[1].offset)
                );
            } else {
                render_draw_marker_line(
                    display.drawing(),
                    {static_cast<int32_t>(args[0].offset), static_cast<int32_t>(args[1].offset)},
                    {static_cast<int32_t>(args[2].offset), static_cast<int32_t>(args[3].offset)},
                    static_cast<uint32_t>(args[4].offset)
                );
            }
        }
        OA_CHECK(std::equal(actual.begin(), actual.end(), frame));
        OA_CHECK(std::ranges::any_of(actual, [](uint16_t pixel) {
                     return pixel != 0;
                 }) == (c.call_count != 0));
    }
    OA_CHECK(box == std::size(boxes));
    h.release(h.context, holder);
    OA_CHECK(display.holder.use_count == 0 && display.holder.flag == 0);
    check_standing(display, view);
    check_walk(display, view);
    check_open_camera(display, view);
    check_card_view(display, view);
    display.backend.release_surface(handle);
    OA_CHECK(handle == 0);
    check_holder(display);
    return oa::test::check_exit_status();
}
