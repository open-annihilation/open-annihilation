// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Airborne particles, point draws and animated effect textures.
#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/present/effects.hpp"

#include "oa/base/rand15.hpp"
#include "oa/kingdoms/present/view/projection.hpp"
#include "oa/sim/particles_shared/pool.hpp"
#include "oa/kingdoms/sim/features/picture_cursor.hpp"

#include <algorithm>
#include <bit>
#include <cstring>
#include <type_traits>

namespace oa::kingdoms::present::effects {

std::span<const std::string_view> not_implemented_render_effects_06() noexcept {
    return {};
}

namespace {
namespace packed = oa::kingdoms::sim::features::picture;

constexpr unsigned cell_shift = 8;
constexpr int32_t random_scale = oa::base::rand15::kRand15Max + 1;
constexpr uint32_t release_storage = 1;

using core::require_hook;

/// Stops at the bound of a store supplied by the owner.
[[noreturn]] void exhausted(const char* name) {
    std::fprintf(stderr, "full particle store: %s\n", name);
    std::abort();
}

/// Adds two signed coordinates with 32-bit wrap.
int32_t add(int32_t a, int32_t b) {
    return static_cast<int32_t>(uint32_t(a) + uint32_t(b));
}

/// Subtracts with 32-bit wrap.
int32_t difference(int32_t a, int32_t b) {
    return static_cast<int32_t>(uint32_t(a) - uint32_t(b));
}

/// Returns the signed magnitude with the same wrap at the negative limit.
int32_t magnitude(int32_t a) {
    return static_cast<int32_t>(std::abs(int64_t(a)));
}

/// Resolves a link in the contiguous node range.
template <class T>
ParticleNode<T>& node(ParticleRange<T>& store, oa_ref32 ref) {
    const uint32_t offset = ref - store.base;
    if (offset % sizeof(ParticleNode<T>) || offset / sizeof(ParticleNode<T>) >= store.nodes.size())
        exhausted("particle links");
    return store.nodes[offset / sizeof(ParticleNode<T>)];
}

/// Gets a free node or advances the store's high-water mark.
template <class T>
oa_ref32 allocate(ParticleRange<T>& store, const char* name) {
    if (store.available)
        return store.recycled[--store.available];
    if (store.used >= store.nodes.size())
        exhausted(name);
    return store.base + store.used++ * static_cast<uint32_t>(sizeof(ParticleNode<T>));
}

/// Links a new particle immediately before the sentinel.
template <class T>
void append(ParticleRange<T>& store, oa_ref32 head, const T& particle, const char* name) {
    auto& sentinel = node(store, head);
    const oa_ref32 previous = sentinel.previous;
    const oa_ref32 ref = allocate(store, name);
    auto& entry = node(store, ref);
    entry.next = head;
    entry.previous = previous ? previous : ref;
    sentinel.previous = ref;
    node(store, entry.previous).next = ref;
    entry.particle = particle;
}

/// Moves a point by one tick of velocity.
CellPoint move_point(CellPoint p, CellPoint v) {
    return {add(p.x, v.x), add(p.y, v.y), add(p.z, v.z)};
}

/// Writes visible points in list order, leaving the specular word untouched.
template <class T>
void draw_points(
    const ParticleChain& emitter,
    ParticleStore<T>& store,
    std::span<TerrainVertex> vertices,
    const KingdomsGame& game,
    Rect32 clip,
    const core::PictureHooks& picture,
    const PointPlaces& places
) {
    const auto link = [&](oa_ref32 ref) -> ParticleNode<T>& {
        if (!ref || ref > store.nodes.size())
            exhausted("particle links");
        return store.nodes[ref - 1];
    };
    require_hook(picture.lock, "lock_renderer", not_implemented)(picture.context);
    size_t count = 0;
    for (oa_ref32 ref = link(emitter.sentinel).next; ref != emitter.sentinel;
         ref = link(ref).next) {
        auto& particle = link(ref).particle;
        view::ParticlePoint projected{};
        projected.position = particle.position;
        const bool visible = std::is_same_v<T, SprayParticle>
                                 ? view::render_spray_point_visible(game, clip, projected)
                                 : view::render_particle_point_visible(game, clip, projected);
        particle.screen_x = projected.screen.x;
        particle.screen_y = projected.screen.y;
        if (!visible)
            continue;
        if (count >= vertices.size())
            exhausted("point vertices");
        if (places.add) {
            const CellPoint place = particle.position;
            places.add(places.context, place);
        }
        auto& v = vertices[count++];
        v.rhw = 1.0f;
        v.colour = particle.colour;
        v.x = static_cast<float>(particle.screen_x);
        v.v = 0;
        v.u = 0;
        v.y = static_cast<float>(particle.screen_y);
        v.z = static_cast<float>(particle.depth);
    }
    if (count) {
        constexpr int32_t point_state = 1, points = 1;
        require_hook(picture.state, "point_state", not_implemented)(
            picture.context, point_state, 0
        );
        require_hook(picture.fan, "draw_points", not_implemented)(
            picture.context, points, vertices.first(count)
        );
    }
    require_hook(picture.unlock, "unlock_renderer", not_implemented)(picture.context);
}

} // namespace

void render_free_spray_variant_tables(SprayState& state) {
    data::defs_effects::reset(&state.flames);
}

void render_destroy_smoke_and_spray_emitters(SprayState& state, const ParticleHooks& hooks) {
    if (state.splash)
        require_hook(hooks.destroy, "destroy_splash", not_implemented)(
            hooks.context, state.splash, release_storage
        );
    state.splash = 0;
    if (state.smoke)
        require_hook(hooks.destroy, "destroy_smoke", not_implemented)(
            hooks.context, state.smoke, release_storage
        );
    state.smoke = 0;
    render_free_spray_variant_tables(state);
}

bool render_step_smoke_emitter(const SprayState& state, const ParticleHooks& hooks) {
    return require_hook(hooks.step, "render_cull_dead_effects", not_implemented)(
               hooks.context, state.smoke
           ) != 0;
}

bool render_add_particle_velocity(CircleParticle& particle) {
    particle.position = move_point(particle.position, particle.velocity);
    particle.life = difference(particle.life, 1);
    return particle.life > 0;
}

HailParticle& render_init_particle_animation(
    HailParticle& particle,
    CellPoint position,
    CellPoint velocity,
    ParticleSequence sequence,
    int32_t landing,
    int32_t interval,
    const KingdomsGame& game
) {
    particle.position = position;
    particle.velocity = velocity;
    particle.landing = landing;
    packed::bind(particle.animation, sequence.frames, sequence.ref);
    particle.interval = interval;
    if (interval >= 0)
        particle.next_smoke = game.sim_tick;
    return particle;
}

bool render_step_particle_gravity(
    HailParticle& particle,
    WorldEffects& world,
    std::span<const sim::map::MapPlot> plots,
    const formats::gaf::Sequence& frames,
    const SprayState& state,
    const ParticleHooks& hooks
) {
    const auto& game = world.game;
    constexpr unsigned world_shift = 16;
    constexpr int32_t no_light = -1;
    particle.position = move_point(particle.position, particle.velocity);
    particle.velocity.y = difference(particle.velocity.y, game.gravity);
    const int32_t ground = sim::map::map_ground_height(game, plots, particle.position);
    if ((particle.position.y >> world_shift) <= ground) {
        particle.position.y =
            int32_t((uint32_t(ground) << world_shift) | uint16_t(particle.position.y));
        render_forward_spawn_effect(world, particle.position, particle.landing, no_light);
        return false;
    }
    packed::step(particle.animation, &frames);
    if (particle.next_smoke <= game.sim_tick) {
        require_hook(hooks.smoke, "render_spawn_smoke", not_implemented)(
            hooks.context, state.smoke, 1, particle.position, 0, 0, 0
        );
        particle.next_smoke += uint32_t(particle.interval);
    }
    return true;
}

void render_spawn_velocity_burst(
    ParticleEmitter& emitter,
    ParticleRange<HailParticle>& store,
    uint32_t count,
    const CellPoint& point,
    ParticleSequence sequence,
    int32_t landing,
    int32_t interval,
    const KingdomsGame& game
) {
    constexpr CellPoint offset{0x320000, 0x3e80000, 0x320000};
    constexpr CellPoint speed{-0x28000, -0x320000, -0x28000};
    if (emitter.count + count > emitter.limit)
        count = emitter.limit - emitter.count;
    HailParticle particle{};
    while (count) {
        render_init_particle_animation(
            particle, move_point(point, offset), speed, sequence, landing, interval, game
        );
        append(store, emitter.head, particle, "hail");
        --count;
        ++emitter.count;
    }
}

ListParticle&
render_init_list_particle(ListParticle& particle, CellPoint point, ParticleSequence sequence) {
    particle.position = point;
    packed::bind(particle.animation, sequence.frames, sequence.ref);
    return particle;
}

bool render_xform_and_flag(ListParticle& particle, const formats::gaf::Sequence& frames) {
    packed::step(particle.animation, &frames);
    return particle.animation.sequence != 0;
}

void render_fill_emitter_to_cap(
    ParticleEmitter& emitter,
    ParticleRange<ListParticle>& store,
    uint32_t count,
    const CellPoint& point,
    ParticleSequence sequence
) {
    if (emitter.count + count > emitter.limit)
        count = emitter.limit - emitter.count;
    ListParticle particle{};
    while (count) {
        render_init_list_particle(particle, point, sequence);
        append(store, emitter.head, particle, "stationary particles");
        --count;
        ++emitter.count;
    }
}

bool render_step_spray_freelist(
    SprayEmitter& emitter,
    SprayStore& store,
    const KingdomsGame& game,
    std::span<const sim::map::MapPlot> plots,
    ParticleChain& splashes,
    ParticleStore<SplashParticle>& spots
) {
    return oa::sim::particles_shared::step_particles(
        store.drops, emitter.list, [&](SprayParticle& particle) {
            return render_step_falling_particle(game, plots, particle, splashes, spots);
        }
    );
}

void render_draw_spray_particles(
    const ParticleChain& emitter,
    ParticleStore<SprayParticle>& store,
    std::span<TerrainVertex> vertices,
    const KingdomsGame& game,
    Rect32 clip,
    const core::PictureHooks& picture,
    const PointPlaces& places
) {
    draw_points(emitter, store, vertices, game, clip, picture, places);
}

void render_draw_visible_particles(
    const ParticleChain& emitter,
    ParticleStore<SplashParticle>& store,
    std::span<TerrainVertex> vertices,
    const KingdomsGame& game,
    Rect32 clip,
    const core::PictureHooks& picture,
    const PointPlaces& places
) {
    draw_points(emitter, store, vertices, game, clip, picture, places);
}

namespace {

/// Draws one velocity with the signed product rounded toward zero after wrapping.
int32_t sample_velocity(int32_t low, int32_t high) {
    const uint32_t draw = uint32_t(oa::base::rand15::rand15());
    const int32_t product = int32_t(draw * (uint32_t(high) - uint32_t(low)));
    return add(low, product / random_scale);
}

/// Returns a row-major cell index in the effect's byte plane.
uint32_t cell(int32_t width, int32_t x, int32_t y) {
    return uint32_t(y) * uint32_t(width) + uint32_t(x);
}

/// Tests the interior, leaving an extra row below for rising effects.
bool interior(const KingdomsEffect& effect, int32_t x, int32_t y) {
    return x > 0 && x < difference(effect.width, 1) && y > 0 && y < difference(effect.height, 2);
}

} // namespace

void render_sample_two_ranges(const KingdomsEmitterSpray& emitter, GridParticle& particle) {
    particle.x = emitter.x;
    particle.y = emitter.y;
    particle.dx = sample_velocity(emitter.dx_min, emitter.dx_max);
    particle.dy = sample_velocity(emitter.dy_min, emitter.dy_max);
}

void render_displace_midpoint_grid(
    const KingdomsEffect& effect,
    std::span<uint8_t> grid,
    int32_t x,
    int32_t y,
    int32_t value,
    int32_t end_x,
    int32_t end_y,
    int32_t end_value,
    int32_t depth
) {
    while (x != end_x || y != end_y) {
        int32_t mx = add(x, end_x) / 2;
        int32_t my = add(y, end_y) / 2;
        const int32_t mv = add(value, end_value) / 2;
        const int32_t product =
            int32_t(uint32_t(oa::base::rand15::rand15()) * uint32_t(depth) * 2u);
        const int32_t displacement = difference(product / random_scale, depth);
        if (difference(end_x, x) < magnitude(difference(end_y, y)))
            mx = add(mx, displacement);
        else
            my = add(my, displacement);
        if (interior(effect, mx, my))
            grid[cell(effect.width, mx, my)] = uint8_t(mv);
        if (depth > 1)
            --depth;
        if (difference(mx, x) > 1 || magnitude(difference(my, y)) > 1)
            render_displace_midpoint_grid(effect, grid, x, y, value, mx, my, mv, depth);
        if (difference(end_x, mx) < 2 && magnitude(difference(end_y, my)) < 2)
            return;
        x = mx;
        y = my;
        value = mv;
    }
}

void render_stamp_effect_line(
    const KingdomsEmitterLightning& emitter,
    const KingdomsEffect& effect,
    std::span<uint8_t> grid,
    GridParticle& particle
) {
    particle.x = emitter.x;
    particle.y = emitter.y;
    particle.dx = 0;
    particle.dy = 0;
    int32_t x = emitter.x >> cell_shift, y = emitter.y >> cell_shift;
    int32_t end_x = emitter.x1 >> cell_shift, end_y = emitter.y1 >> cell_shift;
    if (end_x < x) {
        std::swap(x, end_x);
        std::swap(y, end_y);
    }
    constexpr int32_t max_depth = 8, cells_per_level = 4;
    const int32_t depth =
        std::min(max_depth, std::max(end_x - x, magnitude(end_y - y)) / cells_per_level);
    const int32_t value = effect.start_intensity >> cell_shift;
    const int32_t far_value = emitter.fade ? 0 : value;
    grid[cell(effect.width, x, y)] = uint8_t(value);
    grid[cell(effect.width, end_x, end_y)] = uint8_t(far_value);
    render_displace_midpoint_grid(effect, grid, x, y, value, end_x, end_y, far_value, depth);
}

namespace {

/// Reads the three decimal components of an effect colour in file order.
uint32_t read_colour(const formats::tdf::Block* block, const char* key) {
    const char* text = formats::tdf::find_value(block, key);
    if (!text)
        return 0;
    constexpr unsigned channels = 3, bits_per_channel = 8;
    constexpr int decimal = 10;
    uint32_t result = 0;
    for (unsigned i = 0; i < channels; ++i) {
        char* next = nullptr;
        const long component = std::strtol(text, &next, decimal);
        result |= uint32_t(uint8_t(component)) << (i * bits_per_channel);
        text = next;
    }
    return result;
}

/// Clears the three references of the emitter range.
void clear_emitters(KingdomsEffect& effect) {
    effect.emitters_begin = 0;
    effect.emitters_end = 0;
    effect.emitters_cap = 0;
}

/// Counts the live entries in the emitter range.
uint32_t emitter_count(const KingdomsEffect& effect) {
    return effect.emitters_begin ? (effect.emitters_end - effect.emitters_begin) / sizeof(oa_ref32)
                                 : 0;
}

/// Resolves the operation table and calls the matching packed record's operation.
template <class Operation>
auto visit_emitter(const EffectStore& store, oa_ref32 ref, Operation operation) {
    const uint32_t offset = ref - store.first_emitter;
    const auto index = offset / sizeof(oa_ref32);
    if (offset % sizeof(oa_ref32) || index >= store.records.size())
        exhausted("texture emitter references");
    void* record = store.records[index].storage.data();
    TextureOperations type{};
    std::memcpy(&type, record, sizeof type);
    switch (type) {
    case TextureOperations::lightning:
        return operation(*static_cast<KingdomsEmitterLightning*>(record));
    case TextureOperations::spray:
        return operation(*static_cast<KingdomsEmitterSpray*>(record));
    case TextureOperations::burst:
        return operation(*static_cast<KingdomsEmitterBurst*>(record));
    default:
        not_implemented("texture emitter operations");
    }
}

/// Links an empty list to its sentinel.
void start_list(KingdomsEffect& effect, ParticleRange<GridParticle>& store) {
    effect.tail_byte = effect.this_high_byte;
    const oa_ref32 ref = allocate(store, "effect sentinel");
    auto& head = node(store, ref);
    head.next = ref;
    head.previous = ref;
    effect.list_head = ref;
    effect.tail_d = 0;
}

/// Returns a detached node to the owner.
void release_node(ParticleRange<GridParticle>& store, oa_ref32 ref) {
    if (store.available >= store.recycled.size())
        exhausted("free grid nodes");
    store.recycled[store.available++] = ref;
}

/// Removes one particle without disturbing the order of the others.
void erase_particle(KingdomsEffect& effect, ParticleRange<GridParticle>& store, oa_ref32 ref) {
    auto& entry = node(store, ref);
    node(store, entry.previous).next = entry.next;
    node(store, entry.next).previous = entry.previous;
    release_node(store, ref);
    --effect.tail_d;
}

constexpr unsigned reference_shift = 24;

} // namespace

void render_release_effect_texture(KingdomsEffect& effect, const core::PictureHooks& picture) {
    if (!effect.palette_handle)
        return;
    require_hook(picture.lock, "lock_renderer", not_implemented)(picture.context);
    require_hook(picture.release_palette, "release_palette", not_implemented)(
        picture.context, effect
    );
    require_hook(picture.unlock, "unlock_renderer", not_implemented)(picture.context);
}

bool render_read_effect_color_keys(
    KingdomsEffect& effect, const formats::tdf::Block* block, const core::PictureHooks& picture
) {
    namespace tdf = formats::tdf;
    if (!block)
        return false;
    for (int32_t i = 0; i < int32_t(tdf::child_count(block)); ++i) {
        const auto* child = tdf::child_at(block, uint32_t(i));
        core::PaletteEdit edit{};
        if (tdf::compare_nocase(child->name, "color") == 0) {
            edit.first = tdf::get_int(child, "index", 0);
            edit.start = read_colour(child, "color");
        } else if (tdf::compare_nocase(child->name, "ramp") == 0) {
            edit.ramp = 1;
            edit.first = tdf::get_int(child, "startIndex", 0);
            edit.start = read_colour(child, "startColor");
            edit.last = tdf::get_int(child, "endIndex", 0);
            edit.end = read_colour(child, "endColor");
            if (edit.last < edit.first)
                return false;
        } else
            return false;
        if (uint32_t(edit.first) >= OA_KINGDOMS_PALETTE_COUNT ||
            uint32_t(edit.last) >= OA_KINGDOMS_PALETTE_COUNT)
            return false;
        core::render_write_palette_ramp(effect, edit, 0, picture);
    }
    require_hook(picture.lock, "lock_renderer", not_implemented)(picture.context);
    if (effect.palette_handle)
        require_hook(picture.release_palette, "release_palette", not_implemented)(
            picture.context, effect
        );
    effect.palette_handle = require_hook(picture.create_palette, "create_palette", not_implemented)(
        picture.context, effect
    );
    require_hook(picture.unlock, "unlock_renderer", not_implemented)(picture.context);
    return true;
}

KingdomsEffect& render_construct_capped_effect(
    KingdomsEffect& effect, EffectStore& store, const core::PictureHooks& picture
) {
    constexpr int32_t default_cap = 1024, initial_intensity = 4096, fade_per_tick = -256;
    effect.this_high_byte = uint8_t(store.self >> reference_shift);
    clear_emitters(effect);
    core::render_clear_palette(effect, picture);
    start_list(effect, store.particles);
    effect.name = 0;
    effect.width = 0;
    effect.height = 0;
    effect.surface = 0;
    effect.pitch = 0;
    effect.anchor_x = 0;
    effect.anchor_y = 0;
    effect.max_particles = default_cap;
    effect.start_intensity = initial_intensity;
    effect.fade_speed = fade_per_tick;
    effect.rise = 0;
    effect.translucent = 0;
    effect.tail_b = 0;
    effect.tail_c = 0;
    effect.tail_e = 0;
    effect.tail_a = 0;
    return effect;
}

KingdomsEffect& render_copy_effect(
    KingdomsEffect& effect,
    EffectStore& store,
    const KingdomsEffect& source,
    const EffectStore& original,
    const ParticleHooks& hooks
) {
    const auto& picture = hooks.picture;
    effect.this_high_byte = uint8_t(original.self >> reference_shift);
    clear_emitters(effect);
    std::array<uint32_t, OA_KINGDOMS_PALETTE_COUNT> palette{};
    std::memcpy(palette.data(), source.palette, sizeof(source.palette));
    core::render_copy_palette_256(effect, palette, picture);
    start_list(effect, store.particles);
    effect.name = 0;
    if (source.name) {
        store.name = original.name;
        effect.name = store.name_ref;
    }
    effect.width = source.width;
    effect.height = source.height;
    effect.surface = source.surface;
    effect.pitch = source.pitch;
    effect.anchor_x = source.anchor_x;
    effect.anchor_y = source.anchor_y;
    effect.max_particles = source.max_particles;
    effect.start_intensity = source.start_intensity;
    effect.fade_speed = source.fade_speed;
    effect.rise = source.rise;
    effect.translucent = source.translucent;
    std::memcpy(effect.packed, source.packed, sizeof(effect.packed));
    const uint32_t count = emitter_count(source);
    if (count) {
        // Single inserts start with one reference and double the array whenever it fills.
        const uint32_t capacity = std::bit_ceil(count);
        store.emitters = std::make_unique<oa_ref32[]>(capacity);
        effect.emitters_begin = store.emitters_ref;
        effect.emitters_cap = store.emitters_ref + capacity * uint32_t(sizeof(oa_ref32));
    }
    for (uint32_t i = 0; i < count; ++i) {
        if (i >= store.records.size())
            exhausted("texture emitters");
        std::span<std::byte> storage = store.records[i].storage;
        auto* copy = visit_emitter(original, original.emitters[i], [&](const auto& emitter) {
            return render_make_texture_emitter(storage, store.self, emitter.name, &emitter);
        });
        store.emitters[i] = copy ? store.first_emitter + i * uint32_t(sizeof(oa_ref32)) : 0;
        effect.emitters_end = store.emitters_ref + (i + 1) * uint32_t(sizeof(oa_ref32));
    }
    const uint32_t cells = uint32_t(effect.width) * uint32_t(effect.height);
    const uint32_t bytes = effect.surface * effect.pitch * uint32_t(sizeof(uint16_t));
    store.grid = std::make_unique<uint8_t[]>(cells);
    effect.tail_b = store.grid_ref;
    store.pixels = std::make_unique<uint16_t[]>(bytes / sizeof(uint16_t));
    effect.tail_c = store.pixels_ref;
    require_hook(picture.lock, "lock_renderer", not_implemented)(picture.context);
    constexpr int32_t effect_surface = 3;
    effect.tail_a = require_hook(picture.upload, "upload_effect", not_implemented)(
        picture.context,
        effect_surface,
        int32_t(effect.surface),
        int32_t(effect.pitch),
        store.pixels.get(),
        0,
        0
    );
    effect.tail_e = 0;
    require_hook(picture.unlock, "unlock_renderer", not_implemented)(picture.context);
    return effect;
}

void render_destroy_effect(KingdomsEffect& effect, EffectStore& store, const ParticleHooks& hooks) {
    for (uint32_t i = 0; i < emitter_count(effect); ++i) {
        const oa_ref32 emitter = store.emitters[i];
        if (emitter)
            require_hook(hooks.destroy, "destroy_texture_emitter", not_implemented)(
                hooks.context, emitter, release_storage
            );
    }
    store.grid.reset();
    store.pixels.reset();
    if (effect.name)
        std::string{}.swap(store.name);
    const auto& picture = hooks.picture;
    if (effect.tail_a) {
        require_hook(picture.lock, "lock_renderer", not_implemented)(picture.context);
        oa_ref32 handle = effect.tail_a;
        require_hook(picture.release, "release_surface", not_implemented)(picture.context, handle);
        effect.tail_a = handle;
        require_hook(picture.unlock, "unlock_renderer", not_implemented)(picture.context);
    }
    auto& particles = store.particles;
    auto& head = node(particles, effect.list_head);
    while (head.next != effect.list_head)
        erase_particle(effect, particles, head.next);
    release_node(particles, effect.list_head);
    effect.list_head = 0;
    effect.tail_d = 0;
    render_release_effect_texture(effect, picture);
    store.emitters.reset();
    clear_emitters(effect);
}

bool render_diffuse_particle_grid(
    KingdomsEffect& effect, EffectStore& store, uint8_t refill, const ParticleHooks& hooks
) {
    auto& particles = store.particles;
    const auto& head = node(particles, effect.list_head);
    for (oa_ref32 ref = head.next; ref != effect.list_head;) {
        auto& entry = node(particles, ref);
        auto& p = entry.particle;
        p.x = add(p.x, p.dx);
        p.y = add(p.y, p.dy);
        p.intensity = add(p.intensity, p.fade);
        const oa_ref32 next = entry.next;
        if (p.intensity < 1 || !interior(effect, p.x >> cell_shift, p.y >> cell_shift))
            erase_particle(effect, particles, ref);
        ref = next;
    }

    // Bottom to top, left to right. The next average sees earlier writes.
    const int32_t width = effect.width;
    auto* grid = store.grid.get();
    constexpr int32_t bottom_margin = 3;
    constexpr unsigned average_shift = 2;
    for (int32_t row = difference(effect.height, bottom_margin); row > 0; --row) {
        const int32_t source = row + (effect.rise != 0);
        for (int32_t x = 1; x < difference(width, 1); ++x) {
            const auto center = cell(width, x, source);
            const int32_t sum = grid[center - uint32_t(width)] + grid[center + uint32_t(width)] +
                                grid[center - 1] + grid[center + 1];
            grid[cell(width, x, row)] = uint8_t(sum >> average_shift);
        }
    }

    if (refill && effect.tail_d < uint32_t(effect.max_particles) && emitter_count(effect)) {
        const uint32_t first = effect.tail_e;
        do {
            const oa_ref32 ref = store.emitters[effect.tail_e];
            visit_emitter(store, ref, [&](auto& emitter) {
                int32_t countdown = emitter.update_rate_copy;
                const auto due = require_hook(hooks.due, "texture_emitter_due", not_implemented)(
                    hooks.context, ref, emitter.update_rate, countdown
                );
                emitter.update_rate_copy = countdown;
                if (!due)
                    return;
                GridParticle p{};
                p.intensity = effect.start_intensity;
                p.fade = effect.fade_speed;
                using Emitter = std::remove_reference_t<decltype(emitter)>;
                if constexpr (std::is_same_v<Emitter, KingdomsEmitterLightning>) {
                    const auto cells = uint32_t(width) * uint32_t(effect.height);
                    render_stamp_effect_line(emitter, effect, {grid, cells}, p);
                } else if constexpr (std::is_same_v<Emitter, KingdomsEmitterSpray>) {
                    render_sample_two_ranges(emitter, p);
                } else {
                    require_hook(hooks.emit_burst, "emit_texture_burst", not_implemented)(
                        hooks.context, emitter, p
                    );
                }
                append(particles, effect.list_head, p, "texture particles");
                ++effect.tail_d;
            });
            effect.tail_e = (effect.tail_e + 1) % emitter_count(effect);
        } while (effect.tail_d < uint32_t(effect.max_particles) && effect.tail_e != first);
    }
    for (oa_ref32 ref = head.next; ref != effect.list_head; ref = node(particles, ref).next) {
        const auto& p = node(particles, ref).particle;
        grid[cell(width, p.x >> cell_shift, p.y >> cell_shift)] =
            uint8_t(p.intensity >> cell_shift);
    }
    const auto& picture = hooks.picture;
    require_hook(picture.lock, "lock_renderer", not_implemented)(picture.context);
    require_hook(picture.refresh, "refresh_effect", not_implemented)(
        picture.context, effect.tail_a
    );
    const uint32_t count = effect.tail_d;
    require_hook(picture.unlock, "unlock_renderer", not_implemented)(picture.context);
    return count != 0;
}

} // namespace oa::kingdoms::present::effects
