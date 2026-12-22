// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "campaign.hpp"
#include "input_script.hpp"
#include "match_keys.hpp"
#include "skirmish.hpp"
#include "terrain.hpp"
#include "oa/app/shell/posed_materials.hpp"
#include "oa/base/bytes.hpp"
#include "oa/base/sha256.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/defs_effects/animations.hpp"
#include "oa/kingdoms/present/scene/frame.hpp"
#include "oa/kingdoms/sim/core/battle.hpp"
#include "oa/present/model_pipeline.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <iostream>
#include <iterator>
#include <optional>
#include <sstream>
#include <string_view>

namespace {

// clang-format off
// Reference cases, generated: set gpjvknwnmz, 4 cases. Do not edit by hand.
enum ShadowPictureBuffer : int8_t { shadow_picture_archive, shadow_picture_key, shadow_picture_sequences };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShadowPictureRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ShadowPictureCase {
    const char* name{};
    ShadowPictureRef file{};
    ShadowPictureRef search{};
    uint16_t archive_count{};
    uint16_t archive_palette{};
    uint32_t archive_binding{};
    ShadowPictureRef archive_links[17]{};
    uint8_t key_letters[13]{};
    ShadowPictureRef result{};
    /// Index into shadow_picture_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ShadowPictureCase shadow_picture_cases[] = {
    {"weaponshad01", {shadow_picture_archive, 0}, {shadow_picture_key, 0}, 17u, 1u, 90u, {{shadow_picture_sequences, 23600}, {shadow_picture_sequences, 23688}, {shadow_picture_sequences, 23792}, {shadow_picture_sequences, 23912}, {shadow_picture_sequences, 23960}, {shadow_picture_sequences, 24040}, {shadow_picture_sequences, 24176}, {shadow_picture_sequences, 24296}, {shadow_picture_sequences, 24416}, {shadow_picture_sequences, 24536}, {shadow_picture_sequences, 24656}, {shadow_picture_sequences, 24752}, {shadow_picture_sequences, 24872}, {shadow_picture_sequences, 24992}, {shadow_picture_sequences, 25096}, {shadow_picture_sequences, 25192}, {shadow_picture_sequences, 25288}}, {119u, 101u, 97u, 112u, 111u, 110u, 115u, 104u, 97u, 100u, 48u, 49u, 0u}, {shadow_picture_sequences, 23912}, 0, 1},
    {"WeaponShad02", {shadow_picture_archive, 0}, {shadow_picture_key, 0}, 17u, 1u, 91u, {{shadow_picture_sequences, 23600}, {shadow_picture_sequences, 23688}, {shadow_picture_sequences, 23792}, {shadow_picture_sequences, 23912}, {shadow_picture_sequences, 23960}, {shadow_picture_sequences, 24040}, {shadow_picture_sequences, 24176}, {shadow_picture_sequences, 24296}, {shadow_picture_sequences, 24416}, {shadow_picture_sequences, 24536}, {shadow_picture_sequences, 24656}, {shadow_picture_sequences, 24752}, {shadow_picture_sequences, 24872}, {shadow_picture_sequences, 24992}, {shadow_picture_sequences, 25096}, {shadow_picture_sequences, 25192}, {shadow_picture_sequences, 25288}}, {87u, 101u, 97u, 112u, 111u, 110u, 83u, 104u, 97u, 100u, 48u, 50u, 0u}, {shadow_picture_sequences, 23960}, 1, 1},
    {"WEAPONSHAD01", {shadow_picture_archive, 0}, {shadow_picture_key, 0}, 17u, 1u, 92u, {{shadow_picture_sequences, 23600}, {shadow_picture_sequences, 23688}, {shadow_picture_sequences, 23792}, {shadow_picture_sequences, 23912}, {shadow_picture_sequences, 23960}, {shadow_picture_sequences, 24040}, {shadow_picture_sequences, 24176}, {shadow_picture_sequences, 24296}, {shadow_picture_sequences, 24416}, {shadow_picture_sequences, 24536}, {shadow_picture_sequences, 24656}, {shadow_picture_sequences, 24752}, {shadow_picture_sequences, 24872}, {shadow_picture_sequences, 24992}, {shadow_picture_sequences, 25096}, {shadow_picture_sequences, 25192}, {shadow_picture_sequences, 25288}}, {87u, 69u, 65u, 80u, 79u, 78u, 83u, 72u, 65u, 68u, 48u, 49u, 0u}, {shadow_picture_sequences, 23912}, 2, 1},
    {"weaponshad00", {shadow_picture_archive, 0}, {shadow_picture_key, 0}, 17u, 1u, 93u, {{shadow_picture_sequences, 23600}, {shadow_picture_sequences, 23688}, {shadow_picture_sequences, 23792}, {shadow_picture_sequences, 23912}, {shadow_picture_sequences, 23960}, {shadow_picture_sequences, 24040}, {shadow_picture_sequences, 24176}, {shadow_picture_sequences, 24296}, {shadow_picture_sequences, 24416}, {shadow_picture_sequences, 24536}, {shadow_picture_sequences, 24656}, {shadow_picture_sequences, 24752}, {shadow_picture_sequences, 24872}, {shadow_picture_sequences, 24992}, {shadow_picture_sequences, 25096}, {shadow_picture_sequences, 25192}, {shadow_picture_sequences, 25288}}, {119u, 101u, 97u, 112u, 111u, 110u, 115u, 104u, 97u, 100u, 48u, 48u, 0u}, {-1, 0}, 3, 1},
};
enum ShadowPictureCalled : uint8_t { shadow_picture_calls_prepare };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ShadowPictureCall {
    ShadowPictureCalled called{};
    uint8_t argument_count{};
    ShadowPictureRef arguments[2]{};
    ShadowPictureRef result{};
};
inline constexpr ShadowPictureCall shadow_picture_calls[] = {
    {shadow_picture_calls_prepare, 2, {{shadow_picture_sequences, 23912}, {-1, 90}}, {-1, 0}},
    {shadow_picture_calls_prepare, 2, {{shadow_picture_sequences, 23960}, {-1, 91}}, {-1, 0}},
    {shadow_picture_calls_prepare, 2, {{shadow_picture_sequences, 23912}, {-1, 92}}, {-1, 0}},
    {shadow_picture_calls_prepare, 2, {{-1, 0}, {-1, 93}}, {-1, 0}},
};
// End of reference cases gpjvknwnmz.
// clang-format on

/// Match the installed shadow directory and the palette bound to each frame.
void check_shadows(const oa::AssetStore& store) {
    for (const auto& c : shadow_picture_cases) {
        oa::kingdoms::data::defs_effects::AnimationCache pictures;
        const auto file = pictures.open_gaf(store, "shadows", c.archive_binding);
        OA_CHECK(file != 0);
        const auto link = pictures.find(file, reinterpret_cast<const char*>(c.key_letters));
        const auto& prepare = shadow_picture_calls[c.first_call];
        OA_CHECK(c.call_count == 1 && prepare.arguments[0].offset == c.result.offset);
        if (c.result.buffer != shadow_picture_sequences) {
            OA_CHECK(!link && !pictures.sequence(link));
            continue;
        }
        OA_CHECK(link && link <= c.archive_count);
        if (link && link <= c.archive_count)
            OA_CHECK(c.archive_links[link - 1].offset == c.result.offset);
        const auto* sequence = pictures.sequence(link);
        OA_CHECK(sequence && !sequence->frames.empty());
        if (sequence)
            for (const auto& frame : sequence->frames)
                OA_CHECK(frame.palette_handle == prepare.arguments[1].offset);
    }
}

/// At the end of this move a mixed sight cell crosses the upper right of the
/// commander's rectangular picture, clear of the actual posed faces.
void inspect_battle(
    void* context, const oa::app::GroundView& view, std::span<uint32_t> pixels, std::ostream&
) {
    *static_cast<bool*>(context) = true;
    view.software(view.context, pixels);
    std::vector<uint32_t> page(pixels.size());
    std::vector<oa::app::GroundMaterial> materials;
    std::vector<oa::app::PosedLayer> posed;
    view.finish(view.context, page, {.standing = &materials, .posed = &posed});
    OA_CHECK(view.world && view.profile);
    if (!view.world || !view.profile)
        return;
    std::ranges::move(
        oa::app::posed_materials(*view.world, *view.profile, posed).materials,
        std::back_inserter(materials)
    );
    size_t corners = 0, standing = 0;
    bool textured = false;
    for (const auto& m : materials) {
        OA_CHECK(m.pixels.size() == static_cast<size_t>(m.width) * m.height);
        OA_CHECK(m.triangles.size() % 3 == 0);
        if (m.triangles.empty()) {
            ++standing;
            continue;
        }
        corners += m.triangles.size();
        textured |= m.pixels.size() > 1;
        for (const auto& v : m.triangles) {
            OA_CHECK(v.u >= 0 && v.u < static_cast<float>(m.width));
            OA_CHECK(v.v >= 0 && v.v < static_cast<float>(m.height));
            const float y = v.z - v.elevation * 0.5F;
            OA_CHECK(v.x >= 0 && v.x < static_cast<float>(view.window->width));
            OA_CHECK(y >= 0 && y < static_cast<float>(view.window->height));
        }
    }
    OA_CHECK(standing == 3);
    OA_CHECK(corners == 241 * 3);
    OA_CHECK(textured);
    OA_CHECK(std::any_of(materials.begin(), materials.end(), [](const auto& m) {
        return !m.triangles.empty() &&
               std::any_of(m.pixels.begin(), m.pixels.end(), [](uint32_t colour) {
                   return (colour >> 24) != 0;
               });
    }));
}

/// Holds each shot of the recorded frame against the picture the software
/// painter made of it, which is submitted straight after it.
void inspect_shots(
    void* context, const oa::app::GroundView& view, std::span<uint32_t> pixels, std::ostream&
) {
    namespace battle = oa::kingdoms::sim::core::battle;
    namespace scene = oa::present::scene;
    *static_cast<bool*>(context) = true;
    view.software(view.context, pixels);
    OA_CHECK(view.world);
    if (!view.world)
        return;
    const auto& frame =
        static_cast<const oa::kingdoms::present::scene::KingdomsFrame&>(*view.world);
    size_t shots = 0;
    for (size_t i = 0; i < frame.draws.size(); ++i) {
        if (frame.draws[i].kind != scene::DrawKind::projectile)
            continue;
        ++shots;
        const auto& shot = frame.projectiles.at(frame.draws[i].index);
        const bool painted =
            i + 1 < frame.draws.size() && frame.draws[i + 1].kind == scene::DrawKind::commit;
        OA_CHECK(painted && shot.body.object && !shot.body.faces.faces.empty());
        if (!painted || !shot.body.object)
            continue;
        const auto& turn = shot.body.turn;
        oa::present::model_pipeline::Bounds bounds(true);
        for (const auto& vertex : shot.body.object->vertices) {
            battle::AxisVector at{};
            battle::sim_rotate_vector_three_axes(
                {-vertex.x, vertex.y, -vertex.z}, at, {turn.xy, turn.xz, turn.yz}
            );
            const auto shown = oa::present::model_pipeline::project_fixed(
                shot.position.x + at.x,
                shot.position.y + at.y,
                at.z - shot.position.z,
                1,
                false,
                false
            );
            bounds.extend(shown.x, shown.y);
        }
        const auto& quad = frame.layers.at(frame.draws[i + 1].index);
        OA_CHECK(quad.vertices[0].x == static_cast<float>(bounds.min_x));
        OA_CHECK(quad.vertices[0].y == static_cast<float>(bounds.min_y));
        OA_CHECK(quad.vertices[2].x == static_cast<float>(bounds.max_x));
        OA_CHECK(quad.vertices[2].y == static_cast<float>(bounds.max_y));
    }
    OA_CHECK(shots == 4);
}

/// Four shots cross the first chapter's field as Emen meets the zombie.
void chapter_shots(oa::AssetStore& store) {
    using namespace oa::kingdoms;
    auto game = std::make_unique<KingdomsGame>();
    app::Campaign story(store, *game);
    ui::screens_campaign::Progress progress;
    std::vector<std::string> reports;
    const auto home = oa::test::make_scratch_directory("battle-picture-chapter");
    OA_CHECK(story.open(store, reports, home, {.progress = &progress}).empty());
    for (const char letter : {'W', 'a', 'l', 'k'})
        story.journal.key(letter);
    story.journal.click("OK");
    story.journal.click("ChangeUser");
    story.journal.click("BookOfDarien", true);
    story.journal.resume_page("book of darien.tdf", 1);
    OA_CHECK(story.read_orders(store).empty());
    const app::MatchMove moves[]{{1, 72, 81, 116}};
    bool inspected = false, completed = false;
    app::GroundPicture picture{{&inspected, inspect_shots, true}};
    story.moves = moves;
    picture.view_unit = 72;
    app::BattleKeyboard keyboard{};
    std::optional<present::surface::Frame> frame{std::in_place, 640, 480};
    std::string report;
    const auto problem = app::check_terrain(
        keyboard,
        store,
        "chapter",
        true,
        205,
        frame,
        report,
        completed,
        7,
        {},
        &story,
        false,
        &picture
    );
    if (!problem.empty())
        std::cerr << problem << '\n';
    OA_CHECK(problem.empty() && completed && inspected);
    OA_CHECK(report.find("Linked shot pictures: 4.") != std::string::npos);
}

/// Hash the displayed samples in BGRA order on every host.
void check_colours(std::span<const uint32_t> pixels, std::string_view expected) {
    std::vector<uint8_t> samples(pixels.size_bytes());
    for (size_t i = 0; i < pixels.size(); ++i)
        oa::base::bytes::store_le32(samples.data() + i * sizeof(uint32_t), pixels[i]);
    OA_CHECK(oa::base::sha256::digest_of(samples) == oa::base::sha256::parse_hex(expected));
}

enum class Encounter { flight, fire, shore, yard };

/// Inspect the layered spell pictures, shadows and unit plates.
template <Encounter scene>
void inspect_effects(
    void* context, const oa::app::GroundView& view, std::span<uint32_t> pixels, std::ostream&
) {
    *static_cast<bool*>(context) = true;
    view.software(view.context, pixels);
    std::vector<uint32_t> page(pixels.size());
    std::vector<oa::app::GroundMaterial> materials;
    std::vector<oa::app::GroundLabel> labels;
    std::vector<oa::app::PosedLayer> posed;
    view.finish(view.context, page, {.standing = &materials, .labels = &labels, .posed = &posed});
    if constexpr (scene == Encounter::yard) {
        // The shot at the coast is outside the shipyard camera.
        OA_CHECK(labels.empty());
        return;
    }
    // A shot crosses the shore toward the ship. Its half-blended shadow at
    // ground height must stay in the terrain page, below both flight layers.
    // The shot comes over the shore from the Taros monarch in the east, which
    // has closed with the ship by now, and the second layer is the fire of
    // an earlier hit on the ship's deck.
    if constexpr (scene == Encounter::shore) {
        check_colours(pixels, "c390a5bdf4dcaae34709533ec468a5d16b306591b02d50cb8d89d49ed15b7f2c");
        check_colours(page, "e73c4c3a3f0e930ae28beb80db45b1a12641d8a2d377ec5336a82e5606e93df6");
        OA_CHECK(labels.size() == 1);
        if (labels.size() == 1)
            OA_CHECK(labels[0].x == 1449 && labels[0].elevation == 86 && labels[0].z == 3826);
        return;
    }
    constexpr bool burning = scene == Encounter::fire;
    // The shot and its glow, or the four flames of the burning gate, then
    // the gate's plate and the king's.
    constexpr size_t layers = burning ? 6 : 4;
    OA_CHECK(labels.size() == layers);
    if (labels.size() != layers)
        return;
    const auto check_layer = [&](size_t index,
                                 int x,
                                 int elevation,
                                 int z,
                                 int left,
                                 int top,
                                 unsigned width,
                                 unsigned height,
                                 int covered,
                                 unsigned alpha = 255) {
        const auto& label = labels[index];
        OA_CHECK(label.x == x && label.elevation == elevation && label.z == z);
        const auto& m = label.picture;
        OA_CHECK(m.left == left && m.top == top && m.width == width && m.height == height);
        OA_CHECK(std::count_if(m.pixels.begin(), m.pixels.end(), [](auto c) {
                     return c != 0;
                 }) == covered);
        OA_CHECK(std::all_of(m.pixels.begin(), m.pixels.end(), [alpha](auto c) {
            return !c || (c >> 24) == alpha;
        }));
    };
    // Check the full software frame, the ground draws isolated on black,
    // then the sight-shaded pictures in submission order. Equal coverage
    // alone would miss a flame blended twice or a damaged bar still green.
    constexpr std::string_view flight[]{
        "a49bea0851318790448aa6fb14493fd58116622f91e34c32e0d8b4e1a3bb1554",
        "6d8ae855319141e6c173b957d1d32ec15cf622d2a179fce2e63878ad410e026c",
        "488320d5b818e786f91c765ec0aaea66d226a3f058f1594a1ae816a3fa8021be",
        "cc7861fdfa20d12c14e20d7efc92b2f5b15d66d5c3ae23749e1bf6e7dd116326",
        "1fbd55a9f3a387f73e5a719241871cdaf0456894e22aa1fa2cb00ffb4234d292",
        "7fd16c0e44e3bd6b40dd8d62353812f804170b386917a02cf59d0d0f878cb592"
    };
    constexpr std::string_view fire[]{
        "2f8c189a42b7597d761a4c0290f6380a4a4a95138dbc68ccb6e9ad36c21ca9fc",
        "7cb5face4dc1c45eecea2b6d633b80de5b82a92e56647b04d0780c0002ff0438",
        "217693116b31c80fffbc603e4000c0d85b60c3aaad1f88c1e4662f712346b37f",
        "a7bd591d3cc7f03d1cb5571d42ccee3cc3b7214deae2136eaffad442d8d84f7e",
        "217693116b31c80fffbc603e4000c0d85b60c3aaad1f88c1e4662f712346b37f",
        "a7bd591d3cc7f03d1cb5571d42ccee3cc3b7214deae2136eaffad442d8d84f7e",
        "cb9dc28a681b4bfac3ef6aa4bc8a9050c42411adad2e1b4a5f13388fb9c7dce7",
        "ffb7ad5bb5fefa4b74a25ae01d3cb157025a21e9c30e6b4f8316cef6aabe6ff3"
    };
    const std::span<const std::string_view> colours =
        burning ? std::span<const std::string_view>(fire)
                : std::span<const std::string_view>(flight);
    check_colours(pixels, colours[0]);
    check_colours(page, colours[1]);
    for (size_t i = 0; i < labels.size(); ++i)
        check_colours(labels[i].picture.pixels, colours[i + 2]);
    if constexpr (burning) {
        // Four separate half-blended flames along the gate, from its west
        // tower to its east tower, in two sizes.
        check_layer(0, 2178, 100, 601, 168, 179, 21, 49, 545, 128);
        check_layer(1, 2211, 138, 571, 209, 143, 9, 33, 165, 128);
        check_layer(2, 2299, 138, 571, 289, 130, 21, 49, 545, 128);
        check_layer(3, 2336, 161, 553, 334, 114, 9, 33, 165, 128);
        // The king has stepped west of the gate.
        check_layer(4, 2256, 63, 576, 240, 225, 32, 5, 160);
        check_layer(5, 2128, 63, 568, 112, 217, 32, 5, 160);
    } else {
        // The flight picture and glow share a world point, east of the
        // gate on the way from the enemy monarch.
        check_layer(0, 2276, 86, 605, 257, 214, 39, 38, 236);
        check_layer(1, 2276, 86, 605, 266, 213, 21, 30, 318);
        // The king has stepped west of the gate.
        check_layer(2, 2256, 63, 576, 240, 225, 32, 5, 160);
        check_layer(3, 2128, 63, 568, 112, 217, 32, 5, 160);
    }
}

/// Draw the packed ground the way the snapshot capture does, so the
/// present that repacks it runs.
void draw_sample(
    void* context, const oa::app::GroundView& view, std::span<uint32_t> pixels, std::ostream&
) {
    *static_cast<bool*>(context) = true;
    view.software(view.context, pixels);
}

/// Draw the packed ground the way the shell's software presenter does:
/// the ground pass, then the window overlay carrying the panels over it.
void draw_sample_presented(
    void* context, const oa::app::GroundView& view, std::span<uint32_t> pixels, std::ostream&
);

/// The original's packed words keep bit 15 as their writers left it: clear
/// from the terrain ramps (its palette pack stores no high bit) and set
/// only where a writer marks a word opaque, as its copy-mode fill stores
/// 0x8000. A present that sets the bit on every word invents a frame-wide
/// difference the corpus frames do not have.
void check_sample_bits(oa::AssetStore& store) {
    using namespace oa::kingdoms;
    app::BattleKeyboard keyboard{};
    std::optional<present::surface::Frame> frame{std::in_place, 640, 480};
    std::string report;
    bool completed = false, drawn = false;
    app::GroundPicture picture{{&drawn, draw_sample, true}};
    const auto problem = app::check_terrain(
        keyboard,
        store,
        "Alkhest Quadrille",
        true,
        100,
        frame,
        report,
        completed,
        7,
        {},
        nullptr,
        false,
        &picture
    );
    if (!problem.empty())
        std::cerr << problem << '\n';
    OA_CHECK(problem.empty() && completed && drawn);
    OA_CHECK(frame && frame->width() == 640 && frame->height() == 480);
    if (!frame)
        return;
    const auto total = static_cast<std::size_t>(frame->pixel_count());
    const auto set = std::count_if(frame->pixels(), frame->pixels() + total, [](uint16_t word) {
        return (word & 0x8000u) != 0;
    });
    OA_CHECK(set > 0);
    OA_CHECK(static_cast<std::size_t>(set) < total);
    // The corpus reference frames (battle-taros-taros and battle-zhon-zhon,
    // tick 300) carry the bit on every word of the bottom bar and on every
    // word of its first row, which sits inside the playfield: the panels
    // own those words even where they cover the field. A present that
    // takes the bit from a playfield rectangle leaves that row clear.
    const auto stride = static_cast<std::size_t>(frame->stride());
    const auto row_set = [&](std::size_t row) {
        return std::count_if(
            frame->pixels() + row * stride,
            frame->pixels() + (row + 1) * stride,
            [](uint16_t word) { return (word & 0x8000u) != 0; }
        );
    };
    OA_CHECK(row_set(431) == static_cast<std::ptrdiff_t>(stride));
    std::size_t bar_set = 0;
    for (std::size_t row = 432; row < 480; ++row)
        bar_set += static_cast<std::size_t>(row_set(row));
    OA_CHECK(bar_set == 48 * stride);
}

/// The build scene at the captured tick, driven by the corpus scene's own
/// clicks (select the monarch, its build bar, the tower ground). The build
/// grid covers the bottom of the playfield, and its words keep their own
/// high bit there.
void check_build_grid(oa::AssetStore& store) {
    using namespace oa::kingdoms;
    app::BattleKeyboard keyboard{};
    bool drawn = false;
    app::GroundPicture picture{{&drawn, draw_sample_presented, true}};
    // The corpus build scene's own clicks: the monarch's build bar, then
    // the ground where the Watch Tower rises, then the pointer at rest.
    const auto click = [](std::size_t tick, int32_t x, int32_t y) {
        return std::pair<std::size_t, app::MenuEvent>{
            tick, app::MenuEvent{app::MenuEvent::Kind::press, x, y, 0}
        };
    };
    const auto release = [](std::size_t tick, int32_t x, int32_t y) {
        return std::pair<std::size_t, app::MenuEvent>{
            tick, app::MenuEvent{app::MenuEvent::Kind::release, x, y, 0}
        };
    };
    picture.view_unit = 135;
    picture.input = {
        click(397, 256, 185),
        release(397, 256, 185),
        click(399, 224, 405),
        release(399, 224, 405),
        click(401, 352, 185),
        release(401, 352, 185),
        {403, app::MenuEvent{app::MenuEvent::Kind::move, 120, 300, 0}},
    };
    std::optional<present::surface::Frame> frame{std::in_place, 640, 480};
    std::string report;
    bool completed = false;
    const auto problem = app::check_terrain(
        keyboard,
        store,
        "Inner Circle",
        true,
        900,
        frame,
        report,
        completed,
        1,
        {},
        nullptr,
        false,
        &picture
    );
    if (!problem.empty())
        std::cerr << problem << '\n';
    OA_CHECK(problem.empty() && completed && drawn);
    OA_CHECK(frame && frame->width() == 640 && frame->height() == 480);
    if (!frame)
        return;
    const auto stride = static_cast<std::size_t>(frame->stride());
    // The build grid rectangle (240..431, 383..423) carries the high bit on
    // all 7,872 words in the corpus reference frame battle-build-aramon
    // (tick 900), because the panel owns them where they cover the playfield.
    std::size_t grid_set = 0;
    for (std::size_t row = 383; row <= 423; ++row)
        for (std::size_t i = 240; i <= 431; ++i)
            grid_set += (frame->pixels()[row * stride + i] & 0x8000u) != 0;
    OA_CHECK(grid_set == 7872);
}

/// Draw the packed ground the way the shell's software presenter does:
/// the ground pass, then the window overlay carrying the panels over it.
void draw_sample_presented(
    void* context, const oa::app::GroundView& view, std::span<uint32_t> pixels, std::ostream&
) {
    *static_cast<bool*>(context) = true;
    view.software(view.context, pixels);
    if (view.window) {
        const auto overlay = view.window->overlay;
        for (std::size_t i = 0; i < overlay.size() && i < pixels.size(); ++i)
            if (overlay[i] >> 24)
                pixels[i] = overlay[i];
    }
}

/// Taros's narrow end cap pulls its unit-info group left when the bottom
/// bar aligns it, so its gauge backgrounds land seven pixels left of their
/// file positions; the other sides' caps clamp the group back to the file
/// position. The frame below pins the aligned Taros panel.
void check_taros_gauges(oa::AssetStore& store) {
    using namespace oa::kingdoms;
    app::BattleKeyboard keyboard{};
    bool drawn = false;
    app::GroundPicture picture{{&drawn, draw_sample_presented, true}};
    const app::SkirmishSides sides{"Taros", "Aramon"};
    std::optional<present::surface::Frame> frame{std::in_place, 640, 480};
    std::string report;
    bool completed = false;
    const auto problem = app::check_terrain(
        keyboard,
        store,
        "Alkhest Quadrille",
        true,
        300,
        frame,
        report,
        completed,
        1,
        {},
        nullptr,
        false,
        &picture,
        nullptr,
        &sides
    );
    if (!problem.empty())
        std::cerr << problem << '\n';
    OA_CHECK(problem.empty() && completed && drawn);
    OA_CHECK(frame && frame->width() == 640 && frame->height() == 480);
    if (!frame)
        return;
    // Expected words read from the corpus reference frame
    // battle-taros-taros (tick 300): the bottom bar rows (432..479), where
    // the aligned unit-info group backgrounds land. The bar's 30,720 words
    // all carry the high bit in that frame.
    const auto stride = static_cast<std::size_t>(frame->stride());
    std::vector<uint8_t> samples(48 * stride * sizeof(uint16_t));
    for (std::size_t row = 432; row < 480; ++row)
        for (std::size_t i = 0; i < stride; ++i)
            oa::base::bytes::store_le16(
                samples.data() + ((row - 432) * stride + i) * sizeof(uint16_t),
                frame->pixels()[row * stride + i]
            );
    OA_CHECK(
        oa::base::sha256::digest_of(samples) ==
        oa::base::sha256::parse_hex(
            "dfedc2d2c7ec113270821926b792e4b5c6c852211703104e21fe631a12c1cd1e"
        )
    );
    std::size_t bar_set = 0;
    for (std::size_t row = 432; row < 480; ++row)
        for (std::size_t i = 0; i < stride; ++i)
            bar_set += (frame->pixels()[row * stride + i] & 0x8000u) != 0;
    OA_CHECK(bar_set == 48 * stride);
}

/// Checks that a finished tower can keep its player in the game after the king is lost.
void monarch_loss(oa::AssetStore& store) {
    using namespace oa::kingdoms;
    app::BattleKeyboard keyboard{};
    const app::MatchMove orders[]{
        {1, 54, 34, 164, "ARAAT"}, {1200, 54, 48, 164}, {1800, 54, 0, 0, {}, true}
    };
    app::GroundPicture picture{};
    picture.moves = orders;
    auto rules = app::skirmish_settings();
    rules.random_start_locations = 0;
    for (int death : {1, 0}) {
        rules.monarch_death = death;
        std::optional<present::surface::Frame> frame{};
        bool completed = false;
        std::string report;
        const auto problem = app::check_terrain(
            keyboard,
            store,
            "Inner Circle",
            false,
            2400,
            frame,
            report,
            completed,
            7,
            {},
            nullptr,
            false,
            &picture,
            nullptr,
            nullptr,
            nullptr,
            nullptr,
            &rules
        );
        if (!problem.empty())
            std::cerr << problem << '\n';
        OA_CHECK(problem.empty() && completed);
        OA_CHECK(report.find("SelfDestruct slot 54") != std::string::npos);
        OA_CHECK(report.find("FINAL slot 54 ") == std::string::npos);
        const auto final = report.find("FINAL slot ");
        OA_CHECK(final != std::string::npos);
        const auto tower = report.find(" ARAAT #2 XYZ 36175872,4128768,172490752 ", final);
        OA_CHECK((tower != std::string::npos) == (death == 0));
        OA_CHECK((report.find("Defeat at tick ") != std::string::npos) == (death == 1));
    }
}

} // namespace

int main() {
    using namespace oa::kingdoms;
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("battle picture"));
    store.discover(oa::kingdoms_discovery_plan());
    check_shadows(store);
    check_sample_bits(store);
    check_build_grid(store);
    check_taros_gauges(store);
    monarch_loss(store);
    chapter_shots(store);
    app::BattleKeyboard keyboard{};
    bool inspected = false, completed = false;
    app::GroundPicture picture{{&inspected, inspect_battle, true}};
    std::optional<present::surface::Frame> frame{std::in_place, 640, 480};
    std::string report;
    const auto problem = app::check_terrain(
        keyboard,
        store,
        "Alkhest Quadrille",
        true,
        100,
        frame,
        report,
        completed,
        7,
        {},
        nullptr,
        true,
        &picture
    );
    if (!problem.empty())
        std::cerr << problem << '\n';
    OA_CHECK(problem.empty());
    OA_CHECK(completed && inspected);
    OA_CHECK(report.find("Mixed shroud cells: 58.") != std::string::npos);
    OA_CHECK(frame && frame->width() == 640 && frame->height() == 480);

    // The gate encounter uses fixed starts. The naval battle uses the room default.
    auto fixed = app::skirmish_settings();
    fixed.random_start_locations = 0;
    const app::MatchMove gate[]{
        {1, 54, 154, 164},
        {1280, 54, 154, 135},
        {1610, 54, 162, 131},
        {1770, 54, 162, 36},
        // The Taros monarch raises his dungeon at (162, 42), away from the
        // gate's site. The king raises the gate there from tick 3492, stays
        // until tick 4050, then steps away to the west, and the monarch
        // turns his fire on the gate.
        {2810, 54, 151, 36},
        {3450, 54, 141, 36, "ARANGATE"},
        {4050, 54, 133, 36}
    };
    const app::MatchMove shore[]{
        {1, 127, 108, 169, "VERASY"}, {2040, 131, 115, 185, "VERMAN"}, {3900, 108, 95, 245}
    };
    const app::SkirmishSides sides{"Veruna", "Taros"};
    const auto replay = [&](size_t tick, auto draw, std::optional<size_t> navy = {}) {
        picture.moves =
            navy ? std::span<const app::MatchMove>(shore) : std::span<const app::MatchMove>(gate);
        picture.view_unit = navy.value_or(31);
        picture.show_damage = !navy;
        inspected = completed = false;
        picture.presenter.draw = draw;
        frame.emplace(640, 480);
        const auto failure = app::check_terrain(
            keyboard,
            store,
            navy ? "Ladron's Tarn" : "Inner Circle",
            true,
            tick,
            frame,
            report,
            completed,
            7,
            {},
            nullptr,
            false,
            &picture,
            nullptr,
            navy ? &sides : nullptr,
            nullptr,
            nullptr,
            navy ? nullptr : &fixed
        );
        if (!failure.empty())
            std::cerr << failure << '\n';
        OA_CHECK(failure.empty());
        OA_CHECK(completed && inspected);
    };
    // The gate is slot 31. A shot from the monarch is in flight toward it
    // from tick 4417 to 4422. By tick 5770 four flames burn along it, and
    // only the plates are drawn besides them.
    replay(4421, inspect_effects<Encounter::flight>);
    OA_CHECK(
        report.find("FINAL slot 31 ARANGATE #18 XYZ 147849216,4128768,37748736 ") !=
        std::string::npos
    );
    replay(5770, inspect_effects<Encounter::fire>);
    OA_CHECK(
        report.find("FINAL slot 31 ARANGATE #18 XYZ 147849216,4128768,37748736 ") !=
        std::string::npos
    );
    // The yard is slot 131 and the ship it launches slot 108. The ship sails
    // to the water off the Taros base, west of the monarch, and arrives at
    // tick 4418. The monarch closes with it and keeps firing: by tick 19500
    // the deck burns from an earlier hit and another shot is at the ship.
    // Only the camera following the product announces its completion.
    replay(19500, inspect_effects<Encounter::shore>, 108);
    OA_CHECK(report.find("Factory slot 131 completed slot 108.\n") != std::string::npos);
    OA_CHECK(report.find("Model slot 108 at 256,216 ") != std::string::npos);
    replay(9530, inspect_effects<Encounter::yard>, 131);
    OA_CHECK(report.find("Factory slot ") == std::string::npos);
    OA_CHECK(report.find("Model slot 131 at 256,217 ") != std::string::npos);
    OA_CHECK(report.find("FINAL slot 108 VERMAN ") != std::string::npos);

    // Follow the fixed-start factory orders without a camera attached. The
    // computer trains its first units late in this opening: by tick 12000 a
    // Lich and a Spout are in the field.
    completed = false;
    const auto unattended = app::check_terrain(
        keyboard,
        store,
        "Inner Circle",
        false,
        12000,
        frame,
        report,
        completed,
        7,
        {},
        nullptr,
        false,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        &fixed
    );
    if (!unattended.empty())
        std::cerr << unattended << '\n';
    OA_CHECK(unattended.empty() && completed);
    OA_CHECK(report.find("FINAL slot 181 TARLICH ") != std::string::npos);
    OA_CHECK(report.find("FINAL slot 179 TARSPOUT ") != std::string::npos);
    OA_CHECK(report.find("Factory slot ") == std::string::npos);

    // With fixed starts on the riverbed the flying monarch helps build the first Handler.
    // Both Handlers should reach full health without orders from the human.
    // Both stand at full health at tick 7000; by tick 8500 one has walked
    // into the human's base and fallen.
    const app::SkirmishSides riverbed{"Aramon", "Zhon"};
    completed = false;
    const auto assistance = app::check_terrain(
        keyboard,
        store,
        "The Old Riverbed",
        false,
        7000,
        frame,
        report,
        completed,
        19,
        {},
        nullptr,
        false,
        nullptr,
        nullptr,
        &riverbed,
        nullptr,
        nullptr,
        &fixed
    );
    if (!assistance.empty())
        std::cerr << assistance << '\n';
    OA_CHECK(assistance.empty() && completed);
    std::istringstream riverbed_report(report);
    int handlers = 0;
    for (std::string line; std::getline(riverbed_report, line);) {
        if (line.starts_with("FINAL slot ") && line.find(" ZONHAND ") != std::string::npos &&
            line.ends_with(" health 1401"))
            ++handlers;
    }
    OA_CHECK(handlers == 2);

    // The loading dialog must not select its own smaller battle layout.
    frame.reset();
    completed = false;
    const auto start = app::check_terrain(
        keyboard, store, "Abnar's Terrace", true, 0, frame, report, completed, 7
    );
    if (!start.empty())
        std::cerr << start << '\n';
    OA_CHECK(start.empty() && completed);
    OA_CHECK(report.find("Panel BottomBar at 0,911 size 512x49 state 1") != std::string::npos);
    OA_CHECK(report.find("Panel UnitMenu at 1152,608 size 128x352 state 0") != std::string::npos);
    OA_CHECK(report.find("Battle view: 1280x960 at 16,2544 pixels") != std::string::npos);
    OA_CHECK(frame && frame->width() == 1280 && frame->height() == 960);
    OA_CHECK(report.find("Play area: 1152x912 pixels.") != std::string::npos);
    return oa::test::check_exit_status();
}
