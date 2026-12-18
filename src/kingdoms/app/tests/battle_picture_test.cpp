// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "input_script.hpp"
#include "match_keys.hpp"
#include "skirmish.hpp"
#include "terrain.hpp"
#include "oa/base/bytes.hpp"
#include "oa/base/sha256.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/defs_effects/animations.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <iostream>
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
    view.finish(view.context, page, {.standing = &materials});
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
    view.finish(view.context, page, {.standing = &materials, .labels = &labels});
    if constexpr (scene == Encounter::yard) {
        // The shot at the coast is outside the shipyard camera.
        OA_CHECK(labels.empty());
        return;
    }
    // A shot crosses the shore toward the ship. Its half-blended shadow at
    // ground height must stay in the terrain page, below both flight layers.
    // The shot is over the cage on the south shore, and the second layer
    // is the fire of an earlier hit on the ship's deck.
    if constexpr (scene == Encounter::shore) {
        check_colours(pixels, "d6cd5642b25a5ec7857cd1a3b7755ea7d4befae47c52fd00c038c019cdb37080");
        check_colours(page, "77116b90f5be795cac4a6cf891ea5d7e7595320f94ca15f54aa14e692988c719");
        OA_CHECK(labels.size() == 2);
        if (labels.size() == 2) {
            OA_CHECK(labels[0].x == 2355 && labels[0].elevation == 87 && labels[0].z == 3697);
            OA_CHECK(labels[1].x == 2431 && labels[1].elevation == 76 && labels[1].z == 3577);
        }
        return;
    }
    constexpr bool burning = scene == Encounter::fire;
    // The shot and its glow, or the four flames of the burning gate, then
    // the king's plate and the gate's.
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
        "ada3fda2831a42074d12a02ebe440eac26612fd5187a8ebeed1f5c2319d858b1",
        "6f4bddd6eb7fead976a253018c33e80628588ce99519985565ffd6652da247da",
        "b60dd53e2a6855af0cff999c8e36be0f4f857f87aa3fd91c577d3379ea93eda8",
        "cc7861fdfa20d12c14e20d7efc92b2f5b15d66d5c3ae23749e1bf6e7dd116326",
        "7e7208d3baea2a85637c12be27f6e1788cad475fcab4b15c340bb3349944810d",
        "e609e84b7fc55216146be07cb05faa46893de4cd279e8b06fc2e0bd2e2918761"
    };
    constexpr std::string_view fire[]{
        "d47de4392afc8e4124b0accc7d40c06dc532b914cc9e411a1944234e5856594a",
        "312e912c02a4bbe2e2c348c2869020866a1faedb3a8c74669e64665038ebdee2",
        "217693116b31c80fffbc603e4000c0d85b60c3aaad1f88c1e4662f712346b37f",
        "a7bd591d3cc7f03d1cb5571d42ccee3cc3b7214deae2136eaffad442d8d84f7e",
        "a7bd591d3cc7f03d1cb5571d42ccee3cc3b7214deae2136eaffad442d8d84f7e",
        "a7bd591d3cc7f03d1cb5571d42ccee3cc3b7214deae2136eaffad442d8d84f7e",
        "18515304e4e7ef90cb02d7892e7021b50b41c012a6520d1b9147d1fd7c274a90",
        "7fd16c0e44e3bd6b40dd8d62353812f804170b386917a02cf59d0d0f878cb592"
    };
    const std::span<const std::string_view> colours =
        burning ? std::span<const std::string_view>(fire)
                : std::span<const std::string_view>(flight);
    check_colours(pixels, colours[0]);
    check_colours(page, colours[1]);
    for (size_t i = 0; i < labels.size(); ++i)
        check_colours(labels[i].picture.pixels, colours[i + 2]);
    if constexpr (burning) {
        // Each tower has a separate half-blended flame, and two more burn
        // along the wall between them.
        check_layer(0, 2148, 163, 585, 138, 132, 21, 49, 545, 128);
        check_layer(1, 2211, 138, 571, 209, 143, 9, 33, 165, 128);
        check_layer(2, 2299, 138, 571, 297, 143, 9, 33, 165, 128);
        check_layer(3, 2336, 161, 553, 334, 114, 9, 33, 165, 128);
        // The king has stepped west of the gate.
        check_layer(4, 2121, 63, 572, 105, 221, 32, 5, 160);
        check_layer(5, 2256, 63, 576, 240, 225, 32, 5, 160);
    } else {
        // The flight picture and glow share a world point.
        check_layer(0, 2265, 92, 508, 248, 115, 37, 38, 250);
        check_layer(1, 2265, 92, 508, 255, 113, 21, 30, 318);
        // The king is passing north of the gate.
        check_layer(2, 2256, 63, 507, 240, 156, 32, 5, 160);
        check_layer(3, 2256, 63, 576, 240, 225, 32, 5, 160);
    }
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
    monarch_loss(store);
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
        // The yard of the dungeon the Taros monarch is raising reaches the
        // gate's first row, and a gate ordered then is refused as blocked.
        // This walk draws him off to fight, and his unfinished dungeon is
        // gone by tick 3400. The king raises the gate on the freed site and
        // steps away to the west, and the monarch turns his fire on the gate.
        {2810, 54, 151, 36},
        {3450, 54, 141, 36, "ARANGATE"},
        {3950, 54, 133, 36}
    };
    const app::MatchMove shore[]{
        {1, 127, 108, 169, "VERASY"}, {2040, 78, 115, 185, "VERMAN"}, {3900, 34, 152, 222}
    };
    const app::SkirmishSides sides{"Veruna", "Taros"};
    const auto replay = [&](size_t tick, auto draw, std::optional<size_t> navy = {}) {
        picture.moves =
            navy ? std::span<const app::MatchMove>(shore) : std::span<const app::MatchMove>(gate);
        picture.view_unit = navy.value_or(75);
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
    replay(4140, inspect_effects<Encounter::flight>);
    OA_CHECK(
        report.find("FINAL slot 75 ARANGATE #18 XYZ 147849216,4128768,37748736 ") !=
        std::string::npos
    );
    replay(5560, inspect_effects<Encounter::fire>);
    OA_CHECK(
        report.find("FINAL slot 75 ARANGATE #18 XYZ 147849216,4128768,37748736 ") !=
        std::string::npos
    );
    // The yard is slot 78 and the ship it launches slot 34. The ship sails
    // to the water off the Taros shore, where it is fired on from the land.
    // Only the camera following the product announces its completion.
    replay(4440, inspect_effects<Encounter::shore>, 34);
    OA_CHECK(report.find("Factory slot 78 completed slot 34.\n") != std::string::npos);
    OA_CHECK(report.find("Model slot 34 at 256,216 ") != std::string::npos);
    replay(4440, inspect_effects<Encounter::yard>, 78);
    OA_CHECK(report.find("Factory slot ") == std::string::npos);
    OA_CHECK(report.find("Model slot 78 at 256,217 ") != std::string::npos);
    OA_CHECK(report.find("FINAL slot 34 VERMAN ") != std::string::npos);

    // Follow the fixed-start factory orders without a camera attached.
    completed = false;
    const auto unattended = app::check_terrain(
        keyboard,
        store,
        "Inner Circle",
        false,
        6000,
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
    OA_CHECK(report.find("FINAL slot 162 TARTROOP ") != std::string::npos);
    OA_CHECK(report.find("FINAL slot 232 TARTROOP ") != std::string::npos);
    OA_CHECK(report.find("Factory slot ") == std::string::npos);

    // With fixed starts on the riverbed the flying monarch helps build the first Handler.
    // Both Handlers should reach full health without orders from the human.
    const app::SkirmishSides riverbed{"Aramon", "Zhon"};
    completed = false;
    const auto assistance = app::check_terrain(
        keyboard,
        store,
        "The Old Riverbed",
        false,
        8500,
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
