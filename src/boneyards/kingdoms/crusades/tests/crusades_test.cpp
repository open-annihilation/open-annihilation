// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Darien territory map and its data against recorded cases: the rectangle
// helpers, the territory-id order, the map's fill, the crests, and what the
// service's answers and events leave behind. The definition reader and the
// painted owner colours are checked on a made-up installation.

#include "oa/boneyards/kingdoms_crusades.hpp"

#include "crusades_cases.hpp"

#include "oa/formats/png.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using namespace oa::boneyards::kingdoms_crusades;

/// The bytes one buffer of a recorded case holds after the routine ran.
template <typename Change, std::size_t Count, typename Case>
std::vector<uint8_t> bytes_after(
    std::vector<uint8_t> bytes, const Change (&changes)[Count], const Case& recorded, int buffer
) {
    for (uint32_t at = 0; at < recorded.change_count; ++at) {
        const Change& change = changes[recorded.first_change + at];
        if (change.buffer == buffer && change.offset < bytes.size())
            bytes[change.offset] = change.value;
    }
    return bytes;
}

/// The text at an offset of a buffer, up to its end mark.
std::string text_at(const std::vector<uint8_t>& bytes, std::size_t offset) {
    std::string text;
    while (offset < bytes.size() && bytes[offset] != 0)
        text += static_cast<char>(bytes[offset++]);
    return text;
}

/// The bytes of 16-bit values, low byte first.
std::vector<uint8_t> word_bytes(const std::vector<uint16_t>& words) {
    std::vector<uint8_t> bytes;
    for (const uint16_t word : words) {
        bytes.push_back(static_cast<uint8_t>(word & 0xff));
        bytes.push_back(static_cast<uint8_t>(word >> 8));
    }
    return bytes;
}

/// Data whose map holds as many territories as asked, with ids from 1 up.
CrusadesData data_with(int territories) {
    CrusadesData data{};
    for (int32_t id = 1; id <= territories; ++id) {
        Territory territory{};
        territory.terr_id = id;
        data.map.territories.push_back(territory);
    }
    return data;
}

/// Writes one definition text into a scratch folder and reads it back.
DarienParse load_definition_text(const std::filesystem::path& folder, std::string_view text) {
    std::filesystem::create_directories(folder);
    const std::filesystem::path file = folder / "Darien.def";
    std::ofstream out(file, std::ios::binary);
    out << text;
    out.close();
    return load_darien_definition(file.string());
}

// Reference cases, generated: set kkwxgqyzjr, 7 cases. Do not edit by hand.
enum CrusadesRectXOrWidthBuffer : int8_t { crusades_rect_x_or_width_rect };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CrusadesRectXOrWidthRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CrusadesRectXOrWidthCase {
    const char* name{};
    CrusadesRectXOrWidthRef self{};
    int32_t mode{};
    int32_t rect_left{};
    int32_t rect_right{};
    int32_t rect_top{};
    int32_t rect_bottom{};
    int32_t result{};
};

inline constexpr CrusadesRectXOrWidthCase crusades_rect_x_or_width_cases[] = {
    {"mode 0", {crusades_rect_x_or_width_rect, 0}, 0, 30, 130, 40, 90, 30},
    {"mode 1", {crusades_rect_x_or_width_rect, 0}, 1, 30, 130, 40, 90, 100},
    {"mode 2", {crusades_rect_x_or_width_rect, 0}, 2, 30, 130, 40, 90, 30},
    {"mode 3", {crusades_rect_x_or_width_rect, 0}, 3, 30, 130, 40, 90, 100},
    {"mode 4", {crusades_rect_x_or_width_rect, 0}, 4, 30, 130, 40, 90, 0},
    {"negative mode", {crusades_rect_x_or_width_rect, 0}, -1, -5, 7, 3, 4, 0},
    {"empty", {crusades_rect_x_or_width_rect, 0}, 1, 12, 12, 9, 9, 0},
};
// End of reference cases kkwxgqyzjr.

// Reference cases, generated: set jmxmqvyrwm, 6 cases. Do not edit by hand.
enum CrusadesRectYOrHeightBuffer : int8_t { crusades_rect_y_or_height_rect };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CrusadesRectYOrHeightRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CrusadesRectYOrHeightCase {
    const char* name{};
    CrusadesRectYOrHeightRef self{};
    int32_t mode{};
    int32_t rect_left{};
    int32_t rect_right{};
    int32_t rect_top{};
    int32_t rect_bottom{};
    int32_t result{};
};

inline constexpr CrusadesRectYOrHeightCase crusades_rect_y_or_height_cases[] = {
    {"mode 0", {crusades_rect_y_or_height_rect, 0}, 0, 30, 130, 40, 90, 40},
    {"mode 1", {crusades_rect_y_or_height_rect, 0}, 1, 30, 130, 40, 90, 40},
    {"mode 2", {crusades_rect_y_or_height_rect, 0}, 2, 30, 130, 40, 90, 50},
    {"mode 3", {crusades_rect_y_or_height_rect, 0}, 3, 30, 130, 40, 90, 50},
    {"mode 4", {crusades_rect_y_or_height_rect, 0}, 4, 30, 130, 40, 90, 0},
    {"negative mode", {crusades_rect_y_or_height_rect, 0}, -2, -5, 7, 3, 4, 0},
};
// End of reference cases jmxmqvyrwm.

// Reference cases, generated: set xpkyztmrpm, 4 cases. Do not edit by hand.
enum CrusadesTerritoryIdLessBuffer : int8_t {
    crusades_territory_id_less_a,
    crusades_territory_id_less_b
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CrusadesTerritoryIdLessRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CrusadesTerritoryIdLessCase {
    const char* name{};
    CrusadesTerritoryIdLessRef first{};
    CrusadesTerritoryIdLessRef second{};
    int32_t a_terr_id{};
    int32_t b_terr_id{};
    uint8_t result{};
};

inline constexpr CrusadesTerritoryIdLessCase crusades_territory_id_less_cases[] = {
    {"less", {crusades_territory_id_less_a, 0}, {crusades_territory_id_less_b, 0}, 8195, 8197, 1u},
    {"greater",
     {crusades_territory_id_less_a, 0},
     {crusades_territory_id_less_b, 0},
     9000,
     8197,
     0u},
    {"equal", {crusades_territory_id_less_a, 0}, {crusades_territory_id_less_b, 0}, 8197, 8197, 0u},
    {"zero and negative",
     {crusades_territory_id_less_a, 0},
     {crusades_territory_id_less_b, 0},
     0,
     -1,
     1u},
};
// End of reference cases xpkyztmrpm.

void check_owner_values() {
    OA_CHECK(static_cast<int32_t>(Owner::contested) == 0);
    OA_CHECK(static_cast<int32_t>(Owner::honor) == 1);
    OA_CHECK(static_cast<int32_t>(Owner::terror) == 2);
}

void check_recorded_cases() {
    for (const auto& test_case : crusades_rect_x_or_width_cases) {
        FrameRect rect{};
        rect.left = test_case.rect_left;
        rect.right = test_case.rect_right;
        rect.top = test_case.rect_top;
        rect.bottom = test_case.rect_bottom;
        OA_CHECK(crusades_rect_x_or_width(rect, test_case.mode) == test_case.result);
    }
    for (const auto& test_case : crusades_rect_y_or_height_cases) {
        FrameRect rect{};
        rect.left = test_case.rect_left;
        rect.right = test_case.rect_right;
        rect.top = test_case.rect_top;
        rect.bottom = test_case.rect_bottom;
        OA_CHECK(crusades_rect_y_or_height(rect, test_case.mode) == test_case.result);
    }
    for (const auto& test_case : crusades_territory_id_less_cases) {
        Territory first{};
        Territory second{};
        first.terr_id = test_case.a_terr_id;
        second.terr_id = test_case.b_terr_id;
        OA_CHECK(territory_id_less(first, second) == (test_case.result != 0));
    }
}

void check_contest_text() {
    std::size_t at = 0;
    for (const ContestLineCase& recorded : contest_line_cases) {
        CrusadesData data = data_with(1);
        const std::string minutes = std::to_string(recorded.territories_t0_id);
        OA_CHECK(apply_answer(&data, {"terr_status", {{"terr_id", "1"}, {"time_cont", minutes}}}));
        OA_CHECK(data.map.territories[0].contest_line == contest_line_texts[at++]);
    }
    for (const ContestDurationCase& recorded : contest_duration_cases) {
        CrusadesData data = data_with(1);
        const std::string minutes = std::to_string(recorded.territories_t0_id);
        OA_CHECK(apply_answer(&data, {"terr_status", {{"terr_id", "1"}, {"time_cont", minutes}}}));
        const auto text = bytes_after(
            std::vector<uint8_t>(256),
            contest_duration_changes,
            recorded,
            contest_duration_text_bytes
        );
        OA_CHECK(!text_at(text, 1).empty());
        OA_CHECK(data.map.territories[0].contest_duration == text_at(text, 1));
    }
}

void check_momentum_text() {
    for (const MomentumLineCase& recorded : momentum_line_cases) {
        CrusadesData data = data_with(1);
        OA_CHECK(
            apply_answer(&data, {"terr_recon", {{"terr_id", "1"}, {"momentum", recorded.name}}})
        );
        // The texts the routine made: both counts, then the line.
        const auto texts = bytes_after(
            std::vector<uint8_t>(0x300), momentum_line_changes, recorded, momentum_line_heap_bytes
        );
        const Territory& territory = data.map.territories[0];
        OA_CHECK(std::to_string(territory.honor_momentum) == text_at(texts, 0x001));
        OA_CHECK(std::to_string(territory.terror_momentum) == text_at(texts, 0x101));
        OA_CHECK(territory.momentum_line == text_at(texts, 0x201));
    }
}

void check_map_races() {
    for (const MapRacesCase& recorded : map_races_cases) {
        CrusadesData data = data_with(1);
        OA_CHECK(apply_answer(
            &data, {"metagame_mapinfo", {{"terr_id", "1"}, {"map_races_allowed", recorded.name}}}
        ));
        // The routine made the races' texts, Honor's first, then a copy of
        // each, and last the owner's.
        const auto texts = bytes_after(
            std::vector<uint8_t>(0x800), map_races_changes, recorded, map_races_heap_bytes
        );
        std::vector<std::string> expected;
        for (std::size_t at = 1; text_at(texts, at) != "Contested" && at < texts.size();
             at += 0x100)
            expected.push_back(text_at(texts, at));
        expected.resize(expected.size() / 2);
        std::vector<std::string> held;
        const Territory& territory = data.map.territories[0];
        for (const std::string& races : {territory.honor_races, territory.terror_races})
            if (!races.empty())
                held.push_back(races);
        OA_CHECK(held == expected);
    }
}

void check_activity_bytes() {
    std::size_t at = 0;
    for (const ActivityBytesCase& recorded : activity_bytes_cases) {
        CrusadesData data = data_with(5);
        const uint32_t owners[] = {
            recorded.territories_t0_owner,
            recorded.territories_t1_owner,
            recorded.territories_t2_owner,
            recorded.territories_t3_owner,
            recorded.territories_t4_owner
        };
        for (int index = 0; index < 5; ++index)
            data.map.territories[index].owner = static_cast<Owner>(owners[index]);
        const std::string info{activity_bytes_texts[at++]};
        OA_CHECK(apply_answer(&data, {"terr_activity", {{"info", info}}}));
        const auto after = bytes_after(
            std::vector<uint8_t>(5 * 0x240),
            activity_bytes_changes,
            recorded,
            activity_bytes_territories
        );
        for (std::size_t index = 0; index < 5; ++index) {
            const Territory& territory = data.map.territories[index];
            const uint8_t* held = after.data() + index * 0x240;
            uint32_t side = 0;
            uint32_t scale = 0;
            for (int byte = 3; byte >= 0; --byte) {
                side = side << 8 | held[0x4d + byte];
                scale = scale << 8 | held[0x52 + byte];
            }
            OA_CHECK(territory.activity_side == static_cast<int32_t>(side));
            OA_CHECK(territory.activity_count == held[0x51]);
            OA_CHECK(std::bit_cast<uint32_t>(territory.activity_scale) == scale);
        }
    }
}

void check_crest_characters() {
    std::size_t at = 0;
    for (const CrestCharactersCase& recorded : crest_characters_cases) {
        CrusadesData data = data_with(6);
        const std::string text{crest_characters_texts[at++]};
        OA_CHECK(apply_answer(
            &data, {"terr_crests", {{"start_id", std::to_string(recorded.start)}, {"crests", text}}}
        ));
        const auto after = bytes_after(
            std::vector<uint8_t>(6 * 0x240),
            crest_characters_changes,
            recorded,
            crest_characters_territories
        );
        for (std::size_t index = 0; index < 6; ++index) {
            const uint8_t* held = after.data() + index * 0x240;
            int32_t parts[5]{};
            for (int part = 0; part < 5; ++part) {
                uint32_t value = 0;
                for (int byte = 3; byte >= 0; --byte)
                    value = value << 8 | held[0x11 + part * 4 + byte];
                parts[part] = static_cast<int32_t>(value);
            }
            const Crest expected{
                static_cast<int8_t>(held[0x10]), parts[0], parts[1], parts[2], parts[3], parts[4]
            };
            // Past the text's end the routine reads whatever follows it; the
            // module leaves those territories alone.
            const bool in_text = index * 8 + 8 <= text.size();
            OA_CHECK(data.map.territories[index].crest == (in_text ? expected : Crest{}));
        }
    }
    // The text of a whole map, 2,504 characters, is read to its end.
    CrusadesData data = data_with(313);
    std::string text(312 * 8, '0');
    text += "12345671";
    OA_CHECK(apply_answer(&data, {"terr_crests", {{"start_id", "0"}, {"crests", text}}}));
    OA_CHECK(data.map.territories[311].crest == Crest{});
    OA_CHECK(data.map.territories[312].crest == (Crest{1, 0x12, 3, 0x45, 6, 7}));
}

void check_war_events() {
    std::size_t at = 0;
    for (const WarEventCase& recorded : war_event_cases) {
        CrusadesData data = data_with(7);
        data.map.territories[6].name = "Elsin's Gate";
        data.map.war_over = (recorded.war & 1) != 0;
        data.map.honor_won = (recorded.war & 2) != 0;
        data.map.war_begun = (recorded.war & 4) != 0;
        const std::string type{war_event_types[at]};
        const std::string side = std::to_string(war_event_sides[at++]);
        OA_CHECK(apply_answer(
            &data,
            {"meta_event",
             {{"type", type}, {"terr_id", "7"}, {"top_name", "Sir Robin"}, {"top_alleg", side}}}
        ));
        const uint32_t war = (data.map.war_over ? 1u : 0u) | (data.map.honor_won ? 2u : 0u) |
                             (data.map.war_begun ? 4u : 0u);
        OA_CHECK(war == (recorded.war_written ? recorded.war_after : recorded.war));
        // The fourth text the routine made is the whole sentence.
        const auto texts = bytes_after(
            std::vector<uint8_t>(0x400), war_event_changes, recorded, war_event_heap_bytes
        );
        if (type == "TC")
            OA_CHECK(!data.map.event_line.empty() && data.map.event_line == text_at(texts, 0x301));
        else
            OA_CHECK(text_at(texts, 0x301).empty());
    }
    // The sentences that end a war are the game's own, fixed texts; no
    // recorded case holds them.
    CrusadesData data = data_with(1);
    OA_CHECK(apply_answer(&data, {"meta_event", {{"type", "EOW_TERROR"}}}));
    OA_CHECK(data.map.event_line == "The War is Over - Terror is Victorious.");
    OA_CHECK(apply_answer(&data, {"meta_event", {{"type", "EOW_HONOR"}}}));
    OA_CHECK(data.map.event_line == "The War is Over - Honor is Victorious.");
    OA_CHECK(!apply_answer(&data, {"meta_event", {{"type", "TC"}, {"terr_id", "9"}}}));
    OA_CHECK(data.map.event_line == "The War is Over - Honor is Victorious.");
}

void check_fill() {
    for (const FillTerritoryCase& recorded : fill_territory_cases) {
        PaintedMap painted{};
        painted.width = 8;
        painted.height = 6;
        painted.pixels.assign(std::begin(recorded.pixels_words), std::end(recorded.pixels_words));
        painted.territories.assign(
            std::begin(recorded.companion_words_words), std::end(recorded.companion_words_words)
        );
        const auto pixels = bytes_after(
            word_bytes(painted.pixels), fill_territory_changes, recorded, fill_territory_pixels
        );
        const auto places = bytes_after(
            word_bytes(painted.territories),
            fill_territory_changes,
            recorded,
            fill_territory_companion_words
        );
        IndexedPicture side{};
        side.width = 8;
        side.height = 6;
        for (int row = 0; row < 6; ++row)
            for (int column = 0; column < 8; ++column)
                side.pixels.push_back(static_cast<uint8_t>(3 * row + 5 * column));
        for (int entry = 0; entry < 256; ++entry) {
            const uint32_t colour = recorded.picture_colours[entry];
            side.palette[entry][0] = static_cast<uint8_t>((colour >> 10 & 0x1f) << 3);
            side.palette[entry][1] = static_cast<uint8_t>((colour >> 5 & 0x1f) << 3);
            side.palette[entry][2] = static_cast<uint8_t>((colour & 0x1f) << 3);
        }
        const bool filled = fill_territory(
            &painted,
            side,
            static_cast<int32_t>(recorded.x),
            static_cast<int32_t>(recorded.y),
            static_cast<uint16_t>(recorded.index)
        );
        OA_CHECK(filled == ((recorded.result & 0xff) != 0));
        OA_CHECK(word_bytes(painted.pixels) == pixels);
        OA_CHECK(word_bytes(painted.territories) == places);
    }

    // A row below the picture is not part of it, whatever the pixels there hold.
    PaintedMap below{};
    below.width = 2;
    below.height = 1;
    below.pixels.assign(4, 0xfc1f);
    OA_CHECK(!fill_territory(&below, IndexedPicture{}, 0, 1, 0));
}

void check_crest_layer() {
    uint8_t palette[256][3]{};
    for (int entry = 0; entry < 256; ++entry) {
        palette[entry][0] = static_cast<uint8_t>(entry);
        palette[entry][1] = static_cast<uint8_t>(255 - entry);
        palette[entry][2] = static_cast<uint8_t>(5 * entry);
    }
    for (const CrestLayerCase& recorded : crest_layer_cases) {
        ColourPicture picture{kCrestWidth, kCrestHeight, {}};
        picture.pixels.assign(static_cast<std::size_t>(kCrestWidth * kCrestHeight), 0);
        const auto after = bytes_after(
            word_bytes(picture.pixels), crest_layer_changes, recorded, crest_layer_area
        );
        CrestSheet::Frame frame{};
        frame.width = recorded.frame_width;
        frame.height = recorded.frame_height;
        frame.origin_x = recorded.frame_origin_x;
        frame.origin_y = recorded.frame_origin_y;
        frame.pixels.assign(std::begin(recorded.pixels_indexes), std::end(recorded.pixels_indexes));
        draw_crest_layer(&picture, frame, palette, recorded.colour, recorded.up);
        OA_CHECK(word_bytes(picture.pixels) == after);
    }
}

/// A sheet of one-pixel frames placed on the crest's middle; frame n holds
/// the palette entry `first + n`.
CrestSheet dot_sheet(int frames, uint8_t first) {
    CrestSheet sheet{};
    for (int at = 0; at < frames; ++at)
        sheet.frames.push_back({1, 1, 0, 0, {static_cast<uint8_t>(first + at)}});
    for (int entry = 0; entry < 256; ++entry)
        sheet.palette[entry][0] = static_cast<uint8_t>(entry);
    return sheet;
}

void check_painted_crests() {
    const Crest parts = crest_from_number(0x05432107u);
    OA_CHECK(parts == (Crest{0, 0x07, 0x1, 0x32, 0x4, 0x5}));
    OA_CHECK(crest_from_number(0x20000000u).kind == 2);

    CrestPictures pictures{};
    pictures.shadows = dot_sheet(2, 1);
    pictures.primary = dot_sheet(2, 16);
    pictures.secondary = dot_sheet(2, 9); // clear in the first shape
    pictures.icons = dot_sheet(2, 9);
    pictures.standards = dot_sheet(2, 200);
    pictures.lift = {0, 3};
    const auto pixel = [](const ColourPicture& picture, int32_t x, int32_t y) {
        return picture.pixels[static_cast<std::size_t>(y * kCrestWidth + x)];
    };
    // The first colour shows where the second and the icon are clear.
    const ColourPicture plain = paint_crest(pictures, Crest{0, 0, 0, 0, 2, 0});
    OA_CHECK(pixel(plain, 15, 16) == picture_colour16(16 + 2 * 16, 0, 0));
    OA_CHECK(pixel(plain, 0, 0) == 0x7c1f);
    // The second shape moves everything up three rows.
    const ColourPicture lifted = paint_crest(pictures, Crest{0, 0, 0, 1, 0, 0});
    OA_CHECK(pixel(lifted, 15, 13) == picture_colour16(10, 0, 0));
    OA_CHECK(pixel(lifted, 15, 16) == 0x7c1f);
    // A knight's standard, and parts that name no picture.
    OA_CHECK(pixel(paint_crest(pictures, Crest{2}), 15, 14) == picture_colour16(201, 0, 0));
    // A standard of two columns and two rows is drawn whole, and nothing beside it.
    CrestPictures wide = pictures;
    wide.standards.frames[0] = {2, 2, 0, 0, {200, 201, 202, 203}};
    const ColourPicture standard = paint_crest(wide, Crest{1});
    for (int32_t at = 0; at < 4; ++at)
        OA_CHECK(
            pixel(standard, 15 + at % 2, 14 + at / 2) ==
            picture_colour16(static_cast<uint8_t>(200 + at), 0, 0)
        );
    OA_CHECK(std::count(standard.pixels.begin(), standard.pixels.end(), 0x7c1f) == 32 * 34 - 4);
    for (const Crest& none : {Crest{3}, Crest{0, 2}, Crest{0, 0, 0, 2}}) {
        const ColourPicture painted = paint_crest(pictures, none);
        OA_CHECK(std::count(painted.pixels.begin(), painted.pixels.end(), 0x7c1f) == 32 * 34);
    }
}

constexpr std::string_view kDefinition =
    "{[DarienMap<S:command=world_attribs><S:name=Darien><U:height=688><I:width=1083>"
    "<I:parcels=3><I:borders=9>]}\r\n"
    "{[DarienMap<S:command=parcel><S:name=Second Land><I:chatareaid=8200>"
    "<S:description=The second briefing.><I:xfireanchor=10><I:yfireanchor=11>"
    "<I:xtextanchor=0><I:ytextanchor=0><S:nativerace=Taros><I:nativeicon=2>"
    "<S:terrain=Forest>]}\r\n"
    "{[DarienMap<S:command=parcel><S:name=First Land><I:chatareaid=8199>"
    "<S:description=The first briefing, with a comma, inside.><I:xfireanchor=3>"
    "<I:yfireanchor=2><I:xtextanchor=4><I:ytextanchor=5><S:nativerace=Aramon>"
    "<I:nativeicon=0><S:terrain=Coastal>]}\r\n";

void check_definition() {
    const std::filesystem::path folder = oa::test::make_scratch_directory("oa-crusades-def");
    const DarienParse parsed = load_definition_text(folder, kDefinition);
    OA_CHECK(parsed.ok);
    OA_CHECK(parsed.map.name == "Darien");
    OA_CHECK(parsed.map.width == 1083);
    OA_CHECK(parsed.map.height == 1672);
    OA_CHECK(parsed.map.parcel_count == 3);
    OA_CHECK(parsed.map.border_count == 9);
    OA_CHECK(parsed.map.territories.size() == 2);
    if (parsed.map.territories.size() != 2)
        return;
    const Territory& first = parsed.map.territories[0];
    OA_CHECK(first.terr_id == 8199);
    OA_CHECK(first.name == "First Land");
    OA_CHECK(first.description == "The first briefing, with a comma, inside.");
    OA_CHECK(first.terrain == "Coastal");
    OA_CHECK(first.native_race == "Aramon");
    OA_CHECK(first.fire_x == 3 && first.fire_y == 2);
    OA_CHECK(first.text_x == 4 && first.text_y == 5);
    OA_CHECK(first.owner == Owner::contested);
    const Territory& second = parsed.map.territories[1];
    OA_CHECK(second.terr_id == 8200);
    OA_CHECK(second.text_x == 10 && second.text_y == 11); // anchors fall back to the fire anchor
    OA_CHECK(find_territory(parsed.map, 8200) == 1);
    OA_CHECK(find_territory(parsed.map, 8201) == -1);
    const DarienParse truncated =
        load_definition_text(folder, "{[DarienMap<S:command=world_attribs><S:name=Darien><S:");
    OA_CHECK(!truncated.ok);
    OA_CHECK(truncated.error == "cannot read the definition");
    const DarienParse no_world =
        load_definition_text(folder, "{[DarienMap<S:command=parcel><S:name=X>]}");
    OA_CHECK(!no_world.ok);
    OA_CHECK(no_world.error == "definition has no world record");

    const DarienParse broken = load_definition_text(folder, "{[DarienMap<S:command=parcel>");
    OA_CHECK(!broken.ok);
    OA_CHECK(!broken.error.empty());

    const DarienParse bare = load_definition_text(
        folder,
        "{[DarienMap<S:command=world_attribs><S:name=Darien>]}"
        "{[DarienMap<S:command=parcel><S:name=Bare><I:chatareaid=7>]}"
    );
    OA_CHECK(bare.ok);
    if (bare.ok && bare.map.territories.size() == 1) {
        OA_CHECK(bare.map.territories[0].native_icon == 0);
        OA_CHECK(bare.map.territories[0].fire_x == 0);
    }
}

/// A 6x4 set of pictures: two interiors split by a border column at x=2.
AllegiancePictures made_up_pictures() {
    AllegiancePictures pictures{};
    auto fill = [](IndexedPicture* picture, uint8_t index) {
        picture->width = 6;
        picture->height = 4;
        picture->pixels.assign(24, index);
    };
    // Borders palette: 0 yellow, 1 magenta interior, 2 black border.
    pictures.borders.palette[0][0] = 255;
    pictures.borders.palette[0][1] = 204;
    pictures.borders.palette[0][2] = 0;
    pictures.borders.palette[1][0] = 255;
    pictures.borders.palette[1][1] = 0;
    pictures.borders.palette[1][2] = 255;
    pictures.borders.palette[2][0] = 0;
    pictures.borders.palette[2][1] = 0;
    pictures.borders.palette[2][2] = 0;
    pictures.borders.palette_entries = 3;
    fill(&pictures.borders, 1);
    for (int y = 0; y < 4; ++y)
        pictures.borders.pixels[y * 6 + 2] = 2;
    // Each side picture: palette 0 red, 1 green, 2 blue; uniform per picture
    // except one differing pixel inside the left interior.
    auto side = [](IndexedPicture* picture, uint8_t index, uint8_t other) {
        picture->width = 6;
        picture->height = 4;
        picture->palette[0][0] = 255;
        picture->palette[0][1] = 0;
        picture->palette[0][2] = 0;
        picture->palette[1][0] = 0;
        picture->palette[1][1] = 255;
        picture->palette[1][2] = 0;
        picture->palette[2][0] = 0;
        picture->palette[2][1] = 0;
        picture->palette[2][2] = 255;
        picture->palette_entries = 3;
        picture->pixels.assign(24, index);
        picture->pixels[1 * 6 + 1] = other;
    };
    side(&pictures.contested, 0, 1);
    side(&pictures.honor, 1, 2);
    side(&pictures.terror, 2, 0);
    return pictures;
}

void check_painted_map() {
    OA_CHECK(picture_colour16(255, 0, 255) == 0xfc1f);
    OA_CHECK(picture_colour16(0, 0, 0) == 0x8000);
    OA_CHECK(picture_colour16(255, 255, 255) == 0xffff);
    OA_CHECK(picture_colour16(255, 0, 0) == 0xfc00);
    OA_CHECK(picture_colour16(0, 255, 0) == 0x83e0);
    OA_CHECK(picture_colour16(0, 0, 255) == 0x801f);
    OA_CHECK(picture_colour16(1, 0, 0) == 0x8000);
    OA_CHECK(picture_colour16(8, 0, 0) == 0x8400);
    OA_CHECK(picture_colour16(0, 8, 0) == 0x8020);
    OA_CHECK(picture_colour16(0, 0, 8) == 0x8001);

    DarienMap map{};
    Territory left{};
    left.terr_id = 100;
    left.fire_x = 0;
    left.fire_y = 0;
    Territory right{};
    right.terr_id = 101;
    right.fire_x = 5;
    right.fire_y = 3;
    right.owner = Owner::terror;
    map.territories = {left, right};

    const AllegiancePictures pictures = made_up_pictures();
    const PaintedMap painted = paint_territory_map(map, pictures);
    OA_CHECK(painted.width == 6 && painted.height == 4);
    OA_CHECK(painted.pixels.size() == 24);
    if (painted.pixels.size() != 24)
        return;
    OA_CHECK(painted.pixels[0] == 0xfc00);         // contested red at the left anchor
    OA_CHECK(painted.pixels[1 * 6 + 1] == 0x83e0); // contested green at its odd pixel
    OA_CHECK(painted.pixels[3 * 6 + 5] == 0x801f); // terror blue at the right anchor
    OA_CHECK(painted.pixels[0 * 6 + 2] == 0x8000); // border column stays black

    // The owner letters: any letter but H, T and C leaves the owner alone, and
    // so does the end of the text.
    CrusadesData data{};
    data.map = map;
    data.pictures = pictures;
    const auto letters = [&data](const char* text) {
        OA_CHECK(apply_answer(&data, {"terr_allegiance", {{"allegiances", text}}}));
        return std::pair{data.map.territories[0].owner, data.map.territories[1].owner};
    };
    OA_CHECK(letters("HT") == std::pair(Owner::honor, Owner::terror));
    OA_CHECK(data.painted.pixels[1 * 6 + 1] == 0x801f); // Honor's odd pixel
    OA_CHECK(data.painted.territories[0] == 0);
    OA_CHECK(data.painted.territories[1 * 3 + 2] == 1);
    OA_CHECK(letters("XX") == std::pair(Owner::honor, Owner::terror));
    OA_CHECK(letters("CX") == std::pair(Owner::contested, Owner::terror));
    OA_CHECK(data.painted.pixels[1 * 6 + 1] == 0x83e0);
    OA_CHECK(letters("H") == std::pair(Owner::honor, Owner::terror));

    // Two territories in one interior: the first owner's fill wins.
    {
        DarienMap both{};
        Territory first_land{};
        first_land.terr_id = 100;
        first_land.owner = Owner::honor;
        Territory second_land{};
        second_land.terr_id = 101;
        second_land.fire_x = 1;
        second_land.fire_y = 1;
        second_land.owner = Owner::terror;
        both.territories = {second_land, first_land};
        const PaintedMap shared_painted = paint_territory_map(both, pictures);
        OA_CHECK(shared_painted.pixels[1 * 6 + 1] == 0x801f);
        OA_CHECK(shared_painted.territories[0] == 1);
    }

    // Only the (364, 757) territory gets the four extra fills: a second
    // territory sharing its column does not paint them first.
    {
        AllegiancePictures big{};
        auto blank = [](IndexedPicture* picture, uint8_t index) {
            picture->width = 1200;
            picture->height = 1000;
            picture->palette[1][0] = 255;
            picture->palette[1][1] = 0;
            picture->palette[1][2] = 255;
            picture->palette_entries = 2;
            picture->pixels.assign(1200u * 1000u, index);
        };
        blank(&big.borders, 1);
        big.borders.palette[2][0] = 0;
        big.borders.palette[2][1] = 0;
        big.borders.palette[2][2] = 0;
        for (int x = 0; x < 1200; ++x)
            big.borders.pixels[500u * 1200u + static_cast<unsigned>(x)] = 2;
        for (int y = 501; y < 1000; ++y)
            big.borders.pixels[static_cast<unsigned>(y) * 1200u + 366u] = 2;
        // Each of the four points is an interior of its own, one pixel large.
        constexpr unsigned more[4][2] = {{367, 869}, {369, 866}, {369, 864}, {371, 864}};
        for (unsigned y = 860; y < 873; ++y)
            for (unsigned x = 366; x < 376; ++x)
                big.borders.pixels[y * 1200u + x] = 2;
        for (const unsigned (&point)[2] : more)
            big.borders.pixels[point[1] * 1200u + point[0]] = 1;
        blank(&big.contested, 1);
        blank(&big.honor, 1);
        big.honor.palette[1][0] = 0;
        big.honor.palette[1][1] = 255;
        big.honor.palette[1][2] = 0;
        blank(&big.terror, 1);
        big.terror.palette[1][0] = 0;
        big.terror.palette[1][1] = 0;
        big.terror.palette[1][2] = 255;
        DarienMap woods{};
        Territory other{};
        other.terr_id = 1;
        other.fire_x = 364;
        other.fire_y = 100;
        other.owner = Owner::terror;
        Territory peream{};
        peream.terr_id = 2;
        peream.fire_x = 364;
        peream.fire_y = 757;
        peream.owner = Owner::honor;
        woods.territories = {other, peream};
        const PaintedMap big_painted = paint_territory_map(woods, big);
        for (const unsigned (&point)[2] : more)
            OA_CHECK(big_painted.pixels[point[1] * 1200u + point[0]] == 0x83e0);
        OA_CHECK(big_painted.pixels[284u * 1200u + 1175u] == 0xff20);
    }

    // The six single pixels are set only where the picture reaches.
    {
        AllegiancePictures narrow{};
        for (IndexedPicture* picture :
             {&narrow.borders, &narrow.contested, &narrow.honor, &narrow.terror}) {
            picture->width = 1000;
            picture->height = 400;
            picture->pixels.assign(1000u * 400u, 0);
        }
        const PaintedMap painted_narrow = paint_territory_map(DarienMap{}, narrow);
        OA_CHECK(
            std::count(painted_narrow.pixels.begin(), painted_narrow.pixels.end(), 0xff20) == 1
        );
        OA_CHECK(painted_narrow.pixels[139u * 1000u + 994u] == 0xff20);
    }

    AllegiancePictures broken = made_up_pictures();
    broken.honor.width = 5;
    OA_CHECK(paint_territory_map(map, broken).pixels.empty());

    // Pictures without columns make no map at all.
    AllegiancePictures flat = made_up_pictures();
    for (IndexedPicture* picture : {&flat.borders, &flat.contested, &flat.honor, &flat.terror}) {
        picture->width = 0;
        picture->pixels.clear();
    }
    OA_CHECK(paint_territory_map(map, flat).height == 0);

    // Anchors outside the picture paint nothing.
    DarienMap edges{};
    Territory wide{};
    wide.terr_id = 98;
    wide.fire_x = 6;
    wide.fire_y = 0;
    wide.owner = Owner::honor;
    Territory negative{};
    negative.terr_id = 99;
    negative.fire_x = -1;
    negative.fire_y = 3;
    negative.owner = Owner::honor;
    edges.territories = {wide, negative, left, right};
    const PaintedMap edge_painted = paint_territory_map(edges, pictures);
    OA_CHECK(edge_painted.pixels.size() == 24);
    if (edge_painted.pixels.size() == 24) {
        OA_CHECK(edge_painted.pixels[0] == 0xfc00);
        OA_CHECK(edge_painted.pixels[3 * 6 + 5] == 0x801f);
    }
}

/// What each answer leaves in the map, by the keys the game reads.
void check_answers() {
    CrusadesData data = data_with(3);
    const Territory& second = data.map.territories[1];
    OA_CHECK(apply_answer(
        &data,
        {"terr_status",
         {{"terr_id", "2"},
          {"games_form", "4"},
          {"in_progress", "5"},
          {"players_chat", "6"},
          {"map_name", "Geola"},
          {"map_type", "Coastal"}}}
    ));
    OA_CHECK(second.games_forming == 4 && second.battles_in_progress == 5);
    OA_CHECK(second.players_chatting == 6);
    OA_CHECK(second.map_name == "Geola" && second.map_type == "Coastal");
    // The map's line is made of every status; the details' one needs the time.
    OA_CHECK(!second.contest_line.empty() && second.contest_duration.empty());

    OA_CHECK(apply_answer(
        &data,
        {"terr_recon",
         {{"terr_id", "2"},
          {"hhouse1_name", "House Lern"},
          {"hhouse1_crest", "268435456"},
          {"thouse3_name", "House Mor"},
          {"hhouse4_name", "No such place"},
          {"traffic", "7"},
          {"influence", "8"},
          {"victory_pnts", "9"}}}
    ));
    OA_CHECK(second.honor_houses[0].name == "House Lern");
    OA_CHECK(second.honor_houses[0].crest.kind == 1);
    OA_CHECK(second.honor_houses[0].picture.pixels.size() == 32 * 34);
    OA_CHECK(second.honor_houses[1].picture.pixels.empty());
    OA_CHECK(second.terror_houses[2].name == "House Mor");
    OA_CHECK(second.terror_houses[0].name.empty()); // three houses a side
    OA_CHECK(second.traffic == 7 && second.influence == 8 && second.victory_points == 9);

    OA_CHECK(!second.on_death && !second.map_revealed && !second.line_of_sight);
    OA_CHECK(apply_answer(
        &data,
        {"metagame_mapinfo",
         {{"terr_id", "2"},
          {"map_script", "Geola.tdf"},
          {"map_name", "Inlet"},
          {"on_death", "0"},
          {"map_revealed", "1"},
          {"los", "2"}}}
    ));
    OA_CHECK(second.map_script == "Geola.tdf" && second.map_name == "Inlet");
    OA_CHECK(second.on_death == false && second.map_revealed == true);
    OA_CHECK(second.line_of_sight == true);

    // The game gives all three past owners the first house's name.
    OA_CHECK(apply_answer(
        &data,
        {"terr_hist",
         {{"terr_id", "2"},
          {"house1_alleg", "1"},
          {"house2_alleg", "2"},
          {"house3_alleg", "3"},
          {"house1_name", "House Lern"},
          {"house2_name", "House Mor"},
          {"house2_crest", "77"},
          {"conq_cnt", "4"}}}
    ));
    OA_CHECK(second.past_owner[0] == Owner::honor && second.past_owner[1] == Owner::terror);
    OA_CHECK(second.past_owner[2] == Owner::contested);
    for (const HouseStanding& house : second.past_house)
        OA_CHECK(house.name == "House Lern");
    OA_CHECK(second.past_house[1].crest == crest_from_number(77));
    OA_CHECK(second.conquest_count == 4);

    // What the sides still need: ids in hexadecimal.
    Territory eleventh{};
    eleventh.terr_id = 0x11;
    data.map.territories.push_back(eleventh);
    OA_CHECK(apply_answer(
        &data, {"metagame_overview", {{"req_honor", "1 11 99"}, {"req_terror", "11 3"}}}
    ));
    const std::vector<NeededTerritory> needed{
        {0, Owner::honor}, {3, Owner::contested}, {2, Owner::terror}
    };
    OA_CHECK(data.map.needed == needed);
    OA_CHECK(apply_answer(&data, {"metagame_overview", {}}));
    OA_CHECK(data.map.needed.empty());

    // Entering and leaving. A refused entry leaves no owners to show from before.
    data.map.owners_known = true;
    OA_CHECK(apply_answer(&data, {"metagame_enter_conf", {{"result", "1"}, {"darien_id", "x"}}}));
    OA_CHECK(!data.map.entered && !data.map.owners_known && data.map.darien_id.empty());
    OA_CHECK(apply_answer(&data, {"metagame_enter_conf", {{"result", "0"}, {"darien_id", "d7"}}}));
    OA_CHECK(data.map.entered && data.map.darien_id == "d7");
    OA_CHECK(apply_answer(&data, {"metagame_leave_conf", {{"result", "1"}}}));
    OA_CHECK(data.map.entered); // a refused leave keeps the player in
    OA_CHECK(apply_answer(&data, {"metagame_leave_conf", {{"result", "0"}}}));
    OA_CHECK(!data.map.entered);

    OA_CHECK(!apply_answer(&data, {"terr_status", {{"terr_id", "50"}, {"games_form", "1"}}}));
    OA_CHECK(!apply_answer(&data, {"terr_status", {{"games_form", "1"}}}));
    // An id of 0 names no territory, not even one the map gives that id.
    data.map.territories[0].terr_id = 0;
    OA_CHECK(!apply_answer(&data, {"terr_status", {{"terr_id", "0"}, {"games_form", "1"}}}));
    OA_CHECK(data.map.territories[0].games_forming == 0);
    OA_CHECK(!apply_answer(&data, {"no_such_command", {}}));
}

/// The contested territory the search finds, on six territories; the recorded
/// routine chooses none where the search finds none.
void check_contested_territory() {
    OA_CHECK(contested_territory(DarienMap{}, 0) == -1);
    for (const ContestedLandCase& recorded : contested_land_cases) {
        const std::pair<uint32_t, uint8_t> lands[] = {
            {recorded.lands_owner0, recorded.lands_battles0},
            {recorded.lands_owner1, recorded.lands_battles1},
            {recorded.lands_owner2, recorded.lands_battles2},
            {recorded.lands_owner3, recorded.lands_battles3},
            {recorded.lands_owner4, recorded.lands_battles4},
            {recorded.lands_owner5, recorded.lands_battles5},
        };
        DarienMap map{};
        for (const auto& [owner, battles] : lands) {
            Territory& territory = map.territories.emplace_back();
            territory.owner = static_cast<Owner>(owner);
            territory.activity_count = battles;
        }
        const int64_t chosen = recorded.call_count == 0
                                   ? -1
                                   : contested_land_calls[recorded.first_call].arguments[0].offset;
        const int found = contested_territory(map, static_cast<int>(recorded.from));
        if (found != chosen)
            std::fprintf(stderr, "%s: %d\n", recorded.name, found);
        OA_CHECK(found == chosen);
    }
}

void check_opening_territory() {
    DarienMap map{};
    OA_CHECK(opening_territory(map, 7) == 0);
    map = data_with(5).map;
    map.territories[0].owner = Owner::honor;
    OA_CHECK(opening_territory(map, 4) == 3); // the one seen last
    OA_CHECK(opening_territory(map, 0) == 1); // the first contested
    map.territories[2].activity_count = 2;
    OA_CHECK(opening_territory(map, 99) == 2);
    map.territories[4].activity_count = 3;
    OA_CHECK(opening_territory(map, 99) == 4);
    for (Territory& territory : map.territories)
        territory.owner = Owner::terror;
    OA_CHECK(opening_territory(map, 99) == 0);
}

/// Writes one picture of the made-up set, or a plain colour picture.
void write_picture(const std::filesystem::path& path, const IndexedPicture& picture, bool indexed) {
    oa::formats::png::Image image{};
    image.header.width = static_cast<uint32_t>(picture.width);
    image.header.height = static_cast<uint32_t>(picture.height);
    image.header.bit_depth = 8;
    std::vector<uint8_t> rows;
    if (indexed) {
        image.header.color_type = oa::formats::png::ColorType::palette;
        std::vector<oa::formats::png::Rgb> palette(256);
        for (int entry = 0; entry < 256; ++entry)
            palette[entry] = {
                picture.palette[entry][0], picture.palette[entry][1], picture.palette[entry][2]
            };
        image.palette = palette;
        image.rows = picture.pixels;
        std::vector<uint8_t> bytes;
        OA_CHECK(oa::formats::png::write(image, &bytes));
        std::ofstream out(path, std::ios::binary);
        out.write(
            reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
        );
        return;
    }
    image.header.color_type = oa::formats::png::ColorType::rgb;
    rows.assign(
        static_cast<std::size_t>(picture.width) * static_cast<std::size_t>(picture.height) * 3, 0x40
    );
    image.rows = rows;
    std::vector<uint8_t> bytes;
    OA_CHECK(oa::formats::png::write(image, &bytes));
    std::ofstream out(path, std::ios::binary);
    out.write(
        reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
    );
}

void check_scratch_install() {
    const std::filesystem::path folder = oa::test::make_scratch_directory("oa-crusades-install");
    const std::filesystem::path metagame = folder / "Boneyards" / "Metagame";
    std::filesystem::create_directories(metagame);
    {
        std::ofstream def(metagame / "Darien.def", std::ios::binary);
        def << "{[DarienMap<S:command=world_attribs><S:name=Darien><I:height=4><I:width=6>"
               "<I:parcels=2><I:borders=1>]}"
               "{[DarienMap<S:command=parcel><S:name=Left><I:chatareaid=8199>"
               "<S:description=Left briefing.><I:xfireanchor=0><I:yfireanchor=0>"
               "<S:nativerace=Aramon><S:terrain=Coastal>]}"
               "{[DarienMap<S:command=parcel><S:name=Right><I:chatareaid=8200>"
               "<S:description=Right briefing.><I:xfireanchor=5><I:yfireanchor=3>"
               "<S:nativerace=Taros><S:terrain=Forest>]}";
    }
    const AllegiancePictures pictures = made_up_pictures();
    write_picture(metagame / "Borders.png", pictures.borders, true);
    write_picture(metagame / "ContestedMap.png", pictures.contested, true);
    write_picture(metagame / "HonorMap.png", pictures.honor, true);
    write_picture(metagame / "TerrorMap.png", pictures.terror, true);

    CrusadesData data{};
    std::string error;
    OA_CHECK(load_crusades_data(folder.string(), &data, &error));
    OA_CHECK(data.map.territories.size() == 2);
    OA_CHECK(data.painted.pixels.size() == 24);
    if (data.painted.pixels.size() == 24)
        OA_CHECK(data.painted.pixels[0] == 0xfc00);
    // Without the replays' list of owners the map still loads.
    OA_CHECK(data.opening_owners.empty());
    std::ofstream(metagame / "PreInit.jje", std::ios::binary) << "TH";
    OA_CHECK(load_crusades_data(folder.string(), &data, &error) && data.opening_owners == "TH");

    // Crest pictures that cannot be read leave their sheet empty; the map loads.
    std::filesystem::create_directories(folder / "Anims");
    std::filesystem::create_directories(folder / "palettes");
    std::ofstream(folder / "palettes" / "guipal.pal", std::ios::binary) << std::string(1024, '\7');
    std::ofstream(folder / "Anims" / "BYC_Primary.gaf", std::ios::binary) << "not a picture";
    OA_CHECK(load_crusades_data(folder.string(), &data, &error));
    OA_CHECK(data.crests.primary.frames.empty() && data.map.territories.size() == 2);
    CrusadesData untouched{};
    OA_CHECK(!load_crusades_data(folder.string() + "-missing", &untouched));
    OA_CHECK(!load_crusades_data(folder.string() + "-missing", &untouched, nullptr));

    // A picture with a chunk after its rows still loads.
    {
        write_picture(metagame / "Borders.png", pictures.borders, true);
        std::ifstream in(metagame / "Borders.png", std::ios::binary);
        std::vector<char> bytes{
            std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()
        };
        in.close();
        // Insert a private chunk (length, "oaOA", no data, CRC) before IEND.
        const char chunk[12] = {0, 0, 0, 0, 'o', 'a', 'O', 'A', 0, 0, 0, 0};
        bytes.insert(bytes.end() - 12, chunk, chunk + 12);
        std::ofstream out(metagame / "Borders.png", std::ios::binary);
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        out.close();
    }
    OA_CHECK(load_crusades_data(folder.string(), &data, &error));
    write_picture(metagame / "Borders.png", pictures.borders, true);

    // An empty picture file is refused by its header, not as unreadable.
    {
        std::ofstream empty(metagame / "Borders.png", std::ios::binary);
    }
    OA_CHECK(!load_crusades_data(folder.string(), &data, &error));
    OA_CHECK(error.find("picture header") != std::string::npos);
    write_picture(metagame / "Borders.png", pictures.borders, true);

    // A colour picture where an indexed one belongs is refused by name.
    write_picture(metagame / "Borders.png", pictures.borders, false);
    OA_CHECK(!load_crusades_data(folder.string(), &data, &error));
    OA_CHECK(error.find("not an indexed picture") != std::string::npos);

    // A picture of more than 67,108,864 pixels is refused before its rows are read.
    {
        IndexedPicture large{};
        large.width = 8192;
        large.height = 8193;
        large.pixels.resize(static_cast<std::size_t>(large.width) * 8193U);
        write_picture(metagame / "Borders.png", large, true);
    }
    OA_CHECK(!load_crusades_data(folder.string(), &data, &error));
    OA_CHECK(error.find("too large") != std::string::npos);

    // Pictures that disagree in size are refused, with the reason named.
    write_picture(metagame / "Borders.png", pictures.borders, true);
    AllegiancePictures narrow = made_up_pictures();
    narrow.honor.width = 5;
    narrow.honor.pixels.assign(20, 1);
    write_picture(metagame / "HonorMap.png", narrow.honor, true);
    OA_CHECK(!load_crusades_data(folder.string(), &data, &error));
    OA_CHECK(error.find("disagree in size") != std::string::npos);

    // A palette picture at another bit depth is refused by name too.
    {
        oa::formats::png::Image image{};
        image.header.width = 6;
        image.header.height = 4;
        image.header.bit_depth = 4;
        image.header.color_type = oa::formats::png::ColorType::palette;
        std::vector<oa::formats::png::Rgb> palette(256);
        image.palette = palette;
        const std::vector<uint8_t> rows(12, 0x11);
        image.rows = rows;
        std::vector<uint8_t> bytes;
        OA_CHECK(oa::formats::png::write(image, &bytes));
        std::ofstream out(metagame / "HonorMap.png", std::ios::binary);
        out.write(
            reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
        );
    }
    write_picture(metagame / "Borders.png", pictures.borders, true);
    OA_CHECK(!load_crusades_data(folder.string(), &data, &error));
    OA_CHECK(error.find("not an indexed picture") != std::string::npos);
    write_picture(metagame / "HonorMap.png", pictures.honor, true);

    // An empty definition is a definition fault, not a read fault.
    {
        std::ofstream def(metagame / "Darien.def", std::ios::binary);
    }
    OA_CHECK(!load_crusades_data(folder.string(), &data, &error));
    OA_CHECK(error.find("definition") != std::string::npos);
    std::filesystem::remove_all(folder);
}

} // namespace

int main() {
    check_owner_values();
    check_recorded_cases();
    check_definition();
    check_painted_map();
    check_contest_text();
    check_momentum_text();
    check_map_races();
    check_activity_bytes();
    check_crest_characters();
    check_war_events();
    check_fill();
    check_crest_layer();
    check_painted_crests();
    check_answers();
    check_contested_territory();
    check_opening_territory();
    check_scratch_install();
    return oa::test::check_exit_status();
}
