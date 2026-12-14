// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The stage timers --bench reads (runtime_bench.cpp): how long each part of
// a match frame takes, and what the turned view's scene and atlas did, summed
// over the frames since the timers were cleared. The timers stay off in
// every other run: each mark is then one test of a flag, and nothing is read
// from the clock or written. The match frame is drawn on one thread, which
// alone marks and reads them; the turned view's scene passes, which run on
// the drawing threads at once, time themselves, and that thread adds their
// times in (add_nanoseconds, count_packed_materials).
#pragma once

#include "body_lod_counts.hpp"
#include "ground_index_build.hpp"
#include "scene_model_work_counts.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace oa::app::bench_timers {

/// A part of the match frame the timers measure. The order is the order of
/// the bench's STAGE lines.
enum class Stage : uint8_t {
    frame,             ///< render_match_surface, the whole match frame
    live_total,        ///< render_live_match_surface, the turned view
    scene_build,       ///< the turned view's scene, built on the processor
    survey,            ///< the terrain's survey and plan
    terrain,           ///< the terrain's tiles and triangles
    ground_sprites,    ///< the effect cards laid on the ground
    shadows,           ///< the units' shadows
    foundations,       ///< the buildings' foundations
    models,            ///< the units' and features' models
    projectiles,       ///< the projectiles
    sprites,           ///< the effect cards standing up
    particles,         ///< the particles
    water,             ///< the translucent units, the water and the rest
    gpu_total,         ///< the graphics card's frame, from check to download
    gpu_validate,      ///< the check of the frame's vertices
    gpu_upload,        ///< the copy into the upload buffer
    gpu_wait,          ///< the submission and the wait for the card
    gpu_download,      ///< the copy of the picture back
    rgb_copy,          ///< the picture's pixels into the match's layer
    picking,           ///< the pick's triangles, rebuilt while the card draws
    effects,           ///< the lights and the heat over the turned view, the processor's part
    overlays,          ///< draw_live_overlays
    match_setup,       ///< draw_match_surface before the interface
    match_hud,         ///< compose_match_hud
    match_plan,        ///< the frame's draw list
    match_post,        ///< the fog and the bars
    match_live,        ///< draw_match_surface's call of the turned view
    match_after,       ///< what lies over the battlefield: megamap, text
    selection,         ///< draw_live_selection
    unit_overlays,     ///< draw_live_unit_overlays
    on_screen_units,   ///< rebuild_on_screen_units
    cursor_pick,       ///< the pointer's pick of the unit under it
    effect_visibility, ///< the depth the effects test their lights against, on the processor
    card_overlay,      ///< the overlay of a turned frame on the card, sent for the card to add
    // The loop's pass (run_frame), part after part; together they make the
    // pass's "work" time.
    loop_events,        ///< the events and the housekeeping before and after the frame's update
    loop_update,        ///< the update before the match clock steps: camera, pads, pointer
    loop_ticks,         ///< the match clock's step: its ticks and what they leave to do
    loop_after_ticks,   ///< the update between the ticks and the drawing
    loop_prepare,       ///< render() before composing: the window, the tier, the renderers
    loop_compose,       ///< composing the frame on the processor, "draw" in +stats
    loop_present,       ///< uploading and presenting it, "present" in +stats
    loop_after_present, ///< the film frame and the frame hooks after the present
    // The present's parts.
    present_hud_upload,     ///< the Full tier's HUD layer uploaded
    present_overlay_upload, ///< the Full tier's overlay converted and uploaded
    card_frame,             ///< the Full tier's card frame built, its stages and pages included
    card_ground,            ///< the terrain's tiles, and the water's moved art
    card_fog,               ///< the fog's passes
    card_model_prepare,     ///< the model stage's images and polygons, on the drawing threads
    card_model_emit,        ///< the models' vertices emitted in the list's order
    card_model_gather_here, ///< of it, the draws the threads did not gather, gathered then
    card_model_write,       ///< of it, the gathered polygons written as the frame's vertices
    card_sprites,           ///< the sprite stage's vertices
    card_water,             ///< the water's objects and surface
    card_shadows,           ///< the model stage's shadows
    card_page_upload,       ///< the sprite and model pages' changed texels sent to the card
    card_world_quads,       ///< the painters' quads
    present_execute,        ///< the executor's calls of SDL's renderer for the card frame
    present_effects,        ///< the world effects over the card's picture
    present_overlay_draw,   ///< the painters' overlay laid over the card's picture
    present_layers,         ///< the HUD strips and the layers over the battlefield
    present_flush,          ///< SDL's queued commands run (SDL_FlushRenderer)
    present_card_wait,      ///< with card_sync, the wait for the card to finish the frame
    present_swap,           ///< SDL_RenderPresent
    count
};

/// Stages the timers measure.
inline constexpr std::size_t stage_count = static_cast<std::size_t>(Stage::count);

/// The source of a material inserted into the persistent scene atlas.
enum class MaterialKind : uint8_t {
    surface, ///< model, projectile and particle surfaces
    scenery, ///< map-bound or unanchored sprite art
    effect,  ///< world-anchored effect art
    light,   ///< sprite light masks
    shadow,  ///< sprite shadows and unit shadows spilled from frame rows
    count
};

/// Material classes counted independently of their drawing passes.
inline constexpr std::size_t material_kind_count = static_cast<std::size_t>(MaterialKind::count);
/// Stable names for persistent-material measurements.
inline constexpr std::array<std::string_view, material_kind_count> material_kind_names{
    "surface", "scenery", "effect", "light", "shadow"
};

/// A stage's name in the bench's lines, and whether it is part of the stage
/// listed before it.
struct StageName {
    std::string_view name{};
    bool nested{};
};

/// Each stage's name, by Stage. The names stay the same from one release to
/// the next, so that runs of different builds compare.
inline constexpr std::array<StageName, stage_count> stage_names{
    {{"frame(render_match_surface)", false},
     {"live_total", false},
     {"scene_build", false},
     {"survey+plan", true},
     {"terrain", true},
     {"ground_sprites", true},
     {"unit_shadows", true},
     {"foundations", true},
     {"models", true},
     {"projectiles", true},
     {"sprites", true},
     {"particles", true},
     {"water+rest", true},
     {"gpu_total", false},
     {"validate", true},
     {"upload_copy", true},
     {"submit+wait", true},
     {"download_copy", true},
     {"rgba_to_rgb", false},
     {"picking", false},
     {"effects", false},
     {"overlays(draw_live_overlays)", false},
     {"ds_setup", false},
     {"ds_hud(compose_match_hud)", false},
     {"ds_plan(draw list)", false},
     {"ds_post(fog,bars)", false},
     {"ds_live(render_live_match_surface)", false},
     {"ds_after(megamap,hud text)", false},
     {"ov_selection", false},
     {"ov_unit_overlays", false},
     {"ov_on_screen_units", false},
     {"cursor_pick", false},
     {"effect_visibility", true},
     {"overlay_on_card", false},
     {"loop.events", false},
     {"loop.update", false},
     {"loop.ticks", false},
     {"loop.after_ticks", false},
     {"loop.prepare", false},
     {"loop.compose(draw)", false},
     {"loop.present(present)", false},
     {"loop.after_present", false},
     {"present.hud_upload", false},
     {"present.overlay_upload", false},
     {"present.card_frame", false},
     {"card_ground", true},
     {"card_fog", true},
     {"card_model_prepare", true},
     {"card_model_emit", true},
     {"card_model_gather_here", true},
     {"card_model_write", true},
     {"card_sprites", true},
     {"card_water", true},
     {"card_shadows", true},
     {"card_page_upload", true},
     {"card_world_quads", true},
     {"present.execute", false},
     {"present.effects", false},
     {"present.overlay_draw", false},
     {"present.layers", false},
     {"present.flush", false},
     {"present.card_wait", false},
     {"present.swap", false}}
};

/// What the Full tier's card frames held and asked of SDL's renderer, summed
/// over the frames the card drew.
struct CardFrameCounts {
    double frames{};          ///< card frames drawn
    double vertices{};        ///< every vertex of the frames
    double model_vertices{};  ///< of them, the models'
    double sprite_vertices{}; ///< the sprites', particle squares' and lines'
    double shadow_vertices{}; ///< the model stage's shadows'
    double indices{};
    double batches{};
    double draw_calls{};      ///< SDL geometry calls
    double triangles{};       ///< triangles those calls drew
    double target_switches{}; ///< render targets bound; a change of target runs SDL's queue
    double queued_vertices{}; ///< vertices SDL copied into its queue, one an index drawn
    double page_bytes{};      ///< texel bytes sent to the card's pages
    double overlay_bytes{};   ///< bytes of the overlay's rows uploaded
    double target_pixels{};   ///< pixels of the world target drawn through, at its factor
    double model_draws{};     ///< the draw list's units and 3D features
    double threaded_draws{};  ///< of them, those the drawing threads gathered
};

/// What the timers have summed since they were last cleared.
struct Totals {
    /// The time in each stage; for a scene pass that runs on the drawing
    /// threads, the time it took on them.
    std::array<double, stage_count> milliseconds{};
    /// Materials packed into the atlas afresh, by the stage open as each was
    /// packed, and their texels.
    std::array<double, stage_count> materials_packed{};
    std::array<double, stage_count> texels_packed{};
    /// Successful persistent insertions, their texels, and the atlas's full-row
    /// span added by each insertion; a row may also hold other classes or terrain.
    std::array<double, material_kind_count> persistent_materials{};
    std::array<double, material_kind_count> persistent_texels{};
    std::array<double, material_kind_count> persistent_row_texels{};
    double ground_index_builds{}, ground_index_hits{}, ground_index_triangles{};
    double ground_index_wall_ms{}; ///< inclusive elapsed time of completed index builds
    double pose_capture_units{}, pose_capture_pieces{}, pose_vm_speed_triplets{};
    double terrain_squares_packed{}; ///< terrain tiles packed into the atlas
    double atlas_emptied{};          ///< frames whose atlas was emptied to fit
    double atlas_rows_uploaded{};    ///< atlas rows sent to the card
    double whole_atlas_uploads{};    ///< uploads of every row of the atlas
    double ground_revisions{};       ///< frames whose kept ground changed
    CardFrameCounts card{};          ///< the Full tier's card frames
};

/// Adds one set of card frame counts to another, each times a factor.
///
/// @param[in,out] sum the counts added to
/// @param more the counts added
/// @param factor 1 to add them, -1 to take them away
inline void
add_card_counts(CardFrameCounts& sum, const CardFrameCounts& more, double factor) noexcept {
    sum.frames += factor * more.frames;
    sum.vertices += factor * more.vertices;
    sum.model_vertices += factor * more.model_vertices;
    sum.sprite_vertices += factor * more.sprite_vertices;
    sum.shadow_vertices += factor * more.shadow_vertices;
    sum.indices += factor * more.indices;
    sum.batches += factor * more.batches;
    sum.draw_calls += factor * more.draw_calls;
    sum.triangles += factor * more.triangles;
    sum.target_switches += factor * more.target_switches;
    sum.queued_vertices += factor * more.queued_vertices;
    sum.page_bytes += factor * more.page_bytes;
    sum.overlay_bytes += factor * more.overlay_bytes;
    sum.target_pixels += factor * more.target_pixels;
    sum.model_draws += factor * more.model_draws;
    sum.threaded_draws += factor * more.threaded_draws;
}

/// Returns what the timers summed between two readings of their totals.
///
/// @param now the later reading
/// @param before the earlier one
/// @return each sum's growth from before to now
[[nodiscard]] inline Totals totals_since(const Totals& now, const Totals& before) noexcept {
    Totals growth{};
    for (std::size_t stage = 0; stage < stage_count; ++stage) {
        growth.milliseconds[stage] = now.milliseconds[stage] - before.milliseconds[stage];
        growth.materials_packed[stage] =
            now.materials_packed[stage] - before.materials_packed[stage];
        growth.texels_packed[stage] = now.texels_packed[stage] - before.texels_packed[stage];
    }
    for (std::size_t kind = 0; kind < material_kind_count; ++kind) {
        growth.persistent_materials[kind] =
            now.persistent_materials[kind] - before.persistent_materials[kind];
        growth.persistent_texels[kind] =
            now.persistent_texels[kind] - before.persistent_texels[kind];
        growth.persistent_row_texels[kind] =
            now.persistent_row_texels[kind] - before.persistent_row_texels[kind];
    }
    growth.terrain_squares_packed = now.terrain_squares_packed - before.terrain_squares_packed;
    growth.atlas_emptied = now.atlas_emptied - before.atlas_emptied;
    growth.atlas_rows_uploaded = now.atlas_rows_uploaded - before.atlas_rows_uploaded;
    growth.whole_atlas_uploads = now.whole_atlas_uploads - before.whole_atlas_uploads;
    growth.ground_revisions = now.ground_revisions - before.ground_revisions;
    growth.ground_index_builds = now.ground_index_builds - before.ground_index_builds;
    growth.ground_index_hits = now.ground_index_hits - before.ground_index_hits;
    growth.ground_index_triangles = now.ground_index_triangles - before.ground_index_triangles;
    growth.ground_index_wall_ms = now.ground_index_wall_ms - before.ground_index_wall_ms;
    growth.pose_capture_units = now.pose_capture_units - before.pose_capture_units;
    growth.pose_capture_pieces = now.pose_capture_pieces - before.pose_capture_pieces;
    growth.pose_vm_speed_triplets = now.pose_vm_speed_triplets - before.pose_vm_speed_triplets;
    growth.card = now.card;
    add_card_counts(growth.card, before.card, -1.0);
    return growth;
}

/// Adds one set of sums to another.
///
/// @param[in,out] sum the sums added to
/// @param more the sums added
inline void add_totals(Totals& sum, const Totals& more) noexcept {
    for (std::size_t stage = 0; stage < stage_count; ++stage) {
        sum.milliseconds[stage] += more.milliseconds[stage];
        sum.materials_packed[stage] += more.materials_packed[stage];
        sum.texels_packed[stage] += more.texels_packed[stage];
    }
    for (std::size_t kind = 0; kind < material_kind_count; ++kind) {
        sum.persistent_materials[kind] += more.persistent_materials[kind];
        sum.persistent_texels[kind] += more.persistent_texels[kind];
        sum.persistent_row_texels[kind] += more.persistent_row_texels[kind];
    }
    sum.terrain_squares_packed += more.terrain_squares_packed;
    sum.atlas_emptied += more.atlas_emptied;
    sum.atlas_rows_uploaded += more.atlas_rows_uploaded;
    sum.whole_atlas_uploads += more.whole_atlas_uploads;
    sum.ground_revisions += more.ground_revisions;
    sum.ground_index_builds += more.ground_index_builds;
    sum.ground_index_hits += more.ground_index_hits;
    sum.ground_index_triangles += more.ground_index_triangles;
    sum.ground_index_wall_ms += more.ground_index_wall_ms;
    sum.pose_capture_units += more.pose_capture_units;
    sum.pose_capture_pieces += more.pose_capture_pieces;
    sum.pose_vm_speed_triplets += more.pose_vm_speed_triplets;
    add_card_counts(sum.card, more.card, 1.0);
}

/// The scene of the last frame the turned view drew.
struct SceneCounts {
    double vertices{};         ///< every vertex of the frame
    double terrain_vertices{}; ///< the ground's vertices
    double models{};
    double sprites{};
    double particles{};
    double nano_particles{};
    double shadows{};
    double crop_cells{}; ///< terrain cells of the map part the frame surveys
    double supersample{};
    double card_models{}; ///< the models drawn on the card from their types' models
};

/// The timers' state.
struct Timers {
    bool on{}; ///< only --bench turns the timers on
    /// The frames wait for the card before each present (the view's
    /// card_sync), which present.card_wait times.
    bool card_sync{};
    Totals totals{};                                              ///< sums since the last clear()
    renderer_live_scene::GroundIndexBuilds ground_index_builds{}; ///< completed scene-build records
    SceneCounts last{};                                           ///< the last frame's scene
    double multisample{};        ///< the card's samples a pixel the last frame, as drawn
    uint64_t ground_revision{};  ///< the kept ground's revision last frame
    Stage open = Stage::count;   ///< the innermost Span running, which packing charges
    Stage marked = Stage::count; ///< the part of draw_match_surface under way
    uint64_t marked_since_ns{};  ///< when it began
};

/// The process's timers.
inline Timers timers{};

/// Unit representations emitted by the last completed benchmark frame.
inline BodyLodCounts body_counts{};

/// Independent model packets retained by the last completed benchmark frame.
inline SceneModelWorkCounts scene_model_work_counts{};

/// Reads the steady clock the timers measure by.
///
/// @return nanoseconds since the clock's epoch
[[nodiscard]] inline uint64_t now_ns() noexcept {
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                     std::chrono::steady_clock::now().time_since_epoch()
    )
                                     .count());
}

/// Adds the time since a start to a stage.
///
/// @param stage the stage
/// @param since_ns the start, from now_ns()
inline void add_time(Stage stage, uint64_t since_ns) noexcept {
    timers.totals.milliseconds[static_cast<std::size_t>(stage)] +=
        static_cast<double>(now_ns() - since_ns) / 1.0e6;
}

/// Times a stage from its construction to its destruction, or between
/// start() and stop(), while the timers are on. A stage started inside
/// another is the one packing charges until it stops.
class Span {
  public:

    /// Starts timing a stage.
    ///
    /// @param stage the stage
    explicit Span(Stage stage) noexcept : stage_(stage) { start(); }

    Span(const Span&) = delete;
    Span& operator=(const Span&) = delete;

    /// Stops timing, if it has not stopped.
    ~Span() { stop(); }

    /// Starts timing again after stop(); does nothing while timing, or
    /// while the timers are off.
    void start() noexcept {
        if (!timers.on || running_)
            return;
        running_ = true;
        outer_ = timers.open;
        timers.open = stage_;
        since_ns_ = now_ns();
    }

    /// Adds the time since the start to the stage and stops timing; does
    /// nothing when not timing.
    void stop() noexcept {
        if (!running_)
            return;
        running_ = false;
        add_time(stage_, since_ns_);
        timers.open = outer_;
    }

  private:

    Stage stage_{};
    Stage outer_ = Stage::count;
    uint64_t since_ns_{};
    bool running_{};
};

/// Ends the part of draw_match_surface under way, adding its time, and
/// begins another. Parts follow one another rather than nest.
///
/// @param stage the part that begins; Stage::count for none
inline void mark(Stage stage) noexcept {
    if (!timers.on)
        return;
    const uint64_t now = now_ns();
    if (timers.marked != Stage::count)
        timers.totals.milliseconds[static_cast<std::size_t>(timers.marked)] +=
            static_cast<double>(now - timers.marked_since_ns) / 1.0e6;
    timers.marked = stage;
    timers.marked_since_ns = now;
}

/// Ends the part of draw_match_surface under way, if any.
inline void end_marks() noexcept {
    mark(Stage::count);
}

/// Ends the part of draw_match_surface mark() began when it goes, however
/// its scope is left.
class MarkedParts {
  public:

    MarkedParts() = default;
    MarkedParts(const MarkedParts&) = delete;
    MarkedParts& operator=(const MarkedParts&) = delete;

    /// Ends the part under way.
    ~MarkedParts() { end_marks(); }
};

/// Counts a material packed into the atlas afresh, against the stage open.
///
/// @param texels the material's width times its height
inline void count_packed_material(uint64_t texels) noexcept {
    if (!timers.on || timers.open == Stage::count)
        return;
    const auto stage = static_cast<std::size_t>(timers.open);
    timers.totals.materials_packed[stage] += 1;
    timers.totals.texels_packed[stage] += static_cast<double>(texels);
}

/// Adds time a stage took on the drawing threads to it.
///
/// @param stage the stage
/// @param nanoseconds the time it took
inline void add_nanoseconds(Stage stage, uint64_t nanoseconds) noexcept {
    if (timers.on)
        timers.totals.milliseconds[static_cast<std::size_t>(stage)] +=
            static_cast<double>(nanoseconds) / 1.0e6;
}

/// Counts materials a stage packed into the atlas afresh on the drawing
/// threads against it.
///
/// @param stage the stage
/// @param materials the materials
/// @param texels their widths times their heights
inline void count_packed_materials(Stage stage, uint64_t materials, uint64_t texels) noexcept {
    if (!timers.on)
        return;
    timers.totals.materials_packed[static_cast<std::size_t>(stage)] +=
        static_cast<double>(materials);
    timers.totals.texels_packed[static_cast<std::size_t>(stage)] += static_cast<double>(texels);
}

/// Counts a terrain tile packed into the atlas.
inline void count_terrain_square() noexcept {
    if (timers.on)
        timers.totals.terrain_squares_packed += 1;
}

/// Counts an atlas emptied so that a frame's materials fit.
inline void count_atlas_emptied() noexcept {
    if (timers.on)
        timers.totals.atlas_emptied += 1;
}

/// Counts a successful persistent insertion on the frame's packing thread.
/// @param kind the material's source
/// @param texels its width times height
/// @param row_texels the full-row atlas span newly occupied by this insertion
inline void
count_persistent_material(MaterialKind kind, uint64_t texels, uint64_t row_texels) noexcept {
    if (!timers.on)
        return;
    const auto index = static_cast<std::size_t>(kind);
    timers.totals.persistent_materials[index] += 1;
    timers.totals.persistent_texels[index] += static_cast<double>(texels);
    timers.totals.persistent_row_texels[index] += static_cast<double>(row_texels);
}

/// Adds completed worker index work after the frame's workers have joined.
/// @param builds index bundles rebuilt from geometry
/// @param hits retained index bundles reused
/// @param triangles triangles read by rebuilds
/// @param nanoseconds inclusive wall time of those builds
inline void count_ground_indices(
    uint64_t builds, uint64_t hits, uint64_t triangles, uint64_t nanoseconds
) noexcept {
    if (!timers.on)
        return;
    timers.totals.ground_index_builds += static_cast<double>(builds);
    timers.totals.ground_index_hits += static_cast<double>(hits);
    timers.totals.ground_index_triangles += static_cast<double>(triangles);
    timers.totals.ground_index_wall_ms += static_cast<double>(nanoseconds) / 1.0e6;
}

/// Starts the bounded ground-build record list for one measured frame.
inline void clear_ground_index_builds() noexcept {
    timers.ground_index_builds.size = 0;
    timers.ground_index_builds.dropped = 0;
}

/// Takes worker records only after all scene passes have joined.
/// @param more the scene's bounded build records
inline void count_ground_index_builds(const renderer_live_scene::GroundIndexBuilds& more) noexcept {
    if (!timers.on)
        return;
    auto& into = timers.ground_index_builds;
    for (std::size_t index = 0; index < more.size; ++index)
        if (into.size < into.capacity)
            into.records[into.size++] = more.records[index];
        else
            ++into.dropped;
    into.dropped += more.dropped;
}

/// Counts poses actually captured and the bulk VM speed reads they required.
/// @param units newly captured unit poses
/// @param pieces model pieces in those poses
/// @param vm_speed_triplets actual script speed-triplet reads, including out-of-range zeros
inline void
count_pose_capture(uint64_t units, uint64_t pieces, uint64_t vm_speed_triplets) noexcept {
    if (!timers.on)
        return;
    timers.totals.pose_capture_units += static_cast<double>(units);
    timers.totals.pose_capture_pieces += static_cast<double>(pieces);
    timers.totals.pose_vm_speed_triplets += static_cast<double>(vm_speed_triplets);
}

/// Counts the atlas rows a frame sends to the card.
///
/// @param rows the rows sent
/// @param whole every row of the atlas was sent
inline void count_atlas_upload(uint32_t rows, bool whole) noexcept {
    if (!timers.on)
        return;
    timers.totals.atlas_rows_uploaded += rows;
    if (whole)
        timers.totals.whole_atlas_uploads += 1;
}

/// Adds a card frame the Full tier drew to the counts.
///
/// @param frame what the frame held and asked of SDL's renderer, its frames 1
inline void count_card_frame(const CardFrameCounts& frame) noexcept {
    if (timers.on)
        add_card_counts(timers.totals.card, frame, 1.0);
}

/// Keeps the scene of the frame just built, and counts a frame whose kept
/// ground has a revision other than the frame before's.
///
/// @param scene the frame's scene counts
/// @param ground_revision the kept ground's revision
inline void note_scene(const SceneCounts& scene, uint64_t ground_revision) noexcept {
    if (!timers.on)
        return;
    timers.last = scene;
    if (ground_revision != timers.ground_revision) {
        timers.totals.ground_revisions += 1;
        timers.ground_revision = ground_revision;
    }
}

/// Keeps the supersampling the card drew the last frame at.
///
/// @param supersample the factor
inline void note_supersample(uint32_t supersample) noexcept {
    if (timers.on)
        timers.last.supersample = supersample;
}

/// Keeps the samples a pixel the card's multisampling took the last frame.
///
/// @param samples 4 multisampled, or 1
inline void note_multisample(uint32_t samples) noexcept {
    if (timers.on)
        timers.multisample = samples;
}

/// Turns the timers on or off and clears what they have summed.
///
/// @param on whether the timers measure from now on
inline void reset(bool on) noexcept {
    const uint64_t ground_revision = timers.ground_revision;
    const SceneCounts last = timers.last;
    const double multisample = timers.multisample;
    timers = {};
    timers.on = on;
    // The scene, its samples and the ground's revision carry on from the
    // frames before.
    timers.ground_revision = ground_revision;
    timers.last = last;
    timers.multisample = multisample;
}

} // namespace oa::app::bench_timers
