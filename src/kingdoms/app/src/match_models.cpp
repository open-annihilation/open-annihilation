// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The units' models: their slots and emitters, loading and drawing hooks, the
// features' models, and what a unit script does to its model.

#include "match_setup.hpp"

#include "map_features.hpp"
#include "terrain.hpp"

#include "oa/app/shell/live_picture_replacements.hpp"
#include "oa/base/text/variant_path.hpp"
#include "oa/formats/cob.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/core/combat/point.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/present/core/interface_drawing.hpp"
#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/kingdoms/present/core/packed_models.hpp"
#include "oa/kingdoms/present/core/picture_animation.hpp"
#include "oa/kingdoms/present/core/picture_points.hpp"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/present/core/renderer_resources.hpp"
#include "oa/kingdoms/present/core/scaled_pictures.hpp"
#include "oa/kingdoms/present/core/sprites.hpp"
#include "oa/kingdoms/present/core/texture_size.hpp"
#include "oa/kingdoms/present/effects/flames_and_spray.hpp"
#include "oa/kingdoms/present/effects/model_emitters.hpp"
#include "oa/kingdoms/present/effects/world_effects.hpp"
#include "oa/kingdoms/present/model/mesh.hpp"
#include "oa/kingdoms/present/model/model_cache.hpp"
#include "oa/kingdoms/present/model/object_pictures.hpp"
#include "oa/kingdoms/present/model/pieces.hpp"
#include "oa/kingdoms/present/scene/device_state.hpp"
#include "oa/kingdoms/present/scene/frame.hpp"
#include "oa/kingdoms/present/scene/replay.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/combat/trails.hpp"
#include "oa/kingdoms/sim/core/vector_turns.hpp"
#include "oa/kingdoms/sim/features/objects.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"
#include "oa/kingdoms/sim/script/unit_host.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/present/drawing/polygon.hpp"
#include "oa/present/drawing/rle.hpp"
#include "oa/present/gpu_world/face_textures.hpp"
#include "oa/present/model_pipeline.hpp"
#include "oa/present/model_pipeline/mesh_raster.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/ui/engine_settings.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {

namespace {

/// Returns an available one-based model slot, shared by both allocation paths.
oa_ref32 reserve_model(const Setup& setup) {
    for (std::size_t i = 0; i < setup.models.size(); ++i)
        if (!setup.models[i].state)
            return static_cast<oa_ref32>(i + 1);
    records::not_implemented("model slots exhausted");
}

/// Each live model has one list head in the match's construction table.
present::model::BuildSlot& reserve_emitter(Setup& setup, oa_ref32 slot) {
    auto& build = setup.build_slots.at(slot - 1);
    build.reference = slot;
    build.methods = static_cast<oa_ref32>(ModelEmitter::construction);
    build.head = slot;
    return build;
}

/// Reclaim live particles before returning the model's embedded list head.
oa_ref32 release_model_emitter(void* owner, oa_ref32 link, uint8_t flags) {
    auto& state = match(owner);
    if (link > spray_base) {
        release_spray(state, link);
        return link;
    }
    if (link > smoke_base) {
        state.models.at(link - smoke_base - 1).smoke.reset();
        return link;
    }
    if (link > fire_base) {
        auto& fire = model_fire(state, link);
        if (effects::render_release_damage_flames(
                fire.emitter, state.fire_store, flags, static_cast<oa_ref32>(ModelEmitter::inactive)
            ))
            fire = {};
        return link;
    }
    if (link > Setup::model_count) {
        auto& wake = state.models.at(link - Setup::model_count - 1).wake;
        if (!wake || wake->storage.slot.reference != link)
            records::not_implemented("release model wake");
        wake.reset();
        return link;
    }
    auto& build = state.build_slots.at(link - 1);
    if (build.reference != link || build.emitter.head != link ||
        build.emitter.methods != static_cast<oa_ref32>(ModelEmitter::construction))
        records::not_implemented("model emitter kind");
    const bool release = effects::render_release_build_energy(
        build.emitter, state.energy, flags, static_cast<oa_ref32>(ModelEmitter::inactive)
    );
    // The last node returned belongs to the model slot. Only the particles
    // following it can be allocated by a different model.
    state.energy.free_head = build.links.next;
    if (release)
        build = {};
    return link;
}

/// The planes and tables one draw of a pack's picture reads, named for the
/// steps that take a picture by reference. The match's own store keeps
/// every address it is asked to name, and these change from draw to draw.
struct PlaneStore {
    std::array<uint8_t*, 8> held{};
    std::size_t count{};

    [[nodiscard]] present::core::PictureAccess access() noexcept {
        present::core::PictureAccess names{};
        names.context = this;
        names.resolve = [](void* context, present::core::PictureReference reference) {
            return static_cast<PlaneStore*>(context)->held.at(reference - 1);
        };
        names.refer = [](void* context, const void* address) {
            auto& store = *static_cast<PlaneStore*>(context);
            auto* bytes = const_cast<uint8_t*>(static_cast<const uint8_t*>(address));
            for (std::size_t i = 0; i < store.count; ++i)
                if (store.held[i] == bytes)
                    return static_cast<present::core::PictureReference>(i + 1);
            store.held.at(store.count) = bytes;
            return static_cast<present::core::PictureReference>(++store.count);
        };
        return names;
    }
};

/// Folds words into one number that tells one draw's sources from another's.
class Fold {
  public:

    void operator()(uint64_t word) noexcept {
        constexpr uint64_t prime = 0x100000001b3;
        number_ = (number_ ^ word) * prime;
    }

    /// @return the number, never the 0 that stands for nothing drawn
    [[nodiscard]] uint64_t number() const noexcept { return number_ | 1; }

  private:

    uint64_t number_{0xcbf29ce484222325};
};

/// The longest side of a kept picture, as of a model layer's texture.
constexpr int32_t pack_picture_limit = 512;

/// Gives a kept picture planes of a size, filled as an empty picture is, and
/// the display's texture of them in a ramp.
/// @param[in,out] active the match, whose display holds the texture
/// @param[in,out] kept the picture
/// @param width the columns the model takes
/// @param height the rows
/// @param ramp the 256 samples its indices show as
void size_pack_picture(
    Setup& active, PackPicture& kept, int32_t width, int32_t height, const uint16_t* ramp
) {
    auto& display = *active.software;
    int32_t wide{}, high{};
    present::core::render_round_surface_extent(display.drawing(), width, height, wide, high);
    wide = std::min(wide, pack_picture_limit);
    high = std::min(high, pack_picture_limit);
    const auto count = static_cast<std::size_t>(wide) * static_cast<std::size_t>(high);
    if (kept.planes.size() < count * 2)
        kept.planes.resize(count * 2);
    const bool resized = kept.image.width != wide || kept.image.height != high;
    kept.image.width = static_cast<uint16_t>(wide);
    kept.image.height = static_cast<uint16_t>(high);
    kept.image.key = present::model::model_image_key;
    kept.width = std::min(width, wide);
    kept.height = std::min(height, high);
    std::fill_n(kept.planes.data(), count, kept.image.key);
    std::fill_n(kept.planes.data() + count, count, uint8_t{});
    const auto names = active.radar_images.access();
    const auto palette = names.refer(names.context, ramp);
    if (kept.texture && !resized && kept.bound == kept.planes.data()) {
        auto& texture = display.texture(kept.texture);
        display.backend.track_bytes(texture);
        if (kept.palette != palette)
            display.backend.set_surface_palette(texture, palette);
    } else {
        if (kept.texture)
            display.backend.release_surface(kept.texture);
        constexpr int32_t indexed = 6;
        kept.texture = display.backend.bind_surface(
            indexed, wide, high, names.refer(names.context, kept.planes.data()), palette
        );
        kept.bound = kept.planes.data();
    }
    kept.palette = palette;
}

/// Names a kept picture's planes for the steps that take a picture.
present::core::Picture named(PackPicture& kept, const present::core::PictureAccess& names) {
    auto image = kept.image;
    const auto count = static_cast<std::size_t>(image.width) * image.height;
    image.data = names.refer(names.context, kept.planes.data());
    image.aux = names.refer(names.context, kept.planes.data() + count);
    return image;
}

/// A device a recorded frame is being drawn on, and the display whose
/// textures it draws with.
struct PackDevice {
    MatchSoftware& display;
    present::core::SoftwareBackend& backend;
    KingdomsDrawHolder holder{0, 0, 1};
};

/// Lays a kept picture on a device, in a mix the walk left.
/// @param device the device and the display that holds the picture's texture
/// @param kept the picture
/// @param at where its hotspot lies, frame pixels
/// @param mix how it mixes with what lies under it
/// @param opacity how strongly it covers that, where the mix weighs it
/// @param detail frame pixels to each of the picture's
/// @param filter a coarser picture is smoothed
/// @param covers lay it without its mix
void lay_pack_picture(
    PackDevice& device,
    const PackPicture& kept,
    present::core::PicturePoint at,
    const PackMix& mix,
    uint8_t opacity,
    uint8_t detail,
    bool filter,
    bool covers
) {
    auto& record = device.backend.record;
    record.blend_enabled = covers ? 0 : mix.blend;
    record.weighted_blend = covers ? 0 : mix.weighted;
    record.key_enabled = mix.keyed;
    record.index_key = mix.index_key;
    record.sample_key = mix.sample_key;
    auto draw = present::scene::device_scene(device).draw;
    draw.blit_sprite =
        [](void* context, oa_ref32, oa_ref32 texture, const present::core::HandlerQuad& corners) {
            auto& target = *static_cast<PackDevice*>(context);
            target.backend.blit_sprite(target.display.texture(texture), corners);
        };
    KingdomsModelLayer layer{};
    layer.resource = kept.texture;
    layer.width = kept.width;
    layer.height = kept.height;
    layer.uploaded_width = layer.picture_width = kept.image.width;
    layer.uploaded_height = layer.picture_height = kept.image.height;
    layer.detail_divisor = detail;
    present::model::ui_hud_submit_overlay_quad(layer, &kept.image, at, opacity, filter, draw, {});
}

/// Finds what the walk noted of a mesh a pack gives the model of.
const PackDraw* noted_pack_draw(const Setup& active, uint32_t mesh) {
    const auto found = std::ranges::lower_bound(active.pack_draws, mesh, {}, &PackDraw::mesh);
    return found != active.pack_draws.end() && found->mesh == mesh ? &*found : nullptr;
}

/// Where a posed point of a pack's model lies on its picture.
struct PackPlacing {
    int32_t detail{};
    bool doubled{};
    int32_t origin_x{};
    int32_t origin_y{};
    int32_t raised{}; ///< added to every height, so that none is the empty plane's
};

oa::present::drawing::DepthVertex
place_pack_point(void* context, const oa::present::scene::FixedPoint& point) {
    const auto& placing = *static_cast<const PackPlacing*>(context);
    auto vertex = oa::present::model_pipeline::project_fixed(
        point.x, point.y, point.z, placing.detail, false, placing.doubled
    );
    vertex.x += placing.origin_x;
    vertex.y += placing.origin_y;
    vertex.depth += placing.raised;
    return vertex;
}

/// Fills a unit's kept planes from the model a pack gives it, as the frame
/// poses it, and colours or cuts them as the walk noted.
/// @param[in,out] active the match
/// @param mesh the unit's mesh in the frame
/// @param pieces its posed pieces
/// @param noted what the walk noted of it
void fill_pack_picture(
    Setup& active,
    const oa::present::scene::MeshDraw& mesh,
    std::span<const oa::present::scene::MeshPiece> pieces,
    const PackDraw& noted
) {
    namespace pipeline = oa::present::model_pipeline;
    namespace frame = oa::present::scene;
    auto& kept = *noted.kept;
    pipeline::Bounds bounds(true);
    for (const auto& piece : pieces) {
        if (!(piece.flags & frame::piece_visible))
            continue;
        for (const auto& point : piece.points) {
            const auto vertex =
                pipeline::project_fixed(point.x, point.y, point.z, noted.detail, false, false);
            bounds.extend(vertex.x, vertex.y);
        }
    }
    if (bounds.empty()) {
        kept.width = kept.height = 0;
        return;
    }
    // The margin a model layer is measured with.
    constexpr int32_t margin = 2;
    const int32_t left = bounds.min_x - margin;
    const int32_t top = bounds.min_y - margin;
    const auto& colours = *noted.colours;
    size_pack_picture(
        active, kept, bounds.max_x + margin - left, bounds.max_y + margin - top, colours.set.ramp
    );
    kept.image.origin_x = static_cast<int16_t>(-left);
    kept.image.origin_y = static_cast<int16_t>(-top);
    const auto count = static_cast<std::size_t>(kept.image.width) * kept.image.height;
    PlaneStore store{};
    const auto names = store.access();
    const auto image = named(kept, names);
    constexpr int32_t body_raised = 50;
    constexpr int32_t digger_raised = 125;
    PackPlacing placing{
        noted.detail,
        false,
        kept.image.origin_x,
        kept.image.origin_y,
        mesh.digger ? digger_raised : body_raised
    };
    pipeline::MeshLook look{};
    look.policy = &active.profile.rules.model;
    look.shade = colours.tables.shade;
    look.team = mesh.team;
    look.lit = mesh.lit && !colours.tables.shade.empty();
    look.cover = mesh.cover;
    look.still = true;
    constexpr uint8_t grouped = frame::piece_visible | frame::piece_cached;
    const pipeline::PiecePass cached{grouped, grouped};
    const pipeline::PiecePass moving{grouped, frame::piece_visible};
    if (noted.doubled && !colours.tables.alpha.empty()) {
        // The cached pieces are drawn at twice the size and halved, as the
        // game's own picture of a structure is.
        auto twice = kept.image;
        twice.width = static_cast<uint16_t>(kept.image.width * 2);
        twice.height = static_cast<uint16_t>(kept.image.height * 2);
        twice.origin_x = static_cast<int16_t>(kept.image.origin_x * 2);
        twice.origin_y = static_cast<int16_t>(kept.image.origin_y * 2);
        auto& work = active.pack_doubled;
        if (work.size() < count * 8)
            work.resize(count * 8);
        std::fill_n(work.data(), count * 4, twice.key);
        std::fill_n(work.data() + count * 4, count * 4, uint8_t{});
        twice.data = names.refer(names.context, work.data());
        twice.aux = names.refer(names.context, work.data() + count * 4);
        PackPlacing doubled = placing;
        doubled.doubled = true;
        doubled.origin_x = twice.origin_x;
        doubled.origin_y = twice.origin_y;
        pipeline::draw_mesh(
            {work.data(), work.data() + count * 4, twice.width, twice.height},
            *mesh.model,
            pieces,
            cached,
            look,
            place_pack_point,
            &doubled
        );
        present::core::render_halve_picture(twice, image, names, colours.tables.alpha);
        present::model::render_copy_sparse_depth(twice, image, names);
    } else {
        pipeline::draw_mesh(
            {kept.planes.data(), kept.planes.data() + count, kept.image.width, kept.image.height},
            *mesh.model,
            pieces,
            cached,
            look,
            place_pack_point,
            &placing
        );
    }
    look.still = false;
    pipeline::draw_mesh(
        {kept.planes.data(), kept.planes.data() + count, kept.image.width, kept.image.height},
        *mesh.model,
        pieces,
        moving,
        look,
        place_pack_point,
        &placing
    );
    if (mesh.silhouette) {
        present::model::render_model_silhouette(image, *mesh.silhouette, names);
    } else if (noted.tints && !colours.tables.blue.empty()) {
        auto tinted = image;
        present::core::CursorDisplay water{};
        water.blue = names.refer(names.context, colours.tables.blue.data());
        present::core::render_remap_picture(&tinted, noted.cut, names, water);
    } else if (noted.erases) {
        present::core::render_write_picture_key(image, noted.cut, names);
    }
}

/// Lays a unit's body from its kept planes, filled again when what they show
/// has changed.
/// @param[in,out] active the match
/// @param frame the frame being drawn
/// @param mesh the unit's mesh in it
/// @param noted what the walk noted of it
/// @param[in,out] device where it is laid
/// @param covers lay it without its mix
void draw_pack_body(
    Setup& active,
    const present::scene::KingdomsFrame& frame,
    const oa::present::scene::MeshDraw& mesh,
    const PackDraw& noted,
    PackDevice& device,
    bool covers
) {
    const auto pieces = oa::present::scene::pieces_of(frame, mesh);
    auto& kept = *noted.kept;
    Fold from;
    from(reinterpret_cast<uintptr_t>(mesh.model));
    from(mesh.pose_revision);
    for (const auto& piece : pieces)
        from(piece.flags);
    for (const auto& object : mesh.model->objects)
        for (const auto& face : object.faces)
            if (face.cursor != nullptr)
                from(face.cursor->frame_index);
    from(reinterpret_cast<uintptr_t>(mesh.cover));
    from(reinterpret_cast<uintptr_t>(noted.colours));
    from(mesh.team);
    from(mesh.lit);
    from(mesh.digger);
    from(mesh.silhouette ? 0x100u | *mesh.silhouette : 0u);
    from(noted.detail);
    from(noted.doubled);
    from(noted.tints);
    from(noted.erases);
    from(noted.cut);
    from(oa::present::colour_vision::mode_stamp());
    if (kept.drawn_from != from.number() || !kept.texture) {
        fill_pack_picture(active, mesh, pieces, noted);
        kept.drawn_from = from.number();
    }
    if (kept.width <= 0 || kept.height <= 0)
        return;
    lay_pack_picture(
        device, kept, noted.at, noted.body, noted.opacity, noted.detail, noted.filter, covers
    );
}

/// Lays the glow over a unit under construction, which the frame recorded in
/// the colours of its side's construction.
/// @param[in,out] active the match
/// @param noted what the walk noted of the unit
/// @param[in,out] device where it is laid
/// @param covers lay it without its mix
void draw_pack_glow(Setup& active, const PackDraw& noted, PackDevice& device, bool covers) {
    const auto& picture = *noted.glow_picture;
    auto& glow = active.pack_scratch;
    size_pack_picture(active, glow, picture.width, picture.height, noted.building->set.ramp);
    glow.image.origin_x = picture.origin_x;
    glow.image.origin_y = picture.origin_y;
    for (int32_t y = 0; y < glow.height; ++y)
        for (int32_t x = 0; x < glow.width; ++x) {
            const uint8_t index = picture.pixels[static_cast<std::size_t>(y * picture.width + x)];
            if (index != picture.transparency_index)
                glow.planes[static_cast<std::size_t>(y * glow.image.width + x)] = index;
        }
    constexpr uint8_t full_size = 1;
    lay_pack_picture(
        device, glow, noted.at, noted.glow, noted.glow_opacity, full_size, noted.filter, covers
    );
}

/// Draws the body of a unit a graphics pack gives the model of, on the
/// device a recorded frame is being drawn on: the shared raster fills the
/// unit's kept planes when what they show has changed
/// (oa::present::model_pipeline::draw_mesh), a death, the water or a digger's
/// ground then colours or cuts them as they do the game's own picture, and
/// the picture is laid at the unit's opacity. The glow over a unit under
/// construction follows it, and is all there is of a unit less than half
/// built. Bound as present::scene::PackDraws::body.
/// @param context the match
/// @param frame the frame being drawn
/// @param place the unit's place among the frame's meshes
/// @param[in,out] backend the device
/// @param covers lay it without its mix
void draw_pack_model(
    void* context,
    const present::scene::KingdomsFrame& frame,
    uint32_t place,
    present::core::SoftwareBackend& backend,
    bool covers
) {
    auto& active = match(context);
    paint_displayed_colours(active);
    const auto* noted = noted_pack_draw(active, place);
    if (noted == nullptr)
        return;
    PackDevice device{*active.software, backend};
    if (noted->shows_body)
        draw_pack_body(active, frame, frame.meshes[place], *noted, device, covers);
    if (noted->glow_picture != nullptr && noted->building != nullptr &&
        noted->building->set.ramp != nullptr)
        draw_pack_glow(active, *noted, device, covers);
}

/// Lays the shadow such a unit casts (oa::present::scene::MeshShadow::picture),
/// half and half with the ground or at the strength it fades in with. Bound
/// as present::scene::PackDraws::shadow, with the same arguments.
void draw_pack_shadow(
    void* context,
    const present::scene::KingdomsFrame& frame,
    uint32_t place,
    present::core::SoftwareBackend& backend,
    bool covers
) {
    auto& active = match(context);
    const auto* noted = noted_pack_draw(active, place);
    if (noted == nullptr || !noted->shows_shadow)
        return;
    const auto& picture = frame.meshes[place].shadow.picture;
    if (picture.rows.empty() || picture.width <= 0 || picture.height <= 0 ||
        picture.width > pack_picture_limit || picture.height > pack_picture_limit)
        return;
    auto& laid = active.pack_scratch;
    size_pack_picture(active, laid, picture.width, picture.height, noted->colours->set.ramp);
    laid.image.origin_x = static_cast<int16_t>(picture.origin_x);
    laid.image.origin_y = static_cast<int16_t>(picture.origin_y);
    const present::core::PictureRect whole{0, 0, picture.width - 1, picture.height - 1};
    if (!oa::present::drawing::decode_rle_rows(
            laid.planes.data(), laid.image.width, whole, picture.rows, whole
        ))
        return;
    // Whatever index the rows hold where the shadow falls, it darkens the
    // ground as the game's own does: with the first colour.
    constexpr uint8_t shadow_index = 0;
    const auto count = static_cast<std::size_t>(laid.image.width) * laid.image.height;
    for (auto& index : std::span(laid.planes).first(count))
        if (index != laid.image.key)
            index = shadow_index;
    PackDevice device{*active.software, backend};
    constexpr uint8_t full_size = 1;
    lay_pack_picture(
        device,
        laid,
        noted->shadow_at,
        noted->shadow,
        noted->shadow_opacity,
        full_size,
        false,
        covers
    );
}

} // namespace

namespace match_calls {

PackPicture& pack_picture(Setup& setup, MatchModel& model) {
    if (!model.pack) {
        if (setup.pack_spare.empty()) {
            model.pack = std::make_unique<PackPicture>();
        } else {
            model.pack = std::move(setup.pack_spare.back());
            setup.pack_spare.pop_back();
            model.pack->drawn_from = 0;
            model.pack->pose = 0;
            model.pack->pose_revision = 0;
        }
    }
    return *model.pack;
}

present::scene::PackDraws pack_draws(Setup& setup) {
    return {&setup, draw_pack_model, draw_pack_shadow};
}

present::core::PictureHooks model_picture_hooks(void* context) {
    present::core::PictureHooks pictures{};
    pictures.context = context;
    pictures.lock = [](void* owner) { (void)match(owner).software->acquire(); };
    pictures.unlock = [](void* owner) { match(owner).software->leave(); };
    pictures.release = [](void* owner, oa_ref32& handle) {
        match(owner).software->backend.release_surface(handle);
    };
    return pictures;
}

void bind_model_replacements(Setup& setup) {
    using oa::ui::engine_settings::Renderer;
    auto& packs = setup.packs;
    if (packs.player == nullptr || packs.player->graphics.empty()) {
        oa::present::gpu_world::bind_model_replacements(nullptr);
        return;
    }
    if (packs.user.empty()) {
        packs.user = packs.player->graphics.parent_path();
        packs.map = map_stem(setup.selected.strings[1]);
    }
    oa::app::bind_live_picture_replacements(
        packs.player->renderer().value_or(Renderer::software),
        packs.user,
        packs.map,
        {},
        oa::platform::kingdoms().id
    );
}

void bind_model_covers(Setup& setup) {
    present::model::index_model_textures(
        setup.game, setup.geometry, setup.textures, setup.profile.rules
    );
    for (int32_t i = 0; i < setup.game.side_count; ++i) {
        auto& side = setup.game.sides[i];
        const auto& assets = setup.sides.assets[i];
        const auto bind = [&](oa_ref32& cover, const data::defs_sides::SidePicture& picture) {
            if (!cover)
                return;
            auto& pictures = setup.animations;
            const auto file = pictures.open_gaf(*setup.catalogue.files, picture.file, side.palette);
            cover = present::model::add_cover_texture(
                setup.geometry, pictures.sequence(pictures.find(file, picture.frame))
            );
        };
        bind(side.stone, assets.stone);
        bind(side.frozen, assets.frozen);
    }
}

void load_shot_models(Setup& setup) {
    const auto& hooks = setup.scripts.hooks;
    for (const auto& weapon : setup.types.weapons)
        for (const auto* name : {&weapon.assets.model, &weapon.assets.veteran_model})
            if (!name->empty())
                std::ignore = hooks.geometry(hooks.context, *name);
}

void bind_models(Setup& setup) {
    // A team's parts of a replacement model take their shades from the
    // match's own team textures, which the first model loaded indexes.
    setup.profile.textures = &setup.geometry.texture_index;
    auto& hooks = setup.scripts.hooks;
    hooks.exists = [](void* owner, const char* path) {
        auto* file = match(owner).catalogue.files->open(path);
        if (!file)
            return false;
        AssetStore::close(file);
        return true;
    };
    hooks.geometry = [](void* owner, std::string_view name) {
        auto& state = match(owner);
        const std::string stem(name);
        char path[260]{};
        base::text::build_variant_path(
            path,
            "objects3d",
            stem.c_str(),
            "3DO",
            state.scripts.variant,
            [&](const char* candidate) { return state.scripts.hooks.exists(owner, candidate); }
        );
        return present::model::load_unit_geometry(
            state.game,
            state.geometry,
            state.textures,
            *state.catalogue.files,
            state.profile.rules,
            name,
            path
        );
    };
    hooks.empty_geometry = [](void* owner, std::string_view name) {
        auto& state = match(owner);
        *state.report << "objects3d/" << name
                      << ".3do is missing or cannot be read, so it is not drawn.\n";
        return present::model::empty_unit_geometry(
            state.game, state.geometry, state.textures, state.profile.rules, name
        );
    };
    hooks.height = [](void* owner, oa_ref32 root) {
        return present::model::render_max_piece_extent(match(owner).geometry, root);
    };
    hooks.allocate_object = [](void* owner, oa_ref32 root, oa_ref32 palette) {
        auto& state = match(owner);
        const auto slot = reserve_model(state);
        auto& instance = state.models[slot - 1];
        instance.geometry = &state.geometry.models.at(root);
        instance.state = present::model::render_alloc_model_object_state(
            slot, root, palette, instance.geometry->pieces()
        );
        instance.state->cache_owner =
            static_cast<oa_ref32>(1 + (slot - 1) * sizeof(KingdomsModelObject));
        return slot;
    };
    hooks.build_object =
        [](void* owner, oa_ref32 root, const formats::cob::CobProgram& image, KingdomsUnit& unit) {
            auto& state = match(owner);
            const auto slot = reserve_model(state);
            auto& definition = state.scripts.definitions[unit.def];
            const auto& assets = state.types.units.at(unit.def).assets;
            if (definition.shadow)
                definition.shadow = shadow_animation(state, assets);
            const std::vector<std::string_view> names(
                image.piece_names.begin(), image.piece_names.end()
            );
            const present::model::UnitModel model{
                unit.slot_index + 1u,
                unit,
                definition,
                names,
                state.animations.sequence(definition.shadow),
                true,
                state.fixed_view.pace.pace.refresh.detail_limit,
                present::model::ModelRefresh::detail_end
            };
            auto& build = reserve_emitter(state, slot);
            auto& instance = state.models[slot - 1];
            instance.geometry = &state.geometry.models.at(root);
            instance.state = present::model::render_build_unit_object_state(
                slot, root, model, &build, instance.geometry->pieces()
            );
            instance.state->cache_owner =
                static_cast<oa_ref32>(1 + (slot - 1) * sizeof(KingdomsModelObject));
            return slot;
        };
    setup.env.calls.release_script_machine = [](void* owner, oa_ref32 link) {
        auto& state = match(owner);
        auto& model = state.models.at(link - 1).state;
        if (!model)
            records::not_implemented("unit model release");
        state.models.at(link - 1).drawn.reset();
        state.models.at(link - 1).held = {};
        if (auto& pack = state.models.at(link - 1).pack)
            state.pack_spare.push_back(std::move(pack));
        present::model::PieceHooks release{};
        release.context = owner;
        release.drop_emitter = release_model_emitter;
        present::model::render_free_model_object_state(
            model, &state.active_types.pictures.memory, model_picture_hooks(owner), release
        );
    };
}

void bind_feature_assets(Setup& setup) {
    auto& host = setup.feature_host;
    host.user = &setup;
    host.open_picture = [](void* owner, const char* stem) {
        auto& state = match(owner);
        return state.animations.open_gaf(*state.catalogue.files, stem, state.game.feature_palette);
    };
    host.open_sequence = [](void* owner, oa_ref32 file, const char* name) {
        return match(owner).animations.find(file, name);
    };
    host.open_flame = [](void* owner, const char* name) {
        return animation(match(owner), name, name);
    };
    host.open_model = [](void* owner, const char* name) {
        return match(owner).scripts.hooks.geometry(owner, name);
    };
    host.open_burn_weapon = [](void* owner, const formats::tdf::Block* block) {
        auto& state = match(owner);
        const defs::LoadContext context{
            .movement = &state.movement,
            .sides = state.game.sides,
            .side_count = state.game.side_count,
            .lava_map = state.selected.lava_world == 1
        };
        return defs::add_weapon(&state.feature_weapons, block, &context);
    };
    host.mark_sequence = [](void* owner, oa_ref32 link, uint8_t mode) {
        set_feature_mode(*match(owner).animations.repeat_flags(link), mode);
    };
    host.start_cursor = [](void* owner, KingdomsFeatureCursor* cursor, oa_ref32 link) {
        present::model::start_picture_cursor(*cursor, match(owner).animations.sequence(link), link);
    };
    auto& hooks = setup.feature_objects.hooks;
    hooks.create_model = [](void* owner, oa_ref32 root, oa_ref32 palette) {
        auto& state = match(owner);
        // Side features name the palette itself. The scene takes its member slot.
        for (int32_t i = 0; i < state.game.side_count; ++i) {
            if (state.game.sides[i].palette == palette) {
                palette = static_cast<oa_ref32>(i + 1 + offsetof(KingdomsSide, palette));
                break;
            }
        }
        return state.scripts.hooks.allocate_object(owner, root, palette);
    };
    hooks.release_model = setup.env.calls.release_script_machine;
    hooks.release_effect = [](void* owner, oa_ref32 link, int32_t) {
        match(owner).feature_smoke.at(link - feature_smoke_base - 1).reset();
    };
    hooks.bind_bounds = [](void* owner, oa_ref32 slot, const sim::features::FeatureBounds& bounds) {
        auto& state = match(owner);
        auto& build = reserve_emitter(state, slot);
        present::model::bind_build_emitter(
            state.models.at(slot - 1).state->object,
            &build,
            bounds.unit,
            bounds.radius,
            bounds.height,
            bounds.range
        );
    };
}

MatchModel& match_model(void* owner, oa_ref32 link) {
    auto& models = match(owner).models;
    if (!link || link > models.size() || !models[link - 1].state)
        records::not_implemented("unit model");
    return models[link - 1];
}

sim::script::HostModel script_model(void* owner, oa_ref32 link) {
    auto& model = *match_model(owner, link).state;
    return {model.object, model.pieces};
}

oa_ref32 match_unit_ref(const Setup& state, const KingdomsUnit& unit) {
    return state.game.unit_array_begin +
           static_cast<oa_ref32>(unit.slot_index * sizeof(KingdomsUnit));
}

void launch_script_piece(void* owner, const sim::combat::SpreadBurst& burst) {
    auto& state = match(owner);
    auto& unit = *state.pieces.hooks.unit_for_ref(owner, burst.source);
    auto& model = match_model(owner, unit.script_machine);
    const auto table = model.table();
    const auto* definition = unit_definition(owner, unit);
    auto* storage = state.world_effects.manager.get();
    if (!definition || !storage || burst.subject >= table.pieces.size())
        records::not_implemented("script burst model");
    sim::script::calls::FlyingRequest request{};
    request.unit = burst.source;
    request.piece_index = static_cast<int32_t>(burst.subject);
    request.velocity = {burst.along, burst.across, burst.vertical};
    request.lifetime = burst.reach;
    request.carried = static_cast<uint32_t>(burst.primary);
    request.flags = burst.marks;
    auto& cache = storage->cache;
    sim::script::calls::FlyingHooks spray{};
    spray.context = owner;
    spray.make_emitter = make_spray;
    spray.place_emitter = place_spray;
    sim::combat::sim_forward_unit_blood(
        {storage->pool, {reinterpret_cast<uint8_t*>(&cache), sizeof(cache)}},
        request,
        unit,
        *definition,
        model.state->object,
        model.state->pieces.data(),
        state.visual.pixel_sampling,
        table.links,
        state.announcements.scripts,
        spray
    );
}

void append_sprite(Setup& active, const sim::map::CellPoint& position, oa_ref32 art) {
    auto& list = active.world_sprites;
    if (art && !list.returned) {
        const auto offset = active.sprite_nodes.size() * sizeof(effects::SpriteNode);
        if (offset > std::numeric_limits<oa_ref32>::max() - list.nodes.base)
            records::not_implemented("world sprite address");
        active.sprite_nodes.emplace_back();
        active.spare_sprites.resize(active.sprite_nodes.size() - 1);
        list.nodes.records = active.sprite_nodes;
        list.available = active.spare_sprites;
        list.available[list.returned++] = list.nodes.base + static_cast<oa_ref32>(offset);
    }
    effects::render_append_world_sprite(
        list, {position.x, position.y, position.z}, art, active.world_effects.pictures
    );
}

void script_effect(void* owner, KingdomsUnit& unit, uint32_t piece, int32_t code) {
    auto& state = match(owner);
    auto& model = match_model(owner, unit.script_machine);
    effects::PieceEffectHooks hooks{};

    struct Source {
        Setup& state;
        MatchModel& model;
        oa_ref32 slot{};
        KingdomsModelPiece piece{}; ///< the one asked for, in its present pose
    } source{state, model, unit.script_machine};

    // An effect without this bit runs between the piece's first two points. A mod's script can
    // name a piece that has no such points.
    constexpr uint32_t at_centre = 0x100;
    constexpr int32_t ends = 2;
    const auto geometry = model.geometry->pieces();
    const auto& node = geometry.node(geometry.context, model.state->pieces.at(piece).model);
    if (!(static_cast<uint32_t>(code) & at_centre) && node.vertex_count < ends)
        return;
    hooks.context = &source;
    hooks.visible = [](void* context, const KingdomsPlayer& viewer, const KingdomsUnit& actor) {
        return unit_in_sight(&static_cast<Source*>(context)->state, viewer, actor);
    };
    hooks.transform =
        [](void* context, const KingdomsUnit& actor, uint32_t index) -> const KingdomsModelPiece& {
        auto& [active, live, slot, piece] = *static_cast<Source*>(context);
        present::model::hold_pose(live.held, *live.state, actor);
        piece = live.state->pieces.at(index);
        piece.centre =
            present::model::held_centre(live.held, *live.state, index, live.geometry->pieces());
        return piece;
    };
    hooks.vertices = [](void* context, oa_ref32 ref) -> const KingdomsPoint* {
        const auto links = static_cast<Source*>(context)->model.table().links;
        return links.vertices(links.context, ref);
    };
    hooks.picture = [](void* context, const KingdomsPoint& position, oa_ref32 art) {
        auto& active = static_cast<Source*>(context)->state;
        append_sprite(active, {position.x, position.y, position.z}, art);
    };
    // Engine flames refresh the piece pose but draw nothing in Kingdoms.
    hooks.flame = [](void*, const KingdomsPoint&, const KingdomsPoint&, int32_t, int32_t, int32_t) {
    };
    hooks.wake = [](void* context,
                    const KingdomsPoint& from,
                    const KingdomsPoint& to,
                    int32_t period,
                    KingdomsModelObject& object) {
        auto& active = *static_cast<Source*>(context);
        auto& wake = active.model.wake;
        if (!object.wake_emitter) {
            const auto link = static_cast<oa_ref32>(Setup::model_count + active.slot);
            wake = std::make_unique<ModelWake>(
                active.slot, link, static_cast<oa_ref32>(ModelEmitter::wake)
            );
        }
        if (!wake)
            records::not_implemented("script wake");
        effects::ParticleSpawnHooks spawn{};
        spawn.context = &active.state;
        spawn.wake = [](void* data,
                        oa_ref32 link,
                        uint32_t count,
                        const KingdomsPoint& a,
                        const KingdomsPoint& b,
                        int32_t life) {
            auto& session = match(data);
            auto& target = model_wake(session, link);
            effects::WakeStore store{std::span(target.nodes).subspan(1), target.free_head};
            effects::render_spawn_nodes_along_segment(
                target.storage.slot.emitter.list, store, session.runtime_seed, count, a, b, life
            );
            target.free_head = store.free_head;
        };
        effects::render_make_fx_list(from, to, period, object, wake->storage, spawn);
    };
    const auto smoke = []<auto emit>() {
        return +[](void* context, const KingdomsPoint& point, KingdomsModelObject& object) {
            auto& active = *static_cast<Source*>(context);
            auto& ring = active.model.smoke;
            if (!object.smoke_emitter)
                ring =
                    std::make_unique<ModelSmoke>(static_cast<oa_ref32>(smoke_base + active.slot));
            if (!ring)
                records::not_implemented("model smoke storage");
            effects::ParticleSpawnHooks spawn{};
            spawn.context = &active.state;
            spawn.smoke = spawn_attached_smoke<KingdomsPoint, uint32_t, bool>;
            emit(point, &object, ring->storage, spawn);
        };
    };
    hooks.smoke = smoke.operator()<effects::render_construct_particle_emitter>();
    hooks.dark = smoke.operator()<effects::render_emit_dark_smoke>();
    hooks.steam = smoke.operator()<effects::render_emit_steam>();
    hooks.damage =
        [](void* context, const KingdomsPoint& at, int32_t size, KingdomsModelObject& object) {
            auto& active = *static_cast<Source*>(context);
            emit_fire(active.state, object, active.slot, at, size);
        };
    hooks.bubbles =
        [](void*, const KingdomsPoint& from, const KingdomsPoint& to, int32_t life, int32_t layer) {
            effects::render_submerged_bubbles(from, to, life, layer);
        };
    effects::render_emit_piece_fx(state.game, unit, model.state->object, piece, code, hooks);
}

void model_bounds(
    Setup& state,
    oa_ref32 root,
    sim::core::battle::AxisVector& low,
    sim::core::battle::AxisVector& high,
    int32_t recurse
) {
    namespace core = present::core;
    auto& model = state.geometry.models.at(root);
    const auto pieces = model.pieces();
    const auto node = std::bit_cast<core::PackedNode>(pieces.node(pieces.context, root));
    core::PictureAccess access{};
    access.context = &model;
    access.resolve = [](void* context, oa_ref32 ref) {
        auto& tree = *static_cast<present::model::LoadedGeometry*>(context);
        return &tree.bytes.at(ref - tree.root);
    };
    core::ModelPoint minimum{}, maximum{};
    core::render_accumulate_bounds(node, {}, minimum, maximum, recurse, access);
    low = {minimum.x, minimum.y, minimum.z};
    high = {maximum.x, maximum.y, maximum.z};
}

} // namespace match_calls

} // namespace oa::kingdoms::app
