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
    const auto digest = oa::base::sha256::digest_of(samples);
    if (digest != oa::base::sha256::parse_hex(expected)) {
        const auto hex = oa::base::sha256::to_hex(digest);
        std::cerr << "colour " << std::string_view(hex.data(), hex.size()) << '\n';
    }
    OA_CHECK(digest == oa::base::sha256::parse_hex(expected));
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
    // The ship is in view and no shot layer is submitted on this opening.
    if constexpr (scene == Encounter::shore) {
        check_colours(pixels, "69cc1dec83e21e726024e90ef8bd02ab9658f118f362cc1fdedf63f774208ddc");
        check_colours(page, "d2062d8fe489f88c0acd249bb10ce3dfdbb45602c23fdad6f3fa3d77648db8b2");
        OA_CHECK(labels.empty());
        return;
    }
    constexpr bool burning = scene == Encounter::fire;
    // Both ticks now submit one effect and the two health bars. The second
    // opaque picture is not in the 4750 frame.
    OA_CHECK(labels.size() == 3);
    if (labels.size() != 3)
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
        "90bc65f72dd5ecf2edda7af52aa2b36897da26702fc216142a026c5d4b90be6e",
        "10f4d37bc929077c1d41b064466013afdccb783a7fb766897ecf6f85d84b63f0",
        "a5bfd05939a03ca127e5febdd48a5f62618da8abe4f18ac4f48ea7cd143e6d37",
        "f69778ff4aa7b5eb41d9d6a702e531cd02fdf0fcade901b93688a2e19d2cf6da",
        "0041bf6aa29e0339b751784e6ae5398b9372674180f1fac1731a67940dc8a61b"
    };
    constexpr std::string_view fire[]{
        "afc0aa8bd42f2c5479e7f957c89acc6ed7a7d687c05bb75abd6bfbf8f4e20623",
        "10f4d37bc929077c1d41b064466013afdccb783a7fb766897ecf6f85d84b63f0",
        "e88b4e43e97a84c9860187822ced7773f4f799e02f7279307fa46e36f13d46b8",
        "f69778ff4aa7b5eb41d9d6a702e531cd02fdf0fcade901b93688a2e19d2cf6da",
        "0041bf6aa29e0339b751784e6ae5398b9372674180f1fac1731a67940dc8a61b"
    };
    const auto& colours = burning ? fire : flight;
    check_colours(pixels, colours[0]);
    check_colours(page, colours[1]);
    for (size_t i = 0; i < labels.size(); ++i)
        check_colours(labels[i].picture.pixels, colours[i + 2]);
    if constexpr (burning) {
        // One effect picture, then the gate's bar and the monarch's bar.
        check_layer(0, 2474, 89, 820, 133, 100, 42, 60, 672, 255);
        check_layer(1, 2576, 62, 880, 240, 224, 32, 5, 160);
        check_layer(2, 2477, 63, 824, 141, 168, 32, 5, 160);
    } else {
        // One effect picture is up, with the two health bars under it.
        check_layer(0, 2474, 89, 820, 141, 99, 26, 54, 375, 255);
        check_layer(1, 2576, 62, 880, 240, 224, 32, 5, 160);
        check_layer(2, 2477, 63, 824, 141, 168, 32, 5, 160);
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
        {2810, 54, 151, 36},
        {2960, 54, 161, 55, "ARANGATE"}
    };
    // The yard raised at tick 1 is slot 78. The ship it builds is named by the report.
    const app::MatchMove shore[]{
        {1, 127, 108, 169, "VERASY"}, {2040, 78, 115, 185, "VERMAN"}, {3900, 34, 111, 215}
    };
    const app::SkirmishSides sides{"Veruna", "Taros"};
    const auto replay = [&](size_t tick, auto draw, std::optional<size_t> navy = {}) {
        picture.moves =
            navy ? std::span<const app::MatchMove>(shore) : std::span<const app::MatchMove>(gate);
        // Slot 75 was the old gate, then 116. The build at tick 2960 is slot 19.
        picture.view_unit = navy.value_or(19);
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
            std::cerr << failure << '\n' << report << '\n';
        OA_CHECK(failure.empty());
        OA_CHECK(completed && inspected);
    };
    replay(4740, inspect_effects<Encounter::flight>);
    replay(4750, inspect_effects<Encounter::fire>);
    // Only the camera following the product announces its completion.
    // The yard raised at tick 1 is slot 78 and the ship it finishes is slot 34.
    replay(4210, inspect_effects<Encounter::shore>, 34);
    OA_CHECK(report.find("Factory slot 78 completed slot 34.\n") != std::string::npos);
    OA_CHECK(report.find("Model slot 34 at ") != std::string::npos);
    replay(4210, inspect_effects<Encounter::yard>, 78);
    OA_CHECK(report.find("Factory slot ") == std::string::npos);
    OA_CHECK(report.find("Model slot 78 at ") != std::string::npos);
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
    // Fixed starts with the map script off and no player orders. The computer
    // builds: two cages, two troops, a black knight, a ship, a barracks, two
    // castles and a dung, beside the two monarchs and the lodestone. No camera
    // follows a factory, so the completion line stays absent. The old units-3
    // pin was this match before a ground search could reach a build site.
    OA_CHECK(report.find("Tick 6000: state 252ebdc3, units 13") != std::string::npos);
    for (const char* unit : {
             "FINAL slot 54 ARAKING ", "FINAL slot 156 TARCAGE ", "FINAL slot 162 TARTROOP ",
             "FINAL slot 232 TARTROOP ", "FINAL slot 247 TARBLACK ", "FINAL slot 259 TARSHIP ",
             "FINAL slot 264 tarlode ", "FINAL slot 265 TARDUNG ", "FINAL slot 268 TARTB ",
             "FINAL slot 276 TARCASTL ", "FINAL slot 277 TARNECRO ", "FINAL slot 287 TARCASTL ",
             "FINAL slot 299 TARCAGE ",
         })
        OA_CHECK(report.find(unit) != std::string::npos);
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
